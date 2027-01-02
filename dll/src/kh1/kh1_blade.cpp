// Which Keyblade the other player holds. The game has a file for each (`xw_ex_5010.wpn` and on): a mesh that hangs on Sora's own
// joints, so theirs can be drawn on the shown player the way ours is (kh1_partner.cpp, Hold). The mesh is used, and the
// trail it leaves in the air (TrailFrame). Loaded into memory of ours, anew in every room, as its textures go with the room.
#include <cstdio>
#include <cstring>

#include "kh1.hpp"
#include "kh1_game.hpp"

namespace kh1coop {
using namespace game;

namespace {
constexpr std::uint32_t kMostBytes = 0x80000, kAgainMs = 5000;
constexpr int kTriesMost = 3;
constexpr std::uint32_t kMeshMagic = 0x564E454D;  // "MENV"

struct Theirs {
    std::uintptr_t file = 0, effects = 0;
    std::uint8_t which = 0;     // the one asked for
    std::uint32_t room = ~0u, askedAt = 0;
    bool asked = false, came = false;
    int tries = 0;
} g_theirs;

using LoadedFn = void(__fastcall*)(std::uint32_t, std::uint64_t, std::uintptr_t);
using QueueLoadFn = std::uint32_t(__fastcall*)(const char*, std::uintptr_t, LoadedFn, std::uint32_t);

void __fastcall OnBlade(std::uint32_t size, std::uint64_t, std::uintptr_t at) {
    if (at != g_theirs.file || !g_theirs.asked || g_theirs.came || !size) return;
    const std::uint32_t mesh = Read<std::uint32_t>(at + 8), end = Read<std::uint32_t>(at + 12);
    if (size > kMostBytes || mesh < 0x10 || end > size + 0x7F || mesh + 0x40 > end || Read<std::uint32_t>(at + mesh) != kMeshMagic) {
        g_theirs.tries = kTriesMost;
        return Log("blade: Keyblade %u isn't a file we know: ours is shown", g_theirs.which);
    }
    Call<void(__fastcall*)(std::uintptr_t)>(kRelocate)(at + mesh);
    const std::uint32_t effects = Read<std::uint32_t>(at + 4);
    g_theirs.effects = effects >= 0x10 && effects + 0x20 <= mesh && Read<std::uint32_t>(at + effects) == 0x82 && Read<std::uint32_t>(at + effects + 16) < mesh - effects ? at + effects : 0;
    if (g_theirs.effects) Call<void(__fastcall*)(std::uintptr_t)>(kFixModelA)(g_theirs.effects);
    g_theirs.came = true;
    Log("blade: they hold Keyblade %u", g_theirs.which);
}

// The HD textures of a weapon come after it. The game's step for that (exe+0x287360) only knows its own three places for weapons and
// goes through a null pointer for any other.
using TexturesFn = std::uint64_t(__fastcall*)(std::uintptr_t);
TexturesFn g_textures = nullptr;
std::uint64_t __fastcall HookTextures(std::uintptr_t load) {
    const std::uintptr_t file = Read<std::uintptr_t>(load + kLoadTo);
    if (!g_theirs.file || file != g_theirs.file) return g_textures(load);
    if (g_theirs.came) Call<void(__fastcall*)(std::uintptr_t)>(kMeshTextures)(file + Read<std::uint32_t>(file + 8));
    return 0;
}
}  // namespace

bool BladeInit() { return Hook(kBladeTextures, reinterpret_cast<void*>(&HookTextures), reinterpret_cast<void**>(&g_textures)); }

std::uint8_t BladeOurs() {
    const std::uintptr_t characters = Read<std::uintptr_t>(Exe() + kCharacters), items = Read<std::uintptr_t>(Exe() + kItems);
    const int item = characters ? Read<std::uint8_t>(characters + kWeaponWorn) : 0;
    if (!item || !items) return 0;
    const int which = Read<std::int16_t>(items + (item - 1) * kItemSize + kItemWeapon);
    return which > 0 && which <= kKeyblades ? static_cast<std::uint8_t>(which) : 0;
}

void BladeFrame(std::uint8_t which, std::uint32_t room, std::uint32_t nowMs) {
    if (!g_theirs.file) g_theirs.file = PartnerSpace() ? PartnerSpace() - 0x100000 + 0x640000 : 0;
    if (which != g_theirs.which || room != g_theirs.room) {
        // The last one may still be on its way into the same memory.
        if (g_theirs.asked && !g_theirs.came && nowMs - g_theirs.askedAt < kAgainMs) return;
        g_theirs.which = which, g_theirs.room = room;
        TrailEnd();  // it is made out of the file that goes
        g_theirs.effects = 0, g_theirs.asked = g_theirs.came = false, g_theirs.tries = 0;
    }
    if (!g_theirs.file || !which || which > kKeyblades || which == BladeOurs() || g_theirs.came || g_theirs.tries >= kTriesMost) return;
    if (g_theirs.asked && nowMs - g_theirs.askedAt < kAgainMs) return;
    const auto* name = reinterpret_cast<const char*>(Exe() + kBladeNames + (which - 1) * kBladeNameSize);
    if (strnlen(name, 32) >= 32 || std::strncmp(name, "xw_", 3)) return void(g_theirs.tries = kTriesMost);
    char file[40];
    std::snprintf(file, sizeof(file), "%s.wpn", name);
    g_theirs.asked = true, g_theirs.askedAt = nowMs, ++g_theirs.tries;
    Call<QueueLoadFn>(kQueueLoad)(file, g_theirs.file, OnBlade, 0);
}

std::uintptr_t BladeTheirs() {
    if (!g_theirs.came) return 0;
    const std::uint32_t mesh = Read<std::uint32_t>(g_theirs.file + 8);
    return Call<std::uintptr_t(__fastcall*)(std::uint32_t)>(kFromHandle)(Read<std::uint32_t>(g_theirs.file + mesh + 0x20));
}

// What their Keyblade leaves in the air: out of its own file, or out of ours if it is the same one. 0 = not there.
std::uintptr_t BladeEffects() {
    if (g_theirs.came) return g_theirs.effects;
    const std::uintptr_t sora = Read<std::uintptr_t>(Exe() + kSoraActor);
    const std::uint32_t fighter = sora && g_theirs.which == BladeOurs() ? Read<std::uint32_t>(sora + kFighterOf) : 0;
    return fighter ? Read<std::uintptr_t>(Call<std::uintptr_t(__fastcall*)(std::uint32_t)>(kFromHandle)(fighter) + kFighterWeapon) : 0;
}

}  // namespace kh1coop
