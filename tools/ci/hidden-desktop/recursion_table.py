# For this branch only: how deep the forty kinds of handlers go that call themselves, with
# the recursionLimit an engine starts with. ENGINE... as name=path
import os, subprocess, sys

here = os.path.dirname(os.path.abspath(__file__))
stack = os.path.join(here, '..', '..', '..', 'tests', 'lcs', 'core', 'execution', '_recursion-depth.livecodescript')
tables = []
for named in sys.argv[1:]:
    name, engine = named.split('=', 1)
    p = subprocess.run([engine, '-ui', os.path.normpath(stack)], stdin=subprocess.DEVNULL, capture_output=True, timeout=300)
    rows = {}
    for line in p.stdout.decode('utf-8', 'replace').splitlines():
        w = line.split('\t')
        if len(w) >= 2:
            rows[w[0]] = (w[1], w[2] if len(w) > 2 else '')
    tables.append((name, rows))
    print('%s: exit %s, %d cases' % (name, p.returncode, len(rows)))
for what in tables[0][1]:
    print('%-24s %s' % (what, '  '.join('%s %s (%s)' % ((name,) + rows.get(what, ('-', '-'))) for name, rows in tables)))
