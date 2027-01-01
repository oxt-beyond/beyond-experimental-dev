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

"""tools/ci/tls_errors_check.py: what passes and what fails, from the lines
that the engine logs; that its servers do what they are named after, with
Python's own client; and that the script, the table of what is expected and the
workflows agree.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import shutil
import socket
import ssl
import subprocess
import sys
import tempfile
import time
import unittest

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, CI)

import tls_errors_check  # noqa: E402

REPO = os.path.dirname(os.path.dirname(CI))

# What the standalone engine of 0.2.9 (linux-x86_64) logged, which kept one
# processor busy while it waited for the server that says nothing. (The line of
# the last list stands for what it did there. It had no QUIT then)
OLD_ENGINE = '''\
ANOTHER-IS-REFUSED/OTHER GOT ERROR -Error with certificate at depth: 0;   issuer   = /CN=localhost;   subject  = /CN=localhost;   err 18:self-signed certificate; ENDED error
ANOTHER-IS-REFUSED/FIRST GOT ONE. ERROR error:0A000086:SSL routines::certificate verify failed ENDED error
ANOTHER-HANGS-UP/OTHER GOT ONE. ERROR error:0A000126:SSL routines::unexpected eof while reading ENDED error
ANOTHER-HANGS-UP/FIRST GOT ONE. ERROR error:0A000197:SSL routines::shutdown while in init ENDED error
ANOTHER-SPEAKS-NO-TLS/OTHER GOT ERROR error:0A00010B:SSL routines::wrong version number ENDED error
ANOTHER-SPEAKS-NO-TLS/FIRST GOT ONE.TWO. ERROR ENDED
A-KEY-IS-REFUSED/FIRST GOT ONE.TWO. ERROR ENDED
A-KEY-AFTER-ONE-THAT-HANGS-UP/KEY GOT ERROR error: invalid key (SSL error: shutdown while in init) ENDED
A-KEY-AFTER-ONE-THAT-HANGS-UP/OTHER GOT ONE. ERROR error:0A000126:SSL routines::unexpected eof while reading ENDED error
TAKEN-WITHOUT-VERIFICATION/OTHER GOT ONE. ERROR -Error with certificate at depth: 0;   issuer   = /CN=localhost;   subject  = /CN=localhost;   err 18:self-signed certificate; ENDED error
SAYS-NOTHING/OTHER GOT ERROR ENDED timeout
COMMANDS-THAT-WAIT/FIRST GOT ONE.TWO. ERROR ENDED
A-READ-AT-ONCE/FIRST GOT ONE. ERROR ENDED
CERTIFICATES-NO-SUCH-FILE/FIRST GOT ERROR Error loading CA file and/or directory /tmp/oxt/trusted/none.pem ENDED error
CERTIFICATES-FOLDER/FIRST GOT ERROR -Error with certificate at depth: 0;   issuer   = /CN=OXT test CA;   subject  = ;   err 20:unable to get local issuer certificate; ENDED error
CERTIFICATES-FOLDER-WITHOUT-THE-ONE/FIRST GOT ERROR -Error with certificate at depth: 0;   issuer   = /CN=OXT test CA;   subject  = ;   err 20:unable to get local issuer certificate; ENDED error
CERTIFICATES-LIST/FIRST GOT ONE. ERROR ENDED
CERTIFICATES-LONG-LIST/FIRST the engine ended
QUIT'''.split('\n')
# What was logged since
NEW_LINES = '''\
ANOTHER-IS-REFUSED/FIRST GOT ONE.TWO. ERROR ENDED
ANOTHER-HANGS-UP/OTHER GOT ONE. ERROR ENDED closed
ANOTHER-HANGS-UP/FIRST GOT ONE.TWO. ERROR ENDED
A-KEY-AFTER-ONE-THAT-HANGS-UP/KEY GOT ERROR error: invalid key (SSL error: DECODER routines::unsupported) ENDED
A-KEY-AFTER-ONE-THAT-HANGS-UP/OTHER GOT ONE. ERROR ENDED closed
TAKEN-WITHOUT-VERIFICATION/OTHER GOT ONE. ERROR error:0A00010B:SSL routines::wrong version number ENDED error
CERTIFICATES-FOLDER/FIRST GOT ONE. ERROR ENDED
CERTIFICATES-LONG-LIST/FIRST GOT ONE. ERROR ENDED'''.split('\n')


def name_of(line):
    return line.split(' ')[0]


NEW_ENGINE = [next((new for new in NEW_LINES if name_of(new) == name_of(line)), line) for line in OLD_ENGINE]
BUSY = 'a server that says nothing keeps no processor busy'


def failed(result, used=0.0):
    return [name for name, ok, _ in tls_errors_check.evaluate(result, used) if not ok]


class EvaluateTest(unittest.TestCase):

    def test_this_engine_passes(self):
        self.assertEqual(failed(NEW_ENGINE), [])

    def test_the_released_one_fails_where_the_table_says_so(self):
        self.assertEqual(failed(OLD_ENGINE, 1.0),
                         [x.name for x in tls_errors_check.EXPECTED if x.old] + [BUSY])

    def test_the_table_has_what_the_released_one_said(self):
        for expected in tls_errors_check.EXPECTED:
            if expected.old:
                line = next(x for x in OLD_ENGINE if name_of(x) == expected.name)
                self.assertIn(expected.old, line)

    def test_each_line_is_needed(self):
        for line in NEW_ENGINE:
            with self.subTest(line):
                self.assertEqual(len(failed([x for x in NEW_ENGINE if x != line])), 1)

    def test_an_error_of_the_script(self):
        self.assertEqual(failed(NEW_ENGINE + ['SCRIPT-ERROR 219,1,1']), ['the script ran without an error'])

    def test_a_processor_that_was_never_measured(self):
        self.assertEqual(failed(NEW_ENGINE, None), [BUSY])

    def test_an_error_that_should_not_be_there(self):
        line = 'ANOTHER-HANGS-UP/OTHER GOT ONE. ERROR'
        result = [x.replace(line, line + ' something') for x in NEW_ENGINE]
        self.assertEqual(failed(result), ['ANOTHER-HANGS-UP/OTHER'])

    def test_the_time_of_a_process(self):
        busy = subprocess.Popen([sys.executable, '-c', 'while True: pass'])
        idle = subprocess.Popen([sys.executable, '-c', 'import time; time.sleep(100)'])
        try:
            time.sleep(1)
            before = [tls_errors_check.processor_time(x) for x in (busy, idle)]
            # (A computer with much to do gives the busy one little)
            deadline = time.monotonic() + 60
            while tls_errors_check.processor_time(busy) - before[0] < 0.5 and time.monotonic() < deadline:
                time.sleep(0.1)
            used = [tls_errors_check.processor_time(x) - y for x, y in zip((busy, idle), before)]
        finally:
            for process in (busy, idle):
                process.kill()
                process.wait()
        self.assertGreaterEqual(used[0], 0.5)
        self.assertLess(used[1], 0.1)


class ServersTest(unittest.TestCase):
    """Python's own client with each of the servers"""

    def setUp(self):
        if not shutil.which('openssl'):
            self.skipTest('no openssl command')
        self.work = tempfile.mkdtemp(prefix='oxt-tlserrors-test-')
        self.addCleanup(shutil.rmtree, self.work, True)
        self.certificates = tls_errors_check.Certificates(self.work)

    def connect(self, name, trust=True):
        _, certificate, after = next(x for x in tls_errors_check.SERVERS if x[0] == name)
        server = tls_errors_check.Server(name, certificate and self.certificates.make(certificate),
                                         self.certificates.key, after)
        self.server = server
        self.addCleanup(server.close)
        ctx = ssl.create_default_context(cafile=self.certificates.path('ca.pem'))
        # (Python 3.13 asks for more of a certificate than the engine does)
        ctx.verify_flags &= ~ssl.VERIFY_X509_STRICT
        if not trust:
            ctx.check_hostname = False
            ctx.verify_mode = ssl.CERT_NONE
        raw = socket.create_connection(('127.0.0.1', server.port), timeout=10)
        self.addCleanup(raw.close)
        client = ctx.wrap_socket(raw, server_hostname='localhost', suppress_ragged_eofs=False)
        self.addCleanup(client.close)
        return client

    def test_the_good_one_sends_a_record_in_parts(self):
        for name in ('good', 'slow'):
            with self.subTest(name):
                client = self.connect(name)
                self.assertEqual(client.recv(100), b'ONE\r\n')
                client.settimeout(0.3)
                client.sendall(b'GO ON\r\n')
                with self.assertRaises(TimeoutError if sys.version_info >= (3, 10) else socket.timeout):
                    client.recv(10000)
                client.settimeout(10)
                client.sendall(b'THE REST\r\n')
                self.assertEqual(client.recv(10000), b'TWO' + b'-' * 4000 + b'\r\n')

    def test_the_client_says_it_all_at_once(self):
        client = self.connect('good')
        for words in (b'GO ON\r\n', b'THE REST\r\n'):
            client.sendall(words)
        self.assertEqual(client.recv(100), b'ONE\r\n')
        self.assertEqual(client.recv(10000), b'TWO' + b'-' * 4000 + b'\r\n')

    def test_the_stranger_is_refused(self):
        with self.assertRaises(ssl.SSLCertVerificationError):
            self.connect('stranger')

    def test_one_hangs_up_without_a_farewell(self):
        client = self.connect('hangs-up')
        self.assertEqual(client.recv(100), b'ONE\r\n')
        with self.assertRaises(ssl.SSLEOFError):
            client.recv(100)

    def test_a_connection_ends_with_the_clients_goodbye(self):
        """It read nothing over and over instead, until the check was over"""
        for words in (b'', b'GO ON\r\n'):
            with self.subTest(words):
                client = self.connect('good')
                self.assertEqual(client.recv(100), b'ONE\r\n')
                client.sendall(words)
                client.settimeout(0.2)
                try:
                    client.unwrap()  # says it, and waits for the server's
                except OSError:
                    pass
                talk = self.server.threads[1]  # (the first takes the connections)
                talk.join(10)
                self.assertFalse(talk.is_alive())
                self.assertEqual(self.server.events, ['good: EOFError'])

    def test_one_speaks_no_tls(self):
        with self.assertRaises(ssl.SSLError):
            self.connect('speaks-no-tls')

    def test_its_threads_end_with_it(self):
        """Also those that wait for a client: a thread that is in OpenSSL when Python
        ends can end the check with "double free or corruption"."""
        client = self.connect('good')
        server = self.server
        self.assertGreater(len(server.threads), 1)
        self.assertTrue(all(x.is_alive() for x in server.threads))
        server.close()
        self.assertFalse(any(x.is_alive() for x in server.threads))
        client.close()

    def test_one_breaks(self):
        with self.assertRaises(ssl.SSLCertVerificationError):
            self.connect('breaks')
        client = self.connect('breaks', trust=False)
        self.assertEqual(client.recv(100), b'ONE\r\n')
        with self.assertRaises(ssl.SSLError):
            client.recv(100)

    def test_the_folders(self):
        folder = tls_errors_check.make_folders(self.work, self.certificates)
        self.assertEqual(sorted(os.listdir(folder)), ['ca.pem', 'certificates', 'nothing', 'others'])
        self.assertFalse(os.path.exists(os.path.join(folder, 'none.pem')))
        self.assertIn('The One.PEM', os.listdir(os.path.join(folder, 'certificates')))
        self.assertEqual(os.listdir(os.path.join(folder, 'others')), ['stranger.pem'])
        self.assertEqual(os.listdir(os.path.join(folder, 'nothing')), [])


class AgreementTest(unittest.TestCase):

    def read(self, *path):
        with open(os.path.join(REPO, *path), encoding='utf-8') as f:
            return f.read()

    def test_the_script_has_every_case(self):
        script = self.read('tools', 'ci', 'tls-errors-check.livecodescript')
        startup = script[script.index('on startup'):script.index('end startup')]
        cases = [('CERTIFICATES-' if command == 'teCertificates' else '') + case
                 for command, case in re.findall(r'(te(?!Log)\w+) "([A-Z-]+)"', startup)]
        expected = [x.name.split('/')[0] for x in tls_errors_check.EXPECTED]
        self.assertEqual(cases, list(dict.fromkeys(expected)))

    def test_the_script_has_every_server(self):
        script = self.read('tools', 'ci', 'tls-errors-check.livecodescript')
        for name, _, _ in tls_errors_check.SERVERS:
            self.assertIn('"%s"' % name, script)
        for name in ('$OXT_TLSERRORS_LOG', '$OXT_TLSERRORS_PORTS', '$OXT_TLSERRORS_FOLDER'):
            self.assertIn(name, script)

    def test_the_workflows_run_it_on_the_standalone_engine(self):
        for name in ('build-linux.yml', 'linux-gtk3.yml'):
            self.assertRegex(self.read('.github', 'workflows', name),
                             r'tools/ci/tls_errors_check\.py --engine "\$OXT_ROOT/Runtime/Linux/\$folder/Standalone"')


if __name__ == '__main__':
    unittest.main()
