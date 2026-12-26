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

"""What the engine's thread and CEF's both use in the browser widget's CEF
browser has a lock.

On Windows CEF runs its own threads (libbrowser_cef.cpp,
MC_CEF_USE_MULTITHREADED_MESSAGELOOP). Up to 0.2.9-experimental.1 little
kept them apart from the engine's:

- A browser that a script closed was deleted while a page's callback still
  used it, and the engine ended with an access violation. Under Wine it did
  so in each of 6 runs that closed browsers whose pages called a handler of
  the stack, within 12 closings (checkClosedInCall in
  media-check.livecodescript), and once in a browser closed as its page
  finished loading.
- A script that sets the widget's userAgent or javascriptHandlers, or loads
  a page, changes what a page that loads reads. These were found by reading
  the source: no run is known that ended by one of them.

The page's answers have tests of their own (test_cef_page_answers.py).

    python3 -m unittest discover -s tools/ci/tests -p 'test_cef_shared_state.py'
"""

import os
import re
import unittest

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))

# What both threads use, and the lock that guards it
SHARED = {
    'm_load_url_origins': 'm_load_url_mutex',
    'm_user_agent': 'm_page_settings_mutex',
    'm_js_handler_list': 'm_page_settings_mutex',
}

# What can wait for the engine's thread: a page that is loaded takes the
# focus from the engine's window, and a dialog waits for the user
WAITS = ('LoadURL(', 'GoToURL(', 'MCCefPlatformGetAuthCredentials(', 'CloseBrowser(', 'MCBrowserRunloopWait(')


def code(text):
    """text without its comments, and with its strings emptied."""
    text = re.sub(r'/\*.*?\*/', '', text, flags=re.S)
    text = re.sub(r'"(?:[^"\\\n]|\\.)*"', '""', text)
    return re.sub(r'//[^\n]*', '', text)


def libbrowser(name):
    with open(os.path.join(REPO, 'libbrowser', 'src', name), encoding='utf-8') as f:
        return code(f.read())


def lock(source, position, mutex):
    """Where the lock held at position was taken: a lock_guard of it stands
    above, in the same block or in one around it. None if it is not held."""
    guard = re.compile(r'std::lock_guard<std::(?:recursive_)?mutex> t_lock\(%s\);' % mutex)
    closed = 0
    for i in range(position - 1, -1, -1):
        if source[i] == '}':
            closed += 1
        elif source[i] == '{':
            closed = max(closed - 1, 0)
        elif closed == 0 and guard.match(source, i):
            return i
    return None


def line(source, position):
    return source.split('\n')[source.count('\n', 0, position)].strip()


class Lock(unittest.TestCase):
    """lock() itself, or the checks below say nothing."""

    def held(self, text):
        return lock(text, text.index('m_x'), 'm_y') is not None

    def test_a_guard_holds_to_the_end_of_its_block(self):
        guard = 'std::lock_guard<std::mutex> t_lock(m_y);'
        self.assertTrue(self.held('void a() { ' + guard + ' m_x = 1; }'))
        self.assertTrue(self.held('void a() { ' + guard.replace('mutex', 'recursive_mutex') + ' m_x = 1; }'))
        self.assertTrue(self.held('void a() { ' + guard + ' if (b) { c(); m_x = 1; } }'))
        self.assertTrue(self.held('void a() { ' + guard + ' if (b) { c(); } m_x = 1; }'))
        self.assertFalse(self.held('void a() { { ' + guard + ' b(); } m_x = 1; }'))
        self.assertFalse(self.held('void a() { ' + guard + ' b(); } void c() { m_x = 1; }'))
        self.assertFalse(self.held('void a() { m_x = 1; ' + guard + ' }'))
        self.assertFalse(self.held('void a() { ' + guard.replace('m_y', 'm_z') + ' m_x = 1; }'))


class SharedState(unittest.TestCase):
    def setUp(self):
        self.source = libbrowser('libbrowser_cef.cpp')
        self.header = libbrowser('libbrowser_cef.h')
        # what is left are the uses
        declaration = 'std::map<CefString, PageOrigin> m_load_url_origins;'
        self.assertEqual(self.source.count(declaration), 1)
        self.source = self.source.replace(declaration, '')

    def test_each_use_holds_the_lock(self):
        # no other thread knows a browser that is being made
        maker = self.source.index('MCCefBrowserBase::MCCefBrowserBase()')
        made = self.source.index('\n}\n', maker)
        for name, mutex in SHARED.items():
            uses = [use.start() for use in re.finditer(r'\b%s\b' % name, self.source) if not maker < use.start() < made]
            self.assertGreaterEqual(len(uses), 2, name)
            for use in uses:
                self.assertIsNotNone(lock(self.source, use, mutex), '%s without %s: %s' % (name, mutex, line(self.source, use)))

    def test_nothing_else_of_the_library_uses_them(self):
        # (private to the class of libbrowser_cef.h: the platforms' sources
        # go through its methods)
        self.assertIn('std::mutex m_page_settings_mutex;', self.header)
        for source in ('libbrowser_cef_win.cpp', 'libbrowser_cef_lnx.cpp'):
            text = libbrowser(source)
            for name in SHARED:
                self.assertNotIn(name, text, source)

    def test_a_list_is_copied_from_one_that_was_kept(self):
        # what was read under the lock is held by a reference of its own, so
        # a script that sets another list cannot free the one that is copied
        self.assertIn('CefRefPtr<CefListValue> MCCefBrowserBase::GetJavaScriptHandlerList()', self.source)
        self.assertEqual(len(re.findall(r'GetJavaScriptHandlerList\(\)->Copy\(\)', self.source)), 2)


class ClosedBrowser(unittest.TestCase):
    def setUp(self):
        self.source = libbrowser('libbrowser_cef.cpp')
        start = self.source.index('class MCCefBrowserClient :')
        self.client = self.source[start:self.source.index('\n};\n', start)]
        # (never compiled)
        self.client, cut = re.subn(r'\n#if CEF_ON_DOWNLOAD_CALLBACK\n.*?\n#endif\n', '\n', self.client, flags=re.S)
        self.assertEqual(cut, 1)

    def test_a_callback_keeps_the_browser_as_long_as_it_uses_it(self):
        uses = [use.start() for use in re.finditer(r'\bm_owner->', self.client)]
        self.assertGreaterEqual(len(uses), 15)
        for use in uses:
            taken = lock(self.client, use, 'm_owner_mutex')
            self.assertIsNotNone(taken, line(self.client, use))
            # whether there still is one is looked at once the lock is held
            self.assertRegex(self.client[taken:use], r'nil [!=]= m_owner|m_owner [!=]= nil', line(self.client, use))

    def test_closing_waits_for_them(self):
        cleared = [use.start() for use in re.finditer(r'\bm_owner = nil;', self.client)]
        self.assertEqual(len(cleared), 1)
        self.assertIsNotNone(lock(self.client, cleared[0], 'm_owner_mutex'))
        self.assertEqual(self.client.rindex('void OnOwnerClosed(void)', 0, cleared[0]), self.client.index('void OnOwnerClosed(void)'))
        # and the browser gives up what they use after that
        start = self.source.index('void MCCefBrowserBase::Finalize()')
        ending = self.source[start:self.source.index('\n}\n', start)]
        told = ending.index('m_client->OnOwnerClosed();')
        for given_up in ('MCCStringFree(m_javascript_handlers);', 'm_browser = nil;', 'm_client = nil;'):
            self.assertLess(told, ending.index(given_up))
        start = self.source.index('void MCCefBrowserBase::Destroy()')
        ending = self.source[start:self.source.index('\n}\n', start)]
        self.assertLess(ending.index('Finalize();'), ending.index('MCBrowserRefCounted::Destroy();'))

    def test_nothing_that_waits_for_the_engine_holds_the_lock(self):
        # the engine's thread waits for the lock in OnOwnerClosed: neither
        # would go on
        for call in WAITS:
            uses = [use.start() for use in re.finditer(r'(?<![\w:])' + re.escape(call), self.client)]
            self.assertTrue(uses, call)
            for use in uses:
                self.assertIsNone(lock(self.client, use, 'm_owner_mutex'), line(self.client, use))


if __name__ == '__main__':
    unittest.main()
