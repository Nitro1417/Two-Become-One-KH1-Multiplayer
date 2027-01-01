// The five special attacks (Sonic Blade, Ars Arcanum, Strike Raid, Ragnarok, Trinity Limit) as the other player sees them. The game
// has one set of code for them that works on Sora alone, with the room's light and time, so it can't run for a second one. The
// moves come with the poses; what was missing is the blaze around them. All of that are effects out of one file (xl_limit.dat),
// which every game has loaded, whoever has the abilities. So each game says about 30 times a second which effects of that
// file it has going and where; the other one makes the new ones, moves them along and ends those that aren't named any more.
// What a summoned creature does (kh1_summon.cpp) is effects of its own file: the same way, as a sixth and a seventh set.
// And what an enemy's own program makes, which only runs in one of the games (the Phantom's heart, whose colour says what hurts him,
// and the numbers of his count): effects of that enemy's file, told by the game that runs it. What belongs to an attack or a hit is
// made by both already; what comes out of the actors' own step (kActorsStep) isn't, nor what his scripts make (kActionStep): a boss's
// main script runs in one game only, and the Darkside fought without any light on the other screen (2026-12-31).
// Some scripts run in both games (kh1_cast.cpp). What they make is matched with what the other game tells, and goes when that goes:
// such a script may be cut off here before it has put its lights out.
#include <windows.h>

#include <cmath>
#include <cstring>
#include <deque>
#include <vector>

#include "kh1.hpp"
#include "kh1_fight.hpp"
#include "kh1_proto.hpp"

namespace kh1coop {
namespace {

using namespace game;

constexpr int kMost = 14, kFloats = 16, kPacks = 7, kCreature = 5, kCalling = 6, kFoe = 7;
constexpr int kGroups = 4;       // a packet each: 0 for the players' own, the rest for enemies'
constexpr std::uint8_t kBehind = 1, kBy = 2;
constexpr std::uint32_t kEveryMs = 33, kSilentMs = 500;

#pragma pack(push, 1)
struct Effect {
    std::uint16_t id;
    std::uint8_t pack;      // which of the five, or kCreature, kCalling, kFoe
    std::uint8_t fades;     // it is told to run out; looping ones are taken away instead
    std::uint8_t how;       // kBehind: drawn before the others; kBy: made by kEffectBy
    std::uint16_t which;    // of its effects, and how it hangs on somebody
    std::uint32_t holder;   // FightName of who it hangs on, 0 = nobody
    std::uint32_t owner;    // FightName of the enemy whose file it is out of
    float at[kFloats];      // place, turn, size, colour, as the game has them one after the other
};
struct EffectPacket {
    std::uint32_t magic;
    std::uint16_t version;
    std::uint8_t world, room, group, count;
    std::uint32_t number;
    Effect effects[kMost];
};
#pragma pack(pop)
constexpr int kHead = sizeof(EffectPacket) - sizeof(EffectPacket::effects);
static_assert(sizeof(EffectPacket) <= 1200);

struct Live {
    std::uintptr_t slot;
    std::uint32_t born;     // the game's own number of it: slots are used again
    Effect e;
    int group;
    std::uint32_t ms = 0;   // when we made it
    bool own = false;       // by a script or a thing that runs here too: that one moves it
    bool action = false;    // by a script
};
std::vector<Live> g_ours, g_theirs;
// Of enemies the other game runs, but made here by something an attack has put out, which both games play. Theirs of the same
// kind at about the same time is this one, and not shown a second time.
std::vector<Live> g_byItself;
constexpr std::uint32_t kSameMs = 1500, kOwnMs = 700;  // kOwnMs: for what made it here to end it by itself
struct Late {
    std::uintptr_t slot;
    std::uint32_t born, due;
};
std::vector<Late> g_late;
struct Waiting {
    EffectPacket p;
    std::uint32_t due;
};
std::deque<Waiting> g_waiting;
std::uintptr_t g_holder = 0;
std::uint16_t g_nextId = 1;
std::uint32_t g_number = 0, g_heardNumber[kGroups] = {}, g_heardMs[kGroups] = {};
bool g_on = false, g_making = false, g_by = false, g_actors = false, g_action = false;
int g_place = -1;

using MakeFn = std::uintptr_t(__fastcall*)(std::uintptr_t, std::uint32_t, std::uint32_t);
using HeldFn = std::uintptr_t(__fastcall*)(std::uintptr_t, std::uintptr_t, std::uint32_t);
using ByFn = std::uintptr_t(__fastcall*)(std::uintptr_t, std::uint32_t);
using StepFn = std::uint64_t(__fastcall*)(std::uintptr_t);
MakeFn g_make = nullptr;
ByFn g_makeBy = nullptr;
StepFn g_actorsStep = nullptr;
HeldFn g_held = nullptr;

std::uintptr_t FromHandle(std::uint32_t h) { return h ? Call<std::uintptr_t(__fastcall*)(std::uint32_t)>(kFromHandle)(h) : 0; }

std::uintptr_t Pack(int i, bool ours) {
    if (i >= kCreature) {
        if (!ours) return i == kCreature ? g_extra.effects : g_extra.calling;
        const std::uintptr_t bundle = Read<std::uintptr_t>(Exe() + (i == kCreature ? kSummonBundle : kSummonFirst));
        return bundle ? bundle + Read<std::int32_t>(bundle + (i == kCreature ? kSummonEffects : kSummonCalling)) : 0;
    }
    const std::uintptr_t file = Read<std::uintptr_t>(Exe() + kLimitFile);
    return file ? file + Read<std::int32_t>(file + kLimitPacks + 4 * i) : 0;
}

bool Lives(const Live& l) {
    return l.slot && (Read<std::uint32_t>(l.slot + kEffectState) & 3) && Read<std::uint32_t>(l.slot + kEffectBorn) == l.born;
}

int Emptiest() {
    int n[kGroups] = {};
    for (const Live& l : g_ours) ++n[l.group];
    int best = 1;
    for (int g = 2; g < kGroups; ++g)
        if (n[g] < n[best]) best = g;
    return best;
}

void End(const Live& l) {
    if (Lives(l)) Call<void(__fastcall*)(std::uintptr_t)>(kEffectGone)(l.slot);
}

// No longer named by their game.
void Gone(const Live& l) {
    if (!l.own) return End(l);
    if (Lives(l)) g_late.push_back({l.slot, l.born, GetTickCount() + kOwnMs});
}

void MadeHere(std::uint32_t owner, std::uint32_t which, std::uintptr_t slot) {
    const std::uint32_t now = GetTickCount(), born = Read<std::uint32_t>(slot + kEffectBorn);
    for (Live& l : g_theirs) {
        if (l.own || l.e.owner != owner || l.e.which != which || now - l.ms > kSameMs) continue;
        End(l);
        l.slot = slot, l.born = born, l.own = true, l.action = g_action;
        return;
    }
    std::erase_if(g_byItself, [&](const Live& l) { return now - l.ms > kSameMs && !(l.action && Lives(l)); });
    Live l {};
    l.slot = slot, l.born = born, l.own = true, l.action = g_action;
    l.e.owner = owner, l.e.which = static_cast<std::uint16_t>(which), l.ms = now;
    g_byItself.push_back(l);
}
bool IsHere(const Effect& e, int group) {
    for (auto l = g_byItself.begin(); l != g_byItself.end(); ++l)
        if (l->e.owner == e.owner && l->e.which == e.which && GetTickCount() - l->ms <= kSameMs) {
            l->e = e, l->group = group;
            g_theirs.push_back(*l);
            return g_byItself.erase(l), true;
        }
    return false;
}

std::uintptr_t __fastcall HookMake(std::uintptr_t data, std::uint32_t which, std::uint32_t order) {
    const std::uintptr_t slot = g_make(data, which, order);
    if (!slot || g_making || !g_on) return slot;
    int pack = 0;
    while (pack < kPacks && data != Pack(pack, true)) ++pack;
    // In a scene both games have the whole of it, each at its own moment.
    const std::uint32_t owner = pack == kFoe && (g_actors || g_action) && !(Read<std::uint32_t>(Exe() + kInCutscene) & kEventBit) ? FightWithEffects(data) : 0;
    if (pack == kFoe ? !owner : g_place < 0) return slot;
    if (owner && FightFollows()) return MadeHere(owner, which, slot), slot;
    const std::uint32_t holder = g_holder ? FightName(g_holder) : 0;
    if (g_holder && !holder && pack != kFoe) return slot;
    std::erase_if(g_ours, [](const Live& l) { return !Lives(l); });
    const auto how = static_cast<std::uint8_t>((static_cast<std::int32_t>(order) < 0 ? kBehind : 0) | (g_by ? kBy : 0));
    g_ours.push_back({slot, Read<std::uint32_t>(slot + kEffectBorn), {g_nextId++, static_cast<std::uint8_t>(pack), 0, how, static_cast<std::uint16_t>(which), holder, owner, {}}, pack == kFoe ? Emptiest() : 0});
    return slot;
}
std::uintptr_t __fastcall HookBy(std::uintptr_t actor, std::uint32_t which) {
    const std::uintptr_t before = g_holder;
    const bool by = g_by;
    g_holder = actor, g_by = true;
    const std::uintptr_t slot = g_makeBy(actor, which);
    g_holder = before, g_by = by;
    return slot;
}
std::uint64_t __fastcall HookActors(std::uintptr_t task) {
    g_actors = true;
    const std::uint64_t r = g_actorsStep(task);
    g_actors = false;
    return r;
}
std::uintptr_t __fastcall HookHeld(std::uintptr_t actor, std::uintptr_t data, std::uint32_t which) {
    const std::uintptr_t before = g_holder;
    g_holder = actor;
    const std::uintptr_t slot = g_held(actor, data, which);
    g_holder = before;
    return slot;
}

void Say(int group) {
    static bool more[kGroups] = {};
    EffectPacket p {};
    p.magic = kLimitMagic, p.version = kVersion, p.world = static_cast<std::uint8_t>(g_place >> 8), p.room = static_cast<std::uint8_t>(g_place);
    p.group = static_cast<std::uint8_t>(group);
    // Too many at once: the newest.
    for (auto l = g_ours.rbegin(); l != g_ours.rend() && p.count < kMost && (!group || FightRuns()); ++l) {
        if (l->group != group) continue;
        if (const std::uintptr_t at = FromHandle(Read<std::uint32_t>(l->slot))) std::memcpy(l->e.at, reinterpret_cast<const void*>(at), sizeof(l->e.at));
        if (const std::uintptr_t ends = FromHandle(Read<std::uint32_t>(l->slot + kEffectEnds))) l->e.fades = Read<std::uint8_t>(ends) != 0;
        p.effects[p.count++] = l->e;
    }
    if (!p.count && !more[group]) return;
    more[group] = p.count != 0;
    p.number = ++g_number;
    LinkSend(&p, kHead + p.count * static_cast<int>(sizeof(Effect)));
}

void Place(const Live& l, const Effect& e) {
    const std::uintptr_t at = Lives(l) ? FromHandle(Read<std::uint32_t>(l.slot)) : 0;
    const int from = e.holder ? 8 : 0;  // who it hangs on moves it
    if (at) std::memcpy(reinterpret_cast<void*>(at + 4 * from), e.at + from, 4 * (kFloats - from));
    if (const std::uintptr_t ends = at && e.fades ? FromHandle(Read<std::uint32_t>(l.slot + kEffectEnds)) : 0) Write<std::uint8_t>(ends, 1);
}

void Show(const EffectPacket& p) {
    std::erase_if(g_theirs, [&](const Live& l) {
        if (l.group != p.group) return false;
        for (int i = 0; i < p.count; ++i)
            if (p.effects[i].id == l.e.id) return false;
        return Gone(l), true;
    });
    for (int i = 0; i < p.count; ++i) {
        const Effect& e = p.effects[i];
        const Live* have = nullptr;
        for (const Live& l : g_theirs)
            if (l.e.id == e.id) have = &l;
        if (have) {
            if (!have->own) Place(*have, e);
            continue;
        }
        const std::uintptr_t owner = e.pack == kFoe ? FightNamed(e.owner) : 0, holder = e.holder ? FightNamed(e.holder) : 0;
        const std::uintptr_t data = e.pack < kPacks ? Pack(e.pack, false) : owner ? FromHandle(Read<std::uint32_t>(owner + kEffects)) : 0;
        if (!data || (e.holder && !holder)) continue;
        if (owner && IsHere(e, p.group)) continue;
        g_making = true;
        const std::uintptr_t slot = holder && e.how & kBy ? g_makeBy(holder, e.which) : holder ? g_held(holder, data, e.which)
                                    : g_make(data, e.which, static_cast<std::uint32_t>(e.how & kBehind ? kEffectBehind : kEffectOrder));
        g_making = false;
        if (!slot) continue;
        g_theirs.push_back({slot, Read<std::uint32_t>(slot + kEffectBorn), e, p.group, GetTickCount()});
        Place(g_theirs.back(), e);
        static std::uint32_t said = 0;
        if (const std::uint32_t now = GetTickCount(); now - said > 3000 && e.pack < kCreature) said = now, Log("limit: the other player's special attack %d is seen", e.pack);
    }
}

void Forget(bool gone) {
    if (!gone)
        for (const Live& l : g_theirs) End(l);
    g_theirs.clear(), g_waiting.clear(), g_byItself.clear(), g_late.clear();
}
void Silent(int group) {
    std::erase_if(g_theirs, [&](const Live& l) { return l.group == group && (Gone(l), true); });
}

}  // namespace

// Their creature's files are about to go: nothing may show anything out of them.
void LimitDropCreature() {
    std::erase_if(g_theirs, [](const Live& l) { return (l.e.pack == kCreature || l.e.pack == kCalling) && (End(l), true); });
}

std::uint32_t LimitAction(std::uint32_t(__fastcall* step)(std::uintptr_t), std::uintptr_t task) {
    const bool was = g_action;
    g_action = true;
    const std::uint32_t r = step(task);
    g_action = was;
    return r;
}

// The scripts of this enemy are cut off here: what they made and the other game never named goes too.
void LimitCut(std::uint32_t owner) {
    std::erase_if(g_byItself, [&](const Live& l) { return l.action && l.e.owner == owner && (End(l), true); });
}

void LimitInit() {
    g_on = Hook(kEffectMake, reinterpret_cast<void*>(&HookMake), reinterpret_cast<void**>(&g_make)) &&
           Hook(kEffectHeld, reinterpret_cast<void*>(&HookHeld), reinterpret_cast<void**>(&g_held)) &&
           Hook(kEffectBy, reinterpret_cast<void*>(&HookBy), reinterpret_cast<void**>(&g_makeBy)) &&
           Hook(kActorsStep, reinterpret_cast<void*>(&HookActors), reinterpret_cast<void**>(&g_actorsStep));
    if (!g_on) Log("limit: OFF: the other player's special attacks show without their effects");
}

bool LimitHeard(const void* data, int len) {
    EffectPacket p {};
    if (len < kHead || len > static_cast<int>(sizeof(p))) return false;
    std::memcpy(&p, data, static_cast<std::size_t>(len));
    if (p.magic != kLimitMagic) return false;
    if (p.version != kVersion || p.count > kMost || p.group >= kGroups || len != kHead + p.count * static_cast<int>(sizeof(Effect))) return true;
    for (int i = 0; i < p.count; ++i) {
        if (p.effects[i].pack > kFoe) return true;
        for (const float f : p.effects[i].at)
            if (!std::isfinite(f) || std::fabs(f) > 1e6f) return true;
    }
    if (g_on) g_waiting.push_back({p, GetTickCount() + PoseBuffer::kDelayMs});
    return true;
}

void LimitFrame(const Pose& mine, std::uint32_t nowMs) {
    if (!g_on) return;
    const int place = FightTogether() ? mine.world << 8 | mine.room : -1;
    std::erase_if(g_ours, [](const Live& l) { return !Lives(l); });
    if (place != g_place) Forget(true), g_place = place;  // a room takes its effects along
    if (place < 0) return;
    static std::uint32_t last = 0;
    if (nowMs - last >= kEveryMs) {
        last = nowMs;
        for (int g = 0; g < kGroups; ++g) Say(g);
    }
    while (!g_waiting.empty() && static_cast<std::int32_t>(GetTickCount() - g_waiting.front().due) >= 0) {
        const EffectPacket p = g_waiting.front().p;
        g_waiting.pop_front();
        const bool newer = static_cast<std::int32_t>(p.number - g_heardNumber[p.group]) > 0 || GetTickCount() - g_heardMs[p.group] > 5000;  // or a new run of their game
        if ((p.world << 8 | p.room) != place || !newer) continue;
        g_heardNumber[p.group] = p.number, g_heardMs[p.group] = GetTickCount();
        Show(p);
    }
    for (int g = 0; g < kGroups; ++g)
        if (GetTickCount() - g_heardMs[g] > kSilentMs) Silent(g);
    std::erase_if(g_late, [](const Late& l) { return static_cast<std::int32_t>(GetTickCount() - l.due) >= 0 && (End({l.slot, l.born, {}, 0}), true); });
}

}  // namespace kh1coop
