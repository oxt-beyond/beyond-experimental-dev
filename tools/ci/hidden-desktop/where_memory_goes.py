#!/usr/bin/env python3
"""Branch only, a try: where the memory goes that grows while a field is typed in on
Windows. Counts some parts of the case "Typed", and lets Windows' umdh say by which
calls the memory was asked for that is there more of after each round."""

import glob
import os
import re
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import window_leak_check as wlc  # noqa: E402

MORE = '''
on caseTypedSelectBefore
   dispatch "caseTypedBefore"
end caseTypedSelectBefore

on caseTypedSelect
   set the defaultStack to "One"
   select after text of field "Text"
   select empty
   set the defaultStack to the short name of me
end caseTypedSelect

on caseTypedPutBefore
   dispatch "caseTypedBefore"
end caseTypedPutBefore

on caseTypedPut
   put "abc" into field "Text" of stack "One"
   wait 1 millisecond with messages
   put empty into field "Text" of stack "One"
end caseTypedPut

on caseTypedOneBefore
   dispatch "caseTypedBefore"
end caseTypedOneBefore

on caseTypedOne
   set the defaultStack to "One"
   select after text of field "Text"
   type "a"
   select empty
   put empty into field "Text"
   set the defaultStack to the short name of me
end caseTypedOne

on caseTypedManyBefore
   dispatch "caseTypedBefore"
end caseTypedManyBefore

on caseTypedMany
   set the defaultStack to "One"
   select after text of field "Text"
   type "abcdefghijklmnopqrstuvwxyz"
   select empty
   put empty into field "Text"
   set the defaultStack to the short name of me
end caseTypedMany

on caseTypedKeptBefore
   dispatch "caseTypedBefore"
   set the defaultStack to "One"
   select after text of field "Text"
   set the defaultStack to the short name of me
end caseTypedKeptBefore

on caseTypedKept
   set the defaultStack to "One"
   type "a"
   set the defaultStack to the short name of me
end caseTypedKept
'''


class Umdh(wlc.Windows):
    """Counts, and has umdh write down what is there"""
    def __init__(self, tool, folder, name):
        super().__init__()
        self.tool, self.folder, self.name, self.shots = tool, folder, name, []

    def start(self, process):
        super().start(process)
        self.pid = process.pid

    def count(self):
        counts = super().count()
        path = os.path.join(self.folder, '%s-%d.txt' % (self.name, len(self.shots)))
        out = subprocess.run([self.tool, '-p:%d' % self.pid, '-f:' + path], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        if not os.path.exists(path):
            print('umdh:', out.stdout.decode('utf-8', 'replace')[:600], flush=True)
        self.shots.append(path)
        return counts


def main():
    engine, times = sys.argv[1], int(sys.argv[2])
    with open(wlc.SCRIPT, encoding='utf-8') as f:
        text = f.read()
    folder = tempfile.mkdtemp()
    wlc.SCRIPT = os.path.join(folder, 'more.livecodescript')
    with open(wlc.SCRIPT, 'w', encoding='utf-8', newline='\n') as f:
        f.write(text + MORE)
    wlc.SECONDS = 300
    for name in ('Typed', 'TypedSelect', 'TypedPut', 'TypedOne', 'TypedMany', 'TypedKept'):
        counts, problem = wlc.rounds_of(engine, name, times, 4)
        if problem:
            print('FAIL', name, problem, flush=True)
            continue
        print('%-12s %s   KB after each round: %s' % (name, wlc.told(wlc.growth(counts, times)),
                                                      ' '.join('%.0f' % c['KB'] for c in counts)), flush=True)
    tools = [p for p in glob.glob(r'C:\Program Files (x86)\Windows Kits\10\Debuggers\x86\umdh.exe')]
    if not tools:
        print('no umdh: ' + ' '.join(glob.glob(r'C:\Program Files (x86)\Windows Kits\10\*')), flush=True)
        return
    flags = os.path.join(os.path.dirname(tools[0]), 'gflags.exe')
    print(subprocess.run([flags, '-i', os.path.basename(engine), '+ust'], stdout=subprocess.PIPE,
                         stderr=subprocess.STDOUT).stdout.decode('utf-8', 'replace'), flush=True)
    for name in sys.argv[3:]:
        counter = Umdh(tools[0], folder, name)
        counts, problem = wlc.rounds_of(engine, name, times, 4, counter)
        print('=====', name, problem or '', ' '.join('%.0f' % c['KB'] for c in counts), flush=True)
        shots = [s for s in counter.shots if os.path.exists(s)]
        if len(shots) < 3:
            continue
        out = subprocess.run([tools[0], '-d', shots[-2], shots[-1]], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
        said = out.stdout.decode('utf-8', 'replace')
        blocks = re.split(r'\n(?=[+-] +[0-9])', said)
        # (the most first, as umdh says them)
        for b in [b for b in blocks if b.startswith('+')][:14]:
            print('\n'.join(line[:150] for line in b.splitlines()[:30]), flush=True)
            print(flush=True)


if __name__ == '__main__':
    main()
