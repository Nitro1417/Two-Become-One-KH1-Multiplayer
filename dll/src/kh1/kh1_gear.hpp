// Donald's and Goofy's gear and abilities are one set for both players (and that of a world's guest): the rules, without the game.
//
// The host's set is the one that counts. What a player changes in their own menu goes to the other: the host's at once, the other
// player's as an edit the host takes over and confirms: only the pieces they changed, so two players in their menus at the same time
// don't undo each other's (the same piece: the other player's, it comes later). A set that is
// different for another reason (an older save, Continue) is never an edit: the host's comes back.
// Only what is worn is shared. The bag stays each player's own; the game counts a worn piece in the bag as well and takes "worn, but
// not in the bag" for none left, so nothing can get lost or doubled.
#pragma once
#include <array>
#include <cstdint>
#include <cstring>

#include "kh1_proto.hpp"

namespace kh1coop {

constexpr std::uint32_t kGearMagic = 0x5731484B;  // "KH1W"
constexpr int kKits = 9, kWornMost = 8, kKitAbilities = 0x30;  // everybody but Sora
constexpr std::uint8_t kAbilityOff = 0x80;

#pragma pack(push, 1)
struct Kit {
    std::uint8_t weapon, slots;  // slots: how many accessories they can wear
    std::uint8_t worn[kWornMost];
    std::uint8_t abilities[kKitAbilities];  // kAbilityOff: has it, but off
};
using Kits = std::array<Kit, kKits>;
struct GearPacket {
    std::uint32_t magic;
    std::uint16_t version;
    std::uint8_t host, pending;  // pending: an edit of the other player's the host hasn't confirmed
    std::uint32_t edit;          // its number; from the host: the last one seen
    std::uint16_t changed[kKits];  // in that edit: bit 0 the weapon, 1 to 8 what is worn, 9 the abilities
    Kits kits;
};
#pragma pack(pop)

inline bool Same(const Kit& a, const Kit& b) { return std::memcmp(&a, &b, sizeof(a)) == 0; }
inline bool Same(const Kits& a, const Kits& b) { return std::memcmp(&a, &b, sizeof(a)) == 0; }

// `ours` with what they have on. An item of the wrong kind stays out, and what only one of the two saves knows stays as it is.
// kindOf(item): 1 = accessory, 2 + who = that character's weapon.
template <class KindOf>
Kit Merged(Kit ours, const Kit& theirs, int who, const KindOf& kindOf) {
    if (!ours.weapon || !theirs.weapon) return ours;  // hasn't joined yet
    if (kindOf(theirs.weapon) == 2 + who) ours.weapon = theirs.weapon;
    for (int i = 0; i < kWornMost && i < ours.slots && i < theirs.slots; ++i)
        if (!theirs.worn[i] || kindOf(theirs.worn[i]) == 1) ours.worn[i] = theirs.worn[i];
    // The two lists may be in another order: the first of a kind goes with the first of that kind.
    bool used[kKitAbilities] = {};
    for (std::uint8_t& a : ours.abilities) {
        if (!(a & ~kAbilityOff)) continue;
        for (int i = 0; i < kKitAbilities; ++i) {
            if (used[i] || ((theirs.abilities[i] ^ a) & ~kAbilityOff)) continue;
            used[i] = true, a = theirs.abilities[i];
            break;
        }
    }
    return ours;
}
template <class KindOf>
Kits Merged(Kits ours, const Kits& theirs, const KindOf& kindOf) {
    for (int k = 0; k < kKits; ++k) ours[k] = Merged(ours[k], theirs[k], k + 1, kindOf);
    return ours;
}

inline std::uint16_t Changes(const Kit& from, const Kit& to) {
    int bits = from.weapon != to.weapon;
    for (int i = 0; i < kWornMost; ++i) bits |= (from.worn[i] != to.worn[i]) << (1 + i);
    return static_cast<std::uint16_t>(bits | (std::memcmp(from.abilities, to.abilities, sizeof(to.abilities)) ? 1 << 9 : 0));
}
// What an edit asks for: ours, but for the pieces it changed.
inline Kit Edited(Kit ours, const Kit& theirs, std::uint16_t changed) {
    if (changed & 1) ours.weapon = theirs.weapon;
    for (int i = 0; i < kWornMost; ++i)
        if (changed >> (1 + i) & 1) ours.worn[i] = theirs.worn[i];
    if (changed >> 9 & 1) std::memcpy(ours.abilities, theirs.abilities, sizeof(ours.abilities));
    ours.slots = theirs.slots;
    return ours;
}

class GearShare {
public:
    void Forget() { known_ = heard_ = pending_ = false; }

    void Heard(const GearPacket& p) { theirs_ = p, heard_ = true; }

    // Only while the player walks around with no menu open. menuDone: one was open since the last time. True: `want` is to be put on.
    template <class KindOf>
    bool Step(bool host, const Kits& ours, bool menuDone, const KindOf& kindOf, Kits* want) {
        const bool changed = known_ && menuDone && !Same(ours, last_);
        const Kits before = ours;
        if (host) {
            last_ = ours, known_ = true;
            if (!heard_ || theirs_.host || !theirs_.pending || theirs_.edit == edit_) return false;
            edit_ = theirs_.edit;
            Kits asked;
            for (int k = 0; k < kKits; ++k) asked[k] = Edited(ours[k], theirs_.kits[k], theirs_.changed[k]);
            last_ = Merged(ours, asked, kindOf);
        } else {
            if (!heard_ || !theirs_.host) return false;
            if (known_ && changed) {
                if (!pending_) std::memset(changed_, 0, sizeof(changed_));
                for (int k = 0; k < kKits; ++k) changed_[k] |= Changes(last_[k], ours[k]);
                last_ = ours, pending_ = true, ++edit_;
                return false;
            }
            if (pending_ && theirs_.edit != edit_) return false;
            pending_ = false;
            last_ = Merged(ours, theirs_.kits, kindOf), known_ = true;
        }
        *want = last_;
        return !Same(last_, before);
    }

    bool Has() const { return known_; }
    GearPacket Say(bool host) const {
        GearPacket p {kGearMagic, kVersion, host, static_cast<std::uint8_t>(!host && pending_), edit_, {}, last_};
        std::memcpy(p.changed, changed_, sizeof(p.changed));
        return p;
    }
    void StartAt(std::uint32_t edit) { edit_ = edit; }  // so a game started anew doesn't repeat a number

private:
    Kits last_ {};
    GearPacket theirs_ {};
    bool known_ = false, heard_ = false, pending_ = false;
    std::uint32_t edit_ = 0;
    std::uint16_t changed_[kKits] = {};
};

}  // namespace kh1coop
