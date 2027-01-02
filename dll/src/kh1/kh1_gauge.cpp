// The other player's face and HP beside Donald's and Goofy's. The game has a fifth gauge it hardly uses: while they
// are in the room, that one is a copy of a party gauge that is about them. The game draws it like the others.
#include <windows.h>

#include <cstring>

#include "kh1.hpp"

namespace kh1coop {
namespace {

using namespace game;

using PlaceFn = void(__fastcall*)(std::uintptr_t, int*, int*);
using GaugeForFn = std::uintptr_t(__fastcall*)(int, std::uintptr_t);

constexpr int kOurs = 4, kLike = 1;

PlaceFn g_place = nullptr;
GaugeForFn g_gaugeFor = nullptr;
bool g_on = false, g_up = false;
int g_move[2] = {-72, 0};  // from the first of the party's
std::uint8_t g_before[kGaugeSize];

std::uintptr_t Gauge(int i) { return Exe() + kGauges + static_cast<std::uintptr_t>(i) * kGaugeSize; }

void GiveBack() {
    if (!g_up) return;
    g_up = false;
    Write<std::uint32_t>(Exe() + kGaugeOn + 4 * kOurs, 0);
    std::memcpy(reinterpret_cast<void*>(Gauge(kOurs)), g_before, kGaugeSize);
}

void __fastcall HookPlace(std::uintptr_t gauge, int* from, int* at) {
    g_place(gauge, from, at);
    if (g_up && gauge == Gauge(kOurs)) at[0] += g_move[0], at[1] += g_move[1];
}

std::uintptr_t __fastcall HookGaugeFor(int which, std::uintptr_t actor) {
    if (which == kOurs) GiveBack();  // the game wants it for itself
    return g_gaugeFor(which, actor);
}

void Borrow(std::uintptr_t them) {
    const std::uintptr_t ours = Gauge(kOurs), like = Gauge(kLike);
    std::memcpy(g_before, reinterpret_cast<const void*>(ours), kGaugeSize);
    std::memcpy(reinterpret_cast<void*>(ours), reinterpret_cast<const void*>(like), kGaugeSize);
    for (int i = 0; i < kGaugeSize; i += 8) {  // what points into itself
        const auto to = Read<std::uintptr_t>(ours + i);
        if (to >= like && to < like + kGaugeSize) Write(ours + i, to - like + ours);
    }
    g_gaugeFor(kOurs, them);
    Write<std::uint32_t>(ours, kLike);
    g_up = true;
}

// The game fades its own gauges out and in (win poses between two rounds): ours along with them.
void Fade() {
    const std::uintptr_t ours = Gauge(kOurs), like = Gauge(Read<std::uint32_t>(Exe() + kGaugeOn + 4 * kLike) ? kLike : 0);
    const float light = Read<float>(like + kGaugeLight), fade = Read<float>(like + kGaugeFade);
    if (light >= 1 && !fade && Read<float>(ours + kGaugeFade) > 0) return;  // it has just come and fades in by itself
    Write<float>(ours + kGaugeLight, light);
    Write<float>(ours + kGaugeFade, fade);
}

}  // namespace

void GaugeInit() {
    g_on = Hook(kGaugePlace, reinterpret_cast<void*>(&HookPlace), reinterpret_cast<void**>(&g_place)) &&
           Hook(kGaugeFor, reinterpret_cast<void*>(&HookGaugeFor), reinterpret_cast<void**>(&g_gaugeFor));
    if (!g_on) Log("gauge: OFF: the other player's HP aren't shown");
}

bool GaugeAlarm() { return g_up && Read<std::int32_t>(Gauge(kOurs) + kGaugeAlarm) != 0; }

// A room's script had hidden the party's, and the scene that shows them again was over before we came.
void GaugesBack() {
    for (int i = kLike; i <= 2; ++i)
        if (Read<std::uint32_t>(Exe() + kGaugeOn + 4 * i) && Read<float>(Gauge(i) + kGaugeLight) <= 0 && !Read<float>(Gauge(i) + kGaugeFade))
            Write<float>(Gauge(i) + kGaugeFade, 0.05f);
}

void GaugeFrame(const Pose& mine) {
    if (!g_on) return;
    const std::uintptr_t them = PartnerImage(mine);
    if (g_up && (!them || Read<std::uintptr_t>(Gauge(kOurs) + kGaugeActor) != them || !Read<std::uint32_t>(Exe() + kGaugeOn + 4 * kOurs))) GiveBack();
    if (g_up) Fade();
    if (!them || g_up || !LinkNewest()) return;
    if (!Read<std::uint32_t>(Exe() + kGaugeOn) || Read<std::uint32_t>(Exe() + kGaugeOn + 4 * kOurs)) return;  // no gauges now, or taken
    Borrow(them);
}

}  // namespace kh1coop
