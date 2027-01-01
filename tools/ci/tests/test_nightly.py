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

"""The nightly build (tools/ci/nightly.py, .github/workflows/nightly.yml).

The cutoff takes main's newest commit only when a build uses something
that changed since the published nightly, starts the builds that commit
has none of, and records it in a draft; the plan publishes only when every
platform has a passed build of that commit (or of an earlier one
from which only files that build leaves out changed), never of a later
one; the files are checked as a release's are; and the nightly is never
taken for a release (its tag does not begin with v). GitHub's answers are
faked below.

  python3 -m unittest discover -s tools/ci/tests
"""

import argparse
import base64
import contextlib
import datetime
import io
import json
import os
import re
import shutil
import sys
import tempfile
import unittest
from unittest import mock

import yaml

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
WORKFLOWS = os.path.join(REPO, '.github', 'workflows')
sys.path.insert(0, os.path.join(REPO, 'tools', 'ci'))
sys.path.insert(0, os.path.join(REPO, 'tools', 'pages'))

import nightly  # noqa: E402
import release_assets  # noqa: E402

HEAD = 'c0ffee' + '0' * 34      # main's newest commit, the night's
DOCS = 'd0c500' + '0' * 34      # an earlier commit: only documentation since
OLD = 'bead00' + '0' * 34       # an earlier commit: the engine changed since
LATER = 'fade00' + '0' * 34     # a commit after the cutoff
LAST = '1a5700' + '0' * 34      # the published nightly's commit
CUT = '2026-12-10T06:23Z'


def run(rid, sha, event='push', conclusion='success', status='completed', attempt=1):
    return {'id': rid, 'head_sha': sha, 'event': event, 'conclusion': conclusion, 'status': status,
            'run_attempt': attempt}


def release(rid, tag, commit, draft=False, created='2026-12-10T06:23:00Z', cut=CUT):
    return {'id': rid, 'tag_name': tag, 'draft': draft, 'created_at': created,
            'body': nightly.mark(commit, cut) + '\n\ntext'}


ARTIFACTS = {'build-windows.yml': ['OXT-Beyond-win-x86_64'],
             'build-macos.yml': ['OXT-Beyond-mac-universal'],
             'build-linux.yml': ['OXT-Beyond-linux-x86_64', 'OXT-Beyond-linux-arm64', 'OXT-Beyond-Remote-Kit'],
             'linux-gtk3.yml': ['OXT-Beyond-linux-x86_64-gtk3', 'OXT-Beyond-linux-arm64-gtk3']}
# (what the notes command is given for them)
RUNS = {'windows': '1', 'macos': '2', 'linux': '3', 'linux-gtk3': '4'}


def checked(sha=HEAD, start=900):
    """Main's other checks, each with a run of the commit already."""
    return dict((wf, [run(start + i, sha, event='workflow_dispatch')]) for i, wf in enumerate(nightly.CHECKS))


class FakeGitHub(object):
    """GitHub's answers for repository o/r. compare: {'BASE...HEAD':
    (status, files)}; runs: {workflow: [run]} (main's other checks: one of
    HEAD each unless given); artifacts: {run id: names} (default: its
    workflow's); notes: {job id: messages}."""

    def __init__(self, head=HEAD, runs=None, compare=None, releases=(), nightly_release=None,
                 artifacts=None, notes=None, version='0.2.9'):
        self.head = head
        self.runs = dict(checked(), **(runs or {}))
        self.compare = {
            '%s...%s' % (DOCS, HEAD): ('ahead', ['README.md', 'changelog/9.md']),
            '%s...%s' % (OLD, HEAD): ('ahead', ['engine/src/stack.cpp']),
            '%s...%s' % (LATER, HEAD): ('behind', []),
        }
        self.compare.update(compare or {})
        self.releases = list(releases)
        self.nightly_release = nightly_release
        self.artifacts = artifacts or {}
        self.notes = notes or {}
        self.version = version
        self.asked = []

    def run_workflow(self, rid):
        for wf, runs in self.runs.items():
            if any(r['id'] == rid for r in runs):
                return wf
        return None

    def __call__(self, path):
        self.asked.append(path)
        if path == 'repos/o/r/commits/main':
            head = self.head
            if isinstance(head, list):
                # main moving: each read gives the next commit, then stays
                head = self.head.pop(0) if len(self.head) > 1 else self.head[0]
            return {'sha': head} if head else None
        if path.startswith('repos/o/r/releases?'):
            return list(self.releases) + ([self.nightly_release] if self.nightly_release else [])
        m = re.match(r'^repos/o/r/actions/workflows/([\w.-]+)/runs\?', path)
        if m:
            return {'workflow_runs': self.runs.get(m.group(1), [])}
        m = re.match(r'^repos/o/r/actions/runs/(\d+)/artifacts', path)
        if m:
            rid = int(m.group(1))
            names = self.artifacts.get(rid, ARTIFACTS.get(self.run_workflow(rid), []))
            return {'artifacts': [{'name': n, 'expired': False} for n in names]}
        m = re.match(r'^repos/o/r/actions/runs/(\d+)/jobs', path)
        if m:
            return {'jobs': [{'id': int(m.group(1)) * 10}]}
        m = re.match(r'^repos/o/r/check-runs/(\d+)/annotations', path)
        if m:
            return [{'message': x} for x in self.notes.get(int(m.group(1)), [])]
        if path.startswith('repos/o/r/compare/'):
            answer = self.compare.get(path[len('repos/o/r/compare/'):])
            if answer is None:
                return None
            status, files = answer
            return {'status': status, 'files': [{'filename': f} for f in files]}
        if path.startswith('repos/o/r/contents/ide/.version?ref='):
            return {'encoding': 'base64', 'content': base64.b64encode(self.version.encode()).decode()}
        return None


def every_platform(sha=HEAD, start=1):
    return dict((wf, [run(start + i, sha)]) for i, wf in enumerate(ARTIFACTS))


class Writes(object):
    def __init__(self, answer=None):
        self.calls = []
        self.answer = answer if answer is not None else {'id': 99}

    def __call__(self, method, path, fields=None):
        self.calls.append((method, path, fields))
        return self.answer


def args(**kw):
    defaults = {'repo': 'o/r', 'dry_run': False}
    defaults.update(kw)
    return argparse.Namespace(**defaults)


class TheCutoff(unittest.TestCase):

    def decide(self, api):
        return nightly.decide_cutoff(api, 'o/r', nightly.ignore_lists())

    def test_the_first_nightly(self):
        sha, why = self.decide(FakeGitHub())
        self.assertEqual(sha, HEAD)
        self.assertIn('no nightly is published yet', why[0])

    def test_a_nightly_of_the_commit_already(self):
        sha, why = self.decide(FakeGitHub(nightly_release=release(1, 'nightly-2026-12-09-0623', HEAD)))
        self.assertIsNone(sha)

    def test_documentation_alone_makes_no_new_nightly(self):
        api = FakeGitHub(nightly_release=release(1, 'nightly-2026-12-09-0623', LAST),
                         compare={'%s...%s' % (LAST, HEAD): ('ahead', ['README.md', 'changelog/9.md'])})
        sha, why = self.decide(api)
        self.assertIsNone(sha)
        self.assertIn('only files that no build uses', why[0])

    def test_a_change_one_build_uses_makes_one(self):
        # a file only the Windows build uses is enough: the nightly holds all
        api = FakeGitHub(nightly_release=release(1, 'nightly-2026-12-09-0623', LAST),
                         compare={'%s...%s' % (LAST, HEAD): ('ahead', ['README.md', 'engine/src/w32dc.cpp'])})
        sha, why = self.decide(api)
        self.assertEqual(sha, HEAD)
        self.assertIn('engine/src/w32dc.cpp', why[0])
        self.assertNotIn('README.md', why[0])

    def test_a_question_github_does_not_answer_makes_one(self):
        api = FakeGitHub(nightly_release=release(1, 'nightly-2026-12-09-0623', LAST))
        sha, why = self.decide(api)
        self.assertEqual(sha, HEAD)
        self.assertIn('could not all be read', why[0])

    def test_an_unreadable_main_makes_none(self):
        sha, _ = self.decide(FakeGitHub(head=None))
        self.assertIs(sha, False)

    def test_an_unreadable_main_fails_the_cutoff_so_it_stays_owed(self):
        # a cutoff job that passed is the night's (owed): one that could
        # not read main must fail, or no later run would take the night's
        status, why, writes, started = self.cut(FakeGitHub(head=None))
        self.assertEqual(status, 1)
        self.assertEqual((writes, started), ([], []))

    def test_nothing_due_passes(self):
        status, _, writes, _ = self.cut(FakeGitHub(nightly_release=release(7, 'nightly-2026-12-09-0623', HEAD)))
        self.assertEqual(status, 0)
        self.assertEqual(writes, [])

    def cut(self, api, dry_run=False, start_ok=True):
        writes, started = Writes(), []

        def start(repo, wf, branch):
            started.append(wf)
            return start_ok
        status, why = nightly.cutoff(args(dry_run=dry_run), api=api, write=writes, start=start,
                                     now=datetime.datetime(2026, 12, 10, 6, 23, tzinfo=datetime.timezone.utc))
        return status, why, writes.calls, started

    def test_starts_the_builds_the_commit_has_none_of_and_records_it(self):
        # Windows and Linux were built by the push; macOS was not, nor was
        # Linux with GTK 3
        runs = {'build-windows.yml': [run(1, HEAD)], 'build-linux.yml': [run(2, HEAD)],
                'build-macos.yml': [run(3, OLD, event='workflow_dispatch')],
                'linux-gtk3.yml': [run(4, OLD, event='workflow_dispatch')]}
        older = release(7, 'nightly-2026-12-09', OLD, draft=True)
        status, why, writes, started = self.cut(FakeGitHub(runs=runs, releases=[older]))
        self.assertEqual(status, 0)
        self.assertEqual(started, ['build-macos.yml', 'linux-gtk3.yml'])
        # the older night waiting for its builds is given up, with its tag
        self.assertEqual([w[:2] for w in writes], [
            ('DELETE', 'repos/o/r/releases/7'),
            ('DELETE', 'repos/o/r/git/refs/tags/nightly-2026-12-09'),
            ('DELETE', 'repos/o/r/git/refs/tags/nightly-2026-12-10-0623'),
            ('POST', 'repos/o/r/git/refs'),
            ('POST', 'repos/o/r/releases')])
        # the tag is made here, at the night's commit while it is main's
        # newest: the publish run makes none
        self.assertEqual(writes[3][2], {'ref': 'refs/tags/nightly-2026-12-10-0623', 'sha': HEAD})
        fields = writes[4][2]
        self.assertEqual(fields['tag_name'], 'nightly-2026-12-10-0623')
        self.assertEqual(fields['target_commitish'], HEAD)
        self.assertIs(fields['draft'], True)
        self.assertEqual(nightly.marked(fields), (HEAD, CUT))

    def test_no_tag_no_draft(self):
        class Refusing(Writes):
            def __call__(self, method, path, fields=None):
                self.calls.append((method, path, fields))
                return None if path.endswith('/git/refs') else self.answer
        writes = Refusing()
        status, why = nightly.cutoff(args(), api=FakeGitHub(), write=writes, start=lambda *a: True,
                                     now=datetime.datetime(2026, 12, 10, 6, 23, tzinfo=datetime.timezone.utc))
        self.assertEqual(status, 1)
        self.assertNotIn('repos/o/r/releases', [w[1] for w in writes.calls if w[0] == 'POST'])
        self.assertTrue(any('could not be made' in w for w in why))

    def test_the_newest_published_nightly_is_the_last(self):
        older = release(1, 'nightly-2026-12-08-0623', OLD, cut='2026-12-08T06:23Z')
        newer = release(2, 'nightly-2026-12-09-0623', LAST, cut='2026-12-09T06:23Z')
        draft = release(3, 'nightly-2026-12-10-0623', HEAD, draft=True, cut='2026-12-10T06:23Z')
        other = release(4, 'v0.2.9', HEAD)
        api = FakeGitHub(releases=[draft, older, other, newer])
        self.assertEqual(nightly.published(api, 'o/r')['id'], 2)
        self.assertEqual([r['id'] for r in nightly.published_all(api, 'o/r')], [2, 1])

    def test_a_dry_run_changes_nothing(self):
        runs = {'build-macos.yml': [run(3, OLD, event='workflow_dispatch')]}
        status, why, writes, started = self.cut(FakeGitHub(runs=runs), dry_run=True)
        self.assertEqual((status, writes, started), (0, [], []))
        self.assertTrue(any('dry run: build-macos.yml would be started' in w for w in why))

    def test_no_nightly_due_changes_nothing(self):
        status, _, writes, started = self.cut(FakeGitHub(nightly_release=release(1, 'nightly-2026-12-09-0623', HEAD)))
        self.assertEqual((status, writes, started), (0, [], []))

    def test_main_moving_while_builds_start_makes_the_newer_commit_the_night_s(self):
        # a dispatch builds main as it is then, so the draft records the
        # commit main points at once the builds are started
        runs = {'build-windows.yml': [run(1, HEAD)], 'build-linux.yml': [run(2, HEAD)],
                'build-macos.yml': [run(3, OLD, event='workflow_dispatch')]}
        api = FakeGitHub(head=[HEAD, HEAD, HEAD, HEAD, LATER], runs=runs)
        status, why, writes, started = self.cut(api)
        self.assertEqual(status, 0)
        self.assertTrue(any('main moved to %s' % LATER[:10] in w for w in why))
        self.assertEqual(writes[-1][2]['target_commitish'], LATER)
        self.assertIn(('POST', 'repos/o/r/git/refs', {'ref': 'refs/tags/nightly-2026-12-10-0623', 'sha': LATER}),
                      writes)
        self.assertEqual(nightly.marked(writes[-1][2])[0], LATER)

    def test_main_still_moving_after_every_round_records_nothing(self):
        commits = ['%02x' % i + '0' * 38 for i in range(1, 30)]
        status, why, writes, _ = self.cut(FakeGitHub(head=commits))
        # failed, so that the cutoff stays owed and a later run takes it
        self.assertEqual(status, 1)
        self.assertEqual([w for w in writes if w[0] == 'POST'], [])
        self.assertTrue(any('still moving' in w for w in why))

    def test_github_refusing_a_build_fails_the_run(self):
        status, _, _, _ = self.cut(FakeGitHub(), start_ok=False)
        self.assertEqual(status, 1)

    def test_a_night_after_merges_starts_every_build(self):
        # no merge starts one since 2026-12-25: main's newest runs are the
        # night's before
        runs = dict((wf, [run(i, OLD, event='workflow_dispatch')]) for i, wf in enumerate(ARTIFACTS, 1))
        status, _, writes, started = self.cut(FakeGitHub(runs=runs))
        self.assertEqual(status, 0)
        self.assertEqual(started, ['build-windows.yml', 'build-macos.yml', 'build-linux.yml', 'linux-gtk3.yml'])
        self.assertEqual(writes[-1][2]['target_commitish'], HEAD)


class MainsOtherChecks(unittest.TestCase):
    """The web IDE's and Android's checks of main, which no merge starts
    since 2026-12-25: the cutoff does (nightly.CHECKS)."""

    def cut(self, api, dry_run=False, refuse=()):
        writes, started = Writes(), []

        def start(repo, wf, branch):
            started.append((wf, branch))
            return wf not in refuse
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            status, why = nightly.cutoff(args(dry_run=dry_run), api=api, write=writes, start=start,
                                         now=datetime.datetime(2026, 12, 10, 6, 23, tzinfo=datetime.timezone.utc))
        return status, why, writes.calls, [wf for wf, branch in started if branch == 'main'], out.getvalue()

    def changed(self, *files, **kw):
        """Main, with its builds and files changed since the checks' runs."""
        runs = dict(every_platform(), **checked(OLD))
        return FakeGitHub(runs=runs, compare={'%s...%s' % (OLD, HEAD): ('ahead', list(files))}, **kw)

    def test_each_is_started_for_the_files_of_its_own_list(self):
        for files, wanted in ((['engine/src/stack.cpp'], ['web-ide.yml', 'android-engine.yml']),
                              (['ide/Toolset/home.livecodescript'], ['web-ide.yml', 'android-engine.yml']),
                              (['tools/pages/lessons/first.md'], ['web-ide.yml', 'android-engine.yml']),
                              (['tests/lcs/core/math.livecodescript'], ['android-engine.yml']),
                              (['tools/ci/android_check.py'], ['android-engine.yml', 'android.yml']),
                              (['ide/Toolset/palettes/standalone settings/'
                                'revstandalonesettingsandroidbehavior.livecodescript'],
                               ['web-ide.yml', 'android-engine.yml', 'android.yml']),
                              (['.github/workflows/web-ide.yml'], ['web-ide.yml']),
                              (['README.md', 'changelog/9.md', 'docs/guides/a.md', 'Installer/x.txt'], [])):
            with self.subTest(files=files):
                status, why, writes, started, _ = self.cut(self.changed(*files))
                self.assertEqual((status, started), (0, wanted))
                self.assertEqual([w for w in why if w.startswith('started')],
                                 ['started %s on main' % wf for wf in wanted])
                # and the night is recorded whatever they are
                self.assertEqual(writes[-1][2]['target_commitish'], HEAD)

    def test_after_the_builds(self):
        runs = dict((wf, [run(i, OLD)]) for i, wf in enumerate(list(ARTIFACTS) + ['web-ide.yml'], 1))
        _, _, _, started, _ = self.cut(FakeGitHub(runs=runs))
        self.assertEqual(started, ['build-windows.yml', 'build-macos.yml', 'build-linux.yml', 'linux-gtk3.yml',
                                   'web-ide.yml'])

    def test_also_on_a_night_without_a_nightly(self):
        # the site's scripts go into no package, so no nightly is due for
        # them, but the web IDE's checks are for them too
        api = self.changed('tools/pages/build_pages.py',
                           nightly_release=release(1, 'nightly-2026-12-09-0623', OLD))
        status, why, writes, started, _ = self.cut(api)
        self.assertIn('no new nightly', why[0])
        self.assertEqual((status, writes, started), (0, [], ['web-ide.yml', 'android-engine.yml']))

    def test_one_that_github_does_not_start_is_a_warning(self):
        # the night does not wait for it, and the next cutoff looks again
        status, why, writes, started, said = self.cut(self.changed('engine/src/stack.cpp'), refuse=('web-ide.yml',))
        self.assertEqual((status, started), (0, ['web-ide.yml', 'android-engine.yml']))
        self.assertIn('GitHub did not start web-ide.yml on main: the next cutoff looks again', why)
        self.assertIn('::warning::GitHub did not start web-ide.yml', said)
        self.assertNotIn('::error::', said)
        self.assertEqual(writes[-1][2]['target_commitish'], HEAD)

    def test_a_dry_run_starts_none(self):
        status, why, writes, started, _ = self.cut(self.changed('engine/src/stack.cpp'), dry_run=True)
        self.assertEqual((status, writes, started), (0, [], []))
        self.assertIn('dry run: web-ide.yml would be started on main', why)

    def test_none_when_main_cannot_be_read(self):
        # that cutoff fails and stays owed: the run that takes it starts them
        status, _, _, started, _ = self.cut(FakeGitHub(head=None))
        self.assertEqual((status, started), (1, []))

    def test_no_push_starts_them_and_the_cutoff_can(self):
        for wf in nightly.CHECKS:
            with self.subTest(workflow=wf):
                on = workflow(wf)[True]
                self.assertNotIn('push', on)
                self.assertIn('workflow_dispatch', on)
                # a run by hand with nothing filled in is the whole check
                for spec in ((on['workflow_dispatch'] or {}).get('inputs') or {}).values():
                    self.assertFalse(spec.get('required'), spec)
                # and the list the cutoff reads is the pull requests'
                got = nightly.mac_nightly.paths(os.path.join(WORKFLOWS, wf))
                self.assertGreater(len(got), 5)
                self.assertEqual(got, on['pull_request']['paths'])

    def test_a_list_that_cannot_be_read_is_every_file(self):
        real = nightly.mac_nightly.paths
        nightly.mac_nightly.paths = lambda path: []
        self.addCleanup(setattr, nightly.mac_nightly, 'paths', real)
        _, _, _, started, _ = self.cut(self.changed('README.md'))
        self.assertEqual(started, list(nightly.CHECKS))


def utc(text):
    return datetime.datetime.strptime(text, '%Y-%m-%dT%H:%M').replace(tzinfo=datetime.timezone.utc)


def cutoff_run(rid, started, conclusion='success', status='completed', event='schedule',
               name="Take the night's cutoff"):
    return {'id': rid, 'event': event,
            'jobs': [{'name': 'Is the night\'s cutoff owed', 'started_at': started,
                      'conclusion': 'success', 'status': 'completed'},
                     {'name': name, 'started_at': started, 'conclusion': conclusion, 'status': status}]}


class NightlyRuns(object):
    """The nightly workflow's runs on main and their jobs; None for runs
    means GitHub does not answer."""

    def __init__(self, runs, jobs_unreadable=False):
        self.runs = runs
        self.jobs_unreadable = jobs_unreadable
        self.asked = []

    def __call__(self, path):
        self.asked.append(path)
        if path.startswith('repos/o/r/actions/workflows/nightly.yml/runs?'):
            if self.runs is None:
                return None
            return {'workflow_runs': [dict((k, v) for k, v in r.items() if k != 'jobs') for r in self.runs]}
        m = re.match(r'^repos/o/r/actions/runs/(\d+)/jobs', path)
        if m and not self.jobs_unreadable:
            for r in self.runs or []:
                if r['id'] == int(m.group(1)):
                    return {'jobs': r['jobs']}
        return None


class TheNightsCutoffIsOwed(unittest.TestCase):
    """Whether a run finds the night's cutoff still to be taken (GitHub
    started no 06:23 run on 2026-12-13 or 2026-12-14)."""

    NOW = utc('2026-12-14T14:57')

    def test_the_night_begins_at_the_cutoff_time(self):
        self.assertEqual(nightly.night_start(utc('2026-12-14T14:57')), utc('2026-12-14T06:23'))
        self.assertEqual(nightly.night_start(utc('2026-12-14T06:23')), utc('2026-12-14T06:23'))
        self.assertEqual(nightly.night_start(utc('2026-12-14T06:22')), utc('2026-12-13T06:23'))
        self.assertEqual(nightly.night_start(utc('2026-12-14T00:13')), utc('2026-12-13T06:23'))

    def test_owed_when_no_cutoff_ran_tonight(self):
        # yesterday's cutoff, and a publish run tonight that took none
        api = NightlyRuns([cutoff_run(1, '2026-12-13T15:12:30Z', event='workflow_dispatch'),
                           cutoff_run(2, '2026-12-14T00:13:40Z', conclusion='skipped')])
        due, why = nightly.owed(api, 'o/r', self.NOW)
        self.assertTrue(due, why)
        # it reads the runs from an hour before the night began, on main
        self.assertIn('branch=main', api.asked[0])
        self.assertIn('created=%3E%3D2026-12-14T05%3A23%3A00Z', api.asked[0])

    def test_not_owed_once_a_cutoff_passed_tonight(self):
        for event in ('schedule', 'workflow_run', 'workflow_dispatch'):
            api = NightlyRuns([cutoff_run(3, '2026-12-14T07:46:57Z', event=event)])
            due, why = nightly.owed(api, 'o/r', self.NOW)
            self.assertFalse(due, event)

    def test_not_owed_while_one_is_running(self):
        api = NightlyRuns([cutoff_run(3, '2026-12-14T14:57:10Z', conclusion=None, status='in_progress')])
        self.assertFalse(nightly.owed(api, 'o/r', self.NOW)[0])

    def test_a_failed_or_waiting_cutoff_leaves_it_owed(self):
        api = NightlyRuns([cutoff_run(3, '2026-12-14T07:00:00Z', conclusion='failure'),
                           cutoff_run(4, '2026-12-14T08:00:00Z', conclusion=None, status='queued'),
                           cutoff_run(5, None, conclusion=None, status='waiting')])
        self.assertTrue(nightly.owed(api, 'o/r', self.NOW)[0])

    def test_this_run_and_pull_requests_do_not_count(self):
        api = NightlyRuns([cutoff_run(7, '2026-12-14T14:57:30Z', conclusion=None, status='in_progress'),
                           cutoff_run(8, '2026-12-14T09:00:00Z', event='pull_request')])
        self.assertTrue(nightly.owed(api, 'o/r', self.NOW, this_run='7')[0])
        self.assertFalse(nightly.owed(api, 'o/r', self.NOW)[0])

    def test_owed_when_github_does_not_say(self):
        # a second cutoff in a night replaces the first's draft; a missing
        # one is a night without a nightly
        self.assertTrue(nightly.owed(NightlyRuns(None), 'o/r', self.NOW)[0])
        api = NightlyRuns([cutoff_run(3, '2026-12-14T07:46:57Z')], jobs_unreadable=True)
        self.assertTrue(nightly.owed(api, 'o/r', self.NOW)[0])

    def test_reads_every_page(self):
        # a full first page of runs that took no cutoff, and the cutoff on
        # the second
        busy = NightlyRuns([{'id': 100 + i, 'event': 'workflow_run', 'jobs': []} for i in range(100)]
                           + [cutoff_run(3, '2026-12-14T07:46:57Z')])

        def api(path):
            answer = busy(path)
            if '/workflows/nightly.yml/runs?' in path:
                page = int(path.rsplit('&page=', 1)[1])
                answer['workflow_runs'] = answer['workflow_runs'][(page - 1) * 100:page * 100]
            return answer
        self.assertFalse(nightly.owed(api, 'o/r', self.NOW)[0])
        self.assertTrue(busy.asked[-2].endswith('&page=2'), busy.asked[-2:])

    def test_cutoff_if_due_takes_none_when_one_was_taken(self):
        api = NightlyRuns([cutoff_run(3, '2026-12-14T07:46:57Z')])
        write = Writes()
        started = []
        a = args(if_due=True)
        status, why = nightly.cutoff(a, api=api, write=write, start=lambda *x: started.append(x) or True,
                                     now=self.NOW)
        self.assertEqual(status, 0)
        self.assertEqual(write.calls, [])
        self.assertEqual(started, [])
        self.assertIs(a.taken, False)
        self.assertIn('taken by another run', why[-1])

    def test_cutoff_if_due_takes_it_when_owed(self):
        fake = FakeGitHub(runs=every_platform())
        nightly_runs = NightlyRuns([])

        def api(path):
            if '/workflows/nightly.yml/' in path:
                return nightly_runs(path)
            return fake(path)
        write = Writes()
        a = args(if_due=True)
        status, why = nightly.cutoff(a, api=api, write=write, start=lambda *x: True, now=self.NOW)
        self.assertEqual(status, 0, why)
        self.assertFalse(hasattr(a, 'taken'))
        self.assertTrue(any(m == 'POST' and p == 'repos/o/r/git/refs' for m, p, _ in write.calls), write.calls)

    def test_due_writes_its_output(self):
        out = tempfile.mkdtemp()
        try:
            path = os.path.join(out, 'out.txt')
            nightly.main(['due', '--repo', 'o/r', '--output', path, '--summary', ''], api=NightlyRuns([]))
            with open(path, encoding='utf-8') as f:
                self.assertEqual(f.read(), 'due=true\n')
            os.remove(path)
            nightly.main(['due', '--repo', 'o/r', '--output', path, '--summary', ''],
                         api=NightlyRuns([cutoff_run(3, nightly.stamp(
                             nightly.night_start(datetime.datetime.now(datetime.timezone.utc))))]))
            with open(path, encoding='utf-8') as f:
                self.assertEqual(f.read(), 'due=false\n')
        finally:
            shutil.rmtree(out)


class FindingTheBuilds(unittest.TestCase):

    def find(self, api, wf='build-windows.yml'):
        return nightly.find_build(api, 'o/r', wf, ARTIFACTS[wf], HEAD, nightly.ignore_lists()[wf])

    def test_the_gtk_3_build_leaves_out_what_the_other_linux_build_does(self):
        # Its workflow names no files that it leaves out. Without a list,
        # every change would ask for a new build, and a build of the commit
        # before a change to the documentation would not be the night's
        lists = nightly.ignore_lists()
        self.assertEqual(set(lists), set(ARTIFACTS))
        ours, theirs = lists['linux-gtk3.yml'], lists['build-linux.yml']
        self.assertGreater(len(ours), 50)
        # but it is built again for a change to its own workflow
        self.assertEqual(set(theirs) - set(ours), {'.github/workflows/linux-gtk3.yml'})
        self.assertEqual(set(ours) - set(theirs), set())
        for since, state in (['README.md', 'changelog/9.md'], 'ready'), (['.github/workflows/linux-gtk3.yml'], 'none'), \
                (['engine/src/lnxgtk3.h'], 'none'):
            api = FakeGitHub(runs={'linux-gtk3.yml': [run(5, LAST, event='workflow_dispatch')]},
                             compare={'%s...%s' % (LAST, HEAD): ('ahead', since)})
            self.assertEqual(self.find(api, 'linux-gtk3.yml')[0], state, since)

    def test_a_passed_build_of_the_commit(self):
        state, rid, _ = self.find(FakeGitHub(runs={'build-windows.yml': [run(5, HEAD)]}))
        self.assertEqual((state, rid), ('ready', 5))

    def test_one_of_an_earlier_commit_with_only_documentation_since(self):
        # the push of the documentation built nothing; the earlier build's
        # packages are the commit's
        state, rid, why = self.find(FakeGitHub(runs={'build-windows.yml': [run(5, DOCS)]}))
        self.assertEqual((state, rid), ('ready', 5))
        self.assertIn(DOCS[:10], why)

    def test_never_one_of_a_later_commit(self):
        # what was merged after the cutoff is not in the night's nightly
        state, rid, _ = self.find(FakeGitHub(runs={'build-windows.yml': [run(6, LATER), run(5, HEAD)]}))
        self.assertEqual((state, rid), ('ready', 5))
        state, rid, _ = self.find(FakeGitHub(runs={'build-windows.yml': [run(6, LATER)]}))
        self.assertEqual(state, 'none')

    def test_nor_one_of_a_commit_before_a_change_it_uses(self):
        state, _, _ = self.find(FakeGitHub(runs={'build-windows.yml': [run(5, OLD)]}))
        self.assertEqual(state, 'none')

    def test_a_build_still_running_is_waited_for(self):
        api = FakeGitHub(runs={'build-macos.yml': [run(5, HEAD, conclusion=None, status='in_progress')]})
        state, rid, _ = self.find(api, 'build-macos.yml')
        self.assertEqual((state, rid), ('waiting', 5))

    def test_a_failed_build(self):
        state, rid, _ = self.find(FakeGitHub(runs={'build-windows.yml': [run(5, HEAD, conclusion='failure')]}))
        self.assertEqual((state, rid), ('failed', 5))
        # a passed run of the same commit (run again) is taken
        api = FakeGitHub(runs={'build-windows.yml': [run(6, HEAD, conclusion='failure'), run(5, HEAD)]})
        self.assertEqual(self.find(api)[:2], ('ready', 5))

    def test_a_failed_or_cancelled_build_is_run_again_once(self):
        # 2026-12-19: both builds of the night's commit were cancelled,
        # replaced while they waited by a newer push; 2026-12-20: the
        # Windows build failed one check by chance. Each night was given up
        # until the next cutoff. Now the failed jobs run again, once
        for conclusion, said in (('failure', 'failed'), ('cancelled', 'was cancelled')):
            asked = []
            api = FakeGitHub(runs={'build-windows.yml': [run(5, HEAD, conclusion=conclusion)]})
            state, rid, why = nightly.find_build(api, 'o/r', 'build-windows.yml', ARTIFACTS['build-windows.yml'],
                                                 HEAD, nightly.ignore_lists()['build-windows.yml'],
                                                 retry=lambda r: asked.append(r) or True)
            self.assertEqual((state, rid, asked), ('waiting', 5, [5]))
            self.assertIn('run 5 %s; its failed jobs run again (attempt 2)' % said, why)

    def test_never_a_second_time(self):
        asked = []
        api = FakeGitHub(runs={'build-windows.yml': [run(5, HEAD, conclusion='failure', attempt=2)]})
        state, rid, _ = nightly.find_build(api, 'o/r', 'build-windows.yml', ARTIFACTS['build-windows.yml'],
                                           HEAD, nightly.ignore_lists()['build-windows.yml'],
                                           retry=lambda r: asked.append(r) or True)
        self.assertEqual((state, rid, asked), ('failed', 5, []))

    def test_not_when_github_refuses_nor_without_retry(self):
        api = FakeGitHub(runs={'build-windows.yml': [run(5, HEAD, conclusion='failure')]})
        state, _, _ = nightly.find_build(api, 'o/r', 'build-windows.yml', ARTIFACTS['build-windows.yml'],
                                         HEAD, nightly.ignore_lists()['build-windows.yml'],
                                         retry=lambda r: False)
        self.assertEqual(state, 'failed')
        self.assertEqual(self.find(api)[0], 'failed')

    def test_not_when_another_run_of_the_commit_passed_or_runs(self):
        for other in (run(4, HEAD), run(4, HEAD, conclusion=None, status='in_progress')):
            asked = []
            api = FakeGitHub(runs={'build-windows.yml': [run(5, HEAD, conclusion='failure'), other]})
            state, rid, _ = nightly.find_build(api, 'o/r', 'build-windows.yml', ARTIFACTS['build-windows.yml'],
                                               HEAD, nightly.ignore_lists()['build-windows.yml'],
                                               retry=lambda r: asked.append(r) or True)
            self.assertEqual((rid, asked), (4, []))
            self.assertIn(state, ('ready', 'waiting'))

    def test_pull_requests_runs_are_not_main_s_builds(self):
        state, _, _ = self.find(FakeGitHub(runs={'build-windows.yml': [run(5, HEAD, event='pull_request')]}))
        self.assertEqual(state, 'none')

    def test_packages_gone_or_left_out_are_not_taken(self):
        api = FakeGitHub(runs={'build-linux.yml': [run(5, HEAD)]}, artifacts={5: ['OXT-Beyond-linux-x86_64']})
        state, _, why = self.find(api, 'build-linux.yml')
        self.assertEqual(state, 'none')
        self.assertIn('no longer has OXT-Beyond-linux-arm64', why)
        api = FakeGitHub(runs={'build-windows.yml': [run(5, HEAD)]},
                         notes={50: ['xTalk Suite extensions left out (no_xtalk_extensions)']})
        state, _, why = self.find(api)
        self.assertEqual(state, 'none')
        self.assertIn('left something out', why)


class ThePlan(unittest.TestCase):

    def plan(self, api):
        return nightly.plan(args(), api=api)

    def test_ready_when_every_platform_has_its_build(self):
        draft = release(9, 'nightly-2026-12-10', HEAD, draft=True)
        outputs, why = self.plan(FakeGitHub(runs=every_platform(), releases=[draft]))
        self.assertEqual(outputs['ready'], 'true')
        self.assertEqual(outputs['draft'], '9')
        self.assertEqual(outputs['draft-tag'], 'nightly-2026-12-10')
        self.assertEqual(outputs['commit'], HEAD)
        self.assertEqual(outputs['cutoff'], CUT)
        self.assertEqual(outputs['version'], '0.2.9')
        self.assertEqual((outputs['windows-run'], outputs['macos-run'], outputs['linux-run'],
                          outputs['linux-gtk3-run']), ('1', '2', '3', '4'))
        self.assertEqual((outputs['windows-commit'], outputs['macos-commit'], outputs['linux-commit'],
                          outputs['linux-gtk3-commit']), (HEAD, HEAD, HEAD, HEAD))
        self.assertEqual(outputs['failed'], 'false')

    def test_each_platform_s_commit_is_its_run_s(self):
        # A build of an earlier commit, with only files it leaves out
        # changed since, is taken: its packages name that commit as their
        # .commit, so the packs and the notes are given it (bwmilby's
        # components, openxtalk.org t=2420)
        runs = every_platform()
        runs['build-windows.yml'] = [run(1, DOCS)]
        draft = release(9, 'nightly-2026-12-10', HEAD, draft=True)
        outputs, _ = self.plan(FakeGitHub(runs=runs, releases=[draft]))
        self.assertEqual(outputs['ready'], 'true')
        self.assertEqual((outputs['commit'], outputs['windows-commit'], outputs['linux-commit']), (HEAD, DOCS, HEAD))

    def test_no_commit_for_a_platform_that_is_not_ready(self):
        runs = every_platform()
        runs['build-macos.yml'] = [run(2, HEAD, conclusion='failure')]
        draft = release(9, 'nightly-2026-12-10', HEAD, draft=True)
        outputs, _ = self.plan(FakeGitHub(runs=runs, releases=[draft]))
        self.assertEqual((outputs['macos-commit'], outputs['windows-commit']), ('', HEAD))

    def test_a_failed_build_is_said(self):
        # (the run that took the cutoff stops waiting on it)
        runs = every_platform()
        runs['build-macos.yml'] = [run(2, HEAD, conclusion='failure')]
        draft = release(9, 'nightly-2026-12-10', HEAD, draft=True)
        outputs, _ = self.plan(FakeGitHub(runs=runs, releases=[draft]))
        self.assertEqual((outputs['ready'], outputs['failed']), ('false', 'true'))

    def test_with_retry_a_failed_build_runs_again_and_the_night_waits(self):
        runs = every_platform()
        runs['build-windows.yml'] = [run(1, HEAD, conclusion='failure')]
        draft = release(9, 'nightly-2026-12-10', HEAD, draft=True)
        writes = Writes(answer={})
        outputs, why = nightly.plan(args(retry=True), api=FakeGitHub(runs=runs, releases=[draft]), write=writes)
        self.assertEqual(writes.calls, [('POST', 'repos/o/r/actions/runs/1/rerun-failed-jobs', None)])
        self.assertEqual((outputs['ready'], outputs['failed']), ('false', 'false'))
        self.assertIn('Windows: run 1 failed; its failed jobs run again (attempt 2)', why)
        # GitHub refusing it (None): the night is failed, as before
        outputs, _ = nightly.plan(args(retry=True), api=FakeGitHub(runs=runs, releases=[draft]),
                                  write=lambda *a, **k: None)
        self.assertEqual(outputs['failed'], 'true')
        # without --retry (a pull request's run) nothing is written
        writes = Writes()
        outputs, _ = nightly.plan(args(), api=FakeGitHub(runs=runs, releases=[draft]), write=writes)
        self.assertEqual((writes.calls, outputs['failed']), ([], 'true'))

    def test_not_ready_while_one_is_missing(self):
        runs = every_platform()
        runs['build-macos.yml'] = [run(2, HEAD, conclusion=None, status='queued')]
        draft = release(9, 'nightly-2026-12-10', HEAD, draft=True)
        outputs, why = self.plan(FakeGitHub(runs=runs, releases=[draft]))
        self.assertEqual(outputs['ready'], 'false')
        self.assertIn('macOS: run 2 has not finished', why)

    def test_the_two_linux_downloads_go_out_together(self):
        runs = every_platform()
        runs['linux-gtk3.yml'] = []
        draft = release(9, 'nightly-2026-12-10', HEAD, draft=True)
        outputs, why = self.plan(FakeGitHub(runs=runs, releases=[draft]))
        self.assertEqual(outputs['ready'], 'false')
        self.assertIn('Linux with GTK 3: no build of %s on main yet' % HEAD[:10], why)

    def test_the_newest_draft_is_the_night(self):
        drafts = [release(8, 'nightly-2026-12-09', OLD, draft=True, created='2026-12-09T06:23:00Z'),
                  release(9, 'nightly-2026-12-10', HEAD, draft=True)]
        outputs, _ = self.plan(FakeGitHub(runs=every_platform(), releases=drafts))
        self.assertEqual(outputs['draft'], '9')

    def test_nothing_waiting(self):
        # a published release, or a draft of something else, is not a night
        others = [release(1, 'nightly-2026-12-09-0623', LAST), release(2, 'v0.3.0', HEAD, draft=True)]
        outputs, why = self.plan(FakeGitHub(runs=every_platform(), releases=others))
        self.assertEqual(outputs, {'ready': 'false'})
        self.assertIn('no nightly is waiting', why[0])


class TheFiles(unittest.TestCase):

    def setUp(self):
        self.dir = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.dir)
        self.artifacts = os.path.join(self.dir, 'artifacts')
        for artifact, _, names in nightly.expected('0.2.9'):
            folder = os.path.join(self.artifacts, artifact)
            os.makedirs(folder)
            lines = []
            for name in names:
                with open(os.path.join(folder, name), 'w') as f:
                    f.write(name)
                lines.append('%s  %s' % (release_assets.sha256(os.path.join(folder, name)), name))
            with open(os.path.join(folder, 'SHA256SUMS'), 'w') as f:
                f.write('\n'.join(lines) + '\n')

    def test_the_artifacts_in_one_folder(self):
        out = os.path.join(self.dir, 'out')
        problems = nightly.assemble('0.2.9', self.artifacts, out, log=lambda *a: None)
        self.assertEqual(list(problems), [])
        names = sorted(os.listdir(out))
        self.assertIn('OXT-Beyond-0.2.9-win-x86_64-setup.exe', names)
        self.assertIn('OXT-Beyond-0.2.9-mac-universal.dmg', names)
        self.assertIn('OXT-Beyond-0.2.9-linux-arm64.AppImage', names)
        # each Linux download with GTK 2 and with GTK 3: the one to take first
        # has no GTK in its name
        for arch in ('x86_64', 'arm64'):
            for end in ('.tar.xz', '-core.tar.xz', '.AppImage'):
                self.assertIn('OXT-Beyond-0.2.9-linux-%s%s' % (arch, end), names)
                self.assertIn('OXT-Beyond-0.2.9-linux-%s-gtk%d%s' % (arch, 5 - release_assets.LINUX_GTK, end), names)
        # the components a Core download leaves out, packed in the publish
        # job as a release's are, so that a Core nightly can add them
        self.assertIn('OXT-Beyond-0.2.9-components.txt', names)
        self.assertIn('OXT-Beyond-0.2.9-runtime-windows-x86-64.zip', names)
        # not the files the release workflow builds itself
        self.assertFalse([n for n in names if n.endswith(('web-ide.zip', 'web-bundle.zip', '.lce'))])
        with open(os.path.join(out, 'SHA256SUMS')) as f:
            self.assertEqual(len(f.read().splitlines()), len(names) - 1)

    def test_and_beyond_remote_s_kit_which_a_release_has_not(self):
        out = os.path.join(self.dir, 'out')
        problems = nightly.assemble('0.2.9', self.artifacts, out, log=lambda *a: None)
        self.assertEqual(list(problems), [])
        self.assertIn('OXT-Beyond-0.2.9-remote-kit.zip', os.listdir(out))
        with open(os.path.join(out, 'SHA256SUMS')) as f:
            self.assertIn('  OXT-Beyond-0.2.9-remote-kit.zip', f.read())
        # a release takes none of it, and has no file of that name
        for artifact, _, _ in nightly.NIGHTLY_ONLY:
            self.assertIn(artifact, nightly.ARTIFACTS)
            self.assertNotIn(artifact, [a for a, _, _ in release_assets.ASSETS])
        self.assertNotIn('OXT-Beyond-0.2.9-remote-kit.zip', release_assets.release_files('0.2.9'))
        # the Linux build is the one that makes it (as a nightly takes its
        # packages: from the run plan found for that platform)
        self.assertIn('OXT-Beyond-Remote-Kit', dict((p, a) for p, _, a in nightly.PLATFORMS)['linux'])

    def test_a_kit_missing_is_refused(self):
        shutil.rmtree(os.path.join(self.artifacts, 'OXT-Beyond-Remote-Kit'))
        problems = nightly.assemble('0.2.9', self.artifacts, os.path.join(self.dir, 'out'), log=lambda *a: None)
        self.assertTrue(any('OXT-Beyond-Remote-Kit' in p and 'not downloaded' in p for p in problems))

    def test_a_kit_of_another_name_is_refused(self):
        folder = os.path.join(self.artifacts, 'OXT-Beyond-Remote-Kit')
        os.rename(os.path.join(folder, 'OXT-Beyond-0.2.9-remote-kit.zip'), os.path.join(folder, 'OXT-Beyond-Remote-Kit.zip'))
        problems = nightly.assemble('0.2.9', self.artifacts, os.path.join(self.dir, 'out'), log=lambda *a: None)
        self.assertTrue(any('OXT-Beyond-0.2.9-remote-kit.zip is missing' in p for p in problems), problems)

    def test_a_file_that_changed_is_refused(self):
        with open(os.path.join(self.artifacts, 'OXT-Beyond-mac-universal', 'OXT-Beyond-0.2.9-mac-universal.dmg'),
                  'w') as f:
            f.write('something else')
        out = os.path.join(self.dir, 'out')
        problems = nightly.assemble('0.2.9', self.artifacts, out, log=lambda *a: None)
        self.assertTrue(any('does not match' in p for p in problems))
        self.assertFalse(os.path.exists(out))

    def test_missing_components_are_refused(self):
        shutil.rmtree(os.path.join(self.artifacts, 'OXT-Beyond-components'))
        problems = nightly.assemble('0.2.9', self.artifacts, os.path.join(self.dir, 'out'), log=lambda *a: None)
        self.assertTrue(any('OXT-Beyond-components' in p and 'not downloaded' in p for p in problems), problems)

    def test_a_missing_artifact_is_refused(self):
        shutil.rmtree(os.path.join(self.artifacts, 'OXT-Beyond-linux-arm64'))
        problems = nightly.assemble('0.2.9', self.artifacts, os.path.join(self.dir, 'out'), log=lambda *a: None)
        self.assertTrue(any('not downloaded' in p for p in problems))

    def test_the_notes(self):
        text = nightly.notes(HEAD, CUT, '0.2.9', RUNS,
                             'https://github.com', 'o/r',
                             generated='* A fix by @someone in https://github.com/o/r/pull/720',
                             sums='abc  OXT-Beyond-0.2.9-mac-universal.dmg')
        self.assertEqual(nightly.marked({'body': text}), (HEAD, CUT))
        self.assertIn('not a release', text)
        self.assertIn('2026-12-10 06:23 UTC', text)
        self.assertIn('https://github.com/o/r/commit/%s' % HEAD, text)
        self.assertIn('[run 2](https://github.com/o/r/actions/runs/2)', text)
        self.assertIn('Linux with GTK 3: [run 4](https://github.com/o/r/actions/runs/4)', text)
        self.assertIn('## Changes since the last release', text)
        # where a Core nightly's components come from
        self.assertIn('Tools > Components... installs them from the nightly it came from', text)
        self.assertIn('OXT-Beyond-0.2.9-mac-universal.dmg', text)
        # what the kit's zip is, and that a release does not carry it
        self.assertIn('`OXT-Beyond-0.2.9-remote-kit.zip` is Beyond Remote\'s kit, experimental', text)
        self.assertIn('Releases do not carry the kit yet.', text)
        # a community effort: no bylines (the project's rule), GitHub's
        # list of changes included
        self.assertNotIn('Seth', text)
        self.assertNotIn('@someone', text)
        self.assertIn('* A fix (https://github.com/o/r/pull/720)', text)

    def test_which_linux_download_to_take(self):
        # and what the other is, by the GTK of the one to take first
        for gtk, other, external in ((2, 'gtk3', 'An old external that uses GTK 2 itself does not work in it.'),
                                     (3, 'gtk2', 'for a stack with an old external that uses GTK 2 itself, which does '
                                                 'not work in the other.')):
            with self.subTest(gtk=gtk), mock.patch.object(release_assets, 'LINUX_GTK', gtk):
                text = nightly.notes(HEAD, CUT, '0.2.9', RUNS, 'https://github.com', 'o/r')
                self.assertIn('Take the one without `%s` in its name first' % other, text)
                self.assertIn('with `-%s` are the same program' % other, text)
                self.assertIn(external, text)
                self.assertNotIn('`-gtk%d`' % gtk, text)

    def test_the_changes_are_sorted_by_system(self):
        # titles of 0.2.10's nightlies, and where a reader looks for them
        every, project = nightly.EVERY, nightly.PROJECT
        for title, section in (
                ('macOS: a screen update keeps the value a function is returning', 'macOS'),
                ('Linux: print to a printer, and use what the print dialogs give', 'Linux'),
                ('Browser widget, Windows: a page that needs a name and a password asks for them in a box', 'Windows'),
                ('Windows: the installer asks once', 'Windows'),
                ('The GTK 3 build starts in GNOME 50', 'Linux'),
                ('Server: a page that ends early is sent whole', 'Server and Private Back Ends'),
                ('Private Back Ends: a call is sent once', 'Server and Private Back Ends'),
                ('Web IDE: a stack opens from an address', 'Web'),
                ('Android: the keyboard hides', 'Android and iOS'),
                ('CI: LiveCode 9.6.3\'s Android engine is not run with three tests', project),
                ('Website: the pages for LiveCode users offer 0.2.10', project),
                # about several systems, or not surely about one: where everybody reads
                ('Fields: a flaggedRange that ends before it starts no longer crashes the engine', every),
                ('Browsers: no calls to Google by themselves, and revBrowser on Linux desktops; '
                 'Linux: a window has the size a script gave it last', every),
                ('Printing on Windows: check marks are as large on a page as on the screen; '
                 'Linux: accents no longer end the engine', every),
                ('Text with no width of its own, emoji on Linux, Undo after typing over a selection', every),
                ('Windows and macOS: a dialog has its owner\'s colours', every),
                # the plural, not the system
                ('Windows stay where they were put', every),
                ('Windows and dialogs in their owner\'s colours', every),
                ('IDE windows: nothing cut off or out of place', every)):
            self.assertEqual(nightly.change_section(title), section, title)

    def test_the_sorted_list_loses_nothing(self):
        changes = ("## What's Changed\n"
                   '* Linux: b (https://github.com/o/r/pull/3)\n'
                   '* Groups: a (https://github.com/o/r/pull/2)\n'
                   '* Linux: c (https://github.com/o/r/pull/1)\n'
                   '* CI: d (https://github.com/o/r/pull/4)\n'
                   '\n\n**Full Changelog**: https://github.com/o/r/compare/v1...v2\n')
        self.assertEqual(nightly.sorted_changes(changes),
                         '### %s\n\n* Groups: a (https://github.com/o/r/pull/2)\n\n'
                         '### Linux\n\n* Linux: b (https://github.com/o/r/pull/3)\n'
                         '* Linux: c (https://github.com/o/r/pull/1)\n\n'
                         '### %s\n\n* CI: d (https://github.com/o/r/pull/4)\n\n'
                         '**Full Changelog**: https://github.com/o/r/compare/v1...v2'
                         % (nightly.EVERY, nightly.PROJECT))
        # the changelog's own lines, which a repository with no release has
        self.assertEqual(nightly.sorted_changes('- macOS: a (#1)\n- Fields: b (#2)\n'),
                         '### %s\n\n* Fields: b (#2)\n\n### macOS\n\n* macOS: a (#1)' % nightly.EVERY)
        # an address that names a system does not sort the change
        self.assertEqual(nightly.sorted_changes('* Fields: b (https://github.com/o/Linux/pull/2)'),
                         '### %s\n\n* Fields: b (https://github.com/o/Linux/pull/2)' % nightly.EVERY)
        # and what is not such a list stays as it is
        self.assertEqual(nightly.sorted_changes('No changes.\n'), 'No changes.')

    def test_a_development_repository_s_notes_are_for_the_public_one(self):
        self.assertTrue(nightly.READ_IN)
        for dev, public in nightly.READ_IN.items():
            text = nightly.notes(HEAD, CUT, '0.2.9', RUNS, 'https://github.com', dev)
            self.assertIn('https://github.com/%s/releases?q=nightly' % public, text)
            self.assertIn('https://github.com/%s/commit/%s' % (public, HEAD), text)
            # (the runs are where they ran)
            self.assertIn('[run 2](https://github.com/%s/actions/runs/2)' % dev, text)
            self.assertNotIn('%s/releases' % dev, text)

    def test_the_notes_name_each_build_s_commit(self):
        # an IDE finds its nightly by the commit it was built from, which
        # can be earlier than the night's (find_build)
        text = nightly.notes(HEAD, CUT, '0.2.9', RUNS, 'https://github.com', 'o/r',
                             builds={'windows': DOCS, 'macos': HEAD, 'linux': HEAD, 'linux-gtk3': HEAD})
        lines = text.split('\n')
        self.assertEqual(lines[0], nightly.mark(HEAD, CUT))
        self.assertEqual(lines[1:3], sorted([nightly.built(DOCS), nightly.built(HEAD)]))
        self.assertEqual(nightly.marked({'body': text}), (HEAD, CUT))
        self.assertEqual(text.count(nightly.built(HEAD)), 1)

    def test_the_notes_command_needs_each_build_s_commit(self):
        out = os.path.join(tempfile.mkdtemp(), 'notes.md')
        self.addCleanup(shutil.rmtree, os.path.dirname(out))
        base = ['notes', '--repo', 'o/r', '--commit', HEAD, '--cutoff', CUT, '--version', '0.2.9',
                '--runs', 'windows=1,macos=2,linux=3,linux-gtk3=4', '--out', out]
        two = 'windows=%s,macos=%s' % (DOCS, HEAD)
        self.assertEqual(nightly.main(base + ['--builds', '%s,linux=%s,linux-gtk3=%s' % (two, HEAD, HEAD)]), 0)
        with open(out, encoding='utf-8') as f:
            self.assertIn(nightly.built(DOCS), f.read())
        for bad in (two, '%s,linux=%s' % (two, HEAD), '%s,linux=%s,linux-gtk3=abc' % (two, HEAD),
                    '%s,linux=%s,linux-gtk3=' % (two, HEAD)):
            with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
                nightly.main(base + ['--builds', bad])


def workflow(name):
    with open(os.path.join(WORKFLOWS, name), encoding='utf-8') as f:
        return yaml.safe_load(f)


class TheWorkflow(unittest.TestCase):

    def setUp(self):
        self.data = workflow('nightly.yml')
        self.on = self.data.get('on', self.data.get(True))

    def publish_script(self):
        return [s for s in self.data['jobs']['publish']['steps']
                if s.get('name') == 'Check the packages and publish them as the nightly'][0]['run']

    def test_triggers(self):
        # the night's start, and a look every hour for a night whose
        # builds have passed (the builds the cutoff starts wake no
        # workflow_run: they were started with the workflow's token), which
        # takes the cutoff too when the 06:23 run never came
        crons = [c['cron'] for c in self.on['schedule']]
        self.assertEqual(crons, ['23 6 * * *', '53 * * * *'])
        # the first schedule is the night's start that nightly.py counts from
        minute, hour = crons[0].split()[:2]
        self.assertEqual((int(hour), int(minute)), nightly.CUTOFF_AT)
        self.assertEqual(self.on['workflow_run']['branches'], ['main'])
        self.assertEqual(set(self.on['workflow_run']['workflows']),
                         {'Build (Windows)', 'Build (Linux)', 'GTK 3 build (Linux)', 'Build (macOS)'})
        self.assertEqual(sorted(self.on['workflow_run']['workflows']),
                         sorted(workflow(wf)['name'] for _, wf, _ in nightly.PLATFORMS))
        self.assertIn('.github/workflows/nightly.yml', self.on['pull_request']['paths'])
        self.assertIn('tools/ci/nightly.py', self.on['pull_request']['paths'])
        self.assertIn('tools/ci/release_notes.py', self.on['pull_request']['paths'])

    def test_any_run_on_main_takes_an_owed_cutoff(self):
        # 2026-12-13 and 2026-12-14: GitHub never started the 06:23 run,
        # and the cutoff was started by hand. Every run on main asks
        # whether the night's cutoff is owed, and takes it when it is
        jobs = self.data['jobs']
        self.assertEqual(jobs['cutoff']['name'], nightly.CUTOFF_JOB)
        due_if = jobs['due']['if']
        self.assertIn("github.ref == 'refs/heads/main'", due_if)
        self.assertNotIn('github.event.schedule', due_if)
        self.assertIn("!(github.event_name == 'workflow_dispatch' && inputs.cutoff)", due_if)
        self.assertIn('nightly.py due', jobs['due']['steps'][2]['run'])
        self.assertEqual(jobs['due']['outputs']['due'], '${{ steps.due.outputs.due }}')
        cut = jobs['cutoff']
        self.assertEqual(cut['needs'], 'due')
        self.assertIn('!cancelled()', cut['if'])
        self.assertIn("needs.due.outputs.due == 'true'", cut['if'])
        self.assertIn("(github.event_name == 'workflow_dispatch' && inputs.cutoff)", cut['if'])
        self.assertNotIn('github.event.schedule', cut['if'])
        # asked again under the cutoff's lock, but for a run by hand that
        # asks for a new cutoff
        step = cut['steps'][2]
        self.assertIn('$IF_DUE', step['run'])
        self.assertIn("'--if-due'", step['env']['IF_DUE'])
        self.assertIn("!(github.event_name == 'workflow_dispatch' && inputs.cutoff)", step['env']['IF_DUE'])
        self.assertEqual(cut['outputs']['taken'], '${{ steps.cutoff.outputs.taken }}')
        # the queue: one cutoff at a time
        self.assertIs(cut['concurrency']['cancel-in-progress'], False)
        # a run whose cutoff was skipped still publishes
        self.assertIn('!cancelled()', jobs['publish']['if'])
        self.assertEqual(jobs['publish']['needs'], 'cutoff')

    def test_it_builds_nothing(self):
        with open(os.path.join(WORKFLOWS, 'nightly.yml'), encoding='utf-8') as f:
            text = f.read()
        self.assertNotIn('uses: ./.github/workflows/', text)
        for job in self.data['jobs'].values():
            self.assertEqual(job['runs-on'], 'ubuntu-24.04')

    def test_every_artifact_a_nightly_takes_is_downloaded_from_its_platform_s_run(self):
        steps = self.data['jobs']['publish']['steps']
        got = {}
        for step in steps:
            if str(step.get('uses', '')).startswith('actions/download-artifact@'):
                w = step['with']
                got[w['name']] = (w['path'], w['run-id'])
        for platform, _, artifacts in nightly.PLATFORMS:
            for artifact in artifacts:
                self.assertIn(artifact, got)
                path, run_id = got[artifact]
                self.assertEqual(path, '${{ runner.temp }}/artifacts/' + artifact)
                self.assertEqual(run_id, '${{ steps.plan.outputs.%s-run }}' % platform)
        self.assertEqual(set(got), set(nightly.ARTIFACTS))

    def test_the_notes_are_given_every_platform_s_run_and_commit(self):
        env = [step['env'] for step in self.data['jobs']['publish']['steps'] if 'RUNS' in step.get('env', {})][0]
        for key, what in ('RUNS', 'run'), ('BUILDS', 'commit'):
            self.assertEqual(env[key], ','.join('%s=${{ steps.plan.outputs.%s-%s }}' % (p, p, what)
                                                for p, _, _ in nightly.PLATFORMS))

    def test_the_linux_build_packs_the_kit_the_nightly_takes(self):
        build = workflow('build-linux.yml')
        steps = build['jobs']['package']['steps']
        made = [s for s in steps if s.get('name') == 'Beyond Remote kit'][0]
        sent = [s for s in steps if s.get('name') == 'Upload the Beyond Remote kit'][0]
        self.assertIn('zip="OXT-Beyond-$version-remote-kit.zip"', made['run'])
        self.assertIn('remote_kit.py pack --out "$RUNNER_TEMP/remote-kit/$zip"', made['run'])
        self.assertIn('sha256sum "$zip" > SHA256SUMS', made['run'])
        self.assertEqual(sent['with']['name'], 'OXT-Beyond-Remote-Kit')
        self.assertEqual(sent['with']['path'], '${{ runner.temp }}/remote-kit')
        # as long as the packages are kept, so that a run plan takes still has it
        package = [s for s in build['jobs']['package-done']['steps'] if s.get('name') == 'Upload the package'][0]
        self.assertEqual(sent['with']['retention-days'], package['with']['retention-days'])

    def test_permissions(self):
        self.assertEqual(self.data['permissions'], {'contents': 'read'})
        jobs = self.data['jobs']
        self.assertEqual(jobs['due']['permissions'], {'contents': 'read', 'actions': 'read'})
        self.assertEqual(jobs['cutoff']['permissions'], {'contents': 'write', 'actions': 'write'})
        # actions: write to run a failed build of the night's commit again
        self.assertEqual(jobs['publish']['permissions'], {'contents': 'write', 'actions': 'write'})
        steps = dict((st.get('name'), st) for st in jobs['publish']['steps'])
        self.assertIn('--retry', steps["Wait for the night's builds"]['run'])
        self.assertIn("github.event_name != 'pull_request'", steps["Wait for the night's builds"]['if'])
        plan = steps["Find main's builds of the night's commit"]
        self.assertIn('$RETRY', plan['run'])
        self.assertEqual(plan['env']['RETRY'], "${{ github.event_name != 'pull_request' && '--retry' || '' }}")
        for job in jobs.values():
            limit, checkout = job['steps'][:2]
            self.assertEqual(limit['name'], "Limit git's fetches")
            self.assertIs(checkout['with']['persist-credentials'], False)

    def test_a_pull_request_is_a_dry_run(self):
        cut = self.data['jobs']['cutoff']['steps'][2]
        self.assertEqual(cut['env']['DRY_RUN'], "${{ github.event_name == 'pull_request' && '--dry-run' || '' }}")
        for step in self.data['jobs']['publish']['steps'][2:]:
            if step.get('id') == 'plan':
                continue  # it only reads
            self.assertIn("github.event_name != 'pull_request'", step['if'], step['name'])

    def test_only_main_s_builds_wake_it(self):
        cond = self.data['jobs']['publish']['if']
        self.assertIn("github.event.workflow_run.event == 'push'", cond)
        self.assertIn('github.event.workflow_run.head_repository.full_name == github.repository', cond)

    def test_published_where_the_draft_stands_never_the_latest(self):
        publish = self.publish_script()
        # the files go into the draft, are checked, and then it is published
        upload = publish.index('gh release upload "$DRAFT_TAG" ./* --clobber')
        checked = publish.index('release_assets.py check-uploaded')
        made = publish.index('gh api -X PATCH "repos/$GH_REPO/releases/$DRAFT" -F draft=false -F prerelease=true')
        self.assertLess(upload, checked)
        self.assertLess(checked, made)
        self.assertIn('-f make_latest=false', publish)
        # the older nightlies go only once the new one is out
        self.assertLess(made, publish.index('nightly.py retire --repo "$GH_REPO" --keep "$DRAFT"'))

    def test_the_run_that_took_the_cutoff_publishes_the_night(self):
        # the builds the cutoff starts wake no workflow_run (they are
        # started with the workflow's token), and GitHub's schedules came
        # hours late on 2026-12-11: the cutoff's own run waits and publishes
        job = self.data['jobs']['publish']
        wait = [s for s in job['steps'] if s.get('name') == "Wait for the night's builds"][0]
        self.assertEqual(wait['if'], "needs.cutoff.result == 'success' && needs.cutoff.outputs.taken != 'false' && "
                                     "github.event_name != 'pull_request'")
        names = [s.get('name') for s in job['steps']]
        self.assertLess(names.index("Wait for the night's builds"), names.index("Find main's builds of the night's commit"))
        for stop in ('ready=true', 'failed=true', '^draft='):
            self.assertIn(stop, wait['run'])
        self.assertIn('sleep 300', wait['run'])
        self.assertEqual(job['timeout-minutes'],
                         "${{ needs.cutoff.result == 'success' && needs.cutoff.outputs.taken != 'false' && 360 || 60 }}")
        # never longer than GitHub lets a job run
        self.assertLessEqual(int(re.search(r'seq 1 (\d+)', wait['run']).group(1)) * 5, 330)

    def test_the_publish_run_makes_no_tag(self):
        # GitHub refused this token a tag at the night's commit once main's
        # workflows had changed after it (HTTP 403, 2026-12-11), both as a
        # new release and as a draft moved to a new tag: the cutoff makes
        # the tag, and the publish run only checks it
        publish = self.publish_script()
        self.assertNotIn('gh release create', publish)
        self.assertNotIn('git/refs', publish)
        self.assertNotIn(' tag_name=', publish.replace('generate-notes" -f tag_name="$DRAFT_TAG"', ''))
        self.assertIn('commits/refs/tags/$DRAFT_TAG', publish)

    def test_the_list_of_changes_ends_at_the_night_s_commit(self):
        publish = self.publish_script()
        self.assertIn('generate-notes" -f tag_name="$DRAFT_TAG"', publish)
        # with no release here to start GitHub's list at, the changelog's lines
        self.assertIn("changelog.py fold --dry-run | grep '^- '", publish)

    def test_the_screenshots_branch_is_refreshed_once_the_builds_have_finished(self):
        # the night's builds wake ide-screenshots.yml no more than this
        # workflow, and no merge starts a build that would: without this
        # the branch would show the last build a push started, for good
        steps = self.data['jobs']['publish']['steps']
        step = steps[-1]
        self.assertEqual(step['name'], 'Refresh the IDE screenshots branch')
        self.assertIn('gh workflow run ide-screenshots.yml --ref main', step['run'])
        # a refusal is no failed nightly
        self.assertIn('::warning::', step['run'])
        self.assertIn('workflow_dispatch', workflow('ide-screenshots.yml')[True])
        # after the wait, whatever came of the builds, and after a publish;
        # not in an hourly run that found nothing ready
        cond = ' '.join(step['if'].split())
        self.assertEqual(cond, "!cancelled() && github.event_name != 'pull_request' && "
                               "(steps.plan.outputs.ready == 'true' || "
                               "(needs.cutoff.result == 'success' && needs.cutoff.outputs.taken != 'false'))")
        names = [s.get('name') for s in steps]
        self.assertLess(names.index("Wait for the night's builds"), len(steps) - 1)

    def test_mac_nightly_has_no_schedule_of_its_own(self):
        on = workflow('mac-nightly.yml')
        self.assertNotIn('schedule', on.get('on', on.get(True)))


class Retiring(unittest.TestCase):

    def test_the_older_nightlies_go_with_their_tags(self):
        # all but the new one and the one before, which the website may
        # link for a few hours yet; never a draft
        new = release(5, 'nightly-2026-12-11-0623', HEAD, cut='2026-12-11T06:23Z')
        before = release(4, 'nightly-2026-12-10-0623', LAST, cut='2026-12-10T06:23Z')
        older = release(2, 'nightly-2026-12-09-0623', DOCS, cut='2026-12-09T06:23Z')
        first = release(3, 'nightly', OLD, cut='2026-12-08T06:23Z')
        waiting = release(6, 'nightly-2026-12-12-0623', LATER, draft=True, cut='2026-12-12T06:23Z')
        writes = Writes()
        status, why = nightly.retire(FakeGitHub(releases=[waiting, new, first, before, older]), writes, 'o/r', '5')
        self.assertEqual(status, 0)
        self.assertEqual([w[:2] for w in writes.calls], [
            ('DELETE', 'repos/o/r/releases/2'), ('DELETE', 'repos/o/r/git/refs/tags/nightly-2026-12-09-0623'),
            ('DELETE', 'repos/o/r/releases/3'), ('DELETE', 'repos/o/r/git/refs/tags/nightly'),
            ('DELETE', 'repos/o/r/git/refs/tags/nightly')])

    def test_the_first_design_s_nightly_stays_while_it_is_the_one_before(self):
        new = release(5, 'nightly-2026-12-11-0623', HEAD, cut='2026-12-11T06:23Z')
        first = release(3, 'nightly', OLD, cut='2026-12-10T06:23Z')
        writes = Writes()
        status, _ = nightly.retire(FakeGitHub(releases=[new, first]), writes, 'o/r', '5')
        self.assertEqual((status, writes.calls), (0, []))

    def test_nothing_goes_unless_the_new_one_is_out(self):
        older = release(4, 'nightly-2026-12-10-0623', LAST)
        writes = Writes()
        status, why = nightly.retire(FakeGitHub(releases=[older]), writes, 'o/r', '5')
        self.assertEqual((status, writes.calls), (1, []))

    def test_releases_are_never_touched(self):
        writes = Writes()
        nightly.retire(FakeGitHub(releases=[release(5, 'nightly-2026-12-11-0623', HEAD),
                                            release(1, 'v0.2.9', OLD)]), writes, 'o/r', '5')
        self.assertFalse(any('v0.2.9' in w[1] or w[1].endswith('/1') for w in writes.calls))
        self.assertFalse(nightly.delete_tag(writes, 'o/r', 'v0.2.9'))


class NotARelease(unittest.TestCase):

    def test_the_tag_does_not_begin_with_v(self):
        self.assertFalse(nightly.TAG.startswith('v'))
        self.assertFalse(nightly.DRAFT_PREFIX.startswith('v'))

    def test_the_download_pages_do_not_offer_it(self):
        import pick_releases
        self.assertIsNone(pick_releases.order('nightly'))
        self.assertIsNone(pick_releases.order('nightly-2026-12-10'))
        self.assertIsNone(pick_releases.order('nightly-2026-12-10-0623'))

    def test_the_ide_s_update_check_takes_only_v_tags(self):
        path = os.path.join(REPO, 'ide', 'Toolset', 'libraries', 'oxtbeyondupdater.livecodescript')
        with open(path, encoding='utf-8') as f:
            self.assertIn('if char 1 of pRelease["tag"] is not "v" then return false', f.read())

    def test_release_yml_starts_for_v_tags_only(self):
        on = workflow('release.yml')
        self.assertEqual(on.get('on', on.get(True))['push']['tags'], ['v*'])


if __name__ == '__main__':
    unittest.main()
