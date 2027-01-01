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

"""The JavaScript that a script gives to a page in an Android app (mobileControlDo with
"execute", and a browser widget's), as the Java layer hands it on: in a text between
quotes, which the page evaluates, with a number that the page gives back with its answer.
Each tab was a return in it, so a text with a tab, and a comment after //, was an error.
Here the handlers that write it are taken from their files and run."""

import os
import re
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
JAVA = os.path.join(ROOT, 'engine', 'src', 'java', 'com', 'runrev', 'android')

# A language in which Java writes other digits than 0 to 9 (Arabic in Egypt), and one in
# which it does not
LANGUAGES = ('ar-EG', 'en-US')


def handler(path, start):
    """The handler of a file of the Java layer whose first line has start, with its braces"""
    with open(os.path.join(JAVA, *path), encoding='utf-8') as f:
        found = re.search(r'(?ms)^([ \t]*)[^\n]*%s[^\n]*\n\1\{.*?\n\1\}\n' % re.escape(start), f.read())
    if not found:
        raise AssertionError('no handler %s' % start)
    return found.group(0)


PROGRAM = '''
import java.security.SecureRandom;
import java.util.*;
public class PageScripts
{
    static String s_page;
    static class WebView { public void loadUrl(String p_url) { s_page = p_url; } }
    static class Control
    {
        Object m_control_view = new WebView();
%(control_escape)s
%(control_execute)s
    }
    static class Widget extends WebView
    {
%(widget_escape)s
%(widget_execute)s
    }
    static String tagged(String p_tag) { return String.valueOf(s_page.contains("'" + p_tag + "'")); }
    public static void main(String[] args) throws Exception
    {
        java.io.PrintStream t_out = new java.io.PrintStream(System.out, true, "UTF-8");
        for (String t_language : args)
        {
            Locale.setDefault(Locale.forLanguageTag(t_language));
            t_out.println(tagged(new Control().executeJavaScript("1")) + " " +
                          tagged(new Widget().executeJavaScript("1")) + " " + String.format("%%d", 24).equals("24"));
        }
        String t_script = "a\\tb\\bc\\fd\\ne\\rf'g\\"h\\\\i\\u65e5";
        t_out.println(Control.escapeJSString(t_script));
        t_out.println(Widget.escapeJSString(t_script));
        t_out.println(Control.escapeJSString("") + Widget.escapeJSString(""));
        StringBuilder t_long = new StringBuilder();
        for (int i = 0; i < 1000000; i++)
            t_long.append("a\\tb");
        t_out.println(Control.escapeJSString(t_long.toString()).length() + " " +
                      Widget.escapeJSString(t_long.toString()).length());
    }
}
'''


@unittest.skipUnless(shutil.which('javac') and shutil.which('java'), 'no JDK')
class PageScripts(unittest.TestCase):
    def test_a_script_reaches_the_page_as_it_is(self):
        control, widget = ('nativecontrol', 'BrowserControl.java'), ('libraries', 'LibBrowser.java')
        program = PROGRAM % {'control_escape': handler(control, 'String escapeJSString('),
                             'control_execute': handler(control, 'String executeJavaScript('),
                             'widget_escape': handler(widget, 'String escapeJSString('),
                             'widget_execute': handler(widget, 'String executeJavaScript(')}
        with tempfile.TemporaryDirectory() as d:
            with open(os.path.join(d, 'PageScripts.java'), 'w', encoding='utf-8') as f:
                f.write(program)
            done = subprocess.run(['javac', '-encoding', 'UTF-8', '-d', d, os.path.join(d, 'PageScripts.java')],
                                  stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            self.assertEqual(done.returncode, 0, done.stdout.decode('utf-8', 'replace'))
            # (each letter of a script copied all those before it: a long one
            # took minutes)
            done = subprocess.run(['java', '-Djava.locale.providers=CLDR', '-cp', d, 'PageScripts'] + list(LANGUAGES),
                                  stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60)
            self.assertEqual(done.returncode, 0, done.stderr.decode('utf-8', 'replace'))
        said = done.stdout.decode('utf-8').splitlines()
        # the number is the one that is given back (and this Java does write
        # other digits in Arabic)
        self.assertEqual(said[:2], ['true true false', 'true true true'])
        # a text of JavaScript's that is what the script gave
        self.assertEqual(said[2:5], ['''a\\tb\\bc\\fd\\ne\\rf\\'g\\"h\\\\i\u65e5'''] * 2 + [''])
        self.assertEqual(said[5:], ['4000000 4000000'])


if __name__ == '__main__':
    unittest.main()
