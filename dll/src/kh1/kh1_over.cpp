// One Game Over for both, as in the KH2 mod (its game_over.cpp): Continue starts once both have picked it, Load is the host's
// and opens the friend's save list as well. Whoever is at a Game Over alone, the other one playing on or gone, picks alone.
//
// The menu: kOverOpen puts its window up and hands over to kOverMenu, asked each frame until the window is closed: answer 0 =
// Continue, 1 = Load, the save list, then kOverList. We answer "not yet" there, as the game does while the window closes.
#include <windows.h>

#include <cwchar>

#include "kh1.hpp"
#include "kh1_screen.hpp"
#include "kh1_title.hpp"

namespace kh1coop {
namespace {

using namespace game;

using StepFn = std::uint32_t(__fastcall*)();
StepFn g_menu = nullptr, g_list = nullptr;
constexpr std::uint32_t kStepDone = 4;  // a step's answer: not to be asked again
enum Answer { kContinue, kLoadSave };

bool g_on = false;
StartTogether g_vote;
bool g_ready = false;                  // our Continue is held
bool g_over = false;                   // we are at a Game Over: down for good, or in its menu
std::uint32_t g_menuAt = 0;            // when its menu was last asked
std::uint32_t g_listAt = 0;            // and the save list
bool g_listOpen = false;
bool g_refused = false;                // the friend's Load, a moment ago
std::uint32_t g_refusedAt = 0;
StartTogether::State g_theirs = StartTogether::kPlaying;  // kPlaying: not at a Game Over
std::uint8_t g_loads = 0, g_theirLoads = 0;               // saves loaded from this menu
bool g_heard = false, g_follow = false;                   // friend: the host has loaded one, our list is to open

std::uint32_t Now(std::uintptr_t at) { return Read<std::uint32_t>(Exe() + at); }
bool There() { return CoopOn() && LinkPeerAgeMs() < 2000; }
bool Together() { return There() && g_theirs != StartTogether::kPlaying; }

std::uint32_t Again() {  // the menu once more, as after a closed save list
    g_ready = false;
    g_vote.Frame(false, false, g_theirs);
    Call<void(__fastcall*)()>(kOverOpen)();
    return kStepDone;
}

std::uint32_t __fastcall HookMenu() {
    g_menuAt = GetTickCount();
    if (g_follow) {  // as if our player had pressed Load
        if (!Now(kOverWindow)) g_follow = false;
        else if (!Now(kOverClosing)) Write<std::uint32_t>(Exe() + kOverClosing, 1);
        Write<std::uint32_t>(Exe() + kOverAnswer, kLoadSave);
        g_ready = false;
        return g_menu();
    }
    if (Now(kOverWindow)) return g_menu();
    if (Now(kOverAnswer) == kLoadSave && !LinkHost() && Together()) {
        g_refused = true, g_refusedAt = GetTickCount();
        Log("over: only the host loads a save");
        return Again();
    }
    if (Now(kOverAnswer) != kContinue) return g_menu();
    if (!g_ready) Log("over: Continue%s", Together() ? "; waiting for the other player" : "");
    g_ready = true;
    if ((g_vote.Frame(true, There(), g_theirs) && g_vote.Shown(g_theirs, GetTickCount())) || !There()) {
        Log("over: on again%s", Together() ? ", together" : "");
        g_ready = false;
        g_vote.Frame(false, false, g_theirs);
        return g_menu();
    }
    const std::uint32_t cancel = Call<bool(__fastcall*)()>(kCircleConfirms)() ? 0x4000 : 0x2000;
    if (Now(kPressed) & cancel && g_vote.MayGoBack()) return Again();
    return 0;
}

std::uint32_t __fastcall HookList() {
    g_menuAt = GetTickCount();
    if (Now(kMenuWindow) || Now(kListLoaded) != 1) return g_listAt = g_menuAt, g_listOpen = true, g_list();
    g_listOpen = false;
    ++g_loads;
    Log("over: a save is loaded");
    // Both start from their saves: what one still owed the other is from before. The friend has forgotten it already (g_follow);
    // what has come since is new.
    if (LinkHost() && Together()) FightForget(), DropsForget();
    StoryLoaded();
    return g_list();
}

using CopyFn = void(__fastcall*)();
CopyFn g_copyBack = nullptr, g_copyMake = nullptr;
void __fastcall HookCopyBack() { g_copyBack(), FightContinued(), DropsContinued(); }
void __fastcall HookCopyMake() { g_copyMake(), FightCopied(), DropsCopied(); }

}  // namespace

bool OverTheirs() { return Together(); }
bool OverLoading() { return g_listOpen && GetTickCount() - g_listAt < 500; }

void OverInit() {
    if (!Hook(kCopyBack, reinterpret_cast<void*>(&HookCopyBack), reinterpret_cast<void**>(&g_copyBack)) ||
        !Hook(kCopyMake, reinterpret_cast<void*>(&HookCopyMake), reinterpret_cast<void**>(&g_copyMake)))
        Log("over: Continue takes back the EXP of the other player's fights as well");
    g_on = Hook(kOverMenu, reinterpret_cast<void*>(&HookMenu), reinterpret_cast<void**>(&g_menu)) &&
           Hook(kOverList, reinterpret_cast<void*>(&HookList), reinterpret_cast<void**>(&g_list));
    if (!g_on) Log("over: OFF: each player picks for themselves at a Game Over");
}

void OverFrame(const Pose& mine, std::uint32_t nowMs) {
    if (!g_on) return;
    g_over = (g_menuAt && nowMs - g_menuAt < 1000) || (mine.flags & kInRoom && !mine.hp);
    if (!g_over || !CoopOn()) g_follow = g_ready = g_refused = false, g_vote.Frame(false, false, g_theirs);
    if (LinkPeerAgeMs() >= 2000) g_theirs = StartTogether::kPlaying, g_heard = false;
    static std::uint32_t told = 0;
    if (!CoopOn() || nowMs - told < (g_over ? 100u : 500u)) return;
    told = nowMs;
    const OverPacket p {kOverMagic, kVersion, static_cast<std::uint8_t>(g_over ? g_vote.Now() : StartTogether::kPlaying), g_loads};
    LinkSend(&p, sizeof(p));
}

bool OverHeard(const void* data, int len) {
    OverPacket p;
    if (len != sizeof(p)) return false;
    std::memcpy(&p, data, sizeof(p));
    if (p.magic != kOverMagic) return false;
    if (p.version != kVersion || p.state > StartTogether::kPlaying) return true;
    // Only a load that comes while we lie there: any other is their own affair.
    if (g_heard && p.loads != g_theirLoads && !LinkHost() && g_over) {
        g_follow = true;
        FightForget(), DropsForget();
        Log("over: the host has loaded a save: our list opens");
    }
    g_heard = true, g_theirLoads = p.loads;
    g_theirs = static_cast<StartTogether::State>(p.state);
    return true;
}

bool OverScreen(Screen* s) {
    if (!g_on || !g_over || !Together()) return false;
    const bool refused = g_refused && GetTickCount() - g_refusedAt < 3000;
    if (!g_ready && !refused && !Now(kOverWindow)) return false;  // no menu yet, or the load has begun
    s->kind = Screen::kWait;
    s->low = true;  // the menu stays free
    if (refused) {
        std::swprintf(s->title, 80, L"Only %hs can load a save", PeerName());
        std::swprintf(s->line, 80, L"Pick Continue to go on together");
    } else if (g_vote.Both()) {
        std::swprintf(s->title, 80, L"Continue (2/2)");
        std::swprintf(s->line, 80, L"Here you go, together");
    } else if (g_ready) {
        std::swprintf(s->title, 80, L"Waiting on %hs to continue (1/2)", PeerName());
        std::swprintf(s->line, 80, L"You'll continue together");
    } else if (g_theirs == StartTogether::kNotReady) {
        std::swprintf(s->title, 80, L"Continue (0/2)");
        std::swprintf(s->line, 80, L"You and %hs both have to pick Continue", PeerName());
    } else {
        std::swprintf(s->title, 80, L"%hs wants to continue (1/2)", PeerName());
        std::swprintf(s->line, 80, L"Pick Continue to go on together");
    }
    return true;
}

}  // namespace kh1coop
