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

"""What a Wayland desktop does for programs, and the user at it, for snapshot_check.py.

  python3 tools/ci/desktop_stand_in.py FOLDER

A program that uses X11 can't see the screen of a Wayland session. It asks the desktop for
a picture (org.freedesktop.portal.Desktop on the session's bus), which asks the user, and
the answer comes when there is one. This has an answer for all that ask:

  allows FILE  gives a copy of this picture, as if the user had said yes
  refuses      as if they had said no
  fails        says yes, and names a file that is not there
  waits        says nothing, as when the user has not answered yet
  ends         has no answer any more, and is not there for those that ask later

It also moves the mouse as the user does, through the compositor (mutter), which only tells
a program where the mouse is while it is over a window of it:

  move X Y, press, release and wait MS

It does what its input says, a line for each, and "end" makes it say "DONE". What programs
do is a line of its output too: "ASKED WINDOW", and "CLOSED" when one takes its question
back. "left" tells of each picture in FOLDER that nobody has taken away: "LEFT FILE".
Needs GLib for Python (python3-gi).
"""

import os
import shutil
import sys
import threading
import time

from gi.repository import Gio, GLib

NAME = 'org.freedesktop.portal.Desktop'
PATH = '/org/freedesktop/portal/desktop'
MUTTER = 'org.gnome.Mutter.RemoteDesktop'
INTERFACES = """
<node>
  <interface name="org.freedesktop.portal.Screenshot">
    <method name="Screenshot">
      <arg type="s" name="parent_window" direction="in"/>
      <arg type="a{sv}" name="options" direction="in"/>
      <arg type="o" name="handle" direction="out"/>
    </method>
    <property name="version" type="u" access="read"/>
  </interface>
  <interface name="org.freedesktop.portal.Request">
    <method name="Close"/>
    <signal name="Response">
      <arg type="u" name="response"/>
      <arg type="a{sv}" name="results"/>
    </signal>
  </interface>
</node>
"""
# The answers of a request: the user has said yes, or it has ended in another way (what GNOME
# says when they have said no)
YES, OTHER = 0, 2


def say(*words):
    print(*words, flush=True)


class Desktop:
    """The portal, on this connection"""
    def __init__(self, connection, folder):
        self.connection = connection
        self.folder = folder
        self.answer = lambda: None
        self.asked = 0
        # (the session has no other mouse, and programs hear of this one as it is first moved:
        # that is to be over before they wait for what is done with it)
        self.mouse = self.compositor('/' + MUTTER.replace('.', '/'), MUTTER, 'CreateSession').unpack()[0]
        self.device('Start')
        self.device('NotifyPointerMotionRelative', GLib.Variant('(dd)', (-10000.0, -10000.0)))
        self.place = (0, 0)
        time.sleep(0.5)
        node = Gio.DBusNodeInfo.new_for_xml(INTERFACES)
        self.screenshot, self.request = (node.lookup_interface('org.freedesktop.portal.' + name)
                                         for name in ('Screenshot', 'Request'))
        connection.register_object(PATH, self.screenshot, self.called, lambda *_: GLib.Variant('u', 2), None)

    def bus(self, method, parameters):
        self.connection.call_sync('org.freedesktop.DBus', '/org/freedesktop/DBus', 'org.freedesktop.DBus', method,
                                  parameters, None, Gio.DBusCallFlags.NONE, 10000, None)

    def called(self, connection, sender, path, interface, method, parameters, invocation):
        window, _ = parameters.unpack()
        self.asked += 1
        say('ASKED', window)
        handle = '%s/request/%s/%d' % (PATH, sender[1:].replace('.', '_'), self.asked)
        connection.register_object(handle, self.request, self.closed, None, None)
        invocation.return_value(GLib.Variant('(o)', (handle,)))
        answer = self.answer()
        if answer is not None:
            # (only to the program that has asked, as the portal does it)
            connection.emit_signal(sender, handle, 'org.freedesktop.portal.Request', 'Response',
                                   GLib.Variant('(ua{sv})', answer))

    def closed(self, connection, sender, path, interface, method, parameters, invocation):
        say('CLOSED')
        invocation.return_value(None)

    def picture(self, name):
        path = os.path.join(self.folder, '%s %d.png' % (name, self.asked))
        return path, (YES, {'uri': GLib.Variant('s', Gio.File.new_for_path(path).get_uri())})

    def allowed(self, file):
        path, answer = self.picture('A picture')
        shutil.copyfile(file, path)
        return answer

    def compositor(self, path, interface, method, parameters=None):
        return self.connection.call_sync(MUTTER, path, interface, method, parameters, None, Gio.DBusCallFlags.NONE,
                                         10000, None)

    def device(self, method, parameters=None):
        """What the user does with the mouse"""
        self.compositor(self.mouse, MUTTER + '.Session', method, parameters)

    def move(self, x, y):
        by = (float(x - self.place[0]), float(y - self.place[1]))
        self.device('NotifyPointerMotionRelative', GLib.Variant('(dd)', by))
        self.place = (x, y)

    def do(self, line):
        word, _, rest = line.partition(' ')
        if word == 'end':
            say('DONE')
        elif word == 'left':
            for name in sorted(os.listdir(self.folder)):
                say('LEFT', name)
                os.unlink(os.path.join(self.folder, name))
        elif word == 'ends':
            self.bus('ReleaseName', GLib.Variant('(s)', (NAME,)))
        elif word in ('allows', 'refuses', 'fails', 'waits'):
            self.answer = {'allows': lambda: self.allowed(rest), 'refuses': lambda: (OTHER, {}),
                           'fails': lambda: self.picture('No picture')[1], 'waits': lambda: None}[word]
            self.bus('RequestName', GLib.Variant('(su)', (NAME, 0)))
        elif word == 'move':
            self.move(*(int(n) for n in rest.split(' ')))
        elif word in ('press', 'release'):
            self.device('NotifyPointerButton', GLib.Variant('(ib)', (0x110, word == 'press')))
        elif word == 'wait':
            time.sleep(int(rest) / 1000)
        else:
            sys.exit('What is "%s"?' % line)


def main(argv):
    if len(argv) != 1:
        sys.exit(__doc__)
    desktop = Desktop(Gio.bus_get_sync(Gio.BusType.SESSION, None), argv[0])
    loop = GLib.MainLoop()

    def read():
        for line in iter(sys.stdin.readline, ''):
            GLib.idle_add(lambda line=line: desktop.do(line.strip()))
        GLib.idle_add(loop.quit)
    threading.Thread(target=read, daemon=True).start()
    loop.run()
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
