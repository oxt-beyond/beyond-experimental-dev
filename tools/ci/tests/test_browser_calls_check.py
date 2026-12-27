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

"""The parts of tools/ci/browser_calls_check.py that need no engine: that its
proxy hears who is asked for and lets nobody through, what of that a browser
may ask for, and which windows are none of the programs'.

    python3 -m unittest discover -s tools/ci/tests -p 'test_browser_calls_check.py'
"""

import http.client
import os
import sys
import unittest

import yaml

HERE = os.path.dirname(os.path.abspath(__file__))
CI = os.path.dirname(HERE)
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, CI)
import browser_calls_check as check  # noqa: E402

DICTIONARY = 'CONNECT redirector.gvt1.com:443'


def read(*parts):
    with open(os.path.join(REPO, *parts), encoding='utf-8') as f:
        return f.read()


class TheProxy(unittest.TestCase):
    def setUp(self):
        self.proxy = check.Proxy()
        self.addCleanup(self.proxy.close)

    def ask(self, method, address, body=None):
        connection = http.client.HTTPConnection(self.proxy.address, timeout=30)
        self.addCleanup(connection.close)
        connection.request(method, address, body)
        return connection.getresponse()

    def test_it_hears_who_is_asked_for_and_lets_nobody_through(self):
        for method, address, body in (('CONNECT', 'update.example:443', None),
                                      ('GET', 'http://time.example/now?a=b', None),
                                      ('POST', 'http://update.example/json', b'{"a": 1}'),
                                      ('HEAD', 'http://page.example/', None)):
            answer = self.ask(method, address, body)
            self.assertEqual(answer.status, 403, method)
            self.assertEqual(answer.read(), b'')
        asked = self.proxy.so_far()
        self.assertEqual([x[1] for x in asked], ['CONNECT update.example:443', 'GET http://time.example/now?a=b',
                                                 'POST http://update.example/json', 'HEAD http://page.example/'])
        self.assertTrue(all(0 <= x[0] < 60 for x in asked), asked)

    def test_each_is_named_once_with_the_first_time(self):
        self.assertEqual(check.in_words([(0.2, 'GET http://a.example/x?q=1'), (1.4, 'CONNECT b.example:443'),
                                         (61.5, 'GET http://a.example/x?q=2')]),
                         'GET http://a.example/x after 0 s, CONNECT b.example:443 after 1 s')


class WhatMayBeAskedFor(unittest.TestCase):
    def verdicts(self, before, after, types):
        return [x.split(' ')[0] for x in check.calls_result('it', before, after, types)]

    def test_nothing(self):
        self.assertEqual(check.calls_result('it', [], [], False), ['PASS it: it asks for nothing by itself'])
        self.assertEqual(self.verdicts([(1, 'CONNECT www.google.com:443')], [], False), ['FAIL'])
        self.assertEqual(self.verdicts([], [(61, 'CONNECT update.googleapis.com:443')], False), ['FAIL'])

    def test_the_dictionary_once_someone_has_written(self):
        for asked in (DICTIONARY, 'GET http://redirector.gvt1.com/edgedl/chrome/dict/en-us-10-2.bdic'):
            self.assertEqual(self.verdicts([], [(12, asked)], True), ['PASS'], asked)
            # not before
            self.assertEqual(self.verdicts([(1, asked)], [(12, asked)], True), ['FAIL'], asked)
            # and where nobody wrote not at all
            self.assertEqual(self.verdicts([], [(12, asked)], False), ['FAIL'], asked)

    def test_the_same_server_for_something_else_is_no_dictionary(self):
        component = 'GET http://redirector.gvt1.com/edgedl/chromewebstore/a_component.crx'
        self.assertEqual(self.verdicts([], [(12, DICTIONARY), (61, component)], True), ['FAIL'])

    def test_someone_wrote_and_nobody_asked_for_the_dictionary(self):
        # (the spelling is not checked then)
        self.assertEqual(self.verdicts([], [], True), ['FAIL'])
        # both faults are said
        self.assertEqual(self.verdicts([(1, 'CONNECT www.google.com:443')], [], True), ['FAIL', 'FAIL'])


# What xwininfo -root -tree gave with 0.2.10, cut down: two windows of the
# programs, Chromium's own with its start page, and helpers
TREE = """
xwininfo: Window id: 0x21 (the root window) (has no name)

  Root window id: 0x21 (the root window) (has no name)
  Parent window id: 0x0 (none)
     7 children:
     0x800003 "www.google.com - Chromium": ("chromium-browser" "Chromium-browser")  880x620+10+10  +10+10
        1 child:
        0x800004 (has no name): ()  880x620+0+0  +10+10
     0x600001 "Chromium clipboard": ()  10x10+-100+-100  +-100+-100
     0x400012 "OXTCallsRevBrowser1": ("OXTCallsRevBrowser1" "Standalone")  420x300+430+0  +430+0
        1 child:
        0x400020 "Inside": ()  420x300+0+0  +430+0
     0x400001 "Standalone": ("standalone" "Standalone")  10x10+10+10  +10+10
     0x200012 "OXTCallsWidget": ("OXTCallsWidget" "Standalone")  420x300+0+0  +0+0
     0x200001 "A "quoted" name": ("standalone" "Standalone")  200x100+10+10  +10+10
     0x200002 (has no name): ()  900x640+0+0  +0+0
"""


class TheWindows(unittest.TestCase):
    def test_those_that_are_none_of_the_programs(self):
        self.assertEqual(check.foreign_windows(TREE, ['OXTCallsRevBrowser1', 'OXTCallsWidget']),
                         [('0x800003', 'www.google.com - Chromium'), ('0x200001', 'A "quoted" name')])

    def test_what_is_left_in_a_home_folder(self):
        import shutil
        import tempfile
        home = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, home)
        self.assertEqual(check.left_in_home(home), [])
        for folder in ('.config/cef_user_data', '.cache/chromium', '.config/fontconfig', '.local/share'):
            os.makedirs(os.path.join(home, *folder.split('/')))
        self.assertEqual(check.left_in_home(home), ['.config/cef_user_data', '.cache/chromium'])


class TheProgram(unittest.TestCase):
    def test_the_programs_run_side_by_side(self):
        programs = check.programs()
        self.assertEqual([x.browser for x in programs], ['widget', 'revbrowser', 'revbrowser'])
        # nobody writes into the second program's page: its proxy shows what
        # comes without
        self.assertEqual([x.types for x in programs], [True, True, False])
        self.assertEqual(len({x.name for x in programs}), 3)
        rects = [x.rect for x in programs]
        for i, a in enumerate(rects):
            for b in rects[i + 1:]:
                self.assertTrue(a[2] <= b[0] or b[2] <= a[0] or a[3] <= b[1] or b[3] <= a[1], (a, b))

    def test_they_run_longer_than_chromium_waits_for_its_components(self):
        self.assertGreater(check.SECONDS, 65)

    def test_the_script_and_the_check_use_the_same_names(self):
        import re
        script = read('tools', 'ci', 'browser-calls-check.livecodescript')
        source = read('tools', 'ci', 'browser_calls_check.py')
        names = set(re.findall(r'\$(OXT_CALLS_\w+)', script))
        self.assertEqual(names, set(re.findall(r'\b(OXT_CALLS_\w+)=', source)))


class TheWorkflows(unittest.TestCase):
    def command(self, workflow):
        text = yaml.safe_load(read('.github', 'workflows', workflow))
        steps = [s for job in text['jobs'].values() for s in job.get('steps', ())
                 if 'browser_calls_check.py' in s.get('run', '')]
        self.assertEqual(len(steps), 1, workflow)
        return steps[0]['run']

    def test_the_linux_and_the_windows_build_run_it(self):
        self.assertIn('--install "$OXT_ROOT"', self.command('build-linux.yml'))
        # (a Windows runner is thrown away afterwards; the check puts the
        # settings back all the same)
        self.assertIn('--set-proxy', self.command('build-windows.yml'))


if __name__ == '__main__':
    unittest.main()
