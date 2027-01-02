#pragma once
// Riku's own moves. KH1's Riku has one way to run and one attack combo, but the Riku one plays in Re:Chain of Memories (its
// character 101) is the same body: 101 of his 102 joints rest where KH1's Riku has them (in metres there), so his motions fit
// without any bending. They are read from the player's own files (PLAYER/0101/PL0101.ANN and .MDL of Recom.pkg) each time the
// game starts; the mod carries none. What he has no move for (magic, guard, ladders, swimming) stays Sora's (kh1_retarget.hpp).
// Which of Sora's motions is which of his: both games' Sora play the same motions, found by comparing every joint, and Re:CoM's
// tables say which of Riku's moves stands for which of its Sora's. No game needed here: tests/kh1_riku_test.cpp.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

#include "kh1_retarget.hpp"

namespace kh1coop::riku {

using Bytes = std::vector<std::uint8_t>;
constexpr int kJoints = 102, kHip = 2, kWaist = 25, kChest = 27;  // Re:CoM's
constexpr int kBody = 227, kUpper = 66, kChestEnd = 72;           // KH1's: from kUpper on nothing hangs from the legs' hip; kChestEnd lies where the neck starts
constexpr float kPi = 3.14159265f;

struct Move {
    std::uint8_t slot, variant, frames;  // Sora's motion in KH1 (60 a second), and how long it is: another length is another motion
    std::uint8_t clip;                   // Riku's (30 a second)
    bool loops;
};
constexpr Move kMoves[] = {
    {0x00, 0, 120, 1, true},   {0x00, 1, 170, 31, true},                            // stands: at ease, in a fight
    {0x01, 0, 60, 28, true},   {0x01, 1, 60, 2, true},   {0x01, 2, 48, 32, true},   // walks: at ease, with empty hands, in a fight
    {0x02, 0, 36, 21, true},   {0x02, 1, 36, 3, true},   {0x02, 2, 36, 33, true},   // runs
    {0x04, 0, 26, 4, false},   {0x05, 0, 14, 5, false},  {0x06, 0, 40, 6, true},    {0x07, 0, 28, 7, false},  // jumps, rises, falls, lands
    {0x09, 0, 34, 4, false},   {0x0A, 0, 26, 5, false},  {0x0B, 0, 40, 6, true},    {0x0C, 0, 28, 7, false},  // High Jump
    {0x48, 0, 70, 37, false},  {0x4B, 0, 70, 38, false}, {0x4C, 0, 72, 40, false},  {0x4D, 0, 72, 41, false}, {0x4E, 0, 30, 39, false},  // is hit
    {0x6E, 0, 60, 43, false},  {0x6F, 0, 64, 43, false}, {0x70, 0, 40, 51, false},
    {0xB5, 0, 60, 78, false},  {0xB6, 0, 80, 79, true},  {0xB9, 0, 40, 80, true},   {0xBB, 0, 54, 81, false}, // lifts, holds, carries, throws
    {0xC8, 0, 48, 44, false},  {0xC9, 0, 48, 46, false}, {0xCA, 0, 64, 45, false},  {0xCB, 0, 80, 47, false}, // the combo on the ground
    {0xCC, 0, 40, 49, false},  {0xCD, 0, 42, 48, false}, {0xCE, 0, 56, 50, false},                            // in the air
    {0xDC, 0, 38, 56, false}};                                                                                // Dodge Roll

constexpr const Move* Find(std::uint32_t slot, std::uint32_t variant, std::uint32_t frames) {
    for (const Move& m : kMoves)
        if (m.slot == slot && m.variant == variant && m.frames == frames) return &m;
    return nullptr;
}

// A joint's turn (row vectors, as the game's matrices) and its place, both as its parent sees them.
struct Part {
    float q[4] = {0, 0, 0, 1}, at[3] = {};
};
using BodyPose = std::vector<Part>;

struct Turn {
    float m[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
};
inline Turn Mul(const Turn& a, const Turn& b) {
    Turn r;
    for (int i = 0; i < 3; ++i)
        for (int k = 0; k < 3; ++k) r.m[i][k] = a.m[i][0] * b.m[0][k] + a.m[i][1] * b.m[1][k] + a.m[i][2] * b.m[2][k];
    return r;
}
inline Turn Back(const Turn& a) {
    Turn r;
    for (int i = 0; i < 3; ++i)
        for (int k = 0; k < 3; ++k) r.m[i][k] = a.m[k][i];
    return r;
}
inline Turn TurnIn(const Matrix& a) {  // without its scale
    Turn r;
    for (int i = 0; i < 3; ++i) {
        const float n = std::sqrt(a.m[i][0] * a.m[i][0] + a.m[i][1] * a.m[i][1] + a.m[i][2] * a.m[i][2]);
        for (int k = 0; k < 3; ++k) r.m[i][k] = n > 1e-9f ? a.m[i][k] / n : i == k ? 1.0f : 0.0f;
    }
    return r;
}
inline void Move3(const float (&v)[3], const Turn& t, float* out) {
    for (int k = 0; k < 3; ++k) out[k] = v[0] * t.m[0][k] + v[1] * t.m[1][k] + v[2] * t.m[2][k];
}
inline void ToQ(const Turn& t, float (&q)[4]) {
    const auto& m = t.m;
    const float w = 1 + m[0][0] + m[1][1] + m[2][2], x = 1 + m[0][0] - m[1][1] - m[2][2], y = 1 - m[0][0] + m[1][1] - m[2][2],
                z = 1 - m[0][0] - m[1][1] + m[2][2], best = std::max({w, x, y, z});
    if (best == w) q[3] = w, q[0] = m[1][2] - m[2][1], q[1] = m[2][0] - m[0][2], q[2] = m[0][1] - m[1][0];
    else if (best == x) q[0] = x, q[3] = m[1][2] - m[2][1], q[1] = m[0][1] + m[1][0], q[2] = m[0][2] + m[2][0];
    else if (best == y) q[1] = y, q[3] = m[2][0] - m[0][2], q[0] = m[0][1] + m[1][0], q[2] = m[1][2] + m[2][1];
    else q[2] = z, q[3] = m[0][1] - m[1][0], q[0] = m[0][2] + m[2][0], q[1] = m[1][2] + m[2][1];
    const float n = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    for (float& v : q) v /= n;
}
inline Turn FromQ(const float (&q)[4]) {
    const float x = q[0], y = q[1], z = q[2], w = q[3];
    return {{{1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w)},
             {2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w)},
             {2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y)}}};
}
inline Part Between(const Part& a, const Part& b, float u) {
    Part r;
    float dot = 0, n = 0;
    for (int k = 0; k < 4; ++k) dot += a.q[k] * b.q[k];
    for (int k = 0; k < 4; ++k) r.q[k] = a.q[k] * (1 - u) + b.q[k] * (dot < 0 ? -u : u), n += r.q[k] * r.q[k];
    n = std::sqrt(n);
    for (float& v : r.q) v /= n;
    for (int k = 0; k < 3; ++k) r.at[k] = a.at[k] * (1 - u) + b.at[k] * u;
    return r;
}

// KH1's Riku at rest. Model space: y goes up, he looks along +z.
struct Body {
    std::vector<Matrix> rest;
    std::vector<int> parent;
    bool Set(const FileJoint* joints, int count) {
        if (count != kBody) return false;
        rest = RestPose(joints, count), parent.resize(count);
        for (int i = 0; i < count; ++i)
            if (parent[i] = joints[i].Parent() == 0x3FF ? -1 : joints[i].Parent(); parent[i] >= i) return false;
        return true;
    }
};

// Joints as they are drawn, seen from `base` (where he is and looks in the room), and back.
inline void Take(const Body& b, const Matrix* now, const Matrix& base, BodyPose* out) {
    const Turn room = Back(TurnIn(base));
    Turn turn[kBody];
    out->resize(kBody);
    for (int i = 0; i < kBody; ++i) {
        const int p = b.parent[i];
        turn[i] = Mul(Mul(Back(TurnIn(b.rest[i])), TurnIn(now[i])), room);
        const float* from = p < 0 ? base.m[3] : now[p].m[3];
        const float away[3] = {now[i].m[3][0] - from[0], now[i].m[3][1] - from[1], now[i].m[3][2] - from[2]};
        float model[3];
        Move3(away, room, model);
        Part& part = (*out)[i];
        if (p < 0) ToQ(turn[i], part.q), std::memcpy(part.at, model, sizeof(model));
        else ToQ(Mul(turn[i], Back(turn[p])), part.q), Move3(model, Back(turn[p]), part.at);
    }
}
inline void Put(const Body& b, const BodyPose& pose, const Matrix& base, Matrix* out) {
    const Turn room = TurnIn(base);
    Turn turn[kBody];
    float at[kBody][3];
    for (int i = 0; i < kBody; ++i) {
        const int p = b.parent[i];
        turn[i] = FromQ(pose[i].q);
        std::memcpy(at[i], pose[i].at, sizeof(at[i]));
        if (p >= 0) {
            turn[i] = Mul(turn[i], turn[p]);
            Move3(pose[i].at, turn[p], at[i]);
            for (int k = 0; k < 3; ++k) at[i][k] += at[p][k];
        }
        const Turn all = Mul(turn[i], room);
        float place[3];
        Move3(at[i], room, place);
        for (int r = 0; r < 3; ++r) {
            const float row[3] = {b.rest[i].m[r][0], b.rest[i].m[r][1], b.rest[i].m[r][2]};
            Move3(row, all, out[i].m[r]);
            out[i].m[r][3] = 0;
        }
        for (int k = 0; k < 3; ++k) out[i].m[3][k] = place[k] + base.m[3][k];
        out[i].m[3][3] = 1;
    }
}

// Reading that can't leave the file: past its end there are zeros, and `bad` says so.
struct Reader {
    const std::uint8_t* d;
    std::size_t size;
    bool bad = false;
    template <typename T>
    T Get(std::size_t at) {
        T v {};
        if (at > size || size - at < sizeof(T)) return bad = true, v;
        std::memcpy(&v, d + at, sizeof(T));
        return v;
    }
};

// One number over the time of a clip: constant, or keys with straight lines or curves between them.
struct Track {
    std::vector<float> at, value;
    std::vector<bool> straight;
    float Get(float t) const {
        const int n = static_cast<int>(at.size());
        if (n == 1 || t <= at[0]) return value[0];
        for (int i = 0; i + 1 < n; ++i) {
            if (t > at[i + 1]) continue;
            const float h = at[i + 1] - at[i], u = (t - at[i]) / h;
            if (n == 2 || straight[i]) return value[i] + (value[i + 1] - value[i]) * u;
            const auto slope = [&](int k) { return (value[k + 1] - value[k]) / (at[k + 1] - at[k]); };
            const float a = i ? slope(i - 1) : slope(0), b = i + 2 < n ? slope(i + 1) : slope(i);
            return (2 * u * u * u - 3 * u * u + 1) * value[i] + (u * u * u - 2 * u * u + u) * h * a + (3 * u * u - 2 * u * u * u) * value[i + 1] + (u * u * u - u * u) * h * b;
        }
        return value[n - 1];
    }
};

// Re:CoM's motion and model files, as its own code reads them (exe+0x29F3A0, 0x27ABC0, 0x27B320, 0x27C1D0).
struct Skeleton {
    std::vector<Matrix> rest;  // centimetres
    std::vector<int> parent;
};
inline bool ReadModel(const Bytes& file, Skeleton* out) {
    Reader f {file.data(), file.size()};
    const std::size_t b = f.Get<std::uint32_t>(0), names = b + f.Get<std::uint32_t>(b + 4), places = b + f.Get<std::uint32_t>(b + 8);
    if (f.Get<std::uint16_t>(b) != kJoints) return false;
    out->rest.resize(kJoints), out->parent.resize(kJoints);
    for (int i = 0; i < kJoints; ++i) {
        const int p = f.Get<std::int16_t>(names + 20 * i + 16);
        if (p >= i) return false;
        Matrix m = f.Get<Matrix>(places + 64 * i);
        for (int k = 0; k < 3; ++k) m.m[3][k] *= 100;
        out->parent[i] = p, out->rest[i] = p < 0 ? m : kh1coop::Mul(m, out->rest[p]);
    }
    return !f.bad;
}

struct Clip {
    int frames = 0, joints = 0, per = 0;
    std::vector<Track> tracks;  // of each joint: place, turn in degrees, maybe scale (only the sword's: when it isn't there)
};
inline bool ReadClip(const Bytes& file, int which, Clip* out) {
    Reader f {file.data(), file.size()};
    const std::size_t count = f.Get<std::uint32_t>(0);
    if (which < 0 || count > 1000 || static_cast<std::size_t>(which) >= count) return false;
    std::size_t c = 4 + 20 * count;
    for (int i = 0; i < which; ++i) c += f.Get<std::uint32_t>(4 + 20 * i);
    const std::size_t size = f.Get<std::uint32_t>(4 + 20 * which);
    if (!size || c + size > file.size()) return false;
    out->joints = f.Get<std::int16_t>(c + 0x10), out->frames = f.Get<std::int16_t>(c + 0x12);
    const int flags = f.Get<std::uint8_t>(c + 0x16);
    out->per = flags & 2 ? 9 : 6;
    if (out->joints != kJoints || out->frames < 2 || (flags >> 2 & 7) != 1) return false;  // 30 a second
    const int n = out->joints * out->per;
    const std::size_t mask = c + 0x18 + (f.Get<std::uint8_t>(c + 0x17) ? 4 : 0), fixed = mask + (((n + 7) / 8 + 3) & ~3), sizes = fixed + 4 * n;
    std::size_t at = sizes + 4 * n;
    out->tracks.assign(n, {});
    for (int i = 0; i < n && !f.bad; ++i) {
        Track& t = out->tracks[i];
        if (f.Get<std::uint8_t>(mask + i / 8) >> (i & 7) & 1) {
            t.at = {0}, t.value = {f.Get<float>(fixed + 4 * i)};
            continue;
        }
        const int keys = f.Get<std::int32_t>(at);
        const float low = f.Get<float>(at + 4), range = f.Get<float>(at + 8);
        if (keys < 1 || keys > out->frames) return false;
        const bool wide = out->frames >= 256;
        const std::size_t when = at + 12, what = when + (wide ? 2 * keys : (keys + 1) & ~1), how = what + 2 * keys;
        for (int k = 0; k < keys; ++k) {
            t.at.push_back(static_cast<float>(wide ? f.Get<std::uint16_t>(when + 2 * k) : f.Get<std::uint8_t>(when + k)));
            t.value.push_back(f.Get<std::uint16_t>(what + 2 * k) / 65535.0f * range + low);
            t.straight.push_back(f.Get<std::uint8_t>(how + k / 8) >> (k & 7) & 1);
            if (k && t.at[k] <= t.at[k - 1]) return false;
        }
        at += f.Get<std::uint32_t>(sizes + 4 * i);
    }
    if (f.bad || at > c + size) return false;
    for (const Track& t : out->tracks)
        for (const float v : t.value)
            if (!std::isfinite(v) || std::fabs(v) > 1e5f) return false;
    return true;
}

// All his moves on KH1's body, a pose a frame, made once.
class Moves {
public:
    bool Load(const Bytes& motions, const Bytes& model, const Body& body) {
        Skeleton his;
        if (body.rest.size() != kBody || !ReadModel(model, &his) || !Pair(his, body)) return false;
        std::vector<std::vector<BodyPose>> all(256);
        for (const Move& m : kMoves) {
            Clip clip;
            if (!all[m.clip].empty()) continue;
            if (!ReadClip(motions, m.clip, &clip)) return false;
            for (int t = 0; t < clip.frames; ++t) all[m.clip].push_back(PoseAt(clip, his, body, static_cast<float>(t)));
        }
        clips_ = std::move(all);
        return true;
    }
    bool Ready() const { return !clips_.empty(); }
    int Frames(int clip) const { return static_cast<int>(clips_[clip].size()); }
    int PairOf(int joint) const { return pair_[joint]; }

    void At(int clip, float t, bool loops, BodyPose* out) const {
        const auto& c = clips_[clip];
        const int n = static_cast<int>(c.size());
        t = loops ? std::fmod(std::fmax(t, 0.0f), static_cast<float>(n)) : std::clamp(t, 0.0f, n - 1.0f);
        const int a = std::min(static_cast<int>(t), n - 1), b = a + 1 < n ? a + 1 : loops ? 0 : a;
        out->resize(kBody);
        for (int i = 0; i < kBody; ++i) (*out)[i] = Between(c[a][i], c[b][i], t - a);
    }

private:
    // Each of KH1's joints goes with the one of Re:CoM's that rests in the same place, or with its parent.
    bool Pair(const Skeleton& his, const Body& body) {
        std::vector<bool> used(kJoints);
        pair_.assign(kBody, 0);
        for (int j = 0; j < kBody; ++j) {
            int best = -1;
            for (int i = 1; i < kJoints && best < 0; ++i) {
                float d = 0;
                for (int k = 0; k < 3; ++k) d = std::fmax(d, std::fabs(his.rest[i].m[3][k] - body.rest[j].m[3][k]));
                if (d < .03f) best = i;
            }
            const auto near_ = [&](int i) { return std::fabs(his.rest[i].m[3][1] - body.rest[j].m[3][1]) < .03f; };
            if (best >= 0 && best <= kHip && near_(kWaist)) best = j < kUpper ? kHip : kWaist;  // three rest in the hips
            if (j == kChestEnd) best = kChest;
            if (best < 0 && body.parent[j] < 0) return false;
            pair_[j] = best < 0 ? pair_[body.parent[j]] : best;
            used[pair_[j]] = true;
        }
        for (int i = kHip; i < kJoints; ++i)
            if (!used[i]) return false;
        return true;
    }

    BodyPose PoseAt(const Clip& clip, const Skeleton& his, const Body& body, float t) const {
        std::vector<Turn> now(kJoints), turn(kJoints);
        std::vector<Matrix> joints(kBody);
        float at[kJoints][3];
        for (int i = 0; i < kJoints; ++i) {
            float v[6];
            for (int k = 0; k < 6; ++k) v[k] = clip.tracks[i * clip.per + k].Get(t) * (k < 3 ? 100 : kPi / 180);
            const float cx = std::cos(v[3]), sx = std::sin(v[3]), cy = std::cos(v[4]), sy = std::sin(v[4]), cz = std::cos(v[5]), sz = std::sin(v[5]);
            now[i] = Mul(Mul(Turn {{{1, 0, 0}, {0, cx, sx}, {0, -sx, cx}}}, Turn {{{cy, 0, -sy}, {0, 1, 0}, {sy, 0, cy}}}), Turn {{{cz, sz, 0}, {-sz, cz, 0}, {0, 0, 1}}});
            const int p = his.parent[i];
            const float place[3] = {v[0], v[1], v[2]};
            std::memcpy(at[i], place, sizeof(place));
            if (p < 0) at[i][0] = at[i][2] = 0;  // the way he goes: KH1 moves its characters by Sora's
            else {
                Move3(place, now[p], at[i]);
                for (int k = 0; k < 3; ++k) at[i][k] += at[p][k];
                now[i] = Mul(now[i], now[p]);
            }
            turn[i] = Mul(Back(TurnIn(his.rest[i])), now[i]);
        }
        for (int j = 0; j < kBody; ++j) {
            const int i = pair_[j];
            const Turn all = Mul(TurnIn(body.rest[j]), turn[i]);
            const float away[3] = {body.rest[j].m[3][0] - his.rest[i].m[3][0], body.rest[j].m[3][1] - his.rest[i].m[3][1], body.rest[j].m[3][2] - his.rest[i].m[3][2]};
            Move3(away, turn[i], joints[j].m[3]);
            for (int k = 0; k < 3; ++k) joints[j].m[3][k] += at[i][k];
            for (int r = 0; r < 3; ++r) std::memcpy(joints[j].m[r], all.m[r], sizeof(all.m[r]));
            joints[j].m[3][3] = 1;
        }
        Matrix origin {};
        for (int k = 0; k < 4; ++k) origin.m[k][k] = 1;
        BodyPose pose;
        Take(body, joints.data(), origin, &pose);
        return pose;
    }

    std::vector<int> pair_;
    std::vector<std::vector<BodyPose>> clips_;
};

// One Riku on the screen. Goes along with Sora's motion: what is done once (an attack, a jump) at the same share of it, so that
// it hits when Sora's does; what goes round (standing, running) at his own pace.
class Figure {
public:
    void Reset() { *this = {}; }
    // `joints`: in, the body in Sora's pose; out, as it is to be drawn. `move`: null = he has none for this.
    // Returns whether `joints` were changed: his own move, or on the way out of one.
    bool Frame(const Moves& moves, const Body& body, const Move* move, float time, const Matrix& base, std::uint32_t nowMs, Matrix* joints) {
        if (!moves.Ready()) move = nullptr;
        const bool again = move && move == move_ && !move->loops && time < time_ - 2;
        const bool other = move != move_ || again;
        const bool fresh = !seen_ || nowMs - last_ > 500;  // not drawn for a while: nothing to come from
        if (move) {
            if (other || fresh) clock_ = move->loops ? time : 0;
            else if (move->loops) {
                float step = time - time_;
                if (step < 0) step += move->frames;  // round again
                clock_ += std::clamp(step, 0.0f, 8.0f);
                clock_ = std::fmod(clock_, 2.0f * moves.Frames(move->clip));
            }
            const float at = move->loops ? clock_ / 2 : time / move->frames * (moves.Frames(move->clip) - 1);
            moves.At(move->clip, at, move->loops, &next_);
        } else Take(body, joints, base, &next_);
        if (other && !fresh) from_ = shown_, since_ = nowMs, blends_ = true;
        else if (fresh) blends_ = false;
        const float u = blends_ ? (nowMs - since_) / static_cast<float>(kBlendMs) : 1.0f;
        if (u >= 1) blends_ = false;
        const bool touched = move || blends_;
        if (blends_) {
            const float s = u * u * (3 - 2 * u);
            for (int i = 0; i < kBody; ++i) next_[i] = Between(from_[i], next_[i], s);
        }
        if (touched) Put(body, next_, base, joints);
        shown_.swap(next_);
        move_ = move, time_ = time, last_ = nowMs, seen_ = true;
        return touched;
    }

private:
    static constexpr std::uint32_t kBlendMs = 100;
    const Move* move_ = nullptr;
    float time_ = 0, clock_ = 0;
    std::uint32_t since_ = 0, last_ = 0;
    bool blends_ = false, seen_ = false;
    BodyPose from_, shown_, next_;
};

}  // namespace kh1coop::riku
