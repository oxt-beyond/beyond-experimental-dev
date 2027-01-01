#!/usr/bin/env python3
"""Branch only, a try: does the memory go on growing while a field is typed in on Windows,
and if so, in which part of it.

usage: long_typing.py ROUNDS ENGINE... (each does each case for so many rounds)"""
import collections
import ctypes
import os
import sys
import tempfile
from ctypes import wintypes as w

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
sys.path.insert(0, HERE)
import where_memory_goes as more  # noqa: E402
import window_leak_check as wlc  # noqa: E402


class Region(ctypes.Structure):
    _fields_ = [('base', ctypes.c_void_p), ('allocation', ctypes.c_void_p), ('protect_then', w.DWORD),
                ('partition', w.WORD), ('size', ctypes.c_size_t), ('state', w.DWORD), ('protect', w.DWORD), ('type', w.DWORD)]


class Regions(wlc.Windows):
    """Counts, and looks where the memory is"""
    def __init__(self, at):
        super().__init__()
        self.at, self.seen, self.rounds = at, {}, 0
        self.kernel.VirtualQueryEx.argtypes = [w.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t]
        self.kernel.VirtualQueryEx.restype = ctypes.c_size_t
        self.kernel.ReadProcessMemory.argtypes = [w.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p]

    def read(self, address, size):
        data = ctypes.create_string_buffer(size)
        got = ctypes.c_size_t()
        if not self.kernel.ReadProcessMemory(self.handle, address, data, size, ctypes.byref(got)):
            return b''
        return data.raw[:got.value]

    def regions(self):
        """The private memory that is there, by the place it was reserved at"""
        found, address, r = collections.OrderedDict(), 0, Region()
        while self.kernel.VirtualQueryEx(self.handle, address, ctypes.byref(r), ctypes.sizeof(r)):
            if r.state == 0x1000 and r.type == 0x20000:
                found[r.allocation] = found.get(r.allocation, 0) + r.size
            address = (r.base or 0) + r.size
            if address >= 2 ** 47:
                break
        return found

    def kind(self, allocation):
        head = self.read(allocation, 64)
        if b'\xee\xff\xee\xff' in head[:24]:
            return 'heap'
        return 'other ' + head[:16].hex()

    def count(self):
        self.rounds += 1
        counts = super().count()
        if self.rounds in self.at:
            self.seen[self.rounds] = {a: (size, self.kind(a)) for a, size in self.regions().items()}
        return counts


def main():
    rounds, times = int(sys.argv[1]), 50
    with open(wlc.SCRIPT, encoding='utf-8') as f:
        text = f.read()
    folder = tempfile.mkdtemp()
    wlc.SCRIPT = os.path.join(folder, 'more.livecodescript')
    with open(wlc.SCRIPT, 'w', encoding='utf-8', newline='\n') as f:
        f.write(text + more.MORE)
    wlc.SECONDS = 300
    for name in ('TypedPut', 'Typed', 'TypedKept'):
        for engine in sys.argv[2:]:
            counter = Regions((rounds // 2, rounds))
            counts, problem = wlc.rounds_of(engine, name, times, rounds, counter)
            print('%-10s %s %s' % (name, engine, problem or ''), flush=True)
            print('   KB: ' + ' '.join('%.0f' % c['KB'] for c in counts), flush=True)
            if len(counter.seen) < 2:
                continue
            first, last = counter.seen[rounds // 2], counter.seen[rounds]
            grown = sorted(((size - first.get(a, (0, ''))[0], a, size, kind) for a, (size, kind) in last.items()), reverse=True)
            gone = sum(size for a, (size, kind) in first.items() if a not in last)
            by_kind = collections.Counter()
            for more_now, _, _, kind in grown:
                by_kind[kind.split()[0]] += more_now / 1024
            print('   more in the second half, KB: %s, gone %d' % (dict(by_kind), gone / 1024), flush=True)
            for more_now, a, size, kind in grown[:6]:
                if more_now > 0:
                    print('   %6d KB more at %x, of %d KB, %s' % (more_now / 1024, a, size / 1024, kind), flush=True)


if __name__ == '__main__':
    main()
