"""python tools/re/kh1pose.py <dump from kh1_harness, KH1_DUMP=file> <out.png> [frames...]
Draws what the harness queued for drawing: Sora as the game moved him (grey, left) and the body that was drawn (right),
each from the front and the side. Needs numpy, Pillow and the player's own game files (kh1pkg.py)."""
import struct, sys
import numpy as np
from PIL import Image, ImageDraw
import kh1skel as k

BODIES = {221: "xa_ex_1020.mdls", 227: "xa_ex_1010.mdls", 293: "xa_ex_0010.mdls"}


def frames(path):
    d = open(path, "rb").read(); o = 0
    while o + 32 <= len(d):
        n, wide, sn, motion = struct.unpack_from("<4i", d, o); at = struct.unpack_from("<4f", d, o + 16); o += 32
        a = np.frombuffer(d, "<f4", n * 16 << wide, o).reshape(-1, 4, 4)[::1 + wide]; o += n * 64 << wide
        b = np.frombuffer(d, "<f4", sn * 16, o).reshape(-1, 4, 4); o += sn * 64
        yield motion, at, n, a, sn, b


def triangles(name):
    A = k.asset(name); J = k.joints(A[""]); V, _, T = k.mesh(A["-c0.cvbl"], J, faces=True, local=True)
    return V, np.array(T)


def main():
    fs = list(frames(sys.argv[1])); pick = [int(x) for x in sys.argv[3:]] or list(range(10, len(fs), max(1, len(fs) // 8)))[:8]
    models = {}; W, H = 230, 300
    im = Image.new("RGB", (W * 4 * 2, H * ((len(pick) + 1) // 2)), "white"); D = ImageDraw.Draw(im)
    for c, f in enumerate(pick):
        motion, at, n, a, sn, b = fs[f]
        for h, (cnt, mats) in enumerate(((sn, b), (n, a))):
            if cnt not in models: models[cnt] = triangles(BODIES[cnt])
            V, T = models[cnt]
            P = np.array([sum((np.array([*p, 1.0]) @ mats[j])[:3] * w for p, j, w in v) for v in V]) - np.array(at[:3])
            yaw = np.arctan2(mats[2][2][0], mats[2][2][2]); s, co = np.sin(yaw), np.cos(yaw)
            q = np.stack([P[:, 0] * co - P[:, 2] * s, P[:, 1], P[:, 0] * s + P[:, 2] * co], 1)
            for view in range(2):
                x = q[:, 0] if view == 0 else q[:, 2]; z = q[:, 2] if view == 0 else -q[:, 0]
                ox, oy = (c % 2 * 4 + h * 2 + view) * W + W // 2, c // 2 * H + H - 60
                for t in sorted(T.tolist(), key=lambda t: z[t].sum()):
                    e1, e2 = P[t[1]] - P[t[0]], P[t[2]] - P[t[0]]; nn = np.cross(e1, e2); ln = np.linalg.norm(nn)
                    g = int(90 + 140 * abs(nn[1] * .5 + (nn[2] if view == 0 else nn[0]) * .8) / (ln + 1e-6)); g = min(g, 255)
                    D.polygon([(ox + x[i] * 1.35, oy + P[i, 1] * 1.35) for i in t], fill=(g, g, g) if h == 0 else (g, g * 3 // 4, g * 4 // 5))
                D.line([(ox - W // 2, oy), (ox + W // 2, oy)], fill="red")
        D.text((c % 2 * 4 * W + 6, c // 2 * H + 4), f"frame {f} motion {motion & 0xffff:#x}", fill="blue")
    im.save(sys.argv[2])


main()
