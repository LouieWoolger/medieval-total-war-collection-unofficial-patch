"""Run from the -NativeTerrain build after extraction. No game required."""
import json
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
NAMES = ("Terrain", "Fast", "BattleIcon", "Zoom", "Credits")


def nsis_selection(folder, compiler):
    # Compile and execute the actual branch logic. Never run an installer here.
    source = (ROOT / "installer.nsi").read_text(encoding="utf-8-sig")
    body = source.split("Function SelectEnginePayload\n", 1)[1].split("FunctionEnd", 1)[0]
    script = folder / "check.nsi"
    program = folder / "selection.exe"
    result = folder / "paths.txt"
    lines = [
        'Unicode true', 'RequestExecutionLevel user', 'SilentInstall silent',
        '!include "LogicLib.nsh"', 'OutFile "selection.exe"',
        'Var NativeDirectory', 'Var EnginePayloadDirectory',
        *("Var " + name + "Selected" for name in NAMES),
        'Function SelectEnginePayload', body, 'FunctionEnd',
        'Section', 'StrCpy $NativeDirectory "root"', r'FileOpen $9 "$EXEDIR\paths.txt" w',
    ]
    for mask in range(32):
        lines.extend(f'StrCpy ${name}Selected {(mask >> bit) & 1}'
                     for bit, name in enumerate(NAMES))
        lines.extend(['Call SelectEnginePayload', r'FileWrite $9 "$EnginePayloadDirectory$\r$\n"'])
    script.write_text("\n".join(lines + ['FileClose $9', 'SectionEnd']) + "\n", encoding="utf-8-sig")
    subprocess.run([compiler, "/NOCONFIG", "/V2", script], cwd=folder, check=True)
    subprocess.run([program], cwd=folder, check=True, timeout=30)
    return [p.removeprefix("root\\payload-") for p in result.read_text().splitlines()]


def verify(folder, gcc, compiler):
    exe = folder / "check-table.exe"
    subprocess.run([gcc, "-std=c99", "-Wall", "-Werror", "-Os", ROOT / "tests/native_terrain_matrix.c",
                    "-o", exe], check=True)
    subprocess.run([exe], check=True)
    keys = nsis_selection(folder, compiler)
    assert len(keys) == 32 and len(set(keys[1:])) == 31
    tables = {}
    for mode in ("terrain", "features"):
        rows = json.loads((folder / mode / "feature-build-manifest.json").read_text())["variants"]
        for row in rows:
            assert not row["factory_smoke_exit"]
            tables[tuple(int(row[k]) for k in ("terrain", "fast", "icon", "zoom", "credits"))] = row
    header = (folder / "terrain/native_proxies.h").read_text()
    hashes = re.findall(r'"([A-Fa-f0-9]{64})", (\d+)u', header)
    assert len(hashes) == 16 and len(tables) == 31
    for mask in range(1, 4096):
        bits = tuple(mask >> i & 1 for i in (0, 8, 5, 9, 7))
        index = sum(value << i for i, value in enumerate(bits))
        if index == 0:
            # Helper ignores NSIS's fallback directory when no runtime is requested.
            assert bits not in tables
            continue
        row = tables[bits]
        assert keys[index] == row["name"], (mask, keys[index], row["name"])
        if bits[0]:
            assert hashes[index >> 1] == (row["sha256"], str(row["length"]))
    print("NSIS selector, build variants and Terrain receipt identities agree for 4095 masks.")


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Assertions are required")
    verify(Path(sys.argv[1]).resolve(), *sys.argv[2:])
