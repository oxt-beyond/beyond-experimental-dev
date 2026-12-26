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

"""Windows' main screen at another scale, and an engine that draws in its
pixels: for checks of what the engine does at 125 percent and more, which most
screens that are sold today have, and no runner of GitHub's.

  set_scale(150)            the screen at 150 percent; what it returns puts the
                            screen back
  draw_in_pixels(program)   gives a copy of the engine the manifest of the
                            IDE's own engine. A standalone has it when it was
                            built with the Hi-DPI setting. Without it Windows
                            tells a program of 100 percent, whatever the screen
                            has, and enlarges its windows as pictures.

A program takes the scale that the screen has when it starts. A small screen
offers no scale above 100 percent, so it is made larger first (a runner's has
1024 by 768 pixels, and can have 1920 by 1080, with 175 percent at most).

The scale is asked for and set as Windows' Settings do it, with two requests of
DisplayConfigGetDeviceInfo and DisplayConfigSetDeviceInfo that Microsoft does
not document (-3 and -4). They count in steps from the scale that Windows
recommends for the screen. Only the Python 3 standard library is used.
"""

import ctypes
import os
import struct
import time

HERE = os.path.dirname(os.path.abspath(__file__))
MANIFEST = os.path.join(os.path.dirname(os.path.dirname(HERE)), 'engine', 'src', 'engine.manifest')

SCALES = (100, 125, 150, 175, 200, 225, 250, 300, 350, 400, 450, 500)
# The size a small screen gets, or the next larger one that it can have
LARGE = (1920, 1080)
# Seconds until every new program sees the change
SETTLE = 2

GET_SCALE, SET_SCALE = -3, -4
ACTIVE_PATHS, SOURCE_MODE = 2, 1
WIDTH_AND_HEIGHT = 0x180000
CURRENT = 0xFFFFFFFF


class Mode(ctypes.Structure):
    """DEVMODEW, of which only the size in pixels is used."""
    _fields_ = [('name', ctypes.c_uint16 * 32), ('version', ctypes.c_uint16 * 2), ('size', ctypes.c_uint16),
                ('extra', ctypes.c_uint16), ('fields', ctypes.c_uint32), ('place', ctypes.c_uint32 * 4),
                ('paper', ctypes.c_int16 * 5), ('form', ctypes.c_uint16 * 32), ('inch', ctypes.c_uint16),
                ('bits', ctypes.c_uint32), ('width', ctypes.c_uint32), ('height', ctypes.c_uint32),
                ('rest', ctypes.c_uint32 * 10)]


class Screen:
    """The main screen. user is user32.dll, or what stands in for it."""

    def __init__(self, user=None, settle=SETTLE):
        self.user, self.settle = user or ctypes.WinDLL('user32', use_last_error=True), settle
        # (else Windows tells this program too what it would like to hear)
        self.user.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))

    def size(self, which=CURRENT):
        """(width, height) in pixels: now, or as entry which of the sizes
        that the screen can have, None behind the last."""
        mode = Mode(size=ctypes.sizeof(Mode))
        return (mode.width, mode.height) if self.user.EnumDisplaySettingsW(None, which, ctypes.byref(mode)) else None

    def set_size(self, size):
        mode = Mode(size=ctypes.sizeof(Mode), fields=WIDTH_AND_HEIGHT, width=size[0], height=size[1])
        error = self.user.ChangeDisplaySettingsW(ctypes.byref(mode), 0)
        if error:
            raise OSError('the screen cannot be made %dx%d (%d)' % (size + (error,)))
        time.sleep(self.settle)

    def enlarge(self):
        """Makes a screen that is smaller than LARGE as large, if it can be."""
        sizes, which = set(), 0
        while self.size(which):
            sizes.add(self.size(which))
            which += 1
        large = [x for x in sizes if x[0] >= LARGE[0] and x[1] >= LARGE[1]]
        now = self.size()
        if large and (now[0] < LARGE[0] or now[1] < LARGE[1]):
            self.set_size(min(large, key=lambda x: x[0] * x[1]))

    def source(self):
        """The adapter (8 bytes) and the number of the main screen, the one
        whose upper left corner is at 0,0."""
        paths, modes = ctypes.c_uint32(), ctypes.c_uint32()
        error = self.user.GetDisplayConfigBufferSizes(ACTIVE_PATHS, ctypes.byref(paths), ctypes.byref(modes))
        path = ctypes.create_string_buffer(72 * max(1, paths.value))
        mode = ctypes.create_string_buffer(64 * max(1, modes.value))
        error = error or self.user.QueryDisplayConfig(ACTIVE_PATHS, ctypes.byref(paths), path, ctypes.byref(modes),
                                                      mode, None)
        if error:
            raise OSError('Windows does not tell its screens (%d)' % error)
        for i in range(paths.value):
            adapter, number, at = struct.unpack_from('<8s2I', path.raw, 72 * i)
            if at < modes.value:
                kind, x, y = struct.unpack_from('<I24x2i', mode.raw, 64 * at)
                if kind == SOURCE_MODE and (x, y) == (0, 0):
                    return adapter, number
        raise OSError('Windows names no main screen')

    def scale(self):
        """(the scale in percent, the largest that the screen can have)"""
        least, now, most = self._steps()
        return SCALES[now - least], SCALES[min(most - least, len(SCALES) - 1)]

    def _steps(self):
        asked = ctypes.create_string_buffer(struct.pack('<iI8sI3i', GET_SCALE, 32, *self.source(), 0, 0, 0), 32)
        error = self.user.DisplayConfigGetDeviceInfo(asked)
        if error:
            raise OSError('Windows does not tell the scale of the screen (%d)' % error)
        return struct.unpack_from('<3i', asked.raw, 20)

    def set_scale(self, percent):
        least, _, most = self._steps()
        if percent not in SCALES[:most - least + 1]:
            raise OSError('a screen of %dx%d cannot have %d percent, only %s'
                          % (self.size() + (percent, ', '.join(str(x) for x in SCALES[:most - least + 1]))))
        told = ctypes.create_string_buffer(
            struct.pack('<iI8sIi', SET_SCALE, 24, *self.source(), SCALES.index(percent) + least), 24)
        error = self.user.DisplayConfigSetDeviceInfo(told)
        if error:
            raise OSError('the screen does not take %d percent (%d)' % (percent, error))
        time.sleep(self.settle)


def set_scale(percent, user=None, settle=SETTLE):
    """Sets the main screen to a scale and returns a function that puts back
    what it was. OSError when the screen cannot have it; then nothing is
    changed."""
    screen = Screen(user, settle)
    size, (scale, most) = screen.size(), screen.scale()

    def restore():
        if screen.size() != size:
            screen.set_size(size)
        if screen.scale()[0] != scale:
            screen.set_scale(scale)
    try:
        if percent > most:
            screen.enlarge()
        screen.set_scale(percent)
    except OSError:
        restore()
        raise
    return restore


def draw_in_pixels(program, kernel=None):
    """Puts the IDE's engine's manifest into a program, a file of its own."""
    with open(MANIFEST, 'rb') as f:
        text = f.read()
    k = kernel or ctypes.WinDLL('kernel32', use_last_error=True)
    k.BeginUpdateResourceW.argtypes = [ctypes.c_wchar_p, ctypes.c_int]
    k.BeginUpdateResourceW.restype = ctypes.c_void_p
    k.UpdateResourceW.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_uint16, ctypes.c_char_p,
                                  ctypes.c_uint32]
    k.EndUpdateResourceW.argtypes = [ctypes.c_void_p, ctypes.c_int]
    # RT_MANIFEST, the first, in American English, as the engine is linked
    handle = k.BeginUpdateResourceW(program, 0)
    if not (handle and k.UpdateResourceW(handle, 24, 1, 0x409, text, len(text)) and k.EndUpdateResourceW(handle, 0)):
        raise OSError('%s does not take another manifest' % program)
