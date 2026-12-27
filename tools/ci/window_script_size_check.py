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

"""Check on Linux that a window has the place and size that a script gave
it last.

  python tools/ci/window_script_size_check.py --engine FILE
      [--wm xfwm4,openbox,mutter] [--log FILE] [--report-only]

The standalone engine runs tools/ci/window-script-size-check.livecodescript
on an Xvfb screen of its own under each window manager in turn. The script
opens the stacks of CASES below. A while after each change the stack says
its rect, and this script reads the window's size from outside (xdotool):
both have to be what the script asked for last.

Up to 0.2.10 (and in LiveCode) two things went wrong there:

  - Under GNOME's window manager (mutter, since its version 44) a stack
    that a script made, sized and went to had a window of 256 by 256, the
    size of a new stack: mutter has a new window's frame made by another
    program, and takes a request to raise the window that comes before the
    frame for one that says a size too, the one from before the script's.
  - Under every window manager a window that a script changed and changed
    back at once kept the first change: the engine compared the second
    with the numbers from before both, as the window manager had not
    answered yet, and sent nothing.

(engine/src/lnxstack.cpp, view_device_setgeom and view_device_raised)

Needs Xvfb, xdotool and the window managers. Exit status 0 when every
check passed, 1 otherwise (0 with --report-only, which reports what
failed: a release's run). Only the Python 3 standard library is used.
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
from window_size_limits_check import WMS, log, parse_size, rect_size, x  # noqa: E402

SCRIPT = os.path.join(HERE, 'window-script-size-check.livecodescript')
# The stacks of the script, in its order
CASES = (
    ('WSSMade', 'made and sized'),
    ('WSSGone', 'made, sized and gone to'),
    ('WSSParts', 'made, given a width, a height and a place, and gone to'),
    ('WSSOpens', 'sized and raised by its own openStack'),
    ('WSSFirst', 'the first of two made and sized, gone to'),
    ('WSSSecond', 'the second of the two'),
    ('WSSBack', 'made wider and as wide as before at once'),
    ('WSSPixel', 'made a pixel higher and as high as before at once'),
    ('WSSMoved', 'moved and moved back at once'),
)


def parse(lines):
    """The script's READY lines by stack (window id, rect, the rect it was
    given), and its ERROR lines."""
    ready, errors = {}, []
    for line in lines:
        parts = line.split(' ')
        if parts[0] == 'READY' and len(parts) == 5:
            ready[parts[1]] = tuple(parts[2:])
        elif parts[0] == 'ERROR':
            errors.append(line[len('ERROR '):])
    return ready, errors


class Run:
    def __init__(self, engine, wm):
        self.engine, self.wm = engine, wm
        self.dir = tempfile.mkdtemp(prefix='oxt-window-script-size-')
        self.procs = []
        self.env = None
        self.results = []

    def check(self, what, ok, detail=''):
        self.results.append((ok, '%s: %s' % (self.wm, what), detail))

    def lines(self):
        try:
            with open(os.path.join(self.dir, 'log.txt'), encoding='utf-8', errors='replace') as f:
                return f.read().splitlines()
        except OSError:
            return []

    def wait_line(self, start, seconds=30):
        end = time.time() + seconds
        while time.time() < end:
            if any(line.startswith(start) for line in self.lines()):
                return True
            if self.procs and self.procs[-1].poll() is not None:
                break
            time.sleep(0.1)
        return any(line.startswith(start) for line in self.lines())

    def look(self, name, what):
        """One stack: what it says, and what its window is."""
        if not self.wait_line('READY %s ' % name):
            self.check(what, False, 'the script said: %r' % self.lines())
            return False
        window, rect, wanted = parse(self.lines())[0][name]
        self.check('%s: the stack' % what, rect == wanted, 'its rect is %s, the script gave it %s' % (rect, wanted))
        seen = parse_size(x(['xdotool', 'getwindowgeometry', window], self.env))
        self.check('%s: the window' % what, seen is not None and seen == rect_size(wanted),
                   'it is %s, the script gave it %s' % (seen, rect_size(wanted)))
        with open(os.path.join(self.dir, 'go-' + name), 'w'):
            pass
        return True

    def run(self):
        display = None
        for n in range(91, 140):
            if not os.path.exists('/tmp/.X%d-lock' % n):
                display = ':%d' % n
                break
        self.env = dict(os.environ, DISPLAY=display, OXT_WSS_DIR=self.dir)
        self.env.pop('GDK_SCALE', None)
        try:
            self.procs.append(subprocess.Popen(['Xvfb', display, '-screen', '0', '1280x1024x24', '-nolisten', 'tcp'],
                                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL))
            time.sleep(1.5)
            self.procs.append(subprocess.Popen(WMS[self.wm], env=self.env, stdout=subprocess.DEVNULL,
                                               stderr=subprocess.DEVNULL))
            time.sleep(3)
            with open(os.path.join(self.dir, 'engine-output.txt'), 'w') as output:
                self.procs.append(subprocess.Popen([self.engine, SCRIPT], cwd=self.dir, env=self.env,
                                                   stdout=output, stderr=subprocess.STDOUT))
            if all(self.look(name, what) for name, what in CASES):
                self.wait_line('DONE')
        finally:
            for p in reversed(self.procs):
                if p.poll() is None:
                    p.terminate()
                    try:
                        p.wait(10)
                    except subprocess.TimeoutExpired:
                        p.kill()

        errors = parse(self.lines())[1]
        self.check('the script ran to its end', 'DONE' in self.lines() and not errors,
                   'errors %r, lines %r' % (errors, self.lines()))

    def cleanup(self):
        shutil.rmtree(self.dir, ignore_errors=True)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--engine', required=True, help='the standalone engine to run')
    ap.add_argument('--wm', default='xfwm4,openbox,mutter', help='the window managers, comma-separated')
    ap.add_argument('--log', help='write the results to this file too')
    ap.add_argument('--report-only', action='store_true',
                    help='report a fault found without failing (a release with a known fault)')
    args = ap.parse_args(argv)

    if not sys.platform.startswith('linux'):
        log('The window script size check is for Linux only')
        return 0
    engine = os.path.abspath(args.engine)
    missing = [t for t in ('Xvfb', 'xdotool') if shutil.which(t) is None]
    wms = [w.strip() for w in args.wm.split(',') if w.strip()]
    missing += [w for w in wms if w not in WMS or shutil.which(WMS[w][0]) is None]
    if missing:
        log('FAIL missing: %s' % ', '.join(missing))
        return 1

    results = []
    for wm in wms:
        run = Run(engine, wm)
        try:
            run.run()
        finally:
            run.cleanup()
        results.extend(run.results)

    lines = ['%s %s%s' % ('PASS' if ok else 'FAIL', what, (': ' + detail) if detail and not ok else '')
             for ok, what, detail in results]
    failed = [r for r in results if not r[0]]
    lines.append('%d of %d checks passed' % (len(results) - len(failed), len(results)))
    text = '\n'.join(lines)
    log(text)
    if args.log:
        with open(args.log, 'w', encoding='utf-8') as f:
            f.write(text + '\n')
    if failed and not args.report_only:
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
