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

"""Check what is heard when a script plays an audioClip.

  python3 tools/ci/sound_check.py --engine FILE [--platform NAME] [--log FILE]
      [--only WORDS]... [--keep DIR]

The script tests of tests/lcs/core/multimedia say what a script hears of a clip that
plays. This one listens: it starts a PulseAudio server of its own, whose sound goes
nowhere, lets the engine play tones there and compares what comes out with each of
SCENARIOS: how long, how high and how loud, left and right. It needs pulseaudio and
parec (pulseaudio-utils), no sound card and no screen. "--platform windows" on Linux runs
a Windows engine with Wine, whose sound goes to the same server.

Then come the script tests of clips (SCRIPT_TESTS), with that server: those that need
something to play on skip themselves anywhere else.

Exit status 0 when all of it is right, 1 otherwise.
"""

import array
import contextlib
import math
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import threading
import time
import wave

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from clipboard_exchange import Wrong, arguments, report  # noqa: E402

RATE = 48000
# What is looked at at a time, in seconds, and what counts as silence (of 100)
WINDOW = 0.02
SILENCE = 1.0


# Files of tones. "tones" is for each channel (Hz, how loud of 100) and "seconds" how long

def samples(seconds, rate, tones):
    """The frames of these tones, each between -1 and 1"""
    return [[loud / 100 * math.sin(2 * math.pi * hz * n / rate) for hz, loud in tones]
            for n in range(int(seconds * rate))]


def packed(frames, width, form):
    """As "signed" or "unsigned" 8 bits, or 16 or 24 bits in the byte order "<" or ">" """
    values = [value for frame in frames for value in frame]
    if width == 1:
        return bytes((int(round(value * 127)) + (128 if form == 'unsigned' else 0)) & 0xff for value in values)
    if width == 3:
        return b''.join(int(round(value * 0x7fffff)).to_bytes(3, 'little' if form == '<' else 'big', signed=True)
                        for value in values)
    return struct.pack('%s%dh' % (form, len(values)), *(int(round(value * 32767)) for value in values))


def mulaw(value):
    """A sample as telephones have it (G.711)"""
    sample = int(round(value * 32635))
    sign = 0x80 if sample < 0 else 0
    sample = min(abs(sample), 32635) + 0x84
    exponent = max(sample.bit_length() - 8, 0)
    return ~(sign | exponent << 4 | sample >> exponent + 3 & 0x0f) & 0xff


def wav(seconds, tones, rate=22050, width=2, notes=b''):
    data = packed(samples(seconds, rate, tones), width, 'unsigned' if width == 1 else '<')
    frame = width * len(tones)
    if notes:
        notes = b'LIST' + struct.pack('<I', len(notes)) + notes + b'\0' * (len(notes) % 2)
    return (b'RIFF' + struct.pack('<I', 36 + len(notes) + len(data)) + b'WAVEfmt ' +
            struct.pack('<IHHIIHH', 16, 1, len(tones), rate, rate * frame, frame, width * 8) + notes +
            b'data' + struct.pack('<I', len(data)) + data)


def snd(seconds, tones, rate=8000, width=2, law=False):
    frames = samples(seconds, rate, tones)
    data = (bytes(mulaw(value) for frame in frames for value in frame) if law else
            packed(frames, width, 'signed' if width == 1 else '>'))
    return struct.pack('>4s5I', b'.snd', 24, len(data), 1 if law else width + 1, rate, len(tones)) + data


def aiff(seconds, tones, rate=22050, width=2):
    data = packed(samples(seconds, rate, tones), width, 'signed' if width == 1 else '>')
    exponent = rate.bit_length() - 1
    extended = struct.pack('>HQ', 16383 + exponent, rate << 63 - exponent)
    common = struct.pack('>HIH', len(tones), len(data) // (width * len(tones)), width * 8) + extended
    body = (b'AIFFCOMM' + struct.pack('>I', len(common)) + common +
            b'SSND' + struct.pack('>III', len(data) + 8, 0, 0) + data)
    return b'FORM' + struct.pack('>I', len(body)) + body


A4, E5, A5 = 440, 660, 880
FILES = {
    'wav16': wav(0.6, [(A4, 50)]),
    'wav8': wav(0.6, [(A4, 50)], width=1),
    'stereo16': wav(0.6, [(A4, 50), (A5, 25)], rate=44100),
    'stereo8': wav(0.6, [(A4, 50), (A5, 25)], rate=44100, width=1),
    'aiff16': aiff(0.6, [(A4, 50)]),
    'aiff8': aiff(0.6, [(A4, 50)], width=1),
    'snd16': snd(0.6, [(A4, 50)]),
    'snd8': snd(0.6, [(A4, 50)], width=1),
    'sndlaw': snd(0.6, [(A4, 50)], law=True),
    'wav24': wav(0.6, [(A4, 50)], width=3),
    'snd24': snd(0.6, [(A4, 50)], width=3),
    'aiff24': aiff(0.6, [(A4, 50)], width=3),
    'noted': wav(0.6, [(A4, 50)], notes=b'INFOISFT\5\0\0\0Hello'),
    'high': wav(0.6, [(E5, 50)]),
    'long': wav(3, [(A4, 50)]),
    'short': wav(0.25, [(A5, 50)]),
}
SOUND = [(0.6, (A4, 50), (A4, 50))]

# What a script does with the clips of these names, and what is heard: for each sound how
# many seconds, and for the left and the right (Hz, how loud of 100). None is silence.
# "waits" is until no sound plays any more. (What a script stops ends when a busy computer
# gets to it, so a second there is not looked at as closely)
SCENARIOS = [
    ('a WAV file of 16 bits', 'play audioClip "wav16"\nwaits', SOUND),
    ('a WAV file of 8 bits', 'play audioClip "wav8"\nwaits', SOUND),
    ('a WAV file of 16 bits in stereo', 'play audioClip "stereo16"\nwaits', [(0.6, (A4, 50), (A5, 25))]),
    ('a WAV file of 8 bits in stereo', 'play audioClip "stereo8"\nwaits', [(0.6, (A4, 50), (A5, 25))]),
    ('an AIFF file of 16 bits', 'play audioClip "aiff16"\nwaits', SOUND),
    ('an AIFF file of 8 bits', 'play audioClip "aiff8"\nwaits', SOUND),
    ('an AU file of 16 bits', 'play audioClip "snd16"\nwaits', SOUND),
    ('an AU file of 8 bits', 'play audioClip "snd8"\nwaits', SOUND),
    ('an AU file as telephones have it', 'play audioClip "sndlaw"\nwaits', SOUND),
    ('a WAV file of 24 bits', 'play audioClip "wav24"\nwaits', SOUND),
    ('an AU file of 24 bits', 'play audioClip "snd24"\nwaits', SOUND),
    ('an AIFF file of 24 bits', 'play audioClip "aiff24"\nwaits', SOUND),
    ('a WAV file with words before the sound', 'play audioClip "noted"\nwaits', SOUND),
    ('each of them twice', '\n'.join('play audioClip "%s"\nwaits\nwait 200 milliseconds' % name
                                     for name in ('wav16', 'wav8', 'snd16', 'snd8', 'sndlaw') for _ in range(2)),
     [(0.6, (A4, 50), (A4, 50))] * 10),
    ('another one plays while it plays', 'play audioClip "long"\nwait 500 milliseconds with messages\n'
     'play audioClip "high"\nwaits', [(0.5, (A4, 50), (A4, 50)), (0.6, (E5, 50), (E5, 50))]),
    ('it is stopped', 'play audioClip "long"\nwait 700 milliseconds with messages\nplay stop\nwait 500 milliseconds',
     [(0.7, (A4, 50), (A4, 50))]),
    ('it is stopped and played again', 'play audioClip "long"\nwait 500 milliseconds with messages\nplay stop\n'
     'wait 300 milliseconds\nplay audioClip "wav16"\nwaits', [(0.5, (A4, 50), (A4, 50)), (0.6, (A4, 50), (A4, 50))]),
    ('it goes on until it is stopped', 'play audioClip "short" looping\nwait 1500 milliseconds with messages\n'
     'play stop\nwait 300 milliseconds', [(1.5, (A5, 50), (A5, 50))]),
    ('from its file', 'play audioClip fileOf("wav16")\nwaits', SOUND),
    ('from a URL', 'play audioClip ("binfile:" & fileOf("wav16"))\nwaits', SOUND),
    ('from a URL, a long one', 'play audioClip ("binfile:" & fileOf("long"))\nwaits', [(3, (A4, 50), (A4, 50))]),
    ('from its file, again and again', 'play audioClip fileOf("short") looping\nwait 1 second with messages\n'
     'play stop\nwait 300 milliseconds', [(1.0, (A5, 50), (A5, 50))]),
    ('with a playLoudness of its own', 'set the playLoudness of audioClip "wav16" to 50\nplay audioClip "wav16"\nwaits',
     [(0.6, (A4, 25), (A4, 25))]),
    ('with a playLoudness for all', 'set the playLoudness to 50\nplay audioClip "stereo8"\nwaits',
     [(0.6, (A4, 25), (A5, 12.5))]),
    ('with both', 'set the playLoudness to 50\nset the playLoudness of audioClip "wav24" to 50\n'
     'play audioClip "wav24"\nwaits', [(0.6, (A4, 12.5), (A4, 12.5))]),
    ('the playLoudness changes while it plays', 'play audioClip "long"\nwait 1 second with messages\n'
     'set the playLoudness to 50\nwaits', [(1, (A4, 50), (A4, 50)), (2, (A4, 25), (A4, 25))]),
    ('the playLoudness changes again and again while it plays', 'play audioClip "long"\n'
     'repeat 60 times\nwait 20 milliseconds with messages\nset the playLoudness to 199 - the playLoudness\n'
     'end repeat\nwaits', [(3, (A4, 50), (A4, 50))]),
    ('it is not heard for a while', 'play audioClip "long"\nwait 1 second with messages\n'
     'set the playLoudness to 0\nwait 1 second with messages\nset the playLoudness to 100\nwaits',
     [(1, (A4, 50), (A4, 50)), (1, (A4, 50), (A4, 50))]),
    ('the playLoudness changes while it goes on', 'play audioClip "short" looping\nwait 1 second with messages\n'
     'set the playLoudness to 50\nwait 1 second with messages\nplay stop\nwait 300 milliseconds',
     [(1, (A5, 50), (A5, 50)), (1, (A5, 25), (A5, 25))]),
    ('with a visual effect after one that went on', 'play audioClip "short" looping\n'
     'wait 500 milliseconds with messages\nplay stop\nwait 300 milliseconds\n'
     'visual effect "dissolve" fast with sound "wav16"\ngo to this card\nwaits',
     [(0.5, (A5, 50), (A5, 50)), (0.6, (A4, 50), (A4, 50))]),
]

TESTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'tests')
SCRIPT_TESTS = ('audioclipplay', 'playing-clips', 'sound-files')

SCRIPT = '''script "Sound Check"
local sFolder

on startup
   put %(folder)s into sFolder
   try
      create %(hidden)sstack "Clips"
      set the defaultStack to "Clips"
      go stack "Clips"
%(imports)s
      doIt
   catch tError
      write "ERROR" && tError & return to stderr
   end try
   write "DONE" & return to stdout
   quit
end startup

function fileOf pName
   return sFolder & "/" & pName & ".wav"
end fileOf

command waits
   local tEnd
   put the milliseconds + 10000 into tEnd
   repeat until the sound is "done"
      if the milliseconds > tEnd then throw "it plays for ever"
      wait 10 milliseconds with messages
   end repeat
end waits

command doIt
%(does)s
end doIt
'''


class Listener:
    """A PulseAudio server whose sound goes nowhere, and what comes out of it"""

    def __init__(self, folder):
        self.folder = folder
        # (PulseAudio makes a folder "pulse" there)
        socket = os.path.join(folder, 'socket')
        self.env = dict(os.environ, XDG_RUNTIME_DIR=folder, HOME=folder, PULSE_SERVER='unix:' + socket,
                        PULSE_COOKIE=os.path.join(folder, 'cookie'))
        self.log = open(os.path.join(folder, 'pulse.log'), 'wb')
        self.server = subprocess.Popen(
            ['pulseaudio', '-n', '--daemonize=no', '--exit-idle-time=-1', '--use-pid-file=no', '--realtime=no',
             '--high-priority=no', '-L', 'module-native-protocol-unix auth-anonymous=1 socket=' + socket,
             '-L', 'module-null-sink sink_name=nowhere format=s16le rate=%d channels=2' % RATE],
            env=self.env, stdin=subprocess.DEVNULL, stdout=self.log, stderr=self.log)
        self.wait_for(socket)
        self.ear = subprocess.Popen(
            ['parec', '--device=nowhere.monitor', '--format=s16le', '--rate=%d' % RATE, '--channels=2',
             '--latency-msec=20', '--raw'], env=self.env, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
            stderr=self.log)
        self.lock = threading.Lock()
        self.heard = bytearray()
        self.thread = threading.Thread(target=self.listens)
        self.thread.start()
        end = time.time() + 20
        while not self.heard:
            if time.time() > end:
                raise RuntimeError('nothing comes from PulseAudio, not even silence')
            time.sleep(0.05)

    def wait_for(self, socket):
        end = time.time() + 20
        while not os.path.exists(socket):
            if time.time() > end or self.server.poll() is not None:
                with open(self.log.name, encoding='utf-8', errors='replace') as log:
                    raise RuntimeError('PulseAudio did not start: ' + log.read())
            time.sleep(0.05)

    def listens(self):
        while True:
            data = self.ear.stdout.read(4096)
            if not data:
                return
            with self.lock:
                self.heard += data

    def begin(self):
        with self.lock:
            # (whole frames of two channels)
            del self.heard[:len(self.heard) // 4 * 4]

    def end(self):
        """What has been heard since begin(), as samples of the left and the right in turn"""
        time.sleep(0.25)
        with self.lock:
            data = bytes(self.heard[:len(self.heard) // 4 * 4])
        out = array.array('h')
        out.frombytes(data)
        if sys.byteorder == 'big':
            out.byteswap()
        return out

    def close(self):
        for process in (self.ear, self.server):
            process.terminate()
        for process in (self.ear, self.server):
            process.wait()
        self.thread.join()
        self.ear.stdout.close()
        self.log.close()


def tone(side):
    """What one side has in a moment: (Hz, how loud of 100), or None for silence"""
    loud = math.sqrt(2 * sum(value * value for value in side) / len(side)) / 327.67
    if loud < SILENCE:
        return None
    ups = [n for n in range(1, len(side)) if side[n - 1] < 0 <= side[n]]
    return ((len(ups) - 1) * RATE / (ups[-1] - ups[0]) if len(ups) > 1 else 0, loud)


def near(one, other):
    """Whether two tones are the same, as far as one can tell in a moment"""
    if one is None or other is None:
        return one is other
    return abs(one[0] - other[0]) <= 0.06 * other[0] + 1 and abs(one[1] - other[1]) <= 0.12 * other[1] + 1


def sounds(heard):
    """The sounds in that, one after the other: (seconds, left, right). A moment between two
    of them, or at an end, belongs to neither"""
    size = int(WINDOW * RATE)
    moments = []
    for at in range(0, len(heard) // 2 - size + 1, size):
        piece = heard[at * 2:(at + size) * 2]
        moments.append((tone(piece[0::2]), tone(piece[1::2])))
    out = []
    for left, right in moments:
        if out and near(left, out[-1][1]) and near(right, out[-1][2]):
            out[-1][0] += 1
        else:
            out.append([1, left, right])
    return [(count * WINDOW, left, right) for count, left, right in out
            if count > 2 and (left is not None or right is not None)]


def said(sound):
    def side(what):
        return 'nothing' if what is None else '%d Hz %d%%' % (round(what[0], -1), round(what[1]))
    seconds, left, right = sound
    return '%.2f seconds of %s' % (seconds, side(left) if side(left) == side(right) else
                                   'left %s, right %s' % (side(left), side(right)))


def as_wanted(wanted, heard, slack=0.1):
    return len(wanted) == len(heard) and all(
        abs(one[0] - other[0]) <= slack and near(other[1], one[1]) and near(other[2], one[2])
        for one, other in zip(wanted, heard))


def quoted(text):
    return '"' + text + '"'


def run(engine, windows, listener, *arguments):
    """An engine that has this server to play on, when it has quit. Without -ui it has a
    screen"""
    env = dict(listener.env, WINEDEBUG='-all')
    if windows:
        # (Wine's own folder is there)
        env['HOME'] = os.environ.get('HOME', env['HOME'])
    before = ([] if '-ui' in arguments else ['xvfb-run', '-a']) + (['wine'] if windows else [])
    return subprocess.run(before + [engine] + list(arguments), env=env, cwd=TESTS,
                          stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=90)


def play(engine, windows, listener, folder, does):
    """What is heard while an engine does this"""
    names = [name for name in FILES if quoted(name) in does and 'fileOf(%s)' % quoted(name) not in does]
    shown = 'Z:' + folder if windows else folder
    imports = ''.join('      import audioClip from file fileOf("%s")\n      set the name of the last audioClip to "%s"\n'
                      % (name, name) for name in names)
    # (An effect needs a window to be seen in)
    screen = 'visual effect' in does
    path = os.path.join(folder, 'check.livecodescript')
    with open(path, 'w', encoding='utf-8') as file:
        file.write(SCRIPT % {'folder': quoted(shown), 'imports': imports.rstrip('\n'),
                             'hidden': '' if screen else 'invisible ',
                             'does': '\n'.join('   ' + line for line in does.splitlines())})
    listener.begin()
    done = run(engine, windows, listener, 'Z:' + path if windows else path, *([] if screen else ['-ui']))
    heard = listener.end()
    errors = [line for line in done.stderr.decode('utf-8', 'replace').splitlines() if line.startswith('ERROR')]
    if errors or b'DONE' not in done.stdout:
        raise Wrong('the script did not do it: %s (exit status %d)' % ('; '.join(errors) or 'no word of it',
                                                                       done.returncode))
    return heard


def checked(engine, windows, listener, folder, scenario, keep):
    """Whether what is heard is right, and what the report says"""
    name, does, wanted = scenario
    try:
        heard = play(engine, windows, listener, folder, does)
    except (Wrong, subprocess.TimeoutExpired) as error:
        return False, 'FAIL %s: %s' % (name, error)
    if keep:
        with wave.open(os.path.join(keep, name.replace(' ', '-').replace(',', '') + '.wav'), 'wb') as file:
            file.setparams((2, 2, RATE, 0, 'NONE', None))
            file.writeframes(heard.tobytes())
    found = sounds(heard)
    if as_wanted(wanted, found, 0.3 if 'play stop' in does or len(wanted) == 2 else 0.1):
        return True, 'PASS ' + name
    return False, 'FAIL %s: heard %s, and not %s' % (name, '; '.join(map(said, found)) or 'nothing',
                                                     '; '.join(map(said, wanted)))


def script_tests(engine, windows, listener):
    """The script tests of clips, each file of them as soon as it is over"""
    for name in SCRIPT_TESTS:
        path = os.path.join(TESTS, 'lcs', 'core', 'multimedia', name + '.livecodescript')
        with open(path, encoding='utf-8') as file:
            tests = re.findall(r'^on (Test\w+)', file.read(), re.M)
        wrong = []
        for test in tests:
            if test in ('TestSetup', 'TestTeardown'):
                continue
            try:
                done = run(engine, windows, listener, '-ui', '_testrunner.livecodescript', 'invoke',
                           ('Z:' if windows else '') + os.path.abspath(path), test)
            except subprocess.TimeoutExpired:
                wrong.append(test + ': it does not end')
                continue
            lines = done.stdout.decode('utf-8', 'replace').splitlines()
            # (One that is for another platform may skip itself)
            said = [line.strip() for line in lines if line.startswith('not ok') or
                    '# SKIP' in line and 'requires platform' not in line]
            if done.returncode != 0 and not said:
                said = ['exit status %d' % done.returncode]
            wrong += ['%s: %s' % (test, line) for line in said]
        yield not wrong, '%s the script tests %s%s' % ('FAIL' if wrong else 'PASS', name,
                                                       ''.join('\n    ' + line for line in wrong))


def results(args):
    engine, windows = os.path.abspath(args.engine), args.platform == 'windows'
    with tempfile.TemporaryDirectory(prefix='oxt-sound-') as folder:
        for name, data in FILES.items():
            with open(os.path.join(folder, name + '.wav'), 'wb') as file:
                file.write(data)
        with contextlib.closing(Listener(folder)) as listener:
            for scenario in SCENARIOS:
                if args.only and not any(words in scenario[0] for words in args.only):
                    continue
                for turn in range(2):
                    ok, line = checked(engine, windows, listener, folder, scenario, args.keep)
                    if ok:
                        break
                    if turn == 0:
                        print('Again: ' + line, flush=True)
                yield ok, line
            if not args.only:
                yield from script_tests(engine, windows, listener)


def main(argv=None):
    parser = arguments(__doc__.split('\n', 1)[0])
    parser.add_argument('--platform', choices=('linux', 'windows'), default='linux')
    parser.add_argument('--keep', metavar='DIR', help='what was heard goes there, a WAV file each')
    args = parser.parse_args(argv)
    for program in ('pulseaudio', 'parec', 'xvfb-run') + (('wine',) if args.platform == 'windows' else ()):
        if shutil.which(program) is None:
            parser.error('there is no ' + program)
    if args.keep:
        os.makedirs(args.keep, exist_ok=True)
    return report(results(args), args.log)


if __name__ == '__main__':
    sys.exit(main())
