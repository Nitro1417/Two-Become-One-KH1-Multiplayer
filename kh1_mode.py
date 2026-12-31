"""Kingdom Hearts 1 Final Mix: what the launcher does differently from KH2 (dll/src/kh1 is the part in the game).

This file and kh1coop.dll are the launcher's kh1 folder, with a version and updates of their own; the launcher comes with
the KH2 mod. KH1's co-op is one DLL that Panacea loads from <openkh>/mod/kh1/dll. No Mods Manager mod, no Build, no
extracted files.

install(openkh): the DLL in place. True if it changed (a running game has the old one). Also Kairi's drawn face, for who
has downloaded Playable Kairi: that picture is Napstio's and never comes with this mod.
write_game_ini(game_dir, character, name, code, steam): kh1coop.ini next to the game's .exe.
LogWatch: reads the running game's kh1coop_<pid>.log for what to tell the player (steam_watch.py and dll_bridge.py).
"""
import ctypes
import filecmp
import os
import shutil
import tempfile
import uuid
import zipfile

import dll_mode   # (the launcher's)

LAUNCHER_API = 1   # raised when this file needs a newer launcher (KH1_API in launcher_classic.pyw)
HERE = os.path.dirname(os.path.abspath(__file__))
GAME_EXE = "KINGDOM HEARTS FINAL MIX.exe"
DLL = os.path.join(HERE, "kh1coop.dll")
GAME_INI = "kh1coop.ini"
START_MARK = "kh1coop.start"               # PLAY was pressed: the DLL takes it away; without it KH1 is the plain game
LOG_NAME = "kh1coop"                       # kh1coop_<pid>.log, next to the DLL
KAIRI_FACE = "/xa_ex_0010.mdls/-a3290.dds"   # in Playable Kairi (a .kh1pcpatch, which is a zip; Nexus packs it in another)
KAIRI_PAGE = "https://www.nexusmods.com/kingdomheartsfinalmix/mods/107?tab=files"   # (Nexus wants the player's own click there)
CHARACTERS = ("sora", "riku", "kairi")     # Sora hosts, the others join


def role(character):
    return "host" if character == "sora" else "join"


def dll_folder(openkh):
    return os.path.join(openkh, "mod", "kh1", "dll")


def downloads():
    """The player's Downloads folder, wherever they have it."""
    path = ctypes.c_wchar_p()
    folder = (ctypes.c_byte * 16).from_buffer_copy(uuid.UUID("374DE290-123F-4565-9164-39C4925E467B").bytes_le)
    try:
        if ctypes.windll.shell32.SHGetKnownFolderPath(ctypes.byref(folder), 0, None, ctypes.byref(path)) == 0:
            return path.value
    finally:
        ctypes.windll.ole32.CoTaskMemFree(path)
    return os.path.join(os.path.expanduser("~"), "Downloads")


def has_kairi_face(openkh):
    return os.path.exists(os.path.join(dll_folder(openkh), "kairi.dds"))


_no_face = {}   # downloads without her face, as they were: not unpacked again while the launcher waits for the right one


def _face_in(path):
    with zipfile.ZipFile(path) as z:
        for entry in z.infolist():
            if entry.filename.lower().endswith(KAIRI_FACE) and entry.file_size < 64 << 20:
                return z.read(entry)
        for entry in z.infolist():
            if entry.filename.lower().endswith(".kh1pcpatch"):
                with tempfile.TemporaryDirectory() as tmp:
                    inner = os.path.join(tmp, "patch.zip")
                    with z.open(entry) as src, open(inner, "wb") as out:
                        shutil.copyfileobj(src, out, 1 << 20)
                    return _face_in(inner)
    return b""


def take_kairi_face(openkh, folders=None):
    """kairi.dds beside the DLL, out of the player's own download of Playable Kairi. One that is there stays. True if taken."""
    target = os.path.join(dll_folder(openkh), "kairi.dds")
    if has_kairi_face(openkh):
        return False
    os.makedirs(os.path.dirname(target), exist_ok=True)
    for folder in folders or (downloads(), HERE):
        try:
            names = [n for n in os.listdir(folder) if "kairi" in n.lower() and n.lower().endswith((".zip", ".kh1pcpatch"))]
        except OSError:
            continue
        for name in names:
            path = os.path.join(folder, name)
            try:
                now = os.stat(path)
                now = (now.st_size, now.st_mtime_ns)
                if _no_face.get(path) == now:
                    continue
                face = _face_in(path)
                if face[:4] != b"DDS ":
                    _no_face[path] = now
                    continue
                with open(target + ".part", "wb") as f:
                    f.write(face)
                os.replace(target + ".part", target)
                return True
            except (OSError, zipfile.BadZipFile, RuntimeError, NotImplementedError, EOFError, zipfile.zlib.error):
                continue   # half downloaded, or something else: her face from Chain of Memories does
    return False


def install(openkh):
    if not os.path.exists(DLL):
        raise RuntimeError("The KH1 co-op files are missing: press INSTALL")
    target = os.path.join(dll_folder(openkh), "kh1coop.dll")
    os.makedirs(os.path.dirname(target), exist_ok=True)
    take_kairi_face(openkh)
    if os.path.exists(target) and filecmp.cmp(DLL, target, shallow=False):
        return False
    shutil.copy2(DLL, target)
    return True


def write_game_ini(game_dir, character, name="", code="", steam=False, solo=False, local_port=27711):
    """True if it changed: the game reads it only when it starts."""
    joining = role(character) == "join"
    with open(os.path.join(game_dir, START_MARK), "w") as f:
        f.write("PLAY")
    lines = ["[kh1coop]", "START=launcher", "PEER=" + ("steam" if steam else "local"), "ROLE=" + ("friend" if joining else "host"),
             "CHARACTER=" + character, "NAME=" + dll_mode.display_name(name)]
    if solo:   # nobody else: a copy of the player follows them
        lines.append("SOLO_TEST=1")
    elif not steam:
        lines.append("JOIN_CODE=" + dll_mode.join_code(code))
        if joining:
            lines.append(f"LOCAL_IP=127.0.0.1:{local_port}")
    return dll_mode.write_ini(game_dir, lines, GAME_INI)


# What the launcher shows for a log line: as steam_watch.EVENTS
READY_JOIN = "Load your save, then right-click your friend in Steam and pick Join Game"
EVENTS = [
    ("SOLO_TEST", "ok", "Solo test: load your save and walk around, a copy of you follows",
     "Solo test: load your save and walk around, a copy of you follows"),
    ("steam link: ready as", "warn", "Steam is ready: load your save", READY_JOIN),
    ("steam link: joinable", "warn", "Load your save. Your friend can now pick Join Game on you in Steam", None),
    ("steam link: Join Game: connecting", "warn", None, "Joining your friend: load your save"),
    ("link: game connected", "ok", "Connected: be in the same room to see each other",
     "Connected: be in the same room to see each other"),
    ("link: connection lost", "warn", "Your friend's connection was lost: waiting for them",
     "Connection lost: waiting for the host"),
    ("link: the other game has another version", "err", "Your co-op versions differ: both update the launcher",
     "Your co-op versions differ: both update the launcher"),
    ("can't be used (error", "err", "Another copy of KH1 is running: close it, then press Play",
     "Another copy of KH1 is running: close it, then press Play"),
    ("not on your Steam friends list", "err", "Someone who isn't on your Steam friends list tried to join", None),
    ("steam link: the Steam connection to", "warn", "The Steam connection dropped: waiting for it",
     "The Steam connection dropped: waiting for it"),
    ("Steam connection OFF", "err", "Steam's connection doesn't work with this game version: use a lobby code",
     "Steam's connection doesn't work with this game version: use a lobby code"),
    ("Steam still not ready", "err", "Steam isn't answering: is it open and online?",
     "Steam isn't answering: is it open and online?"),
    ("co-op is OFF", "err", "This KH1 version isn't supported: co-op is off", "This KH1 version isn't supported: co-op is off"),
    ("co-op saves: can't be used", "err", "The co-op saves can't be opened, so nothing can be saved: use Copy logs",
     "The co-op saves can't be opened, so nothing can be saved: use Copy logs"),
    ("can't be shown", "err", "Your friend can't be shown in this game: use Copy logs",
     "Your friend can't be shown in this game: use Copy logs"),
]
