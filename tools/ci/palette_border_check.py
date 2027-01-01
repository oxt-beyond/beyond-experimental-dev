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

"""Check on Linux that a palette asks the window manager for its border.

  python tools/ci/palette_border_check.py --engine FILE [--log FILE]

The standalone engine runs tools/ci/palette-border-check.livecodescript on
an Xvfb screen of its own. The script opens four windows and reads the
decorations each asks for from its _MOTIF_WM_HINTS (xprop).

A resizable palette whose decorations are left to the engine (the Property
Inspector) asked for its title but not its border
(engine/src/lnx-window.cpp, OXTLinuxStackWindow::UpdateStyle). labwc, the Raspberry Pi OS
desktop, frames a utility window only when it asks for its border, so
there the Inspector had no title bar and could not be moved or closed
(LittleNemo on the forum, 2026-12-22, p27847, on OXTB7, whose engine has
the same code). Now it asks for its border; every other window must ask
for exactly what it did before, which the other three cases pin.

Needs Xvfb and xprop (x11-utils). Exit status 0 when every check passed,
1 otherwise. Only the Python 3 standard library is used.
"""

import argparse
import os
import shutil
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
SCRIPT = os.path.join(HERE, 'palette-border-check.livecodescript')

# The Motif decoration bits (MWM_DECOR_*)
BORDER, RESIZE, TITLE, MENU, MINIMIZE, MAXIMIZE = 2, 4, 8, 16, 32, 64

# What each window must ask for
EXPECTED = {
    'resizable-palette': BORDER + RESIZE + TITLE + MENU + MAXIMIZE,
    'fixed-palette': BORDER + TITLE + MENU,
    'resizable-toplevel': RESIZE + TITLE + MENU + MINIMIZE + MAXIMIZE,
    'scripted-palette': BORDER + RESIZE + TITLE,
}


def log(msg=''):
    print(msg, flush=True)


def run(engine):
    """The script's lines, run once on a screen of its own."""
    work = tempfile.mkdtemp(prefix='oxt-palette-border-')
    display = None
    for n in range(91, 140):
        if not os.path.exists('/tmp/.X%d-lock' % n):
            display = ':%d' % n
            break
    env = dict(os.environ, DISPLAY=display, OXT_PBC_DIR=work)
    env.pop('WAYLAND_DISPLAY', None)
    xvfb = subprocess.Popen(['Xvfb', display, '-screen', '0', '1280x1024x24', '-nolisten', 'tcp'],
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        time.sleep(1.5)
        try:
            subprocess.run([engine, SCRIPT], cwd=work, env=env, stdout=subprocess.DEVNULL,
                           stderr=subprocess.DEVNULL, timeout=120)
        except subprocess.TimeoutExpired:
            log('The engine did not finish in 120 s')
        try:
            with open(os.path.join(work, 'log.txt'), encoding='utf-8', errors='replace') as f:
                return f.read().splitlines()
        except OSError:
            return []
    finally:
        xvfb.terminate()
        try:
            xvfb.wait(10)
        except subprocess.TimeoutExpired:
            xvfb.kill()
        shutil.rmtree(work, ignore_errors=True)


def judge(lines):
    """(ok, what, detail) for each check, from the script's lines."""
    got = {}
    for line in lines:
        parts = line.split()
        if len(parts) == 3 and parts[0] == 'HINTS':
            try:
                got[parts[1]] = int(parts[2])
            except ValueError:
                pass
    results = [(lines[-1:] == ['DONE'] and not any(l.startswith('ERROR') for l in lines),
                'the script ran to its end', repr(lines))]
    for case, want in EXPECTED.items():
        results.append((got.get(case) == want, '%s asks for decorations %d' % (case, want),
                        'it asks for %r' % got.get(case)))
    return results


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--engine', required=True, help='the standalone engine to run')
    ap.add_argument('--log', help='write the results to this file too')
    args = ap.parse_args(argv)

    if not sys.platform.startswith('linux'):
        log('The palette border check is for Linux only')
        return 0
    missing = [t for t in ('Xvfb', 'xprop') if shutil.which(t) is None]
    if missing:
        log('Missing: %s' % ', '.join(missing))
        return 1

    results = judge(run(os.path.abspath(args.engine)))
    out = []
    for ok, what, detail in results:
        out.append('%s %s%s' % ('PASS' if ok else 'FAIL', what, '' if ok else ': ' + detail))
    for line in out:
        log(line)
        if line.startswith('FAIL') and os.environ.get('GITHUB_ACTIONS'):
            log('::error::palette border check: %s' % line[5:])
    if args.log:
        os.makedirs(os.path.dirname(os.path.abspath(args.log)), exist_ok=True)
        with open(args.log, 'w') as f:
            f.write('\n'.join(out) + '\n')
    return 0 if all(ok for ok, _, _ in results) else 1


if __name__ == '__main__':
    sys.exit(main())
