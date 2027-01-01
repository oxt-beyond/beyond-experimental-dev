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

"""tools/ci/release_assets.py and tools/ci/release_notes.py, the checks
release.yml makes on the packages before it publishes them (whether it built
them or took them from main's builds), on made-up artifacts.

  python3 -m unittest discover -s tools/ci/tests
"""

import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

import yaml

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))

import nightly  # noqa: E402  (PLATFORMS: the builds and the artifacts of each)
import release_assets  # noqa: E402
import release_notes  # noqa: E402

VERSION = '1.2.3-rc.4'
WORKFLOWS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '.github', 'workflows')


def quiet(*args):
    pass


class ReleaseAssetsTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.mkdtemp()
        self.artifacts = os.path.join(self.tmp, 'artifacts')
        self.out = os.path.join(self.tmp, 'release')
        for artifact, _, names in release_assets.expected(VERSION):
            folder = os.path.join(self.artifacts, artifact)
            os.makedirs(folder)
            for name in names:
                self.write(artifact, name, name.encode() * 3)
            self.write_sums(artifact)

    def tearDown(self):
        shutil.rmtree(self.tmp)

    def write(self, artifact, name, data):
        with open(os.path.join(self.artifacts, artifact, name), 'wb') as f:
            f.write(data)

    def write_sums(self, artifact):
        folder = os.path.join(self.artifacts, artifact)
        lines = []
        for name in sorted(os.listdir(folder)):
            if name != release_assets.SUMS:
                with open(os.path.join(folder, name), 'rb') as f:
                    lines.append('%s  %s\n' % (hashlib.sha256(f.read()).hexdigest(), name))
        with open(os.path.join(folder, release_assets.SUMS), 'w') as f:
            f.writelines(lines)

    def assemble(self):
        return release_assets.assemble(VERSION, self.artifacts, self.out, log=quiet)

    def test_assembles_every_file_with_one_sums_file(self):
        problems, lines = self.assemble()
        self.assertEqual(list(problems), [])
        self.assertEqual(sorted(os.listdir(self.out)), sorted(release_assets.release_files(VERSION)))
        self.assertEqual(len(lines), len(release_assets.release_files(VERSION)) - 1)
        self.assertEqual(lines, sorted(lines, key=lambda line: line.split('  ', 1)[1]))

    def test_a_missing_file_fails(self):
        name = 'OXT-Beyond-%s-xtalk-sources.zip' % VERSION
        os.remove(os.path.join(self.artifacts, 'OXT-Beyond-win-x86_64', name))
        self.write_sums('OXT-Beyond-win-x86_64')
        problems, _ = self.assemble()
        self.assertTrue(any('%s is missing' % name in p for p in problems), problems)
        self.assertFalse(os.path.exists(self.out))

    def test_an_extra_file_fails(self):
        self.write('OXT-Beyond-linux-arm64', 'stray.txt', b'x')
        self.write_sums('OXT-Beyond-linux-arm64')
        problems, _ = self.assemble()
        self.assertTrue(any('stray.txt is not a file of the release' in p for p in problems), problems)

    def test_a_changed_file_fails(self):
        self.write('OXT-Beyond-mac-universal', 'OXT-Beyond-%s-mac-universal.dmg' % VERSION, b'changed')
        problems, _ = self.assemble()
        self.assertTrue(any('does not match its' in p for p in problems), problems)

    def test_a_file_made_twice_fails(self):
        name = 'OXT-Beyond-%s-xtalk-sources.zip' % VERSION
        self.write('OXT-Beyond-linux-x86_64', name, b'again')
        self.write_sums('OXT-Beyond-linux-x86_64')
        problems, _ = self.assemble()
        self.assertTrue(any(name in p for p in problems), problems)

    def test_a_missing_artifact_fails(self):
        shutil.rmtree(os.path.join(self.artifacts, 'OXT-Beyond-linux-arm64'))
        problems, _ = self.assemble()
        self.assertTrue(any('OXT-Beyond-linux-arm64: not downloaded' in p for p in problems), problems)

    def test_the_linux_download_to_take_first_has_no_gtk_in_its_name(self):
        # Only the packages for users change their names, and each file is the
        # one that it says it is (what is in it is the name the build gave it)
        root = release_assets.package_root(VERSION)
        for first in (2, 3):
            with self.subTest(first=first), mock.patch.object(release_assets, 'LINUX_GTK', first):
                self.out = os.path.join(self.tmp, 'with-gtk%d-first' % first)
                problems, lines = self.assemble()
                self.assertEqual(list(problems), [])
                self.assertEqual(sorted(os.listdir(self.out)), sorted(release_assets.release_files(VERSION)))
                changed = {}
                for line in lines:
                    digest, name = line.split('  ')
                    with open(os.path.join(self.out, name), 'rb') as f:
                        data = f.read()
                    self.assertEqual(hashlib.sha256(data).hexdigest(), digest, name)
                    built_as = data[:len(data) // 3].decode()
                    if built_as != name:
                        changed[built_as] = name
                self.assertEqual(changed, {} if first == 2 else {
                    '%s-linux-%s%s%s' % (root, arch, built, end): '%s-linux-%s%s%s' % (root, arch, called, end)
                    for arch in ('x86_64', 'arm64') for built, called in (('', '-gtk2'), ('-gtk3', ''))
                    for end in ('.tar.xz', '-core.tar.xz', '.AppImage')})

    def test_check_uploaded(self):
        problems, _ = self.assemble()
        self.assertEqual(list(problems), [])
        sums = release_assets.read_sums(os.path.join(self.out, release_assets.SUMS),
                                        release_assets.Problems(), 'here')
        sums[release_assets.SUMS] = release_assets.sha256(os.path.join(self.out, release_assets.SUMS))
        rows = ['%s\t%d\tuploaded\tsha256:%s' % (name, os.path.getsize(os.path.join(self.out, name)), digest)
                for name, digest in sums.items()]
        assets = os.path.join(self.tmp, 'assets.tsv')
        with open(assets, 'w') as f:
            f.write('\n'.join(rows) + '\n')
        self.assertEqual(list(release_assets.check_uploaded(self.out, assets, log=quiet)), [])

        # one upload short, and one asset that is not a file of the release
        with open(assets, 'w') as f:
            f.write('\n'.join(rows[1:] + ['other.zip\t1\tuploaded\t']) + '\n')
        problems = release_assets.check_uploaded(self.out, assets, log=quiet)
        self.assertTrue(any('was not uploaded' in p for p in problems), problems)
        self.assertTrue(any('other.zip' in p for p in problems), problems)


class ReleaseNotesTest(unittest.TestCase):
    def test_notes_describe_every_file(self):
        names = release_assets.release_files(VERSION)
        text = release_notes.notes(VERSION, names, commit='0' * 40)
        self.assertIn('from commit ' + '0' * 40, text)
        for name in names:
            self.assertIn(name, text)

    def test_the_update_check_shows_the_opening_lines(self):
        for version in (VERSION, '1.2.3'):
            text = release_notes.notes(version, release_assets.release_files(version))
            self.assertIsNone(release_notes.check_intro(version, text))

    def test_files_that_are_not_the_release_fail(self):
        names = release_assets.release_files(VERSION)[1:]
        with self.assertRaises(release_notes.NotesError):
            release_notes.notes(VERSION, names)

    WRITTEN = ('## What changed\n\n- `{root}-win-x86_64-setup.exe` is still the installer.\n'
               '- An array `{"a": 1}` stays as it is.\n')

    def written(self, version, text):
        folder = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, folder)
        with open(os.path.join(folder, version + '.md'), 'w', encoding='utf-8') as f:
            f.write(text)
        return folder

    def test_what_the_release_changes_goes_before_the_downloads(self):
        names = release_assets.release_files(VERSION)
        folder = self.written(VERSION, '\n' + self.WRITTEN + '\n\n')
        text = release_notes.notes(VERSION, names, whats_new_folder=folder)
        said = self.WRITTEN.replace('{root}', 'OXT-Beyond-' + VERSION)
        self.assertEqual(text.count(said), 1)
        opening, rest = text.split(said)
        self.assertEqual(release_notes.whats_new(VERSION, folder), said)
        self.assertTrue(rest.startswith('\n## Windows (x64)\n'), rest[:60])
        # the rest of the page, and what the update check shows, are as in a
        # release that has no such text
        without = release_notes.notes(VERSION, names, whats_new_folder=os.path.dirname(folder))
        self.assertEqual(opening + rest.lstrip('\n'), without)
        self.assertIsNone(release_notes.check_intro(VERSION, text))
        self.assertEqual(release_notes.updater_excerpt(text), release_notes.updater_excerpt(without))

    def test_a_release_has_only_its_own_text(self):
        folder = self.written('1.2.3-beta.4', self.WRITTEN)
        for version in ('1.2.3', '1.2.3-beta.40', '1.2.3-beta'):
            self.assertEqual(release_notes.whats_new(version, folder), '')

    def test_a_text_without_a_heading_is_refused(self):
        folder = self.written(VERSION, 'Some words.\n')
        with self.assertRaises(release_notes.NotesError):
            release_notes.notes(VERSION, release_assets.release_files(VERSION), whats_new_folder=folder)

    def test_the_texts_there_are(self):
        # GitHub takes 125,000 characters for a release's page, and says no
        # to more only once everything is built; its own list of the changes
        # needs some of them
        for name in sorted(os.listdir(release_notes.WHATS_NEW)):
            version, ext = os.path.splitext(name)
            self.assertEqual(ext, '.md', name)
            self.assertTrue(release_assets.VERSION_RE.match(version), name)
            text = release_notes.notes(version, release_assets.release_files(version), commit='0' * 40)
            self.assertLess(len(text), 90000, name)
            self.assertIsNone(release_notes.check_intro(version, text), name)
            said = release_notes.whats_new(version)
            self.assertIn(said, text)
            # a community effort: no author's name or account
            self.assertNotRegex(said, r'(?i)(^|[\s(])@\w|\bby seth\b|seth morrow', name)
            # no heading twice: a link to one of them would find the other
            headings = re.findall(r'^#+ +(.*?) *$', text, re.M)
            self.assertEqual(len(set(headings)), len(headings), name)

    # GitHub's generated list, as it came for 0.2.10 (with other authors)
    CHANGES = ("## What's Changed\n"
               '* Fields: a dark Mac keeps a colour by @some-one in https://github.com/o/r/pull/821\n'
               '* Sort by @key in lists, and by name by @dependabot[bot] in https://github.com/o/r/pull/822\n'
               '\n\n**Full Changelog**: https://github.com/o/r/compare/v1.2.2...v1.2.3\n')
    WITHOUT_AUTHORS = ("## What's Changed\n"
                       '* Fields: a dark Mac keeps a colour (https://github.com/o/r/pull/821)\n'
                       '* Sort by @key in lists, and by name (https://github.com/o/r/pull/822)\n'
                       '\n\n**Full Changelog**: https://github.com/o/r/compare/v1.2.2...v1.2.3\n')

    def test_the_list_of_changes_names_no_authors(self):
        self.assertEqual(release_notes.without_authors(self.CHANGES), self.WITHOUT_AUTHORS)
        # a list with none stays as it is, whatever its line ends
        self.assertEqual(release_notes.without_authors(self.WITHOUT_AUTHORS), self.WITHOUT_AUTHORS)
        self.assertNotIn('@some-one', release_notes.without_authors(self.CHANGES.replace('\n', '\r\n')))

    def test_the_changes_go_after_the_notes(self):
        folder = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, folder)
        changes, out = os.path.join(folder, 'changes.md'), os.path.join(folder, 'notes.md')
        with open(changes, 'w', encoding='utf-8', newline='') as f:
            f.write(self.CHANGES)
        names = release_assets.release_files(VERSION)
        base = ['--version', VERSION, '--commit', '0' * 40, '--files'] + names
        self.assertEqual(release_notes.main(base + ['--changes', changes, '--out', out]), 0)
        with open(out, encoding='utf-8', newline='') as f:
            text = f.read()
        self.assertEqual(text, release_notes.notes(VERSION, names, '0' * 40) + '\n' + self.WITHOUT_AUTHORS)
        # and what the update check shows is still the notes' opening lines
        self.assertIsNone(release_notes.check_intro(VERSION, text))

    def test_the_release_s_list_of_changes_goes_through_the_notes_script(self):
        # gh's own --generate-notes would put the authors' names back
        workflows = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '.github', 'workflows')
        for name in sorted(os.listdir(workflows)):
            with open(os.path.join(workflows, name), encoding='utf-8') as f:
                lines = [line for line in f.read().splitlines() if not line.lstrip().startswith('#')]
            self.assertNotIn('--generate-notes', '\n'.join(lines), name)
        with open(os.path.join(workflows, 'release.yml'), encoding='utf-8') as f:
            wf = f.read()
        fetched = wf.index('--jq .body > "$RUNNER_TEMP/changes.md"')
        written = wf.index('--changes "$RUNNER_TEMP/changes.md" --out "$RUNNER_TEMP/release-notes.md"')
        created = wf.index('gh release create "$TAG" --draft')
        self.assertLess(fetched, written)
        self.assertLess(written, created)
        self.assertLess(created, wf.index('--notes-file "$RUNNER_TEMP/release-notes.md"'))


    def test_the_two_linux_downloads(self):
        # Which one to take, and what will not work in the one with GTK 3: an
        # old external that uses GTK 2 itself. The opening lines, which the
        # update check shows, name the one to take
        for gtk in (2, 3):
            with self.subTest(first=gtk), mock.patch.object(release_assets, 'LINUX_GTK', gtk):
                text = release_notes.notes(VERSION, release_assets.release_files(VERSION))
                intro = text[:release_notes.EXCERPT_CHARS]
                body = text.split('## Linux with GTK %d\n' % (5 - gtk))[1].split('\n## ')[0]
                self.assertNotIn('## Linux with GTK %d\n' % gtk, text)
                self.assertNotRegex(intro.lower(), 'gtk[23]')
                self.assertIn('The downloads above are the ones to take first.', body)
                self.assertIn(*{2: ('**An old external that uses GTK 2 itself does not work in it**', body),
                                3: ('**a stack has an old external that uses GTK 2 itself**', body)}[gtk])
                # (the folder in a package is named as the build names it)
                self.assertIn('the program folder `OXT-Beyond-%s%s`.' % (VERSION, {2: '-gtk3', 3: ''}[gtk]), body)
                for artifact, _, names in release_assets.expected(VERSION):
                    # (the server and the web player are in the GTK 2 build's)
                    second = 'linux' in artifact and artifact.endswith('-gtk3') == (gtk == 2)
                    for name in names:
                        self.assertEqual('`%s`' % release_assets.release_name(name) in body,
                                         second and not name.endswith(('-server.zip', '-web-player.zip')), name)
                # the section of the other one says that there is this one, and
                # what each needs
                first = text.split('## Linux (x86-64)\n')[1].split('\n## ')[0]
                self.assertIn('(see *Linux with GTK %d* below)' % (5 - gtk), first)
                self.assertIn({2: 'libgtk2.0-0', 3: 'libgtk-3-0'}[gtk], first)
                self.assertIn({2: 'libgtk-3-0', 3: 'libgtk2.0-0'}[gtk], body)
                self.assertIsNone(release_notes.check_intro(VERSION, text))


class TheReleaseTakesEveryBuild(unittest.TestCase):
    """release.yml publishes the packages of every build that a nightly takes,
    from main's run or from one of its own, and only once all of them passed;
    tag-release.yml tags a commit that every one of them passed on."""

    # what a build makes that a release does not carry
    NOT_RELEASED = {artifact for artifact, _, _ in nightly.NIGHTLY_ONLY}

    @classmethod
    def setUpClass(cls):
        def load(name):
            with open(os.path.join(WORKFLOWS, name), encoding='utf-8') as f:
                return yaml.safe_load(f)
        cls.jobs = load('release.yml')['jobs']
        cls.tag = '\n'.join(s.get('run', '') for s in load('tag-release.yml')['jobs']['tag']['steps'])

    def test_each_is_built_here_unless_main_has_it(self):
        prepare = self.jobs['prepare']
        find = [s['run'] for s in prepare['steps'] if s.get('id') == 'main-builds'][0]
        for platform, workflow, artifacts in nightly.PLATFORMS:
            wanted = [a for a in artifacts if a not in self.NOT_RELEASED]
            self.assertIn('%s=$(find_run %s %s)\n' % (platform.replace('-', '_'), workflow, ' '.join(wanted)), find)
            self.assertIn('echo "%s-run=$%s"\n' % (platform, platform.replace('-', '_')), find)
            self.assertEqual(prepare['outputs']['%s-run' % platform], '${{ steps.main-builds.outputs.%s-run }}' % platform)
            job = self.jobs[platform]
            self.assertEqual(job['uses'], './.github/workflows/' + workflow)
            self.assertEqual(job['if'], "needs.prepare.outputs.%s-run == ''" % platform)
            self.assertEqual(job['with'], {'build-number': '${{ needs.prepare.outputs.build-number }}', 'release': True})
        self.assertEqual({p for p, _, _ in nightly.PLATFORMS},
                         {n for n, j in self.jobs.items() if 'uses' in j} - {'web-ide'})

    def test_nothing_is_published_until_each_has_passed(self):
        publish = self.jobs['publish']
        self.assertEqual(set(publish['needs']), {'prepare', 'web-ide'} | {p for p, _, _ in nightly.PLATFORMS})
        for platform, _, _ in nightly.PLATFORMS:
            self.assertIn("(needs.%s.result == 'success' || (needs.%s.result == 'skipped' && "
                          "needs.prepare.outputs.%s-run != ''))" % (platform, platform, platform), publish['if'])
        self.assertEqual(publish['if'].count(' && ('), len(nightly.PLATFORMS))

    @unittest.skipUnless(shutil.which('jq'), "stands in for gh's --jq")
    def test_what_a_build_of_the_commit_says(self):
        """The newest run counts, and one that was cancelled says nothing"""
        filters = re.findall(r"--jq '([^']*)'", self.tag)
        self.assertEqual(len(filters), 1)

        def said(*runs):
            page = {'workflow_runs': [dict(zip(('event', 'status', 'conclusion'), run)) for run in runs]}
            return subprocess.run(['jq', '-r', filters[0]], input=json.dumps(page), capture_output=True, text=True,
                                  check=True).stdout.strip()
        passed, failed = ('push', 'completed', 'success'), ('push', 'completed', 'failure')
        cancelled, running = ('workflow_dispatch', 'completed', 'cancelled'), ('workflow_dispatch', 'in_progress', None)
        self.assertEqual(said(passed, failed), 'success')
        self.assertEqual(said(failed, passed), 'failure')
        self.assertEqual(said(running, passed), 'in_progress')
        self.assertEqual(said(cancelled, passed), 'success')
        self.assertEqual(said(cancelled, failed, passed), 'failure')
        self.assertEqual(said(cancelled), 'not run')
        self.assertEqual(said(('schedule', 'completed', 'success')), 'not run')
        self.assertEqual(said(), 'not run')

    def test_each_artifact_comes_from_the_run_that_made_it(self):
        got = {s['with']['name']: s['with'] for s in self.jobs['publish']['steps']
               if str(s.get('uses', '')).startswith('actions/download-artifact@')}
        for platform, _, artifacts in nightly.PLATFORMS:
            for artifact in artifacts:
                if artifact in self.NOT_RELEASED:
                    self.assertNotIn(artifact, got)
                    continue
                taken = got.pop(artifact)
                self.assertEqual(taken['path'], '${{ runner.temp }}/artifacts/' + artifact)
                run = 'needs.prepare.outputs.%s-run' % platform
                self.assertEqual(taken['run-id'], '${{ %s || github.run_id }}' % run)
                self.assertEqual(taken['github-token'], "${{ %s != '' && github.token || '' }}" % run)
        self.assertEqual(set(got), {'OXT-Beyond-web-ide'})

    def test_a_tag_waits_for_each(self):
        listed = self.tag.split('for wf in ')[1].split('; do')[0].split()
        self.assertEqual(sorted(listed), sorted(workflow for _, workflow, _ in nightly.PLATFORMS))


class TheWorkflowsThatRunARelease(unittest.TestCase):

    def test_each_installs_what_the_package_itself_needs(self):
        """A release's first Linux package has GTK 2 or GTK 3 (LINUX_GTK), and
        is run as well by a later main: so it is the package's own list of
        libraries that is installed, and not this clone's."""
        seen = []
        for name in sorted(os.listdir(WORKFLOWS)):
            with open(os.path.join(WORKFLOWS, name), encoding='utf-8') as f:
                jobs = yaml.safe_load(f)['jobs']
            for job, of_it in jobs.items():
                steps = [step.get('run', '') for step in of_it.get('steps', ())]
                # (a build also downloads a release, to compare with its own
                # package, whose list is the clone's)
                if not any('release download' in run and 'PACKAGE=' in run or 'OXT_ENGINE=$engine' in run for run in steps):
                    continue
                for run in steps:
                    if 'linux/libraries.txt' in run:
                        seen.append(name)
                        with self.subTest(workflow=name, job=job):
                            self.assertRegex(run, r'tar -xJOf "\$PACKAGE" .*\*/linux/libraries\.txt|'
                                                  r'\$\(dirname "\$OXT_ENGINE"\)/linux/libraries\.txt')
                            self.assertNotIn('done < Installer/', run)
        self.assertEqual(seen, ['android-17.yml', 'android-engine.yml', 'android-engine.yml', 'android-player.yml',
                                'android.yml', 'lessons.yml', 'media-check.yml', 'ui-tour.yml'])


class ReleaseNotesAndroidTest(unittest.TestCase):
    """What the notes say of the Android runtime follows the runtimes asset
    the release's packages carry (tools/oxt/external-assets.json): its Java
    layer ("java_layer") and OXT-Beyond's own engine ("android_engine")
    are built here once the asset says so; rc.6.18's notes said the whole
    runtime was carried over from OpenXTalk Lite 1.15 when its Java layer
    was not"""

    CARRIED = 'The Android standalone runtime is not built here'

    def manifest(self, **fields):
        tmp = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, tmp)
        path = os.path.join(tmp, 'external-assets.json')
        asset = {'id': 'oxt-runtimes-0.0.0', 'source': 'builds of commit 0123456'}
        asset.update(fields)
        with open(path, 'w', encoding='utf-8') as f:
            json.dump({'assets': [asset]}, f)
        return path

    def notes_for(self, path):
        return release_notes.notes(VERSION, release_assets.release_files(VERSION), assets_file=path)

    def test_the_pinned_asset(self):
        with open(release_notes.ASSETS, encoding='utf-8') as f:
            pinned = [a for a in json.load(f)['assets'] if a['id'].startswith('oxt-runtimes-')]
        self.assertEqual(len(pinned), 1)
        text = release_notes.notes(VERSION, release_assets.release_files(VERSION))
        if pinned[0].get('java_layer'):
            self.assertNotIn(self.CARRIED, text)
            self.assertIn("The Android standalone runtime's Java layer is built from this repository too", text)
        if pinned[0].get('android_engine'):
            self.assertIn('"android,engine"', text)

    def test_all_of_it_carried_over(self):
        text = self.notes_for(self.manifest())
        self.assertIn(self.CARRIED + ': it is taken unchanged from OpenXTalk Lite 1.15', text)
        self.assertNotIn('Java layer', text)
        self.assertNotIn('"android,engine"', text)

    def test_the_java_layer_built_here(self):
        text = self.notes_for(self.manifest(java_layer='Runtime/Android/Classes'))
        self.assertNotIn(self.CARRIED, text)
        self.assertIn("The Android standalone runtime's Java layer is built from this repository too; "
                      'its engines and its other files are taken unchanged from OpenXTalk Lite 1.15', text)
        self.assertNotIn('"android,engine"', text)

    def test_and_the_engine_built_here(self):
        text = self.notes_for(self.manifest(java_layer='Runtime/Android/Classes',
                                            android_engine='Runtime/Android/Beyond'))
        self.assertNotIn(self.CARRIED, text)
        self.assertIn("The Android standalone runtime's Java layer is built from this repository too", text)
        self.assertIn('"android,engine"', text)
        self.assertIn('LiveCode 9.6.3', text)

    def test_the_update_check_still_shows_the_opening_lines(self):
        for fields in ({}, {'java_layer': 'Runtime/Android/Classes'},
                       {'java_layer': 'Runtime/Android/Classes', 'android_engine': 'Runtime/Android/Beyond'}):
            text = self.notes_for(self.manifest(**fields))
            self.assertIsNone(release_notes.check_intro(VERSION, text), fields)


if __name__ == '__main__':
    unittest.main()
