// The rules of kh1_fight.hpp: who runs a room's enemies, hits over a bad line, enemies between two packets.
#include <cstdio>
#include <vector>

#include "../src/kh1/kh1_fight.hpp"

using namespace kh1coop;

int g_failures = 0;
void Check(bool ok, const char* what) {
    std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
    g_failures += !ok;
}

void Rooms() {
    RoomRun h, f;
    int ph = -1, pf = -1;
    std::vector<std::pair<int, bool>> sh(8, {-1, false}), sf = sh;  // what each has said so far
    const auto run = [&](int late) {  // each hears what the other said `late` frames ago
        int unclear = 0;
        for (int i = 0; i < 40; ++i) {
            const auto th = sh[sh.size() - 1 - late], tf = sf[sf.size() - 1 - late];
            h.Frame(true, ph, tf.first, tf.second), f.Frame(false, pf, th.first, th.second);
            sh.push_back({ph, h.Runs()}), sf.push_back({pf, f.Runs()});
            unclear += ph == pf && h.Runs() == f.Runs();
        }
        return unclear;
    };
    ph = 0x300, pf = 0x301, run(3);
    Check(h.Runs() && f.Runs() && !f.Follows(), "different rooms: each runs its own");
    ph = 0x301, run(3);
    Check(!h.Runs() && f.Runs() && h.Follows(), "the host walks into the friend's fight: it goes on in the friend's game");
    pf = 0x302, run(3);
    Check(h.Runs() && f.Runs(), "the friend leaves: the host's game goes on with it");
    pf = 0x301, run(3);
    Check(h.Runs() && f.Follows(), "the friend comes back: the host's");
    ph = pf = -1, run(3), ph = pf = 0x400;
    const int unclear = run(6);
    Check(h.Runs() && f.Follows() && unclear < 16, "both at once: the host's, after a moment");
    ph = -1, run(3);
    Check(!h.Runs() && f.Runs(), "the host loads: the friend's");
}

void Hits() {
    HitLine a(111), b(222);
    std::vector<int> got;
    unsigned seed = 7;
    const auto lost = [&seed] { return (seed = seed * 1103515245 + 12345) >> 16 & 1; };
    const auto send = [&](HitLine& from, HitLine& to, bool drop) {
        HitPacket p {};
        from.Fill(&p);
        if (!drop) to.Hear(p, [&](const Hit& h) { got.push_back(h.damage); });
    };
    for (int i = 0; i < 400; ++i) {
        if (i < 200 && i % 5 == 0) { Hit h {}; h.damage = i / 5; a.Add(h); }
        send(a, b, lost()), send(b, a, lost());
    }
    bool order = got.size() == 40;
    for (std::size_t i = 0; order && i < got.size(); ++i) order = got[i] == static_cast<int>(i);
    Check(order && a.Empty(), "every other packet lost: each hit arrives once, in order");
    HitLine c(333);  // b's game starts again
    got.clear();
    Hit h {}; h.damage = 77; a.Add(h);
    send(c, a, false), send(a, c, false), send(c, a, false), send(a, c, false);
    Check(got.size() == 1 && got[0] == 77 && a.Empty(), "their game starts again: hits go on");
    HitPacket p {};
    for (int i = 0; i < 20; ++i) a.Add(h);
    Check(a.Fill(&p) <= 1200 && p.count == kHitsInPacket, "a packet stays small");
    Check(Hit {}.part == -1, "a hit strikes no part in particular unless it says so");
    HitLine d(444), e(555);
    Hit limb {}; limb.part = 104; d.Add(limb);
    int part = 0;
    d.Fill(&p), e.Hear(p, [&](const Hit& got) { part = got.part; });
    Check(part == 104, "which limb was struck arrives with the hit");
}

Foe At(float x, std::uint8_t gen = 1) {
    Foe f {};
    f.id = 0x30001, f.gen = gen, f.x = x, f.hp = 10, f.maxHp = 10;
    return f;
}

void Foes() {
    FoeBuffer b;
    std::uint32_t t = 5000;
    const auto push = [&](std::vector<Foe> foes) {
        FoePacket p {};
        p.timeMs = t, p.count = static_cast<std::uint8_t>(foes.size());
        for (std::size_t i = 0; i < foes.size(); ++i) p.foes[i] = foes[i];
        b.Push(p, t + 900000);  // another clock
    };
    const auto x = [&] { float v = -1; b.Each(t + 900000, [&](const Foe& f) { v = f.x; }); return v; };
    for (int i = 0; i < 60; ++i, t += 20) if (i % 3) push({At(i * 10.0f)});
    t -= 20;
    Check(std::fabs(x() - 540) < 1, "an enemy moves evenly through lost packets, a moment late");
    for (int i = 0; i < 10; ++i) t += 20, push({At(5000, 2)});
    Check(x() == 5000, "another one out of the same place isn't dragged over");
    for (int i = 0; i < 10; ++i) t += 20, push({});
    Check(x() == 5000, "missing for a moment: still there");
    for (int i = 0; i < 10; ++i) t += 20, push({});
    Check(x() == -1, "gone in their game: gone");
    Foe bad = At(NAN); push({bad});
    bad = At(1), bad.id = 0x20001; push({bad});
    Check(x() == -1, "numbers that make no sense are left out");
    t += 20;
    Foe s = At(0); s.yaw = 31000; push({s});
    t += 100, s.yaw = -31000, push({s});
    t += 50;
    float yaw = 0; b.Each(t + 900000, [&](const Foe& f) { yaw = f.yaw / 10000.0f; });
    Check(std::fabs(yaw) > 3.0f, "turning goes the short way round");
}

void Bosses() {
    Check(IsBoss(401) && IsBoss(538) && IsBoss(329) && IsBoss(506), "Guard Armor, Sephiroth, the Keyhole's Behemoth, Sabor: bosses");
    Check(IsFighter(300) && IsFighter(599) && IsFighter(501) && IsFighter(kJafarsGenie) && !IsBoss(kJafarsGenie), "enemies, and Jafar's Genie, who is no boss");
    Check(!IsFighter(-1) && !IsFighter(0) && !IsFighter(1) && !IsFighter(31) && !IsFighter(200) && !IsFighter(299) && !IsFighter(600), "players, people, things: no enemies");
    Check(!IsBoss(301) && !IsBoss(349) && !IsBoss(510) && !IsBoss(528) && !IsBoss(600) && !IsBoss(-1), "a Shadow, a shark, Pinocchio, a cup: not");
    Foe f {};
    f.state = kFoeDead | kFoeSlow;
    Check(Mate(f) == 0, "a boss falling in slow motion is nobody of the party");
    f.state = kFoeSlow | 2 << 1;
    Check(Mate(f) == 2, "Goofy meanwhile is still Goofy");
    Check(WithShown(0x8243, Shown(0x8000), true) == 0x8000, "a boss's hand that comes loose can be hit in the other game too");
    Check(WithShown(0x8000, Shown(0x8241), true) == 0x8241, "and no more once it is back");
    Check(SlotsMeet(35, 7, 35, 7) && SlotsMeet(35, 7, 41, 1) && SlotsMeet(35, 7, 30, 6) && SlotsMeet(41, 0, 35, 7), "the files of a big one lie over several places");
    Check(!SlotsMeet(35, 7, 42, 1) && !SlotsMeet(35, 7, 30, 5) && !SlotsMeet(35, 7, -1, 7), "next to them is free");
    Check(StandIn(0x20003) && !StandIn(0x30001) && !StandIn(0x30000) && !StandIn(0x40010), "only people of a scene make room");
    Check(LoadLate(false, 30, false, false, 1000) && LoadLate(false, 0, false, false, kLateFilesMs), "a boss whose files the missed scene loads");
    Check(!LoadLate(true, 30, false, false, 1000) && !LoadLate(false, -1, false, false, 1000), "not if they are here, or there are none");
    Check(!LoadLate(false, 30, true, false, 1000) && !LoadLate(false, 30, false, true, 1000) && !LoadLate(false, 30, false, false, 100), "nor over somebody's who is here, nor while anything else loads, nor at once");
    Check(WithShown(0x8071, Shown(0x8031), false) == 0x8031, "a Shadow that can be hit in the game that runs it can be hit in the other one");
    Check(WithShown(0x8031, Shown(0x8071), false) == 0x8071, "and not while it can't there");
    Check(WithShown(0x8240, Shown(0x8003), false) == 0x8203, "0x200 stays its own for an ordinary enemy");
    BossFight b;
    Check(!b.Frame(1, false, true, 0), "a fight without a boss");
    Check(b.Frame(1, true, true, 100), "a boss comes");
    Check(b.Frame(1, false, true, 60000), "away between two phases, the battle goes on: still his fight");
    Check(b.Frame(1, true, false, 60100) && b.Frame(1, false, false, 60900) && !b.Frame(1, false, false, 61200), "beaten: over a moment later");
    b.Frame(1, true, true, 70000);
    Check(!b.Frame(2, false, true, 70016), "another room: over");
}

void Words() {
    RoomWords w;
    Check(w.Theirs(100, 1) && !w.Ours(100, 1), "theirs is beaten first: our copy's word isn't news");
    Check(w.Theirs(100, 1) && !w.Ours(100, 1), "a second one after that: news again, once");
    Check(w.Ours(100, 2) && !w.Theirs(100, 2), "our copy was first: once too");
    Check(w.Ours(7, 0) && w.Theirs(8, 0), "two different words are two");
    Check(w.Theirs(9, 0) && w.Theirs(9, 0) && !w.Ours(9, 0) && !w.Ours(9, 0) && w.Ours(9, 0), "two of the same: each counts");
    w.Theirs(5, 5), w.Clear();
    Check(w.Ours(5, 5), "another room: from the beginning");
}

static void Exp() {
    OwedExp o;
    int exp = 0;  // what the game counts
    int copy = 0;
    const auto enter = [&] { copy = exp, o.Copied(); };
    const auto pay = [&] { if (o.Any()) exp += o.Pay(); };
    enter(), o.Add(50, false), pay(), exp += 7;
    o.Add(30, true), pay();
    Check(exp == 87, "EXP: ours, theirs from afar, theirs from here");
    exp = copy, o.Continued(), pay();
    Check(exp == 50, "Continue: theirs from afar comes back, this room's doesn't");
    exp = copy, o.Continued(), pay();
    Check(exp == 50, "a second Continue: once, not twice");
    enter(), exp = copy, o.Continued(), pay();
    Check(exp == 50, "in the next room it is in the copy");
    o.Add(20, false), o.Add(5, true), o.Continued(), pay();
    Check(exp == 70, "not paid yet: still owed after a Continue");
    o.Add(9, false), o.Clear(), pay();
    Check(exp == 70, "another save: nothing is owed");
}

void Limbs() {
    PartsLine l;
    const Parts whole {0x3000B, 7, {}}, broken {0x3000B, 7, {8, 0x20, 0x10, 0x150, 0x540, 0x12}}, hands {0x3000A, 7, {0x1F}};
    l.Push(whole, 100), l.Push(hands, 100), l.Push(broken, 200);
    Check(!l.Of(0x3000B, 99), "limbs: nothing is known before the first word of them");
    Check(l.Of(0x3000B, 150) && *l.Of(0x3000B, 150) == whole && *l.Of(0x3000A, 150) == hands, "limbs: each part of a boss has its own");
    Check(*l.Of(0x3000B, 200) == broken && *l.Of(0x3000B, 9000) == broken && !l.Of(0x30009, 9000), "limbs: a broken one goes when its time has come, and stays away");
    l.Clear();
    Check(!l.Of(0x3000B, 9000), "limbs: another room, another boss");
    l.Push(broken, 5);
    Check(!l.Of(0x3000B, 0xFFFFFFF0u) && l.Of(0x3000B, 6), "limbs: the clock may start over");
    const std::int32_t his[4] = {84, 84, 196, 196}, twice[4] = {168, 168, 392, 392}, none[4] = {};
    const std::int32_t opposite[4] = {270, 270, 135, 135};
    Check(AreLimbs(his, 700) && AreLimbs(opposite, 900) && !AreLimbs(his, 1400) && !AreLimbs(twice, 700) && !AreLimbs(opposite, 700) && !AreLimbs(none, 700) && !AreLimbs(none, 0), "limbs: their HP are multiplied once, and only his");
    static_assert(sizeof(Parts) <= sizeof(Hit::attack));
    const std::uint32_t kinds[] = {kAtPlayer, kExpGift, kHealGift, kMpGift, kRoomWord, kDropped, kTaken, kChestNews, kBought, kBroken, kSceneGave, kCastNews, kGrabbed, kBossParts, kTowardLeon};
    bool own = true;
    for (const auto& a : kinds)
        for (const auto& b : kinds) own &= &a == &b || a != b;
    Check(own, "every kind of word between the games has a number of its own");
}

void Leon() {
    BeatenAlone t;
    Check(!t.Frame(7, true, 0) && t.Frame(7, true, 2) == 2 && !t.Frame(7, true, 2), "toward Leon: two beaten alone are told once");
    Check(!t.Frame(7, false, 4) && t.Frame(7, true, 5) == 1, "toward Leon: beaten together, both have counted them");
    Check(!t.Frame(8, true, 0) && t.Frame(8, true, 1) == 1 && t.Frame(9, true, 1) == 1, "toward Leon: the next room counts from nothing");
}

static void Halved() {
    std::uint8_t story[0x1000] = {};
    Check(!SecondHalf(5, 11, 1, story), "Clayton's first half: nothing missed");
    story[0x905] = 83;
    Check(SecondHalf(5, 11, 1, story) && SecondHalf(5, 11, 1, story)->a == 101 && !SecondHalf(5, 11, 0, story) && !SecondHalf(5, 1, 1, story), "his second half, and only there");
    story[0x905] = 86;
    Check(!SecondHalf(5, 11, 1, story), "after the win: no more");
    CatchUp c;
    Check(!c.Frame(true, false, 100) && !c.On(), "nothing missed, nothing told");
    c.Loads(true);
    Check(!c.Frame(false, true, 900) && c.On(), "the room fades in: not the scene yet");
    Check(c.On() && !c.Frame(false, false, 1000) && c.Frame(true, false, 1100) && !c.Frame(true, false, 1200) && c.Frame(true, false, 1600), "told when our player can move, again after half a second");
    Check(!c.Frame(false, true, 1700) && !c.Frame(true, true, 9000) && c.On(), "the scene runs, for as long as it takes");
    Check(!c.Frame(false, false, 9100) && c.On() && !c.Frame(true, false, 9200) && !c.On(), "over: our player can move");
    c.Loads(true);
    Check(c.Frame(true, false, 1000) && !c.Frame(true, false, 5000) && !c.On(), "a room that doesn't listen stays as it is");
}

static void Cast() {
    SceneCast c;
    c.NewRoom(1000);
    Check(c.Waits(false, false, 1100) && c.Waits(true, true, 1200) && c.Waiting(), "just come in: nobody known yet, then the beaten boss is missing");
    Check(!c.Waits(true, false, 1900) && !c.Waiting(), "he lies here too: the scene begins");
    c.NewRoom(20000);
    Check(c.Waits(true, true, 20100) && c.Waits(true, true, 25000) && !c.Waits(true, true, 25200), "his files never come: not for ever");
    Check(!c.Waits(true, true, 25300), "and not a second time");
    c.NewRoom(40000);
    Check(!c.Waits(true, true, 60000), "in this room for long: as before, at once");
}

int main() {
    Halved();
    Cast();
    Check(!RikusSword(false, 1) && !RikusSword(false, 0) && RikusSword(true, 1) && RikusSword(true, 0) && !RikusSword(true, 2) && !RikusSword(true, 5) && !RikusSword(true, 6),
          "Riku's sword: only where Sora has the Kingdom Key in his hand");
    Check(std::fabs(ScaleOf(ScaleTold(0.06f)) - 0.06f) < 0.01f && ScaleOf(ScaleTold(1)) == 1 && std::fabs(ScaleOf(ScaleTold(0.89f)) - 0.89f) < 0.01f && !ScaleTold(6) && !ScaleTold(NAN) && !ScaleTold(-1),
          "a Shadow is as flat here as it is there");
    Check(MotionUp(false, false) == kStands && MotionUp(false, true) == kFlies && MotionUp(true, false) == kGetsUp, "getting up: only a motion his set has");
    Exp();
    Rooms(), Hits(), Foes(), Bosses(), Words(), Limbs(), Leon();
    std::printf(g_failures ? "FAILED (%d)\n" : "PASS\n", g_failures);
    return g_failures != 0;
}
