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

"""The action .github/actions/install-playwright, which fetches the
browsers' system packages with a time limit and from the cache before
Playwright installs them (the action says why).

It checks that every job whose browsers include WebKit installs Playwright
through the action, at the Playwright version its workflow pins elsewhere;
that the action installs through tools/ci/apt-install.sh --playwright,
which reads the package list from Playwright's dry run as the pinned
version prints it, run as root and through sudo, and reads none (so the
install runs as before) from anything else; that a fetch that does not
finish never stops the job before Playwright's own install (the helper's
own tests run it: test_apt_retry.py); and that web-ide.yml starts on a
change to the action.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import shutil
import subprocess
import unittest

import yaml

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
ACTION_DIR = os.path.join('.github', 'actions', 'install-playwright')
ACTION = os.path.join(REPO, ACTION_DIR, 'action.yml')
HELPER = os.path.join(REPO, 'tools', 'ci', 'apt-install.sh')
WORKFLOWS = os.path.join(REPO, '.github', 'workflows')

# What Playwright 1.56.0's `install-deps --dry-run webkit` printed, as root
# and as a user with sudo (the runner's), cut to a few packages
DRY_RUN_ROOT = ('sh -c "apt-get update&& apt-get install -y --no-install-recommends '
                'gstreamer1.0-libav libicu74 libwoff1 fonts-freefont-ttf"\n')
DRY_RUN_SUDO = ('sudo -- sh -c "apt-get update&& apt-get install -y --no-install-recommends '
                'gstreamer1.0-libav libicu74 libwoff1 fonts-freefont-ttf"\n')
PACKAGES = ['gstreamer1.0-libav', 'libicu74', 'libwoff1', 'fonts-freefont-ttf']


def load(path):
    with open(path, encoding='utf-8') as f:
        return yaml.safe_load(f)


def install_step(action):
    steps = [s for s in action['runs']['steps'] if s.get('id') == 'install']
    assert len(steps) == 1, 'one step with the id install'
    return steps[0]


def browsers(job):
    matrix = (job.get('strategy') or {}).get('matrix') or {}
    found = list(matrix.get('browser') or [])
    for extra in matrix.get('include') or []:
        if 'browser' in extra:
            found.append(extra['browser'])
    return found


def playwright_steps(job):
    """The job's steps that install Playwright, by their name."""
    return [s for s in job.get('steps') or []
            if str(s.get('name', '')).startswith('Install Playwright')]


class TheAction(unittest.TestCase):

    def setUp(self):
        self.action = load(ACTION)
        self.script = install_step(self.action)['run']

    def test_composite_with_its_inputs(self):
        self.assertEqual(self.action['runs']['using'], 'composite')
        self.assertEqual(sorted(self.action['inputs']), ['browsers', 'venv', 'version'])
        for name, spec in self.action['inputs'].items():
            self.assertTrue(spec.get('required'), name)

    def test_cache_restored_and_saved_under_one_key(self):
        steps = self.action['runs']['steps']
        restore = [s for s in steps if str(s.get('uses', '')).startswith('actions/cache/restore@')]
        save = [s for s in steps if str(s.get('uses', '')).startswith('actions/cache/save@')]
        self.assertEqual(len(restore), 1)
        self.assertEqual(len(save), 1)
        self.assertEqual(restore[0]['with']['key'], save[0]['with']['key'])
        self.assertEqual(restore[0]['with']['path'], save[0]['with']['path'])
        # saved only when the install says so, and a failed save is no failure
        self.assertEqual(save[0]['if'], "steps.install.outputs.save == 'true'")
        self.assertTrue(save[0].get('continue-on-error'))
        # the key names the runner image, the version and the browsers
        key_step = [s for s in steps if s.get('id') == 'key'][0]['run']
        for part in ('ImageOS', 'ImageVersion', 'VERSION', 'uname -m', 'names'):
            self.assertIn(part, key_step)

    def helper(self):
        with open(HELPER, encoding='utf-8') as f:
            return f.read()

    def sed_expression(self):
        # (the helper's --playwright reads it)
        m = re.search(r"install-deps --dry-run \"\$@\" \|\s*sed -n '([^']*)'", self.helper())
        self.assertIsNotNone(m, 'the dry run is read with sed -n')
        return m.group(1)

    @unittest.skipUnless(shutil.which('sed') and shutil.which('bash'), 'needs sed and bash')
    def test_reads_the_dry_run(self):
        expression = self.sed_expression()
        for text in (DRY_RUN_ROOT, DRY_RUN_SUDO):
            out = subprocess.run(['sed', '-n', expression], input=text, text=True,
                                 capture_output=True, check=True).stdout
            self.assertEqual(out.split(), PACKAGES, text)
        # A dry run printed another way names nothing, and the install
        # then runs as before (no fetch)
        for text in ('Missing system dependencies (82):\n  libicu74\n', '', 'apt-get install x\n'):
            out = subprocess.run(['sed', '-n', expression], input=text, text=True,
                                 capture_output=True, check=True).stdout
            self.assertEqual(out.strip(), '', text)

    def test_installs_through_the_helper_after_the_cache(self):
        s = self.script
        call = 'bash "$GITHUB_WORKSPACE/tools/ci/apt-install.sh" --playwright "$VENV/bin/python" "${browsers[@]}"'
        self.assertEqual(s.count(call), 1)
        # the cached packages are in apt's cache before it, and nothing
        # else installs
        self.assertLess(s.index('sudo cp "$debs"/*.deb /var/cache/apt/archives/'), s.index(call))
        self.assertNotIn('-m playwright install', s.replace(call, ''))
        self.assertNotIn('apt-get install', s)

    def test_the_helper_fetches_within_a_limit_and_never_fatally(self):
        h = self.helper()
        # the fetch's apt-get calls have a time limit; Playwright's install
        # (and any install) none
        self.assertIn('timeout "$limit" "${apt[@]}" update', h)
        self.assertIn('timeout "$limit" "${apt[@]}" install -y "${recommends[@]}" --download-only "$@"', h)
        # (without the packages they only recommend, as Playwright's own
        # install asks: only --with-recommends, which is not the playwright
        # mode, takes them; #597's review)
        self.assertIn('recommends=(--no-install-recommends)\n', h)
        self.assertEqual(h.count('recommends=()'), 1)
        self.assertIn('--with-recommends) recommends=(); shift ;;', h)
        self.assertNotIn('timeout "$limit" "$python"', h)
        # the playwright mode installs after the fetch whatever it did: the
        # script does not stop on a failure (no set -e), and the fetch is
        # not in an and-list with the install
        self.assertNotRegex(h, r'(?m)^set -[a-z]*e')
        playwright = h[h.index('  playwright)'):]
        self.assertLess(playwright.index('tries "${pkgs[@]}"'),
                        playwright.index('"$python" -m playwright install --with-deps "$@"'))
        self.assertNotIn('tries "${pkgs[@]}" &&', playwright)

    def test_saves_on_a_miss_after_the_install(self):
        # every package installed is in apt's cache once the install
        # finished, fetched first or by Playwright (the step ends, under
        # bash -e, when the install fails)
        s = self.script
        self.assertIn('if [ "$HIT" != true ]; then', s)
        self.assertLess(s.index('apt-install.sh" --playwright'), s.index('if [ "$HIT" != true ]; then'))
        self.assertIn('echo "save=true" >> "$GITHUB_OUTPUT"', s)


class TheWorkflows(unittest.TestCase):

    def test_every_webkit_job_uses_the_action(self):
        found = 0
        for name in sorted(os.listdir(WORKFLOWS)):
            if not name.endswith('.yml'):
                continue
            workflow = load(os.path.join(WORKFLOWS, name))
            for job_id, job in (workflow.get('jobs') or {}).items():
                if 'webkit' not in browsers(job):
                    continue
                steps = playwright_steps(job)
                if not steps:
                    continue
                found += 1
                for step in steps:
                    where = '%s: %s' % (name, job_id)
                    self.assertEqual(step.get('uses'), './' + ACTION_DIR.replace(os.sep, '/'), where)
                    self.assertEqual(step['with']['browsers'], '${{ matrix.browser }}', where)
                    self.assertEqual(step['with']['venv'], '${{ runner.temp }}/playwright', where)
                    self.assertEqual(str(step['with']['version']), '1.56.0', where)
        # web.yml's check, the web IDE's soak and its xTalk Suite
        self.assertEqual(found, 3)

    def test_web_ide_starts_on_a_change_to_the_action(self):
        workflow = load(os.path.join(WORKFLOWS, 'web-ide.yml'))
        on = workflow.get('on', workflow.get(True))
        # (a pull request does; the night starts main's run by the same
        # list, tools/ci/nightly.py)
        self.assertIn('.github/actions/install-playwright/**', on['pull_request']['paths'])


if __name__ == '__main__':
    unittest.main()


class BrowserDownloadIsRetried(unittest.TestCase):
    """The macOS and Windows builds' web standalone checks download
    Chromium from Playwright's host. On 2026-12-13 a macOS runner could not
    reach it (ENOTFOUND, then a closed connection), the build failed, and
    the night's nightly was held back: the download is tried four times."""

    def steps(self, name):
        workflow = load(os.path.join(WORKFLOWS, name))
        found = []
        for job in workflow['jobs'].values():
            for step in job.get('steps', []):
                run = step.get('run') or ''
                if re.search(r'-m playwright install chromium\b', run):
                    found.append(run)
        return found

    def test_every_download_is_in_a_loop_of_four(self):
        for name, loop in (('build-macos.yml', 'for i in 1 2 3 4; do'),
                           ('build-windows.yml', 'foreach ($i in 1..4) {')):
            runs = self.steps(name)
            self.assertTrue(runs, name + ' has no web check that downloads Chromium')
            for run in runs:
                before, _, after = run.partition('-m playwright install chromium')
                self.assertIn(loop, before.splitlines()[-2], name)
                self.assertNotIn('-m playwright install chromium', after, name)

    # (the loop is macOS's: on Windows, bash may be WSL's with no Linux in it)
    @unittest.skipUnless(os.name == 'posix' and shutil.which('bash'), 'needs a POSIX bash')
    def test_the_mac_loop_tries_again_and_gives_up_after_four(self):
        run = self.steps('build-macos.yml')[0]
        lines = run.splitlines()
        start = next(i for i, line in enumerate(lines) if 'for i in 1 2 3 4; do' in line)
        end = next(i for i in range(start, len(lines)) if lines[i].strip() == 'done')
        loop = '\n'.join(lines[start:end + 1]).replace('sleep 60', 'sleep 0')
        import tempfile
        with tempfile.TemporaryDirectory() as temp:
            os.makedirs(os.path.join(temp, 'playwright', 'bin'))
            fake = os.path.join(temp, 'playwright', 'bin', 'python')
            with open(fake, 'w') as f:
                # fails until its count reaches $SUCCEED_ON
                f.write('#!/bin/sh\nn=$(cat "$COUNT" 2>/dev/null || echo 0)\n'
                        'n=$((n + 1)); echo $n > "$COUNT"\n'
                        '[ "$n" -ge "$SUCCEED_ON" ]\n')
            os.chmod(fake, 0o755)
            for succeed_on, status, tries in ((3, 0, 3), (9, 1, 4)):
                count = os.path.join(temp, 'count%d' % succeed_on)
                result = subprocess.run(['bash', '-e', '-o', 'pipefail', '-c', loop + '\necho finished'],
                                        env=dict(os.environ, RUNNER_TEMP=temp, COUNT=count,
                                                 SUCCEED_ON=str(succeed_on)),
                                        capture_output=True, text=True)
                self.assertEqual(result.returncode, status, result.stdout + result.stderr)
                with open(count) as f:
                    self.assertEqual(int(f.read()), tries)
                self.assertEqual('finished' in result.stdout, status == 0)
