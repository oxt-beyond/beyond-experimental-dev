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

"""Check on Linux that the lines a user selects with the mouse and the Shift
key are the lines that Copy copies.

  python tools/ci/line_selection_check.py --engine FILE [--log FILE]

A triple-click selects a whole line and the return after it. When that
selection was then extended with Shift (the arrow keys or a Shift-click), up
to 0.2.9 the engine moved the wrong end of it: upwards, copy put an empty
line where the clicked line was, and downwards the clicked line dropped out
of the selection (openxtalk.org p=27869). A drag from a triple-click could
copy only part of its last line, and after an ordinary drag that went to and
fro over the line it started on, the selectedChunk could have the whole of
that line where nothing of it was selected or copied.

The standalone engine runs tools/ci/line-selection-check.livecodescript on
an Xvfb screen of its own. This script makes each selection of CASES with
the system's mouse and keyboard (xdotool), and has the stack copy it. A case
passes when the selection is the text it should be, and the clipboard holds
exactly that (or, with nothing selected, what it held before). The cases of a
click and Shift, and most drags, were right before too; they show that such a
selection is what it was.

Needs Xvfb and xdotool. Exit status 0 when every check passed, 1 otherwise.
"""

import argparse
import os
import shutil
import subprocess
import sys
import tempfile
import time
import urllib.parse

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

from grab_menu_check import log, read_lines, start_xvfb, x  # noqa: E402

SCRIPT = os.path.join(HERE, 'line-selection-check.livecodescript')
LINES = ['this is line %d' % n for n in range(1, 27)]
# The clipboard before each copy (the script's)
BEFORE = '(as before)'
# In pixels of the screen: the window's top, the height of a line, and x
# before the first character of a line, in it and after its last one
TOP, LINE_HEIGHT = 100, 20
X = {'start': 102, 'middle': 135, 'end': 450}


def lines(first, last, tail=''):
    """The text of lines first to last with their returns, and tail."""
    return ''.join(LINES[n - 1] + '\n' for n in range(first, last + 1)) + tail


# What is selected, how, and the text that must be selected and copied (None:
# whatever is selected, where that depends on the font). The
# steps: click, triple and shiftclick (a line, a place in it), tripledrag (a
# line, the line the mouse is let go on), drag (a place in the lines, the line
# the mouse is pressed on, the lines it goes to in one move each) and shift
# (keys pressed with Shift).
TRIPLE = ('triple', 10, 'middle')
DOWN = ('tripledrag', 10, 12)
UP = ('tripledrag', 12, 10)
CLICK = ('click', 10, 'start')
BELOW = ('shiftclick', 14, 'end')
ABOVE = ('shiftclick', 6, 'start')
CASES = [
    ('a triple-click', [TRIPLE], lines(10, 10)),
    ('a triple-click, Shift+Down', [TRIPLE, ('shift', 'Down')], lines(10, 11)),
    ('a triple-click, Shift+Down twice', [TRIPLE, ('shift', 'Down', 'Down')], lines(10, 12)),
    ('a triple-click, Shift+Right', [TRIPLE, ('shift', 'Right')], lines(10, 10, 't')),
    ('a triple-click, Shift+End', [TRIPLE, ('shift', 'End')], lines(10, 10)),
    ('a triple-click, Shift+Up', [TRIPLE, ('shift', 'Up')], lines(9, 10)),
    ('a triple-click, Shift+Up twice', [TRIPLE, ('shift', 'Up', 'Up')], lines(8, 10)),
    ('a triple-click, Shift+Left', [TRIPLE, ('shift', 'Left')], '\n' + lines(10, 10)),
    ('a triple-click, Shift+Home', [TRIPLE, ('shift', 'Home')], lines(10, 10)),
    ('a triple-click, Shift+Down, Shift+Up', [TRIPLE, ('shift', 'Down', 'Up')], lines(10, 10)),
    ('a triple-click, Shift+Up, Shift+Down', [TRIPLE, ('shift', 'Up', 'Down')], lines(10, 10)),
    ('a triple-click, Shift+Down twice, Shift+Up four times',
     [TRIPLE, ('shift', 'Down', 'Down', 'Up', 'Up', 'Up', 'Up')], lines(9, 9)),
    ('a triple-click, a Shift-click below', [TRIPLE, BELOW], lines(10, 13, LINES[13])),
    ('a triple-click, a Shift-click above', [TRIPLE, ABOVE], lines(6, 10)),
    ('a triple-click, a Shift-click at the end of the line', [TRIPLE, ('shiftclick', 10, 'end')], LINES[9]),
    ('a triple-click, Shift-clicks below and above', [TRIPLE, BELOW, ABOVE], lines(6, 13, LINES[13])),
    ('a triple-click, Shift-clicks above and below', [TRIPLE, ABOVE, BELOW], lines(6, 13, LINES[13])),
    ('a triple-click, Shift+Down, a Shift-click below',
     [TRIPLE, ('shift', 'Down'), BELOW], lines(10, 13, LINES[13])),
    ('a click after that', [CLICK], ''),
    # The report: two lines came out empty in one copy. The first of them was
    # triple-clicked in an earlier selection
    ('a triple-click, Shift+Down, a click, then a triple-click below and a Shift-click above',
     [('triple', 8, 'middle'), ('shift', 'Down'), ('click', 20, 'start'), TRIPLE, ABOVE], lines(6, 10)),
    ('a triple-click dragged down', [DOWN], lines(10, 12)),
    ('a triple-click dragged down, Shift+Down', [DOWN, ('shift', 'Down')], lines(10, 13)),
    ('a triple-click dragged down, Shift+Up', [DOWN, ('shift', 'Up')], lines(10, 11)),
    ('a triple-click dragged down, a Shift-click below', [DOWN, BELOW], lines(10, 13, LINES[13])),
    ('a triple-click dragged down, a Shift-click above', [DOWN, ABOVE], lines(6, 12)),
    ('a triple-click dragged down, a Shift-click in its second line',
     [DOWN, ('shiftclick', 11, 'end')], lines(10, 10, LINES[10])),
    ('a triple-click dragged down, a Shift-click in its last line',
     [DOWN, ('shiftclick', 12, 'end')], lines(10, 11, LINES[11])),
    ('a triple-click dragged up', [UP], lines(10, 12)),
    ('a triple-click dragged up, Shift+Up', [UP, ('shift', 'Up')], lines(9, 12)),
    ('a triple-click dragged up, Shift+Down', [UP, ('shift', 'Down')], lines(11, 12)),
    ('a triple-click dragged up, a Shift-click above', [UP, ABOVE], lines(6, 12)),
    ('a triple-click dragged up, a Shift-click below', [UP, BELOW], lines(10, 13, LINES[13])),
    ('a click after those', [CLICK], ''),
    ('a drag down from the start of a line', [('drag', 'start', 10, 12)], lines(10, 11)),
    ('a drag down from the start of a line, up and down again', [('drag', 'start', 10, 12, 8, 12)], lines(10, 11)),
    ('a drag up from the start of a line and down, twice',
     [('drag', 'start', 10, 8, 12, 8, 12)], lines(10, 11)),
    ('a drag up from the start of a line and down, twice, and up',
     [('drag', 'start', 10, 8, 12, 8, 12, 8)], lines(8, 9)),
    ('a drag from the end of a line down and up, twice',
     [('drag', 'end', 10, 12, 8, 12, 8)], '\n' + lines(9, 9, LINES[9])),
    ('a drag from the end of a line down and up, twice, and down',
     [('drag', 'end', 10, 12, 8, 12, 8, 12)], '\n' + lines(11, 11, LINES[11])),
    ('a drag from the middle of a line up and down, twice',
     [('drag', 'middle', 10, 8, 12, 8, 12)], None),
    ('a click, Shift+Down', [CLICK, ('shift', 'Down')], lines(10, 10)),
    ('a click, Shift+Up', [CLICK, ('shift', 'Up')], lines(9, 9)),
    ('a click, Shift+Down twice, Shift+Up four times',
     [CLICK, ('shift', 'Down', 'Down', 'Up', 'Up', 'Up', 'Up')], lines(8, 9)),
    ('a click at the start of the text, Shift+Up', [('click', 1, 'start'), ('shift', 'Up')], ''),
    ('a click at the end of the text, Shift+Down', [('click', 26, 'end'), ('shift', 'Down')], ''),
    ('a click at the start of the text, Shift+Up, Shift+End, Shift+Up',
     [('click', 1, 'start'), ('shift', 'Up', 'End', 'Up')], LINES[0]),
    ('a click, a Shift-click below', [CLICK, BELOW], lines(10, 13, LINES[13])),
    ('a click, a Shift-click above', [CLICK, ABOVE], lines(6, 9)),
]


def make(step, first_top, env):
    """Does one step of a case with xdotool."""
    kind = step[0]

    def at(line, place):
        return [str(X[place]), str(TOP + first_top + (line - 1) * LINE_HEIGHT + LINE_HEIGHT // 2)]

    if kind == 'shift':
        x(['xdotool', 'keydown', 'shift'] + ['key', '--delay', '20'] + list(step[1:]) + ['keyup', 'shift'], env)
    elif kind == 'click':
        x(['xdotool', 'mousemove'] + at(step[1], step[2]) + ['click', '1'], env)
    elif kind == 'triple':
        x(['xdotool', 'mousemove'] + at(step[1], step[2]) + ['click', '--repeat', '3', '--delay', '40', '1'], env)
    elif kind == 'shiftclick':
        x(['xdotool', 'keydown', 'shift', 'mousemove'] + at(step[1], step[2]) + ['click', '1', 'keyup', 'shift'], env)
    elif kind == 'tripledrag':
        x(['xdotool', 'mousemove'] + at(step[1], 'middle') + ['click', '--repeat', '2', '--delay', '40', '1',
                                                              'mousedown', '1'], env)
        down = 1 if step[2] > step[1] else -1
        for line in range(step[1] + down, step[2] + down, down):
            x(['xdotool', 'mousemove'] + at(line, 'middle') + ['sleep', '0.05'], env)
        x(['xdotool', 'mouseup', '1'], env)
    elif kind == 'drag':
        x(['xdotool', 'mousemove'] + at(step[2], step[1]) + ['mousedown', '1', 'sleep', '0.1'], env)
        for line in step[3:]:
            x(['xdotool', 'mousemove'] + at(line, step[1]) + ['sleep', '0.05'], env)
        x(['xdotool', 'mouseup', '1'], env)
    else:
        raise ValueError(kind)


def verdict(name, expected, line):
    """The check of one case, as (ok, what, detail), from the line the script
    wrote for it (None when it wrote none)."""
    if line is None:
        return (False, name, 'the script wrote no COPY line')
    selected, copied = [urllib.parse.unquote_plus(w).replace('\r\n', '\n') for w in line.split(' ')[1:3]]
    if expected is None:
        if not selected or copied != selected:
            return (False, name, 'selected %r, copied %r' % (selected, copied))
        return (True, name, '')
    if selected != expected:
        return (False, name, 'selected %r, not %r (copied %r)' % (selected, expected, copied))
    # with nothing selected a copy leaves the clipboard as it is
    if copied != (expected or BEFORE):
        return (False, name, 'selected %r, copied %r' % (selected, copied))
    return (True, name, '')


def run(engine_path, cases):
    work = tempfile.mkdtemp(prefix='oxt-line-selection-')
    log_path = os.path.join(work, 'log.txt')
    xvfb = engine = None
    results = []
    try:
        xvfb, display = start_xvfb()
        env = dict(os.environ, DISPLAY=display, OXT_LINE_SELECTION_LOG=log_path)
        engine = subprocess.Popen([engine_path, SCRIPT], env=env, cwd=work,
                                  stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        end = time.time() + 60
        while time.time() < end and engine.poll() is None and not read_lines(log_path):
            time.sleep(0.3)
        ready = (read_lines(log_path) or [''])[0]
        if not ready.startswith('READY '):
            return [(False, 'the stack opened', 'no READY line (engine exit code %s)' % engine.poll())]
        time.sleep(1.5)
        first_top = int(ready.split()[1])
        for name, steps, expected in cases:
            # a click elsewhere drops the last case's selection, and is long
            # enough ago not to be part of a double-click
            make(('click', 20, 'start'), first_top, env)
            time.sleep(0.7)
            for step in steps:
                make(step, first_top, env)
                time.sleep(0.1)
            count = len(read_lines(log_path))
            x(['xdotool', 'key', 'F5'], env)
            end = time.time() + 10
            while time.time() < end and engine.poll() is None and len(read_lines(log_path)) == count:
                time.sleep(0.05)
            written = read_lines(log_path)[count:]
            results.append(verdict(name, expected, written[0] if written else None))
        results.append((engine.poll() is None, 'the engine runs on', 'exit code %s' % engine.poll()))
    except RuntimeError as e:
        results.append((False, 'the run', str(e)))
    finally:
        for proc in (engine, xvfb):
            if proc is not None and proc.poll() is None:
                proc.kill()
                proc.wait()
        shutil.rmtree(work, ignore_errors=True)
    return results


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--engine', required=True, help='the standalone engine to run')
    ap.add_argument('--log', help='write the results to this file too')
    args = ap.parse_args(argv)

    if not sys.platform.startswith('linux'):
        log('The line selection check is for Linux only')
        return 0
    missing = [t for t in ('Xvfb', 'xdotool') if shutil.which(t) is None]
    if missing:
        log('FAIL missing: %s' % ', '.join(missing))
        return 1

    results = run(os.path.abspath(args.engine), CASES)
    out = ['%s %s%s' % ('PASS' if ok else 'FAIL', what, (': ' + detail) if detail and not ok else '')
           for ok, what, detail in results]
    failed = [r for r in results if not r[0]]
    out.append('%d of %d checks passed' % (len(results) - len(failed), len(results)))
    text = '\n'.join(out)
    log(text)
    if args.log:
        os.makedirs(os.path.dirname(os.path.abspath(args.log)), exist_ok=True)
        with open(args.log, 'w', encoding='utf-8') as f:
            f.write(text + '\n')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
