"""Exercise the native setup exception without relying on host compatibility mode."""
import os
from pathlib import Path
import subprocess


def test_xp_desktop_filter(tmp_path):
    folder = Path(__file__).resolve().parents[1]
    source = (folder / "src/lifecycle.h").read_text()
    begin = source.index("static inline int mtw_xp_desktop(")
    finish = source.index("static inline int mtw_native_xp(", begin)
    test = tmp_path / "desktop.c"
    test.write_text("#include <windows.h>\n#include <assert.h>\n" +
                    source[begin:finish] + r"""
int main(void) {
    OSVERSIONINFOEXW os = {0};
    os.dwPlatformId = VER_PLATFORM_WIN32_NT;
    os.dwMajorVersion = 5;
    os.dwMinorVersion = 1;
    os.dwBuildNumber = 2600;
    os.wServicePackMajor = 3;
    os.wSuiteMask = VER_SUITE_SINGLEUSERTS;
    os.wProductType = VER_NT_WORKSTATION;
    assert(mtw_xp_desktop(&os, PROCESSOR_ARCHITECTURE_INTEL));
    assert(!mtw_xp_desktop(&os, PROCESSOR_ARCHITECTURE_AMD64));
    assert(!mtw_xp_desktop(&os, PROCESSOR_ARCHITECTURE_ARM64));
#define REJECT(member, value) do { \
    OSVERSIONINFOEXW bad = os; bad.member = (value); \
    assert(!mtw_xp_desktop(&bad, PROCESSOR_ARCHITECTURE_INTEL)); \
} while (0)
    REJECT(dwPlatformId, VER_PLATFORM_WIN32_WINDOWS);
    REJECT(dwMajorVersion, 6);
    REJECT(dwMinorVersion, 0);
    REJECT(dwMinorVersion, 2);
    REJECT(dwBuildNumber, 3790);
    REJECT(wServicePackMajor, 2);
    REJECT(wProductType, VER_NT_SERVER);
    REJECT(wSuiteMask, os.wSuiteMask | VER_SUITE_EMBEDDEDNT);
    REJECT(wSuiteMask, os.wSuiteMask | VER_SUITE_EMBEDDED_RESTRICTED);
    return 0;
}
""")
    cc = os.environ.get("MTW_CC", "i686-w64-mingw32-gcc")
    exe = tmp_path / "desktop.exe"
    subprocess.run([cc, "-m32", "-O2", "-Wall", "-Wextra", "-Werror", str(test),
                    "-static", "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True, timeout=15)
