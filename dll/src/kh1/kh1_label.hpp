#pragma once
// The picture of our row on the title screen, "LOAD (CO-OP)", drawn here in the look of the rows around it: a square, a line
// and square letters. No picture of the game is in it. No game needed: tests/kh1_title_test.cpp draws it into a file.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace kh1coop::label {

constexpr int kWide = 2048, kHigh = 128;      // as the game's own
constexpr float kLeft = 149, kTop = 35, kTall = 53, kUp = 12, kFlat = 11, kRound = 8;  // where letters start, their size, strokes
constexpr float kGap = 18, kSpace = 34;

// The words of each language's file: "UK_title_img140.dds" is the game's THEATER.
inline const char* Words(const char* name) {
    static constexpr const char* kWords[][2] = {{"UK_", "LOAD (CO-OP)"}, {"FR_", "CHARGER (CO-OP)"}, {"GR_", "LADEN (KOOP)"},
                                                {"IT_", "CARICA (CO-OP)"}, {"SP_", "CARGAR (CO-OP)"}};
    if (!std::strstr(name, "title_img140")) return nullptr;
    for (const auto& w : kWords)
        if (!std::strncmp(name, w[0], 3)) return w[1];
    return kWords[0][1];
}

inline float WidthOf(char c) {
    switch (c) {
        case 'L': return 42;
        case 'E': return 44;
        case 'K': return 51;
        case 'I': return kUp;
        case '(': case ')': return 22;
        case '-': return 24;
        default: return 50;
    }
}

inline bool Box(float x, float y, float l, float t, float r, float b) { return x >= l && x < r && y >= t && y < b; }

// A box whose corners are round where asked: 1 top left, 2 top right, 4 bottom right, 8 bottom left.
inline bool Plate(float x, float y, float w, float h, int corners, float round = kRound) {
    if (!Box(x, y, 0, 0, w, h)) return false;
    const bool right = x > w / 2, low = y > h / 2;
    if (!(corners & (low ? (right ? 4 : 8) : (right ? 2 : 1)))) return true;
    const float dx = round - (right ? w - x : x), dy = round - (low ? h - y : y);
    return dx <= 0 || dy <= 0 || dx * dx + dy * dy <= round * round;
}
inline bool Slope(float x, float y, float x0, float x1, float y0, float y1) {  // a stroke from (x0, y0) down to (x1, y1)
    return y >= y0 && y < y1 && std::fabs(x - (x0 + (x1 - x0) * (y - y0) / (y1 - y0))) < kUp * 0.62f;
}

inline bool In(char c, float x, float y) {
    const float w = WidthOf(c), h = kTall, middle = 23;  // where the middle stroke begins
    const auto hole = [&](float t, float b, float l = kUp) { return Box(x, y, l, t, w - kUp, b); };
    const auto bowl = [&] { return !(x > w - 5 && std::fabs(y - middle - kFlat / 2) < 5 - (w - x)); };  // the nick on the right of R
    switch (c) {
        case 'L': return Box(x, y, 0, 0, kUp, h) || Box(x, y, 0, h - kFlat, w, h);
        case 'O': return Plate(x, y, w, h, 15) && !hole(kFlat, h - kFlat);
        case 'D': return Plate(x, y, w, h, 6) && !hole(kFlat, h - kFlat);
        case 'A': return Plate(x, y, w, h, 3) && !hole(kFlat, middle) && !hole(middle + 7, h);
        case 'R': return Plate(x, y, w, h, 2) && !hole(kFlat, middle) && !hole(middle + kFlat, h) && bowl();
        case 'P': return (Plate(x, y, w, middle + 2 * kFlat - 5, 6) && !hole(kFlat, middle + kFlat - 5)) || Box(x, y, 0, 0, kUp, h);
        case 'C': return Plate(x, y, w - 2, h, 9) && !Box(x, y, kUp, kFlat, w, h - kFlat);
        case 'G': return (Plate(x, y, w, h, 9) && !Box(x, y, kUp, kFlat, w, h - kFlat)) || Box(x, y, w - kUp, middle, w, h) || Box(x, y, w * 0.55f, middle, w, middle + 8);
        case 'E': return Box(x, y, 0, 0, w, h) && !Box(x, y, kUp, kFlat, w, middle) && !Box(x, y, kUp, middle + 8, w, h - kFlat);
        case 'H': return Box(x, y, 0, 0, w, h) && !hole(0, middle) && !hole(middle + 8, h);
        case 'I': return Box(x, y, 0, 0, w, h);
        case 'N': return Box(x, y, 0, 0, w, h) && (x < kUp || x >= w - kUp || Slope(x, y, kUp * 0.5f, w - kUp * 0.5f, 0, h));
        case 'K': return Box(x, y, 0, 0, w, h) && (x < kUp || Box(x, y, 0, middle, 26, middle + 8) || Slope(x, y, w - 7, 22, 0, middle + 4) || Slope(x, y, 22, w - 7, middle + 4, h));
        case '(': return Plate(x, y, w, h, 9, 16) && !(x > kUp && y > kFlat && y < h - kFlat);
        case ')': return In('(', w - x, y);
        case '-': return Box(x, y, 0, middle, w, middle + 9);
    }
    return false;
}

inline float WidthOf(const char* words) {
    float w = 0;
    for (const char* c = words; *c; ++c) w += *c == ' ' ? kSpace - kGap : WidthOf(*c) + kGap;
    return w - kGap;
}

// A DDS file, 32 bits a pixel, blue first: black, more or less there.
inline std::vector<std::uint8_t> Draw(const char* words) {
    std::uint32_t head[32] = {0x20534444, 124, 0x2100F, kHigh, kWide, kWide * 4, 1, 1};
    const std::uint32_t format[] = {32, 0x41, 0, 32, 0xFF0000, 0xFF00, 0xFF, 0xFF000000, 0x1000};
    std::memcpy(head + 19, format, sizeof(format));
    std::vector<std::uint8_t> d(sizeof(head) + 4ull * kWide * kHigh);
    std::memcpy(d.data(), head, sizeof(head));
    const auto put = [&](int x, int y, int a) {
        std::uint8_t& to = d[sizeof(head) + 4ull * (y * kWide + x) + 3];
        to = static_cast<std::uint8_t>(std::max<int>(to, a));
    };
    for (int y = 14; y < 114; ++y)
        for (int x = 14; x < kWide; ++x)
            if (x < 114 || y >= 106) put(x, y, 255);
    float at = kLeft;
    for (const char* c = words; *c; ++c) {
        if (*c == ' ') {
            at += kSpace - kGap;
            continue;
        }
        for (int y = static_cast<int>(kTop); y <= static_cast<int>(kTop + kTall); ++y)
            for (int x = static_cast<int>(at); x <= static_cast<int>(at + WidthOf(*c)) && x < kWide; ++x) {
                int n = 0;
                for (int i = 0; i < 16; ++i) n += In(*c, x + (i % 4 + 0.5f) / 4 - at, y + (i / 4 + 0.5f) / 4 - kTop);
                put(x, y, n * 255 / 16);
            }
        at += WidthOf(*c) + kGap;
    }
    return d;
}

}  // namespace kh1coop::label
