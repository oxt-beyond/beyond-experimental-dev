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

"""Which pull requests take the Mac IDE screenshots, and the step that
decides it.

The Mac test jobs' IDE screenshots, light and dark, are about 24 of their
45 minutes, and the IDE tour on macOS 26 is a job of its own, all on
GitHub's macOS runners, of which the account has 5 at a time. Since
December 2026 a pull request that changes nothing of the IDE, or of how
macOS draws it, leaves them out (.github/workflows/build-macos.yml, the job
mac-ide): the Linux build's tour still opens the IDE's windows, and the Mac
tests still run the everyday IDE tasks.

Leaving them out must never be the answer to a question GitHub did not
answer in full. A push, a run by hand and a release take them; so does a
pull request whose files GitHub did not list, or listed short of the number
it counts (its list stops at 3000), and one that renames a file out of the
IDE. The job's step is run below as Actions runs it, with a `gh` that
answers as GitHub would. And each path the pattern names must name files
that exist, so that a folder renamed later does not quietly turn the
screenshots off for it.

  python3 -m unittest discover -s tools/ci/tests
"""

import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

import yaml

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
WORKFLOW = os.path.join(REPO, '.github', 'workflows', 'build-macos.yml')
GATE = "needs.gate.outputs.build != 'false'"
TAKES = "needs.mac-ide.outputs.screenshots != 'false'"
SCREENSHOT_STEPS = ('IDE screenshots, light', 'IDE screenshots, dark')

# Files a change to which must take the screenshots, one or more for each
# path of the pattern; each exists
IDE_FILES = (
    'ide/Toolset/palettes/tools/revtools.livecodescript',
    'ide-support/revsaveasstandalone.livecodescript',
    'libgraphics/src/context.cpp',
    'engine/src/mac-window.mm',
    'engine/src/osxprinter.cpp',
    'engine/src/coretextfonts.mm',
    'engine/src/oxttheme.cpp',
    'engine/src/desktop-stack.cpp',
    'engine/src/platform-window.cpp',
    'engine/src/native-layer-mac.mm',
    'engine/src/externalv1.mm',
    'tools/ci/ui_tour.py',
    'tools/ci/ui_tour_page.py',
    'tools/ci/ui-tour.livecodescript',
    'tools/ci/print_images.py',
    '.github/workflows/build-macos.yml',
)

# And files a change to which leaves them out
OTHER_FILES = (
    'engine/src/objectstream.cpp',
    'engine/src/lnxstack.cpp',
    'engine/src/w32stack.cpp',
    'engine/src/cdata.cpp',
    'libfoundation/src/foundation-string.cpp',
    'tests/lcs/core/array/array.livecodescript',
    'tools/ci/tests/test_ui_tour.py',
    'tools/ci/everyday-tasks.livecodescript',
    'tools/ci/run_ci_tests.py',
    '.github/workflows/build-linux.yml',
    '.github/workflows/ci-checks.yml',
    'docs/development/testing.md',
    'CHANGELOG.md',
)

# `gh` as the step calls it, answering from $STATE/pr.json: changed_files
# (null for an answer that is no number), files (each a filename and,
# renamed, a previous_filename), and fail_pull and fail_files, how many
# calls of each GitHub does not answer before it does. It prints what gh's
# --jq would; tests/JqExpression holds that to jq itself.
FAKE_GH = r'''#!@PYTHON@
import json, os, sys
state = os.environ['STATE']
args = sys.argv[1:]
with open(os.path.join(state, 'calls'), 'a') as f:
    f.write(' '.join(args) + '\n')
with open(os.path.join(state, 'pr.json')) as f:
    pr = json.load(f)
kind = 'files' if args[1].split('?')[0].endswith('/files') else 'pull'
seen = os.path.join(state, 'seen-' + kind)
n = int(open(seen).read()) if os.path.exists(seen) else 0
with open(seen, 'w') as f:
    f.write(str(n + 1))
if n < pr.get('fail_' + kind, 0):
    sys.stderr.write('gh: HTTP 502\n')
    sys.exit(1)
if kind == 'pull':
    print('null' if pr['changed_files'] is None else pr['changed_files'])
else:
    for entry in pr['files']:
        print(entry['filename'] + '\t' + (entry.get('previous_filename') or ''))
'''
FAKE_SLEEP = '#!/bin/bash\necho "$1" >> "$STATE/sleeps"\n'
# (it notes the limit and runs the command: a Mac has no timeout of its own)
FAKE_TIMEOUT = '#!/bin/bash\necho "$1" >> "$STATE/limits"\nshift\nexec "$@"\n'


def load():
    with open(WORKFLOW, encoding='utf-8') as f:
        return yaml.safe_load(f)


def job(name):
    return load()['jobs'][name]


def ask_step():
    return job('mac-ide')['steps'][0]


def pattern():
    return ask_step()['env']['MAC_IDE_PATHS']


def alternatives(text):
    """The pattern's paths: its top-level alternatives, each with its own
    group of alternatives spelled out."""
    assert text.startswith('^(') and text.endswith(')'), text
    body = text[2:-1]
    top, depth, start = [], 0, 0
    for i, c in enumerate(body):
        if c == '(':
            depth += 1
        elif c == ')':
            depth -= 1
        elif c == '|' and depth == 0:
            top.append(body[start:i])
            start = i + 1
    top.append(body[start:])
    out = []
    for alt in top:
        group = re.match(r'^([^(]*)\(([^()]*)\)(.*)$', alt)
        if group:
            out.extend(group.group(1) + inner + group.group(3) for inner in group.group(2).split('|'))
        else:
            out.append(alt)
    return out


def takes(path):
    return re.search(pattern(), path) is not None


def jq_files_expression():
    run = ask_step()['run']
    found = re.findall(r"--jq '([^']*)'", run)
    assert len(found) == 1, found
    return found[0]


# What the step asks of each file: the fake `gh` prints what this prints,
# and JqExpression holds it to jq
FILES_JQ = '.[] | .filename + "\\t" + (.previous_filename // "")'


def evaluate(output):
    """TAKES as Actions evaluates it. A job that failed before its step
    wrote the output gives the empty string, which is not 'false'."""
    return output != 'false'


class Paths(unittest.TestCase):

    def test_a_change_to_the_ide_or_the_mac_drawing_code_takes_them(self):
        for path in IDE_FILES:
            with self.subTest(path=path):
                self.assertTrue(os.path.isfile(os.path.join(REPO, path)), path)
                self.assertTrue(takes(path))

    def test_a_change_to_anything_else_leaves_them_out(self):
        for path in OTHER_FILES:
            with self.subTest(path=path):
                self.assertTrue(os.path.isfile(os.path.join(REPO, path)), path)
                self.assertFalse(takes(path))

    def test_a_path_is_matched_from_its_start(self):
        for path in ('docs/ide/palettes.md', 'tests/engine/src/mac-window.mm',
                     'x/.github/workflows/build-macos.yml', '.github/workflows/build-macos.yml.orig'):
            with self.subTest(path=path):
                self.assertFalse(takes(path))

    def test_each_path_names_files_that_exist(self):
        # A folder or file renamed later leaves its old name in the pattern,
        # which then matches nothing: its changes would quietly stop taking
        # the screenshots
        paths = alternatives(pattern())
        self.assertGreaterEqual(len(paths), 10)
        try:
            tracked = subprocess.run(['git', 'ls-files'], cwd=REPO, stdout=subprocess.PIPE,
                                     stderr=subprocess.DEVNULL, text=True, check=True).stdout.splitlines()
        except (OSError, subprocess.CalledProcessError):
            self.skipTest('git cannot list the files here')
        if not tracked:
            self.skipTest('git cannot list the files here')
        for path in paths:
            with self.subTest(path=path):
                self.assertTrue(any(re.match(path, f) for f in tracked), path)
        # and each is matched by one of IDE_FILES, so the examples above
        # cover the whole pattern
        for path in paths:
            with self.subTest(example_for=path):
                self.assertTrue(any(re.match(path, f) for f in IDE_FILES), path)


class Conditions(unittest.TestCase):

    def test_the_job(self):
        spec = job('mac-ide')
        self.assertEqual(spec['needs'], 'gate')
        self.assertEqual(spec['if'], '${{ %s }}' % GATE)
        # a Linux runner, not a Mac: it only asks GitHub
        self.assertEqual(spec['runs-on'], 'ubuntu-24.04')
        self.assertLessEqual(spec['timeout-minutes'], 5)
        # a failure of its own must not stop the tests, which then take
        # the screenshots
        self.assertIs(spec['continue-on-error'], True)
        self.assertEqual(spec['outputs'], {'screenshots': '${{ steps.ask.outputs.screenshots }}'})
        self.assertEqual(ask_step()['id'], 'ask')
        self.assertTrue(evaluate(''))
        self.assertTrue(evaluate('true'))
        self.assertFalse(evaluate('false'))

    def test_only_the_screenshots_and_the_macos_26_tour_are_left_out(self):
        test = job('test')
        self.assertIn('mac-ide', test['needs'])
        self.assertEqual(test['if'], '${{ %s }}' % GATE)
        named = {s.get('name'): s for s in test['steps']}
        for name in SCREENSHOT_STEPS:
            with self.subTest(step=name):
                self.assertEqual(named[name]['if'], "${{ !cancelled() && %s }}" % TAKES)
        # every other step of the tests, the everyday IDE tasks among them,
        # runs as before
        for s in test['steps']:
            if s.get('name') not in SCREENSHOT_STEPS:
                with self.subTest(step=s.get('name')):
                    self.assertNotIn('mac-ide', json.dumps(s))
        self.assertIn('Everyday IDE tasks', named)
        tour = job('tour-macos-26')
        self.assertIn('mac-ide', tour['needs'])
        # the gate's term last, as every job's (test_draft_builds.py)
        self.assertEqual(tour['if'], '${{ %s && %s }}' % (TAKES, GATE))

    def test_the_step_asks_github_what_the_fake_gh_answers(self):
        self.assertEqual(jq_files_expression(), FILES_JQ)

    def test_nothing_else_reads_it(self):
        with open(WORKFLOW, encoding='utf-8') as f:
            text = f.read()
        # the two steps' conditions and the tour's
        self.assertEqual(text.count('needs.mac-ide.'), 3)
        for name, spec in load()['jobs'].items():
            if name not in ('test', 'tour-macos-26'):
                with self.subTest(job=name):
                    self.assertNotIn('mac-ide', json.dumps(spec.get('needs', [])))


# The step runs on an Ubuntu runner; it is run here only where bash is
POSIX = unittest.skipUnless(os.name == 'posix' and shutil.which('bash'), 'the step runs in bash on Linux')


@POSIX
class Step(unittest.TestCase):
    """The job's step, run as Actions runs a step of a job whose shell is
    bash, with `gh`, `sleep` and `timeout` of this test first on the PATH."""

    def setUp(self):
        self.state = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.state)
        bindir = os.path.join(self.state, 'bin')
        os.mkdir(bindir)
        fake_gh = FAKE_GH.replace('@PYTHON@', sys.executable)
        for tool, text in (('gh', fake_gh), ('sleep', FAKE_SLEEP), ('timeout', FAKE_TIMEOUT)):
            path = os.path.join(bindir, tool)
            with open(path, 'w', encoding='utf-8', newline='\n') as f:
                f.write(text)
            os.chmod(path, 0o755)
        self.script = os.path.join(self.state, 'step.sh')
        with open(self.script, 'w', encoding='utf-8', newline='\n') as f:
            f.write(ask_step()['run'])
        self.env = {
            'PATH': bindir + os.pathsep + os.environ['PATH'],
            'STATE': self.state,
            'GITHUB_OUTPUT': os.path.join(self.state, 'output'),
            'GH_TOKEN': 'token',
            'REPO': 'owner/repo',
            'MAC_IDE_PATHS': pattern(),
        }

    def lines(self, name):
        path = os.path.join(self.state, name)
        if not os.path.exists(path):
            return []
        with open(path, encoding='utf-8') as f:
            return f.read().splitlines()

    def ask(self, event='pull_request', files=(), count='auto', number='701', **fail):
        """Runs the step for a pull request with FILES (paths, or
        (path, old path) for a renamed one) of which GitHub counts COUNT;
        returns its output `screenshots` and what it printed."""
        entries = [{'filename': f} if isinstance(f, str) else {'filename': f[0], 'previous_filename': f[1]}
                   for f in files]
        pr = dict(files=entries, changed_files=len(entries) if count == 'auto' else count, **fail)
        with open(os.path.join(self.state, 'pr.json'), 'w', encoding='utf-8') as f:
            json.dump(pr, f)
        for name in ('calls', 'limits', 'sleeps', 'seen-pull', 'seen-files', 'output'):
            path = os.path.join(self.state, name)
            if os.path.exists(path):
                os.remove(path)
        # the shell line of a step whose shell is bash
        p = subprocess.run(['bash', '--noprofile', '--norc', '-eo', 'pipefail', self.script],
                           env=dict(self.env, EVENT_NAME=event, PR_NUMBER=number),
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=120)
        self.assertEqual(p.returncode, 0, p.stdout)
        output = self.lines('output')
        self.assertEqual(len(output), 1, output)
        self.assertRegex(output[0], r'^screenshots=(true|false)$')
        return output[0][len('screenshots='):], p.stdout

    def calls(self):
        return ['api repos/owner/repo/pulls/701 --jq .changed_files',
                "api repos/owner/repo/pulls/701/files?per_page=100 --paginate --jq %s" % FILES_JQ]

    def test_no_pull_request_takes_them_without_asking(self):
        # a push to main, a tag's push (which is also what release.yml's
        # call looks like to the called workflow) and a run by hand
        for event in ('push', 'workflow_dispatch', 'workflow_call'):
            with self.subTest(event=event):
                screenshots, said = self.ask(event, number='')
                self.assertEqual(screenshots, 'true')
                self.assertEqual(self.lines('calls'), [])
                self.assertIn('No pull request (%s)' % event, said)

    def test_a_pull_request_that_changes_the_ide_takes_them(self):
        screenshots, said = self.ask(files=['tests/lcs/core/array/array.livecodescript',
                                            'ide/Toolset/palettes/tools/revtools.livecodescript'])
        self.assertEqual(screenshots, 'true')
        self.assertTrue(evaluate(screenshots))
        # two questions, each given up after a while
        self.assertEqual(self.lines('calls'), self.calls())
        self.assertEqual(self.lines('limits'), ['30', '60'])
        self.assertEqual(self.lines('sleeps'), [])
        # the files that decided it are in the log
        self.assertIn('ide/Toolset/palettes/tools/revtools.livecodescript', said)
        self.assertNotIn('core/array/array', said)
        self.assertNotIn('::warning::', said)
        self.assertNotIn('::notice::', said)

    def test_each_file_of_the_ide_takes_them_alone(self):
        # by grep -E as the step runs it, which Paths checks with Python's re
        for path in IDE_FILES:
            with self.subTest(path=path):
                screenshots, _ = self.ask(files=[path])
                self.assertEqual(screenshots, 'true')

    def test_one_that_changes_nothing_of_it_leaves_them_out(self):
        screenshots, said = self.ask(files=list(OTHER_FILES))
        self.assertEqual(screenshots, 'false')
        self.assertFalse(evaluate(screenshots))
        self.assertEqual(self.lines('calls'), self.calls())
        # said as a notice, which the run's page shows
        self.assertIn('::notice::Pull request #701 changes nothing of the IDE', said)
        self.assertNotIn('::warning::', said)

    def test_a_file_renamed_out_of_the_ide_takes_them(self):
        screenshots, said = self.ask(files=[('docs/old-palette.livecodescript',
                                             'ide/Toolset/palettes/old-palette.livecodescript')])
        self.assertEqual(screenshots, 'true')
        self.assertIn('ide/Toolset/palettes/old-palette.livecodescript', said)
        # and one renamed between two other places does not
        screenshots, _ = self.ask(files=[('docs/b.md', 'docs/a.md')])
        self.assertEqual(screenshots, 'false')

    def test_a_list_cut_short_takes_them(self):
        # GitHub lists 3000 files at most; the rest could be the IDE's
        screenshots, said = self.ask(files=['docs/a.md', 'docs/b.md'], count=3001)
        self.assertEqual(screenshots, 'true')
        self.assertIn('::warning::GitHub listed 2 of the 3001 files of pull request #701', said)

    def test_a_count_that_is_no_number_takes_them(self):
        screenshots, said = self.ask(files=['docs/a.md'], count=None)
        self.assertEqual(screenshots, 'true')
        self.assertIn('::warning::GitHub listed 1 of the null files', said)

    def test_no_files_takes_them(self):
        screenshots, said = self.ask(files=[])
        self.assertEqual(screenshots, 'true')
        self.assertIn('::warning::GitHub listed 0 of the 0 files', said)

    def test_no_answer_takes_them_and_says_so(self):
        for fail in ({'fail_pull': 9}, {'fail_files': 9}):
            with self.subTest(fail=fail):
                screenshots, said = self.ask(files=['docs/a.md'], **fail)
                self.assertEqual(screenshots, 'true')
                # asked three times, with a wait between the tries and none after
                self.assertEqual(self.lines('sleeps'), ['5', '10'])
                self.assertEqual(said.count('gh: HTTP 502'), 3)
                self.assertIn('::warning::GitHub listed 0 of the ? files of pull request #701', said)
                self.assertEqual(len([c for c in self.lines('calls') if '--jq .changed_files' in c]), 3)

    def test_a_later_answer_counts(self):
        screenshots, said = self.ask(files=['docs/a.md'], fail_files=2)
        self.assertEqual(screenshots, 'false')
        self.assertEqual(self.lines('sleeps'), ['5', '10'])
        self.assertNotIn('::warning::', said)
        screenshots, said = self.ask(files=['ide/x.livecodescript'], fail_pull=1)
        self.assertEqual(screenshots, 'true')
        self.assertEqual(self.lines('sleeps'), ['5'])

    def test_a_long_list_of_the_ide_s_files(self):
        # all 3000 that GitHub lists: the log names the first 20
        files = ['ide/palette-%04d.livecodescript' % i for i in range(3000)]
        screenshots, said = self.ask(files=files)
        self.assertEqual(screenshots, 'true')
        self.assertEqual(len([l for l in said.splitlines() if l.startswith('ide/palette-')]), 20)


@unittest.skipUnless(shutil.which('jq'), 'jq is not here')
class JqExpression(unittest.TestCase):
    """The fake `gh` prints what the step's --jq would print; jq says so too
    (gh's --jq is gojq, which reads this expression the same way, and
    prints a string as it is, as jq -r does)."""

    def test_the_lines(self):
        page = [{'filename': 'ide/a.livecodescript', 'status': 'modified'},
                {'filename': 'docs/b.md', 'previous_filename': 'ide/b.md', 'status': 'renamed'},
                {'filename': 'docs/c.md', 'previous_filename': None}]
        p = subprocess.run(['jq', '-r', FILES_JQ], input=json.dumps(page),
                           stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, check=True)
        self.assertEqual(p.stdout.splitlines(), ['ide/a.livecodescript\t', 'docs/b.md\tide/b.md', 'docs/c.md\t'])


if __name__ == '__main__':
    unittest.main()
