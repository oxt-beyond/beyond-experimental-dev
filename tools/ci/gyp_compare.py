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

"""Generate every platform's build projects with gyp, and compare two sets.

gyp writes the makefiles, Xcode projects and Visual Studio projects that
every build compiles from, so a change to gyp itself, or to the Python
that runs it, can change any build without touching a source file. This
tool makes that visible: it runs config.py for each platform on this one
Linux machine (gyp's generators are plain Python, so the Xcode and Visual
Studio projects come out here exactly as on a Mac or Windows) and then
compares two runs file by file.

    gyp_compare.py generate --python PYTHON --out DIR [--platform P ...]
                            [--hash-seed N] [--skip-unknown]
    gyp_compare.py diff OLD NEW [--exact] [--report FILE]

generate  runs `PYTHON config.py --platform P` from the root of the tree
          for each platform (all of them by default), each into the same
          relative folder so that no path in the output differs between
          runs, and moves the result to DIR/P. The Android toolchain paths
          are made up, and the folders of GTK 3's headers left out: gyp only
          writes them into the makefiles.
          --hash-seed sets PYTHONHASHSEED, so that two runs under Python 3
          with different seeds show whether anything depends on the order
          of a set or a dict (Python 2 had no hash randomisation).
          --skip-unknown, for the old side, leaves out a platform that this
          config.py does not know, which is one that the change adds.

diff      compares OLD and NEW. A platform that OLD left out as unknown is
          named and not compared. A file that differs only in the order of
          its lines, or of the words on a line, is listed as order-only;
          any other difference, or a file in only one set, fails. A line
          continued with a backslash is one line here (a make list
          written one word to a line), and a semicolon is a word of its
          own (`mkdir -p a b;` and `mkdir -p b a;` are the same words),
          so the two kinds of order can mix in one file. With
          --exact an order-only difference fails too (for two Python 3
          runs, which must agree byte for byte).
"""

import argparse
import difflib
import os
import re
import shutil
import subprocess
import sys

PLATFORMS = (
    'linux-x86_64', 'linux-x86', 'linux-arm64', 'linux-armv7',
    'linux-x86_64-gtk3',
    'android-arm64', 'android-armv7', 'android-x86', 'android-x86_64',
    'mac', 'win-x86_64', 'win-x86', 'emscripten',
)

# Inside the tree, so that every path gyp writes is relative to it and the
# same in every run; the one name for every platform keeps the paths the
# same between platforms too, which keeps the diffs short.
WORK = 'build-gyp-compare'

# What config.py says of a platform that it does not know
UNKNOWN = "Unrecognised platform: '{}'"

# Files that gyp writes into the tree rather than into its output folder.
TREE_OUTPUTS = ('debug_syms_inputs.txt',)

ANDROID_ARCH = {
    'arm64': 'aarch64-linux-android-',
    'armv7': 'arm-linux-androideabi-',
    'x86': 'i686-linux-android-',
    'x86_64': 'x86_64-linux-android-',
}


def read_bytes(path):
    try:
        with open(path, 'rb') as f:
            return f.read()
    except IOError:
        return None


def restore(path, data):
    if data is None:
        if os.path.exists(path):
            os.remove(path)
    else:
        with open(path, 'wb') as f:
            f.write(data)


def platform_env(platform, seed):
    env = dict(os.environ)
    if seed is not None:
        env['PYTHONHASHSEED'] = str(seed)
    if platform.startswith('android-'):
        arch = platform.split('-', 1)[1]
        env.update({
            'ANDROID_NDK': '/opt/android-ndk',
            'ANDROID_SDK': '/opt/android-sdk',
            'ANDROID_BUILD_TOOLS': '/opt/android-sdk/build-tools/34.0.0',
            'ANDROID_TOOLCHAIN': '/opt/android-ndk/bin/' + ANDROID_ARCH[arch],
            'ANDROID_LIB_PATH': '/opt/android-ndk/lib',
        })
    if platform.endswith('-gtk3'):
        # Where GTK 3's headers are is the machine's own, and it may have
        # none: "true" names no folder and does not fail
        env['PKG_CONFIG'] = 'true'
    # Whatever the machine has set must not reach config.py: the two runs
    # being compared may come from different shells.
    for name in ('GYP_DEFINES', 'GYP_GENERATORS', 'GYP_GENERATOR_FLAGS',
                 'GYP_GENERATOR_OUTPUT', 'GYP_CROSSCOMPILE'):
        env.pop(name, None)
    return env


def generate(args):
    root = os.getcwd()
    if not os.path.isfile(os.path.join(root, 'config.py')):
        sys.exit('gyp_compare.py: run it from the root of the tree')
    out = os.path.abspath(args.out)
    os.makedirs(out, exist_ok=True)
    failed = []
    saved = dict((rel, read_bytes(os.path.join(root, rel)))
                 for rel in TREE_OUTPUTS)
    for platform in args.platform or PLATFORMS:
        work = os.path.join(root, WORK)
        shutil.rmtree(work, ignore_errors=True)
        cmd = [args.python, 'config.py', '--platform', platform,
               '--generator-output', WORK]
        print('== ' + platform + ': ' + ' '.join(cmd), flush=True)
        log_path = os.path.join(out, platform + '.log')
        with open(log_path, 'w') as log:
            code = subprocess.call(cmd, cwd=root, stdout=log,
                                   stderr=subprocess.STDOUT,
                                   env=platform_env(platform, args.hash_seed))
        if code != 0:
            with open(log_path) as log:
                said = log.read()
            if args.skip_unknown and UNKNOWN.format(platform) in said:
                os.remove(log_path)
                print('== ' + platform + ': left out, this config.py does not '
                      'know it')
                continue
            failed.append(platform)
            sys.stdout.write(said[-4000:])
            print('== ' + platform + ': config.py exited with ' + str(code))
            continue
        dest = os.path.join(out, platform)
        shutil.rmtree(dest, ignore_errors=True)
        shutil.move(work, dest)
        # gyp writes this one into the tree itself (config/debug_syms.gypi,
        # Windows only); keep what it wrote and put the tree back.
        for rel in TREE_OUTPUTS:
            path = os.path.join(root, rel)
            now = read_bytes(path)
            if now != saved[rel]:
                os.makedirs(os.path.join(dest, '_tree'), exist_ok=True)
                with open(os.path.join(dest, '_tree', rel), 'wb') as f:
                    f.write(now)
                restore(path, saved[rel])
        count = sum(len(files) for _, _, files in os.walk(dest))
        print('== ' + platform + ': ' + str(count) + ' files')
    if failed:
        sys.exit('gyp_compare.py: config.py failed for ' + ', '.join(failed))


def files_under(top):
    found = set()
    for dirpath, _, files in os.walk(top):
        for name in files:
            found.add(os.path.relpath(os.path.join(dirpath, name), top))
    return found


def read_lines(path):
    with open(path, 'rb') as f:
        return f.read().decode('utf-8', 'replace').splitlines()


def logical_lines(lines):
    """Lines with their backslash continuations joined: gyp's make
    generator writes a long list one word to a line, so a word that moves
    in the list moves between lines."""
    joined, pending = [], ''
    for line in lines:
        if line.endswith('\\'):
            pending += line[:-1] + ' '
            continue
        joined.append(pending + line)
        pending = ''
    if pending:
        joined.append(pending)
    return joined


WORD = re.compile(r'[^\s;]+|;')


def words(line):
    return sorted(WORD.findall(line))


def classify(old_lines, new_lines):
    if sorted(old_lines) == sorted(new_lines):
        return 'line order'
    old_logical, new_logical = logical_lines(old_lines), logical_lines(new_lines)
    if len(old_logical) == len(new_logical) and \
       sorted(words(l) for l in old_logical) == \
       sorted(words(l) for l in new_logical):
        return 'word order'
    return None


def diff(args):
    old_top, new_top = args.old, args.new
    old_files, new_files = files_under(old_top), files_under(new_top)
    report = []
    failures = 0
    # A platform that the change adds has nothing to be compared with. The old
    # side then has no log of it either; one that failed there has.
    for platform in () if args.exact else PLATFORMS:
        own = set(rel for rel in new_files
                  if rel.split(os.sep)[0] in (platform, platform + '.log'))
        if own and not any(rel.split(os.sep)[0] in (platform, platform + '.log')
                           for rel in old_files):
            new_files -= own
            report.append('NEW PLATFORM: ' + platform + ' (' + str(len(own)) +
                          ' files, not compared)')
    for rel in sorted(old_files - new_files):
        report.append('ONLY IN OLD: ' + rel)
        failures += 1
    for rel in sorted(new_files - old_files):
        report.append('ONLY IN NEW: ' + rel)
        failures += 1
    same = order_only = 0
    for rel in sorted(old_files & new_files):
        old_path = os.path.join(old_top, rel)
        new_path = os.path.join(new_top, rel)
        with open(old_path, 'rb') as a, open(new_path, 'rb') as b:
            if a.read() == b.read():
                same += 1
                continue
        old_lines, new_lines = read_lines(old_path), read_lines(new_path)
        kind = classify(old_lines, new_lines)
        if kind is not None and not args.exact:
            order_only += 1
            report.append('ORDER ONLY (' + kind + '): ' + rel)
            continue
        failures += 1
        report.append('DIFFERS: ' + rel + (' (' + kind + ')' if kind else ''))
        lines = list(difflib.unified_diff(old_lines, new_lines, 'old/' + rel,
                                          'new/' + rel, n=1, lineterm=''))
        report.extend(l[:400] for l in lines[:80])
        if len(lines) > 80:
            report.append('... ' + str(len(lines) - 80) + ' more diff lines')
    summary = ('{} files: {} identical, {} order-only, {} failing'.format(
        len(old_files | new_files), same, order_only, failures))
    report.append(summary)
    text = '\n'.join(report) + '\n'
    sys.stdout.write(text)
    if args.report:
        with open(args.report, 'w') as f:
            f.write(text)
    sys.exit(1 if failures else 0)


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    sub = parser.add_subparsers(dest='command')
    sub.required = True
    g = sub.add_parser('generate')
    g.add_argument('--python', required=True)
    g.add_argument('--out', required=True)
    g.add_argument('--platform', action='append', choices=PLATFORMS)
    g.add_argument('--hash-seed', type=int)
    g.add_argument('--skip-unknown', action='store_true')
    g.set_defaults(func=generate)
    d = sub.add_parser('diff')
    d.add_argument('old')
    d.add_argument('new')
    d.add_argument('--exact', action='store_true')
    d.add_argument('--report')
    d.set_defaults(func=diff)
    args = parser.parse_args()
    args.func(args)


if __name__ == '__main__':
    main()
