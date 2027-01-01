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

"""Check on Linux which GTK an engine runs with, and what comes of it.

  python3 tools/ci/linux_gtk_check.py --engine FILE [--gtk 2|3] [--log FILE]

The engine is linked to no GTK: it loads one as it opens the screen, GTK 2 or,
in the GTK 3 build (BUILDING.md, "The GTK 3 build"), GTK 3. A standalone
engine shows a window with a control of each kind that the desktop's theme
draws (tools/ci/linux-gtk-check.livecodescript) on an Xvfb screen of its own,
in a session without a D-Bus bus, and then

  * the libraries in its memory are those of the GTK it is built for (--gtk;
    what the engine's file names when it is left out), and none are the
    other's: a process with both ends in GTK's own fatal error;
  * GTK, GDK and GLib wrote no warning to its stderr;
  * no session bus was started for it: GTK 3 starts one for the desktop's
    accessibility service, and Chromium then found a keyring, whose window
    for a new password held up the browser's pages;
  * the programs it starts are given the variables that it was given itself,
    also those that GDK 3 reads and the engine keeps from it (GIVEN): with one
    that some set for the programs of a Wayland desktop, the engine did not
    start;
  * its window has the visual and the colormap of the screen, where nothing
    composites the windows: GDK 3 has a "system visual" of its own choice, and
    what another library puts into the window (a browser's) then was refused
    by the X server;
  * where something does, it has the display's first visual with alpha, which
    metacity gives the frames: with GDK 3's choice a window that was maximized
    there was black where it had grown;
  * it quits with exit status 0.

It is started once more on a desktop whose settings change while it runs:

  * it has the font of the desktop's settings, then the new one, and with
    GTK 3 the colours of the new theme (a theme of GTK 2 is in a package that
    need not be there);
  * they are there about as fast as any property is: GTK 3 works them out each
    time, the engine asks for them for each piece of text that it draws, and
    it drew five times as slowly.

And once more with memory in which nothing is left of what was freed (FREED):

  * the program goes on after a dialog of the desktop's own was closed with the
    Return key. The engine then still had what was to be drawn in the windows of
    that, which were gone, and asked one that was no longer there which stack it
    was. With GTK 2 a program ended at that now and then;
  * the parts of the dialogs are drawings in one window, as in every program that
    uses GTK. The engine asked which of its stacks a part was the window of, and
    GDK made a window of the display's of each part it was asked about: with GTK 3
    the names in the file dialogs' list of places were drawn over themselves;
  * they open with an XDG_DATA_DIRS that leaves out the system's own folders, as
    a user has it who adds one to a variable that was not set. GTK 3 found no
    types of files there, and ended the program.

And once more for a name that is typed into the dialog to save a file, fast:

  * the dialog has every letter of it. The engine takes what the display has for
    its windows ten times a second while a dialog is open. It took key presses
    that were the dialog's too, one in some 400, and dropped them.

And once more for a path that is typed into the dialogs for a file, for files and
for a folder as soon as they are open, where a user has had them show their field
for names before:

  * they give that path. GTK 2 shows the files used last then, without that field,
    takes what is typed and closes the dialog, but has no path to give, and the
    script got an empty one.

And once more with a window manager (openbox), for a window that a user makes
smaller with the mouse, by its corner:

  * the stack has a new size again and again while the mouse moves. GDK 3 promises
    the window manager an answer for each size, once the window is drawn in it, and
    gives it when GDK draws. The engine draws its windows itself, and the display
    asks for no drawing where a window gets smaller. So the window stood still:
    here until the button was let go, with GNOME's and Xfce's window managers for
    up to a second, and with KDE's for good.

And once more for files whose names are no text in the encoding of the system, as from
an old disk or a .zip made elsewhere:

  * a script gets each file that is chosen, with a mark in place of what is no letter, as
    "the files" has it. The program ended when one was among those of "answer files", and
    "answer file" said that the user had cancelled;
  * an empty type among the types of files is left out. The program could end.

The GTK 3 build puts a field, a slider and an option menu together from the
parts of GTK 3's themes, which are not cut as GTK 2's were. So its engine is
started again in each theme that is in GTK 3 itself, light, dark and of high
contrast, and in one with what the themes of KDE, Xubuntu and others have and
those do not (OTHERS), for a picture of a card whose colour is no theme's:

  * a field, a list, a field of its own colour and a combo box are filled up
    to the line around them: a strip of the card showed between the two;
  * a field that is not opaque has the line, and the card inside it;
  * a disabled field is about as light as an enabled one: in KDE's light theme
    it was almost black;
  * a check box and a radio button that are off are seen: themes whose box is a
    picture had none;
  * a scrollbar's thumb is not cut off at its sides, and a pair of small arrows
    has both: in KDE's theme neither was so;
  * a disabled scrollbar has its thumb, fainter than an enabled one's: it had
    none in most themes, so where it was could not be seen;
  * a slider has its knob, enabled or not: a disabled one had only its track;
  * a slider that is lower than the theme's has all of its knob, in its middle:
    the bottom was cut off;
  * the arrow of a disabled option menu is fainter than an enabled one's;
  * an option menu is a button, where a theme makes a combo box's another.

(What the GTK 2 build draws is compared with the newest release, pixel by
pixel: tools/ci/drawing_diff.py.) With --log, the pictures are written beside
that file.

Needs Xvfb, xdotool, xsettingsd for the desktop's settings, xwininfo for the
window's visual and openbox for the window that is resized (without one of them
that part is left out), and dbus-launch
(Debian's and Ubuntu's dbus-x11) for the bus: a machine without it can start
none. Exit status 0 when every check passed, 1 otherwise.
"""

import argparse
import ctypes
import ctypes.util
import glob
import os
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..', 'oxt'))
from dialog_owner_check import Dialogs  # noqa: E402
from drawing_diff import read_png  # noqa: E402
from grab_menu_check import read_lines, start_xvfb, wait_for, x  # noqa: E402
import package  # noqa: E402

SCRIPT = os.path.join(HERE, 'linux-gtk-check.livecodescript')
CONTROLS = 10
# What only one GTK's process has
LIBRARIES = {2: ('libgtk-x11-2.0.so', 'libgdk-x11-2.0.so'), 3: ('libgtk-3.so', 'libgdk-3.so')}
# What every version of the engine has had GTK 2 say, as it draws a spin box,
# and with a newer GLib (Ubuntu 24.04's) as it ends on a desktop with settings
KNOWN = ('GtkSpinButton: setting an adjustment with non-zero page size is deprecated',
         'Attempting to freeze the notification queue for object GtkSettings',
         'Attempting to thaw the notification queue for object GtkSettings')
# What a user can have in the environment for the other programs of the desktop
GIVEN = {'GDK_BACKEND': 'wayland', 'GDK_SCALE': '1', 'XDG_DATA_DIRS': ':/opt/oxt-check/share'}
# With these a program that uses what it has freed ends at once: glibc writes
# something else over it, and GLib leaves its small pieces to glibc
FREED = {'MALLOC_PERTURB_': '165', 'G_SLICE': 'always-malloc'}
# The dialogs that are opened then, one after another
DIALOGS = ('file', 'folder', 'color')
# With this GLib keeps a program's settings in a file of the home folder
WITH_NAMES = {'GSETTINGS_BACKEND': 'keyfile'}
# The files for "files", the first of which is in the folder for "one" too: in the system's
# bytes, and as a script gets their names
FILES = ((b'caf\xe9.txt', 'caf\ufffd.txt'), (b'plain.txt', 'plain.txt'), (b'\xc3\xa9t\xc3\xa9.txt', '\xe9t\xe9.txt'))
# The keys that take all files in a dialog, and close it
CHOOSE_ALL = ['key', 'ctrl+a', 'key', 'Return']
# How many windows of the display's are inside one: GTK's own, which the keyboard
# goes to
WINDOWS_INSIDE = 1
# How many letters are typed into one, in names of this length (a file's name has
# 255 at the most)
TYPED, TYPED_AT_ONCE = 3000, 250
# The variables that the shell sets which runs a command
SHELLS_OWN = ('_', 'PWD', 'OLDPWD', 'SHLVL')
# The themes that are in GTK 3 itself: every machine that has it has them
THEMES = ('Adwaita', 'Adwaita:dark', 'HighContrast')
# One more, for what other themes have: a colour with alpha for a disabled field
# (KDE's Breeze), a picture for a box that is off (Arc, Materia and most others),
# a button of its own colour beside a combo box's field, a thumb that reaches out
# over a scrollbar's track, and scrollbars with no arrows to see (all Breeze's)
OTHERS = 'OXT-Check-Others'
PICTURE_COLOUR, COMBO_COLOUR = (32, 64, 160), (200, 48, 32)
OTHERS_CSS = '''\
@import url("resource:///org/gtk/libgtk/theme/Adwaita/gtk-contained.css");
@define-color insensitive_base_color rgba(0, 0, 0, 0.35);
check, radio { background: none; border-color: transparent; box-shadow: none;
  -gtk-icon-shadow: none; -gtk-icon-source: linear-gradient(rgb%s, rgb%s); }
combobox > box > button.combo:not(:only-child) { background: rgb%s; }
scrollbar trough { margin: 0 4px; }
scrollbar slider { min-width: 6px; margin: -6px -9px; border: 5px solid transparent; }
scrollbar button { color: transparent; -gtk-icon-source: none; }
''' % (PICTURE_COLOUR, PICTURE_COLOUR, COMBO_COLOUR)
# The colour of the card in the pictures (kCardColour of the script)
CARD = (62, 171, 91)
# What the desktop is set to while an engine runs, one after another: the font,
# its size, and the theme (of those in GTK 3)
DESKTOPS = (('DejaVu Sans', 11, 'Adwaita'), ('DejaVu Serif', 16, 'Adwaita'), ('DejaVu Serif', 16, 'HighContrast'),
            ('DejaVu Sans', 11, 'Adwaita'))
# How many times as long the theme's font and colours may take as properties
# that no theme has a say in (it is 3, and was 300)
SLOWER = 30
# How many times the mouse is moved that drags a window's corner
MOVES = 40


def log(msg=''):
    print(msg, flush=True)


def loaded_libraries(maps):
    """The names of the files in a /proc/PID/maps."""
    return set(os.path.basename(line.split(None, 5)[5]) for line in maps.splitlines()
               if len(line.split(None, 5)) == 6 and '/' in line)


def library_checks(names, gtk):
    """The checks of the files in the engine's memory, as (ok, what, detail)."""
    results = []
    for soname in LIBRARIES[gtk]:
        results.append((any(n.startswith(soname) for n in names), 'the engine has %s' % soname, 'it is not loaded'))
    other = sorted(n for n in names if n.startswith(LIBRARIES[5 - gtk]))
    results.append((not other, 'and nothing of GTK %d' % (5 - gtk), ', '.join(other)))
    return results


def warnings(text):
    """The lines of GTK's libraries in what the engine wrote to stderr."""
    return [line for line in text.splitlines() if re.search(r'\b(WARNING|CRITICAL|ERROR) \*\*', line)
            and not any(known in line for known in KNOWN)]


def environment_check(given, lines):
    """The check of the ENV lines against the variables the engine was given."""
    seen = dict(line[4:].split('=', 1) for line in lines if line.startswith('ENV ') and '=' in line)
    changed = ['%s was %s, and is %s' % (name, given.get(name, '(not there)'), seen.get(name, '(not there)'))
               for name in sorted(set(given) | set(seen))
               if name not in SHELLS_OWN and given.get(name) != seen.get(name)]
    return (bool(seen) and not changed, 'the programs it starts have its environment', '; '.join(changed) or 'no ENV lines')


def visual_check(screen, window):
    """The check of the window's visual and colormap against the screen's, in
    what xwininfo said of each."""
    seen = [tuple(re.findall(r'^\s*(?:Visual|Colormap): (0x[0-9a-f]+)', said, re.M)) for said in (screen, window)]
    return (len(seen[0]) == 2 and seen[0] == seen[1], "its window has the screen's visual and colormap",
            'the screen has %s, the window %s' % tuple(' and '.join(s) or 'none' for s in seen))


class Compositor:
    """What a program that composites the windows is to the others: the owner of
    a selection (_NET_WM_CM_S0). Here it does no more than that, and knows which
    visual the display's first one with alpha is."""

    class Visual(ctypes.Structure):
        _fields_ = [('visual', ctypes.c_void_p), ('visualid', ctypes.c_ulong), ('screen', ctypes.c_int),
                    ('depth', ctypes.c_int), ('kind', ctypes.c_int), ('masks', ctypes.c_ulong * 3),
                    ('colormap_size', ctypes.c_int), ('bits_per_rgb', ctypes.c_int)]

    TRUE_COLOR = 4

    def __init__(self, display):
        self.x = ctypes.CDLL(ctypes.util.find_library('X11') or 'libX11.so.6')
        self.x.XOpenDisplay.restype = ctypes.c_void_p
        for name in ('XDefaultRootWindow', 'XCreateSimpleWindow', 'XInternAtom'):
            getattr(self.x, name).restype = ctypes.c_ulong
        self.display = ctypes.c_void_p(self.x.XOpenDisplay(display.encode()))
        if not self.display:
            raise RuntimeError('the display %s did not open' % display)
        number = ctypes.c_ulong
        window = self.x.XCreateSimpleWindow(self.display, number(self.x.XDefaultRootWindow(self.display)),
                                            -9, -9, 1, 1, 0, number(0), number(0))
        self.x.XSetSelectionOwner(self.display, number(self.x.XInternAtom(self.display, b'_NET_WM_CM_S0', 0)),
                                  number(window), number(0))
        found = self.Visual()
        self.alpha = (found.visualid if self.x.XMatchVisualInfo(self.display, 0, 32, self.TRUE_COLOR, ctypes.byref(found))
                      else None)
        self.x.XSync(self.display, 0)

    def close(self):
        self.x.XCloseDisplay(self.display)


def xwininfo(display, *args):
    return subprocess.run(['xwininfo', '-display', display] + list(args), stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, timeout=30).stdout.decode('utf-8', 'replace')


def xprop(display, *args):
    return subprocess.run(['xprop', '-display', display] + list(args), stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, timeout=30).stdout.decode('utf-8', 'replace')


def frame_corner(window, frame):
    """Where a user takes hold of a window to resize it: the lower right corner of
    its frame, from what xwininfo said of it and xprop of _NET_FRAME_EXTENTS."""
    at = [int(re.search(r'^\s*%s:\s*(-?\d+)' % name, window, re.M).group(1))
          for name in ('Absolute upper-left X', 'Absolute upper-left Y', 'Width', 'Height')]
    sides = re.search(r'= (\d+), (\d+), (\d+), (\d+)', frame)
    right, bottom = (int(sides.group(2)), int(sides.group(4))) if sides else (0, 0)
    return at[0] + at[2] + right - 2, at[1] + at[3] + bottom - 2


def stop_bus(files):
    """Stops the session buses that were started for the check."""
    for path in files:
        with open(path) as f:
            m = re.search(r'^DBUS_SESSION_BUS_PID=(\d+)$', f.read(), re.M)
        if m:
            try:
                os.kill(int(m.group(1)), signal.SIGTERM)
            except OSError:
                pass


class Picture:
    """A picture of the card, with the rects of its controls by their names."""

    def __init__(self, width, height, rgba, rects):
        self.width, self.height, self.rgba, self.rects = width, height, rgba, rects

    def at(self, x, y):
        p = (y * self.width + x) * 4
        return tuple(self.rgba[p:p + 3])

    def is_card(self, x, y):
        return max(abs(a - b) for a, b in zip(self.at(x, y), CARD)) <= 12

    def luminance(self, x, y):
        red, green, blue = self.at(x, y)
        return (299 * red + 587 * green + 114 * blue) / 1000.0


def read_rects(lines):
    """The rects of the RECT lines, by the names of the controls."""
    rects = {}
    for line in lines:
        m = re.match(r'RECT "(.*)" (-?\d+),(-?\d+),(-?\d+),(-?\d+)$', line)
        if m:
            rects[m.group(1)] = tuple(int(n) for n in m.groups()[1:])
    return rects


def card_inside(picture, name, depth=14):
    """How many points of the card show inside a field's frame: for each side
    where there are any, of the first ones from the middle of that side in."""
    left, top, right, bottom = picture.rects[name]
    x, y = (left + right) // 2, (top + bottom) // 2
    sides = {'left': [(left + i, y) for i in range(depth)], 'right': [(right - 1 - i, y) for i in range(depth)],
             'top': [(x, top + i) for i in range(depth)], 'bottom': [(x, bottom - 1 - i) for i in range(depth)]}
    inside = {}
    for side, points in sides.items():
        card = [picture.is_card(*point) for point in points]
        # A theme's line need not be at the edge
        frame = card.index(False) if False in card else 0
        if True in card[frame:]:
            inside[side] = card[frame:].count(True)
    return inside


def knob_and_track(picture, name):
    """How thick a slider is at its thickest, and most of its length."""
    left, top, right, bottom = picture.rects[name]
    drawn = [[not picture.is_card(x, y) for y in range(top, bottom)] for x in range(left, right)]
    if bottom - top > right - left:
        drawn = zip(*drawn)
    thick = sorted(sum(line) for line in drawn)
    return thick[-1], thick[len(thick) // 2]


def off_center(picture, name):
    """How far a slider's knob is from the middle of it, and its track: how much more
    of the card shows on one side of each than on the other."""
    left, top, right, bottom = picture.rects[name]
    drawn = [[not picture.is_card(x, y) for y in range(top, bottom)] for x in range(left, right)]
    if bottom - top > right - left:
        drawn = zip(*drawn)
    lines = sorted((list(line) for line in drawn if True in line), key=sum)
    return [abs(line.index(True) - line[::-1].index(True)) for line in (lines[-1], lines[len(lines) // 2])] if lines else []


def arrow_contrast(picture, name):
    """The most that a point of a menu's arrow differs from the button's face,
    in luminance (0 to 255)."""
    left, top, right, bottom = picture.rects[name]
    face = picture.luminance(left + 8, (top + bottom) // 2)
    return max(abs(picture.luminance(x, y) - face)
               for x in range(right - 20, right - 4) for y in range(top + 5, bottom - 5))


def differs(one, other, by=48):
    """Whether two colours are not nearly the same."""
    return max(abs(a - b) for a, b in zip(one, other)) >= by


def points_drawn(picture, rect, on=None):
    """How many points in a rect are not of the colour that they are on: the
    card's, or another."""
    left, top, right, bottom = rect
    return sum(differs(picture.at(x, y), on or CARD) for x in range(left, right) for y in range(top, bottom))


def arrows_drawn(picture, name):
    """How many points the upper and the lower arrow of a pair have."""
    left, top, right, bottom = picture.rects[name]
    middle = (top + bottom) // 2
    return [points_drawn(picture, (left + 4, y + 3, right - 4, y + (bottom - top) // 2 - 3), picture.at(left + 3, y + 5))
            for y in (top, middle)]


def thumb_sides(picture, name):
    """How many points of a scrollbar's track show at the left and at the right
    of its thumb, which is in its upper half."""
    left, top, right, bottom = picture.rects[name]
    y, below = top + (bottom - top) // 4, bottom - 6
    thumb = [differs(picture.at(x, y), picture.at(x, below), 8) for x in range(left, right)]
    return [side.index(True) for side in (thumb, thumb[::-1])] if True in thumb else []


def thumb_contrast(picture, name):
    """The most that a scrollbar's thumb, which is in its upper half, differs from
    its track, in luminance (0 to 255)."""
    left, top, right, bottom = picture.rects[name]
    y, below = top + (bottom - top) // 4, bottom - 6
    return max(abs(picture.luminance(x, y) - picture.luminance(x, below)) for x in range(left, right))


def others_checks(picture):
    """The checks of a picture in the theme OTHERS."""
    (left, top, _, bottom), (_, high, right, low) = picture.rects['Menu true'], picture.rects['Combo']
    menu, combo = picture.at(left + 8, (top + bottom) // 2), picture.at(right - 4, (high + low) // 2)
    return [(differs(menu, COMBO_COLOUR) and not differs(combo, COMBO_COLOUR),
             "an option menu is a button, and not the one beside a combo box's field",
             'its colour is %s, and that of the button in the combo box %s' % (menu, combo))]


def fields_check(lines):
    """The check of the INSIDE lines, of fields on a card in the theme's colour."""
    inside = dict((line.split()[1], [int(n) for n in line.split()[2].split(',')])
                  for line in lines if re.match(r'INSIDE \w+ \d+,\d+,\d+$', line))
    enabled, disabled = inside.get('Enabled'), inside.get('Disabled')
    return (bool(enabled and disabled) and not differs(enabled, disabled, 64),
            'a disabled field is about as light as an enabled one', 'it is %s, and an enabled one %s' % (disabled, enabled))


def look_checks(picture):
    """The checks of a picture of the card, as (ok, what, detail)."""
    results = []
    for name, what in (('Field', 'a field'), ('Coloured', 'a field of its own colour'), ('List', 'a list'),
                       ('Combo', 'a combo box')):
        inside = card_inside(picture, name)
        results.append((not inside, '%s is filled up to its frame' % what, 'the card shows inside it, '
                        + ', '.join('%d points at the %s' % (inside[side], side) for side in sorted(inside))))
    inside = card_inside(picture, 'Clear')
    results.append((len(inside) == 4 and min(inside.values()) < 14, 'a field that is not opaque is a frame around the card',
                    'points of the card inside it: %s' % inside))
    for name, what in (('Box', 'a check box'), ('Dot', 'a radio button')):
        points = points_drawn(picture, picture.rects[name])
        results.append((points >= 20, '%s that is off is seen' % what, 'it has %d points' % points))
    arrows = arrows_drawn(picture, 'Arrows')
    results.append((min(arrows) >= 4, 'a pair of small arrows has both', 'they have %d and %d points' % tuple(arrows)))
    sides = thumb_sides(picture, 'Bar')
    results.append((bool(sides) and min(sides) >= 1, "a scrollbar's thumb is not cut off at its sides",
                    'points of the track at its sides: %s' % (sides or 'there is no thumb')))
    enabled, disabled = thumb_contrast(picture, 'Bar'), thumb_contrast(picture, 'Bar off')
    results.append((disabled >= 16 and (disabled <= 0.75 * enabled or not enabled),
                    "a disabled scrollbar's thumb is seen, and is fainter than an enabled one's",
                    'they differ from the track by %d and %d' % (disabled, enabled)))
    for name in ('Slider true', 'Slider false', 'Upright true', 'Upright false'):
        knob, track = knob_and_track(picture, name)
        what = '%s slider%s has its knob' % ('an enabled' if name.endswith('true') else 'a disabled',
                                             ' that stands' if name.startswith('Upright') else '')
        results.append((track > 0 and knob >= track + 8, what, 'it is %d points thick, and its track %d' % (knob, track)))
    for name, what in (('Low', 'a low slider'), ('Lower', 'a lower slider'), ('Narrow', 'a narrow slider that stands')):
        knob, track = knob_and_track(picture, name)
        off = off_center(picture, name)
        results.append((track > 0 and knob >= track + 8 and max(off) <= 1, '%s has all of its knob' % what,
                        'it is %d points thick, and its track %d; from the middle: %s' % (knob, track, off)))
    enabled, disabled = arrow_contrast(picture, 'Menu true'), arrow_contrast(picture, 'Menu false')
    results.append((enabled >= 48 and 16 <= disabled <= 0.75 * enabled,
                    "the arrow of a disabled option menu is fainter than an enabled one's",
                    'they differ from the button by %d and %d' % (disabled, enabled)))
    return results


def looks_of(lines):
    """What the LOOKS lines have, in their order: (font, size, [colour, ...])."""
    looks = [line[6:].split('|') for line in lines if line.startswith('LOOKS ')]
    return [(font, int(size), colours) for font, size, *colours in looks]


def bars_of(lines):
    """What the BAR lines have, in their order: how wide a new field's scrollbar is."""
    return [int(line.split()[1]) for line in lines if line.startswith('BAR ')]


def follow_checks(seen, gtk):
    """The checks of what an engine has seen of the desktop's settings: seen
    has what looks_of() gave last with each of DESKTOPS."""
    results = []
    for (font, points, theme), looks in zip(DESKTOPS, seen):
        # (GTK's points are 96ths of an inch in the engine)
        want = (font, points * 96 // 72)
        results.append((looks is not None and looks[:2] == want, 'it has the font %s %d of the desktop' % (font, points),
                        'it has %s' % (looks,)))
    if gtk == 3 and None not in seen:
        colours = [looks[2] for looks in seen]
        results.append((colours[0] == colours[1] != colours[2], 'and the colours of the new theme', '%s' % colours))
        results.append((colours[3] == colours[0], 'and those of the first one when it is back', '%s' % colours))
    return results


def times_check(lines):
    """The check of the TIMES line."""
    times = [[int(n) for n in line.split()[1:]] for line in lines if line.startswith('TIMES ')]
    ok = len(times) == 1 and times[0][1] <= SLOWER * max(times[0][0], 1)
    return (ok, "the theme's font and colours are there about as fast as any property",
            'microseconds for four others, and for these: %s' % times)


class Desktop:
    """The settings of a desktop, as GNOME's daemon for them gives them to every
    program on the screen (XSETTINGS)."""

    def __init__(self, display, work, procs, settings):
        self.file = os.path.join(work, 'xsettingsd.conf')
        self.write(*settings)
        with open(os.path.join(work, 'xsettingsd.txt'), 'wb') as said:
            self.proc = subprocess.Popen([shutil.which('xsettingsd'), '-c', self.file], stdout=said, stderr=said,
                                         env=dict(os.environ, DISPLAY=display))
        procs.append(self.proc)

    def write(self, font, points, theme):
        with open(self.file, 'w') as f:
            f.write('Gtk/FontName "%s %d"\nNet/ThemeName "%s"\n' % (font, points, theme))

    def change(self, *settings):
        self.write(*settings)
        self.proc.send_signal(signal.SIGHUP)


def wait_until(done, seconds=10):
    deadline = time.time() + seconds
    while time.time() < deadline:
        if done():
            return True
        time.sleep(0.05)
    return False


def start_engine(engine, work, procs, more=(), before=None):
    """Starts the engine with the script on a screen of its own, and puts both
    first in procs: its environment, and the file that its lines go to. What
    is to be there before it is started by before(display)."""
    xvfb, display = start_xvfb()
    procs.insert(0, xvfb)
    lines_file = os.path.join(work, 'lines.txt')
    home = os.path.join(work, 'home')
    runtime = os.path.join(work, 'runtime')
    os.makedirs(home)
    os.makedirs(runtime, 0o700)
    # (not the variables this was started with: they may say where there
    # is a bus, and what differs is printed)
    env = dict((name, os.environ[name]) for name in ('PATH', 'LD_LIBRARY_PATH') if name in os.environ)
    env.update(DISPLAY=display, HOME=home, XDG_RUNTIME_DIR=runtime, LANG='C.UTF-8', OXT_GTK_CHECK_LOG=lines_file)
    env.update(more)
    if before:
        before(display)
    with open(os.path.join(work, 'stderr.txt'), 'wb') as err:
        procs.insert(0, subprocess.Popen([engine, SCRIPT], env=env, cwd=work, stdout=subprocess.DEVNULL, stderr=err))
    return env, lines_file


def end(procs, work):
    for proc in procs:
        if proc.poll() is None:
            proc.kill()
            proc.wait()
    shutil.rmtree(work, ignore_errors=True)


def write_theme(home, name, css):
    """Puts a theme for GTK 3 where a user has theirs."""
    folder = os.path.join(home, '.themes', name, 'gtk-3.0')
    os.makedirs(folder)
    with open(os.path.join(folder, 'gtk.css'), 'w', encoding='utf-8') as f:
        f.write(css)


def run_look(engine, theme, keep=None):
    """The checks of how the controls look in a theme. keep: the file that the
    picture is copied to."""
    work = tempfile.mkdtemp(prefix='oxt-linux-gtk-look-')
    procs = []
    results = []
    try:
        path = os.path.join(work, 'look.png')
        _, lines_file = start_engine(engine, work, procs, {'GTK_THEME': theme, 'OXT_GTK_CHECK_PICTURE': path},
                                     lambda display: write_theme(os.path.join(work, 'home'), OTHERS, OTHERS_CSS))
        ready = wait_for(lines_file, 'READY', procs[0]) and os.path.isfile(path)
        results.append((ready, 'the engine made its picture', 'its lines were %s (exit code %s)'
                        % (read_lines(lines_file)[:3], procs[0].poll())))
        if ready:
            if keep:
                shutil.copyfile(path, keep)
            with open(path, 'rb') as f:
                picture = Picture(*read_png(f.read()), rects=read_rects(read_lines(lines_file)))
            results.append(fields_check(read_lines(lines_file)))
            results.extend(look_checks(picture) + (others_checks(picture) if theme == OTHERS else []))
        with open(os.path.join(work, 'stderr.txt'), encoding='utf-8', errors='replace') as f:
            said = warnings(f.read())
        results.append((not said, 'GTK wrote no warnings', ' | '.join(said)[:2000]))
    except RuntimeError as e:
        results.append((False, 'the run', str(e)))
    finally:
        end(procs, work)
    return [(ok, '%s: %s' % (theme, what), detail) for ok, what, detail in results]


def run_new_bar(engine, settings):
    """How wide a new field's scrollbar is in an engine that starts on a desktop with
    these settings. None if it does not say so."""
    work = tempfile.mkdtemp(prefix='oxt-linux-gtk-bar-')
    procs = []
    try:
        _, lines_file = start_engine(engine, work, procs, {'OXT_GTK_CHECK_FOLLOW': '1'},
                                     lambda display: Desktop(display, work, procs, settings))
        wait_until(lambda: bars_of(read_lines(lines_file)))
        return (bars_of(read_lines(lines_file)) or [None])[-1]
    finally:
        end(procs, work)


def run_follow(engine, gtk):
    """The checks on a desktop whose settings change."""
    work = tempfile.mkdtemp(prefix='oxt-linux-gtk-follow-')
    procs = []
    results = []
    desktop = []
    try:
        _, lines_file = start_engine(engine, work, procs, {'OXT_GTK_CHECK_FOLLOW': '1'},
                                     lambda display: desktop.append(Desktop(display, work, procs, DESKTOPS[0])))
        proc = procs[0]
        ready = wait_for(lines_file, 'READY', proc)
        results.append((ready, 'the engine showed its window', 'its lines were %s (exit code %s)'
                        % (read_lines(lines_file)[:3], proc.poll())))
        if ready:
            results.append(times_check(read_lines(lines_file)))
            seen = []
            bars = []
            for settings in DESKTOPS:
                if seen:
                    desktop[0].change(*settings)
                # (a theme and a font that change together come one by one)
                known = len(seen) and len(looks_of(read_lines(lines_file)))
                wait_until(lambda: len(looks_of(read_lines(lines_file))) > known)
                time.sleep(0.3)
                looks = looks_of(read_lines(lines_file))
                seen.append(looks[-1] if looks else None)
                bars.append((bars_of(read_lines(lines_file)) or [None])[-1])
            results.extend(follow_checks(seen, gtk))
            wanted = [run_new_bar(engine, settings) for settings in DESKTOPS[1:3]]
            results.append((bars[1:3] == wanted != [None, None], "a new field's scrollbar is as wide as the theme's",
                            'it is %s wide, and %s in an engine that starts with these themes' % (bars[1:3], wanted)))
            with open(lines_file + '.quit', 'w'):
                pass
            wait_until(lambda: proc.poll() is not None, 15)
            results.append((proc.poll() == 0, 'it quits', 'exit code %s' % proc.poll()))
        with open(os.path.join(work, 'stderr.txt'), encoding='utf-8', errors='replace') as f:
            said = warnings(f.read())
        results.append((not said, 'GTK wrote no warnings', ' | '.join(said)[:2000]))
    except RuntimeError as e:
        results.append((False, 'the run', str(e)))
    finally:
        end(procs, work)
    return [(ok, "the desktop's settings: %s" % what, detail) for ok, what, detail in results]


def run_dialogs(engine):
    """The checks of a program whose dialogs a user closes with the Return key."""
    work = tempfile.mkdtemp(prefix='oxt-linux-gtk-dialogs-')
    procs = []
    results = []
    screen = None
    try:
        # (GTK keeps a list of the files that were chosen in there)
        env, lines_file = start_engine(engine, work, procs,
                                       dict(FREED, OXT_GTK_CHECK_DIALOGS=','.join(DIALOGS),
                                            XDG_DATA_DIRS=GIVEN['XDG_DATA_DIRS']),
                                       lambda display: os.makedirs(os.path.join(work, 'home', '.local', 'share')))
        proc = procs[0]
        if wait_for(lines_file, 'READY', proc):
            screen = Dialogs(env['DISPLAY'])
            closed = set()
            inside = []
            for _ in DIALOGS:
                def new():
                    # (nothing else here belongs to another window)
                    return [w for w in screen.windows() if w not in closed and screen.owner(w)]
                wait_until(lambda: new() or proc.poll() is not None)
                # (it draws itself, and is there for a user to close)
                time.sleep(0.5)
                for window in new():
                    closed.add(window)
                    inside.append(len(screen.windows(window)))
                    x(['xdotool', 'windowfocus', str(window), 'key', 'Return'], env)
            results.append((inside == [WINDOWS_INSIDE] * len(DIALOGS), 'they are drawn in one window each',
                            'inside those for %s are %s windows' % (', '.join(DIALOGS), inside)))
        wait_until(lambda: proc.poll() is not None, 15)
        closed = [line.split()[1] for line in read_lines(lines_file) if line.startswith('CLOSED ')]
        results.append((closed == list(DIALOGS) and proc.poll() == 0, 'the program goes on after each is closed',
                        'it went on after %s, and its exit code is %s' % (closed or 'none', proc.poll())))
        with open(os.path.join(work, 'stderr.txt'), encoding='utf-8', errors='replace') as f:
            said = warnings(f.read())
        results.append((not said, 'GTK wrote no warnings', ' | '.join(said)[:2000]))
    except RuntimeError as e:
        results.append((False, 'the run', str(e)))
    finally:
        if screen is not None:
            screen.close()
        end(procs, work)
    return [(ok, "the desktop's dialogs: %s" % what, detail) for ok, what, detail in results]


def write_with_names(home):
    """Has GTK's dialogs for files show their field for names, as they do once a user
    has asked for it, and the files used last, as they do in any case. GTK 2 keeps
    this in a file of its own, and GTK 3 in GSettings (WITH_NAMES)."""
    for name, text in (('gtk-2.0/gtkfilechooser.ini', '[Filechooser Settings]\nLocationMode=filename-entry\n'
                                                      'StartupMode=recent\n'),
                       ('glib-2.0/settings/keyfile', "[org/gtk/settings/file-chooser]\n"
                                                     "location-mode='filename-entry'\nstartup-mode='recent'\n")):
        path = os.path.join(home, '.config', name)
        os.makedirs(os.path.dirname(path))
        with open(path, 'w', encoding='utf-8') as f:
            f.write(text)


def paths_check(wanted, lines):
    """The check of the dialogs that a path is typed into: wanted are those paths,
    lines is the script's log."""
    came = [line[len('PATH '):] for line in lines if line.startswith('PATH ')]
    return (came == ['%s|' % path for path in wanted], 'they give the path that is typed',
            'these were typed: %s, and these came, as it|the result: %s' % (wanted, came))


def run_paths(engine):
    """The check of the dialogs for a file, for files and for a folder, with a user who
    types a path as soon as they open."""
    work = tempfile.mkdtemp(prefix='oxt-linux-gtk-paths-')
    home = os.path.join(work, 'home')
    procs = []
    results = []
    screen = None
    dialogs = (('path', os.path.join(work, 'one.txt'), os.path.join(work, 'one.txt')),
               ('paths', '~/two.txt', os.path.join(home, 'two.txt')),
               ('place', os.path.join(work, 'three'), os.path.join(work, 'three')))

    def prepare(display):
        write_with_names(home)
        os.makedirs(os.path.join(home, '.local', 'share'))
        os.makedirs(os.path.join(work, 'three'))
        for path in (os.path.join(work, 'one.txt'), os.path.join(home, 'two.txt')):
            open(path, 'w').close()
    try:
        env, lines_file = start_engine(engine, work, procs,
                                       dict(WITH_NAMES, OXT_GTK_CHECK_DIALOGS=','.join(d[0] for d in dialogs)), prepare)
        proc = procs[0]
        if wait_for(lines_file, 'READY', proc):
            screen = Dialogs(env['DISPLAY'])
            closed = set()
            for n, (_, typed, _) in enumerate(dialogs):
                def new():
                    return [w for w in screen.windows() if w not in closed and screen.owner(w)]

                def came():
                    return proc.poll() is not None or sum(l.startswith('CLOSED ') for l in read_lines(lines_file)) > n
                wait_until(lambda: new() or proc.poll() is not None)
                time.sleep(0.5)
                windows = new()
                closed.update(windows)
                # (the last key closes the one that the others did not)
                for keys in (['type', '--delay', '40', typed], ['key', 'Return'], ['key', 'Escape']):
                    for window in windows:
                        x(['xdotool', 'windowfocus', str(window)] + keys, env)
                    if wait_until(came, 0.3 if keys[0] == 'type' else 5):
                        break
        wait_until(lambda: proc.poll() is not None, 15)
        results.append(paths_check([d[2] for d in dialogs], read_lines(lines_file)))
    except RuntimeError as e:
        results.append((False, 'the run', str(e)))
    finally:
        if screen is not None:
            screen.close()
        end(procs, work)
    return [(ok, 'the dialogs for files: %s' % what, detail) for ok, what, detail in results]


def letters_lost(wanted, got):
    """How many of the letters are not there. (A letter that is lost moves the
    others to the left, so the names are not compared letter by letter.)"""
    at = 0
    for letter in got:
        at = wanted.find(letter, at) + 1
        if at == 0:
            return len(wanted)
    return len(wanted) - len(got)


def run_typing(engine):
    """The checks of the dialog to save a file, with a user who types fast."""
    work = tempfile.mkdtemp(prefix='oxt-linux-gtk-typing-')
    procs = []
    results = []
    screen = None
    # (letters in an order of their own: two alike in a row tell nothing)
    letters = 'thequickbrownfxjmpsvlazydg'
    names = [''.join(letters[(at * 7 + n) % len(letters)] for at in range(TYPED_AT_ONCE))
             for n in range(TYPED // TYPED_AT_ONCE)]
    try:
        env, lines_file = start_engine(engine, work, procs, {'OXT_GTK_CHECK_DIALOGS': ','.join(['save'] * len(names))},
                                       lambda display: os.makedirs(os.path.join(work, 'home', '.local', 'share')))
        proc = procs[0]
        if wait_for(lines_file, 'READY', proc):
            screen = Dialogs(env['DISPLAY'])
            closed = set()
            for name in names:
                def new():
                    return [w for w in screen.windows() if w not in closed and screen.owner(w)]
                wait_until(lambda: new() or proc.poll() is not None)
                time.sleep(0.5)
                for window in new():
                    closed.add(window)
                    x(['xdotool', 'windowfocus', str(window), 'key', 'ctrl+a', 'type', '--delay', '4', name], env)
                    time.sleep(0.3)
                    x(['xdotool', 'key', 'Return'], env)
        wait_until(lambda: proc.poll() is not None, 15)
        got = [os.path.basename(line) for line in read_lines(lines_file) if line.startswith('SAVE ')]
        lost = [letters_lost(name, one) for name, one in zip(names, got)]
        results.append((len(got) == len(names) and not any(lost), 'it has every letter that is typed',
                        '%d of %d names came, and of the %d letters of each were lost: %s' %
                        (len(got), len(names), TYPED_AT_ONCE, lost)))
    except RuntimeError as e:
        results.append((False, 'the run', str(e)))
    finally:
        if screen is not None:
            screen.close()
        end(procs, work)
    return [(ok, 'the dialog to save a file: %s' % what, detail) for ok, what, detail in results]


def resize_check(lines, moved):
    """The check of a window that a user resizes: lines is the script's log as the
    mouse button is still down, moved how many times the mouse was moved."""
    sizes = [line.split()[1] for line in lines[lines.index('READY'):] if line.startswith('SIZE ')]
    # (a slow machine takes some of them together)
    return (len(set(sizes)) * 5 >= moved, 'it follows the mouse',
            'the mouse moved %d times, and the stack had these sizes meanwhile: %s' % (moved, sizes or 'none'))


def run_resize(engine):
    """The check of a window that a user makes smaller by its corner."""
    work = tempfile.mkdtemp(prefix='oxt-linux-gtk-resize-')
    procs = []
    results = []

    def manage(display):
        said = os.path.join(work, 'openbox.txt')

        def managed():
            # (a display that another is started beside can refuse the first who asks)
            if not procs or procs[-1].args[0] != 'openbox' or procs[-1].poll() is not None:
                with open(said, 'ab') as out:
                    procs.append(subprocess.Popen(['openbox', '--sm-disable'], stdout=out, stderr=out,
                                                  env=dict(os.environ, DISPLAY=display, HOME=work)))
            return 'window id' in xprop(display, '-root', '_NET_SUPPORTING_WM_CHECK')
        if not wait_until(managed):
            raise RuntimeError('openbox did not start: %s' % read_lines(said)[-5:])

    try:
        env, lines_file = start_engine(engine, work, procs, {'OXT_GTK_CHECK_RESIZE': '1'}, manage)
        if not wait_for(lines_file, 'READY', procs[0]):
            raise RuntimeError('its lines were %s' % read_lines(lines_file)[:3])
        window = [line[len('WINDOW '):] for line in read_lines(lines_file) if line.startswith('WINDOW ')][0]
        corner = frame_corner(xwininfo(env['DISPLAY'], '-id', window),
                              xprop(env['DISPLAY'], '-id', window, '_NET_FRAME_EXTENTS'))
        drag = ['xdotool', 'mousemove', str(corner[0]), str(corner[1]), 'sleep', '0.3', 'mousedown', '1', 'sleep', '0.1']
        for _ in range(MOVES):
            drag += ['mousemove_relative', '--', '-4', '-3', 'sleep', '0.02']
        x(drag, env)
        # (as long as the last of them takes, and the button is down still)
        time.sleep(0.2)
        results.append(resize_check(read_lines(lines_file), MOVES))
        x(['xdotool', 'mouseup', '1'], env)
    except RuntimeError as e:
        results.append((False, 'the run', str(e)))
    finally:
        end(procs, work)
    return [(ok, 'a window that is resized: %s' % what, detail) for ok, what, detail in results]


def composited_check(alpha, window):
    """The check of a composited window's visual, in what xwininfo said of it."""
    seen = re.search(r'^\s*Visual: 0x([0-9a-f]+)', window, re.M)
    return (alpha is not None and seen is not None and int(seen.group(1), 16) == alpha,
            "it has the display's first visual with alpha",
            'that is %s, and the window has %s' % (hex(alpha) if alpha else 'none',
                                                   '0x' + seen.group(1) if seen else 'none'))


def run_composited(engine):
    """The check of a window on a screen whose windows are composited."""
    work = tempfile.mkdtemp(prefix='oxt-linux-gtk-composited-')
    procs = []
    results = []
    compositors = []
    try:
        env, lines_file = start_engine(engine, work, procs, (), lambda display: compositors.append(Compositor(display)))
        if not wait_for(lines_file, 'READY', procs[0]):
            raise RuntimeError('its lines were %s' % read_lines(lines_file)[:3])
        window = [line[len('WINDOW '):] for line in read_lines(lines_file) if line.startswith('WINDOW ')][0]
        results.append(composited_check(compositors[0].alpha, xwininfo(env['DISPLAY'], '-id', window)))
    except RuntimeError as e:
        results.append((False, 'the run', str(e)))
    finally:
        for compositor in compositors:
            compositor.close()
        end(procs, work)
    return [(ok, 'a window that is composited: %s' % what, detail) for ok, what, detail in results]


def make_files(work):
    """The folder for the dialogs that choose files"""
    folder = os.path.join(work, 'files')
    for kind, names in (('all', FILES), ('one', FILES[:1])):
        os.makedirs(os.path.join(folder, kind))
        for name, _ in names:
            with open(os.path.join(os.fsencode(folder), os.fsencode(kind), name), 'wb'):
                pass
    return folder


def files_checks(lines, exit_code):
    """What came of "files" and "one", from the lines of the stack"""
    got, results = [[]], []
    for line in lines:
        if line.startswith('CHOSEN '):
            got[-1].append(line[len('CHOSEN '):])
        elif line.startswith('RESULT'):
            results.append(line[len('RESULT '):])
            got.append([])
    got = got[:-1]
    return [(len(got) > 0 and sorted(got[0]) == sorted(name for _, name in FILES),
             'each of the files that are chosen comes', 'of "answer files" came %s' % (got[:1],)),
            (got[1:] == [[FILES[0][1]]] and results[1:] != ['cancel'],
             'one alone comes, whatever its name is', 'of "answer file" came %s, and the result was %s' % (got[1:], results[1:])),
            (exit_code == 0, 'the program goes on after them', 'its exit code is %s' % exit_code)]


def run_files(engine):
    """The checks of the dialogs that choose files, whose names can be no text."""
    work = tempfile.mkdtemp(prefix='oxt-linux-gtk-files-')
    procs = []
    results = []
    screen = None
    try:
        env, lines_file = start_engine(engine, work, procs,
                                       dict(FREED, OXT_GTK_CHECK_DIALOGS='files,one', OXT_GTK_CHECK_FILES=make_files(work)),
                                       lambda display: os.makedirs(os.path.join(work, 'home', '.local', 'share')))
        proc = procs[0]
        if wait_for(lines_file, 'READY', proc):
            screen = Dialogs(env['DISPLAY'])
            closed = set()
            for _ in range(2):
                def new():
                    return [w for w in screen.windows() if w not in closed and screen.owner(w)]
                wait_until(lambda: new() or proc.poll() is not None)
                time.sleep(0.5)
                for window in new():
                    closed.add(window)
                    x(['xdotool', 'windowfocus', str(window)] + CHOOSE_ALL, env)
        wait_until(lambda: proc.poll() is not None, 15)
        results = files_checks(read_lines(lines_file), proc.poll())
    except RuntimeError as e:
        results.append((False, 'the run', str(e)))
    finally:
        if screen is not None:
            screen.close()
        end(procs, work)
    return [(ok, 'the dialogs that choose files: %s' % what, detail) for ok, what, detail in results]


def run(engine, gtk):
    work = tempfile.mkdtemp(prefix='oxt-linux-gtk-')
    procs = []
    results = []
    try:
        env, lines_file = start_engine(engine, work, procs, GIVEN)
        proc = procs[0]
        ready = wait_for(lines_file, 'READY', proc)
        lines = read_lines(lines_file)
        results.append((ready and 'CONTROLS %d' % CONTROLS in lines, 'the engine showed its window',
                        'its lines were %s (exit code %s)' % (lines[:3], proc.poll())))
        if ready:
            with open('/proc/%d/maps' % proc.pid) as f:
                results.extend(library_checks(loaded_libraries(f.read()), gtk))
            results.append(environment_check(env, lines))
            window = [line[len('WINDOW '):] for line in lines if line.startswith('WINDOW ')]
            if window and shutil.which('xwininfo'):
                results.append(visual_check(xwininfo(env['DISPLAY'], '-root'),
                                            xwininfo(env['DISPLAY'], '-id', window[0])))
            with open(lines_file + '.quit', 'w'):
                pass
            deadline = time.time() + 15
            while time.time() < deadline and proc.poll() is None:
                time.sleep(0.05)
            results.append((proc.poll() == 0, 'it quits', 'exit code %s' % proc.poll()))
        with open(os.path.join(work, 'stderr.txt'), encoding='utf-8', errors='replace') as f:
            said = warnings(f.read())
        results.append((not said, 'GTK wrote no warnings', ' | '.join(said)[:2000]))
        # dbus-launch writes one of these for each bus it starts for a display
        buses = glob.glob(os.path.join(env['HOME'], '.dbus', 'session-bus', '*'))
        results.append((not buses, 'no session bus was started', ', '.join(map(os.path.basename, buses))))
        stop_bus(buses)
    except RuntimeError as e:
        results.append((False, 'the run', str(e)))
    finally:
        end(procs, work)
    return results


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--engine', required=True, help='the standalone engine to run')
    ap.add_argument('--gtk', type=int, choices=(2, 3), help='the GTK it must run with (default: what its file names)')
    ap.add_argument('--log', help='write the results to this file too, and the pictures beside it')
    args = ap.parse_args(argv)

    if not sys.platform.startswith('linux'):
        log('The GTK check is for Linux only')
        return 0
    missing = [tool for tool in ('Xvfb', 'xdotool') if shutil.which(tool) is None]
    if missing:
        log('FAIL missing: %s' % ', '.join(missing))
        return 1
    engine = os.path.abspath(args.engine)
    gtk = args.gtk or package.linux_engine_gtk(engine)
    if args.log:
        os.makedirs(os.path.dirname(os.path.abspath(args.log)), exist_ok=True)
    results = run(engine, gtk) + run_dialogs(engine) + run_typing(engine) + run_paths(engine) + run_files(engine)
    for theme in THEMES + (OTHERS,) if gtk == 3 else ():
        keep = '%s-%s.png' % (os.path.splitext(args.log)[0], theme.replace(':', '-')) if args.log else None
        results += run_look(engine, theme, keep)
    lines = ['GTK %d%s' % (gtk, '' if shutil.which('dbus-launch') else
                           ' (there is no dbus-launch here, so nothing could have started a session bus)')]
    if shutil.which('xsettingsd'):
        results += run_follow(engine, gtk)
    else:
        lines.append("SKIP the desktop's settings: xsettingsd is not installed")
    if shutil.which('openbox') and shutil.which('xprop') and shutil.which('xwininfo'):
        results += run_resize(engine)
    else:
        lines.append('SKIP a window that is resized: openbox, xprop or xwininfo is not installed')
    if not shutil.which('xwininfo'):
        lines.append("SKIP the window's visual: xwininfo is not installed")
    elif gtk == 3:
        results += run_composited(engine)
    lines += ['%s %s%s' % ('PASS' if ok else 'FAIL', what, (': ' + detail) if detail and not ok else '')
              for ok, what, detail in results]
    failed = [r for r in results if not r[0]]
    lines.append('%d of %d checks passed' % (len(results) - len(failed), len(results)))
    text = '\n'.join(lines)
    log(text)
    if args.log:
        with open(args.log, 'w', encoding='utf-8') as f:
            f.write(text + '\n')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
