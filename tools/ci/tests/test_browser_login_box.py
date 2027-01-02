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

"""On Windows the browser widget asks for the name and the password that a
page needs, in a box, and nothing else waits for that box.

Up to 0.2.10 there was no box: CEF was not told to ask (CEF 156 leaves it to
Chrome's own prompt, which these browsers have no window for). The box behind
that could not have logged in either: a pointer to its state was cut to 32
bits, what was typed never got back to CEF, an empty password was no answer,
and it showed the password. With all that put right, but the box still opened
where CEF asks, on CEF's IO thread, no browser loaded anything while it was
open, a handler that asked one for its htmlText waited, and an engine that
quit meanwhile hung. So the box is a window of the engine's thread now, and
CEF's threads only post to it.

The behaviour is checked with the engine by the media check on Windows
(tools/ci/media_check.py, media-check.livecodescript: checkLogin). Here are
the parts of that check that need no Windows, and the sources are held to the
fix.

    python3 -m unittest discover -s tools/ci/tests -p 'test_browser_login_box.py'
"""

import ast
import base64
import os
import re
import shutil
import sys
import tempfile
import time
import unittest
import urllib.error
import urllib.request

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, CI)
import login_box  # noqa: E402
import media_check  # noqa: E402


def read(*parts):
    with open(os.path.join(REPO, *parts), encoding='utf-8') as f:
        return f.read()


def code(text):
    """text without its comments."""
    return re.sub(r'//[^\n]*', '', re.sub(r'/\*.*?\*/', '', text, flags=re.S))


class Pages(unittest.TestCase):
    """The pages of the media check that need a login."""

    @classmethod
    def setUpClass(cls):
        cls.folder = tempfile.mkdtemp()
        with open(os.path.join(cls.folder, 'index.html'), 'w') as f:
            f.write('open to all')
        cls.server, cls.port = media_check.serve(cls.folder)

    @classmethod
    def tearDownClass(cls):
        cls.server.shutdown()
        cls.server.server_close()
        shutil.rmtree(cls.folder)

    def get(self, path, login=None):
        request = urllib.request.Request('http://127.0.0.1:%d%s' % (self.port, path))
        if login:
            request.add_header('Authorization', 'Basic ' + base64.b64encode(login.encode()).decode())
        opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
        try:
            with opener.open(request, timeout=10) as answer:
                return answer.status, None, answer.read().decode()
        except urllib.error.HTTPError as answer:
            with answer:
                return answer.code, answer.headers['WWW-Authenticate'], answer.read().decode()

    def test_each_area_asks_for_a_login_of_its_own(self):
        self.assertEqual(self.get('/login/north/'),
                         (401, 'Basic realm="the area north"',
                          '<h1>no entry to north</h1><img src="/login/north/picture">'))
        self.assertEqual(self.get('/login/north/picture')[:2], (401, 'Basic realm="the area north"'))
        self.assertEqual(self.get('/login/south/', 'oxt:wrong')[:2], (401, 'Basic realm="the area south"'))
        self.assertEqual(self.get('/login/north/', 'oxt:sesame'), (200, None, '<h1>welcome to north</h1>'))

    def test_the_other_pages_ask_for_none(self):
        self.assertEqual(self.get('/index.html'), (200, None, 'open to all'))


class FakeBoxes:
    """A screen: each box closes when it is answered, and the next one opens."""

    def __init__(self, boxes):
        self.boxes, self.done = list(boxes), []

    def find(self):
        return self.boxes[0] if self.boxes else None

    def is_open(self, box):
        return box in self.boxes

    def says(self, box):
        return ['realm=' + box, 'password=hidden']

    def fill(self, box, name, word):
        self.done.append((box, name, word))

    def press(self, box, log_in):
        self.done.append((box, 'Log In' if log_in else 'Cancel'))
        if box != 'stuck':
            self.boxes.remove(box)


class Answering(unittest.TestCase):
    """What the script asks for in files, and what it finds there."""

    def setUp(self):
        self.folder = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.folder)
        self.path, self.number = os.path.join(self.folder, 'login'), 0

    def start(self, *boxes):
        self.screen = FakeBoxes(boxes)
        self.answers = login_box.Answers(self.path, self.screen, seconds=0.2, every=0.01)
        self.answers.start()
        self.addCleanup(self.answers.stop)

    def ask(self, text):
        """As the function loginBox of media-check.livecodescript does."""
        self.number += 1
        name = '%s.%d' % (self.path, self.number)
        with open(name, 'w') as f:
            f.write(text + '\n')
        end = time.monotonic() + 10
        while True:
            try:
                with open(name + '.done') as f:
                    return f.read()
            except OSError:
                # Not there yet, or there but closed to others for a moment
                # more, as Windows has a file that was just renamed
                if time.monotonic() > end:
                    raise
            time.sleep(0.01)

    def test_the_box_is_read_and_answered(self):
        self.start('first', 'second', 'third')
        self.assertEqual(self.ask('look'), 'box\nrealm=first\npassword=hidden')
        self.assertEqual(self.ask('login oxt wrong'), 'closed')
        self.assertEqual(self.ask('look'), 'box\nrealm=second\npassword=hidden')
        self.assertEqual(self.ask('login oxt sesame'), 'closed')
        self.assertEqual(self.ask('gone'), 'still open')
        self.assertEqual(self.ask('cancel'), 'closed')
        self.assertEqual(self.ask('gone'), 'gone')
        self.assertEqual(self.screen.done, [('first', 'oxt', 'wrong'), ('first', 'Log In'),
                                            ('second', 'oxt', 'sesame'), ('second', 'Log In'), ('third', 'Cancel')])

    def test_no_box_is_said_so(self):
        self.start()
        for text in ('look', 'login oxt sesame', 'cancel'):
            self.assertEqual(self.ask(text), 'no box')
        self.assertEqual(self.screen.done, [])

    def test_a_box_that_does_not_close_is_said_so(self):
        self.start('stuck')
        self.assertEqual(self.ask('cancel'), 'still open')


class Check(unittest.TestCase):
    """The check runs, on Windows."""

    def test_the_script_checks_the_box(self):
        script = read('tools', 'ci', 'media-check.livecodescript')
        self.assertIn('\n   if the platform is "Win32" and $OXT_MEDIA_LOGIN is not empty then checkLogin pUrl\n', script)
        self.assertEqual(set(re.findall(r'loginBox\("(\w+)', script)), {'look', 'login', 'cancel', 'gone'})
        self.assertIn('loginBox("login %s %s")' % (login_box.NAME, login_box.WORD), script)

    def test_media_check_answers_it(self):
        check = read('tools', 'ci', 'media_check.py')
        self.assertIn("        if p.family == 'windows' and 'widget' in what:\n            env['OXT_MEDIA_LOGIN'] = ", check)
        # and an engine that hangs as it quits with a box open fails it
        self.assertIn("            elif code is None:\n                problems.append(", check)

    def test_it_knows_the_controls_of_the_box(self):
        ids = dict(re.findall(r'#define\s+(IDC_\w+)\s+(-?\d+)', read('libbrowser', 'src', 'libbrowser_win.rc.h')))
        texts = dict(login_box.Boxes.TEXTS)
        for name, number in (('REASON', texts['reason']), ('REALM', texts['realm']), ('SECURE', texts['secure']),
                             ('USERNAME', login_box.Boxes.USERNAME), ('PASSWORD', login_box.Boxes.PASSWORD)):
            self.assertEqual(ids['IDC_AUTH_' + name], str(number), name)
        self.assertIn('CAPTION "%s"' % login_box.Boxes.TITLE, read('libbrowser', 'src', 'libbrowser_win.rc'))


class Sources(unittest.TestCase):
    def setUp(self):
        self.cef = code(read('libbrowser', 'src', 'libbrowser_cef.cpp'))
        self.windows = code(read('libbrowser', 'src', 'libbrowser_cef_win.cpp'))

    def body(self, source, head):
        """The body of the function that head begins."""
        self.assertEqual(source.count(head), 1, head)
        start = source.index(head)
        indent = re.search(r'[\t ]*$', source[:start]).group()
        return source[start:source.index('\n%s}\n' % indent, start)]

    def test_cef_is_told_to_ask_on_windows_alone(self):
        # Linux has no box: there CEF does as it did
        self.assertEqual(self.cef.count('disable-chrome-login-prompt'), 1)
        self.assertRegex(self.cef, r'#if defined\(WIN32\)\s+'
                                   r'p_command_line->AppendSwitch\("disable-chrome-login-prompt"\);\s+#endif')

    def test_cef_does_not_wait_for_the_answer(self):
        asked = self.body(self.cef, 'virtual bool GetAuthCredentials(')
        self.assertIn('return m_owner->PlatformRequestAuthCredentials(t_request);', asked)
        self.assertIn('t_request.callback = p_callback;', asked)
        self.assertIn('PlatformResetAuthRequests(p_page_left);', self.body(self.cef, 'void ResetAuthRequests('))
        self.assertRegex(self.body(self.cef, 'virtual bool OnBeforeBrowse('),
                         r'if \(p_frame->IsMain\(\) \|\| p_user_gesture\)\s+'
                         r'ResetAuthRequests\(p_frame->IsMain\(\)\);')
        # Both are called on CEF's threads, with the lock held that closing a
        # browser waits for: they post to the engine's thread, and that is all
        for method, message in (('bool OXTCefWin32Browser::PlatformRequestAuthCredentials(', 'AUTH_REQUEST'),
                                ('void OXTCefWin32Browser::PlatformResetAuthRequests(', 'RESET_AUTH_REQUESTS')):
            body = self.body(self.windows, method)
            self.assertIn('PostMessage(m_message_window, OXTCEFWIN32_MESSAGE_%s, ' % message, body)
            # (what is not one of those is the memory of the message, and who has it)
            self.assertEqual(set(re.findall(r'\b(\w+)\(', body))
                             - {'if', 'nothrow', 'OXTCefAuthRequest', 't_request', 'get', 'release'},
                             {'PostMessage', method[:-1].split(':')[-1]})

    def test_the_box_is_not_modal(self):
        # A modal one would run a loop of its own on top of the handler that
        # runs, and disable the stack
        self.assertNotIn('DialogBox', self.windows)
        self.assertEqual(self.windows.count('CreateDialogParamW('), 1)
        self.assertIn('CreateDialogParamW(', self.body(self.windows, 'void OXTCefWin32Browser::OpenAuthDialog()'))

    def test_what_is_typed_gets_to_cef(self):
        answer = self.body(self.windows, 'void OXTCefWin32Browser::AnswerAuthDialog(')
        self.assertIn('callback->Continue(t_user, t_password);', answer)
        self.assertIn('callback->Cancel();', answer)
        # (an empty password is a password)
        self.assertNotIn('empty()', answer.split('Continue(')[0])

    def test_what_was_cancelled_is_not_asked_for_again(self):
        # Only six pictures of a page are loaded at a time: with twenty of them
        # Cancel had to be pressed four times. Another page asks again.
        self.assertRegex(self.body(self.windows, 'void OXTCefWin32Browser::AnswerAuthDialog('),
                         r'if \(!p_login\)\s+m_auth_cancelled\.push_back\(t_answered\);')
        add = self.body(self.windows, 'void OXTCefWin32Browser::AddAuthRequest(')
        self.assertLess(add.index('OXTCefAuthRequestsMatch(t_cancelled, p_request)'), add.index('OpenAuthDialog();'))
        self.assertRegex(self.windows, r'case OXTCEFWIN32_MESSAGE_RESET_AUTH_REQUESTS:\s+'
                                       r't_browser->m_auth_cancelled\.clear\(\);\s+'
                                       r'if \(p_wparam\)\s+t_browser->CancelAuthRequests\(\);')

    def test_the_box_goes_with_its_browser(self):
        end = self.body(self.windows, 'OXTCefWin32Browser::~OXTCefWin32Browser(')
        self.assertLess(end.index('CancelAuthRequests();'), end.index('DestroyMessageWindow();'))

    def test_what_comes_too_late_for_its_browser_is_let_go(self):
        # Three messages bring memory with them. The window's procedure takes
        # it, and the browser that closes its window before they get there
        brings = set(re.findall(r'PostMessage\(m_message_window, (\w+), \(WPARAM\)t_\w+\.get\(\)', self.windows))
        self.assertEqual(len(brings), 3)
        close = self.body(self.windows, 'bool OXTCefWin32Browser::DestroyMessageWindow()')
        takes = r'case (\w+):[\s{]*[^;]*\bOXTCefWin32TakeEvent<'
        self.assertEqual(set(re.findall(takes, close)), brings)
        self.assertEqual(set(re.findall(takes, self.windows.replace(close, ''))), brings)
        # (Windows gives it those from the first to the last number that it says)
        number = dict(re.findall(r'#define (OXTCEFWIN32_MESSAGE_\w+) \(WM_USER \+ (\d+)\)', self.windows))
        first, last = re.search(r'PeekMessageW\(&t_message, m_message_window, (\w+), (\w+), PM_REMOVE', close).groups()
        self.assertEqual({name for name in number if int(number[first]) <= int(number[name]) <= int(number[last])}, brings)
        self.assertLess(close.index('PeekMessageW('), close.index('DestroyWindow(m_message_window)'))

    def test_each_message_has_a_number_of_its_own(self):
        numbers = re.findall(r'#define OXTCEFWIN32_MESSAGE_\w+ (\(WM_\w+ \+ \d+\))', self.windows)
        self.assertGreaterEqual(len(numbers), 6)
        self.assertEqual(len(numbers), len(set(numbers)))

    def test_the_dialog(self):
        dialog = read('libbrowser', 'src', 'libbrowser_win.rc')
        dialog = dialog[dialog.index('CAPTION "Authentication Required"'):]
        dialog = dialog[dialog.index('BEGIN'):dialog.index('\nEND')]
        self.assertRegex(dialog, r'EDITTEXT\s+IDC_AUTH_PASSWORD,[^\n]*\bES_PASSWORD\b')
        # The first control that takes the keyboard is the one to type in, and
        # Tab goes on in this order
        order = [dialog.index(name) for name in ('IDC_AUTH_USERNAME,', 'IDC_AUTH_PASSWORD,', 'IDOK,', 'IDCANCEL,')]
        self.assertEqual(order, sorted(order))
        # An & in the name of a server's area is an &
        self.assertRegex(dialog, r'IDC_AUTH_REALM,[^\n]*\bSS_NOPREFIX\b')

    def test_what_the_box_draws_with_is_linked(self):
        found = []

        def walk(node):
            if isinstance(node, dict):
                if node.get('target_name') == 'libbrowser-cef':
                    found.append(node)
                node = list(node.values())
            if isinstance(node, list):
                for value in node:
                    walk(value)
        walk(ast.literal_eval(read('libbrowser', 'libbrowser.gyp')))
        self.assertEqual(len(found), 1)
        for library in ('-luser32', '-lgdi32'):
            self.assertIn(library, found[0]['libraries'])


if __name__ == '__main__':
    unittest.main()
