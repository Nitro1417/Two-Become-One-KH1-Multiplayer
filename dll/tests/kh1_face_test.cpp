// Riku's and Kairi's gauge faces out of the player's own Re:Chain of Memories package.
//   kh1_face_test <Recom.hed> [folder: writes riku.dds and kairi.dds to look at]     exit 0 = PASS, 2 = no such package here
#include "../src/kh1/kh1_faces.hpp"

using namespace kh1coop::faces;

int Bad(const char* what) { return std::printf("FAIL: %s\n", what), 1; }

int wmain(int argc, wchar_t** argv) {
    // "aaaaaaaaaa" and a stored block, packed by zlib.
    if (Inflate::Do({0x78, 0x9C, 0x4B, 0x4C, 0x84, 0x01, 0x00, 0x14, 0xE1, 0x03, 0xCB}, 10) != Bytes(10, 'a')) return Bad("unpack");
    if (Inflate::Do({0x78, 0x01, 0x01, 0x02, 0x00, 0xFD, 0xFF, 'h', 'i', 0x01, 0x3B, 0x00, 0xD2}, 2) != Bytes({'h', 'i'})) return Bad("unpack stored");
    if (!Inflate::Do({0x78, 0x9C, 0x4B, 0x4C, 0x84, 0x01}, 10).empty()) return Bad("half a file was taken for a whole one");
    if (!Riku(L"nowhere.hed").empty() || !Kairi(L"nowhere.hed").empty()) return Bad("a face without a package");
    if (argc < 2) return std::printf("no package named: only the unpacking is tested\nPASS\n"), 0;
    const Bytes both[] = {Riku(argv[1]), Kairi(argv[1])};
    for (int i = 0; i < 2; ++i) {
        const Bytes& d = both[i];
        if (d.size() != 128 + 1152 * 384 * 4) return Bad(i ? "no Kairi" : "no Riku");
        for (int k = 0; k < kFrames; ++k) {  // see-through in the corners, solid in the middle
            auto alpha = [&](int x, int y) { return d[128 + 4 * (y * 1152 + k * 384 + x) + 3]; };
            if (alpha(3, 3) || alpha(380, 380) || alpha(380, 3) || alpha(180, 180) != 255) return Bad(i ? "Kairi's edge" : "Riku's edge");
        }
        if (!Usable(d)) return Bad("the check of the player's own strips refuses ours");
        if (Usable(Bytes(d.begin(), d.end() - 1))) return Bad("a strip cut short is taken");
        Bytes dark = d;
        Circle(dark, .4f);
        int gone = 0, wrong = 0;
        for (int y = 0; y < 384; ++y)
            for (int x = 0; x < 1152; ++x) {
                const std::uint8_t *was = &d[128 + 4 * (y * 1152 + x)], *now = &dark[128 + 4 * (y * 1152 + x)];
                const double away = std::hypot(x % 384 - 191.5, y - 193.4);
                gone += away < 145 && now[3] < 180;  // the circle has a hole
                wrong += (away > 160 || was[3] == 255) && std::memcmp(was, now, 4) != 0;  // or touches the face, or what is outside
            }
        if (gone || wrong) return Bad(i ? "Kairi's dark circle" : "Riku's dark circle");
        Bytes packed(128 + 288 * 96 * 16);  // the player's own as DXT5: nothing to draw on
        std::memcpy(packed.data(), d.data(), 128);
        const std::uint32_t kind[] = {4, 0x35545844};
        std::memcpy(packed.data() + 0x50, kind, 8);
        const Bytes before = packed;
        Circle(packed, .4f);
        if (!Usable(packed) || packed != before) return Bad("a DXT strip is changed");
        if (argc < 3) continue;
        FILE* f = nullptr;
        if (_wfopen_s(&f, (std::wstring(argv[2]) + (i ? L"/kairi.dds" : L"/riku.dds")).c_str(), L"wb") || !f) return Bad("can't write");
        std::fwrite(dark.data(), 1, dark.size(), f);
        std::fclose(f);
    }
    std::printf("PASS\n");
    return 0;
}
