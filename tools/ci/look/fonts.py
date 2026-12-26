"""fonts.py OLD NEW OUT: the table of fonts.livecodescript with two engines."""
import os
import subprocess
import sys

sys.stdout.reconfigure(encoding='utf-8', errors='replace')
script = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'fonts.livecodescript').replace('\\', '/')
for name, engine in (('before', sys.argv[1]), ('after', sys.argv[2])):
    out = os.path.join(os.path.abspath(sys.argv[3]), name)
    os.makedirs(out, exist_ok=True)
    try:
        subprocess.run([os.path.abspath(engine), script], env=dict(os.environ, LOOK_OUT=out.replace('\\', '/')), timeout=100)
    except subprocess.TimeoutExpired:
        print('it did not end')
    print('=== %s' % name)
    with open(os.path.join(out, 'log.txt'), encoding='utf-8') as f:
        for line in f.read().splitlines():
            cells = line.split('\t')
            bad = [c for c in cells[1:] if not c.endswith(': ok')]
            print('FONT %s %s | %s' % (name, cells[0], ', '.join(bad) or 'all printed'))
