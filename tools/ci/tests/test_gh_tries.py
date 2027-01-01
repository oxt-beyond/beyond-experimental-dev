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

"""tools/ci/gh-tries.sh: what the network loses of a release is asked for
again, and an answer stays one. And each step that takes a release reads it."""

import glob
import os
import re
import shutil
import subprocess
import tempfile
import unittest

import yaml

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
BASH = None if os.name == 'nt' else shutil.which('bash')

# A GitHub CLI that says what it was asked, and fails as often as it is told
FAKE = '''#!/bin/bash
echo "$*" >> "$FAKE/asked"
n=$(wc -l < "$FAKE/asked")
if [ "$n" -le "$FAIL" ]; then echo "half of it"; echo "$SAYS" >&2; exit 1; fi
echo "the answer"
'''


@unittest.skipUnless(BASH, 'bash is not here')
class AskedAgain(unittest.TestCase):

    def setUp(self):
        self.dir = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.dir)
        with open(os.path.join(self.dir, 'gh'), 'w') as f:
            f.write(FAKE)
        os.chmod(os.path.join(self.dir, 'gh'), 0o755)

    def run_step(self, script, fail=0, says='read tcp 10.0.0.1:1->2.3.4.5:443: read: connection reset by peer', **more):
        """As GitHub runs a step's script"""
        env = dict(os.environ, PATH=self.dir + os.pathsep + os.environ['PATH'], FAKE=self.dir, FAIL=str(fail),
                   SAYS=says, GH_WAIT='0', TMPDIR=self.dir, **more)
        done = subprocess.run([BASH, '--noprofile', '--norc', '-e', '-o', 'pipefail', '-c',
                               '. tools/ci/gh-tries.sh\n' + script], cwd=REPO, env=env,
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE, universal_newlines=True, timeout=60)
        try:
            with open(os.path.join(self.dir, 'asked')) as f:
                asked = f.read().splitlines()
        except OSError:
            asked = []
        # nothing is left behind
        self.assertEqual(sorted(set(os.listdir(self.dir)) - {'asked'}), ['gh'])
        return done, asked

    def test_what_works_is_asked_for_once(self):
        done, asked = self.run_step('gh release download "v1" --repo a/b --dir "x y"')
        self.assertEqual((done.returncode, done.stdout, done.stderr), (0, 'the answer\n', ''))
        self.assertEqual(asked, ['release download v1 --repo a/b --dir x y'])

    def test_a_connection_that_breaks_off(self):
        done, asked = self.run_step('gh release download v1 --dir x\necho "and on"', fail=2)
        self.assertEqual((done.returncode, done.stdout), (0, 'the answer\nand on\n'))
        # what came of the file until then is written over
        self.assertEqual(asked, ['release download v1 --dir x'] + 2 * ['release download v1 --dir x --clobber'])
        self.assertEqual(done.stderr.count('connection reset by peer'), 2)
        self.assertIn('gh release download (try 2 of 5) ended with status 1. Once more in 0 seconds', done.stderr)

    def test_the_list_says_one_thing_once(self):
        done, asked = self.run_step('tag=$(gh release list --limit 30 | head -n 1)\necho "[$tag]"', fail=3)
        self.assertEqual((done.returncode, done.stdout), (0, '[the answer]\n'))
        self.assertEqual(asked, 4 * ['release list --limit 30'])

    def test_an_answer_is_not_asked_for_again(self):
        for says in ('no assets match the file pattern', 'release not found', 'HTTP 404: Not Found (https://x)',
                     'HTTP 401: Bad credentials', 'HTTP 403: API rate limit exceeded'):
            with self.subTest(says):
                if os.path.exists(os.path.join(self.dir, 'asked')):
                    os.remove(os.path.join(self.dir, 'asked'))
                done, asked = self.run_step('if gh release download v1; then echo yes; else echo "no $?"; fi',
                                            fail=9, says=says)
                self.assertEqual((done.returncode, done.stdout), (0, 'half of it\nno 1\n'))
                self.assertEqual(len(asked), 1)

    def test_the_server_is_busy(self):
        for says in ('HTTP 502: Bad Gateway', 'HTTP 429: Too Many Requests', 'HTTP 408: Request Timeout'):
            with self.subTest(says):
                if os.path.exists(os.path.join(self.dir, 'asked')):
                    os.remove(os.path.join(self.dir, 'asked'))
                done, asked = self.run_step('gh release view v1', fail=1, says=says)
                self.assertEqual((done.returncode, done.stdout, len(asked)), (0, 'the answer\n', 2))

    def test_no_network_at_all_ends_the_step(self):
        done, asked = self.run_step('gh release download v1\necho "never"', fail=99, GH_TRIES='3')
        self.assertEqual(done.returncode, 1)
        self.assertNotIn('never', done.stdout)
        self.assertEqual(len(asked), 3)

    def test_everything_else_goes_straight_to_it(self):
        # (what goes to another program piece by piece can't be taken back, and what changes something is done once)
        for command in ('gh api repos/a/b', 'gh release upload v1 x', 'gh release create v1',
                        'gh release download v1 --output - | cat', 'gh release download v1 -O -', 'gh'):
            with self.subTest(command):
                if os.path.exists(os.path.join(self.dir, 'asked')):
                    os.remove(os.path.join(self.dir, 'asked'))
                done, asked = self.run_step(command, fail=1)
                self.assertEqual((done.returncode, done.stdout, len(asked)), (1, 'half of it\n', 1))

    def test_it_reads_with_unset_variables_as_errors(self):
        done, _ = self.run_step('set -u\ngh release list')
        self.assertEqual((done.returncode, done.stdout), (0, 'the answer\n'))


class EveryStepReadsIt(unittest.TestCase):

    def test_the_steps_that_take_a_release(self):
        found = 0
        for path in sorted(glob.glob(os.path.join(REPO, '.github', 'workflows', '*.yml'))):
            with open(path, encoding='utf-8') as f:
                jobs = yaml.safe_load(f)['jobs']
            for name, job in jobs.items():
                here = False
                for step in job.get('steps', ()):
                    if str(step.get('uses', '')).startswith('actions/checkout') and 'path' not in step.get('with', {}):
                        here = True
                    lines = [x.strip() for x in str(step.get('run', '')).split('\n') if not x.strip().startswith('#')]
                    script = '\n'.join(lines)
                    # (a job without the repository's files has no such file to read)
                    if not here or not re.search(r'\bgh release (list|download)\b', script):
                        continue
                    found += 1
                    where = '%s, %s: %s' % (os.path.basename(path), name, step.get('name'))
                    self.assertEqual(lines[0], '. tools/ci/gh-tries.sh', where)
        self.assertGreater(found, 30)


if __name__ == '__main__':
    unittest.main()
