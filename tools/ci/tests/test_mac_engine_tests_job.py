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

"""The macOS engine tests in a job of their own (build-macos.yml,
2026-12-09): they ran at the end of each build job (9 minutes on Apple
silicon, 17 on Intel) and the package waited for them. Now "Engine tests
mac-<arch>" runs them on the build's artifact beside the package, and
"Build mac-<arch>", the check pull requests need, is build-done, which
fails unless the build and the engine tests passed.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import shutil
import subprocess
import unittest

import yaml

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
WORKFLOW = os.path.join(REPO, '.github', 'workflows', 'build-macos.yml')


def load():
    with open(WORKFLOW, encoding='utf-8') as f:
        return yaml.safe_load(f)


class TheEngineTestsJob(unittest.TestCase):
    def setUp(self):
        self.jobs = load()['jobs']

    def step(self, job, name):
        found = [s for s in self.jobs[job]['steps'] if s.get('name') == name]
        self.assertEqual(len(found), 1, name)
        return found[0]

    def test_the_build_no_longer_runs_them_and_the_package_does_not_wait(self):
        names = [s.get('name') for s in self.jobs['build']['steps']]
        self.assertNotIn('Engine tests', names)
        self.assertIn('Upload the build products', names)
        self.assertNotIn('engine-tests', self.jobs['package']['needs'])
        self.assertNotIn('build-done', self.jobs['package']['needs'])

    def test_they_run_as_before_on_each_architecture(self):
        job = self.jobs['engine-tests']
        self.assertEqual(job['needs'], ['gate', 'build'])
        # Every architecture the build makes
        arch = lambda j: sorted((e['arch'], e['runner']) for e in j['strategy']['matrix']['include'])
        self.assertEqual(arch(job), arch(self.jobs['build']))
        run = self.step('engine-tests', 'Engine tests')
        # (--on-screen: with the tests that need windows)
        self.assertEqual(run['run'], 'python3 tools/ci/run_engine_tests.py --bin _build/mac/Release --jobs 4 '
                                     '--on-screen --log engine-tests.log')
        got = self.step('engine-tests', 'Download the build products')['with']['name']
        upload = self.step('build', 'Upload the build products')['with']['name']
        self.assertEqual(got, upload)
        self.assertIn('tar -C _build/mac -xJf', self.step('engine-tests', 'Extract the build products')['run'])

    def test_the_required_check_needs_both(self):
        done = self.jobs['build-done']
        self.assertEqual(done['name'], 'Build mac-${{ matrix.arch }}')
        self.assertNotEqual(self.jobs['build']['name'], done['name'])
        self.assertTrue(done['if'].startswith('${{ !cancelled()'))
        self.assertEqual(sorted(done['needs']), ['build', 'engine-tests', 'gate'])
        self.assertEqual(sorted(done['strategy']['matrix']['arch']), ['arm64', 'x86_64'])
        run = self.step('build-done', 'Check the build and its engine tests')
        # The step runs in bash on a Linux runner; on Windows, bash on PATH is WSL's
        if os.name != 'posix' or not shutil.which('bash'):
            return
        for build, tests, code in (('success', 'success', 0), ('success', 'failure', 1),
                                   ('success', 'skipped', 1), ('failure', 'success', 1),
                                   ('cancelled', 'skipped', 1)):
            p = subprocess.run(['bash', '-e', '-c', run['run']], env=dict(os.environ, BUILD=build, TESTS=tests),
                               capture_output=True, text=True)
            self.assertEqual(p.returncode, code, (build, tests, p.stdout))


if __name__ == '__main__':
    unittest.main()
