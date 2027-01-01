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

"""tools/ci/publish_public.py: finished work copied to the public
repository, on throwaway git repositories and a GitHub of its own.

  python3 -m unittest discover -s tools/ci/tests
"""

import argparse
import concurrent.futures
import contextlib
import io
import os
import re
import subprocess
import sys
import tempfile
import threading
import unittest
from unittest import mock

import yaml

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
sys.path.insert(0, os.path.join(REPO, 'tools', 'ci'))

import nightly  # noqa: E402
import public_repos  # noqa: E402
import publish_public as pp  # noqa: E402

SRC, PUB = 'dev/x', 'pub/x'


def public_here():
    """This tree's public repository: the one its IDE asks for updates."""
    with open(os.path.join(REPO, 'ide', 'Toolset', 'libraries', 'oxtbeyondupdater.livecodescript'),
              encoding='utf-8') as f:
        return re.search(r'constant kReleasesPageUrl = "https://github\.com/([^/"]+/[^/"]+)/releases"', f.read()).group(1)


def sh(cwd, *args):
    return subprocess.run(['git', '-c', 'user.name=t', '-c', 'user.email=t@t'] + list(args), cwd=cwd, check=True,
                          capture_output=True, text=True).stdout.strip()


class Hub:
    """The parts of GitHub the publisher uses, for one repository."""

    def __init__(self, repo):
        self.repo, self.releases, self.runs, self.workflows, self.next = repo, [], [], [], 100
        self.spoil = False
        self.missing = ()
        self.started, self.site_down = [], False
        # copies: what was uploaded, how often one fails first, and how many
        # went at once (each waits until as many as may are there)
        self.uploaded, self.failing, self.together = [], {}, None
        # what the upload of a file waits for
        self.held = {}
        self.lock = threading.Lock()

    def pages(self, path, key=None):
        return list(self.workflows if key == 'workflows' else self.releases)

    def get(self, path):
        if '/runs?' in path:
            return {'workflow_runs': self.runs}
        if path.endswith('/releases?per_page=100'):
            return list(self.releases)
        return next(r for r in self.releases if path.endswith('/%s' % r['id']))

    def write(self, method, path, fields=None):
        if path.endswith('/disable'):
            next(w for w in self.workflows if '/%s/' % w['id'] in path)['state'] = 'disabled_manually'
        elif path.endswith('/dispatches'):
            if self.site_down:
                raise pp.Refused('gh api: HTTP 503')
            self.started.append((path, fields))
        elif method == 'POST':
            self.next += 1
            made = dict(fields, id=self.next, assets=[], published_at='')
            self.releases.append(made)
            return made
        elif method == 'PATCH':
            self.get(path).update(fields)
        elif '/releases/assets/' in path:
            for r in self.releases:
                r['assets'] = [a for a in r['assets'] if not path.endswith('/%s' % a.get('id'))]
        elif '/git/refs/' not in path:
            self.releases.remove(self.get(path))
        return {}

    def download(self, repo, tag, name, folder):
        for a in next(r for r in self.releases if r['tag_name'] == tag)['assets']:
            if a['name'] == name and name not in self.missing:
                with open(os.path.join(folder, name), 'w') as f:
                    f.write('x' * a['size'])

    def upload(self, repo, tag, path):
        r = next(r for r in self.releases if r['tag_name'] == tag)
        name = os.path.basename(path)
        assert r['draft'], 'uploaded to a published release'
        assert os.listdir(os.path.dirname(path)) == [name], 'more than one file kept'
        if self.together:
            self.together.wait(30)
        if name in self.held:
            self.held[name].wait(30)
        size = os.path.getsize(path)
        with self.lock:
            r['assets'] = [a for a in r['assets'] if a['name'] != name]
            if self.failing.get(name):
                self.failing[name] -= 1
                # what an upload that broke off leaves
                r['assets'].append({'id': 'half-' + name, 'name': name, 'size': size, 'digest': None})
                raise pp.Refused('gh release upload: HTTP 502')
            self.uploaded.append(name)
            r['assets'].append({'id': 'whole-' + name, 'name': name, 'size': size + self.spoil, 'digest': 'd'})


class Publishing(unittest.TestCase):

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.origin, self.public, self.work = (os.path.join(self.tmp.name, n) for n in ('o.git', 'p.git', 'w'))
        for bare in (self.origin, self.public):
            sh(self.tmp.name, 'init', '-q', '--bare', '-b', 'main', bare)
        sh(self.tmp.name, 'clone', '-q', self.origin, self.work)
        sh(self.work, 'checkout', '-q', '-b', 'main')
        self.src, self.pub = Hub(SRC), Hub(PUB)
        self.first = self.commit('one')
        sh(self.work, 'push', '-q', self.public, 'main')
        self.args = argparse.Namespace(source=SRC, public=PUB, dry_run=False)
        no_wait = mock.patch.object(pp, 'WAIT', 0)
        no_wait.start()
        self.addCleanup(no_wait.stop)

    def commit(self, name, passed=True):
        sh(self.work, 'commit', '-q', '--allow-empty', '-m', name)
        sh(self.work, 'push', '-q', 'origin', 'main')
        sha = sh(self.work, 'rev-parse', 'HEAD')
        if passed:
            self.src.runs.append({'head_sha': sha, 'event': 'push', 'head_repository': {'full_name': SRC}})
        return sha

    def release(self, tag, body='notes', prerelease=True, size=3):
        sh(self.work, 'tag', '-f', tag)
        sh(self.work, 'push', '-q', 'origin', 'refs/tags/' + tag)
        self.src.releases.append({'id': len(self.src.releases) + 1, 'tag_name': tag, 'name': tag, 'body': body,
                                  'draft': False, 'prerelease': prerelease, 'published_at': tag[-15:],
                                  'assets': [{'name': 'a.zip', 'size': size, 'digest': 'd'}]})

    def run_it(self):
        pp.publish(self.src, self.pub, pp.Git(self.work, self.public), self.args)

    def public_main(self):
        return sh(self.public, 'rev-parse', 'main')

    def published(self):
        return sorted(r['tag_name'] for r in self.pub.releases if not r['draft'])

    def test_main_goes_forward_with_the_same_commits(self):
        two = self.commit('two')
        self.run_it()
        self.assertEqual(self.public_main(), two)
        self.run_it()
        self.assertEqual(self.public_main(), two)

    def test_a_commit_whose_checks_did_not_pass_waits(self):
        two = self.commit('two')
        self.commit('three', passed=False)
        self.run_it()
        self.assertEqual(self.public_main(), two)

    def test_a_pull_request_s_run_is_no_pass(self):
        three = self.commit('three', passed=False)
        self.src.runs.append({'head_sha': three, 'event': 'pull_request', 'head_repository': {'full_name': SRC}})
        self.src.runs.append({'head_sha': three, 'event': 'push', 'head_repository': {'full_name': 'fork/x'}})
        self.run_it()
        self.assertEqual(self.public_main(), self.first)

    def stray(self):
        other = os.path.join(self.tmp.name, 'other')
        sh(self.tmp.name, 'clone', '-q', self.public, other)
        sh(other, 'commit', '-q', '--allow-empty', '-m', 'made there')
        sh(other, 'push', '-q', 'origin', 'main')
        return sh(other, 'rev-parse', 'HEAD')

    def test_a_commit_made_in_the_public_repository_is_never_overwritten(self):
        theirs = self.stray()
        with self.assertRaises(pp.Refused):
            self.run_it()
        self.commit('two')
        self.release('v1.0.0')
        with self.assertRaises(pp.Refused):
            self.run_it()
        self.assertEqual(self.public_main(), theirs)
        self.assertEqual(self.pub.releases, [])

    def test_once_merged_here_it_goes_on(self):
        self.stray()
        sh(self.work, 'pull', '-q', '--no-rebase', self.public, 'main')
        merged = self.commit('after')
        self.run_it()
        self.assertEqual(self.public_main(), merged)

    def test_a_release_is_copied_whole(self):
        self.commit('two')
        self.release('v1.0.0', 'the notes', prerelease=False)
        self.run_it()
        r, = self.pub.releases
        self.assertEqual((r['tag_name'], r['body'], r['draft'], r['prerelease'], r['make_latest']),
                         ('v1.0.0', 'the notes', False, False, 'true'))
        self.assertEqual(pp.files_of(r), {'a.zip': (3, 'd')})
        self.assertEqual(sh(self.public, 'rev-parse', 'v1.0.0'), sh(self.work, 'rev-parse', 'v1.0.0'))

    def test_a_published_release_is_never_changed(self):
        self.release('v1.0.0', 'new notes')
        self.pub.releases.append({'id': 1, 'tag_name': 'v1.0.0', 'draft': False, 'body': 'old notes', 'assets': []})
        self.run_it()
        self.assertEqual([r['body'] for r in self.pub.releases], ['old notes'])

    def test_a_tag_is_never_moved(self):
        sh(self.public, 'tag', 'v1.0.0', 'main')
        self.commit('two')
        self.release('v1.0.0')
        with self.assertRaises(pp.Refused):
            self.run_it()
        self.assertEqual(self.pub.releases, [])

    def test_a_bad_upload_stays_a_draft_and_the_next_run_mends_it(self):
        self.release('v1.0.0')
        self.pub.spoil = True
        with self.assertRaises(pp.Refused):
            self.run_it()
        self.assertEqual(self.published(), [])
        self.pub.spoil = False
        self.run_it()
        self.assertEqual(self.published(), ['v1.0.0'])
        self.assertEqual(len(self.pub.releases), 1)

    def files(self, *names):
        self.src.releases[-1]['assets'] = [{'name': n, 'size': i + 1, 'digest': 'd'} for i, n in enumerate(names)]

    def test_every_file_is_copied_and_one_that_does_not_download_stops_it(self):
        self.release('v1.0.0')
        self.files('a.zip', 'b[1].exe', 'c.dmg')
        self.src.missing = ('b[1].exe',)
        with self.assertRaises(pp.Refused):
            self.run_it()
        self.assertEqual(self.published(), [])
        self.src.missing = ()
        self.run_it()
        self.assertEqual(self.published(), ['v1.0.0'])
        self.assertEqual(pp.files_of(self.pub.releases[-1]), pp.files_of(self.src.releases[-1]))

    def test_a_copy_goes_on_where_the_last_run_stopped(self):
        self.release('v1.0.0', 'the notes')
        self.files('a.zip', 'b.exe', 'c.dmg', 'd.xz')
        # a run that was stopped: two whole files, half of one, one that the
        # release has not, and a second draft of an older run
        self.pub.releases += [
            {'id': 7, 'tag_name': 'v1.0.0', 'draft': True, 'body': 'old notes', 'published_at': None, 'assets': [
                {'id': 1, 'name': 'a.zip', 'size': 1, 'digest': 'd'}, {'id': 2, 'name': 'c.dmg', 'size': 3, 'digest': 'd'},
                {'id': 3, 'name': 'b.exe', 'size': 2, 'digest': None}, {'id': 4, 'name': 'x', 'size': 1, 'digest': 'd'}]},
            {'id': 8, 'tag_name': 'v1.0.0', 'draft': True, 'body': '', 'published_at': None, 'assets': []}]
        self.run_it()
        r, = self.pub.releases
        self.assertEqual((r['id'], r['draft'], r['body']), (7, False, 'the notes'))
        self.assertEqual(sorted(self.pub.uploaded), ['b.exe', 'd.xz'])
        self.assertEqual(pp.files_of(r), pp.files_of(self.src.releases[-1]))

    def test_a_file_that_fails_is_tried_again(self):
        self.release('v1.0.0')
        self.files('a.zip', 'b.exe')
        self.pub.failing = {'b.exe': pp.TRIES - 1}
        self.run_it()
        self.assertEqual(self.published(), ['v1.0.0'])
        self.assertEqual(pp.files_of(self.pub.releases[-1]), pp.files_of(self.src.releases[-1]))

    def test_a_file_that_goes_on_failing_leaves_the_rest_for_the_next_run(self):
        names = ['%02d.zip' % i for i in range(pp.COPIES + 20)]
        self.release('v1.0.0')
        self.files(*names)
        self.pub.failing = dict((n, pp.TRIES) for n in names)
        # those that begin after the first ones wait until the copying ends: on a
        # busy computer all of them had failed before it had heard of the first
        ended = threading.Event()
        self.pub.held = dict((n, ended) for n in names[pp.COPIES:])

        class Pool(concurrent.futures.ThreadPoolExecutor):
            def shutdown(self, wait=True, cancel_futures=False):
                super().shutdown(wait=False, cancel_futures=cancel_futures)
                ended.set()
                super().shutdown(wait=wait)
        with mock.patch.object(concurrent.futures, 'ThreadPoolExecutor', Pool), self.assertRaises(pp.Refused):
            self.run_it()
        self.assertEqual((self.published(), self.pub.uploaded), ([], []))
        # not every one of them was tried: the first failure ended it
        self.assertGreaterEqual(len([n for n in names if self.pub.failing[n] == pp.TRIES]), 20 - pp.COPIES)
        self.pub.failing = {}
        self.run_it()
        self.assertEqual((self.published(), sorted(self.pub.uploaded)), (['v1.0.0'], names))

    def test_several_files_are_copied_at_once(self):
        # (each upload waits for the others here: with fewer than COPIES at
        # once none would go on)
        self.release('v1.0.0')
        self.files(*['%02d.zip' % i for i in range(2 * pp.COPIES)])
        self.pub.together = threading.Barrier(pp.COPIES)
        self.run_it()
        self.assertEqual(len(self.pub.uploaded), 2 * pp.COPIES)
        self.assertEqual(self.published(), ['v1.0.0'])

    def test_a_release_waits_for_its_commit(self):
        self.commit('two', passed=False)
        self.release('v1.0.0')
        self.run_it()
        self.assertEqual(self.pub.releases, [])

    def test_drafts_and_other_tags_stay_here(self):
        self.release('v1.0.0')
        self.src.releases[0]['draft'] = True
        self.release('scratch')
        self.run_it()
        self.assertEqual(self.pub.releases, [])

    def test_the_public_repository_keeps_the_newest_nightlies(self):
        tags = ['nightly-2026-12-2%d-0623' % d for d in (3, 4, 5)]
        for tag in tags:
            self.release(tag, nightly.mark(self.first, tag[8:18] + 'T06:23Z'))
            self.run_it()
        self.assertEqual(self.published(), tags[1:])
        # the one it deleted does not come back
        self.run_it()
        self.assertEqual(self.published(), tags[1:])

    def test_the_site_is_built_once_with_the_newest_release_copied(self):
        for tag in ('v1.0.0', 'v1.0.1', 'runtimes-1.0.1', 'web-1.0.1'):
            self.release(tag)
            self.src.releases[-1]['published_at'] = '%d' % len(self.src.releases)
        self.run_it()
        self.assertEqual(self.pub.started, [('repos/%s/actions/workflows/pages.yml/dispatches' % PUB,
                                             {'ref': 'main', 'inputs': {'tag': 'v1.0.1'}})])
        # not again: they are all there
        self.run_it()
        self.assertEqual(len(self.pub.started), 1)

    def test_the_site_waits_for_its_schedule_after_a_nightly(self):
        self.release('nightly-2026-12-25-0623', nightly.mark(self.first, '2026-12-25T06:23Z'))
        self.release('runtimes-1.0.0')
        self.run_it()
        self.assertEqual(len(self.published()), 2)
        self.assertEqual(self.pub.started, [])

    def test_a_release_is_out_though_the_site_does_not_start(self):
        self.release('v1.0.0')
        self.pub.site_down = True
        self.run_it()
        self.assertEqual(self.published(), ['v1.0.0'])

    def test_the_site_is_not_built_for_a_release_that_waits(self):
        self.commit('two', passed=False)
        self.release('v1.0.0')
        self.run_it()
        self.assertEqual(self.pub.started, [])

    def test_the_public_builds_are_switched_off_first(self):
        self.pub.workflows = [{'id': i, 'path': p, 'state': 'active'} for i, p in enumerate(
            ('.github/workflows/build-macos.yml', '.github/workflows/release.yml', '.github/workflows/pages.yml',
             'dynamic/pages/pages-build-deployment'))]
        self.run_it()
        self.assertEqual([w['state'] for w in self.pub.workflows],
                         ['disabled_manually', 'disabled_manually', 'active', 'active'])

    def test_nothing_is_written_when_they_cannot_be(self):
        self.commit('two')
        self.pub.workflows = [{'id': 1, 'path': '.github/workflows/release.yml', 'state': 'active'}]

        def refuse(*args):
            raise pp.Refused('403')
        self.pub.write = refuse
        with self.assertRaises(pp.Refused):
            self.run_it()
        self.assertEqual(self.public_main(), self.first)

    def test_a_dry_run_writes_nothing(self):
        self.commit('two')
        self.release('v1.0.0')
        self.pub.workflows = [{'id': 1, 'path': '.github/workflows/release.yml', 'state': 'active'}]
        self.args.dry_run = True
        self.run_it()
        self.assertEqual((self.public_main(), self.pub.releases, self.pub.workflows[0]['state'], self.pub.started),
                         (self.first, [], 'active', []))


class TheGh(unittest.TestCase):

    def test_one_that_never_ends_is_a_refusal(self):
        # (not an error of ours, so that the copy is tried again)
        def never(*args, **more):
            raise subprocess.TimeoutExpired(args[0], more['timeout'])
        with mock.patch.object(pp.subprocess, 'run', never):
            with self.assertRaises(pp.Refused) as raised:
                pp.GitHub('t').upload('o/r', 'v1.0.0', '/tmp/a.zip')
        self.assertIn('not done after %d minutes' % (pp.LIMIT // 60), str(raised.exception))

    def test_an_upload_takes_the_place_of_a_broken_one(self):
        asked = []
        with mock.patch.object(pp.GitHub, 'run', lambda self, args, text=None: asked.append(args)):
            pp.GitHub('t').upload('o/r', 'v1.0.0', '/tmp/a.zip')
        self.assertEqual(asked, [['release', 'upload', 'v1.0.0', '--repo', 'o/r', '--clobber', '/tmp/a.zip']])

    def test_the_job_has_time_for_the_tries_of_a_file(self):
        with open(os.path.join(REPO, '.github', 'workflows', 'publish-public.yml'), encoding='utf-8') as f:
            job = yaml.safe_load(f)['jobs']['publish']
        self.assertGreater(job['timeout-minutes'] * 60, pp.TRIES * (pp.LIMIT + pp.WAIT))


class TheCommand(unittest.TestCase):

    def run_it(self, *args, env=None):
        out, err, found = io.StringIO(), io.StringIO(), []
        saved = (pp.publish, dict(os.environ))
        pp.publish = lambda source, public, git, a: found.append((a.source, a.public, a.dry_run, git.url))
        os.environ.pop('PUBLISH_TOKEN', None)
        os.environ.pop('GITHUB_REPOSITORY', None)
        os.environ.update(env or {})
        try:
            with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
                try:
                    status = pp.main(list(args))
                except SystemExit as e:
                    status = e.code
        finally:
            pp.publish = saved[0]
            os.environ.clear()
            os.environ.update(saved[1])
        return status, found, out.getvalue() + err.getvalue()

    def test_a_development_repository_is_copied_to_its_own_public_one(self):
        for source, public in nightly.READ_IN.items():
            status, found, _ = self.run_it(env={'GITHUB_REPOSITORY': source, 'PUBLISH_TOKEN': 't'})
            self.assertEqual((status, found),
                             (0, [(source, public, False, 'https://github.com/%s.git' % public)]))

    def test_no_other_repository_is_copied_anywhere(self):
        for source in list(nightly.READ_IN.values()) + ['someone/OpenXTalk-Beyond', '']:
            status, found, said = self.run_it('--source', source, env={'PUBLISH_TOKEN': 't'})
            self.assertEqual((status, found), (2, []), source)
            self.assertIn('is not a development repository', said)
        self.assertEqual(self.run_it(env={'PUBLISH_TOKEN': 't'})[:2], (2, []))

    def test_without_the_token_it_only_says_what_it_would_do(self):
        source = sorted(nightly.READ_IN)[0]
        status, found, said = self.run_it('--source', source)
        self.assertEqual((status, found[0][2]), (0, True))
        self.assertIn('this is a dry run', said)

    def test_public_of_names_where_a_repository_is_read(self):
        for name, public in list(nightly.READ_IN.items()) + [('someone/fork', 'someone/fork')]:
            self.assertEqual(self.run_it('--public-of', name), (0, [], public + '\n'))

    def test_source_of_names_where_a_repository_is_built(self):
        self.assertEqual(self.run_it('--source-of', 'someone/Fork'), (0, [], 'someone/Fork\n'))
        for source, public in nightly.READ_IN.items():
            self.assertEqual(self.run_it('--source-of', public), (0, [], source + '\n'))
            # and the development repository itself is its own
            self.assertEqual(self.run_it('--source-of', source), (0, [], source + '\n'))
            # (GitHub takes a name in any case, and people type it so)
            self.assertEqual((pp.source_of(public.lower()), pp.public_of(source.upper())), (source, public))
        # one public repository for each, or the answer would be a guess
        self.assertEqual(len(set(nightly.READ_IN.values())), len(nightly.READ_IN))

    def test_public_of_needs_none_of_the_nightly_s_scripts(self):
        # The Linux build's Web Stack Player step runs --public-of (#819),
        # and a change to the nightly's scripts alone starts no desktop
        # build (test_mac_nightly.py, test_android_engine.py): so the
        # answer comes from public_repos.py without them
        # (test_build_paths.py's ONLY_NAMED)
        source, public = sorted(nightly.READ_IN.items())[0]
        run = subprocess.run([sys.executable, '-X', 'importtime',
                              os.path.join(REPO, 'tools', 'ci', 'publish_public.py'), '--public-of', source],
                             capture_output=True, text=True, check=True)
        self.assertEqual(run.stdout, public + '\n')
        imported = set(line.rsplit('|', 1)[-1].strip() for line in run.stderr.splitlines()
                       if line.startswith('import time:'))
        self.assertIn('public_repos', imported)
        for name in ('nightly', 'android_runs', 'mac_nightly', 'release_assets'):
            self.assertNotIn(name, imported)
        # one map, which the nightly's notes and the publisher both read
        self.assertIs(nightly.READ_IN, public_repos.READ_IN)


class TheWorkflow(unittest.TestCase):

    def setUp(self):
        with open(os.path.join(REPO, '.github', 'workflows', 'publish-public.yml'), encoding='utf-8') as f:
            self.text = f.read()
        self.data = yaml.safe_load(self.text)

    def test_it_runs_in_the_development_repositories_on_main_only(self):
        cond = self.data['jobs']['publish']['if']
        self.assertIn("github.repository_owner == 'oxt-beyond'", cond)
        self.assertEqual(set(r.split('/')[0] for r in nightly.READ_IN), {'oxt-beyond'})
        self.assertNotIn('oxt-beyond', [r.split('/')[0] for r in nightly.READ_IN.values()])
        self.assertIn("github.ref == 'refs/heads/main'", cond)
        self.assertIn("github.event.workflow_run.event != 'pull_request'", cond)

    def test_no_pull_request_starts_it_and_its_own_token_only_reads(self):
        self.assertNotIn('pull_request', self.data.get('on', self.data.get(True)))
        self.assertEqual(self.data['permissions'], {'contents': 'read', 'actions': 'read'})

    def test_the_workflows_it_waits_for_and_keeps_exist(self):
        names, folder = set(), os.path.join(REPO, '.github', 'workflows')
        for name in os.listdir(folder):
            with open(os.path.join(folder, name), encoding='utf-8') as f:
                names.add((yaml.safe_load(f) or {}).get('name'))
        on = self.data.get('on', self.data.get(True))
        self.assertLessEqual(set(on['workflow_run']['workflows']), names)
        for path in pp.KEEP + ('.github/workflows/' + pp.CHECKS,):
            self.assertTrue(os.path.isfile(os.path.join(REPO, path)), path)

    def test_this_tree_s_public_repository_has_a_development_one(self):
        self.assertIn(public_here(), nightly.READ_IN.values())

    def test_a_release_made_there_leaves_the_site_and_the_source_to_the_public_repository(self):
        with open(os.path.join(REPO, '.github', 'workflows', 'release.yml'), encoding='utf-8') as f:
            jobs = yaml.safe_load(f)['jobs']
        self.assertIn("github.repository_owner != 'oxt-beyond'", jobs['pages']['if'])
        step, = [s for s in jobs['publish']['steps'] if s.get('name') == 'Build the web bundle']
        self.assertIn('source_repository=$(python3 tools/ci/publish_public.py --public-of "$GITHUB_REPOSITORY")',
                      step['run'])
        self.assertIn('--source-url "https://github.com/$source_repository/tree/$GITHUB_SHA"', step['run'])
        # the input the publisher starts the site with
        with open(os.path.join(REPO, pp.SITE), encoding='utf-8') as f:
            pages = yaml.safe_load(f)
        self.assertIn('tag', pages.get('on', pages.get(True))['workflow_dispatch']['inputs'])

    def test_a_release_is_downloaded_from_the_public_repository(self):
        # The development repository has only the releases made since it
        # began; the public one has them all. (These work on a release of
        # their own repository, or run in the public one.)
        own = ('pages.yml', 'release.yml', 'runtimes.yml', 'web-prerelease.yml', 'nightly.yml', 'publish-public.yml')
        folder, found = os.path.join(REPO, '.github', 'workflows'), 0
        for name in sorted(os.listdir(folder)):
            if name in own:
                continue
            with open(os.path.join(folder, name), encoding='utf-8') as f:
                text = f.read()
            self.assertNotIn('GITHUB_REPOSITORY/releases', text, name)
            for job in yaml.safe_load(text)['jobs'].values():
                for step in job.get('steps', ()):
                    script = step.get('run', '')
                    if ('gh release list --repo "$REPO"' in script or 'gh release download' in script
                            and '--repo "$REPO"' in script or 'fetch_newest_release.py' in script):
                        # (the drawing is compared with OXT-Beyond's own newest release, here and there)
                        if '--repo $env:DRAWING_BASE_REPO' in script:
                            continue
                        found += 1
                        self.assertEqual(step['env']['REPO'], public_here(), '%s: %s' % (name, step['name']))
        self.assertGreater(found, 15)


if __name__ == '__main__':
    unittest.main()
