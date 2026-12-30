// Draws the panel's screens into picture files, to look at: kh1_screen_test <folder>
#include <cstdio>
#include <string>

#include "../src/kh1/kh1_screen.hpp"

using namespace kh1coop;

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    for (int i = 0; i < 4; ++i) {
        Screen s;
        s.kind = i < 1 ? Screen::kWait : Screen::kLost;
        s.selected = i == 2;
        const wchar_t* name = i == 3 ? L"WWWWWWWWWWWWWWWWWWWW" : L"Nitro";
        swprintf_s(s.title, i ? L"Connection lost" : L"Waiting for %s to load in", name);
        swprintf_s(s.line, i ? L"Waiting for %s to come back" : L"You'll continue together", name);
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
