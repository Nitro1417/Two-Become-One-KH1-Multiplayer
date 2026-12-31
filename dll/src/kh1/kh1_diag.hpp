#pragma once
// The F3 panel: what it says and how it is drawn (from the KH2 mod's diag_hud.cpp). Pure: tests/kh1_screen_test.cpp draws it.
#include <windows.h>

#include <algorithm>
#include <cwchar>

#include "kh1_proto.hpp"

namespace kh1coop {

constexpr COLORREF kWhite = RGB(235, 235, 240), kGrey = RGB(160, 165, 180), kGood = RGB(90, 220, 120), kWarn = RGB(240, 200, 70), kBad = RGB(240, 80, 80);

struct DiagText {
    static constexpr int kMost = 14;
    struct Line {
        wchar_t text[96];
        COLORREF color;
    } line[kMost] = {};
    int count = 0;
    COLORREF bar = kGrey;  // the worst of it, at the left edge
    template <typename... A>
    void Add(COLORREF color, const wchar_t* fmt, A... a) {
        if (count >= kMost) return;
        std::swprintf(line[count].text, 96, fmt, a...);
        line[count++].color = color;
    }
};

struct DiagFacts {
    bool coop, setUp, host, steam, there;  // there: the other game is connected
    std::uint32_t ageMs;                   // since their last word
    int ping, jitter, in, out;             // ping: -1 = not known
    float loss;
    std::uint32_t late;
    int world, room, theirWorld, theirRoom;
    int foes, copies;
    bool runs, together;                   // our game runs this room's enemies; both are here
    int enemyHp, fps;
    char name[21];
};

inline COLORREF Rate(float v, float warn, float bad) { return v > bad ? kBad : v > warn ? kWarn : kGood; }
inline COLORREF Worse(COLORREF a, COLORREF b) {
    const auto rank = [](COLORREF c) { return c == kBad ? 2 : c == kWarn ? 1 : 0; };
    return rank(a) >= rank(b) ? a : b;
}

inline DiagText Describe(const DiagFacts& f) {
    DiagText t;
    if (!f.coop) {
        t.Add(kWhite, L"KH1 CO-OP   (F3 hides)");
        t.Add(kGrey, L"Co-op is off");
        t.Add(kGrey, L"Room %d/%d   FPS %d", f.world, f.room, f.fps);
        return t;
    }
    t.Add(kWhite, L"KH1 CO-OP   %ls   %ls   (F3 hides)", f.host ? L"HOST" : L"FRIEND", f.steam ? L"Steam" : L"UDP");
    t.Add(kGrey, L"Version of the link %u", static_cast<unsigned>(kVersion));
    if (!f.setUp) {
        t.Add(t.bar = kBad, L"Connection: off (start with the launcher's PLAY)");
    } else if (!f.there) {
        t.Add(t.bar = kWarn, L"Connection: waiting for the other player");
    } else {
        const COLORREF age = Rate(static_cast<float>(f.ageMs), 500, 2000), loss = Rate(f.loss, 2, 10), jitter = Rate(static_cast<float>(f.jitter), 80, 150);
        const COLORREF ping = f.ping < 0 ? kGrey : Rate(static_cast<float>(f.ping), 150, 300);
        t.bar = Worse(Worse(Worse(age, loss), jitter), ping == kGrey ? kGood : ping);
        t.Add(t.bar, L"Connection: %ls   (%hs)", t.bar == kBad ? f.ageMs > 2000 ? L"LOST" : L"BAD" : t.bar == kWarn ? L"UNSTABLE" : L"GOOD", f.name);
        if (f.ping < 0) t.Add(kGrey, L"Ping: no answer yet");
        else t.Add(ping, L"Ping %d ms", f.ping);
        t.Add(jitter, L"Jitter %d ms", f.jitter);
        t.Add(loss, L"Loss %.1f %% (last 5 s)   late %u", static_cast<double>(f.loss), f.late);
        t.Add(age, L"Last packet %u ms ago", f.ageMs);
        t.Add(kGrey, L"Packets/s  out %d   in %d", f.out, f.in);
    }
    if (f.there) t.Add(f.together ? kGrey : kWarn, L"Room %d/%d   other player %d/%d", f.world, f.room, f.theirWorld, f.theirRoom);
    else t.Add(kGrey, L"Room %d/%d", f.world, f.room);
    t.Add(kGrey, L"Enemies %d   run by %ls   HP x%d", f.foes, f.runs ? L"this game" : L"the other game", f.enemyHp);
    if (!f.runs) t.Add(f.copies < f.foes ? kWarn : kGrey, L"Following theirs: %d of %d", f.copies, f.foes);
    t.Add(kGrey, L"FPS %d", f.fps);
    return t;
}

inline HFONT DiagFont(int height) {
    return CreateFontW(-height, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                       CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
}
inline int DiagLetters(int game) { return (std::max)(14, game / 48); }  // their height, for a game picture this high
inline int DiagBar(int letters) { return (std::max)(3, letters / 5); }

inline SIZE DiagSize(HDC dc, const DiagText& t, int letters) {
    HFONT font = DiagFont(letters);
    HGDIOBJ old = SelectObject(dc, font);
    LONG widest = 0;
    for (int i = 0; i < t.count; ++i) {
        SIZE s {};
        GetTextExtentPoint32W(dc, t.line[i].text, static_cast<int>(std::wcslen(t.line[i].text)), &s);
        widest = (std::max)(widest, s.cx);
    }
    SelectObject(dc, old);
    DeleteObject(font);
    return {(std::max)(static_cast<LONG>(letters * 20), DiagBar(letters) + letters + widest), letters + (std::max)(1, t.count) * (letters + letters / 5)};
}

inline void DiagDraw(HDC dc, int w, int h, const DiagText& t, int letters) {
    const auto fill = [&](RECT r, COLORREF c) {
        HBRUSH b = CreateSolidBrush(c);
        FillRect(dc, &r, b);
        DeleteObject(b);
    };
    fill({0, 0, w, h}, RGB(14, 16, 24));
    fill({0, 0, DiagBar(letters), h}, t.bar);
    HFONT font = DiagFont(letters);
    HGDIOBJ old = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    for (int i = 0; i < t.count; ++i) {
        SetTextColor(dc, t.line[i].color);
        TextOutW(dc, DiagBar(letters) + letters / 2, letters / 2 + i * (letters + letters / 5), t.line[i].text, static_cast<int>(std::wcslen(t.line[i].text)));
    }
    SelectObject(dc, old);
    DeleteObject(font);
}

}  // namespace kh1coop
