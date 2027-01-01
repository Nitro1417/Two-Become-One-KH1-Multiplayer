// "IN MENU" over the other player's head while their main menu is open (KH2: menu_tag): they stand there, and this says why.
// A sign like its LOCK ON!, in the game's own picture: its routine that darkens the whole picture fills a rectangle, and we lend it
// ours, a strip of the sign at a time.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>

#include "kh1.hpp"
#include "kh1_retarget.hpp"
#include "kh1_tag.hpp"

namespace kh1coop {
namespace {

using namespace game;

constexpr int kSettleFrames = 12;  // their menu open this long before it shows
constexpr float kPopFrames = 8;
constexpr float kNear = 350, kFar = 2500;  // full size up to there, gone from there on

using RectFn = void*(__fastcall*)(std::uintptr_t, std::uint32_t, const std::uint64_t*, const std::uint64_t*);
RectFn g_rect = nullptr;
bool g_on = false, g_open = false;
std::uint64_t g_corner[2] = {};  // of the strip being filled: left top, right bottom; 0 = none of ours
std::uint32_t g_colour = 0;
float g_head[3] = {};  // over their head
std::uint32_t g_seenAt = 0;
int g_frames = 0;

void* __fastcall HookRect(std::uintptr_t to, std::uint32_t colour, const std::uint64_t* end, const std::uint64_t* start) {
    return g_corner[1] ? g_rect(to, g_colour, &g_corner[1], &g_corner[0]) : g_rect(to, colour, end, start);
}

// Its corners are in 1/16 of a real pixel, from 0x7000 and 0x7400 on (x, y: of 512 by 448, as letters are); what lies behind
// them is as in the game's own.
std::uint64_t Corner(float x, float y) {
    const auto at = [](float v, int from) { return static_cast<std::uint64_t>(std::clamp(from + static_cast<int>(std::lround(v * 16)), 0, 0x1FFFF)); };
    x *= Read<std::int32_t>(Exe() + kPictureWide) / 512.0f, y *= Read<std::int32_t>(Exe() + kPictureHigh) / 448.0f;
    return at(x, 0x7000) | at(y, 0x7400) << 17 | 0xFFFFFFull << 34;
}

void Fill(float left, float top, float right, float bottom, std::uint32_t colour) {
    g_corner[0] = Corner(left, top), g_corner[1] = Corner(right, bottom), g_colour = colour;
    const auto by = Read<std::uint64_t>(Exe() + kDarkenBy);
    Write<std::uint64_t>(Exe() + kDarkenBy, 0x100000000);  // anything but "as it is", or it does nothing
    Call<void (*)()>(kDarken)();
    Write(Exe() + kDarkenBy, by);
    g_corner[1] = 0;
}

}  // namespace

void PictureFill(float left, float top, float right, float bottom, std::uint32_t colour) {
    if (g_rect) Fill(left, top, right, bottom, colour);
}

void PictureTitle(const char* text, float left, float right, float middle, float high, float light, std::uint32_t above, std::uint32_t below) {
    const float pictureWide = static_cast<float>(Read<std::int32_t>(Exe() + kPictureWide)), pictureHigh = static_cast<float>(Read<std::int32_t>(Exe() + kPictureHigh));
    if (!g_rect || !(pictureWide > 0) || !(pictureHigh > 0) || light <= 0) return;
    float across = pictureHigh / 448 / (pictureWide / 512);
    const float room = (right - left) / across / TagFont::Wide(text);  // as high as it may be for its width
    if (room < high * 0.6f) high *= 0.6f, across = (right - left) / high / TagFont::Wide(text);
    else high = (std::min)(high, room);
    const auto seen = [light](std::uint32_t c) { return (c & 0xFFFFFF) | static_cast<std::uint32_t>(128 * (std::min)(light, 1.0f)) << 24; };
    TagFont::Write(text, left, middle - high / 2, high, across, (std::max)(448 / pictureHigh, 0.4f), seen(above), seen(below), Fill);
}

void PictureLetters(const char* text, float x, float y, int size, std::uint32_t colour) {
    if (!Read<std::uint64_t>(Exe() + kLetters)) return;
    const float wide = static_cast<float>(Read<std::int32_t>(Exe() + kPictureWide)), high = static_cast<float>(Read<std::int32_t>(Exe() + kPictureHigh));
    ScreenLetters(text, static_cast<int>(std::round(LettersX(x, wide, high))), static_cast<int>(std::round(LettersY(y, size / 14.0f))), size, colour);
}

void TagInit() {
    g_on = Hook(kFillRect, reinterpret_cast<void*>(&HookRect), reinterpret_cast<void**>(&g_rect));
    if (!g_on) Log("tag: OFF: no IN MENU over the other player");
}

void TagOpen(bool open) {
    g_open = g_on && open;
    g_frames = g_open ? (std::min)(g_frames + 1, 1000) : 0;
}

// The game has just drawn them.
void TagSeen(std::uintptr_t actor, const Matrix* joints, int count) {
    if (!g_open || !count) return;
    std::memcpy(g_head, reinterpret_cast<const void*>(actor + kPos), sizeof g_head);
    g_head[1] = TagTop(g_head, count, [joints](int i) { return &joints[i].m[3][0]; }) - 28;
    g_seenAt = GetTickCount();
}

// By the camera of the picture, as the game's own test for what is in it does (exe+0x27EC60). What a drawing was made with
// won't do: everybody is drawn a second time for their shadow, seen from far above.
static bool Where(float* x, float* y, float* deep) {
    float view[4][4], lens[4][4], through[4][4] = {};
    std::memcpy(view, reinterpret_cast<const void*>(Exe() + kCameraView), sizeof view);
    std::memcpy(lens, reinterpret_cast<const void*>(Exe() + kCameraLens), sizeof lens);
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            for (int k = 0; k < 4; ++k) through[i][j] += view[i][k] * lens[k][j];
    return TagWhere(through, g_head, x, y, deep);
}

void TagDraw() {
    if (!g_open || g_frames < kSettleFrames || Read<std::uint32_t>(Exe() + kMenuOpen)) return;
    const std::uint32_t age = GetTickCount() - g_seenAt, light = Read<std::uint32_t>(Exe() + kFadeLevel);
    float x = 0, y = 0, deep = 0;
    const bool there = Where(&x, &y, &deep);
    if (g_frames == kSettleFrames + 30) Log("tag: their menu is open: %.0f %.0f in the picture, %.0f away, drawn %u ms ago, light %X", x, y, deep, age, light);
    if (!there || age > 100 || light < 0x80) return;
    const float size = (std::min)(1.0f, (g_frames - kSettleFrames + 1) / kPopFrames) * std::clamp(kNear * 1.6f / (std::max)(deep, 1.0f), 0.55f, 1.0f);
    if (deep > kFar || x < -40 || x > 552 || y < -10 || y > 478) return;
    const float wide = static_cast<float>((std::max)(Read<std::int32_t>(Exe() + kPictureWide), 1)), high = static_cast<float>((std::max)(Read<std::int32_t>(Exe() + kPictureHigh), 1));
    const TagSign sign {std::round(x), std::round(y), size, high / 448 / (wide / 512), (std::max)(448 / high, 0.4f)};
    sign.Draw("IN MENU", Fill);
}

}  // namespace kh1coop
