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

"""tools/ci/print_appearance_check.py without Windows, a Mac or an engine:
its reading of the log, the pages and the snapshots, the whole check against
a stand-in for the engine (one that prints light pages, 0.2.10 on Windows
and on a Mac as the check measured them, and others that go wrong), the
engine source it guards and the workflows that run it.

  python3 -m unittest discover -s tools/ci/tests
"""

import importlib.util
import os
import re
import shutil
import sys
import tempfile
import types
import unittest
import zlib
from unittest import mock

import yaml

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
SPEC = importlib.util.spec_from_file_location('print_appearance_check',
                                              os.path.join(ROOT, 'tools', 'ci', 'print_appearance_check.py'))
pac = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(pac)

LIBRARY, SYSTEM = pac.WAYS['library'], pac.WAYS['system']


def pdf(ground='0.94 0.94 0.94', words='0 0 0', pieces=20, made='20261226143000Z', ident='AB', packed=True):
    """A PDF of one page: a ground, and as many pieces of text; with a
    picture, a font and a table of characters, which are not drawing."""
    draw = ('%s rg 0 0 400 440 re f %s rg ' % (ground, words) + 'BT (word) Tj ET ' * pieces).encode()
    out = [b'%PDF-1.4\n']
    for head, data in ((b'', draw), (b'/Subtype /Image ', b'1 0 0 rg (no) Tj'), (b'/Length1 16 ', b'0 1 0 rg (no) Tj'),
                       (b'', b'begincmap 0 0 1 rg (no) Tj')):
        data = zlib.compress(data) if packed else data
        out.append(b'1 0 obj << %s%s/Length %d >>\nstream\n%s\nendstream endobj\n'
                   % (head, b'/Filter /FlateDecode ' if packed else b'', len(data), data))
    out.append(b'<< /CreationDate (D:%s) /ModDate (D:%s) >>\n' % (made.encode(), made.encode()))
    out.append(b'trailer << /ID [<%s> <%s>] >>\n%%%%EOF' % (ident.encode(), ident.encode()))
    return b''.join(out)


def flat(rgb, width=40, height=20, spots=()):
    """A snapshot of one colour, but for spots, each (x, y, its colour)."""
    pixels = bytearray(bytes(rgb) * (width * height))
    for x, y, other in spots:
        pixels[(y * width + x) * 3:(y * width + x) * 3 + 3] = bytes(other)
    return width, height, bytes(pixels)


DARK_CARD, LIGHT_CARD = (32, 32, 32), (240, 240, 240)
SCREENS = {'dark': 'dark 32,32,32 255,255,255', 'light': 'light 240,240,240 0,0,0'}


def log_of(appearance, after=None, changed=0, printed=('library |', 'system |')):
    return (['INFO platform=Win32', 'SCREEN before ' + SCREENS[appearance]] + ['PRINTED ' + x for x in printed]
            + ['SCREEN after ' + SCREENS[after or appearance], 'CHANGED %d' % changed, 'DONE'])


def judge(appearance, log=None, pdfs=None, pictures=None):
    """check_run's checks, {what: (whether it passed, the detail)}."""
    out = {}
    card = flat(DARK_CARD if appearance == 'dark' else LIGHT_CARD)
    pac.check_run(appearance, log_of(appearance) if log is None else log,
                  pdfs or {'library': pdf(), 'system': pdf()}, pictures or (card, card),
                  lambda name, what, ok, detail: out.update({what: (ok, detail)}))
    return out


def failed(checks):
    return [what for what, (ok, _) in checks.items() if not ok]


class Reading(unittest.TestCase):
    def test_the_log(self):
        log = log_of('dark', after='light')
        self.assertEqual(pac.screens(log), {'before': ('dark', (32, 32, 32), (255, 255, 255)),
                                            'after': ('light', (240, 240, 240), (0, 0, 0))})
        self.assertEqual(pac.after_word(log, 'CHANGED'), '0')
        self.assertEqual(pac.after_word(log, 'PRINTED library'), '|')
        self.assertIsNone(pac.after_word(log, 'NOPRINTER'))
        self.assertEqual(pac.after_word(['NOPRINTER'], 'NOPRINTER'), '')
        # (a word is not the start of a longer one, and an effective colour
        # that came back empty is not a colour)
        self.assertIsNone(pac.after_word(['CHANGED2 1'], 'CHANGED'))
        self.assertEqual(pac.screens(['SCREEN before dark  255,255,255']), {})

    def test_a_page_is_read_without_its_time_and_its_id(self):
        self.assertNotEqual(pdf(), pdf(made='20271231235959Z', ident='CD'))
        self.assertEqual(pac.page(pdf()), pac.page(pdf(made='20271231235959Z', ident='CD')))
        self.assertNotEqual(pac.page(pdf()), pac.page(pdf(words='1 1 1')))

    def test_only_what_is_drawn_counts(self):
        for packed in (True, False):
            data = pdf(ground='0.125 0.125 0.125', words='1 1 1', pieces=17, packed=packed)
            self.assertEqual(pac.colours(data), {'32,32,32', '255,255,255'})
            self.assertEqual(pac.pieces_of_text(data), 17)
        self.assertEqual(pac.colours(b'<< /Length 20 >>\nstream\n0.5 g 0 0 5 5 re f 1 G\nendstream'),
                         {'128,128,128', '255,255,255'})
        # a stream that does not inflate is passed over
        self.assertEqual(pac.drawing(b'<< /Filter /FlateDecode >>\nstream\nnot zlib\nendstream'), b'')

    def test_a_snapshot_against_another(self):
        card = flat(DARK_CARD)
        self.assertEqual(pac.changed_pixels(card, card), (0, 800, None))
        # two pixels of another colour, and one that is nearly the same
        other = flat(DARK_CARD, spots=((3, 2, (255, 255, 255)), (30, 9, (0, 200, 0)), (5, 5, (40, 40, 40))))
        self.assertEqual(pac.changed_pixels(card, other), (2, 800, (3, 2, 31, 10)))
        self.assertEqual(pac.changed_pixels(card, flat(LIGHT_CARD))[0], 800)
        self.assertEqual(pac.changed_pixels(card, flat(DARK_CARD, width=41))[0], 800)

    def test_no_file_is_nothing(self):
        self.assertIsNone(pac.read_bytes('/nowhere/page.pdf'))
        self.assertIsNone(pac.read_picture('/nowhere/card.png'))
        self.assertEqual(pac.read_log('/nowhere/log'), [])


class ARun(unittest.TestCase):
    def test_each_appearance_passes_as_itself(self):
        for appearance in pac.APPEARANCES:
            self.assertEqual(failed(judge(appearance)), [], appearance)

    def test_an_engine_that_is_not_in_the_appearance_fails(self):
        # (a system that could not be set to dark would pass everything else)
        self.assertEqual(failed(judge('dark', log=log_of('light'))), ['the engine is in it'])
        self.assertEqual(failed(judge('light', log=log_of('dark'))), ['the engine is in it'])
        # and one that only says so, with the other one's colours
        lying = [x.replace('dark 32,32,32 255,255,255', 'dark 240,240,240 0,0,0') for x in log_of('dark')]
        self.assertEqual(failed(judge('dark', log=lying)), ['the engine is in it'])

    def test_a_page_that_leaves_the_light_appearance_behind_fails(self):
        what = 'printing leaves the screen as it was'
        self.assertEqual(failed(judge('dark', log=log_of('dark', after='light'))), [what])
        # though the script is told the right colours, the card is drawn light
        got = judge('dark', pictures=(flat(DARK_CARD), flat(LIGHT_CARD)))
        self.assertEqual(failed(got), [what])
        self.assertIn('800 of the snapshot\'s 800 pixels', got[what][1])

    def test_a_few_other_pixels_are_the_same_screen(self):
        # (on Windows Server 2025 two snapshots of the dark card were not the
        # same to the last byte with 0.2.10, which looked the same)
        spots = tuple((x, 0, (255, 255, 255)) for x in range(16))
        self.assertEqual(failed(judge('dark', pictures=(flat(DARK_CARD), flat(DARK_CARD, spots=spots)))), [])
        spots += ((0, 1, (255, 255, 255)),)
        self.assertEqual(failed(judge('dark', pictures=(flat(DARK_CARD), flat(DARK_CARD, spots=spots)))),
                         ['printing leaves the screen as it was'])

    def test_a_message_fails(self):
        self.assertEqual(failed(judge('dark', log=log_of('dark', changed=1))),
                         ['printing sends no systemAppearanceChanged'])

    def test_a_card_that_was_not_printed_fails(self):
        self.assertEqual(failed(judge('dark', log=log_of('dark', printed=('library cancel|', 'system |')))), [LIBRARY])
        self.assertEqual(failed(judge('dark', log=log_of('dark', printed=('library |',)))), [SYSTEM])
        self.assertEqual(failed(judge('dark', pdfs={'library': pdf(), 'system': None})), [SYSTEM])
        self.assertEqual(failed(judge('dark', pdfs={'library': b'%!PS', 'system': pdf()})), [LIBRARY])
        # an empty page has no words
        self.assertEqual(failed(judge('dark', pdfs={'library': pdf(pieces=0), 'system': pdf()})), [LIBRARY])

    def test_without_the_systems_printer_only_the_other_page_is_judged(self):
        log = log_of('dark', printed=('library |',)) + ['NOPRINTER Fax']
        got = judge('dark', log=log, pdfs={'library': pdf(), 'system': None})
        self.assertEqual((failed(got), SYSTEM in got), ([], False))

    def test_a_script_that_said_nothing_fails_rather_than_passes(self):
        got = judge('dark', log=[], pdfs={'library': None, 'system': None}, pictures=(None, None))
        self.assertEqual(failed(got), list(got))
        self.assertEqual(len(got), 5)


class TwoPages(unittest.TestCase):
    def pages(self, dark, light):
        out = []
        pac.check_pages('library', dark, light, lambda name, what, ok, detail: out.append((name, what, ok, detail)))
        self.assertEqual([x[:2] for x in out], [('the dark appearance', LIBRARY + ' is the light appearance\'s')])
        return out[0][2:]

    def test_the_same_page_made_at_another_time_passes(self):
        self.assertTrue(self.pages(pdf(made='20261226143001Z', ident='CD'), pdf())[0])

    def test_a_dark_page_fails_and_its_colours_are_named(self):
        ok, detail = self.pages(pdf(ground='0.1255 0.1255 0.1255', words='1 1 1'), pdf())
        self.assertFalse(ok)
        self.assertIn('only on the dark one\'s page: 32,32,32; 255,255,255', detail)
        self.assertIn('only on the light one\'s: 0,0,0; 240,240,240', detail)

    def test_white_words_on_a_white_card_fail(self):
        # (0.2.10 on a dark Mac)
        ok, detail = self.pages(pdf(ground='1 1 1', words='1 1 1'), pdf(ground='1 1 1'))
        self.assertFalse(ok)
        self.assertIn('only on the dark one\'s page: none', detail)
        self.assertIn('only on the light one\'s: 0,0,0', detail)

    def test_a_missing_page_fails(self):
        self.assertFalse(self.pages(None, pdf())[0])
        self.assertFalse(self.pages(pdf(), None)[0])


# A stand-in for the engine running the script: it speaks the script's lines
# and writes its files, in the appearance that FAKE_STATE's file names.
# FAKE_MODE says how it prints:
#   good       every page light
#   windows    each page as the screen shows the card: 0.2.10 on Windows
#   mac        a white card with the dark appearance's white words: 0.2.10 on
#              a Mac
#   system     the system's own page alone as the screen shows it
#   left       light pages, and the screen light after them
#   noprinter  light pages, and no printer of the system's
#   broken     a script error
#   gone       the engine ends before it has printed
#   hangs      it does not end
FAKE_ENGINE = r'''
import os, struct, sys, time, zlib
sys.path.insert(0, os.environ['FAKE_TESTS'])
from test_print_appearance_check import pdf
paths = {x: os.environ['OXT_PRINT_' + x] for x in ('LOG', 'LIBRARY', 'SYSTEM', 'BEFORE', 'AFTER')}
look, mode = open(os.environ['FAKE_STATE']).read().strip(), os.environ['FAKE_MODE']
CARD = {'dark': (32, 32, 32), 'light': (240, 240, 240)}
WORDS = {'dark': (255, 255, 255), 'light': (0, 0, 0)}
def out(line):
    with open(paths['LOG'], 'a') as f:
        f.write(line + '\n')
def screen(when, look):
    out('SCREEN %s %s %s %s' % (when, look, '%d,%d,%d' % CARD[look], '%d,%d,%d' % WORDS[look]))
    chunk = lambda kind, data: struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
    rows = b''.join(b'\0' + bytes(CARD[look]) * 40 for _ in range(20))
    with open(paths[when.upper()], 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', 40, 20, 8, 2, 0, 0, 0))
                + chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b''))
def as_pdf(rgb):
    return ' '.join('%.4f' % (v / 255.0) for v in rgb)
def printed(way):
    shown = look if mode == 'windows' or mode == way else 'light'
    ground, words = CARD[shown], WORDS[shown]
    if mode == 'mac':
        ground, words = (255, 255, 255), WORDS[look]
    with open(paths[way.upper()], 'wb') as f:
        f.write(pdf(as_pdf(ground), as_pdf(words), made=str(time.time()), ident=look + way))
    out('PRINTED %s |' % way)
out('INFO platform=Fake')
if mode == 'gone':
    sys.exit(3)
if mode == 'hangs':
    time.sleep(60)
if mode == 'broken':
    out('ERROR 219,0,0')
else:
    screen('before', look)
    printed('library')
    if mode == 'noprinter':
        out('NOPRINTER Fax, OneNote')
    else:
        printed('system')
    screen('after', 'light' if mode == 'left' else look)
    out('CHANGED 0')
out('DONE')
'''


class TheCheck(unittest.TestCase):
    """main() with the stand-in engine, on a system whose appearance is a
    file."""

    def setUp(self):
        self.work = tempfile.mkdtemp(prefix='oxt-print-test-')
        self.addCleanup(shutil.rmtree, self.work, True)
        self.state = os.path.join(self.work, 'state')
        self.fake = os.path.join(self.work, 'fake_engine.py')
        with open(self.fake, 'w') as f:
            f.write(FAKE_ENGINE)

    def set_appearance(self, appearance):
        self.appearances.append(appearance)
        with open(self.state, 'w') as f:
            f.write(appearance)
        return lambda: self.appearances.append('back')

    def run_check(self, mode, platform='win-x86_64', more=()):
        """(the exit status, the lines of its log)"""
        self.appearances = []
        log = os.path.join(self.work, 'log')
        family = pac.package.PLATFORMS[platform].family
        layout = types.SimpleNamespace(root=self.work, tools=self.work)
        with mock.patch.object(pac, 'SCRIPT', self.fake), \
                mock.patch.object(pac.check_native_deps, 'host_family', lambda: family), \
                mock.patch.object(pac.rlc, 'find_layout', lambda *a: layout), \
                mock.patch.object(pac.rlc, 'log', lambda *a: None), \
                mock.patch.object(pac.rlc, '_append', lambda *a: None), \
                mock.patch.object(pac.media_check, 'stage_runtime', lambda *a: (sys.executable, None)), \
                mock.patch.object(pac, 'add_pdf_library', lambda *a: 'there'), \
                mock.patch.object(pac.ui_tour, 'set_windows' if family == 'windows' else 'set_mac',
                                  self.set_appearance), \
                mock.patch.dict(os.environ, {'FAKE_STATE': self.state, 'FAKE_MODE': mode, 'RUNNER_TEMP': self.work,
                                             'FAKE_TESTS': os.path.dirname(os.path.abspath(__file__))}):
            status = pac.main(['--install', self.work, '--platform', platform, '--log', log] + list(more))
        with open(log, encoding='utf-8') as f:
            return status, f.read().splitlines()

    def failures(self, *a, **k):
        status, log = self.run_check(*a, **k)
        self.assertEqual(status, 1)
        return [re.sub(r' \(.*', '', x[5:]) for x in log if x.startswith('FAIL ')]

    def test_light_pages_pass_on_both_systems(self):
        for platform in ('win-x86_64', 'mac-universal'):
            status, log = self.run_check('good', platform)
            self.assertEqual((status, [x for x in log if x.startswith('FAIL')], log[-1]), (0, [], 'passed'))
            self.assertEqual(len([x for x in log if x.startswith('PASS ')]), 2 * 5 + 2)
            # each appearance is put back before the next is set
            self.assertEqual(self.appearances, ['dark', 'back', 'light', 'back'])

    def test_0_2_10_fails_as_it_was_measured(self):
        both = ['the dark appearance: %s is the light appearance\'s' % x for x in (LIBRARY, SYSTEM)]
        self.assertEqual(self.failures('windows'), both)
        self.assertEqual(self.failures('mac', 'mac-universal'), both)

    def test_a_dark_page_from_one_of_the_two_ways_fails(self):
        self.assertEqual(self.failures('system'), ['the dark appearance: %s is the light appearance\'s' % SYSTEM])

    def test_a_screen_left_light_fails(self):
        self.assertEqual(self.failures('left'), ['the dark appearance: printing leaves the screen as it was'])

    def test_without_the_systems_printer_it_says_so_and_judges_the_rest(self):
        status, log = self.run_check('noprinter')
        self.assertEqual((status, log[-1]), (0, 'passed'))
        self.assertIn('NOPRINTER Fax, OneNote (the dark appearance)', log)
        self.assertFalse(any(SYSTEM in x for x in log), log)

    def test_an_engine_that_goes_wrong_is_a_problem_not_a_pass(self):
        for mode, said in (('broken', '219,0,0'), ('gone', 'the engine ended before the script did (exit code 3)'),
                           ('hangs', 'the engine did not quit within 1 seconds')):
            status, log = self.run_check(mode, more=['--timeout', '1' if mode == 'hangs' else '20'])
            self.assertEqual(status, 1, mode)
            for appearance in pac.APPEARANCES:
                self.assertIn('the %s appearance: %s' % (appearance, said), log)
            # and the appearance was put back all the same
            self.assertEqual(self.appearances, ['dark', 'back', 'light', 'back'])

    def test_elsewhere_there_is_nothing_to_check(self):
        with mock.patch.object(pac.rlc, 'log') as said, \
                mock.patch.object(pac.check_native_deps, 'host_family', lambda: 'linux'):
            for platform in ('linux-x86_64', 'win-x86_64'):
                self.assertEqual(pac.main(['--install', self.work, '--platform', platform]), 0)
        self.assertEqual(said.call_count, 2)
        self.assertIn('nothing to check for linux-x86_64', said.call_args_list[0][0][0])


class ThePdfLibrary(unittest.TestCase):
    """add_pdf_library: the runtime's own library, beside the engine."""

    def setUp(self):
        self.tools = tempfile.mkdtemp(prefix='oxt-print-test-')
        self.addCleanup(shutil.rmtree, self.tools, True)

    def test_each_system(self):
        for platform, inside in (('win-x86_64', ''), ('mac-universal', '/Contents/MacOS/revpdfprinter')):
            p = pac.package.PLATFORMS[platform]
            name = pac.PDF_LIBRARY[p.family]
            runtime = os.path.join(self.tools, *pac.standalone_check.RUNTIMES[platform].split('/'))
            source = os.path.join(os.path.dirname(runtime), 'Support', name) + inside
            engine = os.path.join(self.tools, platform, 'engine')
            os.makedirs(os.path.dirname(engine))
            with self.assertRaisesRegex(pac.rlc.CheckError, 'no ' + name):
                pac.add_pdf_library(self.tools, p, engine)
            os.makedirs(os.path.dirname(source))
            with open(source, 'w') as f:
                f.write('library')
            self.assertEqual(pac.add_pdf_library(self.tools, p, engine), os.path.join(self.tools, platform, name))
            self.assertTrue(os.path.isfile(os.path.join(self.tools, platform, name) + inside))


class TheScript(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with open(pac.SCRIPT, encoding='utf-8') as f:
            cls.script = f.read()
        cls.code = '\n'.join(re.sub(r'^\s*--.*', '', x) for x in cls.script.split('*/', 1)[1].splitlines())

    def test_it_takes_the_files_the_check_names(self):
        with open(pac.__file__, encoding='utf-8') as f:
            check = f.read()
        named = re.search(r"for k, e in \((.*?)\)\}", check, re.S).group(1)
        self.assertEqual(sorted(set(re.findall(r'\$OXT_PRINT_(\w+)', self.code))),
                         sorted(re.findall(r"\('([A-Z]+)', '", named)))
        self.assertEqual(sorted(re.findall(r'printCard "(\w+)"', self.code)), sorted(pac.WAYS))

    def test_only_one_control_has_a_colour_of_its_own(self):
        self.assertEqual(re.findall(r'set the (\w*[cC]olor\w*|\w*Pattern) of (.*?) to', self.code),
                         [('backgroundColor', 'field "White"')])

    def test_nothing_on_the_card_can_have_the_focus(self):
        # (a caret or a focus ring would make two pages differ)
        self.assertRegex(self.code, r'repeat with tNumber = 1 to the number of controls of card 1 of stack kStack\s+'
                                    r'set the traversalOn of control tNumber of card 1 of stack kStack to false')
        self.assertIn('create invisible stack kStack', self.code)

    def test_the_card_has_more_words_than_the_page_must_have(self):
        fields = re.findall(r'^\s+makeField "', self.code, re.M) + re.findall(r'^\s+create field "', self.code, re.M)
        buttons = re.findall(r'^\s+make(?:Button|Menu) "', self.code, re.M)
        self.assertGreater(len(fields) + len(buttons), pac.WORDS)

    def test_the_screen_is_read_before_and_after_both_pages(self):
        body = self.code[self.code.index('on printCheck'):]
        order = [body.index(x) for x in ('logScreen "before"', 'printCard "library"', 'printCard "system"',
                                         'logScreen "after"')]
        self.assertEqual(order, sorted(order))


def source(name):
    with open(os.path.join(ROOT, 'engine', 'src', name), encoding='utf-8', errors='replace') as f:
        return f.read()


def body(src, start, end='\n}\n'):
    """A function's text, from its first line to the } that closes it."""
    i = src.index(start)
    return src[i:src.index(end, i)]


class EngineSource(unittest.TestCase):
    """What the check guards, read from the source (the check itself needs
    a Windows or a Mac desktop)."""

    def test_every_page_is_drawn_in_the_light_appearance(self):
        page = body(source('printer.cpp'), 'void MCPrinter::DoPrint(')
        order = [page.index(x) for x in ('t_was_light = MCscreen -> forcelightappearance(true);',
                                         'p_card -> draw(t_context, p_src, false);',
                                         # (the parts of a theme are drawn when the page ends)
                                         'm_device -> End(t_context)',
                                         'MCscreen -> forcelightappearance(t_was_light);')]
        self.assertEqual(order, sorted(order))
        # and nothing leaves in between, which would leave the screen light
        self.assertNotRegex(page[order[0]:order[-1]], r'\breturn\b|\bbreak\b|\bgoto\b')

    def test_it_is_put_back_and_nothing_is_told(self):
        for name, start in (('w32-appearance.cpp', 'bool MCScreenDC::forcelightappearance(bool p_force)'),
                            ('mac-core.mm', 'bool MCPlatformForceLightAppearance(bool p_force)'),
                            ('em-dc.cpp', 'MCScreenDC::forcelightappearance(bool p_force)')):
            force = body(source(name), start)
            self.assertIn('t_was_forced = s_light_appearance_forced;', force, name)
            self.assertIn('return t_was_forced;', force, name)
            self.assertNotIn('Changed(', force, name)
            self.assertNotIn('dirtyall', force, name)
        # elsewhere, on Linux above all, a page is what it was
        self.assertRegex(source('uidc.cpp'), r'bool MCUIDC::forcelightappearance\(bool p_force\)\s*\{\s*return false;\s*\}')
        self.assertNotIn('forcelightappearance', source('lnxdc.cpp') + source('lnxdc.h'))

    def test_windows_takes_the_light_colours_and_keeps_a_scripts_own(self):
        appearance = source('w32-appearance.cpp')
        read = body(appearance, 'void MCScreenDC::getsystemappearance(')
        self.assertLess(read.index('if (MCWin32LightAppearanceIsForced())'), read.index('AppsUseLightTheme'))
        colours = body(appearance, 'static void MCWin32SetDrawingColors(bool p_is_dark)')
        self.assertIn('if (p_is_dark && !s_light_appearance_forced)', colours)
        # the brushColor, the penColor and the selectionHandleColor are a
        # script's to set: a page must not touch them
        for name in ('MCbrushcolor', 'MCpencolor', 'MCselectioncolor'):
            self.assertNotIn(name, colours)
        # the colours kept for the screen go on following Windows meanwhile
        self.assertIn('return s_light_appearance_forced && !s_system_colors_updating;',
                      body(appearance, 'bool MCWin32LightAppearanceIsForced(void)'))

    def test_a_mac_draws_every_part_light(self):
        core = source('mac-core.mm')
        self.assertIn('return !s_light_appearance_forced && MCMacPlatformAppAppearanceIsDark();',
                      body(core, 'bool MCPlatformGetSystemAppearanceIsDark(void)'))
        self.assertIn('if (MCPlatformLightAppearanceIsForced() || !MCMacPlatformSystemStyleIsDark())', core)
        theme = body(source('mac-theme.mm'), 'bool MCPlatformGetControlThemePropColor(')
        self.assertRegex(theme, r'if \(MCPlatformLightAppearanceIsForced\(\)\)\s*'
                                r'p_state \|= kMCPlatformControlStateLightAppearance;')

    def test_the_web_reads_its_colours_from_the_appearance(self):
        self.assertIn('if (!s_light_appearance_forced && MCEmscriptenGetSystemAppearanceIsDark() != 0)',
                      body(source('em-dc.cpp'), 'MCScreenDC::getsystemappearance('))
        self.assertIn('MCscreen->getsystemappearance(t_appearance);',
                      body(source('em-theme.cpp'), 'em_theme_is_dark(void)'))


class Workflows(unittest.TestCase):
    def steps(self, name, job):
        with open(os.path.join(ROOT, '.github', 'workflows', name), encoding='utf-8') as f:
            job = yaml.safe_load(f)['jobs'][job]
        steps = job['steps']
        at = [i for i, s in enumerate(steps) if 'print_appearance_check.py' in s.get('run', '')]
        self.assertEqual(len(at), 1)
        self.assertNotIn('continue-on-error', steps[at[0]])
        self.assertNotIn('continue-on-error', job)
        return job, steps, at[0]

    def test_windows_with_its_theme_on_both_code_bases(self):
        job, steps, at = self.steps('build-windows.yml', 'dark-switch')
        self.assertEqual(job['strategy']['matrix']['runner'], ['windows-2022', 'windows-2025'])
        self.assertTrue(any('Start-Service -Name Themes' in s.get('run', '') for s in steps[:at]))
        self.assertIn('--platform win-x86_64', steps[at]['run'])
        self.assertIn('--package "$package"', steps[at]['run'])

    def test_both_kinds_of_mac(self):
        job, steps, at = self.steps('build-macos.yml', 'test')
        self.assertEqual(sorted(x['arch'] for x in job['strategy']['matrix']['include']), ['arm64', 'x86_64'])
        self.assertIn('--platform mac-universal', steps[at]['run'])
        self.assertTrue(any('Install from the disk image' == s.get('name') for s in steps[:at]))


if __name__ == '__main__':
    unittest.main()
