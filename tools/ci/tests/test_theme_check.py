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

"""tools/ci/theme_check.py without an engine and without a screen: how it finds where
each part of a scrollbar ends, which themes and looks it shows, how the parts of a run
become one, and that the script and the other programs have what it asks for."""

import os
import re
import sys
import tempfile
import threading
import unittest
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
CI = os.path.dirname(HERE)
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, CI)
import drawing_diff  # noqa: E402
import theme_check as tc  # noqa: E402
from clipboard_exchange import Wrong  # noqa: E402

# What this computer's engines print a PDF with
LIBRARY = 'revpdfprinter' + {'win32': '.dll', 'darwin': '.bundle'}.get(sys.platform, '.so')

PEERS = {'x11_peer.py': "word == '%s'", 'windows_peer.cpp': 'p_word == "%s"',
         'mac_peer.mm': 'p_word isEqualToString:@"%s"'}


def read(path):
    with open(path, encoding='utf-8') as f:
        return f.read()


class StandIn(tc.Controls):
    """What the engine and the other program do, without either: bars that lie and stand,
    each with what a click does from which place on"""
    def __init__(self, bars, lost=()):
        self.bars = bars
        self.lost = list(lost)
        self.taken = []
        self.batches = 0
        self.notes = {}

    def rect(self, name):
        way, long, _ = self.bars[name]
        at = 20 + 40 * list(self.bars).index(name)
        return (30, at, 30 + long, at + 16) if way != 'along' else (at, 30, at + 16, 30 + long)

    def act(self, actions):
        self.batches += 1
        self.taken = [action.split(' ')[1] for action in actions]
        lost = self.lost.pop(0) if self.lost else None
        if lost is not None:
            del self.taken[lost]

    def at(self, place):
        x, y = (int(n) for n in place.split(','))
        for name, (way, _, parts) in self.bars.items():
            left, top, right, bottom = self.rect(name)
            if left <= x < right and top <= y < bottom:
                along = y - top if way == 'along' else x - left
                return [what for start, what in parts if start <= along][-1]
        return ''

    def do(self, script):
        if script == 'say themeCheckListen()':
            return ''.join('%s\t%s\t%s\n' % (name, self.bars[name][0], '%d,%d,%d,%d' % self.rect(name))
                           for name in self.bars)
        if script.startswith('say themeCheckHeard('):
            return ''.join('%s\t\n' % place + ''.join('%s\t%s\n' % (place, what)
                           for what in self.at(place).split('+') if what) for place in self.taken)
        name, value = re.fullmatch('themeCheckNote "case", "clicks-(.*)", "(.*)"', script).groups()
        self.notes[name] = value
        return ''


class Clicks(unittest.TestCase):
    PARTS = [(0, ''), (1, 'LineDec 9'), (15, 'PageDec 5'), (92, 'Drag 10+End 10'), (113, 'PageInc 15'),
             (185, 'LineInc 11'), (199, '')]

    def test_each_place_where_something_else_begins(self):
        for way in ('across', 'along', 'tab'):
            stand_in = StandIn({'bar': (way, 200, self.PARTS)})
            self.assertTrue(stand_in.ask('case'))
            self.assertEqual(stand_in.notes, {'bar': '-1: , 1: LineDec 9, 15: PageDec 5, 92: Drag 10+End 10, '
                                                     '113: PageInc 15, 185: LineInc 11, 199: '})

    def test_up_to_the_last_one(self):
        stand_in = StandIn({'bar': ('across', 33, [(0, 'Less'), (17, 'More')]),
                            'other': ('along', 200, [(0, 'All')])})
        stand_in.ask('case')
        self.assertEqual(stand_in.notes, {'bar': '-1: , 0: Less, 17: More, 33: ', 'other': '-1: , 0: All, 200: '})

    def test_few_clicks_are_needed(self):
        stand_in = StandIn({'bar': ('across', 200, self.PARTS)})
        clicks = []
        act = stand_in.act
        with mock.patch.object(stand_in, 'act', lambda actions: (clicks.extend(actions), act(actions))):
            stand_in.ask('case')
        self.assertLess(len(clicks), 70)
        self.assertLessEqual(stand_in.batches, 5)

    def test_a_card_that_asks_nothing(self):
        stand_in = StandIn({})
        self.assertFalse(stand_in.ask('case'))
        self.assertEqual((stand_in.batches, stand_in.notes), (0, {}))

    def test_no_two_are_a_double_click(self):
        stand_in = StandIn({'bar': ('across', 200, self.PARTS)})
        self.assertEqual(stand_in.taps('case', ['30,20', '31,20', '39,20', '39,30', '38,22']),
                         {'30,20': [], '31,20': ['LineDec 9'], '39,20': ['LineDec 9'], '39,30': ['LineDec 9'],
                          '38,22': ['LineDec 9']})
        self.assertEqual(stand_in.taken, ['30,20', tc.CARD, '31,20', '39,20', '39,30', '38,22', tc.CARD])
        self.assertTrue(tc.near('10,10', '17,3'))
        self.assertFalse(tc.near('10,10', '18,10'))

    def test_a_click_that_is_lost(self):
        # All of them are made again
        for lost in (0, 7, -1):
            stand_in = StandIn({'bar': ('across', 200, self.PARTS)}, [lost, lost])
            stand_in.ask('case')
            self.assertIn('15: PageDec 5', stand_in.notes['bar'])
        with self.assertRaisesRegex(Wrong, 'case: these clicks have come'):
            StandIn({'bar': ('across', 200, self.PARTS)}, [3, 3, 3]).ask('case')


class Themes(unittest.TestCase):
    def test_those_that_are_installed(self):
        with tempfile.TemporaryDirectory() as folder, mock.patch.object(tc, 'THEME_FOLDERS', (folder,)):
            self.assertEqual(tc.themes_here(False), ['Raleigh'])
            self.assertEqual(tc.themes_here(True), ['Raleigh', 'Adwaita', 'HighContrast'])
            for name in ('Mist/gtk-2.0', 'Clearlooks/metacity-1', 'Another/gtk-2.0', 'Yaru/gtk-2.0', 'Yaru/gtk-3.0'):
                os.makedirs(os.path.join(folder, name))
            self.assertEqual(tc.themes_here(False), ['Raleigh', 'Yaru', 'Mist'])
            self.assertEqual(tc.themes_here(True), ['Raleigh', 'Adwaita', 'Yaru', 'HighContrast'])

    def test_how_an_engine_gets_one(self):
        written = {}
        test = mock.Mock(env={}, write=written.__setitem__, path=lambda name: '/there/' + name)
        tc.use_theme(test, 'Mist', False)
        self.assertEqual((test.env, written), ({'GTK2_RC_FILES': '/there/gtkrc'}, {'gtkrc': b'gtk-theme-name = "Mist"\n'}))
        test.env.clear()
        tc.use_theme(test, 'Yaru', True)
        self.assertEqual(test.env, {'GTK_THEME': 'Yaru'})


class Runs(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.addCleanup(self.folder.cleanup)
        self.out = os.path.join(self.folder.name, 'out')
        self.shown, self.printed_with, self.lock = [], [], threading.Lock()
        for what in (mock.patch.object(tc, 'show', self.show), mock.patch.object(drawing_diff, 'log'),
                     mock.patch.object(tc, 'uses_gtk3', lambda engine: 'gtk3' in engine),
                     mock.patch.object(tc, 'themes_here', lambda gtk3: ['One', 'Two'])):
            what.start()
            self.addCleanup(what.stop)

    def show(self, platform, engine, peer, folder, theme, looks, only, library, gtk3=False):
        """As if each look had one picture and one measurement"""
        with self.lock:
            self.shown.append((theme, [name for _, name in looks], gtk3))
            self.printed_with.append((engine, library))
        os.makedirs(folder)
        names = ['%s-%s' % (theme, name) for _, name in looks]
        for name in names:
            with open(os.path.join(folder, name + '.png'), 'wb') as f:
                f.write(name.encode())
        with open(os.path.join(folder, 'metrics.txt'), 'wb') as f:
            f.write(''.join('M %s size 1\n' % name for name in names).encode())
        with open(os.path.join(folder, 'log.txt'), 'w', encoding='utf-8') as f:
            f.write('INFO platform=here\n' + self.ends % len(names))

    ends = 'DONE %d 0\n'

    def run_engine(self, platform='linux', engine='engine', themes=None, looks=tc.LOOKS):
        with mock.patch.object(drawing_diff, 'MIN_CASES', 1):
            return tc.run_engine(platform, engine, None, self.out, themes, None, False, looks)

    def test_each_theme_and_each_look_once(self):
        metrics, pictures, info, printed = self.run_engine()[:4]
        self.assertEqual(sorted(self.shown), [('One', ['mac'], False), ('One', ['motif'], False), ('One', ['native'], False),
                                              ('One', ['win95'], False), ('Two', ['native'], False)])
        self.assertEqual((len(metrics), len(pictures), len(printed)), (5, 5, 0))
        self.assertEqual(sorted(name for name in os.listdir(self.out) if not name.endswith('.png')),
                         ['log.txt', 'metrics.txt'])
        self.assertEqual(read(os.path.join(self.out, 'log.txt')), 'INFO platform=here\nDONE 5 0\n')

    def test_only_some(self):
        self.run_engine(engine='gtk3', themes=['Three'], looks=tc.LOOKS[:2])
        self.assertEqual(sorted(self.shown), [('Three', ['motif'], True), ('Three', ['native'], True)])

    def test_the_only_screen_of_a_computer(self):
        # Everything is shown by one engine there
        for platform in ('windows', 'mac'):
            self.shown = []
            self.run_engine(platform)
            self.assertEqual(self.shown, [(None, ['native', 'motif', 'win95', 'mac'], False)])

    def test_an_engine_that_ends_in_between(self):
        self.ends = '%.0s'
        with self.assertRaisesRegex(drawing_diff.NotARun, 'did not finish'):
            self.run_engine()

    def test_what_is_wrong_is_said(self):
        with mock.patch.object(tc, 'show', side_effect=Wrong('no window')):
            with self.assertRaisesRegex(drawing_diff.NotARun, 'One: no window'):
                self.run_engine()
            with mock.patch.dict(os.environ, {'GITHUB_ACTIONS': ''}):
                self.assertEqual(tc.main(['run', '--platform', 'linux', '--engine', 'e', '--out', self.out]),
                                 drawing_diff.BROKEN)

    def engine(self, *path):
        """An engine, or what it prints with, in the test's folder"""
        path = os.path.join(self.folder.name, *path)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'wb'):
            pass
        return path

    def test_a_pdf_only_if_each_engine_can_print(self):
        asked = []
        engines = [self.engine('with', 'engine'), self.engine('without', 'engine')]
        self.engine('with', LIBRARY)
        self.engine('with', tc.WINDOWS_PDF_LIBRARY)
        with mock.patch.object(drawing_diff, 'check_engines', lambda *args, **keys: asked.append(keys['printed'])):
            for platform in (tc.PLATFORM, 'windows'):
                for old, new in ((0, 0), (0, 1), (1, 0)):
                    tc.main(['check', '--platform', platform, '--old', engines[old], '--new', engines[new], '--out', self.out])
        self.assertEqual(asked, [True, False, False] * 2)

    def test_what_an_engine_prints_with(self):
        copies = os.path.join(self.folder.name, 'copies')
        os.makedirs(copies)
        build, package = self.engine('build', 'engine'), self.engine('package', 'engine')
        self.assertIsNone(tc.pdf_library(tc.PLATFORM, build))
        self.engine('build', LIBRARY)
        support = self.engine('package', 'Support', LIBRARY)
        with mock.patch.object(tc, 'PLATFORM', 'linux'):
            self.assertEqual(tc.beside('linux', build, copies), (build, ''))
            self.assertEqual(os.listdir(copies), [])
            # A package has it in a folder, and an engine looks for it beside itself
            self.assertEqual(tc.beside('linux', package, copies), (os.path.join(copies, 'engine'), ''))
            self.assertEqual(sorted(os.listdir(copies)), sorted(['engine', LIBRARY]))
        # An app of macOS is signed: nothing is put into it, and it is told where that is
        with mock.patch.object(tc, 'PLATFORM', 'mac'):
            self.assertEqual(tc.beside('mac', package, copies), (package, support))
        # Windows' engines are run with Wine, too
        self.engine('build', tc.WINDOWS_PDF_LIBRARY)
        with mock.patch.object(tc, 'PLATFORM', 'linux'):
            self.assertEqual(tc.beside('windows', build, copies), (build, ''))
            self.assertIsNone(tc.pdf_library('windows', package))

    def test_it_is_run_with_that(self):
        engine = os.path.abspath('engine')
        with mock.patch.object(tc, 'beside', lambda platform, engine, folder: ('copy of ' + engine, 'library')), \
                mock.patch.object(drawing_diff, 'MIN_CASES', 1):
            for printed, shown in ((True, ('copy of ' + engine, 'library')), (False, (engine, None))):
                self.printed_with = []
                tc.run_engine('mac', 'engine', None, self.out, None, None, printed, tc.LOOKS[:1])
                self.assertEqual(self.printed_with, [shown])


class Script(unittest.TestCase):
    def setUp(self):
        self.script = read(tc.SCRIPT)
        self.tool = read(tc.__file__)

    def test_it_has_what_is_asked_of_it(self):
        called = set(re.findall(r'\bthemeCheck[A-Z]\w*', self.tool))
        self.assertGreater(len(called), 10)
        for name in called:
            self.assertRegex(self.script, r'(?m)^(on|function) %s\b' % name)

    def test_it_makes_each_card(self):
        cards = re.search(r'return "([\w,]+)"\nend themeCheckCases', self.script).group(1).split(',')
        made = re.findall(r'(?m)^on card(\w+)', self.script)
        self.assertEqual(sorted(cards), sorted(name.lower() for name in made))
        self.assertGreater(len(cards), 9)

    def test_the_places_are_on_the_card(self):
        width, height = (int(re.search(r'constant k%s = (\d+)' % name, self.script).group(1)) for name in ('Width', 'Height'))
        x, y = (int(n) for n in tc.CARD.split(','))
        self.assertTrue(x < width and y < height)
        x, y = (int(n) for n in tc.OUTSIDE.split(','))
        self.assertFalse(x < width and y < height)

    def test_the_other_programs_know_what_they_are_told(self):
        for name, written in PEERS.items():
            peer = read(os.path.join(CI, name))
            for word in ('move', 'tap', 'focus'):
                if word != 'focus' or name != 'mac_peer.mm':
                    self.assertIn(written % word, peer)

    def test_every_look_that_a_script_can_choose(self):
        looks = read(os.path.join(REPO, 'docs', 'dictionary', 'property', 'lookAndFeel.lcdoc'))
        for look, _ in tc.LOOKS:
            self.assertIn(look, looks)



class Workflows(unittest.TestCase):
    """The steps that compare each build with the newest release, and their lists of what was
    changed on purpose"""
    STEPS = {'build-linux.yml': 'theme-changed-linux.txt', 'build-windows.yml': 'theme-changed-windows.txt'}

    def step(self, workflow):
        text = read(os.path.join(REPO, '.github', 'workflows', workflow))
        begin = text.index('\n      - name: Theme check with the newest release\n')
        return text[begin:text.index('\n      - name: ', begin + 10)]

    def test_a_difference_stops_the_build(self):
        for workflow, changed in self.STEPS.items():
            step = self.step(workflow)
            self.assertRegex(step, r'theme_check\.py check --old "\$(old|env:RELEASE)" (\\\n +)?--new ')
            self.assertIn('--changed tools/ci/' + changed, step)
            for word in ('continue-on-error', '|| true'):
                self.assertNotIn(word, step)
            # (its pictures go where the logs are uploaded from)
            self.assertRegex(step, r'--out "\$(RUNNER_TEMP/logs/|env:RUNNER_TEMP\\build-logs\\)theme-check"')

    def test_no_release_to_compare_with_is_no_pass(self):
        self.assertIn('no release to compare the controls with', self.step('build-linux.yml'))
        # (the step before says so there)
        self.assertIn("steps.drawing.outputs.release != ''", self.step('build-windows.yml'))

    def test_what_was_changed_is_a_card_in_a_look_that_is_shown(self):
        cards = re.search(r'return "([\w,]+)"\nend themeCheckCases', read(tc.SCRIPT)).group(1).split(',')
        looks = [prefix for _, prefix in tc.LOOKS]
        for workflow, name in self.STEPS.items():
            shown = re.findall(r'--look (\w+)', self.step(workflow)) or looks
            entries = drawing_diff.read_changed(os.path.join(CI, name))
            self.assertTrue(entries)
            for entry, _ in entries:
                found = re.match(r'(?:screen/|measured/)?(?:\*-)?(?:(\w+)-)?(%s)(?:$|[-/])' % '|'.join(cards), entry)
                self.assertTrue(found, '%s: %s' % (name, entry))
                self.assertIn(found.group(1) or shown[0], shown, '%s: %s' % (name, entry))


if __name__ == '__main__':
    unittest.main()
