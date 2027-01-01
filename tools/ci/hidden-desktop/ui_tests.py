# For this branch only: the engine tests that need windows (TestSkipIfNot "ui"), run by engines
# with windows on this computer's own screen. ENGINES as name=folder; PART of PARTS of the files.
import os, re, subprocess, sys

here = os.path.dirname(os.path.abspath(__file__))
repo = os.path.normpath(os.path.join(here, '..', '..', '..'))
part, parts = int(os.environ.get('PART', '0')), int(os.environ.get('PARTS', '1'))
arch = os.environ.get('ARCH', 'x86_64')
root = os.path.join(repo, 'tests', 'lcs')
only = os.environ.get('ONLY', '')

names = []
for folder, dirs, files in os.walk(root):
    dirs.sort()
    for f in sorted(files):
        if f.endswith('.livecodescript') and not f.startswith(('_', '.')):
            text = open(os.path.join(folder, f), encoding='utf-8-sig', errors='replace').read()
            if re.search(r'TestSkipIfNot "(ui|clipboard)"', text):
                name = os.path.relpath(os.path.join(folder, f), root).replace('\\', '/')[:-len('.livecodescript')]
                if not only or re.search(only, name):
                    names.append(name)
names = names[part::parts]
print('%d files: %s' % (len(names), ' '.join(names)), flush=True)
pattern = '^lcs: (' + '|'.join(re.escape(n).replace('\\/', '/') for n in names) + '): '

if os.environ.get('MOUSE') and os.name == 'nt':
    # where the mouse of this computer is meanwhile: "x y" in parts of a hundred of the screen
    import ctypes
    user = ctypes.windll.user32
    user.SetProcessDPIAware()
    w, h = user.GetSystemMetrics(0), user.GetSystemMetrics(1)
    x, y = (int(v) for v in os.environ['MOUSE'].split())
    print('mouse: %s, screen %d x %d' % (user.SetCursorPos(x * (w - 1) // 100, y * (h - 1) // 100), w, h), flush=True)

if os.environ.get('WATCH') and os.name == 'nt':
    # says where the mouse is, and when it is somewhere else
    import ctypes, threading, time
    user = ctypes.windll.user32

    class Point(ctypes.Structure):
        _fields_ = [('x', ctypes.c_long), ('y', ctypes.c_long)]

    class Info(ctypes.Structure):
        _fields_ = [('size', ctypes.c_ulong), ('flags', ctypes.c_ulong), ('cursor', ctypes.c_void_p), ('at', Point)]

    class Last(ctypes.Structure):
        _fields_ = [('size', ctypes.c_uint), ('time', ctypes.c_uint)]

    def watch():
        before, started = None, time.monotonic()
        while True:
            at, info, last = Point(), Info(), Last()
            info.size, last.size = ctypes.sizeof(info), ctypes.sizeof(last)
            got = user.GetCursorPos(ctypes.byref(at))
            shown = user.GetCursorInfo(ctypes.byref(info))
            user.GetLastInputInfo(ctypes.byref(last))
            now = (got, at.x, at.y, shown, info.flags)
            if now != before:
                print('mouse at %.2f s: got %s, %d,%d, shown %s %s, last input at %d of %d' % (
                    (time.monotonic() - started,) + now + (last.time, ctypes.windll.kernel32.GetTickCount())), flush=True)
                before = now
            time.sleep(0.005)
    threading.Thread(target=watch, daemon=True).start()
    time.sleep(2)

os.makedirs('logs', exist_ok=True)
found = {}
for named in sys.argv[1:]:
    name, folder = named.split('=', 1)
    print('== ' + name, flush=True)
    log = os.path.join('logs', 'ui-' + name + '.log')
    p = subprocess.run([sys.executable, os.path.join(repo, 'tools', 'ci', 'run_engine_tests.py'), '--bin', folder, '--arch', arch,
                        '--suite', 'lcs', '--filter', pattern, '--with-windows', '.', '--jobs', '1', '--timeout', '90',
                        '--retries', '1', '--log', log],
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT, encoding='utf-8', errors='replace')
    rows = {}
    for line in p.stdout.splitlines():
        m = re.match(r'(PASS|FAIL|XFAIL|XPASS|SKIP|CRASH|FLAKY)\s+(.*?) \(with windows\)(.*)', line)
        if m:
            rows[m.group(2)] = (m.group(1), m.group(3).strip())
    found[name] = rows
    counts = {}
    for result, _ in rows.values():
        counts[result] = counts.get(result, 0) + 1
    print('%s: exit %s, %s' % (name, p.returncode, ', '.join('%d %s' % (n, r) for r, n in sorted(counts.items()))), flush=True)
    said = p.stdout.splitlines()
    print('\n'.join(l[:600] for l in said[-12:]))
    for line in said:
        if line.startswith('::error'):
            print(name + ' | ' + line[2:900])

# all that the tests said that failed
for name in found:
    said = open(os.path.join('logs', 'ui-' + name + '.log'), encoding='utf-8', errors='replace').read()
    for one in re.split(r'(?m)^(?=### )', said):
        if re.match(r'### (?!PASS|SKIP)', one) and '(with windows)' in one.split('\n', 1)[0]:
            print('%s | %s' % (name, one[:20000].replace('\n', '\n%s | ' % name)), flush=True)

newest = list(found)[0]
bad = []
for test, (result, how) in sorted(found[newest].items()):
    if result not in ('PASS', 'SKIP', 'XFAIL'):
        others = ', '.join('%s %s %s' % (n, *found[n].get(test, ('-', ''))) for n in found if n != newest)
        bad.append('%-5s %s %s (%s)' % (result, test, how, others))
print('== what fails with windows in ' + newest)
print('\n'.join(bad) or 'nothing')
print('== what another skips or does not know, and what was skipped')
skipped = [t for t, (r, _) in sorted(found[newest].items()) if r == 'SKIP']
print('%d skipped: %s' % (len(skipped), ', '.join(sorted(set(t.split(': ')[0] for t in skipped)))))
sys.exit(1 if bad else 0)
