"""Emulate the exact x86 calculation without changing the Windows clock."""
from pathlib import Path
import re

import pytest

uc = pytest.importorskip("unicorn")
reg = pytest.importorskip("unicorn.x86_const")


def converted_interval(name, start, now):
    text = (Path(__file__).resolve().parents[1] /
            "vendor/r185/source/native_terrain.c").read_text()
    function = text.split("static void campaign_ticks(void) {", 1)[1]
    snippet = function.split("BYTE " + name + "[] = {", 1)[1].split("};", 1)[0]
    code = bytes(int(b, 16) for b in re.findall(r"0x([0-9a-f]{2})", snippet))
    assert len(code) == 18
    cpu = uc.Uc(uc.UC_ARCH_X86, uc.UC_MODE_32)
    cpu.mem_map(0x1000, 0x2000)
    # FNINIT, calculation, FISTP QWORD [0x2000]
    block = b"\xdb\xe3" + code + b"\xdf\x3d\x00\x20\x00\x00"
    cpu.mem_write(0x1000, block)
    for register, value in ((reg.UC_X86_REG_EBP, 0x2800), (reg.UC_X86_REG_EAX, now),
                            (reg.UC_X86_REG_ECX, start), (reg.UC_X86_REG_EBX, 0)):
        cpu.reg_write(register, value)
    cpu.emu_start(0x1000, 0x1000 + len(block))
    return int.from_bytes(cpu.mem_read(0x2000, 8), "little", signed=True)


@pytest.mark.parametrize("start", [0, 98765, 0x7ffffff0, 0x80000000, 0x9214214d, 0xfffffff0])
@pytest.mark.parametrize("ms", [0, 1, 37, 249, 250])
def test_elapsed_before_float_conversion(start, ms):
    now = (start + ms) & 0xffffffff
    assert converted_interval("elapsed", start, now) == ms
    if start < 0x80000000:
        assert converted_interval("original", start, now) == ms
    elif now >= start:
        assert converted_interval("original", start, now) == 2**32 + ms
