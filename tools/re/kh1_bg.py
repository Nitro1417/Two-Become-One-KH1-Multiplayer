"""Play tests KH1 without touching the user's windows, keyboard, mouse or controller (dll/src/kh1/kh1_background.cpp).
Never use a screen-control tool for this: it hides the user's other windows.

    python kh1_bg.py start                 starts KH1 behind everything, muted, low priority
    python kh1_bg.py do "A .15; wait 2; up+B 1; shot name"   pad: A B X LB RB LT RT start back up down left right
                                           (d-pad), W S Q E (left stick), J L I K (right stick), and a time in seconds;
                                           ~1.5 = hold it while the next steps run
    python kh1_bg.py shot name             photographs the game's window to <out>/name.png
    python kh1_bg.py log [n]               last lines of this game's log
    python kh1_bg.py stop                  closes the KH1 this script started, and only that one

Two copies against each other: give the second its own KH1_BG_OUT, KH1_BG_PORT and KH1COOP_INI, and in KH1_BG_WITH the
first one's KH1_BG_OUT, so that it doesn't count as somebody's open game.
"""
import ctypes, json, os, socket, struct, subprocess, sys, threading, time
from ctypes import wintypes as wt

GAME = r"C:\Program Files (x86)\Steam\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-"
EXE = "KINGDOM HEARTS FINAL MIX.exe"
with open(os.path.join(GAME, "panacea_settings.txt"), encoding="utf-8") as f:   # (mod_path=<openkh>\\mod)
    LOGS = os.path.join(next(l.split("=", 1)[1].strip() for l in f if l.startswith("mod_path=")), "kh1", "dll")
OUT = os.environ.get("KH1_BG_OUT", os.path.join(os.environ["TEMP"], "kh1_bg"))
STATE = os.path.join(OUT, "state.json")
PORT = int(os.environ.get("KH1_BG_PORT", "27901"))
BITS = {"up": 1, "down": 2, "left": 4, "right": 8, "start": 0x10, "back": 0x20, "LS": 0x40, "RS": 0x80,
        "F6": 0x800, "LB": 0x100, "RB": 0x200, "A": 0x1000, "B": 0x2000, "X": 0x4000}  # no Y: it saves on a save point and deletes files on Load
STICK = {"W": (1, 1), "S": (1, -1), "Q": (0, -1), "E": (0, 1), "I": (3, 1), "K": (3, -1), "J": (2, -1), "L": (2, 1)}
u32, g32 = ctypes.WinDLL("user32"), ctypes.WinDLL("gdi32")
for f, r, a in ((u32.GetDC, wt.HDC, [wt.HWND]), (g32.CreateCompatibleDC, wt.HDC, [wt.HDC]),
                (g32.CreateCompatibleBitmap, wt.HBITMAP, [wt.HDC, ctypes.c_int, ctypes.c_int]),
                (g32.SelectObject, wt.HGDIOBJ, [wt.HDC, wt.HGDIOBJ]), (u32.PrintWindow, wt.BOOL, [wt.HWND, wt.HDC, wt.UINT]),
                (g32.GetDIBits, ctypes.c_int, [wt.HDC, wt.HBITMAP, wt.UINT, wt.UINT, ctypes.c_void_p, ctypes.c_void_p, wt.UINT]),
                (g32.DeleteObject, wt.BOOL, [wt.HGDIOBJ]), (g32.DeleteDC, wt.BOOL, [wt.HDC]),
                (u32.ReleaseDC, ctypes.c_int, [wt.HWND, wt.HDC]), (u32.GetWindow, wt.HWND, [wt.HWND, wt.UINT]),
                (u32.GetForegroundWindow, wt.HWND, [])):
    f.restype, f.argtypes = r, a


def running():
    out = subprocess.run(["tasklist", "/fo", "csv", "/nh"], capture_output=True, text=True).stdout
    return {int(l.split('","')[1]): l.split('","')[0].strip('"') for l in out.splitlines() if '","' in l}


def mine():
    s = json.load(open(STATE)) if os.path.exists(STATE) else {}
    return s.get("pid") if running().get(s.get("pid")) == EXE else None


def window(pid):
    found = []

    @ctypes.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)
    def each(h, _):
        p = wt.DWORD()
        u32.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == pid and u32.IsWindowVisible(h) and not u32.GetWindow(h, 4):
            found.append(h)
        return True
    u32.EnumWindows(each, 0)
    return found[0] if found else None


def shot(name):
    from PIL import Image
    h = window(mine())
    r = wt.RECT()
    u32.GetClientRect(h, ctypes.byref(r))
    w, t = r.right, r.bottom
    screen = u32.GetDC(None)
    dc, bmp = g32.CreateCompatibleDC(screen), g32.CreateCompatibleBitmap(screen, w, t)
    g32.SelectObject(dc, bmp)
    u32.PrintWindow(h, dc, 3)  # client area, with what the graphics card drew
    head = struct.pack("<IiiHHIIiiII", 40, w, -t, 1, 32, 0, 0, 0, 0, 0, 0)
    buf = ctypes.create_string_buffer(w * t * 4)
    g32.GetDIBits(dc, bmp, 0, t, buf, ctypes.create_string_buffer(head, 40), 0)
    g32.DeleteObject(bmp), g32.DeleteDC(dc), u32.ReleaseDC(None, screen)
    path = os.path.join(OUT, name + ".png")
    img = Image.frombuffer("RGB", (w, t), buf, "raw", "BGRX")
    img.resize((1280, 1280 * t // w)).save(path)
    print(path, f"{w}x{t}")


def press(keys, seconds):
    buttons, sticks, lt, rt = 0, [0, 0, 0, 0], 0, 0
    for k in keys.split("+"):
        if k in BITS: buttons |= BITS[k]
        elif k == "LT": lt = 255
        elif k == "RT": rt = 255
        elif k in STICK: sticks[STICK[k][0]] = STICK[k][1] * 32767
        else: raise SystemExit("no such button: " + k)
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    end = time.time() + seconds
    while time.time() < end:
        s.sendto(b"KH1V" + struct.pack("<HBB4h", buttons, lt, rt, *sticks), ("127.0.0.1", PORT))
        time.sleep(0.016)
    s.sendto(b"KH1V" + struct.pack("<HBB4h", 0, 0, 0, 0, 0, 0, 0), ("127.0.0.1", PORT))


def main(a):
    os.makedirs(OUT, exist_ok=True)
    if a[0] == "start":
        first = os.path.join(os.environ.get("KH1_BG_WITH", ""), "state.json")
        ours = json.load(open(first))["pid"] if os.path.exists(first) else None
        # KH1_BG_BESIDE_KH2=1: the user said yes to KH1 tests while they play KH2 (2026-12-31), and beside Re:Chain of Memories (2027-01-02). Any other open game still stops it.
        beside = ("KINGDOM HEARTS II FINAL MIX.exe", "KINGDOM HEARTS Re_Chain of Memories.exe") if os.environ.get("KH1_BG_BESIDE_KH2") == "1" else ()
        busy = [n for p, n in running().items() if p != ours and n not in beside and (n.upper().startswith("KINGDOM HEARTS") or n == "RocketLeague.exe")]
        if busy:
            raise SystemExit("not starting, already open: " + ", ".join(busy))
        before = u32.GetForegroundWindow()
        si = subprocess.STARTUPINFO(dwFlags=subprocess.STARTF_USESHOWWINDOW, wShowWindow=4)  # shown, not activated
        p = subprocess.Popen([os.path.join(GAME, EXE)], cwd=GAME, startupinfo=si, env={**os.environ, "KH1COOP_VPAD": str(PORT)},
                             creationflags=subprocess.BELOW_NORMAL_PRIORITY_CLASS | subprocess.DETACHED_PROCESS)
        json.dump({"pid": p.pid}, open(STATE, "w"))
        took = 0
        for _ in range(200):  # 20 s: does it ever take the front?
            time.sleep(0.1)
            f = wt.DWORD()
            u32.GetWindowThreadProcessId(u32.GetForegroundWindow(), ctypes.byref(f))
            took += f.value == p.pid
        print("pid", p.pid, "alive" if mine() else "CLOSED", "| times seen in front:", took, "| same front window:", u32.GetForegroundWindow() == before)
        subprocess.run(["pwsh", "-NoProfile", "-File", os.path.join(os.path.dirname(os.path.abspath(__file__)), "mute.ps1"), str(p.pid)])
        return
    pid = mine()
    if not pid:
        raise SystemExit("the test game isn't running")
    if a[0] == "stop":
        subprocess.run(["taskkill", "/PID", str(pid), "/F"])
    elif a[0] == "shot":
        shot(a[1])
    elif a[0] == "log":
        print("".join(open(os.path.join(LOGS, f"kh1coop_{pid}.log"), errors="replace").readlines()[-int(a[1]) if len(a) > 1 else -30:]))
    elif a[0] == "do":
        for step in filter(None, (s.strip() for s in a[1].split(";"))):
            what, arg = step.split()
            if what == "wait": time.sleep(float(arg))
            elif what == "shot": shot(arg)
            elif arg[0] == "~": threading.Thread(target=press, args=(what, float(arg[1:]))).start()
            else: press(what, float(arg))


main(sys.argv[1:] or ["log"])
