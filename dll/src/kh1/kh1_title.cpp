// Co-op on the title screen, as in the KH2 mod (its title_menu.cpp and new_game_menu.cpp): NEW GAME / LOAD / LOAD (CO-OP) /
// BACK. LOAD is the player's own Steam save and co-op is off then; LOAD (CO-OP) lists the co-op saves. NEW GAME asks first:
// Single Player or Co-op, and a co-op game starts for both players at once, with the host's difficulty.
//
// The game's title is one function with a step number (kTitleStep). It has a fourth row already, THEATER, there once the game
// has been finished: we have it always, and it is ours. Its picture comes from the HD files by name; ours goes to the card
// instead (kh1_label.hpp). A press on it is a press on LOAD for the game's code, with the co-op saves in the place of the others.
#include <windows.h>

#include <algorithm>
#include <cwchar>

#include "kh1.hpp"
#include "kh1_label.hpp"
#include "kh1_screen.hpp"
#include "kh1_title.hpp"

namespace kh1coop {
namespace {

using namespace game;

using StepFn = std::int64_t(__fastcall*)(std::uintptr_t);
using UploadFn = void(__fastcall*)(std::uintptr_t);
using SwappedFn = bool(__fastcall*)();
using SoundFn = void(__fastcall*)(int);
StepFn g_step = nullptr;
UploadFn g_upload = nullptr;

enum Row { kNewGame, kLoad, kLoadCoop, kBack };
constexpr std::uint32_t kPadTriangle = 0x1000, kPadUp2 = 0x10000000, kPadDown2 = 0x40000000;  // the stick, as a button
constexpr std::uint8_t kProudGives = 0x40;  // an ability Sora has from the start in Proud

bool g_coop = true;  // PLAY and Join Game mean co-op, until a row says otherwise
bool g_asking = false, g_broken = false;
int g_choice = 1;
bool g_waiting = false;
StartTogether g_start;
StartTogether::State g_theirs = StartTogether::kNotReady;
int g_theirDifficulty = 0;

std::uint32_t Now(std::uintptr_t at) { return Read<std::uint32_t>(Exe() + at); }
bool Playing() { const std::uint32_t m = Now(kAppMode); return m == kModeRoom || m == 7 || m == 9 || m == kModeLand || m == 11; }
std::uint32_t Confirm() { return Call<SwappedFn>(kCircleConfirms)() ? 0x2000 : 0x4000; }
std::uintptr_t Difficulty() {
    const auto s = Read<std::uintptr_t>(Exe() + kSettings);
    return s ? s + kSetDifficulty : 0;
}

bool Choose(bool coop) {
    if (!SaveUse(coop)) return Log("title: co-op can't be played: its saves can't be used"), false;
    if (coop != g_coop) LinkUse(coop);
    if (!coop) StoryForget(), FightForget(), DropsForget();  // or the other player's story, EXP, gifts come into your own save
    g_coop = coop;
    Log("title: %s", coop ? "co-op, with the co-op saves" : "single player, with your own saves");
    return true;
}

void TakeProudBack() {  // it is the last one they have
    const std::uintptr_t list = Read<std::uintptr_t>(Exe() + kCharacters) + kAbilities;
    for (int i = kAbilitiesMost - 1; i >= 0; --i) {
        const auto has = Read<std::uint8_t>(list + i);
        if (has == (kProudGives | 0x80)) Write<std::uint8_t>(list + i, 0);
        if (has) return;
    }
}

// The host's difficulty counts for both. The game has given what Proud gives by the time it asks nothing more.
void TakeDifficulty() {
    const std::uintptr_t at = Difficulty();
    const int is = at ? Read<std::int32_t>(at) : 0;
    if (!at || LinkHost() || is == g_theirDifficulty) return;
    Write<std::int32_t>(at, g_theirDifficulty);
    Log("title: the host's difficulty: %d instead of %d", g_theirDifficulty, is);
    if (g_theirDifficulty == 2) return Call<void(__fastcall*)(int, int)>(kGiveAbility)(kProudGives, 0);
    if (is == 2) TakeProudBack();
}

// NEW GAME's question. True: the press goes on to the game.
bool Ask(std::uint32_t pressed) {
    const std::uint32_t confirm = Confirm();
    if (pressed & (kPadUp | kPadUp2 | kPadDown | kPadDown2)) g_choice ^= 1, Call<SoundFn>(kMenuSound)(0x1D);
    if (pressed & confirm) {
        if (!Choose(g_choice == 1)) return g_broken = true, false;
        return g_asking = false, true;
    }
    if (pressed & (confirm ^ 0x6000)) g_asking = false;
    return false;
}

// "Yes" to a new game: the game would start it now. While we wait it thinks its window is still closing.
bool Hold(std::uint32_t pressed) {
    const bool there = LinkPeerAgeMs() < 2000;
    const bool go = (g_start.Frame(true, there, g_theirs) && g_start.Shown(g_theirs, GetTickCount())) || pressed & kPadTriangle;
    if (!g_waiting) Log("title: ready; waiting for the other player");
    g_waiting = !go;
    if (go) {
        if (there && g_theirs >= StartTogether::kBoth) TakeDifficulty();
        FightForget(), DropsForget();  // what the last game still owed isn't this one's
        Log("title: a new game%s", there && g_theirs >= StartTogether::kBoth ? ", together" : "");
        return false;
    }
    if (pressed & (Confirm() ^ 0x6000) && g_start.MayGoBack()) {
        g_waiting = false;
        if (Difficulty() && Read<std::int32_t>(Difficulty()) == 2) TakeProudBack();  // the next Yes gives it, if it is Proud again
        Write<std::int32_t>(Exe() + kTitleState, kTitleMenu);
        Log("title: back to the menu");
    }
    return true;
}

// Straight to the menu when the game starts, as in the KH2 mod. Everything is loaded as ever, only not shown for its time.
bool SkipLogos(int state) {  // true: the menu's opening is to be cut short
    static bool done = false;
    static int held = 0;
    if (done) return false;
    if (state == kTitleMenu) return done = true, false;
    if (std::count(std::begin(kLogoSteps), std::end(kLogoSteps), state)) Write<std::int32_t>(Exe() + kTitleIdle, 1);
    // Not in the middle of a look at the saves; five seconds at most, which the game gives a picture.
    if (state == kLastLogoStep) Write<std::int32_t>(Exe() + kTitleIdle, !Now(kSaveCheck) || ++held > 300 ? 1 : 2);
    return state == kTitleOpening;
}

std::int64_t __fastcall HookStep(std::uintptr_t task) {
    Write<std::int32_t>(Exe() + kTheater, 1);
    Write<std::int32_t>(Exe() + kTitleLastRow, kBack);
    const int state = Read<std::int32_t>(Exe() + kTitleState), row = Read<std::int32_t>(Exe() + kTitleRow);
    const std::uint32_t pressed = Now(kPressed);
    if (SkipLogos(state)) {
        const std::uint32_t any = Now(kAnyPressed);
        Write<std::uint32_t>(Exe() + kAnyPressed, 1);
        const std::int64_t r = g_step(task);
        Write(Exe() + kAnyPressed, any);
        return r;
    }
    if (state != kTitleMenu) g_asking = false;
    if (state != kTitleNewGame) g_waiting = false;
    if (!g_waiting) g_start.Frame(false, false, g_theirs);

    if (state == kTitleNewGame && g_coop && !Now(kMenuWindow) && Now(kNewGameYes) == 1 && Hold(pressed)) {
        if (!g_waiting) return g_step(task);
        Write<std::uint32_t>(Exe() + kMenuWindow, 1);
        const std::int64_t r = g_step(task);
        Write<std::uint32_t>(Exe() + kMenuWindow, 0);
        return r;
    }
    if (state != kTitleMenu || Now(kTitleFade) != 0x80) return g_step(task);
    const bool confirmed = pressed & Confirm();
    if (g_asking) {
        const bool on = Ask(pressed);
        Write<std::int32_t>(Exe() + kTitleIdle, kTitleIdleFrom);  // or the opening movie comes
        Write<std::uint32_t>(Exe() + kPressed, on ? Confirm() : 0);
        const std::int64_t r = g_step(task);
        Write(Exe() + kPressed, pressed);
        return r;
    }
    if (confirmed && row == kNewGame) {
        g_asking = true, g_broken = false, g_choice = g_coop ? 1 : 0;
        Call<SoundFn>(kMenuSound)(2);
    } else if (confirmed && row == kLoadCoop) {
        if (!Choose(true)) g_asking = g_broken = true, g_choice = 1;
    } else {
        if (confirmed && row == kLoad) Choose(false);
        return g_step(task);
    }
    if (g_asking) Write<std::uint32_t>(Exe() + kPressed, 0);
    else Write<std::int32_t>(Exe() + kTitleRow, kLoad);
    const std::int64_t r = g_step(task);
    if (g_asking) Write(Exe() + kPressed, pressed);
    else Write<std::int32_t>(Exe() + kTitleRow, kLoadCoop);
    return r;
}

// The game keeps its own picture and frees it: ours only lies in its place while it is copied to the card.
void __fastcall HookUpload(std::uintptr_t tex) {
    const auto picture = tex ? Read<std::uintptr_t>(tex + kTexPicture) : 0;
    char name[kTexNameSize + 1] = {};
    if (picture) std::memcpy(name, reinterpret_cast<const void*>(tex + kTexName), kTexNameSize);
    const char* words = picture ? label::Words(name) : nullptr;
    if (!words || Read<std::uint32_t>(picture) != 0x20534444 || Read<std::uint32_t>(picture + 12) != label::kHigh || Read<std::uint32_t>(picture + 16) != label::kWide)
        return g_upload(tex);
    const std::vector<std::uint8_t> ours = label::Draw(words);
    Write(tex + kTexPicture, reinterpret_cast<std::uintptr_t>(ours.data()));
    g_upload(tex);
    if (Read<std::uintptr_t>(tex + kTexPicture) == reinterpret_cast<std::uintptr_t>(ours.data())) Write(tex + kTexPicture, picture);
    Log("title: %s is ours: %s", name, words);
}

}  // namespace

bool CoopOn() { return g_coop; }

void TitleInit() {
    if (!Hook(kUploadTitle, reinterpret_cast<void*>(&HookUpload), reinterpret_cast<void**>(&g_upload)) ||
        !Hook(kTitleStep, reinterpret_cast<void*>(&HookStep), reinterpret_cast<void**>(&g_step)))
        Log("title: no co-op rows: this session is co-op, with the co-op saves");
}

void TitleFrame(std::uint32_t nowMs) {
    static std::uint32_t told = 0;
    if (LinkPeerAgeMs() >= 2000) g_theirs = StartTogether::kNotReady;  // what they said before they were away is no longer true
    const bool playing = Playing();
    if (!g_coop || nowMs - told < (playing ? 500u : 100u)) return;
    told = nowMs;
    const std::uintptr_t at = Difficulty();
    const StartPacket p {kStartMagic, kVersion, static_cast<std::uint8_t>(playing ? StartTogether::kPlaying : g_start.Now()),
                         static_cast<std::uint8_t>(at ? std::clamp(Read<std::int32_t>(at), 0, 2) : 0)};
    LinkSend(&p, sizeof(p));
}

bool TitleHeard(const void* data, int len) {
    StartPacket p;
    if (len != sizeof(p)) return false;
    std::memcpy(&p, data, sizeof(p));
    if (p.magic != kStartMagic) return false;
    if (p.version != kVersion || p.state > StartTogether::kPlaying || p.difficulty > 2) return true;
    g_theirs = static_cast<StartTogether::State>(p.state);
    g_theirDifficulty = p.difficulty;
    return true;
}

bool TitleScreen(Screen* s) {
    if (Now(kAppMode) != kModeTitle || (!g_asking && !g_waiting)) return false;
    if (g_asking) {
        s->kind = Screen::kAsk;
        s->selected = g_choice;
        wcscpy_s(s->title, L"New Game");
        wcscpy_s(s->line, g_broken ? L"The co-op saves can't be used: see the log" : L"Select play style.");
        wcscpy_s(s->items[0], L"Single Player");
        wcscpy_s(s->items[1], L"Co-op");
        return true;
    }
    s->kind = Screen::kWait;
    const bool there = LinkPeerAgeMs() < 2000;
    if (g_start.Both()) return std::swprintf(s->title, 80, L"New Game (2/2)"), std::swprintf(s->line, 80, L"Here you go, together"), true;
    std::swprintf(s->title, 80, there ? L"Waiting on %hs to be ready (1/2)" : L"Waiting on %hs to join (1/2)", PeerName());
    std::swprintf(s->line, 80, Confirm() == 0x4000 ? L"Triangle: start alone    Circle: back" : L"Triangle: start alone    Cross: back");
    return true;
}

}  // namespace kh1coop
