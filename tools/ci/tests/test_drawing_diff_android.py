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

"""tools/ci/drawing_diff_android.py: that what comes back from the device
becomes a run's folder only when it is one (never a path outside it, never
a smaller run that passes), that an app that stops is told from one that
is still drawing, that the app is uninstalled whatever happens, and that
the names it shares with android_check.py's "tests" probe, the script and
the workflow are the same on both sides.

  python3 -m unittest discover -s tools/ci/tests
"""

import io
import os
import re
import shutil
import sys
import tarfile
import tempfile
import unittest
from unittest import mock

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, CI)

import drawing_diff  # noqa: E402
import drawing_diff_android as dda  # noqa: E402

REPO = os.path.dirname(os.path.dirname(CI))
CASES = drawing_diff.MIN_CASES


def picture(dots=()):
    rgba = bytearray(bytes((200, 100, 50, 255)) * 48)
    for x, y, value in dots:
        rgba[(y * 8 + x) * 4:(y * 8 + x) * 4 + 4] = bytes(value)
    return drawing_diff.write_png(8, 6, bytes(rgba))


def run_files(cases=CASES, done=True, change=None):
    """{name: bytes} of a whole run's folder."""
    files = {}
    metrics = []
    for i in range(cases):
        case = 'case-%03d' % i
        metrics.append('M %s formattedWidth %d' % (case, 100 + i))
        files[case + '.png'] = picture()
    log = ['INFO platform=android version=9.7.1', 'INFO fonts loaded: 7']
    if done:
        log.append('DONE %d' % cases)
    files['metrics.txt'] = ('\n'.join(metrics) + '\n').encode()
    files['log.txt'] = ('\n'.join(log) + '\n').encode()
    if change:
        change(files)
    return files


def archive_of(files, folder=dda.OUT_FOLDER, extra=()):
    """A tar archive's bytes: the folder with the files, then the extra
    members, (name, bytes) or a TarInfo."""
    data = io.BytesIO()
    with tarfile.open(fileobj=data, mode='w') as tar:
        info = tarfile.TarInfo(folder)
        info.type = tarfile.DIRTYPE
        tar.addfile(info)
        for name, body in files.items():
            info = tarfile.TarInfo(folder + '/' + name)
            info.size = len(body)
            tar.addfile(info, io.BytesIO(body))
        for item in extra:
            if isinstance(item, tarfile.TarInfo):
                tar.addfile(item)
            else:
                info = tarfile.TarInfo(item[0])
                info.size = len(item[1])
                tar.addfile(info, io.BytesIO(item[1]))
    return data.getvalue()


class StandIn:
    """A device: its log.txt and metrics size over the polls, then its
    archive."""

    def __init__(self, polls, archive=b''):
        self.polls = list(polls)       # (log text, metrics size), the last one repeated
        self.archive_data = archive
        self.did = []
        self.now = self.polls[0]

    def install(self, apk):
        self.did.append('install')

    def start(self):
        self.did.append('start')

    def stop(self):
        self.did.append('stop')

    def uninstall(self):
        self.did.append('uninstall')

    def log_text(self):
        self.now = self.polls.pop(0) if len(self.polls) > 1 else self.polls[0]
        return self.now[0]

    def progress(self):
        return self.now[1]

    def why_not(self):
        return 'total 0'

    def last_words(self):
        return ['F/libc: Fatal signal 11']

    def archive(self):
        self.did.append('archive')
        return self.archive_data


class Clock:
    def __init__(self):
        self.t = 0.0

    def __call__(self):
        return self.t

    def sleep(self, seconds):
        self.t += seconds


class Unpack(unittest.TestCase):
    def setUp(self):
        self.work = tempfile.mkdtemp(prefix='oxt-drawing-diff-android-test-')
        self.out = os.path.join(self.work, 'run')

    def tearDown(self):
        shutil.rmtree(self.work, ignore_errors=True)

    def test_a_whole_run_is_a_run_the_comparison_reads(self):
        dda.unpack(archive_of(run_files()), self.out)
        metrics, pictures, info, pdfs = drawing_diff.read_run(self.out)
        self.assertEqual(len(pictures), CASES)
        self.assertEqual(metrics[('case-003', 'formattedWidth')], '103')
        self.assertEqual(info[0], 'INFO platform=android version=9.7.1')
        self.assertEqual(pdfs, {})

    def test_the_folder_may_be_named_from_here(self):
        # as some tars write it
        dda.unpack(archive_of(run_files(), folder='./' + dda.OUT_FOLDER), self.out)
        self.assertEqual(len(drawing_diff.read_run(self.out)[1]), CASES)

    def test_what_was_there_before_is_gone(self):
        os.makedirs(self.out)
        with open(os.path.join(self.out, 'stale.png'), 'wb') as f:
            f.write(picture())
        dda.unpack(archive_of(run_files()), self.out)
        self.assertFalse(os.path.exists(os.path.join(self.out, 'stale.png')))

    def refused(self, **kwargs):
        with self.assertRaises(drawing_diff.NotARun) as caught:
            dda.unpack(archive_of(run_files(), **kwargs), self.out)
        return str(caught.exception)

    def test_a_path_out_of_the_folder_is_refused_and_nothing_is_written_there(self):
        for name in ('../outside.png', dda.OUT_FOLDER + '/../outside.png', '/tmp/outside.png',
                     dda.OUT_FOLDER + '/deeper/case.png', 'elsewhere/case.png'):
            self.assertIn('not a file of a run', self.refused(extra=[(name, picture())]), name)
        self.assertFalse(os.path.exists(os.path.join(self.work, 'outside.png')))

    def test_a_link_is_refused(self):
        link = tarfile.TarInfo(dda.OUT_FOLDER + '/case-link.png')
        link.type = tarfile.SYMTYPE
        link.linkname = '/etc/passwd'
        self.assertIn('not a file of a run', self.refused(extra=[link]))

    def test_another_kind_of_file_is_refused(self):
        self.assertIn('not a file of a run', self.refused(extra=[(dda.OUT_FOLDER + '/run.sh', b'#!/bin/sh\n')]))

    def test_what_is_not_an_archive_is_not_a_run(self):
        with self.assertRaises(drawing_diff.NotARun):
            dda.unpack(b'tar: drawing-out: No such file or directory\n', self.out)

    def test_a_run_too_large_is_refused(self):
        most, dda.MOST_BYTES = dda.MOST_BYTES, 1000
        try:
            self.assertIn('larger than', self.refused())
        finally:
            dda.MOST_BYTES = most


class Running(unittest.TestCase):
    def setUp(self):
        self.work = tempfile.mkdtemp(prefix='oxt-drawing-diff-android-test-')
        self.apk = os.path.join(self.work, 'debug.apk')
        with open(self.apk, 'wb') as f:
            f.write(b'PK')
        self.out = os.path.join(self.work, 'run')
        self.clock = Clock()

    def tearDown(self):
        shutil.rmtree(self.work, ignore_errors=True)

    def go(self, device, timeout=300):
        dda.run_package(device, self.apk, self.out, timeout, clock=self.clock, sleep=self.clock.sleep)

    def test_a_run_that_finishes_is_read_and_the_app_removed(self):
        device = StandIn([('', 0), ('INFO a\n', 0), ('INFO a\n', 500), ('INFO a\nDONE %d\n' % CASES, 900)],
                         archive_of(run_files()))
        self.go(device)
        self.assertEqual(device.did, ['install', 'start', 'stop', 'archive', 'uninstall'])
        self.assertEqual(len(drawing_diff.read_run(self.out)[1]), CASES)

    def test_a_slow_run_that_keeps_measuring_is_not_stopped(self):
        # log.txt says nothing between its start and its end: metrics.txt
        # growing is what shows the app is still drawing
        polls = [('INFO a\n', n * 10) for n in range(400)] + [('INFO a\nDONE %d\n' % CASES, 5000)]
        device = StandIn(polls, archive_of(run_files()))
        self.go(device, timeout=30)
        self.assertGreater(self.clock.t, 30)
        self.assertIn('archive', device.did)

    def test_an_app_that_stops_is_not_a_run_and_is_removed(self):
        device = StandIn([('INFO a\n', 40)])
        with self.assertRaises(drawing_diff.NotARun) as caught:
            self.go(device, timeout=30)
        text = str(caught.exception)
        self.assertIn('wrote nothing new for 30 seconds', text)
        self.assertIn('Fatal signal 11', text)
        self.assertNotIn('archive', device.did)
        self.assertEqual(device.did[-1], 'uninstall')

    def test_the_scripts_own_error_ends_the_wait_and_is_not_a_run(self):
        files = run_files(change=lambda f: f.update({'log.txt': b'INFO a\nERROR 348,10,2\n'}))
        device = StandIn([('INFO a\nERROR 348,10,2\n', 10)], archive_of(files))
        self.go(device)
        with self.assertRaises(drawing_diff.NotARun) as caught:
            drawing_diff.read_run(self.out)
        self.assertIn('ERROR 348,10,2', str(caught.exception))

    def test_a_package_that_is_not_there_is_said(self):
        with self.assertRaises(RuntimeError):
            dda.run_package(StandIn([('', 0)]), os.path.join(self.work, 'none.apk'), self.out)


class TheCommands(unittest.TestCase):
    """What "run" and "check" do with the runs of the packages. (How two are
    compared, and how often the old one runs, is in test_drawing_diff.py.)"""

    def main(self, command, *values, **packages):
        """The status, the runs that were made as (package, folder), and what was
        said. A run is the value that one case has in it."""
        waiting = [({('case-001', 'lines'): value}, {}, [], {}) for value in values]
        options = [x for name, package in packages.items() for x in ('--' + name, package)]
        with mock.patch.object(dda, 'run_and_read', side_effect=waiting) as made, \
                mock.patch.object(dda, 'adb_path', return_value='adb'), \
                mock.patch.object(dda, 'log') as log, mock.patch.object(drawing_diff, 'log', log), \
                mock.patch.object(drawing_diff, 'summary'):
            status = dda.main([command, '--serial', 'emulator-5554', '--sdk', 'SDK', '--out', os.path.join('no', 'out')] + options)
        self.assertEqual({os.path.dirname(c.args[2]) for c in made.call_args_list}, {os.path.abspath(os.path.join('no', 'out'))})
        return (status, [(c.args[1], os.path.basename(c.args[2])) for c in made.call_args_list],
                '\n'.join(str(c.args[0]) for c in log.call_args_list))

    def test_run_counts_what_it_made(self):
        status, made, said = self.main('run', '2', apk='debug.apk')
        self.assertEqual((status, made), (drawing_diff.SAME, [('debug.apk', 'run')]))
        self.assertIn('0 cases, 1 measurements, in ', said)

    def test_check_runs_the_old_twice_and_the_new_once(self):
        runs = [('old.apk', 'old'), ('old.apk', 'old-again'), ('new.apk', 'new')]
        status, made, said = self.main('check', '2', '2', '2', old='old.apk', new='new.apk')
        self.assertEqual((status, made), (drawing_diff.SAME, runs))
        self.assertIn('The old Android engine, old.apk:', said)
        self.assertIn('every pixel of the old Android engine and the new Android engine agree', said)
        more = [('old.apk', 'old-%d' % (n + 1)) for n in range(2, drawing_diff.MOST_RUNS)]
        status, made, said = self.main('check', '2', '2', '3', *['2'] * len(more), old='old.apk', new='new.apk')
        self.assertEqual((status, made), (drawing_diff.DIFFERENT, runs + more))
        self.assertIn('case-001: lines was 2 and is 3', said)

    def test_the_cases_that_were_changed_on_purpose(self):
        listed = os.path.join(CI, 'drawing-changed-android.txt')
        for options, changed in ([], ()), (['--changed', listed], drawing_diff.read_changed(listed)):
            with mock.patch.object(drawing_diff, 'check_engines', return_value=drawing_diff.SAME) as check, \
                    mock.patch.object(dda, 'adb_path', return_value='adb'):
                self.assertEqual(dda.main(['check', '--old', 'old.apk', '--new', 'new.apk', '--serial', 'emulator-5554',
                                           '--sdk', 'SDK', '--out', 'out'] + options),
                                 drawing_diff.SAME)
            self.assertEqual(check.call_args.kwargs['changed'], changed)
        self.assertTrue(changed)


class Files(unittest.TestCase):
    def setUp(self):
        with open(drawing_diff.SCRIPT, encoding='utf-8') as f:
            self.script = f.read()
        self.work = tempfile.mkdtemp(prefix='oxt-drawing-diff-android-test-')

    def tearDown(self):
        shutil.rmtree(self.work, ignore_errors=True)

    def test_the_probes_names_are_android_checks(self):
        with open(os.path.join(CI, 'android-check.livecodescript'), encoding='utf-8') as f:
            probe = f.read()
        self.assertIn('constant kTestsScript = "%s"' % dda.SCRIPT_NAME, probe)
        self.assertIn('constant kTestsFiles = "%s,%s"' % (dda.FILES_FOLDER, dda.EXTENSIONS_FOLDER), probe)
        self.assertIn('constant kTestsIdentifier = "%s"' % dda.IDENTIFIER, probe)
        self.assertEqual(dda.FILES, '/data/data/%s/files' % dda.IDENTIFIER)

    def test_prepare_makes_what_the_probe_builds_from(self):
        dda.prepare(self.work)
        with open(os.path.join(self.work, dda.SCRIPT_NAME), encoding='utf-8') as f:
            self.assertEqual(f.read(), self.script)
        with open(os.path.join(self.work, dda.FILES_FOLDER, 'files.txt'), encoding='utf-8') as f:
            names = f.read().split()
        # in FONTS' order, each file there
        self.assertEqual(len(names), len(drawing_diff.FONTS))
        self.assertEqual(names, sorted(names))
        for name, font in zip(names, drawing_diff.FONTS):
            self.assertTrue(name.endswith(os.path.basename(font)))
            with open(os.path.join(self.work, dda.FILES_FOLDER, name), 'rb') as a, \
                    open(os.path.join(REPO, *font.split('/')), 'rb') as b:
                self.assertEqual(a.read(), b.read())
        # the probe's other folder is there and is not empty
        self.assertTrue(os.listdir(os.path.join(self.work, dda.EXTENSIONS_FOLDER)))
        # and a second prepare leaves no file of the first
        with open(os.path.join(self.work, dda.FILES_FOLDER, 'stale.ttf'), 'wb') as f:
            f.write(b'x')
        dda.prepare(self.work)
        self.assertFalse(os.path.exists(os.path.join(self.work, dda.FILES_FOLDER, 'stale.ttf')))

    def test_the_script_writes_where_this_reads(self):
        for text in ('specialFolderPath("documents") & "/%s"' % dda.OUT_FOLDER,
                     'specialFolderPath("engine") & "/%s/files.txt"' % dda.FILES_FOLDER,
                     'the platform is "android"', 'create folder outFolder()'):
            self.assertIn(text, self.script)
        # one rect for every picture, on every platform
        self.assertEqual(self.script.count('export snapshot from rect (0, 0, kCardWidth, kCardHeight) of this card'), 2)
        self.assertNotIn('export snapshot from rect (the rect of this card)', self.script)

    def test_on_android_the_script_loads_no_font_file(self):
        # the builder moves the fonts of the copy files to the package's
        # fonts folder (they are no longer where the copy files are), and
        # the engine registers them; "start using font file" is refused
        # there, and each refusal would be an ERROR that ends the run
        start = self.script.index('   if onAndroid() then', self.script.index('command loadFonts'))
        end = self.script.index('   repeat for each line tFile in tFiles', start)
        block = self.script[start:end]
        self.assertIn('put the fontNames into tKnown', block)
        # (by the full name in each font's file, which is what the engine
        # lists there; the fonts are the ones the package is given)
        faces = re.search(r'repeat for each item tFace in "([^"]+)"', block).group(1).split(',')
        self.assertEqual(faces, ['Arimo Regular', 'Arimo Bold', 'Arimo Italic', 'Arimo Bold Italic',
                                 'Tinos Regular', 'Cousine Regular'])
        self.assertIn('if tName is "Droid Sans" then', block)
        self.assertIn('if tDroid < 2 then', block)
        self.assertEqual(len(faces) + 1, len(drawing_diff.FONTS))
        self.assertIn('put empty into tFiles', block)
        self.assertNotIn('binfile:', block)
        self.assertNotIn('drawing-fonts', block)
        # every family a case names is one of those checked
        named = set(re.findall(r'^\s+"\w+:([^"]+)"', self.script, re.M))
        self.assertEqual(named, {'Arimo', 'Tinos', 'Cousine', 'Droid Sans Combined'})
        # and the one whose file names it otherwise goes by that name there
        self.assertIn('if onAndroid() and pFont is "Droid Sans Combined" then\n      return "Droid Sans"', self.script)
        self.assertIn('set the textFont of field "f" to fontNamed(pFont)', self.script)

    def test_the_workflow_builds_both_engines_and_compares(self):
        with open(os.path.join(REPO, '.github', 'workflows', 'android-engine.yml'), encoding='utf-8') as f:
            workflow = f.read()
        tests = workflow[workflow.index('\n  tests:\n'):]
        build = tests[tests.index('- name: Build the drawing diff with the release\'s engine and with this one'):]
        build = build[:build.index('\n      - name: ', 10)]
        # the release's IDE as it is has the old engine; the job's IDE has
        # this build's put into it
        self.assertIn('drawing_diff_android.py prepare --work "$WORK/drawing-$which"', build)
        self.assertRegex(build, r'--probe tests \\\n\s+--android-engine beyond')
        self.assertIn('ide="$OLD_IDE"', build)
        self.assertIn('[ "$which" = new ] && ide="$IDE"', build)
        step = tests[tests.index('- name: Drawing diff with the newest release'):]
        step = step[:step.index('\n      - name: ', 10)]
        self.assertRegex(step, r'drawing_diff_android\.py check --old "\$WORK/drawing-old/out/debug\.apk" \\\n'
                               r'\s+--new "\$WORK/drawing-new/out/debug\.apk"')
        self.assertNotIn('continue-on-error', step)
        self.assertNotIn('|| true', step)
        self.assertIn('--out "$WORK/drawing-diff" --changed tools/ci/drawing-changed-android.txt', step)
        # after the script tests, whose app has the same identifier
        self.assertLess(tests.index('- name: Run the tests with each engine'),
                        tests.index('- name: Drawing diff with the newest release'))
        # and its pictures are uploaded
        self.assertIn('${{ env.WORK }}/drawing-diff/', tests)

    def test_a_change_to_it_starts_the_android_tests(self):
        import android_runs
        for path in ('tools/ci/drawing_diff_android.py', 'tools/ci/drawing-diff.livecodescript',
                     'tools/ci/drawing_diff.py', 'tools/ci/drawing-changed-android.txt'):
            self.assertIn(path, android_runs.TESTS_SCRIPTS)


if __name__ == '__main__':
    unittest.main()
