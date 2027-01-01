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

"""The JavaScript that a script gives a page on Android, in the browser widget
(LibBrowser.java) and in the older browser control (BrowserControl.java).

Java writes it into a line of its own, as a text in quotes that the page then
evaluates. A tab, a backspace and a form feed in it came to the page as the
end of a line, and a text in quotes that has one is an error.

    python3 -m unittest discover -s tools/ci/tests -p 'test_android_page_scripts.py'
"""

import ast
import os
import re
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
JAVA = os.path.join(ROOT, 'engine', 'src', 'java', 'com', 'runrev', 'android')
WIDGET = os.path.join(JAVA, 'libraries', 'LibBrowser.java')
CONTROL = os.path.join(JAVA, 'nativecontrol', 'BrowserControl.java')

# Reads scripts from one file and writes them into another as Java gives them
# to a page, with a character 0 between two
DRIVER = '''import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;

class PageScriptsDriver
{
%s

    public static void main(String[] args) throws Exception
    {
        StringBuilder t_written = new StringBuilder();
        for (String t_script : new String(Files.readAllBytes(Paths.get(args[0])), StandardCharsets.UTF_8).split("\\0"))
            t_written.append(escapeJSString(t_script)).append((char)0);
        Files.write(Paths.get(args[1]), t_written.toString().getBytes(StandardCharsets.UTF_8));
    }
}
'''

SCRIPTS = (
    'document.title',
    'if (a)\n\tb = "c";\nelse\n\tb = \'d\';',
    "'a\tb'.length",
    "'a\bb'.length",
    "'a\fb'.length",
    '"a\\tb\\\\c".split("\\\\")',
    'a\r\nb\rc\nd',
    '\t\b\f\n\r\'"\\',
    '// what is after the tab\tis in the comment too\nd()',
    "'\u00e4\u20ac\U0001f600\u2028'",
    '100 % 30 + "%41"',
)


def method(path):
    with open(path, encoding='utf-8') as f:
        found = re.findall(r'^    public static String escapeJSString\(String p_string\)\n.*?^    }$', f.read(),
                           re.M | re.S)
    assert len(found) == 1, path
    return found[0]


@unittest.skipUnless(shutil.which('javac') and shutil.which('java'), 'no JDK')
class AScriptForAPage(unittest.TestCase):
    def written(self, path, scripts):
        """What Java writes into the quotes for each of the scripts"""
        folder = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, folder)
        driver = os.path.join(folder, 'PageScriptsDriver.java')
        with open(driver, 'w', encoding='utf-8') as f:
            f.write(DRIVER % method(path))
        subprocess.run(['javac', '-encoding', 'UTF-8', '-d', folder, driver],
                       check=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        given, written = os.path.join(folder, 'given'), os.path.join(folder, 'written')
        with open(given, 'w', encoding='utf-8', newline='') as f:
            f.write('\0'.join(scripts))
        # (each letter of a script copied all those before it: a long one took
        # minutes)
        subprocess.run(['java', '-cp', folder, 'PageScriptsDriver', given, written], check=True, timeout=60)
        with open(written, encoding='utf-8', newline='') as f:
            found = f.read().split('\0')
        self.assertEqual(found.pop(), '')
        return found

    def check(self, path):
        scripts = list(SCRIPTS) + ['var data = "' + 'a\tb' * 1000000 + '";']
        written = self.written(path, scripts)
        self.assertEqual(len(written), len(scripts))
        for script, text in zip(scripts, written):
            # (these signs in quotes mean the same in Python as in JavaScript)
            self.assertEqual(ast.literal_eval("'" + text + "'"), script)
            # An address loses its tabs and the ends of its lines
            self.assertIsNone(re.search('[\0-\x1f]', text))

    def test_in_the_widget(self):
        self.check(WIDGET)

    def test_in_the_older_control(self):
        self.check(CONTROL)


if __name__ == '__main__':
    unittest.main()
