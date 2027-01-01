# For this branch only: how long the things take that an app with windows does all the time.
#   speed.py [--rounds N] name=engine...
# Each engine does them in turn, and the least time of each counts.
import os, subprocess, sys, tempfile

here = os.path.dirname(os.path.abspath(__file__))
args = sys.argv[1:]
rounds = 3
if args and args[0] == '--rounds':
    rounds = int(args[1])
    args = args[2:]
engines = [a.split('=', 1) for a in args]
best = {name: {} for name, _ in engines}
names = []
for _ in range(rounds):
    for name, engine in engines:
        folder = tempfile.mkdtemp()
        out = os.path.join(folder, 'out.txt')
        p = subprocess.Popen([engine, os.path.join(here, 'speed.livecodescript')], cwd=folder,
                             env=dict(os.environ, OXT_OUT=out.replace('\\', '/')),
                             stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        try:
            code = p.wait(timeout=400)
        except subprocess.TimeoutExpired:
            p.kill()
            code = 'too long'
        lines = open(out).read().split('\n') if os.path.exists(out) else []
        if 'DONE' not in lines:
            print('%s ended early: %s' % (name, code))
        for line in lines:
            what, tab, took = line.partition('\t')
            if not tab:
                continue
            if what not in names:
                names.append(what)
            try:
                took = float(took)
            except ValueError:
                best[name].setdefault(what, took)
                continue
            old = best[name].get(what)
            best[name][what] = took if not isinstance(old, float) else min(old, took)
print('%-16s' % 'microseconds' + ''.join('%14s' % name for name, _ in engines) + '   the first to the last')
for what in names:
    row = [best[name].get(what) for name, _ in engines]
    text = '%-16s' % what + ''.join('%14s' % ('%.2f' % v if isinstance(v, float) else str(v)[:13]) for v in row)
    if isinstance(row[0], float) and isinstance(row[-1], float) and row[0]:
        text += '   %6.2f%s' % (row[-1] / row[0], '  <--' if row[-1] > 1.25 * row[0] else '')
    print(text)
