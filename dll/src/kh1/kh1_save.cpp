// The co-op saves: a file of their own, "Documents\My Games\KINGDOM HEARTS HD 1.5+2.5 ReMIX\KH1 Coop\KHFM_WW.png". While a
// co-op session runs the game lists, loads and saves there, and the player's Steam save can't be written. A missing file
// starts empty, as in the KH2 mod (its coop_save.cpp, which this follows; KH1 has the same code in other places).
//
// The game reads its save file once, at start-up, into a "container" (exe+0x11DF40); every list, load and save goes through
// one pointer to it (kContainer) and each save writes all of it back to the path stored inside. So we open a second
// container on our file and put the pointer on it. The file is locked to the player's Steam account, as the game does it.
//
// KH1COOP_SAVE_DIR=<folder>: that folder instead, also in a SOLO_TEST (our tests).
#include <windows.h>

#include <shlobj.h>

#include <cstdio>
#include <cstring>
#include <string>

#include "kh1.hpp"

namespace kh1coop {
namespace {

using namespace game;

constexpr char kFolder[] = "\\My Games\\KINGDOM HEARTS HD 1.5+2.5 ReMIX\\KH1 Coop";
// A container: +0 16 bytes that name the Steam account, +0x10 data, +0x3C status (negative = failed), +0x40 folder,
// +0x144 "\<file name>".
constexpr std::size_t kSize = 0x178, kHeader = 16, kData = 0x10, kState = 0x3C, kDir = 0x40, kDirSize = 0x104,
                      kFile = 0x144, kFileSize = 0x20;

using OpenFn = void*(__fastcall*)(void*, std::int32_t, std::int32_t, const char*);
using PathFn = void(__fastcall*)(const char*, char*, char*);
using WriteFn = std::int32_t(__fastcall*)(void*);
using CardFn = std::int64_t(__fastcall*)(std::int32_t, void*, std::uint32_t);
using FindFn = std::int32_t(__fastcall*)(void*, const char*);
using NewFn = void*(__fastcall*)(std::size_t);
PathFn g_path = nullptr;
WriteFn g_write = nullptr;
CardFn g_card = nullptr;

char g_dir[MAX_PATH] = {};  // no backslash at the end; empty = the Steam save is used as always
char g_file[kFileSize] = {};
bool g_opening = false, g_tried = false, g_kept = false;
void* g_ours = nullptr;
void* g_real = nullptr;  // the game's own, on the player's Steam save
bool g_use = true;       // the co-op one; false: a single player game, the game saves as always

void* Current() { return Read<void*>(Exe() + kContainer); }
bool IsSteamSave(void* c) { return g_use && *g_dir && c && c != g_ours && c == Current(); }

// For the log: without the Windows user name.
const char* Shown(const std::string& path) {
    const char* from = std::strstr(path.c_str(), "My Games\\");
    return from ? from : path.c_str();
}

std::string Beside(const char* ending) {
    const std::string path = std::string(g_dir) + g_file;
    return path.substr(0, path.rfind('.')) + ending;
}

bool Missing(const std::string& path) {  // surely not there; another error isn't that
    if (GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES) return false;
    const DWORD error = GetLastError();
    return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
}

bool CopyOver(const std::string& from, const std::string& to) {
    SetFileAttributesA(to.c_str(), FILE_ATTRIBUTE_NORMAL);
    return CopyFileA(from.c_str(), to.c_str(), FALSE) && SetFileAttributesA(to.c_str(), FILE_ATTRIBUTE_NORMAL);
}

bool Flush(const std::string& path) {
    const HANDLE f = CreateFileA(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                 OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    const bool ok = FlushFileBuffers(f) != 0;
    CloseHandle(f);
    return ok;
}

// A .bak that a new one mustn't replace gets the date in its name.
bool SetBakAside() {
    if (Missing(Beside(".bak"))) return true;
    SYSTEMTIME t;
    GetLocalTime(&t);
    char ending[64];
    std::snprintf(ending, sizeof(ending), " until %04u-%02u-%02u %02u.%02u.%02u.bak", t.wYear, t.wMonth, t.wDay, t.wHour,
                  t.wMinute, t.wSecond);
    const bool ok = MoveFileExA(Beside(".bak").c_str(), Beside(ending).c_str(), MOVEFILE_WRITE_THROUGH) != 0;
    Log("co-op saves: the backup %s %s", ok ? "is kept as" : "could NOT be kept as", Shown(Beside(ending)));
    return ok;
}

// Once a session, before its first save: the file as it was. A .bak newer than the file means an older file was put back.
void KeepBak() {
    const std::string file = Beside(".png"), bak = Beside(".bak");
    WIN32_FILE_ATTRIBUTE_DATA now {}, kept {};
    if (GetFileAttributesExA(file.c_str(), GetFileExInfoStandard, &now) &&
        GetFileAttributesExA(bak.c_str(), GetFileExInfoStandard, &kept) &&
        CompareFileTime(&kept.ftLastWriteTime, &now.ftLastWriteTime) > 0 && !SetBakAside())
        return;
    const bool ok = CopyOver(file, bak);
    Log("co-op saves: the file as it was %s %s", ok ? "is kept as" : "could NOT be kept as", Shown(bak));
}

// The game writes over its one file in place: a power cut in that moment could cost every save. So it writes a copy, which
// takes the file's name once it is on the disk.
bool WriteBeside(void* container) {
    const std::string file = Beside(".png"), next = Beside(".tmp");
    bool ok = CopyOver(file, next);
    if (ok) {
        char* name = static_cast<char*>(container) + kFile;
        strcpy_s(name, kFileSize, next.c_str() + next.rfind('\\'));
        ok = g_write(container) > 0;
        strcpy_s(name, kFileSize, g_file);
        ok = ok && Flush(next);
        for (int tries = 0; ok && tries < 5; ++tries) {  // another program may be reading the file for a moment
            if (MoveFileExA(next.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
            Sleep(50);
        }
    }
    Log("co-op saves: couldn't save beside the old file (error %lu): written over it, as the game does", GetLastError());
    return false;
}

std::int32_t __fastcall HookWrite(void* container) {
    if (IsSteamSave(container)) {
        Log("co-op saves: REFUSED: a co-op session doesn't write your Steam save");
        Write<std::int32_t>(reinterpret_cast<std::uintptr_t>(container) + kState, -1);
        return -1;
    }
    if (container != g_ours || !g_ours) return g_write(container);
    if (!g_kept) KeepBak();
    g_kept = true;
    std::int32_t result;
    if (WriteBeside(container)) {
        result = Read<std::int32_t>(reinterpret_cast<std::uintptr_t>(container) + kState);
    } else {
        result = g_write(container);
        if (result > 0) DeleteFileA(Beside(".tmp").c_str());  // only now: until here it may be the one whole new file
    }
    Log("co-op saves: saved (%d)", result);
    return result;
}

// One entry of the save list is about to be stored. Refused here, before anything has changed: with no entry left the
// game would write past its table, and it takes the entry of a failed write out of the list.
std::int64_t __fastcall HookCard(std::int32_t fd, void* data, std::uint32_t size) {
    void* container = Current();
    if (g_use && data && container && Read<std::int32_t>(Exe() + kCardMode) == 1 && !Read<std::int32_t>(Exe() + kCardLoose)) {
        const char* path = reinterpret_cast<const char*>(Exe() + kCardPath);
        const char* slash = std::strrchr(path, '/');
        const bool full = Call<FindFn>(kFindEntry)(container, slash ? slash + 1 : path) < 0;
        if (full || IsSteamSave(container)) {
            Log("co-op saves: REFUSED: %s", full ? "the file has no place left; save over another one"
                                                 : "a co-op session doesn't write your Steam save");
            Write<std::int32_t>(Exe() + kCardResult, -1);
            return 0;
        }
    }
    return g_card(fd, data, size);
}

void __fastcall HookPath(const char* name, char* dir, char* file) {
    if (!g_opening || !file) return g_path(name, dir, file);
    strcpy_s(dir, kDirSize, g_dir);
    strcpy_s(file, kFileSize, g_file);
}

void MakeFolder() {
    for (char* p = g_dir + 3; *p; ++p)
        if (*p == '\\') *p = 0, CreateDirectoryA(g_dir, nullptr), *p = '\\';
    CreateDirectoryA(g_dir, nullptr);
}

const char* Open(void* real) {  // null = done; else what's wrong
    strcpy_s(g_file, static_cast<const char*>(real) + kFile);
    const std::string path = std::string(g_dir) + g_file;
    const std::int32_t slot = Read<std::int32_t>(Exe() + kSaveSlotSize), slots = Read<std::int32_t>(Exe() + kSaveSlots);
    const bool fresh = Missing(path);
    if (fresh) {
        MakeFolder();
        if (!SetBakAside()) return "an older backup is in the way";
    } else {  // the game hangs on a file that was cut short
        WIN32_FILE_ATTRIBUTE_DATA info {};
        const std::int64_t need = ((std::int64_t {slot} + 0x158) * slots + 0x40F) & ~std::int64_t {0x3FF};
        if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &info) || info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            return "it can't be read";
        if ((std::int64_t {info.nFileSizeHigh} << 32 | info.nFileSizeLow) < need)
            return "it is damaged (too small): give the .bak beside it its name, or delete it to start over";
    }
    void* memory = Call<NewFn>(kNew)(kSize);
    if (!memory) return "no memory";
    g_opening = true;
    void* c = Call<OpenFn>(kSaveOpen)(memory, slot, slots, fresh ? nullptr : "KH1 Coop");
    g_opening = false;
    const auto at = reinterpret_cast<std::uintptr_t>(c);
    const void* data = Read<void*>(at + kData);
    if (Read<std::int32_t>(at + kState) < 0 || !data || std::strcmp(static_cast<char*>(c) + kDir, g_dir) != 0)
        return "it can't be read";
    if (std::memcmp(c, real, kHeader) != 0 || std::memcmp(data, c, kHeader) != 0)
        return "it isn't this Steam account's: delete it to start over";
    g_ours = c;  // (one we refuse stays in memory)
    Log("co-op saves: %s %s", fresh ? "started an empty" : "opened", Shown(path));
    return nullptr;
}

}  // namespace

void SaveInit(bool coop) {
    char dir[MAX_PATH] = {};
    const DWORD n = GetEnvironmentVariableA("KH1COOP_SAVE_DIR", dir, sizeof(dir));
    if (!n && !coop) return Log("co-op saves: off, your Steam save is used");
    if (!n) {
        char documents[MAX_PATH] = {};  // asked the way the game asks
        if (SHGetFolderPathA(nullptr, CSIDL_PERSONAL, nullptr, SHGFP_TYPE_CURRENT, documents) == S_OK && !std::strchr(documents, '?'))
            std::snprintf(dir, sizeof(dir), "%s%s", documents, kFolder);
    }
    // Without a usable folder the Steam save stays open to load from, and the hooks refuse to write it.
    const bool fits = *dir && std::strlen(dir) + kFileSize < kDirSize;
    strcpy_s(g_dir, fits ? dir : "?");
    g_tried = !fits;
    const bool hooks = Hook(kSavePath, reinterpret_cast<void*>(&HookPath), reinterpret_cast<void**>(&g_path)) &
                       Hook(kSaveWrite, reinterpret_cast<void*>(&HookWrite), reinterpret_cast<void**>(&g_write)) &
                       Hook(kCardWrite, reinterpret_cast<void*>(&HookCard), reinterpret_cast<void**>(&g_card));
    if (!fits || !hooks) {
        g_tried = true;
        Log("co-op saves: can't be used: %s. Nothing can be saved", fits ? "the game's code differs" : "no Documents folder");
        Notice("Co op saves", "can not be used", "saving is off");
    }
}

void SaveFrame() {
    if (g_tried || !*g_dir) return;
    void* real = Current();
    if (!real) return;  // the game hasn't read its own yet
    g_tried = true;
    g_real = real;
    if (const char* why = Open(real)) {
        Log("co-op saves: can't be used: %s. Nothing can be saved", why);
        Notice("Co op saves", "can not be used", "saving is off");
        return;
    }
    if (g_use) Write<void*>(Exe() + kContainer, g_ours);
}

bool SaveUse(bool coop) {
    if (coop && !g_ours) return false;
    g_use = coop;
    if (void* now = coop ? g_ours : g_real) Write<void*>(Exe() + kContainer, now);
    return true;
}

}  // namespace kh1coop
