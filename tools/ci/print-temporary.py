"""For a trial only: the printed card's check with the released engine or
with a new one put in its place, told as notices:
print-temporary.py PACKAGE PLATFORM released|new [ENGINE]"""
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TEMP = os.environ.get('RUNNER_TEMP') or '/tmp'
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'oxt'))
sys.path.insert(0, HERE)
import package  # noqa: E402
import run_livecode_check as rlc  # noqa: E402
import standalone_check  # noqa: E402
import print_appearance_check as pac  # noqa: E402
from aware_temporary import aware  # noqa: E402


def notice(title, text, kind='notice'):
    text = text.replace('%', '%25').replace('\r', '').replace('\n', '%0A')
    print('::%s title=%s::%s' % (kind, title, text[:3900]), flush=True)


def main():
    zip_name, platform, name = sys.argv[1:4]
    p = package.PLATFORMS[platform]
    dest = os.path.join(TEMP, 'unpacked')
    if not os.path.isdir(dest):
        os.makedirs(dest)
        rlc.extract_package(os.path.abspath(zip_name), dest)
    root = dest if p.family == 'mac' else os.path.join(dest, os.listdir(dest)[0])
    args = type('A', (), dict(bin_dir=None, install=root, package=None, engine=None))()
    lay = rlc.find_layout(args, p, [])
    if len(sys.argv) > 4:
        runtime = os.path.join(lay.tools, *standalone_check.RUNTIMES[standalone_check.own_target(p)].split('/'))
        program = os.path.join(runtime, *standalone_check.MAC_EXE.split('/')) if p.family == 'mac' else runtime
        os.remove(program)
        shutil.copy2(sys.argv[4], program)
        os.chmod(program, 0o755)
        if p.family == 'mac':
            subprocess.run(['codesign', '--force', '--deep', '--sign', '-', runtime], check=True)
    if p.family == 'windows':
        aware(os.path.join(lay.tools, *standalone_check.RUNTIMES[standalone_check.own_target(p)].split('/')))
    log, out = os.path.join(TEMP, name + '.log'), os.path.join(TEMP, name)
    code = subprocess.run([sys.executable, os.path.join(HERE, 'print_appearance_check.py'), '--install', root,
                           '--platform', platform, '--out', out, '--log', log],
                          env=dict(os.environ, GITHUB_ACTIONS='')).returncode
    said = open(log, encoding='utf-8').read() if os.path.exists(log) else 'no log'
    for way in pac.WAYS:
        a, b = [pac.read_bytes(os.path.join(out, '%s-%s.pdf' % (x, way))) for x in pac.APPEARANCES]
        if a and b and pac.page(a) != pac.page(b):
            a1, b1 = pac.page(a), pac.page(b)
            at = next((i for i, (x, y) in enumerate(zip(a1, b1)) if x != y), min(len(a1), len(b1)))
            said += '\n%s: %s operators; first difference at %d of %d and %d: %r / %r' % (
                way, 'the same' if pac.drawing(a) == pac.drawing(b) else 'other', at, len(a1), len(b1),
                a1[max(0, at - 60):at + 60], b1[max(0, at - 60):at + 60])
    notice('%s: exit %d' % (name, code), said)
    want = 1 if name == 'released' else 0
    if code != want:
        notice(name, 'the check ended with %d, not %d' % (code, want), 'error')
    return 0 if code == want else 1


sys.exit(main())
