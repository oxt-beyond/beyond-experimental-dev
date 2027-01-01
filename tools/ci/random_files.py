#!/usr/bin/env python3
# Copyright (C) 2027 OXT-Beyond contributors.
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

"""Makes programs about files at random, for random_programs.py.

Each program begins with the same few files in a folder of its own. It opens
them in every way there is, reads and writes in them from any place, and makes,
renames and deletes files and folders, also those that are open just then.

A program is a list of statements for random-steps.livecodescript, which does
one after another and tells what each gave. At its end it tells what is in the
folder then."""

import random

import random_language

# The script that runs the programs, in this folder (and those of random_pictures.py)
RUNNER = 'random-steps.livecodescript'

# Every name that a program has for a file or folder is one of these (or what its variable holds,
# which is never a path that leads out), all within the program's own folder: nothing else of a
# computer is touched
FILES = ['"f1"', '"f2"', '"long"', '"\u00e9 \u20ac.txt"', '"in/f3"', '"new"', '"in/deep/new"', '"missing/new"',
         '"./f1"', '"in/../f2"', 'ownFolder() & "/f1"', '"f1/x"', '"in"', '"link"', '"F1"']
FOLDERS = ['"in"', '"in/deep"', '"made"', '"made/more"', '"missing/made"', 'ownFolder() & "/made"', '"f1"', '"made/"',
           '"\u65e5\u672c"']

# What a file that is open for a mode can be used for
READABLE = ('read', 'update')
WRITABLE = ('write', 'update', 'append')


class Maker(random_language.Tables):
    """What makes one program"""

    words = {
        'any file': FILES + ['tV'],
        # (The variable can be "..", and a link to that would lead out of the folder)
        'file to link to': FILES,
        'folder': FOLDERS,
        'mode': ['read', 'write', 'update', 'update', 'append'],
        'encoding': ['"utf-8"', '"utf-8"', '"utf-16"', '"utf-16le"', '"utf-16be"', '"utf-32"', '"native"', '"ascii"',
                     '"iso-8859-1"', '"CP1252"', '"macroman"', '"nothing"', 'tV'],
        'place': '1 2 3 5 8 10 11 22 256 257 4095 4096 4097 9999 10000 10136 1000000 -1 -2 -5 -256 -4096 -20000 '
                 '0 2.5 eof end "x" ""'.split(),
        'offset': '0 1 2 3 5 10 22 23 255 256 4096 10135 20000 -1 -3 -256 -5000 2.5 "x"'.split(),
        'count': '1 1 2 3 4 5 6 8 10 12 20 100 255 256 1000 4095 4096 4097 8192 9000 1000000 0 -1 -5 2.5 "2" '
                 '"x" "" not'.split(),
        'text unit': 'char chars character characters word words token tokens item items line line lines codepoint '
                     'codepoints codeunit codeunits byte bytes sentence paragraph trueWord'.split(),
        'number unit': 'int1 int1s int2 int2s int4 int4s int8 int8s uInt1 uInt1s uInt2 uInt2s uInt4 uInt4s uInt8 '
                       'uInt8s real4 real4s real8 real8s'.split(),
        'until': ['eof', 'end', 'empty', 'return', 'return', 'comma', 'space', '"two"', '"e"', '"\u00e9"',
                  'numToByte(10)', 'numToChar(13)', 'crlf', 'numToByte(0)', '"nothing of it"', '"w" & return',
                  'not empty'],
        'number': '0 1 -1 65 127 128 255 256 -128 -129 32767 32768 65535 65536 2147483647 2147483648 -2147483649 '
                  '4294967295 4294967296 1e10 -1e10 1e20 0.5 -0.5 1.5 3.14159 "12" "x" ""'.split(),
        'numbers': ['"1,2,3"', '"300,-5,70000"', '"1,x,3"', '"1.5,2.5"', '"4294967296,1"', '",,"', '"65,66,67,10"'],
        'text': ['"abc"', '""', '"x"', '"one" & return & "two" & return', '("a" & crlf & "b" & crlf)',
                 '"a" & numToChar(13) & "b"', 'return', 'return & return', '"\u00e9\u00e0"', '"\u20ac5"',
                 '"\u65e5\u672c\u8a9e"', '"a\U0001f600b"', 'numToByte(200)', 'numToByte(0)',
                 'binaryEncode("H*", "00ff0a0d1a80")', 'binaryEncode("H*", "efbbbf41")', '"1,2;3"',
                 'repeated("0123456789", 500)', 'repeated("\u00e9\u20ac", 2100)', 'repeated("line" & return, 1700)',
                 'repeated(numToByte(128), 4096)', 'tV'],
        'in time': ['', '', '', '', '', '', ' in 0 seconds', ' in 10 milliseconds',
                    ' in 1 second', ' in 100 milliseconds', ' in "x"'],
        'chunk': ['line 1', 'line 2', 'the last line', 'char 1 to 3', 'item 2', 'word 2', 'line 2 to 9', 'byte 2',
                  'the first word', 'line 20', 'char -1'],
        'kind': ['file', 'binfile', 'file', 'binfile', 'FILE', 'unfile'],
        'what': ['files', 'folders', 'long files', 'detailed folders'],
        'mask': ['0', '18', '63', '2', '"x"'],
    }
    expressions = {
        # Most of what happens is about a few files, so that one statement meets what another has done
        'file': (((40, '"f1"'), (20, '"f2"'), (15, '"long"'), (12, '"new"'), (30, '{any file}')),),
        'for': (((15, ''), (30, ' for {mode}'), (25, ' for binary {mode}'), (10, ' for text {mode}'),
                 (25, ' for {encoding} text {mode}'), (1, ' for {encoding} {mode}')),),
        'value': (((60, '{text}'), (10, '{number}'), (5, '{numbers}'), (5, '{text} & {text}')),),
        'unit': (((20, ''), (40, ' {text unit}'), (20, ' {number unit}')),),
        'at': (((55, ''), (45, ' at {place}')),),
        'step': ((
            (70, '{opening}'),
            (150, 'read from file {readable}{at} for {count}{unit}{in time}'),
            (60, 'read from file {readable}{at} until {until}{in time}'),
            (100, 'write {value} to file {writable}{at}'),
            (40, 'write {number} to file {writable}{at} as {number unit}'),
            (20, 'write {numbers} to file {writable}{at} as {number unit}'),
            (4, 'write {value} to file {writable}{at} as {text unit}'),
            (4, 'write {text} to file {writable}{at} as {number unit}'),
            (35, '{closing}'),
            (25, 'seek to {offset} in file {opened}'),
            (12, 'seek relative {offset} in file {opened}'),
            (30, 'put url ("{kind}:" & {file}) into tV'),
            (20, 'put {value} into url ("{kind}:" & {file})'),
            (6, 'put {value} after url ("{kind}:" & {file})'), (6, 'put {value} before url ("{kind}:" & {file})'),
            (8, 'put {value} into {chunk} of url ("{kind}:" & {file})'),
            (8, 'put {chunk} of url ("{kind}:" & {file}) into tV'),
            (1, 'delete {chunk} of url ("{kind}:" & {file})'), (6, 'delete url ("{kind}:" & {file})'),
            (2, 'add {number} to url ("{kind}:" & {file})'),
            (4, 'put the number of lines of url ("{kind}:" & {file}) into tV'),
            (12, 'delete file {file}'), (10, 'rename file {file} to {file}'), (4, 'rename {file} to {file}'),
            (6, 'create folder {folder}'), (5, 'delete folder {folder}'), (4, 'rename folder {folder} to {folder}'),
            (4, 'create alias {file} to file {file to link to}'), (2, 'create alias {file} to folder {folder}'),
            (4, 'put withoutHome(the aliasReference of {file}) into tV'),
            (10, 'put (there is a file {file}) into tV'), (5, 'put (there is a folder {file}) into tV'),
            (2, 'put (there is not a file {file}) into tV'),
            (5, 'put listed("{what}", {folder}) into tV'), (5, 'put listed("{what}", "") into tV'),
            (4, 'set the defaultFolder to {folder}'), (4, 'set the defaultFolder to ownFolder()'),
            (6, 'put openOnes() into tV'), (3, 'set the umask to {mask}'),
            (10, 'put {value} into tV'), (6, 'put it into tV'),
            (3, 'put the sysError into tV'), (2, 'put withoutHome(the longFilePath of {file}) into tV'),
        ),),
    }

    def __init__(self, chance):
        super().__init__(chance)
        # (name, mode) of the files that statements before this one have opened
        self.open = []

    def make(self, kind, depth):
        if kind == 'opening':
            name, how = super().make('file', 0), super().make('for', 0)
            self.open.append((name, how.split()[-1] if how else 'update'))
            return 'open file ' + name + how
        if kind == 'closing':
            name = self.make('opened', 0)
            self.open = [one for one in self.open if one[0] != name]
            return 'close file ' + name
        if kind in ('opened', 'readable', 'writable'):
            # Now and then one that is not open, or not for this
            modes = {'readable': READABLE, 'writable': WRITABLE}.get(kind, READABLE + WRITABLE)
            names = [name for name, mode in self.open if mode in modes]
            return self.chance.choice(names) if names and self.chance.random() < .9 else super().make('file', 0)
        return super().make(kind, depth)


def program(seed, number):
    """(how it is run, its lines): the same for the same seed and number, always"""
    maker = Maker(random.Random('%s/%s' % (seed, number)))
    lines = []
    # A file that is open is what most statements need
    for _ in range(maker.chance.choice([1, 1, 2, 3])):
        lines.append(maker.make('opening', 0))
    for _ in range(maker.chance.choice([3, 6, 12, 20])):
        lines.append(maker.make('step', 0))
    return 'files', lines


def text_of(how, lines):
    """What the engine is given"""
    return '\n'.join(lines)
