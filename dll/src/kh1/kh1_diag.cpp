// kh1_diag.hpp's window, at the middle left over the game's: see-through, never takes focus or clicks, only there while the
// game's window is in front. It has a thread of its own, started the first time F3 asks for it.
#include "kh1_diag.hpp"

#include "kh1.hpp"

namespace kh1coop {
namespace {

SRWLOCK g_lock = SRWLOCK_INIT;
DiagText g_text;
bool g_wanted = false;                     // both under g_lock
bool g_shown = false, g_started = false;   // the game's thread
HWND g_game = nullptr, g_panel = nullptr;  // the panel's
int g_letters = 16;

DiagText Text(bool* wanted) {
    AcquireSRWLockShared(&g_lock);
    const DiagText t = g_text;
    *wanted = g_wanted;
    ReleaseSRWLockShared(&g_lock);
    return t;
}

BOOL CALLBACK FindGame(HWND w, LPARAM) {
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    if (pid != GetCurrentProcessId() || !IsWindowVisible(w) || GetWindow(w, GW_OWNER) || GetWindowLongPtrW(w, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) return TRUE;
    g_game = w;
    return FALSE;
}

void Tick() {
    bool wanted;
    const DiagText t = Text(&wanted);
    if (!wanted && !IsWindowVisible(g_panel)) return;
    if (!g_game || !IsWindow(g_game)) g_game = nullptr, EnumWindows(FindGame, 0);
    RECT r {};
    if (!wanted || !t.count || !g_game || GetForegroundWindow() != g_game || IsIconic(g_game) || !GetClientRect(g_game, &r) || !r.bottom)
        return void(ShowWindow(g_panel, SW_HIDE));
    POINT at {0, 0};
    ClientToScreen(g_game, &at);
    g_letters = DiagLetters(r.bottom);
    HDC dc = GetDC(g_panel);
    const SIZE s = DiagSize(dc, t, g_letters);
    ReleaseDC(g_panel, dc);
    SetWindowPos(g_panel, HWND_TOPMOST, at.x + g_letters, at.y + (r.bottom - s.cy) / 2, s.cx, s.cy, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(g_panel, nullptr, FALSE);
}

void Paint(HWND w) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(w, &ps);
    RECT r;
    GetClientRect(w, &r);
    HDC mem = CreateCompatibleDC(dc);
    HBITMAP bmp = CreateCompatibleBitmap(dc, r.right, r.bottom);
    HGDIOBJ old = SelectObject(mem, bmp);
    bool wanted;
    DiagDraw(mem, r.right, r.bottom, Text(&wanted), g_letters);
    BitBlt(dc, 0, 0, r.right, r.bottom, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
    EndPaint(w, &ps);
}

LRESULT CALLBACK PanelProc(HWND w, UINT msg, WPARAM a, LPARAM b) {
    switch (msg) {
        case WM_TIMER: return Tick(), 0;
        case WM_PAINT: return Paint(w), 0;
        case WM_ERASEBKGND: return 1;
        case WM_NCHITTEST: return HTTRANSPARENT;
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    }
    return DefWindowProcW(w, msg, a, b);
}

DWORD WINAPI PanelThread(void*) {
    using SetDpi = HANDLE(WINAPI*)(HANDLE);  // the game's window is measured in real pixels
    if (const auto f = reinterpret_cast<SetDpi>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetThreadDpiAwarenessContext")))
        f(reinterpret_cast<HANDLE>(static_cast<LONG_PTR>(-4)));
    WNDCLASSEXW wc {sizeof(wc)};
    wc.lpfnWndProc = PanelProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"kh1coop_diag";
    if (RegisterClassExW(&wc))
        g_panel = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST, wc.lpszClassName,
                                  L"KH1 Co-op diagnostics", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, wc.hInstance, nullptr);
    if (!g_panel) return Log("panel: no window (error %lu)", GetLastError()), 0;
    SetLayeredWindowAttributes(g_panel, 0, 215, LWA_ALPHA);
    SetTimer(g_panel, 1, 100, nullptr);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) DispatchMessageW(&msg);
    return 0;
}

void Show(bool on) {
    g_shown = on;
    AcquireSRWLockExclusive(&g_lock);
    g_wanted = on, g_text.count = 0;
    ReleaseSRWLockExclusive(&g_lock);
    if (!on || g_started) return;
    if (HANDLE t = CreateThread(nullptr, 0, PanelThread, nullptr, 0, nullptr)) CloseHandle(t), g_started = true;
}

bool F3Pressed() {
    static bool was = false;
    DWORD pid = 0;
    const bool now = GetAsyncKeyState(VK_F3) & 0x8000 && GetWindowThreadProcessId(GetForegroundWindow(), &pid) && pid == GetCurrentProcessId();
    const bool pressed = now && !was;
    was = now;
    return pressed;
}

// A player heard no music at the first boss (2026-12-31), and nothing in the log could say why.
void SongFrame(std::uint32_t nowMs) {
    using namespace game;
    static std::uint32_t since = 0;
    static int was = -1, next = -1;
    static std::int32_t wasSongs[2] {};
    if (nowMs - since < 1000 || Read<std::uint32_t>(Exe() + kLoading)) return;
    since = nowMs;
    int plays = 0, n = 0;
    for (auto at = Read<std::uintptr_t>(Exe() + kPlaying); at && n < 256; at = Read<std::uintptr_t>(at + 8), ++n) {
        const auto slot = Read<std::int32_t>(at + 0x30);
        if ((slot == 0 || slot == 1) && !Read<std::int32_t>(at + 0x3C)) plays |= 1 << slot;
    }
    const auto flags = Read<std::uint32_t>(Exe() + kStateFlags);
    const std::int32_t songs[2] {Read<std::int32_t>(Exe() + kSongs), Read<std::int32_t>(Exe() + kSongs + 4)};
    const int state = plays | (flags & kFightSong ? 4 : 0) | (flags & kNoFightSong ? 8 : 0) | (Read<std::uint32_t>(Exe() + kSongsHeld) ? 16 : 0);
    const bool settled = state == next;  // two looks the same: not in the middle of a change
    next = state;
    if (!settled || (state == was && songs[0] == wasSongs[0] && songs[1] == wasSongs[1])) return;
    was = state, wasSongs[0] = songs[0], wasSongs[1] = songs[1];
    Log("music: %s (songs %d and %d%s%s%s)", plays == 3 ? "both play" : plays == 2 ? "the fight's plays" : plays ? "the room's plays" : "NONE plays",
        songs[0], songs[1], state & 4 ? ", a fight" : "", state & 8 ? ", fight's kept off" : "", state & 16 ? ", both held" : "");
}

}  // namespace

void DiagInit() {
    char v[8];
    if (Setting("DIAG_HUD", v, sizeof(v)) && v[0] == '1') Show(true);
}

void DiagFrame(const Pose& mine, std::uint32_t nowMs) {
    static std::uint32_t since = 0, frames = 0;
    ++frames;
    SongFrame(nowMs);
    if (F3Pressed()) {
        Show(!g_shown);
        Log("panel: %s (F3)", g_shown ? "shown" : "hidden");
    }
    if (nowMs - since < 250) return;
    const int fps = static_cast<int>(frames * 1000 / (nowMs - since));
    since = nowMs, frames = 0;
    if (!g_shown) return;
    const Pose* const them = LinkNewest();
    const LinkMeter& q = LinkQuality();
    const FoeCount foes = FightCount();
    DiagFacts f {CoopOn(), LinkSetUp(), LinkHost(), LinkSteam(), them != nullptr, LinkPeerAgeMs(), q.Ping(), q.Jitter(), q.In(), q.Out(), q.Loss(), q.Late(),
                 mine.world, mine.room, them ? them->world : 0, them ? them->room : 0, foes.here, foes.copies, FightRuns(), false, EnemyHp(), fps, {}};
    f.together = them && them->world == mine.world && them->room == mine.room;
    strcpy_s(f.name, PeerName());
    const DiagText t = Describe(f);
    AcquireSRWLockExclusive(&g_lock);
    g_text = t;
    ReleaseSRWLockExclusive(&g_lock);
}

}  // namespace kh1coop
