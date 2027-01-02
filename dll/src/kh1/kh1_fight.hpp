#pragma once
// KH1 co-op: one set of enemies for two players in the same room. The game that runs the room says where its enemies are and
// what they do; the other one's follow it. Pure logic, no game reads: tests/kh1_fight_test.cpp. The game's side: kh1_fight.cpp.
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <deque>
#include <map>

#include "kh1_proto.hpp"

namespace kh1coop {

constexpr std::uint8_t kMateOut = 0x20;  // Foe::state of Donald or Goofy: a boss has taken them out of the fight
constexpr std::uint8_t kFoeDead = 1, kFoeSlow = 0x80;                       // Foe::state: no HP left; their game is in slow motion
constexpr std::uint32_t kAtPlayer = 0, kExpGift = 1, kHealGift = 2, kMpGift = 3, kRoomWord = 4,
                        kDropped = 5, kTaken = 6, kChestNews = 7, kBought = 8, kBroken = 9, kSceneGave = 10, kCastNews = 11, kGrabbed = 12, kBossParts = 13, kTowardLeon = 14;  // Hit::target when it isn't an enemy

// Riku's own sword is part of his body and stands for the Kingdom Key (1; 0: theirs is on its way). He has it in his hand when Sora
// would have the Keyblade there, so not before he gets it. Anything else Sora holds (the dream's, the wooden one) he holds himself.
constexpr bool RikusSword(bool out, int blade) { return out && blade <= 1; }

// Getting up after floating: only with a motion his set in this room has. Most have none of the two.
constexpr std::uint32_t kGetsUp = 0x1000044, kFlies = 0x75, kStands = 0;  // motions; bit 24: busy until it ends
constexpr std::uint32_t MotionUp(bool hasGetsUp, bool hasFlies) { return hasGetsUp ? kGetsUp : hasFlies ? kFlies : kStands; }

// An enemy of theirs whose files aren't here: whoever comes back into a fight missed the scene that loads them. A slot holds the
// files of one kind at a time, so not while somebody else here still uses it, and nothing else may be loading.
constexpr std::uint32_t kLateFilesMs = 300;  // after the room has opened
// Big ones take several places in a row: Guard Armor 35 to 41.
constexpr bool SlotsMeet(int a, int aCount, int b, int bCount) { return a >= 0 && b >= 0 && a < b + (bCount > 1 ? bCount : 1) && b < a + (aCount > 1 ? aCount : 1); }
constexpr bool StandIn(std::uint32_t id) { return id >> 16 == 2; }  // somebody in a room's scene: no enemy, nobody of the party
constexpr bool LoadLate(bool loaded, int slot, bool slotUsed, bool busy, std::uint32_t sinceRoomMs) {
    return !loaded && slot >= 0 && !slotUsed && !busy && sinceRoomMs >= kLateFilesMs;
}

// A scene of their room that we join right after coming in: its script moves whoever is there, also a beaten boss, and crashed without
// him (Guard Armor's end, F6 from elsewhere, 2027-01-01). So first everybody who is there comes out here too.
class SceneCast {
public:
    static constexpr std::uint32_t kNewMs = 8000, kLongestMs = 5000;  // how long after the room opened that counts; no scene waits longer
    void NewRoom(std::uint32_t nowMs) { room_ = nowMs, asked_ = 0, waits_ = false; }
    // A scene could start now. heard: who is in their room has come over; missing: one of them isn't here. true = not yet.
    bool Waits(bool heard, bool missing, std::uint32_t nowMs) {
        if (!waits_ && nowMs - room_ > kNewMs) return false;
        if (!asked_) asked_ = nowMs ? nowMs : 1;
        return waits_ = (!heard || missing) && nowMs - asked_ < kLongestMs;
    }
    bool Waiting() const { return waits_; }

private:
    std::uint32_t room_ = 0, asked_ = 0;
    bool waits_ = false;
};

// A fight in two halves, whose room waits for a word of its enemies after each. The game never loads such a room in the second half (Continue
// goes back to the first): its script knows no such step, and hears nothing. So for whoever comes back then it loads at the step of the first
// half and gets the word that ended it. The scene between the halves is skipped, and writes the right step itself.
struct Halves {
    int world, room, set, stepAt, from, step;  // stepAt: from kStoryA; from: in the first half, step: as soon as the second has begun
    int a, b;                            // the word between the halves
};
constexpr Halves kHalves[] = {{5, 11, 1, 0x905, 80, 83, 101, 1}};  // Clayton, and then on the Stealth Sneak
inline const Halves* SecondHalf(int world, int room, int set, const std::uint8_t* story) {
    for (const Halves& h : kHalves)
        if (h.world == world && h.room == room && h.set == set && story[h.stepAt] == h.step) return &h;
    return nullptr;
}
class CatchUp {
public:
    static constexpr std::uint32_t kEveryMs = 500, kLongestMs = 4000;  // the room's script may not listen yet; then it stays as it is
    void Loads(bool missed) { on_ = missed, scene_ = false, since_ = told_ = 0; }
    // free: our player could move; scene: one runs. true = tell the room now.
    bool Frame(bool free, bool scene, std::uint32_t nowMs) {
        if (!on_) return false;
        if (scene) return scene_ = told_ != 0, false;  // a room that fades in counts as a scene as well
        if (scene_) return on_ = !free, false;
        if (!free) return false;
        if (!since_) since_ = nowMs ? nowMs : 1;
        if (nowMs - since_ >= kLongestMs) return on_ = false;
        if (told_ && nowMs - told_ < kEveryMs) return false;
        told_ = nowMs ? nowMs : 1;
        return true;
    }
    bool On() const { return on_; }

private:
    bool on_ = false, scene_ = false;
    std::uint32_t since_ = 0, told_ = 0;
};

constexpr int kFoesInPacket = 32, kHitsInPacket = 6;

#pragma pack(push, 1)
struct Foe {
    std::uint32_t id;         // of its placement record: the same in both games
    std::uint8_t gen;         // which one of those who came out of that record; never 0
    std::uint8_t state;       // kFoeDead, kFoeSlow; the rest: who it is, for one of Sora's party (1 Donald...), 0 = an enemy
    std::uint16_t motion;
    std::uint8_t motionCount, shown;  // shown: Shown()
    std::uint16_t hp, maxHp;
    float x, y, z;
    std::int16_t yaw;         // 1/10000
    std::uint16_t hitType;    // of the last hit it took
    std::uint8_t mp, maxMp;   // one of the party's
    std::uint8_t scale[3];    // ScaleTold(): x, y, z
};
struct FoePacket {
    std::uint32_t magic;
    std::uint16_t version;
    std::uint8_t world, room;
    std::uint32_t timeMs;
    std::uint8_t count;
    Foe foes[kFoesInPacket];
};
struct Hit {
    std::uint16_t number;
    std::uint8_t gen;
    std::uint32_t target, from;  // an enemy's id, or kAtPlayer...; from: the enemy's id, 0 = none
    std::int32_t damage;         // or the EXP
    std::uint32_t type;
    float way[3];
    std::int32_t part = -1;      // of the victim, as at kHitPart
    std::uint8_t attack[0x80];   // what the attack was made from: enemies look things up in it
};
struct HitPacket {
    std::uint32_t magic;
    std::uint16_t version;
    std::uint8_t world, room;
    std::uint32_t life, heardLife;  // of this run of the game; whose `heard` is
    std::uint16_t heard;            // the last hit of theirs we have
    std::uint8_t count;
    Hit hits[kHitsInPacket];
};
#pragma pack(pop)
constexpr int kFoeHead = sizeof(FoePacket) - sizeof(FoePacket::foes), kHitHead = sizeof(HitPacket) - sizeof(HitPacket::hits);
static_assert(sizeof(FoePacket) <= 1200 && sizeof(HitPacket) <= 1200);

// Of an actor's first field: the lowest two bits, 0x40 (can't be hit) and 0x200. The last goes for bosses' parts only.
inline std::uint8_t Shown(std::uint32_t flags) {
    return static_cast<std::uint8_t>((flags & 3) | (flags & 0x40 ? 4 : 0) | (flags & 0x200 ? 8 : 0));
}
inline std::uint32_t WithShown(std::uint32_t flags, std::uint8_t shown, bool boss) {
    // "Can't be hit" for all of them: a Shadow sets it as it comes and takes it off later, in the game that runs it only. Its copy kept
    // it, and the other player hit nothing at all (the islands' last night, playtest 2027-01-01).
    const std::uint32_t own = boss ? 0x243u : 0x43u;
    return (flags & ~own) | (shown & 3u) | (shown & 4 ? 0x40u : 0) | (boss && shown & 8 ? 0x200u : 0);
}

// How big it is, in 1/64: its own script squeezes a Shadow into the floor and lets it out again, and a copy's doesn't run.
// 0 = more than fits: the copy keeps its own.
inline std::uint8_t ScaleTold(float s) { return s > 0 && s < 3.98f ? static_cast<std::uint8_t>((std::max)(1.0f, s * 64 + 0.5f)) : 0; }
inline float ScaleOf(std::uint8_t told) { return told / 64.0f; }

inline int Mate(const Foe& f) { return (f.state & ~(kFoeSlow | kMateOut)) >> 1; }
inline bool Valid(const Foe& f) {
    return f.id >> 16 == 3 && f.gen && f.motion < 0x400 && std::isfinite(f.x) && std::isfinite(f.y) && std::isfinite(f.z) &&
           std::fabs(f.x) < 1e6f && std::fabs(f.y) < 1e6f && std::fabs(f.z) < 1e6f;
}
inline bool Valid(const Hit& h) {
    return std::isfinite(h.way[0]) && std::isfinite(h.way[1]) && std::isfinite(h.way[2]) && h.damage > -10000 && h.damage < 1000000 &&
           std::fabs(h.way[0]) < 100 && std::fabs(h.way[1]) < 100 && std::fabs(h.way[2]) < 100;
}

// The numbers the game knows its characters by: 300 to 350 are Heartless, from 400 on it is bosses (read from every room's
// placements). Not one: the sharks, the Queen's cards, the Shadow Soras of the ship, Pinocchio inside Parasite Cage. One of the
// others: Oogie's Behemoth and the one behind the Keyhole.
inline bool IsBoss(int who) {
    if (who == 325 || who == 329) return true;
    return who >= 400 && who < 600 && who != 510 && who != 528 && who != 533 && who != 534 && who != 537;
}

// Who fights us, by the same numbers. Below 300 it is people and things, but one: the Genie, whom Jafar orders to attack (32 exists
// nowhere else; the one Sora summons has another number, and no enemy's id).
constexpr int kJafarsGenie = 32;
inline bool IsFighter(int who) { return who >= 300 && who < 600 || who == kJafarsGenie; }

// What an enemy tells the room ("I am beaten"): the room's script waits for it and goes on with the story. The game that runs
// the enemies passes it on; the copy here may say the same, before or after. The room is to hear it once.
class RoomWords {
public:
    bool Ours(int a, int b) { return Once(a, b, 1); }     // the room may hear it from our own enemy
    bool Theirs(int a, int b) { return Once(a, b, -1); }  // ... from the other game
    void Clear() { ahead_.clear(); }

private:
    bool Once(int a, int b, int side) {
        int& n = ahead_[{a, b}];  // how often one side has said it more often than the other: > 0 ours, < 0 theirs
        const bool news = n * side >= 0;
        n += side;
        return news;
    }
    std::map<std::pair<int, int>, int> ahead_;
};

// Which limbs of a boss are left. Guard Armor is three models of a whole body (the trunk, loose hands, loose feet), and his own
// script hides what is off or broken on each; the copy's script doesn't run. Kept as late as his movements are.
struct Parts {
    std::uint32_t id;
    int place;
    std::uint32_t hidden[7];  // the fields at kHiddenParts
    bool operator==(const Parts& o) const { return id == o.id && place == o.place && !std::memcmp(hidden, o.hidden, sizeof(hidden)); }
};
// Guard Armor and Opposite Armor have feet and hands with HP of their own, 12% and 28% or 30% and 15% of the full HP. No other enemy's
// program does that (all 309 looked through).
inline bool AreLimbs(const std::int32_t (&v)[4], int max) {
    const auto share = [max](std::int32_t x, int percent) { return std::abs(x * 100 - max * percent) <= 100; };
    return max >= 100 && v[0] == v[1] && v[2] == v[3] && ((share(v[0], 12) && share(v[2], 28)) || (share(v[0], 30) && share(v[2], 15)));
}

// Enemies beaten while the other player is somewhere else, to be told to them: what both are there for, both games count.
class BeatenAlone {
public:
    int Frame(int place, bool apart, int here) {
        if (place != place_) place_ = place, here_ = 0;
        const int more = here > here_ ? here - here_ : 0;
        here_ = here;
        return apart ? more : 0;
    }

private:
    int place_ = -1, here_ = 0;
};
class PartsLine {
public:
    void Push(const Parts& p, std::uint32_t at) { if (next_.size() < 64) next_.push_back({at, p}); }
    void Clear() { next_.clear(), now_.clear(); }
    const Parts* Of(std::uint32_t id, std::uint32_t nowMs) {
        while (!next_.empty() && static_cast<std::int32_t>(nowMs - next_.front().first) >= 0) now_[next_.front().second.id] = next_.front().second, next_.pop_front();
        const auto it = now_.find(id);
        return it == now_.end() ? nullptr : &it->second;
    }

private:
    std::deque<std::pair<std::uint32_t, Parts>> next_;
    std::map<std::uint32_t, Parts> now_;
};

// A boss fight lasts while a boss stands, and then for as long as the battle goes on (one that is away between two phases).
class BossFight {
public:
    static constexpr std::uint32_t kAwayMs = 1000;
    bool Frame(int place, bool boss, bool battle, std::uint32_t nowMs) {
        if (place != place_) place_ = place, on_ = false;
        if (place < 0) return on_ = false;
        if (boss) on_ = true, seen_ = nowMs;
        else if (on_ && !battle && nowMs - seen_ > kAwayMs) on_ = false;
        return on_;
    }

private:
    int place_ = -1;
    bool on_ = false;
    std::uint32_t seen_ = 0;
};

// Who runs the enemies of a room both are in: whoever was there first, so a fight one walks into goes on as it was, and when
// they leave, the other one's game goes on with it. Both at once: the host.
class RoomRun {
public:
    // place, peerPlace: world << 8 | room, -1 = not in a room. peerRuns: they say they run theirs.
    bool Frame(bool host, int place, int peerPlace, bool peerRuns) {
        const bool together = place >= 0 && place == peerPlace;
        if (place != place_) runs_ = !together || (!peerRuns && host);
        else if (!together) runs_ = true;
        else if (runs_ && peerRuns) runs_ = host;
        else if (!runs_ && !peerRuns && host) runs_ = true;
        place_ = place, together_ = together;
        return runs_ = runs_ && place >= 0;
    }
    bool Runs() const { return runs_; }
    bool Follows() const { return together_ && !runs_; }
    bool Together() const { return together_; }

private:
    int place_ = -1;
    bool runs_ = false, together_ = false;
};

// Hits must neither get lost nor count twice: each is sent until the other game has heard of it.
class HitLine {
public:
    explicit HitLine(std::uint32_t life) : life_(life) {}
    void Add(Hit h) {
        if (out_.size() >= 64) return;
        h.number = ++last_;
        out_.push_back(h);
    }
    int Fill(HitPacket* p) const {  // the packet's size
        p->life = life_, p->heardLife = theirLife_, p->heard = heard_;
        p->count = 0;
        for (const Hit& h : out_) {
            if (p->count == kHitsInPacket) break;
            p->hits[p->count++] = h;
        }
        return kHitHead + p->count * static_cast<int>(sizeof(Hit));
    }
    template <typename F>
    void Hear(const HitPacket& p, F take) {
        if (p.life != theirLife_) theirLife_ = p.life, heard_ = 0, any_ = false;
        if (p.heardLife == life_)
            while (!out_.empty() && static_cast<std::int16_t>(out_.front().number - p.heard) <= 0) out_.pop_front();
        for (int i = 0; i < p.count && i < kHitsInPacket; ++i) {
            if (any_ && static_cast<std::int16_t>(p.hits[i].number - heard_) <= 0) continue;
            heard_ = p.hits[i].number, any_ = true;
            take(p.hits[i]);
        }
    }
    bool Empty() const { return out_.empty(); }
    void Forget() { out_.clear(); }

private:
    std::uint32_t life_, theirLife_ = 0;
    std::uint16_t last_ = 0, heard_ = 0;
    bool any_ = false;
    std::deque<Hit> out_;
};

// What the other game says of its enemies, shown kDelayMs late so an uneven stream still moves evenly (as PoseBuffer).
class FoeBuffer {
public:
    static constexpr std::uint32_t kDelayMs = PoseBuffer::kDelayMs, kGoneMs = 300;
    static constexpr float kJump = 400.0f;

    void Clear() { all_.clear(), any_ = false; }
    void Push(const FoePacket& p, std::uint32_t nowMs) {
        const std::int32_t offset = static_cast<std::int32_t>(nowMs - p.timeMs);
        if (any_ && std::abs(static_cast<std::int32_t>(p.timeMs - newest_)) > 10000) Clear();
        if (!any_ || offset - offset_ < 0) offset_ = offset;
        else if (offset - offset_ > 0 && ++sinceMin_ >= 60) ++offset_, sinceMin_ = 0;
        if (!any_ || static_cast<std::int32_t>(p.timeMs - newest_) > 0) newest_ = p.timeMs;
        any_ = true;
        for (int i = 0; i < p.count && i < kFoesInPacket; ++i) {
            if (!Valid(p.foes[i])) continue;
            Line& l = all_[p.foes[i].id];
            if (l.n && static_cast<std::int32_t>(p.timeMs - l.At(l.n - 1).t) <= 0) continue;
            if (l.n && l.At(l.n - 1).f.gen != p.foes[i].gen) l.n = 0;  // another one
            l.s[l.head = (l.head + 1) % kKept] = {p.timeMs, p.foes[i]};
            l.n = l.n < kKept ? l.n + 1 : kKept;
        }
    }
    // f(foe) for each that is there, as it should look now.
    template <typename F>
    void Each(std::uint32_t nowMs, F f) {
        const std::uint32_t t = nowMs - static_cast<std::uint32_t>(offset_) - kDelayMs;
        for (auto it = all_.begin(); it != all_.end();) {
            Line& l = it->second;
            if (static_cast<std::int32_t>(newest_ - l.At(l.n - 1).t) > static_cast<std::int32_t>(kGoneMs)) {
                it = all_.erase(it);
                continue;
            }
            f(l.Show(t));
            ++it;
        }
    }
    bool Any() const { return any_; }

private:
    static constexpr int kKept = 24;
    struct Sample { std::uint32_t t; Foe f; };
    struct Line {
        std::array<Sample, kKept> s {};
        int head = 0, n = 0;
        const Sample& At(int i) const { return s[(head + 1 - n + i + 2 * kKept) % kKept]; }  // 0 = the oldest
        Foe Show(std::uint32_t t) const {
            for (int i = n - 1; i >= 0; --i) {
                const Sample& a = At(i);
                if (static_cast<std::int32_t>(t - a.t) < 0 && i) continue;
                if (i == n - 1 || static_cast<std::int32_t>(t - a.t) <= 0) return a.f;
                const Sample& b = At(i + 1);
                Foe out = a.f;
                const float dx = b.f.x - a.f.x, dy = b.f.y - a.f.y, dz = b.f.z - a.f.z;
                if (dx * dx + dy * dy + dz * dz > kJump * kJump) return out;
                const float k = static_cast<float>(t - a.t) / static_cast<float>(b.t - a.t);
                out.x += dx * k, out.y += dy * k, out.z += dz * k;
                out.yaw = static_cast<std::int16_t>(WrapAngle((a.f.yaw + WrapAngle((b.f.yaw - a.f.yaw) / 10000.0f) * 10000.0f * k) / 10000.0f) * 10000.0f);
                return out;
            }
            return At(0).f;
        }
    };
    std::map<std::uint32_t, Line> all_;
    std::uint32_t newest_ = 0;
    std::int32_t offset_ = 0;
    int sinceMin_ = 0;
    bool any_ = false;
};

// EXP we have yet to get. Continue takes back all we got since the room was entered, when the game copied the save: what came
// from the other player's fights elsewhere is owed again. A fight in this very room starts again with it.
class OwedExp {
public:
    void Add(int exp, bool here) { (here ? here_ : away_) += exp; }
    bool Any() const { return away_ + here_ > 0; }
    int Pay() {
        const int all = away_ + here_;
        return paid_ += away_, away_ = here_ = 0, all;
    }
    void Copied() { paid_ = 0; }
    int Continued() {
        const int again = paid_;
        return away_ += again, paid_ = here_ = 0, again;
    }
    void Clear() { away_ = here_ = paid_ = 0; }

private:
    int away_ = 0, here_ = 0, paid_ = 0;
};

}  // namespace kh1coop
