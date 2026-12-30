"""Compile and exercise the logical drawing and pointer conversions."""
from __future__ import annotations

import os
from pathlib import Path
import shutil
import subprocess

import pytest


ROOT = Path(__file__).resolve().parents[1]
pytestmark = pytest.mark.skipif(os.name != "nt", reason="Win32 graphics hook")


def test_display_geometry_and_cursor(tmp_path: Path) -> None:
    cc = os.environ.get("MTW_CC") or shutil.which("i686-w64-mingw32-gcc.exe")
    assert cc, "Set MTW_CC to an i686 MinGW C99 compiler"
    triple = subprocess.check_output([cc, "-dumpmachine"], text=True).strip()
    assert triple == "i686-w64-mingw32"
    version = subprocess.check_output([cc, "-dumpfullversion", "-dumpversion"], text=True).strip()
    bindir = Path(cc).resolve().parent
    output = tmp_path / "native_display_geometry.exe"
    result = subprocess.run(
        [cc, "-B", str(bindir.parent / "libexec/gcc" / triple / version) + os.sep,
         "-std=c99", "-Os", "-Wall", "-Wextra", "-Werror",
         "-I", str(ROOT / "vendor/r185/source"),
         str(ROOT / "tests/native_display_geometry.c"), "-o", str(output)],
        capture_output=True, text=True, timeout=120,
        env=dict(os.environ, PATH=str(bindir) + os.pathsep + os.environ["PATH"]),
    )
    assert result.returncode == 0, result.stdout + result.stderr
    run = subprocess.run([str(output)], capture_output=True, text=True, timeout=30)
    assert run.returncode == 0, run.stdout + run.stderr
    assert "RESULT pairs=176 points=" in run.stdout
