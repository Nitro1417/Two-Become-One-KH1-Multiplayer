#pragma once
// KH1 co-op: what the two games tell each other, how a late or uneven stream of it is smoothed. Pure logic, no sockets and no game reads: tests/kh1_proto_test.cpp.
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace kh1coop {

constexpr std::uint32_t kPoseMagic = 0x5031484B;  // "KH1P"
constexpr std::uint16_t kVersion = 3;             // raised when Pose changes: both players need the same
constexpr int kMotionSlots = 352;                 // a .mset's slot table

enum class Character : std::uint8_t { kSora, kRiku, kKairi, kCount };

// Pose::flags
constexpr std::uint8_t kInRoom = 1;    // in a room of a world, not loading: a place to meet up at (also during a scene)
constexpr std::uint8_t kLoadingNow = 2;
constexpr std::uint8_t kLoadDone = 4;  // with kLoadingNow: ready behind the black screen
constexpr std::uint8_t kAtEvent = 8;   // a scene has been running for a while
constexpr std::uint8_t kBattle = 16;   // in battle stance: another way to stand, walk and run in the same slot
constexpr std::uint8_t kPlainHands = 32;  // the other thing the game chooses such a variant by (Variant in kh1_game.hpp)
constexpr std::uint8_t kNoEntrance = 0xFF;

#pragma pack(push, 1)
struct Pose {
    std::uint32_t magic;
    std::uint16_t version;
    std::uint8_t character;   // Character
    std::uint8_t field;       // 1 = walking around (a character stands there); 0 = title, cutscene, gummi, loading
    std::uint8_t world, room;
    std::uint16_t motion;     // Sora's motion slot
    std::uint8_t motionCount; // goes up each time a motion starts, so the same attack twice is two attacks
    std::uint8_t flags;
    std::uint32_t timeMs;     // the sender's clock
    float x, y, z, yaw;
    std::uint16_t hp, maxHp, mp, maxMp;
    std::uint8_t entrance;    // of `room`, in its world's table
    char name[21];
};
#pragma pack(pop)

// A packet from outside: false for anything this version can't use. The other player's PC is not trusted with
// numbers the game would crash on.
inline bool Valid(const Pose& p) {
    return p.magic == kPoseMagic && p.version == kVersion && p.character < static_cast<std::uint8_t>(Character::kCount) &&
           std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z) && std::isfinite(p.yaw) &&
           std::fabs(p.x) < 1e6f && std::fabs(p.y) < 1e6f && std::fabs(p.z) < 1e6f && std::fabs(p.yaw) < 100.0f &&
           p.motion < kMotionSlots;
}

inline float WrapAngle(float a) {
    constexpr float kPi = 3.14159265f;
    a = std::fmod(a + kPi, 2 * kPi);
    return a < 0 ? a + kPi : a - kPi;
}

// The end of a room load: both games leave the black screen together when they load the same room. Each asks this for
// itself; neither is the leader. `peer` = the last thing heard of the other game, null = never or not connected.
class LoadWait {
public:
    static constexpr std::uint32_t kLongestMs = 5000, kSilentMs = 2000;  // as in the KH2 mod
    bool Holds(const Pose* peer, std::uint32_t peerAgeMs, std::uint8_t world, std::uint8_t room, std::uint32_t nowMs) {
        if (!waiting_) waiting_ = true, since_ = nowMs, over_ = false;
        if (!over_)
            why_ = !peer || peerAgeMs >= kSilentMs                                                ? "nobody to wait for"
                 : !(peer->flags & kLoadingNow) || peer->world != world || peer->room != room     ? "they aren't loading this room"
                 : peer->flags & kLoadDone                                                        ? "both are ready"
                 : nowMs - since_ >= kLongestMs                                                   ? "they take too long"
                                                                                                  : nullptr;
        over_ = why_ != nullptr;
        heldMs_ = nowMs - since_;
        return !over_;
    }
    void Done() { waiting_ = false; }
    bool Waiting() const { return waiting_; }
    std::uint32_t HeldMs() const { return heldMs_; }
    const char* Why() const { return why_; }

private:
    bool waiting_ = false, over_ = false;
    std::uint32_t since_ = 0, heldMs_ = 0;
    const char* why_ = nullptr;
};

// Into the game's own letters; what we don't know the code of is left out. Always ends in 0.
inline void GameText(const char* in, std::uint8_t* out, int size) {
    int n = 0;
    for (; *in && n < size - 1; ++in) {
        const char c = *in;
        const int code = c == ' ' || c == '_' ? 0x01 : c >= '0' && c <= '9' ? 0x21 + c - '0' : c >= 'A' && c <= 'Z' ? 0x2B + c - 'A'
                       : c >= 'a' && c <= 'z' ? 0x45 + c - 'a' : c == '!' ? 0x5F : c == '?' ? 0x60 : c == '.' ? 0x68 : 0;
        if (code) out[n++] = static_cast<std::uint8_t>(code);
    }
    out[n] = 0;
}

// The other player's last poses, played back kDelayMs behind their clock so an uneven stream still moves evenly.
class PoseBuffer {
public:
    static constexpr std::uint32_t kDelayMs = 100;   // about six frames: two lost packets in a row don't show
    static constexpr float kTeleport = 600.0f;       // a jump this far between two poses is a warp, not a walk

    void Clear() { count_ = 0; }
    bool Empty() const { return count_ == 0; }
    const Pose& Newest() const { return poses_[(head_ + kSize - 1) % kSize]; }

    // Older than, or the same as, the newest one: dropped (UDP may reorder and repeat). False then.
    bool Push(const Pose& p, std::uint32_t nowMs) {
        const std::int32_t offset = static_cast<std::int32_t>(nowMs - p.timeMs);
        if (count_) {
            const std::int32_t ahead = static_cast<std::int32_t>(p.timeMs - Newest().timeMs);
            if (ahead <= 0 && ahead > -10000) return false;
            if (ahead > 10000 || ahead <= -10000) count_ = 0;  // another run of their game: a new clock
        }
        // The smallest offset seen is the packet with the least delay; let it creep up, so clocks that drift are followed.
        if (!count_ || offset - offset_ < 0) offset_ = offset;
        else if (offset - offset_ > 0 && ++sinceMin_ >= 60) ++offset_, sinceMin_ = 0;
        poses_[head_] = p;
        head_ = (head_ + 1) % kSize;
        if (count_ < kSize) ++count_;
        return true;
    }

    // The pose to show now. False when there is none.
    bool At(std::uint32_t nowMs, Pose* out) const {
        if (!count_) return false;
        const std::uint32_t t = nowMs - static_cast<std::uint32_t>(offset_) - kDelayMs;
        int i = (head_ + kSize - count_) % kSize;  // the oldest
        const Pose* a = &poses_[i];
        if (static_cast<std::int32_t>(t - a->timeMs) <= 0) return *out = *a, true;
        for (int k = 1; k < count_; ++k) {
            const Pose* b = &poses_[(i + k) % kSize];
            const std::int32_t left = static_cast<std::int32_t>(b->timeMs - t);
            if (left > 0) {
                *out = *a;  // the motion, room and state of the pose that has already begun
                const float dx = b->x - a->x, dy = b->y - a->y, dz = b->z - a->z;
                const bool cut = a->world != b->world || a->room != b->room || a->field != b->field ||
                                 dx * dx + dy * dy + dz * dz > kTeleport * kTeleport;
                if (!cut) {
                    const float f = 1.0f - static_cast<float>(left) / static_cast<float>(b->timeMs - a->timeMs);
                    out->x += dx * f;
                    out->y += dy * f;
                    out->z += dz * f;
                    out->yaw = WrapAngle(a->yaw + WrapAngle(b->yaw - a->yaw) * f);
                }
                return true;
            }
            a = b;
        }
        return *out = *a, true;  // nothing newer has come: stand where they were last seen
    }

private:
    static constexpr int kSize = 32;
    std::array<Pose, kSize> poses_ {};
    int head_ = 0, count_ = 0, sinceMin_ = 0;
    std::int32_t offset_ = 0;
};

}  // namespace kh1coop
