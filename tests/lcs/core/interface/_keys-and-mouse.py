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
each line with "done" (or "failed" and why):

    move X Y         the mouse goes to this place of the screen
    down [N]         its button N is pressed (1 is the left one; 4 to 7 are a wheel's)
    up [N]           and let go
    press KEY        a key is pressed: a character, or a name such as Left or Shift_L
    release KEY      and let go
    key KEY          both
    focus WINDOW     the keys are for this window (the windowID of a stack)
    close WINDOW     what a click on the close box in the title of a window says to it
    wait MS          nothing for so many milliseconds

It speaks the protocol of X itself (with the extension XTEST), so that nothing has to be
installed for it."""

import os
import socket
import struct
import sys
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
        self.s.sendall(struct.pack('<BxHHHHxx', ord('l'), 11, 0, len(name), len(data)) + padded(name) + padded(data))
        ok, length = struct.unpack('<BxxxxxH', self.read(8))
        rest = self.read(length * 4)
        if ok != 1:
            raise OSError('the X server lets nobody in')
        vendor, = struct.unpack_from('<H', rest, 16)
        formats = rest[21]
        self.first_key, self.last_key = rest[26], rest[27]
        self.root, = struct.unpack_from('<I', rest, 32 + len(padded(b'x' * vendor)) + 8 * formats)
        found = self.ask(struct.pack('<BxHHxx', 98, 4, 5) + padded(b'XTEST'))
        if not found[8]:
            raise OSError('the X server has no XTEST')
        self.xtest = found[9]
        self.keys = {}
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

    def ask(self, request):
        """What the server answers. (Events are for others: this program has asked for none)"""
        self.s.sendall(request)
        while True:
            head = self.read(32)
            if head[0] == 0:
                raise OSError('the X server says error %d' % head[1])
            if head[0] == 1:
                return head + self.read(struct.unpack_from('<I', head, 4)[0] * 4)

    def sync(self):
        self.ask(struct.pack('<BxH', 43, 1))

    def fake(self, kind, detail, x=0, y=0):
        self.s.sendall(struct.pack('<BBHBBxxIIxxxxxxxxhhxxxxxxxx', self.xtest, 2, 9, kind, detail, 0,
                                   self.root if kind == MOTION else 0, x, y))
        self.sync()

    def key(self, name, down):
        symbol = KEYS.get(name) or ord(name)
        if symbol > 0xff and symbol < 0xff00:
            symbol += 0x1000000
        if symbol not in self.keys:
            if self.spare is None:
                raise OSError('no key is left for ' + name)
            self.s.sendall(struct.pack('<BBHBBxx', 100, 1, 2 + self.width, self.spare, self.width) +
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
        elif what == 'focus':
            self.s.sendall(struct.pack('<BBHII', 42, 2, 3, int(rest[0]), 0))
            self.sync()
        elif what == 'close':
            event = struct.pack('<BBHII5I', 33, 32, 0, int(rest[0]), self.atom(b'WM_PROTOCOLS'),
                                self.atom(b'WM_DELETE_WINDOW'), 0, 0, 0, 0)
            self.s.sendall(struct.pack('<BBHII', 25, 0, 11, int(rest[0]), 0) + event)
            self.sync()
        elif what == 'wait':
            time.sleep(int(rest[0]) / 1000)
        else:
            raise OSError('no such thing to do: ' + what)
        time.sleep(0.01)


def main():
    server = None
    for line in sys.stdin:
        try:
            server = server or Server()
            for part in line.split(';'):
                if part.split():
                    server.do(part.split())
            answer = 'done'
        except (OSError, ValueError, IndexError, KeyError, TypeError) as e:
            answer = 'failed: %s' % e
        print(answer, flush=True)


if __name__ == '__main__':
    main()
