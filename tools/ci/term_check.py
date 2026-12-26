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

"""Check on Linux that an engine ends when it is told to.

  python3 tools/ci/term_check.py --engine FILE [--log FILE] [--only CASE,...]

A desktop that logs out, "kill" and "systemctl stop" tell a program to end
with a TERM signal. The engine then sends shutDownRequest to the default
stack, and ends unless a script takes it (answer_end_signal, engine/src/dsklnx.cpp).
A standalone engine shows a window (tools/ci/term-check.livecodescript) on an
Xvfb screen of its own for each case, and is sent one while:

  idle      it has nothing to do;
  busy      a script runs that never waits;
  refuse    a script refuses the first and passes the second;
  slow      a script is still answering an earlier one: it ends the engine;
  together  an earlier one is ending the engine: it changes nothing (timeout,
            the command, sends two at once, and the engine could crash);
  display   it waits for the display to answer it. The script that answers
            the TERM takes the display as well: the engine used to wait for
            itself then, and never ended;
  later     the same, and the script refuses the TERM but sends a message to
            do its part later: it comes at once;
  frozen    it waits for a display that has stopped answering for good;
  work      a script works, with the memory and the display all the time. It
            refuses 99, one after the other, and passes the hundredth: one in
            ten used to come in a call that held a lock, and the engine never
            ended;
  dialog    a file dialog is open, and a script refuses the first;
  select    a script waits for an area of the screen to be selected, and
            refuses the first;
  thread    the system gives the signal to a thread that the engine has for
            something else, where a script cannot run.

Needs Xvfb. Exit status 0 when every case passed, 1 otherwise.
"""

import argparse
import concurrent.futures
import ctypes
import os
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from grab_menu_check import read_lines, start_xvfb  # noqa: E402

SCRIPT = os.path.join(HERE, 'term-check.livecodescript')
# exit(-1), as the engine ends when no script takes the TERM
ENDED = 255
# How long an engine has to end. One waits up to 3 seconds for a display that
# does not answer (TERM_LIMIT, engine/src/dsklnx.cpp)
PATIENCE = 15
# How soon a message that is due now comes, on a slow machine
SOON = 5

ONCE = ['ASKED 1', 'ANSWERED 1']
TWICE = ONCE + ['ASKED 2', 'ANSWERED 2']
# How many a script that works is asked, and what it writes then
MANY = 100
MANY_TIMES = ['%s %d' % (what, n) for n in range(1, MANY + 1) for what in ('ASKED', 'ANSWERED')]


def log(msg=''):
    print(msg, flush=True)


def takes(status, sig):
    """Whether a thread, by its /proc/PID/task/TID/status, takes the signal."""
    m = re.search(r'^SigBlk:\s*([0-9a-f]+)$', status, re.M)
    return bool(m) and not int(m.group(1), 16) >> (sig - 1) & 1


def compare(lines, expected):
    """What is wrong with the lines that the stack wrote, or nothing."""
    if lines == expected:
        return ''
    if len(expected) <= 10:
        return 'the stack wrote %s, not %s' % (', '.join(lines) or 'nothing', ', '.join(expected))
    # (where it goes wrong, when there are many)
    same = 0
    while lines[same:same + 1] == expected[same:same + 1]:
        same += 1
    return 'after %d lines the stack wrote %s, not %s' % (
        same, (lines[same:] or ['nothing'])[0], (expected[same:] or ['nothing'])[0])


def judge(lines, expected, code, signals):
    """What is wrong with how a case went, or nothing."""
    wrong = []
    difference = compare(lines, ['READY'] + expected)
    if difference:
        wrong.append(difference)
    if code is None:
        wrong.append('the engine did not end')
    elif code != ENDED:
        wrong.append('the engine ended with %d, not %d' % (code, ENDED))
    elif signals != [signal.SIGTERM]:
        # (a crash that the engine sees ends with the same code)
        wrong.append('the engine said that it ended on signal %s, not on %d, once'
                     % (', then '.join('%d' % s for s in signals) or '(nothing)', signal.SIGTERM))
    return '; '.join(wrong)


class Engine:
    """A standalone engine that shows the check's stack on its own display."""

    def __init__(self, engine, mode, work):
        self.lines_file = os.path.join(work, 'lines.txt')
        self.stderr_file = os.path.join(work, 'stderr.txt')
        home = os.path.join(work, 'home')
        os.makedirs(home)
        self.xvfb, display = start_xvfb()
        env = dict(os.environ, DISPLAY=display, HOME=home, OXT_TERM_CHECK_MODE=mode, OXT_TERM_CHECK_LOG=self.lines_file)
        env.pop('DBUS_SESSION_BUS_ADDRESS', None)
        with open(self.stderr_file, 'wb') as err:
            self.proc = subprocess.Popen([engine, SCRIPT], env=env, cwd=work, stdout=subprocess.DEVNULL, stderr=err)

    def lines(self):
        return read_lines(self.lines_file)

    def wait_for(self, line, seconds=30):
        end = time.time() + seconds
        while time.time() < end and line not in self.lines() and self.proc.poll() is None:
            time.sleep(0.02)
        return line in self.lines()

    def term(self):
        self.proc.send_signal(signal.SIGTERM)

    def signals(self):
        """The signals that the engine has said it ends on."""
        with open(self.stderr_file, encoding='utf-8', errors='replace') as f:
            return [int(n) for n in re.findall(r' exiting on signal (\d+)$', f.read(), re.M)]

    def other_threads(self):
        """The threads that are not the engine's first and take the signal."""
        pid, found = self.proc.pid, []
        for name in sorted(os.listdir('/proc/%d/task' % pid)):
            with open('/proc/%d/task/%s/status' % (pid, name)) as f:
                if int(name) != pid and takes(f.read(), signal.SIGTERM):
                    found.append(int(name))
        return found

    def term_thread(self, thread):
        """Sends the signal to this thread, as the system may; False when it
        is gone."""
        return ctypes.CDLL(None).tgkill(self.proc.pid, thread, signal.SIGTERM) == 0

    def stop_display(self, seconds=0.5):
        """Has the display answer nothing, and waits until the engine waits
        for it: it is then asleep, for longer than its messages leave it."""
        self.xvfb.send_signal(signal.SIGSTOP)
        time.sleep(seconds)

    def end(self):
        """The exit code, once it has ended; None if it does not."""
        try:
            return self.proc.wait(PATIENCE)
        except subprocess.TimeoutExpired:
            return None

    def close(self):
        for proc in (self.proc, self.xvfb):
            if proc.poll() is None:
                proc.kill()
            proc.wait()


def one_term(e):
    e.term()
    return ONCE


def case_idle(e):
    e.term()
    return []


def case_refuse(e):
    e.term()
    if e.wait_for('ANSWERED 1', PATIENCE):
        time.sleep(0.5)
        e.term()
    return TWICE


def case_slow(e):
    e.term()
    if e.wait_for('ASKED 1', PATIENCE):
        e.term()
    return ['ASKED 1']


def case_display(e):
    e.stop_display()
    e.term()
    time.sleep(0.5)
    e.xvfb.send_signal(signal.SIGCONT)
    return ONCE


def case_later(e):
    # (its last message, a second after READY, has it go to the display)
    e.stop_display(1.5)
    e.term()
    time.sleep(0.5)
    e.xvfb.send_signal(signal.SIGCONT)
    e.wait_for('LATER', SOON)
    e.term()
    return ONCE + ['LATER'] + TWICE[len(ONCE):]


def case_frozen(e):
    e.stop_display()
    e.term()
    return ONCE


def case_work(e):
    for n in range(1, MANY + 1):
        # (at another moment of its work each time)
        time.sleep(n % 10 / 1000)
        e.term()
        if not e.wait_for('ANSWERED %d' % n, PATIENCE):
            break
    return MANY_TIMES


def case_waiting(e):
    # (the dialog, or the grab of the mouse, comes after READY)
    time.sleep(1)
    return case_refuse(e)


def case_together(e):
    threads = e.other_threads()
    if not threads:
        return None
    before = os.path.getsize(e.stderr_file)
    e.term()
    # Once the engine has said so it is in exit(), for a few milliseconds
    end = time.time() + PATIENCE
    while os.path.getsize(e.stderr_file) == before and time.time() < end:
        pass
    while e.proc.poll() is None and time.time() < end:
        for thread in threads:
            e.term_thread(thread)
        time.sleep(0.0005)
    return []


def case_thread(e):
    threads = e.other_threads()
    if not threads:
        return None
    e.term_thread(threads[0])
    if e.wait_for('ANSWERED 1', PATIENCE):
        time.sleep(0.5)
        e.term_thread(threads[0])
    return TWICE


# name: (the stack's mode, what is done, what a pass means)
CASES = {
    'idle': ('idle', case_idle, 'an engine with nothing to do ends'),
    'busy': ('busy', one_term, 'a script that never waits does not keep it'),
    'refuse': ('refuse', case_refuse, 'a script can refuse, and is asked again the next time'),
    'slow': ('slow', case_slow, 'a second TERM does not wait for the answer to the first'),
    'together': ('idle', case_together, 'a second TERM while the engine ends does not make it crash'),
    'display': ('display', case_display, 'one that comes while the display is slow is answered'),
    'later': ('later', case_later, 'a message that a script sends then comes at once'),
    'frozen': ('frozen', case_frozen, 'a display that has stopped answering does not keep it'),
    'work': ('work', case_work, 'a script that works answers each of a hundred, and keeps its result'),
    'dialog': ('dialog', case_waiting, 'a file dialog does not keep it'),
    'select': ('select', case_waiting, 'nor does a script that waits for an area to be selected'),
    'thread': ('refuse', case_thread, 'one that comes on another thread is answered the same'),
}


def run_case(engine, name):
    """(ok, detail) of one case."""
    mode, action, _ = CASES[name]
    work = tempfile.mkdtemp(prefix='oxt-term-check-')
    e = None
    try:
        e = Engine(engine, mode, work)
        if not e.wait_for('READY'):
            return False, 'the engine did not show its window (exit code %s)' % e.proc.poll()
        expected = action(e)
        if expected is None:
            return True, 'not tried: the engine has no other thread that takes signals'
        code = e.end()
        wrong = judge(e.lines(), expected, code, e.signals())
        return not wrong, wrong
    except RuntimeError as error:
        return False, str(error)
    finally:
        if e is not None:
            e.close()
        shutil.rmtree(work, ignore_errors=True)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--engine', required=True, help='the standalone engine to run')
    ap.add_argument('--log', help='write the results to this file too')
    ap.add_argument('--only', default='', help='the cases to run, with commas between them (default: all)')
    args = ap.parse_args(argv)

    if not sys.platform.startswith('linux'):
        log('The TERM check is for Linux only')
        return 0
    if shutil.which('Xvfb') is None:
        log('FAIL missing: Xvfb')
        return 1
    names = [n for n in args.only.split(',') if n] or list(CASES)
    unknown = [n for n in names if n not in CASES]
    if unknown:
        ap.error('there is no case %s' % ', '.join(unknown))

    engine = os.path.abspath(args.engine)
    with concurrent.futures.ThreadPoolExecutor(len(names)) as pool:
        results = list(pool.map(lambda name: run_case(engine, name), names))
    lines = ['%s %s: %s%s' % ('PASS' if ok else 'FAIL', name, CASES[name][2], ' (%s)' % detail if detail else '')
             for name, (ok, detail) in zip(names, results)]
    failed = [ok for ok, _ in results if not ok]
    lines.append('%d of %d cases passed' % (len(results) - len(failed), len(results)))
    text = '\n'.join(lines)
    log(text)
    if args.log:
        os.makedirs(os.path.dirname(os.path.abspath(args.log)), exist_ok=True)
        with open(args.log, 'w', encoding='utf-8') as f:
            f.write(text + '\n')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
