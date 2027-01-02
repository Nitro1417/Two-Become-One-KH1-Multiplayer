#pragma once
// KH1 co-op: what the two games tell each other, how a late or uneven stream of it is smoothed. Pure logic, no sockets and no game reads: tests/kh1_proto_test.cpp.
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace kh1coop {

// How each message begins: "KH1" and a letter of its own. All of them are here, so that two can't have the same one.
constexpr std::uint32_t Tag(char letter) { return 0x0031484B | static_cast<std::uint32_t>(letter) << 24; }
constexpr std::uint32_t kPoseMagic = Tag('P'), kFoeMagic = Tag('F'), kHitMagic = Tag('H'), kStartMagic = Tag('N'), kOverMagic = Tag('G'), kGearMagic = Tag('W'),
                        kLimitMagic = Tag('E'), kSummonMagic = Tag('C'), kStoryMagic = Tag('S'), kSheetMagic = Tag('M'), kFlightMagic = Tag('f'), kShipMagic = Tag('g'),
                        kFireMagic = Tag('h');
constexpr std::uint32_t kTags[] = {kPoseMagic, kFoeMagic, kHitMagic, kStartMagic, kOverMagic, kGearMagic, kLimitMagic, kSummonMagic, kStoryMagic, kSheetMagic, kFlightMagic, kShipMagic, kFireMagic};
constexpr bool TagsDiffer() {
    for (const auto& a : kTags)
        for (const auto& b : kTags)
            if (&a != &b && a == b) return false;
    return true;
}
static_assert(TagsDiffer(), "two messages begin alike: whoever looks first takes both");
constexpr std::uint16_t kVersion = 22;            // raised when Pose or a rule of the two changes: both players need the same
constexpr int kMotionSlots = 352;                 // a .mset's slot table

enum class Character : std::uint8_t { kSora, kRiku, kKairi, kCount };

// Pose::flags
constexpr std::uint8_t kInRoom = 1;    // in a room of a world, not loading: a place to meet up at (also during a scene)
constexpr std::uint8_t kLoadingNow = 2;
constexpr std::uint8_t kLoadDone = 4;  // with kLoadingNow: ready behind the black screen
constexpr std::uint8_t kAtEvent = 8;   // a scene has been running for a while
constexpr std::uint8_t kBattle = 16;   // in battle stance: another way to stand, walk and run in the same slot
constexpr std::uint8_t kPlainHands = 32;  // the other thing the game chooses such a variant by (Variant in kh1_game.hpp)
constexpr std::uint8_t kPaused = 64;      // the game's PAUSE is up
constexpr std::uint8_t kRuns = 128;       // this game runs the enemies of its room (RoomRun in kh1_fight.hpp)
constexpr std::uint8_t kNoEntrance = 0xFF;

#pragma pack(push, 1)
// A player did something to a thing of the room that stays so (kh1_deed.hpp): the other game does the same.
struct Deed {
    std::uint8_t count;       // goes up with each
    std::uint8_t world, room, set;
    std::uint32_t id;         // the thing
    std::int32_t how;         // the command picked at its prompt, or kDeedHit: something was done to it
    std::uint16_t at;         // the story byte it changed, from kStoryB, and which bits of it were set
    std::uint8_t bits;
};
// The last things of the room their spells struck that ask which spell it was (kh1_deed.hpp), the newest at (count - 1) % 4.
struct Struck {
    std::uint8_t count;
    std::uint8_t world, room, set;
    std::uint16_t thing[4];   // id & 0xFFFF: all of them are 0x4xxxx
    std::uint8_t kind[4];
};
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
    std::uint8_t pauseCount;  // goes up when this player pauses or goes on themselves (PauseShare)
    std::uint8_t set;         // which version of the room
    std::uint8_t event;       // the story scene running, 0 = none (SceneShare in kh1_story.hpp)
    std::uint8_t eventCount, eventPlaces;
    std::uint8_t skips;       // goes up when the host skips a scene
    std::uint32_t talk;       // who or what it was started at, 0 = nothing
    std::uint8_t defence;     // Sora's, for what enemies do to them in the other game
    std::uint8_t enemyHp;     // 1 to 3: the host's Enemy HP
    std::uint8_t holds;       // bit 0: the Keyblade is out; bit 1: Aero blows around them; bit 2: hovers (flying, swimming); bit 3: their main menu is open;
                              // bit 4: has come to the start of the room's scene; bit 5: waits there for the other player (SceneGate);
                              // bit 6: the scripts had the camera as the scene started; bit 7: and the gauges were hidden
    std::uint8_t blade;       // which Keyblade they wear, from 1; 0 = none
    char name[21];
    std::uint16_t number;     // of this pose: a gap is a lost one (LinkMeter)
    std::uint32_t echoMs;     // the newest timeMs heard from the other game, 0 = none, and how long ago that was
    std::uint16_t heldMs;
    std::uint32_t lender;     // the enemy whose motions they have for a moment (kh1_grab.cpp), 0 = none
    std::uint8_t voice, voiceCount;  // the last line of a fight they said, how many so far (kh1_voice.cpp)
    std::uint8_t locked;      // what they can't use yet: 8 magic, 0x10 items, 0x20 talking
    Deed deed;                // what they did last to a thing of the room
    Struck struck;
    std::uint8_t pick;        // the box of the trial they chose (kTrialBoxes), 0 = none yet
    std::uint8_t cranks[4];   // what they have taken off the crank tower's parts so far (CrankShare); in Deep Jungle [0]: hits on the fruit (FruitShare)
    std::uint8_t reads;       // bit 1: they started the scene in `event` by talking or examining (JoinAsk); bit 0: `field` is 0 only because they talk to somebody or examine something by themselves: they still stand there
    std::uint8_t guest;       // the world's guest in their party (GuestAlong), 0 = none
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

// Whether the other player's figure stands in our room. In a scene of ours it doesn't: the scene has its own Sora.
inline bool StandsHere(const Pose* peer, const Pose& mine) {
    return peer && (peer->field || peer->reads & 1) && mine.field && peer->world == mine.world && peer->room == mine.room;
}

// What stays locked. The Dive locks all three; its lessons open talking and items, Traverse Town opens magic. Who joins later never
// gets to those rooms: past the Dive the first two are open, and what one player can use the other can.
constexpr std::uint32_t kLockMagic = 8, kLockItems = 0x10, kLockTalk = 0x20;
constexpr std::uint32_t StillLocked(std::uint32_t mine, bool there, std::uint8_t theirs) {
    return mine & ~(kLockItems | kLockTalk) & ~(there ? ~static_cast<std::uint32_t>(theirs) & kLockMagic : 0);
}

// The main menu stops our player in the middle of a step, and the other game would have them walk on the spot: they stand there.
// 0 to 3: standing and the ways to walk and run.
constexpr std::uint32_t MotionShown(std::uint32_t motion, bool menu) { return menu && motion <= 3 ? 0 : motion; }

inline float WrapAngle(float a) {
    constexpr float kPi = 3.14159265f;
    a = std::fmod(a + kPi, 2 * kPi);
    return a < 0 ? a + kPi : a - kPi;
}

// How good the connection is, for the F3 panel: from the poses alone, no packet of its own.
class LinkMeter {
public:
    static constexpr int kSamples = 20;
    static constexpr std::uint32_t kSampleMs = 250;  // loss: over the last five seconds

    void Say(Pose* mine, std::uint32_t nowMs) {
        mine->number = ++said_;
        const std::uint32_t held = nowMs - theirAt_;
        const bool fresh = any_ && held < 2000;
        mine->echoMs = fresh ? theirMs_ : 0, mine->heldMs = static_cast<std::uint16_t>(fresh ? held : 0);
    }
    void Heard(const Pose& p, std::uint32_t nowMs) {
        const int step = static_cast<std::int16_t>(p.number - last_);
        if (any_ && step <= 0 && step > -100) return void(++late_);
        if (!any_ || step < 0 || step > 1000) {  // the first one, or their game was started again
            Clear();
        } else {
            missed_ += step - 1;
            const std::int32_t uneven = static_cast<std::int32_t>((nowMs - p.timeMs) - (theirAt_ - theirMs_));
            jitter_ += (std::fabs(static_cast<float>(uneven)) - jitter_) / 16;
        }
        any_ = true, ++got_, last_ = p.number, theirMs_ = p.timeMs, theirAt_ = nowMs;
        const std::uint32_t round = nowMs - p.echoMs - p.heldMs;
        if (!p.echoMs || round > 10000) return;
        ping_ = ping_ < 0 ? static_cast<float>(round) : ping_ + (static_cast<float>(round) - ping_) / 16;
    }
    void Frame(std::uint32_t nowMs) {
        if (count_ && nowMs - sampleAt_ < kSampleMs) return;
        sampleAt_ = nowMs;
        samples_[next_] = {got_, missed_, said_};
        next_ = (next_ + 1) % kSamples;
        if (count_ < kSamples) ++count_;
    }
    void Clear() { any_ = false, got_ = missed_ = late_ = 0, count_ = next_ = 0, jitter_ = 0, ping_ = -1; }

    int Ping() const { return ping_ < 0 ? -1 : static_cast<int>(ping_ + 0.5f); }  // -1 = not known yet
    int Jitter() const { return static_cast<int>(jitter_ + 0.5f); }
    std::uint32_t Late() const { return late_; }
    float Loss() const {  // in percent
        const Sample& old = Old();
        const std::uint32_t got = got_ - old.got, missed = missed_ - old.missed;
        return got + missed ? 100.0f * missed / (got + missed) : 0.0f;
    }
    int In() const { return PerSecond(got_ - Old().got); }  // poses a second
    int Out() const { return PerSecond(static_cast<std::uint16_t>(said_ - Old().said)); }

private:
    struct Sample {
        std::uint32_t got, missed;
        std::uint16_t said;
    };
    Sample Old() const { return count_ ? samples_[(next_ + kSamples - count_) % kSamples] : Sample {got_, missed_, said_}; }
    int PerSecond(std::uint32_t n) const { return count_ > 1 ? static_cast<int>(n * 1000 / ((count_ - 1) * kSampleMs)) : 0; }

    bool any_ = false;
    std::uint16_t said_ = 0, last_ = 0;
    std::uint32_t theirMs_ = 0, theirAt_ = 0, got_ = 0, missed_ = 0, late_ = 0, sampleAt_ = 0;
    int count_ = 0, next_ = 0;
    float jitter_ = 0, ping_ = -1;
    Sample samples_[kSamples] = {};
};

// The end of a room load: both games leave the black screen together when they load the same room. Each asks this for
// itself; neither is the leader. `peer` = the last thing heard of the other game, null = never or not connected.
class LoadWait {
public:
    static constexpr std::uint32_t kLongestMs = 5000, kSilentMs = 2000;
    // Patience: still in the scene we came from; in the Dive no limit, as they may be choosing (kSilentMs ends it if they are gone).
    static constexpr std::uint32_t kSceneMs = 30000, kDiveMs = 24 * 3600 * 1000;
    bool Holds(const Pose* peer, std::uint32_t peerAgeMs, std::uint8_t world, std::uint8_t room, std::uint32_t nowMs,
               std::uint32_t patienceMs = 0) {  // they aren't here yet but will come: wait this long for them
        if (!waiting_) waiting_ = true, since_ = nowMs, over_ = false;
        if (!over_)
            why_ = !peer || peerAgeMs >= kSilentMs                                                ? "nobody to wait for"
                 : nowMs - since_ < patienceMs                                                    ? nullptr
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

// The shared PAUSE, for two players in the same room, as in the KH2 mod: what one of them does, the other's game does too,
// so either can end it. Only a player's own doing counts (`count`): a pause that followed another is no news.
class PauseShare {
public:
    std::uint8_t count = 0;
    bool Wants() const { return want_; }   // what our game should be: act when it differs from what it is
    // paused = our game now; together = they are in our room and heard of lately.
    void Frame(bool paused, bool together, bool peerPaused, std::uint8_t peerCount) {
        if (paused != was_) {
            if (paused != want_) ++count, followed_ = false;  // nobody asked for it: our player did
            was_ = want_ = paused;
        }
        if (together) {
            const bool news = !together_ || peerCount != peerCount_;
            if (news && peerPaused != want_ && (together_ || peerPaused)) want_ = peerPaused, followed_ = peerPaused;
            peerCount_ = peerCount;
        } else if (followed_) {
            want_ = followed_ = false;  // they went away: don't leave us in their pause
        }
        together_ = together;
    }

private:
    bool was_ = false, want_ = false, together_ = false, followed_ = false;
    std::uint8_t peerCount_ = 0;
};

// Is the other game still there? Silence this long after it was connected = lost; the player may go on alone until it is
// back, which it notices by itself (as the KH2 mod's link_watch.cpp).
class LinkWatch {
public:
    static constexpr std::uint32_t kLostMs = 3000;
    enum State { kNever, kConnected, kLost, kAlone };
    State Frame(std::uint32_t ageMs) {
        if (ageMs < kLostMs) state_ = kConnected;
        else if (state_ == kConnected) state_ = kLost;
        return state_;
    }
    void GoOnAlone() { if (state_ == kLost) state_ = kAlone; }
    State Now() const { return state_; }

private:
    State state_ = kNever;
};

// Nobody fights a boss alone (asked for 2027-01-01). The scene before him waits for both; but whoever's game was closed in the middle of
// it was only waited for up to the title. So with a boss here and them elsewhere the game stands still until they come, or alone is chosen.
class BossWait {
public:
    static constexpr std::uint32_t kAfterMs = 1500;  // they can be a moment behind in the same room change
    // boss: one is alive in our room; free: our player could fight now; here: they are in the same room. Nothing counts without a connection.
    bool Frame(bool boss, bool free, bool connected, bool here, std::uint32_t nowMs) {
        if (!boss || (connected && here)) return alone_ = waits_ = away_ = false;
        if (!connected || alone_) return waits_ && connected;
        if (waits_) return true;
        if (!free) return away_ = false;
        if (!away_) away_ = true, since_ = nowMs;
        return waits_ = nowMs - since_ >= kAfterMs;
    }
    bool Waits() const { return waits_; }
    void GoOnAlone() { alone_ = true, waits_ = away_ = false; }

private:
    bool alone_ = false, waits_ = false, away_ = false;
    std::uint32_t since_ = 0;
};
// What the other player's game says meanwhile: at an event (kAtEvent) in battle stance, and no scene runs.
constexpr bool WaitsAtBoss(std::uint8_t flags, std::uint8_t event) { return !event && (flags & (kAtEvent | kBattle)) == (kAtEvent | kBattle); }

// Somebody comes into a room whose boss the other player fights already, and the room opens with the scene before the fight (Genie Jafar:
// the story moves on only after him). Alone it makes no sense, and the other one's game waits: it is skipped.
constexpr bool OpeningMissed(bool opens, bool sameRoom, bool theyAreFree, bool theyFightBoss) { return opens && sameRoom && theyAreFree && theyFightBoss; }
// Is the other player back in a boss fight? Once it waits for them, standing in the room isn't enough: they have to be able to move.
constexpr bool BackAtBoss(bool sameRoom, bool canMove, bool waited) { return sameRoom && (canMove || !waited); }

// Who came into the other one's world last? After a Game Over each game goes on from a copy of its own, made where its player last came in by
// a door: for whoever had come by F6 that can be another world. They are brought along then, and the other one stays.
class WhoJoined {
public:
    void Frame(int mine, int theirs) {  // worlds, -1 = in none (a load, the title)
        const int was = mine_, theirsWas = theirs_;
        if (mine >= 0) mine_ = mine;
        if (theirs >= 0) theirs_ = theirs;
        if (mine_ != was) iJoined_ = mine_ == theirsWas;
        if (theirs_ != theirsWas) theyJoined_ = theirs_ == was;
    }
    // Our player is the one to go; if nobody knows, the friend is.
    bool IGo(bool host) const { return iJoined_ != theyJoined_ ? iJoined_ : !host; }

private:
    int mine_ = -1, theirs_ = -1;
    bool iJoined_ = false, theyJoined_ = false;
};
class TogetherAgain {
public:
    static constexpr std::uint32_t kSoonMs = 500, kLaterMs = 6000, kLongestMs = 60000;  // later: the friend, should the host not have come
    void Begins(bool sameRoom, bool iGo, bool host, std::uint32_t nowMs) { on_ = sameRoom, goes_ = iGo, host_ = host, at_ = nowMs, free_ = false; }
    // calm: both stand in a room and can move; same: in the same one. true = go to them now.
    bool Frame(bool calm, bool same, std::uint32_t nowMs) {
        if (!on_) return false;
        if (nowMs - at_ > kLongestMs || (calm && same)) return on_ = false;
        if (!calm) return free_ = false;
        if (!free_) free_ = true, since_ = nowMs;
        if (!goes_ && host_) return false;
        if (nowMs - since_ < (goes_ ? kSoonMs : kLaterMs)) return false;
        on_ = false;
        return true;
    }

private:
    bool on_ = false, goes_ = false, host_ = false, free_ = false;
    std::uint32_t at_ = 0, since_ = 0;
};

// The other player went down in our room: said once each time.
class WentDown {
public:
    bool Frame(const Pose* peer, const Pose& mine) {
        const bool here = peer && peer->field && mine.field && peer->world == mine.world && peer->room == mine.room;
        if (!here) return stood_ = false;
        const bool fell = stood_ && !peer->hp;
        stood_ = peer->hp > 0;
        return fell && mine.hp > 0;  // both: that is a Game Over
    }

private:
    bool stood_ = false;
};

// The other player stands still until ours comes to the same scene, or through the same platform of the Dive. Ours is told, and
// again every so often for as long as it lasts (the KH2 mod's line stays up until both have accepted).
class WaitedFor {
public:
    static constexpr std::uint32_t kAfterMs = 1500, kEveryMs = 15000;  // most waits are over before that: both were on their way
    bool Frame(bool waits, bool canSee, std::uint32_t nowMs) {
        if (!waits) return on_ = false;
        if (!on_) on_ = true, next_ = nowMs + kAfterMs;
        if (!canSee || static_cast<std::int32_t>(nowMs - next_) < 0) return false;
        return next_ = nowMs + kEveryMs, true;
    }

private:
    bool on_ = false;
    std::uint32_t next_ = 0;
};

// Two players who come out of the same door stand in each other. For a moment after either appears, each goes half of what
// is missing to kClear, kClear in all at most (the KH2 mod's spawn_step.cpp). Gives the step for this frame.
class StepApart {
public:
    static constexpr float kClear = 110.0f, kMost = 8.0f;
    static constexpr float kCloser = 60.0f;  // by a save point: its prompt reaches 50 from its middle
    static constexpr int kFrames = 45, kGuestFirst = 15;
    void Reset() { left_ = 0, wasHere_ = false, inField_ = false; }
    void Alone() { left_ = 0, wasHere_ = false, inField_ = true; }  // in the field, and they aren't here nor on their way
    // side: host 1, friend -1. here = the other one stands in this room at (px, pz).
    bool Frame(float side, float x, float z, float yaw, bool here, float px, float pz, float* dx, float* dz, float clear = kClear) {
        if (!inField_) left_ = kFrames, wait_ = 0, went_ = 0, tx_ = x + std::cos(yaw) * side * clear / 2, tz_ = z - std::sin(yaw) * side * clear / 2,
                       cx_ = std::cos(yaw) * side, cz_ = -std::sin(yaw) * side;
        else if (here && !wasHere_ && !left_) left_ = kFrames, wait_ = kGuestFirst, went_ = 0, tx_ = x, tz_ = z,
                       cx_ = std::cos(yaw) * side, cz_ = -std::sin(yaw) * side;
        inField_ = true;
        wasHere_ = here;
        if (!left_) return false;
        --left_;
        if (wait_ && wait_--) return false;
        float vx = tx_ - x, vz = tz_ - z;
        if (here) {
            const float ax = x - px, az = z - pz, d = std::hypot(ax, az), need = (clear - d) / 2 + 1;
            if (d >= clear) return false;
            vx = d > 20 ? ax / d * need : cx_ * need;
            vz = d > 20 ? az / d * need : cz_ * need;
        }
        const float n = std::hypot(vx, vz);
        if (n < 2) return false;
        const float f = n > kMost ? kMost / n : 1;
        if ((went_ += n * f) > clear) return left_ = 0, false;
        return *dx = vx * f, *dz = vz * f, true;
    }

private:
    int left_ = 0, wait_ = 0;
    bool wasHere_ = false, inField_ = false;
    float went_ = 0, tx_ = 0, tz_ = 0, cx_ = 0, cz_ = 0;
};

// Into the game's own letters; what we don't know the code of is left out. Always ends in 0.
inline void GameText(const char* in, std::uint8_t* out, int size) {
    int n = 0;
    for (; *in && n < size - 1; ++in) {
        const char c = *in;
        const int code = c == ' ' || c == '_' ? 0x01 : c >= '0' && c <= '9' ? 0x21 + c - '0' : c >= 'A' && c <= 'Z' ? 0x2B + c - 'A'
                       : c >= 'a' && c <= 'z' ? 0x45 + c - 'a' : c == '!' ? 0x5F : c == '?' ? 0x60 : c == '.' ? 0x68 : c == '%' ? 0x62
                       : c == ',' ? 0x69 : c == ':' ? 0x6B : c == '-' ? 0x6E : c == '\'' ? 0x71 : c == '(' ? 0x74 : c == ')' ? 0x75 : c == '/' ? 0x66
                       : c == '&' ? 0x61 : c == '+' ? 0x63 : 0;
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
