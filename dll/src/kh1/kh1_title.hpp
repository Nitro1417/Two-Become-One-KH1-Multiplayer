#pragma once
// NEW GAME together: neither game starts before the other one is ready too (the KH2 mod's new_game_menu.cpp). No game needed
// here: tests/kh1_title_test.cpp.
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace kh1coop {

#pragma pack(push, 1)
struct StartPacket {
    std::uint32_t magic;
    std::uint16_t version;
    std::uint8_t state, difficulty;  // of its sender: StartTogether::State, 0 to 2, kCritical
};
#pragma pack(pop)

#pragma pack(push, 1)
struct OverPacket {        // Game Over (kh1_over.cpp)
    std::uint32_t magic;
    std::uint16_t version;
    std::uint8_t state;    // of its sender's Continue: StartTogether::State, kPlaying = not at a Game Over
    std::uint8_t loads;    // saves its sender has loaded from there
};
#pragma pack(pop)

constexpr int kProud = 2, kCritical = 3;  // Critical: Re:Form's Difficulty mod has it as Proud plus a switch of its own

// That switch, in the mod's code at `at` (its .text): where it takes the choice over at the start of a new game,
// "on = on || chosen; chosen = false", with both addresses in it. Null if this version of the mod has it another way.
struct CriticalSwitch { std::uint8_t *on = nullptr, *chosen = nullptr; };
inline CriticalSwitch FindCritical(const std::uint8_t* at, std::size_t size) {
    static constexpr std::int16_t kCode[] = {0x0F, 0xB6, 0x05, -1, -1, -1, -1, 0x85, 0xC0, 0x75, 0x15, 0x0F, 0xB6, 0x05, -1, -1, -1, -1, 0x85, 0xC0, 0x75, 0x0A,
        0xC7, 0x44, 0x24, 0x20, 0, 0, 0, 0, 0xEB, 0x08, 0xC7, 0x44, 0x24, 0x20, 1, 0, 0, 0, 0x0F, 0xB6, 0x44, 0x24, 0x20, 0x88, 0x05, -1, -1, -1, -1,
        0xC6, 0x05, -1, -1, -1, -1, 0};
    constexpr std::size_t kSize = sizeof(kCode) / sizeof(kCode[0]);
    const auto target = [](const std::uint8_t* from, int length) {
        std::int32_t jump;
        std::memcpy(&jump, from, 4);
        return const_cast<std::uint8_t*>(from) + length + jump;
    };
    CriticalSwitch found;
    for (std::size_t i = 0; i + kSize <= size; ++i) {
        std::size_t k = 0;
        while (k < kSize && (kCode[k] < 0 || at[i + k] == kCode[k])) ++k;
        if (k < kSize) continue;
        const CriticalSwitch s {target(at + i + 3, 4), target(at + i + 14, 4)};
        if (found.on || s.on == s.chosen || target(at + i + 47, 4) != s.on || target(at + i + 53, 5) != s.chosen) return {};
        found = s;
    }
    return found;
}

class StartTogether {
public:
    enum State : std::uint8_t { kNotReady, kReady, kBoth, kPlaying };
    // ready: our player said Yes. theirs: what they told last, kNotReady while they aren't there. true = start now.
    bool Frame(bool ready, bool there, State theirs) {
        if (!there) theirs = kNotReady;
        if (!ready) state_ = kNotReady, bothAt_ = 0;
        else if (theirs != kNotReady) state_ = kBoth;
        else if (!there || state_ != kBoth) state_ = kReady;
        // Both know of each other: only then, or one could start while the other has just gone back. One who plays already
        // has nothing to wait for.
        return ready && state_ == kBoth && theirs >= kBoth;
    }
    // Frame said now, and they are in it too: "2/2" stays up a moment first, as in the KH2 mod. true = start.
    bool Shown(State theirs, std::uint32_t nowMs) {
        if (theirs == kPlaying) return true;
        if (!bothAt_) bothAt_ = nowMs | 1;
        return static_cast<std::int32_t>(nowMs - bothAt_) >= kShownMs;
    }
    bool Both() const { return bothAt_ != 0; }
    bool MayGoBack() const { return state_ != kBoth; }
    State Now() const { return state_; }

private:
    static constexpr std::int32_t kShownMs = 750;
    State state_ = kNotReady;
    std::uint32_t bothAt_ = 0;
};

}  // namespace kh1coop
