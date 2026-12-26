#!/usr/bin/env python3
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

"""Fuzzes what the engine reads from files that other people make:
HyperCard stacks (bare, BinHex, MacBinary and AppleSingle), the resource
forks beside them (Name.rsrc and AppleDouble's ._Name), pictures (PNG,
GIF and JPEG, and the engine's own BMP, XBM, XPM, XWD and NetPBM
readers), and the engine's own stack files (oxtstack: the formats before
7.0, .rev, and after, .livecode and .oxtstack). Each case is a seed file
with a few random changes, opened by an engine of its own with no UI
(tools/ci/fuzz_import_loader.livecodescript, which imports or opens the
stack and reads every card, picture and field of it, or decodes the
picture). A crash or a hang there is one a damaged or hostile file can
cause on a user's machine.

  python3 tools/ci/fuzz_import.py --bin DIR [--minutes M] [--jobs N]
      [--out DIR] [--seed TEXT] [--timeout S]
      [--kinds stack,fork,image,oxtstack] [--cases N] [--memory GIB]

--bin is a build output folder (linux-<arch>-bin) with the standalone
engine in it. A case is a CRASH when the engine ends on a signal: killed by
it, or saying so itself ("exiting on signal N", or "Got SIGIOT" for an
abort), as its signal handler ends it (engine/src/dsklnx.cpp). It is a HANG
when the engine has not ended after --timeout seconds, and has still not
ended when the case is run again with four times as long (a case that then
ends was only slow, and is counted as that). It is a BAD EXIT when the
engine ends with any exit status but 0 on its own: the loader quits with 0
whatever the file, so the engine stopped short of it (as one that cannot
start does, exit status 127 when a library it needs is missing, which must
never count as a case that passed). A crash or a bad exit is run once more,
to say whether it repeats. Every finding is kept in --out: the file that
caused it (for a resource fork, the fork; the stack beside it is the seed's
own), and a .txt with its seed file, how the engine ended and what it
printed. Each case is written into a folder of its own, emptied first: the
importer reads a bare stack's resource fork from beside it
(MCHcstak::readsidecarresources), so a fork an earlier case left there
would be read with the next stack, and a crash it caused kept without it.
Before the workers start, the engine is run once on a picture that is not
changed, and must run the loader to its end: if it does not, the fuzzing
cannot run. Each engine has --memory GiB of address space (2 by default;
on Linux, as macOS has no such limit), so that a file that asks for more
memory than that is refused by the engine when its allocation fails, as on
a smaller machine, rather than the system ending some process to make room
(and a crash then is a fault in how the engine copes). The run's seed (--seed, else a new one) is printed: with it
and a case's worker and number, the case can be made again. Each worker stops at
the end of --minutes, or after --cases cases. Exit status 0 when nothing
was found, 1 when something was, 2 when the fuzzing cannot run (no engine,
an engine that does not run the loader, no loader, no seeds).

Fuzzing in this way found the four crash causes of HyperCard import fixed
in OXT-Beyond #694 (December 2026): a style length of 1, a button with no
text, two picture rectangles far apart, and a picture of more than 4 GiB.
Then, in the picture readers: a JPEG cut short read past the end of its
buffer, a BMP's colour count hung the engine, the line reader of XBM and
XPM wrote past its buffer at the end of a file, an RLE BMP with no colour
table looked its colours up in none, the GIF reader was told it had read
what it asked for at the end of a file (it hung or crashed), and the RLE
compressor the engine keeps pictures in overran its buffer for a picture
over 524,256 pixels wide, read its planes of bits through nil when there
was no memory for them (a BMP 67 million pixels high, with the engine
given 2 GiB), and wrote them far past their buffer when they were more
than 4 GB between them, which a BMP of 120 bytes can ask for
(tests/lcs-input-files/damaged-images, engine/test/test_irle.cpp). Then a
PGM or PPM whose highest value is 0 hung the engine, which divided by it.
The readers were read for more like it then, and fuzzed by themselves:
what they did with damaged BMP, XBM, XPM and XWD pictures that no case
here had met is in the same folder, and the formats that had no seed (BMP
of 4, 16 and 32 bits, with bit fields and RLE4, and XWD) have one since.
And in the engine's own stack files (December 2026, fuzzed by hand before
they were a kind here): a property set's index past the sets made
billions of them, a stack's bitmap effects were read as a control's, a
set that was not an array was copied as one, an unnamed set was looked
for where a named one came first, an array key that could not be read
was used, and old compact field text and a style past its paragraph read
freed memory or past the text (tests/lcs-input-files/damaged-stacks,
engine/test/test_stackfile.cpp).
The fuzz workflow (.github/workflows/fuzz.yml) runs it every night on
main's newest Linux build. Only the Python 3 standard library is used.
"""

import argparse
import os
import random
import shutil
import struct
import subprocess
import sys
import tempfile
import threading
import time

CI = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(CI))
LOADER = os.path.join(CI, 'fuzz_import_loader.livecodescript')
HYPERCARD = os.path.join('tests', 'lcs-input-files', 'hypercard')
KINDS = ('stack', 'fork', 'image', 'oxtstack')

# The stack each resource fork is put beside, as the tests use them
# (tests/lcs-input-files/hypercard/make-forks.py): AddColor's colours are
# for TestButtonProperties' buttons, and the other forks were made beside
# TestCardsBackgrounds
FORK_STACK = 'TestCardsBackgrounds.stack'
ADDCOLOR_STACK = 'TestButtonProperties.stack'

# What the stack kind starts from: the HyperCard files the import tests
# read, in each form the importer takes as a stack, with the damaged stacks
# of #694 and the game; MacBinary and AppleSingle files hold a stack too
STACK_FOLDERS = ('', 'damaged', 'games', 'forks')
STACK_ENDINGS = ('.stack', '.hqx', '.applesingle', '.macbinary')
FORK_ENDINGS = ('.rsrc', '.appledouble')

# What the oxtstack kind starts from: stack files of the engine's own in
# the repository, in the formats before 7.0 (.rev) and after (.livecode),
# small enough to be read many times a minute, and the damaged stacks the
# engine tests open (each a change from a crash, which a few more changes
# may take somewhere else)
OXT_STACK_FILES = (
    'lcidlc/test_harness.rev',
    'revzip/revziptest.rev',
    'revxml/revxmltest.rev',
    'ide/Documentation/rev/Color Names Reference.rev',
    'engine/library_test.livecode',
    'engine/widget_test.livecode',
    'ide/Plugins/Quick Dictionary.livecode',
)
OXT_STACK_FOLDER = os.path.join('tests', 'lcs-input-files', 'damaged-stacks')
OXT_STACK_ENDINGS = ('.rev', '.livecode', '.oxtstack')

# The pictures the engine tests read (the JPEGs with colour profiles take
# the colour management path too)
IMAGE_FILES = (
    'tests/lcs-input-files/tiny.png',
    'tests/lcs-input-files/tiny.gif',
    'tests/lcs-input-files/tiny.jpg',
    'tests/lcs-input-files/colour/srgb.jpg',
    'tests/lcs-input-files/colour/p3.jpg',
    'tests/lcs-input-files/colour/romm-v4.jpg',
    'tests/lcs-input-files/colour/untagged.jpg',
    'tests/lcs/core/engine-lcb/_test_image.png',
)

# Values that sit on the edges of the sizes and counts a reader trusts
INTERESTING = (b'\x00\x00\x00\x00', b'\xff\xff\xff\xff', b'\x7f\xff\xff\xff', b'\x80\x00\x00\x00',
               b'\x00\x00\x00\x01', b'\x00\x00\xff\xff', b'\x00\x01\x00\x00', b'\xff\xfe', b'\x7f\xff',
               b'\x80\x00', b'\x00\x00', b'\xff\xff', b'\x00\x00\x00\x10', b'\x00\x00\x10\x00', b'\xff',
               b'\x00', b'\x7f', b'\x80', b'\x01')

CRASH_WORDS = ('exiting on signal', 'Got SIGIOT')

# How a case can end that is a finding: kept, and failing the run
FINDINGS = ('crash', 'exit', 'hang')

# The picture the engine is run on before the workers start (one of
# made_images, so in every checkout), which it must read to the end
CHECK_IMAGE = 'made/binary.pbm'

# Findings kept on disk (all are counted): enough to see each fault, not
# so many that one common fault fills the runner's disk
KEEP = 40

# What a report says the run again of a crash or a bad exit did: (when it
# ended otherwise, when it ended the same)
AGAIN = {'crash': ('it did not crash', 'the same'), 'exit': ('it did not end so', 'the same')}


def _bmp(width, height, bits, pixels, palette=b'', compression=0, masks=()):
    """A Windows bitmap: the file header, a BITMAPINFOHEADER, the palette
    and the pixel rows (bottom up, each padded to 4 bytes by the caller).
    With masks (the bits of red, of green and of blue), those are between
    the header and the palette, and the compression is 3."""
    fields = b''.join(struct.pack('<I', mask) for mask in masks)
    offset = 14 + 40 + len(fields) + len(palette)
    info = struct.pack('<IiiHHIIiiII', 40, width, height, 1, bits, 3 if masks else compression, len(pixels),
                       2835, 2835, len(palette) // 4, 0)
    return b'BM' + struct.pack('<IHHI', offset + len(pixels), 0, 0, offset) + info + fields + palette + pixels


def _xwd(width, height, bits, line, pixels, colours=()):
    """What the X tool xwd writes of a window: 25 numbers, the window's
    name, the colours (red, green and blue, of 16 bits each) and the rows,
    of line bytes each."""
    name = b'fz\0'
    header = struct.pack('>25I', 100 + len(name), 7, 1 if bits == 1 else 2, bits, width, height, 0, 1, 32, 1, 32,
                         bits, line, 4, 0xff0000, 0xff00, 0xff, 8, 256, len(colours), width, height, 0, 0, 0)
    table = b''.join(struct.pack('>IHHHBB', index, red, green, blue, 7, 0)
                     for index, (red, green, blue) in enumerate(colours))
    return header + name + table + pixels


def made_images():
    """[(name, bytes)]: small pictures in the formats the engine reads with
    readers of its own, which no test file has (made here, byte by byte)."""
    two_colours = b'\x00\x00\xff\x00' + b'\xff\x00\x00\x00'
    return [
        ('made/rgb.bmp', _bmp(2, 2, 24, b'\x00\x00\xff\x00\xff\x00\x00\x00' + b'\xff\x00\x00\xff\xff\xff\x00\x00')),
        ('made/indexed.bmp', _bmp(2, 2, 8, b'\x00\x01\x00\x00' + b'\x01\x00\x00\x00', two_colours)),
        ('made/mono.bmp', _bmp(8, 2, 1, b'\xaa\x00\x00\x00' + b'\x55\x00\x00\x00', two_colours)),
        # RLE8: two pixels of 1, the end of a line, then two pixels given
        # absolutely (escape 0, count 3, padded to a word), the end
        ('made/rle8.bmp', _bmp(4, 2, 8, b'\x02\x01\x00\x00' + b'\x00\x03\x00\x01\x00\x00' + b'\x00\x01',
                               two_colours, compression=1)),
        ('made/four.bmp', _bmp(3, 2, 4, b'\x01\x00\x00\x00' + b'\x10\x10\x00\x00', two_colours)),
        # RLE4: a run of three, the end of a line, then a step of one pixel
        # to the right and a run of two, the end
        ('made/rle4.bmp', _bmp(4, 2, 4, b'\x03\x01\x00\x00' + b'\x00\x02\x01\x00\x02\x10' + b'\x00\x01',
                               two_colours, compression=2)),
        ('made/deep.bmp', _bmp(2, 2, 32, bytes(range(16)))),
        ('made/fields16.bmp', _bmp(2, 2, 16, b'\x00\xf8\xe0\x07' + b'\x1f\x00\xff\xff',
                                   masks=(0xf800, 0x7e0, 0x1f))),
        ('made/fields32.bmp', _bmp(2, 1, 32, bytes(range(8)), masks=(0xff, 0xff00, 0xff0000))),
        ('made/mono.xwd', _xwd(8, 2, 1, 4, b'\xaa\x00\x00\x00' + b'\x55\x00\x00\x00')),
        ('made/colours.xwd', _xwd(3, 2, 8, 4, b'\x00\x01\x00\x00' + b'\x01\x00\x01\x00',
                                  ((0xffff, 0, 0), (0, 0, 0xffff)))),
        ('made/deep.xwd', _xwd(2, 2, 32, 8, bytes(range(16)))),
        ('made/picture.xbm', b'#define fz_width 8\n#define fz_height 2\n'
                             b'static unsigned char fz_bits[] = {\n   0x81, 0x7e};\n'),
        # (the reader knows "none" in lower case only: with "None" here, which
        # is what most programs write, no case got as far as the pixels)
        ('made/picture.xpm', b'/* XPM */\nstatic char *fz[] = {\n"3 2 2 1",\n"a c #FF0000",\n"b c none",\n'
                             b'"aba",\n"bab"};\n'),
        ('made/ascii.pbm', b'P1\n# a comment\n3 2\n1 0 1\n0 1 0\n'),
        ('made/binary.pbm', b'P4\n8 2\n\x81\x7e'),
        ('made/ascii.pgm', b'P2\n2 2\n255\n0 64\n128 255\n'),
        ('made/binary.pgm', b'P5\n2 2\n255\n\x00\x40\x80\xff'),
        ('made/ascii.ppm', b'P3\n2 1\n255\n255 0 0 0 0 255\n'),
        ('made/binary.ppm', b'P6\n2 1\n255\n\xff\x00\x00\x00\x00\xff'),
    ]


def seeds(repo):
    """{kind: [(name, bytes)]}: the files each kind of case starts from."""
    found = {kind: [] for kind in KINDS}
    hypercard = os.path.join(repo, HYPERCARD)
    for sub in STACK_FOLDERS:
        folder = os.path.join(hypercard, sub)
        if not os.path.isdir(folder):
            continue
        for name in sorted(os.listdir(folder)):
            path = os.path.join(folder, name)
            if name.endswith(STACK_ENDINGS):
                kind = 'stack'
            elif sub == 'forks' and name.endswith(FORK_ENDINGS):
                kind = 'fork'
            else:
                continue
            if os.path.isfile(path):
                with open(path, 'rb') as f:
                    found[kind].append(((sub + '/' + name) if sub else name, f.read()))
    for rel in IMAGE_FILES:
        path = os.path.join(repo, rel)
        if os.path.isfile(path):
            with open(path, 'rb') as f:
                found['image'].append((rel, f.read()))
    found['image'].extend(made_images())
    for rel in OXT_STACK_FILES:
        path = os.path.join(repo, rel)
        if os.path.isfile(path):
            with open(path, 'rb') as f:
                found['oxtstack'].append((rel, f.read()))
    folder = os.path.join(repo, OXT_STACK_FOLDER)
    if os.path.isdir(folder):
        for name in sorted(os.listdir(folder)):
            path = os.path.join(folder, name)
            if name.endswith(OXT_STACK_ENDINGS) and os.path.isfile(path):
                with open(path, 'rb') as f:
                    found['oxtstack'].append(('damaged-stacks/' + name, f.read()))
    return found


def mutate(rng, data):
    """A copy of data with one to eight random changes: a bit flipped, an
    edge value written over bytes, a byte set, bytes taken out or put in,
    a block copied elsewhere, or the end cut off."""
    d = bytearray(data)
    for _ in range(rng.randint(1, 8)):
        if not d:
            break
        r = rng.random()
        if r < 0.35:
            i = rng.randrange(len(d))
            d[i] ^= 1 << rng.randrange(8)
        elif r < 0.6:
            v = rng.choice(INTERESTING)
            i = rng.randrange(len(d))
            if rng.random() < 0.6:
                i &= ~3
            d[i:i + len(v)] = v
        elif r < 0.75:
            d[rng.randrange(len(d))] = rng.randrange(256)
        elif r < 0.82:
            i = rng.randrange(len(d))
            del d[i:min(len(d), i + rng.randint(1, 64))]
        elif r < 0.88:
            i = rng.randrange(len(d))
            d[i:i] = bytes(rng.randrange(256) for _ in range(rng.randint(1, 16)))
        elif r < 0.93:
            i = rng.randrange(len(d))
            j = rng.randrange(len(d))
            n = rng.randint(4, 64)
            d[j:j + n] = d[i:i + n]
        else:
            d = d[:rng.randrange(1, len(d) + 1)]
    return bytes(d)


def write_case(folder, kind, seed_name, data, stacks):
    """Writes a case into folder, made empty first, so that it holds only
    this case: its file for the engine to open (the returned path), and for
    a resource fork the stack it is beside. (The importer reads a bare
    stack's fork from beside it, MCHcstak::readsidecarresources: one an
    earlier case left would be read with this one's stack.)"""
    if os.path.isdir(folder):
        shutil.rmtree(folder)
    os.makedirs(folder)
    if kind in ('stack', 'oxtstack'):
        ending = os.path.splitext(seed_name)[1]
        path = os.path.join(folder, 'case' + ending)
        with open(path, 'wb') as f:
            f.write(data)
        return path
    if kind == 'image':
        path = os.path.join(folder, 'case.picture')
        with open(path, 'wb') as f:
            f.write(data)
        return path
    path = os.path.join(folder, 'case.stack')
    with open(path, 'wb') as f:
        f.write(stacks[ADDCOLOR_STACK if 'AddColor' in seed_name else FORK_STACK])
    sidecar = os.path.join(folder, '._case.stack') if seed_name.endswith('.appledouble') else path + '.rsrc'
    with open(sidecar, 'wb') as f:
        f.write(data)
    return path


def engine_command(engine, loader, kind, path, memory=0, platform=sys.platform):
    """The command that runs one case: the engine with no UI and the loader,
    with at most memory GiB of address space when memory is above 0 (set
    by a shell that then becomes the engine: preexec_fn is not safe with
    the workers' threads). On Linux only, the fuzzer's own platform: macOS
    has no such limit (its shell's ulimit -v says "cannot modify limit"
    and runs nothing), so there, as when this script's tests run on a Mac,
    the engine runs without one."""
    command = [engine, '-ui', loader, kind, path]
    if memory > 0 and platform.startswith('linux'):
        command = ['/bin/sh', '-c', 'ulimit -v %d && exec "$@"' % int(memory * 1024 * 1024), 'engine'] + command
    return command


def run_case(engine, loader, kind, path, timeout, env, cwd, memory=0):
    """(how it ended, exit status or None, what it printed): 'crash' when
    it ended on a signal, 'hang' when it ran past timeout, 'exit' when it
    ended with a status but 0 (which the loader never gives), else 'ok'."""
    try:
        r = subprocess.run(engine_command(engine, loader, kind, path, memory), stdin=subprocess.DEVNULL,
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=timeout,
                           env=env, cwd=cwd)
    except subprocess.TimeoutExpired as e:
        return 'hang', None, (e.output or b'').decode('latin-1')
    out = r.stdout.decode('latin-1')
    if r.returncode < 0 or any(w in out for w in CRASH_WORDS):
        return 'crash', r.returncode, out
    if r.returncode != 0:
        return 'exit', r.returncode, out
    return 'ok', r.returncode, out


def check_engine(engine, loader, folder, timeout, memory=0):
    """None when the engine runs the loader to its end on a picture that
    is not changed (it ends with exit status 0, having written what the
    picture's import gave), else why not, with what it printed."""
    home = os.path.join(folder, 'home')
    os.makedirs(home, exist_ok=True)
    path = write_case(os.path.join(folder, 'case'), 'image', CHECK_IMAGE, dict(made_images())[CHECK_IMAGE], {})
    result, status, output = run_case(engine, loader, 'image', path, timeout, dict(os.environ, HOME=home), folder,
                                      memory)
    if result == 'ok' and any(line.startswith('result') for line in output.splitlines()):
        return None
    how = {'ok': 'it ended without running the loader', 'crash': 'it crashed',
           'exit': 'it could not start, or stopped short', 'hang': 'it had not ended after %g s' % timeout}[result]
    return ('the engine did not run the loader on %s: %s (exit status %s); it printed:\n%s'
            % (CHECK_IMAGE, how, status, output[-3000:].rstrip() or '(nothing)'))


class Fuzzer:
    """The run: its workers share the counts and the findings."""

    def __init__(self, engine, loader, found, kinds, out, seed, timeout, deadline, cases, work, memory=0):
        self.engine, self.loader, self.seeds, self.kinds = engine, loader, found, kinds
        self.out, self.seed, self.timeout, self.deadline, self.cases = out, seed, timeout, deadline, cases
        self.work, self.memory = work, memory
        self.stacks = {name: data for name, data in found['stack'] if name in (FORK_STACK, ADDCOLOR_STACK)}
        self.lock = threading.Lock()
        self.counts = {kind: {'cases': 0, 'crash': 0, 'exit': 0, 'hang': 0, 'slow': 0} for kind in kinds}
        self.findings = []
        self.errors = []

    def worker(self, index):
        try:
            self._work(index)
        except Exception as e:                           # noqa: BLE001 (reported, and fails the run)
            with self.lock:
                self.errors.append('worker %d: %s: %s' % (index, type(e).__name__, e))

    def _work(self, index):
        rng = random.Random('%s:%d' % (self.seed, index))
        folder = os.path.join(self.work, 'w%d' % index)
        home = os.path.join(folder, 'home')
        cases = os.path.join(folder, 'case')
        os.makedirs(home)
        # Its own home, so that nothing the engine writes there (its
        # preferences) is shared between workers or left in the runner's
        env = dict(os.environ, HOME=home)
        number = 0
        while time.time() < self.deadline and (self.cases is None or number < self.cases):
            number += 1
            kind = rng.choice(self.kinds)
            seed_name, seed_data = rng.choice(self.seeds[kind])
            data = mutate(rng, seed_data)
            path = write_case(cases, kind, seed_name, data, self.stacks)
            result, status, output = run_case(self.engine, self.loader, kind, path, self.timeout, env, folder,
                                              self.memory)
            again = None
            if result == 'hang':
                result, status, output = run_case(self.engine, self.loader, kind, path, self.timeout * 4,
                                                  env, folder, self.memory)
                if result == 'ok':
                    result = 'slow'
                elif result != 'hang':
                    again = 'hang'                       # (this was the second run: the first had no end)
            elif result in ('crash', 'exit'):
                again = run_case(self.engine, self.loader, kind, path, self.timeout * 4, env, folder,
                                 self.memory)[0]
            with self.lock:
                self.counts[kind]['cases'] += 1
                if result != 'ok':
                    self.counts[kind][result] += 1
                if result in FINDINGS:
                    self.keep(index, number, kind, seed_name, data, result, status, output, again)

    def keep(self, index, number, kind, seed_name, data, result, status, output, again):
        """Records a finding, and below KEEP keeps its file and report."""
        name = '%s-%s-w%d-%d' % (result, kind, index, number)
        self.findings.append((name, kind, seed_name, result, status, again))
        if len(self.findings) > KEEP:
            return
        ending = os.path.splitext(seed_name)[1] or '.bin'
        with open(os.path.join(self.out, name + ending), 'wb') as f:
            f.write(data)
        with open(os.path.join(self.out, name + '.txt'), 'w') as f:
            f.write('kind: %s\nseed file: %s\n' % (kind, seed_name))
            f.write('run seed: %s, worker %d, case %d\n' % (self.seed, index, number))
            if result == 'hang':
                f.write('the engine had not ended after %g s, nor after %g s\n'
                        % (self.timeout, self.timeout * 4))
            else:
                f.write('%s; %s\n' % (
                    'the engine ended on a signal (exit status %s)' % status if result == 'crash' else
                    'the engine ended with exit status %s, which the loader never gives' % status,
                    'that was the second run: the first had not ended after %g s' % self.timeout
                    if again == 'hang' else 'run again: %s' % AGAIN[result][again == result]))
            if kind == 'fork':
                f.write('the file is the resource fork; the stack beside it was %s\n'
                        % (ADDCOLOR_STACK if 'AddColor' in seed_name else FORK_STACK))
            f.write('\nwhat the engine printed (the end of it):\n%s\n' % output[-3000:])

    def report(self):
        """The lines that say what the run did and found."""
        lines = []
        for kind in self.kinds:
            c = self.counts[kind]
            lines.append('%-5s %6d cases, %d crashes, %d bad exits, %d hangs, %d slow'
                         % (kind, c['cases'], c['crash'], c['exit'], c['hang'], c['slow']))
        for name, kind, seed_name, result, status, again in self.findings:
            how = 'no end' if result == 'hang' else 'exit status %s, %s' % (
                status, 'repeats' if again == result else 'after a run with no end' if again == 'hang'
                else 'did not repeat')
            lines.append('FOUND %s: %s from %s (%s)' % (name, 'bad exit' if result == 'exit' else result,
                                                         seed_name, how))
        if len(self.findings) > KEEP:
            lines.append('(the first %d findings are kept in the output folder)' % KEEP)
        return lines


def parse_args(argv):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--bin', required=True, help='the build output folder (linux-<arch>-bin)')
    ap.add_argument('--minutes', type=float, default=20.0, help='how long each worker fuzzes')
    ap.add_argument('--cases', type=int, help='at most this many cases for each worker')
    ap.add_argument('--jobs', type=int, default=os.cpu_count() or 1, help='workers, one engine each')
    ap.add_argument('--out', default='fuzz-findings', help='the folder for what is found')
    ap.add_argument('--seed', help='the run seed (default: a new one, printed)')
    ap.add_argument('--timeout', type=float, default=15.0, help='seconds before a case is a hang')
    ap.add_argument('--kinds', default=','.join(KINDS), help='the kinds of case: stack, fork, image, oxtstack')
    ap.add_argument('--memory', type=float, default=2.0,
                    help='GiB of address space for each engine (0: no limit; Linux only)')
    ap.add_argument('--repo', default=REPO, help='the checkout with the seed files')
    ap.add_argument('--loader', default=LOADER, help=argparse.SUPPRESS)
    args = ap.parse_args(argv)
    args.kinds = tuple(k for k in args.kinds.split(',') if k)
    return args


def main(argv=None):
    args = parse_args(sys.argv[1:] if argv is None else argv)
    engine = os.path.join(os.path.abspath(args.bin), 'standalone-community')
    problems = []
    if not os.access(engine, os.X_OK):
        problems.append('no standalone engine at %s' % engine)
    if not os.path.isfile(args.loader):
        problems.append('no loader at %s' % args.loader)
    bad = [k for k in args.kinds if k not in KINDS]
    if bad or not args.kinds:
        problems.append('kinds must be among %s, not %s' % (', '.join(KINDS), ','.join(args.kinds) or 'none'))
    found = seeds(args.repo)
    for kind in args.kinds:
        if kind in KINDS and not found[kind]:
            problems.append('no seed files for %s cases under %s' % (kind, args.repo))
    if 'fork' in args.kinds and not {FORK_STACK, ADDCOLOR_STACK} <= {n for n, _ in found['stack']}:
        problems.append('the stacks forks are put beside (%s, %s) are missing' % (FORK_STACK, ADDCOLOR_STACK))
    if args.jobs < 1 or args.timeout <= 0 or args.minutes < 0 or args.memory < 0:
        problems.append('--jobs must be at least 1, --timeout and --minutes above 0, and --memory not below 0')
    if problems:
        for p in problems:
            print('fuzz_import: %s' % p, file=sys.stderr)
        return 2

    seed = args.seed or '%x' % random.SystemRandom().getrandbits(48)
    os.makedirs(args.out, exist_ok=True)
    work = tempfile.mkdtemp(prefix='oxt-fuzz-')
    loader = os.path.abspath(args.loader)
    try:
        # (four times a case's time: it is the first engine the runner starts)
        why = check_engine(engine, loader, os.path.join(work, 'check'), args.timeout * 4, args.memory)
        if why:
            print('fuzz_import: %s' % why, file=sys.stderr)
            return 2
        print('fuzz_import: run seed %s, %d workers, %s, %s' % (
            seed, args.jobs, '%g minutes' % args.minutes if args.cases is None
            else 'at most %d cases each and %g minutes' % (args.cases, args.minutes),
            ', '.join('%d %s seeds' % (len(found[k]), k) for k in args.kinds)))
        sys.stdout.flush()
        fuzzer = Fuzzer(engine, loader, found, args.kinds, os.path.abspath(args.out), seed, args.timeout,
                        time.time() + args.minutes * 60, args.cases, work, args.memory)
        threads = [threading.Thread(target=fuzzer.worker, args=(i,)) for i in range(args.jobs)]
        for t in threads:
            t.start()
        for t in threads:
            t.join()
    finally:
        shutil.rmtree(work, ignore_errors=True)

    lines = fuzzer.report()
    for line in lines:
        print(line)
    summary = os.environ.get('GITHUB_STEP_SUMMARY')
    if summary:
        with open(summary, 'a') as f:
            f.write('### Fuzzing file import (run seed %s)\n\n```\n%s\n```\n' % (seed, '\n'.join(lines)))
    for error in fuzzer.errors:
        print('fuzz_import: %s' % error, file=sys.stderr)
    if fuzzer.errors:
        return 2
    if fuzzer.findings:
        for name, kind, seed_name, result, status, again in fuzzer.findings[:KEEP]:
            print('::error::fuzzing found a %s: %s, from %s (the file and its report are in the findings)'
                  % ('bad exit' if result == 'exit' else result, name, seed_name))
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
