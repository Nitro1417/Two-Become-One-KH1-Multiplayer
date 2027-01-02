// Things of a room that one player changes for good, without a scene: the bed in Wonderland pushed into the wall. Each game has its
// own copy of the thing, and the story's bytes alone don't move it before the room is loaded anew. So the other game does the same.
// No game needed here.
#pragma once
#include <cstdint>
#include <cstring>
#include <deque>
#include "kh1_proto.hpp"

namespace kh1coop {

constexpr std::int32_t kDeedHit = -2;             // not a prompt's command: something was done to the thing (trigger 4)
constexpr int kDeedFrom = 0xE0, kDeedEnd = 0x140;  // of kStoryB: what stands where. Before it are the save points' own notes.
constexpr bool DeedByte(int at) { return at >= kDeedFrom && at < kDeedEnd && at != 0x10F; }  // (0x10F: who stands on which spot)
constexpr bool DeedWorld(std::uint32_t world) { return world == 4; }  // played so far: Wonderland

// An instruction of a handler by which a deed isn't shared: it leaves the room (drinking, each player's own size), or hands something
// out, which the other player gets already (SceneGifts). Top byte 0x18 = a command.
constexpr bool OwnDeed(std::uint32_t word) {
    const std::uint32_t c = word & 0xFFFFFF;
    return word >> 24 == 0x18 && (c == 0x3C || c == 0x2F8 || c == 0x2F9 || c == 0x102 || c == 0x247 || c == 0x1A0 || c == 0x1BC);
}

class DeedWatch {  // ours
public:
    static constexpr std::uint32_t kLongestMs = 15000, kShortestMs = 1000;
    void Begin(std::uint32_t id, std::int32_t how, const std::uint8_t* stands, std::uint32_t nowMs) {
        id_ = id, how_ = how, at_ = nowMs;
        std::memcpy(was_, stands + kDeedFrom, sizeof(was_));
    }
    void End() { id_ = 0; }
    // Each frame, `busy`: the script still has the controls. True once it has left something behind.
    bool Frame(const std::uint8_t* stands, bool busy, std::uint32_t nowMs, Deed* out) {
        if (!id_) return false;
        for (int i = kDeedFrom; i < kDeedEnd; ++i) {
            const std::uint8_t bits = static_cast<std::uint8_t>(stands[i] & ~was_[i - kDeedFrom]);
            if (!bits || !DeedByte(i)) continue;
            out->id = id_, out->how = how_, out->at = static_cast<std::uint16_t>(i), out->bits = bits, ++out->count;
            id_ = 0;
            return true;
        }
        if (const std::uint32_t t = nowMs - at_; t > kLongestMs || (!busy && t > kShortestMs)) id_ = 0;
        return false;
    }

private:
    std::uint32_t id_ = 0, at_ = 0;
    std::int32_t how_ = 0;
    std::uint8_t was_[kDeedEnd - kDeedFrom] = {};
};

class DeedQueue {  // theirs, until our player is free
public:
    void Heard(const Deed& d) {
        if (have_ && d.count == seen_) return;
        const bool first = !have_;
        have_ = true, seen_ = d.count;
        if (!first && d.id && d.bits && DeedByte(d.at) && wait_.size() < 16) wait_.push_back(d);
    }
    void Silent() { have_ = false, wait_.clear(); }
    void Drop() { wait_.clear(); }  // a Continue: the room starts again
    // The next one for this very version of the room that hasn't been done here as well; false = none.
    bool Next(std::uint32_t world, std::uint32_t room, std::uint32_t set, const std::uint8_t* stands, Deed* out) {
        while (!wait_.empty()) {
            const Deed d = wait_.front();
            wait_.pop_front();
            if (d.world != world || d.room != room || d.set != set || (stands[d.at] & d.bits) == d.bits) continue;
            *out = d;
            return true;
        }
        return false;
    }

private:
    bool have_ = false;
    std::uint8_t seen_ = 0;
    std::deque<Deed> wait_;
};

// Things that ask what struck them: the plants in the Lotus Forest that want Thunder and then let a chest appear, the candles and
// fireplaces of the Bizarre Room (Fire, Blizzard), the two in Traverse Town's Third District. A spell of the other player's is only
// shown here and strikes nothing, and what the thing remembers is its script's alone. So each game tells which spell struck which.
constexpr bool StruckWorld(std::uint32_t world) { return world == 3 || world == 4; }  // all the rooms that have such things
constexpr std::uint32_t kAskKind = 0x180001D8;  // the command: what kind of hit it was
constexpr bool Spell(std::uint32_t kind) { return kind >= 2 && kind <= 4; }  // Fire, Blizzard, Thunder

// Does a thing's script, from there to its end, wait for that very kind? `word(k)`: its instruction k.
template <class Word> bool WantsKind(Word word, std::uint32_t kind) {
    bool asked = false;
    for (std::uint32_t k = 0; k < 400; ++k) {
        const std::uint32_t w = word(k);
        if (w >> 24 == 5) return false;
        if (w == kAskKind) asked = true;
        if (asked && k && w == (0x09000000u | kind) && word(k - 1) >> 24 == 0x0A && word(k + 1) == 0x01000006) return true;  // number == kind
    }
    return false;
}

class StruckShare {
public:
    Struck ours = {};
    void Did(std::uint32_t world, std::uint32_t room, std::uint32_t set, std::uint32_t id, std::uint32_t kind) {
        ours.world = static_cast<std::uint8_t>(world), ours.room = static_cast<std::uint8_t>(room), ours.set = static_cast<std::uint8_t>(set);
        ours.thing[ours.count % 4] = static_cast<std::uint16_t>(id), ours.kind[ours.count % 4] = static_cast<std::uint8_t>(kind);
        ++ours.count;
    }
    void Silent() { have_ = false; }
    // The next one of theirs to do here, for this very version of the room; false = none. `ready`: it can be done now.
    bool Next(const Struck& t, std::uint32_t world, std::uint32_t room, std::uint32_t set, bool ready, std::uint32_t* id, std::uint32_t* kind) {
        if (!have_) have_ = true, seen_ = t.count;
        if (static_cast<std::uint8_t>(t.count - seen_) > 4) seen_ = static_cast<std::uint8_t>(t.count - 4);
        if (seen_ == t.count) return false;
        if (t.world != world || t.room != room || t.set != set) return seen_ = t.count, false;
        if (!ready) return false;
        const int at = seen_++ % 4;
        *id = 0x40000u | t.thing[at], *kind = t.kind[at];
        return Spell(*kind);
    }

private:
    bool have_ = false;
    std::uint8_t seen_ = 0;
};

// The trial in the Queen's court (world 4, room 3, version 1, scene 2): five boxes in an order thrown anew each time, one of them is
// chosen. It is one trial: the order is the same in both games, and whoever says yes first has chosen for both
// (the host's game has the last word).
constexpr bool Trial(std::uint32_t world, std::uint32_t room, std::uint32_t set, int scene) { return world == 4 && room == 3 && set == 1 && scene == 2; }
constexpr bool TrialBox(std::uint32_t id) { return id == 0x4000A || (id >= 0x40012 && id <= 0x40015); }
class TrialDice {
public:
    void Seed(std::uint32_t shared) { now_ = shared * 2654435761u + 12345; }
    std::int32_t Throw(std::int32_t most) {  // 0 to most, as the game rounds it
        now_ = now_ * 1103515245u + 12345;
        return static_cast<std::int32_t>(static_cast<float>(now_ >> 16 & 0x7FFF) / 32768.0f * static_cast<float>(most) + 0.5f);
    }

private:
    std::uint32_t now_ = 1;
};

// A fight that a room's script ends by the player's HP (Sabor in the tree house) is one fight: it ends for both once either is that low.
// there: the other player is in this room, in the fight or already in the scene after it; inField: walking about, so that 0 HP are real.
constexpr bool HpAsOne(std::uint32_t world) { return world == 5; }
constexpr std::int32_t ScriptHp(std::int32_t ours, std::int32_t theirs, bool there, bool inField) {
    return there && (theirs > 0 || inField) && theirs < ours ? theirs : ours;
}

// The black fruit in the Climbing Trees that Jane is behind breaks at the fifteenth hit, which the room's script counts: both players'
// hits are one count. The script only looks at a hit, and only for just that number, so the last one is always a hit of its own.
class FruitShare {
public:
    static constexpr std::int32_t kBreaks = 15;
    std::uint8_t told = 0;  // our player's hits, goes round at 256
    bool breaks = false;    // after Frame: theirs was the last one; set the count to one before it and let it be hit
    // The count as it has to be from here on.
    std::int32_t Frame(std::int32_t count, bool together, std::uint8_t theirs) {
        breaks = false;
        if (have_ && count > was_) told = static_cast<std::uint8_t>(told + count - was_);
        const std::uint8_t more = together && met_ ? static_cast<std::uint8_t>(theirs - seen_) : 0;
        if (together) seen_ = theirs;
        if (more && more < 128 && count < kBreaks) {
            count += more;
            if (count >= kBreaks) count = kBreaks - 1, breaks = true;
        }
        // (the hit that breaks it here is theirs, not one more of ours)
        was_ = breaks ? kBreaks : count, have_ = true, met_ = together;
        return count;
    }
    void Forget() { have_ = met_ = false; }

private:
    bool have_ = false, met_ = false;
    std::int32_t was_ = 0;
    std::uint8_t seen_ = 0;
};

// The Queen's crank tower: what its three cranks and the tower itself can still take is kept by the room's script, not as HP. Each
// game tells how much its own player has taken off so far, and takes off what the other one's has.
class CrankShare {
public:
    static constexpr int kParts = 4;
    // values: how it stands here, changed if the other game's hits count. Nothing in a part that is broken or can't be hit.
    bool Frame(std::int32_t* values, bool together, const std::uint8_t* theirs) {
        bool changed = false;
        for (int i = 0; i < kParts; ++i) {
            if (have_ && was_[i] > 0 && values[i] < was_[i] && values[i] > kBroken) told[i] = static_cast<std::uint8_t>(told[i] + was_[i] - values[i]);
            const std::uint8_t more = together && met_ ? static_cast<std::uint8_t>(theirs[i] - seen_[i]) : 0;
            if (together) seen_[i] = theirs[i];
            if (more && more < 128 && values[i] > 0) values[i] -= more, changed = true;
            was_[i] = values[i];
        }
        have_ = true, met_ = together;
        return changed;
    }
    void Forget() { have_ = met_ = false; }
    std::uint8_t told[kParts] = {};  // goes round at 256

private:
    static constexpr std::int32_t kBroken = -100;  // the script writes -111, -222 or -333 into a part that is done for
    bool have_ = false, met_ = false;
    std::int32_t was_[kParts] = {};
    std::uint8_t seen_[kParts] = {};
};

}  // namespace kh1coop
