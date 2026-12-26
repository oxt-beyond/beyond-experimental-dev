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

"""tools/ci/tls_host_check.py: what passes and what fails, from the lines
the engine logs; that its server's certificate is good for 127.0.0.1 and
for nothing else (so a refusal of "localhost" is the engine's host check
and not a broken server); that Python's own client takes and refuses the
certificates of NAMES as the table says; that the script, the Python and the workflow
agree; and that a handshake that failed ends the connection in
MCSocket::readsome however the read was asked for.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import shutil
import socket
import ssl
import sys
import tempfile
import unittest

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, CI)

import tls_host_check  # noqa: E402

REPO = os.path.dirname(os.path.dirname(CI))

# What 0.2.8-dp.3's standalone engine (linux-x86_64) logged: for localhost
# it read the greeting in two of the four ways (three on other runs: the
# third way depends on timing), with no error
OLD_ENGINE = [
    'RIGHT-EMPTY-THEN-READ READ GREETING ERROR  WRITE ',
    'WRONG-EMPTY-THEN-READ READ GREETING ERROR  WRITE ',
    'RIGHT-READ-THEN-WRITE READ GREETING ERROR  WRITE ',
    'WRONG-READ-THEN-WRITE READ GREETING ERROR  WRITE ',
    'RIGHT-READ-THEN-WRITEM READ GREETING ERROR  WRITE ',
    'WRONG-READ-THEN-WRITEM READ  ERROR application verification failure WRITE ',
    'RIGHT-WRITEM-THEN-READ READ GREETING ERROR  WRITE ',
    'WRONG-WRITEM-THEN-READ READ  ERROR application verification failure WRITE ',
    'QUIT',
]
# Every way refused for localhost, as the fix means it to be
NEW_ENGINE = [line.replace('READ GREETING ERROR  ', 'READ  ERROR application verification failure ')
              if line.startswith('WRONG-') else line for line in OLD_ENGINE]


def names(taken):
    """What the engine logs for the certificates of NAMES when it takes those
    for which taken(name) is true."""
    return ['NAMES-%s READ %s ERROR %s WRITE' % (
        (n.case, 'GREETING', '') if taken(n) else
        (n.case, '', '-Error with certificate at depth: 0' if n.issuer == 'stranger'
         else 'application verification failure')) for n in tls_host_check.NAMES]


OLD_ENGINE[-1:-1] = NEW_NAMES = names(lambda n: n.good)
NEW_ENGINE[-1:-1] = NEW_NAMES
# What 0.2.9's logged for them
OLD_NAMES = names(lambda n: n.old)


def failed(result):
    return [name for name, ok, _ in tls_host_check.evaluate(result) if not ok]


class EvaluateTest(unittest.TestCase):

    def test_the_fixed_engine_passes(self):
        self.assertEqual(failed(NEW_ENGINE), [])

    def test_the_old_engine_fails(self):
        self.assertEqual(failed(OLD_ENGINE), [
            'EMPTY-THEN-READ, another host: reads nothing',
            'EMPTY-THEN-READ, another host: the failed check is reported',
            'READ-THEN-WRITE, another host: reads nothing',
            'READ-THEN-WRITE, another host: the failed check is reported',
        ])

    def test_the_engine_that_took_certificates_without_a_common_name_fails(self):
        result = [dict(zip(NEW_NAMES, OLD_NAMES)).get(line, line) for line in NEW_ENGINE]
        refuse = ': reads nothing and says so'
        take = ', a certificate to take: reads the greeting'
        self.assertEqual(failed(result), [
            'NAME-OF-ANOTHER-HOST, a certificate to refuse' + refuse,
            'CAPITALS-AND-A-COMMON-NAME' + take,
            'DOT-AT-THE-END-AND-A-COMMON-NAME' + take,
            'WILDCARD-FOR-ONE-PART-ONLY, a certificate to refuse' + refuse,
            'ZERO-BYTE, a certificate to refuse' + refuse,
            'ADDRESS-OF-ANOTHER-HOST, a certificate to refuse' + refuse,
            'ADDRESS-FOR-A-NAME, a certificate to refuse' + refuse,
            'NAME-FOR-AN-ADDRESS, a certificate to refuse' + refuse,
            'COMMON-NAME-WITH-A-ZERO-BYTE, a certificate to refuse' + refuse,
            'ADDRESS-BESIDE-ANOTHER-COMMON-NAME' + take,
            'NO-NAME, a certificate to refuse' + refuse,
        ])

    def test_a_connection_that_ends_for_another_reason_is_no_refusal(self):
        # "select error", say, which has nothing to do with the certificate
        case = 'NAMES-NAME-OF-ANOTHER-HOST '
        result = [case + 'READ  ERROR select error WRITE' if line.startswith(case) else line for line in NEW_ENGINE]
        self.assertEqual(failed(result), ['NAME-OF-ANOTHER-HOST, a certificate to refuse: reads nothing and says so'])

    def test_a_right_host_that_reads_nothing_fails_rather_than_passing_blind(self):
        result = [line.replace('READ GREETING', 'READ ') for line in NEW_ENGINE]
        self.assertEqual(len([x for x in failed(result) if 'the right host' in x]), len(tls_host_check.WAYS))

    def test_a_refusal_without_an_error_fails(self):
        result = [line.replace('application verification failure', '') for line in NEW_ENGINE]
        self.assertEqual(len([x for x in failed(result) if 'is reported' in x]), len(tls_host_check.WAYS))

    def test_a_refusal_reported_by_the_write_passes(self):
        # What the fixed engine logged on linux-arm64: the handshake ended
        # inside the blocking write, which returned the error
        result = [line.replace('WRONG-READ-THEN-WRITE READ  ERROR application verification failure WRITE ',
                               'WRONG-READ-THEN-WRITE READ  ERROR  WRITE application verification failure')
                  for line in NEW_ENGINE]
        self.assertNotEqual(result, NEW_ENGINE)
        self.assertEqual(failed(result), [])

    def test_a_missing_case_fails(self):
        result = [line for line in NEW_ENGINE if not line.startswith('WRONG-READ-THEN-WRITE ')]
        self.assertIn('READ-THEN-WRITE, another host: reads nothing', failed(result))

    def test_an_error_fails(self):
        result = NEW_ENGINE[:-1] + ['ERROR can\'t find handler', 'QUIT']
        self.assertEqual(failed(result), ['the script ran without an error'])

    def test_no_output_fails(self):
        self.assertIn('the engine quit when it was done', failed([]))


class ServerTest(unittest.TestCase):
    """Python's own client: the certificate is good for 127.0.0.1, and for
    localhost it is refused, so the check's WRONG cases test the engine."""

    def setUp(self):
        if not shutil.which('openssl'):
            self.skipTest('no openssl command')
        self.work = tempfile.mkdtemp(prefix='oxt-tlshost-test-')
        self.addCleanup(shutil.rmtree, self.work, True)
        self.cert, key = tls_host_check.make_certificate(self.work)
        self.server = tls_host_check.Server(self.cert, key)
        self.server.thread.start()
        self.addCleanup(setattr, self.server, 'stop', True)

    def connect(self, name):
        ctx = ssl.create_default_context(cafile=self.cert)
        raw = socket.create_connection(('127.0.0.1', self.server.port), timeout=10)
        with ctx.wrap_socket(raw, server_hostname=name) as tls:
            return tls.recv(100)

    def test_the_right_host_is_greeted(self):
        self.assertEqual(self.connect('127.0.0.1'), tls_host_check.GREETING)

    def test_another_host_is_refused(self):
        with self.assertRaises(ssl.SSLCertVerificationError):
            self.connect('localhost')


class NamesTest(unittest.TestCase):
    """The certificates of NAMES in the hands of Python's own client, which
    takes a common name too when there is no other name: a refusal is about
    the name, and none of the certificates or servers is broken."""

    def setUp(self):
        if not shutil.which('openssl'):
            self.skipTest('no openssl command')
        self.work = tempfile.mkdtemp(prefix='oxt-tlshost-test-')
        self.addCleanup(shutil.rmtree, self.work, True)
        self.certificates = tls_host_check.Certificates(self.work)

    def connect(self, name, port, check):
        ctx = ssl.create_default_context(cafile=self.certificates.trusted)
        ctx.check_hostname = check
        # (Python 3.13 asks for more of a certificate than the engine does)
        ctx.verify_flags &= ~ssl.VERIFY_X509_STRICT
        with ctx.wrap_socket(socket.create_connection(('127.0.0.1', port), timeout=10),
                             server_hostname=name.host or '127.0.0.1') as tls:
            return tls.recv(100)

    def test_python_takes_and_refuses_them_as_the_table_says(self):
        for name in tls_host_check.NAMES:
            with self.subTest(name.case):
                server = tls_host_check.Server(self.certificates.make(name), self.certificates.key)
                server.thread.start()
                self.addCleanup(setattr, server, 'stop', True)
                if name.issuer != 'stranger':
                    self.assertEqual(self.connect(name, server.port, False), tls_host_check.GREETING)
                if name.python:
                    self.assertEqual(self.connect(name, server.port, True), tls_host_check.GREETING)
                else:
                    with self.assertRaises(ssl.SSLCertVerificationError):
                        self.connect(name, server.port, True)

    def test_a_zero_byte_is_in_the_certificate(self):
        for name in tls_host_check.NAMES:
            if '@' in name.names + name.common_name:
                with open(self.certificates.make(name), encoding='ascii') as f:
                    self.assertIn(b'localhost\0.other.example', ssl.PEM_cert_to_DER_cert(f.read()))

    def test_every_answer_that_changed_is_marked(self):
        self.assertEqual(len([n for n in tls_host_check.NAMES if n.old != n.good]), 11)


class AgreementTest(unittest.TestCase):

    def read(self, *path):
        with open(os.path.join(REPO, *path), encoding='utf-8') as f:
            return f.read()

    def test_the_script_runs_every_way_for_both_hosts(self):
        script = self.read('tools', 'ci', 'tls-host-check.livecodescript')
        ways = re.search(r'repeat for each item tWay in "([^"]+)"', script).group(1).split(',')
        self.assertEqual(tuple(ways), tls_host_check.WAYS)
        for way in ways:
            self.assertIn('case "%s"' % way, script)
        self.assertIn('hcCase "RIGHT-" & tWay, "127.0.0.1", tWay', script)
        self.assertIn('hcCase "WRONG-" & tWay, "localhost", tWay', script)
        self.assertIn('hcLog "NAMES-" & pName && "READ" && sRead && "ERROR" && sError && "WRITE"', script)
        for name in ('$OXT_TLSHOST_LOG', '$OXT_TLSHOST_HOST', '$OXT_TLSHOST_CA', '$OXT_TLSHOST_NAMES',
                     '$OXT_TLSHOST_NAMES_CA'):
            self.assertIn(name, script)

    def test_the_linux_workflow_runs_it_on_the_standalone_engine(self):
        workflow = self.read('.github', 'workflows', 'build-linux.yml')
        self.assertRegex(workflow, r'tools/ci/tls_host_check\.py --engine "\$OXT_ROOT/Runtime/Linux/\$folder/Standalone"')

    def test_a_failed_handshake_ends_the_connection(self):
        source = self.read('engine', 'src', 'opensslsocket.cpp')
        # The host check's failure marks the socket in sslconnect and
        # sslaccept, on the desktop path and Android's
        connect = source[source.index('Boolean MCSocket::sslconnect()'):source.index('static bool ssl_match_component')]
        accept = source[source.index('Boolean MCSocket::sslaccept()'):]
        for body in (connect, accept):
            self.assertRegex(body, r'post_connection_check\(_ssl_conn, \*t_host(, true)?\);\s+(//[^\n]*\s+)*'
                                   r'if \(rc != X509_V_OK\)\s*\{[^}]*sslstate \|= SSTATE_FATALERROR;')
            self.assertRegex(body, r'MCSSLVerifyCertificate\([^)]*\)\)\s*\{\s*sslstate \|= SSTATE_FATALERROR;')
        # readsome closes a marked socket even inside a read the script
        # asked for (doread), on Windows and elsewhere
        reads = self.read('engine', 'src', 'socket_io.cpp')
        readsome = reads[reads.index('void MCSocket::readsome()'):reads.index('void MCSocket::processreadqueue()')]
        self.assertEqual(readsome.count('if ((sslstate & SSTATE_FATALERROR) ||'), 2)
        # and no read or write goes through it again
        for head in ('int4 MCSocket::sslread(', 'int4 MCSocket::sslwrite('):
            body = source[source.index(head):][:1200]
            self.assertIn('if (sslstate & SSTATE_FATALERROR)', body)


if __name__ == '__main__':
    unittest.main()
