#!/usr/bin/env python3
"""windows_android.py SDK WORK WHICH...: runs the app of each (WORK/windows-<which>/out/debug.apk) in turn on
the emulator and compares what each run wrote (metrics.txt) program by program. A program that the same engine
does in two ways is luck; one that each engine always does the same way, and not the other's, is a difference.
An app that crashes is started again and goes on with the next program; each crash is printed once per place."""
import os
import re
import sys
import time
from collections import Counter

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import drawing_diff_android as da  # noqa: E402

FOLDER = '%s/%s' % (da.FILES, da.OUT_FOLDER)
MOST_CRASHES = 60


class Device(da.Device):
    def said(self, *cmd):
        return self.a(*cmd, timeout=60)[1].decode('utf-8', 'replace').replace('\r\n', '\n')

    def sizes(self):
        return self.said('shell', 'stat -c %%s-%%Y %s/now.txt %s/metrics.txt %s/log.txt 2>/dev/null' % ((FOLDER,) * 3))

    def alive(self):
        return bool(self.said('shell', 'pidof %s' % da.IDENTIFIER).strip())

    def crash(self):
        lines = [re.sub(r'/data/app/\S*/', '', x) for x in self.said('logcat', '-d', '-b', 'crash', '-v', 'raw').splitlines()]
        return lines[-90:]


def place(crash):
    """The first frames of a crash in the engine."""
    found = [re.sub(r'\+\d+\)$', '', x.split('librevandroid.so (')[1]) for x in crash if 'librevandroid.so (' in x]
    return ' < '.join(re.sub(r'\(.*', '', x) for x in found[:5]).replace('OXT', 'MC') or 'no frame of the engine'


def run(device, apk, out, places):
    device.install(apk)
    try:
        device.root()
        device.said('shell', 'settings put global hide_error_dialogs 1')
        crashes = 0
        while True:
            device.said('logcat', '-b', 'all', '-c')
            device.start()
            began = last = time.time()
            sizes, stuck = '', False
            while True:
                time.sleep(1)
                text, now = device.log_text(), device.sizes()
                if da.finished(text):
                    break
                if now != sizes:
                    sizes, last = now, time.time()
                elif time.time() - last > 60:
                    stuck = True
                    break
                if time.time() - began > 5 and not device.alive():
                    break
            if da.finished(text):
                time.sleep(2)
                break
            crashes += 1
            crash = ['(it did nothing for 60 seconds)'] if stuck else device.crash()
            where = place(crash)
            places[where] += 1
            if places[where] == 1:
                print('==== a crash at %s\n%s\n---- after\n%s' % (
                    where, '\n'.join(crash), device.said('shell', 'tail -n 45 %s/now.txt' % FOLDER)), flush=True)
            device.stop()
            if crashes >= MOST_CRASHES:
                raise da.NotARun('%d crashes' % crashes)
        device.stop()
        da.unpack(device.archive(), os.path.abspath(out))
        return text
    finally:
        device.uninstall()


def programs(path):
    found, now = {}, None
    with open(path, encoding='utf-8', errors='replace') as f:
        # (the folder of an installed app has a name made at random)
        for line in re.sub(r'/data/app/\S*?/base\.apk', 'APP', f.read()).splitlines():
            if line.startswith('SEED '):
                now = found.setdefault(line, [])
            elif now is not None:
                now.append(line)
    return found


def main():
    sdk, work, order = sys.argv[1], sys.argv[2], sys.argv[3:]
    runs, places = {}, {}
    for turn, which in enumerate(order):
        device = Device(da.adb_path(sdk), 'emulator-5554')
        out, began = os.path.join(work, 'run-%d-%s' % (turn, which)), time.time()
        here = places.setdefault(which, Counter())
        try:
            said = run(device, os.path.join(work, 'windows-' + which, 'out', 'debug.apk'), out, here)
        except da.NotARun as e:
            said = 'NOT A RUN: %s' % e
        print('%s in %d s: %s' % (which, time.time() - began, said), flush=True)
        if 'DONE' in said:
            runs.setdefault(which, []).append(programs(os.path.join(out, 'metrics.txt')))
    for which, here in places.items():
        for where, times in here.most_common():
            print('%s crashed %d times at %s' % (which, times, where))
    bad = bool(places.get('new'))
    if 'old' not in order:
        return 'the new engine crashes' if bad or not runs else 0
    if len(runs.get('old', [])) < 2 or len(runs.get('new', [])) < 2:
        return 'not every run ended'
    same = luck = crashed = 0
    different = []
    for seed in runs['old'][0]:
        old, new = ([x.get(seed) or ['none'] for x in runs[y]] for y in ('old', 'new'))
        if any(x in old for x in new):
            same += 1
        elif any(x[-1] == 'CRASHED' for x in old) and not any(x[-1] == 'CRASHED' for x in new):
            crashed += 1
        elif old[0] == old[1] and new[0] == new[1]:
            different.append(seed)
        else:
            luck += 1
            print('%s is luck: the same engine does it in two ways' % seed)
    print('%d programs, %d lines in the first run: %d the same, %d luck, %d crash only the old one, %d different' % (
        len(runs['old'][0]), sum(len(x) for x in runs['old'][0].values()), same, luck, crashed, len(different)))
    for seed in different[:12]:
        old, new = runs['old'][0][seed], runs['new'][0][seed]
        at = next((i for i, (a, b) in enumerate(zip(old, new)) if a != b), min(len(old), len(new)))
        print('---- %s, from its line %d' % (seed, at))
        for line in old[max(0, at - 14):at]:
            print('      ' + line)
        for line in old[at:at + 6]:
            print('  old ' + line)
        for line in new[at:at + 6]:
            print('  new ' + line)
    return 'the two engines do not do the same' if different else 'the new engine crashes' if bad else 0


if __name__ == '__main__':
    sys.exit(main())
