#pragma once
// Riku's and Kairi's faces for the gauge. KH1 has none, but the collection it comes in does: Re:Chain of Memories' own gauge
// has Riku's three faces in his KH1 clothes, and its cards have Kairi's portrait. They are read from the player's own files
// each time the game starts; the mod carries no picture. The package layout is the one OpenKH documents (Apache-2.0).
// No game needed here: tests/kh1_face_test.cpp draws the result into a file.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace kh1coop::faces {

using Bytes = std::vector<std::uint8_t>;

constexpr int kSide = 128, kFrames = 3;  // a strip: fine, hurt, beaten (or close to it), as the game's own of Sora
enum Frame { kFine, kHurt, kBeaten };

inline std::uint32_t U32(const Bytes& d, std::size_t at) {
    std::uint32_t v = 0;
    if (at + 4 <= d.size()) std::memcpy(&v, d.data() + at, 4);
    return v;
}

// zlib data, by the book (RFC 1950 and 1951). Empty = it isn't what it should be.
class Inflate {
public:
    static Bytes Do(const Bytes& in, std::size_t size) {
        Inflate z(in, size);
        return z.Run() && z.out_.size() == size ? std::move(z.out_) : Bytes();
    }

private:
    struct Codes {
        std::uint16_t count[16] = {}, symbol[288] = {};
        void Make(const std::uint8_t* lengths, int n) {
            std::uint16_t at[16] = {};
            std::memset(count, 0, sizeof(count));
            for (int i = 0; i < n; ++i) ++count[lengths[i]];
            count[0] = 0;
            for (int i = 1; i < 15; ++i) at[i + 1] = static_cast<std::uint16_t>(at[i] + count[i]);
            for (int i = 0; i < n; ++i)
                if (lengths[i]) symbol[at[lengths[i]]++] = static_cast<std::uint16_t>(i);
        }
    };

    Inflate(const Bytes& in, std::size_t size) : in_(in), size_(size) { out_.reserve(size); }

    int Bits(int n) {
        while (have_ < n) {
            if (at_ >= in_.size()) return bad_ = true, 0;
            hold_ |= static_cast<std::uint32_t>(in_[at_++]) << have_;
            have_ += 8;
        }
        const int v = static_cast<int>(hold_ & ((1u << n) - 1));
        hold_ >>= n;
        have_ -= n;
        return v;
    }
    int Symbol(const Codes& c) {
        int code = 0, first = 0, index = 0;
        for (int len = 1; len < 16 && !bad_; ++len) {
            code |= Bits(1);
            const int n = c.count[len];
            if (code - n < first) return c.symbol[index + code - first];
            index += n;
            first = (first + n) << 1;
            code <<= 1;
        }
        bad_ = true;
        return 256;
    }
    bool Block(const Codes& lit, const Codes& dist) {
        static const std::uint16_t base[] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
        static const std::uint8_t more[] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
        for (;;) {
            int s = Symbol(lit);
            if (bad_) return false;
            if (s == 256) return true;
            if (s < 256) {
                if (out_.size() >= size_) return false;
                out_.push_back(static_cast<std::uint8_t>(s));
                continue;
            }
            if ((s -= 257) >= 29) return false;
            const int n = base[s] + Bits(more[s]), d = Symbol(dist);
            if (bad_ || d >= 30) return false;
            const int extra = d < 4 ? 0 : d / 2 - 1;
            const std::size_t back = (d < 4 ? d : (2 + (d & 1)) << extra) + 1 + Bits(extra);
            if (bad_ || back > out_.size() || out_.size() + n > size_) return false;
            for (int i = 0; i < n; ++i) out_.push_back(out_[out_.size() - back]);
        }
    }
    bool Run() {
        if (in_.size() < 6 || (in_[0] & 15) != 8 || (in_[0] * 256 + in_[1]) % 31 || in_[1] & 32) return false;
        at_ = 2;
        for (bool last = false; !last;) {
            last = Bits(1) != 0;
            const int kind = Bits(2);
            Codes lit, dist;
            std::uint8_t len[320] = {};
            if (bad_ || kind == 3) return false;
            if (kind == 0) {
                hold_ = 0, have_ = 0;
                if (at_ + 4 > in_.size()) return false;
                const std::size_t n = in_[at_] | in_[at_ + 1] << 8;
                at_ += 4;
                if (at_ + n > in_.size() || out_.size() + n > size_) return false;
                out_.insert(out_.end(), in_.begin() + at_, in_.begin() + at_ + n);
                at_ += n;
                continue;
            }
            if (kind == 1) {
                for (int i = 0; i < 288; ++i) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
                lit.Make(len, 288);
                std::memset(len, 5, 30);
                dist.Make(len, 30);
            } else {
                static const std::uint8_t order[] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
                const int nl = Bits(5) + 257, nd = Bits(5) + 1, nc = Bits(4) + 4;
                if (nl > 286 || nd > 30) return false;
                for (int i = 0; i < nc; ++i) len[order[i]] = static_cast<std::uint8_t>(Bits(3));
                Codes c;
                c.Make(len, 19);
                std::memset(len, 0, sizeof(len));
                for (int i = 0; i < nl + nd;) {
                    const int s = Symbol(c);
                    if (bad_ || s > 18) return false;
                    if (s < 16) {
                        len[i++] = static_cast<std::uint8_t>(s);
                        continue;
                    }
                    if (s == 16 && !i) return false;
                    const std::uint8_t what = s == 16 ? len[i - 1] : 0;
                    int n = s == 16 ? 3 + Bits(2) : s == 17 ? 3 + Bits(3) : 11 + Bits(7);
                    if (i + n > nl + nd) return false;
                    while (n--) len[i++] = what;
                }
                lit.Make(len, nl);
                dist.Make(len + nl, nd);
            }
            if (!Block(lit, dist)) return false;
        }
        return true;
    }

    const Bytes& in_;
    Bytes out_;
    std::size_t at_ = 0, size_;
    std::uint32_t hold_ = 0;
    int have_ = 0;
    bool bad_ = false;
};

// The first 256 bytes of anything in a package are mixed with a key made from its 16-byte start.
inline void Unlock(Bytes& d, const std::uint8_t (&seed)[16]) {
    static const char* const box =
        "7E8897550B06F108EBBB141CD87AEC4134B2A346EF6BFEE1CF53A50512D28E524A80E981B0F0B49CFF0F1513DA734E77"
        "BED730E5F65A113767BC836F2776D0CD690D2E514290B8B64CADCE5B1A1FF5AF01F85E3A6E688BE89FC9D9269229C833"
        "983254D4442566AC5F9921E48F1DC2D5A462F90261DE59E7079AFA2F953F86D378A775EDD62D6487BDC7C1AAF28C17CB"
        "318AC3CC04EE6AAB5C2270CA9E716D85455DB9A9A61047FB827D847BC6E238FC2B0E209DC5F339A8A06558437CE33618"
        "724979AED17440C4914F2463BFBA239650B357DF1E03487F354D3EE6A1DD093C3D3B568D932A9B4B0C28B1E0608919DB"
        "2CF76CB51B94C0DCEAB70AF416FDA200";
    auto sub = [](int i) {
        auto hex = [](char c) { return c <= '9' ? c - '0' : c - 'A' + 10; };
        return static_cast<std::uint8_t>(hex(box[2 * i]) << 4 | hex(box[2 * i + 1]));
    };
    static const std::uint8_t round[] = {1, 2, 4, 8, 16, 32, 64, 128, 0x1B, 0x36};
    std::uint8_t k[0xB0], pad[16] = {};
    for (int i = 0; i < 16; ++i) k[i] = seed[i] ? seed[i] : static_cast<std::uint8_t>(i);
    for (int i = 0; i < 40; ++i) {
        std::uint8_t f[4];
        std::memcpy(f, k + 12 + i * 4, 4);
        if (i % 4 == 0) {
            const std::uint8_t g[4] = {static_cast<std::uint8_t>(sub(f[1]) ^ round[i / 4]), sub(f[2]), sub(f[3]), sub(f[0])};
            std::memcpy(f, g, 4);
        }
        for (int j = 0; j < 4; ++j) k[16 + i * 4 + j] = k[i * 4 + j] ^ f[j];
    }
    for (int i = 0; i < 0xB0; ++i) pad[i % 16] ^= k[i];
    for (std::size_t i = 0; i < d.size() && i < 0x100; ++i) d[i] ^= pad[i % 16];
}

// An HD file kept beside one of the package's, or that one itself (no `asset`). `key` = MD5 of its name. Empty = not there.
inline Bytes FromPackage(const std::wstring& hed, const std::uint8_t (&key)[16], const char* asset) {
    struct File {
        FILE* f = nullptr;
        explicit File(const std::wstring& name) { _wfopen_s(&f, name.c_str(), L"rb"); }
        ~File() { if (f) std::fclose(f); }
        bool Get(void* to, std::size_t n) { return f && std::fread(to, 1, n, f) == n; }
        bool Skip(std::int64_t n, int from) { return f && _fseeki64(f, n, from) == 0; }
    };
    std::int64_t at = -1;
    std::uint8_t e[32];
    for (File list(hed); at < 0 && list.Get(e, sizeof(e));)
        if (!std::memcmp(e, key, 16)) std::memcpy(&at, e + 16, 8);
    File pkg(hed.substr(0, hed.size() - 3) + L"pkg");
    std::uint8_t seed[16];
    if (at < 0 || !pkg.Skip(at, SEEK_SET) || !pkg.Get(seed, 16)) return {};
    std::int32_t h[4];
    std::memcpy(h, seed, 16);
    if (h[0] < 0 || h[1] < 0 || h[1] > 4096) return {};
    struct Head {
        char name[32];
        std::int32_t at, flags, size, packed;
    };
    std::vector<Head> heads(h[1]);
    if (!asset) {
        const std::int32_t n = h[2] >= 0 ? h[2] : h[0];
        Bytes d(n > 0x4000000 || h[0] > 0x4000000 ? 0 : n);
        if (d.empty() || (!heads.empty() && !pkg.Skip(static_cast<std::int64_t>(heads.size() * sizeof(Head)), SEEK_CUR)) || !pkg.Get(d.data(), d.size())) return {};
        if (h[2] > -2) Unlock(d, seed);
        return h[2] > -1 ? Inflate::Do(d, h[0]) : d;
    }
    if (heads.empty() || !pkg.Get(heads.data(), heads.size() * sizeof(Head))) return {};
    auto stored = [](std::int32_t size, std::int32_t packed) { return packed >= 0 ? packed : size; };
    auto even = [](std::int64_t n) { return (n + 15) & ~std::int64_t {15}; };
    if (!pkg.Skip(even(stored(h[0], h[2])), SEEK_CUR)) return {};
    for (const Head& a : heads) {
        const std::int32_t n = stored(a.size, a.packed);
        if (n < 0 || a.size < 0 || a.size > 0x4000000 || n > 0x4000000) return {};
        if (std::strncmp(a.name, asset, sizeof(a.name))) {
            if (!pkg.Skip(even(n), SEEK_CUR)) return {};
            continue;
        }
        Bytes d(n);
        if (!pkg.Get(d.data(), d.size())) return {};
        if (a.packed > -2) Unlock(d, seed);
        return a.packed > -1 ? Inflate::Do(d, a.size) : d;
    }
    return {};
}

struct Pixel {
    float r = 0, g = 0, b = 0, a = 0;
};
using Face = std::vector<Pixel>;  // square, kSide by kSide until Sharp

// One 128x128 piece of the first picture of an IMGZ file: 32 bits a pixel, alpha up to 128. Empty = something else.
inline Face Cut(const Bytes& z, int column, int row) {
    if (z.size() < 24 || std::memcmp(z.data(), "IMGZ", 4)) return {};
    const std::size_t at = U32(z, 16);
    if (at + 0x40 > z.size() || std::memcmp(z.data() + at, "IMGD", 4)) return {};
    const std::uint32_t size = U32(z, at + 0x1C);
    const int w = size & 0xFFFF, h = size >> 16;
    const std::size_t pixels = at + U32(z, at + 8);
    if (U32(z, at + 0x24) >> 16 || w < (column + 1) * kSide || h < (row + 1) * kSide || pixels + 4ull * w * h > z.size()) return {};
    Face f(kSide * kSide);
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < kSide; ++x) {
            const std::uint8_t* p = z.data() + pixels + 4ull * ((row * kSide + y) * w + column * kSide + x);
            f[y * kSide + x] = {p[0] * 1.f, p[1] * 1.f, p[2] * 1.f, std::min(p[3] / 128.f, 1.f)};
        }
    return f;
}

constexpr Pixel kLine {38, 8, 14, 0};  // the dark line round Sora's and Riku's faces

// Kairi out of her card: the blue behind her goes, the head gets a rounded top (the card cuts it off flat), the bottom an arc and
// the edge a dark line, as the drawn faces have.
inline Face CutOut(const Face& card) {
    constexpr int S = kSide;
    std::vector<char> behind(S * S);
    std::vector<int> todo;
    auto blue = [&](int i) {
        const Pixel& p = card[i];
        return p.b > 60 && p.r < 45 && p.g < 60 && p.b > 2.2f * std::max(p.r, p.g);
    };
    for (int i = 0; i < S; ++i) todo.insert(todo.end(), {i, i * S, i * S + S - 1});
    while (!todo.empty()) {
        const int i = todo.back();
        todo.pop_back();
        if (behind[i] || !blue(i)) continue;
        behind[i] = 1;
        const int x = i % S, y = i / S;
        if (x) todo.push_back(i - 1);
        if (x < S - 1) todo.push_back(i + 1);
        if (y) todo.push_back(i - S);
        if (y < S - 1) todo.push_back(i + S);
    }
    auto at = [&](const std::vector<float>& v, int x, int y) { return x < 0 || y < 0 || x >= S || y >= S ? 0.f : v[y * S + x]; };
    std::vector<float> in(S * S), body(S * S);
    for (int y = 0; y < S; ++y)
        for (int x = 0; x < S; ++x) {
            const float u = (x - 54) / 62.f, v = (y - 62) / 61.f;
            const bool off = (y < 62 && u * u + v * v > 1) || (y > 90 && std::hypot(x - 56.f, y - 50.f) > 70);
            in[y * S + x] = behind[y * S + x] || off ? 0.f : 1.f;
        }
    Face f(S * S);
    for (int y = 0; y < S; ++y)
        for (int x = 0; x < S; ++x) {
            float sum = 0;
            for (int j = -1; j < 2; ++j)
                for (int i = -1; i < 2; ++i) sum += at(in, x + i, y + j);
            body[y * S + x] = std::clamp((sum / 9 - .35f) / .5f, 0.f, 1.f);
        }
    for (int y = 0; y < S; ++y)
        for (int x = 0; x < S; ++x) {
            float line = 0;
            bool edge = false;
            for (int j = -2; j < 3; ++j)
                for (int i = -2; i < 3; ++i) {
                    if (i * i + j * j > 4) continue;
                    line += at(body, x + i, y + j);
                    if (i * i < 2 && j * j < 2 && x + i >= 0 && y + j >= 0 && x + i < S && y + j < S) edge |= behind[(y + j) * S + x + i] != 0;
                }
            Pixel p = card[y * S + x];
            const float b = body[y * S + x];
            if (edge) p.b = std::min(p.b, std::max(p.r, p.g));  // the glow behind her
            f[y * S + x] = {p.r * b + kLine.r * (1 - b), p.g * b + kLine.g * (1 - b), p.b * b + kLine.b * (1 - b),
                            std::max(b, std::min(line / 3, 1.f))};
        }
    return f;
}

// Drawn a little smaller, as big as the others' faces.
inline Face Smaller(const Face& f, float scale, float left, float up) {
    Face to(kSide * kSide, kLine);
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < kSide; ++x) {
            const float u = (x + .5f - left) / scale - .5f, v = (y + .5f - up) / scale - .5f;
            const int x0 = static_cast<int>(std::floor(u)), y0 = static_cast<int>(std::floor(v));
            Pixel sum;
            for (int j = 0; j < 2; ++j)
                for (int i = 0; i < 2; ++i) {
                    if (x0 + i < 0 || y0 + j < 0 || x0 + i >= kSide || y0 + j >= kSide) continue;
                    const Pixel& p = f[(y0 + j) * kSide + x0 + i];
                    const float w = (i ? u - x0 : 1 - u + x0) * (j ? v - y0 : 1 - v + y0) * p.a;
                    sum.r += p.r * w, sum.g += p.g * w, sum.b += p.b * w, sum.a += w;
                }
            if (sum.a > 0) to[y * kSide + x] = {sum.r / sum.a, sum.g / sum.a, sum.b / sum.a, sum.a};
        }
    return to;
}

// There is one picture of Kairi only: hurt is reddish, beaten has the blue shade from above that the drawn faces have.
inline Face Shade(Face f, Frame how) {
    for (int i = 0; i < kSide * kSide && how != kFine; ++i) {
        Pixel& p = f[i];
        if (how == kHurt) {
            p.r = std::min(p.r + 10, 255.f), p.g *= .82f, p.b *= .82f;
            continue;
        }
        const float grey = .3f * p.r + .59f * p.g + .11f * p.b, t = std::clamp((93 - i / kSide) / 61.f, 0.f, 1.f) * .8f;
        p.r = p.r * .85f * (1 - t) + grey * .55f * t;
        p.g = p.g * .85f * (1 - t) + grey * .68f * t;
        p.b = p.b * .85f * (1 - t) + grey * .95f * t;
    }
    return f;
}

// Three times as big, as many pixels as Goofy's and Donald's faces from the HD pack have for the same size on the screen: scaled
// smoothly (Lanczos), then every line is pulled together (the picture bent towards its edges) and sharpened, but nothing gets
// lighter or darker than what is right beside it, so there are no halos.
inline Face Sharp(const Face& f) {
    constexpr int K = 3, S = kSide, N = S * K;
    if (f.size() != static_cast<std::size_t>(S) * S) return {};
    using Plane = std::vector<float>;
    auto every = [](auto&& what) {
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x) what(x, y, y * N + x);
    };
    auto near_ = [](int v) { return std::clamp(v, 0, N - 1); };
    auto blur = [&](Plane p, int r) {
        for (int pass = 0; pass < 4; ++pass) {
            Plane to(N * N);
            every([&](int x, int y, int i) {
                for (int k = -r; k <= r; ++k) to[i] += pass % 2 ? p[near_(y + k) * N + x] : p[y * N + near_(x + k)];
                to[i] /= 2 * r + 1;
            });
            p.swap(to);
        }
        return p;
    };
    float weight[K][6];
    for (int k = 0; k < K; ++k) {
        const float u = (k + .5f) / K - .5f;
        const int from = static_cast<int>(std::floor(u)) - 2;
        float sum = 0;
        for (int t = 0; t < 6; ++t) {
            const float d = 3.14159265f * (u - from - t);
            sum += weight[k][t] = std::fabs(d) < 1e-4f ? 1 : 3 * std::sin(d) * std::sin(d / 3) / (d * d);
        }
        for (float& w : weight[k]) w /= sum;
    }
    auto first = [](int v) { return v / K - (v % K * 2 + 1 < K ? 3 : 2); };
    Plane c[4];
    for (int n = 0; n < 4; ++n) {  // colours times alpha, or what lies under nothing would bleed in
        Plane wide(N * S);
        for (int y = 0; y < S; ++y)
            for (int x = 0; x < N; ++x)
                for (int t = 0; t < 6; ++t) {
                    const Pixel& p = f[y * S + std::clamp(first(x) + t, 0, S - 1)];
                    wide[y * N + x] += weight[x % K][t] * (n == 0 ? p.r * p.a / 255 : n == 1 ? p.g * p.a / 255 : n == 2 ? p.b * p.a / 255 : p.a);
                }
        c[n].assign(N * N, 0);
        every([&](int x, int y, int i) {
            for (int t = 0; t < 6; ++t) c[n][i] += weight[y % K][t] * wide[std::clamp(first(y) + t, 0, S - 1) * N + x];
            c[n][i] = std::clamp(c[n][i], 0.f, 1.f);
        });
    }
    Plane edge(N * N);
    auto light = [&](int x, int y) {
        const int i = near_(y) * N + near_(x);
        return .3f * c[0][i] + .59f * c[1][i] + .11f * c[2][i] + .5f * c[3][i];
    };
    every([&](int x, int y, int i) { edge[i] = std::min(3 * std::hypot(light(x + 1, y) - light(x - 1, y), light(x, y + 1) - light(x, y - 1)), 1.f); });
    edge = blur(edge, 1);
    for (Plane& p : c) {
        Plane bent(N * N);
        every([&](int x, int y, int i) {
            constexpr float kPull = 2;
            const float u = std::clamp(x - kPull * (edge[y * N + near_(x + 1)] - edge[y * N + near_(x - 1)]), 0.f, N - 1.001f);
            const float v = std::clamp(y - kPull * (edge[near_(y + 1) * N + x] - edge[near_(y - 1) * N + x]), 0.f, N - 1.001f);
            const int a = static_cast<int>(u), b = static_cast<int>(v), at = b * N + a;
            const float s = u - a, t = v - b;
            bent[i] = (p[at] * (1 - s) + p[at + 1] * s) * (1 - t) + (p[at + N] * (1 - s) + p[at + N + 1] * s) * t;
        });
        const Plane soft = blur(bent, 1);
        every([&](int x, int y, int i) {
            float low = 1, high = 0;
            for (int k = -1; k < 2; ++k)
                for (int j = -1; j < 2; ++j) {
                    const float q = bent[near_(y + k) * N + near_(x + j)];
                    low = std::min(low, q), high = std::max(high, q);
                }
            p[i] = std::clamp(bent[i] + 1.4f * (bent[i] - soft[i]), low, high);
        });
    }
    Face to(N * N);
    for (int i = 0; i < N * N; ++i) {
        const float a = c[3][i];
        if (a > .004f) to[i] = {std::min(255 * c[0][i] / a, 255.f), std::min(255 * c[1][i] / a, 255.f), std::min(255 * c[2][i] / a, 255.f), a};
    }
    return to;
}

// The strip as the game's own HD pictures are: a DDS file, 32 bits a pixel, blue first. Empty = a face is missing.
inline Bytes Strip(const Face (&f)[kFrames]) {
    const auto h = static_cast<std::uint32_t>(std::lround(std::sqrt(static_cast<double>(f[0].size())))), w = h * kFrames;
    if (!h) return {};
    std::uint32_t head[32] = {0x20534444, 124, 0x2100F, h, w, w * 4, 1, 1};
    const std::uint32_t format[] = {32, 0x41, 0, 32, 0xFF0000, 0xFF00, 0xFF, 0xFF000000, 0x1000};
    std::memcpy(head + 19, format, sizeof(format));
    Bytes d(sizeof(head) + 4ull * w * h);
    std::memcpy(d.data(), head, sizeof(head));
    for (int k = 0; k < kFrames; ++k) {
        if (f[k].size() != static_cast<std::size_t>(h) * h) return {};
        for (std::uint32_t i = 0; i < h * h; ++i) {
            const Pixel p = f[k][i].a > 0 ? f[k][i] : kLine;  // the colour of nothing shows at the edges when it is scaled
            std::uint8_t* to = d.data() + sizeof(head) + 4ull * (i / h * w + k * h + i % h);
            const float v[] = {p.b, p.g, p.r, p.a * 255};
            for (int c = 0; c < 4; ++c) to[c] = static_cast<std::uint8_t>(std::clamp(v[c] + .5f, 0.f, 255.f));
        }
    }
    return d;
}

// The player's own strip instead: three faces side by side, in a DDS format the game takes (32 bits blue first, DXT1 to 5).
inline bool Usable(const Bytes& d) {
    const std::uint32_t h = U32(d, 12), w = U32(d, 16), kind = U32(d, 0x50), code = U32(d, 0x54);
    if (U32(d, 0) != 0x20534444 || U32(d, 4) != 124 || U32(d, 0x4C) != 32 || h < 16 || h > 2048 || w != h * 3) return false;
    const std::uint64_t all = std::uint64_t {w} * h, blocks = std::uint64_t {(w + 3) / 4} * ((h + 3) / 4);
    if (kind == 0x41 && !code)
        return U32(d, 0x58) == 32 && U32(d, 0x5C) == 0xFF0000 && U32(d, 0x60) == 0xFF00 && U32(d, 0x64) == 0xFF && U32(d, 0x68) == 0xFF000000 &&
               d.size() >= 128 + all * 4;
    return kind == 4 && (code & 0xFFFFFF) == 0x545844 && code >> 24 >= '1' && code >> 24 <= '5' &&
           d.size() >= 128 + blocks * (code >> 24 == '1' ? 8 : 16);
}

// The dark circle behind a face. The game has one, but it lets half of what is behind it through: before a lamp it is hardly there.
// So the picture brings its own as well, under the face, as wide as the ring's hole (`radius` of the picture's side; the hole's
// middle is the picture's). A DXT file stays as it is.
inline void Circle(Bytes& d, float radius) {
    if (!Usable(d) || U32(d, 0x50) != 0x41) return;
    const int h = static_cast<int>(U32(d, 12)), w = h * kFrames;
    const float dark[] = {8, 6, 14};  // blue first
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const float away = std::hypot(x % h + .5f - h * .5f, y + .5f - h * .505f), under = .75f * std::clamp(radius * h - away + .5f, 0.f, 1.f);
            std::uint8_t* p = d.data() + 128 + 4ull * (static_cast<std::size_t>(y) * w + x);
            const float a = p[3] / 255.f, all = a + under * (1 - a);
            if (under <= 0 || a >= 1) continue;
            for (int c = 0; c < 3; ++c) p[c] = static_cast<std::uint8_t>((p[c] * a + dark[c] * under * (1 - a)) / all + .5f);
            p[3] = static_cast<std::uint8_t>(all * 255 + .5f);
        }
}

inline Bytes OwnStrip(const std::wstring& file) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, file.c_str(), L"rb") || !f) return {};
    Bytes d(24 << 20);
    d.resize(std::fread(d.data(), 1, d.size(), f));
    std::fclose(f);
    if (!Usable(d)) return {};
    if (U32(d, 8) & 0x20000) {  // smaller copies behind the picture: not needed, and they may be cut short
        const std::uint32_t flags = U32(d, 8) & ~0x20000u;
        std::memcpy(d.data() + 8, &flags, 4);
    }
    return d;
}

inline Bytes Riku(const std::wstring& hed) {  // FORM/0062/FO0062.RTM
    const Bytes z = FromPackage(hed, {0x9C, 0xE9, 0xA6, 0x12, 0xF8, 0xCC, 0x77, 0x76, 0x18, 0x48, 0x3F, 0x44, 0x2F, 0x41, 0xB5, 0xBA}, "UK_gauge.imz");
    return Strip({Sharp(Cut(z, 0, 0)), Sharp(Cut(z, 1, 0)), Sharp(Cut(z, 0, 1))});
}

inline Bytes Kairi(const std::wstring& hed) {  // FORM/0054/FO0054.RTM
    const Face card = Cut(FromPackage(hed, {0x56, 0x56, 0xB5, 0xCA, 0x3A, 0xE0, 0x64, 0x9E, 0x68, 0x58, 0x51, 0x2F, 0x16, 0xF5, 0x6C, 0x3D}, "card_n.imz"), 0, 1);
    if (card.empty()) return {};
    const Face her = Smaller(CutOut(card), .875f, 8, 10);
    return Strip({Sharp(her), Sharp(Shade(her, kHurt)), Sharp(Shade(her, kBeaten))});
}

}  // namespace kh1coop::faces
