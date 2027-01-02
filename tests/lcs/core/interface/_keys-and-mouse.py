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

"""The keys and the mouse of an X server, for the tests here that need real ones: what a script
does with the commands click, drag and type does not come from the system.

It reads lines, each with some of these, with a semicolon after each but the last, and answers
each line with "done", and what was asked for (or "failed" and why):

    move X Y         the mouse goes to this place of the screen
    down [N]         its button N is pressed (1 is the left one; 4 to 7 are a wheel's)
    up [N]           and let go
    press KEY        a key is pressed: a character, or a name such as Left or Shift_L
    release KEY      and let go
    key KEY          both
    focus WINDOW     the keys are for this window (the windowID of a stack)
    look             remembers which windows there are
    focus new        waits for a window that was not there then, such as a dialog, and the keys
                     are for that one
    gone             waits until that window is not there any more. (One that stays, and one in which
                     something could not be done, is cancelled)
    close WINDOW     what a click on the close box in the title of a window says to it
    wait MS          nothing for so many milliseconds
    root NAME TYPE N...
                     the root window has this property, of the type STRING (the rest is its text), or
                     another one (a list of numbers)
    panel SIDE SIZE  there is a panel at the left, right, top or bottom of the screen, as some desktops
                     have
    settings NAME N  the desktop has this setting, as GNOME gives them to programs
    visuals          which ways of showing colours there are, for the screen's own number of bits: the
                     answer is a list of class:id (from static grays, 0, to direct colors, 5)
    manage NAME      this program is the window manager of the screen, and has the name of a real one
    activate WINDOW  the user wants this window, as with a click in a task bar
    minimize WINDOW  and wants it away
    place WINDOW X Y WIDTH HEIGHT
                     the window is moved, or gets another size, as by its frame
    owner WINDOW     the answer is the window that it belongs to, 0 for none (new: of the one that the keys are for
                     since "focus new")
    view COLOR       makes a window in this colour (a number, as 0xff0000), not on the screen yet: the
                     answer is its number
    no view WINDOW   takes that one away
    where WINDOW     the answer is the place of it on the screen, as left,top,right,bottom, or nothing
                     when it is not there
    class WINDOW     the answer is what it says that its program is
    frame WINDOW     the answer is the window that is its frame, made by another program than the
                     window manager, as on GNOME
    order            the answer is a list of the windows, the one in front last
    keep             this program is the one that keeps what was copied when the program that copied
                     it ends
    kept MS          waits until one asks for that, takes the text, and gives it to all who ask for
                     so many milliseconds

It speaks the protocol of X itself (with the extension XTEST), so that nothing has to be
installed for it."""

import os
import select
import socket
import struct
import sys
import threading
import time

KEYS = {
    'BackSpace': 0xff08, 'Tab': 0xff09, 'Return': 0xff0d, 'Escape': 0xff1b, 'Home': 0xff50, 'Left': 0xff51,
    'Up': 0xff52, 'Right': 0xff53, 'Down': 0xff54, 'Prior': 0xff55, 'Next': 0xff56, 'End': 0xff57,
    'Insert': 0xff63, 'Menu': 0xff67, 'KP_Enter': 0xff8d, 'KP_Multiply': 0xffaa, 'KP_Add': 0xffab,
    'Delete': 0xffff, 'Shift_L': 0xffe1, 'Control_L': 0xffe3, 'Caps_Lock': 0xffe5, 'Alt_L': 0xffe9,
    'space': 0x20, 'semicolon': 0x3b}
KEYS.update(('F%d' % n, 0xffbd + n) for n in range(1, 13))
KEYS.update(('KP_%d' % n, 0xffb0 + n) for n in range(10))

KEY_PRESS, KEY_RELEASE, BUTTON_PRESS, BUTTON_RELEASE, MOTION = 2, 3, 4, 5, 6
SELECTION_REQUEST, SELECTION_NOTIFY = 30, 31
DESTROY_NOTIFY, UNMAP_NOTIFY, MAP_REQUEST, CONFIGURE_REQUEST, PROPERTY_NOTIFY = 17, 18, 20, 23, 28
CLIENT_MESSAGE = 33


def padded(data):
    return data + b'\0' * (-len(data) % 4)


def cookie(number):
    """The word that lets a program in, when the server wants one"""
    name = os.environ.get('XAUTHORITY') or os.path.expanduser('~/.Xauthority')
    try:
        data = open(name, 'rb').read()
    except OSError:
        return b'', b''
    at = 0
    while at < len(data):
        at += 2
        fields = []
        for _ in range(4):
            length, = struct.unpack_from('>H', data, at)
            fields.append(data[at + 2:at + 2 + length])
            at += 2 + length
        if fields[2] == b'MIT-MAGIC-COOKIE-1' and fields[1] in (b'', number.encode()):
            return fields[2], fields[3]
    return b'', b''


class Server:
    def __init__(self):
        number = os.environ['DISPLAY'].split(':')[1].split('.')[0]
        self.s = socket.socket(socket.AF_UNIX)
        self.s.connect('/tmp/.X11-unix/X' + number)
        name, data = cookie(number)
        self.count = 0
        self.s.sendall(struct.pack('<BxHHHHxx', ord('l'), 11, 0, len(name), len(data)) + padded(name) + padded(data))
        ok, length = struct.unpack('<BxxxxxH', self.read(8))
        rest = self.read(length * 4)
        if ok != 1:
            raise OSError('the X server lets nobody in')
        vendor, = struct.unpack_from('<H', rest, 16)
        formats = rest[21]
        self.window, self.events = struct.unpack_from('<I', rest, 4)[0], []
        self.first_key, self.last_key = rest[26], rest[27]
        screen = 32 + len(padded(b'x' * vendor)) + 8 * formats
        self.root, self.colors = struct.unpack_from('<II', rest, screen)
        self.size = struct.unpack_from('<HH', rest, screen + 20)
        self.visuals, self.panels, self.settings, self.views, self.said = [], [], [], 0, ''
        at, screen_depth = screen + 40, rest[screen + 38]
        for _ in range(rest[screen + 39]):
            depth, count = rest[at], struct.unpack_from('<H', rest, at + 2)[0]
            for n in range(count):
                visual, kind = struct.unpack_from('<IB', rest, at + 8 + 24 * n)
                if depth == screen_depth:
                    self.visuals.append('%d:%d' % (kind, visual))
            at += 8 + 24 * count
        found = self.ask(struct.pack('<BxHHxx', 98, 4, 5) + padded(b'XTEST'))
        if not found[8]:
            raise OSError('the X server has no XTEST')
        self.xtest = found[9]
        self.keys = {}
        self.known, self.new = [], None
        reply = self.ask(struct.pack('<BxHBBxx', 101, 2, self.first_key, self.last_key - self.first_key + 1))
        self.width = reply[1]
        self.spare = None
        for key in range(self.last_key, self.first_key - 1, -1):
            at = 32 + (key - self.first_key) * self.width * 4
            symbols = struct.unpack_from('<%dI' % self.width, reply, at)
            if not any(symbols):
                self.spare = self.spare or key
            for shift in (1, 0):
                if shift < self.width and symbols[shift]:
                    self.keys.setdefault(symbols[shift], (key, shift))
                    if not shift:
                        self.keys[symbols[0]] = (key, 0)

    def read(self, count):
        data = b''
        while len(data) < count:
            part = self.s.recv(count - len(data))
            if not part:
                raise OSError('the X server has gone')
            data += part
        return data

    def send(self, requests):
        at = 0
        while at < len(requests):
            at += 4 * struct.unpack_from('<H', requests, at + 2)[0]
            self.count += 1
        self.s.sendall(requests)

    def ask(self, request):
        """What the server answers"""
        self.send(request)
        while True:
            answer = self.next()
            if answer:
                return answer

    def next(self):
        """What comes next: an answer, or nothing when it was an event. (Those are for others, but
        for the ones about what is copied)"""
        head = self.read(32)
        if head[0] == 0:
            raise OSError('the X server says error %d' % head[1])
        if head[0] == 1:
            return head + self.read(struct.unpack_from('<I', head, 4)[0] * 4)
        if head[0] & 127 in (SELECTION_REQUEST, SELECTION_NOTIFY):
            self.events.append(head)
        return None

    def event(self, seconds):
        """The next of the events that are kept, or None when there is none in that time"""
        end = time.time() + seconds
        while not self.events and select.select([self.s], [], [], max(0, end - time.time()))[0]:
            self.next()
        return self.events.pop(0) if self.events else None

    def sync(self):
        self.ask(struct.pack('<BxH', 43, 1))

    def fake(self, kind, detail, x=0, y=0):
        self.send(struct.pack('<BBHBBxxIIxxxxxxxxhhxxxxxxxx', self.xtest, 2, 9, kind, detail, 0,
                                   self.root if kind == MOTION else 0, x, y))
        self.sync()

    def key(self, name, down):
        symbol = KEYS.get(name) or ord(name)
        if symbol > 0xff and symbol < 0xff00:
            symbol += 0x1000000
        if symbol not in self.keys:
            if self.spare is None:
                raise OSError('no key is left for ' + name)
            self.send(struct.pack('<BBHBBxx', 100, 1, 2 + self.width, self.spare, self.width) +
                           struct.pack('<I', symbol) * self.width)
            self.sync()
            self.keys = dict((s, k) for s, k in self.keys.items() if k[0] != self.spare)
            self.keys[symbol] = (self.spare, 0)
            time.sleep(0.05)
        code, shift = self.keys[symbol]
        if shift and down:
            self.fake(KEY_PRESS, self.keys[KEYS['Shift_L']][0])
        self.fake(KEY_PRESS if down else KEY_RELEASE, code)
        if shift and not down:
            self.fake(KEY_RELEASE, self.keys[KEYS['Shift_L']][0])

    def atom(self, name):
        return struct.unpack_from('<I', self.ask(
            struct.pack('<BBHHxx', 16, 0, 2 + len(padded(name)) // 4, len(name)) + padded(name)), 8)[0]

    def windows(self):
        """Those that are on the screen, the one in front last"""
        reply = self.ask(struct.pack('<BxHI', 15, 2, self.root))
        found = []
        for window in struct.unpack_from('<%dI' % struct.unpack_from('<H', reply, 16)[0], reply, 32):
            try:
                attributes = self.ask(struct.pack('<BxHI', 3, 2, window))
            except OSError:  # (it has just gone)
                continue
            # (shown, and one that gets input)
            if attributes[26] == 2 and struct.unpack_from('<H', attributes, 12)[0] == 1:
                found.append(window)
        return found

    def wait_for(self, what, name):
        end = time.time() + 15
        while time.time() < end:
            found = what()
            if found:
                return found
            time.sleep(0.02)
        raise OSError(name)

    def gone(self):
        """Waits until the new window is not there any more"""
        self.wait_for(lambda: self.new not in self.windows(), 'the window was still there')

    def cancel(self):
        """Ends the windows that are still there and should not be. The test waits for a dialog as long
        as it is open, so one that stays would hold it up for ever: now it goes on, and fails. If
        nothing else helps, the program that made the window loses its screen, and ends"""
        for attempt in range(20):
            left = [w for w in self.windows() if w not in self.known]
            if not left:
                return
            try:
                self.send(struct.pack('<BBHII', 42, 2, 3, left[-1], 0))
                self.sync()
                self.key('Escape', True)
                self.key('Escape', False)
            except OSError:  # (it has just gone)
                pass
            time.sleep(0.25)
        self.send(struct.pack('<BxHI', 113, 2, left[-1]))
        self.sync()

    def own(self, selection, window=None):
        self.send(struct.pack('<BxHIII', 22, 4, window or self.window, self.atom(selection), 0))
        self.sync()

    def open(self, window):
        self.send(struct.pack('<BBHIIhhHHHHII', 1, 0, 8, window, self.root, 0, 0, 1, 1, 0, 1, 0, 0))
        return window

    def panel(self, side, size):
        sides = ['left', 'right', 'top', 'bottom']
        at, whole = sides.index(side), self.size[1 if side in ('left', 'right') else 0]
        strut = [0] * 12
        strut[at], strut[5 + 2 * at] = size, whole
        window = self.open(self.window + 10 + len(self.panels))
        self.panels.append(window)
        self.put(window, self.atom(b'_NET_WM_STRUT_PARTIAL'), self.atom(b'CARDINAL'), 32, struct.pack('<12I', *strut))
        self.put(self.root, self.atom(b'_NET_CLIENT_LIST'), self.atom(b'WINDOW'), 32,
                 struct.pack('<%dI' % len(self.panels), *self.panels))

    def setting(self, name, value):
        """(A text and a colour come before it, as there are more settings than numbers)"""
        if not self.settings:
            self.open(self.window + 1)
            self.settings = [struct.pack('<BxH', 1, 8) + b'Net/Name' + struct.pack('<II', 0, 5) + padded(b'Plain'),
                             struct.pack('<BxH', 2, 8) + b'Net/Tint' + struct.pack('<I4H', 0, 1, 2, 3, 4)]
        name = name.encode()
        self.settings.append(struct.pack('<BxH', 0, len(name)) + padded(name) + struct.pack('<Ii', 0, value))
        self.put(self.window + 1, self.atom(b'_XSETTINGS_SETTINGS'), self.atom(b'_XSETTINGS_SETTINGS'), 8,
                 struct.pack('<B3xII', 0, 0, len(self.settings)) + b''.join(self.settings))
        self.own(b'_XSETTINGS_S0', self.window + 1)

    def put(self, window, name, kind, size, data):
        self.send(struct.pack('<BBHIIIBxxxI', 18, 0, 6 + len(padded(data)) // 4, window, name, kind, size,
                                   len(data) * 8 // size) + padded(data))

    def numbers(self, window, name):
        """What a window says about itself, when that is numbers"""
        reply = self.ask(struct.pack('<BBHIIIII', 20, 0, 6, window, self.atom(name), 0, 0, 1000))
        return struct.unpack_from('<%dI' % struct.unpack_from('<I', reply, 16)[0], reply, 32) if reply and reply[1] == 32 else ()

    def frame_of(self, window):
        """The window that says to be the frame of this one, 0 for none"""
        reply = self.ask(struct.pack('<BxHI', 15, 2, self.root))
        for frame in struct.unpack_from('<%dI' % struct.unpack_from('<H', reply, 16)[0], reply, 32):
            if window in self.numbers(frame, b'_MUTTER_FRAME_FOR'):
                return frame
        return 0

    def tell(self, window, name, *data):
        """Says something to the window manager about this window"""
        event = struct.pack('<BBHII5I', CLIENT_MESSAGE, 32, 0, window, self.atom(name), *(data + (0,) * 5)[:5])
        self.send(struct.pack('<BBHII', 25, 0, 11, self.root, 0x180000) + event)
        self.sync()

    def notify(self, request, done):
        """Tells who asked with this event that it has it"""
        at, _, window, selection, target, name = struct.unpack_from('<6I', request, 4)
        self.send(struct.pack('<BBHII', 25, 0, 11, window, 0) +
                       struct.pack('<BxHIIIII8x', SELECTION_NOTIFY, 0, at, window, selection, target, name if done else 0))
        self.sync()

    def keep(self):
        self.open(self.window)
        self.own(b'CLIPBOARD_MANAGER')

    def kept(self, seconds):
        asked = self.event(15)
        if not asked:
            raise OSError('nothing was to be kept')
        text, mine = self.atom(b'UTF8_STRING'), self.atom(b'KEPT')
        self.send(struct.pack('<BxHIIIII', 24, 6, self.window, self.atom(b'CLIPBOARD'), text, mine, 0))
        answer = self.event(5)
        if not answer or not struct.unpack_from('<I', answer, 20)[0]:
            raise OSError('the text was not given')
        reply = self.ask(struct.pack('<BBHIIIII', 20, 1, 6, self.window, mine, 0, 0, 1000))
        text_kept = reply[32:32 + struct.unpack_from('<I', reply, 16)[0]]
        self.own(b'CLIPBOARD')
        self.notify(asked, True)
        end = time.time() + seconds
        while time.time() < end:
            asked = self.event(end - time.time())
            if asked and asked[0] & 127 == SELECTION_REQUEST:
                window, _, target, name = struct.unpack_from('<4I', asked, 12)
                if target == text:
                    self.put(window, name, text, 8, text_kept)
                elif target == self.atom(b'TARGETS'):
                    self.put(window, name, self.atom(b'ATOM'), 32, struct.pack('<I', text))
                self.notify(asked, target in (text, self.atom(b'TARGETS')))

    def do(self, words):
        what, rest = words[0], words[1:]
        if what == 'move':
            self.fake(MOTION, 0, int(rest[0]), int(rest[1]))
        elif what in ('down', 'up'):
            self.fake(BUTTON_PRESS if what == 'down' else BUTTON_RELEASE, int(rest[0]) if rest else 1)
        elif what in ('press', 'release', 'key'):
            if what != 'release':
                self.key(rest[0], True)
            if what != 'press':
                self.key(rest[0], False)
        elif what == 'look':
            self.known = self.windows()
        elif what == 'focus':
            if rest[0] == 'new':
                self.new = self.wait_for(lambda: [w for w in self.windows() if w not in self.known], 'no new window')[-1]
                time.sleep(0.2)
            self.send(struct.pack('<BBHII', 42, 2, 3, self.new if rest[0] == 'new' else int(rest[0]), 0))
            self.sync()
        elif what == 'gone':
            self.gone()
        elif what == 'close':
            event = struct.pack('<BBHII5I', 33, 32, 0, int(rest[0]), self.atom(b'WM_PROTOCOLS'),
                                self.atom(b'WM_DELETE_WINDOW'), 0, 0, 0, 0)
            self.send(struct.pack('<BBHII', 25, 0, 11, int(rest[0]), 0) + event)
            self.sync()
        elif what == 'root':
            kind = self.atom(rest[1].encode())
            if rest[1] == 'STRING':
                self.put(self.root, self.atom(rest[0].encode()), kind, 8, ' '.join(rest[2:]).encode())
            else:
                self.put(self.root, self.atom(rest[0].encode()), kind, 32, struct.pack('<%dI' % len(rest[2:]), *map(int, rest[2:])))
            self.sync()
        elif what == 'panel':
            self.panel(rest[0], int(rest[1]))
            self.sync()
        elif what == 'settings':
            self.setting(rest[0], int(rest[1]))
        elif what == 'visuals':
            self.said = ' '.join(self.visuals)
        elif what == 'manage':
            threading.Thread(target=Manager(' '.join(rest)).run, daemon=True).start()
        elif what == 'activate':
            self.tell(int(rest[0]), b'_NET_ACTIVE_WINDOW', 2)
        elif what == 'minimize':
            self.tell(int(rest[0]), b'WM_CHANGE_STATE', 3)
        elif what == 'place':
            self.send(struct.pack('<BxHIHxxiiII', 12, 7, int(rest[0]), 15, *map(int, rest[1:5])))
            self.sync()
        elif what == 'owner':
            window = self.new if rest[0] == 'new' else int(rest[0])
            self.said = str((self.numbers(window, b'WM_TRANSIENT_FOR') or (0,))[0])
        elif what == 'view':
            self.views += 1
            self.said = str(self.window + 1000 + self.views)
            # (what this colour is on the screen)
            color = [257 * (int(rest[0], 0) >> shift & 255) for shift in (16, 8, 0)]
            pixel, = struct.unpack_from('<I', self.ask(struct.pack('<BxHIHHHxx', 84, 4, self.colors, *color)), 16)
            # (one as it makes itself, in this colour)
            self.send(struct.pack('<BBHIIhhHHHHIII', 1, 0, 9, int(self.said), self.root, 0, 0, 10, 10, 0, 1, 0, 2, pixel))
            self.sync()
        elif what == 'no':
            self.send(struct.pack('<BxHI', 4, 2, int(rest[1])))
            self.sync()
        elif what == 'where':
            window = int(rest[0])
            if self.ask(struct.pack('<BxHI', 3, 2, window))[26] == 2:
                width, height = struct.unpack_from('<HH', self.ask(struct.pack('<BxHI', 14, 2, window)), 16)
                x, y = struct.unpack_from('<hh', self.ask(struct.pack('<BxHIIhh', 40, 4, window, self.root, 0, 0)), 12)
                self.said = '%d,%d,%d,%d' % (x, y, x + width, y + height)
        elif what == 'class':
            reply = self.ask(struct.pack('<BBHIIIII', 20, 0, 6, int(rest[0]), 67, 0, 0, 1000))
            self.said = reply[32:].replace(b'\0', b' ').decode().strip()
        elif what == 'frame':
            self.said = str(self.frame_of(int(rest[0])))
        elif what == 'order':
            self.said = ' '.join(map(str, self.numbers(self.root, b'_NET_CLIENT_LIST_STACKING')))
        elif what == 'keep':
            self.keep()
        elif what == 'kept':
            self.kept(int(rest[0]) / 1000)
        elif what == 'wait':
            time.sleep(int(rest[0]) / 1000)
        else:
            raise OSError('no such thing to do: ' + what)
        time.sleep(0.01)


class Manager(Server):
    """A small window manager. A new window gets the keyboard, and one that the user or its program
    wants is put in front, with those that belong to it, or minimized with them. A palette gets no
    keyboard, and is in front of all that are none, but for the ones made with wlroots, which
    know no palettes: one that a program asks for there gets it. The one of GNOME lets another
    program make the frames of the windows: the window gets a property when it is to have one, and
    the frame goes with that"""

    def __init__(self, name):
        super().__init__()
        # from the back to the front, and those that are minimized or about to be
        self.shown, self.away, self.atoms = [], set(), {}
        self.send(struct.pack('<BxHIII', 2, 4, self.root, 0x800, 0x180000))
        self.open(self.window)
        for window in (self.root, self.window):
            self.put_numbers(window, b'_NET_SUPPORTING_WM_CHECK', b'WINDOW', self.window)
        self.put(self.window, self.atom(b'_NET_WM_NAME'), self.atom(b'UTF8_STRING'), 8, name.encode())
        self.knows_palettes, self.wants_frames, self.frames = name != 'wlroots wm', name == 'GNOME Shell', 0
        known = [b'_NET_SUPPORTING_WM_CHECK', b'_NET_ACTIVE_WINDOW', b'_NET_CLIENT_LIST', b'_NET_CLIENT_LIST_STACKING']
        # (KDE's does not say that it answers this one)
        if name != 'KWin':
            known.append(b'_NET_REQUEST_FRAME_EXTENTS')
        self.put_numbers(self.root, b'_NET_SUPPORTED', b'ATOM', *map(self.atom, known))
        self.sync()

    def ask(self, request):
        """A window can be gone when it is asked for something, and then there is no answer"""
        self.send(request)
        while True:
            head = self.read(32)
            if head[0] == 1:
                return head + self.read(struct.unpack_from('<I', head, 4)[0] * 4)
            if head[0] > 1:
                self.events.append(head)
            elif struct.unpack_from('<H', head, 2)[0] == self.count & 0xffff:
                return None

    def atom(self, name):
        if name not in self.atoms:
            self.atoms[name] = super().atom(name)
        return self.atoms[name]

    def put_numbers(self, window, name, kind, *numbers):
        self.put(window, self.atom(name), self.atom(kind), 32, struct.pack('<%dI' % len(numbers), *numbers))

    def run(self):
        try:
            while True:
                while not self.events:
                    head = self.read(32)
                    if head[0] > 1:
                        self.events.append(head)
                # (all that was asked for is done before anybody hears of it. A program that asks for its palette
                # and then for itself again would else find the keyboard in the palette, or not, as it happens)
                if not self.knows_palettes:
                    self.send(struct.pack('<BxH', 36, 1))
                while self.events:
                    self.see(self.events.pop(0))
                    for name in (b'_NET_CLIENT_LIST', b'_NET_CLIENT_LIST_STACKING'):
                        self.put_numbers(self.root, name, b'WINDOW', *self.shown)
                if not self.knows_palettes:
                    self.send(struct.pack('<BxH', 37, 1))
        except OSError:  # (the screen is gone)
            pass

    def see(self, event):
        kind, window = event[0] & 127, struct.unpack_from('<I', event, 8)[0]
        if kind == MAP_REQUEST:
            if self.wants_frames:
                self.send(struct.pack('<BxHIII', 2, 4, window, 0x800, 0x400000))
                self.put_numbers(window, b'_MUTTER_NEEDS_FRAME', b'CARDINAL', 1)
            self.show(window)
        elif kind == PROPERTY_NOTIFY:
            window, name = struct.unpack_from('<II', event, 4)
            if name == self.atom(b'_MUTTER_NEEDS_FRAME'):
                frame = self.frame_of(window)
                if event[16]:
                    self.send(struct.pack('<BxHI', 4, 2, frame))
                elif not frame:
                    self.frames += 1
                    self.put_numbers(self.open(self.window + self.frames), b'_MUTTER_FRAME_FOR', b'WINDOW', window)
        elif kind == CONFIGURE_REQUEST:
            x, y, width, height, border, mask = struct.unpack_from('<hhHHHH', event, 16)
            self.send(struct.pack('<BxHIHxxiiII', 12, 7, window, 15, x, y, width, height) if mask & 15 == 15 else
                      struct.pack('<BxHIHxx', 12, 3 + bin(mask & 15).count('1'), window, mask & 15) +
                      b''.join(struct.pack('<i', v) for n, v in enumerate((x, y, width, height)) if mask & (1 << n)))
            if mask & 64 and event[1] == 0:
                self.front(window)
        elif kind == DESTROY_NOTIFY or kind == UNMAP_NOTIFY and (event[0] & 128 or window not in self.away):
            if window in self.shown or window in self.away:
                self.shown = [w for w in self.shown if w != window]
                self.away.discard(window)
                if kind == UNMAP_NOTIFY:
                    self.put_numbers(window, b'WM_STATE', b'WM_STATE', 0, 0)
                    # (one that was closed before it was on the screen comes there now, and is taken away again)
                    self.send(struct.pack('<BxHI', 10, 2, window))
                self.focus()
        elif kind == CLIENT_MESSAGE:
            window, name, data = struct.unpack_from('<III', event, 4)
            if name == self.atom(b'_NET_REQUEST_FRAME_EXTENTS'):
                self.put_numbers(window, b'_NET_FRAME_EXTENTS', b'CARDINAL', 0, 0, 0, 0)
            elif name == self.atom(b'_NET_ACTIVE_WINDOW'):
                self.show(window)
                if not self.knows_palettes:
                    self.focus(window)
            elif name == self.atom(b'WM_CHANGE_STATE') and data == 3:
                for one in [window] + self.belonging(window):
                    self.shown = [w for w in self.shown if w != one]
                    self.away.add(one)
                    self.put_numbers(one, b'WM_STATE', b'WM_STATE', 3, 0)
                    self.send(struct.pack('<BxHI', 10, 2, one))
                self.focus()

    def belonging(self, window):
        return [w for w in self.shown + list(self.away) if window in self.numbers(w, b'WM_TRANSIENT_FOR')]

    def show(self, window):
        for one in [window] + (self.belonging(window) if window in self.away else []):
            self.away.discard(one)
            self.put_numbers(one, b'WM_STATE', b'WM_STATE', 1, 0)
            self.send(struct.pack('<BxHI', 8, 2, one))
            if one not in self.shown:
                self.shown.append(one)
        self.front(window)
        self.focus(0 if self.is_palette(window) else window)

    def is_palette(self, window):
        return self.atom(b'_NET_WM_WINDOW_TYPE_UTILITY') in self.numbers(window, b'_NET_WM_WINDOW_TYPE')

    def front(self, window):
        if window not in self.shown:
            return
        for one in [window] + [w for w in self.shown if w != window and (
                self.is_palette(w) if self.knows_palettes else w in self.belonging(window))]:
            self.shown = [w for w in self.shown if w != one] + [one]
            self.send(struct.pack('<BxHIHxxI', 12, 4, one, 64, 0))

    def focus(self, window=0):
        window = window or ([self.root] + [w for w in self.shown if not self.is_palette(w)])[-1]
        self.send(struct.pack('<BBHII', 42, 1, 3, window, 0))


def main():
    server = None
    for line in sys.stdin:
        try:
            server = server or Server()
            for part in line.split(';'):
                if part.split():
                    server.do(part.split())
            answer = ('done ' + server.said).strip() if server else 'done'
            if server:
                server.said = ''
        except (OSError, ValueError, IndexError, KeyError, TypeError) as e:
            answer = 'failed: %s' % e
            if server and 'focus new' in line:
                server.cancel()
        print(answer, flush=True)


if __name__ == '__main__':
    main()
