"""For a trial only: the printed card's check with an engine put into the
released package, and an engine test on a screen of the same scale, told as
notices: print-temporary.py PACKAGE PLATFORM ENGINE PERCENT|0 EXPECTED-EXIT
TIMES, the engine test that many times"""
import collections
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
TEMP = os.environ.get('RUNNER_TEMP') or '/tmp'
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'oxt'))
sys.path.insert(0, HERE)
import package  # noqa: E402
import run_livecode_check as rlc  # noqa: E402
import standalone_check  # noqa: E402
import windows_screen  # noqa: E402


def notice(title, text, kind='notice'):
    text = text.replace('%', '%25').replace('\r', '').replace('\n', '%0A')
    print('::%s title=%s::%s' % (kind, title, text[:3900]), flush=True)


def main():
    zip_name, platform, engine, percent, want, times = sys.argv[1:7]
    percent, want = int(percent), int(want)
    p = package.PLATFORMS[platform]
    dest = os.path.join(TEMP, 'unpacked')
    os.makedirs(dest)
    rlc.extract_package(os.path.abspath(zip_name), dest)
    root = os.path.join(dest, os.listdir(dest)[0])
    args = type('A', (), dict(bin_dir=None, install=root, package=None, engine=None))()
    lay = rlc.find_layout(args, p, [])
    runtime = os.path.join(lay.tools, *standalone_check.RUNTIMES[standalone_check.own_target(p)].split('/'))
    os.remove(runtime)
    shutil.copy2(engine, runtime)
    log, out = os.path.join(TEMP, 'check.log'), os.path.join(TEMP, 'pages')
    code = subprocess.run([sys.executable, os.path.join(HERE, 'print_appearance_check.py'), '--install', root,
                           '--platform', platform, '--out', out, '--log', log]
                          + (['--scale', str(percent)] if percent else []),
                          env=dict(os.environ, GITHUB_ACTIONS='')).returncode
    said = open(log, encoding='utf-8').read() if os.path.exists(log) else 'no log'
    screen = windows_screen.Screen()
    notice('check: exit %d' % code, said + '\nthe screen afterwards: %dx%d, %d percent' % (screen.size() + screen.scale()[:1]))
    # an engine test, on such a screen, by an engine that draws in its pixels
    test = os.path.join(os.path.dirname(os.path.abspath(engine)), 'test-engine.exe')
    shutil.copy2(engine, test)
    put_back = None
    if percent:
        windows_screen.draw_in_pixels(test)
        put_back = windows_screen.set_scale(percent)
    told = []
    for how in (['-ui'], []):
        ends, said = collections.Counter(), {}
        for _ in range(int(times)):
            r = subprocess.run([test] + how + ['_testrunner.livecodescript', 'invoke',
                                'lcs/core/interface/snapshot-larger-controls.livecodescript', 'TestSnapshotLargerControls'],
                               cwd=os.path.join(ROOT, 'tests'), stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=300)
            ends[r.returncode] += 1
            said.setdefault((r.returncode, r.stdout), 0)
            said[r.returncode, r.stdout] += 1
        told.append(('engine test %s: ' % ('without a window' if how else 'with a window')
                     + ', '.join('%d times exit %d' % (n, x) for x, n in ends.items()),
                     '\n'.join('(%d times exit %d)\n%s' % (n, code_, out.decode('utf-8', 'replace'))
                               for (code_, out), n in said.items())))
    if put_back:
        put_back()
    for title, text in told:
        notice(title, text)
    if code != want:
        notice('check', 'it ended with %d, not %d' % (code, want), 'error')
    return 0 if code == want else 1


sys.exit(main())
