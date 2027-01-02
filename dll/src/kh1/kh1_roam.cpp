// Free roam, as in the KH2 mod: each player goes where they like and no door takes the other one along. Here:
//   - F6 goes to the room the other player is in;
//   - when both load the same room at the same time, both leave the black screen together (LoadWait in kh1_proto.hpp);
//   - messages: joined, left, at a story event.
// How the game changes rooms, and what is still unproven in the running game: docs/KH1.md.
#include "kh1_late.hpp"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "kh1.hpp"
#include "kh1_tag.hpp"

namespace kh1coop {
namespace {

using namespace game;

constexpr std::uint32_t kRefusalMs = 3000;  // an F6 refused in a scene or a load isn't news in the next room
constexpr std::uint32_t kEventMs = 2000;   // a script holding the controls this long is a scene, not a door or a chest
constexpr std::uint32_t kWaitedMs = 5000;  // they may have gone on by then; said again while they wait (WaitedFor)
constexpr std::uint32_t kDownMs = 5000;    // who is down may be up again after that
constexpr std::uint32_t kOfferMs = 60000;  // as in the KH2 mod
constexpr int kLine = 32;
constexpr std::int32_t kLongerFrames = 150;  // our messages stay for 4 s in all, a level-up 1.5

using EnterFn = void(__fastcall*)(int);
using LoadEndFn = std::uint64_t(__fastcall*)();
using ShowBoxFn = void(__fastcall*)(std::uintptr_t, const std::uint8_t*, const std::uint8_t*);

LoadEndFn g_loadEnd = nullptr;
LoadWait g_wait;
bool g_holds = false;
bool g_solo = false;

struct Place {
    std::uint8_t world = 0, room = 0, entrance = kNoEntrance;
    bool known = false;
};
Place g_before, g_here;  // SOLO_TEST: F6 goes back to the room before this one; also where somebody goes who won't wait at a scene

std::uint32_t Now(std::uintptr_t at) { return Read<std::uint32_t>(Exe() + at); }

int RoomOf(std::uint32_t entrance) {
    const auto table = Read<std::uintptr_t>(Exe() + kEntrances);
    return table && entrance < Now(kEntranceCount) ? Read<std::int32_t>(table + entrance * kEntranceSize) : -1;
}

// An entrance of `room` in the world we're in: `first` if it is one.
std::uint8_t EntranceOf(int room, std::uint32_t first) {
    if (first < kNoEntrance && RoomOf(first) == room) return static_cast<std::uint8_t>(first);
    for (std::uint32_t e = 0; e < kNoEntrance && e < Now(kEntranceCount); ++e)
        if (RoomOf(e) == room) return static_cast<std::uint8_t>(e);
    return kNoEntrance;
}

// The last step of every room load, called once a frame until it says it is done. It has a "not yet" of its own, for a
// fade still running: ours is the same answer, so the game waits as it does by itself, behind the black screen.
std::uint64_t __fastcall HookLoadEnd() {
    if (!Now(kFading)) {
        const std::uint8_t world = static_cast<std::uint8_t>(Now(kWorld)), room = static_cast<std::uint8_t>(Now(kRoom));
        g_holds = g_wait.Holds(LinkNewest(), LinkPeerAgeMs(), world, room, GetTickCount(), ComingMs(LinkNewest()));
        if (g_holds) return 0;
    }
    const std::uint64_t done = g_loadEnd();
    if (done && g_wait.Waiting()) {
        Log("load: world %u room %u opens (%s; held %u ms)", Now(kWorld), Now(kRoom), g_wait.Why(), g_wait.HeldMs());
        g_wait.Done();
    }
    return done;
}

// Null = we can go somewhere else now.
constexpr float kSlow = 0.5f;

bool InParty(int who) {
    const auto characters = Read<std::uintptr_t>(Exe() + kCharacters);
    bool in = !characters;
    for (int i = 1; characters && i < kPartySize; ++i) in |= Read<std::uint8_t>(characters + kParty + i) == who;
    return in;
}
void BackInParty(int who) {
    Call<EnterFn>(kJoinParty)(who);
    GaugesBack();
    Log("roam: %s stands here and is in the party again", who == 1 ? "Donald" : "Goofy");
}
constexpr std::uint32_t kLeftMs = 2000;  // a room change of its own begins sooner
const char* CantGo(const Pose& mine) {
    if (Read<float>(Exe() + kSpeed) < kSlow) return "a boss is falling";
    if (Now(kLoading) || Now(kCountdown) || Now(kScriptState) & kScriptsStop) return "a room change is on its way";
    if (Now(kAppMode) != kModeRoom || !mine.field) return "not in the field";
    if (Now(kMenuOpen)) return "the menu is open";
    if (!mine.hp) return "KO";
    return nullptr;
}

const char* GoTo(const Place& to) {
    if (!to.known) return "they aren't in a room";
    if (to.world >= kWorlds || to.room >= Read<std::uint8_t>(Exe() + kRoomsOf + to.world)) return "no such room";
    if (to.world == Now(kWorld) && to.world == Now(kLoadedWorld)) {
        const std::uint8_t e = EntranceOf(to.room, to.entrance);
        if (e == kNoEntrance) return "that room has no entrance";
        CloseSigns();
        // As a door's script does it (exe+0x1A8180).
        Call<EnterFn>(kEnter)(e);
        Write<std::uint32_t>(Exe() + kScriptState, Now(kScriptState) | kScriptsStop);
        return nullptr;
    }
    if (to.entrance == kNoEntrance) return "that room has no entrance";
    CloseSigns();
    // The world's guest stays behind, as when leaving by gummi ship: with the wrong one along, scenes that expect their own
    // crash the game (from Atlantica to Neverland's clock tower). The new world adds its own.
    if (const auto characters = Read<std::uintptr_t>(Exe() + kCharacters)) {
        for (int i = kPartySize - 1; i > 0; --i) {
            const auto who = Read<std::uint8_t>(characters + kParty + i);
            if (who <= kGoofy || who == 0xFF) continue;
            Call<EnterFn>(kLeaveParty)(who);
            Log("roam: guest %u stays in world %u", who, Now(kWorld));
        }
        // Theirs comes along at once: a room can open with a scene that counts on them (Genie Jafar's crashed without Aladdin: exe+0x29E865).
        if (const Pose* peer = LinkNewest(); peer && peer->world == to.world && GuestAlong::Is(peer->guest)) {
            Call<EnterFn>(kJoinParty)(peer->guest);
            Log("roam: guest %u of world %u comes along", peer->guest, to.world);
        }
    }
    Write<std::uint32_t>(Exe() + kNextMode, kModeLand);
    Write<std::uint32_t>(Exe() + kNextWorld, to.world);
    Write<std::uint32_t>(Exe() + kNextEntrance, to.entrance);
    Write<std::uint32_t>(Exe() + kCountdown, 2);
    return nullptr;
}

// The game pushes characters apart, 60 or more: only one of two players could stand on a save point, or in front of a chest.
// Near something to examine the other player isn't solid for us, and after it not until the two stand clear of each other.
constexpr float kExamineNear = 160, kBodies = 75;
constexpr std::uint32_t kExamined = 4;  // the kind in kId
bool g_soft = false;
int(__fastcall* g_solid)(std::uintptr_t) = nullptr;
int __fastcall HookSolid(std::uintptr_t actor) { return g_soft && actor == PartnerActor() ? 0 : g_solid(actor); }

bool NearExamined(const Pose& mine) {
    for (int i = 0; i < kActorCount; ++i) {
        const std::uintptr_t a = Exe() + kActors + static_cast<std::uintptr_t>(i) * kActorSize;
        if ((Read<std::uint32_t>(a + kStatus) & 3) != 1 || Read<std::uint32_t>(a + kId) >> 16 != kExamined) continue;
        if (std::hypot(Read<float>(a + kPos) - mine.x, Read<float>(a + kPos + 8) - mine.z) < kExamineNear) return true;
    }
    return false;
}

void Soften(const Pose& mine) {
    const std::uintptr_t them = PartnerActor();
    g_soft = them && mine.field && !Now(kLoading) &&
             (NearExamined(mine) || (g_soft && std::hypot(Read<float>(them + kPos) - mine.x, Read<float>(them + kPos + 8) - mine.z) < kBodies));
}

// Two players on one spot step apart (StepApart in kh1_proto.hpp): small steps, which the game's own walls still stop.
void Step(const Pose* peer, const Pose& mine) {
    static StepApart step;
    if (!mine.field || Now(kLoading)) return step.Reset();
    if (Now(kMenuOpen)) return;
    if (!peer) return step.Alone();
    const bool here = peer->field && peer->world == mine.world && peer->room == mine.room;
    const bool coming = peer->flags & kLoadingNow && peer->world == mine.world && peer->room == mine.room;
    if (!here && !coming) return step.Alone();
    float dx, dz;
    if (!step.Frame(LinkHost() ? 1.0f : -1.0f, mine.x, mine.z, mine.yaw, here, peer->x, peer->z, &dx, &dz, NearExamined(mine) ? StepApart::kCloser : StepApart::kClear)) return;
    const auto sora = Read<std::uintptr_t>(Exe() + kSoraActor);
    Write<float>(sora + kPos, mine.x + dx);
    Write<float>(sora + kPos + 8, mine.z + dz);
    static std::uint32_t said = 0;
    if (GetTickCount() - said > 2000) Log("roam: a step to the side, the other player %s", here ? "stands here" : "comes here too");
    said = GetTickCount();
}

bool F6Pressed() {
    static bool was = false;
    DWORD pid = 0;
    const bool down = (GetAsyncKeyState(VK_F6) & 0x8000) != 0;
    const bool now = (down && GetWindowThreadProcessId(GetForegroundWindow(), &pid) && pid == GetCurrentProcessId()) || BackgroundF6();
    const bool pressed = now && !was;
    was = now;
    return pressed;
}

struct Message {
    char title[kLine], who[kLine], line[2][kLine];
    std::uint32_t until;  // GetTickCount: no use after that; 0 = whenever they can see it
};
Message g_queue[4];
int g_queued = 0;

char g_heading[kLine] = {};    // in the slanted letters where a level-up's box says "LEVEL UP!"
int g_theirCharacter = 0;
Message g_shown;  // the last one that got a box
std::uintptr_t g_ourBox = 0;  // the one that has our message, its "LEVEL UP!" see-through
std::uint32_t g_alpha = 0, g_moves = 0;

void HideLevelUp(std::uintptr_t box) {
    g_ourBox = box;
    g_alpha = Read<std::uint32_t>(box + kBoxLevelUp + kPictureAlpha);
    g_moves = Read<std::uint32_t>(box + kBoxLevelUp + kPictureMoves);
    Write<std::uint32_t>(box + kBoxLevelUp + kPictureAlpha, 0);
    Write<std::uint32_t>(box + kBoxLevelUp + kPictureMoves, 0);
}

// Closed, or thrown away with the room: the next real level-up has its picture again.
void BringLevelUpBack() {
    if (!g_ourBox || Read<std::uint32_t>(g_ourBox)) return;
    Write(g_ourBox + kBoxLevelUp + kPictureAlpha, g_alpha);
    Write(g_ourBox + kBoxLevelUp + kPictureMoves, g_moves);
    g_ourBox = 0;
}

// A scene stops the box where it is, half slid in at the edge of the picture, for as long as the scene takes: gone at once (free,
// as the game itself clears them). What nobody could read yet is said after the scene, but for the knock-out: he is up by then.
void CloseForScene() {
    if (!g_ourBox || !Read<std::uint32_t>(g_ourBox)) return;
    const bool read = Read<std::uint32_t>(g_ourBox) >= kBoxOpen && Read<std::int32_t>(g_ourBox + kBoxAge) + kLongerFrames >= 60;
    Write<std::uint32_t>(g_ourBox, 0);
    Log("message: away for a scene");
    if (read || g_queued == 4 || std::strcmp(g_shown.title, kKnockedOutTitle) == 0) return;
    std::memmove(g_queue + 1, g_queue, g_queued * sizeof(g_queue[0]));
    g_queue[0] = g_shown;
    ++g_queued;
}

void ShowNext(const Pose& mine, std::uint32_t nowMs) {
    if (!mine.field) CloseForScene();
    BringLevelUpBack();
    while (g_queued && g_queue[0].until && static_cast<std::int32_t>(nowMs - g_queue[0].until) >= 0) {
        std::memmove(g_queue, g_queue + 1, sizeof(g_queue) - sizeof(g_queue[0]));
        --g_queued;
    }
    if (!g_queued || !mine.field || Now(kMenuOpen) || Now(kLoading)) return;
    // Not first in the party: the game would write the box outside its table.
    const auto characters = Read<std::uintptr_t>(Exe() + kCharacters);
    const auto sora = Read<std::uintptr_t>(Exe() + kSoraActor);
    if (!characters || Read<std::uint8_t>(characters + kParty) || !Read<std::uint32_t>(sora + kCharacter)) return;
    const std::uintptr_t boxes = Exe() + kBoxes;
    for (int i = 0; i < kBoxCount; ++i)
        if (Read<std::uint32_t>(boxes + i * kBoxSize)) return;  // one is up: the game's, or ours
    static std::uint8_t title[kLine], line[2][kLine];           // the box reads them for as long as it is there
    const Message m = g_shown = g_queue[0];
    std::memmove(g_queue, g_queue + 1, sizeof(g_queue) - sizeof(g_queue[0]));
    --g_queued;
    // A name goes in the slanted letters, and who that is stands where the game has "Sora". One they have no letter for: there, as it is.
    const bool slanted = TagFont::Knows(m.title);
    GameText(slanted ? m.who : m.title, title, kLine);
    std::snprintf(g_heading, kLine, "%s", slanted ? m.title : "");
    for (int i = 0; i < 2; ++i) GameText(m.line[i], line[i], kLine);
    Call<ShowBoxFn>(kShowBox)(sora, line[0], line[1][0] ? line[1] : nullptr);
    for (int i = 0; i < kBoxCount; ++i) {
        const std::uintptr_t box = boxes + i * kBoxSize;
        if (Read<const std::uint8_t*>(box + kBoxLine1) != line[0] || !Read<std::uint32_t>(box)) continue;
        Write<const std::uint8_t*>(box + kBoxTitle, title);  // instead of "Sora"
        Write<std::int32_t>(box + kBoxAge, -kLongerFrames);
        HideLevelUp(box);
        return Log("message: %s %s %s", m.title, m.line[0], m.line[1]);
    }
    Log("message: the game took no box for: %s %s %s", m.title, m.line[0], m.line[1]);
}

constexpr const char* kNames[] = {"Sora", "Riku", "Kairi"};
const char* NameOf(const Pose& p) { return p.name[0] ? p.name : kNames[p.character];
}

int Guest() {
    const auto characters = Read<std::uintptr_t>(Exe() + kCharacters);
    for (int i = 1; characters && i < kPartySize; ++i)
        if (const int who = Read<std::uint8_t>(characters + kParty + i); GuestAlong::Is(who)) return who;
    return 0;
}

}  // namespace

void Notice(const char* title, const char* line1, const char* line2, std::uint32_t until) {
    if (g_queued == 4) return;
    Message& m = g_queue[g_queued++];
    const char* who = std::strcmp(title, PeerName()) == 0 ? kNames[g_theirCharacter] : "";
    std::snprintf(m.title, kLine, "%s", title);
    std::snprintf(m.who, kLine, "%s", std::strcmp(title, who) ? who : "");
    std::snprintf(m.line[0], kLine, "%s", line1);
    std::snprintf(m.line[1], kLine, "%s", line2 ? line2 : "");
    m.until = until;
}

// Over the game's own box, in its dark corner (measured in the game: 33 to 225 of 1280 across, 33 to 63 of 710 down).
void NoticeDraw() {
    if (!g_ourBox || !g_heading[0] || Now(kMenuOpen) || Now(kLoading) || Now(kFadeLevel) < 0x80) return;
    const auto state = Read<std::uint32_t>(g_ourBox);
    if (state < kBoxOpen || state > kBoxGoing) return;
    const float in = state > kBoxOpen ? 1.0f : (Read<std::int32_t>(g_ourBox + kBoxAge) + kLongerFrames - 2) / 8.0f;
    PictureTitle(g_heading, 15.5f, 80, 30.3f, 11, (std::min)(in, 1.0f) * Read<float>(g_ourBox + kBoxFade), 0x805A70FF, 0x80C0D4FF);
}

// "joined" and "left" undo each other while the first hasn't been shown.
void CameOrWent(const char* name, bool came) {
    static constexpr const char* kSays[] = {"left the game", "joined the game"};
    if (g_queued && std::strcmp(g_queue[g_queued - 1].line[0], kSays[!came]) == 0) --g_queued;
    else Notice(name, kSays[came]);
}

bool RoamCanGoBack() { return g_before.known && g_before.world != kDive; }
bool RoamGoBack() {
    const char* why = RoamCanGoBack() ? GoTo(g_before) : "no room before this one";
    if (why) Log("roam: can't go back: %s", why);
    else Log("roam: back to world %u room %u", g_before.world, g_before.room);
    return !why;
}

std::uint32_t LoadHeldMs() { return g_holds ? g_wait.HeldMs() : 0; }

// As the game starts: its first mode clears everything away, then comes the title. By the countdown F6 uses, too.
void GoToTitle() {
    if (Now(kLoading) || Now(kCountdown) || Now(kMenuOpen) || Now(kFading) || Now(kScriptState) & kScriptsStop) return;
    Log("roam: to the title screen");
    Write<std::uint32_t>(Exe() + kNextMode, kModeStart);
    Write<std::uint32_t>(Exe() + kCountdown, 2);
}

void RoamInit(bool solo) {
    g_solo = solo;
    if (!Hook(kLoadEnd, reinterpret_cast<void*>(&HookLoadEnd), reinterpret_cast<void**>(&g_loadEnd)))
        Log("load: OFF: the games don't wait for each other");
    Hook(kIsSolid, reinterpret_cast<void*>(&HookSolid), reinterpret_cast<void**>(&g_solid));
    Log("roam: F6 goes to %s", solo ? "the room you were in before (SOLO_TEST)" : "the other player's room");
}

void RoamPlace(Pose* p, std::uint32_t nowMs) {
    p->guest = static_cast<std::uint8_t>(Guest());
    static std::uint32_t since = 0;
    static bool event = false;
    p->entrance = kNoEntrance;
    if (Now(kAppMode) != kModeRoom || Now(kInGummi)) return void(event = false);
    if (Now(kLoading)) {
        event = false;
        p->flags = static_cast<std::uint8_t>(kLoadingNow | (g_wait.Waiting() ? kLoadDone : 0));
        return;
    }
    if (Now(kWorld) != Now(kLoadedWorld)) return;  // about to load another world
    p->flags = kInRoom;
    p->entrance = EntranceOf(p->room, Now(kEntrance));
    const bool now = Now(kInCutscene) & kEventBit && p->hp && !StoryTalks();
    if (now && !event) since = nowMs;
    event = now;
    if ((event && nowMs - since >= kEventMs) || WaitsForBoss()) p->flags |= kAtEvent;
}

namespace {
WhoJoined g_whoJoined;
TogetherAgain g_again;
}
void RoamContinued() {
    g_queued = 0;  // from before: who is down, who can heal
    const Pose* peer = LinkNewest();
    const bool same = peer && OverTheirs() && peer->world == Now(kWorld) && peer->room == Now(kRoom) && Now(kWorld) != kDive;
    g_again.Begins(same, g_whoJoined.IGo(LinkHost()), LinkHost(), GetTickCount());
}

void RoamFrame(const Pose* peer, const Pose& mine, std::uint32_t nowMs) {
    // A boss falls in slow motion, and his own script ends that. Who leaves before keeps it, and in it no room ever fades in.
    if (Now(kLoading) && Read<float>(Exe() + kSpeed) < kSlow) Write<float>(Exe() + kSpeed, 1.0f), Log("roam: the slow motion ends with the room");
    // In the Dive to the Heart everyone goes at their own pace: following the other one would leave out choices and lessons.
    const bool dive = mine.world == kDive || (peer && peer->flags & kInRoom && peer->world == kDive);
    if (Now(kAppMode) == kModeTitle) g_before = g_here = {};
    else if (mine.flags & kInRoom) {
        if (g_here.known && (g_here.world != mine.world || g_here.room != mine.room)) g_before = g_here;
        g_here = {mine.world, mine.room, mine.entrance, true};
    }
    static bool joined = false, atEvent = false, offer = false;
    static char name[21] = {};
    static std::uint32_t offerAt = 0;
    if (peer) {
        g_theirCharacter = peer->character < 3 ? peer->character : 0;
        std::memcpy(name, NameOf(*peer), std::strlen(NameOf(*peer)) + 1);
        if (!joined && peer->field) joined = true, CameOrWent(name, true);
        const bool atScene = peer->holds & 32, here = peer->world == mine.world && peer->room == mine.room;
        // The story can have moved on around our player: the same square, and only theirs has Leon on it. F6 loads it anew.
        const bool beside = here && peer->set == mine.set;
        const bool boss = !here && WaitsAtBoss(peer->flags, peer->event), event = !atScene && !boss && peer->flags & kAtEvent;
        if (event && !atEvent) offer = true, offerAt = nowMs;
        atEvent = event;
        // Held back until we can see it, and only while it is still of use.
        if (offer && mine.field) {
            offer = false;
            if (nowMs - offerAt < kOfferMs && event && !dive && !beside) Notice(name, "is at a story event", "press F6 to join");
        }
        // The Dive's platforms open for both at once: who has chosen first stands before a black screen.
        const bool atPlatform = peer->flags & kLoadDone && mine.world == kDive && mine.flags & kInRoom && !here;
        const bool chosen = atScene && here && AfterPick(peer->world, peer->room, peer->event);
        static WaitedFor waited;
        if (waited.Frame(atScene || atPlatform, mine.field && !Now(kMenuOpen), nowMs)) {
            if (atPlatform || chosen) Notice(name, "is waiting for you", peer->world == kDive ? "choose and go on" : nullptr, nowMs + kWaitedMs);
            else Notice(name, "waits to start an event", beside && !StoryJoinAsked() ? nullptr : "press F6 to join", nowMs + kWaitedMs);
        }
        static WaitedFor atBoss;
        if (atBoss.Frame(boss, mine.field && !Now(kMenuOpen), nowMs)) Notice(name, "waits for you at a boss", "press F6 to join", nowMs + kWaitedMs);
        // Won, and their room has gone on to the scene after it: ours never would.
        // Nor does our room's script, if he was beaten before we came: after the scene it left our player standing there without controls.
        static std::uint32_t leftAt = 0;
        const bool left = here && !beside && atScene && FightCameLate() && !mine.field && !mine.event && mine.hp && mine.flags & kInRoom && !Now(kCountdown) &&
                          !(Now(kScriptState) & kScriptsStop) && Read<float>(Exe() + kSpeed) >= kSlow;
        if (!left) leftAt = nowMs;
        const bool along = here && !beside && atScene && FightCameLate() && (!CantGo(mine) || nowMs - leftAt > kLeftMs);
        // Only the party comes along into a room, and the scene there counts on them (its camera crashed: exe+0x1BECD9).
        for (int who = 1; along && who <= 2; ++who)
            if (FightMateStands(who) && !InParty(who)) BackInParty(who);
        if (along && !GoTo({peer->world, peer->room, peer->entrance, true}))
            return Log("roam: the fight is over, along to the scene after it");
        static WentDown down;
        if (down.Frame(peer, mine)) Notice(name, "is down", FightBoss() ? "heal them to get them up" : nullptr, nowMs + kDownMs);
    } else {
        if (joined) CameOrWent(name, false);
        joined = atEvent = offer = false;
    }

    static MateBack back[2];
    for (int who = 1; who <= 2; ++who) {  // Donald, Goofy
        if (back[who - 1].Frame(FightMateStands(who), InParty(who), mine.field && !mine.event && !(Now(kInCutscene) & kEventBit) && FightFollows(), nowMs)) BackInParty(who);
    }
    static GuestAlong along;
    if (mine.field) {
        const bool calm = peer && peer->field && peer->world == mine.world && !mine.event && !peer->event;
        if (const int who = along.Frame(mine.world, Guest(), peer ? peer->guest : 0, calm, nowMs)) {
            Call<EnterFn>(kJoinParty)(who);
            Log("roam: guest %d is along here, as with the other player", who);
        }
    }

    g_whoJoined.Frame(mine.flags & kInRoom ? mine.world : -1, peer && peer->flags & kInRoom ? peer->world : -1);
    const bool calm = peer && peer->field && peer->hp && peer->flags & kInRoom && !peer->event && !mine.event && !(Now(kInCutscene) & kEventBit) && !CantGo(mine);
    if (g_again.Frame(calm, peer && peer->world == mine.world && peer->room == mine.room, nowMs) && !GoTo({peer->world, peer->room, peer->entrance, true}))
        return Log("roam: after Continue along to the other player, world %u room %u", peer->world, peer->room);

    Soften(mine);
    Step(peer, mine);
    Place to;
    if (peer) to = {peer->world, peer->room, peer->entrance, (peer->flags & kInRoom) != 0};
    if (g_solo && mine.flags & kInRoom) to = g_before;
    if (F6Pressed() && (peer || g_solo)) {
        if (peer && mine.field && !Now(kMenuOpen) && StoryJoin()) return Log("roam: F6: joins the scene in this room");
        const char* why = dive && !g_solo ? "the Dive to the Heart" : CantGo(mine);
        if (!why && to.known && to.world == mine.world && to.room == mine.room && (!peer || peer->set == mine.set)) why = "already there";
        else if (!why && !(why = GoTo(to))) return Log("roam: F6: going to world %u room %u", to.world, to.room);
        Log("roam: F6: not now: %s", why);
        if (std::strcmp(why, "already there") != 0) Notice("Co op", "You can not travel", "right now", nowMs + kRefusalMs);
    }
    ShowNext(mine, nowMs);
}

}  // namespace kh1coop
