// The rules of kh1_story.hpp: scenes that run in both games, one story for two saves.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>

#include "../src/kh1/kh1_copy.hpp"
#include "../src/kh1/kh1_story.hpp"

using namespace kh1coop;

int g_failures = 0;
void Check(bool ok, const char* what) {
    std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
    g_failures += !ok;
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
    Check(a.event == SceneShare::kTalk, "a skippable talk is");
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
            const int at = std::rand() % kStoryBytes, who = at % 3;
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
    for (int i = 0; i < kStoryBytes; ++i) off += host[i] != want[i] || mine[i] != want[i];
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

int main() {
    Continue();
    Scenes();
    Story();
    std::printf(g_failures ? "%d FAILED\n" : "PASS\n", g_failures);
    return g_failures != 0;
}
