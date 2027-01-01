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

An input method is a program of the desktop (here IBus) that makes the letters of several keys. It
gives them to the engine when it has them, which may be in the middle of a script. GTK has two ways
to it, and each is checked: the bus of the session (GTK_IM_MODULE=ibus), as the desktops of today
set it, and the display (GTK_IM_MODULE=xim), which is older. The keys of the two fields have a
handler that is not done when the next key comes, as those of many stacks have.

Up to 0.2.10 letters changed places then: what the input method gave while a handler ran was in
front of what the handler was for, so "한글" became "ㄱ한ㄹㅡ". Over the bus plain letters too are given
back by it, and a click in another field that came right after them was there before them, so they
went into that one. Over the display nothing could be typed in a window that had been made anew, nor
with an input method that was started after the app, and the engine stood still for good now and then.

Needs Xvfb, openbox, xdotool, dbus-daemon, and ibus with its part for the engine's GTK (ibus-gtk or
ibus-gtk3), ibus-hangul, ibus-m17n and m17n-db. Exit status 0 when every check passed, 1 otherwise.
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

NEEDED = ('Xvfb', 'openbox', 'xdotool', 'dbus-daemon', 'ibus-daemon', 'ibus')
WAYS = (('ibus', 'over the bus'), ('xim', 'over the display'))
# What IBus calls them
PLAIN, KOREAN, HINDI, ETHIOPIC = 'xkb:us::eng', 'hangul', 'm17n:hi:itrans', 'm17n:am:sera'
# How long there is from one key to the next, and how much longer the handler of a key takes, in milliseconds
DELAY, LONGER = 50, 20
# How often something is typed before what comes of it counts: a busy computer can be late once
TRIES = 3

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
    ('letters with none, and Tab goes to a button', PLAIN, 'abc<Tab><Tab>def', 'abc|def'),
    ('a Korean word', KOREAN, '<Hangul>gksrmf ', '한글 |'),
    ('a Korean word with Return in it', KOREAN, '<Hangul>gks<Return>rmf ', '한\n글 |'),
    ('a Korean word of which a part is deleted', KOREAN, '<Hangul>gksrm<BackSpace>f ', '한ㄱㄹ |'),
    ('a Korean word, and the cursor is moved', KOREAN, '<Hangul>gks<Left>rmf ', '글 한|'),
    ('a Korean word, and another field is clicked', KOREAN, '<Hangul>gks<field two>rmf ', '한|글 '),
    ('a Korean word, and Tab goes to another field', KOREAN, '<Hangul>gks<Tab>rmf ', '한|글 '),
    ('a Korean word in a window that is made anew', KOREAN, '<made anew><Hangul>gksrmf ', '한글 |'),
    ('a Korean word in one that was closed', KOREAN, '<closed and opened><Hangul>gksrmf ', '한글 |'),
    ('a Hindi word', HINDI, 'namaste ', 'नमस्ते |'),
    ('a Hindi word with Return in it', HINDI, 'nam<Return>aste ', 'नम\nअस्ते |'),
    ('a Hindi word of which a part is deleted', HINDI, 'nam<BackSpace>aste ', 'नअस्ते |'),
    ('a Hindi word, and another field is clicked', HINDI, 'nam<field two>aste ', 'नम्|अस्ते '),
    ('Ethiopic words', ETHIOPIC, 'selam ' * 4, 'ሰላም ' * 4 + '|'),
)
# (Over the display a click can still be there before the letters that were typed right before it)
CASES_OF = {
    'ibus': (
        ('letters with none, and another field is clicked', PLAIN, 'abcdef<field two>ghi', 'abcdef|ghi'),
        ('a Korean word, and the text before it is clicked', KOREAN, '<Hangul>gksrm<start of field one>f ', 'ㄹ 한그|'),
    ),
}


def parts(keys):
    """What is typed, in turns: (True, what is in < >) and (False, letters)"""
    return [(part[0] == '<', part.strip('<>')) for part in re.findall('<[^>]+>|[^<]+', keys)]


class InputMethodTest(Test):
    """An engine on a screen of its own that is told to use one of the two ways"""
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
                        DBUS_SESSION_BUS_ADDRESS='unix:path=' + bus, GTK_IM_MODULE=self.way, XMODIFIERS='@im=ibus')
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
                self.xdotool('key', '--delay', DELAY, part)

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


def checks(way, how):
    """What run() wants, for one way"""
    out = [('a Korean word, with one that is started after the app', comes_later)]
    out += [(what, types(name, keys, wanted)) for what, name, keys, wanted in CASES + CASES_OF.get(way, ())]
    return [('%s: %s' % (how, what), check) for what, check in out]


def main(argv=None):
    args = arguments(__doc__.split('\n\n')[0]).parse_args(argv)
    missing = [name for name in NEEDED if shutil.which(name) is None]
    if missing:
        log('Not here: %s' % ', '.join(missing))
        return 1
    engine = os.path.abspath(args.engine)

    def results():
        for way, how in WAYS:
            yield from run(InputMethodTest(engine, way), checks(way, how), args.only)
    return report(results(), args.log)


if __name__ == '__main__':
    sys.exit(main())
