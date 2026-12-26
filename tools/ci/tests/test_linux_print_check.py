#!/usr/bin/env python3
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

"""tools/ci/linux_print_check.py: how it judges what a script got from GTK's
print dialogs, that its keys answer what the script opens, that it runs the
engine's tests of a printer, and that each Linux workflow runs it.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..'))
import linux_print_check as lpc  # noqa: E402

ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))


def failed(results):
    return [what for ok, what, _ in results if not ok]


LINES = '''\
DIALOG Printer setup
ANSWER [] 2-3|2|file:/tmp/a/output.pdf
PRINTED [] /tmp/a/output.pdf.printed
DIALOG Printer setup
ANSWER [] all|2|file:/tmp/a/output.pdf
DIALOG Printer setup
ANSWER [Cancel] all|2|file:/tmp/a/output.pdf
DIALOG Page setup dialog
ANSWER [] 595,842|landscape
DIALOG Page setup dialog
ANSWER [] 595,842|portrait
DIALOG Page setup dialog
ANSWER [Cancel] 595,842|portrait
READY'''.splitlines()


class VerdictTest(unittest.TestCase):
    """What the check makes of the lines that its script writes."""

    def test_as_it_should_be(self):
        self.assertEqual(failed(lpc.verdict(LINES, 2)), [])

    def test_each_answer_counts(self):
        for i, (what, answer) in enumerate(lpc.ANSWERS):
            at = [n for n, line in enumerate(LINES) if line.startswith('ANSWER')][i]
            # The answers of LiveCode's engine, and one that never came
            for line in (['ANSWER [] all|1|device' if i < 3 else 'ANSWER [] 595,841|portrait'], []):
                results = lpc.verdict(LINES[:at] + line + LINES[at + 1:], 2)
                self.assertIn(what, failed(results))
            if i == len(lpc.ANSWERS) - 1:
                self.assertIn('it is not answered, not %s' % answer, [detail for ok, _, detail in results if not ok])

    def test_what_is_printed_after_it(self):
        what = ['two pages of the four are printed to the file']
        for pages in (None, 1, 4):
            self.assertEqual(failed(lpc.verdict(LINES, pages)), what)
        said = [line.replace('PRINTED []', 'PRINTED [printing failed]') for line in LINES]
        self.assertEqual(failed(lpc.verdict(said, 2)), what)


class EngineTest(unittest.TestCase):
    def test_an_engine_has_its_pdf_library_beside_it(self):
        with tempfile.TemporaryDirectory() as folder, tempfile.TemporaryDirectory() as work:
            engine = os.path.join(folder, 'Standalone')
            os.makedirs(os.path.join(folder, 'Support'))
            for path in (engine, os.path.join(folder, 'Support', lpc.PDF_LIBRARY)):
                with open(path, 'w', encoding='utf-8') as f:
                    f.write(os.path.basename(path))
            copy = lpc.with_pdf_library(engine, work)
            self.assertEqual(copy, os.path.join(work, 'engine', 'Standalone'))
            self.assertEqual(sorted(os.listdir(os.path.dirname(copy))), ['Standalone', lpc.PDF_LIBRARY])
            # A build's output has it there already
            self.assertEqual(lpc.with_pdf_library(copy, folder), copy)
            os.remove(os.path.join(work, 'engine', lpc.PDF_LIBRARY))
            self.assertRaises(RuntimeError, lpc.with_pdf_library, copy, folder)


@unittest.skipIf(sys.platform == 'win32', 'what stands in for the engine is a shell script')
class PrinterTest(unittest.TestCase):
    def test_every_test_of_a_printer_runs_and_counts(self):
        with open(os.path.join(lpc.TESTS, *lpc.PRINTER_TESTS.split('/')), encoding='utf-8') as f:
            tests = re.findall(r'(?m)^on (Test\w+)', f.read())
        tests = [name for name in tests if name not in ('TestSetup', 'TestTeardown')]
        self.assertGreater(len(tests), 5)
        with tempfile.TemporaryDirectory() as folder:
            engine = os.path.join(folder, 'engine')
            with open(engine, 'w', encoding='utf-8') as f:
                f.write('#!/bin/sh\necho "ok - script compiles"\ncase $2:$4 in\n'
                        'invoke:%s) echo "not ok - the title"; echo "# expected: a" ;;\n'
                        'invoke:%s) echo "ok # SKIP test requires ui" ;;\n'
                        'invoke:%s) echo "ok - printing works"; exit 3 ;;\n'
                        'invoke:*) echo "ok - $DISPLAY" ;;\nesac\n' % tuple(tests[:3]))
            os.chmod(engine, 0o755)
            results = lpc.printer_tests(engine, dict(os.environ, DISPLAY=':9'))
        self.assertEqual([what for _, what, _ in results], ['linux-printer: ' + name for name in tests])
        self.assertEqual(failed(results), ['linux-printer: ' + name for name in tests[:3]])
        self.assertEqual([detail for ok, _, detail in results if not ok][:2],
                         ['not ok - the title | # expected: a', 'ok # SKIP test requires ui'])


class ScriptTest(unittest.TestCase):
    """What the check has in common with its stack and with the engine."""

    def test_the_stack_opens_what_is_answered(self):
        self.assertEqual(len(lpc.KEYS), len(lpc.ANSWERS))
        with open(lpc.SCRIPT, encoding='utf-8') as f:
            script = f.read()
        titles = re.findall(r'logLine "DIALOG ([^"]*)"', script)
        self.assertEqual(titles, ['Printer setup', 'Page setup dialog'])
        self.assertEqual(script.count('repeat with i = 1 to %d\n' % (len(lpc.KEYS) // 2)), 2)
        with open(os.path.join(ROOT, 'engine', 'src', 'lnxans.cpp'), encoding='utf-8') as f:
            engine = f.read()
        for title in titles:
            self.assertRegex(engine, r'_dialog_new *\( *"%s"' % title)


class WorkflowTest(unittest.TestCase):
    def test_each_linux_build_runs_the_check(self):
        folder = os.path.join(ROOT, '.github', 'workflows')
        builds = [name for name in ('build-linux.yml', 'linux-gtk3.yml') if os.path.isfile(os.path.join(folder, name))]
        self.assertIn('build-linux.yml', builds)
        for name in builds:
            with open(os.path.join(folder, name), encoding='utf-8') as f:
                self.assertTrue('tools/ci/linux_print_check.py' in f.read(), name)


if __name__ == '__main__':
    unittest.main()
