"""Builds what the launcher downloads for KH1: build/KH1Coop-<version>.zip, the launcher's kh1 folder.

    python tools/make_release.py v0.1.0                   the zip for a GitHub release of that tag
    python tools/make_release.py --into <launcher folder>  straight into a launcher on this PC (its kh1 folder), to test

The launcher itself comes with the KH2 mod and has its own releases. No game files in here.
"""
import os
import re
import shutil
import sys
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FILES = {"kh1_mode.py": "kh1_mode.py", "dll/out/kh1coop.dll": "kh1coop.dll", "LICENSE": "LICENSE", "dll/CREDITS.md": "CREDITS.md"}


def main():
    if not os.path.exists(os.path.join(ROOT, "dll", "out", "kh1coop.dll")):
        sys.exit("dll\\out\\kh1coop.dll is missing: run dll\\build.ps1")
    if len(sys.argv) == 3 and sys.argv[1] == "--into":
        if not os.path.exists(os.path.join(sys.argv[2], "launcher.pyw")):
            sys.exit("no launcher.pyw there")
        dest = os.path.join(sys.argv[2], "kh1")
        os.makedirs(dest, exist_ok=True)
        for src, name in FILES.items():
            shutil.copy2(os.path.join(ROOT, src), os.path.join(dest, name))
        with open(os.path.join(dest, "version.txt"), "w", encoding="utf-8") as f:
            f.write("test")
        return print("copied into", dest)
    if len(sys.argv) != 2 or not re.fullmatch(r"v\d+\.\d+\.\d+", sys.argv[1]):
        sys.exit(__doc__)
    os.makedirs(os.path.join(ROOT, "build"), exist_ok=True)
    out = os.path.join(ROOT, "build", f"KH1Coop-{sys.argv[1]}.zip")
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for src, name in FILES.items():
            z.write(os.path.join(ROOT, src), "kh1/" + name)
        z.writestr("kh1/version.txt", sys.argv[1])
    print(f"{out}  {os.path.getsize(out) / 1e3:.0f} KB")


if __name__ == "__main__":
    main()
