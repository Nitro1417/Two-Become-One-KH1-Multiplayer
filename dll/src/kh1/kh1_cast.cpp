// Spells of the other player are seen: the same script that makes ours runs on their character here, with all it puts into the
// room. Everybody's spells (Sora's, Donald's, Goofy's) begin in one place, kCast; what an enemy does beside its motions (a breath
// of fire, a shot) in another, kMove, for those whose game runs the room. The game the caster belongs to says so to the
// other, which begins the same spell on its own figure of them. What such a spell hits counts for nothing (HookMakeHit in
// kh1_fight.cpp): the caster's game says that. Motions a script asks for are left out: those come with the poses.
#include <windows.h>

#include <cstdio>
#include <cstring>
#include <deque>
#include <map>

#include "kh1.hpp"
#include "kh1_fight.hpp"

namespace kh1coop {
namespace {

using namespace game;

struct Target {
    std::uint32_t who;  // handle
    std::uint32_t how;
};
using CastFn = std::uint64_t(__fastcall*)(std::uintptr_t, int, const Target*);
CastFn g_cast = nullptr;

#pragma pack(push, 1)
struct Told {
    std::uint32_t by, at, how;  // FightName; how: of a spell
    std::uint8_t spell;         // or which of the enemy's scripts
    bool move;                  // an enemy's
    bool atYou;                 // whom it goes for if it asks for Sora: the player who hears this
    std::int32_t more[2];       // what its script is given, as places in its file; 0 = nothing
};
#pragma pack(pop)
struct Waiting {
    Told what;
    std::uint32_t due;
};
std::deque<Waiting> g_waiting;
constexpr int kSpells = 7;                 // Fire to Aero
constexpr int kAero = 6;
// How long a script may go on here. The wind Aero leaves is for the party's own step to end, which a copy hasn't: so the script is
// over before the wind starts.
constexpr std::uint32_t kSpellMs = 6000, kAeroMs = 850, kMoveMs = 15000;
constexpr int kMostMoves = 64, kFileMost = 0x100000;
bool g_on = false, g_beginning = false;
std::uintptr_t g_busy = 0;                 // whose script runs right now
std::map<std::uintptr_t, std::uint32_t> g_until;  // whose scripts are ours to show, but for the other player's

std::uintptr_t FromHandle(std::uint32_t h) { return h ? Call<std::uintptr_t(__fastcall*)(std::uint32_t)>(kFromHandle)(h) : 0; }
std::uint32_t HandleOf(std::uintptr_t p) { return p ? Call<std::uint32_t(__fastcall*)(std::uintptr_t)>(kHandleOf)(p) : 0; }

// Scripts look into what only somebody of the party has (combos, guards, Aero). Theirs has none, and must not keep one: the game
// would take it for one of the party. So it has a copy of our Sora's for as long as its script runs.
class Lent {
public:
    explicit Lent(std::uintptr_t actor) {
        const std::uintptr_t sora = Read<std::uintptr_t>(Exe() + kSoraActor);
        if (actor != PartnerActor() || Read<std::uint32_t>(actor + kFighter) || !sora) return;
        const std::uintptr_t his = FromHandle(Read<std::uint32_t>(sora + kFighter)), copy = PartnerSpace() + 0x9400;
        if (!his) return;
        std::memcpy(reinterpret_cast<void*>(copy), reinterpret_cast<const void*>(his), kFighterSize);
        actor_ = actor;
        Write<std::uint32_t>(actor + kFighter, HandleOf(copy));
    }
    ~Lent() {
        if (actor_) Write<std::uint32_t>(actor_ + kFighter, 0);
    }
    Lent(const Lent&) = delete;
    Lent& operator=(const Lent&) = delete;

private:
    std::uintptr_t actor_ = 0;
};

std::uint64_t __fastcall HookCast(std::uintptr_t actor, int spell, const Target* at) {
    if (g_on && !g_beginning && spell >= 0 && spell < kSpells && at && FightTogether()) {
        const Told t {FightName(actor), FightName(FromHandle(at->who)), at->how, static_cast<std::uint8_t>(spell), false, false, {}};
        if (t.by == kNameMe || t.by == kNameSummoned || (t.by >= kNameMates && t.by < kNameMates + 10 && FightRuns())) FightTell(kCastNews, &t, sizeof(t));
    }
    return g_cast(actor, spell, at);
}

using MoveFn = std::uint64_t(__fastcall*)(std::uintptr_t, int, std::uintptr_t, std::uintptr_t, std::uintptr_t);
MoveFn g_move = nullptr;
std::uint64_t __fastcall HookMove(std::uintptr_t actor, int which, std::uintptr_t at, std::uintptr_t c, std::uintptr_t d) {
    if (g_on && FightTogether() && FightRuns()) {
        const std::uintptr_t file = FromHandle(Read<std::uint32_t>(actor + kMoves));
        const auto place = [&](std::uintptr_t p) { return p > file && p - file < kFileMost ? static_cast<std::int32_t>(p - file) : 0; };
        const Told t {FightName(actor), FightName(at), 0, static_cast<std::uint8_t>(which), true, PreyThem(actor), {place(c), place(d)}};
        const bool whole = (!c || t.more[0]) && (!d || t.more[1]);
        if (t.by >> 16 && file && which >= 0 && which < kMostMoves && whole) FightTell(kCastNews, &t, sizeof(t));
        else Log("cast: %X does %d: not told (%llX %llX of %llX)", t.by, which, c, d, file);
    }
    return g_move(actor, which, at, c, d);
}

void BeginMove(const Told& t, std::uintptr_t actor, std::uint32_t nowMs) {
    const std::uintptr_t file = FromHandle(Read<std::uint32_t>(actor + kMoves));
    if (!file || t.spell >= Read<std::uint32_t>(file) || FightRuns()) return;
    g_until[actor] = nowMs + kMoveMs;
    PreyTold(actor, !t.atYou);
    const auto given = [&](std::int32_t at) { return at > 0 && at < kFileMost ? file + at : 0; };
    g_move(actor, t.spell, FightNamed(t.at), given(t.more[0]), given(t.more[1]));
    Log("cast: %X does %d at %X: shown", t.by, t.spell, t.at);
}

void Begin(const Told& t, std::uint32_t nowMs) {
    const std::uintptr_t actor = FightNamed(t.by);
    if (!actor) return;
    if (t.move) return BeginMove(t, actor, nowMs);
    const Target at {HandleOf(FightNamed(t.at)), t.how};
    if (actor != PartnerActor()) g_until[actor] = nowMs + (t.spell == kAero ? kAeroMs : kSpellMs);
    const Lent lent(actor);
    g_beginning = true;
    const auto r = g_cast(actor, t.spell, &at);
    g_beginning = false;
    Log("cast: %s casts spell %d (%u) at %X: %s", actor == PartnerActor() ? "the other player" : t.by == kNameSummoned ? "their creature" : "one of the party", t.spell, t.how, t.at,
        r ? "shown" : "we don't have it");
}

// The wind that stays around somebody after Aero. The spell's script starts it only for somebody of the party, and it would be
// missing for a player who walks in later: so it follows what the other game says (Pose::holds).
void Wind(bool blows) {
    constexpr int kRing = 3, kStays = 0x8002;
    static std::uintptr_t around = 0, effect = 0;
    const std::uintptr_t them = PartnerActor(), file = Exe() + kSpellFiles + kAero * kSpellFile;
    if (them != around) around = them, effect = 0;  // it goes with the character
    if (!them || blows == (effect != 0)) return;
    if (!blows) {
        if (const std::uintptr_t ends = FromHandle(Read<std::uint32_t>(effect + kEffectEnds))) Write<std::uint8_t>(ends, 1);
        effect = 0;
        return;
    }
    const std::uintptr_t data = Read<std::uint32_t>(file) ? Read<std::uintptr_t>(file + kSpellData) : 0;
    if (!data) return;  // we don't have Aero yet
    using EffectFn = std::uintptr_t(__fastcall*)(std::uintptr_t, int, std::uintptr_t, int, float);
    effect = Call<EffectFn>(kEffectOn)(data + Read<std::int32_t>(data + kSpellEffects), kRing, them, kStays, 0.0f);
    const std::uintptr_t size = effect ? FromHandle(Read<std::uint32_t>(effect + kEffectSize)) : 0;
    for (int i = 0; size && i < 3; ++i) Write<float>(size + 4 * i, Read<float>(Exe() + kSizes));
}

// For tests only: KH1COOP_TEST_MOVE names a file "<enemy's id in hex> <which of its scripts> <1 = at us, 2 = at them>": done once.
// Script 255: what those who take hold of a player do.
char g_testFile[MAX_PATH] = "";
void TestMove() {
    if (!g_testFile[0] || GetFileAttributesA(g_testFile) == INVALID_FILE_ATTRIBUTES) return;
    std::uint32_t id = 0, which = 0, at = 0;
    if (FILE* f = nullptr; !fopen_s(&f, g_testFile, "r") && f) {
        if (fscanf_s(f, "%x %u %u", &id, &which, &at) != 3) id = 0;
        std::fclose(f);
    }
    DeleteFileA(g_testFile);
    const std::uintptr_t actor = id ? FightNamed(id) : 0, file = actor ? FromHandle(Read<std::uint32_t>(actor + kMoves)) : 0;
    const std::uintptr_t victim = at == 2 ? PartnerActor() : Read<std::uintptr_t>(Exe() + kSoraActor);
    if (which == 255 && actor && victim) return GrabTest(actor, victim);
    if (!file || which >= Read<std::uint32_t>(file) || !victim) return Log("cast: test: %X has no script %u", id, which);
    Log("cast: test: %X does %u of %u at %s", id, which, Read<std::uint32_t>(file), at == 2 ? "them" : "us");
    HookMove(actor, static_cast<int>(which), victim, 0, 0);
}

}  // namespace

bool CastBusy(std::uintptr_t actor) { return actor && actor == g_busy; }

bool CastShows(std::uintptr_t actor) {
    if (!g_on) return false;
    if (actor == PartnerActor()) return actor != 0;
    const auto it = g_until.find(actor);
    return it != g_until.end() && static_cast<std::int32_t>(it->second - GetTickCount()) > 0;
}

std::uint32_t CastStep(std::uintptr_t actor, std::uint32_t(__fastcall* step)(std::uintptr_t), std::uintptr_t task) {
    const Lent lent(actor);
    g_busy = actor;
    const std::uint32_t r = step(task);
    g_busy = 0;
    return r;
}

void CastHeard(const void* data) {
    Told t {};
    std::memcpy(&t, data, sizeof(t));
    if (!g_on || t.spell >= (t.move ? kMostMoves : kSpells) || g_waiting.size() >= 32) return;
    g_waiting.push_back({t, GetTickCount() + PoseBuffer::kDelayMs});  // they are shown that much later, too
}

void CastFrame(const Pose& mine, std::uint32_t nowMs) {
    if (const Pose* peer = LinkNewest(); g_on && peer) Wind(peer->holds & 2);
    if (!g_on || !mine.field || !FightTogether()) return g_waiting.clear(), g_until.clear();
    TestMove();
    while (!g_waiting.empty() && static_cast<std::int32_t>(nowMs - g_waiting.front().due) >= 0) {
        const Told t = g_waiting.front().what;
        g_waiting.pop_front();
        Begin(t, nowMs);
    }
}

void CastInit() {
    GetEnvironmentVariableA("KH1COOP_TEST_MOVE", g_testFile, sizeof(g_testFile));
    g_on = Hook(kCast, reinterpret_cast<void*>(&HookCast), reinterpret_cast<void**>(&g_cast)) &&
           Hook(kMove, reinterpret_cast<void*>(&HookMove), reinterpret_cast<void**>(&g_move));
    if (!g_on) Log("cast: OFF: spells and shots of the other game don't show");
}

}  // namespace kh1coop
