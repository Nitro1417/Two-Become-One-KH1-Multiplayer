// Runs kh1coop.dll against KH1's real code without starting the game: the exe is mapped as data (its own start never
// runs, so no window, no Steam, no input), a Sora is put in its actor table, and the game's file loader is answered from
// a folder of extracted files. The functions the DLL hooks and calls are the game's own.
//   kh1_harness.exe <KINGDOM HEARTS FINAL MIX.exe> <kh1coop.dll> <folder with .mdls/.mset> <seconds> [x]
// With KH1_SLOTS=<hex,hex,...> Sora plays those motions, two seconds each, instead of standing, running and hitting.
// With KH1_ROAM=host or friend (two of them, linked): F6, loading together and the messages instead of the character.
// kh1coop.ini next to this program sets the DLL up, as next to the game. Exit 0 = the partner stood there and moved.
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>

#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <string>
#include <vector>

#include "../src/kh1/kh1_game.hpp"

using namespace kh1coop::game;

namespace {
std::uintptr_t g_exe;
std::string g_folder;
using LoadedFn = void(__fastcall*)(std::uint32_t, std::uint64_t, std::uintptr_t);
struct Job {
    std::string file;
    std::uintptr_t to;
    LoadedFn done;
};
std::deque<Job> g_jobs;
std::uintptr_t g_packages[4];
std::uint8_t g_package[0x680];

template <typename T>
T& At(std::uintptr_t a) { return *reinterpret_cast<T*>(a); }

std::uint32_t __fastcall QueueLoad(const char* file, std::uintptr_t to, LoadedFn done, std::uint32_t) {
    g_jobs.push_back({file, to, done});
    return 0;
}

void RunJob() {
    if (g_jobs.empty()) return;
    const Job job = g_jobs.front();
    g_jobs.pop_front();
    std::FILE* f = nullptr;
    if (fopen_s(&f, (g_folder + "\\" + job.file).c_str(), "rb") != 0) return std::printf("no file %s\n", job.file.c_str()), void();
    const std::size_t n = std::fread(reinterpret_cast<void*>(job.to), 1, 0x800000, f);
    std::fclose(f);
    std::printf("loaded %s: %zu bytes\n", job.file.c_str(), n);
    if (job.file.ends_with(".mdls")) {
        g_packages[1] = reinterpret_cast<std::uintptr_t>(g_package);
        At<std::uint32_t>(g_packages[1] + 0x640) = static_cast<std::uint32_t>(n);
        At<std::uintptr_t>(g_packages[1] + 0x658) = job.to;
    }
    job.done(static_cast<std::uint32_t>(n), 0, job.to);
}

// KH1_WATCH=<offset>: says who writes there (a hardware breakpoint), the last 40 times before a fault.
std::uintptr_t g_writers[40];
unsigned g_writes = 0;
void Watch(std::uintptr_t address) {
    struct Arg { HANDLE thread; std::uintptr_t address; } arg {nullptr, address};
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &arg.thread, 0, FALSE, DUPLICATE_SAME_ACCESS);
    HANDLE helper = CreateThread(nullptr, 0, [](void* p) -> DWORD {
        auto* a = static_cast<Arg*>(p);
        SuspendThread(a->thread);
        alignas(16) CONTEXT c {};
        c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
        GetThreadContext(a->thread, &c);
        c.Dr0 = a->address;
        c.Dr7 = 1 | 0xD << 16;  // on, writes, 4 bytes
        SetThreadContext(a->thread, &c);
        ResumeThread(a->thread);
        return 0;
    }, &arg, 0, nullptr);
    WaitForSingleObject(helper, INFINITE);
}

LONG CALLBACK Fault(EXCEPTION_POINTERS* e) {
    const auto at = reinterpret_cast<std::uintptr_t>(e->ExceptionRecord->ExceptionAddress);
    if (e->ExceptionRecord->ExceptionCode == EXCEPTION_SINGLE_STEP) {
        g_writers[g_writes++ % 40] = at;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    for (unsigned i = g_writes > 40 ? g_writes - 40 : 0; i < g_writes; ++i)
        std::printf("  written before exe+0x%llX\n", static_cast<unsigned long long>(g_writers[i % 40] - g_exe));
    std::printf("FAULT 0x%lX at %s0x%llX touching 0x%llX\n", e->ExceptionRecord->ExceptionCode,
                at - g_exe < kImageSize ? "exe+" : "", static_cast<unsigned long long>(at - g_exe < kImageSize ? at - g_exe : at),
                static_cast<unsigned long long>(e->ExceptionRecord->ExceptionInformation[1]));
    // the calls it came through, as far as return addresses on the stack tell
    const auto* sp = reinterpret_cast<const std::uintptr_t*>(e->ContextRecord->Rsp);
    for (int i = 0, shown = 0; i < 400 && shown < 14; ++i)
        if (sp[i] - g_exe - 0x1000 < 0x3AF000) std::printf("  exe+0x%llX\n", static_cast<unsigned long long>(sp[i] - g_exe)), ++shown;
    std::fflush(stdout);
    TerminateProcess(GetCurrentProcess(), 3);
    return EXCEPTION_CONTINUE_SEARCH;
}

// The game's memory pool is still a sane list? Says after which step it wasn't, and where the bad link sits.
void CheckPool(const char* after) {
    const std::uintptr_t first = g_exe + 0x2B9C260, end = g_exe + 0x2BA1268;
    std::uintptr_t link = g_exe + 0x2B9C280;
    for (int i = 0; i < 600; ++i) {
        const std::uintptr_t node = At<std::uintptr_t>(link);
        if (!node) return;
        if (node < first || node >= end) {
            std::printf("POOL broken after %s: link exe+0x%llX = 0x%llX\n", after,
                        static_cast<unsigned long long>(link - g_exe), static_cast<unsigned long long>(node));
            RaiseException(EXCEPTION_ACCESS_VIOLATION, 0, 2, std::array<ULONG_PTR, 2> {0, node}.data());
        }
        link = node + 0x20;
    }
}

// The exe's imports, from Windows' own DLLs only; any other one stops the test where it is called.
void ResolveImports() {
    const auto* nt = &At<IMAGE_NT_HEADERS>(g_exe + At<IMAGE_DOS_HEADER>(g_exe).e_lfanew);
    auto* d = &At<IMAGE_IMPORT_DESCRIPTOR>(g_exe + nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
    for (; d->Name; ++d) {
        HMODULE m = LoadLibraryExA(reinterpret_cast<const char*>(g_exe + d->Name), nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        auto* names = &At<IMAGE_THUNK_DATA>(g_exe + (d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk));
        auto* slots = &At<IMAGE_THUNK_DATA>(g_exe + d->FirstThunk);
        for (; names->u1.AddressOfData; ++names, ++slots) {
            FARPROC p = nullptr;
            if (m) p = IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)
                    ? GetProcAddress(m, reinterpret_cast<const char*>(IMAGE_ORDINAL(names->u1.Ordinal)))
                    : GetProcAddress(m, At<IMAGE_IMPORT_BY_NAME>(g_exe + names->u1.AddressOfData).Name);
            slots->u1.Function = p ? reinterpret_cast<std::uintptr_t>(p) : 0xDEAD0000;
        }
    }
}

// ---- F6, loading together and the messages (KH1_ROAM=host or friend; KH1_SYNC = when both start, Unix time in ms) ----
bool g_f6 = false;
SHORT WINAPI FakeKey(int k) { return k == VK_F6 && g_f6 ? static_cast<SHORT>(0x8000) : 0; }
HWND WINAPI FakeFront() { return reinterpret_cast<HWND>(1); }
DWORD WINAPI FakeOwner(HWND, DWORD* pid) { return *pid = GetCurrentProcessId(), 1; }

// No real key is pressed and no window is touched: the DLL's own imports are answered here.
void FakeKeyboard(HMODULE dll) {
    const auto base = reinterpret_cast<std::uintptr_t>(dll);
    const auto* nt = &At<IMAGE_NT_HEADERS>(base + At<IMAGE_DOS_HEADER>(base).e_lfanew);
    auto* d = &At<IMAGE_IMPORT_DESCRIPTOR>(base + nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
    for (; d->Name; ++d) {
        auto* names = &At<IMAGE_THUNK_DATA>(base + d->OriginalFirstThunk);
        auto* slots = &At<IMAGE_THUNK_DATA>(base + d->FirstThunk);
        for (; names->u1.AddressOfData; ++names, ++slots) {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;
            const char* name = At<IMAGE_IMPORT_BY_NAME>(base + names->u1.AddressOfData).Name;
            const std::uintptr_t to = !std::strcmp(name, "GetAsyncKeyState") ? reinterpret_cast<std::uintptr_t>(&FakeKey)
                                    : !std::strcmp(name, "GetForegroundWindow") ? reinterpret_cast<std::uintptr_t>(&FakeFront)
                                    : !std::strcmp(name, "GetWindowThreadProcessId") ? reinterpret_cast<std::uintptr_t>(&FakeOwner) : 0;
            DWORD old;
            if (to && VirtualProtect(slots, 8, PAGE_READWRITE, &old)) slots->u1.Function = to;
        }
    }
}

ULONGLONG UnixMs() {
    FILETIME f;
    GetSystemTimeAsFileTime(&f);
    return ((static_cast<ULONGLONG>(f.dwHighDateTime) << 32 | f.dwLowDateTime) - 116444736000000000ull) / 10000;
}

int g_bad = 0;
void Expect(bool ok, const char* what, double value = 0) {
    std::printf("%s: %s (%.2f)\n", ok ? "ok  " : "FAIL", what, value);
    g_bad += !ok;
}

bool Queued(std::uintptr_t task) {  // in the game's own task list
    for (std::uintptr_t t = At<std::uintptr_t>(g_exe + 0x2867390); t; t = At<std::uintptr_t>(t + 8))
        if (At<std::uintptr_t>(t + 0x10) == g_exe + task) return true;
    return false;
}

std::string BoxText() {
    std::string s;
    for (int field : {kBoxTitle, kBoxLine1, kBoxLine1 + 8}) {
        const auto* p = At<const std::uint8_t*>(g_exe + kBoxes + field);
        for (; p && *p; ++p) s += *p == 1 ? ' ' : *p >= 0x45 ? static_cast<char>('a' + *p - 0x45) : static_cast<char>(*p >= 0x2B ? 'A' + *p - 0x2B : '0' + *p - 0x21);
        s += '|';
    }
    return s;
}

int Roam(bool host, HMODULE dll) {
    FakeKeyboard(dll);
    // The rest of the load's last step needs a whole room: done at once, after the game's own check and our wait.
    const std::uint8_t done[] = {0xB8, 4, 0, 0, 0, 0x48, 0x83, 0xC4, 0x78, 0xC3};  // mov eax, 4; add rsp, 0x78; ret
    const std::uintptr_t after = g_exe + kLoadEnd.at + 0x30;
    std::memcpy(reinterpret_cast<void*>(after), done, sizeof(done));
    FlushInstructionCache(GetCurrentProcess(), nullptr, 0);
    auto loadEnd = reinterpret_cast<std::uint64_t (*)()>(g_exe + kLoadEnd.at);
    auto u32 = [](std::uintptr_t a) -> std::uint32_t& { return At<std::uint32_t>(g_exe + a); };

    static std::uint32_t entrances[8][kEntranceSize / 4];
    for (int i = 0; i < 8; ++i) entrances[i][0] = i / 2 + 1;  // rooms 1 1 2 2 3 3 4 4
    At<std::uintptr_t>(g_exe + kEntrances) = reinterpret_cast<std::uintptr_t>(entrances);
    static std::uint8_t save[0x2000];
    At<std::uintptr_t>(g_exe + 0x232DDB0) = reinterpret_cast<std::uintptr_t>(save);
    u32(kEntranceCount) = 8;
    u32(kAppMode) = kModeRoom;
    u32(kWorld) = u32(kLoadedWorld) = 1;
    u32(kRoom) = host ? 2 : 3;
    u32(kEntrance) = host ? 3 : 4;
    static std::uint32_t character[0x40];  // whose box it is
    const std::uintptr_t sora = At<std::uintptr_t>(g_exe + kSoraActor);
    At<std::uint32_t>(sora + kCharacter) = reinterpret_cast<std::uint32_t (*)(std::uintptr_t)>(g_exe + kHandleOf.at)(
        reinterpret_cast<std::uintptr_t>(character));

    auto frame = reinterpret_cast<void (*)()>(GetProcAddress(dll, "OnFrame"));
    const ULONGLONG start = std::strtoull(std::getenv("KH1_SYNC"), nullptr, 10);
    double opened = 0;
    auto load = [&](double t, double from, double ready, int room) {  // one load, by the clock both games share
        if (t < from || opened > from) return;
        u32(kLoading) = 1;
        u32(kRoom) = room;
        if (t < ready || !loadEnd()) return;
        u32(kLoading) = 0;
        opened = t;
    };
    std::string joined, event;
    bool went = false, landed = false, blocked = false;
    double opens[5] = {};
    for (;;) {
        const double t = (static_cast<double>(UnixMs()) - static_cast<double>(start)) / 1000;
        if (t > 22) break;
        g_f6 = !host && ((t > 3 && t < 3.2) || (t > 15 && t < 15.2) || (t > 2 && t < 2.2));
        u32(kMenuOpen) = !host && t > 1.9 && t < 2.5;  // F6 in the menu does nothing
        frame();
        ++u32(0x28461FC);  // the boxes' own frame counter
        // The game takes its boxes down by itself; here they are read, then taken down.
        if (u32(kBoxes)) {
            const std::string s = BoxText();
            std::printf("%.2f box: %s\n", t, s.c_str());
            if (s.find("joined") != s.npos) joined = s;
            if (s.find("story event") != s.npos) event = s;
            u32(kBoxes) = 0;
        }
        if (!host) {
            if (t < 2.9 && (u32(kScriptState) & kScriptsStop)) blocked = true;
            if (!went && u32(kScriptState) & kScriptsStop) {
                went = true;
                Expect(t > 3 && u32(kRoom) == 2 && u32(kEntrance) == 3, "F6 goes in by the entrance the other player used", t);
                Expect(Queued(0x17D990), "the game's own room change is on its way");
            }
            if (went && t < 5) load(t, 3.0, 3.5, 2);
            if (t > 4) u32(kScriptState) = 0;
            if (t > 4) opens[0] = opens[0] ? opens[0] : opened;
        }
        if (t > 6 && t < 9) load(t, 6, host ? 6.5 : 7.5, 4), opens[1] = opened;          // both, the host is faster
        if (host && t > 9.5 && t < 11) load(t, 9.5, 10, 1), opens[2] = opened;           // the host alone
        if (host) u32(kInCutscene) = t > 11 && t < 14 ? kEventBit : 0;
        if (host && t > 14.5 && t < 15.6) u32(kWorld) = u32(kLoadedWorld) = 2;           // another world
        if (!host && t > 15 && t < 15.5 && u32(kCountdown)) {
            if (!landed) Expect(u32(kNextMode) == kModeLand && u32(kNextWorld) == 2 && u32(kNextEntrance) == 0,
                                "F6 lands in the other world, by their entrance", u32(kNextEntrance));
            landed = true;
        }
        if (t > 15.6) u32(kWorld) = u32(kLoadedWorld) = 1, u32(kCountdown) = 0;
        if (t > 16 && t < 22) load(t, 16, host ? 16.3 : 99, 3), opens[3] = opened;       // the friend never gets there
        Sleep(8);
    }
    if (!host) {
        Expect(went && !blocked, "F6 does nothing in the menu");
        Expect(opens[0] > 3.45 && opens[0] < 3.7, "nobody waits for a player who is there already", opens[0]);
        Expect(landed, "F6 to another world");
        Expect(event.find("press F") != event.npos, "the event is offered");
    } else {
        Expect(opens[2] > 9.95 && opens[2] < 10.2, "going somewhere alone isn't held", opens[2]);
        Expect(opens[3] > 21.2 && opens[3] < 21.6, "a player who never gets there: 5 seconds", opens[3]);
    }
    Expect(opens[1] > 7.45 && opens[1] < 7.7, "both open the room together", opens[1]);
    Expect(!joined.empty(), "the other player's arrival is shown");
    std::puts(g_bad ? "FAILED" : "PASS");
    std::fflush(stdout);
    TerminateProcess(GetCurrentProcess(), g_bad ? 1 : 0);
    return 0;
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 5) return std::puts("kh1_harness <exe> <dll> <files> <seconds> [x]"), 2;
    setvbuf(stdout, nullptr, _IONBF, 0);
    g_folder = argv[3];
    HMODULE exe = LoadLibraryExA(argv[1], nullptr, DONT_RESOLVE_DLL_REFERENCES);
    g_exe = reinterpret_cast<std::uintptr_t>(exe);
    if (!exe) return std::printf("can't map the exe: %lu\n", GetLastError()), 2;
    DWORD old;
    VirtualProtect(exe, 0x1000, PAGE_READWRITE, &old);
    const auto* nt = &At<IMAGE_NT_HEADERS>(g_exe + At<IMAGE_DOS_HEADER>(g_exe).e_lfanew);
    const auto* s = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i)
        VirtualProtect(reinterpret_cast<void*>(g_exe + s[i].VirtualAddress), s[i].Misc.VirtualSize, PAGE_EXECUTE_READWRITE, &old);
    ResolveImports();

    HMODULE dll = LoadLibraryA(argv[2]);
    if (!dll) return std::printf("can't load the DLL: %lu\n", GetLastError()), 2;
    reinterpret_cast<void (*)(const wchar_t*)>(GetProcAddress(dll, "OnInit"))(L"harness");
    // After OnInit, which checks the first bytes: the loader is ours from here.
    std::uint8_t jump[12] = {0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0};
    const auto to = reinterpret_cast<std::uintptr_t>(&QueueLoad);
    std::memcpy(jump + 2, &to, 8);
    std::memcpy(reinterpret_cast<void*>(g_exe + kQueueLoad.at), jump, sizeof(jump));
    // Textures and drawing need the graphics card's side of a running game: left out, so not tested here. 0x1DC7F0 makes
    // a model's textures, 0x10BDF0 one more for a part of Sora's.
    static std::uint8_t texture[0x200];
    At<std::uint8_t>(g_exe + 0x1DC7F0) = 0xC3;
    const std::uintptr_t* fake = new std::uintptr_t(reinterpret_cast<std::uintptr_t>(texture));
    std::memcpy(jump + 2, fake, 8);  // mov rax, texture; ret
    jump[10] = 0xC3;
    std::memcpy(reinterpret_cast<void*>(g_exe + 0x10BDF0), jump, 11);
    // The loader's notes of which package lies where, looked up by address (0xE2B20): one, for the last model.
    At<std::uintptr_t>(g_exe + 0x21AB020) = reinterpret_cast<std::uintptr_t>(g_packages);
    FlushInstructionCache(GetCurrentProcess(), nullptr, 0);

    AddVectoredExceptionHandler(1, Fault);
    // What a running game has set up by the time a room is open: the free handle places, the next actor place, the
    // characters' table, the speed of time and the identity vectors its start fills in.
    // Its task list and its memory pool, set up by its own code, as its start does (exe+0x2845B0).
    reinterpret_cast<void (*)(std::uintptr_t, std::uintptr_t, std::uint32_t, std::uint32_t)>(g_exe + 0x28A890)(
        g_exe + 0x2867380, g_exe + 0x28673A0, 0x18, 0x100);
    reinterpret_cast<void (*)()>(g_exe + 0x28D9B0)();
    for (int i = 0; i < 64; ++i) At<std::uint64_t>(g_exe + 0x2EE3980 + 8 * i) = ~0ull;
    auto game = [](std::uintptr_t f) { reinterpret_cast<void (*)()>(g_exe + f)(); };
    game(0x291F40);  // an empty room, by its own code
    for (int i = 0; i < 4; ++i) At<float>(g_exe + 0x299BAA0 + 20 * i) = 1.0f;
    static std::uint8_t characters[0x4000];
    std::memset(characters + kParty + 1, 0xFF, 3);  // Sora alone
    At<std::uintptr_t>(g_exe + 0x2868BA0) = reinterpret_cast<std::uintptr_t>(characters);
    At<float>(g_exe + 0x233FBDC) = 1.0f;
    At<std::uint32_t>(g_exe + kWorld) = 1;
    At<std::uint32_t>(g_exe + kRoom) = 2;
    const std::uintptr_t sora = g_exe + kActors;
    At<std::uint32_t>(sora + kStatus) = 1;
    At<std::uint32_t>(sora + kId) = 0x00030000;
    At<std::uintptr_t>(g_exe + kSoraActor) = sora;
    At<std::uint32_t>(g_exe + kSoraHp) = 27;
    At<std::uint32_t>(g_exe + kSoraHp + 4) = 30;

    if (const char* w = std::getenv("KH1_WATCH")) Watch(g_exe + std::strtoull(w, nullptr, 16));

    if (const char* r = std::getenv("KH1_ROAM")) return Roam(std::strcmp(r, "host") == 0, dll);

    const float x = argc > 5 ? static_cast<float>(std::atof(argv[5])) : 0.0f;
    auto frame = reinterpret_cast<void (*)()>(GetProcAddress(dll, "OnFrame"));
    const int frames = std::atoi(argv[4]) * 60;
    int stood = 0, moved = 0, motions = 0, spawns = 0, played = 0, drawn = 0;
    float lastTime = 0, drift = 0;
    bool slots[352] = {};
    float lastX = 0;
    int relaxed = 0;
    std::uint32_t lastSlot = ~0u, lastPlayed = ~0u;
    std::uint32_t lastMotion = ~0u;
    bool was = false;
    std::vector<std::uint32_t> script;
    if (const char* list = std::getenv("KH1_SLOTS"))
        for (char* at = const_cast<char*>(list); *at; at += *at == ',') script.push_back(std::strtoul(at, &at, 16));
    for (int i = 0; i < frames; ++i) {
        const float t = static_cast<float>(i) / 60.0f;
        At<float>(sora + kPos) = x + 200.0f * std::sin(t);
        At<float>(sora + kPos + 8) = 200.0f * std::cos(t);
        At<float>(sora + kYaw) = std::remainder(t, 6.2831853f);
        At<std::uint32_t>(sora + kMotion) = i / 60 % 3 == 2 ? 0xC8 : i / 60 % 3 * 2;  // stand, run, attack
        if (!script.empty()) At<std::uint32_t>(sora + kMotion) = script[i / 120 % script.size()];
        At<float>(sora + kMotionTime) = static_cast<float>(i % 60);
        // In battle stance from the attack until half a second into standing again.
        const bool battle = i % 180 >= 120 || i % 180 < 30;
        if (At<std::uint32_t>(sora + kStatus) & 1)
            At<std::uint32_t>(sora + kStatus) = (At<std::uint32_t>(sora + kStatus) & ~kBattleBit) | (battle ? kBattleBit : 0);
        if (i == frames / 2 && script.empty()) {  // the room closes and another opens: the table is wiped by the game's own code
            At<std::uintptr_t>(g_exe + kSoraActor) = 0;
            game(0x291F40);
            At<std::uint32_t>(g_exe + kRoom) = 3;
        }
        if (i == frames / 2 + 30 && script.empty()) {
            At<std::uint32_t>(sora + kStatus) = 1;
            At<std::uintptr_t>(g_exe + kSoraActor) = sora;
        }
        RunJob();
        CheckPool("the load");
        frame();
        CheckPool("our frame");
        // What the game then does with its characters: each one's own frame, places given back, memory tidied.
        // Every character's motion goes on by a frame (the game's list of who is alive holds ours).
        float put[3] = {};
        std::uintptr_t ours = 0;
        for (int a = 1; a < kActorCount; ++a)
            if ((At<std::uint32_t>(sora + a * kActorSize + kStatus) & 3) == 1) ours = sora + a * kActorSize;
        if (ours) {
            std::memcpy(put, reinterpret_cast<void*>(ours + kPos), sizeof(put));
            At<std::uintptr_t>(g_exe + 0x2D5AB20) = ours;
            At<int>(g_exe + 0x2D59BF8) = 1;
            game(0x298730);
            for (int k = 0; k < 3; ++k) drift = std::fmax(drift, std::fabs(At<float>(ours + kPos + 4 * k) - put[k]));
            slots[At<std::uint32_t>(ours + kMotion) % 352] = true;
            // Slot 0 has motion 0 for a relaxed Sora and 1 for one in battle: ours must go back from 1 to 0 by itself.
            const std::uint32_t slot = At<std::uint32_t>(ours + kMotion), played0 = At<std::uint32_t>(ours + kMotionPlayed) & 0xFFFF;
            if (slot == 0 && lastSlot == 0 && lastPlayed == 1 && played0 == 0) ++relaxed;
            lastSlot = slot, lastPlayed = played0;
        }
        // (There is no camera here to say who is on screen, and only those are animated: everyone is.)
        for (int a = 1; a < kActorCount; ++a)
            if (At<std::uint32_t>(sora + a * kActorSize + kStatus) & 1) At<std::uint32_t>(sora + a * kActorSize + kStatus) |= 4;
        game(0x2A23E0);
        CheckPool("the characters' own frame");
        // The renderer isn't here to take what each character queued to be drawn: given back to the pool instead.
        const int side = At<int>(g_exe + 0x23FD7C0), queued = At<int>(g_exe + 0x23FD7CC);
        drawn += queued;
        if (std::getenv("KH1_SKEL") && ours && i % 12 == 6) {  // where the skeleton keeps the place it is posed at
            auto from = reinterpret_cast<std::uintptr_t (*)(std::uint32_t)>(g_exe + 0x38ADC0);
            const std::uintptr_t sk = from(At<std::uint32_t>(ours + kSkeleton));
            std::printf("skel motion %X at %.0f, actor %.1f %.1f yaw %.2f:", At<std::uint32_t>(ours + kMotion) & 0xFFFF, At<float>(ours + kMotionTime), At<float>(ours + kPos), At<float>(ours + kPos + 8), At<float>(ours + kYaw));
            for (int o = 0; o < 0x200; o += 4) {
                const std::uint32_t v = At<std::uint32_t>(sk + o);
                float f;
                std::memcpy(&f, &v, 4);
                if (!v) continue;
                if (std::fabs(f) > 1e-4f && std::fabs(f) < 1e5f) std::printf(" +%X=%.3f", o, f);
                else std::printf(" +%X=#%X", o, v);
            }
            std::puts("");
        }
        // KH1_DUMP=<file>: what was drawn last, joint by joint, for tools/re/kh1pose.py. The queue's own copy of it.
        static std::FILE* dump = std::getenv("KH1_DUMP") ? std::fopen(std::getenv("KH1_DUMP"), "wb") : nullptr;
        if (dump && queued && ours && i % 6 == 0) {
            auto from = reinterpret_cast<std::uintptr_t (*)(std::uint32_t)>(g_exe + 0x38ADC0);
            const std::uintptr_t line = g_exe + 0x23FDC58 + 0x68 * (0x4E * side + queued - 1);
            const std::uintptr_t skeleton = from(At<std::uint32_t>(ours + kSkeleton));
            const std::int32_t head[4] = {At<std::int16_t>(At<std::uintptr_t>(line + 0x18)), At<std::uint8_t>(line + 0x60) & 1,
                                          At<std::int16_t>(At<std::uintptr_t>(At<std::uintptr_t>(skeleton))), At<std::int32_t>(ours + kMotion) & 0xFFFF | At<std::int32_t>(ours + kMotionPlayed) << 16};
            const float at[4] = {At<float>(ours + kPos), At<float>(ours + kPos + 4), At<float>(ours + kPos + 8), At<float>(ours + kMotionTime)};
            std::fwrite(head, sizeof(head), 1, dump);
            std::fwrite(at, sizeof(at), 1, dump);
            std::fwrite(reinterpret_cast<void*>(from(At<std::uint32_t>(At<std::uintptr_t>(line + 0x10)))), 64 << head[1], head[0], dump);
            std::fwrite(reinterpret_cast<void*>(from(At<std::uint32_t>(skeleton + kSkelMatrices))), 64, head[2], dump);
            std::fflush(dump);
        }
        for (int q = 0; q < queued * 2; ++q) {
            auto& handle = At<std::uint32_t>(g_exe + 0x23FD7D4 + 4 * q + 8 * 0x48 * side);
            if (handle) reinterpret_cast<void (*)(std::uintptr_t)>(g_exe + 0x28DB70)(
                reinterpret_cast<std::uintptr_t (*)(std::uint32_t)>(g_exe + 0x38ADC0)(handle));
            handle = 0;
        }
        for (int field : {0x23FD7C4, 0x23FD7C8, 0x23FD7CC}) At<int>(g_exe + field) = 0;
        game(0x292E40);
        CheckPool("the places given back");
        game(0x28DC30);
        bool now = false;
        for (int a = 1; a < kActorCount; ++a) {
            const std::uintptr_t p = sora + a * kActorSize;
            if ((At<std::uint32_t>(p + kStatus) & 3) != 1) continue;
            now = true;
            ++stood;
            if (std::fabs(At<float>(p + kPos) - lastX) > 0.001f) ++moved;
            lastX = At<float>(p + kPos);
            const std::uint32_t asked = At<std::uint32_t>(p + 0x17C);
            if (asked != lastMotion) ++motions;
            lastMotion = asked;
            const float time = At<float>(p + kMotionTime);
            if (time != lastTime) ++played;  // the game's own code is playing it
            lastTime = time;
        }
        if (now && !was) ++spawns;
        was = now;
        Sleep(16);
    }
    // Whom an enemy goes for, by the game's own choice: ours stands there to be found like one of the party.
    int picks = 0;
    if (was) {
        const std::uintptr_t foe = sora + (kActorCount - 1) * kActorSize;
        std::uintptr_t ours = 0;
        for (int a = 1; a < kActorCount - 1; ++a)
            if ((At<std::uint32_t>(sora + a * kActorSize + kStatus) & 3) == 1) ours = sora + a * kActorSize;
        game(0x28DD50);  // the lists such a choice is made on
        std::memset(reinterpret_cast<void*>(foe), 0, kActorSize);
        At<std::uint32_t>(foe + kStatus) = 1 | kTeamFoe, At<std::uint32_t>(foe) = 0x8000;
        std::printf("theirs as made: flags %X, status %X\n", At<std::uint32_t>(ours), At<std::uint32_t>(ours + kStatus));
        // What the fights keep set while both are in a room (kh1_fight.cpp), and Sora has as ever.
        for (const std::uintptr_t a : {sora, ours}) At<std::uint32_t>(a + kStatus) = (At<std::uint32_t>(a + kStatus) & ~kTeamBits) | kTeamParty, At<std::uint32_t>(a) |= 0x8000;
        At<float>(sora + kPos) = 0, At<float>(ours + kPos) = 1000;
        for (const std::uintptr_t a : {sora, ours, foe}) At<float>(a + kPos + 4) = At<float>(a + kPos + 8) = 0;
        const int nearest[4] = {100, 0, 0, 0}, farthest[4] = {0, 0, 100, 0};
        const auto pick = [&](float x, const int* how) {
            At<float>(foe + kPos) = x;
            return reinterpret_cast<std::uintptr_t (*)(std::uintptr_t, const int*, float, int)>(g_exe + kPickTarget.at)(foe, how, 5000.0f, 99);
        };
        picks = (pick(100, nearest) == sora) + (pick(900, nearest) == ours) + (pick(100, farthest) == ours) + (pick(900, farthest) == sora);
        At<std::uint32_t>(ours + kAilments) = kKnockedOut;
        picks += (pick(900, nearest) == sora);
        std::printf("an enemy picks the nearer of the two, and nobody knocked out: %d of 5\n", picks);
    }
    std::printf("partner: %d spawns, stood %d frames, moved %d, %d motion changes, animated %d, drawn %d\n", spawns, stood, moved, motions, played, drawn);
    std::printf("went from battle stance to standing easy %d times\n", relaxed);
    std::printf("the motions moved it by up to %.2f from where we put it; slots played:", drift);
    for (int i = 0; i < 352; ++i) if (slots[i]) std::printf(" 0x%X", i);
    std::puts("");
    const bool ok = spawns >= 2 && moved > 60 && motions > 2 && played > 60 && drawn > 60 && relaxed > 0 && picks == 5;
    std::puts(ok ? "PASS" : "FAILED");
    std::fflush(stdout);
    TerminateProcess(GetCurrentProcess(), ok ? 0 : 1);  // the mapped exe's own exit code must not run
}
