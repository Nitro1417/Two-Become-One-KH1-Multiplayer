#pragma once
// A panel over the game's picture, for what the game has no screen of its own for. It takes no focus and no clicks and is
// only there while the game's window is in front (from the KH2 mod's wait_screen.cpp).
#include <windows.h>

#include <algorithm>

namespace kh1coop {

struct Screen {
    enum Kind { kNone, kWait, kAsk } kind = kNone;
    int selected = 0;  // kAsk: which of the two
    bool low = false;  // near the bottom, clear of a menu in the middle
    bool onMap = false;  // low: above the world map's bar of buttons
    bool paused = false;  // over a PAUSE
    bool black = false;  // nothing else is seen
    wchar_t title[80] = {}, line[80] = {}, items[2][40] = {};
};

// Where its lines go in the game's own picture, which is 512 by 448 to it whatever the window.
struct ScreenLines { int title, dots, line, items[2]; };
inline ScreenLines WaitLines(int top) { return {top, top + 15, top + 46, {}}; }
inline ScreenLines LinesOf(const Screen& s) {
    if (s.kind == Screen::kAsk && s.paused) return {106, 0, 138, {216, 242}};  // the word PAUSE is between them
    if (s.kind == Screen::kAsk) return {130, 0, 162, {204, 230}};
    return WaitLines(s.low ? s.onMap ? 262 : 340 : 180);
}

void ScreenDrawLines(const Screen& s, const ScreenLines& at);  // only while the game draws: into its picture
void ScreenInit();
void ScreenShow(const Screen& s);  // every frame, from the game's thread

inline HFONT ScreenFont(int height, int weight) {
    return CreateFontW(-height, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                       ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
}

inline void ScreenText(HDC dc, const wchar_t* text, RECT r, int height, int weight, COLORREF color) {
    HFONT font = ScreenFont(height, weight);
    HGDIOBJ old = SelectObject(dc, font);
    SetTextColor(dc, color);
    DrawTextW(dc, text, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    SelectObject(dc, old);
    DeleteObject(font);
}

// Its size for a game picture this high.
inline int ScreenHeight(Screen::Kind kind, int game) { return (std::max)(kind == Screen::kAsk ? 200 : 80, game / (kind == Screen::kAsk ? 3 : 8)); }

inline void ScreenDraw(HDC dc, int w, int h, const Screen& s, unsigned long long ms) {
    const bool ask = s.kind == Screen::kAsk;
    const int u = ask ? h * 3 / 8 : h;  // the same letters in both
    RECT all {0, 0, w, h};
    HBRUSH back = CreateSolidBrush(ask ? RGB(14, 18, 44) : RGB(0, 0, 0));
    FillRect(dc, &all, back);
    DeleteObject(back);
    if (!s.title[0]) return;  // only black yet
    SetBkMode(dc, TRANSPARENT);
    ScreenText(dc, s.title, {0, u * 8 / 100, w, u * 48 / 100}, u * 26 / 100, FW_SEMIBOLD, RGB(240, 240, 245));
    const int dots = u * 60 / 100, size = (std::max)(4, u / 14), lit = static_cast<int>(ms / 400 % 3);
    HGDIOBJ pen = SelectObject(dc, GetStockObject(NULL_PEN));
    for (int i = 0; i < 3; ++i) {
        HBRUSH b = CreateSolidBrush(i == lit ? RGB(240, 200, 90) : RGB(70, 72, 82));
        HGDIOBJ old = SelectObject(dc, b);
        const int x = w / 2 + (i - 1) * size * 3 - size / 2;
        Ellipse(dc, x, dots, x + size + 1, dots + size + 1);
        SelectObject(dc, old);
        DeleteObject(b);
    }
    ScreenText(dc, s.line, {0, u * 74 / 100, w, u}, u * 17 / 100, FW_NORMAL, RGB(150, 155, 170));
    for (int i = 0; ask && i < 2; ++i) {
        RECT r {w / 4, h * (46 + i * 25) / 100, w * 3 / 4, h * (66 + i * 25) / 100};
        const bool on = i == s.selected;
        HBRUSH b = CreateSolidBrush(on ? RGB(236, 196, 88) : RGB(38, 44, 84));
        HGDIOBJ old = SelectObject(dc, b);
        RoundRect(dc, r.left, r.top, r.right, r.bottom, h / 12, h / 12);
        SelectObject(dc, old);
        DeleteObject(b);
        ScreenText(dc, s.items[i], r, u * 20 / 100, FW_SEMIBOLD, on ? RGB(20, 20, 30) : RGB(205, 210, 225));
    }
    SelectObject(dc, pen);
}

}  // namespace kh1coop
