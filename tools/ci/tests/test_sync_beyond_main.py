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

"""tools/ci/sync_beyond_main.py: the merge of OXT-Beyond's main into
Experimental, run on throwaway repositories.

The baseline conflict below is the one the hand-made sync of 15 December
2026 met in tools/ci/android-tests-baseline-9.6.3.txt: Experimental's
constant-expression entries and Beyond's repeat-sequence entries at the
same place.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import shutil
import stat
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
REPO = os.path.dirname(REPO)
sys.path.insert(0, os.path.join(REPO, 'tools', 'ci'))

import sync_beyond_main as sync  # noqa: E402

BASELINE = 'tools/ci/android-tests-baseline-9.6.3.txt'
HEADER = '# Android test suite: tests known to fail.\n\n'
COMMON_A = 'lcs: core/chunks/cut: TestCutVar\n'
COMMON_Z = 'lcs: core/control/repeat: TestRepeatForEachChar\n'
OURS = ('lcs: core/constants/expressions: TestArrays  # new in beyond-experimental (#10)\n'
        'lcs: core/control/compiled-constants: TestCompiled  # new in beyond-experimental (#10)\n')
THEIRS = 'lcs: core/control/repeat-sequence: TestALongSequence  # anomaly 16449\n'


def git(cwd, *args):
    return subprocess.run(['git'] + list(args), cwd=cwd, check=True, text=True,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE).stdout


def write(root, path, text):
    full = os.path.join(root, path)
    os.makedirs(os.path.dirname(full) or root, exist_ok=True)
    with open(full, 'w', encoding='utf-8', newline='') as f:
        f.write(text)


def remove_tree(path):
    # git makes its object files read-only, and Windows will not delete a
    # read-only file: make every file writable first
    for root, dirs, files in os.walk(path):
        for name in files:
            os.chmod(os.path.join(root, name), stat.S_IWRITE | stat.S_IREAD)
    shutil.rmtree(path)


def read(path):
    with open(path, encoding='utf-8', newline='') as f:
        return f.read()


def commit(root, message, files):
    for path, text in files.items():
        write(root, path, text)
    git(root, 'add', '-A')
    git(root, 'commit', '-q', '-m', message)


class SettleBaseline(unittest.TestCase):

    def conflict(self, ours, theirs):
        return (HEADER + COMMON_A + '<<<<<<< HEAD\n' + ours + '=======\n' + theirs +
                '>>>>>>> beyond/main\n' + COMMON_Z)

    def test_both_sides_kept_sorted(self):
        got = sync.settle_baseline(self.conflict(THEIRS, OURS))
        self.assertEqual(got, HEADER + COMMON_A + OURS + THEIRS + COMMON_Z)

    def test_same_line_on_both_sides_once(self):
        got = sync.settle_baseline(self.conflict(OURS, OURS + THEIRS))
        self.assertEqual(got, HEADER + COMMON_A + OURS + THEIRS + COMMON_Z)

    def test_one_side_empty(self):
        got = sync.settle_baseline(self.conflict('', THEIRS))
        self.assertEqual(got, HEADER + COMMON_A + THEIRS + COMMON_Z)

    def test_no_conflict_unchanged(self):
        text = HEADER + COMMON_A + COMMON_Z
        self.assertEqual(sync.settle_baseline(text), text)

    def test_different_comment_on_each_side_is_a_persons_choice(self):
        with self.assertRaises(sync.Unresolved):
            sync.settle_baseline(self.conflict(
                'lcs: a: T  # one reason\n', 'lcs: a: T  # another reason\n'))

    def test_sometimes_mark_on_one_side_is_a_persons_choice(self):
        with self.assertRaises(sync.Unresolved):
            sync.settle_baseline(self.conflict('lcs: a: T\n', '? lcs: a: T\n'))

    def test_not_run_mark_on_one_side_is_a_persons_choice(self):
        # (android_tests.py's: prepare --engine leaves the test out)
        for other in ('lcs: a: T\n', '? lcs: a: T\n'):
            with self.subTest(other=other), self.assertRaises(sync.Unresolved):
                sync.settle_baseline(self.conflict(other, '- lcs: a: T\n'))

    def test_a_comment_line_is_a_persons_choice(self):
        with self.assertRaises(sync.Unresolved):
            sync.settle_baseline(self.conflict('# a new header\n', THEIRS))

    def test_a_blank_line_is_a_persons_choice(self):
        with self.assertRaises(sync.Unresolved):
            sync.settle_baseline(self.conflict('\n', THEIRS))


class Labels(unittest.TestCase):

    def test_through_the_newest_pull_request(self):
        commits = [('a' * 40, 'Engine: one (#753)'), ('b' * 40, 'Faster workers (#749)')]
        self.assertEqual(sync.through_label(commits), '#749')
        self.assertIn('through #749 into Experimental', sync.merge_message(commits))

    def test_a_commit_without_a_number_is_named_by_its_sha(self):
        self.assertEqual(sync.through_label([('0123456789' + 'a' * 30, 'Hand-made fix')]), '01234567')


class Merge(unittest.TestCase):
    """The merge on throwaway repositories: Beyond's main, and Experimental's
    main that has diverged from it."""

    def setUp(self):
        if not shutil.which('git'):
            self.skipTest('git is not installed')
        self.tmp = tempfile.mkdtemp()
        self.addCleanup(remove_tree, self.tmp)
        self.up = os.path.join(self.tmp, 'beyond')
        self.exp = os.path.join(self.tmp, 'experimental')
        for root in (self.up,):
            os.makedirs(root)
            git(root, 'init', '-q', '-b', 'main')
            self.identity(root)
        commit(self.up, 'Start (#1)', {BASELINE: HEADER + COMMON_A + COMMON_Z,
                                      'engine/a.cpp': 'one\n', 'engine/b.cpp': 'one\n'})
        git(self.tmp, 'clone', '-q', self.up, self.exp)
        self.identity(self.exp)
        self.cwd = os.getcwd()
        os.chdir(self.exp)
        self.addCleanup(os.chdir, self.cwd)

    def identity(self, root):
        git(root, 'config', 'user.name', 'Test')
        git(root, 'config', 'user.email', 'test@example.invalid')
        git(root, 'config', 'commit.gpgsign', 'false')

    def fetch_upstream(self):
        git(self.exp, 'fetch', '-q', self.up, '+refs/heads/main:' + sync.UPSTREAM_REF)
        return sync.upstream_commits('HEAD')

    def test_a_clean_merge(self):
        commit(self.exp, 'Experimental only (#10)', {'engine/a.cpp': 'two\n'})
        commit(self.up, 'Beyond fix (#753)', {'engine/b.cpp': 'two\n'})
        commit(self.up, 'Beyond faster (#749)', {'engine/c.cpp': 'new\n'})
        commits = self.fetch_upstream()
        self.assertEqual([s for _, s in commits], ['Beyond fix (#753)', 'Beyond faster (#749)'])
        self.assertEqual(sync.merge_upstream(commits), [])
        self.assertTrue(sync.is_ancestor(sync.UPSTREAM_REF, 'HEAD'))
        self.assertEqual(git(self.exp, 'log', '-1', '--format=%s'),
                         'Merge OXT-Beyond main through #749 into Experimental\n')
        self.assertEqual(read('engine/a.cpp'), 'two\n')
        self.assertEqual(read('engine/c.cpp'), 'new\n')

    def test_a_baseline_conflict_is_settled(self):
        commit(self.exp, 'Constant expressions (#10)', {BASELINE: HEADER + COMMON_A + OURS + COMMON_Z})
        commit(self.up, 'Repeat in key order (#748)', {BASELINE: HEADER + COMMON_A + THEIRS + COMMON_Z})
        commits = self.fetch_upstream()
        self.assertEqual(sync.merge_upstream(commits), [BASELINE])
        self.assertEqual(read(BASELINE), HEADER + COMMON_A + OURS + THEIRS + COMMON_Z)
        self.assertEqual(git(self.exp, 'status', '--porcelain'), '')
        self.assertIn(BASELINE, git(self.exp, 'log', '-1', '--format=%B'))
        self.assertTrue(sync.is_ancestor(sync.UPSTREAM_REF, 'HEAD'))

    def test_any_other_conflict_stops_with_nothing_changed(self):
        commit(self.exp, 'Experimental (#10)', {'engine/a.cpp': 'ours\n',
                                                BASELINE: HEADER + COMMON_A + OURS + COMMON_Z})
        commit(self.up, 'Beyond (#753)', {'engine/a.cpp': 'theirs\n',
                                          BASELINE: HEADER + COMMON_A + THEIRS + COMMON_Z})
        before = git(self.exp, 'rev-parse', 'HEAD')
        commits = self.fetch_upstream()
        with self.assertRaises(sync.Unresolved) as caught:
            sync.merge_upstream(commits)
        self.assertIn('engine/a.cpp', str(caught.exception))
        self.assertNotIn(BASELINE, str(caught.exception))
        self.assertEqual(git(self.exp, 'rev-parse', 'HEAD'), before)
        self.assertEqual(git(self.exp, 'status', '--porcelain'), '')

    def test_an_unsettleable_baseline_stops(self):
        commit(self.exp, 'Experimental (#10)', {BASELINE: HEADER + COMMON_A + 'lcs: a: T  # one\n' + COMMON_Z})
        commit(self.up, 'Beyond (#753)', {BASELINE: HEADER + COMMON_A + 'lcs: a: T  # two\n' + COMMON_Z})
        commits = self.fetch_upstream()
        with self.assertRaises(sync.Unresolved) as caught:
            sync.merge_upstream(commits)
        self.assertIn(BASELINE, str(caught.exception))
        self.assertIn('different line on each side', str(caught.exception))
        self.assertEqual(git(self.exp, 'status', '--porcelain'), '')


class Run(unittest.TestCase):
    """The whole run, with a bare repository for Experimental on GitHub and
    GitHub's API replaced by a record of the calls."""

    def setUp(self):
        if not shutil.which('git'):
            self.skipTest('git is not installed')
        self.tmp = tempfile.mkdtemp()
        self.addCleanup(remove_tree, self.tmp)
        self.up = os.path.join(self.tmp, 'beyond')
        self.origin = os.path.join(self.tmp, 'origin.git')
        self.work = os.path.join(self.tmp, 'work')
        os.makedirs(self.up)
        git(self.up, 'init', '-q', '-b', 'main')
        Merge.identity(self, self.up)
        commit(self.up, 'Start (#1)', {'engine/a.cpp': 'one\n'})
        git(self.tmp, 'clone', '-q', '--bare', self.up, self.origin)
        git(self.tmp, 'clone', '-q', self.origin, self.work)
        Merge.identity(self, self.work)
        commit(self.work, 'Experimental only (#10)', {'engine/x.cpp': 'exp\n'})
        git(self.work, 'push', '-q', 'origin', 'HEAD:main')
        commit(self.up, 'Beyond fix (#753)', {'engine/b.cpp': 'two\n'})
        self.calls = []
        self.pulls = []
        self.checks = []
        self.patch('UPSTREAM_URL', self.up)
        self.patch('api', self.fake_api)
        self.cwd = os.getcwd()
        os.chdir(self.work)
        self.addCleanup(os.chdir, self.cwd)

    def patch(self, name, value):
        old = getattr(sync, name)
        setattr(sync, name, value)
        self.addCleanup(setattr, sync, name, old)

    def fake_api(self, method, path, body=None):
        self.calls.append((method, path, body))
        if '/check-runs?' in path:
            page = int(path.rsplit('=', 1)[1])
            return {'check_runs': self.checks[(page - 1) * 100:page * 100]}
        if method == 'GET':
            return self.pulls
        return {'number': 7, 'html_url': 'https://example.invalid/pull/7'}

    def remote_branch(self):
        return git(self.origin, 'rev-parse', 'refs/heads/' + sync.SYNC_BRANCH).strip()

    def test_opens_the_pull_request(self):
        self.assertEqual(sync.run('o/r'), 0)
        self.assertEqual([c[0] for c in self.calls], ['GET', 'POST'])
        self.assertEqual(self.calls[1][2]['title'], 'Merge OXT-Beyond main through #753 into Experimental')
        self.assertEqual(self.calls[1][2]['head'], sync.SYNC_BRANCH)
        tip = self.remote_branch()
        self.assertTrue(sync.is_ancestor(sync.UPSTREAM_REF, tip))
        self.assertTrue(sync.is_ancestor('origin/main', tip))

    def test_nothing_to_do_when_main_has_it(self):
        git(self.work, 'fetch', '-q', self.up, 'main')
        git(self.work, 'merge', '-q', '--no-edit', 'FETCH_HEAD')
        git(self.work, 'push', '-q', 'origin', 'HEAD:main')
        self.assertEqual(sync.run('o/r'), 0)
        self.assertEqual(self.calls, [])

    def test_a_merge_pushed_by_hand_is_opened_not_pushed_over(self):
        git(self.work, 'fetch', '-q', self.up, 'main')
        git(self.work, 'checkout', '-q', '-b', 'hand', 'origin/main')
        git(self.work, 'merge', '-q', '--no-edit', 'FETCH_HEAD')
        commit(self.work, 'Settled by hand', {'engine/hand.cpp': 'hand\n'})
        hand = git(self.work, 'rev-parse', 'HEAD').strip()
        git(self.work, 'push', '-q', 'origin', 'HEAD:refs/heads/' + sync.SYNC_BRANCH)
        self.assertEqual(sync.run('o/r'), 0)
        self.assertEqual(self.remote_branch(), hand)
        self.assertEqual([c[0] for c in self.calls], ['GET', 'POST'])

    def test_a_merge_pushed_by_hand_is_kept_when_beyond_moves_on(self):
        git(self.work, 'fetch', '-q', self.up, 'main')
        git(self.work, 'checkout', '-q', '-b', 'hand', 'origin/main')
        git(self.work, 'merge', '-q', '--no-edit', 'FETCH_HEAD')
        commit(self.work, 'Settled by hand', {'engine/hand.cpp': 'hand\n'})
        hand = git(self.work, 'rev-parse', 'HEAD').strip()
        git(self.work, 'push', '-q', 'origin', 'HEAD:refs/heads/' + sync.SYNC_BRANCH)
        commit(self.up, 'Beyond faster (#749)', {'engine/c.cpp': 'new\n'})
        self.assertEqual(sync.run('o/r'), 0)
        tip = self.remote_branch()
        self.assertTrue(sync.is_ancestor(hand, tip))
        self.assertTrue(sync.is_ancestor(sync.UPSTREAM_REF, tip))
        self.assertIn('through #749', self.calls[1][2]['title'])

    def test_a_merged_sync_branch_starts_again_from_main(self):
        self.assertEqual(sync.run('o/r'), 0)
        git(self.work, 'fetch', '-q', 'origin')
        git(self.work, 'checkout', '-q', '-B', 'main', 'origin/main')
        git(self.work, 'merge', '-q', '--no-edit', 'origin/' + sync.SYNC_BRANCH)
        commit(self.work, 'Experimental more (#12)', {'engine/y.cpp': 'y\n'})
        git(self.work, 'push', '-q', 'origin', 'HEAD:main')
        commit(self.up, 'Beyond faster (#749)', {'engine/c.cpp': 'new\n'})
        self.calls = []
        self.assertEqual(sync.run('o/r'), 0)
        tip = self.remote_branch()
        self.assertEqual(git(self.work, 'rev-parse', tip + '^1').strip(),
                         git(self.work, 'rev-parse', 'origin/main').strip())

    def test_an_open_pull_request_keeps_a_persons_commit(self):
        self.assertEqual(sync.run('o/r'), 0)
        git(self.work, 'checkout', '-q', '-B', 'person', 'origin/' + sync.SYNC_BRANCH)
        commit(self.work, 'A person\'s fix', {'engine/fix.cpp': 'fix\n'})
        fix = git(self.work, 'rev-parse', 'HEAD').strip()
        git(self.work, 'push', '-q', 'origin', 'HEAD:refs/heads/' + sync.SYNC_BRANCH)
        commit(self.up, 'Beyond faster (#749)', {'engine/c.cpp': 'new\n'})
        self.pulls = [{'number': 7, 'html_url': 'https://example.invalid/pull/7', 'head': {'sha': fix}}]
        self.checks = [{'name': 'Build', 'status': 'completed'}]
        self.calls = []
        self.assertEqual(sync.run('o/r'), 0)
        tip = self.remote_branch()
        self.assertTrue(sync.is_ancestor(fix, tip))
        self.assertTrue(sync.is_ancestor(sync.UPSTREAM_REF, tip))
        self.assertEqual([c[0] for c in self.calls], ['GET', 'GET', 'PATCH'])
        self.assertIn('/commits/%s/check-runs' % fix, self.calls[1][1])
        self.assertIn('through #749', self.calls[2][2]['title'])

    def test_running_checks_are_not_cancelled(self):
        self.assertEqual(sync.run('o/r'), 0)
        before = self.remote_branch()
        commit(self.up, 'Beyond faster (#749)', {'engine/c.cpp': 'new\n'})
        self.pulls = [{'number': 7, 'html_url': 'https://example.invalid/pull/7', 'head': {'sha': before}}]
        done = [{'name': 'Done %d' % n, 'status': 'completed'} for n in range(100)]
        for status in ('queued', 'in_progress'):
            # on the second page of the checks, which must be read too
            self.checks = done + [{'name': 'Package mac', 'status': status}]
            self.calls = []
            self.assertEqual(sync.run('o/r'), 0)
            self.assertEqual(self.remote_branch(), before)
            self.assertEqual([c[0] for c in self.calls], ['GET', 'GET', 'GET'])
        self.checks = done
        self.assertEqual(sync.run('o/r'), 0)
        self.assertNotEqual(self.remote_branch(), before)

    def test_the_public_repository_is_refused(self):
        self.assertEqual(sync.run('sethmorrowsoftware/beyond-experimental'), 2)
        self.assertEqual(self.calls, [])
        self.assertNotIn(sync.SYNC_BRANCH, git(self.origin, 'branch'))

    def test_a_conflict_pushes_nothing(self):
        commit(self.work, 'Experimental a (#11)', {'engine/a.cpp': 'ours\n'})
        git(self.work, 'push', '-q', 'origin', 'HEAD:main')
        commit(self.up, 'Beyond a (#754)', {'engine/a.cpp': 'theirs\n'})
        self.assertEqual(sync.run('o/r'), 2)
        self.assertNotIn(sync.SYNC_BRANCH, git(self.origin, 'branch'))
        self.assertEqual([c[0] for c in self.calls], ['GET'])


class NoBuild(unittest.TestCase):

    def test_no_build_waits_for_it(self):
        # it builds nothing: a change to it starts no build
        for wf in ('build-windows.yml', 'build-linux.yml', 'build-macos.yml'):
            text = read(os.path.join(REPO, '.github', 'workflows', wf))
            self.assertIn("- 'tools/ci/sync_beyond_main.py'", text, wf)


if __name__ == '__main__':
    unittest.main()
