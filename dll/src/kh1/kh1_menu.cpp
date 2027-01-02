// The other player in the main menu, second only to the party (KH2: menu_sora, status_peer): a box with their HP and MP, their
// figure over it, and a row on the Status screen with all of its pages. Read only.
//
// The menu makes everything from the party's list and each one's sheet. So for as long as one of its functions runs, the list is
// one longer: a character who isn't in the party, who has the other player's sheet, numbers and name. Nothing of it is there when
// the function is done, so no other screen, no save and no fight ever sees it.
// The figures are four places, of which the game fills three; the fourth is freed with the others. Ours has Sora's model,
// and Riku's or Kairi's body is drawn on it (kh1_partner.cpp).
#include <windows.h>

#include <cstring>

#include "kh1.hpp"
#include "kh1_sheet.hpp"

namespace kh1coop {
namespace {

using namespace game;
using WindowFn = void(__fastcall*)(std::uintptr_t);

constexpr std::uint32_t kEveryMs = 1000;
constexpr int kNumbers = 0x100;

WindowFn g_boxes = nullptr, g_statusOpen = nullptr, g_statusList = nullptr, g_statusHelp = nullptr, g_statusPage = nullptr;
void(__fastcall* g_open)() = nullptr;
SheetPacket g_theirs {};
bool g_have = false, g_shown = false, g_listed = false;  // shown: in the menu that is open; listed: on its Status screen
int g_figure = -1;
std::uint8_t g_numbers[kNumbers] = {};
bool g_worked = false;

std::uintptr_t Sheets() { return Read<std::uintptr_t>(Exe() + kCharacters); }

// Their numbers, worked out by the game as if they were our Sora.
void WorkOut() {
    const std::uintptr_t sheets = Sheets();
    if (g_worked || !sheets) return;
    std::uint8_t ours[kSheetSize];
    std::memcpy(ours, reinterpret_cast<const void*>(sheets), kSheetSize);
    const auto path = Read<std::uint8_t>(sheets + kPath);
    std::memcpy(reinterpret_cast<void*>(sheets), g_theirs.sheet, kSheetSize);
    Write(sheets + kPath, g_theirs.path);
    Call<void(__fastcall*)(int, void*)>(kWorkOut)(0, g_numbers);
    std::memcpy(reinterpret_cast<void*>(sheets), ours, kSheetSize);
    Write(sheets + kPath, path);
    g_worked = true;
}

// Donald and Goofy are the host's: for as long as a function of the menu runs, the friend's have the host's sheets and numbers. Shown only.
struct Mate {
    std::uint8_t sheet[kSheetSize], numbers[kNumbers];
    bool have, worked;
} g_mates[kSheetWho] = {};

class LentMates {
public:
    LentMates() {
        sheets_ = LinkHost() || !LinkNewest() ? 0 : Sheets();
        for (int i = 1; sheets_ && i < kPartySize; ++i) {
            const int who = Read<std::uint8_t>(sheets_ + kParty + i);
            if (who < 1 || who >= kSheetWho || !g_mates[who].have || Kept_(who)) continue;
            Mate& m = g_mates[who];
            Was& w = was_[n_++];
            w.who = who;
            const std::uintptr_t sheet = sheets_ + who * kSheetSize, numbers = Exe() + kMenuNumbers + who * kNumbers;
            std::memcpy(w.sheet, reinterpret_cast<const void*>(sheet), kSheetSize);
            std::memcpy(w.numbers, reinterpret_cast<const void*>(numbers), kNumbers);
            std::memcpy(reinterpret_cast<void*>(sheet), m.sheet, kSheetSize);
            if (!m.worked) Call<void(__fastcall*)(int, void*)>(kWorkOut)(who, m.numbers), m.worked = true;
            std::memcpy(reinterpret_cast<void*>(numbers), m.numbers, kNumbers);
            Write(numbers + kNumSaved, sheet + 4);
        }
    }
    ~LentMates() {
        while (n_--) {
            const Was& w = was_[n_];
            std::memcpy(reinterpret_cast<void*>(sheets_ + w.who * kSheetSize), w.sheet, kSheetSize);
            std::memcpy(reinterpret_cast<void*>(Exe() + kMenuNumbers + w.who * kNumbers), w.numbers, kNumbers);
        }
    }
    LentMates(const LentMates&) = delete;
    LentMates& operator=(const LentMates&) = delete;

private:
    struct Was { int who; std::uint8_t sheet[kSheetSize], numbers[kNumbers]; } was_[kPartySize];
    bool Kept_(int who) const {
        for (int i = 0; i < n_; ++i)
            if (was_[i].who == who) return true;
        return false;
    }
    std::uintptr_t sheets_ = 0;
    int n_ = 0;
};

class Lent {
public:
    explicit Lent(bool boxes) {
        const std::uintptr_t exe = Exe();
        sheets_ = Sheets();
        count_ = Read<std::int32_t>(exe + kMenuParty);
        if (!sheets_ || count_ < 1 || count_ > kPartySize) return;
        const std::uintptr_t party = sheets_ + kParty;
        who_ = WhoToLend(reinterpret_cast<const std::uint8_t*>(party), count_);
        if (!who_) return;
        WorkOut();
        const std::uintptr_t numbers = exe + kMenuNumbers + who_ * kNumbers;
        Keep(0, party + PlaceFor(count_, boxes), 1);
        Keep(1, sheets_ + who_ * kSheetSize, kSheetSize);
        Keep(2, numbers, kNumbers);
        Write(party + PlaceFor(count_, boxes), static_cast<std::uint8_t>(who_));
        std::memcpy(reinterpret_cast<void*>(sheets_ + who_ * kSheetSize), g_theirs.sheet, kSheetSize);
        std::memcpy(reinterpret_cast<void*>(numbers), g_numbers, kNumbers);
        Write(numbers + kNumSaved, sheets_ + who_ * kSheetSize + 4);
        if (const Pose* p = LinkNewest()) {
            hp_[0] = p->hp, hp_[1] = p->maxHp, hp_[2] = p->mp, hp_[3] = p->maxMp;
            std::memcpy(reinterpret_cast<void*>(numbers + kNumHp), hp_, sizeof(hp_));
        }
        Name(exe);
        Write<std::int32_t>(exe + kMenuParty, PlaceFor(count_, boxes) + 1);
        on_ = true;
    }
    ~Lent() {
        if (!on_) return;
        Write(Exe() + kMenuParty, count_);
        for (Kept& k : kept_)
            if (k.at) std::memcpy(reinterpret_cast<void*>(k.at), k.was, k.size);
    }
    Lent(const Lent&) = delete;
    Lent& operator=(const Lent&) = delete;
    bool On() const { return on_; }
    int Count() const { return count_; }

private:
    struct Kept {
        std::uintptr_t at = 0;
        std::size_t size = 0;
        std::uint8_t was[0x100];
    };
    void Keep(int i, std::uintptr_t at, std::size_t size) {
        kept_[i].at = at, kept_[i].size = size;
        std::memcpy(kept_[i].was, reinterpret_cast<const void*>(at), size);
    }
    // Everybody has a word of the menus for a name; ours goes behind the last of the letters (and behind OwnLabel's).
    void Name(std::uintptr_t exe) {
        static constexpr const char* kNames[] = {"Sora", "Riku", "Kairi"};
        const std::uintptr_t numbers = Read<std::uintptr_t>(exe + kMenuWordsAt), letters = Read<std::uintptr_t>(exe + kWordLetters);
        const std::uintptr_t file = exe + kMenuWords, end = exe + kMenuWordsEnd;
        if (numbers <= file || numbers >= end || letters <= file || letters >= end) return;
        const std::uint32_t offset = Read<std::uint32_t>(file + 0x1C) + 16;
        const Pose* p = LinkNewest();
        if (offset > 0xFFFF || letters + offset + 16 > end) return;
        if (p) character_ = p->character;
        GameText(kNames[character_], reinterpret_cast<std::uint8_t*>(letters + offset), 16);
        const std::uintptr_t at = numbers + 2 * (Read<std::uint16_t>(exe + kNameWords + 2 * who_) - 1);
        if (at <= file || at >= end) return;
        Keep(3, at, 2);
        Write(at, static_cast<std::uint16_t>(offset));
    }
    static inline std::int32_t hp_[4] = {};
    static inline int character_ = 0;
    std::uintptr_t sheets_ = 0;
    std::int32_t count_ = 0;
    int who_ = 0;
    bool on_ = false;
    Kept kept_[4];
};

// A figure in the first free place, as the game makes them.
void MakeFigure() {
    const std::uintptr_t exe = Exe(), sora = Read<std::uintptr_t>(exe + kSoraActor);
    const auto made = Read<std::int32_t>(exe + kFigureCount);
    if (!sora || made < 1 || made > 3) return;
    for (int i = 0; i < 4; ++i)
        if ((Read<std::uint32_t>(exe + kFigures + i * kFigureSize + kFigureMade) != 0) != (i < made)) return;
    Lent lent(true);
    if (!lent.On() || PlaceFor(lent.Count(), true) != made) return;
    const std::uintptr_t at = exe + kFigures + made * kFigureSize;
    Call<void(__fastcall*)(std::uintptr_t, std::uintptr_t)>(kFigureFiles)(sora, at);
    Call<void(__fastcall*)(int)>(kMakeFigure)(made);
    Write<float>(exe + kFigurePlaces + made * 0x40 + 0x34, 190.0f);  // the same for everybody but one
    Write<float>(exe + kFigurePlaces + made * 0x40 + 0x38, 400.0f);
    Write<std::uint32_t>(at + kFigureMade, 1);
    Write<std::int32_t>(exe + kFigureCount, made + 1);
    g_figure = made;
}

void __fastcall HookOpen() {
    g_open();
    g_figure = -1, g_listed = false;
    g_shown = g_have && CoopOn() && LinkNewest() && Read<std::int32_t>(Exe() + kMenuWhich) <= 1;
    if (!g_shown) return;
    MakeFigure();
    Log("menu: with the other player%s", g_figure < 0 ? ", without a figure" : "");
}

// The row of boxes ends at the right edge of the picture: one more begins one further to the left.
void __fastcall HookBoxes(std::uintptr_t window) {
    if (!g_shown) return g_boxes(window);
    const LentMates mates;
    const Lent lent(true);
    const int more = lent.On() && lent.Count() < kPartySize ? kBoxWide : 0;
    const auto left = Read<std::int32_t>(window + kWindowLeft);
    const auto width = Read<std::int16_t>(window + kWindowWide);
    Write(window + kWindowLeft, left - more), Write(window + kWindowWide, static_cast<std::int16_t>(width + more));
    g_boxes(window);
    Write(window + kWindowLeft, left), Write(window + kWindowWide, width);
}

void __fastcall HookStatusOpen(std::uintptr_t window) {
    g_listed = g_shown;
    const std::uintptr_t row = Exe() + kStatusRow;
    if (g_listed) {
        const LentMates mates;
        const Lent lent(false);
        if (Read<std::int32_t>(row) > lent.Count()) Write(row, 0);
        return g_statusOpen(window);
    }
    if (Read<std::int32_t>(row) >= Read<std::int32_t>(Exe() + kMenuParty)) Write(row, 0);  // it was theirs the last time
    g_statusOpen(window);
}

template <WindowFn* kReal>
void __fastcall HookStatus(std::uintptr_t window) {
    if (!g_listed) return (*kReal)(window);
    const LentMates mates;
    const Lent lent(false);
    (*kReal)(window);
}

}  // namespace

bool MenuFigure(std::uintptr_t skeleton) {
    if (g_figure < 0 || !Read<std::uint32_t>(Exe() + kMenuOpen)) return false;
    const auto handle = Read<std::uint32_t>(Exe() + kFigures + g_figure * kFigureSize + kFigureSkeleton);
    return handle && Call<std::uintptr_t(__fastcall*)(std::uint32_t)>(kFromHandle)(handle) == skeleton;
}

bool MenuHeard(const void* data, int len) {
    SheetPacket p;
    if (len < 4 || std::memcmp(data, &kSheetMagic, 4) != 0) return false;
    if (len != sizeof(p)) return true;
    std::memcpy(&p, data, sizeof(p));
    if (!GoodSheet(p)) return true;
    if (p.who) {
        Mate& m = g_mates[p.who];
        if (!m.have || std::memcmp(m.sheet, p.sheet, kSheetSize)) std::memcpy(m.sheet, p.sheet, kSheetSize), m.worked = false;
        m.have = true;
        return true;
    }
    if (!g_have || std::memcmp(&p, &g_theirs, sizeof(p))) g_worked = false;
    g_theirs = p, g_have = true;
    return true;
}

void MenuFrame(std::uint32_t nowMs) {
    static std::uint32_t saidMs = 0;
    if (!LinkNewest() && !Read<std::uint32_t>(Exe() + kMenuOpen)) {
        g_have = false;
        for (Mate& m : g_mates) m.have = false;
    }
    const std::uintptr_t sheets = Sheets();
    if (!LinkNewest() || !sheets || nowMs - saidMs < kEveryMs) return;
    saidMs = nowMs;
    SheetPacket p {kSheetMagic, kVersion, Read<std::uint8_t>(sheets + kPath), 0, {}};
    std::memcpy(p.sheet, reinterpret_cast<const void*>(sheets), kSheetSize);
    if (GoodSheet(p)) LinkSend(&p, sizeof(p));
    for (int i = 1; LinkHost() && i < kPartySize; ++i) {
        p.who = Read<std::uint8_t>(sheets + kParty + i);
        if (p.who < 1 || p.who >= kSheetWho) continue;
        std::memcpy(p.sheet, reinterpret_cast<const void*>(sheets + p.who * kSheetSize), kSheetSize);
        if (GoodSheet(p)) LinkSend(&p, sizeof(p));
    }
}

void MenuInit() {
    char v[8] = {};
    if (Setting("MENU_FRIEND", v, sizeof(v)) && v[0] == '0') return;
    if (!Hook(kDrawBoxes, reinterpret_cast<void*>(&HookBoxes), reinterpret_cast<void**>(&g_boxes)) ||
        !Hook(kStatusOpen, reinterpret_cast<void*>(&HookStatusOpen), reinterpret_cast<void**>(&g_statusOpen)) ||
        !Hook(kStatusList, reinterpret_cast<void*>(&HookStatus<&g_statusList>), reinterpret_cast<void**>(&g_statusList)) ||
        !Hook(kStatusHelp, reinterpret_cast<void*>(&HookStatus<&g_statusHelp>), reinterpret_cast<void**>(&g_statusHelp)) ||
        !Hook(kStatusPage, reinterpret_cast<void*>(&HookStatus<&g_statusPage>), reinterpret_cast<void**>(&g_statusPage)) ||
        !Hook(kOpenMenu, reinterpret_cast<void*>(&HookOpen), reinterpret_cast<void**>(&g_open)))
        Log("menu: OFF: the other player isn't in the main menu");
}

}  // namespace kh1coop
