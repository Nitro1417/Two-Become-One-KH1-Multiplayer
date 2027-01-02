// Riku's own moves on KH1's body (kh1_riku.hpp).
//   kh1_riku_test [<Recom.hed> <xa_ex_1560.mdls> [dump]]     exit 0 = PASS; without files only what needs none is tested
// dump: every pose of every move, for tools/re/kh1pose.py's way of drawing (i32 clip, frame, then 227 matrices).
#define _CRT_SECURE_NO_WARNINGS
#include <cstdio>

#include "../src/kh1/kh1_faces.hpp"
#include "../src/kh1/kh1_riku.hpp"

using namespace kh1coop;
using namespace kh1coop::riku;

int g_bad = 0;
void Check(bool ok, const char* what, double v = 0) {
    std::printf("%s: %s (%.4f)\n", ok ? "ok  " : "FAIL", what, v);
    g_bad += !ok;
}
float Away(const Matrix& a, const Matrix& b) {
    float d = 0;
    for (int k = 0; k < 3; ++k) d = std::fmax(d, std::fabs(a.m[3][k] - b.m[3][k]));
    return d;
}

int wmain(int argc, wchar_t** argv) {
    bool twice = false;
    for (const Move& a : kMoves)
        for (const Move& b : kMoves) twice |= &a != &b && a.slot == b.slot && a.variant == b.variant;
    Check(!twice, "every motion of Sora's stands there once");
    Check(Find(0xC8, 0, 48) && Find(0xC8, 0, 48)->clip == 44 && !Find(0xC8, 0, 50) && !Find(0x36, 0, 28), "only the very motion is exchanged");
    Body body;
    Moves moves;
    Check(!moves.Load({}, {}, body) && !moves.Ready(), "no files: no moves");
    if (argc < 3) return std::puts(g_bad ? "FAILED" : "no files named: the rest isn't tested\nPASS"), g_bad != 0;

    const Bytes motions = faces::FromPackage(argv[1], {0xA4, 0x13, 0x1F, 0xB2, 0x47, 0x2D, 0x90, 0xA1, 0x76, 0x25, 0x4A, 0xC7, 0x7C, 0x70, 0xD7, 0xD4}, nullptr);
    const Bytes model = faces::FromPackage(argv[1], {0x86, 0x2D, 0x74, 0x26, 0xBD, 0xF3, 0xE5, 0x6A, 0x78, 0xF7, 0xD2, 0x10, 0x9F, 0x9F, 0xB1, 0x0D}, nullptr);
    Check(motions.size() == 959808 && model.size() == 315648, "his files are in the package", static_cast<double>(motions.size()));
    FILE* f = _wfopen(argv[2], L"rb");
    if (!f) return std::puts("FAIL: no body file"), 1;
    Bytes file(8 << 20);
    file.resize(std::fread(file.data(), 1, file.size(), f));
    std::fclose(f);
    Reader r {file.data(), file.size()};
    const std::size_t at = 0x80 + r.Get<std::int32_t>(0x80 + 32);
    const int count = r.Get<std::int32_t>(at);
    Check(count == kBody, "KH1's Riku", count);
    std::vector<FileJoint> joints(count);
    std::memcpy(joints.data(), file.data() + at + r.Get<std::int32_t>(at + 4), sizeof(FileJoint) * count);
    Check(body.Set(joints.data(), count) && moves.Load(motions, model, body), "his moves are made for KH1's body");
    if (g_bad) return std::puts("FAILED"), 1;
    Check(moves.PairOf(kRikuHand) == 74 && moves.PairOf(13) == 7 && moves.PairOf(77) == 29 && moves.PairOf(1) == kHip && moves.PairOf(67) == kWaist && moves.PairOf(189) == 77, "joints go with their own");

    Matrix origin {}, room {};
    for (int k = 0; k < 4; ++k) origin.m[k][k] = 1;
    const float c = std::cos(.7f), s = std::sin(.7f);
    const Matrix turned {{{-c, 0, s, 0}, {0, -1, 0, 0}, {s, 0, c, 0}, {500, -40, 900, 1}}};  // as the game has it: y goes down
    room = turned;
    std::vector<Matrix> a(kBody), b(kBody);
    float round = 0, bone = 0, low = 1e9f, high = -1e9f, seam = 0;
    BodyPose p, q;
    FILE* dump = argc > 3 ? _wfopen(argv[3], L"wb") : nullptr;
    for (const Move& m : kMoves) {
        const int n = moves.Frames(m.clip);
        for (int t = 0; t < n; ++t) {
            moves.At(m.clip, static_cast<float>(t), m.loops, &p);
            Put(body, p, room, a.data());
            Take(body, a.data(), room, &q);
            Put(body, q, room, b.data());
            for (int i = 0; i < kBody; ++i) round = std::fmax(round, Away(a[i], b[i]));
            Put(body, p, origin, a.data());
            if (dump) {
                const int head[2] = {m.clip, t};
                std::fwrite(head, 4, 2, dump), std::fwrite(a.data(), sizeof(Matrix), kBody, dump);
            }
            for (const int i : {12, 13, 43, 44, 78, 79, 178, 179, 184}) {  // knees, feet, elbows, wrists: as long as at rest
                const int up = body.parent[i];
                float now = 0, rest = 0;
                for (int k = 0; k < 3; ++k) now += std::pow(a[i].m[3][k] - a[up].m[3][k], 2.0f), rest += std::pow(body.rest[i].m[3][k] - body.rest[up].m[3][k], 2.0f);
                bone = std::fmax(bone, std::fabs(std::sqrt(now) - std::sqrt(rest)));
            }
            if (m.slot <= 2) low = std::fmin(low, std::fmin(a[13].m[3][1], a[44].m[3][1])), high = std::fmax(high, std::fmin(a[13].m[3][1], a[44].m[3][1]));
            if (m.loops && t) {
                moves.At(m.clip, n - .01f, true, &p), moves.At(m.clip, 0, true, &q);
                Put(body, p, origin, a.data()), Put(body, q, origin, b.data());
                seam = std::fmax(seam, Away(a[kRikuHand], b[kRikuHand]));
            }
        }
    }
    if (dump) std::fclose(dump);
    Check(round < .05f, "poses survive the way into the room and back, cm", round);
    Check(bone < .1f, "his limbs keep their length, cm", bone);
    Check(low > 5 && high < 60, "his lower ankle while he stands, walks and runs, cm", low);
    Check(seam < 2, "what goes round has no seam, cm", seam);

    // A figure: stands, hits, hits again, then does what he has no move for. Nothing may jump.
    Figure figure;
    std::vector<Matrix> shown(kBody), before(kBody), rest(body.rest);
    Put(body, [&] { BodyPose z; Take(body, rest.data(), origin, &z); return z; }(), room, rest.data());
    float jump = 0, first = 0, last = 0;
    std::uint32_t ms = 1000;
    bool changed = true;
    const auto play = [&](const Move* m, float from, int frames) {
        for (int i = 0; i < frames; ++i, ms += 16) {
            shown = rest;
            changed = figure.Frame(moves, body, m, from + i, room, ms, shown.data());
            if (ms > 1000 && i < 3) jump = std::fmax(jump, Away(shown[kRikuHand], before[kRikuHand]));
            before = shown;
        }
    };
    play(Find(0, 1, 170), 0, 60);
    Check(Away(shown[kRikuHand], rest[kRikuHand]) > 20 && changed, "he stands his own way");
    play(Find(0xC8, 0, 48), 0, 48);
    moves.At(44, 47.0f / 48 * (moves.Frames(44) - 1), false, &p), Put(body, p, room, a.data());
    last = Away(shown[kRikuHand], a[kRikuHand]);
    play(Find(0xC8, 0, 48), 0, 30);
    play(nullptr, 0, 20);
    first = Away(shown[kRikuHand], rest[kRikuHand]);
    Check(jump < 25, "from one move into another his hand doesn't jump, cm a frame", jump);
    Check(last < .01f, "his attack is as far along as Sora's, cm", last);
    Check(first < .01f && !changed, "what he has no move for is left as it was, cm", first);

    Bytes cut(motions.begin(), motions.begin() + motions.size() / 3), odd = model;
    odd[odd.size() / 2] ^= 0xFF;
    Moves none;
    Check(!none.Load(cut, model, body) && !none.Load(motions, Bytes(model.begin(), model.begin() + 300), body), "a file cut short is refused");
    for (std::size_t i = 4; i < 40000; i += 997) {  // damaged files may be refused or not, but never read past their end
        Bytes d = motions;
        for (std::size_t k = i; k < d.size(); k += 40013) d[k] ^= 0x5A;
        if (i < 4 + 997 * 6) Moves().Load(d, model, body);
    }
    std::puts(g_bad ? "FAILED" : "PASS");
    return g_bad != 0;
}
