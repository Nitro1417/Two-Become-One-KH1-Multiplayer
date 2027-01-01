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


def downloads(guid="374DE290-123F-4565-9164-39C4925E467B", name="Downloads"):
    """The player's Downloads folder, wherever they have it."""
    path = ctypes.c_wchar_p()
    folder = (ctypes.c_byte * 16).from_buffer_copy(uuid.UUID(guid).bytes_le)
    try:
        if ctypes.windll.shell32.SHGetKnownFolderPath(ctypes.byref(folder), 0, None, ctypes.byref(path)) == 0:
            return path.value
    finally:
        ctypes.windll.ole32.CoTaskMemFree(path)
    return os.path.join(os.path.expanduser("~"), name)


def desktop():
    return downloads("B4BFCC3A-DB2C-424C-B029-7FE99A87C641", "Desktop")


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
    for folder in folders or (downloads(), desktop(), HERE):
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


# --- the other mods for KH1 -------------------------------------------------------------------------------------------
# What its maker has on GitHub is fetched from there by itself, always the exact file we know (by its SHA-256).
CAMERA = "KH2_Tracking_Camera.lua"
FACE_URL = ("https://raw.githubusercontent.com/Napstio/KH1KairiMod-KairiKH1/b0babc8e91fb79473bf6dd004e953f9ae1b02a17/"
            "remastered/xa_ex_0010.mdls/-a3290.dds")
FACE_SHA = "2b92faf7f73a871ffcc6ca19279552f9acfc2ab7772dd17d95b63d555eb96177"
CAMERA_URL = ("https://raw.githubusercontent.com/Camochase/KH2-Style-Camera/6b63f72eb3fed1ce3ef9c956dd182c16ce339792/" + CAMERA)
CAMERA_SHA = "c791cf67eb75e173a84448b736bf6d26e30cfa68fe991c39fc62f9beb3a694c2"
LUA_URL = "https://github.com/Sirius902/LuaBackend/releases/download/v1.9.1-hook/DBGHELP.zip"   # runs the camera's script
LUA_SHA = "61889ff6f7af080d9f65db8c5ded8e3521311999aaa23e2b62d9cf172d818fd0"
# The others are on Nexus only, which wants the player's own click. With their makers' permission we host the same files (HOSTED), so they
# come by themselves too; the player's own download is taken first, and the page is still there if GitHub can't be reached.
# Each: key, name, why, page. `has` and `take` below go by the key.
NEXUS = [
    ("critical", "Critical mode", "By Re:Form. Needed if the host plays on Critical; both of you should have it.",
     "https://www.nexusmods.com/kingdomheartsfinalmix/mods/346?tab=files"),
    ("hd", "HD textures", "By TieuLink. Only for looks; 330 MB to download, 2 GB on the disk.",
     "https://www.nexusmods.com/kingdomheartsfinalmix/mods/4?tab=files"),
    ("warp", "Save Warp", "By Re:Form. Save points get a Warp button to the world's other landing points.",
     "https://www.nexusmods.com/kingdomheartsfinalmix/mods/310?tab=files"),
    ("antisora", "Anti-Sora black screen fix", "By Re:Form. Without it the game can go black in that fight.",
     "https://www.nexusmods.com/kingdomheartsfinalmix/mods/324?tab=files"),
]
_MODS = "https://github.com/Nitro1417/Two-Become-One-KH1-Multiplayer/releases/download/other-mods-1/"
HOSTED = {   # key: address, SHA-256, bytes
    "critical": (_MODS + "ReForm-Critical-mode-7.rar", "16b2b48d76191becdacfc55840e1858ae83acfcd9405b7d8a6a0efc08d5ccfbe", 1146638),
    "hd": (_MODS + "HD-Textures-KH1-3.0-Steam.zip", "b81907b41022b6f861ed75648f54bd4c883a0345ac2e1e5ecd50dc46f7427a53", 322500610),
    "warp": (_MODS + "ReForm-Save-Warp-6.rar", "91981dc4d94cce2d8ad51bea9e76f43a63e5d680dadcec6a3f7b337576eb16a2", 745092),
    "antisora": (_MODS + "ReForm-Antisora-Black-Screen-Fix-1.rar", "0e257767216e639ebcf6db08d0f6c1ed6baa93dcc14f3a42ca2b595b26b8a180", 462501),
}
MODERN = "KH1_Modern_Camera.lua"   # by Mariano, under the MIT licence (its text lies beside it in the release); goes with the KH2-style one
MODERN_URL, MODERN_SHA = _MODS + MODERN, "d37135567abae7aada808e6adfde67a8013c7b57860d1e33a3a29ff9698d49de"

RETRY_AFTER = 3      # seconds, after a broken line
HOSTED_AGAIN = 600   # seconds until a download that failed is tried again by itself
REFORM = ("ReFormDifficulty.dll", "Difficulty.ini", "winmm.dll", "ReFormWeaponStats.dll", "WeaponStats.ini", "LICENSE-MinHook.txt")
REFORM_NEEDS = REFORM[:3]
REFORM_MORE = {   # Re:Form's other mods: their files. All of them come with the loader, winmm.dll, which only has to be there once.
    "warp": ("ReFormSaveWarp.dll", "SaveWarp.ini"),
    "antisora": ("ReFormAntisoraBlackScreenFix.dll",),
}
HD_MARK = "kh1coop_hd_textures.txt"   # in mod/kh1/remastered: all of them are there
FIRST_PKG = 919711488                 # the size of the game's own kh1_first.pkg: another one has been patched with textures


def _open(url, start=0):
    """`start`: the byte to go on from, where the server can."""
    import urllib.request
    headers = {"User-Agent": "TwoBecomeOne-launcher"}
    if start:
        headers["Range"] = f"bytes={start}-"
    return urllib.request.urlopen(urllib.request.Request(url, headers=headers), timeout=30)


def _fetch(url, sha):
    import hashlib
    with _open(url) as r:
        data = r.read(64 << 20)
    if hashlib.sha256(data).hexdigest() != sha:
        raise RuntimeError("the download isn't the file it should be")
    return data


def _put(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path + ".part", "wb") as f:
        f.write(data)
    os.replace(path + ".part", path)


def _kh1_part(toml):
    """LuaBackend's settings for KH1: the lines from [kh1] to the next game's."""
    return toml.split("[kh1]", 1)[1].split("\n[", 1)[0] if "[kh1]" in toml else ""


def _camera_folder(openkh, game_dir):
    """Where KH1's scripts are read from, None if the player's own LuaBackend reads none."""
    ours = os.path.join(openkh, "mod", "kh1", "scripts")
    try:
        with open(os.path.join(game_dir, "LuaBackend.toml"), encoding="utf-8") as f:
            part = _kh1_part(f.read())
    except OSError:
        return ours
    lines = "\n".join(l for l in part.split("\n") if not l.lstrip().startswith("#"))
    return ours if ours.replace("\\", "/").lower() in lines.replace("\\\\", "/").replace("\\", "/").lower() else None


def get_camera(openkh, game_dir):
    """The KH2-style camera, and LuaBackend for it where there is none. True if something was put in."""
    folder = _camera_folder(openkh, game_dir)
    if not folder:
        return False   # (their own LuaBackend: left as it is)
    did, lua = False, os.path.join(game_dir, "LuaBackend.dll")
    script = os.path.join(folder, CAMERA)
    if not os.path.exists(script):
        data = _fetch(CAMERA_URL, CAMERA_SHA)
        _put(script, data)
        did = True
    if not os.path.exists(lua):
        import io
        with zipfile.ZipFile(io.BytesIO(_fetch(LUA_URL, LUA_SHA))) as z:
            data = z.read("DBGHELP.dll")
        toml = os.path.join(game_dir, "LuaBackend.toml")
        if not os.path.exists(toml):   # KH1 alone: in KH2 and the others it does nothing then
            _put(toml, ('[kh1]\nscripts = [{ path = "%s", relative = false }]\nexe = "%s"\n'
                        'game_docs = "My Games/KINGDOM HEARTS HD 1.5+2.5 ReMIX"\n'
                        % (folder.replace("\\", "/"), GAME_EXE)).encode("utf-8"))
        _put(lua, data)
        did = True
    if not os.path.exists(os.path.join(folder, MODERN)):
        _put(os.path.join(folder, MODERN), _fetch(MODERN_URL, MODERN_SHA))
        did = True
    return did


def drop_camera(openkh):
    """The camera is switched off: our downloads go, one the player has changed stays. True if they are gone."""
    import hashlib
    gone = True
    for name, sha in ((CAMERA, CAMERA_SHA), (MODERN, MODERN_SHA)):
        script = os.path.join(openkh, "mod", "kh1", "scripts", name)
        try:
            with open(script, "rb") as f:
                ours = hashlib.sha256(f.read()).hexdigest() == sha
            if ours:
                os.remove(script)
            gone = gone and ours
        except FileNotFoundError:
            pass
    return gone


def get_mods(openkh, game_dir, camera=True):
    """Everything that comes without a click. ([what was put in], [what went wrong]); nothing here stops co-op."""
    got, wrong = [], []

    def face():
        if has_kairi_face(openkh):
            return False
        _put(os.path.join(dll_folder(openkh), "kairi.dds"), _fetch(FACE_URL, FACE_SHA))
        return True
    steps = [("Kairi's drawn face (Napstio)", face)]
    if camera:
        steps.append(("KH2-style camera (camochase) with Modern Camera (Mariano)", lambda: get_camera(openkh, game_dir)))
    for name, step in steps:
        try:
            if step():
                got.append(name)
        except Exception as e:   # (no internet, GitHub down, a folder that can't be written)
            wrong.append(f"{name}: {e}")
    if not camera:
        try:
            drop_camera(openkh)
        except OSError as e:
            wrong.append(f"the camera couldn't be taken out: {e}")
    return got, wrong


def has_mod(key, openkh, game_dir):
    if key == "critical":
        return any(all(os.path.exists(os.path.join(folder, f)) for f in REFORM_NEEDS)   # (the game's folder: put there by hand)
                   for folder in (dll_folder(openkh), game_dir))
    if key in REFORM_MORE:
        return any(os.path.exists(os.path.join(folder, REFORM_MORE[key][0])) for folder in (dll_folder(openkh), game_dir))
    if os.path.exists(os.path.join(openkh, "mod", "kh1", "remastered", HD_MARK)):
        return True
    for lang in ("en", "dt", "fr", "gr", "it", "jp", "mx", "sp"):   # patched into the game's own files
        try:
            return os.path.getsize(os.path.join(game_dir, "Image", lang, "kh1_first.pkg")) != FIRST_PKG
        except OSError:
            continue
    return False


def _unpack(path, into):
    """A .zip, .rar or .7z from Nexus. Windows' own tar reads them all."""
    if zipfile.is_zipfile(path):
        with zipfile.ZipFile(path) as z:
            for entry in z.infolist():   # (flat: nothing in these has folders that matter)
                name = os.path.basename(entry.filename.replace("\\", "/"))
                if name and not entry.is_dir():
                    with z.open(entry) as src, open(os.path.join(into, name), "wb") as out:
                        shutil.copyfileobj(src, out, 1 << 20)
        return
    import subprocess
    tar = os.path.join(os.environ.get("SystemRoot", r"C:\Windows"), "System32", "tar.exe")
    r = subprocess.run([tar, "-xf", path, "-C", into], capture_output=True, timeout=120,
                       creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    if r.returncode:
        raise RuntimeError("Windows couldn't unpack it: unpack it yourself into Downloads")


def _take_critical(source, openkh, game_dir, progress):
    with tempfile.TemporaryDirectory() as tmp:
        if os.path.isdir(source):
            tmp = source
        else:
            _unpack(source, tmp)
        found = {f.lower(): os.path.join(top, f) for top, _, files in os.walk(tmp) for f in files}
        if any(f.lower() not in found for f in REFORM_NEEDS):
            return False
        for name in REFORM:   # (its loader in our folder: in the game's folder KH2 would load it too)
            target = os.path.join(dll_folder(openkh), name)
            if name.lower() in found and not (name.endswith(".ini") and os.path.exists(target)):
                with open(found[name.lower()], "rb") as f:
                    _put(target, f.read())
    return True


def _take_more(key, source, openkh):
    """One of REFORM_MORE. Its loader only where there is none: Critical mode's may be newer."""
    with tempfile.TemporaryDirectory() as tmp:
        if os.path.isdir(source):
            tmp = source
        else:
            _unpack(source, tmp)
        found = {f.lower(): os.path.join(top, f) for top, _, files in os.walk(tmp) for f in files}
        if any(f.lower() not in found for f in REFORM_MORE[key] + ("winmm.dll",)):
            return False
        for name in ("winmm.dll", "LICENSE-MinHook.txt") + REFORM_MORE[key][::-1]:   # (the .dll last: it is what counts as there)
            target = os.path.join(dll_folder(openkh), name)
            if name.lower() in found and (name == REFORM_MORE[key][0] or not os.path.exists(target)):
                with open(found[name.lower()], "rb") as f:
                    _put(target, f.read())
    return True


def _take_hd(source, openkh, game_dir, progress):
    """The patch's pictures as loose files: Panacea hands them to the game, whose own files stay as they are."""
    root = os.path.join(openkh, "mod", "kh1", "remastered")
    if os.path.isdir(source):   # unpacked by the player
        source = next((os.path.join(top, f) for top, _, files in os.walk(source) for f in files if f.lower().endswith(".kh1pcpatch")), None)
        if not source:
            return False
    bare = source.lower().endswith(".kh1pcpatch")
    with zipfile.ZipFile(source) as z:
        patches = [e for e in z.infolist() if e.filename.lower().endswith(".kh1pcpatch")]
        if not patches and not bare:
            return False
        with open(source, "rb") if bare else z.open(patches[0]) as inner, zipfile.ZipFile(inner) as patch:
            files = []
            for e in patch.infolist():
                parts = e.filename.replace("\\", "/").split("/")
                if e.is_dir() or len(parts) < 4 or not parts[0].startswith("kh1_") or parts[1] != "remastered":
                    continue
                target = os.path.normpath(os.path.join(root, *parts[2:]))
                if target.startswith(os.path.normpath(root) + os.sep):
                    files.append((e, target))
            if not files:
                return False
            need = sum(e.file_size for e, _ in files)
            os.makedirs(root, exist_ok=True)
            if shutil.disk_usage(root).free < need + (1 << 30):
                raise RuntimeError(f"the HD textures need {need / 1e9:.0f} GB and 1 GB to spare on the drive with OpenKH")
            done = 0
            for e, target in files:
                if not os.path.exists(target) or os.path.getsize(target) != e.file_size:   # (another mod's picture stays if it's the same size)
                    os.makedirs(os.path.dirname(target), exist_ok=True)
                    with patch.open(e) as src, open(target + ".part", "wb") as out:
                        shutil.copyfileobj(src, out, 1 << 20)
                    os.replace(target + ".part", target)
                done += e.file_size
                progress(done / need)
    _put(os.path.join(root, HD_MARK), b"TieuLink's HD textures, put here by the Two Become One launcher")
    return True


_TAKE = {"warp": (("savewarp", "save warp", "save-warp", "save_warp"), lambda source, openkh, *_: _take_more("warp", source, openkh)),
         "antisora": (("antisora",), lambda source, openkh, *_: _take_more("antisora", source, openkh)),
         "critical": (("reform", "re-form", "re_form"), _take_critical), "hd": (("hd textures", "hd_textures", "hd-textures", "texture_hd", ".kh1pcpatch"), _take_hd)}
_failed = {}   # key: when its download failed


def _fetch_hosted(key, openkh, game_dir, progress):
    """One of HOSTED, downloaded and put in. True if it is in now, False if it failed a moment ago."""
    import hashlib
    import http.client
    import time
    import urllib.error
    url, sha, size = HOSTED[key]
    if key in _failed and time.monotonic() - _failed[key] < HOSTED_AGAIN:
        return False
    folder = os.path.join(openkh, "mod", "kh1")   # (the drive that gets the files anyway)
    os.makedirs(folder, exist_ok=True)
    try:
        if shutil.disk_usage(folder).free < size + (1 << 30):
            raise RuntimeError(f"it needs {size / 1e6:.0f} MB and 1 GB to spare on the drive with OpenKH")
        with tempfile.TemporaryDirectory(prefix="tbo_download_", dir=folder) as tmp:
            path = os.path.join(tmp, url.rsplit("/", 1)[1])
            hashed, done, left = hashlib.sha256(), 0, 5
            with open(path, "wb") as f:
                while done < size:   # a line that breaks: on from there, five times
                    try:
                        with _open(url, done) as r:
                            if done and getattr(r, "status", 0) != 206:   # (the whole file again)
                                f.seek(0)
                                f.truncate()
                                hashed, done = hashlib.sha256(), 0
                            while data := r.read(1 << 20):
                                done += len(data)
                                if done > size:
                                    break
                                f.write(data)
                                hashed.update(data)
                                progress(done / size * .7)
                        if done < size:
                            raise ConnectionError("the download stopped halfway")
                    except urllib.error.HTTPError:   # (an answer, not a broken line)
                        raise
                    except (OSError, http.client.HTTPException):
                        left -= 1
                        if not left:
                            raise
                        time.sleep(RETRY_AFTER)
            if done != size or hashed.hexdigest() != sha:
                raise RuntimeError("the download isn't the file it should be")
            if not _TAKE[key][1](path, openkh, game_dir, lambda part: progress(.7 + part * .3)):
                raise RuntimeError("the download couldn't be unpacked")
    except Exception:
        _failed[key] = time.monotonic()
        raise
    _failed.pop(key, None)
    return True


_not_it = {}   # downloads that turned out to be something else, as they were


def take_mod(key, openkh, game_dir, folders=None, progress=lambda f: None):
    """Puts one of NEXUS in: out of the player's own download, or else ours (HOSTED). True if it is in now, False if neither worked."""
    words, take = _TAKE[key]
    for folder in folders or (downloads(), desktop(), HERE):
        try:
            names = [n for n in os.listdir(folder) if any(w in n.lower() for w in words)
                     and (n.lower().endswith((".zip", ".rar", ".7z", ".kh1pcpatch")) or os.path.isdir(os.path.join(folder, n)))]
        except OSError:
            continue
        for name in sorted(names, key=lambda n: -os.path.getmtime(os.path.join(folder, n))):
            path = os.path.join(folder, name)
            now = os.stat(path)
            now = (now.st_size, now.st_mtime_ns)
            if _not_it.get(path) == now:
                continue
            try:
                if take(path, openkh, game_dir, progress):
                    return True
            except (zipfile.BadZipFile, EOFError, NotImplementedError, zipfile.zlib.error):
                pass   # half downloaded, or another kind of file
            _not_it[path] = now
    return folders is None and key in HOSTED and _fetch_hosted(key, openkh, game_dir, progress)


def take_file(path, openkh, game_dir, progress=lambda f: None):
    """A download the player picked themselves, whatever its name: the key of the mod it was, None if it is none of NEXUS."""
    for key, (_, take) in _TAKE.items():
        try:
            if take(path, openkh, game_dir, progress):
                return key
        except (zipfile.BadZipFile, EOFError, NotImplementedError, zipfile.zlib.error):
            pass
        except RuntimeError:
            if key == "hd":   # (the others: not an archive at all. The other: no space on the disk)
                raise
    return None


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
