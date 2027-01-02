// KH1 co-op DLL. Panacea (OpenKH) loads it from mod\kh1\dll, calls OnInit(modFolder) once and OnFrame() before each
// game frame, on the game's own thread. Settings: kh1coop.ini next to the exe, written by the launcher:
//   [kh1coop]
//   PEER=steam / steam:<SteamID64> / local    how the games connect (local: UDP)
//   ROLE=host / friend                        the host is Sora
//   CHARACTER=riku / kairi                    who the friend plays
//   JOIN_CODE=, LOCAL_IP=<ip:port>, LISTEN=   for PEER=local, as in the KH2 mod
//   NAME=                                     shown in the other player's log and launcher
//   START=launcher                           co-op only when the launcher (or a friend's Join Game) starts the game
//   SOLO_TEST=1                               no friend: a copy (CHARACTER) does what you did a second and a half ago
#include <windows.h>

#include <MinHook.h>
#include <share.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "../dll/common.hpp"
#include "../dll/avatar_link.hpp"
#include "../dll/scene_sync.hpp"
#include "kh1.hpp"
#include "kh1_screen.hpp"

namespace kh1coop {
namespace {

HMODULE g_self = nullptr;
std::FILE* g_log = nullptr;
std::uintptr_t g_exe = 0;
wchar_t g_ini[MAX_PATH] = {};
Character g_character = Character::kSora;
char g_name[21] = {};
bool g_partner = false;
int g_solo = 0;
unsigned long long g_frame = 0;

bool PathNextTo(HMODULE m, const wchar_t* file, wchar_t* out) {
    const DWORD len = GetModuleFileNameW(m, out, MAX_PATH);
    wchar_t* slash = len && len < MAX_PATH ? wcsrchr(out, L'\\') : nullptr;
    return slash && wcscpy_s(slash + 1, MAX_PATH - (slash + 1 - out), file) == 0;
}

bool SameCode(const game::Function& f) {
    const bool same = std::memcmp(reinterpret_cast<const void*>(g_exe + f.at), f.first, sizeof(f.first)) == 0;
    if (!same) Log("this isn't the KH1 version the mod knows: '%s' at exe+0x%llX differs", f.name,
                   static_cast<unsigned long long>(f.at));
    return same;
}

bool KnownGame() {
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(g_exe);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(g_exe + dos->e_lfanew);
    if (nt->OptionalHeader.SizeOfImage != game::kImageSize) {
        Log("this isn't the KH1 version the mod knows (Steam 1.0.0.2): image size 0x%lX", nt->OptionalHeader.SizeOfImage);
        return false;
    }
    for (const game::Function* f : {&game::kSpawn, &game::kRemove, &game::kPlayMotion, &game::kSetMotion, &game::kNextMotion, &game::kFillRect, &game::kDrawShip, &game::kObjectHit, &game::kObjectThere, &game::kFlightAim, &game::kShowEffect, &game::kKeepEffect, &game::kMoveEffect, &game::kEndEffect, &game::kTaskBusy, &game::kPathPoint, &game::kSay, &game::kReadyLine, &game::kPlayLine, &game::kStopLine, &game::kReadyFileLine, &game::kPlayFileLine, &game::kClearSlot, &game::kStopFileLine, &game::kLinePlays, &game::kOpenMenu, &game::kMakeFigure, &game::kFigureFiles, &game::kDrawBoxes, &game::kStatusOpen, &game::kStatusList, &game::kStatusHelp, &game::kStatusPage, &game::kWorkOut, &game::kFilesBusy, &game::kTakeCamera, &game::kFreeFiles, &game::kLoadGroup, &game::kGroupLoaded, &game::kLoadOne, &game::kOneLoaded, &game::kMember, &game::kSoraDies, &game::kLends, &game::kCharacterOf, &game::kLendSet, &game::kGiveBack, &game::kVariant, &game::kFindRecord,
                                    &game::kMotionsOf, &game::kHandleOf, &game::kQueueLoad, &game::kRelocate,
                                    &game::kFixModelA, &game::kFixModelB, &game::kFixMotion, &game::kPackageOf, &game::kFromHandle, &game::kDraw, &game::kEnter, &game::kJoinParty, &game::kLeaveParty, &game::kFoeOver, &game::kTakeOut,
                                    &game::kLoadEnd, &game::kIsSolid, &game::kShowBox, &game::kSaveOpen, &game::kFindEntry, &game::kNew, &game::kPauseLoop, &game::kRunScripts, &game::kStartEvent, &game::kTrigger, &game::kAskHp, &game::kPrompt, &game::kScriptDice, &game::kAsk, &game::kAnswer, &game::kGiveControls, &game::kSetOf, &game::kItemHeals, &game::kChangeMp, &game::kUseItem, &game::kItem, &game::kFillMenu, &game::kDrawCommand, &game::kWho, &game::kGaugePlace, &game::kGaugeFor, &game::kDrawFace, &game::kUpload, &game::kPartyHits, &game::kGetUp, &game::kPartyStep, &game::kChangeHp, &game::kTellRoom, &game::kFoeStep, &game::kActionStep, &game::kCast, &game::kEffectMake, &game::kWearWeapon, &game::kRefreshNumbers, &game::kBladeTextures, &game::kMeshTextures, &game::kEffectHeld, &game::kEffectBy, &game::kActorsStep, &game::kSummonPictures, &game::kEffectGone, &game::kMove, &game::kEffectOn, &game::kFreeScript, &game::kMakeHit, &game::kNewHit, &game::kNextHit, &game::kAreasOf, &game::kCanBeHit, &game::kExpOf, &game::kExpAt,
                                    &game::kDropFromList, &game::kDropFromRow, &game::kTakeOrb, &game::kTakeBox, &game::kFoundInThing, &game::kScriptBag, &game::kScriptClose, &game::kScriptPockets, &game::kScriptReward, &game::kScriptMunny, &game::kScriptDrop, &game::kOpenChest, &game::kChestIsOpen, &game::kChestSetOpen, &game::kGiveItem, &game::kGiveGummi, &game::kGiveAbility, &game::kAddMunny, &game::kMunnyCounter, &game::kFoundLine, &game::kDrawFound, &game::kPickupSound, &game::kHandsAt, &game::kUnit, &game::kRandom, &game::kFadeAway, &game::kBreakDrops, &game::kThingGone, &game::kPuff, &game::kHandOver, &game::kNearThing, &game::kFadeOut, &game::kAppendText, &game::kOpenBox, &game::kShopChosenFor, &game::kShopBuy,
                                    &game::kConfigScreen, &game::kConfigHelp, &game::kGetSetting, &game::kSetSetting, &game::kMenuText, &game::kConfigActive, &game::kConfigBox, &game::kConfigBar, &game::kConfigArrow, &game::kMenuSound, &game::kTitleStep, &game::kCircleConfirms, &game::kOverOpen, &game::kOverMenu, &game::kOverList, &game::kCopyBack, &game::kCopyMake, &game::kPicture, &game::kDarken, &game::kDrawText, &game::kNewGameWindow, &game::kMenuSparkle, &game::kSparkleOn, &game::kSparkleOff, &game::kTwoPage, &game::kWidgetFree, &game::kMenuButton, &game::kMenuLine, &game::kMenuShade})
        if (!SameCode(*f)) return false;
    return true;
}

// The launcher writes kh1coop.ini anew at every PLAY; what the player chose in the game stands beside it.
std::wstring PlayerIni() {
    std::wstring path = g_ini;
    const size_t dot = path.rfind(L'.');
    return path.substr(0, dot) + L"_player.ini";
}

// With START=launcher a KH1 started from Steam is the plain game with the player's own saves. PLAY leaves kh1coop.start
// beside the ini, which counts once and for ten minutes; Steam's Join Game puts "+kh1coop" on the command line.
bool StartedForCoop() {
    char start[16];
    if (!Setting("START", start, sizeof(start))) return true;
    wchar_t mark[MAX_PATH];
    wcscpy_s(mark, g_ini);
    wcscpy_s(std::wcsrchr(mark, L'.'), 8, L".start");
    WIN32_FILE_ATTRIBUTE_DATA info {};
    if (GetFileAttributesExW(mark, GetFileExInfoStandard, &info)) {
        FILETIME now;
        GetSystemTimeAsFileTime(&now);
        const auto ticks = [](const FILETIME& t) { return static_cast<long long>(t.dwHighDateTime) << 32 | t.dwLowDateTime; };
        DeleteFileW(mark);
        if (ticks(now) - ticks(info.ftLastWriteTime) < 600LL * 10000000) return true;
    }
    return std::wcsstr(GetCommandLineW(), L"+kh1coop") != nullptr;
}

// Re:Form's KH1 mods (Critical mode, weapon stats) come with a winmm.dll meant for the game's folder, where KH2 would load
// it too. In our folder only KH1 does, but the game keeps calling Windows' own, and theirs starts at the first call of any
// of its functions: we make that call. Last in OnInit: its thread puts hooks in as well.
void WakeReForm() {
    wchar_t path[MAX_PATH];
    if (!PathNextTo(g_self, L"ReForm*.dll", path)) return;
    WIN32_FIND_DATAW found;
    const HANDLE find = FindFirstFileW(path, &found);
    if (find == INVALID_HANDLE_VALUE) return;
    FindClose(find);
    if (!PathNextTo(g_self, L"winmm.dll", path) || GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES) return;
    const HMODULE loader = LoadLibraryW(path);
    const auto time = loader ? reinterpret_cast<DWORD(WINAPI*)()>(GetProcAddress(loader, "timeGetTime")) : nullptr;
    if (!time) return Log("Re:Form mods: their winmm.dll can't be used (error %lu)", GetLastError());
    time();
    Log("Re:Form mods: started from our folder");
}

// Chests, talks and Trinity Marks during a fight too. The game offers the command, then takes it back if its battle bit is set:
// test byte [battle], 1 / je done / mov ecx, 3. With a 0 for that 1 it never does. (KSX's Open Chest in Battle has the idea.)
void OpenInBattle() {
    auto* code = reinterpret_cast<std::uint8_t*>(g_exe + 0x2B5A9D);
    DWORD old;
    if (code[0] != 0xF6 || code[1] != 0x05 || code[7] != 0x74 || code[8] != 0x3A || code[9] != 0xB9 || code[10] != 3)
        return Log("chests in a fight: OFF: other code there");
    if (code[6] && VirtualProtect(code + 6, 1, PAGE_EXECUTE_READWRITE, &old)) {
        code[6] = 0;
        VirtualProtect(code + 6, 1, old, &old);
        FlushInstructionCache(GetCurrentProcess(), code, 16);
    }
    Log("chests in a fight: %s", code[6] ? "FAILED" : "on");
}

// The first faults, so a crash report names a place. The game goes on to handle them (or not) as before.
LONG CALLBACK LogFault(EXCEPTION_POINTERS* e) {
    static volatile LONG count = 0;
    const EXCEPTION_RECORD& r = *e->ExceptionRecord;
    // Not what programs throw and catch every day (C++, .NET, a thread's name): only what ends a game.
    const DWORD code = r.ExceptionCode;
    const bool deadly = code == EXCEPTION_ACCESS_VIOLATION || code == EXCEPTION_SINGLE_STEP || code == EXCEPTION_BREAKPOINT || code == EXCEPTION_ILLEGAL_INSTRUCTION ||
                        code == EXCEPTION_PRIV_INSTRUCTION || code == EXCEPTION_INT_DIVIDE_BY_ZERO || code == EXCEPTION_IN_PAGE_ERROR || code == 0xC0000374 || code == 0xC0000409;
    if (!deadly || InterlockedIncrement(&count) > 8) return EXCEPTION_CONTINUE_SEARCH;
    HMODULE m = nullptr;
    char name[MAX_PATH] = "?";
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       static_cast<LPCWSTR>(r.ExceptionAddress), &m);
    if (m) GetModuleFileNameA(m, name, MAX_PATH);
    const char* file = std::strrchr(name, '\\');
    Log("fault: %lX at %s+0x%llX touched 0x%llX (frame %llu)", code, file ? file + 1 : name,
        static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(r.ExceptionAddress) - reinterpret_cast<std::uintptr_t>(m)),
        r.NumberParameters > 1 ? static_cast<unsigned long long>(r.ExceptionInformation[1]) : 0ull, g_frame);
    const CONTEXT& c = *e->ContextRecord;
    Log("fault: ax %llX bx %llX cx %llX dx %llX si %llX di %llX bp %llX sp %llX, r8 %llX %llX %llX %llX, r12 %llX %llX %llX %llX", c.Rax, c.Rbx, c.Rcx, c.Rdx,
        c.Rsi, c.Rdi, c.Rbp, c.Rsp, c.R8, c.R9, c.R10, c.R11, c.R12, c.R13, c.R14, c.R15);
    // Who called: whatever on the stack points into the game's code or ours.
    char from[256] = {};
    int n = 0;
    const auto mine = reinterpret_cast<std::uintptr_t>(g_self);
    MEMORY_BASIC_INFORMATION stack {};
    VirtualQuery(reinterpret_cast<void*>(e->ContextRecord->Rsp), &stack, sizeof(stack));
    const std::uintptr_t end = reinterpret_cast<std::uintptr_t>(stack.BaseAddress) + stack.RegionSize;
    for (std::uintptr_t at = e->ContextRecord->Rsp & ~7ull; at + 8 <= end && n < 200; at += 8) {
        const auto v = Read<std::uintptr_t>(at);
        if (v > g_exe + 0x1000 && v < g_exe + 0x3AE000) n += std::snprintf(from + n, sizeof(from) - n, " %llX", static_cast<unsigned long long>(v - g_exe));
        else if (v > mine + 0x1000 && v < mine + 0x60000) n += std::snprintf(from + n, sizeof(from) - n, " ours+%llX", static_cast<unsigned long long>(v - mine));
    }
    Log("fault: came from%s", from);
    return EXCEPTION_CONTINUE_SEARCH;
}

// SOLO_TEST: our own pose, 1.5 s old, a step to the side.
bool SoloPartner(const Pose& mine, std::uint32_t nowMs, Pose* out) {
    static PoseBuffer poses;
    static Pose late[128];
    static unsigned n = 0;
    late[n++ % 128] = mine;
    if (n < 90) return false;
    Pose p = late[(n - 90) % 128];
    p.character = static_cast<std::uint8_t>(g_character == Character::kSora ? Character::kRiku : g_character);
    p.x += 120.0f;
    poses.Push(p, nowMs);
    return poses.At(nowMs, out);
}

}  // namespace

void Log(const char* fmt, ...) {
    if (!g_log) return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    std::fprintf(g_log, "[%02d:%02d:%02d.%03d] ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list args;
    va_start(args, fmt);
    std::vfprintf(g_log, fmt, args);
    va_end(args);
    std::fputc('\n', g_log);
    std::fflush(g_log);
}

std::uintptr_t Exe() { return g_exe; }

bool Setting(const char* key, char* out, unsigned size) {
    wchar_t name[64], value[256];
    out[0] = 0;
    MultiByteToWideChar(CP_UTF8, 0, key, -1, name, 64);
    if (!GetPrivateProfileStringW(L"player", name, L"", value, 256, PlayerIni().c_str()) &&
        !GetPrivateProfileStringW(L"kh1coop", name, L"", value, 256, g_ini)) return false;
    return WideCharToMultiByte(CP_UTF8, 0, value, -1, out, static_cast<int>(size), nullptr, nullptr) > 0 && out[0];
}

void KeepSetting(const char* key, const char* value) {
    wchar_t name[64], text[64];
    MultiByteToWideChar(CP_UTF8, 0, key, -1, name, 64);
    MultiByteToWideChar(CP_UTF8, 0, value, -1, text, 64);
    if (!WritePrivateProfileStringW(L"player", name, text, PlayerIni().c_str())) Log("settings: %s could not be kept (error %lu)", key, GetLastError());
}

bool Hook(const game::Function& f, void* detour, void** original) {
    static const MH_STATUS started = MH_Initialize();
    void* target = reinterpret_cast<void*>(g_exe + f.at);
    const bool ok = (started == MH_OK || started == MH_ERROR_ALREADY_INITIALIZED) && SameCode(f) &&
                    MH_CreateHook(target, detour, original) == MH_OK && MH_EnableHook(target) == MH_OK;
    Log("hook '%s': %s", f.name, ok ? "on" : "FAILED");
    return ok;
}

Pose LocalPose(std::uint32_t nowMs) {
    static std::uint32_t lastMotion = ~0u;
    static float lastTime = 0;
    static std::uint8_t count = 0;
    Pose p {};
    p.magic = kPoseMagic;
    p.version = kVersion;
    p.timeMs = nowMs;
    p.character = static_cast<std::uint8_t>(g_character);
    p.world = static_cast<std::uint8_t>(Read<std::uint32_t>(g_exe + game::kWorld));
    p.room = static_cast<std::uint8_t>(Read<std::uint32_t>(g_exe + game::kRoom));
    std::memcpy(p.name, g_name, sizeof(p.name));
    std::uint32_t hp[4];
    std::memcpy(hp, reinterpret_cast<const void*>(g_exe + game::kSoraHp), sizeof(hp));
    for (std::uint32_t& v : hp) v = std::min(v, 9999u);
    p.hp = static_cast<std::uint16_t>(hp[0]), p.maxHp = static_cast<std::uint16_t>(hp[1]);
    p.mp = static_cast<std::uint16_t>(hp[2]), p.maxMp = static_cast<std::uint16_t>(hp[3]);
    RoamPlace(&p, nowMs);
    PausePlace(&p);
    StoryPlace(&p);
    FightPlace(&p);
    const auto sora = Read<std::uintptr_t>(g_exe + game::kSoraActor);
    const std::uintptr_t first = g_exe + game::kActors;
    if (sora < first || sora >= first + static_cast<std::uintptr_t>(game::kActorCount) * game::kActorSize ||
        (Read<std::uint32_t>(sora + game::kStatus) & 3) != 1)
        return p;
    if (Read<std::uint32_t>(sora + game::kStatus) & game::kBattleBit) p.flags |= kBattle;
    if (Read<std::uint32_t>(sora) & 0x4000 || !Read<std::uint32_t>(sora + game::kHeld)) p.flags |= kPlainHands;
    p.field = (!(Read<std::uint32_t>(g_exe + game::kInCutscene) & ~game::kMatchBits) || ChestOpens() || PlaysInScene()) && !Read<std::uint32_t>(g_exe + game::kInGummi) &&
              !FightCatchesUp();  // as in the scene that is about to start: the other game waits on
    p.x = Read<float>(sora + game::kPos);
    p.y = Read<float>(sora + game::kPos + 4);
    p.z = Read<float>(sora + game::kPos + 8);
    p.yaw = Read<float>(sora + game::kYaw);
    const bool menu = Read<std::uint32_t>(g_exe + game::kMenuOpen) != 0;
    const std::uint32_t motion = MotionShown(Read<std::uint32_t>(sora + game::kMotion) & 0xFFFF, menu);
    const float time = Read<float>(sora + game::kMotionTime);
    if (motion != lastMotion || time < lastTime) ++count;
    lastMotion = motion;
    lastTime = time;
    p.motion = static_cast<std::uint16_t>(motion < kMotionSlots ? motion : 0);
    p.motionCount = count;
    p.holds = static_cast<std::uint8_t>(p.holds /* StoryPlace's */ | (Holds() ? 1 : 0) | (Read<std::uint32_t>(sora + game::kAilments) & game::kWind ? 2 : 0) |
                                        (Read<std::uint32_t>(sora + game::kMoveState) == game::kInFlight ? 4 : 0) |
                                        (menu ? 8 : 0));
    p.blade = BladeOurs();
    p.lender = GrabbedBy();
    VoiceTell(&p);
    return p;
}

}  // namespace kh1coop

// What ../dll/steam_link.cpp needs from the KH2 DLL around it.
namespace kh2coop {
void Log(const char* fmt, ...) {
    char text[512];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(text, sizeof(text), fmt, args);
    va_end(args);
    kh1coop::Log("%s", text);
}
int EnvInt(const char*, int fallback) { return fallback; }
bool CoopActive() { return true; }
std::uint32_t AvatarLinkPeerAgeMs() { return kh1coop::LinkPeerAgeMs(); }
void SceneSyncSayRestartToJoin() {}
}  // namespace kh2coop

using namespace kh1coop;

extern "C" __declspec(dllexport) void OnInit(const wchar_t* modFolder) {
    wchar_t path[MAX_PATH], name[40];
    swprintf_s(name, L"kh1coop_%lu.log", GetCurrentProcessId());
    if (PathNextTo(g_self, name, path)) g_log = _wfsopen(path, L"w", _SH_DENYNO);
    Log("kh1coop loaded (pid %lu, protocol %u). mod folder: %ls", GetCurrentProcessId(), kVersion,
        modFolder ? modFolder : L"(null)");
    g_exe = reinterpret_cast<std::uintptr_t>(GetModuleHandleA(game::kExe));
    if (!g_exe) return Log("not running inside %s; staying inactive", game::kExe);
    if (!KnownGame()) {
        g_exe = 0;
        return Log("co-op is OFF: the game plays as normal");
    }
    BackgroundInit();
    // KH1COOP_INI: another settings file, so that two copies on one PC can be tested against each other.
    if (!GetEnvironmentVariableW(L"KH1COOP_INI", g_ini, MAX_PATH)) PathNextTo(GetModuleHandleW(nullptr), L"kh1coop.ini", g_ini);
    if (!StartedForCoop()) {
        WakeReForm();
        g_exe = 0;
        return Log("co-op: not started from the launcher: the game plays as normal, with your own saves");
    }
    char role[16], who[16], solo[8];
    const bool host = !(Setting("ROLE", role, sizeof(role)) && _stricmp(role, "friend") == 0);
    Setting("CHARACTER", who, sizeof(who));
    Setting("NAME", g_name, sizeof(g_name));
    g_solo = Setting("SOLO_TEST", solo, sizeof(solo)) ? std::atoi(solo) : 0;
    const Character chosen = _stricmp(who, "kairi") == 0 ? Character::kKairi : Character::kRiku;
    g_character = host && !g_solo ? Character::kSora : chosen;
    AddVectoredExceptionHandler(0, LogFault);
    AchievementsInit();
    g_partner = PartnerInit();
    if (!g_partner) Log("partner: OFF: the other player can't be shown");
    else RikuInit();
    RoamInit(g_solo != 0);
    PauseInit();
    StoryInit(g_solo != 0);
    ScreenInit();
    TagInit();
    MenuInit();
    VoiceInit();
    if (!g_solo) DiagInit(), GummiInit();
    OpenInBattle();
    SaveInit(!g_solo);
    if (g_solo) Log("SOLO_TEST: a copy of you follows, nothing is connected");
    else LinkInit(g_character, host), FightInit(false), CastInit(), LimitInit(), BladeInit(), SummonInit(), DropsInit(), ShopInit(), ConfigInit(), TitleInit(), OverInit(), DownInit(), TargetInit(), GaugeInit(), FaceInit();
    WakeReForm();
}

void kh1coop::FrameWork() {
    SaveFrame();
    const std::uint32_t now = GetTickCount();
    const Pose mine = LocalPose(now);
    Pose partner;
    bool there;
    if (g_solo) there = SoloPartner(mine, now, &partner);
    else LinkFrame(mine, now), there = LinkPartner(now, &partner);
    TagOpen(there && partner.holds & 8);
    if (g_partner) PartnerFrame(there ? &partner : nullptr, mine, now);
    SoundFrame();
    VoiceFrame(there ? &partner : nullptr);
    GummiFrame(now);
    RoamFrame(g_solo ? nullptr : LinkNewest(), mine, now);
    StoryFrame(mine, now);
    if (!g_solo) FloatFrame(mine, now), DownFrame(mine, now), FightFrame(mine, now), CastFrame(mine, now), GrabLate(now), LimitFrame(mine, now), SummonFrame(mine, now), DropsFrame(mine), GearFrame(mine, now), MenuFrame(now), GaugeFrame(mine), OwnFace(g_character), OwnName(g_character);
    PauseFrame(g_solo ? nullptr : LinkNewest(), mine);
    if (!g_solo) TitleFrame(now), OverFrame(mine, now), WatchFrame(now), DiagFrame(mine, now);
    // One line at the start (the launcher waits for it) and one whenever we go somewhere else.
    static std::uint32_t last = ~0u;
    const std::uint32_t place = static_cast<std::uint32_t>(mine.field) << 16 | mine.world << 8 | mine.room;
    if (place != last) Log("frame %llu world %u room %u %s | HP %u/%u", g_frame, mine.world, mine.room,
                           mine.field ? "in the field" : "no player", mine.hp, mine.maxHp);
    last = place;
    ++g_frame;
}

extern "C" __declspec(dllexport) void OnFrame() {
    if (g_exe) FrameWork();
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_self = module;
        DisableThreadLibraryCalls(module);
    }
    return TRUE;
}
