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

"""Check what scripts get for the keys and the mouse, in an engine with windows.

  python3 tools/ci/input_check.py --engine FILE [--platform NAME] [--peer FILE]
      [--log FILE] [--only WORDS]... [--record]

Another program types and clicks as a keyboard and a mouse do: x11_peer.py on
Linux, windows_peer.cpp on Windows and mac_peer.mm on macOS. The engine has a
window with fields, buttons and a menu (input-check.livecodescript), and notes each
message that comes. tools/ci/input-check has what came for each of SCENARIOS from
an engine as old stacks know it, one file for each platform: a line that is
different, missing or new is something that a script gets differently. "--record"
writes the file anew, for a change that is meant.

For accents and for characters by their number GTK's own input method decides, and
newer versions of GTK 3 have another one than GTK 2 (ALSO). input-check/linux-gtk3.txt
has what comes then, and with an engine of the GTK 3 build (BUILDING.md) a scenario may
be as in either file: which one comes is up to the GTK of the computer.

It moves the mouse and types, so nobody can use the computer meanwhile. On Linux
it has a screen of its own (Xvfb), and "--platform windows" there runs a Windows
engine with Wine. Exit status 0 when every scenario is as it was, 1 otherwise.
"""

import difflib
import os
import queue
import sys
import threading
import time

from clipboard_exchange import HERE, Wrong, arguments, report, run

SCRIPT = os.path.join(HERE, 'input-check.livecodescript')
INSERT = os.path.join(HERE, 'mac_insert.mm')
FOLDER = 'input-check'
PLATFORM = {'linux': 'linux', 'win32': 'windows', 'darwin': 'mac'}.get(sys.platform, 'linux')

# What each folder's files begin with
ABOUT = {
    FOLDER: '# What scripts get for keys and the mouse (tools/ci/input_check.py, which also\n',
    'window-check': '# What is seen of the windows of stacks (tools/ci/window_check.py, which also\n',
    'screen-check': '# What is seen of the screens, and on them (tools/ci/screen_check.py, which also\n',
    'snapshot-check': '# What the pictures of the screen show (tools/ci/snapshot_check.py, which also\n',
}

# Actions: "key K" (or "key MODIFIER+K"), "down K", "up K", "hold K" (one that is down
# comes again and again), "type NUMBER" (a character), "insert NUMBER" (one from the
# palette of characters of a Mac, for which no key is pressed), "move X,Y" in the
# window, "press N", "release N", "click N", "wheel DIRECTION", "leave" and "come back"
# (to and from a window of another program) and "wait MILLISECONDS" are what the other
# program does ("painted WINDOW" on Windows: it is, soon after it has to be); "do LINE" is
# a line of script, and "say WHAT" one that writes something among the messages. The names
# of the keys are in KEYS.

# Places in the window
PUSH, OTHER, DRAWN, MENU, WORDS = '250,25', '350,25', '250,80', '250,175', '40,65'
NOWHERE, BESIDE, OUTSIDE, SECOND = '300,250', '100,250', '700,250', '480,50'

# How a scenario starts: whether an empty field has the focus or nothing has, and where
# the mouse is
FIELD, CARD = (True, NOWHERE), (False, NOWHERE)


def at(place):
    return False, place


TEXT = 'say "text:" & field "one"'
# (long enough that a click is none of those before it)
PAUSE = 'wait 700'

LETTERS = 'abcdefghijklmnopqrstuvwxyz'
DIGITS = '0123456789'
MODIFIERS = ('shift', 'control', 'alt', 'command')
KEYS = (list(LETTERS + DIGITS) + list(MODIFIERS) + ['f%d' % n for n in range(1, 13)] +
        ['keypad%s' % k for k in DIGITS] +
        ['keypadPlus', 'keypadMinus', 'keypadTimes', 'keypadDivide', 'keypadPoint', 'enter'] +
        ['space', 'return', 'tab', 'backspace', 'delete', 'escape', 'menu', 'insert', 'home', 'end', 'pageUp', 'pageDown',
         'left', 'right', 'up', 'down', 'capsLock', 'numLock', 'comma', 'period', 'minus', 'equals'])


def later(handler):
    """A script of input-check.livecodescript that runs while the other program goes on"""
    return ['do send "%s" to me in 10 milliseconds' % handler, 'wait 200']


def with_script(control, lines, actions):
    """These while the control has a script of these lines"""
    return ['do set the script of %s to "%s"' % (control, '" & return & "'.join(lines))] + actions + [
        'do set the script of %s to empty' % control]


def scenarios(platform):
    """What a user does: its name, how it starts and the actions"""
    is_mac, is_windows, is_linux = (platform == p for p in ('mac', 'windows', 'linux'))
    shortcut = 'key command+' if is_mac else 'key control+'
    keypad = ['key keypad7', 'key keypad4', 'key keypadPoint', 'key keypadPlus', 'key keypadMinus',
              'key keypadTimes', 'key keypadDivide', TEXT]
    # (a German keyboard on Windows: the American one has neither)
    german, american = (['layout 00000407'], ['layout 00000409']) if is_windows else ([], [])
    accent = 'key alt+e' if is_mac else 'key equals' if is_windows else 'key deadAcute'

    out = [
        ('letters in a field', FIELD, ['key a', 'key shift+a', 'key 1', 'key space', 'key period', TEXT]),
        ('letters without a field', CARD, ['key a', 'key shift+a', 'key 1', 'key space']),
        ('letters of other languages', FIELD, ['type e9', 'type 44f', 'type 20ac', 'type 3042', TEXT]),
        ('letters of other languages, without a field', CARD, ['type e9', 'type 44f', 'type 20ac']),
        ('a character beyond 16 bits', FIELD, ['type 1f600', TEXT, 'key backspace', TEXT]),
        ('a character beyond 16 bits, without a field', CARD, ['type 1f600']),
        ('an accent and a letter', FIELD, german + [accent, 'key e', accent, 'key space', accent, 'key x', TEXT] +
         american),
        ('an accent and a capital letter', FIELD, german + [accent, 'key shift+e', accent, 'key shift+x', TEXT] +
         american),
        ('an accent and Return', FIELD, german + [accent, 'key return', TEXT] + american),
        ('a letter that is held after an accent', FIELD, german + [accent, 'key e', 'down a', 'say 1', 'up a', TEXT] +
         american),
        ('an accent and a key of the keypad', FIELD, german + [accent, 'key keypad7', TEXT] + american),
        ('Return, Enter and Tab in a field', FIELD, ['key return', 'key enter', 'key tab', 'key shift+tab', TEXT]),
        ('Return, Enter and Tab without a field', CARD, ['key return', 'key enter', 'key tab', 'key shift+tab']),
        ('keys that edit a field', FIELD, ['key a', 'key b', 'key c', 'key backspace', 'key left', 'key delete',
                                           'key home', 'key end', 'key up', 'key down', 'key pageUp', 'key pageDown',
                                           'key escape', TEXT]),
        ('keys that edit, without a field', CARD, ['key backspace', 'key delete', 'key left', 'key right', 'key up',
                                                   'key down', 'key home', 'key end', 'key pageUp', 'key pageDown',
                                                   'key escape']),
        ('the function keys', CARD, ['key f%d' % n for n in range(1, 11)]),
        ('the keypad', FIELD, keypad),
        # (the Windows key opens the Start menu)
        ('a modifier key alone', CARD, ['key ' + k for k in MODIFIERS if not (is_windows and k == 'command')]),
        ('Control and another key', FIELD, ['key control+a', 'key control+shift+a', 'key control+1',
                                            'key control+return', 'key control+left', TEXT]),
        ('Alt and another key', FIELD, ['key alt+a', 'key alt+shift+a', 'key alt+1', 'key alt+left', TEXT]),
        ('Caps Lock', FIELD, ['key capsLock', 'key a', 'key shift+a', 'key capsLock', 'key a', TEXT]),
        ('copy, paste and undo by keys', FIELD, ['key a', 'key b', 'key shift+left', shortcut + 'c', 'key end',
                                                 shortcut + 'v', shortcut + 'v', shortcut + 'z', TEXT]),
        ('a key that is held', FIELD, ['down a', 'hold a', 'up a', 'say (the number of chars in field "one" > 3)']),
        ('two keys that overlap', FIELD, ['down a', 'down b', 'up a', 'up b', TEXT]),
        ('Shift goes up before the letter', FIELD, ['down shift', 'down a', 'up shift', 'up a', TEXT]),
        ('the keysDown', FIELD, ['down a', 'down shift', 'say the keysDown', 'up a', 'up shift', 'say the keysDown']),
        ('a menu by its key', CARD, ['key alt+t', 'key control+t'] + (['key command+t'] if is_mac else [])),
        # (they wait long enough that the next key comes meanwhile, on a slow computer too)
        ('a keyUp handler that waits for messages', CARD, with_script('card "card"', [
            'on keyUp', 'wait 1000 milliseconds with messages', 'inputCheckSay 1', 'end keyUp'], [
                'key a', 'key b', 'wait 1300'])),
        ('a keyDown handler that waits for messages', CARD, with_script('card "card"', [
            'on keyDown', 'wait 1000 milliseconds with messages', 'inputCheckSay 1', 'end keyDown'], [
                'key a', 'wait 1300', 'key b', 'key c', 'wait 2300'])),
        ('a keyDown handler of a field that waits for messages', FIELD, with_script('field "one"', [
            'on keyDown pKey', 'wait 1000 milliseconds with messages', 'inputCheckSay 1', 'pass keyDown', 'end keyDown'], [
                'key a', 'wait 1300', 'key b', 'key c', 'wait 2300', TEXT])),
        ('a keyDown handler that takes the focus away', FIELD, with_script('field "one"', [
            'on keyDown', 'focus on nothing', 'end keyDown'], german + [
                'type 44f', 'do select after text of field "one"', accent, 'key e', 'do select after text of field "one"',
                'key a', TEXT] + american)),
        ('the key for the menu of a control', FIELD, ['key menu', 'key a', TEXT]),
        ('a click on a button', at(PUSH), ['click 1']),
        ('the other buttons of the mouse', at(PUSH), ['click 2', PAUSE, 'click 3', PAUSE, 'click 4', PAUSE,
                                                      'click 5']),
        ('a double click', at(PUSH), ['click 1'] * 2),
        ('three clicks', at(PUSH), ['click 1'] * 3),
        ('five clicks', at(PUSH), ['click 1'] * 5),
        ('a click with each of two buttons', at(PUSH), ['click 1', 'click 3']),
        ('a double click and one with another button', at(PUSH), ['click 1', 'click 1', 'click 3']),
        ('two clicks at two places', at(PUSH), ['click 1', 'move ' + OTHER, 'click 1']),
        ('two clicks a few pixels apart', at(PUSH), ['click 1', 'move 252,25', 'click 1']),
        ('two buttons that overlap', at(PUSH), ['press 1', 'press 3', 'release 1', 'release 3', PAUSE, 'click 1']),
        ('a double click that overlaps another button', at(PUSH), ['click 1', 'press 1', 'press 3', 'release 1',
                                                                   'release 3']),
        ('two buttons that overlap, the second let go outside', at(PUSH), [
            'press 1', 'press 3', 'release 1', 'move ' + OUTSIDE, 'wait 800', 'release 3', 'wait 800', 'move ' + PUSH,
            'click 1']),
        ('a click with Shift, and with Control', at(PUSH), ['down shift', 'click 1', 'up shift', PAUSE,
                                                            'down control', 'click 1', 'up control']),
        ('pressed here, let go there', at(PUSH), ['press 1', 'move ' + OTHER, 'release 1']),
        # (on Windows the engine looks twice a second whether the mouse has left the window)
        ('pressed here, let go outside', at(PUSH), ['press 1', 'move ' + OUTSIDE, 'wait 800', 'release 1',
                                                    'wait 800', 'move ' + PUSH]),
        ('a mouseDown handler that is slow', at(PUSH), with_script('button "push"', [
            'on mouseDown', 'wait 300 milliseconds', 'end mouseDown'], ['click 1'])),
        ('a mouseDown handler that looks until the mouse is up', at(PUSH), with_script('button "push"', [
            'on mouseDown', 'repeat while the mouse is down', 'end repeat', 'inputCheckSay the mouse',
            'end mouseDown'], ['click 1', PAUSE, 'press 1', 'wait 300', 'release 1'])),
        ('a mouseDown handler that shows another stack here', at(PUSH), ['do inputCheckThird', 'click 1',
                                                                         'do inputCheckNoThird']),
        ('a mouseDown handler that shows another stack here, let go outside', at(PUSH), [
            'do inputCheckThird', 'press 1', 'wait 100', 'move ' + OUTSIDE, 'wait 800', 'release 1', 'wait 800',
            'do inputCheckNoThird']),
        ('a mouseMove handler that waits, and a press elsewhere', CARD, with_script('card "card"', [
            'on mouseMove', 'wait 500 milliseconds with messages', 'inputCheckSay 1', 'end mouseMove'], [
                'move 320,250', 'wait 100', 'move 340,250', 'press 1', 'wait 1200', 'release 1', 'wait 700'])),
        ('a mouseLeave handler that waits for messages', CARD, with_script('card "card"', [
            'on mouseLeave', 'wait 1200 milliseconds with messages', 'inputCheckSay 1', 'end mouseLeave'], [
                'move ' + OUTSIDE, 'wait 800', 'move ' + PUSH, 'wait 1500', 'move ' + OTHER])),
        ('the wheel over a button', at(PUSH), ['wheel up', 'wheel down', 'wheel left', 'wheel right']),
        ('the wheel over a field', at(WORDS), ['wheel up', 'wheel down']),
        ('in and out', at(PUSH), ['move ' + OTHER, 'move ' + NOWHERE, 'move ' + OUTSIDE, 'move ' + PUSH]),
        ('a click on the card', CARD, ['click 1']),
        ('a click into a field', at(WORDS), ['click 1', 'say the clickText && the clickLine']),
        ('a double click into a field', at(WORDS), ['click 1', 'click 1', 'say the selectedText']),
        ('three clicks into a field', at(WORDS), ['click 1', 'click 1', 'click 1', 'say the selectedText']),
        ('dragged over text', at('14,65'), ['press 1', 'move 40,65', 'move 100,65', 'release 1',
                                            'say word 1 of the selectedText']),
        ('dragged on a graphic', at(DRAWN), ['press 1', 'move 260,90', 'move 280,100', 'release 1']),
        ('a menu', at(MENU), ['click 1', 'wait 300', 'move 250,205', 'click 1']),
        ('a menu that is closed again', at(MENU), ['click 1', 'wait 300', 'key escape', PAUSE, 'click 1', 'wait 300',
                                                   'move ' + BESIDE, 'click 1']),
        ('two windows', CARD, ['do inputCheckSecond', 'wait 200', 'move ' + SECOND, 'click 1', 'key a',
                               'move ' + NOWHERE, PAUSE, 'click 1', 'key a', 'do inputCheckNoSecond']),
        ('another program is in front, and no longer', FIELD, ['key a', 'leave', 'wait 200', 'come back', 'wait 200',
                                                               'key b', TEXT]),
        ('a script is busy meanwhile', at(PUSH), later('inputCheckBusy') + ['click 1', 'key a', 'wait 1600']),
        # (Windows hands out what a program has posted to itself first, as the engine does for each
        # message that a script sends: up to 0.2.10 nothing was painted, and the press came when
        # the button was up again, or not before the two stopped)
        ('two scripts send themselves messages and are always late', at(PUSH), [
            'do inputCheckTurns', 'wait 500'] + (['painted Input'] if is_windows else []) + [
                'press 1', 'wait 500', 'release 1', 'wait 500', 'key a', 'wait 500', 'do inputCheckNoTurns']),
        ('a script waits meanwhile', at(PUSH), later('inputCheckHold') + ['wheel up', 'click 1', 'key a', 'wait 1600']),
        ('a double click while a script waits', at(PUSH), later('inputCheckHold') + ['click 1', 'click 1', 'wait 1600']),
        ('keys while a script waits', FIELD, later('inputCheckHold') + ['key b', 'key control+b', 'key control+1',
                                                                               'wait 1600', TEXT]),
        # (it looks all the time, and says what it sees twice)
        ('a script looks at the mouse and the keys itself', at(PUSH), later('inputCheckLook') + sum(
            ([action, 'wait 180'] for action in ('press 1', 'move ' + OTHER, 'release 1', 'down a', 'up a', 'down shift',
                                                'up shift', 'press 3', 'release 3')), []) + ['wait 1500']),
        ('a script waits for the mouse', at(PUSH), later('inputCheckWait') + ['press 1', 'wait 100', 'release 1',
                                                                              PAUSE, 'click 1', 'wait 200']),
        ('a script has what waits thrown away', at(PUSH), later('inputCheckFlush') + ['click 1', 'key a', 'wait 1600']),
    ]
    if not is_mac:
        out.append(('the keypad with NumLock', FIELD, ['key numLock'] + keypad[:-1] + ['key numLock', TEXT]))
    if not is_linux:
        # (nothing makes one on a screen without a window manager)
        out.append(('on the title bar', at(PUSH), ['move 250,-12', 'say the mouseLoc', 'move ' + OTHER]))
    if is_mac:
        out += [('a character from the palette', FIELD, ['key a', 'insert e9', 'insert a9', 'insert 44f', 'insert 1f600',
                                                         'key b', TEXT]),
                ('the wheel both ways at once', at(PUSH), ['wheel down+left', 'wheel up+right']),
                ('the wheel both ways at once, and the window goes', CARD, ['do inputCheckSecond'] + with_script(
                    'card 1 of stack "Second"', ['on rawKeyDown', 'close this stack', 'end rawKeyDown'], [
                        'move ' + SECOND, 'wheel down+left', 'move ' + NOWHERE]) + ['do inputCheckNoSecond'])]
    if is_linux:
        by_number = ['down control', 'down shift', 'key u', 'up shift', 'up control', 'key e']
        out += [('a character by its number', FIELD, by_number + ['key 9', 'key space', TEXT]),
                ('a character by its number, and the focus goes', FIELD, by_number + ['do focus on nothing', 'key 9',
                                                                                      TEXT]),
                ('typed in a second window, and text is selected in the first', FIELD, [
                    'key a', 'key control+a', 'do inputCheckSecond', 'wait 200', 'move ' + SECOND, 'click 1', 'key b',
                    'move ' + NOWHERE, 'do inputCheckNoSecond', TEXT]),
                ('the keysDown, with a key that means nothing', CARD, ['down meaningless', 'down a', 'do inputCheckKeys',
                                                                       'up a', 'up meaningless'])]
    if is_windows:
        out += [('a character by its number', FIELD, ['down alt', 'key keypad0', 'key keypad2', 'key keypad3',
                                                      'key keypad3', 'up alt', TEXT]),
                ('a key that makes two characters', FIELD, ['layout 00000401', 'key b', TEXT] + american),
                ('AltGr on a German keyboard', FIELD, german + ['key altGr+q', 'key altGr+e', 'key control+alt+q',
                                                                TEXT] + american)]
    return out


# How many milliseconds there may be from one click to the next: on a computer that is
# busy the two of a double click can be too far apart
AT_MOST = {'linux': 220, 'windows': 420, 'mac': 420}

# How often a scenario is done before what differs counts. A busy computer makes a
# difference once, when the other program is a step ahead of the engine ("the mouse"
# and "the shiftKey" say what is so now). A fault in the engine is there each time.
TRIES = 3

# What comes or does not come, as luck will have it, and so is left out
MAYBE = {
    # (a menu of macOS fades away, and for that time the mouse can be over it still)
    ('mac', 'a menu'): ['mouseEnter() card at 250,205, clicked at 250,175',
                        'mouseMove(250,205) card at 250,205, clicked at 250,175'],
}

# The file with what may come instead, with an engine that uses GTK 3. Its input method
# shows an accent until the next key since 3.24.25, gives it with a key that it does not
# go with since 3.24.28, and keeps what the keys do meanwhile to itself since 3.24.29.
ALSO = 'linux-gtk3'


def steps(actions):
    """What the other program does and what the script says, in turns"""
    out = []
    for action in actions:
        kind = 'script' if action.split(' ')[0] in ('do', 'say') else 'input'
        if not out or out[-1][0] != kind:
            out.append((kind, []))
        out[-1][1].append(action)
    return out


def events(action):
    """The single events of a "key" or a "click" """
    word, _, rest = action.partition(' ')
    if word == 'click':
        return ['press ' + rest, 'release ' + rest]
    if word == 'key':
        keys = rest.split('+')
        return ['down ' + k for k in keys] + ['up ' + k for k in reversed(keys)]
    return [action]


def folded(lines):
    """Two or more of the same groups of lines in a row are one, of a key that is held"""
    out = []
    for line in lines:
        out.append(line)
        for size in range(1, 6):
            if len(out) >= 2 * size and out[-size:] == out[-2 * size:-size]:
                del out[-size:]
                break
    return out


def uses_gtk3(engine):
    """Whether this engine for Linux is of the GTK 3 build, which has the library's name in
    it"""
    with open(engine, 'rb') as f:
        return b'libgtk-3.so' in f.read()


def expected_file(kind, folder=FOLDER):
    return os.path.join(HERE, folder, kind + '.txt')


def read_expected(kind, folder=FOLDER):
    """What came for each scenario: {name: [line]}. "kind" is a platform or ALSO."""
    out = {}
    with open(expected_file(kind, folder), encoding='utf-8') as f:
        for line in f.read().splitlines():
            if line.startswith('  '):
                out[name].append(line[2:])
            elif line and not line.startswith('#'):
                name = line
                out[name] = []
    return out


def write_expected(kind, got, folder=FOLDER, about=None):
    if kind == ALSO:
        known = read_expected('linux')
        got = {name: lines for name, lines in got.items() if lines != known.get(name)}
    with open(expected_file(kind, folder), 'w', encoding='utf-8', newline='\n') as f:
        f.write(ABOUT[about or folder] + '# writes this file: "--record")\n')
        if kind == ALSO:
            f.write('# With a newer GTK 3, where that is something else than linux.txt has\n')
        for name, lines in got.items():
            f.write('\n%s\n' % name + ''.join('  %s\n' % line for line in lines))


class Input:
    """The engine with its window, and the other program that types and clicks"""
    def __init__(self, test, platform, words):
        self.test = test
        self.engine = None
        self.at_most = AT_MOST[platform]
        self.do('start using stack "%s"\ninputCheckStart' % test.named(SCRIPT).replace('\\', '/'))
        self.do('wait 500 milliseconds with messages')
        self.engine = test.engine.proc
        self.corner = [int(n) for n in self.do('say the left of stack "Input" && the top of stack "Input"').split()]
        self.context = test.other('input', *words)
        self.other = self.context.__enter__()
        self.done = 0
        self.clicked = 0
        self.place = self.clicked_at = None
        if platform == 'windows':
            # (no window of another program is in front then, such as a console's)
            self.tell(['program Input'])
        self.focus = ['focus Input'] if platform != 'mac' else []
        # (a click makes it the active program, where there is a window manager)
        self.act(self.focus + ['move ' + NOWHERE, 'click 1', 'wait 200'])

    def do(self, script):
        # (else another one is started, which has not even the window)
        if self.engine is not None and self.engine.poll() is not None:
            raise Wrong('the engine has ended, with %s' % self.engine.returncode)
        return self.test.do(script + '\n').decode()

    def got(self):
        return self.do('say inputCheckGot()').splitlines()

    def act(self, actions):
        """Does these, and says how many milliseconds there were at most between two
        clicks"""
        lines = []
        for action in actions:
            for event in events(action):
                word, _, rest = event.partition(' ')
                if word in ('move', 'tap'):
                    self.place = rest
                    x, y = rest.split(',')
                    event = '%s %d %d' % (word, self.corner[0] + int(x), self.corner[1] + int(y))
                if word in ('press', 'wheel', 'tap'):
                    self.clicked_at = self.place
                lines.append(event)
        said = self.tell(lines)
        if any(action.startswith(('click', 'press', 'release', 'tap')) for action in actions):
            self.clicked = time.time()
        return int(said[-1].split()[1])

    def tell(self, lines, meanwhile=lambda: None):
        """The other program does these (and "meanwhile" is done). What it writes, down to "DONE" """
        before = len(self.other.lines())
        self.other.proc.stdin.write(('\n'.join(lines) + '\nend\n').encode())
        self.other.proc.stdin.flush()
        self.done += 1
        meanwhile()
        end = time.time() + 30
        while True:
            said = self.other.lines()
            if sum(line.startswith('DONE') for line in said) >= self.done:
                for line in said[before:]:
                    if line.startswith('NOTE '):
                        print(line)
                return said[before:]
            if time.time() > end or self.other.proc.poll() is not None:
                raise Wrong('the other program is gone or stands still: %s' % '; '.join(said[-3:]))
            time.sleep(0.01)

    def begin(self, in_field, place):
        """What was before is over and forgotten: the window has the keyboard, the
        clickLoc is where it was at the start, and no text is selected (a press on some
        that is can begin a drag)"""
        self.act(self.focus + (['move ' + NOWHERE, 'click 1'] if self.clicked_at != NOWHERE else []) +
                 ['move ' + place])
        self.do('put empty into field "one"\nselect before text of field "two"\n' +
                ('select after text of field "one"' if in_field else 'focus on nothing'))
        time.sleep(max(0, self.clicked + 0.7 - time.time()))
        self.got()

    def scenario(self, start, actions):
        """The lines that come for it"""
        for tries in range(5):
            time.sleep(tries)
            self.begin(*start)
            slow = False
            for kind, some in steps(actions):
                if kind == 'input':
                    slow = self.act(some) > self.at_most or slow
                    # (what has been typed is there before a script looks)
                    self.do('inputCheckSettle')
                else:
                    self.do('\n'.join(a[3:] if a.startswith('do ') else 'inputCheckSay ' + a[4:] for a in some))
            got = self.got()
            if not slow:
                # (how often a key comes that is held is a matter of time)
                return folded(got) if any(a.startswith('hold') for a in actions) else got
        raise Wrong('this computer is too busy to click twice in time')

    def works(self):
        """Whether both still run (an engine that did not answer is stopped)"""
        return self.engine.poll() is None and self.other.proc.poll() is None

    def close(self):
        self.context.__exit__(None, None, None)


def difference(one, other):
    return '\n' + '\n'.join('    ' + line for line in list(difflib.unified_diff(one, other, lineterm='', n=1))[2:])


def compared(wanted, once):
    """Whether what comes is one of these, at the first time or a later one: "once" does it
    once. A note when it was a later one."""
    for count in range(1, TRIES + 1):
        got = once()
        if got in wanted:
            return 'after %d tries' % count if count > 1 else None
    raise Wrong(min((difference(one, got) for one in wanted), key=len))


def settled(once):
    """What comes twice in a row"""
    got = once()
    for _ in range(2 * TRIES):
        before, got = got, once()
        if got == before:
            return got
    raise Wrong('something else comes each time:' + difference(before, got))


def checks(platform, words, record=None, part=0, parts=1, also=None):
    """A check for each scenario of this part, as clipboard_exchange's run() wants
    them. "also" is the kind of the file with what may come instead."""
    expected = {} if record is not None else read_expected(platform)
    instead = {} if record is not None or also is None else read_expected(also)
    state = {}

    def check(name, start, actions):
        def once(test):
            if 'input' in state and not state['input'].works():
                state.pop('input').close()
            if 'input' not in state:
                state['input'] = Input(test, platform, words(test))
            maybe = MAYBE.get((platform, name), ())
            got = [line for line in state['input'].scenario(start, actions) if line not in maybe]
            if got not in (expected.get(name), instead.get(name)):
                # (what macOS says about a program that has crashed can have the keyboard:
                # the click before the next try gives it back)
                state['input'].clicked_at = None
            return got

        def compare(test):
            if record is not None:
                record[name] = settled(lambda: once(test))
                return None
            if name not in expected:
                raise Wrong('%s has nothing about it' % os.path.basename(expected_file(platform)))
            return compared([some[name] for some in (expected, instead) if name in some], lambda: once(test))
        return compare
    out = [(name, check(name, start, actions)) for name, start, actions in scenarios(platform)[part::parts]]
    # (its input ends before the engine is told to quit)
    out.append(('the other program ends', lambda test: state['input'].close() if 'input' in state else None))
    return out


def together(runs):
    """What each of these gives, as soon as it does. They run at the same time."""
    results = queue.Queue()

    def work(one):
        try:
            for result in one:
                results.put(result)
        finally:
            results.put(None)
    for one in runs:
        threading.Thread(target=work, args=[one]).start()
    for _ in runs:
        yield from iter(results.get, None)


def make_test(platform, engine, peer, server=None, alone=False):
    """The engine and the other program of this platform, and what that is given. "server" starts
    an X server for it that is no Xvfb. "alone" is for a Mac: the engine may do there what a
    user has allowed it, which is nothing, and not what the program may that runs this."""
    if platform == 'windows':
        from windows_exchange_check import WindowsTest
        if server is not None:
            WindowsTest.server = staticmethod(server)
        return WindowsTest(engine, peer), lambda test: []
    if platform == 'mac':
        from mac_exchange_check import MacTest, build_peer

        class MacInputTest(MacTest):
            def __init__(self, engine, peer):
                super().__init__(engine, peer)
                self.insert = build_peer(self.work, INSERT, ('-dynamiclib', '-arch', 'arm64', '-arch', 'x86_64'))

            # (not for the other program too, which would answer its own questions with it)
            def engine_env(self):
                return dict(super().engine_env(), DYLD_INSERT_LIBRARIES=self.insert)

            # (else a key that is held shows the accents of its letter, when macOS has got
            # round to starting the program that does)
            def engine_command(self):
                return (self.other_command() + ['alone'] if alone else []) + super().engine_command() + [
                    '-ApplePressAndHoldEnabled', 'NO']
        return MacInputTest(engine, peer), lambda test: []
    from clipboard_exchange_check import X11Test
    return X11Test(engine), lambda test: [test.display]


def main(argv=None):
    ap = arguments(__doc__.splitlines()[0])
    ap.add_argument('--platform', choices=('linux', 'windows', 'mac'), default=PLATFORM,
                    help='what the engine is made for (default: this computer)')
    ap.add_argument('--peer', help='the other program for Windows or macOS, built before')
    ap.add_argument('--record', action='store_true', help='write down what comes instead of comparing it')
    args = ap.parse_args(argv)
    record = {} if args.record else None
    also = ALSO if args.platform == 'linux' and uses_gtk3(args.engine) else None
    # (only an engine for Linux has a screen of its own)
    parts = 3 if args.platform == 'linux' and not args.only else 1
    runs = []
    for part in range(parts):
        test, words = make_test(args.platform, os.path.abspath(args.engine), args.peer)
        runs.append(run(test, checks(args.platform, words, record, part, parts, also), args.only))
    status = report(together(runs), args.log)
    if record:
        known = {} if args.only is None else read_expected(also or args.platform)
        known.update(record)
        write_expected(also or args.platform, {name: known[name] for name, _, _ in scenarios(args.platform)
                                               if name in known})
    return status


if __name__ == '__main__':
    sys.exit(main())
