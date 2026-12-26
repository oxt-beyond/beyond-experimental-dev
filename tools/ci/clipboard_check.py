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

"""Check that text an OXT-Beyond engine puts on the clipboard on Linux is
still there after the engine quits, when a clipboard manager runs, and that a
script gets what other programs have copied, and they what a script has.

  python3 tools/ci/clipboard_check.py --engine FILE [--log FILE]
      [--timeout SECONDS]

On X11 the data of a selection stays with the application that owns it,
so the CLIPBOARD goes when that application quits, unless a clipboard
manager keeps it: the freedesktop.org protocol has the owner ask the
owner of the CLIPBOARD_MANAGER selection to SAVE_TARGETS, and the manager
then reads the data (with MULTIPLE, as the managers of GNOME and Xfce
do) and takes the CLIPBOARD over. The engine does this as it quits (the
Linux clipboard's FlushData).

The check starts its own X server (Xvfb) and runs these on it:

  1. With no clipboard manager, the engine sets the clipboard and quits:
     it must quit at once (it waits for no manager), and the text goes
     with it, as before.
  2. While the engine runs, another program reads the text. The text
     must be there before the engine says that it is: a program that is
     quick to read it finds nothing otherwise. (The engine has two
     connections to the display, and what goes out on one can overtake
     what goes out on the other.)
  3. With this script's own clipboard manager (--manager, a small one
     that does what the managers of GNOME and Xfce do), the engine sets
     the clipboard and quits: the manager must have been asked to save
     it and have got it in the same order, and reading the CLIPBOARD
     afterwards must give the text.
  4. The same, with text outside ASCII.
  5. The same, with files: another program gets their URIs as the
     text/uri-list that file managers write, with nothing for an empty
     line at the end of the script's list.
  6. What other programs have copied (--owner, one that does as it is
     told). Up to 0.2.9 a script got none of these right:
       - files, as file managers and older programs write them: their
         paths, one on each line, and nothing else. Each but the first
         had "file://" before it, and an empty line came after the last;
       - text from a program that offers nothing else, as xclip does: the
         last of what a program offers was left out;
       - text from a program that does what it is asked to, as xsel does:
         everything it offers was asked for, DELETE among it, which has it
         forget its text;
       - text from a program that names its encoding when it is asked for
         TEXT, as xsel does;
       - text from a program that says that it is there before it is, as the
         engine itself did (see 2);
       - nothing when the program refuses: there was what it had been
         asked for before;
       - HTML in UTF-16, as Chromium gives what is dragged from it: each
         letter had a zero before it;
       - more text, or a larger picture, than goes into one piece
         (256 KB for a GTK program): there were 8 bytes of something else;
       - a picture that takes its program two seconds to make.
     And a script that locks the clipboard goes on finding what was there
     when it did, whatever another program copies then. One that has a
     command copy something, with shell(), finds that and not what it had
     copied itself, and what it copies after that is there for others.

The engine runs tools/ci/clipboard-check.livecodescript. It is a
standalone engine (the runtime's Standalone, or the bin folder's
standalone-community), which opens that script-only stack as a user's
standalone opens its stack. Needs Xvfb and python3-xlib.

Exit status 0 when every check passed, 1 otherwise. Under GitHub Actions
a failure is an annotation and the results go into the job summary.
"""

import argparse
import concurrent.futures
import hashlib
import json
import os
import select
import shutil
import subprocess
import struct
import sys
import tempfile
import time
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
SCRIPT = os.path.join(HERE, 'clipboard-check.livecodescript')
# The target that files have
URI_LIST = 'text/uri-list'


def log(msg=''):
    print(msg, flush=True)


# ---------------------------------------------------------------------------
# The clipboard manager (run as a process of its own, with --manager)

def run_manager(display_name, ready_file, log_file):
    from Xlib import X, Xatom, display
    from Xlib.protocol import event

    d = display.Display(display_name)
    root = d.screen().root
    win = root.create_window(0, 0, 1, 1, 0, X.CopyFromParent, event_mask=X.PropertyChangeMask)

    def atom(name):
        return d.intern_atom(name)

    CLIPBOARD, MANAGER = atom('CLIPBOARD'), atom('CLIPBOARD_MANAGER')
    SAVE_TARGETS, TARGETS = atom('SAVE_TARGETS'), atom('TARGETS')
    MULTIPLE, ATOM_PAIR = atom('MULTIPLE'), atom('ATOM_PAIR')

    out = open(log_file, 'a', encoding='utf-8')

    def note(text):
        out.write(text + '\n')
        out.flush()

    win.set_selection_owner(MANAGER, X.CurrentTime)
    d.flush()
    if d.get_selection_owner(MANAGER) != win:
        note('ERROR could not own CLIPBOARD_MANAGER')
        return 1

    saved = {}          # target atom -> (type atom, format, data)
    pending = None      # the SAVE_TARGETS request being served
    written = set()     # the properties that the owner has written for it
    with open(ready_file, 'w') as f:
        f.write('ready\n')
    note('READY')

    def notify(req, prop):
        ev = event.SelectionNotify(time=req.time, requestor=req.requestor,
                                   selection=req.selection, target=req.target,
                                   property=prop)
        req.requestor.send_event(ev)
        d.flush()

    # Asks the owner of the CLIPBOARD for the targets with MULTIPLE, as the
    # managers of GNOME and Xfce do; False if there is nothing to ask for
    def ask_multiple(targets, when):
        skip = (TARGETS, MULTIPLE, SAVE_TARGETS, atom('TIMESTAMP'), atom('DELETE'),
                atom('INSERT_PROPERTY'), atom('INSERT_SELECTION'), atom('PIXMAP'))
        pairs = []
        for t in targets:
            if t not in skip:
                pairs += [t, t]
        if not pairs:
            return False
        written.clear()
        win.change_property(MULTIPLE, ATOM_PAIR, 32, pairs)
        win.convert_selection(CLIPBOARD, MULTIPLE, MULTIPLE, when)
        d.flush()
        return True

    while True:
        ev = d.next_event()
        if ev.type == X.PropertyNotify:
            if ev.state == X.PropertyNewValue:
                written.add(ev.atom)
        elif ev.type == X.SelectionRequest and ev.selection == MANAGER:
            if ev.target == SAVE_TARGETS:
                targets = []
                if ev.property != X.NONE:
                    p = ev.requestor.get_full_property(ev.property, Xatom.ATOM)
                    if p is not None:
                        targets = list(p.value)
                note('SAVE_TARGETS %s' % (' '.join(d.get_atom_name(t) for t in targets) or '(all)'))
                pending = ev
                saved = {}
                if targets:
                    ask_multiple(targets, ev.time)
                else:
                    # No list: save every target the owner offers
                    win.convert_selection(CLIPBOARD, TARGETS, TARGETS, ev.time)
                    d.flush()
            else:
                notify(ev, X.NONE)
        elif ev.type == X.SelectionNotify and ev.selection == CLIPBOARD and pending is not None \
                and ev.target == TARGETS:
            p = win.get_full_property(TARGETS, Xatom.ATOM) if ev.property != X.NONE else None
            targets = list(p.value) if p is not None else []
            note('TARGETS %s' % ' '.join(d.get_atom_name(t) for t in targets))
            if not ask_multiple(targets, pending.time):
                notify(pending, X.NONE)
                pending = None
        elif ev.type == X.SelectionNotify and ev.selection == CLIPBOARD and pending is not None:
            if ev.property == X.NONE:
                note('MULTIPLE refused')
                notify(pending, X.NONE)
                pending = None
                continue
            p = win.get_full_property(MULTIPLE, ATOM_PAIR)
            values = list(p.value) if p is not None else []
            for i in range(0, len(values) - 1, 2):
                target, prop = values[i], values[i + 1]
                if prop == X.NONE:
                    note('NOT CONVERTED %s' % d.get_atom_name(target))
                    continue
                if prop not in written:
                    note('TOO EARLY %s' % d.get_atom_name(target))
                data = win.get_full_property(prop, X.AnyPropertyType)
                if data is not None:
                    value = data.value
                    if isinstance(value, str):
                        value = value.encode('latin-1')
                    saved[target] = (data.property_type, data.format, value)
                    note('SAVED %s %d bytes' % (d.get_atom_name(target), len(value)))
            win.set_selection_owner(CLIPBOARD, ev.time)
            d.flush()
            notify(pending, pending.property if saved else X.NONE)
            note('SAVED_ALL %d' % len(saved))
            pending = None
        elif ev.type == X.SelectionRequest and ev.selection == CLIPBOARD:
            prop = ev.property if ev.property != X.NONE else ev.target
            if ev.target == TARGETS:
                ev.requestor.change_property(prop, Xatom.ATOM, 32, [TARGETS] + list(saved))
                notify(ev, prop)
            elif ev.target in saved:
                type_, format_, value = saved[ev.target]
                ev.requestor.change_property(prop, type_, format_, value)
                notify(ev, prop)
            else:
                notify(ev, X.NONE)


# ---------------------------------------------------------------------------
# A program that has copied something (run as a process of its own, with
# --owner). What it is and how the program gives it is in a JSON file:
#
#   offers   [target, text or None], in the order that it lists them. One with
#            None is refused
#   file     the picture that it gives for a target with the text "(file)"
#   piece    how many bytes it gives in one piece. More goes with INCR
#            (ICCCM 2.7.2), and until that has ended it answers nobody else,
#            as small programs do, unless "several" is there
#   wait     how many seconds it takes to make something but the list, or
#            only what "slow" names
#   names    the target that it names in its answer, where it is another one
#   encoding what its text is in, where that is not UTF-8
#   early    how many seconds before the data it says that it is there
#   log      where it writes what it was asked for

def run_owner(display_name, ready_file, spec_file):
    from Xlib import X, Xatom, display
    from Xlib.protocol import event

    with open(spec_file, encoding='utf-8') as f:
        spec = json.load(f)
    d = display.Display(display_name)
    win = d.screen().root.create_window(0, 0, 1, 1, 0, X.CopyFromParent)
    CLIPBOARD, TARGETS, INCR = [d.intern_atom(n) for n in ('CLIPBOARD', 'TARGETS', 'INCR')]
    offers = [(d.intern_atom(name), name, text) for name, text in spec['offers']]
    piece = spec.get('piece', 200000)
    names = {d.intern_atom(a): d.intern_atom(b) for a, b in spec.get('names', {}).items()}
    out = open(spec['log'], 'w', encoding='utf-8')
    forgotten = False
    # What goes in pieces: [window, property, target, the bytes that are left,
    # the request], the oldest first
    sending = []

    def notify(request, prop):
        request.requestor.send_event(event.SelectionNotify(
            time=request.time, requestor=request.requestor, selection=request.selection,
            target=names.get(request.target, request.target), property=prop))
        d.flush()

    def data_of(name, text):
        if text == '(file)':
            with open(spec['file'], 'rb') as f:
                return f.read()
        return text.encode(spec.get('encoding', 'utf-8'))

    win.set_selection_owner(CLIPBOARD, X.CurrentTime)
    d.flush()
    if d.get_selection_owner(CLIPBOARD) != win:
        return 1
    with open(ready_file, 'w') as f:
        f.write('ready\n')
    while True:
        ev = d.next_event()
        if ev.type == X.SelectionClear:
            return 0
        if ev.type == X.PropertyNotify and ev.state == X.PropertyDelete:
            for transfer in sending:
                window, prop, target, left, request = transfer
                if (ev.window.id, ev.atom) != (window.id, prop):
                    continue
                if left is None:
                    # The empty piece has been taken. Say once more that the data
                    # is ready, as xsel does
                    sending.remove(transfer)
                    notify(request, prop)
                else:
                    window.change_property(prop, target, 8, left[:piece])
                    transfer[3] = left[piece:] if left else None
                    d.flush()
                break
        if ev.type != X.SelectionRequest or sending and not spec.get('several'):
            continue
        name = d.get_atom_name(ev.target)
        out.write(name + '\n')
        out.flush()
        prop = ev.property if ev.property != X.NONE else ev.target
        text = dict((atom, text) for atom, _, text in offers).get(ev.target)
        if ev.target == TARGETS:
            ev.requestor.change_property(prop, Xatom.ATOM, 32, [TARGETS] + [atom for atom, _, _ in offers])
        elif text is None or forgotten:
            prop = X.NONE
        elif name == 'DELETE':
            forgotten = True
            ev.requestor.change_property(prop, d.intern_atom('NULL'), 32, [])
        else:
            if spec.get('slow', name) == name:
                time.sleep(spec.get('wait', 0))
            data = data_of(name, text)
            if spec.get('early'):
                notify(ev, prop)
                time.sleep(spec['early'])
                ev.requestor.change_property(prop, ev.target, 8, data)
                d.flush()
                continue
            if len(data) <= piece:
                ev.requestor.change_property(prop, ev.target, 8, data)
            else:
                ev.requestor.change_attributes(event_mask=X.PropertyChangeMask)
                ev.requestor.change_property(prop, INCR, 32, [len(data)])
                sending.append([ev.requestor, prop, ev.target, data, ev])
        notify(ev, prop)


# Lists of files that another program may write, and the paths in them
FILES = (
    ('one file', 'file:///etc/hostname\r\n', ['/etc/hostname']),
    ('three files', 'file:///etc/hostname\r\nfile:///tmp/a%20b+c%25.txt\r\nfile:///tmp/%C3%A9t%C3%A9.txt\r\n',
     ['/etc/hostname', '/tmp/a b+c%.txt', '/tmp/\u00e9t\u00e9.txt']),
    ('files with their computer', 'file://localhost/etc/hostname\r\nfile://a-computer/etc/hosts\r\n',
     ['/etc/hostname', '/etc/hosts']),
    ('line feeds alone, and none after the last', 'file:///etc/hostname\nfile:///etc/hosts', ['/etc/hostname', '/etc/hosts']),
    ('a comment', '# copied\r\nfile:///etc/hostname\r\n', ['/etc/hostname']),
    ('an address of the web', 'https://openxtalk.org/a%20page\r\n', ['https://openxtalk.org/a page']),
)
# The text that is more than one piece: no letter starts where a piece does
MUCH_TEXT = 'x' + '\u00e9t\u00e9 ' * 100000


def digest(kind, data):
    """What the engine's script writes about text or a picture that it got."""
    return '%s %d %s' % (kind, len(data), hashlib.md5(data).hexdigest())


def png(side):
    """A picture of so many pixels each way, which no format makes smaller."""
    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data) & 0xffffffff)
    rows = b''.join(b'\0' + os.urandom(side * 3) for _ in range(side))
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', side, side, 8, 2, 0, 0, 0)) +
            chunk(b'IDAT', zlib.compress(rows, 1)) + chunk(b'IEND', b''))


def copied(picture):
    """Everything that another program copies: a name, how it gives it, what the
    script is to do, the line that it must write each time, and what alone the
    program may have been asked for."""
    other = ['text/x-other', 'something else']
    for label, uris, paths in FILES:
        yield (label, {'offers': [[URI_LIST, uris], other]}, 'take files',
               'FILES ' + '|'.join(paths), ['TARGETS', URI_LIST])
    words = 'caf\u00e9 au lait'
    took = digest('TEXT', words.encode('utf-8'))
    text_alone = ['TARGETS', 'UTF8_STRING']
    yield ('text from a program that offers nothing else', {'offers': [['UTF8_STRING', words]]},
           'take text', took, text_alone)
    yield ('text from a program that forgets it when asked to',
           {'offers': [['MULTIPLE', None], ['DELETE', ''], ['UTF8_STRING', words], other]}, 'take text', took, text_alone)
    yield ('all that a program offers, asked for by a script that locks the clipboard',
           {'offers': [['MULTIPLE', None], ['DELETE', ''], ['UTF8_STRING', words], other]}, 'lock and take text', took,
           text_alone + [other[0]])
    yield ('text from a program that names its encoding when it is asked for TEXT',
           {'offers': [['TEXT', words], other], 'names': {'TEXT': 'STRING'}},
           'take TEXT as it is', digest('RAW', words.encode('utf-8')), ['TARGETS', 'TEXT', other[0]])
    yield ('text from a program that says too early that it is there', {'offers': [['UTF8_STRING', words], other], 'early': 0.1},
           'take text', took, text_alone)
    yield ('text that its program refuses', {'offers': [['UTF8_STRING', None], other]},
           'take text', digest('TEXT', b''), text_alone)
    html = '<b>bold</b> caf\u00e9'
    for label, encoding in (('UTF-8', 'utf-8'), ('UTF-16', 'utf-16'), ('UTF-16 without a byte order mark', 'utf-16-le'),
                            ('UTF-16 the other way round', 'utf-16-be')):
        yield ('HTML in ' + label, {'offers': [['text/html', html], other], 'encoding': encoding},
               'take html', digest('HTML', b'<p><b>bold</b> caf&eacute;</p>'), ['TARGETS', 'text/html'])
    yield ('much text', {'offers': [['UTF8_STRING', MUCH_TEXT], other]},
           'take text', digest('TEXT', MUCH_TEXT.encode('utf-8')), text_alone)
    yield ('much text in small pieces', {'offers': [['UTF8_STRING', MUCH_TEXT], other], 'piece': 4000},
           'take text', digest('TEXT', MUCH_TEXT.encode('utf-8')), text_alone)
    yield ('text from a program that is late with something else, asked for by a script that locks the clipboard',
           {'offers': [['text/x-late', 'y' * len(MUCH_TEXT)], ['UTF8_STRING', MUCH_TEXT], other], 'slow': 'text/x-late',
            'wait': 1.5, 'several': True},
           'lock and take text', digest('TEXT', MUCH_TEXT.encode('utf-8')), ['text/x-late', other[0]] + text_alone)
    with open(picture, 'rb') as f:
        took = digest('IMAGE', f.read())
    offers = [['image/png', '(file)'], ['image/bmp', '(file)'], other]
    yield ('a large picture', {'offers': offers, 'file': picture}, 'take image', took, ['TARGETS', 'image/png'])
    yield ('a large picture that takes two seconds', {'offers': offers, 'file': picture, 'wait': 2},
           'take image', took, ['TARGETS', 'image/png'])


# ---------------------------------------------------------------------------
# Reading the CLIPBOARD, as a pasting application does. Its text has to be there
# before the word that it is, as other programs read it at once.

TOO_EARLY = '(the word that the text is there came before the text)'


def read_clipboard(display_name, target='UTF8_STRING', timeout=5.0):
    from Xlib import X, display

    d = display.Display(display_name)
    win = d.screen().root.create_window(0, 0, 1, 1, 0, X.CopyFromParent, event_mask=X.PropertyChangeMask)
    CLIPBOARD, TARGET = d.intern_atom('CLIPBOARD'), d.intern_atom(target)
    PROP = d.intern_atom('OXT_CLIPBOARD_CHECK')
    if d.get_selection_owner(CLIPBOARD) == X.NONE:
        d.close()
        return None
    win.convert_selection(CLIPBOARD, TARGET, PROP, X.CurrentTime)
    d.flush()
    end = time.time() + timeout
    text, written = None, False
    while time.time() < end:
        if not d.pending_events():
            select.select([d.fileno()], [], [], 0.1)
            continue
        ev = d.next_event()
        if ev.type == X.PropertyNotify and ev.atom == PROP and ev.state == X.PropertyNewValue:
            written = True
        if ev.type == X.SelectionNotify:
            if ev.property != X.NONE and not written:
                text = TOO_EARLY
            elif ev.property != X.NONE:
                p = win.get_full_property(PROP, X.AnyPropertyType)
                if p is not None:
                    value = p.value
                    if isinstance(value, str):
                        value = value.encode('latin-1')
                    text = value.decode('utf-8', 'replace')
            break
    d.close()
    return text


# ---------------------------------------------------------------------------
# The check

def start_xvfb():
    xvfb = shutil.which('Xvfb')
    if not xvfb:
        raise RuntimeError('Xvfb is not installed')
    r, w = os.pipe()
    proc = subprocess.Popen([xvfb, '-displayfd', str(w), '-screen', '0', '1280x1024x24', '-nolisten', 'tcp'],
                            pass_fds=(w,), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    os.close(w)
    number = b''
    while not number.endswith(b'\n'):
        ready, _, _ = select.select([r], [], [], 30)
        if not ready:
            proc.kill()
            raise RuntimeError('Xvfb did not start')
        chunk = os.read(r, 16)
        if not chunk:
            raise RuntimeError('Xvfb did not start')
        number += chunk
    os.close(r)
    return proc, ':' + number.decode().strip()


def engine_log(work):
    return os.path.join(work, 'engine.log')


def engine_lines(work):
    # The next run takes the log of the one before away (run_engine), which can
    # be while this waits for its first line
    try:
        with open(engine_log(work), encoding='utf-8', errors='replace') as f:
            return [x.rstrip('\r\n') for x in f if x.strip()]
    except FileNotFoundError:
        return []


def run_engine(engine, display_name, text, work, timeout, does='text', go=''):
    if os.path.exists(engine_log(work)):
        os.remove(engine_log(work))
    env = dict(os.environ)
    env.update({'DISPLAY': display_name, 'OXT_CLIPBOARD_DOES': does, 'OXT_CLIPBOARD_TEXT': text,
                'OXT_CLIPBOARD_LOG': engine_log(work), 'OXT_CLIPBOARD_GO': go})
    started = time.time()
    try:
        proc = subprocess.run([engine, SCRIPT], cwd=work, env=env, stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, timeout=timeout)
        code, output = proc.returncode, proc.stdout.decode('utf-8', 'replace')
    except subprocess.TimeoutExpired as e:
        code, output = None, (e.stdout or b'').decode('utf-8', 'replace')
    return code, output, engine_lines(work), time.time() - started


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--engine', help='the standalone engine to run')
    ap.add_argument('--log', help='write the results to this file too')
    ap.add_argument('--timeout', type=int, default=60, help='seconds each engine run may take')
    ap.add_argument('--manager', nargs=3, metavar=('DISPLAY', 'READY', 'LOG'), help=argparse.SUPPRESS)
    ap.add_argument('--owner', nargs=3, metavar=('DISPLAY', 'READY', 'SPEC'), help=argparse.SUPPRESS)
    args = ap.parse_args(argv)

    if args.manager:
        return run_manager(*args.manager)
    if args.owner:
        return run_owner(*args.owner)
    if not args.engine:
        ap.error('--engine is required')
    if not sys.platform.startswith('linux'):
        log('The clipboard check is for Linux only')
        return 0
    engine = os.path.abspath(args.engine)

    lines, problems = [], []

    def check(name, ok, detail=''):
        lines.append('%s %s%s' % ('PASS' if ok else 'FAIL', name, (': ' + detail) if detail and not ok else ''))
        if not ok:
            problems.append('%s%s' % (name, (': ' + detail) if detail else ''))

    def start(what, *more):
        """This script as another program, once it has the selection."""
        ready = os.path.join(work, 'ready')
        proc = subprocess.Popen([sys.executable, os.path.abspath(__file__), what, display_name, ready] + list(more))
        end = time.time() + 15
        while not os.path.exists(ready) and time.time() < end and proc.poll() is None:
            time.sleep(0.05)
        if not os.path.exists(ready):
            proc.kill()
            proc.wait()
            raise RuntimeError('this script did not start as another program (python3-xlib installed?)')
        os.remove(ready)
        return proc

    work = tempfile.mkdtemp(prefix='oxt-clipboard-')
    xvfb, display_name = start_xvfb()
    manager = None
    try:
        log('X server %s, engine %s' % (display_name, engine))

        # 1. No clipboard manager: the engine quits at once, as before
        code, output, result, elapsed = run_engine(engine, display_name, 'OXT check without a manager',
                                                   work, args.timeout)
        lines += ['INFO ' + x for x in result if x.startswith('INFO ')]
        check('without a manager: the engine set the clipboard', 'SET true' in result,
              'engine log: %r, exit status %s, output: %s' % (result, code, output[-2000:]))
        check('without a manager: the engine quit within 5 seconds', code is not None and elapsed < 5,
              '%.1f seconds, exit status %s' % (elapsed, code))
        lines.append('INFO without a manager the engine ran for %.1f seconds' % elapsed)

        # 2. Another program reads the text while the engine runs
        text, go = 'OXT check with another program', os.path.join(work, 'go')
        with concurrent.futures.ThreadPoolExecutor(1) as pool:
            run = pool.submit(run_engine, engine, display_name, text, work, args.timeout, 'text', go)
            try:
                end = time.time() + args.timeout
                while time.time() < end and not run.done() and 'WAITING' not in engine_lines(work):
                    time.sleep(0.05)
                got = [read_clipboard(display_name) for _ in range(5)]
            finally:
                open(go, 'w').close()
            code, output, result, elapsed = run.result()
        os.remove(go)
        check('while the engine runs: another program gets the text, each time', got == [text] * 5,
              'read %r, expected %r each time, engine log: %r, exit status %s, output: %s'
              % (got, text, result, code, output[-2000:]))

        # 3 and 4. With a clipboard manager: the text outlives the engine
        manager_log = os.path.join(work, 'manager.log')
        manager = start('--manager', manager_log)

        for label, text in (('ASCII text', 'OXT clipboard check %d' % os.getpid()),
                            ('text outside ASCII', 'OXT été ☃ \U0001F600 %d' % os.getpid())):
            code, output, result, elapsed = run_engine(engine, display_name, text, work, args.timeout)
            check('%s: the engine set the clipboard' % label, 'SET true' in result,
                  'engine log: %r, exit status %s, output: %s' % (result, code, output[-2000:]))
            check('%s: the engine quit' % label, code is not None,
                  'timed out after %d seconds' % args.timeout)
            lines.append('INFO with a manager the engine ran for %.1f seconds' % elapsed)
            got = read_clipboard(display_name)
            check('%s: the clipboard holds the text after the engine quit' % label, got == text,
                  'read %r, expected %r' % (got, text))

        # 5. Files that the engine gives to another program
        run_engine(engine, display_name, '/etc/hostname\n/tmp/a b+c.txt\n', work, args.timeout, 'give files')
        got, wanted = read_clipboard(display_name, URI_LIST), 'file:///etc/hostname\r\nfile:///tmp/a%20b%2Bc.txt\r\n'
        check('files: another program gets their URIs and nothing else', got == wanted,
              'read %r, expected %r' % (got, wanted))

        # 6. What other programs have copied
        picture = os.path.join(work, 'picture.png')
        with open(picture, 'wb') as f:
            f.write(png(400))
        owner_log = os.path.join(work, 'owner.log')

        def start_owner(spec):
            spec_file = os.path.join(work, 'spec.json')
            with open(spec_file, 'w', encoding='utf-8') as f:
                json.dump(dict(spec, log=owner_log), f)
            return start('--owner', spec_file)

        def stop(proc):
            proc.kill()
            proc.wait()

        for label, spec, does, wanted, asks in copied(picture):
            owner = start_owner(spec)
            try:
                code, output, result, elapsed = run_engine(engine, display_name, '', work, args.timeout, does)
            finally:
                stop(owner)
            kind = wanted.split(' ')[0] + ' '
            check('%s: a script gets it, each time' % label, [x for x in result if x.startswith(kind)] == [wanted] * 2,
                  'engine log: %r, expected %r twice, exit status %s, output: %s' % (result, wanted, code, output[-2000:]))
            # What takes longer waited for something that was there already
            limit = 3 + 2 * spec.get('wait', 0)
            check('%s: it takes no longer than it must' % label, elapsed < limit,
                  '%.1f seconds, limit %d' % (elapsed, limit))
            with open(owner_log, encoding='utf-8') as f:
                asked = f.read().split('\n')[:-1]
            check('%s: the program was asked for that and nothing else' % label, sorted(set(asked)) == sorted(asks),
                  'it was asked for %s' % ' '.join(asked))

        # The script locks the clipboard, and another program copies something
        first, second = 'the first text', 'the second text'
        owners = [start_owner({'offers': [['UTF8_STRING', first]]})]
        try:
            with concurrent.futures.ThreadPoolExecutor(1) as pool:
                run = pool.submit(run_engine, engine, display_name, '', work, args.timeout, 'take text before and after', go)
                end = time.time() + args.timeout
                while time.time() < end and not run.done() and 'LOCKED' not in engine_lines(work):
                    time.sleep(0.05)
                owners.append(start_owner({'offers': [['UTF8_STRING', second]]}))
                open(go, 'w').close()
                code, output, result, elapsed = run.result()
                os.remove(go)
        finally:
            for owner in owners:
                stop(owner)
        wanted = [digest('TEXT', first.encode('utf-8')), digest('TEXT', second.encode('utf-8'))]
        check('the clipboard keeps what it held when a script locked it, until the script unlocks it',
              [line for line in result if line.startswith('TEXT ')] == wanted,
              'engine log: %r, expected %r, exit status %s, output: %s' % (result, wanted, code, output[-2000:]))

        # The script waits for a command, which copies something
        text = 'text that the script copies after that'
        owner = None
        try:
            with concurrent.futures.ThreadPoolExecutor(1) as pool:
                run = pool.submit(run_engine, engine, display_name, text, work, args.timeout, 'take text from a command', go)

                def wait_for(line):
                    end = time.time() + args.timeout
                    while time.time() < end and not run.done() and line not in engine_lines(work):
                        time.sleep(0.05)
                try:
                    wait_for('WAITING')
                    owner = start_owner({'offers': [['UTF8_STRING', first]]})
                finally:
                    open(go, 'w').close()
                try:
                    wait_for('WAITING AGAIN')
                    got = read_clipboard(display_name)
                finally:
                    os.remove(go)
                code, output, result, elapsed = run.result()
        finally:
            if owner is not None:
                stop(owner)
        check('a script finds what a command that it waited for has copied',
              [line for line in result if line.startswith('TEXT ')] == wanted[:1],
              'engine log: %r, expected %r, exit status %s, output: %s' % (result, wanted[:1], code, output[-2000:]))
        check('what the script copies after that is there for another program', got == text,
              'read %r, expected %r' % (got, text))

        with open(manager_log, encoding='utf-8', errors='replace') as f:
            manager_lines = [x.rstrip('\n') for x in f if x.strip()]
        early = [x for x in manager_lines if x.startswith('TOO EARLY')]
        check('the manager got everything before the word that it is there', not early, ', '.join(early))
        lines += ['INFO manager: ' + x for x in manager_lines]
    except RuntimeError as e:
        problems.append(str(e))
        lines.append('FAIL ' + str(e))
    finally:
        if manager is not None:
            manager.kill()
            manager.wait()
        xvfb.kill()
        xvfb.wait()
        shutil.rmtree(work, ignore_errors=True)

    log('\n'.join(lines))
    if args.log:
        with open(args.log, 'w', encoding='utf-8') as f:
            f.write('\n'.join(lines) + '\n')
    if os.environ.get('GITHUB_ACTIONS') == 'true':
        for p in problems:
            print('::error title=Clipboard check::%s' % p.replace('\n', ' '))
        summary = os.environ.get('GITHUB_STEP_SUMMARY')
        if summary:
            with open(summary, 'a', encoding='utf-8') as f:
                f.write('### Clipboard check\n\n```\n%s\n```\n' % '\n'.join(lines))
    log('Clipboard check %s' % ('passed' if not problems else 'FAILED: %d problem(s)' % len(problems)))
    return 1 if problems else 0


if __name__ == '__main__':
    sys.exit(main())
