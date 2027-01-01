# Whether an engine keeps something of each panel that it opened: what "leaks" finds, and the objects of a few classes that
# are alive, after the panels have been opened once, and after six more times
import collections, os, re, subprocess, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools', 'ci'))
import mac_panels_check as m
class P(m.Panels):
    to_open, to_close = 12, 4
test = m.PanelTest(os.path.abspath(sys.argv[1]), P())
test.make_files()
at, R, E = test.named_at, m.RETURN, m.ESCAPE
ROUND = [('answer files "Which?" with %s with type "Texts|txt|TEXT" or type "Data|dat"' % at('texts'), ('a', R), 'panel'),
         ('answer file "Which?" with %s as sheet' % at('texts'), (E,), 'sheet'),
         ('answer folder "Which?" with ' + at('folders'), ('i', R), 'panel'),
         ('ask file "Where?" with %s with type "Texts|txt" or type "Data|dat"' % at('save/name.txt'), (R,), 'panel'),
         ('ask file "Where?" with %s as sheet' % at('save/name.txt'), (E,), 'sheet'),
         ('answer color with "10,120,230"', (R,), 'colours'), ('answer color with "1,2,3"', (E,), 'colours'),
         ('put the executionContexts into it\nset the loc of this stack to 300,300\nset the cursor to hand\nplay "none"\nplaystop\nset the playLoudness to the playLoudness', (), None)]
def all_of_them():
    for opens, actions, kind in ROUND:
        script = 'put empty into it\ntry\n%s\ncatch e\nend try\nsay "x"' % opens
        try:
            if kind: test.answered(script, actions, kind, 1.5)
            else: test.do(script)
        except Exception as e: print('  ', opens[:40], 'FAILS', str(e)[:120])
def seen():
    pid = str(test.engine.proc.pid); out = {}
    r = subprocess.run(['sudo', 'leaks', '-groupByType', pid], capture_output=True, text=True, errors='replace')
    t = re.search(r'(\d+) leaks? for (\d+) total leaked bytes', r.stdout)
    out['leaks'] = (int(t.group(1)), int(t.group(2))) if t else (r.stderr or r.stdout)[-200:]
    global said; said = r.stdout
    h = subprocess.run(['sudo', 'heap', '-s', pid], capture_output=True, text=True, errors='replace').stdout
    n = collections.Counter()
    for line in h.splitlines():
        x = re.match(r'\s*(\d+)\s+(\d+)\s+[\d.]+\s+(\S+)', line)
        if x: n[x.group(3)] += int(x.group(1))
    return out, n
all_of_them(); all_of_them(); a, x = seen()
for _ in range(6): all_of_them()
b, y = seen()
print('leaks before', a['leaks'], 'after six more times', b['leaks'])
more = {c: y[c] - x[c] for c in y if y[c] - x[c] >= 6}
print('classes of which there are more, by six or more times six:')
for c, k in sorted(more.items(), key=lambda q: -q[1])[:45]: print('  %6d  %s' % (k, c))
print('the last list of leaks:'); print('\n'.join(l[:200] for l in said.splitlines()[:400] if re.search(r'ROOT|CYCLE|leaks for|<|OXT', l))[:5000])
test.close()
