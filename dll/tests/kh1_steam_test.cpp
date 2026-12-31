// kh1_steam.cpp against a stand-in for Steam: nothing reaches it in co-op, everything does in a single player game.
#include <cstdarg>
#include <cstdio>
#include <cstring>

#include "../src/kh1/kh1.hpp"
#include "../src/kh1/kh1_steam.hpp"

namespace {
bool g_coop = true, g_allowed = false;
int g_reached[64], g_failures = 0;
void* (__cdecl* g_hook)(std::int32_t, const char*) = nullptr;
void Check(bool ok, const char* what) { std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what), g_failures += !ok; }
template <int kAt>
bool __fastcall Slot() { return ++g_reached[kAt], true; }
template <int... kAt>
void Fill(void** t, std::integer_sequence<int, kAt...>) { ((t[kAt] = reinterpret_cast<void*>(&Slot<kAt>)), ...); }
void* g_table[64];
void** g_stats = g_table;
void** g_other = g_table;
void* __cdecl Get(std::int32_t, const char* version) { return std::strstr(version, "STATS") ? &g_stats : &g_other; }
template <typename... A>
bool Ask(int at, A... a) { return reinterpret_cast<bool(__fastcall*)(void*, A...)>(g_stats[at])(&g_stats, a...); }
int All() {
    std::memset(g_reached, 0, sizeof(g_reached));
    const bool done = Ask(3, "s", 1.0f) & Ask(4, "s", 1) & Ask(5, "s", 1.0f, 2.0) & Ask(7, "a") & Ask(13, "a", 1u, 2u);
    int n = 0;
    for (const int at : {3, 4, 5, 7, 13}) n += g_reached[at];
    return done ? n : -1;
}
}  // namespace

namespace kh1coop {
void Log(const char* fmt, ...) {
    va_list a;
    va_start(a, fmt), std::printf("      "), std::vprintf(fmt, a), std::puts(""), va_end(a);
}
bool CoopOn() { return g_coop; }
bool Setting(const char*, char* out, unsigned) { return out[0] = '1', g_allowed; }
void* PatchImport(const char*, const char*, std::uint16_t, void* to) { return g_hook = reinterpret_cast<decltype(g_hook)>(to), reinterpret_cast<void*>(&Get); }
}  // namespace kh1coop

int main() {
    using namespace kh1coop;
    Fill(g_table, std::make_integer_sequence<int, 64>());
    g_allowed = true, AchievementsInit();
    Check(!g_hook, "ACHIEVEMENTS=1: left alone");
    g_allowed = false, AchievementsInit();
    Check(g_hook && g_hook(1, "SteamInput006") == &g_other && g_other == g_table, "something else of Steam's: as it is");
    Check(g_hook(1, "STEAMUSERSTATS_INTERFACE_VERSION013") == &g_stats && g_stats == g_table, "an unknown version: left alone");
    Check(g_hook(1, "STEAMUSERSTATS_INTERFACE_VERSION012") == &g_stats && g_stats != g_table, "the one the game asks for: ours");
    g_hook(1, "STEAMUSERSTATS_INTERFACE_VERSION012");
    Check(All() == 0, "co-op: nothing reaches Steam, the game hears it is done");
    Check(Ask(10) && Ask(6, "a") && g_reached[10] == 1 && g_reached[6] == 1, "reading and storing does");
    g_coop = false;
    Check(All() == 5, "single player: all of it does, once");
    std::puts(g_failures ? "FAILED" : "PASS");
    return g_failures != 0;
}
