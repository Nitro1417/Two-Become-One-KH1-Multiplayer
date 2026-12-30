"""Kingdom Hearts 1 Final Mix: what the launcher does differently from KH2 (dll/src/kh1 is the part in the game).

This file and kh1coop.dll are the launcher's kh1 folder, with a version and updates of their own; the launcher comes with
the KH2 mod. KH1's co-op is one DLL that Panacea loads from <openkh>/mod/kh1/dll. No Mods Manager mod, no Build, no
extracted files.

install(openkh): the DLL in place. True if it changed (a running game has the old one).
write_game_ini(game_dir, character, name, code, steam): kh1coop.ini next to the game's .exe.
LogWatch: reads the running game's kh1coop_<pid>.log for what to tell the player (steam_watch.py and dll_bridge.py).
"""
import filecmp
import os
import shutil

import dll_mode   # (the launcher's)

LAUNCHER_API = 1   # raised when this file needs a newer launcher (KH1_API in launcher_classic.pyw)
HERE = os.path.dirname(os.path.abspath(__file__))
GAME_EXE = "KINGDOM HEARTS FINAL MIX.exe"
DLL = os.path.join(HERE, "kh1coop.dll")
GAME_INI = "kh1coop.ini"
START_MARK = "kh1coop.start"               # PLAY was pressed: the DLL takes it away; without it KH1 is the plain game
LOG_NAME = "kh1coop"                       # kh1coop_<pid>.log, next to the DLL
CHARACTERS = ("sora", "riku", "kairi")     # Sora hosts, the others join


def role(character):
    return "host" if character == "sora" else "join"


def dll_folder(openkh):
    return os.path.join(openkh, "mod", "kh1", "dll")


def install(openkh):
    if not os.path.exists(DLL):
        raise RuntimeError("The KH1 co-op files are missing: press INSTALL")
    target = os.path.join(dll_folder(openkh), "kh1coop.dll")
    if os.path.exists(target) and filecmp.cmp(DLL, target, shallow=False):
        return False
    os.makedirs(os.path.dirname(target), exist_ok=True)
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
