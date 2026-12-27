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

"""tools/ci/stack_compat.py: old stacks read and saved by the newest release and
by a new build, compared. These tests use dumps written by hand in the form
tools/oxt/ide-stack-dump.livecodescript and tools/ci/stack-compat.livecodescript
write; the real engines run in build-linux.yml.

  python3 -m unittest discover -s tools/ci/tests
"""

import io
import os
import re
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, CI)

import old_externals_check  # noqa: E402
import stack_compat  # noqa: E402
from stack_compat import Read  # noqa: E402

DUMP = '''== stack "Old"
prop name: Old
prop textFont: Geneva
custom cRevGeneral[bookmarks]:
script:
| on openStack
|    put 1 into x
| end openStack
== stack "Old" > card (id 1002)
prop name:
== stack "Old" > card (id 1002) > button "Go" (id 1003)
prop label: Go
prop textSize: 12
== compile
stack "Old": compiles
stack "Old" > card (id 1002) > button "Go" (id 1003): compiles
'''


def read(path):
    with open(path, encoding='utf-8-sig') as f:
        return f.read()


class Parse(unittest.TestCase):
    def test_objects_keys_script_lines_and_compiles(self):
        objects = stack_compat.parse(DUMP)
        self.assertEqual(list(objects), ['stack "Old"', 'stack "Old" > card (id 1002)',
                                         'stack "Old" > card (id 1002) > button "Go" (id 1003)'])
        old = objects['stack "Old"']
        self.assertEqual(old['prop textFont'], 'Geneva')
        self.assertEqual(old['custom cRevGeneral[bookmarks]'], '')
        self.assertEqual(old['script line 2'], '   put 1 into x')
        self.assertEqual(old['compile'], 'compiles')
        self.assertNotIn('compile', objects['stack "Old" > card (id 1002)'])


class ReadStack(unittest.TestCase):
    """What an engine's exit says of the stack it was given."""

    def read(self, code, dump='', words=b'some words', formats=(), screen=False):
        """code: the exit status, or None for an engine that never ends"""
        def engine(command, env, timeout, **_):
            self.command, self.env = command, env
            if dump:
                with open(env['OXT_COMPAT_OUT'], 'w', encoding='utf-8') as f:
                    f.write(dump)
            if code is None:
                raise subprocess.TimeoutExpired(command, timeout)
            return subprocess.CompletedProcess(command, code, words)
        with tempfile.TemporaryDirectory() as temp, mock.patch.object(subprocess, 'run', engine):
            return stack_compat.read_stack(stack_compat.command('engine', screen), 'a.rev',
                                           os.path.join(temp, 'out.txt'), 10, os.path.join(temp, 'saved'), formats)

    def test_read_and_refused(self):
        self.assertEqual(self.read(0, DUMP), Read('ok', DUMP, {}))
        self.assertEqual(self.read(2, 'FATAL stack is corrupted\n'), Read('refused', 'stack is corrupted', {}))

    def test_a_crash_is_named_as_the_system_names_it(self):
        self.assertEqual(self.read(-11), Read('crashed (signal 11)', '', {}))
        self.assertEqual(self.read(139), Read('crashed (signal 11)', '', {}))
        self.assertEqual(self.read(3221225477), Read('crashed (0xC0000005)', '', {}))
        # (the engine's own handler of a crash, on Linux: it ends with exit(-1))
        self.assertEqual(self.read(255, words=b'/a/LiveCode-Community exiting on signal 11\n'),
                         Read('crashed (signal 11)', '', {}))

    def test_another_exit(self):
        self.assertEqual(self.read(3), Read('exit 3', 'some words', {}))
        self.assertEqual(self.read(255), Read('exit 255', 'some words', {}))
        self.assertEqual(self.read(1, words=b'double free\n\nGot SIGIOT\n'), Read('exit 1', 'double free Got SIGIOT', {}))
        self.assertEqual(self.read(None), Read('timed out', '', {}))

    def test_it_runs_without_windows_unless_told_otherwise(self):
        probe = stack_compat.PROBE.replace('\\', '/')
        with mock.patch.dict(os.environ, {'DISPLAY': ':1'}):
            self.read(0, DUMP)
            self.assertEqual(self.command, ['engine', '-ui', probe])
            self.assertNotIn('DISPLAY', self.env)
            self.read(0, DUMP, screen=True)
            self.assertEqual(self.command, ['engine', probe])
            self.assertEqual(self.env['DISPLAY'], ':1')

    def test_it_is_not_asked_to_save_when_no_format_is_wanted(self):
        self.read(0, DUMP)
        self.assertNotIn('OXT_COMPAT_SAVE_IN', self.env)
        self.read(0, DUMP, formats=['2.7', '8.1'])
        self.assertTrue(self.env['OXT_COMPAT_SAVE_IN'].endswith('/saved'))
        self.assertEqual(self.env['OXT_COMPAT_FORMATS'], '2.7,8.1')

    def test_how_saving_went(self):
        read = self.read(0, DUMP + '== save\n2.7: saved\n8.1: error 1,2,3\n', formats=['2.7', '8.1'])
        self.assertEqual(read.status, 'ok')
        self.assertEqual(stack_compat.parse(read.text), stack_compat.parse(DUMP))
        self.assertEqual(read.saved, {'2.7': 'saved', '8.1': 'error 1,2,3'})

    def test_an_engine_that_ends_while_it_saves_has_read_the_stack(self):
        begun = DUMP + '== save\n2.7: saved\n'
        formats = ['2.7', '7.0', '8.1']
        self.assertEqual(self.read(-11, begun, formats=formats)[::2],
                         ('ok', {'2.7': 'saved', '7.0': 'crashed (signal 11)'}))
        self.assertEqual(self.read(None, begun, formats=formats)[::2], ('ok', {'2.7': 'saved', '7.0': 'timed out'}))
        # and one that has saved everything, and then crashes, crashes
        self.assertEqual(self.read(-11, begun + '7.0: saved\n8.1: saved\n', formats=formats).status,
                         'crashed (signal 11)')

    def test_a_script_line_does_not_end_the_text(self):
        dump = DUMP.replace('|    put 1 into x', '| == save')
        read = self.read(0, dump + '== save\n8.1: saved\n', formats=['8.1'])
        self.assertEqual(stack_compat.parse(read.text), stack_compat.parse(dump))
        self.assertEqual(read.saved, {'8.1': 'saved'})


class Compare(unittest.TestCase):
    def diff(self, after):
        return stack_compat.compare(stack_compat.parse(DUMP), stack_compat.parse(after))

    def test_the_same_reads_the_same(self):
        self.assertEqual(self.diff(DUMP), ([], 0))

    def test_a_changed_value(self):
        differences, _ = self.diff(DUMP.replace('prop textSize: 12', 'prop textSize: 13'))
        self.assertEqual(differences, [('stack "Old" > card (id 1002) > button "Go" (id 1003)',
                                        'prop textSize', '12', '13')])

    def test_a_property_only_the_new_build_has_is_counted_not_a_difference(self):
        self.assertEqual(self.diff(DUMP.replace('prop textSize: 12', 'prop textSize: 12\nprop newThing: x')),
                         ([], 1))

    def test_a_property_only_one_of_two_files_has_is_a_difference_for_one_engine(self):
        more = DUMP.replace('prop textSize: 12', 'prop textSize: 12\ncustom {}[x]: y')
        differences, added = stack_compat.compare(stack_compat.parse(DUMP), stack_compat.parse(more), one_engine=True)
        self.assertEqual((differences, added), ([('stack "Old" > card (id 1002) > button "Go" (id 1003)',
                                                  'custom {}[x]', None, 'y')], 0))

    def test_a_property_the_new_build_lost(self):
        differences, _ = self.diff(DUMP.replace('prop textFont: Geneva\n', ''))
        self.assertEqual(differences, [('stack "Old"', 'prop textFont', 'Geneva', None)])

    def test_a_script_that_no_longer_compiles(self):
        after = DUMP.replace('stack "Old": compiles', 'stack "Old": error 123,2,9,x')
        differences, _ = self.diff(after)
        self.assertEqual(differences, [('stack "Old"', 'compile', 'compiles', 'error 123,2,9,x')])

    def test_a_script_line_read_differently(self):
        differences, _ = self.diff(DUMP.replace('|    put 1 into x', '|    put 2 into x'))
        self.assertEqual(differences, [('stack "Old"', 'script line 2', '   put 1 into x', '   put 2 into x')])

    def test_an_object_lost_or_gained(self):
        lost = DUMP.replace('== stack "Old" > card (id 1002) > button "Go" (id 1003)\nprop label: Go\n'
                            'prop textSize: 12\n', '').replace(
            'stack "Old" > card (id 1002) > button "Go" (id 1003): compiles\n', '')
        differences, _ = self.diff(lost)
        self.assertEqual(differences, [('stack "Old" > card (id 1002) > button "Go" (id 1003)',
                                        '(the object)', 'present', None)])
        differences, _ = stack_compat.compare(stack_compat.parse(lost), stack_compat.parse(DUMP))
        self.assertEqual(differences[0][2:], (None, 'present'))


class Saves(unittest.TestCase):
    """The files that two engines save, with engines that are made up: what one
    writes is in files (by format), and it reads in a file what is in that."""

    FORMATS = ('2.7', '7.0', '8.1')

    def compare(self, before, after, reads=None):
        """before, after: {format: the file's text, or None when it says "no"}.
        reads: {(engine, the file's text): Read} for what is not read as it is"""
        self.read = []

        def fake_read(engine, stack, out_file, timeout, save_in=None, formats=()):
            if stack != 'a.rev':
                with open(stack, encoding='utf-8') as f:
                    text = f.read()
                self.read.append((engine, text))
                return (reads or {}).get((engine, text), Read('ok', DUMP.replace('Geneva', text), {}))
            saved = {}
            os.makedirs(save_in)
            for form in formats:
                text = {'old': before, 'new': after}[engine][form]
                saved[form] = 'saved' if text else 'no'
                if text:
                    with open(os.path.join(save_in, form + '.livecode'), 'w', encoding='utf-8') as f:
                        f.write(text)
            return Read('ok', DUMP, saved)
        with tempfile.TemporaryDirectory() as work, mock.patch.object(stack_compat, 'read_stack', fake_read):
            result = stack_compat.compare_stack('old', 'new', 'a.rev', work, 10, self.FORMATS)
            self.assertEqual(os.listdir(work), [], 'what was saved is deleted')
        self.text = stack_compat.report([result], 'Title')
        return result

    def files(self, **changed):
        return dict({form: 'as saved in ' + form for form in self.FORMATS},
                    **{form.replace('_', '.').strip('v'): text for form, text in changed.items()})

    def test_the_same_files(self):
        result = self.compare(self.files(), self.files())
        self.assertEqual((result['same'], result['saves'], result['unsaved']), (3, [], []))
        self.assertFalse(stack_compat.differs(result))
        self.assertEqual(self.read, [], 'the same file needs no reading')
        self.assertIn('Saved by both engines in every format: 3 files, all the same, byte for byte.', self.text)
        self.assertIn('Every stack is the same in both engines.', self.text)

    def test_files_that_differ_are_read_by_both_engines(self):
        result = self.compare(self.files(), self.files(v7_0='as saved elsewhere'))
        self.assertEqual(result['same'], 2)
        self.assertEqual([save.format for save in result['saves']], ['7.0'])
        self.assertTrue(stack_compat.differs(result))
        self.assertEqual(stack_compat.regression(result), '')
        self.assertEqual(self.read, [('old', 'as saved in 7.0'), ('old', 'as saved elsewhere'),
                                     ('new', 'as saved in 7.0'), ('new', 'as saved elsewhere')])
        self.assertIn('3 files, 1 of them not alike.', self.text)
        self.assertIn('- saved in format 7.0: the files differ, from byte 10 on (15 and 18 bytes)', self.text)
        self.assertIn('  - what the release reads in the file of this build, in place of that of the release:\n'
                      '    - stack "Old": `prop textFont`: `as saved in 7.0` -> `as saved elsewhere`', self.text)

    def test_files_that_differ_and_are_read_alike(self):
        alike = {(engine, 'other bytes'): Read('ok', DUMP.replace('Geneva', 'as saved in 8.1'), {})
                 for engine in ('old', 'new')}
        result = self.compare(self.files(), self.files(v8_1='other bytes'), alike)
        self.assertEqual(result['saves'][0].differences, {})
        self.assertTrue(stack_compat.differs(result))
        self.assertIn('saved in format 8.1: the files differ, from byte 1 on (15 and 11 bytes)', self.text)
        self.assertNotIn('reads in the file', self.text)

    def test_what_formats_have_in_common_is_told_once(self):
        reads = {}
        for engine in ('old', 'new'):
            reads[engine, 'bytes'] = Read('ok', DUMP.replace('Geneva', 'X'), {})
            for text in self.files().values():
                reads[engine, text] = Read('ok', DUMP, {})
        self.compare(self.files(), dict.fromkeys(self.FORMATS, 'bytes'), reads)
        self.assertEqual(self.text.count('`Geneva` -> `X`'), 2, 'once for each engine')
        self.assertEqual(self.text.count('  - read as in format 2.7\n'), 2)

    def test_a_file_that_the_release_cannot_read_is_a_regression(self):
        reads = {('old', 'new bytes'): Read('refused', 'corrupted', {})}
        result = self.compare(self.files(), self.files(v8_1='new bytes'), reads)
        self.assertEqual(stack_compat.regression(result), 'saving it in format 8.1')
        self.assertIn('(REGRESSION: saving it in format 8.1)', self.text)
        self.assertIn('the release reads the first (ok) and not the second (refused) as it should', self.text)

    def test_a_stack_that_this_build_does_not_save_is_a_regression(self):
        result = self.compare(self.files(), self.files(v2_7=None))
        self.assertEqual(stack_compat.regression(result), 'saving it in format 2.7')
        self.assertIn('- saved in format 2.7: the release: saved; this build: no', self.text)
        # the other way round it is a difference
        result = self.compare(self.files(v2_7=None), self.files())
        self.assertTrue(stack_compat.differs(result))
        self.assertEqual(stack_compat.regression(result), '')

    def test_what_neither_saves_is_told_and_no_difference(self):
        result = self.compare(self.files(v2_7=None), self.files(v2_7=None))
        self.assertFalse(stack_compat.differs(result))
        self.assertIn('Not saved by either engine, alike: `a.rev` in 2.7 (no).', self.text)


class Outcomes(unittest.TestCase):
    """compare_stack and main, with the engines' answers made up"""

    def make_stacks(self, engine, folder, timeout):
        """What the engine that was there before makes: nothing, but for the
        tests of that"""
        return []

    def run_with(self, answers, *flags):
        """answers: {engine: Read} for every stack"""
        self.asked = []

        def fake_read(engine, stack, out_file, timeout, save_in=None, formats=()):
            # (a made one is in a temporary folder, on Windows often on
            # another drive than the repository)
            name = os.path.relpath(stack, REPO) if stack.startswith(REPO + os.sep) else stack
            self.asked.append((name, list(formats)))
            self.program, self.options = os.path.basename(engine[0]), engine[1:]
            return answers[engine]._replace(saved=dict.fromkeys(formats, 'no'))
        with tempfile.TemporaryDirectory() as tmp:
            for side in ('before', 'after'):
                os.makedirs(os.path.join(tmp, side))
                for name in ('LiveCode-Community', 'standalone-community'):
                    open(os.path.join(tmp, side, name), 'w').close()
            with mock.patch.object(stack_compat, 'read_stack', fake_read), \
                    mock.patch.object(stack_compat, 'repo_stacks', lambda: ['a.rev', 'b/c.rev', 'b/d.rev', 'bb/e.rev']), \
                    mock.patch.object(stack_compat, 'make_stacks', self.make_stacks), \
                    mock.patch('sys.stdout') as out, \
                    mock.patch.dict(os.environ, {'GITHUB_STEP_SUMMARY': ''}):
                status = stack_compat.main(['--before', os.path.join(tmp, 'before'),
                                            '--after', os.path.join(tmp, 'after'), '--jobs', '1']
                                           + list(flags))
            text = ''.join(c.args[0] for c in out.write.call_args_list)
        return status, text

    def answers(self, before, after):
        # main() looks the engines up by path; make read_stack tell them apart
        # by the folder name, which run_with creates
        class Answers(dict):
            def __getitem__(self, engine):
                return Read(*(before if os.sep + 'before' + os.sep in engine[0] else after), saved={})
        return Answers()

    def test_the_same_passes(self):
        status, text = self.run_with(self.answers(('ok', DUMP), ('ok', DUMP)), '--fail-on-regression')
        self.assertEqual(status, 0)
        self.assertTrue(text.startswith('### Old stacks: the newest release, then this build\n'), text[:80])
        self.assertIn('Every stack is the same in both engines.', text)
        self.assertIn('4 stack files: 4 read by both engines (12 objects, 8 scripts), all alike.', text)

    def test_a_difference_is_reported_and_fails_only_when_asked(self):
        after = DUMP.replace('prop textSize: 12', 'prop textSize: 13')
        status, text = self.run_with(self.answers(('ok', DUMP), ('ok', after)), '--fail-on-regression')
        self.assertEqual(status, 0)
        self.assertIn('`prop textSize`: `12` -> `13`', text)
        self.assertIn('(12 objects, 8 scripts), 4 of them not alike.', text)
        status, _ = self.run_with(self.answers(('ok', DUMP), ('ok', after)), '--fail-on-difference')
        self.assertEqual(status, 1)

    def test_the_report_has_letters_that_the_console_has_not(self):
        # (Windows' code page is not UTF-8, and the report stopped there)
        after = DUMP.replace('prop label: Go', 'prop label: \x89\u6587')
        real = stack_compat.report
        said = []

        def report(*args):
            said.append(real(*args))
            return said[0]
        with mock.patch.object(stack_compat, 'report', report):
            self.run_with(self.answers(('ok', DUMP), ('ok', after)))
        self.assertIn('\x89\u6587', said[0])
        console = io.TextIOWrapper(io.BytesIO(), encoding='cp1252', newline='\n')
        with mock.patch.object(stack_compat, 'compare_all', return_value=[]), \
                mock.patch.object(stack_compat, 'report', return_value=said[0]), \
                mock.patch.object(stack_compat, 'engine_in', return_value='engine'), \
                mock.patch.object(stack_compat, 'make_stacks', return_value=[]), \
                mock.patch.object(stack_compat, 'repo_stacks', return_value=['a.rev']), \
                mock.patch('sys.stdout', console), \
                mock.patch.dict(os.environ, {'GITHUB_STEP_SUMMARY': ''}):
            stack_compat.main(['--before', 'old', '--after', 'new'])
            console.flush()
        self.assertTrue(console.buffer.getvalue().decode('utf-8').startswith(said[0]))

    def test_a_stack_this_build_cannot_read_is_a_regression(self):
        for after in (('crashed (signal 11)', ''), ('refused', 'stack is corrupted'), ('timed out', '')):
            # (and nothing was compared, which is 2 without it)
            status, text = self.run_with(self.answers(('ok', DUMP), after), '--fail-on-regression')
            self.assertEqual(status, 2, after)
            self.assertIn('REGRESSION', text)
            self.assertIn('- the release: ok; this build: ' + after[0], text)

    def result(self, stack, before='ok', after='ok', **more):
        return dict({'stack': stack, 'before': before, 'after': after, 'differences': [], 'added': 0, 'objects': 3,
                     'scripts': 2, 'detail': '', 'same': 0, 'saves': [], 'unsaved': []}, **more)

    def test_a_regression_among_good_stacks_fails(self):
        results = [self.result('a.rev'), self.result('b.rev', after='crashed (signal 11)'),
                   self.result('c.rev', saves=[stack_compat.Save('7.0', 'differs', True, {})])]
        self.assertEqual([stack_compat.regression(r) for r in results],
                         ['', 'this build cannot read it', 'saving it in format 7.0'])
        self.assertIn('#### `b.rev` (REGRESSION: this build cannot read it)', stack_compat.report(results, 't'))
        for bad in results[1:]:
            found = {'a.rev': results[0], 'b/c.rev': bad}
            # (named as on Linux on Windows too)
            with mock.patch.object(stack_compat, 'compare_stack', lambda before, after, stack, *_:
                                   found.get(os.path.relpath(stack, REPO).replace(os.sep, '/'), results[0])):
                for flags, status in (((), 0), (('--fail-on-regression',), 1), (('--fail-on-difference',), 1)):
                    self.assertEqual(self.run_with({}, *flags)[0], status, (bad['stack'], flags))

    def test_a_stack_neither_engine_reads_alike_is_no_difference(self):
        status, text = self.run_with(self.answers(('refused', 'x'), ('refused', 'x')))
        self.assertEqual(status, 2)  # nothing compared
        self.assertIn('read by neither engine, alike', text)

    def test_stacks_that_only_this_build_reads_take_one_line(self):
        results = [self.result('a.rev', before='crashed (signal 11)'), self.result('b.rev', before='refused')]
        text = stack_compat.report(results, 't')
        self.assertIn('2 read by this build and not by the release: `a.rev` (crashed (signal 11)), `b.rev` (refused).',
                      text)
        self.assertIn('2 stack files: 0 read by both engines', text)
        self.assertNotIn('not alike', text)
        self.assertNotIn('####', text)
        self.assertEqual([stack_compat.regression(r) for r in results], ['', ''])
        self.assertTrue(stack_compat.differs(results[0]))

    def test_every_format_is_saved_unless_told_otherwise(self):
        same = self.answers(('ok', DUMP), ('ok', DUMP))
        self.run_with(same)
        self.assertEqual(self.asked[0], ('a.rev', ['default', '2.4', '2.7', '5.5', '7.0', '8.0', '8.1']))
        self.run_with(same, '--formats', '7.0,8.1')
        self.assertEqual(self.asked[0], ('a.rev', ['7.0', '8.1']))
        self.run_with(same, '--formats', '')
        self.assertEqual(self.asked[0], ('a.rev', []))

    def test_the_engines_run_without_windows_unless_told_otherwise(self):
        same = self.answers(('ok', DUMP), ('ok', DUMP))
        self.run_with(same)
        self.assertEqual((self.program, self.options), ('LiveCode-Community', ['-ui']))
        # (on a desktop the IDE's engine does not run a script)
        self.run_with(same, '--screen')
        self.assertEqual((self.program, self.options), ('standalone-community', []))

    def test_the_stacks_that_the_older_engine_makes_are_compared_too(self):
        def make_stacks(engine, folder, timeout):
            self.maker = engine
            return [os.path.join(folder, 'everything, format 5.5.livecode')]
        after = DUMP.replace('prop textSize: 12', 'prop textSize: 13')
        with mock.patch.object(self, 'make_stacks', make_stacks):
            _, text = self.run_with(self.answers(('ok', DUMP), ('ok', after)))
            self.assertIn('5 stack files: 5 read by both engines', text)
            self.assertIn('#### `everything, format 5.5, made by the release`\n', text)
            self.assertIn(os.sep + 'before' + os.sep, self.maker[0])
            self.assertEqual(self.maker[1:], ['-ui'])
            # (after the repository's: when an engine fails with each of the
            # first, the others are not tried)
            self.assertEqual(self.asked[-1][0].rpartition(os.sep)[2], 'everything, format 5.5.livecode')

            _, text = self.run_with(self.answers(('ok', DUMP), ('ok', DUMP)), '--no-repo-stacks')
            self.assertIn('1 stack files: 1 read by both engines', text)
            _, text = self.run_with(self.answers(('ok', DUMP), ('ok', DUMP)), '--no-made-stacks')
            self.assertIn('4 stack files: 4 read by both engines', text)
            status, text = self.run_with({}, '--no-repo-stacks', '--no-made-stacks')
            self.assertEqual((status, text.strip()), (2, 'no stack files'))

    def test_an_engine_that_a_folder_does_not_have(self):
        with tempfile.TemporaryDirectory() as tmp:
            for screen, name in ((False, 'development engine .LiveCode-Community.'),
                                 (True, 'standalone engine .standalone-community.')):
                with self.assertRaisesRegex(SystemExit, 'no %s in ' % name):
                    stack_compat.engine_in(tmp, screen)
            for name in ('LiveCode-Community.exe', 'standalone-community.exe'):
                open(os.path.join(tmp, name), 'w').close()
            self.assertEqual(stack_compat.engine_in(tmp), os.path.join(os.path.abspath(tmp), 'LiveCode-Community.exe'))
            self.assertEqual(stack_compat.engine_in(tmp, True),
                             os.path.join(os.path.abspath(tmp), 'standalone-community.exe'))
            # (a file is taken as it is)
            self.assertEqual(stack_compat.engine_in(os.path.join(tmp, 'LiveCode-Community.exe'), True),
                             os.path.join(os.path.abspath(tmp), 'LiveCode-Community.exe'))

    def compare_all(self, outcome):
        """(the stacks of compare_all's results, what it said) for 45 stacks,
        with outcome(number) for the end of one"""
        tried = []

        def compare(stack):
            tried.append(stack)
            return self.result(stack, **outcome(stack))
        with mock.patch('sys.stderr') as err:
            results = stack_compat.compare_all(list(range(45)), compare, 1)
        self.assertEqual([r['stack'] for r in results], tried)
        return tried, ''.join(c.args[0] for c in err.write.call_args_list)

    def test_it_says_how_far_it_has_got(self):
        tried, said = self.compare_all(lambda stack: {})
        self.assertEqual(tried, list(range(45)))
        self.assertRegex(said, r'\A20 of 45 stacks, \d+ seconds\n40 of 45 stacks, \d+ seconds\n\Z')

    def test_an_engine_that_fails_with_each_is_not_tried_with_all(self):
        for side, name in (('before', 'the release'), ('after', 'this build')):
            for how in ('timed out', 'crashed (0xC000041D)', 'exit 1'):
                tried, said = self.compare_all(lambda stack: {side: how})
                self.assertEqual(tried, list(range(8)))
                self.assertEqual(said, '%s got to the end with none of the first 8 stacks (%s): the others are '
                                 'not tried\n' % (name, how))
        # one that it gets to the end with, or that the other does not, and
        # the rest are tried
        for good, how in ((0, 'ok'), (7, 'ok'), (3, 'refused')):
            tried, _ = self.compare_all(lambda stack: {'after': how if stack == good else 'timed out'})
            self.assertEqual(len(tried), 45)
        tried, _ = self.compare_all(lambda stack: {('before', 'after')[stack % 2]: 'timed out'})
        self.assertEqual(len(tried), 45)

    def test_stacks_that_are_left_out(self):
        self.run_with(self.answers(('ok', DUMP), ('ok', DUMP)), '--leave-out', 'b', '--leave-out', 'a.rev')
        self.assertEqual({stack.replace(os.sep, '/') for stack, _ in self.asked}, {'bb/e.rev'})

    def test_a_value_is_cut_to_where_it_differs(self):
        start = 'x' * 150
        self.assertEqual(stack_compat.short_pair('12', '13'), ('12', '13'))
        self.assertEqual(stack_compat.short_pair(start + '1', start + '2' * 200),
                         ('...' + 'x' * 20 + '1', '...' + 'x' * 20 + '2' * 80 + '...'))
        self.assertEqual(stack_compat.short_pair(None, start), ('(none)', 'x' * 100 + '...'))


class AgainstLiveCode(unittest.TestCase):
    """LiveCode 9.6.3's engine in the release's place"""

    def test_the_engine_is_that_of_the_builds_system_and_processor(self):
        for kind, arch, system in (('elf', 'x86', old_externals_check.LINUX), ('pe', 'x86', old_externals_check.WINDOWS)):
            with mock.patch.object(old_externals_check.binfmt, 'arch_of', lambda path: (kind, [arch])), \
                    mock.patch.object(old_externals_check, 'fetch_livecode', return_value='the engine') as fetch:
                self.assertEqual(stack_compat.livecode_engine('new', 'work', None), 'the engine')
            self.assertEqual(fetch.call_args.args, (system, arch, os.path.join('work', 'livecode'),
                                                    os.path.join('work', 'cache')))
        for kind, arch in (('macho', 'arm64'), ('elf', 'x86_64')):
            with mock.patch.object(old_externals_check.binfmt, 'arch_of', lambda path: (kind, [arch])), \
                    self.assertRaisesRegex(SystemExit, 'engine of LiveCode'):
                stack_compat.livecode_engine('new', 'work', None)

    def run_main(self, *flags):
        """main()'s report, with one stack of the repository and one that
        LiveCode made, which only LiveCode reads"""
        def compare(before, after, stack, work, timeout, formats, names):
            self.engines = before, after
            return {'stack': stack, 'before': 'ok', 'after': 'refused', 'differences': [], 'added': 0, 'objects': 0,
                    'scripts': 0, 'detail': '', 'same': 0, 'saves': [], 'unsaved': []}
        with tempfile.TemporaryDirectory() as build, mock.patch('sys.stdout') as out, \
                mock.patch.object(stack_compat, 'livecode_engine', return_value='old') as livecode, \
                mock.patch.object(stack_compat, 'repo_stacks', lambda: ['a.rev']), \
                mock.patch.object(stack_compat, 'make_stacks', lambda engine, folder, timeout:
                                  [os.path.join(folder, 'everything.livecode')]), \
                mock.patch.object(stack_compat, 'compare_stack', compare), \
                mock.patch.dict(os.environ, {'GITHUB_STEP_SUMMARY': ''}):
            for name in ('LiveCode-Community', 'standalone-community'):
                open(os.path.join(build, name), 'w').close()
            stack_compat.main(['--before-livecode', '--after', build] + list(flags))
        self.cache = livecode.call_args.args[2]
        return ''.join(c.args[0] for c in out.write.call_args_list)

    def test_on_windows_it_runs_as_on_a_desktop(self):
        # (without windows it saves random characters for the default font;
        # with them the build's engine for the IDE runs no script)
        for windows, engine, options in ((False, 'LiveCode-Community', ['-ui']), (True, 'standalone-community', [])):
            with mock.patch.object(stack_compat, 'WINDOWS', windows):
                self.run_main()
            old, new = self.engines
            self.assertEqual(old, ['old'] + options)
            self.assertEqual([os.path.basename(new[0])] + new[1:], [engine] + options)

    def test_the_report_names_it(self):
        text = self.run_main('--cache', 'kept')
        self.assertEqual(self.cache, 'kept')
        self.assertTrue(text.startswith('### Old stacks: LiveCode 9.6.3, then this build\n'), text[:80])
        self.assertEqual(text.count('- LiveCode 9.6.3: ok; this build: refused'), 2)
        self.assertIn('#### `everything, made by LiveCode 9.6.3` (REGRESSION', text)


class Made(unittest.TestCase):
    """The stacks that the older engine makes (stack-compat-make.livecodescript)"""

    def make(self, code, words=b'', files=()):
        """code: the exit status, or None for an engine that never ends"""
        def engine(command, env, timeout, cwd, **_):
            self.command, self.env = command, env
            for name in files:
                with open(os.path.join(cwd, name), 'wb') as f:
                    f.write(b'REVO8100')
            if code is None:
                raise subprocess.TimeoutExpired(command, timeout)
            return subprocess.CompletedProcess(command, code, words)
        with tempfile.TemporaryDirectory() as temp, mock.patch.object(subprocess, 'run', engine), \
                mock.patch.dict(os.environ, {'DISPLAY': ':1'}):
            self.folder = os.path.join(temp, 'made')
            return [os.path.relpath(p, self.folder) for p in stack_compat.make_stacks(['engine', '-ui'], self.folder, 10)]

    def test_the_engine_makes_them_in_every_format(self):
        self.assertEqual(self.make(0, files=('b.mc', 'a, format 2.4.livecode', 'c.txt')),
                         ['a, format 2.4.livecode', 'b.mc'])
        self.assertEqual(self.command, ['engine', '-ui', stack_compat.MAKER.replace('\\', '/')])
        self.assertEqual(self.env['OXT_COMPAT_FORMATS'], '2.4,2.7,5.5,7.0,8.0,8.1')
        self.assertEqual(self.env['OXT_COMPAT_MAKE_IN'], self.folder.replace('\\', '/'))
        self.assertNotIn('DISPLAY', self.env)

    def test_an_engine_that_cannot_is_an_error(self):
        for code, words, said in ((2, b'MAKE format 2.4\nFATAL format 2.7: no\n', 'exit 2, FATAL format 2.7: no'),
                                  (-11, b'', 'crashed (signal 11)'), (None, b'', 'timed out')):
            with self.assertRaises(SystemExit) as raised:
                self.make(code, words)
            self.assertEqual(str(raised.exception),
                             'engine could not make the stacks of stack-compat-make.livecodescript: ' + said)

    def test_the_script_has_what_it_uses(self):
        script = read(stack_compat.MAKER)
        self.assertLess(script.index('set the lockMessages to true'), script.index('start using'))
        used = re.findall(r'tLibraries & "/([^"]+)"', script)
        self.assertEqual(len(used), 2)
        for name in used:
            self.assertTrue(os.path.isfile(os.path.join(stack_compat.MAKER_LIBRARIES, name)), name)


class Corpus(unittest.TestCase):
    def test_stack_files_are_known_by_their_first_bytes(self):
        with tempfile.TemporaryDirectory() as tmp:
            files = {'new.livecode': b'REVO8100\x00...', 'old.rev': b'#!/bin/sh\n# MetaCard 2.4 stack\n',
                     'script.livecode': b'script "x"\non a\nend a\n', 'hc.stack': b'\x00\x00\x08\x00STAK....',
                     'notes.rev': b'just text', 'binary.mc': b'\x00\x01MacBinary'}
            for name, data in files.items():
                with open(os.path.join(tmp, name), 'wb') as f:
                    f.write(data)
            found = sorted(os.path.basename(p) for p in stack_compat.corpus_stacks(tmp))
        self.assertEqual(found, ['hc.stack', 'new.livecode', 'old.rev', 'script.livecode'])

    def test_the_repository_has_stacks_of_every_age(self):
        stacks = stack_compat.repo_stacks()
        heads = set()
        for p in stacks:
            with open(os.path.join(REPO, p), 'rb') as f:
                heads.add(f.read(8))
        for version in (b'REVO2700', b'REVO5500', b'REVO7000', b'REVO8100'):
            self.assertIn(version, heads)
        self.assertTrue(any(h.startswith(b'#!') for h in heads), 'a MetaCard-era stack')
        self.assertGreater(len(stacks), 200)


class Workflow(unittest.TestCase):
    def test_build_linux_compares_the_old_stacks_on_x86_64(self):
        text = read(os.path.join(REPO, '.github', 'workflows', 'build-linux.yml'))
        start = text.index('- name: Old stacks, the newest release and this build\n')
        step = text[start:text.index('\n\n', start)]
        self.assertIn("if: matrix.arch == 'x86_64'", step)
        self.assertIn('python3 tools/ci/stack_compat.py --before "$RELEASE_BIN" --after "linux-$ARCH-bin"', step)
        self.assertIn('--fail-on-regression', step)
        # the release: a release, not a nightly, found before
        release = text.index('- name: The newest release\n')
        rstep = text[release:text.index('\n\n', release)]
        # (fetch_newest_release.py takes only tags like v1.2.3: no nightly;
        # test_fetch_newest_release.py holds that)
        self.assertIn('python3 tools/ci/fetch_newest_release.py', rstep)
        # (on ARM too, for the names that a build exports)
        self.assertIn('--suffix="-linux-$ARCH-binaries.tar.xz"', rstep)
        self.assertIn('echo "RELEASE_BIN=$bin" >> "$GITHUB_ENV"', rstep)
        self.assertLess(text.index('- name: IDE tests\n'), release)
        self.assertLess(release, start)

    def test_the_engine_tests_run_on_the_release_too_and_are_compared(self):
        text = read(os.path.join(REPO, '.github', 'workflows', 'build-linux.yml'))
        self.assertIn('--log engine-tests.log\n          --output engine-tests-output.txt', text)
        start = text.index('- name: Engine tests, the newest release and this build\n')
        step = text[start:text.index('\n\n', start)]
        # only this build's results decide the job
        self.assertIn('continue-on-error: true', step)
        self.assertIn('python3 tools/ci/run_engine_tests.py --bin "$RELEASE_BIN" --jobs 4', step)
        # the release hangs in the tests of hangs that were fixed since, each
        # until its time is up: 40 of them fit into the step, four at a time
        # and beside the other tests (seven were enough for it to run out of
        # time when each had 300 s)
        seconds = int(re.search(r' --timeout (\d+) ', step).group(1))
        minutes = int(re.search(r'timeout-minutes: (\d+)\n', step).group(1))
        self.assertLessEqual(40 / 4 * seconds, (minutes - 5) * 60)
        self.assertIn('python3 tools/ci/compare_test_output.py release-engine-tests-output.txt '
                      'engine-tests-output.txt', step)


class Probe(unittest.TestCase):
    def test_the_probe_never_runs_a_stacks_handlers(self):
        probe = read(stack_compat.PROBE)
        self.assertIn('set the lockMessages to true', probe)
        for word in ('go stack', 'open stack', 'send ', 'dispatch '):
            self.assertNotIn(word, probe.lower())

    def test_it_never_saves_over_the_stacks_file(self):
        code = [line.strip() for line in read(stack_compat.PROBE).splitlines() if not line.strip().startswith('--')]
        saves = [line for line in code if 'save stack' in line]
        self.assertEqual(saves, ['save stack pName as tFile', 'save stack pName as tFile with format tFormat'])
        self.assertIn('put pFolder & "/" & tFormat & ".livecode" into tFile', code)

    def test_it_uses_the_dump_the_patch_tool_uses(self):
        self.assertTrue(os.path.isfile(stack_compat.DUMPER))
        self.assertIn('function ideStackDumpLabel', read(stack_compat.DUMPER))
        self.assertIn('ideStackDumpLabel(pObject)', read(stack_compat.PROBE))


if __name__ == '__main__':
    unittest.main()
