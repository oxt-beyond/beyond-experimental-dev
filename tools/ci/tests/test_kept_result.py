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

"""tools/ci/kept_result.py: a pull request's run keeps the result of its last
finished round only when that round tested the same change and passed.

A round too many costs machine time; a round too few would let a change
that nothing tested pass for one that something did. So most of what is
here are the cases that must build. The commits are real ones, in a
repository made for each test and fetched as the script fetches GitHub's;
GitHub's answers about the runs are made up.

  python3 -m unittest discover -s tools/ci/tests -p test_kept_result.py
"""

import ast
import contextlib
import datetime
import io
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
CI = os.path.join(REPO, 'tools', 'ci')
WORKFLOWS = os.path.join(REPO, '.github', 'workflows')
sys.path.insert(0, CI)

import kept_result as kr  # noqa: E402

GATED = ('build-windows.yml', 'build-linux.yml', 'build-macos.yml', 'web-ide.yml', 'web-host.yml')
NOW = datetime.datetime(2026, 12, 26, 12, 0, tzinfo=datetime.timezone.utc)
THIS_RUN = 1000
BRANCH = 'a/branch of mine'

# main's files at the start. What the workflow uses here is everything but
# notes/ and *.md (IGNORE)
START = {'engine/a.cpp': 'a\n', 'engine/b.cpp': 'b\n', 'engine/c.cpp': 'c\n', 'ide/x.rev': 'x\n',
         'notes/README.md': 'notes\n', 'README.md': 'read me\n'}
IGNORE = ['*.md', 'notes/**']


def uses(path):
    return not kr.matches(path, IGNORE)


def git(folder, *args, **options):
    env = dict(os.environ, GIT_CONFIG_GLOBAL=os.devnull, GIT_CONFIG_NOSYSTEM='1')
    for name in ('GIT_DIR', 'GIT_WORK_TREE', 'GIT_INDEX_FILE'):
        env.pop(name, None)
    done = subprocess.run(['git'] + list(args), cwd=folder, env=env, check=True, capture_output=True,
                          input=options.get('given'))
    return done.stdout.decode('utf-8').strip()


class Hub:
    """The repository on GitHub, and what GitHub says of it and its runs."""

    def __init__(self, folder):
        self.folder = folder
        git(folder, 'init', '-q', '--bare', '.')
        # as GitHub's: any commit by its id, and no contents of files
        git(folder, 'config', 'uploadpack.allowFilter', 'true')
        git(folder, 'config', 'uploadpack.allowAnySHA1InWant', 'true')
        self.files, self.runs, self.jobs, self.asked = {}, [], {}, []
        self.silent, self.contexts, self.rules = (), [], []
        self.main = self.commit(START)

    @property
    def url(self):
        return pathlib.Path(self.folder).as_uri()

    def commit(self, files, *parents):
        """A commit of these files (a text each, or its mode and text)."""
        ref = 'refs/commits/%d' % len(self.files)
        lines = ['commit %s\n' % ref, 'committer T <t@example.com> %d +0000\n' % (1700000000 + len(self.files)),
                 'data 1\nm\n']
        lines += ['%s %s\n' % (word, parent) for word, parent in zip(['from'] + ['merge'] * 9, parents)]
        lines.append('deleteall\n')
        for path, text in sorted(files.items()):
            mode, text = text if isinstance(text, tuple) else ('100644', text)
            lines.append('M %s inline "%s"\ndata %d\n%s\n' % (mode, path, len(text.encode('utf-8')), text))
        git(self.folder, 'fast-import', '--quiet', '--force', given=''.join(lines).encode('utf-8'))
        sha = git(self.folder, 'rev-parse', ref)
        self.files[sha] = dict(files)
        return sha

    def on(self, parent, **changes):
        """A commit after parent: a file's new text, or None to delete it
        (engine_a stands for engine/a.cpp, see NAMES)."""
        files = dict(self.files[parent])
        for name, text in changes.items():
            path = NAMES.get(name, name)
            if text is None:
                del files[path]
            else:
                files[path] = text
        return self.commit(files, parent)

    def merge(self, into, head, **by_hand):
        """head merged into the commit into, a file at a time; by_hand has
        the text of a file that both changed."""
        base = self.files[git(self.folder, 'merge-base', into, head)]
        ours, theirs, merged = self.files[into], self.files[head], {}
        for path in set(base) | set(ours) | set(theirs):
            one, other, old = ours.get(path), theirs.get(path), base.get(path)
            hand = [text for name, text in by_hand.items() if NAMES.get(name, name) == path]
            assert hand or one == other or old in (one, other), 'both changed %s' % path
            text = hand[0] if hand else other if one == old else one
            if text is not None:
                merged[path] = text
        return self.commit(merged, into, head)

    def round(self, head, hours=3, conclusion='success', jobs=None, **fields):
        """A run of the workflow on the pull request's commit head."""
        run = {'id': THIS_RUN - 1 - len(self.runs), 'head_sha': head, 'event': 'pull_request',
               'head_branch': BRANCH, 'head_repository': {'full_name': 'o/r'},
               'status': 'completed', 'conclusion': conclusion,
               'created_at': (NOW - datetime.timedelta(hours=hours)).strftime('%Y-%m-%dT%H:%M:%SZ')}
        run.update(fields)
        run['html_url'] = 'https://github.com/o/r/actions/runs/%d' % run['id']
        self.runs.append(run)
        self.jobs[run['id']] = [{'name': 'Draft check', 'conclusion': 'success'}] + [
            {'name': 'Job %d' % n, 'conclusion': c}
            for n, c in enumerate(jobs if jobs is not None else [conclusion, 'skipped'])]
        return run

    def __call__(self, path):
        self.asked.append(path)
        if any(word in path for word in self.silent):
            return None
        rest = path.split('repos/o/r/', 1)[1]
        if rest == 'branches/main':
            return {'name': 'main', 'protection': {'required_status_checks': {'contexts': self.contexts}}}
        if rest == 'rules/branches/main':
            return self.rules
        if rest.startswith('actions/workflows/build.yml/runs?'):
            return {'workflow_runs': self.runs}
        if rest.startswith('compare/'):
            base, head = rest[len('compare/'):].split('?')[0].split('...')
            return {'merge_base_commit': {'sha': git(self.folder, 'merge-base', base, head)}}
        found = re.match(r'actions/runs/(\d+)/jobs\?per_page=100&page=(\d+)$', rest)
        jobs, page = self.jobs[int(found.group(1))], int(found.group(2))
        return {'total_count': len(jobs), 'jobs': jobs[(page - 1) * 100:page * 100]}


# file names that a keyword cannot be
NAMES = {'engine_a': 'engine/a.cpp', 'engine_b': 'engine/b.cpp', 'engine_c': 'engine/c.cpp',
         'engine_new': 'engine/new.cpp', 'ide_x': 'ide/x.rev', 'note': 'notes/14.md', 'other_note': 'notes/9.md',
         'read_me': 'README.md'}


class Case(unittest.TestCase):

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.hub = Hub(folder.name)
        self.start = self.hub.main
        # the pull request: a file changed, a file added, one deleted, and
        # its changelog line; its first round is the one to go by
        self.head = self.hub.on(self.start, engine_a='a, better\n', engine_new='new\n', engine_c=None,
                                note='- Better (#14)\n')

    def ask(self, head, main=None, merge=None, **options):
        """(the run kept or None, why) for a push that made head the pull
        request's newest commit, with main where it is now."""
        merge = merge or self.hub.merge(main or self.hub.main, head)
        options.setdefault('url', self.hub.url)
        return kr.kept(self.hub, 'o/r', 'build.yml', 'o/r', BRANCH, merge, THIS_RUN, uses, now=NOW, **options)

    def assertKept(self, answer, run):
        self.assertIsNotNone(answer[0], answer[1])
        self.assertEqual(answer[0]['id'], run['id'])

    def assertBuilds(self, answer, *said):
        self.assertIsNone(answer[0], answer[1])
        for text in said:
            self.assertIn(text, answer[1])


class TheSameChange(Case):
    """What a push may bring without building again."""

    def setUp(self):
        Case.setUp(self)
        self.round = self.hub.round(self.head)

    def test_a_push_that_takes_in_main(self):
        # main has moved in files the pull request does not touch, and the
        # branch takes it in
        self.hub.main = self.hub.on(self.hub.main, engine_b='b, better\n', other_note='- B (#9)\n')
        taken_in = self.hub.merge(self.head, self.hub.main)
        answer = self.ask(taken_in)
        self.assertKept(answer, self.round)
        self.assertEqual(answer[1], 'run 999 built and tested the same change 3 hours ago, and passed')
        # and once more, with main further on, against the round that did
        # the work
        self.hub.main = self.hub.on(self.hub.main, ide_x='x, better\n')
        self.assertKept(self.ask(self.hub.merge(taken_in, self.hub.main)), self.round)

    def test_a_push_that_changes_only_notes(self):
        self.assertKept(self.ask(self.hub.on(self.head, note='- Better, in other words (#14)\n')), self.round)
        self.assertKept(self.ask(self.hub.on(self.head, note=None, read_me='read this\n')), self.round)

    def test_both_at_once(self):
        self.hub.main = self.hub.on(self.hub.main, engine_b='b, better\n')
        head = self.hub.on(self.hub.merge(self.head, self.hub.main), note='- Better, at last (#14)\n')
        self.assertKept(self.ask(head), self.round)

    def test_the_same_commit_again(self):
        # a pull request closed and opened again, or marked ready again
        self.assertKept(self.ask(self.head), self.round)

    def test_the_same_change_made_again_on_a_newer_main(self):
        # rebased, or squashed into one commit: other commits, same change
        self.hub.main = self.hub.on(self.hub.main, engine_b='b, better\n')
        head = self.hub.on(self.hub.main, engine_a='a, better\n', engine_new='new\n', engine_c=None)
        self.assertKept(self.ask(head), self.round)

    def test_a_change_made_and_taken_back(self):
        head = self.hub.on(self.hub.on(self.head, engine_b='b, worse\n'), engine_b='b\n')
        self.assertKept(self.ask(head), self.round)

    def test_a_pull_request_on_another_that_was_merged_since(self):
        # the round tested both changes; main has the first one now, and
        # the pull request's own is what it was
        first = self.hub.on(self.start, engine_b='b, better\n')
        second = self.hub.on(first, engine_a='a, better\n')
        run = self.hub.round(second, id=THIS_RUN - 1, hours=1)
        self.hub.runs.reverse()
        self.hub.runs[1]['id'] = 5
        self.hub.main = self.hub.merge(self.start, first)
        self.assertKept(self.ask(second), run)


class AnotherChange(Case):
    """What must build: anything of the change that the round has not
    tested."""

    def setUp(self):
        Case.setUp(self)
        self.hub.round(self.head)

    def test_a_file_changed_added_or_deleted(self):
        for changes in ({'engine_a': 'a, still better\n'}, {'engine_b': 'b, better\n'}, {'engine_new': None},
                        {'engine_a': 'a\n'}, {'ide_x': None}, {'engine_c': 'c\n'}):
            with self.subTest(changes=changes):
                name = NAMES[list(changes)[0]]
                self.assertBuilds(self.ask(self.hub.on(self.head, **changes)), 'the change differs in ' + name)

    def test_a_file_whose_kind_changed(self):
        # executable now, the text the same
        head = self.hub.on(self.head, engine_new=('100755', 'new\n'))
        self.assertBuilds(self.ask(head), 'engine/new.cpp')

    def test_a_file_moved(self):
        files = dict(self.hub.files[self.head])
        files['engine/newer.cpp'] = files.pop('engine/new.cpp')
        self.assertBuilds(self.ask(self.hub.commit(files, self.head)), 'engine/new.cpp, engine/newer.cpp')

    def test_a_file_that_main_changed_too(self):
        # git merges the two without a conflict, and nobody has tested what
        # came out: not when GitHub merges them, nor when the branch does
        self.hub.main = self.hub.on(self.hub.main, engine_a='a\n// and a comment\n')
        text = 'a, better\n// and a comment\n'
        merge = self.hub.merge(self.hub.main, self.head, engine_a=text)
        self.assertBuilds(self.ask(self.head, merge=merge), 'the change differs in engine/a.cpp')
        self.assertBuilds(self.ask(self.hub.merge(self.head, self.hub.main, engine_a=text)), 'engine/a.cpp')

    def test_a_file_that_main_has_changed_the_same_way(self):
        # the pull request's change of it is main's already: less than what
        # the round tested, on another main
        self.hub.main = self.hub.on(self.hub.main, engine_a='a, better\n')
        self.assertBuilds(self.ask(self.head), 'engine/a.cpp')

    def test_a_branch_used_again(self):
        # the branch's last pull request was merged, and the same branch
        # brings the next one: its last round is the merged change's
        self.hub.main = self.hub.merge(self.hub.main, self.head)
        self.assertBuilds(self.ask(self.hub.on(self.head, engine_b='b, better\n')),
                          'the change differs in engine/b.cpp')

    def test_nothing_that_the_workflow_uses(self):
        # not a change that starts this workflow: GitHub's answer and the
        # script's reading of its list differ
        head = self.hub.on(self.start, note='- Words (#14)\n')
        self.hub.runs, _ = [], self.hub.runs
        self.hub.round(head)
        self.assertBuilds(self.ask(head), 'no file that this workflow uses')


class TheLastRound(Case):
    """Which earlier run is the one to go by."""

    def head_again(self):
        return self.ask(self.hub.on(self.head, note='- Again (#14)\n'))

    def test_none_yet(self):
        self.assertBuilds(self.head_again(), 'no round of this branch has finished in the last 24 hours')

    def test_one_that_did_not_pass(self):
        # whatever an older one said
        for conclusion in ('failure', 'timed_out', 'startup_failure', 'action_required', 'stale', 'neutral', None):
            with self.subTest(conclusion=conclusion):
                self.hub.runs = []
                bad = self.hub.round(self.head, hours=1, conclusion=conclusion)
                self.hub.round(self.head, hours=2)
                self.assertBuilds(self.head_again(), 'run %d, did not pass' % bad['id'])

    def test_one_that_was_replaced_says_nothing(self):
        # by a newer push, before anything failed: the one before it counts
        for fields in ({'conclusion': 'cancelled', 'jobs': ['success', 'cancelled', 'skipped']},
                       {'conclusion': 'skipped', 'jobs': []},
                       # GitHub is still stopping it
                       {'conclusion': None, 'status': 'in_progress', 'jobs': ['success', None]}):
            with self.subTest(fields=fields):
                self.hub.runs = []
                self.hub.round(self.head, hours=1, **fields)
                passed = self.hub.round(self.head, hours=2)
                self.assertKept(self.head_again(), passed)

    def test_one_that_was_replaced_when_something_had_failed(self):
        for fields in ({'conclusion': 'cancelled', 'jobs': ['failure', 'cancelled']},
                       {'conclusion': None, 'status': 'in_progress', 'jobs': ['timed_out', None]}):
            with self.subTest(fields=fields):
                self.hub.runs = []
                self.hub.round(self.head, hours=1, **fields)
                self.hub.round(self.head, hours=2)
                self.assertBuilds(self.head_again(), 'did not pass')

    def test_one_that_did_no_work(self):
        # a draft's run passes with every job skipped, and so does a run
        # that kept a result: neither tested anything
        self.hub.round(self.head, hours=1, jobs=['skipped', 'skipped'])
        self.assertBuilds(self.head_again(), 'no round of this branch has finished')
        self.hub.round(self.head, hours=2, jobs=['skipped'])
        passed = self.hub.round(self.head, hours=3)
        self.assertKept(self.head_again(), passed)

    def test_the_first_job_of_either_kind_is_no_work(self):
        # android-engine.yml's is called otherwise
        run = self.hub.round(self.head, jobs=[])
        self.hub.jobs[run['id']] = [{'name': 'What the change needs', 'conclusion': 'success'},
                                    {'name': 'Android engine', 'conclusion': 'skipped'}]
        self.assertBuilds(self.head_again(), 'no round of this branch has finished')

    def test_a_job_that_may_fail(self):
        # (continue-on-error: the run passed, as GitHub counts it)
        passed = self.hub.round(self.head, jobs=['failure', 'success'])
        self.assertKept(self.head_again(), passed)

    def test_only_a_day_old_at_most(self):
        old = self.hub.round(self.head, hours=24.1)
        self.assertBuilds(self.head_again(), 'no round of this branch has finished')
        old['created_at'] = '2026-12-25T12:00:00Z'
        self.assertKept(self.head_again(), old)
        # and GitHub is asked for no older ones, of this branch alone
        asked = [path for path in self.hub.asked if '/runs?' in path][0]
        self.assertEqual(asked, 'repos/o/r/actions/workflows/build.yml/runs?event=pull_request'
                                '&branch=a%2Fbranch%20of%20mine&created=%3E%3D2026-12-25T12%3A00%3A00Z'
                                '&exclude_pull_requests=true&per_page=30')

    def test_only_this_branch_of_this_repository_s_pull_requests(self):
        for fields in ({'head_repository': {'full_name': 'somebody/r'}}, {'head_repository': None},
                       {'head_branch': 'main'}, {'event': 'push'}, {'event': 'workflow_dispatch'},
                       # this run itself, and one that started after it
                       {'id': THIS_RUN}, {'id': THIS_RUN + 1}):
            with self.subTest(fields=fields):
                self.hub.runs = []
                self.hub.round(self.head, **fields)
                self.assertBuilds(self.head_again(), 'no round of this branch has finished')

    def test_the_newest_whatever_the_order(self):
        self.hub.round(self.head, hours=2, id=11)
        self.hub.round(self.head, hours=1, id=12, conclusion='failure')
        self.assertBuilds(self.head_again(), 'run 12, did not pass')

    def test_every_job_of_it_is_read(self):
        # a page of GitHub's answer has a hundred
        run = self.hub.round(self.head, conclusion='cancelled', jobs=['success'] * 120 + ['failure'])
        self.assertBuilds(self.head_again(), 'run %d, did not pass' % run['id'])
        # and fewer than GitHub counts is no answer
        with mock.patch.object(self.hub, 'jobs', {run['id']: []}):
            real = self.hub.__call__
            self.assertIsNone(kr.jobs_of(lambda path: dict(real(path), total_count=5), 'o/r', run))


class NoAnswer(Case):
    """Whatever cannot be told builds."""

    def setUp(self):
        Case.setUp(self)
        self.hub.round(self.head)

    def test_github_does_not_answer(self):
        for word, said in (('/workflows/', 'the earlier runs could not be read'),
                           ('/jobs', 'did not pass'),
                           ('/compare/', 'could not be read'),
                           ('/branches/main', 'protection'),
                           ('/rules/', 'protection')):
            with self.subTest(silent=word):
                self.hub.silent = (word,)
                self.assertBuilds(self.ask(self.head), said)
        self.hub.silent = ()
        self.assertIsNotNone(self.ask(self.head)[0])

    def test_a_commit_that_is_not_there(self):
        merge = self.hub.merge(self.hub.main, self.head)
        self.assertBuilds(self.ask(self.head, merge='1' * 40), 'could not be compared')
        self.assertBuilds(self.ask(self.head, merge=merge, url=self.hub.url + '-gone'), 'could not be compared')
        self.hub.runs[0]['head_sha'] = '2' * 40
        with mock.patch.object(self.hub, '__call__', create=True):
            answer = kr.kept(lambda path: {'merge_base_commit': {'sha': self.start}} if '/compare/' in path
                             else self.hub(path), 'o/r', 'build.yml', 'o/r', BRANCH, merge, THIS_RUN, uses,
                             now=NOW, url=self.hub.url)
        self.assertBuilds(answer, 'could not be compared')

    def test_a_commit_that_is_no_merge(self):
        self.assertBuilds(self.ask(self.head, merge=self.head), 'is not the pull request merged into main')

    def test_main_waits_for_checks_by_name(self):
        # the skipped job of a matrix reports none under its own name
        self.hub.contexts = ['Build linux-x86_64']
        self.assertBuilds(self.ask(self.head), 'main\'s protection may wait')
        self.hub.contexts = []
        self.hub.rules = [{'type': 'deletion'}, {'type': 'required_status_checks', 'parameters': {}}]
        self.assertBuilds(self.ask(self.head), 'main\'s protection may wait')
        self.hub.rules = [{'type': 'deletion'}]
        self.assertIsNotNone(self.ask(self.head)[0])

    def test_no_file_s_contents_are_fetched(self):
        # (the lists of files are all it needs, of four commits)
        with tempfile.TemporaryDirectory() as folder:
            commits = kr.Commits(self.hub.url, folder)
            merge = self.hub.merge(self.hub.main, self.head)
            commits.fetch(merge, depth=2)
            self.assertEqual(commits.parents(merge), [self.hub.main, self.head])
            change = commits.change(self.hub.main, merge, uses)
            self.assertEqual(sorted(change), ['engine/a.cpp', 'engine/c.cpp', 'engine/new.cpp'])
            kinds = git(folder, 'cat-file', '--batch-all-objects', '--batch-check=%(objecttype)').split()
            self.assertNotIn('blob', kinds)

    def test_names_that_git_quotes(self):
        # (git on Windows refuses a quotation mark in a name, as Windows does)
        name = 'engine/\u00e9 x.cpp' if os.name == 'nt' else 'engine/\u00e9 "x".cpp'
        head = self.hub.on(self.start, **{name.replace('"', '\\"'): 'e\n'})
        merge = self.hub.commit(self.hub.files[head], self.start, head)
        with tempfile.TemporaryDirectory() as folder:
            commits = kr.Commits(self.hub.url, folder)
            commits.fetch(merge, depth=2)
            self.assertEqual(list(commits.change(self.start, merge, uses)), [name])


class TheCommand(Case):
    """main(): what the workflows' step reads, and what a person does."""

    def run_it(self, workflow='o/r/.github/workflows/build.yml@refs/pull/14/merge', reading=uses):
        with tempfile.TemporaryDirectory() as folder:
            output, summary = os.path.join(folder, 'output'), os.path.join(folder, 'summary')
            said = io.StringIO()
            with contextlib.redirect_stdout(said), mock.patch.object(kr, 'used_by', return_value=reading) as used:
                status = kr.main(['--repo', 'o/r', '--workflow', workflow, '--head-repo', 'o/r', '--branch', BRANCH,
                                  '--merge', self.hub.merge(self.hub.main, self.head), '--run', str(THIS_RUN),
                                  '--output', output, '--summary', summary],
                                 api=self.hub, url=self.hub.url, now=NOW)
            self.assertEqual(status, 0)
            used.assert_called_once_with('build.yml')
            with open(output, encoding='utf-8') as f:
                written = f.read()
            if not os.path.exists(summary):
                return written, said.getvalue(), None
            with open(summary, encoding='utf-8') as f:
                return written, said.getvalue(), f.read()

    def test_a_result_kept(self):
        run = self.hub.round(self.head)
        written, said, summary = self.run_it()
        self.assertEqual(written, 'build=false\nkept=%s\n' % run['html_url'])
        # a notice, in one line, names the run and how to build after all
        self.assertRegex(said, r'^::notice title=The last round\'s result is kept::[^\n]*\n$')
        for text in (said, summary):
            self.assertIn(run['html_url'], text)
            self.assertIn('Re-run all jobs', text)

    def test_a_result_not_kept(self):
        written, said, summary = self.run_it()
        self.assertEqual(written, 'build=true\nkept=\n')
        self.assertEqual(said, 'This run builds: no round of this branch has finished in the last 24 hours.\n')
        self.assertIsNone(summary)

    def test_a_workflow_that_does_not_say_what_it_uses(self):
        self.hub.round(self.head)
        written, said, _ = self.run_it(reading=None)
        self.assertEqual(written, 'build=true\nkept=\n')
        self.assertIn('build.yml does not say which files it uses', said)
        self.assertEqual(self.hub.asked, [])


class TheWorkflows(unittest.TestCase):

    def test_what_each_uses_is_what_starts_it(self):
        # its own list, read as GitHub reads it
        try:
            import yaml
        except ImportError:
            self.skipTest('no PyYAML')
        for name in GATED:
            with self.subTest(workflow=name):
                with open(os.path.join(WORKFLOWS, name), encoding='utf-8') as f:
                    pull_request = yaml.safe_load(f)[True]['pull_request']
                path = os.path.join(WORKFLOWS, name)
                self.assertEqual(kr.paths_ignore(path), pull_request.get('paths-ignore', []))
                self.assertEqual(kr.paths(path), pull_request.get('paths', []))
                used = kr.used_by(name)
                # the workflow itself, and the scripts of its first job
                for path in ('.github/workflows/' + name, 'tools/ci/kept_result.py', 'tools/ci/workflow_paths.py'):
                    self.assertTrue(used(path), path)
                self.assertFalse(used('changelog/14.md'))
        self.assertTrue(kr.used_by('build-linux.yml')('engine/src/stack.cpp'))
        self.assertFalse(kr.used_by('build-linux.yml')('tools/ci/tests/test_kept_result.py'))
        self.assertFalse(kr.used_by('web-host.yml')('engine/src/stack.cpp'))
        # one that has no list, or that has it through an alias
        self.assertIsNone(kr.used_by('draft-status.yml'))
        self.assertIsNone(kr.used_by('ci-checks-other-os.yml'))

    def test_the_first_job(self):
        try:
            import yaml
        except ImportError:
            self.skipTest('no PyYAML')
        # test_draft_builds.py holds the job to be the same in all of GATED
        with open(os.path.join(WORKFLOWS, GATED[0]), encoding='utf-8') as f:
            gate = yaml.safe_load(f)['jobs']['gate']
        self.assertIn(gate['name'], kr.DECIDING)
        ask, script, kept = gate['steps']
        # only a pull request that is no draft, on a run's first attempt;
        # when either step goes wrong, the first one's answer stands
        self.assertEqual(script['if'], "${{ github.event_name == 'pull_request' && "
                                       "steps.ask.outputs.build != 'false' && github.run_attempt == 1 }}")
        self.assertEqual(kept['if'], "${{ steps.script.outcome == 'success' }}")
        self.assertEqual(gate['outputs'], {'build': '${{ steps.kept.outputs.build || steps.ask.outputs.build }}'})
        for step in (script, kept):
            self.assertIs(step['continue-on-error'], True)
        # well inside the job's own limit, which continue-on-error does not
        # cover (the first step gives up after 1 minute 45)
        self.assertLess(2 + script['timeout-minutes'] + kept['timeout-minutes'], gate['timeout-minutes'])
        # the checkout has the script, what it imports, and the workflows
        self.assertIs(script['with']['persist-credentials'], False)
        self.assertIs(script['with']['sparse-checkout-cone-mode'], False)
        self.assertEqual(script['with']['sparse-checkout'].split(),
                         ['/.github/workflows/'] + ['/tools/ci/' + n for n in sorted(self.imports('kept_result.py'))])
        # names that a pull request chooses reach the script as values
        self.assertNotIn('${{', kept['run'])
        self.assertEqual(kept['env'], {
            'GH_TOKEN': '${{ github.token }}', 'REPO': '${{ github.repository }}',
            'WORKFLOW': '${{ github.workflow_ref }}', 'MERGE': '${{ github.sha }}', 'RUN': '${{ github.run_id }}',
            'HEAD_REPO': '${{ github.event.pull_request.head.repo.full_name }}',
            'BRANCH': '${{ github.event.pull_request.head.ref }}'})

    def imports(self, name, found=None):
        """The files of tools/ci that a script is made of."""
        found = found if found is not None else set()
        found.add(name)
        with open(os.path.join(CI, name), encoding='utf-8') as f:
            tree = ast.parse(f.read())
        for node in ast.walk(tree):
            modules = ([a.name for a in node.names] if isinstance(node, ast.Import) else
                       [node.module] if isinstance(node, ast.ImportFrom) else [])
            for module in modules:
                if module + '.py' not in found and os.path.exists(os.path.join(CI, module + '.py')):
                    self.imports(module + '.py', found)
        return found


FAKE_GH = '''#!%s
import json, os, sys
path = [a for a in sys.argv[1:] if a.startswith('repos/')][0]
with open(os.path.join(os.environ['STATE'], 'answers.json'), encoding='utf-8') as f:
    answers = json.load(f)
for start, answer in answers:
    if path.startswith(start):
        print(json.dumps(answer))
        sys.exit(0)
sys.exit('gh: Not Found (HTTP 404)')
'''


@unittest.skipUnless(os.name == 'posix' and shutil.which('bash'), 'the step runs in bash on Linux')
class TheStep(Case):
    """The workflow's step, run as Actions runs it, for build-linux.yml: the
    script from a checkout with only the files the job takes, `gh` a script
    of this test, and git's github.com the repository of this test."""

    def step(self, answers):
        try:
            import yaml
        except ImportError:
            self.skipTest('no PyYAML')
        with open(os.path.join(WORKFLOWS, 'build-linux.yml'), encoding='utf-8') as f:
            _, script, kept = yaml.safe_load(f)['jobs']['gate']['steps']
        folder = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, folder)
        for pattern in script['with']['sparse-checkout'].split():
            source, target = REPO + pattern, os.path.join(folder, script['with']['path']) + pattern
            os.makedirs(os.path.dirname(target.rstrip('/')), exist_ok=True)
            (shutil.copytree if pattern.endswith('/') else shutil.copyfile)(source.rstrip('/'), target.rstrip('/'))
        os.mkdir(os.path.join(folder, 'bin'))
        gh = os.path.join(folder, 'bin', 'gh')
        with open(gh, 'w', encoding='utf-8') as f:
            f.write(FAKE_GH % sys.executable)
        os.chmod(gh, 0o755)
        with open(os.path.join(folder, 'answers.json'), 'w', encoding='utf-8') as f:
            json.dump(answers, f)
        with open(os.path.join(folder, 'step.sh'), 'w', encoding='utf-8') as f:
            f.write(kept['run'])
        output, summary = os.path.join(folder, 'output'), os.path.join(folder, 'summary')
        env = dict(os.environ, PATH=os.path.join(folder, 'bin') + os.pathsep + os.environ['PATH'], STATE=folder,
                   GITHUB_OUTPUT=output, GITHUB_STEP_SUMMARY=summary, GH_TOKEN='token', REPO='o/r',
                   WORKFLOW='o/r/.github/workflows/build-linux.yml@refs/pull/14/merge', HEAD_REPO='o/r',
                   BRANCH=BRANCH, MERGE=self.merge, RUN=str(THIS_RUN), GIT_CONFIG_GLOBAL=os.devnull,
                   GIT_CONFIG_COUNT='1', GIT_CONFIG_KEY_0='url.%s.insteadOf' % self.hub.url,
                   GIT_CONFIG_VALUE_0='https://github.com/o/r')
        done = subprocess.run(['bash', '--noprofile', '--norc', '-eo', 'pipefail', 'step.sh'], cwd=folder, env=env,
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=120)
        self.assertEqual(done.returncode, 0, done.stdout)
        with open(output, encoding='utf-8') as f:
            return f.read(), done.stdout

    def answers(self, head):
        """GitHub's, for a round on self.head an hour before now, and a
        push that made head the newest commit."""
        self.merge = self.hub.merge(self.hub.main, head)
        run = self.hub.round(self.head)
        run['created_at'] = (datetime.datetime.now(datetime.timezone.utc) - datetime.timedelta(minutes=61)
                             ).strftime('%Y-%m-%dT%H:%M:%SZ')
        return run, [['repos/o/r/' + start, self.hub('repos/o/r/' + path)] for start, path in (
            ('branches/main', 'branches/main'), ('rules/branches/main', 'rules/branches/main'),
            ('actions/runs/%d/jobs' % run['id'], 'actions/runs/%d/jobs?per_page=100&page=1' % run['id']),
            ('compare/%s...%s' % (self.hub.main, self.head),
             'compare/%s...%s?per_page=1&page=2' % (self.hub.main, self.head)))] + [
            ['repos/o/r/actions/workflows/build-linux.yml/runs?', {'workflow_runs': [run]}]]

    def test_it_keeps_the_result_of_the_same_change(self):
        self.hub.main = self.hub.on(self.hub.main, engine_b='b, better\n')
        head = self.hub.commit(dict(self.hub.files[self.head], **{'changelog/14.md': '- Words (#14)\n'}), self.head)
        run, answers = self.answers(head)
        output, said = self.step(answers)
        self.assertEqual(output, 'build=false\nkept=%s\n' % run['html_url'], said)
        self.assertIn('built and tested the same change an hour ago, and passed', said)

    def test_it_builds_another_change(self):
        _, answers = self.answers(self.hub.on(self.head, engine_b='b, better\n'))
        output, said = self.step(answers)
        self.assertEqual(output, 'build=true\nkept=\n', said)
        self.assertIn('the change differs in engine/b.cpp', said)

    def test_it_builds_when_github_says_nothing(self):
        self.answers(self.head)
        output, said = self.step([])
        self.assertEqual(output, 'build=true\nkept=\n', said)


if __name__ == '__main__':
    unittest.main()
