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

"""Check what a user and a script get for the windows of stacks.

  python3 tools/ci/window_check.py --engine FILE [--platform NAME] [--wm NAME]...
      [--peer FILE] [--log FILE] [--only WORDS]... [--record]

Stacks are opened, moved, sized, hidden and closed, by a script and by another program,
which does what a user does with a mouse and what a taskbar does: x11_peer.py on Linux,
windows_peer.cpp on Windows and mac_peer.mm on macOS. After each step that program says
which windows are on the screen, and a script (window-check.livecodescript) what it sees
of its stacks and which messages have come. tools/ci/window-check has what that was for
each of SCENARIOS with an engine as old stacks know it, one file for each platform and on
Linux for each window manager: a line that is different, missing or new is something that
a user or a script gets differently. "--record" writes the file anew, for a change that
is meant.

It moves the mouse, so nobody can use the computer meanwhile. On Linux it has a screen of
its own (Xvfb, and "wayland" is a session as GNOME has it now, where Xwayland is the X
server), and "--platform windows" there runs a Windows engine with Wine. Exit status 0
when every scenario is as it was, 1 otherwise.
"""

import contextlib
import difflib
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import threading
import time

import input_check
from clipboard_exchange import HERE, Wrong, arguments, report, run
from input_check import PLATFORM, Input, difference, events, together

SCRIPT = os.path.join(HERE, 'window-check.livecodescript')
FOLDER = 'window-check'
# How many engines are at it at the same time on Linux, each on a screen of its own
PARTS = 6
# How often each scenario is done for what is written down: a window manager is a program
# of its own, so some messages come only when it was quicker, or slower, than the engine
TIMES = 4
# How often one is tried that is not as it was
TRIES = 3
# What comes or not on Linux as luck will have it, and is left out of a scenario that does
# not go to another program: a stack that closes can take the news with it that it no
# longer has the keyboard
LUCK = ('suspend of ', 'resume of ')

# The window managers of the check on Linux, and what starts each ("none": there is none,
# as on the screens that other tests of the engine run on)
MANAGERS = {
    'openbox': ['openbox', '--sm-disable'],
    'xfwm4': ['xfwm4', '--compositor=off'],
    'mutter': ['mutter', '--x11', '--sm-disable'],
    # (it shows what is on Xwayland then, and has a screen that nobody sees)
    'wayland': ['mutter', '--headless', '--wayland', '--virtual-monitor', '1280x1024'],
    'none': None,
}

# The stacks: where each is, and its colour, by which it is known on the screen
STACKS = {
    'Main': ('200,150,500,350', (220, 60, 60)),
    'Other': ('360,260,680,480', (60, 180, 60)),
    'Third': ('100,300,300,420', (60, 90, 220)),
    'Dialog': ('300,200,540,320', (230, 200, 50)),
    'Palette': ('420,120,540,220', (180, 80, 200)),
}
# Where the mouse is, unless a scenario moves it: over no window
NOWHERE = '10,700'

# Actions: "do LINE" is a line of script and "later LINE" one that is not over before a
# dialog is closed. "look" says what is on the screen, what a script sees and what has
# come. "drag NAME X,Y" moves a window by its title bar and "size NAME X,Y" by its
# corner, so far; "click NAME X,Y" is a click there in it, and "outside X,Y" one on the
# screen. "show", "minimize", "maximize", "restore" and "close" with a name are what a
# taskbar does. "busy LINE" is a line of script while the window manager comes to nothing
# most of the time. "quit" is the last one, and "quit LINE" does this line of script first.
# The others are those of input_check.py.
TASKBAR = ('show', 'minimize', 'maximize', 'restore', 'close')


def make(*names):
    """These stacks, closed as if they were on disk"""
    return ['do makeStack "%s", "%s", "%d,%d,%d"' % ((name, STACKS[name][0]) + STACKS[name][1]) for name in names]


def opened(*names):
    """These, opened one after the other, the last one in front"""
    return make(*names) + [a for name in names for a in ('do go stack "%s"' % name, 'wait 100')]


def after(lines):
    """Each of these lines of script, with a look at what it did"""
    return [a for line in lines for a in ('do ' + line, 'look')]


def seen_locked(*lines):
    """Each of these lines of script while the screen is locked, and the rects that a
    script sees then, and after it"""
    see = 'windowCheckSay the rect of %s & ", with its frame" && the effective rect of %s' % (MAIN, MAIN)
    return [a for line in lines for a in ('do lock screen\n%s\n%s\nunlock screen\n%s' % (line, see, see), 'look')]


def tip_over(*places):
    """The mouse stays at each of these places of stack "Main" for as long as a tooltip needs"""
    return [a for x in places for a in ('move %d 190' % (200 + x), 'wait 300', 'look')]


MAIN, OTHER, THIRD, DIALOG, PALETTE = ('stack "%s"' % name for name in STACKS)


def scenarios(kind):
    """What happens with the windows: its name and the actions. ("kind" as for checks())"""
    out = [
        ('a stack is opened and closed', make('Main') + after(['go ' + MAIN, 'close ' + MAIN, 'go ' + MAIN])),
        ('a stack is made', after(['create ' + MAIN, 'set the rect of %s to 200,150,500,350' % MAIN, 'delete ' + MAIN])),
        ('a stack without a title', make('Main') + ['do set the title of %s to empty' % MAIN] +
         after(['go ' + MAIN, 'set the name of card "main" of %s to "first"' % MAIN,
                'set the title of %s to "A title"' % MAIN, 'set the title of %s to empty' % MAIN])),
        ('a title in other languages', opened('Main') +
         after(['set the title of %s to numToCodepoint(233) & numToCodepoint(1078) & numToCodepoint(12354)' % MAIN])),
        ('a title that changes', opened('Main') + ['look'] +
         after(['set the label of %s to "A label"' % MAIN, 'set the modifiedMark of %s to true' % MAIN,
                'set the documentFilename of %s to the engine folder' % MAIN])),
    ]

    # How a stack is opened
    for how in ('toplevel', 'modeless', 'palette'):
        out.append(('"%s"' % how, make('Main') + after(['%s %s' % (how, MAIN), 'close ' + MAIN])))
    for how in ('modeless', 'palette', 'toplevel'):
        out.append(('the style is "%s"' % how, make('Main') + [
            'do set the style of %s to "%s"' % (MAIN, how)] + after(['go ' + MAIN, 'close ' + MAIN])))
    out += [
        ('one way to be open and then another', make('Main', 'Other') +
         after(['go ' + OTHER, 'go ' + MAIN, 'palette ' + MAIN, 'modeless ' + MAIN, 'toplevel ' + MAIN,
                'set the style of %s to "palette"' % MAIN, 'topLevel ' + MAIN])),
        ('a stack that cannot be changed', make('Main') + ['do set the cantModify of %s to true' % MAIN] +
         after(['go ' + MAIN, 'set the cantModify of %s to false' % MAIN])),
        ('"go invisible"', make('Main') + after(['go invisible ' + MAIN, 'show ' + MAIN, 'hide ' + MAIN,
                                                 'set the visible of %s to true' % MAIN, 'go ' + MAIN])),
        ('a stack is shown somewhere else', opened('Main') +
         after(['hide ' + MAIN, 'show %s at 400,300' % MAIN, 'show %s at 300,250' % MAIN])),
        ('another stack in the same window', opened('Main') + make('Other') + ['look'] +
         after(['go %s in window "Main"' % OTHER, 'go %s in window "Other"' % MAIN])),
        ('another card, another stack', opened('Main') + make('Other') + ['look'] +
         after(['go ' + OTHER, 'go ' + MAIN, 'go recent card'])),
        ('the window is where its manager puts it', make('Main') + [
            'do set the windowManagerPlace of %s to true' % MAIN] + after(['go ' + MAIN])),
        ('it is minimized when it opens', make('Main') + [
            'do set the startUpIconic of %s to true' % MAIN] + after(['go ' + MAIN, 'set the iconic of %s to false' % MAIN])),
        ('it is deleted while it is open', opened('Main', 'Other') + ['look'] + after(['delete ' + OTHER, 'delete ' + MAIN])),
        ('messages are locked', make('Main') + after(['lock messages\ngo %s\nunlock messages' % MAIN,
                                                      'lock messages\nclose %s\nunlock messages' % MAIN])),
        ('the screen is locked', opened('Main') + ['look'] +
         after(['lock screen\nset the rect of %s to 250,200,450,300\nset the title of %s to "Now"\nunlock screen'
                % (MAIN, MAIN)])),
    ]

    # What is around it
    for some in ('title', 'title,menu', 'title,minimize', 'title,maximize', 'title,menu,minimize,maximize,close',
                 'title,close', 'minimize', 'menu', 'system', 'title,system', 'noShadow', 'title,noShadow',
                 'metal', 'title,forceTaskbar', 'empty', 'default'):
        value = '""' if some == 'empty' else '"%s"' % some
        out.append(('decorations: ' + some, make('Main') + ['do set the decorations of %s to %s' % (MAIN, value)] +
                    after(['go ' + MAIN, 'palette ' + MAIN])))
    out += [
        ('other decorations while it is open', opened('Main') + ['look'] +
         after(['set the decorations of %s to "%s"' % (MAIN, some)
                for some in ('title,close', 'title,minimize,maximize', 'system', 'title,system', 'default')])),
        ('it cannot be resized', make('Main') + ['do set the resizable of %s to false' % MAIN] +
         after(['go ' + MAIN, 'set the resizable of %s to true' % MAIN, 'set the resizable of %s to false' % MAIN,
                'set the width of %s to 350' % MAIN])),
        ('a palette that cannot be resized', make('Main') + ['do set the resizable of %s to false' % MAIN] +
         after(['palette ' + MAIN])),
        ('the systemWindow', opened('Main', 'Other') + ['look'] +
         after(['set the systemWindow of %s to true' % MAIN, 'go ' + OTHER, 'set the systemWindow of %s to false' % MAIN])),
        # (a closed stack keeps its window)
        ('its window changes while it is closed', opened('Main') + ['look'] +
         after(['close %s\nset the %s of %s to %s\ngo %s' % (MAIN, what, MAIN, value, MAIN)
                for what, value in (('closeBox', 'false'), ('minimizeBox', 'false'), ('resizable', 'false'),
                                    ('systemWindow', 'true'), ('systemWindow', 'false'), ('decorations', '"title"'))])),
    ]

    # Size and place, by a script
    out += [
        ('a script moves it', opened('Main') + ['look'] +
         after(['set the loc of %s to 400,350' % MAIN, 'set the topLeft of %s to 50,60' % MAIN,
                'set the left of %s to -100' % MAIN, 'set the top of %s to 5' % MAIN,
                'move %s to 400,300 in 100 milliseconds' % MAIN])),
        ('a script resizes it', opened('Main') + ['look'] +
         after(['set the width of %s to 400' % MAIN, 'set the height of %s to 100' % MAIN,
                'set the rect of %s to 200,150,500,350' % MAIN, 'set the width of %s to 10' % MAIN])),
        ('smaller and larger than it may be', make('Main') + ['do set the minWidth of %s to 200' % MAIN,
                                                              'do set the maxWidth of %s to 400' % MAIN,
                                                              'do set the minHeight of %s to 100' % MAIN,
                                                              'do set the maxHeight of %s to 300' % MAIN] +
         after(['go ' + MAIN, 'set the width of %s to 100' % MAIN, 'set the width of %s to 500' % MAIN,
                'set the height of %s to 500' % MAIN, 'set the maxWidth of %s to 350' % MAIN])),
        ('it is opened where there is no screen', make('Main') + ['do set the rect of %s to 3000,2000,3300,2200' % MAIN] +
         after(['go ' + MAIN, 'close ' + MAIN, 'set the rect of %s to -900,-800,-600,-600' % MAIN, 'go ' + MAIN])),
        ('it is moved to where there is no screen', opened('Main') + ['look'] +
         after(['set the topLeft of %s to 3000,2000' % MAIN, 'set the topLeft of %s to 100,100' % MAIN])),
        ('it is opened partly off the screen', make('Main') + ['do set the rect of %s to -200,-50,100,150' % MAIN] +
         after(['go ' + MAIN])),
        ('it is larger than the screen', make('Main') + ['do set the rect of %s to 0,0,3000,2500' % MAIN] +
         after(['go ' + MAIN])),
        ('its card is scaled', opened('Main') + ['look'] + after(['set the scaleFactor of %s to 2' % MAIN,
                                                                  'set the width of %s to 200' % MAIN,
                                                                  'set the scaleFactor of %s to 1' % MAIN])),
        ('it is moved and resized in small steps', opened('Main') + ['look'] + after(
            ['repeat 10\nset the %s of %s to the %s of %s + 5\nwait 1 millisecond with messages\nend repeat'
             % (what, MAIN, what, MAIN) for what in ('left', 'width')])),
        ('it is given the rect of its own frame', opened('Main') + ['look'] +
         after(['set the rect of %s to the effective rect of %s' % (MAIN, MAIN)])),
        ('many stacks are made', ['do windowCheckMany 20', 'look']),
        ('resizeStack changes the size', opened('Main') +
         ['do set the script of %s to "on resizeStack" & return & "if the width of me < 250 then set the width of me to 250"'
          ' & return & "end resizeStack"' % MAIN, 'look'] + after(['set the width of %s to 100' % MAIN])),
        ('resizeStack is locked out', opened('Main') + ['look'] +
         after(['lock messages\nset the rect of %s to 100,100,250,250\nunlock messages' % MAIN])),
        ('what a script sees while the screen is locked', opened('Main') + ['look'] + seen_locked(
            'set the rect of %s to 220,170,420,320' % MAIN, 'set the scaleFactor of %s to 2' % MAIN,
            'set the rect of %s to 100,100,250,200' % MAIN)),
        ('and in full screen', opened('Main') + ['do set the fullscreen of %s to true' % MAIN, 'look'] + seen_locked(
            'get 0', 'set the fullscreenMode of %s to "letterbox"' % MAIN, 'set the rect of %s to 100,100,250,200' % MAIN)),
    ]

    # Full screen
    out += [
        ('full screen', opened('Main', 'Other') + ['look'] +
         after(['set the fullscreen of %s to true' % OTHER, 'set the fullscreen of %s to false' % OTHER])),
        ('it is full screen when it opens', make('Main') + ['do set the fullscreen of %s to true' % MAIN] +
         after(['go ' + MAIN, 'set the fullscreen of %s to false' % MAIN, 'close ' + MAIN])),
        ('it is closed while it is full screen', opened('Main') +
         after(['set the fullscreen of %s to true' % MAIN, 'close ' + MAIN, 'go ' + MAIN])),
        ('it is closed and then full screen', opened('Main') + ['look'] +
         after(['close ' + MAIN, 'set the fullscreen of %s to true' % MAIN, 'go ' + MAIN,
                'close ' + MAIN, 'set the fullscreen of %s to false' % MAIN, 'go ' + MAIN])),
        ('it is resized while it is full screen', opened('Main') +
         after(['set the fullscreen of %s to true' % MAIN, 'set the rect of %s to 100,100,300,300' % MAIN,
                'set the fullscreen of %s to false' % MAIN])),
    ]
    if kind == 'mac':
        # (Its window stays as large as the screen there, until a script gives it a rect)
        script = 'set the script of %s to "on preOpenStack" & return & "set the fullscreen of me to true" & return & "end preOpenStack"'
        out += [
            ('it is full screen when it opens, and then again', make('Main') + ['do set the fullscreen of %s to true' % MAIN] +
             after(['go ' + MAIN, 'set the fullscreen of %s to false' % MAIN, 'set the fullscreen of %s to true' % MAIN,
                    'set the fullscreen of %s to false' % MAIN, 'set the rect of %s to 100,100,400,300' % MAIN])),
            ('it makes itself full screen as it opens', make('Main') + ['do ' + script % MAIN] +
             after(['go ' + MAIN, 'set the fullscreen of %s to false' % MAIN, 'hide ' + MAIN, 'show ' + MAIN])),
            ('it is full screen when it opens, and the card is not scaled', make('Main') + [
                'do set the fullscreenMode of %s to "noScale"' % MAIN, 'do set the fullscreen of %s to true' % MAIN] +
             after(['go ' + MAIN, 'set the fullscreen of %s to false' % MAIN])),
        ]
    for how in ('exactFit', 'letterbox', 'noBorder', 'noScale', 'showAll'):
        out.append(('full screen, ' + how, opened('Main') + ['do set the fullscreenMode of %s to "%s"' % (MAIN, how)] +
                    after(['set the fullscreen of %s to true' % MAIN, 'set the fullscreen of %s to false' % MAIN])))
    out += [
        ('the backdrop', opened('Main') + ['look'] + after(['set the backdrop to "blue"', 'set the backdrop to "none"'])),
        ('a click on the backdrop', opened('Main') + ['do set the backdrop to "blue"', 'look', 'outside 900,650', 'look',
                                                      'click Main 100,100', 'look']),
        ('a stack is opened over the backdrop', make('Main', 'Palette') + ['do set the backdrop to "blue"', 'look'] +
         after(['go ' + MAIN, 'palette ' + PALETTE])),
        ('the backdrop gets another color', opened('Main') + after([
            'set the backdrop to "blue"', 'set the backdrop to "255,255,0"', 'set the backdrop to "blue"',
            'set the backdrop to "none"', 'set the backdrop to "255,255,0"'])),
        # (the image has four colors, and 512,360 is at the corner of one)
        ('the backdrop is an image', opened('Main') + ['do makeTile'] +
         after(['set the backdrop to the id of image "tile" of ' + MAIN]) +
         [a for place in ('601 601', '605 601', '601 605', '605 605', '609 609')
          for a in ('move ' + place, 'wait 50', 'say the mouseColor')] + ['look'] +
         after(['set the backdrop to "blue"', 'set the backdrop to "none"'])),
        ('the other buttons on the backdrop', opened('Main') + ['do set the backdrop to "blue"', 'look', 'move 900 650',
                                                                'press 2', 'release 2', 'wait 600', 'press 3',
                                                                'release 3', 'look']),
        ('a double click on the backdrop', opened('Main') + ['do set the backdrop to "blue"', 'look', 'move 900 650',
                                                             'press 1', 'release 1', 'press 1', 'release 1', 'look']),
        ('a button goes down on the backdrop and up over a stack', opened('Main') + [
            'do set the backdrop to "blue"', 'look', 'move 900 650', 'press 1', 'move 400 300', 'release 1', 'look']),
        ('a button goes down in a stack and up over the backdrop', opened('Main') + [
            'do set the backdrop to "blue"', 'look', 'move 400 300', 'press 1', 'move 900 650', 'release 1', 'look']),
        ('a key after the backdrop has come', opened('Main') + ['do set the backdrop to "blue"', 'look', 'key a', 'look']),
        ('a user types into a field, the backdrop comes, and they go on', opened('Main') + [
            'do makeField', 'key a', 'say windowCheckField()', 'look', 'do set the backdrop to "blue"', 'look', 'key b',
            'say windowCheckField()', 'look']),
        ('a key after a click on the backdrop', opened('Main') + ['do set the backdrop to "blue"', 'outside 900,650',
                                                                  'look', 'key a', 'look']),
        ('a click on the backdrop below a palette', opened('Main') + make('Palette') + [
            # (the window manager is done with the backdrop when the palette opens)
            'do set the backdrop to "blue"', 'do windowCheckSettle'] + after(['palette ' + PALETTE]) + ['outside 900,650', 'look']),
        ('a click on the backdrop below a modal stack', opened('Main') + make('Dialog') + [
            # (here as well)
            'do set the backdrop to "blue"', 'do windowCheckSettle', 'later modal ' + DIALOG, 'look',
            'outside 900,650', 'look'] +
         after(['close ' + DIALOG])),
        ('a click on the backdrop after its last stack', opened('Main') + ['do set the backdrop to "blue"', 'look'] +
         after(['close ' + MAIN]) + ['outside 900,650', 'look']),
        ('a click on the backdrop below one that is minimized', opened('Main') + ['do set the backdrop to "blue"', 'look'] +
         after(['set the iconic of %s to true' % MAIN]) + ['outside 900,650', 'look'] +
         after(['set the iconic of %s to false' % MAIN])),
        ('full screen over the backdrop', opened('Main') + ['do set the backdrop to "blue"', 'look'] +
         after(['set the fullscreen of %s to true' % MAIN, 'set the fullscreen of %s to false' % MAIN])),
        ('another program is in front of the backdrop', opened('Main') + [
            'do set the backdrop to "blue"', 'look', 'leave', 'wait 200', 'look', 'come back', 'wait 200', 'look']),
        ('the backdrop is hidden when another program is in front', opened('Main') + [
            'do set the hideBackdrop to true', 'do set the backdrop to "blue"', 'look', 'leave', 'wait 200', 'look',
            'come back', 'wait 200', 'look'] +
         # (on a Mac they come back with a click, and there is no backdrop yet to get it)
         (['click Main 150,100', 'wait 200', 'look'] if kind == 'mac' else []) + ['do set the hideBackdrop to false']),
        ('the backdrop comes while another program is in front', opened('Main') + ['leave', 'wait 200', 'look'] +
         after(['set the backdrop to "blue"']) + ['come back', 'wait 200', 'look'] + after(['set the backdrop to "none"'])),
    ]

    # How it looks
    out += [
        ('it is translucent', opened('Main') + ['look'] +
         after(['set the blendLevel of %s to %d' % (MAIN, level) for level in (50, 90, 100, 0)])),
        ('it is translucent when it opens', make('Main') + ['do set the blendLevel of %s to 50' % MAIN] +
         after(['go ' + MAIN, 'set the blendLevel of %s to 0' % MAIN])),
        ('a palette that is translucent', make('Main') + after(['palette ' + MAIN, 'set the blendLevel of %s to 50' % MAIN])),
        ('it is translucent, and its card is scaled', opened('Main') + ['do set the scaleFactor of %s to 1.5' % MAIN, 'look'] +
         after(['set the blendLevel of %s to %d' % (MAIN, level) for level in (50, 0)])),
        ('it has a shape', opened('Main') + ['do makeShape', 'look'] +
         after(['set the windowShape of %s to the id of image "shape" of %s' % (MAIN, MAIN),
                'set the windowShape of %s to 0' % MAIN])),
        ('it has a shape when it opens', make('Main') + [
            'do makeShape', 'do set the windowShape of %s to the id of image "shape" of %s' % (MAIN, MAIN)] +
         after(['go ' + MAIN, 'close ' + MAIN])),
        ('the mouse goes through it', opened('Other', 'Main') + ['look'] +
         after(['set the ignoreMouseEvents of %s to true' % MAIN]) + ['click Main 200,150', 'look'] +
         after(['set the ignoreMouseEvents of %s to false' % MAIN]) + ['click Main 200,150', 'look']),
        ('the mouse goes through one that is translucent', opened('Other', 'Main') + ['look'] +
         after(['set the ignoreMouseEvents of %s to true' % MAIN, 'set the blendLevel of %s to 50' % MAIN]) +
         ['click Main 200,150', 'look'] + after(['set the blendLevel of %s to 0' % MAIN]) +
         ['click Main 200,150', 'look'] + after(['set the ignoreMouseEvents of %s to false' % MAIN])),
        ('the mouse goes through it when it opens again', opened('Other', 'Main') + ['look'] +
         after(['close %s\nset the ignoreMouseEvents of %s to true\ngo %s' % (MAIN, MAIN, MAIN)]) +
         ['click Main 200,150', 'look']),
    ]

    # Which is in front, and which has the keyboard
    out += [
        ('two stacks', opened('Main', 'Other') + ['look'] + after(['go ' + MAIN, 'toplevel ' + OTHER, 'close ' + OTHER])),
        ('a click on the one behind', opened('Main', 'Other') + ['look', 'click Main 50,50', 'look', 'click Other 200,150',
                                                                 'look']),
        ('the one behind is closed', opened('Main', 'Other') + ['look'] + after(['close ' + MAIN])),
        ('three, and the one in front is closed', opened('Main', 'Other', 'Third') + ['look'] +
         after(['close ' + THIRD, 'close ' + OTHER])),
        ('the one in front is hidden', opened('Main', 'Other') + ['look'] + after(['hide ' + OTHER, 'show ' + OTHER])),
        ('a palette over two stacks', opened('Main', 'Other') + make('Palette') +
         after(['palette ' + PALETTE, 'go ' + MAIN]) + ['click Other 250,150', 'look', 'click Palette 50,50', 'look',
                                                        'click Main 50,50', 'look'] + after(['close ' + PALETTE])),
        ('the defaultStack is another', opened('Main', 'Other') + ['look'] + after(['set the defaultStack to "Main"'])),
        ('palettes are not above', opened('Main') + make('Palette') + ['do set the raisePalettes to false'] +
         after(['palette ' + PALETTE, 'go ' + MAIN]) + ['click Main 50,50', 'look', 'do set the raisePalettes to true']),
        ('two palettes', opened('Main') + make('Palette', 'Other') +
         after(['palette ' + PALETTE, 'palette ' + OTHER, 'palette ' + PALETTE])),
        ('another program is in front', opened('Main', 'Other') + make('Palette') +
         after(['palette ' + PALETTE]) + ['leave', 'wait 200', 'look', 'come back', 'wait 200', 'look']),
        ('palettes are hidden when another program is in front', opened('Main') + make('Palette') +
         ['do set the hidePalettes to true'] + after(['palette ' + PALETTE]) +
         ['leave', 'wait 200', 'look', 'come back', 'wait 200', 'look', 'do set the hidePalettes to false']),
        ('palettes are hidden, and one is minimized', opened('Main') + make('Palette') +
         ['do set the hidePalettes to true'] + after(['palette ' + PALETTE, 'set the iconic of %s to true' % PALETTE]) +
         ['leave', 'wait 200', 'look', 'come back', 'wait 200', 'look', 'do set the hidePalettes to false']),
        ('a stack is opened while another program is in front', opened('Main') + make('Other') +
         ['leave', 'wait 200', 'look'] + after(['go ' + OTHER]) + ['come back', 'wait 200', 'look']),
    ]

    # Dialogs
    out += [
        ('a modal stack', opened('Main') + make('Dialog') + ['later modal ' + DIALOG, 'look', 'click Main 50,50', 'look'] +
         after(['close ' + DIALOG])),
        ('a modal stack over a palette', opened('Main') + make('Palette', 'Dialog') + after(['palette ' + PALETTE]) +
         ['later modal ' + DIALOG, 'look', 'click Palette 100,20', 'look'] + after(['close ' + DIALOG])),
        ('a modal stack without another', make('Dialog') + ['later modal ' + DIALOG, 'look'] + after(['close ' + DIALOG])),
        ('a modal stack over another', opened('Main') + make('Dialog', 'Third') +
         ['later modal ' + DIALOG, 'look', 'later modal ' + THIRD, 'look'] + after(['close ' + THIRD, 'close ' + DIALOG])),
        ('a stack is opened by a modal one', opened('Main') + make('Dialog', 'Other') + ['later modal ' + DIALOG, 'look'] +
         after(['go ' + OTHER]) + ['click Other 250,150', 'look'] + after(['close ' + DIALOG, 'close ' + OTHER])),
        ('a sheet', opened('Main') + make('Dialog') + ['later sheet %s in %s' % (DIALOG, MAIN), 'look'] +
         after(['close ' + DIALOG])),
        ('a drawer', opened('Main') + make('Dialog') + after(['drawer %s at right of %s' % (DIALOG, MAIN),
                                                              'close ' + DIALOG])),
        ('a popup', opened('Main') + make('Dialog') + ['later popup %s at 250,200' % DIALOG, 'look'] +
         after(['close ' + DIALOG])),
        # (what is clicked beside the stacks, with the mouse over none of them, is another program
        # on Windows and on a Mac, and the popup need not hear of it)
        ('a popup of an object, with the mouse over no stack', opened('Main') + make('Dialog') + [
            'later dispatch "windowCheckPopup" to card 1 of %s with "Dialog", "100,50"' % MAIN, 'look'] +
         (['outside 900,650', 'look'] if kind.startswith('linux') else after(['close ' + DIALOG]))),
    ]
    if kind in ('web', 'mac'):
        def button(stack, name, rect, script, *more):
            """Makes a button with this script"""
            it = 'button "%s"' % name
            lines = '" & return & "'.join(line.replace('"', '" & quote & "') for line in script)
            return '\n'.join(['do set the defaultStack to "%s"' % stack, 'create ' + it, 'set the rect of %s to %s' % (it, rect),
                              'set the script of %s to "%s"' % (it, lines)] + [line % it for line in more] +
                             ['set the defaultStack to "Exchange"'])
        inside = button('Third', 'Inside', '20,10,180,50', [
            'on mouseUp', 'windowCheckSay the short name of me && the clickLoc', 'end mouseUp'])
        out += [
            # (nobody can grab the pointer in a browser, and on a Mac that ends with the press. A
            # click in the popup came as one beside it)
            ('a popup with a button, and a user clicks that', opened('Main', 'Other') + make('Third') + [
                inside, 'later dispatch "windowCheckPopup" to card 1 of %s with "Third", "50,100"' % MAIN, 'look',
                'click Third 100,30', 'look', 'click Other 250,150', 'look']),
            # (it got what the user did in every other stack from then on)
            ('a popup of a stack itself, and a user clicks in another', opened('Main', 'Other') + make('Third') + [
                'later dispatch "windowCheckPopup" to %s with "Third", "50,100"' % MAIN, 'look',
                'click Other 250,150', 'look', 'click Other 250,150', 'look', 'key a', 'look']),
            # (the opener is at 220,170 to 320,210, and the popup opens where the mouse is)
            ('a user picks from the submenu of a popup that a click opens', opened('Main', 'Other') + make('Third') + [
                inside, button('Third', 'More', '20,60,180,100', [
                    'on menuPick pItem', 'windowCheckSay "picked" && pItem', 'end menuPick'],
                               'set the style of %s to "menu"', 'set the autoArm of %s to true',
                               'set the menuMode of %s to "cascade"',
                               'set the text of %s to "One" & return & "Two" & return & "Three"'),
                button('Main', 'Opener', '20,20,120,60', ['on mouseDown', 'popup stack "Third"', 'end mouseDown']),
                'move 270 190', 'press 1', 'wait 20', 'release 1', 'look', 'move 340 260', 'wait 300', 'move 350 265',
                'wait 500', 'move 440 268', 'wait 50', 'move 470 270', 'wait 100', 'move 480 283', 'wait 100',
                'press 1', 'wait 20', 'release 1', 'look', 'click Other 250,150', 'look']),
        ]
    if kind == 'web':
        out += [
            # (the title bar is the engine's own there. The press on it ended the popup that was
            # closed already, and the palette closed by that)
            ('a popup that is a palette by now, and a user closes it', opened('Main') + make('Third') + [
                'later popup %s at 250,200' % THIRD, 'do close ' + THIRD, 'do palette ' + THIRD, 'look', 'close Third',
                'look', 'key a', 'look', 'do delete ' + THIRD, 'key b', 'look']),
            # (the press came to a window that was no more on the screen then, and that took the
            # keyboard)
            ('a user presses the title bar of a stack that closes with the popup', opened('Main', 'Other') + make('Third') + [
                'do set the script of %s to "on closeStack" & return & "close stack" && quote & "Main" & quote & return & '
                '"end closeStack"' % THIRD,
                'later dispatch "windowCheckPopup" to card 1 of %s with "Third", "50,100"' % OTHER, 'look',
                'drag Main 1,1', 'look', 'key a', 'look']),
        ]

    # What a user does with the mouse, and a taskbar
    out += [
        ('a user moves it', opened('Main') + ['look', 'drag Main 60,40', 'look', 'drag Main -100,-60', 'look']),
        ('a user resizes it', opened('Main') + ['look', 'size Main 60,40', 'look', 'size Main -100,-60', 'look']),
        ('a user resizes it further than it may be', make('Main') + ['do set the minWidth of %s to 250' % MAIN,
                                                                     'do set the maxHeight of %s to 220' % MAIN,
                                                                     'do go ' + MAIN, 'look', 'size Main -150,90', 'look']),
        ('a user moves a palette', make('Main', 'Palette') + after(['go ' + MAIN, 'palette ' + PALETTE]) +
         ['drag Palette 40,30', 'look']),
        ('a user minimizes it', opened('Main', 'Other') + ['look', 'minimize Other', 'wait 300', 'look', 'show Other',
                                                           'wait 300', 'look']),
        ('a script minimizes it', opened('Main', 'Other') + ['look'] +
         after(['set the iconic of %s to true' % OTHER, 'set the iconic of %s to false' % OTHER])),
        ('it is hidden and moved while it is minimized', opened('Main') + after(
            ['set the iconic of %s to true' % MAIN, 'set the loc of %s to 400,400' % MAIN, 'go ' + MAIN])),
        ('a user maximizes it', opened('Main') + ['look', 'maximize Main', 'wait 300', 'look', 'restore Main', 'wait 300',
                                                  'look']),
        ('a user maximizes one that has limits', opened('Main') + [
            'do set the maxWidth of %s to 600' % MAIN, 'do set the maxHeight of %s to 400' % MAIN, 'maximize Main',
            'wait 300', 'look', 'restore Main', 'wait 300', 'look']),
        ('a script resizes one that is maximized', opened('Main') + ['maximize Main', 'wait 300', 'look'] +
         after(['set the width of %s to 300' % MAIN]) + ['restore Main', 'wait 300', 'look']),
        ('a user closes it', opened('Main', 'Other') + ['look', 'close Other', 'wait 200', 'look']),
        ('a user closes it, and closeStackRequest stops that', opened('Main') + [
            'do set the script of %s to "on closeStackRequest" & return & "end closeStackRequest"' % MAIN, 'look',
            'close Main', 'wait 200', 'look']),
        ('a user closes it, and closeStackRequest passes', opened('Main') + [
            'do set the script of %s to "on closeStackRequest" & return & "pass closeStackRequest" & return & '
            '"end closeStackRequest"' % MAIN, 'look', 'close Main', 'wait 200', 'look']),
        ('a user closes a palette', opened('Main') + make('Palette') + after(['palette ' + PALETTE]) +
         ['close Palette', 'wait 200', 'look']),
    ]
    if kind.startswith('linux'):
        out.append(('tooltips', opened('Main') + ['do makeTips', 'do set the toolTipDelay to 100', 'look'] +
                    # (the first button is at 60 and the second at 220, and there is none at 140)
                    tip_over(60, 220, 140, 60) + ['press 1', 'release 1', 'look'] +
                    tip_over(220) + after(['set the toolTip of button "two" of %s to empty' % MAIN]) +
                    tip_over(60) + after(['set the toolTipDelay to 0']) + tip_over(140, 60) +
                    after(['set the toolTipDelay to 100']) + tip_over(140, 60) +
                    after(['set the defaultStack to "Main"\ncreate card']) + tip_over(140) +
                    after(['go card 1 of %s' % MAIN]) + tip_over(60) + after(['close ' + MAIN]) +
                    ['do set the toolTipDelay to 500']))
    # What a window manager hears of the windows when the app ends. (Mutter, GNOME's, crashed when
    # a window's owner changed at that moment, and in a Wayland session that ends all that is open)
    if kind.startswith('linux'):
        quits = opened('Main') + ['do set the backdrop to "blue"', 'look']
        out += [('the app quits with the backdrop', quits + ['quit']),
                ('the app takes the backdrop away and quits', quits + ['quit set the backdrop to "none"'])]
    if kind == 'windows':
        # (as the IDE opens a palette. A browser in it takes the keyboard before it is shown)
        hidden = opened('Other') + make('Main') + ['do set the backdrop to "blue"', 'look'] + after([
            'hide %s\ntopLevel %s' % (MAIN, MAIN)])
        shown = after(['show ' + MAIN]) + ['click Other 250,150', 'look']
        out += [('a stack is opened hidden and then shown over the backdrop', hidden + shown),
                ('a hidden stack has the keyboard and is then shown over the backdrop',
                 hidden + ['keyboard Main', 'look'] + shown)]
    slow = ', and the window manager is slow'
    if kind in ('linux-mutter', 'linux-openbox', 'linux-xfwm4'):
        # (as on a computer that has much to do. The one of a Wayland session is its X server, too)
        out.append(('many stacks are made' + slow, ['busy windowCheckMany 20', 'look']))
    if kind == 'linux-none':
        # (the other program is one, that takes its time)
        out += [('the app quits with the backdrop' + slow, quits + ['manage', 'quit']),
                ('the app takes the backdrop away and quits' + slow, quits + [
                    'manage', 'quit set the backdrop to "none"']),
                ('the app quits without the backdrop' + slow, opened('Main') + ['look', 'manage', 'quit'])]
        # (a title bar is the window manager's)
        out = [(name, actions) for name, actions in out
               if not any(action.startswith('drag ') for action in actions)]
    return out


def middle(window):
    return '%d,%d' % (window['size'][0] // 2, window['size'][1] // 2)


# A window that was given no colour has the theme's: GTK 3's own theme has another one than GTK 2
# has without a theme, which is the one in the files
OF_THE_THEME = {(246, 245, 244): (220, 218, 213)}


def colour_of(name, seen):
    """What the middle of its window looks like"""
    if not seen:
        return 'its middle is not on the screen'
    seen = OF_THE_THEME.get(tuple(seen), seen)
    for other, (_, colour) in STACKS.items():
        if all(abs(a - b) <= TOLERANCE for a, b in zip(colour, seen)):
            return None if other == name else 'its middle is that of ' + other
    return 'its middle is %d,%d,%d' % tuple(seen)


# Of a colour (a Mac shows each a bit differently, as its screen needs it)
TOLERANCE = 40


# A window without a name of its own, as that of a menu, has the engine's on Linux
ENGINE = 'standalone-community'


def called(window, engine):
    """The window with the name that an engine just built has, also where the engine is that of a
    package, which is called "Standalone" """
    return {key: ENGINE if key in ('name', 'owner') and value == os.path.basename(engine) else value
            for key, value in window.items()}


def about(window):
    """A line for a window that the other program has seen"""
    place = 'at %d,%d' % tuple(window['at'])
    if 'minimized' in window['is'] and 'tool window' in window['is']:
        # (where Windows has the next free place for it)
        place = 'at the bottom of the screen'
    words = ['%dx%d %s' % (*window['size'], place)]
    if 'frame' in window:
        words.append('frame %d,%d,%d,%d' % tuple(window['frame']))
    words += window['is']
    if 'limits' in window:
        words.append('from %dx%d to %dx%d' % tuple(window['limits']))
    if 'owner' in window:
        words.append('belongs to %s' % (window['owner'] or 'another'))
    colour = None if 'minimized' in window['is'] else colour_of(window['name'], window['looks'])
    return ', '.join(words + [colour] if colour else words)


class Windows(Input):
    """The engine with its stacks, and the other program that handles their windows"""
    # What is done first. (The screen of a Mac is as large as that of GitHub's computers with
    # Windows then, whatever it is else)
    BEFORE = {'mac': ['screens 1024,768,0,0']}

    def __init__(self, test, platform, words):
        self.test = test
        self.engine = None
        self.platform = platform
        self.do('start using stack "%s"\nwindowCheckStart' % test.named(SCRIPT).replace('\\', '/'))
        self.engine = test.engine.proc
        self.context = test.other('input', *words)
        self.other = self.context.__enter__()
        self.done = 0
        self.clicked = 0
        self.tell(self.BEFORE.get(platform, []) + ['program Exchange'])
        self.do('close stack "Exchange"')
        # (whether a new window may come to the front goes by when a user last did something in
        # this program. That is so from the start, and not only after a scenario with a click)
        self.scenario(opened('Main') + ['click Main 50,50'])
        self.clear()

    def got(self):
        return self.do('say windowCheckGot()').splitlines()

    def windows(self):
        """Those on the screen, the one in front first"""
        return [called(json.loads(line[7:]), self.test.engine_path)
                for line in self.tell(['windows']) if line.startswith('WINDOW ')]

    def still(self):
        """The windows once nothing moves any more"""
        before = self.windows()
        for _ in range(40):
            time.sleep(0.06)
            now = self.windows()
            if now == before:
                return now
            before = now
        raise Wrong('the windows do not come to rest')

    def named(self, name):
        # (one that has just been opened can come a moment later on a Mac, and where the window
        # manager waits for its turn, as on a computer that runs six of these at once: that
        # took more than two seconds once)
        for _ in range(300):
            windows = self.windows()
            for window in windows:
                if window['name'] == name:
                    return window
            time.sleep(0.05)
        raise Wrong('there is no window "%s", but %s' % (
            name, ', '.join('"%s"' % window['name'] for window in windows) or 'none at all'))

    def clear(self):
        """No stack is there, and nothing of them has been seen"""
        self.do('windowCheckEnd')
        for _ in range(100):
            if not self.windows():
                break
            time.sleep(0.03)
        self.tell(['move ' + NOWHERE.replace(',', ' ')])
        self.do('windowCheckSettle\nget windowCheckGot()')
        self.seen, self.order = {}, None

    def settled(self):
        """The windows once nothing happens any more, and once all are there that a script
        knows of. (A window manager with much to do takes a moment to show one again that
        was full screen. One that the program itself has hidden does not come)"""
        for _ in range(10):
            self.do('windowCheckSettle')
            windows = self.still()
            if len(windows) >= int(self.do('say windowCheckWindows()')):
                break
            time.sleep(0.1)
        return windows

    def look(self):
        """What is different from the last time: on the screen, and for a script"""
        windows = self.settled()
        self.do('windowCheckLook')
        out = self.got()
        now = {window['name']: about(window) for window in windows}
        for name in sorted(set(now) | set(self.seen)):
            if now.get(name) != self.seen.get(name):
                out.append('the window of %s: %s' % (name, now.get(name, 'is gone')))
        order = ', '.join(window['name'] for window in windows) or 'nothing'
        if order != self.order:
            out.append('on the screen, from the front: ' + order)
        self.seen, self.order = now, order
        return out

    def pulled(self, action):
        """The events that move a window by its title bar, or size it by its corner"""
        word, name, by = action.split(' ')
        window = self.named(name)
        dx, dy = (int(n) for n in by.split(','))
        (x, y), (width, height) = window['at'], window['size']
        left, top, right, bottom = window.get('frame', (0, 0, 0, 0))
        if word == 'drag':
            if not top:
                raise Wrong('"%s" has no title bar' % name)
            x, y = x + width // 2, y - top // 2
        else:
            x, y = x + width + right - 2, y + height + bottom - 2
        places = [(x + dx * n // 4, y + dy * n // 4) for n in range(5)]
        return (['move %d %d' % places[0], 'press 1'] + ['move %d %d' % place for place in places[1:]] +
                ['wait 100', 'release 1'])

    def lines_of(self, action):
        """What the other program is told for one action"""
        word, _, rest = action.partition(' ')
        if word in ('drag', 'size'):
            return self.pulled(action)
        if word in TASKBAR:
            return ['taskbar %s %s' % (word, rest)]
        if word in ('click', 'outside'):
            x, y = (int(n) for n in rest.split(' ')[-1].split(','))
            if word == 'click':
                corner = self.named(rest.split(' ')[0])['at']
                x, y = x + corner[0], y + corner[1]
            # (long enough after the one before it that it is no double click)
            return ['wait 600', 'move %d %d' % (x, y), 'press 1', 'release 1', 'move ' + NOWHERE.replace(',', ' ')]
        return events(action)

    @contextlib.contextmanager
    def busy(self, stopped=0.35, runs=0.05):
        """The window manager is one of a computer that has much to do: it runs for a moment
        now and then only"""
        over = threading.Event()
        manager = self.test.manager

        def stops():
            while not over.is_set():
                manager.send_signal(signal.SIGSTOP)
                over.wait(stopped)
                manager.send_signal(signal.SIGCONT)
                over.wait(runs)
        thread = threading.Thread(target=stops)
        thread.start()
        try:
            yield
        finally:
            over.set()
            thread.join()

    def act(self, action):
        """The other program does it"""
        self.tell(self.lines_of(action))

    def quit(self, first):
        """What another program hears of Main when a script does this and quits the app"""
        def quits():
            try:
                self.do(first + '\nquit')
            except Wrong:
                # (it is gone before it can say that it did this)
                pass
        self.tell(['watch Main'])
        heard = self.tell(['watched'], quits)
        code = self.engine.wait(20)
        # (what comes next has an engine of its own)
        self.test.engine.proc = None
        said = {'OWNER given': 'the window of Main belongs to another', 'GONE': 'the window of Main is gone',
                'OWNER taken': 'the window of Main belongs to no other any more',
                'ASKED': 'the window manager is asked if it is done', 'ANSWERED': 'the app waits until it is',
                'GROUPS GONE': 'all of the app is gone', 'STAYS': 'something of the app stays'}
        return ['the app ends with %d' % code] + [said[line] for line in heard if line in said]

    def later(self, line):
        """This line of script, which is not over before a user has done something"""
        self.do('windowCheckLater "%s"' % line.replace('"', '" & quote & "'))
        # (it begins when the step is over)
        time.sleep(0.2)

    def scenario(self, actions):
        """The lines that come for it"""
        self.clear()
        luck = LUCK if self.platform == 'linux' and 'leave' not in actions else ()
        out = []
        last = ''
        for action in actions:
            word, _, rest = action.partition(' ')
            if action == 'look':
                some = [line for line in self.look() if not line.startswith(luck)]
                if self.platform == 'linux' and last in STEPS:
                    some = as_one(some, moves=last != 'size')
                out.append(some)
                last = ''
            elif word == 'do':
                self.do(rest)
            elif word == 'busy':
                with self.busy():
                    self.do(rest)
            elif word == 'say':
                self.do('windowCheckSay ' + rest)
            elif word == 'later':
                self.later(rest)
            elif word == 'quit':
                out.append(self.quit(rest))
            else:
                self.act(action)
                last = word if word != 'wait' else last
        lines = []
        for number, some in enumerate(out):
            lines += (['--'] if number else []) + (some or ['nothing is different'])
        return lines


RESIZED = re.compile(r'resizeStack\((\d+,\d+),(\d+,\d+)\) of (.*)')
MOVED = re.compile(r'moveStack\(-?\d+,-?\d+\) of (.*)')
# What a user does that comes in steps
STEPS = {'size', 'maximize', 'restore'}


def as_one(lines, moves=False):
    """The steps while a user resizes a window, as one from the first size to the last, where the
    first one was: how many there are, and of which sizes, depends on the speed of the computer.
    That is so above all where the window manager gives a window a size that it may not have and
    the engine puts it back, with each step of the mouse. A step that does not begin where the
    one before it ended stays one of its own.
    With "moves" the window has a new place too, as when it is maximized. Then the last place
    comes after the sizes: the window manager says the two one by one, and the engine sees a
    place in between, or the new place first, when the computer is busy."""
    if moves:
        places = {MOVED.fullmatch(line).group(1): line for line in lines if MOVED.fullmatch(line)}
        steps = [i for i, line in enumerate(lines) if RESIZED.fullmatch(line) or MOVED.fullmatch(line)]
        if steps:
            lines = ([line for line in lines[:steps[-1] + 1] if not MOVED.fullmatch(line)] +
                     list(places.values()) + lines[steps[-1] + 1:])
    out, at = [], {}
    for line in lines:
        step = RESIZED.fullmatch(line)
        if step:
            now, before, stack = step.groups()
            if stack in at and at[stack][1] == before:
                place, _, first = at[stack]
                at[stack] = (place, now, first)
                out[place] = 'resizeStack(%s,%s) of %s' % (now, first, stack)
                continue
            at[stack] = (len(out), now, before)
        out.append(line)
    return out


def may_be(line):
    """Whether this line need not come"""
    return line.startswith('? ')


def bare(line):
    return line[2:] if may_be(line) else line


def joined(one, other):
    """Two times of the same scenario in one: "? " is before a line that did not come both
    times, and before one that had it already"""
    plain = [bare(line) for line in one]
    out = []
    for how, a, b, c, d in difflib.SequenceMatcher(None, plain, other, autojunk=False).get_opcodes():
        if how == 'equal':
            out += one[a:b]
        else:
            out += ['? ' + line for line in plain[a:b] + other[c:d]]
    return out


def nearest(wanted, got):
    """What was to come, with those of the lines that need not come that did"""
    plain = [bare(line) for line in wanted]
    here = set()
    for block in difflib.SequenceMatcher(None, plain, got, autojunk=False).get_matching_blocks():
        here.update(range(block.a, block.a + block.size))
    return [line for i, line in enumerate(plain) if i in here or not may_be(wanted[i])]


def is_as(wanted, got):
    """Whether these are the lines that were to come"""
    pattern = ''.join('(?:%s\n)%s' % (re.escape(bare(line)), '?' if may_be(line) else '')
                      for line in wanted)
    return re.fullmatch(pattern, ''.join(line + '\n' for line in got)) is not None


# A menu and a tooltip are as large as their text, and that is by so many pixels another where
# the computer has other fonts
FONTS = 40
# What says of a window that it is one of them
TEXT_WINDOWS = {'dropdown_menu', 'popup_menu', 'combo', 'tooltip'}
PLACE = re.compile(r'(?:(?<= at )|(?<=^moveStack\())-?\d+,-?\d+')
# Through a translucent window the desktop shows, and each computer rounds the two colours in its
# own way
MIDDLE = re.compile(r'(?<=, its middle is )\d+,\d+,\d+')
MIXED = 2
# A Mac shows the colour of the backdrop, which has no name, a bit differently each time
BACKDROP = 8
NUMBER = re.compile(r'-?\d+')


def nears(line, dragged):
    """The line without the numbers in it that need not be the same, these numbers, and how
    far they can be off. (With "dragged" a user has moved a window: some window managers
    round where it is then in another way on another processor.)"""
    if line.startswith('the window of ') and TEXT_WINDOWS & set(line.split(', ')):
        # (the pixel in the middle of it is one of a letter, or beside it)
        line = re.sub(r', its middle is .*', '', line)
        return NUMBER.sub('#', line), [int(n) for n in NUMBER.findall(line)], FONTS
    if dragged:
        places = ','.join(PLACE.findall(line))
        return PLACE.sub('#', line), [int(n) for n in NUMBER.findall(places)], 1
    if ', opacity ' in line or line.startswith('the window of : '):
        colours = ','.join(MIDDLE.findall(line))
        return MIDDLE.sub('#', line), [int(n) for n in NUMBER.findall(colours)], MIXED if ', opacity ' in line else BACKDROP
    return line, [], 0


def as_wanted(wanted, got, dragged=False):
    """What came, and where a line is as near to one that was to come as it can be, that one"""
    known = [(bare(line), nears(bare(line), dragged)) for line in wanted]
    out = []
    for line in got:
        rest, numbers, by = nears(line, dragged)
        off = [(max((abs(a - b) for a, b in zip(numbers, others)), default=0), one)
               for one, (other, others, _) in known if other == rest]
        off = [(most, one) for most, one in off if most <= by]
        out.append(min(off)[1] if off else line)
    return out


def compared(wanted, once, dragged=False):
    """Whether this comes, at the first time or a later one: "once" does it once. A note when
    it was a later one."""
    for count in range(1, TRIES + 1):
        try:
            got = as_wanted(wanted, once(), dragged)
        except Wrong as error:
            if count == 1:
                raise
            # (what came before says more)
            raise Wrong('%s\n    and then %s' % (difference(nearest(wanted, got), got), error)) from error
        if is_as(wanted, got):
            return 'after %d tries' % count if count > 1 else None
    raise Wrong(difference(nearest(wanted, got), got))


def recorded(once):
    """What comes in as many times as that, each line that does not come every time marked"""
    out = once()
    for _ in range(TIMES - 1):
        out = joined(out, as_wanted(out, once()))
    return out


def also(kind, engine):
    """What the file is named after that has what comes otherwise in this engine, if it is one
    that uses GTK 3 and there is something"""
    return kind.replace('linux-', 'linux-gtk3-') if kind.startswith('linux-') and input_check.uses_gtk3(engine) else None


def known_of(kind, folder):
    """What the file has, or nothing where there is none"""
    return input_check.read_expected(kind, folder) if os.path.exists(input_check.expected_file(kind, folder)) else {}


def checks(platform, kind, words, record=None, part=0, parts=1, *, windows=Windows, what=scenarios, folder=FOLDER,
           other=None):
    """A check for each scenario of this part, as clipboard_exchange's run() wants them.
    "kind" is what the file with what came is named after, which is in "folder", and "other"
    is that of one that goes before it; "what" gives the scenarios, and "windows" goes
    through them."""
    expected = {} if record is not None else input_check.read_expected(kind, folder)
    if other and record is None:
        expected.update(known_of(other, folder))
    state = {}

    def check(name, actions):
        def once(test):
            if 'windows' in state and not state['windows'].works():
                state.pop('windows').close()
            if 'windows' not in state:
                state['windows'] = windows(test, platform, words(test))
            try:
                lines = state['windows'].scenario(actions)
            except Wrong:
                # (what it has left behind, such as a script that still waits, would be in the
                # way of all that come after it)
                state.pop('windows').close()
                test.engine.stop()
                raise
            # (its window stays in the engine, and what opens later belongs to it)
            if any('the backdrop' in action for action in actions):
                state.pop('windows').close()
                test.engine.quit()
            return lines

        def compare(test):
            if record is not None:
                record[name] = recorded(lambda: once(test))
                return None
            if name not in expected:
                raise Wrong('%s.txt has nothing about it' % kind)
            return compared(expected[name], lambda: once(test), any(action.startswith('drag ') for action in actions))
        return compare
    out = [(name, check(name, actions)) for name, actions in what(kind)[part::parts]]
    # (its input ends before the engine is told to quit)
    out.append(('the other program ends', lambda test: state['windows'].close() if 'windows' in state else None))
    return out


# The bus of a Wayland session. It starts no program that this computer has for others to ask,
# such as the desktop's own portal: what answers there is what a check has started
BUS = """<!DOCTYPE busconfig PUBLIC "-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN"
 "http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd">
<busconfig>
  <type>session</type>
  <listen>unix:tmpdir=/tmp</listen>
  <policy context="default">
    <allow send_destination="*" eavesdrop="true"/>
    <allow eavesdrop="true"/>
    <allow own="*"/>
  </policy>
</busconfig>
"""


def start_wayland(folder):
    """A Wayland session, and what a program in it has in its environment"""
    os.mkdir(folder, 0o700)
    env = {name: value for name, value in os.environ.items() if name not in ('DISPLAY', 'WAYLAND_DISPLAY', 'XAUTHORITY')}
    env.update(XDG_RUNTIME_DIR=folder, XDG_SESSION_TYPE='wayland')
    said = os.path.join(folder, 'said')
    bus = os.path.join(folder, 'bus.conf')
    with open(bus, 'w', encoding='utf-8') as f:
        f.write(BUS)
    # (mutter starts this in the session. It ends Xwayland when no program needs it any more,
    # and the last xprop here always does)
    tells = ('until xprop -root _NET_SUPPORTING_WM_CHECK | grep -q "window id"; do sleep 0.05; done; '
             'printf "%s\\n" "$DISPLAY" "$XAUTHORITY" "$WAYLAND_DISPLAY" "$DBUS_SESSION_BUS_ADDRESS" > "$0.new"; '
             'mv "$0.new" "$0"; '
             'exec xprop -root -spy _NET_SUPPORTING_WM_CHECK')
    session = subprocess.Popen(['dbus-run-session', '--config-file=' + bus, '--'] + MANAGERS['wayland'] +
                               ['--', 'sh', '-c', tells, said],
                               env=env, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                               start_new_session=True)
    end = time.time() + 30
    while not os.path.exists(said):
        if time.time() > end or session.poll() is not None:
            end_wayland(session)
            raise RuntimeError('the Wayland session did not start')
        time.sleep(0.05)
    with open(said, encoding='utf-8') as f:
        env.update(zip(('DISPLAY', 'XAUTHORITY', 'WAYLAND_DISPLAY', 'DBUS_SESSION_BUS_ADDRESS'), f.read().splitlines()))
    return session, env


def end_wayland(session):
    """Ends it, with all that it has started"""
    try:
        os.killpg(session.pid, signal.SIGKILL)
    except ProcessLookupError:
        pass
    session.wait()


def make_test(platform, engine, peer, manager, server=None):
    """The engine and the other program of this platform, and what that is given. "server" starts
    an X server for it that is no Xvfb."""
    if platform != 'linux':
        return input_check.make_test(platform, engine, peer, server, alone=manager.endswith('not-allowed'))
    from clipboard_exchange_check import X11Test
    from run_engine_tests import end_process

    class ManagedTest(X11Test):
        """A screen with this window manager"""
        def open_screen(self):
            if manager == 'wayland':
                self.session, self.env = start_wayland(self.path('runtime'))
                self.display = self.env['DISPLAY']
                return
            super().open_screen()
            self.manager = None
            if MANAGERS[manager] is not None:
                self.manager = subprocess.Popen(MANAGERS[manager], env=self.env, stdin=subprocess.DEVNULL,
                                                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                self.wait_for_manager()

        def wait_for_manager(self):
            from Xlib import X, display
            screen = display.Display(self.display)
            end = time.time() + 30
            while screen.screen().root.get_full_property(screen.intern_atom('_NET_SUPPORTING_WM_CHECK'),
                                                         X.AnyPropertyType) is None:
                if time.time() > end or self.manager.poll() is not None:
                    raise RuntimeError('%s did not start' % manager)
                time.sleep(0.05)
            screen.close()

        def close_screen(self):
            if manager == 'wayland':
                end_wayland(self.session)
                return
            if self.manager is not None:
                end_process(self.manager)
            super().close_screen()
    if server is not None:
        ManagedTest.server = staticmethod(server)
    return ManagedTest(engine), lambda test: [test.display]


def main(argv=None, doc=__doc__, *, windows=Windows, what=scenarios, folder=FOLDER, server=None,
         managers=tuple(MANAGERS), kinds_of=lambda platform: [platform]):
    """"kinds_of" says what another platform than Linux is checked as ("...-not-allowed": make_test)"""
    ap = arguments(doc.splitlines()[0])
    ap.add_argument('--platform', choices=('linux', 'windows', 'mac'), default=PLATFORM,
                    help='what the engine is made for (default: this computer)')
    ap.add_argument('--wm', action='append', choices=sorted(managers), metavar='NAME',
                    help='on Linux, only with this window manager (may be given more than once): %s' %
                    ', '.join(managers))
    ap.add_argument('--peer', help='the other program for Windows or macOS, built before')
    ap.add_argument('--record', action='store_true', help='write down what comes instead of comparing it')
    ap.add_argument('--folder', default=os.path.join(HERE, folder),
                    help='where what is expected is written down (default: tools/ci/%s)' % folder)
    args = ap.parse_args(argv)
    linux = args.platform == 'linux'
    kinds = ['linux-' + name for name in args.wm or managers] if linux else kinds_of(args.platform)
    status = 0
    for kind in kinds:
        manager = kind.partition('-')[2]
        if linux and MANAGERS[manager] is not None and shutil.which(MANAGERS[manager][0]) is None:
            raise SystemExit('%s is not installed' % manager)
        record = {} if args.record else None
        other = also(kind, args.engine)
        # (only an engine for Linux has a screen of its own)
        parts = PARTS if linux and not args.only else 1
        runs = []
        for part in range(parts):
            test, words = make_test(args.platform, os.path.abspath(args.engine), args.peer, manager, server)
            runs.append(run(test, checks(args.platform, kind, words, record, part, parts, windows=windows, what=what,
                                         folder=args.folder, other=other), args.only))
        print('With %s:' % kind, flush=True)
        status |= report(together(runs), args.log and args.log.replace('.log', '-%s.log' % kind))
        if record:
            # (with GTK 3, only what was asked for: the file has what is not the same)
            known = known_of(other or kind, args.folder) if args.only is not None or other else {}
            known.update({name: lines for name, lines in record.items()
                          if not other or lines != known_of(kind, args.folder).get(name)})
            input_check.write_expected(other or kind, {name: known[name] for name, _ in what(kind) if name in known},
                                       args.folder, folder)
    return status


if __name__ == '__main__':
    sys.exit(main())
