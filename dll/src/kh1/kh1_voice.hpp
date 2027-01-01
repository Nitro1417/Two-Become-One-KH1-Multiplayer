// Which of his own battle lines Riku says where the game has Sora say one. Pure logic: tests/kh1_story_test.cpp.
#pragma once
#include <cstdint>

namespace kh1coop {

constexpr int kSoraLines = 48;   // of voice/<world>_sora.vsb
constexpr int kRikuLines = 20;   // of xa_ex_1560.mdls: 0-10 attacks, 11-14 hurt, 15-19 talk
constexpr std::uint8_t kNoLine = 0xFF;

// `count`: how many lines this player has said, which both games know, so both hear the same one.
constexpr int RikuLine(int line, std::uint8_t count) {
    constexpr std::uint8_t kShort[] = {0, 1, 2, 3}, kHard[] = {4, 5, 8}, kLong[] = {6, 7}, kHurt[] = {11, 12}, kHurtBadly[] = {13, 14};
    if (line >= 10 && line <= 12) return kHurt[count % 2];
    if (line == 13 || line == 14) return kHurtBadly[count % 2];
    if (line == 16) return 14;                          // down
    if (line == 34 || line == 38) return kLong[count % 2];  // a summon
    if ((line >= 21 && line <= 24)) return kShort[count % 4];
    if (line == 18 || line == 19 || (line >= 25 && line <= 33) || (line >= 35 && line < kSoraLines)) return kHard[count % 3];
    return -1;  // the names of the others, which he has no line for
}

}  // namespace kh1coop
