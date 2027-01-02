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

"""Check what the players of macOS say of a film, what they show and when, and what they
tell a script while they play.

  python3 tools/ci/mac_player_check.py --engine FILE [--log FILE] [--only WORDS]...

--engine is the program in Standalone-Community.app. The films are made here, with
tools/ci/mac-film.mm: three seconds of one colour after another, with a tone. The system
plays them in threads of its own, so some checks take a player away, or give it another
film, while it plays. Each of CHECKS says what it is about, and has what a script got from
the releases up to now.

The engine runs tools/ci/clipboard-exchange-check.livecodescript, which does the steps
of the check. Exit status 0 when every check passed, 1 otherwise.
"""

import math
import os
import struct
import subprocess
import sys
import wave

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from clipboard_exchange import Test, Wrong, arguments, checks_of, log, report, run, same  # noqa: E402

CHECKS = []
check = checks_of(CHECKS)

SECONDS = 3
# How far a film that has been stopped can still go: the system knows a little later where it
# stands, and says 296 after 295. (GitHub's Macs with an Intel processor hear of a film's time
# three times in a second, where the others do twenty times, and so the limits below are wide)
STANDS = 30
# The films, and their tracks in this order. (The times in a player are those of the file:
# 600 to a second in a film, and in a sound file as many as it has samples)
FILMS = {
    'film.mov': ('pictures', 'sound'),
    'sound.mov': ('sound',),
    'silent.mov': ('pictures',),
    'several.mov': ('sound', 'pictures', 'sound'),
}
END = SECONDS * 600
RATE = 44100
NO_FILM = {'text.mov': b'no film\n'}

# What a player says of its film: the names, and what each film's are where they differ
SAID = ('duration', 'timeScale', 'startTime', 'endTime', 'formattedWidth', 'formattedHeight', 'trackCount', 'mediaTypes',
        'tracks', 'enabledTracks', 'currentTime', 'paused', 'playRate', 'looping', 'loadedTime', 'playLoudness',
        'playSelection', 'mirrored')
AT_FIRST = {'duration': END, 'timeScale': 600, 'startTime': '', 'endTime': '', 'currentTime': 0, 'paused': 'true',
            'playRate': 0, 'looping': 'false', 'loadedTime': 0, 'playLoudness': 100, 'playSelection': 'false',
            'mirrored': 'false'}
# (the player's frame and its border are around the picture, and a sound has the smallest one)
WITH_PICTURES, WITHOUT = {'formattedWidth': 324, 'formattedHeight': 244}, {'formattedWidth': 4, 'formattedHeight': 4}
OF_A_FILM = {
    'film.mov': dict(AT_FIRST, **WITH_PICTURES, trackCount=2, mediaTypes='video,audio',
                     tracks='1,vide,0,1800/2,soun,0,1800', enabledTracks='1/2'),
    'sound.mov': dict(AT_FIRST, **WITHOUT, trackCount=1, mediaTypes='audio', tracks='1,soun,0,1800', enabledTracks='1'),
    'silent.mov': dict(AT_FIRST, **WITH_PICTURES, trackCount=1, mediaTypes='video', tracks='1,vide,0,1800',
                       enabledTracks='1'),
    'several.mov': dict(AT_FIRST, **WITH_PICTURES, trackCount=3, mediaTypes='video,audio',
                        tracks='1,soun,0,1800/2,vide,0,1800/3,soun,0,1800', enabledTracks='1/2/3'),
    'noise.wav': dict(AT_FIRST, **WITHOUT, duration=SECONDS * RATE, timeScale=RATE, trackCount=1, mediaTypes='audio',
                      tracks='1,soun,0,%d' % (SECONDS * RATE), enabledTracks='1'),
}
OF_NO_FILM = dict(AT_FIRST, duration=0, timeScale=0, formattedWidth=0, formattedHeight=0, trackCount=0, mediaTypes='',
                  tracks='', enabledTracks='', playRate=1)

# What the player's messages write down: a word each, and the time
MESSAGES = ('playStarted', 'playStopped', 'playPaused', 'currentTimeChanged')
CALLBACKS = (('one', 300), ('two', 600), ('three', 1200))
# The colours of the three seconds, in the order of the film's ("about" so: a picture goes
# through a JPEG and the screen's colours)
RED, GREEN, BLUE = 'red', 'green', 'blue'


def expression(text):
    """A text in a script, which has one line for each of its own"""
    return ' & return & '.join(' & quote & '.join('"%s"' % part for part in line.split('"')) for line in text.split('\n'))


def heard():
    """The script of a player that writes down what it is told"""
    lines = []
    for message in MESSAGES:
        lines += ['on %s pTime' % message, 'note "%s", pTime' % message, 'pass %s' % message, 'end %s' % message]
    for name, _ in CALLBACKS:
        lines += ['on %s' % name, 'note "%s", the currentTime of me' % name, 'end %s' % name]
    lines += ['on note pWhat, pTime', 'if pTime is empty then put "-" into pTime',
              'set the uHeard of stack "Exchange" to (the uHeard of stack "Exchange") & pWhat & ":" & pTime & space',
              'end note']
    return '\n'.join(lines)


class PlayerTest(Test):
    """An engine with a player, and a folder with the films"""
    def __init__(self, engine, films=None):
        super().__init__(engine, {})
        self.films = films or self.path('films')

    def make_films(self):
        os.makedirs(self.films)
        maker = self.path('film')
        built = subprocess.run(['clang++', '-std=c++17', '-fobjc-arc', '-Wall', '-Wno-deprecated-declarations',
                                os.path.join(HERE, 'mac-film.mm'), '-o', maker, '-framework', 'AVFoundation', '-framework',
                                'CoreMedia', '-framework', 'CoreVideo', '-framework', 'Foundation'],
                               stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        if built.returncode != 0:
            raise RuntimeError('tools/ci/mac-film.mm could not be built: ' + built.stdout.decode(errors='replace'))
        for name, parts in FILMS.items():
            made = subprocess.run([maker, self.film(name), str(SECONDS), *parts], stdout=subprocess.PIPE,
                                  stderr=subprocess.STDOUT, timeout=200)
            if made.returncode != 0:
                raise RuntimeError('%s could not be made: %s' % (name, made.stdout.decode(errors='replace')))
        for name, data in NO_FILM.items():
            with open(self.film(name), 'wb') as f:
                f.write(data)
        with wave.open(self.film('noise.wav'), 'wb') as f:
            f.setnchannels(2)
            f.setsampwidth(2)
            f.setframerate(RATE)
            f.writeframes(b''.join(struct.pack('<h', int(3000 * math.sin(i * 2 * math.pi * 440 / RATE))) * 2
                                   for i in range(SECONDS * RATE)))

    def film(self, name):
        return os.path.join(self.films, name)

    def asked(self, script, seconds=60):
        """What a script says, as text"""
        return self.do(script, seconds).decode('latin-1')

    def player(self, name, more='', before=''):
        """A script that gives this film to a new player "Film", with these lines before that and after it"""
        return '\n'.join(['if there is a player "Film" then delete player "Film"', 'set the uHeard of stack "Exchange" to empty',
                          'create player "Film"', 'set the rect of player "Film" to 20,120,340,360',
                          'set the script of player "Film" to ' + expression(heard()), *before.splitlines(),
                          'set the filename of player "Film" to ' + expression(self.film(name)), more])

    def plays(self, name, more='', before='', seconds=20):
        """What the player tells from its start to its end, or for so many seconds, as (word, time), and then how long
        that took, its time and whether it has stopped. A "-" is no time."""
        said = self.asked(self.player(name, before=before, more=more) + '\nput the milliseconds into tBegan\n'
                          'start player "Film"\nrepeat until the milliseconds > tBegan + %d or '
                          '"playStopped" is in the uHeard of stack "Exchange"\nwait 20 milliseconds with messages\nend repeat\n'
                          'put the milliseconds - tBegan into tTook\nwait 300 milliseconds with messages\n'
                          'say the uHeard of stack "Exchange" & "|" & tTook & "|" & the currentTime of player "Film" & "|" & '
                          'the paused of player "Film"' % (seconds * 1000), seconds + 30)
        told, took, now, stopped = said.split('|')
        told = [tuple(word.split(':')) for word in told.split()]
        return [(word, time if time == '-' else int(time)) for word, time in told], int(took), int(now), stopped


def times(told):
    """The times that the player has told while it played"""
    out = [time for word, time in told if word == 'currentTimeChanged']
    if not out:
        raise Wrong('it told no time while it played')
    return out


def words(told):
    """What it has told but for these, in order"""
    return [word for word, _ in told if word != 'currentTimeChanged']


def same_order(numbers, what, turned=False):
    """Numbers that go up, or down if they are turned"""
    if sorted(numbers, reverse=turned) != numbers:
        raise Wrong('%s go %s, not in order' % (what, numbers))


def between(number, low, high, what):
    if not low <= number <= high:
        raise Wrong('%s is %s, not from %s to %s' % (what, number, low, high))


# ------------------------------------------------------------------- what it says of its film

def about(test, name):
    """What a player says of this film, by the names of SAID"""
    said = test.asked(test.player(name) + '\nrepeat for each item tName in %s\n'
                      'get the tName of player "Film"\nreplace return with "/" in it\n'
                      'put tName & "=" & it & ";" after tAll\nend repeat\nsay tAll' % expression(','.join(SAID)))
    return dict(part.split('=') for part in said.rstrip(';').split(';'))


def same_said(got, wanted, name):
    same('; '.join('%s=%s' % (k, v) for k, v in got.items() if v != str(wanted[k])),
         '; '.join('%s=%s' % (k, wanted[k]) for k, v in got.items() if v != str(wanted[k])), 'what it says of ' + name)


@check('what a player says of a film, a sound, and a file that is neither')
def said(test):
    for name, wanted in OF_A_FILM.items():
        same_said(about(test, name), wanted, name)
    for name in ('none.mov', *NO_FILM):
        same_said(about(test, name), OF_NO_FILM, name)


@check('the tracks of a film that a player has just been given')
def tracks_at_once(test):
    # (the system is ready with them some time after the film is there, and not always the same)
    for _ in range(5):
        for name, wanted in OF_A_FILM.items():
            first = wanted['enabledTracks'].split('/')[0]
            got = test.asked(test.player(name, 'get the enabledTracks of player "Film"\nput it into tAll\n'
                                         'set the enabledTracks of player "Film" to %s\n'
                                         'put "|" & the enabledTracks of player "Film" & "|" & the tracks of player "Film" '
                                         'after tAll\nreplace return with "/" in tAll\nsay tAll' % first))
            same(got, '|'.join((wanted['enabledTracks'], first, wanted['tracks'])), 'the tracks of ' + name)


@check('tracks that are not enabled, and that a film has not got')
def tracks_chosen(test):
    for tracks, left in (('2', '2'), ('1/3', '1/3'), ('', ''), ('3/2/1', '1/2/3'), ('7', ''), ('2/7/3', '2')):
        got = test.asked(test.player('several.mov', 'set the enabledTracks of player "Film" to %s\n'
                                     'get the enabledTracks of player "Film"\nreplace return with "/" in it\nsay it' %
                                     expression(tracks.replace('/', '\n'))))
        same(got, left, 'what is enabled after "%s"' % tracks)


# ------------------------------------------------------------------- what it tells while it plays

@check('a film plays to its end, and the script is told')
def to_the_end(test):
    for name, before in (('film.mov', ''), ('sound.mov', ''), ('silent.mov', ''),
                         ('film.mov', 'set the alwaysBuffer of player "Film" to true')):
        told, took, now, stopped = test.plays(name, before=before)
        same(words(told), ['playStarted', 'playStopped'], 'what %s told' % name)
        same((now, stopped), (END, 'true'), 'its end')
        same_order(times(told), 'the times')
        between(len(times(told)), 3, 200, 'how often %s told its time' % name)
        between(times(told)[0], 0, 600, 'the first time')
        between(times(told)[-1], 1200, END, 'the last time')
        between(took, 900 * SECONDS, 3000 * SECONDS, 'how many milliseconds it took')


@check('callbacks come in their order, each once and at its time')
def callbacks(test):
    lines = '\n'.join('%d,%s' % (time, name) for name, time in CALLBACKS) + '\n%d,never' % (END * 2)
    told, _, now, stopped = test.plays('film.mov', 'set the callbacks of player "Film" to ' + expression(lines))
    same(words(told), ['playStarted', 'one', 'two', 'three', 'playStopped'], 'what it told')
    for name, time in CALLBACKS:
        between(dict(told)[name], time, time + 300, 'the time of "%s"' % name)
    same((now, stopped), (END, 'true'), 'its end')


@check('a selection plays from its start to its end, once or again and again')
def selection(test):
    lines = ('set the startTime of player "Film" to 1000\nset the endTime of player "Film" to 1500\n'
             'set the playSelection of player "Film" to true\n')
    told, _, now, stopped = test.plays('film.mov', lines)
    same(words(told), ['playStarted', 'playStopped'], 'what it told')
    same((now, stopped), (1500, 'true'), 'its end')
    same_order(times(told), 'the times')
    between(min(times(told)), 1000, 1300, 'the first time')
    told, _, now, stopped = test.plays('film.mov', lines + 'set the looping of player "Film" to true', seconds=4)
    same((words(told), stopped), (['playStarted'], 'false'), 'what it told')
    between(min(times(told)), 990, 1300, 'the first time')
    between(max(times(told)), 1200, 1600, 'the last time')
    turns = sum(after < before for before, after in zip(times(told), times(told)[1:]))
    between(turns, 2, 7, 'how often it began again')


@check('a film plays twice as fast, and backwards')
def rates(test):
    told, took, now, stopped = test.plays('film.mov', 'set the playRate of player "Film" to 2')
    same((words(told), now, stopped), (['playStarted', 'playStopped'], END, 'true'), 'what it told')
    between(took, 400 * SECONDS, 950 * SECONDS, 'how many milliseconds it took')
    told, _, now, stopped = test.plays('film.mov', 'set the currentTime of player "Film" to 1700\n'
                                    'set the playRate of player "Film" to -1')
    same((words(told), now, stopped), (['playStarted', 'playStopped'], 0, 'true'), 'what it told')
    same_order(times(told), 'the times', turned=True)


@check('a film stands still while it is paused, and goes on')
def paused(test):
    got = test.asked(test.player('film.mov', 'start player "Film"\nwait 800 milliseconds with messages\n'
                                 'play pause player "Film"\nput the currentTime of player "Film" into tOne\n'
                                 'wait 500 milliseconds with messages\nput the currentTime of player "Film" into tTwo\n'
                                 'play resume player "Film"\nwait 800 milliseconds with messages\n'
                                 'say tOne && tTwo && the currentTime of player "Film" && the uHeard of stack "Exchange"'))
    one, two, three, *told = got.split()
    between(int(two), int(one), int(one) + STANDS, 'its time after a pause')
    between(int(three), int(two) + 1, END, 'its time after it went on')
    same(words(tuple(word.split(':')) for word in told), ['playStarted', 'playPaused', 'playStarted'], 'what it told')


@check('a film stops when the pointer tool is chosen, and one that is started then plays')
def tools(test):
    times = ''.join('put the currentTime of player "Film" & space after tAll\nwait 400 milliseconds with messages\n' * 2 + more
                    for more in ('start player "Film"\nwait 400 milliseconds with messages\n', ''))
    got = test.asked(test.player('film.mov', 'start player "Film"\nwait 500 milliseconds with messages\n'
                                 'choose pointer tool\nwait 200 milliseconds with messages\n' + times +
                                 'choose browse tool\nsay tAll'))
    one, two, three, four = (int(time) for time in got.split())
    between(one, 1, END, 'its time when it stops')
    between(two, one, one + STANDS, 'its time after that')
    between(three, one + 1, END, 'its time after it was started')
    between(four, three + 1, END, 'its time after that')


# ------------------------------------------------------------------- what it shows and plays

SHOT = '''export snapshot from player "Film" to tPicture as PNG
create image "Seen"
set the text of image "Seen" to tPicture
put the imageData of image "Seen" into tData
put the width of image "Seen" into tWide
put the height of image "Seen" into tHigh
put ((tHigh div 2) * tWide + tWide div 2) * 4 into tAt
get binaryDecode("CCCC", char tAt + 1 to tAt + 4 of tData, tNone, tRed, tGreen, tBlue)
put tRed & comma & tGreen & comma & tBlue & space after tAll
delete image "Seen"
'''


def colour_of(text):
    """Which of the three it is next to"""
    levels = [int(level) for level in text.split(',')]
    high = max(range(3), key=lambda i: levels[i])
    if levels[high] < 130 or any(levels[i] > levels[high] - 60 for i in range(3) if i != high):
        return text
    return (RED, GREEN, BLUE)[high]


@check('the picture of each time')
def pictures(test):
    for before in ('', 'set the alwaysBuffer of player "Film" to true'):
        got = test.asked(test.player('film.mov', 'repeat for each item tTime in "300,900,1500,200"\n'
                                     'set the currentTime of player "Film" to tTime\nwait 400 milliseconds with messages\n' +
                                     SHOT + 'end repeat\nsay tAll', before=before))
        same([colour_of(text) for text in got.split()], [RED, GREEN, BLUE, RED], 'what it shows')


@check('both sides of the sound, while it plays')
def balance(test):
    got = test.asked(test.player('film.mov', 'start player "Film"\nrepeat with i = 1 to 60\n'
                                 'set the leftBalance of player "Film" to i\nset the audioPan of player "Film" to i - 30\n'
                                 'wait 20 milliseconds with messages\nend repeat\n'
                                 'say the leftBalance of player "Film" && the rightBalance of player "Film" && '
                                 'the audioPan of player "Film"'))
    same(got, '60 100 30', 'the left side, the right one and the pan')


# ------------------------------------------------------------------- what it leaves behind

GONE = '''repeat with i = 1 to 40
if there is a player "Film" then delete player "Film"
create player "Film"
set the rect of player "Film" to 20,120,340,360
%s
set the filename of player "Film" to %s
start player "Film"
wait (i mod 7) * 15 + 20 milliseconds with messages
end repeat
delete player "Film"
wait 500 milliseconds with messages
say "still here"
'''


@check('a player is deleted while it plays')
def gone(test):
    for name, more in (('film.mov', ''), ('sound.mov', ''), ('noise.wav', ''),
                       ('film.mov', 'set the alwaysBuffer of player "Film" to true'),
                       ('film.mov', 'set the callbacks of player "Film" to "1,one"')):
        same(test.asked(GONE % (more, expression(test.film(name))), 120), 'still here', 'the engine')


@check('a player gets another film while it plays')
def another(test):
    names = ' & comma & '.join(expression(test.film(name)) for name in ('film.mov', 'sound.mov', 'silent.mov', 'none.mov'))
    got = test.asked(test.player('film.mov', 'start player "Film"\nrepeat with i = 1 to 40\n'
                                 'set the filename of player "Film" to item (i mod 4 + 1) of (%s)\n'
                                 'start player "Film"\nwait 60 milliseconds with messages\nend repeat\n'
                                 'set the filename of player "Film" to %s\nsay the duration of player "Film"' %
                                 (names, expression(test.film('film.mov')))), 120)
    same(got, str(END), 'the duration of the last one')


@check('the engine quits while a film plays')
def quits(test):
    test.do(test.player('film.mov', 'start player "Film"\nwait 300 milliseconds with messages'))
    same(test.engine.quit(), 0, 'its exit code')


def main(argv=None):
    args = arguments(__doc__.split('\n\n')[0]).parse_args(argv)
    if sys.platform != 'darwin':
        log('This check is for a Mac only')
        return 0
    if not os.path.exists(args.engine):
        log('FAIL missing: %s' % args.engine)
        return 1
    test = PlayerTest(os.path.abspath(args.engine))
    try:
        test.make_films()
    except (RuntimeError, OSError, subprocess.SubprocessError) as e:
        test.close()
        log('FAIL the films: %s' % e)
        return 1
    return report(run(test, CHECKS, args.only), args.log)


if __name__ == '__main__':
    sys.exit(main())
