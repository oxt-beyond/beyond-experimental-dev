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
engine with windows, and that Control-period stops a script that waits.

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

Then the script waits in each way of KINDS, and this one presses Control-period.
That stopped a script on Windows and macOS always, but on Linux up to 0.2.9 not
while it waited "without messages", and never one that waited again and again. A
read from a socket ends, and the script goes on with "interrupted" in the result.
A script that must not be stopped goes on too, and finds it in the interrupt. It is
a key like any other then, so the stack gets it when the script has ended.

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
# What Control-period stops, as the script calls it
KINDS = (('wait', 'Control-period stops a wait'),
         ('loop', 'and a script that waits for a short time again and again'),
         ('shell', 'and one that waits for a shell command'))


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

    for kind, what in KINDS:
        stopped = clicks.get('STOPPED ' + kind)
        results.append((stopped is not None and stopped < WAIT, what,
                        'it went on' if stopped is None else 'after %d milliseconds' % stopped))
    read = [(name, when) for name, when in clicks.items() if name.startswith('ENDED read')]
    results.append((len(read) == 1 and read[0][0].endswith(' interrupted') and read[0][1] < WAIT,
                    'it ends a read from a socket, which says so in the result',
                    ', '.join('%s after %d milliseconds' % e for e in read) or 'it did not go on'))
    ended = [(name, when) for name, when in clicks.items() if name.startswith('ENDED protected')]
    results.append((len(ended) == 1 and ended[0][0].endswith(' true') and ended[0][1] >= WAIT,
                    'one that must not be stopped goes on, and finds it in the interrupt',
                    ', '.join('%s after %d milliseconds' % e for e in ended) or 'it did not go on'))
    results.append(soon('and the stack gets the key when it has ended', 'KEY .', clicks,
                        ended[0][0] if ended else None))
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

        def wait_for(what, seconds=60):
            end = time.time() + seconds
            while time.time() < end:
                if any(line.endswith(' ' + what) for line in read_lines(log_path)):
                    return True
                if engine.poll() is not None:
                    break
                time.sleep(0.1)
            return False
        if not wait_for('READY'):
            return [(False, 'the stack opened', 'no READY line (engine exit code %s)' % engine.poll())]
        # (moved first: a window that opens under the mouse gets no click)
        x(['xdotool', 'mousemove', '200', '200', 'mousemove', '250', '250', 'sleep', '0.5',
           'mousedown', '1', 'sleep', str(HOLD / 1000), 'mouseup', '1'], env)
        for kind in [kind for kind, _ in KINDS] + ['read', 'protected']:
            if wait_for('BEGIN ' + kind, 20):
                # (no window manager gives the window the keyboard)
                x(['xdotool', 'search', '--name', '^WaitCheck', 'windowfocus', 'sleep', '0.5', 'key', 'ctrl+period'],
                  env)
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
