# For this branch only: how much of the stack one thing in a thing takes, when it is read
# and when it is worked out.
import os, subprocess, sys, tempfile

KINDS = ['abs(', 'the abs of', 'max(', 'script function', 'script function in a parameter', 'parentheses', 'powers',
         'char of', 'char 1 of', 'item of', 'array', 'index', 'format(', 'merge(', 'value(', 'there is', 'offset(', 'if', 'repeat']
here = os.path.dirname(os.path.abspath(__file__))

for named in sys.argv[1:]:
    name, engine = named.split('=', 1)
    print('== ' + name, flush=True)
    for kind in KINDS:
        folder = tempfile.mkdtemp()
        out = os.path.join(folder, 'out.txt')
        env = dict(os.environ, OXT_KIND=kind, OXT_OUT=out.replace('\\', '/'))
        try:
            p = subprocess.run([engine, '-ui', os.path.join(here, 'depth.livecodescript')], env=env, cwd=folder,
                               stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=300)
            code = hex(p.returncode & 0xFFFFFFFF)
        except subprocess.TimeoutExpired:
            code = 'stopped after 300 s'
        line = open(out).read().strip() if os.path.exists(out) else ''
        parts = line.split('\t')
        if len(parts) == 4:
            limit, worked, read = int(parts[1]), parts[2], parts[3]
            e = '%.0f' % (limit / int(worked)) if worked.isdigit() else '-'
            p = '%.0f' % ((8 * 1024 * 1024 - 131072) / int(read)) if read.isdigit() else '-'
            print('%-32s worked out: %-8s %5s bytes each; read: %-8s %5s bytes each' % (kind, worked, e, read, p), flush=True)
        else:
            print('%-32s exit %s: %s' % (kind, code, line), flush=True)
