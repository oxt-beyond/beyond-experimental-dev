#!/usr/bin/env python3
"""Branch only, a try: a script that puts text into a field again and again on Windows:
does the memory go on growing, with which part of it, and who asked for that memory.

usage: where_put_goes.py ENGINE DEBUGGERS SYMBOLS"""
import collections
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import window_leak_check as wlc  # noqa: E402

MORE = '''
on casePutBefore
   dispatch "caseTypedBefore"
end casePutBefore

on casePut
   put "abc" into field "Text" of stack "One"
   wait 1 millisecond with messages
   put empty into field "Text" of stack "One"
end casePut

on casePutNoWaitBefore
   dispatch "caseTypedBefore"
end casePutNoWaitBefore

on casePutNoWait
   put "abc" into field "Text" of stack "One"
   put empty into field "Text" of stack "One"
end casePutNoWait

on casePutSameBefore
   dispatch "caseTypedBefore"
   put "abc" into field "Text" of stack "One"
end casePutSameBefore

on casePutSame
   set the textColor of field "Text" of stack "One" to "red"
   wait 1 millisecond with messages
   set the textColor of field "Text" of stack "One" to "blue"
end casePutSame

on caseWaitOnlyBefore
   dispatch "caseTypedBefore"
end caseWaitOnlyBefore

on caseWaitOnly
   wait 1 millisecond with messages
end caseWaitOnly

on casePutLabelBefore
   dispatch "caseTypedBefore"
   set the defaultStack to "One"
   create graphic "Shape"
   set the style of graphic "Shape" to "rectangle"
   set the opaque of graphic "Shape" to true
   set the rect of graphic "Shape" to 20,20,80,80
   set the defaultStack to the short name of me
end casePutLabelBefore

on casePutLabel
   set the backColor of graphic "Shape" of stack "One" to "red"
   wait 1 millisecond with messages
   set the backColor of graphic "Shape" of stack "One" to "blue"
end casePutLabel
'''


class Umdh(wlc.Windows):
    """Counts, and has umdh write down what is there after some of the rounds"""
    def __init__(self, tool, folder, at):
        super().__init__()
        self.tool, self.folder, self.at, self.shots, self.rounds = tool, folder, at, [], 0

    def start(self, process):
        super().start(process)
        self.pid = process.pid

    def count(self):
        counts = super().count()
        self.rounds += 1
        if self.rounds in self.at:
            path = os.path.join(self.folder, 'shot%d.txt' % self.rounds)
            out = subprocess.run([self.tool, '-p:%d' % self.pid, '-f:' + path], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            print('umdh', self.rounds, out.returncode, os.path.getsize(path) if os.path.exists(path) else 'nothing',
                  out.stdout.decode('utf-8', 'replace')[:600], flush=True)
            self.shots.append(path)
        return counts


class Cdb(Umdh):
    """The same with the debugger, which only looks (-pv)"""
    def ask(self, what):
        out = subprocess.run([self.tool, '-pv', '-p', str(self.pid), '-c', what + '; q'], stdout=subprocess.PIPE,
                             stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, timeout=600)
        return out.stdout.decode('utf-8', 'replace')

    def count(self):
        counts = wlc.Windows.count(self)
        self.rounds += 1
        if self.rounds in self.at:
            said = self.ask('!heap -stat -h 0 -grp B 0n60')
            self.shots.append(said)
            sizes = [dict((int(s, 16), int(n, 16)) for s, n in re.findall(r'^ +([0-9a-f]+) +([0-9a-f]+) +- +[0-9a-f]+', shot, re.M))
                     for shot in self.shots]
            if len(sizes) == 1:
                print(said[:3000], flush=True)
            else:
                more = sorted(((n - sizes[0].get(s, 0)) * s, s, n - sizes[0].get(s, 0)) for s, n in sizes[1].items())[::-1]
                for size, s, n in more[:12]:
                    print('  %8d bytes more in %6d blocks of %d' % (size, n, s), flush=True)
                for size, s, n in more[:4]:
                    blocks = re.findall(r'^ +([0-9a-f`]{8,17}) +[0-9a-f]+ +[0-9a-f]+ +\[', self.ask('!heap -flt s %x' % s), re.M)
                    print('=== of %d bytes: %d blocks' % (s, len(blocks)), flush=True)
                    for b in blocks[-40::20]:
                        print(self.ask('!heap -p -a %s; db %s L80' % (b, b))[-3500:], flush=True)
        return counts


def main():
    engine, debuggers, symbols = sys.argv[1:4]
    times = 50
    with open(wlc.SCRIPT, encoding='utf-8') as f:
        text = f.read()
    folder = tempfile.mkdtemp()
    wlc.SCRIPT = os.path.join(folder, 'more.livecodescript')
    with open(wlc.SCRIPT, 'w', encoding='utf-8', newline='\n') as f:
        f.write(text + MORE)
    wlc.SECONDS = 900
    os.environ['_NT_SYMBOL_PATH'] = '%s;srv*%s*https://msdl.microsoft.com/download/symbols' % (symbols, os.path.join(folder, 'symbols'))
    for name, rounds in (('Put', 160), ('PutNoWait', 30), ('PutSame', 30), ('WaitOnly', 30), ('PutLabel', 30)):
        counts, problem = wlc.rounds_of(engine, name, times, rounds)
        print('%-10s %s\n   KB: %s' % (name, problem or '', ' '.join('%.0f' % c['KB'] for c in counts[::4] + counts[-1:])), flush=True)
    flags = os.path.join(debuggers, 'gflags.exe')
    print(subprocess.run([flags, '-i', os.path.basename(engine), '+ust'], stdout=subprocess.PIPE,
                         stderr=subprocess.STDOUT).stdout.decode('utf-8', 'replace'), flush=True)
    counter = Umdh(os.path.join(debuggers, 'umdh.exe'), folder, (20, 60))
    counts, problem = wlc.rounds_of(engine, 'Put', times, 61, counter)
    print('===== umdh', problem or '', ' '.join('%.0f' % c['KB'] for c in counts[::4]), flush=True)
    shots = [s for s in counter.shots if os.path.exists(s)]
    if len(shots) == 2:
        out = subprocess.run([counter.tool, '-d', shots[0], shots[1]], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
        said = out.stdout.decode('utf-8', 'replace')
        blocks = [b for b in re.split(r'\n(?=[+-] +[0-9])', said) if b.startswith('+')]
        print('%d places have more' % len(blocks), flush=True)
        for b in blocks[:16]:
            print('\n'.join(line[:170] for line in b.splitlines()[:40]), flush=True)
            print(flush=True)
    counter = Cdb(os.path.join(debuggers, 'cdb.exe'), folder, (20, 60))
    counts, problem = wlc.rounds_of(engine, 'Put', times, 61, counter)
    print('===== cdb', problem or '', ' '.join('%.0f' % c['KB'] for c in counts[::4]), flush=True)


if __name__ == '__main__':
    main()
