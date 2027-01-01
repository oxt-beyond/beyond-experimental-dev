# For this branch only: how much of the stack each function takes that is in itself.
import os, subprocess, sys, tempfile

here = os.path.dirname(os.path.abspath(__file__))
parts = int(os.environ.get('PARTS', '4'))
for named in sys.argv[1:]:
    name, engine = named.split('=', 1)
    print('== ' + name, flush=True)
    runs = []
    for part in range(parts):
        folder = tempfile.mkdtemp()
        out = os.path.join(folder, 'out.txt')
        env = dict(os.environ, OXT_PART=str(part), OXT_PARTS=str(parts), OXT_OUT=out.replace('\\', '/'))
        runs.append((out, subprocess.Popen([engine, '-ui', os.path.join(here, 'depth-all.livecodescript')], env=env, cwd=folder,
                                           stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)))
    rows = []
    for out, p in runs:
        try:
            p.wait(timeout=900)
        except subprocess.TimeoutExpired:
            p.kill()
        lines = open(out).read().split('\n') if os.path.exists(out) else []
        if 'DONE' not in lines:
            print('a part ended early: exit %s, after %s' % (p.returncode, lines[-2:]))
        for line in lines:
            w = line.split('\t')
            if len(w) == 3:
                e = 400000 / int(w[1]) if int(w[1]) else 0
                r = (8 * 1024 * 1024 - 131072) / int(w[2]) if int(w[2]) else 0
                rows.append((e / r if r else 9, w[0], e, r))
    rows.sort(reverse=True)
    for ratio, what, e, r in rows:
        print('%5.2f  %-40s worked out %4.0f  read %4.0f' % (ratio, what, e, r))
    print('%d shapes' % len(rows), flush=True)
