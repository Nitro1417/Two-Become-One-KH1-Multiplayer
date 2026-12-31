// kh1_screen.hpp's window, on a thread of its own: it keeps moving while the game's thread is busy.
#include "kh1_screen.hpp"

#include "kh1.hpp"

namespace kh1coop {
namespace {

SRWLOCK g_lock = SRWLOCK_INIT;
Screen g_wanted;
HWND g_game = nullptr, g_panel = nullptr;  // the panel's thread

Screen Wanted() {
    AcquireSRWLockShared(&g_lock);
    const Screen s = g_wanted;
    ReleaseSRWLockShared(&g_lock);
    return s;
}

BOOL CALLBACK FindGame(HWND w, LPARAM) {
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    if (pid != GetCurrentProcessId() || !IsWindowVisible(w) || GetWindow(w, GW_OWNER) ||
        GetWindowLongPtrW(w, GWL_EXSTYLE) & WS_EX_TOOLWINDOW)
        return TRUE;
    g_game = w;
    return FALSE;
}

void Tick() {
    static int alpha = 0;
    const Screen s = Wanted();
    if (s.kind == Screen::kNone && !IsWindowVisible(g_panel)) return;
    if (!g_game || !IsWindow(g_game)) g_game = nullptr, EnumWindows(FindGame, 0);
    RECT r {};
    if (s.kind == Screen::kNone || !g_game || GetForegroundWindow() != g_game || IsIconic(g_game) || !GetClientRect(g_game, &r) || !r.bottom) {
        alpha = 0;
        ShowWindow(g_panel, SW_HIDE);
        return;
    }
    alpha = (std::min)(255, alpha + 24);
    SetLayeredWindowAttributes(g_panel, 0, static_cast<BYTE>(alpha), LWA_ALPHA);
    POINT at {0, 0};
    ClientToScreen(g_game, &at);
    const int h = ScreenHeight(s.kind, r.bottom), w = (std::min)(static_cast<int>(r.right), s.kind == Screen::kAsk ? h * 2 : h * 9);
    SetWindowPos(g_panel, HWND_TOPMOST, at.x + (r.right - w) / 2, at.y + (s.low ? r.bottom - h * 5 / 4 : (r.bottom - h) / 2), w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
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
    ScreenDraw(mem, r.right, r.bottom, Wanted(), GetTickCount64());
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
    wc.lpszClassName = L"kh1coop_panel";
    if (RegisterClassExW(&wc))
        g_panel = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
                                  wc.lpszClassName, L"KH1 Co-op", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, wc.hInstance, nullptr);
    if (!g_panel) return Log("screen: no window (error %lu)", GetLastError()), 0;
    SetTimer(g_panel, 1, 33, nullptr);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) DispatchMessageW(&msg);
    return 0;
}

}  // namespace

void ScreenInit() {
    if (HANDLE t = CreateThread(nullptr, 0, PanelThread, nullptr, 0, nullptr)) CloseHandle(t);
}

void ScreenShow(const Screen& s) {
    static Screen last;
    if (s.kind != last.kind || (s.kind != Screen::kNone && std::wcscmp(s.title, last.title))) Log("screen: %ls", s.kind == Screen::kNone ? L"gone" : s.title);
    last = s;
    AcquireSRWLockExclusive(&g_lock);
    g_wanted = s;
    ReleaseSRWLockExclusive(&g_lock);
}

}  // namespace kh1coop
