// Riku's or Kairi's face in the other player's gauge, and on all of them what Sora's own gauge does: a hurt face when hit, a
// beaten one while their HP are low or gone. riku.dds or kairi.dds beside the DLL is used instead of the built-in one.
#include <windows.h>

#include <atomic>

#include "kh1.hpp"
#include "kh1_faces.hpp"

namespace kh1coop {
namespace {

using namespace game;

using DrawFaceFn = void(__fastcall*)(std::uintptr_t, int, int*, float);
using UploadFn = void(__fastcall*)(std::uintptr_t);
using HandleOfFn = std::uint32_t(__fastcall*)(std::uintptr_t);
using FromHandleFn = std::uintptr_t(__fastcall*)(std::uint32_t);

constexpr std::uint32_t kHurtMs = 700;
// On the screen: Riku, Kairi (her hair fills more of the picture), Sora, Sora in Halloween Town. The game's own is 64: in a party
// gauge that hides the end of the HP ring. Even numbers.
constexpr int kSizes[] = {48, 42, 48, 48};
constexpr int kSoras = 2, kHalloweens = 3;
constexpr float kHole = 18.9f;  // the ring's, from its middle to its edge, the same way
constexpr int kOfSize = 0x4000;  // one face: its section as in a model's file, then its texture

DrawFaceFn g_draw = nullptr;
bool g_on = false;
constexpr int kOwn = 4;         // our own player's, in the big gauge: the game's size there
faces::Bytes g_strips[4];  // As in kSizes. The game's textures keep pointing at them.
std::atomic<bool> g_read = false;
std::uint32_t g_handles[5] = {};
const char* const kNames[] = {"Riku", "Kairi", "Sora", "Halloween Sora"};
int g_hp = 0;
std::uint32_t g_hurtAt = 0;
bool g_hurt = false;

DWORD WINAPI ReadThem(void*) {
    if (const std::wstring hed = RecomPackage(); !hed.empty()) {
        g_strips[0] = faces::Riku(hed);
        g_strips[1] = faces::Kairi(hed);
    }
    HMODULE self = nullptr;
    wchar_t dll[MAX_PATH];
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&ReadThem), &self);
    const DWORD m = GetModuleFileNameW(self, dll, MAX_PATH);
    for (int i = 0; i < 2 && m && m < MAX_PATH; ++i) {
        const std::wstring own = std::wstring(dll).substr(0, std::wstring(dll).find_last_of(L'\\') + 1) + (i ? L"kairi.dds" : L"riku.dds");
        if (GetFileAttributesW(own.c_str()) == INVALID_FILE_ATTRIBUTES) continue;
        faces::Bytes strip = faces::OwnStrip(own);
        Log("faces: your own %s %s", i ? "kairi.dds" : "riku.dds", strip.empty() ? "isn't three faces side by side in a DDS format KH1 takes: not used" : "is used");
        if (!strip.empty()) g_strips[i] = std::move(strip);
    }
    for (int i = 0; i < 2; ++i) faces::Circle(g_strips[i], kHole / kSizes[i]);
    Log("faces: Riku's %s, Kairi's %s", g_strips[0].empty() ? "not found" : "read",
        g_strips[1].empty() ? "not found" : "read");
    g_read = true;
    return 0;
}

// The section and the texture object are what the game makes of a model's own face (exe+0x27F6C0); the object starts as a
// copy of Sora's, which our character has before we change it. It is in none of the game's lists, so it stays when the room
// closes; for the same reason Sora's smaller face is a copy, picture and all.
std::uint32_t Make(int which, std::uintptr_t actor, bool own) {
    const std::uintptr_t space = PartnerSpace();
    if (!space) return 0;
    const std::uintptr_t face = Call<FromHandleFn>(kFromHandle)(Read<std::uint32_t>(actor + kFace));
    const std::uintptr_t like = face ? Call<FromHandleFn>(kFromHandle)(Read<std::uint32_t>(face + kFaceTexture)) : 0;
    if (!like || Read<std::uint32_t>(like + kTexMark) != kTexMarkIs) return 0;
    if (which >= kSoras) {
        const std::uintptr_t picture = Read<std::uintptr_t>(like + kTexPicture);
        if (!picture) return 0;
        const std::uint64_t size = std::uint64_t {Read<std::uint32_t>(picture + 12)} * Read<std::uint32_t>(picture + 16) * 4;
        // DXT files are smaller than that: no telling how far they go, so Sora's stays as it is.
        if (Read<std::uint32_t>(picture) != 0x20534444 || Read<std::uint32_t>(picture + 0x50) != 0x41 || size > (24 << 20)) return 0;
        const auto* from = reinterpret_cast<const std::uint8_t*>(picture);
        g_strips[which].assign(from, from + 128 + size);
        if (!faces::Usable(g_strips[which])) return 0;
        faces::Circle(g_strips[which], kHole / kSizes[which]);
    }
    const auto size = static_cast<std::uint16_t>(own ? kSizes[which] * 4 / 3 : kSizes[which]), wide = static_cast<std::uint16_t>(3 * size);
    const std::uintptr_t ours = space + 0x100000 + (own ? kOwn : which) * kOfSize, tex = ours + kOfSize - 0x200;
    std::memset(reinterpret_cast<void*>(ours), 0, kOfSize);
    std::memcpy(reinterpret_cast<void*>(tex), reinterpret_cast<const void*>(like), kTexSize);
    std::memset(reinterpret_cast<void*>(tex + kTexName), 0, kTexNameSize);
    strcpy_s(reinterpret_cast<char*>(tex + kTexName), kTexNameSize, own ? "kh1coop_own" : which == 0 ? "kh1coop_riku" : which == 1 ? "kh1coop_kairi" : which == kSoras ? "kh1coop_sora" : "kh1coop_soranm");
    Write<std::uint64_t>(tex + 8, 0);  // next in the list
    Write<std::uint64_t>(tex + kTexPicture, reinterpret_cast<std::uint64_t>(g_strips[which].data()));
    Write<std::uint64_t>(tex + kTexOnCard, 0);
    Write<std::uint64_t>(tex + kTexSource, ours + kFacePixels);
    Write<std::uint16_t>(tex + kTexWide, wide);
    Write<std::uint16_t>(tex + kTexHigh, size);
    Write<std::uint64_t>(tex + kTexState, 0x14);
    Write<std::uint64_t>(tex + kTexState + 8, 0);
    Write<std::uint32_t>(tex + kTexState + 16, 0);
    Call<UploadFn>(kUpload)(tex);
    if (!Read<std::uint64_t>(tex + kTexOnCard)) return 0;
    Write<std::uint32_t>(ours, wide);
    Write<std::uint32_t>(ours + 4, size);
    Write<std::uint32_t>(ours + kFaceTexture, Call<HandleOfFn>(kHandleOf)(tex));
    Write<std::uint32_t>(ours + kFaceTexture + 4, kFaceMark);
    Log("faces: %s's is ready", kNames[which]);
    return Call<HandleOfFn>(kHandleOf)(ours);
}

void __fastcall HookDrawFace(std::uintptr_t actor, int frame, int* at, float alpha) {
    if (IsPartner(actor)) {
        const std::uintptr_t n = Call<FromHandleFn>(kFromHandle)(Read<std::uint32_t>(actor + kNumbers));
        const int hp = n ? Read<std::int32_t>(n + kNumHp) : 1;
        const std::uint32_t now = GetTickCount();
        if (hp < g_hp) g_hurt = true, g_hurtAt = now;
        if (now - g_hurtAt > kHurtMs) g_hurt = false;
        g_hp = hp;
        frame = hp <= 0 ? faces::kBeaten : g_hurt ? faces::kHurt : GaugeAlarm() ? faces::kBeaten : faces::kFine;
    }
    g_draw(actor, frame, at, alpha);
}

}  // namespace

std::wstring RecomPackage() {
    wchar_t exe[MAX_PATH];
    const DWORD n = GetModuleFileNameW(reinterpret_cast<HMODULE>(Exe()), exe, MAX_PATH);
    if (!n || n >= MAX_PATH) return {};
    std::wstring images(exe), hed;
    images = images.substr(0, images.find_last_of(L'\\') + 1) + L"Image\\";
    WIN32_FIND_DATAW found;
    const HANDLE find = FindFirstFileW((images + L"*").c_str(), &found);
    if (find == INVALID_HANDLE_VALUE) return {};
    do {  // Steam: dt; Epic: the language
        hed = images + found.cFileName + L"\\Recom.hed";
        if (found.cFileName[0] == L'.' || GetFileAttributesW(hed.c_str()) == INVALID_FILE_ATTRIBUTES) hed.clear();
    } while (hed.empty() && FindNextFileW(find, &found));
    FindClose(find);
    return hed;
}

void FaceInit() {
    g_on = Hook(kDrawFace, reinterpret_cast<void*>(&HookDrawFace), reinterpret_cast<void**>(&g_draw));
    if (!g_on) return Log("faces: OFF");
    if (const HANDLE t = CreateThread(nullptr, 0, ReadThem, nullptr, 0, nullptr)) CloseHandle(t);
}

// Without one of ours Riku's and Kairi's circle stays empty (Sora's would be wrong) and Sora keeps the game's.
void GiveFace(std::uintptr_t actor, Character who) {
    static std::uintptr_t before = 0;
    static std::uint32_t games = 0;
    const int which = who == Character::kKairi ? 1 : who == Character::kRiku ? 0 : Read<std::int32_t>(Exe() + kWorld) == kHalloweenTown ? kHalloweens : kSoras;
    const auto has = Read<std::uint32_t>(actor + kFace);
    if (has && std::find(std::begin(g_handles), std::end(g_handles), has) != std::end(g_handles)) return;
    if (has) before = actor, games = has;  // a new character
    if (!has && before == actor) Write<std::uint32_t>(actor + kFace, games);  // Make starts from it
    if (g_on && !g_handles[which] && g_read && (which >= kSoras || !g_strips[which].empty())) g_handles[which] = Make(which, actor, false);
    if (g_handles[which] || which < kSoras) Write<std::uint32_t>(actor + kFace, g_handles[which]);
}

// Theirs while they are in another room, with no character of theirs here: 0 = not to be had yet.
std::uint32_t FaceAway(Character who) {
    const int which = who == Character::kKairi ? 1 : who == Character::kRiku ? 0 : Read<std::int32_t>(Exe() + kWorld) == kHalloweenTown ? kHalloweens : kSoras;
    const auto sora = Read<std::uintptr_t>(Exe() + kSoraActor);
    const std::uint32_t has = sora ? Read<std::uint32_t>(sora + kFace) : 0;
    static std::uintptr_t of = 0;
    static std::uint32_t games = 0;  // his own, of the model this room has loaded
    static bool tried[2] = {};
    const bool ours = has && std::find(std::begin(g_handles), std::end(g_handles), has) != std::end(g_handles);
    if (sora != of || (has && !ours && has != games)) of = sora, games = ours ? 0 : has, tried[0] = tried[1] = false;
    const bool his = which >= kSoras;
    if (!g_handles[which] && g_on && g_read && has && !ours && !tried[his] && (his || !g_strips[which].empty()))
        tried[his] = true, g_handles[which] = Make(which, sora, false);
    return g_handles[which] || !his ? g_handles[which] : games;  // his may be in a format we can't make smaller: then as it is
}

// The game picks among the three pictures itself there.
void OwnFace(Character who) {
    const auto sora = Read<std::uintptr_t>(Exe() + kSoraActor);
    if (!g_on || !g_read || !sora || who == Character::kSora || !Read<std::uint32_t>(sora + kFace)) return;
    FaceAway(Character::kSora);  // while his own is still to be seen here
    const int which = who == Character::kKairi ? 1 : 0;
    if (!g_handles[kOwn] && !g_strips[which].empty()) g_handles[kOwn] = Make(which, sora, true);
    if (g_handles[kOwn]) Write<std::uint32_t>(sora + kFace, g_handles[kOwn]);
}

}  // namespace kh1coop
