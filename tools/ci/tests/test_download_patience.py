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

"""The downloads of pinned files (tools/oxt/fetch_assets.py, and those of
tools/oxt/xtalk_extensions.py that have no SHA-256 yet) when a server fails
for the moment. On 2026-12-25 GitHub's file server answered 503
("Backend.max_conn reached") to some of the xTalk Suite's files for over an
hour, four times in a row for a few, and each check that builds the suite's
extensions downloaded every file anew. So a download is tried for more than
three minutes, those checks take the files from the packages' cache, and the
documentation keeps its own. A package that was refused its 15th file kept the
14 before it, which was then all that the packages after it found, so a package
keeps the files only when it has them all.

In the evening the server refused one file seven times in a row, and the package
was not made. A file that it refuses twice is now taken from its repository with
git, which is on another server.

  python3 -m unittest discover -s tools/ci/tests
"""

import glob
import hashlib
import io
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
import time
import types
import unittest
import urllib.error
from unittest import mock

import yaml

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'oxt'))
import fetch_assets  # noqa: E402
import xtalk_extensions  # noqa: E402

URL = 'https://raw.githubusercontent.com/owner/name/commit/a.txt'
BODY = b'the file'


class Answer(io.BytesIO):
    """A server's answer with a file"""
    headers = {'Content-Length': str(len(BODY))}

    def geturl(self):
        return URL


class Server(object):
    """Answers each request with the next status, 200 with the file; time
    passes only in sleep."""
    def __init__(self, *statuses):
        self.statuses = list(statuses)
        self.asked = 0
        self.waited = []

    def open(self, request, timeout=None):
        self.asked += 1
        status = self.statuses.pop(0)
        if status != 200:
            raise urllib.error.HTTPError(request.full_url, status, 'Backend.max_conn reached', None, None)
        return Answer(BODY)

    def __enter__(self):
        # (the modules' own name for it: subprocess sleeps too)
        clock = types.SimpleNamespace(time=time.time, sleep=self.waited.append)
        self.patches = [mock.patch('urllib.request.build_opener', lambda *handlers: self),
                        mock.patch.object(fetch_assets, 'time', clock),
                        mock.patch.object(xtalk_extensions, 'time', clock)]
        for p in self.patches:
            p.start()
        return self

    def __exit__(self, *error):
        for p in self.patches:
            p.stop()


class Pinned(unittest.TestCase):
    """fetch_assets.fetch, a file with its SHA-256"""
    ERROR = fetch_assets.AssetError

    def download(self):
        asset = {'id': 'a file', 'url': URL, 'sha256': hashlib.sha256(BODY).hexdigest(), 'size': len(BODY)}
        with tempfile.TemporaryDirectory() as cache:
            with open(fetch_assets.fetch(asset, cache, log=lambda text: None), 'rb') as f:
                return f.read()

    def test_a_server_that_fails_for_minutes(self):
        with Server(*[503] * (fetch_assets.ATTEMPTS - 1) + [200]) as server:
            self.assertEqual(self.download(), BODY)
        self.assertEqual(server.waited, list(fetch_assets.DELAYS))
        self.assertGreater(sum(server.waited), 180)

    def test_a_server_that_never_answers(self):
        with Server(*[503] * fetch_assets.ATTEMPTS) as server:
            with self.assertRaisesRegex(self.ERROR, 'max_conn'):
                self.download()
        self.assertEqual((server.asked, server.waited), (fetch_assets.ATTEMPTS, list(fetch_assets.DELAYS)))

    def test_a_file_that_is_not_there_is_asked_for_once(self):
        with Server(404) as server:
            with self.assertRaisesRegex(self.ERROR, '404'):
                self.download()
        self.assertEqual((server.asked, server.waited), (1, []))


@unittest.skipUnless(shutil.which('git'), 'needs git')
class FromItsRepository(unittest.TestCase):
    """A file that the file server goes on refusing, taken with git from a
    repository that is here in place of GitHub's"""
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.cache = os.path.join(tmp.name, 'cache')
        self.repository = os.path.join(tmp.name, 'repositories', 'owner', 'name.git')
        os.makedirs(os.path.join(self.repository, 'a folder'))
        self.git('init', '-q')
        for name in ('a folder/a+b.txt', 'another.txt'):
            with open(os.path.join(self.repository, name), 'wb') as f:
                f.write(BODY if '+' in name else b'another file')
        self.git('add', '.')
        self.git('-c', 'user.name=x', '-c', 'user.email=x@example.org', 'commit', '-q', '-m', 'the first')
        self.commit = self.git('rev-parse', 'HEAD')
        self.git('-c', 'user.name=x', '-c', 'user.email=x@example.org', 'commit', '-q', '--allow-empty', '-m', 'the second')
        # (as GitHub's server does)
        self.git('config', 'uploadpack.allowFilter', 'true')
        self.git('config', 'uploadpack.allowAnySHA1InWant', 'true')
        here = pathlib.Path(tmp.name, 'repositories').as_uri() + '/%s.git'
        for patch in (mock.patch.object(fetch_assets, 'GIT_URL', here),
                      # (git gets the file itself, later than the commit, only from servers)
                      mock.patch.dict(os.environ, {'GIT_ALLOW_PROTOCOL': 'file'})):
            patch.start()
            self.addCleanup(patch.stop)
        self.log = []

    def git(self, *args):
        return subprocess.run(('git', '-C', self.repository) + args, check=True, stdout=subprocess.PIPE,
                              universal_newlines=True).stdout.strip()

    def fetch(self, *statuses, path='a%20folder/a+b.txt', commit=None):
        asset = {'id': 'a file', 'sha256': hashlib.sha256(BODY).hexdigest(), 'size': len(BODY),
                 'url': 'https://raw.githubusercontent.com/owner/name/%s/%s' % (commit or self.commit, path)}
        with Server(*statuses) as self.server:
            with open(fetch_assets.fetch(asset, self.cache, log=self.log.append), 'rb') as f:
                return f.read()

    def test_a_file_refused_twice(self):
        self.assertEqual(self.fetch(503, 503), BODY)
        self.assertEqual((self.server.asked, self.server.waited), (2, [fetch_assets.DELAYS[0]]))
        self.assertEqual(os.listdir(self.cache), ['a+b.txt'])

    def test_a_file_refused_once(self):
        self.assertEqual(self.fetch(503, 200), BODY)
        self.assertNotIn('with git', '\n'.join(self.log))

    def test_nothing_but_the_one_file_is_taken(self):
        ran = []
        run = subprocess.run
        with mock.patch.object(fetch_assets.subprocess, 'run', side_effect=lambda args, **how: (
                ran.append(args[3:]), run(args, **how))[1]):
            self.fetch(503, 503)
        self.assertIn(['fetch', '-q', '--no-tags', '--depth=1', '--filter=blob:none', 'origin', self.commit], ran)
        self.assertEqual(ran[-1], ['cat-file', 'blob', self.commit + ':a folder/a+b.txt'])

    def test_git_fails_too(self):
        # The server is asked again as before, and git once more at the end
        for what, how in (('no such commit', {'commit': '1' * 40}), ('no such file', {'path': 'b.txt'})):
            with self.subTest(what):
                del self.log[:]
                self.assertEqual(self.fetch(503, 503, 503, 200, **how), BODY)
                self.assertEqual(self.server.waited, list(fetch_assets.DELAYS[:3]))
                shutil.rmtree(self.cache)
                with self.assertRaisesRegex(fetch_assets.AssetError, 'max_conn'):
                    self.fetch(*[503] * fetch_assets.ATTEMPTS, **how)
                self.assertEqual(self.server.waited, list(fetch_assets.DELAYS))
                self.assertEqual(sum('with git' in line for line in self.log), 3)
                self.assertEqual(os.listdir(self.cache), [])

    def test_without_git(self):
        with mock.patch.object(fetch_assets.shutil, 'which', return_value=None):
            self.assertEqual(self.fetch(503, 503, 200), BODY)
        self.assertEqual(self.server.waited, list(fetch_assets.DELAYS[:2]))

    def test_what_git_brings_is_checked_as_a_download_is(self):
        with self.assertRaisesRegex(fetch_assets.AssetError, 'does not match the manifest'):
            self.fetch(503, 503, path='another.txt')
        self.assertEqual(os.listdir(self.cache), [])

    def test_the_addresses_it_is_for(self):
        where = fetch_assets._in_repository
        self.assertEqual(where('https://raw.githubusercontent.com/o-1/n.x/%s/a%%20b/c+d.txt' % self.commit),
                         ('o-1/n.x', self.commit, 'a b/c+d.txt'))
        for address in ('https://raw.githubusercontent.com/owner/name/main/a.txt',
                        'https://raw.githubusercontent.com/owner/name/%s/' % self.commit,
                        'http://raw.githubusercontent.com/owner/name/%s/a.txt' % self.commit,
                        'https://example.org/owner/name/%s/a.txt' % self.commit,
                        'https://github.com/owner/name/releases/download/v1/a.zip'):
            self.assertIsNone(where(address), address)
        # and the pinned files have such addresses
        pinned = xtalk_extensions.load_manifest()['members']
        addresses = [xtalk_extensions.file_url(m, f) for m in pinned for f in m['files']]
        self.assertGreater(len(addresses), 100)
        self.assertEqual([a for a in addresses if where(a) is None], [])


class Unpinned(Pinned):
    """xtalk_extensions._http_get, a file that is being pinned"""
    ERROR = xtalk_extensions.XtalkError

    def download(self):
        return xtalk_extensions._http_get(URL, lambda text: None)


def pins(first='1' * 40):
    """A manifest of two members: the first with a source and a library for
    each of two platforms, the second with a source"""
    def file(path, role):
        return {'path': path, 'role': role, 'sha256': hashlib.sha256(BODY).hexdigest(), 'size': len(BODY)}

    def member(name, commit, files):
        return {'name': name, 'repository': 'owner/' + name, 'commit': commit, 'version': '1', 'files': files}
    return {'platforms': {'x86_64-linux': {}, 'x86_64-win32': {}},
            'members': [member('one', first, [file('src/one.lcb', 'source'),
                                              file('src/code/x86_64-linux/one.so', 'library'),
                                              file('src/code/x86_64-win32/one.dll', 'library')]),
                        member('two', '2' * 40, [file('src/two.lcb', 'source')])]}


def kept(cache):
    return sorted(os.path.relpath(os.path.join(folder, name), cache).replace(os.sep, '/')
                  for folder, _, names in os.walk(cache) for name in names)


class Kept(unittest.TestCase):
    """What the xTalk Suite's downloads leave in the folder that is cached"""
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.cache = tmp.name

    def fetch(self, *statuses, sources=False, data=None):
        """The number of requests made"""
        how = xtalk_extensions.fetch_sources if sources else xtalk_extensions.fetch
        with Server(*statuses) as server:
            how(data or pins(), self.cache, log=lambda text: None)
        return server.asked

    def test_a_package_takes_every_pinned_file(self):
        # (package.py names no platform: a package builds standalones for all)
        self.assertEqual(self.fetch(200, 200, 200, 200), 4)
        self.assertEqual(kept(self.cache),
                         [name for name, path in xtalk_extensions.export_entries(pins(), self.cache)])
        self.assertEqual(self.fetch(), 0)

    def test_a_refused_file_fails_the_package(self):
        # and leaves the files before it, which the cache must not keep:
        # CachedInTheChecks.test_a_package_keeps_the_files_only_when_it_has_them_all
        with self.assertRaisesRegex(xtalk_extensions.XtalkError, '404'):
            self.fetch(200, 404)
        self.assertEqual(kept(self.cache), ['one/%s/src/one.lcb' % ('1' * 40)])

    def test_the_documentation_takes_the_sources_once(self):
        self.assertEqual(self.fetch(200, 200, sources=True), 2)
        self.assertEqual(self.fetch(sources=True), 0)

    def test_a_new_pin_takes_only_what_changed(self):
        self.fetch(200, 200, sources=True)
        self.assertEqual(self.fetch(200, sources=True, data=pins(first='3' * 40)), 1)

    def test_a_kept_file_that_is_damaged_is_taken_again(self):
        self.fetch(200, 200, sources=True)
        with open(os.path.join(self.cache, *kept(self.cache)[0].split('/')), 'wb') as f:
            f.write(BODY[::-1])
        self.assertEqual(self.fetch(200, sources=True), 1)
        self.assertEqual(self.fetch(sources=True), 0)


class CachedInTheChecks(unittest.TestCase):
    PACKAGES = ('build-windows.yml', 'build-linux.yml', 'build-macos.yml')
    PINS = "${{ hashFiles('tools/oxt/xtalk-extensions.json') }}"
    # What builds the suite's extensions from the pins
    BUILDS = re.compile(r'xtalk_extensions\.py build|(?:wobble_forts|ember_bricks)_check\.py --runtime')
    # The cache of their files, which the packages' builds fill with every
    # platform's; the checks only read it
    RESTORE = re.compile(
        r"uses: actions/cache/restore@v\d+\n +with:\n +path: prebuilt/fetched-assets/xtalk\n"
        r" +key: oxt-xtalk-extensions-all-\$\{\{ hashFiles\('tools/oxt/xtalk-extensions\.json'\) \}\}\n")

    @staticmethod
    def workflow(name):
        with open(os.path.join(ROOT, '.github', 'workflows', name), encoding='utf-8') as f:
            return yaml.safe_load(f)['jobs']

    def test_each_check_that_builds_the_extensions_reads_the_packages_cache(self):
        found = []
        for path in sorted(glob.glob(os.path.join(ROOT, '.github', 'workflows', '*.yml'))):
            with open(path, encoding='utf-8') as f:
                jobs = f.read().split('\njobs:\n')[-1]
            for job in re.split(r'\n(?=  [A-Za-z0-9_-]+:\n)', jobs):
                code = '\n'.join(line for line in job.split('\n') if not line.lstrip().startswith('#'))
                built = self.BUILDS.search(code)
                if not built:
                    continue
                name = '%s %s' % (os.path.basename(path), job.strip().split(':')[0])
                found.append(name)
                restored = self.RESTORE.search(code)
                self.assertTrue(restored and restored.start() < built.start(), name)
        self.assertEqual(len(found), 3, found)

    def test_a_package_keeps_the_files_only_when_it_has_them_all(self):
        for name in self.PACKAGES:
            found = [job['steps'] for job in self.workflow(name).values()
                     if any(step.get('id') == 'xtalk-cache' for step in job.get('steps', ()))]
            self.assertEqual(len(found), 1, name)
            steps = found[0]
            ids = {step['id']: step for step in steps if 'id' in step}
            restore, package = ids['xtalk-cache'], ids['package']
            self.assertEqual(restore['with'], {'path': 'prebuilt/fetched-assets/xtalk',
                                               'key': 'oxt-xtalk-extensions-all-' + self.PINS}, name)
            self.assertRegex(package['run'], r'tools/oxt/package\.py|tools/ci/package-windows\.ps1', name)
            saves = [step for step in steps if step.get('uses', '').startswith('actions/cache/save@')
                     and step['with']['path'] == restore['with']['path']]
            self.assertEqual(len(saves), 1, name)
            save = saves[0]
            self.assertEqual(save['with']['key'], '${{ steps.xtalk-cache.outputs.cache-primary-key }}', name)
            # always(): also when a step after the package failed
            self.assertEqual(save['if'].split(' && ')[:2], ['always()', "steps.package.outcome == 'success'"], name)
            self.assertLess(steps.index(restore), steps.index(package), name)
            self.assertLess(steps.index(package), steps.index(save), name)

    def test_the_documentation_keeps_its_sources(self):
        steps = self.workflow('docs.yml')['docs']['steps']
        build = [step for step in steps if 'build_docs.sh' in step.get('run', '')][0]
        cache = [step for step in steps if step.get('uses', '').startswith('actions/cache@')][0]
        self.assertLess(steps.index(cache), steps.index(build))
        with open(os.path.join(ROOT, 'tools', 'ci', 'build_docs.sh'), encoding='utf-8') as f:
            script = f.read()
        folder = re.search(r' --xtalk-cache "\$work/([a-z]+)"', script).group(1)
        work = re.search(r'build_docs\.sh "\$RUNNER_TEMP/([a-z]+)"', build['run']).group(1)
        # a new pin starts from the files of the last (Kept.test_a_new_pin_...)
        self.assertEqual(cache['with'], {'path': '${{ runner.temp }}/%s/%s' % (work, folder),
                                         'key': 'oxt-xtalk-sources-' + self.PINS,
                                         'restore-keys': 'oxt-xtalk-sources-'})
        for line in script.split('\n'):
            if re.match(r' *rm ', line):
                self.assertNotIn('"$work/%s' % folder, line)


if __name__ == '__main__':
    unittest.main()
