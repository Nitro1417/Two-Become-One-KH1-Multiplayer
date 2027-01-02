// Drops and chests for two (kh1_drops.hpp), without the game: two games' books against each other. Exit 0 = PASS.
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <deque>
#include <random>

#include "../src/kh1/kh1_copy.hpp"
#include "../src/kh1/kh1_drops.hpp"
#include "../src/kh1/kh1_late.hpp"
#include "../src/kh1/kh1_proto.hpp"

using namespace kh1coop;
static int g_failures = 0;
static void Check(bool ok, const char* what) {
    if (!ok) ++g_failures, std::printf("FAIL %s\n", what);
}

struct Player {
    DropBooks books;
    int floor[kOrbTypes] = {}, paid = 0, potions = 0, potionsOnFloor = 0;
    std::deque<Taken> post;  // on its way to the other one
    void See(const Drop& d) {
        books.Add(d);
        for (int i = 0; i < kOrbTypes; ++i) floor[i] = d.orbs[i];
        for (std::uint8_t item : d.items) potionsOnFloor += item != 0;
    }
    void Pick(std::uint16_t id, bool item) {
        int& there = item ? potionsOnFloor : floor[1];
        if (!there) return;
        --there, ++(item ? potions : paid);
        const Taken t {id, static_cast<std::uint8_t>(item ? 1 : 0), static_cast<std::uint8_t>(item ? 0 : 1)};
        if (books.Take(t)) post.push_back(t);
    }
    void Hear(std::deque<Taken>& from) {
        if (from.empty()) return;
        const Taken t = from.front();
        from.pop_front();
        if (!books.Take(t)) return;
        int& there = t.item ? potionsOnFloor : floor[1];
        if (there) --there;
        ++(t.item ? potions : paid);
    }
};

// Two players and one story: what its scenes give, each has exactly once. A frame is 50 ms, news take up to 1.5 s.
static void Scenes(unsigned seed) {
    std::mt19937 dice(seed);
    const auto roll = [&](int n) { return static_cast<int>(dice() % n); };
    struct Side {
        SceneGifts gifts;
        std::deque<std::pair<std::uint32_t, Given>> post;  // to the other one: when it arrives
        int has[4] = {}, scene = -1, place = 0;
        std::uint32_t from = 0, gives = 0, until = 0;
        bool seen[4] = {};
    };
    int wrong = 0, both = 0, again = 0;
    for (int run = 0; run < 1000; ++run) {
        Side p[2];
        std::uint32_t now = 0xFFFFF000u + roll(3000);  // the clock goes past its end as well
        for (int gift = 0; gift < 4; ++gift) {
            const int first = roll(2), way = roll(3);  // 0 together, 1 the other one is elsewhere, 2 here, and does the same later
            both += way == 0, again += way == 2;
            const std::uint32_t t = now + 100, gives = roll(4000), late = roll(500);
            const std::uint32_t slower = roll(3) ? roll(1500) : roll(20000);  // in the scene one can be far behind
            for (int i = 0; i < 2; ++i) p[i].place = way == 1 && i != first ? 9 : 1, p[i].scene = -1;
            const auto start = [&](Side& s, std::uint32_t at, std::uint32_t g) { s.scene = gift, s.from = at, s.gives = at + g, s.until = at + g + 100 + roll(3000), s.seen[gift] = false; };
            start(p[first], t, gives);
            if (way == 0) start(p[!first], t + late, gives + slower);
            if (way == 2) start(p[!first], t + gives + 8000 + roll(20000), gives);
            for (const std::uint32_t end = now + 60000; static_cast<std::int32_t>(end - now) > 0; now += 50)
                for (int i = 0; i < 2; ++i) {
                    Side &me = p[i], &them = p[!i];
                    while (!them.post.empty() && static_cast<std::int32_t>(now - them.post.front().first) >= 0) me.gifts.Theirs(them.post.front().second, now), them.post.pop_front();
                    const bool in = me.scene >= 0 && static_cast<std::int32_t>(now - me.from) >= 0 && static_cast<std::int32_t>(me.until - now) >= 0;
                    if (in && !me.seen[me.scene] && static_cast<std::int32_t>(now - me.gives) >= 0) {
                        me.seen[me.scene] = true;
                        Given g {1, kChestItem, 0, static_cast<std::uint16_t>(me.scene % 2 ? 7 : 8 + me.scene), static_cast<std::int16_t>(me.scene % 2 ? -1 : 1)};
                        const auto w = me.gifts.Ours(g, now);
                        me.has[me.scene] += w != SceneGifts::kNothing;
                        if (w == SceneGifts::kGiveAndTell) me.post.push_back({(std::max)(now + 50 + roll(1500), me.post.empty() ? now : me.post.back().first), g});
                    }
                    Given g;
                    while (me.gifts.Pay(me.place, !in, now, &g)) ++me.has[g.what == 7 ? gift : g.what - 8];
                }
            for (const Side& s : p) wrong += s.has[gift] != 1;
        }
    }
    Check(both > 500 && again > 500, "all ways came up");
    Check(!wrong, "a scene's gift: once for each player");
    if (wrong) std::printf("     %d wrong\n", wrong);

    SceneGifts s;
    Given slide {0x0501, kChestItem, 0, 0xD9, 1}, gone {0x0501, kChestItem, 0, 0xD9, -1};
    Given g;
    Check(Valid(slide) && Valid(gone) && Valid(Given {1, kChestReward, 0, 0, 1}) && Valid(Given {1, kChestMunny, 0, 0, 500}), "what scripts give");
    Check(Valid(ChestOpened {0x1FF, kChestScene, 1}) && !Valid(ChestOpened {0x200, kChestScene, 1}) && !Valid(ChestOpened {1, 6, 1}), "a chest that starts a scene");
    Check(!Valid(Given {1, kChestItem, 0, 0, 1}) && !Valid(Given {1, kChestItem, 0, 5, 0}) && !Valid(Given {1, kChestMunny, 0, 0, -5}) && !Valid(Given {1, kChestGummi, 0, 5, 1}) &&
              !Valid(Given {1, kChestReward, 0, 0x400, 1}), "what they don't");
    s.Theirs(slide, 1000), s.Theirs(gone, 1000);
    Check(s.Pay(9, true, 1001, &g) && g == slide && s.Pay(9, true, 1001, &g) && g == gone && !s.Pay(9, true, 1001, &g), "elsewhere: at once, in order");
    s.Pay(0x0501, true, 20000, &g);
    Check(s.Ours(slide, 20001) == SceneGifts::kGiveAndTell, "the story has come with the load since: another one like it is a new one");
    {   // coconuts: the same thing of the same script, from two palms
        Given mine {0x0100, kChestItem, 0xC, 0xC6, 1, 0, 0, 0xD5, 0x40021, 4571, 204}, theirs = mine, unknown = mine;
        theirs.x = 2113, theirs.z = 1876, unknown.x = unknown.z = 0;
        Given near1 = mine;
        near1.x += 40, near1.z -= 60;
        Check(mine.Another(theirs) && !(mine == theirs) && mine == near1 && mine == unknown, "each player's own coconut");
    }
    {   // the island's two logs: one item, two places of the script
        const Given log1 {0x0100, kChestItem, 0xC, 0xC0, 1, 0, 0, 0x2E, 0x40022}, log2 {0x0100, kChestItem, 0xC, 0xC0, 1, 0, 0, 0x2E, 0x40023};
        Given other = log2, got;
        other.set = 2;
        SceneGifts a, b;
        Given x = log1, y = log2;
        Check(a.Ours(x, 1000) == SceneGifts::kGiveAndTell && b.Ours(y, 1300) == SceneGifts::kGiveAndTell, "each takes another log");
        a.Theirs(y, 1400), b.Theirs(x, 1400);
        Check(!a.Pay(0x0100, false, 1500, &got) && a.Pay(0x0100, true, 9000, &got) && got == log2 && !a.Pay(0x0100, true, 9000, &got), "both have both");
        Check(b.Ours(x, 2000) == SceneGifts::kGive, "the one they took, before it was paid: once");
        Check(!b.Pay(0x0100, true, 9000, &got), "and no more");
        Check(a.Ours(y, 9500) == SceneGifts::kNothing, "the one they took, after it was paid: nothing");
        Check(other == log1, "another version of the room: the same");
    }
    s.Clear(), s.Theirs(slide, 30000), s.Clear();
    Check(!s.Pay(9, true, 40000, &g), "forgotten");
}

// Whoever takes the story over gets what its scenes gave: each thing once, whether live, with the story, or both in any order.
static void LateJoin(unsigned seed) {
    std::mt19937 dice(seed);
    const auto roll = [&](int n) { return static_cast<int>(dice() % n); };
    std::uint8_t none[kStoryBytes] = {}, all[kStoryBytes] = {}, story[kStoryBytes] = {};
    const auto set = [](std::uint8_t* s, const StoryMark& m) { m.bit ? s[m.at] |= m.bit : s[m.at] = (std::max)(s[m.at], m.from); };
    for (const LateGift& l : kLateGifts) {
        Check(l.got.at && l.got.at < kStoryBytes && l.gone.at < kStoryBytes, "a mark in the story");
        Check(l.world >= 3 && l.world <= 0x10 && (Valid(Given {0, l.kind, 0, l.what, l.count})), "a gift the game has");
        std::uint8_t one[kStoryBytes] = {}, two[kStoryBytes];
        set(one, l.got), std::memcpy(two, one, sizeof(two)), set(two, l.gone);
        const auto in = [&](const std::vector<LateOwed>& o, int kind, int what, int count) {
            return std::count_if(o.begin(), o.end(), [&](const LateOwed& w) { return w.gift.kind == kind && w.gift.what == what && w.gift.count == count; });
        };
        Check(!Holds(l.got, none) && in(OwedFor(none, one), l.kind, l.what, l.count) > 0, "its scene has been: owed");
        Check(OwedFor(one, one).empty() && in(OwedFor(one, none), l.kind, l.what, l.count) == 0, "nothing new, or a story further back: nothing owed");
        if (l.gone.at) {
            Check(in(OwedFor(one, two), kChestItem, l.item ? l.item : l.what, -1) == 1, "handed over while we were away");
            Check(!in(OwedFor(none, two), l.kind, l.what, 1), "got and handed over: neither");
        }
    }
    for (const LateGift& l : kLateGifts) set(all, l.got);
    for (int run = 0; run < 1000; ++run) {
        SceneGifts gifts;
        const std::uint32_t now = roll(1 << 30);
        const LateGift& l = kLateGifts[roll(static_cast<int>(std::size(kLateGifts)))];
        std::memcpy(story, none, sizeof(story));
        set(story, l.got);
        const auto owed = OwedFor(none, story);
        const auto o = std::find_if(owed.begin(), owed.end(), [&](const LateOwed& w) { return w.gift.what == l.what && w.gift.kind == l.kind && w.gift.count == l.count; });
        Given live {static_cast<std::uint16_t>(l.world << 8 | 5), l.kind, kLateToBag, l.what, l.count}, g;
        int has = 0;
        const int way = roll(6);
        if (way == 0) has += gifts.Late(o->gift, now);  // the story alone
        if (way == 1) gifts.Theirs(live, now), has += gifts.Pay(0, true, now, &g), has += gifts.Late(o->gift, now + 900000);  // live, and a load much later
        if (way == 2) gifts.Theirs(live, now), has += gifts.Late(o->gift, now), has += gifts.Pay(0, true, now, &g);  // both in one frame
        if (way == 3) has += gifts.Late(o->gift, now), gifts.Theirs(live, now + 60000), has += gifts.Pay(0, true, now + 90000, &g);  // their scene still ran
        if (way == 4) has += gifts.Late(o->gift, now), has += gifts.Ours(live, now + 20000) != SceneGifts::kNothing;  // ours came as well
        if (way == 5) {  // our own scene gave it, we died, Continue took it back, and the story came from the other game
            has += gifts.Ours(live, now) != SceneGifts::kNothing;
            gifts.Continued(now + 5000), --has;
            has += gifts.Late(o->gift, now + 9000);
        }
        if (has != 1) Check(false, "late gift: once"), std::printf("     way %d: %d times\n", way, has);
    }
    SceneGifts s;
    Given here {0x0901, kChestItem, kLateToBag, 254, 1}, there {0x0D01, kChestItem, kLateToBag, 254, 1};
    s.Ours(here, 1000);
    Check(s.Late(there, 2000) && !s.Late(here, 2000), "the same thing in another world is another one");
    s.Clear();
    Check(s.Late(there, 1000) && s.Ours(there, 1000 + 200000) == SceneGifts::kGiveAndTell, "much later it is a new one");
    std::printf("     %zu gifts in the table, %zu owed to somebody new at the end of the story\n", std::size(kLateGifts), OwedFor(none, all).size());
}

// Somebody dies in the room where a scene gave them something, and Continue starts that room again.
static void Again(unsigned seed) {
    std::mt19937 dice(seed);
    const auto roll = [&](int n) { return static_cast<int>(dice() % n); };
    struct Side {
        SceneGifts gifts;
        std::deque<std::pair<std::uint32_t, Given>> post;
        int has = 0, copy = 0, place = 1;
    };
    int wrong[4] = {}, times[4] = {};
    for (int run = 0; run < 4000; ++run) {
        Side p[2];
        std::uint32_t now = 0xFFFFF000u + roll(3000);
        const auto wait = [&](int ms, bool scene) {
            for (const std::uint32_t end = now + ms; static_cast<std::int32_t>(end - now) > 0; now += 50)
                for (Side& me : p) {
                    while (!me.post.empty() && static_cast<std::int32_t>(now - me.post.front().first) >= 0) me.gifts.Theirs(me.post.front().second, now), me.post.pop_front();
                    Given g;
                    while (me.gifts.Pay(me.place, !scene || me.place != 1, now, &g)) ++me.has, ++me.copy;  // it goes into the copy too
                }
        };
        const auto gives = [&](int i) {
            Given g {1, kChestReward, 0, 5, 1};
            const auto w = p[i].gifts.Ours(g, now);
            p[i].has += w != SceneGifts::kNothing;
            if (w == SceneGifts::kGiveAndTell) p[!i].post.push_back({now + 50 + roll(1500), g});
        };
        const auto enter = [&](Side& s) { s.copy = s.has, s.gifts.Copied(); };
        const auto dies = [&](Side& s) { s.has = s.copy, s.gifts.Continued(now), enter(s); };
        // 0 alone there, the other one elsewhere; 1 both; 2 both, but only one goes through it again; 3 the other one had it first
        const int way = run % 4, who = roll(2);
        p[!who].place = way == 0 || way == 3 ? 9 : 1;
        enter(p[0]), enter(p[1]);
        if (way == 3) p[!who].place = 1, p[who].place = 9, gives(!who), wait(5000, false), p[who].place = 1, enter(p[who]);
        for (int deaths = 1 + roll(3), n = 0; n <= deaths; ++n) {
            const bool second = way == 1 || (way == 2 && !n);
            gives(who);
            if (second) wait(roll(1200), true), gives(!who);
            wait(2000 + roll(9000), second);
            if (n == deaths) break;
            wait(4000, false), dies(p[who]);
            if (way == 1 || (way == 2 && !n)) dies(p[!who]);
            wait(3000 + roll(5000), false);
        }
        wait(20000, false);
        ++times[way], wrong[way] += p[0].has != 1 || p[1].has != 1;
    }
    Check(times[3] == 1000 && !wrong[0], "given again after a Continue, the other one elsewhere: still once each");
    Check(!wrong[1], "both go through it again: once each");
    Check(!wrong[2], "only one goes through it again: the other one gets it back too");
    Check(!wrong[3], "had it from the other one before: not a second time");
    if (wrong[0] + wrong[1] + wrong[2] + wrong[3]) std::printf("     wrong: %d %d %d %d\n", wrong[0], wrong[1], wrong[2], wrong[3]);
}

static void Copy() {
    static std::uint8_t was[0x16C00], now[0x16C00], copy[0x16C00];
    constexpr int kMunny = 0x1641C, kChests = 0x5CC;
    const auto set = [&](std::uint8_t* at, std::uint32_t v) { std::memcpy(at, &v, 4); };
    const auto get = [&](const std::uint8_t* at) { std::uint32_t v; return std::memcpy(&v, at, 4), v; };
    // Since the room was entered our player has found 2 of an item, opened a chest, learned something, earned 300 munny.
    now[kCopyBag + 5] = 3, copy[kCopyBag + 5] = 1, now[kCopyBag + 6] = 0, copy[kCopyBag + 6] = 2;
    now[kChests] = 0b0011, copy[kChests] = 0b0001;
    now[0x44] = copy[0x44] = 0x81, now[0x45] = 0x82;
    set(now + kMunny, 1255), set(copy + kMunny, 955);
    now[0x26] = 0, copy[0x26] = 9;
    now[kCopyGummi + 3] = 4, copy[kCopyGummi + 3] = 4;
    std::memcpy(was, now, sizeof(now));
    now[kCopyBag + 5] = 4, now[kCopyBag + 0xFF] = 1, now[kChests] |= 0b0100, now[0x46] = 0x83, now[0x26] = 2, ++now[kCopyGummi + 3];
    set(now + kMunny, 1355);
    GiveToCopy(was, now, copy, sizeof(copy), kMunny);
    Check(copy[kCopyBag + 5] == 2 && copy[kCopyBag + 0xFF] == 1 && copy[kCopyBag + 6] == 2, "the copy: one more in the bag, ours aren't in it");
    Check(copy[kChests] == 0b0101, "their chest is open, ours isn't");
    Check(copy[0x45] == 0x83 && !copy[0x46], "an ability: next in the list");
    Check(get(copy + kMunny) == 1055, "munny: theirs only");
    Check(copy[0x26] == 9 && copy[kCopyBag + 2] == 1, "a pocket that was full then: into the bag");
    Check(copy[kCopyGummi + 3] == 5, "a gummi block");
    std::memcpy(was, now, sizeof(now));
    now[kCopyBag + 5] = 0;
    GiveToCopy(was, now, copy, sizeof(copy), -1);
    Check(copy[kCopyBag + 5] == 0, "handed over: never less than none");
}

// A world's guest for who came back without him (GuestAlong).
static void Guests() {
    const auto after = [](GuestAlong& g, int world, int ours, int theirs, bool calm, std::uint32_t from, std::uint32_t ms) {
        int who = 0;
        for (std::uint32_t t = from; t <= from + ms && !who; t += 16) who = g.Frame(world, ours, theirs, calm, t);
        return who;
    };
    GuestAlong back;
    Check(after(back, 5, 3, 3, true, 0, 5000) == 0, "both have the guest: nothing to do");
    Check(after(back, 4, 0, 3, false, 6000, 5000) == 0, "in another world: nobody joins");
    Check(after(back, 5, 0, 3, true, 12000, 2000) == 0, "back: not at once");
    Check(after(back, 5, 0, 3, true, 14016, 2000) == 3, "back: the guest joins");
    Check(after(back, 5, 3, 3, true, 17000, 5000) == 0, "and only once");
    GuestAlong story;
    after(story, 5, 3, 3, true, 0, 1000);
    Check(after(story, 5, 0, 3, true, 2000, 9000) == 0, "the story took the guest: not put back");
    GuestAlong odd;
    Check(after(odd, 5, 0, 2, true, 0, 9000) == 0, "Goofy is no guest");
    Check(after(odd, 5, 0, 200, true, 9100, 9000) == 0, "a number that is nobody");
    Check(after(odd, 5, 0, 3, false, 19000, 9000) == 0, "not in a scene");
}

static void Blade() {
    Check(MissedKeyblade(85, 1) && MissedKeyblade(82, 40), "joined in Traverse Town with the wooden sword or the dream's: the Keyblade");
    Check(!MissedKeyblade(85, 0) && !MissedKeyblade(83, 0), "not on the islands, nor in the dream");
    Check(!MissedKeyblade(81, 40) && !MissedKeyblade(86, 40) && !MissedKeyblade(0, 40), "another Keyblade stays");
}

static void Mates() {
    const auto after = [](MateBack& m, bool stands, bool in, bool calm, std::uint32_t from, std::uint32_t ms) {
        int n = 0;
        for (std::uint32_t t = from; t <= from + ms; t += 16) n += m.Frame(stands, in, calm, t);
        return n;
    };
    MateBack m;
    Check(after(m, true, true, true, 0, 9000) == 0, "Donald is in the party: nothing to do");
    Check(after(m, false, false, true, 10000, 9000) == 0, "he isn't here: nothing either");
    Check(after(m, true, false, true, 20000, 2000) == 0 && after(m, true, false, false, 22016, 9000) == 0, "the scene that lets him join comes first");
    Check(after(m, true, false, true, 32000, 2900) == 0 && after(m, true, false, true, 34912, 200) == 1, "no scene: he joins");
}

int main() {
    Guests();
    Blade();
    Mates();
    Again(7), Again(8);
    LateJoin(9);
    Copy();
    for (unsigned seed = 1; seed <= 4; ++seed) Scenes(seed);
    Drop d {};
    d.id = 5, d.orbs[1] = 6, d.items[0] = 1, d.items[2] = 1;
    Check(Valid(d), "a drop");
    // However the pickups and the news of them cross: both end up with all of it, once.
    std::mt19937 dice(7);
    int wrong = 0;
    for (int run = 0; run < 20000; ++run) {
        Player a, b;
        a.See(d), b.See(d);
        for (int step = 0; step < 60; ++step) {
            switch (dice() % 6) {
                case 0: a.Pick(5, false); break;
                case 1: b.Pick(5, false); break;
                case 2: a.Pick(5, true); break;
                case 3: b.Pick(5, true); break;
                case 4: a.Hear(b.post); break;
                case 5: b.Hear(a.post); break;
            }
        }
        while (!a.post.empty() || !b.post.empty()) a.Hear(b.post), b.Hear(a.post);
        for (int i = 0; i < 9; ++i) a.Pick(5, i % 2 != 0), b.Hear(a.post);
        while (!a.post.empty()) b.Hear(a.post);
        for (Player* p : {&a, &b}) wrong += p->paid != 6 || p->potions != 2 || p->floor[1] || p->potionsOnFloor;
    }
    Check(!wrong, "both players get all of a drop exactly once, however their pickups cross");

    DropBooks books;
    Check(books.Take({0, 0, 1}) && books.Take({77, 3, 0}), "from another room, or a drop we never saw: paid");
    books.Add(d);
    Check(!books.Take({5, 9, 0}), "an item that wasn't in the drop: not");
    Check(!books.Take({5, 0, 0}), "nor an orb that wasn't");
    for (std::uint16_t i = 100; i < 200; ++i) d.id = i, books.Add(d);
    Check(books.Take({5, 9, 0}), "very old drops are forgotten");
    d.id = 199, d.orbs[1] = 1, books.Add(d);
    Check(books.Take({199, 0, 1}) && !books.Take({199, 0, 1}), "a number that comes again is the new drop");

    DropIds ids;
    Check(ids.Next(true) == 0x8001 && ids.Next(false) == 2, "the two games' numbers never meet");
    for (int i = 0; i < 0x7FFF; ++i) if (!(ids.Next(false) & 0x7FFF)) ++g_failures;

    d.at[1] = NAN;
    Check(!Valid(d), "a place that is none");
    Check(!Valid(Taken {1, 0, 3}), "HP orbs are the taker's own");
    Check(Valid(ChestOpened {30, kChestItem, 0x66}) && Valid(ChestOpened {7, kChestMunny, 100}) && Valid(ChestOpened {7, kChestReward, 12}), "chests");
    Check(!Valid(ChestOpened {0x300, kChestItem, 1}) && !Valid(ChestOpened {3, kChestItem, 0}) && !Valid(ChestOpened {3, 6, 1}), "chests that make no sense");
    const std::uint8_t stock[] = {0x0A, 0x05, 0x3D, 0x58, 0x53, 0x01, 0x4F, 0x07, 0x20, 0x41, 0}, riku[] = {0x3C, 0x4D, 0x4F, 0x59, 0};
    const std::uint8_t want[] = {0x0A, 0x05, 0x3C, 0x4D, 0x4F, 0x59, 0x07, 0x20, 0x41, 0};
    std::uint8_t out[32];
    Check(WithName(stock, riku, out, sizeof(out)) && !std::memcmp(out, want, sizeof(want)), "another name, the control codes as they were");
    const std::uint8_t games[] = {1, 1, 0x3D, 0x58, 2, 0}, lined[] = {1, 1, 0x3C, 0x4D, 0x4F, 0x59, 2, 0};
    Check(WithName(games, riku, out, sizeof(out)) && !std::memcmp(out, lined, sizeof(lined)), "stands under the others: the spaces before it stay");
    Check(!WithName(stock, riku, out, 6), "no room for the name");
    std::uint8_t item[16], buddy[16], line[40], found[40];
    GameText("Hi-Potion", item, sizeof(item)), GameText("Buddy", buddy, sizeof(buddy)), GameText("Hi-Potion (Buddy)", line, sizeof(line));
    Check(FoundBy(item, buddy, found, sizeof(found)) && !std::memcmp(found, line, 18), "an item with the finder's name");
    std::uint8_t longer[24];
    GameText("SomebodyVeryLong", longer, sizeof(longer)), GameText("Hi-Potion (Somebody)", line, sizeof(line));
    Check(FoundBy(item, longer, found, sizeof(found)) && !std::memcmp(found, line, 21), "a long name: what the line has room for");
    Check(!FoundBy(item, buddy, found, 14) && !FoundBy(item, item + 9, found, sizeof(found)), "no room for it, or no name: the item alone");
    std::uint8_t words[80], meant[80], said[80], hero[16];
    GameText("Sora's status. Sora will direct his hiss.", words, sizeof(words));
    GameText("Riku's status. Riku will direct his hiss.", meant, sizeof(meant)), GameText("Riku", hero, sizeof(hero));
    Check(WithoutSora(words, hero, false, said, sizeof(said)) && !std::memcmp(said, meant, 42), "the menu's words are about Riku");
    GameText("Kairi's status. Kairi will direct her hiss.", meant, sizeof(meant)), GameText("Kairi", hero, sizeof(hero));
    Check(WithoutSora(words, hero, true, said, sizeof(said)) && !std::memcmp(said, meant, 44), "and about Kairi: her");
    Check(!WithoutSora(words, hero, true, said, 20), "no room: the game's own words");
    GameText("Sor Soda", words, sizeof(words));
    Check(!WithoutSora(words, hero, true, said, sizeof(said)), "nothing about Sora: left alone");
    const std::uint8_t bare[] = {0x0A, 0x05, 0};
    Check(!WithName(bare, riku, out, sizeof(out)), "a line without letters");
    // Sora, Donald, Goofy, Stock, us, Cancel
    Check(AsWithoutUs(5, 6).gift && AsWithoutUs(5, 6).chosen == 4 && AsWithoutUs(5, 6).choices == 5, "ours is something for Stock");
    Check(!AsWithoutUs(4, 6).gift && AsWithoutUs(4, 6).chosen == 4 && AsWithoutUs(1, 6).chosen == 1, "the others are what they were");
    Check(!AsWithoutUs(6, 6).gift && AsWithoutUs(6, 6).chosen == 5, "Cancel is still the last");
    Check(!Valid(Bought {0, 1, 0}) && !Valid(Bought {3, 0, 0}) && !Valid(Bought {3, 100, 0}) && Valid(Bought {3, 99, 1}), "what can be bought");
    TakenList l {};
    Check(!Valid(l), "an empty list");
    l.count = 32;
    Check(!Valid(l), "a list longer than it can be");
    static_assert(sizeof(TakenList) <= 0x80 && sizeof(Drop) <= 0x80 && sizeof(ChestOpened) <= 0x80 && sizeof(Given) <= 0x80);
    std::printf(g_failures ? "FAILED (%d)\n" : "PASS\n", g_failures);
    return g_failures != 0;
}
