// Where the other player's character stands in a story scene: beside Sora, doing what he does (KH2: cutscene_twin). Chosen when a
// shot puts Sora somewhere, and kept until the next: he turns and walks, and the twin goes along without swinging around him.
#pragma once

#include <cmath>

namespace kh1coop {

class TwinPlace {
public:
    static constexpr float kBeside = 90.0f;   // as in the KH2 mod
    static constexpr float kJump = 100.0f;    // in one frame: a new shot, nobody runs that fast
    static constexpr float kRoom = 70.0f;     // from anybody else
    float dx = 0, dz = 0;

    void Reset() { have_ = false; }
    // Once a frame. others: x, z of whoever else is seen there.
    void Frame(float x, float z, float yaw, const float (*others)[2], int n) {
        const bool jump = !have_ || std::hypot(x - x_, z - z_) > kJump;
        x_ = x, z_ = z, have_ = true;
        if (!jump) return;
        // To the side, else half behind him: never in front, where he is looking and what the picture is about.
        constexpr float kPi = 3.14159265f, kTurns[] = {kPi / 2, -kPi / 2, kPi * 0.75f, -kPi * 0.75f, kPi};
        float best = -1;
        for (const float turn : kTurns) {
            const float tx = kBeside * std::sin(yaw + turn), tz = kBeside * std::cos(yaw + turn);
            float room = 1e9f;
            for (int i = 0; i < n; ++i) room = std::fmin(room, std::hypot(x + tx - others[i][0], z + tz - others[i][1]));
            if (room <= best) continue;
            best = room, dx = tx, dz = tz;
            if (room >= kRoom) return;
        }
    }

private:
    bool have_ = false;
    float x_ = 0, z_ = 0;
};

}  // namespace kh1coop
