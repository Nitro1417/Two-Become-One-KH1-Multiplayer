// One set of drops for two players, and chests that count for both (rules: kh1_drops.hpp; docs/KH1.md "Drops and chests").
//
// Enemies drop by the script instruction behind kDropList: seven numbers of orbs and three items with a chance each. The game
// that runs the room rolls them and tells the other one, which puts out the very same; what its own copies of the enemies
// would drop is left out. HP and MP orbs heal whoever takes them. Munny and items are paid to both.
// Spending, selling and using never come here: only the places where the game picks something up are watched.
#include "kh1_late.hpp"

#include <windows.h>
#include <intrin.h>

#include <algorithm>
#include <cstring>
#include <deque>

#include "kh1.hpp"
#include "kh1_copy.hpp"
#include "kh1_drops.hpp"
#include "kh1_fight.hpp"

namespace kh1coop {
namespace {

using namespace game;

struct DropList {  // as an enemy's script has it
    std::int32_t orbs[kOrbTypes];
    struct { float chance; std::int32_t item; } items[kDropItems];
};
static_assert(sizeof(DropList) == 0x34);

using DropListFn = void(__fastcall*)(const DropList*, const float*, std::uint32_t);
using HandOverFn = void(__fastcall*)(std::uintptr_t, std::uintptr_t);
using NearFn = void(__fastcall*)(std::uintptr_t);
using BreakFn = void(__fastcall*)(std::uintptr_t, int);
using DropRowFn = void(__fastcall*)(int, const float*);
using OrbFn = std::uintptr_t(__fastcall*)(std::uintptr_t, std::uintptr_t);
using BoxFn = int(__fastcall*)(std::uintptr_t);
using FoundFn = void(__fastcall*)(int, int);
using ScriptFn = std::uint64_t(__fastcall*)(std::uintptr_t, std::uintptr_t);
using DrawFoundFn = void(__fastcall*)(int);
using ChestFn = void(__fastcall*)(std::uintptr_t, std::uintptr_t);
DropListFn g_dropList = nullptr;
DropRowFn g_dropRow = nullptr;
BreakFn g_break = nullptr;
void(__fastcall* g_gone)(std::uintptr_t) = nullptr;
std::uint32_t g_brokeLast = 0, g_brokeAt = 0;  // told already, with its drop
bool g_theyBroke = false;
HandOverFn g_handOver = nullptr;
NearFn g_near = nullptr;
OrbFn g_takeOrb = nullptr;
BoxFn g_takeBox = nullptr;
FoundFn g_found = nullptr;
ChestFn g_openChest = nullptr;
std::uint32_t g_chestAt = 0;  // when our player opened one, until they can move again
ScriptFn g_scriptBag = nullptr, g_scriptPockets = nullptr, g_scriptReward = nullptr, g_scriptMunny = nullptr, g_scriptDrop = nullptr;

bool g_on = false;
DropIds g_ids;
DropBooks g_books;
BrokenThings g_things;
SceneGifts g_gifts;
ScriptDrops g_scripts;
Drop* g_handing = nullptr;  // a thing hands over: what it gave so far
Drop* g_rolling = nullptr;  // a thing of ours breaks: its drop
std::uint16_t g_orbDrop[kOrbCount] = {}, g_boxDrop[kBoxesCount] = {};  // which drop each one on the floor is of, 0 = none
struct News {
    std::uint32_t kind;
    Drop drop;
    TakenList taken;
    ChestOpened chest;
    Bought bought;
    Broken broken;
    Given given;
};
TakenList g_took {};        // ours, not told yet
std::deque<News> g_news;  // theirs, for when we stand in a room and play

std::uintptr_t FromHandle(std::uint32_t h) { return h ? Call<std::uintptr_t(__fastcall*)(std::uint32_t)>(kFromHandle)(h) : 0; }
bool Here(std::uintptr_t a) { return a && (Read<std::uint32_t>(a + kStatus) & 3) == 1; }
std::uintptr_t Sora() {
    const auto a = Read<std::uintptr_t>(Exe() + kSoraActor);
    return Here(a) ? a : 0;
}
std::uintptr_t Orb(int i) { return Exe() + kOrbs + static_cast<std::uintptr_t>(i) * kOrbSize; }
std::uintptr_t Box(int i) { return Exe() + kItemBoxes + static_cast<std::uintptr_t>(i) * kItemBoxSize; }
bool FindsAreOwn() { return OwnFinds(Read<std::uint32_t>(Exe() + kWorld), Read<std::uint32_t>(Exe() + kRoom)); }
int PlaceNow() { return static_cast<int>(Read<std::uint32_t>(Exe() + kWorld) << 8 | Read<std::uint32_t>(Exe() + kRoom)); }

template <typename T>
void Tell(std::uint32_t kind, const T& what) {
    static_assert(sizeof(T) <= sizeof(Hit::attack));
    if (FindsAreOwn()) return;  // the other player finds the same there themselves
    FightTell(kind, &what, sizeof(what));
}

// Whatever `put` puts on the floor belongs to this drop. Orbs come out of one pool, so a new one is a place that has changed.
template <typename F>
void PutOut(std::uint16_t id, F put) {
    constexpr int kFrom = 0x18, kPart = kOrbSize - kFrom;
    static std::uint8_t was[kOrbCount][kPart];
    for (int i = 0; i < kOrbCount; ++i) std::memcpy(was[i], reinterpret_cast<const void*>(Orb(i) + kFrom), kPart);
    const auto first = Read<std::int32_t>(Exe() + kItemBoxNext);
    put();
    for (int i = 0; i < kOrbCount; ++i)
        if (std::memcmp(was[i], reinterpret_cast<const void*>(Orb(i) + kFrom), kPart)) g_orbDrop[i] = id;
    for (int i = 0; i < kBoxesCount; ++i)
        if (Read<std::int32_t>(Box(i) + kItemBoxAge) >= first && Read<std::uintptr_t>(Box(i) + kItemBoxActor)) g_boxDrop[i] = id;
}

void PutOutRow(const Drop& d) {  // the game's own way for a pot, with a row that has nothing left to chance
    std::uint8_t row[kDropRowSize], was[kDropRowSize];
    std::memcpy(row, d.orbs, kOrbTypes);
    for (int i = 0; i < kDropItems; ++i) row[kOrbTypes + 2 * i] = d.items[i] ? 200 : 0, row[kOrbTypes + 2 * i + 1] = d.items[i];
    void* const first = reinterpret_cast<void*>(Exe() + kDropRows);
    std::memcpy(was, first, sizeof(was));
    std::memcpy(first, row, sizeof(row));
    g_dropRow(0, d.at);
    std::memcpy(first, was, sizeof(was));
}

void PutOut(const Drop& d) {
    DropList list {};
    for (int i = 0; i < kOrbTypes; ++i) list.orbs[i] = d.orbs[i];
    for (int i = 0; i < kDropItems; ++i) list.items[i] = {d.items[i] ? 2.0f : 0.0f, d.items[i]};
    // It is rolled: the game is to put out exactly that. These two are what the party's abilities make of a drop.
    const float orbs = Read<float>(Exe() + kOrbRate), items = Read<float>(Exe() + kItemRate);
    Write(Exe() + kOrbRate, 1.0f), Write(Exe() + kItemRate, 1.0f);
    PutOut(d.id, [&] { d.mode == kFromRow ? PutOutRow(d) : g_dropList(&list, d.at, d.mode); });
    Write(Exe() + kOrbRate, orbs), Write(Exe() + kItemRate, items);
}

void __fastcall HookDropList(const DropList* list, const float* at, std::uint32_t mode) {
    if (!g_on || !FightTogether()) return PutOut(0, [&] { g_dropList(list, at, mode); });
    if (!FightRuns()) return;  // theirs comes
    if (Read<std::uint32_t>(Exe() + kNoDrops)) return;
    Drop d {};
    d.id = g_ids.Next(LinkHost()), d.place = static_cast<std::uint16_t>(PlaceNow()), d.mode = static_cast<std::uint8_t>(mode & 3);
    std::memcpy(d.at, at, sizeof(d.at));
    const float orbs = Read<float>(Exe() + kOrbRate), items = Read<float>(Exe() + kItemRate);
    int n = 0;
    for (int i = 0; i < kOrbTypes; ++i) {
        const int c = std::clamp(static_cast<int>(static_cast<float>(list->orbs[i]) * orbs), 0, 200 - n);
        d.orbs[i] = static_cast<std::uint8_t>(c), n += c;
    }
    for (int i = 0; i < kDropItems; ++i) {
        const int item = list->items[i].item;
        if (items * list->items[i].chance > Call<float(__fastcall*)()>(kRandom)() && item > 0 && item <= kLastItem) d.items[i] = static_cast<std::uint8_t>(item);
    }
    if (!Valid(d)) return PutOut(0, [&] { g_dropList(list, at, mode); });
    g_books.Add(d);
    PutOut(d);
    Tell(kDropped, d);
}

// Pots and the like, and what a room's script puts out by the table.
void __fastcall HookDropRow(int row, const float* at) {
    if (!g_rolling) return PutOut(0, [&] { g_dropRow(row, at); });
    Drop& d = *g_rolling;
    std::memcpy(d.at, at, sizeof(d.at));
    std::uint8_t r[kDropRowSize];
    std::memcpy(r, reinterpret_cast<const void*>(Exe() + kDropRows + static_cast<std::intptr_t>(row) * kDropRowSize), sizeof(r));
    const float orbs = Read<float>(Exe() + kOrbRate), items = Read<float>(Exe() + kItemRate);
    int n = 0;
    for (int i = 0; i < kOrbTypes; ++i) {
        const int c = std::clamp(static_cast<int>(static_cast<float>(r[i]) * orbs), 0, 200 - n);
        d.orbs[i] = static_cast<std::uint8_t>(c), n += c;
    }
    for (int i = 0; i < kDropItems; ++i) {
        const int luck = static_cast<int>(Call<float(__fastcall*)()>(kRandom)() * 100);
        if (static_cast<int>(static_cast<float>(r[kOrbTypes + 2 * i]) * items) > luck) d.items[i] = r[kOrbTypes + 2 * i + 1];
    }
}

// One set of drops for a thing, wherever it was broken. Its own hits stay each game's: whoever gets there first breaks it.
void __fastcall HookBreak(std::uintptr_t thing, int which) {
    const auto id = Read<std::uint32_t>(thing + kId);
    if (!g_on || !id || !FightTogether()) return g_break(thing, which);
    g_brokeLast = id, g_brokeAt = GetTickCount();
    if (g_things.Dropped(id)) return;  // they broke it before us: its drop is here
    Broken b {};
    b.thing = id, b.how = reinterpret_cast<std::uintptr_t>(_ReturnAddress()) == Exe() + kAfterLight ? kLightBreaks : kBreaks;
    b.drop.id = g_ids.Next(LinkHost()), b.drop.place = static_cast<std::uint16_t>(PlaceNow()), b.drop.mode = kFromRow;
    g_rolling = &b.drop;
    g_break(thing, which);
    g_rolling = nullptr;
    if (!Valid(b)) return Log("drops: thing %X breaks at no place we can tell: nothing in it", id);
    g_things.Ours(id, b.drop.id, GetTickCount());
    g_books.Add(b.drop);
    PutOut(b.drop);
    Tell(kBroken, b);
}

// Every broken thing but the light kind goes this way, with or without anything in it. Hercules can only be hurt once a barrel
// has hit him, and his barrels have no drops: each player used up their own.
void __fastcall HookGone(std::uintptr_t thing) {
    const auto id = Read<std::uint32_t>(thing + kId);
    g_gone(thing);
    if (!g_on || g_theyBroke || !id || !FightTogether() || (id == g_brokeLast && GetTickCount() - g_brokeAt < 1000)) return;
    Broken b {};
    b.thing = id, b.how = kEmpty, b.drop.id = 1, b.drop.place = static_cast<std::uint16_t>(PlaceNow()), b.drop.mode = kFromRow;
    Tell(kBroken, b);
}

// What is in our player's hands stays whole; nothing comes out of it then. A barrel doesn't go off here: its blast hit once already.
void TheyBrokeIt(std::uintptr_t a, bool light) {
    if (FromHandle(Read<std::uint32_t>(a + kCarried))) return;
    const std::uintptr_t record = FromHandle(Read<std::uint32_t>(a + kThingData)), effects = FromHandle(Read<std::uint32_t>(a + kEffects));
    const bool blast = record && Read<std::uint16_t>(record + kThingKind) == kBarrel;
    alignas(16) float at[4] = {};
    Call<void(__fastcall*)(std::uintptr_t, std::uint32_t, float, float*)>(kHandsAt)(a, 0x8003, 0.0f, at);
    if (effects) Call<void(__fastcall*)(std::uintptr_t, int, int, const float*)>(kPuff)(effects, blast ? 4 : 0, blast ? -10000 : 20000, at);
    g_theyBroke = true;
    if (!light && FromHandle(Read<std::uint32_t>(a + kHeldBy))) g_gone(a);  // it reads that one without asking; nobody has touched the thing = none
    else Call<void(__fastcall*)(std::uintptr_t)>(kRemove)(a);
    g_theyBroke = false;
}

void WeTook(const Taken& t);

// A room's script puts something out. In both games at once it is one drop, by whoever was first; otherwise the other game
// gets it too.
std::uint64_t __fastcall HookScriptDrop(std::uintptr_t thread, std::uintptr_t x) {
    if (!g_on || !FightTogether() || FindsAreOwn()) return g_scriptDrop(thread, x);
    Broken b {};
    b.thing = Read<std::uint32_t>(thread + kThreadAt) | 0x80000000, b.how = kOfScript;
    const bool first = g_scripts.Ours(b.thing);
    b.drop.id = first ? g_ids.Next(LinkHost()) : 1, b.drop.place = static_cast<std::uint16_t>(PlaceNow()), b.drop.mode = kFromRow;
    g_rolling = &b.drop;
    const std::uint64_t next = g_scriptDrop(thread, x);
    g_rolling = nullptr;
    if (!first || !Valid(b)) return next;
    g_scripts.Told(b.thing, b.drop.id, GetTickCount());
    g_books.Add(b.drop);
    PutOut(b.drop);
    Tell(kBroken, b);
    return next;
}

// A thing that gives its item straight to who hits or finds it. Both games' own are one: the finder's goes to the other player
// too (HookFound), and their copy goes. Both at once: each has one already, so neither's counts for the other.
template <typename F>
void HandOver(std::uintptr_t thing, Leaves how, F run) {
    const auto id = Read<std::uint32_t>(thing + kId);
    if (!g_on || !id || !FightTogether() || g_handing) return run();
    if (g_things.Dropped(id)) return;  // theirs was first, and we have its item
    Broken b {};
    b.thing = id, b.how = how;
    g_handing = &b.drop;
    run();
    g_handing = nullptr;
    if (!b.drop.items[0]) return;  // Sora isn't there yet
    b.drop.id = g_ids.Next(LinkHost()), b.drop.place = static_cast<std::uint16_t>(PlaceNow()), b.drop.mode = kFromRow;
    g_things.Ours(id, b.drop.id, GetTickCount());
    g_books.Add(b.drop);
    Tell(kBroken, b);  // before the items: these find it in their books
    for (const std::uint8_t item : b.drop.items)
        if (item) WeTook({b.drop.id, item, 0});
}
void __fastcall HookHandOver(std::uintptr_t thing, std::uintptr_t who) { HandOver(thing, kFades, [&] { g_handOver(thing, who); }); }
void __fastcall HookNear(std::uintptr_t thing) { HandOver(thing, kIsTaken, [&] { g_near(thing); }); }

std::uintptr_t ThingHere(std::uint32_t id) {
    for (int i = 0; i < kActorCount; ++i) {
        const std::uintptr_t a = Exe() + kActors + static_cast<std::uintptr_t>(i) * kActorSize;
        if (Here(a) && Read<std::uint32_t>(a + kId) == id) return a;
    }
    return 0;
}

void TheyBroke(const Broken& b) {
    if (b.how == kPicked) {
        const std::uintptr_t a = b.drop.place == PlaceNow() && !RoomCloses() ? ThingHere(b.thing) : 0;
        if (a && b.drop.at[3] && Given::Apart(Read<float>(a + kPos) - b.drop.at[0], Read<float>(a + kPos + 8) - b.drop.at[2])) return;  // ours, not theirs
        if (a) Log("drops: %X goes, the other player picked it up", b.thing), Call<void(__fastcall*)(std::uintptr_t)>(kRemove)(a);
        return;
    }
    if (b.how == kEmpty) {
        if (b.drop.place != PlaceNow() || RoomCloses()) return;
        for (int i = 0; i < kActorCount; ++i) {
            const std::uintptr_t a = Exe() + kActors + static_cast<std::uintptr_t>(i) * kActorSize;
            if (Here(a) && Read<std::uint32_t>(a + kId) == b.thing) return TheyBrokeIt(a, false);
        }
        return;
    }
    if (b.drop.place != PlaceNow()) return g_books.Add(b.drop);
    std::uint16_t ours = 0;
    const auto way = b.how == kOfScript ? g_scripts.Theirs(b.thing, LinkHost(), GetTickCount(), &ours) : g_things.Theirs(b.thing, LinkHost(), GetTickCount(), &ours);
    const bool given = b.how == kFades || b.how == kIsTaken;
    if (way == BrokenThings::kIgnore || (way == BrokenThings::kRename && given)) {
        Drop none {};
        none.id = b.drop.id;
        return g_books.Add(none);  // what they had of it until they heard of ours isn't paid
    }
    g_books.Add(b.drop);
    if (way == BrokenThings::kRename) {
        for (std::uint16_t& d : g_orbDrop) d = d == ours ? b.drop.id : d;
        for (std::uint16_t& d : g_boxDrop) d = d == ours ? b.drop.id : d;
        return;
    }
    if (!given) PutOut(b.drop);
    if (b.how == kOfScript) return;
    for (int i = 0; i < kActorCount; ++i) {
        const std::uintptr_t a = Exe() + kActors + static_cast<std::uintptr_t>(i) * kActorSize;
        if (!Here(a) || Read<std::uint32_t>(a + kId) != b.thing) continue;
        if (b.how == kIsTaken) return Call<void(__fastcall*)(std::uintptr_t)>(kRemove)(a);
        if (b.how == kFades) {  // as after a hit of ours
            Call<void(__fastcall*)(std::uintptr_t, float, float)>(kFadeOut)(a, 0.0f, Read<float>(Exe() + kFadeTime));
            return Write<std::uint32_t>(a, Read<std::uint32_t>(a) | 0x68);
        }
        return TheyBrokeIt(a, b.how == kLightBreaks);
    }
}

void TellTaken() {
    if (g_took.count && LinkNewest()) Tell(kTaken, g_took);
    g_took.count = 0;
}

void WeTook(const Taken& t) {
    if (!g_on || !Valid(t) || !LinkNewest() || !g_books.Take(t)) return;
    if (g_took.count == 31) TellTaken();
    g_took.taken[g_took.count++] = t;
    if (t.item && !FindsAreOwn()) Log("drops: we took item 0x%X (drop %X): one for the other player too", t.item, t.id);
}

std::uintptr_t __fastcall HookTakeOrb(std::uintptr_t orb, std::uintptr_t shown) {
    const std::uintptr_t by = g_takeOrb(orb, shown);
    const std::uintptr_t i = (orb - Orb(0)) / kOrbSize;
    if (by && i < kOrbCount) WeTook({g_orbDrop[i], 0, static_cast<std::uint8_t>(Read<std::uint16_t>(orb + kOrbType))});
    return by;
}

int __fastcall HookTakeBox(std::uintptr_t actor) {
    const std::uintptr_t box = FromHandle(Read<std::uint32_t>(actor + kHeldBy));
    const int item = box ? Read<std::int32_t>(box + kItemBoxItem) : 0;
    const int took = g_takeBox(actor);
    const std::uintptr_t i = (box - Box(0)) / kItemBoxSize;
    if (took && item > 0 && item <= kLastItem && i < kBoxesCount) WeTook({g_boxDrop[i], static_cast<std::uint8_t>(item), 0});
    return took;
}

// An item straight to someone's hands. Out of a thing: HandOver tells of it.
void __fastcall HookFound(int item, int who) {
    g_found(item, who);
    if (item <= 0 || item > kLastItem) return;
    if (g_handing) {
        for (std::uint8_t& place : g_handing->items)
            if (!place) return void(place = static_cast<std::uint8_t>(item));
    }
    WeTook({0, static_cast<std::uint8_t>(item), 0});
}

bool IsOpen(int chest) { return Call<std::uint32_t(__fastcall*)(int)>(kChestIsOpen)(chest) != 0; }

void __fastcall HookOpenChest(std::uintptr_t sora, std::uintptr_t chest) {
    const std::uintptr_t r = FromHandle(Read<std::uint32_t>(chest + kCharacter));
    const int number = r ? Read<std::int16_t>(r + kRecDrops) : -1;
    const bool was = number < 0 || IsOpen(number);
    g_openChest(sora, chest);
    g_chestAt = GetTickCount() | 1;
    if (!g_on || was || !IsOpen(number) || !LinkNewest()) return;
    const ChestOpened c {static_cast<std::uint16_t>(number), static_cast<std::uint8_t>(Read<std::uint32_t>(Exe() + kChestKind)),
                         static_cast<std::uint16_t>(Read<std::uint32_t>(Exe() + kChestWhat))};
    if (!Valid(c)) return Log("drops: chest %d gives something we don't know (%u, %u): the other player opens it themselves", number, c.kind, c.what);
    // What it starts is a scene for both only where both are; left shut, it would start that once more.
    if (c.kind == kChestScene && !FightTogether()) return;
    Tell(kChestNews, c);
    Log("drops: we opened chest %d (%u, %u): the other player gets the same", number, c.kind, c.what);
}

// The small line that says what was found; 2 = no room for it. Only what comes from the other player goes through here: its
// brightness is a hair over 1, so that it can be told from our own when its turn comes, and then their name is put to it.
constexpr std::uint32_t kTheirs = 0x3F800001;
bool g_quiet = false;  // give, but say nothing
void Line(int item, int result, bool theirs = true) {
    if (g_quiet) return;
    const auto before = Read<std::int32_t>(Exe() + kFoundCount);
    Call<void(__fastcall*)(int, int)>(kFoundLine)(result == kGaveNothing ? 2 : result == kGaveToBag, item);
    const auto now = Read<std::int32_t>(Exe() + kFoundCount);
    const auto lines = Read<std::uintptr_t>(Exe() + kFoundLines);
    if (theirs && now > before && now > 0 && now <= 5 && lines) Write<std::uint32_t>(lines + 12 * static_cast<std::uintptr_t>(now - 1) + 8, kTheirs);
}

DrawFoundFn g_drawFound = nullptr;
void __fastcall HookDrawFound(int more) {
    static bool theirs = false;
    const auto step = Read<std::uint32_t>(Exe() + kFoundStep);
    if (step == 1) theirs = Read<std::uint32_t>(Exe() + kFoundBright) == kTheirs;
    const auto item = Read<std::uint32_t>(Exe() + kFoundItem);
    const std::uintptr_t what = step && theirs && item && item < 0x100 ? Call<std::uintptr_t(__fastcall*)(std::uint32_t)>(kItem)(item) : 0;
    const std::uintptr_t text = PartnerSpace() + 0x9100;
    std::uint8_t name[21];
    GameText(PeerName(), name, sizeof(name));
    const std::uintptr_t at = what ? Exe() + kTexts + 4 * Read<std::uint16_t>(what) : 0;
    const std::uintptr_t games = at ? FromHandle(Read<std::uint32_t>(at)) : 0;
    if (!games || !PartnerSpace() || !FoundBy(reinterpret_cast<const std::uint8_t*>(games), name, reinterpret_cast<std::uint8_t*>(text), 0x100))
        return g_drawFound(more);
    const auto was = Read<std::uint32_t>(at);
    Write(at, Call<std::uint32_t(__fastcall*)(std::uintptr_t)>(kHandleOf)(text));
    g_drawFound(more);
    Write(at, was);
}
bool GiveItem(int item, int who) {
    const int result = Call<int(__fastcall*)(int, int)>(kGiveItem)(item, who);
    Line(item, result);
    return result != kGaveNothing;
}
void GiveMunny(int n) {
    Call<void(__fastcall*)(int)>(kAddMunny)(n);
    if (const std::uintptr_t sora = Sora()) Call<void(__fastcall*)(std::uintptr_t, int)>(kMunnyCounter)(sora, n);
}
void Sound(int what, const void* at) { Call<void(__fastcall*)(int, std::uintptr_t, const void*)>(kPickupSound)(what, 0, at); }

// From where it lies to Sora's hands, which the game's own way of taking it goes along.
void WayToSora(std::uintptr_t sora, std::uintptr_t at, float (&way)[4]) {
    alignas(16) float hands[4] = {};
    Call<void(__fastcall*)(std::uintptr_t, std::uint32_t, float, float*)>(kHandsAt)(sora, 0x8003, 0.0f, hands);
    for (int i = 0; i < 3; ++i) way[i] = Read<float>(at + 4 * i) - hands[i];
    way[3] = 0;
}

void TheyTook(const Taken& t, std::uintptr_t sora) {
    if (!g_books.Take(t)) return;  // we took that one as well, at the same moment
    alignas(16) float way[4], unit[4];
    if (!t.item) {
        for (int i = 0; t.id && i < kOrbCount; ++i) {
            const std::uintptr_t o = Orb(i);
            if (g_orbDrop[i] != t.id || Read<std::uint16_t>(o + kOrbType) != t.orb) continue;
            if (const auto s = Read<std::uint8_t>(o + kOrbState); s == 2 || s == 3) continue;  // not up yet counts: or it would be there for us as well
            WayToSora(sora, Exe() + kOrbPlaces + static_cast<std::uintptr_t>(i) * 0x20, way);
            Call<void(__fastcall*)(float*, const float*)>(kUnit)(unit, way);
            std::memcpy(reinterpret_cast<void*>(o + kOrbWay), unit, sizeof(unit));
            Write<std::uintptr_t>(o + kOrbTaker, sora);
            Write<float>(o + kOrbTime, 40.0f);
            Write<std::uint8_t>(o + kOrbState, 2);
            g_orbDrop[i] = 0;
            break;
        }
        Sound(kOrbSound, reinterpret_cast<const void*>(sora + kDrawPos));
        return GiveMunny(Read<std::int32_t>(Exe() + kOrbTable + static_cast<std::uintptr_t>(t.orb) * 20 + 16));
    }
    for (int i = 0; t.id && i < kBoxesCount; ++i) {
        const std::uintptr_t b = Box(i), actor = Read<std::uintptr_t>(b + kItemBoxActor);
        if (g_boxDrop[i] != t.id || Read<std::int32_t>(b + kItemBoxItem) != t.item || !Here(actor) || Read<std::uint32_t>(b) > 1) continue;
        WayToSora(sora, actor + kPos, way);
        std::memcpy(reinterpret_cast<void*>(b + kItemBoxWay), way, sizeof(way));
        Write<float>(b + kItemBoxTime, 30.0f);
        Write<std::uint32_t>(actor, Read<std::uint32_t>(actor) | 0x30);
        std::memset(reinterpret_cast<void*>(actor + kForward), 0, 4 * sizeof(float));
        Write<std::uint32_t>(b, 2);
        g_boxDrop[i] = 0;
        break;
    }
    Sound(kBoxSound, reinterpret_cast<const void*>(sora + kDrawPos));
    GiveItem(t.item, 0);
    Log("drops: item 0x%X from the other player (drop %X)", t.item, t.id);
}

// Something of the other player's that comes only once: Continue mustn't take it back.
template <typename F>
void ForGood(F give) {
    static std::uint8_t before[kSavedSize];
    const auto saved = reinterpret_cast<const std::uint8_t*>(Exe() + kSaved);
    std::memcpy(before, saved, kSavedSize);
    give();
    const auto munny = Read<std::uintptr_t>(Exe() + kMoney) + 0x1C - (Exe() + kSaved);
    GiveToCopy(before, saved, reinterpret_cast<std::uint8_t*>(Exe() + kSavedCopy), kSavedSize, munny < kSavedSize - 4 ? static_cast<int>(munny) : -1);
}

bool GiveReward(int number) {  // as the script instruction for one (exe+0x1B13E0); false: no room
    const auto rewards = Read<std::uintptr_t>(Exe() + kRewards);
    const std::uint16_t w = rewards ? Read<std::uint16_t>(rewards + 2 * number) : 0xF;
    if ((w & 0xF) == 0) return GiveItem(w >> 8, w >> 4 & 0xF);
    if ((w & 0xF) == 1) Call<void(__fastcall*)(int, int)>(kGiveAbility)(w >> 8, w >> 4 & 0xF);
    return true;
}

// The rooms' scripts: what they give one player the other gets as well, and what they take (a key item handed over) goes from
// both, as the story it moves on is both's. In the Dive to the Heart each player answers for themselves.
std::int32_t OnStack(std::uintptr_t thread, int below) {
    return Read<std::int32_t>(thread + kThreadStack + 4 * static_cast<std::intptr_t>(Read<std::int32_t>(thread + kThreadTop) - below));
}
void Drop(std::uintptr_t thread, int n) { Write<std::int32_t>(thread + kThreadTop, Read<std::int32_t>(thread + kThreadTop) - n); }
std::uint8_t* InBag(int item) { return reinterpret_cast<std::uint8_t*>(Read<std::uintptr_t>(Exe() + kCharacters) + kBag + item); }

// What our player picks up by a script lies there for the other one until they load the room again, with nothing in it for them: as
// soon as the script has taken it away here it goes there too.
struct Picked {
    std::uint32_t thing, at;
    int place;
    std::int16_t x, z;
};
Picked g_picked[4] = {};
constexpr std::uint32_t kThings = 4, kBeings = 2;  // the upper half of their ids; the island's fish are beings
void WhereItLies(Given& g) {  // its script may have taken it away already: it is still in the list then
    if (g.of >> 16 != kThings) return;
    std::uintptr_t a = ThingHere(g.of);
    for (int i = 0; i < kActorCount && !a; ++i)
        if (const std::uintptr_t x = Exe() + kActors + static_cast<std::uintptr_t>(i) * kActorSize; Read<std::uint32_t>(x + kId) == g.of) a = x;
    if (a) g.x = static_cast<std::int16_t>(Read<float>(a + kPos)), g.z = static_cast<std::int16_t>(Read<float>(a + kPos + 8));
}
void Picks(const Given& g) {
    const std::uint32_t thing = g.of ? g.of : JustTouched();  // Jane's slides: walked into, and the room's script gives them
    if (thing >> 16 != kThings && (thing >> 16 != kBeings || InScene())) return;  // in a scene people leave for other reasons
    static int next = 0;
    for (const Picked& p : g_picked)
        if (p.thing == thing) return;
    g_picked[next++ % 4] = {thing, GetTickCount(), PlaceNow(), g.x, g.z};
}
void TellPicked() {
    constexpr std::uint32_t kGoesMs = 20000, kAwayMs = 500;  // its script may have more to say first; a scene after it doesn't count
    static std::uint32_t last = 0;
    const std::uint32_t now = GetTickCount();
    const bool back = now - last > kAwayMs;
    last = now;
    for (Picked& p : g_picked) {
        if (!p.thing) continue;
        if (back) p.at = now;
        if (p.place != PlaceNow() || now - p.at > kGoesMs) { p = {}; continue; }
        if (ThingHere(p.thing)) continue;
        Broken b {};
        b.thing = p.thing, b.how = kPicked;
        b.drop.id = 1, b.drop.place = static_cast<std::uint16_t>(p.place), b.drop.mode = kFromRow;
        b.drop.at[0] = p.x, b.drop.at[2] = p.z, b.drop.at[3] = p.x || p.z ? 1.0f : 0.0f;
        if (LinkNewest()) Tell(kBroken, b);
        Log("drops: %X is picked up here", p.thing);
        p = {};
    }
}

bool OursToGive(Given g) {  // false: our player has had it, from the other one
    if (!g_on || !Valid(g) || FindsAreOwn()) return true;
    g.place = static_cast<std::uint16_t>(PlaceNow()), g.set = static_cast<std::uint8_t>(Read<std::uint32_t>(Exe() + kRoomSet));
    WhereItLies(g);
    if (g.count > 0) Picks(g);
    const SceneGifts::Way way = g_gifts.Ours(g, GetTickCount());
    if (way == SceneGifts::kGiveAndTell && LinkNewest()) Tell(kSceneGave, g);
    Log("drops: a script of %X gives (%u, 0x%X, %d) at %X%s", g.of, g.kind, g.what, g.count, g.at,
        way == SceneGifts::kGive ? ", as in the other game" : way == SceneGifts::kNothing ? ": we have had that from the other player" : "");
    return way != SceneGifts::kNothing;
}
std::uint32_t At(std::uintptr_t thread) { return Read<std::uint32_t>(thread + kThreadAt); }
std::uint32_t Of(std::uintptr_t thread) { return Read<std::uint32_t>(thread + kThreadOf); }
bool IsItem(int item, int count) { return item > 0 && item <= kLastItem && count >= -99 && count <= 99; }

std::uint64_t __fastcall HookScriptBag(std::uintptr_t t, std::uintptr_t x) {
    const int item = OnStack(t, 1), count = OnStack(t, 0);
    if (!IsItem(item, count) || OursToGive({0, kChestItem, kGaveToBag, static_cast<std::uint16_t>(item), static_cast<std::int16_t>(count), 0, 0, At(t), Of(t)})) return g_scriptBag(t, x);
    return Drop(t, 2), kOpNext;
}
std::uint64_t __fastcall HookScriptPockets(std::uintptr_t t, std::uintptr_t x) {
    const int item = OnStack(t, 1);
    const std::uint8_t whose = OnStack(t, 0) ? kGaveToBag : 0;
    if (!IsItem(item, 1) || OursToGive({0, kChestItem, whose, static_cast<std::uint16_t>(item), 1, 0, 0, At(t), Of(t)})) return g_scriptPockets(t, x);
    Drop(t, 1);
    Write<std::int32_t>(t + kThreadStack + 4 * static_cast<std::intptr_t>(Read<std::int32_t>(t + kThreadTop)), 0);
    return kOpNext;
}
std::uint64_t __fastcall HookScriptReward(std::uintptr_t t, std::uintptr_t x) {
    const int number = OnStack(t, 0);
    if (number < 0 || number >= 0x400 || OursToGive({0, kChestReward, 0, static_cast<std::uint16_t>(number), 1, 0, 0, At(t), Of(t)})) return g_scriptReward(t, x);
    return Drop(t, 1), kOpNext;
}
std::uint64_t __fastcall HookScriptMunny(std::uintptr_t t, std::uintptr_t x) {
    const int much = OnStack(t, 0);
    if (much <= 0 || much > 0x7FFF || OursToGive({0, kChestMunny, 0, 0, static_cast<std::int16_t>(much), 0, 0, At(t), Of(t)})) return g_scriptMunny(t, x);
    return Drop(t, 1), kOpNext;
}

void TheyWereGiven(const Given& g) {
    bool room = true;
    if (g.kind == kChestMunny) GiveMunny(g.count);
    else if (g.kind == kChestReward) room = GiveReward(g.what);
    else if (g.count < 0) *InBag(g.what) = static_cast<std::uint8_t>((std::max)(0, *InBag(g.what) + g.count));
    else {
        for (int i = 1; i < g.count; ++i) Call<int(__fastcall*)(int, int)>(kGiveItem)(g.what, g.whose);
        room = GiveItem(g.what, g.whose);
    }
    Log("drops: a script gave the other player (%u, 0x%X, %d): we get it too%s", g.kind, g.what, g.count, room ? "" : ", but have no room");
}

void TheyOpened(const ChestOpened& c) {
    if (IsOpen(c.chest)) return Log("drops: chest %u: ours is open already", c.chest);
    bool room = true;
    if (c.kind == kChestItem) room = GiveItem(c.what, kGaveToBag);
    else if (c.kind == kChestGummi) {
        room = Call<int(__fastcall*)(int)>(kGiveGummi)(c.what) != 0;
        if (room) Notice(PeerName(), "found a gummi block");
    }
    else if (c.kind == kChestScene) room = true;
    else if (c.kind == kChestMunny) GiveMunny(c.what);
    else room = GiveReward(c.what);
    // As in the game: with no room for it the chest stays shut, and can be opened once there is some.
    if (!room) return Log("drops: chest %u: we have no room for it (%u, %u), ours stays shut", c.chest, c.kind, c.what);
    Call<void(__fastcall*)(int, int)>(kChestSetOpen)(c.chest, 1);
    Log("drops: chest %u (%u, %u) from the other player", c.chest, c.kind, c.what);
    for (int i = 0; i < kActorCount; ++i) {  // it stands here too: an open one isn't there when a room is loaded
        const std::uintptr_t a = Exe() + kActors + static_cast<std::uintptr_t>(i) * kActorSize;
        const std::uintptr_t r = Here(a) ? FromHandle(Read<std::uint32_t>(a + kCharacter)) : 0;
        if (r && Read<std::int8_t>(r + kRecKind) == kKindChest && Read<std::int16_t>(r + kRecDrops) == c.chest)
            Call<void(__fastcall*)(std::uintptr_t, float)>(kFadeAway)(a, 12.0f);
    }
}

void TheyBought(const Bought& b) {
    int left = b.count;
    while (left && Call<int(__fastcall*)(int, int)>(kGiveItem)(b.item, kGaveToBag) != kGaveNothing) --left;
    Line(b.item, left < b.count ? kGaveToBag : kGaveNothing, !b.back);
    Log(b.back ? "shop: they have no room for item 0x%X x%d: we keep it" : "shop: the other player bought us item 0x%X x%d", b.item, b.count - left);
    if (!left || b.back) return;
    const Bought rest {b.item, static_cast<std::uint8_t>(left), 1};
    Tell(kBought, rest);
}

// What we missed of the story (kh1_late.hpp): all of it in one go, the first few with a line on the screen.
std::vector<LateOwed> g_owed;
bool Owns(const Given& g) {  // one of which there is only one
    const auto all = reinterpret_cast<const std::uint8_t*>(Read<std::uintptr_t>(Exe() + kCharacters));
    std::uint16_t w = static_cast<std::uint16_t>(g.what << 8);
    if (g.kind == kChestReward) {
        const auto rewards = Read<std::uintptr_t>(Exe() + kRewards);
        if (!rewards) return true;
        w = Read<std::uint16_t>(rewards + 2 * g.what);
    }
    const std::uint8_t what = w >> 8, whose = w >> 4 & 0xF;
    if ((w & 0xF) == 1) {
        const std::uint8_t* list = all + (whose < kCopyCharacters ? whose * kCopyOneCharacter + kCopyAbilities : kCopyShared);
        return std::any_of(list, list + kCopyAbilitiesCount, [&](std::uint8_t a) { return (a & 0x7F) == what; });
    }
    if (all[kBag + what]) return true;
    for (int c = 0; c < kCopyCharacters; ++c) {
        const std::uint8_t* one = all + c * kCopyOneCharacter;
        if (one[kWeaponWorn] == what || std::count(one + kCopyWorn, one + kCopyPockets + kCopyPocketsCount, what)) return true;
    }
    return false;
}
void PayOwed() {
    constexpr int kSaid = 5;
    int given = 0, taken = 0, had = 0;
    for (const LateOwed& o : g_owed) {
        if (!g_gifts.Late(o.gift, GetTickCount()) || (o.once && Owns(o.gift))) {
            ++had;
            continue;
        }
        g_quiet = given >= kSaid;
        TheyWereGiven(o.gift);
        ++(o.gift.count < 0 ? taken : given);
    }
    g_quiet = false;
    Log("drops: of the story we missed: %d given, %d handed over, %d we have", given, taken, had);
    g_owed.clear();
}

}  // namespace

void DropsLate(const std::uint8_t* before, const std::uint8_t* after) {
    if (!g_on) return;
    const auto more = OwedFor(before, after);
    g_owed.insert(g_owed.end(), more.begin(), more.end());
    if (!more.empty()) Log("drops: the story that came over gives %zu things", more.size());
}
void DropsLoaded() { g_owed.clear(), g_gifts.Loaded(); }

bool ChestOpens() {
    const std::uint32_t passed = GetTickCount() - g_chestAt;
    if (g_chestAt && (InScene() || passed > 8000 || (passed > 500 && !Read<std::uint32_t>(Exe() + kInCutscene)))) g_chestAt = 0;
    return g_chestAt != 0;
}

void DropsInit() {
    g_on = Hook(kDropFromList, reinterpret_cast<void*>(&HookDropList), reinterpret_cast<void**>(&g_dropList)) &&
           Hook(kDropFromRow, reinterpret_cast<void*>(&HookDropRow), reinterpret_cast<void**>(&g_dropRow)) &&
           Hook(kBreakDrops, reinterpret_cast<void*>(&HookBreak), reinterpret_cast<void**>(&g_break)) &&
           Hook(kThingGone, reinterpret_cast<void*>(&HookGone), reinterpret_cast<void**>(&g_gone)) &&
           Hook(kHandOver, reinterpret_cast<void*>(&HookHandOver), reinterpret_cast<void**>(&g_handOver)) &&
           Hook(kNearThing, reinterpret_cast<void*>(&HookNear), reinterpret_cast<void**>(&g_near)) &&
           Hook(kTakeOrb, reinterpret_cast<void*>(&HookTakeOrb), reinterpret_cast<void**>(&g_takeOrb)) &&
           Hook(kTakeBox, reinterpret_cast<void*>(&HookTakeBox), reinterpret_cast<void**>(&g_takeBox)) &&
           Hook(kFoundInThing, reinterpret_cast<void*>(&HookFound), reinterpret_cast<void**>(&g_found)) &&
           Hook(kScriptBag, reinterpret_cast<void*>(&HookScriptBag), reinterpret_cast<void**>(&g_scriptBag)) &&
           Hook(kScriptPockets, reinterpret_cast<void*>(&HookScriptPockets), reinterpret_cast<void**>(&g_scriptPockets)) &&
           Hook(kScriptReward, reinterpret_cast<void*>(&HookScriptReward), reinterpret_cast<void**>(&g_scriptReward)) &&
           Hook(kScriptDrop, reinterpret_cast<void*>(&HookScriptDrop), reinterpret_cast<void**>(&g_scriptDrop)) &&
           Hook(kScriptMunny, reinterpret_cast<void*>(&HookScriptMunny), reinterpret_cast<void**>(&g_scriptMunny)) &&
           Hook(kOpenChest, reinterpret_cast<void*>(&HookOpenChest), reinterpret_cast<void**>(&g_openChest));
    if (!g_on) return Log("drops: OFF: each player keeps what they pick up");
    if (!Hook(kDrawFound, reinterpret_cast<void*>(&HookDrawFound), reinterpret_cast<void**>(&g_drawFound)))
        Log("drops: what the other player finds has no name to it");
}

void DropsHeard(std::uint32_t kind, const void* data) {
    if (!g_on || g_news.size() >= 512) return;
    News n {kind};
    if (kind == kDropped) std::memcpy(&n.drop, data, sizeof(n.drop));
    if (kind == kTaken) std::memcpy(&n.taken, data, sizeof(n.taken));
    if (kind == kChestNews) std::memcpy(&n.chest, data, sizeof(n.chest));
    if (kind == kBought) std::memcpy(&n.bought, data, sizeof(n.bought));
    if (kind == kBroken) std::memcpy(&n.broken, data, sizeof(n.broken));
    if (kind == kSceneGave) {
        std::memcpy(&n.given, data, sizeof(n.given));
        if (Valid(n.given)) g_gifts.Theirs(n.given, GetTickCount());
        return;
    }
    if (kind == kDropped ? Valid(n.drop) : kind == kBroken ? Valid(n.broken) : kind == kTaken ? Valid(n.taken) : kind == kBought ? Valid(n.bought) : Valid(n.chest)) g_news.push_back(n);
}

void DropsCopied() { g_gifts.Copied(); }
void DropsContinued() {
    g_gifts.Continued(GetTickCount());
    // Picked up in this room while we lay in the Game Over menu, and not paid out yet: gone like all else from before.
    if (const Pose* them = LinkNewest(); them && (them->world << 8 | them->room) == PlaceNow())
        std::erase_if(g_news, [](const News& n) { return n.kind == kTaken; });
}

void DropsForget() { g_news.clear(), g_took.count = 0, g_things.Clear(), g_gifts.Clear(), g_scripts.Clear(), g_owed.clear(); }

// The barrel behind the crate in the Dive is put on the side its own game's player isn't: one of us would be hitting thin air on the
// other screen. The same side for both, the moment it appears.
void OneBarrel() {
    constexpr std::uint32_t kThatOne = 0x90000;
    constexpr float kSide = -9060;
    static std::uintptr_t done = 0;
    if (PlaceNow() != 2 || !FightTogether()) return void(done = 0);
    std::uintptr_t barrel = 0;
    for (int i = 0; i < kActorCount && !barrel; ++i) {
        const std::uintptr_t a = Exe() + kActors + static_cast<std::uintptr_t>(i) * kActorSize;
        if ((Read<std::uint32_t>(a) & 1) && Read<std::uint32_t>(a + kId) == kThatOne) barrel = a;
    }
    if (barrel && barrel != done && Read<float>(barrel + kPos) != kSide) {
        Write<float>(barrel + kPos, kSide);
        Log("drops: the barrel stands where the other player's does");
    }
    done = barrel;
}

void DropsFrame(const Pose& mine) {
    OneBarrel();
    static std::uint32_t told = 0;
    if (g_on && GetTickCount() - told >= 60) told = GetTickCount(), TellTaken();
    static int place = -1;
    if (place != PlaceNow() || !Read<std::uintptr_t>(Exe() + kSoraActor)) place = PlaceNow(), g_things.Clear(), g_scripts.Clear();  // a room as new
    if (g_on && mine.field) TellPicked();
    Given gift;
    while (g_on && g_gifts.Pay(PlaceNow(), mine.field && Sora(), GetTickCount(), &gift)) ForGood([&] { TheyWereGiven(gift); });
    if (!g_owed.empty() && mine.field && Sora()) ForGood(PayOwed);
    // In the field alone: a load or a scene has no floor to put anything on, and a menu's bag is a copy.
    while (g_on && !g_news.empty() && mine.field) {
        const std::uintptr_t sora = Sora();
        if (!sora) return;
        const News n = g_news.front();
        g_news.pop_front();
        if (n.kind == kTaken) {
            const Pose* them = LinkNewest();
            const auto took = [&] { for (int i = 0; i < n.taken.count; ++i) TheyTook(n.taken.taken[i], sora); };
            if (them && (them->world << 8 | them->room) == PlaceNow()) took();  // Continue starts this room again for both
            else ForGood(took);
        } else if (n.kind == kChestNews) ForGood([&] { TheyOpened(n.chest); });
        else if (n.kind == kBought) ForGood([&] { TheyBought(n.bought); });
        else if (n.kind == kBroken) TheyBroke(n.broken);
        else {
            g_books.Add(n.drop);
            if (n.drop.place == PlaceNow()) PutOut(n.drop);
        }
    }
}

}  // namespace kh1coop
