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

"""Check on a Mac what goes between an engine and other programs through the
clipboard and through drag and drop.

  python3 tools/ci/mac_exchange_check.py --engine FILE [--peer FILE]
      [--log FILE] [--only WORDS]

The FILE of --engine is the program in Standalone-Community.app. The other
program is tools/ci/mac_peer.mm, which this builds with clang, unless --peer
says where it is. The engine runs tools/ci/clipboard-exchange-check.livecodescript,
as it does for clipboard_exchange_check.py on Linux. Each of CHECKS says what it
is about.

It replaces what is on the clipboard, and moves the mouse. Exit status 0 when
every check passed, 1 otherwise.
"""

import contextlib
import os
import plistlib
import struct
import subprocess
import sys
import urllib.parse

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

from clipboard_exchange import (  # noqa: E402
    BUTTON, FIELD, PICTURE, TEXT, Engine, Test, Wrong, about, arguments, checks_of, log, png, report, run, same)

PEER = os.path.join(HERE, 'mac_peer.mm')

CHECKS = []
check = checks_of(CHECKS)

UTF8 = 'public.utf8-plain-text'


def tiff(width, height, colour):
    """A picture of one colour (red, green, blue)"""
    pixels = bytes(colour) * (width * height)
    start = 8 + 2 + 10 * 12 + 4
    entries = [(256, 4, 1, width), (257, 4, 1, height), (258, 3, 3, start), (259, 3, 1, 1), (262, 3, 1, 2),
               (273, 4, 1, start + 6), (277, 3, 1, 3), (278, 4, 1, height), (279, 4, 1, len(pixels)), (284, 3, 1, 1)]
    return (b'II*\0' + struct.pack('<IH', 8, len(entries)) + b''.join(struct.pack('<HHII', *e) for e in entries) +
            struct.pack('<IHHH', 0, 8, 8, 8) + pixels)


WORDS = 'Gr\u00fc\u00dfe, 10 \u20ac'
LONG = ''.join('%07d ' % n for n in range(125000))
PAGE = '<meta charset="utf-8"><i>Gr\u00fc\u00dfe</i>'

DATA = {
    'words': WORDS.encode(),
    'other': b'other words',
    'latin': b'words',
    'long': LONG.encode(),
    'page': PAGE.encode(),
    'wide-page': b'\xff\xfe' + PAGE.encode('utf-16-le'),
    'picture': png(20, 10, (255, 0, 0)),
    'large': png(20, 20, (0, 0, 255), 1000000),
    'tiff': tiff(20, 10, (255, 0, 0)),
    'large-tiff': tiff(2000, 1000, (255, 0, 0)),
}


def build_peer(folder, source=PEER, options=()):
    """mac_peer.mm (or another source file beside it), built in this folder"""
    out = os.path.join(folder, os.path.basename(source).partition('.')[0])
    built = subprocess.run(['clang++', '-std=c++17', '-fobjc-arc', '-Wall', '-Wno-deprecated-declarations', *options,
                            source, '-o', out, '-framework', 'Cocoa'], stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT)
    if built.returncode != 0:
        raise RuntimeError('%s cannot be built:\n%s' % (source, built.stdout.decode(errors='replace')))
    return out


class MacTest(Test):
    """An engine, and mac_peer beside it"""
    def __init__(self, engine, peer=None):
        self.peer = peer
        super().__init__(engine, DATA)
        self.second = Engine(self)

        # Two files. (macOS leaves out what is not there.)
        paths = [self.path(name) for name in ('one file.txt', 'a+b%20%.txt')]
        for name, path in zip(('file1', 'file2'), paths):
            open(path, 'w').close()
            self.write(name, ('file://' + urllib.parse.quote(path, safe='/+')).encode())
        self.write('names', plistlib.dumps(paths))
        self.files = '\n'.join(paths).encode()

    def close_screen(self):
        self.second.stop()

    def other_command(self):
        if self.peer is None:
            self.peer = build_peer(self.work)
        return [self.peer]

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

    def forms(self, forms):
        return [f if f == '+' else super(MacTest, self).forms([f])[0] for f in forms]

    def gets(self, form):
        said = self.ask('read', form, self.named('got'))[-1:]
        return self.read('got') if said and said[0].startswith('GOT') else said

    def place(self, where, engine=None):
        """A place in the window, on the screen"""
        left, top = (engine or self.engine).do('say the left of stack "Exchange" && the top of stack "Exchange"').split()
        x, y = where.split(',')
        return int(left) + int(x), int(top) + int(y)

    def after_a_hang(self):
        """(Once in some hundred runs on GitHub's Macs the other program said nothing at all for
        forty seconds. It says its first word by itself, whatever the engine does.) The button of
        the mouse may be down since then."""
        self.ask('mouse', '700,300:up')

    def drags(self, how, where, actions, *forms):
        """What another program says that drags this onto a place of the window"""
        return self.drags_to(how, self.place(where), actions, *forms)

    def drags_to(self, how, place, actions, *forms, waits=True):
        """The same with a place of the screen. It lets go there once the script has said
        what it does with it: on a busy computer that is a while after the mouse is there."""
        self.do('set the uOver of stack "Exchange" to empty')
        with self.other(how, '%d,%d' % tuple(place), actions, *self.forms(forms)) as other:
            if how == 'drag':
                other.wait_for('THERE')
                if waits:
                    self.do('repeat 250 times\n'
                            'if the uOver of stack "Exchange" is not empty then exit repeat\n'
                            'wait 20 milliseconds with messages\n'
                            'end repeat')
                other.proc.stdin.write(b'drop\n')
                other.proc.stdin.flush()
            other.proc.wait(60)
            lines = other.lines()
            for line in lines:
                if line.startswith('LATE'):
                    print('NOTE the system had not said in ten seconds that the drag was over: %s' % line[5:], flush=True)
            return lines

    def drag_from_button(self, end):
        """Drags what the button has to that place of the screen"""
        x, y = self.place(BUTTON)
        # (a click makes it the active program)
        self.ask('mouse', '%d,%d' % (x, y + 150), '%d,%d:down' % (x, y + 150), '%d,%d:up' % (x, y + 150))
        self.ask('mouse', '%d,%d' % (x, y), '%d,%d:down' % (x, y), '%d,%d' % (x + 5, y + 5), '%d,%d' % (x + 15, y + 10),
                 '%d,%d' % (x + 30, y + 20), '%d,%d' % ((x + end[0]) // 2, (y + end[1]) // 2),
                 '%d,%d' % (end[0] - 5, end[1] - 5), '%d,%d' % (end[0] - 2, end[1] - 1), '%d,%d' % end, '%d,%d:up' % end)

    def is_dragged(self, kind, name, form, action, more=''):
        """What another program gets that something of the engine's is dragged
        onto and that did this with it, what it said, and the dragAction"""
        self.do('set the uKind of stack "Exchange" to "%s"\n'
                'set the uData of stack "Exchange" to URL "binfile:%s"\n%s' % (kind, self.named(name), more))
        with self.other('target', '600,100,200,200', action, form, self.named('got')) as other:
            other.wait_for('READY')
            self.drag_from_button((702, 192))
            other.wait_for('DROPPED' if action != 'none' else 'LEAVE')
            ended = self.ended()
            said = other.lines()
        return said, self.read('got') if any(line.startswith('GOT') for line in said) else None, ended

    def dropped(self, engine=None):
        """The first kind of data that was dropped on the button, and what was in it"""
        kinds, _, data = (engine or self.engine).do('say the uDropped of stack "Exchange"').partition(b' ')
        return kinds.split(b',')[0] + b' ' + data


RAW = 'lock the clipboard\nsay about(the rawClipboardData["%s"])\nunlock the clipboard\n'
OWN_TYPE = 'com.apple.nspboard-type:Of its own'


# What another program has copied

@check('a text that another program has copied')
def text(t):
    with t.offers(UTF8 + '=words'):
        same(t.do(TEXT), WORDS.encode())


@check('and one of a million characters')
def long_text(t):
    with t.offers(UTF8 + '=long'):
        same(t.do(TEXT), about(LONG.encode()))


@check('a script that wants the text gets only that')
def only_the_text(t):
    with t.offers(UTF8 + '=words', 'public.png=large', 'public.html=page') as other:
        t.do(TEXT)
        same(other.asked(), [UTF8], 'what is asked for')


@check('a text of a program that is older than Mac OS X 10.6')
def old_text(t):
    with t.offers('NSStringPboardType=words', how='offer-old'):
        same(t.do(TEXT), WORDS.encode())


@check('a form that is refused is empty, and the others are there')
def refused(t):
    with t.offers(UTF8 + '=words', 'public.png=large:refuse'):
        same(t.do(RAW % 'public.png' + TEXT), b'\n' + WORDS.encode())


@check('a part of a web page')
def web_page(t):
    with t.offers('public.html=page', UTF8 + '=words'):
        same(t.do('say the clipboardData["html"]'), b'<p><i>Gr&uuml;&szlig;e</i></p>')


@check('and one in UTF-16')
def wide_page(t):
    with t.offers('public.html=wide-page'):
        same(t.do('say the clipboardData["html"]'), b'<p><i>Gr&uuml;&szlig;e</i></p>')


@check('files, with names that look encoded')
def copied_files(t):
    with t.offers('public.file-url=file1', '+', 'public.file-url=file2'):
        same(t.do('say the clipboardData["files"]'), t.files)


@check('and those of a program that is older than Mac OS X 10.6')
def old_files(t):
    with t.offers('NSFilenamesPboardType=names:now', how='offer-old'):
        same(t.do('say the clipboardData["files"]'), t.files)


@check('a picture')
def copied_picture(t):
    with t.offers('public.png=large'):
        same(t.do('say about(the fullClipboardData["image"])'), about(DATA['large']))


@check('and one that is a TIFF')
def copied_tiff(t):
    with t.offers('public.tiff=tiff'):
        same(t.do(PICTURE % 'the clipboardData["image"]'), b'20 10 255 0 0')


@check('which does not stay in memory')
def tiff_memory(t):
    with t.offers('public.tiff=large-tiff'):
        pastes = 'repeat %d times\nget the clipboardData["image"]\nwait 0 milliseconds with messages\nend repeat'
        t.do(pastes % 5)
        before = t.engine.memory()
        t.do(pastes % 20)
        grown = t.engine.memory() - before
    if grown > 60:
        raise Wrong('20 pictures of 6 MB made the engine %d MB larger' % grown)


@check('a form with a name of its own')
def own_form(t):
    with t.offers('org.example.own=latin'):
        same(t.do(RAW % 'org.example.own'), b'words')


@check('and one of a program that is older than Mac OS X 10.6')
def old_own_form(t):
    with t.offers('Of its own=latin', how='offer-old'):
        same(t.do(RAW % OWN_TYPE), b'words')


# What the engine has copied

@check('another program gets a text')
def gives_text(t):
    t.do('set the clipboardData["text"] to textDecode(URL "binfile:%s", "UTF-8")' % t.named('words'))
    same(t.gets(UTF8), WORDS.encode())


@check('and one of 20 MB')
def gives_large(t):
    t.do('put URL "binfile:%s" into tText\nput tText after tText\nput tText & tText & tText into tText\n'
         'put tText & tText & tText & tText into tText\nput byte 1 to 20000000 of tText into tText\n'
         'set the clipboardData["text"] to tText' % t.named('long'))
    same(about(t.gets(UTF8)), about((LONG * 20)[:20000000].encode()))


@check('and the forms of a styled text')
def gives_styled(t):
    t.do('set the clipboardData["html"] to "<p>one <b>two</b></p>"')
    got = t.gets('FORMATS').decode().split('\n')
    for form in (UTF8, 'public.html', 'public.rtf'):
        if form not in got:
            raise Wrong('%s is not in %s' % (form, got))
    html = t.gets('public.html')
    if b'<b>two</b>' not in html:
        raise Wrong('the web page is %s' % html)


@check('files that a script has copied')
def gives_files(t):
    t.do('set the clipboardData["files"] to "%s"' % t.files.decode().replace('\n', '" & return & "'))
    same(t.gets('FILES'), t.files + b'\n')


@check('a picture that a script has copied')
def gives_picture(t):
    t.do('set the clipboardData["image"] to URL "binfile:%s"' % t.named('picture'))
    same(t.gets('public.png'), DATA['picture'])


@check('a form that a script adds to what it has copied')
def adds_a_form(t):
    t.do('set the clipboardData["text"] to "words"')
    t.do('lock the clipboard\nset the rawClipboardData["org.example.own"] to "own"\nunlock the clipboard')
    same(t.gets('org.example.own'), b'own')
    same(t.gets(UTF8), b'words')


@check('and one with a name of any kind')
def adds_an_old_form(t):
    t.do('lock the clipboard\nset the rawClipboardData["%s"] to "own"\nunlock the clipboard' % OWN_TYPE)
    same(t.gets('Of its own'), b'own')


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
    same(t.gets(UTF8), b'it stays')


# What another program drags

@check('a text that is dropped arrives')
def dropped_text(t):
    lines = t.drags('drag', BUTTON, 'copy,move,link', UTF8 + '=other')
    same(lines[-1], 'FINISHED copy')
    same(t.dropped(), b'text other words')


@check('and files')
def dropped_files(t):
    lines = t.drags('drag', BUTTON, 'copy', 'public.file-url=file1', '+', 'public.file-url=file2')
    same(lines[-1], 'FINISHED copy')
    same(t.dropped(), b'files ' + about(t.files))


@check('a script that moves what may only be copied has copied it')
def moves_what_is_only_copied(t):
    t.do('set the uAction of stack "Exchange" to "move"')
    try:
        same(t.drags('drag', BUTTON, 'copy', UTF8 + '=other')[-1], 'FINISHED copy')
        same(t.drags('drag', BUTTON, 'copy,move', UTF8 + '=other')[-1], 'FINISHED move')
    finally:
        t.do('set the uAction of stack "Exchange" to empty')


@check('what is only dragged across a window leaves nothing there')
def dragged_across(t):
    lines = t.drags('over', FIELD, 'copy', UTF8 + '=other')
    same(lines[-1], 'FINISHED none')
    same(t.do('say the keys of the dragData'), b'')


@check('a window that is closed by what is dragged across it')
def closes_itself(t):
    for message in ('dragEnter', 'dragMove', 'dragDrop'):
        # (There is one already when the check is made once more)
        t.do('if there is a stack "Closing" then delete stack "Closing"\n'
             'create stack "Closing"\nset the rect of stack "Closing" to 100,450,400,550\n'
             'set the script of stack "Closing" to "on %s" & return & "set the dragAction to copy" & return & '
             '"close this stack" & return & "end %s"%s\n'
             'go stack "Closing"' % (message, message, '' if message != 'dragDrop' else
                                     ' & return & "on dragMove" & return & "set the dragAction to copy" & return & '
                                     '"end dragMove"'))
        left, top = t.do('say the left of stack "Closing" && the top of stack "Closing"').split()
        lines = t.drags_to('drag', (int(left) + 100, int(top) + 50), 'copy', UTF8 + '=other', waits=False)
        if not lines[-1].startswith('FINISHED'):
            raise Wrong('the other program says %s' % lines)
        same(t.do('delete stack "Closing"\nsay "here"'), b'here', 'after ' + message)


# What is dragged from the engine's window

@check('a text that is dragged to another program is copied')
def drags_text(t):
    said, got, action = t.is_dragged('text', 'words', UTF8, 'copy')
    if got is None:
        raise Wrong('the other program got nothing: %s' % said)
    same(action, 'copy', 'the dragAction')


@check('and moved')
def moves_text(t):
    said, got, action = t.is_dragged('text', 'words', UTF8, 'move',
                                     'set the uAllowed of stack "Exchange" to "copy,move"')
    t.do('set the uAllowed of stack "Exchange" to empty')
    same(said[1].split()[1], 'copy,move', 'what is allowed')
    same(action, 'move', 'the dragAction')


@check('and not taken')
def refuses_text(t):
    said, got, action = t.is_dragged('text', 'words', UTF8, 'none')
    same(action, 'none', 'the dragAction')


@check('from one engine to another')
def drags_to_engine(t):
    t.second.do('set the rect of stack "Exchange" to 600,100,1000,400')
    t.do('set the uKind of stack "Exchange" to "text"\nset the uData of stack "Exchange" to "across"')
    t.drag_from_button(t.place(BUTTON, t.second))
    same(t.ended(), 'copy', 'the dragAction')
    same(t.dropped(t.second), b'text across')


def main(argv=None):
    ap = arguments(__doc__.split('\n\n')[0])
    ap.add_argument('--peer', help='mac_peer.mm, built (else this builds it)')
    args = ap.parse_args(argv)

    if sys.platform != 'darwin':
        log('The Mac exchange check is for macOS only')
        return 0
    programs = [os.path.abspath(p) for p in (args.engine, args.peer) if p]
    for program in programs:
        if not os.path.isfile(program):
            log('FAIL missing: %s' % program)
            return 1
    return report(run(MacTest(*programs), CHECKS, args.only), args.log)


if __name__ == '__main__':
    sys.exit(main())
