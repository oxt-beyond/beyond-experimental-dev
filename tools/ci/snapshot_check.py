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
session, which has no picture of its screen. "--platform windows" there runs a Windows
engine with Wine. On Windows and macOS it moves the mouse, so nobody can use the
computer meanwhile. Exit status 0 when every scenario is as it was, 1 otherwise.
"""

import os
import sys
import threading

import window_check
from clipboard_exchange import HERE
from window_check import MAIN, OTHER, Windows, opened

SCRIPT = os.path.join(HERE, 'snapshot-check.livecodescript')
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
            ['wait 300', 'look'] + take('from rect 200,150,500,350' + size))


def scenarios(kind):
    """What pictures are taken: the name and the actions"""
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
            'wait 300', 'look'] + take('from rect 200,150,500,350')),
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
    return out


class Pictures(Windows):
    """The engine with its painted stacks, and the other program that has the mouse"""
    # How many seconds a user waits before they give up
    PATIENCE = 3

    def __init__(self, test, platform, words):
        super().__init__(test, platform, words)
        self.do('start using stack "%s"\nsnapshotCheckStart' % test.named(SCRIPT).replace('\\', '/'))

    def look(self):
        """What came (the windows are the matter of window_check.py)"""
        self.do('windowCheckSettle')
        return self.got()

    def act(self, action):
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


def main(argv=None):
    return window_check.main(argv, __doc__, windows=Pictures, what=scenarios, folder=FOLDER,
                             managers=('none', 'openbox', 'wayland'))


if __name__ == '__main__':
    sys.exit(main())
