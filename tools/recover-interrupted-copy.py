"""Rebuild a separate working copy for the identified C86 partial install.

Run with Python 3.10+ on Windows after closing the game and setup.
No input file is moved or changed. No registry entries are created.
Use the matching installer first if recovery metadata is still present.
"""
import argparse
import hashlib
from pathlib import Path
import os
import re
import shutil
import stat
import tempfile

ORIGINAL = "23724B034F8C97094CECD5560F053864A475A88ADAD077C046B2BEB79331ACE5"
REPLACEMENT = "704A94193290A5E79B113B93A7C334AB88E141C862943294814FAD9AFA625904"
GRAPHICS = "BB53F4F8E22BC79A4CB7F1F2CF9D342B28F6E97A8CA0F76198B20DF9659225CF"
TEXT = {
    "Loc/Eng/CHANGES.TXT": "A4ED1815E5BBE23DC0B4279AFB9398E1FABC6A9A1F2A014DB96F5F25E2B5B3DC",
    "Loc/Eng/NAMES.TXT": "BDFB6F894C4B21C147A523A1FAD84B1A8F3CF8D809E98C69363266D4B17A7A76",
    "Loc/Eng/DEFAULT_REGION_SPECIFIC.TXT": "17CC768ABBBE45CFDBFA807A17FC27732A2E0D25251298A55EED869389972517",
    "campmap/names/DEFAULT_HEROES.TXT": "62B181D0804E48ECB527CAC1DC38D5DBE6CC79A22B9C576530F6F1C842D6E6DF",
}


def digest(path):
    result = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024*1024), b""):
            result.update(block)
    return result.hexdigest().upper()


def checked(path):
    for part in (path, *path.parents):
        if part.lstat().st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT:
            raise ValueError(f"Linked path preserved. Use an ordinary local copy. {part}")
    return path.resolve(strict=True)


def inventory(root):
    pending = [root]
    while pending:
        for path in pending.pop().iterdir():
            info = path.lstat()
            if info.st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT:
                raise ValueError(f"Linked folder or file preserved. {path}")
            if stat.S_ISDIR(info.st_mode):
                pending.append(path)
            elif not stat.S_ISREG(info.st_mode):
                raise ValueError(f"Unexpected object preserved. {path}")
            yield path


def recover(game, parent):
    game, parent = checked(game.absolute()), checked(parent.absolute())
    if (not game.is_dir() or not parent.is_dir() or game == parent or
            game in parent.parents or game.is_mount()):
        raise ValueError("Choose a game folder and a separate output folder.")
    for item in game.iterdir():
        if item.name.lower().startswith((".unofficial", ".umtwp", "uninstall vundult")):
            raise ValueError("Recovery information remains. Use the matching installer first.")
    paths = list(inventory(game))
    files = {p.relative_to(game): p for p in paths if p.is_file()}
    exe, proxy = Path("Medieval_TW.exe"), Path("D3D9.dll")
    originals = [p for p in paths if re.fullmatch(
        r"\.mtw-before-[a-f0-9]{8}-[a-f0-9]{16}-[a-f0-9]{8}", p.name, re.I)]
    if (len(originals) != 1 or originals[0].parent != game or
            digest(originals[0]) != ORIGINAL or digest(game / exe) != REPLACEMENT):
        raise ValueError("No unique verified original and matching replacement. Keep every backup.")
    if proxy in files and digest(files[proxy]) != GRAPHICS:
        raise ValueError("The graphics library has a different origin. Preserve it.")
    if any(digest(game / name) != expected for name, expected in TEXT.items()):
        raise ValueError("The campaign data differs. Restore from a complete pre-patch backup.")
    # Copy into a new directory only. Keep the original installation and
    # every candidate backup, including the read-only attribute, in place.
    out = Path(tempfile.mkdtemp(prefix="MTW-recovery-", dir=parent))
    for item in paths:
        if item not in (game / exe, game / proxy, originals[0]):
            rel = item.relative_to(game)
            if item.is_dir():
                (out / rel).mkdir()
                continue
            copy_verified(item, out / rel)
    # Publish the known stock executable last. An incomplete copy cannot
    # accidentally be selected as a complete game during setup.
    copy_verified(originals[0], out / exe)
    (out / exe).chmod(stat.S_IREAD | stat.S_IWRITE)
    if digest(out / exe) != ORIGINAL:
        raise ValueError("Verification failed. Keep the original folder.")
    return out


def copy_verified(source, target):
    checked(source)
    checked(target.parent)
    with source.open("rb") as inp, target.open("xb") as dest:
        shutil.copyfileobj(inp, dest)
    shutil.copystat(source, target, follow_symlinks=False)
    if digest(source) != digest(target):
        raise ValueError(f"Copy verification failed. {target}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("parent", type=Path)
    args = parser.parse_args()
    try:
        if os.name != "nt":
            raise ValueError("Use this tool on Windows.")
        print(recover(args.game, args.parent))
    except (ValueError, OSError) as error:
        parser.exit(2, f"{error}\n")
