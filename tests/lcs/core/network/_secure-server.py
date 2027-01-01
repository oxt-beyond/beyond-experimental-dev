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

"""A server with encrypted connections for secure-sockets.livecodescript, and for
tools/ci/server_check.py, which uses its parts.

  python3 _secure-server.py FOLDER

Makes certificates in FOLDER with the openssl command (one authority, and what it
signs), writes "ready", and then starts a server for each line of its input:

  NAMES HOW     NAMES are those of its certificate, as openssl takes them
                ("DNS:a.example,IP:127.0.0.1", or "-" for a certificate without any),
                HOW is how it speaks:
                  tls      encrypted from the start
                  later    "STARTTLS" is asked for first
                  plain    it never encrypts
                  ends     it ends the connection when somebody comes
                  asks     encrypted, and the client has to have a certificate
                  page     encrypted, for a browser: its one page is "hello"
                  to:PORT  for a browser too, but not encrypted: it sends every one to
                           https://localhost:PORT/

and answers with its port. A server says "hello", and then each line that it gets in
capitals. FOLDER/authority.pem is what the client has to trust.
"""

import os
import socket
import ssl
import subprocess
import sys
import threading


# (made in a moment, where one of RSA takes its time)
KEY = ('-newkey', 'ec', '-pkeyopt', 'ec_paramgen_curve:prime256v1')


def openssl(*args):
    subprocess.run(['openssl'] + list(args), check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


class Certificates:
    def __init__(self, folder):
        self.folder = folder
        self.made = 0
        self.settings = self.path('openssl.cnf')
        with open(self.settings, 'w') as f:
            f.write('[req]\ndistinguished_name = dn\n[dn]\n[authority]\nbasicConstraints = critical,CA:TRUE\n')
        openssl('req', '-x509', *KEY, '-nodes', '-days', '2', '-config', self.settings,
                '-extensions', 'authority', '-subj', '/CN=Test authority',
                '-keyout', self.path('authority.key'), '-out', self.path('authority.pem'))

    def path(self, name):
        return os.path.join(self.folder, name)

    def make(self, names):
        self.made += 1
        key, request, cert, extra = (self.path('%d.%s' % (self.made, x)) for x in ('key', 'csr', 'pem', 'ext'))
        subject = '/O=Nobody'
        if names.startswith('CN='):
            subject, names = '/' + names, '-'
        with open(extra, 'w') as f:
            f.write('basicConstraints = CA:FALSE\n')
            if names != '-':
                f.write('subjectAltName = %s\n' % names)
        openssl('req', *KEY, '-nodes', '-config', self.settings, '-subj', subject,
                '-keyout', key, '-out', request)
        openssl('x509', '-req', '-in', request, '-CA', self.path('authority.pem'), '-CAkey', self.path('authority.key'),
                '-set_serial', str(self.made), '-days', '2', '-extfile', extra, '-out', cert)
        return cert, key


def talk(connection):
    lines = connection.makefile('rb')
    connection.sendall(b'hello\n')
    for line in lines:
        connection.sendall(line.upper())


def browse(connection, how):
    lines = connection.makefile('rb')
    while lines.readline().strip():
        pass
    answer = ('200 OK', '') if how == 'page' else ('302 Found', 'Location: https://localhost:%s/\r\n' % how[3:])
    connection.sendall(('HTTP/1.0 %s\r\n%sContent-Length: 5\r\n\r\nhello' % answer).encode())


def serve(listening, context, how):
    while True:
        connection, _ = listening.accept()
        threading.Thread(target=answer, args=(connection, context, how), daemon=True).start()


def answer(connection, context, how):
    try:
        if how == 'ends':
            return
        if how == 'later':
            first = b''
            while not first.endswith(b'\n'):
                first += connection.recv(1)
            connection.sendall(b'yes\n')
        if context is not None:
            connection = context.wrap_socket(connection, server_side=True)
        if how == 'page' or how.startswith('to:'):
            browse(connection, how)
        else:
            talk(connection)
    except (OSError, ssl.SSLError):
        pass
    finally:
        connection.close()


def start(certificates, names, how):
    """The port of a new server"""
    context = None
    if how in ('tls', 'later', 'asks', 'page'):
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        context.load_cert_chain(*certificates.make(names))
        if how == 'asks':
            context.load_verify_locations(certificates.path('authority.pem'))
            context.verify_mode = ssl.CERT_REQUIRED
    listening = socket.socket()
    listening.bind(('127.0.0.1', 0))
    listening.listen(5)
    threading.Thread(target=serve, args=(listening, context, how), daemon=True).start()
    return listening.getsockname()[1]


def main():
    certificates = Certificates(sys.argv[1])
    print('ready', flush=True)
    for line in sys.stdin:
        print(start(certificates, *line.split()), flush=True)


if __name__ == '__main__':
    main()
