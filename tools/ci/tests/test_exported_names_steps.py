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

"""Every build is compared with the newest release's exported names
(tools/ci/binary_compare.py), whatever it is made for.

What the comparison is, test_binary_compare.py holds, and what else the
Windows build is compared by, test_windows_comparisons.py. Here: that each
job of the build workflows that makes an engine gets the release's files of
the same platform and compares its own with them, and that a name that is
gone cannot pass.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import unittest

import yaml

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
WORKFLOWS = os.path.join(REPO, '.github', 'workflows')
RELEASE = 'The newest release'
COMPARED = 'Exported names, the newest release and this build'

# (workflow, job): the end of the name of the release's file, and the
# command's two folders with what else it is told
BUILDS = {
    ('build-windows.yml', 'build'): (
        '-win-x86_64-binaries.zip', '--before "$env:RELEASE_BIN" --after win-x86_64-bin'),
    ('build-windows.yml', 'build-x86'): (
        '-runtime-windows-x86-32.zip', '--before "$env:RELEASE_BIN" --after win-x86-bin --runtime'),
    ('build-linux.yml', 'build'): (
        '"-linux-$ARCH-binaries.tar.xz"', '--before "$RELEASE_BIN" --after "linux-$ARCH-bin"'),
    ('build-linux.yml', 'build-x86'): (
        '-runtime-linux-x86-32.zip', '--before "$RUNNER_TEMP/newest-release" --after linux-x86-bin --runtime'),
    ('linux-gtk3.yml', 'build'): (
        '"-linux-$ARCH-binaries.tar.xz"', '--before "$RELEASE_BIN" --after "linux-$ARCH-gtk3-bin"'),
    ('build-macos.yml', 'engine-tests'): (
        '-mac-universal-binaries.tar.xz',
        '--before "$RUNNER_TEMP/newest-release/Release" --after _build/mac/Release --processor "$ARCH"'),
}
REST = ' --title "%s" --removed tools/ci/removed-exports.txt --fail-on-missing' % COMPARED


def jobs(workflow):
    with open(os.path.join(WORKFLOWS, workflow), encoding='utf-8') as f:
        return yaml.safe_load(f)['jobs']


class EveryBuild(unittest.TestCase):
    def steps(self):
        for (workflow, job), told in sorted(BUILDS.items()):
            with self.subTest(workflow=workflow, job=job):
                yield (dict((s.get('name'), s) for s in jobs(workflow)[job]['steps']),) + told

    def test_it_gets_the_release_for_its_platform(self):
        for steps, suffix, _ in self.steps():
            step = steps[RELEASE]
            self.assertIn('tools/ci/fetch_newest_release.py --repo ', step['run'])
            self.assertIn(' --suffix=%s ' % suffix, step['run'])
            self.assertEqual(step['env'], {'GH_TOKEN': '${{ github.token }}',
                                           'REPO': 'SethMorrowSoftware/beyond-experimental'})
            # On every processor that the job builds for
            self.assertNotIn('matrix.', step.get('if', ''))

    def test_it_is_compared_with_it(self):
        for steps, _, folders in self.steps():
            step = steps[COMPARED]
            self.assertIn(step['run'].split()[0], ('python', 'python3'))
            self.assertEqual(step['run'].split(None, 1)[1].strip(), 'tools/ci/binary_compare.py ' + folders + REST)
            self.assertNotIn('continue-on-error', step)
            self.assertNotIn('matrix.', step.get('if', ''))
            order = list(steps)
            self.assertLess(order.index(RELEASE), order.index(COMPARED))

    def test_no_build_is_forgotten(self):
        """A build is what the step "Engine tests" tests."""
        tested = set()
        for workflow in ('build-windows.yml', 'build-linux.yml', 'build-macos.yml', 'linux-gtk3.yml'):
            for job, what in jobs(workflow).items():
                if any(s.get('name') == 'Engine tests' for s in what.get('steps', ())):
                    tested.add((workflow, job))
        self.assertEqual(tested, set(BUILDS))


if __name__ == '__main__':
    unittest.main()
