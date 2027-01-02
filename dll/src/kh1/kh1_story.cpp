// Story scenes together and one story for both saves (rules: kh1_story.hpp; how KH1 does it: docs/KH1.md).
//
// Scenes: we stand before the scripts' own step (exe+0x1A2320). There a scene the other player's game started is started here
// as the game itself starts one. The faster player waits at the script instruction that gives the controls back, and at the end.
// PAUSE's Skip Scene sets a byte which that step takes: only the host has the choice, the friend's game does it when theirs did.
// Progress: the host's story goes out whole, in parts, when it changes and every 2 s; the friend's changes go the other way.
// Each game writes what it got only where its own scripts don't look: at the start of a load, or while the other player is in
// another room and no scene runs.
#include "kh1_story.hpp"

#include <windows.h>

#include <intrin.h>

#include <algorithm>
#include <cstdio>

#include "kh1.hpp"
#include "kh1_copy.hpp"
#include "kh1_deed.hpp"
#include "kh1_scenes.hpp"

namespace kh1coop {
namespace {

using namespace game;

constexpr int kPart = 1000, kParts = (kStoryBytes + kPart - 1) / kPart;
constexpr std::uint32_t kRepeatMs = 2000, kEditsMs = 300, kStartsMs = 100;
constexpr std::uintptr_t kSetPicked[] = {0x17D55C, 0x17D65C};  // the two calls of kSetOf that a room load makes

#pragma pack(push, 1)
struct StoryPacket {
    std::uint32_t magic;
    std::uint16_t version;
    std::uint8_t kind, part;    // kWhole: a part of the host's story; kEdits: the friend's changes
    std::uint32_t life;         // the host's playthrough: another one after each load of a save
    std::uint32_t number;       // of the story, or of the edits
    std::uint32_t answered;     // kWhole: the last edits dealt with
    std::uint8_t calm;          // kWhole: not from the middle of a scene
    std::uint16_t size;
    std::uint8_t data[kPart];
};
#pragma pack(pop)
enum : std::uint8_t { kWhole = 1, kEdits = 2 };
constexpr int kHead = sizeof(StoryPacket) - kPart;

using RunFn = std::uint64_t(__fastcall*)();
using StartFn = void(__fastcall*)(void*, std::int32_t);
using TriggerFn = void(__fastcall*)(std::int32_t, std::int32_t, void*);
using SetFn = std::int32_t(__fastcall*)(std::int32_t, std::int32_t);
RunFn g_run = nullptr;
StartFn g_start = nullptr;
SetFn g_setOf = nullptr;
TriggerFn g_trigger = nullptr;
RunFn g_giveControls = nullptr;

bool g_on = false, g_log = false;
SceneShare g_scene;
SceneGate g_gate;
bool g_together = false, g_forThem = false, g_waits = false;
std::uint32_t g_touched = 0, g_touchedAt = 0;  // a thing our player walked into
StoryMoves g_moves;  // since our player last talked to somebody
int g_own = 0;                               // SceneShare::kTalk or kOwn while such a scene runs
std::uint32_t g_talk = 0, g_talkAt = 0;      // what our player talked to last
bool g_controls = false;                     // that talk has taken the controls
bool g_walked = false, g_opens = false;      // our player has been free in this room; the scene began before that, with the room
bool g_small = false;                        // it is small talk that only our player is in
// Their scene out of a talk: our player talks to the same one here, and the talk starts it. One number can be several scenes, by whom
// they talked to (Riku and Kairi on the beach are both scene 2).
int g_talksFor = 0;
std::uint32_t g_talksSince = 0;
constexpr std::uint32_t kTalksMs = 1500;     // it starts nothing here: then by its number
bool g_byTalk = false;                       // our player started the scene that runs by talking to somebody or examining something
JoinAsk g_join;                              // they started a scene in our room and wait for our player to join
bool g_hidden = false;                       // we took "can be skipped" from the friend's PAUSE
std::uint8_t g_skips = 0, g_skipsSeen = 0;
bool g_tookCamera = false, g_hidHud = false; // by the scripts, as our scene started
int g_withThem = 0, g_skipNow = 0;           // the scene we have been in together; the one the host skipped
int g_lastWorld = -1;                        // where we last stood; -1 = the title screen
std::uint32_t g_scenePlace = 0;              // where our last scene was: world << 8 | room

// Progress
std::uint32_t g_life = 0, g_number = 0, g_sentAt = 0, g_answered = 0;
std::uint8_t g_sent[kStoryBytes];             // host: what went out last
std::vector<StoryEdit> g_edits;               // host: to be taken
std::uint32_t g_editsNumber = 0;
bool g_fresh = true;                          // a save was loaded since we last looked
StoryFriend g_share;                          // friend
std::uint8_t g_theirs[kStoryBytes], g_coming[kStoryBytes];
bool g_haveTheirs = false;
StoryCalm g_calm;                             // ours
std::uint8_t g_theirCalm[kStoryBytes];        // friend: the host's, the last from outside a scene
std::uint32_t g_theirCalmLife = 0, g_theirCalmAnswered = 0;
std::uint32_t g_theirLife = 0, g_theirNumber = 0, g_theirAnswered = 0, g_comingNumber = 0, g_comingLife = 0, g_comingParts = 0;
std::uint32_t g_ownOk = 0;                    // friend: the playthrough whose story the player agreed to
bool g_ask = false;

std::uint32_t Now(std::uintptr_t at) { return Read<std::uint32_t>(Exe() + at); }
int Event() {
    const int number = static_cast<int>(Now(kEventNumber));
    return number && WalkScene(Now(kWorld), Now(kRoom), Now(kRoomSet), number) ? 0 : number;
}
bool InTrial() { return Trial(Now(kWorld), Now(kRoom), Now(kRoomSet), Event()); }
bool PlayedHere() { return Played(Now(kWorld), Now(kRoom), Event()) && (Now(kWorld) != 4 || InTrial()); }
bool InPlay() { const std::uint32_t m = Now(kAppMode); return m == kModeRoom || m == 7 || m == 9 || m == kModeLand || m == 11; }

struct Piece { std::uintptr_t at; int from, size; };
constexpr Piece kPieces[] = {{kStoryA, 0, kStoryASize}, {kStoryB, kStoryASize, kStoryBSize}, {kRoomSets, kStoryASize + kStoryBSize, kRoomSetsSize}, {kRaftName, kStoryHosts, kRaftNameSize}};
static_assert(kStoryASize + kStoryBSize + kRoomSetsSize + kRaftNameSize == kStoryBytes);

void Get(std::uint8_t* story) {
    for (const Piece& p : kPieces) std::memcpy(story + p.from, reinterpret_cast<const void*>(Exe() + p.at), p.size);
}
void Put(const std::uint8_t* story) {  // from the other player: Continue doesn't take it back
    for (const Piece& p : kPieces) {
        StoryToCopy(reinterpret_cast<const std::uint8_t*>(Exe() + p.at), story + p.from, reinterpret_cast<std::uint8_t*>(Exe() + p.at - kSaved + kSavedCopy), p.size);
        std::memcpy(reinterpret_cast<void*>(Exe() + p.at), story + p.from, p.size);
    }
}

// In the Dive to the Heart each player answers for themselves (weapon, questions: how their Sora will grow), so the story's bytes
// are never shared there; its scenes are, but for those choices (OwnPick, OwnDive). Whoever has chosen first waits for the other.
std::uint32_t g_theirDive = 0;  // the rooms of it the other player has been in, a bit each; 0 = they aren't in it
void DiveFrame(const Pose* peer) {
    if (!peer || !(peer->flags & (kInRoom | kLoadingNow))) return;  // (between two rooms)
    if (peer->world != kDive || peer->room > 31) g_theirDive = 0;
    else if (!peer->room) g_theirDive = 1;
    else g_theirDive |= 1u << peer->room;
}
bool InDive(const Pose* p) { return p && p->flags & kInRoom && p->world == kDive; }

// A new game's movie, before anything is asked: the one scene there that the host skips for both.
constexpr int kOpening = 1;
bool Opening() { return Now(kWorld) == kDive && !Now(kRoom) && Event() == kOpening; }

const Pose* Peer() { return LinkPeerAgeMs() < 2000 ? LinkNewest() : nullptr; }

constexpr std::uint32_t kContinueMs = 3000;
std::uint32_t g_continuedAt = 0 - kContinueMs;  // our player's last Continue

// Brings both stories together; only at a moment when no script of ours is looking.
void Settle(const char* when, bool calm = false) {
    if (!g_on || !InPlay() || OverLoading()) return;
    std::uint8_t story[kStoryBytes];
    Get(story);
    if (LinkHost()) {
        if (g_edits.empty()) return;
        bool old = false;  // the friend saw something again that our story is past: none of it counts
        for (const StoryEdit& e : g_edits) old |= e.at >= kStoryFar && e.at < kStoryFarEnd && e.is < story[e.at];
        int n = 0;
        std::uint8_t was[kStoryBytes];
        std::memcpy(was, story, kStoryBytes);
        for (const StoryEdit& e : g_edits) n += !old && TakeEdit(story, e);
        if (n && AllGorillas(story)) Log("story: all five gorillas are safe, the last two at the same time");
        if (n) Put(story), DropsLate(was, story);
        Log("story: %d of the other player's %zu changes taken, %s%s", n, g_edits.size(), when, old ? " (an old scene)" : "");
        g_edits.clear();
        g_answered = g_editsNumber;
        return;
    }
    if (!g_share.On() || !g_haveTheirs || (calm && g_theirCalmLife != g_theirLife)) return;
    std::uint8_t was[kStoryBytes];
    std::memcpy(was, story, kStoryBytes);
    if (const int n = g_share.Take(story, calm ? g_theirCalm : g_theirs, calm ? g_theirCalmAnswered : g_theirAnswered)) {
        Put(story);
        DropsLate(was, story);
        Log("story: %d bytes from the host, %s", n, when);
    }
}

// Our player talks to somebody, and it is no scene with a number.
bool JustTalks() { return !Event() && !g_own && g_controls && OnesOwnTalk(g_talk); }

int SceneId() { return Event() ? Event() : g_own; }

// A scene can end with the player still held: whatever started it (a chest) lets go of him a moment later. Started for the other
// player's sake there is no such thing here, and ours stood still for good (the crate in the Dive, 2027-01-01).
bool g_theirsRan = false;  // the last scene was one of those
void LetGo() {
    static int frames = 0;
    if (Now(kLoading)) return void(g_theirsRan = false);
    if (!g_theirsRan || Event() || Now(kInCutscene)) return void(frames = 0);
    if (++frames < 15) return;
    frames = 0, g_theirsRan = false;
    const std::uintptr_t sora = Read<std::uintptr_t>(Exe() + kSoraActor);
    const std::uint32_t held = sora ? Read<std::uint32_t>(sora + kNotMine) : 0;
    if (!(held & 3) || Down()) return;
    Write<std::uint32_t>(sora + kNotMine, held & ~3u);
    Log("story: our player was still held after their scene: let go");
}

// The Dive locks items and talking, and each opens by a lesson of one's own: whoever first walks up to the door, whoever picks
// something up. Brought along past it, a player could never talk to the three who ask (2027-01-01): the door's scene opens one,
// the rooms after it both.
void Unlock() {
    if (Now(kLoading)) return;
    if (Now(kWorld) != kDive) {
        const std::uintptr_t all = InPlay() ? Read<std::uintptr_t>(Exe() + kCharacters) : 0;
        if (!all) return;
        const Pose* peer = Peer();
        const std::uint32_t locked = Read<std::uint32_t>(all + kLocked), left = StillLocked(locked, peer && peer->field && peer->world != kDive, peer ? peer->locked : 0);
        if (left == locked) return;
        Write<std::uint32_t>(all + kLocked, left);
        return Log("story: what was locked is open: %X > %X", locked, left);
    }
    const std::uint32_t room = Now(kRoom), open = room == 4 || room == 5 ? 0x30 : room == 2 && Event() >= 4 ? 0x20 : 0;
    const std::uintptr_t all = open ? Read<std::uintptr_t>(Exe() + kCharacters) : 0;
    const std::uint32_t locked = all ? Read<std::uint32_t>(all + kLocked) : 0;
    if (!(locked & open)) return;
    Write<std::uint32_t>(all + kLocked, locked & ~open);
    Log("story: talking%s opened: the lesson was the other player's", open & 0x10 ? " and items" : "");
}

// Scenes without a number: known by PAUSE offering to skip them.
void FollowOwn() {
    const std::uint32_t now = GetTickCount();
    if (Event() || Now(kLoading)) return void(g_own = 0);
    if (Now(kInCutscene) & kEventBit) {
        g_controls = true;
        if (g_own) return;
        const bool moves = g_talk && NoNumbers(Now(kWorld)) && g_moves.Moved(reinterpret_cast<const std::uint8_t*>(Exe() + kStoryA));
        if (!moves && (!(Now(kScriptMore) & 1) || OnesOwnTalk(g_talk))) return;
        g_own = g_talk ? SceneShare::kTalk : SceneShare::kOwn;
        g_byTalk = g_talk != 0;
        if (g_talk) g_scene.Started(g_own, false, 0);
        Log("story: %s of world %u room %u %s: a scene", g_talk ? "a talk" : "the opening", Now(kWorld), Now(kRoom), moves ? "moves the story" : "can be skipped");
    } else if (g_controls || now - g_talkAt > 2000) {
        g_own = 0, g_talk = 0, g_controls = false;
    }
}

// Before their round of a match can start here: its enemies' files, which the scene between the rounds would have loaded.
bool CatchUp(int round, int& loadedFor) {
    if (round == kMatchWon) return true;  // that very scene: it goes on by itself
    const int group = FightGroup();
    if (group <= 0) return !group;
    if (loadedFor == round) return !(Now(kScriptState) & kGroupLoads);
    if (Call<int(__fastcall*)(std::uintptr_t)>(kFilesBusy)(0)) return false;
    Call<void(__fastcall*)()>(kFreeFiles)();
    Write<std::uint32_t>(Exe() + kScriptState, Now(kScriptState) | kGroupLoads);
    Call<void(__fastcall*)(int, std::uintptr_t)>(kLoadGroup)(group, Exe() + kGroupLoaded.at);
    loadedFor = round;
    Log("story: the enemies of round %d (group %d) load", round, group);
    return false;
}

bool Holds() {
    const Pose* peer = Peer();
    const int id = SceneId();
    if (!g_on || !id) return false;
    const bool wait = g_scene.Holds(id, g_together, peer ? peer->event : 0, peer ? peer->eventPlaces : 0, GetTickCount(), id == kMatchWon);
    if (g_waits && !wait) Log("story: scene %d goes on (waited %u ms)", id, g_scene.LastHeldMs());
    return g_waits = wait;
}

// A scene one player sets off has its camera and who talks in it where that player stands: ours goes there too, and whoever they
// talked to turns to them, or the picture shows an empty beach (the raft's name, 2027-01-01).
Pose g_theyStood = {};  // as they last walked around
void Turn(std::uintptr_t actor, float yaw) {  // the game works the angle out from the direction
    Write<float>(actor + kForward, std::sin(yaw)), Write<float>(actor + kForward + 8, std::cos(yaw));
    Write<float>(actor + kYaw, yaw), Write<float>(actor + kYawWanted, yaw);
}
void StandWhereTheyDid() {
    CloseSigns();
    constexpr float kTalks = 200;  // from the one who is talked to
    constexpr std::uint32_t kPeople = 2;  // the upper half of their ids
    const auto sora = Read<std::uintptr_t>(Exe() + kSoraActor);
    if (!sora || g_theyStood.world != Now(kWorld) || g_theyStood.room != Now(kRoom)) return;
    const Pose& p = g_theyStood;
    Write<float>(sora + kPos, p.x), Write<float>(sora + kPos + 4, p.y), Write<float>(sora + kPos + 8, p.z);
    Turn(sora, p.yaw);
    std::uintptr_t who = 0;
    float nearest = kTalks;
    for (int i = 0; i < kActorCount; ++i) {
        const std::uintptr_t a = Exe() + kActors + static_cast<std::uintptr_t>(i) * kActorSize;
        if (a == sora || a == PartnerActor() || (Read<std::uint32_t>(a + kStatus) & 3) != 1 || Read<std::uint32_t>(a + kId) >> 16 != kPeople) continue;
        const float dx = Read<float>(a + kPos) - p.x, dz = Read<float>(a + kPos + 8) - p.z, away = std::hypot(dx, dz);
        if (away >= nearest || std::fabs(Read<float>(a + kPos + 4) - p.y) > kTalks || std::fabs(WrapAngle(std::atan2(dx, dz) - p.yaw)) > 1.0f) continue;  // they look at them
        nearest = away, who = a;
    }
    if (who) {
        const float yaw = std::atan2(p.x - Read<float>(who + kPos), p.z - Read<float>(who + kPos + 8));
        Turn(who, yaw), Turn(sora, WrapAngle(yaw + 3.14159265f));
    }
    Log("story: our player stands where the other one started it, with %X", who ? Read<std::uint32_t>(who + kId) : 0);
}

// Ours of a played scene is over while the other player still runs: the film after it waits for them.
bool g_played = false, g_playWaits = false;
std::uint32_t g_playSince = 0;
bool WaitsForTheirs(const Pose* peer) {
    if (InTrial()) return g_playWaits = false;  // one choice ends it for both
    if (PlaysInScene()) return g_played = true, g_playWaits = false;
    const bool over = g_played && PlayedHere() && !Now(kLoading);
    const bool wait = over && g_together && peer && peer->event == Event() && peer->field;
    if (!over) g_played = false;
    if (wait && !g_playWaits) g_playSince = GetTickCount(), Log("story: scene %d: ours is over, the other player still plays", Event());
    if (!wait && over) g_played = false, Log("story: scene %d: both are done", Event());
    return g_playWaits = wait;
}

// What one player does to a thing of the room for good, the other game does too (kh1_deed.hpp).
using PromptFn = std::uint32_t(__fastcall*)(std::uintptr_t, std::uint64_t, std::int32_t);
PromptFn g_prompt = nullptr;
DeedWatch g_deed;
DeedQueue g_deeds;
Deed g_lastDeed = {};
bool g_deedForThem = false;
const std::uint8_t* Stands() { return reinterpret_cast<const std::uint8_t*>(Exe() + kStoryB); }

// Is what the thing does then for both? Read from its own script.
bool DeedOfBoth(std::uint32_t id, int entry) {
    const int n = static_cast<int>(Now(kRoomThreadCount));
    for (int i = 0; i < n && i < 128; ++i) {
        const std::uintptr_t t = Exe() + kRoomThreads + static_cast<std::uintptr_t>(i) * kThreadSize;
        if (Read<std::uint32_t>(t + kThreadOf) != id) continue;
        const auto code = Read<std::uintptr_t>(t + kThreadCode);
        const std::uint32_t at = Read<std::uint32_t>(t + entry);
        if (!code || at > 0x8000) return false;
        for (std::uint32_t k = at; k < at + 2000; ++k) {
            const std::uint32_t word = Read<std::uint32_t>(code + k * 4);
            if (word >> 24 == 5) return k > at;
            if (OwnDeed(word)) return false;
        }
        return false;
    }
    return false;
}

void DeedBegins(std::uint32_t id, std::int32_t how) {
    if (!g_on || g_deedForThem || !DeedWorld(Now(kWorld)) || Event() || Now(kLoading) || (id >> 16 != 4 && id >> 16 != 5)) return;
    if (DeedOfBoth(id, how == kDeedHit ? kThreadOnHit : kThreadOnPrompt)) g_deed.Begin(id, how, Stands(), GetTickCount());
}

std::uint32_t __fastcall HookPrompt(std::uintptr_t actor, std::uint64_t two, std::int32_t command) {
    if (command >= 0) DeedBegins(Read<std::uint32_t>(actor + kId), command);
    return g_prompt(actor, two, command);
}

void DeedFrame(const Pose* peer, bool free) {
    if (Now(kLoading) || Event()) g_deed.End();
    if (g_deed.Frame(Stands(), Now(kInCutscene) & kEventBit, GetTickCount(), &g_lastDeed)) {
        g_lastDeed.world = static_cast<std::uint8_t>(Now(kWorld)), g_lastDeed.room = static_cast<std::uint8_t>(Now(kRoom)), g_lastDeed.set = static_cast<std::uint8_t>(Now(kRoomSet));
        Log("story: our player changed %X for good (command %d, byte %X bits %X)", g_lastDeed.id, g_lastDeed.how, g_lastDeed.at, g_lastDeed.bits);
    }
    if (!peer) return g_deeds.Silent();
    g_deeds.Heard(peer->deed);
    Deed d;
    if (!free || Down() || !g_deeds.Next(Now(kWorld), Now(kRoom), Now(kRoomSet), Stands(), &d)) return;
    std::uintptr_t thing = 0;
    for (int i = 0; i < kActorCount && !thing; ++i) {
        const std::uintptr_t a = Exe() + kActors + static_cast<std::uintptr_t>(i) * kActorSize;
        if ((Read<std::uint32_t>(a + kStatus) & 3) == 1 && Read<std::uint32_t>(a + kId) == d.id) thing = a;
    }
    Log("story: %X changes here as well, as the other player did it (command %d)%s", d.id, d.how, thing ? "" : ": it isn't here");
    if (!thing || !DeedOfBoth(d.id, d.how == kDeedHit ? kThreadOnHit : kThreadOnPrompt)) return;
    g_deedForThem = true;
    if (d.how == kDeedHit) g_trigger(static_cast<std::int32_t>(d.id), 4, nullptr);
    else if (d.how >= 0) g_prompt(thing, 0, d.how);
    g_deedForThem = false;
}

StruckShare g_struck;
// The script of a thing in this room that waits for that kind of hit, 0 = it doesn't.
std::uintptr_t StruckThread(std::uint32_t id, std::uint32_t kind) {
    const int n = static_cast<int>(Now(kRoomThreadCount));
    for (int i = 0; i < n && i < 128; ++i) {
        const std::uintptr_t t = Exe() + kRoomThreads + static_cast<std::uintptr_t>(i) * kThreadSize;
        if (Read<std::uint32_t>(t + kThreadOf) != id) continue;
        const auto code = Read<std::uintptr_t>(t + kThreadCode);
        const std::uint32_t at = Read<std::uint32_t>(t + kThreadOnStruck);
        if (!code || at > 0x8000) return 0;
        return WantsKind([&](std::uint32_t k) { return Read<std::uint32_t>(code + (at + k) * 4); }, kind) ? t : 0;
    }
    return 0;
}
void StruckHere(std::uint32_t id) {  // ours, just now
    if (!g_on || g_deedForThem || !StruckWorld(Now(kWorld)) || Event() || Now(kLoading) || id >> 16 != 4) return;
    for (std::uint32_t kind = 2; Spell(kind); ++kind)
        if (const std::uintptr_t t = StruckThread(id, kind); t && Read<std::uint32_t>(t + kThreadKind) == kind) {
            g_struck.Did(Now(kWorld), Now(kRoom), Now(kRoomSet), id, kind);
            Log("story: our player's spell (%u) struck %X", kind, id);
        }
}
void Strike(std::uint32_t id, std::uint32_t kind) {  // a hit of the other player's
    alignas(16) static std::uint8_t hit[0x100], info[0x40];
    std::memcpy(hit + kHitKindOf, &kind, 4);
    const std::uint32_t handle = Call<std::uint32_t(__fastcall*)(std::uintptr_t)>(kHandleOf)(reinterpret_cast<std::uintptr_t>(hit));
    std::memcpy(info + kHitHandle, &handle, 4);
    g_deedForThem = true;
    g_trigger(static_cast<std::int32_t>(id), kTriggerStruck, info);
    g_deedForThem = false;
}

void StruckFrame(const Pose* peer) {
    if (!peer) return g_struck.Silent();
    std::uint32_t id = 0, kind = 0;
    if (!g_struck.Next(peer->struck, Now(kWorld), Now(kRoom), Now(kRoomSet), !Event() && !Now(kLoading) && !(Now(kInCutscene) & kEventBit), &id, &kind) ||
        !StruckWorld(Now(kWorld)) || !StruckThread(id, kind)) return;
    Log("story: %X is struck here as well, by the other player's spell (%u)", id, kind);
    Strike(id, kind);
}

// The hits on the black fruit in the Climbing Trees.
FruitShare g_fruit;
bool AtFruit() { return Now(kWorld) == 5 && Now(kRoom) == 6 && Now(kRoomSet) == 1 && Read<std::uint8_t>(Exe() + kStoryA + 0x905) == 70; }
void FruitFrame(const Pose* peer) {
    if (!AtFruit() || Now(kLoading) || Event()) return g_fruit.Forget();
    const std::uintptr_t at = Exe() + kRoomVars + static_cast<std::uintptr_t>(kFruitHits) * 4;
    const std::int32_t was = Read<std::int32_t>(at), is = g_fruit.Frame(was, g_together && peer != nullptr, peer ? peer->cranks[0] : 0);
    if (is == was && !g_fruit.breaks) return;
    Write<std::int32_t>(at, is);
    Log("story: the black fruit: %d > %d by the other player%s", was, is, g_fruit.breaks ? ", and it breaks" : "");
    if (g_fruit.breaks) Strike(kFruit, 1);
}

CrankShare g_cranks;
void CrankFrame(const Pose* peer) {
    constexpr std::uint32_t kCourt = 3, kTrialSet = 1;
    if (Now(kWorld) != 4 || Now(kRoom) != kCourt || Now(kRoomSet) != kTrialSet || Now(kLoading) || Event()) return g_cranks.Forget();
    const auto var = [](int number) { return Exe() + kRoomVars + static_cast<std::uintptr_t>(number) * 4; };
    std::int32_t is[CrankShare::kParts], was[CrankShare::kParts];
    for (int i = 0; i < CrankShare::kParts; ++i) is[i] = was[i] = Read<std::int32_t>(var(kCrankVars[i]));
    if (!g_cranks.Frame(is, g_together && peer && !peer->event, peer ? peer->cranks : nullptr)) return;
    for (int i = 0; i < CrankShare::kParts; ++i)
        if (is[i] != was[i]) Write<std::int32_t>(var(kCrankVars[i]), is[i]), Log("story: the tower's part %d: %d > %d by the other player", i, was[i], is[i]);
    if (!Now(kRoomVars + kCrankState * 4)) Write<std::uint32_t>(var(kCrankState), 1);
}

using CommandFn = std::uint64_t(__fastcall*)(std::uintptr_t);
using AnswerFn = void(__fastcall*)(std::int32_t);
CommandFn g_random = nullptr, g_ask58 = nullptr;
AnswerFn g_answer = nullptr;
TrialDice g_dice;
bool g_diceCold = false;       // until both are at the trial's start
std::uint8_t g_pick = 0;       // the box chosen here, its id's low byte
std::uint8_t g_wish = 0;       // the friend's, until the host's game has it
std::uint32_t g_askedBy = 0;   // whose question is open, or was last
bool g_theirPick = false;      // g_pick is the other player's
bool g_pickForThem = false;    // the question that comes now has been answered by the other player

std::uint64_t __fastcall HookRandom(std::uintptr_t thread) {
    if (!g_on || !InTrial()) return g_random(thread);
    if (g_diceCold) {  // both are at the start of it: the host's count of scenes is known to both
        const Pose* peer = Peer();
        g_dice.Seed(!LinkHost() && g_together && peer ? peer->eventCount : g_scene.count), g_diceCold = false;
    }
    const std::uintptr_t top = thread + kThreadStack + static_cast<std::intptr_t>(Read<std::int32_t>(thread + kThreadTop)) * 4;
    Write<std::int32_t>(top, g_dice.Throw(Read<std::int32_t>(top)));
    return 2;
}

std::uint64_t __fastcall HookAsk(std::uintptr_t thread) {
    g_askedBy = Read<std::uint32_t>(thread + kThreadOf);
    return g_ask58(thread);
}

void __fastcall HookAnswer(std::int32_t line) {
    if (g_pickForThem && g_askedBy == (0x40000u | g_pick)) {
        g_pickForThem = false, line = 1;
    } else if (g_on && InTrial() && TrialBox(g_askedBy) && line == 1) {
        // Two at the same moment: the host's counts. So the friend's yes is a no here until the host's game has chosen that box as well.
        const bool asks = !LinkHost() && g_together && Peer();
        (asks ? g_wish : g_pick) = static_cast<std::uint8_t>(g_askedBy);
        Log("story: trial: our player chose %X%s", g_askedBy, asks ? ", the host hears of it" : "");
        if (asks) line = 2;
    }
    g_answer(line);
}

void TrialFrame(const Pose* peer) {
    if (Now(kLoading) || Now(kWorld) != 4 || Now(kRoom) != 3) return void((g_pick = g_wish = 0, g_pickForThem = g_theirPick = false));
    // The other player has chosen: what is left to read or to answer here goes by itself, as if our player pressed. Yes for that
    // box, no for any other; then the verdict, in both games.
    const std::uint8_t theirs = g_theirPick ? g_pick : !g_pick && g_together && peer ? peer->pick : 0;
    if (theirs && InTrial() && !PlaysInScene()) {
        if (TrialBox(g_askedBy) && Now(kQuestionOpen) & 1) Write<std::int32_t>(Exe() + kQuestionRow, g_pickForThem && g_askedBy == (0x40000u | theirs) ? 0 : 1);
        Write<std::uint32_t>(Exe() + kTextPressed, Now(kTextPressed) | 1);
        return;
    }
    if (!InTrial() || g_pick || g_pickForThem || !g_together || !peer || !peer->pick || !PlaysInScene() || Down()) return;
    const std::uint32_t id = 0x40000 | peer->pick;
    for (int i = 0; TrialBox(id) && i < kActorCount; ++i) {
        const std::uintptr_t a = Exe() + kActors + static_cast<std::uintptr_t>(i) * kActorSize;
        if ((Read<std::uint32_t>(a + kStatus) & 3) != 1 || Read<std::uint32_t>(a + kId) != id) continue;
        g_pick = peer->pick, g_pickForThem = g_theirPick = true;
        Log("story: trial: %X, as the other player chose", id);
        constexpr std::int32_t kExamine = 85;
        return void(g_prompt(a, 0, kExamine));
    }
}

// At the very end of a scene the game has given the controls back already: who waits there for the other player stands still, as
// anywhere else a wait is on the screen (playtest 2027-01-01). Only what we took is given back.
void StandStill(bool on) {
    static std::uintptr_t who = 0;
    static std::uint32_t took = 0;
    const auto sora = Read<std::uintptr_t>(Exe() + kSoraActor);
    if (on && sora && !Down()) {
        const std::uint32_t v = Read<std::uint32_t>(sora + kNotMine);
        if (who != sora) who = sora, took = 0;
        if (~v & 3) took |= ~v & 3, Write<std::uint32_t>(sora + kNotMine, v | 3);
    } else if (!on && who) {
        if (who == sora && took) Write<std::uint32_t>(sora + kNotMine, Read<std::uint32_t>(sora + kNotMine) & ~(Down() ? took & ~1u : took));
        who = 0, took = 0;
    }
}

std::uint64_t __fastcall HookRun() {
    if (!g_waits) StandStill(false);
    if (!g_on || Now(kScriptState) & kScriptsStop) return g_run();
    if (Now(kLoading)) g_hidden = false;
    if (g_hidden) Write<std::uint32_t>(Exe() + kScriptMore, Now(kScriptMore) | 1);
    g_hidden = false;
    FollowOwn();
    LetGo();
    Unlock();
    const Pose* peer = Peer();
    if (!Event()) g_small = false;
    const int id = g_small ? 0 : SceneId(), theirs = peer && peer->flags & kInRoom ? peer->event : 0;
    if (peer && peer->field && g_together) g_theyStood = *peer;
    if (id) g_scenePlace = Now(kWorld) << 8 | Now(kRoom);
    else g_withThem = 0, g_waits = false;
    // Theirs after the choice is no reason to end ours.
    int start = g_scene.Frame(id, g_together, AfterPick(Now(kWorld), Now(kRoom), theirs) ? 0 : theirs, peer ? peer->eventCount : 0);
    const auto asks = [&](int scene) {  // (a race or a trial begins for both out of the talk before it)
        return scene && Now(kWorld) != kDive && !Played(Now(kWorld), Now(kRoom), scene) && !InMatch() && !WalkScene(Now(kWorld), Now(kRoom), Now(kRoomSet), scene);
    };
    {
        const auto sora = Read<std::uintptr_t>(Exe() + kSoraActor);
        const bool known = sora && g_theyStood.world == Now(kWorld) && g_theyStood.room == Now(kRoom);
        const float away = known ? std::hypot(Read<float>(sora + kPos) - g_theyStood.x, Read<float>(sora + kPos + 8) - g_theyStood.z) : 0;
        const bool asked = g_join.Asks();
        start = g_join.Frame(start, peer && peer->reads & 2 && asks(start), away, known ? std::fabs(Read<float>(sora + kPos + 4) - g_theyStood.y) : 0);
        if (g_join.Asks() && !asked) Log("story: they start scene %d in our room and wait for our player to join", theirs);
    }
    const bool free = !id && !g_small && !Now(kEventLoading) && !(Now(kInCutscene) & (kEventBit | 4)) && !(Now(kScriptMore) & 0x3000) &&
                      !Now(kLoading) && !Now(kMenuOpen);
    DeedFrame(peer, free && !start);
    StruckFrame(peer);
    CrankFrame(peer);
    FruitFrame(peer);
    TrialFrame(peer);
    if (!start) g_talksFor = 0;
    const bool talks = start && g_talksFor == start;
    if (talks && GetTickCount() - g_talksSince < kTalksMs) return g_run();
    if (start && free && !InRound() && !FightCastHere()) return g_run();
    if (start && start <= SceneShare::kTalk && free && !talks) Settle("before their scene", true), StandWhereTheyDid();
    if (start == SceneShare::kTalk && free) {
        g_trigger(static_cast<std::int32_t>(peer->talk & ~kKindMask), peer->talk & kKindMask ? 4 : 0, nullptr);
        g_scene.Started(start, true, peer->eventCount);
        g_own = start, g_talk = peer->talk, g_talkAt = GetTickCount(), g_controls = false, g_byTalk = false;
        Log("story: talking to %X, as the other player does", g_talk);
    } else if (start && start < SceneShare::kTalk && free && !talks && peer->reads & 2 && peer->talk) {
        Log("story: talking to %X for scene %d, as the other player does", peer->talk & ~kKindMask, start);
        g_talksFor = start, g_talksSince = GetTickCount();
        g_trigger(static_cast<std::int32_t>(peer->talk & ~kKindMask), peer->talk & kKindMask ? 4 : 0, nullptr);
    } else if (start && start < SceneShare::kTalk && free) {
        g_forThem = true;
        if (peer->talk) Write<std::uint32_t>(Exe() + kEventStarter, peer->talk & ~kKindMask);
        Call<StartFn>(kStartEvent)(Read<void*>(Exe() + kRoomScript), start);
        if (peer->talk) Write<std::uint32_t>(Exe() + kScriptMore, Now(kScriptMore) | kStartedAt);
        g_forThem = false, g_theirsRan = Event() != 0;
        if (peer->holds & 64 && Event() && !(Now(kScriptMore) & kCameraTaken)) {
            Call<std::uint64_t(__fastcall*)(std::uintptr_t)>(kTakeCamera)(Exe() + kEventThread);
            g_tookCamera = true;
            Log("story: with the scripts' camera, as in the other game");
        }
        if (peer->holds & 128 && Event()) Write<std::uint32_t>(Exe() + kStateFlags, Now(kStateFlags) | kHudHidden), g_hidHud = true;
        return 0;
    }
    // A match in the arena is one program per round. Whoever comes to one that goes on begins with the first round, whose enemies
    // aren't there any more: straight to the round the other player is in.
    static int other = 0, loadedFor = 0;
    const bool behind = g_together && FightFollows() && InMatch() && peer && (peer->field || theirs == kMatchWon) && theirs &&
                        theirs < kMatchLeft && theirs != Event();
    other = behind ? other + 1 : 0;
    if (!behind) loadedFor = 0;
    if (other > 2 * SceneShare::kGraceFrames && CatchUp(theirs, loadedFor)) {
        Log("story: they are in %d of this match, not in %d", theirs, Event());
        other = 0;
        g_start(Read<void*>(Exe() + kRoomScript), theirs);
        g_scene.Started(theirs, true, peer->eventCount);
        return 0;
    }
    static MatchLate late;
    static bool stays = false;
    const bool first = Now(kWorld) == 11 && Now(kRoom) == 2 && !Now(kRoomSet) && !Now(kLoading);
    const bool stay = late.Holds(first && InRound() ? Event() : 0, first ? theirs : 0, peer && peer->field, first && g_together && FightFollows());
    if (stay != stays) Log("story: match %d %s (they are in %d)", Event(), stay ? "waits" : "goes on", theirs);
    stays = stay;
    if (stay) return 0;
    if (Now(kLoading)) g_walked = false;
    else if (free && Read<std::uintptr_t>(Exe() + kSoraActor)) g_walked = true;
    // Many never say that they can be skipped (Cid's first words): one that opens a room, or that moves the story.
    const bool story = g_own == SceneShare::kTalk && NoNumbers(Now(kWorld)) || Event() && Now(kInCutscene) & kEventBit && Now(kWorld) != kDive && (g_opens || MovesStory(Now(kWorld), Now(kRoom), Now(kRoomSet), Event()));
    const bool talked = g_together && asks(id) && g_byTalk;  // JoinAsk, in the other game
    static bool held = false;
    const bool after = AfterPick(Now(kWorld), Now(kRoom), id), played = PlayedHere();
    static int was = 0;
    if (played && id != was) g_gate.Anew();
    was = id;
    // In the same scene already is enough: some can be skipped only after a text, which each player reads at their own pace.
    const bool missed = OpeningMissed(id && ((!g_walked && !g_byTalk) || FightCatchesUp()) && !Now(kLoading), peer && peer->world == Now(kWorld) && peer->room == Now(kRoom) && peer->set == Now(kRoomSet),
                                      peer && peer->field && !peer->event && peer->hp, peer && (WaitsAtBoss(peer->flags, peer->event) || FightTheirBoss()));
    const bool waits = g_gate.Holds(id, id && !missed && (after || played || story || talked || Now(kScriptMore) & 1) && !Now(kLoading) && !InMatch() && !OwnDive(Now(kWorld), Now(kRoom)) && !OwnPick(Now(kWorld), Now(kRoom), id),
                                    peer && peer->flags & (kInRoom | kLoadingNow) && (peer->world == kDive) == (Now(kWorld) == kDive), g_together, peer && (theirs == id || (peer->holds & 16 && !after && !played)), GetTickCount(), after || talked || (played && theirs) || (peer && !theirs && !peer->field && peer->hp));
    if (waits != held) Log("story: scene %d: %s%s", id, waits ? "waiting at its start for the other player" : "on from its start: ", waits ? "" : g_gate.Why());
    held = waits;
    if (waits || WaitsForTheirs(peer)) return 0;
    const bool ends = Event() && Now(kEventThread + kThreadFlags) & kThreadOver;
    const bool still = ends && Holds();
    StandStill(still);
    if (still) return 0;

    if (id && g_together && theirs == id) g_withThem = id;
    const bool can = id && Now(kScriptMore) & 1;
    if (LinkHost()) {
        if (can && Read<std::uint8_t>(Exe() + kSkipWanted)) ++g_skips, Log("story: scene %d: skipped", id);
    } else if (id && g_skipNow == id && can) {
        Write<std::uint8_t>(Exe() + kSkipWanted, 1);
        g_skipNow = 0;
        Log("story: scene %d: skipped, as the host did", id);
    }
    static bool past = false;
    if (!missed) past = false;
    else if (!past && can) {
        Write<std::uint8_t>(Exe() + kSkipWanted, 1);
        past = true;
        Log("story: scene %d: skipped, they are in the boss fight after it already", id);
    }
    const std::uint64_t r = g_run();
    if (!LinkHost() && id && g_together && theirs == id && SceneId() == id && Now(kScriptMore) & 1) {  // the host decides
        Write<std::uint32_t>(Exe() + kScriptMore, Now(kScriptMore) & ~1u);
        g_hidden = true;
    }
    return r;
}

void __fastcall HookStart(void* script, std::int32_t number) {
    const int before = Event();
    const bool forThem = g_forThem || (number && !before && number == g_talksFor);
    if (number && !before) g_tookCamera = Now(kScriptMore) & kCameraTaken, g_hidHud = (Now(kStateFlags) & kHudHidden) == kHudHidden;
    if (g_on && Trial(Now(kWorld), Now(kRoom), Now(kRoomSet), number)) g_pick = g_wish = 0, g_pickForThem = g_theirPick = false, g_diceCold = true;
    g_start(script, number);
    g_hidden = false;
    if (!g_on || !number || before == number || WalkScene(Now(kWorld), Now(kRoom), Now(kRoomSet), number)) return;
    const Pose* peer = Peer();
    if (!before) g_opens = !g_walked && !forThem, g_byTalk = !forThem && g_talk && (g_controls || GetTickCount() - g_talkAt < 2000);
    if (!before) g_small = !forThem && g_controls && OnesOwnTalk(g_talk) && SmallTalk(Now(kWorld), Now(kRoom), Now(kRoomSet), number);
    else g_small = false;
    if (g_small) return Log("story: small talk %d of world %u room %u set %u", number, Now(kWorld), Now(kRoom), Now(kRoomSet));
    if (!before) g_scene.Started(number, forThem, peer ? peer->eventCount : 0);
    else g_scene.Follows(number);
    g_scenePlace = Now(kWorld) << 8 | Now(kRoom);
    Log("story: scene %d of world %u room %u set %u starts%s", number, Now(kWorld), Now(kRoom), Now(kRoomSet),
        forThem ? " with the other player's" : "");
}

void __fastcall HookTrigger(std::int32_t id, std::int32_t kind, void* info) {
    if ((kind == 0 || kind == 4) && !(Now(kInCutscene) & kEventBit) && !Event())
        g_talk = static_cast<std::uint32_t>(id) | (kind ? kKindMask : 0), g_talkAt = GetTickCount(), g_controls = false,
        g_moves.Begins(reinterpret_cast<const std::uint8_t*>(Exe() + kStoryA));
    if (kind == 1 && id >> 16 == 4) g_touched = static_cast<std::uint32_t>(id), g_touchedAt = GetTickCount();
    if (kind == 4) DeedBegins(static_cast<std::uint32_t>(id), kDeedHit);
    g_trigger(id, kind, info);
    if (kind == kTriggerStruck) StruckHere(static_cast<std::uint32_t>(id));
    if (g_log && !Now(kLoading)) {
        static std::int32_t was[2];
        if (was[0] != id || was[1] != kind) Log("watch: trigger %X kind %d state %X more %X", id, kind, Now(kStateFlags), Now(kScriptMore));
        was[0] = id, was[1] = kind;
    }
}

// (in the trial one gets them back after every box one leaves closed: nothing to wait for)
using AskHpFn = std::uint64_t(__fastcall*)(std::uintptr_t thread);
AskHpFn g_askHp = nullptr;
std::uint64_t __fastcall HookAskHp(std::uintptr_t thread) {
    const std::uint64_t result = g_askHp(thread);
    const Pose* peer = g_on && HpAsOne(Now(kWorld)) ? Peer() : nullptr;
    if (!peer || !peer->maxHp) return result;
    const std::uintptr_t top = thread + kThreadStack + static_cast<std::intptr_t>(Read<std::int32_t>(thread + kThreadTop)) * 4;
    const std::int32_t ours = Read<std::int32_t>(top);
    const std::int32_t both = ScriptHp(ours, peer->hp, peer->world == Now(kWorld) && peer->room == Now(kRoom), (peer->flags & kInRoom) != 0);
    if (both != ours) Write<std::int32_t>(top, both);
    return result;
}

std::uint64_t __fastcall HookGiveControls() { return !InTrial() && Holds() ? kOpWait : g_giveControls(); }

std::int32_t __fastcall HookSetOf(std::int32_t world, std::int32_t room) {
    const std::uintptr_t from = reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - Exe();
    for (const std::uintptr_t at : kSetPicked)
        if (from == at) Settle("before a load"), g_walked = false;
    return g_setOf(world, room);
}

void Send(std::uint8_t kind, int part, std::uint32_t life, std::uint32_t number, const void* data, int size) {
    StoryPacket p {kStoryMagic, kVersion, kind, static_cast<std::uint8_t>(part), life, number, g_answered, g_calm.Calm(), static_cast<std::uint16_t>(size)};
    std::memcpy(p.data, data, size);
    LinkSend(&p, kHead + size);
}

// Our story as it goes out now; see StoryCalm.
const std::uint8_t* CalmFrame(std::uint32_t nowMs) {
    static std::uint8_t story[kStoryBytes];
    Get(story);
    return g_calm.Frame(story, Event() || Now(kInCutscene) & kEventBit, Now(kLoading) != 0, nowMs, g_gate.Waits());
}

void HostFrame(std::uint32_t nowMs) {
    if (!InPlay()) return void(g_fresh = true);
    if (OverLoading()) return;
    if (Now(kWorld) == kDive) return;
    if (g_fresh) g_life = nowMs | 1, g_number = 0, g_fresh = false, g_edits.clear();
    const std::uint8_t* story = CalmFrame(nowMs);
    if (!Peer() || nowMs - g_sentAt < (g_calm.Starts() ? kStartsMs : kEditsMs)) return;
    static std::uint32_t answered = 0;
    static bool calm = false;
    const bool changed = !g_number || calm != g_calm.Calm() || answered != g_answered || std::memcmp(story, g_sent, kStoryBytes) != 0;
    if (!changed && nowMs - g_sentAt < kRepeatMs) return;
    if (changed) ++g_number;
    std::memcpy(g_sent, story, kStoryBytes);
    answered = g_answered, calm = g_calm.Calm();
    g_sentAt = nowMs;
    for (int i = 0; i < kParts; ++i) Send(kWhole, i, g_life, g_number, story + i * kPart, (std::min)(kPart, kStoryBytes - i * kPart));
}

void FriendFrame(std::uint32_t nowMs) {
    if (!InPlay() || Now(kWorld) == kDive || InDive(Peer())) return g_share.Off(), void(g_ask = false);
    if (!g_haveTheirs || !Peer() || OverLoading()) return void(g_ask = false);
    if (FightCatchesUp()) return;  // our step is an earlier one for a moment, and not for the host
    const std::uint8_t* story = CalmFrame(nowMs);
    static std::uint32_t life = 0;
    if (life != g_theirLife) g_share.Off(), life = g_theirLife;
    if (!g_share.On()) {
        g_ask = g_ownOk != g_theirLife && Ahead(story, g_theirs);
        if (g_ask) return;
        g_share.Begin(story);
        Log("story: the host's from here on");
    }
    if (Now(kLoading) || !g_calm.Calm() || nowMs - g_sentAt < (g_calm.Starts() ? kStartsMs : kEditsMs)) return;
    const auto& edits = g_share.Edits(story);
    if (edits.empty() && !g_share.Undone()) return;
    static std::uint32_t told = 0;
    if (told != g_share.Number()) Log("story: %zu changes for the host", edits.size());
    told = g_share.Number();
    g_sentAt = nowMs;
    Send(kEdits, 0, g_theirLife, g_share.Number(), edits.data(), static_cast<int>(edits.size() * sizeof(StoryEdit)));
}

void LogChanges(const Pose& mine) {
    static std::uint32_t was[8];
    const std::uint32_t now[8] = {Now(kEventNumber), Now(kInCutscene), Now(kScriptMore) & 0x3FFF, Now(kScriptState) & kScriptsStop,
                                  Now(kEventLoading), Read<std::uint8_t>(Exe() + kSkipWanted), Now(kAppMode), Now(kRoomSet)};
    if (std::memcmp(was, now, sizeof(now)) != 0)
        Log("watch: %u/%u set %u: event %u (+%u) cutscene %X more %X stop %X skip %u mode %u", mine.world, mine.room, now[7], now[0],
            now[4], now[1], now[2], now[3], now[5], now[6]);
    std::memcpy(was, now, sizeof(now));
    static std::uint8_t before[kStoryBytes];
    std::uint8_t story[kStoryBytes];
    Get(story);
    char text[300];
    int n = 0, changed = 0;
    for (int i = 0; i < kStoryBytes; ++i)
        if (story[i] != before[i] && ++changed && n < 270) n += std::snprintf(text + n, sizeof(text) - n, " %X:%02X>%02X", i, before[i], story[i]);
    if (changed) Log("watch: %d story bytes:%s", changed, text);
    std::memcpy(before, story, kStoryBytes);
}

}  // namespace

bool SceneTogether() { return g_on && g_together && InScene() && SceneId() != SceneShare::kTalk && !g_small; }
std::uint32_t JustTouched() { return GetTickCount() - g_touchedAt < 1000 ? g_touched : 0; }
bool StoryTalks() { return g_on && (JustTalks() || g_small); }
void CloseSigns() {  // open, it would show the next room's text of that number for as long as our player is there
    for (int i = 0; i < kWindowCount; ++i) {
        if (!Read<std::uint8_t>(Exe() + kWindowStates + i)) continue;
        alignas(16) std::uint8_t thread[kThreadSize] = {};
        const std::int32_t number = Read<std::int8_t>(Exe() + kWindowNumbers + i);
        std::memcpy(thread + kThreadStack, &number, 4);
        Call<std::uint64_t(__fastcall*)(void*)>(kScriptClose)(thread);
        Log("story: window %d closes", number);
    }
}
bool InRound() { return InMatch() || (g_on && !(Now(kInCutscene) & kEventBit) && FirstMatches(Now(kWorld), Now(kRoom), Now(kRoomSet), Event())); }
bool InMatch() { return g_on && Event() && (Now(kInCutscene) & (kMatchBits | kEventBit)) == kMatchBits; }
bool PlaysInScene() {
    const auto sora = Read<std::uintptr_t>(Exe() + kSoraActor);
    return g_on && sora && PlayedHere() && !g_gate.Waits() && !(Read<std::uint32_t>(sora + kNotMine) & 1);
}
bool SpotPlays() { return g_together && PlayedHere(); }
bool PlayWaits() { return g_playWaits; }
bool InScene() { return SceneId() != 0 && !InMatch() && !PlaysInScene(); }

void StoryInit(bool solo) {
    g_log = GetEnvironmentVariableA("KH1COOP_STORY_LOG", nullptr, 0) != 0;
    if (solo) return;
    g_on = Hook(kRunScripts, reinterpret_cast<void*>(&HookRun), reinterpret_cast<void**>(&g_run)) &&
           Hook(kStartEvent, reinterpret_cast<void*>(&HookStart), reinterpret_cast<void**>(&g_start)) &&
           Hook(kTrigger, reinterpret_cast<void*>(&HookTrigger), reinterpret_cast<void**>(&g_trigger)) &&
           Hook(kScriptDice, reinterpret_cast<void*>(&HookRandom), reinterpret_cast<void**>(&g_random)) &&
           Hook(kAsk, reinterpret_cast<void*>(&HookAsk), reinterpret_cast<void**>(&g_ask58)) &&
           Hook(kAnswer, reinterpret_cast<void*>(&HookAnswer), reinterpret_cast<void**>(&g_answer)) &&
           Hook(kPrompt, reinterpret_cast<void*>(&HookPrompt), reinterpret_cast<void**>(&g_prompt)) &&
           Hook(kAskHp, reinterpret_cast<void*>(&HookAskHp), reinterpret_cast<void**>(&g_askHp)) &&
           Hook(kGiveControls, reinterpret_cast<void*>(&HookGiveControls), reinterpret_cast<void**>(&g_giveControls)) &&
           Hook(kSetOf, reinterpret_cast<void*>(&HookSetOf), reinterpret_cast<void**>(&g_setOf));
    if (!g_on) Log("story: OFF: each player has their own scenes and story");
}

void StoryPlace(Pose* mine) {
    mine->set = static_cast<std::uint8_t>(Now(kRoomSet));
    mine->event = mine->flags & kInRoom && !g_small && !OwnDive(mine->world, mine->room) && !OwnPick(mine->world, mine->room, SceneId()) ? static_cast<std::uint8_t>(SceneId()) : 0;
    mine->eventCount = g_scene.count;
    // Talking, examining, picking something up: the game takes the controls as for a scene, but it is nobody else's.
    const bool reads = StoryTalks() || (g_on && g_walked && !Now(kLoading) && !Event() && !g_own && Now(kInCutscene) & kEventBit);
    mine->reads = static_cast<std::uint8_t>((reads ? 1 : 0) | (SceneId() && g_byTalk ? 2 : 0));
    if (const auto all = Read<std::uintptr_t>(Exe() + kCharacters)) mine->locked = static_cast<std::uint8_t>(Read<std::uint32_t>(all + kLocked));
    mine->skips = g_skips;
    mine->deed = g_lastDeed;
    mine->struck = g_struck.ours;
    mine->pick = g_pick ? g_pick : g_wish;
    std::memcpy(mine->cranks, g_cranks.told, sizeof(mine->cranks));
    if (mine->world == 5) mine->cranks[0] = g_fruit.told;
    mine->eventPlaces = g_scene.places;
    if (Event()) mine->holds |= (g_tookCamera ? 64 : 0) | (g_hidHud ? 128 : 0);
    if (g_gate.Came()) mine->holds |= 16;
    if (g_gate.Waits() && !g_gate.Leaves()) mine->holds |= 32;
    mine->talk = g_own == SceneShare::kTalk || (Event() && g_byTalk) ? g_talk : Event() && Now(kScriptMore) & kStartedAt ? Now(kEventStarter) : 0;
}

// Another story from one frame to the next: it isn't something our player did, for the host to take over.
void StoryLoaded() {
    g_share.Off(), g_edits.clear();
    g_haveTheirs = g_ask = false, g_comingParts = 0;  // friend: what we know may be the host's from before its own load
    g_fresh = true;
    g_calm.Forget();
    DropsLoaded();
    Log("story: another save");
}

void StoryForget() {
    g_share.Off(), g_edits.clear();
    g_haveTheirs = g_ask = g_together = false;
    g_comingParts = 0, g_withThem = g_skipNow = 0;
    g_fresh = true;  // the next co-op game is another playthrough
    g_calm.Forget();
}

void StoryFrame(const Pose& mine, std::uint32_t nowMs) {
    if (g_log) LogChanges(mine);
    if (!g_on) return;
    if (!InPlay()) g_lastWorld = -1;
    else if (mine.flags & kInRoom) g_lastWorld = mine.world;
    if (Now(kAppMode) == kModeTitle) DropsLoaded();
    const Pose* peer = Peer();
    DiveFrame(peer);
    g_together = peer && peer->flags & kInRoom && mine.flags & kInRoom && peer->world == mine.world && peer->room == mine.room &&
                 peer->set == mine.set && !OwnDive(mine.world, mine.room);
    if (peer && peer->skips != g_skipsSeen) {
        g_skipNow = g_withThem ? g_withThem : Opening() && InDive(peer) ? kOpening : 0;
        g_skipsSeen = peer->skips;
    }
    if (SceneId() != g_skipNow) g_skipNow = 0;
    if (Now(kLoading)) g_own = 0, g_talk = 0, g_hidden = false;
    LinkHost() ? HostFrame(nowMs) : FriendFrame(nowMs);
    static bool loading = false;
    const bool load = Now(kLoading) != 0;
    if (load && !loading) Settle("at a load");
    else if (!load && !Event() && !(Now(kInCutscene) & kEventBit) && !(peer && peer->world == mine.world && peer->room == mine.room))
        Settle("in passing");
    loading = load;
}

void StoryHeard(const void* data, int len) {
    StoryPacket p;
    if (len < kHead || len > static_cast<int>(sizeof(p))) return;
    std::memcpy(&p, data, len);
    if (p.magic != kStoryMagic || p.version != kVersion || p.size != len - kHead) return;
    if (p.kind == kEdits && LinkHost()) {
        if (GetTickCount() - g_continuedAt < kContinueMs) return;
        if (p.life != g_life || p.number == g_answered || (!g_edits.empty() && p.number == g_editsNumber) || p.size % sizeof(StoryEdit)) return;
        g_edits.resize(p.size / sizeof(StoryEdit));
        std::memcpy(g_edits.data(), p.data, p.size);
        g_editsNumber = p.number;
        if (g_edits.empty()) g_answered = p.number;  // they have taken it back
    } else if (p.kind == kWhole && !LinkHost() && p.part < kParts && p.size == (std::min)(kPart, kStoryBytes - p.part * kPart)) {
        if (g_haveTheirs && p.life == g_theirLife && p.number <= g_theirNumber) return;
        if (p.number != g_comingNumber || p.life != g_comingLife) g_comingParts = 0, g_comingNumber = p.number, g_comingLife = p.life;
        std::memcpy(g_coming + p.part * kPart, p.data, p.size);
        g_comingParts |= 1u << p.part;
        if (g_comingParts != (1u << kParts) - 1) return;
        std::memcpy(g_theirs, g_coming, kStoryBytes);
        g_haveTheirs = true;
        g_theirLife = p.life, g_theirNumber = p.number, g_theirAnswered = p.answered;
        if (p.calm) std::memcpy(g_theirCalm, g_theirs, kStoryBytes), g_theirCalmLife = p.life, g_theirCalmAnswered = p.answered;
    }
}

// The room starts again. What the friend changed and we haven't taken yet: if they continue with us, theirs forgets it just now, and
// what still holds they tell us again.
void StoryContinued() {
    g_continuedAt = GetTickCount();
    g_edits.clear();
    g_deeds.Drop();
}

std::uint32_t SceneHeldMs() { return g_waits ? g_scene.HeldMs() : g_playWaits ? GetTickCount() - g_playSince : 0; }
bool SpotAfterPick() { return AfterPick(Now(kWorld), Now(kRoom), Event()); }
std::uint32_t SpotHeldMs() { return g_gate.Waits() ? (std::max)(1ul, GetTickCount() - g_gate.Since()) : 0; }

// The scene has taken its first steps already: the story becomes what it was before, so it is there again the next time.
void SpotLeave() {
    if (!g_gate.Waits() || g_gate.Leaves() || SpotAfterPick()) return;
    std::uint8_t before[kStoryBytes];
    const bool known = g_calm.Before() != nullptr;
    if (known) std::memcpy(before, g_calm.Before(), kStoryBytes);
    if (!known || !RoamGoBack()) return g_gate.GoOn();
    Put(before);
    g_gate.Leave();
    Log("story: back to the last room, the scene waits for both");
}

// They are still in the scene that brought us here. Not if they wait at the start of one: that is the next, and it waits for us (all
// without a number look the same; whoever came after the other into Clayton's end saw 30 s of black, 2027-01-01).
bool StillInScene(const Pose* peer) {
    if (peer && peer->world == 11 && peer->room == 2 && peer->field) return false;  // they fight in the arena: a match is a scene to the game
    return g_on && peer && peer->event && !(peer->holds & 32) && peer->event == g_scene.Last() && (static_cast<std::uint32_t>(peer->world) << 8 | peer->room) == g_scenePlace;
}

std::uint32_t ComingMs(const Pose* peer) {
    if (StillInScene(peer) && !InDive(peer)) return LoadWait::kSceneMs;
    if (g_on && Now(kWorld) == kDive) return g_theirDive && !(g_theirDive >> Now(kRoom) & 1) ? LoadWait::kDiveMs : 0;  // its platforms one by one, together
    return g_on && g_lastWorld == static_cast<int>(kDive) && Now(kWorld) != kDive && InDive(peer) ? LoadWait::kDiveMs : 0;
}

bool StoryJoinAsked() { return g_join.Asks(); }
bool StoryJoin() { return g_join.Join(); }
bool StoryAsks() { return g_ask; }
void StoryAgree() { g_ownOk = g_theirLife, g_ask = false; }

}  // namespace kh1coop
