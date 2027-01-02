// Donald's and Goofy's gear, one set for both players: what kh1_gear.hpp decides, read from and written to the game.
#include "kh1_late.hpp"  // before windows.h, which has words of its own for some of its names

#include <windows.h>

#include <cstring>

#include "kh1.hpp"
#include "kh1_game.hpp"
#include "kh1_gear.hpp"

namespace kh1coop {
using namespace game;

namespace {
constexpr std::uint32_t kEveryMs = 500, kSettledMs = 300, kSilentMs = 5000, kWeaponMs = 3000;

GearShare g_share;
std::uint32_t g_heardMs = 0, g_saidMs = 0, g_freeSince = 0, g_weaponMs = 0;
bool g_menuDone = false;
volatile bool g_wearing = false;  // the game is loading a weapon for one of them: one at a time
std::uint8_t g_toWear[kKits] = {};

std::uintptr_t Character(int who) { return Read<std::uintptr_t>(Exe() + kCharacters) + who * kCharacterSize; }
const std::uint8_t* Item(int item) {
    const std::uintptr_t items = Read<std::uintptr_t>(Exe() + kItems);
    return item && items ? reinterpret_cast<const std::uint8_t*>(items + (item - 1) * kItemSize) : nullptr;
}
int KindOf(int item) {
    const std::uint8_t* i = Item(item);
    return i ? i[kItemKind] : 0;
}

Kits Worn() {
    Kits kits {};
    for (int k = 0; k < kKits; ++k) {
        const std::uintptr_t c = Character(k + 1);
        kits[k].weapon = Read<std::uint8_t>(c + kWeaponWorn);
        kits[k].slots = Read<std::uint8_t>(c + kWornSlots);
        std::memcpy(kits[k].worn, reinterpret_cast<const void*>(c + kWornSlots + 1), sizeof(kits[k].worn));
        std::memcpy(kits[k].abilities, reinterpret_cast<const void*>(c + kAbilities), sizeof(kits[k].abilities));
    }
    return kits;
}

// Whoever of the party that is, in the room.
std::uintptr_t Here(int who) {
    for (int k = 1; k <= 2; ++k) {
        const auto a = Read<std::uintptr_t>(Exe() + kSoraActor + 8 * k);
        const std::uintptr_t record = a ? Call<std::uintptr_t(__fastcall*)(std::uint32_t)>(kFromHandle)(Read<std::uint32_t>(a + kCharacter)) : 0;
        if (record && Read<std::uint16_t>(record + kRecChar) == who) return a;
    }
    return 0;
}

void __fastcall Wearing() { g_wearing = false; }

void PutOn(const Kits& now, const Kits& want) {
    for (int k = 0; k < kKits; ++k) {
        if (Same(now[k], want[k])) continue;
        const std::uintptr_t c = Character(k + 1), actor = Here(k + 1);
        std::memcpy(reinterpret_cast<void*>(c + kWornSlots + 1), want[k].worn, sizeof(want[k].worn));
        std::memcpy(reinterpret_cast<void*>(c + kAbilities), want[k].abilities, sizeof(want[k].abilities));
        if (now[k].weapon != want[k].weapon) {
            Write<std::uint8_t>(c + kWeaponWorn, want[k].weapon);
            if (actor) g_toWear[k] = want[k].weapon;
        }
        if (actor) Call<void(__fastcall*)(std::uintptr_t)>(kRefreshNumbers)(actor);
        Log("gear: %d wears what the other player gave them: weapon %u, %u %u %u", k + 1, want[k].weapon, want[k].worn[0], want[k].worn[1], want[k].worn[2]);
    }
}

// The weapon in their hand, the way the game's own menu changes it when it closes.
void WearNext(std::uint32_t nowMs) {
    if (g_wearing && nowMs - g_weaponMs < kWeaponMs) return;
    for (int k = 0; k < kKits; ++k) {
        const std::uint8_t item = g_toWear[k];
        if (!item) continue;
        g_toWear[k] = 0;
        if (!Here(k + 1)) continue;
        g_wearing = true, g_weaponMs = nowMs;
        Call<void(__fastcall*)(std::uint32_t, void(__fastcall*)())>(kWearWeapon)(item, &Wearing);
        return;
    }
}
}  // namespace

bool GearHeard(const void* data, int len) {
    GearPacket p;
    if (len < 4 || std::memcmp(data, &kGearMagic, 4) != 0) return false;
    if (len != sizeof(p)) return true;
    std::memcpy(&p, data, sizeof(p));
    if (p.version != kVersion || (p.host != 0) == LinkHost()) return true;
    g_share.Heard(p), g_heardMs = GetTickCount();
    return true;
}

void GearFrame(const Pose& mine, std::uint32_t nowMs) {
    static const bool started = (g_share.StartAt(GetTickCount()), true);
    (void)started;
    if (!LinkNewest() || GetTickCount() - g_heardMs > kSilentMs) {
        // The host talks first, or nobody would.
        if (!LinkHost() || !LinkNewest()) return g_share.Forget(), void(g_menuDone = false);
    }
    const bool menu = Read<std::uint32_t>(Exe() + kMenuOpen) != 0;
    if (menu) g_menuDone = true;
    if (!mine.field || menu || InScene()) g_freeSince = nowMs;
    if (mine.field && !menu && nowMs - g_freeSince >= kSettledMs && Read<std::uintptr_t>(Exe() + kCharacters)) {
        const Kits now = Worn();
        Kits want;
        if (!g_wearing && g_share.Step(LinkHost(), now, g_menuDone, KindOf, &want)) PutOn(now, want);
        g_menuDone = false;
        const auto sora = Read<std::uintptr_t>(Exe() + kSoraActor);
        if (sora && !g_wearing && MissedKeyblade(Read<std::uint8_t>(Read<std::uintptr_t>(Exe() + kCharacters) + kWeaponWorn), Read<std::uint8_t>(Exe() + kTownStep))) {
            g_wearing = true, g_weaponMs = nowMs;
            Call<void(__fastcall*)(std::uint32_t, void(__fastcall*)())>(kWearWeapon)(kKingdomKey, &Wearing);
            Call<void(__fastcall*)(std::uintptr_t)>(kRefreshNumbers)(sora);
            Log("gear: the Keyblade, which the story gave before we joined it");
        }
        WearNext(nowMs);
    }
    if (!g_share.Has() || nowMs - g_saidMs < kEveryMs) return;
    g_saidMs = nowMs;
    const GearPacket p = g_share.Say(LinkHost());
    LinkSend(&p, sizeof(p));
}

}  // namespace kh1coop
