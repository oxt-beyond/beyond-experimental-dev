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

"""What the checks of the clipboard and of drag and drop share:
clipboard_exchange_check.py for Linux, windows_exchange_check.py and
mac_exchange_check.py.

A test has an engine, which runs tools/ci/clipboard-exchange-check.livecodescript
and does the lines of script that a check writes, and another program beside it,
which copies, pastes and drags as programs of that platform do and writes what
happens. A check is a function that is given the test, and raises Wrong.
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
SCRIPT = os.path.join(HERE, 'clipboard-exchange-check.livecodescript')
# Of the script's window, and in it
WINDOW = 'Exchange'
FIELD = '100,50'
BUTTON = '300,50'

# Says the text that is on the clipboard
TEXT = 'say about(textEncode(the clipboardData["text"], "UTF-8"))\n'
# What a picture is: its size, and the colour of its first pixel
PICTURE = ('create image "Seen"\nset the text of image "Seen" to %s\n'
           'local tA, tR, tG, tB\nget binaryDecode("CCCC", the imageData of image "Seen", tA, tR, tG, tB)\n'
           'say the width of image "Seen" && the height of image "Seen" && tR && tG && tB\n'
           'delete image "Seen"\n')


def log(msg=''):
    print(msg, flush=True)


def checks_of(checks):
    """What writes "@check('what it is about')" above a function"""
    def check(what):
        def add(function):
            checks.append((what, function))
            return function
        return add
    return check


class Wrong(Exception):
    pass


class Silent(Wrong):
    """The other program runs, and has not said one word: it hangs before it has done anything"""


def same(got, wanted, what='it'):
    if got != wanted:
        raise Wrong('%s is %s, not %s' % (what, short(got), short(wanted)))


def short(value):
    text = value.decode('latin-1') if isinstance(value, bytes) else str(value)
    return ascii(text if len(text) <= 120 else text[:120] + '...')


def once_it_may(do, seconds=10):
    """What do() gives. Windows refuses a file that has just been written for a moment,
    while something else has it open, as a virus scanner does."""
    end = time.time() + seconds
    while True:
        try:
            return do()
        except PermissionError:
            if time.time() > end:
                raise
            time.sleep(0.02)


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


class Other:
    """The other program, while it runs, or one more with this command"""
    def __init__(self, test, args, command=None):
        test.others += 1
        self.out = test.path('other%d' % test.others)
        with open(self.out, 'wb') as out:
            self.proc = subprocess.Popen((command or test.other_command()) + args, stdin=subprocess.PIPE,
                                         stdout=out, stderr=subprocess.STDOUT, env=test.env)
        # How many of its lines have been waited for
        self.over = 0

    def lines(self):
        """The whole lines that it has written"""
        with open(self.out, encoding='utf-8', errors='replace') as f:
            return f.read().rpartition('\n')[0].splitlines()

    def asked(self):
        return [line[6:] for line in self.lines() if line.startswith('ASKED ')]

    def wait_for(self, word, seconds=20):
        """The next line that begins so, after the one that was waited for before"""
        end = time.time() + seconds
        while time.time() < end:
            has_ended = self.proc.poll() is not None
            for n, line in enumerate(self.lines()[self.over:], self.over + 1):
                if line.split(' ')[0] == word:
                    self.over = n
                    return line
            if has_ended:
                break
            time.sleep(0.02)
        said = self.lines()
        if not said and self.proc.poll() is None:
            raise Silent('the other program hangs: it has said nothing in %s seconds' % seconds)
        raise Wrong('the other program never said %s but %s' % (word, short('; '.join(said))))

    def end(self):
        self.proc.stdin.close()
        try:
            self.proc.wait(20)
        except subprocess.TimeoutExpired:
            self.proc.kill()
            self.proc.wait()


class Engine:
    """An engine that runs the script"""
    def __init__(self, test):
        self.test = test
        self.proc = None
        self.is_stopped = False

    def do(self, script, seconds=60):
        """What a script says that runs in the engine, as bytes"""
        if self.proc is None or self.proc.poll() is not None:
            self.steps = 0
            self.is_stopped = False
            self.folder = tempfile.mkdtemp(prefix='engine', dir=self.test.work)
            self.proc = subprocess.Popen(self.test.engine_command(), cwd=self.test.work,
                                         env=dict(self.test.engine_env(), OXT_EXCHANGE=self.test.named(self.folder)),
                                         stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        self.steps += 1
        step = os.path.join(self.folder, 'step%d' % self.steps)
        said = os.path.join(self.folder, 'said%d' % self.steps)
        self.test.write(step, script.encode('latin-1'))
        end = time.time() + seconds
        while not os.path.exists(said):
            if self.proc.poll() is not None:
                raise Wrong('the engine ended with %s' % self.proc.poll())
            if time.time() > end:
                doing = self.doing()
                self.stop()
                raise Wrong('the script did not end' + doing)
            time.sleep(0.01)
        text = once_it_may(lambda: self.test.read(said))
        if text.startswith(b'ERROR'):
            raise Wrong('a script error: %s' % short(text))
        return text[:-1] if text.endswith(b'\n') else text

    def quit(self):
        """The exit code of one that is told to quit"""
        if self.proc is None:
            return 0
        try:
            self.do('quit')
        except Wrong:
            # (it is gone before it can say that it did this)
            if self.is_stopped:
                raise
        return self.proc.wait(20)

    def doing(self):
        """What one is doing that does not answer (a Mac has a program that says so)"""
        if sys.platform != 'darwin':
            return ''
        sample = subprocess.run(['sample', str(self.proc.pid), '1'], stdout=subprocess.PIPE,
                                stderr=subprocess.DEVNULL).stdout.decode(errors='replace')
        return '. What it is doing:\n' + '\n'.join(sample.partition('Call graph:')[2].splitlines()[:60])

    def stop(self):
        if self.proc is not None and self.proc.poll() is None:
            self.is_stopped = True
            self.proc.kill()
            self.proc.wait()

    def memory(self):
        """How much it uses, in MB"""
        return int(subprocess.check_output(['ps', '-o', 'rss=', '-p', str(self.proc.pid)])) // 1024


class Test:
    """An engine on a screen, and the other program beside it. Each platform's says
    how the two are started, and what the other program is asked."""
    # What to do before a check is made once more, where the other program can hang before its
    # first word and nothing that the engine does is the reason (None: that is a failure)
    after_a_hang = None

    def __init__(self, engine, data):
        self.work = tempfile.mkdtemp(prefix='oxt-exchange-')
        self.engine_path = engine
        self.engine = Engine(self)
        self.do = self.engine.do
        self.others = 0
        for name, content in data.items():
            self.write(name, content)
        self.env = dict(os.environ)
        self.open_screen()

    def open_screen(self):
        pass

    def close_screen(self):
        pass

    def engine_command(self):
        return [self.engine_path, self.named(SCRIPT)]

    def engine_env(self):
        """The environment of the engine (that of the other program is "env")"""
        return self.env

    def path(self, name):
        return os.path.join(self.work, name)

    def named(self, name):
        """The path as the engine and the other program have it"""
        return self.path(name)

    def write(self, name, data):
        with open(self.path(name) + '.new', 'wb') as f:
            f.write(data)
        once_it_may(lambda: os.replace(self.path(name) + '.new', self.path(name)))

    def read(self, name):
        with open(self.path(name), 'rb') as f:
            return f.read()

    # The other program

    def forms(self, forms):
        """FORM=NAME[:HOW] with the files that are meant (a form's own name can have an
        equals sign)"""
        return [f.rpartition('=')[0] + '=' + self.named(f.rpartition('=')[2]) for f in forms]

    @contextlib.contextmanager
    def other(self, *args):
        other = Other(self, list(args))
        try:
            yield other
        finally:
            other.end()

    def ended(self):
        """The dragAction in dragEnd, after a drag from the button"""
        return self.do('repeat 100 times\n'
                       'if the uEnded of stack "Exchange" is not empty then exit repeat\n'
                       'wait 20 milliseconds with messages\n'
                       'end repeat\n'
                       'say the uEnded of stack "Exchange"').decode()

    def close(self):
        self.engine.stop()
        self.close_screen()
        shutil.rmtree(self.work, ignore_errors=True)


def run(test, checks, only=None):
    """Each check's line as soon as it is over: whether it passed, and the line. (What a
    check returns is written there too.)"""
    def result(ok, what, detail):
        return ok, '%s %s%s' % ('PASS' if ok else 'FAIL', what, '' if ok else ': ' + detail)

    try:
        for what, function in checks:
            if only and not any(words in what or words in function.__name__ for words in only):
                continue
            try:
                try:
                    note = function(test)
                except Silent as e:
                    if test.after_a_hang is None:
                        raise
                    log('NOTE %s: %s. It is made once more.' % (what, e))
                    test.after_a_hang()
                    note = function(test)
                yield result(True, what + (', ' + note if note else ''), '')
            except Wrong as e:
                yield result(False, what, str(e))
        try:
            code = test.engine.quit()
            yield result(code == 0, 'the engine quits', 'exit code %s' % code)
        except Wrong as e:
            yield result(False, 'the engine quits', str(e))
    except (RuntimeError, OSError, subprocess.SubprocessError) as e:
        yield result(False, 'the run', str(e))
    finally:
        test.close()


def report(results, log_file=None):
    """Writes each line as soon as it is there. The exit status."""
    out = []
    passed = 0
    for ok, line in results:
        log(line)
        out.append(line)
        passed += ok
    out.append('%d of %d checks passed' % (passed, len(out)))
    log(out[-1])
    if log_file:
        os.makedirs(os.path.dirname(os.path.abspath(log_file)), exist_ok=True)
        with open(log_file, 'w', encoding='utf-8') as f:
            f.write('\n'.join(out) + '\n')
    return 0 if passed == len(out) - 1 else 1


def arguments(description):
    """What every check takes"""
    ap = argparse.ArgumentParser(description=description)
    ap.add_argument('--engine', required=True, help='the standalone engine to run')
    ap.add_argument('--log', help='write the results to this file too')
    ap.add_argument('--only', action='append', metavar='WORDS',
                    help='only the checks with these words in what they are about (may be given more than once)')
    return ap
