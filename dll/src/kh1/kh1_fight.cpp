// One set of enemies for two players in the same room (rules: kh1_fight.hpp; how KH1 fights: docs/KH1.md "Fights").
//
// The game that runs the room plays it as it is, with two additions: its enemies also aim at the other player's character
// (they pick any other team's), and what that player hits is put in line at the enemy as a hit of that character. In the
// other game the same enemies stand there, out of the same placement records, but their own step is left out: they get place,
// motion and HP from us each frame. When one has no HP left it gets its step back with a last hit, so its own script plays
// its end and gives this player EXP and prizes by the game's own rules (none with EXP Zero on).
#include <windows.h>
#include <intrin.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <tuple>

#include "kh1.hpp"
#include "kh1_fight.hpp"

namespace kh1coop {
namespace {

using namespace game;

using StepFn = void(__fastcall*)(std::uintptr_t);
using MakeHitFn = std::uintptr_t(__fastcall*)(std::uintptr_t, std::uintptr_t);
using NewHitFn = std::uintptr_t(__fastcall*)(std::uintptr_t, std::uint32_t);
using NextHitFn = std::uintptr_t(__fastcall*)(std::uintptr_t);
using ActorIntFn = std::uint32_t(__fastcall*)(std::uintptr_t);
using SpawnFn = std::uintptr_t(__fastcall*)(std::uint32_t);
using FindFn = std::uintptr_t(__fastcall*)(std::uint32_t);
using HandleOfFn = std::uint32_t(__fastcall*)(std::uintptr_t);
using MotionFn = std::uintptr_t(__fastcall*)(std::uintptr_t, std::uint32_t, float);
using ExpFn = void(__fastcall*)(std::uintptr_t, int);

StepFn g_step = nullptr, g_partyStep = nullptr;
MakeHitFn g_makeHit = nullptr;
ActorIntFn g_areasOf = nullptr, g_canBeHit = nullptr;
ActorIntFn g_action = nullptr;
ExpFn g_expOf = nullptr, g_expAt = nullptr;

constexpr int kWarm = 3;                       // steps a new enemy takes itself, so that its script has set it up
constexpr std::uint32_t kStrayMs = 1500;       // an enemy they don't have is taken away after this
constexpr std::uint32_t kAgainMs = 500;
constexpr std::uint32_t kLastWordsMs = 500;
constexpr float kBlend = 5.0f;

struct Slot {
    std::uint32_t id = 0;
    std::uint8_t gen = 0, count = 0;
    std::uint32_t motion = ~0u;
    float motionTime = 0;
    int steps = 0, ends = 0;
    std::uint32_t born = 0, hitType = 0;
    bool copy = false;    // it does what theirs does
    bool falling = false;  // a boss that was falling in their game when ours took over
    bool ending = false;  // its own last moments
    bool fell = false;    // Donald or Goofy, knocked out in their game while ours followed
    bool scaled = false;  // its HP have been multiplied
    bool beaten = false;  // it gave its EXP
    Parts parts {};       // as last told to the other game
    std::uint32_t partsAt = 0;
    int gaveHp = -1, gaveMp = -1;  // Donald's or Goofy's, as last written here from their game
    Foe now {};
};
Slot g_slots[kActorCount];
bool g_on = false, g_log = false;
RoomRun g_run;
HitLine* g_hits = nullptr;
FoeBuffer g_foes;
std::uint8_t g_gen = 0;
std::uint32_t g_now = 0, g_roomSince = 0;
int g_place = -1;
BeatenAlone g_alone;
PartsLine g_parts;     // of the bosses their game runs
int g_times = 1;       // the host's Enemy HP
std::map<std::uint32_t, std::uint8_t> g_done;       // the last of each record we have seen the end of
std::map<std::uint32_t, std::pair<Foe, std::uint32_t>> g_lastWords;  // beaten and away before we could say so; until when we do
std::map<std::uint32_t, std::uint32_t> g_asked;     // when we last tried to put one out
std::uintptr_t g_space = 0;                         // what attacks of theirs were made from, as the game wants it
int g_spaceNext = 0;
bool g_curing = false;
bool g_giving = false;
BossFight g_bossFight;
bool g_boss = false;
using TellFn = int(__fastcall*)(int, int);
TellFn g_tell = nullptr;
RoomWords g_words;
struct Word { int a, b, place; };
std::deque<Word> g_told;                            // told by them, not yet by us
OwedExp g_owed;                                     // from the other player's fights

std::uintptr_t FromHandle(std::uint32_t h) { return h ? Call<FindFn>(kFromHandle)(h) : 0; }
std::uint32_t HandleOf(std::uintptr_t p) { return Call<HandleOfFn>(kHandleOf)(p); }
std::uint32_t Status(std::uintptr_t a) { return Read<std::uint32_t>(a + kStatus); }
bool Here(std::uintptr_t a) { return a && (Status(a) & 3) == 1; }
std::uintptr_t Actor(int i) { return Exe() + kActors + static_cast<std::uintptr_t>(i) * kActorSize; }
int IndexOf(std::uintptr_t a) {
    const std::uintptr_t first = Exe() + kActors;
    if (a < first || a >= first + static_cast<std::uintptr_t>(kActorCount) * kActorSize || (a - first) % kActorSize) return -1;
    return static_cast<int>((a - first) / kActorSize);
}
std::uintptr_t Sora() {
    const auto a = Read<std::uintptr_t>(Exe() + kSoraActor);
    return IndexOf(a) >= 0 && Here(a) ? a : 0;
}
std::uintptr_t Numbers(std::uintptr_t a) {
    const std::uintptr_t n = FromHandle(Read<std::uint32_t>(a + kNumbers));
    return n == Exe() + kNoNumbers ? 0 : n;
}
int WhoIs(std::uintptr_t a) {
    const std::uintptr_t r = FromHandle(Read<std::uint32_t>(a + kCharacter));
    return r ? Read<std::uint16_t>(r + kRecChar) : -1;
}
bool IsFoe(std::uintptr_t a) {
    if (!Here(a) || Read<std::uint32_t>(a + kId) >> 16 != 3) return false;
    return IsFighter(WhoIs(a));
}

// Sora's two friends: there is one pair for both players, the one of the game that runs the room.
int MateOf(std::uintptr_t a) {
    if (!a || (a != Read<std::uintptr_t>(Exe() + kSoraActor + 8) && a != Read<std::uintptr_t>(Exe() + kSoraActor + 16)) || !Here(a)) return 0;
    const int who = WhoIs(a);
    return who > 0 && who < 10 ? who : 0;
}
int FindMate(int who) {
    for (int k = 8; k <= 16; k += 8) {
        const auto a = Read<std::uintptr_t>(Exe() + kSoraActor + k);
        if (IndexOf(a) >= 0 && MateOf(a) == who) return IndexOf(a);
    }
    return -1;
}

// A place in the table is used again and again: what we know of the last one there ends with it.
Slot& SlotOf(int i) {
    Slot& s = g_slots[i];
    const std::uint32_t id = Read<std::uint32_t>(Actor(i) + kId);
    if (s.id != id) {
        s = Slot {};
        s.id = id, s.born = g_now;
        if (!++g_gen) g_gen = 1;
        s.gen = g_gen;
    }
    return s;
}

void SetHp(std::uintptr_t a, int hp, int max) {
    const std::uintptr_t n = Numbers(a);
    if (!n) return;
    Write<std::int32_t>(n + kNumHp, hp);
    Write<std::int32_t>(n + kNumMaxHp, max);
}

// In line at `victim`, as an attack of `by` that has just landed. 0 = the game has no place left for one.
std::uintptr_t Land(const Hit& h, std::uintptr_t victim, std::uintptr_t by) {
    const std::uintptr_t rec = Call<NewHitFn>(kNewHit)(victim, 0);
    if (!rec) return 0;
    const std::uintptr_t from = g_space + (g_spaceNext++ & 63) * 0x100;
    std::memcpy(reinterpret_cast<void*>(from), h.attack, sizeof(h.attack));
    Write<std::int32_t>(rec + kHitDamage, h.damage);
    Write<std::uint32_t>(rec + kHitType, h.type & ~kHitWaits);
    Write<std::uint32_t>(rec + kHitFrom, by ? HandleOf(by) : 0);
    std::memcpy(reinterpret_cast<void*>(rec + kHitWay), h.way, sizeof(h.way));
    Write<float>(rec + kHitWay + 12, 1.0f);
    Write<std::int32_t>(rec + kHitPart, h.part);
    Write<std::uint32_t>(rec + kHitAttack, HandleOf(from));
    return rec;
}

Hit Told(std::uintptr_t rec, std::uint32_t target, std::uint8_t gen, std::uint32_t from) {
    Hit h {};
    h.target = target, h.gen = gen, h.from = from;
    h.damage = Read<std::int32_t>(rec + kHitDamage);
    h.type = Read<std::uint32_t>(rec + kHitType);
    std::memcpy(h.way, reinterpret_cast<const void*>(rec + kHitWay), sizeof(h.way));
    if (const std::uintptr_t a = FromHandle(Read<std::uint32_t>(rec + kHitAttack))) std::memcpy(h.attack, reinterpret_cast<const void*>(a), sizeof(h.attack));
    return h;
}

// Our last hit on an enemy of theirs. It is told once the game has written where it struck.
std::uintptr_t g_freshRec = 0;
Hit g_fresh {};
void TellFresh() {
    if (!g_freshRec) return;
    g_fresh.part = Read<std::int32_t>(g_freshRec + kHitPart);
    g_freshRec = 0;
    if (!g_hits) return;
    g_hits->Add(g_fresh);
    if (g_log) Log("fight: we hit %X/%u for %d (type %X, part %d)", g_fresh.target, g_fresh.gen, g_fresh.damage, g_fresh.type, g_fresh.part);
}

void DropHits(std::uintptr_t a) {
    while (const std::uintptr_t rec = Call<NextHitFn>(kNextHit)(a)) Write<std::uint32_t>(rec, 0);
}

// Theirs has no HP left: ours takes one last hit of the same kind and does the rest itself.
void LetEnd(std::uintptr_t a, Slot& s) {
    Write<std::uint32_t>(a, Read<std::uint32_t>(a) & ~0x40u);  // or it can't take its last hit
    if (!s.ending && g_log) Log("fight: %X/%u ends here too", s.id, s.gen);
    s.ending = true, s.copy = false;
    g_done[s.id] = s.gen;
    DropHits(a);
    SetHp(a, 1, std::max<int>(s.now.maxHp, 1));
    Write<std::uint32_t>(a, (Read<std::uint32_t>(a) & ~0x1000080u) | 0x8000);  // nothing hurts it with one of those two
    Hit h {};
    const std::uint32_t kind = s.now.hitType & 0x1F;
    h.damage = 9999;
    h.type = 0x40 | (kind >= 2 && kind <= 5 ? kind : 4);
    h.way[2] = 1;
    Land(h, a, Sora());
}

// It may not have felt that hit (some don't in the middle of a leap).
void KeepEnding(std::uintptr_t a, Slot& s) {
    const std::uintptr_t n = Numbers(a);
    if (!n || Read<std::int32_t>(n + kNumHp) <= 0 || Status(a) & kBeatenBit) return;
    if (++s.ends % 10 == 0) LetEnd(a, s);
}

// His script works the limbs' HP out as he appears, before anybody can multiply his own.
void ScaleLimbs(std::uintptr_t a, int max) {
    const std::uintptr_t brain = FromHandle(Read<std::uint32_t>(a + kBrain)), own = brain ? Read<std::uintptr_t>(brain + kBrainNumbers) : 0;
    if (!own) return;
    const auto times = [max](std::uintptr_t at) {
        std::int32_t v[4];
        std::memcpy(v, reinterpret_cast<const void*>(at), sizeof(v));
        if (!AreLimbs(v, max)) return false;
        for (std::int32_t& x : v) x *= EnemyHp();
        std::memcpy(reinterpret_cast<void*>(at), v, sizeof(v));
        return true;
    };
    if (!times(own + kLimbsFull)) return;
    const std::uintptr_t shared = FromHandle(Read<std::uint32_t>(own + kLimbsShared));
    const bool left = shared && times(shared + kLimbsLeft);
    Log("fight: a boss's feet and hands have %d times the HP too%s", EnemyHp(), left ? "" : " (told before)");
}

void ScaleHp(std::uintptr_t a, Slot& s) {
    const std::uintptr_t n = Numbers(a);
    const int hp = n ? Read<std::int32_t>(n + kNumHp) : 0, max = n ? Read<std::int32_t>(n + kNumMaxHp) : 0;
    if (g_log) Log("fight: %X/%u is somebody %d, HP %d/%d x%d, step %d", s.id, s.gen, WhoIs(a), hp, max, EnemyHp(), s.steps);
    if (max <= 0 && s.steps <= 1) return;  // not worked out yet
    s.scaled = true;
    if (!n || s.copy || EnemyHp() < 2) return;
    SetHp(a, hp * EnemyHp(), max * EnemyHp());
    if (IsBoss(WhoIs(a))) ScaleLimbs(a, max);
}

void Follow(std::uintptr_t a, Slot& s) {
    const Foe& f = s.now;
    const float yaw = f.yaw / 10000.0f;
    const float at[4] = {f.x, f.y, f.z, 1}, facing[4] = {std::sin(yaw), 0, std::cos(yaw), 0};
    std::memcpy(reinterpret_cast<void*>(a + kPos), at, sizeof(at));
    std::memcpy(reinterpret_cast<void*>(a + kFacing), facing, sizeof(facing));
    std::memset(reinterpret_cast<void*>(a + kForward), 0, 4 * sizeof(float));  // the wish to go somewhere: theirs decides
    Write(a + kYaw, yaw);
    Write(a + kYawWanted, yaw);
    for (int k = 0; IsFoe(a) && k < 3; ++k)
        if (f.scale[k]) Write(a + kScale + 4 * k, ScaleOf(f.scale[k]));
    std::memset(reinterpret_cast<void*>(a + kVelocity), 0, 6 * sizeof(float));
    // Guard Armor's hands can't be hit until his script lets them loose, and that runs in their game only.
    Write<std::uint32_t>(a, WithShown(Read<std::uint32_t>(a), f.shown, IsFoe(a) && IsBoss(WhoIs(a))));
    SetHp(a, IsFoe(a) && IsBoss(WhoIs(a)) && !(f.state & kFoeDead) ? (std::max<int>)(f.hp, 1) : f.hp, f.maxHp);  // at 0 it feels no hit
    DropHits(a);
    if (const Parts* p = IsFoe(a) && IsBoss(WhoIs(a)) ? g_parts.Of(Read<std::uint32_t>(a + kId), g_now) : nullptr; p && p->place == g_place)
        for (std::size_t k = 0; k < std::size(kHiddenParts); ++k) Write(a + kHiddenParts[k], p->hidden[k]);
    if (s.motion == f.motion && s.count == f.motionCount) return;
    s.motion = f.motion, s.count = f.motionCount;
    Call<MotionFn>(kPlayMotion)(a, f.motion, kBlend);
}

// A scene of ours moves them itself, and waits for their motions to end: copying theirs, it waited for good (the cups, 2026-12-31).
// So did a boss who acts in the scene after his fight: he was pulled to where theirs stood, and his motions began anew (2026-12-31).
bool SceneMoves() { return Read<std::uint32_t>(Exe() + kInCutscene) & kEventBit; }

void __fastcall HookStep(std::uintptr_t a) {
    const int i = IndexOf(a);
    if (!g_on || i < 0 || !IsFoe(a)) return g_step(a);
    const PreyScope prey(a);
    Slot& s = SlotOf(i);
    if (++s.steps == 1 && IsBoss(WhoIs(a))) ScaleHp(a, s);  // before his script works out each limb's HP from them
    // The other player left while he was falling: here he has yet to take his last hit.
    if (s.falling && !g_run.Follows() && IsBoss(WhoIs(a))) {
        s.falling = false;
        Write<std::uint32_t>(a + kStatus, Status(a) & ~kBeatenBit);
        LetEnd(a, s);
    }
    if (s.ending) KeepEnding(a, s);
    if (g_run.Follows() && SceneMoves()) {
        s.motion = 0xFFFF;
        return g_step(a);
    }
    if (!g_run.Follows() || s.ending || s.steps <= kWarm) return g_step(a);
    if (!s.copy) return DropHits(a);  // not known there: it waits
    // A boss takes his last hit only between two moves, so his copy can't end when it should. It does what theirs does to
    // the end; the EXP are sent, and the room hears of it from the other game.
    const bool boss = IsBoss(WhoIs(a));
    if (s.now.state & kFoeDead && !boss) {
        LetEnd(a, s);
        return g_step(a);
    }
    Follow(a, s);
    if (boss) Write<std::uint32_t>(a + kStatus, s.now.state & kFoeDead ? Status(a) | kBeatenBit : Status(a) & ~kBeatenBit);
}

// More than their game says: our player healed him, or gave him MP. He is theirs, so theirs has to do it.
void PassOn(std::uintptr_t n, const Slot& s) {
    const int hp = Read<std::int32_t>(n + kNumHp) - s.gaveHp, mp = Read<std::int32_t>(n + kNumMp) - s.gaveMp;
    for (const auto& [kind, more, was] : {std::tuple {kHealGift, hp, s.gaveHp}, std::tuple {kMpGift, mp, s.gaveMp}}) {
        if (more <= 0 || was < 0) continue;
        Hit h {};
        h.target = kind, h.from = static_cast<std::uint32_t>(Mate(s.now)), h.damage = more;
        g_hits->Add(h);
        Log("fight: %d %s for %s, in their game too", more, kind == kHealGift ? "HP" : "MP", h.from == 1 ? "Donald" : h.from == 2 ? "Goofy" : "a guest");
    }
}

void TakeForMate(const Hit& h) {
    const int i = FindMate(static_cast<int>(h.from));
    if (!g_run.Runs() || i < 0 || h.damage <= 0) return;
    const std::uint32_t now = Call<std::uint32_t(__fastcall*)(std::uintptr_t, int)>(h.target == kHealGift ? kChangeHp : kChangeMp)(Actor(i), h.damage);
    Log("fight: %d %s for one of the party from the other player: %u", h.damage, h.target == kHealGift ? "HP" : "MP", now);
}

void __fastcall HookPartyStep(std::uintptr_t a) {
    const int i = IndexOf(a);
    if (!g_on || i < 0 || !g_run.Follows() || !MateOf(a) || !SlotOf(i).copy) return g_partyStep(a);
    Slot& s = SlotOf(i);
    if (SceneMoves()) {
        s.gaveHp = s.gaveMp = -1, s.motion = 0xFFFF;
        return g_partyStep(a);
    }
    const std::uintptr_t n = Numbers(a);
    if (n) PassOn(n, s);
    Follow(a, s);
    s.fell |= !s.now.hp;
    if (n) {
        Write<std::int32_t>(n + kNumMp, s.now.mp), Write<std::int32_t>(n + kNumMaxMp, s.now.maxMp);
        s.gaveHp = s.now.hp, s.gaveMp = s.now.mp;
        if (const auto saved = Read<std::uintptr_t>(n + kNumSaved)) Write(saved + 1, static_cast<std::uint8_t>(s.now.hp)), Write(saved + 3, s.now.mp);
    }
    const std::uint32_t ailments = Read<std::uint32_t>(a + kAilments) & ~kWind;  // its time runs in the step he hasn't
    Write<std::uint32_t>(a + kAilments, s.now.hp ? ailments & ~(kFalling | kKnockedOut) : ailments | kKnockedOut);
}

// What a copy does is up to theirs: an action it has begun itself (in its first frames, or before the room was theirs) ends.
std::uint32_t __fastcall HookAction(std::uintptr_t task) {
    const std::uintptr_t a = FromHandle(Read<std::uint32_t>(task + kActionOf)), script = Read<std::uintptr_t>(task + kActionScript);
    const PreyScope prey(g_on && IndexOf(a) >= 0 && IsFoe(a) ? a : 0);
    if (CastShows(a)) return CastStep(a, [](std::uintptr_t t) { return LimitAction(g_action, t); }, task);
    const int i = IndexOf(a);
    if (!g_on || !g_run.Follows() || i < 0 || SceneMoves() || !(IsFoe(a) ? !SlotOf(i).ending : MateOf(a) && SlotOf(i).copy)) return LimitAction(g_action, task);
    if (IsFoe(a)) LimitCut(Read<std::uint32_t>(a + kId));
    if (script) Call<StepFn>(kFreeScript)(script), Write<std::uintptr_t>(task + kActionScript, 0);
    return 4;
}

// Attacks are scripts, and they look into the hit they have made without asking whether there is one: a hit that isn't to
// count must still be made.
std::uintptr_t ForNothing(std::uintptr_t rec) {
    if (rec) Write<std::int32_t>(rec + kHitDamage, 0), Write<std::uint32_t>(rec, Read<std::uint32_t>(rec) | kHitIgnored);
    return rec;
}

bool IsBarrel(std::uintptr_t a) {
    if (!a || Read<std::uint32_t>(a + kId) >> 16 == 3) return false;
    const std::uintptr_t data = FromHandle(Read<std::uint32_t>(a + kThingData));
    return data && Read<std::uint16_t>(data + kThingKind) == kBarrel;
}

std::uintptr_t __fastcall HookMakeHit(std::uintptr_t attack, std::uintptr_t victim) {
    TellFresh();
    if (!g_on) return g_makeHit(attack, victim);
    const std::uintptr_t by = FromHandle(Read<std::uint32_t>(attack + kAttackBy)), them = PartnerActor();
    const int i = IndexOf(victim), j = IndexOf(by);
    if (by && (by == them || by == g_extra.actor)) return ForNothing(g_makeHit(attack, victim));  // what they hit, their own game says
    if (them && victim == them) {
        // A Cure of ours counts whoever runs the enemies. The game takes no hits for a character of kind 2, so we do.
        if ((Read<std::uint32_t>(attack + kAttackType) & kHitKind) == kHitCures && by && (by == Sora() || (MateOf(by) && g_run.Runs()))) {
            g_curing = true;
            const std::uintptr_t rec = g_makeHit(attack, victim);
            g_curing = false;
            if (rec) FightHeal(Read<std::int32_t>(rec + kHitDamage));
            return ForNothing(rec);
        }
        if (!g_run.Runs() || !g_run.Together() || j < 0) return ForNothing(g_makeHit(attack, victim));
        const std::uintptr_t rec = g_makeHit(attack, victim);
        if (rec && g_hits) {
            const Hit h = Told(rec, kAtPlayer, 0, Read<std::uint32_t>(by + kId));
            g_hits->Add(h);
            if (g_log) Log("fight: %X hits them for %d (type %X)", h.from, h.damage, h.type);
        }
        return rec;
    }
    if (g_run.Follows() && i >= 0) {
        if (IsFoe(victim)) {
            const Slot& s = SlotOf(i);
            if (s.ending) return g_makeHit(attack, victim);
            // A barrel goes off in the game of whoever broke it, and only there.
            if (!s.copy || (by != Sora() && !IsBarrel(by))) return ForNothing(g_makeHit(attack, victim));
            const std::uintptr_t rec = g_makeHit(attack, victim);
            if (rec) g_fresh = Told(rec, s.id, s.gen, 0), g_freshRec = rec;
            return rec;
        }
        if (j >= 0 && IsFoe(by)) return ForNothing(g_makeHit(attack, victim));  // whom theirs hit, they say
    }
    const std::uintptr_t rec = g_makeHit(attack, victim);
    if (rec && i >= 0 && IsFoe(victim)) {
        SlotOf(i).hitType = Read<std::uint32_t>(rec + kHitType);
        if (g_log) Log("fight: %s %X for %d (type %X)", by == Sora() ? "own hit on" : "party's hit on", SlotOf(i).id, Read<std::int32_t>(rec + kHitDamage), SlotOf(i).hitType);
    }
    return rec;
}

// The room's enemies come out where a player is: where either is, for the game that runs them.
std::uint32_t __fastcall HookAreasOf(std::uintptr_t a) {
    const std::uintptr_t from = reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - Exe();
    if (!g_on || from < kAreaSpawn || from >= kAreaSpawn + 0x400) return g_areasOf(a);
    if (g_run.Follows()) return 0;
    std::uint32_t areas = g_areasOf(a);
    if (g_run.Together() && PartnerActor()) areas |= g_areasOf(PartnerActor());
    return areas;
}

// A character of kind 2 can't be hit. The other player's can, in the game that runs the enemies.
std::uint32_t __fastcall HookCanBeHit(std::uintptr_t a) {
    if (!g_on || !a || a != PartnerActor()) return g_canBeHit(a);
    return (g_run.Runs() || g_curing) && Here(a) && (Read<std::uint32_t>(a) & 0x8048) == 0x8000;
}

// Somewhere else the other player gets the EXP too. Here (unless hereToo) their own enemy gives it.
void Gift(int exp, bool hereToo = false) {
    if (g_giving || !g_on || exp <= 0) return;
    if (Down()) g_owed.Add(exp, true);  // the game gives none to somebody knocked out
    if (!g_hits || (g_run.Together() && !hereToo) || !LinkNewest() || (Read<std::uint32_t>(Exe() + kWorld) == kDive && !g_run.Together())) return;  // (there they beat the same ones)
    Hit h {};
    h.target = kExpGift, h.damage = exp;
    g_hits->Add(h);
}
void __fastcall HookExpOf(std::uintptr_t a, int exp) {
    const bool boss = IndexOf(a) >= 0 && IsFoe(a) && IsBoss(WhoIs(a));
    if (g_on && boss && (g_run.Follows() || SlotOf(IndexOf(a)).ending)) return;  // theirs gives it, or has given it
    if (const int i = IndexOf(a); i >= 0 && IsFoe(a)) {
        SlotOf(i).beaten = true;
        if (g_log) Log("fight: %X/%u gives %d EXP", g_slots[i].id, g_slots[i].gen, exp);
    }
    g_expOf(a, exp), Gift(exp, boss);
}
void __fastcall HookExpAt(std::uintptr_t at, int exp) { g_expAt(at, exp), Gift(exp); }

// The bonus for a parry or a skilled hit ("tech"): only the game of who did it gives it. What rooms' scripts give both games do.
using AddExpFn = void(__fastcall*)(int);
AddExpFn g_addExp = nullptr;
void __fastcall HookAddExp(int exp) {
    const bool tech = reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - Exe() == kTechExp;
    g_addExp(exp);
    if (tech) Gift(exp, true);
}

int __fastcall HookTell(int a, int b) {
    if (!g_on || !g_run.Together()) return g_tell(a, b);
    if (g_log) Log("fight: an enemy tells the room %d, %d", a, b);
    if (g_run.Runs()) {
        Hit h {};
        h.target = kRoomWord;
        const Word w {a, b, g_place};
        std::memcpy(h.attack, &w, sizeof(w));
        g_hits->Add(h);
    } else if (!g_words.Ours(a, b)) {
        return 0;  // the room has heard it already
    }
    return g_tell(a, b);
}

// Only while it counts.
bool LeonStillComes() {
    const int step = Read<std::uint8_t>(Exe() + kTownStep);
    return step >= kLeonFrom && step < kLeonComes;
}
void TellTowardLeon(const Pose& mine, bool apart) {
    const int n = mine.field ? g_alone.Frame(g_place, apart, Read<std::int32_t>(Exe() + kBeatenHere)) : 0;
    if (!n || mine.world != kTown || !LeonStillComes()) return;
    Hit h {};
    h.target = kTowardLeon, h.damage = n;
    g_hits->Add(h);
}
void HearTowardLeon(int n) {
    if (!LeonStillComes() || n < 1 || n > 20) return;
    const int all = std::min(Read<std::uint8_t>(Exe() + kLeonBeaten) + n, 100);
    Write<std::uint8_t>(Exe() + kLeonBeaten, static_cast<std::uint8_t>(all));
    Log("story: toward Leon: the other player beat %d elsewhere, %d now without this room's", n, all);
}

// A boss loses a limb, or takes his hands off.
static_assert(sizeof(Parts::hidden) == sizeof(kHiddenParts));
void TellParts() {
    for (int i = 0; i < kActorCount; ++i) {
        const std::uintptr_t a = Actor(i);
        if (!IsFoe(a) || !IsBoss(WhoIs(a))) continue;
        Slot& s = SlotOf(i);
        Parts p {Read<std::uint32_t>(a + kId), g_place};
        bool any = false;
        for (std::size_t k = 0; k < std::size(kHiddenParts); ++k) any |= (p.hidden[k] = Read<std::uint32_t>(a + kHiddenParts[k])) != 0;
        if (p == s.parts && (!any || g_now - s.partsAt < 3000)) continue;  // once more now and then: they may have just come
        s.parts = p, s.partsAt = g_now;
        Hit h {};
        h.target = kBossParts;
        std::memcpy(h.attack, &p, sizeof(p));
        g_hits->Add(h);
    }
}

int Find(std::uint32_t id) {
    for (int i = 0; i < kActorCount; ++i)
        if (Here(Actor(i)) && Read<std::uint32_t>(Actor(i) + kId) == id) return i;
    return -1;
}

void Take(const Hit& h) {
    if (!Valid(h)) return;
    if (h.target == kExpGift) {
        // We may be in a load. In the Game Over menu we don't count as being in the room, but it is this one that starts again.
        const Pose* them = LinkNewest();
        const bool here = them && them->world == Read<std::uint32_t>(Exe() + kWorld) && them->room == Read<std::uint32_t>(Exe() + kRoom);
        g_owed.Add(std::clamp(h.damage, 0, 100000), here || g_run.Together());
        return;
    }
    if (h.target == kRoomWord) {
        Word w {};
        std::memcpy(&w, h.attack, sizeof(w));
        g_told.push_back(w);
        return;
    }
    if (h.target == kCastNews) return CastHeard(h.attack);
    if (h.target == kGrabbed) return GrabHeard(h.attack);
    if (h.target >= kDropped && h.target <= kSceneGave) return DropsHeard(h.target, h.attack);
    if (h.target == kTowardLeon) return HearTowardLeon(h.damage);
    if (h.target == kBossParts) {
        Parts p {};
        std::memcpy(&p, h.attack, sizeof(p));
        return g_parts.Push(p, g_now + FoeBuffer::kDelayMs);
    }
    if ((h.target == kHealGift || h.target == kMpGift) && h.from) return TakeForMate(h);
    if (h.target == kHealGift) return GiveHp(h.damage);
    if (h.target == kMpGift) return GiveMp(h.damage);
    if (h.target == kAtPlayer) {
        const std::uintptr_t me = Sora();
        if (!me || !g_run.Follows() || !Call<ActorIntFn>(kCanBeHit)(me)) return;
        const int i = h.from ? Find(h.from) : -1;
        Land(h, me, i >= 0 ? Actor(i) : 0);
        if (g_log) Log("fight: %X hits us for %d", h.from, h.damage);
        return;
    }
    const int i = Find(h.target);
    if (!g_run.Runs() || i < 0 || !IsFoe(Actor(i)) || SlotOf(i).gen != h.gen) return;
    SlotOf(i).hitType = h.type;
    Land(h, Actor(i), PartnerActor());
    if (g_log) Log("fight: they hit %X/%u for %d (part %d)", h.target, h.gen, h.damage, h.part);
}

void SendFoes(const Pose& mine) {
    FoePacket p {};
    p.magic = kFoeMagic, p.version = kVersion, p.world = mine.world, p.room = mine.room, p.timeMs = g_now;
    const auto send = [&p] { LinkSend(&p, kFoeHead + p.count * static_cast<int>(sizeof(Foe))), p.count = 0; };
    for (int i = 0; i < kActorCount; ++i) {
        const std::uintptr_t a = Actor(i);
        const int mate = MateOf(a);
        if (!mate && !IsFoe(a)) continue;
        Slot& s = SlotOf(i);
        const std::uintptr_t n = Numbers(a);
        const std::uint32_t motion = Read<std::uint32_t>(a + kMotion) & 0xFFFF;
        const float time = Read<float>(a + kMotionTime);
        if (motion != s.motion || time < s.motionTime) ++s.count;
        s.motion = motion, s.motionTime = time;
        Foe& f = p.foes[p.count++];
        f = Foe {};
        f.id = s.id, f.gen = s.gen, f.motion = static_cast<std::uint16_t>(motion), f.motionCount = s.count;
        f.shown = Shown(Read<std::uint32_t>(a));
        const int hp = n ? Read<std::int32_t>(n + kNumHp) : 1, max = n ? Read<std::int32_t>(n + kNumMaxHp) : 1;
        f.hp = static_cast<std::uint16_t>(std::clamp(hp, 0, 65535)), f.maxHp = static_cast<std::uint16_t>(std::clamp(max, 0, 65535));
        f.state = static_cast<std::uint8_t>(mate << 1 | (mate && Status(a) & kTakenBit ? kMateOut : 0));
        if (mate && n) f.mp = static_cast<std::uint8_t>(std::clamp(Read<std::int32_t>(n + kNumMp), 0, 255)), f.maxMp = static_cast<std::uint8_t>(std::clamp(Read<std::int32_t>(n + kNumMaxMp), 0, 255));
        // A boss at 0 HP can still be fighting: only his script says when he is beaten.
        if (!mate && ((n && hp <= 0 && max > 0 && !IsBoss(WhoIs(a))) || Status(a) & kBeatenBit)) f.state |= kFoeDead;
        f.x = Read<float>(a + kPos), f.y = Read<float>(a + kPos + 4), f.z = Read<float>(a + kPos + 8);
        f.yaw = static_cast<std::int16_t>(WrapAngle(Read<float>(a + kYaw)) * 10000);
        f.hitType = static_cast<std::uint16_t>(s.hitType);
        for (int k = 0; k < 3; ++k) f.scale[k] = ScaleTold(Read<float>(a + kScale + 4 * k));
        if (Read<float>(Exe() + kSpeed) < 0.5f) f.state |= kFoeSlow;
        if (g_log && f.hp != s.now.hp) Log("fight: %X/%u HP %u > %u (type %X)", s.id, s.gen, s.now.hp, f.hp, s.hitType);
        s.now = f;
        if (p.count == kFoesInPacket) send();
    }
    for (auto it = g_lastWords.begin(); it != g_lastWords.end();) {
        if (static_cast<std::int32_t>(g_now - it->second.second) > 0 || Find(it->first) >= 0) {
            it = g_lastWords.erase(it);
            continue;
        }
        p.foes[p.count++] = (it++)->second.first;
        if (p.count == kFoesInPacket) send();
    }
    if (p.count || (g_now / 100) % 2) send();  // an empty room is news too: theirs go away
}

// A boss falls in slow motion: his own script sets that in their game, and we go along.
void SlowDown() {
    static bool slow = false;
    bool now = false;
    if (g_run.Follows()) g_foes.Each(g_now, [&](const Foe& f) { now = now || f.state & kFoeSlow; });
    if (now != slow) Write<float>(Exe() + kSpeed, now ? 0.1f : 1.0f);
    slow = now;
}

// Clayton and the Stealth Sneak, for whoever comes back into that fight: the scene between its two halves loads them, and it is over (2027-01-01).
std::uint32_t g_loading = 0;  // whose files we have asked for
const char* FileOf(std::uintptr_t r) { return reinterpret_cast<const char*>(FromHandle(Read<std::uint32_t>(r + kRecModelName))); }
// Is its file still there? Another one's may have come over it since, and the record doesn't say so.
bool HasFile(std::uintptr_t r) {
    if (!FromHandle(Read<std::uint32_t>(r + kRecModel))) return false;
    const int slot = Read<std::int8_t>(r + kRecSlot);
    if (slot < 0) return true;
    const std::uintptr_t place = Exe() + kPlaces + static_cast<std::uintptr_t>(slot) * kPlaceSize;
    const char* name = FileOf(r);
    return Read<std::int8_t>(place) == slot && name && !std::strncmp(reinterpret_cast<const char*>(place + kPlaceName), name, kPlaceNameSize);
}
// Who stands here with another file in one of its places, 0 = nobody. Whoever stands in their game too is no such one: there both files
// fit (a record can claim more than its file takes).
bool TheirsToo(std::uint32_t id) {
    bool is = false;
    g_foes.Each(g_now, [&](const Foe& f) { is |= f.id == id; });
    return is;
}
std::uintptr_t InItsPlace(std::uintptr_t r) {
    for (int i = 0; i < kActorCount; ++i) {
        const std::uintptr_t a = Actor(i);
        const std::uint32_t who = Read<std::uint32_t>(a + kId);
        if ((Status(a) & 3) != 1 || a == PartnerActor() || a == Sora() || TheirsToo(who)) continue;  // (bit 1: it goes)
        const std::uintptr_t o = Call<FindFn>(kFindRecord)(who);
        if (!o || !SlotsMeet(Read<std::int8_t>(r + kRecSlot), Read<std::uint8_t>(r + kRecSlots), Read<std::int8_t>(o + kRecSlot), Read<std::uint8_t>(o + kRecSlots))) continue;
        const char *ours = FileOf(r), *theirs = FileOf(o);  // Guard Armor's three parts are one file
        if (!ours || !theirs || Read<std::int8_t>(r + kRecSlot) != Read<std::int8_t>(o + kRecSlot) || std::strcmp(ours, theirs)) return a;
    }
    return 0;
}
bool FilesHere(std::uint32_t id, std::uintptr_t r) {
    const bool loads = Read<std::uint32_t>(Exe() + kScriptState) & (kOneLoads | kGroupLoads);
    // The record has its place and the place its name as soon as a load begins, long before the files are there: put out then, a cup's
    // enemy of the next round crashed the game (exe+0x1D5C0B, 2027-01-01).
    if (loads) return false;
    if (HasFile(r)) return true;
    if (InRound()) return false;  // a round of the arena: CatchUp loads all of it, and needs the room empty until then
    const std::uintptr_t other = InItsPlace(r);
    const int slot = Read<std::int8_t>(r + kRecSlot);
    if (!LoadLate(false, slot, other && !StandIn(Read<std::uint32_t>(other + kId)), loads, g_now - g_roomSince)) return false;
    // Someone of an earlier scene, as the room had them at the start (Donald and Goofy above Guard Armor's square). In the other game
    // this one's files lie there, so they are long gone; loaded over them while they stood here, the game crashed.
    if (other) {
        Log("fight: %X goes, %X comes in its place", Read<std::uint32_t>(other + kId), id);
        Call<void(__fastcall*)(std::uintptr_t)>(kRemove)(other);
        return false;
    }
    if (Call<int(__fastcall*)(std::uintptr_t)>(kFilesBusy)(0)) return false;
    Call<void(__fastcall*)()>(kFreeFiles)();
    Write<std::uint32_t>(Exe() + kScriptState, Read<std::uint32_t>(Exe() + kScriptState) | kOneLoads);
    if (!Call<int(__fastcall*)(std::uint32_t, std::uintptr_t)>(kLoadOne)(id, Exe() + kOneLoaded.at))
        Write<std::uint32_t>(Exe() + kScriptState, Read<std::uint32_t>(Exe() + kScriptState) & ~kOneLoads);
    g_loading = id;
    Log("fight: %X is in their fight, its files load (slot %d)", id, slot);
    return false;
}

void PutOut(const Foe& f) {
    if (RoomCloses()) return;  // all of them are gone at once then: nobody is missing
    if (const Pose* peer = LinkNewest(); InRound() && peer && peer->event != Read<std::uint32_t>(Exe() + kEventNumber)) return;  // of another round than ours
    std::uint32_t& asked = g_asked[f.id];
    if (asked && g_now - asked < kAgainMs) return;
    const std::uintptr_t r = Call<FindFn>(kFindRecord)(f.id);
    if (!r || !FilesHere(f.id, r)) return;
    asked = g_now;
    const std::uintptr_t a = Call<SpawnFn>(kSpawn)(f.id);
    if (g_log) Log("fight: %X/%u comes out here too: %s", f.id, f.gen, IndexOf(a) >= 0 ? "yes" : "no");
}

// A boss can take Donald or Goofy out of the fight (the Phantom, when his count runs out). Both games play his scripts, each with
// its own end: the one that runs him decides.
using TakeOutFn = std::uint64_t(__fastcall*)(const std::uint32_t*);
TakeOutFn g_takeOut = nullptr;
std::uint64_t __fastcall HookTakeOut(const std::uint32_t* who) { return g_run.Follows() ? 0 : g_takeOut(who); }
void TakeOut(std::uintptr_t a, int mate) {
    const std::uint32_t who = Call<std::uint32_t(__fastcall*)(std::uintptr_t)>(kHandleOf)(a);
    g_takeOut(&who);
    Log("fight: %s is out of the fight in their game, so here too", mate == 1 ? "Donald" : mate == 2 ? "Goofy" : "a guest");
}

SceneCast g_cast;
CatchUp g_catchUp;
const Halves* g_half = nullptr;  // our room is at its first step, the story at its second

// A scene of ours puts its people out and takes them away itself. While one is skipped the game runs over a hundred times as fast: the
// Stealth Sneak, put out because the host fought him already, roared every 0.1 s, and the scene waits for quiet to load him (2027-01-01).
void FollowRoom() {
    const bool scene = SceneMoves();
    if (scene) g_roomSince = g_now;
    else if (g_catchUp.On()) return;  // the scene that is about to start puts them out
    bool there[kActorCount] = {};  // or not to be touched
    g_foes.Each(g_now, [&](const Foe& f) {
        const int mate = Mate(f), i = mate ? FindMate(mate) : Find(f.id);
        if (mate && i < 0) return;
        const auto done = g_done.find(f.id);
        const bool over = done != g_done.end() && done->second == f.gen;
        if (i < 0) {
            if (!scene && !over && (!(f.state & kFoeDead) || g_cast.Waiting())) PutOut(f);
            return;
        }
        Slot& s = SlotOf(i);
        there[i] = true;
        if (!mate && (s.ending || over)) return;
        if (!s.copy || s.gen != f.gen) {
            if (g_log) Log("fight: %X/%u is theirs now (HP %u/%u)", f.id, f.gen, f.hp, f.maxHp);
            s.motion = ~0u, s.gaveHp = s.gaveMp = -1;
        }
        s.copy = true, s.gen = f.gen, s.now = f;
        if (mate && f.state & kMateOut && !(Status(Actor(i)) & kTakenBit)) TakeOut(Actor(i), mate);
    });
    if (scene || !g_foes.Any()) return;
    for (int i = 0; i < kActorCount; ++i) {
        const std::uintptr_t a = Actor(i);
        if (there[i] || !IsFoe(a)) continue;
        Slot& s = SlotOf(i);
        if (s.ending || (!s.copy && g_now - (std::max)(s.born, g_roomSince) < kStrayMs)) continue;
        if (g_log) Log("fight: %X/%u isn't there in their game: taken away", s.id, s.gen);
        Call<StepFn>(kRemove)(a);
    }
}

// The host's Enemy HP, for each enemy once, before it has lost any. A copy gets its HP with the rest.
void ScaleHp() {
    for (int i = 0; i < kActorCount; ++i) {
        const std::uintptr_t a = Actor(i);
        if (!IsFoe(a)) continue;
        Slot& s = SlotOf(i);
        if (!s.scaled && s.steps >= 1) ScaleHp(a, s);
    }
}

// For tests only: KH1COOP_TEST_HITS names a file with an enemy's id (hex) and damage; while it is there, the game that runs him hits him.
// Id 0 is this game's own player, hit to death in every frame.
char g_testFile[MAX_PATH] = {};
void TestHits() {
    static std::uint32_t last = 0;
    static bool us = false;
    if (!g_testFile[0] || (!us && g_now - last < 300)) return;
    last = g_now, us = false;
    FILE* f = nullptr;
    if (fopen_s(&f, g_testFile, "r") || !f) return;
    unsigned id = 0;
    int damage = 0;
    const bool good = fscanf_s(f, "%x %d", &id, &damage) == 2;
    std::fclose(f);
    if (good && !id && Sora()) return us = true, FightLastHit(Sora());
    const int i = good && g_run.Runs() ? Find(id) : -1;
    if (i < 0 || !IsFoe(Actor(i)) || Status(Actor(i)) & kBeatenBit) return;
    Hit h {};
    h.damage = damage, h.type = 0x43, h.way[2] = 1;
    Land(h, Actor(i), Sora());
}

}  // namespace

void FightInit(bool solo) {
    if (solo) return;
    char text[8];
    if (LinkHost()) g_times = Setting("ENEMY_HP", text, sizeof(text)) ? std::clamp(std::atoi(text), 1, 3) : 2;  // x2 until they choose, as in the KH2 mod
    g_log = GetEnvironmentVariableA("KH1COOP_FIGHT_LOG", text, sizeof(text)) != 0;
    GetEnvironmentVariableA("KH1COOP_TEST_HITS", g_testFile, sizeof(g_testFile));
    static HitLine hits(GetTickCount() ^ GetCurrentProcessId() << 8 | 1);
    g_hits = &hits;
    g_space = PartnerSpace();
    g_on = g_space && Hook(kTellRoom, reinterpret_cast<void*>(&HookTell), reinterpret_cast<void**>(&g_tell)) &&
           Hook(kFoeStep, reinterpret_cast<void*>(&HookStep), reinterpret_cast<void**>(&g_step)) &&
           Hook(kTakeOut, reinterpret_cast<void*>(&HookTakeOut), reinterpret_cast<void**>(&g_takeOut)) &&
           Hook(kPartyStep, reinterpret_cast<void*>(&HookPartyStep), reinterpret_cast<void**>(&g_partyStep)) &&
           Hook(kActionStep, reinterpret_cast<void*>(&HookAction), reinterpret_cast<void**>(&g_action)) &&
           Hook(kMakeHit, reinterpret_cast<void*>(&HookMakeHit), reinterpret_cast<void**>(&g_makeHit)) &&
           Hook(kAreasOf, reinterpret_cast<void*>(&HookAreasOf), reinterpret_cast<void**>(&g_areasOf)) &&
           Hook(kCanBeHit, reinterpret_cast<void*>(&HookCanBeHit), reinterpret_cast<void**>(&g_canBeHit)) &&
           Hook(kExpOf, reinterpret_cast<void*>(&HookExpOf), reinterpret_cast<void**>(&g_expOf)) &&
           Hook(kExpAt, reinterpret_cast<void*>(&HookExpAt), reinterpret_cast<void**>(&g_expAt));
    if (g_on && !Hook(kAddExp, reinterpret_cast<void*>(&HookAddExp), reinterpret_cast<void**>(&g_addExp))) Log("fight: EXP for parries isn't shared");
    PreyInit();
    if (!g_on) Log("fight: OFF: each game keeps its own enemies");
}

int EnemyHp() { return CoopOn() ? g_times : 1; }
void SetEnemyHp(int times) {
    g_times = std::clamp(times, 1, 3);
    Log("fight: Enemy HP is x%d now", g_times);
}
bool FightFollows() { return g_on && g_run.Follows(); }

int FightGroup() {
    int group = 0;
    g_foes.Each(g_now, [&](const Foe& f) {
        const std::uintptr_t r = group || Mate(f) ? 0 : Call<FindFn>(kFindRecord)(f.id);
        if (r) group = Read<std::uint8_t>(r + kRecGroup);
    });
    for (int i = 0; i < kActorCount; ++i)
        if (const std::uintptr_t a = Actor(i); IsFoe(a)) return -1;
    return group;
}
// Is there a boss among the enemies the other player's game tells us of?
bool FightTheirBoss() {
    bool is = false;
    g_foes.Each(g_now, [&](const Foe& f) {
        if (is || Mate(f) || f.state & kFoeDead) return;
        const std::uintptr_t r = Call<FindFn>(kFindRecord)(f.id);
        is = r && IsBoss(Read<std::uint16_t>(r + kRecChar));
    });
    return is;
}
bool FightBoss() { return g_boss && Read<std::uint32_t>(Exe() + kWorld) != kDive; }  // nobody has anything to heal with in the Dive

void FightHeal(int hp) {
    if (!g_on || hp <= 0) return;
    Hit h {};
    h.target = kHealGift, h.damage = hp;
    g_hits->Add(h);
    Log("fight: the other player gets %d HP", hp);
}

FoeCount FightCount() {
    FoeCount n {};
    for (const Slot& s : g_slots) n.here += s.id && s.now.hp, n.copies += s.id && s.now.hp && s.copy;
    return n;
}
std::uint32_t FightName(std::uintptr_t a) {
    if (!a || IndexOf(a) < 0) return 0;
    if (a == Sora()) return kNameMe;
    if (a == PartnerActor()) return kNameYou;
    if (Read<std::uint32_t>(a + kId) >> 16 == kSummoned) return kNameSummoned;
    if (const int who = MateOf(a)) return kNameMates + static_cast<std::uint32_t>(who);
    return IsFoe(a) ? Read<std::uint32_t>(a + kId) : 0;
}
std::uint32_t FightWithEffects(std::uintptr_t data) {
    for (int i = 0; i < kActorCount; ++i)
        if (const std::uintptr_t a = Actor(i); IsFoe(a) && FromHandle(Read<std::uint32_t>(a + kEffects)) == data) return Read<std::uint32_t>(a + kId);
    return 0;
}
std::uintptr_t FightNamed(std::uint32_t name) {
    if (name == kNameMe) return PartnerActor();
    if (name == kNameYou) return Sora();
    if (name == kNameSummoned) return g_extra.actor;
    const int i = name >= kNameMates && name < kNameMates + 10 ? FindMate(static_cast<int>(name - kNameMates)) : name >> 16 ? Find(name) : -1;
    return i >= 0 ? Actor(i) : 0;
}
bool FightTogether() { return g_on && g_run.Together() && LinkNewest(); }
bool FightRuns() { return !g_on || g_run.Runs(); }

void FightTell(std::uint32_t kind, const void* data, int size) {
    if (!g_on || size > static_cast<int>(sizeof(Hit::attack))) return;
    Hit h {};
    h.target = kind;
    std::memcpy(h.attack, data, static_cast<std::size_t>(size));
    g_hits->Add(h);
}

void FightMp(int mp) {
    if (!g_on || mp <= 0) return;
    Hit h {};
    h.target = kMpGift, h.damage = mp;
    g_hits->Add(h);
    Log("fight: the other player gets %d MP", mp);
}

void FightLastHit(std::uintptr_t actor) {
    if (!g_space) return;
    Hit h {};
    h.damage = 9999, h.type = 0x44, h.way[2] = 1;
    DropHits(actor);
    Write<std::uint32_t>(actor, (Read<std::uint32_t>(actor) & ~0x1000080u) | 0x8000);  // nothing hurts him with one of those two
    Land(h, actor, 0);
}

void FightPlace(Pose* mine) {
    if (g_run.Runs()) mine->flags |= kRuns;
    mine->enemyHp = static_cast<std::uint8_t>(g_times);
    mine->defence = static_cast<std::uint8_t>(std::clamp(Read<std::int32_t>(Exe() + kSoraNumbers + kNumDefence), 0, 255));
}

bool FightCastHere() {  // who is in their room is in ours too, before a scene with them
    if (!g_on) return true;
    // The scripts run before we have seen the new room.
    static int soon = -1;
    static std::uint32_t since = 0;
    const int here = static_cast<int>(Read<std::uint32_t>(Exe() + kRoomSet) << 16 | Read<std::uint32_t>(Exe() + kWorld) << 8 | Read<std::uint32_t>(Exe() + kRoom));
    if (here != g_place) {
        if (here != soon) soon = here, since = GetTickCount();
        return GetTickCount() - since >= SceneCast::kLongestMs;
    }
    soon = -1;
    if (!g_run.Follows()) return true;
    bool missing = false;
    g_foes.Each(g_now, [&](const Foe& f) {
        const auto done = g_done.find(f.id);
        missing |= !Mate(f) && Find(f.id) < 0 && !(done != g_done.end() && done->second == f.gen);
    });
    const bool waited = g_cast.Waiting(), waits = g_cast.Waits(g_foes.Any(), missing, GetTickCount());
    if (waits != waited) Log("fight: the scene %s", waits ? "waits until everybody in their room is here too" : missing ? "begins, somebody is still missing" : "begins");
    return !waits;
}
bool FightMateStands(int who) { return FindMate(who) >= 0; }
bool FightCameLate() { return g_loading != 0; }
void FightCopied() { g_owed.Copied(); }
void FightContinued() {
    if (const int again = g_owed.Continued()) Log("fight: %d EXP of the other player's fights once more", again);
}

bool FightCatchesUp() { return g_catchUp.On(); }
void FightForget() { g_owed.Clear(), g_told.clear(), g_foes.Clear(), g_lastWords.clear(); }

void FightFrame(const Pose& mine, std::uint32_t nowMs) {
    if (!g_on) return;
    g_now = nowMs;
    const Pose* peer = LinkNewest();
    const auto now = [](std::uintptr_t at) { return Read<std::uint32_t>(Exe() + at); };
    const Halves* half = g_half && g_half->world == static_cast<int>(now(kWorld)) && g_half->room == static_cast<int>(now(kRoom)) ? g_half
        : SecondHalf(now(kWorld), now(kRoom), now(kRoomSet), reinterpret_cast<const std::uint8_t*>(Exe() + kStoryA));
    if (now(kLoading)) {
        g_catchUp.Loads(half && peer && peer->world == now(kWorld) && peer->room == now(kRoom) && peer->set == now(kRoomSet) && peer->flags & kInRoom && peer->field);
    } else if (g_catchUp.Frame(now(kAppMode) == kModeRoom && Sora() && !(now(kInCutscene) & kEventBit), SceneMoves(), nowMs) && half) {
        Log("fight: in its second half: the room hears %d, %d, which we missed", half->a, half->b);
        g_tell(half->a, half->b);
    }
    if (g_catchUp.On() && !g_half && now(kLoading)) {
        g_half = half;
        Write<std::uint8_t>(Exe() + kStoryA + half->stepAt, static_cast<std::uint8_t>(half->from));
        Log("fight: they are in its second half: our room loads at step %d, not %d", half->from, half->step);
    } else if (g_half && !g_catchUp.On()) {
        const std::uintptr_t at = Exe() + kStoryA + g_half->stepAt;
        const bool still = Read<std::uint8_t>(at) == g_half->from;
        if (still) Write<std::uint8_t>(at, static_cast<std::uint8_t>(g_half->step));
        Log("fight: in its second half too%s", still ? ", but the room didn't get there by itself" : "");
        g_half = nullptr;
    }
    // In the Game Over menu the room is still loaded, but nobody plays it.
    // With the room's version: the square before Leon and with him are two places. One took him away as an enemy the other
    // didn't have, and his scene waited for him for ever (2027-01-01).
    const auto placeOf = [](const Pose& p) { return p.flags & kInRoom && (p.hp || p.field) ? p.set << 16 | p.world << 8 | p.room : -1; };
    // In the Dive to the Heart too: its lessons are shared (kh1_story.cpp). Each with their own, two Darksides fell one after the other (2027-01-01).
    const int place = placeOf(mine), theirs = peer && !OwnDive(peer->world, peer->room) ? placeOf(*peer) : -1;
    if (peer && !LinkHost()) g_times = std::clamp<int>(peer->enemyHp, 1, 3);
    if (place != g_place) g_cast.NewRoom(GetTickCount());
    if (place != g_place) g_place = place, g_roomSince = nowMs, g_foes.Clear(), g_done.clear(), g_asked.clear(), g_lastWords.clear(), g_words.Clear(), g_parts.Clear(), g_loading = 0;
    const bool ran = g_run.Runs(), followed = g_run.Follows();
    g_run.Frame(LinkHost(), place, theirs, peer && peer->flags & kRuns);
    if (place >= 0 && (ran != g_run.Runs() || followed != g_run.Follows())) {
        Log("fight: %s", g_run.Follows() ? "the other player's game runs the enemies here" : "our game runs the enemies here");
        g_roomSince = nowMs;
        if (!g_run.Follows()) {
            g_foes.Clear();
            for (Slot& s : g_slots) s.falling = s.copy && s.now.state & kFoeDead, s.copy = false, s.motion = ~0u;  // they go on by themselves from where they stand
            // Donald or Goofy, up again in their game: ours still has him in that pose, and ends it only for somebody knocked out.
            for (int i = 0; i < kActorCount; ++i) {
                const std::uintptr_t a = Actor(i);
                if (g_slots[i].fell && Here(a) && MateOf(a) && Read<std::uint32_t>(a) & 0x80 && !(Read<std::uint32_t>(a + kAilments) & kFalling))
                    Write<std::uint32_t>(a + kAilments, Read<std::uint32_t>(a + kAilments) | kKnockedOut);
                g_slots[i].fell = false;
            }
        }
    }
    for (int i = 0; i < kActorCount; ++i) {
        Slot& s = g_slots[i];
        if (!s.id || Here(Actor(i))) continue;
        if (g_log) Log("fight: %X/%u is gone (HP %u, status %X)", s.id, s.gen, s.now.hp, Status(Actor(i)));
        if (g_run.Runs() && s.beaten && s.now.hp && place == g_place) {
            s.now.hp = 0, s.now.state |= kFoeDead;
            g_lastWords[s.id] = {s.now, nowMs + kLastWordsMs};
        }
        s.id = 0;
    }
    ScaleHp();
    TestHits();
    bool boss = false;
    for (int i = 0; i < kActorCount && !boss; ++i) {
        const std::uintptr_t a = Actor(i), n = IsFoe(a) && IsBoss(WhoIs(a)) ? Numbers(a) : 0;
        boss = n && Read<std::int32_t>(n + kNumHp) > 0 && !SlotOf(i).ending && !(Status(a) & kBeatenBit);
    }
    const bool was = g_boss;
    g_boss = g_bossFight.Frame(place, boss, Read<std::uint32_t>(Exe() + kInBattle) & 1, nowMs);
    if (was != g_boss) Log("fight: %s", g_boss ? "a boss: who is knocked out has to be healed" : "the boss fight is over");
    if (const std::uintptr_t them = PartnerActor(); them && peer) {
        // Whoever healed them here (Donald, our Cure or item) healed the other player.
        static int given = 0, givenMp = 0;
        const std::uintptr_t n = Numbers(them);
        if (n && n == g_space + 0x8000) FightHeal(Read<std::int32_t>(n + kNumHp) - given), FightMp(Read<std::int32_t>(n + kNumMp) - givenMp);
        PartnerNumbers(*peer);
        given = peer->hp, givenMp = peer->mp;
        const std::uint32_t ailments = Read<std::uint32_t>(them + kAilments) & ~(kFalling | kKnockedOut);
        Write<std::uint32_t>(them + kAilments, peer->hp ? ailments : ailments | kKnockedOut);
        Write<std::uint32_t>(them + kStatus, (Status(them) & ~kTeamBits) | (g_run.Runs() && g_run.Together() ? kTeamParty : 0));
    }
    if (g_owed.Any() && mine.field && mine.hp && Sora()) {
        const int exp = g_owed.Pay();
        g_giving = true;
        Call<ExpFn>(kExpAt)(Sora() + kPos, exp);
        g_giving = false;
        Log("fight: %d EXP from the other player's fight", exp);
    }
    while (!g_told.empty() && mine.field && g_run.Together()) {  // in a scene or a load the room hears nothing
        const Word w = g_told.front();
        g_told.pop_front();
        if (w.place != g_place || !g_words.Theirs(w.a, w.b)) continue;
        Log("fight: the room hears %d, %d from the other game", w.a, w.b);
        g_tell(w.a, w.b);
    }
    TellFresh();
    if (!peer) return g_told.clear(), g_hits->Forget();
    if (g_run.Runs() && g_run.Together()) SendFoes(mine), TellParts();
    TellTowardLeon(mine, theirs != place);
    if (g_run.Follows()) FollowRoom();
    SlowDown();
    HitPacket p {};
    p.magic = kHitMagic, p.version = kVersion, p.world = mine.world, p.room = mine.room;
    LinkSend(&p, g_hits->Fill(&p));
}

bool FightHeard(const void* data, int len) {
    std::uint32_t magic = 0;
    if (len < 8) return false;
    std::memcpy(&magic, data, 4);
    if (magic == kFoeMagic) {
        FoePacket p {};
        if (len < kFoeHead || len > static_cast<int>(sizeof(p))) return true;
        std::memcpy(&p, data, len);
        if (p.version != kVersion || p.count > kFoesInPacket || len != kFoeHead + p.count * static_cast<int>(sizeof(Foe))) return true;
        if (g_on && g_run.Follows() && (p.world << 8 | p.room) == (g_place & 0xFFFF)) g_foes.Push(p, GetTickCount());
        return true;
    }
    if (magic != kHitMagic) return false;
    HitPacket p {};
    if (len < kHitHead || len > static_cast<int>(sizeof(p))) return true;
    std::memcpy(&p, data, len);
    if (p.version != kVersion || p.count > kHitsInPacket || len != kHitHead + p.count * static_cast<int>(sizeof(Hit))) return true;
    if (g_on) g_hits->Hear(p, Take);
    return true;
}

}  // namespace kh1coop
