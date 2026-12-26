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

The two Linux builds may only differ where GTK does, and the GTK 3 one can
take the other's place only when both have given the same results in the same
checks. So a check of build-linux.yml's job "build", or of the parts "system"
and "ide" of its package checks, is in linux-gtk3.yml under the same name with
the same commands, the same condition and the same time limit, or it is named
here: in NOT_HERE with the reason why the GTK 3 build does without it, or in
CHANGED with what is different about it and why.

When this fails after a change to build-linux.yml, make the same change to
linux-gtk3.yml (the files and folders of its build have "-gtk3" in their
names), or add the step to one of the two lists.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import unittest

import yaml

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
WORKFLOWS = os.path.join(REPO, '.github', 'workflows')
GTK2, GTK3 = 'build-linux.yml', 'linux-gtk3.yml'

CACHE = 'the cache holds the packages that the GTK 2 build needs'
RELEASE = 'nothing of this build is released'
APPIMAGE = 'there is no AppImage of this build'
SERVER = 'the server engine has no GTK: the two builds make the same program'

# Steps of build-linux.yml that linux-gtk3.yml has not, and why
NOT_HERE = {
    'build': {
        'Compute the build tools cache key': CACHE,
        "Restore the build tools' packages": CACHE,
        "Save the build tools' packages to the cache": CACHE,
        'Read the product version': RELEASE + ', so there is no tag to hold to the version ("Number the build")',
        'Save prebuilt libraries to the cache': 'one workflow writes that cache',
        'Diagnose a crash during the build': 'the tools of the build that could crash are the same in both',
        'Package the bin folder and the debug symbols': 'the checks need no debug symbols ("Package the bin folder")',
        'Upload the debug symbols': 'the checks need no debug symbols',
        'IDE stack patch check': 'it is about the stacks in the repository, not about the engine that reads them',
        'Binary stack scripts': 'it is about the stacks in the repository, not about the engine that reads them',
        'Engine tests, the newest release and this build':
            'the GTK 2 build of the same commit is compared so, and "Engine tests" holds both to the same results',
        'Memory check (valgrind)': 'its tests open no display, so no GTK is loaded: it would check the same code twice',
        'Check what the runtimes asset takes from this build': RELEASE,
        'Record the finished build': 'the checks of a build that failed end at their download',
    },
    'package': {
        'Smoke test (Core package, headless)': 'there is no Core package of this build',
        'AppImage check (headless)': APPIMAGE,
        'IDE start check (AppImage)': APPIMAGE,
        'Install Apache and Valgrind for the server check': SERVER,
        'Server check': SERVER,
        'Beyond Remote kit': 'nothing in it is built',
        'Upload the Beyond Remote kit': 'nothing in it is built',
        'Release inventory': RELEASE,
        'Upload the release inventory': RELEASE,
    },
}

WEBKIT = ('python3 tools/ci/webkit_browser_check.py --sanitize --helper "$OXT_ROOT/libbrowser-webkitprocess" \\\n'
          '  --log "$RUNNER_TEMP/logs/webkit-browser-check.log"\n')
TITLE = ('--title "Linux $ARCH"', '--title "Linux $ARCH, GTK 3"')

# Steps of both that are not the same: the texts of build-linux.yml's that are
# another in linux-gtk3.yml, as (there, here), and why
CHANGED = {
    'build': {
        'Install build tools and headers': (
            [('${{ steps.apt-cache.outputs.cache-hit }}', 'false')], CACHE),
        'Upload the bin folder': (
            [('retention-days: 30', 'retention-days: 3')], 'it is for the checks of the same run'),
        'Upload build logs': (
            [('memcheck.log\n', '')], 'it has no memory check'),
    },
    'package': {
        'Browser check (WebKitGTK)': (
            [(WEBKIT, '')], 'webkit_browser_check.py runs the helper in a GTK 2 program of its own, and no engine'),
        'Drawing diff with the newest release': (
            [('drawing_diff.py check --old', 'drawing_diff.py check --other-theme --old'),
             ("contains(matrix.checks, ' system ')", "contains(matrix.checks, ' ide ')")],
            "the release draws its controls with GTK 2's theme, this build with GTK 3's; and the release needs GTK 2 "
            'to start, which the part "system" does without'),
        'IDE screenshots, review page': ([TITLE], 'the page says which build it shows'),
        'IDE screenshots, link in the summary': ([TITLE], 'the page says which build it shows'),
    },
}

# What linux-gtk3.yml does in its own way: getting the build, and making of it
# what the checks run on
OWN = {
    'build': ('Number the build', 'Tests of what the GTK 3 build is made of', 'Package the bin folder'),
    'checks': ('Download the build', 'Download the documentation', 'Download the web runtime',
               'Restore cached xTalk extension files', 'Package',
               "Install the package's libraries and the checks' tools", 'Menu marks, Yaru', 'Upload the package'),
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
    text = text.replace('-gtk3', '')
    return re.sub(r"matrix\.part == '(\w+)'", r"contains(matrix.checks, ' \1 ')", text)


def a_check(step):
    """Whether a step of build-linux.yml's package checks is one of the parts
    that the GTK 3 build has too."""
    condition = str(step.get('if', ''))
    return "' system '" in condition or "' ide '" in condition


class SameChecks(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.maxDiff = None
        gtk2, gtk3 = load(GTK2)[0]['jobs'], load(GTK3)[0]['jobs']
        cls.gtk2 = {'build': steps(gtk2['build']), 'package': steps(gtk2['package'])}
        cls.gtk3 = {'build': steps(gtk3['build']), 'package': steps(gtk3['checks'])}
        cls.own = {'build': OWN['build'], 'package': OWN['checks']}

    def test_no_check_is_missing(self):
        for job in ('build', 'package'):
            wanted = [n for n, s in self.gtk2[job].items() if job == 'build' or a_check(s)]
            self.assertGreater(len(wanted), 30)
            missing = [n for n in wanted if n not in self.gtk3[job] and n not in NOT_HERE[job]]
            self.assertEqual(missing, [], 'in %s, and not in %s: add them there too, or to NOT_HERE' % (GTK2, GTK3))

    def test_each_is_the_same_check(self):
        compared = 0
        for job in ('build', 'package'):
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
        self.assertGreater(compared, 60)

    def test_the_lists_name_what_there_is(self):
        for job in ('build', 'package'):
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
        for job in ('build', 'package'):
            for name, step in self.gtk3[job].items():
                text = text_of(step)
                self.assertNotRegex(text, r'\b(?:build|config)-linux-%s(?!-gtk3)' % arch, name)
                self.assertNotRegex(text, r'\blinux-%s-bin\b' % arch, name)
                found += len(re.findall(r'linux-%s-gtk3' % arch, text))
        self.assertGreater(found, 20)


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

    def test_the_package_is_made_as_the_gtk_2_builds_is(self):
        # By package.py and package_dist.py. A tar of the program folder has
        # no hard links and no linux/hard-links.txt, and the check of the
        # launcher and the install scripts looks for both
        ours = steps(self.data['jobs']['checks'])['Package']['run']
        theirs = steps(self.gtk2['jobs']['make-package'])['Package']['run']
        for tool in ('tools/oxt/package.py', 'tools/oxt/package_dist.py'):
            for script in (theirs, ours):
                self.assertIn('python3 %s ' % tool, script)
        self.assertNotRegex(ours, r'\btar -c')

    def test_the_system_part_installs_nothing_of_gtk_2(self):
        step = steps(self.data['jobs']['checks'])["Install the package's libraries and the checks' tools"]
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
        with_release = {name: step for name, step in steps(self.data['jobs']['checks']).items()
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
                    names.append(step['with']['name'])
        self.assertGreater(len(names), 8)
        self.assertEqual([n for n in names if 'gtk3' not in n], [])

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

    def test_nothing_waits_for_it(self):
        # Neither the nightly nor a release takes or awaits it
        for name in ('release.yml', 'nightly.yml', 'tag-release.yml'):
            text = read(name)
            self.assertFalse(GTK3 in text or self.data['name'] in text, name)


if __name__ == '__main__':
    unittest.main()
