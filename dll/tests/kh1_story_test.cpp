// The rules of kh1_story.hpp: scenes that run in both games, one story for two saves.
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>

#include "../src/kh1/kh1_copy.hpp"
#include "../src/kh1/kh1_deed.hpp"
#include "../src/kh1/kh1_gummi.hpp"
#include "../src/kh1/kh1_scenes.hpp"
#include "../src/kh1/kh1_story.hpp"
#include "../src/kh1/kh1_tag.hpp"
#include "../src/kh1/kh1_twin.hpp"
#include "../src/kh1/kh1_voice.hpp"

using namespace kh1coop;

int g_failures = 0;
void Check(bool ok, const char* what) {
    std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
    g_failures += !ok;
}

// The arena: one round's program ends in the scene between the rounds, and that in the next round.
void Rounds() {
    SceneShare a, b;
    a.Started(1, false, 0), b.Started(1, false, 0);
    Check(!b.Holds(1, true, 1, 1, 0), "a round's start: they are there already");
    Check(a.Holds(1, true, 1, 0, 0) && !a.Holds(1, true, 1, 1, 16), "and who is first waits");
    b.Follows(20);
    Check(b.Holds(20, true, 1, 1, 100, true) && b.Holds(20, true, 1, 1, 5000, true), "their round goes on: ours waits in the scene after it");
    a.Follows(20);
    Check(b.Holds(20, true, 20, a.places, 5100, true), "and for them to come to its end");
    Check(!a.Holds(20, true, 20, b.places, 9000, true) && !b.Holds(20, true, 20, a.places, 9000, true), "then both go on");
    SceneShare c;
    c.Started(20, true, 0), c.Holds(20, true, 0, 0, 0), a.Follows(2), c.Follows(2);
    Check(!a.Holds(2, true, 2, 1, 9100) && !c.Holds(2, true, 2, a.places, 9100), "whatever way each came to a scene, its places count anew");
}

void Tag() {
    bool apart = true, whole = true;
    for (const TagFont::Glyph& g : TagFont::kGlyphs) {
        int rows = 0;
        for (int i = 0; i < 100; ++i) {
            const auto r = TagFont::At(g, (i + 0.5f) / 100);
            rows += r.count > 0;
            for (int k = 0; k < r.count; ++k) apart &= r.piece[k].left >= 0 && r.piece[k].right <= g.wide + 0.001f && (k == 0 || r.piece[k].left > r.piece[k - 1].right);
        }
        whole &= g.letter == ' ' ? rows == 0 : rows >= 20;
    }
    Check(apart && whole, "the slanted letters: each one there, in its own width, nothing twice");
    Check(TagFont::Knows("Nitro_1417") && TagFont::Knows("Co op") && !TagFont::Knows("J\xF6rg") && !TagFont::Knows("") && TagFont::Wide("ab") > TagFont::Wide("a"), "which names they can write");
    Check(std::fabs(LettersY(137, 1) - 109.3f) < 0.1f && std::fabs(LettersX(257.6f, 2560, 1440) - 256) < 0.01f, "letters stand where the picture has them");
    Check(HpPart(13, 26) == 0.5f && HpPart(30, 26) == 1 && HpPart(5, 0) == 0 && HpColour(0.2f) != HpColour(0.5f), "the other ship's HP");
    // The sign: nothing of its pill twice, nothing outside, the pointer's tip where it should be, letters within the clamps.
    for (const float size : {0.55f, 0.8f, 1.0f}) {
        const TagSign t {256, 200, size, 0.643f, 448 / 1080.0f};
        struct Area { float l, t, r, b; };
        std::vector<Area> pill;
        float left = 512, right = 0, low = 0;
        int boxes = 0, words = 0;
        bool inside = true;
        t.Draw("IN MENU", [&](float l, float top, float r, float bottom, std::uint32_t colour) {
            ++boxes, low = (std::max)(low, bottom);
            inside &= r > l && bottom > top && l >= 256 - TagSign::kHalf * size * 0.643f - 0.01f && r <= 256 + TagSign::kHalf * size * 0.643f + 0.01f && top >= t.Top() - 0.01f;
            if (colour != TagSign::kBlue && colour != TagSign::kDark) ++words, left = (std::min)(left, l), right = (std::max)(right, r);
            else pill.push_back({l, top, r, bottom});
        });
        Check(inside && std::fabs(low - 200) < 0.01f && boxes < 600, "the sign: all in its place, its pointer's tip on the head");
        Check(words > 50 && left > 256 - (TagSign::kHalf - 12) * 0.643f * size && right < 256 + (TagSign::kHalf - 12) * 0.643f * size && std::fabs((left + right) / 2 - 256) < 1, "its letters are in the middle, between the clamps");
        bool once = true;
        for (std::size_t i = 0; i < pill.size(); ++i)
            for (std::size_t k = 0; k < i; ++k)
                once &= (std::min)(pill[i].r, pill[k].r) - (std::max)(pill[i].l, pill[k].l) < 0.001f || (std::min)(pill[i].b, pill[k].b) - (std::max)(pill[i].t, pill[k].t) < 0.001f;
        Check(once, "and nothing of its pill is filled twice");
    }
    const float through[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 1}, {0, 0, 0, 0}};
    float x, y, deep;
    Check(TagWhere(through, {0, 0, 100}, &x, &y, &deep) && x == 256 && y == 224 && deep == 100, "straight ahead is the middle");
    Check(TagWhere(through, {50, 50, 100}, &x, &y, &deep) && x == 384 && y == 336, "right and down: the world's height counts downwards");
    const float joint[4][3] = {{10, 90, 0}, {0, -60, 5}, {0, -3.7e6f, 0}, {9000, -80, 0}};
    Check(TagTop({0, 100, 0}, 4, [&joint](int i) { return joint[i]; }) == -60, "the head, and no joint from outside the body");
    Check(!TagWhere(through, {0, 0, -5}, &x, &y, &deep), "behind the camera: nowhere");
}

void Twin() {
    TwinPlace t;
    t.Frame(0, 0, 0, nullptr, 0);  // he looks along z
    Check(std::fabs(t.dx - 90) < 0.1f && std::fabs(t.dz) < 0.1f, "beside Sora");
    t.Frame(5, 5, 3.1f, nullptr, 0);
    Check(std::fabs(t.dx - 90) < 0.1f, "he turns and walks: no swinging around him");
    const float right[][2] = {{590, 0}};
    t.Frame(500, 0, 0, right, 1);
    Check(std::fabs(t.dx + 90) < 0.1f, "a new shot, somebody stands there: the other side");
    const float both[][2] = {{90, 10}, {-90, 10}};
    t.Reset(), t.Frame(0, 0, 0, both, 2);
    Check(t.dz < -60, "both sides taken: behind him");
    const float all[][2] = {{90, 0}, {-90, 0}, {60, -60}, {-60, -60}, {0, -100}};
    t.Reset(), t.Frame(0, 0, 0, all, 5);
    Check(std::hypot(t.dx, t.dz) > 89, "no room at all: somewhere, never in him");
}

struct Game {
    SceneShare s;
    bool waits = false, again = false;
    int event = 0, left = 0, starts = 0;
    void Start(int n, int frames, const Game* forThem) { s.Started(n, forThem != nullptr, forThem ? forThem->s.count : 0), event = n, left = frames, ++starts; }
    void Frame(const Game& o, bool together, int frames, std::uint32_t ms) {
        if (const int n = s.Frame(event, together, o.event, o.s.count)) Start(n, frames, &o);
        if (!event || --left > 0) return;
        waits = s.Holds(event, together, o.event, o.s.places, ms);
        if (waits) return;
        if (again) again = false, left = frames;  // a second waiting place in the same scene
        else event = 0;
    }
};

void Scenes() {
    Game a, b;
    std::uint32_t ms = 0;
    const auto run = [&](int frames, bool together, int la, int lb) {
        for (int i = 0; i < frames; ++i, ms += 16) a.Frame(b, together, la, ms), b.Frame(a, together, lb, ms);
    };
    run(60, true, 100, 100);
    a.Start(3, 100, nullptr), run(40, true, 100, 200);
    Check(b.event == 3 && b.starts == 1, "a scene starts in the other game too");
    run(100, true, 100, 200);
    Check(a.event == 3 && a.waits && b.event == 3, "the faster player waits at its end");
    run(200, true, 100, 200);
    Check(!a.event && !b.event && a.starts == 1 && b.starts == 1, "both go on, and nobody sees it twice");
    a.Start(4, 100, nullptr), run(5, true, 100, 100), b.Start(4, 100, nullptr), run(300, true, 100, 100);
    Check(a.starts == 2 && b.starts == 2 && !a.event && !b.event, "started by both on their own: once each");
    a.Start(4, 20, nullptr), run(400, true, 20, 20);
    Check(a.starts == 3 && !a.event && !b.event, "a very short one leaves nobody waiting");
    a.Start(5, 100, nullptr), run(300, false, 100, 100);
    Check(!a.event && b.event == 0 && b.s.Last() != 5, "in another room it is one player's own, and nobody waits");
    run(100, true, 100, 100);
    Check(!b.event, "and is not made up for later");
    a.Start(6, 400, nullptr), run(100, false, 400, 100), run(60, true, 400, 100);
    Check(b.event == 6, "walking in on a scene joins it");
    a.event = b.event = 0, run(200, true, 1, 1);
    a.again = b.again = true;
    a.Start(8, 50, nullptr), b.Start(8, 200, nullptr), run(100, true, 50, 50);
    Check(a.waits && a.s.places == 1, "a scene with two waiting places: the first");
    run(103, true, 50, 50);
    Check(!a.waits && a.event && b.event && b.s.places == 1, "both go on from it");
    run(100, true, 50, 50);
    Check(!a.event && !b.event, "and end");
    b.Start(SceneShare::kOwn, 100, nullptr), run(200, true, 1, 1);
    Check(a.starts == 6 || !a.event, "a room's own scene is never started for the other");
    b.Start(SceneShare::kTalk, 100, nullptr), run(50, true, 100, 100);
    Check(a.event == SceneShare::kTalk, "one from examining something is");
    Check(OnesOwnTalk(0x20001) && !OnesOwnTalk(0x20001 | kKindMask) && !OnesOwnTalk(0), "a talk with somebody is the player's own");
    Game c, d;
    c.Start(7, 1, nullptr), d.Start(7, 1000000, nullptr);
    std::uint32_t t = 0;
    for (; c.event && t < 100000; t += 16) c.Frame(d, true, 1, t);
    Check(t >= SceneShare::kLongestMs && t < SceneShare::kLongestMs + 100, "nobody waits longer than a minute");
}

void Story() {
    auto host = std::make_unique<std::uint8_t[]>(kStoryBytes), mine = std::make_unique<std::uint8_t[]>(kStoryBytes);
    std::srand(1);
    for (int i = 0; i < kStoryBytes; ++i) host[i] = static_cast<std::uint8_t>(std::rand());
    StoryFriend f;
    Check(f.Take(mine.get(), host.get(), 0) == 0 && f.Edits(mine.get()).empty(), "nothing before it is agreed");
    f.Begin(mine.get());
    f.Take(mine.get(), host.get(), 0);
    Check(!std::memcmp(mine.get(), host.get(), kStoryBytes) && f.Edits(mine.get()).empty(), "an older save gets the host's story");

    // Both play on, apart; packets get lost. Each byte is changed by one of them, or by both to the same value.
    auto want = std::make_unique<std::uint8_t[]>(kStoryBytes), seen = std::make_unique<std::uint8_t[]>(kStoryBytes);
    std::memcpy(want.get(), host.get(), kStoryBytes);
    std::memcpy(seen.get(), host.get(), kStoryBytes);
    std::uint32_t answered = 0, seenAnswered = 0;
    for (int round = 0; round < 4000; ++round) {
        if (round < 2000) {
            const int at = std::rand() % kStoryHosts, who = at % 3;
            const std::uint8_t v = static_cast<std::uint8_t>(want[at] < 255 ? want[at] + 1 : 255);
            want[at] = v;
            if (who != 1) host[at] = v;
            if (who != 0) mine[at] = v;
        }
        const auto edits = f.Edits(mine.get());
        if (!edits.empty() && std::rand() % 3 == 0 && answered != f.Number()) {
            for (const StoryEdit& e : edits) TakeEdit(host.get(), e);
            answered = f.Number();
        }
        if (std::rand() % 3 == 0) std::memcpy(seen.get(), host.get(), kStoryBytes), seenAnswered = answered;
        if (std::rand() % 2 == 0) f.Take(mine.get(), seen.get(), seenAnswered);
    }
    int off = 0;
    for (int i = 0; i < kStoryBytes; ++i) off += !OwnCount(i) && (host[i] != want[i] || mine[i] != want[i]);
    Check(off == 0, "both play on apart, packets get lost: one story in the end");

    std::uint8_t* h = host.get();
    h[10] = 5, h[kStoryFar + 4] = 50;
    Check(!TakeEdit(h, {10, 4, 9}) && h[10] == 5, "where both changed something, the host's counts");
    Check(!TakeEdit(h, {kStoryFar + 4, 50, 40}) && TakeEdit(h, {kStoryFar + 4, 10, 60}) && h[kStoryFar + 4] == 60, "how far a world is never goes back");
    Check(!TakeEdit(h, {60000, 0, 1}), "a place outside the story is refused");
    std::memcpy(mine.get(), h, kStoryBytes);
    Check(!Ahead(mine.get(), h), "the same story isn't ahead");
    ++mine[kStoryFar + 5];
    Check(mine[kStoryFar + 5] == 0 || Ahead(mine.get(), h), "a story further anywhere is");
}

// Whoever is at a scene first waits for the other; the two then go on within a frame of each other.
void AtTheStart() {
    // Scenes that move the story, out of the game's files; not the shop's (50), not the Dive, no scene twice.
    Check(game::MovesStory(3, 10, 2, 3) && game::MovesStory(3, 0, 2, 1) && !game::MovesStory(3, 10, 2, 50) && !game::MovesStory(3, 10, 2, 0), "story scenes of Traverse Town");
    Check(game::SmallTalk(3, 10, 2, 2) && !game::SmallTalk(3, 10, 2, 3), "small talk in the shop");
    SceneGate shop;
    Check(shop.Holds(3, true, true, true, false, 1000, true) && shop.Holds(3, true, true, true, false, 60000, true), "they are in a menu: it waits");
    Check(shop.Holds(3, true, true, true, false, 60500) && !shop.Holds(3, true, true, true, false, 71000), "out of it they have their ten seconds");
    int twice = 0;
    for (const auto& x : game::kStoryScenes)
        for (const auto& y : game::kStoryScenes) twice += &x < &y && x.world == y.world && x.room == y.room && x.set == y.set && x.scene == y.scene;
    Check(!twice && !game::MovesStory(0, 1, 2, 1), "no story scene twice, none in the Dive");
    SceneGate a, b;
    Check(!a.Holds(0, false, true, false, false, 0) && !a.Holds(3, false, true, false, false, 16) && !a.Came(), "not yet a scene to skip: nothing waits");
    Check(a.Holds(3, true, true, false, false, 32) && a.Waits() && a.Came(), "the first one waits");
    Check(a.Holds(3, true, true, false, false, 600000), "however long it takes");
    Check(a.Holds(3, true, true, true, false, 600016) && !b.Holds(3, true, true, true, a.Came(), 600500), "the second one doesn't");
    Check(!a.Holds(3, true, true, true, b.Came(), 600516) && !a.Waits(), "and lets the first go on");
    Check(!a.Holds(3, true, true, false, false, 700000), "once it goes on it is never held again");
    Check(!a.Holds(0, false, true, false, false, 700016) && a.Holds(4, true, true, false, false, 700032), "the next scene is another one");
    Check(!a.Holds(4, true, false, false, false, 700048), "the other player is gone: on alone");
    SceneGate c;
    c.Holds(5, true, true, false, false, 100), c.Holds(5, true, true, true, false, 50000);
    Check(c.Holds(5, true, true, true, false, 59999) && !c.Holds(5, true, true, true, false, 60000), "they are here and don't get it: on after a while");
    SceneGate e;
    e.Holds(6, true, true, true, false, 100, true);
    Check(e.Holds(6, true, true, true, false, 900000, true) && !e.Holds(6, true, true, true, true, 900016, true), "they are still choosing: as long as they take");
    SceneGate d;
    d.Holds(6, true, true, false, false, 100), d.Leave();
    Check(d.Holds(6, true, true, true, true, 200) && !d.Came() && !d.Holds(0, false, true, false, false, 300) && d.Holds(6, true, true, false, false, 400), "called off: held until the room is gone, and there again the next time");

    static std::uint8_t story[kStoryBytes];
    StoryCalm calm;
    Check(!calm.Before(), "no story from before a scene yet");
    story[5] = 1, calm.Frame(story, false, false, 0), story[5] = 2;
    Check(calm.Frame(story, true, false, 5000, true)[5] == 1 && calm.Frame(story, true, false, 90000, true)[5] == 1 && calm.Calm() && calm.Before()[5] == 1,
          "while it waits the story from before it goes out");
    calm.Frame(story, true, false, 90016);
    Check(calm.Frame(story, true, false, 91000)[5] == 2, "then the scene's");
}

// What one of them did alone in the room must be in the other's story before a scene is joined there.
void BeforeAScene() {
    static std::uint8_t host[kStoryBytes], mine[kStoryBytes];
    std::memset(host, 0, kStoryBytes), std::memset(mine, 0, kStoryBytes);
    {   // both name the raft
        StoryFriend raft;
        raft.Begin(mine);
        host[kStoryHosts] = 5, mine[kStoryHosts] = 7, mine[kStoryHosts + 1] = 8;
        const bool quiet = raft.Edits(mine).empty();
        raft.Take(mine, host, 0);
        Check(quiet && mine[kStoryHosts] == 5 && !mine[kStoryHosts + 1] && !TakeEdit(host, {kStoryHosts, 5, 7}), "the host's name for the raft is it");
        host[kStoryHosts] = mine[kStoryHosts] = 0;
    }
    StoryCalm c;
    Check(c.Frame(host, true, false, 50) == host && !c.Calm(), "met in the middle of a scene: no story from before it");
    c.Frame(host, false, false, 100);
    host[11] = 1;  // the door has been talked about
    const std::uint8_t* out = c.Frame(host, false, false, 200);
    Check(out[11] == 1 && c.Calm() && !c.Starts(), "outside a scene the story goes out as it is");
    host[12] = 7;  // the scene's own first step
    out = c.Frame(host, true, false, 216);
    Check(out[11] == 1 && out[12] == 0 && c.Calm() && c.Starts(), "a scene begins: first the story from before it");
    Check(c.Frame(host, true, false, 800)[12] == 0 && c.Frame(host, true, false, 816)[12] == 7 && !c.Calm(), "then what the scene does");
    c.Frame(host, false, false, 2000), host[12] = 8, c.Frame(host, true, false, 2016);
    Check(c.Frame(host, true, true, 2032)[12] == 8, "it leads to another room at once: nothing is held back");

    std::memset(host, 0, kStoryBytes);
    StoryFriend f;
    f.Begin(mine);
    mine[20] = 1;
    const auto first = f.Edits(mine);
    const std::uint32_t n = f.Number();
    Check(first.size() == 1 && f.Edits(mine).size() == 1 && f.Number() == n, "the same packet until there is more");
    mine[21] = 1;
    Check(f.Edits(mine).size() == 2 && f.Number() != n, "a later change doesn't wait for the answer");
    for (const StoryEdit& e : first) TakeEdit(host, e);  // the host takes the first; meanwhile that byte moves on
    mine[20] = 2;
    const auto last = f.Edits(mine);
    f.Take(mine, host, n);
    for (const StoryEdit& e : last) TakeEdit(host, e);
    for (const StoryEdit& e : f.Edits(mine)) TakeEdit(host, e);
    f.Take(mine, host, f.Number());
    Check(host[20] == 2 && host[21] == 1 && mine[20] == 2 && mine[21] == 1, "a byte changed twice isn't lost");
}

// Continue after a Game Over puts back what the game copied as the room was entered: our own changes, not the other player's.
void Continue() {
    static std::uint8_t host[kStoryBytes], mine[kStoryBytes], copy[kStoryBytes], before[kStoryBytes];
    std::memset(host, 0, kStoryBytes), std::memset(mine, 0, kStoryBytes);
    StoryFriend f;
    f.Begin(mine);
    std::uint32_t answered = 0;
    const auto round = [&] {  // both ways, as often as it takes
        for (int i = 0; i < 3; ++i) {
            const auto edits = f.Edits(mine);
            for (const StoryEdit& e : edits) TakeEdit(host, e);
            answered = f.Number();
            std::memcpy(before, mine, kStoryBytes);
            f.Take(mine, host, answered);
            StoryToCopy(before, mine, copy, kStoryBytes);
        }
    };
    std::memcpy(copy, mine, kStoryBytes);  // the friend enters a room
    host[0x120] = 7, host[kStoryFar + 2] = 0x20, host[0xB00] = 1;  // the host goes on elsewhere
    round();
    mine[0x300] = 9;  // the friend sets something off here, and goes down
    round();
    Check(host[0x300] == 9 && mine[0x120] == 7, "both know of both");
    std::memcpy(mine, copy, kStoryBytes);
    Check(!mine[0x300] && mine[0x120] == 7 && mine[kStoryFar + 2] == 0x20, "Continue: the friend's own is taken back, the host's is still there");
    round();
    Check(host[0x120] == 7 && host[kStoryFar + 2] == 0x20 && host[0xB00] == 1, "and nothing of the host's is undone in the host's game");
    Check(!host[0x300] && !std::memcmp(host, mine, kStoryBytes), "the friend's room starts again in both");
}

// Riku's battle lines for Sora's.
void Voice() {
    bool fits = true, same = true;
    for (int line = -5; line < 60; ++line)
        for (int count = 0; count < 256; ++count) {
            const int n = RikuLine(line, static_cast<std::uint8_t>(count));
            fits = fits && n >= -1 && n < 15 && (line >= 0 && line < kSoraLines ? true : n == -1);  // never one of his talk lines
            same = same && (line < 10 || line == 15 || line == 17 || line == 20 || line >= kSoraLines || n >= 0);
        }
    Check(fits, "a line Riku has, and no talk in a fight");
    Check(same, "each shout of Sora's has one of his");
    Check(RikuLine(10, 0) >= 11 && RikuLine(21, 0) <= 3 && RikuLine(16, 7) == 14, "hurt when hurt, an attack when attacking");
}

// A flight together: when its start waits, and their ship out of its parts.
void Gummi() {
    FlightPacket p {};
    p.magic = kFlightMagic, p.version = kVersion, p.route = 7, p.point = -1, p.alpha = 1;
    StartWait w;
    Check(!w.Holds(nullptr, 7, -1, 0), "alone: off at once");
    p.stage = Flight::kMap;
    Check(w.Holds(&p, 7, -1, 100) && !w.Holds(&p, 7, -1, 100 + StartWait::kChooseMs), "somebody still choosing gets a moment, no more");
    w.Clear(), p.stage = Flight::kLoading;
    Check(w.Holds(&p, 7, -1, 0) && !w.Holds(&p, 8, -1, 1) && !w.Holds(&p, 7, 2, 2), "the same course from the same start is waited for, no other");
    Check(!w.Holds(&p, 7, -1, StartWait::kLoadMs), "but not for ever");
    w.Clear();
    for (Flight s : {Flight::kReady, Flight::kFlying, Flight::kNone}) p.stage = s, Check(!w.Holds(&p, 7, -1, 5), "ready, gone or not flying: go");
    w.Clear(), p.stage = Flight::kMap, w.Holds(&p, 7, -1, 100), p.stage = Flight::kNone;
    Check(w.Holds(&p, 7, -1, 200), "they have just left the map: a moment more");
    Check(!w.Holds(&p, 7, -1, 100 + StartWait::kBetweenMs), "they went somewhere else");
    Check(GoodFlight(p), "a flight as it is sent");
    float m[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {30, 5, 0, 1}};
    TurnAbout(m);
    Check(m[0][0] == -1 && m[1][1] == 1 && m[2][2] == -1 && m[3][0] == -30 && m[3][1] == 5 && m[3][3] == 1, "one who comes towards us is turned round, their left on our right");
    p.at[1] = NAN;
    Check(!GoodFlight(p), "a ship nowhere is left out");
    p.at[1] = 0, p.stage = static_cast<Flight>(9);
    Check(!GoodFlight(p), "and a stage there isn't");

    FirePacket f {};
    const auto fire = [&f](int object) { f.hit[f.hits++ % kHitsKept] = {static_cast<std::int16_t>(object), 5}; };
    HitsIn hits;
    std::vector<int> got;
    const auto take = [&got](const Hit& h) { got.push_back(h.object); };
    fire(1), fire(2), hits.Heard(f, true, take);
    Check(got.empty(), "what they hit before we listened is left out");
    fire(3);
    const FirePacket lost = f;
    fire(4), hits.Heard(f, true, take), hits.Heard(f, true, take), hits.Heard(lost, true, take);
    Check(got == std::vector<int> {3, 4}, "a lost packet costs nothing, a second or a late one counts nothing twice");
    fire(5), hits.Heard(f, false, take), fire(6), hits.Heard(f, true, take);
    Check(got == std::vector<int> {3, 4, 6}, "a hit on another course isn't ours");
    f.hits = 0xFFFE, hits.Clear(), hits.Heard(f, true, take), got.clear();
    for (int i = 0; i < 5; ++i) fire(10 + i);
    hits.Heard(f, true, take);
    Check(got == std::vector<int> {10, 11, 12, 13, 14}, "the count goes round");
    const float shot[4][4] = {{0, 0, -2, 0}, {0, 2, 0, 0}, {2, 0, 0, 0}, {100.25f, -50, 3000, 1}};
    float back[4][4];
    UnpackShot(PackShot(7, 0x1C, 1.5f, shot), back);
    Check(std::fabs(back[0][2] + 1) < 0.02f && std::fabs(back[1][1] - 1) < 0.01f && std::fabs(back[2][0] - 1) < 0.01f && back[3][0] == 100.25f && back[3][2] == 3000, "a shot arrives where it is and as it lies");

    auto d = std::make_unique<Design>();
    std::memset(d->bytes, 0, sizeof(d->bytes));
    const std::int32_t n = 150;
    std::memcpy(d->bytes, &n, 4);
    for (int i = 0; i < n * kBlockSize; ++i) d->bytes[kShipHead + i] = static_cast<std::uint8_t>(i * 7);
    auto in = std::make_unique<ShipIn>();
    in->Heard(PartOf(*d, 2)), in->Heard(PartOf(*d, 0)), in->Heard(PartOf(*d, 0));
    Check(!in->Get(d->Sum()), "two of three parts: no ship yet");
    in->Heard(PartOf(*d, 1));
    Check(in->Get(d->Sum()) && !std::memcmp(in->Get(d->Sum())->bytes, d->bytes, static_cast<std::size_t>(d->Size())), "three in any order: theirs to the byte");
    const std::uint16_t old = d->Sum();
    d->Block(3)[4] ^= 1;
    in->Heard(PartOf(*d, 0)), in->Heard(PartOf(*d, 1));
    Check(!in->Get(old) && !in->Get(d->Sum()), "a rebuilt ship: neither until it's whole");
    in->Heard(PartOf(*d, 2));
    Check(in->Get(d->Sum()) != nullptr, "then the new one");
    ShipPacket bad = PartOf(*d, 0);
    bad.blocks = 9999, in->Heard(bad);
    bad = PartOf(*d, 0), bad.part = 200, in->Heard(bad);
    bad = PartOf(*d, 0), bad.sum ^= 5, bad.blocks = 10, in->Heard(bad);
    Check(!in->Get(bad.sum), "a part that doesn't add up makes no ship");
}

void OwnCounts() {
    static std::uint8_t mine[kStoryBytes], host[kStoryBytes];
    auto f = std::make_unique<StoryFriend>();
    f->Begin(mine);
    host[0x10B] = 1, host[0x10C] = 2;
    Check(f->Take(mine, host, 0) == 2 && mine[0x10B] == 1 && mine[0x10C] == 2, "who joins later starts with what the host has beaten on the way to Leon");
    mine[0x10B] = 2, mine[0x10C] = 1, host[0x10B] = 3, host[0x10C] = 4, host[0x904] = 10;
    Check(f->Edits(mine).empty(), "enemies beaten on the way to Leon aren't given as a change of the story");
    Check(f->Take(mine, host, 0) == 1 && mine[0x10B] == 2 && mine[0x10C] == 1 && mine[0x904] == 10, "... nor taken from the host, the rest of it is");
    mine[0x109] = 1;
    Check(f->Edits(mine).size() == 1 && f->Edits(mine)[0].at == 0x109, "a room seen on the way is given");
}

// The bed in Wonderland: pushed by one player, it is pushed in the other game as well.
void Deeds() {
    std::uint8_t a[0x400] = {}, b[0x400] = {};
    DeedWatch watch;
    DeedQueue queue;
    Deed d = {}, got = {};
    queue.Heard(d);
    watch.Begin(0x40006, 105, a, 1000);
    Check(!watch.Frame(a, true, 1100, &d), "nothing has changed yet");
    a[0x10F] |= 1;
    Check(!watch.Frame(a, true, 1200, &d), "standing on a spot is no deed");
    a[0x10C] |= 0x80;
    Check(watch.Frame(a, true, 1600, &d) && d.id == 0x40006 && d.how == 105 && d.at == 0x10C && d.bits == 0x80 && d.count == 1, "the bed is in the wall");
    a[0x10C] |= 1;
    Check(!watch.Frame(a, true, 1700, &d), "one deed each time");
    d.world = 4, d.room = 2, d.set = 0;
    queue.Heard(d), queue.Heard(d);
    Check(queue.Next(4, 2, 0, b, &got) && got.id == d.id, "the other game pushes it too");
    Check(!queue.Next(4, 2, 0, b, &got), "once");
    ++d.count, queue.Heard(d);
    Check(!queue.Next(4, 1, 0, b, &got) && !queue.Next(4, 2, 0, b, &got), "not in another room, nor later");
    ++d.count, queue.Heard(d), b[0x10C] = 0x80;
    Check(!queue.Next(4, 2, 0, b, &got), "not if it is done there already");
    queue.Silent(), b[0x10C] = 0, ++d.count, queue.Heard(d);
    Check(!queue.Next(4, 2, 0, b, &got), "nor what was done before they came");
    watch.Begin(0x40006, 105, a, 5000);
    Check(!watch.Frame(a, false, 6500, &d), "nothing came of it");
    a[0x10C] |= 2;
    Check(!watch.Frame(a, false, 6600, &d), "what changes later is something else");
    watch.Begin(0x40006, 65537, a, 8000), a[0xE8] |= 0x80;
    Check(watch.Frame(a, true, 8100, &d) && d.how == 65537, "a potion for a flower of the Lotus Forest: 0x10000 and the item");
    Check(OwnDeed(0x1800003C) && OwnDeed(0x18000102) && !OwnDeed(0x1800013F) && !OwnDeed(0x0900003C), "leaving the room and gifts stay out");
}

// The crank tower: both games' hits count in both, and a part comes to its end once.
void SpellsOnThings() {
    // "what struck it == 4 ?" and "== 2 ?", as the scripts ask it
    const std::uint32_t plant[] = {0x0A000000, 0x09000000, 0x01000006, 0x03000052, kAskKind, 0x0B000006, 0x0A000006, 0x09000004, 0x01000006, 0x0A000006, 0x09000001, 0x01000006, 0x05000000, 0x0A000006, 0x09000002, 0x01000006};
    const auto wants = [&](std::uint32_t kind) { return WantsKind([&](std::uint32_t k) { return k < 16 ? plant[k] : 0x05000000u; }, kind); };
    Check(wants(4) && !wants(3) && !wants(2), "the plant wants Thunder only; what comes after its end isn't its own");
    StruckShare a, b;
    std::uint32_t id = 0, kind = 0;
    a.Did(4, 4, 14, 0x40000, 4);
    Check(!b.Next(a.ours, 4, 4, 14, true, &id, &kind), "what was struck before we met isn't done again");
    a.Did(4, 4, 14, 0x40001, 4), a.Did(4, 4, 14, 0x40000, 4);
    Check(!b.Next(a.ours, 4, 4, 14, false, &id, &kind), "it waits for a scene");
    Check(b.Next(a.ours, 4, 4, 14, true, &id, &kind) && id == 0x40001 && kind == 4 && b.Next(a.ours, 4, 4, 14, true, &id, &kind) && id == 0x40000 &&
          !b.Next(a.ours, 4, 4, 14, true, &id, &kind), "two at once: both, each once");
    a.Did(4, 1, 0, 0x40004, 2);
    Check(!b.Next(a.ours, 4, 4, 14, true, &id, &kind) && !b.Next(a.ours, 4, 1, 0, true, &id, &kind), "another room: not here, and not later");
    for (int i = 0; i < 300; ++i) a.Did(4, 1, 0, 0x40004, 2), Check(b.Next(a.ours, 4, 1, 0, true, &id, &kind) && !b.Next(a.ours, 4, 1, 0, true, &id, &kind), "past 256");
    a.ours.kind[a.ours.count % 4] = 99, ++a.ours.count;
    Check(!b.Next(a.ours, 4, 1, 0, true, &id, &kind), "no kind of spell: nothing");
}

void Cranks() {
    CrankShare a, b;
    std::int32_t x[4] = {9, 9, 9, 24}, y[4] = {9, 9, 9, 24};
    const auto both = [&] { a.Frame(x, true, b.told), b.Frame(y, true, a.told); };
    both(), both();
    x[0] -= 3, both();
    Check(x[0] == 6 && y[0] == 6, "a hit of ours counts there");
    y[0] -= 2, x[1] -= 4, both(), both();
    Check(x[0] == 4 && y[0] == 4 && x[1] == 5 && y[1] == 5, "theirs here, both at once, and none comes back");
    x[0] -= 5, both(), both();
    Check(x[0] == -1 && y[0] == -1, "broken in both");
    x[0] = -111, both(), y[0] = -111, both();
    Check(x[0] == -111 && y[0] == -111 && a.told[0] == 8, "the script's own mark is no hit");
    x[0] = y[0] = 12, both(), both();
    Check(x[0] == 12 && y[0] == 12, "mended in both");
    for (int i = 0; i < 100; ++i) x[3] = y[3] = 24, both(), x[3] -= 7, both(), both();
    Check(x[3] == 17 && y[3] == 17, "after more than 256");
    b.Forget(), y[3] = 24, x[3] -= 5, a.Frame(x, false, b.told), b.Frame(y, true, a.told);
    Check(y[3] == 24, "what was done before they came doesn't count");
}

void TrialOfAlice() {
    TrialDice a, b;
    a.Seed(7), b.Seed(7);
    bool same = true, all[5] = {};
    for (int i = 0; i < 200; ++i) {
        const int x = a.Throw(4);
        same &= x == b.Throw(4) && x >= 0 && x <= 4;
        if (x >= 0 && x <= 4) all[x] = true;
    }
    Check(same, "the boxes lie in the same order in both games");
    Check(all[0] && all[1] && all[2] && all[3] && all[4], "and every order can come");
    Check(Trial(4, 3, 1, 2) && !Trial(4, 3, 0, 2), "the same number before the trial is a talk");
}

// The friend lights a lamp, the host hasn't taken it yet, both go down and continue: it is out in both, and can be lit again.
void Undone() {
    auto f = std::make_unique<StoryFriend>();
    std::vector<std::uint8_t> host(kStoryBytes), mine(kStoryBytes);
    constexpr int kLamp = 0xB8C;
    f->Begin(mine.data()), f->Take(mine.data(), host.data(), 0);
    mine[kLamp] = 0x20;
    Check(f->Edits(mine.data()).size() == 1 && !f->Undone(), "the lamp is on its way");
    const std::uint32_t first = f->Number();
    mine[kLamp] = 0;
    Check(f->Edits(mine.data()).empty() && f->Undone() && f->Number() != first, "and taken back after a Continue");
    f->Take(mine.data(), host.data(), f->Number());
    Check(!f->Undone() && f->Edits(mine.data()).empty(), "the host knows");
    host[kLamp] = 0x20;  // now the host lights the very same one
    f->Take(mine.data(), host.data(), f->Number());
    Check(mine[kLamp] == 0x20 && f->Edits(mine.data()).empty(), "what the host does afterwards counts, and isn't taken back");

    auto g = std::make_unique<StoryFriend>();
    std::fill(host.begin(), host.end(), std::uint8_t{0}), std::fill(mine.begin(), mine.end(), std::uint8_t{0});
    g->Begin(mine.data()), g->Take(mine.data(), host.data(), 0);
    mine[kLamp] = 0x20, g->Edits(mine.data());
    host[kLamp] = 0x20;  // it had taken it just before
    mine[kLamp] = 0, g->Edits(mine.data());
    g->Take(mine.data(), host.data(), g->Number());
    const auto& back = g->Edits(mine.data());
    Check(mine[kLamp] == 0 && back.size() == 1 && back[0].was == 0x20 && back[0].is == 0 && TakeEdit(host.data(), back[0]) && !host[kLamp], "too late: then the host's goes out as well");
}

void SaborsFirstFight() {
    Check(ScriptHp(18, 9, true, true) == 9 && ScriptHp(9, 18, true, true) == 9, "either one low: the fight is over in both games");
    Check(ScriptHp(18, 9, true, false) == 9, "also while they are already in the scene after it");
    Check(ScriptHp(18, 0, true, true) == 0 && ScriptHp(18, 0, true, false) == 18, "knocked out counts, not loaded yet doesn't");
    Check(ScriptHp(18, 5, false, true) == 18, "in another room: our own");
    Check(HpAsOne(5) && !HpAsOne(0) && !HpAsOne(1), "not the Dive or the islands, those fights are each player's own");
}

void TalksWithoutNumbers() {
    std::vector<std::uint8_t> story(0xA80);
    StoryMoves m;
    Check(!m.Moved(story.data()), "nobody talked to yet");
    m.Begins(story.data());
    story[0x606] = 4;
    Check(!m.Moved(story.data()), "small talk, or a party formed: each player's own");
    story[0x905] = 26;
    Check(m.Moved(story.data()), "Jane sends us for the slides: a scene of both");
    m.Begins(story.data());
    story[0x613] = 1;
    Check(m.Moved(story.data()) && NoNumbers(5) && !NoNumbers(4), "a slide is looked at together");
}

void Gorillas() {
    std::vector<std::uint8_t> story(0xA80);
    story[0x905] = 50, story[0x60D] = story[0x60E] = story[0x60F] = story[0x610] = 1;
    Check(!AllGorillas(story.data()) && story[0x905] == 50, "four saved: on with the fifth");
    story[0x611] = 1;
    Check(AllGorillas(story.data()) && story[0x905] == 53, "the last two at once: the story goes on");
    story[0x905] = 57;
    Check(!AllGorillas(story.data()) && story[0x905] == 57, "later: nothing to do");
}

void BlackFruit() {
    FruitShare a, b;
    std::int32_t x = 0, y = 0;
    bool broke = false;
    const auto frames = [&] { for (int i = 0; i < 2; ++i) { const auto ta = a.told, tb = b.told; x = a.Frame(x, true, tb); if (a.breaks) ++x, broke = true; y = b.Frame(y, true, ta); if (b.breaks) ++y, broke = true; } };
    frames();
    for (int i = 0; i < 7; ++i) ++x, frames(), ++y, frames();
    Check(x == 14 && y == 14 && !broke, "seven each are fourteen in both games");
    ++y, frames();
    Check(x == 15 && y == 15 && broke, "the fifteenth breaks it in both");
    frames();
    Check(a.told == 7 && b.told == 8, "and isn't told back");
    FruitShare c;
    Check(c.Frame(3, false, 9) == 3 && c.Frame(3, true, 9) == 3 && c.Frame(3, true, 12) == 6, "from before we met: not counted");
}

// They never come out of the scene: one minute in all, not one at each place.
void GivesUpOnce() {
    SceneShare s;
    s.Started(4, false, 0);
    Check(s.Holds(4, true, 4, 0, 1000) && s.Holds(4, true, 4, 0, 60999), "waits for a minute");
    Check(!s.Holds(4, true, 4, 0, 61000), "and goes on");
    Check(!s.Holds(4, true, 4, 0, 61016) && !s.Holds(4, true, 4, 0, 62000), "the next place doesn't wait again");
    s.Frame(0, true, 4, 1);
    s.Started(5, false, 1);
    Check(s.Holds(5, true, 5, 0, 70000), "the next scene does");
}

// They talk to somebody who starts a scene, in our room.
void JoinsWhenAsked() {
    JoinAsk a;
    Check(!a.Join(), "nobody asked");
    Check(a.Frame(4, true, 2000, 0) == 0 && a.Asks(), "far away: our player is asked, not pulled in");
    Check(a.Join() && a.Frame(4, true, 2000, 0) == 4 && !a.Asks(), "F6: it starts");
    a.Frame(0, false, 0, 0);
    Check(a.Frame(5, true, 2000, 0) == 0 && a.Asks(), "the next one asks anew");
    Check(a.Frame(5, true, 100, 0) == 5, "walking up to them joins too");
    a.Frame(0, false, 0, 0);
    Check(a.Frame(5, true, 100, 900) == 0, "right above them isn't near");
    a.Frame(0, false, 0, 0);
    Check(!a.Asks() && !a.Join(), "they called it off");
    Check(a.Frame(6, false, 9000, 0) == 6, "one that comes by itself starts for both");
}

static void RoundsBetween() {
    Check(FirstMatches(11, 2, 0, 1) && FirstMatches(11, 2, 0, 7) && !FirstMatches(11, 2, 0, 12) && !FirstMatches(11, 2, 9, 1) && !FirstMatches(3, 2, 0, 1) && !FirstMatches(11, 2, 0, 0), "a round of the matches before the cups");
    MatchLate back;
    Check(!back.Holds(0, 12, false, true) && back.Holds(1, 12, false, true) && back.Holds(1, 12, false, true), "they listen to Phil: our first round waits");
    Check(back.Holds(1, 2, true, true) == false && !back.Holds(0, 2, true, true) && !back.Holds(2, 2, true, true), "they fight: ours go on until the same one");
    Check(!back.Holds(2, 10, false, true), "won together, theirs a moment sooner: no waiting");
    MatchLate both;
    Check(!both.Holds(1, 1, false, true) && !both.Holds(1, 10, false, true), "from the start together: never");
    MatchLate runs;
    Check(!runs.Holds(1, 12, false, false), "nor in the game that runs the fight");
}

int main() {
    RoundsBetween();
    JoinsWhenAsked();
    GivesUpOnce();
    BlackFruit();
    Gorillas();
    TalksWithoutNumbers();
    SaborsFirstFight();
    Undone();
    TrialOfAlice();
    SpellsOnThings();
    Cranks();
    Deeds();
    OwnCounts();
    AtTheStart();
    Gummi();
    Voice();
    BeforeAScene();
    Continue();
    Rounds();
    Twin();
    Tag();
    Scenes();
    Story();
    std::printf(g_failures ? "%d FAILED\n" : "PASS\n", g_failures);
    return g_failures != 0;
}
