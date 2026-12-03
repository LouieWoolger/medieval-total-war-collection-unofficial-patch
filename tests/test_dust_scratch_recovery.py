"""Exercise failed RGB565 allocations through the exact Windows payload exports."""
from __future__ import annotations

import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess

import pytest


ROOT = Path(__file__).resolve().parents[1]
pytestmark = pytest.mark.skipif(os.name != "nt", reason="Win32 D3D11 WARP")


@pytest.fixture(scope="module")
def scratch_fixture(tmp_path_factory: pytest.TempPathFactory) -> Path:
    clang = shutil.which("clang-cl.exe") or str(
        Path(os.environ.get("ProgramFiles", r"C:\Program Files")) / "LLVM/bin/clang-cl.exe"
    )
    assert Path(clang).is_file(), "Install the x86-capable clang-cl build tool"
    directory = tmp_path_factory.mktemp("dust-scratch")
    executable = directory / "native_dust_scratch_recovery.exe"
    build = subprocess.run(
        [clang, "/nologo", "/std:c++17", "/EHsc", "--target=i686-pc-windows-msvc",
         "/O2", "/W4", "/WX", "/Fe" + str(executable),
         str(ROOT / "tests/native_dust_scratch_recovery.cpp"), "d3d11.lib",
         "/link", "/MACHINE:X86", "/BREPRO", "/INCREMENTAL:NO"],
        cwd=directory, capture_output=True, text=True, timeout=120,
    )
    assert build.returncode == 0, build.stdout + build.stderr
    return executable


@pytest.mark.parametrize("variant", [
    pytest.param("scroll-sprite-off-fast-icon-off", id="gog"),
    pytest.param("scroll-sprite-off-fast-zoom-credits", id="steam"),
])
def test_packaged_scratch_recovery(scratch_fixture: Path, variant: str) -> None:
    runtime = ROOT / "vendor/runtime"
    proxy = runtime / f"D3D9-{variant}.dll"
    manifest = json.loads((runtime / f"payload-manifest-{variant}.json").read_text(encoding="utf-8"))
    expected = manifest["files"]["D3D9.dll"]
    payload = proxy.read_bytes()
    assert len(payload) == expected["length"]
    assert hashlib.sha256(payload).hexdigest().upper() == expected["sha256"]

    cases = (
        "control", "return-a-rtv", "return-a-srv", "retry-b-rtv", "retry-b-srv",
        "cold-rtv", "cold-srv", "cold-device-rtv", "cold-device-srv",
    )
    for case in cases:
        run = subprocess.run(
            [str(scratch_fixture), str(proxy), case], cwd=scratch_fixture.parent,
            capture_output=True, text=True, timeout=15,
            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0),
        )
        evidence = run.stdout + run.stderr
        if case == "control" and run.returncode == 77 and evidence.startswith("WARP unavailable:"):
            pytest.skip(evidence.strip())
        assert run.returncode == 0, f"{case} returned {run.returncode}\n{evidence}"
        assert "completed=1 cache_defect=0" in evidence, evidence
