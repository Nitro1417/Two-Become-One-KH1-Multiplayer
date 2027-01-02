// The other player's own sheet, as the game keeps it for each of the party: level, EXP, what they wear, items, abilities.
#pragma once
#include <cstdint>
#include <cstring>

#include "kh1_proto.hpp"

namespace kh1coop {

constexpr int kSheetSize = 0x74, kSheetWho = 10, kSheetPaths = 3;  // paths: which of the sword, the shield and the staff they chose

#pragma pack(push, 1)
struct SheetPacket {
    std::uint32_t magic;
    std::uint16_t version;
    std::uint8_t path;
    std::uint8_t who;  // 0 = the other player; else one of their party, by the game's number (host > friend)
    std::uint8_t sheet[kSheetSize];
};
#pragma pack(pop)

// What a sheet from outside may hold: the menu counts by these.
inline bool GoodSheet(const SheetPacket& p) {
    std::uint32_t exp;
    std::memcpy(&exp, p.sheet + 0x40, sizeof(exp));
    return p.magic == kSheetMagic && p.version == kVersion && p.path < kSheetPaths && p.who < kSheetWho && p.sheet[4] >= 1 && p.sheet[4] <= 100 &&
           exp <= 999999 && p.sheet[0x1C] <= 8 && p.sheet[0x25] <= 8;
}

// Where somebody more goes in the party's list (0xFF = nobody): behind the last; in the row of boxes, which has room for
// four, instead of whoever waits outside.
inline int PlaceFor(int count, bool boxes) { return boxes && count > 3 ? 3 : count; }
// A character who isn't in the party, whose sheet can be lent. Never Sora.
inline int WhoToLend(const std::uint8_t* party, int count) {
    for (int who = 9; who > 0; --who)
        if (!std::memchr(party, who, static_cast<std::size_t>(count))) return who;
    return 0;
}

}  // namespace kh1coop
