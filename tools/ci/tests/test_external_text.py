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

"""The text that externals get in UTF-16, in the system's own characters
(string_from_utf16 of libexternal): revDB has every text from an ODBC database
by it. And the path of a file in UTF-8, for a database of SQLite or an XML file
(os_path_to_native_utf8). No build of the engine is needed.

  python3 -m unittest discover -s tools/ci/tests

It is compiled for the computer that runs this, Linux or a Mac, with the checker
for memory that is not its own.
"""

import os
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import test_thirdparty_libraries as libraries  # noqa: E402

ON_A_MAC = sys.platform == 'darwin'
CAN_BUILD = (sys.platform.startswith('linux') or ON_A_MAC) and libraries.cxx_compiler() is not None
WHY_NOT = 'compiles C++ with the host compiler: Linux and macOS only'

# Each line that comes in is a text in UTF-16 as numbers, each that goes out the same
# one in the system's characters. The memory for a text is as long as it is, and what
# malloc gives is not by chance empty. After a "path" the numbers are the system's
# characters, and what goes out is UTF-8, and then the path that comes back from it
PROGRAM = r'''
#include <revolution/support.h>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main()
{
	std::string line;
	while (std::getline(std::cin, line))
	{
		if (line.compare(0, 4, "path") == 0)
		{
			std::istringstream in(line.substr(4));
			std::string path;
			for (unsigned int unit; in >> unit;)
				path += (char) unit;
			char *made = os_path_to_native_utf8(path.c_str());
			char *native = os_path_to_native(path.c_str()), *back = os_path_from_native(native);
			for (const char *at = made; *at != 0; at++)
				printf("%02x", (unsigned char) *at);
			printf(" ");
			for (const char *at = back; *at != 0; at++)
				printf("%02x", (unsigned char) *at);
			printf("\n");
			free(made);
			free(native);
			free(back);
			continue;
		}
		std::istringstream in(line);
		std::vector<unsigned short> units;
		for (unsigned int unit; in >> unit;)
			units.push_back(unit);
		int length = -1, count = (int) units.size();
		unsigned short *text = (unsigned short *) malloc(count * 2);
		memcpy(text, units.data(), count * 2);
		char *made = string_from_utf16(text, count, &length);
		char *again = string_from_utf16(text, count);
		if (length < 0 || length > count * 3 || memcmp(made, again, count) != 0)
			return 1;
		for (int i = length; i < count; i++)
			if (made[i] != 0)
				return 2;
		for (int i = 0; i < length; i++)
			printf("%02x", (unsigned char) made[i]);
		printf("\n");
		free(made);
		free(again);
		free(text);
	}
	return 0;
}
'''


@unittest.skipUnless(CAN_BUILD, WHY_NOT)
class TextOfExternals(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.work = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.work.cleanup)
        source = os.path.join(cls.work.name, 'text.cpp')
        cls.program = os.path.join(cls.work.name, 'text')
        with open(source, 'w') as f:
            f.write(PROGRAM)
        folder = os.path.join(libraries.REPO, 'libexternal')
        subprocess.run([libraries.cxx_compiler(), '-std=c++17', '-O1', '-g', '-w', '-fsanitize=address',
                        '-I' + os.path.join(folder, 'include'), source,
                        os.path.join(folder, 'src', 'osxsupport.cpp' if ON_A_MAC else 'unxsupport.cpp')]
                       + (['-D_MACOSX', '-framework', 'CoreServices'] if ON_A_MAC else []) + ['-o', cls.program], check=True)

    def made_of(self, texts):
        """What each of these texts becomes."""
        return self.lines_of(' '.join(str(c) for c in units(text)) for text in texts)

    def lines_of(self, lines):
        ran = subprocess.run([self.program], input=''.join(line + '\n' for line in lines).encode(),
                             stdout=subprocess.PIPE, check=True, timeout=120)
        return [bytes.fromhex(line) for line in ran.stdout.decode().replace(' ', '\n').split('\n')[:-1]]

    def test_text_that_the_system_has(self):
        texts = ['', 'a', 'Gr\u00fc\u00dfe', 'x' * 5000, '\u00e9' * 999, 'a\0b', 'line\r\nline\t']
        self.assertEqual(self.made_of(texts), [t.encode('mac_roman' if ON_A_MAC else 'latin-1') for t in texts])

    @unittest.skipUnless(ON_A_MAC, 'the characters of a Mac')
    def test_what_a_mac_has_not(self):
        cases = {
            'a\u2603bc': b'a?bc',
            '\u2603': b'?',
            'ab\u4e16': b'ab?',
            'a\U0001f600b': b'a??b',
            # (an accent after its letter)
            'e\u0301x': b'\x8ex',
            'xo\u0308': b'x\x9a',
            # (one that is several there, and one that says only how its neighbours are written)
            '\u00bd cup': b'1\xda2 cup',
            '\u00bd' * 999: b'1\xda2' * 999,
            'a\u200db': b'ab',
            ('abc\u4e16' * 3000 + 'e\u0301') * 2: (b'abc?' * 3000 + b'\x8e') * 2,
        }
        for got, (text, made) in zip(self.made_of(cases), cases.items()):
            self.assertEqual(got, made, repr(text[:20]))

    def test_every_character(self):
        # one at a time, and with one more behind it
        every = [chr(c) for c in range(1, 0xd800)] + [chr(c) for c in range(0xe000, 0x10000)]
        alone = self.made_of(every)
        longer = {c: made for c, made in zip(every, alone) if len(made) > 1}
        if ON_A_MAC:
            self.assertEqual(longer, {'\u00bc': b'1\xda4', '\u00bd': b'1\xda2', '\u00be': b'3\xda4', '\u0132': b'IJ',
                                      '\u0133': b'ij', '\ufb00': b'ff', '\ufb03': b'ffi', '\ufb04': b'ffl',
                                      '\ufb06': b'st'})
        else:
            self.assertEqual({len(c) for c in alone}, {1})
        self.assertEqual(self.made_of([c + 'x' for c in every]), [c + b'x' for c in alone])

    def test_paths(self):
        every = bytes(range(1, 256))
        # (each character by itself, all in one, and long ones of a single character)
        paths = [bytes([c]) for c in every] + [every, b'', b'/tmp/a b.txt'] + [bytes([c]) * 700 for c in range(128, 256)]
        made = self.lines_of('path ' + ' '.join(str(c) for c in path) for path in paths)
        self.assertEqual(len(made), 2 * len(paths))
        for got, back, path in zip(made[::2], made[1::2], paths):
            text = path.decode('mac_roman' if ON_A_MAC else 'latin-1')
            self.assertEqual(got.decode('utf-8'), text)
            self.assertEqual(back, path, repr(text[:20]))


def units(text):
    """The numbers of a text in UTF-16."""
    data = text.encode('utf-16-le')
    return [data[i] | data[i + 1] << 8 for i in range(0, len(data), 2)]


if __name__ == '__main__':
    unittest.main()
