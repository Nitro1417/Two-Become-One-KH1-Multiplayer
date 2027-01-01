// Whom an enemy goes for. Most ask the game, which counts the other player in (docs/KH1_FEATURES.md). But many attacks, and some
// enemies altogether, ask for "party member 0": Sora, so always the player of the game that runs the room. Here each enemy
// takes one of the two for a while: the nearer one, now and then the other. The other game hears with each attack whom it is
// for (kh1_cast.cpp), and its copy of that attack goes for the same one.
#include <windows.h>

#include <map>

#include "kh1.hpp"

namespace kh1coop {
namespace {

using namespace game;

using CommandFn = void(__fastcall*)(std::uint32_t*);
CommandFn g_member = nullptr;

constexpr std::uint32_t kStaysMs = 8000;
constexpr int kOtherOneIn = 4;
bool g_on = false;
struct Choice {
    std::uint32_t id = 0, at = 0;
    bool them = false, told = false;
};
std::map<std::uintptr_t, Choice> g_choices;
std::uintptr_t g_thinks = 0;

std::uint32_t HandleOf(std::uintptr_t p) { return Call<std::uint32_t(__fastcall*)(std::uintptr_t)>(kHandleOf)(p); }
bool CanBeHit(std::uintptr_t a) { return a && Call<std::uint32_t(__fastcall*)(std::uintptr_t)>(kCanBeHit)(a); }
float Apart(std::uintptr_t a, std::uintptr_t b) {
    float d = 0;
    for (int i = 0; i < 12; i += 4) {
        const float v = Read<float>(a + kPos + i) - Read<float>(b + kPos + i);
        d += v * v;
    }
    return d;
}

bool Them(std::uintptr_t foe) {
    Choice& c = g_choices[foe];
    if (const auto id = Read<std::uint32_t>(foe + kId); c.id != id) c = Choice {id};
    if (!FightRuns()) return c.told ? c.them : true;  // an attack of the other game's enemy: its "Sora" is that game's
    const std::uintptr_t us = Read<std::uintptr_t>(Exe() + kSoraActor), them = PartnerActor();
    const Pose* peer = LinkNewest();
    const bool canUs = !Down() && CanBeHit(us), canThem = peer && peer->hp && peer->field && CanBeHit(them);
    if (canUs != canThem) return c.them = canThem;
    const std::uint32_t now = GetTickCount();
    if (c.at && now - c.at < kStaysMs) return c.them;
    c.at = now | 1;
    c.them = (Apart(foe, them) < Apart(foe, us)) != (std::rand() % kOtherOneIn == 0);
    return c.them;
}

void __fastcall HookMember(std::uint32_t* given) {
    if (g_on && !given[0] && g_thinks && PartnerActor() && FightTogether() && Them(g_thinks)) given[0] = HandleOf(PartnerActor());
    else g_member(given);
}

}  // namespace

PreyScope::PreyScope(std::uintptr_t foe) : before_(g_thinks) { g_thinks = foe; }
PreyScope::~PreyScope() { g_thinks = before_; }

bool PreyThem(std::uintptr_t foe) { return g_on && PartnerActor() && Them(foe); }
void PreyTold(std::uintptr_t foe, bool them) { g_choices[foe] = {Read<std::uint32_t>(foe + kId), GetTickCount() | 1, them, true}; }
void PreyInit() { g_on = Hook(kMember, reinterpret_cast<void*>(&HookMember), reinterpret_cast<void**>(&g_member)); }

}  // namespace kh1coop
