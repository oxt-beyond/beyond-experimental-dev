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

"""What the Java layer of an Android app writes for the engine, a database, a page or a
server to read is the same in every language of the phone. On a phone in Arabic, Persian,
Bengali and some other languages, String.format("%d", ...) writes that language's digits,
and the engine could not read the rects of the screen, nor SQLite the numbers in what a
local notification asks of its database."""

import os
import re
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
JAVA = os.path.join(ROOT, 'engine', 'src', 'java', 'com', 'runrev')

# A string, a character or a comment of Java
STRING_OR_COMMENT = re.compile(r'("(?:[^"\\\n]|\\.)*"|\'(?:[^\'\\\n]|\\.)*\')|//[^\n]*|/\*.*?\*/', re.S)
# What String.format writes as the phone's language does: whole numbers, those with a
# fraction, and dates. (%x, %s and %b are the same in all of them)
CONVERSION = re.compile(r'%(?:\d+\$)?[-#+ 0,(<]*\d*(?:\.\d+)?[deEfgGtT]')

# Small letters of what people have written, on both sides of the comparison
PEOPLES_WORDS = {'Contact.java'}

DRIVER = '''import java.util.*;

class PhoneLanguageDriver
{
%s
    public static void main(String[] args)
    {
        for (String t_language : args)
        {
            Locale.setDefault(Locale.forLanguageTag(t_language));
            System.out.println(new PhoneLanguageDriver().rectToString(-1, 24, 1080, 2340) + " " +
                               String.format("%%d", 24).equals("24"));
        }
    }
}
'''
LANGUAGES = ('en-US', 'ar-EG', 'ar-SA', 'fa-IR', 'bn-BD', 'ne-NP', 'mr-IN', 'my-MM', 'tr-TR')


def sources():
    for folder, _, files in os.walk(JAVA):
        for name in sorted(files):
            if name.endswith('.java'):
                yield os.path.join(folder, name)


def without_comments(text):
    return STRING_OR_COMMENT.sub(lambda m: m.group(1) or ' ', text)


def phone_language_calls(text):
    """The places of Java source text that write or compare as the phone's language does"""
    found = []
    text = without_comments(text)
    for statement in re.split(r'[;{}]\s*\n', text):
        statement = ' '.join(statement.split())
        for call in re.finditer(r'String\s*\.\s*format\s*\(\s*(?!Locale\.|java\.util\.Locale\.)', statement):
            strings = ''.join(re.findall(r'"(?:[^"\\]|\\.)*"', statement[call.end():]))
            # (what goes to Android's log is for people)
            if CONVERSION.search(strings) and not re.search(r'\bLog\s*\.\s*[a-z]+\s*\(', statement[:call.start()]):
                found.append(statement)
        if re.search(r'\.\s*to(?:Lower|Upper)Case\s*\(\s*\)', statement):
            found.append(statement)
        if re.search(r'new\s+(?:SimpleDateFormat|DecimalFormat)\b', statement) and \
                not re.search(r'Locale\s*\.\s*(?:ROOT|US|ENGLISH)\b', statement):
            found.append(statement)
    return found


class TheSources(unittest.TestCase):
    def test_nothing_is_written_in_the_phones_language(self):
        seen = 0
        for path in sources():
            seen += 1
            if os.path.basename(path) in PEOPLES_WORDS:
                continue
            with open(path, encoding='utf-8') as f:
                self.assertEqual(phone_language_calls(f.read()), [], os.path.relpath(path, ROOT))
        self.assertGreater(seen, 60)

    def test_what_is_found(self):
        for found in ('x = String.format("%d,%d", left, top);\n',
                      'x = String.format("%s < %d AND NOT %s", a, b, c);\n',
                      'y(String.format("(%1$5.2f)", a));\n',
                      'x = a.toLowerCase();\n',
                      'x = a . toUpperCase( ) + b;\n',
                      'x = new SimpleDateFormat("yyyyMMdd", Locale.getDefault());\n',
                      'x = new DecimalFormat("0.0");\n'):
            self.assertEqual(len(phone_language_calls(found)), 1, found)
        for passed in ('x = String.format("%s = %s", a, b);\n',
                       'x = String.format(Locale.ROOT, "%d", b);\n',
                       'x = String.format("100%% of %s", b); // %d\n',
                       'Log.i(TAG, String.format("sizes %d", b));\n',
                       'for (int i = 0; i < n; i++) Log . d(TAG, String.format("%d", i));\n',
                       '// x = String.format("%d", b);\n',
                       'x = "http://%d" + String.format("%s", b);\n',
                       'x = a.toLowerCase(Locale.ROOT);\n',
                       'x = new SimpleDateFormat("yyyyMMdd", Locale.ROOT);\n'):
            self.assertEqual(phone_language_calls(passed), [], passed)


@unittest.skipUnless(shutil.which('javac') and shutil.which('java'), 'no JDK')
class InThoseLanguages(unittest.TestCase):
    def test_rects_of_the_screen(self):
        with open(os.path.join(JAVA, 'android', 'Engine.java'), encoding='utf-8') as f:
            method = re.search(r'^\tprivate String rectToString\(int .*?^\t}$', f.read(), re.M | re.S)
        self.assertIsNotNone(method)

        folder = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, folder)
        driver = os.path.join(folder, 'PhoneLanguageDriver.java')
        with open(driver, 'w', encoding='utf-8') as f:
            f.write(DRIVER % method.group(0))
        subprocess.run(['javac', '-encoding', 'UTF-8', '-d', folder, driver],
                       check=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        lines = subprocess.run(['java', '-Djava.locale.providers=CLDR', '-cp', folder, 'PhoneLanguageDriver'] +
                               list(LANGUAGES), stdout=subprocess.PIPE, universal_newlines=True,
                               check=True).stdout.splitlines()
        self.assertEqual([line.split()[0] for line in lines], ['-1,24,1080,2340'] * len(LANGUAGES))
        # (and this Java does write other digits in Arabic)
        self.assertEqual([line.split()[1] for line in lines][:2], ['true', 'false'])


if __name__ == '__main__':
    unittest.main()
