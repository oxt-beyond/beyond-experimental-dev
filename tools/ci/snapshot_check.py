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

"""Check the pictures that scripts take of the screen, and those that a user chooses.

  python3 tools/ci/snapshot_check.py --engine FILE [--platform NAME] [--peer FILE]
      [--log FILE] [--only WORDS]... [--record] [--folder FOLDER]

"import snapshot" and "export snapshot" take an area of the screen, a window or a part of
it, or what the user draws a rectangle around. The stacks here are painted so that every
place in them can be told from the pixels around it, so a script (snapshot-check.
livecodescript) can say which part of which stack a picture shows, and how many of its
pixels are not that. As in window_check.py another program does what the user does, and
tools/ci/snapshot-check has what came with an engine as old stacks know it. "--record"
writes the file anew, for a change that is meant, and "--folder" compares with the files
of another folder, or writes them there.

On Linux the engine has a screen of its own: Xvfb, and then the X server of a Wayland
session, which has no picture of its screen. There the desktop has it, which asks the user:
desktop_stand_in.py does that here. A Mac asks its user, too: there the engine is started
once more as if they had not allowed it to see what others show ("mac-not-allowed", and
"mac-27-not-allowed" since macOS 27, where windows look different). "--platform windows" on
Linux runs a Windows engine with Wine. On Windows and macOS it moves the mouse, so nobody
can use the computer meanwhile. Exit status 0 when every scenario is as it was, 1 otherwise.
"""

import os
import platform as computer
import subprocess
import sys
import threading
import time

import window_check
from clipboard_exchange import HERE, Other, Wrong
from window_check import MAIN, NOWHERE, OTHER, Windows, opened

SCRIPT = os.path.join(HERE, 'snapshot-check.livecodescript')
DESKTOP = os.path.join(HERE, 'desktop_stand_in.py')
FOLDER = 'snapshot-check'

# What the scenarios are about: the window of a stack
WINDOW = 'window (the windowId of %s)'


def painted(*names, times=1):
    """These stacks, opened one after the other, each with the places in it to be seen"""
    return opened(*names) + ['do snapshotCheckPaint "%s", %d' % (name, times) for name in names]


def take(what):
    return ['do snapshotCheckTake "%s"' % what.replace('"', '" & quote & "'), 'look']


def chosen(actions, what='', how='Take', times=1, before=()):
    """What the user does before the engine waits for it to choose an area, and while it does.
    (What is there afterwards shows whether anything has been left on the screen.)"""
    size = ' at size %d,%d' % (300 // times, 200 // times) if times > 1 else ''
    return (painted('Main', times=times) + list(before) + ['later snapshotCheck%s "%s"' % (how, what)] + actions +
            ['wait 300', 'look', 'mouse away'] + take('from rect 200,150,500,350' + size))


def scenarios(kind):
    """What pictures are taken: the name and the actions"""
    if kind.endswith('-not-allowed'):
        return of_a_mac(False)
    main, other = WINDOW % MAIN, WINDOW % OTHER
    out = [
        # Of the screen
        ('an area of the screen', painted('Main') + take('from rect 220,170,320,250')),
        ('an area that goes beyond the window', painted('Main') + take('from rect 150,100,260,220')),
        ('an area of two windows', painted('Main', 'Other') + take('from rect 300,200,450,300')),
        ('an area that goes beyond the screen', painted('Main') + ['do set the topLeft of %s to 0,0' % MAIN, 'wait 200'] +
         take('from rect -50,-40,260,120')),
        ('an area outside the screen', painted('Main') + take('from rect -300,-200,-100,-100')),
        ('an area without a size', painted('Main') + take('from rect 300,200,300,200')),
        ('an area without a size, and the mouse', painted('Main') + [
            'move 50 60', 'do snapshotCheckTake "from rect 300,200,300,200"', 'say the screenMouseLoc', 'look']),
        # Of a window
        ('a window', painted('Main') + take('from ' + main)),
        ('a window that another one covers', painted('Main', 'Other') + take('from ' + main)),
        ('a window in front of another', painted('Main', 'Other') + take('from ' + other)),
        ('an area of a window', painted('Main') + take('from rect 20,20,120,100 of ' + main)),
        ('an area of a window that goes beyond it', painted('Main') + take('from rect -20,-10,120,100 of ' + main)),
        ('an area without a size of a window', painted('Main') + take('from rect 10,10,10,10 of ' + main)),
        ('a window that is not there', painted('Main') + take('from window 123456')),
        ('an area of a window that is not there', painted('Main') + take('from rect 20,20,120,100 of window 123456')),
        ('a window that is minimized', painted('Main') + ['do set the iconic of %s to true' % MAIN, 'wait 300'] +
         take('from ' + main)),
        ('a window that is hidden', painted('Main') + ['do hide ' + MAIN, 'wait 200'] + take('from ' + main)),
        # What is there at that moment
        ('what has just been changed', painted('Main') + [
            'do set the left of image "paint" of %s to 30\nsnapshotCheckTake "from rect 220,170,320,250"' % MAIN, 'look']),
        ('what has been changed while the screen is locked', painted('Main') + [
            'do lock screen\nset the left of image "paint" of %s to 30\n'
            'snapshotCheckTake "from rect 220,170,320,250"\nunlock screen' % MAIN, 'look']),
        # At another size, or as the data of a file
        ('a picture of half the size', painted('Main', times=2) + take('from rect 220,170,320,250 at size 50,40')),
        ('a picture of a window at its size', painted('Main') + take('from %s at size 300,200' % main)),
        ('data of an area of the screen', painted('Main') + [
            'do snapshotCheckExport "from rect 220,170,320,250"', 'look']),
        ('data of an area of a window', painted('Main') + [
            'do snapshotCheckExport "from rect 20,20,120,100 of window (the windowId of stack " & quote & "Main" & quote & ")"',
            'look']),
        # That a user chooses
        ('a user draws an area', chosen(['draw 220,170 320,250'])),
        ('a user draws an area from its other end', chosen(['draw 320,250 220,170'])),
        ('a user draws an area that goes beyond the window', chosen(['draw 150,100 260,220'])),
        ('a user draws an area of a few pixels', chosen(['draw 220,170 223,172'])),
        ('a user draws a line', chosen(['draw 220,170 320,170'])),
        ('a user clicks', chosen(['draw 260,200 260,200'])),
        ('a user clicks beside the window', chosen(['draw 100,600 100,600'])),
        ('a user draws an area with the other button', chosen([
            'move 220 170', 'press 3', 'move 270 210', 'move 320 250', 'release 3', 'wait 300', 'draw 240,190 340,270'])),
        ('a user has a button down before', chosen([
            'wait 300', 'move 300 240', 'release 1', 'wait 300', 'draw 240,190 340,270', 'give up'],
            before=['move 250 200', 'press 1'])),
        ('a button that goes down lets the user draw an area', painted('Main') + [
            'do set the script of image "paint" of %s to "on mouseDown" & return & "snapshotCheckTake empty" & return & '
            '"end mouseDown"' % MAIN,
            'move 250 200', 'press 1', 'wait 300', 'move 300 240', 'release 1', 'wait 300', 'draw 240,190 340,270',
            'wait 300', 'look', 'mouse away'] + take('from rect 200,150,500,350')),
        ('a user presses the other button while an area is drawn', chosen([
            'move 220 170', 'press 1', 'move 270 210', 'press 3', 'move 320 250', 'release 3', 'wait 300', 'release 1',
            'wait 300', 'draw 240,190 340,270'])),
        ('a user draws an area, at another size', chosen(['draw 220,170 319,249'], 'at size 50,40', times=2)),
        ('a user draws an area for the data of a file', chosen(['draw 220,170 320,250'], how='Export')),
        ('a user presses Escape', chosen(['key escape', 'wait 300', 'draw 240,190 340,270'])),
        ('a user presses Escape while an area is drawn', chosen([
            'move 220 170', 'press 1', 'move 270 210', 'move 320 250', 'key escape', 'wait 300', 'release 1', 'wait 700',
            'draw 240,190 340,270'])),
        ('a user presses other keys', chosen(['key a', 'key return', 'wait 300', 'draw 240,190 340,270'])),
    ]
    if kind != 'linux-none':
        # (what a taskbar does goes through a window manager)
        out.append(('a stack is to be closed while a user draws', painted('Main', 'Other') + [
            'later snapshotCheckTake ""', 'close Other', 'wait 300', 'draw 220,170 320,250', 'wait 300', 'look']))
    if kind == 'linux-wayland':
        out += of_the_desktop()
    if kind.startswith('mac'):
        out += of_a_mac(True)
    return out


def of_the_desktop():
    """What a script gets in a Wayland session of what is not a window of its program: the
    desktop has the picture, and asks the user. (Its picture has nothing of the windows in it.)
    "desktop WHAT" is what it does from then on, as desktop_stand_in.py says, and "desktop is
    asked" waits until it is."""
    main, other = WINDOW % MAIN, WINDOW % OTHER
    beyond = 'from rect 150,100,260,220'
    asked = ['desktop waits', 'later snapshotCheckTake "%s"' % beyond, 'desktop is asked']
    return [
        ('the user lets a script see the screen', painted('Main') + ['desktop allows'] + take(beyond)),
        ('the user lets a script see all of the screen', painted('Main') + ['desktop allows'] +
         take('from rect 0,0,1280,1024')),
        ('the desktop has twice as many pixels', painted('Main') + ['desktop allows 2'] + take(beyond)),
        ('data of an area of the screen that the user lets a script see', painted('Main') + [
            'desktop allows', 'do snapshotCheckExport "%s"' % beyond, 'look']),
        ('the user does not let a script see the screen', painted('Main') + ['desktop refuses'] + take(beyond)),
        ('data of an area that the user does not let a script see', painted('Main') + [
            'desktop refuses', 'do snapshotCheckExport "%s"' % beyond, 'look']),
        ('the desktop has lost the picture', painted('Main') + ['desktop fails'] + take(beyond)),
        ('a script sees its own windows without a question', painted('Main', 'Other') + ['desktop refuses'] +
         take('from rect 220,170,320,250') + take('from rect 400,270,480,340') + take('from ' + main) +
         take('from ' + other) + take('from rect -20,-10,120,100 of ' + main)),
        ('a script sees the title bar of its window without a question', painted('Main') + ['desktop refuses'] +
         take('from rect (the effective rect of %s)' % MAIN)),
        ('what a script hears is about the last picture', painted('Main') + [
            'desktop refuses', 'do snapshotCheckResults "%s" & return & "%s" & return & "%s"' % (
                'from rect 220,170,320,250', beyond, 'from rect 220,170,320,250'), 'look']),
        ('a window of another program is in front', painted('Main') + [
            'panel none 200 150 100 200', 'wait 200', 'desktop refuses'] + take('from rect 200,150,500,350') +
         take('from rect 320,170,420,250') + take('from ' + main) + ['no panel']),
        ('its own window is minimized there', painted('Main') + ['do set the iconic of %s to true' % MAIN, 'wait 300',
                                                                 'desktop allows'] + take('from rect 220,170,320,250')),
        ('the color under the mouse', painted('Main') + [
            'desktop allows', 'move 100 600', 'wait 100', 'say the mouseColor', 'move 250 200', 'wait 100',
            'say item 3 of the mouseColor', 'look']),
        ('the user presses Escape at the question', painted('Main') + asked + ['key escape', 'wait 300', 'look']),
        ('the user clicks beside the question', painted('Main') + asked + [
            'click Main 50,50', 'key escape', 'wait 300', 'look']),
        ('the desktop ends while the user is asked', painted('Main') + asked + ['desktop ends', 'wait 300', 'look']),
        ('a user draws an area of the desktop', painted('Main') + [
            'desktop allows', 'later snapshotCheckTake ""', 'desktop draws 100,60 700,480', 'wait 300', 'look']),
        ('a user clicks on the title bar', painted('Main') + [
            'desktop refuses', 'later snapshotCheckTake ""', 'desktop draws 300,130 300,130', 'wait 300', 'look']),
        ('a user clicks on the desktop', painted('Main') + [
            'desktop allows', 'later snapshotCheckTake ""', 'desktop draws 100,600 100,600', 'wait 300', 'look']),
    ]


def of_a_mac(allowed):
    """What a script gets on a Mac of what is not a window of its program, when the user lets
    the program record the screen, and when they don't. ("desktop is shown": another program
    has a picture of one behind all windows. "is macOS asking": whether it asks the user.)"""
    main, other = WINDOW % MAIN, WINDOW % OTHER
    beyond = 'from rect 150,100,260,220'
    shown = ['desktop is shown']
    out = []
    if not allowed:
        # (first of all, as it asks once)
        out += [
            ('a script sees its own windows without a question', painted('Main', 'Other') +
             take('from rect 220,170,320,250') + take('from rect 400,270,480,340') + take('from ' + main) +
             take('from ' + other) + take('from rect -20,-10,120,100 of ' + main) + ['is macOS asking', 'look']),
            ('a script sees the title bar of its window without a question', painted('Main') +
             take('from rect (the effective rect of %s)' % MAIN) + ['is macOS asking', 'look']),
            ('the color under the mouse in its own window', painted('Main') + [
                'move 250 200', 'wait 100', 'say item 3 of the mouseColor', 'is macOS asking', 'look']),
            ('macOS asks the user', painted('Main') + take(beyond) + ['is macOS asking', 'look']),
            ('an area outside the screen', painted('Main') + take('from rect -300,-200,-100,-100')),
            ('what a script hears is about the last picture', painted('Main') + [
                'do snapshotCheckResults "%s" & return & "%s" & return & "%s"' % (
                    'from rect 220,170,320,250', beyond, 'from rect 220,170,320,250'), 'look']),
        ]
    return out + [
        ('the rest of the screen', painted('Main') + shown + take(beyond)),
        ('data of the rest of the screen', painted('Main') + shown + ['do snapshotCheckExport "%s"' % beyond, 'look']),
        ('a window of another program is in front', painted('Main') + ['panel none 200 150 100 200', 'wait 300'] +
         take('from rect 200,150,500,350') + take('from rect 320,170,420,250') + take('from ' + main) + ['no panel']),
        ('a stack that can be seen through', painted('Main') + shown + [
            'do set the blendLevel of %s to 1' % MAIN, 'wait 200'] + take('from rect 220,170,320,250')),
        ('the color under the mouse', painted('Main') + shown + [
            'move 100 600', 'wait 100', 'say item 3 of the mouseColor', 'move 250 200', 'wait 100',
            'say item 3 of the mouseColor', 'look']),
        ('a user draws an area of the desktop', painted('Main') + shown + [
            'later snapshotCheckTake ""', 'draw 100,60 700,480', 'wait 300', 'look']),
    ]


class Pictures(Windows):
    """The engine with its painted stacks, and the other program that has the mouse"""
    # How many seconds a user waits before they give up
    PATIENCE = 3
    # What the desktop does (from the first scenario on in which it does something)
    desktop = None
    # Whether another program shows one, on a Mac
    has_desktop = False

    def __init__(self, test, platform, words):
        super().__init__(test, platform, words)
        self.do('start using stack "%s"\nsnapshotCheckStart' % test.named(SCRIPT).replace('\\', '/'))

    def close(self):
        if self.desktop is not None:
            self.desktop.end()
        super().close()

    def clear(self):
        super().clear()
        if self.desktop is not None:
            self.desktop.tell(['ends', 'left'])
            self.desktop.heard()
        if self.has_desktop:
            self.has_desktop = False
            self.tell(['no desktop'])

    def look(self):
        """What came (the windows are the matter of window_check.py)"""
        self.do('windowCheckSettle')
        out = self.got()
        if self.desktop is not None:
            self.desktop.tell(['left'])
            for line in self.desktop.heard():
                word, _, rest = line.partition(' ')
                if word == 'ASKED':
                    stack = self.do('say snapshotCheckStackOf("%s")' % rest)
                    out.append('the desktop has asked the user, in front of ' + stack.strip())
                else:
                    out.append({'CLOSED': 'the question has been taken back',
                                'LEFT': 'the picture of the desktop is still there'}[word])
        return out

    def picture_of_desktop(self, times=1):
        """The file with what the desktop shows"""
        picture = self.test.path('desktop%s.png' % times)
        if not os.path.exists(picture):
            self.do('snapshotCheckDesktop "%s", %s' % (picture, times))
        return picture

    def at_desktop(self, does):
        """What the desktop of a Wayland session does, and a user with its mouse"""
        if does == 'is shown':
            self.has_desktop = True
            self.tell(['desktop ' + self.picture_of_desktop(), 'wait 300'])
            return
        if self.desktop is None:
            self.desktop = Desktop(self.test)
        word, _, rest = does.partition(' ')
        if does == 'is asked':
            self.desktop.wait_until_asked()
        elif word == 'draws':
            self.desktop.tell(self.lines_of('draw ' + rest))
        elif word == 'allows':
            self.desktop.tell(['allows ' + self.picture_of_desktop(rest or 1)])
        else:
            self.desktop.tell([does])

    def later(self, line):
        """On a Mac, the user begins once the engine waits for them, which they see: it has a
        window over the whole screen then. (The first one took more than the moment that a
        script gets, on a Mac that had much to do. The engine missed the button that went down,
        and waited for it until the check's time was over)"""
        if self.platform != 'mac':
            super().later(line)
            return
        before = len(self.windows())
        super().later(line)
        for _ in range(100):
            if len(self.windows()) > before:
                return
            time.sleep(0.1)
        raise Wrong('the engine does not wait for the user to choose an area')

    def is_macos_asking(self):
        """Whether macOS asks the user what the program may see. They say nothing to that: its
        question goes away"""
        asked = False
        end = time.time() + 2
        while not asked and time.time() < end:
            time.sleep(0.1)
            asked = subprocess.run(['killall', 'universalAccessAuthWarn'], stdout=subprocess.DEVNULL,
                                   stderr=subprocess.DEVNULL, check=False).returncode == 0
        self.do('windowCheckSay "macOS %s"' % ('asks the user' if asked else 'does not ask'))

    def act(self, action):
        if action.startswith('desktop '):
            self.at_desktop(action.partition(' ')[2])
            return
        if action == 'is macOS asking':
            self.is_macos_asking()
            return
        if action == 'mouse away':
            # (A Mac without a screen of its own can have the pointer in the picture. Elsewhere it
            # never is, and where there is no window manager the keyboard would go with it)
            if self.platform == 'mac':
                super().act('move ' + NOWHERE.replace(',', ' '))
                super().act('wait 300')
            return
        if action != 'give up':
            super().act(action)
            return
        # (an engine that has missed what the user did waits for more until they press Escape)
        pressed = []
        timer = threading.Timer(self.PATIENCE, lambda: pressed.append(self.tell(self.lines_of('key escape'))))
        timer.start()
        try:
            self.do('get empty')
        finally:
            timer.cancel()
            timer.join()
        if pressed:
            self.do('windowCheckSay "the user had to press Escape"')

    def lines_of(self, action):
        word, _, rest = action.partition(' ')
        if word != 'draw':
            return super().lines_of(action)
        (x, y), (to_x, to_y) = ([int(n) for n in place.split(',')] for place in rest.split(' '))
        places = [(x + (to_x - x) * n // 4, y + (to_y - y) * n // 4) for n in range(5)]
        if places[0] == places[-1]:
            places = places[:1]
        return (['move %d %d' % places[0], 'press 1'] + ['move %d %d' % place for place in places[1:]] +
                ['wait 100', 'release 1'])


class Desktop(Other):
    """What a Wayland session's desktop does for the programs in it"""
    def __init__(self, test):
        folder = test.path('desktop')
        os.makedirs(folder, exist_ok=True)
        super().__init__(test, [folder], [sys.executable, DESKTOP])
        self.done = 0
        self.known = 0

    def tell(self, lines):
        """It does these, and writes what programs have done meanwhile"""
        self.proc.stdin.write(('\n'.join(lines) + '\nend\n').encode())
        self.proc.stdin.flush()
        self.done += 1
        end = time.time() + 30
        while self.lines().count('DONE') < self.done:
            if time.time() > end or self.proc.poll() is not None:
                raise Wrong('the desktop does not do %s: %s' % (lines, '; '.join(self.lines())))
            time.sleep(0.02)

    def news(self):
        """What programs have done since heard()"""
        return [line for line in self.lines() if line != 'DONE'][self.known:]

    def heard(self):
        news = self.news()
        self.known += len(news)
        return news

    def wait_until_asked(self):
        end = time.time() + 20
        while not any(line.startswith('ASKED ') for line in self.news()):
            if time.time() > end:
                raise Wrong('nothing has asked the desktop')
            time.sleep(0.02)


def kinds_of(platform):
    if platform != 'mac':
        return [platform]
    version = computer.mac_ver()[0].partition('.')[0]
    mac = 'mac-27' if version.isdigit() and int(version) >= 27 else 'mac'
    return [mac, mac + '-not-allowed']


def main(argv=None):
    return window_check.main(argv, __doc__, windows=Pictures, what=scenarios, folder=FOLDER,
                             managers=('none', 'openbox', 'wayland'), kinds_of=kinds_of)


if __name__ == '__main__':
    sys.exit(main())
