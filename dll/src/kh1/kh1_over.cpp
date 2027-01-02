// One Game Over for both, as in the KH2 mod (its game_over.cpp): Continue starts once both have picked it, Load is the host's
// and opens the friend's save list as well. Whoever is at a Game Over alone, the other one playing on or gone, picks alone.
//
// The menu: kOverOpen puts its window up and hands over to kOverMenu, asked each frame until the window is closed: answer 0 =
// Continue, 1 = Load, the save list, then kOverList. A pressed row closes it from the next frame on (kOverClosing 1, then 2):
// until both have picked Continue we take that back, so the menu stays, with the count in the option's own words.
#include <windows.h>

#include <cstdio>
#include <cstring>

#include "kh1.hpp"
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
bool g_go = false;                     // both have picked it: the menu closes
bool g_over = false;                   // we are at a Game Over: down for good, or in its menu
std::uint32_t g_menuAt = 0;            // when its menu was last asked
std::uint32_t g_listAt = 0;            // and the save list
bool g_listOpen = false;
StartTogether::State g_theirs = StartTogether::kPlaying;  // kPlaying: not at a Game Over
std::uint8_t g_loads = 0, g_theirLoads = 0;               // saves loaded from this menu
bool g_heard = false, g_follow = false;                   // friend: the host has loaded one, our list is to open

std::uint32_t Now(std::uintptr_t at) { return Read<std::uint32_t>(Exe() + at); }
const char* OverName() { return std::strlen(PeerName()) <= 10 ? PeerName() : "partner"; }  // what fits into the option
bool There() { return CoopOn() && LinkPeerAgeMs() < 2000; }
bool Together() { return There() && g_theirs != StartTogether::kPlaying; }

void TakeBack() { g_ready = g_go = false, g_vote.Frame(false, false, g_theirs); }

std::uint32_t Again() {  // the menu once more, as after a closed save list
    TakeBack();
    Call<void(__fastcall*)()>(kOverOpen)();
    return kStepDone;
}

std::uint32_t __fastcall HookMenu() {
    g_menuAt = GetTickCount();
    if (g_follow) {  // as if our player had pressed Load
        if (!Now(kOverWindow)) g_follow = false;
        else if (!Now(kOverClosing)) Write<std::uint32_t>(Exe() + kOverClosing, 1);
        Write<std::uint32_t>(Exe() + kOverAnswer, kLoadSave);
        TakeBack();
        return g_menu();
    }
    if (!Now(kOverWindow)) {
        if (Now(kOverAnswer) == kContinue && !g_go && Together()) return Again();
        TakeBack();
        return g_menu();
    }
    if (g_go || Now(kOverClosing) > 1) return g_menu();
    const auto stay = [] { Write<std::uint32_t>(Exe() + kOverClosing, 0); };
    if (Now(kOverClosing) && Now(kOverAnswer) == kLoadSave) {
        if (LinkHost() || !Together()) return TakeBack(), g_menu();
        stay();  // (pressed as the other one went down)
    } else if (Now(kOverClosing)) {
        stay();
        if (!g_ready) Log("over: Continue%s", Together() ? "; waiting for the other player" : "");
        g_ready = true;
    }
    if (!g_ready) return g_menu();
    const std::uint32_t cancel = Call<bool(__fastcall*)()>(kCircleConfirms)() ? 0x4000 : 0x2000;
    if ((g_vote.Frame(true, There(), g_theirs) && g_vote.Shown(g_theirs, GetTickCount())) || !There()) {
        Log("over: on again%s", Together() ? ", together" : "");
        g_go = true;
        RoamContinued();
        Write<std::uint32_t>(Exe() + kOverAnswer, kContinue), Write<std::uint32_t>(Exe() + kOverClosing, 1);
    } else if (Now(kPressed) & cancel && g_vote.MayGoBack()) {
        TakeBack();
    }
    return g_menu();
}

// Load is the host's alone: with both down the friend's menu has one row. The part that draws the second one is jumped over.
using RowsFn = void(__fastcall*)(std::uintptr_t);
RowsFn g_rows = nullptr;
void __fastcall HookRows(std::uintptr_t window) {
    const bool one = !LinkHost() && Together();
    Write<std::uint16_t>(window + kRowCount, one ? 1 : 2);
    if (one) Write<std::uint16_t>(window + kRowMoves, 0), Write<std::uint16_t>(window + kRowNow, 0);
    static constexpr std::uint8_t kDraws[] = {0x8B, 0x84, 0x24, 0x94, 0}, kJumps[] = {0xE9, 0xB6, 0, 0, 0};
    auto* code = reinterpret_cast<std::uint8_t*>(Exe() + kLoadRow);
    DWORD old;
    if (!std::memcmp(code, one ? kDraws : kJumps, sizeof(kDraws)) && VirtualProtect(code, sizeof(kDraws), PAGE_EXECUTE_READWRITE, &old)) {
        std::memcpy(code, one ? kJumps : kDraws, sizeof(kDraws));
        VirtualProtect(code, sizeof(kDraws), old, &old);
        FlushInstructionCache(GetCurrentProcess(), code, sizeof(kDraws));
    }
    g_rows(window);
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
void __fastcall HookCopyBack() { g_copyBack(), StoryContinued(), FightContinued(), DropsContinued(); }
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
    else if (!Hook(kOverRows, reinterpret_cast<void*>(&HookRows), reinterpret_cast<void**>(&g_rows))) Log("over: the friend's menu has Load as well");
}

void OverFrame(const Pose& mine, std::uint32_t nowMs) {
    if (!g_on) return;
    g_over = (g_menuAt && nowMs - g_menuAt < 1000) || (mine.flags & kInRoom && !mine.hp);
    if (!g_over || !CoopOn()) g_follow = false, TakeBack();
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

// Who has picked Continue is part of the option's own words.
const std::uint8_t* OverText(int id) {
    if (!g_on || id != kContinueWord || !g_over || !Now(kOverWindow) || !Together()) return nullptr;
    static std::uint8_t text[64];
    char plain[48];
    if (g_vote.Both()) {
        std::snprintf(plain, sizeof(plain), "Continue (2/2)");
    } else if (g_ready) {
        std::snprintf(plain, sizeof(plain), "Waiting on %s (1/2)", OverName());
    } else {
        std::snprintf(plain, sizeof(plain), "Continue (%d/2)", g_theirs == StartTogether::kNotReady ? 0 : 1);
    }
    // What is too long for the button in the game's smaller size (0x0C, size).
    const std::size_t length = std::strlen(plain);
    const bool small = length > 18;
    if (small) text[0] = 0x0C, text[1] = length > 22 ? 0x0D : 0x10;
    GameText(plain, text + 2 * small, sizeof(text) - 2);
    return text;
}

}  // namespace kh1coop
