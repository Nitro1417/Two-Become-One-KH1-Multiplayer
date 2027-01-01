// "Enemy HP" (Normal, x2, x3) as a 9th row of the game's own settings menu, like the KH2 mod's. The host's choice counts
// for both and is kept in kh1coop_player.ini. An enemy that is already there keeps the HP it has.
//
// The game's screen has 8 fixed rows, but leaves a cursor on any other row alone: it only asks for its setting on a
// left or right (kGetSetting) and gives the new one back (kSetSetting). We answer those, and draw the row after the game
// has drawn its own. Nine rows of 28 lines would reach into the help below them, so they get 25 while this screen is up.
#include <windows.h>

#include <algorithm>
#include <cstdlib>

#include "kh1.hpp"
#include "kh1_drops.hpp"

namespace kh1coop {
namespace {

using namespace game;

constexpr int kRow = 8;                     // ours; the game's are 0 to 7
constexpr int kTop = 71, kHeight = 24, kGap = 1;
constexpr int kOurTexts = 0x7E00;           // numbers no text of the game's has
constexpr int kMiddle = 100;                // what the game is told for x2, see Told
constexpr int kTexts = 8;
enum { kName, kNormal, kTwice, kThrice, kHelpNormal, kHelpTwice, kHelpThrice, kHelpFriend };

using ScreenFn = std::uintptr_t(__fastcall*)(std::uintptr_t);
using GetFn = int(__fastcall*)(int);
using SetFn = void(__fastcall*)(int, int);
using TextFn = const std::uint8_t*(__fastcall*)(int);
using BoxFn = void(__fastcall*)(std::uintptr_t, int, int, int, int, int, int, int, int);
using BarFn = void(__fastcall*)(std::uintptr_t, int, int, int);
using IconFn = void(__fastcall*)(std::uintptr_t, int, int, int, int, int, int, std::uint32_t, std::uint32_t, int);
using ActiveFn = int(__fastcall*)(std::uintptr_t);
using SoundFn = void(__fastcall*)(int);
ScreenFn g_screen = nullptr, g_help = nullptr;
GetFn g_get = nullptr;
SetFn g_set = nullptr;
TextFn g_text = nullptr;
bool g_helpOurs = false;
std::uint8_t g_ours[kTexts][64];

int Row() { return Read<std::int32_t>(Exe() + kConfigRow); }

// The number the screen takes for our row's last choice: it reads past its table there (into the first name's number).
int Last() { return Read<std::int32_t>(Exe() + kConfigLast + 4 * kRow); }

// The game adds or takes 1, or goes to 0 or Last() from the other end. So x3 has to be Last() for it to stop there, and
// x2 anything that is not next to either.
int Told(int times) { return times <= 1 ? 0 : times == 2 ? kMiddle : Last(); }
int Meant(int told) {
    if (told == 0 || told == kMiddle - 1) return 1;
    if (told == Last() || told == kMiddle + 1) return 3;
    return 2;
}

void Choose(int times) {
    if (!LinkHost() || times == EnemyHp()) return;
    SetEnemyHp(times);
    const char kept[2] = {static_cast<char>('0' + times), 0};
    KeepSetting("ENEMY_HP", kept);
}

int __fastcall HookGet(int row) { return row == kRow ? Told(EnemyHp()) : g_get(row); }

void __fastcall HookSet(int row, int value) {
    if (row == kRow) Choose(Meant(value));
    else g_set(row, value);
}

// Our words, in the look the game's own words in that place have.
const std::uint8_t* OurText(int n) {
    static constexpr const char* kWords[kTexts] = {"Enemy HP", "Normal", "x2", "x3", "Enemies have their normal HP.",
                                                   "Enemies have double HP.", "Enemies have triple HP.",
                                                   "Only the host can change this."};
    std::uint8_t plain[48];
    GameText(kWords[n], plain, sizeof(plain));
    const std::uint8_t* like = n >= kHelpNormal ? nullptr : g_text(n == kName ? kConfigNameText : kConfigChoiceText);
    if (!like || !WithName(like, plain, g_ours[n], sizeof(g_ours[n]))) std::memcpy(g_ours[n], plain, sizeof(plain));
    return g_ours[n];
}

// The menu's words about Sora are about who you play. That name is the party's first (OwnName puts it there). The game may keep
// what it got for a while, so each text has a place of its own; there are 13 with him in them.
const std::uint8_t* Mine(int id, const std::uint8_t* text) {
    static struct { int id; std::uint8_t text[160]; } made[24];
    const auto handle = Read<std::uint32_t>(Exe() + game::kTexts + 4 * kFirstNameText);
    if (!text || !handle || !CoopOn()) return text;
    const auto* name = Call<const std::uint8_t*(__fastcall*)(std::uint32_t)>(kFromHandle)(handle);
    constexpr std::uint8_t kS = 0x3D, kK = 0x35, kA = 0x45;
    if (!name || name[0] == kS) return text;
    std::uint8_t now[160];
    if (!WithoutSora(text, name, name[0] == kK && name[1] == kA, now, sizeof(now))) return text;
    for (auto& m : made) {
        if (m.id && m.id != id) continue;
        m.id = id;
        return static_cast<const std::uint8_t*>(std::memcpy(m.text, now, sizeof(now)));
    }
    return text;
}

const std::uint8_t* __fastcall HookText(int id) {
    if (g_helpOurs && id == kConfigHelpText) return OurText(!LinkHost() ? kHelpFriend : kHelpNormal + std::clamp(EnemyHp(), 1, 3) - 1);
    if (id >= kOurTexts && id < kOurTexts + kTexts) return OurText(id - kOurTexts);
    if (const auto* title = TitleText(id)) return title;
    if (const auto* over = OverText(id)) return over;
    return Mine(id, g_text(id));
}

// The help line under the rows: the game looks it up by row, so ours is the last row's with other words.
std::uintptr_t __fastcall HookHelp(std::uintptr_t widget) {
    if (Row() != kRow) return g_help(widget);
    Write(Exe() + kConfigRow, kRow - 1);
    g_helpOurs = true;
    const std::uintptr_t r = g_help(widget);
    g_helpOurs = false;
    Write(Exe() + kConfigRow, kRow);
    return r;
}

void Draw(std::uintptr_t widget) {
    const bool here = Row() == kRow;
    const int y = kTop + kRow * (kHeight + kGap), choice = std::clamp(EnemyHp(), 1, 3) - 1;
    const auto box = Call<BoxFn>(kConfigBox);
    if (here) {  // the bar behind the chosen row: left of the name, between the boxes, to the right edge
        static constexpr int kBar[][2] = {{-64, 75}, {153, 6}, {265, 6}, {377, 6}, {489, 23}};
        for (const auto& b : kBar) Call<BarFn>(kConfigBar)(widget, b[0], y + kHeight / 2 - 1, b[1]);
    }
    box(widget, here ? 11 : 0, 2, 0, 11, y, 142, 27, kOurTexts + kName);
    for (int i = 0; i < 3; ++i) {  // the space of the game's two choices, for three
        const int x = 159 + 112 * i;
        box(widget, i == choice ? (here ? 7 : 9) : (here ? 6 : 8), 2, 2, x, y, 106, x + 53, kOurTexts + kNormal + i);
    }
    if (!here || !LinkHost()) return;
    const auto icon = Read<std::uintptr_t>(Exe() + kConfigIcon);
    if (!icon) return;
    const int w = Read<std::int16_t>(icon + 0x150) >> 4, h = Read<std::int16_t>(icon + 0x152) >> 4;
    const int left = 159 + 112 * choice, iconY = y + (kHeight - h) / 2;
    if (choice < 2) Call<IconFn>(kConfigArrow)(widget, left + 98 - w, iconY, 0, 0, 16, 0, 0x80808080, 0x80808080, 0);
    if (choice > 0) Call<IconFn>(kConfigArrow)(widget, left + 8, iconY, 0, 0, 15, 0, 0x80808080, 0x80808080, 0);
}

std::uintptr_t __fastcall HookScreen(std::uintptr_t widget) {
    if (!CoopOn()) {  // the game's own rows alone
        if (Row() == kRow) Write(Exe() + kConfigRow, 0);
        for (const int n : {kListRows, kListShown})
            if (Read<std::int16_t>(widget + n) == kRow + 1) Write<std::int16_t>(widget + n, kRow);
        return g_screen(widget);
    }
    // Confirm goes on to the next choice, as on the game's rows with two.
    if (Row() == kRow && LinkHost() && Call<ActiveFn>(kConfigActive)(widget)) {
        const auto pressed = Read<std::uint32_t>(Read<std::uintptr_t>(Exe() + kMenuPad) + 8);
        if (!(pressed & Read<std::uint32_t>(Exe() + kMenuCancel)) && pressed & Read<std::uint32_t>(Exe() + kMenuConfirm)) {
            Choose(EnemyHp() % 3 + 1);
            Call<SoundFn>(kMenuSound)(1);
        }
    }
    Write<std::int16_t>(widget + kListRows, kRow + 1);
    Write<std::int16_t>(widget + kListShown, kRow + 1);
    if (Read<std::int16_t>(widget + kListPitch)) Write<std::int16_t>(widget + kListPitch, (kHeight + kGap) * 16);
    const auto height = Read<std::int32_t>(Exe() + kMenuRowHeight), gap = Read<std::int32_t>(Exe() + kMenuRowGap);
    Write(Exe() + kMenuRowHeight, kHeight), Write(Exe() + kMenuRowGap, kGap);
    const std::uintptr_t r = g_screen(widget);
    Draw(widget);
    Write(Exe() + kMenuRowHeight, height), Write(Exe() + kMenuRowGap, gap);
    return r;
}

}  // namespace

void ConfigInit() {
    // The screen last: without the rest there must be no row.
    if (!Hook(kMenuText, reinterpret_cast<void*>(&HookText), reinterpret_cast<void**>(&g_text)) ||
        !Hook(kGetSetting, reinterpret_cast<void*>(&HookGet), reinterpret_cast<void**>(&g_get)) ||
        !Hook(kSetSetting, reinterpret_cast<void*>(&HookSet), reinterpret_cast<void**>(&g_set)) ||
        !Hook(kConfigHelp, reinterpret_cast<void*>(&HookHelp), reinterpret_cast<void**>(&g_help)) ||
        !Hook(kConfigScreen, reinterpret_cast<void*>(&HookScreen), reinterpret_cast<void**>(&g_screen)))
        Log("config: no Enemy HP in the settings menu (it is x%d)", EnemyHp());
}

}  // namespace kh1coop
