"""Verify the child delta field selection against stock impact smoke growth."""
from __future__ import annotations

import os
from pathlib import Path
import shutil
import subprocess

import pytest


ROOT = Path(__file__).resolve().parents[1]
pytestmark = pytest.mark.skipif(os.name != "nt", reason="Win32 dust proxy")


def test_native_particle_growth_and_field_scope(tmp_path: Path) -> None:
    clang = shutil.which("clang-cl.exe") or str(
        Path(os.environ.get("ProgramFiles", r"C:\Program Files")) / "LLVM/bin/clang-cl.exe"
    )
    assert Path(clang).is_file(), "Install the x86-capable clang-cl build tool"
    executable = tmp_path / "native_particle_normalization.exe"
    build = subprocess.run(
        [clang, "/nologo", "/TC", "--target=i686-pc-windows-msvc", "/O2", "/W4", "/WX",
         "/I" + str(ROOT / "vendor/dust-fidelity"), "/Fe" + str(executable),
         str(ROOT / "tests/native_particle_normalization.c"), "user32.lib", "bcrypt.lib",
         "/link", "/MACHINE:X86", "/BREPRO", "/INCREMENTAL:NO"],
        cwd=tmp_path, capture_output=True, text=True, timeout=120,
    )
    assert build.returncode == 0, build.stdout + build.stderr
    run = subprocess.run([str(executable)], cwd=tmp_path, capture_output=True,
                         text=True, timeout=30)
    assert run.returncode == 0, run.stdout + run.stderr
