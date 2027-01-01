// What the mod has to say, in the game's own picture (as the KH2 mod's screen_text.cpp): the game puts a frame together and
// ends it with its fade to black, and our lines go on top of that with the menus' letters. So they are there in a real
// Fullscreen game as well, where no window shows. When the game can't draw them (its letters aren't loaded yet, or it isn't
// drawing at all) kh1_screen.hpp's window says the same; that one is on a thread of its own.
#include "kh1_screen.hpp"

#include <atomic>

#include "kh1.hpp"
#include "kh1_proto.hpp"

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

void (*g_realPicture)() = nullptr;
std::atomic<std::uint64_t> g_drawnAt {0};

void Text(const char* text, int x, int y, int size, std::uint32_t colour) {
    std::uint8_t letters[96];
    GameText(text, letters, sizeof letters);
    const auto draw = reinterpret_cast<void (*)(int, std::uint32_t, int, int, const void*, int)>(Exe() + game::kDrawText.at);
    draw(2, 0x80000000, x + 1, y + 1, letters, size);
    draw(2, colour, x, y, letters, size);
}

void DrawInPicture(const Screen& s) {
    using namespace game;
    const auto at = Exe();
    if (!s.low) {  // the rest steps back
        const auto by = Read<std::uint64_t>(at + kDarkenBy);
        Write<std::uint64_t>(at + kDarkenBy, s.black ? 0x180000000 : 0x1801C1C1C);
        reinterpret_cast<void (*)()>(at + kDarken.at)();
        Write(at + kDarkenBy, by);
    }
    ScreenDrawLines(s, LinesOf(s));
}

void HookPicture() {
    TagDraw();
    GummiDraw();
    NoticeDraw();
    const Screen s = Wanted();
    if (s.kind != Screen::kNone && Read<std::uint64_t>(Exe() + game::kLetters) && Read<int>(Exe() + game::kLetterSize) > 0) {
        DrawInPicture(s);
        if (GetTickCount64() - g_drawnAt > 1000) Log("screen: in the game's picture");
        g_drawnAt = GetTickCount64();
    }
    g_realPicture();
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
    if (s.kind == Screen::kNone || GetTickCount64() - g_drawnAt < 500 || !g_game || GetForegroundWindow() != g_game || IsIconic(g_game) || !GetClientRect(g_game, &r) || !r.bottom) {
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

void ScreenLetters(const char* text, int x, int y, int size, std::uint32_t colour) {
    std::uint8_t letters[96];
    GameText(text, letters, sizeof letters);
    reinterpret_cast<void (*)(int, std::uint32_t, int, int, const void*, int)>(Exe() + game::kDrawText.at)(2, colour, x, y, letters, size);
}

void ScreenDrawLines(const Screen& s, const ScreenLines& p) {
    if (!s.title[0]) return;  // only black yet
    const bool ask = s.kind == Screen::kAsk;
    const int size = Read<int>(Exe() + game::kLetterSize);
    char text[96];
    const auto line = [&](const wchar_t* w, int y, int percent, std::uint32_t colour) {
        WideCharToMultiByte(CP_ACP, 0, w, -1, text, sizeof text, nullptr, nullptr);
        text[sizeof text - 1] = 0;
        Text(text, 256, y, size * percent / 100, colour);
    };
    line(s.title, p.title, 115, 0x80F0F0F0);
    line(s.line, p.line, 85, 0x80B0A8A0);
    for (int i = 0; ask && i < 2; ++i) line(s.items[i], p.items[i], 100, i == s.selected ? 0x8040C8F0 : 0x80807870);
    for (int i = 0, lit = static_cast<int>(GetTickCount64() / 400 % 3); !ask && i < 3; ++i)
        Text(".", 256 + (i - 1) * 10, p.dots, size, i == lit ? 0x8040C8F0 : 0x80605850);
}

void ScreenInit() {
    Hook(game::kPicture, reinterpret_cast<void*>(HookPicture), reinterpret_cast<void**>(&g_realPicture));
    if (HANDLE t = CreateThread(nullptr, 0, PanelThread, nullptr, 0, nullptr)) CloseHandle(t);
}

void ScreenShow(const Screen& s) {
    static Screen last;
    if (s.kind != last.kind || (s.kind != Screen::kNone && std::wcscmp(s.title, last.title))) if (s.kind == Screen::kNone || s.title[0]) Log("screen: %ls", s.kind == Screen::kNone ? L"gone" : s.title);
    last = s;
    AcquireSRWLockExclusive(&g_lock);
    g_wanted = s;
    ReleaseSRWLockExclusive(&g_lock);
}

}  // namespace kh1coop
