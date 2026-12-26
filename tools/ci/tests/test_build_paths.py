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

"""The paths-ignore lists of the three build workflows: a change to a file
that a platform's build uses must start that build.

Each build workflow skips a push or pull request that changes only files of
its paths-ignore list (what only the other platforms use, and what builds
nothing). This checks every list against what the workflow names: the
workflow file itself, the workflows of the repository it calls (a job's
"uses: ./.github/workflows/<file>", such as docs.yml) and those they call,
every file of tools/ci that any of them names, and every file of tools/ci
that those name in turn (an import, a script it runs, a baseline it
reads), none of which may be in the list. It also checks that push and
pull_request share the list (the macOS build has no push trigger since
December 2026: mac-nightly.yml starts main's builds), and that every entry
of the list matches a file, so that a renamed file does not leave a stale
entry behind.

  python3 -m unittest discover -s tools/ci/tests
"""

import ast
import os
import re
import unittest

import yaml

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
CI = os.path.join(REPO, 'tools', 'ci')
WORKFLOWS = os.path.join(REPO, '.github', 'workflows')
BUILDS = ('build-windows.yml', 'build-linux.yml', 'build-macos.yml')
# the builds a push to main does not start (mac-nightly.yml starts them)
NIGHTLY = ('build-macos.yml',)


def glob_regex(pattern):
    """GitHub's path filter glob: * and ? stop at /, ** does not."""
    out = []
    i = 0
    while i < len(pattern):
        c = pattern[i]
        if pattern.startswith('**', i):
            out.append('.*')
            i += 2
            continue
        out.append({'*': '[^/]*', '?': '[^/]'}.get(c, re.escape(c)))
        i += 1
    return re.compile('^' + ''.join(out) + '$')


def ignored(patterns, path):
    return [p for p in patterns if glob_regex(p).match(path)]


def repo_files():
    out = []
    # the folders the lists name files in (engine/src/java: the Android
    # runtime's Java layer, which no desktop build compiles; config: the
    # NDK version that only the Android engine's build reads)
    for top in ('.github', 'tools', 'changelog', 'config', os.path.join('engine', 'src', 'java')):
        for root, dirs, files in os.walk(os.path.join(REPO, top)):
            dirs[:] = [d for d in dirs if d != '__pycache__']
            for f in files:
                out.append(os.path.relpath(os.path.join(root, f), REPO).replace(os.sep, '/'))
    out += [f for f in os.listdir(REPO) if os.path.isfile(os.path.join(REPO, f))]
    return out


def ci_files():
    return sorted(f for f in os.listdir(CI) if os.path.isfile(os.path.join(CI, f)))


def read(path):
    with open(path, encoding='utf-8', errors='replace') as f:
        return f.read()


def named(text, names):
    """The names of tools/ci files that the text mentions."""
    return set(n for n in names if re.search(r'(?<![\w.-])' + re.escape(n) + r'(?![\w-])', text))


def code_of(name):
    """What a file of tools/ci does with other files, without what it only
    says about them: a Python file's imports and its strings other than
    docstrings, another script's lines that are not comments, and nothing
    for a baseline (a list of test names)."""
    path = os.path.join(CI, name)
    text = read(path)
    if name.endswith('.txt'):
        return ''
    if name.endswith('.py'):
        tree = ast.parse(text, path)
        docstrings = set()
        for node in ast.walk(tree):
            if isinstance(node, (ast.Module, ast.ClassDef, ast.FunctionDef, ast.AsyncFunctionDef)):
                body = node.body
                if body and isinstance(body[0], ast.Expr) and isinstance(body[0].value, ast.Constant):
                    docstrings.add(id(body[0].value))
        out = []
        for node in ast.walk(tree):
            if isinstance(node, ast.Import):
                out += [a.name + '.py' for a in node.names]
            elif isinstance(node, ast.ImportFrom) and node.module:
                out.append(node.module + '.py')
            elif (isinstance(node, ast.Constant) and isinstance(node.value, str)
                  and id(node) not in docstrings):
                out.append(node.value)
        return '\n'.join(out)
    text = re.sub(r'(?s)<#.*?#>', '', text)          # PowerShell block comments
    return '\n'.join(line for line in text.splitlines()
                     if not line.lstrip().startswith(('#', '--', '//')))


# Names in code that do not make the file used on every platform, so that
# the other platforms' paths-ignore lists may have them: (file, the file it
# names) -> why
ONLY_NAMED = {
    ('run_livecode_check.py', 'ide-compile-check.ps1'):
        'only named in the header of the baseline it writes',
    ('run_engine_tests.py', 'win_crashtrace.py'):
        'run on Windows only (family == "windows")',
    ('windows_exchange_check.py', 'grab_menu_check.py'):
        'the screen of a run with Wine, on Linux',
    # (a build runs the publisher only as --public-of, which reads
    # public_repos.py alone: test_a_build_asks_the_publisher_only_for_a_name
    # here, test_public_of_needs_none_of_the_nightly_s_scripts in
    # test_publish_public.py)
    ('publish_public.py', 'nightly.py'):
        'imported only where a release is published, which no build does',
}


def without_comments(workflow_text):
    return '\n'.join(line for line in workflow_text.splitlines() if not line.lstrip().startswith('#'))


def without_paths_ignore(workflow_text):
    """The workflow without its paths-ignore lists, which name files
    without using them."""
    return re.sub(r'(?m)^( *)paths-ignore:.*\n(?:\1 .*\n|\s*\n)*', '', workflow_text)


def called_workflows(workflow_text):
    """The workflows of the repository that the workflow calls, and those
    that they call, to the end (file names in .github/workflows)."""
    found = []
    todo = [workflow_text]
    while todo:
        text = without_comments(todo.pop())
        for name in re.findall(r'(?m)^\s*uses:\s*[\'"]?\./\.github/workflows/([\w.-]+)[\'"]?\s*$', text):
            if name not in found:
                found.append(name)
                todo.append(read(os.path.join(WORKFLOWS, name)))
    return found


def used_ci_files(workflow_text):
    """The files of tools/ci that the workflow's steps and the workflows it
    calls name, and what those use in turn, to the end."""
    names = ci_files()
    used = set()
    for text in [workflow_text] + [read(os.path.join(WORKFLOWS, w)) for w in called_workflows(workflow_text)]:
        used |= named(without_comments(without_paths_ignore(text)), names)
    todo = list(used)
    while todo:
        name = todo.pop()
        more = set(n for n in named(code_of(name), names) if (name, n) not in ONLY_NAMED) - used
        used |= more
        todo += more
    return used


def paths_ignore(workflow):
    """(the push trigger's list or None without one, the pull request's)."""
    with open(os.path.join(WORKFLOWS, workflow), encoding='utf-8') as f:
        on = yaml.safe_load(f)[True]   # PyYAML reads the key "on" as True
    push = on['push']['paths-ignore'] if 'push' in on else None
    return push, on['pull_request']['paths-ignore']


class BuildPathsTest(unittest.TestCase):
    def test_push_and_pull_request_share_the_list(self):
        for wf in BUILDS:
            push, pr = paths_ignore(wf)
            if wf in NIGHTLY:
                # no push at all: main's builds are started by hand
                self.assertIsNone(push, wf)
                self.assertTrue(pr, wf)
            else:
                self.assertEqual(push, pr, wf)

    def test_every_entry_matches_a_file(self):
        files = repo_files()
        for wf in BUILDS:
            for pattern in paths_ignore(wf)[1]:
                rx = glob_regex(pattern)
                self.assertTrue(any(rx.match(f) for f in files),
                                '%s: the paths-ignore entry %r matches no file' % (wf, pattern))

    def test_a_build_does_not_ignore_what_it_uses(self):
        for wf in BUILDS:
            patterns = paths_ignore(wf)[1]
            self.assertFalse(ignored(patterns, '.github/workflows/' + wf), '%s ignores itself' % wf)
            for called in called_workflows(read(os.path.join(WORKFLOWS, wf))):
                hits = ignored(patterns, '.github/workflows/' + called)
                self.assertFalse(hits, '%s calls %s but its paths-ignore has %s' % (wf, called, hits))
            for name in sorted(used_ci_files(read(os.path.join(WORKFLOWS, wf)))):
                hits = ignored(patterns, 'tools/ci/' + name)
                self.assertFalse(hits, '%s uses tools/ci/%s but its paths-ignore has %s' % (wf, name, hits))

    def test_a_build_asks_the_publisher_only_for_a_name(self):
        # The Web Stack Player step of build-linux.yml (#819). Anything
        # more would run nightly.py, which ONLY_NAMED leaves out
        runs = []
        for wf in BUILDS:
            text = without_comments(without_paths_ignore(read(os.path.join(WORKFLOWS, wf))))
            for args in re.findall(r'python3?\s+\S*publish_public\.py\b([^\n;|&)]*)', text):
                runs.append(wf)
                self.assertIn('--public-of', args.split(), '%s runs publish_public.py%s' % (wf, args))
        self.assertIn('build-linux.yml', runs)

    def test_every_exception_is_still_named(self):
        # An exception for a name the file no longer has would let a
        # later use of that file through it go unseen
        names = ci_files()
        for (name, other), why in ONLY_NAMED.items():
            self.assertIn(name, names, 'ONLY_NAMED: tools/ci/%s is gone' % name)
            self.assertIn(other, named(code_of(name), names),
                          'ONLY_NAMED: tools/ci/%s no longer names %s' % (name, other))
            self.assertTrue(why.strip(), (name, other))

    def test_every_build_generates_the_docs(self):
        # (which packaging needs, and which makes the docs scripts used
        # files of every build)
        for wf in BUILDS:
            self.assertIn('docs.yml', called_workflows(read(os.path.join(WORKFLOWS, wf))), wf)
            used = used_ci_files(read(os.path.join(WORKFLOWS, wf)))
            self.assertIn('build_docs.sh', used, wf)
            self.assertIn('extension_docs.livecodescript', used, wf)

    def test_concurrency(self):
        # A newer push replaces an older run of the same branch or pull
        # request, but never main's build (2026-11-16: the preview
        # installers and the release come from it, and a merge used to
        # cancel it half way) and never a tag's; and a build that
        # release.yml calls has a group of its own (the caller's run id),
        # which no push can cancel
        for wf in BUILDS:
            with open(os.path.join(WORKFLOWS, wf), encoding='utf-8') as f:
                concurrency = yaml.safe_load(f)['concurrency']
            self.assertEqual(concurrency['cancel-in-progress'],
                             "${{ github.ref != 'refs/heads/main' && "
                             "!startsWith(github.ref, 'refs/tags/') }}", wf)
            self.assertIn("inputs.release && format('release-{0}', github.run_id)",
                          concurrency['group'], wf)

    def test_the_glob(self):
        self.assertTrue(glob_regex('*.md').match('README.md'))
        self.assertFalse(glob_regex('*.md').match('docs/guide.md'))
        self.assertTrue(glob_regex('tools/ci/tests/**').match('tools/ci/tests/a/b.py'))
        self.assertTrue(glob_regex('tools/ci/*.ps1').match('tools/ci/smoke-test.ps1'))
        self.assertFalse(glob_regex('tools/ci/*.ps1').match('tools/ci/x/smoke-test.ps1'))


if __name__ == '__main__':
    unittest.main()
