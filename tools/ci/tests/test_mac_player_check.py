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

"""tools/ci/mac_player_check.py without a Mac: that a player which does all as it should
passes each check, and one that differs in one thing fails the check of that, with a
stand-in for the engine; how the films are made, and that the Mac builds run it.

  python3 -m unittest discover -s tools/ci/tests
"""

import contextlib
import io
import os
import re
import subprocess
import sys
import unittest
import wave
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(HERE, '..'))
import mac_player_check as mpc  # noqa: E402
from clipboard_exchange import Wrong  # noqa: E402


class Player(mpc.PlayerTest):
    """A test whose engine does what each script is there for, as macOS does it. "wrong" says
    what of that comes out otherwise."""
    def __init__(self, **wrong):
        super().__init__('engine', '/films')
        self.wrong, self.scripts = wrong, []
        self.do = self.play
        self.engine.quit = lambda: wrong.get('quits', 0)

    def play(self, script, seconds=60):
        self.scripts.append(script)
        said = self.answer(script)
        return said.encode('latin-1')

    def value(self, script, name):
        """What the script sets a property of the player to"""
        found = re.findall(r'^set the %s of player "Film" to (.*)$' % name, script, re.M)
        return found[-1].replace(' & return & ', '\n').replace('"', '') if found else None

    def film_of(self, script):
        name = os.path.basename(self.value(script, 'filename'))
        return dict(mpc.OF_A_FILM.get(name, mpc.OF_NO_FILM), **self.wrong.get('film', {}))

    def answer(self, script):
        if 'still here' in script:
            return 'still here' if not self.wrong.get('ends') else 'ERROR'
        if 'i mod 4' in script:
            return str(self.wrong.get('last', mpc.END))
        if 'repeat for each item tName' in script:
            return ''.join('%s=%s;' % (name, self.film_of(script)[name]) for name in mpc.SAID)
        if 'set the enabledTracks' in script:
            return self.tracks(script)
        if 'binaryDecode' in script:
            return self.wrong.get('shown', '229,32,0 117,251,76 24,33,245 229,32,0 ')
        if 'pointer tool' in script:
            return self.wrong.get('tools', '300 300 540 780 ')
        if 'leftBalance' in script:
            return self.wrong.get('balance', '60 100 30')
        if 'play pause' in script:
            return '300 %s %s %s' % (self.wrong.get('while paused', 300), self.wrong.get('afterwards', 590), ' '.join(
                ['playStarted:-', 'currentTimeChanged:290', 'playPaused:-', 'playStarted:-', 'currentTimeChanged:590']))
        return self.told(script) if 'tTook' in script else ''

    def tracks(self, script):
        """A list with a track that is not there ends before that"""
        there = self.film_of(script)['enabledTracks'].split('/')
        chosen = []
        for track in self.value(script, 'enabledTracks').split('\n'):
            if track not in there:
                break
            chosen.append(track)
        left = '/'.join(sorted(chosen)) if not self.wrong.get('tracks') else '/'.join(there)
        if 'tAll' not in script:
            return left
        return '|'.join(('/'.join(there), left, self.film_of(script)['tracks']))

    def told(self, script):
        """What a player tells, 18 units at a time"""
        rate = float(self.value(script, 'playRate') or 1)
        now = int(self.value(script, 'currentTime') or 0)
        low, high = (int(self.value(script, n) or d) for n, d in (('startTime', 0), ('endTime', mpc.END)))
        again = self.value(script, 'looping') is not None and not self.wrong.get('once')
        lasts = int(re.search(r'tBegan \+ (\d+)', script)[1]) * 6 // 10
        at = max(now, low)
        calls = [line.split(',') for line in (self.value(script, 'callbacks') or '').split('\n') if line]
        told, gone = ['playStarted:-'], 0
        while gone < lasts:
            told.append('currentTimeChanged:%d' % at)
            for time, name in self.wrong.get('calls', lambda c: c)(calls):
                if at <= int(time) < at + 18 * rate:
                    told.append('%s:%d' % (name, int(time) + self.wrong.get('late', 1)))
            at, gone = at + int(18 * rate), gone + 18
            if not low <= at < high:
                if not again:
                    break
                at = low
        else:
            return '%s|%d|%d|false' % (' '.join(told), gone * 10 // 6, at)
        return '%s playStopped:-|%d|%d|%s' % (' '.join(self.wrong.get('times', lambda t: t)(told)),
                                              self.wrong.get('slower', 1) * gone * 10 // 6,
                                              self.wrong.get('end', high if rate > 0 else low), self.wrong.get('stopped', 'true'))


def failed(**wrong):
    """What each check that does not pass is about, and why, with a player that is wrong so"""
    out = {}
    for what, function in mpc.CHECKS:
        test = Player(**wrong)
        try:
            function(test)
        except Wrong as e:
            out[function.__name__] = str(e)
        finally:
            test.close()
    return out


class WhatIsWrong(unittest.TestCase):
    def test_a_player_that_is_right(self):
        self.assertEqual(failed(), {})

    def test_one_that_says_something_else_of_its_film(self):
        for name, value in (('duration', 1799), ('paused', 'false'), ('tracks', ''), ('playRate', 2)):
            got = failed(film={name: value})
            self.assertIn('said', got)
            self.assertIn('%s=%s' % (name, value), got['said'])
        self.assertEqual(set(failed(film={'tracks': ''})), {'said', 'tracks_at_once'})

    def test_one_whose_tracks_stay_as_they_are(self):
        self.assertEqual(set(failed(tracks=True)), {'tracks_at_once', 'tracks_chosen'})

    def test_one_that_ends_elsewhere(self):
        self.assertEqual(set(failed(end=900)), {'to_the_end', 'callbacks', 'selection', 'rates'})
        self.assertEqual(set(failed(stopped='false')), {'to_the_end', 'callbacks', 'selection', 'rates'})

    def test_one_whose_times_are_wrong(self):
        for what, times in (('not in order', lambda t: t[:20] + t[18:]), ('no time', lambda t: t[:1]),
                            ('how often', lambda t: t[:3]), ('how often', lambda t: t + t[-1:] * 200),
                            ('the first time', lambda t: t[:1] + t[40:]), ('the last time', lambda t: t[:60])):
            self.assertIn(what, failed(times=times)['to_the_end'])

    def test_one_that_is_too_slow_or_too_fast(self):
        for slower in (2, 0.5):
            self.assertIn('milliseconds', failed(slower=slower)['rates'])
        for slower in (4, 0.5):
            self.assertIn('milliseconds', failed(slower=slower)['to_the_end'])

    def test_callbacks(self):
        for calls in (lambda c: c[1:], lambda c: c + c[:1], lambda c: c and [['0', 'two']] + c):
            self.assertEqual(set(failed(calls=calls)), {'callbacks'})
        self.assertIn('the time of "one"', failed(late=400)['callbacks'])

    def test_a_selection_that_plays_only_once(self):
        self.assertEqual(set(failed(once=True)), {'selection'})

    def test_a_pause(self):
        self.assertIn('after a pause', failed(**{'while paused': 340})['paused'])
        # (the system knows a little later where the film stands)
        self.assertEqual(failed(**{'while paused': 301}), {})
        self.assertIn('after it went on', failed(afterwards=300)['paused'])

    def test_another_tool(self):
        # it goes on, it ends elsewhere, it is not started again, or stops once more
        for times in ('300 540 780 1020', '0 0 240 480', '300 300 300 300', '300 300 540 540'):
            self.assertEqual(set(failed(tools=times)), {'tools'})

    def test_what_it_shows(self):
        self.assertEqual(set(failed(shown='229,32,0 229,32,0 24,33,245 229,32,0 ')), {'pictures'})
        for text, colour in (('229,32,0', mpc.RED), ('117,251,76', mpc.GREEN), ('24,33,245', mpc.BLUE),
                             ('0,0,0', '0,0,0'), ('255,255,255', '255,255,255'), ('200,180,0', '200,180,0')):
            self.assertEqual(mpc.colour_of(text), colour)

    def test_the_balance(self):
        self.assertEqual(set(failed(balance='59 100 30')), {'balance'})

    def test_an_engine_that_is_gone_afterwards(self):
        self.assertEqual(set(failed(ends=True)), {'gone'})
        self.assertEqual(set(failed(last=0)), {'another'})
        self.assertEqual(set(failed(quits=-11)), {'quits'})


class TheFilms(unittest.TestCase):
    def setUp(self):
        self.test = mpc.PlayerTest('engine')
        self.addCleanup(self.test.close)

    def made(self, *returned):
        """What is run to make them, where each run ends so"""
        results = [subprocess.CompletedProcess([], status, b'why') for status in returned]
        with mock.patch.object(mpc.subprocess, 'run', side_effect=results) as ran:
            self.test.make_films()
        return [call[0][0] for call in ran.call_args_list]

    def test_they_are_made(self):
        built, *films = self.made(*[0] * (1 + len(mpc.FILMS)))
        self.assertEqual(built[0], 'clang++')
        self.assertTrue(os.path.isfile(next(word for word in built if word.endswith('.mm'))))
        self.assertEqual([[os.path.basename(film[1])] + film[2:] for film in films],
                         [[name, '3', *parts] for name, parts in mpc.FILMS.items()])
        with wave.open(self.test.film('noise.wav')) as f:
            self.assertEqual((f.getnframes(), f.getframerate(), f.getnchannels()), (3 * 44100, 44100, 2))
        self.assertEqual(sorted(os.listdir(self.test.films)), ['noise.wav', 'text.mov'])

    def test_why_they_could_not_be_made(self):
        with self.assertRaisesRegex(RuntimeError, 'could not be built: why'):
            self.made(1)
        os.rmdir(self.test.films)
        with self.assertRaisesRegex(RuntimeError, 'sound.mov could not be made: why'):
            self.made(0, 0, 1)

    def test_what_is_said_of_each(self):
        self.assertEqual(set(mpc.OF_A_FILM), set(mpc.FILMS) | {'noise.wav'})
        for name, said in list(mpc.OF_A_FILM.items()) + [('', mpc.OF_NO_FILM)]:
            self.assertEqual(set(said), set(mpc.SAID), name)
        for name, parts in mpc.FILMS.items():
            self.assertEqual([track.split(',')[1] for track in mpc.OF_A_FILM[name]['tracks'].split('/')],
                             [{'pictures': 'vide', 'sound': 'soun'}[part] for part in parts])


class TheRun(unittest.TestCase):
    def said(self, arguments, platform='darwin', **patches):
        with mock.patch.object(sys, 'platform', platform), contextlib.redirect_stdout(io.StringIO()) as out, \
                mock.patch.multiple(mpc.PlayerTest, **patches) if patches else contextlib.nullcontext():
            return mpc.main(arguments), out.getvalue()

    def test_it_is_for_a_mac_only(self):
        self.assertEqual(self.said(['--engine', 'x'], 'linux'), (0, 'This check is for a Mac only\n'))

    def test_an_engine_that_is_not_there(self):
        self.assertEqual(self.said(['--engine', '/none']), (1, 'FAIL missing: /none\n'))

    def test_films_that_could_not_be_made(self):
        status, said = self.said(['--engine', __file__], make_films=mock.Mock(side_effect=RuntimeError('no film')))
        self.assertEqual((status, said), (1, 'FAIL the films: no film\n'))

    def test_a_text_in_a_script(self):
        self.assertEqual(mpc.expression('a "b"\nc'), '"a " & quote & "b" & quote & "" & return & "c"')

    def test_the_mac_builds_run_it(self):
        with open(os.path.join(ROOT, '.github', 'workflows', 'build-macos.yml'), encoding='utf-8') as f:
            workflow = f.read()
        step = workflow[workflow.index('- name: Players'):]
        step = step[:step.index('\n      - name: ', 10)]
        self.assertIn('python3 tools/ci/mac_player_check.py --engine', step)
        self.assertIn('if: ${{ !cancelled() }}', step)
        self.assertNotIn('continue-on-error', step)


if __name__ == '__main__':
    unittest.main()
