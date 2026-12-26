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

"""Another program on an X server, for the checks of the clipboard and of
drag and drop: what an engine gives to it, and what it takes from it.

  x11_peer.py offer DISPLAY SELECTION FORM=FILE[:HOW]...
      owns SELECTION (CLIPBOARD, PRIMARY) and offers these forms, in this
      order, until something is written to its input or that ends
  x11_peer.py read DISPLAY SELECTION FORM FILE [leaves]
      reads one form into FILE ("TARGETS": the names of the forms); with
      "leaves" it is gone after the first part of data that comes in parts
  x11_peer.py drag DISPLAY WINDOW X,Y FORM=FILE[:HOW]...
      drags these forms to a place in the window with that title, and drops
      them there
  x11_peer.py over DISPLAY WINDOW X,Y FORM=FILE[:HOW]...
      drags them over that place, and away again
  x11_peer.py target DISPLAY WIDTHxHEIGHT+X+Y FORM FILE
      opens a window that takes this form from what is dropped on it

HOW is "incr" (sends it in parts, however small it is), "stops" (sends the
first part and no other), "silent" (never answers) or "refuse". Data over 256 KB
is always sent in parts (ICCCM 2.7.2, "INCR Properties"), as GTK and Qt do.

What happens is written to the output, one line each: "READY", "ASKED form",
"SENT form bytes", "LOST" (another program took the selection), "GOT bytes in
parts" ("in 0" when it came at once), "REFUSED", "NO ANSWER", "STATUS
accept|refuse action", "FINISHED accept|refuse action", "ENTER forms", "LEAVE",
"DROPPED". Needs python3-xlib.
"""

import os
import select
import sys
import time

from Xlib import X, Xatom, display, error
from Xlib.protocol import event

PART = 200000
LARGE = 262144


def say(*words):
    print(*words, flush=True)


class Peer:
    def __init__(self, name):
        self.d = display.Display(name)
        self.d.set_error_handler(lambda *args: None)
        self.root = self.d.screen().root
        self.win = self.root.create_window(0, 0, 1, 1, 0, X.CopyFromParent,
                                           event_mask=X.PropertyChangeMask)
        self.forms = []         # [(name, data, how)]
        self.sending = {}       # (window, property) -> [data, offset, type]
        self.stops = False      # whether that ends after the first part
        self.parts = 0          # how many the last form that it read came in

    def atom(self, name):
        return self.d.intern_atom(name)

    def name(self, atom):
        return self.d.get_atom_name(atom)

    def next_event(self, end, also=()):
        """The next event, or None at the end of the time or once a file
        of `also` can be read"""
        while True:
            self.d.flush()
            if self.d.pending_events():
                return self.d.next_event()
            left = end - time.time()
            if left <= 0:
                return None
            ready, _, _ = select.select([self.d.fileno()] + list(also), [], [], left)
            if any(f in ready for f in also):
                return None

    # What it offers

    def offer(self, forms):
        self.forms = []
        for f in forms:
            name, _, rest = f.partition('=')
            path, _, how = rest.partition(':')
            with open(path, 'rb') as file:
                self.forms.append((name, file.read(), how))

    def answer(self, ev):
        """Answers a request for a form, and goes on with the parts of a
        large one. False if the event is something else"""
        if ev.type == X.PropertyNotify and ev.state == X.PropertyDelete:
            key = (ev.window.id, ev.atom)
            if key in self.sending:
                data, offset, kind = self.sending[key]
                if offset and self.stops:
                    return True
                part = data[offset:offset + PART]
                ev.window.change_property(ev.atom, kind, 8, part)
                self.sending[key][1] = offset + len(part)
                if not part:
                    say('SENT', self.name(kind), len(data))
                    del self.sending[key]
            return True
        if ev.type != X.SelectionRequest:
            return False
        wanted = self.name(ev.target)
        say('ASKED', wanted)
        prop = ev.property if ev.property != X.NONE else ev.target
        done = False
        if wanted == 'TARGETS':
            atoms = [self.atom(n) for n, _, _ in self.forms]
            ev.requestor.change_property(prop, Xatom.ATOM, 32, atoms)
            done = True
        for name, data, how in self.forms:
            if name != wanted or how == 'refuse':
                continue
            if how == 'silent':
                return True
            if how in ('incr', 'stops') or len(data) > LARGE:
                ev.requestor.change_attributes(event_mask=X.PropertyChangeMask)
                ev.requestor.change_property(prop, self.atom('INCR'), 32, [len(data)])
                self.sending[(ev.requestor.id, prop)] = [data, 0, ev.target]
                self.stops = how == 'stops'
            else:
                ev.requestor.change_property(prop, ev.target, 8, data)
                say('SENT', name, len(data))
            done = True
        ev.requestor.send_event(event.SelectionNotify(
            time=ev.time, requestor=ev.requestor, selection=ev.selection, target=ev.target,
            property=prop if done else X.NONE))
        return True

    # What it takes

    def read(self, selection, form, timeout=20.0, when=X.CurrentTime, leaves=False):
        """The data of a form, None if it is refused, or False if nothing
        answers (or it is not to stay for the rest)"""
        prop, incr = self.atom('OXT_PEER'), self.atom('INCR')
        self.parts = 0
        self.win.convert_selection(self.atom(selection), self.atom(form), prop, when)
        end = time.time() + timeout
        while True:
            ev = self.next_event(end)
            if ev is None:
                return False
            if ev.type == X.SelectionNotify and ev.target == self.atom(form):
                break
        if ev.property == X.NONE:
            return None
        value = self.win.get_full_property(prop, X.AnyPropertyType)
        if value is None:
            return False
        self.win.delete_property(prop)
        if value.property_type != incr:
            if value.format == 32:
                return ' '.join(self.name(a) for a in value.value).encode()
            return bytes(value.value)
        data = b''
        while True:
            ev = self.next_event(end)
            if ev is None:
                return False
            if ev.type != X.PropertyNotify or ev.atom != prop or ev.state != X.PropertyNewValue:
                continue
            value = self.win.get_full_property(prop, X.AnyPropertyType)
            if leaves and self.parts:
                return False
            self.win.delete_property(prop)
            if value is None:
                continue
            if not value.value:
                return data
            data += bytes(value.value)
            self.parts += 1

    # Drag and drop (XDND, version 5)

    def find(self, title):
        """The window with that title, with XdndAware, and where it is"""
        aware, net_name = self.atom('XdndAware'), self.atom('_NET_WM_NAME')

        def walk(window):
            for child in window.query_tree().children:
                try:
                    name = child.get_full_property(net_name, X.AnyPropertyType)
                    name = name.value.decode('utf-8') if name is not None else child.get_wm_name()
                    if name == title and child.get_full_property(aware, X.AnyPropertyType) is not None:
                        return child
                    found = walk(child)
                except (error.XError, AttributeError):
                    continue
                if found is not None:
                    return found
            return None
        return walk(self.root)

    def message(self, window, kind, *longs):
        longs = [self.win.id] + list(longs) + [0] * (4 - len(longs))
        window.send_event(event.ClientMessage(window=window, client_type=self.atom(kind),
                                              data=(32, longs)))

    def drag(self, window, x, y, drop=True, timeout=10.0):
        selection = self.atom('XdndSelection')
        self.win.set_selection_owner(selection, X.CurrentTime)
        kinds = [self.atom(n) for n, _, _ in self.forms]
        self.win.change_property(self.atom('XdndTypeList'), Xatom.ATOM, 32, kinds)
        self.message(window, 'XdndEnter', 5 << 24 | (1 if len(kinds) > 3 else 0),
                     *(kinds + [0, 0, 0])[:3])
        place = window.translate_coords(self.root, 0, 0)
        spot = (x - place.x) << 16 | (y - place.y)
        copy = self.atom('XdndActionCopy')
        end = time.time() + timeout
        for _ in range(3):
            self.message(window, 'XdndPosition', 0, spot, X.CurrentTime, copy)
            taken = self.wait_for('XdndStatus', end)
            if taken is None:
                say('NO ANSWER')
                return
            say('STATUS', 'accept' if taken[1] & 1 else 'refuse',
                self.name(taken[4]) if taken[4] else 'none')
        if not drop or not taken[1] & 1:
            self.message(window, 'XdndLeave', 0)
            self.wait_for(None, time.time() + 1)
            return
        self.message(window, 'XdndDrop', 0, X.CurrentTime)
        taken = self.wait_for('XdndFinished', end)
        if taken is None:
            say('NO ANSWER')
        else:
            say('FINISHED', 'accept' if taken[1] & 1 else 'refuse',
                self.name(taken[2]) if taken[2] else 'none')

    def wait_for(self, kind, end):
        """The data of the next message of that kind, answering requests
        for the forms meanwhile"""
        while True:
            ev = self.next_event(end)
            if ev is None:
                return None
            if self.answer(ev):
                continue
            if ev.type == X.SelectionClear:
                say('LOST')
            if ev.type == X.ClientMessage and kind and ev.client_type == self.atom(kind):
                return list(ev.data[1])

    def target(self, geometry, form, path, timeout=60.0):
        size, x, y = geometry.split('+')
        width, height = size.split('x')
        window = self.root.create_window(int(x), int(y), int(width), int(height), 0,
                                         X.CopyFromParent, override_redirect=1,
                                         background_pixel=self.d.screen().white_pixel)
        window.change_property(self.atom('XdndAware'), Xatom.ATOM, 32, [5])
        window.map()
        self.d.sync()
        say('READY')
        end, offered = time.time() + timeout, []
        while True:
            ev = self.next_event(end, [sys.stdin])
            if ev is None:
                return
            if ev.type != X.ClientMessage:
                continue
            kind, longs = self.name(ev.client_type), list(ev.data[1])
            source = self.d.create_resource_object('window', longs[0])
            if kind == 'XdndEnter':
                offered = [a for a in longs[2:] if a]
                if longs[1] & 1:
                    offered = list(source.get_full_property(self.atom('XdndTypeList'), Xatom.ATOM).value)
                say('ENTER', ' '.join(self.name(a) for a in offered))
            elif kind == 'XdndLeave':
                say('LEAVE')
            elif kind == 'XdndPosition':
                self.message_from(window, source, 'XdndStatus',
                                  1 if self.atom(form) in offered else 0, 0, 0, longs[4])
            elif kind == 'XdndDrop':
                say('DROPPED')
                data = self.read('XdndSelection', form, when=longs[2])
                self.report(data, path)
                self.message_from(window, source, 'XdndFinished', 1 if data else 0,
                                  self.atom('XdndActionCopy') if data else 0)
                self.d.flush()

    def report(self, data, path):
        if data is None:
            say('REFUSED')
        elif data is False:
            say('NO ANSWER')
        else:
            with open(path, 'wb') as f:
                f.write(data)
            say('GOT', len(data), 'in', self.parts)

    def message_from(self, window, to, kind, *longs):
        longs = [window.id] + list(longs) + [0] * (4 - len(longs))
        to.send_event(event.ClientMessage(window=to, client_type=self.atom(kind),
                                          data=(32, longs)))


def main(argv):
    if len(argv) < 4:
        sys.exit(__doc__)
    what, peer = argv[0], Peer(argv[1])
    if what == 'offer':
        peer.offer(argv[3:])
        peer.win.set_selection_owner(peer.atom(argv[2]), X.CurrentTime)
        peer.d.sync()
        say('READY')
        while True:
            ev = peer.next_event(time.time() + 600, [sys.stdin])
            if ev is None:
                break
            if not peer.answer(ev) and ev.type == X.SelectionClear:
                say('LOST')
                break
    elif what == 'read':
        peer.report(peer.read(argv[2], argv[3], leaves='leaves' in argv[5:]), argv[4])
    elif what in ('drag', 'over'):
        peer.offer(argv[4:])
        end, window = time.time() + 10, peer.find(argv[2])
        while window is None and time.time() < end:
            time.sleep(0.1)
            window = peer.find(argv[2])
        if window is None:
            say('NO WINDOW')
            return 1
        x, y = argv[3].split(',')
        peer.drag(window, int(x), int(y), what == 'drag')
    elif what == 'target':
        peer.target(argv[2], argv[3], argv[4])
    else:
        sys.exit(__doc__)
    peer.d.close()
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
