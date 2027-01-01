// The bubble's shape, and where on the picture a point of the world is.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace kh1coop {

// From our 512 by 448 to the game's letters, which have a grid of their own: 384 lines over the picture's height, and across
// 4:3 of it in its middle. Measured in the game: at size 14 a capital's middle is 9.5 of ours under its text's line.
inline float LettersX(float x, float pictureWide, float pictureHigh) { return 256 + (x - 1.6f - 256) * (pictureWide / pictureHigh) * 3 / 4; }
inline float LettersY(float middle, float size) { return (middle - 9.5f * size) * 384 / 448; }

// Slanted capitals in the manner of the game's MENU and COMMAND titles, as boxes from top to bottom. Widths in heights of a letter.
struct TagFont {
    static constexpr float kStem = 0.25f, kBar = 0.21f, kDiagonal = 0.3f, kRound = 0.3f, kSlant = 0.32f, kApart = 0.2f;
    // parts: a top, g middle, d bottom; f e left, b c right (upper, lower half); m n short ones in the middle, below and above; t a
    // whole one there, y its lower half; / and \ across; k both legs of a K, r its lower; v; h half of the middle; i one alone; ! . - _ '
    // round: 1 left top, 2 right top, 3 right bottom, 4 left bottom.
    struct Glyph { char letter; const char* parts; const char* round; float wide; };
    static constexpr Glyph kGlyphs[] = {
        {'A', "afebcg", "2", 0.86f}, {'B', "agdfebc", "23", 0.86f}, {'C', "afed", "1", 0.8f}, {'D', "adfebc", "23", 0.86f}, {'E', "agdfe", "", 0.82f},
        {'F', "agfe", "", 0.8f}, {'G', "afedch", "1", 0.86f}, {'H', "febcg", "", 0.86f}, {'I', "i", "", 0.27f}, {'J', "bcdy", "3", 0.8f}, {'K', "fek", "", 0.86f},
        {'L', "fed", "", 0.74f}, {'M', "afebcm", "2", 1.16f}, {'N', "afebc", "2", 0.86f}, {'O', "adfebc", "13", 0.86f}, {'P', "agfeb", "2", 0.84f},
        {'Q', "adfebcr", "1", 0.9f}, {'R', "agfebr", "2", 0.86f}, {'S', "afgcd", "13", 0.84f}, {'T', "at", "", 0.8f}, {'U', "febcd", "3", 0.86f},
        {'V', "v", "", 0.9f}, {'W', "febcdn", "3", 1.16f}, {'X', "/\\", "", 0.86f}, {'Y', "fbgy", "", 0.86f}, {'Z', "a/d", "", 0.82f},
        {'0', "adfebc", "1234", 0.82f}, {'1', "i", "", 0.27f}, {'2', "abged", "2", 0.82f}, {'3', "abgcd", "23", 0.82f}, {'4', "fgbc", "", 0.84f},
        {'5', "afgcd", "3", 0.82f}, {'6', "afgecd", "13", 0.84f}, {'7', "abc", "2", 0.78f}, {'8', "agdfebc", "1234", 0.84f}, {'9', "afbgcd", "23", 0.84f},
        {' ', "", "", 0.3f}, {'!', "!", "", 0.27f}, {'.', ".", "", 0.27f}, {'-', "-", "", 0.5f}, {'_', "_", "", 0.8f}, {'\'', "'", "", 0.25f}};

    static constexpr const Glyph* Find(char c) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
        for (const Glyph& g : kGlyphs)
            if (g.letter == c) return &g;
        return nullptr;
    }
    static bool Knows(const char* text) {
        for (const char* c = text; *c; ++c)
            if (!Find(*c)) return false;
        return *text != 0;
    }
    static float Wide(const char* text) {
        float wide = kSlant;
        for (const char* c = text; *c; ++c)
            if (const Glyph* g = Find(*c)) wide += g->wide + (c[1] ? kApart : 0);
        return wide;
    }

    // One row of a letter, v = 0 (top) to 1: pieces from left to right that don't touch.
    struct Piece { float left, right; };
    struct Row { Piece piece[8]; int count = 0; };
    static Row At(const Glyph& g, float v) {
        const float w = g.wide, t = kStem, d = kDiagonal, half = 0.5f;
        float left = 0, right = w;
        const auto inset = [](float from) { const float in = kRound - (std::fmin)(kRound, from); return kRound - std::sqrt(kRound * kRound - in * in); };
        for (const char* r = g.round; *r; ++r) {
            const float in = inset(*r <= '2' ? v : 1 - v);
            if (*r == '1' || *r == '4') left = (std::fmax)(left, in);
            else right = (std::fmin)(right, w - in);
        }
        Row all;
        const auto add = [&](bool there, float from, float to) {
            from = (std::fmax)(from, left), to = (std::fmin)(to, right);
            if (there && to > from && all.count < 8) all.piece[all.count++] = {from, to};
        };
        const bool top = v < kBar, bottom = v > 1 - kBar, middle = std::fabs(v - half) < kBar / 2;
        for (const char* p = g.parts; *p; ++p) {
            switch (*p) {
                case 'a': add(top, 0, w); break;
                case 'd': add(bottom, 0, w); break;
                case 'g': add(middle, 0, g.letter == 'E' || g.letter == 'F' ? w * 0.88f : w); break;
                case 'h': add(middle, w * 0.5f, w); break;
                case 'f': add(v < half + kBar / 2, 0, t); break;
                case 'e': add(v > half - kBar / 2, 0, t); break;
                case 'b': add(v < half + kBar / 2, w - t, w); break;
                case 'c': add(v > half - kBar / 2, w - t, w); break;
                case 'm': add(v > 0.38f, w / 2 - t * 0.4f, w / 2 + t * 0.4f); break;
                case 'n': add(v < 0.62f, w / 2 - t * 0.4f, w / 2 + t * 0.4f); break;
                case 't': add(true, (w - t) / 2, (w + t) / 2); break;
                case 'y': g.letter == 'J' ? add(v > 0.65f, 0, t) : add(v > half, (w - t) / 2, (w + t) / 2); break;
                case '/': add(true, (w - d) * (1 - v), (w - d) * (1 - v) + d); break;
                case '\\': add(true, (w - d) * v, (w - d) * v + d); break;
                case 'k': { const float x = t * 0.7f + (w - d - t * 0.7f) * std::fabs(1 - 2 * v); add(true, x, x + d); break; }
                case 'r': { const float x = w * 0.3f + (w - d - w * 0.3f) * (2 * v - 1); add(v > half, x, x + d); break; }
                case 'v': { const float in = (w / 2 - t * 0.55f) * (std::fmax)(0.0f, (v - 0.3f) / 0.7f); add(true, in, in + t), add(true, w - in - t, w - in); break; }
                case 'i': add(true, 0, w); break;
                case '!': add(v < 0.66f || v > 1 - kBar, 0, w); break;
                case '.': case '_': add(bottom, 0, w); break;
                case '-': add(middle, 0, w); break;
                case '\'': add(v < 0.36f, 0, w); break;
            }
        }
        std::sort(all.piece, all.piece + all.count, [](const Piece& a, const Piece& b) { return a.left < b.left; });
        Row apart;
        for (int i = 0; i < all.count; ++i) {
            if (apart.count && all.piece[i].left <= apart.piece[apart.count - 1].right + 0.001f)
                apart.piece[apart.count - 1].right = (std::fmax)(apart.piece[apart.count - 1].right, all.piece[i].right);
            else apart.piece[apart.count++] = all.piece[i];
        }
        return apart;
    }

    // x: its left edge; high, step: in lines of the picture; across: as in TagSign. From one colour at the top to another.
    template <typename F>
    static void Write(const char* text, float x, float top, float high, float across, float step, std::uint32_t above, std::uint32_t below, F&& fill) {
        const int rows = (std::max)(1, static_cast<int>(std::lround(high / step)));
        for (int i = 0; i < rows; ++i) {
            const float v = (i + 0.5f) / rows;
            std::uint32_t colour = 0;
            for (int k = 0; k < 32; k += 8) {
                const int a = above >> k & 0xFF, b = below >> k & 0xFF;
                colour |= static_cast<std::uint32_t>(a + (b - a) * v) << k;
            }
            float left = kSlant * (1 - v);
            for (const char* c = text; *c; ++c) {
                const Glyph* g = Find(*c);
                if (!g) continue;
                const Row r = At(*g, v);
                for (int k = 0; k < r.count; ++k)
                    fill(x + (left + r.piece[k].left) * high * across, top + high * i / rows, x + (left + r.piece[k].right) * high * across, top + high * (i + 1) / rows, colour);
                left += g->wide + kApart;
            }
        }
    }
};

// The sign in the manner of the game's own LOCK ON!: a dark pill between two blue clamps, and the slanted letters of its
// menu's title. Sizes in lines of the picture (448); `across` makes a line's height into a width. Given out as boxes from
// top to bottom, `step` high, to fill(left, top, right, bottom, colour); colours as the game has them (0x80 = solid, blue, green, red).
struct TagSign {
    static constexpr float kHalf = 49, kHigh = 25, kTail = 7, kLetterHigh = 11;
    static constexpr std::uint32_t kDark = 0x68100804, kBlue = 0x80C0582E;
    float x, y, size;             // x, y: the tip of its tail
    float across = 1, step = 0.5f;

    float Top() const { return y - (kHigh + kTail) * size; }

    // Half as wide as a box with round corners is, `down` from its top; less than 0 = outside.
    static float Box(float down, float half, float high, float round) {
        if (down < 0 || down > high) return -1;
        const float in = round - (std::fmin)(round, (std::fmin)(down, high - down));
        return half - round + std::sqrt((std::fmax)(0.0f, round * round - in * in));
    }

    template <typename F>
    void Draw(const char* text, F&& fill) const {
        const float top = Top();
        const auto box = [&](float left, float down, float right, float deeper, std::uint32_t colour) {
            if (right > left) fill(x + left * size * across, top + down * size, x + right * size * across, top + deeper * size, colour);
        };
        const auto rows = [&](float high, auto&& row) {  // whole rows only, so that nothing is filled twice
            const int n = (std::max)(1, static_cast<int>(std::lround(high * size / step)));
            for (int i = 0; i < n; ++i) row((i + 0.5f) * high / n, i * high / n, (i + 1) * high / n);
        };
        rows(kHigh, [&](float at, float from, float to) {
            constexpr float kClamp = kHalf - 12, kBar = 1.7f, kSide = 5, kOver = 4.5f, kGap = 0.9f;
            const float outer = Box(at, kHalf, kHigh, 11);
            const bool bar = at < kBar || at > kHigh - kBar, gap = std::fabs(at - kHigh / 2) < kGap;
            if (bar) return box(-outer, from, outer, to, kBlue);
            const float inner = (std::fmax)(kClamp, Box(at - kOver, kHalf - kSide, kHigh - 2 * kOver, 7));
            const float dark = gap ? outer : inner;
            box(-dark, from, dark, to, kDark);
            if (!gap) box(-outer, from, -inner, to, kBlue), box(inner, from, outer, to, kBlue);
        });
        rows(kTail, [&](float at, float from, float to) {
            const float half = 7 * (1 - at / kTail);
            box(-half, kHigh + from, half, kHigh + to, kBlue);
        });
        const float high = kLetterHigh * size;
        TagFont::Write(text, x - TagFont::Wide(text) / 2 * high * across, top + (kHigh - kLetterHigh) / 2 * size, high, across, step, 0x80FF8650, 0x80FFD8B4, fill);
    }
};

// The height of their highest joint. Up is less, in the world and on the picture. Some joints stand far outside the body:
// those don't count.
template <typename F>
float TagTop(const float (&feet)[3], int count, F&& joint) {
    constexpr float kTallest = 500;
    float top = feet[1];
    for (int i = 0; i < count; ++i) {
        const float* p = joint(i);
        if (std::fabs(p[0] - feet[0]) < kTallest && std::fabs(p[1] - feet[1]) < kTallest && std::fabs(p[2] - feet[2]) < kTallest) top = (std::fmin)(top, p[1]);
    }
    return top;
}

// through: rows, a point is (x, y, z, 1) before it. false = behind the camera. deep: how far into the picture.
inline bool TagWhere(const float (&through)[4][4], const float (&p)[3], float* x, float* y, float* deep) {
    float c[4];
    for (int k = 0; k < 4; ++k) c[k] = p[0] * through[0][k] + p[1] * through[1][k] + p[2] * through[2][k] + through[3][k];
    if (!(c[3] > 1.0f)) return false;
    *deep = c[3];
    *x = 256 + 256 * c[0] / c[3];
    *y = 224 + 224 * c[1] / c[3];
    return true;
}

}  // namespace kh1coop
