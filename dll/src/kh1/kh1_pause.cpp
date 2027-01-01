// The game's PAUSE, shared by two players in the same room (PauseShare in kh1_proto.hpp), and held up behind the
// "Connection lost" screen (kh1_watch.cpp). The full menu stays each player's own.
//
// PAUSE is a loop inside exe+0x17F590 that runs until Start is pressed. The game calls it from its menu step only in a fight
// or an event; to follow the other player we call it ourselves, also outside a fight, with Start "pressed" for that one
// look. To end it we do the same while the loop reads the pad.
#include "kh1.hpp"

namespace kh1coop {
namespace {

using namespace game;

using MenuFn = std::int64_t(__fastcall*)();
using PauseFn = std::int32_t(__fastcall*)();
using PadFn = void(__fastcall*)();
MenuFn g_menu = nullptr;
PauseFn g_pause = nullptr;
PadFn g_pad = nullptr;

PauseShare g_share;
bool g_inside = false;               // in the game's loop
bool g_held = false, g_ours = false;  // the lost screen wants it up; it is (still) up for that screen
std::uint32_t g_buttons = 0;
int g_reads = 0;                     // pad reads since our last frame

std::uint32_t Now(std::uintptr_t at) { return Read<std::uint32_t>(Exe() + at); }
bool Up() { return g_inside && Now(kPauseOn); }
// A Gummi flight's PAUSE (Continue, Select World) is a menu of its own, not the loop: step 0 = none, 4 = up.
bool InFlight() { return Now(kAppMode) == kModeGummi && Now(kMenuKind) == kFlightMenu; }
bool FlightUp() { return InFlight() && Now(kMenuStep) >= 1 && Now(kMenuStep) <= 4; }
bool Wanted() { return g_held || (!g_ours && g_share.Wants()); }
void Press(bool down) {
    const std::uint32_t b = Now(kPressed);
    Write<std::uint32_t>(Exe() + kPressed, down ? b | kPadStart : b & ~kPadStart);
}

// Start opens and closes it, so Start it is. A few reads' patience first: our own player's Start is news to g_share too.
void FlightPause() {
    static int reads = 0;
    const std::uint32_t step = Now(kMenuStep);
    const bool up = FlightUp();
    const bool due = InFlight() && g_share.Wants() != up && (up ? step == 4 && Now(kMenuOpen) : step == 0 && !Now(kMenuBusy) && !Now(kMenuOff) && FlyingTogether());
    reads = due ? reads + 1 : 0;
    if (reads && reads % 40 == 5) Press(true);
}

bool MayOpen() {
    return Now(kAppMode) == kModeRoom && Now(kMenuKind) <= 2 && !Read<std::uint8_t>(Exe() + kMenuStep) && !Now(kMenuBusy) &&
           !Now(kMenuOff) && !Now(kMenuOpen) && !Now(kLoading) && !Now(kCountdown) && !Now(kFading) && !Now(kPauseOff) &&
           !Now(kPauseOff2) && Now(kFadeLevel) == 0x80 && !(Now(kScriptState) & kScriptsStop);
}

std::int32_t __fastcall HookPause() {
    g_inside = true;
    const std::int32_t r = g_pause();
    g_inside = false;
    return r;
}

std::int64_t __fastcall HookMenu() {
    if (Wanted() && MayOpen()) {
        Press(true);
        const std::int32_t r = Call<PauseFn>(kPauseLoop)();  // through our hook; back once it is over
        Press(false);
        if (r >= 0) return r;  // the game is closing down
    }
    return g_menu();
}

void __fastcall HookPad() {
    g_pad();
    g_buttons |= Now(kPressed);
    if (g_held || SpotHeldMs()) Press(false);  // only the screen's own choices end it
    if (!g_inside) return FlightPause();
    if (++g_reads > 2) FrameWork();  // the loop runs without the frame call we get otherwise
    if (Up() && !Wanted()) Press(true);
}

}  // namespace

bool PauseInit() {
    const bool ok = Hook(kPauseLoop, reinterpret_cast<void*>(&HookPause), reinterpret_cast<void**>(&g_pause)) &&
                    Hook(kMenuFrame, reinterpret_cast<void*>(&HookMenu), reinterpret_cast<void**>(&g_menu)) &&
                    Hook(kReadPad, reinterpret_cast<void*>(&HookPad), reinterpret_cast<void**>(&g_pad));
    if (!ok) Log("pause: OFF: each player has their own");
    return ok;
}

void PausePlace(Pose* mine) {
    if ((Up() && !g_ours) || FlightUp()) mine->flags |= kPaused;
    mine->pauseCount = g_share.count;
}

void PauseFrame(const Pose* peer, const Pose& mine) {
    g_reads = 0;
    const bool up = Up() || FlightUp();
    if (g_held) g_ours = true;
    if (g_ours) {
        if (!g_held && !up) g_ours = false, g_share = PauseShare {}, g_share.count = mine.pauseCount;
        return;
    }
    static bool was = false;
    const bool wanted = g_share.Wants();
    const bool together = peer && LinkPeerAgeMs() < 2000 && (FlyingTogether() || (peer->flags & kInRoom && mine.flags & kInRoom &&
                      peer->world == mine.world && peer->room == mine.room));
    g_share.Frame(up, together, together && peer->flags & kPaused, together ? peer->pauseCount : 0);
    if (up != was) Log("pause: %s (%s)", up ? "on" : "off", up == wanted ? "the other player" : "this player");
    was = up;
}

bool FlightPaused() { return FlightUp(); }
void PauseHold(bool on) { g_held = on; }
bool PauseHeldUp() { return g_ours && Up(); }

std::uint32_t TakeButtons() {
    const std::uint32_t b = g_buttons;
    g_buttons = 0;
    return b;
}

}  // namespace kh1coop
