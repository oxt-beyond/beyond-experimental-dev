"""For this branch only: runs letters.livecodescript in some engines, in turns, and says the
least time of each thing"""
import collections, os, shutil, subprocess, sys, tempfile

here = os.path.dirname(os.path.abspath(__file__))
engines = [a.split('=', 1) for a in sys.argv[1:]]
least = collections.OrderedDict()
for turn in range(3):
    for name, engine in engines:
        folder = tempfile.mkdtemp()
        out, font = os.path.join(folder, 'out.txt'), os.path.join(folder, 'font.ttf')
        fonts = os.path.join(os.environ.get('WINDIR', '/nowhere'), 'Fonts', 'tahomabd.ttf')
        if os.path.isfile(fonts):
            shutil.copyfile(fonts, font)
        env = dict(os.environ, OXT_OUT=out.replace('\\', '/'), OXT_FONT=font.replace('\\', '/'))
        p = subprocess.Popen([engine, os.path.join(here, 'letters.livecodescript')], env=env, cwd=folder, stdin=subprocess.DEVNULL)
        try:
            p.wait(300)
        except subprocess.TimeoutExpired:
            p.kill()
            print(name, 'did not end')
        text = open(out, encoding='utf-8', errors='replace').read() if os.path.exists(out) else 'nothing (exit %s)' % p.returncode
        for line in text.splitlines():
            if line.startswith('TIME '):
                what, ms = line.split()[1:]
                key = (what, name)
                least[key] = min(least.get(key, 1e9), float(ms))
            elif turn == 0 or line.startswith('ERROR') or not text.startswith('INFO'):
                print('%-12s %s' % (name, line), flush=True)
        shutil.rmtree(folder, ignore_errors=True)
print()
for what in dict.fromkeys(w for w, n in least):
    print('%-10s %s' % (what, '  '.join('%s %8.3f ms' % (n, least[what, n]) for n, e in engines if (what, n) in least)))
