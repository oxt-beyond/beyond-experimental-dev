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

"""Check the Linux AppImage (tools/oxt/package_appimage.py) as users get
it, headless, against the tar.xz package it was made from.

  python3 tools/ci/appimage_check.py --appimage FILE --install DIR
      [--platform P] [--fuse required|auto|off] [--smoke]
      [--require-desktop-tools] [--work DIR] [--log FILE] [--timeout S]

DIR is the tar.xz extracted as a user extracts it (the build job's
OXT_ROOT: the folder OXT-Beyond-<version>). The checks:

  file       an ELF program of the platform's architecture, executable,
             with the type 2 AppImage mark at byte 8
  contents   extracted by the AppImage's own runtime (--appimage-extract):
             at its top only AppRun, .DirIcon (a link to
             oxt-beyond-experimental.png), oxt-beyond-experimental.desktop,
             oxt-beyond-experimental.png, usr and the program
             folder; and the program folder the same as DIR, file for
             file: the same names, kinds, permission bits, link targets
             and bytes (sha256). The AppImage carries the package and
             nothing of the build machine.
  desktop    its desktop entry with X-AppImage-Version (the version),
             Icon=oxt-beyond-experimental, without TryExec and (as
             beyond-experimental brings no file types unless asked)
             without MimeType, and desktop-file-validate silent on it
             (with --require-desktop-tools a missing desktop-file-validate
             is a failure)
  run (FUSE) "<AppImage> -ui tools/ci/appimage-probe.livecodescript", as a
             user starts it: the runtime mounts the image (FUSE), AppRun
             starts the package's launcher, which starts the engine with
             -ui; the engine must finish with status 0 and say that it
             ran from the mounted image's program folder, with APPIMAGE
             the AppImage's path; and the image must be unmounted after
  run        the same with APPIMAGE_EXTRACT_AND_RUN=1, where FUSE is not
  (extract)  there (a container): the runtime extracts the image to a
             temporary folder and runs it from there
  smoke      with --smoke, tools/ci/run_livecode_check.py smoke with the
             AppImage as the engine and the mounted image's program folder
             as the install (--appimage-mount), or without FUSE the
             extracted one: the script engine, ICU, OpenSSL, SQLite,
             revXML, revZip and every bundled xTalk extension, loaded and
             called from the read-only image

--fuse required (CI's) fails the run (FUSE) check when FUSE cannot be used
(no /dev/fuse, or neither fusermount3 nor fusermount); auto skips it then,
off always. The run (extract) check needs no FUSE and always runs.

Exit status: 0 when every check passed, 1 otherwise, 2 for a usage error.
Under GitHub Actions failures are ::error:: annotations, and a summary
goes to the job summary.

Only the Python 3 standard library is used.
"""

import argparse
import hashlib
import os
import shutil
import stat
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(REPO, 'tools', 'oxt'))
import binfmt  # noqa: E402
import package  # noqa: E402
import package_appimage  # noqa: E402

PROBE = os.path.join(HERE, 'appimage-probe.livecodescript')
# beyond-experimental: the AppImage's own files are oxt-beyond-experimental's
# (tools/oxt/package_appimage.py, APP_NAME)
TOP = ('.DirIcon', 'AppRun', package_appimage.APP_NAME + '.desktop', package_appimage.APP_NAME + '.png', 'usr')

_log_file = None


def log(msg=''):
    print(msg, flush=True)
    if _log_file:
        _log_file.write(msg + '\n')
        _log_file.flush()


class Results:
    def __init__(self):
        self.passed = []
        self.failed = []
        self.skipped = []

    def check(self, name, ok, detail=''):
        (self.passed if ok else self.failed).append((name, detail))
        log('%s %s%s' % ('PASS' if ok else 'FAIL', name, (': ' + detail) if detail else ''))
        if not ok and os.environ.get('GITHUB_ACTIONS'):
            print('::error title=AppImage check (%s)::%s' % (name, (detail or name).replace('\n', '%0A')))

    def skip(self, name, why):
        self.skipped.append((name, why))
        log('SKIP %s: %s' % (name, why))


def sha256(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for block in iter(lambda: f.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def tree(root):
    """{relative path: (kind, permission bits, link target or sha256)},
    the root itself left out."""
    out = {}
    for d, dirs, files in os.walk(root):
        dirs.sort()
        for name in sorted(dirs + files):
            p = os.path.join(d, name)
            rel = os.path.relpath(p, root)
            st = os.lstat(p)
            mode = stat.S_IMODE(st.st_mode)
            if stat.S_ISLNK(st.st_mode):
                out[rel] = ('link', None, os.readlink(p))
            elif stat.S_ISDIR(st.st_mode):
                out[rel] = ('dir', mode, None)
            elif stat.S_ISREG(st.st_mode):
                out[rel] = ('file', mode, (st.st_size, sha256(p)))
            else:
                out[rel] = ('other', mode, None)
    return out


def compare_trees(expected, actual, limit=20):
    """Lines saying how actual differs from expected ([] when it does not)."""
    a, b = tree(expected), tree(actual)
    problems = []
    for rel in sorted(set(a) - set(b)):
        problems.append('missing: %s' % rel)
    for rel in sorted(set(b) - set(a)):
        problems.append('not in the package: %s' % rel)
    for rel in sorted(set(a) & set(b)):
        if a[rel] != b[rel]:
            ka, ma, xa = a[rel]
            kb, mb, xb = b[rel]
            if ka != kb:
                problems.append('%s: a %s, not a %s' % (rel, kb, ka))
            elif ma != mb:
                problems.append('%s: mode %o, not %o' % (rel, mb or 0, ma or 0))
            elif ka == 'link':
                problems.append('%s: links to %s, not %s' % (rel, xb, xa))
            else:
                problems.append('%s: other bytes' % rel)
    if len(problems) > limit:
        problems = problems[:limit] + ['... and %d more' % (len(problems) - limit)]
    return problems


def fuse_available():
    if not os.path.exists('/dev/fuse'):
        return False, 'no /dev/fuse'
    if not (shutil.which('fusermount3') or shutil.which('fusermount')):
        return False, 'neither fusermount3 nor fusermount (fuse3) is installed'
    return True, ''


def clean_env(**extra):
    env = dict(os.environ)
    for k in ('APPIMAGE_EXTRACT_AND_RUN', 'APPIMAGE', 'APPDIR', 'ARGV0', 'OWD'):
        env.pop(k, None)
    env.update(extra)
    return env


def parse_probe(lines):
    out = {}
    for line in lines:
        key, _, value = line.partition(' ')
        if key in ('ENGINE', 'VERSION', 'PLATFORM', 'PROCESSOR', 'APPIMAGE', 'APPDIR'):
            out[key] = value
        elif line.strip() == 'DONE':
            out['DONE'] = True
    return out


def mounted(path):
    try:
        with open('/proc/self/mounts', encoding='utf-8', errors='replace') as f:
            return any(line.split()[1:2] == [path] for line in f)
    except OSError:
        return False


def probe_problems(info, code, appimage, root, mode):
    """What is wrong with one probe run (mode 'fuse' or 'extract')."""
    problems = []
    if code != 0:
        problems.append('the engine ended with exit status %s' % code)
    if not info.get('DONE'):
        problems.append('the probe did not finish (no DONE line)')
    if info.get('APPIMAGE') != os.path.realpath(appimage):
        problems.append('APPIMAGE is %r, not %r' % (info.get('APPIMAGE'), os.path.realpath(appimage)))
    appdir = info.get('APPDIR') or ''
    engine = info.get('ENGINE') or ''
    if not appdir:
        problems.append('APPDIR is empty: the runtime did not start AppRun')
    elif engine.rstrip('/') != '%s/%s' % (appdir.rstrip('/'), root):
        problems.append('the engine ran from %r, not from %s/%s' % (engine, appdir, root))
    if mode == 'fuse' and '/.mount_' not in appdir:
        problems.append('APPDIR %r is not a mounted image (/.mount_...)' % appdir)
    if mode == 'extract' and 'appimage_extracted_' not in appdir:
        problems.append('APPDIR %r is not an extracted image (appimage_extracted_...)' % appdir)
    if not info.get('VERSION'):
        problems.append('no version')
    return problems


def run_probe(appimage, root, mode, work, timeout):
    env = clean_env()
    if mode == 'extract':
        tmp = os.path.join(work, 'extract-and-run-tmp')
        os.makedirs(tmp, exist_ok=True)
        env.update(APPIMAGE_EXTRACT_AND_RUN='1', TMPDIR=tmp)
    try:
        proc = subprocess.run([appimage, '-ui', PROBE], cwd=work, env=env, stdout=subprocess.PIPE,
                              stderr=subprocess.PIPE, timeout=timeout)
        code, out, err = proc.returncode, proc.stdout, proc.stderr
    except subprocess.TimeoutExpired as e:
        code, out, err = 'none (timed out after %d s)' % timeout, e.stdout or b'', e.stderr or b''
    lines = out.decode('utf-8', 'replace').splitlines()
    for line in lines:
        log('  | ' + line)
    for line in err.decode('utf-8', 'replace').splitlines()[-20:]:
        if line.strip():
            log('  ! ' + line)
    info = parse_probe(lines)
    problems = probe_problems(info, code, appimage, root, mode)
    if mode == 'fuse' and info.get('APPDIR'):
        # The runtime unmounts the image once the program ends
        for _ in range(20):
            if not mounted(info['APPDIR']):
                break
            time.sleep(0.25)
        else:
            problems.append('%s is still mounted after the program ended' % info['APPDIR'])
    return problems


class Mount:
    """<AppImage> --appimage-mount: the runtime prints the mount point and
    keeps the image mounted until it is ended."""

    def __init__(self, appimage, timeout=60):
        self.proc = subprocess.Popen([appimage, '--appimage-mount'], env=clean_env(), stdout=subprocess.PIPE,
                                     stderr=subprocess.PIPE)
        line = self.proc.stdout.readline().decode('utf-8', 'replace').strip()
        if not line or not os.path.isdir(line):
            self.close()
            raise RuntimeError('--appimage-mount printed no mount point (%r)' % line)
        self.path = line

    def close(self):
        if self.proc.poll() is None:
            self.proc.terminate()
            try:
                self.proc.wait(timeout=20)
            except subprocess.TimeoutExpired:
                self.proc.kill()
                self.proc.wait()


def run_smoke(appimage, install, platform, env, log_path, timeout):
    cmd = [sys.executable, os.path.join(HERE, 'run_livecode_check.py'), 'smoke', '--install', install,
           '--engine', appimage, '--platform', platform, '--timeout', str(timeout)]
    if log_path:
        cmd += ['--log', log_path]
    log('$ ' + ' '.join(cmd))
    # Its own job summary and step outputs are its, not this check's
    env = dict(env)
    env.pop('GITHUB_OUTPUT', None)
    return subprocess.run(cmd, env=env).returncode


def check(args):
    r = Results()
    appimage = os.path.abspath(args.appimage)
    install = os.path.abspath(args.install)
    root = os.path.basename(install.rstrip('/'))
    version = package.read_package_root(root)[0]
    work = args.work or tempfile.mkdtemp(prefix='oxt-appimage-check-', dir=os.environ.get('RUNNER_TEMP'))
    os.makedirs(work, exist_ok=True)
    log('AppImage: %s (%.1f MB)' % (appimage, os.path.getsize(appimage) / 1e6))
    log('Package : %s' % install)

    # file
    want = package_appimage.PLATFORMS[args.platform]
    arch = binfmt.elf_arch(appimage)
    with open(appimage, 'rb') as f:
        head = f.read(16)
    r.check('file', arch == want and head[8:11] == package_appimage.APPIMAGE_MAGIC and os.access(appimage, os.X_OK),
            'ELF %s, AppImage mark %r, executable %s' % (arch, head[8:11], os.access(appimage, os.X_OK)))

    # contents
    extracted = os.path.join(work, 'squashfs-root')
    if os.path.exists(extracted):
        shutil.rmtree(extracted)
    proc = subprocess.run([appimage, '--appimage-extract'], cwd=work, env=clean_env(),
                          stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
    if proc.returncode != 0 or not os.path.isdir(extracted):
        r.check('contents', False, '--appimage-extract failed (%d): %s'
                % (proc.returncode, proc.stderr.decode('utf-8', 'replace')[-500:]))
    else:
        top = sorted(os.listdir(extracted))
        problems = []
        if top != sorted(TOP + (root,)):
            problems.append('its top holds %s, not %s' % (', '.join(top), ', '.join(sorted(TOP + (root,)))))
        apprun = os.path.join(extracted, 'AppRun')
        if not (os.path.isfile(apprun) and os.access(apprun, os.X_OK)):
            problems.append('AppRun is missing or not executable')
        diricon = os.path.join(extracted, '.DirIcon')
        if not (os.path.islink(diricon) and os.readlink(diricon) == package_appimage.APP_NAME + '.png'):
            problems.append('.DirIcon is not a link to %s.png' % package_appimage.APP_NAME)
        if os.path.isdir(os.path.join(extracted, root)):
            problems += compare_trees(install, os.path.join(extracted, root))
        r.check('contents', not problems, '\n'.join(problems) or 'the program folder is the package, file for file')

        # desktop
        desktop = os.path.join(extracted, package_appimage.APP_NAME + '.desktop')
        problems = []
        try:
            with open(desktop, encoding='utf-8') as f:
                text = f.read()
        except OSError as e:
            text = ''
            problems.append(str(e))
        lines = text.splitlines()
        if 'X-AppImage-Version=%s' % version not in lines:
            problems.append('no X-AppImage-Version=%s' % version)
        if any(x.startswith('TryExec=') for x in lines):
            problems.append('it has a TryExec line')
        if 'Icon=%s' % package_appimage.APP_NAME not in lines:
            problems.append('its Icon is not %s' % package_appimage.APP_NAME)
        if any(x.startswith('MimeType=') for x in lines):
            problems.append('it has a MimeType line')
        if os.path.exists(os.path.join(extracted, 'usr', 'share', 'mime')):
            problems.append('it has usr/share/mime')
        validator = shutil.which('desktop-file-validate')
        if validator and text:
            v = subprocess.run([validator, desktop], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            out = v.stdout.decode('utf-8', 'replace').strip()
            if v.returncode != 0 or 'error:' in out or 'warning:' in out:
                problems.append('desktop-file-validate: %s' % out)
        elif not validator and args.require_desktop_tools:
            problems.append('desktop-file-validate is not installed')
        r.check('desktop', not problems, '\n'.join(problems) or 'X-AppImage-Version=%s%s'
                % (version, ', desktop-file-validate silent' if validator else ''))

    # run (FUSE)
    fuse, why = fuse_available()
    if args.fuse == 'off':
        r.skip('run (FUSE)', '--fuse off')
    elif not fuse and args.fuse == 'auto':
        r.skip('run (FUSE)', why)
    elif not fuse:
        r.check('run (FUSE)', False, 'FUSE cannot be used here: %s' % why)
    else:
        log('Run, the image mounted (FUSE):')
        problems = run_probe(appimage, root, 'fuse', work, args.timeout)
        r.check('run (FUSE)', not problems, '\n'.join(problems) or 'the engine ran from the mounted image')

    # run (extract)
    log('Run, the image extracted (APPIMAGE_EXTRACT_AND_RUN=1):')
    problems = run_probe(appimage, root, 'extract', work, args.timeout)
    r.check('run (extract)', not problems, '\n'.join(problems) or 'the engine ran from the extracted image')

    # smoke
    if args.smoke:
        smoke_log = (args.log + '.smoke') if args.log else None
        if fuse and args.fuse != 'off':
            try:
                m = Mount(appimage)
            except RuntimeError as e:
                r.check('smoke', False, str(e))
            else:
                try:
                    log('Smoke test, the image mounted at %s:' % m.path)
                    code = run_smoke(appimage, os.path.join(m.path, root), args.platform, clean_env(), smoke_log,
                                     args.timeout)
                finally:
                    m.close()
                r.check('smoke', code == 0, 'run_livecode_check.py smoke exit status %d (read-only image)' % code)
        elif os.path.isdir(os.path.join(extracted, root)):
            log('Smoke test, the image extracted (no FUSE):')
            code = run_smoke(appimage, os.path.join(extracted, root), args.platform,
                             clean_env(APPIMAGE_EXTRACT_AND_RUN='1'), smoke_log, args.timeout)
            r.check('smoke', code == 0, 'run_livecode_check.py smoke exit status %d (extracted image)' % code)
        else:
            r.check('smoke', False, 'nothing to test: the image could not be extracted')

    if not args.work:
        shutil.rmtree(work, ignore_errors=True)
    summary = 'AppImage check: %d passed, %d failed, %d skipped' % (len(r.passed), len(r.failed), len(r.skipped))
    log(summary)
    path = os.environ.get('GITHUB_STEP_SUMMARY')
    if path:
        with open(path, 'a', encoding='utf-8') as f:
            f.write('### AppImage (%s)\n\n%s.\n\n' % (args.platform, summary))
            for name, detail in r.failed:
                f.write('- FAIL %s: %s\n' % (name, detail.replace('\n', '; ')))
            for name, why in r.skipped:
                f.write('- skipped %s: %s\n' % (name, why))
            f.write('\n')
    return 1 if r.failed else 0


def main(argv=None):
    global _log_file
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--appimage', required=True, metavar='FILE')
    ap.add_argument('--install', required=True, metavar='DIR', help='the tar.xz package, extracted')
    ap.add_argument('--platform', choices=sorted(package_appimage.PLATFORMS),
                    default='linux-arm64' if os.uname().machine in ('aarch64', 'arm64') else 'linux-x86_64')
    ap.add_argument('--fuse', choices=('required', 'auto', 'off'), default='auto')
    ap.add_argument('--smoke', action='store_true', help='run the smoke test through the AppImage too')
    ap.add_argument('--require-desktop-tools', action='store_true')
    ap.add_argument('--work', metavar='DIR', help='a folder for the extracted image (kept)')
    ap.add_argument('--log', metavar='FILE')
    ap.add_argument('--timeout', type=int, default=300, help='seconds for each run (default: %(default)s)')
    args = ap.parse_args(argv)
    for path, what in ((args.appimage, 'file'), (args.install, 'dir')):
        if not (os.path.isfile(path) if what == 'file' else os.path.isdir(path)):
            ap.error('%s does not exist' % path)
    if args.log:
        _log_file = open(args.log, 'w', encoding='utf-8')
    try:
        return check(args)
    finally:
        if _log_file:
            _log_file.close()


if __name__ == '__main__':
    sys.exit(main())
