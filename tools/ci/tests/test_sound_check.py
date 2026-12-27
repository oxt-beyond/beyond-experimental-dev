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

"""What tools/ci/sound_check.py hears, and the files of tones that it plays."""

import array
import io
import os
import struct
import subprocess
import sys
import unittest
import wave
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))

import sound_check as check  # noqa: E402


def heard(*parts):
    """What comes from PulseAudio for these (seconds, left, right)"""
    out = array.array('h')
    for seconds, left, right in parts:
        for frame in check.samples(seconds, check.RATE, [left or (1, 0), right or (1, 0)]):
            out.extend(int(round(value * 32767)) for value in frame)
    return out


class Ears(unittest.TestCase):

    def test_silence_is_no_sound(self):
        self.assertEqual([], check.sounds(heard((0.5, None, None))))
        self.assertEqual([], check.sounds(array.array('h')))

    def test_a_tone_has_a_length_a_height_and_a_loudness(self):
        (seconds, left, right), = check.sounds(heard((0.2, None, None), (0.6, (440, 50), (880, 25)), (0.2, None, None)))
        self.assertAlmostEqual(0.6, seconds, delta=0.05)
        self.assertAlmostEqual(440, left[0], delta=5)
        self.assertAlmostEqual(50, left[1], delta=2)
        self.assertAlmostEqual(880, right[0], delta=5)
        self.assertAlmostEqual(25, right[1], delta=2)

    def test_two_sounds_are_two(self):
        self.assertEqual(2, len(check.sounds(heard((0.3, (440, 50), (440, 50)), (0.3, (660, 50), (660, 50))))))
        self.assertEqual(2, len(check.sounds(heard((0.3, (440, 50), (440, 50)), (0.1, None, None),
                                                   (0.3, (440, 50), (440, 50))))))

    def test_what_is_wrong_is_heard(self):
        wanted = [(0.6, (440, 50), (440, 50))]

        def right(*parts):
            return check.as_wanted(wanted, check.sounds(heard(*parts)))
        self.assertTrue(right((0.6, (440, 50), (440, 50))))
        self.assertFalse(right((0.6, None, None)))
        self.assertFalse(right((0.4, (440, 50), (440, 50))))
        self.assertFalse(right((0.6, (440, 25), (440, 25))))
        self.assertFalse(right((0.6, (480, 50), (480, 50))))
        self.assertFalse(right((0.6, (440, 50), None)))
        self.assertFalse(right((0.6, (440, 50), (440, 50)), (0.2, None, None), (0.6, (440, 50), (440, 50))))


class Files(unittest.TestCase):

    def test_wav(self):
        for width in (1, 2, 3):
            data = check.wav(0.1, [(440, 50), (880, 25)], rate=8000, width=width)
            with wave.open(io.BytesIO(data)) as file:
                self.assertEqual((2, width, 8000, 800), file.getparams()[:4])
                self.assertEqual(check.packed(check.samples(0.1, 8000, [(440, 50), (880, 25)]), width,
                                              'unsigned' if width == 1 else '<'), file.readframes(800))

    def test_snd_and_aiff_say_how_long_they_are(self):
        data = check.snd(0.1, [(440, 50)])
        self.assertEqual((b'.snd', 24, 1600, 3, 8000, 1), struct.unpack('>4s5I', data[:24]))
        self.assertEqual(24 + 1600, len(data))
        data = check.aiff(0.1, [(440, 50)], rate=8000)
        self.assertEqual(len(data) - 8, struct.unpack('>I', data[4:8])[0])
        at = data.index(b'SSND')
        self.assertEqual(len(data) - at - 8, struct.unpack('>I', data[at + 4:at + 8])[0])

    def test_words_before_the_sound_do_not_change_it(self):
        with wave.open(io.BytesIO(check.wav(0.1, [(440, 50)], notes=b'Hello'))) as file:
            self.assertEqual(check.packed(check.samples(0.1, 22050, [(440, 50)]), 2, '<'), file.readframes(9999))

    def test_mulaw(self):
        # (G.711's own: silence, and the loudest there is)
        self.assertEqual([0xff, 0x80, 0x00], [check.mulaw(value) for value in (0, 1, -1)])

    def test_scenarios_play_files_that_there_are(self):
        for name, does, wanted in check.SCENARIOS:
            with self.subTest(name):
                self.assertTrue(any(check.quoted(file) in does for file in check.FILES))
                self.assertTrue(wanted)


class ScriptTests(unittest.TestCase):

    def result_of(self, said, status=0):
        """Whether a file of script tests is right when each of them says this"""
        done = said if isinstance(said, Exception) else [subprocess.CompletedProcess([], status, said.encode(), b'')] * 99
        with mock.patch.object(check, 'run', side_effect=done):
            return [ok for ok, _ in check.script_tests('engine', False, None)]

    def test_one_that_skips_itself_is_wrong(self):
        self.assertEqual([True] * 3, self.result_of('ok - it plays\n'))
        self.assertEqual([True] * 3, self.result_of('ok - Test # SKIP test requires platform :Linux\n'))
        self.assertEqual([False] * 3, self.result_of('ok - it plays # SKIP there is nothing to play a sound on\n'))

    def test_one_that_fails_is_wrong(self):
        self.assertEqual([False] * 3, self.result_of('ok - it plays\nnot ok - it ends\n'))
        self.assertEqual([False] * 3, self.result_of('ok - it plays\n', -11))
        self.assertEqual([False] * 3, self.result_of(subprocess.TimeoutExpired('engine', 90)))


if __name__ == '__main__':
    unittest.main()
