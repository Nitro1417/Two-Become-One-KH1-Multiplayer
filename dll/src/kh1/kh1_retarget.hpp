#pragma once
// Sora's pose on another character's body. No game needed (tests/kh1_proto_test.cpp).
//
// Sora, Riku and Kairi rest in the same T-pose with the same parts in the same order, so a part of the other body turns
// as Sora's part has turned away from his rest: turn = rest(Sora)^-1 * now(Sora), then now = rest * turn. Lengths stay the
// body's own: every joint sits where its own rest puts it on its parent. Joints Sora has none for go along with their
// parent. The hips' height is scaled, then the whole body is set so that its lower foot is as high as his.
// Matrices as the game keeps them: 4 rows, a point is a row on the left, row 3 is the place.
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace kh1coop {

struct Matrix {
    float m[4][4];
};

// A joint in a model file (.mdls), 0x30 bytes.
struct FileJoint {
    float scale[3];
    std::uint32_t index;
    float turn[3];
    std::int32_t pad;
    float place[3];
    std::uint32_t links;  // low 10 bits: the parent, 0x3FF = none
    int Parent() const { return static_cast<int>(links & 0x3FF); }
};
static_assert(sizeof(FileJoint) == 0x30);

struct JointPair {
    std::uint8_t body;
    std::uint16_t sora;
};

struct BodyMap {
    int soraJoints, bodyJoints;
    const JointPair* pairs;
    int pairCount;
    int hips, soraHips;
    int feet[4], soraFeet[4];      // left and right ankle and toes
    int skirtFirst, skirtLast;     // this range hangs from the hips and is pushed by the thighs; -1 = no skirt
    int soraThighs[2];             // on -x, on +x
    bool tail = false;             // his mer-form: he has no feet, so the hips are where his are, and `gone` and all below it is left out
    int gone[2] = {-1, -1};
};

constexpr JointPair kKairiPairs[] = {
    {0, 2}, {1, 2}, {2, 2}, {86, 69}, {87, 69}, {88, 70}, {91, 77}, {92, 77},           // hips, waist, chest
    {145, 145}, {146, 146}, {149, 150},                                                  // neck, head
    {184, 90}, {187, 93}, {188, 94}, {191, 97}, {194, 100},                              // the arm on -x
    {197, 104}, {198, 105}, {199, 106}, {202, 109}, {203, 110}, {204, 111}, {207, 114}, {208, 115}, {209, 116},
    {212, 119}, {213, 120}, {214, 121}, {217, 124}, {218, 125}, {219, 126},
    {95, 195}, {98, 198}, {99, 199}, {102, 202}, {105, 205},                             // the arm on +x
    {108, 208}, {109, 209}, {110, 210}, {113, 213}, {114, 214}, {115, 215}, {118, 218}, {119, 219}, {120, 220},
    {123, 223}, {124, 224}, {125, 225}, {128, 228}, {129, 229}, {130, 230},
    {35, 17}, {36, 18}, {39, 21}, {45, 24}, {17, 43}, {18, 44}, {21, 47}, {27, 50}};     // the legs

constexpr int kKairiHand = 194;  // Sora's 100
constexpr BodyMap kKairiMap = {293, 221, kKairiPairs, static_cast<int>(sizeof(kKairiPairs) / sizeof(JointPair)), 2, 2,
                               {39, 21, 45, 27}, {21, 47, 24, 50}, 4, 85, {17, 43}};

// His sword (187..201) is part of his model and hangs from the hand: it goes where the hand goes, held as in his own
// attacks. His ring and little finger are the other way round in the file on +x.
constexpr JointPair kRikuPairs[] = {
    {0, 2}, {1, 2}, {2, 2}, {66, 69}, {67, 69}, {68, 70}, {70, 77}, {71, 77},            // hips, waist, chest
    {112, 145}, {113, 146}, {114, 147}, {117, 150},                                      // neck, head
    {174, 90}, {177, 93}, {178, 94}, {181, 97}, {184, 100},                              // the arm on -x
    {203, 104}, {204, 105}, {205, 106}, {208, 109}, {209, 110}, {210, 111}, {213, 114}, {214, 115}, {215, 116},
    {218, 119}, {219, 120}, {220, 121}, {223, 124}, {224, 125}, {225, 126},
    {74, 195}, {77, 198}, {78, 199}, {81, 202}, {84, 205},                               // the arm on +x
    {87, 208}, {88, 209}, {89, 210}, {92, 213}, {93, 214}, {94, 215}, {97, 218}, {98, 219}, {99, 220},
    {107, 223}, {108, 224}, {109, 225}, {102, 228}, {103, 229}, {104, 230},
    {42, 17}, {43, 18}, {46, 21}, {49, 24}, {11, 43}, {12, 44}, {15, 47}, {18, 50}};     // the legs

constexpr int kRikuHand = 184, kRikuSword[2] = {187, 201};
constexpr BodyMap kRikuMap = {293, 227, kRikuPairs, static_cast<int>(sizeof(kRikuPairs) / sizeof(JointPair)), 2, 2,
                              {46, 15, 49, 18}, {21, 47, 24, 50}, 0, -1, {17, 43}};

// Sora in Atlantica (xa_lm_0000): the same rest and the same order down to the fingertips, a tail (3..39) for the legs, and
// fewer joints. So the pairs above serve there too: each of his joints by its number there, the legs' ones by none.
constexpr int kMerJoints = 187, kFirstUpper = 40;
constexpr int MerOf(int sora) {
    constexpr JointPair same[] = {{2, 2}, {69, 41}, {70, 42}, {77, 45}, {90, 136}, {93, 139}, {94, 140}, {97, 143}, {100, 146},
                                  {145, 86}, {146, 87}, {147, 88}, {150, 91}, {195, 48}, {198, 51}, {199, 52}, {202, 55}, {205, 58}};
    for (const JointPair& s : same)
        if (s.body == sora) return s.sora;
    for (int side = 0; side < 2; ++side)  // the fingers: five of three joints, five numbers apart
        for (int f = 0; f < 5; ++f)
            if (const int first = (side ? 208 : 104) + 5 * f; sora >= first && sora < first + 3) return (side ? 61 : 150) + 5 * f + sora - first;
    return -1;
}
template <std::size_t N>
struct MerPairs {
    JointPair pairs[N] {};
    int count = 0;
    constexpr explicit MerPairs(const JointPair (&from)[N]) {
        for (const JointPair& p : from)
            if (const int mer = MerOf(p.sora); mer >= 0) pairs[count++] = {p.body, static_cast<std::uint8_t>(mer)};
    }
};
inline constexpr MerPairs kKairiMerPairs {kKairiPairs};
inline constexpr MerPairs kRikuMerPairs {kRikuPairs};
// The Sora of the story scenes (actor 0x20003 in the Dive), who can move his face: the same rest, one joint fewer before the
// neck's place and 116 more in the face. Every joint the pairs name has its twin there.
constexpr int kSceneJoints = 408;
constexpr int SceneOf(int sora) { return sora <= 101 ? sora : sora <= 150 ? sora - 1 : sora >= 195 ? sora + 115 : -1; }
template <std::size_t N>
struct ScenePairs {
    JointPair pairs[N] {};
    constexpr explicit ScenePairs(const JointPair (&from)[N]) {
        for (std::size_t i = 0; i < N; ++i) pairs[i] = {from[i].body, static_cast<std::uint16_t>(SceneOf(from[i].sora))};
    }
};
inline constexpr ScenePairs kKairiScenePairs {kKairiPairs};
inline constexpr ScenePairs kRikuScenePairs {kRikuPairs};
constexpr BodyMap InScenes(BodyMap m, const JointPair* pairs) { return m.soraJoints = kSceneJoints, m.pairs = pairs, m; }  // (its legs have the same numbers)
constexpr BodyMap kKairiSceneMap = InScenes(kKairiMap, kKairiScenePairs.pairs), kRikuSceneMap = InScenes(kRikuMap, kRikuScenePairs.pairs);
static_assert(SceneOf(50) == 50 && SceneOf(104) == 103 && SceneOf(150) == 149 && SceneOf(205) == 320 && SceneOf(292) == kSceneJoints - 1);
constexpr BodyMap kKairiMerMap = {kMerJoints, 221, kKairiMerPairs.pairs, kKairiMerPairs.count, 2, 2, {}, {}, 0, -1, {-1, -1}, true, {35, 17}};
constexpr BodyMap kRikuMerMap = {kMerJoints, 227, kRikuMerPairs.pairs, kRikuMerPairs.count, 2, 2, {}, {}, 0, -1, {-1, -1}, true, {42, 11}};

inline Matrix Mul(const Matrix& a, const Matrix& b) {
    Matrix r;
    for (int i = 0; i < 4; ++i)
        for (int k = 0; k < 4; ++k)
            r.m[i][k] = a.m[i][0] * b.m[0][k] + a.m[i][1] * b.m[1][k] + a.m[i][2] * b.m[2][k] + a.m[i][3] * b.m[3][k];
    return r;
}

// Where every joint is when nothing plays. Parents come before their children in the game's files.
inline std::vector<Matrix> RestPose(const FileJoint* joints, int count) {
    std::vector<Matrix> all(static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i) {
        const FileJoint& j = joints[i];
        const float cx = std::cos(j.turn[0]), sx = std::sin(j.turn[0]), cy = std::cos(j.turn[1]), sy = std::sin(j.turn[1]),
                    cz = std::cos(j.turn[2]), sz = std::sin(j.turn[2]);
        const Matrix x {{{1, 0, 0, 0}, {0, cx, sx, 0}, {0, -sx, cx, 0}, {0, 0, 0, 1}}};
        const Matrix y {{{cy, 0, -sy, 0}, {0, 1, 0, 0}, {sy, 0, cy, 0}, {0, 0, 0, 1}}};
        const Matrix z {{{cz, sz, 0, 0}, {-sz, cz, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};
        Matrix own = Mul(Mul(x, y), z);
        for (int r = 0; r < 3; ++r)
            for (int k = 0; k < 3; ++k) own.m[r][k] *= j.scale[r];
        for (int k = 0; k < 3; ++k) own.m[3][k] = j.place[k];
        const int parent = j.Parent();
        all[i] = parent < i ? Mul(own, all[parent]) : own;
    }
    return all;
}

class Retarget {
public:
    bool Set(const BodyMap& map, const FileJoint* sora, int soraCount, const FileJoint* body, int bodyCount) {
        ready_ = false;
        if (soraCount != map.soraJoints || bodyCount != map.bodyJoints) return false;
        for (int i = 0; i < bodyCount; ++i)
            if (body[i].Parent() != 0x3FF && body[i].Parent() >= i) return false;
        map_ = map;
        soraRest_ = RestPose(sora, soraCount);
        rest_ = RestPose(body, bodyCount);
        parent_.resize(static_cast<std::size_t>(bodyCount));
        from_.assign(static_cast<std::size_t>(bodyCount), -1);
        turn_.resize(static_cast<std::size_t>(bodyCount));
        for (int i = 0; i < bodyCount; ++i) parent_[i] = body[i].Parent() == 0x3FF ? -1 : body[i].Parent();
        for (int i = 0; i < map.pairCount; ++i) from_[map.pairs[i].body] = map.pairs[i].sora;
        return ready_ = true;
    }
    bool Ready() const { return ready_; }
    int Count() const { return static_cast<int>(rest_.size()); }
    int SoraCount() const { return map_.soraJoints; }
    int SoraHips() const { return map_.soraHips; }
    bool Tail() const { return map_.tail; }

    // The height he stands at, by his lower foot: for a Sora who isn't in a room (the menu's).
    float Ground(const Matrix* sora) const {
        float ground = -1e9f;
        for (int f : map_.soraFeet) ground = std::fmax(ground, sora[f].m[3][1] + soraRest_[f].m[3][1]);
        return ground;
    }

    // `sora`: his joints as they are now, in the room. `ground`: the height he stands at. The game's y goes down.
    void Apply(const Matrix* sora, float ground, Matrix* out) {
        const float size = map_.tail ? 1.0f : rest_[map_.hips].m[3][1] / soraRest_[map_.soraHips].m[3][1];
        for (int i = 0; i < Count(); ++i) {
            const int p = parent_[i];
            if (from_[i] >= 0) turn_[i] = TurnOf(sora, from_[i]);
            else turn_[i] = p < 0 ? TurnOf(sora, map_.soraHips) : turn_[p];
            if (i >= map_.skirtFirst && i <= map_.skirtLast && from_[i] < 0 && p >= 0 && !IsLeg(i)) Skirt(sora, i);
            out[i] = Mul(rest_[i], turn_[i]);
            if (p < 0) {
                const float* hips = sora[map_.soraHips].m[3];
                out[i].m[3][0] = hips[0];
                out[i].m[3][1] = ground + (hips[1] - ground) * size;
                out[i].m[3][2] = hips[2];
            } else {
                for (int k = 0; k < 3; ++k) {
                    out[i].m[3][k] = out[p].m[3][k];
                    for (int a = 0; a < 3; ++a)
                        out[i].m[3][k] += (rest_[i].m[3][a] - rest_[p].m[3][a]) * turn_[p].m[a][k];
                }
            }
            out[i].m[3][3] = 1;
        }
        if (map_.tail) {
            for (int i = 0; i < Count(); ++i) {
                if (!Below(i, map_.gone[0]) && !Below(i, map_.gone[1])) continue;
                Matrix none {};
                for (int k = 0; k < 4; ++k) none.m[3][k] = out[map_.hips].m[3][k];
                out[i] = none;
            }
            return;
        }
        const float shift = Lowest(out, rest_, map_.feet, ground) - size * Lowest(sora, soraRest_, map_.soraFeet, ground);
        for (int i = 0; i < Count(); ++i) out[i].m[3][1] += shift;
    }

    // Where `sora`'s joint would be turned if it had turned as far from its rest as `body`'s has: how he holds a thing in that hand.
    Matrix HandAs(const Matrix* body, int joint, int soraJoint) const {
        const Matrix now = Plain(body[joint]), rest = Plain(rest_[joint]), his = Plain(soraRest_[soraJoint]);
        Matrix turn {}, r {};
        for (int i = 0; i < 3; ++i)
            for (int k = 0; k < 3; ++k) turn.m[i][k] = rest.m[0][i] * now.m[0][k] + rest.m[1][i] * now.m[1][k] + rest.m[2][i] * now.m[2][k];
        for (int i = 0; i < 3; ++i)
            for (int k = 0; k < 3; ++k) r.m[i][k] = his.m[i][0] * turn.m[0][k] + his.m[i][1] * turn.m[1][k] + his.m[i][2] * turn.m[2][k];
        return r;
    }
    // Out of `from`'s turn into `to`'s: what hangs on a hand that is somewhere else than it was.
    static Matrix Onto(const Matrix& from, const Matrix& to) {
        const Matrix a = Plain(from), b = Plain(to);
        Matrix r {};
        for (int i = 0; i < 3; ++i)
            for (int k = 0; k < 3; ++k) r.m[i][k] = a.m[0][i] * b.m[0][k] + a.m[1][i] * b.m[1][k] + a.m[2][i] * b.m[2][k];
        r.m[3][3] = 1;
        return r;
    }

private:
    // How far this joint of his has turned from his rest, without any scale.
    Matrix TurnOf(const Matrix* sora, int joint) const {
        const Matrix now = Plain(sora[joint]), rest = Plain(soraRest_[joint]);
        Matrix r {};
        for (int i = 0; i < 3; ++i)
            for (int k = 0; k < 3; ++k)
                r.m[i][k] = rest.m[0][i] * now.m[0][k] + rest.m[1][i] * now.m[1][k] + rest.m[2][i] * now.m[2][k];
        r.m[3][3] = 1;
        return r;
    }

    static Matrix Plain(Matrix a) {
        for (int i = 0; i < 3; ++i) {
            const float n = std::sqrt(a.m[i][0] * a.m[i][0] + a.m[i][1] * a.m[i][1] + a.m[i][2] * a.m[i][2]);
            if (n > 1e-6f)
                for (int k = 0; k < 3; ++k) a.m[i][k] /= n;
        }
        return a;
    }

    // Height of the lower foot above where it rests: 0 for someone who stands.
    static float Lowest(const Matrix* now, const std::vector<Matrix>& rest, const int (&feet)[4], float ground) {
        float low = 1e9f;
        for (int f : feet) low = std::fmin(low, ground - now[f].m[3][1] - rest[f].m[3][1]);
        return low;
    }

    bool Below(int joint, int top) const {
        for (int i = joint; i >= 0; i = parent_[i])
            if (i == top) return true;
        return false;
    }

    bool IsLeg(int joint) const {
        for (int i = joint; i >= 0; i = parent_[i])
            for (int k = 0; k < 2; ++k)
                if (from_[i] == map_.soraThighs[k]) return true;
        return false;
    }

    // A panel of the skirt turns part of the way with the thigh next to it: more when the thigh comes towards it.
    void Skirt(const Matrix* sora, int joint) {
        const Matrix hips = TurnOf(sora, map_.soraHips);
        const float x = rest_[joint].m[3][0], z = rest_[joint].m[3][2] - rest_[map_.feet[0]].m[3][2];
        Matrix sum = hips;
        for (int side = 0; side < 2; ++side) {
            const float share = std::fmin(1.0f, std::fmax(0.0f, 0.5f + (side ? x : -x) / 8.0f));
            if (share <= 0) continue;
            const Matrix thigh = TurnOf(sora, map_.soraThighs[side]);
            // the thigh points down (0,-1,0) at rest; how far forward of the hips does it point now?
            float forward = 0;
            for (int k = 0; k < 3; ++k) forward -= thigh.m[1][k] * hips.m[2][k];
            const float towards = std::fmin(1.0f, std::fmax(-1.0f, forward * 1.5f)) * (z > 6 ? 1.0f : z < 0 ? -1.0f : 0.0f);
            const float part = share * (0.45f + 0.4f * towards);
            for (int i = 0; i < 3; ++i)
                for (int k = 0; k < 3; ++k) sum.m[i][k] += part * (thigh.m[i][k] - hips.m[i][k]);
        }
        turn_[joint] = Square(sum);
    }

    // The nearest thing to `a` that only turns.
    static Matrix Square(Matrix a) {
        a = Plain(a);
        const float d = a.m[0][0] * a.m[1][0] + a.m[0][1] * a.m[1][1] + a.m[0][2] * a.m[1][2];
        for (int k = 0; k < 3; ++k) a.m[0][k] -= d * a.m[1][k];
        a = Plain(a);
        for (int k = 0; k < 3; ++k) {
            const int b = (k + 1) % 3, c = (k + 2) % 3;
            a.m[2][k] = a.m[0][b] * a.m[1][c] - a.m[0][c] * a.m[1][b];
        }
        return a;
    }

    BodyMap map_ {};
    std::vector<Matrix> soraRest_, rest_, turn_;
    std::vector<int> parent_, from_;
    bool ready_ = false;
};

}  // namespace kh1coop
