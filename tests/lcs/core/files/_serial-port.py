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

"""A serial port for serial-port.livecodescript: the two ends of a pseudo terminal.

Writes the name of the end that the engine opens, and then does what each line
of its input says, with one line for an answer:

  settings      the speed, and how many stop bits
  say TEXT      TEXT and a line feed come out of the port
  heard         what the engine wrote to the port since the last time
"""

import os
import pty
import select
import sys
import termios

SPEEDS = {getattr(termios, name): name[1:] for name in dir(termios) if name[:1] == 'B' and name[1:].isdigit()}


def main():
    ours, theirs = pty.openpty()
    print(os.ttyname(theirs), flush=True)
    for line in sys.stdin:
        word, _, text = line.rstrip('\n').partition(' ')
        if word == 'settings':
            a = termios.tcgetattr(theirs)
            print(SPEEDS.get(a[4], a[4]), SPEEDS.get(a[5], a[5]), 2 if a[2] & termios.CSTOPB else 1, flush=True)
        elif word == 'say':
            os.write(ours, text.encode() + b'\n')
            print('said', flush=True)
        elif word == 'heard':
            heard = b''
            while select.select([ours], [], [], 0.2)[0]:
                heard += os.read(ours, 1024)
            print(heard.hex(), flush=True)


if __name__ == '__main__':
    main()
