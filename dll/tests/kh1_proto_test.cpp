// Self-test of src/kh1/kh1_proto.hpp, no game needed: exit 0 = PASS.
#include <cstdio>
#include <vector>
#include <limits>

#include "../src/kh1/kh1_proto.hpp"
#include "../src/kh1/kh1_retarget.hpp"

using namespace kh1coop;

namespace {
int g_failures = 0;
void Check(bool ok, const char* what) {
    std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++g_failures;
}
Pose At(std::uint32_t ms, float x) {
    Pose p {};
    p.magic = kPoseMagic, p.version = kVersion, p.field = 1, p.world = 1, p.timeMs = ms, p.x = x;
    return p;
}
bool Near(float a, float b, float by = 0.05f) { return std::fabs(a - b) < by; }
FileJoint Joint(int parent, float x, float y, float z, float turnX = 0) {
    FileJoint j {{1, 1, 1}, 0, {turnX, 0, 0}, 0, {x, y, z}, static_cast<std::uint32_t>(parent < 0 ? 0x3FF : parent)};
    return j;
}

// Hips, a leg down to the foot, an arm with a hand; the smaller body has a hat on its hand that he has nothing for.
void TestRetarget() {
    const FileJoint sora[] = {Joint(-1, 0, 100, 0), Joint(0, 0, -100, 0), Joint(0, 20, 0, 0, 0.7f), Joint(2, 10, 0, 0)};
    const FileJoint body[] = {Joint(-1, 0, 50, 0), Joint(0, 0, -50, 0), Joint(0, 12, 0, 0, -0.4f), Joint(2, 8, 0, 0), Joint(3, 0, 5, 0)};
    const JointPair pairs[] = {{0, 0}, {1, 1}, {2, 2}, {3, 3}};
    const BodyMap map {4, 5, pairs, 4, 0, 0, {1, 1, 1, 1}, {1, 1, 1, 1}, 0, -1, {-1, -1}};
    Retarget r;
    Check(!r.Set(map, sora, 3, body, 5) && !r.Ready(), "another skeleton than the one we know is refused");
    Check(r.Set(map, sora, 4, body, 5) && r.Count() == 5, "the known one is taken");
    // In the room: y goes down, he stands at (300, 40, 500) and hasn't moved from his rest.
    const Matrix room {{{1, 0, 0, 0}, {0, -1, 0, 0}, {0, 0, -1, 0}, {300, 40, 500, 1}}};
    std::vector<Matrix> now = RestPose(sora, 4), out(5);
    for (Matrix& m : now) m = Mul(m, room);
    r.Apply(now.data(), 40, out.data());
    const std::vector<Matrix> rest = RestPose(body, 5);
    bool same = true;
    for (int i = 0; i < 5; ++i) {
        const Matrix want = Mul(rest[i], room);
        for (int a = 0; a < 4; ++a)
            for (int k = 0; k < 4; ++k) same = same && Near(out[i].m[a][k], want.m[a][k], 0.001f);
    }
    Check(same, "his rest is its rest, in his place");
    // He turns the arm a quarter around z: the hand goes from +x to +y (his up), the length stays the body's.
    const Matrix quarter {{{0, 1, 0, 0}, {-1, 0, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};
    now = RestPose(sora, 4);
    for (int i = 2; i < 4; ++i) {
        Matrix m = now[i];
        const float x = m.m[3][0] - 20, y = m.m[3][1] - 100;
        m = Mul(m, quarter);
        m.m[3][0] = 20 - y, m.m[3][1] = 100 + x;
        now[i] = m;
    }
    for (Matrix& m : now) m = Mul(m, room);
    r.Apply(now.data(), 40, out.data());
    Check(Near(out[3].m[3][0], 312) && Near(out[3].m[3][1], 40 - 58), "an arm that goes up keeps its own length");
    // (the arm rests turned by 0.4 around x, so 5 along the hand is 4.605 up)
    Check(Near(out[4].m[3][0], 312 - 4.605f) && Near(out[4].m[3][1], 40 - 58), "what he has nothing for goes along");
    // A jump: 60 up is 30 up for someone half his size, wherever the ground is.
    for (Matrix& m : now) m.m[3][1] -= 60;
    r.Apply(now.data(), 40, out.data());
    Check(Near(out[1].m[3][1], 40 - 30), "the feet leave the ground in proportion");
}
}  // namespace

// Two games with clocks of their own, 40 ms apart, one pose in twenty lost.
void TestMeter() {
    struct Post { std::uint32_t at; Pose p; };
    LinkMeter m[2];
    std::vector<Post> post[2];
    unsigned dice = 12345;
    const auto roll = [&](int n) { return static_cast<int>((dice = dice * 1103515245 + 12345) >> 16 & 0x7FFF) % n; };
    const std::uint32_t clock[2] = {0xFFFFF000u, 777};  // one goes past its end
    const auto run = [&](std::uint32_t from, std::uint32_t to, int lost, bool cut) {
        for (std::uint32_t t = from; t < to; ++t)
            for (int i = 0; i < 2; ++i) {
                auto& in = post[i];
                if (t % 16 != static_cast<std::uint32_t>(i * 7)) continue;
                for (std::size_t k = 0; k < in.size();)
                    if (in[k].at <= t) m[i].Heard(in[k].p, clock[i] + t), in.erase(in.begin() + k);
                    else ++k;
                Pose p {};
                p.timeMs = clock[i] + t;
                m[i].Say(&p, clock[i] + t), m[i].Frame(clock[i] + t);
                if (!cut && roll(100) >= lost) post[!i].push_back({t + 40, p});
            }
    };
    run(0, 20000, 5, false);
    for (const LinkMeter& q : m) {
        Check(q.Ping() >= 80 && q.Ping() <= 112, "ping: there and back, and the frames it waits for");
        Check(q.Loss() > 1.5f && q.Loss() < 9.0f, "loss: about what was lost");
        Check(q.Out() >= 58 && q.Out() <= 66 && q.In() >= 52 && q.In() <= q.Out() && q.Jitter() < 10 && !q.Late(), "poses a second; an even connection");
    }
    run(20000, 30000, 0, false);
    Check(m[0].Loss() == 0, "a good five seconds: nothing lost any more");
    Pose again {};
    again.number = 5, again.timeMs = 1;
    LinkMeter fresh;
    Check(fresh.Ping() == -1 && fresh.Loss() == 0 && fresh.In() == 0, "nothing heard yet");
    fresh.Heard(again, 100), fresh.Heard(again, 101);
    Check(fresh.Late() == 1, "the same one twice");
    again.number = 40000, fresh.Heard(again, 200);
    Check(fresh.Loss() == 0 && !fresh.Late(), "their game was started again: counted from the beginning");
}

// The other player's figure while they read or examine something by themselves.
static void Stands() {
    Pose us {}, them {};
    us.world = them.world = 1, us.room = them.room = 2, us.field = them.field = 1;
    Check(StandsHere(&them, us) && !StandsHere(nullptr, us), "they walk around here");
    them.field = 0;
    Check(!StandsHere(&them, us), "in a scene of the story: not shown");
    them.reads = 1;
    Check(StandsHere(&them, us), "they examine something: still there");
    them.room = 3;
    Check(!StandsHere(&them, us), "in another room");
    them.room = 2, us.field = 0;
    Check(!StandsHere(&them, us), "we are in a scene");
}

static void Continues() {
    WhoJoined me, they;  // the friend comes by F6 into the host's world
    me.Frame(3, 8), they.Frame(8, 3), me.Frame(-1, 8), they.Frame(8, -1), me.Frame(8, 8), they.Frame(8, 8);
    Check(me.IGo(false) && !they.IGo(true), "who came by F6 is brought along");
    WhoJoined host, guest;  // the host was the one who came
    host.Frame(3, 8), guest.Frame(8, 3), host.Frame(8, 8), guest.Frame(8, 8);
    Check(host.IGo(true) && !guest.IGo(false), "also if that was the host");
    WhoJoined a, b;
    a.Frame(3, 3), b.Frame(3, 3), a.Frame(8, 8), b.Frame(8, 8);
    Check(!a.IGo(true) && b.IGo(false), "both came at once: the friend goes");
    a.Frame(3, 8), b.Frame(8, 3), b.Frame(3, 3), a.Frame(3, 3);
    Check(!a.IGo(true) && b.IGo(false), "and the next world counts anew");
    TogetherAgain t;
    t.Begins(true, true, false, 1000);
    Check(!t.Frame(false, false, 2000) && !t.Frame(true, false, 3000) && t.Frame(true, false, 3500) && !t.Frame(true, false, 9000), "once, and soon");
    t.Begins(true, true, false, 1000);
    Check(!t.Frame(true, true, 3000) && !t.Frame(true, false, 9000), "both are in one place: nobody goes, later either");
    t.Begins(false, true, false, 1000);
    Check(!t.Frame(true, false, 9000), "down in different rooms: they stay apart");
    t.Begins(true, false, true, 1000);
    Check(!t.Frame(true, false, 2000) && !t.Frame(true, false, 30000), "the host waits for the friend");
    t.Begins(true, false, false, 1000);
    Check(!t.Frame(true, false, 2000) && !t.Frame(true, false, 7000) && t.Frame(true, false, 8000), "the friend goes in the end, if the host hasn't come");
}

static void Bosses() {
    BossWait w;
    Check(!w.Frame(true, true, true, true, 0) && !w.Frame(true, true, true, false, 100) && !w.Frame(true, true, true, false, 1500) && w.Frame(true, true, true, false, 1700), "a boss, and they are gone: our game stands still");
    Check(w.Frame(true, false, true, false, 90000) && w.Waits(), "for as long as it takes");
    Check(!w.Frame(true, true, false, false, 90100) && w.Waits() && w.Frame(true, true, true, false, 95000), "the connection's own screen first, then on with this one");
    Check(!w.Frame(true, true, true, true, 95100) && !w.Waits(), "they are back in the room: on");
    Check(!w.Frame(true, false, true, false, 96000) && !w.Frame(true, false, true, false, 99000), "a scene, a load or both lying down: no waiting");
    Check(!w.Frame(true, true, true, false, 100000) && w.Frame(true, true, true, false, 101500), "gone again");
    w.GoOnAlone();
    Check(!w.Frame(true, true, true, false, 120000) && !w.Waits(), "alone, for this fight");
    Check(!w.Frame(false, true, true, false, 120100) && !w.Frame(true, true, true, false, 130000) && w.Frame(true, true, true, false, 131500), "the next one waits again");
    Check(OpeningMissed(true, true, true, true) && !OpeningMissed(false, true, true, true), "the scene that opens the room, and not the one after the fight");
    Check(!OpeningMissed(true, false, true, true) && !OpeningMissed(true, true, false, true) && !OpeningMissed(true, true, true, false), "another room, both in the scene, no boss: it plays");
    Check(BackAtBoss(true, false, false) && !BackAtBoss(true, false, true) && BackAtBoss(true, true, true) && !BackAtBoss(false, true, true), "once waited for, they have to be able to move");
    Check(WaitsAtBoss(kAtEvent | kBattle | kInRoom, 0) && !WaitsAtBoss(kAtEvent | kBattle, 3) && !WaitsAtBoss(kBattle, 0) && !WaitsAtBoss(kAtEvent, 0), "how their game knows");
}

int main() {
    Continues();
    Bosses();
    Stands();
    Check(StillLocked(0x38, false, 0) == 8 && StillLocked(0x38, true, 8) == 8, "past the Dive talking and items are open, magic isn't yet");
    Check(StillLocked(0x38, true, 0) == 0 && StillLocked(0, true, 0x38) == 0 && StillLocked(0x108, true, 0) == 0x100, "what one can use the other can");
    Check(MotionShown(2, true) == 0 && MotionShown(3, true) == 0 && MotionShown(2, false) == 2 && MotionShown(0x75, true) == 0x75, "who opens the menu in the middle of a run stands there");
    TestMeter();
    TestRetarget();
    // An even walk (1 unit per ms... every 16 ms), delivered 40..70 ms late, one in seven lost, some swapped.
    PoseBuffer b;
    Pose out;
    Check(!b.At(0, &out), "nothing to show before the first packet");
    float last = -1, worst = 0;
    bool forward = true;
    constexpr std::uint32_t kClock = 0xFFFFF000u;  // their clock wraps on the way
    for (int i = 0; i < 1200; ++i) {
        const std::uint32_t sent = 16u * i, now = 5000u + sent;
        const int from = i - 3 - (i * 7 % 3);  // 48..80 ms old
        if (from >= 0 && from % 7) b.Push(At(kClock + 16u * from, 0.25f * 16 * from), now);
        if (i < 40 || !b.At(now, &out)) continue;
        if (out.x < last) forward = false;
        if (last >= 0) worst = std::fmax(worst, std::fabs(out.x - last - 4.0f));
        last = out.x;
    }
    Check(forward, "never steps back");
    Check(worst < 4.5f, "never a jump of more than about one frame");
    Check(Near(last, 0.25f * (16 * 1199 - 150), 25.0f), "about a tenth of a second and the delay behind");

    b.Clear();
    b.Push(At(1000, 0), 1000);
    Check(!b.Push(At(1000, 5), 1001) && !b.Push(At(990, 5), 1002), "a repeated and a late packet are dropped");
    b.Push(At(1100, 10), 1100);
    b.At(1150, &out);
    Check(Near(out.x, 5), "halfway between two poses");
    b.At(9000, &out);
    Check(Near(out.x, 10), "a silent player stays where they were");
    b.Push(At(1200, 5000), 1200);
    b.At(1250, &out);
    Check(Near(out.x, 10), "a warp isn't walked");
    Check(b.Push(At(500000, 1), 1300) && b.Newest().timeMs == 500000, "a restarted game's new clock is taken");
    Check(b.Push(At(77, 2), 1400) && b.Newest().timeMs == 77, "also when it's an earlier one");

    Pose l = At(1000, 0), r = At(1100, 0);
    l.yaw = 3.1f, r.yaw = -3.1f;
    b.Clear();
    b.Push(l, 1000), b.Push(r, 1100);
    b.At(1150, &out);
    Check(std::fabs(out.yaw) > 3.1f, "turns the short way round");

    Pose bad = At(1, 0);
    Check(Valid(bad), "a good packet");
    bad.x = std::numeric_limits<float>::quiet_NaN();
    Check(!Valid(bad), "no NaN");
    bad = At(1, 1e9f);
    Check(!Valid(bad), "nothing out of any world");
    bad = At(1, 0), bad.character = 3;
    Check(!Valid(bad), "only our characters");
    bad = At(1, 0), bad.motion = kMotionSlots;
    Check(!Valid(bad), "only real motions");
    bad = At(1, 0), bad.version = kVersion + 1;
    Check(!Valid(bad), "only this version");

    // Two games loading: `me` finished, `they` as last heard.
    LoadWait w;
    Pose they = At(1, 0);
    they.world = 3, they.room = 2, they.flags = kLoadingNow;
    Check(!w.Holds(nullptr, 0, 3, 2, 100), "alone: a load isn't held"), w.Done();
    Check(!w.Holds(&they, LoadWait::kSilentMs, 3, 2, 100), "nor for a silent player"), w.Done();
    Check(!w.Holds(&they, 0, 3, 1, 100) && (w.Done(), !w.Holds(&they, 0, 4, 2, 100)), "nor for one loading another room"), w.Done();
    they.flags = kInRoom;
    Check(!w.Holds(&they, 0, 3, 2, 100), "nor for one who is there already"), w.Done();
    they.flags = kLoadingNow;
    Check(w.Holds(&they, 0, 3, 2, 0xFFFFFF00u) && w.Holds(&they, 0, 3, 2, 100), "held while they load the same room");
    they.flags = kLoadingNow | kLoadDone;
    Check(!w.Holds(&they, 0, 3, 2, 200) && w.HeldMs() == 456, "until they are ready too");
    they.flags = kLoadingNow;
    Check(!w.Holds(&they, 0, 3, 2, 210), "and never again in the same load"), w.Done();
    Check(w.Holds(&they, 0, 3, 2, 1000) && w.Holds(&they, 0, 3, 2, 5999) && !w.Holds(&they, 0, 3, 2, 6000), "5 seconds at most");
    w.Done();
    Pose coming = they;
    coming.flags = kInRoom, coming.world = 0;
    Check(w.Holds(&coming, 0, 3, 2, 1000, 30000) && w.Holds(&coming, 0, 3, 2, 30999, 30000) && !w.Holds(&coming, 0, 3, 2, 31000, 30000),
          "someone who will come is waited for longer, not for ever"), w.Done();
    Check(w.Holds(&coming, 0, 3, 2, 1000, 30000) && !w.Holds(&coming, LoadWait::kSilentMs, 3, 2, 2000, 30000), "but not once they are silent");

    std::uint8_t text[8];
    GameText("Sora!", text, sizeof(text));
    Check(std::memcmp(text, "\x3D\x53\x56\x45\x5F", 6) == 0, "the game's own letters");
    GameText("a\x01\xC3\nb c_d", text, 6);
    Check(std::memcmp(text, "\x45\x46\x01\x47\x01", 6) == 0, "unknown letters are left out, a long text is cut");
    {   // two games, a frame each in turn; each does what its rule wants at once
        struct Game { PauseShare s; bool paused = false; } one, two;
        const auto run = [&](bool near) {
            for (int i = 0; i < 4; ++i)
                for (Game* g : {&one, &two}) {
                    Game& o = g == &one ? two : one;
                    g->s.Frame(g->paused, near, o.paused, o.s.count);
                    g->paused = g->s.Wants();
                }
        };
        run(true);
        Check(!one.paused && !two.paused, "nobody paused");
        one.paused = true, run(true);
        Check(one.paused && two.paused && two.s.count == 0, "one pauses, both are paused");
        two.paused = false, run(true);
        Check(!one.paused && !two.paused, "either can end it");
        one.paused = two.paused = true, run(true);
        Check(one.paused && two.paused, "both pause at once");
        one.paused = false, run(true);
        Check(!one.paused && !two.paused, "one ends it for both");
        one.paused = true, run(false);
        Check(one.paused && !two.paused, "not in another room");
        run(true);
        Check(one.paused && two.paused, "walking in on a pause joins it");
        run(false);
        Check(one.paused && !two.paused, "gone again: only the one who paused stays paused");
        PauseShare late;  // our menu was open: their pause came and went
        late.Frame(false, true, false, 0), late.Frame(false, true, true, 1);
        const bool wanted = late.Wants();
        late.Frame(false, true, false, 2);
        Check(wanted && !late.Wants() && late.count == 0, "a pause we couldn't follow in time is forgotten");
    }
    {
        LinkWatch watch;
        Check(watch.Frame(~0u) == LinkWatch::kNever && watch.Frame(10) == LinkWatch::kConnected && watch.Frame(2999) == LinkWatch::kConnected,
              "never connected is not lost");
        Check(watch.Frame(3000) == LinkWatch::kLost, "3 s of silence: lost");
        watch.GoOnAlone();
        Check(watch.Frame(60000) == LinkWatch::kAlone && watch.Frame(5) == LinkWatch::kConnected, "alone until they are back");
    }
    {
        StepApart h, f;
        float hx = 0, hz = 0, fx = 0, fz = 0, most = 0;
        for (int i = 0; i < 60; ++i) {
            float dx = 0, dz = 0, ex = 0, ez = 0;
            h.Frame(1, hx, hz, 0.7f, i > 5, fx, fz, &dx, &dz);
            f.Frame(-1, fx, fz, 0.7f, i > 5, hx, hz, &ex, &ez);
            most = std::fmax(most, std::fmax(std::hypot(dx, dz), std::hypot(ex, ez)));
            hx += dx, hz += dz, fx += ex, fz += ez;
        }
        const float d = std::hypot(hx - fx, hz - fz);
        Check(d > 100 && d < 130 && most < 8.1f, "out of the same door: a step apart, in small steps");
        float dx = 0, dz = 0;
        Check(!h.Frame(1, fx, fz, 0, true, fx, fz, &dx, &dz), "later they may stand where they like");
        StepApart one, two;  // loaded on a save point
        float ax = 0, az = 0, bx = 0, bz = 0;
        for (int i = 0; i < 60; ++i) {
            float ex = 0, ez = 0;
            dx = dz = 0;
            one.Frame(1, ax, az, 0.7f, true, bx, bz, &dx, &dz, StepApart::kCloser), two.Frame(-1, bx, bz, 0.7f, true, ax, az, &ex, &ez, StepApart::kCloser);
            ax += dx, az += dz, bx += ex, bz += ez;
        }
        Check(std::hypot(ax - bx, az - bz) > 50 && std::hypot(ax, az) < 45 && std::hypot(bx, bz) < 45, "on a save point: apart, and both still on it");
        StepApart far;
        far.Alone();
        Check(!far.Frame(1, 0, 0, 0, false, 0, 0, &dx, &dz), "nobody on the way: no step");
        bool first = false, later = false;
        for (int i = 0; i < 30; ++i) (i < StepApart::kGuestFirst ? first : later) |= far.Frame(1, 0, 0, 0, true, 0, 0, &dx, &dz);
        Check(!first && later, "who comes in on us steps away first, then we help");
        StepApart wall;  // it never gets anywhere
        int moves = 0;
        for (int i = 0; i < 200; ++i) moves += wall.Frame(1, 0, 0, 0, true, 0, 0, &dx, &dz);
        Check(moves > 5 && moves * StepApart::kMost <= StepApart::kClear, "against a wall, or followed, it gives up");
    }
    {
        WaitedFor waited;
        Check(!waited.Frame(true, true, 1000) && !waited.Frame(true, true, 2000), "a short wait isn't announced");
        Check(waited.Frame(true, true, 2500) && !waited.Frame(true, true, 9000), "a longer one is, once");
        Check(!waited.Frame(true, false, 18000) && waited.Frame(true, true, 18100), "and again while it lasts, when it can be seen");
        Check(!waited.Frame(false, true, 18200) && !waited.Frame(true, true, 40000), "the next wait starts anew");
    }
    {
        WentDown down;
        Pose me {}, them {};
        me.field = them.field = 1, me.hp = 20, them.hp = 0;
        Check(!down.Frame(&them, me), "they lie there as we come in: no news");
        them.hp = 10;
        Check(!down.Frame(&them, me), "up again");
        them.hp = 0;
        Check(down.Frame(&them, me) && !down.Frame(&them, me), "they go down: said once");
        them.hp = 5, down.Frame(&them, me), them.hp = 0;
        Check(down.Frame(&them, me), "and the next time again");
        them.hp = 5, down.Frame(&them, me), them.hp = 0, them.room = 3;
        Check(!down.Frame(&them, me), "in another room: not our business");
        them.room = 0, them.hp = 5, down.Frame(&them, me), them.hp = 0, me.hp = 0;
        Check(!down.Frame(&them, me) && !down.Frame(nullptr, me), "both down: a Game Over says it");
    }
    std::printf(g_failures ? "%d FAILED\n" : "PASS\n", g_failures);
    return g_failures != 0;
}
