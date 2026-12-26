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

"""Check on Linux that a stack that is not resizable, its size outside its
own minimum or maximum, leaves the engine idle while its window is open,
and keeps its size.

  python tools/ci/window_size_limits_check.py --engine FILE
      [--wm xfwm4,openbox,mutter] [--log FILE] [--report-only]

The standalone engine runs tools/ci/window-size-limits-check.livecodescript
on an Xvfb screen of its own under each window manager in turn. The
script opens three stacks, one at a time, none of them resizable: one
taller than its maxHeight (modeless, as the Property Inspector's effect
popup is), one narrower than its minWidth (toplevel) and one wider than
its maxWidth (a palette). While each is open this script measures the
engine's CPU time (from /proc) for a few seconds and the window's size
(xdotool); then the script says the stack's rect.

Up to 0.2.8 the Linux engine held every stack's window to the stack's
minimum and maximum on each configure event (engine/src/lnxdclnx.cpp,
GDK_CONFIGURE), resizable or not, while a stack that is not resizable
asks the window manager for exactly its own size. A window manager that
keeps to those hints answered each resize with another configure event,
and the engine sent unmaximize and resize requests in a tight loop for as
long as the window was open: a core of CPU busy (LittleNemo on the
forum, 2026-12-09: the Effects tab on Ubuntu 24.04 and 26.04, whose
popup is 20 points taller than its maxHeight). With no window manager
the resize went through and the window shrank instead.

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
SCRIPT = os.path.join(HERE, 'window-size-limits-check.livecodescript')
WMS = {
    'xfwm4': ['xfwm4', '--compositor=off', '--replace'],
    'openbox': ['openbox', '--replace'],
    'mutter': ['mutter', '--x11', '--replace', '--sm-disable'],
}
# The stacks of the script, in its order, with the size each asks for
CASES = (
    ('WSLTaller', (308, 240)),
    ('WSLNarrower', (200, 200)),
    ('WSLWider', (300, 150)),
)
# Seconds the engine is measured for while a window is open, and the
# share of one core it may use in them: an engine waiting for events uses
# next to none, and the loop of 0.2.8 used all it could get (30 to 100
# per cent, as fast as the X server answered)
MEASURE = 4.0
IDLE_SHARE = 0.10


def log(msg=''):
    print(msg, flush=True)


def x(cmd, env):
    try:
        proc = subprocess.run(cmd, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=60)
    except (OSError, subprocess.SubprocessError) as e:
        return 'error: %s' % e
    return proc.stdout.decode('utf-8', 'replace').strip()


def cpu_seconds(pid):
    """The CPU time (user and system) a process has used, in seconds, or
    None when it cannot be read."""
    try:
        with open('/proc/%d/stat' % pid) as f:
            text = f.read()
    except OSError:
        return None
    # the fields after the command's name, which is in brackets and may
    # hold spaces: utime and stime are the 14th and 15th of the line
    fields = text[text.rfind(')') + 2:].split()
    try:
        ticks = int(fields[11]) + int(fields[12])
    except (IndexError, ValueError):
        return None
    return ticks / float(os.sysconf('SC_CLK_TCK'))


def parse_size(text):
    """(width, height) from xdotool getwindowgeometry's answer, or None."""
    for line in text.splitlines():
        line = line.strip()
        if line.startswith('Geometry:'):
            try:
                w, h = line.split(':', 1)[1].strip().split('x')
                return int(w), int(h)
            except ValueError:
                return None
    return None


def rect_size(rect):
    """(width, height) of a rect "l,t,r,b", or None."""
    try:
        left, top, right, bottom = [int(v) for v in rect.split(',')]
    except ValueError:
        return None
    return right - left, bottom - top


def parse(lines):
    """The script's READY and RECT lines by stack, and its ERROR lines."""
    ready, rects, errors = {}, {}, []
    for line in lines:
        parts = line.split(' ')
        if parts[0] == 'READY' and len(parts) >= 4:
            ready[parts[1]] = (parts[2], parts[3])
        elif parts[0] == 'RECT' and len(parts) >= 3:
            rects[parts[1]] = parts[2]
        elif parts[0] == 'ERROR':
            errors.append(line[len('ERROR '):])
    return ready, rects, errors


class Run:
    def __init__(self, engine, wm):
        self.engine, self.wm = engine, wm
        self.dir = tempfile.mkdtemp(prefix='oxt-window-size-limits-')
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

    def wait_line(self, start, seconds=60):
        end = time.time() + seconds
        while time.time() < end:
            if any(line.startswith(start) for line in self.lines()):
                return True
            if self.procs and self.procs[-1].poll() is not None:
                break
            time.sleep(0.2)
        return any(line.startswith(start) for line in self.lines())

    def run(self):
        display = None
        for n in range(91, 140):
            if not os.path.exists('/tmp/.X%d-lock' % n):
                display = ':%d' % n
                break
        self.env = dict(os.environ, DISPLAY=display, OXT_WSL_DIR=self.dir)
        self.env.pop('GDK_SCALE', None)
        try:
            self.procs.append(subprocess.Popen(['Xvfb', display, '-screen', '0', '1280x1024x24', '-nolisten', 'tcp'],
                                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL))
            time.sleep(1.5)
            self.procs.append(subprocess.Popen(WMS[self.wm], env=self.env, stdout=subprocess.DEVNULL,
                                               stderr=subprocess.DEVNULL))
            time.sleep(3)
            output = open(os.path.join(self.dir, 'engine-output.txt'), 'w')
            engine = subprocess.Popen([self.engine, SCRIPT], cwd=self.dir, env=self.env,
                                      stdout=output, stderr=subprocess.STDOUT)
            self.procs.append(engine)

            for name, size in CASES:
                if not self.wait_line('READY %s ' % name):
                    self.check('%s opened' % name, False, 'the script said: %r' % self.lines())
                    return
                window = parse(self.lines())[0][name][0]
                before = cpu_seconds(engine.pid)
                started = time.time()
                time.sleep(MEASURE)
                after = cpu_seconds(engine.pid)
                elapsed = time.time() - started
                seen = parse_size(x(['xdotool', 'getwindowgeometry', window], self.env))
                if before is None or after is None:
                    self.check('%s: the engine\'s CPU time can be read' % name, False)
                else:
                    share = (after - before) / elapsed
                    log('  %s, %s: %.0f%% of a core, the window %s' % (self.wm, name, share * 100, seen))
                    self.check('%s: the engine is idle while the window is open' % name, share <= IDLE_SHARE,
                               'it used %.0f%% of a core for %.1f s' % (share * 100, elapsed))
                self.check('%s: the window keeps the size of the stack' % name, seen == size,
                           'the window is %s, the stack asks for %s' % (seen, size))
                open(os.path.join(self.dir, 'go-' + name), 'w').close()
                if not self.wait_line('RECT %s ' % name, 30):
                    self.check('%s: the script went on' % name, False, 'the script said: %r' % self.lines())
                    return
            self.wait_line('DONE', 30)
        finally:
            for p in reversed(self.procs):
                if p.poll() is None:
                    p.terminate()
                    try:
                        p.wait(10)
                    except subprocess.TimeoutExpired:
                        p.kill()

        ready, rects, errors = parse(self.lines())
        self.check('the script ran to its end', 'DONE' in self.lines() and not errors,
                   'errors %r, lines %r' % (errors, self.lines()))
        for name, size in CASES:
            self.check('%s: the stack keeps its size' % name, rect_size(rects.get(name, '')) == size,
                       'its rect is %r, it asked for %s' % (rects.get(name), size))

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
        log('The window size limits check is for Linux only')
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
        log('%s:' % wm)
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
