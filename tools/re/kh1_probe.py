# python kh1_probe.py <seconds> <out>: Sora and the partner (read only) about 60x a second, then how well he follows.
import os, sys, time, struct, math
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
from memory import GameMemory
m = GameMemory("KINGDOM HEARTS FINAL MIX.exe"); b = m.base
A, S, N = 0x2D372A0, 0x4B0, 96
OUR = int(sys.argv[3], 16) if len(sys.argv) > 3 else 0x27FF0
u = lambda a: struct.unpack("<I", m.read(a, 4))[0]
def actor(a):
    d = m.read(a, S)
    return dict(id=struct.unpack_from("<I", d, 4)[0], pos=struct.unpack_from("<3f", d, 0x10), draw=struct.unpack_from("<3f", d, 0x50),
                mot=struct.unpack_from("<I", d, 0x164)[0] & 0xFFFF, t=struct.unpack_from("<f", d, 0x16C)[0], st=struct.unpack_from("<I", d, 0x374)[0])
rows, end, t0 = [], time.time() + float(sys.argv[1]), time.time()
while time.time() < end:
    sp = struct.unpack("<Q", m.read(b + 0x2D37280, 8))[0]
    s = actor(sp) if sp else 0x27FF0
    p = None
    tab = m.read(b + A, S * N)
    for i in range(N):
        if struct.unpack_from("<I", tab, i * S + 4)[0] == OUR and struct.unpack_from("<I", tab, i * S + 0x374)[0] & 3 == 1:
            p = actor(b + A + i * S)
    rows.append((time.time() - t0, u(b + 0x233FE84), u(b + 0x233FE8C), u(b + 0x232DFA0), u(b + 0x23AB2D0), s, p))
    time.sleep(0.012)
with open(sys.argv[2], "w") as f:
    for t, w, r, me, sc, s, p in rows:
        f.write(f"{t:.3f} w{w} r{r} menu{me} scene{sc:x} " + " | ".join("-" if not a else "%.0f %.0f %.0f m%x t%.1f" % (*a["pos"], a["mot"], a["t"]) for a in (s, p)) + "\n")
both = [(t, s, p) for t, *_, s, p in rows if s and p]
print(len(rows), "samples,", len(both), "with both; menu", {r[3] for r in rows}, "rooms", {(r[1], r[2]) for r in rows})
if both:
    best = None
    for lag in [x / 20 for x in range(16, 44)]:
        errs = []; j = 0
        for t, s, p in both:
            while j + 1 < len(both) and both[j + 1][0] <= t - lag: j += 1
            if both[0][0] <= t - lag: errs.append(math.dist((both[j][1]["pos"][0] + 120, *both[j][1]["pos"][1:]), p["pos"]))
        if errs and (best is None or sum(errs) / len(errs) < best[1]): best = (lag, sum(errs) / len(errs), sorted(errs)[int(len(errs) * .99)])
    if best: print("follows %.2f s behind, off by %.1f on average, 99%% under %.1f" % best)
    mv = lambda k: max(math.dist(a[k]["pos"], c[k]["pos"]) for a, c in zip(both, both[1:]))
    print("largest step between samples: Sora %.1f, partner %.1f" % (mv(1), mv(2)))
    print("motions Sora", sorted({hex(x[1]["mot"]) for x in both}), "partner", sorted({hex(x[2]["mot"]) for x in both}))
