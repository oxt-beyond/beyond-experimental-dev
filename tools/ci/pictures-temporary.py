"""For a trial only: pictures-temporary.py PACKAGE PLATFORM NEW-ENGINE make |
pack START: the theme's controls in snapshots with the released engine and
with a new one: what is the same, and some of them as notices."""
import base64
import lzma
import os
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TEMP = os.environ.get('RUNNER_TEMP') or '/tmp'
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'oxt'))
sys.path.insert(0, HERE)
import lessons_check  # noqa: E402
import package  # noqa: E402
import run_livecode_check as rlc  # noqa: E402
import standalone_check  # noqa: E402
from aware_temporary import aware_copy  # noqa: E402

NAMES = ['card', 'card100', 'card120', 'card50', 'card125', 'card150', 'card200', 'card300', 'card400',
         'screen100', 'screen100all', 'screen120all', 'screen200', 'screen200all']


def notice(title, text, kind='notice'):
    text = text.replace('%', '%25').replace('\r', '').replace('\n', '%0A')
    print('::%s title=%s::%s' % (kind, title, text[:3990]), flush=True)


def released_engine(zip_name, platform):
    p = package.PLATFORMS[platform]
    dest = os.path.join(TEMP, 'unpacked-pictures')
    if not os.path.isdir(dest):
        os.makedirs(dest)
        rlc.extract_package(os.path.abspath(zip_name), dest)
    root = os.path.join(dest, os.listdir(dest)[0])
    args = type('A', (), dict(bin_dir=None, install=root, package=None, engine=None))()
    lay = rlc.find_layout(args, p, [])
    return os.path.join(lay.tools, *standalone_check.RUNTIMES[standalone_check.own_target(p)].split('/'))


def picture(which, name):
    path = os.path.join(TEMP, 'pictures-' + which, name + '.png')
    return lessons_check.read_png(path) if os.path.exists(path) else None


def grey(p):
    w, h, rgb = p[:3]
    return w, h, bytes((299 * rgb[i] + 587 * rgb[i + 1] + 114 * rgb[i + 2]) // 1000 for i in range(0, w * h * 3, 3))


def main():
    if sys.argv[4] == 'make':
        base = os.path.abspath(os.path.join('base-engine', os.path.basename(sys.argv[3])))
        engines = {'released': aware_copy(base, 'aware.exe'),
                   'new': aware_copy(os.path.abspath(sys.argv[3]), 'aware.exe')}
        said = []
        for which, engine in engines.items():
            folder = os.path.join(TEMP, 'pictures-' + which)
            os.makedirs(folder, exist_ok=True)
            env = dict(os.environ, OXT_PICTURES=folder.replace('\\', '/'))
            try:
                subprocess.run([engine, os.path.join(HERE, 'pictures-temporary.livecodescript')], env=env, timeout=90)
            except subprocess.TimeoutExpired:
                said.append(which + ': timed out')
            log = os.path.join(folder, 'log.txt')
            said.append(which + ': ' + (open(log).read().replace('\r', '\n') if os.path.exists(log) else 'no log'))
        for name in NAMES:
            a, b = picture('released', name), picture('new', name)
            if not a or not b:
                said.append('%s: %s' % (name, 'missing in ' + ('released' if not a else 'new')))
                continue
            n = sum(a[2][i:i + 3] != b[2][i:i + 3] for i in range(0, len(a[2]), 3)) if a[:2] == b[:2] else -1
            at = [divmod(i // 3, a[0]) for i in range(0, len(a[2]), 3) if a[2][i:i + 3] != b[2][i:i + 3]] if n > 0 else []
            said.append('%s: %dx%d, %s' % (name, a[0], a[1], 'the same' if n == 0 else '%d pixels differ, in %d,%d,%d,%d' % (
                n, min(x for _, x in at), min(y for y, _ in at), max(x for _, x in at) + 1, max(y for y, _ in at) + 1)
                if at else 'another size: %dx%d' % b[:2]))
        notice('pictures', '\n'.join(said))
        # an engine test that is new
        for which, engine in engines.items():
            r = subprocess.run([engine, '-ui', '_testrunner.livecodescript', 'invoke',
                                'lcs/core/interface/snapshot-larger-controls.livecodescript', 'TestSnapshotLargerControls'],
                               cwd=os.path.join(os.path.dirname(os.path.dirname(HERE)), 'tests'),
                               stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=300)
            notice('engine test, ' + which, 'exit %d\n' % r.returncode + r.stdout.decode('utf-8', 'replace'))
        return 0
    # the pictures that are looked at, in one file of lzma, as pieces
    out = b''
    for which, name in (('released', 'card300'), ('new', 'card300'), ('released', 'screen200all'), ('new', 'screen200all'),
                        ('new', 'screen100all'), ('released', 'screen100all')):
        p = picture(which, name)
        if p:
            w, h, g = grey(p)
            title = (which + '-' + name).encode()
            out += struct.pack('<BII', len(title), w, h) + title + g
    text = base64.b64encode(lzma.compress(out, preset=9 | lzma.PRESET_EXTREME)).decode()
    parts = [text[i:i + 4000] for i in range(0, len(text), 4000)]
    start = int(sys.argv[5])
    for i in range(start, min(start + 10, len(parts))):
        print('::notice title=sheet %d of %d::%s' % (i + 1, len(parts), parts[i]))
    return 0


sys.exit(main())
