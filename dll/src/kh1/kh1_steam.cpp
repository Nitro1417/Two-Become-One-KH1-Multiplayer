// No Steam achievements in co-op, as in the KH2 mod (its kh2coop.cpp): unlocks, progress messages and the statistics some hang on
// are answered "done" without reaching Steam. A single player game counts as always; ACHIEVEMENTS=1 allows them in co-op too.
// The places in Steam's table are those the game's own steam_api64.dll jumps to (SteamAPI_ISteamUserStats_...).
#include <windows.h>

#include "kh1.hpp"
#include "kh1_steam.hpp"

namespace kh1coop {
namespace {

constexpr char kStats[] = "STEAMUSERSTATS_INTERFACE_VERSION012";
constexpr int kSetFloat = 0x18 / 8, kSetInt = 0x20 / 8, kSetAverage = 0x28 / 8, kUnlock = 0x38 / 8, kProgress = 0x68 / 8;
constexpr int kTable = 64;  // Steam's has 45

using GetFn = void*(__cdecl*)(std::int32_t, const char*);
GetFn g_get = nullptr;
void* g_steams[kTable];
void* g_ours[kTable];
int g_said = 0;

bool Blocked(const char* what, const char* name) {
    if (!CoopOn()) return false;
    if (g_said < 40) ++g_said, Log("achievements: %s \"%s\" doesn't count: co-op", what, name ? name : "?");
    return true;
}
template <typename... A>
bool Steams(int place, void* self, A... a) {
    return reinterpret_cast<bool(__fastcall*)(void*, A...)>(g_steams[place])(self, a...);
}
bool __fastcall SetFloat(void* self, const char* name, float v) { return Blocked("statistic", name) || Steams(kSetFloat, self, name, v); }
bool __fastcall SetInt(void* self, const char* name, std::int32_t v) { return Blocked("statistic", name) || Steams(kSetInt, self, name, v); }
bool __fastcall SetAverage(void* self, const char* name, float n, double t) { return Blocked("statistic", name) || Steams(kSetAverage, self, name, n, t); }
bool __fastcall Unlock(void* self, const char* name) { return Blocked("achievement", name) || Steams(kUnlock, self, name); }
bool __fastcall Progress(void* self, const char* name, std::uint32_t now, std::uint32_t most) {
    return Blocked("progress of", name) || Steams(kProgress, self, name, now, most);
}

void* __cdecl HookGet(std::int32_t user, const char* version) {
    void* const it = g_get(user, version);
    if (it && version && std::strncmp(version, kStats, sizeof(kStats) - 4) == 0) StatsGiven(it, version);
    return it;
}

}  // namespace

void StatsGiven(void* stats, const char* version) {
    if (std::strcmp(version, kStats) != 0) return Log("achievements: %s isn't known: they count as always", version);
    void**& table = *static_cast<void***>(stats);
    if (table == g_ours) return;
    std::memcpy(g_steams, table, sizeof(g_steams));
    std::memcpy(g_ours, table, sizeof(g_ours));
    g_ours[kSetFloat] = reinterpret_cast<void*>(&SetFloat), g_ours[kSetInt] = reinterpret_cast<void*>(&SetInt);
    g_ours[kSetAverage] = reinterpret_cast<void*>(&SetAverage);
    g_ours[kUnlock] = reinterpret_cast<void*>(&Unlock), g_ours[kProgress] = reinterpret_cast<void*>(&Progress);
    table = g_ours;
    Log("achievements: off while co-op is on");
}

void AchievementsInit() {
    char v[8];
    if (Setting("ACHIEVEMENTS", v, sizeof(v)) && v[0] == '1') return Log("achievements: count in co-op too (ACHIEVEMENTS=1)");
    // Ours is only asked once the game goes on, on this thread.
    g_get = reinterpret_cast<GetFn>(PatchImport("steam_api64.dll", "SteamInternal_FindOrCreateUserInterface", 0, reinterpret_cast<void*>(&HookGet)));
    Log(g_get ? "achievements: will be off while co-op is on" : "achievements: NOT blocked: the game doesn't ask Steam as expected");
}

}  // namespace kh1coop
