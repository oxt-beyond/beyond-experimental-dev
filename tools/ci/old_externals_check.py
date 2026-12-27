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

"""Externals made years ago, used by a new engine, on Windows, Linux and macOS.

  python tools/ci/old_externals_check.py --bin DIR [--old DIR]
      [--cache DIR] [--out DIR] [--timeout SECONDS]

People keep externals as files: a stack from 2015 comes with the .dll, the
.so or the .bundle its author had then, made by the compiler of that day. The
engine loads it, calls it and is called back by it, so what the two agree on
(how a function is called, how a structure is laid out, who frees what) must
stay as it was, whatever compiler makes the engine now. revDB and its database
drivers agree on more, the C++ classes that one makes and the other uses.

This runs tools/ci/old-externals-check.livecodescript in the development
engine (LiveCode-Community) of a build output folder, four times:

  own            the build's own externals and drivers. The checks must
                 hold here first, or they would say nothing about old ones
  old            the old externals with the old drivers
  old drivers    the build's revDB with the old drivers
  old revdb      the old revDB with the build's drivers

The old externals are revXML, revZip, revDB, revSpeech (which Linux never
had) and revDB's SQLite, MySQL, ODBC and PostgreSQL drivers. Without --old
they are downloaded, once (--cache keeps the package), from a release that
is never changed, and held to its SHA-256 (PACKAGES):

  32-bit   those of LiveCode Community 9.6.3, built in 2021, the last ones
           LiveCode released, as OpenXTalk Lite 1.15 ships them
  64-bit   those of the first builds from that source, made with the
           compiler and the libraries of their time: OXT-Beyond 0.0.1's for
           Windows (Visual Studio 2017) and 0.1.0's for Linux (GCC 9) and
           macOS (Xcode 16)

--old DIR takes them from any folder instead: the Externals folder of an
installed LiveCode or OpenXTalk, say, with its "Database Drivers" beside
them or in it. Only what is there is checked, and it must have the engine's
processor.

Each run's lines go to --out, as <run>.txt: every check with the value it
got, and nothing that changes from one run to the next, so that two builds
can be compared by comparing their files. The exit status is 0 when every
check passed, 1 when one failed or the engine did not finish, 2 when the
check could not be made.

Only the Python 3 standard library is used.
"""

import argparse
import collections
import contextlib
import os
import platform
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import time
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(REPO, 'tools', 'oxt'))

import binfmt  # noqa: E402
import fetch_assets  # noqa: E402
import run_engine_tests  # noqa: E402
import xtalk_extensions  # noqa: E402

SCRIPT = os.path.join(HERE, 'old-externals-check.livecodescript')

EXTERNALS = ('revxml', 'revzip', 'revdb', 'revspeech')
DRIVERS = ('dbsqlite', 'dbmysql', 'dbodbc', 'dbpostgresql')

# The systems: their name for people, sys.platform there, the development
# engine in a build output folder, how a library's file name ends, the format
# of both, and the externals that the system has
System = collections.namedtuple('System', 'name platform engine suffix format externals')
WINDOWS = System('Windows', 'win32', 'LiveCode-Community.exe', '.dll', 'pe', EXTERNALS)
LINUX = System('Linux', 'linux', 'LiveCode-Community', '.so', 'elf', ('revxml', 'revzip', 'revdb'))
MACOS = System('macOS', 'darwin', 'LiveCode-Community.app/Contents/MacOS/LiveCode-Community', '.bundle', 'macho',
               EXTERNALS)
SYSTEMS = (WINDOWS, LINUX, MACOS)

# LiveCode 9.6.3's libraries, for each system: a release asset, as
# tools/oxt/fetch_assets.py takes them
LIVECODE = {
    'id': 'old externals of 2021 (32-bit)',
    'url': 'https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/releases/download/'
           'runtimes-1.15/oxt-runtimes-1.15.zip',
    'sha256': '6811d5cc028ea15f7e784ff58c03e4bc8994507f7f56e62fa148a27673cf995a',
    'size': 199237317,
}

# The first ones for the Mac, each for both of its processors
FIRST_MAC = {
    'id': "OXT-Beyond 0.1.0's externals (macOS)",
    'url': 'https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/releases/download/'
           'v0.1.0/OXT-Beyond-0.1.0-mac-universal-binaries.tar.xz',
    'sha256': '16546f80e2189af0798a6ed1110ae2a048b02c6bb0ad452badf2d1ce37ce0e9a',
    'size': 77305520,
    'externals': 'Release/',
    'drivers': 'Release/',
}

# Where the old ones come from, for each system and processor, and the
# folders in it. (Linux and Windows had no 64-bit ARM before OXT-Beyond.)
# LiveCode's package has its engine for standalones too, which
# tools/ci/stack_compat.py compares old stacks with.
PACKAGES = {
    (WINDOWS, 'x86'): dict(
        LIVECODE,
        engine='oxt-runtimes-1.15/Runtime/Windows/x86-32/Standalone',
        externals='oxt-runtimes-1.15/Runtime/Windows/x86-32/Externals/',
        drivers='oxt-runtimes-1.15/Runtime/Windows/x86-32/Externals/Database Drivers/'),
    (WINDOWS, 'x86_64'): {
        'id': "OXT-Beyond 0.0.1's externals (64-bit)",
        'url': 'https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/releases/download/'
               'v0.0.1/OXT-Beyond-0.0.1-win-x86_64-binaries.zip',
        'sha256': '35e77dd7cec0535266230746f0711030ef2e67bb8fa48aed601874b1829b9f86',
        'size': 123796982,
        'externals': 'win-x86_64-bin/',
        'drivers': 'win-x86_64-bin/',
    },
    (LINUX, 'x86'): dict(
        LIVECODE,
        engine='oxt-runtimes-1.15/Runtime/Linux/x86-32/Standalone',
        externals='oxt-runtimes-1.15/Runtime/Linux/x86-32/Externals/',
        drivers='oxt-runtimes-1.15/Runtime/Linux/x86-32/Externals/Database Drivers/'),
    (LINUX, 'x86_64'): {
        'id': "OXT-Beyond 0.1.0's externals (64-bit)",
        'url': 'https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/releases/download/'
               'v0.1.0/OXT-Beyond-0.1.0-linux-x86_64-binaries.tar.xz',
        'sha256': '2f636e8248cc087717482698041e4d5a662b3e33d46379a7d5769c066174bc46',
        'size': 104112644,
        'externals': 'linux-x86_64-bin/',
        'drivers': 'linux-x86_64-bin/',
    },
    (MACOS, 'arm64'): FIRST_MAC,
    (MACOS, 'x86_64'): FIRST_MAC,
}

LINE = re.compile(r'^(PASS|FAIL|INFO|SUMMARY)\b ?(.*)$')
SUMMARY = re.compile(r'^passed=(\d+) failed=(\d+)$')


class CheckError(Exception):
    """The check could not be made."""


def log(text=''):
    print(text, flush=True)


# ------------------------------------------------------------ the old files

def files_of(system, name):
    """The files that a library is, the one with its code first: a single one,
    or those of a bundle, a folder that is one library on the Mac."""
    library = name + system.suffix
    if system is not MACOS:
        return [library]
    return [library + '/Contents/' + file for file in ('MacOS/' + name, 'Info.plist', '_CodeSignature/CodeResources')]


def unpack(path, wanted):
    """Writes files of an archive, a .zip or a .tar.xz: wanted has where each
    goes, by its name in the archive."""
    left = dict(wanted)

    def write(name, source):
        target = left.pop(name)
        os.makedirs(os.path.dirname(target), exist_ok=True)
        with source, open(target, 'wb') as f:
            shutil.copyfileobj(source, f)

    if path.endswith('.zip'):
        with zipfile.ZipFile(path) as z:
            for name in set(z.namelist()).intersection(wanted):
                write(name, z.open(name))
    else:
        # (read from its start to the last file that is wanted: only what has
        # been read says what comes next)
        with tarfile.open(path, 'r|xz') as t:
            for member in t:
                if member.name in left and member.isfile():
                    write(member.name, t.extractfile(member))
                if not left:
                    break
    if left:
        raise CheckError('%s has no %s' % (path, ', '.join(sorted(left))))


def download(package, cache):
    try:
        return fetch_assets.fetch(package, cache, log=log)
    except fetch_assets.AssetError as e:
        raise CheckError(str(e))


def fetch(system, arch, out, cache):
    """The old externals and drivers for a system and a processor, in out."""
    package = PACKAGES[system, arch]
    path = download(package, cache)
    unpack(path, {folder + file: os.path.join(out, file)
                  for names, folder in ((system.externals, package['externals']), (DRIVERS, package['drivers']))
                  for name in names for file in files_of(system, name)})
    return out


def fetch_livecode(system, arch, out, cache):
    """LiveCode 9.6.3's engine for a system and a processor, in out: its path.
    It is the one for standalones, which runs a script file as the development
    engine does when it is started with -ui."""
    package = PACKAGES.get((system, arch), {})
    if 'engine' not in package:
        raise CheckError('there is no engine of LiveCode here for %s on %s' % (system.name, arch))
    path = download(package, cache)
    engine = os.path.join(out, system.engine)
    unpack(path, {package['engine']: engine})
    os.chmod(engine, 0o755)
    return engine


def find(folder, names, system):
    """{name: folder} of the libraries of names that are in a folder, or in
    the "Database Drivers" folder that LiveCode keeps the drivers in."""
    found = {}
    for sub in ('', 'Database Drivers', os.path.join('..', 'Database Drivers')):
        base = os.path.normpath(os.path.join(folder, sub))
        for name in names:
            if name not in found and os.path.isfile(os.path.join(base, files_of(system, name)[0])):
                found[name] = base
    return found


def describe(path):
    """What made a library, and when: its linker's version and its date. One
    for Linux has no date, and says its compiler; one for the Mac says from
    which version on it runs instead."""
    data = binfmt.read_file(path)
    kind = binfmt.sniff(data)
    if kind == 'elf':
        return ', '.join(binfmt.parse(path, names=True).made_by) or 'its compiler is not known'
    if kind == 'macho':
        code = binfmt.parse(path)
        made_by = [tool for part in code.slices for tool in part.made_by] or ['its linker is not known']
        return '%s, for macOS %s' % (made_by[0], binfmt.version_text(code.floors.get('macOS')) or '(not known)')
    info = xtalk_extensions.pe_info(data, path)
    made = time.strftime('%Y-%m-%d', time.gmtime(info.timestamp))
    return 'linker %d.%d, %s' % (info.linker[0], info.linker[1], made)


def gather(folder, names, out, system, arch, label):
    """Copies the files of names that a folder has into out, a folder with
    nothing else in it, and returns the names. A stray library beside them
    cannot then stand in for one that is missing."""
    found = find(folder, names, system)
    os.makedirs(out, exist_ok=True)
    for name in names:
        if name not in found:
            continue
        code = os.path.join(found[name], files_of(system, name)[0])
        kind, has = binfmt.arch_of(code)
        if kind != system.format or arch not in has:
            raise CheckError('%s is for %s; the engine is %s'
                             % (code, ', '.join(has) or 'no processor', arch))
        copy = shutil.copytree if system is MACOS else shutil.copyfile
        copy(os.path.join(found[name], name + system.suffix), os.path.join(out, name + system.suffix))
        log('  %-14s %s  %s' % (name, label, describe(code)))
    return [n for n in names if n in found]


# ---------------------------------------------------------------- one run

def lc_path(path):
    return os.path.abspath(path).replace('\\', '/')


def environment(run, work, suffix):
    """What the script reads from its environment, for one run."""
    env = dict(os.environ)
    env.update({
        'OXT_EXTERNALS': ','.join(run['externals']),
        'OXT_EXTERNALS_DIR': lc_path(run['externals_dir']),
        'OXT_DRIVERS': ','.join(run['drivers']),
        'OXT_DRIVERS_DIR': lc_path(run['drivers_dir']),
        'OXT_EXTERNAL_SUFFIX': suffix,
        'OXT_WORK_DIR': lc_path(work),
    })
    return env


def run_engine(engine, env, timeout):
    """(exit status or None, output) of the script in the engine."""
    try:
        p = subprocess.run([engine, '-ui', lc_path(SCRIPT)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                           stdin=subprocess.DEVNULL, env=env, timeout=timeout)
    except subprocess.TimeoutExpired as e:
        return None, (e.stdout or b'').decode('utf-8', 'replace')
    return p.returncode, p.stdout.decode('utf-8', 'replace')


def read_output(output):
    """The script's lines, as (kind, text); what is not one of its lines
    (a library's own message) has the kind ''."""
    lines = []
    for line in output.replace('\r\n', '\n').splitlines():
        m = LINE.match(line)
        lines.append((m.group(1), m.group(2)) if m else ('', line))
    return lines


def judge(status, lines):
    """What is wrong with a run, as lines of text; none when it is right."""
    wrong = ['FAIL ' + text for kind, text in lines if kind == 'FAIL']
    passed = sum(1 for kind, _ in lines if kind == 'PASS')
    summary = [SUMMARY.match(text) for kind, text in lines if kind == 'SUMMARY']
    if status is None or run_engine_tests.crashed(status) or not summary or not summary[-1]:
        last = [text for kind, text in lines if kind in ('PASS', 'FAIL')][-1:]
        wrong.append('the engine %s before the end; the last check was: %s'
                     % (run_engine_tests.describe_status(status), last[0] if last else '(none)'))
    elif (int(summary[-1].group(1)), int(summary[-1].group(2))) != (passed, len(wrong)) or status != len(wrong):
        wrong.append('the summary (%s, exit status %d) is not what the lines say' % (summary[-1].group(0), status))
    elif not passed:
        wrong.append('no check was made')
    return wrong


# -------------------------------------------------------------------- main

def plan(own, old):
    """The runs: own and old are {'externals': [...], 'externals_dir': ...,
    'drivers': [...], 'drivers_dir': ...}. One whose files are missing is
    left out."""
    runs = [dict(own, name='own', title="this build's externals and drivers"),
            dict(old, name='old', title='the old externals and drivers')]
    if old['drivers'] and 'revdb' in own['externals']:
        runs.append({'name': 'old drivers', 'title': "this build's revDB with the old drivers",
                     'externals': ['revdb'], 'externals_dir': own['externals_dir'],
                     'drivers': old['drivers'], 'drivers_dir': old['drivers_dir']})
    if 'revdb' in old['externals'] and own['drivers']:
        runs.append({'name': 'old revdb', 'title': "the old revDB with this build's drivers",
                     'externals': ['revdb'], 'externals_dir': old['externals_dir'],
                     'drivers': own['drivers'], 'drivers_dir': own['drivers_dir']})
    return runs


def write_summary(title, results):
    """The runs as a table in the job's summary, in GitHub Actions."""
    path = os.environ.get('GITHUB_STEP_SUMMARY')
    if not path:
        return
    lines = ['### ' + title, '', '| Externals | Checks | |', '| --- | ---: | --- |']
    for run, passed, wrong in results:
        lines.append('| %s | %d | %s |' % (run['title'], passed, 'all pass' if not wrong else
                                          '**%d wrong**: %s' % (len(wrong), wrong[0].replace('|', '\\|'))))
    with open(path, 'a', encoding='utf-8') as f:
        f.write('\n'.join(lines) + '\n\n')


def system_of(bin_dir):
    """The system that a build output folder is for."""
    for system in SYSTEMS:
        path = os.path.join(bin_dir, system.engine)
        if os.path.isfile(path) and binfmt.arch_of(path)[0] == system.format:
            return system
    raise CheckError('no development engine (LiveCode-Community) in %s' % bin_dir)


def processor_of(engine):
    """The processor that an engine runs on here. One for the Mac can be for
    two."""
    archs = binfmt.arch_of(engine)[1]
    return platform.machine() if platform.machine() in archs else archs[0]


@contextlib.contextmanager
def temporary_folder():
    """A folder that is gone afterwards, or what Windows lets go of it.
    (tempfile.TemporaryDirectory can do that since Python 3.10; the Linux
    builds have 3.8 and 3.9.)"""
    folder = tempfile.mkdtemp(prefix='oxt-old-externals-')
    try:
        yield folder
    finally:
        shutil.rmtree(folder, ignore_errors=True)


def check(bin_dir, old_dir, cache, out, timeout):
    system = system_of(bin_dir)
    engine = os.path.join(bin_dir, system.engine)
    arch = processor_of(engine)
    if not old_dir and (system, arch) not in PACKAGES:
        raise CheckError('%s is for %s, and this knows no old externals for that' % (engine, arch))
    os.makedirs(out, exist_ok=True)
    results = []
    with temporary_folder() as temp:
        if not old_dir:
            old_dir = fetch(system, arch, os.path.join(temp, 'fetched'), cache or os.path.join(temp, 'cache'))
        folders = {}
        log('The externals and the drivers (%s):' % arch)
        for label, source in (('new', bin_dir), ('old', old_dir)):
            folders[label] = {}
            for kind, names in (('externals', system.externals), ('drivers', DRIVERS)):
                where = os.path.join(temp, label, kind)
                folders[label][kind] = gather(source, names, where, system, arch, label)
                folders[label][kind + '_dir'] = where
        if not folders['old']['externals']:
            raise CheckError('none of %s in %s' % (', '.join(system.externals), old_dir))
        for run in plan(folders['new'], folders['old']):
            work = os.path.join(temp, 'work ' + run['name'])
            os.makedirs(work)
            log()
            log('== %s' % run['title'])
            status, output = run_engine(engine, environment(run, work, system.suffix), timeout)
            lines = read_output(output)
            wrong = judge(status, lines)
            passed = sum(1 for kind, _ in lines if kind == 'PASS')
            with open(os.path.join(out, run['name'] + '.txt'), 'w', encoding='utf-8', newline='\n') as f:
                f.writelines('%s %s\n' % line for line in lines if line[0] in ('PASS', 'FAIL', 'SUMMARY'))
            for kind, text in lines:
                if kind != 'PASS':
                    log('  %s %s' % (kind, text) if kind else '  | ' + text)
            for line in wrong:
                if not line.startswith('FAIL '):
                    log('  ' + line)
            log('  %d checks passed%s' % (passed, ', %d wrong' % len(wrong) if wrong else ''))
            results.append((run, passed, wrong))
    write_summary('Old externals in this build (%s)' % arch, results)
    return 1 if any(wrong for _, _, wrong in results) else 0


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--bin', required=True, help='the build output folder with the engine')
    ap.add_argument('--old', help='a folder with old externals, instead of the ones that are downloaded')
    ap.add_argument('--cache', help='keep the downloaded package here')
    ap.add_argument('--out', default='old-externals', help='where the lines of each run go')
    ap.add_argument('--timeout', type=int, default=300, help='seconds for each run')
    args = ap.parse_args(argv)
    try:
        system = system_of(args.bin)
        if sys.platform != system.platform:
            log('the engine and the externals in %s are for %s: run this there' % (args.bin, system.name))
            return 2
        return check(args.bin, args.old, args.cache, args.out, args.timeout)
    except (CheckError, xtalk_extensions.XtalkError) as e:
        log('error: %s' % e)
        return 2


if __name__ == '__main__':
    sys.exit(main())
