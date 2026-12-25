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
import os
import subprocess
import sys
import tempfile
import unittest

import yaml

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
sys.path.insert(0, os.path.join(REPO, 'tools', 'ci'))

import nightly  # noqa: E402
import publish_public as pp  # noqa: E402

SRC, PUB = 'dev/x', 'pub/x'


def sh(cwd, *args):
    return subprocess.run(['git', '-c', 'user.name=t', '-c', 'user.email=t@t'] + list(args), cwd=cwd, check=True,
                          capture_output=True, text=True).stdout.strip()


class Hub:
    """The parts of GitHub the publisher uses, for one repository."""

    def __init__(self, repo):
        self.repo, self.releases, self.runs, self.workflows, self.next = repo, [], [], [], 100
        self.spoil = False
        self.missing = ()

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
        elif method == 'POST':
            self.next += 1
            made = dict(fields, id=self.next, assets=[], published_at='')
            self.releases.append(made)
            return made
        elif method == 'PATCH':
            self.get(path).update(fields)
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
        assert r['draft'], 'uploaded to a published release'
        # (a release is near all the room a runner has: one file at a time)
        assert os.listdir(os.path.dirname(path)) == [os.path.basename(path)], 'more than one file kept'
        r['assets'].append({'name': os.path.basename(path), 'size': os.path.getsize(path) + self.spoil,
                            'digest': 'd'})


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
                         ('v1.0.0', 'the notes', False, False, 'legacy'))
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

    def test_every_file_is_copied_and_one_that_does_not_download_stops_it(self):
        self.release('v1.0.0')
        self.src.releases[-1]['assets'] = [{'name': n, 'size': i + 1, 'digest': 'd'}
                                           for i, n in enumerate(('a.zip', 'b[1].exe', 'c.dmg'))]
        self.src.missing = ('b[1].exe',)
        with self.assertRaises(pp.Refused):
            self.run_it()
        self.assertEqual(self.published(), [])
        self.src.missing = ()
        self.run_it()
        self.assertEqual(self.published(), ['v1.0.0'])
        self.assertEqual(pp.files_of(self.pub.releases[-1]), pp.files_of(self.src.releases[-1]))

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
        self.assertEqual((self.public_main(), self.pub.releases, self.pub.workflows[0]['state']),
                         (self.first, [], 'active'))


class TheWorkflow(unittest.TestCase):

    def setUp(self):
        with open(os.path.join(REPO, '.github', 'workflows', 'publish-public.yml'), encoding='utf-8') as f:
            self.text = f.read()
        self.data = yaml.safe_load(self.text)

    def test_it_runs_in_the_development_repository_on_main_only(self):
        cond = self.data['jobs']['publish']['if']
        self.assertIn("github.repository == '%s'" % pp.SOURCE, cond)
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

    def test_the_nightly_s_notes_name_the_same_repositories(self):
        self.assertEqual(pp.nightly.READ_IN, {pp.SOURCE: pp.PUBLIC})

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
                        found += 1
                        self.assertEqual(step['env']['REPO'], pp.PUBLIC, '%s: %s' % (name, step['name']))
        self.assertGreater(found, 15)


if __name__ == '__main__':
    unittest.main()
