#pragma once
// Story scenes and story progress for two games: the rules. Pure logic, no game reads: tests/kh1_story_test.cpp.
#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

namespace kh1coop {

// A scene that starts in one game starts in the other as well when both players are in the same version of the room, and
// the faster one waits where it gives the controls back and at its end (as the KH2 mod's scene_sync.cpp). A scene is one of
// the room's numbered programs, or one of the two below. Plain talk with somebody is no scene: each player has their own.
// `count` goes up with each scene a game starts by itself: one started for the other player is no news to them.
constexpr std::uint32_t kKindMask = 0x80000000;  // of what our player talked to or examined: it was a thing, not somebody
// A talk with somebody is each player's own: joined, it put the other one beside whoever was talked to, once into a wall, for a few
// words on the beach (first playtest). What such a talk starts that has a number is a scene like any other.
inline bool OnesOwnTalk(std::uint32_t talk) { return talk && !(talk & kKindMask); }

// Deep Jungle's scenes have no numbers at all. There a talk is a scene of both once it moves the story on: how far a world is, or which
// of Jane's slides have been looked at. The scripts write that as the scene begins.
constexpr bool NoNumbers(std::uint32_t world) { return world == 5; }
class StoryMoves {
public:
    void Begins(const std::uint8_t* story) { std::memcpy(was_, story + kFrom, kSize), std::memcpy(slides_, story + kSlides, kSlideCount), have_ = true; }
    bool Moved(const std::uint8_t* story) const { return have_ && (std::memcmp(was_, story + kFrom, kSize) || std::memcmp(slides_, story + kSlides, kSlideCount)); }
    void Forget() { have_ = false; }

private:
    static constexpr int kFrom = 0x900, kSize = 0x10, kSlides = 0x612, kSlideCount = 7;
    std::uint8_t was_[kSize] = {}, slides_[kSlideCount] = {};
    bool have_ = false;
};

class SceneShare {
public:
    static constexpr int kTalk = 254;  // came from examining something, and can be skipped
    static constexpr int kOwn = 255;   // the room's own program: it runs in both games by itself, never started for the other
    static constexpr int kGraceFrames = 30;              // most scenes start in both games by themselves: a load, both walk in
    static constexpr std::uint32_t kLongestMs = 60000;   // at one place
    std::uint8_t count = 0;
    std::uint8_t places = 0;  // waiting places of this scene we have come to

    // The scene to start now for the other player's sake, 0 = none.
    int Frame(int mine, bool together, int theirs, std::uint8_t theirCount) {
        if (mine) last_ = mine;
        else places = 0, waiting_ = gaveUp_ = false;
        if (!together) return frames_ = 0;
        if (!theirs || theirs == mine || theirs == kOwn) return seen_ = theirCount, have_ = true, frames_ = 0;
        if (mine || (have_ && theirCount == seen_)) return frames_ = 0;
        return ++frames_ > kGraceFrames ? theirs : 0;
    }
    void Started(int number, bool forThem, std::uint8_t theirCount) {
        if (forThem) seen_ = theirCount, have_ = true;
        else ++count;
        last_ = number, before_ = 0;
        frames_ = 0;
        places = 0;
        waiting_ = gaveUp_ = false;
    }
    // One scene ends in another: its places count anew, or two games that came to it by different ways never agree again.
    void Follows(int number) {
        if (number != last_) before_ = last_, places = 0, waiting_ = gaveUp_ = false;
        last_ = number;
    }
    // Asked each frame at a waiting place: true = wait for them to come to it too. `behindIsBefore`: also while they are still in
    // the scene ours came from (the arena: their round goes on).
    bool Holds(int mine, bool together, int theirs, std::uint8_t theirPlaces, std::uint32_t nowMs, bool behindIsBefore = false) {
        if (!waiting_) waiting_ = true, since_ = nowMs, ++places;
        heldMs_ = nowMs - since_;
        // Once is enough: the next place, where our player could walk already, held the scene for a minute more (Kairi's talk, 2027-01-01).
        if (heldMs_ >= kLongestMs) gaveUp_ = true;
        return waiting_ = !gaveUp_ && together && (theirs == mine ? theirPlaces < places : behindIsBefore && theirs && theirs == before_);
    }
    std::uint32_t HeldMs() const { return waiting_ ? heldMs_ : 0; }
    std::uint32_t LastHeldMs() const { return heldMs_; }
    int Last() const { return last_; }  // the last one we were in

private:
    bool have_ = false, waiting_ = false, gaveUp_ = false;
    std::uint8_t seen_ = 0;
    int frames_ = 0, last_ = 0, before_ = 0;
    std::uint32_t since_ = 0, heldMs_ = 0;
};

// Scenes to the game in which the player plays: one runs as oneself there and sees the other, both start together, and what comes
// after it waits for both. The race on the island.
struct PlayedScene { std::uint8_t world, room, event; };
constexpr PlayedScene kPlayed[] = {{1, 2, 3}, {4, 3, 2}};  // ({4, 3, 2}: only in the version with the trial, see Trial)
constexpr bool Played(std::uint32_t world, std::uint32_t room, int event) {
    for (const PlayedScene& p : kPlayed)
        if (p.world == world && p.room == room && p.event == event) return true;
    return false;
}

// A scene the other player started in our room by talking to somebody or examining something: our player isn't pulled out of what they
// do (playtest 2027-01-01). The other one waits at its start, and ours joins with F6, or by coming near.
class JoinAsk {
public:
    static constexpr float kNear = 300, kLevel = 200;  // as close as two who go up to somebody together
    // theirs: the scene to start for their sake (SceneShare::Frame), 0 = none. talk: what they started it at, 0 = it came by itself (a
    // fight is over, a door): that one starts for both. away, height: between the two. Returns the scene to start now.
    int Frame(int theirs, bool talk, float away, float height) {
        if (!theirs) return asks_ = joins_ = false, 0;
        asks_ = talk && !joins_ && !(away < kNear && height < kLevel);
        return asks_ ? 0 : theirs;
    }
    bool Asks() const { return asks_; }
    bool Join() { return asks_ && (joins_ = true); }  // F6; false: nobody asked

private:
    bool asks_ = false, joins_ = false;
};

// Whoever comes to a story scene first waits at its very start until the other player is there too, as at a story spot in the KH2 mod.
// A scene is one the game offers to skip (`story`), which it says in its first steps. Our player may call it off.
class SceneGate {
public:
    static constexpr std::uint32_t kAloneMs = 10000;  // in the same room and still not in it: their game doesn't have this one
    // there: the other player is in the game somewhere; together: in this room; theyCame: to the start of a scene of it.
    // patient: they will come to it, however long they take (they are still choosing).
    bool Holds(int scene, bool story, bool there, bool together, bool theyCame, std::uint32_t nowMs, bool patient = false) {
        if (!scene) return came_ = open_ = left_ = met_ = false;
        if (!came_ && !story) return false;
        if (!came_) came_ = true, since_ = nowMs;
        if (left_) return true;  // until the room is gone
        if (open_) return false;
        if (together && (!met_ || patient)) metAt_ = nowMs;  // (in a menu or a shop they can't come along yet)
        met_ = together;
        why_ = !there ? "nobody to wait for" : together && theyCame ? "both are here" : together && !patient && nowMs - metAt_ >= kAloneMs ? "they don't get it" : nullptr;
        return !(open_ = why_ != nullptr);
    }
    void Anew() { came_ = open_ = left_ = met_ = false; }  // the scene has gone over into one that has a start of its own
    void GoOn() { open_ = true, why_ = "our player goes on alone"; }
    void Leave() { left_ = true; }
    bool Came() const { return came_ && !left_; }
    bool Waits() const { return came_ && !open_; }
    bool Leaves() const { return left_; }
    std::uint32_t Since() const { return since_; }
    const char* Why() const { return why_ ? why_ : ""; }

private:
    bool came_ = false, open_ = false, left_ = false, met_ = false;
    std::uint32_t since_ = 0, metAt_ = 0;
    const char* why_ = nullptr;
};

// The story in the save: one row of bytes (story variables, how far each world is, what stands where, each room's version).
// The host's is the story of both; what the friend's own scripts change goes to the host and comes back with the rest. Both
// write the same bytes in a scene they see together, so most changes meet the same change.
constexpr int kStoryHosts = 0xA80 + 0x400 + 0xEC;  // from here on only the host writes: both type a name for the raft, the host's is it
// Each player's own, taken from the host only as one joins and never given: enemies beaten on the way to Leon (kLeonBeaten). The rooms' scripts add them up by themselves.
constexpr bool OwnCount(int at) { return at == 0x10B || at == 0x10C; }
constexpr int kRaftNameSize = 0x10, kStoryBytes = kStoryHosts + kRaftNameSize;
constexpr int kStoryFar = 0x900, kStoryFarEnd = 0x910;  // how far each world's story is: only ever goes up between the games

#pragma pack(push, 1)
struct StoryEdit {
    std::uint16_t at;
    std::uint8_t was, is;
};
#pragma pack(pop)

// Deep Jungle's five gorillas to save, each in a room of its own: whoever saves the fifth moves the story on. Two players who save the
// last two at the same time each know of four, and it never would: then the host's story does, once it has both. True if it had to.
inline bool AllGorillas(std::uint8_t* story) {
    constexpr int kJungle = 0x905, kSaved = 0x60D;
    if (story[kJungle] != 50) return false;
    for (int i = 0; i < 5; ++i)
        if (!story[kSaved + i]) return false;
    story[kJungle] = 53;
    return true;
}

// The host's side of an edit: taken if the byte is still as the friend knew it.
inline bool TakeEdit(std::uint8_t* story, const StoryEdit& e) {
    if (e.at >= kStoryHosts) return false;
    std::uint8_t& b = story[e.at];
    const bool far = e.at >= kStoryFar && e.at < kStoryFarEnd;
    if (b == e.is || (far ? e.is < b : b != e.was)) return false;
    return b = e.is, true;
}

// Is a save's story further than the other's anywhere? Then it is another playthrough, or ahead: never overwritten unasked.
inline bool Ahead(const std::uint8_t* mine, const std::uint8_t* theirs) {
    for (int i = kStoryFar; i < kStoryFarEnd; ++i)
        if (mine[i] > theirs[i]) return true;
    return false;
}

// The matches in the arena before the cups (version 0 of the room): rounds 1 to 7, and from 10 on what comes between them (the win, Phil's
// talks). The game doesn't mark them as a match (InMatch), and each scene loads the files of the next, so nobody can be put into one:
// whoever comes back plays them from the first, its enemies gone at once, and is there in seconds.
constexpr bool FirstMatches(std::uint32_t world, std::uint32_t room, std::uint32_t set, int program) { return world == 11 && room == 2 && !set && program > 0 && program < 10; }
// But not past the other player, who listens to Phil meanwhile (2027-01-01: three empty rounds ahead): then ours stays in its round.
class MatchLate {
public:
    // round: ours, 0 = none; theirs: their program; follows: their game runs the room. true = our scripts wait.
    bool Holds(int round, int theirs, bool theyPlay, bool follows) {
        if (!follows || (!round && !theirs)) return late_ = false;
        if (round && !was_) late_ = theirs != round;  // it begins, and they are somewhere else in it
        was_ = round;
        if (round && theirs == round) late_ = false;
        return late_ && round && theirs >= 10 && !theyPlay;
    }

private:
    bool late_ = false;
    int was_ = 0;
};

// A scene looks at the story when it starts: whoever joins it needs the story as it was just before, or the same door opens in one
// game and only gets talked about in the other. So at a scene's start the story from before it goes out first.
class StoryCalm {
public:
    static constexpr std::uint32_t kStartMs = 600;  // longer than the other game waits before it joins
    // The story to send now. waits: at the scene's start (SceneGate), however long.
    const std::uint8_t* Frame(const std::uint8_t* story, bool inScene, bool loads, std::uint32_t nowMs, bool waits = false) {
        if (inScene && !was_) since_ = nowMs, first_ = have_;
        if (waits) since_ = nowMs;
        was_ = inScene;
        if (!inScene) std::memcpy(calm_, story, kStoryBytes), have_ = true;
        else if (loads || nowMs - since_ >= kStartMs) first_ = false;
        return !inScene || first_ ? calm_ : story;
    }
    bool Calm() const { return !was_ || first_; }   // that story is from outside a scene
    bool Starts() const { return was_ && first_; }  // ... from just before the one that has begun
    const std::uint8_t* Before() const { return have_ && was_ ? calm_ : nullptr; }  // in a scene: the story from just before it
    void Forget() { have_ = was_ = first_ = false; }

private:
    bool have_ = false, was_ = false, first_ = false;
    std::uint32_t since_ = 0;
    std::uint8_t calm_[kStoryBytes] = {};
};

class StoryFriend {
public:
    static constexpr int kMost = 240;  // edits in one packet
    bool On() const { return on_; }
    void Off() { on_ = undone_ = false, sent_.clear(); }
    // From here on our story is the host's: what differs now is theirs to give.
    void Begin(const std::uint8_t* story) { std::memcpy(base_, story, kStoryBytes), on_ = joins_ = true, undone_ = false, sent_.clear(), std::memset(told_, 0, sizeof(told_)), ++number_; }

    // Our own changes the host doesn't have yet, the same packet until it is answered or there are more.
    const std::vector<StoryEdit>& Edits(const std::uint8_t* story) {
        if (!on_) return sent_;
        std::vector<StoryEdit> all;
        for (int i = 0; i < kStoryHosts && all.size() < kMost; ++i)
            if (story[i] != base_[i] && !OwnCount(i)) all.push_back({static_cast<std::uint16_t>(i), base_[i], story[i]});
        const bool same = all.size() == sent_.size() && (all.empty() || !std::memcmp(all.data(), sent_.data(), all.size() * sizeof(StoryEdit)));
        if (!same && !all.empty()) {
            for (const StoryEdit& e : sent_) tried_[e.at] = e.is, told_[e.at] = true;  // the host may still take this one
            sent_ = std::move(all), ++number_, undone_ = false;
        } else if (!same) {  // a Continue took all of it back
            for (const StoryEdit& e : sent_) tried_[e.at] = e.is, told_[e.at] = true;
            sent_.clear(), ++number_, undone_ = true;
        }
        return sent_;
    }
    bool Undone() const { return undone_; }  // the host has to hear that there is nothing any more
    std::uint32_t Number() const { return number_; }  // of that packet

    // Puts the host's story into ours, except for changes of ours it has no answer to. Returns how many bytes changed.
    int Take(std::uint8_t* story, const std::uint8_t* host, std::uint32_t answered) {
        if (!on_) return 0;
        for (int i = 0; i < kStoryBytes; ++i)  // it took what we had before our last change: that one is still to come
            if (told_[i] && host[i] == tried_[i]) base_[i] = host[i], told_[i] = false, Unsend(i);
        if ((!sent_.empty() || undone_) && answered == number_) {  // whatever it had before that one, it won't take any more
            for (const StoryEdit& e : sent_) base_[e.at] = e.is;
            std::memset(told_, 0, sizeof(told_));
            sent_.clear(), undone_ = false;
        }
        int n = 0;
        for (int i = 0; i < kStoryBytes; ++i) {
            if (OwnCount(i) && !joins_) continue;
            if (story[i] != base_[i] && i < kStoryHosts) {
                if (story[i] == host[i]) base_[i] = host[i];
                continue;
            }
            n += story[i] != host[i];
            story[i] = base_[i] = host[i];
        }
        joins_ = false;
        for (std::size_t k = 0; k < sent_.size();) {  // the host came to the same by itself
            if (base_[sent_[k].at] == sent_[k].is) sent_[k] = sent_.back(), sent_.pop_back();
            else ++k;
        }
        return n;
    }

private:
    void Unsend(int at) {
        for (std::size_t k = 0; k < sent_.size(); ++k)
            if (sent_[k].at == at) return sent_[k] = sent_.back(), sent_.pop_back();
    }
    bool joins_ = false;  // the host's story hasn't been taken yet
    bool on_ = false, undone_ = false;
    std::uint8_t base_[kStoryBytes] = {}, tried_[kStoryBytes] = {};
    bool told_[kStoryBytes] = {};
    std::vector<StoryEdit> sent_;
    std::uint32_t number_ = 0;
};

}  // namespace kh1coop
