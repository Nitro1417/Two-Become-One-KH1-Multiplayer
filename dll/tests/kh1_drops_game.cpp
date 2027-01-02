// Shared drops and chests (src/kh1/kh1_drops.cpp) on KH1's real code, without starting the game: the exe is mapped as data, as
// in kh1_harness.cpp. One program is both players in turn: what the one would tell is handed back to it as the other. No
// network, no files, no window. Left out: models, sounds, effects.
//   kh1_drops_game.exe <KINGDOM HEARTS FINAL MIX.exe>       exit 0 = PASS
#pragma warning(disable : 4715)  // its main isn't one here
#define main harness_main
#include "kh1_harness.cpp"
#undef main

#include <MinHook.h>

#include <cstdarg>
#include <utility>
#include <vector>

#include "../src/kh1/kh1.hpp"
#include "../src/kh1/kh1_drops.hpp"
#include "../src/kh1/kh1_fight.hpp"
#include "../src/kh1/kh1_label.hpp"
#include "../src/kh1/kh1_screen.hpp"
#include "../src/kh1/kh1_title.hpp"

// The rest of the DLL, as far as the drops know it.
namespace {
int g_enemyHp = 2;
bool g_host = true;
std::string g_kept;
bool g_saves = true, g_coopSaves = true, g_link = true;
std::uint32_t g_age = ~0u;
kh1coop::StartPacket g_said {};
bool g_together = false, g_runs = false, g_peer = false;
std::vector<std::pair<std::uint32_t, std::array<std::uint8_t, 0x80>>> g_told;
}
namespace kh1coop {
std::uintptr_t Exe() { return g_exe; }
void Log(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    std::printf("      ");
    std::vprintf(fmt, args);
    std::puts("");
    va_end(args);
}
bool Hook(const game::Function& f, void* detour, void** original) {
    void* at = reinterpret_cast<void*>(g_exe + f.at);
    return std::memcmp(at, &f.first, sizeof(f.first)) == 0 && MH_CreateHook(at, detour, original) == MH_OK && MH_EnableHook(at) == MH_OK;
}
const Pose* LinkNewest() { static Pose p {}; return g_peer ? &p : nullptr; }
bool LinkHost() { return g_host; }
int EnemyHp() { return g_enemyHp; }
std::uint32_t LinkPeerAgeMs() { return g_age; }
const char* PeerName() { return "Riku"; }
bool InScene() { return false; }
std::uint32_t JustTouched() { return 0; }
std::uintptr_t PartnerSpace() { return 0; }  // so the found line stays as the game writes it: the name is looked at in the running game
void Notice(const char*, const char*, const char*, std::uint32_t) {}
void LinkUse(bool on) { g_link = on; }
void LinkSend(const void* data, int len);
bool SaveUse(bool coop) { return coop && !g_saves ? false : (g_coopSaves = coop, true); }
void SetEnemyHp(int times) { g_enemyHp = times; }
int g_forgot = 0;
void StoryForget() { ++g_forgot; }
int g_storyLoads = 0;
void StoryLoaded() { ++g_storyLoads; }
void FightForget() { ++g_forgot; }
int g_copied = 0, g_continued = 0;
void FightCopied() { ++g_copied; }
void RoamContinued() {}
void StoryContinued() {}
void FightContinued() { ++g_continued; }
void KeepSetting(const char* key, const char* value) { g_kept = std::string(key) + "=" + value; }
bool FightTogether() { return g_together; }
bool RoomCloses() { return false; }
bool FightRuns() { return g_runs; }
void FightTell(std::uint32_t kind, const void* data, int size) {
    std::array<std::uint8_t, 0x80> d {};
    std::memcpy(d.data(), data, size);
    g_told.push_back({kind, d});
}
}  // namespace kh1coop

namespace {
std::uint32_t g_munny[0x10];
std::uint8_t g_save[0x4000];
std::uintptr_t g_sora;

void Patch(std::uintptr_t at, std::initializer_list<std::uint8_t> code) {
    std::memcpy(reinterpret_cast<void*>(g_exe + at), code.begin(), code.size());
}
void PatchReturn(std::uintptr_t at, const void* what) {  // mov rax, what; ret
    std::uint8_t c[11] = {0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xC3};
    std::memcpy(c + 2, &what, 8);
    std::memcpy(reinterpret_cast<void*>(g_exe + at), c, sizeof(c));
}
std::uintptr_t Orb(int i) { return g_exe + kOrbs + static_cast<std::uintptr_t>(i) * kOrbSize; }
std::uintptr_t Box(int i) { return g_exe + kItemBoxes + static_cast<std::uintptr_t>(i) * kItemBoxSize; }
bool Lies(int i) { return At<std::uint16_t>(Orb(i) + 0x18) && !At<std::uint8_t>(Orb(i) + kOrbState); }
void Sweep() {  // an empty floor, by the game's own pool
    std::memset(reinterpret_cast<void*>(Orb(0)), 0, kOrbCount * kOrbSize);
    std::memset(reinterpret_cast<void*>(Box(0)), 0, kBoxesCount * kItemBoxSize);
    reinterpret_cast<void (*)(std::uintptr_t, std::uintptr_t, std::uint32_t, std::uint32_t)>(g_exe + 0x28A890)(g_exe + 0x2D60FB0, Orb(0), kOrbSize, kOrbCount);
}
int OnFloor(int type) {
    int n = 0;
    for (int i = 0; i < kOrbCount; ++i) n += Lies(i) && At<std::uint16_t>(Orb(i) + kOrbType) == type;
    return n;
}
int Flying() {
    int n = 0;
    for (int i = 0; i < kOrbCount; ++i) n += At<std::uint8_t>(Orb(i) + kOrbState) == 2 && At<std::uintptr_t>(Orb(i) + kOrbTaker) == g_sora;
    return n;
}
int Boxes(int item) {
    int n = 0;
    for (int i = 0; i < kBoxesCount; ++i) n += At<std::uintptr_t>(Box(i) + kItemBoxActor) && At<std::uint32_t>(Box(i)) < 2 && At<int>(Box(i) + kItemBoxItem) == item;
    return n;
}
bool Take(int type) {  // Sora stands on one
    for (int i = 0; i < kOrbCount; ++i) {
        if (!Lies(i) || At<std::uint16_t>(Orb(i) + kOrbType) != type) continue;
        if (!reinterpret_cast<std::uintptr_t (*)(std::uintptr_t, std::uintptr_t)>(g_exe + kTakeOrb.at)(Orb(i), g_exe + kOrbPlaces + i * 0x20)) return false;
        At<std::uint8_t>(Orb(i) + kOrbState) = 2, At<std::uintptr_t>(Orb(i) + kOrbTaker) = g_sora;  // what its step does then
        return true;
    }
    return false;
}
bool TakeBox(int item) {
    for (int i = 0; i < kBoxesCount; ++i) {
        const std::uintptr_t a = At<std::uintptr_t>(Box(i) + kItemBoxActor);
        if (!a || At<std::uint32_t>(Box(i)) >= 2 || At<int>(Box(i) + kItemBoxItem) != item) continue;
        At<std::uint32_t>(a) &= ~0x20u;  // it has landed: a falling one can't be taken
        return reinterpret_cast<int (*)(std::uintptr_t)>(g_exe + kTakeBox.at)(a) != 0;
    }
    return false;
}
void Frame() {
    kh1coop::Pose mine {};
    mine.field = 1;
    Sleep(70);
    kh1coop::DropsFrame(mine);
}
std::uintptr_t __fastcall NewBox(std::uint32_t) {  // instead of loading a box's model
    static int n = 0;
    const std::uintptr_t a = g_exe + kActors + static_cast<std::uintptr_t>(20 + n++ % 40) * kActorSize;
    std::memset(reinterpret_cast<void*>(a), 0, kActorSize);
    At<std::uint32_t>(a + kStatus) = 1;
    return a;
}

// What the settings menu draws, instead of drawing it.
struct Drawn { int look, x, y, w, h; std::string text; };
std::vector<Drawn> g_boxes, g_bars, g_arrows;
std::string g_helpLine;
int g_sounds = 0;
const std::uint8_t* MenuText(int id) { return reinterpret_cast<const std::uint8_t* (*)(int)>(g_exe + kMenuText.at)(id); }
void __fastcall DrawBox(std::uintptr_t, int look, int, int, int x, int y, int w, int, int text) {
    g_boxes.push_back({look, x, y, w, At<std::int32_t>(g_exe + kMenuRowHeight), reinterpret_cast<const char*>(MenuText(text))});
}
void __fastcall DrawBar(std::uintptr_t, int x, int y, int w) { g_bars.push_back({0, x, y, w, 0, ""}); }
void __fastcall DrawArrow(std::uintptr_t, int x, int y, int, int, int which, int, std::uint32_t, std::uint32_t, int) { g_arrows.push_back({which, x, y, 0, 0, ""}); }
void __fastcall DrawHelp(std::uintptr_t, int, int, int, int text) { g_helpLine = reinterpret_cast<const char*>(MenuText(text)); }
void __fastcall MenuSound(int) { ++g_sounds; }
std::uintptr_t Nothing() { return 0; }

int Munny() { return static_cast<int>(g_munny[7]); }
int& Bag(int item) { static int v; return v = g_save[0x499 + item], v; }
bool Open(int chest) { return g_save[0x5CC + (chest >> 2) * 4] >> (chest & 3) & 1; }
}  // namespace

void SettingsMenu() {
    using namespace kh1coop;
    std::puts("-- Enemy HP in the settings menu");
    // Its texts: number n is a code and the letters of n in base 26; ours have to come out in the same look.
    static std::uint16_t starts[0x400];
    static std::uint8_t lines_[0x1000];
    int end = 0;
    for (int id = 1; id <= 0x200; ++id) {
        starts[id - 1] = static_cast<std::uint16_t>(end);
        for (const int c : {0x0A, 1, 0x45 + id / 26, 0x45 + id % 26, 0}) lines_[end++] = static_cast<std::uint8_t>(c);
    }
    At<std::uintptr_t>(g_exe + 0x2E1AC50) = reinterpret_cast<std::uintptr_t>(starts);
    At<std::uintptr_t>(g_exe + 0x2E1AC48) = reinterpret_cast<std::uintptr_t>(lines_);
    static std::int32_t settings[0x20], pad[8];
    static std::uint8_t list[0x118], size[0x160], fakeHelp[0x10];
    At<std::uintptr_t>(g_exe + 0x2E1F4D8) = reinterpret_cast<std::uintptr_t>(settings);
    At<std::uintptr_t>(g_exe + kMenuPad) = reinterpret_cast<std::uintptr_t>(pad);
    At<std::uintptr_t>(g_exe + kConfigIcon) = reinterpret_cast<std::uintptr_t>(size);
    At<std::int16_t>(reinterpret_cast<std::uintptr_t>(size) + 0x150) = At<std::int16_t>(reinterpret_cast<std::uintptr_t>(size) + 0x152) = 16 * 16;
    static const std::uintptr_t helpClass[2] = {0, reinterpret_cast<std::uintptr_t>(&Nothing)};
    At<std::uintptr_t>(g_exe + 0x2E957A0) = reinterpret_cast<std::uintptr_t>(helpClass);
    const auto w = reinterpret_cast<std::uintptr_t>(list);
    At<std::uintptr_t>(g_exe + 0x2E941C0) = w, At<std::int32_t>(w + 0xB8) = 1;       // it has the buttons
    At<std::int16_t>(w + 0xEE) = 142 * 16, At<std::int32_t>(w + 0x104) = 1;
    At<std::int16_t>(w + kListRows) = At<std::int16_t>(w + kListShown) = 8;
    void* unused;
    const auto instead = [&](std::uintptr_t at, void* with) {
        void* const target = reinterpret_cast<void*>(g_exe + at);
        const auto made = MH_CreateHook(target, with, &unused), on = MH_EnableHook(target);
        Expect(made == MH_OK && on == MH_OK, "(the test's own function is in)", static_cast<int>(at));
    };
    Patch(kMenuSound.at, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x45, 0x33, 0xC0, 0x8B, 0xD9, 0x8B});  // shut up above
    instead(kConfigBox.at, reinterpret_cast<void*>(&DrawBox)), instead(kConfigBar.at, reinterpret_cast<void*>(&DrawBar));
    instead(kConfigArrow.at, reinterpret_cast<void*>(&DrawArrow)), instead(kMenuSound.at, reinterpret_cast<void*>(&MenuSound));
    instead(0x2ED2E0, reinterpret_cast<void*>(&DrawHelp)), instead(0x2F0F40, reinterpret_cast<void*>(&Nothing));
    // Which buttons move the cursor, all of them allowed; it glides, a step of time each frame.
    At<std::uint32_t>(g_exe + 0x2E9591C) = 0x10, At<std::uint32_t>(g_exe + 0x2E95920) = 0x40, At<std::uint32_t>(g_exe + 0x2E95924) = ~0u;
    At<float>(g_exe + 0x233FBDC) = 1;
    const auto show = [&](std::int32_t press, std::int32_t hold = 0) {
        g_boxes.clear(), g_bars.clear(), g_arrows.clear(), g_helpLine.clear(), g_sounds = 0;
        pad[2] = press, pad[4] = press | hold, pad[0] = pad[1] = press | hold;
        reinterpret_cast<void (*)(std::uintptr_t)>(g_exe + kConfigScreen.at)(w);
        reinterpret_cast<void (*)(std::uintptr_t)>(g_exe + kConfigHelp.at)(reinterpret_cast<std::uintptr_t>(fakeHelp));
    };
    const auto row = [&] { return At<std::int32_t>(g_exe + kConfigRow); };
    const auto move = [&](std::int32_t press) { show(press); for (int i = 0; i < 20; ++i) show(0); };
    const auto put = [&](int r) { At<std::int16_t>(w + 0xFE) = static_cast<std::int16_t>(r * 16), At<std::int32_t>(g_exe + kConfigRow) = r; };
    const auto own = [&](const char* text, bool plain = false) {
        std::uint8_t t[64];
        GameText(text, t, sizeof(t));
        return (plain ? "" : std::string("\x0A\x01")) + reinterpret_cast<const char*>(t);
    };
    At<std::int32_t>(g_exe + kMenuRowHeight) = 26, At<std::int32_t>(g_exe + kMenuRowGap) = 2;
    put(0), show(0);
    const int theirs = static_cast<int>(g_boxes.size());
    ConfigInit();
    show(0);
    for (const Drawn& d : g_boxes) std::printf("      box look %d at %d,%d %dx%d\n", d.look, d.x, d.y, d.w, d.h);
    Expect(static_cast<int>(g_boxes.size()) == theirs + 4, "a name and three choices more", static_cast<int>(g_boxes.size()));
    bool clear = true;
    for (size_t i = 0; i < g_boxes.size(); ++i) {
        clear &= g_boxes[i].y + g_boxes[i].h <= 300 && g_boxes[i].x + g_boxes[i].w <= 489;
        for (size_t j = 0; j < i; ++j)
            clear &= g_boxes[i].x >= g_boxes[j].x + g_boxes[j].w || g_boxes[j].x >= g_boxes[i].x + g_boxes[i].w ||
                     g_boxes[i].y >= g_boxes[j].y + g_boxes[j].h || g_boxes[j].y >= g_boxes[i].y + g_boxes[i].h;
    }
    Expect(clear, "no box on another, all above the help", 0);
    Expect(At<std::int32_t>(g_exe + kMenuRowHeight) == 26 && At<std::int32_t>(g_exe + kMenuRowGap) == 2, "other menus keep their rows", 0);
    const auto ours = [&](int i) -> const Drawn& { return g_boxes[theirs + i]; };
    Expect(ours(0).text == own("Enemy HP") && ours(1).text == own("Normal") && ours(2).text == own("x2") && ours(3).text == own("x3"), "with our words in the look of theirs", 0);
    Expect(ours(1).look == 8 && ours(2).look == 9 && ours(3).look == 8 && ours(0).look == 0, "x2 is the chosen one", ours(2).look);
    const std::int32_t up = 0x10, right = 0x20, down = 0x40, left = 0x80;
    int steps = 0;
    for (put(0); row() != 7 && steps < 20; ++steps) move(down);
    Expect(steps == 7, "down through the game's rows, one by one", steps);
    move(down);
    std::printf("      down from the last row: %d\n", row());
    Expect(row() == 8 && ours(0).look == 11 && ours(2).look == 7 && g_bars.size() == 5 && g_arrows.size() == 2, "down from the last row: ours, lit up, arrows both ways", row());
    Expect(g_helpLine == own("Enemies have double HP.", true), "its help", 0);
    move(down);
    Expect(row() == 0, "down again: the first", row());
    move(up);
    Expect(row() == 8, "up from there: ours", row());
    std::memset(settings, 0, sizeof(settings)), settings[11] = 1;
    show(right);
    std::printf("      %d sounds, %s, look %d, %d arrows\n", g_sounds, g_kept.c_str(), ours(3).look, static_cast<int>(g_arrows.size()));
    Expect(g_enemyHp == 3 && g_kept == "ENEMY_HP=3" && g_sounds == 1 && ours(3).look == 7 && g_arrows.size() == 1, "right: x3, kept in the ini", g_enemyHp);
    show(0, right);
    Expect(g_enemyHp == 3 && !g_sounds, "right held: stays there", g_enemyHp);
    show(right);
    Expect(g_enemyHp == 1 && ours(1).look == 7 && g_arrows.size() == 1, "right again: Normal", g_enemyHp);
    show(0, left);
    Expect(g_enemyHp == 1 && !g_sounds, "left held: stays there", g_enemyHp);
    show(left);
    Expect(g_enemyHp == 3, "left: x3", g_enemyHp);
    show(left);
    Expect(g_enemyHp == 2, "left: x2", g_enemyHp);
    show(left);
    Expect(g_enemyHp == 1, "left: Normal", g_enemyHp);
    show(right);
    Expect(g_enemyHp == 2, "right: x2", g_enemyHp);
    const auto confirm = At<std::int32_t>(g_exe + kMenuConfirm);
    show(confirm), show(confirm);
    Expect(g_enemyHp == 1 && g_sounds == 1 && row() == 8, "confirm twice: x3, then Normal", g_enemyHp);
    bool same = settings[11] == 1;
    for (int i = 0; i < 0x20; ++i) same &= i == 11 || !settings[i];
    Expect(same, "none of the game's own settings changed", 0);
    At<std::uintptr_t>(g_exe + 0x2E941C0) = 0, show(confirm | right);
    Expect(g_enemyHp == 1, "another window is in front: nothing", g_enemyHp);
    At<std::uintptr_t>(g_exe + 0x2E941C0) = w;
    g_host = false, g_enemyHp = 3, g_kept.clear();
    show(right), show(left), show(confirm);
    Expect(g_enemyHp == 3 && g_kept.empty() && ours(3).look == 7 && g_arrows.empty(), "the friend sees the host's and can't change it", g_enemyHp);
    Expect(g_helpLine == own("Only the host can change this.", true), "and is told so", 0);
    g_host = true, put(4), show(right);
    Expect(settings[5] == 1 && g_enemyHp == 3, "a row of the game's works as ever", settings[5]);
}

void* g_gone = nullptr;
int g_puffs = 0;
void __fastcall Gone(std::uintptr_t a) { g_gone = reinterpret_cast<void*>(a), At<std::uint32_t>(a + kStatus) = 0; }
void __fastcall Puff(std::uintptr_t, int, int, const float*) { ++g_puffs; }

void Pots() {
    using namespace kh1coop;
    std::puts("-- pots");
    const auto handleOf = reinterpret_cast<std::uint32_t (*)(const void*)>(g_exe + kHandleOf.at);
    void* unused;
    for (const auto& [at, with] : {std::pair {kRemove.at, reinterpret_cast<void*>(&Gone)}, std::pair {kPuff.at, reinterpret_cast<void*>(&Puff)}})
        Expect(MH_CreateHook(reinterpret_cast<void*>(g_exe + at), with, &unused) == MH_OK && MH_EnableHook(reinterpret_cast<void*>(g_exe + at)) == MH_OK, "(the test's own function is in)");
    // Row 5: two small munny and a big one, item 5 surely, item 6 never.
    static const std::uint8_t row[kDropRowSize] = {2, 0, 1, 0, 0, 0, 0, 101, 5, 0, 6, 0, 0};
    std::memcpy(reinterpret_cast<void*>(g_exe + kDropRows + 5 * kDropRowSize), row, sizeof(row));
    static std::uint8_t record[0x80], state[0x80], effects[0x10], hit[0x80], first[kDropRowSize];
    std::memcpy(first, reinterpret_cast<void*>(g_exe + kDropRows), sizeof(first));
    At<std::int16_t>(reinterpret_cast<std::uintptr_t>(record) + 0x48) = At<std::int16_t>(reinterpret_cast<std::uintptr_t>(record) + 0x4A) = 5;
    const std::uintptr_t pot = g_exe + kActors + 75 * kActorSize;
    const auto whole = [&](std::uint32_t id) {
        std::memset(reinterpret_cast<void*>(pot), 0, kActorSize), std::memset(state, 0, sizeof(state));
        At<std::uint32_t>(pot + kStatus) = 1, At<std::uint32_t>(pot + kId) = id, At<std::uint32_t>(pot + kCharacter) = handleOf(record);
        At<std::uint32_t>(pot + kHeldBy) = handleOf(state), At<std::uint32_t>(pot + kEffects) = handleOf(effects);
        At<std::array<float, 4>>(pot + kPos) = {104, 0, 203, 1};
        At<std::int32_t>(reinterpret_cast<std::uintptr_t>(state) + 0xC) = 3;  // it takes three
        g_gone = nullptr, g_puffs = 0, g_told.clear(), Sweep(), g_told.clear();
    };
    const auto strike = [&](int damage) {  // the game's own way when one is hit
        At<std::int32_t>(reinterpret_cast<std::uintptr_t>(hit) + 8) = damage;
        reinterpret_cast<void (*)(std::uintptr_t, const void*)>(g_exe + 0x2C4A90)(pot, hit);
    };
    const auto lies = [&] { return OnFloor(0) == 2 && OnFloor(2) == 1 && Boxes(5) == 1 && !Boxes(6); };
    const auto empty = [&] { return !OnFloor(0) && !OnFloor(2) && !Boxes(5) && !Boxes(6); };

    g_peer = true, g_together = false, g_host = true;
    whole(0x50012), strike(1);
    Expect(empty(), "one hit isn't enough");
    strike(2);
    Expect(lies() && g_told.empty(), "alone in the room: as in the game");

    g_together = true;
    whole(0x50012), strike(3);
    Broken b {};
    if (!g_told.empty()) std::memcpy(&b, g_told[0].second.data(), sizeof(b));
    Expect(lies() && g_told.size() == 1 && g_told[0].first == kBroken && b.thing == 0x50012 && b.how == kBreaks && b.drop.orbs[0] == 2 && b.drop.orbs[2] == 1 && b.drop.items[0] == 5 && !b.drop.items[1],
           "we break it: it drops once, the other game hears of it", static_cast<double>(g_told.size()));
    Expect(b.drop.at[0] == 104 && b.drop.at[2] == 203, "where it stood", b.drop.at[0]);
    Expect(!std::memcmp(first, reinterpret_cast<void*>(g_exe + kDropRows), sizeof(first)), "the game's table is as it was");
    g_told.clear();
    int munny = Munny();
    Expect(Take(2) && Munny() == munny + 20, "we take the big one", Munny() - munny);
    Frame();
    TakenList t {};
    if (!g_told.empty()) std::memcpy(&t, g_told[0].second.data(), sizeof(t));
    Expect(g_told.size() == 1 && t.count == 1 && t.taken[0].id == b.drop.id, "told as of this drop");
    // The other game: another room for a moment, so that nothing is known of this pot.
    const auto anew = [&] { At<std::uint32_t>(g_exe + kRoom) = 5, Frame(), At<std::uint32_t>(g_exe + kRoom) = 4, Frame(); };
    anew(), whole(0x50012);
    munny = Munny();
    DropsHeard(kBroken, &b), Frame();
    Expect(lies() && g_gone == reinterpret_cast<void*>(pot) && g_puffs == 1 && g_told.empty(), "theirs breaks: ours goes, the same drop lies here", g_puffs);
    DropsHeard(kTaken, &t), Frame();
    Expect(Munny() == munny + 20 && !OnFloor(2), "they take the big one: ours too, once", Munny() - munny);
    // Hits of ours were on the way.
    At<std::uint32_t>(pot + kStatus) = 1, strike(3);
    Expect(OnFloor(0) == 2 && !OnFloor(2) && Boxes(5) == 1 && g_told.empty(), "we hit it as well: nothing more comes out");
    // Carried.
    anew(), whole(0x50012), At<std::uint32_t>(pot + kCarried) = handleOf(reinterpret_cast<void*>(g_sora));
    DropsHeard(kBroken, &b), Frame();
    Expect(lies() && !g_gone, "in our hands: it stays there");
    // Both in the same moment, seen by each of them.
    for (const bool host : {true, false}) {
        g_host = host, anew(), whole(0x50012), strike(3);
        Broken ours {}, theirs = b;
        if (!g_told.empty()) std::memcpy(&ours, g_told[0].second.data(), sizeof(ours));
        theirs.drop.id = host ? 0x0123 : 0x8123, g_told.clear();
        DropsHeard(kBroken, &theirs), Frame();
        Expect(lies(), host ? "both at once, the host: one drop" : "the friend: one drop", OnFloor(0));
        munny = Munny();
        Take(2), Frame();
        t = {};
        if (!g_told.empty()) std::memcpy(&t, g_told[0].second.data(), sizeof(t));
        Expect(Munny() == munny + 20 && t.taken[0].id == (host ? ours : theirs).drop.id, "taken as one of the host's", t.taken[0].id);
        DropsHeard(kTaken, &t), Frame();
        Expect(Munny() == munny + 20, "and paid once", Munny() - munny);
    }
    // It came back with a room that was left, while the other player stayed.
    g_host = true, anew(), whole(0x50012);
    DropsHeard(kBroken, &b), Frame(), Sweep();
    Broken again = b;
    again.drop.id = 0x0222;
    DropsHeard(kBroken, &again), Frame();
    Expect(lies(), "broken again by somebody who left and came back: another drop");
    again.thing = 0, g_told.clear(), Sweep();
    DropsHeard(kBroken, &again), Frame();
    Expect(empty(), "nonsense is thrown away");

    // A thing without drops (Hercules' barrels): it goes in both all the same, with nothing in it, and isn't told back.
    const auto gone = [&] { reinterpret_cast<void (*)(std::uintptr_t)>(g_exe + kThingGone.at)(pot); };
    anew(), whole(0x90001), gone();
    Broken none {};
    if (!g_told.empty()) std::memcpy(&none, g_told[0].second.data(), sizeof(none));
    Expect(g_told.size() == 1 && none.how == kEmpty && none.thing == 0x90001 && Valid(none), "an empty one breaks: the other game hears of it", static_cast<double>(g_told.size()));
    for (const bool touched : {true, false}) {
        whole(0x90001);
        if (!touched) At<std::uint32_t>(pot + kHeldBy) = 0;
        DropsHeard(kBroken, &none), Frame();
        Expect(g_gone == reinterpret_cast<void*>(pot) && g_puffs == 1 && empty() && g_told.empty(), touched ? "theirs breaks: ours goes" : "also one nobody has touched", g_puffs);
    }
    whole(0x90001), At<std::uint32_t>(pot + kCarried) = handleOf(reinterpret_cast<void*>(g_sora));
    DropsHeard(kBroken, &none), Frame();
    Expect(!g_gone, "in our hands it stays");
    At<std::uint32_t>(pot + kCarried) = 0;
    anew(), whole(0x50012), At<std::uint32_t>(pot + kHeldBy) = 0;
    DropsHeard(kBroken, &b), Frame();
    Expect(lies() && g_gone == reinterpret_cast<void*>(pot), "theirs breaks with a drop, ours untouched: it goes as well");
}

int g_faded = 0;
// A room's script puts out row 5 of Pots(): its own instruction, run by one game or by both.
void FloorScripts() {
    using namespace kh1coop;
    std::puts("-- what the rooms' scripts put on the floor");
    static std::uint32_t thread[0x100];
    const auto run = [&](std::uint32_t at) {
        const int values[4] = {5, 104, 0, 203};  // row, place
        thread[kThreadAt / 4] = at, thread[kThreadTop / 4] = 6;
        std::memcpy(&thread[kThreadStack / 4 + 3], values, sizeof(values));
        return reinterpret_cast<std::uint64_t (*)(void*)>(g_exe + kScriptDrop.at)(thread) == 2 && thread[kThreadTop / 4] == 2;
    };
    const auto sets = [&] { return OnFloor(0) == 2 * OnFloor(2) && Boxes(5) == OnFloor(2) && !Boxes(6) ? OnFloor(2) : -1; };
    const auto anew = [&] { At<std::uint32_t>(g_exe + kRoom) = 5, Frame(), At<std::uint32_t>(g_exe + kRoom) = 4, Frame(), Sweep(), g_told.clear(); };
    Broken b {};
    const auto sent = [&] { return g_told.size() == 1 && g_told[0].first == kBroken && (std::memcpy(&b, g_told[0].second.data(), sizeof(b)), b.how == kOfScript); };

    g_peer = true, g_host = true, g_together = false, anew();
    Expect(run(0x1234) && sets() == 1 && g_told.empty(), "alone in the room: as in the game", sets());
    g_together = true, anew();
    Expect(run(0x1234) && sets() == 1 && sent() && b.drop.at[0] == 104 && b.drop.at[2] == 203, "only our script: it lies here, the other game hears of it", sets());
    const Broken told = b;
    anew(), DropsHeard(kBroken, &told), Frame();
    Expect(sets() == 1 && g_told.empty(), "only theirs: the same lies here", sets());
    Expect(run(0x1234) && sets() == 1 && g_told.empty(), "then ours runs too: nothing more, nobody is told", sets());
    Expect(run(0x1234) && sets() == 2 && sent(), "ours a second time: another one", sets());
    g_told.clear();
    Expect(run(0x1300) && sets() == 3 && sent(), "another instruction: its own", sets());
    for (const bool host : {true, false}) {
        g_host = host, anew(), run(0x1234), sent();
        const Broken ours = b;
        Broken theirs = told;
        theirs.drop.id = host ? 0x0123 : 0x8123, g_told.clear();
        DropsHeard(kBroken, &theirs), Frame();
        Expect(sets() == 1, host ? "both at once, the host: one drop" : "the friend: one drop", sets());
        const int munny = Munny();
        Take(2), Frame();
        TakenList t {};
        if (!g_told.empty()) std::memcpy(&t, g_told[0].second.data(), sizeof(t));
        Expect(Munny() == munny + 20 && t.taken[0].id == (host ? ours : theirs).drop.id, "taken as one of the host's", t.taken[0].id);
        DropsHeard(kTaken, &t), Frame();
        Expect(Munny() == munny + 20, "and paid once", Munny() - munny);
    }
    g_host = true, anew(), DropsHeard(kBroken, &told), Frame(), anew();
    Expect(run(0x1234) && sets() == 1 && sent(), "the room loaded again: from the beginning", sets());
    Sweep(), g_told.clear(), DropsForget(), g_together = false;
}

void __fastcall Faded(std::uintptr_t, float, float) { ++g_faded; }

// Things that put their item straight into the hands of who hits them, or of Sora when he comes near.
void HandedOver() {
    using namespace kh1coop;
    std::puts("-- things that hand over their item");
    const auto handleOf = reinterpret_cast<std::uint32_t (*)(const void*)>(g_exe + kHandleOf.at);
    void* unused;
    void* const fade = reinterpret_cast<void*>(g_exe + kFadeOut.at);
    Expect(MH_CreateHook(fade, reinterpret_cast<void*>(&Faded), &unused) == MH_OK && MH_EnableHook(fade) == MH_OK, "(the test's own function is in)");
    static const std::uint8_t row[kDropRowSize] = {0, 0, 0, 0, 0, 0, 0, 100, 5, 0, 0, 0, 0};
    std::memcpy(reinterpret_cast<void*>(g_exe + kDropRows + 6 * kDropRowSize), row, sizeof(row));
    static std::uint8_t record[0x80];
    const auto r = reinterpret_cast<std::uintptr_t>(record);
    At<float>(r + 0x44) = 50, At<std::int16_t>(r + 0x48) = 6;
    const std::uintptr_t thing = g_exe + kActors + 76 * kActorSize;
    const auto there = [&](float x) {
        std::memset(reinterpret_cast<void*>(thing), 0, kActorSize);
        At<std::uint32_t>(thing + kStatus) = 1, At<std::uint32_t>(thing + kId) = 0x50033, At<std::uint32_t>(thing + kCharacter) = handleOf(record);
        At<std::array<float, 4>>(thing + kPos) = At<std::array<float, 4>>(g_sora + kPos);
        At<float>(thing + kPos) += x;
        g_gone = nullptr, g_faded = 0, g_told.clear();
    };
    const auto anew = [&] { At<std::uint32_t>(g_exe + kRoom) = 5, Frame(), At<std::uint32_t>(g_exe + kRoom) = 4, Frame(); };
    const auto hit = [&] { reinterpret_cast<void (*)(std::uintptr_t, std::uintptr_t)>(g_exe + kHandOver.at)(thing, g_sora); };
    const auto near_ = [&] { reinterpret_cast<void (*)(std::uintptr_t)>(g_exe + kNearThing.at)(thing); };
    for (const bool touched : {false, true}) {
        std::puts(touched ? "   (when Sora comes near)" : "   (when it is hit)");
        const auto give = [&] { touched ? near_() : hit(); };
        g_peer = g_together = g_host = true, anew(), there(0);
        int bag = Bag(5);
        give();
        Broken b {};
        if (!g_told.empty()) std::memcpy(&b, g_told[0].second.data(), sizeof(b));
        Expect(Bag(5) == bag + 1, "ours: one for us", Bag(5) - bag);
        Expect(g_told.size() == 1 && g_told[0].first == kBroken && b.thing == 0x50033 && b.how == (touched ? kIsTaken : kFades) && b.drop.items[0] == 5, "the other game hears that it is gone", static_cast<double>(g_told.size()));
        Frame();
        TakenList t {};
        if (g_told.size() > 1) std::memcpy(&t, g_told[1].second.data(), sizeof(t));
        Expect(g_told.size() == 2 && t.count == 1 && t.taken[0].item == 5 && t.taken[0].id == b.drop.id, "and that its item is theirs too", static_cast<double>(g_told.size()));
        // The other game.
        anew(), there(0), bag = Bag(5);
        DropsHeard(kBroken, &b), DropsHeard(kTaken, &t), Frame();
        Expect(Bag(5) == bag + 1 && (touched ? g_gone == reinterpret_cast<void*>(thing) : g_faded == 1), "theirs: one for us, ours goes", Bag(5) - bag);
        At<std::uint32_t>(thing + kStatus) = 1, give();
        Expect(Bag(5) == bag + 1 && g_told.empty(), "ours, reached before it went: nothing more", Bag(5) - bag);
        for (const bool host : {true, false}) {  // both at once
            g_host = host, anew(), there(0), bag = Bag(5);
            give(), Frame();
            Broken theirs = b;
            TakenList took = t;
            theirs.drop.id = took.taken[0].id = host ? 0x0321 : 0x8321;
            DropsHeard(kBroken, &theirs), DropsHeard(kTaken, &took), Frame();
            Expect(Bag(5) == bag + 1, host ? "both at once, the host: one" : "the friend: one", Bag(5) - bag);
        }
        g_host = true, g_together = false, anew(), there(0), bag = Bag(5);
        give(), Frame();
        Expect(Bag(5) == bag + 1, "apart: as in the game", Bag(5) - bag);
    }
    g_together = true, anew(), there(500);
    const int bag = Bag(5);
    for (int i = 0; i < 100; ++i) near_();
    Expect(Bag(5) == bag && g_told.empty(), "Sora is far away: it stays");
}

std::string g_uploaded;
void __fastcall Uploaded(std::uintptr_t tex) {
    const auto p = At<std::uintptr_t>(tex + kh1coop::game::kTexPicture);
    g_uploaded.assign(reinterpret_cast<const char*>(p), 128);
}
kh1coop::OverPacket g_overSaid {};
void kh1coop::LinkSend(const void* data, int len) {
    std::uint32_t magic;
    std::memcpy(&magic, data, 4);
    if (magic == kStartMagic && len == sizeof(g_said)) std::memcpy(&g_said, data, len);
    if (magic == kOverMagic && len == sizeof(g_overSaid)) std::memcpy(&g_overSaid, data, len);
}
int g_mode = 0, g_overMenus = 0;
void __fastcall OverWindow(int) { using namespace kh1coop::game; ++g_overMenus; At<int>(g_exe + kOverWindow) = 1; At<int>(g_exe + kOverAnswer) = At<int>(g_exe + kOverClosing) = 0; }
int g_newWindows = 0, g_lists = 0, g_newGames = 0;
void __fastcall NewWindow(int) {
    using namespace kh1coop::game;
    ++g_newWindows;
    At<int>(g_exe + kMenuWindow) = 1, At<int>(g_exe + kNewGameYes) = 0, At<int>(g_exe + kNewGameStep) = At<int>(g_exe + kNewGameBefore) = 1;
}
// NEW GAME's pages, as the game's own ones answer a press. The window itself is the game's code.
std::uint8_t g_page[0x200];
std::int32_t g_settings[0x20];
int g_waitsDrawn = 0;
std::uint32_t PagePress() { return At<std::uint32_t>(g_exe + kh1coop::game::kPressed); }
void PageTo(int step) { using namespace kh1coop::game; At<int>(g_exe + kNewGameBefore) = At<int>(g_exe + kNewGameStep), At<int>(g_exe + kNewGameStep) = step; }
std::uintptr_t __fastcall TwoPage(std::uintptr_t page) {
    auto& picked = At<std::int16_t>(page + kh1coop::game::kPagePicked);
    if (PagePress() & 0x50) picked ^= 16;
    if (PagePress() & 0x4000) g_settings[kh1coop::game::kSetVibration / 4] = picked / 16, PageTo(6);
    if (PagePress() & 0x2000) PageTo(2);
    return 0;
}
std::uintptr_t __fastcall DifficultyPage(std::uintptr_t) { return PagePress() & 0x2000 ? PageTo(0), 0 : 0; }
void Behind(std::uintptr_t at, void* with) {  // what comes after a function's first bytes
    std::uint8_t jump[12] = {0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0};
    std::memcpy(jump + 2, &with, 8);
    DWORD old;
    VirtualProtect(reinterpret_cast<void*>(g_exe + at), 12, PAGE_EXECUTE_READWRITE, &old);
    std::memcpy(reinterpret_cast<void*>(g_exe + at), jump, 12);
}
void kh1coop::ScreenDrawLines(const Screen&, const ScreenLines&) { ++g_waitsDrawn; }
void __fastcall LoadList(int) { ++g_lists; At<int>(g_exe + kh1coop::game::kMenuWindow) = 1; }
void __fastcall NextMode(int mode) { g_newGames += mode == 4, g_mode = mode; }

// The title screen's own code, with our row in it. Left out: drawing, sounds, the windows themselves, what a new game clears.
void TitleMenu() {
    using namespace kh1coop;
    std::puts("-- the title screen");
    void* unused;
    const auto instead = [&](std::uintptr_t at, void* with) {
        void* const target = reinterpret_cast<void*>(g_exe + at);
        Expect(MH_CreateHook(target, with, &unused) == MH_OK && MH_EnableHook(target) == MH_OK, "(the test's own function is in)", static_cast<double>(at));
    };
    instead(0x30BBE0, reinterpret_cast<void*>(&NewWindow)), instead(0x2F90B0, reinterpret_cast<void*>(&LoadList));
    instead(0x170C20, reinterpret_cast<void*>(&NextMode));
    for (const std::uintptr_t f : {0x2DB420, 0xD7140, 0x17C490, 0x170C00, 0x171660, 0x177BB0, 0x178F40, 0x17CC70, 0x18D040, 0x17CB10, 0x1B36D0, 0x38C030, 0x38BD80, 0x38B250})
        instead(f, reinterpret_cast<void*>(&Nothing));
    static std::uint16_t swapped[0x20];
    Patch(kCircleConfirms.at, {0x48, 0x83, 0xEC, 0x28, 0xE8, 0x47, 0x44, 0xE3, 0xFF, 0x66, 0x83, 0x78});
    instead(0xFA160, reinterpret_cast<void*>(+[](std::uintptr_t, std::uintptr_t tex) { Uploaded(tex); })), instead(0xFD820, reinterpret_cast<void*>(&Nothing));
    TitleInit();
    Behind(kTwoPage.at + 10, reinterpret_cast<void*>(&TwoPage));
    instead(kWidgetFree.at, reinterpret_cast<void*>(+[](std::uintptr_t) { return 1; }));
    instead(0x2E2E60, reinterpret_cast<void*>(+[](std::uintptr_t) { At<int>(g_exe + kMenuWindow) = 0; }));  // it closes
    for (const std::uintptr_t f : {0x2E5A00, 0x2E5A40}) instead(f, reinterpret_cast<void*>(+[]() -> std::uintptr_t { return 0; }));
    for (const std::uintptr_t f : {0x2F1830, 0x2D9F30, 0x2D9EE0, 0x2FAF40, 0x2FAF70, 0x2F2BA0, 0x2F13E0}) instead(f, reinterpret_cast<void*>(&Nothing));
    Behind(kMenuButton.at + 15, reinterpret_cast<void*>(&Nothing));
    static const auto padObject = [] { return reinterpret_cast<std::uintptr_t>(swapped); };
    instead(0x12AF20, reinterpret_cast<void*>(+[]() -> std::uintptr_t { return padObject(); }));
    std::int32_t* const settings = g_settings;
    At<std::uintptr_t>(g_exe + kSettings) = reinterpret_cast<std::uintptr_t>(settings);
    const auto i32 = [&](std::uintptr_t at) -> std::int32_t& { return At<std::int32_t>(g_exe + at); };
    i32(0x2340744) = 0, i32(0x2EE8F44) = 1, i32(kTitleFade) = 0x80, i32(kAppMode) = kModeTitle, i32(kMenuWindow) = 0, i32(kTheater) = 0;
    using PageFn = std::uintptr_t (*)(std::uintptr_t);
    const auto step = [&](std::uint32_t press) {
        At<std::uint32_t>(g_exe + kPressed) = press;
        if (i32(kMenuWindow) && i32(kTitleState) == kTitleNewGame) {
            const auto page = reinterpret_cast<std::uintptr_t>(g_page);
            const int at = i32(kNewGameStep);
            if (at == 1) DifficultyPage(page);
            if (at == 3) reinterpret_cast<PageFn>(g_exe + kTwoPage.at)(page);
            reinterpret_cast<PageFn>(g_exe + kNewGameWindow.at)(0x1000);
        }
        reinterpret_cast<std::int64_t (*)(std::uintptr_t)>(g_exe + kTitleStep.at)(0);
    };
    const auto menu = [&](int row) {
        for (const auto at : {kTitleRow, kTitleState, kTitleIdle}) i32(at) = at == kTitleRow ? row : at == kTitleState ? kTitleMenu : kTitleIdleFrom;
        i32(kMenuWindow) = 0, g_newWindows = g_lists = g_newGames = 0, step(0);
    };
    const auto says = [&] { Screen s; return TitleScreen(&s) || TitleWaits(&s) ? std::wstring(s.title) + L"|" + s.line : std::wstring(); };
    const std::uint32_t cross = 0x4000, circle = 0x2000, triangle = 0x1000, up = 0x10, down = 0x40;

    // From the first picture to the menu; the pictures' files take three frames each, the look at the saves twenty.
    for (const std::uintptr_t f : {0x38B070, 0x38B160, 0x38AF80, 0x38C490, 0x28BC10, 0x17A970, 0x17AB50, 0x178F80, 0x177BE0, 0x170C10, 0x2CEF00})
        instead(f, reinterpret_cast<void*>(&Nothing));
    i32(kTitleState) = 5, i32(kSaveCheck) = 1;
    int frames = 0, saves = -1, order = 0, last = 5;
    for (int wait = 0; frames < 2000 && i32(kTitleState) != kTitleMenu; ++frames) {
        if (frames == 20) i32(kSaveCheck) = 0;
        const int at = i32(kTitleState);
        if ((at == 4 || at == 9 || at == 0xE) && ++wait == 3) ++i32(kTitleState), wait = 0;
        step(0);
        if (i32(kTitleState) == 0x18) ++i32(kTitleState);
        if (saves < 0 && i32(kTitleState) >= 0x17) saves = frames;
        order += i32(kTitleState) < last, last = i32(kTitleState);
    }
    Expect(i32(kTitleState) == kTitleMenu && frames < 40 && !order, "the logos: gone in a moment, through every one of the game's steps", frames);
    Expect(saves >= 20, "but not before it has looked at the saves", saves);
    Expect(!i32(kAnyPressed) && i32(kTitleIdle) > 0x900 && i32(0x2EE8BF8) == 0x43000000, "the menu stands as after its opening", i32(kTitleIdle));
    step(0), i32(kTitleState) = kTitleOpening, i32(kTitleIdle) = 0xF0, step(0), step(0);
    Expect(i32(kTitleState) == kTitleOpening && i32(kTitleIdle) == 0xEE, "back from a game later: the menu opens as ever", i32(kTitleIdle));

    menu(0);
    Expect(i32(kTheater) == 1 && i32(kTitleLastRow) == 3, "four rows");
    Expect(i32(0x2EE8BBC) == 0xF2 && i32(0x2EE8BC0) == 0x114 && i32(0x2EE8BE4) == 0x136 && i32(0x2EE8BC4) == 0x158, "laid out by the game for four");
    int seen = 0;
    for (int i = 0; i < 4; ++i) seen = seen * 10 + i32(kTitleRow), step(down);
    Expect(seen == 123 && i32(kTitleRow) == 0, "down goes through all of them", seen);
    step(up);
    Expect(i32(kTitleRow) == 3, "up from the first: the last", i32(kTitleRow));

    menu(2), step(cross);
    Expect(CoopOn() && g_coopSaves && g_link && i32(kTitleState) == 0x21 && i32(kTitleRow) == 2, "LOAD (CO-OP): on to the game's list, ours stays lit", i32(kTitleState));
    step(0);
    Expect(g_lists == 1, "the list opens", g_lists);
    i32(kMenuWindow) = 0, i32(0x2E959F0) = 0, step(0);
    Expect(i32(kTitleState) == kTitleMenu && i32(kTitleRow) == 2, "closed again: back on our row", i32(kTitleRow));
    menu(1), step(cross);
    Expect(!CoopOn() && !g_coopSaves && !g_link && i32(kTitleState) == 0x21, "LOAD: the player's own saves, no co-op", i32(kTitleState));
    Expect(g_forgot == 2, "the other player's story and EXP are forgotten", g_forgot);
    {
        i32(kAppMode) = kModeRoom;
        const int had = Bag(5);
        const Bought gift {5, 1, 0};
        DropsHeard(kBought, &gift), Frame();
        Expect(Bag(5) == had + 1, "a gift on its way comes", Bag(5));
        DropsHeard(kBought, &gift), DropsForget(), Frame();
        Expect(Bag(5) == had + 1, "but not into a single player game", Bag(5));
        g_save[0x499 + 5] = static_cast<std::uint8_t>(had);
        i32(kAppMode) = kModeTitle;
    }
    g_said = {}, TitleFrame(1000);
    Expect(!g_said.magic, "nothing is said then");
    g_saves = false, menu(2), step(cross);
    Expect(!CoopOn() && i32(kTitleState) == kTitleMenu && says().find(L"can't be used") != std::wstring::npos, "co-op saves broken: it says so");
    g_saves = true, step(circle), step(0);
    Expect(says().empty(), "and goes away");

    const auto word = [&](int id) { const auto* t = TitleText(id); return t ? t[0] : 0; };
    const auto open = [&] { menu(0), step(cross), step(0), step(0), step(0); };
    open();
    Expect(g_newWindows == 1 && i32(kNewGameStep) == 3 && word(kOnWord) == 0x2B + 'S' - 'A' && word(kOffWord) == 0x2B + 'C' - 'A', "NEW GAME asks first, in the game's own window", i32(kNewGameStep));
    Expect(!word(kNewGameWord), "other words stay", word(kNewGameWord));
    for (int i = 0; i < 10; ++i) step(0);
    Expect(i32(kNewGameStep) == 3 && i32(kTitleState) == kTitleNewGame, "it waits for a press", i32(kNewGameStep));
    step(circle);
    step(0);
    Expect(i32(kTitleState) == kTitleMenu && !g_newGames && !word(kOnWord), "circle: closed, back in the menu", i32(kTitleState));
    open();
    if (*reinterpret_cast<std::int16_t*>(g_page + kPagePicked)) step(up);
    settings[kSetVibration / 4] = 1;  // the game sets it back when the window closes
    step(cross);
    Expect(!CoopOn() && i32(kNewGameStep) == 1 && !word(kOnWord) && settings[kSetVibration / 4] == 1, "Single Player: on to the difficulty; the vibration stays as set", i32(kNewGameStep));
    step(circle);
    Expect(i32(kNewGameStep) == 3 && word(kOnWord), "back from there: our question again", i32(kNewGameStep));
    step(cross), i32(kNewGameStep) = 7, step(0);
    Expect(!CoopOn() && g_newGames == 1 && !g_waitsDrawn, "Single Player starts at its Yes", g_newGames);
    g_saves = false, open();
    if (!*reinterpret_cast<std::int16_t*>(g_page + kPagePicked)) step(up);
    step(cross);
    Expect(!CoopOn() && i32(kNewGameStep) == 3 && word(kVibrationWords) == 0x0E, "co-op saves broken: it says so and asks again", i32(kNewGameStep));
    g_saves = true;

    const auto yes = [&](bool host, int difficulty) {
        g_host = host, open();
        if (!*reinterpret_cast<std::int16_t*>(g_page + kPagePicked)) step(down);
        step(cross);
        settings[kSetDifficulty / 4] = difficulty, i32(kNewGameBefore) = 6, i32(kNewGameStep) = 7;
    };
    std::uint32_t clock = 5000;
    const auto hear = [&](int state, int difficulty) {
        const StartPacket p {kStartMagic, kVersion, static_cast<std::uint8_t>(state), static_cast<std::uint8_t>(difficulty)};
        return TitleHeard(&p, sizeof(p));
    };
    const auto say = [&] { g_said = {}, TitleFrame(clock += 1000); return static_cast<int>(g_said.state); };
    g_age = ~0u, yes(true, 1), step(0), step(0);
    Expect(CoopOn() && g_link && g_coopSaves && !g_newGames && says().find(L"to join (1/2)") != std::wstring::npos && say() == 1, "Co-op: Yes waits for the other player", g_newGames);
    Expect(i32(kMenuWindow) && i32(kNewGameStep) == 7 && g_waitsDrawn >= 2, "in the window, which stays", g_waitsDrawn);
    step(circle);
    Expect(i32(kNewGameStep) == 6 && i32(kMenuWindow) && !g_newGames, "back to \"Proceed?\"", i32(kNewGameStep));
    Expect(says().empty() && say() == 0, "not ready any more", say());
    yes(true, 1), step(0), step(triangle);
    Expect(g_newGames == 1, "or start alone", g_newGames);

    g_age = 20;
    Expect(hear(0, 0), "(their packet)");
    yes(true, 1), step(0);
    Expect(!g_newGames && says().find(L"to be ready (1/2)") != std::wstring::npos, "they are there, not ready");
    hear(1, 0), step(0);
    Expect(!g_newGames && say() == 2, "they are: they have to know of us first", g_said.state);
    step(circle);
    Expect(i32(kNewGameStep) == 7 && i32(kMenuWindow), "no way back now", i32(kNewGameStep));
    const int old = g_forgot;
    hear(2, 0), step(0);
    Expect(!g_newGames && says().find(L"New Game (2/2)") == 0, "both: it says so for a moment", g_newGames);
    Sleep(800), step(0);
    Expect(g_forgot == old + 1, "a new game: what the last one still owed is dropped", g_forgot - old);
    Expect(g_newGames == 1 && settings[kSetDifficulty / 4] == 1, "both: it starts, with the host's own difficulty", g_newGames);
    Expect(say() == 2, "and goes on saying so until it is in the game", g_said.state);
    auto* const abilities = g_save + kAbilities;
    std::memset(abilities, 0, kAbilitiesMost), abilities[0] = 0x81;
    yes(false, 0), hear(2, 2), step(0), Sleep(800), step(0);
    Expect(g_newGames == 1 && settings[kSetDifficulty / 4] == 2 && abilities[1] == 0xC0, "the friend takes the host's Proud, with what it gives", abilities[1]);
    std::memset(abilities, 0, kAbilitiesMost), abilities[0] = 0x81;
    yes(false, 2), hear(3, 1), step(0);
    Expect(g_newGames == 1 && settings[kSetDifficulty / 4] == 1 && !abilities[1] && abilities[0] == 0x81, "or doesn't get it; and the host in the game already isn't waited for", settings[kSetDifficulty / 4]);
    g_age = 3000, TitleFrame(clock += 1000), g_age = 20, yes(true, 1), step(0);
    Expect(!g_newGames, "back after being away: what they said before counts for nothing", g_newGames);
    i32(kAppMode) = kModeRoom;
    Expect(say() == 3 && says().empty(), "in the game", g_said.state);
    StartPacket odd {kStartMagic, kVersion, 9, 0};
    Expect(TitleHeard(&odd, sizeof(odd)) && !TitleHeard(&odd, 7), "nonsense is thrown away");

    std::puts("-- its picture");
    static std::uint8_t tex[kTexSize], theirs[256];
    const auto t = reinterpret_cast<std::uintptr_t>(tex);
    const std::uint32_t head[] = {0x20534444, 124, 0, 128, 2048};
    std::memcpy(theirs, head, sizeof(head));
    for (const char* name : {"UK_title_img140.dds", "UK_title_img17ab30.dds"}) {
        std::strcpy(reinterpret_cast<char*>(tex + kTexName), name);
        At<std::uintptr_t>(t + kTexPicture) = reinterpret_cast<std::uintptr_t>(theirs);
        reinterpret_cast<void (*)(std::uintptr_t)>(g_exe + kUpload.at)(t);
        const bool ours = std::memcmp(g_uploaded.data(), theirs, 128) != 0;
        Expect(ours == (std::strstr(name, "140") != nullptr) && At<std::uintptr_t>(t + kTexPicture) == reinterpret_cast<std::uintptr_t>(theirs), name);
    }
}

// Game Over: the game's own steps, both players in turn. After TitleMenu(), which has the save list and the next mode in hand.
void GameOver() {
    using namespace kh1coop;
    std::puts("-- Game Over");
    void* unused;
    const auto instead = [&](std::uintptr_t at, void* with) {
        void* const target = reinterpret_cast<void*>(g_exe + at);
        Expect(MH_CreateHook(target, with, &unused) == MH_OK && MH_EnableHook(target) == MH_OK, "(the test's own function is in)", static_cast<double>(at));
    };
    instead(0x2F9980, reinterpret_cast<void*>(&OverWindow));
    for (const std::uintptr_t f : {0x1EB670, 0x17A020, 0x177C70, 0x1A7110}) instead(f, reinterpret_cast<void*>(&Nothing));
    OverInit();
    const auto u32 = [&](std::uintptr_t at) -> std::uint32_t& { return At<std::uint32_t>(g_exe + at); };
    const auto run = [&](const Function& f) { return reinterpret_cast<std::uint32_t (*)()>(g_exe + f.at)(); };
    std::uint32_t clock = GetTickCount();
    Pose lying {}, standing {};
    lying.flags = standing.flags = kInRoom, standing.hp = 20;
    const auto frame = [&](const Pose& p) { g_overSaid = {}, OverFrame(p, clock = std::max<std::uint32_t>(clock + 600, GetTickCount())); return static_cast<int>(g_overSaid.state); };
    const auto hear = [&](int state, int loads) {
        const OverPacket p {kOverMagic, kVersion, static_cast<std::uint8_t>(state), static_cast<std::uint8_t>(loads)};
        return OverHeard(&p, sizeof(p));
    };
    const auto says = [&](const char* words) {  // null: the game's own
        std::uint8_t want[64];
        const std::uint8_t* is = OverText(kContinueWord);
        if (!words || !is) return !words && !is;
        return GameText(words, want, sizeof(want)), !std::strcmp(reinterpret_cast<const char*>(is[0] == 0x0C ? is + 2 : is), reinterpret_cast<const char*>(want));
    };
    const auto step = [&] {  // a frame, and the window's closing if it goes on with it
        const std::uint32_t done = run(kOverMenu);
        if (!u32(kOverWindow) || !u32(kOverClosing)) return done;
        u32(kOverWindow) = 0;
        return run(kOverMenu);
    };
    const auto menu = [&](bool host) {  // up, nothing pressed yet
        g_host = host, g_age = 20, u32(kPressed) = 0, frame(standing), hear(3, 0), frame(lying);
        reinterpret_cast<void (*)()>(g_exe + kOverOpen.at)();
        g_mode = g_lists = g_overMenus = 0;
        return run(kOverMenu);
    };
    const auto press = [&](int row) { u32(kOverAnswer) = row, u32(kOverClosing) = 1; return step(); };

    Expect(CoopOn(), "co-op is on");
    Expect(menu(true) == 0 && press(0) == 4 && g_mode == 0xC, "the other one plays on: Continue at once, the game's own", g_mode);
    menu(false);
    Expect(press(1) == 4 && g_lists == 1 && !g_mode, "and the friend may load", g_lists);

    menu(true), hear(0, 0);
    Expect(says("Continue (0/2)") && press(0) == 0 && u32(kOverWindow) && !u32(kOverClosing) && !g_mode && says("Waiting on Riku (1/2)") && frame(lying) == 1, "both down: Continue waits, in the open menu", g_mode);
    u32(kPressed) = 0x2000;
    Expect(step() == 0 && u32(kOverWindow) == 1 && says("Continue (0/2)") && frame(lying) == 0, "Circle: taken back", g_overMenus);
    u32(kPressed) = 0, hear(1, 0);
    Expect(says("Continue (1/2)"), "they have picked it: it says so");
    Expect(press(0) == 0 && frame(lying) == 2, "we as well: they have to know", g_mode);
    u32(kPressed) = 0x2000;
    Expect(step() == 0 && says("Waiting on Riku (1/2)") && frame(lying) == 2, "no way back now", g_overMenus);
    u32(kPressed) = 0, hear(2, 0);
    Expect(step() == 0 && !g_mode && says("Continue (2/2)"), "both have picked it: it says so for a moment", g_mode);
    Sleep(800);
    u32(kOverAnswer) = 1;  // (the row they stand on)
    Expect(step() == 4 && g_mode == 0xC && !g_lists && says(nullptr), "both on again, whatever row is chosen", g_mode);
    Expect(frame(standing) == 3, "which the other game hears", 0);

    menu(true), hear(0, 0), press(0), hear(3, 0);
    Expect(step() == 4 && g_mode == 0xC, "they went on already", g_mode);
    menu(true), hear(0, 0), press(0), g_age = 3000;
    Expect(step() == 4 && g_mode == 0xC, "they are gone: alone", g_mode);

    menu(false), hear(0, 0);
    Expect(press(1) == 0 && !g_lists && u32(kOverWindow) && says("Continue (0/2)"), "both down: the friend can't load", g_lists);
    const int owed = g_forgot;
    hear(0, 1);
    Expect(g_forgot == owed + 1, "the host has loaded: what was owed from before is dropped", g_forgot - owed);
    Expect(run(kOverMenu) == 0 && u32(kOverClosing) == 1 && u32(kOverAnswer) == 1 && !g_lists, "the host has loaded: our open menu closes as by Load", u32(kOverAnswer));
    u32(kOverWindow) = 0;
    Expect(run(kOverMenu) == 4 && g_lists == 1 && !g_mode, "and our list opens", g_lists);
    hear(3, 1), u32(kMenuWindow) = 0, u32(kListLoaded) = 0;
    Expect(run(kOverList) == 4 && g_overMenus == 1 && press(0) == 4 && g_mode == 0xC, "closed without a save: the menu, and free to pick", g_mode);
    menu(false), hear(0, 0), press(0), hear(0, 1);
    Expect(step() == 4 && g_lists == 1 && !g_mode, "a held Continue makes way for it too", g_lists);
    frame(standing), hear(3, 2), menu(false);
    Expect(run(kOverMenu) == 0 && !u32(kOverClosing), "a save loaded while we were playing is nothing to us", u32(kOverClosing));

    menu(true), hear(0, 0);
    Expect(press(1) == 4 && g_lists == 1, "the host's Load opens the list at once", g_lists);
    u32(kMenuWindow) = 0, u32(kListLoaded) = 1;
    const int before = (frame(lying), g_overSaid.loads);
    int forgot = g_forgot, stories = g_storyLoads;
    Expect(run(kOverList) == 4 && g_mode == 0x11 && (frame(lying), g_overSaid.loads) == before + 1, "loaded: the friend's game is told", g_overSaid.loads);
    Expect(g_forgot == forgot + 1 && g_storyLoads == stories + 1, "what was owed from before is dropped, the story starts anew", g_forgot - forgot);
    Expect(!OverLoading(), "a save is in place: the story may go on");
    menu(true), press(1), u32(kMenuWindow) = 1, u32(kListLoaded) = 0;
    run(kOverList);
    Expect(OverLoading(), "the save list is open: the story in memory may be another save's, and isn't sent");
    u32(kMenuWindow) = 0, u32(kListLoaded) = 1, forgot = g_forgot;
    Expect(run(kOverList) == 4 && g_forgot == forgot && g_storyLoads == stories + 2, "loaded while the other one plays on: what they found still comes", g_forgot - forgot);
    u32(kListLoaded) = 0;
    const OverPacket odd {kOverMagic, kVersion, 9, 0};
    Expect(OverHeard(&odd, sizeof(odd)) && !OverHeard(&odd, 7), "nonsense is thrown away");
    g_peer = false, g_age = ~0u, frame(standing);
}

// What the rooms' scripts give: the game's own four instructions on a script's stack. The rewards are main()'s.
void RoomScripts() {
    using namespace kh1coop;
    std::puts("-- what the rooms' scripts give");
    static std::uint32_t thread[0x100];
    const auto run = [&](const Function& f, int a, int b, int count) {
        thread[kThreadTop / 4] = count;  // count values lie on it, a below b
        thread[kThreadStack / 4 + count - 1] = a, thread[kThreadStack / 4 + count] = b;
        return reinterpret_cast<std::uint64_t (*)(void*)>(g_exe + f.at)(thread);
    };
    const auto top = [&] { return static_cast<int>(thread[kThreadTop / 4]); };
    const auto place = [&](int world, int room) { At<int>(g_exe + kWorld) = world, At<int>(g_exe + kRoom) = room; };
    Given told {};
    const auto sent = [&] {
        if (g_told.size() != 1 || g_told[0].first != kSceneGave) return false;
        std::memcpy(&told, g_told[0].second.data(), sizeof(told));
        return true;
    };
    const auto theirs = [&](int world, int room) {  // the one told last, as if they had done it there
        told.place = static_cast<std::uint16_t>(world << 8 | room);
        DropsHeard(kSceneGave, &told), Frame();
    };
    const int world = At<int>(g_exe + kWorld), room = At<int>(g_exe + kRoom);
    place(5, 1), DropsForget(), g_told.clear(), g_peer = true;
    g_save[0x499 + 0xD9] = 0;

    Expect(run(kScriptBag, 0xD9, 1, 7) == 2 && top() == 5 && Bag(0xD9) == 1, "an item: ours", Bag(0xD9));
    Expect(sent() && told.kind == kChestItem && told.what == 0xD9 && told.count == 1 && told.place == 0x0501, "and the other game hears of it", told.what);
    theirs(5, 1);
    Expect(Bag(0xD9) == 1, "theirs crosses ours, a scene together: nothing twice", Bag(0xD9));
    theirs(5, 2);
    Expect(Bag(0xD9) == 2, "they were in another room: we get it as well", Bag(0xD9));
    g_told.clear();
    Expect(run(kScriptBag, 0xD9, -1, 7) == 2 && Bag(0xD9) == 1 && sent() && told.count == -1, "handed over: ours goes", Bag(0xD9));
    theirs(5, 2);
    Expect(Bag(0xD9) == 0, "they handed one over: ours goes too", Bag(0xD9));
    theirs(5, 2);
    Expect(Bag(0xD9) == 0, "none left: none less", Bag(0xD9));

    DropsForget(), g_told.clear();
    told = {0, kChestItem, 0xC, 0xD9, 1}, theirs(5, 1);
    Expect(Bag(0xD9) == 0, "here, and they alone had it: our script may still give it", Bag(0xD9));
    for (int i = 0; i < 48; ++i) Frame();
    Expect(Bag(0xD9) == 1, "it didn't: we get it after 3 s", Bag(0xD9));
    Expect(run(kScriptBag, 0xD9, 1, 7) == 2 && top() == 5 && Bag(0xD9) == 1 && g_told.empty(), "we do the same afterwards: not again, and nobody is told", Bag(0xD9));
    Expect(run(kScriptBag, 0xD9, 1, 7) == 2 && Bag(0xD9) == 2 && g_told.size() == 1, "another one like it is a new one", Bag(0xD9));

    DropsForget(), g_told.clear(), theirs(5, 1);
    Expect(run(kScriptBag, 0xD9, 1, 7) == 2 && Bag(0xD9) == 3 && g_told.empty(), "they were quicker in the scene: ours comes from our script", Bag(0xD9));
    for (int i = 0; i < 48; ++i) Frame();
    Expect(Bag(0xD9) == 3, "and that was all", Bag(0xD9));

    g_told.clear(), g_save[0x44 + 2 * 0x74] = 0;
    Expect(run(kScriptReward, 0, 2, 4) == 2 && top() == 3 && g_save[0x44 + 2 * 0x74] && sent() && told.kind == kChestReward && told.what == 2, "a boss's reward: an ability", told.what);
    g_save[0x44 + 2 * 0x74] = 0, theirs(5, 2);
    Expect(g_save[0x44 + 2 * 0x74] == (0x33 | 0x80), "theirs: the same ability here", g_save[0x44 + 2 * 0x74]);
    g_told.clear();
    int munny = Munny();
    Expect(run(kScriptMunny, 0, 500, 4) == 2 && top() == 3 && Munny() == munny + 500 && sent() && told.kind == kChestMunny && told.count == 500, "munny", Munny() - munny);
    munny = Munny(), theirs(5, 2);
    Expect(Munny() == munny + 500, "theirs: the same here", Munny() - munny);
    g_told.clear(), g_save[0x25] = 1, g_save[0x26] = 0;
    Expect(run(kScriptPockets, 2, 0, 4) == 2 && top() == 3 && !thread[kThreadStack / 4 + 3] && g_save[0x26] == 2 && sent() && told.what == 2 && !told.whose, "into Sora's pocket", g_save[0x26]);
    std::uint8_t* const item = At<std::uint8_t*>(g_exe + 0x28F970 + 2);  // the test's one row for all items
    const std::uint8_t kind = item[2];
    item[2] = 0;  // one for the pockets
    g_save[0x26] = 0, theirs(5, 2);
    Expect(g_save[0x26] == 2, "theirs: into our Sora's", g_save[0x26]);
    item[2] = kind;

    DropsForget(), told = {0, kChestReward, 0, 2, 1}, theirs(5, 2);
    place(5, 2), thread[kThreadStack / 4 + 4] = 77;
    Expect(run(kScriptReward, 0, 2, 4) == 2 && top() == 3, "the same reward in their room, before the story came: only taken off the stack", top());
    g_told.clear(), place(kDive, 0);
    const int bag = Bag(0xD9);
    Expect(run(kScriptBag, 0xD9, 1, 7) == 2 && Bag(0xD9) == bag + 1 && g_told.empty(), "the weapon chosen in the Dive is each player's own", Bag(0xD9));
    place(5, 1), g_peer = false;
    Expect(run(kScriptBag, 0xD9, 1, 7) == 2 && Bag(0xD9) == bag + 2 && g_told.empty(), "alone: the game's own", Bag(0xD9));
    g_peer = true, DropsForget(), told = {0, kChestItem, 0xC, 0xD9, 1}, told.place = 0x0502;
    DropsHeard(kSceneGave, &told), DropsForget(), Frame();
    Expect(Bag(0xD9) == bag + 2, "co-op switched off: forgotten", Bag(0xD9));
    told.what = 0;
    DropsHeard(kSceneGave, &told), Frame();
    Expect(Bag(0xD9) == bag + 2, "nonsense is thrown away");
    g_told.clear(), DropsForget(), place(world, room);
}

// The game's own save block and its copy of it: what the other player finds outlives a Continue.
void AfterContinue() {
    using namespace kh1coop;
    std::puts("-- Continue after a Game Over");
    const auto live = reinterpret_cast<std::uint8_t*>(g_exe + kSaved), copy = reinterpret_cast<std::uint8_t*>(g_exe + kSavedCopy);
    const auto characters = At<std::uintptr_t>(g_exe + kCharacters), money = At<std::uintptr_t>(g_exe + kMoney);
    const int world = At<int>(g_exe + kWorld), room = At<int>(g_exe + kRoom);
    static std::uint8_t wasLive[kSavedSize], wasCopy[kSavedSize];
    std::memcpy(wasLive, live, kSavedSize), std::memcpy(wasCopy, copy, kSavedSize);
    At<std::uintptr_t>(g_exe + kCharacters) = g_exe + kSaved, At<std::uintptr_t>(g_exe + kMoney) = g_exe + 0x2DFF760;
    const auto game = [](const Function& f) { reinterpret_cast<void (*)()>(g_exe + f.at)(); };
    std::memset(live, 0, kSavedSize), std::memset(copy, 0xEE, kSavedSize);
    const int copied = g_copied, continued = g_continued;
    game(kCopyMake);  // a room is entered
    Expect(!copy[0] && !copy[kSavedSize - 1] && g_copied == copied + 1, "the game copies the save, and the EXP count hears of it", g_copied - copied);
    const auto give = [](int item) { reinterpret_cast<int (*)(int, int)>(g_exe + kGiveItem.at)(item, 0xC); };
    give(7);  // ours, in this room
    ChestOpened c {3, kChestItem, 5};
    DropsHeard(kChestNews, &c), Frame();
    c = {9, kChestMunny, 100}, DropsHeard(kChestNews, &c), Frame();
    Given g {0x0502, kChestReward, 0, 2, 1};
    DropsHeard(kSceneGave, &g), Frame();
    Bought b {6, 2, 0};
    DropsHeard(kBought, &b), Frame();
    const auto bag = [&](int item) { return static_cast<int>(live[kBag + item]); };
    const auto munny = [&] { return At<int>(g_exe + 0x2DFF760 + 0x1C); };
    const bool peer = g_peer;
    TakenList took {1, {{0, 8, 0}}};
    g_peer = false, DropsHeard(kTaken, &took), Frame();  // picked up in another room
    At<int>(g_exe + kWorld) = At<int>(g_exe + kRoom) = 0, took.taken[0].item = 9;
    g_peer = true, DropsHeard(kTaken, &took), Frame();   // the stand-in's place: here
    g_peer = peer;
    Expect(bag(5) == 1 && bag(6) == 2 && bag(7) == 1 && bag(8) == 1 && bag(9) == 1 && munny() == 100, "found, bought, given, picked up: all here", munny());
    Given fresh {0x0502, kChestReward, 0, 2, 1, 1};
    DropsHeard(kSceneGave, &fresh), Frame();
    Expect(munny() == 100 && std::count(live + 0x44 + 2 * 0x74, live + 0x74 + 2 * 0x74, static_cast<std::uint8_t>(0x33 | 0x80)) == 1, "given to them again after their Continue: we have had it");
    g_peer = true, took.taken[0].item = 10, DropsHeard(kTaken, &took);  // here, while we lie in the Game Over menu
    game(kCopyBack);
    Frame(), g_peer = peer;
    Expect(!bag(10), "picked up here while we lay in the Game Over menu: gone as well", bag(10));
    Expect(g_continued == continued + 1 && !std::memcmp(live, copy, kSavedSize), "Continue puts the copy back, and the EXP count hears of it", g_continued - continued);
    Expect(bag(8) == 1 && !bag(9), "picked up elsewhere: still ours; in this room, which starts again: gone", bag(9));
    Expect(!bag(7), "Continue: what we found ourselves is gone, as in the game", bag(7));
    Expect(bag(5) == 1 && bag(6) == 2 && munny() == 100 && live[0x44 + 2 * 0x74] == (0x33 | 0x80), "what came from the other player isn't", bag(5));
    Expect(reinterpret_cast<int (*)(int)>(g_exe + kChestIsOpen.at)(3) && !reinterpret_cast<int (*)(int)>(g_exe + kChestIsOpen.at)(4), "and their chest is still open", live[0x5CC]);
    std::memcpy(live, wasLive, kSavedSize), std::memcpy(copy, wasCopy, kSavedSize);
    At<std::uintptr_t>(g_exe + kCharacters) = characters, At<std::uintptr_t>(g_exe + kMoney) = money;
    At<int>(g_exe + kWorld) = world, At<int>(g_exe + kRoom) = room;
    g_told.clear(), DropsForget();
}

int main(int argc, char** argv) {
    using namespace kh1coop;
    if (argc < 2) return std::puts("kh1_drops_game <exe>"), 2;
    setvbuf(stdout, nullptr, _IONBF, 0);
    const HMODULE exe = LoadLibraryExA(argv[1], nullptr, DONT_RESOLVE_DLL_REFERENCES);
    g_exe = reinterpret_cast<std::uintptr_t>(exe);
    if (!exe) return std::printf("can't map the exe: %lu\n", GetLastError()), 2;
    DWORD old;
    VirtualProtect(exe, 0x1000, PAGE_READWRITE, &old);
    const auto* nt = &At<IMAGE_NT_HEADERS>(g_exe + At<IMAGE_DOS_HEADER>(g_exe).e_lfanew);
    const auto* s = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i)
        VirtualProtect(reinterpret_cast<void*>(g_exe + s[i].VirtualAddress), s[i].Misc.VirtualSize, PAGE_EXECUTE_READWRITE, &old);
    ResolveImports();
    AddVectoredExceptionHandler(1, Fault);
    MH_Initialize();
    DropsInit(), ShopInit();
    // Only now, or the check of the first bytes would see it. Out: joints (the actor's own place), sound, box models, a room's
    // events, motions, menus' sums.
    Patch(kHandsAt.at, {0x0F, 0x10, 0x41, 0x10, 0x41, 0x0F, 0x11, 0x01, 0xC3});
    for (const std::uintptr_t f : {std::uintptr_t {kPickupSound.at}, std::uintptr_t {0x2B1960}, std::uintptr_t {0x28C660}, std::uintptr_t {0x29F980},
                                   std::uintptr_t {0x1764E0}, std::uintptr_t {0x18A9C0}, std::uintptr_t {0x284670}, std::uintptr_t {0x171C40}, std::uintptr_t {0x174810}, std::uintptr_t {0x17A040}}) Patch(f, {0xC3});
    std::uint8_t jump[12] = {0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0};
    const auto box = reinterpret_cast<std::uintptr_t>(&NewBox);
    std::memcpy(jump + 2, &box, 8);
    std::memcpy(reinterpret_cast<void*>(g_exe + 0x290D60), jump, sizeof(jump));
    static std::uint8_t row[20] = {0, 0, 1, 0, 0, 0, 0, 0, 50};  // of any item: one for the bag
    PatchReturn(0x28F970, row);
    FlushInstructionCache(GetCurrentProcess(), nullptr, 0);

    reinterpret_cast<void (*)(std::uintptr_t, std::uintptr_t, std::uint32_t, std::uint32_t)>(g_exe + 0x28A890)(g_exe + 0x2867380, g_exe + 0x28673A0, 0x18, 0x100);
    reinterpret_cast<void (*)()>(g_exe + 0x28D9B0)();
    for (int i = 0; i < 64; ++i) At<std::uint64_t>(g_exe + 0x2EE3980 + 8 * i) = ~0ull;
    At<std::uintptr_t>(g_exe + 0x2868BA0) = reinterpret_cast<std::uintptr_t>(g_save);
    At<std::uintptr_t>(g_exe + 0x2E1F4D8) = reinterpret_cast<std::uintptr_t>(g_munny);
    At<std::uint32_t>(g_exe + 0x283B200) = 1;  // the munny counter is up already: no drawing
    At<float>(g_exe + 0x233FBDC) = At<float>(g_exe + kOrbRate) = At<float>(g_exe + kItemRate) = 1.0f;
    At<std::uint32_t>(g_exe + kWorld) = 3, At<std::uint32_t>(g_exe + kRoom) = 4;
    const auto handleOf = reinterpret_cast<std::uint32_t (*)(const void*)>(g_exe + kHandleOf.at);
    static std::uint8_t soraRecord[0x80], chestRecord[0x80];
    g_sora = g_exe + kActors;
    At<std::uint32_t>(g_sora) = 0x8000, At<std::uint32_t>(g_sora + kStatus) = 1;
    for (const int at : {kPos, kDrawPos}) At<std::array<float, 4>>(g_sora + at) = {100, 0, 200, 1};
    At<std::uint32_t>(g_sora + kCharacter) = handleOf(soraRecord);
    At<std::uintptr_t>(g_exe + kSoraActor) = g_sora;
    static std::uint8_t sparkle[0x200];
    At<std::uint32_t>(g_sora + 0x148) = handleOf(sparkle);
    At<std::uint32_t>(g_exe + 0x2867364) = 1 << 20;  // the game is showing none

    struct List { int orbs[7]; struct { float chance; int item; } items[3]; };
    alignas(16) const float at[4] = {100, 0, 200, 1};
    const auto drop = [&](const List& l) { reinterpret_cast<void (*)(const void*, const float*, std::uint32_t)>(g_exe + kDropFromList.at)(&l, at, 0); };
    const List list {{3, 1, 0, 2, 0, 1, 0}, {{2.0f, 5}, {0.0f, 6}, {2.0f, 7}}};

    std::puts("-- alone");
    Sweep(), drop(list);
    Expect(OnFloor(0) == 3 && OnFloor(1) == 1 && OnFloor(3) == 2 && OnFloor(5) == 1 && Boxes(5) == 1 && !Boxes(6) && Boxes(7) == 1, "the game's own drop is as it was");
    const bool orb = Take(1), item5 = TakeBox(5);
    Expect(orb && Munny() == 5, "taking munny too", Munny());
    Expect(item5 && Bag(5) == 1, "and an item", Bag(5));
    Frame();
    Expect(g_told.empty(), "nobody is told");

    std::puts("-- our game runs the enemies");
    g_peer = g_together = g_runs = true;
    At<float>(g_exe + kOrbRate) = 2.0f;  // an ability of the party
    Sweep(), drop(list);
    At<float>(g_exe + kOrbRate) = 1.0f;
    Expect(OnFloor(0) == 6 && OnFloor(1) == 2 && OnFloor(3) == 4 && OnFloor(5) == 2 && Boxes(5) == 1 && !Boxes(6) && Boxes(7) == 1, "rolled once, with the party's luck");
    Expect(g_told.size() == 1 && g_told[0].first == kDropped, "the other player's game hears of it", static_cast<double>(g_told.size()));
    if (g_told.empty()) return std::puts("FAILED"), 1;
    const auto told = g_told[0].second;
    int munny = Munny();
    Expect(Take(1) && Take(0) && Take(5) && TakeBox(7) && Munny() == munny + 6 && Bag(7) == 1, "we take 6 munny, an MP orb and an item", Munny());
    g_told.clear(), Frame();
    TakenList taken {};
    if (!g_told.empty()) std::memcpy(&taken, g_told[0].second.data(), sizeof(taken));
    Expect(g_told.size() == 1 && g_told[0].first == kTaken && taken.count == 3, "told in one message, without the MP orb", taken.count);
    Expect(taken.taken[0].id && taken.taken[0].id == taken.taken[2].id && taken.taken[2].item == 7, "of the right drop");

    std::puts("-- the other game");
    g_runs = false;
    Sweep(), g_told.clear(), drop(list);
    Expect(!OnFloor(0) && !Boxes(5) && g_told.empty(), "its own copy of the enemy drops nothing");
    DropsHeard(kDropped, told.data()), Frame();
    Expect(OnFloor(0) == 6 && OnFloor(1) == 2 && OnFloor(3) == 4 && OnFloor(5) == 2 && Boxes(5) == 1 && !Boxes(6) && Boxes(7) == 1, "the very same lies here");
    munny = Munny();
    const int bag = Bag(7);
    DropsHeard(kTaken, &taken), Frame();
    Expect(Munny() == munny + 6 && Bag(7) == bag + 1, "what they took is ours too", Munny() - munny);
    Expect(OnFloor(0) == 5 && OnFloor(1) == 1 && !Boxes(7) && Boxes(5) == 1 && Flying() == 2, "and flies to us off our floor", Flying());
    Expect(At<int>(g_exe + 0x283B204) >= 6, "the munny counter shows it", At<int>(g_exe + 0x283B204));
    Expect(g_told.empty(), "it isn't sent back");
    // The last 5-munny orb, by both at the same moment.
    munny = Munny();
    Expect(Take(1) && Munny() == munny + 5, "we take the last big one");
    TakenList same {1, {{taken.taken[0].id, 0, 1}}};
    DropsHeard(kTaken, &same), Frame();
    Expect(Munny() == munny + 5, "they took it as well: paid once", Munny() - munny);
    // Theirs came up a moment before ours: it goes all the same, or it would be there to be taken twice.
    const auto small = [&](int from, int to) { for (int i = 0; i < kOrbCount; ++i) if (At<std::uint16_t>(Orb(i) + 0x18) && !At<std::uint16_t>(Orb(i) + kOrbType) && At<std::uint8_t>(Orb(i) + kOrbState) == from) At<std::uint8_t>(Orb(i) + kOrbState) = static_cast<std::uint8_t>(to); };
    small(0, 5), munny = Munny();
    TakenList early {1, {{taken.taken[0].id, 0, 0}}};
    DropsHeard(kTaken, &early), Frame(), small(5, 0);
    Expect(Munny() == munny + 1 && OnFloor(0) == 4, "one they took before ours was up is gone from here", OnFloor(0));
    // From another room.
    Sweep();
    Drop elsewhere;
    std::memcpy(&elsewhere, told.data(), sizeof(elsewhere));
    elsewhere.id = 0x8100, elsewhere.place ^= 1;
    DropsHeard(kDropped, &elsewhere), Frame();
    Expect(!OnFloor(0) && !Boxes(5), "a drop in another room doesn't lie here");

    std::puts("-- chests");
    const std::uint32_t item = 3;  // chest 3 holds item 3
    At<std::int16_t>(reinterpret_cast<std::uintptr_t>(chestRecord) + kRecDrops) = 3;
    At<std::int8_t>(reinterpret_cast<std::uintptr_t>(chestRecord) + kRecKind) = kKindChest;
    const std::uintptr_t chest = g_exe + kActors + 70 * kActorSize;
    At<std::uint32_t>(chest + kStatus) = 1, At<std::uint32_t>(chest + kCharacter) = handleOf(chestRecord);
    const auto open = [&] { reinterpret_cast<void (*)(std::uintptr_t, std::uintptr_t)>(g_exe + kOpenChest.at)(g_sora, chest); };
    g_told.clear();
    g_save[0x499 + item] = 99, open();
    Expect(!Open(3) && g_told.empty(), "no room for it: it stays shut, nobody is told");
    g_save[0x499 + item] = 0, open();
    ChestOpened c {};
    if (!g_told.empty()) std::memcpy(&c, g_told[0].second.data(), sizeof(c));
    Expect(Open(3) && Bag(item) == 1 && g_told.size() == 1 && c.chest == 3 && c.kind == kChestItem && c.what == item, "opened, and told", c.what);
    DropsHeard(kChestNews, &c), Frame();
    Expect(Bag(item) == 1, "ours is open already: nothing twice", Bag(item));
    g_save[0x5CC] = 0, g_save[0x499 + item] = 99;
    DropsHeard(kChestNews, &c), Frame();
    Expect(!Open(3) && !(At<std::uint32_t>(chest) & 0x18), "the other player has no room: theirs stays shut and stands there");
    g_save[0x499 + item] = 0;
    DropsHeard(kChestNews, &c), Frame();
    Expect(Open(3) && Bag(item) == 1 && (At<std::uint32_t>(chest) & 0x18) == 0x18, "with room: the item, and the chest goes away", Bag(item));
    munny = Munny();
    c = {9, kChestMunny, 100};
    DropsHeard(kChestNews, &c), Frame();
    Expect(Open(9) && Munny() == munny + 100, "one with munny", Munny() - munny);
    static std::uint16_t rewards[8] = {0, 0, 0x3301 | 2 << 4, 0x0900 | 0xC << 4};
    At<std::uintptr_t>(g_exe + kRewards) = reinterpret_cast<std::uintptr_t>(rewards);
    c = {10, kChestReward, 2};
    DropsHeard(kChestNews, &c), Frame();
    Expect(Open(10) && g_save[0x44 + 2 * 0x74] == (0x33 | 0x80), "one with an ability", g_save[0x44 + 2 * 0x74]);

    RoomScripts();

    std::puts("-- the shop");
    // Its texts, as a letter or two with a control code before them; the names stand at 0x23DE540: Sora, Donald, Goofy, Stock, Cancel.
    static const std::uint8_t texts[6][5] = {{0x0A, 1, 0x3D, 0}, {0x0A, 1, 0x2E, 0}, {0x0A, 1, 0x31, 0}, {0x0A, 1, 0x3E, 0x3E, 0}, {0x0A, 1, 0x2D, 0}, {0x0A, 1, 0x2C, 0}};
    for (int i = 0; i < 6; ++i) At<std::uintptr_t>(g_exe + 0x23DE540 + 8 * i) = reinterpret_cast<std::uintptr_t>(texts[i]);
    At<std::uint32_t>(g_exe + 0x2E941D4) = 3;  // three in the party
    for (int i = 0; i < 3; ++i) g_save[0x48E + i] = static_cast<std::uint8_t>(i);
    At<std::uintptr_t>(g_exe + 0x2D37288) = At<std::uintptr_t>(g_exe + 0x2D37290) = g_sora;  // Donald and Goofy are here
    static const std::int32_t goods[2] = {0x20, 5};
    At<std::uintptr_t>(g_exe + kShopItems) = reinterpret_cast<std::uintptr_t>(goods);
    const auto ask = [&](int which, int quantity) {
        At<std::int32_t>(g_exe + kShopRow) = which, At<std::int32_t>(g_exe + 0x23DE818) = goods[which], At<std::int32_t>(g_exe + 0x2E992E0) = quantity;
        std::memset(reinterpret_cast<void*>(g_exe + 0x23DE610), 0, 0x200);
        reinterpret_cast<void (*)()>(g_exe + 0x1C9C60)();
        return At<std::int32_t>(g_exe + kShopChoices);
    };
    const auto choose = [&](int line) { At<std::int32_t>(g_exe + kShopChosen) = line, reinterpret_cast<void (*)()>(g_exe + kShopChosenFor.at)(); };
    std::uint8_t sora[8];
    GameText("Sora", sora, sizeof(sora));  // nobody's pose here says Sora
    const auto shows = [&] {
        const std::string all(reinterpret_cast<const char*>(g_exe + 0x23DE610), 0x200);
        return all.find(reinterpret_cast<const char*>(sora)) != all.npos;
    };
    g_told.clear(), g_munny[7] = 1000, g_peer = false, g_save[0x499 + 5] = 2;
    int lines = ask(1, 1);
    Expect(lines == 5 && !shows(), "alone: the game's own list", lines);
    choose(4);
    Expect(Munny() == 950 && Bag(5) == 3 && g_told.empty(), "for Stock, as ever", Bag(5));
    g_peer = true, lines = ask(1, 1);
    Expect(lines == 6 && shows(), "with the other player: a line more, with a name", lines);
    choose(4);
    Expect(Munny() == 900 && Bag(5) == 4 && g_told.empty(), "for Stock: still ours", Bag(5));
    ask(1, 3), choose(5);
    Bought b {};
    if (!g_told.empty()) std::memcpy(&b, g_told[0].second.data(), sizeof(b));
    Expect(Munny() == 750 && Bag(5) == 4 && g_told.size() == 1 && g_told[0].first == kBought && b.item == 5 && b.count == 3, "three for them: we pay, our bag is as it was", Munny());
    ask(1, 1), choose(6);
    Expect(Munny() == 750 && g_told.size() == 1, "Cancel", Munny());
    lines = ask(0, 1);
    Expect(lines == 3, "a weapon: Stock, them, Cancel", lines);
    g_save[0x499 + 0x20] = 99, choose(2);
    Expect(Munny() == 700 && g_told.size() == 2 && Bag(0x20) == 99, "we have 99 of it: theirs all the same", Munny());
    g_munny[7] = 10, ask(0, 1), choose(2);
    Expect(Munny() == 10 && g_told.size() == 2 && Bag(0x20) == 99, "not enough munny: nothing", Munny());
    g_told.clear(), g_save[0x499 + 5] = 97;
    DropsHeard(kBought, &b), Frame();
    if (!g_told.empty()) std::memcpy(&b, g_told[0].second.data(), sizeof(b));
    Expect(Bag(5) == 99 && g_told.size() == 1 && b.count == 1 && b.back, "a gift of three with room for two: one goes back", Bag(5));
    g_told.clear(), g_save[0x499 + 5] = 0;
    DropsHeard(kBought, &b), Frame();
    Expect(Bag(5) == 1 && g_told.empty() && Munny() == 10, "the buyer keeps that one", Bag(5));

    Pots();
    FloorScripts();
    HandedOver();
    SettingsMenu();
    TitleMenu();
    GameOver();
    AfterContinue();

    std::puts(g_bad ? "FAILED" : "PASS");
    std::fflush(stdout);
    TerminateProcess(GetCurrentProcess(), g_bad ? 1 : 0);
}
