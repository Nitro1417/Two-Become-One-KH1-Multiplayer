// Attacks that take hold of a player: slipping on a banana peel, the Ice Titan's ice, some of Ansem's. The game has no grab of
// its own: an enemy's script lends its victim a set of motions out of the enemy's own file (kLends), one per character, plays
// one of them on him, and the game puts his own set back as soon as he gets a motion the lent one hasn't.
// An enemy's attacks run in both games (kh1_cast.cpp), so each takes hold of its own player by itself. Left for us: the other
// player's figure, which the game knows by a number no enemy has a set for (it read far behind the table), and those who grab
// out of their main script (the Invisible), which only runs in one game: that one tells the other.
#include <windows.h>

#include <cstring>

#include "kh1.hpp"
#include "kh1_fight.hpp"

namespace kh1coop {
namespace {

using namespace game;

using CommandFn = void(__fastcall*)(std::uint32_t*);  // of the scripts: what it is given, and there goes what it returns
CommandFn g_lends = nullptr, g_character = nullptr;

constexpr std::uint32_t kStartsMs = 1500;  // so long at most until their own game has them do it, too
constexpr int kFirstLent = 0xC8;
bool g_on = false;
std::uint32_t g_holdsUs = 0;               // FightName
std::uintptr_t g_figure = 0;               // the one a script here has taken hold of
std::uint32_t g_at = 0;
bool g_awaited = false;                    // their game hasn't said so yet
struct News { std::uint32_t by, motion; };
std::uint32_t g_tell = 0;                  // who holds the figure: the other game is told with the first motion
News g_news {};                            // from the other game: by, 0 = nothing
std::uint32_t g_newsAt = 0, g_usAt = 0;
constexpr std::uint32_t kSameMs = 2500, kOwnFirstMs = PoseBuffer::kDelayMs + 150;  // the attack may still run here by itself

std::uintptr_t FromHandle(std::uint32_t h) { return h ? Call<std::uintptr_t(__fastcall*)(std::uint32_t)>(kFromHandle)(h) : 0; }
bool Lent(std::uintptr_t actor) { return actor && Read<std::uint32_t>(actor + kMotionFlags) & kMotionsLent; }

// Sora's set: the figure plays his motions.
bool Lend(std::uintptr_t by, std::uintptr_t to) {
    const std::uintptr_t sets = by ? FromHandle(Read<std::uint32_t>(by + kLendable)) : 0;
    const std::int32_t at = sets ? Read<std::int32_t>(sets + 4) : 0;
    if (at <= 0) return false;
    Call<void(__fastcall*)(std::uintptr_t, std::uintptr_t)>(kLendSet)(to, sets + at);
    return true;
}

void __fastcall HookLends(std::uint32_t* given) {
    const std::uintptr_t by = FromHandle(given[0]), to = FromHandle(given[1]);
    if (to && to == PartnerActor()) {
        if (!Lend(by, to)) return Log("grab: %X has nothing for the other player", FightName(by));
        g_figure = to, g_at = GetTickCount(), g_awaited = true, g_tell = FightRuns() ? FightName(by) : 0;
        return Log("grab: %X takes hold of the other player", FightName(by));
    }
    if (to && to == Read<std::uintptr_t>(Exe() + kSoraActor)) {
        g_holdsUs = FightName(by), g_usAt = GetTickCount();
        Log("grab: %X takes hold of us", g_holdsUs);
    }
    g_lends(given);
}

void __fastcall HookCharacter(std::uint32_t* given) {
    if (const std::uintptr_t a = FromHandle(given[0]); a && a == PartnerActor()) given[0] = 0;  // as Sora
    else g_character(given);
}

}  // namespace

std::uint32_t GrabbedBy() { return Lent(Read<std::uintptr_t>(Exe() + kSoraActor)) ? g_holdsUs : 0; }

void GrabEnds(std::uintptr_t actor) {
    if (Lent(actor)) Call<void(__fastcall*)(std::uintptr_t)>(kGiveBack)(actor);
}

// What the script here asks of the figure is to be seen at once, and it waits for it.
bool GrabMoves(std::uintptr_t actor, std::uint32_t motion) {
    if (!g_on || !g_awaited || !actor || actor != g_figure || GetTickCount() - g_at >= kStartsMs || !Lent(actor)) return false;
    if (g_tell && (motion & 0xFFFF) >= kFirstLent) {
        const News n {g_tell, motion & 0xFFFF};
        FightTell(kGrabbed, &n, sizeof(n));
        g_tell = 0;
    }
    return true;
}

void GrabHeard(const void* data) {
    std::memcpy(&g_news, data, sizeof(g_news));
    if (g_news.motion < kFirstLent || g_news.motion >= kMotionSlots) g_news.by = 0;
    g_newsAt = GetTickCount();
}

void GrabLate(std::uint32_t nowMs) {
    if (!g_on || !g_news.by || nowMs - g_newsAt < kOwnFirstMs) return;
    const News n = g_news;
    g_news.by = 0;
    const auto sora = Read<std::uintptr_t>(Exe() + kSoraActor);
    if (!sora || nowMs - g_usAt < kSameMs || !FightFollows() || Down() || InScene() ||
        !Call<std::uint32_t(__fastcall*)(std::uintptr_t)>(kCanBeHit)(sora) || !Lend(FightNamed(n.by), sora)) return;
    g_holdsUs = n.by, g_usAt = nowMs;
    using MotionFn = void*(__fastcall*)(std::uintptr_t, std::uint32_t, float);
    Call<MotionFn>(kPlayMotion)(sora, kMustEnd | n.motion, 4.0f);
    Call<MotionFn>(kNextMotion)(sora, 2, 8.0f);
    Log("grab: %X takes hold of us, says the other game", n.by);
}

// Before the figure gets the motion of the pose.
Grab GrabFrame(std::uintptr_t actor, const Pose& p, std::uint16_t before) {
    if (!g_on) return Grab::kNo;
    const bool ours = actor == g_figure && GetTickCount() - g_at < 2 * kStartsMs;
    if (p.lender && p.motion >= kFirstLent) {
        if (ours) {  // the script here has begun it
            g_awaited = false;
            return Grab::kPlays;
        }
        if (p.motion == before || Lent(actor)) return Grab::kNo;
        return Lend(FightNamed(p.lender), actor) ? Grab::kNo : Grab::kPlays;
    }
    if (actor != g_figure || !g_awaited) return Grab::kNo;
    if (GetTickCount() - g_at < kStartsMs) return Grab::kPlays;
    g_awaited = false;  // it didn't get them over there
    GrabEnds(actor);
    return Grab::kAgain;
}

void GrabTest(std::uintptr_t by, std::uintptr_t victim) {
    const auto handle = Call<std::uint32_t(__fastcall*)(std::uintptr_t)>(kHandleOf);
    std::uint32_t given[2] = {handle(by), handle(victim)};
    if (!FromHandle(Read<std::uint32_t>(by + kLendable))) return Log("grab: test: %X has no motions to lend", FightName(by));
    using CommandAt = void(__fastcall*)(std::uint32_t*);
    using MotionFn = void*(__fastcall*)(std::uintptr_t, std::uint32_t, float);
    Call<CommandAt>(kLends)(given);
    Call<MotionFn>(kPlayMotion)(victim, kMustEnd | kFirstLent, 4.0f);
    Call<MotionFn>(kNextMotion)(victim, 2, 8.0f);
}

bool GrabInit() {
    return g_on = Hook(kLends, reinterpret_cast<void*>(&HookLends), reinterpret_cast<void**>(&g_lends)) &&
                  Hook(kCharacterOf, reinterpret_cast<void*>(&HookCharacter), reinterpret_cast<void**>(&g_character));
}

}  // namespace kh1coop
