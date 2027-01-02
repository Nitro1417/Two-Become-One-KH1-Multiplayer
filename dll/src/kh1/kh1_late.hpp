#pragma once
// Who joins later, or lost the connection for a while, takes the host's story over and never sees the scenes that gave
// something: this says which gifts are owed then, as the KH2 mod's late_rewards.cpp. Chests aren't in it: which of them are
// open is each save's own. Pure logic, no game reads: tests/kh1_drops_test.cpp. The table is from the rooms' scripts: each
// gift with the story byte or bit that the same scene sets. Not in it: what lies on the floor after a Trinity mark, potions
// and the like out of a talk, Pooh's torn pages, what was gathered for the raft.
#include <cstdint>
#include <vector>

#include "kh1_drops.hpp"
#include "kh1_story.hpp"

namespace kh1coop {

constexpr std::uint8_t kLateToBag = 0xC;  // Given::whose

struct StoryMark {     // of the shared story (kh1_story.hpp): byte `at` is from..to
    std::uint16_t at;  // 0 = none
    std::uint8_t from, to, bit;  // bit: only this one counts, and it is set
};
constexpr StoryMark From(int at, int from, int to = 255) { return {static_cast<std::uint16_t>(at), static_cast<std::uint8_t>(from), static_cast<std::uint8_t>(to), 0}; }
constexpr StoryMark Bit(int at, int bit) { return {static_cast<std::uint16_t>(at), 0, 0, static_cast<std::uint8_t>(1 << bit)}; }
constexpr StoryMark kNever {};

struct LateGift {
    std::uint8_t world;
    std::uint8_t kind;   // kChestItem, kChestReward
    std::uint16_t what;
    StoryMark got;       // the scene that gives it has been
    StoryMark gone;      // it has been handed over since
    bool once = false;   // there is only one: nobody who has it gets another
    std::int8_t count = 1;
    std::uint8_t item = 0;  // what is handed over, for a reward
};

constexpr LateGift kLateGifts[] = {
    // Traverse Town
    {3, kChestReward, 56, From(0x904, 49), kNever},                 // Guard Armor: Brave Warrior
    {3, kChestReward, 0, From(0x904, 49), kNever},                  // ... Leon and the others: Elixir
    {3, kChestReward, 1, From(0x904, 49), kNever, true},            // ... an ability
    {3, kChestReward, 2, From(0x10F, 1), kNever},                   // Aerith
    {3, kChestItem, 187, From(0x904, 66), From(0x904, 70), true},   // Old Book
    {3, kChestReward, 18, From(0x904, 62), From(0x12B, 1), true, 1, 209},   // Earthshine
    {3, kChestReward, 27, From(0x904, 140), kNever, true},          // Oathkeeper
    {3, kChestItem, 203, From(0x912, 30), From(0x904, 92), true},   // Navi-G Pieces, Navi-Gummi
    {3, kChestItem, 205, From(0x904, 140), From(0x904, 150), true},
    {3, kChestReward, 152, From(0x13E, 1), kNever},
    {3, kChestReward, 92, From(0x139, 1), kNever, true},            // Merlin and the Fairy Godmother: Spellbinder
    {3, kChestReward, 93, From(0x13A, 1), kNever, true},            // Dream Rod
    {3, kChestReward, 47, From(0x138, 1), kNever, true},            // Dream Shield
    {3, kChestReward, 38, From(0x12F, 1), kNever, true},            // Lord Fortune
    {3, kChestReward, 52, From(0x23F, 1), kNever},                  // the puppies' home: 40 of them, 50...
    {3, kChestReward, 113, From(0x240, 1), kNever},
    {3, kChestReward, 53, From(0x241, 1), kNever},
    {3, kChestReward, 54, From(0x242, 1), kNever},
    {3, kChestReward, 55, From(0x244, 1), kNever},
    {3, kChestItem, 211, From(0xB37, 1), kNever},                   // Postcards
    {3, kChestItem, 211, Bit(0xB40, 6), kNever},
    {3, kChestItem, 211, Bit(0xB40, 7), kNever},
    {3, kChestItem, 211, Bit(0xB40, 4), kNever},
    {3, kChestItem, 211, Bit(0xB40, 3), kNever},
    {3, kChestItem, 211, Bit(0xB3E, 6), kNever},
    {3, kChestItem, 211, Bit(0xB3E, 5), kNever},
    {3, kChestReward, 103, From(0xB3F, 1), kNever}, {3, kChestItem, 211, From(0xB3F, 1), kNever, false, -1},  // each one posted
    {3, kChestReward, 104, From(0xB3F, 2), kNever}, {3, kChestItem, 211, From(0xB3F, 2), kNever, false, -1},
    {3, kChestReward, 105, From(0xB3F, 3), kNever}, {3, kChestItem, 211, From(0xB3F, 3), kNever, false, -1},
    {3, kChestReward, 106, From(0xB3F, 4), kNever}, {3, kChestItem, 211, From(0xB3F, 4), kNever, false, -1},
    {3, kChestReward, 107, From(0xB3F, 5), kNever}, {3, kChestItem, 211, From(0xB3F, 5), kNever, false, -1},
    {3, kChestReward, 108, From(0xB3F, 6), kNever}, {3, kChestItem, 211, From(0xB3F, 6), kNever, false, -1},
    {3, kChestReward, 109, From(0xB3F, 7), kNever}, {3, kChestItem, 211, From(0xB3F, 7), kNever, false, -1},
    {3, kChestReward, 110, From(0xB3F, 8), kNever}, {3, kChestItem, 211, From(0xB3F, 8), kNever, false, -1},
    {3, kChestReward, 111, From(0xB3F, 9), kNever}, {3, kChestItem, 211, From(0xB3F, 9), kNever, false, -1},
    {3, kChestReward, 112, From(0xB3F, 10), kNever}, {3, kChestItem, 211, From(0xB3F, 10), kNever, false, -1},
    // Wonderland
    {4, kChestItem, 223, Bit(0xB8E, 7), Bit(0xB66, 7), true},       // the evidence
    {4, kChestItem, 224, Bit(0xB8E, 6), Bit(0xB66, 7), true},
    {4, kChestItem, 225, Bit(0xB8E, 5), Bit(0xB66, 7), true},
    {4, kChestItem, 226, Bit(0xB8E, 4), Bit(0xB66, 7), true},
    {4, kChestReward, 57, From(0x907, 48), kNever},                 // Trickmaster: Ifrit's Horn
    {4, kChestItem, 201, From(0x907, 48), From(0x904, 66), true},
    // Deep Jungle
    {5, kChestItem, 217, From(0x607, 1), From(0x905, 32), true},    // slides
    {5, kChestItem, 218, From(0x608, 1), From(0x905, 32), true},
    {5, kChestItem, 219, From(0x609, 1), From(0x905, 32), true},
    {5, kChestItem, 220, From(0x60A, 1), From(0x905, 32), true},
    {5, kChestItem, 221, From(0x60B, 1), From(0x905, 32), true},
    {5, kChestItem, 222, From(0x60C, 1), From(0x905, 32), true},
    {5, kChestReward, 59, From(0x905, 66), kNever},                 // Sabor: White Fang
    {5, kChestItem, 200, From(0x905, 92), From(0x904, 66), true},
    {5, kChestReward, 19, From(0x905, 95), kNever, true},           // Jungle King
    {5, kChestReward, 143, From(0xBB9, 1), kNever},                 // vine swinging
    {5, kChestReward, 144, From(0xBBA, 1), kNever},
    {5, kChestReward, 145, From(0xBBB, 1), kNever},
    {5, kChestReward, 146, From(0xBBC, 1), kNever},
    {5, kChestReward, 147, From(0xBB5, 1), kNever},
    // 100 Acre Wood
    {6, kChestReward, 42, From(0x810, 1), From(0x12C, 1), true, 1, 207},    // Naturespark
    {6, kChestReward, 43, From(0x811, 1), kNever},
    {6, kChestReward, 44, From(0x813, 1), kNever},
    {6, kChestReward, 45, From(0x814, 1), kNever},
    {6, kChestReward, 46, From(0x80F, 1), kNever},
    // Agrabah
    {8, kChestReward, 60, From(0x908, 53), kNever},                 // Ray of Light
    {8, kChestReward, 20, From(0x908, 120), kNever, true},          // Three Wishes
    {8, kChestReward, 150, From(0x908, 150), kNever},               // Kurt Zisa
    // Olympus Coliseum
    {0xB, kChestItem, 229, From(0x30E, 1), From(0x30E, 2), true},     // Entry Pass
    {0xB, kChestReward, 58, From(0x906, 37), kNever},                 // Inferno Band
    {0xB, kChestItem, 230, From(0x325, 1), kNever, true},             // Hero License
    {0xB, kChestReward, 30, From(0x302, 10), kNever, true},           // Cloud: Sonic Blade
    {0xB, kChestReward, 29, From(0x35D, 1), kNever, true},            // Herc's Shield
    {0xB, kChestReward, 32, From(0xC81, 1, 1), kNever, true},         // the cups' abilities
    {0xB, kChestReward, 34, From(0xC83, 1, 1), kNever, true},
    {0xB, kChestReward, 48, From(0x329, 3), kNever, true},            // Olympia
    {0xB, kChestReward, 94, From(0x33E, 1), kNever}, {0xB, kChestReward, 98, From(0x342, 1), kNever},   // alone, against the clock
    {0xB, kChestReward, 95, From(0x33F, 1), kNever}, {0xB, kChestReward, 99, From(0x343, 1), kNever},
    {0xB, kChestReward, 96, From(0x340, 1), kNever}, {0xB, kChestReward, 100, From(0x344, 1), kNever},
    {0xB, kChestReward, 97, From(0x341, 1), kNever, true}, {0xB, kChestReward, 101, From(0x345, 1), kNever, true},
    {0xB, kChestReward, 26, From(0x346, 1), kNever, true},            // Metal Chocobo
    {0xB, kChestReward, 28, From(0x348, 1), kNever, true},            // Genji Shield
    {0xB, kChestReward, 25, From(0x347, 1), kNever, true},            // Lionheart
    {0xB, kChestReward, 148, From(0x369, 1), kNever, true},           // Diamond Dust
    {0xB, kChestReward, 149, From(0x36A, 1), kNever, true},           // One-Winged Angel
    // Monstro
    {0xC, kChestReward, 37, From(0x909, 46), kNever},
    // Atlantica
    {9, kChestItem, 210, From(0x90A, 50), From(0x90A, 60), true},   // Crystal Trident
    {9, kChestReward, 14, From(0x90A, 83), kNever, true},           // Ursula: Mermaid Kick
    {9, kChestReward, 23, From(0x90A, 100), kNever, true},          // Crabclaw
    {9, kChestItem, 6, Bit(0xC29, 7), kNever}, {9, kChestItem, 4, Bit(0xC29, 6), kNever}, {9, kChestItem, 144, Bit(0xC29, 5), kNever},  // clams
    {9, kChestItem, 253, Bit(0xC29, 4), kNever}, {9, kChestItem, 254, Bit(0xC29, 3), kNever}, {9, kChestItem, 7, Bit(0xC29, 2), kNever},
    {9, kChestItem, 7, Bit(0xC29, 1), kNever}, {9, kChestItem, 253, Bit(0xC29, 0), kNever}, {9, kChestItem, 144, Bit(0xC2A, 7), kNever},
    {9, kChestItem, 6, Bit(0xC2A, 6), kNever}, {9, kChestItem, 254, Bit(0xC2A, 5), kNever}, {9, kChestItem, 7, Bit(0xC2A, 4), kNever},
    {9, kChestItem, 144, Bit(0xC2A, 3), kNever}, {9, kChestItem, 4, Bit(0xC2A, 2), kNever}, {9, kChestItem, 7, Bit(0xC2A, 1), kNever},
    {9, kChestItem, 253, Bit(0xC2A, 0), kNever},
    // Halloween Town
    {0xA, kChestItem, 227, From(0x90C, 30), From(0x90C, 40), true},   // Forget-Me-Not
    {0xA, kChestReward, 61, From(0x90C, 98), kNever},                 // Oogie Boogie: Holy Circlet
    {0xA, kChestReward, 22, From(0x90C, 110), kNever, true},          // Pumpkinhead
    // Neverland
    {0xD, kChestReward, 31, From(0x90D, 53), kNever},                 // Raven's Claw
    {0xD, kChestReward, 35, From(0x90D, 83), kNever, true},           // Hook: Ars Arcanum
    {0xD, kChestItem, 204, From(0x90D, 100), From(0x904, 92), true},
    {0xD, kChestReward, 21, From(0x90D, 103), kNever, true},          // Fairy Harp
    {0xD, kChestReward, 15, From(0x90D, 103), kNever, true},          // Glide
    {0xD, kChestItem, 255, Bit(0xCE1, 7), kNever}, {0xD, kChestItem, 152, Bit(0xCE1, 6), kNever}, {0xD, kChestItem, 253, Bit(0xCE1, 5), kNever},  // the clock
    {0xD, kChestItem, 152, Bit(0xCE1, 4), kNever}, {0xD, kChestItem, 154, Bit(0xCE1, 3), kNever}, {0xD, kChestItem, 254, Bit(0xCE1, 2), kNever},
    {0xD, kChestItem, 154, Bit(0xCE1, 1), kNever}, {0xD, kChestItem, 153, Bit(0xCE1, 0), kNever}, {0xD, kChestItem, 255, Bit(0xCE2, 7), kNever},
    {0xD, kChestItem, 153, Bit(0xCE2, 6), kNever}, {0xD, kChestItem, 253, Bit(0xCE2, 5), kNever}, {0xD, kChestItem, 8, Bit(0xCE2, 4), kNever},
    // Hollow Bastion
    {0xF, kChestItem, 188, From(0xD2E, 2, 2), From(0xD2E, 3), true}, {0xF, kChestItem, 189, From(0xD2F, 2, 2), From(0xD2F, 3), true},  // emblem pieces
    {0xF, kChestItem, 190, From(0xD30, 2, 2), From(0xD30, 3), true}, {0xF, kChestItem, 191, From(0xD31, 2, 2), From(0xD31, 3), true},
    {0xF, kChestItem, 178, From(0xD34, 10, 19), From(0xD34, 20), true}, {0xF, kChestItem, 179, From(0xD35, 10, 19), From(0xD35, 20), true},  // books
    {0xF, kChestItem, 180, From(0xD36, 10, 19), From(0xD36, 20), true}, {0xF, kChestItem, 181, From(0xD37, 10, 19), From(0xD37, 20), true},
    {0xF, kChestItem, 182, From(0xD38, 10, 19), From(0xD38, 20), true}, {0xF, kChestItem, 183, From(0xD39, 10, 19), From(0xD39, 20), true},
    {0xF, kChestItem, 184, From(0xD3A, 10, 19), From(0xD3A, 20), true}, {0xF, kChestItem, 185, From(0xD3B, 10, 19), From(0xD3B, 20), true},
    {0xF, kChestReward, 24, From(0x50F, 1), kNever, true},            // Belle: Divine Rose
    {0xF, kChestReward, 36, From(0x90E, 90), kNever},                 // Riku
    {0xF, kChestReward, 17, From(0x90E, 110), From(0x12E, 1), true, 1, 208},  // Maleficent: Fireglow
    {0xF, kChestReward, 33, From(0x90E, 130), kNever, true},          // Riku again: Ragnarok
    {0xF, kChestReward, 62, From(0x90E, 185), kNever},                // Behemoth: Omega Arts
    {0xF, kChestReward, 151, From(0x518, 1), kNever},                 // the Unknown
    // End of the World
    {0x10, kChestReward, 16, From(0x90F, 51), kNever, true},           // Chernabog: Superglide
};

inline bool Holds(const StoryMark& m, const std::uint8_t* story) {
    if (!m.at) return false;
    const std::uint8_t b = story[m.at];
    return m.bit ? b & m.bit : b >= m.from && b <= m.to;
}

struct LateOwed {
    Given gift;  // count < 0: handed over
    bool once;
};

// Our story as it was and as the other game made it: what our player should have got, or handed over, in between.
inline std::vector<LateOwed> OwedFor(const std::uint8_t* before, const std::uint8_t* after) {
    std::vector<LateOwed> owed;
    for (const LateGift& l : kLateGifts) {
        const auto place = static_cast<std::uint16_t>(l.world << 8);
        const bool got = Holds(l.got, before), gone = Holds(l.gone, after);
        if (!got && !gone && Holds(l.got, after)) owed.push_back({{place, l.kind, kLateToBag, l.what, l.count}, l.once});
        if (got && gone && !Holds(l.gone, before)) owed.push_back({{0, kChestItem, 0, static_cast<std::uint16_t>(l.item ? l.item : l.what), -1}, false});
    }
    return owed;
}

// The Keyblade: in every bag from the start, and put in the hand by the night on the islands and by the arrival in Traverse Town. Whoever
// joined later with a save from before that, or a new game, fought on with the wooden sword (2027-01-01). Its mark: Traverse Town has begun.
constexpr int kKingdomKey = 81, kDreamFirst = 82, kWoodenSword = 85;
constexpr bool MissedKeyblade(int worn, int townStep) { return worn >= kDreamFirst && worn <= kWoodenSword && townStep > 0; }

// Donald or Goofy stands beside our player and isn't in the party: a room's script took them out as it opened, and the scene that lets
// them join was over before we came back (Guard Armor's square). The next level one of them gained crashed the game, as its message
// looks for their place in the party (2027-01-01).
class MateBack {
public:
    static constexpr std::uint32_t kAfterMs = 3000;  // that scene, if it is still to come, begins sooner
    // calm: no scene, and the other player's game runs this fight with them in it. true = they join now.
    bool Frame(bool stands, bool inParty, bool calm, std::uint32_t nowMs) {
        if (!stands || inParty || !calm) return waits_ = false;
        if (!waits_) waits_ = true, since_ = nowMs;
        if (nowMs - since_ < kAfterMs) return false;
        return waits_ = false, true;
    }

private:
    bool waits_ = false;
    std::uint32_t since_ = 0;
};

// A world's guest (Tarzan, Ariel...) joins in a scene and stays behind when F6 goes to another world. Who came back with F6, or was
// elsewhere for that scene, had none: Deep Jungle's scenes at the cliff count on him and crashed both games (2027-01-01).
class GuestAlong {
public:
    static constexpr std::uint32_t kAfterMs = 3000;  // a scene takes him from one game a moment before the other
    static constexpr int kFirst = 3, kLast = 8;
    static bool Is(int who) { return who >= kFirst && who <= kLast; }
    // Our party's guest and theirs, 0 = none. calm: both walk around in the same world. Returns who is to join us, 0 = nobody.
    int Frame(int world, int ours, int theirs, bool calm, std::uint32_t nowMs) {
        if (world != world_) world_ = world, had_ = left_ = waits_ = false;
        if (ours) had_ = true;
        else if (had_) left_ = true;  // the story took him: theirs will go too
        if (ours || left_ || !calm || !Is(theirs)) return waits_ = false, 0;
        if (!waits_) waits_ = true, since_ = nowMs;
        if (nowMs - since_ < kAfterMs) return 0;
        return waits_ = false, theirs;
    }

private:
    int world_ = -1;
    bool had_ = false, left_ = false, waits_ = false;
    std::uint32_t since_ = 0;
};

}  // namespace kh1coop
