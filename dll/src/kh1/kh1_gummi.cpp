// Gummi flights together (KH2: gummi_flight). Each game flies its own copy of the course; the start waits for the other player
// if they take the same one, and their ship, as they built it, flies along here and is seen firing.
//
// What stands on a course is numbered in its file, so a number names the same enemy in both games. A hit goes over as that
// number and the kind of shot, and the game's own routine for a hit does the rest here: the damage, the score, the prize (each
// player's own, as in KH2). Their shots themselves are only effects here: nothing is hit twice. PAUSE: kh1_pause.cpp.
//
// The world map, the garage and the flight are one mode of the game (7), its screens a little script each. The flight's loads
// the course, then waits for that load: there we hold it a while longer. A ship is drawn from two things that stay in one
// place, the list of its blocks and the matrix it stands at, and what is drawn is worked out at once: so a second call with
// theirs in both places draws a second ship. Every block is in the game's own files, which a flight has loaded whole.
// GUMMI_TOGETHER=0 in kh1coop.ini turns it off.
#include <windows.h>
#include <intrin.h>

#include <cstring>
#include <iterator>

#include "kh1.hpp"
#include "kh1_gummi.hpp"
#include "kh1_screen.hpp"

namespace kh1coop {
namespace {

using namespace game;

constexpr std::uint32_t kFreshMs = 3000, kPartMs = 60, kAgainMs = 3000;
constexpr int kOrder = 0xC358;     // ours is drawn at 0xC351 to 0xC354, the next thing at 70000
constexpr int kShotEffects = 0x50;  // the effects a shot of the game's own has are below
constexpr float kFarOnCourse = 6000;  // further apart than that, and they aren't shown

using DrawShipFn = void(__fastcall*)(int);
using BusyFn = int(__fastcall*)(int);
using HitFn = std::int64_t(__fastcall*)(int, std::uintptr_t, int);
DrawShipFn g_draw = nullptr;
BusyFn g_busy = nullptr;
HitFn g_hit = nullptr;
void(__fastcall* g_aim)() = nullptr;
bool g_on = false, g_held = false;
bool g_flown = false;  // this flight has begun
bool g_loaded = false;  // its course is there
FlightPacket g_theirs {};
std::uint32_t g_theirsAt = 0;
bool g_heard = false;
ShipIn g_ship;
Design g_mine {};
StartWait g_wait;
float g_shown[4][4] = {};  // where their ship is drawn, eased
bool g_showing = false;
std::uint32_t g_heldSince = 0;
FirePacket g_fire {}, g_theirFire {};  // ours, theirs
std::uint32_t g_fireAt = 0;
HitsIn g_hits;
struct Seen { int which = -1, place = -1, effect = 0; } g_seen[kShotsSeen];

const FlightPacket* Theirs() { return g_heard && LinkNewest() && GetTickCount() - g_theirsAt < kFreshMs ? &g_theirs : nullptr; }
bool InMode() { return Read<std::uint32_t>(Exe() + kAppMode) == kModeGummi; }

Flight Stage() {
    if (!InMode()) return Flight::kNone;
    const int screen = Read<std::int32_t>(Exe() + kGummiScreen);
    if (screen == 1) return Flight::kMap;
    if (screen != 0) return Flight::kNone;
    if (Read<std::uint32_t>(Exe() + kShipThere) && Read<std::uintptr_t>(Exe() + kCourse)) return g_flown = true, Flight::kFlying;
    return g_flown ? Flight::kNone : g_loaded ? Flight::kReady : Flight::kLoading;  // the ship goes away before the flight's screen does
}

// The courses as the game numbers them (worldmap/route_*): each lies between a world and the rest of the map.
const wchar_t* CourseTo(int route) {
    static constexpr const wchar_t* kTo[] = {nullptr, nullptr, L"the islands", L"Traverse Town", L"Wonderland", L"Deep Jungle", L"Olympus Coliseum", L"Agrabah",
                                             L"Halloween Town", L"Atlantica", L"Neverland", L"Neverland", L"Hollow Bastion", L"End of the World",
                                             L"the warp hole", L"the warp hole", L"Hollow Bastion", L"Hollow Bastion", L"Hollow Bastion", L"Monstro", L"the pirate ship"};
    return route >= 0 && route < static_cast<int>(std::size(kTo)) ? kTo[route] : nullptr;
}

int Route() {
    const auto course = Read<std::uintptr_t>(Exe() + kCourse);
    return g_flown && course ? Read<std::int32_t>(course + kCourseRoute) : Read<std::int32_t>(Exe() + kFlightRoute);
}
int Point() { return Read<std::int32_t>(Exe() + kFlightPoint); }

bool Together() {
    const FlightPacket* t = Theirs();
    return t && t->stage == Flight::kFlying && Stage() == Flight::kFlying && t->route == Route() && !Read<std::int32_t>(Exe() + kGate);
}

// Of what a design from outside names, the game must have every block, or it reads through nothing.
bool Known(const Design& d) {
    for (int i = 0; i < d.Blocks(); ++i) {
        const int kind = d.Kind(i);
        if (kind < 1 || kind > kBlockKinds) return false;
        const auto row = Read<std::uintptr_t>(Exe() + kBlockTable) + (kind - 1) * kBlockRow;
        const int model = Read<std::int8_t>(row + 8);
        if (model < 0 || model >= kBlockModels) return false;
    }
    return true;
}

std::uint8_t Back() { return Read<std::uint32_t>(Read<std::uintptr_t>(Exe() + kCourse) + kCourseBack) != 0; }

// Where a point of the course lies, seen from where our ship is on it.
bool FromHere(float along, float (&out)[3]) {
    const auto course = Read<std::uintptr_t>(Exe() + kCourse);
    const auto path = course ? Read<std::uintptr_t>(course + kCoursePath) : 0;
    if (!path) return false;
    alignas(16) float p[4] = {};
    Call<void(__fastcall*)(float, float*, std::uintptr_t)>(kPathPoint)(along, p, path);
    float m[4][4];
    std::memcpy(m, reinterpret_cast<const void*>(course), sizeof(m));
    for (int j = 0; j < 3; ++j) out[j] = p[0] * m[0][j] + p[1] * m[1][j] + p[2] * m[2][j] + m[3][j];
    return std::isfinite(out[0]) && std::isfinite(out[1]) && std::isfinite(out[2]);
}

void DrawTheirs() {
    const FlightPacket* t = Theirs();
    const Design* d = t ? g_ship.Get(t->ship) : nullptr;
    float off[3];
    if (!d || t->stage != Flight::kFlying || t->route != Route() || !Known(*d) || !FromHere(t->along, off) ||
        std::fabs(off[0]) + std::fabs(off[1]) + std::fabs(off[2]) > kFarOnCourse)
        return void(g_showing = false);
    float to[4][4] = {};
    for (int i = 0; i < 3; ++i) std::memcpy(to[i], t->turned[i], sizeof(t->turned[i])), to[3][i] = t->at[i];
    if (t->back != Back()) TurnAbout(to);
    for (int i = 0; i < 3; ++i) to[3][i] += off[i];
    to[3][3] = 1;
    const float ease = g_showing ? 0.35f : 1.0f;
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) g_shown[i][j] += (to[i][j] - g_shown[i][j]) * ease;
    if (!g_showing) Log("gummi: their ship is here (%d blocks, %.0f %.0f %.0f from ours on the course)", d->Blocks(), off[0], off[1], off[2]);
    g_showing = true;

    static std::uint8_t kept[sizeof(Design)];
    const auto ship = Exe() + kShipBlocks, at = Exe() + kShipAt, alpha = Exe() + kShipAlpha;
    float keptAt[4][4];
    const auto size = static_cast<std::size_t>(d->Size());
    std::memcpy(kept, reinterpret_cast<const void*>(ship), size);
    std::memcpy(keptAt, reinterpret_cast<const void*>(at), sizeof(keptAt));
    const float keptAlpha = Read<float>(alpha);
    std::memcpy(reinterpret_cast<void*>(ship), d->bytes, size);
    std::memcpy(reinterpret_cast<void*>(at), g_shown, sizeof(g_shown));
    Write<float>(alpha, t->alpha);
    g_draw(kOrder);
    Write<float>(alpha, keptAlpha);
    std::memcpy(reinterpret_cast<void*>(at), keptAt, sizeof(keptAt));
    std::memcpy(reinterpret_cast<void*>(ship), kept, size);
}

// ---- what they hit, and their shots

std::int64_t __fastcall HookHit(int object, std::uintptr_t matrix, int shot) {
    const std::int64_t r = g_hit(object, matrix, shot);
    if (r >= 2 && shot > 0 && shot <= kBlockKinds) g_fire.hit[g_fire.hits++ % kHitsKept] = {static_cast<std::int16_t>(object), static_cast<std::uint8_t>(shot)};
    return r;
}

// Only what is there in our game too: whoever flies far behind still finds their own enemies.
void TakeHit(const Hit& h) {
    if (h.object < 0 || !h.shot || h.shot > kBlockKinds) return;
    const auto there = Call<std::uintptr_t(__fastcall*)(int)>(kObjectThere)(h.object);
    if (!there || Read<std::uint32_t>(there) - 2 > 1) return;
    const std::int64_t r = g_hit(h.object, there + 0x30, h.shot);
    static int told = 0;
    if (r >= 2 && told < 20) ++told, Log("gummi: they %s %d", r == 3 ? "shot down" : "hit", h.object);
}

void EndShot(Seen& s, bool flying) {
    if (flying && s.place >= 0) Call<void(__fastcall*)(int)>(kEndEffect)(s.place);
    s = Seen {};
}

void ShowShots(bool together) {
    const FlightPacket* t = Theirs();
    float off[3];
    const bool show = together && GetTickCount() - g_fireAt < 250 && FromHere(t->along, off) && std::fabs(off[0]) + std::fabs(off[1]) + std::fabs(off[2]) < kFarOnCourse;
    const int n = show ? g_theirFire.shots : 0;
    for (Seen& s : g_seen) {
        bool on = false;
        for (int i = 0; i < n; ++i) on |= g_theirFire.shot[i].which == s.which && g_theirFire.shot[i].effect == s.effect;
        if (s.which >= 0 && !on) EndShot(s, true);
    }
    for (int i = 0; i < n; ++i) {
        const ShotSeen& in = g_theirFire.shot[i];
        alignas(16) float m[4][4], size[4];
        UnpackShot(in, m);
        if (t->back != Back()) TurnAbout(m);
        for (int k = 0; k < 3; ++k) m[3][k] += off[k];
        Seen* mine = nullptr;
        for (Seen& s : g_seen)
            if (s.which == in.which) mine = &s;
        if (mine) {
            Call<void(__fastcall*)(int, const void*)>(kMoveEffect)(mine->place, m);
            continue;
        }
        for (Seen& s : g_seen)
            if (s.which < 0) mine = &s;
        const auto file = Read<std::uintptr_t>(Exe() + kFlightEffects);
        if (!mine || !file) break;
        for (float& v : size) v = in.size / 32.0f;
        size[3] = 1;
        const int place = Call<int(__fastcall*)(int, int, const void*, const void*, std::uintptr_t)>(kShowEffect)(in.effect, 2000, m, size, file);
        if (place < 0 || place > 0xFF) break;
        Call<void(__fastcall*)(int)>(kKeepEffect)(place);
        Write<std::uint32_t>(Read<std::uintptr_t>(Exe() + kEffectPlaces) + place * 0x48 + 0x3C, 0);
        *mine = {in.which, place, in.effect};
    }
}

// Inside the flight's own step, where the game itself deals out hits and effects.
void __fastcall HookAim() {
    g_aim();
    const bool together = Together();
    if (g_theirFire.magic) g_hits.Heard(g_theirFire, together && g_theirFire.route == Route(), TakeHit);
    ShowShots(together);
}

// Only effects the flight's file has: the game's own shots are below 0x50 there.
void SayFire() {
    static std::uint16_t number = 0;
    g_fire.magic = kFireMagic, g_fire.version = kVersion, g_fire.number = ++number, g_fire.route = static_cast<std::int16_t>(Route()), g_fire.shots = 0;
    for (int i = 0; i < kShotCount && g_fire.shots < kShotsSeen; ++i) {
        const std::uintptr_t s = Exe() + kShots + i * kShotSize;
        const int effect = Read<std::int16_t>(s + 0xC);
        if (!Read<std::uint8_t>(s) || Read<std::int16_t>(s + 0xE) < 0 || effect < 0 || effect >= kShotEffects) continue;
        float m[4][4];
        std::memcpy(m, reinterpret_cast<const void*>(s + 0x20), sizeof(m));
        bool fine = true;
        for (const auto& row : m)
            for (float v : row) fine &= std::isfinite(v);
        if (fine) g_fire.shot[g_fire.shots++] = PackShot(i, effect, Read<float>(s + 0x70), m);
    }
    LinkSend(&g_fire, sizeof(g_fire));
}

// The room for what a frame draws is made for one ship: theirs goes in only where twice what it should need is left.
constexpr int kRooms = 5;
constexpr std::uint32_t kRoomSize[kRooms] = {0x40000, 0x80000, 0x10000, 0x8000, 0x40000};

void Places(std::uintptr_t room, std::uintptr_t (&at)[kRooms]) {
    for (int i = 0; i < kRooms; ++i) at[i] = Read<std::uintptr_t>(room + 8 * i);
}

bool RoomFor(std::uintptr_t room, const std::uintptr_t (&before)[kRooms], int ours, int theirs) {
    std::uintptr_t after[kRooms];
    Places(room, after);
    const std::uintptr_t starts = Exe() + kDrawStarts + (Read<std::uint32_t>(room + 4000) & 1) * 0x30;
    if (after[1] <= before[1]) return false;  // ours isn't drawn now either
    for (int i = 0; i < kRooms; ++i) {
        const auto start = Read<std::uintptr_t>(starts + 8 * i), end = start + kRoomSize[i];
        if (after[i] <= before[i]) continue;
        if (after[i] < start || after[i] >= end) return false;
        const std::uintptr_t need = (after[i] - before[i]) * theirs / ours + 0x200;
        if (need * 2 > end - after[i]) return false;
    }
    return true;
}

void __fastcall HookDrawShip(int order) {
    const auto room = Read<std::uintptr_t>(Exe() + kDrawRoom);
    std::uintptr_t before[kRooms] = {};
    if (room) Places(room, before);
    g_draw(order);
    const int ours = Read<std::int32_t>(Exe() + kShipBlocks);
    const Design* d = Theirs() ? g_ship.Get(g_theirs.ship) : nullptr;
    if (!d || !room || ours < 1 || !RoomFor(room, before, ours, d->Blocks())) return void(g_showing = false);
    DrawTheirs();
}

int __fastcall HookBusy(int task) {
    const int busy = g_busy(task);
    const auto from = reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - Exe();
    if (from != kLoadAsked && from != kLoadAskedAgain) return busy;
    if (from == kLoadAsked) g_flown = false;
    g_loaded = !busy;
    const std::uint32_t now = GetTickCount();
    const bool hold = !busy && g_wait.Holds(Theirs(), Route(), Point(), now);
    if (hold && !g_held) g_heldSince = now, Log("gummi: the start waits for them");
    if (!hold && g_held) Log("gummi: off after %u ms", now - g_heldSince);
    g_held = hold;
    return hold ? 1 : busy;
}

void SayShip(std::uint32_t nowMs) {
    static std::uint32_t saidMs = 0;
    static int part = 0;
    const int blocks = Read<std::int32_t>(Exe() + kShipBlocks);
    if (blocks < 1 || blocks > kMaxBlocks) return;
    if (nowMs - saidMs < (part ? kPartMs : kAgainMs) && saidMs) return;
    if (!part) std::memcpy(g_mine.bytes, reinterpret_cast<const void*>(Exe() + kShipBlocks), static_cast<std::size_t>(kShipHead + blocks * kBlockSize));
    if (!g_mine.Fits()) return void(part = 0);
    const ShipPacket p = PartOf(g_mine, part);
    LinkSend(&p, sizeof(p));
    saidMs = nowMs, part = (part + 1) % PartsOf(g_mine.Blocks());
}

}  // namespace

bool GummiHeard(const void* data, int len) {
    std::uint32_t magic;
    if (len < 4 || (std::memcpy(&magic, data, 4), magic != kFlightMagic && magic != kShipMagic && magic != kFireMagic)) return false;
    if (magic == kFireMagic) {
        FirePacket p;
        if (len != sizeof(p)) return true;
        std::memcpy(&p, data, sizeof(p));
        if (p.version != kVersion || p.shots > kShotsSeen) return true;
        if (g_theirFire.magic && GetTickCount() - g_fireAt < kFreshMs && static_cast<std::int16_t>(p.number - g_theirFire.number) <= 0) return true;
        for (int i = 0; i < p.shots; ++i)
            if (p.shot[i].effect >= kShotEffects) return true;
        g_theirFire = p, g_fireAt = GetTickCount();
        return true;
    }
    if (magic == kShipMagic) {
        if (len == sizeof(ShipPacket)) {
            ShipPacket p;
            std::memcpy(&p, data, sizeof(p));
            g_ship.Heard(p);
        }
        return true;
    }
    if (len != sizeof(FlightPacket)) return true;
    FlightPacket p;
    std::memcpy(&p, data, sizeof(p));
    if (!GoodFlight(p) || (g_heard && GetTickCount() - g_theirsAt < kFreshMs && static_cast<std::int16_t>(p.number - g_theirs.number) <= 0)) return true;
    g_theirs = p, g_theirsAt = GetTickCount(), g_heard = true;
    return true;
}

void GummiFrame(std::uint32_t nowMs) {
    if (!g_on) return;
    static std::uint16_t number = 0;
    static Flight last = Flight::kNone;
    const Flight stage = Stage();
    if (stage == Flight::kMap || stage == Flight::kNone) g_wait.Clear(), g_held = g_loaded = false;
    if (stage == Flight::kMap) g_flown = false;
    if (stage != last) Log("gummi: %s", stage == Flight::kNone ? "no flight" : stage == Flight::kMap ? "the world map" : stage == Flight::kLoading ? "a course loads" : stage == Flight::kReady ? "ready" : "off");
    static Flight theirLast = Flight::kNone;
    const FlightPacket* t = Theirs();
    if (const Flight theirs = t ? t->stage : Flight::kNone; theirs != theirLast) Log("gummi: they: %s, route %X", theirs == Flight::kNone ? "no flight" : theirs == Flight::kMap ? "the world map" : theirs == Flight::kLoading ? "a course loads" : theirs == Flight::kReady ? "ready" : "off", t ? t->route : 0), theirLast = theirs;
    const bool over = stage != last;
    if (stage != Flight::kFlying)
        for (Seen& s : g_seen) EndShot(s, false);  // the flight takes its effects away by itself
    if (!LinkNewest()) g_hits.Clear(), g_theirFire.magic = 0;
    last = stage;
    if (!LinkNewest() || (stage == Flight::kNone && !over)) return;
    FlightPacket p {};
    p.magic = kFlightMagic, p.version = kVersion, p.stage = stage, p.number = ++number;
    p.route = static_cast<std::int16_t>(Route()), p.point = static_cast<std::int16_t>(Point());
    if (stage == Flight::kFlying) {
        SayShip(nowMs);
        float at[4][4];
        std::memcpy(at, reinterpret_cast<const void*>(Exe() + kShipAt), sizeof(at));
        for (int i = 0; i < 3; ++i) std::memcpy(p.turned[i], at[i], sizeof(p.turned[i])), p.at[i] = at[3][i];
        p.alpha = (std::min)(1.0f, (std::max)(0.0f, Read<float>(Exe() + kShipAlpha)));
        p.along = Read<float>(Read<std::uintptr_t>(Exe() + kCourse) + kCourseAlong);
        p.back = Back();
        p.ship = g_mine.Fits() ? g_mine.Sum() : 0;
        p.hp = static_cast<std::uint8_t>(std::clamp(Read<std::int32_t>(Exe() + kShipHp), 0, 255)), p.maxHp = static_cast<std::uint8_t>(std::clamp(Read<std::int32_t>(Exe() + kShipMaxHp), 0, 255));
    }
    if (GoodFlight(p)) LinkSend(&p, sizeof(p));
    if (stage == Flight::kFlying) SayFire();
}

// Their ship's HP, in the corner the game leaves empty. Only while the game draws.
void GummiDraw() {
    constexpr float kLeft = 22, kTop = 414, kWide = 92, kHigh = 7;
    if (!g_on || !Together() || FlightPaused()) return;
    const FlightPacket& t = *Theirs();
    if (!t.maxHp) return;
    const float part = HpPart(t.hp, t.maxHp);
    PictureFill(kLeft - 1.5f, kTop - 2, kLeft + kWide + 1.5f, kTop + kHigh + 2, 0x80201810);
    if (part > 0) PictureFill(kLeft, kTop, kLeft + kWide * part, kTop + kHigh, HpColour(part));
    PictureLetters(PeerName(), kLeft + kWide / 2, kTop - 11, 14, 0x80F0F0F0);
}

bool FlyingTogether() { return g_on && Together(); }

bool GummiScreen(Screen* s) {
    if (!g_on || !InMode()) return false;
    const FlightPacket* t = Theirs();
    if (t && (t->stage == Flight::kLoading || t->stage == Flight::kReady) && Stage() == Flight::kMap && CourseTo(t->route)) {
        s->kind = Screen::kWait, s->low = s->onMap = true;
        std::swprintf(s->title, 80, L"%hs takes the route by %ls", PeerName(), CourseTo(t->route));
        std::swprintf(s->line, 80, L"Choose the same one to fly together");
        return true;
    }
    if (!g_held || GetTickCount() - g_heldSince < 500) return false;
    s->kind = Screen::kWait;
    std::swprintf(s->title, 80, t && t->stage == Flight::kMap ? L"Waiting to see if %hs comes along" : L"Waiting on %hs to load in", PeerName());
    std::swprintf(s->line, 80, t && t->stage == Flight::kMap ? L"They can choose the same world to fly with you" : L"You'll take off together");
    return true;
}

void GummiInit() {
    char v[8] = {};
    if (Setting("GUMMI_TOGETHER", v, sizeof(v)) && v[0] == '0') return;
    g_on = Hook(kDrawShip, reinterpret_cast<void*>(&HookDrawShip), reinterpret_cast<void**>(&g_draw)) &&
           Hook(kTaskBusy, reinterpret_cast<void*>(&HookBusy), reinterpret_cast<void**>(&g_busy));
    if (g_on && !(Hook(kObjectHit, reinterpret_cast<void*>(&HookHit), reinterpret_cast<void**>(&g_hit)) &&
                  Hook(kFlightAim, reinterpret_cast<void*>(&HookAim), reinterpret_cast<void**>(&g_aim))))
        Log("gummi: what they hit isn't shared");
    if (!g_on) Log("gummi: OFF: each flies alone");
}

}  // namespace kh1coop
