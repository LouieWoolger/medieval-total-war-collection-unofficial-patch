"""Keep the diagnostic usable when only classic Direct3D 9 is present."""
import os
from pathlib import Path
import subprocess

import pefile


def test_device_probe(tmp_path):
    exe = tmp_path / "cap.exe"
    src = Path(__file__).with_name("native_device_probe.c")
    cc = os.environ.get("MTW_CC", "i686-w64-mingw32-gcc")
    subprocess.run([cc, "-m32", "-O2", "-Wall", "-Wextra", "-Werror", "-static",
                    "-s", "-Wl,--no-insert-timestamp", str(src), "-o", str(exe),
                    "-luser32"], check=True)
    with pefile.PE(str(exe)) as pe:
        header = pe.OPTIONAL_HEADER
        assert pe.FILE_HEADER.Machine == 0x14c
        assert (header.MajorSubsystemVersion, header.MinorSubsystemVersion) <= (5, 1)
        assert not getattr(pe, "DIRECTORY_ENTRY_DELAY_IMPORT", [])
        assert {module.dll.lower() for module in pe.DIRECTORY_ENTRY_IMPORT} <= {
            b"kernel32.dll", b"msvcrt.dll", b"user32.dll"}
    if os.getenv("MTW_TEST_D3D9_GPU") == "1":
        for extra in (["--d3d9-only"], []):
            result = subprocess.run([str(exe), *extra], stdout=subprocess.PIPE,
                                    check=True, timeout=45)
            assert b"CreateDevice 00000000" in result.stdout
            for api in (b"Direct3DCreate9Ex", b"D3D11"):
                assert (api in result.stdout) == (not extra)
