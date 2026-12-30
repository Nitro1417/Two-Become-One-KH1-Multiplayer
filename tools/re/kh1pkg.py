"""Read files out of KH1's packages (Image/dt/kh1_*.hed/.pkg). Only ever reads the game's folder.

    python tools/re/kh1pkg.py names <file with names>            which packages hold them
    python tools/re/kh1pkg.py get <name> <out>                   write one file's original (non-HD) data
    python tools/re/kh1pkg.py records <text>                     placement records in every room whose name holds <text>

The package layout is the one OpenKH documents (Apache-2.0): OpenKh.Egs Hed / EgsHdAsset / EgsEncryption.
"""
import hashlib
import re
import struct
import sys
import zlib
from pathlib import Path

GAME = Path(r"C:\Program Files (x86)\Steam\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-")
WORLDS = "di dc tw aw tz pi al lm nm he pc pp ew xa po pn dh tt".split()   # letters the game uses in file names

# AES S-box, except that OpenKH's table ends in 0x00 (as the packages need)
_SBOX = bytes.fromhex(
    "7e8897550b06f108ebbb141cd87aec4134b2a346ef6bfee1cf53a50512d28e524a80e981b0f0b49cff0f1513da734e77"
    "bed730e5f65a113767bc836f2776d0cd690d2e514290b8b64cadce5b1a1ff5af01f85e3a6e688be89fc9d9269229c833"
    "983254d4442566ac5f9921e48f1dc2d5a462f90261de59e7079afa2f953f86d378a775edd62d6487bdc7c1aaf28c17cb"
    "318ac3cc04ee6aab5c2270ca9e716d85455db9a9a61047fb827d847bc6e238fc2b0e209dc5f339a8a06558437ce33618"
    "724979aed17440c4914f2463bfba239650b357df1e03487f354d3ee6a1dd093c3d3b568d932a9b4b0c28b1e0608919db"
    "2cf76cb51b94c0dceab70af416fda200")


def _key(seed):
    k = bytearray(0xB0)
    for i, b in enumerate(seed):
        k[i] = b or i
    rc = [1, 2, 4, 8, 16, 32, 64, 128, 0x1B, 0x36]
    for i in range(40):
        f = bytes(k[12 + i * 4:16 + i * 4])
        if i % 4 == 0:
            f = bytes((_SBOX[f[1]] ^ rc[i // 4], _SBOX[f[2]], _SBOX[f[3]], _SBOX[f[0]]))
        for j in range(4):
            k[16 + i * 4 + j] = k[i * 4 + j] ^ f[j]
    return bytes(k)


def _decrypt(data, seed):
    k = _key(seed)
    pad = bytes(16)
    for i in range(11):
        pad = bytes(a ^ b for a, b in zip(pad, k[16 * i:16 * i + 16]))
    d = bytearray(data)
    for i in range(min(len(d), 0x100)):
        d[i] ^= pad[i % 16]
    return bytes(d)


class Packages:
    def __init__(self, game=GAME):
        self.files = {}
        for hed in sorted((game / "Image" / "dt").glob("kh1_*.hed")):
            raw = hed.read_bytes()
            for o in range(0, len(raw) - 0x1F, 0x20):
                off, dlen, alen = struct.unpack_from("<qii", raw, o + 16)
                self.files[raw[o:o + 16]] = (hed.with_suffix(".pkg"), off, dlen, alen)

    def where(self, name):
        return self.files.get(hashlib.md5(name.encode()).digest())

    def get(self, name):
        w = self.where(name)
        if not w:
            return None
        with open(w[0], "rb") as f:
            f.seek(w[1])
            seed = f.read(16)
            size, assets, packed, _ = struct.unpack("<iiii", seed)
            f.seek(assets * 0x30, 1)
            data = f.read(packed if packed >= 0 else size)
        if packed > -2:
            data = _decrypt(data, seed)
        return zlib.decompress(data) if packed > -1 else data


def rooms(p):
    for w in WORLDS:
        for r in range(1, 64):
            name = "%s%02d.ard" % (w, r)
            data = p.get(name)
            if data:
                yield name, data


def main():
    cmd, *a = sys.argv[1:]
    p = Packages()
    if cmd == "names":
        for n in Path(a[0]).read_text().split():
            w = p.where(n)
            print(n, w and (w[0].name, w[2]))
    elif cmd == "get":
        Path(a[1]).write_bytes(p.get(a[0]))
    elif cmd == "records":
        # a placement record is 0x78 bytes: id at +0 (category 3 = character), upper-case name at +0x68
        for name, d in rooms(p):
            for m in re.finditer(re.escape(a[0].upper().encode()), d):
                o = m.start() - 0x68
                if o >= 0 and o + 0x78 <= len(d) and d[o + 2] in (3, 7) and d[o + 3] == 0:
                    print(name, "%06x" % o, d[o:o + 0x78].hex())


if __name__ == "__main__":
    main()
