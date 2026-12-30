"""Static reverse-engineering helpers for KH1FM PC (Steam 1.0.0.2), like kh2re.py but with one index of every
RIP-relative reference and call in the exe (built once, ~1 min, kept in tools/re/kh1_index.pickle, not in git).

    python kh1re.py xref 0x2537E48 [0x2537E50]   code that reads / writes / points at this RVA (range)
    python kh1re.py callers 0x1234               calls and jumps to this function
    python kh1re.py dis 0x1234 [count]           disassemble at an RVA (names of known globals filled in)
    python kh1re.py fn 0x1234                    disassemble the whole function an RVA is in
    python kh1re.py str "text"                   find an ASCII string, print its RVA(s)
"""
import collections
import os
import pickle
import sys

import capstone

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import kh2re  # noqa: E402  (the PE loader is the same)

EXE = (r"C:\Program Files (x86)\Steam\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-"
       r"\KINGDOM HEARTS FINAL MIX.exe")
INDEX = os.path.join(HERE, "kh1_index.pickle")
# Denhonator's KHPCSpeedrunTools (Unlicense), 1FMMods SteamGlobal_1_0_0_2.lua: the ones that matter here
NAMES = {0x2537E48: "soraPointer", 0x2D37288: "donaldPointer", 0x2D37290: "goofyPointer", 0x233FE8C: "room",
         0x233FE94: "world", 0x2D5CC4C: "soraHP", 0x22EC0AC: "warpTrigger", 0x233FBC0: "warpType1",
         0x22EC0B0: "warpType2", 0x233FEB8: "worldWarp", 0x233FEBC: "roomWarp", 0x23407B4: "inputAddress",
         0x4DC718: "blackFade", 0x23AB2D0: "inCutscene", 0x2867364: "stateFlag", 0x281249C: "soraHUD",
         0x2DFFF60: "continue", 0x23404E8: "title", 0x232DFA4: "saveOpenAddress", 0x2382C60: "ardOff"}


def build(im):
    text = im.text
    refs, calls = collections.defaultdict(list), collections.defaultdict(list)
    cs = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
    cs.detail = True
    for lo, hi in im.funcs:
        if not text[1] <= lo < text[1] + text[2]:
            continue
        for i in cs.disasm(bytes(im.mem[lo:hi]), lo):
            for op in i.operands:
                if op.type == capstone.x86.X86_OP_MEM and op.mem.base == capstone.x86.X86_REG_RIP:
                    refs[i.address + i.size + op.mem.disp].append((i.address, f"{i.mnemonic} {i.op_str}"))
                elif op.type == capstone.x86.X86_OP_MEM and 0x4D5000 <= op.mem.disp < 0x2F14000:   # [base+reg+rva]
                    refs[op.mem.disp].append((i.address, f"{i.mnemonic} {i.op_str}  (indexed)"))
                elif op.type == capstone.x86.X86_OP_IMM and i.mnemonic in ("call", "jmp"):
                    if i.mnemonic == "call" or not lo <= op.imm < hi:
                        calls[op.imm].append(i.address)
    return dict(refs), dict(calls)


def load():
    im = kh2re.Image(EXE)
    try:
        with open(INDEX, "rb") as f:
            return im, *pickle.load(f)
    except OSError:
        data = build(im)
        with open(INDEX, "wb") as f:
            pickle.dump(data, f)
        return im, *data


def show(im, lo, count=None, hi=None):
    n = 0
    for i in im.cs.disasm(bytes(im.mem[lo:hi or lo + 16 * count]), lo):
        note = ""
        for op in i.operands:
            if op.type == capstone.x86.X86_OP_MEM and op.mem.base == capstone.x86.X86_REG_RIP:
                a = i.address + i.size + op.mem.disp
                note = f"   ; {a:#x} {NAMES.get(a, '')}"
                if im.section(a) == ".rdata":
                    raw = bytes(im.mem[a:a + 40]).split(b"\0")[0]
                    if len(raw) > 3 and all(32 <= c < 127 for c in raw):
                        note += f'"{raw.decode()}"'
                    else:
                        import struct
                        note += f" ={struct.unpack_from('<f', im.mem, a)[0]:g}f"
        print(f"{i.address:#9x}  {i.mnemonic:8} {i.op_str}{note}")
        n += 1
        if count and n >= count:
            break


def main():
    im, refs, calls = load()
    what, arg = sys.argv[1], sys.argv[2]
    if what == "str":
        t, at = arg.encode(), -1
        while (at := im.mem.find(t, at + 1)) >= 0:
            print(hex(at), bytes(im.mem[at:at + 60]).split(b"\0")[0])
        return
    a = int(arg, 0)
    if what == "xref":
        hi = int(sys.argv[3], 0) if len(sys.argv) > 3 else a + 1
        for t in sorted(k for k in refs if a <= k < hi):
            for at, text in refs[t]:
                f = im.func_of(at)
                print(f"{t:#x} {NAMES.get(t, ''):14} {at:#x} in fn {f[0] if f else 0:#x}  {text}")
    elif what == "callers":
        for at in calls.get(a, []):
            f = im.func_of(at)
            print(f"{at:#x} in fn {f[0] if f else 0:#x}")
    elif what == "dis":
        show(im, a, int(sys.argv[3]) if len(sys.argv) > 3 else 40)
    elif what == "fn":
        f = im.func_of(a)
        if not f:
            return show(im, a, 60)
        print(f"fn {f[0]:#x}-{f[1]:#x} callers: {[hex(c) for c in calls.get(f[0], [])][:20]}")
        show(im, f[0], hi=f[1])


if __name__ == "__main__":
    main()
