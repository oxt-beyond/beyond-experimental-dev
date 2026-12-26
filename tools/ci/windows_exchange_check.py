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

"""Check on Windows what goes between an engine and other programs through the
clipboard and through drag and drop.

  python tools/ci/windows_exchange_check.py --engine FILE [--peer FILE]
      [--log FILE] [--only WORDS]

The other program is tools/ci/windows_peer.cpp, which this builds with Visual
Studio, unless --peer says where it is. The standalone engine runs
tools/ci/clipboard-exchange-check.livecodescript, as it does for
clipboard_exchange_check.py on Linux. Each of CHECKS says what it is about.

Up to 0.2.9 "copy" and "paste" did nothing while another program had the
clipboard open, "the dragAction" was "move" in dragEnd when the other program had
copied and "copy" when it had moved, a form that came in a stream was an error, a
web page of a program that does not say what is around it was empty, a script that
moved what may only be copied got the text and told the other program that it had
not, and the dragImage was not shown.

It replaces what is on the clipboard, and moves the mouse. On Linux it runs with
Wine (and MinGW), on an Xvfb screen of its own; what only Windows does is left out
there. Exit status 0 when every check passed, 1 otherwise.
"""

import contextlib
import os
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

from clipboard_exchange import (  # noqa: E402
    BUTTON, FIELD, TEXT, WINDOW, Engine, Test, Wrong, about, arguments, checks_of, log, png, report, run, same)

IS_WINDOWS = sys.platform == 'win32'
PEER = os.path.join(HERE, 'windows_peer.cpp')

CHECKS = []
check = checks_of(CHECKS)


def wide(text):
    """A text as Windows has it, with its end"""
    return text.encode('utf-16-le') + b'\0\0'


def page(fragment, around=(b'<html><body>\r\n', b'\r\n</body></html>'), says_where=True):
    """A part of a web page, as browsers copy it"""
    head = ('Version:0.9\r\nStartHTML:%010d\r\nEndHTML:%010d\r\nStartFragment:%010d\r\n'
            'EndFragment:%010d\r\nSourceURL:https://example.com/\r\n')
    before = around[0] + b'<!--StartFragment-->'
    after = b'<!--EndFragment-->' + around[1]
    start = len(head % (0, 0, 0, 0))
    first = start + len(before)
    last = first + len(fragment)
    if not says_where:
        head = head.replace('HTML:%010d', 'HTML:%d')
        start = len(head % (-1, -1, 0, 0))
        first = start + len(before)
        last = first + len(fragment)
        return (head % (-1, -1, first, last)).encode() + before + fragment + after
    return (head % (start, last + len(after), first, last)).encode() + before + fragment + after


def files(*names):
    """A list of files (DROPFILES)"""
    return struct.pack('<IiiII', 20, 0, 0, 0, 1) + ''.join(name + '\0' for name in names).encode('utf-16-le') + b'\0\0'


def bitmap(width, height, colour):
    """A picture of one colour (red, green, blue), from the bottom up"""
    row = bytes(reversed(colour)) * width
    row += b'\0' * (-len(row) % 4)
    return struct.pack('<IiiHHIIiiII', 40, width, height, 1, 24, 0, len(row) * height, 0, 0, 0, 0) + row * height


WORDS = 'Gr\u00fc\u00dfe, 10 \u20ac'
LONG = ''.join('%07d ' % n for n in range(125000))

DATA = {
    'words': wide(WORDS),
    'other': wide('other words'),
    'latin': b'words\0',
    'long': wide(LONG),
    'page': page(b'<b>bold</b>'),
    'part': page('<i>Gr\u00fc\u00dfe</i>'.encode(), (b'', b''), False),
    'files': files('C:\\one file.txt', 'C:\\100%20.txt', 'D:\\'),
    'bitmap': bitmap(20, 10, (255, 0, 0)),
    'picture': png(20, 20, (255, 0, 0)),
    'large': png(20, 20, (0, 0, 255), 1000000),
    # (as they are in a script)
    'script-words': WORDS.encode(),
    'script-long': LONG.encode(),
}


def visual_studio():
    """The folder of the newest one that has the C++ compiler"""
    folder = os.environ.get('VSINSTALLDIR')
    if not folder:
        where = os.path.join(os.environ.get('ProgramFiles(x86)', 'C:\\Program Files (x86)'),
                             'Microsoft Visual Studio', 'Installer', 'vswhere.exe')
        folder = subprocess.run([where, '-latest', '-products', '*', '-property', 'installationPath',
                                 '-requires', 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64'],
                                check=True, stdout=subprocess.PIPE, universal_newlines=True).stdout.strip()
    return folder


def build_peer(folder):
    """windows_peer.cpp, built in this folder"""
    out = os.path.join(folder, 'windows_peer.exe')
    if IS_WINDOWS:
        command = '"%s" && cl /nologo /EHsc /W3 /std:c++17 "%s" /Fe"%s" ole32.lib user32.lib shell32.lib' % (
            os.path.join(visual_studio(), 'VC', 'Auxiliary', 'Build', 'vcvars64.bat'), PEER, out)
    else:
        command = 'x86_64-w64-mingw32-g++ -std=c++17 -Wall -static "%s" -o "%s" -lole32 -luuid' % (PEER, out)
    built = subprocess.run(command, shell=True, cwd=folder, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if built.returncode != 0:
        raise RuntimeError('%s cannot be built:\n%s' % (PEER, built.stdout.decode(errors='replace')))
    return out


class WindowsTest(Test):
    """An engine, and the other program beside it"""
    def __init__(self, engine, peer=None):
        self.peer = peer
        super().__init__(engine, DATA)
        self.second = Engine(self)

    def open_screen(self):
        if not IS_WINDOWS:
            from grab_menu_check import start_xvfb
            self.xvfb, self.env['DISPLAY'] = start_xvfb()

    def close_screen(self):
        self.second.stop()
        if not IS_WINDOWS:
            self.xvfb.kill()
            self.xvfb.wait()

    def command(self, *words):
        return list(words) if IS_WINDOWS else ['wine'] + list(words)

    def engine_command(self):
        return self.command(*super().engine_command())

    def other_command(self):
        if self.peer is None:
            self.peer = build_peer(self.work)
        return self.command(self.peer)

    def named(self, name):
        path = self.path(name)
        return path.replace('\\', '/') if IS_WINDOWS else 'Z:' + path

    def ask(self, *args, seconds=60):
        """What the other program says, which does this and ends"""
        with self.other(*args) as other:
            other.proc.wait(seconds)
            return other.lines()

    @contextlib.contextmanager
    def offers(self, *forms, how='offer'):
        with self.other(how, *self.forms(forms)) as other:
            other.wait_for('READY')
            yield other

    def gets(self, form, how='read'):
        said = self.ask(how, form, self.named('got'))[-1:]
        return self.read('got') if said and said[0].startswith('GOT') else said

    def drags(self, how, place, actions, *forms):
        return self.ask(how, WINDOW, place, actions, *self.forms(forms))

    def is_dragged(self, kind, name, form, action, more=''):
        """What another program gets that something of the engine's is dragged
        onto and that did this with it, what it said, and the dragAction"""
        self.do('set the uKind of stack "Exchange" to "%s"\n'
                'set the uData of stack "Exchange" to URL "binfile:%s"\n%s' % (kind, self.named(name), more))
        with self.other('target', '600,100,200,200', action, form, self.named('got')) as other:
            other.wait_for('READY')
            self.ask('mouse', WINDOW, '300,50', '300,50:down', '305,55', '315,60', '330,70')
            self.ask('mouse', '-', '620,150', '680,180', '700,190', '702,192', '702,192:up')
            dropped = other.wait_for('DROPPED')
            ended = self.ended()
            said = other.lines()
        same(dropped, 'DROPPED ' + action)
        return said, self.read('got') if any(line.startswith('GOT') for line in said) else None, ended

    def dropped(self, engine=None):
        """The first kind of data that was dropped on the button, and what was in it"""
        kinds, _, data = (engine or self.engine).do('say the uDropped of stack "Exchange"').partition(b' ')
        return kinds.split(b',')[0] + b' ' + data


RAW = 'lock the clipboard\nsay about(the rawClipboardData["%s"])\nunlock the clipboard\n'

# What a picture is: its size, and the colour of its first pixel
PICTURE = ('create image "Seen"\nset the text of image "Seen" to %s\n'
           'local tA, tR, tG, tB\nget binaryDecode("CCCC", the imageData of image "Seen", tA, tR, tG, tB)\n'
           'say the width of image "Seen" && the height of image "Seen" && tR && tG && tB\n'
           'delete image "Seen"\n')


# What another program has copied

@check('a text that another program has copied')
def text(t):
    with t.offers('CF_UNICODETEXT=words'):
        same(t.do(TEXT), WORDS.encode())


@check('and one of a million characters')
def long_text(t):
    with t.offers('CF_UNICODETEXT=long'):
        same(t.do(TEXT), about(LONG.encode()))


@check('a script that wants the text gets only that')
def only_the_text(t):
    with t.offers('CF_UNICODETEXT=words', 'PNG=large', 'HTML Format=page') as other:
        t.do(TEXT)
        same(other.asked(), ['CF_UNICODETEXT'], 'what is asked for')


@check('the forms of an object, one of them in a stream')
def an_object(t):
    with t.offers('CF_UNICODETEXT=words', 'PNG=large:stream', 'Of its own=latin', how='offer-object'):
        same(t.do(TEXT), WORDS.encode())
        same(t.do('say about(the fullClipboardData["image"])'), about(DATA['large']))
        same(t.do(RAW % 'Of its own'), b'words\0')


@check('and those of an engine up to 0.2.9')
def an_older_engine(t):
    with t.offers('CF_UNICODETEXT=words:older', how='offer-object'):
        same(t.do(TEXT), WORDS.encode())


@check('a form that is refused is an error, and the others are there')
def refused(t):
    with t.offers('CF_UNICODETEXT=words', 'PNG=large:refuse'):
        said = t.do('lock the clipboard\ntry\nsay the rawClipboardData["PNG"]\ncatch tError\nsay "refused"\n'
                    'end try\nunlock the clipboard\n' + TEXT)
    same(said, b'refused\n' + WORDS.encode())


@check('a part of a web page')
def web_page(t):
    with t.offers('HTML Format=page', 'CF_UNICODETEXT=words'):
        same(t.do('say the clipboardData["html"]'), b'<p><b>bold</b></p>')
        same(t.do(TEXT), WORDS.encode())


@check('and one of a program that does not say what is around it')
def part_of_a_page(t):
    with t.offers('HTML Format=part'):
        same(t.do('say the clipboardData["html"]'), b'<p><i>Gr&uuml;&szlig;e</i></p>')


@check('files, with a name that looks encoded')
def copied_files(t):
    with t.offers('CF_HDROP=files'):
        same(t.do('say the clipboardData["files"]'), b'C:/one file.txt\nC:/100%20.txt\nD:/')


@check('a picture that is a bitmap')
def copied_bitmap(t):
    # (Wine lists one that is no object's, and refuses it then)
    for how in ('offer', 'offer-object') if IS_WINDOWS else ('offer-object',):
        with t.offers('CF_DIB=bitmap', how=how):
            same(t.do(PICTURE % 'the clipboardData["image"]'), b'20 10 255 0 0', 'the picture (%s)' % how)


# The clipboard while another program has it open

@check('what is copied while another program has the clipboard open')
def copies_while_open(t):
    t.do('set the clipboardData["text"] to "before"')
    with t.other('hold', '300') as other:
        other.wait_for('READY')
        t.do('set the clipboardData["text"] to "meanwhile"')
        other.wait_for('NOTHING')
    same(t.gets('CF_UNICODETEXT'), wide('meanwhile'))


@check('what is pasted then')
def pastes_while_open(t):
    with t.offers('CF_UNICODETEXT=words'):
        same(t.do(TEXT), WORDS.encode())
    with t.offers('CF_UNICODETEXT=other'):
        with t.other('hold', '300') as other:
            other.wait_for('READY')
            same(t.do(TEXT), b'other words')


@check('and when it wants what was copied before')
def wants_it_while_open(t):
    t.do('set the clipboardData["text"] to "before"')
    with t.other('hold', '50', 'CF_UNICODETEXT', t.named('held')) as other:
        other.wait_for('READY')
        t.do('set the clipboardData["text"] to "after"')
        other.wait_for('GOT')
    same(t.read('held'), wide('before'))
    same(t.gets('CF_UNICODETEXT'), wide('after'))


# What the engine has copied

@check('another program gets a text')
def gives_text(t):
    t.do('set the clipboardData["text"] to textDecode(URL "binfile:%s", "UTF-8")' % t.named('script-words'))
    same(t.gets('CF_UNICODETEXT'), wide(WORDS))
    same(t.gets('CF_UNICODETEXT', how='read-object'), wide(WORDS), 'what is in the object')


@check('and one of 20 MB')
def gives_large(t):
    t.do('put URL "binfile:%s" into tText\nput tText after tText\nput tText & tText & tText into tText\n'
         'put tText & tText & tText & tText into tText\nput byte 1 to 20000000 of tText into tText\n'
         'set the clipboardData["text"] to tText' % t.named('script-long'))
    same(about(t.gets('CF_UNICODETEXT')), about(wide((LONG * 20)[:20000000])))


@check('and the forms of a styled text')
def gives_styled(t):
    t.do('set the clipboardData["html"] to "<p>one <b>two</b></p>"')
    t.ask('read', 'FORMATS', t.named('formats'))
    got = t.read('formats').decode().split('\n')
    for form in ('CF_UNICODETEXT', 'HTML Format', 'Rich Text Format'):
        if form not in got:
            raise Wrong('%s is not in %s' % (form, got))
    html = t.gets('HTML Format')
    if b'<b>two</b>' not in html:
        raise Wrong('the web page is %s' % html)


@check('files that a script has copied')
def gives_files(t):
    t.do('set the clipboardData["files"] to "C:/one file.txt" & return & "C:/100%20.txt"')
    same(t.gets('CF_HDROP'), files('C:\\one file.txt', 'C:\\100%20.txt'))


@check('a picture is there as a bitmap too')
def gives_picture(t):
    t.do('set the clipboardData["image"] to URL "binfile:%s"' % t.named('picture'))
    same(t.gets('PNG'), DATA['picture'])
    got = t.gets('CF_DIBV5')
    same(struct.unpack('<Iii', got[:12]), (124, 20, 20), 'the bitmap')
    # The first pixel: blue, green, red
    same(got[124:127], b'\0\0\xff', 'its colour')


@check('what one engine has copied, another one pastes')
def from_engine_to_engine(t):
    t.do('set the clipboardData["html"] to "<p>one <b>two</b></p>"')
    same(t.second.do(TEXT + 'say the clipboardData["html"]'), b'one two\n<p>one <b>two</b></p>')
    t.second.do('set the clipboardData["text"] to "and back"')
    same(t.do(TEXT), b'and back')


@check('a control goes from one engine to the other')
def control_to_engine(t):
    t.do('create button "Copied"\nset the uMark of button "Copied" to "marked"\n'
         'copy button "Copied" of card 1 of stack "Exchange"\ndelete button "Copied"')
    same(t.second.do('paste\nsay the uMark of button "Copied"\ndelete button "Copied"'), b'marked')
    same(t.do('paste\nsay the uMark of button "Copied"\ndelete button "Copied"'), b'marked')


@check('what was copied is still there when the engine has quit')
def stays(t):
    t.second.do('set the clipboardData["text"] to "it stays"')
    same(t.second.quit(), 0, 'the exit code')
    same(t.gets('CF_UNICODETEXT'), wide('it stays'))


# What another program drags

@check('a text that is dropped arrives')
def dropped_text(t):
    lines = t.drags('drag', BUTTON, 'copy,move,link', 'CF_UNICODETEXT=other')
    same(lines[-1], 'FINISHED copy')
    same(t.dropped(), b'text other words')


@check('and files')
def dropped_files(t):
    lines = t.drags('drag', BUTTON, 'copy', 'CF_HDROP=files')
    same(lines[-1], 'FINISHED copy')
    same(t.dropped(), b'files C:/one file.txt\nC:/100%20.txt\nD:/')


@check('a script that moves what may only be copied has copied it')
def moves_what_is_only_copied(t):
    t.do('set the uAction of stack "Exchange" to "move"')
    try:
        same(t.drags('drag', BUTTON, 'copy', 'CF_UNICODETEXT=other')[-1], 'FINISHED copy')
        same(t.drags('drag', BUTTON, 'copy,move', 'CF_UNICODETEXT=other')[-1], 'FINISHED move')
    finally:
        t.do('set the uAction of stack "Exchange" to empty')


@check('what is only dragged across a window leaves nothing there')
def dragged_across(t):
    lines = t.drags('over', FIELD, 'copy', 'CF_UNICODETEXT=other')
    same(lines[-1], 'CANCELLED')
    same(t.do('say the keys of the dragData'), b'')


@check('a window that is closed by what is dragged across it')
def closes_itself(t):
    for message in ('dragEnter', 'dragMove', 'dragDrop'):
        t.do('create stack "Closing"\nset the rect of stack "Closing" to 100,450,400,550\n'
             'set the label of stack "Closing" to "Closing"\n'
             'set the script of stack "Closing" to "on %s" & return & "set the dragAction to copy" & return & '
             '"close this stack" & return & "end %s"%s\n'
             'go stack "Closing"' % (message, message, '' if message != 'dragDrop' else
                                     ' & return & "on dragMove" & return & "set the dragAction to copy" & return & '
                                     '"end dragMove"'))
        lines = t.ask('drag', 'Closing', '100,50', 'copy', *t.forms(['CF_UNICODETEXT=other']))
        if lines[-1].split()[0] not in ('FINISHED', 'CANCELLED'):
            raise Wrong('the other program says %s' % lines)
        same(t.do('delete stack "Closing"\nsay "here"'), b'here', 'after ' + message)


# What is dragged from the engine's window

@check('a text that is dragged to another program is copied')
def drags_text(t):
    said, got, action = t.is_dragged('text', 'script-words', 'CF_UNICODETEXT', 'copy')
    if got is None:
        raise Wrong('the other program got nothing: %s' % said)
    same(got[-2:], b'\0\0', 'its end')
    same(action, 'copy', 'the dragAction')


@check('and moved')
def moves_text(t):
    said, got, action = t.is_dragged('text', 'script-words', 'CF_UNICODETEXT', 'move',
                                     'set the uAllowed of stack "Exchange" to "copy,move"')
    t.do('set the uAllowed of stack "Exchange" to empty')
    same(said[1].split()[1], 'copy,move', 'what is allowed')
    same(action, 'move', 'the dragAction')


@check('and not taken')
def refuses_text(t):
    t.do('set the uKind of stack "Exchange" to "text"\nset the uData of stack "Exchange" to "x"')
    with t.other('target', '600,100,200,200', 'none', 'CF_UNICODETEXT', t.named('got')) as other:
        other.wait_for('READY')
        t.ask('mouse', WINDOW, '300,50', '300,50:down', '305,55', '315,60', '330,70')
        t.ask('mouse', '-', '620,150', '680,180', '700,190', '702,192', '702,192:up')
        other.wait_for('LEAVE')
        same(t.ended(), 'none', 'the dragAction')


@check('from one engine to another')
def drags_to_engine(t):
    t.second.do('set the rect of stack "Exchange" to 600,100,1000,400\nset the label of stack "Exchange" to "Second"')
    t.do('set the uKind of stack "Exchange" to "text"\nset the uData of stack "Exchange" to "across"')
    t.ask('mouse', WINDOW, '300,50', '300,50:down', '305,55', '315,60', '330,70')
    t.ask('mouse', 'Second', '100,50', '280,50', '300,50', '302,51', '302,51:up')
    same(t.ended(), 'copy', 'the dragAction')
    same(t.dropped(t.second), b'text across')


if IS_WINDOWS:
    @check('the dragImage is given to Windows')
    def drags_image(t):
        more = ('create image "Drag"\nset the text of image "Drag" to URL "binfile:%s"\n'
                'set the uImage of stack "Exchange" to the id of image "Drag"' % t.named('picture'))
        said, got, action = t.is_dragged('text', 'script-words', 'DragImageBits', 'copy', more)
        t.do('set the uImage of stack "Exchange" to empty\ndelete image "Drag"')
        if got is None:
            raise Wrong('there is none: %s' % said)
        same(struct.unpack('<ii', got[:8]), (20, 20), 'its size')

    @check('Windows makes the other forms of a text and of a picture')
    def other_forms(t):
        t.do('set the clipboardData["text"] to "words"')
        same(t.gets('CF_TEXT'), b'words\0')
        t.do('set the clipboardData["image"] to URL "binfile:%s"' % t.named('picture'))
        got = t.gets('CF_DIB')
        same(struct.unpack('<Iii', got[:12]), (40, 20, 20), 'the bitmap')


def main(argv=None):
    ap = arguments(__doc__.split('\n\n')[0])
    ap.add_argument('--peer', help='windows_peer.cpp, built (else this builds it)')
    args = ap.parse_args(argv)

    programs = [os.path.abspath(p) for p in (args.engine, args.peer) if p]
    for program in programs:
        if not os.path.isfile(program):
            log('FAIL missing: %s' % program)
            return 1
    return report(run(WindowsTest(*programs), CHECKS, args.only), args.log)


if __name__ == '__main__':
    sys.exit(main())
