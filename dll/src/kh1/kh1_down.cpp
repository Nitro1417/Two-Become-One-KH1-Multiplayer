// Knocked out instead of a Game Over: as long as the other player is still up, in whatever room, our Sora goes down the way
// Donald and Goofy do. He gets up after a while, soon after the fight, or at once when he is healed. Against a boss there is no
// while: somebody has to heal him, if the other player is there. Both down: Game Over.
#include <windows.h>

#include <cstdio>
#include <intrin.h>

#include <algorithm>
#include <cstring>

#include "kh1.hpp"
#include "kh1_fight.hpp"

namespace kh1coop {
namespace {

using namespace game;

using HitsFn = std::uint64_t(__fastcall*)(std::uintptr_t, std::uintptr_t);
using ChangeHpFn = std::uint32_t(__fastcall*)(std::uintptr_t, int);
using ItemHealsFn = std::uint32_t(__fastcall*)(std::uint32_t, int);
using WhoFn = std::uintptr_t(__fastcall*)(std::uint32_t);
using MotionFn = std::uintptr_t(__fastcall*)(std::uintptr_t, std::uint32_t, float);
using ActorFn = void(__fastcall*)(std::uintptr_t);

constexpr std::int32_t kOutMs = 30000, kAfterFightMs = 6000;  // as in the KH2 mod
constexpr float kLong = 36000.0f;                             // frames: the game's own count must not run out before ours
constexpr std::uint32_t kLiesInWater = 0x6C, kLiesInAir = 0x8D;  // motions
constexpr std::uint32_t kBusy = 4;                           // of an actor's first word
constexpr float kIntoFloating = 12.0f;                        // frames
constexpr int kUpWith = 26;                                   // % of the HP

HitsFn g_hitsOf = nullptr;
ChangeHpFn g_changeHp = nullptr;
ItemHealsFn g_itemHeals = nullptr;
bool g_on = false, g_watching = false, g_fell = false, g_down = false, g_over = false, g_healed = false, g_held = false;
bool g_otherUp = false, g_together = false, g_otherOut = false;  // the other player is still up, wherever; in our room; lies there
std::int32_t g_left = 0;
float g_count = 0;

std::uintptr_t Sora() { return Read<std::uintptr_t>(Exe() + kSoraActor); }
std::uint32_t& Ailments(std::uintptr_t a) { return *reinterpret_cast<std::uint32_t*>(a + kAilments); }
int Hp() { return Read<std::int32_t>(Exe() + kSoraNumbers + kNumHp); }

std::uint32_t __fastcall HookChangeHp(std::uintptr_t actor, int by) {
    const std::uintptr_t from = reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - Exe();
    // An HP orb he lies on doesn't get him up, Donald's Cure does.
    if (by > 0 && g_down && actor == Sora()) from == kHealedByCure || from == kHealedByItem ? void(g_healed = true) : void(by = 0);
    const std::uint32_t left = g_changeHp(actor, by);
    // Whoever cures himself heals the other player along if they are knocked out here.
    if (by > 0 && g_otherOut && !g_down && actor == Sora() && from == kHealedByCure) FightHeal(by);
    if (g_watching && !left && actor == Sora()) g_fell = true;
    return left;
}

// The game leaves somebody with full HP alone, and then nobody would get up.
std::uint32_t __fastcall HookItemHeals(std::uint32_t who, int by) {
    if (by > 0 && g_otherOut && !g_down && !ItemForAll() && Sora() && Call<WhoFn>(kWho)(who) == Sora()) FightHeal(by);
    return g_itemHeals(who, by);
}

void GoDown(std::uintptr_t actor) {
    g_changeHp(actor, -99999);
    if (const auto rules = Read<std::uintptr_t>(Exe() + kRules)) Write<std::uint8_t>(rules + kRuleOutFor, 200);  // from there on we count
    Ailments(actor) |= kFalling;
    g_down = true, g_healed = false, g_left = kOutMs, g_count = kLong;
    Log("down: knocked out");
    char line[32];
    const auto they = [&line](const char* does) {  // a long name doesn't fit the box
        std::snprintf(line, sizeof(line), "%s %s", std::strlen(PeerName()) <= 10 ? PeerName() : "Your partner", does);
        return line;
    };
    !g_together ? Notice(kKnockedOutTitle, "You get up again in a while", they("is still up"))
    : FightBoss() ? Notice(kKnockedOutTitle, "In a boss fight only", they("can heal you"))
                  : Notice(kKnockedOutTitle, they("can heal you"), "or wait to get up");
}

// A boss's script can call a Game Over by itself, whatever HP he has: the Phantom's count, once Donald and Goofy are gone and it has
// run out over the player. Both games play his script, so without this the other player got it as well, alone. The one whose game
// runs the fight is who he counted for: knocked out, as by a hit.
using FoeOverFn = void(__fastcall*)(const std::uint32_t*);
FoeOverFn g_foeOver = nullptr;
void __fastcall HookFoeOver(const std::uint32_t* kind) {
    if (FightFollows()) return;
    const std::uintptr_t sora = Sora();
    if (!g_otherUp || !sora) return g_foeOver(kind);
    Log("down: a boss calls a Game Over");
    if (!g_down) GoDown(sora);
}

// Until he lies there (kKnockedOut) the game takes hits on him, and with no HP left the next one is his death: a Game Over for
// one, or the boss of the Dive lost for both, with the other player still up (2027-01-01, two Shadows at once).
bool Falls(std::uintptr_t sora) { return g_down && !g_over && Hp() <= 0 && !(Ailments(sora) & kKnockedOut); }

std::uint64_t __fastcall HookHits(std::uintptr_t actor, std::uintptr_t way) {
    if (actor == Sora() && Falls(actor)) {
        const std::uint32_t had = Read<std::uint32_t>(actor) & kNoHits;
        Write<std::uint32_t>(actor, Read<std::uint32_t>(actor) | kNoHits);
        const std::uint64_t none = g_hitsOf(actor, way);
        Write<std::uint32_t>(actor, (Read<std::uint32_t>(actor) & ~kNoHits) | had);
        return none;
    }
    if (actor != Sora() || g_down || g_over || !g_otherUp || Read<std::uint32_t>(Exe() + kNeverDies)) return g_hitsOf(actor, way);
    g_watching = true, g_fell = false;
    Write<std::uint32_t>(Exe() + kNeverDies, 1);
    const std::uint64_t out = g_hitsOf(actor, way);
    Write<std::uint32_t>(Exe() + kNeverDies, 0);
    g_watching = false;
    if (!g_fell) return out;
    GoDown(actor);
    return out;
}

bool Lies(std::uintptr_t sora) {
    const std::uint32_t m = Read<std::uint32_t>(sora + kMotion) & 0xFFFF;
    return m == kLies || m == kLiesInWater || m == kLiesInAir || m == kFloats;
}

// He is busy (his first word, bit 2) until his motion ends, and the floating never does: over once he isn't knocked out any more.
// The game gets him up from its own motion only, so we do. Flying (Neverland's clock tower) he has none for it: he flies on.
void StopFloating(std::uintptr_t sora) {
    if ((Read<std::uint32_t>(sora + kMotion) & 0xFFFF) != kFloats || Ailments(sora) & (kFalling | kKnockedOut)) return;
    const std::uint32_t up = MotionUp(HasMotion(sora, kGetsUp & 0xFFFF), HasMotion(sora, kFlies));
    Call<MotionFn>(kPlayMotion)(sora, up, kIntoFloating);
    if (up != kGetsUp) Write<std::uint32_t>(sora, Read<std::uint32_t>(sora) & ~kBusy);  // (these never end either)
}

void Dies(std::uintptr_t sora) {
    Call<ActorFn>(kGetUp)(sora);
    Call<void(__fastcall*)(std::uint32_t)>(kSoraDies)(kLies);
}

// Nobody is left standing: the game's own end, by a last hit. Lying there nothing hurts him, and only the game itself gets him
// out of that pose, as long as he counts as knocked out with some HP at its next step. So he keeps the mark and gets the HP
// first, and the hit comes once he is getting up, until it is felt. Still falling over he is hit at once, with no mark: with it
// he would only lie down again, without HP. Now and then he doesn't feel it for a long time (43 s, 2026-12-31), and the other
// player waits at their menu: after two misses he dies as the game does it once he has felt one.
void LastHit(std::uintptr_t sora, bool first, bool theyStand, std::int32_t passed) {
    static std::int32_t stands = 0, lies = 0;
    static int frames = 0, misses = 0;
    if (first) stands = lies = frames = misses = 0;
    if (misses > 2) return;  // dead
    if ((stands = theyStand ? stands + passed : 0) > 4000) {  // (a last hit of their own takes a moment too)
        g_over = false;
        return Log("down: the other player is up after all");
    }
    if (Read<std::uint32_t>(sora + kDoes) == kDies) return;  // felt
    lies = Hp() > 0 ? 0 : lies + passed;
    if (first || (Hp() <= 0 && lies >= 1200)) {
        const bool out = Lies(sora);
        if (!first) Log("down: the last hit once more (%s)", out ? "he lies there" : "he doesn't lie");
        if (!first && ++misses > 2) return Dies(sora), Log("down: he dies without it");
        Ailments(sora) = (Ailments(sora) & ~(kFalling | kKnockedOut)) | (out ? kKnockedOut : 0);
        g_changeHp(sora, 1 - Hp());
        lies = 0, frames = 1;
        if (!out) FightLastHit(sora);
        return;
    }
    if (Hp() > 0 && frames++ % 10 == 0) FightLastHit(sora);
}

void Hold(std::uintptr_t sora, bool on) {
    if (on == g_held) return;
    g_held = on;
    const std::uint32_t v = Read<std::uint32_t>(sora + kNotMine);
    Write<std::uint32_t>(sora + kNotMine, on ? v | 1 : v & ~1u);
}

}  // namespace

bool Down() { return g_down; }

void GiveHp(int hp) {
    if (!g_on || !Sora() || hp <= 0 || g_over || (!g_down && Hp() <= 0)) return;
    const std::uintptr_t n = Exe() + kSoraNumbers;
    const int now = std::min<int>(Hp() + hp, Read<std::int32_t>(n + kNumMaxHp));
    Write<std::int32_t>(n + kNumHp, now);
    if (const auto saved = Read<std::uintptr_t>(n + kNumSaved)) Write(saved + 1, static_cast<std::uint8_t>(now));
    g_healed = true;
    Log("down: %d HP from the other player: %d", hp, now);
}

void GiveMp(int mp) {
    if (!Sora() || mp <= 0) return;
    Log("down: %d MP from the other player: %u", mp, Call<ChangeHpFn>(kChangeMp)(Sora(), mp));
}

void DownInit() {
    g_on = Hook(kChangeHp, reinterpret_cast<void*>(&HookChangeHp), reinterpret_cast<void**>(&g_changeHp)) &&
           Hook(kItemHeals, reinterpret_cast<void*>(&HookItemHeals), reinterpret_cast<void**>(&g_itemHeals)) &&
           Hook(kFoeOver, reinterpret_cast<void*>(&HookFoeOver), reinterpret_cast<void**>(&g_foeOver)) &&
           Hook(kPartyHits, reinterpret_cast<void*>(&HookHits), reinterpret_cast<void**>(&g_hitsOf));
    if (!g_on) Log("down: OFF: no HP left is a Game Over");
}

void DownFrame(const Pose& mine, std::uint32_t nowMs) {
    static std::uint32_t last = 0;
    const std::int32_t passed = std::clamp<std::int32_t>(static_cast<std::int32_t>(nowMs - last), 0, 100);
    last = nowMs;
    if (!g_on) return;
    const Pose* peer = LinkNewest();
    const bool together = peer && peer->world == mine.world && peer->room == mine.room && !OwnDive(mine.world, mine.room);
    // While they load or are in a scene their HP say nothing.
    static bool theyLie = false;
    if (!peer || peer->hp) theyLie = false;
    else if (peer->field) theyLie = true;
    const bool match = InMatch(), theyLost = match && together && peer && (peer->event == kMatchLost || peer->event == kMatchLeft);
    const bool theyAreOut = theyLie || theyLost || (peer && OverTheirs());
    g_together = together;
    g_otherUp = peer && mine.field && !theyAreOut;
    g_otherOut = together && peer->field && mine.field && !peer->hp;
    const std::uintptr_t sora = Sora();
    if (!sora) {
        g_down = g_over = g_held = false;
        return;
    }
    StopFloating(sora);
    if (g_over && match) return;  // its program is about to start
    if (g_over && mine.field) return LastHit(sora, false, !peer || !theyAreOut, passed);
    if (!g_down) return;
    if (!mine.field) {  // a scene: he is in it
        Call<ActorFn>(kGetUp)(sora);
        Hold(sora, false);
        g_down = false;
        return Log("down: up for a scene");
    }
    if (Ailments(sora) & kKnockedOut) {
        Hold(sora, true);
        // As on the Game Over screen, and as in the KH2 mod. The other game shows whatever motion he has.
        const std::uint32_t lies = Read<std::uint32_t>(sora + kMotion) & 0xFFFF;
        if ((lies == kLies || lies == kLiesInAir) && CanFloat(sora, true))
            Call<MotionFn>(kPlayMotion)(sora, kFloats, kIntoFloating);
    }
    if (!(Ailments(sora) & (kFalling | kKnockedOut))) {
        Hold(sora, false);
        g_down = false;
        if (!g_healed) g_changeHp(sora, std::max(1, Read<std::int32_t>(Exe() + kSoraNumbers + kNumMaxHp) * kUpWith / 100) - Hp());
        return Log("down: up again with %d HP%s", Hp(), g_healed ? ", healed" : "");
    }
    if (theyAreOut) {
        Log("down: nobody is left standing");
        Hold(sora, false);
        g_down = false, g_over = true;
        if (match) {  // no last hit is felt there (played 2026-12-31): straight to what it leads to
            Dies(sora);
            return Log("down: the match is lost");
        }
        return LastHit(sora, true, false, 0);
    }
    if (!(Ailments(sora) & kKnockedOut)) return;
    const float count = Read<float>(sora + kOutFor);
    if (count < g_count) g_left -= passed;  // the game isn't paused
    if (FightBoss() && together) g_left = kOutMs;
    else if (!(Read<std::uint32_t>(Exe() + kInBattle) & 1)) g_left = std::min(g_left, kAfterFightMs);
    g_count = g_left > 0 ? kLong : 0.01f;
    Write(sora + kOutFor, g_count);
}

}  // namespace kh1coop
