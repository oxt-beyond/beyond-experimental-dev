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

"""The GTK 3 build is checked as the GTK 2 one is: .github/workflows/
linux-gtk3.yml beside build-linux.yml.

The two Linux builds may only differ where GTK does, a release has the
packages of both, and the GTK 3 one can take the other's place only when both
have given the same results in the same checks. So what build-linux.yml does to
build, package and check (but for the parts "web" and "learn" of its package
checks, which are not about the Linux engine's windows) is in linux-gtk3.yml in
the job of the same name, as a step of the same name with the same commands,
the same condition and the same time limit, or it is named here: in NOT_HERE
with the reason why the GTK 3 build does without it, or in CHANGED with what is
different about it and why.

When this fails after a change to build-linux.yml, make the same change to
linux-gtk3.yml (the files and folders of its build have "-gtk3" in their
names), or add the step to one of the two lists.

  python3 -m unittest discover -s tools/ci/tests
"""

import fnmatch
import os
import re
import unittest

import yaml

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
WORKFLOWS = os.path.join(REPO, '.github', 'workflows')
GTK2, GTK3 = 'build-linux.yml', 'linux-gtk3.yml'
JOBS = ('build', 'make-package', 'package', 'package-done')

CACHE = 'the cache holds the packages that the GTK 2 build needs'
WRITES = 'one workflow writes that cache'
LIBRARIES = 'the libraries are those that the package itself lists ("Install the package\'s libraries and the checks\' tools")'
TOOLS = 'making the package needs none of these but for three ("Install what the AppImage is made with")'
SERVER = 'the server engine has no GTK: the two builds make the same program'
ANALYZER = 'the analyzer reads the GTK 2 build: nearly all of its files are the same ones'
PLAYER = 'the Stack Player is a web page: the GTK 2 build makes the one of every platform'

# Steps of build-linux.yml that linux-gtk3.yml has not, and why
NOT_HERE = {
    'build': {
        'Compute the build tools cache key': CACHE,
        "Restore the build tools' packages": CACHE,
        "Save the build tools' packages to the cache": CACHE,
        'Save prebuilt libraries to the cache': WRITES,
        'Diagnose a crash during the build': 'the tools of the build that could crash are the same in both',
        'Tests of what the GTK 2 build is made of': 'the GTK 3 build runs the same tests in a step of its own (OWN)',
        'IDE stack patch check': 'it is about the stacks in the repository, not about the engine that reads them',
        'IDE stack patch tool check': 'it is about the tool that patches the stacks, not about the engine that runs it',
        'Binary stack scripts': 'it is about the stacks in the repository, not about the engine that reads them',
        'Engine tests, the newest release and this build':
            'the GTK 2 build of the same commit is compared so, and "Engine tests" holds both to the same results',
        'Memory check (valgrind)': 'its tests open no display, so no GTK is loaded: it would check the same code twice',
        'Check what the runtimes asset takes from this build': "it takes the GTK 2 build's engine",
        'Write down what they need, for the codebase map': 'the map has the engine of the GTK 2 build',
        'Upload what they need': 'the map has the engine of the GTK 2 build',
        'Pack what the static analyzer needs': ANALYZER,
        'Upload what the static analyzer needs': ANALYZER,
    },
    'make-package': {
        'Compute the runtime libraries cache key': TOOLS,
        "Restore the runtime libraries' packages": TOOLS,
        'Install the runtime libraries and desktop tools': TOOLS,
        "Save the runtime libraries' packages to the cache": TOOLS,
        'Server zip': SERVER,
        'Look for fetched files to cache': WRITES,
        'Save external assets to the cache': WRITES,
        'Save xTalk extension files to the cache': WRITES,
    },
    'package': {
        'Compute the runtime libraries cache key': LIBRARIES,
        "Restore the runtime libraries' packages": LIBRARIES,
        'Install the runtime libraries and desktop tools': LIBRARIES,
        'The server zip': SERVER,
        'Install Apache and Valgrind for the server check': SERVER,
        'Server check': SERVER,
        'Browser calls check': 'whom Chromium asks for something has nothing to do with GTK',
        'Beyond Remote kit': 'nothing in it is built',
        'Upload the Beyond Remote kit': 'nothing in it is built',
        "Repeat the Stack Player's failed checks": PLAYER,
        'Upload Beyond Checkup': 'the stack is the same whichever engine makes it',
    },
    'package-done': {
        'Add the Stack Player': PLAYER,
    },
}

WEBKIT = ('python3 tools/ci/webkit_browser_check.py --sanitize --helper "$OXT_ROOT/libbrowser-webkitprocess" \\\n'
          '  --log "$RUNNER_TEMP/logs/webkit-browser-check.log"\n')
TITLE = ('--title "Linux $ARCH"', '--title "Linux $ARCH, GTK 3"')
KEPT = [('retention-days: 30', 'retention-days: 3')], 'it is for the jobs of the same run'
CORE = 'echo "package=dist/$(basename "$stage")-linux-$ARCH-core.tar.xz" >> "$GITHUB_OUTPUT"\n'

# Steps of both that are not the same: the texts of build-linux.yml's that are
# another in linux-gtk3.yml, as (there, here), and why
CHANGED = {
    'build': {
        'Install build tools and headers': (
            [('${{ steps.apt-cache.outputs.cache-hit }}', 'false')], CACHE),
        'Upload the bin folder': KEPT,
        'Upload the debug symbols': KEPT,
        'Upload build logs': (
            [('memcheck.log\n', '')], 'it has no memory check'),
    },
    'make-package': {
        'Core package': ([(CORE, '')], 'package_dist.py has said the name, which "-gtk3" is in the middle of'),
    },
    'package': {
        'Browser check (WebKitGTK)': (
            [(WEBKIT, '')], 'webkit_browser_check.py runs the helper in a GTK 2 program of its own, and no engine'),
        'Drawing diff with the newest release': (
            [('drawing_diff.py check --old', 'drawing_diff.py check --other-theme --old'),
             ("' system '", "' ide '")],
            "the release draws its controls with GTK 2's theme, this build with GTK 3's; and the release needs GTK 2 "
            'to start, which the part "system" does without'),
        'Theme check with the newest release': (
            [('/drawing-base"', '/gtk3-base"'), ('(see the drawing diff)', '(see the step before)'), ("' system '", "' ide '"),
             ('--changed tools/ci/theme-changed-linux.txt',
              '--changed tools/ci/theme-changed-linux.txt --changed tools/ci/theme-changed-linux.txt')],
            'its release is the newest one that has a GTK 3 build, it has a list of its own beside that of both, and '
            'the part "ide" has more themes'),
        'Install GNOME for its check': (
            # (as_gtk2 takes the "-gtk3" off)
            [(' ibus-gtk ', ' ibus ')], "the engine's part of IBus is that of its GTK, and the other one brings GTK 2"),
        'IDE screenshots, review page': ([TITLE], 'the page says which build it shows'),
        'IDE screenshots, link in the summary': ([TITLE], 'the page says which build it shows'),
    },
    'package-done': {},
}

# What linux-gtk3.yml does in its own way
OWN = {
    'build': ('Tests of what the GTK 3 build is made of',),
    'make-package': ('Install what the AppImage is made with',),
    'package': ("Install the package's libraries and the checks' tools", 'Menu marks, Yaru', 'The newest release with GTK 3'),
    'package-done': (),
}


def read(name):
    with open(os.path.join(WORKFLOWS, name), encoding='utf-8') as f:
        return f.read()


def load(name):
    data = yaml.safe_load(read(name))
    # PyYAML reads the key `on` as True
    return data, data.get('on', data.get(True))


def steps(job):
    found = {}
    for step in job['steps']:
        assert step['name'] not in found, step['name']
        found[step['name']] = step
    return found


def text_of(step):
    """What a step does, as text: a line for each of its keys but the name,
    and the lines of its script."""
    lines = []
    for key, value in step.items():
        if isinstance(value, dict):
            lines += ['%s.%s: %s' % (key, k, v) for k, v in value.items()]
        elif key not in ('name', 'run'):
            lines.append('%s: %s' % (key, value))
    return '\n'.join(sorted(lines) + [step.get('run', '')])


def as_gtk2(text):
    """A text of linux-gtk3.yml as build-linux.yml has it."""
    # (Fcitx has a package for each GTK, and the names of both say which)
    text = text.replace('fcitx5-frontend-gtk3', 'fcitx5-frontend-gtk2').replace('-gtk3', '')
    return re.sub(r"matrix\.part == '(\w+)'", r"contains(matrix.checks, ' \1 ')", text)


def other_part(step):
    """Whether a step of build-linux.yml's package checks is only of the parts
    that the GTK 3 build has not."""
    parts = re.findall(r"contains\(matrix\.checks, ' (\w+) '\)", str(step.get('if', '')))
    return bool(parts) and not set(parts) & {'system', 'ide'}


class SameChecks(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.maxDiff = None
        cls.jobs2, cls.jobs3 = load(GTK2)[0]['jobs'], load(GTK3)[0]['jobs']
        cls.gtk2 = {job: steps(cls.jobs2[job]) for job in JOBS}
        cls.gtk3 = {job: steps(cls.jobs3[job]) for job in JOBS}
        cls.own = OWN

    def test_no_check_is_missing(self):
        for job in JOBS:
            wanted = [n for n, s in self.gtk2[job].items() if not other_part(s)]
            self.assertGreater(len(wanted), 5)
            missing = [n for n in wanted if n not in self.gtk3[job] and n not in NOT_HERE[job]]
            self.assertEqual(missing, [], 'in %s, and not in %s: add them there too, or to NOT_HERE' % (GTK2, GTK3))

    def test_the_jobs_are_the_same(self):
        # What each waits for and when it runs, and what it says when it ends:
        # so nothing of a build whose checks did not pass is the package that
        # a release takes, and one architecture's does not wait for the other's
        for job in JOBS:
            ours, theirs = self.jobs3[job], self.jobs2[job]
            for key in ('needs', 'if', 'outputs', 'container'):
                self.assertEqual(ours.get(key), theirs.get(key), '%s of %s' % (key, job))
            self.assertEqual(as_gtk2(ours['name']), theirs['name'])
        archs = {str(self.jobs3[job]['strategy']['matrix']['arch']) for job in JOBS}
        self.assertEqual(archs, {'${{ fromJSON(github.event_name == \'pull_request\' && \'["x86_64"]\' || '
                                 '\'["x86_64", "arm64"]\') }}'})
        # every part that is run is asked for
        self.assertEqual(self.jobs3['package-done']['strategy']['matrix']['parts'],
                         [' '.join(self.jobs3['package']['strategy']['matrix']['part'])])
        # and called by release.yml as the other is
        ours, theirs = (load(name)[1]['workflow_call']['inputs'] for name in (GTK3, GTK2))
        self.assertEqual({k: (v['type'], v['default']) for k, v in ours.items()},
                         {k: (v['type'], v['default']) for k, v in theirs.items()})
        self.assertEqual(load(GTK3)[1]['workflow_dispatch'], load(GTK2)[1]['workflow_dispatch'])

    def test_each_is_the_same_check(self):
        compared = 0
        for job in JOBS:
            for name, step in self.gtk3[job].items():
                if name in self.own[job]:
                    continue
                with self.subTest(job=job, step=name):
                    self.assertIn(name, self.gtk2[job], 'a step that %s has not: a new name there?' % GTK2)
                    expected = text_of(self.gtk2[job][name])
                    for there, here in CHANGED[job].get(name, ([], ''))[0]:
                        self.assertIn(there, expected, 'CHANGED is out of date')
                        expected = expected.replace(there, here)
                    self.assertEqual(as_gtk2(text_of(step)), expected)
                    compared += 1
        self.assertGreater(compared, 90)

    def test_the_lists_name_what_there_is(self):
        for job in JOBS:
            for name in NOT_HERE[job]:
                self.assertIn(name, self.gtk2[job])
                self.assertNotIn(name, self.gtk3[job], 'it is there: take it out of NOT_HERE')
            for name in CHANGED[job]:
                self.assertIn(name, self.gtk2[job])
                self.assertIn(name, self.gtk3[job])
            for name in self.own[job]:
                self.assertIn(name, self.gtk3[job])

    def test_nothing_runs_on_the_gtk_2_builds_files(self):
        # (as_gtk2 leaves a name without -gtk3 as it is, so the comparison
        # above does not see one)
        arch = r'(?:"\$ARCH"|\$ARCH\b(?!")|\$\{\{ *matrix\.arch *\}\})'
        found = 0
        for job in JOBS:
            for name, step in self.gtk3[job].items():
                text = text_of(step)
                self.assertNotRegex(text, r'\b(?:build|config)-linux-%s(?!-gtk3)' % arch, name)
                self.assertNotRegex(text, r'\blinux-%s-(?:bin|symbols|unchecked)\b' % arch, name)
                self.assertNotRegex(text, r'\*-linux-%s(?!-gtk3)' % arch, name)
                found += len(re.findall(r'linux-%s-gtk3' % arch, text))
        self.assertGreater(found, 30)


class TheWorkflow(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.data, cls.on = load(GTK3)
        cls.gtk2 = load(GTK2)[0]

    def test_it_builds_as_the_gtk_2_build_does(self):
        # In the same container, with the same packages but for GTK's headers.
        # GTK 2's are not there, so nothing can be compiled for it by mistake
        ours, theirs = self.data['jobs']['build'], self.gtk2['jobs']['build']
        self.assertEqual(ours['container'], theirs['container'])
        self.assertIn('libgtk2.0-dev', theirs['env']['BUILD_PKGS'].split())
        self.assertEqual(ours['env'], dict(theirs['env'], BUILD_PKGS=theirs['env']['BUILD_PKGS'].replace(
            'libgtk2.0-dev', 'libgtk-3-dev')))

    def test_the_system_part_installs_nothing_of_gtk_2(self):
        step = steps(self.data['jobs']['package'])["Install the package's libraries and the checks' tools"]
        script = '\n'.join(x for x in step['run'].split('\n') if 'GTK 2 on this machine' not in x)
        self.assertNotRegex(script, r'gtk2|gtk-?2|gnome-themes-extra')
        # the libraries are those of the package's own list
        self.assertIn('done < "$OXT_ROOT/linux/libraries.txt"', script)
        # themes bring GTK 2's engines with them
        themes = script.index('mate-themes')
        self.assertEqual(script[:themes].rstrip(' (+=').split('\n')[-2].strip(), 'if [ "$PART" = ide ]; then')

    def test_the_release_runs_where_gtk_2_is(self):
        # Without GTK 2 the released engine only says that it is missing, and
        # a step that compares with it waits until its time is over
        with_release = {name: step for name, step in steps(self.data['jobs']['package']).items()
                        if 'gh release download' in step.get('run', '')}
        self.assertIn('Drawing diff with the newest release', with_release)
        for name, step in with_release.items():
            self.assertIn("matrix.part == 'ide'", step['if'], name)

    def test_its_artifacts_have_names_of_their_own(self):
        # asan.yml, fuzz.yml and pi-os-check.yml take the newest artifact of
        # main's runs that has the GTK 2 build's name
        names = [job['with']['artifact'] for job in self.data['jobs'].values() if 'artifact' in job.get('with', {})]
        self.assertEqual(len(names), 2)
        for job in self.data['jobs'].values():
            for step in job.get('steps', []):
                if '/upload-artifact@' in str(step.get('uses', '')) or '/download-artifact@' in str(step.get('uses', '')):
                    names.append(step['with'].get('name') or step['with']['pattern'])
        self.assertGreater(len(names), 15)
        self.assertEqual([n for n in names if 'gtk3' not in n], [])

    def test_a_release_can_build_both_in_one_run(self):
        # release.yml calls both workflows, and a run has each artifact's name
        # once. What one of them downloads by a pattern must not be the
        # other's: a check of the one would pass for the other
        def artifacts(data):
            up, patterns = set(), set()
            for job in data['jobs'].values():
                if 'artifact' in job.get('with', {}):
                    up.add(job['with']['artifact'])
                for step in job.get('steps', []):
                    if '/upload-artifact@' in str(step.get('uses', '')):
                        up.add(step['with']['name'])
                    if 'pattern' in step.get('with', {}):
                        patterns.add(step['with']['pattern'])
            filled = lambda text: re.sub(r'\$\{\{ *matrix\.part *\}\}', 'system',
                                         re.sub(r'\$\{\{ *matrix\.arch *\}\}', 'x86_64', text))
            return {filled(n) for n in up}, {filled(p) for p in patterns}
        ours, our_patterns = artifacts(self.data)
        theirs, their_patterns = artifacts(self.gtk2)
        self.assertEqual(ours & theirs, set())
        self.assertIn('OXT-Beyond-linux-x86_64-gtk3', ours)
        self.assertIn('OXT-Beyond-linux-x86_64', theirs)
        for patterns, names, others in ((our_patterns, ours, theirs), (their_patterns, theirs, ours)):
            self.assertEqual(len(patterns), 1)
            for pattern in patterns:
                self.assertTrue(fnmatch.filter(names, pattern))
                self.assertEqual(fnmatch.filter(others, pattern), [])

    def test_a_pull_request_that_touches_the_difference_runs_it(self):
        # Every file of the engine that knows which build it is in, and what
        # makes the difference between the two projects; but not the lists of
        # all the engine's files, which most changes to it touch for files of
        # both builds alike (the night's run sees those)
        lists = ['engine/engine-sources.gypi', 'engine/engine.gyp', 'engine/kernel.gyp']
        patterns = [re.compile('^' + re.escape(p).replace(r'\*', '[^/]*') + '$')
                    for p in self.on['pull_request']['paths']]
        files = []
        for top in ('engine', 'util'):
            for root, dirs, names in os.walk(os.path.join(REPO, top)):
                dirs[:] = [d for d in dirs if d not in ('_build', '_cache')]
                files += [os.path.relpath(os.path.join(root, n), REPO).replace(os.sep, '/') for n in names]
        files += [n for n in os.listdir(REPO) if n.endswith('.gypi')]
        knowing = []
        for name in files:
            if name.endswith(('.cpp', '.h', '.mm', '.c', '.gyp', '.gypi', '.pl', '.stubs')):
                with open(os.path.join(REPO, name), encoding='utf-8', errors='replace') as f:
                    text = f.read()
                if re.search(r'_LINUX_GTK3|linux_gtk\b|--overlay', text):
                    knowing.append(name)
        self.assertIn('engine/src/lnxgtktheme.cpp', knowing)
        self.assertIn('engine/linux-gtk.gypi', knowing)
        unseen = [n for n in knowing if not any(p.match(n) for p in patterns)]
        self.assertEqual(sorted(unseen), lists, 'the paths of %s do not have them' % GTK3)
        # and no pattern is left over from a file that is gone
        existing = files + ['tools/ci/' + n for n in os.listdir(os.path.join(REPO, 'tools', 'ci'))]
        existing += ['tools/ci/tests/' + n for n in os.listdir(os.path.dirname(os.path.abspath(__file__)))]
        existing += ['.github/workflows/' + n for n in os.listdir(WORKFLOWS)]
        for pattern, text in zip(patterns, self.on['pull_request']['paths']):
            self.assertTrue(any(pattern.match(n) for n in existing), text)

    def test_the_builds_that_ship_do_not_run_for_it(self):
        for name in ('build-linux.yml', 'build-windows.yml', 'build-macos.yml'):
            self.assertIn('.github/workflows/' + GTK3, load(name)[1]['pull_request']['paths-ignore'], name)

    def test_a_push_starts_none_of_it(self):
        # The nightly's cutoff starts it on main, and so does "Tag a release"
        # when the commit has none; release.yml calls it when main's is not
        # there (test_nightly.py, test_release_assets.py)
        self.assertEqual(set(self.on), {'workflow_dispatch', 'workflow_call', 'pull_request'})
        for name in ('release.yml', 'tag-release.yml'):
            self.assertIn(GTK3, read(name), name)
        self.assertIn('"%s"' % self.data['name'], read('nightly.yml'))


if __name__ == '__main__':
    unittest.main()
