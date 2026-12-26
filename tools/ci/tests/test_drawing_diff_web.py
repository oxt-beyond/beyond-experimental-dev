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

"""tools/ci/drawing_diff_web.py: that what the page's console says becomes
a run's folder exactly as the desktop run writes one, that anything it
cannot read makes the folder not a run (never a smaller run that passes),
and that the script and the workflow use what it gives them.

  python3 -m unittest discover -s tools/ci/tests
"""

import base64
import os
import shutil
import sys
import tempfile
import unittest

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, CI)

import drawing_diff  # noqa: E402
import drawing_diff_web  # noqa: E402

REPO = os.path.dirname(os.path.dirname(CI))
CASES = drawing_diff.MIN_CASES


def picture(width=8, height=6, colour=(200, 100, 50, 255), dots=()):
    """A PNG file's bytes: one colour, with other pixels at dots, a list of
    (x, y, rgba)."""
    rgba = bytearray(bytes(colour) * (width * height))
    for x, y, value in dots:
        rgba[(y * width + x) * 4:(y * width + x) * 4 + 4] = bytes(value)
    return drawing_diff.write_png(width, height, bytes(rgba))


class Console(unittest.TestCase):
    def setUp(self):
        self.work = tempfile.mkdtemp(prefix='oxt-drawing-diff-web-test-')

    def tearDown(self):
        shutil.rmtree(self.work, ignore_errors=True)

    def said(self, change=None, cases=CASES, done=True):
        """What a whole run says, as a Collected; change(lines) may alter
        the console's lines before they are read."""
        lines = ['DRAWING LOG INFO platform=HTML5 version=9.7.1', 'DRAWING LOG INFO fonts loaded: 7']
        for i in range(cases):
            case = 'case-%03d' % i
            lines.append('DRAWING M %s formattedWidth %d' % (case, 100 + i))
            lines.append('DRAWING M %s formattedText two words' % case)
            lines.append('DRAWING PNG %s %s' % (case, base64.b64encode(picture()).decode('ascii')))
        if done:
            lines.append('DRAWING LOG DONE %d 0' % cases)
        if change:
            change(lines)
        collected = drawing_diff_web.Collected()
        for line in lines:
            collected.line(line)
        return collected

    def folder(self, collected, name='run'):
        out = os.path.join(self.work, name)
        collected.write(out)
        return out

    def test_a_whole_run_is_a_run_the_comparison_reads(self):
        collected = self.said()
        self.assertTrue(collected.finished())
        metrics, pictures, info, pdfs = drawing_diff.read_run(self.folder(collected))
        self.assertEqual(len(pictures), CASES)
        self.assertEqual(metrics[('case-003', 'formattedWidth')], '103')
        # a value keeps its spaces
        self.assertEqual(metrics[('case-003', 'formattedText')], 'two words')
        self.assertEqual(info[0], 'INFO platform=HTML5 version=9.7.1')
        # (the page makes the PDFs there, not the engine)
        self.assertEqual(pdfs, {})
        with open(pictures['case-000'], 'rb') as f:
            self.assertEqual(f.read(), picture())

    def test_two_runs_alike_compare_the_same_and_a_pixel_shows(self):
        a = drawing_diff.read_run(self.folder(self.said(), 'a'))
        b = drawing_diff.read_run(self.folder(self.said(), 'b'))
        self.assertEqual(drawing_diff.compare_runs(a, b, None), [])

        def one_pixel(lines):
            other = picture(dots=[(1, 1, (0, 0, 0, 255))])
            at = [i for i, x in enumerate(lines) if x.startswith('DRAWING PNG case-007 ')][0]
            lines[at] = 'DRAWING PNG case-007 ' + base64.b64encode(other).decode('ascii')
        c = drawing_diff.read_run(self.folder(self.said(one_pixel), 'c'))
        found = drawing_diff.compare_runs(a, c, None)
        self.assertEqual([(kind, case) for kind, case, _ in found], [('pixels', 'case-007')])

    def test_text_beyond_ascii_comes_back_as_text(self):
        # the engine writes UTF-8 and the console shows each byte as a
        # character
        word = 'مرحبا'
        collected = drawing_diff_web.Collected()
        collected.line('DRAWING M case-000 formattedText ' + word.encode('utf-8').decode('latin-1'))
        self.assertEqual(collected.metrics, ['M case-000 formattedText ' + word])
        # and a line that is already text stays as it is
        collected.line('DRAWING M case-001 formattedText ' + word)
        self.assertEqual(collected.metrics[1], 'M case-001 formattedText ' + word)

    def test_what_else_the_console_says_is_kept_and_is_not_a_result(self):
        collected = self.said(lambda lines: lines.insert(3, 'a warning of the page'))
        self.assertEqual(collected.other, ['a warning of the page'])
        out = self.folder(collected)
        drawing_diff.read_run(out)
        with open(os.path.join(out, 'engine-output.txt'), encoding='utf-8') as f:
            self.assertEqual(f.read(), 'a warning of the page\n')

    def refused(self, change=None, **kwargs):
        collected = self.said(change, **kwargs)
        with self.assertRaises(drawing_diff.NotARun) as caught:
            drawing_diff.read_run(self.folder(collected))
        return str(caught.exception)

    def test_a_run_that_did_not_finish_is_not_a_run(self):
        self.assertFalse(self.said(done=False).finished())
        self.assertIn('did not finish', self.refused(done=False))

    def test_a_picture_that_is_missing_is_not_a_smaller_run(self):
        def drop(lines):
            del lines[[i for i, x in enumerate(lines) if x.startswith('DRAWING PNG case-005 ')][0]]
        self.assertIn('%d pictures' % (CASES - 1), self.refused(drop))

    def test_a_picture_that_cannot_be_read_is_an_error(self):
        def cut(lines):
            at = [i for i, x in enumerate(lines) if x.startswith('DRAWING PNG case-005 ')][0]
            lines[at] = lines[at][:-7]
        self.assertIn('case-005', self.refused(cut))

        def not_a_png(lines):
            at = [i for i, x in enumerate(lines) if x.startswith('DRAWING PNG case-005 ')][0]
            lines[at] = 'DRAWING PNG case-005 ' + base64.b64encode(b'<html>').decode('ascii')
        self.assertIn('case-005 is not a PNG', self.refused(not_a_png))

    def test_a_picture_twice_or_under_a_path_is_an_error(self):
        def twice(lines):
            lines.insert(5, [x for x in lines if x.startswith('DRAWING PNG case-000 ')][0])
        self.assertIn('case-000 came twice', self.refused(twice))

        def path(lines):
            lines.insert(5, 'DRAWING PNG ../outside ' + base64.b64encode(picture()).decode('ascii'))
        self.assertIn('a picture with the name', self.refused(path))
        self.assertFalse(os.path.exists(os.path.join(self.work, 'outside.png')))

    def test_a_line_of_no_kind_is_an_error(self):
        self.assertIn('none of LOG, M and PNG', self.refused(lambda lines: lines.insert(2, 'DRAWING WHAT is this')))

    def test_an_engine_that_stopped_is_an_error(self):
        collected = self.said()
        collected.crash = 'RuntimeError: unreachable'
        with self.assertRaises(drawing_diff.NotARun) as caught:
            drawing_diff.read_run(self.folder(collected))
        self.assertIn('the engine stopped', str(caught.exception))

    def test_the_scripts_own_error_ends_the_wait(self):
        collected = drawing_diff_web.Collected()
        collected.line('DRAWING LOG ERROR 348,10,2')
        self.assertTrue(collected.finished())


class Files(unittest.TestCase):
    def setUp(self):
        with open(drawing_diff.SCRIPT, encoding='utf-8') as f:
            self.script = f.read()

    def test_the_fonts_go_in_the_order_the_desktop_loads_them(self):
        files = drawing_diff_web.font_files()
        self.assertEqual(len(files), len(drawing_diff.FONTS))
        names = [name for name, _ in files]
        # the script sorts the names: they must sort into FONTS' order
        self.assertEqual(names, sorted(names))
        for (name, path), font in zip(files, drawing_diff.FONTS):
            self.assertTrue(name.startswith('boot/standalone/drawing-fonts/'))
            self.assertTrue(name.endswith(os.path.basename(font)))
            # with the engine's slashes on Windows too
            self.assertNotIn('\\', path)
            self.assertEqual(os.path.normpath(path), os.path.join(REPO, *font.split('/')))

    def test_the_script_writes_what_this_reads(self):
        for text in ('webLine "DRAWING LOG" && pText', 'webLine "DRAWING M" && pCase && pName && pValue',
                     'webLine "DRAWING PNG" && pCase && tPicture', '"/drawing-fonts"', 'sort lines of tFiles',
                     'the platform is "HTML5"'):
            self.assertIn(text, self.script)
        # the picture on one line
        self.assertIn('replace return with empty in tPicture', self.script)

    def test_the_linux_build_runs_it_against_the_newest_release(self):
        with open(os.path.join(REPO, '.github', 'workflows', 'build-linux.yml'), encoding='utf-8') as f:
            workflow = f.read()
        step = workflow[workflow.index('- name: Drawing diff of the web engine with the newest release'):]
        step = step[:step.index('\n      - name: ', 10)]
        self.assertRegex(step, r'drawing_diff_web\.py check --old "\$old" \\\n\s+--new "\$RUNNER_TEMP/web-runtime"')
        self.assertIn('--engine "$bin_dir/linux-$ARCH-bin/LiveCode-Community"', step)
        # the Python that has Playwright
        self.assertIn('"$RUNNER_TEMP/playwright/bin/python" tools/ci/drawing_diff_web.py', step)
        # a difference fails the job, and so does no release to compare with
        self.assertNotIn('continue-on-error', step)
        self.assertNotIn('|| true', step)
        self.assertIn('no release of $DRAWING_BASE_REPO with a Linux package', step)
        self.assertIn("matrix.arch == 'x86_64'", step)
        self.assertIn('--out "$RUNNER_TEMP/logs/drawing-diff-web"', step)
        # after the step that installs Playwright's Chromium
        self.assertLess(workflow.index('--playwright "$RUNNER_TEMP/playwright/bin/python" chromium'),
                        workflow.index('- name: Drawing diff of the web engine with the newest release'))


if __name__ == '__main__':
    unittest.main()
