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

"""A test build put on the site by hand stays there until the next release
(tools/pages/kept_build.py, .github/workflows/pages.yml)."""

import functools
import hashlib
import http.server
import io
import json
import os
import subprocess
import sys
import tempfile
import threading
import unittest
from contextlib import redirect_stderr

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, os.path.join(REPO, 'tools', 'pages'))
sys.path.insert(0, CI)

import kept_build  # noqa: E402
import nightly  # noqa: E402

IDE = 'OXT-Beyond-0.2.9-web-ide.zip'
PLAYER = 'OXT-Beyond-0.2.9-web-player.zip'
SITE_URL = 'https://${OWNER,,}.github.io/$NAME'


class Quiet(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass


class Down(Quiet):
    def do_GET(self):
        self.send_error(503)


class Site(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.dir = folder.name
        self.site = os.path.join(self.dir, 'site')
        self.to = os.path.join(self.dir, 'dist')
        os.mkdir(self.site)
        self.zips = []
        for name in (IDE, PLAYER):
            self.zips.append(os.path.join(self.dir, name))
            with open(self.zips[-1], 'wb') as f:
                f.write(b'the test build of ' + name.encode())

    def serve(self, handler=Quiet):
        server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), functools.partial(handler, directory=self.site))
        threading.Thread(target=server.serve_forever, daemon=True).start()
        self.addCleanup(server.server_close)
        self.addCleanup(server.shutdown)
        return 'http://127.0.0.1:%d' % server.server_port

    def save(self):
        kept_build.save(self.site, 'v0.2.9', 'run 12 (not released)', self.zips)

    def fetch(self, url, release='v0.2.9'):
        with redirect_stderr(io.StringIO()):
            return kept_build.fetch(url, release, self.to, wait=0)


class KeptBuild(Site):
    def test_it_is_kept_while_no_release_came(self):
        self.save()
        self.assertEqual(self.fetch(self.serve()), 'run 12 (not released)')
        for path in self.zips:
            with open(path, 'rb') as a, open(os.path.join(self.to, os.path.basename(path)), 'rb') as b:
                self.assertEqual(a.read(), b.read())

    def test_a_newer_release_takes_its_place(self):
        self.save()
        self.assertEqual(self.fetch(self.serve(), 'v0.2.10'), '')
        self.assertFalse(os.path.exists(self.to))

    def test_a_site_with_a_release_has_none(self):
        self.assertEqual(self.fetch(self.serve()), '')

    def test_a_site_that_cannot_be_read_is_an_error(self):
        # (not "no test build", which would take it off the site)
        with self.assertRaises(SystemExit) as raised:
            self.fetch(self.serve(Down))
        self.assertIn('stays as it is', str(raised.exception))

    def test_a_changed_zip_is_an_error(self):
        self.save()
        with open(os.path.join(self.site, kept_build.FOLDER, PLAYER), 'ab') as f:
            f.write(b'!')
        self.assertRaises(SystemExit, self.fetch, self.serve())

    def test_a_missing_zip_is_an_error(self):
        # (removed before the server starts: Windows removes no file that
        # the server still has open)
        self.save()
        os.remove(os.path.join(self.site, kept_build.FOLDER, PLAYER))
        self.assertRaises(SystemExit, self.fetch, self.serve())

    def test_only_the_web_zips(self):
        other = os.path.join(self.dir, 'other.zip')
        with open(other, 'wb') as f:
            f.write(b'x')
        self.assertRaises(SystemExit, kept_build.save, self.site, 'v0.2.9', 'run 1', [other])
        # and a record that names a path outside the folder is refused
        with open(os.path.join(self.site, kept_build.FOLDER, kept_build.RECORD), 'w', encoding='utf-8') as f:
            json.dump({'name': 'run 1', 'release': 'v0.2.9',
                       'files': {'../index.html': hashlib.sha256(b'').hexdigest()}}, f)
        self.assertRaises(SystemExit, self.fetch, self.serve())


class Workflow(Site):
    """pages.yml's own download step, with a gh that answers for GitHub."""

    def steps(self):
        import yaml
        with open(os.path.join(REPO, '.github', 'workflows', 'pages.yml'), encoding='utf-8') as f:
            jobs = yaml.safe_load(f)['jobs']
        return {step.get('name'): step.get('run', '') for step in jobs['site']['steps']}

    def run_step(self, event, newest, tag=''):
        script = self.steps()["Download the release's web files"]
        self.assertEqual(script.count(SITE_URL), 1)
        script = script.replace(SITE_URL, self.serve())
        tools = os.path.join(self.dir, 'bin')
        os.makedirs(tools, exist_ok=True)
        with open(os.path.join(tools, 'gh'), 'w', encoding='utf-8') as f:
            f.write('#!/bin/bash\n'
                    'if [ "$2" = list ]; then echo nightly-2026-12-24-1405; echo %s; exit; fi\n'
                    'echo "$3" >> "%s/downloaded"\n' % (newest, self.dir))
        os.chmod(os.path.join(tools, 'gh'), 0o755)
        written = os.path.join(self.dir, 'env')
        env = dict(os.environ, PATH=tools + os.pathsep + os.environ['PATH'], RUNNER_TEMP=self.dir,
                   GITHUB_ENV=written, REPO='o/n', OWNER='o', NAME='n', EVENT=event,
                   TAG=tag, BUILD_RUN='', IDE_RUN='')
        done = subprocess.run(['bash', '-eo', 'pipefail', '-c', script], cwd=REPO, env=env,
                              capture_output=True, text=True)
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        with open(written, encoding='utf-8') as f:
            values = dict(line.split('=', 1) for line in f.read().splitlines())
        self.assertEqual(values['NEWEST_RELEASE'], newest)
        return values, os.path.exists(os.path.join(self.dir, 'downloaded'))

    @unittest.skipIf(os.name == 'nt', 'the step runs on Linux')
    @unittest.skipIf(sys.platform == 'darwin', 'the step runs on Linux')
    def test_a_scheduled_run_keeps_the_test_build(self):
        self.save()
        values, downloaded = self.run_step('schedule', 'v0.2.9')
        self.assertEqual((values['TAG'], values['UNRELEASED']), ('run 12 (not released)', '1'))
        self.assertFalse(downloaded)
        self.assertEqual(sorted(os.listdir(self.to)), [IDE, PLAYER])

    @unittest.skipIf(os.name == 'nt', 'the step runs on Linux')
    @unittest.skipIf(sys.platform == 'darwin', 'the step runs on Linux')
    def test_every_other_run_takes_the_release(self):
        self.save()
        for event, newest, tag in (('schedule', 'v0.2.10', ''), ('workflow_dispatch', 'v0.2.9', ''),
                                   ('workflow_dispatch', 'v0.2.10', 'v0.2.10')):
            with self.subTest(event=event, newest=newest, tag=tag):
                values, downloaded = self.run_step(event, newest, tag)
                self.assertEqual(values['TAG'], newest)
                self.assertNotIn('UNRELEASED', values)
                self.assertTrue(downloaded)
                os.remove(os.path.join(self.dir, 'downloaded'))
                os.remove(os.path.join(self.dir, 'env'))

    def run_with_runs(self, name, repo, **inputs):
        """A step that takes a run's artifacts, with a gh whose runs all hold
        both web zips: (the environment it leaves, what gh was asked)."""
        tools, asked = os.path.join(self.dir, 'bin'), os.path.join(self.dir, 'asked')
        os.makedirs(tools, exist_ok=True)
        with open(os.path.join(tools, 'gh'), 'w', encoding='utf-8') as f:
            f.write('#!/bin/bash\n'
                    'case "$1 $2" in\n'
                    '  "release list") echo v0.2.9; exit;;\n'
                    '  "run list") echo "list of $4" >> "%(asked)s"; echo 77; exit;;\n'
                    '  "run download") echo "$3 of $5" >> "%(asked)s";;\n'
                    '  *) echo "gh $*: not expected" >&2; exit 1;;\n'
                    'esac\n'
                    'while [ $# -gt 0 ] && [ "$1" != --dir ]; do shift; done\n'
                    'mkdir -p "$2"; cp "%(dir)s"/*.zip "$2"; cd "$2"; sha256sum *.zip > SHA256SUMS\n'
                    % {'asked': asked, 'dir': self.dir})
        os.chmod(os.path.join(tools, 'gh'), 0o755)
        written = os.path.join(self.dir, 'env')
        env = dict(os.environ, PATH=tools + os.pathsep + os.environ['PATH'], RUNNER_TEMP=self.dir,
                   GITHUB_ENV=written, REPO=repo, OWNER='o', NAME='n', EVENT='workflow_dispatch',
                   TAG='v0.2.9', BUILD_RUN='', IDE_RUN='', RUN='')
        done = subprocess.run(['bash', '-eo', 'pipefail', '-c', self.steps()[name]], cwd=REPO,
                              env=dict(env, **inputs), capture_output=True, text=True)
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        with open(written, encoding='utf-8') as f:
            values = dict(line.split('=', 1) for line in f.read().splitlines())
        with open(asked, encoding='utf-8') as f:
            asked = f.read().splitlines()
        os.remove(written)
        os.remove(os.path.join(self.dir, 'asked'))
        return values, asked

    @unittest.skipIf(os.name == 'nt', 'the step runs on Linux')
    @unittest.skipIf(sys.platform == 'darwin', 'the step runs on Linux')
    def test_a_run_is_one_of_the_development_repository(self):
        # The builds run there, and the site is the public repository's
        for dev, public in list(nightly.READ_IN.items()) + [('a/fork', 'a/fork')]:
            with self.subTest(repo=public):
                values, asked = self.run_with_runs("Download the release's web files", public,
                                                   BUILD_RUN='12', IDE_RUN='34')
                self.assertEqual(asked, ['12 of ' + dev, '34 of ' + dev])
                self.assertEqual((values['TAG'], values['UNRELEASED']), ('run 12 (not released)', '1'))
                self.assertEqual(sorted(os.listdir(self.to)), [IDE, PLAYER])
                for name in (IDE, PLAYER):
                    os.remove(os.path.join(self.to, name))
                # the fallback for a release with no web IDE: main's newest
                # run, or the one given
                values, asked = self.run_with_runs("Fall back to main's web IDE", public)
                self.assertEqual(asked, ['list of ' + dev, '77 of ' + dev])
                self.assertEqual(values['IDE_FROM'], 'Web IDE run 77')
                self.assertEqual(sorted(os.listdir(self.to)), [IDE])
                os.remove(os.path.join(self.to, IDE))
                values, asked = self.run_with_runs("Fall back to main's web IDE", public, RUN='34')
                self.assertEqual(asked, ['34 of ' + dev])
                self.assertEqual(values['IDE_FROM'], 'Web IDE run 34')
                os.remove(os.path.join(self.to, IDE))

    def test_a_test_build_goes_up_with_its_zips(self):
        build = self.steps()['Build the site']
        saved = build.index('tools/pages/kept_build.py save')
        self.assertLess(build.index('tools/pages/build_pages.py --out'), saved)
        self.assertIn('if [ -n "${UNRELEASED:-}" ]; then\n  python3 tools/pages/kept_build.py save', build)
        self.assertIn('--release "$NEWEST_RELEASE" --name "$TAG" "$ide" "$player"', build)


if __name__ == '__main__':
    unittest.main()
