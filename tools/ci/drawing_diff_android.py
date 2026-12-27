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

"""The drawing diff (tools/ci/drawing_diff.py) for OXT-Beyond's own Android
engine: the same cases, made by two builds of it on the same device or
emulator, compared in the same way and as strictly.

  python3 tools/ci/drawing_diff_android.py prepare --work DIR
  python3 tools/ci/android_check.py ide --install IDE --work DIR --sdk SDK --jdk JDK \\
      --no-units --builds debug --probe tests --android-engine beyond
  python3 tools/ci/drawing_diff_android.py run --apk FILE --serial SERIAL --sdk SDK --out DIR
  python3 tools/ci/drawing_diff_android.py check --old FILE --new FILE --serial SERIAL --sdk SDK --out DIR

prepare puts into --work what android_check.py's "tests" probe builds its
standalone from (the stack's script and its copy files, beside the stack
file it saves there): tools/ci/drawing-diff.livecodescript under the name
the probe reads, and in oxt-tests/ the fonts the cases name, numbered in
the order of drawing_diff.FONTS, with files.txt, their names. The builder
moves a font it finds in the copy files to the package's fonts folder and
the engine registers those as it starts, so the script loads none on
Android: it checks that the families are known. The package
is then built by the IDE's own builder, once in an IDE that has the old
engine in Runtime/Android/Beyond and once in one that has the new, and is
the "tests" probe's app (its identifier), so the two are never installed
together.

run installs a package, starts it, and waits until the script has written
DONE or an ERROR into log.txt in the app's documents folder (drawing-out/,
where it writes on Android what it writes into $OXT_DRAWING_OUT on the
desktop), or has written nothing new (to log.txt or metrics.txt) for
--timeout seconds. It then reads
that folder back from the device (as root: the builder's packages are not
debuggable, so this needs an emulator image that allows adb root) into
--out, which is a run's folder as drawing_diff.py's "compare" reads one,
and uninstalls the app. The device's log is not used: it can drop lines,
and a picture is not a line.

check runs the old package twice and the new package once, and compares,
as drawing_diff.py's "check" does, which says when the old package runs
more often than that. With --changed FILE it leaves out what was changed on
purpose (tools/ci/drawing-changed-android.txt; drawing_diff.py says how such
a file is written).

Only the engine a stack asks for with "android,engine" "beyond" is
compared. The other, LiveCode 9.6.3's, is carried as it was built and no
change here can alter what it draws.

Exit status as drawing_diff.py's: 0 the same, 1 different, 2 could not be
made. Only the Python 3 standard library is used.
"""

import argparse
import io
import os
import re
import shutil
import subprocess
import sys
import tarfile
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import drawing_diff  # noqa: E402
from drawing_diff import BROKEN, SAME, NotARun, log  # noqa: E402

# As android_check.py's "tests" probe names them (kTestsScript, kTestsFiles
# and kTestsIdentifier in android-check.livecodescript; test_drawing_diff_android.py
# holds these to that file)
SCRIPT_NAME = 'android-tests.livecodescript'
FILES_FOLDER = 'oxt-tests'
EXTENSIONS_FOLDER = 'packaged_extensions'
IDENTIFIER = 'org.openxtalk.check.androidtests'
ACTIVITY = IDENTIFIER + '/.mblandroid'
# Where the script writes, in the app's documents folder, which is
# Android's getFilesDir() (Engine.java, getSpecialFolderPath)
OUT_FOLDER = 'drawing-out'
FILES = '/data/data/%s/files' % IDENTIFIER
NO_LOG = 'OXT-NO-LOG-YET'
# What may come back from the device: a run's files and nothing else
MEMBER = re.compile(r'^(?:\./)?%s/([A-Za-z0-9][A-Za-z0-9._-]*\.(?:png|txt))$' % re.escape(OUT_FOLDER))
# The most a run's folder may hold, unpacked: far above what 190 small
# pictures are, far below what would fill a runner's disk
MOST_BYTES = 200 * 1024 * 1024


# ----------------------------------------------------------------- prepare
def font_names(repo=drawing_diff.REPO):
    """(name in the package, file) of the fonts, numbered so that their
    order is drawing_diff.FONTS', as the desktop run loads them."""
    paths = drawing_diff.font_list(repo).split('\n')
    return [('%02d-%s' % (n, os.path.basename(path)), path) for n, path in enumerate(paths, 1)]


def prepare(work, repo=drawing_diff.REPO):
    work = os.path.abspath(work)
    os.makedirs(work, exist_ok=True)
    for folder in (FILES_FOLDER, EXTENSIONS_FOLDER):
        shutil.rmtree(os.path.join(work, folder), ignore_errors=True)
        os.makedirs(os.path.join(work, folder))
    fonts = font_names(repo)
    for name, path in fonts:
        shutil.copyfile(path, os.path.join(work, FILES_FOLDER, name))
    with open(os.path.join(work, FILES_FOLDER, 'files.txt'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(''.join(name + '\n' for name, _ in fonts))
    # the probe's second copy-files folder, which this script needs
    # nothing from: a folder the builder copies must not be empty
    with open(os.path.join(work, EXTENSIONS_FOLDER, 'none.txt'), 'w', encoding='utf-8', newline='\n') as f:
        f.write('The drawing diff loads no extension.\n')
    shutil.copyfile(drawing_diff.SCRIPT, os.path.join(work, SCRIPT_NAME))
    log('Prepared the drawing diff in %s: the script as %s, %d fonts in %s' % (
        work, SCRIPT_NAME, len(fonts), FILES_FOLDER))


# --------------------------------------------------------------- the device
class Device:
    """The app on a device through adb (a stand-in in the tests)."""

    def __init__(self, adb, serial):
        self.adb = adb
        self.serial = serial
        self.rooted = False

    def root(self):
        """adb as root, once: the builder's packages are not debuggable
        (android:debuggable="false" in the manifest it writes), so run-as
        is refused, and the app's own folder is read as root instead. An
        emulator's image without Google Play allows it; a device that does
        not is one this cannot run on, and says so."""
        if self.rooted:
            return
        _, out = self.a('root', timeout=60)
        self.a('wait-for-device', timeout=120)
        _, who = self.a('shell', 'id', '-u', timeout=60)
        if who.strip() != b'0':
            raise RuntimeError('adb cannot be root on %s (%s), and the app\'s files cannot be read without it'
                               % (self.serial, (out + who).decode('utf-8', 'replace').strip()[-300:]))
        self.rooted = True

    def a(self, *cmd, timeout=180):
        """(exit status, output as bytes) of an adb command."""
        try:
            r = subprocess.run([self.adb, '-s', self.serial] + list(cmd), stdout=subprocess.PIPE,
                               stderr=subprocess.STDOUT, timeout=timeout)
        except subprocess.TimeoutExpired as e:
            return None, e.stdout or b''
        except OSError as e:
            raise RuntimeError('cannot run %s: %s' % (self.adb, e))
        return r.returncode, r.stdout

    def install(self, apk):
        self.a('uninstall', IDENTIFIER)
        _, out = self.a('install', '-r', apk, timeout=900)
        if b'Success' not in out:
            raise RuntimeError('%s does not install on %s: %s' % (
                os.path.basename(apk), self.serial, out.decode('utf-8', 'replace').strip()[-800:]))

    def start(self):
        _, out = self.a('shell', 'am', 'start', '-n', ACTIVITY)
        if b'Error' in out:
            raise RuntimeError('the app does not start: %s' % out.decode('utf-8', 'replace').strip()[-500:])

    def stop(self):
        self.a('shell', 'am', 'force-stop', IDENTIFIER)

    def uninstall(self):
        self.a('uninstall', IDENTIFIER)

    def log_text(self):
        """The text of the script's log.txt so far ('' when there is none
        yet)."""
        self.root()
        # (through a shell, for its exit status: exec-out has none)
        status, out = self.a('shell', 'cat %s/%s/log.txt 2>/dev/null || echo %s' % (FILES, OUT_FOLDER, NO_LOG),
                             timeout=60)
        text = out.decode('utf-8', 'replace').replace('\r\n', '\n')
        if status != 0 or NO_LOG in text:
            return ''
        return text

    def progress(self):
        """How much the script has measured so far (the size of its
        metrics.txt, 0 when there is none): log.txt has lines only at the
        start and the end of a run, and this grows between them."""
        self.root()
        _, out = self.a('shell', 'stat -c %%s %s/%s/metrics.txt 2>/dev/null || echo 0' % (FILES, OUT_FOLDER),
                        timeout=60)
        words = out.split()
        return int(words[0]) if words and words[0].isdigit() else 0

    def why_not(self):
        """What the app's files folder holds, for a run that did not finish."""
        self.root()
        _, out = self.a('shell', 'ls', '-la', FILES, FILES + '/' + OUT_FOLDER, timeout=60)
        return out.decode('utf-8', 'replace').strip()[-600:]

    def last_words(self):
        """The device's log on the app's end, for a run that did not finish."""
        _, out = self.a('logcat', '-d', '-v', 'brief', '-t', '300', '*:W', timeout=120)
        lines = out.decode('utf-8', 'replace').splitlines()
        return [x for x in lines if IDENTIFIER in x or 'LiveCode' in x or 'FATAL' in x or 'DEBUG' in x][-40:]

    def archive(self):
        """The script's folder as a tar archive's bytes."""
        self.root()
        status, out = self.a('exec-out', 'tar', '-c', '-f', '-', '-C', FILES, OUT_FOLDER, timeout=600)
        if status != 0:
            raise NotARun('the run\'s folder could not be read from the device: %s'
                          % out[-400:].decode('utf-8', 'replace'))
        return out


def finished(text):
    return any(x.startswith('DONE') or x.startswith('ERROR') for x in text.splitlines())


def unpack(data, out):
    """Writes the files of the archive data (the script's folder) into the
    folder out (emptied first). Only a run's files, by their names, flat:
    anything else in the archive ends it as not a run."""
    if os.path.isdir(out):
        shutil.rmtree(out)
    os.makedirs(out)
    try:
        archive = tarfile.open(fileobj=io.BytesIO(data), mode='r:')
    except tarfile.TarError as e:
        raise NotARun('what the device gave for the run\'s folder is not a tar archive: %s' % e)
    total = 0
    with archive:
        for member in archive:
            if member.isdir() and member.name.rstrip('/') in (OUT_FOLDER, './' + OUT_FOLDER):
                continue
            m = MEMBER.match(member.name)
            if not m or not member.isfile():
                raise NotARun('the run\'s folder on the device holds %r, which is not a file of a run'
                              % member.name[:120])
            total += member.size
            if total > MOST_BYTES:
                raise NotARun('the run\'s folder on the device is larger than %d MB' % (MOST_BYTES // 1024 // 1024))
            source = archive.extractfile(member)
            with open(os.path.join(out, m.group(1)), 'wb') as f:
                shutil.copyfileobj(source, f)


def run_package(device, apk, out, timeout=300, clock=time.monotonic, sleep=time.sleep):
    """Installs and runs the package, the run's folder into out. NotARun
    when the script did not finish; the app is uninstalled either way."""
    apk = os.path.abspath(apk)
    if not os.path.isfile(apk):
        raise RuntimeError('no package at %s' % apk)
    device.install(apk)
    try:
        device.start()
        text, size, last = '', 0, clock()
        while True:
            now_text, now_size = device.log_text(), device.progress()
            if now_text != text or now_size != size:
                text, size, last = now_text, now_size, clock()
            if finished(text):
                break
            if clock() - last > timeout:
                words = device.last_words()
                raise NotARun(
                    'the app of %s wrote nothing new for %d seconds and had not finished; its log.txt so far: %r; '
                    'its files: %r; the device\'s log:\n%s' % (
                        os.path.basename(apk), timeout, text[-600:], device.why_not(), '\n'.join(words)))
            sleep(2)
        # the script quits after DONE: what it wrote is whole by then
        sleep(2)
        device.stop()
        unpack(device.archive(), os.path.abspath(out))
    finally:
        device.uninstall()


def run_and_read(device, apk, out, timeout):
    run_package(device, apk, out, timeout)
    run = drawing_diff.read_run(out)
    for line in run[2]:
        log('  ' + line)
    return run


def adb_path(sdk):
    path = os.path.join(sdk, 'platform-tools', 'adb.exe' if os.name == 'nt' else 'adb')
    if not os.path.isfile(path):
        raise RuntimeError('no adb in %s' % os.path.join(sdk, 'platform-tools'))
    return path


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    sub = ap.add_subparsers(dest='command')
    sub.required = True
    p = sub.add_parser('prepare', help='put what the package is built from into a folder')
    p.add_argument('--work', required=True, help='the folder android_check.py ide --probe tests builds in')
    r = sub.add_parser('run', help='run the cases in one package')
    r.add_argument('--apk', required=True, help='the package (android_check.py ide\'s out/debug.apk)')
    c = sub.add_parser('check', help='run two packages and compare them')
    c.add_argument('--old', required=True, help='the package built with the engine before the change')
    c.add_argument('--new', required=True, help='the package built with the engine after it')
    c.add_argument('--changed', metavar='FILE', help='the cases that were changed on purpose, and why')
    for p in (r, c):
        p.add_argument('--serial', required=True, help='the device (adb devices)')
        p.add_argument('--sdk', required=True, help='the Android SDK, for its adb')
        p.add_argument('--out', required=True, help='the folder for the results')
        p.add_argument('--timeout', type=int, default=300,
                       help='seconds the app may write nothing new (default: %(default)s)')
    args = ap.parse_args(argv)

    try:
        if args.command == 'prepare':
            prepare(args.work)
            return SAME
        device = Device(adb_path(os.path.abspath(args.sdk)), args.serial)
        out = os.path.abspath(args.out)
        if args.command == 'run':
            metrics, pictures = run_and_read(device, args.apk, os.path.join(out, 'run'), args.timeout)[:2]
            log('%d cases, %d measurements, in %s' % (len(pictures), len(metrics), os.path.join(out, 'run')))
            return SAME
        return drawing_diff.check_engines(
            lambda apk, folder: run_and_read(device, apk, folder, args.timeout), args.old, args.new, out,
            'the old Android engine', 'the new Android engine', 'Drawing diff (Android)',
            changed=drawing_diff.read_changed(args.changed) if args.changed else ())
    except (NotARun, RuntimeError) as e:
        log('The drawing diff could not be made: %s' % e)
        if os.environ.get('GITHUB_ACTIONS') == 'true':
            print('::error title=Drawing diff (Android)::%s' % str(e).replace('\n', ' ')[:900])
        return BROKEN


if __name__ == '__main__':
    sys.exit(main())
