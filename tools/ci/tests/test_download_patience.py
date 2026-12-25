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
three minutes, and those checks keep the files in the Actions cache.

  python3 -m unittest discover -s tools/ci/tests
"""

import glob
import hashlib
import io
import os
import re
import sys
import tempfile
import unittest
import urllib.error
from unittest import mock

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
        self.patches = [mock.patch('urllib.request.build_opener', lambda *handlers: self),
                        mock.patch.object(fetch_assets.time, 'sleep', self.waited.append)]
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


class Unpinned(Pinned):
    """xtalk_extensions._http_get, a file that is being pinned"""
    ERROR = xtalk_extensions.XtalkError

    def download(self):
        return xtalk_extensions._http_get(URL, lambda text: None)


class CachedInTheChecks(unittest.TestCase):
    # What builds the suite's extensions from the pins
    BUILDS = re.compile(r'xtalk_extensions\.py build|(?:wobble_forts|ember_bricks)_check\.py --runtime')
    # The cache of their files: the whole of a platform's, begun from the
    # packages' (build-linux.yml, build-macos.yml)
    RESTORE = re.compile(
        r"uses: actions/cache@v\d+\n +with:\n +path: prebuilt/fetched-assets/xtalk\n"
        r" +key: oxt-xtalk-extensions-[a-z0-9_-]+-(\$\{\{ hashFiles\('tools/oxt/xtalk-extensions\.json'\) \}\})\n"
        r" +restore-keys: oxt-xtalk-extensions-\1\n")

    def test_each_check_that_builds_the_extensions_keeps_their_files(self):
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

    def test_the_packages_begin_the_cache(self):
        for name in ('build-linux.yml', 'build-macos.yml'):
            with open(os.path.join(ROOT, '.github', 'workflows', name), encoding='utf-8') as f:
                self.assertIn("path: prebuilt/fetched-assets/xtalk\n          key: oxt-xtalk-extensions-"
                              "${{ hashFiles('tools/oxt/xtalk-extensions.json') }}\n", f.read(), name)


if __name__ == '__main__':
    unittest.main()
