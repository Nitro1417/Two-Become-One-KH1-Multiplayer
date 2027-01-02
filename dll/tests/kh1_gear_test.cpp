// Self-test of src/kh1/kh1_gear.hpp, no game needed: exit 0 = PASS.
#include <cstdio>
#include <cstdlib>

#include "../src/kh1/kh1_gear.hpp"
#include "../src/kh1/kh1_sheet.hpp"
#include <utility>

using namespace kh1coop;

namespace {
int g_failures = 0;
void Check(bool ok, const char* what) {
    std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++g_failures;
}
// Items 10 to 19 are accessories, 30 to 39 Donald's weapons, 40 to 49 Goofy's.
int KindOf(int item) { return item / 10 == 1 ? 1 : item / 10 == 3 ? 3 : item / 10 == 4 ? 4 : 0; }

struct Player {
    bool host;
    Kits kits {};
    GearShare share;
    bool menu = false, menuDone = false;
    int puts = 0;
    void Frame() {
        if (menu) return;
        Kits want;
        if (share.Step(host, kits, menuDone, KindOf, &want)) kits = want, ++puts;
        menuDone = false;
    }
    void Open() { menu = true; }
    void Close() { menu = false, menuDone = true; }
};
void Exchange(Player& a, Player& b) {
    if (a.share.Has()) b.share.Heard(a.share.Say(a.host));
    if (b.share.Has()) a.share.Heard(b.share.Say(b.host));
}
void Run(Player& a, Player& b, int frames = 6) {
    for (int i = 0; i < frames; ++i) a.Frame(), b.Frame(), Exchange(a, b);
}
Kits Start(std::uint8_t staff, std::uint8_t ring) {
    Kits k {};
    k[0].weapon = staff, k[0].slots = 2, k[0].worn[0] = ring;
    k[0].abilities[0] = 5, k[0].abilities[1] = 6 | kAbilityOff;
    k[1].weapon = 40, k[1].slots = 3;
    return k;
}
}  // namespace

int main() {
    Player h {true, Start(30, 10)}, c {false, Start(31, 11)};
    c.share.StartAt(77);
    Run(h, c);
    Check(Same(h.kits, c.kits) && h.kits[0].weapon == 30 && c.puts == 1 && !h.puts, "at first the host's set counts, put on once");

    h.Open(), h.kits[0].weapon = 32, h.Close(), Run(h, c);
    Check(c.kits[0].weapon == 32, "the host changes a weapon: both have it");
    c.Open(), c.kits[0].worn[1] = 12, c.kits[1].weapon = 41, Run(h, c);
    Check(!h.kits[0].worn[1], "nothing goes across while the menu is open");
    c.Close(), Run(h, c);
    Check(h.kits[0].worn[1] == 12 && h.kits[1].weapon == 41 && Same(h.kits, c.kits), "the other player changes two things: both have them");
    c.Open(), c.kits[0].worn[1] = 0, c.Close(), Run(h, c);
    Check(!h.kits[0].worn[1] && Same(h.kits, c.kits), "a piece taken off is off in both");
    c.Open(), c.kits[0].abilities[0] = 5 | kAbilityOff, c.Close(), Run(h, c);
    Check(h.kits[0].abilities[0] == (5 | kAbilityOff), "an ability switched off is off in both");

    c.kits = Start(31, 11), Run(h, c);
    Check(Same(h.kits, c.kits) && c.kits[0].weapon == 32, "Continue brings an older set: the host's comes back");
    h.kits[0].weapon = 33, Run(h, c);
    Check(c.kits[0].weapon == 33, "the host's own older set goes to both");

    h.Open(), c.Open(), h.kits[0].weapon = 34, c.kits[0].weapon = 35, h.Close(), c.Close(), Run(h, c);
    Check(h.kits[0].weapon == 35 && c.kits[0].weapon == 35, "both change the same thing at once: one of the two, the same in both");
    h.Open(), c.Open(), h.kits[1].weapon = 43, h.kits[0].worn[0] = 14, c.kits[0].weapon = 37, h.Close(), c.Close(), Run(h, c);
    Check(Same(h.kits, c.kits) && h.kits[1].weapon == 43 && h.kits[0].worn[0] == 14 && h.kits[0].weapon == 37, "each changes something else at once: all of it stays");
    h.Open(), c.Open(), c.kits[0].weapon = 36, c.Close(), Run(h, c);
    Check(c.kits[0].weapon == 36 && h.kits[0].weapon == 37, "the host is still in a menu: the change waits");
    h.Close(), Run(h, c);
    Check(h.kits[0].weapon == 36 && c.kits[0].weapon == 36, "and comes once it is closed");

    Kit mine = h.kits[0], bad = mine;
    bad.weapon = 40, bad.worn[0] = 33;
    Check(Same(Merged(mine, bad, 1, KindOf), mine), "Goofy's weapon isn't for Donald, and no weapon is an accessory");
    bad = mine, bad.slots = 1, bad.worn[0] = 15, bad.worn[1] = 16;
    mine.worn[1] = 13;
    const Kit few = Merged(mine, bad, 1, KindOf);
    Check(few.worn[0] == 15 && few.worn[1] == 13, "they can wear fewer: our second one stays");
    Kit order = mine;
    order.abilities[0] = 6, order.abilities[1] = 5;
    mine.abilities[0] = 5 | kAbilityOff, mine.abilities[1] = 6 | kAbilityOff, mine.abilities[2] = 7;
    const Kit on = Merged(mine, order, 1, KindOf);
    Check(on.abilities[0] == 5 && on.abilities[1] == 6 && on.abilities[2] == 7, "abilities go by which they are, not by their place");
    Kit none {};
    Check(Same(Merged(none, mine, 1, KindOf), none) && Same(Merged(mine, none, 1, KindOf), mine), "somebody who hasn't joined yet is left alone");

    // The other player's sheet, for the menu.
    SheetPacket sheet {kSheetMagic, kVersion, 0, 0, {}};
    sheet.sheet[4] = 12, sheet.sheet[0x1C] = 2, sheet.sheet[0x25] = 3;
    Check(GoodSheet(sheet), "a sheet as the game has it");
    for (const auto& [at, value] : {std::pair {4, 0}, {4, 101}, {0x1C, 9}, {0x25, 200}, {0x43, 0x7F}}) {
        SheetPacket broken = sheet;
        broken.sheet[at] = static_cast<std::uint8_t>(value);
        Check(!GoodSheet(broken), "a sheet the menu would trip over");
    }
    sheet.who = 2;
    Check(GoodSheet(sheet), "the host's Goofy");
    sheet.who = kSheetWho;
    Check(!GoodSheet(sheet), "a character there isn't");
    sheet.who = 0;
    sheet.path = kSheetPaths;
    Check(!GoodSheet(sheet), "a path there isn't");
    const std::uint8_t party[] = {0, 1, 2, 9};
    Check(WhoToLend(party, 3) == 9 && WhoToLend(party, 4) == 8, "whose sheet is lent: somebody who isn't there");
    Check(PlaceFor(3, true) == 3 && PlaceFor(4, true) == 3 && PlaceFor(4, false) == 4 && PlaceFor(1, true) == 1, "behind the last, or instead of the one outside");

    // Packets get lost, menus open and close at any time: in the end both have the same.
    std::srand(1);
    bool same = true;
    for (int round = 0; round < 3000 && same; ++round) {
        Player a {true, Start(30, 10)}, b {false, Start(31, 11)};
        b.share.StartAt(static_cast<std::uint32_t>(std::rand()));
        for (int i = 0; i < 80; ++i) {
            for (Player* p : {&a, &b}) {
                if (std::rand() % 6 == 0) p->menu ? p->Close() : p->Open();
                if (p->menu && std::rand() % 3 == 0) p->kits[0].weapon = static_cast<std::uint8_t>(30 + std::rand() % 10);
                p->Frame();
            }
            if (a.share.Has() && std::rand() % 3) b.share.Heard(a.share.Say(true));
            if (b.share.Has() && std::rand() % 3) a.share.Heard(b.share.Say(false));
        }
        for (Player* p : {&a, &b})
            if (p->menu) p->Close();
        Run(a, b, 10);
        same = Same(a.kits, b.kits);
    }
    Check(same, "3000 runs with lost packets and menus: always the same in the end");
    std::printf("%s\n", g_failures ? "FAILED" : "PASS");
    return g_failures != 0;
}
