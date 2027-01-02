// Riku's own moves in the game (kh1_riku.hpp): his motions are read once in the background, then every drawing of him asks which
// of Sora's motions is playing and gets his own in its place, if he has one. RIKU_MOVES=0 in kh1coop.ini leaves it out.
#include <windows.h>

#include <atomic>
#include <cstdlib>

#include "kh1.hpp"
#include "kh1_faces.hpp"
#include "kh1_game.hpp"
#include "kh1_riku.hpp"

namespace kh1coop {
namespace {

using namespace game;

faces::Bytes g_motions, g_model;
riku::Body g_body;
riku::Moves g_moves;
std::atomic<bool> g_read = false, g_ready = false;
bool g_started = false, g_known = false;

DWORD WINAPI MakeThem(void*) {
    if (g_moves.Load(g_motions, g_model, g_body)) {
        g_ready = true;
        Log("riku: his own moves are ready");
    } else Log("riku: his moves in Re:Chain of Memories aren't the ones we know: he moves as Sora does");
    g_motions = {}, g_model = {};
    return 0;
}

std::uintptr_t FromHandle(std::uint32_t handle) { return Call<std::uintptr_t(__fastcall*)(std::uint32_t)>(kFromHandle)(handle); }

// His move for what this Sora is doing. The motion has to be the very one of the table: a room's or an enemy's set may have
// something else under the same number.
const riku::Move* MoveFor(std::uintptr_t actor) {
    if (Read<std::uint32_t>(actor + kMotionFlags) & kMotionsLent) return nullptr;
    const std::uint32_t slot = Read<std::uint32_t>(actor + kMotion) & 0xFFFF, played = Read<std::uint32_t>(actor + kMotionPlayed) & 0xFFFF;
    const std::uintptr_t list = FromHandle(Read<std::uint32_t>(actor + kMotionTables + 4)), slots = FromHandle(Read<std::uint32_t>(actor + kMotionTables + 8));
    if (!list || !slots || slot >= static_cast<std::uint32_t>(kMotionSlots)) return nullptr;
    const std::uint32_t first = Read<std::uint32_t>(slots + 4 * slot) & 0xFFF;
    if (first == 0xFFF || played < first || played > first + 2) return nullptr;
    const std::uintptr_t motion = FromHandle(Read<std::uint32_t>(list + 4 * played));
    return motion ? riku::Find(slot, played - first, Read<std::uint32_t>(motion + kMotionFrames)) : nullptr;
}

DWORD WINAPI ReadThem(void*) {
    const std::wstring hed = RecomPackage();
    if (!hed.empty()) g_motions = faces::FromPackage(hed, {0xA4, 0x13, 0x1F, 0xB2, 0x47, 0x2D, 0x90, 0xA1, 0x76, 0x25, 0x4A, 0xC7, 0x7C, 0x70, 0xD7, 0xD4}, nullptr);  // PLAYER/0101/PL0101.ANN
    if (!hed.empty()) g_model = faces::FromPackage(hed, {0x86, 0x2D, 0x74, 0x26, 0xBD, 0xF3, 0xE5, 0x6A, 0x78, 0xF7, 0xD2, 0x10, 0x9F, 0x9F, 0xB1, 0x0D}, nullptr);    // PLAYER/0101/PL0101.MDL
    if (g_motions.empty() || g_model.empty()) return Log("riku: no Re:Chain of Memories here: he moves as Sora does"), 0;
    g_read = true;
    return 0;
}

}  // namespace

void RikuInit() {
    char on[8];
    if (Setting("RIKU_MOVES", on, sizeof(on)) && !std::atoi(on)) return Log("riku: RIKU_MOVES=0: he moves as Sora does");
    if (const HANDLE t = CreateThread(nullptr, 0, ReadThem, nullptr, 0, nullptr)) CloseHandle(t);
}

// His body in this room, once it is made.
void RikuBody(const FileJoint* joints, int count) {
    if (!g_started) g_known = g_body.Set(joints, count);
}

bool RikuPose(riku::Figure* figure, std::uintptr_t actor, std::uintptr_t skeleton, Matrix* joints) {
    if (!g_started && g_read && g_known) {  // the work is done once, a moment in the background
        g_started = true;
        if (const HANDLE t = CreateThread(nullptr, 0, MakeThem, nullptr, 0, nullptr)) CloseHandle(t);
    }
    if (!g_ready) return false;
    Matrix base = *reinterpret_cast<const Matrix*>(skeleton + kSkelBase);
    std::memcpy(base.m[3], reinterpret_cast<const void*>(skeleton + kSkelPlace), 3 * sizeof(float));
    return figure->Frame(g_moves, g_body, InScene() ? nullptr : MoveFor(actor), Read<float>(actor + kMotionTime), base, GetTickCount(), joints);
}

}  // namespace kh1coop
