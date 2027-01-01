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

"""The standalone builder's batched shell commands (revsblibrary
oxtSBBeginShellBatch), its search for inclusions (oxtCheckObject) and its
"Time taken" (revsaveasstandalone
revStandaloneBuildDuration), and tools/ci/standalone_speed_check.py, which
times a build for Mac Intel, Windows and Linux 64 in the real IDE and
counts the commands it starts (openxtalk.org, Richmond, 2026-11-29: such
a build took very long on an Intel Mac).

The batch runs the commands each file had (readlink, chmod, chown) as a
few shell calls: a test of "[ -L ]" for every file at once, one chmod for
all the files of a mode and one chown for all of an owner. On macOS and
Linux the shell tests here give two trees, one the old way and one the
batch's, the same files, modes and links, from the commands the library
builds. No engine is needed.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
CI = os.path.dirname(HERE)
ROOT = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, CI)

import standalone_speed_check as ssc  # noqa: E402

SBLIB = os.path.join(ROOT, 'ide-support', 'revsblibrary.livecodescript')
SAVEAS = os.path.join(ROOT, 'ide-support', 'revsaveasstandalone.livecodescript')
WORKFLOWS = os.path.join(ROOT, '.github', 'workflows')
POSIX = os.name != 'nt' and shutil.which('sh') is not None


def read(path):
    with open(path, encoding='utf-8-sig') as f:
        return f.read()


def handler(text, name):
    """The text of handler name (command, function, on, private ...)"""
    m = re.search(r'^(?:private )?(?:command|function|on) %s\b.*?^end %s\b' % (re.escape(name), re.escape(name)),
                  text, re.M | re.S)
    if not m:
        raise AssertionError('no handler %s' % name)
    return m.group(0)


def results(browser_ms, browser_files, step='ok'):
    return [
        'STARTED',
        'TARGETS MacOSX x86-64,Windows x86-64,Linux x64',
        'CASE plain start',
        'PROGRESS plain 5 Preparing to build standalone...',
        'PROGRESS plain 300 Copying externals...',
        'PROGRESS plain 900 Attaching engine...',
        'CASE plain end 1500',
        'FILES plain 40 60000000',
        'STEP plain ok',
        'CASE scripts start',
        'PROGRESS scripts 5 Auto detecting library inclusions...',
        'PROGRESS scripts 400 Copying externals...',
        'CASE scripts end 1900',
        'FILES scripts 40 60000000',
        'STEP scripts ok',
        'CASE browser start',
        'PROGRESS browser 10 Copying externals...',
        'PROGRESS browser %d Attaching engine...' % (browser_ms - 500),
        'CASE browser end %d' % browser_ms,
        'FILES browser %d 900000000' % browser_files,
        'STEP browser %s' % step,
        'DONE',
    ]


class Report(unittest.TestCase):
    """standalone_speed_check.py's reading of the script's lines and of
    the stand-ins' log"""

    def counts(self, per_file):
        with tempfile.TemporaryDirectory() as d:
            log = os.path.join(d, 'commands.txt')
            with open(log, 'w') as f:
                f.write('CASE plain start\nxattr\ncodesign\nCASE plain end\n')
                f.write('CASE browser start\n')
                for _ in range(per_file):
                    f.write('readlink\nchmod\nchown\n')
                f.write('CASE browser end\nchmod\n')
            return ssc.commands_by_case(log)

    def test_the_commands_counted_are_each_cases_own(self):
        counts = self.counts(10)
        self.assertEqual(dict(counts['plain']), {'xattr': 1, 'codesign': 1})
        # (the chmod after the end is no build's)
        self.assertEqual(dict(counts['browser']), {'readlink': 10, 'chmod': 10, 'chown': 10})

    def test_a_batched_build_passes(self):
        res = ssc.parse_results(results(9000, 700))
        report, problems = ssc.check(res, self.counts(4), True)
        self.assertEqual(problems, [])
        self.assertEqual(res['cases']['browser']['ms'], 9000)
        self.assertEqual(res['cases']['plain']['files'], (40, 60000000))
        self.assertIn('Targets: MacOSX x86-64, Windows x86-64, Linux x64', report)
        self.assertTrue(any(line.startswith('browser: 9.0 s for 3 target(s), 700 files') for line in report))

    def test_three_commands_a_file_fail(self):
        # 0.2.8-dp.3: some 470 CEF files for each Windows and Linux target
        res = ssc.parse_results(results(60000, 700))
        _, problems = ssc.check(res, self.counts(470 * 2), True)
        self.assertEqual(len(problems), 1)
        self.assertIn('started 2820 commands for 3 target(s), more than 60 for each', problems[0])

    def test_windows_counts_nothing_and_fails_nothing_for_it(self):
        res = ssc.parse_results(results(60000, 700))
        report, problems = ssc.check(res, {}, False)
        self.assertEqual(problems, [])
        self.assertTrue(any('no commands counted (Windows)' in line for line in report))

    def test_a_failed_or_unfinished_build_fails(self):
        _, problems = ssc.check(ssc.parse_results(results(9000, 700, 'FAILED the build said "x"')), {}, True)
        self.assertEqual(problems, ['the browser build: FAILED the build said "x"'])
        lines = [x for x in results(9000, 700) if 'browser' not in x]
        _, problems = ssc.check(ssc.parse_results(lines), {}, True)
        self.assertEqual(problems, ['the browser build did not run to its end'])

    def test_a_hung_build_fails(self):
        res = ssc.parse_results(results((ssc.MAX_SECONDS + 1) * 1000, 700))
        _, problems = ssc.check(res, {}, True)
        self.assertEqual(problems, ['the browser build took %d s, more than %d s' % (ssc.MAX_SECONDS + 1,
                                                                                     ssc.MAX_SECONDS)])

    def test_no_targets_fails(self):
        lines = [x for x in results(9000, 700) if not x.startswith('TARGETS')]
        _, problems = ssc.check(ssc.parse_results(lines), {}, True)
        self.assertIn('the IDE has an engine for none of MacOSX x86-64, Windows x86-64 and Linux x64', problems)

    def test_slowest_steps_run_to_the_next_step_or_the_end(self):
        progress = [(0, 'a'), (100, 'b'), (1100, 'c')]
        self.assertEqual(ssc.slowest_steps(progress, 1300), [(1000, 'b'), (200, 'c'), (100, 'a')])

    def test_a_step_named_for_every_object_is_one_step(self):
        progress = [(0, 'a'), (10, 'search'), (20, 'search'), (900, 'search'), (1000, 'c')]
        self.assertEqual(ssc.slowest_steps(progress, 1100), [(990, 'search'), (100, 'c'), (10, 'a')])

    @unittest.skipUnless(POSIX, 'the stand-ins are shell scripts')
    def test_a_stand_in_logs_its_name_and_runs_the_real_command(self):
        with tempfile.TemporaryDirectory() as d:
            log = os.path.join(d, 'commands.txt')
            made = ssc.make_stand_ins(os.path.join(d, 'bin'), log, os.environ['PATH'])
            self.assertIn('chmod', made)
            target = os.path.join(d, 'it')
            open(target, 'w').close()
            env = dict(os.environ, PATH=os.path.join(d, 'bin') + os.pathsep + os.environ['PATH'],
                       OXT_SPEED_SHELL_LOG=log)
            subprocess.run(['sh', '-c', 'chmod 640 "%s"' % target], env=env, check=True)
            self.assertEqual(os.stat(target).st_mode & 0o777, 0o640)
            self.assertEqual(read(log), 'chmod\n')


class Library(unittest.TestCase):
    """The batch in revsblibrary, read as text"""

    @classmethod
    def setUpClass(cls):
        cls.lib = read(SBLIB)

    def test_a_copied_file_has_no_shell_call_of_its_own_for_chmod_or_chown(self):
        copy = handler(self.lib, '__revSBCopyFile')
        self.assertNotRegex(copy, r'shell\("ch(mod|own)')
        self.assertIn('__SBShell "chmod", tPermissions, pTargetfile, tRemoveSlices', copy)
        self.assertIn('__SBShell "chown", tUser & ":" & tGroup, pTargetFile, tRemoveSlices', copy)
        # readlink only for a file the batch was not asked about
        self.assertIn('if sSBBatching and __SBKnownLink(pSourceFile) is not empty then', copy)
        self.assertIn('put __readlink(pSourceFile) is not empty into tSourceFileIsLink', copy)
        # the slices are removed after the file's own commands, as before
        self.assertLess(copy.index('__SBShell "chown"'), copy.index('oxtSBRemoveUnneededSlicesFromMacCode'))

    def test_a_command_run_alone_is_the_one_it_was(self):
        shell = handler(self.lib, '__SBShell')
        self.assertIn('get shell(pCommand && pArgument && quote & pPath & quote)', shell)
        self.assertIn('if sSBBatching and not pNow and __SBPathBatchable(pPath) then', shell)

    def test_only_macos_and_linux_batch(self):
        begin = handler(self.lib, 'oxtSBBeginShellBatch')
        self.assertIn('if the platform is not "macos" and the platform is not "Linux" then return false', begin)

    def test_every_chmod_runs_before_every_chown(self):
        end = handler(self.lib, 'oxtSBEndShellBatch')
        self.assertIn('repeat for each item tPass in "chmod,chown"', end)

    def test_a_folder_copy_is_a_batch_and_ends_it(self):
        folder = handler(self.lib, '__revSBCopyFolder')
        self.assertIn('put oxtSBBeginShellBatch(tSourceFiles) into tBatch', folder)
        self.assertLess(folder.index('oxtSBBeginShellBatch'), folder.index('repeat for each line tResource in tResourceList\n         add 1'))
        self.assertIn('if tBatch then\n      oxtSBEndShellBatch\n   end if', folder)
        self.assertNotRegex(folder, r'get shell\("chown')

    def test_the_cef_copies_are_batches(self):
        cef = handler(read(SAVEAS), 'oxtCopyCEFResources')
        self.assertEqual(cef.count('put oxtSBBeginShellBatch(tBatchFiles) into tBatch'), 2)
        self.assertEqual(cef.count('if tBatch then oxtSBEndShellBatch'), 2)

    def test_unbatchable_paths(self):
        batchable = handler(self.lib, '__SBPathBatchable')
        for ch in ('quote', '"$"', '"`"', '"\\"', 'return', 'numToCodepoint(13)'):
            self.assertIn('pPath contains %s' % ch, batchable)

    def test_a_batch_call_stays_under_arg_max(self):
        m = re.search(r'^constant kSBShellBatchBytes = (\d+)$', self.lib, re.M)
        self.assertIsNotNone(m)
        self.assertLessEqual(int(m.group(1)), 65536)


class SearchForInclusions(unittest.TestCase):
    """The search for inclusions (oxtSmartChecking, oxtCheckObject): the
    extensions asked for once a search, and only the libraries whose
    finding is kept searched for"""

    @classmethod
    def setUpClass(cls):
        cls.lib = read(SBLIB)
        cls.smart = handler(cls.lib, 'oxtSmartChecking')
        cls.check = handler(cls.lib, 'oxtCheckObject')
        cls.cache = handler(cls.lib, '__SBCacheSearchExtensions')

    def test_the_extensions_are_asked_for_once_a_search(self):
        self.assertIn('__SBCacheSearchExtensions', self.smart)
        self.assertNotIn('oxtIDEExtensions(', self.check)
        self.assertNotIn('oxtIDEExtensionLibraryHandlers(', self.check)
        # and given up at its end, and when it stops at a locked script
        self.assertGreaterEqual(self.smart.count('put false into sSBSearchCached'), 2)

    def test_a_check_outside_a_search_asks_for_them_itself(self):
        self.assertIn('if not sSBSearchCached then\n         __SBCacheSearchExtensions\n'
                      '         put false into sSBSearchCached', self.check)

    def test_a_handler_and_a_widget_are_looked_for_as_lineoffset_found_them(self):
        # lineOffset(x, tScript) is not 0 exactly when tScript contains x,
        # for an x with no line break, as a name has; an empty one, which
        # lineOffset finds in no script, is left out
        self.assertIn('if tScript contains tHandler then', self.check)
        self.assertIn('if tScript contains tWidget then', self.check)
        self.assertIn('if tWidget is empty or xWidgetKinds[tWidget] then', self.check)
        self.assertIn('if tHandler is not empty then put tHandler & return after tHandlers', self.cache)

    def test_only_the_libraries_whose_finding_is_kept_are_searched(self):
        self.assertIn('if tLibrary is not among the items of kSBLibrariesKeptWhenFound then next repeat',
                      self.cache)

    def test_the_other_libraries_finding_was_never_kept(self):
        # what lets them go unsearched: the extensions found by a search
        # are the set oxtCheckObject keeps in xWidgetKinds (tExtensionIDs),
        # written over xSettings["extensions"] once every object is read,
        # and only a library of kSBLibrariesKeptWhenFound goes into it
        loop = self.smart.index('repeat for each line tStackFile in pStackFilesList')
        written = self.smart.index('put the keys of tExtensionIDs into tNewSettings["extensions"]')
        self.assertLess(loop, written)
        self.assertLess(written, self.smart.index('put tNewSettings into xSettings'))
        self.assertIn('if tLibrary is among the items of kSBLibrariesKeptWhenFound then\n'
                      '                  put true into xWidgetKinds[tLibrary]', self.check)
        # and no pattern writes the extensions list itself
        keys = set(re.findall(r'put "([^"]+)" into sPatternsA\[[^\]]+\]\["Key"\]', self.lib))
        self.assertTrue(keys)
        self.assertNotIn('extensions', keys)


SETTINGS_BEHAVIOR = os.path.join(ROOT, 'ide', 'Toolset', 'palettes', 'standalone settings',
                                 'revstandalonesettingsbehavior.livecodescript')


class ProgressOnTheMac(unittest.TestCase):
    """The progress window drawn, and the events handled, at most ten
    times a second, and a copied file's folder read once a batch: on the
    Mac each redraw, pass of the event loop and folder listing is slow"""

    @classmethod
    def setUpClass(cls):
        cls.lib = read(SBLIB)
        cls.update = handler(read(SETTINGS_BEHAVIOR), 'oxtUpdateStandaloneProgress')
        cls.callback = handler(cls.lib, 'oxtStandaloneProgressCallback')

    def test_the_window_is_drawn_when_its_words_change_or_every_tenth_of_a_second(self):
        behavior = read(SETTINGS_BEHAVIOR)
        self.assertRegex(behavior, r'(?m)^constant kProgressRedrawMs = 100$')
        self.assertIn('if pMessage is sProgressShown and the milliseconds - sProgressShownAt < kProgressRedrawMs \\\n'
                      '         and the mode of stack "revStandaloneProgress" is not 0 then\n'
                      '      exit oxtUpdateStandaloneProgress', self.update)
        # what it does when it draws is what it did
        for line in ('put pMessage into field 1 of stack "revStandaloneProgress"',
                     'modeless "revStandaloneProgress"', 'wait 0 ticks with messages'):
            self.assertIn(line, self.update)
        self.assertLess(self.update.index('wait 0 ticks with messages'),
                        self.update.index('put the milliseconds into sProgressShownAt'))
        # (declared before the handler reads them)
        self.assertLess(behavior.index('local sProgressShown, sProgressShownAt'),
                        behavior.index('on oxtUpdateStandaloneProgress'))

    def test_a_copy_handles_its_events_every_tenth_of_a_second(self):
        self.assertRegex(self.lib, r'(?m)^constant kSBProgressEventsMs = 100$')
        self.assertIn('if sSBProgressEventsAt is a number and the milliseconds - sSBProgressEventsAt '
                      '< kSBProgressEventsMs then\n         exit oxtStandaloneProgressCallback', self.callback)
        self.assertIn('if not oxtSBSuppressDialogs() then', self.callback)

    def test_a_batch_reads_a_folder_once_and_again_after_writing_into_it(self):
        copy = handler(self.lib, '__revSBCopyFile')
        self.assertIn('if sSBBatching then\n         get __SBDetailedFiles(item 1 to -2 of pSourceFile)\n'
                      '      else\n         get the detailed files', copy)
        forget = copy.index('__SBForgetDetailedFiles item 1 to -2 of pTargetFile')
        self.assertLess(copy.index('write it to file pTargetFile'), forget)
        self.assertLess(forget, copy.index('__SBShell "chmod"'))
        # a new batch, and its end, forget every folder
        for name in ('oxtSBBeginShellBatch', 'oxtSBEndShellBatch'):
            self.assertIn('put empty into sSBDetailedFilesA', handler(self.lib, name), name)
        cached = handler(self.lib, '__SBDetailedFiles')
        self.assertIn('set the caseSensitive to true', cached)
        self.assertIn('put the detailed files into sSBDetailedFilesA[pFolder]', cached)
        self.assertIn('set the defaultFolder to tOldFolder', cached)


@unittest.skipUnless(POSIX, 'macOS and Linux run the shell commands')
class ShellEquivalence(unittest.TestCase):
    """The commands the batch runs give a tree what the commands one at a
    time gave it: the shell's side of the change, on this machine"""

    MODES = {'a.so': 0o755, 'b.pak': 0o644, 'sub/c.dat': 0o600, 'sub/d.bin': 0o755,
             'locales/en-US.pak': 0o644, 'with space.txt': 0o640}

    def make_source(self, root):
        for rel, mode in self.MODES.items():
            path = os.path.join(root, rel)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, 'w') as f:
                f.write(rel)
            os.chmod(path, mode)
        os.symlink('a.so', os.path.join(root, 'link.so'))
        os.symlink('missing', os.path.join(root, 'dangling'))

    def copy_plain(self, src, dst):
        """the bytes, without modes (as the library's write leaves them)"""
        for rel in self.MODES:
            os.makedirs(os.path.dirname(os.path.join(dst, rel)), exist_ok=True)
            shutil.copyfile(os.path.join(src, rel), os.path.join(dst, rel))
            os.chmod(os.path.join(dst, rel), 0o666 & ~0o022)

    def sh(self, script):
        return subprocess.run(['sh', '-c', script], stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                              universal_newlines=True).stdout

    def test_links_found_together_are_those_readlink_finds(self):
        with tempfile.TemporaryDirectory() as d:
            self.make_source(d)
            paths = sorted(list(self.MODES) + ['link.so', 'dangling'])
            alone = set(p for p in paths if self.sh('readlink "%s/%s"' % (d, p)).strip())
            # __SBFindLinks: one script, "[ -L "path" ] && echo <index>"
            script = ''.join('[ -L "%s/%s" ] && echo %d\n' % (d, p, i + 1) for i, p in enumerate(paths))
            together = set(paths[int(x) - 1] for x in self.sh(script).split())
            self.assertEqual(together, alone)
            self.assertEqual(together, {'link.so', 'dangling'})

    def test_grouped_chmod_gives_each_file_its_mode(self):
        with tempfile.TemporaryDirectory() as src, tempfile.TemporaryDirectory() as one, \
                tempfile.TemporaryDirectory() as batch:
            self.make_source(src)
            self.copy_plain(src, one)
            self.copy_plain(src, batch)
            alone, grouped = [], {}
            for rel in self.MODES:
                mode = '%o' % (os.stat(os.path.join(src, rel)).st_mode & 0o7777)
                alone.append('chmod %s "%s/%s"' % (mode, one, rel))
                grouped.setdefault('chmod ' + mode, []).append('"%s/%s"' % (batch, rel))
            for cmd in alone:
                self.sh(cmd)
            # oxtSBEndShellBatch: one line for each mode, in one script
            self.sh('\n'.join(key + ' ' + ' '.join(paths) for key, paths in grouped.items()) + '\n')
            for rel in self.MODES:
                self.assertEqual(os.stat(os.path.join(one, rel)).st_mode,
                                 os.stat(os.path.join(batch, rel)).st_mode, rel)

    def test_a_failing_command_does_not_stop_the_rest(self):
        with tempfile.TemporaryDirectory() as d:
            ok = os.path.join(d, 'ok')
            open(ok, 'w').close()
            self.sh('chmod 600 "%s/missing" "%s"\nchmod 640 "%s"\n' % (d, ok, ok))
            self.assertEqual(os.stat(ok).st_mode & 0o777, 0o640)


class Duration(unittest.TestCase):
    """The "Time taken" of the dialog that says a standalone is saved"""

    @classmethod
    def setUpClass(cls):
        cls.text = read(SAVEAS)

    def run_duration(self, ms):
        """revStandaloneBuildDuration, its arithmetic in Python"""
        ms = round(ms) if ms >= 0 else 0
        seconds = ms // 1000
        if seconds < 1:
            return '%d milliseconds.' % ms
        return '%d mins, %d seconds.' % (seconds // 60, seconds % 60)

    def test_the_handler_is_minutes_and_seconds_of_the_build(self):
        fn = handler(self.text, 'revStandaloneBuildDuration')
        self.assertNotIn('dateItems', fn)
        self.assertIn('return pMilliseconds & " milliseconds."', fn)
        self.assertIn('return tSeconds div 60 & " mins, " & tSeconds mod 60 & " seconds."', fn)
        self.assertEqual(self.run_duration(999), '999 milliseconds.')
        self.assertEqual(self.run_duration(65000), '1 mins, 5 seconds.')
        self.assertEqual(self.run_duration(3725000), '62 mins, 5 seconds.')

    def test_the_dialog_uses_it_and_not_the_time_of_day(self):
        save = handler(self.text, 'revSaveAsStandalone')
        self.assertIn('"Time taken: " & revStandaloneBuildDuration(the milliseconds - tBuildInitInSeconds)', save)
        self.assertNotIn('convert tSecondsTaken to dateItems', save)


class Workflows(unittest.TestCase):
    def test_linux_and_macos_run_the_check(self):
        for name in ('build-linux.yml', 'build-macos.yml'):
            text = read(os.path.join(WORKFLOWS, name))
            self.assertIn('tools/ci/standalone_speed_check.py', text, name)

    def test_the_script_builds_richmonds_targets(self):
        script = read(ssc.SCRIPT)
        self.assertIn('"MacOSX x86-64,Windows x86-64,Linux x64"', script)
        for case in ssc.CASES:
            self.assertIn(case, script)
        self.assertIn('put "Browser (CEF)" into tSet["scriptLibraries"]', script)
        self.assertIn('if pCase is "scripts" then spAddScriptedButtons', script)


if __name__ == '__main__':
    unittest.main()
