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
           and its memory

The first round fills what the engine and the system keep for the next time. What still
grows with each round after it is lost. With --before, an engine that does the same
things, often the newest release, is counted too: what grows only in the new one fails.
Without, whatever grows by one each time fails, but for the memory, which is only said.

Exit status 0 when nothing is lost, 1 when something is, or a case did not run.
"""

import argparse
import collections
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
        counts = collections.OrderedDict()
        bytes_ = 0
        for m in re.finditer(r'^\s*(\d+)\s+(\d+)\s+[\d.]+\s+(\S.*?)(?:\s{2,}.*)?$', out, re.M):
            counts[m.group(3)] = counts.get(m.group(3), 0) + int(m.group(1))
            bytes_ += int(m.group(2))
        if not counts:
            raise RuntimeError('"heap" says nothing of the engine: %s' % out[:500])
        counts['KB'] = bytes_ / 1024.0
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


def rounds_of(engine, names, times, rounds):
    """What the engine has after each round of each case: {case: [counts, ...]}, and what
    went wrong"""
    counter = {'windows': Windows, 'mac': Mac, 'linux': Linux}[PLATFORM]()
    folder = tempfile.mkdtemp(prefix='window-leak-')
    env = dict(os.environ, OXT_FOLDER=folder.replace('\\', '/'), OXT_CASES=','.join(names), OXT_TIMES=str(times),
               OXT_ROUNDS=str(rounds))
    found = collections.OrderedDict()
    said = 'nothing'
    process = subprocess.Popen([os.path.abspath(engine), SCRIPT], env=env, cwd=folder, stdin=subprocess.DEVNULL)
    try:
        counter.start(process)
        number, last = 1, time.time()
        while True:
            path = os.path.join(folder, 'said%d' % number)
            if os.path.exists(path):
                with open(path, encoding='utf-8', errors='replace') as f:
                    said = f.read()
                if said == 'over':
                    with open(os.path.join(folder, 'seen%d' % number), 'w'):
                        pass
                    process.wait(30)
                    return found, None
                if said.startswith('ERROR'):
                    return found, said
                found.setdefault(said.split()[0], []).append(counter.count())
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
    least of the rounds, as something that is kept for the next time comes only once"""
    names = collections.OrderedDict((n, None) for c in counts for n in c)
    return collections.OrderedDict(
        (n, min(b.get(n, 0) - a.get(n, 0) for a, b in zip(counts, counts[1:])) / float(times)) for n in names)


def judge(name, new, old, times, log):
    """Says what grows in a case. Whether nothing is lost in the new engine"""
    grows = growth(new, times)
    before = growth(old, times) if old else {}
    lost = [n for n, g in grows.items() if n != 'KB' and g >= LOST and g >= before.get(n, 0) + LOST]
    said = ['%s %+.2f' % (n, g) for n, g in grows.items() if g >= LOST and n != 'KB'][:12]
    was = ['%s %+.2f' % (n, g) for n, g in before.items() if g >= LOST and n != 'KB'][:12]
    log('%-5s %-18s memory %+7.2f KB each time%s%s%s' % (
        'LOST' if lost else 'ok', name, grows['KB'],
        ' (before %+.2f)' % before['KB'] if before else '',
        '; more each time: ' + ', '.join(said) if said else '',
        '; before: ' + ', '.join(was) if was else ''))
    return not lost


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

    names = args.only or [n for n in cases() if n not in NOT_FOR.get(PLATFORM, {})]
    results = []
    wrong = 0
    left, problem = rounds_of(args.engine, [LEFT], args.times, args.rounds)
    if problem or judge(LEFT, left[LEFT], [], args.times, lambda text: log('      ' + text[6:])):
        log('FAIL  a stack that is left open each time was not counted: %s' % (problem or left))
        return 1
    for engine in [args.engine] + ([args.before] if args.before else []):
        found, problem = {}, None
        for name in names:
            # (each in an engine of its own: one that fails takes no other with it)
            one, problem = rounds_of(engine, [name], args.times, args.rounds)
            found.update(one)
            if problem:
                log('FAIL  %-18s %s: %s' % (name, os.path.basename(engine), problem))
                wrong += engine == args.engine
        results.append(found)
    for name in names:
        new = results[0].get(name, [])
        if len(new) < args.rounds:
            continue
        old = results[1].get(name, []) if args.before else []
        wrong += not judge(name, new, old if len(old) == args.rounds else [], args.times, log)
    log('%d cases, %d wrong' % (len(names), wrong))
    if args.log:
        with open(args.log, 'w', encoding='utf-8') as f:
            f.write('\n'.join(lines) + '\n')
    return 1 if wrong else 0


if __name__ == '__main__':
    sys.exit(main())
