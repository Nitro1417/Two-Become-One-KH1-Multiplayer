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

    // The Critical mode mod's switch, in code as its compiler writes it.
    {
        std::uint8_t code[400] = {};
        const auto put = [&](int at, int on, int chosen) {
            const std::uint8_t k[] = {0x0F, 0xB6, 0x05, 0, 0, 0, 0, 0x85, 0xC0, 0x75, 0x15, 0x0F, 0xB6, 0x05, 0, 0, 0, 0, 0x85, 0xC0, 0x75, 0x0A, 0xC7, 0x44, 0x24, 0x20, 0, 0, 0, 0,
                                      0xEB, 0x08, 0xC7, 0x44, 0x24, 0x20, 1, 0, 0, 0, 0x0F, 0xB6, 0x44, 0x24, 0x20, 0x88, 0x05, 0, 0, 0, 0, 0xC6, 0x05, 0, 0, 0, 0, 0};
            std::memcpy(code + at, k, sizeof(k));
            const int to[][3] = {{3, 4, on}, {14, 4, chosen}, {47, 4, on}, {53, 5, chosen}};
            for (const auto& t : to) {
                const std::int32_t far = t[2] - (at + t[0] + t[1]);
                std::memcpy(code + at + t[0], &far, 4);
            }
        };
        Expect(!FindCritical(code, sizeof(code)).on, "no such code: no switch");
        put(40, 300, 301);
        const CriticalSwitch s = FindCritical(code, sizeof(code));
        Expect(s.on == code + 300 && s.chosen == code + 301, "Critical's switch is found");
        Expect(!FindCritical(code, 90).on, "cut off: not read past the end");
        put(140, 310, 311);
        Expect(!FindCritical(code, sizeof(code)).on, "twice: not sure, so none");
        std::memset(code, 0, sizeof(code)), put(40, 300, 300);
        Expect(!FindCritical(code, sizeof(code)).on, "one address for both: none");
    }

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
