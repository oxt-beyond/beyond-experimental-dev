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

"""The real-mouse check of the xTalk Suite's Learn stacks
(tools/examples/learn-clicks.py) waits for what a click must show, and still
fails a click that shows nothing.

The check reads what the window shows from a file the engine writes ten
times a second, when it is free to. A tile's click was followed by one look,
0.6 s later, and its lesson takes 0.4 s to slide in on a machine with nothing
else to do: in the Linux package job of 25 December 2026 "the second tile (go
Addresses) goes to a lesson (Start)" failed on a click that worked. The other
clicks were waited for, two seconds: in the job of 21 December 2026 the window
showed nothing new for about three, and "Back to the script shuts the page of
sxRandomBytes" failed, with the click after it. Holding the engine for 0.45 s
and for 3.1 s at those clicks gives the same lines. What a click must show has
five seconds now (Run.click_until), as in learn-box2d-clicks.py.

These run the driver's own code against a stand-in window that shows what
each click did only some time after it, with the driver's clock, so no
engine and no real time are needed:

  python3 -m unittest discover -s tools/ci/tests
"""

import importlib.util
import os
import re
import unittest

EXAMPLES = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), 'examples')
DRIVER = os.path.join(EXAMPLES, 'learn-clicks.py')


def driver():
    """learn-clicks.py as a module (its name has a dash)"""
    spec = importlib.util.spec_from_file_location('learn_clicks', DRIVER)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class Clock:
    """The driver's clock (the module's time): a sleep is all that passes"""

    def __init__(self):
        self.now = 0.0

    def time(self):
        return self.now

    def sleep(self, seconds):
        self.now += seconds


class Window:
    """A stand-in for the engine, a Learn stack and the probe. The engine
    handles a click, a turn of the wheel or a key `lag` seconds after it is
    made, in the order they were made, and the state shows it from then on:
    a busy machine. `dead` names the controls a click does nothing to (the
    bugs the check is for)."""

    CARDS = ['Start', 'Begin', 'Addresses', 'Reference']
    TILES = {'go Begin': (240, 200, 400, 300), 'go Addresses': (420, 200, 580, 300)}
    ACTIONS = {'back': (700, 600, 760, 630), 'next': (800, 600, 860, 630)}
    BUTTONS = {'lessonRun': (640, 60, 700, 90), 'lessonCopy': (710, 60, 770, 90), 'lessonReset': (780, 60, 840, 90)}
    BACK = (640, 100, 760, 124)
    CALLS = {'Begin': {'oxVersion': (240, 400, 310, 416), 'oxIsReady': (320, 400, 390, 416)},
             'Addresses': {'oxIsValidAddress': (240, 400, 350, 416)}}
    SCRIPT, SCRIPT_RECT = 'on mouseUp | end mouseUp', (640, 130, 1000, 400)
    NAMES = ['oxAdd', 'oxBind', 'oxClose', 'oxDial', 'oxError', 'oxFind', 'oxGet']
    LIST, LINE, SEARCH = (240, 100, 420, 500), 17, (240, 60, 420, 84)

    def __init__(self, module, clock, lag, dead=()):
        self.module, self.clock, self.lag, self.dead = module, clock, lag, set(dead)
        self.card = 'Start'
        self.came = []
        self.sheet = ''
        self.script = self.SCRIPT
        self.result = self.clipboard = self.focus = ''
        self.search = ''
        self.line, self.scroll = 1, 0
        self.mouse = (0, 0)
        self.due = []
        self.handled = []

    def made(self, what):
        self.due.append((self.clock.time() + self.lag, what, self.mouse))

    def go(self, card):
        if card != self.card:
            self.came.append(self.card)
            self.card, self.sheet = card, ''

    def found(self):
        return [n for n in self.NAMES if self.search in n]

    def under(self, x, y):
        """The name of what is at a place on this card"""
        def within(r):
            return r[0] <= x <= r[2] and r[1] <= y <= r[3]
        m = self.module
        if abs(x - m.SIDEBAR_X) < 90:
            line = int(round((y - m.SIDEBAR_Y) / float(m.SIDEBAR_STEP)))
            return 'line ' + self.CARDS[line] if 0 <= line < len(self.CARDS) else ''
        here = dict(self.ACTIONS)
        if self.card == 'Start':
            here.update(self.TILES)
        elif self.card == 'Reference':
            here.update({'refList': self.LIST, 'refSearch': self.SEARCH})
        else:
            here.update(self.BUTTONS)
            here.update(self.CALLS[self.card])
            here['lessonScript'] = self.SCRIPT_RECT
            if self.sheet:
                here['lessonBack'] = self.BACK
        for name, r in here.items():
            if within(r):
                return name
        return ''

    def handle(self):
        while self.due and self.due[0][0] <= self.clock.time():
            _, what, (x, y) = self.due.pop(0)
            if what[0] == 'type':
                if self.focus == 'lessonScript':
                    self.script += what[1]
                elif self.focus == 'refSearch':
                    self.search, self.line = self.search + what[1], 1
                continue
            if what == ('key', 'BackSpace'):
                self.search, self.line = self.search[:-1], 1
                continue
            if what[0] == 'key':
                continue
            name = self.under(x, y)
            if name in self.dead:
                continue
            self.handled.append(name)
            if what[0] == 'wheel':
                self.scroll += 54 if name == 'refList' else 0
            elif name.startswith('line ') or name.startswith('go '):
                self.go(name.split(' ', 1)[1])
            elif name == 'back' and self.came:
                self.card, self.sheet = self.came.pop(), ''
            elif name == 'next':
                self.go(self.CARDS[self.CARDS.index(self.card) + 1])
            elif name == 'lessonRun':
                self.result = '42'
            elif name == 'lessonCopy':
                self.clipboard = self.script
            elif name == 'lessonReset':
                self.script = self.SCRIPT
            elif name == 'lessonBack':
                self.sheet = ''
            elif name in ('lessonScript', 'refSearch'):
                self.focus = name
            elif name == 'refList':
                self.line = 1 + (y - self.LIST[1]) // self.LINE
            elif name:
                self.sheet = name

    def state(self):
        self.handle()

        def places(what):
            return ''.join('%s:%d,%d,%d,%d;' % ((name,) + r) for name, r in what.items())
        buttons = dict(self.BUTTONS, **({'lessonBack': self.BACK} if self.sheet else {}))
        actions = dict(self.ACTIONS, **(self.TILES if self.card == 'Start' else {}))
        found = self.found()
        return {'card': self.card,
                'learn': {'Start': 'front', 'Reference': 'reference'}.get(self.card, 'lesson'),
                'status': 'OnionXT is loaded',
                'actions': places(actions), 'buttons': places(buttons),
                'calls': places(self.CALLS.get(self.card, {})),
                'script': self.script, 'own': 'true' if self.script == self.SCRIPT else 'false',
                'scriptrect': '%d,%d,%d,%d' % self.SCRIPT_RECT,
                'result': self.result, 'expect': '^42$', 'clipboard': self.clipboard, 'focus': self.focus,
                'sheet': 'true' if self.sheet else 'false', 'sheettext': self.sheet + '()' if self.sheet else '',
                'reflist': ' | '.join(found), 'reftext': found[self.line - 1] + '(): what it does' if found else '',
                'refhilite': str(self.line), 'refscroll': str(self.scroll), 'refsearch': self.search,
                'refrect': '%d,%d,%d,%d' % self.LIST, 'refsearchrect': '%d,%d,%d,%d' % self.SEARCH,
                'refline3': '%d,%d,%d,%d' % (self.LIST[0], self.LIST[1] + 2 * self.LINE,
                                             self.LIST[2], self.LIST[1] + 3 * self.LINE - 1)}


def stand_in(module, window):
    """The driver's own Run (its click, click_until, answer and wait_for),
    with the window in place of the screen, the mouse and the state file"""

    class StandIn(module.Run):
        def __init__(self):
            self.fails = 0
            self.dx = self.dy = 0
            self.results = []

        def state(self):
            return window.state()

        def xdo(self, *words):
            window.handle()
            if words[0] == 'mousemove':
                window.mouse = (words[1], words[2])
            elif words[0] == 'click':
                window.made(('click',) if words[1] == 1 else ('wheel',))
            elif words[0] == 'type':
                window.made(('type', words[-1]))
            else:
                window.made(('key', words[1]))

        def shot(self, name):
            pass

        def check(self, ok, what, detail=''):
            self.results.append((bool(ok), what, detail))
            self.fails += 0 if ok else 1
            return ok

    return StandIn()


class Waits(unittest.TestCase):

    def a_window(self, lag, dead=()):
        module = driver()
        clock = Clock()
        module.time = clock
        window = Window(module, clock, lag, dead)
        return module, clock, window, stand_in(module, window)

    def every_click(self, module, run):
        """What click_stack does once the stack is open"""
        cards = Window.CARDS
        module.front(run, cards)
        for index, name in enumerate(cards[1:-1], 1):
            module.lesson(run, index, name, index == 1)
        module.reference(run, len(cards) - 1, cards[-1])
        module.next_back(run, cards)

    def failed(self, run):
        return [(what, detail) for ok, what, detail in run.results if not ok]

    # -- clicks that work, shown late

    def test_a_window_that_answers_at_once(self):
        module, clock, window, run = self.a_window(0.05)
        self.every_click(module, run)
        self.assertEqual(self.failed(run), [])
        self.assertEqual(len(run.results), 34)

    def test_a_window_that_answers_late_passes(self):
        # (0.7 s is later than the one look a tile's click had; 3.1 s is
        # later than the two seconds every other click had)
        for lag in (0.7, 3.1):
            with self.subTest(lag=lag):
                module, clock, window, run = self.a_window(lag)
                self.every_click(module, run)
                self.assertEqual(self.failed(run), [])
                self.assertEqual(len(run.results), 34)

    def test_the_state_read_once_is_the_one_from_before_the_click(self):
        module, clock, window, run = self.a_window(0.7)
        where = module.middle(Window.TILES['go Addresses'])
        self.assertEqual(run.click(*where, settle=0.6).get('card'), 'Start')
        clock.sleep(1)
        self.assertEqual(run.state().get('card'), 'Addresses')

    def test_a_click_that_answers_at_once_costs_no_wait(self):
        module, clock, window, run = self.a_window(0.05)
        run.click_until(*module.middle(Window.TILES['go Addresses']), lambda s: s.get('card') == 'Addresses')
        self.assertLess(clock.now, 0.5)

    # -- a click that does not work still fails

    def test_a_tile_that_goes_nowhere_fails(self):
        module, clock, window, run = self.a_window(0.05, dead=['go Addresses'])
        module.front(run, Window.CARDS)
        self.assertEqual(self.failed(run), [('the second tile (go Addresses) goes to a lesson', 'Start')])
        # it had the whole wait, and no more
        self.assertGreater(clock.now, module.ANSWER)
        self.assertLess(clock.now, module.ANSWER + 2)

    def test_a_call_without_a_page_fails(self):
        module, clock, window, run = self.a_window(0.05, dead=['oxIsReady'])
        module.lesson(run, 1, 'Begin', False)
        self.assertEqual(self.failed(run), [('Begin: a click on oxIsReady opens its page', '')])

    def test_a_page_that_stays_open_fails(self):
        module, clock, window, run = self.a_window(0.05, dead=['lessonBack'])
        module.lesson(run, 2, 'Addresses', False)
        self.assertEqual(self.failed(run), [('Addresses: Back to the script shuts the page of oxIsValidAddress', '')])

    def test_every_other_click_that_does_nothing_fails(self):
        for dead, said in (('lessonCopy', 'Begin: Copy puts the script on the clipboard'),
                           ('lessonScript', 'Begin: a click in the script opens it for typing'),
                           ('lessonReset', 'Begin: Reset puts the lesson\'s script back'),
                           ('refList', 'the wheel scrolls the list'),
                           ('refSearch', 'a search for oxDial keeps the names that match'),
                           ('next', 'Next goes to the next lesson'),
                           ('line Reference', 'the last line of the sidebar is the Reference')):
            with self.subTest(dead=dead):
                module, clock, window, run = self.a_window(0.05, dead=[dead])
                self.every_click(module, run)
                self.assertIn(said, [what for what, detail in self.failed(run)])

    def test_a_broken_stack_fails_in_good_time(self):
        # (seven stacks are clicked in a job of 14 minutes: were each click
        # of a stack that does nothing given five seconds, it would end in
        # the job's time running out, not in its FAIL lines)
        module, clock, window, run = self.a_window(0.05, dead=['oxVersion', 'oxIsReady', 'oxIsValidAddress'])
        for _ in range(20):
            module.lesson(run, 1, 'Begin', False)
        self.assertEqual(run.fails, 40)
        self.assertLess(clock.now, 3 * module.ANSWER + 37 * (module.BRIEF + 1) + 20 * 3)


class TheDriver(unittest.TestCase):

    def test_no_check_reads_the_state_a_fixed_moment_after_a_click(self):
        with open(DRIVER, encoding='utf-8') as f:
            text = f.read()
        checks = text.split('\ndef go_card(', 1)[1].split('\ndef click_stack(', 1)[0]
        self.assertGreater(len(re.findall(r'run\.click_until\(|run\.answer\(', checks)), 14)
        self.assertEqual(re.findall(r'\n *\w+ = (?:run\.(?:click|type|key)|go_card)\(.*', checks), [])


if __name__ == '__main__':
    unittest.main()
