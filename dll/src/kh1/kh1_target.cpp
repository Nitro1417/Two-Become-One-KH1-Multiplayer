// The other player in the PARTY list one chooses from for Cure and items, and in what an item for everybody does. From there on
// the game treats them like Donald: what it adds to their character's HP and MP goes to them (FightFrame).
#include <windows.h>

#include <cstring>

#include "kh1.hpp"

namespace kh1coop {
namespace {

using namespace game;

using FillFn = void(__fastcall*)();
using DrawNameFn = void(__fastcall*)(std::int64_t, int, int, std::uint8_t);
using UseItemFn = std::uint32_t(__fastcall*)(std::uint32_t, std::uint32_t);
using WhoFn = std::uintptr_t(__fastcall*)(std::uint32_t);
using HandleOfFn = std::uint32_t(__fastcall*)(std::uintptr_t);
using ItemFn = std::uintptr_t(__fastcall*)(std::uint32_t);

constexpr int kMembers = 10, kRoomFor = 4;

FillFn g_fill = nullptr;
DrawNameFn g_drawName = nullptr;
UseItemFn g_useItem = nullptr;
int g_member = 0;  // whose name ours takes the place of: somebody who isn't in the party; 0 = we are not in the list
bool g_forAll = false;

// Each frame the game writes the list anew.
void __fastcall HookFill() {
    g_fill();
    g_member = 0;
    const std::uintptr_t them = PartnerActor(), exe = Exe();
    const auto count = Read<std::int32_t>(exe + kPartyMenu + kMenuCount);
    if (!them) {  // gone while their name was chosen
        if (count > 0 && Read<std::int32_t>(exe + kPartyMenu + kMenuRow) >= count) Write(exe + kPartyMenu + kMenuRow, count - 1);
        return;
    }
    if (count < 1 || count >= kRoomFor) return;
    const auto saved = Read<std::uintptr_t>(exe + kCharacters);
    for (int who = kMembers - 1; who > 0 && !g_member; --who)
        if (!std::memchr(reinterpret_cast<const void*>(saved + 0x48E), who, 3)) g_member = who;
    Write(exe + kPartyMenuWho + 8 * count, them);
    Write(exe + kPartyMenu + kMenuCommands + count, static_cast<std::uint8_t>(kFirstName + g_member));
    Write<std::int32_t>(exe + kPartyMenu + kMenuCount, count + 1);
}

void __fastcall HookDrawName(std::int64_t command, int x, int y, std::uint8_t light) {
    if (!g_member || static_cast<int>(command) != kFirstName + g_member) return g_drawName(command, x, y, light);
    static constexpr const char* kNames[] = {"Sora", "Riku", "Kairi"};
    const std::uintptr_t text = PartnerSpace() + 0x9000;
    if (const Pose* peer = LinkNewest()) GameText(kNames[peer->character], reinterpret_cast<std::uint8_t*>(text), 16);
    const std::uintptr_t at = Exe() + kTexts + 4 * (kFirstNameText + g_member);
    const auto theirs = Read<std::uint32_t>(at);
    Write(at, Call<HandleOfFn>(kHandleOf)(text));
    g_drawName(command, x, y, light);
    Write(at, theirs);
}

std::uint32_t __fastcall HookUseItem(std::uint32_t item, std::uint32_t who) {
    const std::uintptr_t sora = Read<std::uintptr_t>(Exe() + kSoraActor), them = PartnerActor();
    const std::uintptr_t what = Call<ItemFn>(kItem)(item);
    if (!sora || !them || !what || !(Read<std::uint16_t>(what + kItemFlags) & kItemForAll) || Call<WhoFn>(kWho)(who) != sora) return g_useItem(item, who);
    g_forAll = true;
    const std::uint32_t did = g_useItem(item, who) | g_useItem(item, Read<std::uint32_t>(them + kId));
    g_forAll = false;
    return did;
}

}  // namespace

bool ItemForAll() { return g_forAll; }

// "Sora" in the menus is who you play: the party's name in the game's texts, and the label among the menus' words. The sentences
// are done as they are asked for (HookText in kh1_config.cpp). The game's own are put back if co-op goes off.
void OwnLabel(const std::uint8_t* name) {
    static std::uint16_t games = 0;
    const std::uintptr_t numbers = Read<std::uintptr_t>(Exe() + kMenuWordsAt), letters = Read<std::uintptr_t>(Exe() + kWordLetters);
    const std::uintptr_t file = Exe() + kMenuWords, end = Exe() + kMenuWordsEnd;
    if (numbers <= file || numbers >= end || letters <= file || letters >= end) return;  // not read yet
    const std::uintptr_t at = numbers + 2 * (kSoraWord - 1);
    const auto size = Read<std::uint32_t>(file + 0x1C);  // ours goes behind the last of theirs
    const auto is = Read<std::uint16_t>(at);
    if (!name) {
        if (games && is == size) Write(at, games);
        return;
    }
    if (is == size || size > 0xFFFF || letters + size + 32 > end) return;
    static constexpr std::uint8_t kSora[] = {0x3D, 0x53, 0x56, 0x45, 0};
    if (std::memcmp(reinterpret_cast<const void*>(letters + is), kSora, sizeof(kSora))) return;  // another language's?
    games = is;
    std::memcpy(reinterpret_cast<void*>(letters + size), name, 16);
    Write(at, static_cast<std::uint16_t>(size));
}

void OwnName(Character mine) {
    static std::uint32_t games = 0, ours = 0;
    if (!PartnerSpace()) return;
    const std::uintptr_t at = Exe() + kTexts + 4 * kFirstNameText, text = PartnerSpace() + 0x9080;
    const auto is = Read<std::uint32_t>(at);
    if (mine == Character::kSora || !CoopOn()) {
        if (ours && is == ours) Write(at, games);
        return OwnLabel(nullptr);
    }
    GameText(mine == Character::kRiku ? "Riku" : "Kairi", reinterpret_cast<std::uint8_t*>(text), 16);
    OwnLabel(reinterpret_cast<const std::uint8_t*>(text));
    if (!is || (ours && is == ours)) return;
    games = is;
    Write(at, ours = Call<HandleOfFn>(kHandleOf)(text));
}

void TargetInit() {
    if (!Hook(kFillMenu, reinterpret_cast<void*>(&HookFill), reinterpret_cast<void**>(&g_fill)) ||
        !Hook(kDrawCommand, reinterpret_cast<void*>(&HookDrawName), reinterpret_cast<void**>(&g_drawName)) ||
        !Hook(kUseItem, reinterpret_cast<void*>(&HookUseItem), reinterpret_cast<void**>(&g_useItem)))
        Log("target: OFF: the other player may be missing in the PARTY list");
}

}  // namespace kh1coop
