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

"""Check on Linux that a dialog of the IDE's docked menu bar does not drag the
menu bar along under GNOME.

  python tools/ci/dialog_owner_check.py --engine FILE [--log FILE]

GNOME attaches a dialog that is marked as modal (_NET_WM_STATE_MODAL) to the
window it belongs to (WM_TRANSIENT_FOR), and the two move as one. With none of
the user's stacks on the screen the IDE's dialogs belong to its menu bar, so
dragging the dialog of File > Open pulled the docked menu bar out of its place
(Experimental's issue 144). There the engine leaves the mark away
(engine/src/lnxmisc.cpp, MCLinuxDialogWouldDragOwner); the dialog belongs to the
menu bar as before, which keeps it in front. For a dialog with the mark GNOME also
keeps the keyboard in it when the window it belongs to is clicked, so without it
the engine asks for the keyboard back (MCLinuxDialogKeepKeyboard), and the
dialog's script hears nothing of that: in a field that has lost the keyboard and
got it back the text is selected, and the next key would replace it.

--engine is the development engine: an installed OXT-Beyond's, not one in a
build's folder, which starts the repository's IDE whatever it is asked. It runs
tools/ci/dialog-owner-check.livecodescript as its home stack on an Xvfb screen
of its own, once for each name in WINDOW_MANAGERS. This script stands in for
the window manager: it gives the screen that name, reads what each dialog says
of itself, and moves the keyboard from it to the window it belongs to, as a
click there does. Only the dialogs of a stack that is the IDE's and has no title
bar may go without the mark and ask for the keyboard back, and only under
GNOME's window manager and those made from it.

Needs Xvfb and libX11. Exit status 0 when every check passed, 1 otherwise.
Only the Python 3 standard library is used.
"""

import argparse
import ctypes
import os
import shutil
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

from palette_above_check import ATOM, CLIENT_MESSAGE, ClientMessage, Screen, XEvent, log, wait_for  # noqa: E402

SCRIPT = os.path.join(HERE, 'dialog-owner-check.livecodescript')

# Each name, and whether that window manager attaches modal dialogs
WINDOW_MANAGERS = (
    ('GNOME Shell', True),
    ('Mutter (Muffin)', True),  # Cinnamon's
    ('KWin', False),
)
# The stacks of dialog-owner-check.livecodescript, in its order
OWNERS = {
    'docked': "the IDE's docked menu bar",
    'titled': "a stack of the IDE's with a title bar",
    'user': "a user's stack with no title bar",
}
DIALOGS = {'stack': 'a stack as a dialog', 'file': 'the file dialog'}


class Dialogs(Screen):
    """The screen, with what this check asks of it."""

    def __init__(self, display):
        super().__init__(display)
        x, ulong, ptr, cint = self.x, ctypes.c_ulong, ctypes.c_void_p, ctypes.c_int
        x.XQueryTree.argtypes = [ptr, ulong, ctypes.POINTER(ulong), ctypes.POINTER(ulong),
                                 ctypes.POINTER(ctypes.POINTER(ulong)), ctypes.POINTER(ctypes.c_uint)]
        x.XGetWindowProperty.argtypes = [ptr, ulong, ulong, ctypes.c_long, ctypes.c_long, cint, ulong,
                                         ctypes.POINTER(ulong), ctypes.POINTER(cint), ctypes.POINTER(ulong),
                                         ctypes.POINTER(ulong), ctypes.POINTER(ctypes.POINTER(ulong))]
        x.XFree.argtypes = [ptr]
        x.XSendEvent.argtypes = [ptr, ulong, cint, ctypes.c_long, ctypes.POINTER(XEvent)]
        # A window can go away while it is asked: not an end to this script
        self.on_error = ctypes.CFUNCTYPE(cint, ptr, ptr)(lambda display, event: 0)
        x.XSetErrorHandler(self.on_error)
        self.modal, self.state = self.atom('_NET_WM_STATE_MODAL'), self.atom('_NET_WM_STATE')

    def windows(self):
        """The windows on the screen, those not shown too."""
        root, parent, count = ctypes.c_ulong(), ctypes.c_ulong(), ctypes.c_uint()
        found = ctypes.POINTER(ctypes.c_ulong)()
        self.x.XSync(self.d, 0)
        if not self.x.XQueryTree(self.d, self.root, ctypes.byref(root), ctypes.byref(parent),
                                 ctypes.byref(found), ctypes.byref(count)):
            return []
        windows = [found[i] for i in range(count.value)]
        if found:
            self.x.XFree(found)
        return windows

    def is_marked(self, window):
        """Is the window marked as modal? A window carries its marks as it is
        shown (_NET_WM_STATE); after that it asks the window manager for a
        change, with a message, and it is the window manager that makes it."""
        kind, form, count, after = ctypes.c_ulong(), ctypes.c_int(), ctypes.c_ulong(), ctypes.c_ulong()
        data = ctypes.POINTER(ctypes.c_ulong)()
        self.x.XSync(self.d, 0)
        self.x.XGetWindowProperty(self.d, window, self.state, 0, 64, 0, ATOM,
                                  ctypes.byref(kind), ctypes.byref(form), ctypes.byref(count),
                                  ctypes.byref(after), ctypes.byref(data))
        marked = bool(data) and self.modal in data[:count.value]
        if data:
            self.x.XFree(data)
        for asked in self.messages():
            if (asked.message_type == self.state and asked.window == window and
                    self.modal in asked.l[1:3]):
                marked = asked.l[0] == 1  # 1: put the mark on, 0: take it off
        return marked

    def messages(self):
        """What windows have asked the window manager for since the last call."""
        self.x.XSync(self.d, 0)
        found, event = [], XEvent()
        while self.x.XPending(self.d):
            self.x.XNextEvent(self.d, ctypes.byref(event))
            if event.type == CLIENT_MESSAGE:
                found.append(ClientMessage.from_buffer_copy(event.xclient))
        return found

    def asks_back(self, window, owner):
        """Does the window ask for the keyboard when that goes to its owner?"""
        self.focus(window)
        time.sleep(0.3)
        self.messages()
        self.focus(owner)
        time.sleep(0.5)
        return any(asked.message_type == self.active and asked.window == window for asked in self.messages())

    def close_window(self, window):
        """Ask the window to close, as its close button does."""
        event = XEvent()
        message = event.xclient
        message.type, message.window, message.format = CLIENT_MESSAGE, window, 32
        message.message_type = self.atom('WM_PROTOCOLS')
        message.l[0] = self.atom('WM_DELETE_WINDOW')
        self.x.XSendEvent(self.d, window, 0, 0, ctypes.byref(event))
        self.x.XSync(self.d, 0)


def run(engine, wm_name):
    """{(owner, dialog): (is it marked as modal, does it ask for the keyboard
    back)}, for the dialogs that said they belong to that owner; (owner,
    'told'): did the script of the first one hear that it lost the keyboard;
    'error' when the script did not run to its end."""
    work = tempfile.mkdtemp(prefix='oxt-dialog-owner-')
    display = next(':%d' % n for n in range(91, 140) if not os.path.exists('/tmp/.X%d-lock' % n))
    shutil.copyfile(SCRIPT, os.path.join(work, 'Startup.rev'))
    env = dict(os.environ, DISPLAY=display, OXT_DOC_DIR=work, REV_TOOLS_PATH=work)
    env.pop('WAYLAND_DISPLAY', None)
    log_file = os.path.join(work, 'log.txt')
    xvfb = subprocess.Popen(['Xvfb', display, '-screen', '0', '1280x1024x24', '-nolisten', 'tcp'],
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    screen = child = None
    seen = {}

    def lines():
        try:
            with open(log_file, encoding='utf-8', errors='replace') as f:
                return [line for line in f.read().split('\n')[:-1] if line]
        except OSError:
            return []

    try:
        wait_for(lambda: os.path.exists('/tmp/.X11-unix/X' + display[1:]))
        time.sleep(0.5)
        screen = Dialogs(display)
        screen.start_wm(wm_name)
        child = subprocess.Popen([engine], cwd=work, env=env,
                                 stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

        def dialog_of(owner):
            """The dialog that belongs to the window owner once there is one,
            0 when none came."""
            found = []
            wait_for(lambda: found.extend(w for w in screen.windows() if screen.owner(w) == owner) or found, 15)
            time.sleep(0.5)  # its marks are all set by then
            return found[0] if found else 0

        for number, name in enumerate(OWNERS, 1):
            wait_for(lambda: sum(line.startswith('OWNER ') for line in lines()) >= number or
                     any(line.startswith('ERROR') for line in lines()), 60)
            owner = [line.split() for line in lines() if line.startswith('OWNER %s ' % name)]
            if not owner:
                break
            window = int(owner[0][2])
            told_before = sum(line == 'SUSPENDED' for line in lines())
            for kind in DIALOGS:
                dialog = dialog_of(window)
                if not dialog:
                    seen['error'] = 'no dialog belonged to %s (%s)' % (OWNERS[name], DIALOGS[kind])
                    return seen
                seen[name, kind] = (screen.is_marked(dialog), screen.asks_back(dialog, window))
                if kind == 'stack':
                    told = sum(line == 'SUSPENDED' for line in lines())
                    seen[name, 'told'] = told > told_before
                    with open(os.path.join(work, 'seen'), 'w'):
                        pass
                else:
                    screen.close_window(dialog)
                wait_for(lambda: dialog not in screen.windows() or screen.owner(dialog) != window, 15)
        wait_for(lambda: lines() and lines()[-1].startswith(('DONE', 'ERROR')))
        if 'DONE' not in lines():
            seen['error'] = (lines() or ['the engine wrote nothing'])[-1]
        return seen
    finally:
        if child is not None:
            try:
                child.wait(5)
            except subprocess.TimeoutExpired:
                child.kill()
                child.wait()
        if screen is not None:
            screen.close()
        xvfb.terminate()
        try:
            xvfb.wait(10)
        except subprocess.TimeoutExpired:
            xvfb.kill()
        shutil.rmtree(work, ignore_errors=True)


def says(result):
    return '%smarked as modal, and %s for the keyboard back' % (
        '' if result[0] else 'not ', 'asks' if result[1] else 'does not ask')


def judge(wm_name, attaches, seen):
    """(ok, what, detail) for each check of one run."""
    results = []
    if 'error' in seen:
        results.append((False, '%s: the script ran to its end' % wm_name, seen['error']))
    for name, owner in OWNERS.items():
        # GNOME keeps the keyboard in a dialog that has the mark
        want = (False, True) if attaches and name == 'docked' else (True, False)
        for kind, dialog in DIALOGS.items():
            got = seen.get((name, kind))
            results.append((got == want,
                            '%s, %s: %s belongs to it, %s' % (wm_name, owner, dialog, says(want)),
                            'it was not seen' if got is None else 'it was ' + says(got)))
        told = seen.get((name, 'told'))
        results.append((told is want[0],
                        '%s, %s: its dialog is %stold that the keyboard has gone there' %
                        (wm_name, owner, '' if want[0] else 'not '),
                        'it was not seen' if told is None else 'it was%s' % ('' if told else ' not')))
    return results


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--engine', required=True, help='the development engine to run')
    ap.add_argument('--log', help='write the results to this file too')
    args = ap.parse_args(argv)

    if not sys.platform.startswith('linux'):
        log('The dialog owner check is for Linux only')
        return 0
    if shutil.which('Xvfb') is None:
        log('Missing: Xvfb')
        return 1

    engine = os.path.abspath(args.engine)
    results = []
    for wm_name, attaches in WINDOW_MANAGERS:
        results += judge(wm_name, attaches, run(engine, wm_name))
    out = ['%s %s%s' % ('PASS' if ok else 'FAIL', what, '' if ok else ': ' + detail)
           for ok, what, detail in results]
    for line in out:
        log(line)
        if line.startswith('FAIL') and os.environ.get('GITHUB_ACTIONS'):
            log('::error::dialog owner check: %s' % line[5:])
    if args.log:
        os.makedirs(os.path.dirname(os.path.abspath(args.log)), exist_ok=True)
        with open(args.log, 'w', encoding='utf-8') as f:
            f.write('\n'.join(out) + '\n')
    return 0 if all(ok for ok, _, _ in results) else 1


if __name__ == '__main__':
    sys.exit(main())
