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

"""Check on Linux that messages come at once while a script waits, in an
engine with windows.

  python tools/ci/wait_check.py --engine FILE [--log FILE]

"wait 5 seconds with messages" goes on when a message is due. Up to 0.2.9 a
message that came up during the wait itself was not seen: the message of a
socket, or one that the handler of a click had sent "in 0 milliseconds", came
when something else woke the engine, or at the end of the wait.

The standalone engine runs tools/ci/wait-check.livecodescript on an Xvfb
screen of its own. A socket is opened and answered during its first wait. In
the second this script presses the mouse on the window with the system's
mouse (xdotool), holds it, and lets go. A check passes when a message comes
within SOON of what it follows. (tests/lcs/core/network/socket.livecodescript
has the same for an engine without windows.)

Needs Xvfb and xdotool. Exit status 0 when every check passed, 1 otherwise.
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

from grab_menu_check import log, read_lines, start_xvfb, x  # noqa: E402

SCRIPT = os.path.join(HERE, 'wait-check.livecodescript')
# How soon is at once, for a slow machine, in milliseconds. The mouse is held
# for longer than that, and each wait is longer still.
SOON = 1500
HOLD = 2500
WAIT = 5000


def verdicts(lines):
    """The checks, as (ok, what, detail), from the script's lines."""
    first, second = [], []
    came = first
    for line in lines:
        when, _, what = line.partition(' ')
        if what == 'READY':
            came = second
        came.append((what, int(when)))
    sockets, clicks = dict(first), dict(second)

    def soon(what, message, times, after=None):
        if message not in times:
            return (False, what, 'the message did not come')
        since = 0 if after is None else times.get(after, 0)
        late = times[message] - since
        return (late <= SOON, what, 'it came after %d milliseconds' % late)

    results = [soon('a socket says at once that it is open', 'OPENED', sockets),
               soon('and that it was answered', 'ANSWERED fine', sockets)]
    if 'PRESSED' not in clicks:
        results.append((False, 'a click comes', 'no mouseDown came'))
    else:
        results.append(soon('a message that a click sends comes at once', 'AFTER', clicks, 'PRESSED'))
        held = clicks.get('RELEASED', 0) - clicks['PRESSED']
        results.append((held > SOON, 'while the mouse is still down', 'it was held for %d milliseconds' % held))
    for name, times in (('first', sockets), ('second', clicks)):
        waited = times.get('WAITED', 0)
        results.append((WAIT <= waited <= WAIT + SOON, 'the %s wait is as long as it was' % name,
                        'it was %d milliseconds' % waited))
    return results


def run(engine_path):
    work = tempfile.mkdtemp(prefix='oxt-wait-')
    log_path = os.path.join(work, 'log.txt')
    xvfb = engine = None
    try:
        xvfb, display = start_xvfb()
        env = dict(os.environ, DISPLAY=display, OXT_WAIT_LOG=log_path)
        engine = subprocess.Popen([engine_path, SCRIPT], env=env, cwd=work,
                                  stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

        def ready():
            return any(line.endswith(' READY') for line in read_lines(log_path))
        end = time.time() + 60
        while time.time() < end and engine.poll() is None and not ready():
            time.sleep(0.1)
        if not ready():
            return [(False, 'the stack opened', 'no READY line (engine exit code %s)' % engine.poll())]
        # (moved first: a window that opens under the mouse gets no click)
        x(['xdotool', 'mousemove', '200', '200', 'mousemove', '250', '250', 'sleep', '0.5',
           'mousedown', '1', 'sleep', str(HOLD / 1000), 'mouseup', '1'], env)
        try:
            engine.wait(30)
        except subprocess.TimeoutExpired:
            pass
        results = verdicts(read_lines(log_path))
        results.append((engine.poll() == 0, 'the engine quits', 'exit code %s' % engine.poll()))
        return results
    except RuntimeError as e:
        return [(False, 'the run', str(e))]
    finally:
        for proc in (engine, xvfb):
            if proc is not None and proc.poll() is None:
                proc.kill()
                proc.wait()
        shutil.rmtree(work, ignore_errors=True)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--engine', required=True, help='the standalone engine to run')
    ap.add_argument('--log', help='write the results to this file too')
    args = ap.parse_args(argv)

    if not sys.platform.startswith('linux'):
        log('The wait check is for Linux only')
        return 0
    missing = [t for t in ('Xvfb', 'xdotool') if shutil.which(t) is None]
    if missing:
        log('FAIL missing: %s' % ', '.join(missing))
        return 1

    results = run(os.path.abspath(args.engine))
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
