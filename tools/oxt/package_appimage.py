#!/usr/bin/env python3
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

"""Write the Linux AppImage of one architecture from its finished package:
the program folder of OXT-Beyond-<version>-linux-<arch>.tar.xz, unchanged,
as one file that runs where it is downloaded.

  python3 tools/oxt/package_appimage.py --platform P --package FILE --out DIR
      [--runtime FILE --runtime-sig FILE] [--cache DIR] [--work DIR]
      [--sums] [--zstd-level N]

P is linux-x86_64 or linux-arm64. FILE is the tar.xz that the package job
wrote and tested (tools/oxt/package_dist.py), with the one folder
OXT-Beyond-<version>; the version is taken from that folder's name. The
package of the build with GTK 3 has the folder OXT-Beyond-<version>-gtk3, and
its AppImage "-gtk3" after the architecture as its tar.xz has.

Written to --out: OXT-Beyond-<version>-linux-<arch>.AppImage (mode 0755),
an extra release file beside the tar.xz, which stays as it is. Inside it
(a type 2 AppImage: the runtime, an ELF program, with a SquashFS image of
the AppDir appended):

  OXT-Beyond-<version>/    the program folder, every file, mode and
                           symbolic link exactly as in the tar.xz
                           (tools/ci/appimage_check.py compares them)
  AppRun                   starts OXT-Beyond-<version>/oxt-beyond, the
                           package's own launcher, with the arguments
                           given: the same library check, browser choice
                           and messages as the tar.xz
  oxt-beyond-experimental.desktop
                           the package's desktop entry (linux/), without
                           TryExec (no oxt-beyond-experimental on the
                           PATH: tools that integrate AppImages would hide
                           the entry) and MimeType, and with
                           X-AppImage-Version
  oxt-beyond-experimental.png, .DirIcon
                           the 256-pixel icon
  usr/share/...            the desktop entry and the icons at every size,
                           where AppImageLauncher, Gear Lever and appimaged
                           look

beyond-experimental: the AppImage's own files are named as the entry's
Icon= is, oxt-beyond-experimental (APP_NAME), never oxt-beyond, so that a
tool that integrates it installs them beside a released OXT-Beyond's and
finds its icon; and it brings no file types (no MimeType, no
usr/share/mime), as install.sh registers them only with --open-files and
the Windows installer leaves them unticked: an OXT-Beyond installed
already stays the program that opens .oxtstack and .oxtscript files. The
package's own files keep their names (linux/oxt-beyond.desktop, the
launcher oxt-beyond: NAME).

What was learnt from HyperXTalk's AppImage (packaging/linux/build-appimage.sh
of SethMorrowSoftware/HyperXTalk) and kept: the AppDir's root entries
(AppRun, the desktop entry and icon, .DirIcon), and never bundling what
belongs to the host (libc, the GL, EGL, Wayland, DRM and X11 stacks).
What is done differently, on purpose:

  - Nothing of the system is bundled at all. OXT-Beyond's engine loads GTK 2
    (or 3), Cairo, Pango and the rest from the system with dlopen, as from
    the tar.xz, and the launcher names what is missing with the package to
    install. One program folder, tested once, ships two ways; bundling
    GTK with its themes and loaders would be a second program to test.
  - AppRun writes nothing to the user's home folder and changes no
    variable of the session (HyperXTalk's installs a desktop entry on
    every start, and turns Wayland off for its bundled WebKit): the
    launcher already makes CEF and WebKitGTK take X11 where they must.
  - The runtime is pinned (tools/oxt/appimage/type2-runtime.json: a
    tagged release, never "continuous") and its signature is checked
    against the AppImage project's key, kept here; appimagetool is not
    used, so no second downloaded program takes part in the build. This
    script writes what appimagetool writes: runtime + SquashFS (zstd).
  - The runtime is the static type 2 runtime, so the AppImage needs no
    libfuse2 (HyperXTalk's CI installs libfuse2 to run its own).

The AppImage is read-only while it runs, as an install for all users is
on Windows: what the IDE keeps of its own goes to the user's folders, as
from the tar.xz.

The runtime: --runtime and --runtime-sig name the files; otherwise they
are downloaded to --cache (default: $OXT_ASSETS_CACHE/appimage-runtime or
prebuilt/fetched-assets/appimage-runtime) from the pinned release, and a
cached pair is used again. Either way the signature must be good
(gpgv, with a keyring of the pinned key alone, and the key's fingerprint
in its VALIDSIG line), the file must be an ELF program of the platform's
architecture, and, when the pin lists one, its sha256 must match.

The SquashFS image is made by mksquashfs (squashfs-tools 4.4 or later):
zstd, 1 MiB blocks, every file owned by root, no extended attributes, the
files' own dates, and the image's date and the added files' the engine's,
so the same tar.xz gives the same AppImage.

--sums adds the AppImage's line to --out's SHA256SUMS, as the packaging
jobs keep one per artifact. Under GitHub Actions it writes the step
outputs appimage (the path), name and runtime-sha256.

Only the Python 3 standard library is used, with tar, mksquashfs and
gpgv run as programs.
"""

import argparse
import base64
import hashlib
import json
import os
import re
import shutil
import stat
import subprocess
import sys
import tempfile
import time
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, '..', '..'))
sys.path.insert(0, HERE)
import binfmt  # noqa: E402
import package as oxt_package  # noqa: E402

PRODUCT = 'OXT-Beyond'
PIN = os.path.join(HERE, 'appimage', 'type2-runtime.json')
PLATFORMS = {'linux-x86_64': 'x86_64', 'linux-arm64': 'arm64'}
ICON_SIZES = (16, 24, 32, 48, 64, 128, 256, 512)
ROOT_ICON = 256
NAME = 'oxt-beyond'
# beyond-experimental: the names of the files the AppImage adds (see the
# top); NAME stays the package's
APP_NAME = 'oxt-beyond-experimental'
# Bytes 8 to 10 of every type 2 AppImage (the runtime carries them)
APPIMAGE_MAGIC = b'AI\x02'

APPRUN = '''#!/bin/sh
# OXT-Beyond's AppImage: start the program folder's own launcher, which
# checks the system's libraries and chooses the browser exactly as it does
# in the tar.xz package (tools/oxt/package_appimage.py). The AppImage
# runtime sets APPDIR to the mounted image (and argv[0] is then the
# AppImage's, not this file's); without it, or with an APPDIR of another
# image (an image extracted with --appimage-extract and its AppRun started
# by hand from another AppImage's program), the folder of this file.
launcher=@ROOT@/oxt-beyond
here=${APPDIR:-}
if [ -z "$here" ] || [ ! -x "$here/$launcher" ]; then
    case $0 in
        */*) here=${0%/*} ;;
        *) here=. ;;
    esac
fi
exec "$here/$launcher" "$@"
'''


class AppImageError(Exception):
    pass


def appimage_name(version, platform, gtk=2):
    return '%s-%s-%s%s.AppImage' % (PRODUCT, version, platform, oxt_package.GTK3_SUFFIX if gtk == 3 else '')


def read_pin(path=PIN):
    with open(path, encoding='utf-8') as f:
        pin = json.load(f)
    for key in ('tag', 'url', 'signature_url', 'signing_key', 'fingerprint', 'arch'):
        if not pin.get(key):
            raise AppImageError('%s: no %s' % (path, key))
    if pin['tag'] in ('continuous', 'latest'):
        raise AppImageError('%s: the runtime must be a tagged release, not %r' % (path, pin['tag']))
    if not re.match(r'^[0-9A-F]{40}$', pin['fingerprint']):
        raise AppImageError('%s: the fingerprint must be 40 upper-case hex digits' % path)
    return pin


def sha256(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for block in iter(lambda: f.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def dearmor(text):
    """The binary key of an ASCII-armoured OpenPGP public key block, for a
    gpgv keyring (gpgv reads no armour)."""
    lines = text.replace('\r', '').split('\n')
    try:
        start = lines.index('-----BEGIN PGP PUBLIC KEY BLOCK-----')
        end = lines.index('-----END PGP PUBLIC KEY BLOCK-----')
    except ValueError:
        raise AppImageError('the signing key is not an armoured public key block')
    body = lines[start + 1:end]
    # Header lines end at the first blank line
    if '' in body:
        body = body[body.index('') + 1:]
    body = [x for x in body if x and not x.startswith('=')]
    try:
        return base64.b64decode(''.join(body), validate=True)
    except ValueError as e:
        raise AppImageError('the signing key is not valid base64: %s' % e)


def verify_signature(path, sig, key_file, fingerprint, gpgv='gpgv'):
    """gpgv with a keyring of key_file alone; the signature must be good
    and made by the key with that fingerprint."""
    with open(key_file, encoding='ascii') as f:
        key = dearmor(f.read())
    with tempfile.TemporaryDirectory(prefix='oxt-appimage-key-') as tmp:
        keyring = os.path.join(tmp, 'keyring.gpg')
        with open(keyring, 'wb') as f:
            f.write(key)
        try:
            proc = subprocess.run([gpgv, '--status-fd', '1', '--keyring', keyring, sig, path],
                                  stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=dict(os.environ, GNUPGHOME=tmp))
        except OSError as e:
            raise AppImageError('cannot run gpgv to check the runtime\'s signature: %s' % e)
    status = proc.stdout.decode('utf-8', 'replace')
    valid = [line.split() for line in status.splitlines() if line.startswith('[GNUPG:] VALIDSIG ')]
    if proc.returncode != 0 or not valid:
        raise AppImageError('the signature of %s is not good:\n%s%s'
                            % (path, status, proc.stderr.decode('utf-8', 'replace')))
    # [GNUPG:] VALIDSIG <signing key fpr> ... <primary key fpr> (last field)
    fprs = {valid[0][2].upper(), valid[0][-1].upper()}
    if fingerprint.upper() not in fprs:
        raise AppImageError('%s is signed by %s, not by the pinned key %s' % (path, ', '.join(sorted(fprs)), fingerprint))


def download(url, dest, tries=5, log=print):
    """url to dest, tried again after any error (a reset connection too)."""
    tmp = dest + '.part'
    for attempt in range(1, tries + 1):
        try:
            req = urllib.request.Request(url, headers={'User-Agent': 'oxt-beyond-build'})
            with urllib.request.urlopen(req, timeout=120) as r, open(tmp, 'wb') as f:
                shutil.copyfileobj(r, f)
            os.replace(tmp, dest)
            return
        except OSError as e:
            if attempt == tries:
                raise AppImageError('cannot download %s: %s' % (url, e))
            log('download of %s failed (%s); trying again' % (url, e))
            time.sleep(5 * attempt)


def check_runtime(path, platform):
    want = PLATFORMS[platform]
    arch = binfmt.elf_arch(path)
    if arch != want:
        raise AppImageError('%s is not an ELF program for %s (%s)' % (path, want, arch or 'not ELF'))
    with open(path, 'rb') as f:
        head = f.read(16)
    if head[8:11] != APPIMAGE_MAGIC:
        raise AppImageError('%s has no type 2 AppImage mark at byte 8' % path)


def get_runtime(platform, pin, runtime=None, sig=None, cache=None, verify=True, log=print):
    """(runtime path, its sha256), checked."""
    arch = pin['arch'].get(platform)
    if not arch:
        raise AppImageError('the pin names no runtime for %s' % platform)
    if bool(runtime) != bool(sig):
        raise AppImageError('give --runtime and --runtime-sig together')
    if not runtime:
        cache = cache or os.path.join(os.environ.get('OXT_ASSETS_CACHE') or
                                      os.path.join(REPO, 'prebuilt', 'fetched-assets'), 'appimage-runtime')
        folder = os.path.join(cache, pin['tag'])
        os.makedirs(folder, exist_ok=True)
        runtime = os.path.join(folder, 'runtime-' + arch)
        sig = runtime + '.sig'
        for url, dest in ((pin['url'], runtime), (pin['signature_url'], sig)):
            if not os.path.isfile(dest):
                url = url.format(tag=pin['tag'], arch=arch)
                log('Downloading %s' % url)
                download(url, dest, log=log)
    digest = sha256(runtime)
    if verify:
        try:
            verify_signature(runtime, sig, os.path.join(os.path.dirname(PIN), pin['signing_key']), pin['fingerprint'])
        except AppImageError:
            # A bad cached pair is not kept for the next run
            if not os.environ.get('OXT_KEEP_BAD_RUNTIME'):
                for p in (runtime, sig):
                    if cache and p.startswith(cache):
                        try:
                            os.remove(p)
                        except OSError:
                            pass
            raise
        want = (pin.get('sha256') or {}).get(platform)
        if want and want.lower() != digest:
            raise AppImageError('the runtime for %s has sha256 %s, not the pinned %s' % (platform, digest, want))
    check_runtime(runtime, platform)
    return runtime, digest


def package_root_of(listing):
    tops = sorted({name.split('/', 1)[0] for name in listing if name and name != '.'})
    tops = [t for t in tops if t not in ('.', '')]
    if len(tops) != 1 or not re.match(r'^%s-[0-9][0-9A-Za-z.+-]*$' % PRODUCT, tops[0]):
        raise AppImageError('the package must hold the one folder %s-<version>, not: %s' % (PRODUCT, ' '.join(tops)))
    return tops[0]


def desktop_entry(text, version):
    """The package's desktop entry for the AppImage: no TryExec, no
    MimeType (beyond-experimental: no file types, see the top), and
    X-AppImage-Version (and Exec kept, which tools that integrate an
    AppImage replace with its path)."""
    out = []
    section = None
    for line in text.replace('\r\n', '\n').split('\n'):
        stripped = line.strip()
        if stripped.startswith('['):
            section = stripped
        if section == '[Desktop Entry]' and (stripped.startswith('TryExec=') or
                                             stripped.startswith('MimeType=') or
                                             stripped.startswith('X-AppImage-Version=')):
            continue
        out.append(line)
    while out and out[-1] == '':
        out.pop()
    if '[Desktop Entry]' not in out:
        raise AppImageError('the desktop entry has no [Desktop Entry] group')
    # The key goes at the end of the [Desktop Entry] group
    end = len(out)
    start = out.index('[Desktop Entry]')
    for i in range(start + 1, len(out)):
        if out[i].strip().startswith('['):
            end = i
            break
    while end > start + 1 and out[end - 1] == '':
        end -= 1
    out.insert(end, 'X-AppImage-Version=%s' % version)
    if not any(x.startswith('Exec=') for x in out):
        raise AppImageError('the desktop entry has no Exec line')
    return '\n'.join(out) + '\n'


def apprun(root):
    return APPRUN.replace('@ROOT@', root)


def stage(package, work, platform, log=print):
    """Extracts the package into work/AppDir and adds the AppImage's own
    files; returns (AppDir, package root, version, the date to give the
    added files)."""
    appdir = os.path.join(work, 'AppDir')
    if os.path.exists(appdir):
        shutil.rmtree(appdir)
    os.makedirs(appdir)
    listing = subprocess.run(['tar', '-tJf', package], stdout=subprocess.PIPE, check=True).stdout
    root = package_root_of(listing.decode('utf-8', 'surrogateescape').splitlines())
    version = oxt_package.read_package_root(root)[0]
    log('Extracting %s ...' % package)
    # As a user does (tar keeps modes and links; no owner as root)
    subprocess.run(['tar', '-xJf', package, '-C', appdir, '--no-same-owner'], check=True)
    program = os.path.join(appdir, root)
    engine = os.path.join(program, PRODUCT)
    launcher = os.path.join(program, NAME)
    for f in (engine, launcher):
        if not (os.path.isfile(f) and os.access(f, os.X_OK)):
            raise AppImageError('%s is missing or not executable in the package' % os.path.relpath(f, appdir))
    arch = binfmt.elf_arch(engine)
    if arch != PLATFORMS[platform]:
        raise AppImageError('the package\'s engine is for %s, not %s' % (arch, platform))
    linux = os.path.join(program, 'linux')
    with open(os.path.join(linux, NAME + '.desktop'), encoding='utf-8') as f:
        desktop = desktop_entry(f.read(), version)
    # beyond-experimental: the entry names the icon the AppImage adds, or a
    # tool that integrates it would show none
    if 'Icon=%s' % APP_NAME not in desktop.splitlines():
        raise AppImageError('the desktop entry\'s Icon is not %s, the name of the AppImage\'s icon' % APP_NAME)
    icons = {}
    for n in ICON_SIZES:
        p = os.path.join(linux, 'icons', '%s-%d.png' % (NAME, n))
        if not os.path.isfile(p):
            raise AppImageError('the package has no %s' % os.path.relpath(p, appdir))
        icons[n] = p
    date = int(os.environ['SOURCE_DATE_EPOCH']) if os.environ.get('SOURCE_DATE_EPOCH') else \
        int(os.lstat(engine).st_mtime)

    def write(rel, data, mode=0o644):
        path = os.path.join(appdir, *rel.split('/'))
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'wb') as f:
            f.write(data)
        os.chmod(path, mode)

    def read(p):
        with open(p, 'rb') as f:
            return f.read()

    write('AppRun', apprun(root).encode('ascii'), 0o755)
    write(APP_NAME + '.desktop', desktop.encode('utf-8'))
    write('usr/share/applications/%s.desktop' % APP_NAME, desktop.encode('utf-8'))
    write(APP_NAME + '.png', read(icons[ROOT_ICON]))
    os.symlink(APP_NAME + '.png', os.path.join(appdir, '.DirIcon'))
    for n, p in icons.items():
        write('usr/share/icons/hicolor/%dx%d/apps/%s.png' % (n, n, APP_NAME), read(p))
    # The added files' and folders' dates (the program folder keeps its own)
    added = ['AppRun', APP_NAME + '.desktop', APP_NAME + '.png', '.DirIcon', 'usr']
    for name in added:
        top = os.path.join(appdir, name)
        paths = [top]
        if os.path.isdir(top) and not os.path.islink(top):
            for d, dirs, files in os.walk(top):
                paths += [os.path.join(d, x) for x in dirs + files]
        for p in paths:
            os.utime(p, (date, date), follow_symlinks=False)
    os.chmod(appdir, 0o755)
    os.utime(appdir, (date, date))
    return appdir, root, version, date


def mksquashfs(appdir, image, date, level=19, tool='mksquashfs'):
    if os.path.exists(image):
        os.remove(image)
    cmd = [tool, appdir, image, '-noappend', '-comp', 'zstd', '-Xcompression-level', str(level),
           '-b', '1M', '-all-root', '-no-xattrs', '-mkfs-time', str(date), '-no-progress', '-quiet']
    try:
        subprocess.run(cmd, check=True)
    except OSError as e:
        raise AppImageError('cannot run mksquashfs (squashfs-tools): %s' % e)
    except subprocess.CalledProcessError as e:
        raise AppImageError('mksquashfs failed (exit status %d)' % e.returncode)


def assemble(runtime, image, out_path):
    """runtime + image, mode 0755 (written beside, then renamed)."""
    tmp = out_path + '.part'
    with open(tmp, 'wb') as out:
        for p in (runtime, image):
            with open(p, 'rb') as f:
                shutil.copyfileobj(f, out, 1 << 20)
    os.chmod(tmp, 0o755)
    os.replace(tmp, out_path)


def add_to_sums(out, name):
    """Adds (or replaces) name's line in out/SHA256SUMS."""
    sums = os.path.join(out, 'SHA256SUMS')
    lines = []
    if os.path.isfile(sums):
        with open(sums, 'rb') as f:
            lines = [x for x in f.read().decode('utf-8').splitlines()
                     if x.strip() and x.split(None, 1)[-1].lstrip('*') != name]
    lines.append('%s  %s' % (sha256(os.path.join(out, name)), name))
    with open(sums, 'wb') as f:
        f.write(('\n'.join(lines) + '\n').encode('utf-8'))


def package(platform, pkg, out, runtime=None, runtime_sig=None, cache=None, work=None, sums=False, level=19,
            verify=True, pin=None, log=print):
    """Writes the AppImage; returns (its path, the runtime's sha256)."""
    if platform not in PLATFORMS:
        raise AppImageError('no AppImage for %s (only %s)' % (platform, ', '.join(sorted(PLATFORMS))))
    pin = pin or read_pin()
    runtime, digest = get_runtime(platform, pin, runtime, runtime_sig, cache, verify=verify, log=log)
    log('Runtime      : %s (type2-runtime %s, sha256 %s)' % (runtime, pin['tag'], digest))
    os.makedirs(out, exist_ok=True)
    own_work = work is None
    work = work or tempfile.mkdtemp(prefix='oxt-appimage-', dir=os.environ.get('RUNNER_TEMP'))
    try:
        appdir, root, version, date = stage(pkg, work, platform, log=log)
        image = os.path.join(work, 'image.squashfs')
        log('SquashFS     : zstd level %d ...' % level)
        mksquashfs(appdir, image, date, level)
        name = appimage_name(version, platform, oxt_package.read_package_root(root)[1])
        path = os.path.join(out, name)
        assemble(runtime, image, path)
    finally:
        if own_work:
            shutil.rmtree(work, ignore_errors=True)
    log('AppImage     : %s (%.1f MB)' % (path, os.path.getsize(path) / 1e6))
    if sums:
        add_to_sums(out, name)
        log('SHA256SUMS   : %s added' % name)
    return path, digest


def github_output(**values):
    path = os.environ.get('GITHUB_OUTPUT')
    if path:
        with open(path, 'a', encoding='utf-8') as f:
            for k, v in values.items():
                f.write('%s=%s\n' % (k, v))


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--platform', required=True, choices=sorted(PLATFORMS))
    ap.add_argument('--package', required=True, metavar='FILE', help='the tar.xz of the package job')
    ap.add_argument('--out', required=True, metavar='DIR')
    ap.add_argument('--runtime', metavar='FILE', help='the runtime, instead of the pinned download')
    ap.add_argument('--runtime-sig', metavar='FILE', help='its detached signature')
    ap.add_argument('--cache', metavar='DIR', help='where the downloaded runtime is kept')
    ap.add_argument('--work', metavar='DIR', help='a folder for the AppDir and the image (kept)')
    ap.add_argument('--sums', action='store_true', help="add the AppImage to --out's SHA256SUMS")
    ap.add_argument('--zstd-level', type=int, default=19, metavar='N', help='default: %(default)s')
    args = ap.parse_args(argv)
    try:
        path, digest = package(args.platform, args.package, args.out, args.runtime, args.runtime_sig, args.cache,
                               args.work, args.sums, args.zstd_level)
    except (AppImageError, subprocess.CalledProcessError) as e:
        msg = str(e)
        if os.environ.get('GITHUB_ACTIONS'):
            print('::error title=AppImage::%s' % msg.replace('\n', '%0A'))
        print('package_appimage.py: %s' % msg, file=sys.stderr)
        return 1
    github_output(appimage=path, name=os.path.basename(path), **{'runtime-sha256': digest})
    return 0


if __name__ == '__main__':
    sys.exit(main())
