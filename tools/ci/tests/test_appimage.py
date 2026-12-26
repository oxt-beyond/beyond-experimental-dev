# Copyright (C) 2026 OXT-Beyond contributors.
#
# This file is part of OXT-Beyond.
#
# OXT-Beyond is free software; you can redistribute it and/or modify it under
# the terms of the GNU General Public License v3 as published by the Free
# Software Foundation.
#
# OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
# WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
# FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
# details.
#
# You should have received a copy of the GNU General Public License
# along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.

"""The Linux AppImage: tools/oxt/package_appimage.py, which makes it from
the tested tar.xz, tools/ci/appimage_check.py, which checks it headless,
and where it goes (the release's files and notes, the site's Downloads,
the Linux workflow).

A small package (a stand-in engine and launcher, the desktop files, a
link and odd modes) is made into an AppImage with a stand-in runtime and
read back with unsquashfs at the runtime's end, as the real runtime
mounts it: the program folder must come back the same, file for file.
The real runtime's run (FUSE, extract and run, the engine and the IDE
from the image) is the Linux workflow's, on the real package.

Needs mksquashfs and unsquashfs (squashfs-tools), and gpg for the
signature tests; in CI (CI or GITHUB_ACTIONS set) a missing one fails
instead of skipping, since a skipped test is not a passed one. The tests
that make an image, run AppRun or check signatures are Linux's, where
the AppImage is made and run (ci-checks.yml); ci-checks-other-os.yml's
Windows and macOS runs skip them, as they skip other tests that need a
Linux shell or tool.

  python3 -m unittest discover -s tools/ci/tests
"""

import hashlib
import io
import json
import os
import re
import shutil
import stat
import struct
import subprocess
import sys
import tarfile
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(REPO, 'tools', 'oxt'))
sys.path.insert(0, os.path.join(REPO, 'tools', 'ci'))
sys.path.insert(0, os.path.join(REPO, 'tools', 'pages'))
import appimage_check  # noqa: E402
import package_appimage as pa  # noqa: E402
import release_assets  # noqa: E402
import release_notes  # noqa: E402

IN_CI = bool(os.environ.get('CI') or os.environ.get('GITHUB_ACTIONS'))
LINUX = sys.platform.startswith('linux')
linux_only = unittest.skipUnless(LINUX, 'the AppImage is made and run on Linux')
VERSION = '9.8.7-dp.6'
ROOT = 'OXT-Beyond-' + VERSION
WORKFLOW = os.path.join(REPO, '.github', 'workflows', 'build-linux.yml')


def need(*tools):
    missing = [t for t in tools if not shutil.which(t)]
    if missing:
        if IN_CI:
            raise AssertionError('%s missing: CI must install it (ci-checks.yml)' % ', '.join(missing))
        raise unittest.SkipTest('%s not installed' % ', '.join(missing))


def elf(machine, magic=False, size=4096):
    """A 64-bit little-endian ELF header for e_machine (enough for
    binfmt.elf_arch), padded; with magic, the AppImage mark at byte 8."""
    head = bytearray(b'\x7fELF' + bytes([2, 1, 1]) + bytes(9))
    head += struct.pack('<HHI', 2, machine, 1)
    head += bytes(64 - len(head))
    if magic:
        head[8:11] = pa.APPIMAGE_MAGIC
    return bytes(head) + b'\0' * (size - len(head))


STAND_IN_LAUNCHER = '''#!/bin/sh
# A stand-in for the package's launcher: says where it is and what it got
printf 'LAUNCHER %s\\n' "$0"
for a in "$@"; do printf 'ARG [%s]\\n' "$a"; done
'''


def make_package(folder, machine=62, root=ROOT, extra_top=None):
    """A tar.xz shaped like the package job's: the one folder root with the
    engine, the launcher, linux/ (desktop entry, icons, MIME types), a
    link, a private file and a hard link. Returns its path."""
    src = os.path.join(folder, 'src')
    program = os.path.join(src, root)
    os.makedirs(os.path.join(program, 'linux', 'icons'))
    os.makedirs(os.path.join(program, 'Toolset', 'libraries'))

    def put(rel, data, mode=0o644):
        p = os.path.join(program, rel)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, 'wb') as f:
            f.write(data)
        os.chmod(p, mode)
        os.utime(p, (1700000000, 1700000000))

    put('OXT-Beyond', elf(machine), 0o755)
    put('oxt-beyond', STAND_IN_LAUNCHER.encode('ascii'), 0o755)
    with open(os.path.join(REPO, 'Installer', 'linux', 'oxt-beyond.desktop'), 'rb') as f:
        put('linux/oxt-beyond.desktop', f.read().replace(b'@WM_CLASS@', b'livecodecommunity_test'))
    with open(os.path.join(REPO, 'Installer', 'linux', 'oxt-beyond.xml'), 'rb') as f:
        put('linux/oxt-beyond.xml', f.read())
    for n in pa.ICON_SIZES:
        put('linux/icons/oxt-beyond-%d.png' % n, b'\x89PNG\r\n\x1a\n' + bytes([n % 256]) * n)
    put('Toolset/home.livecodescript', b'script "home"\n')
    put('Toolset/private.txt', b'only the owner\n', 0o600)
    put('Toolset/libraries/two words.txt', b'a name with a space\n')
    os.symlink('home.livecodescript', os.path.join(program, 'Toolset', 'home-link'))
    os.link(os.path.join(program, 'Toolset', 'home.livecodescript'), os.path.join(program, 'Toolset', 'home-hard'))
    if extra_top:
        with open(os.path.join(src, extra_top), 'w') as f:
            f.write('stray')
    out = os.path.join(folder, '%s-linux-x86_64.tar.xz' % root)
    tops = [root] + ([extra_top] if extra_top else [])
    subprocess.run(['tar', '-cJf', out, '-C', src] + tops, check=True)
    return out


def make_runtime(folder, machine=62, magic=True):
    p = os.path.join(folder, 'runtime-test')
    with open(p, 'wb') as f:
        f.write(elf(machine, magic=magic, size=8192))
    os.chmod(p, 0o755)
    return p


def build(folder, package=None, platform='linux-x86_64', runtime=None, level=3):
    package = package or make_package(folder)
    runtime = runtime or make_runtime(folder)
    out = os.path.join(folder, 'dist')
    path, digest = pa.package(platform, package, out, runtime=runtime, runtime_sig=runtime + '.sig', verify=False,
                              sums=True, level=level, log=lambda *a: None)
    return path, runtime, package


def unsquash(appimage, runtime, dest):
    """The image at the runtime's end, extracted as the runtime would
    mount it."""
    offset = os.path.getsize(runtime)
    subprocess.run(['unsquashfs', '-q', '-n', '-o', str(offset), '-d', dest, appimage], check=True,
                   stdout=subprocess.DEVNULL)
    return dest


class TestDesktopEntry(unittest.TestCase):
    def test_tryexec_out_version_in(self):
        with open(os.path.join(REPO, 'Installer', 'linux', 'oxt-beyond.desktop'), encoding='utf-8') as f:
            text = f.read()
        self.assertIn('TryExec=', text)
        self.assertIn('MimeType=', text)
        out = pa.desktop_entry(text, '1.2.3')
        lines = out.splitlines()
        self.assertNotIn('TryExec=oxt-beyond-experimental', lines)
        self.assertEqual(lines[-1], 'X-AppImage-Version=1.2.3')
        # beyond-experimental: no file types (see package_appimage.py), and
        # the icon the AppImage adds
        self.assertFalse([x for x in lines if x.startswith('MimeType=')])
        self.assertIn('Icon=' + pa.APP_NAME, lines)
        # Everything else as it was
        self.assertEqual([x for x in text.splitlines()
                          if not x.startswith('TryExec=') and not x.startswith('MimeType=')], lines[:-1])

    def test_key_stays_in_the_main_group(self):
        text = ('[Desktop Entry]\nType=Application\nName=X\nExec=x %f\nTryExec=x\nX-AppImage-Version=old\n\n'
                '[Desktop Action new]\nName=New\nExec=x --new\nTryExec=keep\n')
        out = pa.desktop_entry(text, '2.0').splitlines()
        i = out.index('[Desktop Action new]')
        self.assertIn('X-AppImage-Version=2.0', out[:i])
        self.assertNotIn('X-AppImage-Version=old', out)
        self.assertNotIn('TryExec=x', out[:i])
        self.assertIn('TryExec=keep', out[i:])

    def test_refuses_an_entry_without_its_group_or_exec(self):
        with self.assertRaises(pa.AppImageError):
            pa.desktop_entry('Name=X\n', '1')
        with self.assertRaises(pa.AppImageError):
            pa.desktop_entry('[Desktop Entry]\nName=X\n', '1')


@linux_only
class TestAppRun(unittest.TestCase):
    """AppRun as the runtime starts it (APPDIR set, argv[0] the AppImage's)
    and by hand from an extracted image."""

    def setUp(self):
        self.tmp = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.tmp)
        self.appdir = os.path.join(self.tmp, 'image dir')
        os.makedirs(os.path.join(self.appdir, ROOT))
        launcher = os.path.join(self.appdir, ROOT, 'oxt-beyond')
        with open(launcher, 'w') as f:
            f.write(STAND_IN_LAUNCHER)
        os.chmod(launcher, 0o755)
        self.apprun = os.path.join(self.appdir, 'AppRun')
        with open(self.apprun, 'w') as f:
            f.write(pa.apprun(ROOT))
        os.chmod(self.apprun, 0o755)

    def run_apprun(self, argv0, env_extra, *args):
        env = {k: v for k, v in os.environ.items() if k != 'APPDIR'}
        env.update(env_extra)
        # exec -a: argv[0] as the runtime gives it (the AppImage's path)
        cmd = ['bash', '-c', 'exec -a "$0" "$@"', argv0, self.apprun] + list(args)
        out = subprocess.run(cmd, env=env, stdout=subprocess.PIPE, check=True).stdout.decode()
        return out.splitlines()

    def test_appdir_from_the_runtime(self):
        lines = self.run_apprun('/somewhere/OXT.AppImage', {'APPDIR': self.appdir}, '-ui', 'a b', '')
        self.assertEqual(lines[0], 'LAUNCHER %s/%s/oxt-beyond' % (self.appdir, ROOT))
        self.assertEqual(lines[1:], ['ARG [-ui]', 'ARG [a b]', 'ARG []'])

    def test_without_appdir_the_folder_of_apprun(self):
        lines = self.run_apprun(self.apprun, {}, 'x')
        self.assertEqual(lines[0], 'LAUNCHER %s/%s/oxt-beyond' % (self.appdir, ROOT))

    def test_appdir_of_another_image_is_not_used(self):
        other = os.path.join(self.tmp, 'other')
        os.makedirs(other)
        lines = self.run_apprun(self.apprun, {'APPDIR': other}, 'x')
        self.assertEqual(lines[0], 'LAUNCHER %s/%s/oxt-beyond' % (self.appdir, ROOT))

    def test_posix_sh(self):
        with open(self.apprun, encoding='ascii') as f:
            text = f.read()
        self.assertTrue(text.startswith('#!/bin/sh\n'))
        self.assertNotIn('[[', text)
        self.assertNotIn('readlink -f', text)
        # It writes nothing and changes no variable of the session
        for word in ('HOME', 'WAYLAND_DISPLAY', 'GDK_BACKEND', 'LD_LIBRARY_PATH', 'export', '.local'):
            self.assertNotIn(word, text)


@linux_only
class TestPackage(unittest.TestCase):
    def setUp(self):
        need('mksquashfs', 'unsquashfs')
        self.tmp = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.tmp)

    def test_the_image_holds_the_package_unchanged(self):
        path, runtime, package = build(self.tmp)
        self.assertEqual(os.path.basename(path), '%s-linux-x86_64.AppImage' % ROOT)
        self.assertEqual(stat.S_IMODE(os.stat(path).st_mode), 0o755)
        with open(path, 'rb') as f, open(runtime, 'rb') as r:
            self.assertEqual(f.read(os.path.getsize(runtime)), r.read())
        image = unsquash(path, runtime, os.path.join(self.tmp, 'image'))
        top = sorted(os.listdir(image))
        self.assertEqual(top, sorted(appimage_check.TOP + (ROOT,)))
        extracted = os.path.join(self.tmp, 'tar')
        os.makedirs(extracted)
        subprocess.run(['tar', '-xJf', package, '-C', extracted], check=True)
        self.assertEqual(appimage_check.compare_trees(os.path.join(extracted, ROOT), os.path.join(image, ROOT)), [])
        # The private file kept its mode, the link its target
        self.assertEqual(stat.S_IMODE(os.stat(os.path.join(image, ROOT, 'Toolset', 'private.txt')).st_mode), 0o600)
        self.assertEqual(os.readlink(os.path.join(image, ROOT, 'Toolset', 'home-link')), 'home.livecodescript')
        # The AppImage's own files
        # (beyond-experimental: named oxt-beyond-experimental, as the
        # entry's Icon is, and no file types)
        self.assertEqual(pa.APP_NAME, 'oxt-beyond-experimental')
        self.assertEqual(os.readlink(os.path.join(image, '.DirIcon')), 'oxt-beyond-experimental.png')
        self.assertTrue(os.access(os.path.join(image, 'AppRun'), os.X_OK))
        with open(os.path.join(image, 'oxt-beyond-experimental.png'), 'rb') as a, \
                open(os.path.join(extracted, ROOT, 'linux', 'icons', 'oxt-beyond-256.png'), 'rb') as b:
            self.assertEqual(a.read(), b.read())
        for n in pa.ICON_SIZES:
            self.assertTrue(os.path.isfile(os.path.join(image, 'usr', 'share', 'icons', 'hicolor', '%dx%d' % (n, n),
                                                        'apps', 'oxt-beyond-experimental.png')))
        self.assertFalse(os.path.exists(os.path.join(image, 'usr', 'share', 'mime')))
        with open(os.path.join(image, 'oxt-beyond-experimental.desktop'), encoding='utf-8') as f:
            desktop = f.read()
        self.assertIn('X-AppImage-Version=%s\n' % VERSION, desktop)
        self.assertIn('Icon=oxt-beyond-experimental\n', desktop)
        self.assertNotIn('TryExec=', desktop)
        self.assertNotIn('MimeType=', desktop)
        with open(os.path.join(image, 'usr', 'share', 'applications', 'oxt-beyond-experimental.desktop'),
                  encoding='utf-8') as f:
            self.assertEqual(f.read(), desktop)
        # Every file owned by root
        listing = subprocess.run(['unsquashfs', '-lls', '-o', str(os.path.getsize(runtime)), path],
                                 stdout=subprocess.PIPE, check=True).stdout.decode()
        owners = {line.split()[1] for line in listing.splitlines() if re.match(r'^[-dlcbps][rwxst-]{9} ', line)}
        self.assertEqual(owners, {'root/root'})
        # In SHA256SUMS
        with open(os.path.join(os.path.dirname(path), 'SHA256SUMS'), encoding='utf-8') as f:
            sums = f.read()
        with open(path, 'rb') as f:
            digest = hashlib.sha256(f.read()).hexdigest()
        self.assertEqual(sums, '%s  %s\n' % (digest, os.path.basename(path)))

    def test_the_package_with_gtk_3_has_a_name_of_its_own(self):
        root = ROOT + '-gtk3'
        path, runtime, _ = build(self.tmp, make_package(self.tmp, root=root))
        self.assertEqual(os.path.basename(path), '%s-linux-x86_64-gtk3.AppImage' % ROOT)
        self.assertEqual(pa.appimage_name(VERSION, 'linux-arm64', 3), '%s-linux-arm64-gtk3.AppImage' % ROOT)
        image = unsquash(path, runtime, os.path.join(self.tmp, 'image'))
        self.assertEqual(sorted(os.listdir(image)), sorted(appimage_check.TOP + (root,)))
        # The version that the desktop shows is the same in both
        with open(os.path.join(image, 'oxt-beyond-experimental.desktop'), encoding='utf-8') as f:
            self.assertIn('X-AppImage-Version=%s\n' % VERSION, f.read())

    def test_the_same_package_gives_the_same_appimage(self):
        package = make_package(self.tmp)
        runtime = make_runtime(self.tmp)
        a, _, _ = build(os.path.join(self.tmp, 'a'), package, runtime=runtime)
        b, _, _ = build(os.path.join(self.tmp, 'b'), package, runtime=runtime)
        with open(a, 'rb') as fa, open(b, 'rb') as fb:
            self.assertEqual(hashlib.sha256(fa.read()).digest(), hashlib.sha256(fb.read()).digest())

    def test_sums_keep_the_other_lines(self):
        out = os.path.join(self.tmp, 'dist')
        os.makedirs(out)
        with open(os.path.join(out, 'SHA256SUMS'), 'w') as f:
            f.write('%s  other.tar.xz\n%s  %s-linux-x86_64.AppImage\n' % ('a' * 64, 'b' * 64, ROOT))
        path, _, _ = build(self.tmp)
        with open(os.path.join(out, 'SHA256SUMS'), encoding='utf-8') as f:
            lines = f.read().splitlines()
        self.assertEqual(lines[0], '%s  other.tar.xz' % ('a' * 64))
        self.assertEqual(len(lines), 2)
        self.assertTrue(lines[1].endswith('  ' + os.path.basename(path)))
        self.assertNotIn('b' * 64, lines[1])

    def test_refusals(self):
        # Two folders at the top
        with self.assertRaisesRegex(pa.AppImageError, 'one folder'):
            build(os.path.join(self.tmp, '1'), make_package(os.path.join(self.tmp, '1'), extra_top='stray.txt'))
        # The engine of another architecture
        with self.assertRaisesRegex(pa.AppImageError, 'engine is for arm64'):
            build(os.path.join(self.tmp, '2'), make_package(os.path.join(self.tmp, '2'), machine=183))
        # A runtime of another architecture, or without the AppImage mark
        os.makedirs(os.path.join(self.tmp, '3'))
        with self.assertRaisesRegex(pa.AppImageError, 'not an ELF program for arm64'):
            build(os.path.join(self.tmp, '3'), platform='linux-arm64',
                  runtime=make_runtime(os.path.join(self.tmp, '3'), machine=62))
        os.makedirs(os.path.join(self.tmp, '4'))
        with self.assertRaisesRegex(pa.AppImageError, 'AppImage mark'):
            build(os.path.join(self.tmp, '4'), runtime=make_runtime(os.path.join(self.tmp, '4'), magic=False))
        # No AppImage for other platforms
        with self.assertRaisesRegex(pa.AppImageError, 'no AppImage for linux-x86'):
            pa.package('linux-x86', 'x', self.tmp)
        # Nothing was written by any of them
        for n in '1234':
            self.assertFalse([x for x in os.listdir(os.path.join(self.tmp, n)) if x == 'dist' and
                              os.listdir(os.path.join(self.tmp, n, 'dist'))], n)


def openpgp_fingerprint(key):
    """The v4 fingerprint of the first (primary) key packet of a binary
    OpenPGP key: SHA-1 of 0x99, the two-byte length and the body."""
    tag = key[0]
    if not tag & 0x80:
        raise ValueError('not an OpenPGP packet')
    if tag & 0x40:  # new format
        if (tag & 0x3f) != 6:
            raise ValueError('not a public key packet')
        first = key[1]
        if first < 192:
            length, off = first, 2
        elif first < 224:
            length, off = ((first - 192) << 8) + key[2] + 192, 3
        else:
            length, off = struct.unpack('>I', key[2:6])[0], 6
    else:
        if (tag >> 2) & 0xf != 6:
            raise ValueError('not a public key packet')
        kind = tag & 3
        size = {0: 1, 1: 2, 2: 4}[kind]
        length = int.from_bytes(key[1:1 + size], 'big')
        off = 1 + size
    body = key[off:off + length]
    return hashlib.sha1(b'\x99' + struct.pack('>H', len(body)) + body).hexdigest().upper()


class TestRuntimePin(unittest.TestCase):
    def test_pin(self):
        pin = pa.read_pin()
        self.assertRegex(pin['tag'], r'^[0-9]{8}$')
        self.assertRegex(pin['commit'], r'^[0-9a-f]{40}$')
        self.assertEqual(pin['arch'], {'linux-x86_64': 'x86_64', 'linux-arm64': 'aarch64'})
        self.assertEqual(set(pin['arch']), set(pa.PLATFORMS))
        self.assertTrue(pin['url'].startswith('https://github.com/AppImage/type2-runtime/releases/download/{tag}/'))
        for platform, digest in (pin.get('sha256') or {}).items():
            self.assertIn(platform, pa.PLATFORMS)
            self.assertRegex(digest, r'^[0-9a-f]{64}$')

    def test_the_kept_key_is_the_pinned_one(self):
        pin = pa.read_pin()
        with open(os.path.join(os.path.dirname(pa.PIN), pin['signing_key']), encoding='ascii') as f:
            key = pa.dearmor(f.read())
        self.assertEqual(openpgp_fingerprint(key), pin['fingerprint'])

    def test_a_moving_tag_is_refused(self):
        tmp = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, tmp)
        pin = pa.read_pin()
        for tag in ('continuous', 'latest'):
            p = os.path.join(tmp, 'pin.json')
            with open(p, 'w') as f:
                json.dump(dict(pin, tag=tag), f)
            with self.assertRaisesRegex(pa.AppImageError, 'tagged release'):
                pa.read_pin(p)

    def test_runtime_and_signature_go_together(self):
        with self.assertRaisesRegex(pa.AppImageError, 'together'):
            pa.get_runtime('linux-x86_64', pa.read_pin(), runtime='x')

    def test_a_pinned_sha256_must_match(self):
        tmp = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, tmp)
        runtime = make_runtime(tmp)
        pin = dict(pa.read_pin(), sha256={'linux-x86_64': '0' * 64})
        old = pa.verify_signature
        pa.verify_signature = lambda *a, **k: None
        try:
            with self.assertRaisesRegex(pa.AppImageError, 'not the pinned'):
                pa.get_runtime('linux-x86_64', pin, runtime, runtime + '.sig')
        finally:
            pa.verify_signature = old


@linux_only
class TestSignature(unittest.TestCase):
    """verify_signature with a key made for the test: a good signature by
    the pinned key passes; a changed file, or a good signature by another
    key, fails."""

    def setUp(self):
        need('gpg', 'gpgv')
        self.tmp = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.tmp)
        self.home = os.path.join(self.tmp, 'gnupg')
        os.makedirs(self.home, mode=0o700)
        self.env = dict(os.environ, GNUPGHOME=self.home)

    def key(self, name):
        subprocess.run(['gpg', '--batch', '--passphrase', '', '--quick-generate-key', '%s <%s@test>' % (name, name),
                        'ed25519', 'sign', '1d'], env=self.env, check=True, stderr=subprocess.DEVNULL)
        out = subprocess.run(['gpg', '--batch', '--with-colons', '--fingerprint', '%s@test' % name], env=self.env,
                             stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, check=True).stdout.decode()
        fpr = [line.split(':')[9] for line in out.splitlines() if line.startswith('fpr:')][0]
        armored = os.path.join(self.tmp, name + '.asc')
        with open(armored, 'wb') as f:
            f.write(subprocess.run(['gpg', '--batch', '--armor', '--export', fpr], env=self.env,
                                   stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, check=True).stdout)
        return fpr, armored

    def sign(self, fpr, path):
        subprocess.run(['gpg', '--batch', '--yes', '--local-user', fpr, '--detach-sign', '-o', path + '.sig', path],
                       env=self.env, check=True, stderr=subprocess.DEVNULL)
        return path + '.sig'

    def test_signatures(self):
        fpr, armored = self.key('pinned')
        other_fpr, other = self.key('other')
        with open(armored, encoding='ascii') as f:
            self.assertEqual(openpgp_fingerprint(pa.dearmor(f.read())), fpr)
        runtime = make_runtime(self.tmp)
        sig = self.sign(fpr, runtime)
        pa.verify_signature(runtime, sig, armored, fpr)
        # Another key's good signature, checked with that key as the
        # keyring but the pinned fingerprint
        sig2 = self.sign(other_fpr, runtime)
        with self.assertRaisesRegex(pa.AppImageError, 'not by the pinned key'):
            pa.verify_signature(runtime, sig2, other, fpr)
        # ... and against the pinned key alone
        with self.assertRaisesRegex(pa.AppImageError, 'not good'):
            pa.verify_signature(runtime, sig2, armored, fpr)
        # A changed file
        with open(runtime, 'ab') as f:
            f.write(b'x')
        with self.assertRaisesRegex(pa.AppImageError, 'not good'):
            pa.verify_signature(runtime, sig, armored, fpr)


class TestCheck(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.tmp)

    def test_compare_trees_finds_every_kind_of_difference(self):
        a = os.path.join(self.tmp, 'a')
        os.makedirs(os.path.join(a, 'd'))
        for name, data in (('f', b'1'), ('g', b'2'), ('h', b'3'), ('d/x', b'4')):
            with open(os.path.join(a, name), 'wb') as f:
                f.write(data)
        os.symlink('f', os.path.join(a, 'l'))
        b = os.path.join(self.tmp, 'b')
        shutil.copytree(a, b, symlinks=True)
        self.assertEqual(appimage_check.compare_trees(a, b), [])
        # (Windows keeps no Unix modes: the mode line only elsewhere)
        if os.name != 'nt':
            os.chmod(os.path.join(b, 'f'), 0o600)
        with open(os.path.join(b, 'g'), 'wb') as f:
            f.write(b'X')
        os.remove(os.path.join(b, 'h'))
        os.remove(os.path.join(b, 'l'))
        os.symlink('g', os.path.join(b, 'l'))
        with open(os.path.join(b, 'new'), 'wb') as f:
            f.write(b'')
        problems = appimage_check.compare_trees(a, b)
        want = ['missing: h', 'not in the package: new', 'f: mode 600, not 644', 'g: other bytes',
                'l: links to g, not f']
        if os.name == 'nt':
            want.remove('f: mode 600, not 644')
        self.assertEqual(problems, want)

    def probe(self, appdir, engine=None, appimage='/x/A.AppImage', done=True):
        lines = ['ENGINE %s' % (engine or '%s/%s' % (appdir, ROOT)), 'VERSION 9.7.1', 'PLATFORM Linux',
                 'PROCESSOR x86_64', 'APPIMAGE %s' % appimage, 'APPDIR %s' % appdir]
        return appimage_check.parse_probe(lines + (['DONE'] if done else []))

    def test_probe_problems(self):
        image = '/x/A.AppImage'
        real = os.path.realpath(image)
        ok = self.probe('/tmp/.mount_OXT-BeAbc123', appimage=real)
        self.assertEqual(appimage_check.probe_problems(ok, 0, image, ROOT, 'fuse'), [])
        ok = self.probe('/tmp/t/appimage_extracted_0123abcd', appimage=real)
        self.assertEqual(appimage_check.probe_problems(ok, 0, image, ROOT, 'extract'), [])
        # The engine not in the image, the wrong mode, no DONE, an exit
        # status, no APPIMAGE
        bad = self.probe('/tmp/.mount_OXT-BeAbc123', engine='/opt/elsewhere', appimage=real)
        self.assertTrue(any('ran from' in p for p in appimage_check.probe_problems(bad, 0, image, ROOT, 'fuse')))
        fused = self.probe('/tmp/.mount_OXT-BeAbc123', appimage=real)
        self.assertTrue(appimage_check.probe_problems(fused, 0, image, ROOT, 'extract'))
        undone = self.probe('/tmp/.mount_OXT-BeAbc123', appimage=real, done=False)
        self.assertIn('the probe did not finish (no DONE line)',
                      appimage_check.probe_problems(undone, 0, image, ROOT, 'fuse'))
        self.assertIn('the engine ended with exit status 1',
                      appimage_check.probe_problems(ok, 1, image, ROOT, 'extract'))
        bare = self.probe('/tmp/.mount_x', appimage='')
        self.assertTrue(any(p.startswith('APPIMAGE is') for p in
                            appimage_check.probe_problems(bare, 0, image, ROOT, 'fuse')))

    def test_probe_script(self):
        """The probe has nothing between its handlers but comments (a stray
        line would leave it uncompiled and silent), and writes every line
        the check reads."""
        with open(appimage_check.PROBE, encoding='ascii') as f:
            text = f.read()
        self.assertTrue(text.startswith('script "oxt_appimage_probe"\n'))
        for key in ('ENGINE', 'VERSION', 'PLATFORM', 'PROCESSOR', 'APPIMAGE', 'APPDIR'):
            self.assertIn('write "%s " & ' % key, text)
        self.assertIn('write "DONE" & return to stdout', text)
        self.assertIn('quit 0', text)

    def test_fuse_available_names_what_is_missing(self):
        ok, why = appimage_check.fuse_available()
        self.assertEqual(ok, not why)


class TestWhereItGoes(unittest.TestCase):
    def test_release_files(self):
        names = release_assets.release_files(VERSION)
        for arch in ('x86_64', 'arm64'):
            self.assertIn('%s-linux-%s.AppImage' % (ROOT, arch), names)
            # The tar.xz and the rest are still there
            for suffix in ('.tar.xz', '-binaries.tar.xz', '-symbols.tar.xz', '-server.zip'):
                self.assertIn('%s-linux-%s%s' % (ROOT, arch, suffix), names)
        # Each in its own platform's artifact
        for artifact, platform, files in release_assets.expected(VERSION):
            for name in files:
                if name.endswith('.AppImage'):
                    self.assertEqual(artifact, 'OXT-Beyond-' + platform)
                    self.assertEqual(name, pa.appimage_name(VERSION, platform))

    def test_release_notes(self):
        text = release_notes.notes(VERSION, release_assets.release_files(VERSION))
        for arch in ('x86_64', 'arm64'):
            self.assertIn('`%s-linux-%s.AppImage`' % (ROOT, arch), text)
        self.assertIsNone(release_notes.check_intro(VERSION, text))
        self.assertIn('.AppImage', release_notes.updater_excerpt(text)[0])
        self.assertIn('chmod +x %s-linux-x86_64.AppImage' % ROOT, text)

    def test_site_links_an_appimage_only_where_a_release_has_one(self):
        import build_pages
        tag = 'v' + VERSION
        base = '%s/releases/download/%s/' % (build_pages.REPOSITORY, tag)
        names = release_assets.release_files(VERSION)
        html = build_pages.downloads_html(tag, names)
        for arch, label in (('x86_64', 'AppImage x86-64'), ('arm64', 'AppImage 64-bit ARM')):
            self.assertIn('<a class="file" href="%s%s-linux-%s.AppImage">%s</a>' % (base, ROOT, arch, label), html)
        # A release from before the AppImage: its Linux links as they were
        older = [n for n in names if not n.endswith('.AppImage')]
        html = build_pages.downloads_html(tag, older)
        self.assertNotIn('AppImage', html)
        self.assertIn('%s-linux-x86_64.tar.xz' % ROOT, html)
        self.assertIn('%s-linux-arm64.tar.xz' % ROOT, html)

    def workflow(self):
        with open(WORKFLOW, encoding='utf-8') as f:
            return f.read()

    def test_the_package_job_makes_and_checks_it(self):
        # Made in make-package, checked in the package job's parts (the
        # AppImage's own checks in the system part), uploaded by
        # package-done once every part passed (test_linux_package_split.py)
        text = self.workflow()
        made = text.split('\n  make-package:\n', 1)[1].split('\n  package:\n', 1)[0]
        checked = text.split('\n  package:\n', 1)[1].split('\n  package-done:\n', 1)[0]
        done = text.split('\n  package-done:\n', 1)[1]

        def names_of(job):
            parts = re.split(r'\n      - name: ', job)
            return parts, [s.split('\n', 1)[0] for s in parts[1:]]
        steps, names = names_of(made)
        for name in ('Package', 'Server zip', 'AppImage', 'Upload the package for its checks'):
            self.assertIn(name, names)
        self.assertLess(names.index('Package'), names.index('Server zip'))
        self.assertLess(names.index('Server zip'), names.index('AppImage'))
        self.assertLess(names.index('AppImage'), names.index('Upload the package for its checks'))
        csteps, cnames = names_of(checked)
        for name in ('The AppImage', 'Extract the package to a neutral folder', 'AppImage check (headless)',
                     'IDE start check', 'IDE start check (AppImage)'):
            self.assertIn(name, cnames)
        self.assertNotIn('Upload the package', cnames)
        # Checked after the package's own smoke test
        self.assertLess(cnames.index('The AppImage'), cnames.index('Extract the package to a neutral folder'))
        self.assertLess(cnames.index('Smoke test (package, headless)'), cnames.index('AppImage check (headless)'))
        self.assertLess(cnames.index('IDE start check'), cnames.index('IDE start check (AppImage)'))
        # An artifact keeps no modes: made executable again before it runs
        found = csteps[1 + cnames.index('The AppImage')]
        self.assertIn('id: appimage', found)
        self.assertIn('chmod 0755 "$appimage"', found)
        self.assertIn('Upload the package', names_of(done)[1])
        step = steps[1 + names.index('AppImage')]
        self.assertIn('tools/oxt/package_appimage.py --platform "linux-$ARCH" --package "$PACKAGE" --out dist --sums',
                      step)
        self.assertIn('id: appimage', step)
        check = csteps[1 + cnames.index('AppImage check (headless)')]
        for arg in ('--fuse required', '--smoke', '--require-desktop-tools', '--install "$OXT_ROOT"'):
            self.assertIn(arg, check)
        ide = csteps[1 + cnames.index('IDE start check (AppImage)')]
        self.assertIn('OXT_IDE_START_COMMAND: ${{ steps.appimage.outputs.appimage }}', ide)
        # The tools it needs are installed with the runtime libraries
        for pkg in ('squashfs-tools', 'gpgv', 'fuse3'):
            self.assertRegex(text, r'pkgs=\([^)]*\b%s\b' % re.escape(pkg))
        # Both architectures: the job's matrix, no arch condition on these
        self.assertNotIn("matrix.arch == 'x86_64'", steps[1 + names.index('AppImage')].split('\n  run')[0])
        for name in ('AppImage check (headless)', 'IDE start check (AppImage)'):
            self.assertNotIn("matrix.arch == 'x86_64'", csteps[1 + cnames.index(name)].split('\n  run')[0])

    def test_ide_start_takes_the_appimage(self):
        with open(os.path.join(REPO, 'tools', 'ci', 'linux_ide_start.sh'), encoding='utf-8') as f:
            text = f.read()
        self.assertIn('"${OXT_IDE_START_COMMAND:-$root/oxt-beyond}"', text)


if __name__ == '__main__':
    unittest.main()
