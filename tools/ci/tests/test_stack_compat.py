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

"""tools/ci/stack_compat.py: old stacks read by the newest release and by a
new build, compared. These tests use dumps written by hand in the form
tools/oxt/ide-stack-dump.livecodescript and tools/ci/stack-compat.livecodescript
write; the real engines run in build-linux.yml.

  python3 -m unittest discover -s tools/ci/tests
"""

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

import stack_compat  # noqa: E402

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

    def read(self, code, dump=''):
        def engine(command, env, **_):
            if dump:
                with open(env['OXT_COMPAT_OUT'], 'w', encoding='utf-8') as f:
                    f.write(dump)
            return subprocess.CompletedProcess(command, code, b'some words')
        with tempfile.TemporaryDirectory() as temp, mock.patch.object(subprocess, 'run', engine):
            return stack_compat.read_stack('engine', 'a.rev', os.path.join(temp, 'out.txt'), 10)

    def test_read_and_refused(self):
        self.assertEqual(self.read(0, DUMP), ('ok', DUMP))
        self.assertEqual(self.read(2, 'FATAL stack is corrupted\n'), ('refused', 'stack is corrupted'))

    def test_a_crash_is_named_as_the_system_names_it(self):
        self.assertEqual(self.read(-11), ('crashed (signal 11)', ''))
        self.assertEqual(self.read(139), ('crashed (signal 11)', ''))
        self.assertEqual(self.read(3221225477), ('crashed (0xC0000005)', ''))

    def test_another_exit(self):
        self.assertEqual(self.read(3), ('exit 3', 'some words'))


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


class Outcomes(unittest.TestCase):
    """compare_stack and main, with the engines' answers made up"""

    def run_with(self, answers, *flags):
        """answers: {engine: (status, text)} for every stack"""
        def fake_read(engine, stack, out_file, timeout):
            return answers[engine]
        with tempfile.TemporaryDirectory() as tmp:
            for side in ('before', 'after'):
                os.makedirs(os.path.join(tmp, side))
                open(os.path.join(tmp, side, 'LiveCode-Community'), 'w').close()
            with mock.patch.object(stack_compat, 'read_stack', fake_read), \
                    mock.patch.object(stack_compat, 'repo_stacks', lambda: ['a.rev']), \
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
                return before if os.sep + 'before' + os.sep in engine else after
        return Answers()

    def test_the_same_passes(self):
        status, text = self.run_with(self.answers(('ok', DUMP), ('ok', DUMP)), '--fail-on-regression')
        self.assertEqual(status, 0)
        self.assertIn('Every stack reads the same in both engines.', text)

    def test_a_difference_is_reported_and_fails_only_when_asked(self):
        after = DUMP.replace('prop textSize: 12', 'prop textSize: 13')
        status, text = self.run_with(self.answers(('ok', DUMP), ('ok', after)), '--fail-on-regression')
        self.assertEqual(status, 0)
        self.assertIn('`prop textSize`: `12` -> `13`', text)
        status, _ = self.run_with(self.answers(('ok', DUMP), ('ok', after)), '--fail-on-difference')
        self.assertEqual(status, 1)

    def test_a_stack_this_build_cannot_read_is_a_regression(self):
        for after in (('crashed (signal 11)', ''), ('refused', 'stack is corrupted'), ('timed out', '')):
            # (and nothing was compared, which is 2 without it)
            status, text = self.run_with(self.answers(('ok', DUMP), after), '--fail-on-regression')
            self.assertEqual(status, 2, after)
            self.assertIn('REGRESSION', text)

    def test_a_regression_among_good_stacks_fails(self):
        results = [{'stack': 'a', 'before': 'ok', 'after': 'ok', 'differences': [], 'added': 0,
                    'objects': 3, 'scripts': 2, 'detail': ''},
                   {'stack': 'b', 'before': 'ok', 'after': 'crashed (signal 11)', 'differences': [],
                    'added': 0, 'objects': 0, 'scripts': 0, 'detail': 'release: ok; this build: crashed'}]
        self.assertTrue(stack_compat.regressed(results[1]))
        self.assertFalse(stack_compat.regressed(results[0]))
        self.assertIn('(REGRESSION: this build cannot read it)', stack_compat.report(results, 't'))

    def test_a_stack_neither_engine_reads_alike_is_no_difference(self):
        status, text = self.run_with(self.answers(('refused', 'x'), ('refused', 'x')))
        self.assertEqual(status, 2)  # nothing compared
        self.assertIn('read by neither engine, alike', text)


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
        for word in ('go stack', 'open stack', 'save stack', 'send ', 'dispatch '):
            self.assertNotIn(word, probe.lower())

    def test_it_uses_the_dump_the_patch_tool_uses(self):
        self.assertTrue(os.path.isfile(stack_compat.DUMPER))
        self.assertIn('function ideStackDumpLabel', read(stack_compat.DUMPER))
        self.assertIn('ideStackDumpLabel(pObject)', read(stack_compat.PROBE))


if __name__ == '__main__':
    unittest.main()
