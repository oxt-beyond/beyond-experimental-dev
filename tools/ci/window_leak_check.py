#!/usr/bin/env python3
# Copyright (C) 2027 OXT-Beyond contributors.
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

"""Check that the engine gives back what it asks the system for to show windows.

  python3 tools/ci/window_leak_check.py --engine FILE [--before FILE]
      [--only NAME]... [--times N] [--log FILE]

A script (window-leak-check.livecodescript) does what scripts do with windows, and takes
it back at once: it opens and closes a stack, hides and shows it, gives it a shape, a
cursor, a menu bar and so on. Each is done --times times, and that --rounds times over.
After each round this program counts what the engine has:

  Windows  its objects for drawing (GDI) and for windows (USER), of which Windows gives a
           program 10,000 and then no more, its handles and its memory
  macOS    its objects by their class, as "heap" lists them, and its memory
  Linux    what it has on the X server (windows, pictures, graphics contexts, cursors),
           and its memory. It has a screen of its own there (Xvfb), with openbox

The first round fills what the engine and the system keep for the next time. What still
grows with each round after it is lost: an object each time, or as much memory as KB says.
With --before, an engine that does the same things, often the newest release, is counted
too, and only what grows more in the new one is lost.

Needs Xvfb, openbox and libXRes (libxres1) on Linux, and on a Mac an account that may use
sudo without a password, as "heap" looks into another program for root only. Exit status 0
when nothing is lost, 1 when something is, or a case did not run.
"""

import argparse
import collections
import contextlib
import ctypes
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
SCRIPT = os.path.join(HERE, 'window-leak-check.livecodescript')
PLATFORM = {'win32': 'windows', 'darwin': 'mac'}.get(sys.platform, 'linux')
SECONDS = 60
# What is there so often more each time is lost, not kept for the next time
LOST = 0.5
# And so many KB more. Linux says to the KB what a program has. On the others memory comes
# and goes in larger pieces; what a window draws into is several hundred KB
KB = {'linux': 1.0, 'windows': 20.0, 'mac': 50.0}
# What a system itself keeps of some cases, and how much more of it may be there each time
# for that. A small program that has nothing of the engine in it has as many objects more
KEEPS = {
    'mac': {
        # A tracking area for each size that a window had, since macOS 26. What the window drew
        # into before is kept for a while: the memory goes up and down, and does not grow
        'MoveAndSize': {'NSTrackingArea': 2.5, 'KB': 200.0},
        # A dictionary for each picture of the screen
        'Screenshots': {'NSMutableDictionary': 2.5, 'NSMutableDictionary (Storage)': 2.5},
    },
}
# The case that leaves a window behind each time. A run that does not see it cannot count
LEFT = 'LeftOpen'
# Cases that are left out on a platform, and why
NOT_FOR = {
    'mac': {'Minimized': 'the Dock takes half a second for each'},
}


def cases():
    """What the script can do: each handler "case<name>" """
    with open(SCRIPT, encoding='utf-8') as f:
        return [n for n in re.findall(r'^on case(\w+)$', f.read(), re.M) if not n.endswith('Before') and n != LEFT]


class Windows(object):
    def __init__(self):
        from ctypes import wintypes as w
        self.kernel, self.user = ctypes.WinDLL('kernel32'), ctypes.WinDLL('user32')
        self.psapi = ctypes.WinDLL('psapi')
        self.kernel.OpenProcess.restype = w.HANDLE
        self.kernel.OpenProcess.argtypes = [w.DWORD, w.BOOL, w.DWORD]
        self.user.GetGuiResources.argtypes = [w.HANDLE, w.DWORD]
        self.kernel.GetProcessHandleCount.argtypes = [w.HANDLE, ctypes.POINTER(w.DWORD)]
        self.psapi.GetProcessMemoryInfo.argtypes = [w.HANDLE, ctypes.c_void_p, w.DWORD]
        self.handle = None

    def start(self, process):
        self.handle = self.kernel.OpenProcess(0x0410, False, process.pid)
        if not self.handle:
            raise RuntimeError('the engine cannot be looked at')

    def count(self):
        from ctypes import wintypes as w

        class Memory(ctypes.Structure):
            _fields_ = [('cb', w.DWORD), ('faults', w.DWORD)] + [(n, ctypes.c_size_t) for n in (
                'peak', 'working', 'peak_paged', 'paged', 'peak_nonpaged', 'nonpaged', 'pagefile', 'peak_pagefile', 'private')]
        handles, memory = w.DWORD(), Memory()
        self.kernel.GetProcessHandleCount(self.handle, ctypes.byref(handles))
        self.psapi.GetProcessMemoryInfo(self.handle, ctypes.byref(memory), ctypes.sizeof(memory))
        return collections.OrderedDict([
            ('GDI objects', self.user.GetGuiResources(self.handle, 0)),
            ('USER objects', self.user.GetGuiResources(self.handle, 1)),
            ('handles', handles.value), ('KB', memory.private / 1024.0)])


class Mac(object):
    def start(self, process):
        self.pid = process.pid

    def count(self):
        out = subprocess.run(['sudo', '-n', 'heap', str(self.pid)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                             timeout=120).stdout.decode('utf-8', 'replace')
        counts = self.classes(out)
        if len(counts) < 2:
            raise RuntimeError('"heap" says nothing of the engine: %s' % out[:500])
        return counts

    @staticmethod
    def classes(out):
        """How many there are of each class in what "heap" says. What has no class is
        left to the memory: it is counted by the size of its piece"""
        counts, size = collections.OrderedDict(), 0
        for m in re.finditer(r'^ *(\d+) +(\d+) +[\d.]+ +(\S.*?)(?: {2,}.*)?$', out, re.M):
            size += int(m.group(2))
            if not m.group(3).startswith(('non-object', 'malloc')):
                counts[m.group(3)] = counts.get(m.group(3), 0) + int(m.group(1))
        counts['KB'] = size / 1024.0
        return counts


class Linux(object):
    """With the X server's own count of what each program has (XRes)"""
    class Client(ctypes.Structure):
        _fields_ = [('base', ctypes.c_ulong), ('mask', ctypes.c_ulong)]

    class Kind(ctypes.Structure):
        _fields_ = [('atom', ctypes.c_ulong), ('count', ctypes.c_uint)]

    def __init__(self):
        self.x = ctypes.CDLL('libX11.so.6')
        self.res = ctypes.CDLL('libXRes.so.1')
        self.x.XOpenDisplay.restype = ctypes.c_void_p
        self.x.XGetAtomName.restype = ctypes.c_void_p
        self.x.XGetAtomName.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
        self.x.XFree.argtypes = [ctypes.c_void_p]
        self.display = self.x.XOpenDisplay(None)
        if not self.display:
            raise RuntimeError('there is no screen')
        self.others = set(self.clients())

    def clients(self):
        number, clients = ctypes.c_int(), ctypes.POINTER(self.Client)()
        if not self.res.XResQueryClients(ctypes.c_void_p(self.display), ctypes.byref(number), ctypes.byref(clients)):
            raise RuntimeError('the X server does not count (XRes)')
        found = [clients[i].base for i in range(number.value)]
        self.x.XFree(clients)
        return found

    def start(self, process):
        self.pid = process.pid

    def count(self):
        counts = collections.OrderedDict()
        for base in self.clients():
            if base in self.others:
                continue
            number, kinds = ctypes.c_int(), ctypes.POINTER(self.Kind)()
            self.res.XResQueryClientResources(ctypes.c_void_p(self.display), ctypes.c_ulong(base), ctypes.byref(number),
                                              ctypes.byref(kinds))
            for i in range(number.value):
                name = self.x.XGetAtomName(self.display, kinds[i].atom)
                text = ctypes.string_at(name).decode() if name else '?'
                self.x.XFree(name)
                counts[text] = counts.get(text, 0) + kinds[i].count
            self.x.XFree(kinds)
        with open('/proc/%d/smaps_rollup' % self.pid) as f:
            counts['KB'] = float(re.search(r'^Private_Dirty:\s+(\d+)', f.read(), re.M).group(1))
        return counts


@contextlib.contextmanager
def own_screen():
    """A screen of its own on Linux, with a window manager"""
    from run_engine_tests import Screen, end_process
    with Screen() as display:
        os.environ['DISPLAY'] = display
        manager = subprocess.Popen(['openbox', '--sm-disable'], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                                   stderr=subprocess.DEVNULL)
        try:
            x = ctypes.CDLL('libX11.so.6')
            x.XOpenDisplay.restype = ctypes.c_void_p
            x.XInternAtom.restype = x.XGetSelectionOwner.restype = ctypes.c_ulong
            x.XInternAtom.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_int]
            x.XGetSelectionOwner.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
            x.XCloseDisplay.argtypes = [ctypes.c_void_p]
            screen = x.XOpenDisplay(None)
            # (each window manager has this one while it runs)
            runs, end = x.XInternAtom(screen, b'WM_S0', 0), time.time() + 30
            while not x.XGetSelectionOwner(screen, runs):
                if time.time() > end or manager.poll() is not None:
                    raise RuntimeError('openbox did not start')
                time.sleep(0.05)
            x.XCloseDisplay(screen)
            yield
        finally:
            end_process(manager)


def rounds_of(engine, name, times, rounds, counter=None):
    """What the engine has after each round of a case, and what went wrong"""
    counter = counter or {'windows': Windows, 'mac': Mac, 'linux': Linux}[PLATFORM]()
    folder = tempfile.mkdtemp(prefix='window-leak-')
    env = dict(os.environ, OXT_FOLDER=folder.replace('\\', '/'), OXT_CASE=name, OXT_TIMES=str(times), OXT_ROUNDS=str(rounds))
    found = []
    said = 'nothing'
    process = subprocess.Popen([os.path.abspath(engine), SCRIPT], env=env, cwd=folder, stdin=subprocess.DEVNULL)
    try:
        counter.start(process)
        number, last = 1, time.time()
        while True:
            text = None
            try:
                with open(os.path.join(folder, 'said%d' % number), encoding='utf-8', errors='replace') as f:
                    text = f.read()
            except OSError:
                # (not there yet, or a virus scanner has it first)
                pass
            if text is not None:
                said = text
                if said == 'over':
                    with open(os.path.join(folder, 'seen%d' % number), 'w'):
                        pass
                    process.wait(30)
                    return found, None
                if said.startswith('ERROR'):
                    return found, said
                found.append(counter.count())
                with open(os.path.join(folder, 'seen%d' % number), 'w'):
                    pass
                number, last = number + 1, time.time()
            elif process.poll() is not None:
                return found, 'the engine ended with %s after "%s"' % (process.returncode, said)
            elif time.time() - last > SECONDS:
                return found, 'nothing came for %d seconds after "%s"' % (SECONDS, said)
            time.sleep(0.005)
    finally:
        if process.poll() is None:
            process.kill()
            process.wait()
        shutil.rmtree(folder, ignore_errors=True)


def growth(counts, times):
    """How much more there is of each after every time, once the first round is over: the
    least of the rounds, as what is kept for the next time comes only once"""
    names = collections.OrderedDict((n, None) for c in counts for n in c)
    return collections.OrderedDict(
        (n, min(b.get(n, 0) - a.get(n, 0) for a, b in zip(counts, counts[1:])) / float(times)) for n in names)


def lost(grows, before=None, name=None):
    """What there is more of each time, and was not with the engine before, and is not what
    the system keeps of this case"""
    before, keeps = before or {}, KEEPS.get(PLATFORM, {}).get(name, {})
    limits = {n: (KB[PLATFORM] if n == 'KB' else LOST) + max(before.get(n, 0), 0) for n in grows}
    return [n for n, g in grows.items() if g >= max(limits[n], keeps.get(n, 0))]


def told(grows):
    """What there is more of each time, and the memory"""
    more = sorted((n for n in lost(grows) if n != 'KB'), key=lambda n: -grows[n])
    return 'memory %+.2f KB' % grows['KB'] + ''.join(', %s %+.2f' % (n, grows[n]) for n in more[:12])


def judge(name, new, old, times, log):
    """Says what there is more of each time. Whether nothing is lost that was not before"""
    grows = growth(new, times)
    before = growth(old, times) if old else None
    wrong = lost(grows, before, name)
    log('%-5s %-20s %s%s' % ('LOST' if wrong else 'ok', name, told(grows), '; before: ' + told(before) if before else ''))
    return not wrong


def check(args, log):
    """Counts each case. How many are wrong"""
    names = args.only or [n for n in cases() if n not in NOT_FOR.get(PLATFORM, {})]
    left, problem = rounds_of(args.engine, LEFT, args.times, args.rounds)
    if problem or not [n for n in lost(growth(left, args.times)) if n != 'KB']:
        log('FAIL  a stack that is left open each time was not counted: %s' % (problem or left))
        return 1
    log('      a stack that is left open each time: %s' % told(growth(left, args.times)))
    wrong = 0
    for name in names:
        # (each in an engine of its own: one that fails takes no other with it)
        new, problem = rounds_of(args.engine, name, args.times, args.rounds)
        if problem:
            log('FAIL  %-20s %s' % (name, problem))
            wrong += 1
            continue
        old = []
        if args.before:
            old, problem = rounds_of(args.before, name, args.times, args.rounds)
            if problem:
                log('      %-20s does not run with the engine before: %s' % (name, problem))
                old = []
        wrong += not judge(name, new, old, args.times, log)
    log('%d cases, %d wrong' % (len(names), wrong))
    return wrong


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--engine', required=True, help='the standalone engine to check')
    ap.add_argument('--before', help='one that does the same things, as the newest release')
    ap.add_argument('--only', action='append', metavar='NAME', help='only this case (may be given more than once)')
    ap.add_argument('--times', type=int, default=50)
    ap.add_argument('--rounds', type=int, default=4)
    ap.add_argument('--log', help='write what is said to this file too')
    args = ap.parse_args(argv)
    lines = []

    def log(text):
        print(text, flush=True)
        lines.append(text)

    try:
        with own_screen() if PLATFORM == 'linux' else contextlib.nullcontext():
            return 1 if check(args, log) else 0
    finally:
        if args.log:
            with open(args.log, 'w', encoding='utf-8') as f:
                f.write('\n'.join(lines) + '\n')


if __name__ == '__main__':
    sys.exit(main())
