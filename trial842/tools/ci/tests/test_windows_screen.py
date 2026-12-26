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

"""tools/ci/windows_screen.py without Windows: with a stand-in for user32.dll
that has two screens and answers as Windows does.

  python3 -m unittest discover -s tools/ci/tests
"""

import ctypes
import importlib.util
import os
import struct
import unittest
from unittest import mock

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
SPEC = importlib.util.spec_from_file_location('windows_screen', os.path.join(ROOT, 'tools', 'ci', 'windows_screen.py'))
ws = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(ws)

# The sizes that the main screen can have; for each the scale that Windows
# recommends and the largest one, both as places in SCALES
SIZES = {(640, 480): (0, 0), (1024, 768): (0, 0), (1280, 1024): (0, 1), (1920, 1080): (0, 3), (2560, 1600): (2, 5)}


class User32:
    """What windows_screen calls of user32.dll. The main screen is the second
    of two, as the names of the first would be the wrong ones."""
    MAIN, OTHER = (b'adapter2', 7), (b'adapter1', 0)

    def __init__(self, size=(1024, 768), percent=100, sizes=SIZES, broken=()):
        self.sizes, self.now, self.broken, self.calls = sizes, size, broken, []
        self.step = ws.SCALES.index(percent) - sizes[size][0]

    @property
    def percent(self):
        return ws.SCALES[self.sizes[self.now][0] + self.step]

    def limits(self):
        recommended, most = self.sizes[self.now]
        return -recommended, most - recommended

    def SetProcessDpiAwarenessContext(self, context):
        self.calls.append('aware')
        return 1

    def EnumDisplaySettingsW(self, device, which, mode):
        mode = mode._obj
        assert device is None and mode.size == ctypes.sizeof(ws.Mode) == 220
        # (Windows names each size several times, for other colours and rates)
        every = [x for x in self.sizes for _ in range(2)]
        if which != 0xFFFFFFFF and which >= len(every):
            return 0
        mode.width, mode.height = self.now if which == 0xFFFFFFFF else every[which]
        return 1

    def ChangeDisplaySettingsW(self, mode, flags):
        mode = mode._obj
        size = (mode.width, mode.height)
        if 'size' in self.broken or size not in self.sizes or mode.fields != 0x180000 or flags:
            return -2
        self.now = size
        self.calls.append(size)
        # the scale stays as many steps from the one recommended for this size
        self.step = min(max(self.step, self.limits()[0]), self.limits()[1])
        return 0

    def GetDisplayConfigBufferSizes(self, flags, paths, modes):
        assert flags == 2
        paths._obj.value, modes._obj.value = 2, 4
        return 5 if 'names' in self.broken else 0

    def QueryDisplayConfig(self, flags, paths, path, modes, mode, topology):
        assert flags == 2 and topology is None and len(path) == 2 * 72 and len(mode) == 4 * 64
        for i, ((adapter, number), left) in enumerate(((self.OTHER, -1920), (self.MAIN, 0))):
            struct.pack_into('<8s2I', path, 72 * i, adapter, number, 2 * i + 1)
            # the target of each comes first (the signal it is sent), then its
            # source, which has a place
            struct.pack_into('<2I8s', mode, 64 * 2 * i, 2, number + 100, adapter)
            struct.pack_into('<2I8s3I2i', mode, 64 * (2 * i + 1), 1, number, adapter, 1920, 1080, 4, left, 0)
        if 'main' in self.broken:
            struct.pack_into('<i', mode, 64 * 3 + 28, 5)
        return 0

    def header(self, told, kind):
        assert struct.unpack_from('<iI8sI', told.raw, 0) == (kind, len(told)) + self.MAIN

    def DisplayConfigGetDeviceInfo(self, asked):
        self.header(asked, -3)
        least, most = self.limits()
        struct.pack_into('<3i', asked, 20, least, self.step, most)
        return 31 if 'scale' in self.broken else 0

    def DisplayConfigSetDeviceInfo(self, told):
        self.header(told, -4)
        step, = struct.unpack_from('<i', told.raw, 20)
        if 'set' in self.broken or not self.limits()[0] <= step <= self.limits()[1]:
            return 87
        self.step = step
        self.calls.append(self.percent)
        return 0


class TheScreen(unittest.TestCase):
    def set_scale(self, to, **k):
        user = User32(**k)
        return user, ws.set_scale(to, user, settle=0)

    def test_a_small_screen_is_made_larger_first_and_put_back(self):
        user, restore = self.set_scale(150)
        self.assertEqual((user.now, user.percent), ((1920, 1080), 150))
        restore()
        self.assertEqual((user.now, user.percent), ((1024, 768), 100))
        self.assertEqual(user.calls, ['aware', (1920, 1080), 150, (1024, 768)])

    def test_a_screen_that_can_have_the_scale_keeps_its_size(self):
        user, restore = self.set_scale(175, size=(1920, 1080), percent=125)
        self.assertEqual((user.now, user.percent), ((1920, 1080), 175))
        restore()
        self.assertEqual((user.now, user.percent), ((1920, 1080), 125))
        self.assertEqual(user.calls, ['aware', 175, 125])
        # (a small one too, if it can)
        self.assertEqual(self.set_scale(125, size=(1280, 1024))[0].calls, ['aware', 125])

    def test_the_steps_are_counted_from_the_recommended_scale(self):
        user, restore = self.set_scale(100, size=(2560, 1600), percent=150)
        self.assertEqual((user.step, user.percent), (-2, 100))
        restore()
        self.assertEqual((user.step, user.percent), (0, 150))

    def test_what_the_screen_cannot_have_is_an_error_and_changes_nothing(self):
        for percent in (200, 110):
            user = User32()
            with self.assertRaisesRegex(OSError, r'a screen of \d+x\d+ cannot have %d percent, only 100' % percent):
                ws.set_scale(percent, user, settle=0)
            self.assertEqual((user.now, user.percent), ((1024, 768), 100))
        # one that cannot be larger
        user = User32(sizes={(1024, 768): (0, 0)})
        with self.assertRaisesRegex(OSError, 'a screen of 1024x768 cannot have 150 percent, only 100$'):
            ws.set_scale(150, user, settle=0)
        self.assertEqual(user.calls, ['aware'])

    def test_each_refusal_of_windows_is_told(self):
        for broken, said in (('size', r'the screen cannot be made 1920x1080 \(-2\)'),
                             ('names', r'Windows does not tell its screens \(5\)'),
                             ('main', 'Windows names no main screen'),
                             ('scale', r'Windows does not tell the scale of the screen \(31\)'),
                             ('set', r'the screen does not take 150 percent \(87\)')):
            user = User32(broken=(broken,))
            with self.assertRaisesRegex(OSError, said):
                ws.set_scale(150, user, settle=0)
            self.assertEqual((user.now, user.percent), ((1024, 768), 100), broken)

    def test_every_program_gets_time_to_see_it(self):
        with mock.patch.object(ws.time, 'sleep') as slept:
            ws.set_scale(150, User32())
        self.assertEqual([x[0][0] for x in slept.call_args_list], [ws.SETTLE] * 2)


class TheManifest(unittest.TestCase):
    def test_the_ides_own_goes_into_the_program(self):
        kernel = mock.Mock()
        kernel.BeginUpdateResourceW.return_value = 77
        ws.draw_in_pixels('C:\\engine.exe', kernel)
        kernel.BeginUpdateResourceW.assert_called_once_with('C:\\engine.exe', 0)
        handle, kind, number, language, text, size = kernel.UpdateResourceW.call_args[0]
        self.assertEqual((handle, kind, number, language, size), (77, 24, 1, 0x409, len(text)))
        self.assertIn(b'<dpiAware>true</dpiAware>', text)
        kernel.EndUpdateResourceW.assert_called_once_with(77, 0)

    def test_a_program_that_does_not_take_it_is_an_error(self):
        for call in ('BeginUpdateResourceW', 'UpdateResourceW', 'EndUpdateResourceW'):
            kernel = mock.Mock()
            getattr(kernel, call).return_value = 0
            with self.assertRaisesRegex(OSError, 'engine.exe does not take another manifest'):
                ws.draw_in_pixels('engine.exe', kernel)


if __name__ == '__main__':
    unittest.main()
