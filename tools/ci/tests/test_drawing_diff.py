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

"""tools/ci/drawing_diff.py: what it calls the same and what it calls a
difference, from two folders as the engine's script writes them; what it
refuses as not a whole run; how it runs an engine on each system; and that
the script, the font list and the Python agree.

A gate that cannot see a difference still prints "the same", so every kind
of difference has a pair of runs here that has it: one measurement, one
pixel by one level, a picture's size, a case one engine did not make.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, CI)

import drawing_diff  # noqa: E402

REPO = os.path.dirname(os.path.dirname(CI))
CASES = drawing_diff.MIN_CASES


def picture(width=8, height=6, colour=(200, 100, 50, 255), dots=()):
    """A PNG file's bytes: one colour, with other pixels at dots, a list of
    (x, y, rgba)."""
    rgba = bytearray(bytes(colour) * (width * height))
    for x, y, value in dots:
        rgba[(y * width + x) * 4:(y * width + x) * 4 + 4] = bytes(value)
    return drawing_diff.write_png(width, height, bytes(rgba))


class Folders(unittest.TestCase):
    def setUp(self):
        self.work = tempfile.mkdtemp(prefix='oxt-drawing-diff-test-')

    def tearDown(self):
        shutil.rmtree(self.work, ignore_errors=True)

    def make(self, name, metrics=None, pictures=None, log=None, cases=CASES):
        """A run's folder: cases pictures named case-000 onward and two
        measurements of each, then what the arguments change. metrics maps
        (case, property) to a value, or to None to leave it out; pictures
        maps a case to a file's bytes, or to None to leave it out."""
        folder = os.path.join(self.work, name)
        os.makedirs(folder)
        all_metrics, all_pictures = {}, {}
        for i in range(cases):
            case = 'case-%03d' % i
            all_metrics[(case, 'formattedWidth')] = str(100 + i)
            all_metrics[(case, 'wordRects')] = '1,2,3,4;5,6,7,8;'
            all_pictures[case] = picture()
        all_metrics.update(metrics or {})
        all_pictures.update(pictures or {})
        all_pictures = {k: v for k, v in all_pictures.items() if v is not None}
        with open(os.path.join(folder, 'metrics.txt'), 'w', encoding='utf-8') as f:
            for (case, prop), value in all_metrics.items():
                if value is not None:
                    f.write('M %s %s %s\n' % (case, prop, value))
        for case, data in all_pictures.items():
            with open(os.path.join(folder, case + '.png'), 'wb') as f:
                f.write(data)
        if log is None:
            log = ['INFO platform=Linux version=9.7.1', 'INFO fonts loaded: 7', 'DONE %d' % len(all_pictures)]
        with open(os.path.join(folder, 'log.txt'), 'w', encoding='utf-8') as f:
            f.write('\n'.join(log) + '\n')
        return folder


class Runs(Folders):
    def compare(self, old, new, report=None):
        return drawing_diff.compare_runs(drawing_diff.read_run(old), drawing_diff.read_run(new), report)

    # ------------------------------------------------------------ the same

    def test_two_runs_alike_are_the_same(self):
        self.assertEqual(self.compare(self.make('old'), self.make('new')), [])
        self.assertEqual(drawing_diff.main(['compare', self.make('a'), self.make('b')]), drawing_diff.SAME)

    def test_the_same_pixels_packed_another_way_are_the_same(self):
        # A PNG written with another filter or compression is another file
        # of the same picture
        import struct
        import zlib
        width, height = 8, 6
        raw = b''.join(b'\x00' + bytes((200, 100, 50)) * width for _ in range(height))

        def chunk(kind, body):
            return struct.pack('>I', len(body)) + kind + body + struct.pack('>I', zlib.crc32(kind + body) & 0xffffffff)
        rgb = (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0)) +
               chunk(b'IDAT', zlib.compress(raw, 1)) + chunk(b'IEND', b''))
        self.assertNotEqual(rgb, picture())
        self.assertEqual(self.compare(self.make('old'), self.make('new', pictures={'case-003': rgb})), [])

    # -------------------------------------------------------- differences

    def test_one_measurement_is_a_difference(self):
        new = self.make('new', metrics={('case-007', 'formattedWidth'): '108'})
        found = self.compare(self.make('old'), new)
        self.assertEqual(found, [('metric', 'case-007', 'formattedWidth was 107 and is 108')])
        self.assertEqual(drawing_diff.main(['compare', os.path.join(self.work, 'old'), new]), drawing_diff.DIFFERENT)

    def test_one_word_one_pixel_along_is_a_difference(self):
        new = self.make('new', metrics={('case-000', 'wordRects'): '1,2,3,4;5,6,8,8;'})
        found = self.compare(self.make('old'), new)
        self.assertEqual([x[:2] for x in found], [('metric', 'case-000')])

    def test_one_pixel_by_one_level_is_a_difference(self):
        new = self.make('new', pictures={'case-010': picture(dots=[(5, 2, (200, 101, 50, 255))])})
        report = os.path.join(self.work, 'report')
        found = self.compare(self.make('old'), new, report)
        self.assertEqual(len(found), 1)
        kind, case, text = found[0]
        self.assertEqual((kind, case), ('pixels', 'case-010'))
        self.assertIn('1 pixels differ', text)
        self.assertIn('by up to 1 of 255', text)
        self.assertIn('within 5,2,6,3', text)
        # the pictures to look at: the two, and where they differ in red
        for suffix in ('.old.png', '.new.png', '.where.png'):
            self.assertTrue(os.path.isfile(os.path.join(report, 'case-010' + suffix)), suffix)
        with open(os.path.join(report, 'case-010.where.png'), 'rb') as f:
            width, height, rgba = drawing_diff.read_png(f.read())
        self.assertEqual(rgba[(2 * width + 5) * 4:(2 * width + 5) * 4 + 4], b'\xff\x00\x00\xff')
        self.assertNotEqual(rgba[:4], b'\xff\x00\x00\xff')

    def test_alpha_alone_is_a_difference(self):
        new = self.make('new', pictures={'case-001': picture(dots=[(0, 0, (200, 100, 50, 254))])})
        self.assertEqual([x[:2] for x in self.compare(self.make('old'), new)], [('pixels', 'case-001')])

    def test_another_size_is_a_difference(self):
        new = self.make('new', pictures={'case-002': picture(width=9)})
        found = self.compare(self.make('old'), new)
        self.assertEqual(found, [('pixels', 'case-002', 'the pictures are 8x6 and 9x6')])

    def test_a_case_only_one_engine_made_is_a_difference(self):
        new = self.make('new', pictures={'extra': picture()}, metrics={('extra', 'formattedWidth'): '5'})
        found = self.compare(self.make('old'), new)
        self.assertEqual(sorted(found), [('cases', 'extra', 'formattedWidth is measured by the new engine only'),
                                         ('cases', 'extra', 'its picture is made by the new engine only')])
        found = self.compare(new, os.path.join(self.work, 'old'))
        self.assertEqual(sorted(found), [('cases', 'extra', 'formattedWidth is measured by the old engine only'),
                                         ('cases', 'extra', 'its picture is made by the old engine only')])

    def test_a_measurement_only_one_engine_made_is_a_difference(self):
        new = self.make('new', metrics={('case-004', 'wordRects'): None})
        self.assertEqual(self.compare(self.make('old'), new),
                         [('cases', 'case-004', 'wordRects is measured by the old engine only')])

    def test_a_picture_that_is_not_one_is_a_difference(self):
        new = self.make('new', pictures={'case-005': b'not a picture'})
        found = self.compare(self.make('old'), new)
        self.assertEqual([x[:2] for x in found], [('pixels', 'case-005')])
        self.assertIn('could not be read', found[0][2])

    def test_the_report_says_which_stop_the_work(self):
        new = self.make('new', metrics={('case-007', 'formattedWidth'): '108'},
                        pictures={'case-010': picture(dots=[(5, 2, (0, 0, 0, 255))])})
        lines = drawing_diff.describe(self.compare(self.make('old'), new))
        self.assertIn('1 measurement(s) a script can read differ', lines[0])
        self.assertIn('These stop the work', lines[0])
        self.assertTrue(any(x.startswith('1 picture(s) differ') for x in lines))
        self.assertEqual(drawing_diff.describe([])[0][:8], 'The same')

    # ---------------------------------------------------- not a whole run

    def refused(self, folder):
        with self.assertRaises(drawing_diff.NotARun) as caught:
            drawing_diff.read_run(folder)
        return str(caught.exception)

    def test_a_run_that_did_not_finish_is_refused(self):
        folder = self.make('old', log=['INFO platform=Linux'])
        self.assertIn('did not finish', self.refused(folder))
        self.assertEqual(drawing_diff.main(['compare', folder, self.make('new')]), drawing_diff.BROKEN)

    def test_a_run_with_an_error_is_refused(self):
        folder = self.make('old', log=['ERROR 348,0,0', 'DONE %d' % CASES])
        self.assertIn('ERROR 348', self.refused(folder))

    def test_a_run_with_a_picture_missing_is_refused(self):
        # DONE counts the cases; a picture that was not written is not a
        # case the other engine failed to make
        folder = self.make('old')
        os.remove(os.path.join(folder, 'case-000.png'))
        self.assertIn('%d cases and there are %d pictures' % (CASES, CASES - 1), self.refused(folder))

    def test_a_run_of_too_few_cases_is_refused(self):
        # Two runs that both stopped early agree with each other
        folder = self.make('old', cases=CASES - 1)
        self.assertIn('only %d cases' % (CASES - 1), self.refused(folder))

    def test_an_empty_folder_is_refused(self):
        folder = os.path.join(self.work, 'empty')
        os.makedirs(folder)
        self.assertIn('no log.txt', self.refused(folder))

    def test_no_measurements_is_refused(self):
        folder = self.make('old')
        open(os.path.join(folder, 'metrics.txt'), 'w').close()
        self.assertIn('metrics.txt is empty', self.refused(folder))

    def test_a_measurement_made_twice_is_refused(self):
        folder = self.make('old')
        with open(os.path.join(folder, 'metrics.txt'), 'a', encoding='utf-8') as f:
            f.write('M case-000 formattedWidth 1\n')
        self.assertIn('measured twice', self.refused(folder))


class OtherTheme(Folders):
    """--other-theme: two engines whose controls are drawn by two themes,
    the GTK 2 and the GTK 3 build. The theme draws case-010's left half and
    a control of it at 5,0,7,3; the rest is the engine's own drawing."""

    AREAS = '0,0,4,6;5,0,7,3'

    def setUp(self):
        super().setUp()
        # (the control has two colours in the old engine's picture)
        self.old = self.themed('old', [(5, 0, (9, 9, 9, 255))])

    def themed(self, name, dots, metrics=None, **others):
        themed = {('case-010', 'themedAreas'): self.AREAS}
        themed.update(metrics or {})
        return self.make(name, metrics=themed, pictures={'case-010': picture(dots=dots)}, **others)

    def compare(self, old, new, report=None, other_theme=True):
        return drawing_diff.compare_runs(drawing_diff.read_run(old), drawing_diff.read_run(new), report, other_theme)

    def test_pixels_in_the_areas_may_differ(self):
        new = self.themed('new', [(1, 1, (0, 0, 0, 255)), (3, 5, (1, 2, 3, 255)), (6, 2, (8, 8, 8, 255))])
        found = self.compare(self.old, new)
        self.assertEqual([x[:2] for x in found], [('theme', 'case-010')])
        self.assertEqual(drawing_diff.failing(found), [])
        self.assertEqual(drawing_diff.main(['compare', '--other-theme', self.old, new]), drawing_diff.SAME)
        text = '\n'.join(drawing_diff.describe(found))
        self.assertIn('1 picture(s) differ only where the desktop\'s theme draws', text)
        self.assertNotIn('These stop the work', text)

    def test_only_when_it_is_asked_for(self):
        new = self.themed('new', [(1, 1, (0, 0, 0, 255)), (5, 0, (9, 9, 9, 255))])
        self.assertEqual([x[:2] for x in self.compare(self.old, new, other_theme=False)], [('pixels', 'case-010')])
        self.assertEqual(drawing_diff.main(['compare', self.old, new]), drawing_diff.DIFFERENT)

    def test_one_pixel_beside_them_is_a_difference(self):
        # 4,1 is right of the left half, 7,0 right of the control, 5,3 below
        for i, (x, y) in enumerate(((4, 1), (7, 0), (5, 3))):
            new = self.themed('new%d' % i, [(1, 1, (0, 0, 0, 255)), (5, 0, (9, 9, 9, 255)), (x, y, (200, 101, 50, 255))])
            report = os.path.join(self.work, 'report%d' % i)
            found = self.compare(self.old, new, report)
            self.assertEqual([x[:2] for x in found], [('pixels', 'case-010')])
            # counted and shown without the theme's pixels
            self.assertIn('1 pixels differ', found[0][2])
            self.assertIn('within %d,%d,%d,%d' % (x, y, x + 1, y + 1), found[0][2])
            self.assertEqual(sorted(os.listdir(report)),
                             ['case-010.new.png', 'case-010.old.png', 'case-010.where.png'])
            self.assertEqual(drawing_diff.main(['compare', '--other-theme', self.old, new]), drawing_diff.DIFFERENT)

    def test_a_control_that_is_not_drawn_is_a_difference(self):
        new = self.themed('new', [])
        report = os.path.join(self.work, 'report')
        found = self.compare(self.old, new, report)
        self.assertEqual(found, [('pixels', 'case-010', 'nothing is drawn within 5,0,7,3 any more')])
        self.assertEqual(sorted(os.listdir(report)), ['case-010.new.png', 'case-010.old.png'])
        self.assertEqual(drawing_diff.main(['compare', '--other-theme', self.old, new]), drawing_diff.DIFFERENT)

    def test_a_measurement_still_stops_the_work(self):
        # and so does an area that is not the same in both
        new = self.themed('new', [(5, 0, (9, 9, 9, 255))], {('case-007', 'formattedWidth'): '108'})
        self.assertEqual([x[:2] for x in self.compare(self.old, new)], [('metric', 'case-007')])
        wider = self.themed('wider', [(5, 0, (9, 9, 9, 255))], {('case-010', 'themedAreas'): '0,0,5,6;5,0,7,3'})
        self.assertEqual([x[:2] for x in self.compare(self.old, wider)], [('metric', 'case-010')])

    def test_a_case_with_no_areas_is_compared_whole(self):
        new = self.themed('new', [(5, 0, (9, 9, 9, 255))])
        shutil.copyfile(os.path.join(new, 'case-010.png'), os.path.join(new, 'case-011.png'))
        self.assertEqual([x[:2] for x in self.compare(self.old, new)], [('pixels', 'case-011')])

    def test_another_size_is_a_difference(self):
        new = self.make('new', metrics={('case-010', 'themedAreas'): self.AREAS},
                        pictures={'case-010': picture(width=9)})
        self.assertEqual([x[:2] for x in self.compare(self.old, new)], [('pixels', 'case-010')])

    def test_an_area_may_reach_past_the_picture(self):
        # a long label's button does, on the left
        metrics = {('case-010', 'themedAreas'): '-3,-2,4,99;40,40,50,50'}
        old = self.themed('older', [], metrics)
        new = self.themed('new', [(0, 0, (0, 0, 0, 255)), (3, 5, (0, 0, 0, 255))], metrics)
        self.assertEqual([x[:2] for x in self.compare(old, new)], [('theme', 'case-010')])

    def test_an_area_that_is_not_one_is_refused(self):
        metrics = {('case-010', 'themedAreas'): '0,0,4'}
        old, new = self.themed('older', [], metrics), self.themed('new', [(0, 0, (0, 0, 0, 255))], metrics)
        self.assertEqual(drawing_diff.main(['compare', '--other-theme', old, new]), drawing_diff.BROKEN)


class Pictures(unittest.TestCase):
    def test_a_picture_reads_back_as_written(self):
        rgba = bytes(range(256)) * 3
        width, height = 16, 12
        self.assertEqual(drawing_diff.read_png(drawing_diff.write_png(width, height, rgba)), (width, height, rgba))

    def test_the_same_pictures_compare_as_none(self):
        a = drawing_diff.read_png(picture())
        self.assertIsNone(drawing_diff.compare_pixels(a, a))

    def test_the_box_holds_every_pixel_that_differs(self):
        a = drawing_diff.read_png(picture())
        b = drawing_diff.read_png(picture(dots=[(1, 1, (0, 0, 0, 255)), (6, 4, (200, 100, 60, 255))]))
        diff = drawing_diff.compare_pixels(a, b)
        self.assertEqual((diff['pixels'], diff['largest'], diff['box']), (2, 200, (1, 1, 7, 5)))


class Engines(unittest.TestCase):
    """How an engine is run: on Linux on an X server of its own, on Windows
    on the desktop that is there."""

    def setUp(self):
        self.work = tempfile.mkdtemp(prefix='oxt-drawing-diff-test-')
        self.engine = os.path.join(self.work, 'engine')
        with open(self.engine, 'wb') as f:
            f.write(b'an engine')

    def tearDown(self):
        shutil.rmtree(self.work, ignore_errors=True)

    def run_on(self, platform, answer=None):
        """Runs an engine as on platform. Returns its status, what was
        started (the arguments and the environment) and the X server."""
        started = []
        server = mock.Mock()

        def run(args, **kwargs):
            started.append((args, kwargs['env']))
            if isinstance(answer, Exception):
                raise answer
            return subprocess.CompletedProcess(args, 0, stdout=b'what it said')

        with mock.patch.object(drawing_diff.sys, 'platform', platform), \
                mock.patch.object(drawing_diff, 'start_xvfb', return_value=(server, ':77')) as xvfb, \
                mock.patch.object(drawing_diff.subprocess, 'run', run), \
                mock.patch.dict(os.environ, {'DISPLAY': ':0', 'WAYLAND_DISPLAY': 'wayland-0'}):
            code = drawing_diff.run_engine(self.engine, os.path.join(self.work, 'out'))
        self.assertEqual(len(started), 1)
        return code, started[0][0], started[0][1], server, xvfb

    def test_on_linux_on_an_x_server_of_its_own(self):
        code, args, env, server, xvfb = self.run_on('linux')
        self.assertEqual(code, 0)
        self.assertEqual(args, [self.engine, drawing_diff.SCRIPT])
        self.assertEqual(env['DISPLAY'], ':77')
        self.assertNotIn('WAYLAND_DISPLAY', env)
        # and the server ends with the engine
        xvfb.assert_called_once_with()
        server.kill.assert_called_once_with()

    def test_on_windows_on_the_desktop(self):
        code, args, env, server, xvfb = self.run_on('win32')
        self.assertEqual(code, 0)
        self.assertEqual(args, [self.engine, drawing_diff.SCRIPT.replace('\\', '/')])
        self.assertEqual(env['OXT_DRAWING_OUT'], os.path.join(self.work, 'out').replace('\\', '/'))
        self.assertEqual(len(env['OXT_DRAWING_FONTS'].split('\n')), len(drawing_diff.FONTS))
        xvfb.assert_not_called()

    def test_what_the_engine_said_is_kept(self):
        self.run_on('win32')
        with open(os.path.join(self.work, 'out', 'engine-output.txt'), 'rb') as f:
            self.assertEqual(f.read(), b'what it said')

    def test_an_engine_that_had_to_be_stopped(self):
        for platform in ('linux', 'win32'):
            code = self.run_on(platform, subprocess.TimeoutExpired('engine', 600))[0]
            self.assertIsNone(code)

    def test_a_script_gets_forward_slashes_on_windows(self):
        with mock.patch.object(drawing_diff.sys, 'platform', 'win32'):
            self.assertEqual(drawing_diff.lc_path('D:\\a\\out'), 'D:/a/out')
        with mock.patch.object(drawing_diff.sys, 'platform', 'linux'):
            self.assertEqual(drawing_diff.lc_path('/tmp/a\\b'), '/tmp/a\\b')

    def test_no_engine_is_run_on_a_mac(self):
        with mock.patch.object(drawing_diff.sys, 'platform', 'darwin'), \
                mock.patch.object(drawing_diff, 'log') as log:
            self.assertEqual(drawing_diff.main(['run', '--engine', self.engine, '--out', self.work]),
                             drawing_diff.BROKEN)
            self.assertEqual(drawing_diff.main(['check', '--old', self.engine, '--new', self.engine,
                                                '--out', self.work]), drawing_diff.BROKEN)
        self.assertEqual({str(c.args[0]) for c in log.call_args_list},
                         {'The drawing diff runs its engines on Linux and Windows only'})


class Files(unittest.TestCase):
    def setUp(self):
        with open(drawing_diff.SCRIPT, encoding='utf-8') as f:
            self.script = f.read()

    def test_the_fonts_are_in_the_repository(self):
        for name in drawing_diff.FONTS:
            self.assertTrue(os.path.isfile(os.path.join(REPO, *name.split('/'))), name)
        self.assertEqual(len(drawing_diff.font_list().split('\n')), len(drawing_diff.FONTS))

    def test_the_script_uses_the_names_the_python_gives(self):
        for name in ('$OXT_DRAWING_OUT', '$OXT_DRAWING_FONTS', '/metrics.txt', '/log.txt', 'logLine "DONE" && sCases'):
            self.assertIn(name, self.script)

    def test_the_script_is_ascii(self):
        # Its samples are lists of codepoints, so that no editor or
        # checkout can change them
        self.script.encode('ascii')

    def test_the_script_makes_more_cases_than_a_whole_run_needs(self):
        # Counted roughly, from its calls: every sample in five fonts, and
        # the inks. If the cases are cut down, MIN_CASES must follow
        samples = re.search(r'function sampleNames\s+return "([^"]+)"', self.script).group(1).split(',')
        inks = re.search(r'repeat for each item tInk in "([^"]+)"', self.script).group(1).split(',')
        self.assertGreaterEqual(len(samples) * 5 + len(inks), 100)
        self.assertGreater(len(samples) * 5 + len(inks) + 60, drawing_diff.MIN_CASES)

    def test_the_script_covers_what_the_plan_names(self):
        for sample in ('latin', 'accents', 'greek', 'cyrillic', 'arabic', 'hebrew', 'devanagari', 'thai', 'cjk',
                       'emoji'):
            self.assertIn('case "%s"' % sample, self.script)
        for measured in ('formattedWidth', 'formattedHeight', 'formattedText', 'formattedRect of word',
                         'pageHeights'):
            self.assertIn(measured, self.script)
        for drawn in ('fillGradient', 'dashes', 'set the ink of', 'blendLevel', 'dropShadow', 'resizeQuality'):
            self.assertIn(drawn, self.script)

    def test_the_script_gives_the_themes_areas_where_a_theme_draws(self):
        # For the text, the styled text and the controls, and for nothing
        # else: a shape, an ink, a gradient, a stroke, an effect and a
        # picture are the engine's own drawing in every pixel
        def handler(name):
            return re.search(r'^command %s\b.*?^end %s$' % (name, name), self.script, re.M | re.S).group(0)
        for name in ('textCase', 'styledCases', 'controlCases'):
            self.assertIn('themedAreas ', handler(name))
        for name in ('groundCard', 'shapeCase', 'inkCase', 'gradientCase', 'strokeCase', 'blendCase', 'imageCase'):
            self.assertNotIn('themed', handler(name))
        # What the area of the box style's lines hides is seen in a case
        # whose lines are not of the theme's colour
        self.assertRegex(self.script, r'textCase "text-latin-arimo-box-coloured", .* "box", "left", empty, "\d+,\d+,\d+"')

    def test_the_linux_build_runs_it_against_the_newest_release(self):
        with open(os.path.join(REPO, '.github', 'workflows', 'build-linux.yml'), encoding='utf-8') as f:
            workflow = f.read()
        step = workflow[workflow.index('- name: Drawing diff with the newest release'):]
        step = step[:step.index('\n      - name: ', 10)]
        # the release's engine first, this build's second: a difference is
        # then "was ... and is ..."
        self.assertRegex(step, r'drawing_diff\.py check --old "\$old" \\\n\s+--new "\$OXT_ROOT/Runtime/Linux/x86-64/Standalone"')
        # a difference fails the job: nothing lets the step pass with one
        self.assertNotIn('continue-on-error', step)
        self.assertNotIn('|| true', step)
        # and no release to compare with is a failure, not a pass
        self.assertIn('no release of $DRAWING_BASE_REPO with Linux binaries', step)
        self.assertIn("matrix.arch == 'x86_64'", step)
        # its pictures go where the job's logs are uploaded from
        self.assertIn('--out "$RUNNER_TEMP/logs/drawing-diff"', step)


if __name__ == '__main__':
    unittest.main()
