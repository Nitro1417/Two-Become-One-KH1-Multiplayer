// Background test mode, for testing the mod while someone uses the PC. On only when the game is started with the
// environment variable KH1COOP_VPAD=<udp port> (nothing sets it but our own test scripts), as KH2's KH2COOP_VPAD.
// The game then believes its window is in front, but
//   - the window never comes to the front: it opens behind the others and can't be activated;
//     Windows puts it in front all the same at times (somebody closes a window, or goes to another desktop): then the
//     window that was in front before gets that back at once;
//   - it hears no real keyboard, mouse or controller and sends none anything (a KH2 test copy once took the real
//     controller away from another game);
//   - its only controller is this one: "KH1V" + XINPUT_GAMEPAD (12 bytes) sent to 127.0.0.1:<port>. Neutral when
//     nothing arrived for half a second, so a dead script can't hold a button.
#include <winsock2.h>
#include <windows.h>
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include <hidsdi.h>
#include <xinput.h>

#include <cstdlib>
#include <cstring>

#include "kh1.hpp"

namespace kh1coop {
// Points the exe's import of `dll` (by name, or by ordinal when name is null) at `hook`. The previous pointer, or null.
void* PatchImport(const char* dll, const char* name, WORD ordinal, void* hook) {
    auto* base = reinterpret_cast<std::uint8_t*>(Exe());
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    for (auto* d = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress); d->Name; ++d) {
        if (_stricmp(reinterpret_cast<const char*>(base + d->Name), dll) != 0) continue;
        auto* names = reinterpret_cast<IMAGE_THUNK_DATA64*>(base + d->OriginalFirstThunk);
        auto* iat = reinterpret_cast<IMAGE_THUNK_DATA64*>(base + d->FirstThunk);
        for (; names->u1.AddressOfData; ++names, ++iat) {
            const bool byOrdinal = IMAGE_SNAP_BY_ORDINAL64(names->u1.Ordinal);
            if (byOrdinal ? name || IMAGE_ORDINAL64(names->u1.Ordinal) != ordinal
                          : !name || std::strcmp(reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData)->Name, name) != 0)
                continue;
            DWORD old;
            if (!VirtualProtect(&iat->u1.Function, sizeof(void*), PAGE_READWRITE, &old)) return nullptr;
            void* previous = reinterpret_cast<void*>(iat->u1.Function);
            iat->u1.Function = reinterpret_cast<ULONGLONG>(hook);
            VirtualProtect(&iat->u1.Function, sizeof(void*), old, &old);
            return previous;
        }
    }
    return nullptr;
}

namespace {

constexpr WORD kPadF6 = 0x800;  // no pad has it: F6 on the keyboard, which isn't heard here

SOCKET g_socket = INVALID_SOCKET;
XINPUT_GAMEPAD g_pad = {};
DWORD g_packet = 0;
ULONGLONG g_heard = 0;
HWND g_window = nullptr;

// ---- the window
BOOL CALLBACK FindWindowOfGame(HWND w, LPARAM) {
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    if (pid != GetCurrentProcessId() || !IsWindowVisible(w) || GetWindow(w, GW_OWNER)) return TRUE;
    g_window = w;
    SetWindowLongPtrW(w, GWL_EXSTYLE, GetWindowLongPtrW(w, GWL_EXSTYLE) | WS_EX_NOACTIVATE);
    SetWindowPos(w, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    return FALSE;
}
HWND WINAPI InFront() {
    if (!g_window || !IsWindow(g_window)) g_window = nullptr, EnumWindows(FindWindowOfGame, 0);
    return g_window ? g_window : GetForegroundWindow();
}
HWND WINAPI Create(DWORD ex, LPCSTR cls, LPCSTR title, DWORD style, int x, int y, int w, int h, HWND parent, HMENU menu,
                   HINSTANCE inst, LPVOID p) {
    if (parent) return CreateWindowExA(ex, cls, title, style, x, y, w, h, parent, menu, inst, p);
    const HWND made = CreateWindowExA((ex | WS_EX_NOACTIVATE) & ~WS_EX_TOPMOST, cls, title, style & ~WS_VISIBLE, x, y, w,
                                      h, parent, menu, inst, p);
    if (made && style & WS_VISIBLE) SetWindowPos(made, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    return made;
}
BOOL WINAPI Show(HWND w, int how) {
    if (how == SW_HIDE) return ShowWindow(w, how);
    return SetWindowPos(w, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
}
BOOL WINAPI Place(HWND w, HWND, int x, int y, int cx, int cy, UINT flags) {
    return SetWindowPos(w, HWND_BOTTOM, x, y, cx, cy, (flags | SWP_NOACTIVATE) & ~SWP_NOZORDER);
}
bool Theirs(HWND w) {  // a window of the person at the PC that can be in front
    if (!w || !IsWindow(w) || !IsWindowVisible(w) || IsIconic(w) || GetWindowLongPtrW(w, GWL_EXSTYLE) & (WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW)) return false;
    int hidden = 0;  // on another desktop
    using CloakFn = HRESULT(WINAPI*)(HWND, DWORD, PVOID, DWORD);
    static const HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    static const auto cloak = dwm ? reinterpret_cast<CloakFn>(GetProcAddress(dwm, "DwmGetWindowAttribute")) : nullptr;
    return !cloak || FAILED(cloak(w, 14 /* DWMWA_CLOAKED */, &hidden, sizeof(hidden))) || !hidden;
}
DWORD WINAPI KeepBehind(void*) {
    HWND before = nullptr;
    for (int times = 0;; Sleep(10)) {
        const HWND front = GetForegroundWindow();
        DWORD pid = 0;
        if (front) GetWindowThreadProcessId(front, &pid);
        if (!pid || pid != GetCurrentProcessId()) {
            if (Theirs(front)) before = front;
            continue;
        }
        SetWindowPos(front, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        HWND to = Theirs(before) ? before : nullptr;
        for (HWND w = GetTopWindow(nullptr); !to && w; w = GetWindow(w, GW_HWNDNEXT))
            if (Theirs(w) && w != front) to = w;
        const bool given = SetForegroundWindow(to ? to : GetShellWindow());
        if (++times <= 20) Log("background: Windows put us in front; %s", given ? "given back" : "can't give it back");
    }
}
LONG_PTR SetLong(HWND w, int index, LONG_PTR v, bool wide) {
    if (index == GWL_EXSTYLE) v = (v | WS_EX_NOACTIVATE) & ~static_cast<LONG_PTR>(WS_EX_TOPMOST);
    return wide ? SetWindowLongPtrW(w, index, v) : SetWindowLongPtrA(w, index, v);
}
LONG_PTR WINAPI SetLongA(HWND w, int index, LONG_PTR v) { return SetLong(w, index, v, false); }
LONG_PTR WINAPI SetLongW(HWND w, int index, LONG_PTR v) { return SetLong(w, index, v, true); }

// ---- nothing real is heard
HHOOK WINAPI NoHook(int id, HOOKPROC, HINSTANCE, DWORD) {
    Log("background: the game's input hook %d is left out", id);
    return reinterpret_cast<HHOOK>(static_cast<ULONG_PTR>(1));
}
BOOL WINAPI NoUnhook(HHOOK) { return TRUE; }
BOOL WINAPI NoCursor(LPPOINT p) {
    if (p) p->x = p->y = 0;
    return TRUE;
}
BOOLEAN __stdcall NoAttributes(HANDLE, PHIDD_ATTRIBUTES) { return FALSE; }
BOOLEAN __stdcall NoFeature(HANDLE, PVOID, ULONG) { return FALSE; }

// The game looks for pads in DirectInput's list and reads the Xbox ones through XInput: the list holds one made-up Xbox
// pad, never a real device.
constexpr DWORD kPadProduct = 0x028E045E;  // Xbox 360 controller
HRESULT STDMETHODCALLTYPE OnePad(void*, DWORD kind, LPDIENUMDEVICESCALLBACKA tell, LPVOID ref, DWORD) {
    if (kind != DI8DEVCLASS_GAMECTRL && kind != DI8DEVCLASS_ALL) return DI_OK;
    DIDEVICEINSTANCEA d = {};
    d.dwSize = sizeof(d);
    d.guidInstance = {0x4B483143, 0x6F6F, 0x70, {1, 2, 3, 4, 5, 6, 7, 8}};
    d.guidProduct = {kPadProduct, 0, 0, {0, 0, 'P', 'I', 'D', 'V', 'I', 'D'}};
    d.dwDevType = DI8DEVTYPE_GAMEPAD;
    tell(&d, ref);
    return DI_OK;
}
constexpr game::Function kIsXboxPad = {0x110C20, {0x4C, 0x8B, 0xDC, 0x55, 0x57, 0x49, 0x8D, 0x6B, 0x98, 0x48, 0x81, 0xEC}, "is it an Xbox pad"};
int __fastcall IsXboxPad(void*, DWORD product) { return product == kPadProduct; }
void* g_isXboxPad = nullptr;

HRESULT STDMETHODCALLTYPE NoDevice(void*, REFGUID which, void** out, LPUNKNOWN) {
    Log("background: the game asked DirectInput for device %08lX: refused", which.Data1);
    if (out) *out = nullptr;
    return DIERR_DEVICENOTREG;
}
decltype(&DirectInput8Create) g_directInput = nullptr;
HRESULT WINAPI MakeDirectInput(HINSTANCE inst, DWORD version, REFIID iid, LPVOID* out, LPUNKNOWN outer) {
    const HRESULT hr = g_directInput(inst, version, iid, out, outer);
    if (FAILED(hr) || !out || !*out) return hr;
    static void* table[11];  // IDirectInput8: CreateDevice is 3 of 11, EnumDevices 4
    void**& own = *static_cast<void***>(*out);
    if (own != table) std::memcpy(table, own, sizeof(table));
    table[3] = reinterpret_cast<void*>(NoDevice);
    table[4] = reinterpret_cast<void*>(OnePad);
    own = table;
    return hr;
}

int __fastcall NoControllers(void*, std::uint64_t*) { return 0; }
std::uint64_t __fastcall NoControllerAt(void*, int) { return 0; }
using SteamInterface = void*(__cdecl*)(std::int32_t, const char*);
SteamInterface g_steam = nullptr;
void* __cdecl Steam(std::int32_t user, const char* version) {
    void* i = g_steam(user, version);
    if (!i || !version || std::strcmp(version, "SteamInput006") != 0) return i;
    static void* table[64];  // GetConnectedControllers and GetControllerForGamepadIndex, as in kh2coop.cpp
    void**& own = *static_cast<void***>(i);
    if (own != table) std::memcpy(table, own, sizeof(table));
    table[0x30 / 8] = reinterpret_cast<void*>(NoControllers);
    table[0x130 / 8] = reinterpret_cast<void*>(NoControllerAt);
    own = table;
    return i;
}

// ---- the pretend controller
DWORD WINAPI PadState(DWORD index, XINPUT_STATE* out) {
    if (index || !out) return ERROR_DEVICE_NOT_CONNECTED;
    char b[64];
    for (int n; (n = recv(g_socket, b, sizeof(b), 0)) > 0;)
        if (n == 4 + static_cast<int>(sizeof(g_pad)) && std::memcmp(b, "KH1V", 4) == 0)
            std::memcpy(&g_pad, b + 4, sizeof(g_pad)), g_heard = GetTickCount64(), ++g_packet;
    if (GetTickCount64() - g_heard > 500) g_pad = {};
    out->dwPacketNumber = g_packet;
    out->Gamepad = g_pad;
    out->Gamepad.wButtons &= ~kPadF6;
    return ERROR_SUCCESS;
}
DWORD WINAPI NoRumble(DWORD index, XINPUT_VIBRATION*) { return index ? ERROR_DEVICE_NOT_CONNECTED : ERROR_SUCCESS; }

bool Listen(int port) {
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return false;
    g_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    u_long now = 1;
    ioctlsocket(g_socket, FIONBIO, &now);
    sockaddr_in a {};
    a.sin_family = AF_INET;
    a.sin_port = htons(static_cast<u_short>(port));
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    return bind(g_socket, reinterpret_cast<const sockaddr*>(&a), sizeof(a)) == 0;
}

}  // namespace

bool BackgroundF6() { return g_socket != INVALID_SOCKET && g_pad.wButtons & kPadF6; }
void BackgroundInit() {
    char v[16] = "";
    if (!GetEnvironmentVariableA("KH1COOP_VPAD", v, sizeof(v)) || std::atoi(v) <= 0) return;
    const bool ok = Listen(std::atoi(v));
    struct { const char* dll; const char* name; WORD ordinal; void* to; void** was; } swaps[] = {
        {"USER32.dll", "GetForegroundWindow", 0, reinterpret_cast<void*>(InFront), nullptr},
        {"USER32.dll", "CreateWindowExA", 0, reinterpret_cast<void*>(Create), nullptr},
        {"USER32.dll", "ShowWindow", 0, reinterpret_cast<void*>(Show), nullptr},
        {"USER32.dll", "SetWindowPos", 0, reinterpret_cast<void*>(Place), nullptr},
        {"USER32.dll", "SetWindowLongPtrA", 0, reinterpret_cast<void*>(SetLongA), nullptr},
        {"USER32.dll", "SetWindowLongPtrW", 0, reinterpret_cast<void*>(SetLongW), nullptr},
        {"USER32.dll", "SetWindowsHookExA", 0, reinterpret_cast<void*>(NoHook), nullptr},
        {"USER32.dll", "UnhookWindowsHookEx", 0, reinterpret_cast<void*>(NoUnhook), nullptr},
        {"USER32.dll", "GetCursorPos", 0, reinterpret_cast<void*>(NoCursor), nullptr},
        {"HID.DLL", "HidD_GetAttributes", 0, reinterpret_cast<void*>(NoAttributes), nullptr},
        {"HID.DLL", "HidD_SetFeature", 0, reinterpret_cast<void*>(NoFeature), nullptr},
        {"DINPUT8.dll", "DirectInput8Create", 0, reinterpret_cast<void*>(MakeDirectInput), reinterpret_cast<void**>(&g_directInput)},
        {"steam_api64.dll", "SteamInternal_FindOrCreateUserInterface", 0, reinterpret_cast<void*>(Steam), reinterpret_cast<void**>(&g_steam)},
        {"XINPUT1_4.dll", nullptr, 2, reinterpret_cast<void*>(PadState), nullptr},
        {"XINPUT1_4.dll", nullptr, 3, reinterpret_cast<void*>(NoRumble), nullptr},
    };
    for (const auto& s : swaps) {
        void* was = PatchImport(s.dll, s.name, s.ordinal, s.to);
        if (s.was) *s.was = was;
        if (!was) Log("background: %s %s NOT FOUND", s.dll, s.name ? s.name : "ordinal");
    }
    Hook(kIsXboxPad, reinterpret_cast<void*>(IsXboxPad), &g_isXboxPad);
    if (const HANDLE t = CreateThread(nullptr, 0, KeepBehind, nullptr, 0, nullptr)) CloseHandle(t);
    Log("background: test mode, pad on 127.0.0.1:%s: %s", v, ok ? "listening" : "FAILED");
}

}  // namespace kh1coop
