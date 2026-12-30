#pragma once
// KH1 co-op DLL: what its files share. kh1_main.cpp starts everything; kh1_link.cpp talks to the other game;
// kh1_partner.cpp shows the other player; kh1_roam.cpp is F6, waiting for each other on loads and the messages.
#include <cstdint>
#include <cstring>

#include "kh1_game.hpp"
#include "kh1_proto.hpp"

namespace kh1coop {

void Log(const char* fmt, ...);
std::uintptr_t Exe();                                         // the exe's base, 0 = not a KH1 we know: do nothing
bool Setting(const char* key, char* out, unsigned size);      // [kh1coop] key= in kh1coop.ini, false = not there
bool Hook(const game::Function& f, void* detour, void** original);

template <typename T>
T Read(std::uintptr_t at) {
    T v;
    std::memcpy(&v, reinterpret_cast<const void*>(at), sizeof(T));
    return v;
}
template <typename T>
void Write(std::uintptr_t at, T v) {
    std::memcpy(reinterpret_cast<void*>(at), &v, sizeof(T));
}
template <typename F>
F Call(const game::Function& f) {
    return reinterpret_cast<F>(Exe() + f.at);
}

Pose LocalPose(std::uint32_t nowMs);      // what this game's own player is doing (kh1_main.cpp)

void LinkInit(Character mine, bool host);
void LinkFrame(const Pose& mine, std::uint32_t nowMs);
bool LinkPartner(std::uint32_t nowMs, Pose* out);  // the other player's pose to show now; false = not connected
const Pose* LinkNewest();                          // the last thing heard of them, not smoothed; null = not connected
std::uint32_t LinkPeerAgeMs();
bool LinkHost();
const char* PeerName();   // also after they left

void BackgroundInit();  // test mode without window focus or real input (kh1_background.cpp); off in normal play

bool PartnerInit();
void PartnerFrame(const Pose* partner, const Pose& mine, std::uint32_t nowMs);  // null = nobody to show

void SaveInit(bool coop);  // the co-op save file instead of the player's own (kh1_save.cpp)
void SaveFrame();

void FrameWork();          // everything we do in a frame (kh1_main.cpp)

bool PauseInit();
void PausePlace(Pose* mine);
void PauseFrame(const Pose* peer, const Pose& mine);
void PauseHold(bool on);        // keeps the game paused, whatever Start does
bool PauseHeldUp();             // it is, because of that
std::uint32_t TakeButtons();    // what was pressed since the last call

void WatchFrame(std::uint32_t nowMs);  // the waiting message and the connection-lost screen (kh1_watch.cpp)
std::uint32_t LoadHeldMs();            // how long the black screen has waited for the other player, 0 = it doesn't
void GoToTitle();                      // now, or nothing if it can't be done yet: ask again

void RoamInit(bool solo);
void RoamPlace(Pose* mine, std::uint32_t nowMs);   // fills in flags and entrance
void RoamFrame(const Pose* peer, const Pose& mine, std::uint32_t nowMs);
void Notice(const char* title, const char* line1, const char* line2 = nullptr, std::uint32_t until = 0);  // shown once the player can see it

}  // namespace kh1coop
