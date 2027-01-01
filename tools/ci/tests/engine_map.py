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
"""A map of the engine: every source file of engine/src, the part of the
engine it belongs to, the platforms and products that compile it, what it
includes, and the global variables it uses.

  python3 tools/ci/tests/engine_map.py report [--json FILE] [--out FILE]
  python3 tools/ci/tests/engine_map.py check
  python3 tools/ci/tests/engine_map.py update

It is phase 0 of docs/development/engine-modernization-plan.md: know what is
there, and stop the tangle from growing while it is taken apart. It changes
nothing in the engine, and needs only Python, Git and Perl, on Linux or a
Mac: the gyp files of three of the platforms run Unix shell commands
("<!(echo ${CXX_STD:-c++17})"), which Windows' own shell has not.

report    the map, as Markdown (and, with --json, all of it as JSON).
check     fails on what makes the engine harder to take apart, if it is not
          in engine-map-baseline.json already:
            unbuilt         a file of engine/src that no platform compiles
                            and nothing that is compiled includes
            missing         a file the gyp lists name that is not there
            platform        a file every platform shares that includes one
                            platform's own header
            cycles          a header that includes itself through others
            language        a file of the script language that includes one of
                            the rest of the engine
            globals         a variable declared in globals.h
          Something in the baseline that is gone is good news: it is named,
          and does not fail.
update    writes the baseline again. A new entry there is a decision, so say
          why in the pull request.

What each platform compiles comes from gyp itself (engine_map_gyp.py), so the
conditions and file name rules of the gyp files are gyp's to work out, not
guessed here. Products are the engine's targets: kernel is what the IDE,
standalone and installer engines share.

The includes are read from the text, those inside an #if too, and a header is
looked for by name in engine/src and engine/include only.
"""

import argparse
import collections
import contextlib
import json
import os
import re
import subprocess
import sys
import tempfile
try:
    import fcntl
except ImportError:
    fcntl = None  # Windows, where nothing here runs gyp

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
BASELINE = os.path.join(HERE, 'engine-map-baseline.json')

# One of each kind: the processor changes no engine source list
# (and both builds of the Linux engine: BUILDING.md, "The GTK 3 build")
PLATFORMS = collections.OrderedDict((
    ('windows', 'win-x86_64'), ('mac', 'mac'), ('linux', 'linux-x86_64'),
    ('linux-gtk3', 'linux-x86_64-gtk3'), ('android', 'android-arm64'),
    ('web', 'emscripten')))
UNIX = os.name == 'posix'
CODE = ('.cpp', '.c', '.mm', '.m', '.h')

# A platform's own files, by the names the engine gives them
PLATFORM_FILES = (
    ('windows', re.compile(r'^(w32|dskw32|sysw32|srvwindows|syswin|windows-theme'
                           r'|mode_(?:development|installer|standalone)_w32|deploy_windows|.*-win32\.)')),
    ('mac', re.compile(r'^(osx|mac-|dskmac|macicon|sysosx|syscf'
                       r'|mode_installer_osx|coretext|cgimageutil'
                       r'|tilecachecg|.*-mac\.)')),
    ('linux', re.compile(r'^(lnx|dsklnx|syslnx|linux-theme|mode_installer_lnx'
                         r'|.*-x11\.)')),
    ('android', re.compile(r'^(mblandroid|android|.*-android\.)')),
    ('ios', re.compile(r'^(mbliphone|native-layer-ios)')),
    ('web', re.compile(r'^(em-|module-emscripten)')),
)
# and the systems' headers, by where they are found
SYSTEM_HEADERS = (
    ('windows', re.compile(r'^(windows|winsock2?|ws2tcpip|shlobj|shellapi|'
                           r'windowsx|commdlg|objbase|ole2|oleauto)\.h$', re.I)),
    ('mac', re.compile(r'^(Cocoa|Carbon|AppKit|Foundation|CoreFoundation|'
                       r'ApplicationServices|IOKit|QuickTime|AVFoundation)/')),
    ('linux', re.compile(r'^(gtk|gdk|glib|X11|pango)/|^(gtk|glib)\.h$')),
    ('android', re.compile(r'^(android/|jni\.h$)')),
    ('web', re.compile(r'^emscripten(/|\.h$)')),
)

# The script language: what makes a result of the text of a script
# (docs/development/script-pipeline.md). exec.h only includes the headers of
# all commands and functions, so it is not one of them. What the language asks
# the rest of the engine has a header here, and the file that answers is not
# here. The last line has the headers that are only that; language-host.cpp,
# debug.cpp, exec-pasteboard.cpp and currentscreen.cpp answer for the others
LANGUAGE = re.compile(
    r'^(actions|scriptpt|lextable|hndlrlst|handler|statemnt|keywords'
    r'|syntaxfactory|express|operator|operatorchain|literal'
    r'|variable|param|oxterror|callstack|engine-settings|clipboard-keys'
    r'|scriptresult|scriptcontexts|scriptflow|scriptdebugger|scriptobject'
    r'|executionerrors|parseerrors|nomemory'
    r'|randomnumbers|regex|patternmatcher|date|dateformat|calendardays'
    r'|colornames|rgb|valuefuncs|funcsm|urlresult'
    r'|numbertext|nativechars|filepath|hooks|foundation-legacy'
    r'|exec-(value|types|context|traits|keywords|logic|math'
    r'|strings|strings-chunk|array|filters|datetime))\.(cpp|h)$|^exec\.cpp$'
    r'|^(newobj|scriptcalls)\.h$')
# and what every part of the engine may include
SHARED = re.compile(r'^(prefix|globdefs|filedefs|objdefs|parsedef|typedefs'
                    r'|sysdefs|util|oxtutility|osspec|oxtio|oxtstring|oxtsemaphore'
                    r'|diagnostics|securemode|objecthandle|engine-stop'
                    r'|urlencoding)\.h$')

INCLUDE = re.compile(r'^[ \t]*#[ \t]*(?:include|import)[ \t]*[<"]([^>"]+)[>"]',
                     re.M)
COMMENT = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"'
                     r"|'(?:\\.|[^'\\\n])*'", re.S)
EXTERN = re.compile(r'^extern\s+(?!"C)([^;()]*?)\b(\w+)\s*((?:\[[^\]]*\])*)\s*;',
                    re.M)
WORD = re.compile(r'[A-Za-z_]\w*')


def read(path):
    with open(path, 'rb') as f:
        return f.read().decode('utf-8', 'replace').replace('\r\n', '\n')


def without_comments(text, strings=False):
    """The text with its comments blanked, and its strings too if asked."""
    def blank(match):
        piece = match.group(0)
        if piece[0] in '"\'' and not strings:
            return piece
        return re.sub(r'[^\n]', ' ', piece)
    return COMMENT.sub(blank, text)


def platform_of(name, system=True):
    base = os.path.basename(name)
    for platform, pattern in PLATFORM_FILES:
        if pattern.match(base):
            return platform
    if system:
        for platform, pattern in SYSTEM_HEADERS:
            if pattern.match(name):
                return platform
    return None


def groups(gypi_text):
    """{file: group} from the "# Group" comments of engine-sources.gypi. A
    list without them gives its files the list's own name."""
    found, group = {}, ''
    for line in gypi_text.splitlines():
        title = re.search(r'#\s*Group\s+"([^"]+)"', line)
        variable = re.match(r"\s*'(engine_\w+)'\s*:", line)
        if title:
            group = title.group(1)
        elif variable:
            group = variable.group(1)
            for piece in ('engine_', '_source_files', '_files'):
                group = group.replace(piece, '')
            group = group.replace('_', ' ')
        else:
            for name in re.findall(r"'((?:src|include|test)/[^'<>]+)'",
                                   line.split('#')[0]):
                found.setdefault(name, group)
    return found


_alone = 0


@contextlib.contextmanager
def alone():
    """The checkout to oneself. gyp writes a file of the repository when it
    runs for Windows, and compiled() puts it back; but the tests run several
    at a time (run_ci_tests.py), and one would take the file as another left
    it for the repository's. So whoever runs gyp there, or looks whether the
    checkout is as it was, waits here until the other is done."""
    global _alone
    lock = None
    if not _alone:
        lock = os.open(__file__, os.O_RDONLY)
        fcntl.flock(lock, fcntl.LOCK_EX)
    _alone += 1
    try:
        yield
    finally:
        _alone -= 1
        if lock is not None:
            os.close(lock)


def compiled(root=REPO, platforms=None, generator='engine_map_gyp.py'):
    """{platform: {target: [source, ...]}}, as gyp works it out (or what
    another generator of this folder writes, for each platform)."""
    if not UNIX:
        raise RuntimeError('the map of the engine needs Linux or macOS: gyp '
                           'runs Unix shell commands for some platforms')
    with alone():
        return _compiled(root, platforms or PLATFORMS, generator)


def _compiled(root, platforms, generator):
    sys.path.insert(0, os.path.join(root, 'tools', 'ci'))
    try:
        import gyp_compare
    finally:
        sys.path.pop(0)
    result = {}
    kept = dict((name, gyp_compare.read_bytes(os.path.join(root, name)))
                for name in gyp_compare.TREE_OUTPUTS)
    try:
        with tempfile.TemporaryDirectory() as work:
            for name in platforms:
                out = os.path.join(work, name + '.json')
                env = gyp_compare.platform_env(PLATFORMS[name], 0)
                env['OXT_ENGINE_MAP_OUT'] = out
                env['OXT_ENGINE_MAP_TOOLSETS'] = \
                    'one' if name in ('windows', 'mac') else 'many'
                env['PYTHONDONTWRITEBYTECODE'] = '1'
                # config.py wants a JDK for some platforms; no source list
                # depends on it, and a machine without one can make the map
                env.setdefault('JAVA_SDK', '/opt/java')
                # (a relative path: gyp splits a format's name at a "-", which
                # the folder of the clone may have)
                done = subprocess.run(
                    [sys.executable, 'config.py',
                     '--platform', PLATFORMS[name],
                     '--generator-output', os.path.join(work, name),
                     '--format', 'tools/ci/tests/' + generator],
                    cwd=root, env=env, stdout=subprocess.PIPE,
                    stderr=subprocess.STDOUT)
                if done.returncode or not os.path.exists(out):
                    raise RuntimeError('config.py failed for %s:\n%s' % (
                        name, done.stdout.decode('utf-8', 'replace')[-4000:]))
                with open(out) as f:
                    result[name] = json.load(f)
    finally:
        for name, data in kept.items():
            gyp_compare.restore(os.path.join(root, name), data)
    return result


def cycles(edges):
    """The strongly connected components of more than one file, or of one that
    includes itself (Tarjan's, without recursion)."""
    index, low, on, stack, found = {}, {}, set(), [], []
    for start in sorted(edges):
        if start in index:
            continue
        work = [(start, iter(sorted(edges[start])))]
        index[start] = low[start] = len(index)
        stack.append(start)
        on.add(start)
        while work:
            node, rest = work[-1]
            for other in rest:
                if other not in edges:
                    continue
                if other not in index:
                    index[other] = low[other] = len(index)
                    stack.append(other)
                    on.add(other)
                    work.append((other, iter(sorted(edges[other]))))
                    break
                if other in on:
                    low[node] = min(low[node], index[other])
            else:
                work.pop()
                if work:
                    low[work[-1][0]] = min(low[work[-1][0]], low[node])
                if low[node] == index[node]:
                    part = []
                    while True:
                        other = stack.pop()
                        on.discard(other)
                        part.append(other)
                        if other == node:
                            break
                    if len(part) > 1 or node in edges[node]:
                        found.append(sorted(part))
    return sorted(found)


def make(root=REPO, built=None):
    """The whole map, as plain data."""
    engine = os.path.join(root, 'engine')
    if built is None:
        built = compiled(root)
    listed = groups(read(os.path.join(engine, 'engine-sources.gypi')))
    files = {}
    for folder in ('src', 'include'):
        for name in sorted(os.listdir(os.path.join(engine, folder))):
            if name.endswith(CODE):
                files[folder + '/' + name] = {}

    used = collections.defaultdict(lambda: collections.defaultdict(set))
    missing = set()
    for platform, targets in built.items():
        for target, spec in targets.items():
            for source in spec['sources']:
                source = os.path.normpath(source).replace(os.sep, '/')
                if not source.startswith(('src/', 'include/', 'test/')):
                    continue
                if not os.path.exists(os.path.join(engine, source)):
                    missing.add(source)
                used[source][platform].add(target)

    texts = dict((name, without_comments(read(os.path.join(engine, name))))
                 for name in files)
    declared = collections.OrderedDict()
    for match in EXTERN.finditer(without_comments(
            read(os.path.join(engine, 'src', 'globals.h')))):
        kind = ' '.join((match.group(1) + match.group(3)).split())
        declared[match.group(2)] = {'type': kind, 'files': []}

    for name, entry in files.items():
        includes = sorted(set(INCLUDE.findall(texts[name])))
        own = []
        for include in includes:
            for folder in ('src/', 'include/'):
                if folder + include in files:
                    own.append(folder + include)
                    break
        entry['group'] = listed.get(name, '')
        entry['platforms'] = dict((p, sorted(t))
                                  for p, t in sorted(used[name].items()))
        entry['lines'] = texts[name].count('\n')
        entry['includes'] = own
        entry['system'] = [i for i in includes
                           if not any(f + i in files
                                      for f in ('src/', 'include/'))]
        words = set(WORD.findall(without_comments(texts[name], True)))
        for variable in words & set(declared):
            if name not in ('src/globals.h', 'src/globals.cpp'):
                declared[variable]['files'].append(name)

    # what a build reaches: the sources it compiles and all they include
    reached = set(n for n in files if n.endswith(CODE[:-1])
                  and files[n]['platforms'])
    todo = list(reached)
    while todo:
        for other in files[todo.pop()]['includes']:
            if other not in reached:
                reached.add(other)
                todo.append(other)

    platform = []
    for name, entry in files.items():
        if platform_of(name) or name not in reached:
            continue
        for include in entry['includes'] + entry['system']:
            owner = platform_of(include)
            if owner:
                platform.append('%s: %s' % (name, os.path.basename(include)
                                if include in files else include))
    language = ['%s: %s' % (name, os.path.basename(include))
                for name, entry in files.items()
                if LANGUAGE.match(os.path.basename(name))
                for include in entry['includes']
                if not LANGUAGE.match(os.path.basename(include))
                and not SHARED.match(os.path.basename(include))]
    headers = dict((n, e['includes']) for n, e in files.items()
                   if n.endswith('.h'))
    for variable in declared.values():
        variable['files'].sort()
    return {
        'files': files, 'globals': declared,
        'missing': sorted(missing),
        'unbuilt': sorted(set(files) - reached),
        'platform': sorted(platform),
        'language': sorted(language),
        'cycles': cycles(headers),
    }


def ratchet(engine_map):
    """The parts of the map that must not grow."""
    return {
        'missing': engine_map['missing'],
        'unbuilt': engine_map['unbuilt'],
        'platform': engine_map['platform'],
        'language': engine_map['language'],
        # by header, so that a cycle that shrinks or splits is no new one
        'cycles': sorted(set(n for c in engine_map['cycles'] for n in c)),
        'globals': sorted(engine_map['globals']),
    }


WHY = {
    'missing': 'is listed in the gyp files but is not in engine/',
    'unbuilt': 'is compiled and included by nothing: list it in '
               'engine/engine-sources.gypi, or remove it',
    'platform': "a file every platform shares includes one platform's own "
                'header: put the difference behind a function of that '
                "platform's file instead",
    'language': 'the script language does without this part of the engine: ask '
                'for what it needs through a function of that part, declared '
                'in a header of its own',
    'cycles': 'this header now includes itself through others: declare what '
              'it needs (class X;) instead of including it',
    'globals': 'a new variable in globals.h: give it to the class or file '
               'that owns it instead',
}


def compare(now, baseline):
    """(what is new, what is gone), as lines."""
    new, gone = [], []
    for part in sorted(WHY):
        before = set(baseline.get(part, []))
        for item in sorted(set(now[part]) - before):
            new.append('%s: %s\n    %s' % (part, item, WHY[part]))
        for item in sorted(before - set(now[part])):
            gone.append('%s: %s' % (part, item))
    return new, gone


def markdown(engine_map):
    files, declared = engine_map['files'], engine_map['globals']
    out = ['# Engine map', '']
    table = collections.OrderedDict()
    for name, entry in files.items():
        row = table.setdefault(entry['group'] or '(not listed)',
                               [0, 0, collections.Counter()])
        row[0] += 1
        row[1] += entry['lines']
        row[2].update(entry['platforms'].keys())
    out += ['%d files, %d lines, %d variables in globals.h, %d headers in '
            'include cycles.' % (
                len(files), sum(e['lines'] for e in files.values()),
                len(declared), sum(len(c) for c in engine_map['cycles'])),
            '', '## Parts', '',
            '| Part | Files | Lines | ' + ' | '.join(PLATFORMS) + ' |',
            '| --- | ---: | ---: |' + ' ---: |' * len(PLATFORMS)]
    for group, (count, lines, on) in sorted(table.items(),
                                            key=lambda r: -r[1][1]):
        out.append('| %s | %d | %d | %s |' % (
            group, count, lines, ' | '.join(str(on[p]) for p in PLATFORMS)))

    def listing(title, note, items):
        out.extend(['', '## ' + title, '', note, ''])
        out.extend('- ' + item for item in items)
        if not items:
            out.append('None.')

    fan = sorted(declared.items(), key=lambda v: (len(v[1]['files']), v[0]))
    listing('Variables nothing else uses',
            'In globals.h, and named in no other file of the engine\'s own '
            'folders. globals.h and globals.cpp are not counted, so look at '
            'what they do with one before removing it.',
            ['`%s`' % n for n, v in fan if not v['files']])
    listing('Variables one file uses', 'They could move into that file.',
            ['`%s` (%s)' % (n, v['files'][0]) for n, v in fan
             if len(v['files']) == 1])
    listing('Variables the most files use', 'The hardest to move.',
            ['`%s`: %d files' % (n, len(v['files'])) for n, v in fan[:-26:-1]])
    listing('Shared files that include a platform\'s header', '',
            ['`%s`' % i for i in engine_map['platform']])
    listing('What the script language includes of the rest of the engine',
            'A file on the left is part of the language '
            '(docs/development/script-pipeline.md). The list can only become '
            'shorter.', ['`%s`' % i for i in engine_map['language']])
    listing('Include cycles', '', ['%d headers: %s' % (len(c), ', '.join(c))
                                   for c in engine_map['cycles']])
    listing('Files no build uses', '',
            ['`%s`' % i for i in engine_map['unbuilt']])
    listing('Listed but not there', '',
            ['`%s`' % i for i in engine_map['missing']])
    return '\n'.join(out) + '\n'


def load_baseline():
    with open(BASELINE) as f:
        return json.load(f)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    sub = parser.add_subparsers(dest='command')
    sub.required = True
    report = sub.add_parser('report')
    report.add_argument('--json')
    report.add_argument('--out')
    sub.add_parser('check')
    sub.add_parser('update')
    args = parser.parse_args(argv)
    engine_map = make()
    if args.command == 'report':
        if args.json:
            with open(args.json, 'w') as f:
                json.dump(engine_map, f, indent=1)
        if args.out:
            with open(args.out, 'w') as f:
                f.write(markdown(engine_map))
        else:
            sys.stdout.write(markdown(engine_map))
        return 0
    now = ratchet(engine_map)
    if args.command == 'update':
        with open(BASELINE, 'w') as f:
            json.dump(now, f, indent=1, sort_keys=True)
            f.write('\n')
        return 0
    new, gone = compare(now, load_baseline())
    for line in gone:
        print('gone, and may leave the baseline (update): ' + line)
    for line in new:
        print('NEW ' + line)
    return 1 if new else 0


if __name__ == '__main__':
    sys.exit(main())
