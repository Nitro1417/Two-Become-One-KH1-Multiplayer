// Draws the panel's screens into picture files, to look at: kh1_screen_test <folder>
#include <cstdio>
#include <string>

#include "../src/kh1/kh1_diag.hpp"
#include "../src/kh1/kh1_screen.hpp"

using namespace kh1coop;

static bool Save(const std::string& path, int w, int h, const BITMAPINFO& bi, const void* bits) {
    std::FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "wb")) return false;
    const DWORD size = w * h * 4;
    const BITMAPFILEHEADER head {0x4D42, 54 + size, 0, 0, 54};
    std::fwrite(&head, 14, 1, f), std::fwrite(&bi.bmiHeader, 40, 1, f), std::fwrite(bits, size, 1, f);
    return std::fclose(f), true;
}

static void Panels(const std::string& folder) {
    const DiagFacts facts[] = {
        {true, true, true, true, true, 16, 48, 6, 60, 60, 0.2f, 0, 3, 5, 3, 5, 6, 0, true, true, 2, 60, "Nitro"},
        {true, true, false, false, true, 720, 210, 95, 41, 60, 12.5f, 14, 3, 5, 8, 11, 6, 4, false, false, 3, 58, "WWWWWWWWWWWWWWWWWWWW"},
        {true, true, true, false, false, ~0u, -1, 0, 0, 60, 0, 0, 3, 5, 0, 0, 0, 0, true, false, 1, 60, ""},
        {false, true, true, false, false, ~0u, -1, 0, 0, 0, 0, 0, 3, 5, 0, 0, 0, 0, true, false, 1, 60, ""}};
    for (int i = 0; i < 4; ++i) {
        HDC dc = CreateCompatibleDC(nullptr);
        const DiagText t = Describe(facts[i]);
        const int letters = DiagLetters(1080);
        const SIZE s = DiagSize(dc, t, letters);
        BITMAPINFO bi {{sizeof(BITMAPINFOHEADER), s.cx, -s.cy, 1, 32, BI_RGB}};
        void* bits = nullptr;
        SelectObject(dc, CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0));
        DiagDraw(dc, s.cx, s.cy, t, letters);
        GdiFlush();
        Save(folder + "\\panel" + std::to_string(i) + ".bmp", s.cx, s.cy, bi, bits);
    }
}

int main(int argc, char** argv) {
    if (argc == 2) Panels(argv[1]);
    if (argc != 2) return 1;
    for (int i = 0; i < 4; ++i) {
        Screen s;
        s.kind = i < 1 ? Screen::kWait : Screen::kAsk;
        s.selected = i == 2;
        swprintf_s(s.items[0], i == 3 ? L"Play their story" : L"Continue Alone"), swprintf_s(s.items[1], L"Title Screen");
        const wchar_t* name = i == 3 ? L"WWWWWWWWWWWWWWWWWWWW" : L"Nitro";
        swprintf_s(s.title, i ? L"Connection lost" : L"Waiting on %s to load in", name);
        swprintf_s(s.line, i ? L"Waiting on %s to come back" : L"You'll continue together", name);
        const int h = ScreenHeight(s.kind, i == 3 ? 720 : 1080), w = i ? h * 2 : h * 9;
        HDC dc = CreateCompatibleDC(nullptr);
        BITMAPINFO bi {{sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB}};
        void* bits = nullptr;
        HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
        SelectObject(dc, bmp);
        ScreenDraw(dc, w, h, s, 0);
        GdiFlush();
        const std::string path = std::string(argv[1]) + "\\screen" + std::to_string(i) + ".bmp";
        std::FILE* f = nullptr;
        if (fopen_s(&f, path.c_str(), "wb")) return 1;
        const DWORD size = w * h * 4;
        const BITMAPFILEHEADER head {0x4D42, 54 + size, 0, 0, 54};
        std::fwrite(&head, 14, 1, f), std::fwrite(&bi.bmiHeader, 40, 1, f), std::fwrite(bits, size, 1, f);
        std::fclose(f);
    }
    return 0;
}
