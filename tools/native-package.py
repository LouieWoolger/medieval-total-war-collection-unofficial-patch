"""Build the native Terrain file set and check the extracted NSIS payloads."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
from runtime_platform import FEATURE_VARIANTS, audit_feature_proxy, file_record

ROOT = Path(__file__).resolve().parents[1]


def selection(bits):
    terrain, fast, icon, zoom, credits = bits
    if terrain:
        return ("scroll-sprite-off" + "-fast"*fast + "-icon-off"*(not icon) +
                "-zoom"*zoom + "-credits"*credits)
    return next((name for name, flags in FEATURE_VARIANTS.items() if flags == tuple(bits[1:])), None)


def build(folder, gcc):
    # Never take a Terrain binary from vendor/runtime.
    for mode in ("features", "terrain"):
        args = [sys.executable, ROOT/"tools/build-feature-payloads.py",
                "--gcc", gcc, "--output", folder/mode,
                "--terrain" if mode == "terrain" else "--verify-packaged"]
        subprocess.run(args, check=True)
    entries = []
    for mode in ("features", "terrain"):
        src = folder/mode
        report = json.loads((src/"feature-build-manifest.json").read_text())
        for row in report["variants"]:
            key = row["name"]
            flags = [row[k] for k in ("terrain", "fast", "icon", "zoom", "credits")]
            if selection(flags) != key:
                raise ValueError(key)
            entries.append('SetOutPath "$PLUGINSDIR\\payload-' + key + '"')
            desc = "payload-manifest-" + key + ".json"
            path = src/"payloads"/desc if mode == "terrain" else ROOT/"vendor/runtime"/desc
            data = json.loads(path.read_text(encoding="utf-8-sig"))
            if mode == "features":
                data.pop("dgvoodoo_version", None)
            normalized = src/"payloads"/("install-"+key+".json")
            normalized.write_text(json.dumps(data, indent=2)+"\n", encoding="utf-8")
            for label, source in (("payload-manifest.json", normalized),
                                  ("D3D9.dll", src/"payloads"/row["filename"])):
                os.utime(source, (946684800, 946684800))
                entries.append('File /oname=' + label + ' "' + str(source) + '"')
    (folder/"files.nsh").write_text("\n".join(entries)+"\n", encoding="utf-8-sig")


def audit(folder, installer, sevenzip, helper):
    out = folder/"extracted"
    subprocess.run([sevenzip, "x", "-y", "-o"+str(out), installer], check=True)
    files = {p.relative_to(out).as_posix(): file_record(p) for p in out.rglob("*") if p.is_file()}
    support = {
        "campaign-zoom-option.bmp", "compatibility.bmp",
        "discord-badge-hover.bmp", "discord-badge.bmp",
        "fast-computer-moves.bmp", "kofi-badge-hover.bmp",
        "kofi-badge.bmp", "LICENSE.txt", "medieval_fix_patcher.exe", "MinGW-w64-runtime.txt",
        "MinHook-LICENSE.txt", "modern-wizard.bmp", "nsDialogs.dll",
        "System.dll", json.loads((ROOT / "config/product.json").read_text(encoding="utf-8"))["uninstaller_filename"],
        "unit-balance.bmp",
    }
    allowed = {"$PLUGINSDIR/" + name for name in support}
    for name in files:
        if any(token in name.lower() for token in ("dgvoodoo", "d3dimm", "ddraw.dll",
                "medieval_tw.exe", ".cfg", ".vrp", ".pdb", ".log", ".dmp", ".obj")):
            raise ValueError(name)
    helpers = list(out.rglob("medieval_fix_patcher.exe"))
    if not helpers or any(file_record(p) != file_record(helper) for p in helpers):
        raise ValueError("Embedded helper differs")
    actual = list(out.rglob("D3D9.dll"))
    if len(actual) != 31:
        raise ValueError("Expected 31 shared D3D9 payloads")
    for i in range(1, 32):
        bits = tuple((i >> j) & 1 for j in range(5))
        key = selection(bits)
        dll, = [p for p in actual if p.parent.name == "payload-"+key]
        allowed.update("$PLUGINSDIR/payload-" + key + "/" + name
                       for name in ("D3D9.dll", "payload-manifest.json"))
        desc = json.loads((dll.parent/"payload-manifest.json").read_text(encoding="utf-8-sig"))
        if set(desc["files"]) != {"D3D9.dll"} or desc.get("locked_settings"):
            raise ValueError("Unexpected backend")
        expected = folder/("terrain" if bits[0] else "features")/"payloads"/dll.with_name("D3D9-"+key+".dll").name
        if file_record(dll) != file_record(expected):
            raise ValueError("Runtime mismatch "+key)
        if any(desc["files"]["D3D9.dll"][k] != v for k, v in file_record(dll).items()):
            raise ValueError("Descriptor mismatch "+key)
        data = dll.read_bytes()
        audit_feature_proxy(data)
        if any(x in data.lower() for x in (b"dgvoodoo", b"frida", b"debugview", b"apitrace")):
            raise ValueError("Diagnostic or backend reference "+key)
        # Existing Icon and Credits fixes use OutputDebugStringA for the
        # first eight rebuilds and two rollback errors respectively. Native
        # Terrain also links the Credits object for its image guard. The
        # bridge only invokes the Credits repair when selected.
        if ((b"OutputDebugString" in data) != bool(bits[0] or bits[2] or bits[4]) or
                (b"battle unit-icon atlas live" in data) != bool(bits[2]) or
                (b"credits active-copy rollback" in data) != bool(bits[0] or bits[4])):
            raise ValueError("Unexpected debug import " + key)
    if set(files) != allowed:
        raise ValueError("Unexpected package contents " + str(set(files) ^ allowed))
    summary = dict(installer=file_record(installer), files=files, shared_variants=len(actual))
    (folder/"package-audit.json").write_text(json.dumps(summary, indent=2)+"\n")
    print("Verified all 31 embedded D3D9 payloads and the native installer helper.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("folder", type=Path)
    parser.add_argument("--gcc")
    parser.add_argument("--audit", type=Path)
    parser.add_argument("--sevenzip")
    parser.add_argument("--helper", type=Path)
    args = parser.parse_args()
    if args.audit:
        audit(args.folder, args.audit, args.sevenzip, args.helper)
    else:
        build(args.folder, args.gcc)
