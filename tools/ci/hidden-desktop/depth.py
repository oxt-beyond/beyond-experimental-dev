# For this branch only: how deep things can be in each other, per kind: to which depth
# there is a value, from which on an error, and where the engine ends.
import os, subprocess, sys, tempfile

KINDS = ['abs(', 'the abs of', 'max(', 'script function', 'parentheses', 'powers', 'char of', 'array', 'index']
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
            code = p.returncode & 0xFFFFFFFF
        except subprocess.TimeoutExpired:
            code = 'stopped after 300 s'
        lines = open(out).read().split('\n') if os.path.exists(out) else []
        last_value = first_error = last = ''
        count = None
        errors = {}
        for line in lines:
            if line.startswith('TRY'):
                count = last = line[4:]
            elif line.startswith('VALUE'):
                last_value = count
                last = ''
            elif line.startswith('ERROR'):
                if not first_error:
                    first_error = count
                errors.setdefault(line[6:60], count)
                last = ''
        print('%-16s exit %s; a value to %s; an error from %s; ended at %s; errors %s' %
              (kind, hex(code) if isinstance(code, int) else code, last_value, first_error, last or '-', errors), flush=True)
