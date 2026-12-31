// "Buy 4 Partner": after an item is chosen the shop asks who it is for: Sora, Donald, Goofy, Stock, Cancel. While the other
// player is here their name stands behind Stock. We pay, they get it. For the game's own code it is a purchase for Stock:
// its checks, its price and its sounds; what it put into our bag is taken out again and sent.
#include <windows.h>
#include <intrin.h>

#include <algorithm>
#include <cstring>

#include "kh1.hpp"
#include "kh1_drops.hpp"
#include "kh1_fight.hpp"

namespace kh1coop {
namespace {

using namespace game;

using AppendFn = std::uintptr_t(__fastcall*)(std::uint8_t*, const std::uint8_t*);
using ChosenFn = std::uintptr_t(__fastcall*)(std::uintptr_t, std::uintptr_t, std::uintptr_t, std::uintptr_t);
using OpenBoxFn = std::uintptr_t(__fastcall*)(std::uintptr_t, std::uintptr_t, std::uint8_t);
using BuyFn = int(__fastcall*)();
AppendFn g_append = nullptr;
ChosenFn g_chosen = nullptr;
BuyFn g_buy = nullptr;
OpenBoxFn g_openBox = nullptr;
bool g_offered = false, g_gift = false;

// The game makes the box as high as its lines need, and has set their number just before.
std::uintptr_t __fastcall HookOpenBox(std::uintptr_t box, std::uintptr_t fill, std::uint8_t opens) {
    if (box == Exe() + kShopBox && fill == Exe() + kShopFill && LinkNewest()) Write(box + kBoxLines, Read<float>(box + kBoxLines) + 1.0f);
    return g_openBox(box, fill, opens);
}

std::uintptr_t __fastcall HookAppend(std::uint8_t* text, const std::uint8_t* more) {
    const std::uintptr_t from = reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - Exe();
    if (const auto name = Read<std::uint32_t>(Exe() + kTexts + 4 * kFirstNameText); from == kAfterSora && name && LinkNewest()) {
        std::uint8_t me[64];  // "Sora" is who you play
        if (WithName(more, Call<const std::uint8_t*(__fastcall*)(std::uint32_t)>(kFromHandle)(name), me, sizeof(me))) return g_append(text, me);
    }
    const std::uintptr_t r = g_append(text, more);
    if (from != kAfterStock) return r;
    const Pose* peer = LinkNewest();
    g_offered = peer != nullptr;
    if (!peer) return r;
    static constexpr const char* kNames[] = {"Sora", "Riku", "Kairi"};
    std::uint8_t name[16], ours[64];
    GameText(kNames[std::min<int>(peer->character, 2)], name, sizeof(name));
    if (!WithName(more, name, ours, sizeof(ours))) return g_offered = false, r;
    g_append(text, ours);
    Write(Exe() + kShopChoices, Read<std::int32_t>(Exe() + kShopChoices) + 1);
    return r;
}

std::uintptr_t __fastcall HookChosen(std::uintptr_t a, std::uintptr_t b, std::uintptr_t c, std::uintptr_t d) {
    if (g_offered) {
        const ShopChoice s = AsWithoutUs(Read<std::int32_t>(Exe() + kShopChosen), Read<std::int32_t>(Exe() + kShopChoices));
        Write(Exe() + kShopChosen, s.chosen), Write(Exe() + kShopChoices, s.choices);
        g_gift = s.gift && LinkNewest();
        g_offered = false;
    }
    const std::uintptr_t r = g_chosen(a, b, c, d);
    g_gift = false;
    return r;
}

int __fastcall HookBuy() {
    if (!g_gift) return g_buy();
    g_gift = false;
    const auto list = Read<std::uintptr_t>(Exe() + kShopItems);
    const int item = list ? Read<std::int32_t>(list + 4 * static_cast<std::uintptr_t>(Read<std::int32_t>(Exe() + kShopRow))) : 0;
    if (item <= 0 || item > kLastItem) return g_buy();
    // How many we have of it ourselves has no say in it. One, not none: a first one of some things counts for a trophy.
    const std::uintptr_t bag = Read<std::uintptr_t>(Exe() + kCharacters) + kBag + item;
    const auto ours = Read<std::uint8_t>(bag);
    Write<std::uint8_t>(bag, 1);
    const int r = g_buy();
    const int n = Read<std::uint8_t>(bag) - 1;
    Write(bag, ours);
    if (r <= 0 || n <= 0) return r;
    const Bought b {static_cast<std::uint8_t>(item), static_cast<std::uint8_t>(n), 0};
    FightTell(kBought, &b, sizeof(b));
    Log("shop: item 0x%X x%d bought for the other player", item, n);
    return r;
}

}  // namespace

void ShopInit() {
    if (!Hook(kOpenBox, reinterpret_cast<void*>(&HookOpenBox), reinterpret_cast<void**>(&g_openBox)) ||
        !Hook(kAppendText, reinterpret_cast<void*>(&HookAppend), reinterpret_cast<void**>(&g_append)) ||
        !Hook(kShopChosenFor, reinterpret_cast<void*>(&HookChosen), reinterpret_cast<void**>(&g_chosen)) ||
        !Hook(kShopBuy, reinterpret_cast<void*>(&HookBuy), reinterpret_cast<void**>(&g_buy)))
        Log("shop: nothing can be bought for the other player");
}

}  // namespace kh1coop
