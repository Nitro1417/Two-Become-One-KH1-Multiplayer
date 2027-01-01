// The connection as the player sees it (as the KH2 mod's link_watch.cpp and wait_screen.cpp): a black wait says who we wait
// for, and when the other game goes silent the "Connection lost" screen comes up over a PAUSE, with Continue Alone and
// Title Screen. Waiting has no choice of its own: the screen goes by itself when they are back.
#include <windows.h>

#include <algorithm>
#include <cwchar>

#include "kh1.hpp"
#include "kh1_screen.hpp"

namespace kh1coop {
namespace {

using namespace game;

constexpr std::uint32_t kSpotSaysMs = 300;    // both there at about the same time: black for a moment, no words that only flash
constexpr std::uint32_t kWaitShownMs = 1000;  // a short wait says nothing
constexpr std::uint32_t kSpotPickMs = 500;    // ... nor is one that got us to the scene
constexpr std::uint32_t kNoPickMs = 1500;     // a press meant for the fight is no choice

LinkWatch g_watch;
bool g_leaving = false;
std::uint32_t g_upSince = 0;
int g_selected = 0;

bool InRoom() { return Read<std::uint32_t>(Exe() + kAppMode) == kModeRoom; }

// Asks over a held PAUSE: 0 or 1 once chosen, else -1.
int Ask(std::uint32_t nowMs, Screen* s, const wchar_t* title, const wchar_t* line, const wchar_t* first) {
    const std::uint32_t pressed = TakeButtons();
    PauseHold(true);
    if (!PauseHeldUp()) return g_upSince = 0, -1;  // a menu or a load is still up: right after it
    if (!g_upSince) g_upSince = nowMs | 1, g_selected = 0;
    s->kind = Screen::kAsk, s->paused = true;
    std::swprintf(s->title, 80, L"%ls", title);
    std::swprintf(s->line, 80, line, PeerName());
    std::swprintf(s->items[0], 40, L"%ls", first);
    std::swprintf(s->items[1], 40, L"Title Screen");
    if (nowMs - g_upSince >= kNoPickMs) {
        if (pressed & kPadUp) g_selected = 0;
        if (pressed & kPadDown) g_selected = 1;
    }
    s->selected = g_selected;
    if (nowMs - g_upSince < kNoPickMs || !(pressed & kPadCross)) return -1;
    Log("screen: %ls: %ls", title, s->items[g_selected]);
    PauseHold(false);
    s->kind = Screen::kNone;
    g_leaving = g_selected == 1;
    return g_selected;
}

}  // namespace

void WatchFrame(std::uint32_t nowMs) {
    if (Screen s; TitleScreen(&s)) return ScreenShow(s);
    if (!CoopOn()) {
        g_watch = LinkWatch {};
        PauseHold(false);
        return ScreenShow(Screen {});
    }
    if (Screen s; GummiScreen(&s)) return ScreenShow(s);
    const LinkWatch::State before = g_watch.Now(), state = g_watch.Frame(LinkPeerAgeMs());
    if (state != before)
        Log("lost: %s", state == LinkWatch::kLost ? "nothing from the other game for 3 s" : "the other game is there");
    Screen s;
    if (g_leaving) {
        if (!InRoom()) g_leaving = false;
        else if (!PauseHeldUp()) GoToTitle();
    } else if (state == LinkWatch::kLost && InRoom()) {
        if (Ask(nowMs, &s, L"Connection lost", L"Waiting on %hs to come back", L"Continue Alone") >= 0)
            g_watch.GoOnAlone();  // after the title screen as well: they know
    } else if (state == LinkWatch::kConnected && StoryAsks() && InRoom()) {
        if (Ask(nowMs, &s, L"Your story is further", L"In co-op, %hs's story counts for both", L"Play their story") == 0) StoryAgree();
    } else {
        PauseHold(false);
        g_upSince = 0;
        const std::uint32_t pressed = TakeButtons(), back = Call<bool(__fastcall*)()>(kCircleConfirms)() ? 0x4000 : 0x2000;
        const std::uint32_t spot = state == LinkWatch::kConnected ? SpotHeldMs() : 0;
        if (spot >= kSpotPickMs && pressed & back && !SpotPlays()) SpotLeave();
        const bool scene = SceneHeldMs() || StillInScene(LinkNewest());
        if (spot) {  // nothing of it may be seen before, so at once
            s.kind = Screen::kWait, s.black = true;
            if (spot < kSpotSaysMs) return ScreenShow(s);
            const Pose* peer = LinkNewest();
            const bool after = SpotAfterPick();
            std::swprintf(s.title, 80, after ? L"Waiting on %hs to choose" : peer && peer->holds & 32 ? L"%hs is waiting at another story event" : L"Waiting on %hs to come here too", PeerName());
            if (SpotPlays()) std::swprintf(s.title, 80, L"Waiting on %hs to get ready", PeerName());
            if (after || SpotPlays()) std::swprintf(s.line, 80, SpotPlays() ? L"You'll start together" : L"You'll continue together");
            else std::swprintf(s.line, 80, L"%ls: %ls", back == 0x2000 ? L"B / Circle" : L"A / Cross", RoamCanGoBack() ? L"go back to the last room" : L"go on alone");
        } else if ((std::max)(LoadHeldMs(), SceneHeldMs()) >= kWaitShownMs && state == LinkWatch::kConnected) {
            s.kind = Screen::kWait;
            const Pose* peer = LinkNewest();
            const bool asked = peer && ComingMs(peer) && OwnDive(peer->world, peer->room);  // the three questions
            std::swprintf(s.title, 80, asked ? L"Waiting on %hs to choose" : PlayWaits() ? L"Waiting on %hs to finish too" : scene ? L"Waiting on %hs to finish the scene" : ComingMs(peer) ? L"Waiting on %hs to come here too" : L"Waiting on %hs to load in", PeerName());
            std::swprintf(s.line, 80, L"You'll continue together");
        }
    }
    ScreenShow(s);
}

}  // namespace kh1coop
