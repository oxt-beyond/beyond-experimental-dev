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

"""tools/ci/ui_tour_more_web.py and its script, the added IDE screenshots of
the web IDE, which no build takes: what would break them unseen is checked
here.

The script, read as text: each handler that takes the place of one of the
desktop's is still one there, with the same parameters. The program, with a
made-up page: a menu, its submenu and the page's own dialogs, photographed
and closed; what the script and the page tell each other; a page that ends
before its steps do; which steps share a page; the web IDE in a zip; and
what is said at the end. And the workflow that takes them. Playwright is
not needed.

  python3 -m unittest discover -s tools/ci/tests
"""

import contextlib
import io
import os
import re
import subprocess
import sys
import tempfile
import unittest
import zipfile
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))

import print_images  # noqa: E402
import test_everyday_tasks as everyday  # noqa: E402
import ui_tour  # noqa: E402
import ui_tour_more as more  # noqa: E402
import ui_tour_more_web as web  # noqa: E402
import web_ide_tour  # noqa: E402
from test_script_local_order import code_lines  # noqa: E402

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..')


class TheScript(unittest.TestCase):

    @classmethod
    def setUpClass(cls):
        cls.tour, cls.more, cls.layer = (web.read(x) for x in (ui_tour.SCRIPT, more.STEPS, web.LAYER))
        cls.script = web.web_script(cls.tour, cls.more, cls.layer, with_tour=True)
        cls.own = [name for _, name, _ in web.handlers(cls.layer)]

    def test_the_page_starts_it_and_not_the_desktop(self):
        self.assertTrue(self.script.startswith('script "oxt_ui_tour"\n'))
        names = [name for _, name, _ in web.handlers(self.script)]
        self.assertNotIn('openStack', names)
        self.assertIn('extensionInitialize', names)
        # what the desktop's program tells its script in the environment is
        # there, but for a file that a page has not
        asked = set(re.findall(r'\$OXT_TOUR_\w+', self.script))
        self.assertEqual(asked, {'$OXT_TOUR_APPEARANCE', '$OXT_TOUR_HYPERCARD_IMAGE', '$OXT_TOUR_FONT_FILES'})
        self.assertRegex(self.layer, r'(?m)^ +put webJS\(.*\) into \$OXT_TOUR_APPEARANCE$')

    def test_each_handler_is_there_once(self):
        found = [name.lower() for _, name, _ in web.handlers(self.script)]
        self.assertEqual(sorted(x for x in set(found) if found.count(x) > 1), [])
        self.assertLess(5, len([x for x in self.own if not x.startswith('web')]))
        # what the layer's call of the desktop's, and nothing that nobody
        # calls
        called = set(re.findall(r'\bdesktop[A-Z]\w*', self.layer))
        self.assertGreater(len(called), 2)
        self.assertEqual(called, {name for _, name, _ in web.handlers(self.script) if name.startswith('desktop')})

    def test_a_handler_that_is_no_longer_the_desktops_is_told(self):
        desk = 'constant kSteps = "a"\non openStack\nend openStack\n%s'
        with mock.patch.object(more, 'compose', side_effect=lambda tour, more, with_tour: tour):
            for theirs in ('', 'command moreHand pOther\nend moreHand\n', 'function moreHand pActs\nend moreHand\n'):
                with self.subTest(theirs):
                    with self.assertRaises(ValueError):
                        web.web_script(desk % theirs, '', 'command moreHand pActs\nend moreHand\n')
            theirs = 'command moreHand pActs\nend moreHand\n'
            self.assertEqual(web.web_script(desk % theirs, '', theirs), 'constant kSteps = "a"\n\n' + theirs)

    def test_the_desktops_handler_by_its_other_name(self):
        theirs = ('on openStack\nend openStack\n'
                  'command tourGo pTry\n   if pTry > 2 then exit tourGo\n   send "tourGo 3" to me\n   pass tourGo\nend tourGo\n')
        layer = 'command tourGo pTry\n   desktopTourGo pTry\nend tourGo\n'
        with mock.patch.object(more, 'compose', side_effect=lambda tour, more, with_tour: tour):
            script = web.web_script(theirs, '', layer)
        # (what it sends goes to the layer's)
        self.assertEqual(script, 'command desktopTourGo pTry\n   if pTry > 2 then exit desktopTourGo\n'
                                 '   send "tourGo 3" to me\n   pass desktopTourGo\nend desktopTourGo\n\n' + layer)

    def test_its_variables_are_declared_once(self):
        declared = []
        for line in code_lines(self.script):
            m = re.match(r'(?:local|constant|global) (.*)', line)
            if m:
                declared += [x.split('=')[0].strip() for x in re.sub(r'"[^"]*"', '', m.group(1)).split(',')]
        self.assertEqual(sorted(x for x in set(declared) if declared.count(x) > 1), [])
        used = set(re.findall(r'\b[sk][A-Z]\w*', re.sub(r'"[^"]*"', '', '\n'.join(code_lines(self.layer)))))
        self.assertIn('sMoreHand', used)
        self.assertEqual(sorted(used - set(declared)), [])

    def test_it_compiles_as_the_others_do(self):
        self.layer.encode('ascii')
        self.assertEqual(everyday.EverydayTasksScript.one_line_ifs_before_else(self.layer), [])

    def test_what_it_and_the_page_know_of_each_other(self):
        for name in set(re.findall(r'window\.oxtTour\.(\w+)', self.layer)) | {'said'}:
            self.assertRegex(web.PAGE_SCRIPT, r'\b%s: ' % name)
        # what it waits for by name
        self.assertEqual(set(re.findall(r'webUntil "(\w+)"', self.layer)), {'ready', 'done'})
        acts = {x.split()[0] for x in re.findall(r'(?:webDo|return &) "(\w[^"]*)"', self.layer)}
        self.assertEqual(acts, {'shot', 'move', 'press', 'key', 'take', 'away'})
        for name in acts:
            self.assertTrue(hasattr(web.PageHand, 'act_' + name), name)

    def test_the_steps_with_a_page_of_their_own_and_those_left_out_are_steps(self):
        names = more.step_names(self.more)
        self.assertEqual([x for x in web.FRESH + web.NOT_HERE if x not in names], [])
        # the page's own dialogs are not left out
        self.assertIn('more-system-save', set(names) - set(web.NOT_HERE))
        self.assertIn('more-system-colour', set(names) - set(web.NOT_HERE))

    def test_a_menus_rows_are_known(self):
        self.assertRegex(web.handler(self.script, 'moreItemPoint'), r'case "HTML5"\n +put \d+ into tRow\n')


class TheParts(unittest.TestCase):

    def test_the_steps_are_shared_out(self):
        first, other = web.FRESH[:2]
        names = ['a%d' % i for i in range(web.MOST + 3)] + [first, 'b', other]
        found = web.parts(names)
        self.assertEqual([x for part in found for x in part], names)
        self.assertEqual([len(x) for x in found], [web.MOST, 3, 2, 1])
        self.assertEqual([x[0] for x in found[2:]], [first, other])

    def test_one_step(self):
        self.assertEqual(web.parts([web.FRESH[0]]), [[web.FRESH[0]]])
        self.assertEqual(web.parts([]), [])


class Page(more.System):
    """A made-up page: a menu bar at the top whose press opens a menu, an
    item of it that opens a submenu, and the page's own dialogs."""

    MENU, SUBMENU, DIALOG = (10, 20, 210, 320), (205, 60, 400, 200), (500, 300, 900, 480)

    def __init__(self):
        self.shown, self.did, self.taken = [], [], []
        self.next, self.mouse = 1, None
        self.cancels = self.escapes = self.goes = True

    def open(self, kind):
        self.shown.append((str(self.next), kind))
        self.next += 1

    def windows(self):
        return {number: getattr(self, kind) for number, kind in self.shown}

    def asks(self):
        return any(kind == 'DIALOG' for _, kind in self.shown)

    def move(self, x, y):
        self.did.append('move')
        self.mouse = x, y
        if ('1', 'MENU') in self.shown and (x, y) == (100, 70):
            self.open('SUBMENU')

    def press(self, x, y, right=False):
        self.did.append('right' if right else 'press')
        if y < 20:
            self.open('MENU')

    def beside(self):
        self.did.append('beside')
        if self.goes and not self.asks():
            self.shown.clear()

    def key(self, name):
        self.did.append(name)
        if self.shown and (self.escapes if self.shown[-1][1] != 'DIALOG' else self.cancels or name == 'Return'):
            self.shown.pop()

    def picture(self, path, box=None):
        self.taken.append((os.path.basename(path), box))


class TheHand(unittest.TestCase):

    def setUp(self):
        self.page, self.now = Page(), 0.0
        self.hand = web.PageHand(self.page, 'shots', sleep=self.sleep, clock=lambda: self.now)

    def sleep(self, seconds):
        self.now += seconds

    def do(self, *acts, ready=None):
        return self.hand.do('\n'.join(acts), ready)

    def test_a_menu(self):
        said = self.do('move 30,10', 'look', 'press 40,10', 'opened 5000', 'take g01-menu', 'away')
        self.assertEqual(said[1:], ['took g01-menu 10,20,210,320'])
        self.assertRegex(said[0], r'^said open after \d+ ms, \(10, 20, 210, 320\)$')
        self.assertEqual(self.page.taken, [('g01-menu.png', (-6, 4, 226, 336))])
        self.assertEqual(self.page.did, ['move', 'press', 'Escape'])

    def test_a_submenu_is_in_the_picture_and_closes_first(self):
        said = self.do('look', 'press 40,10', 'opened 5000', 'onto 100,70', 'take g01-sub', 'away')
        self.assertEqual(said[-1], 'took g01-sub 10,20,400,320')
        self.assertEqual(self.page.did, ['press', 'move', 'move', 'Escape', 'Escape'])
        self.assertEqual(self.page.shown, [])

    def test_an_item_with_no_submenu(self):
        said = self.do('look', 'press 40,10', 'opened 5000', 'onto 100,99', 'take g01-sub', 'away')
        self.assertEqual(said[-1], 'failed onto 100,99: no submenu opened beside the item in 4 s')
        # the page as it was then, and the menu does not stay
        self.assertEqual(self.page.taken, [('g01-sub-failed.png', None)])
        self.assertEqual(self.page.shown, [])

    def test_what_was_open_before_is_not_what_opened(self):
        self.page.open('MENU')
        said = self.do('look', 'opened 1000', 'take g01-menu')
        self.assertEqual(said, ['failed opened 1000: nothing opened in 1000 ms'])

    def test_nothing_opens(self):
        said = self.do('look', 'press 40,400', 'opened 5000', 'take g01-menu', 'away')
        self.assertEqual(said, ['failed opened 5000: nothing opened in 5000 ms'])
        self.assertTrue(5 <= self.now < 6.5, self.now)
        self.assertEqual(self.do('onto 1,1'), ['failed onto 1,1: no menu was open to go onto an item of'])
        self.assertEqual(self.do('take x'), ['failed take x: no picture x: nothing is open'])

    def test_a_dialog_that_is_open_already(self):
        # (the script asks for it when it has opened: tourShotDialog)
        self.page.open('DIALOG')
        self.assertEqual(self.do('take g12-ask', 'away'), ['took g12-ask 500,300,900,480'])
        self.assertEqual((self.page.did, self.page.shown), (['Escape'], []))

    def test_a_dialog_with_no_cancel(self):
        self.page.cancels = False
        self.page.open('DIALOG')
        self.assertEqual(self.do('away'), [])
        self.assertEqual((self.page.did, self.page.shown), (['Escape', 'Return'], []))

    def test_a_menu_that_escape_does_not_close(self):
        # (the Script Editor's: its script keeps the key)
        self.page.escapes = False
        self.page.open('MENU')
        self.assertEqual(self.do('away'), [])
        self.assertEqual((self.page.did, self.page.shown), (['Escape'] * 4 + ['beside'], []))

    def test_what_nothing_closes(self):
        self.page.escapes = self.page.goes = False
        self.page.open('MENU')
        self.assertEqual(self.do('away'), ['failed away: what opened is still there after Escape'])
        # no menu's item is chosen for it
        self.assertEqual(set(self.page.did), {'Escape', 'beside'})

    def test_a_part_of_the_page(self):
        self.assertEqual(self.do('shot 20-search 10,30.4,100,99.6'), ['took 20-search 10,30,100,100'])
        self.assertEqual(self.page.taken, [('20-search.png', (10, 30, 100, 100))])

    def test_the_script_goes_on_at_ready(self):
        self.do('look', 'ready', 'opened 500', ready=lambda: self.page.open('MENU'))
        self.assertEqual(self.hand.around(), Page.MENU)

    def test_every_act_of_the_steps_is_one(self):
        # (those of the Mac's menu bar, of the system's questions, and what
        # the desktop's hand alone is told)
        text = web.read(more.STEPS)
        written = set()
        for line in text.splitlines():
            if 'moreHand ' in line or 'tActs' in line:
                written |= {x.split()[0] for x in re.findall(r'"([a-z]+(?: [^"]*)?)"', line)}
        for name in written - {'binfile:', 'ready'}:
            self.assertTrue(hasattr(web.PageHand, 'act_' + name), name)


class Made:
    """Playwright's page, as far as it is used: said is what the script
    records, one list each time it is asked, and answers what the page is
    told."""

    viewport_size = {'width': 1400, 'height': 900}

    def __init__(self, said, stopped=False, ends=None):
        self.said, self.stopped, self.ends = list(said), stopped, ends
        self.told, self.clips, self.keys, self.listens = [], [], [], {}
        self.mouse = self.keyboard = self

    def on(self, what, call):
        self.listens[what] = call

    def goto(self, url):
        self.url = url

    def wait_for_function(self, what, timeout):
        pass

    def wait_for_timeout(self, milliseconds):
        pass

    def locator(self, what):
        return self

    def is_visible(self):
        return True

    def click(self, *point, button='left'):
        self.told.append(('click',) + point + (button,))

    def move(self, x, y):
        self.told.append(('move', x, y))

    def press(self, name):
        self.keys.append(name)

    def type(self, words, delay):
        self.keys.append(words)

    def evaluate(self, what, given=None):
        if what == 'oxtTour.take()':
            if not self.said and self.ends:
                raise self.ends
            return self.said.pop(0) if self.said else []
        if what == web_ide_tour.FAILED:
            return self.stopped
        if what == web.WINDOWS:
            return {'7': [1, 2, 30, 40]}
        if 'textContent' in what:
            return ' The web IDE\n stopped '
        if '=>' in what:
            self.told.append(given)
            return None
        return True

    def screenshot(self, path, clip):
        self.clips.append((os.path.basename(path), clip))


class ASession(unittest.TestCase):

    def test_from_its_start_to_done(self):
        page = Made([['STARTED', 'HAND 1\nlook\nready\nshot 01-a 0,0,20,30'], [], ['STEP a ok', 'WORDS\none\ttwo\n\nthree\n'],
                     ['DONE']])
        lines, words = web.session(page, 'http://127.0.0.1:1/', ['a', 'b'], 'shots')
        self.assertEqual((lines, words), (['STARTED', 'STEP a ok', 'DONE'], ['one\ttwo', 'three']))
        # the note is closed, the steps are given; then ready, and what the
        # hand did
        self.assertEqual(page.told, [('click', 'left'), 'a,b', 1, [1, 'took 01-a 0,0,20,30']])
        self.assertEqual(page.clips, [('01-a.png', {'x': 0, 'y': 0, 'width': 20, 'height': 30})])

    def test_an_error_of_the_engines_ends_it(self):
        page = Made([['STARTED', 'STEP a ok']], stopped=True)
        lines, _ = web.session(page, '', ['a', 'b'], 'shots')
        self.assertEqual(lines[-1], 'INFO the page stopped: The web IDE stopped')

    def test_a_script_that_says_nothing_any_more(self):
        lines, _ = web.session(Made([['STARTED']]), '', ['a'], 'shots', quiet=0.01)
        self.assertRegex(lines[-1], r'^INFO nothing from the script for 0 s')

    def test_a_page_that_is_gone(self):
        lines, _ = web.session(Made([['STARTED']], ends=RuntimeError('Target crashed\nmore')), '', ['a'], 'shots')
        self.assertEqual(lines[-1], 'INFO the page ended: Target crashed more')

    def test_the_pages_mouse_and_keys(self):
        page = Made([])
        system = web.PageSystem(page)
        system.press(3, 4, right=True)
        system.move(5, 6)
        for name in ('Escape', 'Return', 'Down', 'Left'):
            system.key(name)
        system.type('set the vis')
        self.assertEqual(page.told, [('click', 3, 4, 'right'), ('move', 5, 6)])
        self.assertEqual(page.keys, ['Escape', 'Enter', 'ArrowDown', 'ArrowLeft', 'set the vis'])
        self.assertEqual(system.windows(), {'7': (1, 2, 30, 40)})

    def test_a_picture_is_of_what_is_on_the_page(self):
        page = Made([])
        system = web.PageSystem(page)
        system.picture('a.png')
        system.picture('b.png', (-6, 4, 226, 936))
        self.assertEqual([x for _, x in page.clips], [{'x': 0, 'y': 0, 'width': 1400, 'height': 900},
                                                      {'x': 0, 'y': 4, 'width': 226, 'height': 896}])
        with self.assertRaises(more.HandError):
            system.picture('c.png', (1500, 0, 1600, 10))


class APart(unittest.TestCase):
    """The steps of a part, with made-up sessions: each a list of lines."""

    def run_part(self, names, sessions):
        asked = []

        def session(page, url, left, shots):
            asked.append(left)
            return sessions[len(asked) - 1], ['w%d' % len(asked)]
        made = mock.MagicMock()
        with mock.patch.dict(sys.modules, {'playwright': made, 'playwright.sync_api': made.sync_api}), \
                mock.patch.object(web, 'session', session), contextlib.redirect_stdout(io.StringIO()) as out:
            lines, words = web.run_part(3, names, 'url', 'shots', 'dark')
        browser = made.sync_api.sync_playwright.return_value.__enter__.return_value.chromium.launch.return_value
        self.assertEqual(browser.new_page.call_args.kwargs['color_scheme'], 'dark')
        self.assertTrue(browser.close.called)
        return lines, words, asked, out.getvalue()

    def test_all_in_one_page(self):
        lines, words, asked, _ = self.run_part(['a', 'b'], [['STARTED', 'STEP a ok', 'STEP b FAILED no shell', 'DONE']])
        self.assertEqual(lines, ['STARTED', 'STEP a ok', 'STEP b FAILED no shell'])
        self.assertEqual((words, asked), (['w1'], [['a', 'b']]))

    def test_a_new_page_after_the_one_a_step_ended(self):
        lines, words, asked, said = self.run_part(['a', 'b', 'c'], [['STARTED', 'STEP a ok'], ['STARTED', 'STEP c ok', 'DONE']])
        self.assertEqual(asked, [['a', 'b', 'c'], ['c']])
        self.assertIn('STEP b FAILED the page ended in it', lines)
        self.assertIn('STEP b FAILED the page ended in it', said)
        self.assertEqual(words, ['w1', 'w2'])

    def test_a_web_ide_that_does_not_start_is_started_once(self):
        lines, _, asked, said = self.run_part(['a', 'b'], [['INFO the page ended: Timeout']])
        self.assertEqual(asked, [['a', 'b']])
        self.assertIn('did not start: INFO the page ended: Timeout', said)


class TheRun(unittest.TestCase):

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = folder.name
        self.site = os.path.join(self.folder, 'web')
        os.makedirs(self.site)
        for name in ('index.html', 'engine.js'):
            with open(os.path.join(self.site, name), 'w') as f:
                f.write(name)
        with zipfile.ZipFile(os.path.join(self.site, 'ide.zip'), 'w') as z:
            z.writestr('boot/Toolset/home.livecodescript', 'script "Home"\n')

    def run_it(self, *options, part=None, env=None):
        """main() with parts whose steps all go well, unless part says what
        one gives."""
        self.parts = []

        def run_part(number, names, url, shots, appearance):
            self.parts.append(names)
            with open(os.path.join(shots, 'p%d.png' % number), 'wb') as f:
                f.write(b'a picture')
            return part(names) if part else (['STARTED'] + ['STEP %s ok' % x for x in names], ['words'])
        out = os.path.join(self.folder, 'out')
        with mock.patch.object(web, 'run_part', run_part), \
                mock.patch.object(web.ui_tour_words, 'lines', return_value=['WORDS g01: too narrow']), \
                mock.patch.dict(os.environ, env or {'GITHUB_ACTIONS': ''}), \
                contextlib.redirect_stdout(io.StringIO()) as said, contextlib.redirect_stderr(said):
            status = web.main(['--site', self.site, '--out', out] + list(options))
        with open(os.path.join(out, 'tour.txt'), encoding='utf-8') as f:
            lines = f.read().splitlines()
        return status, lines, said.getvalue()

    def test_every_step_that_a_page_can_show(self):
        status, lines, said = self.run_it()
        names = [x for x in more.step_names(web.read(more.STEPS)) if x not in web.NOT_HERE]
        self.assertEqual(status, 0)
        self.assertEqual(sorted(x for part in self.parts for x in part), sorted(names))
        self.assertEqual(lines[-2:], ['WORDS g01: too narrow', 'DONE'])
        self.assertIn('%d of %d steps run to their end; not as they want it on a desktop: none' % (
            len(names), len(names)), said)
        self.assertNotIn('IMAGE', said)
        # the script it ran is beside the pictures
        with open(os.path.join(self.folder, 'out', 'oxt_ui_tour.livecodescript'), encoding='utf-8') as f:
            self.assertEqual(f.readline(), 'script "oxt_ui_tour"\n')

    def test_the_tours_own_steps_too(self):
        self.run_it('--with-tour')
        self.assertIn('minimize-restore', [x for part in self.parts for x in part])

    def test_a_step_that_wants_a_desktop_fails_nothing(self):
        names = 'more-menu-file,more-own-print'
        status, lines, said = self.run_it('--only', names, part=lambda x: (
            ['STARTED', 'STEP more-menu-file ok', 'STEP more-own-print FAILED no printer', 'ERROR in a window'], []))
        self.assertEqual((status, lines[-1]), (0, 'DONE'))
        self.assertIn('2 of 2 steps run to their end; not as they want it on a desktop: more-own-print; '
                      'script errors in the IDE\'s windows: 1.', said)

    def test_a_step_that_ended_the_page_or_was_not_run_does(self):
        for its in (['STEP more-menu-edit FAILED the page ended in it'], []):
            with self.subTest(its):
                status, lines, said = self.run_it('--only', 'more-menu-file,more-menu-edit',
                                                  part=lambda x: (['STARTED', 'STEP more-menu-file ok'] + its, []))
                self.assertEqual(status, 1)
                self.assertNotIn('DONE', lines)
                self.assertIn('1 of 2 steps run to their end (not more-menu-edit)', said)

    def test_a_step_there_is_not(self):
        for name in ('more-nothing', web.NOT_HERE[0]):
            with self.subTest(name), self.assertRaises(SystemExit):
                self.run_it('--only', name)

    def test_a_workflows_log_has_the_pictures(self):
        _, _, said = self.run_it('--only', 'more-menu-file', '--appearance', 'dark', env={'GITHUB_ACTIONS': 'true'})
        # as the desktop's has them, for the same programs
        with mock.patch.object(ui_tour, 'log') as log:
            ui_tour.log('::group::Snapshots (1, base64 for tools/ci/print_images.py)')
        self.assertIn(log.call_args.args[0] + '\nIMAGE dark/p1.png 1/1 ', said)
        self.assertIn("::group::The script's lines (dark)\nSTARTED\nSTEP more-menu-file ok\n::endgroup::\n", said)
        self.assertRegex(said, r'(?m)^The added IDE screenshots \(dark\): 1 pictures of the web IDE, 1 of 1 steps ')
        folder = os.path.join(self.folder, 'printed')
        with open(os.path.join(self.folder, 'job.log'), 'w', encoding='utf-8') as f:
            f.write(said)
        with contextlib.redirect_stdout(io.StringIO()):
            print_images.main([os.path.join(self.folder, 'job.log'), folder])
        with open(os.path.join(folder, 'dark-p1.png'), 'rb') as f:
            self.assertEqual(f.read(), b'a picture')

    def test_the_site_in_a_zip(self):
        path = os.path.join(self.folder, 'OXT-Beyond-1.0-web-ide.zip')
        with zipfile.ZipFile(path, 'w') as z:
            for name in os.listdir(self.site):
                z.write(os.path.join(self.site, name), 'OXT-Beyond-1.0-web-ide/' + name)
        found = web.site_folder(path, os.path.join(self.folder, 'unpacked'))
        self.assertEqual(os.path.basename(found), 'OXT-Beyond-1.0-web-ide')
        self.assertEqual(web.site_folder(self.site, ''), self.site)
        os.remove(os.path.join(self.site, 'ide.zip'))
        with self.assertRaises(ValueError):
            web.site_folder(self.site, '')


class InCI(unittest.TestCase):
    """The workflow that takes them, by hand, of a release's web IDE or of
    one that main has built."""

    @classmethod
    def setUpClass(cls):
        import yaml
        cls.workflow = yaml.safe_load(web.read(os.path.join(ROOT, '.github', 'workflows', 'ui-tour.yml')))
        cls.job = cls.workflow['jobs']['tour']
        cls.steps = {x.get('name'): x for x in cls.job['steps']}

    def test_what_runs_for_it_and_what_does_not(self):
        # GitHub's expressions, as Python's
        def value(text, runner, pictures='all'):
            text = re.sub(r'^\${{ *| *}}$', '', text)
            for theirs, ours in (('matrix.runner', repr(runner)), ('inputs.pictures', repr(pictures)), ('&&', 'and'),
                                 ('||', 'or'), ('always()', 'True'), ('runner.os', "'Linux'")):
                text = text.replace(theirs, ours)
            return eval(text, {'startsWith': str.startswith, 'endsWith': str.endswith})
        for runner, machine, platform in (('web', 'ubuntu-24.04', 'web'), ('ubuntu-24.04', 'ubuntu-24.04', 'linux-x86_64'),
                                          ('macos-26', 'macos-26', 'mac-universal')):
            self.assertEqual(value(self.job['runs-on'], runner), machine)
            self.assertEqual(value(self.job['env']['PLATFORM'], runner), platform)
        runs = {pictures: [name for name, x in self.steps.items() if value(x.get('if', 'True'), 'web', pictures)]
                for pictures in ('tour', 'added', 'all')}
        self.assertEqual(runs['all'], ['Check out', 'Download the web IDE', 'Install Playwright and Chromium',
                                       'The added IDE screenshots in the web IDE', 'Review page', 'Upload the screenshots',
                                       'Link in the summary'])
        self.assertEqual(runs['tour'], runs['all'])
        self.assertEqual(runs['added'], runs['all'])
        # and nothing of it for a machine
        self.assertEqual([x for x in runs['all'] if not value(self.steps[x].get('if', 'True'), 'windows-2022')],
                         ['Download the web IDE', 'Install Playwright and Chromium',
                          'The added IDE screenshots in the web IDE'])
        with_tour = self.steps['The added IDE screenshots in the web IDE']['env']['WITH_TOUR']
        self.assertEqual([value(with_tour, 'web', x) for x in ('tour', 'added', 'all')], ['--with-tour', '', '--with-tour'])

    def test_light_and_dark_where_the_page_looks_for_them(self):
        step = self.steps['The added IDE screenshots in the web IDE']
        self.assertIn('for appearance in light dark', step['run'])
        self.assertIn('tools/ci/ui_tour_more_web.py --site "$PACKAGE" $WITH_TOUR ', step['run'])
        self.assertIn('--out "$RUNNER_TEMP/ui-tour/$appearance"', step['run'])
        # through the environment, so that no word of it is run by the shell
        self.assertEqual(step['env']['ONLY'], '${{ inputs.only }}')
        self.assertNotIn('inputs.', step['run'] + self.steps['Download the web IDE']['run'])

    def test_the_browser_is_the_one_the_web_ides_own_check_has(self):
        import yaml
        others = yaml.safe_load(web.read(os.path.join(ROOT, '.github', 'workflows', 'web-ide.yml')))
        theirs = [x for x in others['jobs']['tour']['steps'] if x.get('name') == 'Install Playwright and Chromium'][0]
        ours = self.steps['Install Playwright and Chromium']
        self.assertEqual(ours['env'], theirs['env'])
        self.assertEqual(ours['run'].splitlines()[:2], theirs['run'].splitlines()[:2])

    def test_no_build_starts_for_them(self):
        for name in ('build-linux.yml', 'build-windows.yml', 'build-macos.yml'):
            text = web.read(os.path.join(ROOT, '.github', 'workflows', name))
            for path in (web.LAYER, web.__file__):
                self.assertIn("      - 'tools/ci/%s'\n" % os.path.basename(path), text)

    @unittest.skipIf(sys.platform == 'win32', 'the step runs in bash')
    def test_which_web_ide_it_finds(self):
        """The step, with a gh that has a release v1 with a web IDE, a
        nightly without one, and two runs of main."""
        made = '''#!/bin/bash
echo "gh $*" >> "$GH_SAID"
case "$*" in
  'release list'*) printf 'nightly-9\\nv1\\nv0\\n' ;;
  'release download v1 '*) echo zip > "$RUNNER_TEMP/dist/OXT-Beyond-1-web-ide.zip" ;;
  'release download'*) echo 'no assets match the file pattern' >&2; exit 1 ;;
  'api repos/oxt-beyond/'*'/commits?sha=nightly-9'*) printf 'c3\\nc2\\nc1\\n' ;;
  'api repos/SethMorrowSoftware/'*'/commits?sha=nightly-8'*) printf 'b2\\nb1\\n' ;;
  *'/commits?sha='*) echo 'Not Found' >&2; exit 1 ;;
  'api repos/oxt-beyond/'*'/runs?'*) printf 'c9 109\\nc2 102\\nc2 92\\nc1 101\\n' ;;
  'api repos/SethMorrowSoftware/'*'/runs?'*) printf 'b1 11\\n' ;;
  'run download'*)
    cd "$RUNNER_TEMP/dist" && echo zip > OXT-Beyond-2-web-ide.zip && sha256sum *.zip > SHA256SUMS ;;
esac
'''
        run = self.steps['Download the web IDE']['run']
        for tag, fetched in (('', None), ('v1', None), ('nightly-9', '102 --repo oxt-beyond/beyond-experimental-dev'),
                             ('nightly-8', '11 --repo SethMorrowSoftware/beyond-experimental'), ('nightly-7', '')):
            with self.subTest(tag), tempfile.TemporaryDirectory() as folder:
                with open(os.path.join(folder, 'gh'), 'w', newline='\n') as f:
                    f.write(made)
                os.chmod(os.path.join(folder, 'gh'), 0o755)
                env = dict(os.environ, PATH=folder + os.pathsep + os.environ['PATH'], RUNNER_TEMP=folder, TAG=tag,
                           REPO='SethMorrowSoftware/beyond-experimental', GITHUB_ENV=os.path.join(folder, 'env'),
                           GH_SAID=os.path.join(folder, 'said'))
                proc = subprocess.run(['bash', '--noprofile', '--norc', '-eo', 'pipefail', '-c', run], cwd=ROOT, env=env,
                                      stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=60)
                self.assertEqual(proc.returncode != 0, fetched == '', proc.stdout)
                said = web.read(env['GH_SAID'])
                told = web.read(env['GITHUB_ENV'])
                self.assertIn('RELEASE_TAG=%s\n' % (tag or 'v1'), told)
                if fetched == '':
                    # (no such build: the step fails, and says nothing of a file)
                    self.assertNotIn('PACKAGE=', told)
                    continue
                self.assertRegex(told, r'(?m)^PACKAGE=.*/dist/OXT-Beyond-%d-web-ide\.zip$' % (2 if fetched else 1))
                self.assertEqual(re.findall(r'(?m)^gh run download (.*) --name OXT-Beyond-web-ide ', said),
                                 [fetched] if fetched else [])


if __name__ == '__main__':
    unittest.main()
