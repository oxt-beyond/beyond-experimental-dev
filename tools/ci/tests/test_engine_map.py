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
"""The engine's map (engine_map.py, beside this file): how it reads the
sources, and that the engine is no more tangled than its baseline says.

  python3 -m unittest discover -s tools/ci/tests
"""

import contextlib
import os
import subprocess
import sys
import tempfile
import unittest
import unittest.mock

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import engine_map  # noqa: E402


@unittest.skipUnless(engine_map.UNIX, 'gyp runs Unix shell commands for some '
                     'platforms; the Linux and macOS runs make this check')
class TheEngine(unittest.TestCase):
    """The tree itself: this is the check CI makes."""

    @classmethod
    def setUpClass(cls):
        with engine_map.alone():
            before = cls.status()
            cls.map = engine_map.make()
            cls.changed = cls.status() != before

    @staticmethod
    def status():
        return subprocess.run(['git', 'status', '--porcelain'],
                              cwd=engine_map.REPO, stdout=subprocess.PIPE,
                              check=True).stdout

    def test_it_is_no_more_tangled_than_the_baseline(self):
        new, gone = engine_map.compare(engine_map.ratchet(self.map),
                                       engine_map.load_baseline())
        for line in gone:
            print('engine map: gone, and may leave the baseline: ' + line)
        self.assertEqual(new, [], '\n' + '\n'.join(new) + '\n\nIf it has to '
                         'be: python3 tools/ci/tests/engine_map.py update, '
                         'and say why in the pull request')

    def test_each_platform_compiles_its_own_files(self):
        files = self.map['files']
        for name, *platforms in (('src/dskw32.cpp', 'windows'),
                                 ('src/mac-core.mm', 'mac'),
                                 ('src/lnxdc.cpp', 'linux', 'linux-gtk3'),
                                 ('src/lnxgtkthemedrawing.cpp', 'linux'),
                                 ('src/lnxgtk3themedrawing.cpp', 'linux-gtk3'),
                                 ('src/mblandroiddc.cpp', 'android'),
                                 ('src/em-dc.cpp', 'web')):
            self.assertEqual(list(files[name]['platforms']), platforms, name)
        self.assertEqual(sorted(files['src/chunk.cpp']['platforms']),
                         sorted(engine_map.PLATFORMS))

    def test_the_server_is_told_from_the_desktop(self):
        files = self.map['files']
        self.assertEqual(files['src/srvmain.cpp']['platforms']['linux'],
                         ['kernel-server'])
        self.assertEqual(files['src/dskmain.cpp']['platforms']['linux'],
                         ['kernel'])

    def test_globals_know_who_uses_them(self):
        self.assertGreater(len(self.map['globals']['MCscreen']['files']), 50)

    def test_it_leaves_the_tree_as_it_was(self):
        self.assertFalse(self.changed)

    def test_the_report_names_every_part(self):
        text = engine_map.markdown(self.map)
        for part in ('Core - Language', 'Desktop - Windows', 'MCscreen'):
            self.assertIn(part, text)


class SmallTree(unittest.TestCase):
    """The rules, on an engine of a few lines."""

    def make(self, sources, built):
        with tempfile.TemporaryDirectory() as root:
            for folder in ('src', 'include'):
                os.makedirs(os.path.join(root, 'engine', folder))
            sources = dict({'src/globals.h': ''}, **sources)
            for name, text in sources.items():
                with open(os.path.join(root, 'engine', name), 'w') as f:
                    f.write(text)
            with open(os.path.join(root, 'engine', 'engine-sources.gypi'),
                      'w') as f:
                f.write("'engine_x_source_files':\n# Group \"Core\"\n"
                        "'src/a.cpp',\n")
            spec = {'kernel': {'type': 'static_library', 'sources': built}}
            return engine_map.make(root, {'linux': spec})

    def test_a_file_nothing_builds(self):
        found = self.make({'src/a.cpp': '#include "a.h"\n', 'src/a.h': '',
                           'src/b.cpp': '#include "b.h"\n', 'src/b.h': ''},
                          ['src/a.cpp'])
        self.assertEqual(found['unbuilt'],
                         ['src/b.cpp', 'src/b.h', 'src/globals.h'])
        self.assertEqual(found['files']['src/a.cpp']['group'], 'Core')

    def test_a_listed_file_that_is_not_there(self):
        found = self.make({'src/a.cpp': ''}, ['src/a.cpp', 'src/gone.cpp'])
        self.assertEqual(found['missing'], ['src/gone.cpp'])

    def test_a_platform_header_in_a_shared_file(self):
        found = self.make(
            {'src/a.cpp': '#ifdef _WIN32\n#  include "w32dc.h"\n#endif\n'
                          '// #include "lnxdc.h"\n#include <windows.h>\n',
             'src/lnxdc.cpp': '#include "lnxdc.h"\n',
             'src/w32dc.h': '', 'src/lnxdc.h': ''},
            ['src/a.cpp', 'src/lnxdc.cpp'])
        self.assertEqual(found['platform'],
                         ['src/a.cpp: w32dc.h', 'src/a.cpp: windows.h'])

    def test_the_script_language_includes_the_rest(self):
        found = self.make(
            {'src/exec-math.cpp': '#include "util.h"\n#include "exec-math.h"\n'
                                  '#include "field.h"\n',
             'src/exec-math.h': '#include "exec-context.h"\n',
             'src/exec-context.h': '#include "stack.h"\n',
             # the rest includes what it likes
             'src/exec.h': '#include "field.h"\n#include "exec-math.h"\n',
             'src/exec-text.cpp': '#include "field.h"\n',
             'src/field.h': '', 'src/stack.h': '', 'src/util.h': ''},
            ['src/exec-math.cpp', 'src/exec-text.cpp'])
        self.assertEqual(found['language'],
                         ['src/exec-context.h: stack.h',
                          'src/exec-math.cpp: field.h'])

    def test_a_cycle(self):
        found = self.make({'src/a.h': '#include "b.h"\n',
                           'src/b.h': '#include "c.h"\n',
                           'src/c.h': '#include "a.h"\n',
                           'src/d.h': '#include "a.h"\n'}, [])
        self.assertEqual(found['cycles'],
                         [['src/a.h', 'src/b.h', 'src/c.h']])

    def test_globals(self):
        found = self.make(
            {'src/globals.h': 'extern int MCa;\nextern const char *MCb[4];\n'
                              'extern "C" int f(void);\nextern int g(int);\n'
                              '// extern int MCold;\n',
             'src/a.cpp': 'x = MCa; s = "MCb"; /* MCb */\n'}, ['src/a.cpp'])
        self.assertEqual(found['globals'],
                         {'MCa': {'type': 'int', 'files': ['src/a.cpp']},
                          'MCb': {'type': 'const char *[4]', 'files': []}})


class WhereItRuns(unittest.TestCase):

    def test_windows_is_told_why_not(self):
        with unittest.mock.patch.object(engine_map, 'UNIX', False):
            with self.assertRaisesRegex(RuntimeError, 'needs Linux or macOS'):
                engine_map.make()

    @unittest.skipUnless(engine_map.UNIX, 'the map needs Linux or macOS')
    def test_no_jdk_is_needed(self):
        env = dict((k, v) for k, v in os.environ.items()
                   if not k.startswith('JAVA'))
        with unittest.mock.patch.dict(os.environ, env, clear=True):
            built = engine_map.compiled(platforms=['mac'])
        self.assertIn('src/mac-core.mm', built['mac']['kernel']['sources'])

    @unittest.skipUnless(engine_map.UNIX, 'the map needs Linux or macOS')
    def test_a_platform_that_fails_leaves_the_tree_as_it_was(self):
        # (gyp writes this file, which is in the repository, for Windows)
        name = os.path.join(engine_map.REPO, 'debug_syms_inputs.txt')
        platforms = dict(engine_map.PLATFORMS, broken='no-such-platform')
        with engine_map.alone():
            with open(name, 'rb') as f:
                before = f.read()
            with unittest.mock.patch.object(engine_map, 'PLATFORMS', platforms):
                with self.assertRaisesRegex(RuntimeError, 'failed for broken'):
                    engine_map.compiled(platforms=['windows', 'broken'])
            with open(name, 'rb') as f:
                self.assertEqual(f.read(), before)

    @unittest.skipUnless(engine_map.UNIX, 'the map needs Linux or macOS')
    def test_one_waits_for_the_other(self):
        # (the tests run several at a time, and two of them run gyp)
        import fcntl
        found = []

        def run(command, **_):
            other = os.open(engine_map.__file__, os.O_RDONLY)
            try:
                fcntl.flock(other, fcntl.LOCK_EX | fcntl.LOCK_NB)
                found.append('it would not have waited')
            except BlockingIOError:
                found.append('it waits')
            finally:
                os.close(other)
            return subprocess.CompletedProcess(command, 1, b'')

        with unittest.mock.patch.object(engine_map.subprocess, 'run', run):
            for held in (contextlib.nullcontext(), engine_map.alone()):
                with held, self.assertRaisesRegex(RuntimeError, 'failed for windows'):
                    engine_map.compiled(platforms=['windows'])
        self.assertEqual(found, ['it waits', 'it waits'])


class Ratchet(unittest.TestCase):

    def test_new_fails_and_gone_does_not(self):
        now = dict((part, []) for part in engine_map.WHY)
        now['globals'] = ['MCkept', 'MCnew']
        new, gone = engine_map.compare(now, {'globals': ['MCkept', 'MCold']})
        self.assertEqual(len(new), 1)
        self.assertIn('globals: MCnew', new[0])
        self.assertEqual(gone, ['globals: MCold'])


if __name__ == '__main__':
    unittest.main()
