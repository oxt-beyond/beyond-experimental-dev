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

"""Beyond Remote (tools/remote, EXPERIMENTAL), the parts that need no
engine: the kit's layout, the try-out server's refusals, the licence of
the JavaScript client, and the rules the server library's source must
keep. The kit served by the engine is tools/ci/remote_check.py's.

  python3 -m unittest discover -s tools/ci/tests
"""

import base64
import glob
import hashlib
import http.client
import json
import http.server
import os
import re
import select
import shutil
import socket
import subprocess
import sys
import tempfile
import threading
import unittest
from xml.etree import ElementTree

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(REPO, 'tools', 'remote'))
sys.path.insert(0, os.path.join(REPO, 'tools', 'ci'))
sys.path.insert(0, os.path.join(REPO, 'tools', 'oxt'))
sys.path.insert(0, os.path.join(REPO, 'tools', 'web-ide'))
import remote_kit  # noqa: E402
import remote_check  # noqa: E402
import sample_theme  # noqa: E402

REMOTE = os.path.join(REPO, 'tools', 'remote')


def read(*parts):
    with open(os.path.join(REMOTE, *parts), encoding='utf-8') as f:
        return f.read()


def repo_read(*parts):
    with open(os.path.join(REPO, *parts), encoding='utf-8') as f:
        return f.read()


def code_lines(script):
    """The lines of an xTalk script without its comments (-- and /* */)."""
    script = re.sub(r'/\*.*?\*/', '', script, flags=re.S)
    out = []
    for line in script.splitlines():
        line = re.sub(r'\s--.*$|^--.*$', '', line).strip()
        if line:
            out.append(line)
    return out


class KitLayout(unittest.TestCase):
    def setUp(self):
        self.work = tempfile.mkdtemp(prefix='remote-kit-test-')
        self.addCleanup(shutil.rmtree, self.work, True)

    def test_scripts_are_laid_out_of_the_site(self):
        kit = remote_kit.make(os.path.join(self.work, 'kit'))
        site = sorted(os.listdir(os.path.join(kit, 'site')))
        self.assertEqual(site, ['.htaccess', 'beyond-remote.LICENSE.txt', 'beyond-remote.js', 'index.html', 'remote.lc'])
        private = sorted(os.listdir(os.path.join(kit, 'private')))
        self.assertEqual(private, ['beyond-remote-server.livecodescript', 'jsoncodec.livecodescript',
                                   'quote-app.livecodescript', 'state'])
        self.assertEqual(sorted(os.listdir(os.path.join(kit, 'webserver'))),
                         ['Dockerfile', 'apache-site.conf', 'caddy-site.conf', 'iis-web.config', 'nginx-site.conf'])
        if os.name != 'nt':
            # the counts and sessions are for the server's user alone
            self.assertEqual(os.stat(os.path.join(kit, 'private', 'state')).st_mode & 0o777, 0o700)
        for source, place in remote_kit.SAMPLE:
            if source.endswith('.livecodescript'):
                # never in the site; the server's in private/, and in
                # client/ only what a user is given
                self.assertTrue(place.startswith(('private/', 'client/', 'ide/')), place)
                if place.startswith('client/'):
                    self.assertFalse('server' in place or 'app' in place, place)

    def test_a_folder_with_files_is_not_written_over(self):
        out = os.path.join(self.work, 'kit')
        os.makedirs(out)
        with open(os.path.join(out, 'mine.txt'), 'w') as f:
            f.write('mine')
        with self.assertRaises(remote_kit.KitError):
            remote_kit.make(out)
        self.assertEqual(os.listdir(out), ['mine.txt'])

    def test_the_site_holds_nothing_of_the_application_script(self):
        kit = remote_kit.make(os.path.join(self.work, 'kit'))
        site = os.path.join(kit, 'site')
        for name in os.listdir(site):
            with open(os.path.join(site, name), encoding='utf-8') as f:
                text = f.read()
            for secret in remote_check.SECRETS:
                self.assertNotIn(secret, text, '%s in site/%s' % (secret, name))

    def test_the_stack_front_end_comes_with_its_libraries_and_no_secret(self):
        kit = remote_kit.make(os.path.join(self.work, 'kit'))
        client = os.path.join(kit, 'client')
        self.assertEqual(sorted(os.listdir(client)), ['beyond-remote-client.livecodescript', 'beyond-remote-player.livecodescript',
                                                      'jsoncodec.livecodescript', 'quote-desk.livecodescript'])
        for name in os.listdir(client):
            with open(os.path.join(client, name), encoding='utf-8') as f:
                text = f.read()
            for secret in remote_check.SECRETS:
                self.assertNotIn(secret, text, '%s in client/%s' % (secret, name))

    def test_the_stack_front_end_never_waits_for_the_server(self):
        desk = read('sample', 'quote', 'client', 'quote-desk.livecodescript')
        self.assertTrue(desk.startswith('script "QuoteDesk"\n'))
        self.assertIn('remoteCallAsync', desk)
        for waits in ('remoteCall(', 'remoteHello(', 'remoteCallWith('):
            self.assertNotIn(waits, desk)

    def test_the_secrets_the_checks_look_for_are_in_the_application_script(self):
        app = read('sample', 'quote', 'private', 'quote-app.livecodescript')
        for secret in remote_check.SECRETS:
            self.assertIn(secret, app)


class TryOutServer(unittest.TestCase):
    """The try-out server with no engine to run: what it hands out as a
    file, and what it never does."""

    def setUp(self):
        self.work = tempfile.mkdtemp(prefix='remote-kit-test-')
        self.addCleanup(shutil.rmtree, self.work, True)
        kit = remote_kit.make(os.path.join(self.work, 'kit'))
        site = os.path.join(kit, 'site')
        shutil.copyfile(os.path.join(kit, 'private', 'quote-app.livecodescript'), os.path.join(site, 'left.livecodescript'))
        with open(os.path.join(site, 'left.sqlite'), 'w') as f:
            f.write('data')
        os.makedirs(os.path.join(site, 'sub'))
        with open(os.path.join(site, 'sub', 'index.html'), 'w') as f:
            f.write('sub')
        self.httpd = remote_kit.server(kit, sys.executable, 0)
        threading.Thread(target=self.httpd.serve_forever, daemon=True).start()
        self.addCleanup(self.httpd.server_close)
        self.addCleanup(self.httpd.shutdown)

    def test_many_callers_at_once_may_wait_for_it(self):
        # http.server keeps five waiting and Windows refuses the sixth:
        # twenty requests at once lost four there (the stock check on
        # Windows x64, 2026-12-14)
        self.assertGreaterEqual(self.httpd.request_queue_size, 64)
        self.assertEqual(self.httpd.server_address[0], '127.0.0.1')
        got, lost = [], []

        def one():
            try:
                got.append(self.get('/index.html')[0])
            except Exception as e:
                lost.append(repr(e))
        threads = [threading.Thread(target=one) for _ in range(40)]
        for t in threads:
            t.start()
        for t in threads:
            t.join()
        self.assertEqual(lost, [])
        self.assertEqual(got, [200] * 40)

    def get(self, path, method='GET'):
        conn = http.client.HTTPConnection('127.0.0.1', self.httpd.server_address[1], timeout=30)
        try:
            conn.request(method, path)
            r = conn.getresponse()
            return r.status, r.read(), dict(r.getheaders())
        finally:
            conn.close()

    def test_an_engine_that_stops_says_how(self):
        # (the engine is Python here, and what it is sent is its program)
        conn = http.client.HTTPConnection('127.0.0.1', self.httpd.server_address[1], timeout=30)
        try:
            conn.request('POST', '/remote.lc', b'import sys\nsys.exit("engine exiting on signal 11")')
            r = conn.getresponse()
            self.assertEqual((r.status, r.read()), (502, b'The engine stopped, with exit status 1: engine exiting on signal 11\n'))
        finally:
            conn.close()

    def test_pages_and_the_client_are_served(self):
        status, body, headers = self.get('/')
        self.assertEqual(status, 200)
        self.assertIn(b'beyond-remote.js', body)
        self.assertEqual(self.get('/beyond-remote.js')[0], 200)
        self.assertEqual(self.get('/sub/')[1], b'sub')
        self.assertEqual(self.get('/index.html?x=1')[0], 200)

    def test_a_script_is_never_a_download(self):
        status, body, _ = self.get('/left.livecodescript')
        self.assertEqual(status, 403)
        self.assertNotIn(b'kMargin', body)
        self.assertEqual(self.get('/left.sqlite')[0], 403)

    def test_nothing_outside_the_site(self):
        for path in ('/../private/quote-app.livecodescript', '/..%2fprivate/quote-app.livecodescript',
                     '/%2e%2e/private/quote-app.livecodescript', '/private/quote-app.livecodescript',
                     '/..\\private\\quote-app.livecodescript', '/.htaccess', '/sub/../../private/quote-app.livecodescript'):
            status, body, _ = self.get(path)
            self.assertIn(status, (400, 404), path)
            self.assertNotIn(b'kMargin', body, path)

    def test_only_get_for_files(self):
        self.assertEqual(self.get('/index.html', 'POST')[0], 405)

    def test_a_body_that_never_came_whole_runs_no_page(self):
        # (the "engine" here is Python, which runs what it reads, the
        # body: a page that ran leaves the file. A client that stops an
        # upload goes before its body has come; what came is no request)
        import socket
        marker = os.path.join(self.work, 'ran')
        code = ('open(%r, "w").write("ran")\n' % marker).encode('utf-8')
        head = b'POST /remote.lc HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Type: application/json\r\nContent-Length: %d\r\n\r\n'
        s = socket.create_connection(('127.0.0.1', self.httpd.server_address[1]), timeout=30)
        try:
            s.sendall(head % (len(code) + 50) + code)
            s.shutdown(socket.SHUT_WR)
            answer = b''
            while True:
                part = s.recv(4096)
                if not part:
                    break
                answer += part
        finally:
            s.close()
        self.assertEqual(answer, b'')
        self.assertFalse(os.path.exists(marker))
        # whole, it runs
        conn = http.client.HTTPConnection('127.0.0.1', self.httpd.server_address[1], timeout=30)
        try:
            conn.request('POST', '/remote.lc', body=code, headers={'Content-Type': 'application/json'})
            conn.getresponse().read()
        finally:
            conn.close()
        self.assertTrue(os.path.exists(marker))

    def test_it_listens_on_the_loopback_only(self):
        self.assertEqual(self.httpd.server_address[0], '127.0.0.1')


class ParseCgi(unittest.TestCase):
    def test_status_headers_and_body(self):
        status, headers, body = remote_kit.parse_cgi(
            b'Set-Cookie: a=1\r\nStatus: 404 Not Found\r\nContent-Type: application/json\r\n\r\n{"a":\n\n1}')
        self.assertEqual(status, 404)
        self.assertEqual(headers, [('Set-Cookie', 'a=1'), ('Content-Type', 'application/json')])
        self.assertEqual(body, b'{"a":\n\n1}')

    def test_no_status_is_200_and_a_bad_one_500(self):
        self.assertEqual(remote_kit.parse_cgi(b'Content-Type: text/html\n\nhi')[0], 200)
        self.assertEqual(remote_kit.parse_cgi(b'Status: what\n\nhi')[0], 500)


class PythonClient(unittest.TestCase):
    """beyond_remote.py goes into programs under any licence, so it is
    MIT, holds nothing of the GPL sources, and needs nothing but the
    Python it runs in."""

    def setUp(self):
        self.text = read('python-client', 'beyond_remote.py')

    def test_it_is_mit(self):
        self.assertIn('SPDX-License-Identifier: MIT', self.text)
        self.assertNotIn('General Public License', self.text)
        self.assertNotIn('LiveCode', self.text)
        licence = read('python-client', 'LICENSE')
        self.assertEqual(licence, read('client', 'LICENSE'))

    def test_python_38_and_its_standard_library_alone(self):
        import ast
        tree = ast.parse(self.text, feature_version=(3, 8))
        names = set()
        for node in ast.walk(tree):
            if isinstance(node, ast.Import):
                names.update(a.name.split('.')[0] for a in node.names)
            elif isinstance(node, ast.ImportFrom):
                names.add(node.module.split('.')[0])
        self.assertEqual(names, {'base64', 'http', 'io', 'json', 're', 'secrets', 'socket', 'ssl', 'time', 'urllib'})
        for word in ('eval(', 'exec(', 'pickle', 'subprocess', 'os.system', 'verify_mode', 'CERT_NONE', '_create_unverified'):
            self.assertNotIn(word, self.text, word)

    def test_token_mode_sends_no_cookie_and_follows_no_redirect(self):
        # as beyond-remote.js: only what the server makes is a token, from
        # the program and from an answer, and it is forgotten only when it
        # is the one that was refused
        self.assertIn("SIGN_IN_TOKEN = re.compile(r'^[0-9a-f]{64}\\Z')", self.text)
        self.assertIn("PROGRAM_KEY = re.compile(r'^brk_k[0-9a-f]{63}\\Z')", self.text)
        self.assertIn("if self._key is None and isinstance(answer.get('token'), str) and SIGN_IN_TOKEN.match(answer['token']):",
                      self.text)
        self.assertIn("and error.get('code') == 'sign_in' and status == 401):", self.text)
        self.assertIn("sent and self._sign_in == sent", self.text)
        self.assertIn("class _NoRedirect(urllib.request.HTTPRedirectHandler):", self.text)
        self.assertIn("handlers = [_NoRedirect(), ", self.text)
        cookie = self.text[self.text.index("        if mode == 'cookie':\n            self.cookies"):]
        self.assertIn('_Cookies(self.cookies)', cookie[:300])

    def test_the_kit_carries_it_and_the_check_runs_it(self):
        packed = dict((place, source) for source, place in remote_kit.PACK_EXTRAS)
        for name in sorted(os.listdir(os.path.join(REPO, 'tools', 'remote', 'python-client'))):
            if name != '__pycache__':
                self.assertEqual(packed.get('python-client/' + name), 'tools/remote/python-client/' + name)
        check = repo_read('tools', 'ci', 'remote_check.py')
        self.assertIn("run_client(results, 'python', [sys.executable, '-I', os.path.join(HERE, 'remote-check', 'client-test.py'), url,",
                      check)
        self.assertIn("os.path.join(args.repo, 'tools', 'remote', 'python-client', 'beyond_remote.py')],", check)
        test = repo_read('tools', 'ci', 'remote-check', 'client-test.py')
        for leg in ('calls()', 'token_mode()', 'program_keys()', 'repeat_calls()', 'links()', 'uploads()'):
            self.assertIn('        ' + leg + '\n', test)


class JavaScriptClient(unittest.TestCase):
    """beyond-remote.js goes into web pages under any licence, so it is
    MIT and holds nothing of the GPL sources."""

    def test_it_is_mit(self):
        js = read('client', 'beyond-remote.js')
        self.assertIn('SPDX-License-Identifier: MIT', js)
        self.assertNotIn('General Public License', js)
        self.assertNotIn('LiveCode', js)
        licence = read('client', 'LICENSE')
        self.assertTrue(licence.startswith('MIT License'))
        self.assertNotIn('General Public License', licence)

    def test_it_asks_for_nothing_but_fetch(self):
        js = read('client', 'beyond-remote.js')
        for word in ('require(', 'import ', 'eval(', 'Function(', 'document.', 'localStorage', 'innerHTML'):
            self.assertNotIn(word, js, word)

    def test_the_token_is_not_kept_past_the_page(self):
        js = read('client', 'beyond-remote.js')
        self.assertNotIn('sessionStorage', js)
        self.assertNotIn('document.cookie', js)

    def test_token_mode_sends_no_cookie_and_follows_no_redirect(self):
        js = read('client', 'beyond-remote.js')
        # a mode is one of two, and cookie is what holds until one is said
        self.assertIn("var mode = options.mode === undefined ? 'cookie' : options.mode;", js)
        self.assertIn("if (mode !== 'cookie' && mode !== 'token') throw new TypeError(", js)
        self.assertIn("credentials: mode === 'token' ? 'omit' : credentials", js)
        self.assertIn("if (mode === 'token') init.redirect = 'manual';", js)
        self.assertIn("throw RemoteError('redirect', ", js)
        # the token goes out as a header's value: only what the server
        # makes is taken for one, from the application and from an answer
        self.assertIn('var SIGN_IN_TOKEN = /^[0-9a-f]{64}$/;', js)
        server = read('server', 'beyond-remote-server.livecodescript')
        self.assertIn('if not matchText(pToken, "^[0-9a-f]{64}\\z") then exit brReadSignInToken', server)
        self.assertIn("if (typeof answer.token === 'string' && SIGN_IN_TOKEN.test(answer.token)) keepSignIn(answer.token);", js)
        self.assertIn('keepSignIn(plainToken(value));', js)
        self.assertIn("if (mode === 'token') signIn = plainToken(options.token);", js)
        # forgotten only when it is the token that was refused, as a sign-in is
        self.assertIn("if (mode === 'token' && sent && signIn === sent && error.code === 'sign_in' && status === 401) keepSignIn(null);", js)
        # the two tokens never meet: a session's goes with a cookie, a sign-in's without
        send = js[js.index('    function post(request, job) {'):js.index('    function hello() {')]
        self.assertEqual(send.count("headers['X-Beyond-Token']"), 1)
        self.assertEqual(send.count("headers['X-Beyond-CSRF']"), 1)
        self.assertLess(send.index("if (mode === 'token') {"), send.index("headers['X-Beyond-Token']"))
        self.assertLess(send.index('} else if (token) {'), send.index("headers['X-Beyond-CSRF']"))

    def test_the_module_is_the_script_and_nothing_else(self):
        js = read('client', 'beyond-remote.js')
        module = read('client', 'beyond-remote.mjs')
        self.assertEqual(module, remote_kit.web_module(js), 'run "python3 tools/remote/remote_kit.py module"')
        self.assertTrue(remote_kit.write_web_module(REPO, check_only=True))
        self.assertIn(js, module)
        rest = module.replace(js, '')
        self.assertIn('const module = { exports: {} };\n', rest)
        names = re.findall(r'^export const (\w+) = api\.(\w+);$', rest, re.M)
        self.assertEqual([a for a, b in names], ['connect', 'RemoteError', 'protocol', 'newKey', 'fileParam', 'fileBytes', 'fileBlob'])
        self.assertTrue(all(a == b for a, b in names))
        self.assertTrue(rest.endswith('export default api;\n'))
        self.assertIn('SPDX-License-Identifier: MIT', rest)
        # a script that ends otherwise makes no module, and says so
        for broken in (js.replace('module.exports = api;', 'module.exports = other;'), js.replace('  var api = {', '  var api2 = {'),
                       js + '\nexport const more = 1;\n'):
            with self.assertRaises(remote_kit.KitError):
                remote_kit.web_module(broken)
        # made again in a checkout that has an old one
        work = tempfile.mkdtemp(prefix='oxt-remote-module-')
        self.addCleanup(shutil.rmtree, work, True)
        os.makedirs(os.path.join(work, 'tools', 'remote', 'client'))
        with open(os.path.join(work, 'tools', 'remote', 'client', 'beyond-remote.js'), 'w', encoding='utf-8', newline='\r\n') as f:
            f.write(js)
        self.assertFalse(remote_kit.write_web_module(work, check_only=True))
        self.assertFalse(os.path.exists(os.path.join(work, 'tools', 'remote', 'client', 'beyond-remote.mjs')))
        self.assertEqual(remote_kit.main(['module', '--check', '--repo', work]), 1)
        self.assertEqual(remote_kit.main(['module', '--repo', work]), 0)
        with open(os.path.join(work, 'tools', 'remote', 'client', 'beyond-remote.mjs'), encoding='utf-8') as f:
            self.assertEqual(f.read(), module)
        self.assertEqual(remote_kit.main(['module', '--check', '--repo', work]), 0)

    def test_the_types_name_what_the_script_has(self):
        js = read('client', 'beyond-remote.js')
        types = read('client', 'beyond-remote.d.ts')
        api = re.search(r'\n  var api = \{([^{}]*)\};', js).group(1)
        for name in [pair.split(':')[0].strip() for pair in api.split(',')]:
            self.assertRegex(types, r'(?m)^export (function|const) %s\b' % name, name)
        connection = types[types.index('export interface Connection {'):]
        connection = connection[:connection.index('\n}\n')]
        made = js[js.index('    return {\n      /* call(name, p1, p2...)'):js.index('  /*\n   * Files travel inside a call')]
        members = re.findall(r'(?m)^      (\w+):', made)
        self.assertEqual(members, ['call', 'callWith', 'callOnce', 'batch', 'upload', 'hello', 'linkUrl', 'mode', 'token', 'setToken'])
        for name in members:
            self.assertRegex(connection, r'(?m)^  (readonly )?%s\b' % name, name)
        options = types[types.index('export interface ConnectOptions {'):]
        options = options[:options.index('\n}\n')]
        for name in sorted(set(re.findall(r'\boptions\.(\w+)', js))):
            self.assertRegex(options, r'(?m)^  %s\?:' % name, name)
        self.assertEqual(sorted(re.findall(r'(?m)^  (\w+)\?:', options)), sorted(set(re.findall(r'\boptions\.(\w+)', js))))
        # and the options of an upload
        upload = types[types.index('export interface UploadOptions {'):]
        upload = upload[:upload.index('\n}\n')]
        made = js[js.index('    function upload(name, params, how) {'):js.index('    // Several calls in one request.')]
        self.assertEqual(sorted(re.findall(r'(?m)^  (\w+)\?:', upload)), sorted(set(re.findall(r'\bhow\.(\w+)', made))))
        self.assertIn('export as namespace BeyondRemote;', types)
        self.assertIn('SPDX-License-Identifier: MIT', types)
        self.assertNotIn('export default', types)       # (require() gives no default)
        module_types = read('client', 'beyond-remote.d.mts')
        for line in ("export * from './beyond-remote.js';", "import * as api from './beyond-remote.js';", 'export default api;'):
            self.assertIn(line + '\n', module_types)
        self.assertIn('SPDX-License-Identifier: MIT', module_types)

    def test_the_folder_is_a_package_a_bundler_can_read(self):
        import json
        package = json.loads(read('client', 'package.json'))
        self.assertEqual((package['name'], package['license'], package['private']), ('beyond-remote', 'MIT', True))
        entry = package['exports']['.']
        self.assertEqual(entry, {'import': {'types': './beyond-remote.d.mts', 'default': './beyond-remote.mjs'},
                                 'require': {'types': './beyond-remote.d.ts', 'default': './beyond-remote.js'}})
        self.assertEqual((package['main'], package['module'], package['types']),
                         ('./beyond-remote.js', './beyond-remote.mjs', './beyond-remote.d.ts'))
        self.assertNotIn('type', package)                # (.js is the script, .mjs the module)
        self.assertNotIn('dependencies', package)
        self.assertNotIn('scripts', package)             # (nothing runs when it is installed)
        for name in package['files']:
            self.assertTrue(os.path.isfile(os.path.join(REPO, 'tools', 'remote', 'client', name)), name)
        self.assertEqual(sorted(package['files']), sorted(n for n in os.listdir(os.path.join(REPO, 'tools', 'remote', 'client'))
                                                          if n != 'package.json'))
        # and the kit's zip has the folder whole
        packed = dict((place, source) for source, place in remote_kit.PACK_EXTRAS)
        for name in package['files'] + ['package.json']:
            self.assertEqual(packed.get('web-client/' + name), 'tools/remote/client/' + name)
        self.assertEqual(remote_kit.STATIC_TYPES['.mjs'], remote_kit.STATIC_TYPES['.js'])

    def test_the_check_runs_the_module_the_types_and_a_page_of_another_site(self):
        check = repo_read('tools', 'ci', 'remote_check.py')
        for words in ("'client-module-test.mjs'", 'check_types(results, args.repo, log)', "tsc = shutil.which('tsc')",
                      "browser_extras(page.kit, page.port, args.repo)", 'remoteSetOption "allowedOrigins", "http://localhost:%d"'):
            self.assertIn(words, check)
        for name in ('module.mts', 'script.ts', 'common.cts'):
            text = repo_read('tools', 'ci', 'remote-check', 'types', name)
            self.assertIn('// @ts-expect-error', text, name)
            self.assertIn('beyond-remote', text, name)
        browser = repo_read('tools', 'ci', 'remote-check', 'browser-test.js')
        for words in ("mode: 'token'", "await import('./beyond-remote.mjs')", "site + '/cross.lc'", 'const apart = await browser.newContext();'):
            self.assertIn(words, browser)
        node = repo_read('tools', 'ci', 'remote-check', 'client-test.js')
        for words in ('a late refusal of the old token leaves the new one', 'nothing went on to where the redirects led',
                      'in cookie mode a redirect is followed as before'):
            self.assertIn(words, node)

    def test_the_readmes_say_when_a_token_and_when_a_cookie(self):
        for text in (read('client', 'README.md'), read('README.md'),
                     repo_read('ide', 'Documentation', 'guides', 'Private Back Ends.md')):
            flat = ' '.join(text.split())
            for words in ("mode: 'token'", 'onToken', 'beyond-remote.mjs', 'allowedOrigins'):
                self.assertIn(words, flat, words)
            self.assertIn('Whatever script can read it is signed in', flat)


# The one line of the server library that runs a command: the mailer.
MAILER_LINE = 'put shell("(" & tCommand && "<" && brShellQuote(tFile) & ") 2>&1; echo beyondremotemail=$?") into tSaid'
# The one line of the server library that loads compiled code: an
# extension from the deployment's own folder, by a name that was checked
# (class Tools).
EXTENSION_LINE = 'load extension from file tFile with resource path tFolder'


class ServerLibrarySource(unittest.TestCase):
    """What the server library's source must keep, whatever is added."""

    def setUp(self):
        self.lines = code_lines(read('server', 'beyond-remote-server.livecodescript'))

    def test_the_mailer_is_the_only_command_and_takes_nothing_of_a_request(self):
        text = read('server', 'beyond-remote-server.livecodescript')
        self.assertEqual(self.lines.count(MAILER_LINE), 1)
        self.assertEqual(text.lower().count('shell('), 1)
        body = text.split('command remoteMail pTo, pSubject, pBody')[1].split('end remoteMail')[0]
        # the command is the option's and the file's name is the library's:
        # no parameter of remoteMail is part of either
        self.assertIn('put brOption("mailCommand", "/usr/sbin/sendmail -t -i") into tCommand', body)
        self.assertIn('put tFolder & "/letter-" & tHex into tFile', body)
        self.assertIn('get binaryDecode("H*", randomBytes(16), tHex)', body)
        for line in body.split('\n'):
            if 'into tCommand' in line or 'into tFile' in line or 'tHex' in line and 'randomBytes' in line:
                for name in ('pTo', 'pSubject', 'pBody'):
                    self.assertNotIn(name, line)
        # and the letter's headers take an address and a subject only
        # after both were refused a line break
        self.assertLess(body.index('if not brIsAddress(pTo) then return "bad_address"'), body.index('put "To:" && pTo'))
        self.assertLess(body.index('matchText(pSubject, "[\\x00-\\x1F\\x7F]")'), body.index('put "Subject:"'))
        self.assertIn("replace \"'\" with \"'\\''\" in pText", text)

    def test_no_handler_is_written_twice(self):
        # the engine compiles a script with two handlers of one name and
        # kind and runs the first of them, saying nothing: a second
        # brLinkKey once took the place of the links' own in all but name
        for path in glob.glob(os.path.join(REMOTE, '**', '*.livecodescript'), recursive=True):
            with open(path, encoding='utf-8') as f:
                seen = {}
                for number, line in enumerate(f, 1):
                    m = re.match(r'\s*(?:private\s+)?(function|command|on|getProp|setProp|before|after)\s+([A-Za-z0-9_.]+)',
                                 line, re.I)
                    if m:
                        key = (m.group(1).lower(), m.group(2).lower())
                        if key in seen:
                            self.fail('%s: %s %s, line %d and line %d' % (path, m.group(1), m.group(2), seen[key], number))
                        seen[key] = number

    def test_nothing_of_a_request_is_run_as_script(self):
        for line in self.lines:
            first = line.split()[0].lower()
            if line.startswith('open file tFile for '):
                continue    # the log and the counts, never a name from a request
            if line == MAILER_LINE:
                continue    # the one command: the deployer's own mailer, see test_the_mailer_...
            if line == EXTENSION_LINE:
                continue    # an extension the deployment carries, see class Tools
            self.assertNotIn(first, ('do', 'send', 'call', 'insert', 'include', 'require', 'launch', 'open', 'load'), line)
            for word in ('value(', 'shell(', 'the value of', 'execute '):
                self.assertNotIn(word, line.lower(), line)
            # (the word as script, not in a text between quotes, which
            # holds no quote: "{url}" is an option of a webhook's page)
            if re.search(r'\burl\b', re.sub(r'"[^"]*"', '""', line).lower()):
                # only the token files and the store's records, named by
                # digests under the state folder (tTemp: a record on its
                # way into its place), and the secrets' file, whose name
                # is the page's. (The word by itself: "curl" is another.
                # pFile: brReadFile's, which is given those.)
                self.assertRegex(line, r'url \("binfile:" & (tFile|tTemp|pFile|tFolder & "/" & tName)\)', line)

    def test_the_only_dispatches_go_to_the_application_stack_after_the_list(self):
        dispatches = [line for line in self.lines if line.lower().startswith('dispatch')]
        # two for a request's call, two for a job (remoteJob), which no
        # request reaches and which asks brAppHandlerKind the same, two
        # for a webhook (remoteServeHook), whose handler the page names
        # and no request can, and two for a task of the queue
        # (remoteQueueRun), whose handler the script named to
        # remoteQueueAdd, asked of brAppHandlerKind there and again
        # before it runs, and one for signing in with another account
        # (remoteServeSignIn), whose function the page names in the
        # signInWithHandler option, asked of brAppHandlerKind first
        self.assertEqual(len(dispatches), 9)
        for line in dispatches:
            self.assertRegex(line, r'^dispatch (function|command) (tCall|pHandler|tHandler|tTask\["handler"\]) to stack sAppStack with ')
        back = '\n'.join(self.lines)
        back = back[back.index('private command brSignInWithBack'):]
        self.assertLess(back.index('brAppHandlerKind(tHandler) is not "function" then'), back.index('dispatch function tHandler'))
        run = text_of = '\n'.join(self.lines)
        run = run[run.index('private command brQueueRunOne'):]
        self.assertLess(run.index('put brAppHandlerKind(tTask["handler"]) into tKind'), run.index('dispatch function tTask["handler"]'))
        add = text_of[text_of.index('command remoteQueueAdd pHandler'):]
        self.assertLess(add.index('if brAppHandlerKind(pHandler) is empty then'), add.index('brStoreWrite tWhere'))
        self.assertEqual(len([line for line in dispatches if ' tCall ' in line]), 2)
        text = '\n'.join(self.lines)
        listed = text.index('tCall is not among the keys of sExposed')
        self.assertLess(listed, text.index('dispatch function tCall'))
        # and only to a handler the application script itself has: the
        # message path goes on to the libraries in use, this one included
        own = text.index('put brAppHandlerKind(tCall) into tKind')
        self.assertLess(listed, own)
        self.assertLess(own, text.index('dispatch function tCall'))
        self.assertIn('the revAvailableHandlers of stack sAppStack', text)

    def test_a_restore_folds_the_log_of_the_database_it_keeps(self):
        # the file before the one put back is kept, and nothing opens
        # it again: the -wal and -shm SQLite left beside it stayed
        # (Linux arm64, 2026-12-19). The files before that are deleted,
        # each only when no request has it open; the kept one is asked
        # the same, and never deleted.
        text = '\n'.join(self.lines)
        body = text[text.index('command remoteDbRestore pName, pData'):]
        body = body[:body.index('\nend remoteDbRestore')]
        tidy = body.index('if tOld < tNumber - 1 and brDbUnused(brDbNumbered(pName, tOld)) then brDbForget')
        fold = body.index('get brDbUnused(brDbNumbered(pName, tNumber - 1))')
        self.assertLess(body.index('brStoreWrite remoteDataFolder() & "/" & pName & ".now", tNumber'), tidy)
        self.assertLess(tidy, fold)
        self.assertLess(fold, body.index('brStoreUnlock kDbRestoreStore, "remoteDbRestore"', fold))
        self.assertEqual(body.count('brDbForget brDbNumbered'), 1)
        unused = text[text.index('private function brDbUnused pFile'):]
        unused = unused[:unused.index('\nend brDbUnused')]
        self.assertIn('PRAGMA busy_timeout = 0', unused)
        self.assertIn('PRAGMA journal_mode = DELETE', unused)
        self.assertNotIn('delete file', unused)

    def test_a_runner_claims_a_task_by_a_folder_before_it_moves_it(self):
        # a move alone let two runners on Windows each take one task
        # (2026-12-16 for a task taken back, 2026-12-19 for a waiting one)
        text = '\n'.join(self.lines)
        for name, move in (('private command brQueueRun ', 'brQueueMove(tWaiting & "/" & tName & ".task", tFile)'),
                           ('private command brQueueRecover ', 'brQueueMove(tFolder & "/" & tName & ".task", tFile)')):
            body = text[text.index(name):]
            body = body[:body.index('\nend brQueue')]
            claim = body.index('create folder tClaim')
            self.assertLess(claim, body.index('if the result is not empty then next repeat', claim), name)
            self.assertLess(claim, body.index(move), name)
            self.assertEqual(body.count(move), 1, name)
            # and the folder goes whether the move was made or not
            self.assertGreaterEqual(body.count('delete folder tClaim'), 2, name)
        # a run that took none of what is due ends: a claim a dead
        # runner left would have it ask until its seconds were over
        run = text[text.index('private command brQueueRun '):]
        run = run[:run.index('\nend brQueueRun')]
        self.assertLess(run.index('put true into tTook'), run.index('brQueueRunOne tFile, tOutcome'))
        self.assertIn('if not tTook then exit repeat', run)

    def test_sessions_start_strict_with_the_cookie_attributes(self):
        text = '\n'.join(self.lines)
        start = text.index('start session')
        for line in ('set the sessionStrictMode to true', 'set the sessionCookieSecure to tSecure',
                     'set the sessionCookieSameSite to tSameSite'):
            self.assertIn(line, text)
            self.assertLess(text.index(line), start, line)
        self.assertEqual(text.count('start session'), 1)

    def test_an_error_stack_goes_to_the_log_only(self):
        # every answer for a caught script error is the same fixed text
        for line in self.lines:
            if 'brAnswerError 500' in line:
                self.assertIn('"internal", "The server could not complete the call."', line)
                self.assertNotRegex(line.split('brLog(')[0], r'\btError\b')


class SignInTokens(unittest.TestCase):
    def setUp(self):
        self.text = '\n'.join(code_lines(read('server', 'beyond-remote-server.livecodescript')))

    def test_a_token_file_is_named_by_the_tokens_digest(self):
        self.assertIn('messageDigest(pToken, "sha-256")', self.text)
        self.assertIn('if not matchText(pToken, "^[0-9a-f]{64}\\z") then exit brReadSignInToken', self.text)
        # the check of its shape comes before any file is looked for
        self.assertLess(self.text.index('if not matchText(pToken, "^[0-9a-f]{64}\\z")'),
                        self.text.index('put brTokenFile(pToken) into tFile'))

    def test_the_password_in_the_sample_is_a_hash(self):
        app = read('sample', 'quote', 'private', 'quote-app.livecodescript')
        self.assertNotIn('lovelace', app)
        self.assertRegex(app, r'constant kAdaPassword = "pbkdf2-sha256\$600000\$[0-9a-f]{32}\$[0-9a-f]{64}"')
        self.assertIn('remotePasswordMatches(pPassword, kAdaPassword)', app)


class RateLimits(unittest.TestCase):
    def setUp(self):
        self.text = '\n'.join(code_lines(read('server', 'beyond-remote-server.livecodescript')))

    def test_a_count_file_is_named_by_a_digest_under_the_state_folder(self):
        # nothing a caller sends is part of a file's name
        self.assertIn('messageDigest(textEncode(pWho & return & pScope, "UTF-8"), "sha-1")', self.text)
        self.assertIn('put tFolder & "/" & char 1 to 24 of tHex & "-" & tSeconds & "-" & tWindow into tFile', self.text)
        self.assertNotIn('tempName', self.text)
        self.assertNotIn('/tmp', self.text)

    def test_all_calls_are_counted_before_the_body_is_read(self):
        self.assertLess(self.text.index('brOverLimit("all"'), self.text.index('$_POST_RAW'))

    def test_a_handlers_own_limit_is_counted_before_its_session_and_call(self):
        own = self.text.index('brOverLimit(the toLower of tCall')
        self.assertLess(self.text.index('tCall is not among the keys of sExposed'), own)
        self.assertLess(own, self.text.index('dispatch function tCall'))
        self.assertLess(own, self.text.index('if tAccess is "signedIn" then'))


    def test_a_users_counts_come_after_it_is_known_who_is_signed_in(self):
        user = self.text.index('brOverLimit("user-all"')
        self.assertLess(self.text.index('brSameText($_SERVER["HTTP_X_BEYOND_CSRF"]'), user)
        self.assertLess(user, self.text.index('dispatch function tCall'))
        # and are off until a page asks
        self.assertIn('brOption("userRateLimit", "0")', self.text)

    def test_what_is_counted_for_a_user_or_everyone_is_no_address(self):
        # an address is a header's value, which has no line break: a key
        # with one cannot be a caller's
        self.assertIn('"user" & return & remoteUser()', self.text)
        self.assertIn('brOverLimit("app" & return & pWhat, pCount & "/" & pSeconds, "everyone")', self.text)

    def test_a_sign_in_and_a_sign_out_take_a_new_session_id(self):
        for name, keep in (('remoteSignIn', 'true'), ('remoteSignOut', 'false')):
            body = self.text[self.text.index('command ' + name):self.text.index('end ' + name)]
            self.assertIn('brFreshSession ' + keep, body)
            self.assertNotIn('\nbrStartSession', body)
        fresh = self.text[self.text.index('private command brFreshSession'):self.text.index('end brFreshSession')]
        self.assertLess(fresh.index('delete session'), fresh.index('put false into sSessionOn'))
        # who was signed in, the token and the sign-in never move to the new session
        self.assertIn('if tKey is not kSessionUser and tKey is not kSessionToken and tKey is not kSessionSince'
                      ' and tKey is not kSessionSignIn then', fresh)

    def test_the_check_has_a_leg_for_them(self):
        text = repo_read('tools', 'ci', 'remote_check.py')
        self.assertIn('        check_users(engine, work, results, args.repo)', text)
        app = repo_read('tools', 'ci', 'remote-check', 'users-app.livecodescript')
        for name in re.findall(r'remoteExpose "([^"]+)"', text[text.index('USERS_PAGE = '):text.index('def check_users')]):
            for handler in name.split(','):
                self.assertTrue(re.search(r'^(function|command) %s\b' % handler, app, re.M), handler)


class WebServerSettings(unittest.TestCase):
    def setUp(self):
        self.apache = read('webserver', 'apache-site.conf')
        self.rules = [line.strip() for line in self.apache.splitlines() if line.strip() and not line.strip().startswith('#')]

    def test_the_engine_is_reached_through_a_page_only(self):
        # "Require all granted" there lets /oxt-server-cgi/<engine>/<file>
        # print any file of the site (remote_check.py's Apache leg shows it)
        at = self.rules.index('<Directory "${BEYOND_ENGINE}">')
        block = self.rules[at:self.rules.index('</Directory>', at)]
        self.assertIn('Require env REDIRECT_STATUS', block)
        self.assertNotIn('Require all granted', block)

    def test_scripts_and_dot_files_are_denied_and_the_body_limited(self):
        for line in (r'<FilesMatch "(?i)\.(livecodescript|oxtscript|livecode|oxtstack|rev|mc|stk|irev)$">', r'<FilesMatch "^\.">',
                     'LimitRequestBody 1048576', 'Options -Indexes -FollowSymLinks', 'AllowOverride None'):
            self.assertIn(line, self.rules)

    def test_private_is_never_named(self):
        for name in ('apache-site.conf', 'nginx-site.conf', 'caddy-site.conf'):
            rules = [line for line in read('webserver', name).splitlines() if not line.strip().startswith('#')]
            self.assertFalse([line for line in rules if 'private' in line], name)
        # (IIS's settings are XML, whose comments are <!-- -->)
        self.assertNotIn('private', re.sub(r'<!--.*?-->', '', read('webserver', 'iis-web.config'), flags=re.S))

    def test_iis_runs_the_engine_for_a_page_that_is_there_and_denies_the_same_files(self):
        text = read('webserver', 'iis-web.config')
        web = ElementTree.fromstring(text).find('system.webServer')
        handlers = web.find('handlers').findall('*')
        self.assertEqual([h.tag for h in handlers], ['add'])
        handler = handlers[0].attrib
        # the CGI module runs the ENGINE (scriptProcessor) for a .lc page,
        # and only for one that is there (File); nothing else is run
        self.assertEqual(handler, {'name': 'OXT-Beyond-Server', 'path': '*.lc', 'verb': '*',
                                   'modules': 'CgiModule', 'resourceType': 'File', 'requireAccess': 'Script',
                                   'scriptProcessor': 'C:\\oxt-beyond-server\\oxt-beyond-server.exe'})
        # the check's IIS leg puts its own engine where this one is
        self.assertEqual(remote_check.IIS_ENGINE, handler['scriptProcessor'])
        filtering = web.find('security/requestFiltering')
        self.assertEqual(filtering.get('allowDoubleEscaping'), 'false')
        self.assertEqual(filtering.find('requestLimits').get('maxAllowedContentLength'), '1048576')
        kinds = filtering.find('fileExtensions')
        self.assertEqual(kinds.get('allowUnlisted'), 'true')
        self.assertEqual(sorted(k.get('fileExtension') for k in kinds.findall('add') if k.get('allowed') == 'false'),
                         sorted(remote_kit.SCRIPT_SUFFIXES))
        self.assertEqual([k.attrib for k in filtering.find('denyUrlSequences').findall('*')], [{'sequence': '/.'}])
        # an error the engine answers (JSON) is not replaced by IIS's page
        self.assertEqual(web.find('httpErrors').attrib, {'existingResponse': 'PassThrough'})
        # what a server needs once, in the words of the file
        for line in ('Install-WindowsFeature Web-Server, Web-CGI',
                     "/+\"[path='C:\\oxt-beyond-server\\oxt-beyond-server.exe',description='OXT-Beyond Server',allowed='True']\"",
                     'icacls C:\\srv\\quotes\\private\\state /grant "IUSR:(OI)(CI)M"', 'remoteSetOption "logFile"'):
            self.assertIn(line, text)

    def test_every_one_names_the_engine_by_its_name_in_the_zip(self):
        # (OXT-Beyond's server zip has oxt-beyond-server, and for a while
        # livecode-community-server beside it, the same file)
        for name, line in (('apache-site.conf', '    Action livecode-script /oxt-server-cgi/oxt-beyond-server\n'),
                           ('nginx-site.conf', 'fastcgi_param SCRIPT_FILENAME /opt/oxt-beyond-server/oxt-beyond-server;'),
                           ('caddy-site.conf', 'env SCRIPT_FILENAME /opt/oxt-beyond-server/oxt-beyond-server\n'),
                           ('iis-web.config', 'scriptProcessor="C:\\oxt-beyond-server\\oxt-beyond-server.exe"')):
            self.assertIn(line, read('webserver', name), name)
        # the container makes the new name of an older zip's engine
        docker = read('webserver', 'Dockerfile')
        self.assertIn('[ -f /opt/oxt-beyond-server/oxt-beyond-server ]', docker)
        self.assertIn('cp -p /opt/oxt-beyond-server/livecode-community-server /opt/oxt-beyond-server/oxt-beyond-server;', docker)
        self.assertIn('chmod 755 /opt/oxt-beyond-server/oxt-beyond-server ', docker)
        self.assertEqual(remote_check.ENGINE_NAMES[:2], ('oxt-beyond-server', 'oxt-beyond-server.exe'))

    def test_the_apache_check_runs_an_engine_of_either_name(self):
        # the Apache leg names the engine's own file in a copy of the
        # settings when a zip has the name from before: the line it
        # rewrites is in the kit's settings once, as it looks for it (an
        # automated review of #111: the leg could not run that engine)
        line = 'Action livecode-script /oxt-server-cgi/oxt-beyond-server\n'
        self.assertEqual(read('webserver', 'apache-site.conf').count(line), 1)
        with open(remote_check.__file__, encoding='utf-8') as f:
            source = f.read()
        self.assertIn("action = 'Action livecode-script /oxt-server-cgi/oxt-beyond-server\\n'", source)
        self.assertIn("'Action livecode-script /oxt-server-cgi/%s\\n' % name", source)

    def test_nginx_denies_the_same_files(self):
        nginx = read('webserver', 'nginx-site.conf')
        self.assertIn(r'location ~* \.(livecodescript|oxtscript|livecode|oxtstack|rev|mc|stk|irev)$ { return 403; }', nginx)
        self.assertIn(r'location ~ /\. { return 403; }', nginx)
        self.assertIn('client_max_body_size 1m;', nginx)

    def test_caddy_denies_the_same_files_and_runs_the_engine_for_a_page_that_is_there(self):
        caddy = read('webserver', 'caddy-site.conf')
        rules = [line.strip() for line in caddy.splitlines() if line.strip() and not line.strip().startswith('#')]
        self.assertIn(r'@beyond_refused path_regexp (?i)(\.(livecodescript|oxtscript|livecode|oxtstack|rev|mc|stk|irev)$|/\.)',
                      rules)
        self.assertIn('max_size 1MiB', rules)
        route = rules[rules.index('route {'):]
        # in this order, the first that answers wins: the denials, a page
        # that is there, anything else with .lc in its name, the files
        order = [route.index(line) for line in ('respond @beyond_refused 403',
                                                'reverse_proxy @beyond_page unix//run/fcgiwrap.socket {',
                                                'respond @beyond_lc 404', 'file_server')]
        self.assertEqual(order, sorted(order))
        page = rules[rules.index('@beyond_page {'):]
        self.assertEqual(page[1:3], [r'path_regexp \.lc$', 'file'])
        # fcgiwrap runs SCRIPT_FILENAME: the engine, never a file of the site
        self.assertIn('env SCRIPT_FILENAME /opt/oxt-beyond-server/oxt-beyond-server', route)
        self.assertIn('env PATH_TRANSLATED {http.vars.root}{path}', route)
        self.assertIn('@beyond_lc path_regexp (?i)\\.lc', rules)
        # what it does not refuse, it says
        self.assertIn('Caddy has no setting that refuses a link', caddy)

    def test_nginx_runs_the_engine_and_only_for_a_page_that_is_there(self):
        nginx = read('webserver', 'nginx-site.conf')
        page = nginx[nginx.index('location ~ \\.lc$ {'):]
        self.assertLess(page.index('try_files $uri =404;'), page.index('fastcgi_pass'))
        # fcgiwrap runs SCRIPT_FILENAME: the engine, never a file of the site
        self.assertIn('fastcgi_param SCRIPT_FILENAME /opt/oxt-beyond-server/oxt-beyond-server;', page)
        self.assertNotIn('SCRIPT_FILENAME $document_root', nginx)
        self.assertIn('fastcgi_param PATH_TRANSLATED $document_root$fastcgi_script_name;', page)
        # the denials come before the page rule: the first that matches wins
        self.assertLess(nginx.index('location ~ /\\. { return 403; }'), nginx.index('location ~ \\.lc$ {'))


class DeployAndCheck(unittest.TestCase):
    """remote_kit.py deploy and check: each thing that would give a
    private script out, with a deployment that does it and the sample,
    which does not."""

    MARK = '-- beyond-remote: ' + 'server-only'

    def setUp(self):
        self.work = tempfile.mkdtemp(prefix='remote-deploy-test-')
        self.addCleanup(shutil.rmtree, self.work, True)
        self.app = remote_kit.make(os.path.join(self.work, 'app'))

    def write(self, place, text):
        path = os.path.join(self.app, *place.split('/'))
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'w', encoding='utf-8') as f:
            f.write(text)

    def wrong(self, part):
        errors, warnings = remote_kit.check(self.app)
        self.assertEqual(len(errors), 1, errors)
        self.assertIn(part, errors[0])

    def test_the_sample_has_nothing_wrong(self):
        self.assertEqual(remote_kit.check(self.app), ([], []))

    @unittest.skipIf(os.name == 'nt', 'a folder\'s access list says who reads a file on Windows')
    def test_scripts_every_user_can_read_where_another_account_serves(self):
        private = os.path.join(self.app, 'private')
        state = os.path.join(private, 'state')
        for where, folders, names in os.walk(private):
            for name in names:
                os.chmod(os.path.join(where, name), 0o644)
        os.chmod(private, 0o755)
        os.makedirs(os.path.join(state, 'rate'))
        # on a computer of one's own, served and all: made to be copied
        self.assertEqual(remote_kit._open_to_all(private, state), [])
        self.assertEqual(remote_kit.check(self.app), ([], []))
        # where the state folder is another account's (the web server's
        # user's), there are others who could read the scripts
        other = os.geteuid() + 1
        seen = remote_kit._open_to_all(private, state, euid=other)
        self.assertIn('beyond-remote-server.livecodescript', seen)
        self.assertIn('quote-app.livecodescript', seen)
        self.assertFalse([name for name in seen if name.startswith('state')], seen)
        said = remote_kit._OPEN_TO_ALL % (seen[0], ' and %d more' % (len(seen) - 1))
        self.assertIn('chmod -R go-rwx private', said)
        self.assertIn('private/ can be read by every user of this computer', said)
        # closed to the others, as the README says to: nothing to say
        os.chmod(private, 0o700)
        self.assertEqual(remote_kit._open_to_all(private, state, euid=other), [])
        os.chmod(private, 0o755)
        for where, folders, names in os.walk(private):
            for name in names:
                os.chmod(os.path.join(where, name), 0o600)
        self.assertEqual(remote_kit._open_to_all(private, state, euid=other), [])
        # and "check" is where it is said
        check = repo_read('tools', 'remote', 'remote_kit.py')
        self.assertIn('seen = _open_to_all(private, state)\n    if seen:\n        warnings.append(_OPEN_TO_ALL %', check)

    def test_a_script_in_the_site(self):
        self.write('site/helpers.livecodescript', 'script "Helpers"\non help\nend help\n')
        self.wrong('site/helpers.livecodescript is a script or a stack in the site folder')

    def test_a_marked_file_where_clients_get_it(self):
        self.write('client/rules.txt', 'notes\n  ' + self.MARK + '  \n')
        self.wrong('client/rules.txt is marked')
        os.remove(os.path.join(self.app, 'client', 'rules.txt'))
        # the words in a sentence mark nothing
        self.write('client/notes.txt', 'put the line ' + self.MARK + ' in a script that stays on the server\n')
        self.assertEqual(remote_kit.check(self.app)[0], [])

    def test_a_private_line_copied_into_what_is_given_out(self):
        app = read('sample', 'quote', 'private', 'quote-app.livecodescript')
        line = [l for l in app.split('\n') if 'qaRound(tQuote["total"] * 0.9)' in l][0]
        self.write('site/extra.js', '// tidy later\n' + line.strip() + '\n')
        self.wrong('site/extra.js holds 1 line of private/quote-app.livecodescript word for word')
        os.remove(os.path.join(self.app, 'site', 'extra.js'))
        with open(os.path.join(self.app, 'client', 'quote-desk.livecodescript'), 'a', encoding='utf-8') as f:
            f.write('\n' + line + '\n')
        self.wrong('client/quote-desk.livecodescript holds 1 line')

    def test_a_comment_or_a_short_line_in_common_is_not_a_copy(self):
        self.write('site/extra.js', '-- quoteFor: a public call. pQuantity pieces of pFinish.\nend quoteFor\n   return tQuote\n')
        self.assertEqual(remote_kit.check(self.app)[0], [])

    def test_an_editors_leftover_in_the_site(self):
        for name in ('remote.lc~', 'remote.lc.bak', '.remote.lc.swp', '.env'):
            self.write('site/' + name, '<?lc ?>')
            self.wrong('site/%s looks like a file an editor or a tool left behind' % name)
            os.remove(os.path.join(self.app, 'site', name))

    def test_private_inside_the_site(self):
        os.rename(os.path.join(self.app, 'private'), os.path.join(self.app, 'site', 'private'))
        errors, _ = remote_kit.check(self.app)
        self.assertEqual(errors, ['%s has no private folder beside site' % self.app])
        if os.name != 'nt':
            os.symlink(os.path.join(self.app, 'site', 'private'), os.path.join(self.app, 'private'))
            errors, _ = remote_kit.check(self.app)
            self.assertIn('private is inside the site folder: the web server would hand its scripts out', errors)

    def test_a_page_that_names_a_script_that_is_not_there_or_is_in_the_site(self):
        page = os.path.join(self.app, 'site', 'remote.lc')
        with open(page, encoding='utf-8') as f:
            text = f.read()
        with open(page, 'w', encoding='utf-8') as f:
            f.write(text.replace('../private/quote-app.livecodescript', '../private/quotes.livecodescript'))
        self.wrong('site/remote.lc names ../private/quotes.livecodescript, which is not there')
        with open(page, 'w', encoding='utf-8') as f:
            f.write(text.replace('../private/quote-app.livecodescript', 'app.lc'))
        self.write('site/app.lc', '<?lc ?>')
        self.wrong('site/remote.lc loads app.lc from inside the site folder')

    def test_no_page_serves(self):
        os.remove(os.path.join(self.app, 'site', 'remote.lc'))
        self.wrong('no page of the site calls remoteServe')

    @unittest.skipIf(os.name == 'nt', 'file modes')
    def test_a_state_folder_others_can_read(self):
        os.chmod(os.path.join(self.app, 'private', 'state'), 0o755)
        self.wrong('private/state can be read by other users of the server (mode 755)')

    @unittest.skipIf(os.name == 'nt', 'links')
    def test_a_link_out_of_the_site(self):
        os.symlink(os.path.join(self.app, 'private', 'jsoncodec.livecodescript'), os.path.join(self.app, 'site', 'codec.txt'))
        self.wrong('site/codec.txt is a link to')

    def test_warnings_for_protections_that_are_missing(self):
        os.remove(os.path.join(self.app, 'site', '.htaccess'))
        path = os.path.join(self.app, 'private', 'quote-app.livecodescript')
        with open(path, encoding='utf-8') as f:
            text = f.read()
        with open(path, 'w', encoding='utf-8') as f:
            f.write(text.replace(self.MARK, '-- (not marked)'))
        errors, warnings = remote_kit.check(self.app)
        self.assertEqual(errors, [])
        self.assertEqual(len(warnings), 2, warnings)
        self.assertIn('private/quote-app.livecodescript is not marked', warnings[0])
        self.assertIn('site/.htaccess is missing', warnings[1])

    def test_deploy_lays_the_application_out_with_the_kits_libraries(self):
        # an application of the author's own: an old copy of a library,
        # the state of a deployment that ran, no JavaScript client
        self.write('private/beyond-remote-server.livecodescript', 'script "Old"\n')
        self.write('private/state/tokens/abc', 'a sign-in')
        self.write('private/data/prices.csv', 'gold,7.4\n')
        for name in ('beyond-remote.js', 'beyond-remote.LICENSE.txt', 'index.html'):
            os.remove(os.path.join(self.app, 'site', name))
        out = os.path.join(self.work, 'out')
        errors, warnings = remote_kit.deploy(self.app, out, site_path='/srv/shop/site', engine_path='/opt/engine')
        self.assertEqual((errors, warnings), ([], []))
        self.assertEqual(sorted(os.listdir(out)), ['client', 'private', 'site', 'webserver'])
        self.assertEqual(sorted(os.listdir(os.path.join(out, 'site'))), ['.htaccess', 'remote.lc'])
        self.assertEqual(os.listdir(os.path.join(out, 'private', 'state')), [])
        self.assertTrue(os.path.isfile(os.path.join(out, 'private', 'data', 'prices.csv')))
        with open(os.path.join(out, 'private', 'beyond-remote-server.livecodescript'), encoding='utf-8') as f:
            self.assertEqual(f.read(), read('server', 'beyond-remote-server.livecodescript'))
        with open(os.path.join(out, 'webserver', 'apache-site.conf'), encoding='utf-8') as f:
            conf = f.read()
        self.assertIn('Define BEYOND_SITE   /srv/shop/site', conf)
        self.assertIn('Define BEYOND_ENGINE /opt/engine', conf)
        with open(os.path.join(out, 'webserver', 'nginx-site.conf'), encoding='utf-8') as f:
            conf = f.read()
        self.assertIn('root /srv/shop/site;', conf)
        self.assertIn('fastcgi_param SCRIPT_FILENAME /opt/engine/oxt-beyond-server;', conf)
        with open(os.path.join(out, 'webserver', 'caddy-site.conf'), encoding='utf-8') as f:
            conf = f.read()
        self.assertIn('root * /srv/shop/site\n', conf)
        self.assertIn('env SCRIPT_FILENAME /opt/engine/oxt-beyond-server\n', conf)
        # IIS's names a Windows engine, which a path like that is not
        with open(os.path.join(out, 'webserver', 'iis-web.config'), encoding='utf-8') as f:
            self.assertEqual(f.read(), read('webserver', 'iis-web.config'))
        if os.name != 'nt':
            self.assertEqual(os.stat(os.path.join(out, 'private', 'state')).st_mode & 0o777, 0o700)

    def test_deploy_sets_the_engine_of_iis_to_a_windows_path(self):
        for n, engine in enumerate(('D:\\engines\\oxt', 'D:/engines/oxt/', 'D:\\engines\\oxt\\')):
            out = os.path.join(self.work, 'out-%d' % n)
            self.assertEqual(remote_kit.deploy(self.app, out, engine_path=engine), ([], []))
            with open(os.path.join(out, 'webserver', 'iis-web.config'), encoding='utf-8') as f:
                conf = f.read()
            self.assertIn('scriptProcessor="D:\\engines\\oxt\\oxt-beyond-server.exe"', conf)
            self.assertIn("[path='D:\\engines\\oxt\\oxt-beyond-server.exe',", conf)
            self.assertIn('icacls D:\\engines\\oxt /grant "IUSR:(OI)(CI)RX"', conf)
            self.assertNotIn('C:\\oxt-beyond-server', conf)
            ElementTree.fromstring(conf)

    def test_deploy_leaves_nothing_when_something_is_wrong(self):
        self.write('site/rules.livecodescript', 'script "Rules"\n')
        out = os.path.join(self.work, 'out')
        errors, _ = remote_kit.deploy(self.app, out)
        self.assertEqual(len(errors), 1)
        self.assertFalse(os.path.exists(out))
        os.makedirs(out)
        errors, _ = remote_kit.deploy(self.app, out)
        self.assertEqual(len(errors), 1)
        self.assertEqual(os.listdir(out), [])

    def test_deploy_writes_over_nothing_and_not_into_the_application(self):
        out = os.path.join(self.work, 'out')
        os.makedirs(out)
        with open(os.path.join(out, 'mine.txt'), 'w') as f:
            f.write('keep')
        with self.assertRaises(remote_kit.KitError):
            remote_kit.deploy(self.app, out)
        self.assertEqual(os.listdir(out), ['mine.txt'])
        with self.assertRaises(remote_kit.KitError):
            remote_kit.deploy(self.app, os.path.join(self.app, 'site', 'out'))
        with self.assertRaises(remote_kit.KitError):
            remote_kit.deploy(os.path.join(self.app, 'site'), os.path.join(self.work, 'other'))

    def test_the_command_line_says_what_is_wrong(self):
        self.write('site/rules.livecodescript', 'script "Rules"\n')
        p = subprocess.run([sys.executable, os.path.join(REPO, 'tools', 'remote', 'remote_kit.py'), 'check', '--kit', self.app],
                           stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        self.assertEqual(p.returncode, 1)
        self.assertIn(b'WRONG    site/rules.livecodescript is a script', p.stdout)
        os.remove(os.path.join(self.app, 'site', 'rules.livecodescript'))
        p = subprocess.run([sys.executable, os.path.join(REPO, 'tools', 'remote', 'remote_kit.py'), 'check', '--kit', self.app],
                           stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        self.assertEqual((p.returncode, p.stdout.strip()), (0, b'nothing wrong'))


class BrowserLeg(unittest.TestCase):
    def test_the_other_sites_page_uses_the_visitors_cookies(self):
        # an attempt without the cookies would prove nothing
        with open(os.path.join(REPO, 'tools', 'ci', 'remote-check', 'browser-test.js'), encoding='utf-8') as f:
            text = f.read()
        evil = text[text.index('const evil = await context.newPage()'):text.index('await evil.close()')]
        self.assertEqual(evil.count("credentials: 'include'"), 4)
        self.assertIn("mode: 'no-cors'", evil)
        self.assertIn("other + '/index.html'", evil)
        self.assertIn("const other = 'http://localhost:' + port;", text)
        self.assertIn("const site = 'http://127.0.0.1:' + port;", text)


class BuilderGuard(unittest.TestCase):
    """The Standalone Builder's refusal of a script marked to stay on a
    server. What it does is checked with an engine (remote_check.py,
    guard); here, that it is where it must be and marks nothing itself."""

    MARK = '-- beyond-remote: ' + 'server-only'

    def builder(self):
        with open(os.path.join(REPO, 'ide-support', 'revsaveasstandalone.livecodescript'), encoding='utf-8-sig') as f:
            return f.read()

    def test_the_builder_asks_before_it_touches_anything(self):
        text = self.builder()
        entry = text[text.index('on revSaveAsStandalone pStack'):text.index('end revSaveAsStandalone')]
        guard = entry.index('oxtSBServerOnlyScripts(pStack, tSettings["files"])')
        # and an error in the look never stops a build
        self.assertIn('try', entry[guard - 30:guard])
        self.assertIn('catch tServerOnlyError', entry[guard:guard + 200])
        for later in ('getBuildFolder(', 'revDoSaveAsStandalone pStack', 'save stack'):
            if later in entry:
                self.assertLess(guard, entry.index(later), later)
        self.assertIn('exit revSaveAsStandalone', entry[guard:guard + 1500])

    def test_the_guard_changes_nothing(self):
        text = self.builder()
        body = text[text.index('function oxtSBServerOnlyScripts'):text.index('-- OXT-Beyond Experimental: what a build says')]
        for word in ('\n   set the ', 'save stack', 'delete ', 'create ', 'go stack', 'open stack', ' for write', ' for append',
                     ' for update', 'answer ', 'there is a stack', 'there is no stack (', 'url ('):
            if word == 'delete ':
                # only of the function's own variables
                lines = [line.strip() for line in body.splitlines() if line.strip().startswith('delete ')]
                self.assertEqual([line for line in lines if ' of t' not in line], [], lines)
                continue
            # (itemDelimiter and caseSensitive are the handler's own)
            self.assertNotIn(word, body.replace('set the itemDelimiter', '').replace('set the caseSensitive', ''), word)

    def test_a_file_is_looked_through_as_bytes(self):
        # textDecode with "ISO-8859-1" threw in the Windows engine, and
        # every standalone build of the branch's first Windows run
        # stopped without a word (run 48670365288): no decoding at all
        text = self.builder()
        body = text[text.index('private function revSBFileIsServerOnly'):text.index('end revSBFileIsServerOnly')]
        self.assertNotIn('textDecode', body)
        self.assertIn('byteOffset(pMarker, tData, tSkip)', body)

    def test_only_the_scripts_that_stay_on_a_server_are_marked(self):
        marked = []
        for folder in ('tools/remote', 'tools/ci/remote-check', 'ide-support'):
            for where, _, names in os.walk(os.path.join(REPO, *folder.split('/'))):
                for name in names:
                    if not name.endswith(('.livecodescript', '.lc', '.js', '.html')):
                        continue
                    with open(os.path.join(where, name), encoding='utf-8', errors='replace') as f:
                        if any(line.strip() == self.MARK for line in f):
                            marked.append(name)
        # (shop-peek is the check's own, copied into the shop's deployment
        # beside the application script, where the kit's check reads it)
        self.assertEqual(sorted(marked), ['contact-app.livecodescript', 'keyproxy-app.livecodescript', 'members-app.livecodescript',
                                          'my-app.livecodescript', 'notes-app.livecodescript', 'quiz-app.livecodescript', 'quote-app.livecodescript',
                                          'scores-app.livecodescript', 'screens-app.livecodescript', 'shop-app.livecodescript',
                                          'shop-peek.livecodescript', 'stock-app.livecodescript'])


class StackClient(unittest.TestCase):
    def test_one_request_at_a_time(self):
        # libURL refuses a second request to a server while one runs, and
        # its error would be read as the first call's: the library says
        # "busy" itself, and sends queued calls one a message
        client = repo_read('extensions', 'script-libraries', 'remoteclient', 'remoteclient.livecodescript')
        # (one call or several: every request goes through brcPost)
        self.assertEqual(client.count('\n      post '), 1)
        send = client[client.index('private function brcPost'):client.index('end brcPost')]
        self.assertIn('      post tBody to url tUrl\n', send)
        self.assertLess(send.index('if sBusy is true then'), send.index('put empty into sError'))
        self.assertLess(send.index('put true into sBusy'), send.index('post tBody to url tUrl'))
        self.assertLess(send.index('post tBody to url tUrl'), send.index('put false into sBusy'))
        pump = client[client.index('on brcPump'):client.index('end brcPump\n')]
        self.assertEqual(pump.count('brcInvoke('), 1)
        self.assertLess(pump.index('if sBusy is true then'), pump.index('brcInvoke('))

    def test_it_handles_no_engine_message(self):
        # a library in use sits in every stack's message path: its only
        # message handler is its own timer's
        client = repo_read('extensions', 'script-libraries', 'remoteclient', 'remoteclient.livecodescript')
        handlers = [line.split()[1] for line in client.splitlines() if line.startswith('on ')]
        self.assertEqual(handlers, ['extensionInitialize', 'extensionFinalize', 'brcPump'])
        # and those two only when sent to the library itself
        for name in ('extensionInitialize', 'extensionFinalize'):
            body = client[client.index('on ' + name):client.index('end ' + name)]
            self.assertIn('if the target is not me then\n      pass ' + name, body)


    def test_a_call_is_not_led_on_by_a_redirect(self):
        # libURL sends the httpHeaders on to where a redirect leads, and
        # a call's hold the sign-in token: following is off while a call
        # is on its way, and what the application chose is put back
        client = repo_read('extensions', 'script-libraries', 'remoteclient', 'remoteclient.livecodescript')
        send = client[client.index('private function brcPost'):client.index('end brcPost')]
        self.assertLess(send.index('put brcStopRedirects() into tFollowed'), send.index('post tBody to url tUrl'))
        self.assertLess(send.index('post tBody to url tUrl'), send.index('brcRestoreRedirects tFollowed'))
        stop = client[client.index('private function brcStopRedirects'):client.index('end brcStopRedirects')]
        self.assertIn('put libUrlFollowsHttpRedirects() into tFollowed', stop)
        # (nothing is changed where it cannot be put back as it was)
        self.assertLess(stop.index('if tFollowed is not true then return empty'), stop.index('libUrlFollowHttpRedirects false'))
        self.assertIn('catch tError\n      return empty', stop)
        back = client[client.index('private command brcRestoreRedirects'):client.index('end brcRestoreRedirects')]
        self.assertIn('if pFollowed is not true then exit brcRestoreRedirects', back)
        self.assertIn('libUrlFollowHttpRedirects true', back)
        # a redirect is said as one, and is not sent again
        self.assertIn('brcSetError "redirect"', send)
        invoke = client[client.index('private function brcInvoke'):client.index('end brcInvoke')]
        self.assertIn('if sError["code"] is not among the items of "network,timeout,once_running" then exit repeat', invoke)
        self.assertNotIn('redirect', invoke)

    def test_liburl_says_whether_it_follows_redirects(self):
        liburl = repo_read('ide-support', 'revliburl.livecodescript')
        body = liburl[liburl.index('function libUrlFollowsHttpRedirects'):liburl.index('end libUrlFollowsHttpRedirects')]
        self.assertIn('return lvFollowHttpRedirectsAsked is not false', body)
        setter = liburl[liburl.index('on libUrlFollowHttpRedirects pWhich'):liburl.index('end libUrlFollowHttpRedirects')]
        # what was asked is kept, and nothing else of the command changed
        self.assertIn('put (pWhich is not false) into lvFollowHttpRedirectsAsked', setter)
        self.assertIn('ulExtFollowHttpRedirects pWhich', setter)
        self.assertIn('put false into lvFollowHttpRedirects', setter)
        self.assertIn('put true into lvFollowHttpRedirects', setter)
        self.assertEqual(liburl.count('lvFollowHttpRedirectsAsked'), 3)
        entry = repo_read('docs', 'dictionary', 'function', 'libURLFollowsHttpRedirects.lcdoc')
        self.assertTrue(entry.startswith('Name: libURLFollowsHttpRedirects\n\nType: function\n'))

    def test_the_check_looks_at_where_a_redirect_leads(self):
        check = repo_read('tools', 'ci', 'remote_check.py')
        for row in ('xtalk redirect: nothing of a call went on to where the redirect led',
                    "xtalk redirect: the application\\'s own request went on, as it always did",
                    'xtalk redirect: a redirect is not sent again as a call that got no answer is'):
            self.assertIn(row, check)
        test = repo_read('tools', 'ci', 'remote-check', 'client-test.livecodescript')
        self.assertIn('repeat for each item tCode in "303,301,302,307,308"', test)
        self.assertIn('an application that follows none keeps that', test)
        # its server ends each connection and says so: libURL sends the
        # next request on one it was not told is over, and a close that
        # came late lost that request (seen 2026-12-15: "network")
        server = check[check.index('class Redirecting(object):'):check.index('class Losing(object):')]
        self.assertEqual(server.count("self.send_header('Connection', 'close')"), 2)
        self.assertNotIn('protocol_version', server)
        # and so does the one that loses answers (and, under /before/,
        # answers as a server from before uploads)
        server = check[check.index('class Losing(object):'):check.index('def check_redirects(')]
        self.assertEqual(server.count("self.send_header('Connection', 'close')"), 3)
        self.assertNotIn('protocol_version', server)


class WebStandalone(unittest.TestCase):
    """tools/ci/remote_web_check.py: the stack client in a web standalone."""

    def setUp(self):
        import remote_web_check
        self.check = remote_web_check

    def test_the_check_knows_every_case_of_the_probe_once(self):
        text = repo_read('tools', 'ci', 'remote-check', 'web-probe.livecodescript')
        said = re.findall(r'^\s+say "([a-z-]+)"', text, re.M)
        self.assertEqual([x for x in said if x != 'run'], list(self.check.CASES))

    def test_a_probe_that_stops_fails_or_adds_a_case_is_a_problem(self):
        good = dict((case, [('ok', '')]) for case in self.check.CASES)
        self.assertEqual(self.check.cases_problems(good, ['0']), [])
        self.assertTrue(self.check.cases_problems(good, []))
        self.assertTrue(self.check.cases_problems(good, ['1']))
        missing = dict(good)
        del missing['sign-in']
        self.assertEqual(len(self.check.cases_problems(missing, ['0'])), 1)
        failed = dict(good, call=[('FAIL', 'x')])
        self.assertEqual(len(self.check.cases_problems(failed, ['0'])), 1)
        twice = dict(good, call=[('ok', ''), ('ok', '')])
        self.assertEqual(len(self.check.cases_problems(twice, ['0'])), 1)
        more = dict(good, other=[('ok', '')])
        self.assertEqual(len(self.check.cases_problems(more, ['0'])), 1)

    def _site(self, startup):
        import zipfile
        import zlib
        site = tempfile.mkdtemp(prefix='oxt-remote-web-test-')
        self.addCleanup(shutil.rmtree, site, True)
        with open(os.path.join(site, 'page.html'), 'w') as f:
            f.write('<p>hello</p>')
        packer = zlib.compressobj(9, zlib.DEFLATED, -15)
        data = packer.compress(startup) + packer.flush()
        with zipfile.ZipFile(os.path.join(site, 'standalone.zip'), 'w') as z:
            z.writestr('boot/__startup.data', len(data).to_bytes(4, 'little') + data)
        return site

    def test_the_private_script_inside_the_startup_data_is_found(self):
        control = self.check.CONTROL.encode()
        clean = self._site(b'on x\n' + control + b'\nend x' * 200)
        self.assertEqual(self.check.given_out_problems(clean), [])
        for secret in (b'qaUnitCost', 'kMargin'.encode('utf-16-le')):
            leak = self._site(control + b'\nprivate function ' + secret + b'\n' * 300)
            found = self.check.given_out_problems(leak)
            self.assertEqual(len(found), 1, found)
            self.assertTrue('standalone.zip:boot/__startup.data holds' in found[0], found)

    def test_a_site_file_with_the_private_script_is_found(self):
        site = self._site(self.check.CONTROL.encode() * 50)
        with open(os.path.join(site, 'notes.txt'), 'w') as f:
            f.write('constant kAdaPassword')
        self.assertEqual(len(self.check.given_out_problems(site)), 1)

    def test_a_standalone_it_cannot_see_into_is_a_problem_not_a_pass(self):
        site = self._site(b'nothing of the probe' * 100)
        found = self.check.given_out_problems(site)
        self.assertEqual(len(found), 1)
        self.assertTrue('cannot see' in found[0])

    def test_the_names_looked_for_are_the_application_scripts_own(self):
        app = read('sample', 'quote', 'private', 'quote-app.livecodescript')
        self.assertTrue(len(self.check.SECRET_NAMES) >= 5)
        for name in self.check.SECRET_NAMES:
            self.assertTrue(name in app, name)
        # and none of them is in what the standalone is made of
        for part in (repo_read('tools', 'ci', 'remote-check', 'web-probe.livecodescript'),
                     repo_read('extensions', 'script-libraries', 'remoteclient', 'remoteclient.livecodescript')):
            for name in self.check.SECRET_NAMES:
                self.assertFalse(name in part, name)

    def test_the_client_loads_as_a_script_library(self):
        text = repo_read('extensions', 'script-libraries', 'remoteclient', 'remoteclient.livecodescript')
        start = text[text.index('on extensionInitialize'):text.index('end extensionInitialize')]
        self.assertTrue('the target is not me' in start or 'the long id of the target is not the long id of me' in start)
        self.assertTrue('insert the script of me into back' in start or 'insert script of me into back' in start)

    def test_the_linux_build_runs_it(self):
        text = repo_read('.github', 'workflows', 'build-linux.yml')
        for part in ('tools/ci/remote_web_check.py --runtime "$RUNNER_TEMP/web-runtime"',
                     '--server-zip "$server_zip"', 'name: Beyond Remote in a web standalone'):
            self.assertTrue(part in text, part)


class Memcheck(unittest.TestCase):
    # (the leg runs under Valgrind, on Linux only; on Windows the stand-in's
    # text-mode output is not a CGI answer)
    @unittest.skipUnless(os.name == 'posix', 'the memcheck leg runs on Linux only')
    def test_a_request_given_to_the_engine_is_a_call(self):
        # with a stand-in for the engine that prints what it was given
        work = tempfile.mkdtemp(prefix='oxt-remote-memcheck-')
        self.addCleanup(shutil.rmtree, work, True)
        os.makedirs(os.path.join(work, 'site'))
        engine = os.path.join(work, 'engine.py')
        with open(engine, 'w') as f:
            f.write('import os, sys, json\n'
                    'body = sys.stdin.read()\n'
                    'sys.stderr.write("==1== Invalid read of size 1\\n==1==    at f\\n==1==    by g\\n")\n'
                    'sys.stdout.write("Status: 200 OK\\r\\nSet-Cookie: LCSESSION=A; Path=\\r\\n\\r\\n" + json.dumps(\n'
                    '    {"ok": True, "env": dict(os.environ), "body": body}))\n')
        status, rest, pairs, stderr = remote_check.cgi_under(
            [sys.executable], engine, work, 'page.lc', b'{"call":"x"}', {'X-Beyond-CSRF': 't', 'Content-Type': 'text/plain'},
            cookie='LCSESSION=B')
        import json
        seen = json.loads(rest.decode())
        self.assertEqual(status, '200 OK')
        self.assertTrue(('Set-Cookie', 'LCSESSION=A; Path=') in pairs)
        self.assertEqual(seen['body'], '{"call":"x"}')
        env = seen['env']
        self.assertEqual((env['REQUEST_METHOD'], env['CONTENT_LENGTH'], env['CONTENT_TYPE'], env['HTTP_X_BEYOND_REMOTE'],
                          env['HTTP_X_BEYOND_CSRF'], env['HTTP_COOKIE']),
                         ('POST', '12', 'text/plain', '1', 't', 'LCSESSION=B'))
        self.assertTrue(env['PATH_TRANSLATED'].endswith('page.lc') and env['DOCUMENT_ROOT'].endswith('site'))
        import server_check
        self.assertEqual(len(server_check.memcheck_errors(stderr)), 1)

    def test_the_fuzz_under_valgrind_leaves_the_slow_sign_in_out(self):
        text = repo_read('tools', 'ci', 'remote_check.py')
        leg = text[text.index('def check_memcheck'):text.index("APACHE_CONF = ")]
        self.assertIn("while b'signin' in body.lower():", leg)
        self.assertIn("server_check.memcheck_errors(stderr)", leg)


class Probe(unittest.TestCase):
    """remote_kit.py probe against a stand-in server with one fault at a time."""

    def serve(self, **faults):
        import http.server
        import json
        test = self

        class Handler(http.server.BaseHTTPRequestHandler):
            def log_message(self, *args):
                pass

            def answer(self, status, body, headers=()):
                self.send_response(status)
                for k, v in headers:
                    self.send_header(k, v)
                if not faults.get('cached'):
                    self.send_header('Cache-Control', 'no-store')
                self.send_header('Content-Length', str(len(body)))
                self.end_headers()
                self.wfile.write(body)

            def error(self, status, code):
                self.answer(status, json.dumps({'v': 1, 'ok': False, 'error': {'status': status, 'code': code}}).encode())

            def do_GET(self):
                test.seen.append(self.path)
                if self.path == '/app/remote.lc':
                    if faults.get('page_as_text'):
                        return self.answer(200, b'<?lc remoteServe ?>')
                    return self.error(405, 'method')
                if self.path == '/app/lc.cgi' and faults.get('cgi'):
                    return self.answer(*faults['cgi'])
                if self.path == '/app/' and faults.get('folder'):
                    return self.answer(faults['folder'], b'<html>error</html>')
                if faults.get('everything_200'):
                    return self.answer(200, b'<html>the one page</html>')
                if faults.get('private') and self.path == faults['private']:
                    return self.answer(200, b'script "App"\nfunction secret\nend secret\n')
                if faults.get('listing') and self.path == '/app/private/':
                    return self.answer(200, b'<h1>Index of /app/private</h1>')
                if faults.get('site_script') and self.path == '/app/lib/helper.livecodescript':
                    return self.answer(200, b'script "Helper"')
                self.answer(404, b'not found')

            def do_POST(self):
                body = self.rfile.read(int(self.headers.get('Content-Length') or 0))
                if faults.get('page'):
                    return self.answer(*faults['page'])
                if faults.get('not_the_library'):
                    return self.answer(200, b'<html>hello</html>')
                if self.headers.get('X-Beyond-Remote') != '1' and not faults.get('no_header_needed'):
                    return self.error(400, 'not_a_call')
                origin = self.headers.get('Origin')
                if origin and not faults.get('any_origin'):
                    return self.error(403, 'origin_refused')
                call = json.loads(body.decode())['call']
                if call != 'remote.hello' and not faults.get('any_call'):
                    return self.error(404, 'no_such_call')
                cookie = 'LCSESSION=AB; Path=' + ('' if faults.get('cookie_readable') else '; HttpOnly') \
                    + ('' if faults.get('cookie_no_samesite') else '; SameSite=Lax')
                headers = [('Set-Cookie', cookie)]
                if origin:
                    headers.append(('Access-Control-Allow-Origin', origin))
                self.answer(200, json.dumps({'v': 1, 'ok': True, 'result': {'protocol': 1, 'user': None}}).encode(), headers)

        self.seen = []
        httpd = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Handler)
        threading.Thread(target=httpd.serve_forever, daemon=True).start()
        self.addCleanup(httpd.server_close)
        self.addCleanup(httpd.shutdown)
        return 'http://127.0.0.1:%d/app/remote.lc' % httpd.server_address[1]

    def test_a_deployment_with_nothing_wrong(self):
        errors, warnings, notes = remote_kit.probe(self.serve())
        self.assertEqual((errors, warnings), ([], []))
        self.assertEqual(len(notes), 5, notes)
        # the places looked at: beside the page, private beside and above it, the top; with ".." as written
        for path in ('/app/private/beyond-remote-server.livecodescript', '/app/../private/beyond-remote-server.livecodescript',
                     '/private/jsoncodec.livecodescript', '/app/jsoncodec.livecodescript', '/app/private/'):
            self.assertIn(path, self.seen)

    def test_each_fault_is_found(self):
        for fault, value, words in (
                ('page_as_text', True, 'a GET of the page returns its script'),
                ('not_the_library', True, 'did not answer remote.hello'),
                ('no_header_needed', True, 'without the X-Beyond-Remote header is answered'),
                ('any_origin', True, 'a page of another site'),
                ('any_call', True, 'not refused as no_such_call'),
                ('cookie_readable', True, 'not HttpOnly'),
                ('cookie_no_samesite', True, 'no SameSite'),
                ('private', '/app/../private/jsoncodec.livecodescript', '/app/../private/jsoncodec.livecodescript can be fetched'),
                ('private', '/app/private/mine.livecodescript', '/app/private/mine.livecodescript can be fetched'),
                ('listing', True, '/app/private/ lists its files')):
            errors, warnings, notes = remote_kit.probe(self.serve(**{fault: value}), names=['mine.livecodescript'])
            self.assertEqual(len(errors), 1, (fault, errors))
            self.assertIn(words, errors[0])

    def test_a_shared_host_that_answers_500_is_told_how_far_the_request_gets(self):
        host = (500, b'<!DOCTYPE html>\n<html>the host\'s error page</html>')
        for faults, words in (
                (dict(page=(500, b'Beyond Remote, lc.cgi: the engine is there and is not executable: give it mode 755 '
                                 b'(step 1). SHARED-HOSTING.txt has the steps.\n')),
                 'lc.cgi says why: the engine is there and is not executable'),
                (dict(page=host, cgi=(404, b'Not found.\n')), 'lc.cgi beside the page runs, so the stop is after it'),
                (dict(page=host, cgi=(200, b'#!/bin/sh\n# Beyond Remote on a shared host')), 'given out as text, not run'),
                (dict(page=host, cgi=host), 'lc.cgi beside the page is answered 500 by itself, so it is not run'),
                (dict(page=host, cgi=(403, b'Forbidden')), 'answered 403 by itself'),
                (dict(page=host, cgi=host, folder=500), 'every address of the folder is answered 500')):
            errors, warnings, notes = remote_kit.probe(self.serve(**faults))
            self.assertEqual(len(errors), 1, (faults, errors))
            self.assertIn('did not answer remote.hello', errors[0])
            self.assertIn('\n         lc.cgi ', errors[0].replace('         every address', '         lc.cgi '))
            self.assertIn(words, errors[0])
        # with no lc.cgi beside the page, nothing is said of one
        errors, warnings, notes = remote_kit.probe(self.serve(page=host))
        self.assertEqual(len(errors), 1)
        self.assertNotIn('lc.cgi', errors[0])

    def test_a_missing_no_store_is_a_warning(self):
        errors, warnings, notes = remote_kit.probe(self.serve(cached=True))
        self.assertEqual(errors, [])
        self.assertEqual(len(warnings), 1)

    def test_the_secrets_file_and_one_file_of_each_extension_are_looked_for(self):
        # the secrets' file by its name, with no copy of the deployment to go by
        self.assertIn(remote_kit.SECRETS_NAME, remote_kit.PROBE_NAMES)
        errors, warnings, notes = remote_kit.probe(self.serve(private='/app/private/remote-secrets.txt'))
        self.assertEqual(len(errors), 1, errors)
        self.assertIn('/app/private/remote-secrets.txt can be fetched', errors[0])
        # of an extension, its module and not each of its libraries and licences
        kit = tempfile.mkdtemp(prefix='oxt-remote-probe-')
        self.addCleanup(shutil.rmtree, kit, True)
        remote_kit.make(os.path.join(kit, 'k'), REPO)
        for parts in (('org.example.tool', 'module.lcm'), ('org.example.tool', 'code', 'x86_64-linux', 'tool.so'),
                      ('org.example.tool', 'licenses', 'tool.txt'), ('helpers', 'helpers.livecodescript')):
            path = os.path.join(kit, 'k', 'private', 'extensions', *parts)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, 'w') as f:
                f.write('x')
        errors, warnings, notes = remote_kit.probe(self.serve(), kit=os.path.join(kit, 'k'))
        self.assertEqual(errors, [])
        self.assertIn('/app/private/extensions/org.example.tool/module.lcm', self.seen)
        self.assertIn('/app/private/extensions/helpers/helpers.livecodescript', self.seen)
        self.assertEqual([path for path in self.seen if path.endswith(('tool.so', 'tool.txt'))], [])
        errors, warnings, notes = remote_kit.probe(
            self.serve(private='/private/extensions/org.example.tool/module.lcm'), kit=os.path.join(kit, 'k'))
        self.assertEqual(len(errors), 1, errors)
        self.assertIn('/private/extensions/org.example.tool/module.lcm can be fetched', errors[0])

    def test_a_server_that_answers_200_to_everything_is_not_a_leak_but_a_script_still_is(self):
        errors, warnings, notes = remote_kit.probe(self.serve(everything_200=True))
        self.assertEqual(errors, [])
        url = self.serve(everything_200=False, private='/private/quote-app.livecodescript')
        kit = tempfile.mkdtemp(prefix='oxt-remote-probe-')
        self.addCleanup(shutil.rmtree, kit, True)
        remote_kit.make(os.path.join(kit, 'k'), REPO)
        os.makedirs(os.path.join(kit, 'k', 'site', 'lib'))
        with open(os.path.join(kit, 'k', 'site', 'lib', 'helper.livecodescript'), 'w') as f:
            f.write('script "Helper"')
        errors, warnings, notes = remote_kit.probe(url, kit=os.path.join(kit, 'k'))
        self.assertEqual(len(errors), 1, errors)
        self.assertIn('/private/quote-app.livecodescript can be fetched', errors[0])
        self.assertIn('/app/lib/helper.livecodescript', self.seen)
        errors, warnings, notes = remote_kit.probe(self.serve(site_script=True), kit=os.path.join(kit, 'k'))
        self.assertEqual(len(errors), 1, errors)
        self.assertIn('a script in the site folder', errors[0])

    def test_http_to_another_computer_is_wrong_and_other_schemes_are_refused(self):
        with self.assertRaises(remote_kit.KitError):
            remote_kit.probe('file:///etc/passwd')
        with self.assertRaises(remote_kit.KitError):
            remote_kit.probe('ftp://example.org/remote.lc')
        text = repo_read('tools', 'remote', 'remote_kit.py')
        self.assertIn("(notes if local else errors).append(", text)

    def test_the_check_of_an_open_server_reads_a_call_before_it_is_refused(self):
        # a build of Windows, 27 December 2026: the refusal came before the
        # call was read, the connection was closed on it, and the probe met
        # a reset in place of the answer
        folder = tempfile.mkdtemp(prefix='oxt-remote-open-')
        self.addCleanup(shutil.rmtree, folder, True)
        httpd = remote_check.open_server(folder)
        self.addCleanup(httpd.server_close)
        self.addCleanup(httpd.shutdown)
        with socket.create_connection(httpd.server_address, timeout=20) as s:
            s.sendall(b'POST /site/remote.lc HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Length: 2\r\n\r\n')
            self.assertEqual(select.select([s], [], [], 0.5)[0], [], 'the call is refused before it was read')
            s.sendall(b'{}')
            answer = b''.join(iter(lambda: s.recv(65536), b''))
        self.assertTrue(answer.startswith(b'HTTP/1.0 501 '), answer[:80])

    def test_the_check_finds_an_open_server(self):
        work = tempfile.mkdtemp(prefix='oxt-remote-open-')
        self.addCleanup(shutil.rmtree, work, True)
        results = remote_check.Results(lambda line: None)
        remote_check.check_probe_finds(results, work, REPO)
        self.assertEqual((len(results.rows), [row for row in results.rows if not row[1]]), (3, []))

    def test_the_check_runs_it_for_every_server(self):
        text = repo_read('tools', 'ci', 'remote_check.py')
        for line in ('        check_probe(port, results, kit)', '        check_probe(apache.port, under, kit)',
                     '        check_probe(nginx.port, under, kit)', '        check_probe_finds(results, work, args.repo)'):
            self.assertIn(line, text)


class CheckLog(unittest.TestCase):
    def test_a_line_the_console_cannot_show_does_not_end_the_check(self):
        # Windows' console is cp1252; a guard case's file name is not
        text = repo_read('tools', 'ci', 'remote_check.py')
        log = text[text.index('    def log(line):'):text.index('    work = os.path.realpath(args.work')]
        self.assertIn("print(line.encode(encoding, 'replace').decode(encoding, 'replace'))", log)
        r = subprocess.run([sys.executable, '-c',
                            "import sys; e = sys.stdout.encoding; "
                            "print('with accents \\ufffd \\u4fa1'.encode(e, 'replace').decode(e, 'replace'))"],
                           env=dict(os.environ, PYTHONIOENCODING='cp1252'), stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        self.assertEqual((r.returncode, r.stdout.strip()), (0, b'with accents ? ?'), r.stderr)


class DeployStack(unittest.TestCase):
    """tools/remote/ide/remote-deploy.livecodescript, the IDE's Deploy to Server."""

    def setUp(self):
        self.text = read('ide', 'remote-deploy.livecodescript')
        self.code = '\n'.join(code_lines(self.text))

    def test_the_list_of_handlers_is_whole_rows_tall(self):
        build = self.code[self.code.index('create field "handlers"'):self.code.index('create field "signInLabel"')]
        self.assertIn('brdWholeRows "handlers"', build)
        rows = self.code[self.code.index('command brdWholeRows'):self.code.index('end brdWholeRows')]
        # measured in this system's font, and never taller than it was
        self.assertIn('the formattedHeight of field pField of me', rows)
        self.assertIn('div tRow into tRows', rows)
        # every row the same whole number of pixels, on every system
        self.assertIn('set the fixedLineHeight of field pField of me to true', rows)
        self.assertIn('set the textHeight of field pField of me to tRow', rows)
        # the point the Mac's own look scrolls further, under the engine's own condition
        self.assertIn('tRows * tRow + tTop + brdMacPoint(pField)', rows)
        mac = self.code[self.code.index('function brdMacPoint'):self.code.index('end brdMacPoint')]
        self.assertIn('the platform is "MacOS" and the lookAndFeel is "Appearance Manager"', mac)
        self.assertIn('the borderWidth of field pField of me is 2 then return 1', mac)
        test = repo_read('tools', 'ci', 'remote-check', 'deploy-test.livecodescript')
        self.assertIn('wholeRowsCheck', test)

    def test_roles_and_parameters_follow_the_server_library(self):
        server = repo_read('tools', 'remote', 'server', 'beyond-remote-server.livecodescript')
        # the same most parameters a call takes
        self.assertRegex(server, r'constant kMaxParams = 8\b')
        self.assertIn('constant kMaxParams = 8', self.code)
        # the same kinds of parameter, and the same role names
        spec = self.code[self.code.index('function brdSpecProblem'):self.code.index('end brdSpecProblem')]
        params = server[server.index('command remoteParams'):server.index('end remoteParams')]
        for kind in ('integer', 'number', 'text', 'oneOf', 'boolean', 'array', 'any'):
            self.assertIn('case "%s"' % kind, spec)
            self.assertIn('case "%s"' % kind, params)
        self.assertIn('^role:[A-Za-z0-9_-]+\\z', server)
        self.assertIn('matchText(pRole, "^[A-Za-z0-9_-]+\\z")', self.code)
        # the page says them after what may be called, and the window passes them on
        page = self.code[self.code.index('function brdPage'):self.code.index('end brdPage')]
        self.assertIn('"role:" & tRole', page)
        self.assertIn('"remoteParams"', page)
        self.assertLess(page.index('"remoteParams"'), page.index('"remoteServe"'))
        window = self.code[self.code.index('command brdDeployFromWindow'):self.code.index('end brdDeployFromWindow')]
        self.assertIn('tRoles, tParams', window)
        # and the old way of calling it still works: both are optional
        self.assertIn('command brdDeploy pApp, pKit, pOut, pPublic, pSignedIn, pSignInLimit, pRoles, pParams', self.code)
        test = repo_read('tools', 'ci', 'remote-check', 'deploy-test.livecodescript')
        self.assertIn('deploy parameters: what the server refuses, the window refuses first', test)
        self.assertIn('serverTakes', test)

    def test_a_sign_in_through_the_user_store_counts_as_one(self):
        signs = self.code[self.code.index('function brdSignsIn'):self.code.index('end brdSignsIn')]
        self.assertIn('remote(User)?SignIn', signs)

    def test_it_does_not_hold_the_mark_itself_and_is_given_out_with_the_kit(self):
        self.assertFalse(remote_kit.is_server_only(self.text))
        self.assertIn('return kMarkStart & "server-only"', self.code)
        self.assertEqual(remote_kit.SERVER_ONLY, '-- beyond-remote: server-only')
        self.assertIn('constant kMarkStart = "-- beyond-remote: "', self.code)
        kit = tempfile.mkdtemp(prefix='oxt-remote-deploy-')
        self.addCleanup(shutil.rmtree, kit, True)
        made = remote_kit.make(os.path.join(kit, 'k'), REPO)
        self.assertTrue(os.path.isfile(os.path.join(made, 'ide', 'remote-deploy.livecodescript')))
        self.assertEqual(remote_kit.check(made)[0], [])

    def test_the_application_script_is_read_and_never_run(self):
        # no statement loads, opens or runs anything (the words are in
        # the page it writes, as text), but the two that open the Try Out
        # window, a stack of the kit's own beside this one
        tryout = self.code[self.code.index('command brdTryOut\n'):self.code.index('end brdTryOut\n')]
        self.assertIn('\ngo stack tFile\n', tryout)
        self.assertIn('\ndispatch "brtSetUp" to stack "BeyondRemoteTryOut" with line 1 of field "out" of me, '
                      'line 1 of field "kit" of me\n', tryout)
        own = self.code[self.code.index('function brdTryOutFile'):self.code.index('end brdTryOutFile')]
        self.assertIn('put "remote-tryout.livecodescript" into item -1 of tFolder', own)
        rest = self.code.replace(tryout, '')
        for line in rest.splitlines():
            first = line.strip().split(' ')[0]
            self.assertNotIn(first, ('start', 'insert', 'do', 'dispatch', 'go', 'open', 'call', 'launch'), line)
            self.assertNotIn('value(', line)
            self.assertFalse(re.search(r'\bsend\b', line) and 'tText' not in line, line)
        self.assertIn('put url ("binfile:" & pApp) into tScript', self.code)

    def test_it_writes_nowhere_but_the_folder_given_and_deletes_only_what_it_made(self):
        writes = re.findall(r'into url \("binfile:" & ([A-Za-z]+)', self.code)
        self.assertEqual(sorted(set(writes)), ['pFile', 'pOut', 'pTo', 'tClient', 'tFile'])
        # besides the deployment: the window's own memory of the choices,
        # in the user's settings, and a new script, never over a file
        remember = self.code[self.code.index('command brdRemember'):self.code.index('end brdRemember')]
        self.assertIn('put brdMemoryFile() into tFile', remember)
        self.assertEqual(self.code.count('into url ("binfile:" & tFile)'), 1)
        self.assertIn('into url ("binfile:" & tFile)', remember)
        new = self.code[self.code.index('command brdNewApp'):self.code.index('end brdNewApp')]
        self.assertEqual(self.code.count('into url ("binfile:" & pFile)'), 1)
        self.assertLess(new.index('if there is a file pFile or there is a folder pFile then return'),
                        new.index('into url ("binfile:" & pFile)'))
        memory = self.code[self.code.index('function brdMemoryFile'):self.code.index('end brdMemoryFile')]
        self.assertIn('specialFolderPath("support")', memory)
        self.assertLess(new.index('if there is no file tClient and there is no folder tClient then'),
                        new.index('into url ("binfile:" & tClient)'))
        # the new script's mark is put in when it is written, so no file
        # given out holds it
        template = self.code[self.code.index('function brdTemplate pKind'):self.code.index('end brdTemplate\n', self.code.index('function brdTemplate pKind'))]
        self.assertIn('if pHalf is "server" then replace "@@MARK@@" with brdMark() in tText', template)
        for name in ('simple-server', 'simple-client', 'accounts-server', 'accounts-client'):
            text = read('ide', 'templates', name + '.txt')
            self.assertFalse(remote_kit.is_server_only(text), name)
            self.assertEqual(text.count('@@MARK@@'), 1 if name.endswith('server') else 0, name)
            self.assertTrue(text.startswith('script "@@NAME@@"\n'), name)
        remove = self.code[self.code.index('private command brdRemoveFolder'):self.code.index('end brdRemoveFolder')]
        self.assertIn('repeat for each item tSub in "site,private/state,private,webserver"', remove)
        self.assertNotIn('revDeleteFolder', self.code)
        self.assertNotIn('shell(', self.code)
        # an output folder that held anything is refused before anything is made
        deploy = self.code[self.code.index('private function brdDeployInto'):self.code.index('end brdDeployInto')]
        self.assertLess(deploy.index('must be empty'), deploy.index('create folder (pOut & "/" & tFile)'))

    def test_the_page_it_writes_is_the_samples_shape(self):
        sample = read('sample', 'quote', 'site', 'remote.lc')
        for line in ('set the errorMode to "stderr"', 'start using stack "../private/jsoncodec.livecodescript"',
                     'start using stack "../private/beyond-remote-server.livecodescript"'):
            self.assertIn(line, sample)
        for part in ('"set the errorMode to" && quote & "stderr" & quote',
                     '"start using stack" && quote & "../private/jsoncodec.livecodescript" & quote',
                     '"start using stack" && quote & "../private/beyond-remote-server.livecodescript" & quote',
                     '"remoteApp" && quote & "../private/" & pAppFileName & quote',
                     '"remoteServe" & return & "?>" after tText'):
            self.assertIn(part, self.code)

    def test_the_check_runs_it_and_serves_what_it_wrote(self):
        text = repo_read('tools', 'ci', 'remote_check.py')
        self.assertIn('            check_deploy_stack(engine, args.standalone, work, results, args.repo)', text)
        leg = text[text.index('def check_deploy_stack'):text.index('def run_client')]
        for part in ('remote_kit.check(made)', 'remote_kit.probe(', "'qaSecretFormula', 'qaPrice', 'hiddenTimes', 'remoteSignIn'"):
            self.assertIn(part, leg)
        test = repo_read('tools', 'ci', 'remote-check', 'deploy-test.livecodescript')
        self.assertGreaterEqual(test.count('\n   check "deploy'), 30)


class TryOutStack(unittest.TestCase):
    """tools/remote/ide/remote-tryout.livecodescript: a deployment run on
    this computer, and its handlers called."""

    def setUp(self):
        self.text = read('ide', 'remote-tryout.livecodescript')
        self.code = '\n'.join(code_lines(self.text))

    def test_it_comes_with_the_kit(self):
        kit = tempfile.mkdtemp(prefix='oxt-remote-tryout-')
        self.addCleanup(shutil.rmtree, kit, True)
        made = remote_kit.make(os.path.join(kit, 'k'), REPO)
        self.assertTrue(os.path.isfile(os.path.join(made, 'ide', 'remote-tryout.livecodescript')))
        self.assertEqual(remote_kit.check(made)[0], [])

    def test_it_runs_the_kits_own_server_on_the_loopback_and_a_free_port(self):
        # (read in the whole text: code_lines takes "--" in a string for a comment)
        start = self.text[self.text.index('command brtStart'):self.text.index('end brtStart')]
        self.assertIn('"-u" && brtQuoted(tKit & "/remote_kit.py") && "serve --kit" && brtQuoted(tDeployment)', start)
        self.assertIn('"--engine" && brtQuoted(tEngine) && "--port 0"', start)
        self.assertIn('word 1 of tLine begins with "http://127.0.0.1:"', start)
        # the only process it opens, and it ends it when the window closes
        self.assertEqual(re.findall(r'^\s*open process (\w+)', self.code, re.M), ['tCommand'])
        close = self.code[self.code.index('on closeStack'):self.code.index('end closeStack')]
        self.assertIn('brtStop', close)
        stop = self.code[self.code.index('command brtStop'):self.code.index('end brtStop')]
        self.assertIn('kill process sProcess', stop)

    def test_it_listens_only_where_the_kit_server_does(self):
        kit = read('remote_kit.py')
        self.assertIn("TryOutServer(('127.0.0.1', port)", kit)
        self.assertTrue(issubclass(remote_kit.TryOutServer, http.server.ThreadingHTTPServer))
        self.assertEqual(kit.count('ThreadingHTTPServer(('), 0)

    def test_it_never_runs_what_it_is_sent_or_reads(self):
        for line in self.code.splitlines():
            first = line.strip().split(' ')[0]
            self.assertNotIn(first, ('do', 'insert'), line)
            self.assertNotIn('value(', line)
        # the answer is shown as text
        self.assertIn('put tText into field "answer" of me', self.code)

    def test_a_call_sends_as_many_parameters_as_were_typed(self):
        call = self.code[self.code.index('command brtCall'):self.code.index('end brtCall')]
        for count in range(1, 9):
            self.assertIn(', '.join('tParams[%d]' % i for i in range(1, count + 1)) + '\n', call)
        self.assertIn('if tCount > 8 then', call)

    def test_the_hint_says_how_to_send_a_comma_and_has_room_for_two_lines(self):
        build = self.text[self.text.index('create field "hint"'):self.text.index('create field "answer"')]
        self.assertIn('For a parameter with a comma in it, give a JSON list instead', build)
        self.assertIn('set the dontWrap of field "hint" to false', build)
        self.assertIn('tTop + 52', build)

    def test_recent_calls_and_readable_answers(self):
        build = self.text[self.text.index('create field "hint"'):self.text.index('create field "answer"')]
        self.assertIn('create button "recent"', build)
        self.assertIn('set the menuMode of button "recentMenu" to "popup"', build)
        call = self.text[self.text.index('command brtCall pHandler'):self.text.index('end brtCall')]
        # remembered only once the call is sent, so nothing refused is
        self.assertGreater(call.index('brtRemember pHandler, pParams'), call.index('remoteCallAsync pHandler, "brtAnswered", the long id of me\n'))
        answered = self.text[self.text.index('on brtAnswered'):self.text.index('end brtAnswered')]
        self.assertIn('brtPretty(jsonEncode(pValue))', answered)
        menu = self.text[self.text.index('private function brtRecentMenu'):self.text.index('end brtRecentMenu')]
        self.assertIn('replace "/" with "//" in tText', menu)
        self.assertIn('replace "&" with "&&" in tText', menu)
        test = repo_read('tools', 'ci', 'remote-check', 'tryout-test.livecodescript')
        for name in ('tryout recent: a call made again comes first, and once', 'tryout pretty:', 'tryout script line:'):
            self.assertIn(name, test)

    def test_the_check_runs_it(self):
        text = repo_read('tools', 'ci', 'remote_check.py')
        self.assertIn('tryout-test.livecodescript', text)
        test = repo_read('tools', 'ci', 'remote-check', 'tryout-test.livecodescript')
        self.assertGreaterEqual(test.count('\n   check "tryout'), 10)


class UsersStack(unittest.TestCase):
    """tools/remote/ide/remote-users.livecodescript: a deployment's users,
    made with its own copy of the server library."""

    def setUp(self):
        self.text = read('ide', 'remote-users.livecodescript')
        self.code = '\n'.join(code_lines(self.text))

    def test_it_is_given_out_with_the_kit_and_opened_from_try_out(self):
        self.assertFalse(remote_kit.is_server_only(self.text))
        kit = tempfile.mkdtemp(prefix='oxt-remote-users-')
        self.addCleanup(shutil.rmtree, kit, True)
        made = remote_kit.make(os.path.join(kit, 'k'), REPO)
        self.assertTrue(os.path.isfile(os.path.join(made, 'ide', 'remote-users.livecodescript')))
        tryout = read('ide', 'remote-tryout.livecodescript')
        self.assertIn('put "remote-users.livecodescript" into item -1 of tFile', tryout)
        self.assertIn('dispatch "bruSetUp" to stack "BeyondRemoteUsers"', tryout)

    def test_the_work_is_the_deployments_own_library(self):
        ready = self.code[self.code.index('private function bruReady'):self.code.index('end bruReady')]
        self.assertIn('tFolder & "/private/beyond-remote-server.livecodescript"', ready)
        self.assertIn('"statePath", tState', ready)
        # another copy in use is never thrown out from under its user
        self.assertIn('if kLibrary is among the lines of the stacksInUse then', ready)
        # nothing of the application script is loaded or run
        self.assertNotIn('remoteApp', self.code)
        for word in ('start using', 'send "', 'do '):
            self.assertNotIn(word, self.code)

    def test_a_password_is_asked_twice_and_never_kept(self):
        ask = self.code[self.code.index('private function bruAskPassword'):self.code.index('end bruAskPassword')]
        self.assertEqual(ask.count('ask password'), 2)
        self.assertNotIn('field "password"', self.code)
        remove = self.code[self.code.index('case "remove"'):self.code.index('default', self.code.index('case "remove"'))]
        self.assertIn('answer warning', remove)

    def test_the_check_uses_it_and_signs_in_as_its_users(self):
        test = repo_read('tools', 'ci', 'remote-check', 'deploy-test.livecodescript')
        self.assertIn('usersCheck tOut', test)
        check = repo_read('tools', 'ci', 'remote_check.py')
        self.assertIn("'users: with the role admin, the handler for admins answers'", check)


class Container(unittest.TestCase):
    def setUp(self):
        self.text = read('webserver', 'Dockerfile')
        self.code = '\n'.join(x for x in self.text.splitlines() if not x.lstrip().startswith('#'))

    def test_the_kit_and_a_deployment_carry_it(self):
        text = read('remote_kit.py')
        self.assertEqual(text.count("('tools/remote/webserver/Dockerfile', 'webserver/Dockerfile'),"), 2)

    def test_it_uses_the_kits_own_apache_settings(self):
        self.assertIn('Include /srv/app/webserver/apache-site.conf', self.code)
        self.assertIn('Define BEYOND_SITE   /srv/app/site', self.code)
        self.assertIn('Define BEYOND_ENGINE /opt/oxt-beyond-server', self.code)
        self.assertIn('a2enmod cgi actions', self.code)
        self.assertIn('a2dissite 000-default', self.code)

    def test_private_is_beside_the_site_and_only_the_state_is_the_servers(self):
        self.assertIn('COPY site/ /srv/app/site/', self.code)
        self.assertIn('COPY private/ /srv/app/private/', self.code)
        self.assertIn('chown -R root:root /srv/app /opt/oxt-beyond-server', self.code)
        self.assertIn('chown www-data:www-data /srv/app/private/state', self.code)
        self.assertIn('chmod 700 /srv/app/private/state', self.code)
        # a state folder that came with the deployment is not put into the image
        self.assertLess(self.code.index('rm -rf /srv/app/private/state'), self.code.index('mkdir -p /srv/app/private/state'))
        self.assertIn('VOLUME /srv/app/private/state', self.code)

    def test_the_engines_errors_reach_the_containers_log(self):
        self.assertIn("sed -i 's|^ErrorLog .*|ErrorLog /dev/stderr|' /etc/apache2/apache2.conf", self.code)

    def test_it_says_the_image_holds_the_private_scripts(self):
        self.assertIn('The image holds your private scripts', self.text)
        self.assertIn('127.0.0.1:8080:80', self.text)

    def test_a_refused_request_has_its_body_taken_before_the_answer(self):
        text = '\n'.join(code_lines(read('server', 'beyond-remote-server.livecodescript')))
        serve = text[text.index('command remoteServe'):text.index('end remoteServe')]
        self.assertLess(serve.index('brReadBodyOut'), serve.index('brSend tStatus'))
        out = text[text.index('private command brReadBodyOut'):text.index('end brReadBodyOut')]
        self.assertIn('if sBodyRead is true then exit brReadBodyOut', out)
        self.assertIn('tLength <= 8388608', out)
        # all calls are still counted before the body is read
        self.assertLess(text.index('brOverLimit("all"'), text.index('$_POST_RAW'))

    def test_the_check_has_a_leg_for_the_container(self):
        text = repo_read('tools', 'ci', 'remote_check.py')
        leg = text[text.index('def check_docker'):text.index("NGINX_CONF = ")]
        for line in ('check_protocol(port, under, own_limit=True)', 'check_privacy(port, under, kit, logs)',
                     'check_probe(port, under, kit)', 'check_sessions(port, under)', "run('rmi', '-f', tag)",
                     "'a request refused before its body is read is answered whole'"):
            self.assertIn(line, leg)


class BuiltInClient(unittest.TestCase):
    """The stack client as a script library the IDE loads and a standalone
    can include (extensions/script-libraries/remoteclient)."""

    PUBLIC = ('remoteConnect', 'remoteSignInToken', 'remoteSetSignInToken', 'remoteCall', 'remoteCallAsync',
              'remoteCancel', 'remotePending', 'remoteCallWith', 'remoteHello', 'remoteError',
              'remoteErrorMessage', 'remoteErrorInfo', 'remoteUseConnection', 'remoteConnection',
              'remoteConnections', 'remoteDisconnect', 'remoteSetTimeout', 'remoteTimeout', 'remoteSetRetries',
              'remoteRetries', 'remoteFileParam', 'remoteFileData', 'remoteUpload', 'remoteLinkUrl', 'remoteNewKey', 'remoteCallOnce',
              'remoteCallOnceAsync', 'remoteBatchAdd', 'remoteBatchAddOnce', 'remoteBatchClear', 'remoteBatchSend')

    def setUp(self):
        self.text = repo_read('extensions', 'script-libraries', 'remoteclient', 'remoteclient.livecodescript')

    def test_it_is_named_as_the_build_names_its_package(self):
        self.assertTrue(self.text.startswith('script "com.livecode.library.remoteclient"\n'))

    def test_the_build_the_installer_and_the_package_layout_name_it(self):
        self.assertIn("'script-libraries/remoteclient/remoteclient.livecodescript',",
                      repo_read('extensions', 'extensions.gyp'))
        self.assertIn('rfolder macosx:packaged_extensions/com.livecode.library.remoteclient\n',
                      repo_read('Installer', 'package.txt'))
        sys.path.insert(0, os.path.join(REPO, 'tools', 'oxt'))
        import layout
        self.assertIn('com.livecode.library.remoteclient', layout.REPO_BUILT_EXTENSIONS)
        self.assertEqual(list(layout.REPO_BUILT_EXTENSIONS), sorted(layout.REPO_BUILT_EXTENSIONS))

    def test_the_server_zip_gets_nothing_new(self):
        # the client is for stacks; the server zip's list is pinned elsewhere
        self.assertNotIn('remoteclient', repo_read('tools', 'ci', 'server_check.py'))

    def test_its_public_handlers_are_these_and_no_more(self):
        found = re.findall(r'^(?:command|function|on) (\w+)', self.text, re.M)
        public = [name for name in found if name.startswith('remote')]
        self.assertEqual(sorted(public), sorted(self.PUBLIC))

    def test_every_public_handler_has_its_dictionary_entry_right_above_it(self):
        # the docs parser gives a /** */ block to the next handler it meets
        lines = self.text.split('\n')
        for name in self.PUBLIC:
            at = [i for i, line in enumerate(lines) if re.match(r'(command|function) %s\b' % name, line)]
            self.assertEqual(len(at), 1, name)
            self.assertEqual(lines[at[0] - 1].strip(), '*/', name)
            start = max(i for i in range(at[0]) if lines[i].strip() == '/**')
            block = '\n'.join(lines[start:at[0]])
            self.assertIn('Summary:', block, name)
            self.assertRegex(block, r'Syntax: .*%s' % name, name)
            self.assertEqual(block.count('/**'), 1, name)
            # each parameter of the handler is described, by its own name
            params = [w.strip() for w in lines[at[0]].split(None, 2)[2:] and lines[at[0]].split(None, 2)[2].split(',')]
            for param in params:
                self.assertRegex(block, r'(?m)^%s( \(\w+\))?:' % re.escape(param), '%s %s' % (name, param))

    def test_every_parameter_in_a_syntax_line_is_described(self):
        # tests/lcs/docs/validate-dictionary refuses a <pName> of a Syntax
        # line that the Parameters do not describe (the Linux build of
        # 7e80e194 failed on remoteCall's <pParam2>), and the other way round
        blocks = re.findall(r'/\*\*\n(.*?)\*/', self.text, re.S)
        self.assertEqual(len(blocks), 32)
        for block in blocks[1:]:
            syntax = re.search(r'^Syntax: (.*)$', block, re.M).group(1)
            in_syntax = set(re.findall(r'<(\w+)>', syntax))
            described = set(re.findall(r'^(p[A-Z]\w*)(?: \(\w+\))?:', block, re.M))
            self.assertEqual(in_syntax, described, syntax)

    def test_the_library_has_its_own_entry_first(self):
        first = self.text[self.text.index('/**'):]
        first = first[:first.index('*/')]
        self.assertIn('Title: Remote Client Library', first)
        self.assertIn('Type: library', first)
        self.assertNotIn('Seth', self.text)

    def test_its_own_tests_call_every_public_handler(self):
        tests = repo_read('extensions', 'script-libraries', 'remoteclient', 'tests', 'remoteclient.livecodescript')
        self.assertTrue(tests.startswith('script "TestRemoteClientLibrary"\n'))
        code = '\n'.join(code_lines(tests))
        for name in self.PUBLIC:
            self.assertRegex(code, r'\b%s\b' % name, name)
        self.assertGreaterEqual(len(re.findall(r'^on Test(?!Setup|TearDown)\w+', tests, re.M)), 8)

    def test_the_kit_carries_this_file(self):
        for table in (remote_kit.SAMPLE, remote_kit.LIBRARIES):
            sources = [source for source, place in table if place == 'client/beyond-remote-client.livecodescript']
            self.assertEqual(sources, ['extensions/script-libraries/remoteclient/remoteclient.livecodescript'])
        self.assertFalse(os.path.exists(os.path.join(REMOTE, 'client', 'beyond-remote-client.livecodescript')))

    def test_the_sample_and_the_checks_ask_for_it_by_its_new_name(self):
        for parts in (('tools', 'remote', 'sample', 'quote', 'client', 'quote-desk.livecodescript'),
                      ('tools', 'ci', 'remote-check', 'client-test.livecodescript'),
                      ('tools', 'ci', 'remote-check', 'desk-test.livecodescript')):
            self.assertNotIn('"BeyondRemoteClient"', repo_read(*parts), parts[-1])
        self.assertIn('"com.livecode.library.remoteclient" is among the lines of the stacksInUse',
                      repo_read('tools', 'ci', 'remote-check', 'desk-test.livecodescript'))
        self.assertIn('/extensions/script-libraries/remoteclient/remoteclient.livecodescript',
                      repo_read('tools', 'ci', 'remote-check', 'client-test.livecodescript'))


class KitZip(unittest.TestCase):
    """remote_kit.py pack: the kit for someone without a checkout."""

    def setUp(self):
        self.work = tempfile.mkdtemp(prefix='oxt-remote-pack-')
        self.addCleanup(shutil.rmtree, self.work, True)

    def test_the_same_sources_give_the_same_bytes(self):
        first = os.path.join(self.work, 'a.zip')
        second = os.path.join(self.work, 'b.zip')
        remote_kit.pack(first)
        remote_kit.pack(second)
        with open(first, 'rb') as a, open(second, 'rb') as b:
            self.assertEqual(a.read(), b.read())

    def test_what_is_in_it(self):
        import zipfile
        out = os.path.join(self.work, 'kit.zip')
        names = remote_kit.pack(out)
        with zipfile.ZipFile(out) as z:
            inside = z.namelist()
            self.assertIsNone(z.testzip())
            z.extractall(os.path.join(self.work, 'x'))
        self.assertTrue(all(name.startswith('beyond-remote-kit/') for name in inside))
        self.assertEqual(sorted(inside), sorted(['beyond-remote-kit/private/state/'] +
                                                ['beyond-remote-kit/' + name for name in names]))
        for name in ('README.md', 'remote_kit.py', 'ide/remote-deploy.livecodescript', 'ide/remote-tryout.livecodescript',
                     'ide/remote-users.livecodescript', 'private/beyond-remote-server.livecodescript', 'site/beyond-remote.js',
                     'site/beyond-remote.LICENSE.txt', 'client/beyond-remote-client.livecodescript',
                     'webserver/apache-site.conf', 'webserver/nginx-site.conf', 'webserver/caddy-site.conf',
                     'webserver/iis-web.config', 'webserver/Dockerfile'):
            self.assertIn(name, names)
        # unzipped, it is a deployment the kit's check passes, with the
        # state folder there and empty
        kit = os.path.join(self.work, 'x', 'beyond-remote-kit')
        self.assertEqual(os.listdir(os.path.join(kit, 'private', 'state')), [])
        # (Python's unzip leaves the folder's mode behind, as some unzip
        # tools do, and the check then says so)
        if os.name != 'nt':
            errors, warnings = remote_kit.check(kit)
            self.assertEqual(len(errors), 1)
            self.assertIn('private/state can be read by other users', errors[0])
            os.chmod(os.path.join(kit, 'private', 'state'), 0o700)
        errors, warnings = remote_kit.check(kit)
        self.assertEqual(errors, [])
        # and the tool in it is this tool
        with open(os.path.join(kit, 'remote_kit.py'), encoding='utf-8') as f:
            self.assertEqual(f.read(), read('remote_kit.py'))

    def test_the_licences_go_with_it(self):
        # the GPL's section 4 has a copy of it go with every copy of the
        # program, and most of the kit is under it
        import zipfile
        out = os.path.join(self.work, 'kit.zip')
        names = remote_kit.pack(out)
        with zipfile.ZipFile(out) as z:
            kit = dict((name, z.read('beyond-remote-kit/' + name)) for name in names)
        for name in ('LICENSE', 'LICENSE-EXCEPTION.md', 'ADDITIONAL-TERMS.md'):
            self.assertIn(name, names)
            with open(os.path.join(REPO, name), 'rb') as f:
                self.assertEqual(kit[name], f.read(), name)
        self.assertIn(b'GNU GENERAL PUBLIC LICENSE', kit['LICENSE'][:200])
        # a file that says MIT has that licence in its folder, under the
        # name it has there; any other is under the one at the top, as
        # the README says
        mit = set(name for name, data in kit.items() if b'SPDX-License-Identifier: MIT' in data[:4000])
        self.assertGreaterEqual(set(name.split('/')[0] for name in mit), {'site', 'web-client', 'python-client'})
        for name in sorted(mit):
            folder = name.rsplit('/', 1)[0]
            beside = [n for n in kit if n.rsplit('/', 1)[0] == folder and 'LICENSE' in n]
            self.assertTrue(beside, '%s is MIT, and its folder has no licence' % name)
            self.assertTrue(kit[beside[0]].startswith(b'MIT License'), name)
        readme = kit['README.md'].decode('utf-8')
        self.assertIn('`LICENSE-EXCEPTION.md` and `ADDITIONAL-TERMS.md`', readme)

    def test_it_writes_over_nothing(self):
        out = os.path.join(self.work, 'kit.zip')
        with open(out, 'w') as f:
            f.write('mine')
        with self.assertRaises(remote_kit.KitError):
            remote_kit.pack(out)
        with open(out) as f:
            self.assertEqual(f.read(), 'mine')

    def test_a_kit_that_fails_its_check_is_not_packed(self):
        saved = remote_kit.check
        remote_kit.check = lambda kit: (['site/secret.livecodescript: a script in the site folder'], [])
        try:
            with self.assertRaises(remote_kit.KitError):
                remote_kit.pack(os.path.join(self.work, 'bad.zip'))
        finally:
            remote_kit.check = saved
        self.assertFalse(os.path.exists(os.path.join(self.work, 'bad.zip')))

    def test_the_deploy_window_finds_the_kit_it_sits_in(self):
        text = read('ide', 'remote-deploy.livecodescript')
        build = text[text.index('command brdBuild'):text.index('end brdBuild')]
        self.assertIn('put brdOwnKit() into field "kit"', build)
        own = text[text.index('function brdOwnKit'):text.index('end brdOwnKit')]
        self.assertIn('item -2 of tFolder is not "ide"', own)
        self.assertIn('/private/beyond-remote-server.livecodescript', own)

    def test_ci_packs_the_zip_for_the_nightly_and_no_release(self):
        # (seth's choice, 2026-12-15: the nightly carries it, and a release
        # does not while the kit is experimental; test_nightly.py holds the
        # nightly's half)
        linux = repo_read('.github', 'workflows', 'build-linux.yml')
        self.assertIn('remote_kit.py pack --out "$RUNNER_TEMP/remote-kit/$zip"', linux)
        self.assertIn('name: OXT-Beyond-Remote-Kit\n', linux)
        for name in os.listdir(os.path.join(REPO, '.github', 'workflows')):
            if 'release' in name:
                self.assertNotIn('Remote-Kit', repo_read('.github', 'workflows', name), name)
                self.assertNotIn('remote-kit', repo_read('.github', 'workflows', name), name)
        self.assertNotIn('remote-kit', repo_read('tools', 'ci', 'release_assets.py'))


class DeployInTheIDE(unittest.TestCase):
    """File > Deploy to Server (Experimental)...: the menu item, the kit
    the package carries for it in Toolset/remote-kit, and the windows
    opened modeless (seth's choice, 2026-12-15)."""

    ITEM = 'Deploy to Server (Experimental)...'

    def setUp(self):
        self.menubar = repo_read('ide', 'Toolset', 'palettes', 'menubar', 'revmenubar.livecodescript')

    def handler(self, text, name):
        m = re.search(r'^(?:private )?(?:on|command|function) %s\b.*?^end %s$' % (name, name), text, re.M | re.S)
        self.assertIsNotNone(m, name)
        return m.group(0)

    def test_the_file_menu_has_it_with_the_other_ways_a_stack_leaves_the_ide(self):
        menu = self.handler(self.menubar, 'oxtMenubarFileMenu')
        self.assertIn('put "%s" & return after tFile' % self.ITEM, menu)
        self.assertLess(menu.index('"Save as Standalone Application..."'), menu.index(self.ITEM))
        self.assertLess(menu.index(self.ITEM), menu.index('"Share Stack..."'))
        # a menu item's & and / are not plain text; ( is only at its start
        self.assertNotIn('&', self.ITEM.replace(' & ', ''))
        self.assertNotIn('/', self.ITEM)

    def test_its_pick_opens_the_window_modeless(self):
        pick = self.handler(self.menubar, 'oxtMenubarFileMenuPick')
        self.assertRegex(pick, r'case "Deploy to Server \(Experimental\)\.\.\."\n\s+oxtMenubarDeployToServer\n\s+break')
        opener = self.handler(self.menubar, 'oxtMenubarDeployToServer')
        self.assertIn('put oxtMenubarDeployToServerFile() into tFile', opener)
        self.assertIn('modeless stack tFile', opener)
        self.assertIn('answer error "Deploy to Server is missing from this copy of OXT-Beyond." with "OK"', opener)

    def test_the_window_is_the_package_s_kit_s_else_the_checkout_s(self):
        import package
        where = self.handler(self.menubar, 'oxtMenubarDeployToServerFile')
        self.assertIn('put tToolset & "/remote-kit/ide/remote-deploy.livecodescript" into tFile', where)
        self.assertEqual(package.REMOTE_KIT, 'Toolset/remote-kit/')
        # a checkout: ide/Toolset is two folders below its top
        self.assertIn('put item 1 to -3 of tToolset & "/tools/remote/ide/remote-deploy.livecodescript" into tFile', where)
        self.assertTrue(os.path.isfile(os.path.join(REPO, 'ide', 'Toolset', '..', '..',
                                                    'tools', 'remote', 'ide', 'remote-deploy.livecodescript')))

    def test_the_web_ide_leaves_it_out(self):
        web = repo_read('ide', 'Toolset', 'libraries', 'revwebidelibrary.livecodescript')
        m = re.search(r'case "File"\n(.*?)break', self.handler(web, 'oxtWebIDEMenu'), re.S)
        self.assertIsNotNone(m)
        left_out = ''.join(re.findall(r'"([^"]*)"', '\n'.join(code_lines(m.group(1))))).split(',')
        self.assertIn(self.ITEM, left_out)
        import build_site
        self.assertIn('Toolset/remote-kit', build_site.LEAVE_OUT)
        self.assertTrue(build_site.leave_out('Toolset/remote-kit/ide/remote-deploy.livecodescript'))
        self.assertFalse(build_site.leave_out('Toolset/remote-kitchen.livecodescript'))

    def test_the_package_carries_the_kit_s_zip_s_files(self):
        import package
        files, problems = package.remote_kit_files(REPO)
        self.assertEqual(problems, [])
        self.assertEqual(len(files), len(remote_kit.kit_files()))
        work = tempfile.mkdtemp(prefix='oxt-remote-pack-')
        self.addCleanup(shutil.rmtree, work, True)
        names = remote_kit.pack(os.path.join(work, 'kit.zip'))
        # the zip's files, all of them, and only them (not its empty
        # private/state: the Deploy window makes a deployment's own)
        self.assertEqual(sorted(target[len(package.REMOTE_KIT):] for target, _, _ in files), sorted(names))
        for target, path, source in files:
            self.assertTrue(target.startswith(package.REMOTE_KIT))
            self.assertEqual(os.path.normpath(path), os.path.normpath(os.path.join(REPO, source)))
        places = set(target[len(package.REMOTE_KIT):] for target, _, _ in files)
        # what brdOwnKit looks for, so the window fills in this kit
        for place in ('ide/remote-deploy.livecodescript', 'private/beyond-remote-server.livecodescript',
                      'webserver/apache-site.conf'):
            self.assertIn(place, places)
        # and every file the Deploy window takes from a kit
        deploy = read('ide', 'remote-deploy.livecodescript')
        needed = re.search(r'-- the kit\n\s+repeat for each item tFile in "([^"]+)"', deploy).group(1).split(',')
        self.assertIn('site/.htaccess', needed)
        for place in needed:
            self.assertIn(place, places)

    def test_a_missing_file_of_the_kit_is_a_problem_of_the_package(self):
        import package
        saved = remote_kit.kit_files
        remote_kit.kit_files = lambda: saved() + (('tools/remote/no-such-file.txt', 'x.txt'),)
        try:
            files, problems = package.remote_kit_files(REPO)
        finally:
            remote_kit.kit_files = saved
        self.assertEqual(len(problems), 1)
        self.assertIn('Beyond Remote kit:', problems[0])
        self.assertIn('no-such-file.txt is missing', problems[0])

    def test_the_kit_in_the_package_is_never_taken_for_the_ide_s_own_files(self):
        import layout
        for path in ('Toolset/remote-kit/ide/remote-deploy.livecodescript', 'Toolset/remote-kit/remote_kit.py'):
            self.assertEqual(layout.classify_path(path)[0], layout.BUILD)
        self.assertEqual(layout.classify_path('Toolset/remote-kit/site/.htaccess')[0], layout.JUNK)
        self.assertEqual(layout.classify_path('Toolset/home.livecodescript')[0], layout.IDE)

    def test_the_ci_holds_the_package_s_kit_to_the_zip(self):
        linux = repo_read('.github', 'workflows', 'build-linux.yml')
        self.assertIn('python3 tools/remote/remote_kit.py check --kit "$OXT_ROOT/Toolset/remote-kit"', linux)
        self.assertIn('python3 - "$RUNNER_TEMP/remote-kit/$zip" "$OXT_ROOT/Toolset/remote-kit" <<\'PY\'', linux)

    def test_its_windows_work_modeless_and_open_each_other_so(self):
        for name, opener, other in (('remote-deploy', 'brdTryOut', 'brtSetUp'),
                                    ('remote-tryout', 'brtUsers', 'bruSetUp'),
                                    ('remote-users', None, None)):
            text = read('ide', name + '.livecodescript')
            opened = self.handler(text, 'openStack')
            self.assertIn('the tool is not "browse tool" and the mode of me < 3 and field "status" of me is empty',
                          opened, name)
            if opener:
                body = self.handler(text, opener)
                self.assertRegex(body, r'if the mode of me is 3 then\n\s+modeless stack tFile\n\s+else\n\s+go stack tFile\n\s+end if', name)
                self.assertLess(body.index('modeless stack tFile'), body.index(other))

    def test_the_ui_tour_opens_it_from_the_menu_in_the_package_s_ide(self):
        """The step deploy-to-server of tools/ci/ui-tour.livecodescript,
        run on the package's own IDE in the Linux build's package checks:
        the item picked as a person picks it, the window modeless and
        filled with Toolset/remote-kit, and its buttons working with the
        Pointer tool (a toplevel window's do nothing then)."""
        tour = repo_read('tools', 'ci', 'ui-tour.livecodescript')
        steps = re.search(r'^constant kSteps = "([^"]*)"', tour, re.M).group(1).split(',')
        self.assertEqual(steps.index('deploy-to-server'), steps.index('share-stack') + 1)
        step = self.handler(tour, 'tour_deploy_to_server')
        self.assertIn('choose pointer tool', step)
        self.assertIn('put "revMenuBar" into tMb', step)
        self.assertIn('dispatch "menuPick" to button "File" of group "revMenuBar" of stack tMb with "%s"'
                      % self.ITEM, step)
        self.assertIn('if the mode of stack tWin is not 3 then throw', step)
        self.assertIn('put revIDESpecialFolderPath("Toolset") & "/remote-kit" into tKit', step)
        self.assertIn('click at the loc of button "read" of stack tWin', step)
        self.assertIn('click at the loc of button "tryOut" of stack tWin', step)
        self.assertIn('if the mode of stack "BeyondRemoteTryOut" is not 3 then', step)
        # a click is at the defaultStack's coordinates, and nothing it
        # opened is left behind for the steps after it
        self.assertLess(step.index('set the defaultStack to tWin'), step.index('click at'))
        self.assertIn('repeat for each item tWin in "BeyondRemoteTryOut,BeyondRemoteDeploy"', step)
        self.assertIn('delete stack', step)


class Guide(unittest.TestCase):
    """ide/Documentation/guides/Private Back Ends.md says what the kit does."""

    def setUp(self):
        self.text = repo_read('ide', 'Documentation', 'guides', 'Private Back Ends.md')
        self.flat = ' '.join(self.text.split())

    def test_it_is_a_deployment_guide(self):
        self.assertTrue(self.text.startswith('---\ngroup: deployment\n---\n# Private Back Ends\n'))

    def test_it_says_how_to_deploy_with_htaccess_alone_and_which_engine(self):
        # asked on the forum, 2026-12-14: a host that takes no .conf
        # file, and one that offers an engine of its own
        self.assertIn('### A shared host, with `.htaccess` alone', self.text)
        for words in ('remote_kit.py shared --kit', '`SHARED-HOSTING.txt`', '`lc.cgi`',
                      'The engine is yours to bring.',
                      'it is not checked on LiveCode Community Server 9.6.3 or any other engine'):
            self.assertIn(words, self.flat, words)
        self.assertIn('it is not checked on LiveCode Community Server 9.6.3 or any other engine',
                      ' '.join(read('README.md').split()))
        # and, the same day, a 500 from such a host with nothing to go by
        for text in (self.flat, ' '.join(read('README.md').split())):
            self.assertIn("When the page answers with the host's error page (status 500)", text)
            self.assertIn('`lc.cgi` says in a line what is not in its place', text)

    def test_it_names_only_handlers_that_exist(self):
        server = read('server', 'beyond-remote-server.livecodescript')
        client = repo_read('extensions', 'script-libraries', 'remoteclient', 'remoteclient.livecodescript')
        have = set(re.findall(r'^(?:command|function) (remote\w+)', server + '\n' + client, re.M))
        # (and the calls of the admin screens, which are the library's
        # own calls, not handlers)
        have |= set(re.search(r'(?m)^constant kAdminCalls = "([^"]*)"', server).group(1).split(','))
        named = set(re.findall(r'\bremote[A-Z]\w+', self.text))
        self.assertTrue(named, 'no handler named')
        self.assertEqual(named - have, set())
        for name in ('remoteApp', 'remoteExpose', 'remoteLimit', 'remoteServe', 'remoteFail', 'remoteSignIn',
                     'remoteConnect', 'remoteCall', 'remoteCallAsync', 'remoteError', 'remoteErrorMessage'):
            self.assertIn(name, named)

    def test_its_page_is_the_samples_page(self):
        page = read('sample', 'quote', 'site', 'remote.lc')
        for line in ('set the errorMode to "stderr"', 'start using stack "../private/jsoncodec.livecodescript"',
                     'start using stack "../private/beyond-remote-server.livecodescript"',
                     'remoteApp "../private/quote-app.livecodescript"', 'remoteLimit "signIn", 5, 300', 'remoteServe'):
            self.assertIn(line, page)
            self.assertIn(line, self.text)

    def test_the_mark_and_the_tool_are_as_the_kit_has_them(self):
        self.assertIn('    ' + remote_kit.SERVER_ONLY + '\n', self.text)
        for command in ('check --kit', 'serve --kit', 'probe https://'):
            self.assertIn('python3 remote_kit.py ' + command, self.text)
        self.assertIn('ide/remote-deploy.livecodescript', self.text)
        js = read('client', 'beyond-remote.js')
        self.assertIn("BeyondRemote.connect('remote.lc')", self.text)
        self.assertIn('connect: connect', js)

    def test_it_says_what_does_not_stay_private(self):
        self.assertIn('is under the GPL like any standalone, with its scripts', self.flat)
        self.assertIn('Do **not** send stacks or scripts from the server', self.flat)
        self.assertIn('Ask a lawyer first', self.flat)
        self.assertIn('It is experimental', self.flat)
        self.assertIn('not legal advice', self.flat)

    def test_the_inclusions_are_named_as_the_ide_shows_them(self):
        for parts, title in ((('remoteclient', 'remoteclient.livecodescript'), 'Remote Client Library'),
                             (('jsoncodec', 'jsoncodec.livecodescript'), 'JSON Codec Library')):
            self.assertIn('Title: ' + title, repo_read('extensions', 'script-libraries', *parts))
            self.assertIn('**%s**' % title, self.flat)

    def test_the_buttons_it_names_are_the_windows_own(self):
        labels = set()
        for name in ('remote-deploy', 'remote-tryout', 'remote-users'):
            labels |= set(re.findall(r'set the label of button "\w+"(?: of me)? to "([^"]+)"',
                                     read('ide', name + '.livecodescript')))
        named = set(re.findall(r'\*\*([A-Z][\w -]*\.\.\.)\*\*', self.text))
        for label in ('New...', 'Role...', 'Takes...', 'Try it here...', 'Users...', 'Recent calls...'):
            self.assertIn(label, named)
        self.assertEqual(named - labels, set())

    def test_plain_text_only(self):
        self.text.encode('ascii')
        self.assertNotIn('—', self.text)


class ScreenPlayer(unittest.TestCase):
    """tools/remote/player/remote-player.livecodescript: it draws what a
    server describes and runs nothing it is sent. The engine tries it
    (remote_check.py, check_screens); these hold the rules in its text."""

    def setUp(self):
        self.text = read('player', 'remote-player.livecodescript')
        self.lines = code_lines(self.text)
        self.code = '\n'.join(self.lines)

    def test_nothing_in_it_runs_a_text(self):
        # no way from a text to the engine: no do, no value(), no send or
        # dispatch of a name that is not written here, no script set
        self.assertEqual(self.lines[0], 'script "BeyondRemotePlayer"')
        for line in self.lines[1:]:
            words = re.sub(r'"[^"]*"', '""', line)
            self.assertNotRegex(words, r'(?i)\bdo\b', line)
            self.assertNotRegex(words, r'(?i)\bvalue\s*\(', line)
            self.assertNotRegex(words, r'(?i)\b(send|dispatch|call)\b', line)
            self.assertNotRegex(words, r'(?i)\bscript\b', line)
            self.assertNotRegex(words, r'(?i)\bbehavior\b', line)
            self.assertNotRegex(words, r'(?i)\b(htmlText|rtfText|styledText|linkText|imageSource)\b', line)
            self.assertNotRegex(words, r'(?i)\b(launch|open|shell|process|revBrowser|import|export|load|libURL\w*)\b', line)
            self.assertNotRegex(words, r'(?i)\b(insert|start using|go|create stack|clone|copy|paste)\b(?! using stack \(tFolder)', line) \
                if 'start using stack (tFolder' not in line else None
            self.assertNotRegex(words, r'(?i)\burl\b', line)
            self.assertNotRegex(words, r'(?i)\b(delete|rename) (file|folder)\b', line)

    def test_the_only_libraries_it_loads_are_the_two_beside_it(self):
        using = [line.strip() for line in self.lines if 'start using' in line]
        self.assertEqual(using, ['start using stack (tFolder & "/jsoncodec.livecodescript")',
                                 'start using stack (tFolder & "/beyond-remote-client.livecodescript")'])

    def test_every_property_it_sets_is_one_of_these(self):
        allowed = {'defaultStack', 'width', 'height', 'resizable', 'title', 'rect', 'lockText', 'traversalOn',
                   'showBorder', 'opaque', 'dontWrap', 'textStyle', 'autoTab', 'vScrollbar', 'listBehavior',
                   'style', 'label', 'hilite', 'hilitedLine', 'itemDelimiter', 'wholeMatches',
                   'backgroundColor', 'textColor', 'textSize', 'borderColor', 'hiliteColor',
                   'tabStops', 'lockLoc', 'toolTip', 'hiliteBorder'}
        found = set(re.findall(r'\bset the (\w+)', self.code))
        self.assertEqual(found - allowed, set())
        # the player's own look: a colour or a size is one of its constants,
        # never a value of the server's
        for line in self.lines:
            if re.search(r'\bset the (backgroundColor|textColor|textSize|borderColor|hiliteColor) of', line):
                self.assertRegex(line.strip(), r' to k(Paper|Ink|Muted|Bad|Card|Line|Accent|OnAccent|HeadingSize|BodySize|NoteSize)$', line)
        # and a style is one written here, never the server's word
        for line in self.lines:
            if 'set the style of' in line:
                self.assertRegex(line, r'to "(checkbox|standard|radioButton)"$')
            if 'set the textStyle of' in line:
                self.assertTrue(line.strip().endswith('to "bold"'), line)

    def test_what_it_creates_is_a_field_or_a_button(self):
        made = re.findall(r'^\s*create (\w+)', self.code, re.M)
        self.assertTrue(made)
        self.assertEqual(set(made), {'field', 'button', 'image'})

    def test_an_image_is_made_only_of_a_picture_it_checked(self):
        # the data is base64 of a PNG, JPEG or GIF, looked at before any
        # of the screen is drawn; nothing else of the server's goes into
        # an image, and an image is never changed by "set"
        self.assertEqual(re.findall(r'^\s*put (.+) into image (.+)$', self.code, re.M), [('tPicture', 'tName')])
        problem = self.code[self.code.index('private function rpImageProblem'):self.code.index('end rpImageProblem')]
        for mark in ('"PNG"', 'numToByte(216)', '"GIF8"', 'kMaxImageData', 'base64'):
            self.assertIn(mark, problem)
        self.assertIn('which only a new screen can do', self.code)

    def test_a_text_of_the_server_goes_in_with_put(self):
        # into a field, as plain text; never "set the text" of a button
        # (a button's text is a menu) and never a chunk expression built
        # from a name of the server's
        self.assertNotRegex(self.code, r'set the text of button')
        for line in self.lines:
            if re.search(r'\binto field\b', line):
                self.assertRegex(line.strip(), r'^put .+ into field (tName|pName|pField|"rp_status"( of me)?|\("rp_(l|t)_" & tName\))$', line)

    def test_the_kinds_and_keys_are_these(self):
        # (a newer player's kinds and keys are added after the older ones:
        # an older player refuses a screen with any of them whole)
        self.assertIn('constant kTypes = "heading,label,field,area,password,checkbox,list,button,radio,table,image"', self.code)
        self.assertIn('constant kScreenKeys = "screens,title,controls,set,message,errors"', self.code)
        self.assertIn('constant kControlKeys = "type,name,text,label,value,choices,call,send,columns,rows,data,hint,error"', self.code)
        problem = self.code[self.code.index('function rpProblem'):self.code.index('end rpProblem')]
        self.assertIn('is not among the items of kScreenKeys', problem)
        self.assertIn('is not among the items of kControlKeys', problem)
        self.assertIn('is not among the items of kTypes', problem)
        self.assertIn('rpNameOk(tName)', problem)
        self.assertIn('rpCallOk(tControl["call"])', problem)

    def test_a_screen_is_looked_at_whole_before_any_of_it_is_drawn(self):
        show = self.code[self.code.index('command rpShow'):self.code.index('end rpShow')]
        self.assertLess(show.index('rpProblem(pScreen)'), show.index('rpDraw pScreen'))
        self.assertLess(show.index('exit rpShow'), show.index('rpDraw pScreen'))
        self.assertEqual([line.strip() for line in self.lines].count('rpDraw pScreen'), 1)
        # only rpShow draws or sets, and an answer goes nowhere else
        answered = self.code[self.code.index('on rpAnswered'):self.code.index('end rpAnswered')]
        self.assertIn('rpShow pValue', answered)
        self.assertRegex(self.code, r'private command rpDraw\b')
        self.assertRegex(self.code, r'private command rpSet\b')

    def test_names_are_plain_and_never_the_players_own(self):
        self.assertIn('matchText(pName, "^[A-Za-z][A-Za-z0-9_]{0,39}\\z")', self.code)
        self.assertIn('return not (pName begins with "rp_")', self.code)
        self.assertIn('matchText(pCall, "^[A-Za-z][A-Za-z0-9_]{0,63}\\z")', self.code)

    def test_an_older_answer_is_not_shown_over_a_newer_question(self):
        answered = self.code[self.code.index('on rpAnswered'):self.code.index('end rpAnswered')]
        self.assertLess(answered.index('if pId is not sAsked then exit rpAnswered'), answered.index('rpShow'))

    def test_a_password_is_never_put_in_a_field(self):
        value = self.code[self.code.index('command rpSetValue'):self.code.index('end rpSetValue')]
        part = value[value.index('case "password"'):value.index('case "button"')]
        self.assertNotIn('field', part)
        self.assertIn('put pValue into sControls[pName]["value"]', part)
        self.assertIn('ask password clear', self.code)

    def test_it_says_it_is_open_and_holds_no_mark(self):
        self.assertIn('GNU General Public License v3', self.text)
        self.assertFalse(remote_kit.is_server_only(self.text))
        self.assertIn('It is never script', ' '.join(self.text.split()).replace('-- ', ''))

    def test_the_client_library_is_found_by_calling_it(self):
        # the IDE and a standalone that includes Remote Client Library have
        # it in the back scripts, not among the stacks in use: a test of
        # the stacksInUse sent both stacks looking for a file beside them
        for text in (self.text, read('sample', 'quote', 'client', 'quote-desk.livecodescript')):
            code = '\n'.join(code_lines(text))
            self.assertNotIn('stacksInUse', code)
            self.assertLess(code.index('get remotePending()'),
                            code.index('start using stack (tFolder & "/beyond-remote-client.livecodescript")'))

    def test_it_runs_in_a_web_standalone_as_it_is(self):
        web = repo_read('tools', 'ci', 'remote_web_check.py')
        self.assertIn("PLAYER_SCRIPT = os.path.join(REPO, 'tools', 'remote', 'player', 'remote-player.livecodescript')", web)
        self.assertIn("kind='workers', script=PLAYER_SCRIPT", web)
        sys.path.insert(0, os.path.join(REPO, 'tools', 'ci'))
        import remote_web_check
        driver = repo_read('tools', 'ci', 'remote-check', 'web-player-driver.livecodescript')
        said = [x for x in re.findall(r'^\s*say "([\w-]+)"', driver, re.M) if x != 'refused-']
        loop = re.search(r'repeat for each item tCase in "([^"]*)"', driver).group(1).split(',')
        self.assertEqual(tuple(loop), remote_web_check.PLAYER_HOSTILE)
        self.assertIn('say "refused-" & tCase', driver)
        self.assertEqual(sorted(said + ['refused-' + x for x in loop]),
                         sorted(remote_web_check.PLAYER_CASES + ('run',)))
        # a case that fails, is missing, or is said twice is a problem
        probes = {case: [('ok', '')] for case in remote_web_check.PLAYER_CASES}
        self.assertEqual(remote_web_check.cases_problems(probes, ['0'], remote_web_check.PLAYER_CASES), [])
        del probes['no-scripts']
        probes['markup'] = [('FAIL', 'shown as a link')]
        problems = remote_web_check.cases_problems(probes, ['1'], remote_web_check.PLAYER_CASES)
        self.assertEqual(len(problems), 3)
        # the names looked for in what a browser is given are the sample's own
        app = read('sample', 'screens', 'private', 'screens-app.livecodescript')
        for name in remote_web_check.PLAYER_SECRETS:
            self.assertIn(name, app)
            self.assertNotIn(name, self.text)
            self.assertNotIn(name, driver)
        self.assertIn(remote_web_check.PLAYER_CONTROL, self.text)

    def test_it_opens_when_opened(self):
        # openStack comes to the card: a test of the target against the
        # stack's own name never held, and the sample stack opened empty
        for text in (self.text, read('sample', 'quote', 'client', 'quote-desk.livecodescript')):
            start = text[text.index('on openStack'):text.index('end openStack')]
            self.assertIn('the short name of the owner of the target is not the short name of me', start)
            self.assertNotIn('if the short name of the target is not', start)
        desk = repo_read('tools', 'ci', 'remote-check', 'desk-test.livecodescript')
        self.assertIn('go stack tDesk', desk)
        self.assertIn('go stack kPlayer', repo_read('tools', 'ci', 'remote-check', 'player-test.livecodescript'))


class HandTestPolish(unittest.TestCase):
    """What the hand test of 2026-12-11 found in the kit's windows, held
    in their text (remote_check.py's desk, deploy and player legs try them
    in the engine)."""

    STACKS = (('sample', 'quote', 'client', 'quote-desk.livecodescript'),
              ('player', 'remote-player.livecodescript'),
              ('ide', 'remote-deploy.livecodescript'))

    def handler(self, code, start, end):
        return code[code.index(start):code.index(end, code.index(start))]

    def test_each_window_shows_itself_when_opened(self):
        # File > Open Stack opens a script-only stack hidden, in the
        # Script Editor: each of the three shows its window
        for parts in self.STACKS:
            code = '\n'.join(code_lines(read(*parts)))
            opened = self.handler(code, 'on openStack', 'end openStack')
            self.assertIn('show me', opened, parts[-1])
            self.assertIn('if the left of me < 0 or the top of me < 0 then', opened, parts[-1])

    def test_the_ide_changed_mark_is_taken_off_only_when_the_window_made_it(self):
        for parts in self.STACKS:
            code = '\n'.join(code_lines(read(*parts)))
            opened = self.handler(code, 'on openStack', 'end openStack')
            # what the IDE said before the window did anything
            self.assertRegex(opened, r'put not (revIDEStackIsEdited\(the short name of me\)|rpIdeSaysChanged\(\)) into sUnchanged')
            self.assertIn('put false into sUnchanged', opened)
            field = self.handler(code, 'on openField', 'end openField')
            self.assertIn('NotChanged', field)
            self.assertIn('pass openField', field)
            # the IDE's handler is called only while sUnchanged holds, and
            # inside a try: a standalone has no such handler
            self.assertEqual(code.count('revIDESetUnedited'), 1, parts[-1])
            mark = code[code.rindex('if sUnchanged is not true then exit', 0, code.index('revIDESetUnedited')):
                        code.index('revIDESetUnedited')]
            self.assertIn('try', mark)

    def test_the_desk_password_shows_dots(self):
        code = '\n'.join(code_lines(read('sample', 'quote', 'client', 'quote-desk.livecodescript')))
        self.assertIn('put qdDots(the number of chars of tPass) into field "password" of me', code)
        self.assertIn('numToCodepoint(8226)', code)
        sign_in = self.handler(code, 'command qdSignIn', 'end qdSignIn')
        self.assertIn('qdPassword()', sign_in)
        self.assertNotIn('field "password" of me, ', sign_in.replace('put empty into field "password" of me', ''))
        self.assertIn('put empty into sPassword', sign_in)
        for key in ('keyDown', 'backspaceKey', 'deleteKey', 'pasteKey', 'copyKey', 'cutKey'):
            body = self.handler(code, 'on ' + key, 'end ' + key)
            self.assertIn('if not qdInPassword() then pass ' + key, body)
        # the label ends before the field begins
        label = re.search(r'qdLabel "passwordLabel", "Password", (\d+), \d+, (\d+)', code)
        field = re.search(r'qdField "password", empty, (\d+), \d+, \d+', code)
        self.assertLess(int(label.group(1)) + int(label.group(2)), int(field.group(1)))

    def test_the_player_window_can_be_resized_and_its_fields_follow(self):
        code = '\n'.join(code_lines(read('player', 'remote-player.livecodescript')))
        self.assertNotIn('set the resizable of me to false', code)
        self.assertIn('set the resizable of me to true', code)
        resized = self.handler(code, 'on resizeStack', 'end resizeStack')
        self.assertIn('rpLayout pNewWidth', resized)
        self.assertIn('pass resizeStack', resized)
        draw = self.handler(code, 'private command rpDraw', 'end rpDraw')
        self.assertIn('put max(the width of me, 240) - kEdge into tRight', draw)
        self.assertNotIn('kWidth', draw)

    def test_the_player_list_scrolls_only_when_its_lines_do_not_fit(self):
        code = '\n'.join(code_lines(read('player', 'remote-player.livecodescript')))
        # (the scroll bar comes at the same count of lines as the field's
        # most: eight since the samples were polished, and a list of one
        # choice is one line high)
        self.assertIn('set the vScrollbar of field tName to (the number of lines of tLines > 8)', code)
        self.assertIn('min(max(the number of lines of tLines, 1), 8)', code)
        self.assertIn('kEdge + min(the formattedWidth of button tName + 8, tRight - kEdge)', code)

    def test_the_deploy_window_says_when_nobody_can_sign_in(self):
        code = '\n'.join(code_lines(read('ide', 'remote-deploy.livecodescript')))
        self.assertIn('function brdSignInWarning pApp, pSignedIn', code)
        self.assertIn('get brdSignInWarning(line 1 of field "app" of me, tSignedIn)', code)
        # said, not refused: a script may sign in through a library of its own
        deploy = self.handler(code, 'private function brdDeployInto', 'end brdDeployInto')
        self.assertNotIn('brdSignsIn', deploy)
        test = repo_read('tools', 'ci', 'remote-check', 'deploy-test.livecodescript')
        self.assertIn('deploy sign-in found: a call, not a comment or a text', test)

    def test_the_deploy_window_label_fits_and_its_boxes_scroll_only_when_needed(self):
        code = '\n'.join(code_lines(read('ide', 'remote-deploy.livecodescript')))
        self.assertIn('set the dontWrap of field "signInLabel" to true', code)
        self.assertIn('min(the formattedWidth of field "signInLabel" + 4, kWindowWidth - 200)', code)
        self.assertIn('set the rect of field "signIn" to the right of field "signInLabel" + 6', code)
        fit = self.handler(code, 'command brdFitScroll pField', 'end brdFitScroll')
        self.assertIn('the formattedHeight of field pField of me > the height of field pField of me', fit)
        for handler in ('brdShowHandlers', 'brdRead', 'brdDeployFromWindow'):
            body = self.handler(code, 'command ' + handler, 'end ' + handler)
            self.assertIn('brdFitScroll', body, handler)
        test = repo_read('tools', 'ci', 'remote-check', 'deploy-test.livecodescript')
        self.assertIn('deploy window: the sign-in label is whole and does not touch its field', test)
        self.assertIn('deploy window: a status that fits has no scroll bar', test)

    def test_return_in_a_one_line_field_does_what_its_button_does(self):
        for parts, helper in ((self.STACKS[0], 'qdReturnPresses'),
                              (self.STACKS[1], 'rpReturnPresses'),
                              (self.STACKS[2], 'brdReturnReads')):
            code = '\n'.join(code_lines(read(*parts)))
            for message in ('returnInField', 'enterInField'):
                body = self.handler(code, 'on ' + message, 'end ' + message)
                self.assertIn('if not %s() then pass %s' % (helper, message), body, parts[-1])
        # the player: only a one-line field, never a text area, and only
        # a press the user could make (it runs nothing it is sent)
        code = '\n'.join(code_lines(read(*self.STACKS[1])))
        body = self.handler(code, 'private function rpReturnPresses', 'end rpReturnPresses')
        self.assertIn('sControls[tName]["type"] is not "field"', body)
        self.assertIn('rpPress tLine', body)
        self.assertNotIn(' do ', body)
        tests = {'desk-test': 'desk Return in the quantity asks for the quote',
                 'player-test': 'player Return in a text area presses nothing',
                 'deploy-test': "deploy window: Return in the script's path reads it"}
        for name, check in tests.items():
            self.assertIn(check, repo_read('tools', 'ci', 'remote-check', name + '.livecodescript'))

    def test_the_player_sends_a_second_click_only_after_the_answer(self):
        code = '\n'.join(code_lines(read(*self.STACKS[1])))
        press = self.handler(code, 'command rpPress pName', 'end rpPress')
        self.assertIn('if rpWaiting() and the seconds - sAskedAt < kPatience then', press)
        self.assertIn('put the seconds into sAskedAt', self.handler(code, 'command rpAsk', 'end rpAsk'))
        self.assertIn('player a second click while it waits sends nothing more',
                      repo_read('tools', 'ci', 'remote-check', 'player-test.livecodescript'))

    def test_the_desk_says_what_to_do_when_it_cannot_connect(self):
        code = '\n'.join(code_lines(read(*self.STACKS[0])))
        self.assertIn('qdSay pErrorMessage && "Check the address and choose Connect."', code)

    def test_the_screens_sample_page_says_how_to_open_it(self):
        page = read('sample', 'screens', 'site', 'index.html')
        self.assertIn('client/beyond-remote-player.livecodescript', page)
        self.assertIn('screenStart', page)
        # and every handler remote.lc exposes, the tour's first
        exposed = ','.join(re.findall(r'remoteExpose "([^"]*)"', read('sample', 'screens', 'site', 'remote.lc'))).split(',')
        for name in exposed:
            self.assertIn(name, page)
        self.assertIn('<code>screenWelcome</code> for the shop', page)
        self.assertIn('Choose Run', page.replace('<li>', ''))
        self.assertNotIn('<script', page)

    def test_the_samples_share_one_look(self):
        # the colours the player and the Quote Desk use
        look = {'kPaper': '251,247,241', 'kInk': '24,33,46', 'kMuted': '85,98,117', 'kCard': '255,255,255',
                'kLine': '231,223,211', 'kAccent': '255,122,0', 'kBad': '179,38,30'}
        player = read('player', 'remote-player.livecodescript')
        desk = read('sample', 'quote', 'client', 'quote-desk.livecodescript')
        for name, rgb in look.items():
            for text in (player, desk):
                self.assertIn('constant %s = "%s"' % (name, rgb), text)
        self.assertIn('constant kGood = "10,110,100"', desk)
        # (OXT-Beyond's colours, as the web pages have had since
        # 2026-12-18 and SamplePagesLook holds there: warm paper, ink,
        # the logo's ember under dark words; the blue before went
        # 2026-12-19)
        for text in (player, desk, read('sample', 'notes', 'client', 'notes-pocket.livecodescript')):
            self.assertIn('constant kOnAccent = "26,18,6"', text)
            self.assertNotIn('47,111,237', text)
        css = read('sample-theme.css')
        for hexes in ('--page: #fbf7f1', '--ink: #18212e', '--muted: #556275', '--line: #e7dfd3', '--ember: #ff7a00',
                      '--on-fire: #1a1206', '--good: #0a6e64'):
            self.assertIn(hexes, css)
        # the desk's colours are its constants too
        for line in code_lines(desk):
            if re.search(r'\bset the (backgroundColor|textColor|foregroundColor|borderColor|hiliteColor) of', line):
                self.assertRegex(line.strip(), r' to (k[A-Z]\w*|empty)$', line)

    def test_the_desk_does_without_the_newer_calls(self):
        code = '\n'.join(code_lines(read('sample', 'quote', 'client', 'quote-desk.livecodescript')))
        for handler in ('qdLadderArrived', 'qdAccountArrived'):
            body = self.handler(code, 'on ' + handler, 'end ' + handler)
            self.assertIn('if pErrorCode is "no_such_call" then', body, handler)
        self.assertIn('if the cUser of me is empty or the cHasSaving of me is not true then exit qdSaveQuote', code)
        test = repo_read('tools', 'ci', 'remote-check', 'desk-test.livecodescript')
        for check in ('desk (older server) the ladder says it is missing, politely', 'desk a quote is saved on the server',
                      'desk a saved quote is forgotten', 'desk the round trip is shown'):
            self.assertIn(check, test)
        # the calls it names are the ones it makes, and the note says them
        calls = set(re.findall(r'remoteCallAsync "(\w+)"', code)) - {'remote.hello'}
        calls |= set(re.findall(r'put "(\w+)" into tCall', code))
        named = re.search(r'constant kCalls = "([^"]*)"', code).group(1).split(', ')
        self.assertEqual(calls, set(named))
        self.assertIn('& kCalls &', code)


class ReviewFindings(unittest.TestCase):
    """What a security review of 2026-12-11 found, each held here or in
    tools/ci/remote_check.py (the engine's side)."""

    def setUp(self):
        self.work = tempfile.mkdtemp(prefix='kit-review-')

    def tearDown(self):
        shutil.rmtree(self.work, ignore_errors=True)

    @unittest.skipIf(os.name == 'nt', 'links to folders')
    def test_a_folder_of_the_site_that_is_a_link_out_of_it_is_refused(self):
        kit = remote_kit.make(os.path.join(self.work, 'kit'), REPO)
        errors, warnings = remote_kit.check(kit)
        self.assertEqual(errors, [])
        os.symlink(os.path.join('..', 'private'), os.path.join(kit, 'site', 'assets'))
        errors, warnings = remote_kit.check(kit)
        self.assertTrue(any('site/assets is a link to the folder' in e for e in errors), errors)

    @unittest.skipIf(os.name == 'nt', 'links to folders')
    def test_a_folder_link_that_stays_in_the_site_is_let_be(self):
        kit = remote_kit.make(os.path.join(self.work, 'kit'), REPO)
        os.mkdir(os.path.join(kit, 'site', 'pictures'))
        os.symlink('pictures', os.path.join(kit, 'site', 'images'))
        errors, warnings = remote_kit.check(kit)
        self.assertEqual(errors, [])

    def test_the_web_servers_refuse_every_kind_of_script_the_kit_knows_in_any_case(self):
        kinds = [k[1:] for k in remote_kit.SCRIPT_SUFFIXES]
        apache = repo_read('tools', 'remote', 'webserver', 'apache-site.conf')
        nginx = repo_read('tools', 'remote', 'webserver', 'nginx-site.conf')
        pages = [repo_read('tools', 'remote', 'sample', name, 'site', '.htaccess') for name in ('quote', 'screens')]
        for text in [apache] + pages:
            rule = re.search(r'<FilesMatch "\(\?i\)\\\.\(([a-z|]+)\)\$">', text)
            self.assertTrue(rule, text[:200])
            self.assertEqual(sorted(rule.group(1).split('|')), sorted(kinds))
        rule = re.search(r'location ~\* \\\.\(([a-z|]+)\)\$ \{ return 403; \}', nginx)
        self.assertTrue(rule)
        self.assertEqual(sorted(rule.group(1).split('|')), sorted(kinds))
        caddy = repo_read('tools', 'remote', 'webserver', 'caddy-site.conf')
        rule = re.search(r'@beyond_refused path_regexp \(\?i\)\(\\\.\(([a-z|]+)\)\$', caddy)
        self.assertTrue(rule)
        self.assertEqual(sorted(rule.group(1).split('|')), sorted(kinds))
        iis = repo_read('tools', 'remote', 'webserver', 'iis-web.config')
        self.assertEqual(sorted(re.findall(r'<add fileExtension="\.([a-z]+)" allowed="false" />', iis)), sorted(kinds))

    def test_the_web_servers_follow_no_link_out_of_the_site(self):
        self.assertIn('Options -Indexes -FollowSymLinks', repo_read('tools', 'remote', 'webserver', 'apache-site.conf'))
        self.assertIn('disable_symlinks on from=$document_root;', repo_read('tools', 'remote', 'webserver', 'nginx-site.conf'))

    def test_the_container_says_what_a_proxy_does_to_the_limits(self):
        text = repo_read('tools', 'remote', 'webserver', 'Dockerfile')
        self.assertIn('remoteSetOption "clientAddressHeader"', text)

    def test_the_server_reads_a_short_shallow_body_and_names_end_at_their_end(self):
        server = repo_read('tools', 'remote', 'server', 'beyond-remote-server.livecodescript')
        self.assertIn('constant kDefaultRequestBytes = 65536', server)
        self.assertIn('constant kMaxDepth = 32', server)
        self.assertLess(server.index('if brTooDeep(tRaw) then'), server.index('jsonDecodeWithShape(textDecode(tRaw'))
        self.assertIn('put brCountedAs(brClientAddress()) into pWho', server)
        for name in (('tools', 'remote', 'server', 'beyond-remote-server.livecodescript'),
                     ('tools', 'remote', 'player', 'remote-player.livecodescript'),
                     ('tools', 'remote', 'ide', 'remote-deploy.livecodescript'),
                     ('extensions', 'script-libraries', 'remoteclient', 'remoteclient.livecodescript')):
            text = repo_read(*name)
            for pattern in re.findall(r'matchText\([A-Za-z]+, ("\^[^"]*")', text):
                self.assertTrue(pattern.endswith('\\z"'), '%s: %s ends at a line end, not at the end' % (name[-1], pattern))

    def test_the_player_lets_no_server_write_its_own_first_screen(self):
        player = repo_read('tools', 'remote', 'player', 'remote-player.livecodescript')
        self.assertIn('if "controls" is not among the keys of pScreen and sAtStart is true then', player)
        test = repo_read('tools', 'ci', 'remote-check', 'player-test.livecodescript')
        for case in ('set-start', 'kind-list', 'key-list', 'top-key-list', 'name-line'):
            self.assertIn(case, test)
            self.assertIn('case "%s"' % case, repo_read('tools', 'ci', 'remote-check', 'screens-hostile-app.livecodescript'))


class PlayerOnAPhone(unittest.TestCase):
    """A phone's engine keeps no cookies for the client library, so the
    player opens an application there in the mode "token"; on a desktop
    it opens as it did. (That it does is tests/lcs/extensions/libraries
    /remoteplayer.livecodescript's, which the Android emulator runs.)"""

    def test_the_player_connects_with_a_token_on_android_and_ios_only(self):
        player = repo_read('tools', 'remote', 'player', 'remote-player.livecodescript')
        self.assertIn('if pMode is empty and the platform is among the items of "android,iphone" '
                      'then put "token" into pMode', player)
        self.assertEqual(player.count('put "token" into pMode'), 1)

    def test_the_engine_tests_call_a_server_and_hold_the_mode(self):
        test = repo_read('tests', 'lcs', 'extensions', 'libraries', 'remoteplayer.livecodescript')
        self.assertIn('X-Beyond-Remote-Auth: token', test)
        self.assertIn('TestGetEngineRepositoryPath() & "/tools/remote/player/remote-player.livecodescript"', test)
        calls = repo_read('tests', 'lcs', 'extensions', 'libraries', 'remoteclient-calls.livecodescript')
        self.assertIn('TestGetEngineRepositoryPath() & "/extensions/script-libraries/remoteclient/remoteclient.livecodescript"', calls)
        for text in (test, calls):
            self.assertTrue(all(ord(c) < 128 for c in text))


class WebScreenPlayer(unittest.TestCase):
    """beyond-screens.js plays the screens a server describes in a web
    page: MIT, as the web client is, and held to the stack player's rules
    by the same numbers and the same words, so that the two refuse the
    same screens (remote-check/screens-web-test.js runs it against the
    stack player's hostile server)."""

    def setUp(self):
        self.js = read('client', 'beyond-screens.js')
        self.player = read('player', 'remote-player.livecodescript')

    def test_it_is_mit_and_holds_nothing_of_the_gpl_sources(self):
        for text in (self.js, read('client', 'beyond-screens.css')):
            self.assertIn('SPDX-License-Identifier: MIT', text)
            self.assertNotIn('General Public License', text)
            self.assertNotIn('LiveCode', text)
        self.assertTrue(all(ord(c) < 128 for c in self.js))

    def test_it_makes_no_html_and_runs_nothing(self):
        code = re.sub(r'/\*.*?\*/', '', self.js, flags=re.S)
        code = re.sub(r'(?m)//.*$', '', code)
        for word in ('innerHTML', 'outerHTML', 'insertAdjacentHTML', 'document.write', 'eval(', 'Function(', 'setTimeout',
                     'setInterval', '.style', 'href', 'srcdoc', 'action', 'cssText', 'createRange', 'DOMParser',
                     'fetch(', 'XMLHttpRequest', 'localStorage', 'sessionStorage', 'cookie', 'location', 'require(',
                     'import ', 'postMessage', 'open(', 'window.', 'Reflect', '__proto__'):
            self.assertNotIn(word, code, word)
        # an attribute's name is always one of its own, written out here
        names = re.findall(r"setAttribute\(([^,]+),", code)
        self.assertTrue(names)
        for name in names:
            self.assertRegex(name, r"^'(tabindex|novalidate|role|aria-[a-z]+|data-name|data-label|for|scope)'$", name)
        # a picture's address is the one read() writes, from a picture's bytes
        self.assertEqual(re.findall(r'\.src = ([^;]+);', code), ['c.picture'])
        self.assertIn("return { src: 'data:' + kind + ';base64,' + toBase64(bytes) };", code)
        for magic in ("'\\x89PNG\\r\\n\\x1a\\n'", "'\\xff\\xd8\\xff'", "'GIF8'"):
            self.assertIn(magic, code)
        # the element made is one of its own names
        for tag in re.findall(r"make\('([a-z0-9]+)'", code):
            self.assertIn(tag, ('div', 'h1', 'h2', 'p', 'form', 'label', 'input', 'textarea', 'select', 'option', 'button',
                                'fieldset', 'legend', 'span', 'table', 'thead', 'tbody', 'tr', 'th', 'td', 'img'), tag)
        self.assertNotRegex(code, r"make\((?!'|tag|forInput)")
        # every text is a text: put in as textContent or as a value
        self.assertNotRegex(code, r'\.(innerText|outerText|nodeValue|data) =')
        # the only call is a call of the connection given
        self.assertIn('remote.call.apply(remote, [text(call)].concat(params))', code)
        self.assertEqual(code.count('remote.call'), 2)          # (and the check that it is a function)
        css = read('client', 'beyond-screens.css')
        for word in ('url(', '@import', 'expression(', 'behavior'):
            self.assertNotIn(word, css, word)

    def test_its_rules_are_the_stack_players(self):
        def constant(name):
            return re.search(r'(?m)^constant %s = (.*)$' % name, self.player).group(1).strip().strip('"')

        def js_list(name):
            return re.findall(r"'([a-z]+)'", re.search(r'var %s = \[([^\]]*)\];' % name, self.js).group(1))

        def js_number(name):
            return re.search(r'var %s = (\d+);' % name, self.js).group(1)
        self.assertEqual(js_list('TYPES'), constant('kTypes').split(','))
        self.assertEqual(js_list('INPUT_TYPES'), constant('kInputTypes').split(','))
        self.assertEqual(js_list('SCREEN_KEYS'), constant('kScreenKeys').split(','))
        self.assertEqual(js_list('CONTROL_KEYS'), constant('kControlKeys').split(','))
        for js, lc in (('SCREENS', 'kScreens'), ('MAX_CONTROLS', 'kMaxControls'), ('MAX_TEXT', 'kMaxText'),
                       ('MAX_LINE', 'kMaxLine'), ('MAX_CHOICES', 'kMaxChoices'), ('MAX_COLUMNS', 'kMaxColumns'),
                       ('MAX_RADIOS', 'kMaxRadios'), ('MAX_IMAGE_DATA', 'kMaxImageData')):
            self.assertEqual(js_number(js), constant(lc), js)
        self.assertEqual(int(js_number('PATIENCE')), int(constant('kPatience')) * 1000)
        self.assertIn("var NAME = /^[A-Za-z][A-Za-z0-9_]{0,39}$/;", self.js)
        self.assertIn('"^[A-Za-z][A-Za-z0-9_]{0,39}\\z"', self.player)
        self.assertIn("var CALL = /^[A-Za-z][A-Za-z0-9_]{0,63}$/;", self.js)
        self.assertIn('"^[A-Za-z][A-Za-z0-9_]{0,63}\\z"', self.player)
        self.assertIn("t.slice(0, 3).toLowerCase() !== 'rp_'", self.js)
        self.assertIn('not (pName begins with "rp_")', self.player)
        # every refusal of the stack player's is one of this player's, in its words
        said = set(re.findall(r'return "([a-z][^"]*)"', self.player[self.player.index('function rpProblem'):
                                                                     self.player.index('private function rpNameOk')]))
        self.assertGreater(len(said), 20)
        # (but the one that keeps the stack player's own first screen, the
        # server's address and the handler to start with, which a page
        # has no need of: there "set" and "errors" find no control at all)
        said.discard('it puts an error beside a control that is not on the screen:')
        for words in said:
            self.assertTrue(words in self.js, words)

    def test_the_check_runs_it_and_the_kit_carries_it(self):
        check = repo_read('tools', 'ci', 'remote_check.py')
        self.assertIn("os.path.join(HERE, 'remote-check', 'screens-web-test.js')", check)
        test = repo_read('tools', 'ci', 'remote-check', 'screens-web-test.js')
        # every screen the stack player's test sees refused, this one's does
        stack = repo_read('tools', 'ci', 'remote-check', 'player-test.livecodescript')
        refused = set(re.search(r'repeat for each item tCase in "([^"]*)"', stack).group(1).split(','))
        cases = re.search(r"const cases = \(([^;]*)\)\.split\(','\);", test).group(1)
        cases = set(''.join(re.findall(r"'([^']*)'", cases)).split(','))
        self.assertGreater(len(refused), 50)
        self.assertEqual(refused - cases, set())
        for words in ('broken.length === 0', "if (prop === 'src' && !/^data:image",
                      "'a press sends the radio\\'s choice and the table\\'s row'"):
            self.assertIn(words, test, words)
        packed = dict((place, source) for source, place in remote_kit.PACK_EXTRAS)
        for name in ('beyond-screens.js', 'beyond-screens.css'):
            self.assertEqual(packed.get('web-client/' + name), 'tools/remote/client/' + name)
            self.assertIn(('tools/remote/client/' + name, 'site/' + name), remote_kit.LIBRARIES)
            self.assertEqual(remote_kit.PACKED_PLACES['site/' + name], 'web-client/' + name)


class ScreensSample(unittest.TestCase):
    """tools/remote/sample/screens: an application with no front end of its own."""

    def setUp(self):
        self.work = tempfile.mkdtemp(prefix='oxt-remote-screens-')
        self.addCleanup(shutil.rmtree, self.work, True)
        self.app = read('sample', 'screens', 'private', 'screens-app.livecodescript')

    def test_it_is_marked_and_has_no_client_folder(self):
        self.assertTrue(remote_kit.is_server_only(self.app))
        self.assertFalse(os.path.exists(os.path.join(REMOTE, 'sample', 'screens', 'client')))

    def test_it_deploys_and_its_page_names_only_screens(self):
        out = os.path.join(self.work, 'out')
        errors, warnings = remote_kit.deploy(os.path.join(REMOTE, 'sample', 'screens'), out)
        self.assertEqual((errors, warnings), ([], []))
        self.assertFalse(os.path.exists(os.path.join(out, 'client')))
        # its site has the web screen player and nothing of its own but its
        # pages: the player's files are the kit's, put in by deploy
        self.assertEqual(sorted(os.listdir(os.path.join(out, 'site'))),
                         ['.htaccess', 'beyond-remote.LICENSE.txt', 'beyond-remote.js', 'beyond-screens.css', 'beyond-screens.js',
                          'index.html', 'play.html', 'remote.lc'])
        for name in ('beyond-remote.js', 'beyond-screens.js', 'beyond-screens.css'):
            with open(os.path.join(out, 'site', name), 'rb') as f, open(os.path.join(REMOTE, 'client', name), 'rb') as g:
                self.assertEqual(f.read(), g.read(), name)
            self.assertIn('A place holder. "remote_kit.py deploy" puts the', read('sample', 'screens', 'site', name))
        page = read('sample', 'screens', 'site', 'remote.lc')
        exposed = re.findall(r'remoteExpose "([^"]*)"', page)
        # the order form's four as they were, then the shop tour's
        self.assertEqual(exposed[0], 'screenStart,screenQuote,screenDetails,screenBack')
        self.assertEqual(exposed[1:], ['screenWelcome,screenCatalogue,screenOrder,screenPrice,screenReview,screenChange,'
                                       'screenPlace,screenSignInForm,screenSignIn,screenSignOut', 'screenAccount',
                                       'screenShowcase,screenShowcasePrice'])
        self.assertIn('remoteExpose "screenAccount", "signedIn"', page)
        self.assertIn('remoteLimit "screenSignIn", 5, 300', page)
        for name in ','.join(exposed).split(','):
            self.assertRegex(self.app, r'(?m)^function %s\b' % name)
        # every function that is not private is exposed: nothing else is
        public = re.findall(r'(?m)^function (\w+)', self.app)
        self.assertEqual(sorted(public), sorted(','.join(exposed).split(',')))
        # what prices are made of is in private handlers only
        for name in ('saTotal', 'saProblem', 'saForm'):
            self.assertRegex(self.app, r'(?m)^private function %s\b' % name)
        # the web player's page starts only with handlers the page exposes,
        # and with nothing else it is given in its address
        play = read('sample', 'screens', 'site', 'play.html')
        starts = re.search(r"var starts = \[([^\]]*)\];", play).group(1)
        starts = [name.strip().strip("'") for name in starts.split(',')]
        self.assertEqual(starts, ['screenWelcome', 'screenShowcase', 'screenStart'])
        self.assertTrue(set(starts) <= set(','.join(exposed).split(',')))
        self.assertIn('if (starts.indexOf(start) < 0) start = starts[0];', play)
        for words in ('<script src="beyond-remote.js"></script>', '<script src="beyond-screens.js"></script>',
                      '<link rel="stylesheet" href="beyond-screens.css">', "BeyondRemote.connect('remote.lc')"):
            self.assertIn(words, play)
        self.assertIn('href="play.html#screenWelcome"', read('sample', 'screens', 'site', 'index.html'))

    def test_an_older_player_is_sent_the_newer_controls_only_from_the_showcase(self):
        # the order form and the tour answer as before: the newer kinds
        # and keys are in the showcase's handlers alone. One button on
        # the welcome screen leads there, and is a button like any other
        # (asked for on the forum, 2026-12-14: there was no way back);
        # a player from before the showcase says it will not show that
        # screen, and stays where it is
        start = self.app.index('-- What is new in the player')
        end = self.app.index('private function saWelcome')
        showcase, rest = self.app[start:end], self.app[:start] + self.app[end:]
        for new in ('"radio"', '"table"', '"image"', 'saPicture', 'saColumns', 'saRow', 'saHint', '["errors"]', '["hint"]'):
            self.assertIn(new, showcase, new)
            self.assertNotIn(new, rest.replace('field,area,password,checkbox,list,radio,table', ''), new)
        self.assertEqual(rest.count('"screenShowcase"'), 1)
        self.assertIn('saButton tScreen, "showcase", "Design an order (newer controls)", "screenShowcase", "none"', rest)
        # and the quick form leads to the shop
        self.assertIn('put "screenWelcome" into tScreen["controls"][8]["call"]', rest)

    def test_every_kind_and_key_it_sends_is_one_the_player_knows(self):
        player = read('player', 'remote-player.livecodescript')
        kinds = re.search(r'constant kTypes = "([^"]*)"', player).group(1).split(',')
        keys = re.search(r'constant kControlKeys = "([^"]*)"', player).group(1).split(',')
        top = re.search(r'constant kScreenKeys = "([^"]*)"', player).group(1).split(',')
        sent_kinds = set(re.findall(r'put "(\w+)" into tScreen\["controls"\]\[\d+\]\["type"\]', self.app))
        self.assertTrue(sent_kinds)
        # the shop tour's, through its helpers
        tour_kinds = set(re.findall(r'saControl \w+, "(\w+)"', self.app))
        self.assertGreaterEqual(tour_kinds, {'heading', 'label', 'list', 'field', 'area', 'password', 'checkbox', 'button'})
        sent_kinds |= tour_kinds
        self.assertEqual(sent_kinds - set(kinds), set())
        sent_keys = set(re.findall(r'tScreen\["controls"\]\[\d+\]\["(\w+)"\]', self.app))
        sent_keys |= set(re.findall(r'rScreen\["controls"\]\[tIndex\]\["(\w+)"\]', self.app))
        self.assertIn('call', sent_keys)
        self.assertEqual(sent_keys - set(keys), set())
        sent_top = set(re.findall(r'[tr](?:Screen|Answer)\["(\w+)"\]', self.app))
        self.assertEqual(sent_top - set(top), set())

    def test_the_hostile_server_tries_what_the_players_test_asks_for(self):
        hostile = repo_read('tools', 'ci', 'remote-check', 'screens-hostile-app.livecodescript')
        test = repo_read('tools', 'ci', 'remote-check', 'player-test.livecodescript')
        cases = re.search(r'repeat for each item tCase in "([^"]*)"', test).group(1).split(',')
        self.assertGreaterEqual(len(cases), 36)
        self.assertEqual(len(cases), len(set(cases)))
        have = set(re.findall(r'(?m)^\s*case "([^"]*)"', hostile))
        self.assertEqual(set(cases) - have, set())
        # each case of the hostile server is asked for: by the loop, or by name
        for case in have:
            self.assertTrue(case in cases or ('put "%s" into tValues["which"]' % case) in test, case)
        for must in ('script-key', 'behavior-key', 'html-key', 'kind', 'name-quote', 'name-own', 'call-words', 'many',
                     'set-stranger', 'not-a-screen'):
            self.assertIn(must, cases)

    def test_the_check_runs_the_player_against_both(self):
        check = repo_read('tools', 'ci', 'remote_check.py')
        self.assertIn("check_screens(engine, args.standalone, work, results, args.repo, node)", check)
        self.assertIn("player-test.livecodescript", check)
        self.assertIn('remoteExpose "hostile,plain"', check)


class MacCheckout(unittest.TestCase):
    """The Mac test job checks out a few folders only: every file the check
    reads must be in one of them (its first Mac run found none of the
    libraries)."""

    def test_the_mac_job_has_every_file_the_check_reads(self):
        mac = repo_read('.github', 'workflows', 'build-macos.yml')
        step = mac.index('- name: Beyond Remote check')
        start = mac.rindex('sparse-checkout: |', 0, step)
        folders = []
        for line in mac[start:].split('\n')[1:]:
            if not line.strip():
                break
            folders.append(line.strip())
        # (a file of the checkout's top folder, as the licences are, is
        # always there: git's cone mode, which the action uses unless it
        # is told not to, takes those files whatever the folders are)
        self.assertNotIn('sparse-checkout-cone-mode', mac[mac.rindex('actions/checkout@', 0, step):step])
        needed = set(source for source, _ in remote_kit.SAMPLE + remote_kit.LIBRARIES + remote_kit.PACK_EXTRAS)
        folder = os.path.join(REPO, 'tools', 'ci', 'remote-check')
        for name in os.listdir(folder):
            if name.endswith('.livecodescript'):
                with open(os.path.join(folder, name), encoding='utf-8') as f:
                    needed.update(x.lstrip('/') for x in re.findall(r'(?:REMOTE_CHECK_REPO|tRepo) & "(/[^"]+)"', f.read()))
        self.assertGreaterEqual(len(needed), 12)
        for path in sorted(needed):
            self.assertTrue(os.path.isfile(os.path.join(REPO, *path.split('/'))), path)
            self.assertTrue('/' not in path or any(path == f or path.startswith(f + '/') for f in folders),
                            '%s is in none of %s' % (path, folders))


class Workflow(unittest.TestCase):
    def test_the_linux_build_runs_the_check(self):
        with open(os.path.join(REPO, '.github', 'workflows', 'build-linux.yml'), encoding='utf-8') as f:
            text = f.read()
        for part in ('tools/ci/remote_check.py --zip "$SERVER_ZIP"', '--node yes', '--apache yes',
                     '--nginx yes', '--standalone "$standalone"', '--ide-engine "$ide_engine" --memcheck yes --docker yes'):
            self.assertTrue(part in text, 'build-linux.yml has no ' + part)

    def test_the_windows_and_mac_builds_run_the_check(self):
        for name, parts in (
                ('build-windows.yml', ('tools/ci/remote_check.py --zip $env:SERVER_ZIP --node yes --apache no',
                                       'standalone-community.exe', '--ide-engine win-x86_64-bin\\LiveCode-Community.exe',
                                       'remote_check.py failed with exit code')),
                ('build-macos.yml', ('tools/ci/remote_check.py --zip "$RUNNER_TEMP/dist/OXT-Beyond-$VERSION-mac-universal-server.zip"',
                                     '--node yes --apache no --standalone "$standalone" --ide-engine "$ide_engine"',
                                     'test -x "$standalone"', 'test -x "$ide_engine"'))):
            with open(os.path.join(REPO, '.github', 'workflows', name), encoding='utf-8') as f:
                text = f.read()
            for part in parts:
                self.assertTrue(part in text, '%s has no %s' % (name, part))

    def test_the_library_sets_no_umask_on_windows(self):
        # the Windows C library ends the program on a mask with other
        # bits than read and write, so every change goes through the one
        # helper that does nothing there
        with open(os.path.join(REPO, 'tools', 'remote', 'server', 'beyond-remote-server.livecodescript'),
                  encoding='utf-8') as f:
            text = f.read()
        self.assertEqual(text.count('set the umask to 63'), 1)
        helper = text[text.index('private function brPrivateMask'):text.index('end brPrivateMask')]
        self.assertTrue('if the platform is "win32" then return empty' in helper)
        self.assertTrue('set the umask to 63' in helper)


class HandTestFindings(unittest.TestCase):
    """What a run of the hand tests found (2026-12-11), in the kit's text."""

    def test_the_web_sample_does_not_leave_the_password_in_its_box(self):
        page = read('sample', 'quote', 'site', 'index.html')
        sign_in = page[page.index("el('signIn').onclick"):page.index("el('signOut').onclick")]
        self.assertLess(sign_in.index("el('password').value = ''"), sign_in.index("call('signIn'"))

    def test_a_sign_in_that_works_is_taken_out_of_the_count_of_tries(self):
        library = read('server', 'beyond-remote-server.livecodescript')
        sign_in = library[library.index('command remoteSignIn pUser'):library.index('end remoteSignIn')]
        self.assertIn('brTryWorked', sign_in)
        # only a handler's own limit by address is kept to be given back
        self.assertEqual(library.count(', empty, true) into tWait'), 1)
        self.assertIn('"Too many tries; try again in"', library)

    def test_check_warns_of_an_exposed_handler_that_never_returns(self):
        script = ('command quiet pX\n   put pX into tY -- return nothing\nend quiet\n'
                  'function loud\n   return 1\nend loud\n'
                  'on Maybe pX\n   if pX then return 2\nend Maybe\n'
                  'command hidden\n   put 1\nend hidden\n')
        self.assertEqual(remote_kit._handlers_without_return(script, ['quiet', 'loud', 'maybe']), ['quiet'])
        with tempfile.TemporaryDirectory() as tmp:
            kit = os.path.join(tmp, 'kit')
            remote_kit.make(kit, REPO)
            self.assertFalse([w for w in remote_kit.check(kit)[1] if 'never says' in w])
            app = os.path.join(kit, 'private', 'quote-app.livecodescript')
            with open(app, encoding='utf-8') as f:
                text = f.read()
            with open(app, 'w', encoding='utf-8') as f:
                f.write(text.replace('   return true\nend signOut', '   -- return true\nend signOut'))
            errors, warnings = remote_kit.check(kit)
            self.assertEqual(errors, [])
            self.assertEqual([w for w in warnings if 'never says' in w],
                             ['site/remote.lc exposes signOut, which never says "return": a client is answered '
                              'with whatever the engine\'s result held last'])

    def test_signing_out_everywhere_ends_tokens_and_dates_sessions(self):
        library = read('server', 'beyond-remote-server.livecodescript')
        out = library[library.index('command remoteSignOutEverywhere pUser'):library.index('end remoteSignOutEverywhere')]
        self.assertIn('put the milliseconds into url ("binfile:" & tFile)', out)
        self.assertIn('brStateFolder("tokens")', out)
        start = library[library.index('private command brStartSession'):library.index('end brStartSession')]
        self.assertLess(start.index('start session'), start.index('brSignedOutAt($_SESSION[kSessionUser])'))
        # a session from before any such time was kept is not ended by none
        self.assertIn('if tOutAt > 0 and', start)

    def test_a_call_to_no_server_is_said_in_plain_words(self):
        client = repo_read('extensions', 'script-libraries', 'remoteclient', 'remoteclient.livecodescript')
        self.assertIn('brcSetError "network", "The server could not be reached ("', client)


class PolishedSample(unittest.TestCase):
    """The quote sample as a shop front (2026-12-12): what its page and
    its private script must and must not hold. remote_check.py runs both
    on an engine and in a browser."""

    def setUp(self):
        self.page = read('sample', 'quote', 'site', 'index.html')
        self.app = read('sample', 'quote', 'private', 'quote-app.livecodescript')
        self.lc = read('sample', 'quote', 'site', 'remote.lc')

    def test_the_page_holds_nothing_of_the_private_script(self):
        self.assertEqual([w for w in remote_check.SECRETS if w in self.page], [])
        for word in ('kMaxSaved', 'kMaxSavers', 'qaSaved', 'sha1Digest', 'saved/'):
            self.assertFalse(word in self.page, word)

    def test_the_page_is_one_file_that_fetches_from_nowhere_else(self):
        # (the icon and the mark of the samples' look are in the page itself, as data)
        self.assertEqual([a for a in re.findall(r'(?:src|href)="([^"]+)"', self.page) if not a.startswith('data:image/')], ['beyond-remote.js'])
        self.assertEqual(re.findall(r'https?://', self.page), [])
        self.assertNotIn('@import', self.page)
        self.assertNotIn('url(', self.page)

    def test_the_page_keeps_nothing_and_writes_no_answer_as_html(self):
        for word in ('localStorage', 'sessionStorage', 'document.cookie', 'innerHTML', 'outerHTML',
                     'insertAdjacentHTML', 'document.write', 'eval('):
            self.assertFalse(word in self.page, word)

    def test_every_call_of_the_page_is_exposed_and_shown(self):
        exposed = set()
        for names in re.findall(r'^remoteExpose "([^"]+)"', self.lc, re.M):
            exposed.update(names.split(','))
        script = self.page[self.page.index('<script>'):]
        called = set(re.findall(r"\bcall\('(\w+)'", script)) | set(re.findall(r"ask\('(\w+)'\)", script))
        self.assertEqual(called - exposed, set())
        self.assertEqual(exposed - called, set())
        # the page's own list of what it knows is the list of what is exposed
        knows = self.page[self.page.index('<ul class="names mono">'):self.page.index('<ul class="plainlist">')]
        self.assertEqual(set(re.findall(r'<code(?: class="lock")?>(\w+)</code>', knows)), exposed - {'brokenCall'})
        signed = set(self.lc.split('remoteExpose "')[2].split('"')[0].split(','))
        self.assertEqual(set(re.findall(r'<code class="lock">(\w+)</code>', knows)), signed)
        # and nothing is sent but through the handler that shows it
        self.assertEqual(len(re.findall(r'remote\.call\b', script)), 2)
        self.assertEqual(script.count('remote.hello()'), 1)

    def test_the_password_is_shown_as_dots(self):
        shown = self.page[self.page.index('function call(name)'):self.page.index('var began')]
        self.assertIn("name === 'signIn' && i === 1 ?", shown)

    def test_what_is_new_is_for_the_signed_in_but_the_ladder(self):
        self.assertIn('remoteExpose "quoteFor,priceLadder,signIn,brokenCall"', self.lc)
        self.assertIn('remoteExpose "loyaltyQuote,signOut,account,saveQuote,savedQuotes,forgetQuote", "signedIn"', self.lc)
        self.assertIn('remoteLimit "saveQuote", 30, 60', self.lc)

    def test_the_handlers_that_were_there_are_as_they_were(self):
        # (no breaking changes: the calls an older client makes answer as before)
        for text in ('function quoteFor pQuantity, pFinish', 'function signIn pName, pPassword', 'command signOut',
                     'function loyaltyQuote pQuantity, pFinish', 'constant kMargin = 1.37', 'constant kSetup = 42.5',
                     'put qaRound(tQuote["total"] * 0.9) into tQuote["total"]'):
            self.assertIn(text, self.app)

    def test_a_saved_quote_is_priced_by_the_server_and_named_by_nobody(self):
        save = self.app[self.app.index('function saveQuote'):self.app.index('end saveQuote')]
        self.assertIn('put loyaltyQuote(pQuantity, pFinish) into tQuote', save)
        name = self.app[self.app.index('private function qaSavedFile'):self.app.index('end qaSavedFile')]
        self.assertIn('sha1Digest(remoteUser() & return & $_SERVER["REMOTE_ADDR"])', name)
        # no parameter of a call is part of a path
        for handler in re.findall(r'^(?:private )?(?:function|command) (qa\w+)([^\n]*)\n(.*?)^end \1', self.app, re.M | re.S):
            if 'file' in handler[2] or 'folder' in handler[2]:
                for param in re.findall(r'\bp[A-Z]\w*', handler[1]):
                    lines = [l for l in handler[2].split('\n') if param in l and ('"/"' in l or 'file:' in l)]
                    self.assertEqual([l for l in lines if 'put pText into url' not in l], [], handler[0])
        self.assertIn('set the umask to 63', self.app)
        self.assertIn('if the platform is "win32" then exit qaPrivately', self.app)


class NotesSample(unittest.TestCase):
    """The third sample (2026-12-12): an application for many users made
    of the library's users, roles, store and declared parameters.
    remote_check.py's check_notes runs it on an engine, and
    remote-check/notes-browser-test.js its page in a browser."""

    def setUp(self):
        self.page = read('sample', 'notes', 'site', 'index.html')
        self.app = read('sample', 'notes', 'private', 'notes-app.livecodescript')
        self.lc = read('sample', 'notes', 'site', 'remote.lc')
        self.exposed = {}
        for names, access in re.findall(r'^remoteExpose "([^"]+)"(?:, "([^"]+)")?', self.lc, re.M):
            for name in names.split(','):
                self.exposed[name] = access or 'public'

    def test_the_private_script_is_marked_and_the_page_holds_none_of_it(self):
        self.assertTrue(remote_kit.is_server_only(self.app))
        for word in ('kMostUsers', 'kMostNotes', 'kMostNew', 'remoteStore', 'remoteUser', 'remoteMine', 'naNotesOf',
                     'notes.signup', 'NotesApp'):
            self.assertFalse(word in self.page, word)

    def test_the_page_is_one_file_that_fetches_from_nowhere_else(self):
        # (the icon and the mark of the samples' look are in the page itself, as data)
        self.assertEqual([a for a in re.findall(r'(?:src|href)="([^"]+)"', self.page) if not a.startswith('data:image/')], ['beyond-remote.js'])
        self.assertEqual(re.findall(r'https?://', self.page), [])
        self.assertNotIn('@import', self.page)
        self.assertNotIn('url(', self.page)

    def test_the_page_keeps_nothing_and_writes_no_answer_as_html(self):
        for word in ('localStorage', 'sessionStorage', 'document.cookie', 'innerHTML', 'outerHTML',
                     'insertAdjacentHTML', 'document.write', 'eval('):
            self.assertFalse(word in self.page, word)

    def test_every_handler_exposed_is_one_of_the_script_and_the_page_calls_no_other(self):
        handlers = set(re.findall(r'^(?:function|command) (\w+)', self.app, re.M))
        self.assertEqual(set(self.exposed) - handlers, set())
        # (what is not exposed is private in the script too)
        self.assertEqual(handlers - set(self.exposed), set())
        script = self.page[self.page.index('<script>'):]
        called = set(re.findall(r"\bcall\((?:making \? )?'(\w+)'(?: : '(\w+)')?", script))
        called = {name for pair in called for name in pair if name}
        self.assertEqual(called, set(self.exposed))
        self.assertEqual(len(re.findall(r'remote\.call\b', script)), 2)

    def test_who_may_call_what(self):
        self.assertEqual({n for n, a in self.exposed.items() if a == 'public'}, {'signUp', 'signIn', 'forgot', 'resetPassword'})
        self.assertEqual({n for n, a in self.exposed.items() if a == 'role:admin'},
                         {'people', 'setDisabled', 'backup', 'restore'})
        self.assertEqual({a for a in self.exposed.values()}, {'public', 'signedIn', 'role:admin'})

    def test_every_handler_says_what_it_takes(self):
        declared = dict((name, rest) for name, rest in re.findall(r'^remoteParams "(\w+)"(.*)$', self.lc, re.M))
        self.assertEqual(set(declared), set(self.exposed))
        for name, rest in declared.items():
            takes = re.search(r'^(?:function|command) %s\b(.*)$' % name, self.app, re.M).group(1)
            self.assertEqual(len(re.findall(r'"[^"]+"', rest)), len([p for p in takes.split(',') if p.strip()]), name)
        # no text without an end to it
        self.assertEqual(re.findall(r'"text"', self.lc), [])

    def test_every_password_the_page_sends_is_shown_as_dots(self):
        m = re.search(r'var secret = \{([^}]*)\}', self.page)
        secret = dict((name, [int(i) for i in places.split(',')])
                      for name, places in re.findall(r'(\w+): \[([\d, ]+)\]', m.group(1)))
        want = {}
        for name in self.exposed:
            takes = re.search(r'^(?:function|command) %s\b(.*)$' % name, self.app, re.M).group(1)
            places = [i for i, p in enumerate(takes.split(',')) if p.strip() in ('pPassword', 'pOld', 'pNew')]
            if places:
                want[name] = places
        self.assertEqual(secret, want)
        self.assertEqual(sorted(want), ['changePassword', 'closeAccount', 'resetPassword', 'setEmail', 'signIn', 'signUp'])

    def test_the_first_user_is_made_admin_one_at_a_time_and_accounts_are_counted(self):
        m = re.search(r'^function signUp\b.*?^end signUp$', self.app, re.M | re.S).group(0)
        # the account is made first, as one still joining and under no lock
        # of the application's (with the password's hash under it, twelve
        # who signed up at once had a 500 each but three); then, one at a
        # time: is there room still, and is there an admin. Room is
        # counted in the accounts that are in: with the ones still joining
        # counted too, six who came at once to the last two places were
        # each told it was full, or all but one (the Mac run of
        # 2026-12-19 made one of the two). The store
        # remembers that there is one, so a sign-up that failed beside the
        # first cannot leave none, and a deployment from before has its
        # own looked for, a disabled one too (remote_check.py signs twelve
        # up at once, two for one name, and six more with room for two)
        order = ['if the number of lines of remoteUserNames() >= kMostUsers then', 'remoteUserAdd pName, pPassword, "joining"\n',
                 'remoteTooMany("accounts made from"', 'remoteStoreLock "notes.signup", 60',
                 'if the number of lines of tNames > kMostUsers then',
                 'if "joining" is not among the items of tInfo["roles"] then add 1 to tIn',
                 'put tIn >= kMostUsers into tFull',
                 'if not tFull and remoteStoreGet("notes.signup", "admin") is empty then',
                 'if tName is not pName and "admin" is among the items of tInfo["roles"] then',
                 'remoteUserSetRoles pName, "admin"',
                 'if not tFull and "admin" is not among the items of remoteUserRoles(pName) then remoteUserSetRoles pName, empty',
                 'remoteStoreUnlock "notes.signup"',
                 'remoteUserRemove pName\n      remoteFail "full"', 'get remoteUserSignIn(pName, pPassword)']
        flat = m.replace('\r\n', '\n')
        places = [flat.index(words) for words in order]
        self.assertEqual(places, sorted(places))
        self.assertEqual(flat.count('remoteUserSetRoles'), 2)
        # (no account is counted before its own turn: the number of names
        # alone never says that it is full once the account is made)
        self.assertNotIn('remoteUserNames() > kMostUsers into tFull', flat)
        self.assertEqual(flat.count('remoteStoreLock'), flat.count('remoteStoreUnlock'))
        # (nothing fails between the lock and its letting go)
        held = flat[flat.index('remoteStoreLock "notes.signup", 60'):flat.index('remoteStoreUnlock "notes.signup"')]
        self.assertNotIn('remoteFail', held)
        club = read('sample', 'members', 'private', 'members-app.livecodescript').replace('\r\n', '\n')
        club = re.search(r'^function signUp\b.*?^end signUp$', club, re.M | re.S).group(0)
        places = [club.index(words.replace('notes.signup', 'club.signup').replace('kMostUsers', 'kMostMembers')
                             .replace('get remoteUserSignIn(pName, pPassword)', 'remoteUserSignIn(pName, pPassword)'))
                  for words in order]
        self.assertEqual(places, sorted(places))
        self.assertIn('remoteTooMany("accounts made from" && remoteAddress(), kMostNew, kNewSeconds)', m)
        self.assertIn('remoteLimit "signIn", 5, 300', self.lc)

    def test_a_note_is_reached_through_its_owner_alone(self):
        # every store the script names is the caller's own, but where an
        # admin counts (a closed account's notes are removed by the
        # library, with the user: Accounts below)
        used = re.findall(r'remoteStore(?:Keys|Get|Add|Delete|Put|All|Has)\((.*)$|remoteStoreDelete (.*)$', self.app, re.M)
        self.assertEqual([u for u in re.findall(r'remoteStoreFor\("notes", (\w+)\)', self.app)], ['tName', 'pUser'])
        for name in ('notes', 'addNote', 'deleteNote', 'whoAmI'):
            body = re.search(r'^function %s\b.*?^end %s$' % (name, name), self.app, re.M | re.S).group(0)
            self.assertNotIn('remoteStoreFor', body, name)
            self.assertTrue('remoteMine("notes")' in body or 'naNotesOf(remoteUser())' in body, name)
        self.assertTrue(used)

    def test_the_kit_deploys_it_and_its_check_passes(self):
        work = tempfile.mkdtemp(prefix='oxt-remote-notes-')
        try:
            out = os.path.join(work, 'out')
            errors, warnings = remote_kit.deploy(os.path.join(REPO, 'tools', 'remote', 'sample', 'notes'), out, REPO)
            self.assertEqual((errors, warnings), ([], []))
            self.assertEqual(sorted(os.listdir(os.path.join(out, 'site'))),
                             ['.htaccess', 'beyond-remote.LICENSE.txt', 'beyond-remote.js', 'index.html', 'remote.lc'])
            with open(os.path.join(out, 'site', 'beyond-remote.js'), encoding='utf-8') as f:
                self.assertEqual(f.read(), read('client', 'beyond-remote.js'))
            # (its app for a phone, with the stack client and JSON Codec;
            # the player is for applications that send screens)
            self.assertEqual(sorted(os.listdir(os.path.join(out, 'client'))),
                             ['beyond-remote-client.livecodescript', 'jsoncodec.livecodescript', 'notes-pocket.livecodescript'])
        finally:
            shutil.rmtree(work, ignore_errors=True)

    def test_the_guides_say_how_to_try_it(self):
        for text in (read('README.md'), repo_read('ide', 'Documentation', 'guides', 'Private Back Ends.md')):
            self.assertIn('remote_kit.py deploy --app tools/remote/sample/notes --out', text)
            self.assertIn('remoteTooMany("accounts made from" && remoteAddress(), 5, 3600)', text)


class BackEndParts(unittest.TestCase):
    """The store, the users and the declared parameters of the server
    library (2026-12-12), in its source. remote_check.py's check_backend
    runs them on an engine."""

    def setUp(self):
        self.text = read('server', 'beyond-remote-server.livecodescript')

    def handler(self, name):
        m = re.search(r'^(?:private )?(?:command|function) %s\b.*?^end %s$' % (name, name), self.text, re.M | re.S)
        self.assertIsNotNone(m, name)
        return m.group(0)

    def test_every_store_handler_an_application_calls_refuses_the_librarys_own_stores(self):
        names = [n for n in re.findall(r'^(?:command|function) (remoteStore\w+|remoteMine)\b', self.text, re.M) if n != 'remoteMine']
        self.assertEqual(sorted(names), ['remoteStoreAdd', 'remoteStoreAll', 'remoteStoreDelete', 'remoteStoreFor', 'remoteStoreGet',
                                         'remoteStoreHas', 'remoteStoreKeys', 'remoteStoreLock', 'remoteStorePut',
                                         'remoteStoreUnlock'])
        for name in names:
            body = self.handler(name)
            first = [l.strip() for l in body.split('\n')[1:] if l.strip() and not l.strip().startswith(('local ', '--'))]
            check = [i for i, l in enumerate(first) if l.startswith('brStoreCheckName pStore, ')]
            use = [i for i, l in enumerate(first) if re.search(r'\bbrStore(Put|Get|Keys|Delete|Lock|Unlock)\b', l)]
            self.assertTrue(check, name)
            self.assertTrue(not use or check[0] < use[0], name)
        self.assertIn('return remoteStoreFor(pStore, tUser)', self.handler('remoteMine'))
        self.assertIn('if pStore begins with "remote." then', self.handler('brStoreCheckName'))
        self.assertIn('constant kUsersStore = "remote.users"', self.text)

    def test_a_driver_that_would_not_load_is_named_in_the_log(self):
        # revDB says "invalid database type" when the driver itself would
        # not load (on macOS, a quarantined download: forum, 2026-12-18);
        # the log line says which file and where the fix is written
        body = self.handler('remoteDb')
        self.assertIn('if tDb contains "invalid database type" then', body)
        self.assertIn('drivers/dbsqlite beside the server engine', body)
        self.assertIn('take the quarantine off the server', body)
        for text in (read('README.md'), repo_read('ide', 'Documentation', 'guides', 'Private Back Ends.md')):
            self.assertIn('xattr -dr com.apple.quarantine /path/to/the/server/folder', ' '.join(text.split()))

    def test_a_store_and_a_key_are_digests_in_a_path_and_nothing_else(self):
        for name in ('brStoreFolder', 'brStoreFile'):
            body = self.handler(name)
            paths = [l.strip() for l in body.split('\n') if '"/"' in l]
            self.assertEqual(len(paths), 1, name)
            self.assertIn('tHex', paths[0])
            self.assertIn('sha1Digest(textEncode(the toLower of p', body)
        self.assertIn('brStateFolder("store")', self.handler('brStoreFolder'))

    def test_a_record_is_written_beside_its_place_and_moved_into_it(self):
        # (brStorePut makes the record's bytes; brStoreWrite, which a
        # restore uses too, puts them in their place)
        self.assertIn('brStoreWrite tFile, tData, pWho', self.handler('brStorePut'))
        body = self.handler('brStoreWrite')
        self.assertLess(body.index('put pData into url ("binfile:" & tTemp)'), body.index('rename file tTemp to pFile'))
        self.assertNotIn('url ("binfile:" & pFile)', body)
        self.assertIn('brPrivateMask()', body)

    def test_locks_are_let_go_when_the_request_ends(self):
        serve = self.handler('remoteServe')
        self.assertLess(serve.index('brHandle tStatus, tBody, tHeaders'), serve.index('brStoreUnlockAll'))
        self.assertLess(serve.index('brStoreUnlockAll'), serve.index('brSend tStatus, tBody, tHeaders'))

    def test_a_password_goes_into_the_store_as_a_hash(self):
        for name in ('remoteUserAdd', 'remoteUserSetPassword'):
            body = self.handler(name)
            self.assertRegex(body, r'put remotePasswordHash\(pPassword\) into (tRecord\["hash"\]|tHash\n)')
            self.assertNotIn('put pPassword into', body)
            self.assertIn('if brWeakPassword(pPassword) then return "weak_password"', body)
        add = self.handler('remoteUserAdd')
        self.assertLess(add.index('put remotePasswordHash(pPassword) into tHash'), add.index('brStoreLock kUsersStore'))
        self.assertIn('put tHash into tRecord["hash"]', add)
        self.assertIn('delete variable tRecord["hash"]', self.handler('remoteUserInfo'))
        # a name there is no user of costs a check too
        check = self.handler('remoteUserCheck')
        self.assertIn('get remotePasswordMatches(pPassword, kNoUserHash)', check)

    def test_a_changed_password_and_a_disabled_or_removed_user_are_signed_out_everywhere(self):
        for name in ('remoteUserSetPassword', 'remoteUserDisable', 'remoteUserRemove'):
            self.assertIn('remoteSignOutEverywhere ', self.handler(name), name)

    def test_a_role_is_asked_after_the_sign_in_and_before_the_handler(self):
        body = self.handler('brOneCall')
        self.assertLess(body.index('put "signedIn" into tAccess'), body.index('if tAccess is "signedIn" and sWantsToken is true then'))
        self.assertLess(body.index('The session token is missing or old.'), body.index('if not remoteHasRole(tRole) then'))
        self.assertLess(body.index('if not remoteHasRole(tRole) then'), body.index('brParamsProblem('))
        self.assertLess(body.index('brParamsProblem('), body.index('dispatch function tCall to stack sAppStack'))

    def test_the_answer_goes_out_as_bytes_made_here(self):
        send = self.handler('brSend')
        # as bytes ("put binary"), which no platform's output encoding
        # changes: sent as text under "ISO-8859-1" they were changed on
        # Windows, whose own encoding is another
        self.assertIn('put binary textEncode(pBody, "UTF-8")', send)
        self.assertNotIn('ISO-8859-1', send)

    def test_a_record_is_written_again_on_windows_and_a_reader_waits_for_its_writer(self):
        put = self.handler('brStoreWrite')
        self.assertIn('repeat with tTry = 1 to 50', put)
        self.assertLess(put.index('delete file pFile'), put.index('if tWhy is empty or the platform is not "win32" then exit repeat'))
        self.assertLess(put.index('if tWhy is empty or the platform is not "win32" then exit repeat'), put.index('wait 20 milliseconds'))
        get = self.handler('brStoreGet')
        # elsewhere a key that is not there is answered at once, as before
        self.assertIn('if the platform is not "win32" then return empty', get)
        self.assertIn('brStoreBeingWritten(tFile)', get)
        self.assertIn('ends with ".new"', self.handler('brStoreBeingWritten'))

    def test_the_readme_and_the_guide_say_what_there_is(self):
        guide = repo_read('ide', 'Documentation', 'guides', 'Private Back Ends.md')
        readme = read('README.md')
        for name in ('remoteStorePut', 'remoteStoreGet', 'remoteStoreKeys', 'remoteStoreAll', 'remoteStoreAdd', 'remoteStoreDelete',
                     'remoteStoreLock', 'remoteStoreUnlock', 'remoteMine', 'remoteStoreFor', 'remoteUserAdd', 'remoteUserSignIn',
                     'remoteUserSetPassword', 'remoteUserDisable', 'remoteUserEnable', 'remoteUserRemove', 'remoteUserSetRoles',
                     'remoteUserRoles', 'remoteUserInfo', 'remoteUserNames', 'remoteUserExists', 'remoteUserCheck',
                     'remoteUserProblem', 'remoteHasRole', 'remoteParams'):
            self.assertIn(name, readme, name)
            self.assertIn(name, guide, name)
            self.assertRegex(self.text, r'(?m)^(command|function) %s\b' % name)


class SharedHost(unittest.TestCase):
    """"remote_kit.py shared": a deployment laid out for a host with a web
    folder, a home folder and no settings of the web server's to change.
    Its lc.cgi is a shell script with the paths written into it, so what
    may be written there is held to a few characters."""

    def setUp(self):
        self.work = tempfile.mkdtemp(prefix='remote-shared-test-')
        self.kit = remote_kit.make(os.path.join(self.work, 'kit'), REPO)
        self.out = os.path.join(self.work, 'out')

    def tearDown(self):
        shutil.rmtree(self.work, ignore_errors=True)

    def lay(self, web='/app', private='/home/you/beyond-remote/app', engine='/home/you/oxt-beyond-server', kit=None):
        return remote_kit.shared(kit or self.kit, self.out, web, private, engine)

    def names(self, part):
        return sorted(name for path, name in remote_kit._files(os.path.join(self.out, part)))

    def test_the_layout(self):
        errors, warnings = self.lay()
        self.assertEqual(errors, [])
        self.assertEqual(self.names('web'),
                         ['.htaccess', 'beyond-remote.LICENSE.txt', 'beyond-remote.js', 'index.html', 'lc.cgi'])
        self.assertEqual(self.names('outside-web'),
                         ['private/beyond-remote-server.livecodescript', 'private/jsoncodec.livecodescript',
                          'private/quote-app.livecodescript', 'site/remote.lc'])
        self.assertTrue(os.path.isfile(os.path.join(self.out, 'SHARED-HOSTING.txt')))

    def test_nothing_of_the_web_folder_is_a_page_or_a_script(self):
        self.lay()
        for name in self.names('web'):
            self.assertFalse(name.lower().endswith(('.lc', '.livecodescript', '.livecode', '.oxtscript')), name)
        # and no line of the private script is in anything that is given out
        private = read(self.out, 'outside-web', 'private', 'quote-app.livecodescript')
        telling = [line.strip() for line in private.split('\n') if len(line.strip()) > 40][:20]
        self.assertTrue(telling)
        for name in self.names('web'):
            text = read(self.out, 'web', *name.split('/'))
            for line in telling:
                self.assertNotIn(line, text, name)

    def test_the_starter_names_each_page_and_nothing_else(self):
        os.makedirs(os.path.join(self.kit, 'site', 'admin'))
        with open(os.path.join(self.kit, 'site', 'admin', 'remote.lc'), 'w', encoding='utf-8') as f:
            f.write(read(self.kit, 'site', 'remote.lc').replace('"../private/', '"../../private/'))
        errors, warnings = self.lay(web='shop/')
        self.assertEqual(errors, [])
        cgi = read(self.out, 'web', 'lc.cgi')
        self.assertTrue(cgi.startswith('#!/bin/sh\n'))
        self.assertIn("BASE='/home/you/beyond-remote/app'\n", cgi)
        self.assertIn("ENGINE='/home/you/oxt-beyond-server'\n", cgi)
        cases = re.findall(r"^  '([^']*)'\) page='([^']*)' ;;$", cgi, re.M)
        self.assertEqual(cases, [('/shop/admin/remote.lc', 'admin/remote.lc'), ('/shop/remote.lc', 'remote.lc')])
        # every other address is answered 404 by the script itself
        self.assertIn("  *) printf 'Status: 404 Not Found", cgi)
        self.assertIn('uri=${REQUEST_URI%%\\?*}', cgi)
        self.assertIn('PATH_TRANSLATED=$BASE/site/$page', cgi)
        # the engine is the only program it starts, by its whole path:
        # by its name, or by the one a zip had before it
        self.assertEqual(re.findall(r'^\s*start (.*)$', cgi, re.M),
                         ['"$ENGINE/ld-compat.so" --library-path "$ENGINE/compat:/lib64:/usr/lib64" "$PROGRAM"',
                          '"$PROGRAM"'])
        self.assertEqual(re.findall(r'^\s*(?:\[ -f "\$PROGRAM" \] \|\| )?PROGRAM=(.*)$', cgi, re.M),
                         ['$ENGINE/oxt-beyond-server', '$ENGINE/livecode-community-server'])
        self.assertIn('  said=$("$@" 2>&1 1>&3)\n', cgi)
        # (and nothing else is run: no command but the shell's own)
        self.assertEqual(re.findall(r'^\s*exec (.*)$', cgi, re.M), ['3>&1', '3>&-'])
        self.assertTrue(os.access(os.path.join(self.out, 'web', 'lc.cgi'), os.X_OK) or os.name == 'nt')
        self.assertNotIn('\r', cgi)
        rules = read(self.out, 'web', '.htaccess')
        self.assertIn('RewriteBase /shop/\n', rules)
        self.assertEqual(re.findall(r'^RewriteRule (\S+) lc\.cgi \[L\]$', rules, re.M),
                         [r'^admin/remote\.lc$', r'^remote\.lc$'])
        self.assertIn(r'<FilesMatch "(?i)\.(livecodescript|oxtscript|livecode|oxtstack|rev|mc|stk|irev)$">', rules)
        # (Apache reads a FilesMatch before it rewrites: .lc in one
        # refused every page. The rule for the rest comes after the pages')
        self.assertNotIn('lc)$">', rules)
        order = re.findall(r'^RewriteRule (.*)$', rules, re.M)
        self.assertEqual(order[-1], r'\.lc$ - [F,NC]')
        self.assertEqual(len(order), 3)
        self.assertIn('Options -Indexes', rules)
        self.assertEqual(self.names('outside-web')[-2:], ['site/admin/remote.lc', 'site/remote.lc'])

    @unittest.skipIf(shutil.which('sh') is None, 'no sh here')
    def test_the_starter_is_a_shell_script_sh_reads(self):
        self.lay()
        p = subprocess.run(['sh', '-n', os.path.join(self.out, 'web', 'lc.cgi')], stderr=subprocess.PIPE)
        self.assertEqual(p.returncode, 0, p.stderr)

    @unittest.skipIf(shutil.which('sh') is None or os.name == 'nt', 'no sh here')
    def test_the_starter_says_what_is_not_in_its_place_and_no_path(self):
        host = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, host, True)
        home, eng = os.path.join(host, 'home'), os.path.join(host, 'eng')
        if not remote_kit._SHARED_SAFE.match(host):
            self.skipTest('the temporary folder has a name "shared" refuses')
        self.lay(private=home, engine=eng)
        cgi = os.path.join(self.out, 'web', 'lc.cgi')
        engine = os.path.join(eng, 'oxt-beyond-server')

        def ask(uri='/app/remote.lc'):
            p = subprocess.run(['sh', cgi], stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60,
                               env={'PATH': os.environ.get('PATH', '/usr/bin:/bin'), 'REQUEST_URI': uri})
            status, headers, body = remote_kit.parse_cgi(p.stdout)
            return status, body.decode(), p

        def stand_in(text, mode=0o755):
            with open(engine, 'wb') as f:
                f.write(text)
            os.chmod(engine, mode)

        def refused(words):
            status, body, p = ask()
            self.assertEqual(status, 500, (words, body, p.stderr))
            self.assertTrue(body.startswith('Beyond Remote, lc.cgi: '), body)
            self.assertIn(words, body)
            self.assertNotIn(host, body)
            self.assertEqual(p.returncode, 0)

        refused('the engine is not in the folder')
        os.makedirs(eng)
        stand_in(b'#!/bin/sh\nprintf "Status: 200 OK\\r\\n\\r\\nran"\n', 0o644)
        if os.geteuid() != 0:
            refused('not executable')
        os.chmod(engine, 0o755)
        refused('the page is not in the folder outside the web folder')
        shutil.copytree(os.path.join(self.out, 'outside-web'), home)
        # in place: the engine's answer is passed on as it is, and its words for the log too
        stand_in(b'#!/bin/sh\nprintf "Status: 200 OK\\r\\n\\r\\nran in $(pwd -P)"; echo "for the log" >&2\n')
        status, body, p = ask()
        self.assertEqual((status, body), (200, 'ran in ' + os.path.realpath(os.path.join(home, 'site'))), p.stderr)
        self.assertEqual(p.stderr.strip(), b'for the log')
        # an engine that ends badly after it answered is not written over
        stand_in(b'#!/bin/sh\nprintf "Status: 200 OK\\r\\n\\r\\nran"; echo "not found (required by" ; exit 3\n')
        status, body, p = ask()
        self.assertEqual((p.returncode, status), (3, 200))
        self.assertNotIn('lc.cgi', body)
        # what the host's loader, or the shell, says of a program it cannot start
        for said, code, words in (
                (b"/x/e: /lib64/libc.so.6: version `GLIBC_2.34' not found (required by /x/e)", 1, 'older than the engine needs'),
                (b'/x/e: error while loading shared libraries: libz.so.1: cannot open shared object file', 127,
                 'a library it needs is not on this host'),
                (b'sh: 1: /x/e: Exec format error', 126, 'not a program this host can run')):
            with open(os.path.join(host, 'said'), 'wb') as f:
                f.write(said + b'\n')
            stand_in(('#!/bin/sh\ncat "%s" >&2\nexit %d\n' % (os.path.join(host, 'said'), code)).encode())
            refused(words)
        # an engine under the name a zip had before the new one runs too,
        # and the new name, when there, is the one run
        stand_in(b'#!/bin/sh\nprintf "Status: 200 OK\\r\\n\\r\\nnew"\n')
        old = os.path.join(eng, 'livecode-community-server')
        with open(old, 'wb') as f:
            f.write(b'#!/bin/sh\nprintf "Status: 200 OK\\r\\n\\r\\nold"\n')
        os.chmod(old, 0o755)
        self.assertEqual(ask()[:2], (200, 'new'))
        os.remove(engine)
        self.assertEqual(ask()[:2], (200, 'old'))
        # the other addresses are still not found, before anything is looked for
        status, body, p = ask('/app/lc.cgi')
        self.assertEqual((status, body), (404, 'Not found.\n'))

    def test_a_path_that_a_shell_would_read_is_refused(self):
        for key, value in (('private', "/home/you/it's"), ('private', '/home/my files/app'), ('engine', '/opt/$(id)'),
                           ('engine', '/opt/a;b'), ('web', '/a b'), ('web', '/a"b'), ('private', '/home/../etc'),
                           ('private', '/home/`id`'), ('engine', '/opt/x\ny')):
            with self.assertRaises(remote_kit.KitError, msg=value):
                self.lay(**{key: value})
            self.assertFalse(os.path.exists(self.out) and os.listdir(self.out), value)

    def test_the_two_paths_on_the_host_are_whole_paths(self):
        for key in ('private', 'engine'):
            with self.assertRaises(remote_kit.KitError):
                self.lay(**{key: 'beyond-remote/app'})

    def test_a_page_with_a_name_a_shell_would_read_is_refused(self):
        shutil.copyfile(os.path.join(self.kit, 'site', 'remote.lc'), os.path.join(self.kit, 'site', "it's.lc"))
        with self.assertRaises(remote_kit.KitError):
            self.lay()
        self.assertFalse(os.path.exists(self.out) and os.listdir(self.out))

    def test_state_is_not_copied(self):
        state = os.path.join(self.kit, 'private', 'state', 'sessions')
        os.makedirs(state, exist_ok=True)
        with open(os.path.join(state, 'someone'), 'w') as f:
            f.write('a session')
        self.lay()
        self.assertFalse(any(name.startswith('private/state') for name in self.names('outside-web')))

    def test_a_deployment_with_something_wrong_is_not_laid_out(self):
        shutil.copyfile(os.path.join(self.kit, 'private', 'quote-app.livecodescript'),
                        os.path.join(self.kit, 'site', 'quote-app.livecodescript'))
        errors, warnings = self.lay()
        self.assertTrue(errors)
        self.assertFalse(os.path.exists(self.out))

    def test_a_folder_with_something_in_it_is_left_alone(self):
        os.makedirs(self.out)
        with open(os.path.join(self.out, 'mine.txt'), 'w') as f:
            f.write('mine')
        with self.assertRaises(remote_kit.KitError):
            self.lay()
        self.assertEqual(os.listdir(self.out), ['mine.txt'])

    def test_the_steps_name_the_places(self):
        self.lay()
        steps = read(self.out, 'SHARED-HOSTING.txt')
        for text in ('/home/you/beyond-remote/app/private/state', '/home/you/oxt-beyond-server/oxt-beyond-server',
                     'mode 700', 'mode 755', 'probe https://YOUR-SITE/app/remote.lc', 'ld-compat.so',
                     'If the page answers with an error (status 500)', '"lc.cgi says why"', 'Unix line ends',
                     '/home/you/beyond-remote/app/private\n', 'starts on glibc 2.28', '/lib/x86_64-linux-gnu',
                     'Copy the files\nthemselves, not the links'):
            self.assertIn(text, steps)

    def test_the_command_line(self):
        code = remote_kit.main(['shared', '--kit', self.kit, '--out', self.out, '--web-path', '/app',
                                '--private-path', '/home/you/br', '--engine-path', '/home/you/engine'])
        self.assertEqual(code, 0)
        self.assertTrue(os.path.isfile(os.path.join(self.out, 'web', 'lc.cgi')))
        self.assertEqual(remote_kit.main(['shared', '--kit', self.kit, '--out', self.out, '--web-path', '/app',
                                          '--private-path', '/home/you/br', '--engine-path', '/home/you/engine']), 2)

    def test_the_check_runs_it(self):
        check = repo_read('tools', 'ci', 'remote_check.py')
        self.assertIn('        check_shared(engine, work, results, args.repo)\n', check)
        self.assertIn('            check_shared_apache(engine, work, results, args.repo, found)\n', check)
        self.assertIn("results._log('SKIP  shared: lc.cgi is a shell script and is not run on Windows (not a pass)')", check)


class Starter(unittest.TestCase):
    """"remote_kit.py new": a small application to start from, and
    "deploy" from the packed kit, for someone with no checkout."""

    def setUp(self):
        self.work = tempfile.mkdtemp(prefix='remote-starter-test-')

    def tearDown(self):
        shutil.rmtree(self.work, ignore_errors=True)

    def test_new_writes_an_application_that_deploys_clean(self):
        app = os.path.join(self.work, 'app')
        script = remote_kit.new(app)
        self.assertEqual(os.path.relpath(script, app).replace(os.sep, '/'), 'private/my-app.livecodescript')
        self.assertEqual(sorted(name for _, name in remote_kit._files(app)),
                         ['private/my-app.livecodescript', 'site/.htaccess', 'site/beyond-remote.js', 'site/index.html', 'site/remote.lc'])
        out = os.path.join(self.work, 'out')
        self.assertEqual(remote_kit.deploy(app, out, REPO), ([], []))
        with open(os.path.join(out, 'site', 'beyond-remote.js'), encoding='utf-8') as f:
            self.assertEqual(f.read(), read('client', 'beyond-remote.js'))

    def test_a_name_goes_into_the_script_its_file_and_the_page(self):
        app = os.path.join(self.work, 'app')
        script = remote_kit.new(app, 'Stock desk 2')
        self.assertEqual(os.path.basename(script), 'stock-desk-2-app.livecodescript')
        with open(script, encoding='utf-8') as f:
            text = f.read()
        self.assertTrue(text.startswith('script "StockDesk2App"\n'))
        self.assertTrue(remote_kit.is_server_only(text))
        with open(os.path.join(app, 'site', 'remote.lc'), encoding='utf-8') as f:
            self.assertIn('remoteApp "../private/stock-desk-2-app.livecodescript"', f.read())
        with open(os.path.join(app, 'site', 'index.html'), encoding='utf-8') as f:
            self.assertIn('<title>Stock desk 2</title>', f.read())

    def test_a_name_that_is_no_name_and_a_folder_in_use_are_refused(self):
        for name in ('', '9 lives', '../x', '$(reboot)', 'x' * 41, '"; rm'):
            with self.assertRaises(remote_kit.KitError, msg=name):
                remote_kit.new(os.path.join(self.work, 'app'), name)
            self.assertFalse(os.path.exists(os.path.join(self.work, 'app')))
        os.makedirs(os.path.join(self.work, 'used', 'x'))
        with self.assertRaises(remote_kit.KitError):
            remote_kit.new(os.path.join(self.work, 'used'))

    def test_every_handler_exposed_is_one_of_the_script_and_declared(self):
        app = read('sample', 'starter', 'private', 'my-app.livecodescript')
        page = read('sample', 'starter', 'site', 'remote.lc')
        html = read('sample', 'starter', 'site', 'index.html')
        exposed = set()
        for names in re.findall(r'^remoteExpose "([^"]+)"', page, re.M):
            exposed.update(names.split(','))
        self.assertEqual(set(re.findall(r'^(?:function|command) (\w+)', app, re.M)), exposed)
        self.assertEqual(set(re.findall(r'^remoteParams "(\w+)"', page, re.M)), exposed)
        called = set(re.findall(r"remote\.call\('(\w+)'", html)) | set(re.findall(r"enter\('(\w+)'\)", html))
        self.assertEqual(called, exposed)
        for word in ('innerHTML', 'eval(', 'document.write'):
            self.assertNotIn(word, html)

    def test_the_packed_kit_makes_and_deploys_one_by_itself(self):
        # in a folder with no checkout near it: the tool finds the
        # starter and the libraries in the kit it sits in
        packed = os.path.join(self.work, 'kit.zip')
        remote_kit.pack(packed, REPO)
        import zipfile
        with zipfile.ZipFile(packed) as z:
            z.extractall(self.work)
        tool = os.path.join(self.work, 'beyond-remote-kit', 'remote_kit.py')
        app, out = os.path.join(self.work, 'app'), os.path.join(self.work, 'out')
        done = subprocess.run([sys.executable, tool, 'new', '--out', app, '--name', 'Mine'], capture_output=True, text=True, cwd=self.work)
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertIn('next: remote_kit.py deploy --app', done.stdout)
        done = subprocess.run([sys.executable, tool, 'deploy', '--app', app, '--out', out], capture_output=True, text=True, cwd=self.work)
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        for name in ('private/mine-app.livecodescript', 'private/beyond-remote-server.livecodescript', 'private/jsoncodec.livecodescript',
                     'site/beyond-remote.js', 'site/beyond-remote.LICENSE.txt', 'webserver/apache-site.conf'):
            self.assertTrue(os.path.isfile(os.path.join(out, *name.split('/'))), name)
        with open(os.path.join(out, 'private', 'beyond-remote-server.livecodescript'), encoding='utf-8') as f:
            self.assertEqual(f.read(), read('server', 'beyond-remote-server.livecodescript'))
        with open(os.path.join(out, 'webserver', 'apache-site.conf'), encoding='utf-8') as f:
            self.assertIn(os.path.join(out, 'site').replace(os.sep, '/'), f.read())

    def test_the_check_runs_it_and_the_docs_say_how(self):
        self.assertIn('check_starter(engine, work, results, args.repo)', repo_read('tools', 'ci', 'remote_check.py'))
        for text in (read('README.md'), repo_read('ide', 'Documentation', 'guides', 'Private Back Ends.md')):
            self.assertIn('## Your first back end in ten minutes', text)
            for word in ('remote_kit.py new --out', 'remote_kit.py deploy --app', 'remote_kit.py serve --kit'):
                self.assertIn(word, text)


class StockDatabases(unittest.TestCase):
    """The stock sample in SQLite, MySQL or PostgreSQL: one script, told
    which by a private file, with every value still a parameter."""

    def setUp(self):
        self.app = read('sample', 'stock', 'private', 'stock-app.livecodescript')

    def test_sqlite_is_what_it_is_with_no_settings_file(self):
        body = self.app[self.app.index('\nprivate function saSettings'):self.app.index('\nend saSettings')]
        self.assertLess(body.index('put "sqlite" into tSet["kind"]'), body.index('if there is no file tFile then return tSet'))
        # the file is beside the script, in the private folder, and named by the script alone
        self.assertIn('put the filename of me into tFile', body)
        self.assertIn('put "stock-database.txt" into the last item of tFile', body)

    def test_no_sql_is_built_from_a_value(self):
        # the dialect helpers give words chosen by the kind of database
        # alone: none takes anything but the number of a parameter
        for name, takes in (('saInt', 'pIndex'), ('saLike', ''), ('saByName', ''), ('saSameName', ''), ('saFromNothing', '')):
            head = 'private function %s%s\n' % (name, ' ' + takes if takes else '')
            self.assertIn(head, self.app)
        code = '\n'.join(code_lines(self.app))
        for line in code.split('\n'):
            if 'revExecuteSQL' in line or 'revQueryDatabase' in line or 'saRows("' in line:
                for value in ('pName', 'pSearch', 'pId', 'pCount', 'pQuantity', 'pCents', 'tSet['):
                    if 'revOpenDatabase' in line:
                        continue
                    self.assertNotIn(value, line.replace('saItem(pId)', ''), line)

    def test_each_database_has_its_own_table_and_a_name_is_there_once_in_each(self):
        self.assertIn('name TEXT NOT NULL UNIQUE COLLATE NOCASE', self.app)
        self.assertIn('UNIQUE KEY items_name (name)', self.app)
        self.assertIn('CREATE UNIQUE INDEX IF NOT EXISTS items_name ON items (LOWER(name))', self.app)
        self.assertIn('revExecuteSQL tDb, "SET NAMES utf8mb4"', self.app)

    def test_the_helpers_know_the_kind_before_the_first_query(self):
        # (asked before saDb had run, they gave SQLite's words to the
        # other two: a search that found nothing, and a syntax error)
        tail = self.app[self.app.index('-- The few places where the three databases want different words.'):]
        self.assertNotIn('if sKind is', tail)
        self.assertEqual(tail.count('if saKind() is'), 8)
        self.assertIn('private function saKind\n   get saDb()\n   return sKind\nend saKind', tail)

    def test_the_check_runs_both_servers_and_the_docs_say_how(self):
        check = repo_read('tools', 'ci', 'remote_check.py')
        self.assertIn('check_stock_servers(engine, work, results, args.repo)', check)
        for row in ("'a search finds part of a name, whatever its capitals'", "'with a wrong password the caller is told only that it failed, and the log says why'"):
            self.assertIn(row, check)
        for text in (read('README.md'), repo_read('ide', 'Documentation', 'guides', 'Private Back Ends.md')):
            self.assertIn('stock-database.txt', text)
            self.assertIn('kind: mysql', text)


class NotesPocket(unittest.TestCase):
    """The Notes sample's app for a phone: what its source must keep."""

    def setUp(self):
        self.app = read('sample', 'notes', 'client', 'notes-pocket.livecodescript')
        self.code = '\n'.join(code_lines(self.app))

    def test_it_is_a_script_alone_under_the_gpl_and_plain_text(self):
        self.assertTrue(self.app.startswith('script "NotesPocket"\n'))
        self.assertIn('GNU General Public License v3', self.app)
        self.app.encode('ascii')

    def test_no_password_is_kept(self):
        keep = self.app[self.app.index('\nprivate command npKeep\n'):self.app.index('\nend npKeep\n')]
        self.assertNotIn('assword', keep)
        for name in ('"server"', '"user"', '"token"', '"notes"', '"waiting"'):
            self.assertIn('tKept[%s]' % name, keep)
        sign = self.app[self.app.index('\ncommand npSignIn pMake'):self.app.index('\nend npSignIn')]
        self.assertLess(sign.index('put empty into field "password" of me'), sign.index('remoteCallAsync'))

    def test_a_token_goes_to_no_server_but_its_own(self):
        body = self.app[self.app.index('\ncommand npConnect\n'):self.app.index('\nend npConnect')]
        other = body.index('if tServer is not sServer then')
        self.assertLess(other, body.index('remoteConnect tServer, "token", kConnection'))
        self.assertIn('put empty into tToken', body[other:body.index('put tServer into sServer')])
        self.assertLess(body.index('remoteConnect tServer, "token", kConnection'), body.index('remoteSetSignInToken tToken'))

    def test_a_waiting_note_leaves_the_queue_only_on_the_servers_answer(self):
        body = self.app[self.app.index('\non npWaitingSent'):self.app.index('\nend npWaitingSent')]
        gone = body.index('delete line 1 of sWaiting')
        self.assertLess(body.index('if npNoNetwork(pErrorCode) then'), gone)
        self.assertLess(body.index('if pErrorCode is "sign_in" then'), gone)
        # and one is sent at a time, the oldest first
        nxt = self.app[self.app.index('\nprivate command npSendNext'):self.app.index('\nend npSendNext')]
        self.assertIn('urlDecode(line 1 of sWaiting)', nxt)
        self.assertIn('if sSending is true then exit npSync', self.app)

    def test_every_call_is_one_that_does_not_wait(self):
        self.assertNotIn('remoteCall(', self.code)
        self.assertNotIn('remoteCallWith(', self.code)
        self.assertGreaterEqual(self.code.count('remoteCallAsync '), 7)

    def test_a_deployment_of_notes_is_given_the_app_and_its_libraries(self):
        import tempfile
        out = os.path.join(tempfile.mkdtemp(prefix='remote-pocket-test-'), 'out')
        errors, _ = remote_kit.deploy(os.path.join(REPO, 'tools', 'remote', 'sample', 'notes'), out, REPO)
        self.assertEqual(errors, [])
        with open(os.path.join(out, 'client', 'beyond-remote-client.livecodescript'), encoding='utf-8') as f:
            self.assertIn('command remoteConnect pUrl, pMode, pName', f.read())
        with open(os.path.join(out, 'client', 'jsoncodec.livecodescript'), encoding='utf-8') as f:
            self.assertNotIn('Placeholder', f.read())
        self.assertTrue(os.path.isfile(os.path.join(out, 'client', 'notes-pocket.livecodescript')))

    def test_the_check_runs_it_three_times_and_the_docs_say_how(self):
        check = repo_read('tools', 'ci', 'remote_check.py')
        self.assertIn('check_pocket(engine, args.standalone, work, results, args.repo)', check)
        for phase in ("REMOTE_CHECK_PHASE='first'", "REMOTE_CHECK_PHASE='offline'", "REMOTE_CHECK_PHASE='back'"):
            self.assertIn(phase, check)
        test = repo_read('tools', 'ci', 'remote-check', 'pocket-test.livecodescript')
        for row in ('pocket with no network a note waits in the app', 'pocket and the notes that waited are on the server, once each and in the order written',
                    'pocket pointed at another server it is signed out, and that server is sent no token'):
            self.assertIn(row, test)
        for text in (read('README.md'), repo_read('ide', 'Documentation', 'guides', 'Private Back Ends.md')):
            self.assertIn('## An app for a phone', text)


class Mail(unittest.TestCase):
    """remoteMail and the one-time codes: what the source must keep."""

    def setUp(self):
        self.server = read('server', 'beyond-remote-server.livecodescript')
        self.mail = self.server[self.server.index('\ncommand remoteMail pTo, pSubject, pBody'):self.server.index('\nend remoteMail')]

    def test_nothing_is_sent_until_a_sender_is_set(self):
        first = self.mail.index('if tFrom is empty then return "no_sender"')
        for later in ('brMailCount(', 'open file tFile', 'shell('):
            self.assertLess(first, self.mail.index(later))

    def test_a_mail_file_takes_the_letter_instead_of_the_mailer(self):
        kept = self.mail.index('put brOption("mailFile", empty) into tFile')
        self.assertLess(kept, self.mail.index('if the platform is "win32" then return "no_mailer"'))
        self.assertLess(self.mail.index('if the platform is "win32" then return "no_mailer"'), self.mail.index('shell('))
        between = self.mail[kept:self.mail.index('if the platform is "win32"')]
        self.assertIn('return empty', between)

    def test_the_letter_is_counted_for_its_address_before_it_goes(self):
        self.assertLess(self.mail.index('if tLimit > 0 and not brMailCount(pTo, tLimit) then return "mail_limit"'),
                        self.mail.index('put "To:" && pTo'))
        self.assertIn('put brOption("mailLimit", 6) into tLimit', self.mail)

    def test_only_the_hash_of_a_code_is_kept_and_it_is_compared_in_even_time(self):
        make = self.server[self.server.index('\nprivate function brCodeMake'):self.server.index('\nend brCodeMake')]
        take = self.server[self.server.index('\nprivate function brCodeTake'):self.server.index('\nend brCodeTake')]
        self.assertIn('put brNewCode() into tCode', make)
        new = self.server[self.server.index('\nprivate function brNewCode'):self.server.index('\nend brNewCode')]
        self.assertIn('put randomBytes(10) into tBytes', new)
        self.assertIn('put brCodeHash(tRecord["name"], pSlot, tCode) into tRecord["codes"][pSlot]["hash"]', make)
        self.assertNotIn('put tCode into tRecord', make)
        self.assertIn('brSameText(brCodeHash(tRecord["name"], pSlot, pCode), tKept["hash"])', take)
        self.assertIn('tKept["tries"] >= kCodeTries - 1', take)
        self.assertIn('constant kCodeTries = 5', self.server)
        # thirty-two letters, so a byte picks one evenly
        letters = re.search(r'constant kCodeLetters = "([A-Z0-9]+)"', self.server).group(1)
        self.assertEqual(len(set(letters)), 32)
        for alike in '01OI':
            self.assertNotIn(alike, letters)

    def test_what_is_told_of_a_user_has_no_code_in_it(self):
        info = self.server[self.server.index('\nfunction remoteUserInfo'):self.server.index('\nend remoteUserInfo')]
        self.assertIn('delete variable tRecord["hash"]', info)
        self.assertIn('delete variable tRecord["codes"]', info)

    def test_a_password_set_any_way_ends_a_reset_code(self):
        body = self.server[self.server.index('\ncommand remoteUserSetPassword'):self.server.index('\nend remoteUserSetPassword')]
        self.assertIn('delete variable tRecord["codes"]["reset"]', body)

    def test_a_reset_letter_is_asked_for_alike_by_everyone(self):
        body = self.server[self.server.index('\ncommand remoteUserSendReset'):self.server.index('\nend remoteUserSendReset')]
        tail = body[body.index('put remoteUserEmail(pName) into tTo'):]
        self.assertNotIn('return "', tail)
        self.assertNotIn('return tWhy', tail)

    def test_the_options_are_known_and_written_down(self):
        for name in ('mailFrom', 'mailName', 'mailCommand', 'mailFile', 'mailLimit', 'codeLifetime'):
            self.assertRegex(self.server, r'if pName is not among the items of "[A-Za-z,]*\b%s\b' % name)
            self.assertRegex(self.server, r'(?m)^--   %s\s' % name)

    def test_the_notes_sample_comes_with_mail_off_and_tells_nobody_who_has_an_account(self):
        page = read('sample', 'notes', 'site', 'remote.lc')
        self.assertIn('\n-- remoteSetOption "mailFrom", "no-reply@example.org"\n-- remoteSetOption "mailName", "Notes"\n', page)
        self.assertNotIn('\nremoteSetOption "mailFrom"', page)
        app = read('sample', 'notes', 'private', 'notes-app.livecodescript')
        forgot = app[app.index('\nfunction forgot pName'):app.index('\nend forgot')]
        self.assertIn('if remoteUserEmailConfirmed(pName) then remoteUserSendReset pName, "Notes"\n   return true', forgot)
        self.assertIn('remoteTooMany("codes asked from" && remoteAddress(), kMostNew, kNewSeconds)', forgot)
        change = app[app.index('\nfunction setEmail pEmail, pPassword'):app.index('\nend setEmail')]
        self.assertLess(change.index('if not remoteUserCheck(tUser, pPassword) then'), change.index('remoteUserSetEmail tUser, pEmail'))

    def test_the_check_runs_it_and_the_docs_say_how(self):
        check = repo_read('tools', 'ci', 'remote_check.py')
        for row in ('check_mail(engine, work, results, args.repo)', 'check_notes_mail(engine, work, results, args.repo)',
                    'mail: an address with a line break, a second address or the look of an option is refused',
                    'codes: the fifth wrong try ends a code', 'notes mail: the code of the letter sets the new password'):
            self.assertIn(row, check)
        for text in (read('README.md'), repo_read('ide', 'Documentation', 'guides', 'Private Back Ends.md')):
            self.assertIn('## Mail: a forgotten password, a confirmed address', text)
            self.assertIn('remoteSetOption "mailFile"', text)


class Jobs(unittest.TestCase):
    """remoteJob: a handler run by the clock, from a shell, one run at a
    time, and never for a request."""

    def setUp(self):
        server = read('server', 'beyond-remote-server.livecodescript')
        self.body = server[server.index('\ncommand remoteJob pHandler'):server.index('\nend remoteJob')]
        self.server = server

    def test_a_request_never_runs_one(self):
        first = self.body.index('if the keys of $_SERVER is not empty then')
        self.assertLess(first, self.body.index('brAppHandlerKind('))
        self.assertLess(first, self.body.index('dispatch '))

    def test_only_a_handler_of_the_application_script_is_run(self):
        self.assertLess(self.body.index('if not brIsHandlerName(pHandler) then'), self.body.index('dispatch '))
        self.assertLess(self.body.index('if tKind is empty then'), self.body.index('dispatch '))
        self.assertIn('to stack sAppStack with', self.body)

    def test_one_run_at_a_time_and_the_lock_is_given_back(self):
        self.assertLess(self.body.index('create folder tLock'), self.body.index('dispatch '))
        self.assertIn('return "running"', self.body)
        self.assertIn('if brStoreLockAge(tLock) > kJobStaleSeconds then delete folder tLock', self.body)
        # after a run that worked and after one that threw
        self.assertEqual(self.body.count('delete folder tLock'), 3)
        self.assertEqual(self.body.count('brStoreUnlockAll'), 2)
        self.assertIn('constant kJobStaleSeconds = 21600', self.server)

    def test_an_error_is_logged_and_not_thrown_on(self):
        caught = self.body[self.body.index('catch tError'):]
        self.assertLess(caught.index('brLog("job" && pHandler, tError)'), caught.index('return "failed"'))

    def test_the_check_runs_them_and_the_docs_say_how(self):
        check = repo_read('tools', 'ci', 'remote_check.py')
        self.assertIn('check_jobs(engine, work, results, args.repo)', check)
        for row in ('jobs: a job still running is not started again', 'jobs: a request never runs one, wherever its script is put',
                    "jobs: nor a handler of the library\\'s"):
            self.assertIn(row, check)
        for text in (read('README.md'), repo_read('ide', 'Documentation', 'guides', 'Private Back Ends.md')):
            self.assertIn('## Jobs by the clock', text)
            for word in ('remoteJob "nightlyTidy"', 'remoteTidy', '15 3 * * *'):
                self.assertIn(word, text)


class StockSample(unittest.TestCase):
    """The fourth sample: a list in a SQLite database. What a client
    sends reaches the database as parameters alone."""

    def setUp(self):
        self.app = read('sample', 'stock', 'private', 'stock-app.livecodescript')
        self.lc = read('sample', 'stock', 'site', 'remote.lc')
        self.page = read('sample', 'stock', 'site', 'index.html')
        self.exposed = set()
        for names in re.findall(r'^remoteExpose "([^"]+)"', self.lc, re.M):
            self.exposed.update(names.split(','))

    def test_the_script_stays_on_the_server(self):
        self.assertTrue(remote_kit.is_server_only(self.app))
        for word in ('sqlite', 'SELECT', 'INSERT', 'revOpenDatabase', 'stock-app'):
            self.assertNotIn(word, self.page, word)

    def test_no_sql_is_made_of_what_a_client_sent(self):
        # every statement is literals, constants and the page number the
        # handler has checked: no parameter of a handler is joined into one
        statements = re.findall(r'(?:revExecuteSQL saDb\(\),|revExecuteSQL tDb,|saRows\()((?:[^\n]|\\\n)*)', self.app)
        self.assertGreaterEqual(len(statements), 9)
        for text in statements:
            names = set(re.findall(r'\bp[A-Z]\w*', re.sub(r'"[^"]*"', '', text)))
            self.assertLessEqual(names, {'pPage', 'pSql', 'pArgs'}, text)
        self.assertIn('if pPage is not an integer or pPage < 1 then put 1 into pPage', self.app)
        # numbers are bound as text: each is cast where it is compared
        # (a name is text, and is compared as text)
        self.assertNotRegex(self.app, r'(?<!name) [<>=] :\d')
        self.assertNotRegex(self.app, r'[-+] :\d')

    def test_a_change_that_depends_on_what_is_there_is_one_statement(self):
        take = self.app[self.app.index('function takeItem'):self.app.index('end takeItem')]
        self.assertIn('"AND quantity >=" && saInt(1), "tArgs"', take)
        self.assertEqual(take.count('revExecuteSQL'), 1)
        add = self.app[self.app.index('function addItem'):self.app.index('end addItem')]
        self.assertIn('"WHERE (SELECT COUNT(*) FROM items) <" && saInt(5), "tArgs"', add)
        self.assertIn('PRAGMA busy_timeout = 5000', self.app)

    def test_text_goes_in_and_comes_out_as_utf8(self):
        self.assertIn('put textEncode(pName, "UTF-8") into tArgs[1]', self.app)
        self.assertIn('put textDecode(pRow[2], "UTF-8") into tItem["name"]', self.app)
        self.assertIn("ESCAPE '\\'", self.app)

    def test_the_database_is_in_the_data_folder(self):
        self.assertIn('remoteDataFolder() & "/stock.sqlite"', self.app)
        server = read('server', 'beyond-remote-server.livecodescript')
        body = server[server.index('function remoteDataFolder'):server.index('end remoteDataFolder')]
        self.assertIn('brStateFolder("data")', body)

    def test_every_handler_exposed_is_declared_and_the_page_calls_no_other(self):
        handlers = set(re.findall(r'^function (\w+)', self.app, re.M))
        self.assertEqual(handlers, self.exposed)
        self.assertEqual(set(re.findall(r'^remoteParams "(\w+)"', self.lc, re.M)), self.exposed)
        script = self.page[self.page.index('<script>'):]
        called = set(re.findall(r"\bcall\('(\w+)'", script)) | set(re.findall(r"\['[^']+', '(\w+)'", script))
        self.assertEqual(called, self.exposed)
        for word in ('innerHTML', 'outerHTML', 'insertAdjacentHTML', 'document.write', 'eval('):
            self.assertNotIn(word, self.page)
        self.assertNotRegex(self.page, r'(?:src|href)="(?:https?:)?//')

    def test_it_deploys_and_passes_the_kit_s_check(self):
        work = tempfile.mkdtemp(prefix='remote-stock-test-')
        try:
            out = os.path.join(work, 'out')
            errors, warnings = remote_kit.deploy(os.path.join(REPO, 'tools', 'remote', 'sample', 'stock'), out, REPO)
            self.assertEqual((errors, warnings), ([], []))
            self.assertEqual(remote_kit.check(out), ([], []))
        finally:
            shutil.rmtree(work, ignore_errors=True)

    def test_the_check_runs_it_and_the_docs_say_how(self):
        check = repo_read('tools', 'ci', 'remote_check.py')
        self.assertIn('check_stock(engine, work, results, args.repo)', check)
        self.assertIn('of twenty requests at once for forty by fours', check)
        for text in (read('README.md'), repo_read('ide', 'Documentation', 'guides', 'Private Back Ends.md')):
            self.assertIn('## A database', text)
            for word in ('remoteDataFolder()', 'remote_kit.py deploy --app tools/remote/sample/stock --out', 'busy_timeout'):
                self.assertIn(word, text)


class Backup(unittest.TestCase):
    """"remote_kit.py backup" and "restore", and the server library's
    remoteBackupData and remoteRestoreData: one file of every record the
    library keeps, which either side reads. A file that is not a whole
    backup changes nothing."""

    def setUp(self):
        self.work = tempfile.mkdtemp(prefix='remote-backup-test-')
        self.state = os.path.join(self.work, 'state')
        self.a, self.b = 'a' * 40, 'b' * 40
        self.put(self.a, self.a, b'text\nfirst\none')
        self.put(self.a, self.b, b'array\nsecond\n\x00\x01\xff\nbytes\n')
        self.put(self.b, self.a, b'text\nthird\n')

    def tearDown(self):
        shutil.rmtree(self.work, ignore_errors=True)

    def put(self, store, name, rest, state=None):
        folder = os.path.join(state or self.state, 'store', store)
        os.makedirs(folder, exist_ok=True)
        with open(os.path.join(folder, name + '.rec'), 'wb') as f:
            f.write(remote_kit.STORE_MARK + b'\n' + rest)

    def records(self, state=None):
        return remote_kit.read_backup(remote_kit.backup_bytes(state or self.state)[0])[0]

    def taken(self):
        out = os.path.join(self.work, 'one.brbackup')
        if not os.path.exists(out):
            remote_kit.backup(self.state, out)
        return out

    def test_a_backup_holds_every_record_and_reads_back(self):
        data, count = remote_kit.backup_bytes(self.state, now=1700000000)
        self.assertEqual(count, 3)
        self.assertTrue(data.startswith(b'BeyondRemoteBackup 1\nmade 1700000000\nrecord '))
        self.assertRegex(data[-48:], rb'^\nend 3 [0-9a-f]{40}\n\Z')
        self.assertEqual(data[-41:-1].decode(), hashlib.sha1(data[:-47]).hexdigest())
        records, made = remote_kit.read_backup(data)
        self.assertEqual(made, 1700000000)
        self.assertEqual(sorted(records), [(self.a, self.a), (self.a, self.b), (self.b, self.a)])
        self.assertEqual(records[(self.a, self.b)], remote_kit.STORE_MARK + b'\narray\nsecond\n\x00\x01\xff\nbytes\n')

    def test_only_records_go_into_one(self):
        folder = os.path.join(self.state, 'store', self.a)
        os.mkdir(os.path.join(folder, 'lock'))
        for name, body in ((self.b + '.123456.new', b'half'), ('notes.txt', b'x'), ('c' * 40 + '.rec', b'not a record')):
            with open(os.path.join(folder, name), 'wb') as f:
                f.write(body)
        os.makedirs(os.path.join(self.state, 'sessions'))
        with open(os.path.join(self.state, 'sessions', 'sess_1'), 'wb') as f:
            f.write(b'a session')
        data, count = remote_kit.backup_bytes(self.state)
        self.assertEqual(count, 3)
        for word in (b'half', b'a session', b'not a record'):
            self.assertNotIn(word, data)

    def test_the_file_is_for_its_owner_alone_and_never_written_over(self):
        out = self.taken()
        if os.name != 'nt':
            self.assertEqual(os.stat(out).st_mode & 0o777, 0o600)
        with self.assertRaises(remote_kit.KitError):
            remote_kit.backup(self.state, out)

    def test_restore_into_an_empty_state_folder(self):
        other = os.path.join(self.work, 'other')
        os.mkdir(other)
        self.assertEqual(remote_kit.restore(other, self.taken()), (3, 0, None))
        self.assertEqual(self.records(other), self.records())
        if os.name != 'nt':
            rec = os.path.join(other, 'store', self.a, self.a + '.rec')
            self.assertEqual(os.stat(rec).st_mode & 0o777, 0o600)
            self.assertEqual(os.stat(os.path.dirname(rec)).st_mode & 0o777, 0o700)

    def test_restore_keeps_what_came_since_unless_told_to_replace(self):
        before = self.records()
        out = self.taken()
        self.put(self.a, self.a, b'text\nfirst\nchanged')
        self.put(self.b, self.b, b'text\nfourth\nnew')
        self.assertEqual(remote_kit.restore(self.state, out), (3, 0, None))
        now = self.records()
        self.assertEqual(now[(self.a, self.a)], before[(self.a, self.a)])
        self.assertIn((self.b, self.b), now)
        count, removed, kept = remote_kit.restore(self.state, out, replace=True)
        self.assertEqual((count, removed), (3, 1))
        self.assertEqual(self.records(), before)
        # what was there before a replacing restore is kept beside it
        self.assertTrue(os.path.basename(kept).startswith('before-restore-') and os.path.dirname(kept) == self.state)
        with open(kept, 'rb') as f:
            self.assertIn((self.b, self.b), remote_kit.read_backup(f.read())[0])

    def test_a_file_that_is_not_a_whole_backup_changes_nothing(self):
        with open(self.taken(), 'rb') as f:
            good = f.read()
        self.put(self.b, self.b, b'text\nfourth\nnew')
        before = self.records()
        middle = len(good) // 2
        bad = os.path.join(self.work, 'bad.brbackup')
        for damaged in (good[:middle] + bytes([good[middle] ^ 1]) + good[middle + 1:], good[:-3], good + b'x', b'',
                        b'something else', good.replace(b'end 3 ', b'end 2 '), good.replace(b'record ' + b'a' * 40, b'record ../' + b'a' * 37, 1),
                        good.replace(remote_kit.STORE_MARK, b'beyond-remote-store 9')):
            with open(bad, 'wb') as f:
                f.write(damaged)
            with self.assertRaises(remote_kit.KitError):
                remote_kit.restore(self.state, bad, replace=True)
            self.assertEqual(self.records(), before)
            self.assertEqual([n for n in os.listdir(self.state) if n.startswith('before-restore')], [])

    def test_the_command_line(self):
        out = os.path.join(self.work, 'cli.brbackup')
        tool = os.path.join(REMOTE, 'remote_kit.py')
        done = subprocess.run([sys.executable, tool, 'backup', '--state', self.state, '--out', out], capture_output=True, text=True)
        self.assertEqual((done.returncode, done.stdout.strip()), (0, 'wrote %s (3 records)' % out))
        self.put(self.b, self.b, b'text\nfourth\nnew')
        done = subprocess.run([sys.executable, tool, 'restore', '--state', self.state, '--from', out, '--replace'],
                              capture_output=True, text=True)
        self.assertEqual(done.returncode, 0)
        self.assertIn('put back 3 records, removed 1', done.stdout)
        self.assertIn('what was there before is in ', done.stdout)
        done = subprocess.run([sys.executable, tool, 'restore', '--state', self.state, '--from', tool], capture_output=True, text=True)
        self.assertEqual((done.returncode, done.stderr.strip()), (2, 'remote_kit: not a backup'))

    def test_the_library_writes_and_reads_the_same_file(self):
        server = read('server', 'beyond-remote-server.livecodescript')
        self.assertIn('constant kBackupMark = "%s"' % remote_kit.BACKUP_MARK.decode(), server)
        self.assertIn('constant kStoreMark = "%s"' % remote_kit.STORE_MARK.decode(), server)
        for line in ('function remoteBackupData', 'function remoteRestoreData pData, pReplace'):
            self.assertEqual(len(re.findall(r'(?m)^%s$' % re.escape(line), server)), 1, line)
        body = server[server.index('function remoteRestoreData'):]
        body = body[:body.index('end remoteRestoreData')]
        # every record is read and checked before the first one is written
        self.assertLess(body.rindex('the backup is not whole'), body.index('brStoreWrite'))
        self.assertLess(body.index('brStoreWrite'), body.index('delete file'))

    def test_the_readme_and_the_guide_say_how(self):
        for text in (read('README.md'), repo_read('ide', 'Documentation', 'guides', 'Private Back Ends.md')):
            self.assertIn('## Backups', text)
            for word in ('remote_kit.py backup --state', 'remote_kit.py restore --state', 'remoteBackupData()',
                         'remoteRestoreData(pBytes)', '--replace', '"role:admin"'):
                self.assertIn(word, text)

    def test_the_notes_sample_gives_its_admin_both(self):
        app = read('sample', 'notes', 'private', 'notes-app.livecodescript')
        page = read('sample', 'notes', 'site', 'remote.lc')
        html = read('sample', 'notes', 'site', 'index.html')
        self.assertIn('return remoteFileAnswer(remoteBackupData(), "notes-backup.brbackup")', app)
        self.assertIn('remoteFail "not_a_backup"', app)
        self.assertIn('remoteExpose "people,setDisabled,backup,restore", "role:admin"', page)
        self.assertIn('remoteParams "restore", "file 1000000"', page)
        self.assertIn("BeyondRemote.fileBlob(answer)", html)
        self.assertIn("BeyondRemote.fileParam(file)", html)

    def test_a_sign_in_is_not_held_to_an_address(self):
        # (asked for as an option, 2026-12-13: it already held, and is
        # now said in the README and held by the users leg)
        self.assertIn('**A sign-in is not held to an address.**', read('README.md'))
        self.assertIn("a sign-in holds when its caller\\'s address changes, by cookie and by token",
                      repo_read('tools', 'ci', 'remote_check.py'))

    def test_the_back_end_check_runs_both_ways(self):
        check = repo_read('tools', 'ci', 'remote_check.py')
        for row in ("backup: the same records the tool takes from the state folder",
                    "restore: a backup the tool made is taken as the library\\'s own",
                    'restore: the tool puts a backup made by a call into a state folder',
                    'restore: a backup with %s is refused, and nothing changes'):
            self.assertIn(row, check)


class Accounts(unittest.TestCase):
    """What is a user's own goes with the user; the tries at one
    account's password; the errorMode a page is left with; a token that
    is renewed while it is used (PLAN.md, phase 8)."""

    def setUp(self):
        self.text = read('server', 'beyond-remote-server.livecodescript')

    def body(self, opening):
        name = opening.split()[-1] if not opening.startswith('private') else opening.split()[2]
        start = self.text.index('\n' + opening) + 1
        return self.text[start:self.text.index('\nend ' + name + '\n', start)]

    def test_an_id_given_to_an_application_never_reads_as_a_number(self):
        """Hex digits alone can be a number to JSON (12345678901234e5), and
        a client then loses the last of them: such an id begins with a
        letter."""
        new = self.body('private function brNewId')
        self.assertIn(r'repeat until matchText(tId, "^[a-f][0-9a-f]*\z")', new)
        self.assertIn('put char 1 to pLength of brNewToken() into tId', new)
        self.assertIn('put brNewId(24) into tId', self.body('command remoteQueueAdd'))

    def test_the_readme_and_the_guide_say_how_an_older_id_is_sent_as_text(self):
        for text in (read('README.md'), repo_read('ide', 'Documentation', 'guides', 'Private Back Ends.md')):
            self.assertIn('A new user\'s id begins with a letter.', text)
            self.assertIn('`remoteResultShape "string"`', text)
            lines = [line.strip() for line in text.split('\n')]
            at = lines.index('jsonSetKind tShape, "buyer", "string"')
            self.assertEqual(lines[at - 1:at + 3], ['put remoteUserId(tBuyer) into tOrder["buyer"]', 'jsonSetKind tShape, "buyer", "string"',
                                                    'remoteResultShape tShape', 'return tOrder'])

    def test_a_new_user_has_an_id_and_it_names_what_is_theirs(self):
        add = self.body('command remoteUserAdd')
        self.assertIn('put brNewId(16) into tRecord["id"]', add)
        self.assertLess(add.index('into tRecord["id"]'), add.index('brStorePut kUsersStore, tName, tRecord'))
        own = self.body('private function brOwnStore')
        # without an id, the name alone: as every such store was named
        self.assertIn('if pId is empty then return pStore & return & "of" & return & the toLower of pUser', own)
        self.assertIn('return pStore & return & "of" & return & the toLower of pUser & return & pId', own)
        self.assertIn('return brOwnStore(pStore, pUser, brUserId(pUser))', self.body('function remoteStoreFor'))
        # an id is the record's, and nothing a caller could send
        self.assertIn('matchText(tRecord["id"], "^[0-9a-f]{16}\\z")', self.body('private function brUserId'))
        # and is not told with the rest of the record
        self.assertIn('delete variable tRecord["id"]', self.body('function remoteUserInfo'))

    def test_a_removed_user_takes_what_was_theirs(self):
        remove = self.body('command remoteUserRemove')
        self.assertLess(remove.index('brStoreDelete kUsersStore, tName'), remove.index('brForgetOwned tName, tId'))
        self.assertLess(remove.index('remoteSignOutEverywhere tName'), remove.index('brForgetOwned tName, tId'))
        forget = self.body('private command brForgetOwned')
        self.assertIn('brStoreDrop tStore, pWho', forget)
        self.assertIn('brStoreDrop brFileStore(tStore), pWho', forget)
        # the names come from the library's own list, which only
        # remoteStoreFor adds to, and never from a caller
        self.assertIn('repeat for each line tKey in brStoreKeys(kOwnedStore, pWho)', forget)
        self.assertEqual(self.text.count('brOwnedNote pStore, "remoteStoreFor"'), 1)
        self.assertEqual(self.text.count('brStorePut kOwnedStore'), 1)
        self.assertIn('constant kOwnedStore = "remote.owned"', self.text)
        # a store is dropped by its folder's own files and nothing else
        drop = self.body('private command brStoreDrop')
        self.assertIn('put brStoreFolder(pStore, false, pWho) into tFolder', drop)
        self.assertIn('delete file (tFolder & "/" & tName)', drop)
        self.assertNotIn('revDeleteFolder', self.text)
        self.assertNotIn('shell', drop)

    def test_the_tries_at_one_account_are_counted_before_a_password_is_checked(self):
        check = self.body('function remoteUserCheck')
        self.assertLess(check.index('if brTriesOver(pName, true) > 0 then return false'), check.index('remotePasswordMatches('))
        # a name there is no user of costs as much and counts as much
        self.assertLess(check.index('brTriesOver(pName, true)'), check.index('brUserRecord(pName)'))
        self.assertIn('get remotePasswordMatches(pPassword, kNoUserHash)', check)
        # a right password is taken out of the count, a disabled user's too
        self.assertLess(check.index('brUncount tCounted'), check.index('return tRecord["disabled"] is not true'))
        self.assertIn('constant kDefaultSignInTries = "20/900"', self.text)
        over = self.body('private function brTriesOver')
        self.assertIn('if tLimit is "0" or tLimit is empty then return 0', over)
        self.assertIn('"everyone"', over)
        # asking how long counts nothing
        wait = self.body('private function brLimitWait')
        for word in ('for binary write', 'for append', 'write ', 'delete file', 'create '):
            self.assertNotIn(word, wait)
        self.assertIn('return brTriesOver(pName, false)', self.body('function remoteUserTriesWait'))
        # a password set anew is one nobody has tried
        setter = self.body('command remoteUserSetPassword')
        self.assertLess(setter.index('brStorePut kUsersStore'), setter.index('brTriesForget tRecord["name"]'))
        forget = self.body('private command brTriesForget')
        self.assertIn('put brCountFile("tries" & return & pName, tLimit, "everyone") into tFile', forget)

    def test_a_page_that_uses_the_library_shows_no_error(self):
        handler = self.body('on libraryStack')
        self.assertIn('if the long id of the target is the long id of me then', handler)
        self.assertIn('else if the errorMode is "inline" then\n         set the errorMode to "stderr"', handler)
        # under IIS standard error goes on to the browser: "quiet" for a
        # page that left "inline" or set "stderr", and nothing else
        self.assertIn('if brUnderIIS() and the errorMode is among the items of "inline,stderr" then\n'
                      '         set the errorMode to "quiet"', handler)
        # other libraries' own libraryStack still reaches them
        self.assertIn('pass libraryStack', handler)
        self.assertEqual(self.text.count('set the errorMode'), 2)

    def test_the_page_is_found_as_the_engine_finds_it(self):
        # on Windows $_SERVER keeps PATH_TRANSLATED as the web server gave
        # it, the address's tail and all: parts come off its end until a
        # file is there, and a path that names one is used as it is
        found = self.body('private function brPagePath')
        self.assertIn('repeat while there is no file tPath and the number of items of tPath > 1', found)
        self.assertIn('if tPath is not empty and there is a file tPath then return tPath', found)
        self.assertIn('return tPage', found)
        self.assertIn('put brPagePath() into tPage', self.body('private function brPageFolder'))
        self.assertIn('return item -1 of brPagePath()', self.body('private function brPageName'))
        self.assertEqual(self.text.count('$_SERVER["PATH_TRANSLATED"]'), 1)

    def test_under_iis_nothing_is_written_to_standard_error(self):
        log = self.body('private function brLog')
        self.assertIn('put brLogFile() into tFile', log)
        self.assertLess(log.index('if tFile is not empty then'), log.index('else if not brUnderIIS() then'))
        self.assertLess(log.index('else if not brUnderIIS() then'), log.index('write tLine to stderr'))
        self.assertEqual(self.text.count('to stderr'), 1)
        found = self.body('private function brLogFile')
        self.assertIn('if sOptions["logFile"] is not empty then return sOptions["logFile"]', found)
        self.assertIn('if not brUnderIIS() then return empty', found)
        self.assertIn('return tFolder & "/remote.log"', found)
        self.assertIn('return $_SERVER["SERVER_SOFTWARE"] begins with "Microsoft-IIS"', self.body('private function brUnderIIS'))
        # the admin's screens read the file the log is in, wherever it is
        self.assertEqual(self.text.count('sOptions["logFile"]'), 2)
        self.assertIn('put brLogFile() into tFile', self.body('private function brAdminTail'))

    def test_a_token_is_renewed_in_its_place_and_only_when_asked(self):
        renew = self.body('private command brRenewToken')
        self.assertLess(renew.index('if sOptions["tokenRenew"] is not true then exit brRenewToken'), renew.index('open file'))
        self.assertIn('if pUntil - the seconds >= tLifetime div 2 then exit brRenewToken', renew)
        # the time is written over the time, in the file as it stands:
        # no new file that could bring back a token ended meanwhile
        self.assertIn('open file tFile for binary update', renew)
        self.assertIn('write tNew to file tFile at 0', renew)
        self.assertIn('the number of chars of tNew is not the number of chars of pUntil', renew)
        self.assertNotIn('rename', renew)
        self.assertNotIn('into url', renew)
        self.assertIn('if line 2 to -1 of tData is empty then delete file tFile', renew)
        read_token = self.body('private command brReadSignInToken')
        # only a token that is whole and has not run out
        self.assertLess(read_token.index('line 1 of tData <= the seconds'), read_token.index('brRenewToken tFile'))

    def test_the_page_may_set_the_two_options(self):
        options = self.body('command remoteSetOption')
        for name in ('tokenRenew', 'signInTries'):
            self.assertIn(',' + name + ',', options)

    def test_the_readme_and_the_guide_say_so(self):
        readme = read('README.md')
        guide = repo_read('ide', 'Documentation', 'guides', 'Private Back Ends.md')
        for text in (readme, guide):
            flat = ' '.join(text.split())
            for word in ('remoteForgetUserData tUser', 'remoteUserId(tName)', 'remoteUserTriesWait(tName)',
                         'remoteSetOption "signInTries", "20/900"', 'remoteSetOption "tokenRenew", true',
                         'whoever takes the name afterwards is another user who starts with nothing',
                         'fails with the code `redirect`' if text is readme else 'with the error `redirect`'):
                self.assertIn(word, flat)
        self.assertIn("**A page's own errors go to the log too.**", readme)
        self.assertIn("**An account's password may be tried so often and no more.**", readme)
        self.assertIn("**What is a user's own goes with the user.**", readme)
        self.assertIn("**A stack's call is not led on by a redirect.**", readme)
        self.assertNotIn('sends its sign-in token where it', readme)
        self.assertIn('## Phase 8: after the exploration (2026-12-15)', read('PLAN.md'))

    def test_the_notes_sample_uses_them(self):
        app = read('sample', 'notes', 'private', 'notes-app.livecodescript')
        sign_in = app[app.index('function signIn pName, pPassword'):app.index('end signIn')]
        self.assertIn('put remoteUserTriesWait(pName) into tWait', sign_in)
        self.assertIn('remoteFail "too_many_tries"', sign_in)
        close = app[app.index('function closeAccount pPassword'):app.index('end closeAccount')]
        # the library removes what was the user's own with the user
        self.assertIn('remoteUserRemove tUser', close)
        self.assertNotIn('naForgetNotesOf', app)

    def test_the_check_has_a_leg_for_them(self):
        check = repo_read('tools', 'ci', 'remote_check.py')
        self.assertIn('        check_accounts(engine, work, results, args.repo)\n', check)
        for row in ("accounts: a removed user\\'s own stores and files are removed with them",
                    'accounts: and starts with nothing of the one before',
                    "before ids: what a user removed long ago left behind is not the next user\\'s",
                    'accounts: a removed user put back from a backup has their id and what was theirs',
                    'errors: a page that fails before it serves shows its caller nothing of the server',
                    'tries: past the count the right password is refused too, from any address',
                    'tries: and no password is checked (the answer comes at once)',
                    'tries: %s is counted as any other',
                    'tries: when the time is over the right password signs in again',
                    'tries: a password that is set anew starts the count again',
                    'renewal: with less than half left, a call with the token gives it a whole lifetime again',
                    'renewal: a page that does not ask renews nothing',
                    'renewal: eight calls at once with a token to renew are all answered, and the file is whole'):
            self.assertIn(row, check)
        self.assertTrue(os.path.isfile(os.path.join(REPO, 'tools', 'ci', 'remote-check', 'accounts-app.livecodescript')))


class Tools(unittest.TestCase):
    """Extensions, Argon2id, secrets, calls out and mail through a mail
    server: what the source must keep, and what the kit's tool does with
    them. The engine's part is remote_check.py's "tools" leg."""

    def setUp(self):
        self.server = read('server', 'beyond-remote-server.livecodescript')
        self.lines = code_lines(self.server)
        self.code = '\n'.join(self.lines)
        self.work = tempfile.mkdtemp(prefix='remote-tools-test-')
        self.addCleanup(shutil.rmtree, self.work, True)

    def handler(self, first):
        """The code of the handler whose first line is given."""
        start = self.code.index(first)
        name = first.split()[-1] if first.startswith('private') and len(first.split()) == 3 else first.split()[2 if first.startswith('private') else 1]
        return self.code[start:self.code.index('\nend ' + name, start)]

    # --- extensions

    def test_an_extension_is_loaded_from_the_deployments_folder_by_a_checked_name(self):
        self.assertEqual(self.lines.count(EXTENSION_LINE), 1)
        body = self.handler('command remoteUseExtension pName')
        checked = body.index('not matchText(pName, "^[A-Za-z0-9][A-Za-z0-9._-]{0,99}\\z") or pName contains ".."')
        folder = body.index('put brExtensionsFolder() & "/" & pName into tFolder')
        self.assertLess(checked, folder)
        self.assertLess(folder, body.index(EXTENSION_LINE))
        self.assertLess(folder, body.index('start using stack tFile'))
        # the only "start using" and the only library mapping are there
        self.assertEqual(self.code.count('start using stack'), 1)
        self.assertEqual(self.code.count('set the revLibraryMapping['), 1)
        self.assertIn('set the revLibraryMapping[tLibrary] to tCode & "/" & tLibrary', body)

    def test_no_request_names_an_extension_a_secret_or_an_address(self):
        # what answers a request calls none of the three; an application
        # handler does, with its own words
        handle = self.code[self.code.index('private command brHandle'):self.code.index('\nend brHandle')]
        for name in ('remoteUseExtension', 'remoteSecret', 'remoteFetch', 'brCurlNeeded', 'brNeedSodium'):
            self.assertNotIn(name, handle)
        self.assertNotIn('$_', self.handler('command remoteUseExtension pName'))
        self.assertNotIn('$_SERVER["HTTP', self.handler('function remoteFetch pAddress, pOptions'))

    def test_the_native_libraries_are_this_machines(self):
        body = self.handler('private function brCodeFolders')
        self.assertIn('put the processor & "-" & tPlatform into tNames', body)
        for word in ('"mac"', '"win32"', 'universal-mac'):
            self.assertIn(word, body)

    # --- passwords

    def test_argon2id_is_asked_for_and_never_the_default(self):
        self.assertIn('constant kPasswordScheme = "pbkdf2-sha256"', self.server)
        self.assertIn('put the toLower of brOption("passwordScheme", kPasswordScheme) into tScheme', self.code)
        body = self.handler('function remotePasswordHash pPassword')
        self.assertLess(body.index('if brPasswordScheme() is kArgonScheme then'), body.index('sxPwHashStr('))
        self.assertLess(body.index('brNeedSodium "remotePasswordHash"'), body.index('sxPwHashStr('))

    def test_a_kept_argon2id_hash_is_bounded_before_it_is_worked_out(self):
        body = self.handler('private function brArgonMatches pPassword, pStored')
        shape = body.index('if not matchText(pStored, "^\\$argon2id\\$v=19\\$m=([0-9]{1,7}),t=([0-9]{1,2}),p=1\\$')
        bound = body.index('if tMemory > kArgonMostMemory or tPasses > kArgonMostPasses then return false')
        self.assertLess(shape, bound)
        self.assertLess(bound, body.index('sxPwHashStrVerify('))
        self.assertIn('constant kArgonMostMemory = 1048576', self.server)
        # the stand-in for a name with no user is a hash of the same cost
        m = re.search(r'constant kNoUserArgon = "(\$argon2id\$v=19\$m=65536,t=2,p=1\$[A-Za-z0-9+/]{22}\$[A-Za-z0-9+/]{43})"', self.server)
        self.assertTrue(m)

    def test_a_hash_is_made_anew_only_after_its_password_matched(self):
        body = self.handler('function remoteUserCheck pName, pPassword')
        self.assertLess(body.index('if not tRight then return false'), body.index('brRenewHash tRecord["name"], tRecord["hash"], pPassword'))
        renew = self.handler('private command brRenewHash pName, pOld, pPassword')
        # under the users' lock, and only in place of the hash that matched
        self.assertLess(renew.index('brStoreLock kUsersStore'), renew.index('tRecord["hash"] is pOld'))
        self.assertLess(renew.index('tRecord["hash"] is pOld'), renew.index('brStorePut kUsersStore'))
        self.assertNotIn('"changed"', renew)

    # --- secrets

    def test_an_answer_is_looked_through_for_secrets_before_it_is_sent(self):
        serve = self.handler('command remoteServe')
        self.assertLess(serve.index('put brSecretIn(tBody) into tLeaked'), serve.index('brSend tStatus, tBody, tHeaders'))
        self.assertLess(serve.index('brHandle tStatus, tBody, tHeaders'), serve.index('put brSecretIn(tBody) into tLeaked'))
        # the log gets the name of the secret, never its value
        self.assertIn('brLog(sCall, "refused: the answer held the secret" && tLeaked)', serve)
        net = self.handler('private function brSecretIn pBody')
        self.assertIn('return tName', net)
        self.assertNotIn('return tValue', net)
        for line in self.lines:
            if 'brLog(' in line:
                self.assertNotRegex(line, r'sSecrets\[|remoteSecret\(|mailPassword', line)

    def test_the_secrets_file_is_never_one_the_web_server_hands_out(self):
        body = self.handler('private command brReadSecrets')
        self.assertLess(body.index('under the document root'), body.index('put url ("binfile:" & tFile) into tData'))
        self.assertIn('put brOwnFolder() & "/remote-secrets.txt" into tFile', body)
        self.assertEqual(remote_kit.SECRETS, 'private/remote-secrets.txt')

    def test_the_tool_keeps_a_secret_for_its_owner_alone(self):
        kit = remote_kit.make(os.path.join(self.work, 'kit'))
        self.assertTrue(remote_kit.set_secret(kit, 'Payments', 'key-number-one\n'))
        path = os.path.join(kit, 'private', 'remote-secrets.txt')
        if os.name != 'nt':
            self.assertEqual(os.stat(path).st_mode & 0o777, 0o600)
        remote_kit.set_secret(kit, 'mail', ' two words ')
        remote_kit.set_secret(kit, 'payments', 'key-number-two')        # a name is told apart as xTalk tells it
        self.assertEqual(remote_kit.read_secrets(path), {'payments': 'key-number-two', 'mail': 'two words'})
        self.assertEqual(remote_kit.secret_names(kit), ['mail', 'payments'])
        self.assertTrue(remote_kit.set_secret(kit, 'mail', None))
        self.assertFalse(remote_kit.set_secret(kit, 'mail', None))
        self.assertEqual(remote_kit.secret_names(kit), ['payments'])
        with open(path, encoding='utf-8') as f:
            text = f.read()
        self.assertTrue(text.startswith('# The secrets of this deployment'))
        self.assertEqual(text.count('payments ='), 1)
        self.assertFalse(os.path.exists(path + '.new'))
        for name, value in (('two words', 'x'), ('1st', 'x'), ('', 'x'), ('n', ''), ('n', 'a\nb'), ('n', 'a\x00b'), ('../x', 'y')):
            with self.assertRaises(remote_kit.KitError):
                remote_kit.set_secret(kit, name, value)
        errors, _ = remote_kit.check(kit)
        self.assertEqual(errors, [])

    def test_the_tool_reads_the_file_as_the_library_does(self):
        path = os.path.join(self.work, 'secrets.txt')
        with open(path, 'wb') as f:
            f.write(b'# a note\r\n\r\n  Key.One = a = b \r\nbad name = x\r\n=nothing\r\nplain\r\nk2=\xc3\xa9t\xc3\xa9\rlast = z')
        self.assertEqual(remote_kit.read_secrets(path), {'key.one': 'a = b', 'k2': u'été', 'last': 'z'})
        body = self.handler('private command brReadSecrets')
        for line in ('if tLine is empty or char 1 of tLine is "#" then next repeat', 'put offset("=", tLine) into tAt',
                     'if tAt < 2 then next repeat', 'put brSecretName(char 1 to tAt - 1 of tLine) into tName'):
            self.assertIn(line, body)
        self.assertIn('if not matchText(pName, "^[a-z][a-z0-9._-]{0,63}\\z") then return empty', self.code)

    def test_the_secret_command_takes_no_value_on_its_command_line(self):
        kit = remote_kit.make(os.path.join(self.work, 'kit'))
        tool = os.path.join(REMOTE, 'remote_kit.py')
        done = subprocess.run([sys.executable, tool, 'secret', '--kit', kit, '--name', 'api'], input=b'from-the-pipe-123\n',
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60)
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertNotIn(b'from-the-pipe-123', done.stdout + done.stderr)
        self.assertEqual(remote_kit.read_secrets(os.path.join(kit, 'private', 'remote-secrets.txt')), {'api': 'from-the-pipe-123'})
        done = subprocess.run([sys.executable, tool, 'secret', '--kit', kit, '--list'], stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60)
        self.assertEqual(done.stdout.decode().split(), ['api'])
        done = subprocess.run([sys.executable, tool, 'secret', '--kit', kit, '--name', 'api', '--value', 'x'],
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60)
        self.assertNotEqual(done.returncode, 0)
        done = subprocess.run([sys.executable, tool, 'secret', '--kit', kit, '--name', 'api', '--remove'],
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60)
        self.assertEqual((done.returncode, remote_kit.secret_names(kit)), (0, []))

    def test_check_finds_a_secret_where_clients_can_get_it(self):
        kit = remote_kit.make(os.path.join(self.work, 'kit'))
        remote_kit.set_secret(kit, 'payments', 'key-0123456789abcdef')
        remote_kit.set_secret(kit, 'pin', '1234')
        with open(os.path.join(kit, 'site', 'app.js'), 'w', encoding='utf-8') as f:
            f.write('const key = "key-0123456789abcdef"; const pin = 1234;\n')
        errors, _ = remote_kit.check(kit)
        self.assertEqual([e for e in errors if 'secret' in e],
                         ['site/app.js holds the value of the secret "payments": anyone can read it there'])
        self.assertFalse(any('key-0123' in e for e in errors))
        os.remove(os.path.join(kit, 'site', 'app.js'))
        shutil.copyfile(os.path.join(kit, 'private', 'remote-secrets.txt'), os.path.join(kit, 'site', 'Remote-Secrets.txt'))
        errors, _ = remote_kit.check(kit)
        self.assertTrue(any('site/Remote-Secrets.txt is a secrets file where clients can get it' in e for e in errors), errors)
        os.remove(os.path.join(kit, 'site', 'Remote-Secrets.txt'))
        if os.name != 'nt':
            os.chmod(os.path.join(kit, 'private', 'remote-secrets.txt'), 0o640)
            errors, _ = remote_kit.check(kit)
            self.assertTrue(any('private/remote-secrets.txt can be read by other users of the server (mode 640)' in e for e in errors), errors)

    def test_deploy_leaves_an_applications_secrets_where_they_are(self):
        app = os.path.join(self.work, 'app')
        remote_kit.new(app, None)
        with open(os.path.join(app, 'private', 'remote-secrets.txt'), 'w', encoding='utf-8') as f:
            f.write('dev = a key of the developer\n')
        out = os.path.join(self.work, 'out')
        errors, warnings = remote_kit.deploy(app, out)
        self.assertEqual(errors, [])
        self.assertFalse(os.path.exists(os.path.join(out, 'private', 'remote-secrets.txt')))
        self.assertTrue(any('private/remote-secrets.txt of the application was not copied' in w for w in warnings), warnings)
        # the backup holds the stores, never the secrets
        remote_kit.set_secret(out, 'live', 'a key of the server')
        self.assertNotIn(b'a key of the server', remote_kit.backup_bytes(os.path.join(out, 'private', 'state')))

    # --- the kit's tool and extensions

    def extension(self, name='org.example.library.thing', platforms=('x86_64-linux', 'arm64-linux', 'universal-mac', 'x86_64-win32',
                                                                     'arm64-android', 'wasm32-emscripten'), lcs=False):
        folder = os.path.join(self.work, 'Extensions', name)
        os.makedirs(os.path.join(folder, 'licenses'))
        for item in (('manifest.xml',), ('licenses', 'LICENSE'), ('thing.lcb',), ('notes.md',)):
            with open(os.path.join(folder, *item), 'w') as f:
                f.write(item[-1])
        if lcs:
            with open(os.path.join(folder, 'thing.livecodescript'), 'w') as f:
                f.write('script "thing"\n')
        else:
            with open(os.path.join(folder, 'module.lcm'), 'wb') as f:
                f.write(b'\x00module')
            for platform in platforms:
                os.makedirs(os.path.join(folder, 'code', platform))
                with open(os.path.join(folder, 'code', platform, 'thing.so'), 'wb') as f:
                    f.write(platform.encode())
        return folder

    def test_an_extension_is_carried_with_its_licences_and_a_servers_libraries(self):
        kit = remote_kit.make(os.path.join(self.work, 'kit'))
        name, platforms = remote_kit.add_extension(kit, self.extension())
        self.assertEqual((name, platforms), ('org.example.library.thing', ['arm64-linux', 'universal-mac', 'x86_64-linux', 'x86_64-win32']))
        top = os.path.join(kit, 'private', 'extensions', name)
        self.assertEqual(sorted(os.listdir(top)), ['code', 'licenses', 'manifest.xml', 'module.lcm'])
        self.assertEqual(sorted(os.listdir(os.path.join(top, 'code'))), platforms)
        self.assertTrue(os.path.isfile(os.path.join(top, 'licenses', 'LICENSE')))
        # carried again, it is replaced whole
        with open(os.path.join(top, 'left-over'), 'w') as f:
            f.write('x')
        remote_kit.add_extension(kit, self.extension() if False else os.path.join(self.work, 'Extensions', name))
        self.assertFalse(os.path.exists(os.path.join(top, 'left-over')))
        errors, _ = remote_kit.check(kit)
        self.assertEqual(errors, [])

    def test_a_script_library_is_carried_as_its_one_script(self):
        kit = remote_kit.make(os.path.join(self.work, 'kit'))
        name, platforms = remote_kit.add_extension(kit, self.extension('thingHelpers', lcs=True))
        self.assertEqual((name, platforms), ('thingHelpers', None))
        self.assertEqual(sorted(os.listdir(os.path.join(kit, 'private', 'extensions', name))), ['licenses', 'manifest.xml', 'thing.livecodescript'])
        # a published library is no private script: it is not asked for
        # the mark, nor are its lines looked for in what is given out
        _, warnings = remote_kit.check(kit)
        self.assertFalse(any('thing.livecodescript' in w for w in warnings), warnings)

    def test_what_is_no_extension_is_not_carried(self):
        kit = remote_kit.make(os.path.join(self.work, 'kit'))
        phone = self.extension('org.example.phone', platforms=('arm64-android', 'universal-ios'))
        odd = os.path.join(self.work, 'Extensions', 'a name with spaces')
        os.makedirs(odd)
        with open(os.path.join(odd, 'module.lcm'), 'wb') as f:
            f.write(b'x')
        for folder in (phone, odd, os.path.join(kit, 'site'), os.path.join(self.work, 'nowhere')):
            with self.assertRaises(remote_kit.KitError):
                remote_kit.add_extension(kit, folder)
        self.assertFalse(os.path.exists(os.path.join(kit, 'private', 'extensions', 'org.example.phone')))

    def test_check_finds_an_extension_a_script_asks_for_and_the_deployment_lacks(self):
        kit = remote_kit.make(os.path.join(self.work, 'kit'))
        page = os.path.join(kit, 'site', 'remote.lc')
        with open(page, encoding='utf-8') as f:
            text = f.read()
        asks = ('remoteSetOption "passwordScheme", "argon2id"\n-- remoteUseExtension "org.example.in.a.comment"\n'
                'remoteUseExtension "org.example.library.thing"\nremoteSetOption "mailServer", "smtps://smtp.example.org"\nremoteServe')
        with open(page, 'w', encoding='utf-8') as f:
            f.write(text.replace('remoteServe', asks))
        errors, _ = remote_kit.check(kit)
        needed = sorted(e.split(' needs the extension ')[1].split(',')[0] for e in errors if ' needs the extension ' in e)
        self.assertEqual(needed, ['org.example.library.thing', 'org.openxtalk.library.curl', 'org.openxtalk.library.sodium'])
        self.assertTrue(all(e.startswith('site/remote.lc') for e in errors if ' needs the extension ' in e), errors)
        for name in needed:
            remote_kit.add_extension(kit, self.extension(name))
        errors, _ = remote_kit.check(kit)
        self.assertEqual(errors, [])
        # and one that is carried and is none
        os.makedirs(os.path.join(kit, 'private', 'extensions', 'half'))
        errors, _ = remote_kit.check(kit)
        self.assertEqual(errors, ['private/extensions/half has neither a module.lcm nor one script library: '
                                  'remoteUseExtension would refuse it'])

    def test_deploy_carries_the_extensions_it_is_given(self):
        app = os.path.join(self.work, 'app')
        remote_kit.new(app, None)
        out = os.path.join(self.work, 'out')
        errors, _ = remote_kit.deploy(app, out, extensions=[self.extension(), self.extension('thingHelpers', lcs=True)])
        self.assertEqual(errors, [])
        self.assertEqual(sorted(os.listdir(os.path.join(out, 'private', 'extensions'))), ['org.example.library.thing', 'thingHelpers'])
        # and by the command line, to a deployment that is there
        tool = os.path.join(REMOTE, 'remote_kit.py')
        done = subprocess.run([sys.executable, tool, 'extension', '--kit', out, '--from', self.extension('org.example.second')],
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60)
        self.assertEqual(done.returncode, 0, done.stderr)
        self.assertIn(b'remoteUseExtension "org.example.second"', done.stdout)
        self.assertTrue(os.path.isfile(os.path.join(out, 'private', 'extensions', 'org.example.second', 'module.lcm')))

    # --- calls out

    def test_remote_fetch_follows_no_redirect_and_asks_only_listed_hosts(self):
        body = self.handler('function remoteFetch pAddress, pOptions')
        self.assertIn('cuSetOption(tRequest, "followRedirects", 0) < 0', body)
        self.assertEqual(self.code.count('"followRedirects"'), 1)
        allowed = body.index('brFetchAllowed tParts')
        self.assertLess(body.index('put brFetchAddress(pAddress) into tParts'), allowed)
        for later in ('brCurlNeeded "remoteFetch"', 'cuRequestNew(', 'cuStart('):
            self.assertLess(allowed, body.index(later))
        # every request is the checked address, and ends
        self.assertEqual(body.count('cuRequestNew('), 1)
        self.assertIn('put cuRequestNew(tMethod, tParts["address"]) into tRequest', body)
        for option in ('"timeout"', '"connectTimeout"', '"maxBodyBytes"'):
            self.assertIn('cuSetOption(tRequest, ' + option, body)
        hosts = self.handler('private command brFetchAllowed pParts')
        self.assertIn('if not tAny then throw', hosts)
        self.assertNotIn('"*"', hosts.replace('"*."', ''))         # there is no "any host"

    def test_an_address_is_http_or_https_with_a_plain_host(self):
        body = self.handler('private function brFetchAddress pAddress')
        self.assertIn('if matchText(pAddress, "[\\x00-\\x20\\x7F\\\\]")', body)
        self.assertIn('"^([A-Za-z]+)://([A-Za-z0-9.-]+)(?::([0-9]{1,5}))?([/?#].*)?\\z"', body)
        self.assertIn('if tScheme is not among the items of "http,https" then return empty', body)
        # the pattern, tried as the engine's PCRE tries it
        pattern = re.compile(r'^([A-Za-z]+)://([A-Za-z0-9.-]+)(?::([0-9]{1,5}))?([/?#].*)?\Z')
        for address in ('http://user:pw@host/', 'http://good.example:80@evil.example/', 'http://[::1]/', 'http:///x',
                        'http://good.example%2eevil.example/', 'http://good.example:x/'):
            self.assertIsNone(pattern.match(address), address)
        self.assertEqual(pattern.match('https://Api.Example.com:8443/v1?x=1#f').group(2, 3), ('Api.Example.com', '8443'))

    def test_what_curl_says_of_a_failure_goes_to_nobody(self):
        body = self.handler('private function brFetchError pCode, pSaid')
        self.assertNotIn('return pSaid', body)
        self.assertEqual(set(re.findall(r'return "(\w+)"', body)), {'timeout', 'no_connection', 'no_such_host', 'not_trusted', 'too_long', 'failed'})

    def test_no_header_of_a_handler_can_be_two(self):
        body = self.handler('function remoteFetch pAddress, pOptions')
        self.assertIn('if not matchText(tName, "^[A-Za-z0-9][A-Za-z0-9-]{0,63}\\z") or tValue is an array or matchText(tValue, "[\\x00-\\x1F\\x7F]") then', body)
        self.assertIn('"host,content-length,transfer-encoding,connection,expect"', body)

    # --- mail through a mail server

    def test_a_letter_goes_to_a_mail_server_over_tls_or_not_at_all(self):
        body = self.handler('private function brMailByServer pServer, pFrom, pTo, pMessage')
        self.assertIn('cuSetOption(tRequest, "useSsl", 3) < 0', body)
        self.assertEqual(self.code.count('"useSsl"'), 1)
        self.assertIn('"^smtps?://[A-Za-z0-9]([A-Za-z0-9.-]*[A-Za-z0-9])?(:[0-9]{1,5})?/?\\z"', body)
        self.assertLess(body.index('cuSetOption(tRequest, "useSsl", 3)'), body.index('cuSetTextOption(tRequest, "password"'))
        # the address was checked before the server is given it, and
        # what the server said goes to the log alone
        mail = self.server[self.server.index('\ncommand remoteMail pTo, pSubject, pBody'):self.server.index('\nend remoteMail')]
        self.assertLess(mail.index('if not brIsAddress(pTo) then return "bad_address"'), mail.index('brMailByServer('))
        self.assertLess(mail.index('brMailCount(pTo, tLimit)'), mail.index('brMailByServer('))
        self.assertLess(mail.index('put brOption("mailFile", empty) into tFile'), mail.index('brMailByServer('))
        self.assertIn('return "mail_failed"', body)
        self.assertNotIn('return tSaid', body)

    # --- the check, the workflow and the words

    def test_the_linux_build_gives_the_check_the_builds_extensions(self):
        with open(os.path.join(REPO, '.github', 'workflows', 'build-linux.yml'), encoding='utf-8') as f:
            text = f.read()
        self.assertTrue('--extensions "$OXT_ROOT/Extensions"' in text, 'build-linux.yml gives the check no --extensions')
        check = repo_read('tools', 'ci', 'remote_check.py')
        self.assertTrue("check_tools(engine, work, results, args.repo, args.extensions)" in check)
        self.assertTrue("results.skip('tools: no --extensions folder was named" in check)

    def test_the_options_are_ones_the_library_takes(self):
        options = self.code[self.code.index('command remoteSetOption pName, pValue'):self.code.index('end remoteSetOption')]
        said = self.server[self.server.index('-- Options, all with safe values until set:'):self.server.index('-- Says what a handler takes')]
        for name in ('passwordScheme', 'mailServer', 'mailUser', 'mailPassword', 'extensionsPath', 'secretsFile', 'fetchHosts', 'caFile'):
            self.assertRegex(options, r'[",]%s[",]' % name)
            self.assertRegex(said, r'--   (\w+, )?%s\b' % name)
        for where, text in (('the README', read('README.md')),
                            ('the guide', repo_read('ide', 'Documentation', 'guides', 'Private Back Ends.md'))):
            for name in ('remoteUseExtension', 'remoteSecret', 'remoteFetch', 'passwordScheme', 'fetchHosts', 'mailServer',
                         'remote_kit.py secret', 'deploy --app', '--with'):
                self.assertTrue(name in text, '%s does not say %s' % (where, name))


class Files(unittest.TestCase):
    """Files travel as base64 inside a call: the page declares the
    parameter, the library holds it to a size and to kinds read from its
    own bytes, and keeps files beside the store."""

    def setUp(self):
        self.server = read('server', 'beyond-remote-server.livecodescript')
        self.js = read('client', 'beyond-remote.js')
        self.stack = repo_read('extensions', 'script-libraries', 'remoteclient', 'remoteclient.livecodescript')

    def test_the_server_library_has_the_file_handlers(self):
        for line in ('command remoteFilePut pStore, pKey, pData, pType', 'function remoteFileGet pStore, pKey',
                     'function remoteFileInfo pStore, pKey', 'function remoteFileKeys pStore',
                     'command remoteFileDelete pStore, pKey', 'function remoteFileKind pData',
                     'function remoteFileAnswer pData, pName, pType'):
            self.assertEqual(len(re.findall(r'(?m)^%s$' % re.escape(line), self.server)), 1, line)

    def test_a_file_is_bounded_whatever_a_page_says(self):
        self.assertIn('constant kMaxFileBytes = 16777216', self.server)
        self.assertIn('constant kFileKinds = "png,jpeg,gif,webp,pdf,zip"', self.server)
        for name in ('remoteFilePut', 'remoteFileAnswer'):
            body = self.server[self.server.index('\n%s ' % ('command ' + name if name == 'remoteFilePut' else 'function ' + name)):]
            body = body[:body.index('\nend ' + name)]
            self.assertIn('kMaxFileBytes', body, name)

    def test_a_file_parameter_is_checked_before_it_is_decoded(self):
        body = self.server[self.server.index('private function brParamsProblem'):]
        body = body[:body.index('\nend brParamsProblem')]
        self.assertLess(body.index('={0,2}\\z"'), body.index('base64Decode('))
        # its size is known from its length, before the bytes are made
        self.assertLess(body.index('if tBytes > tRule["max"] then'), body.index('base64Decode('))

    def test_files_have_a_store_of_the_library_s_own(self):
        self.assertIn('"remote.files" & return & pStore', self.server)

    def test_the_web_client_sends_and_reads_files(self):
        self.assertIn('fileParam: fileParam, fileBytes: fileBytes, fileBlob: fileBlob', self.js)
        self.assertIn("answer.beyondRemoteFile !== true", self.js)

    def test_the_stack_client_sends_and_reads_files(self):
        self.assertIn('function remoteFileParam pData', self.stack)
        self.assertIn('function remoteFileData pAnswer', self.stack)
        self.assertIn('if pAnswer["beyondRemoteFile"] is not true then return empty', self.stack)

    def test_both_clients_helpers_are_run_by_a_check(self):
        js = repo_read('tools', 'ci', 'remote-check', 'client-test.js')
        for name in ('js fileParam of bytes', 'js fileBytes', 'js fileBytes refuses what is not a file'):
            self.assertIn("check('%s'" % name, js)
        self.assertIn('on TestRemoteClientFiles', repo_read('extensions', 'script-libraries', 'remoteclient',
                                                              'tests', 'remoteclient.livecodescript'))

    def test_the_back_end_check_sends_keeps_and_reads_files(self):
        check = repo_read('tools', 'ci', 'remote_check.py')
        for row in ("files: a handler is given a file\\'s bytes, every one", 'files: a key is never a path here either',
                    "files: a user\\'s own files: one put, and given back to that user alone",
                    "files: the library\\'s own store is refused"):
            self.assertIn(row, check)

    def test_the_readme_and_the_guide_say_how(self):
        for text in (read('README.md'), repo_read('ide', 'Documentation', 'guides', 'Private Back Ends.md')):
            self.assertIn('## Files: pictures and documents', text)
            for word in ('remoteFilePut', 'remoteFileAnswer', 'BeyondRemote.fileParam', 'remoteFileParam', 'maxRequestBytes'):
                self.assertIn(word, text)


class Uploads(unittest.TestCase):
    """A call whose file comes as the request's own bytes after the call
    (application/octet-stream), and not as base64 text inside it: what
    the server takes for one, where the bytes may go, and what the
    clients send."""

    def setUp(self):
        self.server = read('server', 'beyond-remote-server.livecodescript')
        self.handle = self.server[self.server.index('private command brHandle @rStatus'):self.server.index('end brHandle')]
        self.js = read('client', 'beyond-remote.js')
        self.stack = repo_read('extensions', 'script-libraries', 'remoteclient', 'remoteclient.livecodescript')
        self.check = repo_read('tools', 'ci', 'remote_check.py')

    def test_an_upload_is_known_by_its_type_and_nothing_else_is_taken_but_json(self):
        self.assertIn('put (tType begins with "application/octet-stream") into tUpload', self.handle)
        self.assertIn('if not tUpload and not (tType begins with "application/json") then', self.handle)
        # (the refusal of any other type is the one there always was)
        self.assertIn('brAnswerError 415, "content_type", "Calls are sent as application/json."', self.handle)

    def test_it_is_in_everything_else_a_call(self):
        # the header, the limit of the address, the length, the depth of
        # the call and the session's token are looked at as for any call,
        # before the bytes are taken apart
        h = self.handle
        parts = h.index('if not brUploadParts(tRaw, sUploadData) then')
        for before in ('if tOrigin is not among the lines of sOptions["allowedOrigins"] then',
                       'if $_SERVER["HTTP_X_BEYOND_REMOTE"] is not kProtocol then',
                       'put brOverLimit("all", brOption("rateLimit", "600/60")) into tWait',
                       'if tLength > tMax then', 'if the number of bytes in tRaw > tMax then'):
            self.assertLess(h.index(before), parts, before)
        self.assertLess(parts, h.index('if brTooDeep(tRaw) then'))
        self.assertLess(h.index('put tRequest["file"] into sUploadPlace'), h.index('brRunCall tRequest, tShape, empty, rStatus, rBody, rHeaders'))

    def test_each_request_starts_with_no_upload(self):
        self.assertLess(self.handle.index('put empty into sUploadPlace'), self.handle.index('put $_SERVER["HTTP_ORIGIN"] into tOrigin'))
        self.assertLess(self.handle.index('put empty into sUploadData'), self.handle.index('put $_SERVER["HTTP_ORIGIN"] into tOrigin'))

    def test_the_length_of_the_call_is_plain_digits_in_bytes(self):
        parts = self.server[self.server.index('private function brUploadParts'):self.server.index('end brUploadParts')]
        self.assertIn('put byteOffset(numToByte(10), byte 1 to 8 of xRaw) into tEnd', parts)
        self.assertIn('if not matchText(tLength, "^[1-9][0-9]{0,6}\\z") then return false', parts)
        self.assertIn('if tStart + tLength > the number of bytes in xRaw then return false', parts)
        # (bytes, never characters: nothing of the file is read as text)
        self.assertNotRegex(parts, r'\bchars?\b|textDecode')

    def test_one_call_whose_place_for_the_file_was_left_null(self):
        h = self.handle
        self.assertIn('jsonKindOf(tShape, "file") is not "number"', h)
        self.assertIn('not matchText(tRequest["file"], "^[1-9][0-9]{0,2}\\z")', h)
        self.assertIn('jsonKindOf(tShape, "params") is not "sequence"', h)
        self.assertIn('if tRequest["file"] > kMaxParams then', h)
        self.assertIn('if jsonKindOf(tShape, "params" & return & tRequest["file"]) is not "null" then', h)
        # several calls in one request are no upload: the shape of one
        # call is asked for before "calls" is looked at
        self.assertLess(h.index('jsonKindOf(tShape, "call") is not "string" or jsonKindOf(tShape, "file") is not "number"'),
                        h.index('brBatch tRequest, tShape, rStatus, rBody'))

    def test_the_bytes_go_only_to_a_parameter_the_page_called_a_file(self):
        one = self.server[self.server.index('private command brOneCall'):self.server.index('end brOneCall')]
        self.assertIn('if sExposed[tCall]["params"][sUploadPlace]["kind"] is not "file" then', one)
        # and they meet that parameter's rule (how large, of what kinds)
        self.assertLess(one.index('put sUploadData into tP[sUploadPlace]'),
                        one.index('put brParamsProblem(sExposed[tCall]["params"], tP, tCount, sUploadPlace) into tWhy'))
        rules = self.server[self.server.index('private function brParamsProblem'):self.server.index('end brParamsProblem')]
        self.assertIn('if tIndex is pUploaded then', rules)
        self.assertIn('if the number of bytes of tValue > tRule["max"] then', rules)
        self.assertLess(rules.index('if tIndex is pUploaded then'),
                        rules.index('if tRule["kinds"] is not empty and remoteFileKind(tValue) is not among the items of tRule["kinds"] then'))
        # a batch is never an upload: its calls take no file from the request
        batch = self.server[self.server.index('private command brBatch '):self.server.index('end brBatch')]
        self.assertNotIn('sUpload', batch)

    def test_the_web_client_uses_xmlhttprequest_only_where_it_does_what_fetch_would(self):
        # (it cannot leave a cookie out, and it follows a redirect with
        # every header: never in token mode, never with a fetch of the
        # application's own)
        self.assertIn("var useXhr = !options.fetch && mode === 'cookie' && credentials !== 'omit' && typeof XMLHttpRequest === 'function';",
                      self.js)
        xhr = self.js[self.js.index('    function viaXhr('):self.js.index('    function send(name')]
        self.assertIn("xhr.withCredentials = credentials === 'include';", xhr)
        self.assertEqual(self.js.count('viaXhr('), 2)

    def test_the_web_client_sends_one_file_after_its_call(self):
        self.assertIn("body = new Blob([head.size + '\\n', head, job.file]);", self.js)
        self.assertIn("if (job) request.file = job.place;", self.js)
        self.assertIn("if (place) return Promise.reject(new TypeError('BeyondRemote: upload sends one file", self.js)
        self.assertIn("list[place - 1] = null;", self.js)
        # a server from before uploads (415, content_type) gets the file inside the call
        self.assertIn("else if (error.code === 'content_type') takesUploads = false;", self.js)
        self.assertIn('all[place - 1] = text;', self.js)

    def test_the_stack_client_sends_the_length_in_bytes(self):
        post = self.stack[self.stack.index('private function brcPost'):self.stack.index('end brcPost')]
        self.assertIn('put textEncode(pBody, "UTF-8") into tBody', post)
        self.assertIn('put textEncode((the number of bytes in tBody) & numToChar(10), "UTF-8") before tBody', post)
        self.assertIn('put pFile after tBody', post)
        self.assertIn('put "Content-Type: application/octet-stream" into tHeaders', post)
        upload = self.stack[self.stack.index('function remoteUpload pPlace, pName'):self.stack.index('end remoteUpload')]
        self.assertIn('if pPlace is an array or not matchText(pPlace, "^[1-9]\\z") or pPlace > the paramCount - 2 then', upload)
        self.assertIn('put "null" after tJSON', upload)
        self.assertIn('put jsonEncode(remoteFileParam(tData), "string") after tJSON', upload)

    def test_the_check_runs_uploads_on_every_road(self):
        main = self.check[self.check.index('def main(argv=None):'):]
        self.assertIn('check_uploads(engine, work, results, args.repo)', main)
        for leg in ('apache', 'nginx'):
            body = self.check[self.check.index('def check_%s(' % leg):]
            body = body[:body.index('\ndef ')]
            self.assertIn('upload_extras(kit)', body)
            self.assertIn('check_upload_served(%s.port, under)' % leg, body)
        # (IIS refuses one past its limit with a 404 of its own, 404.13)
        body = self.check[self.check.index('def check_iis('):]
        body = body[:body.index('\ndef ')]
        self.assertIn('upload_extras(kit)', body)
        self.assertIn('check_upload_served(port, under, refused=(404, 413))', body)
        self.assertIn('    upload_extras(kit)\n', self.check[self.check.index('def repeat_extras('):self.check.index('def check_repeat(')])
        self.assertIn('await uploads();', repo_read('tools', 'ci', 'remote-check', 'client-test.js'))
        self.assertIn('uploadChecks pUrl, $REMOTE_CHECK_LOSING', repo_read('tools', 'ci', 'remote-check', 'client-test.livecodescript'))
        self.assertIn("// Uploads (u.lc of the check", repo_read('tools', 'ci', 'remote-check', 'browser-test.js'))

    def test_the_web_servers_take_no_more_than_they_did(self):
        # (a site that takes larger files says so in its own settings, as
        # the guide shows; the kit's stay at a megabyte)
        self.assertIn('LimitRequestBody 1048576', read('webserver', 'apache-site.conf'))
        self.assertIn('client_max_body_size 1m;', read('webserver', 'nginx-site.conf'))
        self.assertIn('\tmax_size 1MiB\n', read('webserver', 'caddy-site.conf'))
        self.assertIn('<requestLimits maxAllowedContentLength="1048576" />', read('webserver', 'iis-web.config'))


class FileLinks(unittest.TestCase):
    """Links to files (remoteFileLink): a signed address that the page
    answers a GET for with the file. What the library's text must keep
    saying; what a link does is tools/ci/remote_check.py's to run
    (check_links)."""

    def setUp(self):
        self.server = read('server', 'beyond-remote-server.livecodescript')
        self.js = read('client', 'beyond-remote.js')
        self.stack = repo_read('extensions', 'script-libraries', 'remoteclient', 'remoteclient.livecodescript')
        self.check = repo_read('tools', 'ci', 'remote_check.py')

    def body(self, first, name):
        text = self.server[self.server.index('\n' + first):]
        return text[:text.index('\nend ' + name + '\n')]

    def test_the_library_has_the_two_handlers_and_their_limits(self):
        for line in ('function remoteFileLink pStore, pKey, pSeconds, pOptions', 'command remoteForgetLinks'):
            self.assertEqual(len(re.findall(r'(?m)^%s$' % re.escape(line), self.server)), 1, line)
        for line in ('constant kLinkStore = "remote.link"', 'constant kLinkSeconds = 300', 'constant kLinkMostSeconds = 604800',
                     'constant kLinkContext = "beyond-remote link 1"'):
            self.assertIn(line, self.server)
        made = self.body('function remoteFileLink ', 'remoteFileLink')
        self.assertIn('if pSeconds is not an integer or pSeconds < 1 or pSeconds > kLinkMostSeconds then', made)
        self.assertIn('if tOption is not among the items of "download,name,page" then', made)
        # only a file of an application's own store, by the name files are kept under
        self.assertLess(made.index('brStoreCheckName pStore, "remoteFileLink"'), made.index('brFileStore(pStore)'))
        # a page is a file's name and never a path or another site
        self.assertIn(r'not matchText(tPage, "^[A-Za-z0-9][A-Za-z0-9._-]{0,99}\z")', made)
        self.assertIn('if sInHook is true or sInTask is true or brPageName() is empty then', made)

    def test_no_file_no_link_and_no_key(self):
        # a server whose handlers only ever ask for links to files that
        # are not there stays one that answers a GET as before
        made = self.body('function remoteFileLink ', 'remoteFileLink')
        self.assertLess(made.index('if tFile is empty then return empty'), made.index('brLinkKey(true)'))
        self.assertEqual(made.count('brLinkKey('), 1)

    def test_a_request_is_a_link_s_only_where_a_link_was_ever_made(self):
        asked = self.body('private function brLinkAsked', 'brLinkAsked')
        self.assertIn('if brLinkText() is empty then return false', asked)
        self.assertIn('return brLinkKey(false) is not empty', asked)
        text = self.body('private function brLinkText', 'brLinkText')
        self.assertIn('is not among the items of "GET,HEAD" then return empty', text)
        self.assertIn(r'"(?:^|&)l=([A-Za-z0-9._-]{1,700})(?:&|\z)"', text)
        serve = self.body('command remoteServe\n', 'remoteServe')
        # before anything of a call: no session, no body read, no JSON
        self.assertLess(serve.index('if brLinkAsked() then'), serve.index('brHandle tStatus, tBody, tHeaders'))
        at = serve.index('if brLinkAsked() then')
        self.assertIn('brServeLink tStarted\n      exit remoteServe', serve[at:at + 120])
        hook = self.body('command remoteServeHook ', 'remoteServeHook')
        self.assertNotIn('brLinkAsked', hook)          # (a webhook's page answers no link)

    def test_the_key_is_made_once_under_the_store_s_lock(self):
        key = self.body('private function brLinkKey', 'brLinkKey')
        self.assertIn('if pMake is not true then return empty', key)
        lock, again = key.index('brStoreLock kLinkStore'), key.index('brStoreGet(kLinkStore, "key"', key.index('brStoreLock kLinkStore'))
        make, put, unlock = key.index('randomBytes(32)'), key.index('brStorePut kLinkStore, "key"'), key.index('brStoreUnlock kLinkStore')
        self.assertTrue(lock < again < make < put < unlock, (lock, again, make, put, unlock))
        forget = self.body('command remoteForgetLinks', 'remoteForgetLinks')
        # a new key, not none: an old link is told it is no link, where
        # with no key it would be told that calls are sent with POST
        self.assertIn('randomBytes(32)', forget)
        self.assertIn('brStorePut kLinkStore, "key", tKey', forget)
        self.assertNotIn('brStoreDelete', forget)

    def test_the_signature_is_looked_at_before_anything_the_link_says(self):
        look = self.body('private command brLinkFile', 'brLinkFile')
        mac = look.index('if not brSameText(tMac, brBase64Url(brLinkMac(tSigned, tSecret))) then')
        shape = look.index(r'if not matchText(tUntil, "^[0-9]{1,12}\z")')
        over = look.index('if the seconds > tUntil then')
        read_at = look.index('brStoreRead(')
        self.assertTrue(mac < shape < over < read_at, (mac, shape, over, read_at))
        self.assertIn('put item 1 to 4 of pText into tSigned', look)
        self.assertIn('if the number of items of pText is not 5 then', look)
        self.assertIn('return remoteHmac(textEncode(kLinkContext & numToChar(10) & pText, "UTF-8"), textEncode(pKey, "UTF-8"), "bytes")',
                      self.server)
        # compared in a time that tells nothing, as a sign-in token is
        self.assertIn('private function brSameText pA, pB', self.server)

    def test_only_a_picture_is_shown_and_the_type_is_the_bytes_own(self):
        look = self.body('private command brLinkFile', 'brLinkFile')
        kinds = look[look.index('switch tKind'):look.index('end switch')]
        shown = kinds[:kinds.index('break')]
        self.assertEqual(re.findall(r'case "(\w+)"', shown), ['png', 'jpeg', 'gif', 'webp'])
        self.assertEqual(kinds.count('into tShown'), 1)
        self.assertIn('put (tFlags is not "d") into tShown', shown)
        self.assertIn('put false into tShown', look[:look.index('switch tKind')])
        # what the application called a file is believed for plain text,
        # sound and film, and for nothing a browser would run
        rest = kinds[kinds.index('default'):]
        self.assertIn('if rType is "text/plain" then', rest)
        self.assertIn(r'else if not matchText(rType, "^(audio|video)/[a-z0-9][a-z0-9.+-]{0,60}\z") then', rest)
        self.assertIn('put "application/octet-stream" into rType', rest)
        self.assertNotIn('html', kinds.lower())
        self.assertNotIn('svg', kinds.lower())

    def test_every_answer_is_kept_from_being_a_page(self):
        serve = self.body('private command brServeLink', 'brServeLink')
        for line in ('put header "X-Content-Type-Options: nosniff"', 'put header "Content-Security-Policy: sandbox; default-src \'none\'"',
                     'put header "Referrer-Policy: no-referrer"'):
            self.assertEqual(serve.count(line), 1, line)
            self.assertNotIn('if ', serve[serve.rindex('\n', 0, serve.index(line)):serve.index(line)])
        both = serve + self.body('private command brLinkFile', 'brLinkFile')
        for never in ('start session', '$_SESSION', '$_COOKIE', 'Set-Cookie', 'Access-Control-Allow-Credentials', 'brReadBody'):
            self.assertNotIn(never, both, never)
        # the limit of the address, the audit file and the log hold for a link
        self.assertIn('brOverLimit("all", brOption("rateLimit", "600/60"))', serve)
        self.assertIn('brAudit tStatus, empty, the milliseconds - pStarted', serve)
        self.assertIn('if tWhy is not empty then get brLog("link", "refused:" && tWhy)', serve)

    def test_a_name_cannot_be_a_header_s_line(self):
        name = self.body('private function brLinkName', 'brLinkName')
        self.assertIn('if matchText(tChar, "[A-Za-z0-9._ -]") then', name)
        self.assertIn('repeat while char 1 of tName is "."', name)
        look = self.body('private command brLinkFile', 'brLinkFile')
        # the name is cleaned again when it is read, whatever was signed
        self.assertLess(look.index('put brLinkName(tName) into tName'), look.index('Content-Disposition:'))

    def test_the_tryout_server_tells_a_head_the_length_a_page_said(self):
        # python stands in for the engine: it runs the request's body,
        # which prints what a page would
        work = tempfile.mkdtemp(prefix='remote-links-test-')
        self.addCleanup(shutil.rmtree, work, True)
        kit = remote_kit.make(os.path.join(work, 'kit'))
        httpd = remote_kit.server(kit, sys.executable, 0)
        threading.Thread(target=httpd.serve_forever, daemon=True).start()
        self.addCleanup(httpd.server_close)
        self.addCleanup(httpd.shutdown)
        page = ('import os, sys\n'
                'sys.stdout.buffer.write(b"Status: %s\\r\\nContent-Type: image/png\\r\\n%s\\r\\n")\n'
                'if os.environ["REQUEST_METHOD"] != "HEAD": sys.stdout.buffer.write(b"%s")\n')

        def ask(method, status, length, sent):
            conn = http.client.HTTPConnection('127.0.0.1', httpd.server_address[1], timeout=60)
            try:
                conn.request(method, '/remote.lc', body=(page % (status, length, sent)).encode('ascii'))
                r = conn.getresponse()
                return r.status, r.getheader('Content-Length'), r.read()
            finally:
                conn.close()
        self.assertEqual(ask('GET', '200 OK', 'Content-Length: 7\\r\\n', '1234567'), (200, '7', b'1234567'))
        self.assertEqual(ask('HEAD', '200 OK', 'Content-Length: 7\\r\\n', '1234567'), (200, '7', b''))
        # a GET's length is what was sent, whatever the page said
        self.assertEqual(ask('GET', '200 OK', 'Content-Length: 99\\r\\n', '123'), (200, '3', b'123'))
        self.assertEqual(ask('HEAD', '200 OK', '', ''), (200, '0', b''))
        self.assertEqual(ask('HEAD', '200 OK', 'Content-Length: many\\r\\n', ''), (200, '0', b''))
        self.assertEqual(ask('GET', '304 Not Modified', '', ''), (304, None, b''))
        self.assertEqual(ask('GET', '206 Partial Content', 'Content-Length: 3\\r\\n', '234'), (206, '3', b'234'))

    def test_apache_is_told_to_believe_the_length_of_a_link_and_of_nothing_else(self):
        apache = read('webserver', 'apache-site.conf')
        rules = [line.strip() for line in apache.splitlines() if line.strip() and not line.strip().startswith('#')]
        at = rules.index('<IfModule setenvif_module>')
        self.assertEqual(rules[at + 1], 'SetEnvIfExpr "%{QUERY_STRING} =~ /(^|&)l=[A-Za-z0-9._-]+(&|$)/" ap_trust_cgilike_cl')
        self.assertEqual(rules[at + 2], '</IfModule>')
        self.assertEqual(apache.count('ap_trust_cgilike_cl'), 1)
        self.assertEqual(len([line for line in rules if 'SetEnv' in line]), 1)
        # a site with .htaccess alone is not given a line its host may refuse
        for folder in sorted(os.listdir(os.path.join(REPO, 'tools', 'remote', 'sample'))):
            path = os.path.join(REPO, 'tools', 'remote', 'sample', folder, 'site', '.htaccess')
            if os.path.isfile(path):
                with open(path, encoding='utf-8') as f:
                    self.assertNotIn('SetEnv', f.read(), folder)
        self.assertIn("self.setenvif = os.path.isfile(os.path.join(modules, 'mod_setenvif.so'))", self.check)
        self.assertIn('check_link_served(apache.port, under, length=apache.setenvif)', self.check)
        self.assertIn('check_link_served(nginx.port, under)', self.check)

    def test_the_web_client_makes_an_address_of_a_link_alone(self):
        self.assertIn(r"var FILE_LINK = /^[A-Za-z0-9][A-Za-z0-9._-]{0,99}\?l=[A-Za-z0-9._-]{1,700}$/;", self.js)
        made = self.js[self.js.index('      linkUrl: function (link) {'):]
        made = made[:made.index('\n      },\n')]
        self.assertLess(made.index("if (typeof link !== 'string' || !FILE_LINK.test(link)) {"), made.index('return '))
        self.assertIn('throw new TypeError(', made)
        self.assertIn("var page = String(url).replace(/[?#].*$/, '');", made)
        self.assertIn("return page.slice(0, page.lastIndexOf('/') + 1) + link;", made)
        self.assertIn('  linkUrl(link: string): string;', read('client', 'beyond-remote.d.ts'))
        self.assertIn('`remote.linkUrl(link)`', read('client', 'README.md'))

    def test_the_stack_client_does_the_same(self):
        made = self.stack[self.stack.index('\nfunction remoteLinkUrl pLink\n'):]
        made = made[:made.index('\nend remoteLinkUrl\n')]
        self.assertIn('if pLink is an array then return empty', made)
        self.assertIn(r'if not matchText(pLink, "^[A-Za-z0-9][A-Za-z0-9._-]{0,99}\?l=[A-Za-z0-9._-]{1,700}\z") then return empty', made)
        self.assertLess(made.index('matchText(pLink'), made.index('sConn[sCurrent]["url"]'))
        tests = repo_read('extensions', 'script-libraries', 'remoteclient', 'tests', 'remoteclient.livecodescript')
        self.assertIn('on TestRemoteClientLinks', tests)
        # a "#" in a test's name ends the name for the runner, which then
        # waits for a test that never ends (found 2026-12-15)
        for line in tests.splitlines():
            found = re.match(r'\s*TestAssert "([^"]*)"', line)
            if found:
                self.assertNotIn('#', found.group(1), line)

    def test_the_checks_run_a_link_from_outside(self):
        for row in ("'links: before a link is made, a GET that looks like one is the GET it always was'",
                    "'links: the first links, made at once, are all good (one key was made)'",
                    "'links: the signature is the HMAC-SHA256 of the text under the kept key'",
                    "'links: a changed link gets no file: %s' % name",
                    "'links: %s is handed over to be saved, never shown as a page of the site' % name",
                    "'links: a link to a user\\'s own file gives it to whoever has the link, signed in or not'",
                    "'links: links count against the address\\'s limit (rateLimit)'",
                    "'links: in a webhook\\'s handler a link with no page named is a mistake, said in the log'",
                    "'links: ends every link given out before it'",
                    "'links: three megabytes come whole, and a hundred thousand bytes from their middle'"):
            self.assertIn(row, self.check)
        self.assertIn('        check_links(engine, work, results, args.repo)\n', self.check)
        browser = repo_read('tools', 'ci', 'remote-check', 'browser-test.js')
        for row in ("'a link: a picture shows in an <img>, with no call and no script of the page fetching it'",
                    "'a link: and ' + name + ' never became the page'", "'a link: sound plays in an <audio>'"):
            self.assertIn(row, browser)
        self.assertIn("check('js link: the address gives the file to a fetch with no header of the client\\'s'",
                      repo_read('tools', 'ci', 'remote-check', 'client-test.js'))
        self.assertIn('check "xtalk link: the address gives the file, with no call and no sign-in"',
                      repo_read('tools', 'ci', 'remote-check', 'client-test.livecodescript'))

    def test_the_readme_and_the_guide_say_what_a_link_is_and_is_not(self):
        for text in (read('README.md'), repo_read('ide', 'Documentation', 'guides', 'Private Back Ends.md')):
            self.assertIn('## Links to files: a picture in a page, a download', text)
            for words in ('remoteFileLink(remoteMine("pictures"), "portrait", 600)', '**Whoever has the link has the file until the link runs out**',
                          "remote.linkUrl(await remote.call('portraitLink'))", 'remoteLinkUrl(remoteCall("portraitLink"))',
                          '**`remoteForgetLinks` ends every link at once**', '**A server that makes no link answers as it always did.**',
                          'put "remote.lc" into tOptions["page"]', '16 MB a file at the very'):
                self.assertIn(words, text)
        readme = read('README.md')
        self.assertIn('- **A link gives one file, whole or not at all, and never as a page of', readme)
        self.assertIn('A link to a file (`remoteFileLink`) is no call either', readme)
        self.assertIn('remoteFileLink(store, key, seconds)', repo_read('CHANGELOG.md'))
        self.assertIn('- **Links to files** (`remoteFileLink`, `remoteForgetLinks`)', read('PLAN.md'))


class MacQuestion(unittest.TestCase):
    """A question macOS puts up during the check (seen on the Intel
    runner) is logged and closed on a runner, so that it is not over the
    IDE's windows in the steps after; nowhere else is anything done."""

    def setUp(self):
        self.saved = (remote_check.sys.platform, remote_check.subprocess.run, os.environ.get('GITHUB_ACTIONS'))
        self.ran = []

    def tearDown(self):
        remote_check.sys.platform, remote_check.subprocess.run = self.saved[0], self.saved[1]
        if self.saved[2] is None:
            os.environ.pop('GITHUB_ACTIONS', None)
        else:
            os.environ['GITHUB_ACTIONS'] = self.saved[2]

    def fake(self, open_question):
        class Done(object):
            def __init__(self, code, out=b''):
                self.returncode, self.stdout = code, out

        def run(argv, **kw):
            self.ran.append(argv[0])
            if argv[0] in ('pgrep', 'pkill'):
                return Done(0 if open_question else 1)
            if argv[0] == 'osascript':
                return Done(0, b'"python3" would like to do a thing. [Allow] | ')
            raise AssertionError(argv)
        remote_check.subprocess.run = run

    def test_nothing_is_done_off_a_mac_or_off_a_runner(self):
        self.fake(True)
        os.environ['GITHUB_ACTIONS'] = 'true'
        remote_check.sys.platform = 'linux'
        self.assertFalse(remote_check.mac_question(self.fail, 'now'))
        remote_check.sys.platform = 'darwin'
        os.environ.pop('GITHUB_ACTIONS')
        self.assertFalse(remote_check.mac_question(self.fail, 'now'))
        self.assertEqual(self.ran, [])

    def test_no_question_no_words(self):
        self.fake(False)
        os.environ['GITHUB_ACTIONS'] = 'true'
        remote_check.sys.platform = 'darwin'
        self.assertFalse(remote_check.mac_question(self.fail, 'now'))
        self.assertEqual(self.ran, ['pgrep'])

    # (ui_tour's closing of the question is a Mac's, written for posix)
    @unittest.skipUnless(os.name == 'posix', 'the question is closed on a Mac only')
    def test_a_question_is_logged_with_its_words_and_closed(self):
        self.fake(True)
        os.environ['GITHUB_ACTIONS'] = 'true'
        remote_check.sys.platform = 'darwin'
        said = []
        self.assertTrue(remote_check.mac_question(said.append, 'after a test'))
        self.assertEqual(self.ran, ['pgrep', 'osascript', 'pkill'])
        self.assertIn('after a test', said[0])
        self.assertIn('would like to do a thing. [Allow]', said[0])

    def test_the_check_looks_after_every_leg_that_runs_an_engine_with_windows(self):
        text = repo_read('tools', 'ci', 'remote_check.py')
        self.assertGreaterEqual(text.count('mac_question(log, '), 6)


class Connections(unittest.TestCase):
    """Connections of their own in the client library: opt in with a name,
    and a stack that never names one shares the default connection as
    before."""

    def setUp(self):
        self.text = repo_read('extensions', 'script-libraries', 'remoteclient', 'remoteclient.livecodescript')

    def test_remote_connect_takes_the_name_third(self):
        self.assertIn('command remoteConnect pUrl, pMode, pName\n', self.text)

    def test_every_send_names_its_connection(self):
        for line in self.text.split('\n'):
            if re.search(r'\bbrc(Invoke|Send|SendTwice|Post)\(', line) and not line.startswith('private function'):
                # (after the connection, only the call's key, and for an
                # upload the file's place and its bytes)
                self.assertRegex(line, r'(sCurrent|tCall\["conn"\]|pConn|tConn)(, (pKey|tCall\["key"\]|empty))?'
                                       r'(, (pPlace|pPlace is not empty|true), (pFile|tData|empty))?\)', line)

    def test_no_state_of_one_server_is_left_outside_the_connections(self):
        for old in ('sUrl', 'sToken', 'sCookies', 'sMode', 'sSignIn'):
            self.assertNotRegex(self.text, r'\b%s\b' % old)

    def test_a_queued_call_keeps_the_connection_it_was_made_on(self):
        self.assertIn('put sCurrent into sQueue[tId]["conn"]', self.text)

    def test_the_player_and_the_desk_keep_their_own(self):
        for path, name in ((('player', 'remote-player.livecodescript'), 'BeyondRemotePlayer'),
                           (('sample', 'quote', 'client', 'quote-desk.livecodescript'), 'QuoteDesk')):
            code = read(*path)
            self.assertIn('constant kConnection = "%s"' % name, code)
            self.assertRegex(code, r'remoteConnect \w+, \w+, kConnection|remoteConnect \w+, "cookie", kConnection')
            lines = code.split('\n')
            for i, line in enumerate(lines):
                if line.strip().startswith('remoteCallAsync '):
                    before = [l.strip() for l in lines[max(0, i - 4):i]]
                    self.assertTrue(any(l.endswith('UseConnection') for l in before), (path, i, line))
            # an older client library has no remoteUseConnection: it is tried
            self.assertRegex(code, r'try\n\s+if kConnection is among the lines of remoteConnections\(\) then')


class TimeoutAndRetries(unittest.TestCase):
    """A timeout and retries in the client library: none unless a script
    sets them, so a call goes and fails as before."""

    def setUp(self):
        self.text = repo_read('extensions', 'script-libraries', 'remoteclient', 'remoteclient.livecodescript')

    def test_the_engine_timeout_is_set_only_while_a_call_waits(self):
        sets = re.findall(r'set the socketTimeoutInterval to (\S+)', self.text)
        self.assertEqual(sets, ['round(tTimeout', 'tOldTimeout'])
        self.assertIn('if tTimeout is not empty then set the socketTimeoutInterval to tOldTimeout', self.text)

    def test_a_timeout_is_its_own_error_only_when_one_was_set(self):
        self.assertIn('if tAnswer is empty and tTimeout is not empty and tResult contains "timeout" then', self.text)

    def test_only_a_call_with_no_answer_is_sent_again(self):
        # (and one the server says it is still working on: the first try,
        # which this side gave up on; see class CallsOnce)
        self.assertIn('if sError["code"] is not among the items of "network,timeout,once_running" then exit repeat', self.text)
        self.assertIn('if sConn[pConn]["url"] is not tUrl then exit repeat', self.text)
        # several calls in one request: the request, when it got no answer
        self.assertIn('if tCode is not among the items of "network,timeout" or tLeft < 1 then return empty', self.text)

    def test_the_desk_retries_only_calls_that_look_something_up(self):
        desk = read('sample', 'quote', 'client', 'quote-desk.livecodescript')
        calls = re.search(r'remoteSetRetries 2, 400, "([^"]+)"', desk).group(1).split(',')
        self.assertEqual(sorted(calls), sorted(['remote.hello', 'quoteFor', 'loyaltyQuote', 'priceLadder', 'account',
                                                'savedQuotes']))
        for harmful in ('signIn', 'signOut', 'saveQuote', 'forgetQuote'):
            self.assertNotIn(harmful, calls)

    def test_the_options_outlive_remote_connect(self):
        self.assertIn('constant kOptionKeys = "timeout,retries,retryWait,retryCalls"', self.text)


class CallsOnce(unittest.TestCase):
    """Calls that are run once for a key (remoteOnce): what the source
    must keep. The engine's part is remote_check.py's check_repeat."""

    def setUp(self):
        self.server = read('server', 'beyond-remote-server.livecodescript')
        self.code = '\n'.join(code_lines(self.server))
        self.js = read('client', 'beyond-remote.js')
        self.stack = repo_read('extensions', 'script-libraries', 'remoteclient', 'remoteclient.livecodescript')

    def handler(self, name):
        """The code of the handler of this name."""
        start = re.search(r'(?m)^(private )?(command|function) %s\b' % re.escape(name), self.code).start()
        return self.code[start:self.code.index('\nend ' + name, start)]

    def test_only_a_handler_the_page_named_looks_at_a_key(self):
        body = self.handler('brOneCall')
        self.assertEqual(body.count('pRequest["once"]'), 1)
        asked = body.index('if sExposed[tCall]["once"] is true and jsonKindOf(pShape, pPath & "once") is not among the items of ",null" then')
        self.assertLess(asked, body.index('pRequest["once"]'))
        # and remoteOnce names only what was exposed
        once = self.handler('remoteOnce')
        self.assertLess(once.index('if tName is not among the keys of sExposed then'), once.index('put true into sExposed[tName]["once"]'))
        self.assertIn('throw "remoteOnce: not exposed:" && tName', once)

    def test_a_key_is_text_of_a_plain_shape_here_and_in_both_clients(self):
        body = self.handler('brOneCall')
        self.assertIn('if jsonKindOf(pShape, pPath & "once") is not "string" or not matchText(tKey, "^[A-Za-z0-9_-]{16,128}\\z") then', body)
        self.assertIn('var CALL_KEY = /^[A-Za-z0-9_-]{16,128}$/;', self.js)
        self.assertIn('return matchText(pKey, "^[A-Za-z0-9_-]{16,128}\\z")', self.stack)
        # (a key is refused in the client, before anything is sent)
        self.assertIn("if (typeof key !== 'string' || !CALL_KEY.test(key)) return Promise.reject(new TypeError(KEY_WORDS));", self.js)
        self.assertIn("if (typeof item.once !== 'string' || !CALL_KEY.test(item.once)) throw new TypeError(KEY_WORDS);", self.js)
        self.assertEqual(self.stack.count('if not brcCallKey(pKey) then'), 3)

    def test_what_is_refused_before_the_handler_keeps_nothing(self):
        # the key is claimed after every gate, right before the handler
        body = self.handler('brOneCall')
        claim = body.index('if not brOnceBegin(tCall, tKey, tP, tCount, rStatus, rBody, rHeaders) then')
        for gate in ('brOverLimit(', 'The session token is missing or old.', 'if not remoteHasRole(tRole) then', 'brParamsProblem(',
                     'put brAppHandlerKind(tCall) into tKind'):
            self.assertLess(body.index(gate), claim, gate)
        self.assertLess(claim, body.index('dispatch function tCall to stack sAppStack'))

    def test_a_key_that_cannot_be_kept_runs_nothing(self):
        begin = self.handler('brOnceClaim')
        refused = begin.index('refused: a call with a key, and no state folder that can be written to keep it by')
        self.assertLess(begin.index('if tFolder is empty then'), refused)
        self.assertLess(refused, begin.index('create folder tClaim'))
        self.assertLess(refused, begin.index('return true'))
        # only a claim that was made lets the handler run
        self.assertEqual(begin.count('return true'), 1)
        self.assertLess(begin.index('if tWhy is empty and there is a folder tClaim then'), begin.index('exit repeat'))
        self.assertEqual(begin.count('exit repeat'), 1)

    def test_a_record_is_named_by_a_digest_of_the_user_and_the_key(self):
        begin = self.handler('brOnceBegin')
        self.assertIn('get binaryDecode("H*", messageDigest(textEncode(tUser & return & pKey, "UTF-8"), "sha-256"), tName)', begin)
        self.assertIn('return brOnceClaim("once", tName, brOnceDigest(pCall, pParams, pCount), tUserHex, pCall, false, rStatus, rBody, rHeaders)',
                      begin)
        claim = self.handler('brOnceClaim')
        self.assertIn('put tFolder & "/" & pName into tFile', claim)
        self.assertIn('put brStateFolder(pPart) into tFolder', claim)
        # (so no name of a file is a request's: see ServerLibrarySource)
        for name in ('brOnceBegin', 'brOnceClaim', 'brOnceReplay', 'brOnceFinish', 'brOnceAbandon', 'brOnceOver', 'brSweepOnce',
                     'brSweepKept', 'brForgetOnce'):
            self.assertNotIn('$_', self.handler(name), name)

    def test_a_calls_claim_is_never_taken_over_before_its_time_is_over(self):
        # (a webhook's is, once its request is long gone: class Webhooks)
        self.assertIn('rHeaders)', self.handler('brOnceBegin'))
        self.assertIn(', pCall, false, rStatus, rBody, rHeaders)', self.handler('brOnceBegin'))
        claim = self.handler('brOnceClaim')
        self.assertEqual(claim.count('if tAge > tLifetime or (pRetake is true and tAge > kOnceRunSeconds) then'), 1)
        # (the one claim this handler deletes is its own, made beside a
        # record that was just kept)
        self.assertEqual(claim.count('delete folder'), 1)
        self.assertIn('if brOnceTakeAway(tFolder, pName & ".run", tTime) then', claim)

    def test_one_request_at_a_time_takes_a_dead_requests_claim_away(self):
        # each makes a mark of its own, named by the claim's time, and
        # then looks for the marks of others; the one that goes on
        # deletes the claim only while it is the claim it saw
        take = self.handler('brOnceTakeAway')
        mine = take.index('create folder (pFolder & "/" & tMine)')
        look = take.index('repeat for each line tLine in folders(pFolder, "detailed")')
        others = take.index('if not tOthers then')
        second = take.index('if brOnceClaimTime(pFolder, pClaim) is pTime then')
        gone = take.index('delete folder (pFolder & "/" & pClaim)')
        self.assertTrue(mine < look < others < second < gone < take.index('delete folder (pFolder & "/" & tMine)'))
        self.assertIn('put pClaim & ".old-" & pTime & "-" into tStem', take)
        self.assertIn('get binaryDecode("H*", randomBytes(8), tHex)', take)
        self.assertEqual(take.count('delete folder (pFolder & "/" & pClaim)'), 1)
        # no mark of another request is deleted, but one left over a
        # minute ago, and that only once the claim is gone
        self.assertEqual(take.count('delete folder'), 3)
        left = take.index('if item 5 of tLine is a number and the seconds - item 5 of tLine > kOnceOldSeconds then')
        self.assertLess(left, take.index('put tName & return after tLeft'))
        self.assertLess(take.index('put tName & return after tLeft'), take.index('put true into tOthers'))
        self.assertLess(take.index('if tGone then'), take.index('delete folder (pFolder & "/" & tName)'))
        self.assertIn('if tWhy is not empty or there is no folder (pFolder & "/" & tMine) then return false', take)

    def test_a_request_that_did_not_take_the_claim_looks_again_before_it_answers(self):
        # found by the check: of several tries at once, one was told
        # "unfinished" from the age it had read before another took
        # the claim away and answered
        claim = self.handler('brOnceClaim')
        take = claim.index('if brOnceTakeAway(tFolder, pName & ".run", tTime) then')
        wait = claim.index('if the milliseconds < tUntil then', take)
        again = claim.index('put brOnceClaimAge(tFolder, pName & ".run") into tAge', wait)
        told = claim.index('if tAge > kOnceRunSeconds then')
        self.assertTrue(take < wait < again < told)
        between = claim[take:again]
        self.assertEqual(between.count('next repeat'), 2)
        self.assertNotIn('brAnswerError', between)
        # the sweep takes an old claim away the same way
        self.assertIn('get brOnceTakeAway(tFolder, tName, item 5 of tLine)', self.handler('brSweepKept'))
        self.assertEqual(self.handler('brSweepKept').count('delete folder'), 2)

    def test_the_answer_is_written_beside_the_record_moved_in_and_then_the_claim_goes(self):
        finish = self.handler('brOnceFinish')
        write = finish.index('put tData into url ("binfile:" & tTemp)')
        move = finish.index('rename file tTemp to tFile')
        self.assertLess(write, move)
        self.assertLess(move, finish.index('delete folder (tFile & ".run")'))
        # (an answer that could not be kept leaves the claim: nothing runs again)
        self.assertLess(finish.index('if tWhy is not empty or there is no file tFile then'), finish.index('exit brOnceFinish\nend if'))
        self.assertIn('brPrivateMask()', finish)
        self.assertIn('brPrivateMask()', self.handler('brOnceClaim'))

    def test_a_kept_answer_was_looked_through_for_secrets_first(self):
        run = self.handler('brRunCall')
        self.assertLess(run.index('put brSecretIn(rBody) into tLeaked'), run.index('brOnceFinish rStatus, rBody'))
        self.assertLess(run.index('brOnceFinish rStatus, rBody'), run.index('brStoreUnlockAll'))
        # and whatever the handler did, the call's key is finished
        self.assertLess(run.index('end try'), run.index('brOnceFinish rStatus, rBody'))

    def test_the_answer_to_a_sign_in_is_not_kept(self):
        finish = self.handler('brOnceFinish')
        self.assertIn('if sSignChanged is true or pStatus is not an integer or the number of bytes in tBytes > kOnceMostBytes then', finish)
        for name in ('remoteSignIn', 'remoteSignOut', 'remoteSignOutEverywhere'):
            self.assertIn('put true into sSignChanged', self.handler(name), name)
        self.assertIn('put false into sSignChanged', self.handler('brRunCall'))
        replay = self.handler('brOnceReplay')
        self.assertLess(replay.index('if line 3 of tData is not pDigest then'), replay.index('"once_done"'))

    def test_the_limits_are_these(self):
        for line in ('constant kOnceLifetime = 86400', 'constant kOnceRunSeconds = 300', 'constant kOnceWaitSeconds = 8',
                     'constant kOnceMostBytes = 262144'):
            self.assertIn(line + '\n', self.server)
        self.assertIn('return max(60, min(tSeconds, 2592000))', self.handler('brOnceLifetime'))
        option = self.handler('remoteSetOption')
        self.assertRegex(option, r'among the items of "[^"]*,onceLifetime,batchCalls[,"]')

    def test_a_removed_user_leaves_no_kept_answer_and_old_ones_are_cleared(self):
        self.assertIn('brForgetOnce tName', self.handler('remoteUserRemove'))
        self.assertIn('brForgetOnce pUser', self.handler('remoteForgetUserData'))
        self.assertIn('brSweepOnce', self.handler('remoteTidy'))
        self.assertIn('if random(50) is 1 then\nbrSweepOnce', self.handler('brOnceClaim'))

    def test_the_clients_make_a_key_only_for_a_call_that_may_be_sent_again(self):
        self.assertIn('      if (left > 0 && !key) key = randomKey();\n', self.js)
        self.assertIn('          var key = one.once ? null : randomKey();\n', self.js)
        self.assertIn('   if tRetries > 0 and pKey is empty then put brcRandomKey() into pKey\n', self.stack)
        self.assertIn('         if tCalls[tIndex]["key"] is empty then put brcRandomKey() into tCalls[tIndex]["key"]\n', self.stack)
        # of the system's random numbers, never the script's
        self.assertNotIn('Math.random', self.js)
        self.assertIn('source.getRandomValues(bytes);', self.js)
        self.assertIn('put randomBytes(16) into tBytes', self.stack)
        self.assertNotRegex(self.stack, r'\brandom\(')
        # (an engine that cannot make them sends the call without a key,
        # as before there were keys, and never with one that can be guessed)
        make = self.stack[self.stack.index('private function brcRandomKey'):self.stack.index('end brcRandomKey')]
        self.assertLess(make.index('catch tError\n      return empty'), make.index('binaryDecode('))
        self.assertIn('if the number of bytes in tBytes is not 16 then return empty', make)
        self.assertIn('function remoteNewKey\n   return brcRandomKey()\nend remoteNewKey', self.stack)

    def test_the_check_runs_them_on_an_engine(self):
        check = repo_read('tools', 'ci', 'remote_check.py')
        self.assertIn('        check_repeat(engine, work, results, args.repo)\n', check)
        for row in ('repeat: the second is answered with what the first was, said to be so, and nothing is run',
                    'repeat: eight calls with one key at the same moment run the handler once',
                    'repeat: a request that dies under its handler leaves its claim',
                    'repeat: the same key from three users and from nobody is four calls',
                    'repeat: several calls in one request are answered in their order',
                    'repeat: after a call that signs someone in the rest are not run',
                    'repeat: a request with "call" is one call, as it was, whatever else it has'):
            self.assertIn(row, check, row)
        # the clients, each against a server that loses answers
        self.assertIn('losing = Losing(clients.port)', check)
        self.assertIn('check_losing(results, losing)', check)
        for name in ('client-test.js', 'client-test.livecodescript'):
            test = repo_read('tools', 'ci', 'remote-check', name)
            self.assertIn('repeat', test, name)
        self.assertTrue(os.path.isfile(os.path.join(REPO, 'tools', 'ci', 'remote-check', 'repeat-app.livecodescript')))

    def test_the_docs_say_what_a_key_does_and_what_it_does_not(self):
        for text in (read('README.md'), repo_read('ide', 'Documentation', 'guides', 'Private Back Ends.md')):
            self.assertIn('## Calls that must not happen twice\n', text)
            for word in ('remoteOnce "placeOrder"', 'remoteCallOnce(tKey, "placeOrder", tOrder)', 'remote.callOnce(key, \'placeOrder\', order)',
                         '`once_mismatch`', '`once_running`', '`once_unfinished`', '`once_done`', '"onceLifetime", 3600',
                         'remoteCallKey()', 'Without a state folder', 'runs every time, key or no key'):
                self.assertIn(word, text, word)
            # what the handler asks of another service is not covered by it
            self.assertIn('done once only when that service is told as\nwell', text)
        client = read('client', 'README.md')
        for word in ('retries: 2', 'retryCalls', 'BeyondRemote.newKey()', 'remote.callOnce(key,', 'remoteOnce'):
            self.assertIn(word, client, word)
        types = read('client', 'beyond-remote.d.ts')
        for word in ('retries?:', 'retryWait?:', 'retryCalls?:', 'callOnce', 'export function newKey'):
            self.assertIn(word, types, word)
        self.assertIn('remoteOnce', repo_read('CHANGELOG.md'))


class SeveralCalls(unittest.TestCase):
    """Several calls in one request: what the source must keep."""

    def setUp(self):
        self.server = read('server', 'beyond-remote-server.livecodescript')
        self.code = '\n'.join(code_lines(self.server))
        self.js = read('client', 'beyond-remote.js')
        self.stack = repo_read('extensions', 'script-libraries', 'remoteclient', 'remoteclient.livecodescript')

    def handler(self, name):
        start = re.search(r'(?m)^(private )?(command|function) %s\b' % re.escape(name), self.code).start()
        return self.code[start:self.code.index('\nend ' + name, start)]

    def test_a_request_with_a_call_is_one_call_as_before(self):
        handle = self.handler('brHandle')
        several = handle.index('if tRequest is an array and jsonKindOf(tShape, empty) is "dictionary" and jsonKindOf(tShape, "call") is not "string"')
        self.assertLess(several, handle.index('brBatch tRequest, tShape, rStatus, rBody'))
        self.assertIn('and jsonKindOf(tShape, "calls") is "sequence" and brBatchMost() > 0 then', handle)
        # (and every gate on the request itself came before)
        for gate in ('"content_type"', '"too_large"', 'brTooDeep(tRaw)'):
            self.assertLess(handle.index(gate), several, gate)

    def test_a_list_that_is_not_all_calls_runs_none(self):
        batch = self.handler('brBatch')
        self.assertLess(batch.index('if tCount < 1 or tCount > tMost then'), batch.index('brRunCall '))
        self.assertLess(batch.index('"The request is not a call."'), batch.index('brRunCall '))
        self.assertEqual(batch.count('brRunCall '), 1)
        self.assertIn('constant kBatchCalls = 10\n', self.server)
        self.assertIn('constant kBatchMost = 50\n', self.server)
        self.assertIn('return min(tMost, kBatchMost)', self.handler('brBatchMost'))

    def test_each_call_counts_and_goes_through_what_one_call_does(self):
        batch = self.handler('brBatch')
        self.assertIn('if tIndex > 1 then put brOverLimit("all", brOption("rateLimit", "600/60")) into tWait', batch)
        self.assertIn('brRunCall pRequest["calls"][tIndex], pShape, "calls" & return & tIndex & return, tStatus, tBody, tDropped', batch)
        # one call and each of several are run by the same handler
        self.assertEqual(self.code.count('brOneCall pRequest, pShape, pPath, rStatus, rBody, rHeaders'), 1)
        self.assertEqual(self.handler('brHandle').count('brRunCall '), 1)
        run = self.handler('brRunCall')
        for line in ('put empty into sResultShape', 'put empty into sCall', 'put empty into sTryFile', 'put empty into sOnceKey',
                     'put empty into sOnceFile', 'put false into sSignChanged'):
            self.assertLess(run.index(line), run.index('brOneCall '), line)

    def test_after_a_sign_in_or_out_the_rest_are_not_run(self):
        batch = self.handler('brBatch')
        self.assertLess(batch.index('brRunCall '), batch.index('if sSignChanged is true then put true into tStopped'))
        self.assertLess(batch.index('if tStopped then'), batch.index('brRunCall '))
        self.assertIn('brAnswerError 409, "not_run"', batch)

    def test_the_clients_take_one_answer_for_each_call(self):
        self.assertIn('if (!Array.isArray(answer.results) || answer.results.length !== places.length) {', self.js)
        self.assertIn('if tData["results"] is not an array or the number of elements of tData["results"] is not tCount then', self.stack)
        # and ask again, once, only the calls refused for the session's token
        self.assertIn('if (refused.length === 0 || saidHello) return undefined;', self.js)
        self.assertIn('if tAgain is not empty and not tSaidHello then', self.stack)
        # a request is sent again only when every call of it may be
        self.assertIn('left = calls.every(function (one) { return mayRetry(one.call); }) ? retries : 0;', self.js)
        self.assertIn('if not brcMayRetry(tCalls[tIndex]["call"], tConn) then put 0 into tLeft', self.stack)

    def test_the_docs_say_what_several_calls_are_and_are_not(self):
        for text in (read('README.md'), repo_read('ide', 'Documentation', 'guides', 'Private Back Ends.md')):
            self.assertIn('## Several calls in one request\n', text)
            for word in ('remoteBatchAdd "account"', 'put remoteBatchSend() into tAnswers', 'remote.batch([[\'account\'], [\'savedQuotes\', 10]])',
                         '"batchCalls", 25', '`not_run`', 'It is not all or nothing.'):
                self.assertIn(word, text, word)
        readme = read('README.md')
        self.assertIn('{"v": 1, "calls": [{"call": "account"}, {"call": "savedQuotes", "params": [10]}]}', readme)
        client = read('client', 'README.md')
        for word in ('remote.batch([', "status: 'fulfilled'", '`not_run`'):
            self.assertIn(word, client, word)
        types = read('client', 'beyond-remote.d.ts')
        for word in ('batch(', 'BatchCall', 'BatchResult'):
            self.assertIn(word, types, word)


class TwoStep(unittest.TestCase):
    """Two-step sign-in (remoteUserTwoStepBegin and the rest):
    check_twostep runs it against RFC 6238's codes; these hold what a
    run cannot see."""

    def setUp(self):
        self.lib = read('server', 'beyond-remote-server.livecodescript')

    def body(self, name):
        return re.search(r'(?ms)^(?:private )?(?:function|command) %s\b.*?^end %s' % (name, name), self.lib).group(0)

    def test_a_sign_in_wants_the_code_after_the_password_and_before_the_session(self):
        sign_in = self.body('remoteUserSignIn')
        self.assertIn('function remoteUserSignIn pName, pPassword, pCode', sign_in)
        order = ['put false into sCodeWanted', 'if not remoteUserCheck(pName, pPassword) then return false',
                 'if not brSecondStep(pName, pCode) then return false', 'remoteSignIn brUserName(pName)']
        self.assertEqual(sorted(order, key=sign_in.index), order)
        # a user without it is signed in as before, whatever pCode is
        second = self.body('brSecondStep')
        self.assertLess(second.index('if not remoteUserHasTwoStep(pName) then return true'), second.index('put true into sCodeWanted'))

    def test_a_code_is_counted_with_the_passwords_and_uncounted_when_right(self):
        check = self.body('remoteUserTwoStepCheck')
        order = ['if brTriesOver(pName, true) > 0 then return false', 'put sCountFile into tCounted',
                 'if not brTwoStepTake(pName, pCode) then return false', 'brUncount tCounted']
        self.assertEqual(sorted(order, key=check.index), order)

    def test_a_code_is_taken_once_in_even_time(self):
        step = self.body('brTwoStepStep')
        self.assertIn('repeat with tStep = tNow - 1 to tNow + 1', step)
        self.assertIn('if tStep > pLast and brSameText(brTotp(tKey, tStep), pCode) then return tStep', step)
        take = self.body('brTwoStepTake')
        self.assertIn('brStoreLock kUsersStore', take)
        self.assertIn('put tStep into tRecord["twoStep"]["last"]', take)
        self.assertIn('if not tFound and brSameText(tLine, tHash) then', take)
        # a recovery code is kept and compared as a hash alone
        make = self.body('brRecoveryMake')
        self.assertIn('put brCodeHash(pName, "recovery", tCode) & return after rHashes', make)
        self.assertNotIn('rHashes', make.replace('put brCodeHash(pName, "recovery", tCode) & return after rHashes', '')
                         .replace('@rHashes', '').replace('put empty into rHashes', '').replace('delete the last char of rHashes', ''))

    def test_the_key_is_random_and_never_told(self):
        begin = self.body('remoteUserTwoStepBegin')
        self.assertIn('put brBase32Encode(randomBytes(20)) into tSecret', begin)
        # it waits for its first code, and turns nothing on itself
        self.assertNotIn('tRecord["twoStep"]', begin)
        info = self.body('remoteUserInfo')
        self.assertIn('delete variable tRecord["twoStepNew"]', info)
        self.assertIn('put true into tRecord["twoStep"]', info)
        self.assertLess(info.index('delete variable tRecord["twoStep"]\n'), info.index('put true into tRecord["twoStep"]'))
        confirm = self.body('remoteUserTwoStepConfirm')
        self.assertIn('tWaiting["tries"] >= kCodeTries - 1', confirm)
        self.assertIn('tWaiting["until"] >= the seconds', confirm)

    def test_no_repeat_counts_with_a_step(self):
        # (the engine's repeat with a step runs once past its end when the
        # end is not a value it reaches: 1 to 9 step 5 is 1, 6 and 11)
        self.assertEqual(re.findall(r'(?im)^\s*repeat with .* step ', self.lib), [])


class ApiKeys(unittest.TestCase):
    """Keys for programs (remoteUserApiKeyMake and the rest): check_apikeys
    runs them; these hold what a run cannot see."""

    def setUp(self):
        self.lib = read('server', 'beyond-remote-server.livecodescript')

    def body(self, name):
        return re.search(r'(?ms)^(?:private )?(?:function|command) %s\b.*?^end %s' % (name, name), self.lib).group(0)

    def test_a_key_is_kept_as_its_hash_alone(self):
        make = self.body('remoteUserApiKeyMake')
        self.assertIn('put brApiKeyHash(tKey) into tRecord["hash"]', make)
        self.assertNotIn('put tKey into tRecord', make)
        self.assertIn('put "k" & char 1 to 15 of brNewToken() into tId', make)
        self.assertIn('put "brk_" & tId & char 1 to 48 of brNewToken() into tKey', make)
        self.assertIn('messageDigest(textEncode(pKey, "UTF-8"), "sha-256")', self.body('brApiKeyHash'))
        # a call that came with a key makes none
        self.assertTrue(make.split('\n')[2].strip().startswith('if sApiKeyId is not empty then return "not_with_a_key"'))

    def test_a_key_is_its_users_only_when_everything_holds(self):
        read_ = self.body('brReadApiKey')
        order = ['if not brSameText(brApiKeyHash(pKey), tRecord["hash"]) then exit brReadApiKey',
                 'if tRecord["until"] is an integer and tRecord["until"] <= the seconds then exit brReadApiKey',
                 'if tUser is not an array or tUser["disabled"] is true or tUser["id"] is not tRecord["userId"] then exit brReadApiKey',
                 'if not (tId is among the lines of tUser["apiKeys"]) then exit brReadApiKey',
                 'put tUser["name"] into sTokenUser']
        self.assertEqual(sorted(order, key=read_.index), order)
        token = self.body('brReadSignInToken')
        self.assertLess(token.index('put empty into sApiKeyId'), token.index('brReadApiKey pToken'))
        self.assertIn('if matchText(pToken, "^brk_k[0-9a-f]{63}\\z") then', token)
        # every request starts with no key (remoteServe, remoteServeHook,
        # a token read, and remoteServeSignIn)
        self.assertEqual(self.lib.count('   put empty into sTokenFile\n   put empty into sApiKeyId\n'), 4)

    def test_a_key_makes_its_calls_and_never_the_admin_screens(self):
        one = self.body('brOneCall')
        check = 'if sExposed[tCall]["admin"] is true or (sApiKeyCalls is not empty and not (tCall is among the items of sApiKeyCalls)) then'
        self.assertIn(check, one)
        self.assertLess(one.index(check), one.index('put sExposed[tCall]["access"] into tAccess'))

    def test_a_removed_users_keys_end(self):
        remove = self.body('remoteUserRemove')
        self.assertIn('brApiKeysForget tRecord["apiKeys"]', remove)
        self.assertIn('delete variable tRecord["apiKeys"]', self.body('remoteUserInfo'))
        self.assertNotIn('"hash"', self.body('remoteUserApiKeys').replace('tRecord["hash"]', ''))


class MailedSignInCode(unittest.TestCase):
    """Signing in by a mailed code (remoteUserSendSignInCode and the
    rest): check_mailcode runs it; these hold what a run cannot see."""

    def setUp(self):
        self.lib = read('server', 'beyond-remote-server.livecodescript')

    def body(self, name):
        return re.search(r'(?ms)^(?:private )?(?:function|command) %s\b.*?^end %s' % (name, name), self.lib).group(0)

    def test_a_code_goes_to_a_confirmed_address_alone(self):
        code = self.body('remoteUserSignInCode')
        self.assertLess(code.index('if not remoteUserEmailConfirmed(pName) then return empty'),
                        code.index('return brCodeMake(pName, "signin")'))
        send = self.body('remoteUserSendSignInCode')
        self.assertIn('put remoteUserSignInCode(pName) into tCode\n   if tCode is empty then return empty', send)
        # whatever became of the letter, the answer is empty
        self.assertEqual(re.findall(r'(?m)\breturn ("?\w+"?)$', send), ['"no_sender"', '"no_mailer"', 'empty', 'empty'])

    def test_the_mailed_code_is_looked_at_then_the_app_code_then_it_is_taken(self):
        by = self.body('remoteUserSignInByCode')
        order = ['put false into sCodeWanted',
                 'not brCodeTake(pName, "signin", pCode, true) then return false',
                 'if not brSecondStep(pName, pTwoStepCode) then return false',
                 'if not brCodeTake(pName, "signin", pCode) then return false',
                 'remoteSignIn brUserName(pName)']
        self.assertEqual(sorted(order, key=by.index), order)
        take = self.body('brCodeTake')
        # only a right code is left in place when it is looked at
        self.assertIn('if tRight and pKeep is true then', take)
        self.assertLess(take.index('if tRight and pKeep is true then'), take.index('add 1 to tRecord["codes"][pSlot]["tries"]'))

    def test_a_sign_in_code_holds_a_quarter_of_an_hour_at_most(self):
        self.assertIn('constant kSignInCodeSeconds = 900', self.lib)
        self.assertIn('if pSlot is "signin" then return min(brCodeSeconds(), kSignInCodeSeconds)', self.body('brCodeSlotSeconds'))
        self.assertIn('put the seconds + brCodeSlotSeconds(pSlot) into tRecord["codes"][pSlot]["until"]', self.body('brCodeMake'))
        self.assertIn('put brCodeSlotSeconds("signin") div 60 into tMinutes', self.body('remoteUserSendSignInCode'))

    def test_the_docs_say_so(self):
        for doc in (read('README.md'), repo_read('ide', 'Documentation', 'guides', 'Private Back Ends.md')):
            self.assertIn('Signing in by a mailed code, with no password', doc)
            self.assertIn('remoteUserSignInByCode(pName, pCode, pAppCode)', doc)


class SignInsList(unittest.TestCase):
    """Where a user is signed in (remoteSignIns, remoteSignInEnd):
    check_signins runs it; these hold what a run cannot see."""

    def setUp(self):
        self.lib = read('server', 'beyond-remote-server.livecodescript')

    def body(self, name):
        return re.search(r'(?ms)^(?:private )?(?:function|command) %s\b.*?^end %s' % (name, name), self.lib).group(0)

    def test_the_list_keeps_no_way_in(self):
        self.assertIn('constant kSignInsStore = "remote.signins"', self.lib)
        add = self.body('brSignInAdd')
        self.assertIn('put the last item of pFile into tHex', add)
        self.assertIn('put tHex into tList[tId]["file"]', add)
        for name in ('brSignInAdd', 'brSignInSeen', 'brSignInsLive', 'remoteSignIns', 'remoteSignInEnd'):
            self.assertNotIn('sNewToken', self.body(name), name)
            self.assertNotIn('$_COOKIE', self.body(name), name)
        # a listing tells no token's file
        self.assertNotIn('"file"] into tRows', self.body('remoteSignIns'))

    def test_a_session_is_signed_out_once_its_sign_in_is_gone_and_one_from_before_is_left(self):
        start = self.body('brStartSession')
        check = 'if $_SESSION[kSessionUser] is not empty and $_SESSION[kSessionSignIn] is not empty then'
        self.assertIn(check, start)
        self.assertLess(start.index('start session'), start.index(check))
        self.assertLess(start.index('put brSignedOutAt($_SESSION[kSessionUser]) into tOutAt'), start.index(check))
        self.assertIn('if brSignInSeen($_SESSION[kSessionUser], $_SESSION[kSessionSignIn], empty) then', start)
        # a new session never takes the sign-in of the one before it
        self.assertIn('and tKey is not kSessionSignIn then', self.body('brFreshSession'))
        # every request starts with none
        # (remoteServe, remoteServeHook, a token read, and remoteServeSignIn)
        self.assertEqual(self.lib.count('   put empty into sApiKeyCalls\n   put empty into sSignInId\n'), 4)

    def test_a_session_past_its_lifetime_is_not_brought_back(self):
        seen = self.body('brSignInSeen')
        refuse = 'or tList[pId]["seen"] < the seconds - brSessionSeconds() - kSignInSeenEvery) then return false'
        self.assertIn(refuse, seen)
        self.assertLess(seen.index(refuse), seen.index('put pId into sSignInId'))
        self.assertLess(seen.index(refuse), seen.index('put the seconds into tList[pId]["seen"]'))

    def test_signing_out_takes_sign_ins_off(self):
        self.assertIn('brSignInsDrop pUser', self.body('remoteSignOutEverywhere'))
        out = self.body('remoteSignOut')
        self.assertIn('if sSignInId is not empty then brSignInForget sTokenUser, sSignInId', out)
        self.assertIn('if tId is not empty then brSignInForget tUser, tId', out)
        sign_in = self.body('remoteSignIn')
        self.assertIn('put brSignInAdd(pUser, "token", sTokenFile) into sSignInId', sign_in)
        self.assertIn('if tOldId is not empty then brSignInForget tOldUser, tOldId', sign_in)
        # (the session a sign-in or a sign-out ends takes its sign-in with it)
        fresh = self.body('brFreshSession')
        self.assertLess(fresh.index('put $_SESSION[kSessionSignIn] into tOldId'), fresh.index('delete session'))
        self.assertIn('if tOldId is not empty then brSignInForget tOldUser, tOldId', fresh)

    def test_the_docs_say_so(self):
        for doc in (read('README.md'), repo_read('ide', 'Documentation', 'guides', 'Private Back Ends.md')):
            self.assertIn('remoteSignIns(remoteUser())', doc)
            self.assertIn('remoteSignInEnd remoteUser(), pId', doc)


class Teams(unittest.TestCase):
    """Teams (remoteTeamMake and the rest): check_teams runs them; these
    hold what a run cannot see."""

    def setUp(self):
        self.lib = read('server', 'beyond-remote-server.livecodescript')

    def body(self, name):
        return re.search(r'(?ms)^(?:private )?(?:function|command) %s\b.*?^end %s' % (name, name), self.lib).group(0)

    def test_every_change_is_made_under_the_teams_lock(self):
        for name in ('remoteTeamMake', 'remoteTeamRename', 'remoteTeamRemove', 'remoteTeamDelete', 'remoteTeamInvite',
                     'remoteTeamJoin', 'remoteTeamInviteEnd', 'brTeamSet', 'brTeamsForget'):
            body = self.body(name)
            locked = body.index('brStoreLock kTeamsStore')
            for put in re.finditer(r'brStorePut (kTeamsStore|kTeamsOfStore|kTeamInvitesStore)|brTeamsOf(Add|Drop) ', body):
                self.assertLess(locked, put.start(), name)
            self.assertEqual(body.count('brStoreLock kTeamsStore'), 1, name)
            # every way out after the lock lets it go first
            after = body[locked:].split('\n')
            for at, line in enumerate(after):
                if line.strip().startswith('return '):
                    self.assertIn('brStoreUnlock kTeamsStore', '\n'.join(after[max(0, at - 6):at]), name + ': ' + line)

    def test_an_invitation_is_kept_as_a_hash(self):
        invite = self.body('remoteTeamInvite')
        self.assertIn('put brNewCode() & brNewCode() into tCode', invite)
        self.assertNotIn('into tTeam["invites"][tHash]["code"]', invite)
        self.assertNotIn('tCode into tTeam', invite)
        self.assertIn('messageDigest(textEncode("team invite" & return & pCode, "UTF-8"), "sha-256")', self.body('brTeamInviteHash'))
        listing = self.body('remoteTeamInvites')
        self.assertNotIn('put tHash into tRows', listing)
        self.assertIn('put "i" & char 1 to 15 of tHash into tRows[tCount]["id"]', listing)

    def test_a_member_is_the_user_they_were(self):
        key = self.body('brTeamMemberKey')
        self.assertIn('if tId is not empty and tId is not brUserId(pUser) then return empty', key)
        self.assertIn('put brUserId(pUser) into rTeam["members"][tKey]["userId"]', self.body('brTeamPutMember'))
        self.assertIn('brTeamsForget tName', self.body('remoteUserRemove'))

    def test_the_stores_are_the_librarys_and_a_teams_own_go_with_it(self):
        for name in ('remote.teams', 'remote.teamsof', 'remote.teaminvites', 'remote.teamstores'):
            self.assertTrue(name.startswith('remote.'))
            self.assertIn('"%s"' % name, self.lib)
        store = self.body('remoteTeamStore')
        self.assertLess(store.index('brStoreCheckName pStore'), store.index('return brTeamOwnStore'))
        self.assertIn('brTeamForgetStores tTeam["id"]', self.body('remoteTeamDelete'))

    def test_the_docs_say_so(self):
        for doc in (read('README.md'), repo_read('ide', 'Documentation', 'guides', 'Private Back Ends.md')):
            self.assertIn('remoteTeamAllows(pTeam)', doc)
            self.assertIn('remoteStoreAll(remoteTeamStore("notes", pTeam))', doc)


class SignInWith(unittest.TestCase):
    """Signing in with another account (remoteSignInProvider,
    remoteServeSignIn and the rest): check_signinwith runs it against a
    stand-in provider over http on this machine; these hold what such a
    run cannot see."""

    def setUp(self):
        self.lib = read('server', 'beyond-remote-server.livecodescript')

    def body(self, name):
        return re.search(r'(?ms)^(?:private )?(?:function|command) %s\b.*?^end %s' % (name, name), self.lib).group(0)

    def test_over_https_the_cookie_is_secure_and_comes_back_with_a_form(self):
        # (Apple answers by POST from its own site: only SameSite=None
        # comes with it, and only when it is Secure)
        tail = self.body('brSignInWithCookieTail')
        self.assertIn('if sOptions["signInAddress"] begins with "https://" then return "; Secure; SameSite=None"', tail)
        begin = self.body('brSignInWithBegin')
        self.assertIn('& "; HttpOnly" & brSignInWithCookieTail() into tCookie', begin)

    def test_a_provider_is_asked_over_https_alone(self):
        address = self.body('brSignInWithAddress')
        self.assertIn('if tParts["scheme"] is "https" then return true', address)
        self.assertIn('return tParts["host"] is among the items of "127.0.0.1,localhost"', address)
        provider = self.body('remoteSignInProvider')
        self.assertIn('if tP[tKey] is not empty and not brSignInWithAddress(tP[tKey]) then', provider)
        self.assertIn('if not brSignInWithAddress(sOptions["signInAddress"]) then', self.body('brSignInWith'))

    def test_no_secret_goes_into_an_address(self):
        begin = self.body('brSignInWithBegin')
        self.assertNotIn('secret', begin)
        self.assertNotIn('tVerifier into tFields', begin)
        self.assertIn('put pP["secret"] into tOptions["form"]["client_secret"]', self.body('brSignInWithAccount'))
        self.assertIn('put pRecord["verifier"] into tOptions["form"]["code_verifier"]', self.body('brSignInWithAccount'))

    def test_states_and_hand_overs_are_kept_as_hashes(self):
        begin = self.body('brSignInWithBegin')
        self.assertIn('brStorePut kSignInWithStore, "s" & brSignInWithHash(tState), tRecord', begin)
        self.assertIn('put brSignInWithHash(tBinding) into tRecord["binding"]', begin)
        self.assertNotIn('put tState into tRecord', begin)
        self.assertIn('brStorePut kSignInWithStore, "h" & brSignInWithHash(tHandOver), tRecord', self.body('brSignInHandOverMake'))

    def test_the_token_branch_reads_its_lists_by_commas(self):
        # (found by check_signinwith: the ID token is split at its dots,
        # and "common" was then not among the tenants)
        account = self.body('brSignInWithAccount')
        dot = account.index('set the itemDelimiter to "."')
        comma = account.index('set the itemDelimiter to comma', dot)
        self.assertLess(comma, account.index('is among the items of "common,organizations,consumers"'))
        self.assertLess(comma, account.index('repeat for each item tIndex in "subject,email,name"'))

    def test_the_library_asks_the_provider_and_no_other_host(self):
        account = self.body('brSignInWithAccount')
        self.assertEqual(account.count('into sFetchAlso'), 4)
        self.assertEqual(account.count('put empty into sFetchAlso'), 2)
        serve = self.body('remoteServeSignIn')
        self.assertGreaterEqual(serve.count('put empty into sFetchAlso'), 2)

    def test_an_app_is_sent_back_to_an_address_the_page_lists(self):
        begin = self.body('brSignInWithBegin')
        self.assertIn('or not (pGiven["return"] is among the lines of sOptions["signInAppReturns"]) then', begin)
        self.assertIn('if tRecord["app"] is not empty or remoteUserHasTwoStep(tUser) then', self.body('brSignInWithBack'))

    def test_the_docs_say_so(self):
        for doc in (read('README.md'), repo_read('ide', 'Documentation', 'guides', 'Private Back Ends.md')):
            self.assertIn('remoteServeSignIn', doc)
            self.assertIn('remoteSignInHandOver(', doc)
            self.assertIn('signInWithHandler', doc)

class Databases(unittest.TestCase):
    """remoteDb and the remoteSql handlers: check_sql runs them; these
    hold what a run cannot see."""

    def setUp(self):
        self.lib = read('server', 'beyond-remote-server.livecodescript')

    def body(self, name):
        return re.search(r'(?ms)^(?:private )?(?:function|command) %s\b.*?^end %s' % (name, name), self.lib).group(0)

    def test_every_request_closes_its_databases(self):
        # (brStoreUnlockAll ends a request, a job and a task)
        self.assertIn('brDbCloseAll', self.body('brStoreUnlockAll'))
        self.assertIn('revExecuteSQL sDbs[tName], "ROLLBACK"', self.body('brDbCloseAll'))

    def test_a_value_is_never_sql(self):
        for name in ('remoteSqlRun', 'remoteSqlRows', 'remoteSqlRow', 'remoteSqlValue'):
            body = self.body(name)
            self.assertIn('put brDbValues(tArgs) into tArgs', body, name)
            self.assertLess(body.index('brDbCheck pDb, pSql'), body.index('tArgs', body.index('brDbCheck')), name)
            self.assertNotRegex(body, r'pSql &|& pSql', name)
        self.assertIn('put textEncode(pArgs[tKey], "UTF-8") into tOut[tKey]', self.body('brDbValues'))
        # the library's own SQL takes no value of a caller's but numbers
        # and hex it made itself
        migrate = self.body('remoteSqlMigrate')
        self.assertIn('VALUES (" & tStep & ", \'" & tHash & "\', " & the seconds & ")"', migrate)
        self.assertIn('"SELECT sha FROM remote_migrations WHERE step = " & tStep', migrate)

    def test_a_database_is_a_small_word_in_the_data_folder(self):
        db = self.body('remoteDb')
        self.assertIn('matchText(pName, "^[a-z][a-z0-9_-]{0,31}\\z")', db)
        self.assertIn('put brDbNow(pName) into tNumber', db)
        self.assertIn('put brDbNumbered(pName, tNumber) into tFile', db)
        self.assertLess(db.index('put brPrivateMask() into tUmask'), db.index('revOpenDatabase'))
        self.assertIn('return remoteDataFolder() & "/" & pName & ".sqlite"', self.body('brDbNumbered'))

    def test_a_step_runs_in_its_own_transaction_and_is_held_to_its_hash(self):
        migrate = self.body('remoteSqlMigrate')
        begin = migrate.index('brDbDo pDb, "BEGIN IMMEDIATE"')
        self.assertLess(begin, migrate.index('revExecuteSQL pDb, pSteps[tStep]'))
        self.assertLess(migrate.index('revExecuteSQL pDb, pSteps[tStep]'), migrate.index('brDbDo pDb, "COMMIT"'))
        self.assertIn('revExecuteSQL pDb, "ROLLBACK"', migrate)
        self.assertIn('messageDigest(textEncode(pSql, "UTF-8"), "sha-256")', self.body('brDbStepHash'))

    def test_a_restore_is_checked_before_anything_changes(self):
        restore = self.body('remoteDbRestore')
        moved = restore.index('brQueueMove(tTemp, tNew)')
        self.assertLess(restore.index('PRAGMA integrity_check'), moved)
        self.assertLess(restore.index('brStoreLock kDbRestoreStore'), moved)
        self.assertLess(moved, restore.index('brStoreWrite remoteDataFolder() & "/" & pName & ".now"'))

    def test_a_restore_never_replaces_a_file_a_request_may_have_open(self):
        # (SQLite does not survive a database file replaced under a
        # connection: the new file is moved in under a name of its own,
        # never onto one, and nothing deletes a log beside a database
        # that is in use)
        restore = self.body('remoteDbRestore')
        self.assertIn('if there is a file tNew or not brQueueMove(tTemp, tNew) then', restore)
        self.assertNotIn('rename file', restore)
        self.assertNotIn('-wal', restore)
        self.assertNotIn('-shm', restore)
        self.assertIn('if tOld < tNumber - 1 and brDbUnused(brDbNumbered(pName, tOld)) then '
                      'brDbForget brDbNumbered(pName, tOld)', restore)

    def test_a_file_is_deleted_only_when_no_request_has_it_open(self):
        # (a request's write-ahead log holds a lock the log cannot be
        # turned off under: a file in use answers "locked", not
        # "delete", and is left for a later restore)
        unused = self.body('brDbUnused')
        self.assertIn('if there is no file pFile then return false', unused)
        self.assertIn('brDbDo tDb, "PRAGMA busy_timeout = 0"', unused)
        self.assertLess(unused.index('PRAGMA busy_timeout = 0'), unused.index('PRAGMA journal_mode = DELETE'))
        self.assertIn('return tMode is "delete"', unused)
        # a request reads the number again once its file is open, and
        # opens the newest when a restore may have tidied what it opened
        db = self.body('remoteDb')
        opened = db.index('brDbWal tDb')
        self.assertLess(opened, db.index('if tError is empty and brDbNow(pName) <= tNumber + 1 then exit repeat'))
        self.assertIn('if tError is not empty and brDbNow(pName) is tNumber then throw tError', db)

    def test_requests_that_open_a_new_database_at_once_wait_for_its_log(self):
        # (SQLite answers "database is locked" to some of the requests
        # that turn a new file's log on at once, without the busy
        # timeout's wait)
        wal = self.body('brDbWal')
        self.assertIn('revExecuteSQL pDb, "PRAGMA journal_mode = WAL"', wal)
        self.assertIn('if not (tResult contains "locked" or tResult contains "busy") then exit repeat', wal)
        self.assertLess(wal.index('PRAGMA busy_timeout = 0'), wal.index('PRAGMA journal_mode = WAL'))
        self.assertLess(wal.index('PRAGMA journal_mode = WAL'), wal.index('PRAGMA busy_timeout = 5000'))
        # (five seconds by the clock: a try can itself wait out the busy
        # timeout, so a count of tries would wait minutes)
        self.assertIn('put the milliseconds + 5000 into tUntil', wal)
        self.assertIn('if the milliseconds >= tUntil then exit repeat', wal)
        self.assertNotRegex(wal, r'repeat with tTry')
        self.assertNotIn('brDbDo tDb, "PRAGMA journal_mode = WAL"', self.body('remoteDb'))

    def test_the_docs_say_so(self):
        for doc in (read('README.md'), repo_read('ide', 'Documentation', 'guides', 'Private Back Ends.md')):
            self.assertIn('remoteSqlMigrate', doc)
            self.assertIn('remoteSqlRows(', doc)

class Publishing(unittest.TestCase):
    """remote_kit.py publish, rollback and releases: the folders and
    links they lay out and what they refuse. remote_check.py's
    check_publish serves the releases through the engine."""

    def setUp(self):
        self.work = tempfile.mkdtemp(prefix='remote-publish-test-')
        self.addCleanup(shutil.rmtree, self.work, True)
        self.app = remote_kit.make(os.path.join(self.work, 'app'))
        self.to = os.path.join(self.work, 'to')

    def test_release_names_go_by_time_then_by_number(self):
        names = ['20261216-021500-10', '20261216-021500', '20261216-021500-2', '20261215-235959']
        self.assertEqual(sorted(names, key=remote_kit._release_key),
                         ['20261215-235959', '20261216-021500', '20261216-021500-2', '20261216-021500-10'])
        for bad in ('20261216-021500-0', '20261216-021500-01', '2026121-021500', '20261216-021500-1000', '../x'):
            self.assertIsNone(remote_kit._RELEASE_NAME.match(bad), bad)

    @unittest.skipIf(os.name == 'nt', 'publishing needs links between folders')
    def test_a_release_shares_the_state_and_the_secrets_and_current_leads_to_it(self):
        errors, warnings, first = remote_kit.publish(self.app, self.to, now=1765850100)
        self.assertEqual((errors, first), ([], '20251216-015500'))
        release = os.path.join(self.to, 'releases', first)
        self.assertEqual(os.readlink(os.path.join(self.to, 'current')), 'releases/' + first)
        self.assertEqual(os.readlink(os.path.join(release, 'private', 'state')), '../../../shared/private/state')
        self.assertEqual(os.readlink(os.path.join(release, 'private', 'remote-secrets.txt')),
                         '../../../shared/private/remote-secrets.txt')
        self.assertEqual(os.stat(os.path.join(self.to, 'shared', 'private', 'state')).st_mode & 0o777, 0o700)
        # the web server's settings name current's site, for every release
        for name in ('nginx-site.conf', 'caddy-site.conf'):
            with open(os.path.join(release, 'webserver', name), encoding='utf-8') as f:
                self.assertIn(os.path.join(os.path.abspath(self.to), 'current', 'site'), f.read())
        # a secret kept through current is kept for them all
        remote_kit.set_secret(os.path.join(self.to, 'current'), 'a-key', 'a-value-1234')
        self.assertTrue(os.path.islink(os.path.join(release, 'private', 'remote-secrets.txt')))
        self.assertEqual(remote_kit.secret_names(os.path.join(self.to, 'shared')), ['a-key'])
        # the next, in the same second, is numbered
        errors, warnings, second = remote_kit.publish(self.app, self.to, now=1765850100)
        self.assertEqual((errors, second), ([], '20251216-015500-2'))
        self.assertEqual(remote_kit.secret_names(os.path.join(self.to, 'current')), ['a-key'])
        self.assertEqual(remote_kit.releases(self.to), ([first, second], second))
        self.assertEqual(remote_kit.rollback(self.to)[2], first)
        self.assertEqual(remote_kit.releases(self.to), ([first, second], first))

    @unittest.skipIf(os.name == 'nt', 'publishing needs links between folders')
    def test_a_release_with_something_wrong_is_never_current(self):
        errors, warnings, first = remote_kit.publish(self.app, self.to)
        with open(os.path.join(self.app, 'site', 'leftover.livecodescript'), 'w', encoding='utf-8') as f:
            f.write('on x\nend x\n')
        errors, warnings, second = remote_kit.publish(self.app, self.to)
        self.assertTrue(errors)
        self.assertIsNone(second)
        self.assertEqual(remote_kit.releases(self.to), ([first], first))

    @unittest.skipIf(os.name == 'nt', 'publishing needs links between folders')
    def test_a_probe_that_cannot_reach_the_page_takes_the_release_back_out(self):
        # a refused connection is an error the probe raises, not one it
        # returns: current still went back to the release before it
        errors, warnings, first = remote_kit.publish(self.app, self.to)
        closed = socket.socket()
        closed.bind(('127.0.0.1', 0))
        port = closed.getsockname()[1]
        closed.close()
        errors, warnings, second = remote_kit.publish(self.app, self.to, probe_url='http://127.0.0.1:%d/remote.lc' % port)
        self.assertIsNone(second)
        self.assertIn('current leads to %s again' % first, errors[0])
        self.assertIn('127.0.0.1:%d' % port, '\n'.join(errors[1:]))
        self.assertEqual(remote_kit.releases(self.to), ([first], first))
        # and with no release before it, current leads nowhere
        empty = os.path.join(self.work, 'empty')
        errors, warnings, only = remote_kit.publish(self.app, empty, probe_url='http://127.0.0.1:%d/remote.lc' % port)
        self.assertIsNone(only)
        self.assertIn('current leads nowhere', errors[0])
        self.assertEqual(remote_kit.releases(empty), ([], None))
        # an address that is no web page's is refused before anything is laid out
        with self.assertRaises(remote_kit.KitError):
            remote_kit.publish(self.app, os.path.join(self.work, 'never'), probe_url='ftp://example.com/remote.lc')
        self.assertFalse(os.path.exists(os.path.join(self.work, 'never', 'releases')))

    def test_current_moves_in_one_rename(self):
        code = inspect_source(remote_kit._switch)
        self.assertIn('os.symlink(RELEASES + \'/\' + name, temp)', code)
        self.assertIn('os.replace(temp, os.path.join(to, CURRENT))', code)
        self.assertNotIn('os.remove(os.path.join(to, CURRENT))', code)

    def test_publishing_is_refused_on_windows_and_where_it_did_not_lay_out(self):
        real = os.name
        try:
            remote_kit.os.name = 'nt'
            with self.assertRaises(remote_kit.KitError) as said:
                remote_kit._publish_root(self.to, True)
        finally:
            remote_kit.os.name = real
        self.assertIn('Windows', str(said.exception))
        if os.name == 'nt':
            return
        with self.assertRaises(remote_kit.KitError):
            remote_kit.publish(self.app, self.app)
        with self.assertRaises(remote_kit.KitError):
            remote_kit.publish(self.app, os.path.join(self.work, 'new'), keep=1)

    def test_the_try_out_server_finds_the_site_for_each_request(self):
        code = inspect_source(remote_kit.handler_class)
        self.assertIn('site = self.site = os.path.realpath(given)', code)
        self.assertNotIn('site = os.path.realpath(site)', code)

    def test_the_usage_and_the_readme_say_so(self):
        for name in ('publish --app DIR --to DIR', 'rollback --to DIR', 'releases --to DIR'):
            self.assertIn(name, remote_kit.__doc__)
        readme = read('README.md')
        self.assertIn('remote_kit.py publish', readme)
        self.assertIn('remote_kit.py rollback', readme)


def inspect_source(function):
    import inspect
    return inspect.getsource(function)


class Webhooks(unittest.TestCase):
    """Webhooks (remoteServeHook): what the source must keep. The
    engine's part is remote_check.py's check_hooks."""

    def setUp(self):
        self.server = read('server', 'beyond-remote-server.livecodescript')
        self.code = '\n'.join(code_lines(self.server))

    def handler(self, name):
        start = re.search(r'(?m)^(private )?(command|function) %s\b' % re.escape(name), self.code).start()
        return self.code[start:self.code.index('\nend ' + name, start)]

    def test_nothing_of_a_request_is_looked_at_before_its_signature(self):
        hook = self.handler('brHook')
        asked = hook.index('put brHookProblem(tHow, pSecret, tRaw, tId, tTime) into tWhy')
        refused = hook.index('brAnswerError 401, "bad_signature", "The request is not signed as this server expects.", empty, rStatus, rBody')
        self.assertLess(asked, refused)
        self.assertLess(refused, hook.index('exit brHook', refused))
        # the body is read as text, as JSON or as a form, the headers are
        # handed on, the delivery's id is kept and the handler is run
        # only for a request that was signed right
        for later in ('brUTF8Text(tRaw)', 'jsonDecode(tText)', 'brHookForm(tRaw)', 'repeat for each key tKey in $_SERVER',
                      'brOnceClaim("hook", tName, "hook", "hook json", sCall, true, rStatus, rBody, rHeaders)',
                      'dispatch function pHandler to stack sAppStack with tEvent',
                      'dispatch command pHandler to stack sAppStack with tEvent'):
            self.assertLess(refused, hook.index(later), later)
        # and before it stand the gates that need nothing of the body
        for gate in ('if the toUpper of $_SERVER["REQUEST_METHOD"] is not "POST" then', 'brOverLimit("all", brOption("rateLimit", "600/60"))',
                     'if tLength > tMax then', 'if the number of bytes in tRaw > tMax then'):
            self.assertLess(hook.index(gate), asked, gate)
        # (JSON as deep as a call may be, and no deeper)
        self.assertIn('contains "json" and not brTooDeep(tRaw) then', hook)

    def test_who_is_refused_is_told_nothing_of_why(self):
        hook = self.handler('brHook')
        # why goes to the log, for whoever sets the service up
        self.assertLess(hook.index('get brLog(sCall, "refused:" && tWhy)'),
                        hook.index('brAnswerError 401, "bad_signature"'))
        self.assertEqual(self.code.count('"bad_signature"'), 1)
        self.assertNotIn('"bad_signature", tWhy', self.code)

    def test_signatures_and_secrets_are_compared_as_bytes_in_a_time_that_tells_nothing(self):
        problem = self.handler('brHookProblem')
        self.assertIn('if brSameText(tBytes, tMac) then put true into tOk', problem)
        self.assertIn('if brSameText(textEncode(tGiven, "UTF-8"), textEncode(tSecret, "UTF-8")) then put true into tOk', problem)
        # the MAC and the secret meet nothing else: no "is", "=", "contains" or "begins with"
        for line in problem.split('\n'):
            if 'tMac' in line and not line.startswith('local '):
                self.assertIn(line, ('put brHmac(tKey, tSigned) into tMac', 'if brSameText(tBytes, tMac) then put true into tOk'), line)
            if 'tSecret' in line and not line.startswith('local '):
                self.assertNotRegex(line, r'tSecret (is|=|contains|<>)|(is|=|contains|with|<>) tSecret\b', line)
        # a match ends no loop early, and the time is looked at only
        # once the signature is right
        self.assertNotIn('then exit repeat\nend if', problem)
        self.assertEqual(problem.count('exit repeat'), 1)
        self.assertIn('if tCount > kHookMostSignatures then exit repeat', problem)
        self.assertLess(problem.index('if not tOk then return "the signature is not the one the secret makes'),
                        problem.index('put abs(the seconds - rTime) into tAge'))
        self.assertIn('if tAge > pHow["tolerance"] then', problem)

    def test_the_secret_is_read_by_name_and_is_caught_by_the_net(self):
        problem = self.handler('brHookProblem')
        self.assertEqual(problem.count('put remoteSecret(tName) into tSecret'), 2)
        # (remoteSecret marks the secret as asked for, so that an answer
        # that holds it is not sent)
        self.assertIn('put true into sSecretsAsked[tName]', self.handler('remoteSecret'))
        serve = self.handler('remoteServeHook')
        net = serve.index('put brSecretIn(tBody) into tLeaked')
        self.assertLess(serve.index('brHook pHandler, pSecret, pScheme, pOptions, tStatus, tBody, tHeaders, tType'), net)
        self.assertLess(net, serve.index('brOnceFinish tStatus, tBody'))
        self.assertLess(net, serve.index('brSend tStatus, tBody, tHeaders, tType'))
        # the secret of the token scheme is not handed on to the handler
        self.assertIn('if tHow["token"] is true then delete variable tEvent["headers"][the toLower of tHow["header"]]',
                      self.handler('brHook'))
        # and the page's secret is no request's: it comes from the page alone
        self.assertNotRegex(problem, r'remoteSecret\([^)]*\$_')

    def test_what_is_wrong_with_the_page_runs_nothing(self):
        hook = self.handler('brHook')
        looked = hook.index('put $_POST_RAW into tRaw')
        for line in ('if sAppStack is empty then', 'if brAppIsServed() then', 'if pHandler is an array or not brIsHandlerName(pHandler) then',
                     'put brAppHandlerKind(pHandler) into tKind', 'if not remoteHasSecret(tPart) then',
                     'put brHookHow(pScheme, pOptions, tHow) into tWhy'):
            self.assertLess(hook.index(line), looked, line)
        self.assertIn('brAnswerError 500, "internal", "The server could not complete the call.", brLog("remoteServeHook", pWhy), rStatus, rBody',
                      self.handler('brHookWrong'))
        how = self.handler('brHookHow')
        for line in ('if tKey is not among the items of tAllowed then return "the scheme" && pScheme && "has no option" && tKey',
                     'if rHow["header"] is empty then return',
                     'if rHow["tolerance"] is not an integer or rHow["tolerance"] < 1 or rHow["tolerance"] > 86400 then',
                     'is not 6 then return "the option signed has {body} in it once"'):
            self.assertIn(line, how, line)
        # a time or an id that is in a header and not signed says nothing
        self.assertIn('if not (tText contains "{timestamp}") and rHow["timestampHeader"] is not empty then', how)
        self.assertIn('constant kHookTolerance = 300\n', self.server)

    def test_the_schemes_are_what_the_services_say(self):
        how = self.handler('brHookHow')
        stripe = how[how.index('case "stripe"'):how.index('case "github"')]
        for line in ('put "Stripe-Signature" into rHow["header"]', 'put "hex" into rHow["encoding"]',
                     'put "{timestamp}.{body}" into rHow["signed"]', 'put "id" into rHow["idField"]'):
            self.assertIn(line, stripe, line)
        github = how[how.index('case "github"'):how.index('case "standard"')]
        for line in ('put "X-Hub-Signature-256" into rHow["header"]', 'put "sha256=" into rHow["prefix"]',
                     'put "{body}" into rHow["signed"]', 'put "X-GitHub-Delivery" into rHow["idHeader"]'):
            self.assertIn(line, github, line)
        standard = how[how.index('case "standard"'):how.index('case "hmac"')]
        for line in ('put "webhook-signature" into rHow["header"]', 'put "base64" into rHow["encoding"]',
                     'put "{id}.{timestamp}.{body}" into rHow["signed"]', 'put "webhook-id" into rHow["idHeader"]',
                     'put "webhook-timestamp" into rHow["timestampHeader"]', 'put "base64" into rHow["secretEncoding"]'):
            self.assertIn(line, standard, line)
        problem = self.handler('brHookProblem')
        # Stripe: the time and each v1; the standard: each "v1," of the list
        self.assertIn('else if char 1 to tAt - 1 of tLine is "v1" then', problem)
        self.assertIn('if tLine begins with "v1," then put char 4 to -1 of tLine & return after tSigs', problem)
        self.assertIn('if tSecret begins with "whsec_" then delete char 1 to 6 of tSecret', problem)
        # the body is signed as the bytes that came, never as text made of them
        self.assertIn('put textEncode(tBefore, "UTF-8") & pRaw & textEncode(tAfter, "UTF-8") into tSigned', problem)
        self.assertIn('constant kHookMostSignatures = 8\n', self.server)

    def test_hmac_is_rfc_2104_over_the_engines_sha_256(self):
        self.assertIn('return brHmacWith(pKey, pData, "sha-256")', self.handler('brHmac'))
        mac = self.handler('brHmacWith')
        self.assertIn('if the number of bytes in pKey > 64 then put messageDigest(pKey, pDigest) into pKey', mac)
        self.assertIn('put numToByte(tCode bitXor 54) after tInner', mac)
        self.assertIn('put numToByte(tCode bitXor 92) after tOuter', mac)
        self.assertIn('return messageDigest(tOuter & messageDigest(tInner & pData, pDigest), pDigest)', mac)
        # (SHA-1 for two-step sign-in's codes, and for nothing else)
        server = read('server', 'beyond-remote-server.livecodescript')
        self.assertEqual(re.findall(r'brHmacWith\([^)]*"sha-1"\)', server), ['brHmacWith(pKey, tCounter, "sha-1")'])
        public = self.handler('remoteHmac')
        self.assertIn('if not (pData is strictly a binary string) then put textEncode(pData, "UTF-8") into pData', public)
        self.assertIn('if pData is an array or pKey is an array or pKey is empty then', public)

    def test_a_delivery_is_handled_once_and_one_that_failed_again(self):
        hook = self.handler('brHook')
        # a record is named by a digest of the handler and the id: no
        # request names a file
        self.assertIn('messageDigest(textEncode("hook" & return & the toLower of pHandler & return & tId, "UTF-8"), "sha-256"), tName)', hook)
        claim = hook.index('if not brOnceClaim("hook", tName, "hook", "hook json", sCall, true, rStatus, rBody, rHeaders) then')
        self.assertLess(claim, hook.index('dispatch function pHandler'))
        serve = self.handler('remoteServeHook')
        kept = serve.index('if tStatus is 200 then')
        self.assertLess(kept, serve.index('brOnceFinish tStatus, tBody'))
        self.assertLess(serve.index('brOnceFinish tStatus, tBody'), serve.index('else\nbrOnceAbandon\nend if'))
        abandon = self.handler('brOnceAbandon')
        self.assertIn('delete folder (tFile & ".run")', abandon)
        self.assertNotIn('url (', abandon)
        # an answer that was kept is given again as it was, with no word added
        self.assertIn('if brOnceReplay(tFile, pDigest, pPart is "once", rStatus, rBody) then return false', self.handler('brOnceClaim'))
        self.assertIn('if pSayAgain is true and the last char of rBody is "}" then', self.handler('brOnceReplay'))
        # and the records are cleared away with those of calls
        self.assertIn('brSweepKept "once"\nbrSweepKept "hook"', self.handler('brSweepOnce'))

    def test_nobody_is_signed_in_in_a_webhooks_handler(self):
        self.assertIn('if sInHook is true then\nthrow "remoteSignIn: not in the handler of a webhook"\nend if', self.handler('remoteSignIn'))
        user = self.handler('remoteUser')
        self.assertLess(user.index('if sInHook is true or sInTask is true then return empty'), user.index('brStartSession'))
        out = self.handler('remoteSignOut')
        self.assertLess(out.index('if sInHook is true or sInTask is true then exit remoteSignOut'), out.index('brFreshSession false'))
        hook = self.handler('brHook')
        self.assertLess(hook.index('put true into sInHook'), hook.index('dispatch function pHandler'))
        self.assertEqual(hook.count('put false into sInHook'), 2)
        serve = self.handler('remoteServeHook')
        self.assertIn('put false into sInHook', serve)
        self.assertIn('put false into sErrorsInBody', serve)
        self.assertNotIn('brStartSession', serve + hook)

    def test_a_command_answers_plainly_whatever_the_engine_left_in_the_result(self):
        hook = self.handler('brHook')
        command = hook[hook.index('dispatch command pHandler to stack sAppStack with tEvent'):hook.index('catch tError', hook.index('dispatch command'))]
        self.assertIn('put empty into tValue', command)
        self.assertNotIn('the result', command)
        function = hook[hook.index('dispatch function pHandler'):hook.index('else', hook.index('dispatch function pHandler'))]
        self.assertIn('put the result into tValue', function)

    def test_the_check_signs_as_the_services_do_and_breaks_each_signature(self):
        check = repo_read('tools', 'ci', 'remote_check.py')
        leg = check[check.index('def check_hooks(engine, work, results, repo):'):check.index('TOOLS_APP = ')]
        for word in ("'hooks: the example of GitHub\\'s own documentation is taken as signed right'",
                     "'hooks: one whose body was changed after it was signed'", "'hooks: one signed right six minutes ago",
                     "'hooks: an event sent again, signed anew as Stripe signs each try, is answered as it was and not handled again'",
                     "'hooks: four tries at one delivery at the same moment are handled once, and all answered'",
                     "'hooks: a request that dies under its handler leaves its claim on the delivery'",
                     "'hooks: no secret and no signature is in the log'"):
            self.assertIn(word, leg, word)
        self.assertIn('        check_hooks(engine, work, results, args.repo)\n', check)
        # no secret of the check is shaped like a service's key in the source
        self.assertNotRegex(check, r"'whsec_[A-Za-z0-9+/=]{16,}'")
        vectors = check[check.index('HMAC_VECTORS = ('):check.index('def hook_page(')]
        self.assertEqual(vectors.count("'b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7'"), 1)
        self.assertEqual(vectors.count("'9b09ffa71b942fcb27635fbcd5b0e944bfdc63644f0713938a7f51535c3a35e2'"), 1)

    def test_the_docs_say_what_a_webhook_is_given_and_what_is_seen_to(self):
        for text in (read('README.md'), repo_read('ide', 'Documentation', 'guides', 'Private Back Ends.md')):
            self.assertIn('## Webhooks: when another service calls you\n', text)
            for word in ('remoteServeHook "paymentEvent", "payments-hook", "stripe"', 'on paymentEvent pEvent',
                         '**`stripe`**', '**`github`**', '**`standard`**', '**`hmac`**', '**`token`**',
                         'remoteServeHook "orderEvent", "shop-hook", "hmac", tHow', '`v0:{timestamp}:{body}`',
                         '(`bad_signature`)', '**A delivery is handled once.**', '`remoteCallKey()`',
                         '**A delivery whose handler failed is handled when it comes again.**', '**Nobody is signed in.**',
                         'End such a function with a `return`', '"payments-hook, payments-hook-new"',
                         'remote_kit.py hook http://127.0.0.1:8088/payments.lc', '`remoteHmac(tData, tKey)`',
                         'with a public key (PayPal, Discord)', '**`check` reads the page too.**'):
                self.assertIn(word, text, word)
            # every option the library takes is named, and no other
            options = re.search(r'put "([a-zA-Z,]+)" into tAllowed\nbreak\ncase "token"', self.code).group(1).split(',')
            section = text[text.index('## Webhooks: when another service calls you'):]
            for option in options:
                self.assertIn('`%s`' % option, section, option)
        readme = read('README.md')
        self.assertIn("- **A webhook's handler runs only for a request that is signed\n  right, and once for a delivery.**", readme)
        self.assertIn("A webhook's page (`remoteServeHook`) speaks the service's protocol", readme)
        for code in ('bad_signature', 'method', 'length', 'too_large', 'too_many', 'once_running', 'once_unfinished'):
            self.assertIn('"%s"' % code, self.code, code)
            self.assertIn('`%s`' % code, readme[readme.index("A webhook's page (`remoteServeHook`)"):], code)
        plan = read('PLAN.md')
        self.assertIn('### The third wave: what people ask for', plan)
        self.assertIn('  python3 tools/remote/remote_kit.py hook URL --kit DIR --secret NAME\n', remote_kit.__doc__)
        self.assertIn('  hooks      webhooks (remoteServeHook)', remote_check.__doc__)

    def test_check_knows_a_webhooks_page(self):
        page = ('<?lc\nstart using stack "../private/jsoncodec.livecodescript"\n'
                'start using stack "../private/beyond-remote-server.livecodescript"\n'
                'remoteApp "../private/quote-app.livecodescript"\n%s\n?>\n')
        with tempfile.TemporaryDirectory() as tmp:
            kit = os.path.join(tmp, 'kit')
            remote_kit.make(kit, REPO)
            with open(os.path.join(kit, 'private', 'quote-app.livecodescript'), 'a', encoding='utf-8') as f:
                f.write('\non paymentEvent pEvent\n   put 1 into tSeen\nend paymentEvent\n'
                        '\nfunction askedEvent pEvent\n   get 1\nend askedEvent\n'
                        '\nfunction toldEvent pEvent\n   return "ok"\nend toldEvent\n')

            def write(name, lines):
                with open(os.path.join(kit, 'site', name), 'w', encoding='utf-8') as f:
                    f.write(page % lines)

            def about(lists, word):
                return [line for line in lists if word in line]

            write('pay.lc', 'remoteServeHook "paymentEvent", "payments-hook, Payments-New", "stripe"')
            write('told.lc', 'remoteServeHook "toldEvent", "payments-hook", "github"')
            errors, warnings = remote_kit.check(kit)
            self.assertEqual(errors, [])
            # a secret the deployment does not have yet: said, since deploy never copies one
            self.assertEqual(about(warnings, 'signs with the secret'),
                             ['site/pay.lc signs with the secret payments-hook, which private/remote-secrets.txt does not have: '
                              'on the server, "remote_kit.py secret --kit ... --name payments-hook" keeps it',
                              'site/pay.lc signs with the secret payments-new, which private/remote-secrets.txt does not have: '
                              'on the server, "remote_kit.py secret --kit ... --name payments-new" keeps it',
                              'site/told.lc signs with the secret payments-hook, which private/remote-secrets.txt does not have: '
                              'on the server, "remote_kit.py secret --kit ... --name payments-hook" keeps it'])
            remote_kit.set_secret(kit, 'payments-hook', 'a key of the test 0123')
            remote_kit.set_secret(kit, 'payments-new', 'another key of the test 0123')
            errors, warnings = remote_kit.check(kit)
            self.assertEqual((errors, about(warnings, 'signs with the secret')), ([], []))
            # a command answers plainly whatever it leaves; a function answers what it returns
            self.assertEqual(about(warnings, 'never says'), [])
            write('asked.lc', 'remoteServeHook "ASKEDEVENT", "payments-hook", "github"')
            self.assertEqual(about(remote_kit.check(kit)[1], 'never says'),
                             ['site/asked.lc runs the function ASKEDEVENT for a webhook, which never says "return": the service '
                              'is answered with whatever the engine\'s result held last'])
            os.remove(os.path.join(kit, 'site', 'asked.lc'))
            # a webhook's handler that is a call as well lets in what the signature keeps out
            write('calls.lc', 'remoteExpose "quoteFor, PaymentEvent"\nremoteServe')
            errors, warnings = remote_kit.check(kit)
            self.assertEqual(errors, ['site/calls.lc exposes PaymentEvent, which site/pay.lc runs for a webhook: a client could '
                                      'send it an event that nobody signed'])
            write('calls.lc', 'remoteExpose "quoteFor"\nremoteServe')
            self.assertEqual(remote_kit.check(kit)[0], [])
        self.assertIn("a\n      webhook's handler that clients can call as well", remote_kit.__doc__)


class HookSender(unittest.TestCase):
    """The kit's "hook" command: a delivery signed as a service signs."""

    def test_it_signs_as_the_published_examples_are_signed(self):
        # GitHub's documentation, and the example the Standard Webhooks
        # libraries are tested with
        self.assertEqual(remote_kit.hook_headers('github', "It's a Secret to Everybody", b'Hello, World!'),
                         {'X-Hub-Signature-256': 'sha256=757107ea0eb2509fc211221cce984b8a37570b6d7586c22c46f4379c8b043e17'})
        secret = 'wh' + 'sec_' + 'MfKQ9r8GKYqrTwjUPD8ILPZIo2LaLaSw'
        for written in (secret, secret[6:]):
            self.assertEqual(remote_kit.hook_headers('standard', written, b'{"test": 2432232314}', 1614265330, 'msg_p5jXN8AQM9LWM0D4loKWxJek'),
                             {'webhook-id': 'msg_p5jXN8AQM9LWM0D4loKWxJek', 'webhook-timestamp': '1614265330',
                              'webhook-signature': 'v1,g0hM9SsE+OTPJTGt/tmIKtSyZlE3uFJELVlNIOLJ1OE='})

    def test_stripe_signs_the_time_with_the_body(self):
        import hmac as hmac_module
        made = remote_kit.hook_headers('stripe', 'a key', b'{"id":"evt_1"}', 1700000000)
        wanted = hmac_module.new(b'a key', b'1700000000.{"id":"evt_1"}', hashlib.sha256).hexdigest()
        self.assertEqual(made, {'Stripe-Signature': 't=1700000000,v1=' + wanted})
        self.assertNotEqual(made, remote_kit.hook_headers('stripe', 'a key', b'{"id":"evt_1"}', 1700000001))

    def test_the_plain_schemes_take_a_header_of_the_pages(self):
        import base64
        import hmac as hmac_module
        mac = hmac_module.new(b'k', b'body', hashlib.sha256).digest()
        self.assertEqual(remote_kit.hook_headers('hmac', 'k', b'body', header='X-Signature'), {'X-Signature': mac.hex()})
        self.assertEqual(remote_kit.hook_headers('hmac', 'k', b'body', header='X-Sig', encoding='base64', prefix='v0='),
                         {'X-Sig': 'v0=' + base64.b64encode(mac).decode('ascii')})
        self.assertEqual(remote_kit.hook_headers('token', 'the secret', b'body', header='X-Token'), {'X-Token': 'the secret'})
        for scheme, more in (('hmac', {}), ('token', {}), ('hmac', {'header': 'X Sig'}), ('hmac', {'header': 'X-Sig\r\nX-Other'}),
                             ('hmac', {'header': 'X-Sig', 'encoding': 'base32'}), ('paypal', {}), ('standard', {}),
                             ('standard', {'delivery_id': 'a\nb'}), ('github', {'delivery_id': 'x' * 300})):
            with self.assertRaises(remote_kit.KitError, msg='%s %s' % (scheme, more)):
                remote_kit.hook_headers(scheme, 'k', b'body', **more)
        with self.assertRaises(remote_kit.KitError):
            remote_kit.hook_headers('standard', 'not base64!', b'body', delivery_id='m1')

    def served(self):
        """A server of the test's own that keeps what it was sent."""
        got = []

        class Handler(http.server.BaseHTTPRequestHandler):
            def do_POST(self):
                body = self.rfile.read(int(self.headers.get('Content-Length') or 0))
                got.append((self.path, dict((k.lower(), v) for k, v in self.headers.items()), body))
                answer = b'{"v":1,"ok":true}'
                self.send_response(200 if self.path != '/refuses' else 401)
                self.send_header('Content-Length', str(len(answer)))
                self.end_headers()
                self.wfile.write(answer)

            def log_message(self, *args):
                pass
        httpd = http.server.HTTPServer(('127.0.0.1', 0), Handler)
        threading.Thread(target=httpd.serve_forever, daemon=True).start()
        self.addCleanup(httpd.server_close)
        self.addCleanup(httpd.shutdown)
        return 'http://127.0.0.1:%d' % httpd.server_address[1], got

    def kit(self):
        work = tempfile.mkdtemp(prefix='remote-hook-test-')
        self.addCleanup(shutil.rmtree, work, True)
        kit = remote_kit.make(os.path.join(work, 'kit'))
        remote_kit.set_secret(kit, 'payments-hook', 'a key of the test, 0123456789')
        return kit

    def test_a_delivery_goes_out_signed_with_the_kits_secret(self):
        import hmac as hmac_module
        import json
        url, got = self.served()
        kit = self.kit()
        status, answer, made = remote_kit.hook(url + '/payments.lc?x=1', kit, 'Payments-Hook ', 'stripe')
        self.assertEqual((status, answer), (200, b'{"v":1,"ok":true}'))
        path, headers, body = got[0]
        self.assertEqual(path, '/payments.lc?x=1')
        self.assertEqual(headers['content-type'], 'application/json')
        event = json.loads(body.decode('utf-8'))
        self.assertEqual(event['id'], made)
        self.assertRegex(made, r'^test_[0-9a-f]{24}$')
        when, signature = re.match(r'^t=(\d+),v1=([0-9a-f]{64})$', headers['stripe-signature']).groups()
        self.assertEqual(signature, hmac_module.new(b'a key of the test, 0123456789', when.encode('ascii') + b'.' + body,
                                                    hashlib.sha256).hexdigest())
        # an id of one's own, a body of one's own
        self.assertEqual(remote_kit.hook(url + '/h.lc', kit, 'payments-hook', 'github', delivery_id='again-1')[2], 'again-1')
        self.assertEqual(got[1][1]['x-github-delivery'], 'again-1')
        remote_kit.hook(url + '/h.lc', kit, 'payments-hook', 'github', body=b'<a/>', content_type='application/xml')
        self.assertEqual((got[2][2], got[2][1]['content-type']), (b'<a/>', 'application/xml'))
        self.assertEqual(got[2][1]['x-hub-signature-256'],
                         'sha256=' + hmac_module.new(b'a key of the test, 0123456789', b'<a/>', hashlib.sha256).hexdigest())
        # the secret itself is in nothing that went out
        for _, headers, body in got:
            self.assertNotIn(b'a key of the test', body)
            self.assertNotIn('a key of the test', ' '.join(headers.values()))

    def test_nothing_goes_out_that_cannot_be_signed_and_no_secret_in_the_clear(self):
        url, got = self.served()
        kit = self.kit()
        for where, name, scheme, more in (
                (url + '/h.lc', 'no-such-secret', 'stripe', {}),
                (url + '/h.lc', '', 'stripe', {}),
                (url + '/h.lc', 'payments-hook', 'paypal', {}),
                (url + '/h.lc', 'payments-hook', 'hmac', {}),
                (url + '/h.lc', 'payments-hook', 'stripe', {'body': b'{}', 'delivery_id': 'x'}),
                ('ftp://127.0.0.1/h.lc', 'payments-hook', 'stripe', {}),
                ('http://example.test/h.lc', 'payments-hook', 'token', {'header': 'X-Token'}),
                ('http://127.0.0.1.example.test/h.lc', 'payments-hook', 'token', {'header': 'X-Token'})):
            with self.assertRaises(remote_kit.KitError, msg='%s %s %s' % (where, name, scheme)):
                remote_kit.hook(where, kit, name, scheme, **more)
        self.assertEqual(got, [])
        # the token scheme to this computer, which is where a try-out is
        self.assertEqual(remote_kit.hook(url + '/h.lc', kit, 'payments-hook', 'token', header='X-Token')[0], 200)
        self.assertEqual(got[0][1]['x-token'], 'a key of the test, 0123456789')

    def test_the_command_prints_the_answer_and_never_the_secret(self):
        import contextlib
        import io
        url, got = self.served()
        kit = self.kit()
        out = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
            self.assertEqual(remote_kit.main(['hook', url + '/h.lc', '--kit', kit, '--secret', 'payments-hook']), 0)
            self.assertEqual(remote_kit.main(['hook', url + '/refuses', '--kit', kit, '--secret', 'payments-hook', '--scheme', 'github',
                                              '--id', 'd-1']), 1)
            self.assertEqual(remote_kit.main(['hook', url + '/h.lc', '--kit', kit, '--secret', 'nothing-of-the-name']), 2)
        said = out.getvalue()
        self.assertIn('200 {"v":1,"ok":true}', said)
        self.assertIn('sent the delivery d-1', said)
        self.assertIn('the page did not take the signature', said)
        self.assertIn('has no secret named nothing-of-the-name', said)
        self.assertNotIn('a key of the test', said)
        self.assertIn('  python3 tools/remote/remote_kit.py hook URL --kit DIR --secret NAME\n', remote_kit.__doc__)


class ServerNotes(unittest.TestCase):
    """remoteLog: a handler's own line in the server's log."""

    def setUp(self):
        server = read('server', 'beyond-remote-server.livecodescript')
        self.body = server[server.index('command remoteLog pText'):server.index('end remoteLog')]

    def test_a_note_is_one_line_of_a_bounded_length(self):
        self.assertIn('if pText is an array then throw "remoteLog: a text"', self.body)
        # every control character but the return, which the log's own
        # writer turns into " / ": nothing a caller sent starts a line
        self.assertIn(r'replaceText(char 1 to 2000 of pText, "[\x00-\x09\x0B-\x1F\x7F]", " ")', self.body)
        self.assertIn('get brLog(sCall, "note:" && pText)', self.body)
        server = read('server', 'beyond-remote-server.livecodescript')
        writer = server[server.index('private function brLog pCall, pWhat'):server.index('end brLog')]
        self.assertIn('replace return with " / " in pWhat', writer)

    def test_a_secret_is_looked_for_before_the_cut_and_after_it(self):
        # before: a secret the cut goes through would be written in part
        first = self.body.index('put brSecretIn(pText) into tLeaked')
        cut = self.body.index('char 1 to 2000 of pText')
        again = self.body.index('if tLeaked is empty then put brSecretIn(pText) into tLeaked')
        write = self.body.index('get brLog(')
        self.assertLess(first, cut)
        self.assertLess(cut, again)
        self.assertLess(again, write)
        self.assertIn('put "(a line that held the secret" && tLeaked && "was not written)" into pText', self.body)
        self.assertEqual(self.body.count('brLog('), 1)

    def test_the_check_runs_it_and_the_docs_say_what_it_writes(self):
        check = repo_read('tools', 'ci', 'remote_check.py')
        for row in ('remoteLog writes a handler\\\'s note to the log, as one line that says which call wrote it',
                    'a long note is cut at 2000 characters', 'nor in part, when the cut would go through the secret',
                    'a webhook\\\'s handler writes its note the same way'):
            self.assertIn(row, check)
        for text in (read('README.md'), repo_read('ide', 'Documentation', 'guides', 'Private Back Ends.md')):
            self.assertIn('## A note in the log', text)
            for words in ('remoteLog "the provider made no checkout for order"', '2000 characters', '**A secret is not written.**'):
                self.assertIn(words, text)
        self.assertIn('remoteLog writes', repo_read('CHANGELOG.md'))


class Provider(unittest.TestCase):
    """The kit's stand-in for a payment provider ("remote_kit.py
    provider"): what the shop sample is tried against. It answers as
    Stripe's documentation of Checkout was read; it is not Stripe."""

    KEY = 'the key of the test, 0123456789'
    HOOK = 'the hook secret of the test, 0123456789'
    FIELDS = {'mode': 'payment', 'success_url': 'http://127.0.0.1:1/?order=o1', 'cancel_url': 'http://127.0.0.1:1/?order=o1&back=1',
              'client_reference_id': 'o1', 'metadata[order]': 'o1',
              'line_items[0][quantity]': '2', 'line_items[0][price_data][currency]': 'eur',
              'line_items[0][price_data][unit_amount]': '900', 'line_items[0][price_data][product_data][name]': 'Mug',
              'line_items[1][quantity]': '1', 'line_items[1][price_data][currency]': 'eur',
              'line_items[1][price_data][unit_amount]': '1500', 'line_items[1][price_data][product_data][name]': 'Poster'}

    def kit(self, *names):
        work = tempfile.mkdtemp(prefix='remote-provider-test-')
        self.addCleanup(shutil.rmtree, work, True)
        kit = remote_kit.make(os.path.join(work, 'kit'))
        for name, value in (('payments-key', self.KEY), ('payments-hook', self.HOOK)):
            if not names or name in names:
                remote_kit.set_secret(kit, name, value)
        return kit

    def started(self, hook_url=''):
        httpd = remote_kit.provider(self.kit(), hook_url, 0)
        threading.Thread(target=httpd.serve_forever, daemon=True).start()
        self.addCleanup(httpd.server_close)
        self.addCleanup(httpd.shutdown)
        httpd.state.waits = (0.05, 0.05)
        return httpd.state

    def listener(self, statuses=()):
        """A webhook's page of the test's own: it keeps what it was
        sent, and answers with the statuses in turn, then 200."""
        got = []
        answers = list(statuses)

        class Handler(http.server.BaseHTTPRequestHandler):
            def do_POST(self):
                body = self.rfile.read(int(self.headers.get('Content-Length') or 0))
                got.append((dict((k.lower(), v) for k, v in self.headers.items()), body))
                self.send_response(answers.pop(0) if answers else 200)
                self.send_header('Content-Length', '0')
                self.end_headers()

            def log_message(self, *args):
                pass
        httpd = http.server.HTTPServer(('127.0.0.1', 0), Handler)
        threading.Thread(target=httpd.serve_forever, daemon=True).start()
        self.addCleanup(httpd.server_close)
        self.addCleanup(httpd.shutdown)
        return 'http://127.0.0.1:%d/payment-hook.lc' % httpd.server_address[1], got

    def ask(self, state, method, path, fields=None, key=None, headers=None):
        import json
        import urllib.parse
        h = dict(headers or {})
        if key is not None:
            h['Authorization'] = 'Bearer ' + key
        body = None
        if fields is not None:
            body = urllib.parse.urlencode(fields).encode('utf-8')
            h['Content-Type'] = 'application/x-www-form-urlencoded'
        conn = http.client.HTTPConnection('127.0.0.1', int(state.address.rsplit(':', 1)[1]), timeout=30)
        try:
            conn.request(method, path, body, h)
            r = conn.getresponse()
            data = r.read()
            try:
                value = json.loads(data.decode('utf-8'))
            except ValueError:
                value = None
            return r.status, value, data, r.getheader('Location')
        finally:
            conn.close()

    def made(self, state, **more):
        status, value, _, _ = self.ask(state, 'POST', '/v1/checkout/sessions', dict(self.FIELDS, **more), self.KEY)
        self.assertEqual(status, 200, value)
        return value

    def test_it_needs_the_deployments_two_secrets_and_listens_on_this_computer_alone(self):
        for names in (('payments-key',), ('payments-hook',)):
            with self.assertRaises(remote_kit.KitError) as raised:
                remote_kit.provider(self.kit(*names), '', 0)
            self.assertIn('has no secret named payments-', str(raised.exception))
            self.assertNotIn('0123456789', str(raised.exception))
        with self.assertRaises(remote_kit.KitError):
            remote_kit.provider(self.kit(), 'ftp://127.0.0.1/hook', 0)
        state = self.started()
        self.assertRegex(state.address, r'^http://127\.0\.0\.1:\d+$')
        import inspect
        self.assertIn("TryOutServer(('127.0.0.1', port), provider_handler_class(state), bind_and_activate=False)",
                      inspect.getsource(remote_kit.provider))

    def test_a_checkout_is_made_for_the_deployments_key_and_no_other(self):
        import base64
        state = self.started()
        for headers in ({}, {'Authorization': 'Bearer ' + self.KEY + 'x'}, {'Authorization': 'Bearer'},
                        {'Authorization': 'Basic ' + base64.b64encode(b'somebody:' + self.KEY.encode('ascii')).decode('ascii')},
                        {'Authorization': 'Basic not base64 at all'}):
            status, value, data, _ = self.ask(state, 'POST', '/v1/checkout/sessions', self.FIELDS, headers=headers)
            self.assertEqual((status, value['error']['message']), (401, 'Invalid API Key provided.'), headers)
            self.assertNotIn(self.KEY.encode('ascii'), data)
        self.assertEqual(state.sessions, {})
        session = self.made(state)
        self.assertRegex(session['id'], r'^cs_test_[0-9a-f]{48}$')
        self.assertEqual(session['url'], '%s/pay/%s' % (state.address, session['id']))
        self.assertEqual((session['amount_total'], session['currency'], session['status'], session['payment_status'], session['mode']),
                         (3300, 'eur', 'open', 'unpaid', 'payment'))
        self.assertEqual((session['client_reference_id'], session['metadata'], session['payment_intent'], session['livemode']),
                         ('o1', {'order': 'o1'}, None, False))
        self.assertEqual((session['success_url'], session['cancel_url']), (self.FIELDS['success_url'], self.FIELDS['cancel_url']))
        # the key as Stripe's libraries send it: the user of Basic
        basic = {'Authorization': 'Basic ' + base64.b64encode(self.KEY.encode('ascii') + b':').decode('ascii')}
        self.assertEqual(self.ask(state, 'POST', '/v1/checkout/sessions', self.FIELDS, headers=basic)[0], 200)

    def test_a_checkout_is_read_back_by_its_id(self):
        state = self.started()
        session = self.made(state)
        status, value, _, _ = self.ask(state, 'GET', '/v1/checkout/sessions/' + session['id'], key=self.KEY)
        self.assertEqual((status, value), (200, session))
        self.assertEqual(self.ask(state, 'GET', '/v1/checkout/sessions/' + session['id'])[0], 401)
        # (it counts the reads it answered, for the check of how often the sample asks)
        self.assertEqual(state.reads, 1)
        status, value, _, _ = self.ask(state, 'GET', '/v1/checkout/sessions/cs_test_00', key=self.KEY)
        self.assertEqual((status, value['error']['code']), (404, 'resource_missing'))
        # the stand-in has the checkout sessions alone, and says so
        status, value, _, _ = self.ask(state, 'POST', '/v1/refunds', {'payment_intent': 'pi_1'}, self.KEY)
        self.assertEqual(status, 404)
        self.assertIn('The stand-in has the checkout sessions alone', value['error']['message'])

    def test_what_is_no_checkout_is_refused_with_the_field_that_is_wrong(self):
        import time
        state = self.started()
        now = int(time.time())
        for change, param in (
                ({'mode': 'subscription'}, 'mode'), ({'mode': None}, 'mode'),
                ({'success_url': None}, 'success_url'), ({'success_url': 'javascript:alert(1)'}, 'success_url'),
                ({'cancel_url': 'not an address'}, 'cancel_url'),
                ({'line_items[0][quantity]': '0'}, 'line_items[0][quantity]'),
                ({'line_items[0][quantity]': '1.5'}, 'line_items[0][quantity]'),
                ({'line_items[1][price_data][unit_amount]': '-5'}, 'line_items[1][price_data][unit_amount]'),
                ({'line_items[1][price_data][unit_amount]': '15.00'}, 'line_items[1][price_data][unit_amount]'),
                ({'line_items[0][price_data][currency]': 'euro'}, 'line_items[0][price_data][currency]'),
                ({'line_items[1][price_data][currency]': 'usd'}, 'line_items'),
                ({'line_items[0][price_data][product_data][name]': ' '}, 'line_items[0][price_data][product_data][name]'),
                ({'expires_at': str(now + 60)}, 'expires_at'), ({'expires_at': str(now + 3 * 86400)}, 'expires_at'),
                ({'expires_at': 'tomorrow'}, 'expires_at')):
            fields = dict(self.FIELDS)
            for name, value in change.items():
                if value is None:
                    del fields[name]
                else:
                    fields[name] = value
            status, value, _, _ = self.ask(state, 'POST', '/v1/checkout/sessions', fields, self.KEY)
            self.assertEqual((status, value['error'].get('param'), value['error']['type']), (400, param, 'invalid_request_error'), change)
        none = dict((k, v) for k, v in self.FIELDS.items() if not k.startswith('line_items'))
        status, value, _, _ = self.ask(state, 'POST', '/v1/checkout/sessions', none, self.KEY)
        self.assertEqual((status, value['error']['param']), (400, 'line_items'))
        self.assertEqual(state.sessions, {})
        self.assertEqual(self.made(state, expires_at=str(now + 3600))['expires_at'], now + 3600)

    def test_a_request_sent_twice_under_one_key_is_one_checkout(self):
        state = self.started()
        key = {'Idempotency-Key': 'a-key-of-the-test'}
        first = self.ask(state, 'POST', '/v1/checkout/sessions', self.FIELDS, self.KEY, key)
        again = self.ask(state, 'POST', '/v1/checkout/sessions', self.FIELDS, self.KEY, key)
        self.assertEqual((first[0], again[0], again[1]), (200, 200, first[1]))
        self.assertEqual(len(state.sessions), 1)
        status, value, _, _ = self.ask(state, 'POST', '/v1/checkout/sessions', dict(self.FIELDS, client_reference_id='o2'), self.KEY, key)
        self.assertEqual((status, value['error']['type']), (400, 'idempotency_error'))
        # no key: each request is a checkout
        self.made(state)
        self.made(state)
        self.assertEqual(len(state.sessions), 3)

    def signed_right(self, headers, body):
        import hmac as hmac_module
        when, signature = re.match(r'^t=(\d+),v1=([0-9a-f]{64})$', headers['stripe-signature']).groups()
        return signature == hmac_module.new(self.HOOK.encode('utf-8'), when.encode('ascii') + b'.' + body, hashlib.sha256).hexdigest()

    def test_each_button_does_one_thing_and_tells_the_webhooks_page_signed(self):
        import json
        hook, got = self.listener()
        state = self.started(hook)

        def event(index):
            headers, body = got[index]
            self.assertTrue(self.signed_right(headers, body))
            value = json.loads(body.decode('utf-8'))
            self.assertRegex(value['id'], r'^evt_test_[0-9a-f]{24}$')
            return value['type'], value['data']['object']

        # paid
        paid = self.made(state)
        page = self.ask(state, 'GET', '/pay/' + paid['id'])
        self.assertEqual(page[0], 200)
        for words in (b'2 &times; Mug', b'18.00 EUR', b'33.00 EUR', b'It takes no card and moves no money.', b'value="pay"', b'value="later"',
                      b'value="back"', b'value="expire"'):
            self.assertIn(words, page[2])
        status, _, _, where = self.ask(state, 'POST', '/pay/' + paid['id'], {'what': 'pay'})
        self.assertEqual((status, where), (303, self.FIELDS['success_url']))
        kind, session = event(0)
        self.assertEqual((kind, session['id'], session['status'], session['payment_status'], session['amount_total']),
                         ('checkout.session.completed', paid['id'], 'complete', 'paid', 3300))
        self.assertRegex(session['payment_intent'], r'^pi_test_[0-9a-f]{24}$')
        # (what was sent is what the provider now answers)
        self.assertEqual(self.ask(state, 'GET', '/v1/checkout/sessions/' + paid['id'], key=self.KEY)[1], session)
        # and not a second time
        for what in ('pay', 'later', 'expire'):
            status, _, data, where = self.ask(state, 'POST', '/pay/' + paid['id'], {'what': what})
            self.assertEqual((status, where), (200, None))
            self.assertIn(b'This checkout is complete.', data)
        self.assertEqual(len(got), 1)

        # left, and let expire
        left = self.made(state)
        status, _, _, where = self.ask(state, 'POST', '/pay/' + left['id'], {'what': 'back'})
        self.assertEqual((status, where, len(got)), (303, self.FIELDS['cancel_url'], 1))
        status, _, _, where = self.ask(state, 'POST', '/pay/' + left['id'], {'what': 'expire'})
        self.assertEqual((status, where), (303, self.FIELDS['cancel_url']))
        self.assertEqual((event(1)[0], event(1)[1]['status'], event(1)[1]['payment_status']), ('checkout.session.expired', 'expired', 'unpaid'))
        self.assertIn(b'This checkout is expired.', self.ask(state, 'POST', '/pay/' + left['id'], {'what': 'pay'})[2])

        # a payment that arrives later, and one that does not
        slow = self.made(state)
        self.assertIn(b'not waiting for a payment to arrive', self.ask(state, 'POST', '/bank/' + slow['id'], {'what': 'arrived'})[2])
        self.assertEqual(self.ask(state, 'POST', '/pay/' + slow['id'], {'what': 'later'})[0], 303)
        self.assertEqual((event(2)[0], event(2)[1]['status'], event(2)[1]['payment_status']), ('checkout.session.completed', 'complete', 'unpaid'))
        self.assertIn(b'value="arrived"', self.ask(state, 'GET', '/bank/' + slow['id'])[2])
        self.assertEqual(self.ask(state, 'POST', '/bank/' + slow['id'], {'what': 'arrived'})[0], 200)
        self.assertEqual((event(3)[0], event(3)[1]['payment_status']), ('checkout.session.async_payment_succeeded', 'paid'))
        self.assertIn(b'not waiting for a payment to arrive', self.ask(state, 'POST', '/bank/' + slow['id'], {'what': 'bounced'})[2])
        lost = self.made(state)
        self.ask(state, 'POST', '/pay/' + lost['id'], {'what': 'later'})
        self.ask(state, 'POST', '/bank/' + lost['id'], {'what': 'bounced'})
        self.assertEqual((event(5)[0], event(5)[1]['payment_status']), ('checkout.session.async_payment_failed', 'unpaid'))

        # a button of the other page, a word that is no button, a checkout there is not
        for path, what in (('/pay/' + lost['id'], 'arrived'), ('/bank/' + lost['id'], 'pay'), ('/pay/' + lost['id'], 'refund')):
            self.assertIn(b'Not something this page does.', self.ask(state, 'POST', path, {'what': what})[2])
        self.assertIn(b'There is no such checkout.', self.ask(state, 'POST', '/pay/cs_test_00', {'what': 'pay'})[2])
        for path in ('/pay/cs_test_00', '/pay/../v1', '/', '/bank/'):
            self.assertEqual(self.ask(state, 'GET', path)[0], 404, path)
        self.assertEqual(len(got), 6)
        self.assertEqual([d[1:] for d in state.deliveries], [(json.loads(body.decode('utf-8'))['type'], 200) for _, body in got])
        # neither secret is in anything that went out or was shown
        for headers, body in got:
            for secret in (self.KEY, self.HOOK):
                self.assertNotIn(secret.encode('utf-8'), body)
                self.assertNotIn(secret, ' '.join(headers.values()))

    def wait_for(self, done):
        import time
        # (a connection that is refused takes a second or two on Windows)
        until = time.time() + 30
        while time.time() < until and not done():
            time.sleep(0.02)
        self.assertTrue(done())

    def test_an_event_that_is_not_taken_is_sent_again_twice_and_then_no_more(self):
        import time
        hook, got = self.listener((500, 401))
        state = self.started(hook)
        self.ask(state, 'POST', '/pay/' + self.made(state)['id'], {'what': 'pay'})
        self.wait_for(lambda: len(state.deliveries) == 3)
        self.assertEqual([d[2] for d in state.deliveries], [500, 401, 200])
        self.assertEqual(len(set(body for _, body in got)), 1)
        self.assertEqual(len(set(d[0] for d in state.deliveries)), 1)
        # (each try is signed anew: the time is in the signature)
        self.assertTrue(all(self.signed_right(headers, body) for headers, body in got))

        # taken at the second try: there is no third
        hook, got = self.listener((503,))
        state = self.started(hook)
        self.ask(state, 'POST', '/pay/' + self.made(state)['id'], {'what': 'pay'})
        self.wait_for(lambda: len(state.deliveries) == 2)
        time.sleep(0.3)
        self.assertEqual([d[2] for d in state.deliveries], [503, 200])

        hook, got = self.listener((500, 500, 500, 500))
        state = self.started(hook)
        self.ask(state, 'POST', '/pay/' + self.made(state)['id'], {'what': 'pay'})
        self.wait_for(lambda: len(state.deliveries) == 3)
        time.sleep(0.3)
        self.assertEqual([d[2] for d in state.deliveries], [500, 500, 500])

        # a page that is not there: noted, and the customer is sent back all the same
        state = self.started('http://127.0.0.1:1/payment-hook.lc')
        status, _, _, where = self.ask(state, 'POST', '/pay/' + self.made(state)['id'], {'what': 'pay'})
        self.assertEqual((status, where), (303, self.FIELDS['success_url']))
        self.wait_for(lambda: len(state.deliveries) == 3)
        self.assertEqual([d[2] for d in state.deliveries], [None, None, None])
        # and no page named: nothing is sent, the checkout is paid
        state = self.started('')
        session = self.made(state)
        self.assertEqual(self.ask(state, 'POST', '/pay/' + session['id'], {'what': 'pay'})[0], 303)
        self.assertEqual((state.deliveries, len(state.sent), state.sessions[session['id']]['payment_status']), ([], 1, 'paid'))

    def test_what_an_order_names_is_text_on_the_page(self):
        state = self.started()
        session = self.made(state, **{'line_items[0][price_data][product_data][name]': '<script>alert(1)</script> & "more"'})
        page = self.ask(state, 'GET', '/pay/' + session['id'])[2]
        self.assertIn(b'&lt;script&gt;alert(1)&lt;/script&gt; &amp; &quot;more&quot;', page)
        self.assertNotIn(b'<script', page)

    def test_the_command_says_what_to_write_into_the_settings_and_no_secret(self):
        import contextlib
        import io
        import socket
        from unittest import mock
        kit = self.kit()
        out = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out), \
                mock.patch.object(remote_kit.TryOutServer, 'serve_forever', side_effect=KeyboardInterrupt):
            self.assertEqual(remote_kit.main(['provider', '--kit', kit, '--hook', 'http://127.0.0.1:8088/payment-hook.lc', '--port', '0']), 0)
            self.assertEqual(remote_kit.main(['provider', '--kit', os.path.join(kit, 'no-such-folder'), '--hook', 'http://127.0.0.1:1/h.lc']), 2)
            self.assertEqual(remote_kit.main(['provider', '--kit', self.kit('payments-key'), '--hook', 'http://127.0.0.1:1/h.lc',
                                              '--port', '0']), 2)
            self.assertEqual(remote_kit.main(['provider', '--kit', kit, '--hook', 'mailto:someone', '--port', '0']), 2)
            taken = socket.socket()
            self.addCleanup(taken.close)
            taken.bind(('127.0.0.1', 0))
            taken.listen(1)
            if os.name != 'nt':
                # (Windows lets a second listener have a port that is in use)
                self.assertEqual(remote_kit.main(['provider', '--kit', kit, '--hook', 'http://127.0.0.1:1/h.lc',
                                                  '--port', str(taken.getsockname()[1])]), 2)
                self.assertIn('cannot be listened on', out.getvalue())
        said = out.getvalue()
        self.assertRegex(said, r'The stand-in payment provider is at http://127\.0\.0\.1:\d+  \(Ctrl\+C stops it\)\.')
        self.assertIn('It takes no card and moves no money.', said)
        self.assertRegex(said, r'\n    site: http://127\.0\.0\.1:8088\n    provider: http://127\.0\.0\.1:\d+\n')
        self.assertIn('has no secret named payments-hook', said)
        self.assertIn('not an http or https address: mailto:someone', said)
        self.assertNotIn('0123456789', said)
        self.assertEqual(remote_kit.PROVIDER_PORT, 8090)
        self.assertIn('  python3 tools/remote/remote_kit.py provider --kit DIR --hook URL [--port N]\n', remote_kit.__doc__)
        self.assertIn('It takes no\n      card and moves no money', remote_kit.__doc__)


class ShopSample(unittest.TestCase):
    """The fifth sample: a shop paid through a provider's checkout.
    What its source must keep; what it does is the check's (check_shop)."""

    def setUp(self):
        self.app = read('sample', 'shop', 'private', 'shop-app.livecodescript')
        self.lc = read('sample', 'shop', 'site', 'remote.lc')
        self.hook = read('sample', 'shop', 'site', 'payment-hook.lc')
        self.page = read('sample', 'shop', 'site', 'index.html')

    def handler(self, name):
        found = re.search(r'^(?:private )?(?:function|command|on) %s\b.*?^end %s$' % (name, name), self.app, re.M | re.S)
        self.assertIsNotNone(found, name)
        return found.group(0)

    def test_the_script_stays_on_the_server_and_holds_no_key(self):
        self.assertTrue(remote_kit.is_server_only(self.app))
        for text in (self.app, self.lc, self.hook, self.page):
            self.assertNotRegex(text, r'sk_(test|live)_[A-Za-z0-9]{8}')
            self.assertNotRegex(text, r'whsec_[A-Za-z0-9+/]{8}')
        self.assertEqual(self.app.count('remoteSecret("payments-key")'), 2)
        for word in ('payments-key', 'payments-hook', 'shop-app', 'shop-settings', 'api.stripe.com', 'cents":'):
            self.assertNotIn(word, self.page, word)

    def test_clients_call_three_handlers_and_never_the_webhooks(self):
        self.assertIn('remoteExpose "catalogue,startOrder,orderStatus"', self.lc)
        self.assertEqual(len(re.findall(r'^remoteExpose', self.lc, re.M)), 1)
        self.assertEqual(set(re.findall(r'^remoteParams "(\w+)"', self.lc, re.M)), {'catalogue', 'startOrder', 'orderStatus'})
        self.assertIn('remoteParams "startOrder", "array"', self.lc)
        self.assertIn('remoteParams "orderStatus", "text 64"', self.lc)
        self.assertIn('remoteOnce "startOrder"', self.lc)
        self.assertIn('remoteLimit "startOrder", 20, 600', self.lc)
        self.assertNotIn('paymentEvent', self.lc)
        # the webhook's page: the handler, the secret by its name, Stripe's signature; and it serves no client
        self.assertIn('remoteServeHook "paymentEvent", "payments-hook", "stripe"', self.hook)
        self.assertNotIn('remoteExpose', self.hook)
        self.assertNotIn('remoteServe\n', self.hook)
        # every public handler of the script is one of those four, or the page's own question
        public = set(re.findall(r'^(?:function|command|on) (\w+)', self.app, re.M))
        self.assertEqual(public, {'catalogue', 'startOrder', 'orderStatus', 'paymentEvent', 'shopProviderHost'})
        script = self.page[self.page.index('<script>'):]
        called = set(re.findall(r"\bcall\('(\w+)'", script)) | set(re.findall(r"callOnce\(key, '(\w+)'", script))
        self.assertEqual(called, {'catalogue', 'startOrder', 'orderStatus'})

    def test_the_one_host_asked_is_the_settings_and_a_wrong_file_does_not_end_the_page(self):
        self.assertIn('remoteSetOption "fetchHosts", value("shopProviderHost()", stack "ShopApp")', self.lc)
        host = self.handler('shopProviderHost')
        # the page calls it before remoteServe, where an error would leave the caller with an empty answer
        self.assertLess(host.index('try'), host.index('put shSettings() into tSet'))
        self.assertLess(host.index('put shSettings() into tSet'), host.index('catch tError'))
        self.assertIn('if matchText(tSet["provider"], "^(https?://[^/]+)", tHost) then return tHost', host)
        settings = self.handler('shSettings')
        self.assertIn('put "https://api.stripe.com" into tSet["provider"]', settings)
        self.assertIn('put the filename of me into tFile', settings)
        self.assertEqual(settings.count('throw "shop: shop-settings.txt'), 3)
        # nothing of a request reaches an address that is asked
        for name in ('shAskForCheckout', 'orderStatus'):
            for line in self.handler(name).splitlines():
                if 'remoteFetch(' in line:
                    self.assertRegex(line, r'remoteFetch\((?:pSet|tSet)\["provider"\] & "/v1/checkout/sessions', line)
        self.assertIn('urlEncode(tOrder["session"])', self.handler('orderStatus'))

    def test_the_sum_is_the_servers_and_nothing_of_the_basket_but_ids_and_counts_is_used(self):
        start = self.handler('startOrder')
        used = set(re.findall(r'tLine\["(\w+)"\]', start))
        self.assertEqual(used, {'item', 'quantity'})
        self.assertIn('add tPieces * tItems[tId]["cents"] to tTotal', start)
        self.assertIn('if tPieces is not an integer or tPieces < 1 or tPieces > kMostPieces then', start)
        self.assertIn('put shItemId(tLine["item"]) into tId', start)
        # the order is kept before the provider is asked, and the provider's answer is looked at before it is used
        self.assertLess(start.index('remoteStorePut kOrders, tOrder["id"], tOrder'), start.index('shAskForCheckout('))
        self.assertIn('get binaryDecode("H*", randomBytes(16), tHex)', start)
        ask = self.handler('shAskForCheckout')
        self.assertIn('put pOrder["lines"][tIndex]["cents"] into tForm[tStem & "[price_data][unit_amount]"]', ask)
        self.assertIn('put remoteCallKey() into tOptions["headers"]["Idempotency-Key"]', ask)
        self.assertNotIn('pBasket', ask)

    def test_paid_is_said_by_the_provider_for_the_orders_own_sum_under_the_lock(self):
        settle = self.handler('shSettle')
        lock, read_at = settle.index('remoteStoreLock kOrders'), settle.index('put remoteStoreGet(kOrders, tId) into tOrder')
        paid = settle.index('put "paid" into tStatus')
        write = settle.index('remoteStorePut kOrders, tId, tOrder')
        self.assertLess(lock, read_at)
        self.assertLess(read_at, paid)
        self.assertLess(paid, write)
        self.assertLess(write, settle.rindex('remoteStoreUnlock kOrders'))
        # every way out of the handler after the lock gives it back
        self.assertEqual(settle.count('exit shSettle'), 4)
        self.assertEqual(settle[lock:].count('exit shSettle'), 3)
        self.assertEqual(len(re.findall(r'remoteStoreUnlock kOrders\n\s+remoteLog [^\n]*(?:\\\n[^\n]*)?\n\s+exit shSettle', settle)), 3)
        # another checkout, another sum, another currency: not paid
        self.assertIn('if tOrder["session"] is not empty and shText(pSession["id"]) is not tOrder["session"] then', settle)
        self.assertIn('pSession["amount_total"] is not tOrder["total"] or the toLower of shText(pSession["currency"]) is not tOrder["currency"]',
                      settle)
        # a paid order is not looked at again
        self.assertIn('if tStatus is not "paid" then', settle)
        self.assertLess(settle.index('if tStatus is not "paid" then'), settle.index('checkout.session.async_payment_failed'))
        # the events' handler does nothing itself but pass the checkout on
        event = self.handler('paymentEvent')
        self.assertEqual(sorted(re.findall(r'case "([a-z_.]+)"', event)),
                         sorted(remote_kit.PROVIDER_EVENTS))
        self.assertNotIn('remoteStorePut', event)
        # and no handler a client calls writes "paid"
        for name in ('catalogue', 'startOrder', 'orderStatus'):
            self.assertNotIn('"paid" into', self.handler(name), name)
        change = self.handler('shChange')
        self.assertIn('tOrder["status"] is among the items of "new,waiting" then put pStatus into tOrder["status"]', change)

    def test_handing_over_is_a_second_step_that_is_safe_twice(self):
        finish = self.handler('shFinish')
        self.assertLess(finish.index('remoteStoreLock kOrders'), finish.index('shFulfil tOrder'))
        self.assertLess(finish.index('shFulfil tOrder'), finish.index('put true into tOrder["fulfilled"]'))
        self.assertLess(finish.index('put true into tOrder["fulfilled"]'), finish.index('remoteStoreUnlock kOrders'))
        self.assertIn('tOrder["status"] is "paid" and tOrder["fulfilled"] is not true', finish)
        self.assertIn('remoteStorePut kPaid, pOrder["id"], tSale', self.handler('shFulfil'))
        # an order that was paid and not handed over is finished by the next look at it
        self.assertIn('else if tOrder["status"] is "paid" and tOrder["fulfilled"] is not true then', self.handler('orderStatus'))

    def test_what_a_client_is_told_of_an_order_is_five_things(self):
        status = self.handler('orderStatus')
        self.assertEqual(sorted(re.findall(r'into tResult\["(\w+)"\]', status)), ['currency', 'lines', 'order', 'status', 'total'])
        self.assertEqual(sorted(re.findall(r'into tResult\["(\w+)"\]', self.handler('startOrder'))), ['order', 'pay'])
        # the provider is asked at most every few seconds for one order, whatever the page does
        self.assertIn('the seconds - tOrder["asked"] >= kAskSeconds', status)
        self.assertLess(status.index('shChange pOrder, empty, empty, "asked"'), status.index('remoteFetch('))

    def test_the_page_trusts_nothing_it_shows_and_sends_an_order_once(self):
        for word in ('innerHTML', 'outerHTML', 'insertAdjacentHTML', 'document.write', 'eval('):
            self.assertNotIn(word, self.page)
        self.assertNotRegex(self.page, r'(?:src|href)="(?:https?:)?//')
        self.assertIn("remote.callOnce(key, 'startOrder', basket())", self.page)
        self.assertIn('key = BeyondRemote.newKey();', self.page)
        # only an id of the shape the server makes is asked about
        self.assertIn(r"if (/^[0-9a-f]{32}$/.test(query.get('order') || ''))", self.page)
        self.assertIn('location.href = answer.pay;', self.page)

    def test_it_says_what_it_was_not_tried_against(self):
        self.assertIn('NOT against Stripe itself', self.app)
        for text in (read('README.md'), repo_read('ide', 'Documentation', 'guides', 'Private Back Ends.md')):
            self.assertIn('## Taking payments: the shop sample', text)
            self.assertIn('run against the kit\'s stand-in, not against Stripe.', text)
            for words in ('remote_kit.py deploy --app tools/remote/sample/shop --out ~/shop-try',
                          'remote_kit.py provider --kit ~/shop-try --hook http://127.0.0.1:8088/payment-hook.lc',
                          'checkout.session.async_payment_succeeded', '`Idempotency-Key`'):
                self.assertIn(words, text)
        self.assertIn('It is no evidence about Stripe', read('PLAN.md'))
        self.assertIn('not against Stripe', repo_read('CHANGELOG.md'))

    def test_it_deploys_with_the_curl_extension_and_is_told_of_the_secret_to_set(self):
        work = tempfile.mkdtemp(prefix='remote-shop-test-')
        self.addCleanup(shutil.rmtree, work, True)
        sample = os.path.join(REPO, 'tools', 'remote', 'sample', 'shop')
        # without the extension its calls out need, nothing is written
        errors, warnings = remote_kit.deploy(sample, os.path.join(work, 'bare'), REPO)
        self.assertEqual(len(errors), 1, errors)
        self.assertIn('private/shop-app.livecodescript (remoteFetch and the mailServer option) needs the extension '
                      'org.openxtalk.library.curl', errors[0])
        self.assertFalse(os.path.exists(os.path.join(work, 'bare', 'private')))
        # (a folder shaped as the extension is: a test has no build to take the real one from)
        curl = os.path.join(work, 'Extensions', 'org.openxtalk.library.curl')
        os.makedirs(os.path.join(curl, 'code', 'x86_64-linux'))
        for parts, data in ((('module.lcm',), b'\x00module'), (('manifest.xml',), b'<package/>'),
                            (('code', 'x86_64-linux', 'curl.so'), b'so')):
            with open(os.path.join(curl, *parts), 'wb') as f:
                f.write(data)
        out = os.path.join(work, 'out')
        errors, warnings = remote_kit.deploy(sample, out, REPO, extensions=[curl])
        self.assertEqual(errors, [])
        self.assertEqual(len(warnings), 1, warnings)
        self.assertIn('site/payment-hook.lc signs with the secret payments-hook, which private/remote-secrets.txt does not have', warnings[0])
        self.assertEqual(sorted(n for n in os.listdir(os.path.join(out, 'site')) if not n.startswith('.')),
                         ['beyond-remote.LICENSE.txt', 'beyond-remote.js', 'index.html', 'payment-hook.lc', 'remote.lc'])
        with open(os.path.join(out, 'site', 'beyond-remote.js'), encoding='utf-8') as f:
            self.assertIn('callOnce', f.read())
        # no secret and no settings travel in a deployment: both are set where it runs
        for name in ('remote-secrets.txt', 'shop-settings.txt'):
            self.assertFalse(os.path.exists(os.path.join(out, 'private', name)), name)
            self.assertFalse(os.path.exists(os.path.join(sample, 'private', name)), name)
        remote_kit.set_secret(out, 'payments-hook', 'a hook secret of the test 0123')
        remote_kit.set_secret(out, 'payments-key', 'a key of the test 0123456789')
        self.assertEqual(remote_kit.check(out), ([], []))

    def test_its_page_is_used_in_a_browser_as_a_customer_would(self):
        check = repo_read('tools', 'ci', 'remote_check.py')
        self.assertIn("[node, os.path.join(HERE, 'remote-check', 'shop-browser-test.js'), str(shop.port), kind])", check)
        self.assertIn("log('SKIP  %s: shop page: no --extensions folder with the curl extension (not a pass)' % kind)", check)
        test = repo_read('tools', 'ci', 'remote-check', 'shop-browser-test.js')
        # every way back from the provider's page that a customer has, and the one the bank has
        for what in ("press('pay')", "press('back')", "press('later')", "{ form: { what: 'arrived' } }"):
            self.assertIn(what, test)
        self.assertIn("check('the page had no script error', errors.length === 0", test)
        self.assertIn("check('the page asked nothing of any site but its own and the provider\\'s', strangers.length === 0", test)
        # the ids the test presses and reads are the page's
        ids = set(re.findall(r'id="(\w+)"', self.page))
        for used in set(re.findall(r"'#(\w+)", test)):
            self.assertIn(used, ids, used)

    def test_the_check_runs_it_against_the_stand_in(self):
        check = repo_read('tools', 'ci', 'remote_check.py')
        self.assertIn('check_shop(engine, work, results, args.repo, args.extensions)', check)
        self.assertIn("results.skip('shop: no --extensions folder was named;", check)
        for row in ('the provider was asked for the server\\\'s sum, whatever prices the client sent',
                    'signed right, but paid for another sum than the order\\\'s: taken, noted, and the order is not paid',
                    'six more events for the paid checkout at the same moment are all taken, and nothing changes',
                    'with the page as shipped, an address that starts order after order is held off, and told when to come again'):
            self.assertIn(row, check)


class PageEnds(unittest.TestCase):
    """What a page sends besides what its code puts out: the bytes
    before its first <?lc and after its last ?>. The engine leaves out
    one LF after ?>, not a CR LF, so a page that ended in ?> and a line
    end, saved with Windows line ends (a Windows checkout of the kit, an
    editor there), sent a CR LF after every answer, every file a link
    gave out included; and a byte-order mark before <?lc goes out ahead
    of the headers the page sets, which are then lost."""

    def setUp(self):
        self.work = tempfile.mkdtemp(prefix='remote-page-ends-')
        self.addCleanup(shutil.rmtree, self.work, True)

    def test_the_engine_s_reading(self):
        # (as the server engine read each, run by hand on 2026-12-15)
        for data, wanted in ((b'<?lc\nx\n?>', (b'', b'')), (b'<?lc\nx\n?>\n', (b'', b'')),
                             (b'<?lc\r\nx\r\n?>\r\n', (b'', b'\r\n')), (b'<?lc\r\nx\r\n?>', (b'', b'')),
                             (b'<?lc\nx\n?>\n\r', (b'', b'')), (b'<?lc\nx\n?>\n\n', (b'', b'\n')),
                             (b'\xef\xbb\xbf<?lc\nx\n?>', (b'\xef\xbb\xbf', b'')), (b'<?lc\nx\n', (b'', b'')),
                             (b'<?rev x ?> after', (b'', b' after')), (b'<?livecode x ?>', (b'', b'')),
                             (b'no code', (b'no code', b''))):
            self.assertEqual(remote_kit.page_outside(data), wanted, data)

    def test_every_page_of_the_kit_starts_with_its_code_and_ends_at_its_last_question_mark(self):
        pages = glob.glob(os.path.join(REMOTE, 'sample', '*', 'site', '*.lc'))
        self.assertGreaterEqual(len(pages), 7)
        for path in pages:
            with open(path, 'rb') as f:
                data = f.read()
            # (nothing after ?>, not even an LF: a Windows checkout makes an LF a CR LF)
            self.assertTrue(data.startswith(b'<?lc') and data.endswith(b'?>'), path)
            self.assertEqual(remote_kit.page_outside(data), (b'', b''), path)

    def test_and_the_deploy_window_s_page(self):
        code = read('ide', 'remote-deploy.livecodescript')
        self.assertIn('put "remoteServe" & return & "?>" after tText\n   return tText\nend brdPage', code)

    def page(self, kit, data):
        with open(os.path.join(kit, 'site', 'remote.lc'), 'wb') as f:
            f.write(data)
        return remote_kit.check(kit)

    def test_the_check_warns_of_a_line_end_after_it_and_refuses_a_mark_before_it(self):
        kit = remote_kit.make(os.path.join(self.work, 'app'))
        with open(os.path.join(kit, 'site', 'remote.lc'), 'rb') as f:
            lf = f.read()
        self.assertEqual(remote_kit.check(kit), ([], []))
        crlf = lf.replace(b'\n', b'\r\n')
        # Windows line ends all through, ending at ?>: nothing is sent
        self.assertEqual(self.page(kit, crlf), ([], []))
        # nor with the one LF the engine leaves out
        self.assertEqual(self.page(kit, lf + b'\n'), ([], []))
        errors, warnings = self.page(kit, crlf + b'\r\n')
        self.assertEqual(errors, [])
        self.assertEqual(warnings, ['site/remote.lc sends a Windows line end (CR LF) after its last ?>, at the end of '
                                    'every answer and of every file a link gives out: end the page with ?> and nothing '
                                    'after it'])
        errors, warnings = self.page(kit, lf + b'\n\n<p>Hello</p>\n')
        self.assertEqual(len(warnings), 1, warnings)
        self.assertIn("14 bytes ('\\n<p>Hello</p>\\n')", warnings[0])
        errors, warnings = self.page(kit, b'\xef\xbb\xbf' + lf)
        self.assertEqual(errors, ['site/remote.lc sends a byte-order mark (saved as "UTF-8 with BOM") before its first '
                                  '<?lc, ahead of every answer: the headers the page sets (its status, its sign-in '
                                  'cookie) are lost. Start the page with <?lc'])
        self.assertEqual(warnings, [])
        # a page that serves no calls is the site's own business
        self.page(kit, lf)
        with open(os.path.join(kit, 'site', 'other.lc'), 'wb') as f:
            f.write(b'\xef\xbb\xbf<p>Hello</p>\r\n<?lc put the date ?>\r\n')
        self.assertEqual(remote_kit.check(kit), ([], []))

    def test_the_check_writes_its_pages_with_lf_and_reads_one_with_windows_line_ends(self):
        check = repo_read('tools', 'ci', 'remote_check.py')
        # (a text file opened to write without newline= gets CR LF on Windows)
        self.assertEqual(re.findall(r"open\([^\n]*'w', encoding='utf-8'\)", check), [])
        self.assertIn("'links: a page saved with Windows line ends, ending at ?>, gives the file byte for byte'", check)
        self.assertIn(".rstrip('\\n').replace('\\n', '\\r\\n')", check)


class SlowDisk(unittest.TestCase):
    """Requests that each find a claim a dead request left step back from
    each other for a time that grows, so that where a folder is made and
    listed slowly one of them goes on: with a wait of 30 to 70 ms each
    time, six at once met every time and none went on in 8 seconds
    (check_hooks_slow_disk with strace, all six)."""

    def test_the_wait_grows_and_never_passes_the_whole_wait(self):
        claim = re.search(r'(?ms)^private function brOnceClaim .*?^end brOnceClaim', read('server', 'beyond-remote-server.livecodescript')).group(0)
        self.assertIn('put 50 into tBackOff', claim)
        self.assertIn('wait min(random(tBackOff), max(1, tUntil - the milliseconds)) milliseconds', claim)
        self.assertIn('put min(tBackOff * 2, 1600) into tBackOff', claim)
        self.assertNotIn('wait (30 + random(40)) milliseconds', claim)

    def test_the_check_runs_it_on_a_slow_disk_in_the_linux_build(self):
        check = repo_read('tools', 'ci', 'remote_check.py')
        self.assertIn('        check_hooks(engine, work, results, args.repo)\n        check_hooks_slow_disk(engine, work, results, args.repo)\n', check)
        self.assertIn("strace_here(results, 'hooks, slow disk')", check)
        self.assertIn("results.skip('%s: no strace on this host' % what)", check)
        workflow = repo_read('.github', 'workflows', 'build-linux.yml')
        step = workflow[workflow.index('      - name: Beyond Remote check\n'):]
        self.assertIn('if ! command -v strace > /dev/null; then missing+=(strace); fi', step[:step.index('python3 tools/ci/remote_check.py')])



class HeldFile(unittest.TestCase):
    """A file that is there and cannot be opened is read again for up to
    a second (brReadFile): on two Windows runners one of six requests at
    once with a webhook's delivery read its kept answer at such a moment
    and was told 409 once_unfinished (runs 49601793278, 49628864526);
    check_held_file refuses a first opening with strace."""

    def test_the_kept_answers_and_the_records_are_read_so(self):
        lib = read('server', 'beyond-remote-server.livecodescript')
        reader = re.search(r'(?ms)^private function brReadFile pFile\n.*?^end brReadFile', lib).group(0)
        self.assertIn('put the result into tWhy', reader)
        self.assertIn('if tWhy is empty or there is no file pFile then exit repeat', reader)
        self.assertIn('repeat with tTry = 1 to 50', reader)
        self.assertIn('wait 20 milliseconds', reader)
        for name, line in (('brOnceReplay', 'put brReadFile(tFile) into tData'),
                           ('brStoreGet', 'return brStoreRead(brReadFile(tFile), rFound, tKey)'),
                           ('brStoreKeys', 'get brStoreRead(brReadFile(tFolder & "/" & tName), tFound, tKey)'),
                           ('remoteBackupData', 'put brReadFile(tFolder & "/" & tName) into tData'),
                           ('brLinkFile', 'put brStoreRead(brReadFile(tFile), tFound, tKey) into tRecord')):
            body = re.search(r'(?ms)^(?:private )?(?:function|command) %s\b.*?^end %s' % (name, name), lib).group(0)
            self.assertIn(line, body, name)
            self.assertNotIn('url ("binfile:" & tFile) into tData', body if name == 'brOnceReplay' else '', name)

    def test_the_check_holds_a_file_in_the_linux_build(self):
        check = repo_read('tools', 'ci', 'remote_check.py')
        self.assertIn('        check_hooks_slow_disk(engine, work, results, args.repo)\n        check_held_file(engine, work, results, args.repo)\n', check)
        leg = check[check.index('def check_held_file('):check.index('def hook_mac(')]
        self.assertIn('-e trace=openat -e inject=openat:error=EACCES:when=1', leg)
        self.assertIn("strace_here(results, 'a file held for a moment')", leg)



class AdminScreens(unittest.TestCase):
    """The admin screens (remoteAdmin): the library's own calls, which go
    to brAdminCall and never along the message path, refused to all but
    the role bar the home and sign-in screens; check_admin plays them."""

    def setUp(self):
        self.lib = read('server', 'beyond-remote-server.livecodescript')
        self.calls = re.search(r'(?m)^constant kAdminCalls = "([^"]*)"', self.lib).group(1).split(',')

    def body(self, name):
        return re.search(r'(?ms)^(?:private )?(?:function|command) %s\b.*?^end %s' % (name, name), self.lib).group(0)

    def test_every_call_has_a_screen_and_a_button_that_makes_it(self):
        cases = re.findall(r'case "(remoteAdmin\w+)"', self.body('brAdminCall'))
        self.assertEqual(sorted(cases), sorted(self.calls))
        admin = self.lib[self.lib.index('-- The admin screens:'):self.lib.index('-- Extensions: what the engine')]
        buttons = set(re.findall(r'remoteScreenButton tScreen, "\w+", "[^"]*", "(\w+)"', admin))
        self.assertEqual(buttons, set(self.calls))
        self.assertEqual(len(self.calls), len(set(c.lower() for c in self.calls)))

    def test_only_the_home_and_sign_in_screens_are_public(self):
        self.assertIn('constant kAdminPublic = "remoteAdminHome,remoteAdminSignIn"', self.lib)
        admin = self.body('remoteAdmin')
        self.assertIn('put pAccess into sExposed[tName]["access"]', admin)
        self.assertIn('if not matchText(pAccess, "^role:[A-Za-z0-9_-]+\\z") then', admin)
        self.assertIn('put "5/300" into sExposed["remoteAdminSignIn"]["limit"]', admin)
        # the home screen asks first; the sign-in screen gives one answer
        home = self.body('brAdminHome')
        self.assertLess(home.index('if not brAdminIsAdmin() then return brAdminSignInScreen(pMessage)'), home.index('remoteUserNames()'))
        sign_in = self.body('brAdminSignIn')
        self.assertEqual(sign_in.count('return brAdminSay('), 2)
        self.assertIn('not remoteUserCheck(tName, tPassword) or not remoteHasRole(sAdminRole, brUserName(tName))', sign_in)
        # an admin who has two-step sign-in on gives a code too, before
        # being signed in (and only once the password and role are right)
        self.assertLess(sign_in.index('not remoteHasRole(sAdminRole'), sign_in.index('if not brSecondStep(tName, pValues["code"]) then'))
        self.assertLess(sign_in.index('if not brSecondStep(tName, pValues["code"]) then'), sign_in.index('remoteSignIn brUserName(tName)'))

    def test_an_admins_own_two_step_is_changed_only_with_a_code(self):
        change = self.body('brAdminChangeTwoStep')
        for call in ('remoteAdminTwoStepCodes', 'remoteAdminTwoStepOff'):
            part = change[change.index('case "%s"' % call):]
            part = part[:part.index('\n      case ') if '\n      case ' in part else len(part)]
            self.assertLess(part.index('if not remoteUserTwoStepCheck(tMe, tCode) then return'), part.index('remoteUser'
                            + ('RecoveryCodes' if call.endswith('Codes') else 'TwoStepOff')), call)
        # another's is turned off from their screen, never one's own there
        user = self.body('brAdminChangeUser')
        part = user[user.index('case "remoteAdminUserTwoStepOff"'):]
        self.assertLess(part.index('if tSelf then return brAdminSay('), part.index('remoteUserTwoStepOff tName'))

    def test_the_calls_go_to_the_library_and_nowhere_else(self):
        # the flag is set by remoteAdmin alone, refused to remoteExpose,
        # and turns the call to brAdminCall before any dispatch
        self.assertEqual(self.lib.count('put true into sExposed[tName]["admin"]'), 1)
        self.assertIn('throw "remoteExpose:" && tName && "is a call of the admin screens (remoteAdmin)"', self.body('remoteExpose'))
        one = self.body('brOneCall')
        self.assertLess(one.index('if sExposed[tCall]["admin"] is true then\n      put "admin" into tKind'),
                        one.index('put brAdminCall(tCall, tP[1]) into tValue'))
        admin = one[one.index('if tKind is "admin" then'):one.index('catch tError')]
        self.assertNotIn('dispatch', admin.split('else')[0])
        # (and what an admin call answers is its own: it is not overwritten
        # by "it" and "the result" of a dispatch it never made)
        self.assertIn('put brAdminCall(tCall, tP[1]) into tValue\n         put "handled" into tHow\n      else\n', one)
        for name in re.findall(r'(?m)^(?:private )?(?:function|command) (br(?:Admin|Screen)\w+)', self.lib):
            self.assertRegex(self.lib, r'(?m)^private (?:function|command) %s\b' % name)

    def test_every_screen_goes_as_text(self):
        call = self.body('brAdminCall')
        self.assertLess(call.index('brScreenShape tScreen'), call.index('return tScreen'))
        shape = self.body('brScreenShape')
        self.assertIn('remoteResultShape tShape', shape)
        for key in ('"text,label,name,hint,error,call"', '"choices"', '"columns"', '"rows"', '"title"', '"message"', '"set"', '"errors"'):
            self.assertIn(key, shape)
        cell = self.body('brAdminCell')
        self.assertIn('replaceText(pText, "[\\x00-\\x1F\\x7F]", " ")', cell)

    def test_an_admin_cannot_lock_themselves_out(self):
        change = self.body('brAdminChangeUser')
        for words in ('You cannot take your own', 'You cannot disable yourself here.', 'You cannot remove yourself here.',
                      'Tick this to remove the user.'):
            self.assertIn(words, change)
        self.assertIn('Tick this to forget the task.', self.body('brAdminChangeTask'))

    def test_the_check_plays_them(self):
        check = repo_read('tools', 'ci', 'remote_check.py')
        self.assertIn("        check_queue(engine, work, results, args.repo)\n        check_admin(engine, work, results, args.repo, "
                      "shutil.which('node') if args.node != 'no' else None)\n", check)
        leg = check[check.index('def check_admin('):check.index('MAIL_PAGE = ')]
        for row in ('admin: every other admin call asks nobody to sign in first',
                    'admin: a user without the role is refused an admin call',
                    'admin: the web player shows every screen the admin calls answered',
                    'admin: the sixth try at the sign-in screen in five minutes from one address is refused'):
            self.assertIn(row, leg)

    def test_the_docs_say_so(self):
        readme = read('README.md')
        self.assertIn('## Running the deployment: the admin screens', readme)
        self.assertIn("'remoteAdminHome');", readme)
        guide = repo_read('ide', 'Documentation', 'guides', 'Private Back Ends.md')
        self.assertIn('## Running the deployment: the admin screens', guide)


class MembersSample(unittest.TestCase):
    """The showcase, a members' club (sample/members): what its source
    must keep. What it does is the check's (check_members)."""

    def setUp(self):
        self.app = read('sample', 'members', 'private', 'members-app.livecodescript')
        self.lc = read('sample', 'members', 'site', 'remote.lc')
        self.hook = read('sample', 'members', 'site', 'payment-hook.lc')
        self.page = read('sample', 'members', 'site', 'index.html')

    def exposed(self):
        found = {}
        for names, who in re.findall(r'^remoteExpose "([^"]+)"(?:, "([^"]+)")?$', self.lc, re.M):
            for name in names.split(','):
                self.assertNotIn(name, found, name)
                found[name] = who or 'anyone'
        return found

    def test_the_script_stays_on_the_server_and_holds_no_key(self):
        self.assertTrue(remote_kit.is_server_only(self.app))
        for text in (self.app, self.lc, self.hook, self.page):
            self.assertNotRegex(text, r'sk_(test|live)_[A-Za-z0-9]{8}')
            self.assertNotRegex(text, r'whsec_[A-Za-z0-9+/]{8}')
        for word in ('payments-key', 'payments-hook', 'members-app.livecodescript"', 'api.stripe.com', 'kFreeNotes', 'kProNotes'):
            self.assertNotIn(word, self.page, word)

    def test_every_call_is_declared_and_given_to_whom_it_is_for(self):
        exposed = self.exposed()
        self.assertEqual(set(re.findall(r'^remoteParams "(\w+)"', self.lc, re.M)), set(exposed))
        self.assertEqual(exposed['proStats'], 'role:pro')
        for name in ('members', 'sales', 'setDisabled'):
            self.assertEqual(exposed[name], 'role:admin', name)
        for name in ('club', 'signUp', 'signIn', 'forgot', 'resetPassword'):
            self.assertEqual(exposed[name], 'anyone', name)
        for name, who in exposed.items():
            self.assertIn(who, ('anyone', 'signedIn', 'role:pro', 'role:admin'), name)
        # every public handler is a call, the webhook's, or the page's own question
        public = set(re.findall(r'^(?:function|command|on) (\w+)', self.app, re.M))
        self.assertEqual(public, set(exposed) | {'paymentEvent', 'clubProviderHost'})
        self.assertNotIn('paymentEvent', self.lc)
        self.assertIn('remoteOnce "upgrade"', self.lc)
        self.assertIn('remoteSetOption "fetchHosts", value("clubProviderHost()", stack "MembersApp")', self.lc)
        self.assertIn('remoteServeHook "paymentEvent", "payments-hook", "stripe"', self.hook)
        self.assertNotIn('remoteExpose', self.hook)
        # the page calls nothing the server does not expose, bar the one it calls to show the refusal
        script = self.page[self.page.index('<script>'):]
        called = set(re.findall(r"\bcall\('(\w+)'", script)) | set(re.findall(r"callOnce\(proKey, '(\w+)'", script)) \
            | set(re.findall(r"\bcheat\('(\w+)'", script))
        self.assertEqual(called - set(exposed), {'mcSettings'})
        self.assertNotIn('mcSettings', exposed)

    def test_pro_comes_from_the_webhook_or_the_provider_never_from_a_call(self):
        # the role is given in one place, which only a payment the provider confirmed reaches
        # (the one other role given is the first member's "admin", in signUp,
        # where a new member's "joining" is also taken away: to no role)
        self.assertEqual(self.app.count('remoteUserSetRoles'), 3)
        self.assertEqual(self.app.count('remoteUserSetRoles pName, empty'), 1)
        self.assertEqual(self.app.count('remoteUserSetRoles pName, "admin"'), 1)
        fulfil = self.app[self.app.index('private command mcFulfil'):self.app.index('end mcFulfil')]
        self.assertIn('remoteUserSetRoles', fulfil)
        self.assertIn('remoteUserId(pOrder["user"]) is pOrder["userId"]', fulfil)
        # an upgrade is a member's own: found by the id of whoever asks
        status = self.app[self.app.index('function upgradeStatus'):self.app.index('end upgradeStatus')]
        self.assertIn('tOrder["userId"] is not remoteUserId(remoteUser())', status)

    def test_the_note_limit_is_counted_and_kept_under_one_lock(self):
        add = self.app[self.app.index('function addNote'):self.app.index('end addNote')]
        lock, count = add.index('remoteStoreLock tStore'), add.index('remoteStoreKeys(tStore)')
        self.assertLess(lock, count)
        self.assertLess(count, add.index('remoteStoreAdd(tStore, tNote)'))
        self.assertLess(add.index('remoteStoreAdd(tStore, tNote)'), add.rindex('remoteStoreUnlock tStore'))
        self.assertNotIn('remoteMine("notes"), tNote', add)

    def test_a_key_in_use_is_not_replaced_without_a_code(self):
        begin = self.app[self.app.index('function twoStepBegin'):self.app.index('end twoStepBegin')]
        self.assertLess(begin.index('if remoteUserHasTwoStep(remoteUser()) then'), begin.index('remoteUserTwoStepBegin('))
        self.assertIn('remoteFail "two_step_on"', begin)

    def test_the_kit_carries_it_and_the_check_runs_it(self):
        packed = dict((place, source) for source, place in remote_kit.PACK_EXTRAS)
        for name in ('README.md', 'private/members-app.livecodescript', 'site/remote.lc', 'site/payment-hook.lc',
                     'site/index.html', 'site/.htaccess', 'site/beyond-remote.js'):
            self.assertEqual(packed.get('members/' + name), 'tools/remote/sample/members/' + name)
        check = repo_read('tools', 'ci', 'remote_check.py')
        self.assertIn('        check_members(engine, work, results, args.repo, args.extensions)\n', check)


class StarterSamples(unittest.TestCase):
    """The starters (the quiz, high scores, the key proxy, the contact
    form): each a script that stays on the server, a page that exposes
    what it declares, and a web page that puts nothing it is sent into
    the page as markup. The legs check_quiz, check_scores,
    check_keyproxy and check_contact play them."""

    STARTERS = {'quiz': 'quiz-app', 'scores': 'scores-app', 'keyproxy': 'keyproxy-app', 'contact': 'contact-app'}
    # handlers a page reads before remoteServe, which no client may call
    PAGE_ONLY = {'keyproxy': {'keyProxyHost'}, 'contact': {'contactMailFrom'}}

    def parts(self, name):
        app = read('sample', name, 'private', self.STARTERS[name] + '.livecodescript')
        lc = read('sample', name, 'site', 'remote.lc')
        exposed = set()
        for names in re.findall(r'^remoteExpose "([^"]+)"', lc, re.M):
            exposed.update(names.split(','))
        return app, lc, exposed

    def test_each_script_stays_on_the_server_and_its_page_exposes_what_it_declares(self):
        for name in self.STARTERS:
            app, lc, exposed = self.parts(name)
            self.assertTrue(remote_kit.is_server_only(app), name)
            public = set(re.findall(r'^(?:function|command) (\w+)', app, re.M))
            only = self.PAGE_ONLY.get(name, set())
            self.assertEqual(public - only, exposed, name)
            for handler in only:
                self.assertIn('value("%s()", stack ' % handler, lc)
            self.assertTrue(lc.startswith('<?lc\n') and lc.rstrip().endswith('remoteServe\n?>'), name)

    def test_the_web_pages_put_nothing_they_are_sent_in_as_markup(self):
        for name in self.STARTERS:
            folder = os.path.join(REPO, 'tools', 'remote', 'sample', name, 'site')
            pages = [n for n in os.listdir(folder) if n.endswith('.html')]
            self.assertTrue(pages, name)
            for page in pages:
                with open(os.path.join(folder, page), encoding='utf-8') as f:
                    text = f.read()
                for word in ('innerHTML', 'outerHTML', 'insertAdjacentHTML', 'document.write', 'eval('):
                    self.assertNotIn(word, text, '%s/%s' % (name, page))
                self.assertNotRegex(text, r'(?:src|href)="(?:https?:)?//', '%s/%s' % (name, page))
                self.assertNotIn(self.STARTERS[name], text)

    def test_the_key_proxy_puts_the_key_in_one_place_and_the_rest_of_the_body_is_the_servers(self):
        app, lc, _ = self.parts('keyproxy')
        self.assertEqual(app.count('remoteSecret("ai-key")'), 1)
        ask = app[app.index('private function kpAsk'):app.index('end kpAsk')]
        self.assertIn('put remoteSecret("ai-key") into tOptions["headers"]["x-api-key"]', ask)
        # what a client sent is the question's text, and nothing else
        self.assertEqual(set(re.findall(r'\bp[A-Z]\w*', ask)), {'pSet', 'pQuestion'})
        self.assertEqual(ask.count('pQuestion'), 2)
        self.assertIn('remoteParams "askQuestion", "text 4000"', lc)
        self.assertIn('remoteLimit "askQuestion", 30, 3600, "user"', lc)
        self.assertIn('remoteSetOption "fetchHosts", value("keyProxyHost()", stack "KeyProxyApp")', lc)
        # the service's own words go to the log, never to the user
        failed = app[app.index('private command kpFailed'):app.index('end kpFailed')]
        self.assertIn('remoteLog', failed)
        for line in re.findall(r'remoteFail .*', failed):
            self.assertNotIn('pAnswer', line)
        for site in os.listdir(os.path.join(REPO, 'tools', 'remote', 'sample', 'keyproxy', 'site')):
            self.assertNotIn('ai-key', read('sample', 'keyproxy', 'site', site), site)

    def test_a_hand_in_and_a_score_are_decided_under_their_stores_lock(self):
        # (a race of a few milliseconds, which the legs' hand-ins at once
        # do not reliably show: removing the quiz's lock went unseen there)
        quiz, _, _ = self.parts('quiz')
        hand = quiz[quiz.index('function quizHandIn'):quiz.index('end quizHandIn')]
        locked = hand[hand.index('remoteStoreLock "marks"'):hand.index('remoteStoreUnlock "marks"\n\n')]
        self.assertIn('put remoteStoreGet("marks", tKey) into tMark', locked)
        self.assertIn('remoteStorePut "marks", tKey, tMark', locked)
        scores, _, _ = self.parts('scores')
        end = scores[scores.index('function endGame'):scores.index('end endGame')]
        locked = end[end.index('remoteStoreLock remoteMine("games")'):]
        locked = locked[:locked.index('remoteStoreUnlock remoteMine("games")\n   put (')]
        self.assertIn('put remoteStoreGet(remoteMine("games"), pGame) into tGame', locked)
        self.assertIn('remoteStorePut remoteMine("games"), pGame, tGame', locked)
        app, _, _ = self.parts('keyproxy')
        count = app[app.index('private command kpCount'):app.index('end kpCount')]
        self.assertLess(count.index('remoteStoreLock remoteMine("use")'), count.index('remoteStoreGet(remoteMine("use"), tToday)'))
        self.assertLess(count.index('remoteStorePut remoteMine("use"), tToday, tDay'), count.index('remoteStoreUnlock remoteMine("use")'))

    def test_the_contact_form_mails_its_owner_alone_and_its_cells_are_never_formulas(self):
        app, lc, _ = self.parts('contact')
        self.assertEqual(re.findall(r'remoteMail (\S+),', app), ['tSet["to"]'])
        csv = app[app.index('private function ctCsv'):app.index('end ctCsv')]
        self.assertIn('if char 1 of pText is among the items of "=,+,-,@"', csv)
        self.assertIn('put "\'" before pText', csv)
        self.assertIn('remoteLimit "contactSend", 5, 3600', lc)
        self.assertIn('constant kSoonest = 3', app)


class SamplePagesLook(unittest.TestCase):
    """Every sample's pages as a visitor meets them (2026-12-18): one
    look, on a phone and in the dark, every field named, and nothing a
    page's script asks for missing from the page. remote_check.py uses
    the pages on an engine and in a browser."""

    SAMPLES = ('contact', 'keyproxy', 'members', 'notes', 'quiz', 'quote', 'scores', 'screens', 'shop', 'starter', 'stock')
    # the pages drawn by the page's own markup, and those the web screen player draws
    OWN = ('keyproxy', 'members', 'notes', 'quote', 'scores', 'shop', 'starter', 'stock')

    def pages(self):
        for sample in self.SAMPLES:
            folder = os.path.join(REMOTE, 'sample', sample, 'site')
            for name in sorted(os.listdir(folder)):
                if name.endswith('.html'):
                    yield sample + '/' + name, read('sample', sample, 'site', name)


    def test_return_in_a_one_line_field_presses_the_button_beside_it(self):
        # (the Linux run of 2026-12-18: a field that Return did nothing
        # in, beside one that it worked in)
        import re as _re
        sample = os.path.join(REPO, 'tools', 'remote', 'sample')
        wired = {'starter': {'name', 'quantity', 'user'}, 'keyproxy': {'name'}, 'scores': {'name'},
                 'quote': {'quantity', 'name', 'tryName'}, 'stock': {'quantity', 'each'},
                 'notes': {'name', 'forgotName', 'resetCode', 'resetNew', 'old', 'new', 'email', 'emailWith', 'confirmCode'},
                 'members': {'fg-code', 'fg-pass', 'em-addr', 'em-pass', 'em-code', 'tfa-code', 'tfa-off-code'}}
        for name, fields in sorted(wired.items()):
            with open(os.path.join(sample, name, 'site', 'index.html'), encoding='utf-8') as f:
                text = f.read()
            block = text[text.index('// Return in a one-line field presses the button beside it'):]
            block = block[:block.index('});\n  });') ]
            pairs = _re.findall(r"\{ field: '([\w-]+)', button: '([\w-]+)' \}", block)
            self.assertEqual({a for a, b in pairs}, fields, name)
            for a, b in pairs:
                self.assertRegex(text, r'<input id="%s"' % a, name)
                self.assertRegex(text, r'<button[^>]* id="%s"|<button id="%s"' % (b, b), name)
            self.assertIn('button.disabled || button.hidden', block, name)
            # closing an account takes a click
            self.assertNotIn('close', ' '.join(a + ' ' + b for a, b in pairs).lower(), name)
    def test_every_sample_has_a_page(self):
        self.assertEqual(sorted(set(name.split('/')[0] for name, _ in self.pages())), sorted(self.SAMPLES))

    def test_every_page_fits_a_phone_and_follows_the_dark(self):
        for name, page in self.pages():
            self.assertIn('<meta name="viewport" content="width=device-width, initial-scale=1">', page, name)
            self.assertIn('<meta name="color-scheme" content="light dark">', page, name)
            self.assertIn('prefers-color-scheme: dark', page, name)
            self.assertIn('<html lang="en">', page, name)

    def test_every_page_shows_where_the_keyboard_is(self):
        for name, page in self.pages():
            self.assertIn(':focus-visible', page, name)

    def test_every_page_wears_the_theme_the_mark_and_the_icon(self):
        # one source (tools/remote/sample-theme.css, OXT-Beyond's small
        # icon), carried into each page by tools/remote/sample_theme.py:
        # a page that differs from what would be carried today fails
        self.assertEqual(len(sample_theme.pages()), 14)
        for path in sample_theme.pages():
            with open(path, encoding='utf-8', newline='') as f:
                page = f.read()
            self.assertEqual(sample_theme.dressed(page), page, path)
            self.assertEqual(page.count(sample_theme.theme()), 1, path)
            self.assertIn('<meta name="theme-color" content="#0a0f1a">', page, path)
            self.assertNotIn('\r', page, path)
        self.assertEqual(sample_theme.main(['--check']), 0)

    def test_a_page_changed_by_hand_is_caught(self):
        with open(sample_theme.pages()[0], encoding='utf-8') as f:
            page = f.read()
        self.assertNotEqual(sample_theme.dressed(page.replace('--ember: #ff7a00', '--ember: #2f6fed', 1)),
                            page.replace('--ember: #ff7a00', '--ember: #2f6fed', 1))
        for broken in (page.replace(sample_theme.END, ''), page.replace('<img class="mark"', '<img class="other"')):
            with self.assertRaises(ValueError):
                sample_theme.dressed(broken)

    def test_the_theme_is_oxt_beyonds_own(self):
        # its colours are those of OXT-Beyond's front page (tools/pages),
        # light and dark, and its fire that of the Stack Player
        front = repo_read('tools', 'pages', 'index.html')
        player = repo_read('tools', 'web-player', 'index.html')
        theme = sample_theme.theme()
        light, dark = theme.split('@media (prefers-color-scheme: dark)', 1)
        dark = dark[:dark.index('}\n  }')]
        front_light, front_dark = front.split('@media (prefers-color-scheme: dark)', 1)

        def value(text, name):
            return re.search(r'--%s:\s*([^;]+);' % name, text).group(1).strip().lower()
        for ours, theirs in (('night', 'night'), ('night-2', 'night-2'), ('star', 'star'), ('ember', 'ember'), ('amber', 'amber'),
                             ('page', 'bg'), ('card', 'panel'), ('ink', 'text'), ('muted', 'muted'), ('line', 'line'), ('code', 'chip')):
            self.assertEqual(value(light, ours), value(front_light, theirs), ours)
        for ours, theirs in (('page', 'bg'), ('card', 'panel'), ('ink', 'text'), ('muted', 'muted'), ('line', 'line'), ('code', 'chip')):
            self.assertEqual(value(dark, ours), value(front_dark, theirs), ours)
        self.assertEqual(value(light, 'fire').replace(' ', ''), value(player, 'fire').replace(' ', ''))
        self.assertEqual(value(light, 'rim').replace(' ', ''), value(player, 'rim').replace(' ', ''))
        self.assertEqual(value(light, 'on-fire'), value(player, 'ink'))
        self.assertEqual(value(light, 'mono').replace(' ', ''), value(player, 'mono').replace(' ', ''))
        # the mark is the small icon, byte for byte, and the favicon the 32 px one
        with open(os.path.join(REPO, 'tools', 'pages', 'brand', 'icon.svg'), 'rb') as f:
            self.assertIn(base64.b64encode(f.read()).decode('ascii'), sample_theme.mark())
        with open(os.path.join(REPO, 'Installer', 'oxt-beyond', 'branding', 'png', 'oxt-beyond-32.png'), 'rb') as f:
            self.assertIn(base64.b64encode(f.read()).decode('ascii'), sample_theme.icon())
        # and nothing of the look before it is left in a page, the player's look or the stand-in
        for name, page in list(self.pages()) + [('beyond-screens.css', read('client', 'beyond-screens.css')),
                                                 ('the stand-in', remote_kit._PROVIDER_PAGE)]:
            for old in ('#2f6fed', '#1b2540', '#f5f7fb', '#d9deea', '#6c9bff', '#10151f'):
                self.assertNotIn(old, page.lower(), name)

    @staticmethod
    def contrast(one, two):
        def light(colour):
            parts = [int(colour[i:i + 2], 16) / 255 for i in (1, 3, 5)]
            parts = [c / 12.92 if c <= 0.03928 else ((c + 0.055) / 1.055) ** 2.4 for c in parts]
            return 0.2126 * parts[0] + 0.7152 * parts[1] + 0.0722 * parts[2]
        high, low = sorted((light(one), light(two)), reverse=True)
        return (high + 0.05) / (low + 0.05)

    def tokens(self, text):
        return dict((name, value.strip()) for name, value in re.findall(r'--([a-z0-9-]+):\s*(#[0-9a-fA-F]{6})\s*;', text))

    def test_the_themes_words_can_be_read(self):
        # WCAG AA: 4.5 to 1 for words, 3 to 1 for the edge of a field and
        # the ring of the keyboard's focus, in light and in dark
        self.assertAlmostEqual(self.contrast('#000000', '#ffffff'), 21, places=3)
        theme = sample_theme.theme()
        light_text, dark_text = theme.split('@media (prefers-color-scheme: dark)', 1)
        light = self.tokens(light_text)
        dark = dict(light, **self.tokens(dark_text[:dark_text.index('}\n  }')]))
        for where, t in (('light', light), ('dark', dark)):
            for words in ('ink', 'muted', 'accent', 'accent-down', 'good', 'bad', 'gold'):
                for under in ('page', 'card', 'code'):
                    self.assertGreaterEqual(self.contrast(t[words], t[under]), 4.5, '%s: %s on %s' % (where, words, under))
            for words, under in (('good', 'good-soft'), ('bad', 'bad-soft'), ('gold', 'gold-soft'), ('accent', 'accent-soft'), ('ink', 'accent-soft')):
                self.assertGreaterEqual(self.contrast(t[words], t[under]), 4.5, '%s: %s on %s' % (where, words, under))
            for under in ('page', 'card'):
                self.assertGreaterEqual(self.contrast(t['edge'], t[under]), 3, '%s: a field\'s edge on %s' % (where, under))
                self.assertGreaterEqual(self.contrast(t['accent'], t[under]), 3, '%s: the focus ring on %s' % (where, under))
            # the fire holds dark words from its top to its bottom, and the night light ones
            for fire in ('#ffc04d', '#ff6a00', '#fff4b0', '#ffc24d', t['amber'], t['ember']):
                self.assertGreaterEqual(self.contrast(t['on-fire'], fire), 4.5, fire)
            for words in (t['star'], t['amber'], '#ffffff', '#5fe0cf'):
                for night in (t['night'], t['night-2']):
                    self.assertGreaterEqual(self.contrast(words, night), 4.5, words)
        self.assertIn('--fire: linear-gradient(180deg, #ffc04d, #ff6a00);', theme)
        self.assertIn('button.gold { border-color: transparent; background: linear-gradient(180deg, #fff4b0, #ffc24d);', theme)
        # the orange of the logo is never the colour of words on paper: it fails there
        self.assertLess(self.contrast(light['ember'], light['card']), 4.5)
        for line in theme.splitlines():
            if re.search(r'(?<![-\w])color: var\(--(ember|amber)\)', line):
                self.assertRegex(line, r'^\s*(header\.top|\.brand small) ', line)

    def test_the_web_players_words_can_be_read_and_its_names_are_kept(self):
        css = read('client', 'beyond-screens.css')
        light_text, rest = css.split('@media (prefers-color-scheme: dark)', 1)
        light = self.tokens(light_text)
        dark = dict(light, **self.tokens(rest[:rest.index('}\n}')]))
        theme = sample_theme.theme()
        ours_light, ours_dark = theme.split('@media (prefers-color-scheme: dark)', 1)
        for where, t, ours in (('light', light, self.tokens(ours_light)), ('dark', dark, dict(self.tokens(ours_light), **self.tokens(ours_dark)))):
            for words in ('bs-ink', 'bs-muted', 'bs-bad'):
                for under in ('bs-paper', 'bs-card', 'bs-soft'):
                    self.assertGreaterEqual(self.contrast(t[words], t[under]), 4.5, '%s: %s on %s' % (where, words, under))
            self.assertGreaterEqual(self.contrast(t['bs-ink'], t['bs-chosen']), 4.5, where)
            self.assertGreaterEqual(self.contrast(t['bs-on-accent'], t['bs-accent']), 4.5, where)
            self.assertGreaterEqual(self.contrast(t['bs-on-accent'], '#fff3a8'), 4.5, where)
            self.assertGreaterEqual(self.contrast(t['bs-focus'], t['bs-paper']), 3, where)
            self.assertGreaterEqual(self.contrast(t['bs-edge'], t['bs-paper']), 3, where)
            # the player's colours are the theme's
            for theirs, mine in (('bs-ink', 'ink'), ('bs-muted', 'muted'), ('bs-bad', 'bad'), ('bs-paper', 'card'), ('bs-card', 'card'),
                                 ('bs-line', 'line'), ('bs-edge', 'edge'), ('bs-accent', 'ember'), ('bs-on-accent', 'on-fire'),
                                 ('bs-chosen', 'accent-soft'), ('bs-soft', 'code')):
                self.assertEqual(t[theirs], ours[mine], '%s: %s' % (where, theirs))
        # a page that set the colours of the look before this one, or
        # styled the player's classes, still finds every name
        for name in ('--bs-paper', '--bs-ink', '--bs-muted', '--bs-bad', '--bs-card', '--bs-line', '--bs-accent', '--bs-on-accent', '--bs-chosen'):
            self.assertIn('var(%s)' % name, css, name)
        for name in ('.bs-player', '.bs-title', '.bs-screen', '.bs-control', '.bs-kind-heading', '.bs-kind-label', '.bs-heading', '.bs-text',
                     '.bs-label', '.bs-input', '.bs-list', '.bs-check', '.bs-check-text', '.bs-radios', '.bs-table-box', '.bs-table',
                     '.bs-chosen', '.bs-pick', '.bs-image', '.bs-hint', '.bs-error', '.bs-buttons', '.bs-button', '.bs-primary',
                     '.bs-status', '.bs-bad', '.bs-wait', '.bs-checkbox', '.bs-radio'):
            self.assertRegex(css, re.escape(name) + r'\b', name)
        # the fire of the main button is made from the one colour a page may set, with a plain colour first for a browser that cannot mix
        self.assertIn('  background: var(--bs-accent);\n  background: linear-gradient(180deg, color-mix(in srgb, var(--bs-accent) 60%, #fff3a8), var(--bs-accent));', css)

    def test_nothing_moves_for_a_reader_who_asked_for_less_motion(self):
        for name, css in (('the theme', sample_theme.theme()), ('the player', read('client', 'beyond-screens.css'))):
            still = re.sub(r'@media \(prefers-reduced-motion: no-preference\) \{.*?\n\s*\}\n', '', css, flags=re.S)
            self.assertNotEqual(still, css, name)
            self.assertNotIn('transition', still, name)
            self.assertNotIn('animation', still, name)
            self.assertNotIn('transform: translate', still, name)

    def test_the_look_asks_nothing_of_another_site(self):
        for name, css in (('the theme', sample_theme.theme()), ('the player', read('client', 'beyond-screens.css')),
                          ('the stand-in', remote_kit._PROVIDER_PAGE)):
            for word in ('url(', '@import', '@font-face', 'http:', 'https:', '//'):
                self.assertNotIn(word, re.sub(r'/\*.*?\*/', '', css, flags=re.S), '%s: %s' % (name, word))
        for name, page in self.pages():
            asked = re.findall(r'<(?:script|link|img|iframe|source)\b[^>]*?\b(?:src|href)="([^"]+)"', page)
            self.assertEqual([a for a in asked if not a.startswith('data:image/')
                              and a not in ('beyond-remote.js', 'beyond-screens.js', 'beyond-screens.css')], [], name)

    def test_every_page_has_the_top_and_the_foot_of_the_family(self):
        for name, page in self.pages():
            body = page[page.index('<body>'):]
            self.assertEqual(body.count('<header class="top">'), 1, name)
            self.assertEqual(body.count('<main>'), 1, name)
            self.assertEqual(body.count('<footer>'), 1, name)
            self.assertLess(body.index('</header>'), body.index('<main>'), name)
            self.assertLess(body.index('</main>'), body.index('<footer>'), name)
            small = 'Made with Beyond Remote' if name.startswith('starter/') else r'A Beyond Remote (sample|showcase)'
            self.assertTrue(re.search(r'<img class="mark" alt="" width="40" height="40" src="data:image/svg\+xml;base64,[A-Za-z0-9+/=]+">\s*'
                                      r'<div class="brand"[^>]*>[^<]+<small>%s</small></div>' % small, body), name)
            self.assertRegex(body, r'<footer>\s+Made with Beyond Remote, part of OXT-Beyond\.|<footer>\s+The club\'s rules', name)
            self.assertRegex(page, r'<title>[^<]{3,60}</title>', name)
            # a page's own rules name the theme's colours, never a colour of their own for words
            own = page[page.index(sample_theme.END):page.index('</style>')]
            self.assertNotRegex(own, r'(?<![-\w])color: #', name)
            self.assertNotIn('system-ui', own, name)
        for sample in self.OWN + ('quiz', 'screens'):
            page = read('sample', sample, 'site', 'index.html')
            self.assertIn('<section class="card"', page, sample)
            if sample not in ('quiz', 'screens'):
                self.assertIn('class="primary"', page, sample)

    def test_the_web_players_table_wraps_its_long_last_column(self):
        # Seen in a browser: "woven polyester, 50 mm across" was cut off
        # at the card's edge and had to be scrolled to.
        with open(os.path.join(REMOTE, 'client', 'beyond-screens.css'), encoding='utf-8') as f:
            css = f.read()
        self.assertIn('.bs-table td:last-child { white-space: normal; }', css)
        self.assertIn('.bs-table-box { overflow: auto;', css)

    def test_the_web_players_pages_keep_what_they_play(self):
        # the four pages the web screen player draws: its place and the
        # call that starts it are what they were before the pages were dressed
        for sample, name, place, first in (('contact', 'index.html', 'form', 'contactForm'), ('contact', 'owner.html', 'owner', 'contactOwner'),
                                           ('quiz', 'play.html', 'app', 'quizHome')):
            page = read('sample', sample, 'site', name)
            self.assertIn('<div id="%s"></div>' % place, page)
            self.assertIn("BeyondScreens.play(document.getElementById('%s'), BeyondRemote.connect('remote.lc'), '%s', { title: 'heading' });"
                          % (place, first), page)
            self.assertIn('<link rel="stylesheet" href="beyond-screens.css">', page)
            self.assertLess(page.index('href="beyond-screens.css"'), page.index('<style>'))
        play = read('sample', 'screens', 'site', 'play.html')
        self.assertIn('<nav class="starts" aria-label="Where to start">', play)
        self.assertIn("player = BeyondScreens.play(document.getElementById('app'), remote, start, { title: 'heading' });", play)
        for name in ('index.html', 'owner.html'):
            page = read('sample', 'contact', 'site', name)
            self.assertIn('<a href="%s" aria-current="page">' % name, page)
            self.assertEqual(page.count('aria-current="page"'), 1)

    def test_the_stand_in_for_a_payment_provider_wears_the_colours(self):
        page = remote_kit._PROVIDER_PAGE % '<p>x</p>'
        theme = sample_theme.theme()
        for colour in ('#fbf7f1', '#18212e', '#556275', '#e7dfd3', '#0d1420', '#141d2c', '#e8edf4', '#9aa8ba', '#223047', '#ff7a00', '#1a1206'):
            self.assertIn(colour, page, colour)
            self.assertIn(colour, theme, colour)
        self.assertIn('width:100%;', page)
        self.assertIn('<meta name="viewport" content="width=device-width, initial-scale=1">', page)
        self.assertIn('prefers-color-scheme: dark', page)
        self.assertIn(':focus-visible', page)
        self.assertIn('<section>\n<p>x</p>\n</section>', page)
        self.assertIn('It takes no card and moves no money.', page)

    def test_the_quote_desks_swatch_keeps_its_three_finishes(self):
        # the page's script asks for var(--plain), var(--silver) or
        # var(--gold): the swatch holds its own three, so the theme's
        # gold (a colour for words) is not what it shows
        page = read('sample', 'quote', 'site', 'index.html')
        self.assertIn('.swatch { --plain: #c9ced9; --silver: #9fb0c6; --gold: #d9a520;', page)
        self.assertIn("el('swatch').style.background = 'var(--' + finish + ')';", page)

    def test_every_field_has_a_name_a_reader_is_told(self):
        for sample in self.OWN:
            page = read('sample', sample, 'site', 'index.html')
            markup = page[:page.index('<script src="beyond-remote.js">')]
            labelled = set(re.findall(r'<label for="([^"]+)"', markup))
            # a field inside its label, or with aria-label, or with a label for it
            inside = set()
            for label in re.findall(r'<label\b[^>]*>(.*?)</label>', markup, re.S):
                inside.update(re.findall(r'<(?:input|select|textarea)\b[^>]*\bid="([^"]+)"', label))
            for tag in re.findall(r'<(?:input|select|textarea)\b[^>]*>', markup):
                if 'type="file"' in tag or 'aria-label=' in tag or 'aria-labelledby=' in tag:
                    continue
                found = re.search(r'\bid="([^"]+)"', tag)
                self.assertTrue(found, '%s: %s' % (sample, tag))
                self.assertTrue(found.group(1) in inside or found.group(1) in labelled, '%s: no label for %s' % (sample, tag))

    def test_no_field_is_named_by_a_placeholder_alone(self):
        for sample in ('scores', 'keyproxy', 'starter', 'shop'):
            self.assertNotIn('placeholder=', read('sample', sample, 'site', 'index.html'), sample)

    def test_what_a_pages_script_asks_for_by_id_is_in_the_page(self):
        for sample in ('keyproxy', 'scores', 'shop', 'starter'):
            page = read('sample', sample, 'site', 'index.html')
            ids = set(re.findall(r'\bid="([^"]+)"', page))
            asked = set(re.findall(r"\bel\('([^']+)'\)", page))
            self.assertTrue(asked, sample)
            self.assertEqual(sorted(asked - ids), [], sample)

    def test_the_restyled_pages_call_what_they_called(self):
        # the names of the server's handlers each page calls, as before the pages were restyled
        calls = {
            'keyproxy': ['askQuestion', 'myShare', 'signOut', 'whoAmI'],
            'scores': ['endGame', 'loadGame', 'saveGame', 'signOut', 'startGame', 'topScores', 'whoAmI'],
            'shop': ['catalogue', 'orderStatus', 'startOrder'],
            'starter': ['countUp', 'hello', 'priceFor', 'signOut', 'whoAmI'],
        }
        for sample, names in calls.items():
            page = read('sample', sample, 'site', 'index.html')
            found = set(re.findall(r"remote\.call(?:Once)?\((?:key, )?'([A-Za-z]+)'", page))
            self.assertEqual(sorted(found), names, sample)
            # sign-in and sign-up go by a name held in a variable
            if sample != 'shop':
                self.assertIn("'signIn'", page, sample)
                self.assertIn("'signUp'", page, sample)

    def test_a_sign_in_says_it_has_begun_and_return_sends_it(self):
        for sample in ('keyproxy', 'scores'):
            page = read('sample', sample, 'site', 'index.html')
            self.assertIn("say('One moment...');", page, sample)
            self.assertIn("el('password').addEventListener('keydown', function (e) { if (e.key === 'Enter') account('signIn'); });", page, sample)
        self.assertIn("say('door-said', 'Joining…');", read('sample', 'members', 'site', 'index.html'))

    def test_every_page_that_loads_the_web_client_has_its_place_beside_it(self):
        # "deploy" puts the kit's client where the place holder is: a page
        # without one would be deployed asking for a file that is not there
        for name, page in self.pages():
            if '<script src="beyond-remote.js">' not in page:
                continue
            sample = name.split('/')[0]
            self.assertTrue(os.path.isfile(os.path.join(REMOTE, 'sample', sample, 'site', 'beyond-remote.js')), name)

    def test_the_quote_sample_deploys_with_its_client(self):
        with tempfile.TemporaryDirectory() as work:
            out = os.path.join(work, 'd')
            errors, _ = remote_kit.deploy(os.path.join(REMOTE, 'sample', 'quote'), out, REPO)
            self.assertEqual(errors, [])
            with open(os.path.join(out, 'site', 'beyond-remote.js'), encoding='utf-8') as f:
                self.assertEqual(f.read(), read('client', 'beyond-remote.js'))

    def test_the_stock_list_is_rows_of_two_lines_on_a_phone(self):
        page = read('sample', 'stock', 'site', 'index.html')
        self.assertIn('@media (max-width: 34rem) {', page)
        self.assertIn('#items td.name { flex: 1 0 100%; font-weight: 600; }', page)

    def test_an_order_nobody_has_shows_no_empty_badge(self):
        page = read('sample', 'shop', 'site', 'index.html')
        self.assertIn("el('status').parentNode.hidden = el('status').textContent === '';", page)
        self.assertIn('<table id="sum">', page)

    def test_the_web_player_says_a_title_once(self):
        player = read('client', 'beyond-screens.js')
        self.assertIn("control.twin = i === 0 && titleTo === 'heading' && screen.title !== '';", player)
        self.assertIn('if (control.twin) control.box.hidden = c.text === screen.title;', player)
        css = read('client', 'beyond-screens.css')
        self.assertIn('.bs-list option { padding: .15rem .3rem; white-space: normal; overflow-wrap: anywhere; }', css)
        self.assertIn('@media (max-width: 30rem) {', css)

    def test_the_pages_with_a_password_sign_in_on_return(self):
        # Found on the Linux machine, 2026-12-18: in the starter's page
        # Return in the password box did nothing. A page with a box of
        # type password answers Return in it: by a form, or by a key.
        for name, page in self.pages():
            if 'type="password"' not in page or name.split('/')[0] not in self.OWN:
                continue
            by_key = re.search(r"el\('password'\)\.(onkeydown = function \(event\)|addEventListener\('keydown', function \(e\)) "
                               r"\{ if \((event|e)\.key === 'Enter'\)", page)
            by_form = 'onsubmit = function' in page and '<form' in page
            self.assertTrue(by_key or by_form, name)
        self.assertIn("el('password').onkeydown = function (event) { if (event.key === 'Enter') el('signIn').click(); };",
                      read('sample', 'starter', 'site', 'index.html'))

    def test_a_long_browser_name_breaks_rather_than_widen_the_members_page(self):
        page = read('sample', 'members', 'site', 'index.html')
        self.assertIn("make('td', (s.agent || '').slice(0, 60), 'agent')", page)
        self.assertIn('td.agent { overflow-wrap: anywhere; }', page)

    def test_three_badges_take_a_row_of_their_own_on_a_phone(self):
        theme = read('sample-theme.css')
        self.assertIn('.who:has(.pill + .pill) { flex: 1 0 100%; }', theme)
        self.assertLess(theme.index('@media (max-width: 30rem) {'), theme.index('.who:has(.pill + .pill)'))
        self.assertIn('[tabindex="-1"]:focus-visible { outline: none; }', theme)
        for name, page in self.pages():
            if name.split('/')[0] in self.OWN:
                self.assertIn('.who:has(.pill + .pill) { flex: 1 0 100%; }', page, name)

    def test_the_web_players_wide_table_is_cards_on_a_phone(self):
        # The owner's messages, five columns, could not be read on a
        # phone. A table of four columns or more says so by a class of
        # its own, so a table of fewer is drawn as it was.
        player = read('client', 'beyond-screens.js')
        self.assertIn("make('table', c.columns.length >= 4 ? 'bs-table bs-table-wide' : 'bs-table')", player)
        self.assertIn("cell.setAttribute('data-label', c.columns[q]);", player)
        css = read('client', 'beyond-screens.css')
        # (the place the table is in is measured, not the window: the
        # player's own card is narrow on a desk too)
        self.assertIn(".bs-table-box-wide { container-type: inline-size; }", css)
        self.assertIn("make('div', c.columns.length >= 4 ? 'bs-table-box bs-table-box-wide' : 'bs-table-box')", player)
        phone = css[css.index('@container (max-width: 34rem) {'):]
        for words in ('.bs-table-wide tbody tr { display: block; position: relative;', '.bs-table-wide td[data-label]::before {',
                      'content: attr(data-label);', '.bs-table-wide td.bs-pick { position: absolute;'):
            self.assertIn(words, phone)
        self.assertNotIn('.bs-table td { display: block', css)       # (a table of fewer columns stays a table)
        self.assertIn('.bs-table-wide td:last-child { min-width: 13rem; }', css)
        self.assertIn('.bs-player .bs-title:focus, .bs-player .bs-title:focus-visible { outline: none; }', css)

    def test_no_page_shows_a_visitor_which_parameter_was_missing(self):
        # "Parameter 1 is missing." is the library's word to a
        # programmer. A page that takes a name and a password looks
        # before it calls, and says what to type.
        for sample in ('keyproxy', 'members', 'notes', 'scores', 'starter'):
            page = read('sample', sample, 'site', 'index.html')
            self.assertIn("'Choose a name and a password.'", page, sample)
            self.assertIn("'Type your name and your password.'", page, sample)
        self.assertIn("'Type your name and your password.'", read('sample', 'quote', 'site', 'index.html'))
        self.assertIn("say('Type a question first.', 'bad');", read('sample', 'keyproxy', 'site', 'index.html'))
        self.assertIn("'Say how many there are, and what each costs.'", read('sample', 'stock', 'site', 'index.html'))
        # the library's own words are kept: other clients read them
        server = read('server', 'beyond-remote-server.livecodescript')
        self.assertIn('is missing.', server)

    def test_a_wait_of_an_hour_is_not_said_in_seconds(self):
        # "try again in 3413 seconds." is what the server says, and
        # still does; the pages say it as a person would. The function
        # is run here on what the server sends.
        node = shutil.which('node')
        samples = ('keyproxy', 'members', 'notes', 'quote', 'scores', 'shop', 'starter', 'stock')
        helper = None
        for sample in samples:
            page = read('sample', sample, 'site', 'index.html')
            found = re.search(r'  function plain\(text\) \{\n.*?\n  \}\n', page, re.S)
            self.assertTrue(found, sample)
            helper = helper or found.group(0)
            self.assertEqual(found.group(0), helper, sample)
            self.assertRegex(page, r'textContent = plain\(text( \|\| \'\')?\);', sample)
        if not node:
            self.skipTest('no node to run the function with')
        ask = helper + 'console.log(JSON.stringify([5, 89, 90, 3413, 3600, 7300].map(function (n) {' \
            ' return plain("Too many tries; try again in " + n + " seconds."); }).concat([plain("Sign in first."), plain(42)])));'
        said = json.loads(subprocess.run([node, '-e', ask], stdout=subprocess.PIPE, check=True).stdout.decode())
        self.assertEqual(said, ['Too many tries; try again in 5 seconds.', 'Too many tries; try again in 89 seconds.',
                                'Too many tries; try again in 2 minutes.', 'Too many tries; try again in about an hour.',
                                'Too many tries; try again in about an hour.', 'Too many tries; try again in about 2 hours.',
                                'Sign in first.', '42'])

    def test_money_and_mail_are_said_as_people_say_them(self):
        self.assertIn("'That costs ' + Number(answer).toFixed(2) + '.'", read('sample', 'starter', 'site', 'index.html'))
        app = read('sample', 'contact', 'private', 'contact-app.livecodescript')
        self.assertIn('Your message has arrived, and we answer you at', app)
        self.assertNotIn('Your message is here', app)

    def test_the_key_proxy_says_what_is_left_of_what(self):
        page = read('sample', 'keyproxy', 'site', 'index.html')
        # the day's share is kept from myShare: an answer says only what is left
        self.assertIn("if (size) daily = size;", page)
        self.assertIn("(daily ? count(left) + ' of ' + count(daily) : count(left)) + ' tokens left today'", page)
        # an answer that failed leaves no earlier answer under it
        failed = page[page.index("el('answered').hidden = true;\n      el('answer').textContent = '';"):]
        self.assertLess(failed.index('failed(error);'), failed.index("remote.call('myShare')"))

    def test_the_shop_says_not_paid_and_shows_no_total_it_would_refuse(self):
        page = read('sample', 'shop', 'site', 'index.html')
        self.assertIn("var left = cameBack && order.status === 'waiting';", page)
        self.assertIn("el('status').textContent = left ? 'Not paid' : WORDS[order.status] || order.status;", page)
        self.assertIn("el('total').textContent = refused ? '' : money(sum);", page)
        self.assertIn("el('pay').disabled = refused || sum <= 0;", page)
        self.assertIn("show('said', showTotal() ? 'Of one thing an order takes from 1 to ' + most + '.' : '', false);", page)
        for words in ('input.min = 0;', 'input.max = answer.most;', 'input.step = 1;'):
            self.assertIn(words, page)

    def test_the_quote_desk_asks_once_for_a_change(self):
        page = read('sample', 'quote', 'site', 'index.html')
        ask = page[page.index('  function ask(which) {'):]
        self.assertLess(ask.index('clearTimeout(later);'), ask.index('var mine = ++asked;'))

    def test_a_key_is_made_in_node_18_and_a_bundler_is_shown_no_crypto(self):
        js = read('client', 'beyond-remote.js')
        self.assertNotIn("require('crypto')", js)
        self.assertIn("var NODE_ASKS = ['re', 'quire'].join('');", js)
        self.assertLess(js.index('var source = root.crypto'), js.index('if (!source && typeof module ==='))
        with open(os.path.join(REPO, 'tools', 'ci', 'remote-check', 'client-test.js'), encoding='utf-8') as f:
            self.assertIn('newKey makes one where nothing is named crypto, as in Node 18', f.read())

    def test_what_only_chromium_can_do_is_said_and_not_failed_elsewhere(self):
        with open(os.path.join(REPO, 'tools', 'ci', 'remote-check', 'browser-test.js'), encoding='utf-8') as f:
            test = f.read()
        self.assertLess(test.index("if (kind !== 'chromium') {\n        console.log('NOTE ' + kind + ': an upload slowed down"),
                        test.index('ups.newCDPSession(slow)'))
        self.assertIn("if (kind === 'webkit' && !saved) {", test)
        # in chromium every row stays a row
        self.assertIn("saved && download.suggestedFilename() === wanted,", test)

    def test_a_starter_made_by_name_keeps_its_page(self):
        with tempfile.TemporaryDirectory() as work:
            out = os.path.join(work, 'app')
            remote_kit.new(out, 'Stock Desk')
            with open(os.path.join(out, 'site', 'index.html'), encoding='utf-8') as f:
                page = f.read()
            self.assertIn('<title>Stock Desk</title>', page)
            self.assertIn('<h1>Stock Desk</h1>', page)
            self.assertNotIn('My application', page)
            self.assertNotIn('Beyond Remote sample', page)


if __name__ == '__main__':
    unittest.main()
