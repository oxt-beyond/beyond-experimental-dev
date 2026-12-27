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

"""Check what a user and a script get of the computer's screens, one or more of them.

  python3 tools/ci/screen_check.py --engine FILE [--platform NAME] [--wm NAME]...
      [--peer FILE] [--log FILE] [--only WORDS]... [--record] [--folder FOLDER]

A script asks where the screens are. Stacks, menus and tooltips open on each of them, at
their edges and between two, and screens are added, taken away and made smaller while a
stack is on them. As in window_check.py, which has the windows of stacks on one screen,
another program does what a user does and says which windows are where, a script
(screen-check.livecodescript) says what it sees, and tools/ci/screen-check has what that
was with an engine as old stacks know it. "--record" writes the file anew, for a change
that is meant, and "--folder" compares with the files of another folder, or writes them
there.

On Linux the screens are those of an X server of its own, which has no real one (Xorg with
its driver "dummy"). "--platform windows" there runs a Windows engine on the same screens
with Wine. Nothing is written down of that, so it takes two runs and a folder to compare
two engines. A computer with Windows has one screen for this, whose size changes. A Mac is
given others beside its own, which nobody can see. Nobody can use either meanwhile. Exit
status 0 when every scenario is as it was, 1 otherwise.
"""

import os
import select
import subprocess
import sys
import tempfile
import time

import window_check
from clipboard_exchange import HERE
from input_check import PLATFORM
from window_check import DIALOG, MAIN, Windows, after, make, opened

SCRIPT = os.path.join(HERE, 'screen-check.livecodescript')
FOLDER = 'screen-check'

# How the screens can stand: the size and the place of each, the main one first
LAYOUTS = {
    'one': [(1280, 1024, 0, 0)],
    'one, smaller': [(1024, 768, 0, 0)],
    'right': [(1280, 1024, 0, 0), (1024, 768, 1280, 0)],
    'right, lower': [(1280, 1024, 0, 0), (1024, 768, 1280, 256)],
    'left': [(1280, 1024, 1024, 0), (1024, 768, 0, 0)],
    'below': [(1280, 1024, 0, 0), (1024, 768, 0, 1024)],
    'above': [(1280, 1024, 0, 768), (1024, 768, 0, 0)],
    'three': [(1280, 1024, 1024, 0), (1024, 768, 0, 0), (800, 600, 2304, 0)],
}
# How high the main one is on a Mac, whose screen can only have some sizes: those of
# GitHub's computers have this one
MAC_HEIGHT = 960
# The window managers of the check. (GNOME's, mutter, puts the screens where it wants them
# whenever something is new about them.)
MANAGERS = ('openbox', 'xfwm4', 'none')
# How thick a panel is
PANEL = 40
BACKDROP = ['do set the backdrop to "blue"', 'wait 100']

XORG = '''Section "ServerFlags"
    Option "AutoAddDevices" "false"
    Option "AutoEnableDevices" "false"
    Option "DontVTSwitch" "true"
EndSection
Section "Device"
    Identifier "device"
    Driver "dummy"
    VideoRam 256000
EndSection
Section "Monitor"
    Identifier "monitor"
    HorizSync 5.0-1000.0
    VertRefresh 5.0-200.0
EndSection
Section "Screen"
    Identifier "screen"
    Device "device"
    Monitor "monitor"
    DefaultDepth 24
    SubSection "Display"
        Depth 24
        Virtual 5120 2880
        Modes "1280x1024" "1024x768" "800x600"
    EndSubSection
EndSection
'''


def start_screens():
    """An X server whose screens can be added, moved and taken away, and its name"""
    server = '/usr/lib/xorg/Xorg'
    folder = tempfile.mkdtemp(prefix='oxt-screens-')
    with open(os.path.join(folder, 'xorg.conf'), 'w', encoding='utf-8') as f:
        f.write(XORG)
    r, w = os.pipe()
    proc = subprocess.Popen(
        [server, '-displayfd', str(w), '-config', os.path.join(folder, 'xorg.conf'), '-noreset', '-novtswitch',
         '-sharevts', '-nolisten', 'tcp', '-logfile', os.path.join(folder, 'log')],
        pass_fds=(w,), stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    os.close(w)
    number = b''
    while not number.endswith(b'\n'):
        ready, _, _ = select.select([r], [], [], 30)
        chunk = os.read(r, 16) if ready else b''
        if not chunk:
            proc.kill()
            raise RuntimeError('Xorg did not start')
        number += chunk
    os.close(r)
    display = ':' + number.decode().strip()
    arrange(display, 'right')
    return proc, display


def arrange(display, layout):
    """The screens of this X server stand like that"""
    env = dict(os.environ, DISPLAY=display)
    words = []
    for n in range(4):
        words += ['--output', 'DUMMY%d' % n]
        if n < len(LAYOUTS[layout]):
            width, height, x, y = LAYOUTS[layout][n]
            mode = '%dx%d' % (width, height)
            if n:
                subprocess.run(['xrandr', '--addmode', 'DUMMY%d' % n, mode], env=env, stderr=subprocess.DEVNULL)
            words += ['--mode', mode, '--pos', '%dx%d' % (x, y)] + ([] if n else ['--primary'])
        else:
            words += ['--off']
    subprocess.run(['xrandr'] + words, env=env, check=True)
    # (this one has the server look which are connected. Wine leaves out one that is not)
    subprocess.run(['xrandr'], env=env, stdout=subprocess.DEVNULL, check=True)


def layout_of(kind, name):
    """The screens of this layout there. (A Mac counts from the top left of the main one. Where
    that is less high, one below it is nearer.)"""
    if kind != 'mac':
        return LAYOUTS[name]
    (width, height, left, top), *others = LAYOUTS[name]
    less = height - min(height, MAC_HEIGHT)
    return [(width, height - less, 0, 0)] + [
        (w, h, x - left, y - top - (less if y == height else 0)) for w, h, x, y in others]


def on_one(kind):
    """What happens on the main screen, while there is no other or while there is one to the
    right: the name and the actions of each scenario"""
    width, height = layout_of(kind, 'one')[0][:2]
    out = [('the screens: ' + name, ['screens ' + name, 'look']) for name in ('one', 'one, smaller')]
    out += [
        ('the main one becomes smaller', ['screens one'] + opened('Main') +
         ['do set the loc of %s to %d,%d' % (MAIN, width - 180, height - 124), 'look', 'screens one, smaller', 'look',
          'screens one', 'look']),
        ('one is full screen, and the screen becomes smaller', ['screens one'] + opened('Main') +
         after(['set the fullscreen of %s to true' % MAIN]) + ['screens one, smaller', 'look'] +
         after(['set the fullscreen of %s to false' % MAIN])),
        ('a user has maximized it, and the screen becomes smaller', ['screens one'] + opened('Main') + [
            'maximize Main', 'wait 300', 'look', 'screens one, smaller', 'wait 300', 'look', 'restore Main', 'wait 300',
            'look']),
        ('the backdrop', opened('Main') + ['look'] + after(['set the backdrop to "blue"', 'set the backdrop to "none"'])),
        ('the backdrop, and the screen becomes larger', ['screens one, smaller'] + opened('Main') + BACKDROP + [
            'look', 'screens one', 'look', 'do screenCheckPicture "1200,300,1220,310"', 'look']),
        ('the backdrop, and the screen becomes smaller', ['screens one'] + opened('Main') + BACKDROP + [
            'look', 'screens one, smaller', 'look', 'do screenCheckPicture "900,300,920,310"', 'look']),
        ('a picture of the main one', opened('Main') + ['look', 'do screenCheckPicture "300,240,320,250"', 'look']),
    ]
    if kind != 'mac':
        out += [('the backdrop beside a panel at the ' + edge, ['screens one', 'panel %s 1' % edge, 'wait 200'] +
                 opened('Main') + BACKDROP + ['look']) for edge in ('left', 'top')]
        out.append(('the backdrop, and a panel comes and goes', ['screens one'] + opened('Main') + BACKDROP + [
            'look', 'panel left 1', 'wait 300', 'look', 'no panel', 'wait 300', 'look']))
    return out + with_a_tooltip() + at_the_corner(kind, 'the main one', width, height) + \
        with_panels(kind, 1, 'left', 'top', 'bottom')


def with_a_tooltip():
    """What becomes of a tooltip when what it tells about goes, under a mouse that stays
    where it is"""
    return [('a tooltip, and ' + what, opened('Main') + [
        'do screenCheckTooltip "200,170,290,195", "What this button is for"', 'over Main 280,180', 'wait 900', 'look',
        'do ' + line, 'wait 200', 'look', 'move 10 700', 'wait 200', 'look']) for what, line in (
            ('its stack closes', 'close ' + MAIN),
            ('its stack is deleted', 'delete ' + MAIN),
            ('its stack is hidden', 'hide ' + MAIN),
            ('its stack goes to another card', 'set the defaultStack to "Main"\ncreate card\nset the defaultStack to '
                                               '"Exchange"'),
            ('its button is deleted', 'delete button "tip" of ' + MAIN))]


def at_the_corner(kind, screen, right, bottom):
    """What opens near the edge: a stack is at this corner of a screen. (On a Mac the menus but
    those of combo boxes are the system's own, and no other script runs while one is open.)"""
    place = 'do set the bottomRight of %s to %d,%d' % (MAIN, right - 10, bottom - 10)
    out = []
    for menu in ('comboBox',) if kind == 'mac' else ('pulldown', 'option', 'comboBox', 'popup'):
        out.append(('a menu at the corner of %s: %s' % (screen, menu), opened('Main') + [
            place, 'do screenCheckMenu "%s", "200,170,290,195", 8' % menu, 'look',
            'open menu Main 280,180', 'look', 'no menu', 'look']))
    out.append(('a tooltip at the corner of ' + screen, opened('Main') + [
        place, 'do screenCheckTooltip "200,170,290,195", "What this button is for"', 'look',
        'over Main 280,180', 'wait 900', 'look', 'move 10 700', 'wait 200', 'look']))
    # (on Windows a click on the desktop does not close it: the program does not hear of that)
    out.append(('a stack that pops up at the corner of ' + screen, opened('Main') + make('Dialog') + [
        place, 'later dispatch "windowCheckPopup" to card 1 of %s with "Dialog", "280,180"' % MAIN, 'look',
        'click Main 20,20', 'look']))
    return out


def with_panels(kind, number, *edges):
    """A panel of the desktop keeps an edge of that screen for itself. (Not one that another
    screen is at: what a window manager does about that is up to it. On Windows and macOS
    the desktop has its own there all the time.)"""
    if not kind.startswith('linux'):
        return []
    return [('a panel at the %s of screen %d' % (edge, number), ['panel %s %d' % (edge, number), 'wait 200', 'look'] +
             opened('Main') + ['look', 'maximize Main', 'wait 300', 'look']) for edge in edges]


def on_more(kind):
    """What happens with more than one screen, and on the second"""
    height = layout_of(kind, 'one')[0][1]
    out = [('the screens: ' + name, ['screens ' + name, 'look']) for name in LAYOUTS if len(LAYOUTS[name]) > 1]
    out += [
        ('a stack opens on the second', make('Main') + ['do set the rect of %s to 1500,200,1800,400' % MAIN] +
         after(['go ' + MAIN])),
        ('a stack opens between the two', make('Main') + ['do set the rect of %s to 1200,200,1500,400' % MAIN] +
         after(['go ' + MAIN])),
        ('a stack opens where a screen was', ['screens one'] + make('Main') +
         ['do set the rect of %s to 1500,200,1800,400' % MAIN] + after(['go ' + MAIN])),
        ('a stack goes to the middle of the main one, which is at the right', ['screens left'] + opened('Main') +
         after(['set the loc of %s to the screenLoc' % MAIN])),
        # (No script has placed these, so the engine puts them on a screen)
        ('a stack from disk opens between the two', make('Main') + ['do screenCheckSaved "Main", "1200,200,1500,400"'] +
         after(['go ' + MAIN])),
        ('a modal stack from disk opens between the two', make('Dialog') + [
            'do screenCheckSaved "Dialog", "1200,200,1440,320"', 'later modal ' + DIALOG, 'look'] +
         after(['close ' + DIALOG])),
        ('a modal stack from disk opens mostly on the second', make('Dialog') + [
            'do screenCheckSaved "Dialog", "1240,700,1480,820"', 'later modal ' + DIALOG, 'look'] +
         after(['close ' + DIALOG])),
        ('one is added', ['screens one'] + opened('Main') + ['look', 'screens right', 'look'] +
         after(['set the loc of %s to 1700,300' % MAIN])),
        ('one is taken away', opened('Main') + ['do set the loc of %s to 1700,300' % MAIN, 'look', 'screens one', 'look']),
        ('full screen on the second', opened('Main') + ['do set the loc of %s to 1700,300' % MAIN, 'look'] +
         after(['set the fullscreen of %s to true' % MAIN, 'set the fullscreen of %s to false' % MAIN])),
        ('one is full screen on the second, which is taken away', opened('Main') +
         ['do set the loc of %s to 1700,300' % MAIN] + after(['set the fullscreen of %s to true' % MAIN]) +
         ['screens one', 'look'] + after(['set the fullscreen of %s to false' % MAIN])),
        ('a user maximizes it on the second', opened('Main') + ['do set the loc of %s to 1700,300' % MAIN, 'look',
                                                                'maximize Main', 'wait 300', 'look', 'restore Main',
                                                                'wait 300', 'look']),
        ('the mouse on the second', ['do set the screenMouseLoc to "1500,300"', 'wait 100', 'say the screenMouseLoc',
                                     'move 1600 310', 'wait 100', 'say the screenMouseLoc', 'look']),
        ('a picture of the second', opened('Main') + [
            'do set the loc of %s to 1700,300' % MAIN, 'look', 'do screenCheckPicture "1690,290,1710,300"',
            'do screenCheckPicture "0,0,2304,%d"' % height, 'look']),
        # (on Linux it covers all of them)
        ('the backdrop, and one is added', ['screens one'] + opened('Main') + BACKDROP + ['look', 'screens right', 'look'] +
         (['do screenCheckPicture "1500,300,1520,310"', 'look'] if kind.startswith('linux') else [])),
        ('the backdrop, and one is taken away', opened('Main') + BACKDROP + ['look', 'screens one', 'look']),
    ]
    for how in ('exactFit', 'letterbox', 'noBorder', 'noScale', 'showAll'):
        out.append(('full screen on the second, ' + how, opened('Main') + [
            'do set the loc of %s to 1700,300' % MAIN, 'do set the fullscreenMode of %s to "%s"' % (MAIN, how)] +
                    after(['set the fullscreen of %s to true' % MAIN, 'set the fullscreen of %s to false' % MAIN])))
    return out + at_the_corner(kind, 'the second', 2304, 768) + with_panels(kind, 2, 'right', 'top', 'bottom')


def scenarios(kind):
    """What happens with the screens, and on them: its name and the actions"""
    return on_one(kind) + ([] if has_one(kind) else on_more(kind))


def has_one(kind):
    """Whether there is but one screen, a real one"""
    return kind == PLATFORM == 'windows'


class Screens(Windows):
    """The engine with its stacks on these screens, and the other program that handles its
    windows"""
    BEFORE = {}

    def __init__(self, test, platform, words):
        self.layout = None
        self.has_panel = self.has_begun = False
        if platform == 'linux':
            # (the engine before this one may have ended with others)
            arrange(test.env['DISPLAY'], 'right')
        super().__init__(test, platform, words)
        self.do('start using stack "%s"\nscreenCheckStart' % test.named(SCRIPT).replace('\\', '/'))
        self.has_begun = True

    def clear(self):
        if self.has_panel:
            self.tell(['no panel'])
            self.has_panel = False
        self.stand('one' if has_one(self.platform) else 'right')
        super().clear()
        if self.has_begun:
            self.do('screenCheckEnd')

    def stand(self, layout):
        """The screens are these now"""
        if layout == self.layout:
            return
        self.layout = layout
        if has_one(self.platform):
            self.tell(['screen %d %d' % LAYOUTS[layout][0][:2]])
        elif self.platform == 'mac':
            self.tell(['screens ' + ' '.join('%d,%d,%d,%d' % screen for screen in layout_of('mac', layout))])
        else:
            arrange(self.test.env['DISPLAY'], layout)
        time.sleep(0.3)
        if self.platform == 'windows' and not has_one(self.platform):
            self.tell(['screens'])

    def look(self):
        out = super().look()
        self.do('screenCheckLook')
        return out + self.got()

    def act(self, action):
        word, _, rest = action.partition(' ')
        if word == 'screens':
            self.stand(rest)
        else:
            super().act(action)

    def lines_of(self, action):
        word, _, rest = action.partition(' ')
        if word == 'panel':
            edge, number = rest.split(' ')
            width, height, x, y = LAYOUTS[self.layout][int(number) - 1]
            if edge == 'right':
                x += width - PANEL
            if edge == 'bottom':
                y += height - PANEL
            if edge in ('left', 'right'):
                width = PANEL
            else:
                height = PANEL
            self.has_panel = True
            return ['panel %s %d %d %d %d' % (edge, x, y, width, height)]
        if action.startswith(('open menu ', 'over ')):
            name, at = rest.split(' ')[-2:]
            x, y = (a + int(b) for a, b in zip(self.named(name)['at'], at.split(',')))
            return ['move %d %d' % (x, y)] + (['press 1', 'wait 200'] if word == 'open' else ['move %d %d' % (x + 1, y)])
        if action == 'no panel':
            self.has_panel = False
        if action == 'no menu':
            return ['move 10 700', 'release 1', 'wait 100', 'press 1', 'release 1', 'wait 200']
        return super().lines_of(action)


def main(argv=None):
    return window_check.main(argv, __doc__, windows=Screens, what=scenarios, folder=FOLDER, server=start_screens,
                             managers=MANAGERS)


if __name__ == '__main__':
    sys.exit(main())
