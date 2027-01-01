#!/usr/bin/env python3
# Copyright (C) 2027 OXT-Beyond contributors.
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

"""Check what fields get from the input methods that Korean, Hindi and other languages are typed with.

  python3 tools/ci/input_method_check.py --engine FILE [--log FILE] [--only WORDS]

An input method is a program of the desktop that makes the letters of several keys: IBus or Fcitx. It
gives them to the engine when it has them, which may be in the middle of a script. GTK has two ways
to each, and all are checked: the bus of the session (GTK_IM_MODULE=ibus or fcitx), as the desktops of
today set it, and the display (GTK_IM_MODULE=xim), which is older. The keys of the two fields have a
handler that is not done when the next key comes, as those of many stacks have.

Up to 0.2.10 letters changed places then: what the input method gave while a handler ran was in
front of what the handler was for, so "한글" became "ㄱ한ㄹㅡ". Plain letters too are given back by it,
and a click in another field that came right after them was there before them, so they went into that
one. Over the display nothing could be typed in a window that had been made anew, nor with an input
method that was started after the app, and the engine stood still for good now and then.

The Fcitx of Ubuntu 24.04 (5.1.7) does not always see at once what it is told over the display. An
app stood still then until something else happened on the screen: now and then when the user went to
another of its windows, or quit it. (An app of GTK 2 goes over the display there, as Fcitx is
installed: it brings its part for GTK 3 along, and not the one for GTK 2.)

The letters that it can make of some keys are in a list, of which the user takes one: a Korean
syllable in Chinese letters here, and all Chinese and Japanese. It opens where the engine says that
one writes. Up to 0.2.10 the engine said nothing, and it was in a corner of the window, over the text.

Needs Xvfb, openbox, xdotool, xwininfo, dbus-daemon and dbus-send, m17n-db, and both input methods: ibus with
its part for the engine's GTK (ibus-gtk or ibus-gtk3), ibus-hangul and ibus-m17n, and fcitx5 with its
part (fcitx5-frontend-gtk2 or fcitx5-frontend-gtk3), fcitx5-hangul and fcitx5-m17n. Exit status 0
when every check passed, 1 otherwise.
"""

import os
import re
import shutil
import signal
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

from clipboard_exchange import WINDOW, Test, Wrong, arguments, log, report, run  # noqa: E402
from grab_menu_check import start_xvfb  # noqa: E402

NEEDED = ('Xvfb', 'openbox', 'xdotool', 'xwininfo', 'dbus-daemon', 'dbus-send', 'ibus-daemon', 'ibus', 'fcitx5', 'fcitx5-remote')
# What IBus calls them
PLAIN, KOREAN, HINDI, ETHIOPIC = 'xkb:us::eng', 'hangul', 'm17n:hi:itrans', 'm17n:am:sera'
# How long there is from one key to the next, and how much longer the handler of a key takes, in milliseconds
DELAY, LONGER = 50, 20
# How often something is typed before what comes of it counts: a busy computer can be late once
TRIES = 3

# How often the user goes from one window to the other, how long the engine may take for that (in
# seconds), and how often an app is quit
CHANGES, ANSWERS, QUITS = 100, 10, 8

# The window with the list of letters, as xwininfo has it in its tree (IBus's and Fcitx's), and how far
# from the cursor it may be, in pixels. What shows IBus's is a program of its own
LIST = re.compile(r'"(?:ibus-ui-gtk3|Fcitx5 Input Window)": .* (\d+)x(\d+)\+.* \+(-?\d+)\+(-?\d+)$', re.M)
NEAR = 24
PANEL = '/usr/libexec/ibus-ui-gtk3'

# Where the fields are clicked, from the window's corner
CLICKS = {'field one': (100, 50), 'field two': (100, 250), 'start of field one': (13, 28)}
HANDLER = ('on keyDown', 'local tEnd', 'put the milliseconds + %d into tEnd' % (DELAY + LONGER),
           'repeat until the milliseconds > tEnd', 'end repeat', 'pass keyDown', 'end keyDown')
START = ('set the rect of field "Words" to 10,10,390,200\n'
         'create field "More"\n'
         'set the rect of field "More" to 10,210,390,290\n' +
         ''.join('set the textFont of field "%s" to "Sans"\n'
                 'set the textSize of field "%s" to 20\n'
                 'set the script of field "%s" to "%s"\n' % (name, name, name, '" & return & "'.join(HANDLER))
                 for name in ('Words', 'More')) +
         # (Tab goes to this one after the fields)
         'set the layer of button "Things" to top\n'
         'set the script of button "Things" to "on keyDown pKey" & return & "put pKey after field " & quote & "More" & quote'
         ' & return & "end keyDown"\n')
CLEAR = 'put empty into field "Words"\nput empty into field "More"\n'
SEEN = 'say textEncode(field "Words" & "|" & field "More", "UTF-8")\n'
# A second window, beside the first one
SECOND = ('create stack "Second"\n'
          'set the rect of stack "Second" to 600,100,1000,400\n'
          'create field "Words" in card 1 of stack "Second"\n'
          'set the rect of field "Words" of card 1 of stack "Second" to 10,10,390,200\n'
          'open stack "Second"\n'
          'set the defaultStack to "%s"\n'
          'say the windowId of stack "Second"\n' % WINDOW)
# What a stack does meanwhile
DOES = {
    'made anew': 'set the decorations of stack "%s" to "title,close"\nset the decorations of stack "%s" to "default"\n'
                 % (WINDOW, WINDOW),
    'closed and opened': 'close stack "%s"\nopen stack "%s"\nselect after text of field "Words"\n' % (WINDOW, WINDOW),
}

# What is typed, and what is in the two fields then. In < > are the keys that have a name, and what
# else happens between two letters. (The Korean one begins with Latin letters.)
CASES = (
    ('letters with none', PLAIN, 'abc DEF', 'abc DEF|'),
    ('letters with none, and another field is clicked', PLAIN, 'abcdef<field two>ghi', 'abcdef|ghi'),
    ('letters with none, and Tab goes to a button', PLAIN, 'abc<Tab><Tab>def', 'abc|def'),
    ('a Korean word', KOREAN, '<Hangul>gksrmf ', '한글 |'),
    ('a Korean word with Return in it', KOREAN, '<Hangul>gks<Return>rmf ', '한\n글 |'),
    ('a Korean word of which a part is deleted', KOREAN, '<Hangul>gksrm<BackSpace>f ', '한ㄱㄹ |'),
    ('a Korean word, and the cursor is moved', KOREAN, '<Hangul>gks<Left>rmf ', '글 한|'),
    ('a Korean word, and another field is clicked', KOREAN, '<Hangul>gks<field two>rmf ', '한|글 '),
    ('a Korean word, and the text before it is clicked', KOREAN, '<Hangul>gksrm<start of field one>f ', 'ㄹ 한그|'),
    ('a Korean word, and Tab goes to another field', KOREAN, '<Hangul>gks<Tab>rmf ', '한|글 '),
    ('a Korean word in a window that is made anew', KOREAN, '<made anew><Hangul>gksrmf ', '한글 |'),
    ('a Korean word in one that was closed', KOREAN, '<closed and opened><Hangul>gksrmf ', '한글 |'),
    ('a Hindi word', HINDI, 'namaste ', 'नमस्ते |'),
    ('a Hindi word with Return in it', HINDI, 'nam<Return>aste ', 'नम\nअस्ते |'),
    ('a Hindi word of which a part is deleted', HINDI, 'nam<BackSpace>aste ', 'नअस्ते |'),
    ('a Hindi word, and another field is clicked', HINDI, 'nam<field two>aste ', 'नम्|अस्ते '),
    ('Ethiopic words', ETHIOPIC, 'selam ' * 4, 'ሰላም ' * 4 + '|'),
)


def parts(keys):
    """What is typed, in turns: (True, what is in < >) and (False, letters)"""
    return [(part[0] == '<', part.strip('<>')) for part in re.findall('<[^>]+>|[^<]+', keys)]


class InputMethodTest(Test):
    """An engine on a screen of its own that is told to use IBus, by one of the two ways"""
    # As XMODIFIERS has it, and the keys that are others than with IBus
    NAME, KEYS = 'ibus', {}

    def __init__(self, engine, way):
        self.way = way
        self.programs = []
        self.has_input_method = False
        # The engine that has the fields
        self.ready = None
        super().__init__(engine, {})

    def open_screen(self):
        # (not the variables this was started with: they may say where there is another bus)
        self.env = dict((name, os.environ[name]) for name in ('PATH', 'LD_LIBRARY_PATH') if name in os.environ)
        for name in ('home', 'run'):
            os.mkdir(self.path(name), 0o700)
        bus = self.path(os.path.join('run', 'bus'))
        self.env.update(HOME=self.path('home'), XDG_RUNTIME_DIR=self.path('run'), LANG='C.UTF-8',
                        DBUS_SESSION_BUS_ADDRESS='unix:path=' + bus, GTK_IM_MODULE=self.way,
                        XMODIFIERS='@im=' + self.NAME)
        self.log = open(self.path('programs.log'), 'wb')
        xvfb, self.env['DISPLAY'] = start_xvfb()
        self.programs.append(xvfb)
        self.start('dbus-daemon', '--session', '--address=unix:path=' + bus, '--nofork', '--nopidfile')
        self.start('openbox')
        self.wait_until(lambda: os.path.exists(bus), 'the bus')

    def close_screen(self):
        for program in reversed(self.programs):
            # (the ones of IBus start others)
            if os.getpgid(program.pid) == program.pid:
                os.killpg(program.pid, signal.SIGKILL)
            program.kill()
            program.wait()
        self.log.close()

    def start(self, *command):
        self.programs.append(subprocess.Popen(command, env=self.env, stdin=subprocess.DEVNULL, stdout=self.log,
                                              stderr=self.log, start_new_session=True))

    def start_input_method(self):
        if self.has_input_method:
            return
        self.start('ibus-daemon', '--xim', '--panel', 'disable', '--config', 'default', '--emoji-extension', 'disable')
        self.wait_until(lambda: {PLAIN, KOREAN, HINDI, ETHIOPIC} <= set(self.ibus('list-engine', '--name-only').split()),
                        'IBus with what Korean, Hindi and Ethiopic are typed with')
        self.has_input_method = True

    def start_engine(self):
        """One that has the two fields (after one that did not answer there is a new one)"""
        if self.ready is None or self.ready.poll() is not None:
            self.do(START)
            self.ready = self.engine.proc

    def wait_until(self, is_so, what, seconds=30):
        end = time.time() + seconds
        while not is_so():
            if time.time() > end:
                raise RuntimeError('waited %d seconds for %s' % (seconds, what))
            time.sleep(0.1)

    def tool(self, *command):
        return subprocess.run(command, env=self.env, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                              stderr=self.log, timeout=30).stdout.decode('utf-8', 'replace').strip()

    def ibus(self, *args):
        return self.tool('ibus', *args)

    def use(self, name):
        """This one of IBus's input methods, which begins anew"""
        for one in (PLAIN, name):
            for _ in range(50):
                self.ibus('engine', one)
                if self.ibus('engine') == one:
                    break
                time.sleep(0.1)
            else:
                raise Wrong('IBus does not use %s' % one)

    def start_lists(self):
        """What shows the lists of letters. (The other checks go without it)"""
        self.start(PANEL)

    def xdotool(self, *args):
        self.tool('xdotool', *(str(arg) for arg in args))

    def window(self):
        return self.do('say the windowId of stack "%s"' % WINDOW).decode()

    def has_keyboard(self, window):
        self.xdotool('windowfocus', '--sync', window)
        self.do('wait 200 milliseconds with messages')

    def typed(self, name, keys):
        """Types this in the first field, with that one"""
        self.start_input_method()
        self.start_engine()
        window = self.window()
        self.has_keyboard(window)
        self.do(CLEAR)
        for place in ('field two', 'field one'):
            self.click(window, place)
        self.use(name)
        for is_named, part in parts(keys):
            if not is_named:
                self.xdotool('type', '--delay', DELAY, part)
            elif part in CLICKS:
                self.click(window, part)
            elif part in DOES:
                self.do(DOES[part])
                window = self.window()
                self.has_keyboard(window)
            else:
                self.xdotool('key', '--delay', DELAY, self.KEYS.get(part, part))

    def click(self, window, place):
        self.xdotool('mousemove', '--window', window, *CLICKS[place], 'click', 1)

    def becomes(self, wanted, seconds=6):
        """What is in the fields: that, and it stays, or what it is at the end"""
        end = time.time() + seconds
        seen = None
        while time.time() < end:
            before, seen = seen, self.do(SEEN + 'wait 250 milliseconds with messages').decode()
            if before == seen == wanted:
                break
        return seen


class FcitxTest(InputMethodTest):
    """The same with Fcitx"""
    NAME = 'fcitx'
    # (Korean is switched on with this one, the first of Fcitx's own)
    KEYS = {'Hangul': 'ctrl+space'}
    NAMES = {PLAIN: 'keyboard-us', KOREAN: 'hangul', HINDI: 'm17n_hi_itrans', ETHIOPIC: 'm17n_am_sera'}

    def start_input_method(self):
        if self.has_input_method:
            return
        folder = self.path(os.path.join('home', '.config', 'fcitx5'))
        os.makedirs(folder)
        with open(os.path.join(folder, 'profile'), 'w') as f:
            f.write('[Groups/0]\nName=Default\nDefault Layout=us\nDefaultIM=hangul\n\n%s[GroupOrder]\n0=Default\n' % ''.join(
                '[Groups/0/Items/%d]\nName=%s\nLayout=\n\n' % item for item in enumerate(self.NAMES.values())))
        self.start('fcitx5')
        # (fcitx5-remote would have the bus start a second one, as long as this one is not there)
        self.wait_until(lambda: 'true' in self.tool(
            'dbus-send', '--session', '--print-reply', '--dest=org.freedesktop.DBus', '/org/freedesktop/DBus',
            'org.freedesktop.DBus.NameHasOwner', 'string:org.fcitx.Fcitx5'), 'Fcitx')
        self.has_input_method = True

    def start_lists(self):
        """(It shows them itself)"""

    def use(self, name):
        """(Korean is there when it is switched on)"""
        for one in (KOREAN, PLAIN) if name == KOREAN else (PLAIN, name):
            for _ in range(50):
                self.tool('fcitx5-remote', '-s', self.NAMES[one])
                if self.tool('fcitx5-remote', '-n') == self.NAMES[one]:
                    break
                time.sleep(0.1)
            else:
                raise Wrong('Fcitx does not use %s' % self.NAMES[one])


def types(name, keys, wanted):
    """The check that this comes of these keys"""
    def check(t):
        for count in range(1, TRIES + 1):
            t.typed(name, keys)
            got = t.becomes(wanted)
            if got == wanted:
                return 'after %d tries' % count if count > 1 else None
        raise Wrong('"%s" comes of %s, not "%s"' % tuple(text.replace('\n', '\\n') for text in (got, keys, wanted)))
    return check


def comes_later(t):
    """An input method that is started after the app. (The other checks are of one that is there.)"""
    t.start_engine()
    note = types(KOREAN, '<Hangul>gksrmf ', '한글 |')(t)
    t.engine.quit()
    return note


def goes_to_and_fro(t):
    """Two windows of the app are clicked in turn"""
    t.start_input_method()
    t.start_engine()
    windows = (t.window(), t.do(SECOND).decode())
    t.has_keyboard(windows[0])
    for n in range(CHANGES):
        t.click(windows[n % 2], 'field one')
        try:
            t.do('say "here"', ANSWERS)
        except Wrong as e:
            raise Wrong('after %d of %d changes: %s' % (n, CHANGES, e))


def is_quit(t):
    """Apps that are quit while a field has the keyboard"""
    t.start_input_method()
    for n in range(QUITS):
        t.start_engine()
        window = t.window()
        t.has_keyboard(window)
        t.click(window, 'field one')
        t.do('say "here"', ANSWERS)
        try:
            code = t.engine.quit()
        except (Wrong, subprocess.TimeoutExpired):
            raise Wrong('it has not ended after %d that have' % n)
        if code != 0:
            raise Wrong('exit code %s after %d that have quit' % (code, n))


def is_listed(t, field, keys):
    """Whether what these keys can be is listed at the cursor of that field, and where it is if not"""
    t.typed(KOREAN, keys)
    # (Where Fcitx shows the syllable itself, it is not in the field)
    left, top = (int(n) for n in t.do('say globalLoc(item 3 to 4 of the formattedRect of char -1 of field "%s")'
                                      % field).decode().split(','))
    for _ in range(30):
        seen = LIST.search(t.tool('xwininfo', '-root', '-tree'))
        if seen is not None and max(abs(int(seen[3]) - left), abs(int(seen[4]) - top)) <= NEAR:
            return True, ''
        time.sleep(0.1)
    return False, 'the cursor is at %d,%d, and %s' % (
        left, top, 'there is no list' if seen is None else 'the list at %s,%s' % seen.group(3, 4))


def lists_at_the_cursor(t):
    """A Korean syllable is taken in Chinese letters: in each field, and when the window has moved"""
    t.start_input_method()
    t.start_lists()
    t.start_engine()
    for place, field, keys in (('100,120', 'Words', 'abc <Hangul>gks<F9>'),
                               ('100,120', 'More', '<field two>ab <Hangul>gks<F9>'),
                               ('400,300', 'Words', 'abc <Hangul>gks<F9>')):
        t.do('set the topLeft of stack "%s" to %s' % (WINDOW, place))
        for _ in range(TRIES):
            is_there, what = is_listed(t, field, keys)
            t.xdotool('key', 'Escape')
            if is_there:
                break
        else:
            raise Wrong(what)


# The input method, the way to it (GTK_IM_MODULE), and what that is called here
WAYS = ((InputMethodTest, 'ibus', 'IBus over the bus'), (InputMethodTest, 'xim', 'IBus over the display'),
        (FcitxTest, 'fcitx', 'Fcitx over the bus'), (FcitxTest, 'xim', 'Fcitx over the display'))


def keeps(name, keys):
    """Whether Fcitx gives what it composes over the display too. It shows that in a window of its
    own then, and forgets it when another place is clicked (in GTK's own fields as well)."""
    return name == PLAIN or not any(is_named and part in CLICKS for is_named, part in parts(keys))


def checks(kind, way, how):
    """What run() wants, for one of them"""
    out = [('a Korean word, with one that is started after the app', comes_later)]
    out += [(what, types(name, keys, wanted)) for what, name, keys, wanted in CASES
            if (kind, way) != (FcitxTest, 'xim') or keeps(name, keys)]
    out += [('the letters to choose from are listed at the cursor', lists_at_the_cursor)]
    if way == 'xim':
        # (where the engine waits for what the input method answers to this)
        out += [('two windows are clicked in turn', goes_to_and_fro), ('the app is quit', is_quit)]
    return [('%s: %s' % (how, what), check) for what, check in out]


def main(argv=None):
    args = arguments(__doc__.split('\n\n')[0]).parse_args(argv)
    missing = [name for name in NEEDED if shutil.which(name) is None]
    if missing:
        log('Not here: %s' % ', '.join(missing))
        return 1
    engine = os.path.abspath(args.engine)

    def results():
        for kind, way, how in WAYS:
            yield from run(kind(engine, way), checks(kind, way, how), args.only)
    return report(results(), args.log)


if __name__ == '__main__':
    sys.exit(main())
