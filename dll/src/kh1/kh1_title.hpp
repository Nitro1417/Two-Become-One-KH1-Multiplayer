#pragma once
// NEW GAME together: neither game starts before the other one is ready too (the KH2 mod's new_game_menu.cpp). No game needed
// here: tests/kh1_title_test.cpp.
#include <cstdint>

namespace kh1coop {

constexpr std::uint32_t kStartMagic = 0x4E31484B;  // "KH1N"
#pragma pack(push, 1)
struct StartPacket {
    std::uint32_t magic;
    std::uint16_t version;
    std::uint8_t state, difficulty;  // of its sender: StartTogether::State, 0 to 2
};
#pragma pack(pop)

constexpr std::uint32_t kOverMagic = 0x4731484B;  // "KH1G"
#pragma pack(push, 1)
struct OverPacket {        // Game Over (kh1_over.cpp)
    std::uint32_t magic;
    std::uint16_t version;
    std::uint8_t state;    // of its sender's Continue: StartTogether::State, kPlaying = not at a Game Over
    std::uint8_t loads;    // saves its sender has loaded from there
};
#pragma pack(pop)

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
