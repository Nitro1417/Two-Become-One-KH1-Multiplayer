#pragma once
// The game keeps a copy of all that is saved, made as a room is entered, and Continue after a Game Over puts it back. What came
// from the other player since then would be gone for good: they aren't asked again. So it goes into the copy as well, and
// Continue only takes back what our own player did. Offsets are in the saved block, which starts with the characters.
#include <algorithm>
#include <cstdint>

namespace kh1coop {

constexpr int kCopyOneCharacter = 0x74, kCopyCharacters = 10;
constexpr int kCopyWorn = 0x1D;                              // of a character: accessories, up to the pockets' count
constexpr int kCopyPockets = 0x26, kCopyPocketsCount = 8;    // of a character: items
constexpr int kCopyAbilities = 0x44, kCopyShared = 0x599, kCopyAbilitiesCount = 0x30;  // of a character; everybody's
constexpr int kCopyBag = 0x499, kCopyBagEnd = 0x599;         // u8 how many
constexpr int kCopyGummi = 0xBE78, kCopyGummiEnd = 0xBF78;   // the same

// before and after: the block around something that was given to our player. munny: where that is, -1 = not in there.
inline void GiveToCopy(const std::uint8_t* before, const std::uint8_t* after, std::uint8_t* copy, int size, int munny) {
    const auto count = [&](int i, int most) { copy[i] = static_cast<std::uint8_t>(std::clamp(copy[i] + after[i] - before[i], 0, most)); };
    const auto list = [](int i) {  // where the list of abilities it is in starts, -1 = in none
        if (i >= kCopyShared && i < kCopyShared + kCopyAbilitiesCount) return kCopyShared;
        const int in = i % kCopyOneCharacter;
        return i < kCopyCharacters * kCopyOneCharacter && in >= kCopyAbilities && in < kCopyAbilities + kCopyAbilitiesCount ? i - in + kCopyAbilities : -1;
    };
    const auto pocket = [](int i) {
        const int in = i % kCopyOneCharacter;
        return i < kCopyCharacters * kCopyOneCharacter && in >= kCopyPockets && in < kCopyPockets + kCopyPocketsCount;
    };
    for (int i = 0; i < size; ++i) {
        if (munny >= 0 && i == munny) {
            std::uint32_t b, a, c;
            std::copy_n(before + i, 4, reinterpret_cast<std::uint8_t*>(&b)), std::copy_n(after + i, 4, reinterpret_cast<std::uint8_t*>(&a));
            std::copy_n(copy + i, 4, reinterpret_cast<std::uint8_t*>(&c));
            c += a - b;
            std::copy_n(reinterpret_cast<const std::uint8_t*>(&c), 4, copy + i);
            i += 3;
            continue;
        }
        if (before[i] == after[i]) continue;
        if (i >= kCopyBag && i < kCopyBagEnd) count(i, 99);
        else if (i >= kCopyGummi && i < kCopyGummiEnd) count(i, 255);
        else if (const int from = list(i); from >= 0 && !before[i]) {  // learned: the next place in the copy's own list, no gaps
            for (int k = from; k < from + kCopyAbilitiesCount; ++k)
                if (!copy[k]) {
                    copy[k] = after[i];
                    break;
                }
        } else if (copy[i] == before[i]) copy[i] = after[i];
        else if (from >= 0) continue;  // one that was only switched on or off
        else if (pocket(i)) {  // that pocket was full then
            if (std::uint8_t& bag = copy[kCopyBag + after[i]]; after[i] && bag < 99) ++bag;
        } else copy[i] = static_cast<std::uint8_t>((copy[i] | (after[i] & ~before[i])) & ~(before[i] & ~after[i]));  // chests: a bit each
    }
}

// The same for the story: what our game has just taken over from the other one.
inline void StoryToCopy(const std::uint8_t* before, const std::uint8_t* after, std::uint8_t* copy, int size) {
    for (int i = 0; i < size; ++i)
        if (before[i] != after[i]) copy[i] = after[i];
}

}  // namespace kh1coop
