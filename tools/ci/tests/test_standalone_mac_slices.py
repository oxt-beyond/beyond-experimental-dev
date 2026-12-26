# Copyright (C) 2026 OXT-Beyond contributors.
#
# This file is part of OXT-Beyond.
#
# OXT-Beyond is free software; you can redistribute it and/or modify it under
# the terms of the GNU General Public License v3 as published by the Free
# Software Foundation.
#
# OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
# WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
# FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
# details.
#
# You should have received a copy of the GNU General Public License
# along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.

"""How a universal Mac program is put together: what macOS refuses to sign
(binfmt.universal_problems), and the engine with a longer first slice that
standalone_check.py makes a second Mac standalone of (page_end_runtime). On
small programs made here; no engine is needed.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import struct
import sys
import tempfile
import unittest

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, CI)
sys.path.insert(0, os.path.join(os.path.dirname(CI), 'oxt'))

import binfmt  # noqa: E402
import standalone_check as sc  # noqa: E402

X86_64, ARM64, I386 = 0x01000007, 0x0100000c, 7
PAGE = 0x4000


def segment(name, offset, size, wide=True):
    """The load command of a segment that is at offset in the file."""
    return struct.pack('<II16s', 0x19 if wide else 0x1, 72 if wide else 56, name.encode('ascii')) + (
        struct.pack('<QQQQ', offset, size + -size % PAGE, offset, size) if wide else
        struct.pack('<IIII', offset, size + -size % PAGE, offset, size)) + bytes(16)


def make_slice(cpu, size, signature=640, mark=b'\xaa'):
    """A thin program of size bytes: code, and a __LINKEDIT of 1,024 bytes
    that ends with its code signature."""
    wide = cpu != I386
    linkedit = size - 1024
    commands = [segment('__TEXT', 0, linkedit, wide), segment('__LINKEDIT', linkedit, 1024, wide),
                struct.pack('<IIII', 0x1d, 16, size - signature, signature)]
    head = struct.pack('<IIIIIII', 0xfeedfacf if wide else 0xfeedface, cpu, 3, 2, len(commands),
                       sum(len(one) for one in commands), 0) + (bytes(4) if wide else b'')
    return (head + b''.join(commands)).ljust(size, mark)


def make_universal(*slices, **how):
    """A universal program of (cpu, bytes): gaps are the empty bytes before
    each slice but the first, as many as its alignment asks for by default."""
    align, gaps = how.get('align', 14), how.get('gaps')
    out = bytearray(PAGE)
    struct.pack_into('>II', out, 0, 0xcafebabe, len(slices))
    for i, (cpu, data) in enumerate(slices):
        if i:
            out += bytes(-len(out) % (1 << align) if gaps is None else gaps[i - 1])
        struct.pack_into('>5I', out, 8 + 20 * i, cpu, 3, len(out), len(data), align)
        out += data
    return bytes(out)


def number_at(data, name):
    """(where the segment __LINKEDIT or the signature is, its size)"""
    for order, cmd, o in binfmt.load_commands(data):
        if name == 'signature' and cmd == binfmt.LC_CODE_SIGNATURE:
            return struct.unpack_from(order + 'II', data, o + 8)
        if cmd == binfmt.LC_SEGMENT_64 and data[o + 8:o + 24].rstrip(b'\0') == name.encode('ascii'):
            return struct.unpack_from(order + 'QQ', data, o + 40)


class WhatMacOSRefuses(unittest.TestCase):
    INTEL, ARM = (X86_64, make_slice(X86_64, 5000)), (ARM64, make_slice(ARM64, 7000))

    def test_a_good_program(self):
        self.assertEqual(binfmt.universal_problems(make_universal(self.INTEL, self.ARM)), [])

    def test_a_first_slice_that_ends_with_a_page(self):
        intel = (X86_64, make_slice(X86_64, PAGE))
        self.assertEqual(binfmt.universal_problems(make_universal(intel, self.ARM)), [])
        # what the deployer made of it: a whole empty page more
        self.assertEqual(binfmt.universal_problems(make_universal(intel, self.ARM, gaps=[PAGE])),
                         ['arm64 has 16384 bytes of empty space before it, and 16384 are too many'])

    def test_the_alignment_is_the_limit(self):
        intel, arm = (X86_64, make_slice(X86_64, 4096)), self.ARM
        self.assertEqual(binfmt.universal_problems(make_universal(intel, arm, align=12)), [])
        self.assertEqual(binfmt.universal_problems(make_universal(intel, arm, align=12, gaps=[4096])),
                         ['arm64 has 4096 bytes of empty space before it, and 4096 are too many'])

    def test_a_slice_that_begins_between_two_pages(self):
        self.assertEqual(binfmt.universal_problems(make_universal(self.INTEL, self.ARM, gaps=[8])),
                         ['arm64 begins at %d, which is no multiple of 16384' % (PAGE + 5000 + 8)])

    def test_something_between_two_slices(self):
        data = bytearray(make_universal(self.INTEL, self.ARM))
        data[PAGE + 5000 + 100] = 1
        self.assertEqual(binfmt.universal_problems(bytes(data)), ['the space before arm64 is not empty'])

    def test_something_after_the_last_slice(self):
        self.assertEqual(binfmt.universal_problems(make_universal(self.INTEL, self.ARM) + bytes(16)),
                         ['16 bytes follow the last slice'])

    def test_a_slice_that_goes_on_after_its_linkedit(self):
        self.assertEqual(binfmt.universal_problems(make_universal((X86_64, self.INTEL[1] + bytes(16)), self.ARM)),
                         ['x86_64 is 5016 bytes long, and its __LINKEDIT ends at 5000'])

    def test_a_32_bit_slice(self):
        self.assertEqual(binfmt.universal_problems(make_universal((I386, make_slice(I386, 5000)), self.INTEL)), [])
        self.assertEqual(binfmt.universal_problems(make_universal((I386, make_slice(I386, 5000) + b'\0'), self.INTEL)),
                         ['i386 is 5001 bytes long, and its __LINKEDIT ends at 5000'])

    def test_a_thin_program_has_no_slices_to_put_together(self):
        self.assertEqual(binfmt.universal_problems(self.ARM[1]), [])
        self.assertEqual(binfmt.macho_slices(self.ARM[1]), [(None, 0, 7000)])


class ALongerFirstSlice(unittest.TestCase):
    def test_only_the_first_slice_grows(self):
        intel, arm = make_slice(X86_64, 5000), make_slice(ARM64, 7000, mark=b'\xbb')
        data = make_universal((X86_64, intel), (ARM64, arm))
        for more in (0, 16, PAGE - 5000, PAGE - 5000 + 16, 3 * PAGE):
            longer = sc.with_first_slice_longer(data, more)
            self.assertEqual(binfmt.universal_problems(longer), [], more)
            (_, start, size), (_, second, second_size) = binfmt.macho_slices(longer)
            self.assertEqual((start, size), (PAGE, 5000 + more))
            self.assertEqual(longer[second:second + second_size], arm)
            first = longer[start:start + size]
            self.assertEqual(number_at(first, '__LINKEDIT'), (5000 - 1024, 1024 + more))
            self.assertEqual(number_at(first, 'signature'), (5000 - 640, 640 + more))
            # the rest of it, after the header and its commands
            self.assertEqual(first[200:], intel[200:] + bytes(more))
        self.assertEqual(sc.with_first_slice_longer(data, 0), data)

    def test_the_runtime_that_ends_with_a_page(self):
        # what the deployer adds to each slice: whole pages
        def deployed(data):
            slices = [(cpu, data[o:o + n]) for cpu, o, n in binfmt.macho_slices(data)]
            return make_universal(*[(cpu, make_slice(cpu, len(one) + 2 * PAGE)) for cpu, one in slices])

        with tempfile.TemporaryDirectory() as work:
            runtime = os.path.join(work, 'Standalone.app')
            exe = os.path.join(runtime, *sc.MAC_EXE.split('/'))
            os.makedirs(os.path.dirname(exe))
            data = make_universal((X86_64, make_slice(X86_64, 5000)), (ARM64, make_slice(ARM64, 7000)))
            with open(exe, 'wb') as f:
                f.write(data)
            standalone = os.path.join(work, 'standalone')
            with open(standalone, 'wb') as f:
                f.write(deployed(data))
            app, more = sc.page_end_runtime(runtime, standalone, work)
            self.assertEqual(more, PAGE - 5000)
            longer = binfmt.read_file(os.path.join(app, *sc.MAC_EXE.split('/')))
            _, start, size = binfmt.macho_slices(deployed(longer))[0]
            self.assertEqual((start + size) % PAGE, 0)
            self.assertEqual(binfmt.read_file(exe), data, 'the runtime itself is left as it was')

    def test_an_engine_of_one_slice(self):
        with tempfile.TemporaryDirectory() as work:
            standalone = os.path.join(work, 'standalone')
            with open(standalone, 'wb') as f:
                f.write(make_slice(ARM64, 7000))
            self.assertIsNone(sc.page_end_runtime(os.path.join(work, 'no.app'), standalone, work))


if __name__ == '__main__':
    unittest.main()
