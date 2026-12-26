"""drivers.py ENGINE OUT PRINTER: runs drivers.livecodescript and shows what is in the files."""
import os
import re
import subprocess
import sys
import time

engine, out, printer = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), sys.argv[3]
sys.stdout.reconfigure(encoding='utf-8', errors='replace')
os.makedirs(out, exist_ok=True)
script = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'drivers.livecodescript').replace('\\', '/')
env = dict(os.environ, LOOK_OUT=out.replace('\\', '/'), LOOK_PRINTER=printer)
try:
    subprocess.run([engine, script], env=env, timeout=90)
except subprocess.TimeoutExpired:
    print('it did not end')
time.sleep(5)
for name in sorted(os.listdir(out)):
    with open(os.path.join(out, name), 'rb') as f:
        data = f.read()
    print('== %s: %d bytes, %r' % (name, len(data), data[:40]))
    if name.endswith('.txt'):
        print(data.decode('utf-8', 'replace'))
        continue
    if not name.endswith('.prn'):
        continue
    shown = 0
    inside = False
    for line in data.decode('latin-1').splitlines():
        # the pages' own drawing, and what the driver says of copies and colours
        if line.startswith('%%Page:'):
            inside = True
        if (inside and len(line) < 200 and shown < 90) or re.search(r'^%%Pages|NumCopies|[Cc]ollate|ColorModel|ProcessColor', line):
            print('   ' + line[:160])
            shown += 1
        if line.startswith(('%%PageTrailer', '%%Trailer')):
            inside = False
