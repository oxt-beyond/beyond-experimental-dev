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

"""Screenshots of what the IDE tour leaves out: the menus, open, the small
dialogs, the Script Editor's panes, every section of the Inspector for each
kind of object and the system's own dialogs, light or dark, on Windows,
Linux and macOS.

  python tools/ci/ui_tour_more.py (--install DIR | --package FILE) --out DIR
      [--platform P] [--appearance light|dark] [--timeout SECONDS]
      [--with-tour] [--only NAMES] [--scale PERCENT]

No build runs it: it is for a look through all of the IDE's windows, by
hand (the workflow ui-tour.yml with "pictures" at "added" or "all", or this
command), with the same picture names each time, so that two builds can be
compared.

The steps are tools/ci/ui-tour-more.livecodescript's. They use the tour's
own handlers, so what the IDE runs is the tour's script with these steps
after it and their names in place of the tour's, or with --with-tour after
them (compose), and tools/ci/ui_tour.py runs it as it runs the tour.

A menu or a dialog of the system's holds the engine while it is open, so
the script cannot take its picture or close it. This program does, beside
the IDE: the script writes what it wants done, a line an act, to a file
in <out>/hand (moreHand), and the Hand here moves and presses the system's
mouse, presses keys and looks at the screen, then writes what it did. A
menu or a dialog is found by what changes on the screen, whatever its
size and wherever the system puts it: its picture is the largest part
that did, with a margin. An act that opened nothing is a step that
failed, and in place of its picture is one of the whole screen, with
-failed after its name.

  Linux    xdotool, and ImageMagick's import for the screen
  Windows  user32 and gdi32
  macOS    CGEvent and System Events (osascript), and screencapture

On Windows the other programs' windows are minimized while it runs. One of
them comes in front of the IDE's when the IDE is not the program in use, and
the system then lets no window of the IDE's in front of it again.

A step that stops the script for good (a dialog nothing closes, a crash)
fails alone: the IDE is started again for the steps after it.

--scale is for a screen of many small pixels, on which the system shows
everything larger: Windows at 125, 150 or 200 percent, as many laptops are,
or Linux at 200. There a blurred icon or a line of uneven width shows that no
ordinary screen has. Windows is set to it while this runs, with more pixels if
the screen would have too little room; Linux has it from GDK_SCALE, on a
larger Xvfb. The pictures then have the screen's own pixels.

<out>/shots has the pictures and <out>/tour.txt the script's lines, as
ui_tour.py leaves them, so tools/ci/ui_tour_page.py makes a page of
<folder>/light and <folder>/dark. In a workflow the pictures are in its log
too, for tools/ci/print_images.py.

With each picture the script also measures its window's words, and at the
end tools/ci/ui_tour_words.py says which do not fit, lie over others or can
hardly be read: a list to look at, for which nothing fails.

Exit status 0 when every step was done and no window of the IDE's had a
script error, as for the tour. Only the Python 3 standard library is used
(3.8 or later).
"""

import argparse
import ctypes
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import drawing_diff  # noqa: E402
import ui_tour  # noqa: E402
import ui_tour_words  # noqa: E402

STEPS = os.path.join(HERE, 'ui-tour-more.livecodescript')
log = ui_tour.log


class HandError(Exception):
    """An act that did not do what it is for."""


# ---------------------------------------------------------------------------
# The script

def step_names(text, constant='kMoreSteps'):
    """The steps of the added steps' script, in order, or with 'kSteps' the
    tour's."""
    found = re.findall(r'(?m)^constant %s = "([^"]*)"$' % constant, text)
    if len(found) != 1:
        raise ValueError('%s is there %d times' % (constant, len(found)))
    return found[0].split(',')


def all_steps(tour, more, with_tour=False):
    """The steps to run, in order: the added ones, or with_tour the tour's
    own before them. The tour's last is last here too: on the Mac it leaves
    another application in front of the IDE."""
    own = step_names(tour, 'kSteps') if with_tour else []
    return own[:-1] + step_names(more) + own[-1:]


def compose(tour, more, with_tour=False, percent=100):
    """The script the IDE runs: the tour's, with the added steps' handlers
    after its own and the names of all_steps() in place of the tour's; what
    makes an added step start from the same state (moreStart) before each
    step; and, after each picture, what measures its window's words
    (moreWords)."""
    text = tour if percent == 100 else enlarged(tour, percent)
    for what, new in ((r'constant kSteps = "[^"]*"',
                       'constant kSteps = "%s"' % ','.join(all_steps(tour, more, with_tour))),
                      (r'( +)dispatch tHandler to me', r'\1moreStart tStep\n\g<0>'),
                      (r'( +)tourRecord "SHOT" && pFile & "\.png" && pRect', r'\g<0>\n\1moreWords pRect, pFile')):
        text, count = re.subn('(?m)^%s$' % what, new, text)
        if count != 1:
            raise ValueError('the tour\'s script has %d lines like %s' % (count, what))
    return text.rstrip('\n') + '\n\n' + more


def enlarged(tour, percent):
    """The tour's script for a screen on which the system shows everything
    at percent of its size: the engine's own picture of the screen has a
    pixel for each point whatever the screen has, unless it is told a size
    (which it rounds down, as here); and xdotool counts the screen's pixels,
    not points."""
    times, mouse = '%g' % (percent / 100.0), 'xdotool mousemove'
    size = ' & comma & '.join('trunc(%s * (item %d of pRect - item %d of pRect))' % (times, x + 2, x) for x in (1, 2))
    text, pictures = re.subn(
        r'(?m)^( +)export snapshot from rect pRect to file (\w+) as PNG$',
        r'\1put %s into pSize\n\1export snapshot from rect pRect at size pSize to file \2 as PNG' % size, tour)
    text, points = re.subn(mouse + r' (\d+) (\d+)"', lambda x: '%s %d %d"' % (
        mouse, int(x.group(1)) * percent // 100, int(x.group(2)) * percent // 100), text)
    text, clicks = re.subn(mouse + '" && pX && pY && ', '%s" && round(%s * pX) && round(%s * pY) && ' % (
        mouse, times, times), text)
    if (pictures, clicks) != (1, 1) or points + clicks != tour.count(mouse):
        raise ValueError('the tour\'s script has %d such pictures, and %d of %d such moves of the mouse' % (
            pictures, points + clicks, tour.count(mouse)))
    return text


def drawn_at(lines):
    """How many percent of their size things had on the IDE's screen, as the
    script says of it, or None."""
    for line in lines:
        found = re.match(r'INFO the screen has ([\d.]+) pixels to a point$', line)
        if found:
            return round(100 * float(found.group(1)))
    return None


def steps_left(names, lines):
    """After a session of the IDE that ended without the script's own DONE:
    the steps for a new session, and the step it ended in, which is not run
    again. No step is left when the script never started."""
    if not any(x.startswith('STARTED') for x in lines):
        return [], None
    done = {x.split()[1] for x in lines if x.startswith('STEP ') and len(x.split()) > 2}
    left = [x for x in names if x not in done]
    return left[1:], left[0] if left else None


# ---------------------------------------------------------------------------
# Pictures: (width, height, rgba)

def changed(old, new):
    """The box (left, top, right, bottom) round every pixel that is not
    the same in two pictures, or None when they are the same."""
    width, height, a = old
    if (width, height) != new[:2]:
        return 0, 0, new[0], new[1]
    b = new[2]
    stride = 4 * width
    top = bottom = None
    left, right = stride, -1
    for y in range(height):
        x, z = a[y * stride:(y + 1) * stride], b[y * stride:(y + 1) * stride]
        if x == z:
            continue
        if top is None:
            top = y
        bottom = y
        # the first and the last byte that differ, by the highest and the
        # lowest bit of the row's difference
        d = int.from_bytes(x, 'big') ^ int.from_bytes(z, 'big')
        left = min(left, stride - (d.bit_length() + 7) // 8)
        right = max(right, stride - 1 - ((d & -d).bit_length() - 1) // 8)
    if top is None:
        return None
    return left // 4, top, right // 4 + 1, bottom + 1


TILE = 16


def changed_tiles(old, new):
    """The same as a set of tiles, 16 by 16 pixels: how much of the screen
    changed, where a box says only how far apart."""
    (width, height, a), b = old, new[2]
    if (width, height) != new[:2]:
        return {(x, y) for x in range(0, new[0], TILE) for y in range(0, new[1], TILE)}
    found, stride = set(), 4 * width
    for y in range(height):
        row = y * stride
        if a[row:row + stride] == b[row:row + stride]:
            continue
        for x in range(0, width, TILE):
            at, to = row + 4 * x, row + min(4 * (x + TILE), stride)
            if a[at:to] != b[at:to]:
                found.add((x, y - y % TILE))
    return found


def largest(tiles):
    """The most of the tiles that are together: those with no more than one
    between them are."""
    left, best = set(tiles), set()
    while left:
        edge = [min(left)]
        left.remove(edge[0])
        part = set(edge)
        while edge:
            x, y = edge.pop()
            near = left & {(x + i * TILE, y + j * TILE) for i in range(-2, 3) for j in range(-2, 3)}
            left -= near
            part |= near
            edge.extend(near)
        if len(part) > len(best):
            best = part
    return best


def round_what_changed(old, new, tiles):
    """The box round the pixels that are not the same in the tiles, which
    are some of changed_tiles(old, new)."""
    xs, ys = [x for x, y in tiles], [y for x, y in tiles]
    box = min(xs), min(ys), max(xs) + TILE, max(ys) + TILE
    inside = changed(crop(old, box), crop(new, box))
    return box[0] + inside[0], box[1] + inside[1], box[0] + inside[2], box[1] + inside[3]


def largest_part(old, new):
    """The box round what opened between two pictures of the screen: the
    largest part of it that is not the same. What changed elsewhere, such
    as the system's clock or a button that lit up, is not of it."""
    tiles = changed_tiles(old, new)
    if not tiles or old[:2] != new[:2]:
        return changed(old, new)
    return round_what_changed(old, new, largest(tiles))


def part_beside(old, new, x):
    """The box round the largest part that changed wholly on one side of x,
    where the mouse is on an item of a menu, or None: the item's submenu,
    when it has opened. An item that lights up, or that is lit no more,
    changes where the mouse is as well, so rows that do are not looked at
    (and what is left of a submenu that is as high as its item is None)."""
    tiles, column = changed_tiles(old, new), x - x % TILE
    lit = {top for left, top in tiles if left == column}
    part = largest(tile for tile in tiles if tile[1] not in lit)
    if not part or min(part)[0] < column < max(part)[0]:
        return None
    return round_what_changed(old, new, part)


def crop(picture, box):
    width, height, rgba = picture
    left, top = max(0, box[0]), max(0, box[1])
    right, bottom = min(width, box[2]), min(height, box[3])
    if right <= left or bottom <= top:
        raise HandError('nothing of %s is on the screen' % (box,))
    rows = [rgba[4 * (y * width + left):4 * (y * width + right)] for y in range(top, bottom)]
    return right - left, bottom - top, b''.join(rows)


def grow(box, margin):
    return box[0] - margin, box[1] - margin, box[2] + margin, box[3] + margin


def area(box):
    return 0 if box is None else max(0, box[2] - box[0]) * max(0, box[3] - box[1])


def meet(a, b):
    """The part two boxes share, or None."""
    if a is None or b is None:
        return None
    box = max(a[0], b[0]), max(a[1], b[1]), min(a[2], b[2]), min(a[3], b[3])
    return box if area(box) else None


def from_bgrx(raw):
    """Windows' pixels (blue, green, red, nothing) as rgba."""
    out = bytearray(raw)
    out[0::4], out[2::4] = raw[2::4], raw[0::4]
    out[3::4] = b'\xff' * (len(raw) // 4)
    return bytes(out)


def read_bmp(data):
    """(width, height, rgba) of a BMP file's bytes: 24 or 32 bits a pixel,
    not compressed."""
    if data[:2] != b'BM' or len(data) < 54:
        raise ValueError('not a BMP file')
    start, _, width, height, _, bits, packed = struct.unpack('<IIiiHHI', data[10:34])
    if bits not in (24, 32) or packed not in (0, 3):
        raise ValueError('a BMP file of %d bits, compression %d' % (bits, packed))
    size, order = bits // 8, (2, 1, 0)
    if packed == 3:
        # (where red, green and blue are in a pixel's four bytes, as masks)
        places = {0xFF: 0, 0xFF00: 1, 0xFF0000: 2, 0xFF000000: 3}
        order = tuple(places.get(x) for x in struct.unpack('<3I', data[54:66]))
        if None in order:
            raise ValueError('a BMP file of less than 8 bits a colour')
    # (each row is filled up to four bytes, and the last is the first, but
    # for a height below zero)
    stride, rows = (width * size + 3) // 4 * 4, range(abs(height))
    if len(data) < start + stride * abs(height):
        raise ValueError('a BMP file cut short')
    pixels = b''.join(data[start + y * stride:start + y * stride + width * size]
                      for y in (rows if height < 0 else reversed(rows)))
    out = bytearray(b'\xff') * (4 * width * abs(height))
    for colour, at in enumerate(order):
        out[colour::4] = pixels[at::size]
    return width, abs(height), bytes(out)


# ---------------------------------------------------------------------------
# The systems: the mouse, the keyboard and the screen of each. A point is
# in the units of the system's mouse

class System:
    """What not every system needs."""

    def clear(self):
        """The other programs' windows out of the way, before the IDE is
        started; their titles."""
        return []

    def enlarge(self, percent):
        """Everything at percent of its size in the programs started from
        now on."""
        raise HandError('--scale is for Windows and Linux')

    def restore(self):
        """The windows clear() had out of the way, and the size of things,
        as they were."""

    def visible(self):
        """The windows that are to be seen, a menu's among them, as the
        system numbers them; none where it is not asked."""
        return set()

    def answer(self):
        """A question that the system itself asks in front of everything,
        told no; its words, or none when there is no such question."""
        return ''


class LinuxSystem(System):
    """X11, by xdotool and ImageMagick's import: under xvfb-run too, whose
    display the script's file names (display), since this program is
    outside it."""

    def __init__(self):
        self.env = dict(os.environ)

    def enlarge(self, percent):
        if percent % 100:
            raise HandError('GTK, and so the IDE on Linux, knows whole numbers only: --scale 200 or 300')
        # (ui_tour.py starts the IDE with this program's environment)
        os.environ['GDK_SCALE'] = str(percent // 100)

    def restore(self):
        os.environ.pop('GDK_SCALE', None)
        if 'GDK_SCALE' in self.env:
            os.environ['GDK_SCALE'] = self.env['GDK_SCALE']

    def display(self, name, authority=''):
        self.env['DISPLAY'] = name
        if authority:
            self.env['XAUTHORITY'] = authority

    def run(self, *command):
        try:
            proc = subprocess.run([str(x) for x in command], env=self.env, stdout=subprocess.PIPE,
                                  stderr=subprocess.PIPE, timeout=20)
        except (OSError, subprocess.TimeoutExpired) as e:
            raise HandError('%s: %s' % (command[0], e))
        if proc.returncode != 0:
            raise HandError('%s: %s' % (' '.join(str(x) for x in command[:2]),
                                        proc.stderr.decode('utf-8', 'replace').strip()[-300:]))
        return proc.stdout

    def look(self):
        width, height = (int(x) for x in self.run('xdotool', 'getdisplaygeometry').split())
        raw = self.run('import', '-silent', '-window', 'root', '-depth', '8', 'rgba:-')
        if len(raw) != 4 * width * height:
            raise HandError('a picture of the screen of %d bytes, not %d by %d' % (len(raw), width, height))
        return width, height, raw

    def move(self, x, y):
        self.run('xdotool', 'mousemove', x, y)

    def press(self, x, y, right=False):
        self.run('xdotool', 'mousemove', x, y, 'click', 3 if right else 1)

    def key(self, name):
        self.run('xdotool', 'key', name)

    def type(self, words):
        self.run('xdotool', 'type', '--delay', '90', words)

    def window(self, box):
        """The window that is most like box: of those shown, the one with
        the largest part in it for its size, or None."""
        best, window = 0.5, None
        for found in self.run('xdotool', 'search', '--onlyvisible', '--name', '').split():
            try:
                said = self.run('xdotool', 'getwindowgeometry', '--shell', found.decode()).decode()
            except HandError:
                continue  # (gone since)
            at = {k: int(v) for k, v in re.findall(r'(?m)^(X|Y|WIDTH|HEIGHT)=(-?\d+)$', said)}
            its = at['X'], at['Y'], at['X'] + at['WIDTH'], at['Y'] + at['HEIGHT']
            shared = area(meet(its, box))
            if shared / max(1, area(its) + area(box) - shared) > best:
                best, window = shared / (area(its) + area(box) - shared), found.decode()
        return window

    def reach(self, attempt, box, screen):
        """What closes a window that Escape alone did not: with no window
        manager the keyboard is still in another window, so the one that
        opened is given it; and a menu the keyboard is not in goes with a
        press where nothing is."""
        if attempt == 2:
            window = self.window(box)
            if window:
                self.run('xdotool', 'windowfocus', window)
                time.sleep(0.2)
        elif attempt == 4:
            self.press(screen[0] - 12, screen[1] - 12)


# Windows' virtual keys (WinUser.h), and whether each is of the extended ones
WIN_KEYS = {'Escape': (0x1B, 0), 'Return': (0x0D, 0), 'Left': (0x25, 1), 'Up': (0x26, 1), 'Right': (0x27, 1),
            'Down': (0x28, 1)}


# What Windows offers in Settings > System > Display as the scale, in order: it
# counts them from the one it recommends for the screen
WIN_SCALES = 100, 125, 150, 175, 200, 225, 250, 300, 350, 400, 450, 500

# The room, in points, that the tour's windows want: that of ui_tour.py's Xvfb
ROOM = 1440, 900


class WindowsSystem(System):
    """user32's mouse and keyboard, and gdi32's copy of the screen."""

    class Mode(ctypes.Structure):
        """The screen's size in pixels: DEVMODEW"""
        _fields_ = [('name', ctypes.c_uint16 * 32), ('version', ctypes.c_uint16 * 2), ('size', ctypes.c_uint16),
                    ('extra', ctypes.c_uint16), ('fields', ctypes.c_uint32), ('place', ctypes.c_uint32 * 4),
                    ('paper', ctypes.c_int16 * 5), ('form', ctypes.c_uint16 * 32), ('inch', ctypes.c_uint16),
                    ('bits', ctypes.c_uint32), ('width', ctypes.c_uint32), ('height', ctypes.c_uint32),
                    ('rest', ctypes.c_uint32 * 10)]

    def __init__(self):
        from ctypes import wintypes as w
        self.user32 = user32 = ctypes.WinDLL('user32', use_last_error=True)
        self.gdi32 = gdi32 = ctypes.WinDLL('gdi32', use_last_error=True)
        # (a handle is a pointer: by default ctypes would cut it to an int)
        user32.GetDC.argtypes, user32.GetDC.restype = [w.HWND], w.HDC
        user32.ReleaseDC.argtypes = [w.HWND, w.HDC]
        user32.SetCursorPos.argtypes = [ctypes.c_int, ctypes.c_int]
        user32.mouse_event.argtypes = [w.DWORD, w.DWORD, w.DWORD, w.DWORD, ctypes.c_void_p]
        user32.mouse_event.restype = None
        user32.keybd_event.argtypes = [w.BYTE, w.BYTE, w.DWORD, ctypes.c_void_p]
        user32.keybd_event.restype = None
        user32.VkKeyScanW.argtypes, user32.VkKeyScanW.restype = [w.WCHAR], ctypes.c_short
        user32.WindowFromPoint.argtypes, user32.WindowFromPoint.restype = [w.POINT], w.HWND
        user32.GetAncestor.argtypes, user32.GetAncestor.restype = [w.HWND, w.UINT], w.HWND
        user32.GetClassNameW.argtypes = [w.HWND, w.LPWSTR, ctypes.c_int]
        user32.PostMessageW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM]
        self.each_window = ctypes.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
        user32.EnumWindows.argtypes = [self.each_window, w.LPARAM]
        user32.GetWindowLongW.argtypes, user32.GetWindowLongW.restype = [w.HWND, ctypes.c_int], w.LONG
        user32.GetWindowTextW.argtypes = [w.HWND, w.LPWSTR, ctypes.c_int]
        user32.ShowWindowAsync.argtypes = [w.HWND, ctypes.c_int]
        user32.IsWindowVisible.argtypes = [w.HWND]
        user32.GetForegroundWindow.argtypes, user32.GetForegroundWindow.restype = [], w.HWND
        user32.SetForegroundWindow.argtypes = [w.HWND]
        user32.GetWindowThreadProcessId.argtypes = [w.HWND, ctypes.POINTER(w.DWORD)]
        user32.GetWindowThreadProcessId.restype = w.DWORD
        user32.EnumDisplaySettingsW.argtypes = [w.LPCWSTR, w.DWORD, ctypes.c_void_p]
        user32.ChangeDisplaySettingsW.argtypes = [ctypes.c_void_p, w.DWORD]
        gdi32.CreateCompatibleDC.argtypes, gdi32.CreateCompatibleDC.restype = [w.HDC], w.HDC
        gdi32.CreateDIBSection.argtypes = [w.HDC, ctypes.c_void_p, w.UINT, ctypes.POINTER(ctypes.c_void_p),
                                           w.HANDLE, w.DWORD]
        gdi32.CreateDIBSection.restype = w.HBITMAP
        gdi32.SelectObject.argtypes, gdi32.SelectObject.restype = [w.HDC, w.HGDIOBJ], w.HGDIOBJ
        gdi32.BitBlt.argtypes = [w.HDC, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int, w.HDC,
                                 ctypes.c_int, ctypes.c_int, w.DWORD]
        gdi32.DeleteObject.argtypes = [w.HGDIOBJ]
        gdi32.DeleteDC.argtypes = [w.HDC]
        # the screen's own pixels, on a screen Windows scales too, and after
        # enlarge() (DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2, which
        # Windows has since 2017)
        aware = getattr(user32, 'SetProcessDpiAwarenessContext', None)
        if not aware or not aware(ctypes.c_void_p(-4)):
            user32.SetProcessDPIAware()
        self.minimized = []
        self.times, self.before, self.resized = 1.0, None, False

    def windows(self):
        """The windows that are open and can be minimized, the one in front
        first, each with its title: programs' own. (The desktop, the
        taskbar and what Windows keeps ready cannot.)"""
        found = []

        def one(window, _):
            style = self.user32.GetWindowLongW(window, -16)  # (GWL_STYLE)
            # (WS_VISIBLE and WS_MINIMIZEBOX, not WS_MINIMIZE)
            if style & 0x30020000 == 0x10020000:
                title = ctypes.create_unicode_buffer(256)
                self.user32.GetWindowTextW(window, title, 256)
                found.append((window, title.value))
            return True
        self.user32.EnumWindows(self.each_window(one), 0)
        return found

    def clear(self):
        # (SW_SHOWMINNOACTIVE. A program with more rights than this one
        # keeps its window as it is)
        done = [x for x in self.windows() if self.user32.ShowWindowAsync(x[0], 7)]
        self.minimized += [window for window, title in done]
        return [title for window, title in done]

    def modes(self):
        """The sizes in pixels the main screen can have, in the order of
        their areas, and the one it has."""
        def mode(which):
            found = self.Mode(size=ctypes.sizeof(self.Mode))
            there = self.user32.EnumDisplaySettingsW(None, which, ctypes.byref(found))
            return (found.width, found.height) if there else None
        found, which = set(), 0
        while mode(which) and which < 10000:
            found.add(mode(which))
            which += 1
        # (ENUM_CURRENT_SETTINGS)
        return sorted(found, key=lambda size: (area((0, 0) + size), size)), mode(0xFFFFFFFF)

    def resize(self, size):
        """The main screen with so many pixels, until it is told otherwise
        or the session ends; None: as it was set up."""
        if size:
            # (DM_PELSWIDTH and DM_PELSHEIGHT)
            mode = self.Mode(size=ctypes.sizeof(self.Mode), fields=0x180000, width=size[0], height=size[1])
        error = self.user32.ChangeDisplaySettingsW(ctypes.byref(mode) if size else None, 0)
        if error:
            raise HandError('the screen cannot be set to %s (%d)' % ('%d by %d' % size if size else 'its size', error))

    def main_screen(self):
        """The main screen, as the display configuration names it: its
        adapter (8 bytes) and its number there."""
        paths, modes = ctypes.c_uint32(), ctypes.c_uint32()
        # (QDC_ONLY_ACTIVE_PATHS; DISPLAYCONFIG_PATH_INFO has 72 bytes, first
        # the source's adapter, its number and which of the modes is its;
        # DISPLAYCONFIG_MODE_INFO 64, a source's place on the desktop at 28)
        error = self.user32.GetDisplayConfigBufferSizes(2, ctypes.byref(paths), ctypes.byref(modes))
        if not error:
            path = ctypes.create_string_buffer(72 * max(1, paths.value))
            mode = ctypes.create_string_buffer(64 * max(1, modes.value))
            error = self.user32.QueryDisplayConfig(2, ctypes.byref(paths), path, ctypes.byref(modes), mode, None)
        if error:
            raise HandError('Windows does not say which screens there are (%d)' % error)
        for at in range(0, 72 * paths.value, 72):
            adapter, number, its = struct.unpack_from('<8s2I', path.raw, at)
            if its < modes.value and struct.unpack_from('<2i', mode.raw, 64 * its + 28) == (0, 0):
                return adapter, number
        raise HandError('Windows names no main screen')

    def scale(self, step=None):
        """The first, the present and the last of the steps in WIN_SCALES
        that the main screen can have, counted from the one recommended for
        it; with step, that one is set. (What Settings itself calls: neither
        has a name in the SDK.)"""
        adapter, number = self.main_screen()
        if step is not None:
            told = ctypes.create_string_buffer(struct.pack('<iI8sIi', -4, 24, adapter, number, step), 24)
            error = self.user32.DisplayConfigSetDeviceInfo(told)
            if error:
                raise HandError('Windows does not take the scale (%d)' % error)
        asked = ctypes.create_string_buffer(struct.pack('<iI8sI3i', -3, 32, adapter, number, 0, 0, 0), 32)
        error = self.user32.DisplayConfigGetDeviceInfo(asked)
        if error:
            raise HandError('Windows does not say what the scale is (%d)' % error)
        return struct.unpack_from('<3i', asked.raw, 20)

    def enlarge(self, percent):
        if percent not in WIN_SCALES:
            raise HandError('Windows has these: --scale %s' % ', '.join(map(str, WIN_SCALES)))
        first, now, last = self.scale()
        sizes, size = self.modes()
        log('The screen: %d by %d pixels at %d percent; it can have %s' % (
            size + (WIN_SCALES[now - first], ', '.join('%dx%d' % x for x in sizes))))
        self.before = now - first
        room = [x * percent // 100 for x in ROOM]
        if size[0] < room[0] or size[1] < room[1]:
            sizes = [x for x in sizes if x[0] >= room[0] and x[1] >= room[1]][:1] or sizes[-1:]
            if sizes[0] != size:
                self.resized = True
                self.resize(sizes[0])
                time.sleep(2)
        # (another size can have another step recommended)
        first, now, last = self.scale()
        step = WIN_SCALES.index(percent) + first
        if step > last:
            raise HandError('Windows shows nothing at more than %d percent on this screen of %d by %d pixels' % (
                (WIN_SCALES[last - first],) + self.modes()[1]))
        now = self.scale(step)[1]
        time.sleep(2)
        if now != step:
            raise HandError('Windows left the scale at %d percent' % WIN_SCALES[now - first])
        self.times = percent / 100.0
        log('The screen now: %d by %d pixels at %d percent' % (self.modes()[1] + (percent,)))

    def restore(self):
        # (SW_RESTORE, the one that was in front last)
        for window in reversed(self.minimized):
            self.user32.ShowWindowAsync(window, 9)
        self.minimized = []
        try:
            if self.resized:
                self.resize(None)
                time.sleep(1)
            if self.before is not None:
                self.scale(self.before + self.scale()[0])
        except HandError as e:
            log('The screen is not as it was: %s' % e)
        self.times, self.before, self.resized = 1.0, None, False

    def look(self):
        from ctypes import wintypes as w

        class Header(ctypes.Structure):
            _fields_ = [('biSize', w.DWORD), ('biWidth', w.LONG), ('biHeight', w.LONG), ('biPlanes', w.WORD),
                        ('biBitCount', w.WORD), ('biCompression', w.DWORD), ('biSizeImage', w.DWORD),
                        ('biXPelsPerMeter', w.LONG), ('biYPelsPerMeter', w.LONG), ('biClrUsed', w.DWORD),
                        ('biClrImportant', w.DWORD)]

        width, height = self.user32.GetSystemMetrics(0), self.user32.GetSystemMetrics(1)
        # (a height below zero: the rows from the top down)
        header = Header(ctypes.sizeof(Header), width, -height, 1, 32, 0, 0, 0, 0, 0, 0)
        screen = self.user32.GetDC(None)
        memory = self.gdi32.CreateCompatibleDC(screen)
        bits = ctypes.c_void_p()
        bitmap = self.gdi32.CreateDIBSection(screen, ctypes.byref(header), 0, ctypes.byref(bits), None, 0)
        try:
            if not bitmap:
                raise HandError('no picture of the screen: %s' % ctypes.WinError(ctypes.get_last_error()))
            before = self.gdi32.SelectObject(memory, bitmap)
            # SRCCOPY, with CAPTUREBLT for the windows that are layered
            copied = self.gdi32.BitBlt(memory, 0, 0, width, height, screen, 0, 0, 0x00CC0020 | 0x40000000)
            error = ctypes.get_last_error()
            self.gdi32.GdiFlush()
            raw = ctypes.string_at(bits, 4 * width * height)
            self.gdi32.SelectObject(memory, before)
            if not copied:
                raise HandError('no picture of the screen: %s' % ctypes.WinError(error))
        finally:
            if bitmap:
                self.gdi32.DeleteObject(bitmap)
            self.gdi32.DeleteDC(memory)
            self.user32.ReleaseDC(None, screen)
        return width, height, from_bgrx(raw)

    def move(self, x, y):
        self.user32.SetCursorPos(x, y)

    def press(self, x, y, right=False):
        self.move(x, y)
        time.sleep(0.1)
        self.user32.mouse_event(8 if right else 2, 0, 0, 0, None)
        time.sleep(0.08)
        self.user32.mouse_event(16 if right else 4, 0, 0, 0, None)

    def stroke(self, key, extended=0):
        self.user32.keybd_event(key, 0, extended, None)
        time.sleep(0.05)
        self.user32.keybd_event(key, 0, extended | 2, None)
        time.sleep(0.05)

    def key(self, name):
        self.stroke(*WIN_KEYS[name])

    def type(self, words):
        for char in words:
            code = self.user32.VkKeyScanW(char)
            if code == -1:
                raise HandError('no key types %r' % char)
            shift = code >> 8 & 1
            if shift:
                self.user32.keybd_event(0x10, 0, 0, None)
            self.stroke(code & 0xFF)
            if shift:
                self.user32.keybd_event(0x10, 0, 2, None)

    def front(self, process):
        """The keyboard for the program, unless a window of its own has it;
        True when it had to be given. (Windows refuses that to a program
        that is not in front itself, but not just after a press of Alt)"""
        def its(window):
            from ctypes import wintypes as w
            number = w.DWORD()
            self.user32.GetWindowThreadProcessId(window, ctypes.byref(number))
            return number.value == int(process)
        if its(self.user32.GetForegroundWindow()):
            return False
        for window, title in self.windows():
            if its(window):
                self.stroke(0x12)  # (VK_MENU)
                self.user32.SetForegroundWindow(window)
                return True
        return False

    def visible(self):
        found = set()

        def one(window, _):
            if self.user32.IsWindowVisible(window):
                found.add(window)
            return True
        self.user32.EnumWindows(self.each_window(one), 0)
        return found

    def reach(self, attempt, box, screen):
        """What closes a window that Escape alone did not, the keyboard
        being in another program's: a dialog of the system's (the window
        class #32770) is asked to close, and a menu goes with a press
        where nothing is, above the taskbar's end."""
        if attempt == 2:
            from ctypes import wintypes as w
            window = self.user32.WindowFromPoint(w.POINT((box[0] + box[2]) // 2, (box[1] + box[3]) // 2))
            window = self.user32.GetAncestor(window, 2)  # (GA_ROOT)
            name = ctypes.create_unicode_buffer(64)
            self.user32.GetClassNameW(window, name, 64)
            if name.value == '#32770':
                self.user32.PostMessageW(window, 0x10, 0, 0)  # (WM_CLOSE)
        elif attempt == 4:
            self.press(screen[0] - 12, screen[1] - round(72 * self.times))


# The Mac's virtual key codes (HIToolbox/Events.h)
MAC_KEYS = {'Escape': 53, 'Return': 36, 'Left': 123, 'Right': 124, 'Down': 125, 'Up': 126}

MAC_MOUSE = """ObjC.import('CoreGraphics');
function run(a) {
  var x = Number(a[1]), y = Number(a[2]), right = a[0] === 'right' ? 1 : 0;
  function post(t) {
    var e = $.CGEventCreateMouseEvent(null, t, {x: x, y: y}, right);
    if (t !== 5) $.CGEventSetIntegerValueField(e, 1, 1);
    $.CGEventPost(0, e);
  }
  post(5);
  if (a[0] === 'move') return '';
  delay(0.1); post(right ? 3 : 1); delay(0.08); post(right ? 4 : 2);
  return '';
}"""

MAC_KEY = """ObjC.import('CoreGraphics');
function run(a) {
  [true, false].forEach(function (down) {
    $.CGEventPost(0, $.CGEventCreateKeyboardEvent(null, Number(a[0]), down)); delay(0.1);
  });
  return '';
}"""

# Of the process a[1]: brought to the front, or where the menu a[2] of the
# menu bar is, or, of that menu, open, the item whose name begins with a[3]
MAC_MENUS = """function run(a) {
  var app = Application('System Events').processes.whose({unixId: Number(a[1])})[0];
  if (a[0] === 'front') { app.frontmost = true; return ''; }
  var there = app.menuBars[0].menuBarItems.byName(a[2]);
  if (a[0] === 'item') there = there.menus[0].menuItems.whose({name: {_beginsWith: a[3]}})[0];
  var at = there.position(), size = there.size();
  return [at[0], at[1], at[0] + size[0], at[1] + size[1]].join(',');
}"""

# The question whether a program may look for devices on the local network
# (macOS 15 and later), told no with its button "Don't Allow"; its words, or
# none when it is not there
MAC_QUESTION = """function run() {
  var asks = Application('System Events').processes.whose({name: 'UserNotificationCenter'});
  if (asks.length === 0 || asks[0].windows.length === 0) return '';
  var words = [], no = null;
  asks[0].windows[0].entireContents().forEach(function (x) {
    var role = x.role();
    if (role === 'AXStaticText') words.push(x.value());
    if (role === 'AXButton' && /^Don.t Allow$/.test(x.name())) no = x;
  });
  if (no === null) throw new Error('no way to say no to: ' + words.join(' '));
  no.click();
  return words.join(' ');
}"""


class MacSystem(System):
    """CGEvent's mouse and keyboard and System Events' menus, by osascript,
    and screencapture."""

    kinds = ('bmp', read_bmp), ('png', drawing_diff.read_png)

    def script(self, text, *args):
        try:
            proc = subprocess.run(['osascript', '-l', 'JavaScript', '-e', text] + [str(x) for x in args],
                                  stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=20)
        except (OSError, subprocess.TimeoutExpired) as e:
            raise HandError('osascript: %s' % e)
        if proc.returncode != 0:
            raise HandError('osascript: %s' % proc.stderr.decode('utf-8', 'replace').strip()[-300:])
        return proc.stdout.decode('utf-8', 'replace').strip()

    def look(self):
        # a PNG file, which screencapture writes unless it is told, takes
        # Python a second or two to read on a large screen, and a menu is
        # looked at ten times: a BMP file takes none, and the PNG file is
        # for a system that writes no such file, or another kind of it
        folder = tempfile.mkdtemp(prefix='oxt-look-')
        try:
            while True:
                kind, read = self.kinds[0]
                path = os.path.join(folder, 'screen.' + kind)
                try:
                    subprocess.run(['screencapture', '-x', '-m', '-t', kind, path], stdout=subprocess.DEVNULL,
                                   stderr=subprocess.DEVNULL, timeout=30)
                    with open(path, 'rb') as f:
                        return read(f.read())
                except (OSError, ValueError, subprocess.TimeoutExpired) as e:
                    if len(self.kinds) == 1:
                        raise HandError('no picture of the screen: %s' % e)
                    log('No %s picture of the screen: %s' % (kind, e))
                    self.kinds = self.kinds[1:]
        finally:
            shutil.rmtree(folder, ignore_errors=True)

    def move(self, x, y):
        self.script(MAC_MOUSE, 'move', x, y)

    def press(self, x, y, right=False):
        self.script(MAC_MOUSE, 'right' if right else 'left', x, y)

    def key(self, name):
        self.script(MAC_KEY, MAC_KEYS[name])

    def type(self, words):
        self.script("function run(a) { Application('System Events').keystroke(a[0]); return ''; }", words)

    def front(self, process):
        self.script(MAC_MENUS, 'front', process)

    # How many seconds it is asked where a menu is. The first time that
    # System Events is asked for a program's menus it says for a while that
    # there are none, or that it failed, or nothing: twenty seconds on macOS
    # 15, and most of a minute on a Mac with an Intel processor, where the
    # first three menus of a set had no picture
    PATIENCE = 75

    def place(self, kind, process, menu, item=''):
        """The middle of a menu's name in the menu bar, or of an item of
        the open menu."""
        until = time.monotonic() + (self.PATIENCE if kind == 'menu' else 5)
        while True:
            try:
                said = self.script(MAC_MENUS, kind, process, menu, item)
                break
            except HandError as e:
                if time.monotonic() >= until:
                    raise
                log('Where the %s %s is, asked again after: %s' % (kind, item or menu, str(e)[-120:]))
                time.sleep(1)
        try:
            left, top, right, bottom = (float(x) for x in said.split(','))
        except ValueError:
            raise HandError('System Events said %r of where the %s %s is' % (said, kind, item or menu))
        return round((left + right) / 2), round((top + bottom) / 2)

    def answer(self):
        return self.script(MAC_QUESTION)

    def reach(self, attempt, box, screen):
        """(Escape again, and it may have gone to a question of the
        system's in front of what is to close)"""
        if attempt:
            self.answer()


def this_system():
    if sys.platform == 'win32':
        return WindowsSystem()
    return MacSystem() if sys.platform == 'darwin' else LinuxSystem()


# ---------------------------------------------------------------------------
# The hand

class Hand:
    """Does the acts of a file the script writes, a line an act. A point is
    the engine's; scale is what the system's mouse counts for one of them
    (more than 1 on a scaled screen of Linux or Windows)."""

    MARGIN = 16

    def __init__(self, system, shots, sleep=time.sleep, clock=time.monotonic):
        self.system, self.shots, self.sleep, self.clock = system, shots, sleep, clock
        self.start()

    def start(self):
        """(as each file begins)"""
        self.scale = 1.0
        self.first = self.now = self.box = None
        self.there = set()
        self.within = False
        self.said = []

    # What each act is called in a file, and what it does

    def act_display(self, words):
        """display NAME [XAUTHORITY]: Linux, the screen the IDE is on"""
        self.system.display(*words.split())

    def act_scale(self, words):
        """scale N: the system's pixels to a point of the engine's"""
        self.scale = float(words)

    def act_wait(self, words):
        """wait MILLISECONDS"""
        self.sleep(int(words) / 1000.0)

    def act_look(self, words):
        """look: the screen as it is now, which opened, onto, take and away
        compare it with later"""
        self.first, self.there = self.system.look(), self.system.visible()
        self.box = None

    def act_front(self, words):
        """front PROCESS: the Mac and Windows, the IDE brought to the
        front, so that it has the keyboard"""
        if self.system.front(words):
            self.said.append('said another program was in front')
        self.sleep(0.5)

    def point(self, words):
        x, y = words.split(',')
        return round(float(x) * self.scale), round(float(y) * self.scale)

    def act_move(self, words):
        """move X,Y"""
        self.system.move(*self.point(words))

    def act_press(self, words):
        """press X,Y: a click of the left button"""
        self.system.press(*self.point(words))

    def act_rightpress(self, words):
        """rightpress X,Y: a click of the right button"""
        self.system.press(*self.point(words), right=True)

    def act_menu(self, words):
        """menu PROCESS NAME: the Mac, the menu of the menu bar opened"""
        process, name = words.split(' ', 1)
        self.system.press(*self.system.place('menu', process, name))

    def act_key(self, words):
        """key NAME: Escape, Return, Up, Down, Left or Right"""
        self.system.key(words)

    def act_type(self, words):
        """type WORDS"""
        self.system.type(words)

    def act_opened(self, words):
        """opened MILLISECONDS [WIDTHxHEIGHT]: waits until a part of the
        screen at least that big (60x36) is not as it was at the look and
        does not change any more"""
        words = words.split()
        least = [round(int(x) * self.scale) for x in (words[1] if len(words) > 1 else '60x36').split('x')]
        started = self.clock()

        def enough(box):
            return box[2] - box[0] >= least[0] and box[3] - box[1] >= least[1]
        if not self.settle(int(words[0]) / 1000.0, enough):
            raise HandError('nothing opened in %s ms (%s)' % (
                words[0], 'the screen did not change' if self.box is None else 'only %s changed' % (self.box,)))
        self.said.append('said open after %d ms, %s' % (1000 * (self.clock() - started), self.box))

    def act_answer(self, words):
        """answer MILLISECONDS: waits that long for a question of the
        system's own in front of what opened, and tells it no"""
        until = self.clock() + int(words) / 1000.0
        while True:
            asked = self.system.answer()
            if asked:
                self.said.append('said the system asked, and was told no: ' + ' '.join(asked.split()))
                self.sleep(0.6)
            if asked or self.clock() >= until:
                return
            self.sleep(0.25)

    def act_onto(self, words):
        """onto X,Y: the mouse moved onto an item of the open menu, whose
        submenu then opens beside it"""
        self.submenu(*self.point(words))

    def act_item(self, words):
        """item PROCESS MENU/ITEM: the Mac, the same by the item's name"""
        process, names = words.split(' ', 1)
        self.submenu(*self.system.place('item', process, *names.split('/', 1)))

    def submenu(self, x, y):
        """The mouse onto the item at x,y, until its submenu is open: a
        part beside the mouse that was not there when the menu was, or, for
        a submenu no higher than the item, more of the screen changed than
        by the menu. (That alone would not do: when a menu opens, the title
        of a window behind it may change as well, and what changed is then
        as wide as that window, with the submenu within it)"""
        if self.box is None:
            raise HandError('no menu was open to go onto an item of')
        menu, width = self.now, self.box[2] - self.box[0]
        least = round(60 * self.scale), round(20 * self.scale)

        def enough(box):
            part = part_beside(menu, self.now, x)
            return box[2] - box[0] >= width + 40 or part is not None and (
                part[2] - part[0] >= least[0] and part[3] - part[1] >= least[1])
        self.system.move(x - 8, y - 2)
        self.sleep(0.05)
        self.system.move(x, y)
        if not self.settle(4.0, enough):
            raise HandError('no submenu opened beside the item in 4 s')
        self.within = True

    def settle(self, seconds, enough):
        """Looks until what opened since the look is enough and is the same
        twice, but for a caret; False when it is not in time."""
        until = self.clock() + seconds
        last = None
        while True:
            now = self.system.look()
            self.now, self.box = now, largest_part(self.first, now)
            if self.box is not None and enough(self.box):
                is_now = self.box, crop(now, self.box)
                if last is not None and (self.clock() > until or
                                         last[0] == self.box and area(changed(last[1], is_now[1])) <= 900):
                    return True
                last = is_now
            elif self.clock() > until:
                return False
            else:
                last = None
            self.sleep(0.2)

    def act_take(self, words):
        """take NAME: a picture of what opened since the look, with a
        margin"""
        now = self.system.look()
        box = largest_part(self.first, now) if self.first else None
        if box is None:
            raise HandError('no picture %s: the screen is as it was' % words)
        width, height, rgba = crop(now, grow(box, round(self.MARGIN * self.scale)))
        with open(os.path.join(self.shots, words + '.png'), 'wb') as f:
            f.write(drawing_diff.write_png(width, height, rgba))
        self.said.append('took %s %d,%d,%d,%d' % ((words,) + box))

    def act_away(self, words):
        """away: closes what opened, with Escape, until its windows are
        gone or, where the system is not asked for them, most of what had
        changed on the screen has changed again. (A small menu can be the
        lesser part of that: the title and the frame of the window that was
        active before it turn gray as it opens, and may stay so)"""
        if self.now is None or self.box is None:
            return
        opened, box = self.now, self.box
        tiles = changed_tiles(self.first, opened)
        windows = self.system.visible() - self.there
        for attempt in range(5):
            self.system.reach(attempt, box, opened[:2])
            if attempt != 4:
                self.system.key('Escape')
            until = self.clock() + 0.8
            while self.clock() < until:
                self.sleep(0.1)
                if windows:
                    if not windows & self.system.visible():
                        return
                elif len(tiles & changed_tiles(opened, self.system.look())) >= 0.6 * len(tiles):
                    if self.within and attempt == 0:
                        # (a submenu larger than its menu can be most of
                        # it: once more for the menu)
                        self.system.key('Escape')
                    return
        raise HandError('what opened at %s is still there after Escape' % (box,))

    def do(self, text, ready=None):
        """The acts of text; what the script is told: a line for each
        picture and each thing to note, and the act that failed. The act
        "ready" calls ready(), after which the script goes on."""
        self.start()
        for line in text.splitlines():
            if not line.strip():
                continue
            name, _, words = line.strip().partition(' ')
            try:
                if name == 'ready':
                    if ready:
                        ready()
                    continue
                act = getattr(self, 'act_' + name, None)
                if act is None:
                    raise HandError('there is no act %s' % name)
                act(words.strip())
            except Exception as e:  # noqa: BLE001 (whatever it is, the script waits to be told)
                failed = 'failed %s: %s' % (line.strip(), ' '.join(str(e).split()) or type(e).__name__)
                if name != 'away':
                    self.witness(text)
                    self.close()
                self.said.append(failed)
                break
        return self.said

    def witness(self, text):
        """After an act that failed: a picture of the whole screen as it is
        then, under the name of the one the acts were to take and with
        -failed after it. (Nobody sits at a build machine, and why a menu
        did not open is not to be told from what is said)"""
        names = [x.split()[1] for x in text.splitlines() if x.split()[:1] == ['take'] and len(x.split()) > 1]
        if not names:
            return
        try:
            width, height, rgba = self.system.look()
            with open(os.path.join(self.shots, names[0] + '-failed.png'), 'wb') as f:
                f.write(drawing_diff.write_png(width, height, rgba))
        except Exception as e:  # noqa: BLE001 (the first failure is the one to tell)
            log('No picture of the screen of %s: %s' % (names[0], e))
            return
        self.said.append('took %s-failed 0,0,%d,%d' % (names[0], width, height))

    def close(self):
        """After an act that failed: what opened all the same (a dialog
        smaller than the act waited for, say) is closed as after its
        picture, for a dialog that stays holds the script up; and Escape for
        whatever else is open."""
        try:
            self.act_away('')
        except Exception:  # noqa: BLE001 (the first failure is the one to tell)
            pass
        for _ in range(2):
            try:
                self.system.key('Escape')
                self.sleep(0.2)
            except Exception:  # noqa: BLE001 (the first failure is the one to tell)
                return


class Watcher(threading.Thread):
    """Beside one session of the IDE: does the acts the script asks for in
    <out>/hand, and ends the session when the script says nothing for quiet
    seconds (the engine held for good by a dialog, say): the step is
    recorded as failed and the session as done, which ui_tour.py stops on."""

    def __init__(self, out, system, quiet=150):
        super().__init__(daemon=True)
        self.folder = os.path.join(out, 'hand')
        self.lines = os.path.join(out, 'tour.txt')
        self.hand = Hand(system, os.path.join(out, 'shots'))
        self.quiet = quiet
        self.stalled = False
        self.ended = threading.Event()
        self.did = set()
        self.heard = (None, time.monotonic())

    def run(self):
        while not self.ended.wait(0.05):
            self.serve()
            self.guard()

    def stop(self):
        self.ended.set()
        self.join(60)

    def tell(self, name, text):
        path = os.path.join(self.folder, name)
        with open(path + '.part', 'w', encoding='utf-8', newline='\n') as f:
            f.write(text)
        os.replace(path + '.part', path)

    def serve(self):
        try:
            asked = sorted((x[:-5] for x in os.listdir(self.folder) if x.endswith('.acts')), key=int)
        except (OSError, ValueError):
            return
        for name in asked:
            if name in self.did:
                continue
            self.did.add(name)
            with open(os.path.join(self.folder, name + '.acts'), encoding='utf-8') as f:
                text = f.read()
            said = self.hand.do(text, lambda name=name: self.tell(name + '.ready', 'ready\n'))
            self.tell(name + '.done', '\n'.join(said) + '\n')

    def guard(self):
        try:
            size = os.path.getsize(self.lines)
        except OSError:
            return
        if size != self.heard[0]:
            self.heard = size, time.monotonic()
        elif not self.stalled and time.monotonic() - self.heard[1] > self.quiet:
            lines = ui_tour.read_lines(self.lines)
            if any(x.startswith('DONE') for x in lines):
                return
            self.stalled = True
            with open(self.lines, 'a', encoding='utf-8', newline='\n') as f:
                f.write('INFO nothing from the script for %d s: the session is ended\nDONE\n' % self.quiet)


# ---------------------------------------------------------------------------
# The run

def add_session(part, out):
    """The pictures and the lines of one session into the run's."""
    shots = os.path.join(part, 'shots')
    if os.path.isdir(shots):
        for name in sorted(os.listdir(shots)):
            os.replace(os.path.join(shots, name), os.path.join(out, 'shots', name))
    lines = ui_tour.read_lines(os.path.join(part, 'tour.txt'))
    for name, its in (('tour.txt', lines), ('words.txt', ui_tour.read_lines(os.path.join(part, 'words.txt')))):
        with open(os.path.join(out, name), 'a', encoding='utf-8', newline='\n') as f:
            f.writelines(x + '\n' for x in its if not x.startswith('DONE'))
    return lines


def main(argv=None):
    ap = argparse.ArgumentParser(description='Screenshots of the IDE\'s menus, small dialogs and panes.')
    ap.add_argument('--install', metavar='DIR', help='installed layout')
    ap.add_argument('--package', metavar='FILE', help='a package to extract and run like --install')
    ap.add_argument('--platform', help='the layout (default: this machine\'s)')
    ap.add_argument('--out', required=True, metavar='DIR', help='folder for the pictures and the lines')
    ap.add_argument('--appearance', choices=('light', 'dark'), default='light',
                    help='the system\'s appearance (default: %(default)s)')
    ap.add_argument('--with-tour', action='store_true', help='the IDE tour\'s own steps too, before the added ones')
    ap.add_argument('--only', default='', help='comma-separated steps to run (default: all)')
    ap.add_argument('--scale', type=int, default=100, metavar='PERCENT',
                    help='Windows and Linux: how large the system shows everything (default: %(default)s)')
    ap.add_argument('--gtk-theme', metavar='NAME', help='Linux: as ui_tour.py\'s')
    ap.add_argument('--timeout', type=int, default=3600,
                    help='seconds for each session of the IDE (default: %(default)s)')
    args = ap.parse_args(argv)
    if bool(args.install) == bool(args.package):
        ap.error('pass --install or --package')
    if args.scale != 100 and sys.platform.startswith('linux') and not os.environ.get('DISPLAY'):
        # (the Xvfb that ui_tour.py starts has no room for it)
        if not shutil.which('xvfb-run'):
            ap.error('no DISPLAY and no xvfb-run')
        size = 'x'.join(str(x * args.scale // 100) for x in ROOM)
        return subprocess.call(['xvfb-run', '-a', '-s', '-screen 0 %sx24' % size, sys.executable,
                                os.path.abspath(__file__)] + (sys.argv[1:] if argv is None else list(argv)))

    with open(ui_tour.SCRIPT, encoding='utf-8') as f:
        tour = f.read()
    with open(STEPS, encoding='utf-8') as f:
        more = f.read()
    names = all_steps(tour, more, args.with_tour)
    if args.only:
        only = args.only.split(',')
        unknown = [x for x in only if x not in names]
        if unknown:
            ap.error('no step %s (kMoreSteps in %s%s)' % (
                ', '.join(unknown), os.path.basename(STEPS), ', and the tour\'s kSteps' if args.with_tour else ''))
        names = [x for x in names if x in only]

    out = os.path.abspath(args.out)
    if os.path.isdir(out):
        shutil.rmtree(out)
    os.makedirs(os.path.join(out, 'shots'))
    script = os.path.join(out, 'ui-tour-with-more.livecodescript')
    with open(script, 'w', encoding='utf-8', newline='\n') as f:
        f.write(compose(tour, more, args.with_tour, args.scale))
    common = ['--script', script, '--appearance', args.appearance, '--timeout', str(args.timeout)]
    for option, value in (('--install', args.install), ('--package', args.package), ('--platform', args.platform),
                          ('--gtk-theme', args.gtk_theme)):
        if value:
            common += [option, value]

    # (the pictures are in the folder. A workflow's log has them as well, as
    # it has the tour's, for who cannot download what it uploads; anywhere
    # else they would only be in the way)
    printed = ui_tour.print_image
    if os.environ.get('GITHUB_ACTIONS') != 'true':
        ui_tour.print_image = lambda name, path: None
    left, session, failed, finished = names, 0, False, False
    system = this_system()
    try:
        if args.scale != 100:
            system.enlarge(args.scale)
        for title in system.clear():
            log('Minimized while the IDE runs: %s' % (title or '(a window with no title)'))
        while left:
            session += 1
            part = os.path.join(out, 'session-%d' % session)
            watcher = Watcher(part, system)
            watcher.start()
            try:
                failed = bool(ui_tour.main(common + ['--only', ','.join(left), '--out', part])) or failed
            finally:
                watcher.stop()
            lines = add_session(part, out)
            finished = not watcher.stalled and any(x.startswith('DONE') for x in lines)
            if finished:
                break
            left, stopped = steps_left(left, lines)
            failed = True
            if stopped:
                line = 'STEP %s FAILED the session of the IDE ended in it' % stopped
                log(line)
                with open(os.path.join(out, 'tour.txt'), 'a', encoding='utf-8', newline='\n') as f:
                    f.write(line + '\n')
                finished = not left
    except HandError as e:
        log('%s: %s' % (os.path.basename(__file__), e))
        return 1
    finally:
        ui_tour.print_image = printed
        system.restore()
    words = ui_tour_words.lines(out)
    log('::group::Words that do not fit, lie over others or can hardly be read (%d)' % len(words))
    for x in words:
        log(x)
    log('::endgroup::')
    with open(os.path.join(out, 'tour.txt'), 'a', encoding='utf-8', newline='\n') as f:
        f.writelines(x + '\n' for x in words + (['DONE'] if finished else []))
    lines = ui_tour.read_lines(os.path.join(out, 'tour.txt'))
    lost = [x.split()[1] for x in lines if x.startswith('STEP ') and ' FAILED' in x]
    errors = sum(x.startswith('ERROR ') for x in lines)
    if lost or errors:
        failed = True
    if args.scale != 100 and drawn_at(lines) != args.scale:
        failed = True
        log('The IDE drew at %s percent, not at %d: these are not pictures of a scaled screen.' % (
            drawn_at(lines), args.scale))
    log('The added IDE screenshots (%s): %d pictures, %d session(s) of the IDE, %s%s.' % (
        args.appearance, len(os.listdir(os.path.join(out, 'shots'))), session,
        'not done: ' + ', '.join(lost) if lost else 'every step done' if finished else 'not every step done',
        ', %d script error(s) in the IDE\'s windows' % errors if errors else ''))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
