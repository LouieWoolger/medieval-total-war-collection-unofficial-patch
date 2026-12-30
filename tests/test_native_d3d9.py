"""Compile the actual x86 hooks against private globals. Exercise supported D3D9 paths."""
import os
from pathlib import Path
import subprocess


def test_native_d3d9(tmp_path):
    cc = os.environ.get("MTW_CC", "i686-w64-mingw32-gcc")
    here = Path(__file__).resolve().parent
    source = here.parent / "vendor/r185/source"
    production = (source / "native_terrain.c").read_text()
    substitutions = {
        "change(0xf3e850,": "change((uintptr_t)(host+0xf3e850),",
        "static HANDLE __cdecl open_clip":
            "static HANDLE __cdecl mock_open(const char *,DWORD);\n"
            "static void __cdecl mock_free(BYTE *);\n"
            "static intptr_t __cdecl mock_find(const char *,void *);\n"
            "static int __cdecl mock_find_close(intptr_t);\n"
            "static HANDLE __cdecl open_clip",
        "((ClipOpen)0x408f00)": "mock_open",
        "((ClipFree)0x6e82e0)": "mock_free",
        "((GameFind)0x76d7d7)": "mock_find",
        "((GameFindClose)0x76d96c)": "mock_find_close",
        "(*(type *)(uintptr_t)(addr))": "(*(type *)(host+(addr)))",
        "#define D(method,...) IDirect3DDevice9_##method(dev,__VA_ARGS__)":
            "#define D(method,...) ((fail_method && !failed && !strcmp(fail_method,#method)) ? "
            "(failed=1,E_FAIL) : IDirect3DDevice9_##method(dev,__VA_ARGS__))",
        "IDirect3DDevice9_TestCooperativeLevel(dev)":
            "(lost ? D3DERR_DEVICELOST : IDirect3DDevice9_TestCooperativeLevel(dev))",
        "static int __fastcall advance_particle": "static int __thiscall stock(BYTE *p);\n"
                                                 "static int __fastcall advance_particle",
        "(ParticleStep)0x5b8000": "stock",
        "static BYTE __fastcall admit_trail": "static BYTE __thiscall admit(void *,DWORD);\n"
                                              "static BYTE __fastcall admit_trail",
        "((CanEmit)0x5b9830)": "admit",
        "static int same_battle(void)": "static BYTE __cdecl mock_button(UINT,WPARAM,LPARAM);\n"
                                       "static int same_battle(void)",
        "(BattleInput)0x4bf920": "mock_button",
        "static void begin_hit(void)": "static void mock_hit(void);\nstatic void begin_hit(void)",
        "((Render)0x4c86e0)": "mock_hit",
        "active_window(GAME(HWND,0xf44060))": "click_focused",
        "static void __fastcall cursor_text": "static void __thiscall mock_text(int *,DWORD,int);\n"
                                               "static void __fastcall cursor_text",
        "((CursorText)0x4d7840)": "mock_text",
        "static void paint_cursor(void)": "static void mock_cursor(void);\nstatic void paint_cursor(void)",
        "(Render)0x4c8d90": "mock_cursor",
        "static BYTE __fastcall draw_fragment": "static BYTE __thiscall fragment(BYTE *,void *);\n"
                                                 "static BYTE __fastcall draw_fragment",
        "((FragmentDraw)0x405600)": "fragment",
    }
    for old, replacement in substitutions.items():
        assert old in production
        production = production.replace(old, replacement)
    # Keep the real mode, readiness and composition logic. Only the game
    # addresses and foreground state belong to the private test process.
    display = (source / "terrain_display.h").read_text()
    for old, new in {
        "active_window(GAME(HWND,0xf44060))": "click_focused",
        "static void completed_strip":
            "static void * __thiscall image_load(LoadPicture *,const char *,int);\n"
            "static void __thiscall image_free(LoadPicture *);\n"
            "static void image_show(LoadPicture *);\nstatic void completed_strip",
        "((LoadImageFile)0x425710)": "image_load",
        "((ReleaseImageFile)0x425dc0)": "image_free",
        "((void (*)(LoadPicture *))0x40c110)": "image_show",
    }.items():
        assert old in display
        display = display.replace(old, new)
    queue = (source / "terrain_queue.h").read_text()
    queue = queue.replace('#include "terrain_display.h"', display)
    production = production.replace('#include "terrain_queue.h"', queue)
    (tmp_path / "under_test.c").write_text(production)
    exe = tmp_path / "fixture.exe"
    subprocess.run([cc, "-m32", "-O2", "-fno-strict-aliasing", "-I", str(tmp_path),
                    "-I", str(source), str(here / "native_check.c"), "-o", str(exe),
                    f"-ffile-prefix-map={here}=tests", "-Wl,--no-insert-timestamp",
                    "-ld3d9", "-luser32", "-static", "-s"], check=True)
    subprocess.run([str(exe), *(["gpu"] if os.getenv("MTW_TEST_D3D9_GPU") == "1" else [])],
                   timeout=45, check=True)


def test_battle_clock(tmp_path):
    cc = os.environ.get("MTW_CC", "i686-w64-mingw32-gcc")
    here = Path(__file__).resolve().parent
    source = here.parent / "vendor/r185/source"
    exe = tmp_path / "clock.exe"
    subprocess.run([cc, "-m32", "-O2", "-fno-strict-aliasing", "-I", str(source),
                    str(here / "native_clock.c"), "-o", str(exe), "-static"], check=True)
    subprocess.run([str(exe)], timeout=15, check=True)
