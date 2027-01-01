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

"""The Windows build is compared with the newest release, and with externals
that were made before it (.github/workflows/build-windows.yml).

What the comparisons are, their own tests hold (test_binary_compare.py,
test_stack_compat.py, test_drawing_diff.py, test_drawing_diff_printer.py,
test_old_externals_check.py).
Here: that every Windows build runs them, the release as "before" and the
build as "after", and that a difference cannot pass.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import sys
import unittest

import yaml

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, CI)

import binary_compare  # noqa: E402

RELEASE = 'The newest release'
COMPARED = {
    'Exported names, the newest release and this build':
        'tools/ci/binary_compare.py --before "$env:RELEASE_BIN" --after win-x86_64-bin ',
    'Old stacks, the newest release and this build':
        'tools/ci/stack_compat.py --before "$env:RELEASE_BIN" --after win-x86_64-bin ',
}
DRAWING = 'Drawing diff with the newest release'
PRINTED = 'Printed cards, the newest release and this build'
EXTERNALS = 'Old externals'
LIVECODE = 'Old stacks, LiveCode 9.6.3 and this build'


def jobs(workflow):
    with open(os.path.join(REPO, '.github', 'workflows', workflow), encoding='utf-8') as f:
        return yaml.safe_load(f)['jobs']


def steps(job):
    """The steps of a job of build-windows.yml, by name, in order."""
    return dict((s['name'], s) for s in jobs('build-windows.yml')[job]['steps'])


def linux_step(name):
    """The step of that name in build-linux.yml, from the first job with one."""
    return next(s for job in jobs('build-linux.yml').values() for s in job.get('steps', ()) if s.get('name') == name)


class WithTheRelease(unittest.TestCase):
    def setUp(self):
        self.steps = steps('build')

    def test_the_releases_are_those_that_linux_compares_with(self):
        self.assertEqual(self.steps[RELEASE]['env'], linux_step(RELEASE)['env'])
        self.assertEqual(self.steps[DRAWING]['env'], linux_step(DRAWING)['env'])

    def test_the_release_is_unpacked_for_the_steps_after_it(self):
        step = self.steps[RELEASE]
        self.assertIn('tools/ci/fetch_newest_release.py --repo $env:REPO --suffix=-win-x86_64-binaries.zip', step['run'])
        self.assertIn('"bin=$($engine.DirectoryName)"', step['run'])

    def test_no_release_is_a_failure(self):
        self.assertIn('if (-not $found) { throw ', self.steps[RELEASE]['run'])
        self.assertNotIn('continue-on-error', self.steps[RELEASE])
        self.assertIn('if (-not $found) { throw ', self.steps[DRAWING]['run'])

    def test_every_comparison_runs_with_the_release_first(self):
        for name, command in COMPARED.items():
            step = self.steps[name]
            self.assertIn(command, step['run'], name)
            self.assertEqual(step['env'], {'RELEASE_BIN': '${{ steps.release.outputs.bin }}'}, name)
            self.assertEqual(self.steps[RELEASE]['id'], 'release')

    def test_a_difference_cannot_pass(self):
        for name in COMPARED:
            step = self.steps[name]
            self.assertNotIn('continue-on-error', step, name)
            # The comparison's exit status is the step's: it is all there is
            self.assertEqual(len(step['run'].strip().splitlines()), 1, name)
        self.assertIn(' --fail-on-missing', self.steps['Exported names, the newest release and this build']['run'])
        self.assertIn(' --fail-on-regression', self.steps['Old stacks, the newest release and this build']['run'])

    def test_a_drawing_that_differs_cannot_pass(self):
        step = self.steps[DRAWING]
        self.assertNotIn('continue-on-error', step)
        compare, end = step['run'].strip().splitlines()[-2:]
        self.assertIn('tools/ci/drawing_diff.py check --old $old.FullName '
                      '--new win-x86_64-bin\\standalone-community.exe ', compare)
        self.assertEqual(end, 'exit $LASTEXITCODE')

    def test_one_that_fails_does_not_keep_the_others_from_running(self):
        for name in COMPARED:
            self.assertEqual(self.steps[name]['if'], "${{ !cancelled() && steps.release.outcome == 'success' }}", name)
        for name in (RELEASE, DRAWING):
            self.assertEqual(self.steps[name]['if'], "${{ !cancelled() && steps.upload.outcome == 'success' }}", name)

    def test_the_build_is_there_to_look_at_when_one_fails(self):
        order = list(self.steps)
        for name in [RELEASE, DRAWING, EXTERNALS] + list(COMPARED):
            self.assertLess(order.index('Upload packages'), order.index(name))
            self.assertLess(order.index(name), order.index('Upload logs'))
        self.assertIn('--out "$env:RUNNER_TEMP\\build-logs\\drawing-diff"', self.steps[DRAWING]['run'])

    def test_the_cards_on_paper_are_compared_with_the_same_release(self):
        """Whether or not those on the screen are the same."""
        drawing, step = self.steps[DRAWING], self.steps[PRINTED]
        self.assertEqual(drawing['id'], 'drawing')
        self.assertIn('"release=$($old.FullName)" | Out-File -FilePath $env:GITHUB_OUTPUT ',
                      drawing['run'][:drawing['run'].index('drawing_diff.py')])
        self.assertEqual(step['env'], {'RELEASE': '${{ steps.drawing.outputs.release }}'})
        self.assertEqual(step['if'], "${{ !cancelled() && steps.drawing.outputs.release != '' }}")
        self.assertIn('tools/ci/drawing_diff_printer.py check --old "$env:RELEASE" '
                      '--new win-x86_64-bin\\standalone-community.exe ', step['run'])
        self.assertNotIn('continue-on-error', step)
        self.assertEqual(len(step['run'].strip().splitlines()), 1)
        order = list(self.steps)
        self.assertLess(order.index(DRAWING), order.index(PRINTED))
        self.assertLess(order.index(PRINTED), order.index('Upload logs'))

    def test_what_was_changed_on_purpose_is_in_one_list(self):
        for name in (DRAWING, PRINTED):
            self.assertIn(' --changed tools/ci/drawing-changed-windows.txt ', self.steps[name]['run'])


class OldExternals(unittest.TestCase):
    def test_both_architectures_load_them(self):
        for job, folder in (('build', 'win-x86_64-bin'), ('build-x86', 'win-x86-bin')):
            found = steps(job)
            step = found[EXTERNALS]
            command, _, cache = step['run'].partition(' --cache ')
            self.assertEqual(command, 'python tools/ci/old_externals_check.py --bin %s '
                                      '--out "$env:RUNNER_TEMP\\build-logs\\old-externals"' % folder)
            # (the package with LiveCode's is for the step after it too)
            self.assertEqual(cache, '"$env:RUNNER_TEMP\\livecode"' if job == 'build-x86' else '')
            self.assertEqual(step['if'], "${{ !cancelled() && steps.upload.outcome == 'success' }}")
            self.assertNotIn('continue-on-error', step)
            self.assertIn('upload', [s.get('id') for s in found.values()])


class WithLiveCode(unittest.TestCase):
    """The 32-bit builds, compared with LiveCode 9.6.3: there is no other
    engine of it here (tools/ci/old_externals_check.py)."""

    def test_the_32_bit_builds_read_and_save_old_stacks_as_it_does(self):
        linux = {s.get('name'): s for s in jobs('build-linux.yml')['build-x86']['steps']}
        windows = steps('build-x86')
        for found, build, cache in ((linux, 'linux-x86-bin', '$RUNNER_TEMP/livecode'),
                                    (windows, 'win-x86-bin', '$env:RUNNER_TEMP\\livecode')):
            step = found[LIVECODE]
            command = ' '.join(step['run'].replace('\\\n', ' ').split())
            self.assertIn('tools/ci/stack_compat.py --before-livecode --cache "%s" --after %s ' % (cache, build), command)
            self.assertIn(' --fail-on-regression', command)
            self.assertNotIn('continue-on-error', step)
            # every format, and all but the stacks that LiveCode cannot be
            # compared on
            self.assertNotIn('--formats', command)
            left_out = re.findall(r'--leave-out (\S+)', command)
            self.assertEqual(left_out, ['tests/lcs-input-files/damaged-stacks', 'tests/lcs-input-files/hypercard'])
            for folder in left_out:
                self.assertTrue(os.path.isdir(os.path.join(REPO, folder)), folder)
            # the package is downloaded once
            self.assertIn('--cache "%s"' % cache, found[EXTERNALS]['run'])
            order = list(found)
            self.assertLess(order.index(EXTERNALS), order.index(LIVECODE))
        self.assertEqual(windows[LIVECODE]['if'], "${{ !cancelled() && steps.upload.outcome == 'success' }}")


class RemovedExports(unittest.TestCase):
    PATH = os.path.join(CI, 'removed-exports.txt')

    def test_the_step_reads_the_list(self):
        self.assertIn(' --removed tools/ci/removed-exports.txt ',
                      steps('build')['Exported names, the newest release and this build']['run'])
        binary_compare.read_removed(self.PATH)

    def test_every_entry_says_why(self):
        with open(self.PATH, encoding='utf-8') as f:
            for line in f.read().splitlines():
                if line.strip() and not line.startswith('#'):
                    self.assertRegex(line, r'^\S+ +# \S.{10,}$')

    def test_no_entry_lets_everything_go(self):
        for entry in binary_compare.read_removed(self.PATH):
            self.assertRegex(re.sub(r'[*?]', '', entry), r'\w{4}', entry)


if __name__ == '__main__':
    unittest.main()
