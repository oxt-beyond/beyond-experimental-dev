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

"""Check on Linux that drag and drop works, inside a program and from one
program to another.

  python3 tools/ci/drag_drop_check.py --engine FILE [--other FILE] [--log FILE]
      [--shots DIR]

Two standalone engines run tools/ci/drag-drop-check.livecodescript on an Xvfb
screen of their own: --engine and --other (the same engine when it is left
out; the GTK 3 build is also checked with the GTK 2 one as --other). The
system's mouse (xdotool) drags text, styled text, two files and one file

  * from one window to another of the same program,
  * from the first program to the second, several times over: up to 0.2.9
    the data went out on one connection to the display and the word that it
    was there on another, so what was dropped on another program was often
    empty,

then text back from the second program, which was dropped on just before (up
to 0.2.9 its drag had no dragEnd), and text to a place that refuses it and to
the bare screen. With an
--other all of it is done again with the two engines changed over. Each drop
passes when the place got dragDrop with the data that dragStart set, and
the thing that was dragged got dragEnd with the action (copy, or none when
nothing took it). A drag that never ends (the first GTK 3 build's, when
another program took the drop) has no dragEnd, and the next drag then fails
too. Files must come as the paths that were dragged and nothing else: up to
0.2.9 each but the first had "file://" before it, and an empty line came after
the last, or the only one. The first program has copied some text, and a drop
must find that on the clipboard: up to 0.2.9 a program that was dragging gave
the clipboard's data as well from what was dragged.

Needs Xvfb and xdotool (ImageMagick's import for the pictures). Exit status
0 when every check passed, 1 otherwise.
"""

import argparse
import os
import shutil
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from grab_menu_check import read_lines, start_xvfb, wait_for, x  # noqa: E402

SCRIPT = os.path.join(HERE, 'drag-drop-check.livecodescript')
# Where each program's first window is; the second is 300 pixels to its right
PROGRAMS = {'first': (50, 50), 'second': (50, 350)}
# From the top left of the first window
THINGS = {'Text': (150, 40), 'Styled': (150, 100), 'Files': (150, 160), 'File': (150, 220)}
PLACES = {'Takes': (430, 60), 'Refuses': (430, 160)}
# Clear of every window
NOWHERE = (900, 620)
# What the first program has copied
COPIED = 'Copied before'
# How often each thing goes from one program to the other
TIMES = 3
# What must be in the parts of a drop, by the thing dragged
PARTS = {
    'Text': {'text': ['Plain words, caf\u00e9'], 'html': ['caf']},
    'Styled': {'html': ['<b>bold</b>']},
}
# The files of a drop, as its script writes them: these and nothing else
FILES = {'Files': '/etc/hostname|/etc/hosts', 'File': '/etc/hostname'}


def log(msg=''):
    print(msg, flush=True)


def parts(lines):
    """{kind: value} of the PART lines."""
    found = {}
    for line in lines:
        if line.startswith('PART '):
            bits = line.split(' ', 3)
            found[bits[2]] = bits[3] if len(bits) > 3 else ''
    return found


def taken_verdict(name, thing, source, target):
    """The checks of a drag that was taken, as (ok, what, detail): from the
    lines the program it came from and the one it went to wrote meanwhile
    (the same lines when it is one program)."""
    got = parts(target)
    if thing in FILES:
        bad = ['files'] if got.get('files') != FILES[thing] else []
    else:
        bad = [kind for kind, wanted in sorted(PARTS[thing].items())
               if not all(w in got.get(kind, '') for w in wanted)]
    wrong = ['%s was [%s]' % (kind, got.get(kind, '(not there)')) for kind in bad]
    ends = [l for l in source if l.startswith('END ')]
    copied = [l for l in target if l.startswith('CLIPBOARD')]
    return [('DROP Takes' in target, '%s: the place got dragDrop' % name, 'no DROP Takes line'),
            (not wrong, '%s: with the data' % name, '; '.join(wrong)),
            (copied == ['CLIPBOARD ' + COPIED], '%s: and the clipboard is as it was' % name, 'its lines were %s' % copied),
            (ends == ['END %s copy' % thing], '%s: the drag ended as a copy' % name,
             'its lines were %s' % (ends or 'none: the drag did not end'))]


def refused_verdict(name, thing, lines):
    """The checks of a drag that nothing took."""
    ends = [l for l in lines if l.startswith('END ')]
    drops = [l for l in lines if l.startswith('DROP ')]
    return [(not drops, '%s: no dragDrop' % name, ' | '.join(drops)),
            (ends == ['END %s none' % thing], '%s: the drag ended with no action' % name,
             'its lines were %s' % (ends or 'none: the drag did not end'))]


def point(program, offset):
    left, top = PROGRAMS[program]
    return left + offset[0], top + offset[1]


def drag(start, end, env):
    """As a hand does it: the button goes down, the mouse moves over in
    steps and rests, the button comes up."""
    x(['xdotool', 'mousemove', str(start[0]), str(start[1])], env)
    time.sleep(0.2)
    x(['xdotool', 'mousedown', '1'], env)
    time.sleep(0.2)
    steps = 10
    for i in range(1, steps + 1):
        x(['xdotool', 'mousemove', str(start[0] + (end[0] - start[0]) * i // steps),
           str(start[1] + (end[1] - start[1]) * i // steps)], env)
        time.sleep(0.03)
    time.sleep(0.4)
    x(['xdotool', 'mouseup', '1'], env)


class Program(object):
    """An engine that runs the check's stack."""

    def __init__(self, name, engine, env, work):
        self.name = name
        self.log = os.path.join(work, name + '.txt')
        self.seen = 0
        env = dict(env, OXT_DND_LOG=self.log, OXT_DND_AT='%d,%d' % PROGRAMS[name],
                   OXT_DND_COPIES=COPIED if name == 'first' else '')
        self.proc = subprocess.Popen([engine, SCRIPT], env=env, cwd=work,
                                     stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    def mark(self):
        self.seen = len(read_lines(self.log))

    def new(self):
        return read_lines(self.log)[self.seen:]


def settle(source, seconds=4):
    """Waits for the dragEnd of the program a drag came from, and a moment
    more for the lines that come after it."""
    end = time.time() + seconds
    while time.time() < end and not any(l.startswith('END ') for l in source.new()):
        time.sleep(0.05)
    time.sleep(0.2)


def run(first_engine, second_engine, shots, tag=''):
    work = tempfile.mkdtemp(prefix='oxt-drag-drop-')
    procs = []
    results = []
    try:
        xvfb, display = start_xvfb()
        procs.append(xvfb)
        env = dict(os.environ, DISPLAY=display)
        programs = {}
        for name, engine in (('first', first_engine), ('second', second_engine)):
            programs[name] = Program(name, engine, env, work)
            procs.insert(0, programs[name].proc)
        for program in programs.values():
            if not wait_for(program.log, 'READY', program.proc):
                return [(False, 'the %s program opened its windows' % program.name,
                         'no READY line (engine exit code %s)' % program.proc.poll())]
        time.sleep(1)
        if shots:
            x(['import', '-window', 'root', os.path.join(shots, 'drag-drop%s.png' % tag)], env)

        def one(name, thing, end, target=None, source='first'):
            for program in programs.values():
                program.mark()
            drag(point(source, THINGS[thing]), end, env)
            settle(programs[source])
            lines = programs[source].new()
            if target is None:
                results.extend(refused_verdict(name, thing, lines))
            else:
                results.extend(taken_verdict(name, thing, lines, programs[target].new()))

        for thing in THINGS:
            one('%s inside a program' % thing, thing, point('first', PLACES['Takes']), 'first')
        for thing in THINGS:
            for i in range(TIMES):
                one('%s to the other program, time %d' % (thing, i + 1), thing,
                    point('second', PLACES['Takes']), 'second')
        one('Text from the program that was dropped on', 'Text', point('first', PLACES['Takes']), 'first', 'second')
        one('Text to a place that refuses it', 'Text', point('first', PLACES['Refuses']))
        one('Text to the bare screen', 'Text', NOWHERE)
        for program in programs.values():
            results.append((program.proc.poll() is None, 'the %s program runs on' % program.name,
                            'the engine ended with exit code %s' % program.proc.poll()))
    except RuntimeError as e:
        results.append((False, 'the run', str(e)))
    finally:
        for proc in procs:
            if proc.poll() is None:
                proc.kill()
                proc.wait()
        shutil.rmtree(work, ignore_errors=True)
    return results


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--engine', required=True, help='the standalone engine to run')
    ap.add_argument('--other', help='the engine of the second program (default: --engine)')
    ap.add_argument('--log', help='write the results to this file too')
    ap.add_argument('--shots', help='keep pictures of the screen in this folder')
    args = ap.parse_args(argv)

    if not sys.platform.startswith('linux'):
        log('The drag and drop check is for Linux only')
        return 0
    missing = [t for t in ('Xvfb', 'xdotool') if shutil.which(t) is None]
    if missing:
        log('FAIL missing: %s' % ', '.join(missing))
        return 1
    if args.shots:
        os.makedirs(args.shots, exist_ok=True)

    engine = os.path.abspath(args.engine)
    if args.other:
        other = os.path.abspath(args.other)
        results = [(ok, '--engine to --other: ' + what, detail) for ok, what, detail in run(engine, other, args.shots)]
        results += [(ok, '--other to --engine: ' + what, detail)
                    for ok, what, detail in run(other, engine, args.shots, '-other')]
    else:
        results = run(engine, engine, args.shots)
    lines = ['%s %s%s' % ('PASS' if ok else 'FAIL', what, (': ' + detail) if detail and not ok else '')
             for ok, what, detail in results]
    failed = [r for r in results if not r[0]]
    lines.append('%d of %d checks passed' % (len(results) - len(failed), len(results)))
    text = '\n'.join(lines)
    log(text)
    if args.log:
        os.makedirs(os.path.dirname(os.path.abspath(args.log)), exist_ok=True)
        with open(args.log, 'w', encoding='utf-8') as f:
            f.write(text + '\n')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
