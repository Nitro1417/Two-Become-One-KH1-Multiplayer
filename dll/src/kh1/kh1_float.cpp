// The floating of the Game Over screen for somebody knocked out. KH1 keeps that motion in a small file of its own (one clip of
// 300 frames for each of his bodies, legs and tail: two motion sets in an event file); its number in Sora's own set, 0xC8, is an attack stance. So the file is loaded
// into memory of ours, once, and a character gets a copy of its list of motions with this one more at the end, under a number
// no set of the game uses. Everything else in the list stays as it was, so the copy can stay until the room closes.
#include <windows.h>

#include <algorithm>
#include <cstring>

#include "kh1.hpp"

namespace kh1coop {
namespace {

using namespace game;

using LoadedFn = void(__fastcall*)(std::uint32_t, std::uint64_t, std::uintptr_t);

constexpr const char* kFile = "ex00_o011.evm";
constexpr std::uint32_t kFileMax = 0x8000, kList = 0xC0, kRetryMs = 5000;       // of a set: its list
constexpr std::uint32_t kSets[] = {0x10, 0x4040}, kClipEnds[] = {0x3A80, 0x2900};  // in the file: legs, tail
constexpr std::uint32_t kSlotsSize = 4 * kMotionSlots, kListMax = 0x400;  // numbers in our list
constexpr std::uint32_t kNone = 0xFFF, kGoesOn = 0x2000;                  // of a slot: no motion; it repeats

std::uintptr_t g_file = 0;
std::uint32_t g_askedAt = 0, g_clips[2] = {};  // their handles; 0 = not there
int g_tries = 0;

void __fastcall OnLoaded(std::uint32_t size, std::uint64_t, std::uintptr_t at) {
    if (at != g_file || g_clips[0] || size < kSets[1] + kClipEnds[1] || size > kFileMax) return;
    bool known = !std::memcmp(reinterpret_cast<const void*>(at), "EVM", 4);
    for (int i = 0; i < 2; ++i) {
        const std::uintptr_t set = at + kSets[i];
        known = known && Read<std::uint32_t>(at + 8 + 4 * i) == kSets[i] && Read<std::uint32_t>(set) == 3 && Read<std::uint32_t>(set + 4) == 0x80 &&
                Read<std::uint32_t>(set + 8) == kClipEnds[i];
    }
    if (!known) return Log("float: %s isn't the file we know: they lie down", kFile);
    for (int i = 0; i < 2; ++i) {
        Call<void(__fastcall*)(std::uintptr_t)>(kRelocate)(at + kSets[i] + 0x80);
        g_clips[i] = Read<std::uint32_t>(at + kSets[i] + kList);
    }
    Log("float: the motion of the Game Over screen is there");
}

std::uintptr_t FromHandle(std::uint32_t h) { return h ? Call<std::uintptr_t(__fastcall*)(std::uint32_t)>(kFromHandle)(h) : 0; }

}  // namespace

// Not before our Sora has stood in a room for a moment: at the start the game has no loader yet (it closed, 2026-12-31), and a
// room that closes takes what is on its way with it.
void FloatFrame(const Pose& mine, std::uint32_t nowMs) {
    static std::uint32_t since = 0;
    if (!mine.field || !since) since = mine.field ? nowMs | 1 : 0;
    if (!since || nowMs - since < 1500 || g_clips[0] || !PartnerSpace() || g_tries >= 5 || (g_askedAt && nowMs - g_askedAt < kRetryMs)) return;
    g_file = PartnerSpace() + 0x20000;
    g_askedAt = nowMs, ++g_tries;
    Call<std::uint32_t(__fastcall*)(const char*, std::uintptr_t, LoadedFn, std::uint32_t)>(kQueueLoad)(kFile, g_file, OnLoaded, 0);
}

bool HasMotion(std::uintptr_t actor, std::uint32_t motion) {
    const std::uintptr_t slots = FromHandle(Read<std::uint32_t>(actor + kMotionTables + 8));
    return slots && (Read<std::uint32_t>(slots + 4 * motion) & 0xFFF) != kNone;
}

bool CanFloat(std::uintptr_t actor, bool ours) {
    const std::uint32_t clip = g_clips[Read<std::int32_t>(Exe() + kWorld) == kAtlantica];
    if (!clip) return false;
    GrabEnds(actor);
    const std::uintptr_t to = PartnerSpace() + (ours ? 0x28000 : 0x2A000), slots = to + 4 * kListMax;
    const auto handle = Call<std::uint32_t(__fastcall*)(std::uintptr_t)>;
    const std::uint32_t mine[2] = {handle(kHandleOf)(to), handle(kHandleOf)(slots)};
    const std::uintptr_t tables = actor + kMotionTables + 4;  // the list, then the slots
    if (!std::memcmp(reinterpret_cast<const void*>(tables), mine, sizeof(mine))) return true;
    const std::uintptr_t list = FromHandle(Read<std::uint32_t>(tables)), old = FromHandle(Read<std::uint32_t>(tables + 4));
    if (!list || !old || Read<std::uint32_t>(old + 4 * kFloats) % 0x1000 != kNone) return false;
    std::uint32_t most = 0;
    for (int i = 0; i < kMotionSlots; ++i)
        if (const std::uint32_t n = Read<std::uint32_t>(old + 4 * i) & 0xFFF; n != kNone) most = std::max(most, n);
    const std::uint32_t last = most + 4;  // one number can stand for up to three motions in a row
    if (last >= kListMax) return false;
    std::memcpy(reinterpret_cast<void*>(to), reinterpret_cast<const void*>(list), 4 * last);
    std::memcpy(reinterpret_cast<void*>(slots), reinterpret_cast<const void*>(old), kSlotsSize);
    Write<std::uint32_t>(to + 4 * last, clip);
    Write<std::uint32_t>(slots + 4 * kFloats, kGoesOn | last);
    std::memcpy(reinterpret_cast<void*>(tables), mine, sizeof(mine));
    return true;
}

}  // namespace kh1coop
