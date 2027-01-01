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

"""tools/ci/ui_tour_more.py and tools/ci/ui-tour-more.livecodescript, the
IDE tour's added steps, which no build runs: what would break them
unseen is checked here.

The script, read as text: every step it lists has a handler, and every
handler a step; what it uses of the tour's script and of the IDE's is
still there; and no two of its pictures have one name. The program, with
a made-up screen, mouse and keyboard: which part of the screen has
changed, a menu and its submenu opened, photographed and closed, what is
said when nothing opens or nothing closes it, a session of the IDE that
says nothing any more, a new session for the steps after one that ended
it, the pictures in a workflow's log, and a screen the system scales. The
workflow that takes the pictures. And each system's own part, on that
system: the screen can be looked at (Windows, macOS), and the scripts for
the Mac's mouse, keyboard and menus compile (macOS).

  python3 -m unittest discover -s tools/ci/tests
"""

import base64
import contextlib
import ctypes
import inspect
import io
import json
import os
import random
import re
import struct
import subprocess
import sys
import tempfile
import time
import unittest
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))

import drawing_diff  # noqa: E402
import print_images  # noqa: E402
import test_everyday_tasks as everyday  # noqa: E402
import ui_tour  # noqa: E402
import ui_tour_more as more  # noqa: E402
import ui_tour_page  # noqa: E402
import ui_tour_words  # noqa: E402
from test_script_local_order import code_lines  # noqa: E402

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..')
HANDLER = re.compile(r'^(?:private )?(?:on|command|function) (\w+)', re.M)


def read(path):
    with open(path, encoding='utf-8') as f:
        return f.read()


class Object(dict):
    """One of GitHub's objects: what it does not have is null."""

    def __missing__(self, name):
        return None


def value(expression, **known):
    """What an expression of a workflow is, by Python's rules, which are
    GitHub's for those of ui-tour.yml. known: matrix_runner for
    matrix.runner, and so on."""
    text = re.sub(r'^\${{ *| *}}$', '', expression).replace('&&', 'and').replace('||', 'or')
    text = re.sub(r'\b(matrix|inputs|runner)\.(\w+)', r'\1_\2', text)
    return eval(text, dict(known, startsWith=str.startswith, endsWith=str.endswith, contains=str.__contains__,
                           fromJSON=lambda x: json.loads(x, object_hook=Object), always=lambda: True))


def run_step(step, folder, programs, cwd=ROOT, **env):
    """A step of a workflow, in bash as GitHub starts it, with programs
    ({name: its script}) in front of the system's: (its exit status, what
    it printed)."""
    for name, script in programs.items():
        path = os.path.join(folder, name)
        with open(path, 'w', newline='\n') as f:
            f.write(script)
        os.chmod(path, 0o755)
    ran = subprocess.run(['bash', '--noprofile', '--norc', '-eo', 'pipefail', '-c', step['run']], cwd=cwd,
                         env=dict(os.environ, PATH=folder + os.pathsep + os.environ['PATH'], RUNNER_TEMP=folder,
                                  GITHUB_ENV=os.path.join(folder, 'env'), **env),
                         stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=60)
    return ran.returncode, ran.stdout.decode()


def bmp_file(picture, bits, down=False, order=None, masks=None):
    """A BMP file of a picture, its rows from the top down or from the
    bottom up as most are; order: masks for the places of red, green and
    blue in a pixel's four bytes."""
    width, height, rgba = picture
    if order:
        masks = [0xFF << 8 * at for at in order]
    rows = []
    for y in range(height) if down else reversed(range(height)):
        row = b''
        for x in range(width):
            colours, pixel = rgba[4 * (y * width + x):][:3], bytearray(bits // 8)
            for colour, at in zip(colours, order or (2, 1, 0)):
                pixel[at] = colour
            row += pixel
        rows.append(row.ljust((width * bits + 31) // 32 * 4, b'\0'))
    extra = struct.pack('<3I', *masks) if masks else b''
    start = 54 + len(extra)
    size = start + sum(map(len, rows))
    return (b'BM' + struct.pack('<IHHI', size, 0, 0, start) +
            struct.pack('<IiiHHIIiiII', 40, width, -height if down else height, 1, bits, 3 if masks else 0,
                        0, 0, 0, 0, 0) + extra + b''.join(rows))


class TheScript(unittest.TestCase):

    @classmethod
    def setUpClass(cls):
        cls.tour = read(ui_tour.SCRIPT)
        cls.more = read(more.STEPS)
        cls.names = more.step_names(cls.more)
        cls.handlers = HANDLER.findall(cls.more)
        cls.code = '\n'.join(code_lines(cls.more))

    def test_every_step_has_a_handler_and_every_handler_a_step(self):
        self.assertGreater(len(self.names), 100)
        self.assertEqual(len(self.names), len(set(self.names)))
        steps = ['tour_' + x.replace('-', '_') for x in self.names]
        self.assertEqual(sorted(steps), sorted(x for x in self.handlers if x.startswith('tour_')))

    def test_a_step_of_the_systems_dialogs_is_after_all_others(self):
        # one that nothing closes ends the session of the IDE
        system = [x.startswith('more-system-') for x in self.names]
        self.assertTrue(any(system))
        self.assertEqual(system, sorted(system))

    def test_the_two_scripts_are_one(self):
        both = more.compose(self.tour, self.more)
        self.assertEqual(both.split('\n')[0], self.tour.split('\n')[0])
        self.assertEqual(re.findall(r'(?m)^constant kSteps = "([^"]*)"$', both), [','.join(self.names)])
        self.assertTrue(both.endswith(self.more))
        # each step starts from the same state
        self.assertRegex(both, r'(?m)^      try\n         moreStart tStep\n         dispatch tHandler to me\n')
        # and with each picture the words in its window are measured
        self.assertRegex(both, r'(?m)^   tourRecord "SHOT" && pFile & "\.png" && pRect\n'
                               r'   moreWords pRect, pFile\nend tourShotRect$')
        self.assertLessEqual({'moreStart', 'moreWords'}, set(self.handlers))
        # (the engine takes the first of two handlers of one name)
        found = [x.lower() for x in HANDLER.findall(both)]
        self.assertEqual(sorted(x for x in set(found) if found.count(x) > 1), [])
        # and a name declared twice is a script that does not compile
        declared = []
        for line in code_lines(both):
            m = re.match(r'(?:local|constant|global) (.*)', line)
            if m:
                declared += [x.split('=')[0].strip().lower() for x in re.sub(r'"[^"]*"', '', m.group(1)).split(',')]
        self.assertEqual(sorted(x for x in set(declared) if declared.count(x) > 1), [])

    def test_the_tours_own_steps_before_the_added_ones(self):
        own = more.step_names(self.tour, 'kSteps')
        names = more.all_steps(self.tour, self.more, with_tour=True)
        # but for its last, which on the Mac leaves the IDE in the background
        self.assertEqual(names, own[:-1] + self.names + own[-1:])
        self.assertEqual(own[-1], 'background-default')
        both = more.compose(self.tour, self.more, with_tour=True)
        self.assertEqual(re.findall(r'(?m)^constant kSteps = "([^"]*)"$', both), [','.join(names)])
        self.assertEqual([x for x in names if x in self.names], [x for x in names if x.startswith('more-')])

    def test_a_step_of_the_tours_has_the_sample_stack(self):
        """In a session after the one that a step ended, or with --only, the
        steps before it have not made it: moreStart does, for the steps
        that use it and do not make it themselves."""
        bodies = {m.group(1).lower(): '\n'.join(code_lines(m.group(2))) for m in re.finditer(
            r'(?ms)^(?:private )?(?:on|command|function) (\w+)([^\n]*\n.*?)^end \1$', self.tour)}
        start = re.search(r'(?ms)^command moreStart .*?^end moreStart$', self.more).group(0)
        made = re.findall(r'if pStep is "([\w-]+)" then get tourSampleStack\(\)', start)
        lacking = []
        for step in more.step_names(self.tour, 'kSteps'):
            reached, left = set(), ['tour_' + step.replace('-', '_')]
            while left:
                name = left.pop()
                if name not in reached:
                    reached.add(name)
                    left += [x for x in set(re.findall(r'\w+', bodies[name].lower())) if x in bodies]
            # (tourInFront looks whether it is there)
            uses = any(re.search(r'\bkSample\b', bodies[x]) for x in reached - {'tourinfront', 'toursamplestack'})
            if uses and 'toursamplestack' not in reached:
                lacking.append(step)
        self.assertEqual(lacking, made)

    def test_a_script_without_its_list_is_told(self):
        with self.assertRaises(ValueError):
            more.compose('script "x"\n', self.more)
        with self.assertRaises(ValueError):
            more.compose(self.tour, 'constant kMoreSteps = "a"\nconstant kMoreSteps = "b"\n')
        with self.assertRaises(ValueError):
            more.compose(self.tour.replace('dispatch tHandler to me', 'send tHandler to me'), self.more)
        with self.assertRaises(ValueError):
            more.compose(self.tour.replace('tourRecord "SHOT"', 'tourRecord "PICTURE"'), self.more)

    def test_what_it_uses_of_the_tours_is_there(self):
        theirs = {x.lower() for x in HANDLER.findall(self.tour)}
        used = {x for x in re.findall(r'\btour[A-Z]\w*', self.code)}
        self.assertIn('tourShotStack', used)
        self.assertEqual(sorted(x for x in used if x.lower() not in theirs), [])
        # its script locals and constants: one that is renamed there is no
        # error here, but a word like any other, whose value is itself
        used = set(re.findall(r'\b[sk][A-Z]\w*', re.sub(r'"[^"]*"', '', self.code)))
        self.assertLessEqual({'sOut', 'sStep', 'sWatchdog', 'kSample'}, used)
        declared = set()
        for text in (self.tour, self.more):
            for line in re.findall(r'(?m)^(?:local|constant) (.*)', text):
                declared |= set(re.findall(r'\b[sk][A-Z]\w*', re.sub(r'"[^"]*"', '', line)))
        self.assertEqual(sorted(used - declared), [])

    def test_what_it_uses_of_the_ides_is_there(self):
        """The handlers and the stacks of the IDE it names: one that is
        renamed there fails a step, months later, on the day somebody
        wants the pictures."""
        named = set(re.findall(r'\b(revIDE[A-Z]\w+|revDebugger\w+|AddDataGridToStack)\b', self.code))
        named |= set(re.findall(r'\b(?:dispatch|send) (?:function )?"(\w+)"', self.more))
        named |= set(re.findall(r'\bstack "(\w+)"', self.more))
        named |= set(re.findall(r'\bmoreEditorModal "(\w+)"', self.more))
        self.assertGreater(len(named), 40)
        ours = {x.lower() for x in HANDLER.findall(more.compose(self.tour, self.more))} | {'oxt_ui_tour', 'home'}
        missing = {x.lower(): x for x in named if x.lower() not in ours}
        # (a message of the engine's, or a stack of a run's own)
        for name in ('mousedown', 'mouseup', 'menupick'):
            missing.pop(name, None)
        for folder, _, files in os.walk(os.path.join(ROOT, 'ide')):
            for name in files:
                if not name.endswith(('.livecodescript', '.rev', '.livecode', '.oxtstack')):
                    continue
                with open(os.path.join(folder, name), 'rb') as f:
                    data = f.read().lower()
                # (the tour calls them by the names from before too)
                for x in [x for x in missing if x.encode() in data or x[:3] == 'rev' and b'oxt' + x[3:].encode() in data]:
                    del missing[x]
            if not missing:
                break
        self.assertEqual(sorted(missing.values()), [])

    def test_the_pictures_names(self):
        written = re.findall(r'"(g\d\d-[^"]*)"', self.more)
        whole = [x for x in written if not x.endswith('-')]
        self.assertGreater(len(whole), 90)
        self.assertEqual(sorted(x for x in set(whole) if whole.count(x) > 1), [])
        for x in written:
            self.assertRegex(x, r'\Ag(0[1-9]|1[0-8])-[a-z0-9-]+\Z')
        # one folder may hold both kinds: none is the tour's
        self.assertEqual([x for x in whole if '"%s"' % x in self.tour], [])

    def test_ascii(self):
        self.more.encode('ascii')

    def test_no_else_on_its_own_line_after_a_one_line_if(self):
        # (such a script does not compile: test_everyday_tasks.py says why)
        self.assertEqual(everyday.EverydayTasksScript.one_line_ifs_before_else(self.more), [])

    def test_a_window_is_waited_for(self):
        # (moreWindow): one that opened later than it was looked for, once,
        # on a busy computer, was a step that failed
        self.assertIn('\nfunction moreWindow pName, pMilliseconds\n', self.more)
        self.assertEqual(re.findall(r'(?m)^ *tourWait \d+\n *put tourStackNamed\(.*', self.more), [])

    def test_a_menus_place_is_worked_out_in_one_way(self):
        # the left and the top of a window and a place on its card do not
        # make a place on the screen: on the Mac the card of a window with
        # menus is scrolled up by their height, and a press lands below
        calls = [x.strip() for x in self.code.splitlines() if x.strip().startswith('moreMenuAt ')]
        self.assertGreater(len(calls), 4)
        for call in calls:
            self.assertRegex(call, r'\AmoreMenuAt moreOnScreen\(')
        self.assertRegex(self.code, r'(?m)^function moreOnScreen pStack, pX, pY\n(?:   .*\n)*   return .*the top of stack pStack \+ '
                                    r'pY - the vScroll of stack pStack\)$')
        # (and so for a press on something else, by the script itself)
        presses = [x.strip() for x in self.more.splitlines() if x.strip().startswith('moreHand ') and '"press"' in x]
        self.assertGreater(len(presses), 1)
        for press in presses:
            self.assertIn('"press" && moreOnScreen(', press)

    def test_the_screen_is_not_locked_when_the_script_editor_is_used(self):
        # a window moved while it is locked is not where its rect says, and
        # a menu was looked for beside it
        opens = [x.strip() for x in self.code.splitlines() if 'revIDEEditScriptOfObject' in x]
        self.assertEqual(opens, ['revIDEEditScriptOfObject pObject'])
        self.assertRegex(self.code, r'(?m)^command moreEditScript pObject, @rSE\n(?:   .*\n)*?      revIDEEditScriptOfObject pObject\n'
                                    r'(?:   .*\n)*   tourUnlockScreen sStep\n   tourOnScreen rSE\n')

    def test_the_script_editor_has_its_script_before_it_is_used(self):
        # its window opened without one, once: no breakpoint could be set in
        # it, and the step failed. It is waited for, and asked for again
        handler = re.search(r'(?ms)^command moreEditScript .*?^end moreEditScript$', self.more).group(0)
        tries, asks = handler.index('repeat with tTry = 1 to 2\n'), handler.index('revIDEEditScriptOfObject pObject\n')
        waits = handler.index('repeat while moreEdited(rSE) is empty and the milliseconds < tUntil\n')
        enough = handler.index('if moreEdited(rSE) is not empty then exit repeat\n')
        self.assertLess(tries, asks)
        self.assertLess(asks, waits)
        self.assertLess(waits, enough)
        self.assertLess(enough, handler.index('tourRecord "INFO the script editor opened without a script'))
        # (the editor's own answer)
        self.assertRegex(self.more, r'(?m)^function moreEdited pSE\n(?:   .*\n)*      dispatch "revSEGetCurrentObject" to stack pSE\n')
        editor = read(os.path.join(ROOT, 'ide', 'Toolset', 'palettes', 'script editor', 'behaviors',
                                   'revsestackbehavior.livecodescript'))
        self.assertRegex(editor, r'(?m)^command oxtSEGetCurrentObject$')

    def test_the_message_watcher_is_closed_with_its_messages(self):
        # moreClose holds them back, and one of them ends the watching: with
        # it on, the steps after this one had another IDE than the user has
        self.assertRegex(self.code, r'(?m)^   if there is a stack tMW and [^\n]* then close stack tMW$')
        self.assertIn('\n   if the messageMessages then throw ', self.code)
        for closed in re.findall(r'(?m)^ *moreClose (.*)$', self.code):
            self.assertNotIn('tMW', closed)

    def test_the_script_editor_is_closed_without_a_message_to_come(self):
        # it brings its panes up to date half a second after the last key; by
        # then the next step has deleted the stack whose script it showed
        self.assertRegex(self.more, r'(?m)^command moreCloseEditor pSE\n(?:   .*\n)*'
                                    r'   send "cancelPendingMessages" to group "Editor" [^\n]*\n   close stack pSE\n')
        self.assertNotRegex(self.code, r'close stack tSE\b')
        self.assertRegex(self.more, r'(?m)^command moreStart .*\n(?:   .*\n)*   moreCloseEditor tourStackNamed\("revNewScriptEditor"\)\n')

    def test_the_list_of_completions_is_waited_for_and_put_away(self):
        # on a slow Mac it came after the picture, and stayed over the next ones
        step = re.search(r'(?ms)^on tour_more_se_completions$.*?^end tour_more_se_completions$', self.more).group(0)
        waits, takes = step.index('until moreListOpen()'), step.index('tourShotRect')
        puts_away, switches_off = step.index('"ideAutocompleteCancelFind"'), step.rindex('"Options|Autocomplete"')
        self.assertLess(waits, takes)
        self.assertLess(takes, puts_away)
        self.assertLess(puts_away, switches_off)
        self.assertRegex(self.more, r'(?m)^function moreListOpen$')

    def test_the_script_editors_help_may_be_one_line(self):
        self.assertIn('\n   put word 1 to 3 of ("opened 5000" && pLeast) & return after tActs\n', self.more)
        editor = re.search(r'(?ms)^command moreEditorMenu .*?^end moreEditorMenu$', self.more).group(0)
        self.assertIn('\n   if pMenu is "Help" then put "60x20" into tLeast\n', editor)
        self.assertRegex(editor, r'(?m)^ *moreMenuAt .*, pFile, false, empty, empty, tLeast$')

    def handler(self, name):
        """The text of a command or function of the script."""
        return re.search(r'(?ms)^(command|function|on) %s\b.*?^end %s$' % (name, name), read(more.STEPS)).group(0)

    def test_a_press_that_opens_nothing_says_what_the_ide_was_about(self):
        # more-assistant-menus, 27 December 2026: late in a long session its
        # menu did not open within 5 seconds, on Windows and the Mac, and
        # nothing in the log told a busy IDE from a press that went elsewhere
        self.assertRegex(self.handler('moreHandDone'), r'if tFailed is not empty then\n +moreWhatHolds\n +throw tFailed')
        self.assertIn('put max(sMoreBusy, the milliseconds - tStart - 100) into sMoreBusy', self.handler('moreHandSaid'))
        holds = self.handler('moreWhatHolds')
        for told in ('sMoreBusy', 'the screenMouseLoc', 'the mouseStack', 'the openStacks', 'the pendingMessages'):
            self.assertIn(told, holds)

    def test_the_assistants_menu_has_a_second_press_and_its_window_is_closed(self):
        # it stayed open after the press that failed, over the stack of a
        # later step (background-default, macOS 15 and 26, 27 December 2026)
        step = self.handler('tour_more_assistant_menus')
        first, second = step.index('"g18-assistant-more"'), step.index('"g18-assistant-more-second-press"')
        self.assertLess(first, second)
        self.assertRegex(step, r'throw tFirst & "; a second press opened it"')
        self.assertRegex(step, r'(?s)else if not tWasOpen then\n.*?moreClose kXtaSettings & return & kXtaWindow\n   end if')

    def test_the_mouse_comes_onto_the_menu_bar_from_elsewhere(self):
        self.assertRegex(self.code, r'(?m)^command moreMenubar .*\n(?:   .*\n)*   tourMouseAway\n(?:   .*\n)*   moreMenuAt ')

    def test_the_ide_is_in_front_when_a_menu_opens(self):
        self.assertIn('\n   if the platform is among the items of "MacOS,Win32" then return "front" && the processID & return\n',
                      self.more)
        # what waits for something to open looks first, and before that it
        # has the IDE in front
        opening = [x for x in self.more.replace(' \\\n', ' ').splitlines() if '"look"' in x]
        self.assertGreater(len(opening), 3)
        for line in opening:
            self.assertRegex(line, r'\A *(moreHand|put) moreInFront\(\) & ')

    def test_a_menus_item_is_one_of_the_ides(self):
        # the submenus' items, and what is picked in a menu
        menus = read(os.path.join(ROOT, 'ide', 'Toolset', 'palettes', 'menubar', 'revmenubar.livecodescript'))
        items = re.findall(r'(?m)^   moreMenubar "\w+", "[^"]+", "([^"]+)"$', self.more)
        self.assertEqual(len(items), 5)
        for item in items + ['Browse Recent Files...', 'Image Library']:
            self.assertIn(item, menus)


class ThePictures(unittest.TestCase):

    def picture(self, width, height, seed=1):
        return width, height, bytes(random.Random(seed).randrange(256) for _ in range(4 * width * height))

    def with_pixels(self, picture, points, chance):
        """picture with a bit of one of the colours of each point another"""
        width, height, rgba = picture
        rgba = bytearray(rgba)
        for x, y in points:
            rgba[4 * (y * width + x) + chance.randrange(3)] ^= 1 << chance.randrange(8)
        return width, height, bytes(rgba)

    def test_what_changed(self):
        old = self.picture(37, 21)
        self.assertIsNone(more.changed(old, old))
        self.assertEqual(more.changed_tiles(old, old), set())
        chance = random.Random(7)
        for _ in range(200):
            points = [(chance.randrange(37), chance.randrange(21)) for _ in range(chance.randrange(1, 5))]
            points = list(dict.fromkeys(points))
            new = self.with_pixels(old, points, chance)
            xs, ys = [x for x, y in points], [y for x, y in points]
            self.assertEqual(more.changed(old, new), (min(xs), min(ys), max(xs) + 1, max(ys) + 1))
            self.assertEqual(more.changed_tiles(old, new), {(x - x % 16, y - y % 16) for x, y in points})

    def test_a_screen_of_another_size_has_all_changed(self):
        old, new = self.picture(20, 10), self.picture(40, 20)
        self.assertEqual(more.changed(old, new), (0, 0, 40, 20))
        self.assertEqual(more.changed_tiles(old, new), {(x, y) for x in (0, 16, 32) for y in (0, 16)})
        self.assertEqual(more.largest_part(old, new), (0, 0, 40, 20))

    def test_the_part_that_opened(self):
        old = self.picture(240, 120)
        self.assertIsNone(more.largest_part(old, old))

        def with_boxes(*boxes):
            points = [(x, y) for box in boxes for x in range(box[0], box[2]) for y in range(box[1], box[3])]
            return self.with_pixels(old, points, random.Random(3))
        menu, clock = (21, 13, 90, 77), (190, 2, 231, 15)
        self.assertEqual(more.largest_part(old, with_boxes(menu)), menu)
        self.assertEqual(more.largest_part(old, with_boxes(menu, clock)), menu)
        self.assertEqual(more.changed(old, with_boxes(menu, clock)), (21, 2, 231, 77))
        # a menu is one part when its words and its keys are apart by less
        # than two tiles, or its border goes round both
        self.assertEqual(more.largest_part(old, with_boxes((16, 16, 48, 80), (64, 16, 80, 80))), (16, 16, 80, 80))
        self.assertEqual(more.largest_part(old, with_boxes((16, 16, 48, 80), (80, 16, 96, 80))), (16, 16, 48, 80))
        border = (4, 5, 180, 6), (4, 99, 180, 100), (4, 5, 5, 100), (179, 5, 180, 100)
        self.assertEqual(more.largest_part(old, with_boxes((16, 16, 48, 80), (120, 16, 160, 80), *border)),
                         (4, 5, 180, 100))
        # and is found at the screen's own edges
        self.assertEqual(more.largest_part(old, with_boxes((200, 60, 240, 120), (0, 0, 9, 9))), (200, 60, 240, 120))

    def test_the_part_beside_the_mouse(self):
        old = self.picture(240, 176)

        def beside(x, *boxes):
            points = [(x, y) for box in boxes for x in range(box[0], box[2]) for y in range(box[1], box[3])]
            return more.part_beside(old, self.with_pixels(old, points, random.Random(3)), x)
        item, before = (20, 60, 120, 82), (20, 20, 120, 42)
        self.assertIsNone(beside(70))
        # an item that lights up, and one that is lit no more
        self.assertIsNone(beside(70, item))
        self.assertIsNone(beside(70, item, before))
        # its submenu, but for the rows of tiles the item is in: below it,
        # above it, or on the other side
        self.assertEqual(beside(70, item, (117, 57, 200, 140)), (117, 96, 200, 140))
        self.assertEqual(beside(70, item, before, (117, 57, 200, 140)), (117, 96, 200, 140))
        self.assertEqual(beside(150, (100, 100, 200, 122), (20, 3, 102, 124)), (20, 3, 102, 96))
        # one no higher than its item cannot be told from it
        self.assertIsNone(beside(70, item, (117, 58, 200, 84)))
        # what is on both sides of the mouse is not beside it
        self.assertIsNone(beside(70, (20, 100, 63, 160), (81, 100, 200, 160)))
        # and all of a screen of another size is where the mouse is
        self.assertIsNone(more.part_beside(old, self.picture(80, 40), 40))

    def test_a_part_of_it(self):
        picture = self.picture(12, 9)
        width, height, rgba = more.crop(picture, (3, 2, 8, 6))
        self.assertEqual((width, height, len(rgba)), (5, 4, 80))
        self.assertEqual(rgba[:4], picture[2][4 * (2 * 12 + 3):4 * (2 * 12 + 4)])
        self.assertEqual(rgba[-4:], picture[2][4 * (5 * 12 + 7):4 * (5 * 12 + 8)])
        # a margin that is off the screen is left out
        self.assertEqual(more.crop(picture, more.grow((3, 2, 8, 6), 5))[:2], (12, 9))
        with self.assertRaises(more.HandError):
            more.crop(picture, (40, 2, 50, 6))

    def test_boxes(self):
        self.assertEqual(more.area(None), 0)
        self.assertEqual(more.area((1, 2, 4, 7)), 15)
        self.assertEqual(more.meet((0, 0, 10, 10), (5, 6, 20, 20)), (5, 6, 10, 10))
        self.assertIsNone(more.meet((0, 0, 10, 10), (10, 0, 20, 10)))
        self.assertIsNone(more.meet(None, (10, 0, 20, 10)))

    def test_windows_pixels(self):
        self.assertEqual(more.from_bgrx(bytes([1, 2, 3, 0, 4, 5, 6, 9])), bytes([3, 2, 1, 255, 6, 5, 4, 255]))

    def test_a_bmp_file(self):
        picture = self.picture(5, 3)
        whole = picture[:2] + (bytes(255 if i % 4 == 3 else x for i, x in enumerate(picture[2])),)
        for bits in (24, 32):
            for down in (False, True):
                self.assertEqual(more.read_bmp(bmp_file(picture, bits, down)), whole)
        # with masks that say where the colours are, in the usual places or not
        for order in ((2, 1, 0), (0, 1, 2), (3, 2, 1)):
            self.assertEqual(more.read_bmp(bmp_file(picture, 32, order=order)), whole)

    def test_what_is_no_such_bmp_file(self):
        good = bmp_file(self.picture(5, 3), 24)
        for bad, why in ((drawing_diff.write_png(5, 3, self.picture(5, 3)[2]), 'not a BMP file'), (b'', 'not a BMP'),
                         (good[:-1], 'cut short'), (good[:28] + b'\x08\0' + good[30:], 'a BMP file of 8 bits'),
                         (good[:30] + b'\x01' + good[31:], 'compression 1'),
                         (bmp_file(self.picture(5, 3), 32, masks=(0x7C00, 0x3E0, 0x1F)), 'less than 8 bits a colour')):
            with self.assertRaisesRegex(ValueError, why):
                more.read_bmp(bad)


class Screen:
    """A made-up system: a screen, a mouse and a keyboard, and a clock that
    goes on by itself only when it is looked at. A press at a point of
    opens shows that box after its delay, and the mouse's coming to a
    point of inside shows one beside it; Escape closes the last one. The
    row of a menu the mouse is on is lit, and title, when it is a box, is
    another colour while anything is open, and from then on when it stays.
    asks, a time and a box, is a question of the system's own: from then on
    it is in front of all that is open and has the keys, until it is told."""

    WIDTH, HEIGHT = 320, 200

    def __init__(self):
        self.now = 0.0
        self.looks = 0
        self.opens = {}
        self.inside = {}
        self.coming = []
        self.shown = []
        self.did = []
        self.closes = True
        self.caret = False
        self.ticks = None
        self.lit = None
        self.title = None
        self.stays = False
        self.tells = False
        self.elsewhere = None
        self.reached = []
        self.asks = None

    def sleep(self, seconds):
        self.now += seconds

    def clock(self):
        return self.now

    def look(self):
        self.now += 0.05
        for at, box in list(self.coming):
            if self.now >= at:
                self.coming.remove((at, box))
                self.shown.append(box)
        rows = [bytearray(b'\x20\x40\x60\xff' * self.WIDTH) for _ in range(self.HEIGHT)]
        asked = [self.asks[1]] if self.asks and self.now >= self.asks[0] else []
        for shade, (left, top, right, bottom) in enumerate(self.shown + asked, 1):
            for y in range(top, bottom):
                rows[y][4 * left:4 * right] = bytes([200 - 9 * shade, y % 251, 90, 255]) * (right - left)
                if shade == 1 and self.lit is not None and abs(y - self.lit) < 11:
                    rows[y][4 * left:4 * right] = b'\x1e\x3c\xdc\xff' * (right - left)
        if self.shown and self.stays is None:
            self.stays = True
        if self.title and (self.shown or self.stays):
            left, top, right, bottom = self.title
            for y in range(top, bottom):
                rows[y][4 * left:4 * right] = b'\x5a\x5a\x5a\xff' * (right - left)
        self.looks += 1
        if self.caret and self.looks % 2:
            for y in range(150, 164):
                rows[y][4 * 300:4 * 301] = b'\0\0\0\xff'
        if self.ticks:
            left, top, right, bottom = self.ticks
            for y in range(top, bottom):
                rows[y][4 * left:4 * right] = bytes([self.looks % 251, 1, 2, 255]) * (right - left)
        return self.WIDTH, self.HEIGHT, b''.join(bytes(x) for x in rows)

    def move(self, x, y):
        self.did.append(('move', x, y))
        if self.shown:
            left, top, right, bottom = self.shown[0]
            self.lit = y if left <= x < right and top <= y < bottom else None
        if (x, y) in self.inside:
            delay, box = self.inside[x, y]
            self.coming.append((self.now + delay, box))

    def press(self, x, y, right=False):
        self.did.append(('rightpress' if right else 'press', x, y))
        if (x, y) in self.opens:
            delay, box = self.opens[x, y]
            self.coming.append((self.now + delay, box))

    def key(self, name):
        self.did.append(('key', name))
        if self.asks and self.now >= self.asks[0]:
            return
        if name == 'Escape' and self.closes is True and self.shown:
            self.shown.pop()

    def answer(self):
        if not self.asks or self.now < self.asks[0]:
            return ''
        self.asks = None
        return 'Allow it to look\nfor devices?'

    def type(self, words):
        self.did.append(('type', words))

    def visible(self):
        return {'the IDE'} | set(self.shown) if self.tells else set()

    def front(self, process):
        self.did.append(('front', process))
        return self.elsewhere

    def reach(self, attempt, box, screen):
        self.reached.append((attempt, box, screen))
        if self.closes == 'when reached' and attempt == 2:
            self.closes = True


class TheHand(unittest.TestCase):

    MENU = (20, 24, 120, 124)
    BESIDE = (118, 60, 230, 160)

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.shots = folder.name
        self.screen = Screen()
        self.screen.opens[30, 8] = 0.3, self.MENU
        self.screen.inside[60, 90] = 0.5, self.BESIDE
        self.hand = more.Hand(self.screen, self.shots, self.screen.sleep, self.screen.clock)

    def picture(self, name):
        with open(os.path.join(self.shots, name + '.png'), 'rb') as f:
            return drawing_diff.read_png(f.read())

    def test_a_menu(self):
        said = self.hand.do('scale 1\nmove 24,8\nwait 500\nlook\npress 30,8\nopened 5000\ntake g01-menu\naway\n')
        self.assertRegex(said[0], r'\Asaid open after \d+ ms, \(20, 24, 120, 124\)\Z')
        self.assertEqual(said[1:], ['took g01-menu 20,24,120,124'])
        width, height, rgba = self.picture('g01-menu')
        # the menu with 16 pixels round it
        self.assertEqual((width, height), (132, 132))
        self.assertEqual(rgba[:4], b'\x20\x40\x60\xff')
        at = 4 * (16 * width + 16)
        self.assertEqual(rgba[at:at + 4], bytes([191, 24, 90, 255]))
        self.assertEqual(self.screen.shown, [])
        self.assertEqual(self.screen.did, [('move', 24, 8), ('press', 30, 8), ('key', 'Escape')])

    def test_a_submenu(self):
        said = self.hand.do('look\npress 30,8\nopened 5000\nonto 60,90\ntake g01-submenu\naway\n')
        self.assertEqual(said[1:], ['took g01-submenu 20,24,230,160'])
        self.assertEqual(self.picture('g01-submenu')[:2], (242, 168))
        # the mouse comes to the item from beside it, and both are closed
        self.assertEqual(self.screen.did[1:3], [('move', 52, 88), ('move', 60, 90)])
        self.assertEqual(self.screen.shown, [])

    def test_a_submenu_within_what_the_menu_changed(self):
        # the title of a window behind changes when the menu opens, as on
        # Windows, and is wider than the menu and its submenu together
        self.screen.title = 8, 4, 300, 22
        said = self.hand.do('look\npress 30,8\nopened 5000\nonto 60,90\ntake g01-submenu\naway\n')
        self.assertRegex(said[0], r', \(8, 4, 300, 124\)\Z')
        self.assertEqual(said[1:], ['took g01-submenu 8,4,300,160'])
        # (it was there, not only the menu)
        width, height, rgba = self.picture('g01-submenu')
        at = 4 * (150 * width + 200)
        self.assertEqual(rgba[at:at + 4], bytes([182, 150, 90, 255]))
        self.assertEqual(self.screen.shown, [])
        # and what changed with the menu is none, wherever it is
        self.screen.inside.clear()
        for self.screen.title in (8, 4, 300, 22), (140, 130, 300, 190):
            said = self.hand.do('look\npress 30,8\nopened 5000\nonto 60,90\ntake g02-submenu\naway\n')
            self.assertEqual(said[-1], 'failed onto 60,90: no submenu opened beside the item in 4 s')

    def test_a_submenu_as_high_as_its_item(self):
        self.screen.inside[60, 90] = 0.5, (118, 80, 230, 100)
        said = self.hand.do('look\npress 30,8\nopened 5000\nonto 60,90\ntake g01-submenu\naway\n')
        self.assertEqual(said[1:], ['took g01-submenu 20,24,230,124'])
        self.assertEqual(self.screen.shown, [])

    def test_a_submenu_much_larger_than_its_menu(self):
        # when it goes, most of what had opened has gone: the menu has not
        self.screen.opens[30, 8] = 0.3, (20, 24, 90, 64)
        self.screen.inside[60, 50] = 0.5, (88, 30, 310, 190)
        said = self.hand.do('look\npress 30,8\nopened 5000\nonto 60,50\ntake g01-submenu\naway\n')
        self.assertEqual(said[1:], ['took g01-submenu 20,24,310,190'])
        self.assertEqual(self.screen.shown, [])

    def test_an_item_with_no_submenu(self):
        self.screen.inside.clear()
        said = self.hand.do('look\npress 30,8\nopened 5000\nonto 60,90\ntake g01-submenu\naway\n')
        self.assertEqual(said[-1], 'failed onto 60,90: no submenu opened beside the item in 4 s')
        self.assertEqual(os.listdir(self.shots), ['g01-submenu-failed.png'])
        self.assertEqual(self.screen.shown, [])

    def test_a_clock_that_ticks_is_no_submenu(self):
        self.screen.ticks = 240, 0, 310, 18
        self.screen.inside.clear()
        said = self.hand.do('look\npress 30,8\nopened 5000\nonto 60,90\ntake g01-submenu\naway\n')
        self.assertEqual(said[-1], 'failed onto 60,90: no submenu opened beside the item in 4 s')

    def test_nothing_opens(self):
        said = self.hand.do('look\npress 99,99\nopened 5000\ntake g01-menu\naway\n')
        self.assertEqual(said, ['took g01-menu-failed 0,0,320,200',
                                'failed opened 5000: nothing opened in 5000 ms (the screen did not change)'])
        # what the screen was like then is a picture, by another name
        self.assertEqual(os.listdir(self.shots), ['g01-menu-failed.png'])
        self.assertEqual(self.picture('g01-menu-failed'), self.screen.look())
        # whatever is open all the same is closed for the next step
        self.assertEqual(self.screen.did[-2:], [('key', 'Escape')] * 2)

    def test_a_failure_is_told_when_there_is_no_picture_of_it(self):
        look = self.screen.look
        self.screen.look = lambda: look() if self.screen.now < 3 else 1 / 0
        with contextlib.redirect_stdout(io.StringIO()) as told:
            said = self.hand.do('look\npress 99,99\nwait 4000\npress 1\ntake g01-menu\naway\n')
        self.assertEqual(len(said), 1)
        self.assertTrue(said[0].startswith('failed press 1: '), said)
        self.assertIn('No picture of the screen of g01-menu: division by zero', told.getvalue())
        self.assertEqual(os.listdir(self.shots), [])

    def test_a_button_that_lights_up_is_not_a_menu(self):
        self.screen.opens[30, 8] = 0.1, (20, 0, 60, 20)
        said = self.hand.do('look\npress 30,8\nopened 900\n')
        self.assertEqual(said, ['failed opened 900: nothing opened in 900 ms (only (20, 0, 60, 20) changed)'])
        # and a dialog of the system's is larger than the smallest menu
        said = self.hand.do('look\npress 30,8\nopened 900 200x120\n')
        self.assertIn('nothing opened', said[0])

    def test_a_menu_of_one_line(self):
        # the Script Editor's Help on Windows, 125 by 28: opened, and said
        # not to be, until the step told how small it is
        self.screen.opens[30, 8] = 0.3, (20, 24, 145, 52)
        said = self.hand.do('look\npress 30,8\nopened 900\ntake g03-se-menu-help\naway\n')
        self.assertEqual(said[-1], 'failed opened 900: nothing opened in 900 ms (only (20, 24, 145, 52) changed)')
        said = self.hand.do('look\npress 30,8\nopened 900 60x20\ntake g03-se-menu-help\naway\n')
        self.assertEqual(said[1:], ['took g03-se-menu-help 20,24,145,52'])
        self.assertEqual(self.screen.shown, [])
        # (the menu's name alone, lit up, is still none)
        self.screen.opens[30, 8] = 0.1, (20, 0, 60, 20)
        said = self.hand.do('look\npress 30,8\nopened 900 60x20\n')
        self.assertIn('nothing opened', said[0])

    def test_a_caret_that_blinks(self):
        self.screen.caret = True
        said = self.hand.do('look\npress 30,8\nopened 5000\ntake g14-open\naway\n')
        self.assertEqual([x.split()[0] for x in said], ['said', 'took'])
        self.assertEqual(said[1], 'took g14-open 20,24,120,124')
        self.assertLess(self.screen.now, 5)

    def test_a_clock_that_ticks_elsewhere(self):
        # the picture is the menu's, not everything from it to the clock,
        # and the clock does not hold it up
        self.screen.ticks = 240, 0, 310, 18
        said = self.hand.do('look\npress 30,8\nopened 5000\ntake g01-menu\naway\n')
        self.assertEqual(said[1:], ['took g01-menu 20,24,120,124'])
        self.assertLess(self.screen.now, 5)
        self.assertEqual(self.screen.shown, [])
        # (nor is the clock, changing, something that opened)
        said = self.hand.do('look\npress 99,99\nopened 900\n')
        self.assertEqual(said, ['failed opened 900: nothing opened in 900 ms (only (240, 0, 310, 18) changed)'])

    def test_a_scaled_screen(self):
        self.screen.opens[45, 12] = 0.3, self.MENU
        said = self.hand.do('scale 1.5\nlook\npress 30,8\nopened 5000\ntake g01-menu\naway\n')
        self.assertEqual(said[1:], ['took g01-menu 20,24,120,124'])
        self.assertEqual(self.picture('g01-menu')[:2], (144, 148))  # (24 round it, but at the screen's edge)
        self.assertEqual(self.hand.do('press 30,8'), [])
        self.assertEqual(self.screen.did[-1], ('press', 30, 8))  # each file says its own scale

    def test_the_right_button_the_keys_and_the_words(self):
        self.assertEqual(self.hand.do('rightpress 7,9\nkey Return\ntype set the vis\n'), [])
        self.assertEqual(self.screen.did, [('rightpress', 7, 9), ('key', 'Return'), ('type', 'set the vis')])

    def test_the_script_goes_on_at_ready(self):
        told = []
        said = self.hand.do('look\nready\nopened 700\n', lambda: told.append(list(self.screen.did)) or
                            self.screen.coming.append((self.screen.now, self.MENU)))
        self.assertEqual(told, [[]])
        self.assertEqual(len(said), 1)
        self.assertTrue(said[0].startswith('said open after'), said)

    def test_a_window_the_keyboard_is_not_in(self):
        self.screen.closes = 'when reached'
        said = self.hand.do('look\npress 30,8\nopened 5000\ntake g14-open\naway\n')
        self.assertEqual(len(said), 2)
        self.assertEqual(self.screen.shown, [])
        self.assertEqual([x[0] for x in self.screen.reached], [0, 1, 2])
        self.assertEqual(self.screen.reached[0][1:], (self.MENU, (320, 200)))

    def test_a_small_menu_of_a_window_that_was_active(self):
        # as a menu opens, the title and the frame of the window that was
        # active turn gray, and they stay so once it is closed: most of what
        # changed has not changed again, but the menu is gone. (On Windows
        # the hand took it for one that stays, and its press beside it gave
        # the keyboard to the desktop: the next menus did stay)
        self.screen.title, self.screen.stays = (0, 126, 320, 200), None
        self.screen.opens[30, 8] = 0.3, (20, 24, 120, 72)
        self.screen.tells = True
        said = self.hand.do('look\npress 30,8\nopened 5000\ntake g01-menu\naway\n')
        self.assertEqual(len(said), 2, said)
        self.assertTrue(said[1].startswith('took g01-menu '), said)
        self.assertEqual(self.screen.shown, [])
        self.assertEqual([x[0] for x in self.screen.reached], [0])
        self.assertEqual(self.screen.did, [('press', 30, 8), ('key', 'Escape')])

    def test_a_submenu_where_the_windows_are_known(self):
        self.screen.tells = True
        said = self.hand.do('look\npress 30,8\nopened 5000\nonto 60,90\ntake g01-submenu\naway\n')
        self.assertEqual(said[1:], ['took g01-submenu 20,24,230,160'])
        self.assertEqual(self.screen.shown, [])
        # (once for each of the two, and not once more)
        self.assertEqual(self.screen.did[-2:], [('key', 'Escape')] * 2)
        self.assertEqual(self.screen.did.count(('key', 'Escape')), 2)

    def test_a_window_that_stays(self):
        self.screen.tells, self.screen.closes = True, False
        said = self.hand.do('look\npress 30,8\nopened 5000\ntake g14-open\naway\n')
        self.assertEqual(said[-1], 'failed away: what opened at (20, 24, 120, 124) is still there after Escape')

    def test_the_ide_brought_to_the_front(self):
        self.assertEqual(self.hand.do('front 4711\nlook\n'), [])
        self.assertEqual(self.screen.did, [('front', '4711')])
        self.screen.elsewhere = True
        self.assertEqual(self.hand.do('front 4711\nlook\n'), ['said another program was in front'])

    def test_a_dialog_smaller_than_awaited_does_not_stay(self):
        # it is no picture, but the script waits for the dialog to end
        self.screen.closes = 'when reached'
        said = self.hand.do('look\npress 30,8\nopened 900 200x120\ntake g14-page-setup\naway\n')
        self.assertEqual(said, ['took g14-page-setup-failed 0,0,320,200',
                                'failed opened 900 200x120: nothing opened in 900 ms (only (20, 24, 120, 124) changed)'])
        self.assertEqual(self.screen.shown, [])
        # (it is in the picture of the failure, which is taken first)
        blank = Screen().look()
        self.assertEqual(more.largest_part(blank, self.picture('g14-page-setup-failed')), self.MENU)
        self.assertEqual([x[0] for x in self.screen.reached], [0, 1, 2])

    def test_a_question_of_the_systems_in_front_of_a_dialog(self):
        # it comes a moment after the dialog, and Escape does not close it
        self.screen.asks = 1.5, (60, 60, 200, 180)
        said = self.hand.do('look\npress 30,8\nopened 5000\nanswer 4000\ntake g14-printer\naway\n')
        self.assertEqual(said[1:], ['said the system asked, and was told no: Allow it to look for devices?',
                                    'took g14-printer 20,24,120,124'])
        self.assertEqual(self.screen.shown, [])
        # (the picture is of the dialog alone)
        self.assertEqual(self.picture('g14-printer')[:2], (132, 132))
        # what comes of it untold: Escape is for the question
        self.screen.asks = self.screen.now, (60, 60, 200, 180)
        said = self.hand.do('look\npress 30,8\nopened 5000\ntake g14-printer\naway\n')
        self.assertTrue(said[-1].startswith('failed away: '), said)

    def test_no_question_of_the_systems(self):
        now = self.screen.now
        self.assertEqual(self.hand.do('answer 4000\n'), [])
        self.assertAlmostEqual(self.screen.now - now, 4.0, delta=0.3)

    def test_what_nothing_closes(self):
        self.screen.closes = False
        said = self.hand.do('look\npress 30,8\nopened 5000\ntake g14-open\naway\n')
        self.assertEqual(said[-1], 'failed away: what opened at (20, 24, 120, 124) is still there after Escape')
        self.assertTrue(os.path.isfile(os.path.join(self.shots, 'g14-open.png')))

    def test_an_act_there_is_not(self):
        self.assertEqual(self.hand.do('jump 1,2\npress 1,2\n'), ['failed jump 1,2: there is no act jump'])
        self.assertNotIn(('press', 1, 2), self.screen.did)

    def test_a_picture_of_nothing(self):
        said = self.hand.do('look\ntake g01-menu\n')
        self.assertEqual(said[1:], ['failed take g01-menu: no picture g01-menu: the screen is as it was'])

    def test_every_act_the_script_writes_is_one(self):
        # the first word of each line it puts together for moreHand: at the
        # start of a string that is one act, after "return &", or of moreHand's
        text = read(more.STEPS)
        start = text.index('command moreHand ')
        written = set()
        for line in text.splitlines():
            if 'moreHand ' in line or 'tActs' in line:
                written |= {x.split()[0] for x in re.findall(r'"([a-z]+(?: [^"]*)?)"', line)}
        self.assertGreater(start, 0)
        written -= {'binfile:'}
        for name in ('look', 'opened', 'take', 'away', 'press', 'onto', 'ready', 'type', 'key', 'scale', 'answer'):
            self.assertIn(name, written)
        for name in written - {'ready'}:
            self.assertTrue(hasattr(more.Hand, 'act_' + name), name)


class Session(unittest.TestCase):
    """The hand beside a session of the IDE."""

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.out = folder.name
        for name in ('hand', 'shots'):
            os.mkdir(os.path.join(self.out, name))
        self.screen = Screen()

    def write(self, name, text):
        with open(os.path.join(self.out, name), 'w', encoding='utf-8', newline='\n') as f:
            f.write(text)

    def test_the_acts_of_a_file_are_done_once(self):
        watcher = more.Watcher(self.out, self.screen)
        watcher.serve()
        self.write('hand/2.acts', 'press 2,2\nready\n')
        self.write('hand/10.acts', 'press 10,10\nfly\n')
        self.write('hand/11.part', 'press 11,11\n')  # (half written)
        watcher.serve()
        watcher.serve()
        self.assertEqual(self.screen.did, [('press', 2, 2), ('press', 10, 10), ('key', 'Escape'), ('key', 'Escape')])
        self.assertEqual(read(os.path.join(self.out, 'hand', '2.ready')), 'ready\n')
        self.assertEqual(read(os.path.join(self.out, 'hand', '2.done')), '\n')
        self.assertEqual(read(os.path.join(self.out, 'hand', '10.done')), 'failed fly: there is no act fly\n')
        self.assertFalse(os.path.exists(os.path.join(self.out, 'hand', '10.ready')))

    def test_it_runs_beside_and_stops(self):
        watcher = more.Watcher(self.out, self.screen)
        watcher.start()
        self.write('hand/1.part', 'press 2,2\n')
        os.replace(os.path.join(self.out, 'hand', '1.part'), os.path.join(self.out, 'hand', '1.acts'))
        until = time.monotonic() + 20
        while time.monotonic() < until and not os.path.exists(os.path.join(self.out, 'hand', '1.done')):
            time.sleep(0.02)
        watcher.stop()
        self.assertFalse(watcher.is_alive())
        self.assertEqual(self.screen.did, [('press', 2, 2)])

    def test_a_script_that_says_nothing_any_more(self):
        watcher = more.Watcher(self.out, self.screen, quiet=60)
        clock = Screen()
        with mock.patch.object(more.time, 'monotonic', clock.clock):
            watcher.guard()  # (before the script has begun)
            self.write('tour.txt', 'STARTED\n')
            watcher.guard()
            clock.sleep(59)
            watcher.guard()
            self.write('tour.txt', 'STARTED\nSTEP more-a ok\n')
            watcher.guard()
            clock.sleep(59)
            watcher.guard()
            self.assertFalse(watcher.stalled)
            clock.sleep(2)
            watcher.guard()
            watcher.guard()
        self.assertTrue(watcher.stalled)
        self.assertEqual(read(os.path.join(self.out, 'tour.txt')).splitlines()[-2:],
                         ['INFO nothing from the script for 60 s: the session is ended', 'DONE'])

    def test_a_script_that_is_done_says_nothing_either(self):
        watcher = more.Watcher(self.out, self.screen, quiet=0)
        self.write('tour.txt', 'STARTED\nDONE\n')
        watcher.guard()
        time.sleep(0.01)
        watcher.guard()
        self.assertFalse(watcher.stalled)
        self.assertEqual(read(os.path.join(self.out, 'tour.txt')), 'STARTED\nDONE\n')


class Others(more.System):
    """A made-up system on which other programs have windows open."""

    def __init__(self, did):
        self.did = did

    def enlarge(self, percent):
        self.did.append(percent)
        if percent == 125:
            raise more.HandError('there is no 125')

    def clear(self):
        self.did.append('clear')
        return ['A console', '']

    def restore(self):
        self.did.append('restore')


class TheRun(unittest.TestCase):
    """The sessions of the IDE, with a made-up tour in their place."""

    def setUp(self):
        self.did = []
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.out = os.path.join(folder.name, 'light')
        self.names = more.step_names(read(more.STEPS))[:4]
        self.ran = []
        self.in_a_workflow = False
        self.measured = []

    def run_with(self, sessions, *args):
        """main() with the sessions' lines, given in turn ({n}: the name of
        step n); a line "SHOT name" leaves a picture. The lines of the
        sessions' words.txt are in measured."""
        sessions, measured = iter(sessions), iter(self.measured)

        def tour(argv):
            self.did.append('session')
            args = dict(zip(argv[::2], argv[1::2]))
            self.ran.append(args)
            os.makedirs(os.path.join(args['--out'], 'shots'))
            lines = [x.format(*self.names) for x in next(sessions)]
            for line in lines:
                if line.startswith('SHOT '):
                    path = os.path.join(args['--out'], 'shots', line.split()[1])
                    with open(path, 'wb') as f:
                        f.write(b'picture')
                    ui_tour.print_image('light/' + line.split()[1], path)
            for name, its in ('tour.txt', lines), ('words.txt', next(measured, [])):
                with open(os.path.join(args['--out'], name), 'w', encoding='utf-8') as f:
                    f.writelines(x + '\n' for x in its)
            done = lines[-1] == 'DONE'
            return 0 if done and not any(' FAILED' in x or x.startswith('ERROR') for x in lines) else 1

        printed = ui_tour.print_image
        said = io.StringIO()
        with mock.patch.object(ui_tour, 'main', tour), contextlib.redirect_stdout(said), \
                mock.patch.object(more, 'this_system', lambda: Others(self.did)), \
                mock.patch.dict(os.environ, {'GITHUB_ACTIONS': 'true' if self.in_a_workflow else '', 'DISPLAY': ':1'}):
            status = more.main(['--install', 'an-ide', '--out', self.out, '--only', ','.join(self.names)] + list(args))
        self.assertIs(ui_tour.print_image, printed)
        return status, said.getvalue(), read(os.path.join(self.out, 'tour.txt')).splitlines()

    def test_every_step_in_one_session(self):
        lines = ['STARTED', 'STEP {0} ok', 'SHOT a.png 0,0,1,1', 'STEP {1} ok', 'STEP {2} ok', 'STEP {3} ok', 'DONE']
        status, said, found = self.run_with([lines], '--appearance', 'dark', '--timeout', '99', '--gtk-theme', 'Yaru-dark')
        self.assertEqual(status, 0, said)
        self.assertEqual(found, [x.format(*self.names) for x in lines])
        self.assertEqual(os.listdir(os.path.join(self.out, 'shots')), ['a.png'])
        self.assertIn('(dark): 1 pictures, 1 session(s) of the IDE, every step done.', said)
        ran = self.ran[0]
        self.assertEqual((ran['--install'], ran['--appearance'], ran['--timeout'], ran['--gtk-theme'], ran['--only']),
                         ('an-ide', 'dark', '99', 'Yaru-dark', ','.join(self.names)))
        # what it runs is the two scripts as one
        self.assertEqual(read(ran['--script']), more.compose(read(ui_tour.SCRIPT), read(more.STEPS)))
        # and the pictures are not in what it prints, which has the lines
        self.assertNotIn('IMAGE ', said)

    def test_the_other_programs_windows_are_out_of_the_way(self):
        # before the first session and until after the last, however it ends
        self.run_with([['STARTED', 'STEP {0} ok'], ['STARTED', 'STEP {2} ok', 'STEP {3} ok', 'DONE']])
        self.assertEqual(self.did, ['clear', 'session', 'session', 'restore'])
        self.did.clear()
        with self.assertRaises(StopIteration):  # (there is no second session's)
            self.run_with([['STARTED', 'STEP {0} ok']])
        self.assertEqual(self.did, ['clear', 'session', 'session', 'restore'])
        self.did.clear()
        _, said, _ = self.run_with([['STARTED', 'DONE']])
        self.assertIn('Minimized while the IDE runs: A console\nMinimized while the IDE runs: (a window with no title)\n',
                      said)

    def test_a_workflows_log_has_the_pictures(self):
        self.in_a_workflow = True
        status, said, _ = self.run_with([['STARTED', 'SHOT a.png 0,0,1,1'] +
                                         ['STEP {%d} ok' % i for i in range(4)] + ['DONE']])
        self.assertEqual(status, 0, said)
        # as tools/ci/print_images.py reads them
        name, part, data = print_images.LINE.search(
            [x for x in said.splitlines() if x.startswith('IMAGE ')][0]).group(1, 2, 4)
        self.assertEqual((name, part, base64.b64decode(data)), ('light/a.png', '1', b'picture'))

    def test_a_new_session_after_the_one_a_step_ended(self):
        status, said, found = self.run_with([
            ['STARTED', 'STEP {0} ok', 'SHOT a.png 0,0,1,1'],
            ['STARTED', 'STEP {2} ok', 'SHOT b.png 0,0,1,1', 'STEP {3} ok', 'DONE']])
        self.assertEqual(status, 1)
        self.assertEqual([x['--only'] for x in self.ran], [','.join(self.names), ','.join(self.names[2:])])
        self.assertEqual(sorted(os.listdir(os.path.join(self.out, 'shots'))), ['a.png', 'b.png'])
        self.assertIn('STEP %s FAILED the session of the IDE ended in it' % self.names[1], found)
        self.assertEqual(found.count('DONE'), 1)
        self.assertEqual(found[-1], 'DONE')
        self.assertIn('2 session(s) of the IDE, not done: %s.' % self.names[1], said)

    def test_the_last_step_ends_the_session(self):
        status, said, found = self.run_with([['STARTED', 'STEP {0} ok', 'STEP {1} ok', 'STEP {2} ok']])
        self.assertEqual(status, 1)
        self.assertEqual(found[-2:], ['STEP %s FAILED the session of the IDE ended in it' % self.names[3], 'DONE'])

    def test_an_ide_that_never_starts_is_started_once(self):
        status, said, found = self.run_with([['INFO nothing']])
        self.assertEqual((status, len(self.ran)), (1, 1))
        self.assertNotIn('DONE', found)
        self.assertIn('not every step done.', said)

    def test_a_step_that_failed_and_a_script_error_in_the_ides_windows(self):
        done = ['STARTED', 'STEP {0} ok', 'STEP {1} FAILED no window', 'STEP {2} ok', 'STEP {3} ok', 'DONE']
        status, said, _ = self.run_with([done])
        self.assertEqual(status, 1)
        self.assertIn('not done: %s.' % self.names[1], said)
        done = ['STARTED', 'STEP {0} ok', 'ERROR 219,1,1,x', 'STEP {1} ok', 'STEP {2} ok', 'STEP {3} ok', 'DONE']
        status, said, _ = self.run_with([done])
        self.assertEqual(status, 1)
        self.assertIn("every step done, 1 script error(s) in the IDE's windows.", said)

    def test_a_step_there_is_not(self):
        with contextlib.redirect_stderr(io.StringIO()) as said, self.assertRaises(SystemExit):
            more.main(['--install', 'an-ide', '--out', self.out, '--only', 'more-nothing'])
        self.assertIn('no step more-nothing', said.getvalue())
        # one of the tour's is a step only with the tour
        own = more.step_names(read(ui_tour.SCRIPT), 'kSteps')[0]
        with contextlib.redirect_stderr(io.StringIO()) as said, self.assertRaises(SystemExit):
            more.main(['--install', 'an-ide', '--out', self.out, '--only', own])
        self.assertIn('no step %s ' % own, said.getvalue())

    def test_the_tours_own_steps_too(self):
        tour = read(ui_tour.SCRIPT)
        self.names = more.step_names(tour, 'kSteps')[:2] + self.names[:2]
        done = ['STARTED'] + ['STEP {%d} ok' % i for i in range(4)] + ['DONE']
        status, said, _ = self.run_with([done], '--with-tour')
        self.assertEqual(status, 0, said)
        self.assertEqual(self.ran[0]['--only'], ','.join(self.names))
        self.assertEqual(read(self.ran[0]['--script']), more.compose(tour, read(more.STEPS), with_tour=True))

    def test_a_scaled_screen(self):
        done = ['STARTED', 'INFO the screen has 1.5 pixels to a point'] + ['STEP {%d} ok' % i for i in range(4)] + ['DONE']
        status, said, _ = self.run_with([done], '--scale', '150')
        self.assertEqual(status, 0, said)
        # before anything else, and put back after the last session
        self.assertEqual(self.did, [150, 'clear', 'session', 'restore'])
        self.assertEqual(read(self.ran[0]['--script']),
                         more.compose(read(ui_tour.SCRIPT), read(more.STEPS), percent=150))
        # an IDE that was not drawn at that size after all, or did not say
        for line, was in ('INFO the screen has 1 pixels to a point', '100'), ('INFO nothing of it', 'None'):
            status, said, _ = self.run_with([[line if x.startswith('INFO') else x for x in done]], '--scale', '150')
            self.assertEqual(status, 1)
            self.assertIn('The IDE drew at %s percent, not at 150: these are not pictures of a scaled screen.' % was, said)
        # and nothing is started when the screen cannot have it
        self.did.clear()
        status, said = self.fails('--scale', '125')
        self.assertEqual((status, self.did), (1, [125, 'restore']))
        self.assertIn('ui_tour_more.py: there is no 125\n', said)

    def fails(self, *args):
        """main() that starts no session of the IDE: its status and what
        it said."""
        said = io.StringIO()
        with mock.patch.object(more, 'this_system', lambda: Others(self.did)), contextlib.redirect_stdout(said), \
                mock.patch.dict(os.environ, {'DISPLAY': ':1'}):
            return more.main(['--install', 'an-ide', '--out', self.out] + list(args)), said.getvalue()

    def test_the_words_that_do_not_fit_are_said(self):
        wide = ('button\t10,10,60,30\t10,10,60,30\t58\t14\t\ticon=false;style=transparent;menuMode=;textAlign=center;'
                'margins=4;opaque=false;disabled=false\tWide\tA label')
        picture = 'PICTURE\t%s\t0,0,200,100\t0,0,200,100\t0\t'
        self.measured = [[picture % 'a', wide], [picture % 'b', wide]]
        status, said, found = self.run_with([
            ['STARTED', 'STEP {0} ok', 'SHOT a.png 0,0,1,1'],
            ['STARTED', 'STEP {2} ok', 'SHOT b.png 0,0,1,1', 'STEP {3} ok', 'DONE']])
        # of all sessions, in the log and before the last of the lines (and
        # that the pictures here are none)
        lines = ['WORDS a (and 1 more): button "Wide" is 8 too narrow: A label',
                 'WORDS a (and 1 more): %s %s' % ui_tour_words.UNREAD[:2]]
        self.assertEqual(found[-3:], lines + ['DONE'])
        self.assertIn('can hardly be read (2)\n%s\n' % '\n'.join(lines), said)
        self.assertEqual(read(os.path.join(self.out, 'words.txt')).splitlines(), sum(self.measured, []))
        # nothing fails for it
        self.measured = [[picture % 'a', wide]]
        done = ['STARTED'] + ['STEP {%d} ok' % i for i in range(4)] + ['DONE']
        status, said, found = self.run_with([done])
        self.assertEqual((status, found[-3]), (0, 'WORDS a: button "Wide" is 8 too narrow: A label'))

    def test_the_steps_left(self):
        names = ['a', 'b', 'c']
        self.assertEqual(more.steps_left(names, []), ([], None))
        self.assertEqual(more.steps_left(names, ['STARTED']), (['b', 'c'], 'a'))
        self.assertEqual(more.steps_left(names, ['STARTED', 'STEP a ok', 'STEP b FAILED x']), ([], 'c'))
        self.assertEqual(more.steps_left(names, ['STARTED', 'STEP a ok', 'STEP b ok', 'STEP c ok']), ([], None))

    def test_the_page_of_a_tour_shows_them(self):
        lines = ['STARTED', 'STEP {0} ok', 'SHOT g01-menu-file.png 0,0,1,1', 'STEP {1} FAILED no window', 'STEP {2} ok',
                 'STEP {3} ok', 'DONE']
        self.run_with([lines])
        folder = os.path.dirname(self.out)
        with contextlib.redirect_stdout(io.StringIO()):
            ui_tour_page.main([folder, '--title', 'x'])
        page = read(os.path.join(folder, 'index.html'))
        self.assertIn('light/shots/g01-menu-file.png', page)
        self.assertIn(self.names[1], page)


class Linux(unittest.TestCase):
    """xdotool and import, made up."""

    def system(self, answers):
        """The system, whose commands (their first two words) are answered
        from answers; what was run is in ran."""
        self.ran = []

        def run(command, env=None, **kw):
            self.ran.append((command, env.get('DISPLAY')))
            for start, answer in answers.items():
                if ' '.join(command).startswith(start):
                    if isinstance(answer, Exception):
                        raise answer
                    return subprocess.CompletedProcess(command, 0 if isinstance(answer, bytes) else 1,
                                                       answer if isinstance(answer, bytes) else b'', b'it says why')
            return subprocess.CompletedProcess(command, 0, b'', b'')
        patch = mock.patch.object(more.subprocess, 'run', run)
        patch.start()
        self.addCleanup(patch.stop)
        return more.LinuxSystem()

    def test_the_display_is_the_one_the_script_names(self):
        system = self.system({})
        hand = more.Hand(system, '')
        self.assertEqual(hand.do('display :99 /tmp/xvfb-run.x/Xauthority\npress 3,4\nrightpress 5,6\nkey Escape\n'), [])
        self.assertEqual(system.env['XAUTHORITY'], '/tmp/xvfb-run.x/Xauthority')
        self.assertEqual(self.ran, [(['xdotool', 'mousemove', '3', '4', 'click', '1'], ':99'),
                                    (['xdotool', 'mousemove', '5', '6', 'click', '3'], ':99'),
                                    (['xdotool', 'key', 'Escape'], ':99')])

    def test_a_look(self):
        system = self.system({'xdotool getdisplaygeometry': b'2 1\n', 'import': bytes(range(8))})
        self.assertEqual(system.look(), (2, 1, bytes(range(8))))
        system = self.system({'xdotool getdisplaygeometry': b'2 2\n', 'import': bytes(8)})
        with self.assertRaisesRegex(more.HandError, 'a picture of the screen of 8 bytes, not 2 by 2'):
            system.look()

    def test_a_command_that_fails_or_is_not_there(self):
        with self.assertRaisesRegex(more.HandError, 'xdotool key: it says why'):
            self.system({'xdotool': 1}).key('Escape')
        with self.assertRaisesRegex(more.HandError, 'xdotool: no such file'):
            self.system({'xdotool': FileNotFoundError('no such file')}).key('Escape')

    def test_the_window_that_opened_is_given_the_keyboard(self):
        # the root, a window of the IDE's under the dialog, the dialog, and
        # one that is gone by the time it is asked for
        system = self.system({
            'xdotool search': b'1\n2\n3\n4\n',
            'xdotool getwindowgeometry --shell 1': b'WINDOW=1\nX=0\nY=0\nWIDTH=1440\nHEIGHT=900\nSCREEN=0\n',
            'xdotool getwindowgeometry --shell 2': b'WINDOW=2\nX=220\nY=140\nWIDTH=480\nHEIGHT=380\nSCREEN=0\n',
            'xdotool getwindowgeometry --shell 3': b'WINDOW=3\nX=-2\nY=7\nWIDTH=782\nHEIGHT=585\nSCREEN=0\n',
            'xdotool getwindowgeometry --shell 4': 1})
        with mock.patch.object(more.time, 'sleep'):
            for attempt in range(4):
                system.reach(attempt, (0, 7, 780, 592), (1440, 900))
        self.assertEqual([x[0] for x in self.ran if x[0][1] == 'windowfocus'], [['xdotool', 'windowfocus', '3']])
        system.reach(4, (0, 7, 780, 592), (1440, 900))
        self.assertEqual(self.ran[-1][0], ['xdotool', 'mousemove', '1428', '888', 'click', '1'])


class WindowsOut(unittest.TestCase):
    """user32, made up: which windows are out of the IDE's way."""

    def test_the_programs_windows_are_minimized_and_come_back(self):
        windows = [(11, 0x14EF0000, 'C:\\agent'),        # a console
                   (12, 0x04CF0000, 'hidden'),
                   (13, 0x34CF0000, 'minimized before'),
                   (14, 0x96000000 - 2 ** 32, ''),         # the taskbar
                   (15, 0x17CF0000, 'An editor'),
                   (16, 0x14CF0000, 'A program with more rights'),
                   (17, 0x94C80000 - 2 ** 32, 'a dialog, which has no such button'),
                   (18, 0x96000000 - 2 ** 32, 'Program Manager')]
        told = []
        user32 = mock.MagicMock()
        user32.EnumWindows = mock.Mock(side_effect=lambda each, extra: [each(x[0], extra) for x in windows])
        user32.GetWindowLongW = mock.Mock(side_effect=lambda window, which: {
            (x[0], -16): x[1] for x in windows}[window, which])
        user32.GetWindowTextW = mock.Mock(side_effect=lambda window, into, size: setattr(
            into, 'value', {x[0]: x[2] for x in windows}[window][:size - 1]))
        user32.ShowWindowAsync = mock.Mock(side_effect=lambda *x: told.append(x) or int(x[0] != 16))
        with mock.patch.object(more.ctypes, 'WinDLL', lambda name, **kw: user32, create=True), \
                mock.patch.object(more.ctypes, 'WINFUNCTYPE', more.ctypes.CFUNCTYPE, create=True):
            system = more.WindowsSystem()
            self.assertEqual(system.windows(), [(11, 'C:\\agent'), (15, 'An editor'), (16, 'A program with more rights')])
            self.assertEqual(system.clear(), ['C:\\agent', 'An editor'])
            self.assertEqual(told, [(11, 7), (15, 7), (16, 7)])
            # the one that was in front comes last, and once
            told.clear()
            system.restore()
            system.restore()
            self.assertEqual(told, [(15, 9), (11, 9)])

    def test_the_other_systems_have_nothing_in_the_way(self):
        for system in more.LinuxSystem(), more.MacSystem():
            self.assertEqual(system.clear(), [])
            system.restore()
            self.assertEqual(system.visible(), set())

    def system(self, user32):
        with mock.patch.object(more.ctypes, 'WinDLL', lambda name, **kw: user32, create=True), \
                mock.patch.object(more.ctypes, 'WINFUNCTYPE', more.ctypes.CFUNCTYPE, create=True):
            return more.WindowsSystem()

    def test_the_windows_to_be_seen(self):
        user32 = mock.MagicMock()
        user32.EnumWindows = mock.Mock(side_effect=lambda each, extra: [each(x, extra) for x in (21, 22, 23, 24)])
        user32.IsWindowVisible = mock.Mock(side_effect=lambda window: window in (21, 24))
        self.assertEqual(self.system(user32).visible(), {21, 24})

    def test_the_keyboard_for_the_ide(self):
        # window: its process
        windows = {51: 9, 52: 4711, 53: 4711}
        told, front = [], [51]
        user32 = mock.MagicMock()
        user32.GetForegroundWindow = mock.Mock(side_effect=lambda: front[0])
        user32.GetWindowThreadProcessId = mock.Mock(side_effect=lambda window, into: setattr(
            into._obj, 'value', windows.get(window, 0)))
        user32.keybd_event = mock.Mock(side_effect=lambda *x: told.append(('key',) + x[:3]))
        user32.SetForegroundWindow = mock.Mock(side_effect=lambda window: told.append(('front', window)))
        system = self.system(user32)
        with mock.patch.object(system, 'windows', lambda: [(x, '') for x in windows]), \
                mock.patch.object(more.time, 'sleep', lambda seconds: None):
            self.assertIs(system.front('4711'), True)
            # (without Alt before it Windows does not do it)
            self.assertEqual(told, [('key', 0x12, 0, 0), ('key', 0x12, 0, 2), ('front', 52)])
            told.clear()
            front[0] = 53
            self.assertIs(system.front('4711'), False)
            front[0] = None
            self.assertIs(system.front('4712'), False)  # (it has no window)
            self.assertEqual(told, [])


class Display:
    """user32's main screen, made up: the sizes it can have, and for each
    the scale Windows recommends and the largest it offers."""

    def __init__(self, sizes, size, percent=100, offers=lambda size: (100, 100 if size[1] < 1000 else 175)):
        self.sizes, self.size, self.usual, self.offers = sizes, size, size, offers
        self.did, self.step = [], more.WIN_SCALES.index(percent) - more.WIN_SCALES.index(offers(size)[0])

    def user32(self):
        user32 = mock.MagicMock()
        for name in ('EnumDisplaySettingsW', 'ChangeDisplaySettingsW', 'GetDisplayConfigBufferSizes', 'QueryDisplayConfig',
                     'DisplayConfigGetDeviceInfo', 'DisplayConfigSetDeviceInfo'):
            setattr(user32, name, mock.Mock(side_effect=getattr(self, name)))
        return user32

    def percent(self):
        return more.WIN_SCALES[self.step + more.WIN_SCALES.index(self.offers(self.size)[0])]

    def EnumDisplaySettingsW(self, device, which, mode):
        # (it is asked for with its size filled in)
        assert (device, mode._obj.size) == (None, 220)
        if which != 0xFFFFFFFF and which >= 2 * len(self.sizes):
            return 0
        # (each size is there twice, with two numbers of colours)
        mode._obj.width, mode._obj.height = self.size if which == 0xFFFFFFFF else self.sizes[which // 2]
        return 1

    def ChangeDisplaySettingsW(self, mode, flags):
        assert flags == 0
        if mode is None:
            size = self.usual
        else:
            assert (mode._obj.size, mode._obj.fields) == (220, 0x180000)
            size = mode._obj.width, mode._obj.height
        if size not in self.sizes:
            return -2
        percent, self.size = self.percent(), size
        # (the scale stays, or is the largest there)
        usual, most = (more.WIN_SCALES.index(x) for x in self.offers(size))
        self.step = min(more.WIN_SCALES.index(percent), most) - usual
        self.did.append(size)
        return 0

    def GetDisplayConfigBufferSizes(self, flags, paths, modes):
        assert flags == 2
        paths._obj.value, modes._obj.value = 3, 5
        return 0

    def QueryDisplayConfig(self, flags, paths, path, modes, mode, topology):
        # a second screen left of the main one, whose number is the same on
        # another adapter
        paths._obj.value, modes._obj.value = 2, 4
        path[:144] = struct.pack('<8s3I52x', b'other   ', 7, 0, 0) + struct.pack('<8s3I52x', b'adapter ', 7, 2, 0)
        for at, place in (0, (-1920, 0)), (2, (0, 0)):
            struct.pack_into('<2I8s5i', mode, 64 * at, 1, 7, b'adapter ', self.size[0], self.size[1], 4, *place)
        struct.pack_into('<2I8s12I', mode, 64, 2, 9, b'adapter ', *[0] * 12)  # (a monitor's, all of it 0)
        return 0

    def steps(self):
        usual, most = (more.WIN_SCALES.index(x) for x in self.offers(self.size))
        return -usual, self.step, most - usual

    def DisplayConfigGetDeviceInfo(self, asked):
        assert len(asked) == 32 and struct.unpack_from('<iI8sI', asked.raw) == (-3, 32, b'adapter ', 7)
        struct.pack_into('<3i', asked, 20, *self.steps())
        return 0

    def DisplayConfigSetDeviceInfo(self, told):
        assert len(told) == 24
        kind, size, adapter, number, step = struct.unpack('<iI8sIi', told.raw)
        assert (kind, size, adapter, number) == (-4, 24, b'adapter ', 7)
        first, _, last = self.steps()
        if not first <= step <= last:
            return 87
        self.step = step
        self.did.append(self.percent())
        return 0


class AScaledScreen(unittest.TestCase):

    def windows(self, display):
        """The system with that display, whose waits take no time."""
        for patch in (mock.patch.object(more.ctypes, 'WinDLL', lambda name, **kw: display.user32(), create=True),
                      mock.patch.object(more.ctypes, 'WINFUNCTYPE', more.ctypes.CFUNCTYPE, create=True),
                      mock.patch.object(more.time, 'sleep'), mock.patch.object(more, 'log', lambda text: None)):
            patch.start()
            self.addCleanup(patch.stop)
        return more.WindowsSystem()

    def test_the_pictures_have_the_screens_pixels(self):
        tour, steps = read(ui_tour.SCRIPT), read(more.STEPS)
        text = more.compose(tour, steps, percent=150)
        self.assertIn('''
   if pSize is empty then
      put trunc(1.5 * (item 3 of pRect - item 1 of pRect)) & comma & trunc(1.5 * (item 4 of pRect - item 2 of pRect)) into pSize
      export snapshot from rect pRect at size pSize to file tFile as PNG
   else
      export snapshot from rect pRect at size pSize to file tFile as PNG
   end if
''', text)
        # nothing else is changed, but where xdotool's mouse goes
        old, new = more.compose(tour, steps).split('\n'), text.split('\n')
        self.assertEqual(len(new), len(old) + 1)
        at = [i for i, x in enumerate(new) if x.startswith('      put trunc(1.5 ')][0]
        del new[at]
        changed = [(x.strip(), y.strip()) for x, y in zip(old, new) if x != y]
        self.assertEqual(changed[-1][0], 'export snapshot from rect pRect to file tFile as PNG')
        self.assertIn(('put "xdotool mousemove" && pX && pY && "click 1" into tCommand',
                       'put "xdotool mousemove" && round(1.5 * pX) && round(1.5 * pY) && "click 1" into tCommand'), changed)
        self.assertIn(('get shell("xdotool mousemove 340 240")', 'get shell("xdotool mousemove 510 360")'), changed)
        self.assertEqual(sum('xdotool mousemove' in x for x, _ in changed), len(changed) - 1)
        self.assertEqual(sum('xdotool mousemove' in x for x in old), len(changed) - 1)

    def test_a_tour_that_moves_the_mouse_in_another_way_is_told(self):
        tour, steps = read(ui_tour.SCRIPT), read(more.STEPS)
        with self.assertRaisesRegex(ValueError, '1 such pictures, and 6 of 7 such moves'):
            more.compose(tour + 'get shell("xdotool mousemove" && tPlace)\n', steps, percent=200)
        with self.assertRaisesRegex(ValueError, 'has 0 such pictures'):
            more.compose(tour.replace('to file tFile as PNG', 'to file tFile as JPEG'), steps, percent=200)

    def test_what_the_script_says_of_it(self):
        self.assertIn('tourRecord "INFO the screen has" && sMoreScale && "pixels to a point"', read(more.STEPS))
        for said, percent in ('1', 100), ('1.25', 125), ('2', 200):
            self.assertEqual(more.drawn_at(['STARTED', 'INFO the screen has %s pixels to a point' % said]), percent)
        self.assertIsNone(more.drawn_at(['STARTED', 'INFO the screen has no pixels to a point']))

    def test_linux(self):
        for before in {}, {'GDK_SCALE': '1'}:
            with mock.patch.dict(os.environ, before):
                if not before:
                    os.environ.pop('GDK_SCALE', None)
                system = more.LinuxSystem()
                with self.assertRaisesRegex(more.HandError, 'whole numbers'):
                    system.enlarge(150)
                system.enlarge(200)
                self.assertEqual(os.environ['GDK_SCALE'], '2')
                system.restore()
                self.assertEqual(os.environ.get('GDK_SCALE'), before.get('GDK_SCALE'))

    @unittest.skipUnless(sys.platform.startswith('linux'), 'Linux only')
    def test_linux_has_a_larger_screen_for_it(self):
        ran, args = [], ['--install', 'an-ide', '--out', 'x', '--scale', '200']
        with mock.patch.dict(os.environ), mock.patch.object(more.shutil, 'which', lambda name: '/usr/bin/' + name), \
                mock.patch.object(more.subprocess, 'call', lambda command: ran.append(command) or 3):
            os.environ.pop('DISPLAY', None)
            self.assertEqual(more.main(args), 3)
        self.assertEqual(ran, [['xvfb-run', '-a', '-s', '-screen 0 2880x1800x24', sys.executable,
                                os.path.abspath(more.__file__)] + args])

    def test_the_mac(self):
        with self.assertRaisesRegex(more.HandError, '--scale is for Windows and Linux'):
            more.MacSystem().enlarge(200)

    def test_windows_on_a_small_screen(self):
        # as a build machine's: of the sizes with too little room the largest
        display = Display([(800, 600), (1920, 1080), (1024, 768), (1080, 1920)], (1024, 768))
        system = self.windows(display)
        self.assertEqual(system.modes(), ([(800, 600), (1024, 768), (1080, 1920), (1920, 1080)], (1024, 768)))
        system.enlarge(150)
        self.assertEqual((display.did, system.times), ([(1920, 1080), 150], 1.5))
        # (a press where nothing is, above a taskbar that is larger too)
        with mock.patch.object(system, 'press') as press:
            system.reach(4, (0, 0, 9, 9), (1920, 1080))
        press.assert_called_once_with(1908, 972)
        display.did.clear()
        system.restore()
        self.assertEqual((display.did, system.times), ([(1024, 768), 100], 1.0))
        system.restore()
        self.assertEqual(len(display.did), 2)

    def test_windows_on_a_screen_with_room(self):
        # a person's own: its size stays, and its scale comes back
        display = Display([(1920, 1080), (2560, 1440), (3840, 2160)], (3840, 2160), 200, lambda size: (300, 350))
        system = self.windows(display)
        system.enlarge(150)
        system.restore()
        self.assertEqual(display.did, [150, 200])
        # the smallest size that has the room, when it has not
        display = Display([(1920, 1080), (2560, 1440), (3840, 2160)], (1920, 1080), 125, lambda size: (100, 200))
        system = self.windows(display)
        system.enlarge(125)
        self.assertEqual((display.did, display.size), ([(2560, 1440), 125], (2560, 1440)))

    def test_windows_that_does_not_offer_it(self):
        system = self.windows(Display([(1024, 768)], (1024, 768)))
        with self.assertRaisesRegex(more.HandError, 'nothing at more than 100 percent on this screen of 1024 by 768 pixels'):
            system.enlarge(150)
        with self.assertRaisesRegex(more.HandError, 'Windows has these: --scale 100, 125, 150'):
            system.enlarge(110)
        # nor says which screens there are, as where nobody is signed in
        user32 = system.user32
        user32.QueryDisplayConfig.side_effect = lambda *args: 5
        with self.assertRaisesRegex(more.HandError, r'which screens there are \(5\)'):
            system.enlarge(150)


class MacLook(unittest.TestCase):
    """screencapture, made up: how the screen's picture is read."""

    PICTURE = 2, 1, bytes([1, 2, 3, 255, 4, 5, 6, 255])

    def system(self, files):
        """The system, whose screencapture writes the file of the kind it
        is told from files, or none; the kinds asked for are in ran."""
        self.ran = []

        def run(command, **kw):
            self.assertEqual(command[:4], ['screencapture', '-x', '-m', '-t'])
            self.ran.append(command[4])
            if command[4] in files:
                with open(command[5], 'wb') as f:
                    f.write(files[command[4]])
            return subprocess.CompletedProcess(command, 0 if command[4] in files else 1)
        for patch in (mock.patch.object(more.subprocess, 'run', run),
                      mock.patch.object(more, 'log', lambda text: None)):
            patch.start()
            self.addCleanup(patch.stop)
        return more.MacSystem()

    def test_a_bmp_file_is_read(self):
        system = self.system({'bmp': bmp_file(self.PICTURE, 32), 'png': b''})
        self.assertEqual([system.look(), system.look()], [self.PICTURE] * 2)
        self.assertEqual(self.ran, ['bmp', 'bmp'])

    def test_a_png_file_when_there_is_no_bmp_file(self):
        # (and from then on: it is not tried again at each look)
        png = drawing_diff.write_png(*self.PICTURE)
        for files in ({'png': png}, {'bmp': b'BM and no more', 'png': png}):
            system = self.system(files)
            self.assertEqual([system.look(), system.look()], [self.PICTURE] * 2)
            self.assertEqual(self.ran, ['bmp', 'png', 'png'])

    def test_no_file_at_all(self):
        with self.assertRaisesRegex(more.HandError, 'no picture of the screen'):
            self.system({}).look()


class MacAsks(unittest.TestCase):
    """The question of macOS whether a program may look for devices on the
    local network, in front of everything until it is told."""

    def test_it_is_told_when_escape_closed_nothing(self):
        system = more.MacSystem()
        ran = []
        with mock.patch.object(system, 'script', lambda text, *args: ran.append(text) or 'Allow it?'):
            self.assertEqual(system.answer(), 'Allow it?')
            system.reach(0, (0, 0, 9, 9), (99, 99))
            self.assertEqual(ran, [more.MAC_QUESTION])
            system.reach(1, (0, 0, 9, 9), (99, 99))
        self.assertEqual(ran, [more.MAC_QUESTION] * 2)

    def test_the_other_systems_ask_nothing(self):
        self.assertEqual(more.System().answer(), '')

    def test_the_print_dialog_brings_it(self):
        steps = re.findall(r'^   moreSystemDialog .*"(g14-[a-z-]+)"(?:, (\d+))?$', read(more.STEPS), re.M)
        self.assertEqual({name: int(wait) for name, wait in steps if wait}, {'g14-native-printer': 4000})
        self.assertGreater(len(steps), 5)


class MacMenus(unittest.TestCase):
    """System Events, made up: where a menu of the menu bar is."""

    NONE = more.HandError('osascript: execution error: Error: Error: Invalid index. (-1719)')

    def system(self, *says):
        """The system, which says the first of says, then the next and at
        last always the last, an error or a place, a second each; now is
        its clock, which only that and a sleep move on."""
        self.now, self.asked = 0.0, 0

        def script(text, *args):
            self.assertEqual(text, more.MAC_MENUS)
            said = says[min(self.asked, len(says) - 1)]
            self.asked += 1
            self.now += 1
            if isinstance(said, Exception):
                raise said
            return said

        def sleep(seconds):
            self.now += seconds
        system = more.MacSystem()
        for patch in (mock.patch.object(system, 'script', script), mock.patch.object(more.time, 'sleep', sleep),
                      mock.patch.object(more.time, 'monotonic', lambda: self.now), mock.patch.object(more, 'log', lambda text: None)):
            patch.start()
            self.addCleanup(patch.stop)
        return system

    def test_it_is_asked_again_until_it_knows(self):
        # the first menus of a set on an Intel Mac, 27 December 2026: three
        # steps of 15 seconds each were told that there is no such menu
        system = self.system(self.NONE, more.HandError('osascript: AppleEvent handler failed. (-10000)'), self.NONE, '10,0,50,22')
        self.assertEqual(system.place('menu', 3033, 'File'), (30, 11))
        self.assertEqual(self.asked, 4)
        # (and once it knows, once)
        self.assertEqual(system.place('menu', 3033, 'File'), (30, 11))
        self.assertEqual(self.asked, 5)

    def test_it_is_not_asked_for_ever(self):
        system = self.system(self.NONE)
        with self.assertRaisesRegex(more.HandError, r'\(-1719\)'):
            system.place('menu', 3033, 'File')
        self.assertGreaterEqual(self.now, system.PATIENCE)
        self.assertLess(self.now, system.PATIENCE + 3)

    def test_an_item_of_a_menu_that_is_open_is_there_soon(self):
        system = self.system(self.NONE)
        with self.assertRaises(more.HandError):
            system.place('item', 3033, 'File', 'No such item')
        self.assertLess(self.now, 8)

    def test_the_script_waits_for_it(self):
        # an ask may take the 20 seconds that osascript is given, and the
        # session is ended when the script says nothing for as long as this
        tenths = int(re.search(r'(?ms)^function moreHandSaid$.*?repeat with tTenth = 1 to (\d+)$', read(more.STEPS)).group(1))
        self.assertGreater(tenths / 10, more.MacSystem.PATIENCE + 20)
        self.assertLess(tenths / 10, inspect.signature(more.Watcher.__init__).parameters['quiet'].default)
        self.assertIn('throw "the hand was not done in %d s"' % (tenths // 10), read(more.STEPS))


class InCI(unittest.TestCase):
    """The workflow that takes them, by hand, on a release."""

    @classmethod
    def setUpClass(cls):
        import yaml
        cls.text = read(os.path.join(ROOT, '.github', 'workflows', 'ui-tour.yml'))
        cls.workflow = yaml.safe_load(cls.text)
        cls.job = cls.workflow['jobs']['tour']
        cls.steps = {x.get('name'): x for x in cls.job['steps']}

    def test_it_is_asked_for(self):
        # (PyYAML reads the key "on" as true)
        asked = self.workflow[True]['workflow_dispatch']['inputs']['pictures']
        self.assertEqual((asked['type'], asked['default'], asked['options']), ('choice', 'tour', ['tour', 'added', 'all']))
        # and started beside the tour of the same branch it does not end it
        self.assertIn("-${{ inputs.pictures || 'tour' }}", self.workflow['concurrency']['group'])

    def machines(self):
        return json.loads(re.search(r"'(\[[^']*\])'", self.job['strategy']['matrix']['runner']).group(1))

    def test_one_machine_can_be_asked_for(self):
        asked = self.workflow[True]['workflow_dispatch']['inputs']['runner']
        self.assertEqual((asked['type'], asked['default']), ('choice', 'all'))
        # (two are not among "all": the web IDE, test_ui_tour_more_web.py,
        # and the second download for Linux, which older releases do not have)
        gtk3 = [x for x in asked['options'] if x.endswith('-gtk3')]
        self.assertEqual(gtk3, [x + '-gtk3' for x in self.machines() if x.startswith('ubuntu')])
        self.assertEqual([x for x in asked['options'] if x not in gtk3], ['all'] + self.machines() + ['web'])
        # (a pull request asks for none: all of them)
        self.assertIn("(inputs.runner || 'all') == 'all' && '[", self.job['strategy']['matrix']['runner'])
        # and one started beside another's does not end it
        self.assertIn("inputs.runner || 'all'", self.workflow['concurrency']['group'])

    def test_each_choice_has_its_machine(self):
        for asked in self.machines():
            self.assertEqual(value(self.job['runs-on'], matrix_runner=asked), asked)
        self.assertEqual(value(self.job['runs-on'], matrix_runner='ubuntu-24.04-gtk3'), 'ubuntu-24.04')
        self.assertEqual(value(self.job['runs-on'], matrix_runner='ubuntu-24.04-arm-gtk3'), 'ubuntu-24.04-arm')

    @unittest.skipIf(sys.platform == 'win32', 'the step runs in bash')
    def test_each_machine_has_the_package_of_its_system(self):
        """Of the newest release, of one that is named, and of a build: the
        step, with a gh that has all of them."""
        made = '''#!/bin/bash
echo "gh $*" >> "$RUNNER_TEMP/said"
[ "$1 $2" = 'release list' ] && { printf 'nightly-9\\nv2\\nv1\\n'; exit; }
kind="$1 $2" what=$3
while [ $# -gt 0 ]; do
  case $1 in --dir) dir=$2 ;; --pattern) pattern=$2 ;; --name) name=$2 ;; esac
  shift
done
[ -z "$dir" ] || cd "$dir" || exit 1
while read -r kept file; do
  file=OXT-Beyond-$what-$file
  # (v1: a release whose first download for Linux is the one with GTK 3)
  if [ "$what" = v1 ]; then
    case $file in
      *-linux-*-gtk3*) file=${file/-gtk3/} ;;
      *-linux-x86_64*) file=${file/x86_64/x86_64-gtk2} ;;
      *-linux-arm64*) file=${file/arm64/arm64-gtk2} ;;
    esac
  fi
  case $kind in
    'release view') echo "$file" ;;
    'release download') [[ $file == $pattern ]] && : > "$file" ;;
    'run download') [ "$kept" = "$name" ] && : > "$file" ;;
  esac
done <<'FILES'
OXT-Beyond-win-x86_64 win-x86_64.exe
OXT-Beyond-win-x86_64 win-x86_64-portable.zip
OXT-Beyond-win-x86_64 win-x86_64-core-portable.zip
OXT-Beyond-mac-universal mac-universal.dmg
OXT-Beyond-mac-universal mac-universal.zip
OXT-Beyond-linux-x86_64 linux-x86_64.tar.xz
OXT-Beyond-linux-x86_64 linux-x86_64-core.tar.xz
OXT-Beyond-linux-x86_64-gtk3 linux-x86_64-gtk3.tar.xz
OXT-Beyond-linux-x86_64-gtk3 linux-x86_64-gtk3-core.tar.xz
OXT-Beyond-linux-arm64 linux-arm64.tar.xz
OXT-Beyond-linux-arm64-gtk3 linux-arm64-gtk3.tar.xz
FILES
exit 0
'''
        step = self.steps['Download the release']
        for runner, asset in {
                'windows-2022': 'win-x86_64-portable.zip', 'ubuntu-24.04': 'linux-x86_64.tar.xz',
                'ubuntu-24.04-gtk3': 'linux-x86_64-gtk3.tar.xz', 'ubuntu-24.04-arm': 'linux-arm64.tar.xz',
                'ubuntu-24.04-arm-gtk3': 'linux-arm64-gtk3.tar.xz', 'macos-15': 'mac-universal.zip',
                'macos-15-intel': 'mac-universal.zip', 'macos-26': 'mac-universal.zip'}.items():
            for tag, what, title in (('', 'v2', 'v2'), ('v1', 'v1', 'v1'), ('51901019642', '51901019642', 'run 51901019642')):
                with self.subTest(runner=runner, tag=tag), tempfile.TemporaryDirectory() as folder:
                    status, printed = run_step(
                        step, folder, {'gh': made}, TAG=tag, REPO='public/one', GITHUB_REPOSITORY='builds/one',
                        PLATFORM=value(self.job['env']['PLATFORM'], matrix_runner=runner),
                        GTK3=value(step['env']['GTK3'], matrix_runner=runner))
                    self.assertEqual(status, 0, printed)
                    wanted = asset.replace('-gtk3', '') if tag == 'v1' else asset
                    self.assertEqual(read(os.path.join(folder, 'env')).splitlines(), [
                        'RELEASE_TAG=%s' % title,
                        'PACKAGE=%s' % os.path.join(folder, 'dist', 'OXT-Beyond-%s-%s' % (what, wanted))])
                    asked = read(os.path.join(folder, 'said')).splitlines()[-1]
                    self.assertIn(' download %s --repo %s ' % (what, 'builds/one' if title[:3] == 'run' else 'public/one'), asked)

    def test_what_each_choice_runs(self):
        # (a pull request chooses nothing)
        theirs = 'IDE screenshots, light', 'IDE screenshots, dark', 'Everyday IDE tasks'
        added = self.steps['The added IDE screenshots']
        for pictures, own, more_too, with_tour in (('', True, False, ''), ('tour', True, False, ''),
                                                   ('added', False, True, ''), ('all', False, True, '--with-tour')):
            with self.subTest(pictures):
                asked = {'inputs_pictures': pictures, 'matrix_runner': 'macos-15'}
                self.assertEqual([value(self.steps[x]['if'], **asked) for x in theirs], [own] * 3)
                self.assertEqual(value(added['if'], **asked), more_too)
                self.assertEqual(value(added['env']['WITH_TOUR'], **asked), with_tour)
        self.assertIn(' --platform "$PLATFORM" $WITH_TOUR ', added['run'])

    def test_light_and_dark_where_the_page_looks_for_them(self):
        run = self.steps['The added IDE screenshots']['run']
        self.assertIn('for appearance in light dark', run)
        self.assertIn('tools/ci/ui_tour_more.py ${LAYOUT:---package=$PACKAGE} --platform "$PLATFORM"', run)
        self.assertIn('--out "$RUNNER_TEMP/ui-tour/$appearance"', run)
        self.assertIn('tools/ci/ui_tour_page.py "$RUNNER_TEMP/ui-tour"', self.steps['Review page']['run'])
        self.assertEqual(self.steps['Upload the screenshots']['with']['path'], '${{ runner.temp }}/ui-tour')

    def test_some_steps_can_be_asked_for(self):
        asked = self.workflow[True]['workflow_dispatch']['inputs']['only']
        # (empty: all of them)
        self.assertEqual((asked['type'], asked['default']), ('string', ''))
        step = self.steps['The added IDE screenshots']
        # through the environment, so that no word of it is run by the shell
        self.assertEqual(step['env']['ONLY'], '${{ inputs.only }}')
        self.assertIn('--only "$ONLY"', step['run'])
        self.assertNotIn('inputs.', step['run'])

    def test_a_scaled_screen_can_be_asked_for(self):
        asked = self.workflow[True]['workflow_dispatch']['inputs']['scale']
        # (words, not numbers: a choice's are)
        self.assertEqual((asked['type'], asked['default'], asked['options']), ('choice', '100', ['100', '125', '150', '200']))
        for percent in asked['options']:
            self.assertIn(int(percent), more.WIN_SCALES)
        step = self.steps['The added IDE screenshots']
        self.assertEqual(step['env']['SCALE'], '${{ inputs.scale }}')
        self.assertIn('--scale "$SCALE"', step['run'])
        # and one started beside another scale's does not end it
        self.assertTrue(self.workflow['concurrency']['group'].endswith("-${{ inputs.scale || '100' }}"))

    def test_linux_has_what_the_hand_uses(self):
        install = self.steps['Install Xvfb, the GTK themes and the runtime libraries']['run']
        packages = re.search(r'pkgs=\(([^)]*)\)', install).group(1).split()
        for package in ('xvfb', 'xdotool', 'imagemagick'):
            self.assertIn(package, packages)

    @unittest.skipUnless(sys.platform.startswith('linux'), 'the step is for Linux')
    def test_linux_has_the_libraries_of_the_packages_own_list(self):
        """GTK 3's for the download that is made with it; and those of the
        repository's list for a release that is older than the list."""
        step = self.steps['Install Xvfb, the GTK themes and the runtime libraries']
        programs = {'tools/ci/apt-install.sh': 'echo "$*" >> "$RUNNER_TEMP/installed"\n',
                    'apt-cache': '#!/bin/bash\n[ "${@: -1}" = libgtk-3-0t64 ]\n'}
        for has_list, expected in ((True, 'libx11-6 libgtk-3-0t64'), (False, 'libone')):
            with self.subTest(has_list), tempfile.TemporaryDirectory() as folder:
                package = os.path.join(folder, 'package')
                for path, text in ((os.path.join(package, 'OXT-Beyond-1', 'OXT-Beyond'), 'an engine\n'),
                                   (os.path.join(package, 'OXT-Beyond-1', 'linux', 'libraries.txt'),
                                    '# soname use deb rpm\nlibX11.so.6 gui libx11-6 libX11\nlibgdk-3.so.0 gui libgtk-3-0 gtk3\n'
                                    'libgtk-3.so.0 gui libgtk-3-0 gtk3\n') if has_list else (None, None),
                                   (os.path.join(folder, 'Installer', 'linux', 'libraries.txt'), 'libone.so.1 core libone one\n')):
                    if path:
                        os.makedirs(os.path.dirname(path), exist_ok=True)
                        with open(path, 'w') as f:
                            f.write(text)
                subprocess.run(['tar', '-cJf', 'one.tar.xz', '-C', 'package', 'OXT-Beyond-1'], cwd=folder, check=True, timeout=60)
                os.makedirs(os.path.join(folder, 'tools', 'ci'))
                status, printed = run_step(step, folder, programs, cwd=folder, GITHUB_WORKSPACE=folder,
                                           PACKAGE=os.path.join(folder, 'one.tar.xz'))
                self.assertEqual(status, 0, printed)
                first, second = read(os.path.join(folder, 'installed')).splitlines()
                self.assertEqual(first, '--update')
                self.assertTrue(second.startswith('xvfb ') and second.endswith(' imagemagick ' + expected), second)

    def test_no_build_starts_for_them(self):
        for name in ('build-linux.yml', 'build-windows.yml', 'build-macos.yml'):
            text = read(os.path.join(ROOT, '.github', 'workflows', name))
            for path in (more.STEPS, more.__file__, ui_tour_words.__file__):
                self.assertIn("      - 'tools/ci/%s'\n" % os.path.basename(path), text)


@unittest.skipUnless(sys.platform == 'win32', 'Windows only')
class Windows(unittest.TestCase):

    def test_the_screen_can_be_looked_at(self):
        width, height, rgba = more.WindowsSystem().look()
        self.assertGreater(width * height, 300000)
        self.assertEqual(len(rgba), 4 * width * height)
        self.assertEqual(set(rgba[3::4]), {255})

    def test_the_screens_size_and_scale(self):
        # (read, not changed: this may be a person's own)
        system = more.WindowsSystem()
        sizes, size = system.modes()
        self.assertIn(size, sizes)
        self.assertEqual(system.look()[:2], size)
        first, now, last = system.scale()
        self.assertTrue(-len(more.WIN_SCALES) < first <= now <= last < len(more.WIN_SCALES), (first, now, last))

    def test_a_window_that_is_no_dialog_is_left_alone(self):
        # (the desktop's own, which is under every point)
        more.WindowsSystem().reach(2, (0, 0, 2, 2), (1024, 768))

    def test_no_window_is_of_no_process(self):
        # (asked, and nothing done: what is in front stays there)
        self.assertIs(more.WindowsSystem().front('4294967295'), False)

    def test_a_window_is_minimized_and_comes_back(self):
        # one of its own: whose computer this is keeps theirs as they are
        from ctypes import wintypes as w
        user32 = ctypes.WinDLL('user32')
        user32.CreateWindowExW.argtypes = [w.DWORD, w.LPCWSTR, w.LPCWSTR, w.DWORD] + [ctypes.c_int] * 4 + [
            w.HWND, w.HMENU, w.HINSTANCE, w.LPVOID]
        user32.CreateWindowExW.restype = w.HWND
        user32.DestroyWindow.argtypes = user32.IsIconic.argtypes = [w.HWND]
        user32.PeekMessageW.argtypes = [ctypes.POINTER(w.MSG), w.HWND, w.UINT, w.UINT, w.UINT]
        user32.DispatchMessageW.argtypes = [ctypes.POINTER(w.MSG)]
        # (WS_OVERLAPPEDWINDOW and WS_VISIBLE)
        window = user32.CreateWindowExW(0, 'STATIC', 'A window of a test', 0x10CF0000, 20, 20, 300, 200,
                                        None, None, None, None)
        self.assertTrue(window)
        self.addCleanup(user32.DestroyWindow, window)

        def iconic(expected):
            message, until = w.MSG(), time.monotonic() + 10
            while bool(user32.IsIconic(window)) != expected and time.monotonic() < until:
                while user32.PeekMessageW(ctypes.byref(message), None, 0, 0, 1):
                    user32.DispatchMessageW(ctypes.byref(message))
                time.sleep(0.02)
            return bool(user32.IsIconic(window))
        system = more.WindowsSystem()
        its = window, 'A window of a test'
        self.assertIn(its, system.windows())
        self.assertIn(window, system.visible())
        with mock.patch.object(system, 'windows', lambda: [its]):
            self.assertEqual(system.clear(), [its[1]])
        self.assertTrue(iconic(True))
        self.assertNotIn(its, system.windows())
        system.restore()
        self.assertFalse(iconic(False))
        self.assertIn(its, system.windows())


@unittest.skipUnless(sys.platform == 'darwin', 'macOS only')
class Mac(unittest.TestCase):

    def test_the_scripts_compile(self):
        with tempfile.TemporaryDirectory() as folder:
            for script in (more.MAC_MOUSE, more.MAC_KEY, more.MAC_MENUS, more.MAC_QUESTION):
                proc = subprocess.run(['osacompile', '-l', 'JavaScript', '-o', os.path.join(folder, 'x.scpt'), '-e', script],
                                      stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=60)
                self.assertEqual((proc.returncode, proc.stdout), (0, b''))

    def test_the_screen_can_be_looked_at(self):
        system = more.MacSystem()
        width, height, rgba = system.look()
        self.assertEqual(len(rgba), 4 * width * height)
        self.assertEqual(system.kinds[0][0], 'bmp')


if __name__ == '__main__':
    unittest.main()
