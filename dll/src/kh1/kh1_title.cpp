// Co-op on the title screen, as in the KH2 mod (its title_menu.cpp and new_game_menu.cpp): NEW GAME / LOAD / LOAD (CO-OP) /
// BACK. LOAD is the player's own Steam save and co-op is off then; LOAD (CO-OP) lists the co-op saves. NEW GAME asks first:
// Single Player or Co-op, and a co-op game starts for both players at once, with the host's difficulty. Both the question and
// the wait are in the game's own NEW GAME window: it goes from page to page by a step number, and has two steps with no page.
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
using PageFn = std::uintptr_t(__fastcall*)(std::uintptr_t);
using ButtonFn = std::uintptr_t(__fastcall*)(std::uintptr_t, int, int, int, int, int, int, std::uintptr_t, int);
using SparkleFn = void(__fastcall*)(int, int, int);
StepFn g_step = nullptr;
UploadFn g_upload = nullptr;
PageFn g_window = nullptr, g_twoPage = nullptr;
ButtonFn g_button = nullptr;
SparkleFn g_sparkle = nullptr;

enum Row { kNewGame, kLoad, kLoadCoop, kBack };
constexpr std::uint32_t kPadTriangle = 0x1000, kPadUp2 = 0x10000000, kPadDown2 = 0x40000000;  // the stick, as a button
bool g_coop = true;  // PLAY and Join Game mean co-op, until a row says otherwise
bool g_asking = false, g_broken = false;
int g_choice = 1;
bool g_waiting = false, g_style = false;  // the window: held after its Yes; on our own page
bool g_started = false;                   // on the way into the game: still ready, or the other one waits again
std::uintptr_t g_stylePage = 0;
StartTogether g_start;
StartTogether::State g_theirs = StartTogether::kNotReady;
int g_theirDifficulty = 0;
const std::uint32_t g_since = GetTickCount();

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

// Re:Form's Critical mode, if the player has that mod. Its loader brings it in a moment after us.
CriticalSwitch Critical() {
    static CriticalSwitch found;
    static std::uint32_t last = 0;
    static bool looked = false;
    const std::uint32_t now = GetTickCount();
    if (looked || (last && now - last < 1000)) return found;
    last = now | 1;
    const auto base = reinterpret_cast<std::uint8_t*>(GetModuleHandleW(L"ReFormDifficulty.dll"));
    if (!base) return found;
    looked = true;
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const CriticalSwitch s = FindCritical(base + nt->OptionalHeader.BaseOfCode, nt->OptionalHeader.SizeOfCode);
    const auto inside = [&](const std::uint8_t* p) { return p > base && p < base + nt->OptionalHeader.SizeOfImage; };
    if (inside(s.on) && inside(s.chosen)) found = s;
    Log("title: Critical mode mod: %s", found.on ? "here" : "another version, its Critical can't be shared");
    return found;
}

int DifficultyNow() {
    const std::uintptr_t at = Difficulty();
    const int is = at ? std::clamp(Read<std::int32_t>(at), 0, kProud) : 0;
    const CriticalSwitch c = Critical();
    return is == kProud && c.on && *c.on ? kCritical : is;
}

// The host's difficulty counts for both: in a new game (before the window's last step, which gives what it starts with) and in
// any other, for as long as we play together.
void TakeDifficulty() {
    const std::uintptr_t at = Difficulty();
    if (!at || LinkHost()) return;
    const CriticalSwitch c = Critical();
    const int is = DifficultyNow(), wanted = g_theirDifficulty == kCritical && !c.on ? kProud : g_theirDifficulty;
    static bool said = false;
    if (g_theirDifficulty == kCritical && !c.on && !said && Playing() && GetTickCount() - g_since > 20000)
        said = true, Notice(PeerName(), "plays on Critical", "get it in the launcher"), Log("title: the host plays on Critical, and that mod isn't here: Proud");
    if (is == wanted) return;
    Write<std::int32_t>(at, (std::min)(wanted, kProud));
    if (c.on) *c.on = wanted == kCritical, *c.chosen = 0;
    Log("title: the host's difficulty: %d instead of %d", wanted, is);
}

int NewStep() { return Read<std::int32_t>(Exe() + kNewGameStep); }
void GoTo(int step, int from) { Write<std::int32_t>(Exe() + kNewGameStep, step), Write<std::int32_t>(Exe() + kNewGameBefore, from); }

// "Yes" to a new game: held until the other player has said it too. True: still waiting.
bool Hold(std::uint32_t pressed) {
    const bool there = LinkPeerAgeMs() < 2000;
    const bool go = (g_start.Frame(true, there, g_theirs) && g_start.Shown(g_theirs, GetTickCount())) || pressed & kPadTriangle;
    if (!g_waiting && !go) Log("title: ready; waiting for the other player"), Call<SoundFn>(kSparkleOff)(16);
    g_waiting = !go, g_started = go;
    if (go) {
        if (there && g_theirs >= StartTogether::kBoth) TakeDifficulty();
        FightForget(), DropsForget();  // what the last game still owed isn't this one's
        Log("title: a new game%s", there && g_theirs >= StartTogether::kBoth ? ", together" : "");
        return false;
    }
    if (pressed & (Confirm() ^ 0x6000) && g_start.MayGoBack()) {
        g_waiting = false;
        GoTo(6, 7);
        Call<SoundFn>(kSparkleOn)(16);
        Call<SoundFn>(kMenuSound)(3);
        Log("title: back to its question");
    }
    return g_waiting;
}

// The window as its pages draw it, with what we wait for in it.
void DrawWait(std::uintptr_t window) {
    constexpr std::uint32_t kEdge = 0x80C2726E;
    constexpr int kX = -0x45, kWide = 0x28A;
    Call<void(__fastcall*)(std::uintptr_t, int, int, int, int, int, int, std::uintptr_t, int)>(kMenuButton)(window, 2, 2, 11, 0x51, 0x7A, 0x48, Exe() + kLabelLook, kNewGameWord);
    const auto line = Call<void(__fastcall*)(std::uintptr_t, int, int, int, std::uint32_t, std::uint32_t)>(kMenuLine);
    line(window, kX, 0x70, kWide, kEdge, kEdge);
    Call<void(__fastcall*)(std::uintptr_t, int, int, int, int, std::uint32_t)>(kMenuShade)(window, kX, 0x72, kWide, 0x9C, 0x40000000);
    line(window, kX, 0x10E, kWide, kEdge, kEdge);
    if (Screen s; TitleWaits(&s)) ScreenDrawLines(s, WaitLines(152));
}

std::uintptr_t __fastcall HookWindow(std::uintptr_t window) {
    const bool free = Call<std::uint32_t(__fastcall*)(std::uintptr_t)>(kWidgetFree)(window) != 0;
    if (g_style && NewStep() == 1) GoTo(3, 1);  // our page comes first, on the one with two buttons
    // Back from the difficulty closes the window: to our page instead. (Not in that page's own code: the Critical mode mod wants it untouched.)
    if (!g_style && free && NewStep() == 0 && Read<std::int32_t>(Exe() + kNewGameBefore) == 1) g_style = true, g_stylePage = 0, GoTo(3, 4);
    if (NewStep() != 7 || !free || !g_coop || !Hold(Now(kPressed))) return g_window(window);
    GoTo(5, 7);  // no page
    const auto r = g_window(window);
    GoTo(7, 6);
    DrawWait(window);
    return r;
}

std::uintptr_t __fastcall HookTwoPage(std::uintptr_t page) {
    const auto settings = Read<std::uintptr_t>(Exe() + kSettings);
    if (!g_style || !settings) return g_twoPage(page);
    if (page != g_stylePage) g_stylePage = page, Write<std::int16_t>(page + kPagePicked, static_cast<std::int16_t>(g_choice * 16));
    const auto vibration = Read<std::int32_t>(settings + kSetVibration);
    const auto r = g_twoPage(page);
    const int picked = Read<std::int32_t>(settings + kSetVibration), step = NewStep();
    Write(settings + kSetVibration, vibration);
    if (step == 3) return r;
    g_stylePage = 0;
    if (step != 6) {  // back: the window closes
        g_style = false;
        GoTo(0, 3);
    } else if (Choose((g_choice = picked) == 1)) {
        g_style = g_broken = false;
        GoTo(1, 0);
    } else {
        g_broken = true;
        GoTo(3, 1);
    }
    return r;
}

// "Single Player" needs more room than "On": its buttons are wider while our page is drawn.
constexpr int kButtonAt[2] = {0x7C, 0x104}, kButtonWide = 0x80;
int ButtonOf(int text) { return !g_style || !g_stylePage ? -1 : text == kOnWord ? 0 : text == kOffWord ? 1 : -1; }

std::uintptr_t __fastcall HookButton(std::uintptr_t page, int a, int b, int x, int y, int wide, int textX, std::uintptr_t look, int text) {
    if (const int i = ButtonOf(text); i >= 0) x = kButtonAt[i], wide = kButtonWide, textX = x + wide / 2;
    return g_button(page, a, b, x, y, wide, textX, look, text);
}

void __fastcall HookSparkle(int how, int x, int y) {
    if (g_style && g_stylePage) x += Read<std::int16_t>(g_stylePage + kPagePicked) * (kButtonAt[1] - kButtonAt[0] - 0x60) / 16;
    g_sparkle(how, x, y);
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
    if (state == kTitleMenu) g_style = g_started = false;
    if (!g_waiting) g_start.Frame(false, false, g_theirs);

    if (state != kTitleMenu || Now(kTitleFade) != 0x80) return g_step(task);
    const bool confirmed = pressed & Confirm();
    if (g_asking) {
        if (pressed & 0x6000) g_asking = false;  // "the co-op saves can't be used" was read
        Write<std::int32_t>(Exe() + kTitleIdle, kTitleIdleFrom);  // or the opening movie comes
        Write<std::uint32_t>(Exe() + kPressed, 0);
        const std::int64_t r = g_step(task);
        Write(Exe() + kPressed, pressed);
        return r;
    }
    if (confirmed && row == kNewGame) {
        g_style = true, g_stylePage = 0, g_broken = false, g_choice = g_coop ? 1 : 0;
        return g_step(task);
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
    if (!Hook(kTwoPage, reinterpret_cast<void*>(&HookTwoPage), reinterpret_cast<void**>(&g_twoPage)) ||
        !Hook(kMenuButton, reinterpret_cast<void*>(&HookButton), reinterpret_cast<void**>(&g_button)) ||
        !Hook(kMenuSparkle, reinterpret_cast<void*>(&HookSparkle), reinterpret_cast<void**>(&g_sparkle)) ||
        !Hook(kNewGameWindow, reinterpret_cast<void*>(&HookWindow), reinterpret_cast<void**>(&g_window)) ||
        !Hook(kUploadTitle, reinterpret_cast<void*>(&HookUpload), reinterpret_cast<void**>(&g_upload)) ||
        !Hook(kTitleStep, reinterpret_cast<void*>(&HookStep), reinterpret_cast<void**>(&g_step)))
        Log("title: no co-op rows: this session is co-op, with the co-op saves");
}

void TitleFrame(std::uint32_t nowMs) {
    static std::uint32_t told = 0;
    if (LinkPeerAgeMs() >= 2000) g_theirs = StartTogether::kNotReady;  // what they said before they were away is no longer true
    const bool playing = Playing();
    if (!g_coop || nowMs - told < (playing ? 500u : 100u)) return;
    told = nowMs;
    if (playing && g_theirs == StartTogether::kPlaying) TakeDifficulty();
    const StartPacket p {kStartMagic, kVersion, static_cast<std::uint8_t>(playing ? StartTogether::kPlaying : g_started ? StartTogether::kBoth : g_start.Now()),
                         static_cast<std::uint8_t>(DifficultyNow())};
    LinkSend(&p, sizeof(p));
}

bool TitleHeard(const void* data, int len) {
    StartPacket p;
    if (len != sizeof(p)) return false;
    std::memcpy(&p, data, sizeof(p));
    if (p.magic != kStartMagic) return false;
    if (p.version != kVersion || p.state > StartTogether::kPlaying || p.difficulty > kCritical) return true;
    if (p.state != g_theirs) Log("title: the other player: %s", p.state == StartTogether::kPlaying ? "playing" : p.state == StartTogether::kBoth ? "ready, and knows we are" : p.state == StartTogether::kReady ? "ready" : "not ready");
    g_theirs = static_cast<StartTogether::State>(p.state);
    g_theirDifficulty = p.difficulty;
    return true;
}

// Our page is the vibration's with other words: its question, with the yellow line under it, and its two buttons.
const std::uint8_t* TitleText(int id) {
    if (!g_style || (id != kVibrationWords && id != kOnWord && id != kOffWord)) return nullptr;
    static std::uint8_t text[128];
    if (id != kVibrationWords) return GameText(id == kOnWord ? "Single Player" : "Co-op", text, sizeof(text)), text;
    constexpr std::uint8_t kUp[] = {0x0E, 0xD8, 0xFF}, kUnder[] = {2, 2, 0x0E, 0x3A, 0, 0x08, 0xFA, 0xE6, 0, 0x80, 0x0C, 0x14};  // the game's own
    std::uint8_t* at = std::copy(std::begin(kUp), std::end(kUp), text);
    GameText("Select play style.", at, 32);
    at = std::copy(std::begin(kUnder), std::end(kUnder), at + std::strlen(reinterpret_cast<char*>(at)));
    GameText(g_broken ? "(The co-op saves can't be used: see the log.)" : "(Co-op starts once both of you are ready.)", at, 64);
    return text;
}

bool TitleScreen(Screen* s) {
    if (Now(kAppMode) != kModeTitle || !g_asking) return false;
    s->kind = Screen::kAsk;
    wcscpy_s(s->title, L"LOAD (CO-OP)");
    wcscpy_s(s->line, L"The co-op saves can't be used: see the log");
    wcscpy_s(s->items[0], L"Back");
    return true;
}

bool TitleWaits(Screen* s) {
    if (Now(kAppMode) != kModeTitle || !g_waiting) return false;
    s->kind = Screen::kWait;
    const bool there = LinkPeerAgeMs() < 2000;
    if (g_start.Both()) return std::swprintf(s->title, 80, L"New Game (2/2)"), std::swprintf(s->line, 80, L"Here you go, together"), true;
    std::swprintf(s->title, 80, there ? L"Waiting on %hs to be ready (1/2)" : L"Waiting on %hs to join (1/2)", PeerName());
    std::swprintf(s->line, 80, Confirm() == 0x4000 ? L"Triangle: start alone    Circle: back" : L"Triangle: start alone    Cross: back");
    return true;
}

}  // namespace kh1coop
