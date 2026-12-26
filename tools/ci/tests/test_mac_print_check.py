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

"""tools/ci/mac_print_check.py: what it makes of the files, of what comes to the
printers and of what the script had set; that its printers are there for the check
alone; and that the Mac builds run it. (What it has from print_check.py is in
test_print_check.py.)

  python3 -m unittest discover -s tools/ci/tests
"""

import contextlib
import io
import os
import re
import sys
import tempfile
import unittest
from base64 import b64decode
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, '..'), HERE]
import mac_print_check as mpc  # noqa: E402
import print_check as pc  # noqa: E402
from print_cards import lines_of, pages_of  # noqa: E402
from printed_pdf import quartz, quartz_pdf  # noqa: E402

ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
SAVED = {b'NMEA': b'OXT check one', b'OSXS': b'<plist>settings</plist>', b'OSXP': b'<plist>paper</plist>'}
STEPS = mpc.steps(SAVED)


def printed(what, **changes):
    """The file of a job as it should be, or with changes (print_cards.pages_of)."""
    pages, title = pages_of(what, quartz, **changes)
    return quartz_pdf(pages, title=title)


def job(name):
    return next(x for x in mpc.JOBS if x['name'] == name)


def queued(what, **told):
    """A job that the printer has, as CUPS says it, or with another setting."""
    says = {'job-name': pc.TITLE % what['name'], 'copies': '1', 'sides': 'one-sided', 'media': 'Letter'}
    return dict(says, **dict(what['told'], **told)), printed(what, cards=what['printed'])


def saved_in(steps):
    """The settings that the steps have in them, by their parts."""
    return [pc.settings_parts(b64decode(x)) for x in re.findall(r'base64Decode\("(.*?)"\)', str(steps))]


class JudgeTest(unittest.TestCase):
    """What the check makes of the script's lines, of the files and of the printers."""

    def setUp(self):
        self.lines = lines_of(mpc.JOBS, STEPS, mpc.ONE)
        self.files = {x['name']: printed(x) for x in mpc.JOBS if x['pages']}
        self.queue = [queued(x) for x in mpc.PRINTED if x['printed']]

    def judge(self):
        return mpc.judge(self.lines, self.files, mpc.JOBS, STEPS, self.queue)

    def failed(self):
        return {what: detail for ok, what, detail in self.judge() if not ok}

    def test_what_is_as_it_should_be_passes(self):
        self.assertEqual(self.failed(), {})
        # (a check for each job, for the words, for each job at the printer, for all of
        # those together, for each step, and for the end)
        self.assertEqual(len(self.judge()), len(mpc.JOBS) + 1 + len(mpc.PRINTED) + 1 + len(STEPS) + 1)

    def test_a_run_without_printers(self):
        lines = lines_of(mpc.WITHOUT, mpc.WITHOUT_STEPS, '')
        files = {x['name']: printed(x) for x in mpc.WITHOUT if x['pages']}
        self.assertEqual([x for x in mpc.judge(lines, files, mpc.WITHOUT, mpc.WITHOUT_STEPS) if not x[0]], [])
        lines = [x.replace('[<>]', '[< >]').replace('|printing failed,printing failed,', '|,,') for x in lines]
        self.assertEqual([x[1] for x in mpc.judge(lines, files, mpc.WITHOUT, mpc.WITHOUT_STEPS) if not x[0]],
                         ['no printer', 'its name is empty'])

    def test_a_file_that_the_next_job_has_replaced(self):
        self.files['after a file'] = printed(job('after a file'), cards=[2, 3])
        self.queue = self.queue[1:]
        self.assertEqual(self.failed(), {
            'after a file': 'the cards on its pages are [2, 3], not [1]',
            'after a file, at the printer': 'it has 0 jobs of that',
            'nothing else comes to a printer': 'they have %s' % [x[0]['job-name'] for x in self.queue]})

    def test_what_should_not_come_to_a_printer(self):
        for name, data in (('nothing for it', printed(job('A4'))), ('cancelled for it', b''), ('no such folder', b'')):
            self.setUp()
            self.queue.append(({'job-name': pc.TITLE % name}, data))
            expected = ['nothing else comes to a printer']
            if name != 'no such folder':
                expected.insert(0, name + ', at the printer')
            self.assertEqual(list(self.failed()), expected)

    def test_what_the_printer_is_told(self):
        for name, key, value in (('on both sides', 'copies', '1'), ('on both sides', 'sides', 'one-sided'),
                                 ('on both sides', 'collate', 'false'), ('on a sheet of A4', 'media', 'Letter'),
                                 ('without colours', 'ColorModel', 'RGB'), ('after a file', 'copies', '2')):
            self.setUp()
            at = [x['name'] for x in mpc.PRINTED if x['printed']].index(name)
            self.queue[at] = queued(job(name), **{key: value})
            found = self.failed()
            self.assertEqual(list(found), [name + ', at the printer'])
            self.assertIn('its %s is %s, not ' % (key, value), found[name + ', at the printer'])

    def test_the_pages_at_the_printer(self):
        at = [x['name'] for x in mpc.PRINTED if x['printed']].index('without colours')
        told = self.queue[at][0]
        for data, detail in (
                (printed(job('without colours'), cards=[1], colours=True), 'page 1 has the colours'),
                (printed(job('without colours'), cards=[1, 1]), 'the cards on its pages are [1, 1], not [1]'),
                (b'', 'its file could not be read')):
            self.queue[at] = (told, data)
            found = self.failed()
            self.assertEqual(list(found), ['without colours, at the printer'])
            self.assertIn(detail, found['without colours, at the printer'])

    def test_a_job_that_was_not_printed(self):
        self.lines = [x for x in self.lines if not x.startswith('JOB on both sides|')]
        self.assertEqual(self.failed(), {'on both sides': 'it was not printed',
                                         'on both sides, at the printer': 'it was not printed'})

    def test_each_answer_is_looked_at(self):
        # (as they were before: the default printer for the one that was saved, a dialog
        # that does not start with what is set, and settings that are lost in it)
        said = [i for i, x in enumerate(self.lines) if x.startswith('ANSWER')]
        for i, answer in (
                (0, '[Drukarka z\u0142o] 612,792 portrait|72,72,72,72|3 true|true|all|device'),
                (3, '[,Drukarka z\u0142o,collate,copies] 612,792 portrait|72,72,72,72|1 true|true|all|device'),
                (6, '[] 595,842 landscape|72,72,72,72|3 true|true|all|device'),
                (9, '[] 595,842 landscape|72,72,72,72|3 true|true|all|device')):
            self.setUp()
            self.lines[said[i]] = 'ANSWER ' + answer
            self.assertEqual(list(self.failed()), [STEPS[i][0]])


class StepsTest(unittest.TestCase):
    def test_the_older_form_of_settings_ends_a_name_with_a_null(self):
        self.assertEqual([x[b'NMEA'] for x in saved_in(STEPS)],
                         [b'OXT check one\0', b' \0', b'No such printer', b'No such printer'])

    def test_what_the_engine_has_saved_is_in_three_of_them(self):
        rest = [{name: x[name] for name in x if name != b'NMEA'} for x in saved_in(STEPS)]
        self.assertEqual(rest, [{name: SAVED[name] for name in (b'OSXS', b'OSXP')}] * 3 + [{}])

    def test_a_dialog_is_closed_once_and_last(self):
        for what, title, _, actions, _ in STEPS:
            closes = [x in (mpc.RETURN, mpc.ESCAPE, mpc.OK) for x in actions]
            self.assertEqual(closes, [False] * (len(actions) - 1) + [True] if title else [], what)

    def test_only_its_own_printers_are_used(self):
        used = re.findall(r'set the printerName to "(.*?)"', pc.steps_text(mpc.JOBS, STEPS))
        self.assertEqual(set(used), {mpc.ONE, mpc.TWO, 'No such printer'})
        # what is not for a file is for the printer that keeps it
        for what in mpc.JOBS:
            if '"device"' in what['sets']:
                self.assertTrue(what['sets'].startswith('set the printerName to "%s"; ' % mpc.TWO), what['name'])


class MacTest(unittest.TestCase):
    """What is done with other programs, with osascript and those of CUPS replaced."""

    def script(self, status, said):
        return mock.patch.object(mpc.subprocess, 'run', return_value=mock.Mock(returncode=status, stdout=said))

    def test_a_dialog_is_found_by_its_title(self):
        with self.script(0, b'254 301 531 408\n') as ran:
            self.assertEqual(mpc.Mac().dialog(7, 'Print'), [254, 301, 531, 408])
        self.assertEqual(ran.call_args[0][0][-2:], ['7', 'Print'])
        with self.script(1, b''):
            self.assertIsNone(mpc.Mac().dialog(7, 'Print'))

    def test_what_is_done_in_it(self):
        for action, last in ((mpc.RETURN, ['36']), ('2', ['2']), (mpc.OK, ['794', '370'])):
            with self.script(0, b'') as ran:
                self.assertTrue(mpc.Mac().use([178, 129, 668, 271], action))
            self.assertEqual(ran.call_args[0][0][5:], last)
            self.assertEqual(ran.call_args[0][0][2], 'AppleScript' if action == '2' else 'JavaScript')

    def test_the_jobs_of_the_printers(self):
        said = ('"job.test":\n    job    [PASS]\n        attributes-charset (charset) = utf-8\n'
                '        copies (integer) = 2\n        job-name (nameWithoutLanguage) = The title of a job ?\n'
                '        sides (keyword) = one-sided\n')
        answers = {'lpstat': b'OXT_Two-10   runner   1024   Sat\nOXT_Two-9   runner   2048   Sat\n',
                   'ipptool': said.encode()}

        def command(*words, must=True):
            return answers.get(words[0], words[-1].encode())
        with tempfile.TemporaryDirectory() as tmp:
            with mock.patch.object(mpc, 'command', command):
                jobs = mpc.queued(tmp)
            self.assertEqual(sorted(os.listdir(tmp)), ['job.test'] + ['printed %s' % x for x in (
                '10.pdf', '10.txt', '9.pdf', '9.txt')])
        self.assertEqual([x[1] for x in jobs], [b'/var/spool/cups/d00009-001', b'/var/spool/cups/d00010-001'])
        self.assertEqual(jobs[0][0], {'attributes-charset': 'utf-8', 'copies': '2', 'job-name': 'The title of a job ?',
                                      'sides': 'one-sided'})

    def run_main(self, *args, platform='darwin'):
        with mock.patch.object(sys, 'platform', platform), contextlib.redirect_stdout(io.StringIO()) as out:
            status = mpc.main(['--engine', sys.executable] + list(args))
        return status, out.getvalue()

    def test_it_is_for_a_mac_only(self):
        self.assertEqual(self.run_main(platform='linux'), (0, 'This check is for a Mac only\n'))

    def test_a_mac_with_a_printer_is_refused(self):
        with mock.patch.object(mpc, 'command', return_value=b'device for EPSON: usb://EPSON\n') as command:
            status, out = self.run_main()
        self.assertEqual((status, out[:36], command.call_count), (1, 'FAIL this Mac has a printer already,', 1))

    def test_the_printers_are_there_for_the_run_alone(self):
        # also when one can't be added
        for problem in (None, 'cupsdisable'):
            done, ran = [], []

            def command(*words, must=True):
                done.append(' '.join(words))
                if problem in words:
                    raise OSError
                return b''

            def run_script(engine, out, jobs, steps, desk, **printers):
                done.append('run %s' % sorted(printers.items()))
                for meanwhile in [x[3] for x in steps if callable(x[3])]:
                    meanwhile()
                if steps == mpc.FIRST_STEPS:
                    with open(os.path.join(out, 'settings'), 'wb') as f:
                        f.write(b64decode(pc.saved_settings(*SAVED.items())[14:-2]))
                ran.append(steps)
                return [], []
            with mock.patch.object(mpc, 'command', command), mock.patch.object(mpc, 'run_script', run_script):
                if problem:
                    self.assertRaises(OSError, self.run_main)
                else:
                    self.assertEqual(self.run_main()[0], 1)
            # the first run is without them, and they are added in the second
            self.assertEqual(done[:3], ['lpstat -v', 'run []', "run [('printer', 'Drukarka z\u0142o')]"])
            self.assertEqual(done[3:5], [
                'sudo lpadmin -p OXT_One -D OXT check one -E -v socket://127.0.0.1:9 -P ' + mpc.PPD,
                'sudo lpadmin -p OXT_Two -D Drukarka z\u0142o -E -v socket://127.0.0.1:9 -P ' + mpc.PPD])
            self.assertEqual(done[5:7], ['sudo lpadmin -d OXT_Two', 'sudo cupsdisable OXT_Two'])
            self.assertEqual(done[-4:], ['sudo cancel -a -x OXT_One', 'sudo lpadmin -x OXT_One',
                                         'sudo cancel -a -x OXT_Two', 'sudo lpadmin -x OXT_Two'])
            self.assertEqual(done[7:-4], [] if problem else [
                "run [('more', 'Drukarka z\u0142o'), ('printer', 'OXT check one'), ('queue', 'Drukarka z\u0142o')]",
                'lpstat -o'])
            # what the first of them saves is in the steps of the other
            self.assertEqual(ran, [mpc.WITHOUT_STEPS] + ([] if problem else [mpc.FIRST_STEPS, STEPS]))

    def test_the_mac_builds_run_it(self):
        with open(os.path.join(ROOT, '.github', 'workflows', 'build-macos.yml'), encoding='utf-8') as f:
            workflow = f.read()
        step = workflow[workflow.index('- name: Print and print dialogs'):]
        step = step[:step.index('\n      - name: ', 10)]
        self.assertIn('python3 tools/ci/mac_print_check.py --engine', step)
        self.assertIn('if: ${{ !cancelled() }}', step)
        self.assertNotIn('continue-on-error', step)


if __name__ == '__main__':
    unittest.main()
