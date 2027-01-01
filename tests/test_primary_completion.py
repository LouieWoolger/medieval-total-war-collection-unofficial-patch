"""PE32 integration test for the installed display fix, offline.

Set MTW_TARGET_EVIDENCE to a directory containing the local game EXE and
installed D3D9.dll, the JSON 'device' (sha by filename) and 'observed'
(pre-trace process bytes of the call sites plus the DLL load address).
Only the external graphics calls, surface creation and depth manager are
simulated. No game or driver runs. Keep game files out of source control.
"""
import hashlib
import json
import os
import struct
from pathlib import Path

import pytest

if not os.environ.get('MTW_TARGET_EVIDENCE'):
    pytest.skip('Requires a private game and load-site snapshot', allow_module_level=True)
import pefile
from unicorn import Uc, UcError, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_EAX as EAX, UC_X86_REG_EDI as EDI, UC_X86_REG_ESI as ESI
from unicorn.x86_const import UC_X86_REG_ESP as ESP, UC_X86_REG_EIP as EIP


root = Path(os.environ['MTW_TARGET_EVIDENCE'])
sites = json.loads((root/'observed').read_bytes())
ids = json.loads((root/'device').read_bytes())['sha']
base = int(sites['dll'], 16)
assert ids['Medieval_TW.exe'] == '03DE00A585DFB3FB1CB96A123AA92867F17ED056BF2C676CB0540E21E696FBA5'


def image(name, address):
    data = (root/name).read_bytes()
    assert hashlib.sha256(data).hexdigest().upper() == ids[name]
    pe = pefile.PE(data=data)
    assert pe.FILE_HEADER.Machine == 0x14c
    return pe.get_memory_mapped_image(ImageBase=address)


game = image('Medieval_TW.exe', 0x400000)
proxy = image('D3D9.dll', base)
target = 0xf44094
depth = target + 32
colour, stage, aux, device = 0x101000, 0x101100, 0x101200, 0x101300
table, stack, pixel, end = 0x102000, 0x11bdf0, 0x108000, 0x104000


def pack(*words):
    return struct.pack('<' + 'I'*len(words), *words)


class Draw:
    def __init__(self, control=False, refuse=False, fail=False, reenter=False):
        c = self.cpu = Uc(UC_ARCH_X86, UC_MODE_32)
        for address, data in [(0x400000, game), (base, proxy)]:
            c.mem_map(address, (len(data)+4095) & ~4095)
            c.mem_write(address, data)
        c.mem_map(0x100000, 0x20000)
        self.events = []
        self.locked = None
        self.control = control
        self.refuse, self.fail, self.reenter = refuse, fail, reenter
        for name, addr, idx in [('reset', 0xf3e95f, 0), ('lock', 0xf3f154, 2),
                                ('quit', 0xf3e1e2, 0), ('shutdown', 0xf3e231, 0)]:
            src = bytes.fromhex(sites[name])
            assert src[idx] == 0xe8
            fn = (addr + idx + 5 + struct.unpack_from('<i', src, idx+1)[0]) & 0xffffffff
            assert base <= fn < base+len(proxy), (name, hex(fn))
            if not control or name == 'lock':
                c.mem_write(addr, src)
        for name, addr in [('finish', 0xf3e8a0), ('drop', 0xf3f0b1), ('call', 0xf3ecfe)]:
            b = bytes.fromhex(sites[name])
            assert c.mem_read(addr, len(b)) == b
        self.put(0xf44090, device)
        self.put(0xf44064, 0)
        self.put(0xf440d0, 0)
        self.put(0x89441c, 0)
        for obj in [device, colour, stage, aux]:
            self.put(obj, table)
        self.functions = {}
        for off, n, method in [(8, 1, 'release'), (0x34, 4, 'lock'), (0x38, 1, 'unlock'),
                               (0x40, 2, 'reset'), (0x78, 5, 'upload'), (0x80, 3, 'read'),
                               (0x94, 3, 'unbind'), (0xac, 7, 'clear')]:
            p = 0x102800 + off*4
            self.put(table+off, p)
            self.functions[p] = method
            c.mem_write(p, b'\xc2' + struct.pack('<H', 4*n))
            if method == 'reset' and reenter:
                dst = 0xf3e95f + 5 + struct.unpack_from('<i', bytes.fromhex(sites['reset']), 1)[0]
                c.mem_write(p, b'\x68'+pack(600)+b'\x68'+pack(800)+b'\xe8'+pack((dst-p-15)&0xffffffff)
                            + b'\xa3'+pack(end+16)+b'\x31\xc0\xc2\x08\x00')
                self.put(end+16, 999)
        c.mem_write(0xf3d210, b'\xc3')
        for p in (0xf3efd0, 0xf3d050):
            c.mem_write(p, b'\xb8\x01\x00\x00\x00\xc2\x08\x00')
        self.create(1920, 1080)
        c.hook_add(UC_HOOK_CODE, self.visit)

    def put(self, address, *words):
        self.cpu.mem_write(address, pack(*words))

    def get(self, address):
        return int.from_bytes(self.cpu.mem_read(address, 4), 'little')

    def create(self, w, h):
        self.put(0x8d01b4, w, h)
        self.put(target, colour, stage, aux, 23, w, h, 1, 0, 0, 0, 0)
        self.put(pixel, 0)

    def visit(self, c, pc, _, userdata):
        sp = c.reg_read(ESP)
        if pc == 0xf3efd0:
            assert not self.get(target) and not self.get(depth)
            self.create(self.get(sp+4), self.get(sp+8))
            return
        if pc not in self.functions:
            return
        obj, arg = self.get(sp+4), self.get(sp+8)
        what = self.functions[pc]
        c.reg_write(EAX, 0)
        if what == 'lock':
            assert not self.locked
            if (obj == colour and self.refuse) or self.refuse == 'both':
                c.reg_write(EAX, 0x8876086c)
                what = 'refused'
            else:
                self.locked = obj
                self.put(arg, self.get(target+16)*2, pixel)
        elif what == 'unlock':
            assert self.locked == obj and self.get(pixel) == 0x19abcdee
            assert self.get(target if obj == colour else target+4) == obj
            self.locked = None
        elif what == 'release':
            assert obj != self.locked or self.control
        elif what == 'upload':
            assert not self.locked and arg == stage and self.get(target) == self.get(sp+16) == colour
            assert self.get(pixel) == 0x19abcdee
        elif what == 'reset':
            assert not self.locked and not self.get(target) and not self.get(depth)
            assert not self.get(depth+4) and not self.get(depth+8)
            if self.fail:
                c.reg_write(EAX, 0x88760868)
        self.events.append((what, obj))

    def run(self, pc, stop=end, args=()):
        c = self.cpu
        sp = stack - (4 if stop == end else 0)
        self.put(sp, *((stop,) if stop == end else ()), *args)
        c.reg_write(ESP, sp)
        c.emu_start(pc, stop, count=2000)
        assert c.reg_read(EIP) == stop
        assert c.reg_read(ESP) == stack + len(args)*4
        return c.reg_read(EAX)

    def acquire(self):
        self.cpu.reg_write(ESI, target)
        self.cpu.reg_write(EDI, end+8)
        assert self.run(0xf3f120) == 1 and self.get(end+12) == pixel
        self.put(pixel, 0x19abcdee)

    def finish(self):
        self.run(0xf3e8a0)

    def change(self, w=1280, h=1024):
        return self.run(0xf3e95f, 0xf3e964, (w, h))




@pytest.mark.parametrize('w,h', [(640, 480), (800, 600), (1024, 768), (1280, 1024), (1920, 1080)])
@pytest.mark.parametrize('control', [True, False])
def test_pending_draw(w, h, control):
    d = Draw(control=control)
    d.acquire()
    d.finish()
    assert d.get(depth) == 1 and d.get(target+28) == 1
    if control:
        with pytest.raises(UcError):
            d.change(w, h)
        assert d.cpu.reg_read(EIP) == 0xf3f0d4 and not d.cpu.reg_read(EAX)
        assert d.cpu.reg_read(ESI) == target and d.get(target) == 0
    else:
        assert d.change(w, h) == 1
        assert d.get(target+16) == w and d.get(target+20) == h
        assert d.events[:4] == [('lock', colour), ('unlock', colour),
                                 ('unbind', device), ('release', colour)]
        assert not d.get(depth)
        d.acquire()
        d.finish()
        assert d.change(800, 600) == 1


@pytest.mark.parametrize('nested', [0, 1, 2])
@pytest.mark.parametrize('route', ['batch', 'finished', 'battle', 'fallback', 'engine', 'lost', 'lost_copy'])
def test_ownership(nested, route):
    d = Draw(refuse=route == 'fallback')
    d.put(0x89441c, int(route in ('battle', 'lost_copy')))
    d.put(0xf440d0, int(route == 'engine'))
    d.acquire()
    for _ in range(nested):
        d.acquire()
    for count in range(nested+2, 1, -1):
        old = list(d.events)
        assert d.change() == 0 and d.events == old
        assert d.get(depth) == count and d.get(target) and d.get(depth+8) == pixel
        d.finish()
    if route == 'finished':
        d.finish()
    if route.startswith('lost'):
        d.put(0xf44064, 1)
    assert d.change() == 1
    obj = stage if route in ('fallback', 'battle', 'lost_copy') else colour
    assert [e for e in d.events if e[0] in ('lock', 'unlock')] == [('lock', obj), ('unlock', obj)]
    assert d.events.index(('unlock', obj)) < d.events.index(('release', obj))
    assert d.events.count(('upload', device)) == int(route in ('fallback', 'battle'))
    assert d.events.count(('refused', colour)) == int(route == 'fallback')
    assert not d.get(depth) and not d.get(depth+8)
    assert d.change() == 1
    assert d.events.count(('unlock', obj)) == 1


def test_lost_reset_recovery():
    d = Draw(fail=True)
    d.acquire()
    d.finish()
    assert d.change() == 0
    assert not any(d.get(k) for k in (target, target+4, depth, depth+4, depth+8))
    d.fail = False
    assert d.change(1920, 1080) == 1
    d.acquire()
    d.finish()
    assert d.change() == 1
    assert d.events.count(('reset', device)) == 3
    assert d.events.count(('unlock', colour)) == 2


def test_reset_callback():
    d = Draw(reenter=True)
    assert d.change() == 1 and d.get(end+16) == 0
    assert d.events.count(('reset', device)) == 1


@pytest.mark.parametrize('site', [0xf3e1e2, 0xf3e231])
def test_shutdown(site):
    d = Draw()
    d.acquire()
    d.finish()
    d.run(site, site+5)
    assert d.events.count(('unlock', colour)) == 1
    assert d.events.index(('unlock', colour)) < d.events.index(('release', colour))
    assert not d.get(0xf44090) and not d.get(depth)


def test_both_acquisitions_refused():
    d = Draw(refuse='both')
    d.cpu.reg_write(ESI, target)
    d.cpu.reg_write(EDI, end+8)
    assert d.run(0xf3f120) == 0 and not d.get(depth)
    assert d.change() == 1
    assert not any(k == 'unlock' for k, obj in d.events)
    d.refuse = False
    d.acquire()
    d.finish()
    assert d.change() == 1
    assert sum(k == 'unlock' for k, obj in d.events) == 1


def test_missing_owner():
    d = Draw()
    d.acquire()
    d.finish()
    d.put(target, 0)
    assert d.change() == 0 and d.get(depth) == 1
    d.put(target, colour)
    assert d.change() == 1 and d.events.count(('unlock', colour)) == 1
