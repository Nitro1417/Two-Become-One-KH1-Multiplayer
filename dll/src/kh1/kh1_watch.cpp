// The connection as the player sees it (as the KH2 mod's link_watch.cpp and wait_screen.cpp): a black wait says who we wait
// for, and when the other game goes silent the "Connection lost" screen comes up over a PAUSE, with Continue Alone and
// Title Screen. Waiting has no choice of its own: the screen goes by itself when they are back.
#include <windows.h>

#include <cwchar>

#include "kh1.hpp"
#include "kh1_screen.hpp"

namespace kh1coop {
namespace {

using namespace game;

constexpr std::uint32_t kWaitShownMs = 1000;  // a short wait says nothing
constexpr std::uint32_t kNoPickMs = 1500;     // a press meant for the fight is no choice

LinkWatch g_watch;
bool g_leaving = false;
std::uint32_t g_upSince = 0;
int g_selected = 0;

bool InRoom() { return Read<std::uint32_t>(Exe() + kAppMode) == kModeRoom; }

void Lost(std::uint32_t nowMs, Screen* s) {
    const std::uint32_t pressed = TakeButtons();
    PauseHold(true);
    if (!PauseHeldUp()) return void(g_upSince = 0);  // a menu or a load is still up: right after it
    if (!g_upSince) g_upSince = nowMs | 1, g_selected = 0;
    s->kind = Screen::kLost;
    s->selected = g_selected;
    std::swprintf(s->title, 80, L"Connection lost");
    std::swprintf(s->line, 80, L"Waiting for %hs to come back", PeerName());
    if (nowMs - g_upSince < kNoPickMs) return;
    if (pressed & kPadUp) g_selected = 0;
    if (pressed & kPadDown) g_selected = 1;
    s->selected = g_selected;
    if (!(pressed & kPadCross)) return;
    Log("lost: %s", g_selected ? "Title Screen" : "Continue Alone");
    g_leaving = g_selected != 0;
    g_watch.GoOnAlone();  // after the title screen as well: they know
    PauseHold(false);
    s->kind = Screen::kNone;
}

}  // namespace

void WatchFrame(std::uint32_t nowMs) {
    const LinkWatch::State before = g_watch.Now(), state = g_watch.Frame(LinkPeerAgeMs());
    if (state != before)
        Log("lost: %s", state == LinkWatch::kLost ? "nothing from the other game for 3 s" : "the other game is there");
    Screen s;
    if (g_leaving) {
        if (!InRoom()) g_leaving = false;
        else if (!PauseHeldUp()) GoToTitle();
    } else if (state == LinkWatch::kLost && InRoom()) {
        Lost(nowMs, &s);
    } else {
        PauseHold(false);
        g_upSince = 0;
        TakeButtons();
        if (LoadHeldMs() >= kWaitShownMs && state == LinkWatch::kConnected) {
            s.kind = Screen::kWait;
            std::swprintf(s.title, 80, L"Waiting for %hs to load in", PeerName());
            std::swprintf(s.line, 80, L"You'll continue together");
        }
    }
    ScreenShow(s);
}

}  // namespace kh1coop
