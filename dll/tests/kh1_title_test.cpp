// NEW GAME together and the picture of LOAD (CO-OP), without a game. kh1_title_test [folder]: also writes the pictures there.
#include <cstdio>
#include <cstring>
#include <string>

#include "../src/kh1/kh1_label.hpp"
#include "../src/kh1/kh1_title.hpp"

using namespace kh1coop;

static int g_bad = 0;
static void Expect(bool ok, const char* what) {
    std::printf("%s: %s\n", ok ? "ok  " : "BAD ", what);
    g_bad += !ok;
}

int main(int argc, char** argv) {
    using S = StartTogether;
    {
        S a;
        Expect(!a.Frame(true, false, S::kNotReady) && a.Now() == S::kReady && a.MayGoBack(), "alone: ready, no start, may go back");
        Expect(!a.Frame(true, false, S::kBoth), "nobody there: what they said before counts for nothing");
        Expect(!a.Frame(true, true, S::kNotReady) && a.Now() == S::kReady, "they aren't ready");
        Expect(!a.Frame(true, true, S::kReady) && a.Now() == S::kBoth && !a.MayGoBack(), "they are, but don't know of us: no start, no way back");
        Expect(a.Frame(true, true, S::kBoth), "they know: start");
        Expect(!a.Frame(false, true, S::kBoth) && a.Now() == S::kNotReady, "not ready any more: no start");
        Expect(a.Frame(true, true, S::kPlaying), "they play already: start");
    }
    // Any order, any packet lost: never one alone, always both in the end.
    bool never = true, always = true;
    unsigned seed = 7;
    const auto dice = [&](unsigned n) { return (seed = seed * 1103515245 + 12345) / 65536 % n; };
    for (int round = 0; round < 20000; ++round) {
        S p[2];
        S::State heard[2] = {S::kNotReady, S::kNotReady};
        bool ready[2] = {}, started[2] = {};
        for (int t = 0; t < 400; ++t)
            for (int i = 0; i < 2; ++i) {
                if (started[i]) {
                    if (dice(4)) heard[!i] = S::kPlaying;
                    continue;
                }
                if (!ready[i]) ready[i] = t > 100 || !dice(10);
                else if (t < 100 && p[i].MayGoBack() && !dice(10)) ready[i] = false;
                started[i] = p[i].Frame(ready[i], true, heard[i]);
                never &= !started[i] || ready[!i] || started[!i];
                if (dice(4)) heard[!i] = started[i] ? S::kPlaying : p[i].Now();
            }
        always &= started[0] && started[1];
    }
    Expect(never, "20000 tries with lost packets: nobody starts while the other has gone back");
    Expect(always, "and both start in the end");

    Expect(!label::Words("UK_title_img141.dds") && !label::Words("xa_ex_0010") && label::Words("UK_title_img140"), "only THEATER's picture is ours");
    Expect(!std::strcmp(label::Words("GR_title_img140.dds"), "LADEN (KOOP)"), "in the game's language");
    for (const char* lang : {"UK_", "FR_", "GR_", "IT_", "SP_"}) {
        const std::string name = std::string(lang) + "title_img140.dds";
        const char* words = label::Words(name.c_str());
        const auto d = label::Draw(words);
        bool letters = true;
        for (const char* c = words; *c; ++c) letters &= *c == ' ' || label::In(*c, *c == ')' ? label::WidthOf(*c) - 2 : 2, 28);
        Expect(d.size() == 128 + 4u * 2048 * 128 && letters && label::kLeft + label::WidthOf(words) < 1200, words);
        if (argc < 2) continue;
        if (FILE* f = std::fopen((std::string(argv[1]) + "/" + name).c_str(), "wb")) std::fwrite(d.data(), 1, d.size(), f), std::fclose(f);
    }
    std::puts(g_bad ? "FAILED" : "PASS");
    return g_bad;
}
