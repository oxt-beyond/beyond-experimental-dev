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

"""Check on Linux what goes between an engine and other programs through the
clipboard and through drag and drop.

  python3 tools/ci/clipboard_exchange_check.py --engine FILE [--log FILE]
      [--only WORDS]

The other program is tools/ci/x11_peer.py, which does on the X server what
GTK's and Qt's programs do. The standalone engine runs
tools/ci/clipboard-exchange-check.livecodescript, which does the lines of
script that this one writes, on an Xvfb screen of its own. Each of CHECKS says
what it is about.

Up to 0.2.9 the last form that another program offered was not there, more than
256 KB came in as 8 bytes, 20 MB did not get out, a form that was refused had the
data of the one before it, every form was asked for each time (DELETE among
them, with which a program deletes what it has selected), and what was only
dragged across a window was taken from the program that dragged it.

Needs Xvfb, xdotool and python3-xlib. Exit status 0 when every check passed, 1
otherwise.
"""

import argparse
import contextlib
import hashlib
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

from grab_menu_check import log, start_xvfb, x  # noqa: E402

SCRIPT = os.path.join(HERE, 'clipboard-exchange-check.livecodescript')
PEER = os.path.join(HERE, 'x11_peer.py')
# Of the script's window, and in it
WINDOW = 'Exchange'
FIELD = '100,50'
BUTTON = '300,50'
# What a program that never answers may cost, and what it must not, in seconds
SLOW = 7.0
AT_ONCE = 0.6

CHECKS = []


def check(what):
    def add(function):
        CHECKS.append((what, function))
        return function
    return add


class Wrong(Exception):
    pass


def same(got, wanted, what='it'):
    if got != wanted:
        raise Wrong('%s is %s, not %s' % (what, short(got), short(wanted)))


def short(value):
    text = value.decode('latin-1') if isinstance(value, bytes) else str(value)
    return repr(text if len(text) <= 120 else text[:120] + '...')


def about(data):
    """As the script's: how much it is and which bytes, or a short one itself"""
    return data if len(data) <= 40 else b'%d %s' % (len(data), hashlib.md5(data).hexdigest().encode())


def png(width, height, colour, rest=0):
    """A picture of one colour, with that many more bytes of text in it"""
    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
    rows = (b'\0' + bytes(colour) * width) * height
    text = chunk(b'tEXt', b'Comment\0' + b'x' * rest) if rest else b''
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0)) + text +
            chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b''))


WORDS = 'Grüße, 10 €'.encode()
DATA = {'words': WORDS,
        'latin': b'words',
        'html': b'<b>bold</b>',
        'long': b''.join(b'%07d ' % n for n in range(125000)),
        'picture': png(20, 20, (255, 0, 0)),
        'large': png(20, 20, (0, 0, 255), 1000000),
        'files': b'file:///tmp/one%20file.txt\r\nfile:///tmp/a+b.txt\r\n'}


class Other:
    """The other program, while it runs"""
    def __init__(self, test, args):
        test.others += 1
        self.out = test.path('other%d' % test.others)
        with open(self.out, 'wb') as out:
            self.proc = subprocess.Popen([sys.executable, PEER] + args, stdin=subprocess.PIPE,
                                         stdout=out, stderr=subprocess.STDOUT)

    def lines(self):
        with open(self.out, encoding='utf-8', errors='replace') as f:
            return f.read().splitlines()

    def asked(self):
        return [line[6:] for line in self.lines() if line.startswith('ASKED ')]

    def wait_for(self, word, seconds=20):
        """The first line that begins so"""
        end = time.time() + seconds
        while time.time() < end:
            for line in self.lines():
                if line.split(' ')[0] == word:
                    return line
            if self.proc.poll() is not None and not self.lines():
                break
            time.sleep(0.02)
        raise Wrong('the other program never said %s but %s' % (word, short('; '.join(self.lines()))))

    def end(self):
        self.proc.stdin.close()
        try:
            self.proc.wait(20)
        except subprocess.TimeoutExpired:
            self.proc.kill()
            self.proc.wait()


class Test:
    """An engine on a screen, and the other program beside it"""
    def __init__(self, engine):
        self.work = tempfile.mkdtemp(prefix='oxt-exchange-')
        self.engine_path = engine
        self.engine = None
        self.others = 0
        for name, data in DATA.items():
            self.write(name, data)
        self.xvfb, self.display = start_xvfb()
        self.env = dict(os.environ, DISPLAY=self.display)

    def path(self, name):
        return os.path.join(self.work, name)

    def write(self, name, data):
        with open(self.path(name) + '.new', 'wb') as f:
            f.write(data)
        os.rename(self.path(name) + '.new', self.path(name))

    def read(self, name):
        with open(self.path(name), 'rb') as f:
            return f.read()

    # The engine

    def do(self, script, seconds=60):
        """What a script says that runs in the engine, as bytes"""
        if self.engine is None or self.engine.poll() is not None:
            self.steps = 0
            self.folder = tempfile.mkdtemp(prefix='engine', dir=self.work)
            self.engine = subprocess.Popen([self.engine_path, SCRIPT], cwd=self.work,
                                           env=dict(self.env, OXT_EXCHANGE=self.folder),
                                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        self.steps += 1
        step = os.path.join(self.folder, 'step%d' % self.steps)
        said = os.path.join(self.folder, 'said%d' % self.steps)
        self.write(step, script.encode('latin-1'))
        end = time.time() + seconds
        while not os.path.exists(said):
            if self.engine.poll() is not None:
                raise Wrong('the engine ended with %s' % self.engine.poll())
            if time.time() > end:
                self.stop_engine()
                raise Wrong('the script did not end')
            time.sleep(0.01)
        with open(said, 'rb') as f:
            text = f.read()
        if text.startswith(b'ERROR'):
            raise Wrong('a script error: %s' % short(text))
        return text[:-1] if text.endswith(b'\n') else text

    def stop_engine(self):
        if self.engine is not None and self.engine.poll() is None:
            self.engine.kill()
            self.engine.wait()

    def memory(self):
        """How much the engine uses, in MB"""
        with open('/proc/%d/status' % self.engine.pid) as f:
            for line in f:
                if line.startswith('VmRSS'):
                    return int(line.split()[1]) // 1024
        return 0

    # The other program

    def forms(self, forms):
        """FORM=NAME[:HOW] with the files that are meant"""
        return [f.partition('=')[0] + '=' + self.path(f.partition('=')[2]) for f in forms]

    @contextlib.contextmanager
    def other(self, *args):
        other = Other(self, list(args))
        try:
            yield other
        finally:
            other.end()

    @contextlib.contextmanager
    def offers(self, *forms, selection='CLIPBOARD'):
        with self.other('offer', self.display, selection, *self.forms(forms)) as other:
            other.wait_for('READY')
            yield other

    def gets(self, form, selection='CLIPBOARD', more=()):
        """What another program gets of what the engine has copied: what it
        says, and the data"""
        with self.other('read', self.display, selection, form, self.path('got'), *more) as other:
            other.proc.wait(60)
            said = other.lines()[-1] if other.lines() else 'nothing'
        return said, self.read('got') if said.startswith('GOT') else b''

    def drags(self, how, place, *forms):
        """Another program drags something onto the window ("drag"), or over
        it ("over"). What it said"""
        with self.other(how, self.display, WINDOW, place, *self.forms(forms)) as other:
            other.proc.wait(60)
            return other.lines()

    def is_dragged(self, kind, name, form):
        """What another program gets that something of the engine's is
        dragged onto"""
        self.do('set the uKind of stack "Exchange" to "%s"\n'
                'set the uData of stack "Exchange" to URL "binfile:%s"' % (kind, self.path(name)))
        with self.other('target', self.display, '200x200+600+100', form, self.path('got')) as other:
            other.wait_for('READY')
            x(['xdotool', 'mousemove', '400', '150', 'sleep', '0.1', 'mousedown', '1', 'sleep', '0.1',
               'mousemove', '410', '160', 'sleep', '0.1', 'mousemove', '440', '170', 'sleep', '0.1',
               'mousemove', '650', '200', 'sleep', '0.1', 'mousemove', '700', '210', 'sleep', '0.2',
               'mousemove', '701', '211', 'sleep', '0.2', 'mouseup', '1'], self.env)
            said = other.wait_for('GOT')
            ended = self.do('repeat 100 times\n'
                            'if the uEnded of stack "Exchange" is not empty then exit repeat\n'
                            'wait 20 milliseconds with messages\n'
                            'end repeat\n'
                            'say the uEnded of stack "Exchange"')
        return said, self.read('got'), ended

    def close(self):
        self.stop_engine()
        self.xvfb.kill()
        self.xvfb.wait()
        shutil.rmtree(self.work, ignore_errors=True)


TEXT = 'say about(textEncode(the clipboardData["text"], "UTF-8"))\n'


def raw(form):
    return 'lock the clipboard\nsay about(the rawClipboardData["%s"])\nunlock the clipboard\n' % form


# What another program has copied

@check('every form that another program offers is there')
def every_form(t):
    forms = ['UTF8_STRING', 'text/html', 'image/png', 'STRING']
    with t.offers('UTF8_STRING=words', 'text/html=html', 'image/png=picture', 'STRING=latin'):
        said = t.do('lock the clipboard\nsay the keys of the rawClipboardData\n'
                    'say about(the rawClipboardData["STRING"])\nunlock the clipboard')
    same(said, '\n'.join(forms + ['words']).encode())


@check('and one that is all it offers')
def one_form(t):
    with t.offers('UTF8_STRING=words'):
        same(t.do(TEXT), WORDS)


@check('a text of a million characters arrives')
def long_text(t):
    with t.offers('UTF8_STRING=long', 'STRING=long'):
        same(t.do(TEXT), about(DATA['long']))


@check('and one of some characters that comes in parts')
def short_in_parts(t):
    with t.offers('UTF8_STRING=words:incr', 'STRING=latin'):
        same(t.do(TEXT), WORDS)


@check('a picture of a megabyte arrives')
def large_picture(t):
    with t.offers('image/png=large', 'STRING=latin'):
        same(t.do('say about(the fullClipboardData["image"])'), about(DATA['large']))


@check('a script that wants the text gets only that')
def only_the_text(t):
    with t.offers('UTF8_STRING=words', 'image/png=large', 'text/html=html', 'STRING=latin') as other:
        t.do(TEXT)
        same(other.asked(), ['TARGETS', 'UTF8_STRING'], 'what is asked for')


@check('nothing that a script does deletes what another program has selected')
def no_side_effects(t):
    effects = ['DELETE', 'INSERT_SELECTION', 'INSERT_PROPERTY']
    with t.offers('UTF8_STRING=words', *[e + '=latin' for e in effects + ['STRING']]) as other:
        said = t.do('lock the clipboard\nrepeat for each line tForm in the keys of the rawClipboardData\n'
                    'say tForm & ":" & the rawClipboardData[tForm]\nend repeat\nunlock the clipboard')
        same([e for e in other.asked() if e in effects], [], 'what is asked for')
    same(said, b'UTF8_STRING:' + WORDS + b''.join(b'\n%s:' % e.encode() for e in effects) + b'\nSTRING:words')


@check('a form that is refused is empty')
def refused(t):
    with t.offers('UTF8_STRING=words', 'text/html=html:refuse', 'STRING=latin'):
        same(t.do(raw('UTF8_STRING') + raw('text/html')), WORDS + b'\n')


@check('a program that does not answer for one form does not hold up another')
def silent(t):
    with t.offers('UTF8_STRING=words', 'text/html=html:silent', 'image/png=picture:silent', 'STRING=latin'):
        since = time.time()
        same(t.do(TEXT), WORDS)
        took = time.time() - since
    if took > AT_ONCE:
        raise Wrong('it took %.1f seconds' % took)


@check('and one that is waited for comes back empty')
def silent_form(t):
    with t.offers('UTF8_STRING=words', 'text/html=html:silent', 'STRING=latin'):
        since = time.time()
        same(t.do(raw('text/html')), b'')
        took = time.time() - since
    if took > SLOW:
        raise Wrong('it took %.1f seconds' % took)


@check('as does one that stops half way')
def stops(t):
    with t.offers('UTF8_STRING=long:stops', 'STRING=latin'):
        since = time.time()
        same(t.do(raw('UTF8_STRING')), b'')
        took = time.time() - since
    if took > 2 * SLOW:
        raise Wrong('it took %.1f seconds' % took)


@check('what another program copies is there at once')
def at_once(t):
    t.do('set the clipboardData["text"] to "mine"')
    with t.other('offer', t.display, 'CLIPBOARD', *t.forms(['UTF8_STRING=words', 'STRING=latin'])) as other:
        # (nothing comes in while the script runs)
        said = t.do('get shell("until grep -q READY %s; do sleep 0.05; done")\n' % other.out + TEXT)
    same(said, WORDS)


@check('and when it copies something else')
def once_more(t):
    with t.offers('UTF8_STRING=words', 'STRING=latin'):
        same(t.do(TEXT), WORDS)
    with t.offers('UTF8_STRING=latin', 'STRING=latin'):
        same(t.do(TEXT), b'words')


# What the engine has copied

@check('another program gets a text')
def gives_text(t):
    t.do('set the clipboardData["text"] to textDecode(URL "binfile:%s", "UTF-8")' % t.path('words'))
    same(t.gets('UTF8_STRING'), ('GOT %d in 0' % len(WORDS), WORDS))


@check('and one of 300 KB in one piece, as before')
def gives_in_one(t):
    data = DATA['long'][:300000]
    t.do('set the clipboardData["text"] to byte 1 to 300000 of URL "binfile:%s"' % t.path('long'))
    same(t.gets('UTF8_STRING'), ('GOT 300000 in 0', data))


COPY_20_MB = ('put URL "binfile:%s" into tText\nput tText after tText\nput tText & tText & tText into tText\n'
              'put tText & tText & tText & tText into tText\nput byte 1 to 20000000 of tText into tText\n'
              'set the clipboardData["text"] to tText')


@check('and one of 20 MB')
def gives_large(t):
    data = (DATA['long'] * 20)[:20000000]
    t.do(COPY_20_MB % t.path('long'))
    said, got = t.gets('UTF8_STRING')
    same(about(got), about(data), 'what it got (%s)' % said)


@check('and that when two of them want it')
def gives_two(t):
    data = (DATA['long'] * 20)[:20000000]
    t.do(COPY_20_MB % t.path('long'))
    with t.other('read', t.display, 'CLIPBOARD', 'UTF8_STRING', t.path('first')) as one:
        with t.other('read', t.display, 'CLIPBOARD', 'UTF8_STRING', t.path('second')) as two:
            one.wait_for('GOT')
            two.wait_for('GOT')
    same(about(t.read('first')), about(data), 'what one got')
    same(about(t.read('second')), about(data), 'what the other got')


@check('and one that leaves half way does no harm')
def gives_and_leaves(t):
    data = (DATA['long'] * 20)[:20000000]
    t.do(COPY_20_MB % t.path('long'))
    for _ in range(3):
        same(t.gets('UTF8_STRING', more=['leaves'])[0], 'NO ANSWER')
    same(about(t.gets('UTF8_STRING')[1]), about(data))
    same(t.do('say "here"'), b'here')


@check('what is copied right after another program has copied something stays')
def copied_after(t):
    t.do('set the clipboardData["text"] to "one"')
    with t.other('offer', t.display, 'CLIPBOARD', *t.forms(['UTF8_STRING=words', 'STRING=latin'])) as other:
        t.do('get shell("until grep -q READY %s; do sleep 0.05; done")\n'
             'set the clipboardData["text"] to "two"\nwait 300 milliseconds with messages' % other.out)
        same(t.do(TEXT), b'two')
    same(t.gets('UTF8_STRING')[1], b'two')


@check('and a form that a script adds to what it has copied')
def adds_a_form(t):
    t.do('set the clipboardData["text"] to "words"')
    t.do('lock the clipboard\nset the rawClipboardData["application/x-own"] to "own"\nunlock the clipboard')
    same(t.gets('application/x-own')[1], b'own')
    same(t.gets('UTF8_STRING')[1], b'words')


@check('a picture that is copied replaces the one before')
def copied_picture(t):
    # (as a PNG each, and one with another program's name for it)
    t.do('create image "A"\nset the text of image "A" to URL "binfile:%s"\n'
         'copy image "A" of card 1 of stack "Exchange"' % t.path('picture'))
    t.do('lock the clipboard\nset the rawClipboardData["image/x-other"] to "other"\nunlock the clipboard\n'
         'set the text of image "A" to URL "binfile:%s"\ncopy image "A" of card 1 of stack "Exchange"' % t.path('large'))
    said, data = t.gets('TARGETS')
    if b'image/x-other' in data.split():
        raise Wrong('what was copied before is still there')
    same(about(t.gets('image/png')[1]), about(DATA['large']))


@check('what was copied does not stay in memory')
def memory(t):
    copies = ('repeat with tN = 1 to %d\nset the clipboardData["text"] to tN && URL "binfile:' + t.path('long') +
              '"\nwait 0 milliseconds with messages\nend repeat')
    t.do(copies % 5)
    before = t.memory()
    t.do(copies % 40)
    grown = t.memory() - before
    if grown > 60:
        raise Wrong('40 texts of 1 MB made the engine %d MB larger' % grown)


# What another program drags

@check('two files that are dropped arrive')
def dropped_files(t):
    lines = t.drags('drag', BUTTON, 'text/uri-list=files')
    same(lines[-1], 'FINISHED accept XdndActionCopy')
    same(t.do('say the uDropped of stack "Exchange"'), b'files,text /tmp/one file.txt\n/tmp/a+b.txt')


@check('and a picture of a megabyte')
def dropped_picture(t):
    lines = t.drags('drag', BUTTON, 'image/png=large')
    same(lines[-1], 'FINISHED accept XdndActionCopy')
    same(t.do('say the uDropped of stack "Exchange"'), b'image ' + about(DATA['large']))


@check('what is only dragged across a window stays with the program that drags it')
def dragged_across(t):
    for _ in range(2):
        lines = t.drags('over', FIELD, 'UTF8_STRING=words')
        same([line for line in lines if line == 'LOST'], [])
        t.drags('drag', BUTTON, 'UTF8_STRING=words')


# What is dragged from the engine's window

@check('a text that is dragged to another program arrives')
def drags_text(t):
    said, got, ended = t.is_dragged('text', 'latin', 'UTF8_STRING')
    same((said, got, ended), ('GOT 5 in 0', b'words', b'copy'))


@check('and a picture of 20 MB')
def drags_large(t):
    data = png(20, 20, (0, 255, 0), 20000000)
    t.write('huge', data)
    said, got, ended = t.is_dragged('image', 'huge', 'image/png')
    same((about(got), ended), (about(data), b'copy'))


def run(engine, only=None):
    """Each check's line as soon as it is over: whether it passed, and the line"""
    def result(ok, what, detail):
        return ok, '%s %s%s' % ('PASS' if ok else 'FAIL', what, '' if ok else ': ' + detail)

    test = Test(engine)
    try:
        for what, function in CHECKS:
            if only and only not in what and only not in function.__name__:
                continue
            try:
                function(test)
                yield result(True, what, '')
            except Wrong as e:
                yield result(False, what, str(e))
        try:
            test.do('quit')
        except Wrong:
            pass
        code = test.engine.wait(20) if test.engine is not None else 0
        yield result(code == 0, 'the engine quits', 'exit code %s' % code)
    except (RuntimeError, OSError, subprocess.SubprocessError) as e:
        yield result(False, 'the run', str(e))
    finally:
        test.close()


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--engine', required=True, help='the standalone engine to run')
    ap.add_argument('--log', help='write the results to this file too')
    ap.add_argument('--only', help='only the checks with these words in what they are about')
    args = ap.parse_args(argv)

    if not sys.platform.startswith('linux'):
        log('The clipboard exchange check is for Linux only')
        return 0
    missing = [tool for tool in ('Xvfb', 'xdotool') if shutil.which(tool) is None]
    if missing:
        log('FAIL missing: %s' % ', '.join(missing))
        return 1

    out = []
    passed = 0
    for ok, line in run(os.path.abspath(args.engine), args.only):
        log(line)
        out.append(line)
        passed += ok
    out.append('%d of %d checks passed' % (passed, len(out)))
    log(out[-1])
    if args.log:
        os.makedirs(os.path.dirname(os.path.abspath(args.log)), exist_ok=True)
        with open(args.log, 'w', encoding='utf-8') as f:
            f.write('\n'.join(out) + '\n')
    return 0 if passed == len(out) - 1 else 1


if __name__ == '__main__':
    sys.exit(main())
