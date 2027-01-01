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
"""tools/ci/compiler_warnings.py: it reads what the compilers print, fails on a
warning that the list does not have, and only ever makes the list shorter. And
the builds run it.

  python3 -m unittest discover -s tools/ci/tests
"""

import contextlib
import io
import json
import os
import re
import subprocess
import sys
import tempfile
import unittest
import unittest.mock

import yaml

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import compiler_warnings  # noqa: E402

FILES = dict((name.lower(), name) for name in (
    'engine/src/chunk.cpp', 'engine/src/w32icon.cpp', 'engine/src/Mixed.cpp', 'libfoundation/include/foundation.h',
    'engine/src/java/Engine.java',
    'libfoundation/test/main.cpp', 'thirdparty/libpng/src/png.c', 'main.cpp'))
GCC = '''\
  CXX(target) out/Release/obj.target/kernel/engine/src/chunk.o
In file included from ../../engine/src/chunk.cpp:19:
../../libfoundation/include/foundation.h: In function 'void f()':
../../libfoundation/include/foundation.h:12:5: warning: unused variable 'x' [-Wunused-variable]
../../engine/src/chunk.cpp:100:9: warning: comparison of 'a' and 'b' [-Wsign-compare]
../../engine/src/chunk.cpp:120:9: warning: comparison of 'c' and 'd' [-Wsign-compare]
../../engine/src/chunk.cpp:120:19: warning: comparison of 'e' and 'f' [-Wsign-compare]
../../engine/src/chunk.cpp:130:2: warning: this statement may fall through [-Wimplicit-fallthrough=]
../../engine/src/chunk.cpp:140:2: error: this is no warning
../../thirdparty/libpng/src/png.c:5:1: warning: unused variable 'y' [-Wunused-variable]
/usr/include/c++/9/vector:5:1: warning: something of the compiler's own [-Wnull-dereference]
out/Release/obj/gen/src/hashedstrings.cpp:5:1: warning: written by the build [-Wunused-variable]
main.cpp:3:1: warning: of nobody knows which folder [-Wunused-variable]
prebuilt/libcef.target.mk:1143: warning: overriding recipe for target 'x'
'''.splitlines()
MSVC = r'''
     3>D:\a\beyond\beyond\engine\src\W32Icon.cpp(276,33): warning C4311: 'type cast': pointer truncation from 'LPWSTR' to 'DWORD' [D:\a\beyond\beyond\build-win-x86_64\livecode\engine\kernel.vcxproj]
     4>D:\a\beyond\beyond\engine\src\w32icon.cpp(276,33): warning C4311: 'type cast': pointer truncation from 'LPWSTR' to 'DWORD' [D:\a\beyond\beyond\build-win-x86_64\livecode\engine\kernel-development.vcxproj]
     4>C:\Program Files\Microsoft Visual Studio\2022\VC\Tools\MSVC\14.44\include\vector(1224,1): warning C4530: C++ exception handler used [D:\a\beyond\beyond\build-win-x86_64\livecode\engine\kernel-server.vcxproj]
     4>LINK : warning LNK4098: defaultlib 'LIBCMT' conflicts with use of other libs
'''.splitlines()


def counts(found):
    return dict((key, len(at)) for key, at in found.items())


def listing(system='linux', accepted=(), **files):
    return {'accepted': list(accepted), 'systems': {system: dict(
        (name.replace('__', '/') + '.cpp', kinds) for name, kinds in files.items())}}


class Read(unittest.TestCase):

    def test_what_gcc_and_clang_print(self):
        found = compiler_warnings.read(GCC, FILES)
        # two on one line count once, and what is not ours not at all
        self.assertEqual(counts(found), {
            ('libfoundation/include/foundation.h', '-Wunused-variable'): 1,
            ('engine/src/chunk.cpp', '-Wsign-compare'): 2,
            ('engine/src/chunk.cpp', '-Wimplicit-fallthrough='): 1})
        self.assertEqual(found['engine/src/chunk.cpp', '-Wsign-compare'][100], "comparison of 'a' and 'b'")

    def test_one_without_a_name(self):
        # GCC has a few; what javac writes looks the same, and is not for this
        found = compiler_warnings.read([
            '../../engine/src/chunk.cpp:150: warning: "NAME" redefined',
            '../../engine/src/java/Engine.java:5: warning: [removal] Integer(int) in Integer has been deprecated',
            '../../thirdparty/libpng/src/png.c:5: warning: "NAME" redefined'], FILES)
        self.assertEqual(dict(found), {('engine/src/chunk.cpp', 'without a name'): {150: '"NAME" redefined'}})

    def test_what_the_static_analyzer_finds(self):
        found = compiler_warnings.read("""\
== engine/src/chunk.cpp
../../engine/src/chunk.cpp:5:3: warning: Value stored to 'a[b.c]' is never read [deadcode.DeadStores]
        a[b.c] = 1;
../../engine/src/chunk.cpp:7:9: warning: Called C++ object pointer is null [core.CallAndMessage]
../../engine/src/chunk.cpp:6:5: note: 'x' is null
""".splitlines(), FILES)
        self.assertEqual(found, {('engine/src/chunk.cpp', 'deadcode.DeadStores'): {5: "Value stored to 'a[b.c]' is never read"},
                                 ('engine/src/chunk.cpp', 'core.CallAndMessage'): {7: 'Called C++ object pointer is null'}})

    def test_what_msvc_prints(self):
        found = compiler_warnings.read(MSVC, FILES)
        self.assertEqual(counts(found), {('engine/src/w32icon.cpp', 'C4311'): 1})
        self.assertEqual(found['engine/src/w32icon.cpp', 'C4311'][276],
                         "'type cast': pointer truncation from 'LPWSTR' to 'DWORD'")

    def test_a_log_from_github(self):
        # with the time before each line, and in colour
        found = compiler_warnings.read([
            '2026-12-31T00:22:37.2042509Z \x1b[1m../../engine/src/chunk.cpp:1:2: \x1b[35mwarning: \x1b[0mtext '
            '[\x1b[35m-Wswitch\x1b[0m]'], FILES)
        self.assertEqual(counts(found), {('engine/src/chunk.cpp', '-Wswitch'): 1})

    def test_names(self):
        name = compiler_warnings.own_name
        self.assertEqual(name('../../engine/src/chunk.cpp', FILES), 'engine/src/chunk.cpp')
        self.assertEqual(name('/__w/beyond/beyond/engine/src/mixed.cpp', FILES), 'engine/src/Mixed.cpp')
        self.assertEqual(name('../../engine/src/../../libfoundation/include/foundation.h', FILES),
                         'libfoundation/include/foundation.h')
        self.assertIsNone(name('../../thirdparty/libpng/src/png.c', FILES))
        self.assertIsNone(name('chunk.cpp', FILES))

    def test_logs_in_the_encodings_there_are(self):
        with tempfile.TemporaryDirectory() as folder:
            paths = []
            for number, (lines, encoding) in enumerate([(GCC, 'utf-8'), (MSVC, 'utf-16')]):
                paths.append(os.path.join(folder, '%d.log' % number))
                with open(paths[-1], 'w', encoding=encoding) as f:
                    f.write('\n'.join(lines))
            self.assertEqual(len(compiler_warnings.read_logs(paths, FILES)), 4)
            # an empty log is a build that nobody listened to, not a clean one
            with open(paths[0], 'w'):
                pass
            with self.assertRaises(compiler_warnings.WarningsError):
                compiler_warnings.read_logs(paths[:1], FILES)


class Compare(unittest.TestCase):

    def setUp(self):
        self.found = compiler_warnings.read(GCC, FILES)
        self.whole = compiler_warnings.updated(self.found, {}, 'linux')

    def test_the_list_as_it_is(self):
        self.assertEqual(compiler_warnings.compare(self.found, self.whole, 'linux'), ([], []))

    def test_one_more(self):
        self.found['engine/src/chunk.cpp', '-Wsign-compare'][7] = 'new'
        self.found['engine/src/chunk.cpp', '-Wswitch'][8] = 'new'
        self.assertEqual(compiler_warnings.compare(self.found, self.whole, 'linux'), ([
            ('engine/src/chunk.cpp', '-Wsign-compare', 3, 2), ('engine/src/chunk.cpp', '-Wswitch', 1, 0)], []))

    def test_one_fewer(self):
        del self.found['engine/src/chunk.cpp', '-Wsign-compare'][100]
        del self.found['engine/src/chunk.cpp', '-Wimplicit-fallthrough=']
        self.assertEqual(compiler_warnings.compare(self.found, self.whole, 'linux'), ([], [
            ('engine/src/chunk.cpp', '-Wimplicit-fallthrough=', 0, 1), ('engine/src/chunk.cpp', '-Wsign-compare', 1, 2)]))

    def test_an_accepted_one(self):
        self.found['engine/src/chunk.cpp', '-Wswitch'][8] = 'new'
        self.whole['accepted'] = [{'system': 'linux', 'file': 'engine/src/chunk.cpp', 'kind': '-Wswitch',
                                   'count': 1, 'why': 'the new compiler is wrong'}]
        self.assertEqual(compiler_warnings.compare(self.found, self.whole, 'linux'), ([], []))
        # for one system
        self.whole['accepted'][0]['system'] = 'mac'
        self.assertEqual(len(compiler_warnings.compare(self.found, self.whole, 'linux')[0]), 1)

    def test_update_makes_it_shorter_only(self):
        self.found['engine/src/chunk.cpp', '-Wsign-compare'].update({7: 'new', 8: 'new'})
        self.found['engine/src/chunk.cpp', '-Wswitch'][8] = 'new'
        del self.found['engine/src/chunk.cpp', '-Wimplicit-fallthrough=']
        again = compiler_warnings.updated(self.found, self.whole, 'linux')
        self.assertEqual(compiler_warnings.listed(again, 'linux'), {
            ('libfoundation/include/foundation.h', '-Wunused-variable'): 1,
            ('engine/src/chunk.cpp', '-Wsign-compare'): 2})

    def test_update_moves_what_has_moved(self):
        # two of three went to another file, where there is a new one as well
        base = listing(engine__src__a={'-Wx': 3}, engine__src__b={'-Wx': 1})
        found = {('engine/src/a.cpp', '-Wx'): {1: ''}, ('engine/src/b.cpp', '-Wx'): {1: ''},
                 ('engine/src/c.cpp', '-Wx'): {1: '', 2: '', 3: ''}}
        again = compiler_warnings.updated(found, base, 'linux')
        self.assertEqual(compiler_warnings.listed(again, 'linux'), {
            ('engine/src/a.cpp', '-Wx'): 1, ('engine/src/b.cpp', '-Wx'): 1, ('engine/src/c.cpp', '-Wx'): 2})
        self.assertEqual(compiler_warnings.compare(found, again, 'linux'), ([('engine/src/c.cpp', '-Wx', 3, 2)], []))

    def test_the_text_of_the_list(self):
        self.whole['accepted'] = [{'system': 'mac', 'file': 'a', 'kind': 'b', 'count': 1, 'why': 'c'}]
        text = compiler_warnings.written(self.whole)
        self.assertEqual(compiler_warnings.load(text), json.loads(json.dumps(self.whole)))
        self.assertIn('\n   "engine/src/chunk.cpp": {"-Wimplicit-fallthrough=": 1, "-Wsign-compare": 2},\n', text)
        self.assertEqual(json.loads(compiler_warnings.written({})), {'accepted': [], 'systems': {}})

    def test_what_grew(self):
        base = listing(engine__src__a={'-Wx': 2}, engine__src__b={'-Wx': 1})
        grown = compiler_warnings.grown
        self.assertEqual(grown(base, base), [])
        self.assertEqual(grown(listing(engine__src__a={'-Wx': 1}), base), [])
        self.assertEqual(grown(listing(engine__src__a={'-Wx': 3, '-Wy': 1}, engine__src__b={'-Wx': 1}), base), [
            ('linux', '-Wx', 4, 3), ('linux', '-Wy', 1, 0)])
        # what has moved to another file is no more than there was
        self.assertEqual(grown(listing(engine__src__c={'-Wx': 3}), base), [])
        # a system that had no list gets one
        self.assertEqual(grown(listing('web', engine__src__a={'-Wx': 3}), base), [])

    def test_an_accepted_one_says_why(self):
        entry = {'system': 'linux', 'file': 'a', 'kind': 'b', 'count': 1, 'why': 'c'}
        compiler_warnings.load(json.dumps({'accepted': [entry]}))
        for wrong in ({'why': ' '}, {'system': 'amiga'}, {'count': '1'}, {'more': 1}):
            with self.assertRaises(compiler_warnings.WarningsError):
                compiler_warnings.load(json.dumps({'accepted': [dict(entry, **wrong)]}))
        with self.assertRaises(compiler_warnings.WarningsError):
            compiler_warnings.load(json.dumps(listing('amiga')))


class Commands(unittest.TestCase):

    def run_it(self, *args, **environment):
        out = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out), \
                unittest.mock.patch.object(compiler_warnings, 'BASELINE', self.baseline), \
                unittest.mock.patch.object(compiler_warnings, 'REPO', self.folder), \
                unittest.mock.patch.object(compiler_warnings, 'own_files', lambda: FILES), \
                unittest.mock.patch.dict(os.environ, dict({'GITHUB_ACTIONS': ''}, **environment)):
            status = compiler_warnings.main(list(args))
        return status, out.getvalue()

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = folder.name
        self.baseline = os.path.join(self.folder, 'list.json')
        self.log = os.path.join(self.folder, 'build.log')
        with open(self.log, 'w') as f:
            f.write('\n'.join(GCC))

    def test_check(self):
        logs = ('--system', 'linux', '--log', self.log)
        self.assertEqual(self.run_it('update', *logs)[0], 0)
        self.assertEqual(self.run_it('check', *logs)[0], 0)
        with open(self.log, 'a') as f:
            f.write('\n../../engine/src/chunk.cpp:9:9: warning: this is new [-Wswitch]\n')
        status, out = self.run_it('check', *logs, GITHUB_ACTIONS='true')
        self.assertEqual(status, 1)
        self.assertIn('NEW engine/src/chunk.cpp: 1 of -Wswitch, and the list has 0. One of these:\n'
                      '    engine/src/chunk.cpp:9: this is new\n', out)
        self.assertIn('::error file=engine/src/chunk.cpp,line=9::', out)
        # update does not take it in
        self.assertEqual(self.run_it('update', *logs)[0], 1)
        self.assertEqual(self.run_it('check', *logs)[0], 1)
        self.assertEqual(self.run_it('check', '--system', 'linux', '--log', self.log + 'x')[0], 2)

    def test_shrinks(self):
        def git(*args):
            subprocess.run(('git', '-C', self.folder, '-c', 'user.name=t', '-c', 'user.email=t@example.com') + args,
                           check=True, stdout=subprocess.DEVNULL)

        def write(count):
            with open(self.baseline, 'w') as f:
                f.write(compiler_warnings.written(listing(engine__src__a={'-Wx': count})))
        git('init', '-q')
        git('commit', '-q', '--allow-empty', '-m', 'none')
        write(2)
        self.assertEqual(self.run_it('shrinks', '--base', 'HEAD'), (0, 'HEAD has no list yet\n'))
        git('add', 'list.json')
        git('commit', '-q', '-m', 'a list')
        self.assertEqual(self.run_it('shrinks', '--base', 'HEAD')[0], 0)
        write(1)
        self.assertEqual(self.run_it('shrinks', '--base', 'HEAD')[0], 0)
        write(3)
        status, out = self.run_it('shrinks', '--base', 'HEAD')
        self.assertEqual(status, 1)
        self.assertIn('MORE the list allows 3 of -Wx on linux, and allowed 2', out)


class InUse(unittest.TestCase):

    def test_the_list(self):
        with open(compiler_warnings.BASELINE) as f:
            text = f.read()
        baseline = compiler_warnings.load(text)
        self.assertEqual(compiler_warnings.written(baseline), text)
        self.assertEqual(sorted(baseline['systems']), sorted(compiler_warnings.SYSTEMS))

    def test_every_build_is_checked(self):
        # with a log that is written by the step that builds
        checked = set()
        for name in ('build-linux', 'linux-gtk3', 'build-windows', 'build-macos', 'android-engine', 'web'):
            with open(os.path.join(compiler_warnings.REPO, '.github', 'workflows', name + '.yml')) as f:
                workflow = yaml.safe_load(f)
            for job in workflow['jobs'].values():
                steps = [step.get('run', '') for step in job.get('steps', ())]
                for number, run in enumerate(steps):
                    m = re.search(r'compiler_warnings\.py check --system (\S+) --log (\S+)', run)
                    if m:
                        checked.add((m.group(1), name))
                        log = os.path.basename(m.group(2).strip('"'))
                        # (msbuild writes its own log, in the folder of the build)
                        writes = [step for step in steps[:number] if re.search(
                            r'\bmake\.cmd\b|build-windows\.ps1' if log == 'msbuild.log'
                            else r'static_analysis\.py run [^|]*--log \S*' + re.escape(log) if m.group(1) == 'analyzer'
                            else r'\b(make|xcodebuild|build-\w+\.sh)\b[^|]*\| tee (-a )?\S*' + re.escape(log), step)]
                        self.assertTrue(writes, '%s: nothing builds into %s' % (name, log))
        self.assertEqual(sorted({system for system, name in checked}), sorted(compiler_warnings.SYSTEMS))
        # (one list for both: what only the GTK 3 build compiles has no warnings)
        self.assertEqual({name for system, name in checked if system == 'linux'}, {'build-linux', 'linux-gtk3'})

    def test_the_list_may_not_grow(self):
        with open(os.path.join(compiler_warnings.REPO, '.github', 'workflows', 'ci-checks.yml')) as f:
            self.assertIn('python3 tools/ci/compiler_warnings.py shrinks --base HEAD^1', f.read())

    def test_what_a_compiler_prints_stays_together(self):
        # (clang writes a warning in pieces, and those of several at once got mixed up)
        for path in ('tools/ci/build-android.sh', 'tools/ci/build-web.sh', '.github/workflows/build-linux.yml',
                     '.github/workflows/linux-gtk3.yml'):
            with open(os.path.join(compiler_warnings.REPO, path)) as f:
                text = f.read()
            self.assertRegex(text, r'make -C build-(android-|emscripten|linux-)\S*/livecode .*BUILDTYPE=Release -Otarget -j'
                             if 'web' not in path else r'emmake make -C build-emscripten/livecode javascriptify -Otarget -j')


if __name__ == '__main__':
    unittest.main()
