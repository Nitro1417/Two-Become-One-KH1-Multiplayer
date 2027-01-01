#pragma once
// KH1 co-op: what enemies drop lies in both games, and either player's pickup counts for both, once. Pure logic, no game
// reads: tests/kh1_drops_test.cpp. The game's side: kh1_drops.cpp.
#include <cmath>
#include <cstdint>
#include <cstring>
#include <deque>

namespace kh1coop {

constexpr int kOrbTypes = 7, kMunnyTypes = 3, kDropItems = 3;  // orbs: 0 to 2 munny (1, 5, 20), 3 and 4 HP, 5 and 6 MP
constexpr int kLastItem = 0xFF;

#pragma pack(push, 1)
struct Drop {  // one enemy's, already rolled
    std::uint16_t id;       // DropIds; 0 = nobody told the other game of it
    std::uint16_t place;    // world << 8 | room
    std::uint8_t orbs[kOrbTypes], items[kDropItems];  // 0 = no item
    std::uint8_t mode;      // how they come out; kFromRow: as out of a pot
    float at[4];
};
struct Taken {
    std::uint16_t id;
    std::uint8_t item;      // 0 = an orb, of this type:
    std::uint8_t orb;
};
struct TakenList {         // a jump into a heap of orbs is one message, or sword hits would wait behind it
    std::uint8_t count;
    Taken taken[31];
};
struct ChestOpened {
    std::uint16_t chest;
    std::uint8_t kind;      // ChestKind
    std::uint16_t what;     // the item, the gummi block, how much munny, the reward's number
};
struct Broken {            // a pot or the like: it breaks in both games, for one drop
    Drop drop;
    std::uint32_t thing;    // of its placement record: the same in both games
    std::uint8_t how;       // Leaves
};
struct Bought {            // for the other player
    std::uint8_t item, count;
    std::uint8_t back;     // they had no room: the buyer keeps it
};
struct Given {             // by a room's script: a scene, a talk, a boss's reward
    std::uint16_t place;
    std::uint8_t kind;      // ChestKind: kChestItem, kChestMunny, kChestReward
    std::uint8_t whose;     // an item: 0 = Sora's pockets first, else the bag
    std::uint16_t what;     // the item, the reward's number
    std::int16_t count;     // less than 0: handed over
    std::uint8_t again = 0; // the sender has had it before, and a Continue took it back
    std::uint8_t set = 0;   // the room's version
    std::uint32_t at = 0;   // which instruction of its script gives it, 0 = not known
    std::uint32_t of = 0;   // whose script: a thing's or somebody's id, 0 = the room's
    std::int16_t x = 0, z = 0;  // where that thing lies, 0 0 = not known
    bool operator==(const Given& o) const { return place == o.place && kind == o.kind && what == o.what && count == o.count && !Another(o); }
    // The island's two logs are the same item, and each lies there once: one for each player in the same minute is two logs. Another
    // version of the room has the same gift at another place of the script, so there nobody can tell.
    // What falls from a palm is the same thing in both games, and yet each player's own: those lie apart.
    bool Another(const Given& o) const {
        return at && o.at && (at != o.at || of != o.of || ((x || z) && (o.x || o.z) && Apart(x - o.x, z - o.z))) && place == o.place && set == o.set;
    }
    static bool Apart(float dx, float dz) { return dx * dx + dz * dz > 150.0f * 150.0f; }
};
#pragma pack(pop)
enum Leaves : std::uint8_t {  // how the other game's copy goes
    kBreaks, kLightBreaks,     // pots: the light kind is just taken away
    kFades, kIsTaken,          // things that hand over their item themselves, when hit or when Sora comes near
    kOfScript,                 // none: a room's script put it out, Broken::thing is its instruction
    kEmpty,                    // a thing with nothing in it, like the arena's barrels: it only goes
    kPicked,                   // the room's script gave its item (Given) and took it away
};
constexpr std::uint8_t kFromRow = 3;
enum ChestKind : std::uint8_t { kChestItem = 0, kChestGummi = 1, kChestMunny = 3, kChestScene = 5, kChestReward = 7 };  // kChestScene: nothing in it, the room's script goes on

inline bool Valid(const Drop& d) {
    for (float v : d.at)
        if (!std::isfinite(v) || std::fabs(v) > 1e6f) return false;
    int n = 0;
    for (std::uint8_t c : d.orbs) n += c;
    return d.id && d.mode <= kFromRow && n <= 200;
}
inline bool Valid(const Taken& t) { return t.item || t.orb < kMunnyTypes; }
inline bool Valid(const TakenList& l) {
    for (int i = 0; i < l.count; ++i)
        if (i >= 31 || !Valid(l.taken[i])) return false;
    return l.count > 0;
}
inline bool Valid(const ChestOpened& c) {
    if (c.chest >= 0x200) return false;
    if (c.kind == kChestItem || c.kind == kChestGummi) return c.what && c.what <= kLastItem;
    if (c.kind == kChestScene) return true;
    return (c.kind == kChestMunny && c.what <= 10000) || (c.kind == kChestReward && c.what < 0x400);
}

inline bool Valid(const Broken& b) { return Valid(b.drop) && b.drop.mode == kFromRow && b.thing && b.how <= kPicked; }
inline bool Valid(const Given& g) {
    if (!g.count) return false;
    if (g.kind == kChestItem) return g.what && g.what <= kLastItem && g.count >= -99 && g.count <= 99;
    return (g.kind == kChestMunny && g.count > 0) || (g.kind == kChestReward && g.what < 0x400 && g.count == 1);
}
inline bool Valid(const Bought& b) { return b.item && b.count && b.count <= 99; }

// What has broken in this room, for each game: a thing drops once, whoever breaks it. If both do in the same moment, before
// either has heard of the other's, the host's drop counts and the friend's own orbs on the floor become the host's.
class BrokenThings {
public:
    static constexpr std::uint32_t kSameMoment = 3000;  // ms: later it is another one, back after its player left the room
    enum Way { kPutOut, kIgnore, kRename };

    void Clear() { things_.clear(); }
    bool Dropped(std::uint32_t thing) const { return Find(thing) != nullptr; }
    void Ours(std::uint32_t thing, std::uint16_t drop, std::uint32_t now) { Set({thing, now, drop}); }
    // Theirs: what to do with their drop. kRename: *ours is the id that is now theirs.
    Way Theirs(std::uint32_t thing, bool host, std::uint32_t now, std::uint16_t* ours) {
        const Thing* t = Find(thing);
        if (t && t->drop && now - t->at < kSameMoment) {
            if (host) return kIgnore;
            *ours = t->drop;
            Set({thing, now, 0});
            return kRename;
        }
        Set({thing, now, 0});
        return kPutOut;
    }

private:
    struct Thing {
        std::uint32_t thing, at;
        std::uint16_t drop;  // ours, 0 = theirs
    };
    const Thing* Find(std::uint32_t thing) const {
        for (const Thing& t : things_)
            if (t.thing == thing) return &t;
        return nullptr;
    }
    void Set(const Thing& n) {
        for (Thing& t : things_)
            if (t.thing == n.thing) return void(t = n);
        if (things_.size() >= 128) things_.pop_front();
        things_.push_back(n);
    }
    std::deque<Thing> things_;
};

// What the rooms' scripts give, once for each player. In a scene together both games run the same script and give their own;
// what only one of them was there for comes to the other as well. Nobody can tell beforehand which it is, so theirs is kept
// until our own script had the time to give the same. The story comes over with the next load only: until then our player can
// do the very same thing again, and has had what it gives.
class SceneGifts {
public:
    static constexpr std::uint32_t kCrossingMs = 5000;  // both gave it before either had heard of the other's
    static constexpr std::uint32_t kOursMayComeMs = 3000, kStoryComesMs = 10000;
    static constexpr std::uint32_t kStillThereMs = 180000;  // so long after its gift came with the story a scene can still be running
    enum Way { kGiveAndTell, kGive, kNothing };

    Way Ours(Given& g, std::uint32_t now) {  // sets g.again
        if (Same(late_, g, now, kStillThereMs)) return Add(kept_, g, now), kNothing;
        if (Remove(waiting_, g, now, ~0u)) return Add(since_, g, now), Add(had_, g, now), kGive;
        if (Remove(paid_, g, now, ~0u)) return Add(kept_, g, now), kNothing;
        g.again = Remove(again_, g, now, ~0u);
        Add(ours_, g, now), Add(since_, g, now), Add(had_, g, now);
        return kGiveAndTell;
    }
    void Theirs(const Given& g, std::uint32_t now) {
        if (Remove(ours_, g, now, kCrossingMs)) return;
        if (g.again && !Remove(again_, g, now, ~0u)) return;  // we have it from the first time
        if (Same(late_, g, now, kStillThereMs)) return;
        Add(waiting_, g, now);
    }
    // The story that came over says that our player should have it (kh1_late.hpp). False: they have, or it is on its way.
    bool Late(const Given& g, std::uint32_t now) {
        if (Same(had_, g, now, ~0u) || Same(waiting_, g, now, ~0u, false)) return false;
        return Add(late_, g, now), true;
    }
    // The game copies the save as a room is entered, and Continue puts that back: what our own scripts gave since is gone, and
    // comes once more with the scene. What came from the other player stays (kh1_copy.hpp).
    void Copied() { since_.clear(), kept_.clear(); }
    void Continued(std::uint32_t now) {
        for (const One& o : since_) Add(again_, o.gift, now), Same(had_, o.gift, now, ~0u);
        for (const One& o : kept_) Add(paid_, o.gift, now);
        Copied();
    }
    void Loaded() { had_.clear(), late_.clear(); }  // another save
    // Asked each frame. free: our player walks around, no script has them. True: *g is to be paid now.
    bool Pay(int place, bool free, std::uint32_t now, Given* g) {
        if (place != place_) {
            place_ = place;
            for (std::size_t i = paid_.size(); i--;)
                if (now - paid_[i].at >= kStoryComesMs) paid_.erase(paid_.begin() + i);
        }
        if (!free) return freeAt_ = now, false;
        for (std::size_t i = 0; i < waiting_.size(); ++i) {
            const One o = waiting_[i];
            if (o.gift.place == place && (now - o.at < kOursMayComeMs || now - freeAt_ < kOursMayComeMs)) continue;
            waiting_.erase(waiting_.begin() + i);
            Add(paid_, o.gift, now), Add(had_, o.gift, now);
            return *g = o.gift, true;
        }
        return false;
    }
    void Clear() { ours_.clear(), waiting_.clear(), paid_.clear(), again_.clear(), had_.clear(), late_.clear(), Copied(); }

private:
    struct One {
        Given gift;
        std::uint32_t at;
    };
    using List = std::deque<One>;
    static void Add(List& l, const Given& g, std::uint32_t now) {
        if (l.size() >= 256) l.pop_front();
        l.push_back({g, now});
    }
    static bool Same(List& l, const Given& g, std::uint32_t now, std::uint32_t within, bool out = true) {  // in any room of that world
        for (std::size_t i = 0; i < l.size(); ++i)
            if (const Given& o = l[i].gift; o.kind == g.kind && o.what == g.what && (o.count < 0) == (g.count < 0) && !o.Another(g) && (!g.place || o.place >> 8 == g.place >> 8) && now - l[i].at <= within) {
                if (out) l.erase(l.begin() + i);
                return true;
            }
        return false;
    }
    static bool Remove(List& l, const Given& g, std::uint32_t now, std::uint32_t within) {
        for (std::size_t i = 0; i < l.size(); ++i)
            if (l[i].gift == g && now - l[i].at <= within) return l.erase(l.begin() + i), true;
        return false;
    }
    List ours_, waiting_, paid_;
    List had_, late_;  // all that came with its scene; what came with the story instead, its scene may still be running there
    List since_, kept_, again_;  // since the room was entered: had by our own script, not given as we had it; taken back by a Continue
    int place_ = -1;
    std::uint32_t freeAt_ = 0;
};

// What a room's script puts on the floor, by the instruction it comes from: one drop, whether one game runs the script or both.
// Each time counts for itself: the second time here is the second time there. A room loaded again starts anew.
class ScriptDrops {
public:
    static constexpr std::uint32_t kCrossingMs = 5000;
    void Clear() { ours_.clear(), theirs_.clear(); }
    // Our script is about to: false = theirs lies here already.
    bool Ours(std::uint32_t at) {
        for (std::size_t i = 0; i < theirs_.size(); ++i)
            if (theirs_[i] == at) return theirs_.erase(theirs_.begin() + i), false;
        return true;
    }
    void Told(std::uint32_t at, std::uint16_t drop, std::uint32_t now) {
        if (ours_.size() >= 64) ours_.pop_front();
        ours_.push_back({at, now, drop});
    }
    // As BrokenThings::Theirs.
    BrokenThings::Way Theirs(std::uint32_t at, bool host, std::uint32_t now, std::uint16_t* ours) {
        for (std::size_t i = 0; i < ours_.size(); ++i) {
            if (ours_[i].at != at || now - ours_[i].when >= kCrossingMs) continue;
            *ours = ours_[i].drop;
            ours_.erase(ours_.begin() + i);
            return host ? BrokenThings::kIgnore : BrokenThings::kRename;
        }
        if (theirs_.size() >= 64) theirs_.pop_front();
        theirs_.push_back(at);
        return BrokenThings::kPutOut;
    }

private:
    struct One {
        std::uint32_t at, when;
        std::uint16_t drop;
    };
    std::deque<One> ours_;
    std::deque<std::uint32_t> theirs_;
};

// A line of the shop's list with another name in it: the game's text with the letters exchanged, its control codes as they are
// (each has a fixed number of bytes behind it, as in exe+0x1C31C0). False: no letters in it, or too long.
inline bool WithName(const std::uint8_t* line, const std::uint8_t* name, std::uint8_t* out, int size) {
    int n = 0;
    bool named = false;
    const auto put = [&](std::uint8_t c) { return n < size - 1 ? (out[n++] = c, true) : false; };
    while (const std::uint8_t c = *line) {
        const bool letter = (c == 1 && named) || c >= 0x20;
        if (letter && !named)
            for (const std::uint8_t* l = name; *l; ++l)
                if (!put(*l)) return false;
        if (letter) named = true, ++line;
        else {
            const int more = c >= 5 && c <= 7 ? 2 : c == 0xB || c == 0xD ? 3 : c >= 9 && c <= 0x1F ? 1 : 0;
            for (int i = 0; i <= more; ++i)
                if (!put(*line++)) return false;
        }
    }
    out[n] = 0;
    return named;
}

// `text` with every "Sora" in it made `name` ("his" too, if `her`). False: he isn't in it, or `out` is too small.
inline bool WithoutSora(const std::uint8_t* text, const std::uint8_t* name, bool her, std::uint8_t* out, int size) {
    static constexpr std::uint8_t kSora[] = {0x3D, 0x53, 0x56, 0x45}, kHis[] = {1, 0x4C, 0x4D, 0x57}, kHer[] = {1, 0x4C, 0x49, 0x56};
    const auto is = [&](const std::uint8_t (&word)[4]) {
        for (int i = 0; i < 4; ++i)
            if (text[i] != word[i]) return false;  // stops at the end of the text
        return true;
    };
    int n = 0;
    bool there = false;
    const auto put = [&](std::uint8_t c) { return n < size - 1 ? (out[n++] = c, true) : false; };
    while (*text) {
        const bool sora = is(kSora), his = !sora && her && is(kHis) && (text[4] < 0x20 || text[4] == 1);
        if (!sora && !his) {
            if (!put(*text++)) return false;
            continue;
        }
        there |= sora;
        for (const std::uint8_t *l = sora ? name : kHer, *end = sora ? nullptr : kHer + 4; l != end && *l; ++l)
            if (!put(*l)) return false;
        text += 4;
    }
    out[n] = 0;
    return there;
}

// "Potion (Buddy)": what the other player found. The line has room for 20 letters: of a long name, what fits, but at least 6.
// False: `out` is too small, or there is no name.
inline bool FoundBy(const std::uint8_t* item, const std::uint8_t* whole, std::uint8_t* out, int size) {
    int n = 0, letters = 17;
    std::uint8_t name[21] {};
    for (const std::uint8_t* s = item; *s && letters > 6; ++s) --letters;
    for (int i = 0; i < letters && whole[i]; ++i) name[i] = whole[i];
    const auto put = [&](const std::uint8_t* s) {
        while (*s && n < size - 1) out[n++] = *s++;
        return !*s;
    };
    static constexpr std::uint8_t kOpen[] = {0x01, 0x74, 0}, kClose[] = {0x75, 0};
    const bool all = put(item) && put(kOpen) && *name && put(name) && put(kClose);
    out[n] = 0;
    return all;
}

// The shop's list has our line between Stock and Cancel; its own code is to see it without, and a gift as something for Stock.
struct ShopChoice {
    int chosen, choices;  // lines count from 1; the last is Cancel
    bool gift;
};
inline ShopChoice AsWithoutUs(int chosen, int choices) {
    const int ours = choices - 1;
    return {chosen >= ours ? chosen - 1 : chosen, choices - 1, chosen == ours};
}

// Numbers for drops: the two games' never meet, whoever runs the room.
class DropIds {
public:
    std::uint16_t Next(bool host) {
        n_ = n_ % 0x7FFF + 1;
        return static_cast<std::uint16_t>(n_ | (host ? 0x8000 : 0));
    }

private:
    int n_ = 0;
};

// How much of each drop hasn't been taken by anybody. Both games keep the same books: a pickup pays its own player at once and
// the other one when they hear of it, but only while there is one left. Both took the last one at the same moment: each has
// been paid for it, and hearing of the other's changes nothing.
class DropBooks {
public:
    void Add(const Drop& d) {
        for (auto it = drops_.begin(); it != drops_.end(); ++it)
            if (it->id == d.id) {
                drops_.erase(it);
                break;
            }
        if (drops_.size() >= 64) drops_.pop_front();
        drops_.push_back(d);
    }
    // One of them is taken, by us or by them. False: it was paid for before. A drop we don't know: always true.
    bool Take(const Taken& t) {
        if (!t.id) return true;
        for (Drop& d : drops_) {
            if (d.id != t.id) continue;
            if (!t.item) return t.orb < kOrbTypes && d.orbs[t.orb] && d.orbs[t.orb]--;
            for (std::uint8_t& item : d.items)
                if (item == t.item) return item = 0, true;
            return false;
        }
        return true;
    }

private:
    std::deque<Drop> drops_;
};

}  // namespace kh1coop
