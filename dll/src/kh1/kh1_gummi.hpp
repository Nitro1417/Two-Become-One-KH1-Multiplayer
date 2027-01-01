// A Gummi flight together: what the two games tell each other about it, and when a start waits. Pure logic:
// tests/kh1_story_test.cpp. How the game's flights work: kh1_gummi.cpp.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "kh1_proto.hpp"

namespace kh1coop {

constexpr int kShipHead = 0x34, kBlockSize = 12, kMaxBlocks = 384, kBlocksPerPart = 64;
constexpr int kMaxParts = kMaxBlocks / kBlocksPerPart;

enum class Flight : std::uint8_t { kNone, kMap, kLoading, kReady, kFlying };  // kMap: choosing where to go

#pragma pack(push, 1)
struct FlightPacket {
    std::uint32_t magic;
    std::uint16_t version;
    Flight stage;
    std::int16_t route, point;  // which course, and where on it the flight starts
    std::uint16_t number;       // of this packet
    std::uint16_t ship;         // the sum of the design they fly
    float along;                // how far on the course
    float alpha;
    float turned[3][3], at[3];  // the ship, seen the way it flies
    std::uint8_t back;          // it flies the course from its end
    std::uint8_t hp, maxHp;     // the ship's
};
struct ShipPacket {
    std::uint32_t magic;
    std::uint16_t version;
    std::uint16_t sum;     // of the whole design
    std::uint16_t blocks;  // of the whole design
    std::uint8_t part;
    std::uint8_t head[kShipHead];
    std::uint8_t block[kBlocksPerPart * kBlockSize];
};
struct Hit {
    std::int16_t object;
    std::uint8_t shot;
};
struct ShotSeen {  // one of their shots in the air, as it is drawn
    std::uint16_t which;
    std::uint8_t effect, size;  // size in 1/32
    std::int16_t at[3];         // in 1/4
    std::int8_t up[3], ahead[3];
};
constexpr int kHitsKept = 16, kShotsSeen = 24;
struct FirePacket {
    std::uint32_t magic;
    std::uint16_t version, number;
    std::int16_t route;
    std::uint16_t hits;  // since the game started
    Hit hit[kHitsKept];  // the last ones, number n at n % kHitsKept: each goes over many times
    std::uint8_t shots;
    ShotSeen shot[kShotsSeen];
};
#pragma pack(pop)


// What they hit since the last packet, in order. `together`: on the same course; what they hit elsewhere is skipped.
class HitsIn {
public:
    template <typename F>
    void Heard(const FirePacket& p, bool together, F&& apply) {
        const auto fresh = static_cast<std::uint16_t>(p.hits - seen_);
        if (have_ && fresh >= 0x8000) return;  // an older packet
        if (have_ && together)
            for (int i = (std::min)(static_cast<int>(fresh), kHitsKept); i > 0; --i) apply(p.hit[static_cast<std::uint16_t>(p.hits - i) % kHitsKept]);
        have_ = true, seen_ = p.hits;
    }
    void Clear() { have_ = false; }

private:
    bool have_ = false;
    std::uint16_t seen_ = 0;
};

inline ShotSeen PackShot(int which, int effect, float size, const float (&m)[4][4]) {
    ShotSeen s {static_cast<std::uint16_t>(which), static_cast<std::uint8_t>(effect), static_cast<std::uint8_t>(std::clamp(size * 32, 1.0f, 255.0f)), {}, {}, {}};
    for (int i = 0; i < 3; ++i) s.at[i] = static_cast<std::int16_t>(std::clamp(m[3][i] * 4, -32767.0f, 32767.0f));
    for (int r = 1; r < 3; ++r) {
        const float len = std::sqrt(m[r][0] * m[r][0] + m[r][1] * m[r][1] + m[r][2] * m[r][2]);
        for (int i = 0; i < 3; ++i) (r == 1 ? s.up : s.ahead)[i] = static_cast<std::int8_t>(std::lround((len > 0.001f ? m[r][i] / len : i == r) * 127));
    }
    return s;
}

inline void UnpackShot(const ShotSeen& s, float (&m)[4][4]) {
    std::memset(m, 0, sizeof(m));
    for (int i = 0; i < 3; ++i) m[1][i] = s.up[i] / 127.0f, m[2][i] = s.ahead[i] / 127.0f, m[3][i] = s.at[i] / 4.0f;
    for (int i = 0; i < 3; ++i) m[0][i] = m[1][(i + 1) % 3] * m[2][(i + 2) % 3] - m[1][(i + 2) % 3] * m[2][(i + 1) % 3];
    m[3][3] = 1;
}

// Seen from a ship that flies the other way, the other comes towards it: half a turn about the upright axis.
inline void TurnAbout(float (&m)[4][4]) {
    for (auto& row : m) row[0] = -row[0], row[2] = -row[2];
}

// The bar under their name: how much of it is full, and its colour (A B G R), red from a quarter down.
inline float HpPart(int hp, int maxHp) { return maxHp > 0 ? std::clamp(static_cast<float>(hp) / maxHp, 0.0f, 1.0f) : 0; }
inline std::uint32_t HpColour(float part) { return part > 0.25f ? 0x8030D860 : 0x803030F0; }

inline bool GoodFlight(const FlightPacket& p) {
    if (p.magic != kFlightMagic || p.version != kVersion || p.stage > Flight::kFlying) return false;
    if (!(std::fabs(p.along) < 1e6f) || !(p.alpha >= 0 && p.alpha <= 1)) return false;
    for (int i = 0; i < 9; ++i)
        if (!(std::fabs(p.turned[i / 3][i % 3]) <= 1.01f)) return false;
    for (float v : p.at)
        if (!(std::fabs(v) < 1e5f)) return false;
    return true;
}

// A ship as the game keeps the one being flown: a head (its middle, its size) and the blocks it's built from.
struct Design {
    std::uint8_t bytes[kShipHead + kMaxBlocks * kBlockSize];

    int Blocks() const {
        std::int32_t n;
        std::memcpy(&n, bytes, sizeof(n));
        return n;
    }
    int Size() const { return kShipHead + Blocks() * kBlockSize; }
    std::uint8_t* Block(int i) { return bytes + kShipHead + i * kBlockSize; }
    const std::uint8_t* Block(int i) const { return bytes + kShipHead + i * kBlockSize; }
    int Kind(int i) const {  // of block i, from 1
        std::uint16_t k;
        std::memcpy(&k, Block(i) + 4, sizeof(k));
        return k;
    }
    std::uint16_t Sum() const {
        std::uint32_t h = 2166136261u;
        for (int i = 0; i < Size(); ++i) h = (h ^ bytes[i]) * 16777619u;
        return static_cast<std::uint16_t>(h ^ h >> 16);
    }
    bool Fits() const { return Blocks() >= 1 && Blocks() <= kMaxBlocks; }
    bool SaneHead() const {  // the game multiplies by these
        for (int i = 4; i < kShipHead; i += 4) {
            float v;
            std::memcpy(&v, bytes + i, sizeof(v));
            if (!std::isfinite(v) || std::fabs(v) > 1e5f) return false;
        }
        return true;
    }
};

inline int PartsOf(int blocks) { return (blocks + kBlocksPerPart - 1) / kBlocksPerPart; }

inline ShipPacket PartOf(const Design& d, int part) {
    ShipPacket p {kShipMagic, kVersion, d.Sum(), static_cast<std::uint16_t>(d.Blocks()), static_cast<std::uint8_t>(part), {}, {}};
    std::memcpy(p.head, d.bytes, kShipHead);
    const int first = part * kBlocksPerPart, n = (std::min)(kBlocksPerPart, d.Blocks() - first);
    if (n > 0) std::memcpy(p.block, d.Block(first), static_cast<std::size_t>(n) * kBlockSize);
    return p;
}

// Their design, put together from its parts, in whatever order they come.
class ShipIn {
public:
    void Heard(const ShipPacket& p) {
        const int parts = PartsOf(p.blocks);
        if (p.magic != kShipMagic || p.version != kVersion || p.blocks < 1 || p.blocks > kMaxBlocks || p.part >= parts) return;
        if (ready_ && p.sum == sum_) return;
        if (p.sum != sum_ || p.blocks != blocks_ || ready_) have_ = 0, ready_ = false, sum_ = p.sum, blocks_ = p.blocks;
        std::memcpy(d_.bytes, p.head, kShipHead);
        const int first = p.part * kBlocksPerPart;
        std::memcpy(d_.Block(first), p.block, static_cast<std::size_t>((std::min)(kBlocksPerPart, p.blocks - first)) * kBlockSize);
        have_ |= 1u << p.part;
        if (have_ != (1u << parts) - 1) return;
        ready_ = d_.Blocks() == blocks_ && d_.SaneHead() && d_.Sum() == sum_;
        if (!ready_) have_ = 0;
    }
    const Design* Get(std::uint16_t sum) const { return ready_ && sum == sum_ ? &d_ : nullptr; }

private:
    Design d_ {};
    std::uint16_t sum_ = 0, blocks_ = 0;
    std::uint32_t have_ = 0;
    bool ready_ = false;
};

// The course is loaded: does the start wait? For somebody who loads the same one, and for a moment for somebody who still
// chooses: they may want to come along. Each game asks for itself; once both are ready neither holds.
class StartWait {
public:
    static constexpr std::uint32_t kChooseMs = 10000, kLoadMs = 30000;
    static constexpr std::uint32_t kBetweenMs = 1500;  // from the map to a course they are nowhere for a moment

    bool Holds(const FlightPacket* peer, int route, int point, std::uint32_t nowMs) {
        if (!waits_) waits_ = true, since_ = nowMs;
        const std::uint32_t held = nowMs - since_;
        if (!peer) return false;
        if (peer->stage == Flight::kMap) chose_ = nowMs, onMap_ = true;
        else if (peer->stage != Flight::kNone) onMap_ = false;
        if (peer->stage == Flight::kMap) return held < kChooseMs;
        if (peer->stage == Flight::kNone) return onMap_ && nowMs - chose_ < kBetweenMs;
        return peer->stage == Flight::kLoading && peer->route == route && peer->point == point && held < kLoadMs;
    }
    void Clear() { waits_ = onMap_ = false; }

private:
    bool waits_ = false, onMap_ = false;
    std::uint32_t since_ = 0, chose_ = 0;
};

}  // namespace kh1coop
