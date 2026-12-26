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

"""main's macOS build, which a push no longer starts (December 2026), and
the job that starts it every night instead (tools/ci/mac_nightly.py,
.github/workflows/mac-nightly.yml).

A night starts the build when main's newest commit has none and main has
changed since its last macOS build in a file that build uses; GitHub's
answers are faked below, and every question it leaves unanswered starts the
build. The releases must still find main's macOS builds, which are now
runs by hand: tag-release.yml, release.yml and the screenshots branch take
those as they took pushes.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

import yaml

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
WORKFLOWS = os.path.join(REPO, '.github', 'workflows')
sys.path.insert(0, os.path.join(REPO, 'tools', 'ci'))

import android_runs  # noqa: E402
import mac_nightly as mn  # noqa: E402

SHA = 'c0ffee' + '0' * 34
BASE = 'bead00' + '0' * 34
MAC = os.path.join(WORKFLOWS, 'build-macos.yml')


def workflow(name):
    with open(os.path.join(WORKFLOWS, name), encoding='utf-8') as f:
        return yaml.safe_load(f)


def triggers(name):
    data = workflow(name)
    # PyYAML reads the key `on` as True
    return data.get('on', data.get(True))


def run(rid, sha, event='workflow_dispatch', conclusion='success', status='completed'):
    return {'id': rid, 'head_sha': sha, 'event': event, 'conclusion': conclusion, 'status': status}


class FakeGitHub(object):
    """GitHub's answers to what mac_nightly asks of repository o/r: main's
    newest commit (None: no answer), the runs of build-macos.yml (None: no
    answer) and comparisons, by 'BASE...HEAD' (a list of file names; a
    comparison not given has no answer)."""

    def __init__(self, head=SHA, runs=(), compare=None):
        self.head = head
        self.runs = None if runs is None else list(runs)
        self.compare = compare or {}
        self.asked = []

    def __call__(self, path):
        self.asked.append(path)
        if path == 'repos/o/r/commits/main':
            return {'sha': self.head} if self.head else None
        if path.startswith('repos/o/r/actions/workflows/build-macos.yml/runs?'):
            return None if self.runs is None else {'total_count': len(self.runs), 'workflow_runs': self.runs}
        if path.startswith('repos/o/r/compare/'):
            files = self.compare.get(path[len('repos/o/r/compare/'):])
            return None if files is None else {'status': 'ahead', 'files': [{'filename': f} for f in files]}
        return None


class Deciding(unittest.TestCase):

    def decide(self, api):
        return mn.decide(api, 'o/r', 'main', 'build-macos.yml', mn.paths_ignore(MAC))

    def test_a_commit_with_its_build_starts_nothing(self):
        api = FakeGitHub(runs=[run(5, SHA)])
        go, why = self.decide(api)
        self.assertFalse(go)
        self.assertIn('has its build already: run 5 (success)', why[0])
        # the runs of main alone, started as main's builds are, are asked for
        self.assertIn('repos/o/r/actions/workflows/build-macos.yml/runs?branch=main&per_page=30', api.asked)

    def test_nor_one_still_building(self):
        go, why = self.decide(FakeGitHub(runs=[run(5, SHA, conclusion=None, status='in_progress')]))
        self.assertFalse(go)
        self.assertIn('(in_progress)', why[0])

    def test_a_failed_build_is_not_built_again_each_night(self):
        # it stays red until main changes, or someone runs it again by hand
        go, why = self.decide(FakeGitHub(runs=[run(5, SHA, conclusion='failure')]))
        self.assertFalse(go)
        self.assertIn('(failure)', why[0])

    def test_a_cancelled_build_does_not_count(self):
        api = FakeGitHub(runs=[run(6, SHA, conclusion='cancelled'), run(5, BASE)],
                         compare={'%s...%s' % (BASE, SHA): ['engine/src/stack.cpp']})
        go, why = self.decide(api)
        self.assertTrue(go)
        self.assertIn('engine/src/stack.cpp changed since %s (run 5)' % BASE[:10], why[0])

    def test_a_change_the_build_uses_starts_it(self):
        api = FakeGitHub(runs=[run(5, BASE)],
                         compare={'%s...%s' % (BASE, SHA): ['docs/notes/x.md', 'engine/src/mac-window.mm',
                                                            'README.md']})
        go, why = self.decide(api)
        self.assertTrue(go)
        # named are the files the build uses, not the others
        self.assertIn('engine/src/mac-window.mm changed', why[0])
        self.assertNotIn('README.md', why[0])

    def test_a_change_it_leaves_out_starts_nothing(self):
        # the documentation, the changelog, the other platforms' build and
        # the CI scripts' tests: as a pull request of these starts no build
        left_out = ['README.md', 'changelog/701.md', '.github/workflows/build-linux.yml',
                    'tools/ci/tests/test_mac_nightly.py', '.github/workflows/mac-nightly.yml']
        for path in left_out:
            self.assertTrue(android_runs.matches(path, mn.paths_ignore(MAC)), path)
        api = FakeGitHub(runs=[run(5, BASE, event='push')], compare={'%s...%s' % (BASE, SHA): left_out})
        go, why = self.decide(api)
        self.assertFalse(go)
        self.assertIn('changed only files the build leaves out', why[0])
        self.assertIn('(run 5)', why[0])

    def test_pull_requests_runs_do_not_count(self):
        # a pull request's run of the same commit (a branch called main in
        # a fork, say) is not main's build, and neither is its base
        api = FakeGitHub(runs=[run(7, SHA, event='pull_request'), run(6, BASE, event='pull_request'),
                               run(5, BASE, event='push')],
                         compare={'%s...%s' % (BASE, SHA): ['engine/src/stack.cpp']})
        go, why = self.decide(api)
        self.assertTrue(go)
        self.assertIn('(run 5)', why[0])

    def test_no_build_in_the_runs_starts_it(self):
        go, why = self.decide(FakeGitHub(runs=[run(7, SHA, event='pull_request')]))
        self.assertTrue(go)
        self.assertIn('no build of build-macos.yml on main in its newest 30 runs', why[0])

    def test_a_question_github_does_not_answer_starts_it(self):
        cases = {
            'commit': FakeGitHub(head=None, runs=[run(5, SHA)]),
            'runs': FakeGitHub(runs=None),
            'comparison': FakeGitHub(runs=[run(5, BASE)]),
            # a comparison lists 300 files at most
            'long comparison': FakeGitHub(runs=[run(5, BASE)], compare={
                '%s...%s' % (BASE, SHA): ['docs/%d.md' % i for i in range(android_runs.COMPARE_FILES)]}),
        }
        for name, api in cases.items():
            with self.subTest(unanswered=name):
                go, why = self.decide(api)
                self.assertTrue(go)
                self.assertIn('the build starts', why[0])

    def test_the_paths_ignore_list_as_yaml_reads_it(self):
        for name in ('build-macos.yml', 'build-linux.yml', 'build-windows.yml'):
            with self.subTest(workflow=name):
                got = mn.paths_ignore(os.path.join(WORKFLOWS, name))
                self.assertGreater(len(got), 50)
                self.assertEqual(got, triggers(name)['pull_request']['paths-ignore'])
        # and none in a workflow without one
        self.assertEqual(mn.paths_ignore(os.path.join(WORKFLOWS, 'mac-nightly.yml')), [])

    def test_the_paths_list_as_yaml_reads_it(self):
        # quoted or not, with a space, with "!" patterns and comments
        # between them
        for name in ('web-ide.yml', 'android-engine.yml', 'android.yml', 'mac-nightly.yml'):
            with self.subTest(workflow=name):
                self.assertEqual(mn.paths(os.path.join(WORKFLOWS, name)), triggers(name)['pull_request']['paths'])
        # and none in a workflow without one
        self.assertEqual(mn.paths(MAC), [])

    def test_a_workflow_for_some_files_only(self):
        # (nightly.py CHECKS): started for a file of its list, and not for
        # one that is not in it
        only = ['engine/src/**', '!engine/src/java/**', 'config/emscripten-version']
        for files, wanted in ((['engine/src/stack.cpp', 'README.md'], True), (['README.md'], False),
                              (['engine/src/java/com/x.java'], False), (['config/emscripten-version'], True)):
            with self.subTest(files=files):
                api = FakeGitHub(runs=[run(5, BASE)], compare={'%s...%s' % (BASE, SHA): files})
                go, why = mn.decide(api, 'o/r', 'main', 'build-macos.yml', (), only)
                self.assertEqual(go, wanted)
                if wanted:
                    self.assertNotIn('README.md', why[0])


class Starting(unittest.TestCase):

    def answers(self, *codes):
        return [subprocess.CompletedProcess([], code, '', '' if code == 0 else 'HTTP 502') for code in codes]

    def test_a_dispatch_of_the_workflow_on_the_branch(self):
        with mock.patch.object(mn.subprocess, 'run', side_effect=self.answers(0)) as called, \
                mock.patch.object(mn, 'log'):
            self.assertTrue(mn.start('o/r', 'build-macos.yml', 'main', sleep=lambda s: None))
        self.assertEqual(called.call_args[0][0], ['gh', 'api', '-X', 'POST',
                                                  'repos/o/r/actions/workflows/build-macos.yml/dispatches',
                                                  '-f', 'ref=main'])
        self.assertEqual(called.call_args[1]['timeout'], 60)

    def test_three_tries(self):
        waits = []
        with mock.patch.object(mn.subprocess, 'run', side_effect=self.answers(1, 1, 1)) as called, \
                mock.patch.object(mn, 'log'):
            self.assertFalse(mn.start('o/r', 'build-macos.yml', 'main', sleep=waits.append))
        self.assertEqual(called.call_count, 3)
        self.assertEqual(waits, [5, 10])

    def test_a_later_try_counts(self):
        waits = []
        with mock.patch.object(mn.subprocess, 'run', side_effect=self.answers(1, 0)), \
                mock.patch.object(mn, 'log'):
            self.assertTrue(mn.start('o/r', 'build-macos.yml', 'main', sleep=waits.append))
        self.assertEqual(waits, [5])

    def test_a_gh_that_hangs_is_a_failed_try(self):
        hang = subprocess.TimeoutExpired('gh', 60)
        with mock.patch.object(mn.subprocess, 'run', side_effect=[hang, hang, hang]), \
                mock.patch.object(mn, 'log'):
            self.assertFalse(mn.start('o/r', 'build-macos.yml', 'main', sleep=lambda s: None))


class Running(unittest.TestCase):

    def main(self, api, *argv, started=True):
        summary = tempfile.NamedTemporaryFile('r', encoding='utf-8', suffix='.md', delete=False)
        self.addCleanup(os.remove, summary.name)
        lines = []
        with mock.patch.object(mn, 'start', return_value=started) as start, \
                mock.patch.object(mn, 'log', side_effect=lines.append):
            status = mn.main(['--repo', 'o/r', '--summary', summary.name] + list(argv), api=api)
        return status, start, lines, summary.read()

    def changed(self):
        return FakeGitHub(runs=[run(5, BASE)], compare={'%s...%s' % (BASE, SHA): ['engine/src/stack.cpp']})

    def test_a_night_with_a_change_starts_the_build(self):
        status, start, lines, summary = self.main(self.changed())
        self.assertEqual(status, 0)
        start.assert_called_once_with('o/r', 'build-macos.yml', 'main')
        self.assertIn('started build-macos.yml on main', lines)
        self.assertIn('### Nightly macOS build', summary)
        self.assertIn('- started build-macos.yml on main', summary)

    def test_a_night_without_one_starts_nothing(self):
        status, start, lines, summary = self.main(FakeGitHub(runs=[run(5, SHA)]))
        self.assertEqual(status, 0)
        start.assert_not_called()
        self.assertIn('nothing started', lines)

    def test_a_dry_run_starts_nothing(self):
        status, start, lines, _ = self.main(self.changed(), '--dry-run')
        self.assertEqual(status, 0)
        start.assert_not_called()
        self.assertIn('dry run: build-macos.yml would be started on main', lines)

    def test_github_refusing_fails_the_run(self):
        status, _, lines, summary = self.main(self.changed(), started=False)
        self.assertEqual(status, 1)
        self.assertIn('::error::GitHub did not start build-macos.yml on main', lines)
        self.assertIn('GitHub did not start', summary)


class TheWorkflows(unittest.TestCase):

    def test_a_merge_starts_no_macos_build(self):
        on = triggers('build-macos.yml')
        # pull requests, runs by hand (the nightly ones among them) and
        # releases do, and of the pushes to main only one that changes what
        # its caches are made from (test_build_paths.py)
        self.assertEqual(set(on), {'push', 'pull_request', 'workflow_dispatch', 'workflow_call'})
        self.assertEqual(on['push']['branches'], ['main'])
        for path in ('engine/src/stack.cpp', 'ide/Toolset/home.livecodescript', '.github/workflows/build-macos.yml',
                     'tools/oxt/package.py'):
            self.assertFalse(android_runs.matches(path, on['push']['paths']), path)

    def test_the_nightly_job(self):
        data = workflow('mac-nightly.yml')
        on = data.get('on', data.get(True))
        # no schedule since the nightly build (December 2026): its cutoff
        # (nightly.yml) makes the night's decision for every build, and
        # two schedules would start the macOS build twice
        self.assertNotIn('schedule', on)
        nightly = triggers('nightly.yml')
        # the night's start, and an hourly look that publishes, and takes the
        # night's cutoff when the 06:23 run never came
        self.assertEqual(nightly['schedule'][0]['cron'], '23 6 * * *')
        self.assertEqual([c['cron'] for c in nightly['schedule'][1:]], ['53 * * * *'])
        self.assertIn('workflow_dispatch', on)
        # a pull request that changes it tries it, as a dry run
        self.assertEqual(set(on['pull_request']['paths']), {'.github/workflows/mac-nightly.yml',
                                                            'tools/ci/mac_nightly.py',
                                                            'tools/ci/android_runs.py',
                                                            'tools/ci/workflow_paths.py'})
        self.assertEqual(data['permissions'], {'contents': 'read'})
        job = data['jobs']['start']
        self.assertEqual(job['permissions'], {'contents': 'read', 'actions': 'write'})
        self.assertEqual(job['runs-on'], 'ubuntu-24.04')
        self.assertLessEqual(job['timeout-minutes'], 10)
        self.assertEqual(job['if'], "github.event_name == 'pull_request' || github.ref == 'refs/heads/main'")
        checkout, step = job['steps']
        self.assertIs(checkout['with']['persist-credentials'], False)
        self.assertEqual(step['env']['DRY_RUN'], "${{ github.event_name == 'pull_request' && '--dry-run' || '' }}")
        self.assertEqual(step['env']['GH_TOKEN'], '${{ github.token }}')
        self.assertIn('python3 tools/ci/mac_nightly.py --repo "$GH_REPO" --branch main $DRY_RUN', step['run'])

    def test_no_build_starts_for_a_change_to_it_alone(self):
        for name in ('build-macos.yml', 'build-linux.yml', 'build-windows.yml'):
            ignore = triggers(name)['pull_request']['paths-ignore']
            for path in ('.github/workflows/mac-nightly.yml', 'tools/ci/mac_nightly.py',
                         '.github/workflows/nightly.yml', 'tools/ci/nightly.py'):
                with self.subTest(workflow=name, path=path):
                    self.assertTrue(android_runs.matches(path, ignore))

    def test_releases_take_main_s_builds_by_hand(self):
        # tag-release.yml tags a commit whose builds passed, and starts one
        # that has none; release.yml takes the packages of one that passed.
        # Both read main's runs started by a push or by hand.
        either = 'select(.event == "push" or .event == "workflow_dispatch")'
        tag = '\n'.join(s.get('run', '') for s in workflow('tag-release.yml')['jobs']['tag']['steps'])
        self.assertIn(either, tag)
        self.assertIn('gh workflow run "$wf" --ref main', tag)
        self.assertIn('main is built every night, not after every merge', tag)
        release = '\n'.join(s.get('run', '') for job in workflow('release.yml')['jobs'].values()
                            for s in job.get('steps', []))
        self.assertIn(either, release)
        self.assertIn('macos=$(find_run build-macos.yml OXT-Beyond-mac-universal)', release)

    def test_the_screenshots_branch_takes_main_s_builds_by_hand(self):
        data = workflow('ide-screenshots.yml')
        job = data['jobs']['publish']
        self.assertIn("github.event.workflow_run.event == 'push' || "
                      "github.event.workflow_run.event == 'workflow_dispatch'", job['if'])
        self.assertIn('github.event.workflow_run.head_repository.full_name == github.repository', job['if'])
        download = [s for s in job['steps'] if s.get('name') == 'Download the newest screenshots of each platform'][0]
        self.assertEqual(download['env']['EVENT'],
                         "${{ github.event_name == 'pull_request' && 'pull_request' || 'push,workflow_dispatch' }}")


if __name__ == '__main__':
    unittest.main()
