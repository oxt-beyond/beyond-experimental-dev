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

"""Check Beyond Remote (tools/remote, EXPERIMENTAL) end to end: the sample
deployment served by the server engine, called over HTTP as its clients
call it, and attacked as a stranger would.

  python3 tools/ci/remote_check.py (--zip SERVER_ZIP | --engine FILE)
      [--standalone FILE] [--ide-engine FILE] [--node auto|yes|no]
      [--apache auto|yes|no] [--nginx auto|yes|no] [--browser auto|yes|no]
      [--extensions DIR] [--fuzz N] [--seed N] [--work DIR] [--log FILE]
      [--repo DIR]

The kit is laid out with tools/remote/remote_kit.py and served on the
loopback by its try-out server, which runs remote.lc with the server
engine (from --zip, a server zip of tools/oxt/package_server.py, or
--engine) as a CGI program. Then:

  protocol   calls and refusals sent by hand: a call answered; a handler
             that is not exposed, a private one, the library's own and the
             engine's commands by name, all "no such call"; GET, a missing
             X-Beyond-Remote header, another content type, a body that is
             not a call, too many parameters and too long a body refused
             each with its status; the same refusals as status 200 when
             the client asks for errors in the body
  privacy    a script error answered with a reference and nothing of the
             script (no handler name, path or line), the reference in the
             server's log; no file under private/ reachable through the
             server by any spelling of its path; no file the server hands
             out holding the application's constants; and a deployment
             with the application script under the document root refusing
             to serve at all
  sessions   a signed-in call refused without a session, with a session id
             the server never made, without the session's token and with
             a wrong one; allowed after sign-in with the token; refused
             again after sign-out; the cookie HttpOnly and SameSite=Lax,
             and Secure when the request came over https
  origins    a page of another site refused, also its preflight; the same
             site allowed
  tokens     a client that asks to sign in for a token gets one and no
             cookie; a signed-in call allowed with it and without any
             second token, refused with one the server never made, one
             that has run out, or after sign-out; the server keeping the
             token's digest and never the token; the password helpers
             against RFC 7914's PBKDF2 vectors; and the audit file's
             line for each request
  sample     the sample's other calls: a ladder of prices that holds
             nothing of the script; quotes saved on the server for the
             signed in and nobody else, at the price the server works
             out, twenty at most, in a file no request can reach or name
  limits     a handler with a limit of its own (the sample's sign-in)
             refused with 429 and Retry-After past its count, while other
             calls go on; the limit on all calls; an address a proxy
             names counted in place of the proxy's; the counts kept in
             private/state for the server's user alone
  accounts   a removed user's own stores and files removed with the
             user, and the next user of the name starting with nothing;
             a user from before records had ids keeping what was theirs;
             a backup putting a user back as they were; the errorMode a
             page is left with, and a page that fails showing its caller
             nothing; the wrong passwords at one account counted from
             whatever addresses, the next refused unchecked, the count
             the same for a name there is no user of; and a sign-in
             token given a new lifetime while it is used, in its place
  tools      with --extensions DIR (the Extensions folder of a build):
             the sodium and curl extensions carried into a deployment by
             the kit's tool and loaded by the application script, and a
             name that is no extension's refused; passwords kept as
             Argon2id, a hash of either kind matching, a user's hash
             made anew in the kind the page asks for at their next
             sign-in, and what happens where the extension is not there;
             secrets read by name, and an answer that holds one never
             sent; remoteFetch against servers of the check's own: only
             a listed host asked, no redirect followed, no key carried
             on, a timeout and a longest answer kept, a certificate
             checked; a letter handed to a mail server over TLS and to
             none that has no TLS; and the kit's check finding a
             secret's value where clients can get it. Skipped, which is
             not a pass, without --extensions
  repeat     calls that run once for a key (remoteOnce): the first run
             and the rest answered from it, by cookie and by token, for
             each user apart; eight at once under one key; a request
             killed under its handler; records past their time; and
             several calls in one request, each answered as it would be
             alone
  hooks      webhooks (remoteServeHook): deliveries signed as Stripe,
             GitHub and the Standard Webhooks signers sign, and as any
             service that signs with HMAC-SHA256 or sends a secret;
             each of them forged, changed, stale or unsigned, and
             refused unread; a delivery sent again handled once, four
             at the same moment too; one whose handler failed or whose
             request died handled when it comes again; a page written
             wrong running nothing; remoteHmac against RFC 4231's
             vectors; the kit's "hook" command signing what each page
             takes; and remoteLog's one line, without a secret
  links      links to files (remoteFileLink): a signed address the
             page answers a GET for with the file, a part of it, or "not
             changed"; a link changed in any of sixteen ways, or run
             out, refused; a picture shown and everything else handed
             over as a download whatever it was called; a user's own
             file given to whoever has the link; the first links made
             at once; the limit, a listed site and the audit file; a
             webhook's handler and a job; every link ended at once; and
             a server that has made none answering a GET as it always
             did
  shop       with --extensions DIR: the payments sample against the
             kit's stand-in for a provider (which answers as Stripe's
             documentation says; it is not Stripe): the server's sums
             whatever a client sends, one order and one checkout for a
             press sent twice, an order paid by a signed event alone
             and only for its own sum, currency and checkout, every way
             a checkout ends, events twice and six at once, the
             customer back before the event, a provider that is down,
             and the limit on orders as shipped. Skipped, which is not
             a pass, without --extensions
  quiz       the classroom quiz sample: the first to join is the
             teacher; a class code for the rest; quizzes written in
             plain text, checked, opened without their answers, handed
             in once, marked on the server, and the marks as a table
  scores     the high scores sample: a score taken only for a game the
             server saw start, from its player, once, and no higher than
             its time allows; the table; a saved game its player's alone
  keyproxy   with --extensions DIR: the key proxy sample against a
             stand-in that answers as Anthropic's Messages API
             documentation says (it is not the service): the key sent in
             a header and in no answer; a body the server's but for the
             question; the service's errors told in words and its own
             sentence in the log, never one that holds the key; a
             declined question and one out of room; a user's share a
             day; the settings; a service that cannot be reached; the
             limit as shipped. Skipped, which is not a pass, without
             --extensions
  contact    the contact form and survey sample: a message taken only
             from an address the form was shown to a moment before;
             each field checked; kept, and mailed to the owner alone;
             the owner's screens for the role owner alone; the survey;
             the spreadsheet, a cell that would be a formula given an
             apostrophe; the limit as shipped
  together   eight calls of one session at the same moment, all answered
             and none waiting for the web server to give up on another
  fuzz       --fuzz N requests (default 300; 0 for none) made from a seed:
             broken and nested JSON, long and odd names and values,
             wrong headers. The engine must end every one normally, every
             answer must be the library's JSON, none may hold anything of
             the application script, and only a call that names an
             exposed handler may be answered ok
  apache     the protocol, privacy, sessions, origins and together checks
             again, a webhook and a link to a file, through a real Apache
             httpd set up with the kit's own webserver/apache-site.conf
             (--apache yes fails when there is none, auto skips it)
  nginx      the same again through a real nginx with fcgiwrap set up
             with the kit's own webserver/nginx-site.conf, and addresses
             that would make the engine print a file (--nginx yes fails
             when there is none, auto skips it)
  caddy      the same again through a real Caddy with fcgiwrap set up
             with the kit's own webserver/caddy-site.conf (--caddy yes
             fails when there is none, auto skips it)
  js         tools/remote/client/beyond-remote.js under node
             (remote-check/client-test.js), when node is there (--node yes
             fails without it)
  iis        the same again through a site of IIS set up with the kit's
             own webserver/iis-web.config (Windows, as an administrator;
             --iis yes fails when IIS or its CGI module is not there)
  python     tools/remote/python-client/beyond_remote.py under the Python
             running the check (remote-check/client-test.py), with a
             server of its own between them where a request must be
             watched, lost or answered for the server
  browser    the sample's page in each browser Playwright has here
             (chromium, firefox, webkit), used as a person would: quotes,
             sign-in, the cookie as the browser holds it, and another
             site's page that tries to use the visitor's session
             (remote-check/browser-test.js; --browser yes fails without
             one, auto skips); the notes sample's page as two people at
             once (notes-browser-test.js); and, with --extensions, the
             shop sample's page as a customer: picked, paid or not at
             the stand-in for a provider, and back
             (shop-browser-test.js); and the pages of the other samples
             on a phone and at a desk: nothing wider than the screen,
             every field named, a sign-in that says what happened, a
             title said once (pages-browser-test.js; the key proxy's
             with --extensions)
  xtalk      extensions/script-libraries/remoteclient/remoteclient.livecodescript in a
             standalone engine run with -ui (remote-check/
             client-test.livecodescript), when --standalone names one;
             and against a server of the check's own that answers every
             call with a redirect, where nothing of a call may arrive
  desk       the sample's stack front end (tools/remote/sample/quote/
             client/quote-desk.livecodescript) opened from a kit in the
             same engine and used as a user would: its buttons pressed,
             its fields read (remote-check/desk-test.livecodescript)
  guard      the Standalone Builder's refusal to build a script marked
             "-- beyond-remote: server-only" into a standalone
             (oxtSBServerOnlyScripts of ide-support/
             revsaveasstandalone.livecodescript), with the builder's
             script as it is, run by the IDE's engine with -ui
             (remote-check/guard-test.livecodescript), when --ide-engine
             names one

Each result is logged (PASS/FAIL with what was wanted and what came); the
exit status is the number of failed checks (at most 100), or 101 when
nothing could be checked. Under GitHub Actions every failure is an
::error:: annotation.

Only the Python 3 standard library is used.
"""

import argparse
import base64
import binascii
import collections
import functools
import glob
import hashlib
import hmac
import http.client
import http.server
import json
import os
import random
import re
import shutil
import socket
import ssl
import stat
import subprocess
import sys
import tempfile
import threading
import time
import urllib.parse
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(REPO, 'tools', 'remote'))
sys.path.insert(0, HERE)
import remote_kit  # noqa: E402
import server_check  # noqa: E402

TIMEOUT = 120
# What must never leave the server: pieces of the sample's private script.
SECRETS = ('kMargin', '1.37', 'kSetup', '42.5', 'qaPrice', 'qaUnitCost', 'qaSecretFormula', 'kAdaPassword',
           'pbkdf2-sha256', '0.81')
# the engine in a server zip, by its name and then by the one a zip had
# before it (a zip has both for a while, the same file twice; the kit's
# settings name the new one, and Apache's leg runs the engine by that
# name in the engine's folder)
ENGINE_NAMES = ('oxt-beyond-server', 'oxt-beyond-server.exe', 'livecode-community-server', 'livecode-community-server.exe')


class Results(object):
    def __init__(self, log):
        self.rows, self._log = [], log

    def add(self, name, ok, detail=''):
        self.rows.append((name, bool(ok), detail))
        self._log('%s  %s%s' % ('PASS' if ok else 'FAIL', name, '' if ok else '  -- ' + detail))
        if not ok and os.environ.get('GITHUB_ACTIONS'):
            print('::error title=Beyond Remote check::%s: %s' % (name, detail.replace('\n', ' ')[:500]))

    def skip(self, what):
        """Says what was not checked, which is not a pass."""
        self._log('SKIP  %s (not a pass)' % what)

    @property
    def failed(self):
        return [r for r in self.rows if not r[1]]


def went_wrong(lines):
    """Of the try-out server's log: an error that the engine told, and an
    engine that ended as it does after a crash."""
    return [x for x in lines if ('rror' in x and 'stderr' in x) or 'exiting on signal' in x or x.startswith('engine exit status')]


class Answer(object):
    def __init__(self, status, headers, body):
        self.status, self.headers, self.body = status, headers, body
        try:
            self.json = json.loads(body.decode('utf-8'))
        except ValueError:
            self.json = None

    def header(self, name):
        return [v for k, v in self.headers if k.lower() == name.lower()]

    @property
    def code(self):
        return ((self.json or {}).get('error') or {}).get('code')

    def __str__(self):
        return '%s %s' % (self.status, self.body[:300].decode('utf-8', 'replace'))


def send(port, method='POST', path='/remote.lc', body=None, headers=None, call=None, params=None,
         cookie=None, token=None, plain=False):
    """One request. With call, a Beyond Remote call as a client sends it;
    plain leaves the X-Beyond-Remote header and the content type out."""
    h = {}
    if call is not None:
        request = {'v': 1, 'call': call}
        if params is not None:
            request['params'] = params
        body = json.dumps(request).encode('utf-8')
    if body is not None and not plain:
        h.update({'Content-Type': 'application/json', 'X-Beyond-Remote': '1'})
    if cookie:
        h['Cookie'] = cookie
    if token:
        h['X-Beyond-CSRF'] = token
    h.update(headers or {})
    conn = http.client.HTTPConnection('127.0.0.1', port, timeout=TIMEOUT)
    try:
        conn.putrequest(method, path, skip_accept_encoding=True)
        for k, v in h.items():
            conn.putheader(k, v)
        if body is not None:
            conn.putheader('Content-Length', str(len(body)))
        conn.endheaders(body)
        r = conn.getresponse()
        return Answer(r.status, r.getheaders(), r.read())
    finally:
        conn.close()


def raw_complete(data, closed):
    """Whether data is a whole answer: its length had, its last chunk
    come, or (with neither) the connection closed."""
    head, sep, body = data.partition(b'\r\n\r\n')
    if not sep:
        return False
    fields = {}
    for line in head.split(b'\r\n')[1:]:
        name, colon, value = line.partition(b':')
        if colon:
            fields[name.strip().lower()] = value.strip()
    if b'chunked' in fields.get(b'transfer-encoding', b'').lower():
        return body.endswith(b'0\r\n\r\n') or closed
    if fields.get(b'content-length', b'').isdigit():
        return len(body) >= int(fields[b'content-length'])
    return closed


def raw_answer(data):
    """The Answer in data, a whole answer as raw_get reads one."""
    head, _, body = data.partition(b'\r\n\r\n')
    lines = head.decode('latin-1').split('\r\n')
    status = int(lines[0].split()[1])
    headers = [(n.strip(), v.strip()) for n, c, v in (line.partition(':') for line in lines[1:]) if c]
    if any(n.lower() == 'transfer-encoding' and 'chunked' in v.lower() for n, v in headers):
        whole, at = b'', 0
        while True:
            end = body.find(b'\r\n', at)
            size = int(body[at:end].split(b';')[0] or b'0', 16) if end >= 0 else 0
            if size == 0:
                break
            whole += body[end + 2:end + 2 + size]
            at = end + 2 + size + 2
        body = whole
    return Answer(status, headers, body)


def raw_get(port, path, wait=30):
    """raw_send of a GET."""
    return raw_send(port, 'GET', path, wait=wait)


def raw_send(port, method, path, body=None, headers=None, wait=30):
    """A request as http.client sends one (HTTP/1.1, the connection kept
    open), its answer read for at most wait seconds and taken as it
    comes, header lines that are none included: for an answer that may
    never end, where send would wait out TIMEOUT and throw, and for what
    a web server puts in it that http.client would not show. (the Answer
    or None, the bytes that came, whether they were a whole answer)."""
    s = socket.create_connection(('127.0.0.1', port), timeout=wait)
    data, closed = b'', False
    lines = ['%s %s HTTP/1.1' % (method, path), 'Host: 127.0.0.1:%d' % port]
    lines += ['%s: %s' % (k, v) for k, v in (headers or {}).items()]
    if body is not None:
        lines.append('Content-Length: %d' % len(body))
    try:
        s.sendall(('\r\n'.join(lines) + '\r\n\r\n').encode('latin-1') + (body or b''))
        end = time.time() + wait
        while not raw_complete(data, closed):
            left = end - time.time()
            if left <= 0:
                break
            s.settimeout(left)
            try:
                chunk = s.recv(65536)
            except socket.timeout:
                break
            if not chunk:
                closed = True
            data += chunk
    finally:
        s.close()
    whole = raw_complete(data, closed)
    return (raw_answer(data) if whole else None), data, whole


def session_cookie(answer):
    """The session cookie an answer leaves a browser with: the last one
    set (a sign-in ends the session a request came with and starts
    another, and the engine sends the old cookie's end before the new
    cookie)."""
    found = (None, '')
    for value in answer.header('Set-Cookie'):
        m = re.match(r'(LCSESSION=[^;]+)', value)
        if m:
            found = (None, '') if m.group(1) == 'LCSESSION=EXPIRE' else (m.group(1), value)
    return found


def refused(results, name, answer, status, code):
    results.add(name, answer.status == status and answer.code == code and answer.json.get('ok') is False,
                'wanted %s %s, got %s' % (status, code, answer))


def check_protocol(port, results, own_limit=False, over=(413,)):
    a = send(port, call='quoteFor', params=[250, 'gold'])
    want = {'quantity': 250, 'finish': 'gold', 'total': 2374.24, 'each': 9.5}
    results.add('protocol: a call answered', a.status == 200 and a.json == {'v': 1, 'ok': True, 'result': want}, str(a))
    results.add('protocol: the answer is JSON that is not kept or sniffed',
                a.header('Content-Type') == ['application/json; charset=utf-8']
                and a.header('Cache-Control') == ['no-store'] and a.header('X-Content-Type-Options') == ['nosniff'],
                str(a.headers))
    results.add('protocol: a call that needs no session sets no cookie', not a.header('Set-Cookie'), str(a.headers))

    for name in ('qaSecretFormula', 'qaPrice', 'remoteSignIn', 'remoteServe', 'remoteExpose', 'brHandle',
                 'do', 'quit', 'shell', 'put', 'send', 'value', 'delete', 'openStack', 'QUOTEFOR ',
                 'quoteFor;quit', 'quoteFor\nquit', '', 'remote.nothing', 'a' * 200, '../quoteFor'):
        refused(results, 'protocol: %r is no call' % name[:20], send(port, call=name, params=['put 1']), 404, 'no_such_call')
    a = send(port, call='QUOTEFOR', params=[1, 'plain'])
    results.add('protocol: a handler name in another case is the same handler', a.status == 200, str(a))

    refused(results, 'protocol: GET refused', send(port, method='GET'), 405, 'method')
    refused(results, 'protocol: no X-Beyond-Remote header', send(
        port, body=b'{"call":"quoteFor","params":[1,"gold"]}', plain=True,
        headers={'Content-Type': 'application/json'}), 400, 'not_a_call')
    refused(results, 'protocol: a form refused', send(
        port, body=b'call=quoteFor', plain=True,
        headers={'Content-Type': 'application/x-www-form-urlencoded', 'X-Beyond-Remote': '1'}), 415, 'content_type')
    for label, body in (('not JSON', b'{call'), ('an array', b'[1,2]'), ('no call', b'{"params":[1]}'),
                        ('a call that is a number', b'{"call":7}'), ('a call that is an object', b'{"call":{"a":1}}'),
                        ('empty', b'')):
        refused(results, 'protocol: a body that is %s' % label, send(port, body=body), 400, 'bad_request')
    a = send(port, body=b'{"call":"\xff\xfe"}')
    results.add('protocol: a body that is not UTF-8 calls nothing', a.status in (400, 404) and a.json.get('ok') is False, str(a))
    refused(results, 'protocol: nine parameters', send(port, call='quoteFor', params=list(range(9))), 400, 'bad_request')
    a = send(port, call='quoteFor', params=['x' * (1024 * 1024 + 10)])
    if own_limit:
        # the web server refuses it before the engine starts (IIS with a
        # 404 of its own, 404.13)
        results.add('protocol: a body over the limit', a.status in over, str(a))
    else:
        refused(results, 'protocol: a body over the limit', a, 413, 'too_large')
    # short and shallow (a security review, 2026-12-11: a megabyte of
    # JSON took the engine half a minute to read, and a hundred thousand
    # lists inside one another ended it)
    if not own_limit:
        refused(results, 'protocol: a body over 64 KB, when the page names no limit',
                send(port, call='quoteFor', params=['x' * 70000, 'gold']), 413, 'too_large')
    refused(results, 'protocol: a body under 64 KB is read', send(port, call='quoteFor', params=['x' * 50000, 'gold']),
            422, 'bad_quantity')
    began = time.time()
    a = send(port, call='quoteFor', params=['\n' * 30000, 'gold'])
    results.add('protocol: 60 KB of escapes are read in a few seconds', a.code == 'bad_quantity' and time.time() - began < 10,
                '%s in %.1f s' % (a, time.time() - began))

    def nested(depth, close=True):
        return b'{"v":1,"call":"quoteFor","params":[' + b'[' * depth + (b']' * depth if close else b'') + b',"gold"]}'
    refused(results, 'protocol: lists 40 deep are not a call', send(port, body=nested(40)), 400, 'bad_request')
    refused(results, 'protocol: nor 20000 deep, and the engine does not end', send(port, body=nested(20000)), 400, 'bad_request')
    refused(results, 'protocol: nor 30000 opened and never closed', send(port, body=nested(30000, False)), 400, 'bad_request')
    refused(results, 'protocol: lists 20 deep are read', send(port, body=nested(20)), 422, 'bad_quantity')
    refused(results, 'protocol: brackets in a text are text',
            send(port, call='quoteFor', params=['[{' * 400 + '\\"[[[', 'gold']), 422, 'bad_quantity')
    refused(results, 'protocol: an application error', send(port, call='quoteFor', params=[0, 'gold']), 422, 'bad_quantity')
    a = send(port, call='quoteFor', params={'quantity': 2})
    refused(results, 'protocol: an object is one parameter', a, 422, 'bad_quantity')

    a = send(port, call='nothing', headers={'X-Beyond-Remote-Errors': 'body'})
    results.add('protocol: errors in the body on request',
                a.status == 200 and a.code == 'no_such_call' and a.json['error'].get('status') == 404, str(a))


def check_probe(port, results, kit):
    """remote_kit.py probe, the look from outside, finds nothing wrong
    with a deployment as the kit sets it up."""
    try:
        errors, warnings, notes = remote_kit.probe('http://127.0.0.1:%d/remote.lc' % port, kit=kit)
    except remote_kit.KitError as e:
        errors, warnings, notes = [str(e)], [], []
    results.add('probe: the look from outside finds nothing wrong', not errors and not warnings and len(notes) >= 4,
                '; '.join(errors + warnings) or str(notes))


def open_server(folder):
    """A web server that hands a folder out as files and runs none of
    them, so that it refuses every call. It reads what was sent first: a
    connection that is closed with bytes still unread is reset, and on
    Windows the caller then meets the reset in place of the answer."""
    class Quiet(http.server.SimpleHTTPRequestHandler):
        def log_message(self, *args):
            pass

        def do_POST(self):
            self.rfile.read(int(self.headers.get('Content-Length') or 0))
            self.send_error(501)
    httpd = http.server.ThreadingHTTPServer(('127.0.0.1', 0), functools.partial(Quiet, directory=folder))
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    return httpd


def check_probe_finds(results, work, repo):
    """And finds a deployment that a web server hands out whole: the
    kit's folder served as files, the page as text and private/ beside
    it."""
    kit = remote_kit.make(os.path.join(work, 'kit-open'), repo)
    httpd = open_server(kit)
    try:
        errors, warnings, notes = remote_kit.probe('http://127.0.0.1:%d/site/remote.lc' % httpd.server_address[1], kit=kit)
    except remote_kit.KitError as e:
        errors = [str(e)]
    finally:
        httpd.shutdown()
        httpd.server_close()
    text = '\n'.join(errors)
    results.add('probe: a server that hands the page out as text is found', 'returns its script' in text, text[:400])
    results.add('probe: and the application script that can be fetched',
                '/private/quote-app.livecodescript can be fetched' in text
                and '/site/../private/quote-app.livecodescript can be fetched' in text, text[:600])
    results.add('probe: and a private folder that lists its files', '/private/ lists its files' in text, text[:600])


def check_privacy(port, results, kit, log_text):
    a = send(port, call='brokenCall')
    ref = ((a.json or {}).get('error') or {}).get('ref', '')
    text = a.body.decode('utf-8', 'replace')
    results.add('privacy: a script error answered with a reference',
                a.status == 500 and a.code == 'internal' and re.match(r'^[0-9a-f]{12}$', ref or '') is not None, str(a))
    leaks = [w for w in ('brokenCall', 'quote-app', 'livecodescript', 'private', 'tNothing', '241,', '353,') if w in text]
    results.add('privacy: and with nothing of the script', not leaks, 'the answer holds %s: %s' % (leaks, text))
    logged = log_text()
    results.add('privacy: the error is in the server\'s log under that reference',
                bool(ref) and ref in logged and 'brokenCall' in logged, logged[-600:])

    for path in ('/../private/quote-app.livecodescript', '/..%2fprivate/quote-app.livecodescript',
                 '/%2e%2e/private/quote-app.livecodescript', '/private/quote-app.livecodescript',
                 '//private/quote-app.livecodescript', '/remote.lc/../../private/quote-app.livecodescript',
                 '/..\\private\\quote-app.livecodescript', '/.htaccess'):
        a = send(port, method='GET', path=path)
        held = [s for s in SECRETS if s.encode() in a.body]
        results.add('privacy: GET %s gives nothing' % path, a.status in (400, 403, 404) and not held,
                    '%s, holds %s' % (a.status, held))

    site = os.path.join(kit, 'site')
    for name in sorted(os.listdir(site)):
        with open(os.path.join(site, name), 'rb') as f:
            data = f.read()
        held = [s for s in SECRETS if s.encode() in data]
        results.add('privacy: site/%s holds nothing of the application script' % name, not held, str(held))
    scripts = [n for n in os.listdir(site) if n.endswith(('.livecodescript', '.livecode', '.rev', '.oxtstack'))]
    results.add('privacy: no script file in site/', not scripts, str(scripts))

    a = send(port, method='GET', path='/remote.lc')
    held = [s for s in SECRETS + ('remoteExpose', 'quote-app') if s.encode() in a.body]
    results.add('privacy: the page itself is run, not shown', a.status == 405 and not held, '%s, holds %s' % (a.status, held))


def check_sessions(port, results, forwarded=True):
    refused(results, 'sessions: a signed-in call without a session', send(port, call='loyaltyQuote', params=[10, 'plain']),
            401, 'sign_in')
    forged = 'LCSESSION=' + 'A' * 32
    refused(results, 'sessions: with a session id the server never made',
            send(port, call='loyaltyQuote', params=[10, 'plain'], cookie=forged, token='0' * 64), 401, 'sign_in')
    a = send(port, call='remote.hello', cookie=forged)
    made, _ = session_cookie(a)
    results.add('sessions: a session id a request chose is not taken (the sessionStrictMode)',
                a.status == 200 and made is not None and made != forged, '%s, cookie %s' % (a, made))

    refused(results, 'sessions: a wrong password', send(port, call='signIn', params=['ada', 'no']), 422, 'sign_in_failed')
    a = send(port, call='signIn', params=['ada', 'lovelace-1843'])
    cookie, raw = session_cookie(a)
    token = (a.json or {}).get('csrf')
    results.add('sessions: sign-in starts a session and gives its token',
                a.status == 200 and a.json.get('result') == 'ada' and cookie is not None
                and re.match(r'^[0-9a-f]{64}$', token or '') is not None, str(a))
    attrs = [p.strip().lower() for p in raw.split(';')[1:]]
    results.add('sessions: the cookie is HttpOnly and SameSite=Lax, and not Secure over http',
                'httponly' in attrs and 'samesite=lax' in attrs and 'secure' not in attrs, raw)
    if not cookie:
        return

    refused(results, 'sessions: signed in but without the token',
            send(port, call='loyaltyQuote', params=[10, 'plain'], cookie=cookie), 403, 'csrf')
    refused(results, 'sessions: with a wrong token',
            send(port, call='loyaltyQuote', params=[10, 'plain'], cookie=cookie, token='0' * 64), 403, 'csrf')
    refused(results, 'sessions: with the token and another session',
            send(port, call='loyaltyQuote', params=[10, 'plain'], cookie=made, token=token), 401, 'sign_in')
    a = send(port, call='loyaltyQuote', params=[10, 'plain'], cookie=cookie, token=token)
    results.add('sessions: signed in with the token',
                a.status == 200 and a.json['result'].get('customer') == 'ada' and a.json['result'].get('total') == 51.81, str(a))
    a = send(port, call='remote.hello', cookie=cookie)
    results.add('sessions: hello says who is signed in',
                a.status == 200 and a.json['result'] == {'protocol': 1, 'user': 'ada'} and a.json.get('csrf') == token, str(a))

    a = send(port, call='signOut', cookie=cookie, token=token)
    results.add('sessions: sign-out, and a new token', a.status == 200 and a.json.get('csrf') not in (None, token), str(a))
    refused(results, 'sessions: a signed-in call after sign-out',
            send(port, call='loyaltyQuote', params=[10, 'plain'], cookie=cookie, token=token), 401, 'sign_in')

    if not forwarded:
        return
    a = send(port, call='remote.hello', headers={'X-Forwarded-Proto': 'https'})
    _, raw = session_cookie(a)
    results.add('sessions: the cookie is Secure when the request came over https',
                'secure' in [p.strip().lower() for p in raw.split(';')[1:]], raw)


def check_sample(port, results, kit):
    """What the sample shows of a private back end beyond a price: a
    ladder of prices, and quotes kept on the server for whoever is
    signed in."""
    a = send(port, call='priceLadder', params=['gold'])
    steps = a.json.get('result') if a.status == 200 else None
    results.add('sample: a ladder of prices',
                isinstance(steps, list) and [s.get('quantity') for s in steps] == [1, 50, 100, 250, 500, 1000, 5000]
                and steps[3] == {'quantity': 250, 'total': 2374.24, 'each': 9.5}, str(a))
    held = [s for s in SECRETS if s.encode() in a.body]
    results.add('sample: the ladder holds nothing of the script', not held, str(held))
    refused(results, 'sample: a ladder for a finish there is not', send(port, call='priceLadder', params=['wood']),
            422, 'bad_finish')
    for name, params in (('account', []), ('saveQuote', [10, 'plain']), ('savedQuotes', []), ('forgetQuote', [1])):
        refused(results, 'sample: %s is for the signed in' % name, send(port, call=name, params=params), 401, 'sign_in')

    a = send(port, call='signIn', params=['ada', 'lovelace-1843'])
    cookie, _ = session_cookie(a)
    token = (a.json or {}).get('csrf')
    if not cookie:
        results.add('sample: sign in', False, str(a))
        return

    def signed(name, *params):
        return send(port, call=name, params=list(params), cookie=cookie, token=token)

    # (a run before this one may have left quotes: they are forgotten first)
    for old in signed('savedQuotes').json.get('result') or []:
        signed('forgetQuote', old['id'])
    a = signed('savedQuotes')
    results.add('sample: no saved quotes is an empty answer', a.status == 200 and a.json.get('result') == '', str(a))
    a = signed('saveQuote', 10, 'plain')
    saved = a.json.get('result') if a.status == 200 else None
    results.add('sample: a quote is saved at the loyalty price',
                isinstance(saved, list) and len(saved) == 1 and saved[0].get('quantity') == 10
                and saved[0].get('finish') == 'plain' and saved[0].get('total') == 51.81
                and saved[0].get('each') == 5.18 and abs(saved[0].get('when', 0) - time.time()) < 600, str(a))
    refused(results, 'sample: a quote that cannot be made is not saved', signed('saveQuote', 0, 'plain'), 422, 'bad_quantity')
    refused(results, 'sample: nor one in a finish there is not', signed('saveQuote', 10, 'x\ty\n1\t2'), 422, 'bad_finish')
    a = signed('saveQuote', 250, 'gold')
    saved = a.json.get('result') or []
    results.add('sample: the newest saved quote comes first',
                [q.get('total') for q in saved] == [2136.82, 51.81] and len({q.get('id') for q in saved}) == 2, str(a))
    a = signed('account')
    results.add('sample: the account says how many are saved',
                a.status == 200 and a.json.get('result') == {'user': 'ada', 'tier': 'Gold customer', 'discount': 10, 'saved': 2},
                str(a))

    folder = os.path.join(kit, 'private', 'saved')
    names = os.listdir(folder) if os.path.isdir(folder) else []
    results.add('sample: the quotes are one file in private/saved, named by a digest',
                len(names) == 1 and re.match(r'^[0-9a-f]{40}\.txt$', names[0]) is not None, str(names))
    if os.name == 'posix' and names:
        modes = [oct(os.stat(folder).st_mode & 0o777), oct(os.stat(os.path.join(folder, names[0])).st_mode & 0o777)]
        results.add('sample: which only the server\'s user can read', modes == ['0o700', '0o600'], str(modes))
    for path in ['/saved/', '/private/saved/', '/../private/saved/'] + ['/../private/saved/' + n for n in names]:
        a = send(port, method='GET', path=path)
        results.add('sample: GET %s gives nothing' % path, a.status in (403, 404) and b'gold' not in a.body, str(a))

    a = signed('forgetQuote', '../' + names[0] if names else '../x')
    results.add('sample: forgetting what is not there forgets nothing',
                a.status == 200 and len(a.json.get('result') or []) == 2 and os.path.isdir(folder)
                and os.listdir(folder) == names, str(a))
    a = signed('forgetQuote', saved[0].get('id') if saved else 0)
    results.add('sample: a saved quote is forgotten',
                a.status == 200 and [q.get('total') for q in a.json.get('result') or []] == [51.81], str(a))
    for n in range(21):
        a = signed('saveQuote', n + 1, 'silver')
    kept = a.json.get('result') or []
    results.add('sample: twenty saved quotes are kept and no more',
                a.status == 200 and len(kept) == 20 and kept[0].get('quantity') == 21 and kept[-1].get('quantity') == 2, str(a))
    for old in kept:
        signed('forgetQuote', old['id'])
    a = signed('savedQuotes')
    results.add('sample: with the last one forgotten the file is gone',
                a.json.get('result') == '' and os.listdir(folder) == [], '%s, %s' % (a, os.listdir(folder)))
    signed('signOut')
    refused(results, 'sample: the saved quotes are not there after sign-out', signed('savedQuotes'), 401, 'sign_in')


def check_origins(port, results):
    host = '127.0.0.1:%d' % port
    refused(results, 'origins: a page of another site',
            send(port, call='quoteFor', params=[1, 'gold'], headers={'Origin': 'https://evil.example'}), 403, 'origin_refused')
    refused(results, 'origins: a site whose name starts with ours',
            send(port, call='quoteFor', params=[1, 'gold'], headers={'Origin': 'http://%s.evil.example' % host}),
            403, 'origin_refused')
    refused(results, 'origins: the null origin',
            send(port, call='quoteFor', params=[1, 'gold'], headers={'Origin': 'null'}), 403, 'origin_refused')
    a = send(port, method='OPTIONS', headers={'Origin': 'https://evil.example', 'Access-Control-Request-Method': 'POST'})
    results.add('origins: its preflight gets no permission',
                a.status == 403 and not a.header('Access-Control-Allow-Origin'), '%s %s' % (a.status, a.headers))
    a = send(port, call='quoteFor', params=[1, 'gold'], headers={'Origin': 'http://' + host})
    results.add('origins: the same site', a.status == 200 and not a.header('Access-Control-Allow-Origin'), str(a))


def check_served_app(engine, work, results):
    """A deployment whose application script is under the document root
    must not serve, and one that lists an origin must let it in."""
    kit = remote_kit.make(os.path.join(work, 'kit-served'))
    shutil.copyfile(os.path.join(kit, 'private', 'quote-app.livecodescript'),
                    os.path.join(kit, 'site', 'quote-app.livecodescript'))
    page = os.path.join(kit, 'site', 'remote.lc')
    with open(page, encoding='utf-8') as f:
        text = f.read()
    with open(page, 'w', encoding='utf-8', newline='\n') as f:
        f.write(text.replace('remoteApp "../private/quote-app.livecodescript"', 'remoteApp "quote-app.livecodescript"'))
    with open(os.path.join(kit, 'site', 'allowed.lc'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(text.replace('remoteServe', 'remoteSetOption "allowedOrigins", "https://app.example"\nremoteServe'))
    with open(os.path.join(kit, 'site', 'hook.lc'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(text.replace('remoteApp "../private/quote-app.livecodescript"', 'remoteApp "quote-app.livecodescript"')
                .replace('remoteServe', 'remoteServeHook "quoteFor", "hook-key", "github"'))
    lines = []
    httpd = remote_kit.server(kit, engine, 0, log=lines.append)
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    port = httpd.server_address[1]
    try:
        a = send(port, call='quoteFor', params=[1, 'gold'])
        results.add('privacy: an application script under the document root is not served from',
                    a.status == 500 and a.code == 'internal', str(a))
        results.add('privacy: and the log says why', any('under the document root' in line for line in lines), str(lines[-3:]))
        said = sum(1 for line in lines if 'under the document root' in line)
        a = send(port, path='/hook.lc', body=b'{}', plain=True)
        results.add('privacy: nor is a webhook answered from one',
                    a.status == 500 and a.code == 'internal' and sum(1 for line in lines if 'under the document root' in line) > said,
                    '%s %s' % (a, lines[-2:]))
        a = send(port, method='GET', path='/quote-app.livecodescript')
        results.add('privacy: the try-out server hands out no script file', a.status == 403 and b'kMargin' not in a.body, str(a))

        a = send(port, path='/allowed.lc', call='quoteFor', params=[1, 'gold'], headers={'Origin': 'https://app.example'})
        results.add('origins: a listed origin is let in, by name',
                    a.status == 200 and a.header('Access-Control-Allow-Origin') == ['https://app.example']
                    and a.header('Access-Control-Allow-Credentials') == ['true'], '%s %s' % (a, a.headers))
        a = send(port, method='OPTIONS', path='/allowed.lc',
                 headers={'Origin': 'https://app.example', 'Access-Control-Request-Method': 'POST'})
        results.add('origins: and its preflight answered',
                    a.status == 204 and a.header('Access-Control-Allow-Origin') == ['https://app.example']
                    and 'X-Beyond-CSRF' in ''.join(a.header('Access-Control-Allow-Headers')), '%s %s' % (a.status, a.headers))
        refused(results, 'origins: an origin that is not listed stays out',
                send(port, path='/allowed.lc', call='quoteFor', params=[1, 'gold'], headers={'Origin': 'https://other.example'}),
                403, 'origin_refused')
    finally:
        httpd.shutdown()
        httpd.server_close()


def page_with(kit, name, extra, replace=None):
    """A copy of the kit's remote.lc as site/NAME, with lines added
    before remoteServe."""
    with open(os.path.join(kit, 'site', 'remote.lc'), encoding='utf-8') as f:
        text = f.read()
    for old, new in (replace or ()):
        if old not in text:
            raise remote_kit.KitError('remote.lc has no %r' % old)
        text = text.replace(old, new)
    with open(os.path.join(kit, 'site', name), 'w', encoding='utf-8', newline='\n') as f:
        f.write(text.replace('remoteServe', extra + '\nremoteServe'))


def browser_extras(kit, port, repo):
    """What the browser's test needs beside the sample: a page of the
    server that lists another site (localhost, which names this server
    and is another site to a browser), a page for that site to be, the
    web client as a module, and the page of the check whose handlers
    make links to files (repeat.lc)."""
    page_with(kit, 'cross.lc', 'remoteSetOption "allowedOrigins", "http://localhost:%d"' % port)
    repeat_extras(kit)
    with open(os.path.join(kit, 'site', 'friend.html'), 'w', encoding='utf-8', newline='\n') as f:
        f.write('<!doctype html>\n<meta charset="utf-8">\n<title>Another site</title>\n'
                '<script src="beyond-remote.js"></script>\n<p>A page of another site.</p>\n')
    shutil.copyfile(os.path.join(repo, 'tools', 'remote', 'client', 'beyond-remote.mjs'),
                    os.path.join(kit, 'site', 'beyond-remote.mjs'))


class TryOut(object):
    """A kit of its own, served by the try-out server."""

    def __init__(self, engine, work, name, repo):
        self.kit = remote_kit.make(os.path.join(work, name), repo)
        self.lines = []
        self.httpd = remote_kit.server(self.kit, engine, 0, log=self.lines.append)
        threading.Thread(target=self.httpd.serve_forever, daemon=True).start()
        self.port = self.httpd.server_address[1]

    def log_text(self):
        return '\n'.join(self.lines)

    def close(self):
        self.httpd.shutdown()
        self.httpd.server_close()


def window_wait(now, seconds, room):
    """How long to sleep so that what follows does not cross the end of
    a window of a limit: remoteLimit counts in windows of `seconds`
    that start where the clock's seconds divide by it, and a count that
    is cut by the end of one starts again at nothing. 0 when at least
    `room` seconds of this window are left; `room` is the time the
    slowest runner takes over the calls that are counted together (on
    2026-12-24 a Mac x86-64 runner took over 37 seconds for fourteen
    sign-ins, a password check each, and a ten-minute window ended
    under them: six refusals as wrong, none as too many)."""
    left = seconds - now % seconds
    return 0 if left >= room else left + 1


def clear_of_window_end(seconds, room):
    wait = window_wait(time.time(), seconds, room)
    if wait:
        time.sleep(wait)


def check_limits(engine, work, results, repo):
    t = TryOut(engine, work, 'kit-limits', repo)
    try:
        port = t.port
        # the counts are per window of time (300 and 600 seconds here):
        # do not start where one is about to end. These fourteen are
        # counted on a page whose limit is counted apart, in windows of
        # ten minutes, not five; every ten-minute end is a five-minute
        # end too
        clear_of_window_end(600, 150)
        page_with(t.kit, 'tries.lc', '', replace=(('remoteLimit "signIn", 5, 300\n', 'remoteLimit "signIn", 5, 600\n'),))
        # a sign-in that works is no try at a password: seven of them,
        # with a wrong one between, and none is refused (found by hand,
        # 2026-12-11: a user's own sign-ins shut them out)
        codes = [send(port, path='/tries.lc', call='signIn', params=['ada', 'lovelace-1843']).status for _ in range(3)]
        codes.append(send(port, path='/tries.lc', call='signIn', params=['ada', 'no']).status)
        codes += [send(port, path='/tries.lc', call='signIn', params=['ada', 'lovelace-1843']).status for _ in range(4)]
        results.add('limits: sign-ins that work are not counted as tries',
                    codes == [200, 200, 200, 422, 200, 200, 200, 200], str(codes))
        # (that one wrong try is counted: four more, then refused)
        answers = [send(port, path='/tries.lc', call='signIn', params=['ada', 'no']) for _ in range(6)]
        codes = [a.code for a in answers]
        results.add('limits: a wrong try between them stays counted',
                    codes == ['sign_in_failed'] * 4 + ['too_many'] * 2, str(codes))
        results.add('limits: the refusal speaks of tries', 'Too many tries' in str(answers[5]), str(answers[5]))
        # (the tries above took their time, a password check each: the
        # five-minute window must not end under the ones that follow)
        clear_of_window_end(300, 120)
        answers = [send(port, call='signIn', params=['ada', 'no']) for _ in range(7)]
        codes = [a.code for a in answers]
        results.add('limits: a sign-in tried five times, then refused',
                    codes == ['sign_in_failed'] * 5 + ['too_many'] * 2 and answers[5].status == 429, str(codes))
        wait = (answers[5].header('Retry-After') or [''])[0]
        results.add('limits: the refusal says when to try again', wait.isdigit() and 0 < int(wait) <= 300, repr(wait))
        a = send(port, call='signIn', params=['ada', 'lovelace-1843'])
        refused(results, 'limits: the right password is refused too while it lasts', a, 429, 'too_many')
        results.add('limits: and starts no session', not a.header('Set-Cookie'), str(a.headers))
        a = send(port, call='quoteFor', params=[1, 'gold'])
        results.add('limits: other calls go on', a.status == 200, str(a))

        rate = os.path.join(t.kit, 'private', 'state', 'rate')
        names = os.listdir(rate) if os.path.isdir(rate) else []
        results.add('limits: the counts are kept in private/state', len(names) >= 2, str(names))
        if os.name != 'nt' and names:
            modes = set(stat.S_IMODE(os.stat(os.path.join(rate, n)).st_mode) for n in names)
            results.add('limits: for the server\'s user alone',
                        modes == {0o600} and stat.S_IMODE(os.stat(rate).st_mode) == 0o700, str(modes))
        results.add('limits: under names that say no address', not any('127' in n.split('-')[0] for n in names), str(names))

        # a sign-in that works is taken out of the count, which another
        # call may be reading at that moment: the file is replaced, and
        # never cut to nothing where it is (one of twelve people who
        # signed up at once got "502", 2026-12-28: the engine that read
        # the count ended)
        if os.name != 'nt':
            clear_of_window_end(900, 30)
            page_with(t.kit, 'moved.lc', '', replace=(('remoteLimit "signIn", 5, 300\n', 'remoteLimit "signIn", 5, 900\n'),))
            codes = [send(port, path='/moved.lc', call='signIn', params=['ada', 'no']).status for _ in range(2)]
            names = [n for n in os.listdir(rate) if n.split('-')[-2:-1] == ['900']]
            results.add('limits: two wrong tries are counted in one file', codes == [422, 422] and len(names) == 1,
                        '%s %s' % (codes, names))
            if len(names) == 1:
                with open(os.path.join(rate, names[0]), 'rb') as f:
                    a = send(port, path='/moved.lc', call='signIn', params=['ada', 'lovelace-1843'])
                    held = f.read()
                with open(os.path.join(rate, names[0]), 'rb') as f:
                    now = f.read()
                results.add('limits: whoever has the count open does not see it cut when a try is taken out of it',
                            a.status == 200 and held == b'xxx' and now == b'xx', '%s %r %r' % (a, held, now))
                left = [n for n in os.listdir(rate) if n.split('-')[-2:-1] == ['900']]
                results.add('limits: and nothing is left beside it', left == names, str(left))

        page_with(t.kit, 'few.lc', 'remoteSetOption "rateLimit", "3/600"')
        codes = [send(port, path='/few.lc', call='quoteFor', params=[1, 'gold']).status for _ in range(5)]
        results.add('limits: the limit on all calls', codes == [200, 200, 200, 429, 429], str(codes))

        page_with(t.kit, 'proxy.lc', 'remoteSetOption "rateLimit", "2/600"\n'
                                      'remoteSetOption "clientAddressHeader", "X-Forwarded-For"')

        def from_address(address):
            return send(port, path='/proxy.lc', call='quoteFor', params=[1, 'gold'],
                        headers={'X-Forwarded-For': address}).status
        codes = [from_address('198.51.100.7'), from_address('198.51.100.7'), from_address('198.51.100.7'),
                 from_address('198.51.100.8'), from_address('203.0.113.1, 198.51.100.7')]
        results.add('limits: an address a proxy names is counted, the last one of a list',
                    codes == [200, 200, 429, 200, 429], str(codes))
        # an IPv6 caller has a whole network of addresses: it is counted
        # by the network (a /64), however the address is written
        codes = [from_address('2001:db8:1:2::1'), from_address('2001:db8:1:2:ffff:0:0:9'),
                 from_address('2001:0DB8:0001:0002:1:2:3:4'), from_address('2001:db8:1:2::7%eth0'),
                 from_address('2001:db8:1:3::1'), from_address('::1'), from_address('::1'), from_address('::1')]
        results.add('limits: an IPv6 address is counted by its network',
                    codes == [200, 200, 429, 429, 200, 200, 200, 429], str(codes))

        # a session cookie under a name the page chose
        page_with(t.kit, 'named.lc', 'set the sessionCookieName to "QUOTES"\nremoteSetOption "rateLimit", "0"',
                  replace=(('remoteLimit "signIn", 5, 300\n', ''),))
        a = send(port, path='/named.lc', call='signIn', params=['ada', 'lovelace-1843'])
        named = [v.split(';')[0] for v in a.header('Set-Cookie') if v.startswith('QUOTES=')]
        b = send(port, path='/named.lc', call='loyaltyQuote', params=[10, 'plain'],
                 cookie=named[0] if named else '', token=(a.json or {}).get('csrf')) if named else a
        results.add('sessions: a session cookie under a name the page chose', bool(named) and b.status == 200, '%s / %s' % (a, b))

        page_with(t.kit, 'off.lc', 'remoteSetOption "rateLimit", "0"')
        codes = set(send(port, path='/off.lc', call='quoteFor', params=[1, 'gold']).status for _ in range(8))
        results.add('limits: "0" counts nothing', codes == {200}, str(codes))
    finally:
        t.close()


USERS_APP = os.path.join(HERE, 'remote-check', 'users-app.livecodescript')
USERS_PAGE = """<?lc
set the errorMode to "stderr"
start using stack "../private/jsoncodec.livecodescript"
start using stack "../private/beyond-remote-server.livecodescript"
remoteApp "../private/users-app.livecodescript"
remoteExpose "signInAs,tryAccount,badCount,keep,kept"
remoteExpose "work,report,leave", "signedIn"
remoteSetOption "rateLimit", "0"
remoteSetOption "clientAddressHeader", "X-Forwarded-For"
%s
remoteServe
?>
"""


def check_users(engine, work, results, repo):
    """What is counted for a signed-in user, or for everyone together,
    whatever the address; and the session's new id at a sign-in and a
    sign-out."""
    t = TryOut(engine, work, 'kit-users', repo)
    try:
        port = t.port
        shutil.copyfile(USERS_APP, os.path.join(t.kit, 'private', 'users-app.livecodescript'))
        for name, extra in (('users.lc', 'remoteLimit "report", 2, 600, "user"\nremoteSetOption "userRateLimit", "7/600"'),
                            ('plain.lc', ''),
                            ('wrong.lc', 'remoteLimit "tryAccount", 2, 600, "user"'),
                            ('wrong2.lc', 'remoteLimit "report", 2, 600, "session"')):
            with open(os.path.join(t.kit, 'site', name), 'w', encoding='utf-8', newline='\n') as f:
                f.write(USERS_PAGE % extra)
        clear_of_window_end(600, 40)

        def call(name, params=None, who=None, address='198.51.100.1', page='/users.lc'):
            headers = {'X-Forwarded-For': address}
            if who and 'bearer' in who:
                headers.update({'X-Beyond-Remote-Auth': 'token', 'X-Beyond-Token': who['bearer']})
                return send(port, path=page, call=name, params=params, headers=headers)
            return send(port, path=page, call=name, params=params, headers=headers,
                        cookie=(who or {}).get('cookie'), token=(who or {}).get('csrf'))

        def sign_in(name, address='198.51.100.1', page='/users.lc'):
            a = call('signInAs', [name], address=address, page=page)
            return {'cookie': session_cookie(a)[0], 'csrf': (a.json or {}).get('csrf')}

        ada, bob = sign_in('ada'), sign_in('bob')
        codes = [call('report', who=ada).status for _ in range(2)]
        a = call('report', who=ada)
        results.add('users: a user\'s third call of a handler limited to two for each user is refused',
                    codes == [200, 200] and a.status == 429 and a.code == 'too_many'
                    and (a.header('Retry-After') or [''])[0].isdigit(), '%s %s' % (codes, a))
        a = call('report', who=ada, address='203.0.113.9')
        results.add('users: from another address too', a.status == 429, str(a))
        b = send(port, path='/users.lc', call='signInAs', params=['ada'],
                 headers={'X-Beyond-Remote-Auth': 'token', 'X-Forwarded-For': '203.0.113.10'})
        bearer = {'bearer': (b.json or {}).get('token', '')}
        a = call('report', who=bearer, address='203.0.113.10')
        results.add('users: and signed in again with a token', a.status == 429, '%s / %s' % (b, a))
        a = call('report', who=bob)
        results.add('users: another user has a count of their own', a.status == 200 and a.json['result'] == 'bob', str(a))
        a = call('report')
        refused(results, 'users: a call nobody is signed in for is refused before it is counted', a, 401, 'sign_in')
        # ada has made five signed-in calls, the refused ones among them:
        # the limit on all of a user's is seven
        codes = [call('work', who=ada).status for _ in range(4)]
        results.add('users: the limit on all of a user\'s signed-in calls', codes == [200, 200, 429, 429], str(codes))
        a = call('work', who=bob)
        results.add('users: which is each user\'s own', a.status == 200, str(a))
        # a phone that goes from the house's network to the street's keeps
        # its sign-in: no session and no token is held to an address
        c = send(port, path='/users.lc', call='signInAs', params=['bob'],
                 headers={'X-Beyond-Remote-Auth': 'token', 'X-Forwarded-For': '198.51.100.1'})
        codes = [call('work', who=bob, address='2001:db8:7::1').status,
                 call('work', who={'bearer': (c.json or {}).get('token', '')}, address='203.0.113.77').status]
        results.add('users: a sign-in holds when its caller\'s address changes, by cookie and by token', codes == [200, 200], str(codes))
        a = call('tryAccount', ['zed'], who=ada)
        results.add('users: a call anyone may make is not counted for a user', a.status == 200, str(a))
        codes = [call('work', who=sign_in('eve'), page='/plain.lc').status for _ in range(10)]
        results.add('users: nothing is counted for a user until the page asks', set(codes) == {200}, str(codes))

        codes = [call('tryAccount', ['ada'], address='198.51.100.%d' % n).code for n in range(10, 15)]
        results.add('users: the application\'s own count holds against many addresses',
                    codes == [None, None, None, 'locked', 'locked'], str(codes))
        a = call('tryAccount', ['bob'], address='198.51.100.10')
        results.add('users: and is each name\'s own', a.status == 200 and a.json['result'] == 'tried', str(a))
        a = call('badCount')
        results.add('users: a count of nothing is the script\'s error', a.status == 500 and a.code == 'internal', str(a))

        for page, words in (('/wrong.lc', 'not exposed as signedIn'), ('/wrong2.lc', 'counted for each')):
            before = len(t.lines)
            a = call('tryAccount', ['x'], page=page)
            said = '\n'.join(t.lines[before:])
            results.add('users: a page with a wrong limit serves nothing and says why (%s)' % page.strip('/'),
                        a.json is None and words in said, '%s / %s' % (a, said[-600:]))
        names = os.listdir(os.path.join(t.kit, 'private', 'state', 'rate'))
        results.add('users: the counts are under names that say no user',
                    names and not any(w in n for n in names for w in ('ada', 'bob', 'sign')), str(names))

        # a new id at sign-in
        a = call('remote.hello', page='/plain.lc')
        first = session_cookie(a)[0]
        a = call('keep', ['a cart'], who={'cookie': first}, page='/plain.lc')
        results.add('sessions: something kept before a sign-in', a.status == 200 and session_cookie(a)[0] in (None, first), '%s %s' % (a, a.headers))
        a = call('signInAs', ['ada'], who={'cookie': first}, page='/plain.lc')
        second = session_cookie(a)[0]
        cookies = [v.split(';')[0] for v in a.header('Set-Cookie')]
        results.add('sessions: a sign-in gives the session a new id',
                    a.status == 200 and second is not None and second != first and cookies[-1] == second, str(cookies))
        raw = session_cookie(a)[1]
        attrs = [x.strip().lower() for x in raw.split(';')[1:]]
        results.add('sessions: the new cookie is HttpOnly and SameSite=Lax', 'httponly' in attrs and 'samesite=lax' in attrs, raw)
        me = {'cookie': second, 'csrf': (a.json or {}).get('csrf')}
        a = call('kept', who=me, page='/plain.lc')
        results.add('sessions: what was kept came along', a.status == 200 and a.json['result'] == 'a cart', str(a))
        a = call('work', who=me, page='/plain.lc')
        results.add('sessions: signed in under the new id', a.status == 200 and a.json['result'] == 'ada', str(a))
        a = call('work', who={'cookie': first, 'csrf': me['csrf']}, page='/plain.lc')
        refused(results, 'sessions: the id from before the sign-in is nobody\'s', a, 401, 'sign_in')
        a = call('kept', who={'cookie': first}, page='/plain.lc')
        results.add('sessions: and holds nothing', a.status == 200 and not a.json.get('result'), str(a))
        folder = os.path.join(t.kit, 'private', 'state', 'sessions')
        files = os.listdir(folder) if os.path.isdir(folder) else []
        results.add('sessions: its file is gone', files and not any(first.split('=')[1] in n for n in files), str(files))
        a = call('signInAs', ['bob'], who=me, page='/plain.lc')
        third = session_cookie(a)[0]
        b = call('work', who=me, page='/plain.lc')
        results.add('sessions: signing in again as someone else ends the session before',
                    third not in (None, first, second) and b.status == 401, '%s / %s' % (third, b))
        me = {'cookie': third, 'csrf': (a.json or {}).get('csrf')}
        a = call('leave', who=me, page='/plain.lc')
        after = session_cookie(a)[0]
        b = call('work', who=me, page='/plain.lc')
        c = call('kept', who={'cookie': after}, page='/plain.lc')
        results.add('sessions: a sign-out ends the session, and nothing of it is kept',
                    a.status == 200 and after not in (None, third) and b.status == 401
                    and c.status == 200 and not c.json.get('result'), '%s / %s / %s' % (a, b, c))
        a = call('signInAs', ['ada'], page='/plain.lc')
        results.add('sessions: a sign-in that came with no cookie sets one cookie',
                    a.status == 200 and len(a.header('Set-Cookie')) == 1, str(a.header('Set-Cookie')))
    finally:
        t.close()


ACCOUNTS_APP = os.path.join(HERE, 'remote-check', 'accounts-app.livecodescript')
# (before, after: lines before and after the ones that use the library;
# then the application script's name, and lines before remoteServe)
ACCOUNTS_PAGE = """<?lc
%s
start using stack "../private/jsoncodec.livecodescript"
start using stack "../private/beyond-remote-server.livecodescript"
%s
remoteApp "../private/%s"
remoteExpose "signUp,signIn,signOut,checkOnly,triesWait,userId,userIdAsText,orderOf,manyIds,userInfo,signInAs,storeNameFor,keysFor,keepShared,sharedKeys"
remoteExpose "removeUser,forgetData,makeOld,backupAll,restoreAll,errorModeNow,setPassword"
remoteExpose "whoAmI,mine,mineKeys,mineOther,mineOtherKeys,myFile,myFileKeys,forgetMine", "signedIn"
remoteParams "myFile", "file 1000"
remoteParams "restoreAll", "file 300000", "optional boolean"
remoteSetOption "maxRequestBytes", "400000"
remoteSetOption "rateLimit", "0"
remoteSetOption "passwordRounds", 100000
remoteSetOption "clientAddressHeader", "X-Forwarded-For"
%s
remoteServe
?>
"""


def check_accounts(engine, work, results, repo):
    """What is a user's own goes with the user, and the next user of the
    name is another; the tries at one account's password, from whatever
    addresses; the errorMode a page is left with; and a token that is
    renewed while it is used."""
    t = TryOut(engine, work, 'kit-accounts', repo)
    try:
        port = t.port
        shutil.copyfile(ACCOUNTS_APP, os.path.join(t.kit, 'private', 'accounts-app.livecodescript'))
        stderr = 'set the errorMode to "stderr"'
        iis = 'put "Microsoft-IIS/10.0" into $_SERVER["SERVER_SOFTWARE"]'
        app = 'accounts-app.livecodescript'
        for name, before, after, script, extra in (
                ('a.lc', stderr, '', app, ''),
                ('three.lc', stderr, '', app, 'remoteSetOption "signInTries", "3/600"'),
                ('quick-4.lc', stderr, '', app, 'remoteSetOption "signInTries", "2/4"'),
                ('quick-15.lc', stderr, '', app, 'remoteSetOption "signInTries", "2/15"'),
                ('quick-45.lc', stderr, '', app, 'remoteSetOption "signInTries", "2/45"'),
                ('none.lc', stderr, '', app, 'remoteSetOption "signInTries", "0"'),
                ('badtries.lc', stderr, '', app, 'remoteSetOption "signInTries", "many"'),
                ('slow.lc', stderr, '', app, 'remoteSetOption "passwordRounds", 600000\n'
                                             'remoteSetOption "signInTries", "3/600"'),
                ('bare.lc', '', '', app, ''),
                ('inline.lc', '', 'set the errorMode to "inline"', app, ''),
                ('quiet.lc', 'set the errorMode to "quiet"', '', app, ''),
                ('bare-broken.lc', '', 'get 1 / 0', app, ''),
                ('inline-broken.lc', '', 'set the errorMode to "inline"\nget 1 / 0', app, ''),
                # as a page is run under IIS, which sends standard error on
                # to the browser (the engine's own variable, put by hand)
                ('iis.lc', iis + '\n' + stderr, '', app, ''),
                ('iis-bare.lc', iis, '', app, ''),
                ('iis-broken.lc', iis + '\n' + stderr, 'get 1 / 0', app, ''),
                # as $_SERVER is on Windows for /winpath.lc/more: the path the
                # web server gave, not the page's
                ('winpath.lc', stderr + '\nput $_SERVER["PATH_TRANSLATED"] & "/more" into $_SERVER["PATH_TRANSLATED"]', '', app, ''),
                ('renew.lc', stderr, '', app, 'remoteSetOption "tokenLifetime", 100\nremoteSetOption "tokenRenew", true'),
                ('norenew.lc', stderr, '', app, 'remoteSetOption "tokenLifetime", 100')):
            with open(os.path.join(t.kit, 'site', name), 'w', encoding='utf-8', newline='\n') as f:
                f.write(ACCOUNTS_PAGE % (before, after, script, extra))

        def call(name, *params, **kw):
            who = kw.get('who') or {}
            headers = {'X-Forwarded-For': kw.get('address', '198.51.100.1')}
            if 'bearer' in who:
                headers.update({'X-Beyond-Remote-Auth': 'token', 'X-Beyond-Token': who['bearer']})
                return send(port, path=kw.get('page', '/a.lc'), call=name, params=list(params), headers=headers)
            return send(port, path=kw.get('page', '/a.lc'), call=name, params=list(params), headers=headers,
                        cookie=who.get('cookie'), token=who.get('csrf'))

        def value(a):
            return (a.json or {}).get('result') if a.status == 200 else 'status %s: %s' % (a.status, a)

        def sign_in(name, password, page='/a.lc', bearer=False):
            if bearer:
                a = send(port, path=page, call='signIn', params=[name, password],
                         headers={'X-Beyond-Remote-Auth': 'token', 'X-Forwarded-For': '198.51.100.1'})
                return {'bearer': (a.json or {}).get('token')} if a.status == 200 else None
            a = call('signIn', name, password, page=page)
            cookie = session_cookie(a)[0]
            return {'cookie': cookie, 'csrf': (a.json or {}).get('csrf')} if a.status == 200 and cookie else None

        def b64(data):
            return base64.b64encode(data).decode('ascii')

        state = os.path.join(t.kit, 'private', 'state')
        store = os.path.join(state, 'store')

        def folder(name):
            """Where the store of that name is kept."""
            return os.path.join(store, hashlib.sha1(name.lower().encode('utf-8')).hexdigest())

        def own(user, ident):
            """The folders of what the check keeps as a user's own."""
            tail = '\nof\n' + user + ('\n' + ident if ident else '')
            return [folder('notes' + tail), folder('drafts' + tail), folder('remote.files\nfiles' + tail)]

        # ---- what is a user's own goes with the user
        first = value(call('signUp', 'grace', 'hopper-1906'))
        if not isinstance(first, dict):
            results.add('accounts: a user is added', False, str(first))
            return
        results.add('accounts: a new user\'s record has an id, which is not told with the rest of it',
                    re.match(r'^[a-f][0-9a-f]{15}\Z', str(first.get('id'))) is not None and isinstance(first.get('info'), dict)
                    and 'id' not in first['info'] and 'hash' not in first['info'] and first['info'].get('name') == 'grace',
                    str(first))
        results.add('accounts: remoteUserId gives it, whatever the case of the name, and nothing for no user',
                    value(call('userId', ' GRACE ')) == first['id'] and value(call('userId', 'nobody')) == ''
                    and value(call('userId', 'not a name')) == '' and value(call('userId', ['grace'])) == '',
                    str(value(call('userId', ' GRACE '))))

        # hex digits alone can be a number to JSON (12345678901234e5), and
        # a client then loses the last of them: a new id begins with a
        # letter, and one there is already is left as it is
        ids = str(value(call('manyIds', 12))).split('\n')
        results.add('accounts: a new user\'s id never reads as a number',
                    len(set(ids)) == 12 and all(re.match(r'^[a-f][0-9a-f]{15}\Z', i) for i in ids), ' '.join(ids))
        value(call('signUp', 'edsger', 'semaphore-1930'))
        record = os.path.join(folder('remote.users'), hashlib.sha1(b'edsger').hexdigest() + '.rec')
        done = record_set(engine, os.path.join(t.kit, 'private'), record, 'id', '12345678901234e5')
        edsger = sign_in('edsger', 'semaphore-1930')
        kept = [value(call('mine', 'e', 'a note', who=edsger)), value(call('mineKeys', who=edsger))] if edsger else None
        results.add('accounts: a user whose id does, from before, signs in and keeps what is theirs',
                    done and kept == ['e', 'e'] and os.path.isdir(own('edsger', '12345678901234e5')[0]), '%s %s' % (done, kept))
        got = [value(call(n, 'edsger')) for n in ('userId', 'userIdAsText', 'orderOf')]
        results.add('accounts: that id is sent as it always was, and as text by a handler that says so',
                    got == [12345678901234e5, '12345678901234e5', {'buyer': '12345678901234e5', 'total': 12}], str(got))
        value(call('removeUser', 'edsger'))
        grace = sign_in('grace', 'hopper-1906')
        value(call('signUp', 'alan', 'enigma-1912'))
        alan = sign_in('alan', 'enigma-1912')
        if not grace or not alan:
            results.add('accounts: the users sign in', False, '%s %s' % (grace, alan))
            return
        kept = [value(call('mine', 'a', 'her note', who=grace)), value(call('mineOther', 'd', 'her draft', who=grace)),
                value(call('myFile', b64(b'her file'), who=grace)), value(call('mine', 'x', 'his note', who=alan)),
                value(call('keepShared', 'k', 'everybody\'s'))]
        results.add('accounts: users keep values and files of their own', kept == ['a', 'd', 'mine', 'x', 'k'], str(kept))
        results.add('accounts: a user\'s own store is named by the user and the id of their record',
                    value(call('storeNameFor', 'notes', 'Grace')) == 'notes|of|grace|' + first['id'],
                    str(value(call('storeNameFor', 'notes', 'Grace'))))
        hers = own('grace', first['id'])
        results.add('accounts: and kept under that name', all(os.path.isdir(f) for f in hers),
                    str([os.path.isdir(f) for f in hers]))
        a = call('removeUser', 'grace')
        results.add('accounts: a removed user\'s own stores and files are removed with them',
                    value(a) == '' and not any(os.path.exists(f) for f in hers),
                    '%s %s' % (a, [os.path.exists(f) for f in hers]))
        results.add('accounts: another user\'s, and what the application keeps under a name of its own, stay',
                    value(call('mineKeys', who=alan)) == 'x' and value(call('sharedKeys')) == 'k',
                    '%s %s' % (value(call('mineKeys', who=alan)), value(call('sharedKeys'))))
        refused(results, 'accounts: the removed user is signed out', call('mineKeys', who=grace), 401, 'sign_in')
        second = value(call('signUp', 'grace', 'another-password'))
        results.add('accounts: the next user of that name is another user, with another id',
                    isinstance(second, dict) and re.match(r'^[0-9a-f]{16}$', second.get('id') or '') is not None
                    and second['id'] != first['id'], str(second))
        grace = sign_in('grace', 'another-password')
        results.add('accounts: and starts with nothing of the one before',
                    grace is not None and [value(call(n, who=grace)) for n in ('mineKeys', 'mineOtherKeys', 'myFileKeys')] == ['', '', ''],
                    str([value(call(n, who=grace)) for n in ('mineKeys', 'mineOtherKeys', 'myFileKeys')] if grace else None))
        results.add('accounts: removing a user there is not says so', value(call('removeUser', 'nobody')) == 'no_user',
                    str(value(call('removeUser', 'nobody'))))

        # a user from before records had ids keeps what was kept by
        # name alone, for as long as they are a user
        value(call('signUp', 'olga', 'old-password-1'))
        record = os.path.join(folder('remote.users'), hashlib.sha1(b'olga').hexdigest() + '.rec')
        a = call('makeOld', record.replace(os.sep, '/'))
        results.add('before ids: a record without an id, as every record was', value(a) == 'made old'
                    and value(call('userId', 'olga')) == '', '%s %s' % (a, value(call('userId', 'olga'))))
        olga = sign_in('olga', 'old-password-1')
        kept = [value(call('mine', 'o', 'kept long ago', who=olga)), value(call('myFile', b64(b'and a file'), who=olga))] if olga else None
        theirs = own('olga', '')
        results.add('before ids: such a user\'s own store is named by the user alone, as it always was',
                    kept == ['o', 'mine'] and value(call('storeNameFor', 'notes', 'olga')) == 'notes|of|olga'
                    and os.path.isdir(theirs[0]) and os.path.isdir(theirs[2]), '%s %s' % (kept, value(call('storeNameFor', 'notes', 'olga'))))
        # (as it was written before this list of the owned stores was kept)
        shutil.rmtree(folder('remote.owned'))
        results.add('before ids: what they kept is theirs still', olga is not None and value(call('mineKeys', who=olga)) == 'o'
                    and value(call('myFileKeys', who=olga)) == 'mine', str(value(call('mineKeys', who=olga)) if olga else None))
        a = call('removeUser', 'olga')
        results.add('before ids: and is removed with them', value(a) == '' and not os.path.exists(theirs[0])
                    and not os.path.exists(theirs[2]), '%s %s' % (a, [os.path.exists(f) for f in theirs]))
        # what a user removed before this version left behind (nothing
        # removed it then) is not the next user's
        value(call('signUp', 'otto', 'old-password-2'))
        record = os.path.join(folder('remote.users'), hashlib.sha1(b'otto').hexdigest() + '.rec')
        value(call('makeOld', record.replace(os.sep, '/')))
        otto = sign_in('otto', 'old-password-2')
        value(call('mine', 'left', 'left behind', who=otto)) if otto else None
        os.remove(record)
        shutil.rmtree(folder('remote.owned'))
        value(call('signUp', 'otto', 'new-password-2'))
        otto = sign_in('otto', 'new-password-2')
        results.add('before ids: what a user removed long ago left behind is not the next user\'s',
                    otto is not None and value(call('mineKeys', who=otto)) == ''
                    and os.path.isdir(folder('notes\nof\notto')), str(value(call('mineKeys', who=otto)) if otto else None))

        # a user who stays, and a name the application signs in by itself
        results.add('accounts: a user who stays can have what is their own forgotten',
                    value(call('forgetMine', who=alan)) == '' and not os.path.exists(folder('notes\nof\nalan\n%s' % value(call('userId', 'alan'))))
                    and value(call('whoAmI', who=alan)) == 'alan' and value(call('sharedKeys')) == 'k',
                    str(value(call('whoAmI', who=alan))))
        a = call('signInAs', 'Guest 7')
        guest = {'cookie': session_cookie(a)[0], 'csrf': (a.json or {}).get('csrf')}
        results.add('accounts: a name the application signs in by itself has a store by that name alone',
                    value(call('mine', 'g', 'a guest\'s', who=guest)) == 'g'
                    and value(call('storeNameFor', 'notes', 'Guest 7')) == 'notes|of|guest 7'
                    and os.path.isdir(folder('notes\nof\nguest 7')), str(value(call('storeNameFor', 'notes', 'Guest 7'))))
        results.add('accounts: which remoteForgetUserData removes too', value(call('forgetData', 'Guest 7')) is True
                    and not os.path.exists(folder('notes\nof\nguest 7')) and value(call('mineKeys', who=guest)) == '', '')
        refused(results, 'accounts: forgetting nobody\'s is the script\'s error', call('forgetData', ''), 500, 'internal')

        # a backup holds the ids, so what is put back is whose it was
        value(call('mine', 'again', 'kept for the backup', who=alan))
        alan_id = value(call('userId', 'alan'))
        a = call('backupAll')
        taken = base64.b64decode((value(a) or {}).get('base64', '')) if a.status == 200 else b''
        value(call('removeUser', 'alan'))
        gone = value(call('keysFor', 'notes', 'alan'))
        a = call('restoreAll', b64(taken), True)
        alan = sign_in('alan', 'enigma-1912')
        results.add('accounts: a removed user put back from a backup has their id and what was theirs',
                    gone == '' and a.status == 200 and value(call('userId', 'alan')) == alan_id and alan is not None
                    and value(call('mineKeys', who=alan)) == 'again', '%s / %s / %s' % (gone, a, value(call('userId', 'alan'))))
        stray = [n for f in os.listdir(store) for n in os.listdir(os.path.join(store, f)) if not re.match(r'^([0-9a-f]{40}\.rec|lock)$', n)]
        results.add('accounts: nothing but records is left in the stores', not stray, str(stray))

        # ---- the errorMode a page is left with
        results.add('errors: a page that says nothing of its errors has them sent to the log',
                    value(call('errorModeNow', page='/bare.lc')) == 'stderr', str(value(call('errorModeNow', page='/bare.lc'))))
        results.add('errors: one that asks for them on the page, after it uses the library, has them there',
                    value(call('errorModeNow', page='/inline.lc')) == 'inline', str(value(call('errorModeNow', page='/inline.lc'))))
        results.add('errors: and one that chose before it used the library keeps its choice',
                    value(call('errorModeNow', page='/quiet.lc')) == 'quiet', str(value(call('errorModeNow', page='/quiet.lc'))))
        before = len(t.lines)
        a = call('errorModeNow', page='/bare-broken.lc')
        said = '\n'.join(t.lines[before:])
        where = os.path.basename(t.kit).encode()
        results.add('errors: a page that fails before it serves shows its caller nothing of the server',
                    not (a.json or {}).get('ok') and where not in a.body and b'divide by zero' not in a.body
                    and b'bare-broken' not in a.body and b'row ' not in a.body, str(a))
        results.add('errors: and the log says what failed, and where', 'divide by zero' in said and 'bare-broken.lc' in said,
                    said[-400:])
        for page, how in (('iis.lc', 'that set "stderr"'), ('iis-bare.lc', 'that said nothing')):
            now = value(call('errorModeNow', page='/' + page))
            results.add('errors: under IIS, which sends standard error on to the browser, a page %s has them nowhere' % how,
                        now == 'quiet', str(now))
        before = len(t.lines)
        a = call('errorModeNow', page='/iis-broken.lc')
        said = '\n'.join(t.lines[before:])
        results.add('errors: and one that fails before it serves writes nothing to standard error and shows nothing',
                    not (a.json or {}).get('ok') and b'divide by zero' not in a.body and b'iis-broken' not in a.body
                    and 'divide by zero' not in said and 'ERROR:' not in said, '%s / %r' % (a, said[-300:]))
        now = value(call('errorModeNow', page='/winpath.lc'))
        results.add('pages: a page whose PATH_TRANSLATED has more after its name, as on Windows for /remote.lc/more, finds its application',
                    now == 'stderr', str(now))
        a = call('errorModeNow', page='/inline-broken.lc')
        results.add('errors: a page that asked for its errors is shown them',
                    b'divide by zero' in a.body and b'inline-broken.lc' in a.body, str(a))

        # ---- the tries at one account's password
        def timed(name, *params, **kw):
            began = time.time()
            a = call(name, *params, **kw)
            return a, time.time() - began

        # (tess's hash has the rounds a hash has until a page says
        # otherwise, so that a password that is checked takes its time)
        value(call('signUp', 'tess', 'tess-password-1', page='/slow.lc'))
        clear_of_window_end(600, 120)
        codes = [call('signIn', name, 'wrong-%d' % n, page='/three.lc', address='198.51.100.%d' % (10 + n)).code
                 for n, name in enumerate(('tess', ' TESS '))]
        results.add('tries: a wrong password is refused as it always was', codes == ['sign_in_failed', 'sign_in_failed'], str(codes))
        results.add('tries: and nobody waits yet', value(call('triesWait', 'tess', page='/three.lc')) == 0,
                    str(value(call('triesWait', 'tess', page='/three.lc'))))
        tess = sign_in('tess', 'tess-password-1', page='/three.lc')
        results.add('tries: the right password signs in', tess is not None, '')
        # the sign-in that worked was taken out of the count: there are
        # two wrong ones, and the third is the last
        a, checked = timed('signIn', 'Tess', 'wrong-3', page='/three.lc', address='203.0.113.5')
        results.add('tries: the last wrong password of the count says that it was', a.status == 422 and a.code == 'too_many_tries', str(a))
        wait = value(call('triesWait', 'tess', page='/three.lc'))
        results.add('tries: the wait is told, and is the rest of the time', isinstance(wait, int) and 0 < wait <= 600, str(wait))
        unchecked = []
        for n in range(3):
            a, took = timed('signIn', 'tess', 'tess-password-1', page='/three.lc', address='2001:db8::%d' % (n + 1))
            unchecked.append((a.code, took))
        results.add('tries: past the count the right password is refused too, from any address',
                    [c for c, _ in unchecked] == ['too_many_tries'] * 3, str(unchecked))
        results.add('tries: and no password is checked (the answer comes at once)',
                    min(took for _, took in unchecked) < checked / 2,
                    'checked %.2f s, unchecked %s' % (checked, ['%.2f' % took for _, took in unchecked]))
        results.add('tries: remoteUserCheck answers false as well',
                    value(call('checkOnly', 'tess', 'tess-password-1', page='/three.lc')) is False, '')
        results.add('tries: who was signed in stays signed in', value(call('whoAmI', who=tess, page='/three.lc')) == 'tess',
                    str(value(call('whoAmI', who=tess, page='/three.lc'))))
        results.add('tries: another account is not held up', sign_in('alan', 'enigma-1912', page='/three.lc') is not None
                    and value(call('triesWait', 'alan', page='/three.lc')) == 0, '')
        # a password set anew (by a mailed code, by an admin) is one
        # nobody has tried: its owner signs in with it at once
        a = call('setPassword', 'tess', 'tess-password-2', page='/three.lc')
        results.add('tries: a password that is set anew starts the count again',
                    value(a) == '' and value(call('triesWait', 'tess', page='/three.lc')) == 0
                    and sign_in('tess', 'tess-password-2', page='/three.lc') is not None, str(a))
        # a name there is no user of, and one that can be nobody's, are
        # counted the same: the wait tells nobody which names there are
        for label, name in (('a name there is no user of', 'nobody-here'), ('a name that can be nobody\'s', 'not a name!')):
            codes = [call('signIn', name, 'wrong', page='/three.lc').code for _ in range(4)]
            results.add('tries: %s is counted as any other' % label,
                        codes == ['sign_in_failed', 'sign_in_failed', 'too_many_tries', 'too_many_tries']
                        and value(call('triesWait', name, page='/three.lc')) > 0, str(codes))
        names = os.listdir(os.path.join(state, 'rate'))
        results.add('tries: the counts are under names that say no user',
                    names and not any(w in n for n in names for w in ('tess', 'nobody', 'tries')), str(names))

        # the count starts again when its time is over. The three tries
        # have to be answered within it: a slow machine gets more time
        for seconds in (4, 15, 45):
            una, page = 'una-%d' % seconds, '/quick-%d.lc' % seconds
            value(call('signUp', una, 'una-password-1'))
            time.sleep(seconds - time.time() % seconds + 0.05)
            began = time.time()
            codes = [call('signIn', una, 'wrong', page=page).code for _ in range(2)]
            codes.append(call('signIn', una, 'una-password-1', page=page).code)
            took = time.time() - began
            if (began + took) // seconds == began // seconds:
                break
        time.sleep(seconds - time.time() % seconds + 0.2)
        results.add('tries: when the time is over the right password signs in again',
                    codes == ['sign_in_failed', 'too_many_tries', 'too_many_tries']
                    and sign_in(una, 'una-password-1', page=page) is not None,
                    '%s, of %d seconds, the last answer after %.1f' % (codes, seconds, took))

        # until a page says otherwise: twenty in fifteen minutes
        value(call('signUp', 'vic', 'vic-password-1'))
        clear_of_window_end(900, 90)
        codes = [call('signIn', 'vic', 'wrong-%d' % n, address='198.51.100.%d' % (30 + n)).code for n in range(20)]
        results.add('tries: until a page says otherwise an account takes twenty wrong passwords in fifteen minutes',
                    codes == ['sign_in_failed'] * 19 + ['too_many_tries'], str(codes))
        wait = value(call('triesWait', 'vic'))
        results.add('tries: and then refuses the right one for the rest of them',
                    call('signIn', 'vic', 'vic-password-1').code == 'too_many_tries' and isinstance(wait, int) and 0 < wait <= 900,
                    str(wait))
        codes = [call('signIn', 'vic', 'wrong-%d' % n, page='/none.lc').code for n in range(3)]
        results.add('tries: "0" counts nothing', codes == ['sign_in_failed'] * 3
                    and sign_in('vic', 'vic-password-1', page='/none.lc') is not None
                    and value(call('triesWait', 'vic', page='/none.lc')) == 0, str(codes))
        before = len(t.lines)
        a = call('signIn', 'vic', 'vic-password-1', page='/badtries.lc')
        said = '\n'.join(t.lines[before:])
        results.add('tries: a count that is none is the page\'s error, and nobody is signed in by it',
                    a.status == 500 and a.code == 'internal' and 'the signInTries option is' in said, '%s / %s' % (a, said[-300:]))

        # ---- a token that is renewed while it is used
        tokens = os.path.join(state, 'tokens')

        def token_file(token):
            return os.path.join(tokens, hashlib.sha256(token.encode('ascii')).hexdigest())

        def until(token):
            with open(token_file(token), 'rb') as f:
                return int(f.read().split(b'\n')[0])

        def left(token, seconds):
            """The token as it will be when it has that long to run."""
            with open(token_file(token), 'rb') as f:
                rest = f.read().split(b'\n', 1)[1]
            with open(token_file(token), 'wb') as f:
                f.write(str(int(time.time()) + seconds).encode('ascii') + b'\n' + rest)

        held = sign_in('alan', 'enigma-1912', page='/renew.lc', bearer=True)
        if not held or not held.get('bearer'):
            results.add('renewal: a sign-in for a token', False, str(held))
            return
        token = held['bearer']
        made = until(token)
        results.add('renewal: a token lasts the lifetime the page gives it', 95 <= made - time.time() <= 101, str(made - time.time()))
        a = call('whoAmI', who=held, page='/renew.lc')
        results.add('renewal: with more than half of it left a token is as it was', value(a) == 'alan' and until(token) == made,
                    '%s %s' % (a, until(token) - made))
        left(token, 40)
        a = call('whoAmI', who=held, page='/norenew.lc')
        results.add('renewal: a page that does not ask renews nothing', value(a) == 'alan' and 35 <= until(token) - time.time() <= 41,
                    '%s %s' % (a, until(token) - time.time()))
        a = call('whoAmI', who=held, page='/renew.lc')
        results.add('renewal: with less than half left, a call with the token gives it a whole lifetime again',
                    value(a) == 'alan' and 95 <= until(token) - time.time() <= 101, '%s %s' % (a, until(token) - time.time()))
        with open(token_file(token), 'rb') as f:
            whole = f.read()
        results.add('renewal: the token\'s file is whole, and still names its user',
                    re.match(br'^[0-9]{10}\nalan$', whole) is not None and sorted(os.listdir(tokens)) == [os.path.basename(token_file(token))],
                    '%r %s' % (whole, os.listdir(tokens)))
        if os.name != 'nt':
            mode = stat.S_IMODE(os.stat(token_file(token)).st_mode)
            results.add('renewal: and is for the server\'s user alone', mode == 0o600, oct(mode))
        left(token, 40)
        answers = []
        threads = [threading.Thread(target=lambda: answers.append(call('whoAmI', who=held, page='/renew.lc'))) for _ in range(8)]
        for th in threads:
            th.start()
        for th in threads:
            th.join()
        with open(token_file(token), 'rb') as f:
            whole = f.read()
        results.add('renewal: eight calls at once with a token to renew are all answered, and the file is whole',
                    [value(x) for x in answers] == ['alan'] * 8 and re.match(br'^[0-9]{10}\nalan$', whole) is not None
                    and 95 <= until(token) - time.time() <= 101, '%s %r' % ([str(x)[:60] for x in answers], whole))
        left(token, -5)
        refused(results, 'renewal: a token that has run out is not renewed', call('whoAmI', who=held, page='/renew.lc'), 401, 'sign_in')
        results.add('renewal: and its file is gone', not os.path.exists(token_file(token)), str(os.listdir(tokens)))
        held = sign_in('alan', 'enigma-1912', page='/renew.lc', bearer=True)
        left(held['bearer'], 40)
        a = call('signOut', who=held, page='/renew.lc')
        results.add('renewal: a sign-out with a token to renew ends it',
                    a.status == 200 and not os.listdir(tokens) and call('whoAmI', who=held, page='/renew.lc').code == 'sign_in',
                    '%s %s' % (a, os.listdir(tokens)))
    finally:
        t.close()


BACKEND_APP = os.path.join(HERE, 'remote-check', 'backend-app.livecodescript')
BACKEND_PAGE = """<?lc
set the errorMode to "stderr"
start using stack "../private/jsoncodec.livecodescript"
start using stack "../private/beyond-remote-server.livecodescript"
remoteApp "../private/backend-app.livecodescript"
remoteExpose "keep,fetch,keysOf,allOf,forget,addTo,countUp,countUpLoose,lockAndFail,lockSoon"
remoteExpose "signUp,signIn,order,price,ping,shape,loose,whereFrom"
remoteExpose "mine,mineKeys,whoAmI,changePassword,signOut", "signedIn"
remoteExpose "listUsers,adminDo", "role:admin"
remoteExpose "staffOnly", "role:staff"
remoteParams "order", "integer 1 100000", "oneOf plain,silver,gold", "optional text 20", "optional boolean"
remoteParams "price", "number 0"
remoteParams "ping"
remoteParams "shape", "array", "any"
remoteExpose "putFile,putPicture,getFile,fileKeys,dropFile,fileSeen"
remoteExpose "myFile,myFileBack", "signedIn"
remoteParams "putFile", "text 300", "text 300", "file", "optional text 300"
remoteParams "putPicture", "file 3000 png,jpeg"
remoteParams "fileSeen", "optional file 200000"
remoteParams "myFile", "file 1000"
remoteExpose "backupAll,restoreAll", "role:admin"
remoteParams "backupAll"
remoteParams "restoreAll", "file 300000", "optional boolean"
remoteSetOption "maxRequestBytes", "400000"
remoteSetOption "rateLimit", "0"
%s
remoteServe
?>
"""


REPEAT_APP = os.path.join(HERE, 'remote-check', 'repeat-app.livecodescript')
# (the lines before remoteServe)
REPEAT_PAGE = """<?lc
set the errorMode to "stderr"
start using stack "../private/jsoncodec.livecodescript"
start using stack "../private/beyond-remote-server.livecodescript"
remoteApp "../private/repeat-app.livecodescript"
remoteExpose "publicOrder,checkedOrder,plainOrder,countOrders,slowOrder,failingOrder,brokenOrder,dyingOrder"
remoteExpose "signInOnce,signInPlain,signOutPlain,whoAmI,signUp,signIn,removeUser,bigAnswer,secretOrder"
remoteExpose "echoOnce,echo,slowEcho,keyOf,keyPlain,limited,tidy,emptyList,nothing,lockAndStop,lockAgain"
remoteExpose "pictureLink,pageLink,soundLink"
remoteExpose "placeOrder,forgetMe,needsUser", "signedIn"
remoteOnce "placeOrder,publicOrder,checkedOrder,slowOrder,failingOrder,brokenOrder,dyingOrder"
remoteOnce "signInOnce,bigAnswer,secretOrder,echoOnce,keyOf"
remoteParams "checkedOrder", "integer 1 10"
remoteLimit "limited", 3, 600
remoteSetOption "maxRequestBytes", "400000"
remoteSetOption "rateLimit", "0"
remoteSetOption "passwordRounds", 100000
remoteSetOption "clientAddressHeader", "X-Forwarded-For"
%s
remoteServe
?>
"""


def repeat_extras(kit):
    """What the clients' tests of calls sent again and of several calls
    in one request need beside the sample: the application that counts
    how often its handlers ran, and a page for it."""
    shutil.copyfile(REPEAT_APP, os.path.join(kit, 'private', 'repeat-app.livecodescript'))
    with open(os.path.join(kit, 'site', 'repeat.lc'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(REPEAT_PAGE % '')
    upload_extras(kit)


def check_repeat(engine, work, results, repo):
    """Calls that are run once for a key however often they arrive
    (remoteOnce), and several calls in one request."""
    t = TryOut(engine, work, 'kit-repeat', repo)
    try:
        port = t.port
        kit = t.kit
        private = os.path.join(kit, 'private')
        shutil.copyfile(REPEAT_APP, os.path.join(private, 'repeat-app.livecodescript'))
        remote_kit.set_secret(kit, 'payments', 'the-key-of-the-check-0123456789')
        audit = os.path.join(work, 'repeat-audit.txt')
        under_a_file = os.path.join(kit, 'site', 'remote.lc', 'state').replace('\\', '/')
        for name, extra in (
                ('r.lc', ''),
                ('hour.lc', 'remoteSetOption "onceLifetime", 3600'),
                ('brief.lc', 'remoteSetOption "onceLifetime", 5'),
                ('nostate.lc', 'remoteSetOption "statePath", "%s"' % under_a_file),
                ('one.lc', 'remoteSetOption "batchCalls", 0'),
                ('two.lc', 'remoteSetOption "batchCalls", 2'),
                ('many.lc', 'remoteSetOption "batchCalls", 999'),
                ('odd.lc', 'remoteSetOption "batchCalls", "several"'),
                ('limit.lc', 'remoteSetOption "rateLimit", "5/600"'),
                ('audit.lc', 'remoteSetOption "auditFile", "%s"' % audit.replace('\\', '/'))):
            with open(os.path.join(kit, 'site', name), 'w', encoding='utf-8', newline='\n') as f:
                f.write(REPEAT_PAGE % extra)
        once = os.path.join(private, 'state', 'once')

        def post(request, page='/r.lc', who=None, address='198.51.100.7', headers=None):
            who = who or {}
            h = {'X-Forwarded-For': address}
            h.update(headers or {})
            body = json.dumps(dict({'v': 1}, **request)).encode('utf-8')
            if 'bearer' in who:
                h.update({'X-Beyond-Remote-Auth': 'token', 'X-Beyond-Token': who['bearer']})
                return send(port, path=page, body=body, headers=h)
            return send(port, path=page, body=body, headers=h, cookie=who.get('cookie'), token=who.get('csrf'))

        def call(name, *params, **kw):
            request = {'call': name, 'params': list(params)}
            if 'once' in kw:
                request['once'] = kw.pop('once')
            return post(request, **kw)

        def calls(*entries, **kw):
            return post({'calls': [dict({'call': e[0], 'params': list(e[1:])}) if isinstance(e, tuple) else e
                                   for e in entries]}, **kw)

        def result(a):
            return (a.json or {}).get('result') if a.status == 200 else 'status %s: %s' % (a.status, a)

        def again(a):
            return (a.json or {}).get('again') is True

        def count():
            return result(call('countOrders'))

        def answers(a):
            """What a request of several calls was answered: for each
            call its result, or its error's status and code."""
            if a.status != 200 or not isinstance((a.json or {}).get('results'), list):
                return 'status %s: %s' % (a.status, a)
            return [r.get('result') if r.get('ok') is True else (r.get('error') or {}).get('status', 0) * 1000
                    and '%s %s' % (r['error']['status'], r['error'].get('code')) for r in a.json['results']]

        def sign_in(name, bearer=False, how='signInPlain', *more):
            if bearer:
                a = post({'call': how, 'params': [name] + list(more)}, headers={'X-Beyond-Remote-Auth': 'token'})
                return {'bearer': (a.json or {}).get('token')} if a.status == 200 else {}
            a = call(how, name, *more)
            cookie = session_cookie(a)[0]
            return {'cookie': cookie, 'csrf': (a.json or {}).get('csrf')} if a.status == 200 and cookie else {}

        def key(tail):
            return ('check-key-0000-' + tail)[:128]

        def records():
            return sorted(n for n in os.listdir(once) if re.match(r'^[0-9a-f]{64}$', n)) if os.path.isdir(once) else []

        def claims():
            return sorted(n for n in os.listdir(once) if n.endswith('.run')) if os.path.isdir(once) else []

        def record_of(a_key, user=''):
            return os.path.join(once, hashlib.sha256((user + '\n' + a_key).encode('utf-8')).hexdigest())

        def age(path, seconds):
            when = time.time() - seconds
            os.utime(path, (when, when))

        def set_until(path, when):
            with open(path, 'rb') as f:
                lines = f.read().split(b'\n')
            lines[1] = str(int(when)).encode('ascii')
            with open(path, 'wb') as f:
                f.write(b'\n'.join(lines))

        # ---- a key: the handler runs for the first call, and the rest are answered from it
        results.add('repeat: no call with a key has come, and nothing is kept', count() == 0 and not os.path.isdir(once), str(count()))
        first = call('publicOrder', 'tea', once=key('a'))
        made = result(first)
        results.add('repeat: the first call with a key runs the handler',
                    isinstance(made, dict) and made.get('what') == 'tea' and not again(first) and count() == 1, str(first))
        second = call('publicOrder', 'tea', once=key('a'))
        results.add('repeat: the second is answered with what the first was, said to be so, and nothing is run',
                    result(second) == made and again(second) and second.json.get('ok') is True and count() == 1, str(second))
        third = call('publicOrder', 'tea', once=key('a'))
        results.add('repeat: and the third', result(third) == made and again(third) and count() == 1, str(third))
        refused(results, 'repeat: the key with other parameters is refused', call('publicOrder', 'coffee', once=key('a')), 422, 'once_mismatch')
        refused(results, 'repeat: and with another call', call('echoOnce', 'tea', once=key('a')), 422, 'once_mismatch')
        results.add('repeat: neither ran anything', count() == 1, str(count()))
        other = call('publicOrder', 'tea', once=key('b'))
        results.add('repeat: another key is another call', result(other) != made and not again(other) and count() == 2, str(other))
        call('publicOrder', 'tea')
        call('publicOrder', 'tea')
        results.add('repeat: a call without a key runs every time', count() == 4, str(count()))
        base = count()
        for bad in (key('a'), 5, 'short', ['a list']):
            call('plainOrder', 'milk', once=bad)
        results.add('repeat: a handler the page did not name runs every time, whatever comes as a key', count() == base + 4, str(count()))
        base = count()
        for what, bad in (('too short', 'fifteen-chars-x'), ('too long', 'k' * 129), ('other characters', 'a key with spaces in it'),
                          ('a number', 1234567890123456789), ('a list', ['0123456789abcdef']), ('true', True), ('empty', '')):
            refused(results, 'repeat: a key that is %s is refused' % what, call('publicOrder', 'tea', once=bad), 400, 'bad_request')
        results.add('repeat: and nothing ran for them', count() == base, str(count()))
        nulled = call('publicOrder', 'tea', once=None)
        results.add('repeat: a key of null is no key', result(nulled) != made and not again(nulled) and count() == base + 1, str(nulled))
        longest = call('publicOrder', 'tea', once='K' * 128)
        results.add('repeat: the longest key and the shortest are taken',
                    again(call('publicOrder', 'tea', once='K' * 128)) and not again(longest)
                    and not again(call('publicOrder', 'tea', once='sixteen-chars-xy')) and again(call('publicOrder', 'tea', once='sixteen-chars-xy')),
                    str(longest))
        mixed = call('echoOnce', {'b': [1, 2, {'x': 'y'}], 'a': 'one'}, once=key('order'))
        results.add('repeat: a dictionary written in another order is the same call',
                    again(post({'once': key('order'), 'params': [{'a': 'one', 'b': [1, 2, {'x': 'y'}]}], 'call': 'echoOnce'}))
                    and result(mixed)['value'] == {'b': [1, 2, {'x': 'y'}], 'a': 'one'}, str(mixed))
        refused(results, 'repeat: a list in another order is not', call('echoOnce', {'b': [2, 1, {'x': 'y'}], 'a': 'one'}, once=key('order')),
                422, 'once_mismatch')
        refused(results, 'repeat: nor one parameter more', call('echoOnce', {'b': [1, 2, {'x': 'y'}], 'a': 'one'}, '', once=key('order')),
                422, 'once_mismatch')
        results.add("repeat: a handler's name is the same in other letters",
                    again(call('ECHOONCE', {'b': [1, 2, {'x': 'y'}], 'a': 'one'}, once=key('order'))), '')

        # ---- what is kept, and where
        names = os.listdir(once)
        text = b''.join(open(os.path.join(once, n), 'rb').read() for n in records())
        results.add('repeat: the records are named by digests, and none holds a key',
                    names and all(re.match(r'^[0-9a-f]{64}$', n) for n in names) and b'check-key' not in text
                    and os.path.isfile(record_of(key('a'))), str(names)[:300])
        results.add('repeat: nothing is left of a call that was answered but its record', not claims()
                    and not [n for n in names if n.endswith('.tmp')], str(names)[:300])
        if os.name != 'nt':
            modes = set(stat.S_IMODE(os.stat(os.path.join(once, n)).st_mode) for n in names)
            results.add("repeat: the records are their owner's alone", modes == {0o600}
                        and stat.S_IMODE(os.stat(once).st_mode) == 0o700, str(modes))
        head = open(record_of(key('a')), 'rb').read().split(b'\n')
        results.add('repeat: a record says when its time is over: a day on',
                    head[0] == b'beyond-remote-once 1' and abs(int(head[1]) - time.time() - 86400) < 120 and head[4] == b'200', str(head[:5]))
        for page, seconds in (('/hour.lc', 3600), ('/brief.lc', 60)):
            call('publicOrder', 'tea', once=key(page[1:-3]), page=page)
            head = open(record_of(key(page[1:-3])), 'rb').read().split(b'\n')
            results.add('repeat: or the seconds the page says (%s), never under a minute' % page,
                        abs(int(head[1]) - time.time() - seconds) < 30, str(head[:2]))

        # ---- the handler's own key
        mine = result(call('keyOf', once=key('mine')))
        results.add('repeat: a handler is given a text for the key, the same when the call comes again',
                    isinstance(mine, str) and re.match(r'^[0-9a-f]{64}$', mine) and result(call('keyOf', once=key('mine'))) == mine
                    and 'check-key' not in mine, str(mine))
        results.add('repeat: and none for a call without a key, or a handler the page did not name',
                    result(call('keyOf')) == '' and result(call('keyPlain', once=key('mine'))) == '', '')

        # ---- whatever the handler answered is the answer
        base = count()
        failed = call('failingOrder', 'cake', once=key('fail'))
        refused(results, 'repeat: a refusal of the application is an answer', failed, 422, 'sold_out')
        failed_again = call('failingOrder', 'cake', once=key('fail'))
        refused(results, 'repeat: and is given again', failed_again, 422, 'sold_out')
        results.add('repeat: said to be given again, the handler run once',
                    again(failed_again) and not again(failed) and failed_again.json['error']['message'] == failed.json['error']['message']
                    and count() == base + 1, str(failed_again))
        broken = call('brokenOrder', 'pie', once=key('broken'))
        broken_again = call('brokenOrder', 'pie', once=key('broken'))
        refused(results, 'repeat: an error of the handler is an answer too', broken, 500, 'internal')
        results.add('repeat: given again with the reference of the one time it ran',
                    broken_again.status == 500 and again(broken_again) and broken_again.json['error'].get('ref')
                    and broken_again.json['error'].get('ref') == broken.json['error'].get('ref') and count() == base + 2
                    and t.log_text().count('call brokenOrder') == 1, str(broken_again))
        in_body = call('failingOrder', 'cake', once=key('fail'), headers={'X-Beyond-Remote-Errors': 'body'})
        results.add('repeat: a kept refusal goes out as status 200 to a client that asks for that',
                    in_body.status == 200 and in_body.code == 'sold_out' and in_body.json['error']['status'] == 422, str(in_body))

        # ---- calls refused before the handler keep nothing
        base = count()
        refused(results, 'repeat: a call refused for its sign-in', call('placeOrder', 'tea', 1, once=key('gate')), 401, 'sign_in')
        refused(results, 'repeat: and one refused for its parameters', call('checkedOrder', 99, once=key('gate2')), 422, 'bad_params')
        ada = sign_in('ada')
        results.add('repeat: keep nothing: the key runs the call that is let through',
                    not again(call('placeOrder', 'tea', 1, once=key('gate'), who=ada)) and not again(call('checkedOrder', 9, once=key('gate2')))
                    and count() == base + 2, str(count() - base))

        # ---- a key is its user's
        base = count()
        bob = sign_in('bob')
        token_cy = sign_in('cy', bearer=True)
        a1 = call('placeOrder', 'tea', 1, once=key('shared'), who=ada)
        b1 = call('placeOrder', 'tea', 1, once=key('shared'), who=bob)
        c1 = call('placeOrder', 'tea', 1, once=key('shared'), who=token_cy)
        p1 = call('publicOrder', 'tea 1', once=key('shared'))
        results.add('repeat: the same key from three users and from nobody is four calls',
                    [result(x).get('user') if isinstance(result(x), dict) else x.status for x in (a1, b1, c1, p1)] == ['ada', 'bob', 'cy', '']
                    and count() == base + 4 and len(set(result(x)['key'] for x in (a1, b1, c1, p1))) == 4, '%s %s %s %s' % (a1, b1, c1, p1))
        a2 = call('placeOrder', 'tea', 1, once=key('shared'), who=ada)
        c2 = call('placeOrder', 'tea', 1, once=key('shared'), who=token_cy)
        results.add('repeat: each is given their own answer again, by cookie and by token',
                    result(a2) == result(a1) and again(a2) and result(c2) == result(c1) and again(c2) and count() == base + 4
                    and os.path.isfile(record_of(key('shared'), 'ada')), '%s %s' % (a2, c2))
        results.add('repeat: an answer given again to a session carries its token like any',
                    a2.json.get('csrf') == ada['csrf'] and 'token' not in c2.json, str(a2))

        # ---- answers that are not kept
        base = count()
        dee = call('signInOnce', 'dee', once=key('dee'))
        dee_again = call('signInOnce', 'dee', once=key('dee'))
        refused(results, 'repeat: a sign-in is not answered a second time from the first', dee_again, 409, 'once_done')
        results.add('repeat: and signs nobody in the second time',
                    result(dee) == 'dee' and session_cookie(dee)[0] and not session_cookie(dee_again)[0] and 'csrf' not in dee_again.json, str(dee_again))
        token_dee = post({'call': 'signInOnce', 'params': ['dee'], 'once': key('dee-t')}, headers={'X-Beyond-Remote-Auth': 'token'})
        token_again = post({'call': 'signInOnce', 'params': ['dee'], 'once': key('dee-t')}, headers={'X-Beyond-Remote-Auth': 'token'})
        results.add('repeat: nor is a sign-in token given twice, or kept in the record',
                    re.match(r'^[0-9a-f]{64}$', token_dee.json.get('token', '')) and token_again.code == 'once_done' and 'token' not in token_again.json
                    and token_dee.json['token'].encode('ascii') not in open(record_of(key('dee-t'))).read().encode('ascii'), str(token_again))
        big = call('bigAnswer', 300000, once=key('big'))
        refused(results, 'repeat: an answer longer than is kept is not given again', call('bigAnswer', 300000, once=key('big')), 409, 'once_done')
        kept = call('bigAnswer', 200000, once=key('big2'))
        results.add('repeat: one within it is, and the handler ran once for each',
                    len(result(big)) == 300000 and result(call('bigAnswer', 200000, once=key('big2'))) == result(kept)
                    and os.path.getsize(record_of(key('big'))) < 400 and count() == base + 2, str(count() - base))
        leaked = call('secretOrder', once=key('secret'))
        leaked_again = call('secretOrder', once=key('secret'))
        everything = b''.join(open(os.path.join(once, n), 'rb').read() for n in records())
        refused(results, 'repeat: an answer that holds a secret is not sent', leaked, 500, 'internal')
        results.add('repeat: nor kept: the second call is told what the first was, and the handler ran once',
                    leaked_again.status == 500 and again(leaked_again) and leaked_again.json['error'].get('ref') == leaked.json['error'].get('ref')
                    and b'the-key-of-the-check' not in everything and b'the-key-of-the-check' not in leaked.body + leaked_again.body
                    and count() == base + 3, str(leaked_again))

        # ---- two at once
        base = count()
        slow = {}

        def slowly(name, seconds, a_key):
            slow[name] = call('slowOrder', seconds, once=a_key)

        runner = threading.Thread(target=slowly, args=('first', 2, key('slow')))
        runner.start()
        time.sleep(0.7)
        began = time.time()
        waited = call('slowOrder', 2, once=key('slow'))
        took = time.time() - began
        runner.join()
        results.add('repeat: a second call that comes while the first runs waits for its answer',
                    result(waited) == result(slow['first']) and again(waited) and not again(slow['first']) and count() == base + 1
                    and took < 6, '%.1fs %s' % (took, waited))
        runner = threading.Thread(target=slowly, args=('long', 11, key('slower')))
        runner.start()
        time.sleep(0.7)
        began = time.time()
        told = call('slowOrder', 11, once=key('slower'))
        took = time.time() - began
        refused(results, 'repeat: one that would wait too long is told the call is being worked on', told, 409, 'once_running')
        results.add('repeat: after eight seconds, with when to ask again, while the claim stands',
                    7 < took < 10.5 and told.header('Retry-After') == ['2'] and len(claims()) == 1, '%.1fs %s %s' % (took, told.headers, claims()))
        runner.join()
        after = call('slowOrder', 11, once=key('slower'))
        results.add('repeat: and is answered once the first has ended, the handler run once',
                    result(after) == result(slow['long']) and again(after) and count() == base + 2 and not claims(), str(after))
        together = []

        def one_of_many():
            together.append(call('publicOrder', 'rush', once=key('rush')))

        base = count()
        threads = [threading.Thread(target=one_of_many) for _ in range(8)]
        for th in threads:
            th.start()
        for th in threads:
            th.join()
        results.add('repeat: eight calls with one key at the same moment run the handler once',
                    count() == base + 1 and len(set(json.dumps(result(a), sort_keys=True) for a in together)) == 1
                    and sum(1 for a in together if not again(a)) == 1 and all(a.status == 200 for a in together) and not claims(),
                    '%s ran, %s' % (count() - base, [str(a)[:60] for a in together]))

        # ---- a call that never answered
        base = count()
        died = None
        try:
            died = call('dyingOrder', 'last', once=key('died'))
        except (http.client.HTTPException, OSError) as e:
            died = e
        results.add('repeat: a request that dies under its handler leaves its claim',
                    not (isinstance(died, Answer) and died.status == 200) and count() == base + 1 and len(claims()) == 1
                    and not os.path.exists(record_of(key('died'))), '%s %s' % (died, claims()))
        claim = record_of(key('died')) + '.run'
        age(claim, 400)
        unfinished = call('dyingOrder', 'last', once=key('died'))
        refused(results, 'repeat: the key runs nothing again: whether the call was carried out is not known', unfinished, 409, 'once_unfinished')
        refused(results, 'repeat: whatever comes with it', call('publicOrder', 'other', once=key('died')), 409, 'once_unfinished')
        results.add('repeat: and nothing ran', count() == base + 1 and os.path.isdir(claim), str(count() - base))
        age(claim, 2 * 86400)
        anew = call('publicOrder', 'other', once=key('died'))
        results.add('repeat: until the time of the key is over, when it is a new key',
                    isinstance(result(anew), dict) and not again(anew) and count() == base + 2 and not claims()
                    and again(call('publicOrder', 'other', once=key('died'))), str(anew))

        # ---- a record's time
        base = count()
        old = call('publicOrder', 'aged', once=key('aged'))
        set_until(record_of(key('aged')), time.time() - 5)
        new = call('publicOrder', 'aged', once=key('aged'))
        results.add('repeat: a record past its time is none: the call runs, and is kept anew',
                    result(new) != result(old) and not again(new) and count() == base + 2
                    and result(call('publicOrder', 'aged', once=key('aged'))) == result(new), str(new))
        set_until(record_of(key('aged')), time.time() - 5)
        results.add('repeat: with other parameters too', not again(call('publicOrder', 'aged otherwise', once=key('aged'))) and count() == base + 3, '')
        with open(record_of(key('aged')), 'wb') as f:
            f.write(b'half a rec')
        refused(results, 'repeat: a record that cannot be read runs nothing', call('publicOrder', 'aged otherwise', once=key('aged')),
                409, 'once_unfinished')
        results.add('repeat: and is written of in the log', "a key's record cannot be read" in t.log_text() and count() == base + 3, '')
        os.remove(record_of(key('aged')))

        # ---- clearing away
        call('publicOrder', 'sweep', once=key('sweep-old'))
        call('publicOrder', 'sweep', once=key('sweep-new'))
        call('publicOrder', 'sweep', once=key('sweep-long'))
        set_until(record_of(key('sweep-old')), time.time() - 5)
        age(record_of(key('sweep-old')), 2 * 86400)
        age(record_of(key('sweep-long')), 2 * 86400)        # (kept under a longer time than the page's now)
        set_until(record_of(key('sweep-long')), time.time() + 20 * 86400)
        age(record_of(key('sweep-long')), 2 * 86400)
        stale, fresh, left = (os.path.join(once, n) for n in ('a' * 64 + '.run', 'b' * 64 + '.run', 'c' * 64 + '.tmp'))
        os.mkdir(stale)
        os.mkdir(fresh)
        age(stale, 2 * 86400)
        with open(left, 'wb') as f:
            f.write(b'half')
        age(left, 2 * 86400)
        before = len(records())
        call('tidy')
        results.add('repeat: remoteTidy clears the records and the claims whose time is over, and no others',
                    not os.path.exists(record_of(key('sweep-old'))) and os.path.isfile(record_of(key('sweep-new')))
                    and os.path.isfile(record_of(key('sweep-long'))) and not os.path.exists(stale) and os.path.isdir(fresh)
                    and not os.path.exists(left) and len(records()) == before - 1, str(os.listdir(once))[:400])
        os.rmdir(fresh)

        # ---- what was kept of a user's calls goes with the user
        result(call('signUp', 'erin', 'a-long-password-1'))
        erin = sign_in('erin', False, 'signIn', 'a-long-password-1')
        call('placeOrder', 'hers', 1, once=key('erin-1'), who=erin)
        call('placeOrder', 'hers', 2, once=key('erin-2'), who=erin)
        fay = sign_in('Fay')
        call('placeOrder', 'hers', 1, once=key('fay-1'), who=fay)
        there = [os.path.isfile(record_of(key(k), u)) for k, u in (('erin-1', 'erin'), ('erin-2', 'erin'), ('fay-1', 'Fay'), ('shared', 'ada'))]
        call('removeUser', 'ERIN')
        gone = [os.path.isfile(record_of(key(k), u)) for k, u in (('erin-1', 'erin'), ('erin-2', 'erin'), ('fay-1', 'Fay'), ('shared', 'ada'))]
        results.add("repeat: a removed user's kept answers go with them, and nobody else's",
                    there == [True] * 4 and gone == [False, False, True, True], '%s %s' % (there, gone))
        call('forgetMe', who=fay)
        results.add('repeat: remoteForgetUserData takes them for a user who stays',
                    not os.path.exists(record_of(key('fay-1'), 'Fay')) and os.path.isfile(record_of(key('shared'), 'ada')), '')

        # ---- where nothing can be kept, nothing is run
        base = count()
        nowhere = call('publicOrder', 'tea', once=key('nowhere'), page='/nostate.lc')
        refused(results, 'repeat: with no state folder a call with a key is refused', nowhere, 500, 'internal')
        results.add('repeat: unrun, with the reason in the log',
                    count() == base and 'a call with a key, and no state folder' in t.log_text(), '')
        refused(results, 'repeat: one whose handler keeps nothing too', call('keyOf', once=key('nowhere-2'), page='/nostate.lc'), 500, 'internal')
        results.add('repeat: while calls without a key are answered there as before',
                    result(call('keyOf', page='/nostate.lc')) == '' and result(call('echo', 'still', page='/nostate.lc')) == 'still', '')

        # ---- several calls in one request
        base = count()
        several = calls(('echo', 'one'), ('publicOrder', 'in a batch'), ('countOrders',), ('echo', {'a': [1, 2]}))
        got = answers(several)
        results.add('repeat: several calls in one request are answered in their order',
                    isinstance(got, list) and len(got) == 4 and got[0] == 'one' and got[1]['what'] == 'in a batch' and got[2] == base + 1
                    and got[3] == {'a': [1, 2]} and several.json.get('ok') is True and several.json.get('v') == 1, str(several))
        results.add('repeat: each answer is what the call would have been answered alone',
                    several.json['results'][0] == call('echo', 'one').json and several.json['results'][3] == call('echo', {'a': [1, 2]}).json,
                    str(several.json['results'][0]))
        mixed = calls(('echo', 1), ('failingOrder', 'buns'), ('noSuchCall',), ('needsUser',), ('brokenOrder', 'x'), ('checkedOrder', 99),
                      ('echo', 2))
        results.add('repeat: a call that is refused or fails holds up none of the others',
                    answers(mixed) == [1, '422 sold_out', '404 no_such_call', '401 sign_in', '500 internal', '422 bad_params', 2]
                    and mixed.json['results'][4]['error'].get('ref'), str(answers(mixed)))
        in_body = calls(('echo', 1), ('noSuchCall',), headers={'X-Beyond-Remote-Errors': 'body'})
        results.add('repeat: the same for a client that asks for errors in the body', answers(in_body) == [1, '404 no_such_call'], str(in_body))
        base = count()
        for what, request in (('more calls than ten', {'calls': [{'call': 'publicOrder', 'params': ['x']}] * 11}),
                              ('no call', {'calls': []}),
                              ('a call that is no dictionary', {'calls': [{'call': 'publicOrder', 'params': ['x']}, 'publicOrder']}),
                              ('a call with no name', {'calls': [{'call': 'publicOrder', 'params': ['x']}, {'params': ['x']}]}),
                              ('a call whose name is a number', {'calls': [{'call': 'publicOrder', 'params': ['x']}, {'call': 7}]}),
                              ('a dictionary of calls', {'calls': {'a': {'call': 'publicOrder'}}})):
            refused(results, 'repeat: a request with %s is refused whole' % what, post(request), 400, 'bad_request')
        results.add('repeat: and nothing of them is run', count() == base, str(count() - base))
        results.add('repeat: ten calls are taken', answers(calls(*[('echo', n) for n in range(10)])) == list(range(10)), '')
        single = post({'call': 'echo', 'params': ['the one'], 'calls': [{'call': 'publicOrder', 'params': ['x']}]})
        results.add('repeat: a request with "call" is one call, as it was, whatever else it has',
                    result(single) == 'the one' and 'results' not in single.json and count() == base, str(single))
        refused(results, 'repeat: a page can take one call a request, as before', calls(('echo', 1), page='/one.lc'), 400, 'bad_request')
        results.add('repeat: said in the words of before', calls(('echo', 1), page='/one.lc').json['error']['message'] == 'The request is not a call.', '')
        refused(results, 'repeat: or fewer than ten', calls(('echo', 1), ('echo', 2), ('echo', 3), page='/two.lc'), 400, 'bad_request')
        results.add('repeat: or more, fifty at most',
                    answers(calls(('echo', 1), ('echo', 2), page='/two.lc')) == [1, 2]
                    and answers(calls(*[('echo', n) for n in range(50)], page='/many.lc')) == list(range(50))
                    and calls(*[('echo', n) for n in range(51)], page='/many.lc').code == 'bad_request'
                    and answers(calls(*[('echo', n) for n in range(10)], page='/odd.lc')) == list(range(10))
                    and calls(*[('echo', n) for n in range(11)], page='/odd.lc').code == 'bad_request', '')

        # who is calling, for each
        gus = sign_in('gus')
        results.add('repeat: each call is asked for its sign-in',
                    answers(calls(('needsUser',), ('whoAmI',), who=gus)) == ['for gus', 'gus']
                    and answers(calls(('needsUser',), ('whoAmI',), who={'cookie': gus['cookie'], 'csrf': 'not-it'})) == ['403 csrf', 'gus']
                    and answers(calls(('needsUser',), ('whoAmI',))) == ['401 sign_in', ''], '')
        token_gus = sign_in('gus', bearer=True)
        results.add('repeat: by token too', answers(calls(('needsUser',), ('whoAmI',), who=token_gus)) == ['for gus', 'gus'], '')
        hello = calls(('remote.hello',), ('echo', 1), who=token_gus)
        results.add('repeat: the hello is a call among them', answers(hello) == [{'protocol': 1, 'user': 'gus'}, 1], str(hello))

        # a sign-in ends the request
        signing = calls(('echo', 'before'), ('signInPlain', 'hal'), ('whoAmI',), ('publicOrder', 'after'))
        cookie = session_cookie(signing)[0]
        base_after = count()
        results.add('repeat: after a call that signs someone in the rest are not run',
                    answers(signing) == ['before', 'hal', '409 not_run', '409 not_run'] and cookie and signing.json.get('csrf'), str(signing))
        hal = {'cookie': cookie, 'csrf': signing.json.get('csrf')}
        results.add('repeat: and the session it leaves is the signed-in one', result(call('needsUser', who=hal)) == 'for hal', '')
        leaving = calls(('needsUser',), ('signOutPlain',), ('needsUser',), who=hal)
        results.add('repeat: the same after a sign-out', answers(leaving) == ['for hal', True, '409 not_run']
                    and call('needsUser', who=hal).code == 'sign_in', str(leaving))
        by_token = post({'calls': [{'call': 'signInPlain', 'params': ['ivy']}, {'call': 'whoAmI'}]}, headers={'X-Beyond-Remote-Auth': 'token'})
        results.add('repeat: a sign-in for a token gives it with the answer to the whole request',
                    answers(by_token) == ['ivy', '409 not_run'] and re.match(r'^[0-9a-f]{64}$', by_token.json.get('token', ''))
                    and 'token' not in by_token.json['results'][0]
                    and result(call('needsUser', who={'bearer': by_token.json.get('token')})) == 'for ivy', str(by_token))

        # the limits count each call
        clear_of_window_end(600, 30)
        got = answers(calls(*[('limited',)] * 5, address='198.51.100.50'))
        results.add('repeat: each call is counted against its handler\'s limit',
                    got == ['counted'] * 3 + ['429 too_many'] * 2, str(got))
        first = answers(calls(*[('echo', n) for n in range(4)], page='/limit.lc', address='198.51.100.51'))
        second = answers(calls(*[('echo', n) for n in range(3)], page='/limit.lc', address='198.51.100.51'))
        third = call('echo', 1, page='/limit.lc', address='198.51.100.51')
        results.add('repeat: and against the limit on all calls',
                    first == [0, 1, 2, 3] and second == [0, '429 too_many', '429 too_many'] and third.status == 429, '%s %s %s' % (first, second, third))

        # keys among several calls
        base = count()
        twice = post({'calls': [{'call': 'publicOrder', 'params': ['pair'], 'once': key('pair')},
                                {'call': 'publicOrder', 'params': ['pair'], 'once': key('pair')},
                                {'call': 'publicOrder', 'params': ['other'], 'once': key('pair')},
                                {'call': 'publicOrder', 'params': ['pair'], 'once': 'short'},
                                {'call': 'plainOrder', 'params': ['pair'], 'once': 'short'}]})
        rs = (twice.json or {}).get('results') or [{}] * 5
        results.add('repeat: each call of a request has its own key',
                    answers(twice)[2:4] == ['422 once_mismatch', '400 bad_request'] and rs[0].get('result') == rs[1].get('result')
                    and rs[1].get('again') is True and 'again' not in rs[0] and count() == base + 2, str(twice))
        resent = post({'calls': [{'call': 'publicOrder', 'params': ['pair'], 'once': key('pair')},
                                 {'call': 'echoOnce', 'params': ['e'], 'once': key('pair-2')}]})
        resent2 = post({'calls': [{'call': 'publicOrder', 'params': ['pair'], 'once': key('pair')},
                                  {'call': 'echoOnce', 'params': ['e'], 'once': key('pair-2')}]})
        results.add('repeat: a request of several calls sent again runs none of them again',
                    [r.get('again') for r in resent2.json['results']] == [True, True] and count() == base + 3
                    and [r.get('result') for r in resent2.json['results']] == [r.get('result') for r in resent.json['results']], str(resent2))
        leak = calls(('secretOrder',), ('echo', 'fine'))
        results.add('repeat: an answer that holds a secret is kept from its own call alone',
                    answers(leak) == ['500 internal', 'fine'] and b'the-key-of-the-check' not in leak.body, str(leak))

        # each call starts as a request does
        results.add('repeat: what one call said of its result is not said of the next',
                    calls(('emptyList',), ('nothing',), ('emptyList',)).json['results'] ==
                    [{'v': 1, 'ok': True, 'result': []}, {'v': 1, 'ok': True, 'result': ''}, {'v': 1, 'ok': True, 'result': []}], '')
        lock = os.path.join(private, 'state', 'store', hashlib.sha1(b'orders').hexdigest(), 'lock')
        results.add('repeat: a lock one call left is not in the way of the next',
                    answers(calls(('lockAndStop',), ('lockAgain',))) == ['500 internal', True] and not os.path.isdir(lock), '')
        held = {}

        def hold():
            held['answer'] = calls(('lockAndStop',), ('slowEcho', 3))

        runner = threading.Thread(target=hold)
        runner.start()
        time.sleep(1.2)
        meanwhile = call('lockAgain')
        there = os.path.isdir(lock)
        runner.join()
        results.add('repeat: nor of another request, while the calls behind it run',
                    result(meanwhile) is True and not there and answers(held['answer']) == ['500 internal', 'after 3'],
                    '%s, the lock there: %s' % (meanwhile, there))
        nine = calls(('echo', 1, 2, 3, 4, 5, 6, 7, 8, 9), {'call': 'echo', 'params': 'not a list'}, {'call': 'echo'})
        results.add('repeat: the parameters of each are taken as one call\'s are',
                    answers(nine) == ['400 bad_request', 'not a list', ''], str(nine))

        # the audit file: a line a call
        open(audit, 'w').close()
        calls(('echo', 1), ('noSuchCall',), ('failingOrder', 'x'), ('signInPlain', 'jo'), ('echo', 2), page='/audit.lc')
        call('echo', 1, page='/audit.lc')
        post({'calls': []}, page='/audit.lc')
        with open(audit, encoding='utf-8') as f:
            lines = [line.rstrip('\n').split('\t') for line in f]
        results.add('repeat: the audit file has a line for each call of a request',
                    [(line[2], line[3], line[4]) for line in lines] ==
                    [('echo', '-', '200'), ('-', '-', '404'), ('failingOrder', '-', '422'), ('signInPlain', 'jo', '200'), ('-', 'jo', '409'),
                     ('echo', '-', '200'), ('-', '-', '400')] and all(len(line) == 6 and line[5].isdigit() for line in lines), str(lines))
    finally:
        t.close()


HOOK_APP = os.path.join(HERE, 'remote-check', 'hook-app.livecodescript')
# (the lines that name the handler, the secret and the way of signing)
HOOK_PAGE = """<?lc
set the errorMode to "stderr"
start using stack "../private/jsoncodec.livecodescript"
start using stack "../private/beyond-remote-server.livecodescript"
remoteApp "../private/hook-app.livecodescript"
remoteSetOption "rateLimit", "0"
%s
?>
"""
# RFC 4231's test cases for HMAC-SHA-256 (the fifth, a shortened answer,
# left out): key, data, answer, each written in hex
HMAC_VECTORS = (
    ('0b' * 20, '4869205468657265', 'b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7'),
    ('4a656665', '7768617420646f2079612077616e7420666f72206e6f7468696e673f',
     '5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843'),
    ('aa' * 20, 'dd' * 50, '773ea91e36800e46854db8ebd09181a72959098b3ef8c122d9635514ced565fe'),
    ('0102030405060708090a0b0c0d0e0f10111213141516171819', 'cd' * 50,
     '82558a389a443c0ea4cc819899f2083a85f0faa3e578f8077a2e3ff46729665b'),
    ('aa' * 131, '54657374205573696e67204c6172676572205468616e20426c6f636b2d53697a65204b6579202d2048617368204b6579204669727374',
     '60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54'),
    ('aa' * 131, '5468697320697320612074657374207573696e672061206c6172676572207468616e20626c6f636b2d73697a65206b657920616e642061206c61726765722074'
     '68616e20626c6f636b2d73697a6520646174612e20546865206b6579206e6565647320746f20626520686173686564206265666f7265206265696e6720757365'
     '642062792074686520484d414320616c676f726974686d2e', '9b09ffa71b942fcb27635fbcd5b0e944bfdc63644f0713938a7f51535c3a35e2'))


def hook_page(kit, name, handler, secret, scheme, options=None, before=''):
    """A page of its own for a webhook, as site/NAME: the options as
    the lines that fill an array, then remoteServeHook."""
    lines = [before] if before else []
    how = '"%s", "%s", "%s"' % (handler, secret, scheme)
    if options is not None:
        for key in sorted(options):
            lines.append('put "%s" into tOptions["%s"]' % (options[key], key))
        how += ', tOptions'
    lines.append('remoteServeHook ' + how)
    with open(os.path.join(kit, 'site', name), 'w', encoding='utf-8', newline='\n') as f:
        f.write(HOOK_PAGE % '\n'.join(lines))


# how long strace holds each making, deleting and listing of a folder in
# check_hooks_slow_disk, in microseconds
SLOW_DISK_US = 40000


def check_hooks_slow_disk(engine, work, results, repo):
    """Six requests at once that each find a delivery's claim left by a
    request that died, where every folder is made, deleted and listed
    slowly (40 ms each, held by strace), as on a Windows runner's disk:
    one of them takes the claim away and handles the delivery once, and
    the others are answered with what it made. Until the wait between
    two looks grew each time (brOnceClaim), all six here stepped back
    from each other for the whole 8 seconds and were answered 409
    once_unfinished. (A Windows runner's one of six answered so had
    another cause, which check_held_file holds.) Linux with strace
    only; anywhere else it is skipped."""
    strace = strace_here(results, 'hooks, slow disk')
    if not strace:
        return
    slow = os.path.join(work, 'slow-disk-engine.sh')
    calls = 'mkdir,mkdirat,rmdir,unlinkat,getdents64'
    # (a look at a file is stopped at too, not held: as slow as a disk
    # with a scanner on it)
    looks = 'stat,lstat,newfstatat,statx'
    with open(slow, 'w', encoding='utf-8', newline='\n') as f:
        f.write('#!/bin/sh\nexec "%s" -f -qq -o /dev/null -e trace=%s,%s -e inject=%s:delay_enter=%d "%s" "$@"\n'
                % (strace, calls, looks, calls, SLOW_DISK_US, engine))
    os.chmod(slow, 0o755)
    t = TryOut(slow, work, 'kit-hooks-slow', repo)
    try:
        kit = t.kit
        shutil.copyfile(HOOK_APP, os.path.join(kit, 'private', 'hook-app.livecodescript'))
        key = 'the key of the slow disk'
        remote_kit.set_secret(kit, 'github-key', key)
        hook_page(kit, 'dying.lc', 'dyingEvent', 'github-key', 'github')
        with open(os.path.join(kit, 'site', 'calls.lc'), 'w', encoding='utf-8', newline='\n') as f:
            f.write(HOOK_PAGE % 'remoteExpose "countEvents"\nremoteServe')
        kept = os.path.join(kit, 'private', 'state', 'hook')
        push = json.dumps({'ref': 'refs/heads/main'}).encode('utf-8')

        def deliver(delivery):
            return send(t.port, path='/dying.lc', body=push, plain=True,
                        headers={'X-Hub-Signature-256': 'sha256=' + hook_mac(key, push),
                                 'Content-Type': 'application/json', 'X-GitHub-Delivery': delivery})

        def count():
            a = send(t.port, path='/calls.lc', call='countEvents')
            return (a.json or {}).get('result') if a.status == 200 else 'status %s' % a.status

        def claims():
            return sorted(n for n in os.listdir(kept) if not re.match(r'^[0-9a-f]{64}$', n)) if os.path.isdir(kept) else []

        wrong, took = [], []
        for n in range(1, 4):
            delivery = 'slow-%d' % n
            base = count()
            try:
                deliver(delivery)       # (its request dies under the handler)
            except (http.client.HTTPException, OSError):
                pass
            left = claims()
            claim = os.path.join(kept, left[0]) if len(left) == 1 else None
            if claim is None:
                wrong.append('%s: the request that died left %s' % (delivery, left))
                continue
            when = int(time.time() - 400)
            os.utime(claim, (when, when))
            if n % 2 == 0:
                # (and the mark of a request that died taking it away)
                mark = '%s.old-%d-%s' % (claim, int(os.stat(claim).st_mtime), 'feedfacefeedface')
                os.makedirs(mark)
                os.utime(mark, (when + 300, when + 300))
            together = []

            def one(together=together, delivery=delivery):
                try:
                    together.append(deliver(delivery))
                except (http.client.HTTPException, OSError) as e:
                    together.append(e)

            began = time.time()
            threads = [threading.Thread(target=one) for _ in range(6)]
            for th in threads:
                th.start()
            for th in threads:
                th.join()
            took.append(time.time() - began)
            if not (count() == base + 1 and len(together) == 6
                    and all(isinstance(x, Answer) and x.status == 200 for x in together)
                    and len(set(x.body for x in together)) == 1 and not claims()):
                wrong.append('%s: %s ran, %s, left %s' % (delivery, count() - base if isinstance(count(), int) else count(),
                                                         [str(x)[:60] for x in together], claims()))
        results.add('hooks, slow disk: six at once at a claim a request left when it died, three times: one handles the '
                    'delivery, and all six are answered with what it made',
                    not wrong, ('; '.join(wrong) + ' (%s s)' % ', '.join('%.1f' % x for x in took))[:900])
    finally:
        t.close()


def strace_here(results, what):
    """strace, when this is Linux and it can stop at what a program asks
    of the system; None, with the leg skipped, when not."""
    strace = shutil.which('strace')
    if not sys.platform.startswith('linux') or not strace:
        results.skip('%s: no strace on this host' % what)
        return None
    try:
        p = subprocess.run([strace, '-f', '-qq', '-o', os.devnull, '-e', 'trace=mkdir',
                            '-e', 'inject=mkdir:delay_enter=1000', 'true'],
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=60)
        why = '' if p.returncode == 0 else p.stdout.decode('utf-8', 'replace').strip()[:200]
    except (OSError, subprocess.SubprocessError) as e:
        why = str(e)
    if why:
        results.skip('%s: strace cannot run here (%s)' % (what, why))
        return None
    return strace


def check_held_file(engine, work, results, repo):
    """A file that is there and cannot be opened for a moment, as on
    Windows a file another request has just moved into its place cannot
    be, while the move holds it (MoveFileEx writes it through to the
    disk first): a webhook's kept answer and a store's record, each
    refused at its first opening by strace. On two Windows runners one
    of six requests at once with a delivery read its kept answer that
    way and was told 409 once_unfinished (runs 49601793278 and
    49628864526), and a record read so was taken for none. Linux with
    strace only; anywhere else it is skipped."""
    strace = strace_here(results, 'a file held for a moment')
    if not strace:
        return
    held_list = os.path.join(work, 'held-file.txt')
    with open(held_list, 'w', encoding='utf-8', newline='\n') as f:
        f.write('')
    held = os.path.join(work, 'held-file-engine.sh')
    with open(held, 'w', encoding='utf-8', newline='\n') as f:
        f.write('#!/bin/sh\nheld=$(cat "%s")\nif [ -n "$held" ]; then\n'
                '  exec "%s" -f -qq -o /dev/null -P "$held" -e trace=openat -e inject=openat:error=EACCES:when=1 "%s" "$@"\n'
                'fi\nexec "%s" "$@"\n' % (held_list, strace, engine, engine))
    os.chmod(held, 0o755)
    t = TryOut(held, work, 'kit-held-file', repo)
    try:
        kit = t.kit
        shutil.copyfile(HOOK_APP, os.path.join(kit, 'private', 'hook-app.livecodescript'))
        key = 'the key of the held file'
        remote_kit.set_secret(kit, 'github-key', key)
        hook_page(kit, 'event.lc', 'echoEvent', 'github-key', 'github')
        with open(os.path.join(kit, 'site', 'calls.lc'), 'w', encoding='utf-8', newline='\n') as f:
            f.write(HOOK_PAGE % 'remoteExpose "countEvents"\nremoteServe')
        kept = os.path.join(kit, 'private', 'state', 'hook')
        events = os.path.join(kit, 'private', 'state', 'store', hashlib.sha1(b'events').hexdigest())
        push = json.dumps({'ref': 'refs/heads/main'}).encode('utf-8')

        def deliver(delivery):
            return send(t.port, path='/event.lc', body=push, plain=True,
                        headers={'X-Hub-Signature-256': 'sha256=' + hook_mac(key, push),
                                 'Content-Type': 'application/json', 'X-GitHub-Delivery': delivery})

        def count():
            a = send(t.port, path='/calls.lc', call='countEvents')
            return (a.json or {}).get('result') if a.status == 200 else 'status %s' % a.status

        def hold(path):
            with open(held_list, 'w', encoding='utf-8', newline='\n') as f:
                f.write(path)

        first = deliver('held-1')
        deliver('held-2')
        record = os.path.join(kept, hashlib.sha256(('hook\n%s\n%s' % ('echoevent', 'held-1')).encode('utf-8')).hexdigest())
        records = sorted(n for n in os.listdir(events) if n.endswith('.rec')) if os.path.isdir(events) else []
        try:
            hold(record)
            again = deliver('held-1')
            hold(os.path.join(events, records[0]) if records else '')
            counted = count()
        finally:
            hold('')
        results.add('a file held for a moment: a delivery sent again while its kept answer cannot be opened at once is '
                    'answered with it',
                    first.status == 200 and os.path.isfile(record) and again.status == 200 and again.body == first.body,
                    '%s / %s' % (first, again))
        results.add('a file held for a moment: a record that cannot be opened at once is read all the same',
                    len(records) == 2 and counted == 2 and count() == 2, '%s records, counted %s' % (len(records), counted))
    finally:
        t.close()


def hook_mac(key, data, how='hex'):
    """The HMAC-SHA256 a service signs a delivery with."""
    made = hmac.new(key.encode('utf-8') if isinstance(key, str) else key, data, hashlib.sha256).digest()
    return base64.b64encode(made).decode('ascii') if how == 'base64' else made.hex()


def hook_extras(kit):
    """What the check of a webhook through a real web server needs
    beside the sample: the application of check_hooks, a secret, and a
    page for Stripe's way of signing and one for the standard's. Before
    the server is set up, which opens the kit's files to its user."""
    shutil.copyfile(HOOK_APP, os.path.join(kit, 'private', 'hook-app.livecodescript'))
    remote_kit.set_secret(kit, 'served-hook', 'wh' + 'sec_' + base64.b64encode(b'the key of the served check 0123').decode('ascii'))
    hook_page(kit, 'hook.lc', 'echoEvent', 'served-hook', 'stripe')
    hook_page(kit, 'hookstd.lc', 'echoEvent', 'served-hook', 'standard')


def check_hook_served(port, results):
    """A webhook through whatever serves on port (a kit with
    hook_extras): the headers a service signs in and the bytes of the
    body must reach the library as they were sent."""
    key = b'the key of the served check 0123'
    secret = 'wh' + 'sec_' + base64.b64encode(key).decode('ascii')

    def stripe(body, kind='application/json', sign_as=None, when=None):
        when = int(time.time()) if when is None else when
        signature = hook_mac(secret, ('%d.' % when).encode('ascii') + (body if sign_as is None else sign_as))
        return send(port, path='/hook.lc', body=body, plain=True,
                    headers={'Stripe-Signature': 't=%d,v1=%s' % (when, signature), 'Content-Type': kind})

    def told(a):
        return a.json if a.status == 200 and isinstance(a.json, dict) else {}

    body = json.dumps({'id': 'evt_served_1', 'type': 'payment_intent.succeeded', 'note': 'caf\u00e9 \u20ac'}).encode('utf-8')
    first = stripe(body)
    results.add('hooks: a delivery signed as Stripe signs is handled',
                told(first).get('id') == 'evt_served_1' and told(first).get('digest') == hashlib.sha256(body).hexdigest()
                and (told(first).get('headers') or {}).get('content-type') == 'application/json', str(first)[:300])
    again = stripe(body)
    results.add('hooks: and once, when it is sent again', again.status == 200 and again.body == first.body
                and not first.header('Set-Cookie'), str(again)[:200])
    odd = b'\x00\xff\xfe' + bytes(range(256)) + b'\r\n\r\n&a=b%20c+d'
    a = stripe(odd, kind='application/octet-stream')
    results.add('hooks: bytes that are no text arrive as they were sent', told(a).get('digest') == hashlib.sha256(odd).hexdigest()
                and str(told(a).get('bytes')) == str(len(odd)), str(a)[:300])
    form = b'payload=%7B%22a%22%3A1%7D&name=caf%C3%A9+au+lait'
    a = stripe(form, kind='application/x-www-form-urlencoded')
    results.add('hooks: a web form arrives as its bytes and as its fields',
                told(a).get('digest') == hashlib.sha256(form).hexdigest()
                and told(a).get('form') == {'payload': '{"a":1}', 'name': 'caf\u00e9 au lait'}, str(a)[:300])
    when = int(time.time())
    signature = hook_mac(key, ('msg_served_1.%d.' % when).encode('ascii') + body, 'base64')
    a = send(port, path='/hookstd.lc', body=body, plain=True,
             headers={'webhook-id': 'msg_served_1', 'webhook-timestamp': str(when), 'webhook-signature': 'v1,' + signature,
                      'Content-Type': 'application/json'})
    results.add('hooks: the headers of the Standard Webhooks signers arrive', told(a).get('id') == 'msg_served_1'
                and str(told(a).get('timestamp')) == str(when), str(a)[:300])
    for name, a in (('with no signature', send(port, path='/hook.lc', body=body, plain=True, headers={'Content-Type': 'application/json'})),
                    ('with a body that was changed', stripe(body.replace(b'evt_served_1', b'evt_served_2'), sign_as=body)),
                    ('signed ten minutes ago', stripe(body, when=int(time.time()) - 600))):
        results.add('hooks: a delivery %s is refused' % name, a.status == 401 and a.code == 'bad_signature', str(a)[:200])
    a = send(port, method='GET', path='/hook.lc')
    results.add('hooks: the page is not handed out as text, and takes POST alone',
                a.status == 405 and b'remoteServeHook' not in a.body and b'served-hook' not in a.body, str(a)[:200])


def check_hooks(engine, work, results, repo):
    """Webhooks, the requests another service sends when something
    happened there (remoteServeHook): signed as Stripe, GitHub and the
    Standard Webhooks signers sign, and forged, stale and sent again."""
    t = TryOut(engine, work, 'kit-hooks', repo)
    try:
        port = t.port
        kit = t.kit
        private = os.path.join(kit, 'private')
        shutil.copyfile(HOOK_APP, os.path.join(private, 'hook-app.livecodescript'))
        # (made here, not written out: none is a key of any service)
        stripe_key = 'wh' + 'sec_' + 'OnlyTheCheckSignsWithThis0123456'
        stripe_new = 'wh' + 'sec_' + 'TheKeyTheCheckChangesTo987654321'
        github_key = "It's a Secret to Everybody"
        standard_bytes = b'the standard key of the check 01'
        bare_bytes = b'another standard key, no prefix!'
        hmac_key = 'a-key-for-any-other-service-42'
        hex_key = ''.join('%02x' % n for n in range(32))
        token_key = 'the-token-of-the-check-7f3a'
        token_new = 'the-next-token-of-the-check-1b'
        other_key = 'what-the-handler-asks-for-99'
        for name, value in (
                ('stripe-key', stripe_key), ('stripe-new', stripe_new), ('github-key', github_key),
                ('standard-key', 'wh' + 'sec_' + base64.b64encode(standard_bytes).decode('ascii')),
                ('standard-bare', base64.b64encode(bare_bytes).decode('ascii')),
                ('standard-bad', 'wh' + 'sec_' + 'this is no base64'), ('hmac-key', hmac_key), ('hex-key', hex_key),
                ('hex-bad', 'no hex, this'), ('token-key', token_key), ('token-new', token_new), ('other-key', other_key)):
            remote_kit.set_secret(kit, name, value)
        audit = os.path.join(work, 'hooks-audit.txt')
        under_a_file = os.path.join(kit, 'site', 'remote.lc', 'state').replace('\\', '/')
        sig = {'header': 'X-Signature'}
        for name, how in (
                ('pay.lc', ('paymentEvent', 'stripe-key', 'stripe')),
                ('stripe.lc', ('echoEvent', 'stripe-key', 'stripe')),
                ('roll.lc', ('echoEvent', 'stripe-key, stripe-new', 'stripe')),
                ('tol.lc', ('echoEvent', 'stripe-key', 'stripe', {'tolerance': '30'})),
                ('gh.lc', ('echoEvent', 'github-key', 'github')),
                ('upper.lc', ('ECHOEVENT', 'GitHub-Key', ' GitHub ')),
                ('text.lc', ('textEvent', 'github-key', 'github')),
                ('loud.lc', ('loudEvent', 'github-key', 'github')),
                ('quiet.lc', ('quietEvent', 'github-key', 'github')),
                ('std.lc', ('echoEvent', 'standard-key', 'standard')),
                ('stdbare.lc', ('echoEvent', 'standard-bare', 'standard')),
                ('stdbad.lc', ('echoEvent', 'standard-bad', 'standard')),
                ('shop.lc', ('echoEvent', 'hmac-key', 'hmac', {'header': 'X-Shop-Hmac-Sha256', 'encoding': 'base64',
                                                             'idHeader': 'X-Shop-Webhook-Id'})),
                ('slack.lc', ('echoEvent', 'hmac-key', 'hmac', {'header': 'X-Slack-Signature', 'prefix': 'v0=',
                                                              'signed': 'v0:{timestamp}:{body}',
                                                              'timestampHeader': 'X-Slack-Request-Timestamp'})),
                ('ms.lc', ('echoEvent', 'hmac-key', 'hmac', dict(sig, signed='{timestamp}.{body}', timestampHeader='X-Time',
                                                           tolerance='60'))),
                ('url.lc', ('echoEvent', 'hmac-key', 'hmac', dict(sig, encoding='base64', signed='{url}{body}',
                                                            url='https://example.test/hooks/square'))),
                ('idsigned.lc', ('echoEvent', 'hmac-key', 'hmac', dict(sig, signed='{id}:{body}:{id}', idHeader='X-Id'))),
                ('nested.lc', ('echoEvent', 'hmac-key', 'hmac', dict(sig, idField='event.id'))),
                ('hexkey.lc', ('echoEvent', 'hex-key', 'hmac', dict(sig, secretEncoding='hex'))),
                ('hexbad.lc', ('echoEvent', 'hex-bad', 'hmac', dict(sig, secretEncoding='hex'))),
                ('plain.lc', ('echoEvent', 'hmac-key', 'hmac', sig)),
                ('tok.lc', ('echoEvent', 'token-key, token-new', 'token', {'header': 'X-Gitlab-Token',
                                                                          'idHeader': 'X-Gitlab-Event-UUID'})),
                ('failing.lc', ('failingEvent', 'github-key', 'github')),
                ('broken.lc', ('brokenEvent', 'github-key', 'github')),
                ('flaky.lc', ('flakyEvent', 'github-key', 'github')),
                ('slow.lc', ('slowEvent', 'github-key', 'github')),
                ('dying.lc', ('dyingEvent', 'github-key', 'github')),
                ('secret.lc', ('secretEvent', 'github-key', 'github')),
                ('noted.lc', ('notedEvent', 'github-key', 'github')),
                ('signin.lc', ('signInEvent', 'github-key', 'github')),
                ('signout.lc', ('signOutEvent', 'github-key', 'github')),
                ('signoutself.lc', ('signOutSelfEvent', 'github-key', 'github')),
                ('big.lc', ('bigEvent', 'github-key', 'github')),
                ('lock.lc', ('lockEvent', 'github-key', 'github')),
                ('signed.lc', ('signedEvent', 'github-key', 'github')),
                ('small.lc', ('echoEvent', 'hmac-key', 'hmac', sig, 'remoteSetOption "maxRequestBytes", 2000')),
                ('limit.lc', ('echoEvent', 'hmac-key', 'hmac', sig, 'remoteSetOption "rateLimit", "3/600"')),
                ('nostate.lc', ('echoEvent', 'github-key', 'github', None, 'remoteSetOption "statePath", "%s"' % under_a_file)),
                ('hour.lc', ('echoEvent', 'github-key', 'github', None, 'remoteSetOption "onceLifetime", 3600')),
                ('audit.lc', ('paymentEvent', 'github-key', 'github', None,
                              'remoteSetOption "auditFile", "%s"' % audit.replace('\\', '/')))):
            hook_page(kit, name, *how)
        with open(os.path.join(kit, 'site', 'calls.lc'), 'w', encoding='utf-8', newline='\n') as f:
            f.write(HOOK_PAGE % 'remoteExpose "countEvents,allEvents,hmacOf,hmacBad,signIn,whoAmI,tidy,noteOf,noteSecret,noteSecretLate"\nremoteServe')
        kept = os.path.join(private, 'state', 'hook')
        plain_ok = b'{"v":1,"ok":true}'

        def deliver(page, body, headers, method='POST'):
            return send(port, method=method, path=page, body=body, headers=headers, plain=True)

        def call(name, *params, **kw):
            return send(port, path='/calls.lc', call=name, params=list(params), **kw)

        def result(a):
            return (a.json or {}).get('result') if a.status == 200 else 'status %s: %s' % (a.status, a)

        def count():
            return result(call('countEvents'))

        def last_event():
            every = result(call('allEvents'))
            # (a record's key begins with the time it was added at)
            if not isinstance(every, dict) or not every:
                return {}
            return every[max(every, key=lambda k: (int(k.split('-')[0]) if k.split('-')[0].isdigit() else 0, k))]

        def logged(text, since=0):
            return text in t.log_text()[since:]

        def log_mark():
            return len(t.log_text())

        def event(n, kind='payment_intent.succeeded', **more):
            return json.dumps(dict({'id': 'evt_check_%04d' % n, 'object': 'event', 'type': kind,
                                    'data': {'object': {'amount': 1250}}}, **more)).encode('utf-8')

        def stripe(body, key=stripe_key, when=None, page='/stripe.lc', header=None, kind='application/json'):
            when = int(time.time()) if when is None else when
            if header is None:
                header = 't=%d,v1=%s' % (when, hook_mac(key, ('%d.' % when).encode('ascii') + body))
            return deliver(page, body, {'Stripe-Signature': header, 'Content-Type': kind})

        def github(body, key=github_key, page='/gh.lc', delivery=None, signature=None, kind='application/json', more=None):
            headers = {'X-Hub-Signature-256': 'sha256=' + hook_mac(key, body) if signature is None else signature,
                       'Content-Type': kind}
            if delivery is not None:
                headers['X-GitHub-Delivery'] = delivery
            headers.update(more or {})
            return deliver(page, body, headers)

        def standard_sig(body, an_id, when, key=standard_bytes):
            return hook_mac(key, ('%s.%d.' % (an_id, when)).encode('utf-8') + body, 'base64')

        def standard(body, an_id, key=standard_bytes, when=None, page='/std.lc', signature=None, sent_id=None, sent_when=None):
            when = int(time.time()) if when is None else when
            headers = {'webhook-timestamp': str(when if sent_when is None else sent_when), 'Content-Type': 'application/json',
                       'webhook-signature': 'v1,' + standard_sig(body, an_id, when, key) if signature is None else signature}
            if sent_id is not False:
                headers['webhook-id'] = an_id if sent_id is None else sent_id
            return deliver(page, body, headers)

        def signed(page, body, how='hex', key=hmac_key, before=b'', after=b'', prefix='', header='X-Signature', more=None):
            headers = {header: prefix + hook_mac(key, before + body + after, how), 'Content-Type': 'application/json'}
            headers.update(more or {})
            return deliver(page, body, headers)

        def handled(a):
            return a.status == 200 and isinstance(a.json, dict)

        def j(a):
            return a.json if isinstance(a.json, dict) else {}

        def err(a):
            return j(a).get('error') if isinstance(j(a).get('error'), dict) else {}

        def head_of(path):
            """The first lines of a kept record, or none where there is no record."""
            if not os.path.isfile(path):
                return []
            with open(path, 'rb') as f:
                return f.read().split(b'\n')[:5]

        def unsigned(name, a, why=None, since=0):
            results.add(name, a.status == 401 and a.code == 'bad_signature' and j(a).get('ok') is False
                        and err(a).get('message') == 'The request is not signed as this server expects.'
                        and (why is None or logged(why, since)),
                        'wanted 401 bad_signature%s, got %s' % (' and "%s" in the log' % why if why else '', a))

        def records():
            return sorted(n for n in os.listdir(kept) if re.match(r'^[0-9a-f]{64}$', n)) if os.path.isdir(kept) else []

        def claims():
            return sorted(n for n in os.listdir(kept) if not re.match(r'^[0-9a-f]{64}$', n)) if os.path.isdir(kept) else []

        def record_of(handler, an_id):
            return os.path.join(kept, hashlib.sha256(('hook\n%s\n%s' % (handler.lower(), an_id)).encode('utf-8')).hexdigest())

        def age(path, seconds):
            when = int(time.time() - seconds)
            if os.path.exists(path):
                os.utime(path, (when, when))

        def mark_of(claim):
            """The name of a mark that a request taking the claim away
            (as it is now) would make beside it: brOnceTakeAway."""
            return '%s.old-%d-%s' % (claim, int(os.stat(claim).st_mtime), 'feedfacefeedface')

        def set_until(path, when):
            if not os.path.isfile(path):
                return
            with open(path, 'rb') as f:
                lines = f.read().split(b'\n')
            lines[1] = str(int(when)).encode('ascii')
            with open(path, 'wb') as f:
                f.write(b'\n'.join(lines))

        # ---- remoteHmac: RFC 4231's vectors, and what Python makes of the same
        wrong = []
        for key_hex, data_hex, wanted in HMAC_VECTORS + (('31' * 64, '', None), ('32' * 65, '00ff00', None), ('00', 'e282ac', None)):
            ours = hook_mac(bytes.fromhex(key_hex), bytes.fromhex(data_hex))
            got = result(call('hmacOf', data_hex, key_hex))
            if got != ours or (wanted is not None and ours != wanted):
                wrong.append('%s... %s' % (key_hex[:8], got))
        results.add('hooks: remoteHmac makes the HMAC-SHA256 of RFC 4231\'s test cases, and of keys as long as a block and longer',
                    not wrong, '; '.join(wrong))
        # (the example the Standard Webhooks libraries are tested with, and GitHub's)
        example_key = base64.b64decode('MfKQ9r8GKYqrTwjUPD8ILPZIo2LaLaSw')
        example = b'msg_p5jXN8AQM9LWM0D4loKWxJek.1614265330.{"test": 2432232314}'
        made = result(call('hmacOf', example.hex(), example_key.hex()))
        results.add('hooks: and the signatures of the published examples of the Standard Webhooks signers and of GitHub',
                    isinstance(made, str) and len(made) == 64
                    and base64.b64encode(bytes.fromhex(made)).decode('ascii') == 'g0hM9SsE+OTPJTGt/tmIKtSyZlE3uFJELVlNIOLJ1OE='
                    and result(call('hmacOf', b'Hello, World!'.hex(), b"It's a Secret to Everybody".hex()))
                    == '757107ea0eb2509fc211221cce984b8a37570b6d7586c22c46f4379c8b043e17', str(made))
        data = {'data': 'héllo €, \U0001f600', 'key': 'clé de voûte'}
        body = json.dumps(data).encode('utf-8')
        a = github(body, page='/signed.lc')
        key_bytes, data_bytes = data['key'].encode('utf-8'), data['data'].encode('utf-8')
        results.add('hooks: a text is signed as its UTF-8, with a key that is a text; as hex, as base64 and as bytes',
                    handled(a) and j(a).get('hex') == hook_mac(key_bytes, data_bytes)
                    and j(a).get('base64') == hook_mac(key_bytes, data_bytes, 'base64') and j(a).get('bytes') in (32, '32')
                    and j(a).get('ofBody') == hook_mac('k', body), str(a))
        mark = log_mark()
        for how, why in (('key', 'the key is not empty'), ('encoding', 'the encoding is hex, base64 or bytes'),
                         ('array', 'the data and the key are texts or bytes')):
            a = call('hmacBad', how)
            results.add('hooks: remoteHmac throws for %s' % {'key': 'no key', 'encoding': 'an encoding it has not',
                                                           'array': 'an array'}[how],
                        a.status == 500 and a.code == 'internal' and logged('remoteHmac: ', mark) and logged(why, mark), str(a))

        # ---- Stripe: the time and the body signed, in the Stripe-Signature header
        results.add('hooks: nothing has been delivered, and nothing is kept', count() == 0 and not os.path.isdir(kept), str(count()))
        a = stripe(event(1), page='/pay.lc')
        seen = last_event()
        results.add('hooks: a delivery signed as Stripe signs is handled, and answered a plain "handled"',
                    a.status == 200 and a.body == plain_ok and a.header('Content-Type') == ['application/json; charset=utf-8']
                    and count() == 1, str(a))
        results.add('hooks: the handler was given the event: its id, its kind, the scheme, and nobody signed in',
                    seen.get('what') == 'payment' and seen.get('id') == 'evt_check_0001' and seen.get('scheme') == 'stripe'
                    and seen.get('type') == 'payment_intent.succeeded' and seen.get('user') == ''
                    and re.match(r'^[0-9a-f]{64}$', seen.get('key') or '') is not None, str(seen))
        results.add('hooks: the answer starts no session and is not to be stored',
                    not a.header('Set-Cookie') and a.header('Cache-Control') == ['no-store']
                    and a.header('X-Content-Type-Options') == ['nosniff'], str(a.headers))
        when = int(time.time()) - 20
        body = event(2, note='café €')
        a = stripe(body, when=when)
        got = a.json or {}
        results.add('hooks: a handler that returns an array answers it as JSON',
                    handled(a) and got.get('scheme') == 'stripe' and got.get('id') == 'evt_check_0002'
                    and str(got.get('timestamp')) == str(when) and got.get('params') in (1, '1'), str(a)[:400])
        results.add('hooks: it was given the body as it came, as text and as its JSON value',
                    got.get('bytes') in (len(body), str(len(body))) and got.get('digest') == hashlib.sha256(body).hexdigest()
                    and got.get('text') == body.decode('utf-8') and isinstance(got.get('json'), dict)
                    and got['json'].get('note') == 'café €' and str(((got['json'].get('data') or {}).get('object') or {}).get('amount')) == '1250',
                    str(a)[:600])
        results.add('hooks: and the headers, each name in small letters',
                    isinstance(got.get('headers'), dict) and got['headers'].get('content-type') == 'application/json'
                    and (got['headers'].get('stripe-signature') or '').startswith('t=%d,v1=' % when)
                    and all(k == k.lower() and '_' not in k for k in got['headers']), str(got.get('headers')))
        base = count()
        mark = log_mark()
        before = records()
        unsigned('hooks: a delivery with no signature is refused, and the log says what was missing',
                 deliver('/stripe.lc', event(3), {'Content-Type': 'application/json'}), 'no Stripe-Signature header came', mark)
        unsigned('hooks: one signed with another secret', stripe(event(3), key=stripe_new),
                 'the signature is not the one the secret makes', mark)
        now = int(time.time())
        good = hook_mac(stripe_key, ('%d.' % now).encode('ascii') + event(3))
        unsigned('hooks: one whose body was changed after it was signed',
                 stripe(event(3).replace(b'1250', b'9250'), header='t=%d,v1=%s' % (now, good)))
        unsigned('hooks: one whose time was changed', stripe(event(3), header='t=%d,v1=%s' % (now - 1, good)))
        unsigned('hooks: one with no time', stripe(event(3), header='v1=%s' % good), 'no time came with the signature', mark)
        unsigned('hooks: one whose time is no number', stripe(event(3), header='t=now,v1=%s' % good))
        unsigned('hooks: one with a signature of an older kind alone',
                 stripe(event(3), header='t=%d,v0=%s' % (now, good)), 'header has no signature in it', mark)
        unsigned('hooks: one whose header is longer than any service\'s',
                 stripe(event(3), header='t=%d,v1=%s,%s' % (now, good, 'x=' + 'y' * 4100)), 'header is too long', mark)
        mark = log_mark()
        unsigned('hooks: one signed right six minutes ago: a delivery that someone kept and sends again',
                 stripe(event(3), when=now - 360), 'its time is', mark)
        unsigned('hooks: and one signed six minutes from now', stripe(event(3), when=now + 360))
        results.add('hooks: none of them ran the handler, or left anything',
                    count() == base and records() == before and not claims(), '%s ran' % (count() - base))
        results.add('hooks: one signed four minutes ago is handled, and one from a clock four minutes ahead',
                    handled(stripe(event(4), when=now - 240)) and handled(stripe(event(5), when=now + 240))
                    and count() == base + 2, str(count() - base))
        base = count()
        unsigned('hooks: the page says how old a signed time may be: a minute is too old at thirty seconds',
                 stripe(event(6), when=int(time.time()) - 60, page='/tol.lc'), 'more than the 30 allowed')
        results.add('hooks: and ten seconds is not', handled(stripe(event(6), when=int(time.time()) - 10, page='/tol.lc'))
                    and count() == base + 1, str(count() - base))
        base = count()
        now = int(time.time())
        both = 't=%d,v1=%s,v1=%s' % (now, hook_mac(stripe_new, ('%d.' % now).encode('ascii') + event(9)),
                                     hook_mac(stripe_key, ('%d.' % now).encode('ascii') + event(9)))
        results.add('hooks: while a secret is changed for a new one, a page that names both takes either',
                    handled(stripe(event(7), page='/roll.lc')) and handled(stripe(event(8), key=stripe_new, page='/roll.lc'))
                    and count() == base + 2, str(count() - base))
        unsigned('hooks: and no third', stripe(event(8), key='wh' + 'sec_' + 'x' * 32, page='/roll.lc'))
        results.add('hooks: a delivery signed with the old secret and the new, as Stripe sends then, is taken by a page that has one',
                    handled(stripe(event(9), header=both)) and count() == base + 3, str(count() - base))
        base = count()
        now = int(time.time())
        good = hook_mac(stripe_key, ('%d.' % now).encode('ascii') + event(10))
        results.add('hooks: what else stands in the header is not looked at, and the case of a signature\'s letters counts for nothing',
                    handled(stripe(event(10), header='t=%d, v0=%s ,foo=bar,=,v1=%s' % (now, 'a' * 64, good.upper())))
                    and count() == base + 1, str(count() - base))
        good = hook_mac(stripe_key, ('%d.' % now).encode('ascii') + event(11))
        unsigned('hooks: of the signatures a request offers, eight are looked at: a ninth that is right is not',
                 stripe(event(11), header='t=%d,%s,v1=%s' % (now, ','.join('v1=' + ('%x' % n) * 64 for n in range(8)), good)))
        results.add('hooks: and an eighth is', handled(stripe(event(11), header='t=%d,%s,v1=%s' % (
            now, ','.join('v1=' + ('%x' % n) * 64 for n in range(7)), good))) and count() == base + 2, str(count() - base))

        # ---- a delivery that comes again is handled once
        base = count()
        first = stripe(event(20), when=int(time.time()) - 5)
        second = stripe(event(20))
        results.add('hooks: an event sent again, signed anew as Stripe signs each try, is answered as it was and not handled again',
                    handled(first) and second.status == 200 and second.body == first.body and count() == base + 1
                    and 'again' not in (second.json or {}), str(second)[:300])
        results.add('hooks: and a third time', stripe(event(20)).body == first.body and count() == base + 1, str(count() - base))
        results.add('hooks: another event is handled', handled(stripe(event(21))) and count() == base + 2, str(count() - base))
        results.add('hooks: each handler handles an event once for itself',
                    stripe(event(20), page='/pay.lc').body == plain_ok and count() == base + 3
                    and stripe(event(20), page='/pay.lc').body == plain_ok and count() == base + 3, str(count() - base))
        unsigned('hooks: an event that was handled is still not answered to who cannot sign it',
                 stripe(event(20), key=stripe_new))
        results.add('hooks: a delivery that was handled is kept in the state folder under a digest, for the server\'s user alone',
                    os.path.isfile(record_of('echoEvent', 'evt_check_0020')) and os.path.isfile(record_of('paymentEvent', 'evt_check_0020'))
                    and not claims() and all(os.name != 'posix' or stat.S_IMODE(os.stat(os.path.join(kept, n)).st_mode) == 0o600
                                             for n in records())
                    and (os.name != 'posix' or stat.S_IMODE(os.stat(kept).st_mode) == 0o700),
                    '%s %s' % (records()[:3], claims()))
        head = head_of(record_of('echoEvent', 'evt_check_0020'))
        results.add('hooks: the record says until when, and that it is a webhook\'s',
                    len(head) == 5 and head[0] == b'beyond-remote-once 1' and head[1].isdigit()
                    and 86000 < int(head[1]) - time.time() <= 86400 and head[2] == b'hook'
                    and head[3] == b'hook json' and head[4] == b'200', str(head))
        base = count()
        no_id = json.dumps({'type': 'ping'}).encode('utf-8')
        results.add('hooks: an event with no id is handled every time it comes',
                    handled(stripe(no_id)) and handled(stripe(no_id)) and count() == base + 2
                    and not j(stripe(no_id)).get('id'), str(count() - base))
        not_json = b'not JSON, and signed right'
        a = stripe(not_json)
        results.add('hooks: a body that is not the JSON it says it is comes as text alone',
                    handled(a) and j(a).get('text') == not_json.decode('ascii') and not j(a).get('json') and not j(a).get('id'), str(a)[:300])
        odd = b'\x00\xff\xfe bytes that are no text \x80' + bytes(range(256))
        a = stripe(odd, kind='application/octet-stream')
        results.add('hooks: bytes that are no text are signed and handed on as they came',
                    handled(a) and j(a).get('bytes') in (len(odd), str(len(odd)))
                    and j(a).get('digest') == hashlib.sha256(odd).hexdigest() and not j(a).get('text'), str(a)[:300])
        a = stripe(b'')
        results.add('hooks: and a delivery with nothing in it', handled(a) and j(a).get('bytes') in (0, '0'), str(a)[:300])

        # ---- GitHub: the body signed, in the X-Hub-Signature-256 header
        base = count()
        a = github(b'Hello, World!', kind='text/plain', signature='sha256=757107ea0eb2509fc211221cce984b8a37570b6d7586c22c46f4379c8b043e17')
        results.add('hooks: the example of GitHub\'s own documentation is taken as signed right',
                    handled(a) and j(a).get('text') == 'Hello, World!' and j(a).get('scheme') == 'github' and count() == base + 1, str(a)[:300])
        mark = log_mark()
        unsigned('hooks: its signature without "sha256=" before it is refused',
                 github(b'Hello, World!', signature='757107ea0eb2509fc211221cce984b8a37570b6d7586c22c46f4379c8b043e17'),
                 'header does not begin with sha256=', mark)
        unsigned('hooks: and with a letter changed',
                 github(b'Hello, World!', signature='sha256=757107ea0eb2509fc211221cce984b8a37570b6d7586c22c46f4379c8b043e18'))
        unsigned('hooks: and the SHA-1 signature of old alone',
                 deliver('/gh.lc', b'Hello, World!', {'X-Hub-Signature': 'sha1=' + hmac.new(github_key.encode('ascii'), b'Hello, World!',
                                                                                            hashlib.sha1).hexdigest()}))
        push = json.dumps({'ref': 'refs/heads/main', 'zen': 'Keep it logically awesome.'}).encode('utf-8')
        first = github(push, delivery='72d3162e-cc78-11e3-81ab-4c9367dc0958', more={'X-GitHub-Event': 'push'})
        results.add('hooks: GitHub\'s delivery id comes with the event, and the event\'s kind among the headers',
                    handled(first) and j(first).get('id') == '72d3162e-cc78-11e3-81ab-4c9367dc0958'
                    and (j(first).get('headers') or {}).get('x-github-event') == 'push' and (j(first).get('json') or {}).get('ref') == 'refs/heads/main',
                    str(first)[:300])
        base = count()
        results.add('hooks: a delivery GitHub sends again is not handled again',
                    github(push, delivery='72d3162e-cc78-11e3-81ab-4c9367dc0958').body == first.body and count() == base
                    and handled(github(push, delivery='82d3162e-cc78-11e3-81ab-4c9367dc0958')) and count() == base + 1,
                    str(count() - base))
        base = count()
        results.add('hooks: one with no delivery id is handled each time', handled(github(push)) and handled(github(push))
                    and count() == base + 2, str(count() - base))
        form = b'payload=%7B%22a%22%3A1%7D&name=caf%C3%A9+au+lait&empty=&flag&a%3Db=c%26d'
        a = github(form, kind='application/x-www-form-urlencoded')
        results.add('hooks: a web form\'s body comes as its fields',
                    handled(a) and j(a).get('form') == {'payload': '{"a":1}', 'name': 'café au lait', 'empty': '', 'flag': '',
                                                          'a=b': 'c&d'} and not j(a).get('json'), str(a)[:400])
        a = github(push, page='/upper.lc', delivery='case-1')
        results.add('hooks: the page may write the handler, the secret and the scheme in any case',
                    handled(a) and os.path.isfile(record_of('echoEvent', 'case-1')), str(a)[:200])
        base = count()
        nasty = '../../../site/x.lc'
        a = github(push, delivery=nasty)
        results.add('hooks: an id is no file name: one made to climb out of the folder is an id like any',
                    handled(a) and j(a).get('id') == nasty and github(push, delivery=nasty).body == a.body and count() == base + 1
                    and not claims() and not os.path.exists(os.path.join(kit, 'site', 'x.lc'))
                    and sorted(os.listdir(os.path.join(private, 'state'))) == sorted(set(os.listdir(os.path.join(private, 'state')))), str(a)[:200])
        base = count()
        long_id = 'd' * 300
        results.add('hooks: an id longer than any service\'s is none: the delivery is handled, each time',
                    not (github(push, delivery=long_id).json or {'id': 1}).get('id') and handled(github(push, delivery=long_id))
                    and count() == base + 2, str(count() - base))

        # ---- Standard Webhooks: the id, the time and the body signed
        base = count()
        body = json.dumps({'type': 'invoice.paid', 'data': {'n': 7}}).encode('utf-8')
        now = int(time.time())
        a = standard(body, 'msg_check_0001', when=now)
        results.add('hooks: a delivery signed as the Standard Webhooks signers sign is handled',
                    handled(a) and j(a).get('id') == 'msg_check_0001' and str(j(a).get('timestamp')) == str(now)
                    and j(a).get('scheme') == 'standard' and count() == base + 1, str(a)[:300])
        good = standard_sig(body, 'msg_check_0002', now)
        results.add('hooks: of several signatures, as while a secret is changed, one that is right is enough',
                    handled(standard(body, 'msg_check_0002', when=now, signature='v1,%s v1,%s v1a,%s' % (
                        standard_sig(body, 'msg_check_0002', now, b'some other key'), good, 'x' * 86))), '')
        results.add('hooks: a signature that lost its "=" at the end is the same signature',
                    good.endswith('=') and handled(standard(body, 'msg_check_0003', when=now, signature='v1,' + standard_sig(
                        body, 'msg_check_0003', now).rstrip('='))), '')
        n = 100
        while True:
            n += 1
            made = standard_sig(body, 'msg_check_%04d' % n, now)
            if '+' in made and '/' in made:
                break
        results.add('hooks: and one written in the letters that suit an address',
                    handled(standard(body, 'msg_check_%04d' % n, when=now, signature='v1,' + made.replace('+', '-').replace('/', '_'))), made)
        ran = count()
        mark = log_mark()
        unsigned('hooks: a delivery with no id is refused, since the id is signed',
                 standard(body, 'msg_check_0004', sent_id=False), 'no webhook-id header came', mark)
        unsigned('hooks: one that names another id than was signed', standard(body, 'msg_check_0004', sent_id='msg_check_0005'))
        unsigned('hooks: one that names another time', standard(body, 'msg_check_0004', when=now, sent_when=now + 1))
        unsigned('hooks: one signed right ten minutes ago', standard(body, 'msg_check_0004', when=now - 600), 'its time is', mark)
        unsigned('hooks: one with a signature of another kind alone',
                 standard(body, 'msg_check_0004', when=now, signature='v2,' + standard_sig(body, 'msg_check_0004', now)),
                 'header has no signature in it', mark)
        unsigned('hooks: one signed with the secret taken as text, not as the bytes it stands for',
                 standard(body, 'msg_check_0004', key=base64.b64encode(standard_bytes)))
        results.add('hooks: none of them was handled', count() == ran, str(count() - ran))
        base = count()
        results.add('hooks: a delivery sent again under its id is not handled again',
                    standard(body, 'msg_check_0001').body == a.body and count() == base, str(count() - base))
        results.add('hooks: a secret written without "whsec_" before it signs as well',
                    handled(standard(body, 'msg_check_0006', key=bare_bytes, page='/stdbare.lc')) and count() == base + 1, '')
        mark = log_mark()
        a = standard(body, 'msg_check_0007', page='/stdbad.lc')
        results.add('hooks: a secret that is no base64 is the server\'s mistake: the service is told to come again, the log says why',
                    a.status == 500 and a.code == 'internal' and logged('the secret standard-bad is not base64', mark)
                    and count() == base + 1, str(a))

        # ---- any other service that signs with HMAC-SHA256
        base = count()
        order = json.dumps({'event': {'id': 'ord-771', 'kind': 'orders/create'}, 'id': 'outer'}).encode('utf-8')
        a = signed('/shop.lc', order, 'base64', header='X-Shop-Hmac-Sha256', more={'X-Shop-Webhook-Id': 'b54557e4-bdd9-4b37-8a5f'})
        results.add('hooks: a signature in a header the page names, written in base64, with the id in another',
                    handled(a) and j(a).get('id') == 'b54557e4-bdd9-4b37-8a5f' and j(a).get('scheme') == 'hmac'
                    and signed('/shop.lc', order, 'base64', header='X-Shop-Hmac-Sha256',
                               more={'X-Shop-Webhook-Id': 'b54557e4-bdd9-4b37-8a5f'}).body == a.body and count() == base + 1, str(a)[:300])
        unsigned('hooks: the same written in hex is not what the page said',
                 signed('/shop.lc', order, 'hex', header='X-Shop-Hmac-Sha256'))
        now = int(time.time())

        def slack(body, when, sent=None, key=hmac_key):
            headers = {'X-Slack-Signature': 'v0=' + hook_mac(key, ('v0:%d:' % when).encode('ascii') + body),
                       'Content-Type': 'application/x-www-form-urlencoded'}
            if sent is not False:
                headers['X-Slack-Request-Timestamp'] = str(when if sent is None else sent)
            return deliver('/slack.lc', body, headers)

        a = slack(b'token=x&command=%2Fweather&text=94070', now)
        results.add('hooks: what was signed may be more than the body: a time from a header and words around it, as Slack signs',
                    handled(a) and str(j(a).get('timestamp')) == str(now) and (j(a).get('form') or {}).get('command') == '/weather'
                    and str((j(a).get('form') or {}).get('text')) == '94070', str(a)[:300])
        mark = log_mark()
        unsigned('hooks: its time changed', slack(b'token=x', now, sent=now - 1))
        unsigned('hooks: its time left out', slack(b'token=x', now, sent=False), 'no time came with the signature', mark)
        unsigned('hooks: its time old', slack(b'token=x', now - 400), 'its time is', mark)
        ms = int(time.time() * 1000)

        def millis(when):
            return signed('/ms.lc', order, before=('%d.' % when).encode('ascii'), more={'X-Time': str(when)})

        a = millis(ms)
        results.add('hooks: a time counted in thousandths of a second is taken as one',
                    handled(a) and str(j(a).get('timestamp')) == str(ms // 1000), str(a)[:300])
        unsigned('hooks: and is too old as any other, at the seconds the page allows', millis(ms - 90 * 1000), 'more than the 60 allowed')
        a = signed('/url.lc', order, 'base64', before=b'https://example.test/hooks/square')
        results.add('hooks: the page\'s address signed with the body, as Square signs', handled(a), str(a)[:300])
        unsigned('hooks: another address signed', signed('/url.lc', order, 'base64', before=b'https://example.test/hooks/other'))
        a = signed('/idsigned.lc', order, before=b'id-9:', after=b':id-9', more={'X-Id': 'id-9'})
        results.add('hooks: the id signed with the body, before it and after', handled(a) and j(a).get('id') == 'id-9', str(a)[:300])
        a = signed('/idsigned.lc', order, before=b'{url}{timestamp}{id}:', after=b':{url}{timestamp}{id}', more={'X-Id': '{url}{timestamp}{id}'})
        results.add('hooks: an id is put in as it is: one that looks like a place of the page\'s text is those letters',
                    handled(a) and j(a).get('id') == '{url}{timestamp}{id}', str(a)[:300])
        mark = log_mark()
        unsigned('hooks: another id than was signed', signed('/idsigned.lc', order, before=b'id-9:', after=b':id-9', more={'X-Id': 'id-8'}))
        unsigned('hooks: no id where it is signed', signed('/idsigned.lc', order, before=b':', after=b':'), 'no X-Id header came', mark)
        base = count()
        a = signed('/nested.lc', order)
        results.add('hooks: the id taken from a field inside the body, and the delivery handled once by it',
                    handled(a) and j(a).get('id') == 'ord-771' and signed('/nested.lc', order).body == a.body and count() == base + 1,
                    str(a)[:300])
        base = count()
        no_field = json.dumps({'event': ['ord-771'], 'id': 'outer'}).encode('utf-8')
        results.add('hooks: where the field is not there, the delivery has no id and is handled each time',
                    not (signed('/nested.lc', no_field).json or {'id': 1}).get('id') and handled(signed('/nested.lc', no_field))
                    and count() == base + 2, str(count() - base))
        base = count()
        long_field = json.dumps({'event': {'id': 'x' * 300}}).encode('utf-8')
        two_lines = json.dumps({'event': {'id': 'a\nb'}}).encode('utf-8')
        results.add('hooks: an id in the body that is longer than any service\'s, or more than a line, is none',
                    not j(signed('/nested.lc', long_field)).get('id') and handled(signed('/nested.lc', long_field))
                    and not j(signed('/nested.lc', two_lines)).get('id') and handled(signed('/nested.lc', two_lines))
                    and count() == base + 4, str(count() - base))
        a = signed('/hexkey.lc', order, key=bytes(range(32)))
        results.add('hooks: a secret written in hex whose bytes are the key', handled(a), str(a)[:300])
        unsigned('hooks: the same secret taken as text', signed('/hexkey.lc', order, key=hex_key))
        mark = log_mark()
        a = signed('/hexbad.lc', order)
        results.add('hooks: a secret that is no hex where the page says hex is the server\'s mistake',
                    a.status == 500 and a.code == 'internal' and logged('the secret hex-bad is not hex', mark), str(a))
        base = count()
        results.add('hooks: the plainest: the body signed, in hex, in one header; handled each time, having no id',
                    handled(signed('/plain.lc', order)) and handled(signed('/plain.lc', order)) and count() == base + 2
                    and not j(signed('/plain.lc', order)).get('id'), str(count() - base))
        unsigned('hooks: its signature with a space in it', deliver('/plain.lc', order, {'X-Signature': hook_mac(hmac_key, order)[:32] + ' '
                                                                                    + hook_mac(hmac_key, order)[32:]}))
        unsigned('hooks: its signature cut short', deliver('/plain.lc', order, {'X-Signature': hook_mac(hmac_key, order)[:62]}))
        unsigned('hooks: an empty signature', deliver('/plain.lc', order, {'X-Signature': ''}))
        unsigned('hooks: the signature of an empty key', signed('/plain.lc', order, key=b''))

        # ---- a service that signs nothing and sends a secret
        base = count()
        mark = log_mark()
        a = deliver('/tok.lc', order, {'X-Gitlab-Token': token_key, 'X-Gitlab-Event-UUID': 'uuid-1', 'Content-Type': 'application/json'})
        results.add('hooks: a delivery that brings the secret itself in the header the page names is handled',
                    handled(a) and j(a).get('scheme') == 'token' and j(a).get('id') == 'uuid-1' and count() == base + 1, str(a)[:300])
        results.add('hooks: the secret is not handed on to the handler with the other headers',
                    handled(a) and 'x-gitlab-token' not in (j(a).get('headers') or {'x-gitlab-token': 1}) and j(a)['headers'].get('x-gitlab-event-uuid') == 'uuid-1'
                    and token_key.encode('ascii') not in a.body, str(a)[:300])
        results.add('hooks: the second secret the page names is taken too, and a delivery sent again is handled once',
                    handled(deliver('/tok.lc', order, {'X-Gitlab-Token': token_new, 'X-Gitlab-Event-UUID': 'uuid-2'}))
                    and deliver('/tok.lc', order, {'X-Gitlab-Token': token_key, 'X-Gitlab-Event-UUID': 'uuid-1'}).body == a.body
                    and count() == base + 2, str(count() - base))
        unsigned('hooks: a wrong secret is refused', deliver('/tok.lc', order, {'X-Gitlab-Token': token_key[:-1] + 'b'}),
                 'header does not hold the secret', mark)
        unsigned('hooks: the secret with more after it', deliver('/tok.lc', order, {'X-Gitlab-Token': token_key + 'x'}))
        unsigned('hooks: the secret in other letters', deliver('/tok.lc', order, {'X-Gitlab-Token': token_key.upper()}))
        unsigned('hooks: both secrets, as the page lists them', deliver('/tok.lc', order, {'X-Gitlab-Token': token_key + ', ' + token_new}))
        unsigned('hooks: none', deliver('/tok.lc', order, {'Content-Type': 'application/json'}), 'no X-Gitlab-Token header came', mark)
        results.add('hooks: and nothing ran for them', count() == base + 2, str(count() - base))

        # ---- the kit's own sender ("remote_kit.py hook"), for trying a handler out
        base = count()
        url = 'http://127.0.0.1:%d' % port
        sent = []
        for page, name, scheme, more in (
                ('/pay.lc', 'stripe-key', 'stripe', {}),
                ('/gh.lc', 'github-key', 'github', {}),
                ('/std.lc', 'standard-key', 'standard', {}),
                ('/stdbare.lc', 'standard-bare', 'standard', {}),
                ('/shop.lc', 'hmac-key', 'hmac', {'header': 'X-Shop-Hmac-Sha256', 'encoding': 'base64'}),
                ('/slack.lc', 'hmac-key', 'hmac', {'header': 'X-Slack-Signature', 'prefix': 'v0='}),
                ('/plain.lc', 'hmac-key', 'hmac', {'header': 'X-Signature'}),
                ('/tok.lc', 'token-new', 'token', {'header': 'X-Gitlab-Token'})):
            try:
                status, answer, made = remote_kit.hook(url + page, kit, name, scheme, **more)
            except remote_kit.KitError as e:
                status, answer, made = 0, str(e).encode('utf-8'), None
            sent.append((page, status, answer[:80]))
        # (Slack signs the time with the body, which the tool's plain hmac does not: refused, as the page says)
        results.add('hooks: the kit\'s own sender signs a delivery that each page takes, in every scheme',
                    [status for _, status, _ in sent] == [200, 200, 200, 200, 200, 401, 200, 200] and count() == base + 7, str(sent))
        base = count()
        try:
            one = remote_kit.hook(url + '/gh.lc', kit, 'github-key', 'github', delivery_id='kit-twice')
            two = remote_kit.hook(url + '/gh.lc', kit, 'github-key', 'github', delivery_id='kit-twice')
            other = remote_kit.hook(url + '/gh.lc', kit, 'stripe-key', 'github')
        except remote_kit.KitError as e:
            one = two = other = (0, str(e).encode('utf-8'), None)
        results.add('hooks: an id given twice shows a delivery handled once, and another secret a delivery refused',
                    one[0] == 200 and two == one and one[2] == 'kit-twice' and other[0] == 401 and count() == base + 1,
                    '%s %s %s' % (one, two, other))
        went = []
        for where, name, scheme, more in (
                ('http://example.test/tok.lc', 'token-key', 'token', {'header': 'X-Gitlab-Token'}),
                (url + '/gh.lc', 'no-such-key', 'github', {}),
                (url + '/plain.lc', 'hmac-key', 'hmac', {}),
                (url + '/plain.lc', 'hmac-key', 'hmac', {'header': 'X Signature'}),
                (url + '/gh.lc', 'github-key', 'paypal', {}),
                (url + '/stdbad.lc', 'standard-bad', 'standard', {}),
                (url + '/pay.lc', 'stripe-key', 'stripe', {'body': b'{}', 'delivery_id': 'x'}),
                ('ftp://127.0.0.1/gh.lc', 'github-key', 'github', {})):
            try:
                remote_kit.hook(where, kit, name, scheme, **more)
                went.append('%s %s' % (where, scheme))
            except remote_kit.KitError:
                pass
        results.add('hooks: it sends nothing where it cannot sign, and never the secret itself to another computer in the clear',
                    not went and count() == base + 1, str(went))

        # ---- a page that is written wrong runs nothing, and says so in the log
        base = count()
        wrong = []
        for number, (lines, why) in enumerate((
                ('remoteServeHook "echoEvent", "github-key", "paypal"', 'the third parameter is a scheme\'s name'),
                ('remoteServeHook "echoEvent", "github-key"', 'the third parameter is a scheme\'s name'),
                ('put "X-Sig" into tOptions["header"]\nremoteServeHook "echoEvent", "github-key", "github", tOptions',
                 'the scheme github has no option header'),
                ('put "5" into tOptions["tolerence"]\nremoteServeHook "echoEvent", "stripe-key", "stripe", tOptions',
                 'the scheme stripe has no option tolerence'),
                ('remoteServeHook "echoEvent", "hmac-key", "hmac"', 'the scheme hmac needs the option header'),
                ('remoteServeHook "echoEvent", "token-key", "token"', 'the scheme token needs the option header'),
                ('remoteServeHook "echoEvent", "hmac-key", "hmac", "X-Signature"', 'the fourth parameter is an array of options'),
                ('put "X Sig" into tOptions["header"]\nremoteServeHook "echoEvent", "hmac-key", "hmac", tOptions',
                 'the option header is the name of a header'),
                ('put "X-Sig" into tOptions["header"]\nput "a" into tOptions["prefix"]["b"]\n'
                 'remoteServeHook "echoEvent", "hmac-key", "hmac", tOptions', 'the option prefix is a text'),
                ('put "X-Sig" into tOptions["header"]\nput "{timestamp}" into tOptions["signed"]\n'
                 'remoteServeHook "echoEvent", "hmac-key", "hmac", tOptions', 'the option signed has {body} in it once'),
                ('put "X-Sig" into tOptions["header"]\nput "{body}{body}" into tOptions["signed"]\n'
                 'remoteServeHook "echoEvent", "hmac-key", "hmac", tOptions', 'the option signed has {body} in it once'),
                ('put "X-Sig" into tOptions["header"]\nput "{timestamp}.{body}" into tOptions["signed"]\n'
                 'remoteServeHook "echoEvent", "hmac-key", "hmac", tOptions', 'the option timestampHeader names the header it comes in'),
                ('put "X-Sig" into tOptions["header"]\nput "X-Time" into tOptions["timestampHeader"]\n'
                 'remoteServeHook "echoEvent", "hmac-key", "hmac", tOptions', 'a time that was not signed says nothing'),
                ('put "X-Sig" into tOptions["header"]\nput "{id}{body}" into tOptions["signed"]\n'
                 'remoteServeHook "echoEvent", "hmac-key", "hmac", tOptions', 'the option idHeader names the header it comes in'),
                ('put "X-Sig" into tOptions["header"]\nput "{url}{body}" into tOptions["signed"]\n'
                 'remoteServeHook "echoEvent", "hmac-key", "hmac", tOptions', 'the option url is this page\'s address'),
                ('put "X-Sig" into tOptions["header"]\nput "{body}{nonce}" into tOptions["signed"]\n'
                 'remoteServeHook "echoEvent", "hmac-key", "hmac", tOptions', 'the option signed knows {body}, {timestamp}, {id} and {url}'),
                ('put "0" into tOptions["tolerance"]\nremoteServeHook "echoEvent", "stripe-key", "stripe", tOptions',
                 'the option tolerance is seconds, from 1 to 86400'),
                ('put "soon" into tOptions["tolerance"]\nremoteServeHook "echoEvent", "stripe-key", "stripe", tOptions',
                 'the option tolerance is seconds, from 1 to 86400'),
                ('put "X-Sig" into tOptions["header"]\nput "base32" into tOptions["encoding"]\n'
                 'remoteServeHook "echoEvent", "hmac-key", "hmac", tOptions', 'the option encoding is hex or base64'),
                ('put "X-Sig" into tOptions["header"]\nput "rot13" into tOptions["secretEncoding"]\n'
                 'remoteServeHook "echoEvent", "hmac-key", "hmac", tOptions', 'the option secretEncoding is text, base64 or hex'),
                ('put "X-Sig" into tOptions["header"]\nput "a..b" into tOptions["idField"]\n'
                 'remoteServeHook "echoEvent", "hmac-key", "hmac", tOptions', 'the option idField is a field\'s name'),
                ('remoteServeHook "noSuchEvent", "github-key", "github"', 'the application script has no handler noSuchEvent'),
                ('remoteServeHook "seen", "github-key", "github"', 'the application script has no handler seen'),
                ('remoteServeHook "echo Event", "github-key", "github"', 'the first parameter is the name of a handler'),
                ('remoteServeHook "", "github-key", "github"', 'the first parameter is the name of a handler'),
                ('remoteServeHook "echoEvent", "no-such-key", "github"', 'there is no secret named no-such-key'),
                ('remoteServeHook "echoEvent", "github-key, no-such-key", "github"', 'there is no secret named no-such-key'),
                ('remoteServeHook "echoEvent", "", "github"', 'the second parameter is the name of a secret'),
                ('remoteServeHook "echoEvent", " , ", "github"', 'the second parameter is the name of a secret'))):
            name = 'wrong%d.lc' % number
            with open(os.path.join(kit, 'site', name), 'w', encoding='utf-8', newline='\n') as f:
                f.write(HOOK_PAGE % lines)
            mark = log_mark()
            # (signed or not: what is wrong with the page is found before the request is looked at)
            a = github(push, page='/' + name, delivery='wrong-%d' % number) if number % 2 else deliver('/' + name, push, {})
            if not (a.status == 500 and a.code == 'internal' and logged('remoteServeHook', mark) and logged(why, mark)):
                wrong.append('%s: %s; wanted "%s" in the log, which has: %s' % (lines, a, why, t.log_text()[mark:][-300:]))
        results.add('hooks: a page that names a scheme, an option, a handler or a secret there is not is answered 500, '
                    'and the log says what to put right', not wrong, '\n'.join(wrong))
        with open(os.path.join(kit, 'site', 'noapp.lc'), 'w', encoding='utf-8', newline='\n') as f:
            f.write(HOOK_PAGE.replace('remoteApp "../private/hook-app.livecodescript"\n', '')
                    % 'remoteServeHook "echoEvent", "github-key", "github"')
        mark = log_mark()
        a = github(push, page='/noapp.lc')
        results.add('hooks: and a page that names no application', a.status == 500 and a.code == 'internal'
                    and logged('remoteServeHook before remoteApp', mark), str(a))
        results.add('hooks: none of them ran anything, or kept anything', count() == base and not claims()
                    and not any(os.path.exists(record_of('echoEvent', 'wrong-%d' % n)) for n in range(40)), str(count() - base))

        # ---- what is refused before anything is looked at
        base = count()
        a = deliver('/gh.lc', None, {}, method='GET')
        results.add('hooks: a GET is refused, with what is allowed', a.status == 405 and a.code == 'method' and a.header('Allow') == ['POST'], str(a))
        a = deliver('/gh.lc', None, {'X-Hub-Signature-256': 'sha256=' + hook_mac(github_key, b'')}, method='PUT')
        results.add('hooks: and any other way of asking', a.status == 405, str(a))
        a = deliver('/gh.lc', None, {'X-Hub-Signature-256': 'sha256=' + hook_mac(github_key, b'')})
        results.add('hooks: a POST that says nothing of its length is refused', a.status == 411 and a.code == 'length', str(a))
        large = json.dumps({'id': 'big', 'filler': 'x' * 3000}).encode('utf-8')
        a = signed('/small.lc', large)
        results.add('hooks: a delivery longer than the page allows is refused unread', a.status == 413 and a.code == 'too_large', str(a))
        results.add('hooks: one within it is handled', handled(signed('/small.lc', order)) and count() == base + 1, str(count() - base))
        base = count()
        clear_of_window_end(600, 30)
        answers = [deliver('/limit.lc', order, {'X-Signature': 'f' * 64}).status for _ in range(3)]
        a = signed('/limit.lc', order)
        results.add('hooks: the limit on all requests counts the unsigned ones, and holds a signed one off with when to come again',
                    answers == [401, 401, 401] and a.status == 429 and a.code == 'too_many' and len(a.header('Retry-After')) == 1
                    and a.header('Retry-After')[0].isdigit() and count() == base, '%s %s' % (answers, a))
        a = send(port, path='/gh.lc', call='countEvents')
        unsigned('hooks: a call sent to a webhook\'s page is an unsigned request', a)
        a = send(port, path='/gh.lc', call='echoEvent', params=[{'body': 'x'}])
        unsigned('hooks: so is one that names the handler', a)
        a = github(push, page='/calls.lc')
        results.add('hooks: a delivery sent to the page for calls is no call', a.status == 400 and a.code == 'not_a_call', str(a))
        a = call('paymentEvent', {'id': 'evt_forged', 'json': {'type': 'payment_intent.succeeded'}})
        results.add('hooks: a webhook\'s handler is no call of the page for clients: a client cannot tell it of a payment',
                    a.status == 404 and a.code == 'no_such_call' and count() == base, str(a))

        # ---- what the handler does
        base = count()
        challenge = json.dumps({'challenge': '3eZbrw1aBm2rZgRNFdxV2595E9CY3gmdALWMmHkvFXO7tYXAYM8P'}).encode('utf-8')
        a = github(challenge, page='/text.lc', delivery='text-1')
        results.add('hooks: a handler that returns a text answers it as text',
                    a.status == 200 and a.body == b'challenge: 3eZbrw1aBm2rZgRNFdxV2595E9CY3gmdALWMmHkvFXO7tYXAYM8P'
                    and a.header('Content-Type') == ['text/plain; charset=utf-8'], '%s %s' % (a, a.headers))
        again = github(challenge, page='/text.lc', delivery='text-1')
        results.add('hooks: and is answered so again when the delivery comes again',
                    again.status == 200 and again.body == a.body and again.header('Content-Type') == ['text/plain; charset=utf-8']
                    and count() == base + 1, '%s %s' % (again, again.headers))
        base = count()
        a = github(push, page='/loud.lc', delivery='loud-1')
        results.add('hooks: a handler written as a command is answered a plain "handled", whatever it leaves or returns',
                    a.status == 200 and a.body == plain_ok and github(push, page='/loud.lc', delivery='loud-1').body == plain_ok
                    and count() == base + 1, str(a))
        a = github(push, page='/quiet.lc')
        results.add('hooks: and so is a function that returns nothing', a.status == 200 and a.body == plain_ok
                    and a.header('Content-Type') == ['application/json; charset=utf-8'] and count() == base + 2, str(a))
        base = count()
        a = github(push, page='/failing.lc', delivery='fail-1')
        refused(results, 'hooks: a handler that refuses with remoteFail is answered 422 with its code', a, 422, 'not_now')
        results.add('hooks: and its words', err(a).get('message') == 'The shop is closed.', str(a))
        results.add('hooks: nothing is kept of it, so that the delivery is handled when it is sent again',
                    not os.path.exists(record_of('failingEvent', 'fail-1')) and not claims()
                    and github(push, page='/failing.lc', delivery='fail-1').status == 422 and count() == base + 2, str(count() - base))
        base = count()
        mark = log_mark()
        a = github(push, page='/broken.lc', delivery='broken-1')
        results.add('hooks: a handler that stops with an error is answered 500 with a reference, the error in the log',
                    a.status == 500 and a.code == 'internal' and err(a).get('ref') and logged('hook brokenEvent', mark)
                    and logged(err(a)['ref'], mark) and b'brokenEvent' not in a.body and b'divide' not in a.body.lower(), str(a))
        results.add('hooks: and is run again when the delivery is sent again',
                    github(push, page='/broken.lc', delivery='broken-1').status == 500 and count() == base + 2 and not claims()
                    and not os.path.exists(record_of('brokenEvent', 'broken-1')), str(count() - base))
        base = count()
        one = github(push, page='/flaky.lc', delivery='flaky-1')
        two = github(push, page='/flaky.lc', delivery='flaky-1')
        three = github(push, page='/flaky.lc', delivery='flaky-1')
        results.add('hooks: a delivery whose handler failed once is handled when it comes again, and then no more',
                    one.status == 500 and handled(two) and str(j(two).get('tries')) == '2' and three.body == two.body
                    and count() == base + 1, '%s / %s / %s' % (one, two, three))
        base = count()
        together = []

        def one_of_two():
            together.append(github(push, page='/slow.lc', delivery='slow-1'))

        threads = [threading.Thread(target=one_of_two) for _ in range(4)]
        for th in threads:
            th.start()
        for th in threads:
            th.join()
        results.add('hooks: four tries at one delivery at the same moment are handled once, and all answered',
                    count() == base + 1 and all(a.status == 200 for a in together) and len(set(a.body for a in together)) == 1
                    and not claims(), '%s ran, %s' % (count() - base, [str(a)[:80] for a in together]))

        # ---- a request that dies under its handler
        base = count()
        died = None
        try:
            died = github(push, page='/dying.lc', delivery='dying-1')
        except (http.client.HTTPException, OSError) as e:
            died = e
        claim = record_of('dyingEvent', 'dying-1') + '.run'
        results.add('hooks: a request that dies under its handler leaves its claim on the delivery',
                    not (isinstance(died, Answer) and died.status == 200) and os.path.isdir(claim) and claims() == [os.path.basename(claim)]
                    and not os.path.exists(record_of('dyingEvent', 'dying-1')), '%s %s' % (died, claims()))

        def sent_again():
            # The answer, and the seconds that it took. The server waits 8,
            # and 11 are too long. But on 1 January 2027 a Windows runner
            # stood still for 4 more in one of these, so what took too long
            # is sent once more: a server that waits too long does so again
            for _ in range(2):
                began = time.time()
                answer = github(push, page='/dying.lc', delivery='dying-1')
                seconds = time.time() - began
                if seconds < 11:
                    break
            return answer, seconds

        a, took = sent_again()
        refused(results, 'hooks: sent again at once, the delivery is taken for one still being worked on', a, 409, 'once_running')
        results.add('hooks: after eight seconds, with when to come again', 7 < took < 11 and a.header('Retry-After') == ['2'],
                    '%.1fs %s' % (took, a.headers))
        age(claim, 400)
        mark = mark_of(claim)
        os.makedirs(mark, exist_ok=True)
        a, took = sent_again()
        refused(results, 'hooks: a claim that another request is taking away this moment is left to it', a, 409, 'once_unfinished')
        results.add('hooks: after a wait for what that request leaves, and nothing is run, and its mark is not touched',
                    6 < took < 11 and count() == base and os.path.isdir(claim) and os.path.isdir(mark)
                    and claims() == sorted(os.path.basename(x) for x in (claim, mark)),
                    '%.1fs %s %s' % (took, count() - base, claims()))
        # (the mark of a request that died there counts for nothing
        # after a minute, and goes with the claim)
        age(mark, 100)
        together = []

        def one_of_these():
            together.append(github(push, page='/dying.lc', delivery='dying-1'))

        threads = [threading.Thread(target=one_of_these) for _ in range(4)]
        for th in threads:
            th.start()
        for th in threads:
            th.join()
        a = together[0]
        results.add('hooks: once the claim is old, the request long gone, the delivery sent again is handled: a service sends until it is',
                    handled(a) and j(a).get('what') == 'dying' and not claims()
                    and os.path.isfile(record_of('dyingEvent', 'dying-1')), '%s %s' % (a, claims()))
        results.add('hooks: by one of four tries that come at the same moment, and all are answered with what that one made',
                    count() == base + 1 and all(x.status == 200 for x in together) and len(set(x.body for x in together)) == 1,
                    '%s ran, %s' % (count() - base, [str(x)[:70] for x in together]))
        results.add('hooks: and once', github(push, page='/dying.lc', delivery='dying-1').body == a.body and count() == base + 1, '')
        # (the same again, more at a time: the request that loses the
        # claim to another must look at what that one left, and not
        # tell the sender from what it saw before. One try in a few
        # went wrong before that was held.)
        wrong = []
        for n in range(2, 8):
            base = count()
            delivery = 'dying-%d' % n
            try:
                github(push, page='/dying.lc', delivery=delivery)
            except (http.client.HTTPException, OSError):
                pass
            claim = record_of('dyingEvent', delivery) + '.run'
            age(claim, 400)
            if n % 2 and os.path.isdir(claim):
                os.makedirs(mark_of(claim), exist_ok=True)
                age(mark_of(claim), 100)
            together = []

            def one_of_six(delivery=delivery, together=together):
                try:
                    together.append(github(push, page='/dying.lc', delivery=delivery))
                except (http.client.HTTPException, OSError) as e:
                    together.append(e)

            threads = [threading.Thread(target=one_of_six) for _ in range(6)]
            for th in threads:
                th.start()
            for th in threads:
                th.join()
            if not (count() == base + 1 and len(together) == 6 and all(isinstance(x, Answer) and x.status == 200 for x in together)
                    and len(set(x.body for x in together)) == 1 and not claims()):
                wrong.append('%s: %s ran, %s, left %s' % (delivery, count() - base, [str(x)[:60] for x in together], claims()))
        results.add('hooks: and so in six more rounds of six tries at a time, with and without a mark another request left',
                    not wrong, '; '.join(wrong)[:900])

        # ---- what a handler cannot do, and what it leaves
        base = count()
        mark = log_mark()
        a = github(push, page='/secret.lc', delivery='secret-1')
        results.add('hooks: an answer that holds a secret the handler asked for is not sent',
                    a.status == 500 and a.code == 'internal' and other_key.encode('ascii') not in a.body
                    and logged('the answer held the secret other-key', mark), str(a))
        results.add('hooks: and not kept', not os.path.exists(record_of('secretEvent', 'secret-1')) and not claims()
                    and github(push, page='/secret.lc', delivery='secret-1').status == 500 and count() == base + 2, str(count() - base))
        # ---- remoteLog: a handler's own line in the server's log
        mark = log_mark()
        a = call('noteOf', 'an order nobody has\nsecond line \x1b[31m red')
        results.add('hooks: remoteLog writes a handler\'s note to the log, as one line that says which call wrote it',
                    result(a) == 'noted' and logged('call noteOf: note: an order nobody has / second line  [31m red', mark)
                    and b'nobody has' not in a.body, '%s %s' % (a, t.log_text()[mark:][-300:]))
        mark = log_mark()
        a = call('noteOf', 'x' * 2500 + 'THE-END')
        results.add('hooks: a long note is cut at 2000 characters',
                    result(a) == 'noted' and logged('note: ' + 'x' * 2000, mark) and not logged('x' * 2001, mark)
                    and not logged('THE-END', mark), str(a))
        mark = log_mark()
        a = call('noteSecret')
        results.add('hooks: a note that holds a secret the request asked for is not written; the line names the secret',
                    result(a) == 'noted' and logged('note: (a line that held the secret other-key was not written)', mark)
                    and other_key not in t.log_text()[mark:], '%s %s' % (a, t.log_text()[mark:][-300:]))
        mark = log_mark()
        a = call('noteSecretLate')
        results.add('hooks: nor in part, when the cut would go through the secret',
                    result(a) == 'noted' and logged('note: (a line that held the secret other-key was not written)', mark)
                    and other_key[:8] not in t.log_text()[mark:] and not logged('xxxxxxxx', mark), '%s %s' % (a, t.log_text()[mark:][-300:]))
        mark = log_mark()
        a = call('noteOf', ['a', 'list'])
        results.add('hooks: a note is a text', a.status == 500 and a.code == 'internal' and logged('remoteLog: a text', mark), str(a))
        mark = log_mark()
        a = github(push, page='/noted.lc', delivery='noted-1')
        results.add('hooks: a webhook\'s handler writes its note the same way',
                    a.status == 200 and a.body == plain_ok
                    and logged('call hook notedEvent: note: an event for an order nobody has: noted-1', mark),
                    '%s %s' % (a, t.log_text()[mark:][-300:]))
        mark = log_mark()
        a = github(push, page='/signin.lc', delivery='signin-1')
        results.add('hooks: a handler cannot sign anyone in: there is nobody there',
                    a.status == 500 and a.code == 'internal' and not a.header('Set-Cookie')
                    and logged('remoteSignIn: not in the handler of a webhook', mark), '%s %s' % (a, a.headers))
        ada = call('signIn', 'ada')
        cookie = session_cookie(ada)[0]
        csrf = (ada.json or {}).get('csrf')
        was = result(call('whoAmI', cookie=cookie, token=csrf))
        a = github(push, page='/signout.lc', delivery='signout-1', more={'Cookie': cookie or ''})
        results.add('hooks: a session\'s cookie that comes with a delivery signs nobody in for the handler',
                    handled(a) and j(a).get('user') == '' and not a.header('Set-Cookie'), '%s %s' % (a, a.headers))
        results.add('hooks: a handler can end a user\'s sign-ins everywhere, as for an account that was closed, and that is kept like any',
                    was == 'ada' and result(call('whoAmI', cookie=cookie, token=csrf)) == ''
                    and os.path.isfile(record_of('signOutEvent', 'signout-1')), '%s' % was)
        a = github(push, page='/signoutself.lc', more={'Cookie': cookie or ''})
        b = github(push, page='/signoutself.lc')
        results.add('hooks: a handler that signs out signs nobody out and starts no session',
                    handled(a) and handled(b) and not a.header('Set-Cookie') and not b.header('Set-Cookie'),
                    '%s %s' % (a.headers, b.headers))
        base = count()
        a = github(push, page='/big.lc', delivery='big-1')
        again = github(push, page='/big.lc', delivery='big-1')
        results.add('hooks: an answer too long to keep is sent, and the delivery sent again is answered a plain "handled"',
                    a.status == 200 and a.body == b'0123456789' * 30000 and again.status == 200 and again.body == plain_ok
                    and again.header('Content-Type') == ['application/json; charset=utf-8'] and count() == base + 1,
                    '%s / %s' % (str(a)[:60], again))
        github(push, page='/lock.lc', delivery='lock-1')
        began = time.time()
        # (the next takes the same lock: it would wait ten seconds for one that was left)
        again = github(push, page='/lock.lc', delivery='lock-2')
        results.add('hooks: a handler that failed holding a store\'s lock holds nobody up',
                    again.status == 500 and time.time() - began < 4 and handled(github(push, delivery='after-lock')),
                    '%.1fs %s' % (time.time() - began, again))
        base = count()
        mark = log_mark()
        a = github(push, page='/nostate.lc', delivery='nostate-1')
        results.add('hooks: where nothing can be kept, a delivery with an id is not handled: the service is told to come again',
                    a.status == 500 and a.code == 'internal' and logged('no state folder', mark), str(a))
        a = github(push, page='/hour.lc', delivery='hour-1')
        head = head_of(record_of('echoEvent', 'hour-1'))
        until = int(head[1]) if len(head) > 1 and head[1].isdigit() else 0
        results.add('hooks: the onceLifetime option says how long a delivery is known', handled(a) and 3500 < until - time.time() <= 3600,
                    str(until - time.time()))
        base = count()
        set_until(record_of('echoEvent', 'hour-1'), time.time() - 5)
        results.add('hooks: past that time a delivery is new', handled(github(push, page='/hour.lc', delivery='hour-1'))
                    and count() == base + 1 and github(push, page='/hour.lc', delivery='hour-1').status == 200 and count() == base + 1,
                    str(count() - base))

        # ---- clearing away
        github(push, delivery='sweep-old')
        github(push, delivery='sweep-new')
        set_until(record_of('echoEvent', 'sweep-old'), time.time() - 5)
        age(record_of('echoEvent', 'sweep-old'), 2 * 86400)
        stale, fresh, lock_old, lock_new, left, held = (os.path.join(kept, n) for n in (
            'a' * 64 + '.run', 'b' * 64 + '.run', 'c' * 64 + '.run.old-1700000000-0123456789abcdef',
            'd' * 64 + '.run.old-1700000000-0123456789abcdef', 'e' * 64 + '.tmp', 'f' * 64 + '.run'))
        for folder in (stale, fresh, lock_old, lock_new, held):
            os.makedirs(folder, exist_ok=True)
        age(stale, 2 * 86400)
        age(held, 2 * 86400)
        # (a claim as old, that a request is taking away this moment)
        held_mark = mark_of(held)
        os.makedirs(held_mark, exist_ok=True)
        age(lock_old, 120)
        with open(left, 'wb') as f:
            f.write(b'half')
        age(left, 2 * 86400)
        before = len(records())
        tidied = call('tidy')
        results.add('hooks: remoteTidy clears the deliveries whose time is over and what dead requests left, and nothing else',
                    result(tidied) == 'tidied' and not os.path.exists(record_of('echoEvent', 'sweep-old'))
                    and os.path.isfile(record_of('echoEvent', 'sweep-new')) and not os.path.exists(stale) and os.path.isdir(fresh)
                    and not os.path.exists(lock_old) and os.path.isdir(lock_new) and not os.path.exists(left)
                    and len(records()) == before - 1, '%s %s' % (tidied, claims()))
        results.add('hooks: nor an old claim that a request is taking away at that moment, nor that request\'s mark',
                    os.path.isdir(held) and os.path.isdir(held_mark)
                    and claims() == sorted(os.path.basename(x) for x in (fresh, lock_new, held, held_mark)), str(claims()))
        for folder in (fresh, lock_new, held_mark, held):
            if os.path.isdir(folder):
                os.rmdir(folder)

        # ---- the audit file: a line a delivery
        open(audit, 'w').close()
        github(push, page='/audit.lc', delivery='audit-1')
        github(push, page='/audit.lc', delivery='audit-1')
        github(push, page='/audit.lc', key='not the key')
        with open(audit, encoding='utf-8') as f:
            lines = [line.rstrip('\n').split('\t') for line in f]
        results.add('hooks: the audit file has a line for each delivery, with the handler and how it was answered',
                    [(line[2], line[3], line[4]) for line in lines] ==
                    [('hook paymentEvent', '-', '200'), ('hook paymentEvent', '-', '200'), ('hook paymentEvent', '-', '401')]
                    and all(len(line) == 6 and line[5].isdigit() for line in lines), str(lines))
        results.add('hooks: no secret and no signature is in the log',
                    not any(x in t.log_text() for x in (stripe_key, stripe_new, github_key, hmac_key, token_key, token_new, other_key,
                                                        '757107ea0eb2509fc211221cce984b8a37570b6d7586c22c46f4379c8b043e17')), '')
    finally:
        t.close()


TOOLS_APP = os.path.join(HERE, 'remote-check', 'tools-app.livecodescript')
# (the lines before remoteServe)
TOOLS_PAGE = """<?lc
set the errorMode to "stderr"
start using stack "../private/jsoncodec.livecodescript"
start using stack "../private/beyond-remote-server.livecodescript"
remoteApp "../private/tools-app.livecodescript"
remoteExpose "useExtension,hasExtension,sodiumVersion,curlVersion,helpersInUse"
remoteExpose "hashOf,matches,signUp,signIn,userInfo"
remoteExpose "secretLength,hasSecret,secretOf,secretInside,secretKept"
remoteExpose "fetchIt,fetchWithKey,sendMail,mailReady"
remoteSetOption "maxRequestBytes", "400000"
remoteSetOption "rateLimit", "0"
remoteSetOption "passwordRounds", 100000
%s
remoteServe
?>
"""
SODIUM = 'org.openxtalk.library.sodium'
CURL = 'org.openxtalk.library.curl'


class Upstream(object):
    """Another server for remoteFetch to ask, which keeps what it was
    asked. With context it speaks TLS."""

    def __init__(self, context=None):
        self.seen = []
        self.elsewhere = ''
        outer = self

        class Handler(http.server.BaseHTTPRequestHandler):
            protocol_version = 'HTTP/1.1'

            def _go(self):
                length = int(self.headers.get('Content-Length') or 0)
                body = self.rfile.read(length) if length else b''
                headers = dict((k.lower(), v) for k, v in self.headers.items())
                outer.seen.append({'method': self.command, 'path': self.path, 'headers': headers, 'body': body})
                path = self.path.split('?')[0]
                status, kind, extra = 200, 'application/json', []
                out = json.dumps({'method': self.command, 'path': self.path, 'headers': headers,
                                  'body': base64.b64encode(body).decode('ascii')}).encode('utf-8')
                if path in ('/redirect', '/redirect307'):
                    status, out, extra = (302 if path == '/redirect' else 307), b'', [('Location', outer.elsewhere)]
                elif path == '/slow':
                    time.sleep(4)
                elif path == '/big':
                    kind, out = 'text/plain', b'x' * 300000
                elif path == '/missing':
                    status, kind, out = 404, 'text/plain', b'not here'
                elif path == '/binary':
                    kind, out = 'application/octet-stream', bytes(bytearray(range(256)))
                elif path == '/plain':
                    kind, out = 'text/plain; charset=utf-8', u'grüße'.encode('utf-8')
                elif path == '/badjson':
                    out = b'{not json'
                elif path == '/twice':
                    extra = [('Set-Cookie', 'a=1'), ('Set-Cookie', 'b=2')]
                if self.command == 'HEAD':
                    extra.append(('X-Head', 'yes'))
                self.send_response(status)
                self.send_header('Content-Type', kind)
                for k, v in extra:
                    self.send_header(k, v)
                self.send_header('Content-Length', str(len(out)))
                self.end_headers()
                if self.command != 'HEAD':
                    self.wfile.write(out)

            do_GET = do_POST = do_PUT = do_PATCH = do_DELETE = do_HEAD = _go

            def log_message(self, *a):
                pass

        self.httpd = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Handler)
        self.httpd.daemon_threads = True
        # (a caller that leaves in the middle, as one that does not
        # trust the certificate does, is nothing to print)
        self.httpd.handle_error = lambda request, address: None
        if context is not None:
            self.httpd.socket = context.wrap_socket(self.httpd.socket, server_side=True)
        self.port = self.httpd.server_address[1]
        threading.Thread(target=self.httpd.serve_forever, daemon=True).start()

    def last(self):
        return self.seen[-1] if self.seen else {}

    def close(self):
        self.httpd.shutdown()
        self.httpd.server_close()


class MailServer(object):
    """A mail server for remoteMail to hand a letter to, which keeps
    what it was given. mode: "smtps" (TLS from the first byte),
    "starttls" (TLS when asked for) or "plain" (none to be had)."""

    def __init__(self, mode, context=None, user='mailer', password='letter-box-9'):
        self.mode, self.context, self.user, self.password = mode, context, user, password
        self.letters, self.commands, self.auths, self.refuse = [], [], [], set()
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.sock.bind(('127.0.0.1', 0))
        self.sock.listen(8)
        self.port = self.sock.getsockname()[1]
        self.open = True
        threading.Thread(target=self._accept, daemon=True).start()

    def _accept(self):
        while self.open:
            try:
                conn, _ = self.sock.accept()
            except OSError:
                return
            threading.Thread(target=self._talk, args=(conn,), daemon=True).start()

    def _talk(self, conn):
        import ssl
        tls = False
        try:
            conn.settimeout(20)
            if self.mode == 'smtps':
                conn = self.context.wrap_socket(conn, server_side=True)
                tls = True
            f = conn.makefile('rb')

            def say(line):
                conn.sendall(line.encode('ascii') + b'\r\n')

            def b64line():
                return base64.b64decode(f.readline().strip())

            say('220 mail.test ESMTP')
            authed, letter = None, None
            while True:
                raw = f.readline()
                if not raw:
                    break
                line = raw.decode('latin-1').rstrip('\r\n')
                word = line.split(' ')[0].upper()
                self.commands.append((word, tls))
                if word in ('EHLO', 'HELO'):
                    lines = ['mail.test']
                    if self.mode == 'starttls' and not tls:
                        lines.append('STARTTLS')
                    lines.append('AUTH PLAIN LOGIN')
                    for i, text in enumerate(lines):
                        say('250%s%s' % ('-' if i < len(lines) - 1 else ' ', text))
                elif word == 'STARTTLS':
                    if self.mode != 'starttls' or tls:
                        say('502 no')
                        continue
                    say('220 go ahead')
                    conn = self.context.wrap_socket(conn, server_side=True)
                    tls = True
                    f = conn.makefile('rb')
                elif word == 'AUTH':
                    parts = line.split(' ')
                    kind = parts[1].upper() if len(parts) > 1 else ''
                    if kind == 'PLAIN':
                        if len(parts) > 2:
                            blob = base64.b64decode(parts[2])
                        else:
                            say('334 ')
                            blob = b64line()
                        fields = blob.split(b'\0')
                        got = (fields[-2].decode('utf-8'), fields[-1].decode('utf-8'))
                    elif kind == 'LOGIN':
                        if len(parts) > 2:
                            name = base64.b64decode(parts[2])
                        else:
                            say('334 VXNlcm5hbWU6')
                            name = b64line()
                        say('334 UGFzc3dvcmQ6')
                        got = (name.decode('utf-8'), b64line().decode('utf-8'))
                    else:
                        say('504 no')
                        continue
                    right = got == (self.user, self.password)
                    authed = right
                    self.auths.append({'user': got[0], 'password': got[1], 'tls': tls, 'right': right})
                    say('235 welcome' if right else '535 no')
                elif word == 'MAIL':
                    if authed is not True:
                        say('530 say who you are first')
                        continue
                    letter = {'from': line[len('MAIL FROM:'):].strip().split(' ')[0].strip('<>'), 'to': [], 'tls': tls}
                    say('250 ok')
                elif word == 'RCPT':
                    to = line[len('RCPT TO:'):].strip().split(' ')[0].strip('<>')
                    if letter is None or to in self.refuse:
                        say('550 nobody of that name')
                    else:
                        letter['to'].append(to)
                        say('250 ok')
                elif word == 'DATA':
                    if letter is None or not letter['to']:
                        say('503 no')
                        continue
                    say('354 go on')
                    data = b''
                    while True:
                        part = f.readline()
                        if not part or part == b'.\r\n':
                            break
                        data += part[1:] if part.startswith(b'..') else part
                    letter['data'] = data
                    self.letters.append(letter)
                    letter = None
                    say('250 kept')
                elif word == 'QUIT':
                    say('221 bye')
                    break
                elif word in ('RSET', 'NOOP'):
                    say('250 ok')
                else:
                    say('502 no')
        except (OSError, ssl.SSLError, ValueError, IndexError):
            pass
        finally:
            try:
                conn.close()
            except OSError:
                pass

    def close(self):
        self.open = False
        try:
            self.sock.close()
        except OSError:
            pass


def make_certificate(top):
    """A certificate for 127.0.0.1, and its key, made for this run with
    the machine's openssl: (cert, key), or None when there is none."""
    openssl = shutil.which('openssl')
    if not openssl:
        return None
    os.makedirs(top, exist_ok=True)
    cert, key = os.path.join(top, 'cert.pem'), os.path.join(top, 'key.pem')
    try:
        done = subprocess.run([openssl, 'req', '-x509', '-newkey', 'rsa:2048', '-nodes', '-keyout', key, '-out', cert,
                               '-days', '2', '-subj', '/CN=127.0.0.1', '-addext', 'subjectAltName=IP:127.0.0.1'],
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=120)
    except (OSError, subprocess.SubprocessError):
        return None
    if done.returncode != 0 or not os.path.isfile(cert) or not os.path.isfile(key):
        return None
    return cert, key


def kept_hash(kit, name):
    """The kind of hash the users' store keeps for name: "argon2id",
    "pbkdf2-sha256" or None, with the hash."""
    folder = hashlib.sha1(b'remote.users').hexdigest()
    record = os.path.join(kit, 'private', 'state', 'store', folder, hashlib.sha1(name.lower().encode('utf-8')).hexdigest() + '.rec')
    try:
        with open(record, 'rb') as f:
            data = f.read()
    except OSError:
        return None, None
    m = re.search(br'(\$argon2id\$[\x21-\x7e]+|pbkdf2-sha256\$[0-9a-f$]+)', data)
    if not m:
        return None, None
    text = m.group(1).decode('ascii')
    return ('argon2id' if text.startswith('$argon2id$') else 'pbkdf2-sha256'), text


def check_tools(engine, work, results, repo, extensions):
    """What a back end reaches for beyond the engine: extensions carried
    in the deployment, passwords kept as Argon2id, secrets, calls out to
    another server and mail through a mail server. extensions is the
    Extensions folder of a build (or of an installed OXT-Beyond)."""
    import ssl
    for name in (SODIUM, CURL, 'curlHelpers'):
        if remote_kit.extension_kind(os.path.join(extensions, name)) is None:
            results.add('tools: the extension %s is in %s' % (name, extensions), False, 'not there')
            return
    t = TryOut(engine, work, 'kit-tools', repo)
    servers = []
    try:
        port = t.port
        kit = t.kit
        private = os.path.join(kit, 'private')
        shutil.copyfile(TOOLS_APP, os.path.join(private, 'tools-app.livecodescript'))
        os.makedirs(os.path.join(private, 'no-extensions'))

        # --- the kit's tool: carrying extensions, keeping secrets
        carried = remote_kit.add_extension(kit, os.path.join(extensions, SODIUM))
        results.add('tools: an extension is carried into the deployment under its own name',
                    carried[0] == SODIUM and os.path.isfile(os.path.join(private, 'extensions', SODIUM, 'module.lcm')), str(carried))
        remote_kit.add_extension(kit, os.path.join(extensions, CURL))
        remote_kit.add_extension(kit, os.path.join(extensions, 'curlHelpers'))
        code = os.path.join(private, 'extensions', SODIUM, 'code')
        results.add('tools: only the libraries a server can load are carried, with the licences',
                    all(n.rsplit('-', 1)[-1] in remote_kit.SERVER_PLATFORMS for n in os.listdir(code))
                    and os.path.isdir(os.path.join(private, 'extensions', SODIUM, 'licenses'))
                    and not glob.glob(os.path.join(private, 'extensions', SODIUM, '*.lcb')), str(os.listdir(code)))
        remote_kit.set_secret(kit, 'Upstream', 'upstream-key-0123456789-abcdef\n')
        remote_kit.set_secret(kit, 'mail', 'letter-box-9')
        remote_kit.set_secret(kit, 'quoted', 'say "hi" \\ to / them')
        remote_kit.set_secret(kit, 'short', 'abc')
        remote_kit.set_secret(kit, 'gone', 'soon removed')
        secrets_file = os.path.join(private, 'remote-secrets.txt')
        results.add('tools: a secret is kept in a file for its owner alone, and a name can be taken out',
                    remote_kit.set_secret(kit, 'gone', None) and remote_kit.secret_names(kit) == ['mail', 'quoted', 'short', 'upstream']
                    and (os.name == 'nt' or stat.S_IMODE(os.stat(secrets_file).st_mode) == 0o600),
                    '%s %o' % (remote_kit.secret_names(kit), stat.S_IMODE(os.stat(secrets_file).st_mode)))
        for what, value in (('a name with a space', ('two words', 'x')), ('a value of two lines', ('n', 'a\nb')), ('no value', ('n', '  '))):
            try:
                remote_kit.set_secret(kit, *value)
                results.add('tools: the secret command refuses ' + what, False, 'kept')
            except remote_kit.KitError:
                results.add('tools: the secret command refuses ' + what, True)

        # --- the other servers
        made = make_certificate(os.path.join(work, 'tools-certificate'))
        context = None
        if made:
            context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
            context.load_cert_chain(made[0], made[1])
        else:
            results.skip('tools: no openssl to make a certificate with; nothing over TLS was checked')
        up, caught = Upstream(), Upstream()
        servers += [up, caught]
        up.elsewhere = 'http://127.0.0.1:%d/caught' % caught.port
        closed = _free_port()
        hosts = ['http://127.0.0.1:%d' % up.port, 'http://127.0.0.1:%d' % closed]
        tls_up = smtps = starttls = None
        if context:
            tls_up = Upstream(context)
            smtps, starttls = MailServer('smtps', context), MailServer('starttls', context)
            servers += [tls_up, smtps, starttls]
            hosts += ['https://127.0.0.1:%d' % tls_up.port, 'localhost:%d' % tls_up.port]
        plain = MailServer('plain')
        servers.append(plain)
        base = 'http://127.0.0.1:%d' % up.port
        ca = (made[0] if made else 'none.pem').replace('\\', '/')
        allowed = 'remoteSetOption "fetchHosts", "%s"' % '" & return & "'.join(hosts)
        mail = ('remoteSetOption "mailFrom", "desk@example.org"\nremoteSetOption "mailName", "The Desk"\n'
                'remoteSetOption "mailUser", "mailer"\nremoteSetOption "mailPassword", remoteSecret("mail")\n')
        no_ext = 'remoteSetOption "extensionsPath", "../private/no-extensions"'
        pages = {
            'tools.lc': allowed + '\nremoteSetOption "caFile", "%s"' % ca,
            'nocafile.lc': allowed,
            'nohosts.lc': '',
            'argon.lc': 'remoteSetOption "passwordScheme", "argon2id"',
            'argon3.lc': 'remoteSetOption "passwordScheme", "argon2id"\nremoteSetOption "signInTries", "3/600"',
            'badscheme.lc': 'remoteSetOption "passwordScheme", "md5"',
            'noext.lc': no_ext + '\n' + allowed,
            'argon-noext.lc': no_ext + '\nremoteSetOption "passwordScheme", "argon2id"',
            'secrets-in-site.lc': 'remoteSetOption "secretsFile", "secrets-here.txt"',
            'plainsmtp.lc': mail + 'remoteSetOption "mailServer", "smtp://127.0.0.1:%d"' % plain.port,
            'badmailserver.lc': mail + 'remoteSetOption "mailServer", "smtp://127.0.0.1:25/x?y"',
            'mail-noext.lc': mail + no_ext + '\nremoteSetOption "mailServer", "smtp://127.0.0.1:%d"' % plain.port,
        }
        if context:
            pages.update({
                'smtps.lc': mail + 'remoteSetOption "caFile", "%s"\nremoteSetOption "mailServer", "smtps://127.0.0.1:%d"' % (ca, smtps.port),
                'smtps-nocafile.lc': mail + 'remoteSetOption "mailServer", "smtps://127.0.0.1:%d"' % smtps.port,
                'starttls.lc': mail + 'remoteSetOption "caFile", "%s"\nremoteSetOption "mailServer", "smtp://127.0.0.1:%d"' % (ca, starttls.port),
                'wrongpass.lc': mail + 'remoteSetOption "mailPassword", "not the password"\nremoteSetOption "caFile", "%s"\n'
                                'remoteSetOption "mailServer", "smtps://127.0.0.1:%d"' % (ca, smtps.port),
            })
        for name, extra in pages.items():
            with open(os.path.join(kit, 'site', name), 'w', encoding='utf-8', newline='\n') as f:
                f.write(TOOLS_PAGE % extra)
        with open(os.path.join(kit, 'site', 'secrets-here.txt'), 'w', encoding='utf-8', newline='\n') as f:
            f.write('upstream = a-key-in-the-wrong-place\n')

        def call(name, *params, **kw):
            return send(port, path=kw.get('page', '/tools.lc'), call=name, params=list(params))

        def value(a):
            return (a.json or {}).get('result') if a.status == 200 else 'status %s: %s' % (a.status, a)

        def logged_since(mark):
            return '\n'.join(t.lines[mark:])

        def internal(label, a, said, mark, never=()):
            """A call that ended as a script error: nothing of it for the
            caller, and the reason in the log."""
            text = logged_since(mark)
            results.add(label, a.status == 500 and a.code == 'internal' and said in text
                        and not any(n in a.body.decode('utf-8', 'replace') for n in (said,) + tuple(never))
                        and not any(n in text for n in never), '%s / log: %s' % (a, text[-400:]))

        # --- extensions
        a = call('sodiumVersion')
        results.add('tools: an extension with a native library is loaded and called', str(value(a)).startswith('SodiumXT '), str(value(a)))
        if not str(value(a)).startswith('SodiumXT '):
            results.add('tools: the rest needs the extensions to load on this machine', False, t.log_text()[-600:])
            return
        a = call('curlVersion')
        results.add('tools: a second one beside it', 'libcurl/' in str(value(a)), str(value(a)))
        results.add('tools: the deployment says which extensions it carries',
                    value(call('hasExtension', SODIUM)) is True and value(call('hasExtension', 'org.openxtalk.library.nope')) is False
                    and value(call('hasExtension', '../private')) is False, '')
        a = call('helpersInUse')
        results.add('tools: a script library is put in use, once however often it is asked for', value(a) == 1, str(value(a)))
        for label, name, said in (('one the deployment does not carry', 'org.openxtalk.library.nope', 'the deployment has no extension'),
                                  ('a path', '../site', 'not the name of an extension'),
                                  ('a path with a folder', 'a/b', 'not the name of an extension'),
                                  ('a hidden folder', '.hidden', 'not the name of an extension'),
                                  ('no name', '', 'not the name of an extension'),
                                  ('a list', ['x'], 'not the name of an extension')):
            mark = len(t.lines)
            internal('tools: remoteUseExtension refuses ' + label, call('useExtension', name), said, mark)
        mark = len(t.lines)
        internal('tools: where the extensions folder holds none, a call that needs one ends in the log',
                 call('sodiumVersion', page='/noext.lc'), 'the deployment has no extension', mark)
        errors, _ = remote_kit.check(kit)
        results.add("tools: the kit's check finds nothing wrong with a deployment that carries extensions and secrets", not errors, str(errors))

        # --- passwords as Argon2id
        a = call('hashOf', 'correct horse', page='/argon.lc')
        argon = value(a)
        results.add('tools: with passwordScheme argon2id a password is kept as libsodium writes Argon2id',
                    isinstance(argon, str) and re.match(r'^\$argon2id\$v=19\$m=65536,t=2,p=1\$[A-Za-z0-9+/]{22}\$[A-Za-z0-9+/]{43}$', argon) is not None, str(argon))
        pbkdf = value(call('hashOf', 'correct horse'))
        results.add('tools: without it, as before', isinstance(pbkdf, str) and pbkdf.startswith('pbkdf2-sha256$100000$'), str(pbkdf))
        results.add('tools: a kept hash of either kind matches its password, whatever the page asks for now',
                    all(value(call('matches', 'correct horse', kept, page=page))['matches'] is True
                        and value(call('matches', 'wrong horse', kept, page=page))['matches'] is False
                        for kept in (argon, pbkdf) for page in ('/tools.lc', '/argon.lc')), '')
        heavy = '$argon2id$v=19$m=9999999,t=2,p=1$' + str(argon).split('$', 4)[-1]
        a = value(call('matches', 'correct horse', heavy))
        results.add('tools: a kept hash that asks for more memory than a gibibyte is not worked out',
                    isinstance(a, dict) and a['matches'] is False and a['milliseconds'] < 1000, str(a))
        tail = str(argon).split('$', 4)[-1]         # (its salt and hash)
        for bad in ('$argon2id$v=19$m=65536,t=99,p=1$' + tail, '$argon2id$', '$argon2id$v=19$m=65536,t=2,p=4$' + tail,
                    '$argon2i$v=19$m=65536,t=2,p=1$' + tail, str(argon) + '$', str(argon)[:-1] + '\n'):
            a = value(call('matches', 'correct horse', bad))
            if not (isinstance(a, dict) and a['matches'] is False):
                results.add('tools: a text that is no Argon2id hash of the kind matches nothing', False, '%s: %s' % (bad, a))
                break
        else:
            results.add('tools: a text that is no Argon2id hash of the kind matches nothing', True)

        info = value(call('signUp', 'ada', 'correct horse', page='/argon.lc'))
        results.add('tools: a user added by such a page has an Argon2id hash', kept_hash(kit, 'ada')[0] == 'argon2id', str(kept_hash(kit, 'ada')))
        a = value(call('signIn', 'ada', 'correct horse', page='/argon.lc'))
        results.add('tools: and signs in with the password', isinstance(a, dict) and a.get('user') == 'ada', str(a))
        refused(results, 'tools: and not with another', call('signIn', 'ada', 'wrong horse', page='/argon.lc'), 422, 'sign_in_failed')
        refused(results, 'tools: a name there is no user of is refused the same', call('signIn', 'nobody', 'correct horse', page='/argon.lc'), 422, 'sign_in_failed')
        value(call('signUp', 'grace', 'compiler 1952'))
        before = value(call('userInfo', 'grace'))
        old = kept_hash(kit, 'grace')
        a = value(call('signIn', 'grace', 'compiler 1952', page='/argon.lc'))
        new = kept_hash(kit, 'grace')
        results.add('tools: a user of before signs in through the page that asks for Argon2id, and the hash is made anew as one',
                    isinstance(a, dict) and a.get('user') == 'grace' and old[0] == 'pbkdf2-sha256' and new[0] == 'argon2id', '%s %s %s' % (a, old, new))
        results.add('tools: nothing else of the record changed', value(call('userInfo', 'grace')) == before, '%s / %s' % (before, value(call('userInfo', 'grace'))))
        a = value(call('signIn', 'grace', 'compiler 1952', page='/argon.lc'))
        results.add('tools: the next sign-in leaves the hash as it is', isinstance(a, dict) and kept_hash(kit, 'grace') == new, str(kept_hash(kit, 'grace')))
        refused(results, 'tools: a wrong password changes no hash', call('signIn', 'grace', 'compiler 1953', page='/argon.lc'), 422, 'sign_in_failed')
        results.add('tools: (the hash is still the one)', kept_hash(kit, 'grace') == new, '')
        a = value(call('signIn', 'grace', 'compiler 1952'))
        results.add('tools: a page that asks for PBKDF2 again signs the user in and makes the hash anew as that',
                    isinstance(a, dict) and a.get('user') == 'grace' and kept_hash(kit, 'grace')[0] == 'pbkdf2-sha256', '%s %s' % (a, kept_hash(kit, 'grace')))
        # the tries at an account are counted with Argon2id as without
        value(call('signUp', 'edsger', 'shortest path', page='/argon3.lc'))
        clear_of_window_end(600, 60)
        for _ in range(3):
            call('signIn', 'edsger', 'longest path', page='/argon3.lc')
        refused(results, 'tools: the tries at one account are counted with Argon2id too',
                call('signIn', 'edsger', 'shortest path', page='/argon3.lc'), 422, 'too_many_tries')
        mark = len(t.lines)
        internal('tools: a passwordScheme that is none is an error in the log', call('hashOf', 'x', page='/badscheme.lc'), 'the passwordScheme option is', mark)
        # a deployment that does not carry the extension
        mark = len(t.lines)
        internal('tools: Argon2id without the sodium extension: no password is kept, and the log says what is missing',
                 call('signUp', 'alan', 'halting problem', page='/argon-noext.lc'), 'needs the sodium extension', mark)
        mark = len(t.lines)
        value(call('signIn', 'grace', 'compiler 1952', page='/argon.lc'))        # (Argon2id again)
        refused(results, 'tools: an Argon2id hash cannot be checked without the extension: the answer is no',
                call('signIn', 'grace', 'compiler 1952', page='/noext.lc'), 422, 'sign_in_failed')
        results.add('tools: and the log says why', 'could not be checked' in logged_since(mark), logged_since(mark)[-300:])
        value(call('signUp', 'barbara', 'substitution'))
        mark = len(t.lines)
        a = value(call('signIn', 'barbara', 'substitution', page='/argon-noext.lc'))
        results.add('tools: a PBKDF2 user still signs in where Argon2id is asked for and cannot be made; the hash stays',
                    isinstance(a, dict) and a.get('user') == 'barbara' and kept_hash(kit, 'barbara')[0] == 'pbkdf2-sha256'
                    and 'left as it was' in logged_since(mark), '%s %s %s' % (a, kept_hash(kit, 'barbara'), logged_since(mark)[-300:]))

        # --- secrets
        key = 'upstream-key-0123456789-abcdef'
        results.add('tools: a handler reads a secret by name, in any case of its letters',
                    value(call('secretLength', 'upstream')) == len(key) and value(call('secretLength', 'UpStream')) == len(key), str(value(call('secretLength', 'upstream'))))
        results.add('tools: a value with quotes and slashes in it is read whole', value(call('secretLength', 'quoted')) == len('say "hi" \\ to / them'), '')
        results.add('tools: remoteHasSecret says whether there is one', value(call('hasSecret', 'upstream')) is True
                    and value(call('hasSecret', 'gone')) is False and value(call('hasSecret', 'no such name!')) is False, '')
        mark = len(t.lines)
        internal('tools: a secret there is none of ends the call in the log', call('secretKept', 'gone'), 'there is no secret named gone', mark)
        mark = len(t.lines)
        internal('tools: a name that is none also', call('secretKept', '../remote-secrets'), "a secret's name is", mark)
        results.add('tools: a call that asks for a secret and says nothing of it is answered', value(call('secretKept', 'upstream')) == 'kept', '')
        mark = len(t.lines)
        internal('tools: an answer that is a secret is not sent, and the log names the secret and not its value',
                 call('secretOf', 'upstream'), 'the answer held the secret upstream', mark, never=(key,))
        mark = len(t.lines)
        internal('tools: nor one with the secret deep inside it', call('secretInside', 'upstream'), 'the answer held the secret upstream', mark, never=(key,))
        mark = len(t.lines)
        internal('tools: nor one whose secret JSON writes with other characters', call('secretInside', 'quoted'), 'the answer held the secret quoted', mark,
                 never=('say \\"hi\\"',))
        results.add('tools: a value shorter than eight characters is not looked for (it would be found by chance)', value(call('secretOf', 'short')) == 'abc', '')
        mark = len(t.lines)
        internal('tools: a secrets file under the document root is refused', call('secretKept', 'upstream', page='/secrets-in-site.lc'),
                 'under the document root', mark, never=('a-key-in-the-wrong-place',))
        os.remove(os.path.join(kit, 'site', 'secrets-here.txt'))
        os.remove(os.path.join(kit, 'site', 'secrets-in-site.lc'))

        # --- calls out
        mark = len(t.lines)
        internal('tools: remoteFetch asks nobody until the page names a host', call('fetchIt', base + '/echo', page='/nohosts.lc'), 'no host may be asked', mark)
        results.add('tools: (nothing arrived)', not up.seen, str(up.seen))
        a = value(call('fetchIt', base + '/echo?x=1&y=two'))
        ok = isinstance(a, dict) and a.get('ok') is True and a.get('status') == 200
        results.add('tools: a listed host is asked, and the answer says ok, the status, the headers, the body, its text and its JSON',
                    ok and a['headers'].get('content-type') == 'application/json' and a['json']['path'] == '/echo?x=1&y=two'
                    and a['json']['method'] == 'GET' and json.loads(base64.b64decode(a['body']).decode('utf-8')) == a['json']
                    and json.loads(a['text']) == a['json'] and isinstance(a.get('milliseconds'), int), str(a)[:400])
        results.add('tools: it says who is asking, and sends nothing the handler did not give it',
                    ok and up.last()['headers'].get('user-agent', '').startswith('OXT-Beyond-Remote/')
                    and not [h for h in up.last()['headers'] if h in ('authorization', 'cookie', 'x-beyond-token', 'x-beyond-csrf', 'expect')], str(up.last()))
        word = u'grüße ☃'
        a = value(call('fetchIt', base + '/echo', {'json': {'word': word, 'n': 3, 'list': [1, 2]}, 'headers': {'X-Mine': 'a b'}}))
        sent = up.last()
        results.add('tools: a value is sent as JSON, in UTF-8, by POST, with the headers the handler gave',
                    sent.get('method') == 'POST' and sent['headers'].get('content-type') == 'application/json' and sent['headers'].get('x-mine') == 'a b'
                    and json.loads(sent['body'].decode('utf-8')) == {'word': word, 'n': 3, 'list': [1, 2]}, str(sent))
        a = value(call('fetchIt', base + '/echo', {'form': {'a b': 'x&y=z', u'ü': u'é+'}}))
        sent = up.last()
        results.add('tools: an array is sent as the fields of a web form',
                    sent['headers'].get('content-type') == 'application/x-www-form-urlencoded' and sent['body'] == b'a%20b=x%26y%3Dz&%C3%BC=%C3%A9%2B', str(sent))
        raw = bytes(bytearray(range(256)))
        a = value(call('fetchIt', base + '/echo', {'bodyBase64': base64.b64encode(raw).decode('ascii'), 'method': 'PUT'}))
        sent = up.last()
        results.add('tools: bytes are sent as they are, by the method asked for', sent.get('method') == 'PUT' and sent['body'] == raw
                    and sent['headers'].get('content-type') == 'application/octet-stream', str(sent)[:300])
        for method in ('PATCH', 'DELETE'):
            value(call('fetchIt', base + '/echo', {'method': method}))
            if up.last().get('method') != method:
                results.add('tools: PATCH and DELETE are sent as such', False, str(up.last()))
                break
        else:
            results.add('tools: PATCH and DELETE are sent as such', True)
        a = value(call('fetchIt', base + '/echo', {'method': 'head'}))
        results.add('tools: a HEAD has headers and no body', isinstance(a, dict) and a.get('status') == 200 and a['headers'].get('x-head') == 'yes'
                    and not a.get('body'), str(a))
        a = value(call('fetchIt', base + '/missing'))
        results.add('tools: a 404 is an answer that is not ok, with its text', isinstance(a, dict) and a.get('ok') is False and a.get('status') == 404
                    and a.get('text') == 'not here' and 'error' not in a, str(a))
        a = value(call('fetchIt', base + '/binary'))
        results.add('tools: bytes that are no text come as bytes alone', isinstance(a, dict) and base64.b64decode(a.get('body', '')) == raw
                    and 'text' not in a and 'json' not in a, str(a)[:200])
        a = value(call('fetchIt', base + '/plain'))
        results.add('tools: text comes as text also', isinstance(a, dict) and a.get('text') == u'grüße' and 'json' not in a, str(a))
        a = value(call('fetchIt', base + '/badjson'))
        results.add('tools: what is called JSON and is none has no json', isinstance(a, dict) and a.get('ok') is True and a.get('text') == '{not json' and 'json' not in a, str(a))
        a = value(call('fetchIt', base + '/twice'))
        results.add('tools: a header that came twice has both values, a line each', isinstance(a, dict) and a['headers'].get('set-cookie') == 'a=1\nb=2', str(a)[:300])

        # a redirect is the answer, and is followed nowhere
        for path, status in (('/redirect', 302), ('/redirect307', 307)):
            caught.seen[:] = []
            a = value(call('fetchWithKey', base + path))
            got = value(call('fetchIt', base + path, {'json': {'a': 1}, 'headers': {'Authorization': 'Bearer hand-made-key'}}))
            results.add('tools: a %d from the other server is the answer, with where it points' % status,
                        a == status and isinstance(got, dict) and got.get('status') == status and got.get('ok') is False
                        and got['headers'].get('location') == up.elsewhere, '%s %s' % (a, got))
            results.add('tools: and nothing goes where it points: no call, no key', not caught.seen, str(caught.seen))
        results.add('tools: the key from the secret reached the server the handler named',
                    any(s['headers'].get('authorization') == 'Bearer ' + key for s in up.seen), '')
        results.add('tools: of which the client is told the status alone', value(call('fetchWithKey', base + '/echo')) == 200, '')
        mark = len(t.lines)
        internal('tools: an answer of the other server that says the key back does not reach the client',
                 call('fetchWithKey', base + '/echo', True), 'the answer held the secret upstream', mark, never=(key,))

        # hosts
        caught.seen[:] = []
        elsewhere = 'http://127.0.0.1:%d' % caught.port
        for label, address in (('a host and port the page did not name', elsewhere + '/x'),
                               ('https where http was listed', 'https://127.0.0.1:%d/x' % up.port),
                               ('another name for the same machine', 'http://localhost:%d/echo' % up.port)):
            mark = len(t.lines)
            internal('tools: remoteFetch refuses ' + label, call('fetchIt', address), 'did not name this host', mark)
        seen_before = len(up.seen)
        for label, address in (('a name and password in the address', 'http://user:pw@127.0.0.1:%d/echo' % up.port),
                               ('a listed host written before an @', 'http://127.0.0.1:%d@127.0.0.1:%d/x' % (up.port, caught.port)),
                               ('a backslash', 'http://127.0.0.1:%d\\@127.0.0.1:%d/x' % (up.port, caught.port)),
                               ('a space', base + '/echo?a=b c'),
                               ('a line break and a header after it', base + '/echo\r\nX-Injected: 1'),
                               ('a file', 'file:///etc/passwd'),
                               ('another kind of server', 'ftp://127.0.0.1:%d/x' % up.port),
                               ('no host', 'http:///echo'),
                               ('a list', [base + '/echo'])):
            mark = len(t.lines)
            internal('tools: remoteFetch takes no address with ' + label, call('fetchIt', address), 'remoteFetch:', mark)
        results.add('tools: (none of those asked anybody)', not caught.seen and len(up.seen) == seen_before, '%s %s' % (caught.seen, up.seen[seen_before:]))
        for label, options in (('an option that is none', {'retries': 3}),
                               ('a body for a GET', {'method': 'GET', 'body': 'x'}),
                               ('two bodies', {'json': {'a': 1}, 'form': {'a': 1}}),
                               ('a method that is none', {'method': 'TRACE'}),
                               ('a Host header', {'headers': {'Host': 'elsewhere.example'}}),
                               ('a header with a line break', {'headers': {'X-A': 'one\r\nX-B: two'}}),
                               ('a header name with a colon', {'headers': {'X-A: b\r\nX-C': 'd'}}),
                               ('a timeout of a day', {'timeout': 86400}),
                               ('a timeout that is no number', {'timeout': 'soon'}),
                               ('more bytes than a file may have', {'maxBytes': 999999999999})):
            mark = len(t.lines)
            internal('tools: remoteFetch refuses ' + label, call('fetchIt', base + '/echo', options), 'remoteFetch:', mark)
        results.add('tools: (and asked nobody)', len(up.seen) == seen_before, str(up.seen[seen_before:]))

        # ends
        started = time.time()
        a = value(call('fetchIt', base + '/slow', {'timeout': 1}))
        took = time.time() - started
        results.add('tools: a server that takes too long is given up on at the timeout', isinstance(a, dict) and a.get('error') == 'timeout'
                    and a.get('ok') is False and a.get('status') == 0 and took < 3.5, '%s after %.1f s' % (a, took))
        a = value(call('fetchIt', base + '/big', {'maxBytes': 1000}))
        results.add('tools: an answer longer than maxBytes is not taken', isinstance(a, dict) and a.get('error') == 'too_long' and 'body' not in a, str(a)[:200])
        a = value(call('fetchIt', base + '/big'))
        results.add('tools: one within it is', isinstance(a, dict) and a.get('ok') is True and len(base64.b64decode(a.get('body', ''))) == 300000, str(a)[:120])
        a = value(call('fetchIt', 'http://127.0.0.1:%d/x' % closed))
        results.add('tools: a host that does not answer is no_connection', isinstance(a, dict) and a.get('error') == 'no_connection' and a.get('status') == 0, str(a))
        mark = len(t.lines)
        internal('tools: remoteFetch without the curl extension ends in the log, which says what to carry',
                 call('fetchIt', base + '/echo', page='/noext.lc'), 'the curl extension is needed', mark)

        # --- over TLS
        if context:
            secure = 'https://127.0.0.1:%d' % tls_up.port
            a = value(call('fetchIt', secure + '/echo', {'json': {'a': 1}}))
            results.add('tools: https, with the certificate checked against the caFile the page named',
                        isinstance(a, dict) and a.get('ok') is True and a['json']['method'] == 'POST', str(a)[:300])
            tls_up.seen[:] = []
            a = value(call('fetchIt', secure + '/echo', page='/nocafile.lc'))
            results.add('tools: a certificate the machine does not trust: not_trusted, and nothing was asked',
                        isinstance(a, dict) and a.get('error') == 'not_trusted' and a.get('status') == 0 and not tls_up.seen, '%s %s' % (a, tls_up.seen))
            a = value(call('fetchIt', 'https://localhost:%d/echo' % tls_up.port))
            results.add('tools: a certificate for another name: not_trusted', isinstance(a, dict) and a.get('error') == 'not_trusted' and not tls_up.seen, str(a))

        # --- mail through a mail server
        results.add('tools: a page with a mailServer is ready to send', value(call('mailReady', page='/plainsmtp.lc')) is True, '')
        a = value(call('sendMail', 'ada@example.com', 'Plain', 'Nothing of this may be sent.', page='/plainsmtp.lc'))
        results.add('tools: a mail server that cannot turn to TLS is given no letter, no name and no password',
                    a == 'mail_failed' and not plain.letters and not plain.auths and not [c for c in plain.commands if c[0] in ('MAIL', 'AUTH', 'DATA')],
                    '%s %s' % (a, plain.commands))
        mark = len(t.lines)
        internal('tools: a mailServer that is no address of one is an error in the log',
                 call('sendMail', 'ada@example.com', 'S', 'B', page='/badmailserver.lc'), 'the mailServer option is', mark)
        mark = len(t.lines)
        internal('tools: mail through a mail server without the curl extension ends in the log',
                 call('sendMail', 'ada@example.com', 'S', 'B', page='/mail-noext.lc'), 'the curl extension is needed', mark, never=('letter-box-9',))
        if context:
            import email
            import email.header
            subject = u'Your code — grüße'
            body = u'Line one.\n.A line that starts with a dot.\nLine three: éè ☃\n'
            for server, page, how in ((smtps, '/smtps.lc', 'TLS from the first byte'), (starttls, '/starttls.lc', 'STARTTLS')):
                mark = len(t.lines)
                a = value(call('sendMail', 'ada@example.com', subject, body, page=page))
                letter = server.letters[-1] if server.letters else {}
                results.add('tools: a letter is handed to a mail server (%s)' % how, a == '' and len(server.letters) == 1, '%s %s %s' % (a, server.commands, logged_since(mark)[-300:]))
                if not letter:
                    continue
                results.add('tools: (%s) from the mailFrom address, to the one address' % how,
                            letter['from'] == 'desk@example.org' and letter['to'] == ['ada@example.com'], str((letter['from'], letter['to'])))
                results.add('tools: (%s) the name, the password and the letter were said over TLS alone, the password right' % how,
                            letter['tls'] is True and server.auths and all(x['tls'] and x['right'] and x['user'] == 'mailer' for x in server.auths)
                            and not [c for c in server.commands if c[0] in ('AUTH', 'MAIL', 'RCPT', 'DATA') and not c[1]], '%s %s' % (server.auths, server.commands))
                message = email.message_from_bytes(letter['data'])
                said = email.header.decode_header(message['Subject'])
                results.add('tools: (%s) the letter is the one remoteMail writes: its subject, its text, lines ended as mail ends them' % how,
                            u''.join(p.decode(c or 'ascii') if isinstance(p, bytes) else p for p, c in said) == subject
                            and message.get_payload(decode=True).decode('utf-8') == body and message['To'] == 'ada@example.com'
                            and b'\n' not in letter['data'].replace(b'\r\n', b''), repr(letter['data'][:500]))
            before = len(smtps.letters)
            a = value(call('sendMail', 'ada@example.com', 'S', 'B', page='/smtps-nocafile.lc'))
            results.add('tools: a mail server whose certificate is not trusted is given nothing',
                        a == 'mail_failed' and len(smtps.letters) == before, str(a))
            auths = len(smtps.auths)
            mark = len(t.lines)
            a = value(call('sendMail', 'grace@example.com', 'S', 'B', page='/wrongpass.lc'))
            results.add('tools: a wrong password: mail_failed, no letter, and the log says so without the password',
                        a == 'mail_failed' and len(smtps.letters) == before and len(smtps.auths) > auths
                        and 'the mail server did not take the letter' in logged_since(mark) and 'not the password' not in logged_since(mark),
                        '%s %s' % (a, logged_since(mark)[-300:]))
            smtps.refuse.add('nobody@example.com')
            mark = len(t.lines)
            a = value(call('sendMail', 'nobody@example.com', 'S', 'B', page='/smtps.lc'))
            results.add('tools: an address the mail server refuses: mail_failed, and the log says so',
                        a == 'mail_failed' and len(smtps.letters) == before and 'the mail server did not take the letter' in logged_since(mark),
                        '%s %s' % (a, logged_since(mark)[-300:]))
            results.add('tools: an address that is none is refused before any server is asked',
                        value(call('sendMail', 'ada@example.com\r\nBcc: eve@example.com', 'S', 'B', page='/smtps.lc')) == 'bad_address'
                        and len(smtps.letters) == before, '')
        results.add('tools: no key, password or secret is in the log',
                    not any(x in t.log_text() for x in (key, 'letter-box-9', 'hand-made-key', 'say "hi"')), '')

        # --- what the kit's check says of extensions and secrets
        with open(os.path.join(kit, 'site', 'config.js'), 'w', encoding='utf-8', newline='\n') as f:
            f.write('var key = "%s";\n' % key)
        errors, _ = remote_kit.check(kit)
        results.add("tools: the kit's check finds a secret's value in a file that is given out, and names it without the value",
                    any('site/config.js holds the value of the secret "upstream"' in e for e in errors) and not any(key in e for e in errors), str(errors))
        os.remove(os.path.join(kit, 'site', 'config.js'))
        if os.name != 'nt':
            os.chmod(secrets_file, 0o644)
            errors, _ = remote_kit.check(kit)
            results.add("tools: and a secrets file that others can read", any('remote-secrets.txt can be read by other users' in e for e in errors), str(errors))
            os.chmod(secrets_file, 0o600)
        shutil.copyfile(secrets_file, os.path.join(kit, 'site', 'remote-secrets.txt'))
        errors, _ = remote_kit.check(kit)
        results.add('tools: and a secrets file in the site folder', any('site/remote-secrets.txt is a secrets file where clients can get it' in e for e in errors), str(errors))
        os.remove(os.path.join(kit, 'site', 'remote-secrets.txt'))
        shutil.move(os.path.join(private, 'extensions', CURL), os.path.join(work, 'curl-set-aside'))
        errors, _ = remote_kit.check(kit)
        results.add('tools: and a script that asks for an extension the deployment does not carry',
                    any('needs the extension %s' % CURL in e for e in errors) and not any(SODIUM in e for e in errors), str(errors))
        shutil.move(os.path.join(work, 'curl-set-aside'), os.path.join(private, 'extensions', CURL))
        os.makedirs(os.path.join(private, 'extensions', 'empty.one'))
        errors, _ = remote_kit.check(kit)
        results.add('tools: and a folder among the extensions that is none', any('extensions/empty.one has neither' in e for e in errors), str(errors))
        os.rmdir(os.path.join(private, 'extensions', 'empty.one'))
        errors, _ = remote_kit.check(kit)
        results.add('tools: and nothing once all that is put right', not errors, str(errors))

        # --- deploy: --with, and secrets that stay where they are
        app = os.path.join(work, 'tools-app')
        out = os.path.join(work, 'tools-deployment')
        remote_kit.new(app, 'Tool Shed', repo)
        with open(os.path.join(app, 'private', 'remote-secrets.txt'), 'w', encoding='utf-8', newline='\n') as f:
            f.write('dev = a key of the developer\n')
        errors, warnings = remote_kit.deploy(app, out, repo, extensions=[os.path.join(extensions, SODIUM)])
        results.add('tools: deploy --with carries the extension, and does not copy the application\'s secrets file, and says so',
                    not errors and os.path.isfile(os.path.join(out, 'private', 'extensions', SODIUM, 'module.lcm'))
                    and not os.path.exists(os.path.join(out, 'private', 'remote-secrets.txt'))
                    and any('remote-secrets.txt of the application was not copied' in w for w in warnings), '%s %s' % (errors, warnings))
        try:
            remote_kit.add_extension(out, os.path.join(app, 'site'))
            results.add('tools: a folder that is no extension is not carried', False, 'carried')
        except remote_kit.KitError:
            results.add('tools: a folder that is no extension is not carried', True)
        if os.name != 'nt':
            remote_kit.set_secret(out, 'live', 'a key of the server')
            shared = os.path.join(work, 'tools-shared')
            errors, _ = remote_kit.shared(out, shared, '/app', '/home/you/app', '/home/you/engine')
            moved = os.path.join(shared, 'outside-web', 'private', 'remote-secrets.txt')
            results.add('tools: the shared-host layout takes the deployment\'s secrets and extensions outside the web folder, the file still its owner\'s alone',
                        not errors and os.path.isfile(moved) and stat.S_IMODE(os.stat(moved).st_mode) == 0o600
                        and os.path.isfile(os.path.join(shared, 'outside-web', 'private', 'extensions', SODIUM, 'module.lcm'))
                        and not glob.glob(os.path.join(shared, 'web', '**', 'remote-secrets.txt'), recursive=True), str(errors))
    finally:
        for server in servers:
            server.close()
        t.close()


def check_backend(engine, work, results, repo):
    """What makes a private back end of the library: a store that keeps
    values between calls (whole or not at all, with a lock for the calls
    that change one), users with roles, and parameters the page declares
    and the server checks before the handler runs."""
    t = TryOut(engine, work, 'kit-backend', repo)
    try:
        port = t.port
        shutil.copyfile(BACKEND_APP, os.path.join(t.kit, 'private', 'backend-app.livecodescript'))
        pages = (('b.lc', ''), ('short.lc', 'remoteSetOption "passwordMinLength", 3'),
                 ('bad1.lc', 'remoteParams "nothere", "any"'), ('bad2.lc', 'remoteParams "loose", "wholenumber"'),
                 ('bad3.lc', 'remoteExpose "loose", "role:"'), ('bad4.lc', 'remoteParams "loose", "integer one"'),
                 ('bad5.lc', 'remoteExpose "loose", "admin"'))
        for name, extra in pages:
            with open(os.path.join(t.kit, 'site', name), 'w', encoding='utf-8', newline='\n') as f:
                f.write(BACKEND_PAGE % extra)

        def call(name, *params, **kw):
            who = kw.get('who') or {}
            if 'bearer' in who:
                return send(port, path=kw.get('page', '/b.lc'), call=name, params=list(params),
                            headers={'X-Beyond-Remote-Auth': 'token', 'X-Beyond-Token': who['bearer']})
            return send(port, path=kw.get('page', '/b.lc'), call=name, params=list(params),
                        cookie=who.get('cookie'), token=who.get('csrf'))

        def value(a):
            return (a.json or {}).get('result') if a.status == 200 else 'status %s: %s' % (a.status, a)

        def sign_in(name, password, bearer=False):
            if bearer:
                a = send(port, path='/b.lc', call='signIn', params=[name, password], headers={'X-Beyond-Remote-Auth': 'token'})
                return {'bearer': (a.json or {}).get('token')} if a.status == 200 else None
            a = call('signIn', name, password)
            cookie = session_cookie(a)[0]
            return {'cookie': cookie, 'csrf': (a.json or {}).get('csrf')} if a.status == 200 and cookie else None

        results.add('address: the caller\'s, for an application\'s own counts', value(call('whereFrom')) == '127.0.0.1',
                    str(value(call('whereFrom'))))

        # ---- the store
        results.add('store: text is kept and read back', value(call('keep', 'things', 'one', 'first')) == 'first', '')
        text = 'café ☃ \U0001F600 "quoted" <b> line1\nline2\ttab'
        results.add('store: any text, whole', value(call('keep', 'things', 'two', text)) == text, str(value(call('fetch', 'things', 'two'))))
        nested = {'name': 'Ada', 'lines': [{'q': 2, 'what': 'gold'}, {'q': 5, 'what': 'plain'}], 'paid': True}
        a = call('keep', 'things', 'three', nested)
        got = value(a)
        results.add('store: an array, lists inside it and all',
                    isinstance(got, dict) and got.get('name') == 'Ada' and got.get('lines') == nested['lines'], str(a))
        results.add('store: a key is told apart as xTalk tells texts apart',
                    value(call('fetch', 'things', 'ONE')) == {'has': True, 'value': 'first'}
                    and value(call('fetch', 'THINGS', 'one')) == {'has': True, 'value': 'first'}, '')
        results.add('store: a key there is not', value(call('fetch', 'things', 'four')) == {'has': False, 'value': ''}, '')
        results.add('store: another store has none of it', value(call('fetch', 'others', 'one')) == {'has': False, 'value': ''}, '')
        results.add('store: an empty value is a value', value(call('keep', 'things', 'empty', '')) == ''
                    and value(call('fetch', 'things', 'empty')) == {'has': True, 'value': ''}, '')
        odd = '../../site/x.lc'
        results.add('store: a key is never a path', value(call('keep', 'things', odd, 'kept')) == 'kept'
                    and not os.path.exists(os.path.join(t.kit, 'site', 'x.lc')), '')
        results.add('store: nor is a store\'s name', value(call('keep', '../../site', 'k', 'kept')) == 'kept'
                    and sorted(os.listdir(os.path.join(t.kit, 'site'))) == sorted(
                        ['.htaccess', 'beyond-remote.LICENSE.txt', 'beyond-remote.js', 'index.html', 'remote.lc']
                        + [name for name, _ in pages]), str(os.listdir(os.path.join(t.kit, 'site'))))
        results.add('store: the keys, in order', value(call('keysOf', 'things')) == '\n'.join(sorted([odd, 'empty', 'one', 'three', 'two'])),
                    repr(value(call('keysOf', 'things'))))
        got = value(call('allOf', 'things'))
        results.add('store: everything at once', isinstance(got, dict) and got.get('one') == 'first' and got.get('two') == text
                    and isinstance(got.get('three'), dict) and len(got) == 5, str(got)[:300])
        results.add('store: the keys of a store there is not', value(call('keysOf', 'nothing-here')) == '', '')
        results.add('store: a key is forgotten', value(call('forget', 'things', 'one')) is False
                    and value(call('fetch', 'things', 'one')) == {'has': False, 'value': ''}
                    and value(call('forget', 'things', 'never-there')) is False, '')
        made = [value(call('addTo', 'log', 'entry %d' % n)) for n in range(3)]
        results.add('store: records without names get keys of their own, in the order made',
                    len(set(made)) == 3 and made == sorted(made) and value(call('keysOf', 'log')) == '\n'.join(made), str(made))
        for name, params in (('a key of two lines', ['things', 'a\nb', 'x']), ('an empty key', ['things', '', 'x']),
                             ('a key that is a list', ['things', ['a'], 'x']), ('a key of 301 characters', ['things', 'k' * 301, 'x']),
                             ('an empty store name', ['', 'k', 'x']), ('the library\'s own store', ['remote.users', 'k', 'x'])):
            refused(results, 'store: %s is refused' % name, call('keep', *params), 500, 'internal')
        results.add('store: and the log says why', 'a key is a short text of one line' in t.log_text()
                    and "a store's name does not begin with" in t.log_text(), t.log_text()[-300:])
        for name in ('fetch', 'keysOf', 'allOf', 'forget'):
            refused(results, 'store: %s of the library\'s own store is refused' % name, call(name, 'remote.users', 'k'), 500, 'internal')

        store = os.path.join(t.kit, 'private', 'state', 'store')
        files, modes, strays = [], set(), []
        for folder in sorted(os.listdir(store)) if os.path.isdir(store) else []:
            modes.add(oct(os.stat(os.path.join(store, folder)).st_mode & 0o777))
            for name in os.listdir(os.path.join(store, folder)):
                files.append(folder + '/' + name)
                modes.add(oct(os.stat(os.path.join(store, folder, name)).st_mode & 0o777))
                if not re.match(r'^[0-9a-f]{40}\.rec$', name):
                    strays.append(name)
        results.add('store: the files are named by digests, and nothing else is left beside them',
                    files and not strays and all(re.match(r'^[0-9a-f]{40}/', f) for f in files), '%s %s' % (strays, files[:3]))
        if os.name == 'posix':
            results.add('store: only the server\'s user can read them', modes == {'0o700', '0o600'}, str(modes))
        for path in ['/state/store/', '/private/state/store/', '/../private/state/store/' + (files[0] if files else 'x')]:
            a = send(port, method='GET', path=path)
            results.add('store: GET %s gives nothing' % path[:40], a.status in (403, 404) and b'beyond-remote-store' not in a.body, str(a))

        # many calls at once: with the lock no step of a counter is lost
        def at_once(name, count):
            answers = []
            threads = [threading.Thread(target=lambda: answers.append(call(name, 'orders'))) for _ in range(count)]
            for th in threads:
                th.start()
            for th in threads:
                th.join()
            return sorted(value(a) for a in answers if a.status == 200), [a for a in answers if a.status != 200]
        counted, failed = at_once('countUp', 12)
        results.add('store: twelve calls at once, each holding the lock, count to twelve',
                    counted == list(range(1, 13)) and not failed and value(call('fetch', 'counters', 'orders'))['value'] == 12,
                    '%s %s' % (counted, failed[:1]))
        loose, failed = at_once('countUpLoose', 12)
        results.add('store: without the lock every call still gets a whole value', len(loose) == 12 and not failed
                    and all(isinstance(n, int) and 1 <= n <= 12 for n in loose), '%s %s' % (loose, failed[:1]))
        refused(results, 'store: a handler that fails while it holds the lock', call('lockAndFail'), 500, 'internal')
        began = time.time()
        results.add('store: holds nobody up', value(call('lockSoon', 5)) == 'held' and time.time() - began < 4,
                    '%.1f s' % (time.time() - began))
        lock = os.path.join(store, hashlib.sha1(b'counters').hexdigest(), 'lock')
        os.mkdir(lock)
        began = time.time()
        a = call('lockSoon', 1)
        results.add('store: a lock another request holds is waited for, then given up',
                    a.status == 500 and 0.8 < time.time() - began < 6 and 'the store is held by another request' in t.log_text(),
                    '%s after %.1f s' % (a, time.time() - began))
        old = time.time() - 300
        os.utime(lock, (old, old))
        results.add('store: a lock left by a request that died is taken over', value(call('lockSoon', 1)) == 'held'
                    and not os.path.exists(lock), str(os.path.exists(lock)))

        # (an answer is JSON whatever the characters: one outside the
        # first plane went out as two halves, 2026-12-12)
        a = call('loose', 'smile \U0001F600', '\u20ac\u00e9')
        results.add('answers: a character outside the first plane is sent whole',
                    value(a) == 'smile \U0001F600/\u20ac\u00e9' and b'\xf0\x9f\x98\x80' in a.body, str(a.body[:120]))

        # ---- the users
        a = call('signUp', 'Grace', 'hopper-1906')
        got = value(a)
        results.add('users: a user is added, and what is told of them has no hash',
                    isinstance(got, dict) and got.get('name') == 'grace' and got.get('roles') == '' and got.get('disabled') is False
                    and 'hash' not in got and abs(got.get('created', 0) - time.time()) < 600, str(a))
        for name, params, code in (('a name that is taken', ['GRACE', 'another-password'], 'name_taken'),
                                   ('a name with a space', ['grace hopper', 'another-password'], 'bad_name'),
                                   ('a name that is a path', ['../grace', 'another-password'], 'bad_name'),
                                   ('an empty name', ['', 'another-password'], 'bad_name'),
                                   ('a name of 65 characters', ['g' * 65, 'another-password'], 'bad_name'),
                                   ('a short password', ['alan', 'enigma'], 'weak_password'),
                                   ('a role that is not a word', ['alan', 'enigma-1912', 'admin,two words'], 'bad_roles')):
            refused(results, 'users: %s is refused' % name, call('signUp', *params), 422, code)
        a = call('signUp', 'alan', 'abc', page='/short.lc')
        results.add('users: the least a password may be is the page\'s to say', a.status == 200, str(a))
        refused(results, 'users: and said to the user', call('signUp', 'kurt', 'ab', page='/short.lc'), 422, 'weak_password')
        results.add('users: in a sentence', 'at least 3 characters' in (call('signUp', 'kurt', 'ab', page='/short.lc').json or {})
                    .get('error', {}).get('message', ''), '')
        a = call('signUp', 'root', 'the-first-admin', 'admin, staff ,admin')
        results.add('users: roles are kept once each', (value(a) or {}).get('roles') == 'admin,staff', str(a))
        kept = b''
        for folder in os.listdir(store):
            for name in os.listdir(os.path.join(store, folder)):
                with open(os.path.join(store, folder, name), 'rb') as f:
                    kept += f.read()
        results.add('users: a password is kept as a hash and never as itself',
                    b'pbkdf2-sha256$' in kept and b'hopper-1906' not in kept and b'the-first-admin' not in kept, '')

        refused(results, 'users: a wrong password', call('signIn', 'grace', 'hopper-1907'), 422, 'sign_in_failed')
        refused(results, 'users: a name there is no user of', call('signIn', 'nobody', 'hopper-1906'), 422, 'sign_in_failed')
        refused(results, 'users: a name that is not a name', call('signIn', ['grace'], 'hopper-1906'), 422, 'sign_in_failed')
        grace = sign_in('GRACE', 'hopper-1906')
        results.add('users: sign in, whatever the case of the name', grace is not None, '')
        root = sign_in('root', 'the-first-admin')
        if not grace or not root:
            return
        results.add('users: who is signed in, and their roles',
                    value(call('whoAmI', who=grace)) == {'user': 'grace', 'roles': '', 'admin': False}
                    and value(call('whoAmI', who=root)) == {'user': 'root', 'roles': 'admin,staff', 'admin': True},
                    '%s %s' % (value(call('whoAmI', who=grace)), value(call('whoAmI', who=root))))
        refused(results, 'roles: a handler for admins, called by nobody', call('listUsers'), 401, 'sign_in')
        refused(results, 'roles: called by a user without the role', call('listUsers', who=grace), 403, 'forbidden')
        refused(results, 'roles: with the session and no token', send(port, path='/b.lc', call='listUsers', cookie=root['cookie']),
                403, 'csrf')
        results.add('roles: called by an admin', value(call('listUsers', who=root)) == 'alan\ngrace\nroot',
                    repr(value(call('listUsers', who=root))))
        refused(results, 'roles: another role\'s handler', call('staffOnly', who=grace), 403, 'forbidden')
        results.add('roles: a role given by an admin holds from the next call',
                    value(call('adminDo', 'roles', 'grace', 'staff', who=root)) is True
                    and value(call('staffOnly', who=grace)) == 'staff grace', str(call('staffOnly', who=grace)))
        results.add('roles: and one taken away is gone', value(call('adminDo', 'roles', 'grace', '', who=root)) is True
                    and call('staffOnly', who=grace).code == 'forbidden', '')
        refused(results, 'roles: a role that is not a word is not given', call('adminDo', 'roles', 'grace', 'a b', who=root),
                422, 'bad_roles')
        refused(results, 'users: an admin changing a user there is not', call('adminDo', 'disable', 'nobody', who=root), 422, 'no_user')
        bearer = sign_in('root', 'the-first-admin', bearer=True)
        results.add('roles: a client with a token is asked for the role too',
                    bearer is not None and value(call('listUsers', who=bearer)) == 'alan\ngrace\nroot'
                    and sign_in('grace', 'hopper-1906', bearer=True) is not None
                    and call('listUsers', who=sign_in('grace', 'hopper-1906', bearer=True)).code == 'forbidden', '')

        # what is the signed-in user's own
        results.add('store: what is mine is mine', value(call('mine', 'a', '1', who=grace)) == 'a'
                    and value(call('mine', 'b', '2', who=root)) == 'b' and value(call('mineKeys', who=grace)) == 'a', '')
        refused(results, 'store: and nobody\'s when nobody is signed in', call('mineKeys'), 401, 'sign_in')

        # a disabled user
        results.add('users: a disabled user is signed out everywhere', value(call('adminDo', 'disable', 'grace', who=root)) is True
                    and call('whoAmI', who=grace).code == 'sign_in', str(call('whoAmI', who=grace)))
        refused(results, 'users: and cannot sign in', call('signIn', 'grace', 'hopper-1906'), 422, 'sign_in_failed')
        results.add('users: what is told of them says so', (value(call('adminDo', 'info', 'grace', who=root)) or {}).get('disabled') is True, '')
        results.add('users: enabled again, they sign in', value(call('adminDo', 'enable', 'grace', who=root)) is True
                    and sign_in('grace', 'hopper-1906') is not None, '')

        # a changed password
        grace = sign_in('grace', 'hopper-1906')
        second = sign_in('grace', 'hopper-1906')
        refused(results, 'users: a password is changed with the old one', call('changePassword', 'wrong-old', 'hopper-1992', who=grace),
                422, 'sign_in_failed')
        refused(results, 'users: for one that is long enough', call('changePassword', 'hopper-1906', 'short', who=grace),
                422, 'weak_password')
        results.add('users: a changed password', value(call('changePassword', 'hopper-1906', 'hopper-1992', who=grace)) is True, '')
        results.add('users: ends every session of the old one',
                    call('whoAmI', who=grace).code == 'sign_in' and call('whoAmI', who=second).code == 'sign_in', '')
        results.add('users: the old password no longer signs in, the new one does',
                    call('signIn', 'grace', 'hopper-1906').code == 'sign_in_failed' and sign_in('grace', 'hopper-1992') is not None, '')
        results.add('users: a removed user is gone', value(call('adminDo', 'remove', 'grace', who=root)) is True
                    and value(call('adminDo', 'exists', 'grace', who=root)) is False
                    and call('signIn', 'grace', 'hopper-1992').code == 'sign_in_failed'
                    and value(call('listUsers', who=root)) == 'alan\nroot', '')

        # ---- files
        def b64(data):
            return base64.b64encode(data).decode('ascii')
        every = bytes(range(256)) * 3
        a = call('fileSeen', b64(every))
        results.add('files: a handler is given a file\'s bytes, every one',
                    value(a) == {'bytes': 768, 'binary': True, 'sha1': hashlib.sha1(every).hexdigest(), 'kind': ''}, str(a))
        big = os.urandom(150000)
        a = call('fileSeen', b64(big))
        results.add('files: and those of a file of 150000 bytes',
                    isinstance(value(a), dict) and value(a).get('sha1') == hashlib.sha1(big).hexdigest(), str(a)[:200])
        got = value(call('fileSeen'))
        results.add('files: a file that may be left out, left out',
                    isinstance(got, dict) and got.get('bytes') == 0 and got.get('kind') == '', str(got))
        png = b'\x89PNG\r\n\x1a\n' + b'\0' * 40
        jpeg = b'\xff\xd8\xff\xe0' + b'\0' * 40
        kinds = {'png': png, 'jpeg': jpeg, 'gif': b'GIF89a' + b'\0' * 20, 'webp': b'RIFF\x10\0\0\0WEBPVP8 ' + b'\0' * 8,
                 'pdf': b'%PDF-1.7\n%\xe2\xe3\xcf\xd3\n', 'zip': b'PK\x03\x04' + b'\0' * 26, '': b'MZ\x90\0' + b'\0' * 60}
        seen = dict((kind, (value(call('fileSeen', b64(data))) or {}).get('kind')) for kind, data in kinds.items())
        results.add('files: a file\'s kind is told by its first bytes', all(seen[k] == k for k in kinds), str(seen))
        for name, param, sentence in (
                ('text that is no base64', 'not a file!', 'Parameter 1 must be a file.'),
                ('base64 of a length that is not in fours', 'QUJ', 'Parameter 1 must be a file.'),
                ('base64 with a line break in it', 'QUJD\nQUJD', 'Parameter 1 must be a file.'),
                ('base64 with its padding in the middle', 'QQ==QUJD', 'Parameter 1 must be a file.'),
                ('a list', ['QUJD'], 'Parameter 1 must be a file.'),
                ('a file of 200001 bytes', b64(b'x' * 200001), 'Parameter 1 must be a file of at most 200000 bytes.')):
            a = call('fileSeen', param)
            results.add('files: %s is refused before the handler' % name,
                        a.status == 422 and a.code == 'bad_params' and a.json['error']['message'] == sentence, str(a)[:300])
        results.add('files: a file of exactly the most is taken',
                    (value(call('fileSeen', b64(b'x' * 200000))) or {}).get('bytes') == 200000, '')
        a = call('putPicture', b64(png))
        results.add('files: a picture of a kind the page lists is kept',
                    isinstance(value(a), dict) and value(a).get('size') == len(png) and value(a).get('kind') == 'png'
                    and value(a).get('type') == 'image/png' and abs(value(a).get('seconds', 0) - time.time()) < 600, str(a))
        for name, data in (('a program named as a picture', kinds['']), ('a PDF', kinds['pdf']), ('a GIF', kinds['gif'])):
            a = call('putPicture', b64(data))
            results.add('files: %s is refused where the page lists png and jpeg' % name,
                        a.status == 422 and a.code == 'bad_params'
                        and a.json['error']['message'] == 'Parameter 1 must be a file of one of these kinds: png, jpeg.', str(a))
        a = call('putPicture', b64(jpeg + b'\0' * 3000))
        results.add('files: and one over the page\'s size for it', a.status == 422
                    and a.json['error']['message'] == 'Parameter 1 must be a file of at most 3000 bytes.', str(a))
        a = call('getFile', 'pictures', 'one', 'my picture.png', 'image/png')
        got = value(a)
        results.add('files: a kept file is given back whole, with its name, type and size',
                    isinstance(got, dict) and base64.b64decode(got.get('base64', '')) == png and got.get('name') == 'my picture.png'
                    and got.get('type') == 'image/png' and got.get('size') == len(png) and got.get('beyondRemoteFile') is True
                    and '\n' not in got.get('base64', '\n'), str(a)[:300])
        value(call('putFile', 'docs', 'every', b64(every), 'application/x-test'))
        got = value(call('getFile', 'docs', 'every', 'e.bin', 'application/x-test'))
        results.add('files: every byte comes back as it was kept',
                    isinstance(got, dict) and base64.b64decode(got.get('base64', '')) == every, str(got)[:200])
        value(call('putFile', 'docs', 'big', b64(big)))
        got = value(call('getFile', 'docs', 'big', 'big', ''))
        results.add('files: and 150000 of them', isinstance(got, dict) and base64.b64decode(got.get('base64', '')) == big
                    and got.get('type') == 'application/octet-stream', str(got)[:120])
        for sent, kept in (('../../etc/passwd', '_.._etc_passwd'), ('..\\evil.exe', '_evil.exe'), ('.htaccess', 'htaccess'),
                           ('a\nb.txt', 'a_b.txt'), ('caf\u00e9 "x".pdf', 'caf_ _x_.pdf'), ('', 'file'), ('...', 'file')):
            got = value(call('getFile', 'docs', 'every', sent, 'text/html; charset=x'))
            results.add('files: a name given back is a file\'s name and no path: %r' % sent,
                        isinstance(got, dict) and got.get('name') == kept and got.get('type') == 'application/octet-stream',
                        str(got)[-160:])
        results.add('files: a store\'s files and its values do not see each other',
                    value(call('keep', 'docs', 'every', 'a value')) == 'a value'
                    and value(call('keysOf', 'docs')) == 'every' and value(call('fileKeys', 'docs')) == 'big\nevery'
                    and base64.b64decode(value(call('getFile', 'docs', 'every', 'e', ''))['base64']) == every, '')
        refused(results, 'files: a file there is not', call('getFile', 'docs', 'never', 'n', ''), 422, 'no_file')
        results.add('files: a file is forgotten', value(call('dropFile', 'docs', 'big')) is True
                    and value(call('fileKeys', 'docs')) == 'every' and value(call('dropFile', 'docs', 'never-there')) is True, '')
        results.add('files: a key is never a path here either',
                    isinstance(value(call('putFile', 'docs', '../../site/f.lc', b64(b'<?lc put 1 ?>'))), dict)
                    and not os.path.exists(os.path.join(t.kit, 'site', 'f.lc')), '')
        refused(results, 'files: the library\'s own store is refused', call('putFile', 'remote.users', 'k', b64(b'x')), 500, 'internal')
        stray = []
        for folder in os.listdir(store):
            for name in os.listdir(os.path.join(store, folder)):
                if not re.match(r'^([0-9a-f]{40}\.rec|lock)$', name):
                    stray.append(name)
        results.add('files: kept as the store\'s records are, named by digests', not stray, str(stray))
        mine_bytes = b'root keeps this'
        other = sign_in('alan', 'abc')
        a = call('myFile', b64(mine_bytes), who=root)
        results.add('files: a user\'s own files: one put, and given back to that user alone',
                    value(a) == 1 and other is not None
                    and base64.b64decode(value(call('myFileBack', who=root)).get('base64', '')) == mine_bytes
                    and value(call('myFileBack', who=other)).get('size') == 0, str(a)[:200])
        refused(results, 'files: and nobody\'s when nobody is signed in', call('myFile', b64(b'x')), 401, 'sign_in')

        # ---- backup and restore
        state = os.path.join(t.kit, 'private', 'state')
        a = call('backupAll', who=root)
        taken = base64.b64decode((value(a) or {}).get('base64', '')) if a.status == 200 else b''
        try:
            records, made = remote_kit.read_backup(taken)
        except remote_kit.KitError as e:
            records, made = {}, str(e)
        own, _ = remote_kit.read_backup(remote_kit.backup_bytes(state)[0])
        results.add('backup: an admin is given everything kept, as one file the kit\'s tool reads',
                    len(records) > 10 and isinstance(made, int) and abs(made - time.time()) < 600, '%s %s' % (len(records), made))
        results.add('backup: the same records the tool takes from the state folder', records == own and len(own) > 0,
                    '%d and %d' % (len(records), len(own)))
        results.add('backup: the users are in it, and no session', any(b'pbkdf2-sha256' in body for body in records.values())
                    and not any(root['cookie'].split('=', 1)[-1].encode() in body for body in records.values() if root.get('cookie')), '')
        refused(results, 'backup: not for a user who is no admin', call('backupAll', who=other), 403, 'forbidden')
        refused(results, 'backup: nor for nobody', call('backupAll'), 401, 'sign_in')
        refused(results, 'restore: not for a user who is no admin', call('restoreAll', b64(taken), who=other), 403, 'forbidden')
        was = value(call('getFile', 'docs', 'every'))
        call('putFile', 'docs', 'every', b64(b'changed since'))
        call('putFile', 'docs', 'after', b64(b'kept after the backup'))
        a = call('restoreAll', b64(taken), who=root)
        results.add('restore: puts every record back', value(a) == len(records) and value(call('getFile', 'docs', 'every')) == was, str(a)[:200])
        results.add('restore: what was kept since stays', value(call('fileKeys', 'docs')) == '../../site/f.lc\nafter\nevery', str(value(call('fileKeys', 'docs'))))
        a = call('restoreAll', b64(taken), True, who=root)
        results.add('restore: or is removed, when the whole is to be as the backup', value(a) == len(records)
                    and value(call('fileKeys', 'docs')) == '../../site/f.lc\nevery'
                    and remote_kit.read_backup(remote_kit.backup_bytes(state)[0])[0] == records, str(a)[:200])
        results.add('restore: the admin is still signed in after it', value(call('whoAmI', who=root)).get('user') == 'root', '')
        middle = len(taken) // 2
        for name, damaged in (('a byte changed', taken[:middle] + bytes([taken[middle] ^ 1]) + taken[middle + 1:]),
                              ('its end cut off', taken[:-9]),
                              ('more after its end', taken + b'record'),
                              ('a record of another place', taken.replace(b' ' + sorted(records)[0][1].encode() + b' ',
                                                                         b' ' + b'0' * 40 + b' ', 1)),
                              ('no backup at all', b'something else')):
            a = call('restoreAll', b64(damaged), True, who=root)
            results.add('restore: a backup with %s is refused, and nothing changes' % name,
                        a.status == 500 and remote_kit.read_backup(remote_kit.backup_bytes(state)[0])[0] == records, str(a)[:200])
        a = call('restoreAll', b64(remote_kit.backup_bytes(state)[0]), True, who=root)
        results.add('restore: a backup the tool made is taken as the library\'s own', value(a) == len(records), str(a)[:200])
        elsewhere = os.path.join(work, 'restored-state')
        os.makedirs(elsewhere, exist_ok=True)
        with open(os.path.join(elsewhere, 'taken.brbackup'), 'wb') as f:
            f.write(taken)
        put = remote_kit.restore(elsewhere, os.path.join(elsewhere, 'taken.brbackup'))
        results.add('restore: the tool puts a backup made by a call into a state folder', put[0] == len(records)
                    and remote_kit.read_backup(remote_kit.backup_bytes(elsewhere)[0])[0] == records, str(put))
        leftovers = [n for folder in os.listdir(store) for n in os.listdir(os.path.join(store, folder)) if n.endswith('.new')]
        results.add('restore: leaves nothing half written', not leftovers, str(leftovers))

        # ---- the declared parameters
        def bad(name, params, message):
            a = call(name, *params)
            results.add('params: %s%s is refused: %s' % (name, json.dumps(params)[:40], message),
                        a.status == 422 and a.code == 'bad_params' and a.json['error'].get('message') == message, str(a))
        results.add('params: a call as declared', value(call('order', 5, 'gold')) == '5 gold [] '
                    and value(call('order', 100000, 'PLAIN', 'by friday', True)) == '100000 PLAIN [by friday] true'
                    and value(call('order', '7', 'silver', '', False)) == '7 silver [] false', str(call('order', 5, 'gold')))
        bad('order', [0, 'gold'], 'Parameter 1 must be a whole number from 1 to 100000.')
        bad('order', [100001, 'gold'], 'Parameter 1 must be a whole number from 1 to 100000.')
        bad('order', [1.5, 'gold'], 'Parameter 1 must be a whole number from 1 to 100000.')
        bad('order', ['five', 'gold'], 'Parameter 1 must be a whole number from 1 to 100000.')
        bad('order', [[5], 'gold'], 'Parameter 1 must be a whole number from 1 to 100000.')
        bad('order', [None, 'gold'], 'Parameter 1 is missing.')
        bad('order', [5], 'Parameter 2 is missing.')
        bad('order', [], 'Parameter 1 is missing.')
        bad('order', [5, 'wood'], 'Parameter 2 must be one of: plain, silver, gold.')
        bad('order', [5, ['gold']], 'Parameter 2 must be one of: plain, silver, gold.')
        bad('order', [5, 'gold', 'x' * 21], 'Parameter 3 must be text of at most 20 characters.')
        bad('order', [5, 'gold', {'a': 1}], 'Parameter 3 must be text of at most 20 characters.')
        bad('order', [5, 'gold', 'note', 'maybe'], 'Parameter 4 must be true or false.')
        bad('order', [5, 'gold', 'note', True, 'more'], 'This call takes at most 4 parameters.')
        results.add('params: a number with a least', value(call('price', 2.5)) == 5 and value(call('price', 0)) == 0, str(call('price', 0)))
        bad('price', [-1], 'Parameter 1 must be a number of 0 or more.')
        bad('price', ['much'], 'Parameter 1 must be a number of 0 or more.')
        bad('price', [1, 2], 'This call takes one parameter.')
        a = send(port, path='/b.lc', body=b'{"v":1,"call":"price","params":4}')
        results.add('params: one value that is not in a list is the one parameter', value(a) == 8, str(a))
        results.add('params: a handler declared to take nothing', value(call('ping')) == 'pong'
                    and value(send(port, path='/b.lc', body=b'{"v":1,"call":"ping"}')) == 'pong', str(call('ping')))
        bad('ping', [1], 'This call takes no parameters.')
        results.add('params: a list, and anything', value(call('shape', [1, 2, 3])) == 3 and value(call('shape', {'a': 1}, None)) == 1
                    and value(call('shape', [1], [2])) == 1, str(call('shape', [1, 2, 3])))
        bad('shape', ['text'], 'Parameter 1 must be a list.')
        results.add('params: a handler nothing was declared for takes what it took',
                    value(call('loose', 'a', 'b')) == 'a/b' and value(call('loose')) == '/' and value(call('loose', [1], 2)) == '/2',
                    str(call('loose', [1], 2)))
        for page, why in (('bad1.lc', 'remoteParams: not exposed: nothere'), ('bad2.lc', 'remoteParams: not a kind of parameter: wholenumber'),
                          ('bad3.lc', 'remoteExpose: access must be public, signedIn or role:'),
                          ('bad4.lc', 'remoteParams: after integer come the least and the most'),
                          ('bad5.lc', 'remoteExpose: access must be public, signedIn or role:')):
            a = call('loose', 'a', 'b', page='/' + page)
            results.add('params: a page that declares what cannot be (%s) does not serve' % page,
                        not (a.json or {}).get('ok') and b'a/b' not in a.body and why in t.log_text(),
                        '%s %s' % (a, t.log_text()[-200:]))
    finally:
        t.close()


LINKS_HOOK_PAGE = """<?lc
set the errorMode to "stderr"
start using stack "../private/jsoncodec.livecodescript"
start using stack "../private/beyond-remote-server.livecodescript"
remoteApp "../private/backend-app.livecodescript"
remoteSetOption "rateLimit", "0"
put "X-Check-Token" into tOptions["header"]
remoteServeHook "linkEvent", "links-hook", "token", tOptions
?>
"""
LINKS_JOB_PAGE = """<?lc
set the errorMode to "stderr"
start using stack "jsoncodec.livecodescript"
start using stack "beyond-remote-server.livecodescript"
remoteApp "backend-app.livecodescript"
%s
try
   remoteJob "linkTo", "pictures", "dot", 60, tOptions
   put "RESULT[" & the result & "]"
catch tError
   put "THROWN[" & tError & "]"
end try
?>
"""
# What a link to a file looks like: the page, when it ends, whether it
# is to be saved, the record (two digests), the name and the MAC
LINK_SHAPE = r'^([A-Za-z0-9._-]+)\?l=([0-9]+)\.([-d])\.([0-9a-f]{80})\.([A-Za-z0-9_-]*)\.([A-Za-z0-9_-]{43})$'


def link_extras(kit):
    """What the check of a link to a file through a real web server
    needs beside the sample: the application of check_links and a page
    for it. Before the server is set up, which opens the kit's files to
    its user."""
    shutil.copyfile(BACKEND_APP, os.path.join(kit, 'private', 'backend-app.livecodescript'))
    with open(os.path.join(kit, 'site', 'l.lc'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(BACKEND_PAGE % 'remoteExpose "linkTo,forgetLinks"')


def check_link_served(port, results, length=True, stuck=None, also=()):
    """A link to a file through a web server, which has its own mind
    about a GET, a HEAD, a part of a file and a tag: what reaches the
    browser is what the page said. Without length the lengths are not
    looked at (an Apache with no mod_setenvif takes none from a script).
    stuck says what the server can tell of an answer that never ended;
    also names pages of the same links (other settings) that a changed
    link is sent to as well."""
    def call(name, *params):
        a = send(port, path='/l.lc', call=name, params=list(params))
        return (a.json or {}).get('result') if a.status == 200 else 'status %s: %s' % (a.status, a)

    def one(a, name):
        found = a.header(name)
        return found[0] if len(found) == 1 else None

    def long(a, count):
        return one(a, 'Content-Length') == str(count) if length else True

    if not length:
        results.skip('links: this web server takes no length from a script; the lengths of linked files were not checked')
    made_up = '/l.lc?l=%d.-.%s..%s' % (time.time() + 600, 'ab' * 40, 'A' * 43)
    a = send(port, method='GET', path=made_up)
    results.add('links: before a link is made, a GET that looks like one is refused as a call sent with GET',
                a.status == 405 and a.code == 'method', str(a))
    png = b'\x89PNG\r\n\x1a\n' + bytes(range(256)) * 40
    call('putFile', 'pictures', 'dot', base64.b64encode(png).decode('ascii'), 'image/png')
    link = call('linkTo', 'pictures', 'dot', 300, {'name': 'a dot.png'})
    if not re.match(LINK_SHAPE, str(link)):
        results.add('links: a link is made', False, str(link))
        return
    a = send(port, method='GET', path='/' + link)
    tag = one(a, 'ETag') or ''
    results.add('links: a GET answers with the file, its type, its name and its length',
                a.status == 200 and a.body == png and one(a, 'Content-Type') == 'image/png'
                and one(a, 'Content-Disposition') == 'inline; filename="a dot.png"' and long(a, len(png)),
                '%s %d %s' % (a.status, len(a.body), a.headers))
    results.add('links: with the headers that keep it what it is, and the tag of its bytes',
                one(a, 'X-Content-Type-Options') == 'nosniff' and one(a, 'Content-Security-Policy') == "sandbox; default-src 'none'"
                and one(a, 'Referrer-Policy') == 'no-referrer' and re.match(r'^"[0-9a-f]{32}"$', tag) is not None
                and re.match(r'^private, max-age=[0-9]+$', one(a, 'Cache-Control') or '') is not None
                and not a.header('Set-Cookie'), str(a.headers))
    a = send(port, method='HEAD', path='/' + link)
    results.add('links: a HEAD is told the length and sent nothing',
                a.status == 200 and a.body == b'' and long(a, len(png)) and one(a, 'Content-Type') == 'image/png',
                '%s %s' % (a.status, a.headers))
    for name, asked, first, last in (('from its middle', 'bytes=5000-5999', 5000, 5999), ('the last hundred bytes', 'bytes=-100', len(png) - 100, len(png) - 1),
                                     ('from a byte to the end', 'bytes=10000-', 10000, len(png) - 1)):
        a = send(port, method='GET', path='/' + link, headers={'Range': asked})
        results.add('links: a part %s' % name,
                    a.status == 206 and a.body == png[first:last + 1] and one(a, 'Content-Range') == 'bytes %d-%d/%d' % (first, last, len(png))
                    and long(a, last - first + 1), '%s %d %s' % (a.status, len(a.body), a.headers))
    a = send(port, method='GET', path='/' + link, headers={'Range': 'bytes=%d-' % len(png)})
    results.add('links: a part that is not there', a.status == 416 and one(a, 'Content-Range') == 'bytes */%d' % len(png), '%s %s' % (a.status, a.headers))
    a = send(port, method='GET', path='/' + link, headers={'If-None-Match': tag})
    results.add('links: bytes the browser has are not sent again', a.status == 304 and a.body == b'' and one(a, 'ETag') == tag,
                '%s %d %s' % (a.status, len(a.body), a.headers))
    # (read for half a minute at most: through IIS this answer once
    # never ended, and the wait for it took the whole check down)
    changed = link[:-1] + ('A' if link[-1] != 'A' else 'B')
    for page in ('',) + tuple(also):
        a, raw, whole = raw_get(port, '/' + (page + changed[changed.index('?'):] if page else changed))
        # (and nothing of the log: IIS sends a CGI program's standard
        # error on to the client, ahead of its headers)
        results.add('links: a changed link gets no file%s' % (' (through %s)' % page if page else ''),
                    whole and a.status == 404 and a.body == b'There is no such link.'
                    and (one(a, 'Content-Type') or '').startswith('text/plain') and b'beyond-remote' not in raw,
                    str(a) if whole else 'no whole answer in 30 seconds, only %r%s'
                    % (raw[:900], ' || ' + stuck() if stuck else ''))
    script = b'<!doctype html><script>document.title = "ran"</script>'
    call('putFile', 'docs', 'page', base64.b64encode(script).decode('ascii'), 'text/html')
    a = send(port, method='GET', path='/' + str(call('linkTo', 'docs', 'page', 60)))
    results.add('links: a page a user sent is handed over to be saved, never as a page of the site',
                a.status == 200 and a.body == script and one(a, 'Content-Type') == 'application/octet-stream'
                and one(a, 'Content-Disposition') == 'attachment; filename="file"' and one(a, 'X-Content-Type-Options') == 'nosniff',
                '%s %s' % (a.status, a.headers))


def check_links(engine, work, results, repo):
    """Links to files (remoteFileLink): a signed address that the page
    answers a GET for with the file, for where a call cannot go. What
    one gives and to whom, what it never gives (a page of the site),
    what a changed one gets, and that a deployment that makes none
    answers a GET as it always did."""
    t = TryOut(engine, work, 'kit-links', repo)
    try:
        port = t.port
        private = os.path.join(t.kit, 'private')
        shutil.copyfile(BACKEND_APP, os.path.join(private, 'backend-app.livecodescript'))
        audit = os.path.join(private, 'links-audit.txt')
        more = 'remoteExpose "linkTo,forgetLinks"\nremoteExpose "myLink", "signedIn"'
        for name, extra in (('l.lc', ''), ('limited.lc', 'remoteSetOption "rateLimit", "5/600"'),
                            ('big.lc', 'remoteParams "putFile", "text 300", "text 300", "file 16777216", "optional text 300"\n'
                                       'remoteSetOption "maxRequestBytes", "24000000"'),
                            ('friend.lc', 'remoteSetOption "allowedOrigins", "https://friend.example"'),
                            ('audited.lc', 'remoteSetOption "auditFile", "%s"' % audit.replace('\\', '/'))):
            with open(os.path.join(t.kit, 'site', name), 'w', encoding='utf-8', newline='\n') as f:
                f.write(BACKEND_PAGE % (more + '\n' + extra))
        remote_kit.set_secret(t.kit, 'links-hook', 'the token of the links check')
        with open(os.path.join(t.kit, 'site', 'linkhook.lc'), 'w', encoding='utf-8', newline='\n') as f:
            f.write(LINKS_HOOK_PAGE)

        def call(name, *params, **kw):
            who = kw.get('who') or {}
            return send(port, path=kw.get('page', '/l.lc'), call=name, params=list(params),
                        cookie=who.get('cookie'), token=who.get('csrf'))

        def value(a):
            return (a.json or {}).get('result') if a.status == 200 else 'status %s: %s' % (a.status, a)

        def b64(data):
            return base64.b64encode(data).decode('ascii')

        def get(link, method='GET', headers=None, cookie=None):
            return send(port, method=method, path='/' + link, headers=headers, cookie=cookie)

        def one(a, name):
            found = a.header(name)
            return found[0] if len(found) == 1 else None

        def link_to(*params, **kw):
            a = call('linkTo', *params, **kw)
            return value(a) if a.status == 200 and isinstance(value(a), str) else 'no link: %s' % a

        def log_since(mark):
            return '\n'.join(t.lines[mark:])

        png = b'\x89PNG\r\n\x1a\n' + bytes(range(256)) * 3
        made_up = ('l.lc?l=%d.-.%s..%s' % (time.time() + 600, 'ab' * 40, 'A' * 43))

        # ---- a deployment that has made no link answers as it always did
        plain = send(port, method='GET', path='/l.lc')
        a = get(made_up)
        results.add('links: before a link is made, a GET that looks like one is the GET it always was',
                    plain.status == 405 and a.status == 405 and a.body == plain.body and a.code == 'method'
                    and one(a, 'Allow') == 'POST' and one(a, 'Content-Type') == 'application/json; charset=utf-8', str(a))
        a = get(made_up, method='HEAD')
        results.add('links: and so is a HEAD', a.status == 405 and one(a, 'Allow') == 'POST', str(a.status))
        results.add('links: a link to a file there is not is empty', link_to('pictures', 'dot') == ''
                    and link_to('nowhere', 'nothing', 60) == '', link_to('pictures', 'dot'))
        results.add('links: and asking for one makes this no server of links',
                    get(made_up).status == 405 and not os.path.isdir(os.path.join(private, 'state', 'store',
                                                                               hashlib.sha1(b'remote.link').hexdigest())),
                    str(get(made_up)))

        # ---- the first links, asked for at once: one key, and each link good
        value(call('putFile', 'pictures', 'dot', b64(png), 'image/png'))
        first = [None] * 6

        def ask(n):
            first[n] = link_to('pictures', 'dot', 600)
        threads = [threading.Thread(target=ask, args=(n,)) for n in range(len(first))]
        for th in threads:
            th.start()
        for th in threads:
            th.join()
        got = [get(link).status if re.match(LINK_SHAPE, link or '') else link for link in first]
        results.add('links: the first links, made at once, are all good (one key was made)', got == [200] * len(first), str(got))
        key_folder = os.path.join(private, 'state', 'store', hashlib.sha1(b'remote.link').hexdigest())
        results.add('links: the key is one record in the state folder, the server user\'s alone',
                    os.path.isdir(key_folder) and len([n for n in os.listdir(key_folder) if n.endswith('.rec')]) == 1
                    and (os.name == 'nt' or all(os.stat(os.path.join(key_folder, n)).st_mode & 0o077 == 0
                                                for n in os.listdir(key_folder))), str(os.listdir(key_folder) if os.path.isdir(key_folder) else None))
        with open(os.path.join(key_folder, [n for n in os.listdir(key_folder) if n.endswith('.rec')][0]), 'rb') as f:
            key_hex = f.read().split(b'\n')[-1].decode('ascii', 'replace')
        # (32 random bytes: no eight of its letters come twice, which
        # eight random letters said eight times over would)
        random_key = lambda text: bool(re.match(r'[0-9a-f]{64}\Z', text)) and len(set(text[i:i + 8] for i in range(0, 64, 8))) == 8
        results.add('links: the key is 64 letters of hex, no part of them said twice', random_key(key_hex), '%d letters' % len(key_hex))

        # ---- what a link is
        link = link_to('pictures', 'dot')
        m = re.match(LINK_SHAPE, link)
        results.add('links: a link is the page\'s name and a signed text', bool(m) and m.group(1) == 'l.lc' and m.group(3) == '-'
                    and m.group(5) == '' and abs(int(m.group(2)) - time.time() - 300) < 30, link)
        results.add('links: nothing in it names the store, the key or the signing key',
                    'pictures' not in link and 'dot' not in link.split('?')[1].replace('.', '') and key_hex not in link
                    and len(key_hex) == 64, link)
        expected = hmac.new(key_hex.encode('ascii'), b'beyond-remote link 1\n' + link.split('?l=')[1].rsplit('.', 1)[0].encode('ascii'),
                            hashlib.sha256).digest()
        results.add('links: the signature is the HMAC-SHA256 of the text under the kept key',
                    base64.urlsafe_b64encode(expected).decode('ascii').rstrip('=') == link.rsplit('.', 1)[1], link)

        # ---- what a GET for it answers
        mark = len(t.lines)
        a = get(link)
        results.add('links: a GET answers with the file', a.status == 200 and a.body == png, '%s %r' % (a.status, a.body[:40]))
        results.add('links: a picture is served as the picture it is, to be shown',
                    one(a, 'Content-Type') == 'image/png' and one(a, 'Content-Disposition') == 'inline; filename="file.png"',
                    str(a.headers))
        results.add('links: with the headers that keep it from being anything else',
                    one(a, 'X-Content-Type-Options') == 'nosniff' and one(a, 'Content-Security-Policy') == "sandbox; default-src 'none'"
                    and one(a, 'Referrer-Policy') == 'no-referrer', str(a.headers))
        cache = one(a, 'Cache-Control') or ''
        m = re.match(r'^private, max-age=([0-9]+)$', cache)
        results.add('links: kept by the one browser, and no longer than the link lasts', bool(m) and 240 <= int(m.group(1)) <= 300, cache)
        tag = one(a, 'ETag') or ''
        results.add('links: its length, a tag for its bytes, and that parts can be asked for',
                    one(a, 'Content-Length') == str(len(png)) and re.match(r'^"[0-9a-f]{32}"$', tag) is not None
                    and one(a, 'Accept-Ranges') == 'bytes', str(a.headers))
        results.add('links: no session is started and no other site is let in',
                    not a.header('Set-Cookie') and not a.header('Access-Control-Allow-Origin'), str(a.headers))
        results.add('links: a link that was good leaves nothing in the log', 'call link' not in log_since(mark), log_since(mark)[-300:])
        a = get(link, method='HEAD')
        results.add('links: a HEAD is told all of that and sent nothing',
                    a.status == 200 and a.body == b'' and one(a, 'Content-Length') == str(len(png))
                    and one(a, 'Content-Type') == 'image/png' and one(a, 'ETag') == tag, '%s %s' % (a.status, a.headers))
        a = send(port, method='GET', path='/' + link.replace('?l=', '?from=a-letter&l=') + '&seen=1')
        results.add('links: a link among other things in the address is found', a.status == 200 and a.body == png, str(a.status))
        a = send(port, path='/' + link, call='ping')
        results.add('links: a call sent to a link\'s address is a call', value(a) == 'pong', str(a))
        for name, path in (('alone', '/l.lc'), ('with other things after it', '/l.lc?x=1&y=2'),
                           ('with a text no link is made of', '/l.lc?l=a%20b'), ('with a link too long to be one', '/l.lc?l=' + 'a' * 701)):
            a = send(port, method='GET', path=path)
            results.add('links: the page %s is still refused as a call sent with GET' % name,
                        a.status == 405 and a.code == 'method' and a.body == plain.body, str(a))

        # ---- a page saved with Windows line ends (as a Windows checkout,
        # or an editor there, saves one) and ending at ?>, as the kit's
        # do: the same file, byte for byte. (The engine leaves out an LF
        # after a page's last ?>, not a CR LF: when the kit's pages ended
        # in ?> and a line end, on Windows every answer ended in that
        # CR LF, every file a link gave out too)
        with open(os.path.join(t.kit, 'site', 'crlf.lc'), 'w', encoding='utf-8', newline='') as f:
            f.write((BACKEND_PAGE % (more + '\n')).rstrip('\n').replace('\n', '\r\n'))
        made = value(call('linkTo', 'pictures', 'dot', page='/crlf.lc'))
        b = get(made) if isinstance(made, str) and made.startswith('crlf.lc?l=') else None
        results.add('links: a page saved with Windows line ends, ending at ?>, gives the file byte for byte',
                    b is not None and b.status == 200 and b.body == png and one(b, 'Content-Length') == str(len(png)),
                    '%s %r' % (made, (b.status, b.body[-8:]) if b is not None else None))

        # ---- parts of it
        size = len(png)
        for name, asked, status, first_byte, last_byte in (
                ('the first ten bytes', 'bytes=0-9', 206, 0, 9), ('from a byte to the end', 'bytes=700-', 206, 700, size - 1),
                ('the last five', 'bytes=-5', 206, size - 5, size - 1), ('one byte', 'bytes=5-5', 206, 5, 5),
                ('more than there is', 'bytes=10-99999', 206, 10, size - 1), ('the last, more than there is', 'bytes=-99999', 206, 0, size - 1),
                ('all of it as a part', 'bytes=0-', 206, 0, size - 1), ('the last byte', 'bytes=%d-' % (size - 1), 206, size - 1, size - 1)):
            a = get(link, headers={'Range': asked})
            results.add('links: a part: %s' % name,
                        a.status == status and a.body == png[first_byte:last_byte + 1]
                        and one(a, 'Content-Range') == 'bytes %d-%d/%d' % (first_byte, last_byte, size)
                        and one(a, 'Content-Length') == str(last_byte - first_byte + 1) and one(a, 'Content-Type') == 'image/png',
                        '%s %s %r' % (a.status, one(a, 'Content-Range'), a.body[:20]))
        for name, asked in (('past the end', 'bytes=%d-' % size), ('far past it', 'bytes=99999-100000'), ('the last none', 'bytes=-0')):
            a = get(link, headers={'Range': asked})
            results.add('links: a part that is not there (%s) is refused with the length' % name,
                        a.status == 416 and one(a, 'Content-Range') == 'bytes */%d' % size and png[:8] not in a.body
                        and (one(a, 'Content-Type') or '').startswith('text/plain'), '%s %s' % (a.status, a.headers))
        for name, asked in (('several parts', 'bytes=0-1,4-5'), ('a part that ends before it begins', 'bytes=9-2'),
                            ('another unit', 'lines=1-2'), ('no numbers', 'bytes=-'), ('words', 'bytes=first-last')):
            a = get(link, headers={'Range': asked})
            results.add('links: what is no one part (%s) is answered with the whole' % name,
                        a.status == 200 and a.body == png and not a.header('Content-Range'), '%s %r' % (a.status, a.body[:20]))
        a = get(link, headers={'Range': 'bytes=0-9', 'If-Range': tag})
        b = get(link, headers={'Range': 'bytes=0-9', 'If-Range': '"0123456789abcdef0123456789abcdef"'})
        results.add('links: a part of the bytes a browser has (If-Range), and the whole when they are others',
                    a.status == 206 and a.body == png[:10] and b.status == 200 and b.body == png, '%s %s' % (a.status, b.status))
        a = get(link, method='HEAD', headers={'Range': 'bytes=0-9'})
        results.add('links: a HEAD for a part', a.status == 206 and a.body == b'' and one(a, 'Content-Length') == '10'
                    and one(a, 'Content-Range') == 'bytes 0-9/%d' % size, '%s %s' % (a.status, a.headers))

        # ---- bytes a browser has already
        for name, given, status in (('the tag', tag, 304), ('any', '*', 304), ('the tag among others', '"abc", %s' % tag, 304),
                                    ('a weak one', 'W/%s' % tag, 304), ('another tag', '"0123456789abcdef0123456789abcdef"', 200)):
            a = get(link, headers={'If-None-Match': given})
            results.add('links: If-None-Match with %s' % name,
                        a.status == status and (a.body == b'' and one(a, 'ETag') == tag and not a.header('Content-Length')
                                                if status == 304 else a.body == png), '%s %r %s' % (a.status, a.body[:20], a.headers))
        other = b'\x89PNG\r\n\x1a\n' + bytes(reversed(range(256))) * 3
        value(call('putFile', 'pictures', 'dot', b64(other), 'image/png'))
        a = get(link, headers={'If-None-Match': tag})
        results.add('links: a file kept anew under its key is what the link gives, with another tag',
                    a.status == 200 and a.body == other and one(a, 'ETag') not in (None, tag), '%s %s' % (a.status, one(a, 'ETag')))
        value(call('putFile', 'pictures', 'dot', b64(png), 'image/png'))
        results.add('links: and the same bytes have the same tag again', one(get(link), 'ETag') == tag, '')

        # ---- a link that was changed, or is none of this server's
        text = link.split('?l=')[1]
        until, flags, which, name64, mac = text.split('.')
        value(call('putFile', 'docs', 'other', b64(b'the other file'), 'text/plain'))
        link2 = link_to('docs', 'other', 300)
        until2, flags2, which2, name642, mac2 = link2.split('?l=')[1].split('.')
        flip = 'B' if mac[5] != 'B' else 'C'
        changed = (
            ('a later end', '.'.join((str(int(until) + 86400), flags, which, name64, mac))),
            ('saved in place of shown', '.'.join((until, 'd', which, name64, mac))),
            ('another file', '.'.join((until, flags, which2, name64, mac))),
            ('another name', '.'.join((until, flags, which, 'eC5odG1s', mac))),
            ('one letter of the signature', '.'.join((until, flags, which, name64, mac[:5] + flip + mac[6:]))),
            # (the last of its 43 letters holds two bits no byte reads:
            # this text reads as the signature's very bytes)
            ('its last letter, another text of the same bytes', '.'.join((until, flags, which, name64, mac[:-1] + B64URL[
                B64URL.index(mac[-1]) ^ 1]))),
            ('a shorter signature', '.'.join((until, flags, which, name64, mac[:-1]))),
            ('a longer one', '.'.join((until, flags, which, name64, mac + 'A'))),
            ('no signature', '.'.join((until, flags, which, name64, ''))),
            ('the signature of another link', '.'.join((until, flags, which, name64, mac2))),
            ('another link\'s file under this one\'s signature', '.'.join((until2, flags2, which2, name642, mac))),
            ('a part more', '.'.join((until, flags, which, name64, 'x', mac))),
            ('a part less', '.'.join((until, flags, which, mac))),
            ('the record in capitals', '.'.join((until, flags, which.upper(), name64, mac))),
            ('a signature of nothing', '.'.join((until, flags, which, name64, 'A' * 43))),
            ('a signature made with a guessed key',
             '.'.join((until, flags, which, name64, base64.urlsafe_b64encode(hmac.new(
                 b'0' * 64, b'beyond-remote link 1\n' + '.'.join((until, flags, which, name64)).encode('ascii'),
                 hashlib.sha256).digest()).decode('ascii').rstrip('=')))),
            ('a signature without the words before the text',
             '.'.join((until, flags, which, name64, base64.urlsafe_b64encode(hmac.new(
                 key_hex.encode('ascii'), '.'.join((until, flags, which, name64)).encode('ascii'),
                 hashlib.sha256).digest()).decode('ascii').rstrip('=')))))
        mark = len(t.lines)
        for name, text2 in changed:
            a = get('l.lc?l=' + text2)
            results.add('links: a changed link gets no file: %s' % name,
                        a.status == 404 and a.body == b'There is no such link.' and one(a, 'Content-Type') == 'text/plain; charset=utf-8'
                        and one(a, 'Cache-Control') == 'no-store' and one(a, 'X-Content-Type-Options') == 'nosniff'
                        and not a.header('ETag') and not a.header('Content-Disposition'), '%s %r' % (a.status, a.body[:60]))
        refusals = [line for line in t.lines[mark:] if 'call link: refused:' in line]
        results.add('links: each is written in the log, which says no more than why',
                    len(refusals) == len(changed) and not [line for line in refusals if mac in line or which in line or key_hex in line],
                    '%d of %d: %s' % (len(refusals), len(changed), refusals[:2]))
        # ---- and a link signed with the server's own key, by someone
        # who has it (the check read it from the state folder): what a
        # link says is still held to what remoteFileLink makes
        def signed(*parts):
            text3 = '.'.join(parts)
            made = hmac.new(key_hex.encode('ascii'), b'beyond-remote link 1\n' + text3.encode('ascii'), hashlib.sha256).digest()
            return 'l.lc?l=' + text3 + '.' + base64.urlsafe_b64encode(made).decode('ascii').rstrip('=')
        results.add('links: (the check signs a link as the server does)', signed(until, flags, which, name64) == link
                    and get(signed(until, 'd', which, name64)).status == 200, signed(until, flags, which, name64))
        raw_name = base64.urlsafe_b64encode(b'x"\r\nSet-Cookie: a=b\r\n\r\n<p>').decode('ascii').rstrip('=')
        a = get(signed(until, flags, which, raw_name))
        results.add('links: a name is cleaned again when a link is read, whoever signed it',
                    a.status == 200 and a.body == png and not a.header('Set-Cookie')
                    and one(a, 'Content-Disposition') == 'inline; filename="x___Set-Cookie_ a_b_____p_"', '%s %s' % (a.status, a.headers))
        value(call('keep', 'things', 'one', 'a text of the store'))
        value(call('keep', 'things', 'two', {'name': 'Ada', 'lines': [1, 2]}))
        for name, parts in (
                ('a flag there is not', (until, 'x', which, name64)), ('an end that is no number', ('soon', flags, which, name64)),
                ('a record that is no two digests', (until, flags, 'z' * 80, name64)), ('a record too short', (until, flags, which[:78], name64)),
                ('a record of a store that keeps texts', (until, flags, hashlib.sha1(b'things').hexdigest() + hashlib.sha1(b'one').hexdigest(), name64)),
                ('a record of a store that keeps arrays', (until, flags, hashlib.sha1(b'things').hexdigest() + hashlib.sha1(b'two').hexdigest(), name64)),
                ('the record of the key itself', (until, flags, hashlib.sha1(b'remote.link').hexdigest() + hashlib.sha1(b'key').hexdigest(), name64))):
            a = get(signed(*parts))
            results.add('links: signed with the server\'s key, %s still gets no file' % name,
                        a.status == 404 and b'Ada' not in a.body and b'a text of the store' not in a.body and key_hex.encode('ascii') not in a.body,
                        '%s %r' % (a.status, a.body[:80]))
        results.add('links: (those records are where the check looked for them)',
                    all(os.path.isfile(os.path.join(private, 'state', 'store', hashlib.sha1(store).hexdigest(), hashlib.sha1(key).hexdigest() + '.rec'))
                        for store, key in ((b'things', b'one'), (b'things', b'two'), (b'remote.link', b'key'))), '')
        a = get('l.lc?l=' + '.'.join((until, flags, which, name64, mac)), method='HEAD')
        b = get('l.lc?l=' + '.'.join((until, 'd', which, name64, mac)), method='HEAD')
        results.add('links: a HEAD for a changed link is told the same and sent nothing',
                    a.status == 200 and b.status == 404 and b.body == b'', '%s %s' % (a.status, b.status))

        # ---- a link that has run out
        brief = link_to('pictures', 'dot', 1)
        results.add('links: a link of a second is good in it', get(brief).status == 200, brief)
        time.sleep(2.2)
        a = get(brief)
        results.add('links: and has run out after it', a.status == 410 and a.body == b'This link has run out.'
                    and one(a, 'Cache-Control') == 'no-store' and (one(a, 'Content-Type') or '').startswith('text/plain'), str(a))
        a = get(brief, headers={'If-None-Match': tag, 'Range': 'bytes=0-1'})
        results.add('links: whatever else the request says', a.status == 410, str(a.status))
        results.add('links: one of a week is the longest', re.match(LINK_SHAPE, link_to('pictures', 'dot', 604800)) is not None, '')
        mark = len(t.lines)
        for name, params, why in (
                ('longer than a week', ('pictures', 'dot', 604801), 'remoteFileLink: a link lasts from 1 to 604800 seconds (a week)'),
                ('of no seconds', ('pictures', 'dot', 0), 'remoteFileLink: a link lasts from 1 to'),
                ('of seconds that are words', ('pictures', 'dot', 'soon'), 'remoteFileLink: a link lasts from 1 to'),
                ('of half a second', ('pictures', 'dot', 0.5), 'remoteFileLink: a link lasts from 1 to'),
                ('with an option there is not', ('pictures', 'dot', 60, {'inline': True}), 'remoteFileLink: no such option: inline'),
                ('with options that are a text', ('pictures', 'dot', 60, 'download'), 'remoteFileLink: the options are an array'),
                ('to a page that is a path', ('pictures', 'dot', 60, {'page': '../private/x.lc'}), 'remoteFileLink: the page is a file\'s name'),
                ('to a page on another site', ('pictures', 'dot', 60, {'page': 'https://elsewhere.example/x'}), 'remoteFileLink: the page is a file\'s name'),
                ('to a store of the library\'s own', ('remote.users', 'k', 60), 'remoteFileLink: a store\'s name does not begin with')):
            a = call('linkTo', *params)
            results.add('links: a link %s is the handler\'s mistake, said in the log' % name,
                        a.status == 500 and a.code == 'internal' and why in log_since(mark), '%s %s' % (a, log_since(mark)[-200:]))

        # ---- the options
        a = get(link_to('pictures', 'dot', 60, {'download': True}))
        results.add('links: "download" has a picture saved, and it is still the picture',
                    a.status == 200 and a.body == png and one(a, 'Content-Type') == 'image/png'
                    and one(a, 'Content-Disposition') == 'attachment; filename="file.png"', str(a.headers))
        a = get(link_to('pictures', 'dot', 60, {'download': 'yes'}))
        results.add('links: nothing but true is "download"', one(a, 'Content-Disposition') == 'inline; filename="file.png"', str(a.headers))
        a = get(link_to('pictures', 'dot', 60, {'name': 'Ada in 1843.png'}))
        results.add('links: "name" is the name it is saved under', one(a, 'Content-Disposition') == 'inline; filename="Ada in 1843.png"',
                    str(a.headers))
        hostile = '../../x"\r\nSet-Cookie: a=b\r\n\r\n<script>.html'
        a = get(link_to('pictures', 'dot', 60, {'name': hostile}))
        results.add('links: a name is letters, digits, spaces and . _ - and never a header\'s line',
                    a.status == 200 and a.body == png and not a.header('Set-Cookie')
                    and one(a, 'Content-Disposition') == 'inline; filename="_.._x___Set-Cookie_ a_b_____script_.html"',
                    str(a.headers))
        a = get(link_to('pictures', 'dot', 60, {'name': 'x' * 300 + '.png'}))
        results.add('links: and 120 characters at most', one(a, 'Content-Disposition') == 'inline; filename="%s"' % ('x' * 120), str(a.headers))
        a = get(link_to('pictures', 'dot', 60, {'name': '...'}))
        results.add('links: a name of dots alone is no name', one(a, 'Content-Disposition') == 'inline; filename="file.png"', str(a.headers))
        other_page = link_to('pictures', 'dot', 60, {'page': 'friend.lc'})
        results.add('links: "page" names the page the link is read from', other_page.startswith('friend.lc?l=')
                    and get(other_page).status == 200 and get(other_page.replace('friend.lc', 'l.lc')).status == 200, other_page)

        # ---- never a page of the site
        script = b'<!doctype html><script>document.title = "ran"</script>'
        svg = b'<svg xmlns="http://www.w3.org/2000/svg"><script>alert(1)</script></svg>'
        kinds = (
            ('a page of HTML', 'page', script, 'text/html', 'application/octet-stream', 'file'),
            ('HTML called a picture', 'liar', script, 'image/png', 'application/octet-stream', 'file'),
            ('an SVG', 'svg', svg, 'image/svg+xml', 'application/octet-stream', 'file'),
            ('a script', 'js', b'alert(1)', 'text/javascript', 'application/octet-stream', 'file'),
            ('a type in capitals', 'caps', script, 'TEXT/HTML', 'application/octet-stream', 'file'),
            ('a type that is no type', 'odd', b'x', 'audio/x" y', 'application/octet-stream', 'file'),
            ('plain text', 'text', 'café, plainly'.encode('utf-8'), 'text/plain', 'text/plain; charset=utf-8', 'file'),
            ('sound', 'sound', b'ID3\x04' + b'\0' * 30, 'audio/mpeg', 'audio/mpeg', 'file'),
            ('film', 'film', b'\0\0\0\x18ftypmp42' + b'\0' * 30, 'Video/MP4', 'video/mp4', 'file'),
            ('a PDF', 'pdf', b'%PDF-1.7\n%\xe2\xe3\xcf\xd3\n', 'application/pdf', 'application/pdf', 'file.pdf'),
            ('a PDF called HTML', 'pdf2', b'%PDF-1.7\n%\xe2\xe3\xcf\xd3\n', 'text/html', 'application/pdf', 'file.pdf'),
            ('a zip', 'zip', b'PK\x03\x04' + b'\0' * 26, '', 'application/zip', 'file.zip'),
            ('a program', 'exe', b'MZ\x90\0' + b'\0' * 60, 'application/x-msdownload', 'application/octet-stream', 'file'))
        for name, key, data, said, served, saved in kinds:
            value(call('putFile', 'docs', key, b64(data), said))
            a = get(link_to('docs', key, 60))
            results.add('links: %s is handed over to be saved, never shown as a page of the site' % name,
                        a.status == 200 and a.body == data and one(a, 'Content-Type') == served
                        and one(a, 'Content-Disposition') == 'attachment; filename="%s"' % saved
                        and one(a, 'X-Content-Type-Options') == 'nosniff'
                        and one(a, 'Content-Security-Policy') == "sandbox; default-src 'none'", '%s %s' % (a.status, a.headers))
        shown = {'jpeg': (b'\xff\xd8\xff\xe0' + b'\0' * 40, 'file.jpg'), 'gif': (b'GIF89a' + b'\0' * 20, 'file.gif'),
                 'webp': (b'RIFF\x10\0\0\0WEBPVP8 ' + b'\0' * 8, 'file.webp')}
        for kind in sorted(shown):
            value(call('putFile', 'docs', kind, b64(shown[kind][0]), 'text/html'))
            a = get(link_to('docs', kind, 60))
            results.add('links: a %s is shown as one, whatever it was called' % kind,
                        a.status == 200 and one(a, 'Content-Type') == 'image/' + kind
                        and one(a, 'Content-Disposition') == 'inline; filename="%s"' % shown[kind][1], str(a.headers))
        every = bytes(range(256)) * 600
        value(call('putFile', 'docs', 'every', b64(every), 'application/x-test'))
        big = link_to('docs', 'every', 60)
        a = get(big)
        results.add('links: every byte of a larger file comes as it was kept', a.status == 200 and a.body == every
                    and one(a, 'Content-Length') == str(len(every)), '%s %d' % (a.status, len(a.body)))
        a = get(big, headers={'Range': 'bytes=70000-70255'})
        results.add('links: and a part from its middle', a.status == 206 and a.body == every[70000:70256], '%s %d' % (a.status, len(a.body)))
        large = b''.join(hashlib.sha256(b'%d' % n).digest() for n in range(93750))
        value(call('putFile', 'docs', 'large', b64(large), 'application/x-test', page='/big.lc'))
        a = get(link_to('docs', 'large', 60))
        b = get(link_to('docs', 'large', 60), headers={'Range': 'bytes=1500001-1600000'})
        results.add('links: three megabytes come whole, and a hundred thousand bytes from their middle',
                    a.status == 200 and a.body == large and one(a, 'Content-Length') == str(len(large))
                    and b.status == 206 and b.body == large[1500001:1600001], '%s %d %s %d' % (a.status, len(a.body), b.status, len(b.body)))

        # ---- a file that went, and one of a user's own
        value(call('putFile', 'docs', 'gone', b64(b'here for now'), 'text/plain'))
        gone = link_to('docs', 'gone', 60)
        results.add('links: a file is there', get(gone).body == b'here for now', '')
        value(call('dropFile', 'docs', 'gone'))
        a = get(gone)
        results.add('links: a link to a file deleted since says so', a.status == 404 and a.body == b'The file this link was for is no longer there.',
                    str(a))
        value(call('signUp', 'ada', 'a long password of ada'))
        a = call('signIn', 'ada', 'a long password of ada')
        ada = {'cookie': session_cookie(a)[0], 'csrf': (a.json or {}).get('csrf')}
        refused(results, 'links: a handler for the signed-in is not for a stranger', call('myLink', 60), 401, 'sign_in')
        value(call('myFile', b64(b'for ada alone'), who=ada))
        mine = value(call('myLink', 60, who=ada))
        a = get(mine if isinstance(mine, str) else 'l.lc?l=none')
        results.add('links: a link to a user\'s own file gives it to whoever has the link, signed in or not',
                    a.status == 200 and a.body == b'for ada alone' and not a.header('Set-Cookie'), '%s %s' % (mine, a))
        results.add('links: and says nothing of whose it is', isinstance(mine, str) and 'ada' not in mine.split('?l=')[1].lower().replace('.', ' ').split()[2:3]
                    and re.match(LINK_SHAPE, mine) is not None, str(mine))
        a = get(mine, cookie=ada['cookie'])
        results.add('links: a session\'s cookie sent with a link is left alone', a.status == 200 and not a.header('Set-Cookie'), str(a.headers))
        results.add('links: and the session is as it was', (value(call('whoAmI', who=ada)) or {}).get('user') == 'ada',
                    str(call('whoAmI', who=ada)))

        # ---- several at once
        answers = [None] * 12

        def fetch(n):
            answers[n] = get(big if n % 2 else link)
        threads = [threading.Thread(target=fetch, args=(n,)) for n in range(len(answers))]
        for th in threads:
            th.start()
        for th in threads:
            th.join()
        results.add('links: twelve at once are each answered whole',
                    all(a is not None and a.status == 200 and a.body == (every if n % 2 else png) for n, a in enumerate(answers)),
                    str([a.status if a else None for a in answers]))

        # ---- the server's limits and lists hold for a link
        clear_of_window_end(600, 30)
        limited = link_to('pictures', 'dot', 600, {'page': 'limited.lc'})
        got = [get(limited) for _ in range(7)]
        results.add('links: links count against the address\'s limit (rateLimit)',
                    [a.status for a in got] == [200] * 5 + [429] * 2 and got[5].body.startswith(b'Too many requests')
                    and (one(got[5], 'Retry-After') or '').isdigit() and png[:8] not in got[5].body, str([a.status for a in got]))
        friend = link_to('pictures', 'dot', 600, {'page': 'friend.lc'})
        a = get(friend, headers={'Origin': 'https://friend.example'})
        results.add('links: a page of a listed site may read one with fetch',
                    a.status == 200 and one(a, 'Access-Control-Allow-Origin') == 'https://friend.example' and one(a, 'Vary') == 'Origin'
                    and not a.header('Access-Control-Allow-Credentials'), str(a.headers))
        a = get(friend, headers={'Origin': 'https://stranger.example'})
        results.add('links: a page of another site is told nothing that lets it', a.status == 200
                    and not a.header('Access-Control-Allow-Origin'), str(a.headers))
        audited = link_to('pictures', 'dot', 600, {'page': 'audited.lc'})
        get(audited)
        get(audited.replace('.-.', '.d.'))
        try:
            with open(audit, encoding='utf-8') as f:
                rows = [line.split('\t') for line in f.read().splitlines()]
        except OSError:
            rows = []
        results.add('links: each is a line of the audit file, as a call is: who asked, "link", the status',
                    [(r[1], r[2], r[3], r[4]) for r in rows if len(r) == 6] == [('127.0.0.1', 'link', '-', '200'), ('127.0.0.1', 'link', '-', '404')],
                    str(rows))

        # ---- where remoteServe is not what the page calls
        token = {'X-Check-Token': 'the token of the links check', 'Content-Type': 'application/json'}
        mark = len(t.lines)
        a = send(port, path='/linkhook.lc', body=b'{"id":"evt_1"}', headers=token, plain=True)
        results.add('links: in a webhook\'s handler a link with no page named is a mistake, said in the log',
                    a.status == 500 and 'name the page that clients call (the page option)' in log_since(mark), '%s %s' % (a, log_since(mark)[-300:]))
        a = send(port, path='/linkhook.lc', body=b'{"id":"evt_2","page":"l.lc"}', headers=token, plain=True)
        hooked = a.body.decode('ascii', 'replace').strip()
        results.add('links: with the page named it is a link of that page', a.status == 200 and hooked.startswith('l.lc?l=')
                    and get(hooked).body == png, '%s %s' % (a, hooked))
        a = get(hooked.replace('l.lc', 'linkhook.lc'))
        results.add('links: a webhook\'s page answers no link', a.status == 405, str(a))
        env = dict((k, v) for k, v in os.environ.items()
                   if k not in ('GATEWAY_INTERFACE', 'REQUEST_METHOD', 'DOCUMENT_ROOT', 'PATH_TRANSLATED', 'SCRIPT_FILENAME'))

        def job(name, before):
            with open(os.path.join(private, name), 'w', encoding='utf-8', newline='\n') as f:
                f.write(LINKS_JOB_PAGE % before)
            done = subprocess.run([engine, name], cwd=private, env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=120)
            return done.stdout.decode('utf-8', 'replace').replace('\r', ''), done.stderr.decode('utf-8', 'replace')
        said, err = job('job-link.lc', 'put "l.lc" into tOptions["page"]')
        made = said.split('\n')[0].strip()
        results.add('links: a job makes a link of the page it names', 'RESULT[]' in said and made.startswith('l.lc?l=')
                    and get(made).body == png, '%r %r' % (said, err[-200:]))
        said, err = job('job-nolink.lc', 'put empty into tOptions')
        results.add('links: and without a page named, fails and says why in the log',
                    'RESULT[failed]' in said and 'name the page that clients call (the page option)' in err, '%r %r' % (said, err[-300:]))

        # ---- every link ended at once
        before = [link, big, other_page, mine]
        results.add('links: links are good', [get(x).status for x in before] == [200] * 4, '')
        results.add('links: remoteForgetLinks', value(call('forgetLinks')) is True, '')
        a = get(link)
        results.add('links: ends every link given out before it', [get(x).status for x in before] == [404] * 4
                    and a.body == b'There is no such link.', str([get(x).status for x in before]))
        fresh = link_to('pictures', 'dot')
        results.add('links: and a link made after it is good', fresh != link and get(fresh).status == 200 and get(fresh).body == png, fresh)
        with open(os.path.join(key_folder, [n for n in os.listdir(key_folder) if n.endswith('.rec')][0]), 'rb') as f:
            new_key = f.read().split(b'\n')[-1].decode('ascii', 'replace')
        results.add('links: under another key, as random as the first', random_key(new_key) and new_key != key_hex
                    and not set(new_key[i:i + 8] for i in range(0, 64, 8)) & set(key_hex[i:i + 8] for i in range(0, 64, 8)), '')
        results.add('links: nothing of a key or a file\'s bytes was written to the log',
                    key_hex not in t.log_text() and new_key not in t.log_text() and 'for ada alone' not in t.log_text(), '')
    finally:
        t.close()


UPLOAD_APP = os.path.join(HERE, 'remote-check', 'upload-app.livecodescript')
# (the lines before remoteServe)
UPLOAD_PAGE = """<?lc
set the errorMode to "stderr"
start using stack "../private/jsoncodec.livecodescript"
start using stack "../private/beyond-remote-server.livecodescript"
remoteApp "../private/upload-app.livecodescript"
remoteExpose "takeFile,takePicture,takeOnce,takeTwo,takeAny,maybeFile,keepFile,runs,whoAmI,signUp,signIn"
remoteExpose "myUpload", "signedIn"
remoteOnce "takeOnce"
remoteParams "takeFile", "text 100", "file 3000000", "optional text 100"
remoteParams "takePicture", "file 2000 png,gif"
remoteParams "takeOnce", "file 100000", "text 100"
remoteParams "takeTwo", "file 1000", "file 1000"
remoteParams "maybeFile", "text 100", "optional file 1000"
remoteParams "myUpload", "file 100000"
remoteParams "keepFile", "text 100", "file 3000000", "optional text 100"
remoteSetOption "maxRequestBytes", "4000000"
remoteSetOption "rateLimit", "0"
remoteSetOption "passwordRounds", 100000
%s
remoteServe
?>
"""


def upload_framed(head, data):
    """An upload's body: the call's length in bytes, a line's end, the
    call, and the file's bytes."""
    return str(len(head)).encode('ascii') + b'\n' + head + data


def upload_body(call, params, place, data, **more):
    """An upload as a client writes one: the call with "file", the place
    of the parameter it left empty, and then the file."""
    head = dict({'v': 1, 'call': call, 'params': params, 'file': place}, **more)
    return upload_framed(json.dumps(head).encode('utf-8'), data)


def send_upload(port, body, path='/u.lc', headers=None, cookie=None, token=None):
    h = {'Content-Type': 'application/octet-stream', 'X-Beyond-Remote': '1'}
    h.update(headers or {})
    return send(port, path=path, body=body, headers=h, cookie=cookie, token=token, plain=True)


def upload_extras(kit):
    """What the checks of an upload through a real web server and by
    the clients need beside the sample: the application of
    check_uploads and a page for it. Before the server is set up, which
    opens the kit's files to its user."""
    shutil.copyfile(UPLOAD_APP, os.path.join(kit, 'private', 'upload-app.livecodescript'))
    with open(os.path.join(kit, 'site', 'u.lc'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(UPLOAD_PAGE % '')


def upload_came(answer, data, **fields):
    """True when a handler of the uploads' application says it was given
    data, whole, and the fields beside it."""
    said = (answer.json or {}).get('result') if answer.status == 200 else None
    return (isinstance(said, dict) and said.get('size') == len(data) and said.get('sha1') == hashlib.sha1(data).hexdigest()
            and all(said.get(k) == v for k, v in fields.items()))


# every value a byte can have, and the ones that end a line or a file
# where bytes are read as text
# base64 for an address, in the order of the values its letters stand for
B64URL = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_'

UPLOAD_EVERY = bytes(range(256)) * 3 + b'\r\n\x1a\x00\r\n\n\n0\n{}'


def check_upload_served(port, results, most=1048576, refused=(413,)):
    """An upload through a web server, which reads the request before
    the engine does: the bytes that reach the handler are the bytes
    that were sent, and a request past the web server's own limit
    (most) is refused by it."""
    a = send_upload(port, upload_body('takeFile', ['every byte', None, 'a note'], 2, UPLOAD_EVERY))
    results.add('uploads: a file sent after its call arrives whole, every byte value in it',
                upload_came(a, UPLOAD_EVERY, label='every byte', note='a note'), str(a))
    large = os.urandom(700000)
    a = send_upload(port, upload_body('takeFile', ['large', None], 2, large))
    results.add('uploads: 700000 bytes arrive whole', upload_came(a, large, label='large'), str(a)[:300])
    b = send(port, path='/u.lc', call='takeFile', params=['large', base64.b64encode(large[:60000]).decode('ascii')])
    a = send_upload(port, upload_body('takeFile', ['large', None], 2, large[:60000]))
    same = [dict((k, v) for k, v in ((x.json or {}).get('result') or {}).items() if k != 'number') for x in (a, b)]
    results.add('uploads: the handler is given what it is given for the same file inside a call',
                a.status == 200 and b.status == 200 and same[0] == same[1] and same[0].get('size') == 60000, '%s %s' % (a, b))
    a = send_upload(port, upload_body('takePicture', [None], 1, b'GIF89a' + b'\x00' * 3000))
    results.add('uploads: a file larger than the page lets one be is refused in words',
                a.status == 422 and a.code == 'bad_params' and 'at most 2000 bytes' in str(a), str(a))
    a = send_upload(port, b'no upload at all')
    results.add('uploads: a request that is not made as an upload is refused', a.status == 400 and a.code == 'bad_request', str(a))
    a = send_upload(port, upload_body('takeFile', ['past', None], 2, b'x' * (most + 1000)))
    results.add('uploads: one longer than the web server takes is refused by the web server', a.status in refused, str(a.status))
    a = send(port, path='/u.lc', call='runs')
    results.add('uploads: and no handler ran for the refused ones', (a.json or {}).get('result') == 4, str(a))


def check_uploads(engine, work, results, repo):
    """Uploads: a call whose file comes as the request's own bytes after
    the call, and not as base64 text inside it. That the bytes arrive
    whole, that the request is in everything else a call (the header,
    the session, the limits, the rules of the parameters, a key), where
    the bytes may go and where not, and what is no upload."""
    t = TryOut(engine, work, 'kit-uploads', repo)
    try:
        port = t.port
        private = os.path.join(t.kit, 'private')
        shutil.copyfile(UPLOAD_APP, os.path.join(private, 'upload-app.livecodescript'))
        audit = os.path.join(private, 'uploads-audit.txt')
        for name, extra in (('u.lc', ''), ('limited.lc', 'remoteSetOption "rateLimit", "3/600"'),
                            ('small.lc', 'remoteSetOption "maxRequestBytes", "5000"'),
                            ('friend.lc', 'remoteSetOption "allowedOrigins", "https://friend.example"'),
                            ('audited.lc', 'remoteSetOption "auditFile", "%s"' % audit.replace('\\', '/'))):
            with open(os.path.join(t.kit, 'site', name), 'w', encoding='utf-8', newline='\n') as f:
                f.write(UPLOAD_PAGE % extra)

        def call(name, *params, **kw):
            return send(port, path=kw.get('page', '/u.lc'), call=name, params=list(params),
                        cookie=kw.get('cookie'), token=kw.get('token'), headers=kw.get('headers'))

        def up(name, params, place, data, **kw):
            more = kw.pop('more', {})
            return send_upload(port, upload_body(name, params, place, data, **more), **kw)

        def value(a):
            return (a.json or {}).get('result') if a.status == 200 else 'status %s: %s' % (a.status, a)

        def b64(data):
            return base64.b64encode(data).decode('ascii')

        def no_number(a):
            said = value(a)
            return dict((k, v) for k, v in said.items() if k != 'number') if isinstance(said, dict) else said

        def runs():
            return value(call('runs'))

        def not_an_upload(a):
            return a.status == 400 and a.code == 'bad_request' and (a.json or {}).get('error', {}).get('message') == 'The request is not an upload.'

        every = UPLOAD_EVERY
        png = b'\x89PNG\r\n\x1a\n' + bytes(range(256)) * 3

        # ---- the bytes arrive, and the handler is given what a call gives it
        a = up('takeFile', ['every byte', None, 'a note'], 2, every)
        results.add('uploads: a file sent after its call arrives whole, every byte value in it',
                    upload_came(a, every, label='every byte', note='a note', kind='', user=''), str(a))
        results.add('uploads: answered as any call is', a.status == 200 and (a.json or {}).get('ok') is True and a.json.get('v') == 1
                    and a.header('Content-Type') == ['application/json; charset=utf-8'] and a.header('Cache-Control') == ['no-store']
                    and a.header('X-Content-Type-Options') == ['nosniff'], str(a.headers))
        b = call('takeFile', 'every byte', b64(every), 'a note')
        results.add('uploads: the handler is given what it is given for the same file inside a call',
                    isinstance(no_number(a), dict) and no_number(a) == no_number(b), '%s | %s' % (a, b))
        big = os.urandom(3000000)
        a = up('takeFile', ['big', None], 2, big)
        results.add('uploads: a file as large as the page lets one be (3000000 bytes)', upload_came(a, big, label='big', note=''), str(a)[:300])
        a = up('takeFile', ['big', None], 2, big + b'x')
        results.add('uploads: one byte more is refused in words',
                    a.status == 422 and a.code == 'bad_params' and 'Parameter 2 must be a file of at most 3000000 bytes.' in str(a), str(a))
        head = json.dumps({'v': 1, 'call': 'takeFile', 'params': ['señal ☃', None, 'Grüße'], 'file': 2},
                          ensure_ascii=False).encode('utf-8')
        a = send_upload(port, upload_framed(head, every))
        results.add('uploads: the length of the call is counted in bytes (a call with text beyond ASCII)',
                    upload_came(a, every, label='señal ☃', note='Grüße'), str(a))
        a = send_upload(port, str(len(head.decode('utf-8'))).encode('ascii') + b'\n' + head + every)
        results.add('uploads: counted in characters, it is no upload', not_an_upload(a), str(a))
        a = up('takeFile', ['spaced', None], 2, b' \n\t abc \r\n ')
        results.add('uploads: a file of blanks and line ends is kept as it is', upload_came(a, b' \n\t abc \r\n ', label='spaced'), str(a))

        # ---- the rules of the parameter hold: how large, of what kinds
        gif = b'GIF89a' + b'\x00' * 30
        a = up('takePicture', [None], 1, png)
        results.add('uploads: a picture of a kind the page takes', upload_came(a, png, kind='png'), str(a))
        a = up('takePicture', [None], 1, gif)
        results.add('uploads: and of another', upload_came(a, gif, kind='gif'), str(a))
        for label, data in (('a jpeg', b'\xff\xd8\xff\xe0' + b'\x00' * 30), ('a page of HTML', b'<!doctype html><script>1</script>'),
                            ('a file that only begins like a name of one', b'png' + b'\x00' * 30)):
            a = up('takePicture', [None], 1, data)
            results.add('uploads: %s is not of those kinds, by its own bytes' % label,
                        a.status == 422 and a.code == 'bad_params'
                        and 'Parameter 1 must be a file of one of these kinds: png, gif.' in str(a), str(a))
        a = up('takePicture', [None], 1, png + b'\x00' * (2000 - len(png)))
        results.add('uploads: a file of the most bytes the rule takes', a.status == 200 and value(a).get('size') == 2000, str(a))
        a = up('takePicture', [None], 1, png + b'\x00' * (2001 - len(png)))
        results.add('uploads: and of one more', a.status == 422 and 'Parameter 1 must be a file of at most 2000 bytes.' in str(a), str(a))

        # ---- what is no upload
        good = upload_body('takeFile', ['x', None], 2, b'abc')
        text = good.split(b'\n', 1)[1][:-3]
        size = str(len(text)).encode('ascii')
        raw = lambda fields: json.dumps(dict({'v': 1}, **fields)).encode('utf-8')
        before = runs()
        results.add('uploads: (the upload the next ones are made from is good)', upload_came(send_upload(port, good), b'abc', label='x')
                    and runs() == before + 1, '')
        before = runs()
        cases = (
            ('no length before the call', text + b'abc'),
            ('a length longer than the request', b'9999\n' + text + b'abc'),
            ('a length of nought', b'0\n' + text + b'abc'),
            ('a length with a sign', b'+' + size + b'\n' + text + b'abc'),
            ('a length after a space', b' ' + size + b'\n' + text + b'abc'),
            ('a length with a nought before it', b'0' + size + b'\n' + text + b'abc'),
            ('a length in hex', hex(len(text)).encode('ascii') + b'\n' + text + b'abc'),
            ('a length with a carriage return after it', size + b'\r\n' + text + b'abc'),
            ('a length of eight digits', b'10000000\n' + text + b'abc'),
            ('a length and a space', size + b' \n' + text + b'abc'),
            ('nothing at all', b''),
            ('a length and nothing', b'5\n'),
            ('a line end and nothing', b'\n'),
            ('a length one short of the call', str(len(text) - 1).encode('ascii') + b'\n' + text + b'abc'),
            ('a length one past the call', str(len(text) + 1).encode('ascii') + b'\n' + text + b'abc'),
            ('the place not left empty', upload_body('takeFile', ['x', 'y'], 2, b'abc')),
            ('the place left as an empty text', upload_body('takeFile', ['x', ''], 2, b'abc')),
            ('the place past the list', upload_body('takeFile', ['x'], 2, b'abc')),
            ('the place 0', upload_body('takeFile', ['x', None], 0, b'abc')),
            ('the place -1', upload_body('takeFile', ['x', None], -1, b'abc')),
            ('the place as text', upload_body('takeFile', ['x', None], '2', b'abc')),
            ('the place 2.0', upload_body('takeFile', ['x', None], 2.0, b'abc')),
            ('the place 2e0', upload_framed(b'{"v":1,"call":"takeFile","params":["x",null],"file":2e0}', b'abc')),
            ('the place 1234', upload_body('takeFile', ['x', None], 1234, b'abc')),
            ('the place true', upload_body('takeFile', ['x', None], True, b'abc')),
            ('the place a list', upload_body('takeFile', ['x', None], [2], b'abc')),
            ('the place null', upload_body('takeFile', ['x', None], None, b'abc')),
            ('no place', upload_framed(raw({'call': 'takeFile', 'params': ['x', None]}), b'abc')),
            ('parameters that are no list', upload_body('takeFile', {'label': 'x', 'data': None}, 1, b'abc')),
            ('no parameters', upload_framed(raw({'call': 'takeFile', 'file': 1}), b'abc')),
            ('the one parameter outside a list', upload_body('takePicture', None, 1, png)),
            ('several calls', upload_framed(raw({'calls': [{'call': 'takeFile', 'params': ['x', None]}], 'file': 2}), b'abc')),
            ('a call that is a list', upload_framed(b'[1,2,3]', b'abc')),
            ('a call that is no JSON', upload_framed(b'{"v":1,"call":', b'abc')),
            ('a call with no name', upload_framed(raw({'params': ['x', None], 'file': 2}), b'abc')),
        )
        for label, body in cases:
            a = send_upload(port, body)
            results.add('uploads: no upload: ' + label, not_an_upload(a), str(a))
        for place in (9, 123):
            a = up('takeFile', ['x', None], place, b'abc')
            results.add('uploads: no upload: the place %d (a call takes eight parameters)' % place,
                        a.status == 400 and a.code == 'bad_request' and 'A call takes at most 8 parameters.' in str(a), str(a))
        a = send_upload(port, upload_framed(b'{"v":1,"call":"takeFile","file":2,"params":' + b'[' * 40 + b']' * 40 + b'}', b'abc'))
        results.add('uploads: no upload: a call of lists too deep', a.status == 400 and a.code == 'bad_request', str(a))
        results.add('uploads: no handler ran for any of them', runs() == before, '%s %s' % (before, runs()))

        # ---- where the bytes may go
        before = runs()
        for label, name, params, place, why in (
                ('a parameter the page calls a text', 'takeFile', [None, b64(b'abc')], 1, 'Parameter 1 is not a file.'),
                ('a handler the page says nothing of', 'takeAny', ['x', None], 2, 'Parameter 2 is not a file.'),
                ('a handler that takes nothing', 'runs', [None], 1, 'Parameter 1 is not a file.'),
                ('a parameter past the ones the page described', 'takePicture', ['x', None], 2, 'Parameter 2 is not a file.')):
            a = up(name, params, place, b'abc')
            results.add('uploads: the bytes go to no parameter but one the page calls a file: ' + label,
                        a.status == 422 and a.code == 'bad_params' and why in str(a), str(a))
        a = up('takeFile', ['x', None], 2, b'')
        results.add('uploads: no bytes for a file that must be there', a.status == 422 and 'Parameter 2 is missing.' in str(a), str(a))
        a = up('nothingOfThatName', [None], 1, b'abc')
        results.add('uploads: a call the page does not expose', a.status == 404 and a.code == 'no_such_call', str(a))
        results.add('uploads: no handler ran for those either', runs() == before, '%s %s' % (before, runs()))
        a = up('maybeFile', ['x', None], 2, b'')
        results.add('uploads: no bytes for a file that may be left out', upload_came(a, b'', label='x'), str(a))
        a = up('maybeFile', ['x', None], 2, b'abc')
        results.add('uploads: and some', upload_came(a, b'abc', label='x'), str(a))
        a = up('takeTwo', [None, b64(b'the second')], 1, b'the first')
        said = value(a)
        results.add('uploads: one file after the call and another inside it',
                    isinstance(said, list) and len(said) == 2 and said[0].get('sha1') == hashlib.sha1(b'the first').hexdigest()
                    and said[1].get('sha1') == hashlib.sha1(b'the second').hexdigest(), str(a))
        a = up('takeTwo', [b64(b'the first'), None], 2, b'the second')
        said = value(a)
        results.add('uploads: and the other way round',
                    isinstance(said, list) and len(said) == 2 and said[0].get('sha1') == hashlib.sha1(b'the first').hexdigest()
                    and said[1].get('sha1') == hashlib.sha1(b'the second').hexdigest(), str(a))
        a = send(port, path='/u.lc', body=json.dumps({'v': 1, 'call': 'takeFile', 'params': ['x', b64(b'abc')], 'file': 1}).encode('utf-8'))
        results.add('uploads: "file" in a call that is no upload is not looked at', upload_came(a, b'abc', label='x'), str(a))
        a = up('remote.hello', [None], 1, b'')
        results.add('uploads: hello asked the way an upload is sent is answered (how a client learns the server takes them)',
                    a.status == 200 and value(a) == {'protocol': 1, 'user': ''} and isinstance(a.json.get('csrf'), str), str(a))

        # ---- in everything else a call
        a = send(port, path='/u.lc', body=good, headers={'Content-Type': 'application/octet-stream'}, plain=True)
        results.add('uploads: without the X-Beyond-Remote header it is no call', a.status == 400 and a.code == 'not_a_call', str(a))
        for ctype in ('application/octet-stream; charset=binary', 'APPLICATION/Octet-Stream'):
            a = send_upload(port, good, headers={'Content-Type': ctype})
            results.add('uploads: sent as %s' % ctype, upload_came(a, b'abc', label='x'), str(a))
        for ctype in ('text/plain', 'application/x-www-form-urlencoded', 'multipart/form-data; boundary=x', 'application/octet', ''):
            a = send_upload(port, good, headers={'Content-Type': ctype})
            results.add('uploads: sent as %s it is refused as it always was' % (ctype or 'no type'),
                        a.status == 415 and a.code == 'content_type' and 'Calls are sent as application/json.' in str(a), str(a))
        a = send_upload(port, good, headers={'X-Beyond-Remote-Errors': 'body'})
        b = send_upload(port, b'no upload', headers={'X-Beyond-Remote-Errors': 'body'})
        results.add('uploads: a client that asks for its errors in the body gets them so', upload_came(a, b'abc')
                    and b.status == 200 and b.code == 'bad_request' and b.json.get('error', {}).get('status') == 400, str(b))
        a = send_upload(port, good, headers={'Origin': 'https://evil.example'})
        results.add('uploads: not from a page of another site', a.status == 403 and a.code == 'origin_refused', str(a))
        a = send(port, method='OPTIONS', path='/friend.lc', headers={
            'Origin': 'https://friend.example', 'Access-Control-Request-Method': 'POST',
            'Access-Control-Request-Headers': 'content-type,x-beyond-remote'})
        allowed = ','.join(a.header('Access-Control-Allow-Headers')).lower()
        b = send_upload(port, good, path='/friend.lc', headers={'Origin': 'https://friend.example'})
        results.add('uploads: from a page of a listed site, which a browser asks about first',
                    a.status == 204 and 'content-type' in allowed and 'x-beyond-remote' in allowed
                    and upload_came(b, b'abc') and b.header('Access-Control-Allow-Origin') == ['https://friend.example'],
                    '%s %s | %s' % (a.status, allowed, b))

        # ---- who is calling
        value(call('signUp', 'ada', 'lovelace-1843'))
        a = call('signIn', 'ada', 'lovelace-1843')
        cookie, csrf = session_cookie(a)[0], (a.json or {}).get('csrf')
        a = up('myUpload', [None], 1, b'mine')
        results.add('uploads: for a signed-in user, from nobody', a.status == 401 and a.code == 'sign_in', str(a))
        a = up('myUpload', [None], 1, b'mine', cookie=cookie)
        results.add('uploads: with the session and without its token', a.status == 403 and a.code == 'csrf', str(a))
        a = up('myUpload', [None], 1, b'mine', cookie=cookie, token='0' * 64)
        results.add('uploads: with a token that is not the session\'s', a.status == 403 and a.code == 'csrf', str(a))
        a = up('myUpload', [None], 1, b'mine', cookie=cookie, token=csrf)
        results.add('uploads: with both, the handler knows who sent it', upload_came(a, b'mine', user='ada', label='mine'), str(a))
        a = call('signIn', 'ada', 'lovelace-1843', headers={'X-Beyond-Remote-Auth': 'token'})
        bearer = (a.json or {}).get('token')
        a = up('myUpload', [None], 1, b'mine too', headers={'X-Beyond-Remote-Auth': 'token', 'X-Beyond-Token': bearer or 'none'})
        results.add('uploads: with a sign-in token', upload_came(a, b'mine too', user='ada'), str(a))
        a = up('myUpload', [None], 1, b'mine too', headers={'X-Beyond-Remote-Auth': 'token', 'X-Beyond-Token': '0' * 64})
        results.add('uploads: with a token nobody was given', a.status == 401 and a.code == 'sign_in', str(a))

        # ---- under a key: once, whichever way the file came
        key = 'upload-key-' + binascii.hexlify(os.urandom(8)).decode('ascii')
        before = runs()
        a = up('takeOnce', [None, 'once'], 1, b'the one file', more={'once': key})
        b = up('takeOnce', [None, 'once'], 1, b'the one file', more={'once': key})
        results.add('uploads: sent twice under a key, the handler runs once and the answer is the first one',
                    upload_came(a, b'the one file') and re.match(r'^[0-9a-f]{64}$', str(value(a).get('key'))) is not None
                    and value(a) == value(b) and runs() == before + 1, '%s | %s' % (a, b))
        c = send(port, path='/u.lc', body=json.dumps({'v': 1, 'call': 'takeOnce', 'params': [b64(b'the one file'), 'once'], 'once': key}).encode('utf-8'))
        results.add('uploads: the same file inside a call under that key is the same call', value(c) == value(a), str(c))
        d = up('takeOnce', [None, 'once'], 1, b'another file', more={'once': key})
        results.add('uploads: another file under that key is another call, and refused',
                    d.status == 422 and d.code == 'once_mismatch', str(d))
        e = up('takeOnce', [None, 'once'], 1, b'the one file', more={'once': 'short'})
        results.add('uploads: a key that is none', e.status == 400 and e.code == 'bad_request', str(e))

        # ---- the limits
        a = send_upload(port, upload_body('takeFile', ['x', None], 2, b'x' * 4000), path='/small.lc')
        b = send_upload(port, upload_body('takeFile', ['x', None], 2, b'x' * 6000), path='/small.lc')
        results.add('uploads: the page\'s longest request holds, and a file takes its own length of it',
                    upload_came(a, b'x' * 4000) and b.status == 413 and b.code == 'too_large', '%s | %s' % (a.status, b))
        b = send(port, path='/small.lc', call='takeFile', params=['x', b64(b'x' * 4000)])
        results.add('uploads: (inside a call the same file is a third longer, and too long for that page)',
                    b.status == 413 and b.code == 'too_large', str(b))
        clear_of_window_end(600, 30)
        got = [send_upload(port, good, path='/limited.lc') for _ in range(5)]
        results.add('uploads: uploads count against the address\'s limit (rateLimit)',
                    [a.status for a in got] == [200] * 3 + [429] * 2 and got[3].code == 'too_many'
                    and (''.join(got[3].header('Retry-After'))).isdigit(), str([a.status for a in got]))

        # ---- several at once
        files = [os.urandom(200000 + n) for n in range(6)]
        answers = [None] * len(files)

        def one_up(n):
            answers[n] = up('takeFile', ['at once %d' % n, None], 2, files[n])
        threads = [threading.Thread(target=one_up, args=(n,)) for n in range(len(files))]
        for th in threads:
            th.start()
        for th in threads:
            th.join()
        results.add('uploads: six at once each arrive whole',
                    all(a is not None and upload_came(a, files[n], label='at once %d' % n) for n, a in enumerate(answers)),
                    str([a.status if a else None for a in answers]))

        # ---- kept, and given out again
        marked = b'the-mark-of-the-uploads-check ' + every
        a = up('keepFile', ['kept one', None, 'application/x-kept'], 2, marked)
        link = value(a)
        g = send(port, method='GET', path='/' + link) if re.match(LINK_SHAPE, str(link)) else a
        results.add('uploads: a file kept by its handler comes back the same through a link', g.status == 200 and g.body == marked, str(a))
        a = send_upload(port, upload_body('takeFile', ['audited', None], 2, marked), path='/audited.lc')
        try:
            with open(audit, encoding='utf-8') as f:
                lines = [l for l in f.read().splitlines() if l.strip()]
        except OSError:
            lines = []
        results.add('uploads: an upload is one line of the auditFile, as its call',
                    upload_came(a, marked) and len(lines) == 1 and 'takeFile' in lines[0] and '200' in lines[0], str(lines))
        results.add('uploads: nothing of a file is written to the log or the audit file',
                    'the-mark-of-the-uploads-check' not in t.log_text() and 'the-mark-of-the-uploads-check' not in '\n'.join(lines), '')
    finally:
        t.close()


def check_notes(engine, work, results, repo):
    """The third sample (tools/remote/sample/notes): an application for
    many users made of the library's users, roles, store and declared
    parameters, deployed with the kit's own tool and used from outside as
    its page uses it."""
    top = os.path.join(work, 'notes')
    out = os.path.join(top, 'deployment')
    errors, warnings = remote_kit.deploy(os.path.join(repo, 'tools', 'remote', 'sample', 'notes'), out, repo)
    results.add('notes: the sample deploys with nothing wrong', not errors and not warnings, '%s %s' % (errors, warnings))
    if errors:
        return
    with open(os.path.join(repo, 'tools', 'remote', 'client', 'beyond-remote.js'), 'rb') as f:
        client = f.read()
    with open(os.path.join(out, 'site', 'beyond-remote.js'), 'rb') as f:
        results.add('notes: its page is given the web client of the day', f.read() == client, '')
    lines = []
    httpd = remote_kit.server(out, engine, 0, log=lines.append)
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    port = httpd.server_address[1]
    try:
        # (sign-ups are counted by the hour: do not start where one ends)
        if time.time() % 3600 > 3540:
            time.sleep(3600 - time.time() % 3600 + 1)

        def call(who, name, *params):
            who = who or {}
            return send(port, call=name, params=list(params), cookie=who.get('cookie'), token=who.get('csrf'))

        def value(a):
            return (a.json or {}).get('result') if a.status == 200 else 'status %s: %s' % (a.status, a)

        def enter(name, password, how='signIn'):
            a = call(None, how, name, password)
            cookie = session_cookie(a)[0]
            return {'cookie': cookie, 'csrf': (a.json or {}).get('csrf')} if a.status == 200 and cookie else None

        try:
            errors, warnings, _ = remote_kit.probe('http://127.0.0.1:%d/remote.lc' % port, kit=out)
        except remote_kit.KitError as e:
            errors, warnings = [str(e)], []
        results.add('notes: looked at from outside, nothing private is served', not errors and not warnings,
                    '; '.join(errors + warnings))
        for name, params in (('whoAmI', []), ('notes', []), ('addNote', ['x']), ('deleteNote', ['x']),
                             ('changePassword', ['a', 'b']), ('closeAccount', ['a']), ('people', []),
                             ('setEmail', ['a@example.org', 'b']), ('confirmEmail', ['a']),
                             ('setDisabled', ['x', True]), ('backup', []), ('restore', ['eA=='])):
            refused(results, 'notes: %s is for the signed in' % name, call(None, name, *params), 401, 'sign_in')
        refused(results, 'notes: a password too short to be one', call(None, 'signUp', 'root', 'short'), 422, 'weak_password')

        root = enter('Root', 'first-admin-pw', 'signUp')
        grace = enter('grace', 'hopper-1906', 'signUp')
        results.add('notes: two people make accounts', bool(root and grace), '')
        if not (root and grace):
            results.add('notes: the rest', False, '\n'.join(lines[-5:]))
            return
        me = value(call(root, 'whoAmI'))
        results.add('notes: the first of them is the admin', isinstance(me, dict) and me.get('user') == 'root'
                    and me.get('admin') is True and me.get('roles') == 'admin' and me.get('notes') == 0, str(me))
        me = value(call(grace, 'whoAmI'))
        results.add('notes: the second is not', isinstance(me, dict) and me.get('user') == 'grace'
                    and me.get('admin') is False and me.get('roles') == '', str(me))
        # (the sample sends no mail until its page is given an address
        # to send from; check_notes_mail turns it on)
        results.add('notes: as it comes, the server sends no mail and says so', me.get('mail') is False, str(me))
        refused(results, 'notes: so a forgotten password is the admin\'s to mend', call(None, 'forgot', 'grace'), 422, 'no_mail')
        refused(results, 'notes: a name already taken, however it is written', call(None, 'signUp', 'GRACE', 'another-pw-1'),
                422, 'name_taken')

        text = 'Buy gold leaf.\nAnd <b>silver</b> ☃ \U0001F600'
        got = value(call(root, 'addNote', text))
        results.add('notes: a note is kept, whole', isinstance(got, list) and len(got) == 1 and got[0].get('text') == text
                    and isinstance(got[0].get('when'), int) and got[0].get('id'), str(got))
        value(call(grace, 'addNote', 'first of mine'))
        got = value(call(grace, 'addNote', 'second of mine'))
        results.add('notes: each has their own, newest first', isinstance(got, list)
                    and [n.get('text') for n in got] == ['second of mine', 'first of mine'], str(got))
        mine = value(call(root, 'notes'))
        results.add('notes: and sees no one else\'s', isinstance(mine, list) and [n.get('text') for n in mine] == [text], str(mine))
        # another's note cannot be named: an id is one of the caller's own
        theirs = got[0]['id'] if isinstance(got, list) and got else 'x'
        after = value(call(root, 'deleteNote', theirs))
        results.add('notes: nor can delete one by its id', isinstance(after, list) and len(after) == 1
                    and len(value(call(grace, 'notes'))) == 2, str(after))
        after = value(call(grace, 'deleteNote', theirs))
        results.add('notes: its owner can', isinstance(after, list) and [n.get('text') for n in after] == ['first of mine'], str(after))

        # what the page declared is checked before a handler runs
        refused(results, 'notes: a note too long', call(grace, 'addNote', 'x' * 2001), 422, 'bad_params')
        refused(results, 'notes: a note that is no text', call(grace, 'addNote', {'text': 'x'}), 422, 'bad_params')
        refused(results, 'notes: a note with one thing too many', call(grace, 'addNote', 'x', 'y'), 422, 'bad_params')
        refused(results, 'notes: no note at all', call(grace, 'addNote'), 422, 'bad_params')
        refused(results, 'notes: a switch that is no switch', call(root, 'setDisabled', 'grace', 'yes'), 422, 'bad_params')

        # roles
        refused(results, 'notes: the people are for an admin', call(grace, 'people'), 403, 'forbidden')
        refused(results, 'notes: and so is shutting someone out', call(grace, 'setDisabled', 'Root', True), 403, 'forbidden')
        got = value(call(root, 'people'))
        results.add('notes: an admin sees who there is and how much they keep, and no note',
                    isinstance(got, list) and [(p.get('name'), p.get('notes'), p.get('disabled'), p.get('roles')) for p in got]
                    == [('grace', 1, False, ''), ('root', 1, False, 'admin')]
                    and 'first of mine' not in json.dumps(got) and 'hopper' not in json.dumps(got), str(got))
        refused(results, 'notes: an admin does not shut themselves out', call(root, 'setDisabled', 'root', True), 422, 'not_yourself')
        refused(results, 'notes: nor someone there is not', call(root, 'setDisabled', 'nobody', True), 422, 'no_user')
        got = value(call(root, 'setDisabled', 'grace', True))
        results.add('notes: a user is disabled', isinstance(got, list) and got[0].get('disabled') is True, str(got))
        refused(results, 'notes: which signs them out', call(grace, 'notes'), 401, 'sign_in')
        refused(results, 'notes: and keeps them out', call(None, 'signIn', 'grace', 'hopper-1906'), 422, 'sign_in_failed')
        value(call(root, 'setDisabled', 'grace', False))
        grace = enter('grace', 'hopper-1906')
        got = value(call(grace, 'notes')) if grace else None
        results.add('notes: enabled again, their notes are as they were',
                    isinstance(got, list) and [n.get('text') for n in got] == ['first of mine'], str(got))

        # the backup
        refused(results, 'notes: a backup is for an admin', call(grace, 'backup'), 403, 'forbidden')
        refused(results, 'notes: and so is putting one back', call(grace, 'restore', 'eA=='), 403, 'forbidden')
        a = call(root, 'backup')
        got = value(a)
        taken = base64.b64decode(got.get('base64', '')) if isinstance(got, dict) else b''
        try:
            records = remote_kit.read_backup(taken)[0]
        except remote_kit.KitError:
            records = {}
        results.add('notes: an admin is given a backup of the accounts and the notes', len(records) >= 4
                    and got.get('name') == 'notes-backup.brbackup' and got.get('size') == len(taken), str(a)[:200])
        added = value(call(grace, 'addNote', 'written after the backup')) if grace else None
        changed = value(call(grace, 'deleteNote', [n for n in added if n.get('text') == 'first of mine'][0]['id'])) \
            if isinstance(added, list) else None
        a = call(root, 'restore', base64.b64encode(taken).decode('ascii'))
        got = value(call(grace, 'notes')) if grace else None
        results.add('notes: a backup put back brings what was removed, and keeps what came since',
                    value(a) == len(records) and isinstance(changed, (list, str)) and isinstance(got, list)
                    and sorted(n.get('text') for n in got) == ['first of mine', 'written after the backup'], '%s %s' % (str(a)[:120], got))
        if isinstance(got, list):
            call(grace, 'deleteNote', [n for n in got if n.get('text') == 'written after the backup'][0]['id'])
        refused(results, 'notes: a file that is no backup changes nothing, and the page says so',
                call(root, 'restore', base64.b64encode(taken[:-5]).decode('ascii')), 422, 'not_a_backup')
        refused(results, 'notes: nor is a backup a megabyte and more taken',
                call(root, 'restore', base64.b64encode(b'x' * 1000001).decode('ascii')), 422, 'bad_params')

        # the account
        if grace:
            elsewhere = enter('grace', 'hopper-1906')
            refused(results, 'notes: a new password needs the old one', call(grace, 'changePassword', 'wrong-one', 'hopper-1992'),
                    422, 'sign_in_failed')
            refused(results, 'notes: and must be a password', call(grace, 'changePassword', 'hopper-1906', 'short'), 422, 'weak_password')
            a = call(grace, 'changePassword', 'hopper-1906', 'hopper-1992')
            cookie = session_cookie(a)[0]
            results.add('notes: the password is changed', a.status == 200 and bool(cookie), str(a))
            grace = {'cookie': cookie, 'csrf': (a.json or {}).get('csrf')}
            results.add('notes: whoever changed it stays signed in', isinstance(value(call(grace, 'notes')), list), '')
            refused(results, 'notes: every other session of theirs ends', call(elsewhere, 'notes'), 401, 'sign_in')
            refused(results, 'notes: the old password is no longer one', call(None, 'signIn', 'grace', 'hopper-1906'),
                    422, 'sign_in_failed')
            refused(results, 'notes: an account is closed with its password', call(grace, 'closeAccount', 'hopper-1906'),
                    422, 'sign_in_failed')
            results.add('notes: an account is closed', value(call(grace, 'closeAccount', 'hopper-1992')) is True, '')
            refused(results, 'notes: and its session with it', call(grace, 'notes'), 401, 'sign_in')
            got = value(call(root, 'people'))
            results.add('notes: the user is gone', isinstance(got, list) and [p.get('name') for p in got] == ['root'], str(got))
            again = enter('grace', 'hopper-2000', 'signUp')
            got = value(call(again, 'notes')) if again else None
            results.add('notes: and so are their notes, for whoever takes the name next', again is not None and got == '', str(got))
        refused(results, 'notes: an admin\'s account is not closed here', call(root, 'closeAccount', 'first-admin-pw'), 422, 'admin_stays')

        # nothing of it is where a browser can fetch it, and no password
        # is kept as it was typed
        kept = b''
        for folder, _, names in os.walk(out):
            for name in names:
                with open(os.path.join(folder, name), 'rb') as f:
                    data = f.read()
                if b'first-admin-pw' in data or b'hopper-' in data:
                    kept += os.path.join(folder, name).encode() + b' '
        results.add('notes: no file of the server holds a password', not kept, kept.decode())
        results.add('notes: nothing was written beside the page', sorted(os.listdir(os.path.join(out, 'site')))
                    == ['.htaccess', 'beyond-remote.LICENSE.txt', 'beyond-remote.js', 'index.html', 'remote.lc'],
                    str(sorted(os.listdir(os.path.join(out, 'site')))))
        codes = [call(None, 'signUp', 'more%d' % i, 'pass-word-%d' % i).code for i in range(4)]
        results.add('notes: the accounts one address makes are counted', codes == [None, None, 'too_many_accounts', 'too_many_accounts'], str(codes))
        got = value(call(root, 'people'))
        results.add('notes: and one too many is not kept', isinstance(got, list) and [p.get('name') for p in got] == ['grace', 'more0', 'more1', 'root'], str(got))
        results.add('notes: the server said nothing went wrong', not went_wrong(lines), '\n'.join(went_wrong(lines)[-5:]))
    finally:
        httpd.shutdown()
        httpd.server_close()


def check_signups_at_once(engine, work, results, repo, sample='notes', app='notes-app.livecodescript', extensions=None):
    """Twelve people who make their accounts in the same moment, on a
    deployment with no user yet: each has an account, and one of them is
    the admin. The first user there is the admin, which the sample
    decides under a lock; while it held that lock through the hashing of
    the password (a second or two each), the ninth and later waited ten
    seconds and were told "The server could not complete the call."
    (found by hand on a Linux PC, 2026-12-18). The deployment's copy is
    given room for twelve accounts from one address, which the sample
    as it comes has not."""
    top = os.path.join(work, sample + '-at-once')
    out = os.path.join(top, 'deployment')
    with_ = [os.path.join(extensions, CURL)] if extensions else []
    errors, _ = remote_kit.deploy(os.path.join(repo, 'tools', 'remote', 'sample', sample), out, repo, extensions=with_)
    if errors:
        results.add('%s, at once: the sample deploys' % sample, False, str(errors))
        return
    page = os.path.join(out, 'site', 'remote.lc')
    script = os.path.join(out, 'private', app)
    most = {'notes': 'constant kMostUsers = 500', 'members': 'constant kMostMembers = 500'}[sample]
    turn = {'notes': '   remoteStoreLock "notes.signup", 60', 'members': '   remoteStoreLock "club.signup", 60'}[sample]
    for path, old, new in ((page, 'remoteLimit "signUp", 5, 3600', 'remoteLimit "signUp", 500, 3600'),
                           (script, 'constant kMostNew = 5', 'constant kMostNew = 500'),
                           # (every account of a wave is made before the first of them has
                           # its turn, and one that is told it is full is still there while
                           # the next has its turn: what a slow machine does by itself now
                           # and then, as the Mac run of 2026-12-19 did, is done here every
                           # time)
                           (script, turn, '   wait 4 seconds\n' + turn),
                           (script, '\n   if tFull then', '\n   if tFull then wait 1 seconds\n   if tFull then'),
                           # (and room for fourteen accounts in all, for the second wave below)
                           (script, most, most.replace('500', '14'))):
        with open(path, encoding='utf-8', newline='') as f:
            text = f.read()
        if text.count(old) != 1:
            results.add('%s, at once: the deployment has the limit the check lifts' % sample, False, old)
            return
        with open(path, 'w', encoding='utf-8', newline='') as f:
            f.write(text.replace(old, new))
    lines = []
    httpd = remote_kit.server(out, engine, 0, log=lines.append)
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    port = httpd.server_address[1]
    try:
        answers = {}

        def join(n):
            answers[n] = send(port, call='signUp', params=['person%02d' % n, 'a-password-of-%02d' % n])
        # (and a thirteenth who asks for the first one's name in the same
        # moment: one of the two is refused, and whichever it is, there is
        # an admin. With the admin chosen before the account was made, the
        # one chosen could be the one refused, and nobody was the admin
        # ever after.)
        twin = {}

        def same():
            twin[0] = send(port, call='signUp', params=['person00', 'another-password'])
        threads = [threading.Thread(target=join, args=(n,)) for n in range(12)] + [threading.Thread(target=same)]
        for th in threads:
            th.start()
        for th in threads:
            th.join()
        pair = sorted([answers[0].status, twin[0].status])
        results.add('%s, at once: of two who ask for one name in the same moment one has it and one is told it is taken'
                    % sample, pair[0] == 200 and pair[1] != 200 and pair[1] < 500, str(pair))
        if answers[0].status != 200:
            answers[0] = twin[0]
        statuses = sorted(a.status for a in answers.values())
        results.add('%s, at once: twelve people who sign up in the same moment each have an account' % sample,
                    statuses == [200] * 12, '%s %s' % (statuses, [str(a)[:400] for a in answers.values() if a.status != 200][:2]))
        admins = []
        for n, a in sorted(answers.items()):
            cookie = session_cookie(a)[0] if a.status == 200 else None
            if not cookie:
                continue
            me = send(port, call='whoAmI', params=[], cookie=cookie, token=(a.json or {}).get('csrf'))
            me = (me.json or {}).get('result') if me.status == 200 else None
            if isinstance(me, dict) and (me.get('admin') is True or 'admin' in str(me.get('roles', '')).split(',')):
                admins.append(n)
        results.add('%s, at once: and one of them, no more and no fewer, is the admin' % sample, len(admins) == 1, str(admins))
        # the application takes fourteen accounts here: of six more in the
        # same moment two are made and four are told it is full (with the
        # number looked at only before the account was made, all six were
        # made; with the accounts still joining counted among those that
        # are in, each saw the ones refused before it, which were not gone
        # yet, and none was made, or one)
        more = {}

        def late(n):
            more[n] = send(port, call='signUp', params=['late%02d' % n, 'a-password-of-%02d' % n])
        threads = [threading.Thread(target=late, args=(n,)) for n in range(6)]
        for th in threads:
            th.start()
        for th in threads:
            th.join()
        made = [n for n, a in more.items() if a.status == 200]
        full = [n for n, a in more.items() if a.status != 200 and 'full' in str(a.json or a)]
        results.add('%s, at once: six more with room for two: two are made and four are told it is full' % sample,
                    len(made) == 2 and len(full) == 4, '%s made, %s full, %s' % (made, full, sorted(a.status for a in more.values())))
        for n in made:
            a = more[n]
            me = send(port, call='whoAmI', params=[], cookie=session_cookie(a)[0], token=(a.json or {}).get('csrf'))
            me = (me.json or {}).get('result') if me.status == 200 else None
            if not isinstance(me, dict) or me.get('admin') is True or 'admin' in str(me.get('roles', '')).split(','):
                admins.append('late%02d' % n)
        results.add('%s, at once: and there is still the one admin' % sample, len(admins) == 1, str(admins))
        results.add('%s, at once: the server said nothing went wrong' % sample,
                    not went_wrong(lines), '\n'.join(went_wrong(lines)[-5:]))
    finally:
        httpd.shutdown()
        httpd.server_close()


def check_notes_mail(engine, work, results, repo):
    """The Notes sample with mail turned on: an address that is
    confirmed by a code, and a forgotten password set again by one,
    asked for and used as the page does."""
    import email
    top = os.path.join(work, 'notes-mail')
    out = os.path.join(top, 'deployment')
    errors, _ = remote_kit.deploy(os.path.join(repo, 'tools', 'remote', 'sample', 'notes'), out, repo)
    results.add('notes mail: the sample deploys', not errors, str(errors))
    if errors:
        return
    mailfile = os.path.join(top, 'letters.mbox')
    page = os.path.join(out, 'site', 'remote.lc')
    with open(page, encoding='utf-8') as f:
        text = f.read()
    off = '-- remoteSetOption "mailFrom", "no-reply@example.org"\n-- remoteSetOption "mailName", "Notes"\n'
    results.add('notes mail: the page has the two lines that turn mail on, commented out', text.count(off) == 1, '')
    with open(page, 'w', encoding='utf-8', newline='\n') as f:
        f.write(text.replace(off, off.replace('-- ', '') + 'remoteSetOption "mailFile", "%s"\n' % mailfile.replace('\\', '/')))

    def letters():
        if not os.path.exists(mailfile):
            return []
        with open(mailfile, 'rb') as f:
            return [email.message_from_bytes(part.split(b'\n', 1)[1]) for part in f.read().split(b'From beyond-remote ')[1:]]

    def code_of(letter):
        found = re.search(r'The code is: ([A-Z2-9]{5}-[A-Z2-9]{5})', letter.get_payload(decode=True).decode('utf-8'))
        return found.group(1) if found else ''

    lines = []
    httpd = remote_kit.server(out, engine, 0, log=lines.append)
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    port = httpd.server_address[1]
    try:
        if time.time() % 3600 > 3540:
            time.sleep(3600 - time.time() % 3600 + 1)

        def call(who, name, *params):
            who = who or {}
            return send(port, call=name, params=list(params), cookie=who.get('cookie'), token=who.get('csrf'))

        def value(a):
            return (a.json or {}).get('result') if a.status == 200 else 'status %s: %s' % (a.status, a)

        def enter(name, password, how='signIn'):
            a = call(None, how, name, password)
            cookie = session_cookie(a)[0]
            return {'cookie': cookie, 'csrf': (a.json or {}).get('csrf')} if a.status == 200 and cookie else None

        root = enter('root', 'first-admin-pw', 'signUp')
        grace = enter('grace', 'hopper-1906', 'signUp')
        results.add('notes mail: two people make accounts', bool(root and grace), '\n'.join(lines[-5:]))
        if not (root and grace):
            return
        me = value(call(grace, 'whoAmI'))
        results.add('notes mail: the server says it sends mail, and that she has no address',
                    isinstance(me, dict) and me.get('mail') is True and me.get('email') == '' and me.get('emailConfirmed') is False, str(me))
        refused(results, 'notes mail: an address is kept with the password alone',
                call(grace, 'setEmail', 'grace@example.org', 'wrong-password'), 422, 'sign_in_failed')
        refused(results, 'notes mail: and only when it is an address',
                call(grace, 'setEmail', 'grace@example.org\r\nBcc: eve@example.org', 'hopper-1906'), 422, 'bad_address')
        results.add('notes mail: nothing was mailed for either', letters() == [], str(len(letters())))
        me = value(call(grace, 'setEmail', 'grace@example.org', 'hopper-1906'))
        got = letters()
        results.add('notes mail: an address is kept, not yet confirmed, and a code is mailed to it',
                    isinstance(me, dict) and me.get('email') == 'grace@example.org' and me.get('emailConfirmed') is False
                    and len(got) == 1 and got[0]['To'] == 'grace@example.org' and got[0]['From'] == '"Notes" <no-reply@example.org>'
                    and code_of(got[0]) != '', '%s %s' % (me, [m.items() for m in got]))
        confirm = code_of(got[0]) if got else ''
        results.add('notes mail: a forgotten password is not mailed to an address nobody confirmed',
                    value(call(None, 'forgot', 'grace')) is True and len(letters()) == 1, str(len(letters())))
        refused(results, 'notes mail: a wrong code confirms nothing', call(grace, 'confirmEmail', 'AAAAA-AAAAA'), 422, 'bad_code')
        refused(results, 'notes mail: nor does her code for someone else', call(root, 'confirmEmail', confirm), 422, 'bad_code')
        me = value(call(grace, 'confirmEmail', confirm.lower()))
        results.add('notes mail: the code of the letter confirms the address',
                    isinstance(me, dict) and me.get('emailConfirmed') is True, str(me))
        results.add('notes mail: asking for a stranger answers as asking for her does',
                    value(call(None, 'forgot', 'nobody')) is True and len(letters()) == 1, str(len(letters())))
        asked = call(None, 'forgot', 'Grace')
        got = letters()
        results.add('notes mail: she asks, and a code goes to her address', value(asked) is True and len(got) == 2
                    and got[1]['To'] == 'grace@example.org' and got[1]['Subject'] == 'Your Notes code', str(len(got)))
        reset = code_of(got[1]) if len(got) == 2 else ''
        refused(results, 'notes mail: a wrong code sets no password',
                call(None, 'resetPassword', 'grace', 'ZZZZZ-ZZZZZ', 'hopper-1992'), 422, 'bad_code')
        refused(results, 'notes mail: nor does her code for another user',
                call(None, 'resetPassword', 'root', reset, 'hopper-1992'), 422, 'bad_code')
        refused(results, 'notes mail: a new password must be one', call(None, 'resetPassword', 'grace', reset, 'short'), 422, 'weak_password')
        results.add('notes mail: the code of the letter sets the new password',
                    value(call(None, 'resetPassword', 'grace', reset, 'hopper-1992')) is True, '\n'.join(lines[-3:]))
        refused(results, 'notes mail: and every session of the old one ends', call(grace, 'notes'), 401, 'sign_in')
        refused(results, 'notes mail: the old password is no longer one', call(None, 'signIn', 'grace', 'hopper-1906'), 422, 'sign_in_failed')
        results.add('notes mail: the new one signs her in', enter('grace', 'hopper-1992') is not None, '')
        refused(results, 'notes mail: a code works once',
                call(None, 'resetPassword', 'grace', reset, 'hopper-2000'), 422, 'bad_code')
        results.add('notes mail: the admin\'s password was never touched', enter('root', 'first-admin-pw') is not None, '')
        codes = [call(None, 'forgot', 'grace').code for _ in range(4)]
        results.add('notes mail: the codes one address asks for are counted', codes == [None, None, 'too_many_codes', 'too_many_codes'], str(codes))
        kept = b''
        for folder, _, names in os.walk(os.path.join(out, 'private', 'state')):
            for name in names:
                with open(os.path.join(folder, name), 'rb') as f:
                    data = f.read()
                if confirm.encode() in data or reset.encode() in data or confirm.replace('-', '').encode() in data \
                        or reset.replace('-', '').encode() in data:
                    kept += name.encode() + b' '
        results.add('notes mail: no file of the server holds a code', confirm != '' and reset != '' and not kept, kept.decode())
        results.add('notes mail: the server said nothing went wrong', not went_wrong(lines), '\n'.join(went_wrong(lines)[-5:]))
    finally:
        httpd.shutdown()
        httpd.server_close()


def check_stock(engine, work, results, repo):
    """The fourth sample (tools/remote/sample/stock): a list kept in a
    SQLite database through the engine's own database library, deployed
    with the kit's tool and used from outside as its page uses it. The
    database's file is then read here, with Python's own SQLite."""
    import sqlite3
    top = os.path.join(work, 'stock')
    out = os.path.join(top, 'deployment')
    errors, warnings = remote_kit.deploy(os.path.join(repo, 'tools', 'remote', 'sample', 'stock'), out, repo)
    results.add('stock: the sample deploys with nothing wrong', not errors and not warnings, '%s %s' % (errors, warnings))
    if errors:
        return
    lines = []
    httpd = remote_kit.server(out, engine, 0, log=lines.append)
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    port = httpd.server_address[1]
    try:
        def call(name, *params):
            return send(port, call=name, params=list(params))

        def value(a):
            return (a.json or {}).get('result') if a.status == 200 else 'status %s: %s' % (a.status, a)

        def names(got):
            return [i.get('name') for i in got.get('items') or []] if isinstance(got, dict) else got

        try:
            errors, warnings, _ = remote_kit.probe('http://127.0.0.1:%d/remote.lc' % port, kit=out)
        except remote_kit.KitError as e:
            errors, warnings = [str(e)], []
        results.add('stock: looked at from outside, nothing private is served', not errors and not warnings,
                    '; '.join(errors + warnings))
        got = value(call('items'))
        results.add('stock: an empty list at first, made by the first call',
                    got == {'items': '', 'total': 0, 'pieces': 0, 'worth': 0, 'page': 1, 'pages': 1, 'most': 200}, str(got))
        data = os.path.join(out, 'private', 'state', 'data')
        base = os.path.join(data, 'stock.sqlite')
        results.add('stock: the database is in the state folder, outside the site', os.path.isfile(base)
                    and not any(n.endswith('.sqlite') for _, n in remote_kit._files(os.path.join(out, 'site'))), '')
        if os.name != 'nt':
            results.add('stock: in a folder for the server\'s user alone', stat.S_IMODE(os.stat(data).st_mode) == 0o700,
                        oct(stat.S_IMODE(os.stat(data).st_mode)))

        hinge = value(call('addItem', '  Brass hinge ', 40, 275))
        results.add('stock: an item is added, its name trimmed',
                    hinge == {'id': 1, 'name': 'Brass hinge', 'quantity': 40, 'cents': 275}, str(hinge))
        wide = 'Zoë’s 日本 \U0001F600 panel'
        got = value(call('addItem', wide, 6, 3800))
        results.add('stock: a name in any writing comes back as it was sent', isinstance(got, dict) and got.get('name') == wide, str(got))
        hostile = "Robert'); DROP TABLE items;-- \" % _ \\"
        got = value(call('addItem', hostile, 1, 100))
        results.add('stock: a name that looks like SQL is kept as a name', isinstance(got, dict) and got.get('name') == hostile, str(got))
        refused(results, 'stock: a name is there once, whatever its capitals', call('addItem', 'BRASS HINGE', 1, 1), 422, 'exists')
        for what, params in (('a name that is a number', ['123', 1, 1]), ('an empty name', ['   ', 1, 1]),
                             ('a name of two lines', ['a\nb', 1, 1])):
            refused(results, 'stock: %s is refused by the script' % what, call('addItem', *params), 422, 'bad_name')
        for what, name, params in (('a quantity below nothing', 'addItem', ['x', -1, 1]), ('a price that is no whole number', 'addItem', ['x', 1, 1.5]),
                                   ('a quantity of text', 'addItem', ['x', '1; DROP TABLE items', 1]),
                                   ('an id of text', 'takeItem', ['1 OR 1=1', 1]), ('a page of text', 'items', ['', '1; DROP TABLE items']),
                                   ('a search too long', 'items', ['x' * 61]), ('nothing to take', 'takeItem', [1, 0])):
            refused(results, 'stock: %s is refused before the script runs' % what, call(name, *params), 422, 'bad_params')

        got = value(call('items'))
        results.add('stock: the list is by name, with what it is worth', names(got) == ['Brass hinge', hostile, wide]
                    and (got.get('total'), got.get('pieces'), got.get('worth')) == (3, 47, 40 * 275 + 6 * 3800 + 100), str(got))
        results.add('stock: a search finds part of a name, whatever its capitals', names(value(call('items', 'HINGE'))) == ['Brass hinge']
                    and names(value(call('items', '日本'))) == [wide], str(value(call('items', 'HINGE'))))
        results.add('stock: a search for % or _ is for those characters', names(value(call('items', '%'))) == [hostile]
                    and names(value(call('items', '_'))) == [hostile] and names(value(call('items', "'"))) == [hostile]
                    and names(value(call('items', 'hin_e'))) == [], str(value(call('items', '%'))))
        results.add('stock: a search that finds nothing', value(call('items', 'no such thing')).get('total') == 0, '')

        got = value(call('takeItem', 1, 3))
        results.add('stock: some are taken', isinstance(got, dict) and got.get('quantity') == 37, str(got))
        a = call('takeItem', 1, 38)
        results.add('stock: more than there are is refused, in words', a.status == 422 and (a.json or {}).get('error', {}).get('code') == 'not_enough'
                    and (a.json or {}).get('error', {}).get('message') == 'There are only 37 of Brass hinge.', str(a))
        refused(results, 'stock: nothing is taken of what is not there', call('takeItem', 999, 1), 422, 'no_item')
        got = value(call('putBack', 1, 3))
        results.add('stock: some are put back', isinstance(got, dict) and got.get('quantity') == 40, str(got))
        refused(results, 'stock: but not more than are kept of one item', call('putBack', 1, 999990), 422, 'too_many')

        # twenty requests at once for the last ten
        taken = []
        lost = []

        def take():
            # a request that never reached the server is not an answer,
            # and is said: it is a failure of this row, with its reason
            try:
                taken.append(call('takeItem', 1, 4))
            except Exception as e:
                lost.append(repr(e)[:120])
        threads = [threading.Thread(target=take) for _ in range(20)]
        for t in threads:
            t.start()
        for t in threads:
            t.join()
        worked = [a for a in taken if a.status == 200]
        short = [a for a in taken if a.status == 422 and (a.json or {}).get('error', {}).get('code') == 'not_enough']
        left = [i for i in value(call('items', 'hinge')).get('items') or [{}]][0].get('quantity')
        results.add('stock: of twenty requests at once for forty by fours, ten have them and none goes below nothing',
                    len(worked) == 10 and len(short) == 10 and left == 0, '%d worked, %d refused, %s left: %s' % (
                        len(worked), len(short), left, ([str(a)[:80] for a in taken if a not in worked and a not in short] + lost)[:2]))

        # the file, read with another SQLite
        db = sqlite3.connect(base)
        try:
            rows = db.execute('SELECT name, typeof(name), quantity, typeof(quantity), cents, typeof(cents) FROM items ORDER BY id').fetchall()
            results.add('stock: in the file, names are text as UTF-8 and numbers are numbers',
                        rows == [('Brass hinge', 'text', 0, 'integer', 275, 'integer'), (wide, 'text', 6, 'integer', 3800, 'integer'),
                                 (hostile, 'text', 1, 'integer', 100, 'integer')], str(rows))
            tables = [r[0] for r in db.execute("SELECT name FROM sqlite_master WHERE type = 'table' AND name NOT LIKE 'sqlite_%'")]
            results.add('stock: and there is the one table still', tables == ['items'], str(tables))
            db.executemany('INSERT INTO items (name, quantity, cents, changed) VALUES (?, 1, 1, 0)',
                           [('filler %03d' % n,) for n in range(1, 197)])
            db.commit()
        finally:
            db.close()
        got = value(call('items', 'filler', 3))
        results.add('stock: the list comes a page at a time', isinstance(got, dict) and (got.get('total'), got.get('page'), got.get('pages')) == (196, 3, 20)
                    and names(got) == ['filler %03d' % n for n in range(21, 31)], str(got)[:300])
        got = value(call('items', 'filler', 99))
        results.add('stock: a page past the last is the last', isinstance(got, dict) and got.get('page') == 20 and len(names(got)) == 6, str(got)[:200])
        results.add('stock: the list takes two hundred items', isinstance(value(call('addItem', 'the two hundredth', 1, 1)), dict), '')
        refused(results, 'stock: and no more', call('addItem', 'one too many', 1, 1), 422, 'full')
        results.add('stock: an item is removed, and removing it again is no error', value(call('removeItem', 1)) is True
                    and value(call('removeItem', 1)) is True and value(call('items', 'hinge')).get('total') == 0, '')
        results.add('stock: which makes room', isinstance(value(call('addItem', 'one more after all', 1, 1)), dict), '')

        text = ' '.join(str(a) for a in taken) + str(call('addItem', 'x', 'y', 'z'))
        results.add('stock: no answer says anything of the database', not re.search(r'(?i)sqlite|select |insert |syntax error|revdb', text), text[:200])
        bad = [line for line in lines if ' 500 ' in line]
        results.add('stock: no call ended in an error of the server\'s own', not bad, str(bad[:3]))
    finally:
        httpd.shutdown()
        httpd.server_close()


SHOP_PEEK = os.path.join(HERE, 'remote-check', 'shop-peek.livecodescript')
SHOP_PEEK_PAGE = """<?lc
set the errorMode to "stderr"
start using stack "../private/jsoncodec.livecodescript"
start using stack "../private/beyond-remote-server.livecodescript"
remoteApp "../private/shop-peek.livecodescript"
remoteSetOption "rateLimit", "0"
remoteExpose "orders,sales,holdOrders,ordersHeld"
remoteParams "holdOrders", "number"
remoteServe
?>
"""


def check_shop(engine, work, results, repo, extensions):
    """The fifth sample (tools/remote/sample/shop): orders paid at a
    payment provider. Deployed with the kit's tool and the curl
    extension, and used from outside as its page uses it, against the
    kit's stand-in for the provider (remote_kit.provider), which makes
    the checkouts and sends the signed events as Stripe's documentation
    describes them. Not against Stripe."""
    if remote_kit.extension_kind(os.path.join(extensions, CURL)) is None:
        results.add('shop: the extension %s is in %s' % (CURL, extensions), False, 'not there')
        return
    top = os.path.join(work, 'shop')
    out = os.path.join(top, 'deployment')
    errors, warnings = remote_kit.deploy(os.path.join(repo, 'tools', 'remote', 'sample', 'shop'), out, repo,
                                         extensions=[os.path.join(extensions, CURL)])
    results.add('shop: the sample deploys with nothing wrong, and is told of the one secret its webhook waits for',
                not errors and len(warnings) == 1 and 'signs with the secret payments-hook' in warnings[0], '%s %s' % (errors, warnings))
    if errors:
        return
    private = os.path.join(out, 'private')
    # The page as shipped lets an address start twenty orders in ten
    # minutes, and this check starts more than that from one address:
    # until its last rows, which are of the limit as shipped, the page
    # it asks has that one number raised and nothing else changed.
    page = os.path.join(out, 'site', 'remote.lc')
    with open(page, encoding='utf-8') as f:
        shipped = f.read()
    limit = 'remoteLimit "startOrder", 20, 600\n'
    results.add('shop: the page as shipped limits how many orders one address starts', shipped.count(limit) == 1, shipped)
    with open(page, 'w', encoding='utf-8', newline='\n') as f:
        f.write(shipped.replace(limit, 'remoteLimit "startOrder", 2000, 600\n'))
    shutil.copyfile(SHOP_PEEK, os.path.join(private, 'shop-peek.livecodescript'))
    with open(os.path.join(out, 'site', 'peek.lc'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(SHOP_PEEK_PAGE)
    settings = os.path.join(private, 'shop-settings.txt')
    lines = []
    httpd = remote_kit.server(out, engine, 0, log=lines.append)
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    port = httpd.server_address[1]
    site = 'http://127.0.0.1:%d' % port
    servers = [httpd]
    # (made here, not written out: neither is a key of any service)
    api_key = 'sk_' + 'test_' + 'OnlyTheCheckPaysWithThis01'
    hook_key = 'wh' + 'sec_' + 'OnlyTheCheckSignsShopEvents1'
    try:
        def call(name, *params, **kw):
            request = {'v': 1, 'call': name, 'params': list(params)}
            if kw.get('once'):
                request['once'] = kw['once']
            return send(port, path=kw.get('page', '/remote.lc'), body=json.dumps(request).encode('utf-8'))

        def value(a):
            return (a.json or {}).get('result') if a.status == 200 else 'status %s: %s' % (a.status, a)

        def peek(what):
            got = value(call(what, page='/peek.lc'))
            return got if isinstance(got, dict) else {}

        def log_text():
            return ''.join(lines)

        def logged(text, since=0):
            return text in log_text()[since:]

        def status_of(order):
            got = value(call('orderStatus', order))
            return got.get('status') if isinstance(got, dict) else got

        def browser(method, url, body=None):
            """As the customer's browser at the provider's page: (status, where it is sent, the page)."""
            parts = urllib.parse.urlsplit(url)
            conn = http.client.HTTPConnection(parts.hostname, parts.port, timeout=TIMEOUT)
            try:
                conn.request(method, parts.path, body, {'Content-Type': 'application/x-www-form-urlencoded'} if body else {})
                r = conn.getresponse()
                return r.status, r.getheader('Location'), r.read()
            finally:
                conn.close()

        def event_of(kind, session, an_id=None):
            return json.dumps({'id': an_id or 'evt_check_' + binascii.hexlify(os.urandom(8)).decode('ascii'), 'object': 'event',
                               'type': kind, 'created': int(time.time()), 'data': {'object': session}}).encode('utf-8')

        def deliver(body, key=hook_key):
            headers = {'Content-Type': 'application/json'}
            headers.update(remote_kit.hook_headers('stripe', key, body))
            return send(port, path='/payment-hook.lc', body=body, headers=headers, plain=True)

        basket = [{'item': 'mug', 'quantity': 2}, {'item': 'poster', 'quantity': 1}]
        total = 2 * 900 + 1500

        # ---- before it is set up
        got = value(call('catalogue'))
        results.add('shop: the catalogue is the server\'s: three things, each with its price, in euros until the settings say otherwise',
                    isinstance(got, dict) and got.get('currency') == 'eur' and got.get('most') == 20
                    and [(i.get('id'), i.get('name'), i.get('cents')) for i in got.get('items') or []]
                    == [('mug', 'Mug', 900), ('notebook', 'Notebook', 650), ('poster', 'Poster', 1500)], str(got))
        mark = len(log_text())
        a = call('startOrder', basket, once='shop-check-key-0000')
        results.add('shop: with no settings and no key, an order is refused in words, with what is missing in the log and nothing kept',
                    a.status == 422 and a.code == 'not_set_up' and logged('note: shop: startOrder: not set up', mark)
                    and not peek('orders'), '%s %s' % (a, log_text()[mark:][-300:]))

        # ---- set up: the secrets, the settings, the stand-in for the provider
        remote_kit.set_secret(out, 'payments-key', api_key)
        remote_kit.set_secret(out, 'payments-hook', hook_key)
        provider = remote_kit.provider(out, site + '/payment-hook.lc', 0)
        threading.Thread(target=provider.serve_forever, daemon=True).start()
        servers.append(provider)
        bank = provider.state
        bank.waits = (0.2, 0.4)
        with open(settings, 'w', encoding='utf-8', newline='\n') as f:
            f.write('# the check\'s\nsite: %s/\nprovider: %s\n' % (site, bank.address))
        errors, warnings = remote_kit.check(out)
        results.add("shop: the kit's check finds nothing wrong with the deployment once the secrets are there",
                    not errors and not warnings, '%s %s' % (errors, warnings))
        try:
            errors, warnings, _ = remote_kit.probe(site + '/remote.lc', kit=out)
        except remote_kit.KitError as e:
            errors, warnings = [str(e)], []
        results.add('shop: looked at from outside, nothing private is served', not errors and not warnings, '; '.join(errors + warnings))
        for name in ('shop-settings.txt', 'private/shop-settings.txt', '../private/shop-settings.txt'):
            a = send(port, method='GET', path='/' + name)
            if a.status == 200 or b'provider:' in a.body:
                results.add('shop: the settings are not handed out', False, '%s: %s' % (name, a))
                break
        else:
            results.add('shop: the settings are not handed out', True, '')

        # ---- what an order must be
        for name, params, code in (
                ('a thing the shop does not have', [[{'item': 'yacht', 'quantity': 1}]], 'no_such_item'),
                ('a thing with no name', [[{'quantity': 1}]], 'no_such_item'),
                ('none of a thing', [[{'item': 'mug', 'quantity': 0}]], 'bad_quantity'),
                ('more of a thing than an order takes', [[{'item': 'mug', 'quantity': 21}]], 'bad_quantity'),
                ('half a thing', [[{'item': 'mug', 'quantity': 1.5}]], 'bad_quantity'),
                ('a quantity that is text', [[{'item': 'mug', 'quantity': '2; x'}]], 'bad_quantity'),
                ('a quantity that is a list', [[{'item': 'mug', 'quantity': [2]}]], 'bad_basket'),
                ('a thing twice', [[{'item': 'mug', 'quantity': 1}, {'item': 'MUG', 'quantity': 1}]], 'bad_basket'),
                ('a basket that is not a list of things', [['mug', 'poster']], 'bad_basket'),
                ('eleven different things', [[{'item': 'mug', 'quantity': 1}] * 11], 'bad_basket')):
            refused(results, 'shop: %s is refused by the script' % name, call('startOrder', *params), 422, code)
        # (which rule it was: eleven of one thing would be refused as a thing twice, too)
        a = call('startOrder', [{'item': 'mug', 'quantity': 1}] * 11)
        results.add('shop: and is told how many an order takes', ((a.json or {}).get('error') or {}).get('message')
                    == 'An order has from 1 to 10 different things.', str(a))
        for name, params in (('a basket of text', ['two mugs']), ('no basket', []), ('an empty basket', [[]]),
                             ('a basket and something more', [basket, 'x'])):
            refused(results, 'shop: %s is refused before the script runs' % name, call('startOrder', *params), 422, 'bad_params')
        results.add('shop: and none of those made an order or a checkout', not peek('orders') and not bank.sessions,
                    '%s %s' % (peek('orders'), bank.sessions))

        # ---- an order, and the checkout the provider is asked for
        priced = [dict(line, cents=1, name='Free', total=1) for line in basket]
        a = call('startOrder', priced, once='shop-check-key-0001')
        first = value(a)
        order = first.get('order') if isinstance(first, dict) else ''
        results.add('shop: an order is started: the answer is the order\'s id and the provider\'s page to pay on',
                    isinstance(first, dict) and re.match(r'^[0-9a-f]{32}$', order or '') is not None
                    and str(first.get('pay', '')).startswith(bank.address + '/pay/cs_test_') and sorted(first) == ['order', 'pay'], str(a))
        session = dict(list(bank.sessions.values())[0]) if len(bank.sessions) == 1 else {}
        results.add('shop: the provider was asked for the server\'s sum, whatever prices the client sent',
                    session.get('amount_total') == total and session.get('currency') == 'eur'
                    and [(line['name'], line['quantity'], line['amount']) for line in bank.lines.get(session.get('id'), [])]
                    == [('Mug', 2, 900), ('Poster', 1, 1500)], str(session))
        results.add('shop: with the order\'s id, the pages to come back to, and a time for the checkout to end',
                    session.get('client_reference_id') == order and session.get('metadata') == {'order': order}
                    and session.get('success_url') == '%s/?order=%s' % (site, order)
                    and session.get('cancel_url') == '%s/?order=%s&back=1' % (site, order)
                    and 3500 < session.get('expires_at', 0) - time.time() <= 3600, str(session))
        results.add('shop: and under a key of its own, so that the provider too makes one checkout of a request sent twice',
                    len(bank.by_key) == 1 and re.match(r'^[0-9a-f]{64}$', list(bank.by_key)[0]) is not None, str(list(bank.by_key)))
        again = call('startOrder', priced, once='shop-check-key-0001')
        results.add('shop: the same press of the button again is the same order: one order kept, one checkout made',
                    value(again) == first and len(peek('orders')) == 1 and len(bank.sessions) == 1,
                    '%s %s %s' % (again, len(peek('orders')), len(bank.sessions)))
        a = call('startOrder', [{'item': 'notebook', 'quantity': 1}], once='shop-check-key-0001')
        refused(results, 'shop: another basket under that key is refused', a, 422, 'once_mismatch')
        got = value(call('orderStatus', order))
        results.add('shop: the order waits for its payment; its page is told the lines, the sum and nothing else',
                    isinstance(got, dict) and got.get('status') == 'waiting' and got.get('total') == total and got.get('currency') == 'eur'
                    and sorted(got) == ['currency', 'lines', 'order', 'status', 'total']
                    and [(line.get('item'), line.get('quantity'), line.get('cents')) for line in got.get('lines') or []]
                    == [('mug', 2, 900), ('poster', 1, 1500)]
                    and session.get('id', 'cs_') not in json.dumps(got) and api_key not in json.dumps(got), str(got))
        refused(results, 'shop: an order nobody has is not found', call('orderStatus', '0' * 32), 422, 'no_such_order')
        refused(results, 'shop: nor one asked for by a text too long to be an id', call('orderStatus', 'x' * 65), 422, 'bad_params')

        # ---- what does not make an order paid
        a = send(port, method='GET', path='/payment-hook.lc')
        results.add('shop: the webhook\'s page takes POST alone and is not handed out as text',
                    a.status == 405 and b'remoteServeHook' not in a.body, str(a))
        paid = dict(session, status='complete', payment_status='paid', payment_intent='pi_check_1')
        body = event_of('checkout.session.completed', paid)
        a = send(port, path='/payment-hook.lc', body=body, headers={'Content-Type': 'application/json'}, plain=True)
        results.add('shop: "paid" from someone who does not sign is refused', a.status == 401 and a.code == 'bad_signature', str(a))
        a = deliver(body, key='wh' + 'sec_' + 'SomebodyElsesSecret000000001')
        results.add('shop: and signed with another secret', a.status == 401 and a.code == 'bad_signature', str(a))
        mark = len(log_text())
        a = deliver(event_of('checkout.session.completed', dict(paid, amount_total=total - 1)))
        results.add('shop: signed right, but paid for another sum than the order\'s: taken, noted, and the order is not paid',
                    a.status == 200 and status_of(order) == 'waiting' and logged('not marked paid', mark)
                    and logged('is for %d eur and the provider says paid for %d eur' % (total, total - 1), mark),
                    '%s %s' % (a, log_text()[mark:][-300:]))
        a = deliver(event_of('checkout.session.completed', dict(paid, currency='usd')))
        results.add('shop: or in another currency', a.status == 200 and status_of(order) == 'waiting', str(a))
        mark = len(log_text())
        a = deliver(event_of('checkout.session.completed', dict(paid, id='cs_test_' + 'ab' * 24)))
        results.add('shop: or for another checkout than the one the order was made with',
                    a.status == 200 and status_of(order) == 'waiting' and logged('was made with another checkout', mark), str(a))
        a = deliver(event_of('invoice.paid', paid))
        b = deliver(event_of('checkout.session.completed.v2', dict(paid, status='expired')))
        results.add('shop: an event of a kind the shop does not act on changes nothing, whatever checkout it carries',
                    a.status == 200 and b.status == 200 and status_of(order) == 'waiting' and not peek('sales'), '%s %s' % (a, b))
        mark = len(log_text())
        a = deliver(event_of('checkout.session.completed', dict(paid, client_reference_id='f' * 32)))
        results.add('shop: a payment for an order nobody has is taken and noted, so that the provider stops sending it',
                    a.status == 200 and logged('note: shop: a checkout for an order this shop does not have: ' + 'f' * 32, mark), str(a))
        a = deliver(event_of('checkout.session.completed', dict(paid, client_reference_id=None)))
        b = deliver(event_of('customer.created', {'id': 'cus_check_1'}))
        c = deliver(b'{"id":"evt_check_odd","type":["a","list"],"data":7}')
        results.add('shop: so are a checkout with no order, an event the shop has no use for, and one of no shape at all',
                    a.status == 200 and b.status == 200 and c.status == 200 and status_of(order) == 'waiting' and not peek('sales'),
                    '%s %s %s' % (a, b, c))
        back = browser('GET', first['pay'])
        results.add('shop: the provider\'s page shows what the order is for',
                    back[0] == 200 and b'2 &times; Mug' in back[2] and b'33.00 EUR' in back[2], str(back)[:300])
        back = browser('POST', first['pay'], b'what=back')
        results.add('shop: a customer who goes back without paying is sent to the shop, and the order still waits',
                    back[0] == 303 and back[1] == '%s/?order=%s&back=1' % (site, order) and status_of(order) == 'waiting', str(back[:2]))

        # ---- paid
        sent_before = len(bank.sent)
        back = browser('POST', first['pay'], b'what=pay')
        results.add('shop: the customer pays at the provider, which tells the server and sends the customer back to the shop',
                    back[0] == 303 and back[1] == '%s/?order=%s' % (site, order) and len(bank.sent) == sent_before + 1
                    and bank.deliveries[-1][1:] == ('checkout.session.completed', 200), '%s %s' % (back[:2], bank.deliveries))
        kept = peek('orders').get(order, {})
        sale = peek('sales').get(order, {})
        results.add('shop: the order is paid: by the signed event, with the provider\'s payment kept',
                    status_of(order) == 'paid' and kept.get('fulfilled') in (True, 'true') and str(kept.get('payment', '')).startswith('pi_test_')
                    and abs(int(kept.get('paid') or 0) - time.time()) < 60, str(kept))
        results.add('shop: and handed over once: one sale, for the order\'s sum',
                    len(peek('sales')) == 1 and sale.get('total') == total and sale.get('currency') == 'eur', str(peek('sales')))
        the_event = bank.sent[-1][2]
        a = deliver(the_event)
        results.add('shop: the same event sent again is taken and changes nothing',
                    a.status == 200 and peek('orders').get(order) == kept and peek('sales').get(order) == sale, str(a))
        together = []

        def another_event():
            try:
                together.append(deliver(event_of('checkout.session.completed', json.loads(the_event.decode('utf-8'))['data']['object'])))
            except (http.client.HTTPException, OSError) as e:
                together.append(e)

        threads = [threading.Thread(target=another_event) for _ in range(6)]
        for th in threads:
            th.start()
        for th in threads:
            th.join()
        results.add('shop: six more events for the paid checkout at the same moment are all taken, and nothing changes',
                    len(together) == 6 and all(isinstance(x, Answer) and x.status == 200 for x in together)
                    and peek('orders').get(order) == kept and peek('sales') == {order: sale}, str([str(x)[:60] for x in together]))
        a = deliver(event_of('checkout.session.expired', dict(session, status='expired')))
        b = deliver(event_of('checkout.session.async_payment_failed', dict(paid, payment_status='unpaid')))
        results.add('shop: a paid order stays paid, whatever comes after', a.status == 200 and b.status == 200 and status_of(order) == 'paid'
                    and peek('orders').get(order) == kept, '%s %s' % (a, b))
        back = browser('POST', first['pay'], b'what=pay')
        results.add('shop: and the provider does not take a second payment for the checkout',
                    back[0] == 200 and b'This checkout is complete.' in back[2] and len(bank.sent) == sent_before + 1, str(back)[:200])

        # ---- other ways an order ends
        def new_order(key, items=None):
            got = value(call('startOrder', items or [{'item': 'notebook', 'quantity': 3}], once=key))
            return (got.get('order'), got.get('pay')) if isinstance(got, dict) else ('', '')

        gone, gone_pay = new_order('shop-check-key-0002')
        back = browser('POST', gone_pay, b'what=expire') if gone_pay else (0, None, b'')
        results.add('shop: a checkout that the provider closes unpaid ends its order', back[0] == 303 and status_of(gone) == 'expired'
                    and bank.deliveries[-1][1:] == ('checkout.session.expired', 200), '%s %s' % (back[:2], status_of(gone)))
        slow, slow_pay = new_order('shop-check-key-0003')
        back = browser('POST', slow_pay, b'what=later') if slow_pay else (0, None, b'')
        slow_session = [x for x in bank.sessions.values() if x.get('client_reference_id') == slow]
        reads = bank.reads
        results.add('shop: a payment that arrives later leaves its order "processing", and nothing is handed over yet',
                    back[0] == 303 and status_of(slow) == 'processing' and list(peek('sales')) == [order], '%s %s' % (back[:2], status_of(slow)))
        said = [status_of(slow) for _ in range(5)]
        results.add('shop: while an order waits its page may ask and ask: the provider is asked about it once in three seconds',
                    said == ['processing'] * 5 and bank.reads == reads + 1, '%s %d' % (said, bank.reads - reads))
        back = browser('POST', '%s/bank/%s' % (bank.address, slow_session[0]['id']), b'what=arrived') if slow_session else (0, None, b'')
        results.add('shop: when the provider says the money arrived, the order is paid and handed over',
                    status_of(slow) == 'paid' and sorted(peek('sales')) == sorted([order, slow])
                    and bank.deliveries[-1][1:] == ('checkout.session.async_payment_succeeded', 200), '%s %s' % (back[0], status_of(slow)))
        lost, lost_pay = new_order('shop-check-key-0004')
        back = browser('POST', lost_pay, b'what=later') if lost_pay else (0, None, b'')
        lost_session = [x for x in bank.sessions.values() if x.get('client_reference_id') == lost]
        back = browser('POST', '%s/bank/%s' % (bank.address, lost_session[0]['id']), b'what=bounced') if lost_session else (0, None, b'')
        results.add('shop: when it says the money did not arrive, the order has failed and nothing is handed over',
                    status_of(lost) == 'failed' and sorted(peek('sales')) == sorted([order, slow]), '%s %s' % (back[0], status_of(lost)))

        # ---- one at a time: an event waits for whoever is changing the orders
        held, held_pay = new_order('shop-check-key-0010')
        held_session = [dict(x) for x in bank.sessions.values() if x.get('client_reference_id') == held]
        holder = threading.Thread(target=lambda: call('holdOrders', 3, page='/peek.lc'))
        holder.start()
        deadline = time.time() + 20
        while time.time() < deadline and value(call('ordersHeld', page='/peek.lc')) is not True:
            time.sleep(0.05)
        taken = []

        def held_event():
            since = time.time()
            try:
                taken.append(deliver(event_of('checkout.session.completed', dict(held_session[0], status='complete', payment_status='paid',
                                                                             payment_intent='pi_check_held'))))
            except (http.client.HTTPException, OSError, IndexError) as e:
                taken.append(e)
            taken.append(time.time() - since)

        sender = threading.Thread(target=held_event)
        sender.start()
        time.sleep(1.0)
        # (the order is read without the lock, as any read is)
        meanwhile = peek('orders').get(held, {}).get('status')
        sender.join()
        holder.join()
        results.add('shop: an event that comes while another request holds the orders changes nothing until that request is done',
                    meanwhile == 'waiting' and len(taken) == 2 and isinstance(taken[0], Answer) and taken[0].status == 200
                    and taken[1] >= 1.0, '%s meanwhile, then %s' % (meanwhile, [str(x)[:80] for x in taken]))
        results.add('shop: and then is taken: the order is paid and handed over',
                    peek('orders').get(held, {}).get('status') == 'paid' and held in peek('sales'), str(peek('orders').get(held)))

        # ---- the customer is back before the webhook
        bank.hook_url = ''
        early, early_pay = new_order('shop-check-key-0005', [{'item': 'poster', 'quantity': 2}])
        back = browser('POST', early_pay, b'what=pay') if early_pay else (0, None, b'')
        results.add('shop: an order whose event has not come is asked about at the provider when its page asks, and is paid and handed over',
                    back[0] == 303 and peek('orders').get(early, {}).get('status') == 'waiting' and status_of(early) == 'paid'
                    and peek('sales').get(early, {}).get('total') == 3000, '%s %s' % (back[:2], status_of(early)))
        late = [x for x in bank.sent if json.loads(x[2].decode('utf-8'))['data']['object'].get('client_reference_id') == early]
        before = peek('orders').get(early)
        a = deliver(late[0][2]) if late else None
        results.add('shop: and the event, when it comes after all, changes nothing',
                    a is not None and a.status == 200 and peek('orders').get(early) == before and len(peek('sales')) == 4, str(a))
        bank.hook_url = site + '/payment-hook.lc'

        # ---- a webhook the server does not take at first is sent again
        mark = len(bank.deliveries)
        remote_kit.set_secret(out, 'payments-hook', hook_key + 'x')
        again_order, again_pay = new_order('shop-check-key-0006')
        back = browser('POST', again_pay, b'what=pay') if again_pay else (0, None, b'')
        remote_kit.set_secret(out, 'payments-hook', hook_key)
        deadline = time.time() + 15
        while time.time() < deadline and not any(d[2] == 200 for d in bank.deliveries[mark:]):
            time.sleep(0.1)
        tries = [d[2] for d in bank.deliveries[mark:]]
        # (asked through the store, not through orderStatus, which would ask the provider)
        results.add('shop: an event the server refused is sent again by the provider, and then makes the order paid',
                    tries[:1] == [401] and tries[-1:] == [200] and peek('orders').get(again_order, {}).get('status') == 'paid', str(tries))

        # ---- when the provider cannot be asked
        orders_before = len(peek('orders'))
        mark = len(log_text())
        remote_kit.set_secret(out, 'payments-key', api_key + 'wrong')
        a = call('startOrder', basket, once='shop-check-key-0007')
        results.add('shop: a provider that refuses the key: the customer is told nothing was charged, the log has the provider\'s words and not the key',
                    a.status == 422 and a.code == 'payments_down' and logged('the provider made no checkout for order', mark)
                    and logged('status 401: Invalid API Key provided.', mark) and api_key not in log_text()
                    and api_key.encode('ascii') not in a.body, '%s %s' % (a, log_text()[mark:][-300:]))
        kept_failed = [o for o in peek('orders').values() if o.get('status') == 'failed' and not o.get('session')]
        results.add('shop: the order is kept as failed, with no checkout', len(peek('orders')) == orders_before + 1 and len(kept_failed) == 1,
                    str(kept_failed))
        remote_kit.set_secret(out, 'payments-key', api_key)
        closed = socket.socket()
        closed.bind(('127.0.0.1', 0))
        nobody = closed.getsockname()[1]
        closed.close()
        with open(settings, 'w', encoding='utf-8', newline='\n') as f:
            f.write('site: %s\nprovider: http://127.0.0.1:%d\n' % (site, nobody))
        mark = len(log_text())
        a = call('startOrder', basket, once='shop-check-key-0008')
        results.add('shop: a provider that is not there: the same words for the customer, and the reason in the log',
                    a.status == 422 and a.code == 'payments_down' and logged('status 0 (no_connection)', mark), '%s %s' % (a, log_text()[mark:][-300:]))
        results.add('shop: an order that waits is still answered when the provider cannot be asked',
                    isinstance(value(call('orderStatus', gone)), dict) and status_of(order) == 'paid', str(value(call('orderStatus', gone))))
        with open(settings, 'w', encoding='utf-8', newline='\n') as f:
            f.write('site: %s\nprovider: %s\ncurrency: SEK\n' % (site, bank.address))
        got = value(call('catalogue'))
        krona, krona_pay = new_order('shop-check-key-0009')
        results.add('shop: the currency is the settings\'', isinstance(got, dict) and got.get('currency') == 'sek'
                    and [x.get('currency') for x in bank.sessions.values() if x.get('client_reference_id') == krona] == ['sek'], str(got))
        for name, text, why in (
                ('a line that is no setting', 'site: %s\nprovider: %s\ncolour: red\n' % (site, bank.address),
                 'a line that is none of site, provider, currency'),
                ('a site that is no address', 'site: not an address\n', 'the site is an address'),
                ('a currency that is not three letters', 'site: %s\ncurrency: euros\n' % site, 'the currency is three letters')):
            with open(settings, 'w', encoding='utf-8', newline='\n') as f:
                f.write(text)
            mark = len(log_text())
            a = call('catalogue')
            results.add('shop: settings with %s end the call that reads them: an answer for the caller, the reason in the log' % name,
                        a.status == 500 and a.code == 'internal' and logged('shop-settings.txt', mark) and logged(why, mark)
                        and b'shop-settings' not in a.body, str(a))
        with open(settings, 'w', encoding='utf-8', newline='\n') as f:
            f.write('site: %s\nprovider: %s\n' % (site, bank.address))
        got = value(call('catalogue'))
        results.add('shop: and with the settings put right, the shop answers again', isinstance(got, dict) and got.get('currency') == 'eur', str(got))

        # ---- the sample's page
        a = send(port, method='GET', path='/')
        results.add('shop: the page for customers is served, with the web client beside it',
                    a.status == 200 and b'The sample shop' in a.body and b"remote.callOnce(key, 'startOrder', basket())" in a.body
                    and send(port, method='GET', path='/beyond-remote.js').body.count(b'callOnce') > 2, str(a.status))
        results.add('shop: nothing the server logged holds either secret', api_key not in log_text() and hook_key not in log_text(), '')

        # ---- the limit as shipped
        with open(page, 'w', encoding='utf-8', newline='\n') as f:
            f.write(shipped)
        clear_of_window_end(600, 30)
        made = len(peek('orders'))
        answers = []
        for _ in range(21):
            answers.append(call('startOrder', basket, once='shop-check-limit-%04d' % len(answers)))
            if answers[-1].status == 429:
                break
        last = answers[-1]
        wait = ''.join(last.header('Retry-After'))
        results.add('shop: with the page as shipped, an address that starts order after order is held off, and told when to come again',
                    last.status == 429 and last.code == 'too_many' and wait.isdigit() and 1 <= int(wait) <= 600
                    and all(a.status == 200 for a in answers[:-1]) and len(peek('orders')) == made + len(answers) - 1,
                    '%s %s' % ([a.status for a in answers], last))
    finally:
        for one in servers:
            one.shutdown()
            one.server_close()


class ShopTryOut(object):
    """The shop sample deployed as it is shipped and set up against the
    kit's stand-in for a provider, each on a port of its own: for the
    sample's page in a browser."""

    def __init__(self, engine, work, name, repo, extensions):
        self.servers = []
        self.out = os.path.join(work, name)
        self.errors, _ = remote_kit.deploy(os.path.join(repo, 'tools', 'remote', 'sample', 'shop'), self.out, repo,
                                           extensions=[os.path.join(extensions, CURL)])
        if self.errors:
            return
        # (made here, not written out: neither is a key of any service)
        remote_kit.set_secret(self.out, 'payments-key', 'sk_' + 'test_' + 'OnlyTheBrowserCheckPays001')
        remote_kit.set_secret(self.out, 'payments-hook', 'wh' + 'sec_' + 'OnlyTheBrowserCheckSigns0001')
        httpd = remote_kit.server(self.out, engine, 0, log=lambda line: None)
        self.servers.append(httpd)
        threading.Thread(target=httpd.serve_forever, daemon=True).start()
        self.port = httpd.server_address[1]
        site = 'http://127.0.0.1:%d' % self.port
        provider = remote_kit.provider(self.out, site + '/payment-hook.lc', 0)
        self.servers.append(provider)
        threading.Thread(target=provider.serve_forever, daemon=True).start()
        self.bank = provider.state
        with open(os.path.join(self.out, 'private', 'shop-settings.txt'), 'w', encoding='utf-8', newline='\n') as f:
            f.write('site: %s\nprovider: %s\n' % (site, self.bank.address))

    def close(self):
        for one in self.servers:
            one.shutdown()
            one.server_close()



def check_members(engine, work, results, repo, extensions=None):
    """The showcase (tools/remote/sample/members): a members' club with
    accounts, two-step sign-in, mailed codes, each member's own notes, a
    rule the server keeps, roles, and Pro bought at the payment
    provider, deployed with the kit's tool and used from outside as its
    page uses it, first as it is before Pro can be bought and then with
    Pro paid at the kit's stand-in for the provider (as Stripe's
    documentation of December 2026 describes it), not at Stripe."""
    if not extensions or remote_kit.extension_kind(os.path.join(extensions, CURL)) is None:
        results.skip('members: no --extensions folder with the curl extension was named; the showcase asks its payment '
                     'provider with it, and was not checked')
        return
    top = os.path.join(work, 'members')
    out = os.path.join(top, 'deployment')
    errors, warnings = remote_kit.deploy(os.path.join(repo, 'tools', 'remote', 'sample', 'members'), out, repo,
                                         extensions=[os.path.join(extensions, CURL)])
    results.add('members: the showcase deploys with nothing wrong, and is told of the one secret its webhook waits for',
                not errors and len(warnings) == 1 and 'signs with the secret payments-hook' in warnings[0], '%s %s' % (errors, warnings))
    if errors:
        return
    private = os.path.join(out, 'private')
    letters = os.path.join(private, 'letters.txt')
    lines = []
    httpd = remote_kit.server(out, engine, 0, log=lines.append)
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    port = httpd.server_address[1]
    site = 'http://127.0.0.1:%d' % port
    servers = [httpd]
    api_key = 'sk_' + 'test_' + 'OnlyTheCheckPaysForPro0001'
    hook_key = 'wh' + 'sec_' + 'OnlyTheCheckSignsClubEvents'
    try:
        if time.time() % 3600 > 3540:
            time.sleep(3600 - time.time() % 3600 + 1)

        def call(who, name, *params, **kw):
            who = who or {}
            request = {'v': 1, 'call': name, 'params': list(params)}
            if kw.get('once'):
                request['once'] = kw['once']
            return send(port, body=json.dumps(request).encode('utf-8'), cookie=who.get('cookie'), token=who.get('csrf'))

        def value(a):
            return (a.json or {}).get('result') if a.status == 200 else 'status %s: %s' % (a.status, a)

        def enter(name, password, how='signIn', code=None):
            a = call(None, how, name, password, *([code] if code else []))
            cookie = session_cookie(a)[0]
            return {'cookie': cookie, 'csrf': (a.json or {}).get('csrf')} if a.status == 200 and cookie else None

        def mailed(to, after=0):
            """The codes of the letters to an address, the newest last."""
            if not os.path.isfile(letters):
                return []
            with open(letters, 'rb') as f:
                text = f.read()[after:]
            found = []
            for letter in text.split(b'From beyond-remote ')[1:]:
                head, _, body = letter.partition(b'\n\n')
                if ('To: ' + to).encode('utf-8') not in head:
                    continue
                words = base64.b64decode(b''.join(body.split())).decode('utf-8', 'replace')
                found += re.findall(r'\b[A-Z0-9]{5}-[A-Z0-9]{5}\b', words)
            return found

        def letters_size():
            return os.path.getsize(letters) if os.path.isfile(letters) else 0

        try:
            errors, warnings, _ = remote_kit.probe(site + '/remote.lc', kit=out)
        except remote_kit.KitError as e:
            errors, warnings = [str(e)], []
        results.add('members: looked at from outside, nothing private is served', not errors and not warnings,
                    '; '.join(errors + warnings))
        for name in ('letters.txt', 'private/letters.txt', '../private/letters.txt', 'members-settings.txt',
                     'members-app.livecodescript', '../private/members-app.livecodescript'):
            a = send(port, method='GET', path='/' + name)
            if a.status == 200:
                results.add('members: the letters, the settings and the script are not handed out', False, '%s: %s' % (name, a))
                break
        else:
            results.add('members: the letters, the settings and the script are not handed out', True, '')

        got = value(call(None, 'club'))
        results.add('members: anyone is told what the club is: the price of Pro is the server\'s, and Pro cannot be bought yet',
                    isinstance(got, dict) and got.get('name') == "Members' Club" and got.get('price') == 500
                    and got.get('currency') == 'eur' and got.get('payments') is False and got.get('mail') is True
                    and got.get('freeNotes') == 3 and got.get('proNotes') == 100, str(got))
        for name, params in (('whoAmI', []), ('notes', []), ('addNote', ['x']), ('twoStepBegin', []), ('mySignIns', []),
                             ('upgrade', []), ('upgradeStatus', ['0' * 32]), ('setEmail', ['a@example.org', 'b'])):
            refused(results, 'members: %s is for the signed in' % name, call(None, name, *params), 401, 'sign_in')
        refused(results, 'members: proStats is for Pro members alone', call(None, 'proStats'), 401, 'sign_in')
        refused(results, 'members: members is for admins alone', call(None, 'members'), 401, 'sign_in')

        ada = enter('ada', 'analytical-1843', 'signUp')
        bob = enter('bob', 'builder-pw-2026', 'signUp')
        results.add('members: two people join', bool(ada and bob), '\n'.join(lines[-5:]))
        if not (ada and bob):
            return
        me = value(call(ada, 'whoAmI'))
        results.add('members: the first is the admin, and neither is Pro', isinstance(me, dict) and me.get('admin') is True
                    and me.get('pro') is False and me.get('most') == 3 and me.get('twoStep') is False, str(me))
        me = value(call(bob, 'whoAmI'))
        results.add('members: the second is not the admin', isinstance(me, dict) and me.get('admin') is False and me.get('user') == 'bob', str(me))
        refused(results, 'members: a member who is not Pro is refused proStats by the server', call(bob, 'proStats'), 403, 'forbidden')
        refused(results, 'members: and one who is not an admin, members', call(bob, 'members'), 403, 'forbidden')
        refused(results, 'members: the wrong password', call(None, 'signIn', 'bob', 'not-his-password'), 422, 'sign_in_failed')

        # ---- a member's own notes, and the rule the server keeps
        for text in ('one', 'two', 'three'):
            got = value(call(bob, 'addNote', text))
        results.add('members: a free member keeps three notes, newest first', isinstance(got, list)
                    and [n.get('text') for n in got] == ['three', 'two', 'one'], str(got))
        refused(results, 'members: and the fourth is refused, with word of Pro', call(bob, 'addNote', 'four'), 422, 'upgrade_for_more')
        results.add('members: nobody else sees them', value(call(ada, 'notes')) in ('', None, []), str(value(call(ada, 'notes'))))
        theirs = got[0]['id'] if isinstance(got, list) and got else 'x'
        value(call(ada, 'deleteNote', theirs))
        results.add('members: nor deletes one by its id', len(value(call(bob, 'notes')) or []) == 3, '')

        # (from sign-ins of their own: the calls of one session wait for
        # each other anyway. On the try-out server this held with the
        # lock in addNote taken out as well, on 2026-12-17: the window is
        # narrow, and this row is the outcome, not proof of the lock;
        # MembersSample holds the lock in the source)
        cys = [enter('cy', 'counting-pw-2026', 'signUp')] + [enter('cy', 'counting-pw-2026') for _ in range(5)]
        cy = cys[0]
        value(call(cy, 'addNote', 'first'))
        together = []

        def add_one(i):
            try:
                together.append(call(cys[i], 'addNote', 'at once %d' % i))
            except (http.client.HTTPException, OSError) as e:
                together.append(e)

        threads = [threading.Thread(target=add_one, args=(i,)) for i in range(6)]
        for th in threads:
            th.start()
        for th in threads:
            th.join()
        kept = value(call(cy, 'notes'))
        results.add('members: six notes added at the same moment, from six sign-ins, to a free member\'s one: two are taken, four refused, three kept',
                    isinstance(kept, list) and len(kept) == 3
                    and sorted(getattr(a, 'status', 0) for a in together) == [200, 200, 422, 422, 422, 422],
                    '%s %s' % ([str(a)[:40] for a in together], kept))

        # ---- an address, confirmed by a mailed code; a forgotten password
        mark = letters_size()
        got = value(call(bob, 'setEmail', 'bob@example.org', 'builder-pw-2026'))
        codes = mailed('bob@example.org', mark)
        results.add('members: an address is given with the password, and a code is mailed to it', isinstance(got, dict)
                    and got.get('email') == 'bob@example.org' and got.get('emailConfirmed') is False and len(codes) == 1, '%s %s' % (got, codes))
        got = value(call(bob, 'confirmEmail', codes[0] if codes else 'x'))
        results.add('members: the code confirms it', isinstance(got, dict) and got.get('emailConfirmed') is True, str(got))
        mark = letters_size()
        a, b = call(None, 'forgot', 'bob'), call(None, 'forgot', 'nobody-at-all')
        codes = mailed('bob@example.org', mark)
        results.add('members: a forgotten password: the same answer for a member and for nobody, and one letter, to the member',
                    value(a) is True and value(b) is True and len(codes) == 1, '%s %s %s' % (a, b, codes))
        got = value(call(None, 'resetPassword', 'bob', codes[0] if codes else 'x', 'new-builder-pw-1'))
        results.add('members: the mailed code sets a new password, and signs the member out everywhere', got is True
                    and call(bob, 'whoAmI').status == 401 and enter('bob', 'builder-pw-2026') is None, str(got))
        bob = enter('bob', 'new-builder-pw-1')
        results.add('members: the new password signs in', bool(bob), '')

        # ---- two-step sign-in
        key = value(call(bob, 'twoStepBegin'))
        results.add('members: two-step: a key for an authenticator app, to type in or to open', isinstance(key, dict)
                    and re.match(r'^otpauth://totp/Members%20Club:bob\?secret=', key.get('uri', '')) is not None
                    and key.get('shown', '').replace(' ', '') == key.get('secret'), str(key))
        refused(results, 'members: two-step: a wrong code turns nothing on', call(bob, 'twoStepConfirm', '000000'), 422, 'bad_code')
        recovery = value(call(bob, 'twoStepConfirm', totp(key['secret'])))
        results.add('members: two-step: the app\'s code turns it on, with ten recovery codes shown this once',
                    isinstance(recovery, str) and len(recovery.split('\n')) == 10 and value(call(bob, 'whoAmI')).get('twoStep') is True,
                    str(recovery))
        a = call(None, 'signIn', 'bob', 'new-builder-pw-1')
        refused(results, 'members: two-step: the password alone is not enough; the page is asked for the code', a, 422, 'code_wanted')
        refused(results, 'members: two-step: a wrong code', call(None, 'signIn', 'bob', 'new-builder-pw-1', '123456'), 422, 'bad_code')
        refused(results, 'members: two-step: a wrong password is answered as for anyone, code or none',
                call(None, 'signIn', 'bob', 'wrong-password', totp(key['secret'])), 422, 'sign_in_failed')
        refused(results, 'members: two-step: while it is on, no new key replaces it without a code of the old',
                call(bob, 'twoStepBegin'), 422, 'two_step_on')
        refused(results, 'members: two-step: nor is a waiting key confirmed', call(bob, 'twoStepConfirm', totp(key['secret'])),
                422, 'bad_code')
        bob2 = enter('bob', 'new-builder-pw-1', code=recovery.split('\n')[0] if isinstance(recovery, str) else 'x')
        results.add('members: two-step: a recovery code signs in, once', bool(bob2)
                    and value(call(bob2, 'whoAmI')).get('recoveryLeft') == 9, '')

        # ---- where a member is signed in
        got = value(call(bob, 'mySignIns'))
        results.add('members: the list of sign-ins: two, the caller\'s marked, and no session id or token in it',
                    isinstance(got, list) and len(got) == 2 and [s.get('current') for s in got].count(True) == 1
                    and bob['cookie'].split('=', 1)[1] not in json.dumps(got), str(got))
        other = [s['id'] for s in (got or []) if not s.get('current')] if isinstance(got, list) else []
        got = value(call(bob, 'endSignIn', other[0] if other else 'x'))
        results.add('members: ending the other one signs it out, and leaves the caller', isinstance(got, list) and len(got) == 1
                    and call(bob2, 'whoAmI').status == 401 and call(bob, 'whoAmI').status == 200, str(got))

        # ---- Pro, not set up
        refused(results, 'members: Pro cannot be bought before the club is set up', call(bob, 'upgrade', once='club-check-key-0000'),
                422, 'not_set_up')

        # ---- Pro, at the stand-in provider
        remote_kit.set_secret(out, 'payments-key', api_key)
        remote_kit.set_secret(out, 'payments-hook', hook_key)
        provider = remote_kit.provider(out, site + '/payment-hook.lc', 0)
        threading.Thread(target=provider.serve_forever, daemon=True).start()
        servers.append(provider)
        bank = provider.state
        bank.waits = (0.2, 0.4)
        with open(os.path.join(private, 'members-settings.txt'), 'w', encoding='utf-8', newline='\n') as f:
            f.write('# the check\'s\nsite: %s/\nprovider: %s\nprice: 700\n' % (site, bank.address))
        got = value(call(None, 'club'))
        results.add('members: set up, the club says Pro can be bought, at the price of its settings',
                    isinstance(got, dict) and got.get('payments') is True and got.get('price') == 700, str(got))
        first = value(call(bob, 'upgrade', once='club-check-key-0001'))
        order = first.get('order') if isinstance(first, dict) else ''
        session = dict(list(bank.sessions.values())[0]) if len(bank.sessions) == 1 else {}
        results.add('members: going Pro starts a checkout at the provider, for the server\'s price',
                    isinstance(first, dict) and re.match(r'^[0-9a-f]{32}$', order or '') is not None
                    and str(first.get('pay', '')).startswith(bank.address + '/pay/') and session.get('amount_total') == 700
                    and session.get('client_reference_id') == order and session.get('success_url') == '%s/?upgrade=%s' % (site, order),
                    '%s %s' % (first, session))
        again = value(call(bob, 'upgrade', once='club-check-key-0001'))
        results.add('members: the same press sent twice is one upgrade and one checkout', again == first and len(bank.sessions) == 1,
                    '%s %d' % (again, len(bank.sessions)))
        refused(results, 'members: another member cannot look at it', call(ada, 'upgradeStatus', order), 422, 'no_such_order')
        got = value(call(bob, 'upgradeStatus', order))
        results.add('members: it waits for the payment, and the member is not Pro', isinstance(got, dict)
                    and got.get('status') == 'waiting' and got.get('pro') is False, str(got))
        body = json.dumps({'id': 'evt_check_forged', 'object': 'event', 'type': 'checkout.session.completed', 'created': int(time.time()),
                           'data': {'object': dict(session, status='complete', payment_status='paid')}}).encode('utf-8')
        a = send(port, path='/payment-hook.lc', body=body, headers={'Content-Type': 'application/json'}, plain=True)
        results.add('members: "paid" from someone who does not sign is refused, and makes nobody Pro',
                    a.status == 401 and value(call(bob, 'whoAmI')).get('pro') is False, str(a))

        parts = urllib.parse.urlsplit(first['pay'])
        conn = http.client.HTTPConnection(parts.hostname, parts.port, timeout=TIMEOUT)
        try:
            conn.request('POST', parts.path, b'what=pay', {'Content-Type': 'application/x-www-form-urlencoded'})
            r = conn.getresponse()
            back = (r.status, r.getheader('Location'))
            r.read()
        finally:
            conn.close()
        results.add('members: the member pays at the provider, which signs and sends the event, and sends the member back',
                    back == (303, '%s/?upgrade=%s' % (site, order)) and bank.deliveries and bank.deliveries[-1][1:]
                    == ('checkout.session.completed', 200), '%s %s' % (back, bank.deliveries))
        got = value(call(bob, 'upgradeStatus', order))
        me = value(call(bob, 'whoAmI'))
        results.add('members: the webhook made the member Pro: the role, and a hundred notes', isinstance(got, dict)
                    and got.get('status') == 'paid' and got.get('pro') is True and me.get('pro') is True and me.get('most') == 100, '%s %s' % (got, me))
        got = value(call(bob, 'addNote', 'four notes now, four'))
        results.add('members: so the fourth note is taken', isinstance(got, list) and len(got) == 4, str(got))
        got = value(call(bob, 'proStats'))
        results.add('members: and proStats answers him', isinstance(got, dict) and got.get('notes') == 4 and got.get('words') == 7
                    and (got.get('top') or [{}])[0] == {'word': 'four', 'count': 2}, str(got))
        refused(results, 'members: a Pro member does not buy Pro again', call(bob, 'upgrade', once='club-check-key-0002'), 422, 'already_pro')
        a = provider_resend = send(port, path='/payment-hook.lc', body=bank.sent[-1][2],
                                   headers=dict([('Content-Type', 'application/json')]
                                                + list(remote_kit.hook_headers('stripe', hook_key, bank.sent[-1][2]).items())), plain=True)
        sold = value(call(ada, 'sales'))
        results.add('members: the admin sees one sale, whatever the provider sends again', a.status == 200 and isinstance(sold, list)
                    and len(sold) == 1 and sold[0].get('user') == 'bob' and sold[0].get('total') == 700, '%s %s' % (provider_resend, sold))
        people = value(call(ada, 'members'))
        row = [p for p in people if p.get('name') == 'bob'] if isinstance(people, list) else []
        results.add('members: and bob among the members, Pro, with two-step on, and nothing of his notes', len(row) == 1
                    and 'pro' in row[0].get('roles', '') and row[0].get('twoStep') is True and row[0].get('notes') == 4
                    and 'four notes now' not in json.dumps(people), str(people))
        got = value(call(ada, 'setDisabled', 'bob', True))
        results.add('members: an admin shuts a member out, who is signed out at once', isinstance(got, list)
                    and call(bob, 'whoAmI').status == 401, str(got)[:200])
    finally:
        for s in servers:
            s.shutdown()
            s.server_close()


def check_starter(engine, work, results, repo):
    """"remote_kit.py new": the application a newcomer starts from, made,
    deployed and used as its page uses it."""
    top = os.path.join(work, 'starter')
    app = os.path.join(top, 'app')
    out = os.path.join(top, 'deployment')
    script = remote_kit.new(app, 'Stock Desk', repo)
    results.add('starter: "new" writes an application named as asked', os.path.basename(script) == 'stock-desk-app.livecodescript'
                and os.path.isfile(script), script)
    errors, warnings = remote_kit.deploy(app, out, repo)
    results.add('starter: it deploys as it is, with nothing wrong', not errors and not warnings, '%s %s' % (errors, warnings))
    if errors:
        return
    lines = []
    httpd = remote_kit.server(out, engine, 0, log=lines.append)
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    port = httpd.server_address[1]
    try:
        if time.time() % 3600 > 3570:
            time.sleep(3600 - time.time() % 3600 + 1)

        def call(who, name, *params):
            who = who or {}
            return send(port, call=name, params=list(params), cookie=who.get('cookie'), token=who.get('csrf'))

        def value(a):
            return (a.json or {}).get('result') if a.status == 200 else 'status %s: %s' % (a.status, a)

        try:
            errors, warnings, _ = remote_kit.probe('http://127.0.0.1:%d/remote.lc' % port, kit=out)
        except remote_kit.KitError as e:
            errors, warnings = [str(e)], []
        results.add('starter: looked at from outside, nothing private is served', not errors and not warnings,
                    '; '.join(errors + warnings))
        results.add('starter: a call anyone may make', value(call(None, 'hello', 'Ada')) == 'Hello, Ada.'
                    and value(call(None, 'hello')) == 'Hello, world.', str(call(None, 'hello', 'Ada')))
        results.add('starter: a rule kept on the server', value(call(None, 'priceFor', 120)) == 468 and value(call(None, 'priceFor', 10)) == 45,
                    str(call(None, 'priceFor', 120)))
        refused(results, 'starter: and its refusal, in words', call(None, 'priceFor', 501), 422, 'too_many')
        refused(results, 'starter: what is no number is refused before the script', call(None, 'priceFor', 'many'), 422, 'bad_params')
        refused(results, 'starter: counting is for the signed in', call(None, 'countUp'), 401, 'sign_in')
        a = call(None, 'signUp', 'ada', 'lovelace-1843')
        ada = {'cookie': session_cookie(a)[0], 'csrf': (a.json or {}).get('csrf')}
        a = call(None, 'signUp', 'bob', 'builder-1999')
        bob = {'cookie': session_cookie(a)[0], 'csrf': (a.json or {}).get('csrf')}
        results.add('starter: an account is made and signed in', value(call(ada, 'whoAmI')) == 'ada' and value(call(bob, 'whoAmI')) == 'bob',
                    str(call(ada, 'whoAmI')))
        refused(results, 'starter: a name is taken once', call(None, 'signUp', 'ADA', 'another-pass-1'), 422, 'name_taken')
        counts = [value(call(ada, 'countUp')), value(call(ada, 'countUp')), value(call(bob, 'countUp'))]
        results.add('starter: each user keeps a count of their own', counts == [1, 2, 1], str(counts))
        results.add('starter: a sign-out', value(call(ada, 'signOut')) is True and call(ada, 'countUp').status in (401, 403), '')
        refused(results, 'starter: a wrong password', call(None, 'signIn', 'ada', 'wrong-password'), 422, 'sign_in_failed')
        a = call(None, 'signIn', 'ada', 'lovelace-1843')
        ada = {'cookie': session_cookie(a)[0], 'csrf': (a.json or {}).get('csrf')}
        results.add('starter: signed in again, the count goes on', value(call(ada, 'countUp')) == 3, '')
        bad = [line for line in lines if ' 500 ' in line]
        results.add('starter: no call ended in an error of the server\'s own', not bad, str(bad[:3]))
    finally:
        httpd.shutdown()
        httpd.server_close()


JOB_HANDLERS = """
function nightly pWord
   remoteStorePut "jobs", "ran", "yes" && pWord
   remoteTidy
   return "tidied" && pWord
end nightly

command slow
   wait 4 seconds
   remoteStorePut "jobs", "slow", remoteStoreGet("jobs", "slow") & "x"
end slow

command broken
   local tNone
   remoteStoreLock "jobs"
   get 1 / tNone["x"]
end broken

function ranYet
   return remoteStoreGet("jobs", "ran") & "/" & remoteStoreGet("jobs", "slow")
end ranYet

private command hidden
   remoteStorePut "jobs", "ran", "hidden"
end hidden
"""

JOB_PAGE = """<?lc
start using stack "%sjsoncodec.livecodescript"
start using stack "%sbeyond-remote-server.livecodescript"
remoteApp "%smy-app.livecodescript"
try
   remoteJob %s
   put "RESULT[" & the result & "]"
catch tError
   put "THROWN[" & tError & "]"
end try
?>
"""


def check_jobs(engine, work, results, repo):
    """remoteJob: a handler of the application script run from a shell,
    as cron runs it, one run at a time, and never for a request."""
    top = os.path.join(work, 'jobs')
    app = os.path.join(top, 'app')
    out = os.path.join(top, 'deployment')
    script = remote_kit.new(app, None, repo)
    with open(script, 'a', encoding='utf-8', newline='\n') as f:
        f.write(JOB_HANDLERS)
    with open(os.path.join(app, 'site', 'remote.lc'), encoding='utf-8') as f:
        page = f.read()
    with open(os.path.join(app, 'site', 'remote.lc'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(page.replace('remoteServe', 'remoteExpose "ranYet"\nremoteParams "ranYet"\nremoteServe'))
    errors, _ = remote_kit.deploy(app, out, repo)
    results.add('jobs: an application with jobs deploys', not errors, str(errors))
    if errors:
        return
    private = os.path.join(out, 'private')

    def job(name, what):
        path = os.path.join(private, 'job-%s.lc' % name)
        with open(path, 'w', encoding='utf-8', newline='\n') as f:
            f.write(JOB_PAGE % ('', '', '', what))
        return path

    env = dict((k, v) for k, v in os.environ.items()
               if k not in ('GATEWAY_INTERFACE', 'REQUEST_METHOD', 'DOCUMENT_ROOT', 'PATH_TRANSLATED', 'SCRIPT_FILENAME'))

    def run(path):
        done = subprocess.run([engine, os.path.basename(path)], cwd=private, env=env, stdout=subprocess.PIPE,
                              stderr=subprocess.PIPE, timeout=120)
        return done.stdout.decode('utf-8', 'replace').replace('\r\n', '\n').replace('\r', '\n'), done.stderr.decode('utf-8', 'replace')

    said, err = run(job('nightly', '"nightly", "now"'))
    results.add('jobs: a job runs from a shell, with its parameters, and says what it returned',
                said == 'tidied now\nRESULT[]', repr(said) + err[:200])
    said, err = run(job('none', '"noSuchHandler"'))
    results.add('jobs: a job that is no handler of the script is an error', said.startswith('THROWN[remoteJob: the application script has no handler'),
                repr(said))
    said, err = run(job('hidden', '"hidden"'))
    results.add('jobs: nor is a private handler one', said.startswith('THROWN[remoteJob: the application script has no handler'), repr(said))
    said, err = run(job('library', '"remoteUserAdd", "eve", "eve-password-1", "admin"'))
    results.add('jobs: nor a handler of the library\'s', said.startswith('THROWN[remoteJob: the application script has no handler'), repr(said))
    said, err = run(job('broken', '"broken"'))
    results.add('jobs: a job that throws has failed, and its error is logged with a reference',
                said == 'RESULT[failed]' and re.search(r'beyond-remote [0-9a-f]{12} .* call job broken:', err) is not None, repr(said) + err[:200])
    said, err = run(job('broken', '"broken"'))
    results.add('jobs: and left neither its own lock nor a store\'s behind', said == 'RESULT[failed]', repr(said))

    slow = job('slow', '"slow"')
    first = subprocess.Popen([engine, os.path.basename(slow)], cwd=private, env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    time.sleep(1.5)
    said, err = run(slow)
    out1 = first.communicate(timeout=120)[0].decode('utf-8', 'replace')
    results.add('jobs: a job still running is not started again', said == 'RESULT[running]' and out1 == 'RESULT[]', repr(said) + repr(out1))
    said, err = run(slow)
    results.add('jobs: once it has ended it runs again', said == 'RESULT[]', repr(said))

    # through a web server a job is never run: the same script, put where
    # a mistake would put it, in the site folder
    with open(os.path.join(out, 'site', 'job.lc'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(JOB_PAGE % ('../private/', '../private/', '../private/', '"nightly", "from the web"'))
    lines = []
    httpd = remote_kit.server(out, engine, 0, log=lines.append)
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    port = httpd.server_address[1]
    try:
        a = send(port, method='GET', path='/job.lc')
        ran = send(port, call='ranYet')
        results.add('jobs: a request never runs one, wherever its script is put',
                    'tidied' not in str(a) and 'never for a request' in str(a)
                    and (ran.json or {}).get('result') == 'yes now/xx', '%s / %s' % (str(a)[:200], ran))
    finally:
        httpd.shutdown()
        httpd.server_close()
    left = [name for folder in os.listdir(os.path.join(private, 'state', 'jobs'))
            for name in os.listdir(os.path.join(private, 'state', 'jobs', folder))]
    results.add('jobs: no lock is left when all have ended', left == [], str(left))


QUEUE_HANDLERS = """
command order pWhat
   remoteQueueAdd "sendLetter", pWhat
   return the result
end order

command orderThenFail pWhat
   remoteQueueAdd "sendLetter", pWhat
   throw "the order failed after its task was added"
end orderThenFail

command orderRefused pWhat
   remoteQueueAdd "sendLetter", pWhat
   remoteFail "refused", "No."
end orderRefused

command addTask pHandler, pData, pSeconds
   remoteQueueAdd pHandler, pData, pSeconds
   return the result
end addTask

command addBig
   local tBig
   repeat 300000
      put "x" after tBig
   end repeat
   remoteQueueAdd "sendLetter", tBig
end addBig

command addMany pPrefix, pCount
   local tIndex
   repeat with tIndex = 1 to pCount
      remoteQueueAdd "counted", pPrefix & tIndex
   end repeat
end addMany

function queueStatus
   return remoteQueueStatus()
end queueStatus

function queueTasks pWhich
   return remoteQueueTasks(pWhich)
end queueTasks

command queueRetry pId
   remoteQueueRetry pId
   return the result
end queueRetry

command queueForget pId
   remoteQueueForget pId
   return the result
end queueForget

function letter pKey
   return remoteStoreGet("letters", pKey)
end letter

function countOf pKey
   return remoteStoreGet("counts", pKey)
end countOf

-- (each run of a counted task, as id:try, for a check that fails to say)
function runsOf pKey
   return remoteStoreGet("runs", pKey)
end runsOf

command sendLetter pWhat, pTask
   if pWhat is an array then put pWhat["to"] & "/" & pWhat["n"] into pWhat
   remoteStorePut "letters", char 1 to 60 of pWhat, pTask["try"] & "|" & pTask["user"] & "|" & remoteUser() & "|" & remoteCallKey() & "|" & pTask["id"]
end sendLetter

command flaky pWhat, pTask
   if pTask["try"] < 3 then throw "not yet:" && pTask["try"]
   remoteStorePut "letters", pWhat, "try" && pTask["try"]
end flaky

command doomed pWhat, pTask
   remoteStorePut "letters", pWhat, remoteStoreGet("letters", pWhat) & "x"
   throw "never"
end doomed

command refuses pWhat, pTask
   remoteStorePut "letters", pWhat, "refused"
   remoteFail "bad_address", "There is no such address."
end refuses

command chain pWhat, pTask
   remoteQueueAdd "counted", pWhat & "-next"
   if pTask["try"] < 2 then throw "a chain fails at its first try"
end chain

command signsIn pWhat, pTask
   remoteSignIn "eve"
end signsIn

command counted pWhat, pTask
   remoteStoreLock "counts"
   remoteStorePut "counts", pWhat, remoteStoreGet("counts", pWhat) + 1
   remoteStorePut "runs", pWhat, remoteStoreGet("runs", pWhat) & pTask["id"] & ":" & pTask["try"] & ";"
   remoteStoreUnlock "counts"
end counted

function returnsWords pWhat, pTask
   return "words that go nowhere"
end returnsWords

command hookOrder pEvent
   remoteQueueAdd "counted", "hook"
   if remoteStoreGet("letters", "hook-tried") is empty then
      remoteStorePut "letters", "hook-tried", "yes"
      throw "the first delivery fails"
   end if
end hookOrder

private command hiddenTask pWhat
end hiddenTask
"""

QUEUE_EXPOSED = ('remoteExpose "order,orderThenFail,orderRefused,addTask,addBig,addMany,queueStatus,queueTasks,'
                 'queueRetry,queueForget,letter,countOf,runsOf"\nremoteExpose "orderMine", "signedIn"\n')

QUEUE_PAGE = """<?lc
start using stack "jsoncodec.livecodescript"
start using stack "beyond-remote-server.livecodescript"
remoteApp "my-app.livecodescript"
remoteSetOption "queueRetrySeconds", 1
remoteSetOption "queueTries", 3
try
   remoteQueueRun %s
   put "RESULT[" & the result & "]"
catch tError
   put "THROWN[" & tError & "]"
end try
?>"""

QUEUE_HOOK_PAGE = """<?lc
set the errorMode to "stderr"
start using stack "../private/jsoncodec.livecodescript"
start using stack "../private/beyond-remote-server.livecodescript"
remoteApp "../private/my-app.livecodescript"
put "X-Check-Token" into tOptions["header"]
remoteServeHook "hookOrder", "queue-hook", "token", tOptions
?>"""


def check_queue(engine, work, results, repo):
    """The queue (remoteQueueAdd, remoteQueueRun): work a call leaves for
    later, run from a shell as cron runs it, or by calls with the
    queueAfterRequests option; tried again, given up, and never added by
    a call that failed."""
    top = os.path.join(work, 'queue')
    app = os.path.join(top, 'app')
    out = os.path.join(top, 'deployment')
    script = remote_kit.new(app, None, repo)
    with open(script, 'a', encoding='utf-8', newline='\n') as f:
        f.write(QUEUE_HANDLERS.replace('command orderThenFail', 'command orderMine pWhat\n   remoteQueueAdd "sendLetter", pWhat\n'
                                       '   return the result\nend orderMine\n\ncommand orderThenFail'))
    with open(os.path.join(app, 'site', 'remote.lc'), encoding='utf-8') as f:
        page = f.read()
    with open(os.path.join(app, 'site', 'remote.lc'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(page.replace('remoteServe\n', QUEUE_EXPOSED + 'remoteServe\n'))
    errors, _ = remote_kit.deploy(app, out, repo)
    results.add('queue: an application with a queue deploys', not errors, str(errors))
    if errors:
        return
    private = os.path.join(out, 'private')
    queue = os.path.join(private, 'state', 'queue')
    runner = os.path.join(private, 'queue.lc')
    with open(runner, 'w', encoding='utf-8', newline='\n') as f:
        f.write(QUEUE_PAGE % '')
    with open(os.path.join(out, 'site', 'after.lc'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(page.replace('remoteServe\n', QUEUE_EXPOSED + 'remoteSetOption "queueAfterRequests", 2\nremoteServe\n'))
    with open(os.path.join(out, 'site', 'most.lc'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(page.replace('remoteServe\n', QUEUE_EXPOSED + 'remoteSetOption "queueMost", 3\n'
                             'remoteSetOption "statePath", "../private/state-most"\nremoteServe\n'))
    with open(os.path.join(out, 'site', 'run.lc'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(QUEUE_PAGE.replace('"jsoncodec', '"../private/jsoncodec').replace('"beyond-remote-server', '"../private/beyond-remote-server')
                .replace('"my-app', '"../private/my-app') % '')
    with open(os.path.join(out, 'site', 'hook.lc'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(QUEUE_HOOK_PAGE)
    remote_kit.set_secret(out, 'queue-hook', 'the token of the queue check')

    env = dict((k, v) for k, v in os.environ.items()
               if k not in ('GATEWAY_INTERFACE', 'REQUEST_METHOD', 'DOCUMENT_ROOT', 'PATH_TRANSLATED', 'SCRIPT_FILENAME'))

    def run_queue(seconds=''):
        if seconds:
            with open(runner, 'w', encoding='utf-8', newline='\n') as f:
                f.write(QUEUE_PAGE % seconds)
        done = subprocess.run([engine, 'queue.lc'], cwd=private, env=env, stdout=subprocess.PIPE,
                              stderr=subprocess.PIPE, timeout=180)
        if seconds:
            with open(runner, 'w', encoding='utf-8', newline='\n') as f:
                f.write(QUEUE_PAGE % '')
        return done.stdout.decode('utf-8', 'replace'), done.stderr.decode('utf-8', 'replace')

    def ran(said, done, again=0, gave_up=0):
        return said[0] == 'RESULT[%d done, %d to try again, %d given up]' % (done, again, gave_up)

    def in_part(part):
        folder = os.path.join(queue, part)
        return sorted(n for n in os.listdir(folder) if n.endswith('.task')) if os.path.isdir(folder) else []

    lines = []
    httpd = remote_kit.server(out, engine, 0, log=lines.append)
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    port = httpd.server_address[1]
    try:
        def call(name, *params, **kw):
            who = kw.get('who') or {}
            return send(port, path=kw.get('page', '/remote.lc'), call=name, params=list(params),
                        cookie=who.get('cookie'), token=who.get('csrf'))

        def value(a):
            return (a.json or {}).get('result') if a.status == 200 else 'status %s: %s' % (a.status, a)

        def letter(key):
            return value(call('letter', key))

        a = call('order', 'ann')
        first = value(a)
        results.add('queue: a call puts a task in the queue and answers at once, with the task\'s id',
                    isinstance(first, str) and re.match(r'^[a-f][0-9a-f]{23}\Z', first) is not None and letter('ann') == ''
                    and len(in_part('waiting')) == 1, str(a))
        st = value(call('queueStatus'))
        results.add('queue: the status says one task is due and the queue was never run',
                    isinstance(st, dict) and st.get('due') == 1 and st.get('waiting') == 0 and st.get('running') == 0
                    and st.get('failed') == 0 and st.get('lastRun') == '', str(st))
        said = run_queue()
        got = letter('ann')
        parts = got.split('|') if isinstance(got, str) else []
        results.add('queue: run from a shell, the task runs with its data and its try, and the result says so',
                    ran(said, 1) and len(parts) == 5 and parts[0] == '1' and parts[4] == first, repr(said) + repr(got))
        results.add('queue: a task runs for nobody, and its key is the same text at each try',
                    len(parts) == 5 and parts[1] == '' and parts[2] == '' and re.match(r'^[0-9a-f]{64}\Z', parts[3]) is not None,
                    repr(got))
        said = run_queue()
        results.add('queue: a task that was done is not run again', ran(said, 0) and in_part('waiting') == [] and in_part('running') == [],
                    repr(said))
        st = value(call('queueStatus'))
        results.add('queue: the status says when the queue was last run',
                    isinstance(st, dict) and st.get('due') == 0 and isinstance(st.get('lastRun'), int) and 0 <= st['lastRun'] < 30, str(st))

        # who was signed in to the call that added it is with the task
        a = call('signUp', 'ada', 'lovelace-1843')
        ada = {'cookie': session_cookie(a)[0], 'csrf': (a.json or {}).get('csrf')}
        call('orderMine', 'ada-letter', who=ada)
        said = run_queue()
        got = letter('ada-letter')
        parts = got.split('|') if isinstance(got, str) else []
        results.add('queue: the user of the call that added a task is in it, and is not signed in while it runs',
                    ran(said, 1) and len(parts) == 5 and parts[1] == 'ada' and parts[2] == '', repr(said) + repr(got))

        # a call that failed leaves no task behind
        a = call('orderThenFail', 'bob')
        b = call('orderRefused', 'carl')
        said = run_queue()
        results.add('queue: a call that failed or was refused after adding a task leaves none',
                    a.status == 500 and b.status == 422 and b.code == 'refused' and ran(said, 0)
                    and letter('bob') == '' and letter('carl') == '' and in_part('held') == [], '%s / %s / %r' % (a, b, said))

        # what may be added
        bad = [call('addTask', 'noSuchHandler', 'x'), call('addTask', 'hiddenTask', 'x'), call('addTask', 'remoteUserAdd', 'eve'),
               call('addTask', 'sendLetter', 'x', -1), call('addTask', 'sendLetter', 'x', 2592001), call('addTask', 'send Letter', 'x'),
               call('addBig')]
        log_text = '\n'.join(lines)
        results.add('queue: a task for no handler of the script, a private one, the library\'s, a wait out of range or '
                    'data over 256 KiB is refused when it is added',
                    all(x.status == 500 for x in bad) and in_part('waiting') == [] and in_part('held') == []
                    and 'remoteQueueAdd: the application script has no handler noSuchHandler' in log_text
                    and 'remoteQueueAdd: a task\'s data is at most' in log_text,
                    ' / '.join(str(x.status) for x in bad))

        # an array, and a task put off
        a = call('addTask', 'sendLetter', {'to': 'dan', 'n': 7}, 0)
        b = call('addTask', 'sendLetter', 'later', 3)
        said = run_queue()
        st = value(call('queueStatus'))
        results.add('queue: an array is given to the task as an array; a task put off is not run before its time',
                    ran(said, 1) and letter('dan/7').startswith('1|') and letter('later') == ''
                    and isinstance(st, dict) and st.get('waiting') == 1 and st.get('due') == 0, '%r %s' % (said, st))
        time.sleep(3.2)
        said = run_queue()
        results.add('queue: and is run once it is', ran(said, 1) and letter('later').startswith('1|'), repr(said))

        # tried again, later each time
        call('addTask', 'flaky', 'f')
        said1 = run_queue()
        said2 = run_queue()
        time.sleep(1.2)
        said3 = run_queue()
        time.sleep(1.0)
        said4 = run_queue()
        time.sleep(1.2)
        said5 = run_queue()
        results.add('queue: a task that throws is tried again after a wait (1 s here), and twice as long the next time',
                    ran(said1, 0, 1) and ran(said2, 0) and ran(said3, 0, 1) and ran(said4, 0) and ran(said5, 1)
                    and letter('f') == 'try 3', repr([said1, said2, said3, said4, said5]))
        log_text = '\n'.join(lines)

        # given up after its tries
        a = call('addTask', 'doomed', 'd')
        doomed = value(a)
        said1 = run_queue()
        time.sleep(1.2)
        said2 = run_queue()
        time.sleep(2.2)
        said3 = run_queue()
        failed = value(call('queueTasks', 'failed'))
        one = failed[0] if isinstance(failed, list) and len(failed) == 1 and isinstance(failed[0], dict) else {}
        ref = re.match(r'^reference ([0-9a-f]{12})\Z', one.get('error') or '')
        results.add('queue: after its last try (3 here) a task is given up, and listed with the reference of its error',
                    ran(said1, 0, 1) and ran(said2, 0, 1) and ran(said3, 0, 0, 1) and letter('d') == 'xxx'
                    and one.get('id') == doomed and one.get('handler') == 'doomed' and one.get('tries') == 3 and ref is not None,
                    repr([said1, said2, said3, failed]))
        _, err = said3
        results.add('queue: the error is in the log under that reference, with the task\'s handler',
                    ref is not None and re.search(r'beyond-remote %s .* call task doomed: never' % ref.group(1), err) is not None,
                    err[-300:])
        st = value(call('queueStatus'))
        results.add('queue: the status counts it among the failed', isinstance(st, dict) and st.get('failed') == 1, str(st))
        r1 = value(call('queueRetry', doomed))
        said = run_queue()
        again = value(call('queueTasks', 'waiting'))
        results.add('queue: a task that was given up is put back with all its tries again',
                    r1 == '' and ran(said, 0, 1) and letter('d') == 'xxxx' and isinstance(again, list) and len(again) == 1
                    and again[0].get('tries') == 1, '%r %r %r' % (r1, said, again))
        f1 = value(call('queueForget', doomed))
        f2 = value(call('queueForget', doomed))
        f3 = value(call('queueRetry', 'not-an-id'))
        results.add('queue: and taken out for good; a task there is not is "no such task"',
                    f1 == '' and f2 == 'no such task' and f3 == 'no such task' and in_part('waiting') == [], '%r %r %r' % (f1, f2, f3))

        # remoteFail: given up at once
        call('addTask', 'refuses', 'r')
        said = run_queue()
        failed = value(call('queueTasks', 'failed'))
        one = failed[0] if isinstance(failed, list) and len(failed) == 1 else {}
        results.add('queue: a task that calls remoteFail is given up at once, with what it said',
                    ran(said, 0, 0, 1) and letter('r') == 'refused' and one.get('tries') == 1
                    and one.get('error') == 'bad_address: There is no such address.', '%r %r' % (said, failed))
        value(call('queueForget', one.get('id', '')))

        # a task's own tasks wait for it to end well
        call('addTask', 'chain', 'c')
        said1 = run_queue()
        time.sleep(1.2)
        said2 = run_queue()
        said3 = run_queue()
        results.add('queue: what a task adds is added once, by the try that ended well',
                    ran(said1, 0, 1) and ran(said2, 2) and ran(said3, 0) and value(call('countOf', 'c-next')) == 1,
                    repr([said1, said2, said3, value(call('countOf', 'c-next'))]))

        # nobody can be signed in by a task; what one returns goes nowhere
        call('addTask', 'signsIn', 's')
        call('addTask', 'returnsWords', 'w')
        said = run_queue()
        failed = value(call('queueTasks', 'waiting'))
        results.add('queue: a task cannot sign anyone in, and what one returns is written nowhere',
                    ran(said, 1, 1) and 'remoteSignIn: not in a task of the queue' in said[1] and 'words that go nowhere' not in said[0]
                    and isinstance(failed, list) and len(failed) == 1, repr(said))
        for t in failed if isinstance(failed, list) else []:
            call('queueForget', t.get('id', ''))

        # a webhook's task is added once, by the delivery that was handled
        hook = {'X-Check-Token': 'the token of the queue check', 'Content-Type': 'application/json'}
        h1 = send(port, path='/hook.lc', body=b'{"id":"evt_1"}', headers=hook, plain=True)
        h2 = send(port, path='/hook.lc', body=b'{"id":"evt_1"}', headers=hook, plain=True)
        said = run_queue()
        results.add('queue: a webhook whose handler failed added no task; sent again and handled, it adds one',
                    h1.status == 500 and h2.status == 200 and ran(said, 1) and value(call('countOf', 'hook')) == 1,
                    '%s / %s / %r' % (h1, h2, said))

        # each task is run once, by however many runners at once
        call('addMany', 'many-', 30)
        procs = [subprocess.Popen([engine, 'queue.lc'], cwd=private, env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
                 for _ in range(3)]
        outs = [p.communicate(timeout=180)[0].decode('utf-8', 'replace') for p in procs]
        counts = [value(call('countOf', 'many-%d' % i)) for i in range(1, 31)]
        done = sum(int(m.group(1)) for m in (re.match(r'RESULT\[(\d+) done', o) for o in outs) if m)
        results.add('queue: three runners at once run each of thirty tasks once', counts == [1] * 30 and done == 30,
                    '%r %r' % (outs, counts))

        # what a runner that died left
        a = call('addTask', 'sendLetter', 'stale')
        stale = value(a)
        name = in_part('waiting')[0]
        old = '%015d' % (int(time.time() * 1000) - 2 * 3600 * 1000)
        os.rename(os.path.join(queue, 'waiting', name), os.path.join(queue, 'running', old + name[15:]))
        held = os.path.join(queue, 'held', '%015d-%s.task' % (int(time.time() * 1000), 'a' * 24))
        with open(held, 'wb') as f:
            f.write(b'beyond-remote-task 1\nsendLetter\n0\n0\n\n\ntext\nheld')
        os.utime(held, (time.time() - 2 * 3600, time.time() - 2 * 3600))
        said1 = run_queue()
        time.sleep(1.0)
        said2 = run_queue()
        results.add('queue: a task whose run began an hour ago is taken to have died and is tried again; one held '
                    'for an hour by a call that never ended is thrown away',
                    ran(said1, 0, 1) and ran(said2, 1) and letter('stale').endswith('|' + stale) and letter('held') == ''
                    and in_part('held') == [] and 'taken to have died' in said1[1], repr([said1, said2]))

        # what a runner that died left, found by three at once: each task
        # is taken back by one of them (a review, 2026-12-16: two that
        # both read it made two of it, and the task ran twice)
        call('addMany', 'died-', 30)
        cut = int(time.time() * 1000) - 2 * 3600 * 1000
        for i, name in enumerate(in_part('waiting')):
            with open(os.path.join(queue, 'waiting', name), 'rb') as f:
                if b'\ndied-' not in f.read():
                    continue
            os.rename(os.path.join(queue, 'waiting', name), os.path.join(queue, 'running', '%015d' % (cut + i) + name[15:]))
        procs = [subprocess.Popen([engine, 'queue.lc'], cwd=private, env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
                 for _ in range(3)]
        said = [p.communicate(timeout=180) for p in procs]
        outs = [o.decode('utf-8', 'replace') for o, _ in said]
        took = sum(int(m.group(1)) for m in (re.match(r'RESULT\[\d+ done, (\d+) to try again', o) for o in outs) if m)
        time.sleep(1.5)
        later = run_queue()
        counts = [value(call('countOf', 'died-%d' % i)) for i in range(1, 31)]
        taking = os.path.join(queue, 'taking')
        ok = (took == 30 and counts == [1] * 30 and in_part('running') == []
              and (not os.path.isdir(taking) or os.listdir(taking) == []))
        detail = '%r %r %r %r' % (outs, took, later, counts)
        if not ok:
            # what each run of a task that did not run once was (its id
            # and try), what the runners logged, what is left where, and
            # what is left being taken back (four values: with three %r
            # this line threw instead, and the check said nothing of why,
            # tools/ci/tests/test_format_strings.py)
            detail += ' runs: %r; logged: %r; left: %r; taking: %r' % (
                dict(('died-%d' % i, value(call('runsOf', 'died-%d' % i))) for i in range(1, 31) if counts[i - 1] != 1),
                [e.decode('utf-8', 'replace')[-1500:] for _, e in said],
                dict((part, in_part(part)) for part in ('held', 'running', 'waiting', 'failed')),
                os.listdir(taking) if os.path.isdir(taking) else None)
        results.add('queue: three runners at once take back each of thirty tasks a runner that died left once, '
                    'and each then runs once', ok, detail)

        # a runner that died while it took one back: what it was taking is
        # left to it for an hour, and then taken back
        a = call('addTask', 'sendLetter', 'taking')
        name = in_part('waiting')[0]
        old = '%015d' % (int(time.time() * 1000) - 2 * 3600 * 1000) + name[15:]
        os.rename(os.path.join(queue, 'waiting', name), os.path.join(queue, 'running', old))
        claim = os.path.join(taking, old[:-5])
        os.makedirs(claim)
        said1 = run_queue()
        left1 = (in_part('running'), os.path.isdir(claim))
        os.utime(claim, (time.time() - 2 * 3600, time.time() - 2 * 3600))
        said2 = run_queue()
        left2 = (in_part('running'), os.path.isdir(claim))
        time.sleep(1.5)
        said3 = run_queue()
        results.add('queue: a task a runner was taking back when it died is left to it for an hour, then taken back once',
                    ran(said1, 0, 0) and left1 == ([old], True) and ran(said2, 0, 1) and left2 == ([], False)
                    and ran(said3, 1) and letter('taking').endswith('|' + value(a)),
                    repr([said1, left1, said2, left2, said3]))

        # a runner that died while it took a waiting one: the same
        a = call('addTask', 'sendLetter', 'claimed')
        name = in_part('waiting')[0]
        claim = os.path.join(taking, name[:-5])
        os.makedirs(claim)
        began = time.time()
        said1 = run_queue()
        took = time.time() - began
        left1 = (in_part('waiting'), os.path.isdir(claim))
        os.utime(claim, (time.time() - 2 * 3600, time.time() - 2 * 3600))
        said2 = run_queue()
        left2 = (in_part('waiting'), os.path.isdir(claim), os.listdir(taking))
        results.add('queue: a waiting task a runner was taking when it died is left to it for an hour, then run once',
                    ran(said1, 0, 0) and left1 == ([name], True) and ran(said2, 1) and left2 == ([], False, [])
                    and letter('claimed').endswith('|' + value(a)),
                    repr([said1, left1, said2, left2]))
        # (the run's seconds are fifty: it must not ask for the task
        # again and again until they are over)
        results.add('queue: a run that finds every due task taken by another ends at once',
                    took < 20, '%.1f seconds' % took)

        # a request never runs the queue itself
        a = send(port, method='GET', path='/run.lc')
        results.add('queue: a request never runs it, wherever its page is put', 'never for a request' in str(a), str(a)[:200])

        # a host with no cron: calls run it with the queueAfterRequests option
        os.remove(os.path.join(queue, 'last-run'))
        started = time.time()
        a = call('order', 'after-1', page='/after.lc')
        first_took = time.time() - started
        b = call('order', 'after-2', page='/after.lc')
        got1, got2 = letter('after-1'), letter('after-2')
        with open(os.path.join(queue, 'last-run'), 'w') as f:
            f.write(str(int(time.time()) - 120))
        c = call('queueStatus', page='/after.lc')
        results.add('queue: with queueAfterRequests a call runs what is due once it has its answer, '
                    'and at most one call in a minute does',
                    a.status == 200 and b.status == 200 and got1.startswith('1|') and got2 == '' and c.status == 200
                    and letter('after-2').startswith('1|'), '%s %s %r %r %.2f' % (a, b, got1, got2, first_took))
        # (run by a signed-in user's call, a task still runs for nobody)
        with open(os.path.join(queue, 'last-run'), 'w') as f:
            f.write(str(int(time.time()) - 120))
        a = call('orderMine', 'after-3', who=ada, page='/after.lc')
        got = letter('after-3')
        parts = got.split('|') if isinstance(got, str) else []
        results.add('queue: a task a signed-in user\'s call runs after its answer runs for nobody, and the answer is the call\'s',
                    a.status == 200 and re.match(r'^[a-f][0-9a-f]{23}\Z', str(value(a))) is not None
                    and len(parts) == 5 and parts[1] == 'ada' and parts[2] == '', '%s %r' % (a, got))

        # at most queueMost wait
        tries = [call('addTask', 'sendLetter', 'm%d' % i, page='/most.lc') for i in range(4)]
        results.add('queue: no more tasks wait than the queueMost option says',
                    [t.status for t in tries] == [200, 200, 200, 500]
                    and 'the queue holds as many tasks as it may' in '\n'.join(lines), str([t.status for t in tries]))

        st = value(call('queueStatus'))
        results.add('queue: when all has run, nothing is left running or held',
                    isinstance(st, dict) and st.get('running') == 0 and st.get('due') == 0 and in_part('held') == []
                    and in_part('running') == [], str(st))
    finally:
        httpd.shutdown()
        httpd.server_close()


ADMIN_HANDLERS = """
command addUser pName, pPassword, pRoles, pEmail
   remoteUserAdd pName, pPassword, pRoles
   if the result is not empty then return the result
   if pEmail is not empty then remoteUserSetEmail pName, pEmail
   return the result
end addUser

function info pName
   return remoteUserInfo(pName)
end info

function userNames
   return remoteUserNames()
end userNames

command boom
   throw "a check of the errors screen"
end boom

command addTask pHandler, pData
   remoteQueueAdd pHandler, pData
   return the result
end addTask

command refuses pWhat, pTask
   remoteFail "bad_address", "There is no such address:" && pWhat
end refuses

command sendLetter pWhat, pTask
   remoteStorePut "letters", pWhat, "sent"
end sendLetter

function letter pKey
   return remoteStoreGet("letters", pKey)
end letter

function twoStepOn pName
   local tKey
   put remoteUserTwoStepBegin(pName) into tKey
   return remoteUserTwoStepConfirm(pName, remoteTwoStepCode(tKey["secret"]))
end twoStepOn

function keyFor pName
   local tKey
   put remoteUserApiKeyMake(pName, "a check") into tKey
   return tKey["key"]
end keyFor

function teamFor pLabel, pName
   return remoteTeamMake(pLabel, pName)
end teamFor
"""

ADMIN_EXPOSED = 'remoteExpose "addUser,info,userNames,boom,addTask,letter,twoStepOn,keyFor,teamFor"\n'

ADMIN_OPTIONS = """remoteSetOption "rateLimit", "0"
remoteSetOption "clientAddressHeader", "X-Forwarded-For"
remoteSetOption "logFile", "%(log)s"
remoteSetOption "auditFile", "%(audit)s"
remoteSetOption "mailFrom", "no-reply@example.org"
remoteSetOption "mailFile", "%(mail)s"
"""

# Plays a list of screens with the web player's own rules (argv[2], a
# JSON file of [screen, kinds shown or null] pairs): a line for each,
# empty when it would be shown.
ADMIN_SCREENS_JS = """
const B = require(require('path').resolve(process.argv[1]));
const pairs = JSON.parse(require('fs').readFileSync(process.argv[2], 'utf8'));
for (const [screen, shown] of pairs) console.log(JSON.stringify(B.problem(screen, shown || undefined)));
"""


def check_admin(engine, work, results, repo, node=None):
    """The admin screens (remoteAdmin): who may see them, and each of
    them doing what it says, against a deployment of its own."""
    top = os.path.join(work, 'admin')
    app = os.path.join(top, 'app')
    out = os.path.join(top, 'deployment')
    script = remote_kit.new(app, None, repo)
    with open(script, 'a', encoding='utf-8', newline='\n') as f:
        f.write(ADMIN_HANDLERS)
    with open(os.path.join(app, 'site', 'remote.lc'), encoding='utf-8') as f:
        page = f.read()
    errors, _ = remote_kit.deploy(app, out, repo)
    results.add('admin: an application with the admin screens deploys', not errors, str(errors))
    if errors:
        return
    private = os.path.join(out, 'private')
    log = os.path.join(private, 'state', 'remote.log').replace('\\', '/')
    audit = os.path.join(private, 'state', 'audit.txt').replace('\\', '/')
    mail = os.path.join(private, 'state', 'mail.txt').replace('\\', '/')
    options = ADMIN_OPTIONS % {'log': log, 'audit': audit, 'mail': mail}
    pages = {
        'admin.lc': ADMIN_EXPOSED + options + 'remoteAdmin\n',
        'plain.lc': ADMIN_EXPOSED + options,
        'clash1.lc': ADMIN_EXPOSED + 'remoteExpose "remoteAdminUsers", "signedIn"\nremoteAdmin\n',
        'clash2.lc': ADMIN_EXPOSED + 'remoteAdmin\nremoteExpose "remoteAdminUsers", "signedIn"\n',
        'badrole.lc': ADMIN_EXPOSED + 'remoteAdmin "signedIn"\n',
        'nolog.lc': ADMIN_EXPOSED + 'remoteSetOption "rateLimit", "0"\nremoteSetOption "clientAddressHeader", "X-Forwarded-For"\n'
                    'remoteAdmin "role:boss"\n',
    }
    for name, extra in pages.items():
        with open(os.path.join(out, 'site', name), 'w', encoding='utf-8', newline='\n') as f:
            f.write(page.replace('remoteServe\n', extra + 'remoteServe\n'))
    runner = os.path.join(private, 'queue.lc')
    with open(runner, 'w', encoding='utf-8', newline='\n') as f:
        f.write(QUEUE_PAGE % '')
    env = dict((k, v) for k, v in os.environ.items()
               if k not in ('GATEWAY_INTERFACE', 'REQUEST_METHOD', 'DOCUMENT_ROOT', 'PATH_TRANSLATED', 'SCRIPT_FILENAME'))

    def run_queue():
        done = subprocess.run([engine, 'queue.lc'], cwd=private, env=env, stdout=subprocess.PIPE,
                              stderr=subprocess.PIPE, timeout=180)
        return done.stdout.decode('utf-8', 'replace')

    def read(path):
        try:
            with open(path, encoding='utf-8', errors='replace') as f:
                return f.read()
        except OSError:
            return ''

    lines = []
    httpd = remote_kit.server(out, engine, 0, log=lines.append)
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    port = httpd.server_address[1]
    seen = []
    try:
        def call(name, *params, **kw):
            who = kw.get('who') or {}
            return send(port, path=kw.get('page', '/admin.lc'), call=name, params=list(params),
                        cookie=who.get('cookie'), token=who.get('csrf'),
                        headers={'X-Forwarded-For': kw.get('address', '198.51.100.7')})

        def screen(a, shown=None):
            """The screen an answer carries (kept for the player's check),
            or a dict that says what came instead."""
            s = (a.json or {}).get('result') if a.status == 200 else None
            if isinstance(s, dict):
                # (the player knows its controls by their names in lower case)
                seen.append((s, dict((k.lower(), v) for k, v in shown.items()) if shown else None))
                return s
            return {'status': a.status, 'body': str(a)[:300]}

        def kinds(s):
            return dict((c.get('name'), c.get('type')) for c in s.get('controls') or [] if isinstance(c, dict))

        def control(s, name):
            for c in s.get('controls') or []:
                if isinstance(c, dict) and c.get('name') == name:
                    return c
            return {}

        def text_of(s, name):
            return control(s, name).get('text') or ''

        def rows(s, name):
            return control(s, name).get('rows') or []

        def signed_in(a, before=None):
            cookie = session_cookie(a)[0] or (before or {}).get('cookie')
            return {'cookie': cookie, 'csrf': (a.json or {}).get('csrf') or (before or {}).get('csrf')}

        for name, password, roles, email in (('ann', 'ann-runs-it-1', 'admin', ''), ('bob', 'bob-writes-2', '', ''),
                                             ('carol', 'carol-reads-3', 'reader', 'carol@example.org'),
                                             ('dan', 'dan-leaves-4', '', ''), ('eve', 'eve-counts-5', '2026', '')):
            call('addUser', name, password, roles, email)
        added = (call('userNames').json or {}).get('result') or ''
        results.add('admin: five users to look after', sorted(added.split('\n')) == ['ann', 'bob', 'carol', 'dan', 'eve'], repr(added))

        a = call('remoteAdminHome', page='/plain.lc')
        refused(results, 'admin: without remoteAdmin there are no admin calls', a, 404, 'no_such_call')

        a = call('remoteAdminHome')
        s = screen(a)
        results.add('admin: to nobody signed in, the first screen is a screen to sign in on, and only that',
                    s.get('title') == 'Sign in' and kinds(s) == {'top': 'heading', 'why': 'label', 'name': 'field',
                                                                'password': 'password', 'code': 'field', 'signIn': 'button'}
                    and control(s, 'signIn').get('send') == ['name', 'password', 'code'], str(a))
        others = [call(n).status for n in ('remoteAdminUsers', 'remoteAdminQueue', 'remoteAdminErrors', 'remoteAdminRequests',
                                           'remoteAdminUser', 'remoteAdminRemove', 'remoteAdminTaskForget', 'remoteAdminSignOut')]
        results.add('admin: every other admin call asks nobody to sign in first', others == [401] * 8, str(others))

        b = send(port, path='/admin.lc', call='signIn', params=['bob', 'bob-writes-2'], headers={'X-Forwarded-For': '198.51.100.8'})
        bob = signed_in(b)
        a = call('remoteAdminUsers', {}, who=bob)
        c = call('remoteAdminHome', who=bob)
        refused(results, 'admin: a user without the role is refused an admin call', a, 403, 'forbidden')
        results.add('admin: and is shown the screen to sign in on', screen(c).get('title') == 'Sign in', str(c))

        same = 'That name and password do not match, or that user may not run this server.'
        wrong = [call('remoteAdminSignIn', {'name': n, 'password': p}, address='198.51.100.%d' % (20 + i))
                 for i, (n, p) in enumerate((('ann', 'not-her-password'), ('bob', 'bob-writes-2'), ('nobody', 'x'),
                                             ('ann', {'a': 1}), (['ann'], 'ann-runs-it-1')))]
        results.add('admin: a wrong password, a user without the role, no such user and values that are not text '
                    'have the one answer, and sign nobody in',
                    all(w.status == 200 and screen(w, {'name': 'field', 'password': 'password'}) == {'screens': 1, 'message': same}
                        and session_cookie(w)[0] is None for w in wrong),
                    ' / '.join(str(w) for w in wrong))
        a = call('remoteAdminSignIn', {'name': ' ANN ', 'password': 'ann-runs-it-1'}, address='198.51.100.30')
        ann = signed_in(a)
        s = screen(a)
        results.add('admin: the admin signs in on it and is shown the first screen',
                    s.get('title') == 'Administration' and s.get('message') == 'Signed in as ann.'
                    and text_of(s, 'users') == 'Users: 5, 0 of them disabled.'
                    and text_of(s, 'queue').startswith('The queue: 0 due, 0 waiting for their time, 0 running, 0 given up.')
                    and text_of(s, 'log') == 'Errors are written to %s.' % log
                    and [c.get('call') for c in s.get('controls') if c.get('type') == 'button']
                    == ['remoteAdminUsers', 'remoteAdminQueue', 'remoteAdminErrors', 'remoteAdminRequests', 'remoteAdminTwoStep',
                        'remoteAdminSignOut']
                    and ann['cookie'] and ann['csrf'], str(a))
        a = call('remoteAdminUsers', {}, who={'cookie': ann['cookie']})
        refused(results, 'admin: an admin call without the session\'s token is refused', a, 403, 'csrf')

        # users
        a = call('remoteAdminUsers', {}, who=ann)
        s = screen(a)
        table = rows(s, 'users')
        results.add('admin: the users screen lists every user, by name, with roles, email and state',
                    [r[0] for r in table] == ['ann', 'bob', 'carol', 'dan', 'eve']
                    and table[2] == ['carol', 'reader', 'carol@example.org', 'can sign in']
                    and control(s, 'users').get('columns') == ['Name', 'Roles', 'Email', 'State'], str(a))
        results.add('admin: a cell of digits goes as text, never as a number',
                    table[4:5] == [['eve', '2026', '', 'can sign in']] and b'"2026"' in a.body, str(a)[:400])
        a = call('remoteAdminUsers', {'find': 'a'}, who=ann)
        s = screen(a, {'find': 'field', 'users': 'table'})
        results.add('admin: and finds the names with a text in them',
                    [r[0] for r in rows(s, 'users')] == ['ann', 'carol', 'dan'] and control(s, 'find').get('value') == 'a', str(a))
        a = call('remoteAdminUsers', {'find': 'zz'}, who=ann)
        s = screen(a)
        results.add('admin: and says so when none has it', rows(s, 'users') == [] and s.get('message') == 'No user has that in their name.',
                    str(a))
        a = call('remoteAdminUser', {'find': 'a', 'users': 2}, who=ann)
        s = screen(a)
        results.add('admin: a user is opened by the row chosen, among the names found',
                    s.get('title') == 'User: carol' and control(s, 'user').get('value') == 'carol'
                    and control(s, 'user').get('choices') == ['carol'] and text_of(s, 'mail') == 'Email: carol@example.org (not confirmed)'
                    and control(s, 'roles').get('value') == 'reader' and 'sendReset' in kinds(s), str(a))
        a = call('remoteAdminUser', {'find': '', 'users': 9}, who=ann)
        b = call('remoteAdminUser', {'user': 'nobody'}, who=ann)
        results.add('admin: a row there is not, or a user there is not, is said so',
                    screen(a) == {'screens': 1, 'message': 'Choose a user in the table first.'}
                    and screen(b) == {'screens': 1, 'message': 'There is no user nobody.'}, '%s / %s' % (a, b))

        # changes to a user
        a = call('remoteAdminSetRoles', {'user': 'bob', 'roles': 'editor, writer'}, who=ann)
        s = screen(a)
        bob_info = (call('info', 'bob').json or {}).get('result') or {}
        results.add('admin: roles are saved', s.get('title') == 'User: bob' and s.get('message') == 'The roles are saved.'
                    and bob_info.get('roles') == 'editor,writer', '%s / %s' % (a, bob_info))
        a = call('remoteAdminSetRoles', {'user': 'bob', 'roles': 'a b!'}, who=ann)
        results.add('admin: roles that are not names are refused, and nothing changes',
                    (screen(a).get('message') or '').startswith('A role is a name of letters')
                    and ((call('info', 'bob').json or {}).get('result') or {}).get('roles') == 'editor,writer', str(a))
        mine = [call('remoteAdminSetRoles', {'user': 'ann', 'roles': 'editor'}, who=ann),
                call('remoteAdminDisable', {'user': 'Ann'}, who=ann),
                call('remoteAdminRemove', {'user': 'ann', 'sure': True}, who=ann)]
        ann_info = (call('info', 'ann').json or {}).get('result') or {}
        results.add('admin: an admin cannot take their own role away, disable or remove themselves',
                    [screen(m).get('message') for m in mine] == ['You cannot take your own admin role away here.',
                                                                 'You cannot disable yourself here.', 'You cannot remove yourself here.']
                    and ann_info.get('roles') == 'admin' and ann_info.get('disabled') is not True, ' / '.join(map(str, mine)))
        a = call('remoteAdminSetRoles', {'user': 'ann', 'roles': 'admin,editor'}, who=ann)
        results.add('admin: but may give themselves another', screen(a).get('message') == 'The roles are saved.', str(a))

        a = call('remoteAdminDisable', {'user': 'bob'}, who=ann)
        s = screen(a)
        after = call('whoAmI', who=bob)
        again = send(port, path='/admin.lc', call='signIn', params=['bob', 'bob-writes-2'], headers={'X-Forwarded-For': '198.51.100.9'})
        results.add('admin: a user disabled is signed out everywhere and cannot sign in',
                    s.get('message') == 'bob is disabled, and signed out everywhere.' and text_of(s, 'state') == 'Disabled: cannot sign in.'
                    and 'enable' in kinds(s) and 'disable' not in kinds(s) and after.status == 401 and again.status != 200,
                    '%s / %s / %s' % (a, after, again))
        a = call('remoteAdminEnable', {'user': 'bob'}, who=ann)
        again = send(port, path='/admin.lc', call='signIn', params=['bob', 'bob-writes-2'], headers={'X-Forwarded-For': '198.51.100.10'})
        bob = signed_in(again)
        results.add('admin: and enabled can sign in again', screen(a).get('message') == 'bob can sign in again.' and again.status == 200,
                    '%s / %s' % (a, again))
        a = call('remoteAdminUserSignOut', {'user': 'bob'}, who=ann)
        after = call('whoAmI', who=bob)
        results.add('admin: a user is signed out everywhere', screen(a).get('message') == 'bob is signed out everywhere.'
                    and after.status == 401, '%s / %s' % (a, after))
        a = call('remoteAdminUserSignOut', {'user': 'ann'}, who=ann)
        ann = signed_in(a, ann)
        b = call('remoteAdminHome', who=ann)
        results.add('admin: an admin who signs themselves out everywhere stays signed in here',
                    screen(a).get('message') == 'ann is signed out everywhere.' and screen(b).get('title') == 'Administration',
                    '%s / %s' % (a, b))

        a = call('remoteAdminSendReset', {'user': 'carol'}, who=ann)
        letters = read(mail)
        b = call('remoteAdminSendReset', {'user': 'dan'}, who=ann)
        results.add('admin: a reset code is mailed to a user with an address, and not to one without',
                    screen(a).get('message') == 'A reset code was mailed to carol@example.org.' and 'carol@example.org' in letters
                    and screen(b).get('message') == 'dan has no email address.', '%s / %s / %r' % (a, b, letters[:200]))

        a = call('remoteAdminRemove', {'user': 'dan', 'sure': False}, who=ann)
        still = (call('info', 'dan').json or {}).get('result')
        b = call('remoteAdminRemove', {'user': 'dan', 'sure': True}, who=ann)
        s = screen(b)
        gone = (call('info', 'dan').json or {}).get('result')
        results.add('admin: a user is removed only when the box that says so is ticked',
                    screen(a, {'user': 'radio', 'sure': 'checkbox'}) == {'screens': 1, 'errors': {'sure': 'Tick this to remove the user.'}}
                    and isinstance(still, dict) and s.get('title') == 'Users' and s.get('message') == 'dan is removed.'
                    and gone in ('', None), '%s / %s / %r' % (a, b, gone))
        a = call('remoteAdminDisable', {'user': 'dan'}, who=ann)
        results.add('admin: a change to a user there is not is said so', screen(a) == {'screens': 1, 'message': 'There is no user dan.'},
                    str(a))

        # two-step sign-in, the admin's own and another's
        a = call('remoteAdminTwoStep', {}, who=ann)
        s = screen(a)
        results.add('admin: the two-step screen says it is off, and offers to turn it on',
                    s.get('title') == 'Two-step sign-in' and text_of(s, 'state').startswith('Two-step sign-in is off')
                    and control(s, 'begin').get('call') == 'remoteAdminTwoStepBegin', str(a))
        a = call('remoteAdminTwoStepBegin', {}, who=ann)
        s = screen(a)
        key = text_of(s, 'key')[len('Key: '):].replace(' ', '')
        results.add('admin: turning it on shows a key, in fours, and its link',
                    re.match(r'^Key: ([A-Z2-7]{4} ){7}[A-Z2-7]{4}\Z', text_of(s, 'key')) is not None
                    and text_of(s, 'link').startswith('otpauth://totp/Beyond%20Remote:ann?secret=' + key + '&')
                    and kinds(s).get('code') == 'field' and control(s, 'confirm').get('send') == ['code'], str(a))
        steady_step()
        a = call('remoteAdminTwoStepConfirm', {'code': str((int(totp(key or 'AAAA')) + 500000) % 1000000).zfill(6)}, who=ann)
        b = call('remoteAdminTwoStepConfirm', {'code': totp(key or 'AAAA')}, who=ann)
        s = screen(b, {'code': 'field'})
        codes = (control(s, 'codes').get('value') or '').split('\n')
        results.add('admin: a wrong code turns nothing on; the right one shows the ten recovery codes, once',
                    (screen(a).get('message') or '').startswith('That code is not right')
                    and s.get('title') == 'Recovery codes' and s.get('message') == 'Two-step sign-in is on.'
                    and len(set(codes)) == 10 and kinds(s).get('codes') == 'area', '%s / %s' % (a, b))
        a = call('remoteAdminSignIn', {'name': 'ann', 'password': 'ann-runs-it-1'}, address='198.51.100.31')
        b = call('remoteAdminSignIn', {'name': 'ann', 'password': 'ann-runs-it-1', 'code': totp(key or 'AAAA', steps=1)},
                 address='198.51.100.32')
        results.add('admin: then the sign-in screen wants the code as well as the password',
                    screen(a) == {'screens': 1, 'message': 'Enter the code your authenticator app shows now, or a recovery code.'}
                    and session_cookie(a)[0] is None and screen(b).get('title') == 'Administration'
                    and session_cookie(b)[0] is not None, '%s / %s' % (a, b))
        a = call('remoteAdminUser', {'user': 'ann'}, who=ann)
        s = screen(a)
        b = call('remoteAdminUserTwoStepOff', {'user': 'ann'}, who=ann)
        results.add('admin: the user screen says it is on, and an admin cannot turn their own off there',
                    text_of(s, 'twoStep') == 'Two-step sign-in is on; 10 recovery codes left.' and 'twoStepOff' in kinds(s)
                    and screen(b).get('message') == 'Turn your own two-step sign-in off on its own screen, with a code.'
                    and ((call('info', 'ann').json or {}).get('result') or {}).get('twoStep') is True, '%s / %s' % (a, b))
        si = control(s, 'signIns')
        results.add('admin: the user screen lists where the user is signed in',
                    si.get('type') == 'table' and si.get('columns') == ['Since', 'Last used', 'From', 'Program']
                    and any(isinstance(r, list) and len(r) == 4 and r[2] == '198.51.100.32' for r in si.get('rows') or []),
                    str(si)[:600])
        on = (call('twoStepOn', 'carol').json or {}).get('result') or ''
        a = call('remoteAdminUser', {'user': 'carol'}, who=ann)
        b = call('remoteAdminUserTwoStepOff', {'user': 'carol'}, who=ann)
        s = screen(b)
        results.add('admin: an admin turns another user\'s two-step sign-in off (a lost phone)',
                    len(on.split('\n')) == 10 and text_of(screen(a), 'twoStep').startswith('Two-step sign-in is on;')
                    and s.get('message') == 'Two-step sign-in is off for carol: their password alone signs them in.'
                    and text_of(s, 'twoStep') == 'Two-step sign-in is off.' and 'twoStepOff' not in kinds(s)
                    and 'twoStep' not in ((call('info', 'carol').json or {}).get('result') or {}), '%s / %s' % (a, b))
        a = call('remoteAdminTwoStep', {}, who=ann)
        b = call('remoteAdminTwoStepCodes', {'code': 'nonsense'}, who=ann)
        c = call('remoteAdminTwoStepCodes', {'code': codes[0]}, who=ann)
        s = screen(c)
        fresh = (control(s, 'codes').get('value') or '').split('\n')
        results.add('admin: new recovery codes need a code, and end the ones before them',
                    text_of(screen(a), 'state').startswith('Two-step sign-in is on') and 'turnOff' in kinds(screen(a))
                    and screen(b).get('message') == 'That code is not right.' and len(set(fresh)) == 10
                    and not set(fresh) & set(codes)
                    and s.get('message') == 'These are new recovery codes: the ones before them no longer work.',
                    '%s / %s / %s' % (a, b, c))
        a = call('remoteAdminTwoStepOff', {'code': codes[1]}, who=ann)
        b = call('remoteAdminTwoStepOff', {'code': fresh[0]}, who=ann)
        c = call('remoteAdminSignIn', {'name': 'ann', 'password': 'ann-runs-it-1'}, address='198.51.100.33')
        results.add('admin: turning it off needs a code too; then the password alone signs in again',
                    screen(a).get('message') == 'That code is not right.'
                    and screen(b).get('message') == 'Two-step sign-in is off.'
                    and text_of(screen(b), 'state').startswith('Two-step sign-in is off')
                    and screen(c).get('title') == 'Administration', '%s / %s / %s' % (a, b, c))

        # keys for programs
        a = call('remoteAdminUser', {'user': 'carol'}, who=ann)
        k = (call('keyFor', 'carol').json or {}).get('result') or ''
        b = call('remoteAdminUser', {'user': 'carol'}, who=ann)
        before = send(port, path='/admin.lc', call='whoAmI', headers={'X-Beyond-Token': k, 'X-Forwarded-For': '198.51.100.7'})
        c = call('remoteAdminUserKeysEnd', {'user': 'carol'}, who=ann)
        after = send(port, path='/admin.lc', call='whoAmI', headers={'X-Beyond-Token': k, 'X-Forwarded-For': '198.51.100.7'})
        results.add('admin: a user\'s screen counts their keys for programs, and ends them all',
                    text_of(screen(a), 'keys') == '0 keys for programs.' and 'keysEnd' not in kinds(screen(a))
                    and text_of(screen(b), 'keys') == '1 key for programs.' and 'keysEnd' in kinds(screen(b))
                    and before.status == 200 and screen(c).get('message') == 'Every key for programs of carol is ended.'
                    and text_of(screen(c), 'keys') == '0 keys for programs.' and after.status == 401,
                    ' / '.join(map(str, (a, b, before, c, after))))
        a = call('remoteAdminUser', {'user': 'carol'}, who=ann)
        call('teamFor', 'Carol\'s Club', 'carol')
        b = call('remoteAdminUser', {'user': 'carol'}, who=ann)
        results.add('admin: a user\'s screen lists their teams', text_of(screen(a), 'teams') == 'In no team.'
                    and control(screen(b), 'teams').get('columns') == ['Team', 'Role']
                    and rows(screen(b), 'teams') == [["Carol's Club", 'owner']], '%s / %s' % (a, b))

        # the queue
        t1 = (call('addTask', 'refuses', 'no\twhere\x07').json or {}).get('result')
        t2 = (call('addTask', 'sendLetter', 'later').json or {}).get('result')
        a = call('remoteAdminQueue', {}, who=ann)
        s = screen(a)
        waiting = rows(s, 'waiting')
        results.add('admin: the queue screen lists the tasks waiting',
                    (text_of(s, 'status') or '').startswith('2 due,') and [r[1] for r in waiting] == ['refuses', 'sendLetter']
                    and rows(s, 'failed') == [], str(a))
        said = run_queue()
        a = call('remoteAdminQueue', {}, who=ann)
        s = screen(a)
        failed = rows(s, 'failed')
        results.add('admin: and the tasks given up, with their errors, a line of plain text in each cell',
                    said.startswith('RESULT[1 done, 0 to try again, 1 given up]') and len(failed) == 1 and failed[0][1:]
                    == ['refuses', '1', 'bad_address: There is no such address: no where '] and rows(s, 'waiting') == [],
                    '%r %s' % (said, a))
        a = call('remoteAdminTask', {'failed': 1}, who=ann)
        s = screen(a)
        results.add('admin: a task given up is opened by its row',
                    s.get('title') == 'A task of the queue' and control(s, 'task').get('value') == t1
                    and text_of(s, 'handler') == 'Handler: refuses' and 'retry' in kinds(s) and 'forget' in kinds(s)
                    and text_of(s, 'error') == 'Its last try: bad_address: There is no such address: no\twhere\x07', repr(s))
        a = call('remoteAdminTaskRetry', {'task': t1}, who=ann)
        s = screen(a)
        b = call('remoteAdminTaskRetry', {'task': t1}, who=ann)
        results.add('admin: a task given up is tried again, once',
                    s.get('message') == 'The task is back in the queue, due now.' and [r[1] for r in rows(s, 'waiting')] == ['refuses']
                    and screen(b).get('message') == 'That task is no longer given up.', '%s / %s' % (a, b))
        a = call('remoteAdminTask', {'task': t1}, who=ann)
        s = screen(a)
        b = call('remoteAdminTaskForget', {'task': t1}, who=ann)
        c = call('remoteAdminTaskForget', {'task': t1, 'sure': True}, who=ann)
        d = call('remoteAdminTaskForget', {'task': t1, 'sure': True}, who=ann)
        e = call('remoteAdminTask', {'task': 'f' * 24}, who=ann)
        results.add('admin: a task waiting is forgotten only when the box that says so is ticked; then it is gone',
                    'retry' not in kinds(s) and (text_of(s, 'state') or '').startswith('Due ')
                    and screen(b, kinds(s)) == {'screens': 1, 'errors': {'sure': 'Tick this to forget the task.'}}
                    and screen(c).get('message') == 'The task is forgotten.' and rows(screen(c), 'waiting') == []
                    and screen(d).get('message') == 'That task is no longer in the queue, or is running.'
                    and screen(e).get('message') == 'That task is no longer in the queue.', ' / '.join(map(str, (a, b, c, d, e))))

        # the log
        a = call('boom')
        ref = ((a.json or {}).get('error') or {}).get('ref') or ''
        b = call('remoteAdminErrors', {'ref': ref}, who=ann)
        s = screen(b)
        found = control(s, 'found').get('value') or ''
        table = rows(s, 'lines')
        results.add('admin: the errors screen finds what the log says of a reference a user was given',
                    a.status == 500 and re.match(r'^[0-9a-f]{12}\Z', ref) is not None and ref in found
                    and 'a check of the errors screen' in found and 'boom' in found, '%s / %s' % (a, b))
        results.add('admin: and lists the lines of the log, the newest first',
                    len(table) >= 2 and table[0][0] == ref and table[0][2] == 'boom'
                    and 'a check of the errors screen' in table[0][3] and re.match(r'^[A-Z][a-z]{2}, ', table[0][1]) is not None,
                    str(table[:2]))
        b = call('remoteAdminErrors', {'ref': '0123456789ab'}, who=ann)
        results.add('admin: a reference that is not there is said so beside the field',
                    (screen(b).get('errors') or {}).get('ref') == 'Nothing in the end of the log has that reference.', str(b))
        log_text = read(log)
        results.add('admin: what an admin changed is in the log, with the admin\'s name',
                    all(x in log_text for x in ('admin ann: set the roles of bob to editor,writer', 'admin ann: disabled bob',
                                                 'admin ann: enabled bob', 'admin ann: signed bob out everywhere',
                                                 'admin ann: mailed a reset code to carol', 'admin ann: removed dan',
                                                 'admin ann: put task %s back in the queue' % t1, 'admin ann: forgot task %s' % t1,
                                                 'admin ann: turned two-step sign-in on', 'admin ann: made new recovery codes',
                                                 'admin ann: turned two-step sign-in off for carol',
                                                 'admin ann: turned two-step sign-in off',
                                                 'admin ann: ended every key for programs of carol')),
                    log_text[-1500:])

        # the requests
        a = call('remoteAdminRequests', {}, who=ann)
        s = screen(a)
        table = rows(s, 'requests')
        results.add('admin: the requests screen lists the auditFile\'s lines, the newest first',
                    len(table) >= 10 and table[0][2] == 'remoteAdminErrors' and table[0][3] == 'ann' and table[0][1] == '198.51.100.7'
                    and any(r[2] == 'remoteAdminSignIn' and r[3] == '-' for r in table)
                    and control(s, 'requests').get('columns') == ['When', 'Address', 'Call', 'User', 'Status', 'ms'], str(table[:3]))
        # as the engine writes both files on macOS (a carriage return
        # ends each line) and on Windows (a return and a line feed):
        # found by the macOS run, where every line ran into the next
        ends = []
        for end in (b'\r', b'\r\n'):
            for name in (log, audit):
                with open(name, 'rb') as f:
                    data = f.read().replace(b'\r\n', b'\n').replace(b'\r', b'\n')
                with open(name, 'wb') as f:
                    f.write(data.replace(b'\n', end))
            b = call('remoteAdminErrors', {'ref': ref}, who=ann)
            c = call('remoteAdminRequests', {}, who=ann)
            found = control(screen(b), 'found').get('value') or ''
            ends.append([len(found.strip().split('\n')), [r[0] for r in rows(screen(b), 'lines')][:1],
                         len(rows(screen(c), 'requests')), [r[2] for r in rows(screen(c), 'requests')][:1],
                         all('\r' not in x for r in rows(screen(c), 'requests') for x in r)])
        results.add('admin: the screens read the log and the auditFile whatever ends their lines',
                    all(e[0] == 1 and e[1] == [ref] and e[2] >= 10 and e[3] == ['remoteAdminErrors'] and e[4] for e in ends), str(ends))

        # sign-in tries (counted in windows of five minutes), sign out
        clear_of_window_end(300, 60)
        tries = [call('remoteAdminSignIn', {'name': 'ann', 'password': 'wrong'}, address='198.51.100.40').status for _ in range(6)]
        other = call('remoteAdminSignIn', {'name': 'carol', 'password': 'carol-reads-3'}, address='198.51.100.41')
        results.add('admin: the sixth try at the sign-in screen in five minutes from one address is refused',
                    tries == [200] * 5 + [429] and other.status == 200, '%s %s' % (tries, other))
        a = call('remoteAdminSignOut', {}, who=ann)
        b = call('remoteAdminUsers', {}, who=ann)
        results.add('admin: signing out leaves the screen to sign in on, and the session ends',
                    screen(a).get('title') == 'Sign in' and screen(a).get('message') == 'Signed out.' and b.status == 401,
                    '%s / %s' % (a, b))

        # pages that cannot have them
        clash = [send(port, path='/%s.lc' % n, call='remoteAdminHome') for n in ('clash1', 'clash2', 'badrole')]
        # (the try-out server logs what the engine wrote to stderr once
        # it has answered)
        for _ in range(50):
            text = '\n'.join(lines)
            if 'role:admin), not signedIn' in text:
                break
            time.sleep(0.1)
        results.add('admin: an application that exposes an admin call\'s name cannot turn the admin screens on, nor the other way',
                    all(c.status == 200 and c.body == b'' for c in clash)
                    and 'remoteAdmin: the application exposes remoteAdminUsers' in text
                    and 'remoteExpose: remoteAdminUsers is a call of the admin screens (remoteAdmin)' in text
                    and 'remoteAdmin: the access is role: and a role\'s name' in text, ' / '.join(map(str, clash)) + text[-600:])
        a = send(port, path='/nolog.lc', call='remoteAdminSignIn', params=[{'name': 'carol', 'password': 'carol-reads-3'}],
                 headers={'X-Forwarded-For': '198.51.100.50'})
        no_role = screen(a)
        call('addUser', 'fay', 'fay-is-boss-6', 'boss')
        a = send(port, path='/nolog.lc', call='remoteAdminSignIn', params=[{'name': 'fay', 'password': 'fay-is-boss-6'}],
                 headers={'X-Forwarded-For': '198.51.100.51'})
        fay = signed_in(a)
        b = send(port, path='/nolog.lc', call='remoteAdminErrors', params=[{}], cookie=fay['cookie'], token=fay['csrf'],
                 headers={'X-Forwarded-For': '198.51.100.51'})
        c = send(port, path='/nolog.lc', call='remoteAdminRequests', params=[], cookie=fay['cookie'], token=fay['csrf'],
                 headers={'X-Forwarded-For': '198.51.100.51'})
        results.add('admin: the role is the page\'s; without logFile and auditFile the screens say where to set them',
                    no_role.get('message') == same and screen(a).get('title') == 'Administration'
                    and 'logFile option is not set' in text_of(screen(a), 'log')
                    and 'set the logFile option' in text_of(screen(b), 'where') and 'set the auditFile option' in text_of(screen(c), 'where'),
                    '%s / %s / %s' % (a, b, c))

        if node:
            pairs = os.path.join(top, 'screens.json')
            with open(pairs, 'w', encoding='utf-8', newline='\n') as f:
                json.dump([[s_, sh] for s_, sh in seen], f)
            done = subprocess.run([node, '-e', ADMIN_SCREENS_JS, os.path.join(repo, 'tools', 'remote', 'client', 'beyond-screens.js'),
                                   pairs], stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=120)
            said = [json.loads(x) for x in done.stdout.decode('utf-8', 'replace').splitlines() if x.strip()]
            bad = [(i, w) for i, w in enumerate(said) if w]
            results.add('admin: the web player shows every screen the admin calls answered (%d)' % len(seen),
                        done.returncode == 0 and len(said) == len(seen) and not bad and len(seen) >= 40,
                        '%r %s' % (bad[:3], done.stderr.decode('utf-8', 'replace')[-300:]))
        else:
            results.skip('admin: the admin screens against the web player\'s rules (no node)')
    finally:
        httpd.shutdown()
        httpd.server_close()


QUIZ_TEXT = """What is the capital of France?
- Lyon
* Paris
- Nice

Which of these is a prime?
* 7
- 8
- 9

How much is a dozen
and a half?
- 12.50
* 18
- 007
"""


def check_quiz(engine, work, results, repo, node=None):
    """The classroom quiz sample (sample/quiz): the first to join is the
    teacher; students join with the class code; the questions go to them
    without their answers, the marks are worked out on the server, and a
    quiz is handed in once."""
    out = os.path.join(work, 'quiz')
    errors, warnings = remote_kit.deploy(os.path.join(repo, 'tools', 'remote', 'sample', 'quiz'), out, repo)
    results.add('quiz: the sample deploys, and passes the kit\'s check', not errors and not warnings
                and remote_kit.check(out) == ([], []), '%s %s' % (errors, warnings))
    if errors:
        return
    if time.time() % 3600 > 3400:
        time.sleep(3600 - time.time() % 3600 + 1)
    httpd = remote_kit.server(out, engine, 0, log=lambda line: None)
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    port = httpd.server_address[1]
    seen = []
    try:
        def call(name, *params, **kw):
            who = kw.get('who') or {}
            return send(port, call=name, params=list(params), cookie=who.get('cookie'), token=who.get('csrf'))

        def screen(a, shown=None):
            s = (a.json or {}).get('result') if a.status == 200 else None
            if isinstance(s, dict):
                # (the player knows its controls by their names in lower case)
                seen.append((s, dict((k.lower(), v) for k, v in shown.items()) if shown else None))
                return s
            return {'status': a.status, 'body': str(a)[:300]}

        def control(s, name):
            for c in s.get('controls') or []:
                if isinstance(c, dict) and c.get('name') == name:
                    return c
            return {}

        def kinds(s):
            return dict((c.get('name'), c.get('type')) for c in s.get('controls') or [] if isinstance(c, dict))

        def who(a, before=None):
            return {'cookie': session_cookie(a)[0] or (before or {}).get('cookie'),
                    'csrf': (a.json or {}).get('csrf') or (before or {}).get('csrf')}

        a = call('quizHome')
        s = screen(a)
        results.add('quiz: to nobody, a screen to sign in or join on, which says the first to join is the teacher',
                    s.get('title') == 'Class quiz' and kinds(s) == {'top': 'heading', 'name': 'field', 'password': 'password',
                                                                   'code': 'field', 'signIn': 'button', 'join': 'button'}
                    and 'the first to join is the teacher' in control(s, 'code').get('hint', ''), str(a))
        a = call('quizJoin', {'name': 'tess', 'password': 'tess-teaches-1', 'code': ''})
        tess = who(a)
        s = screen(a)
        results.add('quiz: the first to join is the teacher, with no code',
                    s.get('title') == 'Your quizzes' and 'There is no class code yet' in control(s, 'code').get('text', ''), str(a))
        a = call('quizJoin', {'name': 'ann', 'password': 'ann-learns-2', 'code': ''})
        results.add('quiz: nobody else joins before the teacher sets a code',
                    screen(a) == {'screens': 1, 'message': 'The teacher has not set a class code yet.'}, str(a))
        a = call('quizSetCode', {'newCode': 'a b'}, who=tess)
        b = call('quizSetCode', {'newCode': 'owl-42'}, who=tess)
        results.add('quiz: the teacher sets the class code (letters, digits and dashes)',
                    screen(a, {'newCode': 'field'}).get('errors', {}).get('newCode', '').startswith('A code is')
                    and control(screen(b), 'code').get('text') == 'The class code is owl-42.', '%s / %s' % (a, b))
        a = call('quizJoin', {'name': 'ann', 'password': 'ann-learns-2', 'code': 'owl-41'}, who=None)
        b = call('quizJoin', {'name': 'ann', 'password': 'ann-learns-2', 'code': 'owl-42'})
        ann = who(b)
        s = screen(b)
        results.add('quiz: a student joins with the code, and not without it',
                    screen(a, {'code': 'field'}) == {'screens': 1, 'errors': {'code': 'That is not the class code. Ask your teacher for it.'}}
                    and s.get('title') == 'Quizzes' and s.get('message') == 'There are no quizzes yet.', '%s / %s' % (a, b))
        b = call('quizJoin', {'name': 'bo', 'password': 'bo-learns-3', 'code': 'owl-42'})
        bo = who(b)

        teacher_calls = ('quizSetCode', 'quizNew', 'quizEdit', 'quizSave', 'quizRemove', 'quizMarks')
        codes = [call(n, {}, who=ann).status for n in teacher_calls]
        nobody = [call(n, {}).status for n in ('quizOpen', 'quizHandIn') + teacher_calls]
        results.add('quiz: the teacher\'s calls are refused to a student, and every call but the first three to nobody',
                    codes == [403] * 6 and nobody == [401] * 8, '%s %s' % (codes, nobody))

        a = call('quizSave', {'title': 'Capitals', 'questions': 'Where?\n* here\n* there\n'}, who=tess)
        b = call('quizSave', {'title': 'Capitals', 'questions': '- an answer first\nWhere?\n'}, who=tess)
        c = call('quizSave', {'title': '', 'questions': QUIZ_TEXT}, who=tess)
        results.add('quiz: a quiz that is not right is refused, and says why beside the box',
                    screen(a, {'title': 'field', 'questions': 'area'}).get('errors', {}).get('questions')
                    == 'Line 3: a question has one right answer.'
                    and screen(b, {'title': 'field', 'questions': 'area'}).get('errors', {}).get('questions')
                    == 'Line 1: an answer before its question.'
                    and screen(c, {'title': 'field', 'questions': 'area'}).get('errors', {}).get('title') == 'A title is 1 to 60 characters.',
                    '%s / %s / %s' % (a, b, c))
        a = call('quizSave', {'title': 'Capitals', 'questions': QUIZ_TEXT}, who=tess)
        b = call('quizHome', who=tess)
        results.add('quiz: the teacher saves a quiz, and it is listed',
                    screen(a).get('message') == 'Saved: 3 questions.' and control(screen(b), 'quizzes').get('rows') == [['Capitals', '3', '0']],
                    '%s / %s' % (a, b))

        a = call('quizHome', who=ann)
        b = call('quizOpen', {'quizzes': 1}, who=ann)
        s = screen(b)
        questions = [c for c in s.get('controls', []) if re.match(r'^q\d+\Z', c.get('name', ''))]
        results.add('quiz: a student opens it by its row, and is sent the questions and their answers',
                    control(screen(a), 'quizzes').get('rows') == [['Capitals', '3', '-']]
                    and [c.get('label') for c in questions] == ['1. What is the capital of France?', '2. Which of these is a prime?',
                                                                '3. How much is a dozen and a half?']
                    and [c.get('choices') for c in questions] == [['Lyon', 'Paris', 'Nice'], ['7', '8', '9'], ['12.50', '18', '007']],
                    '%s / %s' % (a, b))
        body = b.body.decode('utf-8', 'replace')
        results.add('quiz: but never which answer is right: no mark, no key, the same as any other choice',
                    '*' not in body and '"right"' not in body.lower() and 'text' not in [k for c in questions for k in c if k == 'right']
                    and all(not c.get('value') and sorted(c) == ['choices', 'label', 'name', 'type'] for c in questions)
                    and b'"12.50"' in b.body and b'"007"' in b.body, body[:400])

        a = call('quizHandIn', {'quiz': 'Capitals', 'q1': 'Paris', 'q2': '7'}, who=ann)
        results.add('quiz: a quiz with a question not answered is not handed in',
                    screen(a, kinds(s)) == {'screens': 1, 'errors': {'q3': 'Choose an answer.'}, 'message': 'Answer every question first.'},
                    str(a))
        a = call('quizHandIn', {'quiz': 'Capitals', 'q1': 'Paris', 'q2': '8', 'q3': '18'}, who=ann)
        s = screen(a)
        results.add('quiz: handed in, it is marked on the server, each question right or not',
                    control(s, 'mark').get('text') == 'You got 2 of 3.'
                    and [control(s, 'a%d' % i).get('text') for i in (1, 2, 3)] == ['1. Right.', '2. Not right.', '3. Right.'], str(a))
        a = call('quizHandIn', {'quiz': 'Capitals', 'q1': 'Paris', 'q2': '7', 'q3': '18'}, who=ann)
        b = call('quizOpen', {'quizzes': 1}, who=ann)
        c = call('quizHome', who=ann)
        results.add('quiz: and once: handed in again or opened again, it says the mark it has',
                    screen(a) == {'screens': 1, 'message': 'You handed Capitals in already: 2 of 3.'}
                    and screen(b) == screen(a) and control(screen(c), 'quizzes').get('rows') == [['Capitals', '3', '2 of 3']],
                    '%s / %s / %s' % (a, b, c))

        # two hand-ins at once: one mark
        answers = []
        def hand_in(choice):
            answers.append(call('quizHandIn', {'quiz': 'Capitals', 'q1': choice, 'q2': '7', 'q3': '18'}, who=bo))
        threads = [threading.Thread(target=hand_in, args=(c,)) for c in ('Paris', 'Lyon', 'Nice', 'Paris')]
        for t in threads:
            t.start()
        for t in threads:
            t.join()
        marked = [x for x in answers if control(screen(x), 'mark')]
        results.add('quiz: four hand-ins of one student at once are marked once',
                    len(answers) == 4 and len(marked) == 1
                    and sum(1 for x in answers if 'in already' in (screen(x).get('message') or '')) == 3, ' / '.join(map(str, answers)))

        a = call('quizMarks', who=tess)
        s = screen(a)
        rows = control(s, 'marks').get('rows') or []
        csv = control(s, 'csv').get('value') or ''
        results.add('quiz: the teacher reads every mark, and has them as lines for a spreadsheet',
                    sorted((r[0], r[1], r[2]) for r in rows) in ([('ann', 'Capitals', '2 of 3'), ('bo', 'Capitals', '3 of 3')],
                                                                 [('ann', 'Capitals', '2 of 3'), ('bo', 'Capitals', '2 of 3')])
                    and csv.startswith('Student,Quiz,Right,Of,Handed in\n') and '\nann,Capitals,2,3,' in csv, str(a))
        a = call('quizEdit', {'quizzes': 1}, who=tess)
        b = call('quizRemove', {'title': 'Capitals'}, who=tess)
        c = call('quizRemove', {'title': 'Capitals', 'sure': True}, who=tess)
        d = call('quizMarks', who=tess)
        results.add('quiz: a quiz is removed, with its marks, once the box that says so is ticked',
                    control(screen(a), 'questions').get('value') == QUIZ_TEXT
                    and screen(b, kinds(screen(a))) == {'screens': 1, 'errors': {'sure': 'Tick this to remove the quiz.'}}
                    and screen(c).get('message') == 'Capitals is removed.' and control(screen(d), 'marks').get('rows') in (None, [])
                    and screen(d).get('message') == 'Nobody has handed a quiz in yet.', ' / '.join(map(str, (a, b, c, d))))

        a = call('quizSignOut', who=ann)
        b = call('quizOpen', {'quizzes': 1}, who=ann)
        c = call('quizSignIn', {'name': 'ann', 'password': 'ann-learns-2'})
        results.add('quiz: signing out and in again', screen(a).get('message') == 'Signed out.' and b.status == 401
                    and screen(c).get('title') == 'Quizzes', '%s / %s / %s' % (a, b, c))
        # (ann's two joins that failed above were the first two tries)
        tries = [send(port, call='quizJoin', params=[{'name': 'x%d' % i, 'password': 'pw-long-enough', 'code': 'no'}]).status
                 for i in range(4)]
        results.add('quiz: the sixth try at joining in an hour from one address is refused (one that joins is no try)',
                    tries == [200] * 3 + [429], str(tries))

        if node:
            pairs = os.path.join(work, 'quiz-screens.json')
            with open(pairs, 'w', encoding='utf-8', newline='\n') as f:
                json.dump([[s_, sh] for s_, sh in seen], f)
            done = subprocess.run([node, '-e', ADMIN_SCREENS_JS, os.path.join(repo, 'tools', 'remote', 'client', 'beyond-screens.js'),
                                   pairs], stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=120)
            said = [json.loads(x) for x in done.stdout.decode('utf-8', 'replace').splitlines() if x.strip()]
            bad = [(i, w) for i, w in enumerate(said) if w]
            results.add('quiz: the web player shows every screen the quiz answered (%d)' % len(seen),
                        done.returncode == 0 and len(said) == len(seen) and not bad and len(seen) >= 25,
                        '%r %s' % (bad[:3], done.stderr.decode('utf-8', 'replace')[-300:]))
        else:
            results.skip('quiz: the quiz\'s screens against the web player\'s rules (no node)')
    finally:
        httpd.shutdown()
        httpd.server_close()


def check_scores(engine, work, results, repo):
    """The high scores sample (sample/scores): a score is taken only for a
    game the server saw start, from its player, once, and no higher than
    its time allows; a saved game is its player's alone."""
    out = os.path.join(work, 'scores')
    errors, warnings = remote_kit.deploy(os.path.join(repo, 'tools', 'remote', 'sample', 'scores'), out, repo)
    results.add('scores: the sample deploys, and passes the kit\'s check', not errors and not warnings
                and remote_kit.check(out) == ([], []), '%s %s' % (errors, warnings))
    if errors:
        return
    httpd = remote_kit.server(out, engine, 0, log=lambda line: None)
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    port = httpd.server_address[1]
    try:
        def call(name, *params, **kw):
            who = kw.get('who') or {}
            return send(port, call=name, params=list(params), cookie=who.get('cookie'), token=who.get('csrf'))

        def value(a):
            return (a.json or {}).get('result') if a.status == 200 else 'status %s %s' % (a.status, a.code)

        def player(name):
            a = call('signUp', name, name + '-plays-well')
            return {'cookie': session_cookie(a)[0], 'csrf': (a.json or {}).get('csrf')}

        ann, bob, cy = player('ann'), player('bob'), player('cy')
        a = call('startGame')
        refused(results, 'scores: nobody signed in starts no game', a, 401, 'sign_in')
        g1 = value(call('startGame', who=ann))
        time.sleep(2.2)
        too_high = call('endGame', g1, 40, who=ann)
        again = call('endGame', g1, 5, who=ann)
        results.add('scores: a score higher than the time since the game started allows is not taken (8 a second)',
                    too_high.status == 422 and too_high.code == 'not_taken', str(too_high))
        results.add('scores: and that game is over: it cannot be ended again with a lower one',
                    again.status == 422 and again.code == 'no_game', str(again))
        g2 = value(call('startGame', who=ann))
        time.sleep(2.2)
        a = call('endGame', g2, 15, who=ann)
        results.add('scores: a score the time allows is taken, with the best and the place',
                    value(a) == {'score': 15, 'best': 15, 'place': 1}, str(a))
        b = call('endGame', g2, 15, who=ann)
        g3 = value(call('startGame', who=bob))
        c = call('endGame', g3, 1, who=ann)
        d = call('endGame', 'no-such-game', 1, who=ann)
        results.add('scores: a game is ended once, by its own player, and only a game that was started',
                    b.code == 'no_game' and c.code == 'no_game' and d.code == 'no_game', '%s / %s / %s' % (b, c, d))
        e = call('endGame', g3, -1, who=bob)
        f = call('endGame', g3, 'lots', who=bob)
        results.add('scores: a score is a whole number of 0 or more', e.status == 422 and e.code == 'bad_params'
                    and f.status == 422 and f.code == 'bad_params', '%s / %s' % (e, f))
        time.sleep(1.2)
        g = call('endGame', g3, 9, who=bob)
        g4 = value(call('startGame', who=cy))
        time.sleep(2.2)
        h = call('endGame', g4, 15, who=cy)
        g5 = value(call('startGame', who=ann))
        time.sleep(1.2)
        i = call('endGame', g5, 3, who=ann)
        top = value(call('topScores'))
        results.add('scores: the table, highest first and of two the same the earlier first; a lower score keeps the best',
                    value(g) == {'score': 9, 'best': 9, 'place': 2} and value(h) == {'score': 15, 'best': 15, 'place': 2}
                    and value(i) == {'score': 3, 'best': 15, 'place': 1}
                    and [(t.get('name'), t.get('score')) for t in top] == [('ann', 15), ('cy', 15), ('bob', 9)]
                    and all(isinstance(t.get('when'), int) for t in top), '%s %s %s %r' % (g, h, i, top))

        # saved games
        s1 = call('saveGame', {'colour': 'seagreen', 'level': 3}, who=ann)
        s2 = call('saveGame', 'bob-was-here', who=bob)
        l1, l2, l3 = value(call('loadGame', who=ann)), value(call('loadGame', who=bob)), value(call('loadGame', who=cy))
        results.add('scores: a saved game is its player\'s alone, a text or a list',
                    value(s1) is True and value(s2) is True and l1 == {'colour': 'seagreen', 'level': 3}
                    and l2 == 'bob-was-here' and l3 == '', '%r %r %r' % (l1, l2, l3))
        big = call('saveGame', 'x' * 70000, who=ann)
        results.add('scores: a saved game is 64 KB at most', big.status == 422 and big.code == 'too_big'
                    and value(call('loadGame', who=ann)) == l1, str(big))
        a = call('loadGame')
        refused(results, 'scores: nobody signed in loads none', a, 401, 'sign_in')
    finally:
        httpd.shutdown()
        httpd.server_close()


class StandInService(http.server.ThreadingHTTPServer):
    """A stand-in for a model's service, answering POST /v1/messages as
    Anthropic's Messages API documentation says it answers (December
    2026): a message whose content is a list of blocks, with usage. It
    is not the service. What the question holds says what it answers:
    "[say N]" an error of that status, "[refuse]" a declined question,
    "[cut]" an answer that ran out of room, "[think only]" no text,
    "[digits]" the text 2026 and "[leak KEY]" an error whose message
    holds KEY. Every request it was sent is kept in asked."""
    daemon_threads = True

    def __init__(self):
        self.asked = []
        super().__init__(('127.0.0.1', 0), StandInHandler)


class StandInHandler(http.server.BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def do_POST(self):
        body = self.rfile.read(int(self.headers.get('Content-Length') or 0))
        try:
            got = json.loads(body.decode('utf-8'))
        except ValueError:
            got = None
        self.server.asked.append({'path': self.path, 'headers': {k.lower(): v for k, v in self.headers.items()}, 'body': got})
        question = None
        try:
            question = got['messages'][0]['content']
        except (TypeError, KeyError, IndexError):
            pass
        if not isinstance(question, str):
            return self.answer(400, {'type': 'error', 'error': {'type': 'invalid_request_error',
                                                                'message': 'messages.0.content: not a text'}})
        m = re.search(r'\[say (\d+)\]', question)
        if m:
            kinds = {400: 'invalid_request_error', 401: 'authentication_error', 429: 'rate_limit_error',
                     500: 'api_error', 529: 'overloaded_error'}
            status = int(m.group(1))
            return self.answer(status, {'type': 'error', 'error': {'type': kinds.get(status, 'api_error'),
                                                                   'message': 'the stand-in says %d' % status},
                                        'request_id': 'req_standin'})
        m = re.search(r'\[leak (\S+)\]', question)
        if m:
            return self.answer(400, {'type': 'error', 'error': {'type': 'invalid_request_error',
                                                                'message': 'bad key ' + m.group(1)}})
        usage = {'input_tokens': 10 + len(question), 'output_tokens': 50,
                 'cache_creation_input_tokens': 0, 'cache_read_input_tokens': 5}
        content = [{'type': 'thinking', 'thinking': 'what the model thought', 'signature': 'c2lnbmF0dXJl'}]
        stop = 'end_turn'
        if '[refuse]' in question:
            stop, content = 'refusal', []
        elif '[think only]' in question:
            pass
        elif '[digits]' in question:
            content.append({'type': 'text', 'text': '2026'})
        else:
            content.append({'type': 'text', 'text': 'You asked: '})
            content.append({'type': 'text', 'text': question})
            if '[cut]' in question:
                stop = 'max_tokens'
        self.answer(200, {'id': 'msg_standin', 'type': 'message', 'role': 'assistant', 'model': got.get('model'),
                          'content': content, 'stop_reason': stop, 'stop_sequence': None, 'usage': usage})

    def answer(self, status, value):
        data = json.dumps(value).encode('utf-8')
        self.send_response(status)
        self.send_header('Content-Type', 'application/json')
        self.send_header('Content-Length', str(len(data)))
        self.end_headers()
        self.wfile.write(data)


def check_keyproxy(engine, work, results, repo, extensions):
    """The key proxy sample (sample/keyproxy): a paid service asked by
    the server with its own key, for users who are signed in, each with
    a share a day. Deployed with the curl extension and asked from
    outside, against a stand-in that answers as Anthropic's Messages
    API documentation says (StandInService), not against the service."""
    if remote_kit.extension_kind(os.path.join(extensions, CURL)) is None:
        results.add('keyproxy: the extension %s is in %s' % (CURL, extensions), False, 'not there')
        return
    out = os.path.join(work, 'keyproxy')
    errors, warnings = remote_kit.deploy(os.path.join(repo, 'tools', 'remote', 'sample', 'keyproxy'), out, repo,
                                         extensions=[os.path.join(extensions, CURL)])
    results.add('keyproxy: the sample deploys with nothing wrong', not errors and not warnings, '%s %s' % (errors, warnings))
    if errors:
        return
    settings = os.path.join(out, 'private', 'keyproxy-settings.txt')
    lines = []
    httpd = remote_kit.server(out, engine, 0, log=lines.append)
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    port = httpd.server_address[1]
    service = StandInService()
    threading.Thread(target=service.serve_forever, daemon=True).start()
    # (made here, not written out: no service's key)
    key = 'sk-' + 'ant-' + 'only-the-check-asks-with-this-0123456789'
    try:
        def call(name, *params, **kw):
            who = kw.get('who') or {}
            return send(port, call=name, params=list(params), cookie=who.get('cookie'), token=who.get('csrf'))

        def value(a):
            return (a.json or {}).get('result') if a.status == 200 else 'status %s %s' % (a.status, a.code)

        def user(name):
            a = call('signUp', name, name + '-asks-well')
            return {'cookie': session_cookie(a)[0], 'csrf': (a.json or {}).get('csrf')}

        def field(a, k):
            v = value(a)
            return v.get(k) if isinstance(v, dict) else v

        def log_text():
            return ''.join(lines)

        def set_up(**kw):
            values = {'service': 'http://127.0.0.1:%d' % service.server_address[1], 'daily': '1000'}
            values.update(kw)
            with open(settings, 'w', encoding='utf-8', newline='\n') as f:
                f.write('# the check\'s\n' + ''.join('%s: %s\n' % item for item in values.items()))

        ann, bob, cy, dee = user('ann'), user('bob'), user('cy'), user('dee')
        a = call('askQuestion', 'What is a stack?')
        refused(results, 'keyproxy: nobody signed in asks nothing', a, 401, 'sign_in')
        mark = len(log_text())
        a = call('askQuestion', 'What is a stack?', who=ann)
        results.add('keyproxy: with no key, a question is refused in words, with what is missing in the log and nothing sent',
                    a.status == 422 and a.code == 'not_set_up' and 'there is no secret ai-key' in log_text()[mark:]
                    and not service.asked, '%s %s' % (a, log_text()[mark:][-300:]))

        remote_kit.set_secret(out, 'ai-key', key)
        set_up()
        errors, warnings = remote_kit.check(out)
        results.add("keyproxy: the kit's check finds nothing wrong once the key is there", not errors and not warnings,
                    '%s %s' % (errors, warnings))
        a = call('askQuestion', '  What is a stack?  ', who=ann)
        sent = service.asked[-1] if service.asked else {}
        used = 10 + len('What is a stack?') + 50 + 5
        results.add('keyproxy: a question is answered with the text of the answer alone, what it used and what is left',
                    value(a) == {'text': 'You asked: What is a stack?', 'cut': False, 'used': used, 'left': 1000 - used},
                    '%s %s' % (a, log_text()[-400:]))
        h = sent.get('headers') or {}
        results.add('keyproxy: the service is sent the key, the version and the kind of the body in its headers',
                    sent.get('path') == '/v1/messages' and h.get('x-api-key') == key
                    and h.get('anthropic-version') == '2026-10-21' and h.get('content-type') == 'application/json'
                    and h.get('anthropic-beta') == 'server-side-fallback-2026-07-01' and 'authorization' not in h, str(h))
        body = sent.get('body') or {}
        results.add('keyproxy: and a body that is the server\'s but for the question: the model, the size, the instructions, the effort',
                    body.get('model') == 'claude-opus-5-5' and body.get('max_tokens') == 16000
                    and isinstance(body.get('system'), str) and body.get('system')
                    and body.get('messages') == [{'role': 'user', 'content': 'What is a stack?'}]
                    and body.get('output_config') == {'effort': 'low'} and body.get('fallbacks') == 'default'
                    and sorted(body) == ['fallbacks', 'max_tokens', 'messages', 'model', 'output_config', 'system'], str(body))
        results.add('keyproxy: the key is in no answer', key not in str(a.body), '')
        try:
            errors, warnings, _ = remote_kit.probe('http://127.0.0.1:%d/remote.lc' % port, kit=out)
        except remote_kit.KitError as e:
            errors, warnings = [str(e)], []
        results.add('keyproxy: looked at from outside, nothing private is served', not errors and not warnings,
                    '; '.join(errors + warnings))

        a = call('askQuestion', '2026 [digits]', who=bob)
        b = call('askQuestion', '2026', who=bob)
        sent = service.asked[-1]['body'] if service.asked else {}
        results.add('keyproxy: a question and an answer of digits stay text both ways',
                    field(a, 'text') == '2026' and field(b, 'text') == 'You asked: 2026'
                    and sent.get('messages') == [{'role': 'user', 'content': '2026'}], '%s / %s / %s' % (a, b, sent))
        asked = len(service.asked)
        e = call('askQuestion', '   ', who=bob)
        f = call('askQuestion', 'x' * 4001, who=bob)
        g = call('askQuestion', 'What?', 'claude-fable-5-2', who=bob)
        h = call('askQuestion', {'model': 'x'}, who=bob)
        results.add('keyproxy: an empty question, a long one, a model a client names and a list are refused, and none is sent',
                    e.code == 'empty' and f.code == 'bad_params' and g.code == 'bad_params' and h.code == 'bad_params'
                    and len(service.asked) == asked, '%s / %s / %s / %s' % (e, f, g, h))

        # what the service says when it does not answer
        mark = len(log_text())
        answers = [call('askQuestion', 'Now? [say %d]' % n, who=cy) for n in (429, 529, 500, 401, 400)]
        logged = log_text()[mark:]
        results.add('keyproxy: a busy service, a refused key and a refused question are told in words, never in the service\'s',
                    [(x.status, x.code) for x in answers] == [(422, 'busy'), (422, 'busy'), (422, 'busy'),
                                                              (422, 'not_set_up'), (422, 'not_answered')]
                    and not any('stand-in' in str(x.body) for x in answers), str([str(x) for x in answers]))
        results.add('keyproxy: and the log has what the service said',
                    'status 401, authentication_error: the stand-in says 401' in logged
                    and 'status 400, invalid_request_error: the stand-in says 400' in logged, logged[-600:])
        share = value(call('myShare', who=cy))
        results.add('keyproxy: a question the service did not answer uses none of the share',
                    share == {'daily': 1000, 'left': 1000}, str(share))
        mark = len(log_text())
        a = call('askQuestion', 'Hm [leak %s]' % key, who=cy)
        results.add('keyproxy: what the service says that holds the key is not written to the log',
                    a.code == 'not_answered' and key not in log_text() and 'held the secret ai-key' in log_text()[mark:],
                    log_text()[mark:][-300:])

        a = call('askQuestion', 'Tell me [refuse]', who=cy)
        b = call('askQuestion', 'A long one [cut]', who=cy)
        c = call('askQuestion', 'Quiet [think only]', who=cy)
        share = value(call('myShare', who=cy))
        spent = (10 + len('Tell me [refuse]') + 55) + (10 + len('A long one [cut]') + 55) + (10 + len('Quiet [think only]') + 55)
        results.add('keyproxy: a declined question is said so, an answer out of room is marked, and one with no text is said so',
                    a.code == 'declined' and field(b, 'cut') is True and field(b, 'text') == 'You asked: A long one [cut]'
                    and c.code == 'no_answer', '%s / %s / %s' % (a, b, c))
        results.add('keyproxy: all three are counted, for the service was paid for them',
                    share == {'daily': 1000, 'left': 1000 - spent}, '%s, wanted %d left' % (share, 1000 - spent))

        # the share a day
        asked_by = []
        while len(asked_by) < 20:
            x = call('askQuestion', 'Again ' + 'and again ' * 20, who=dee)
            asked_by.append(x)
            if x.status != 200:
                break
        last = asked_by[-1]
        before = len(service.asked)
        again = call('askQuestion', 'One more', who=dee)
        results.add('keyproxy: a user whose share is used up is told so, and nothing more is sent for them',
                    all(x.status == 200 for x in asked_by[:-1]) and len(asked_by) > 2 and last.code == 'used_up'
                    and again.code == 'used_up' and len(service.asked) == before
                    and value(call('myShare', who=dee)) == {'daily': 1000, 'left': 0},
                    '%d asked, then %s / %s' % (len(asked_by), last, again))
        results.add('keyproxy: a share is a user\'s own: another still asks',
                    field(call('askQuestion', 'Mine?', who=ann), 'text') == 'You asked: Mine?', '')

        # the settings
        set_up(model='claude-haiku-5-5', effort='medium', longest='2000')
        a = call('askQuestion', 'Small?', who=bob)
        sent = service.asked[-1] if service.asked else {}
        body = sent.get('body') or {}
        results.add('keyproxy: the settings name the model, the effort and the size, and a model that hands on nothing is sent nothing of it',
                    a.status == 200 and body.get('model') == 'claude-haiku-5-5' and body.get('max_tokens') == 2000
                    and body.get('output_config') == {'effort': 'medium'} and 'fallbacks' not in body
                    and 'anthropic-beta' not in sent.get('headers', {}), '%s %s' % (a, sent))
        mark = len(log_text())
        set_up(effort='very')
        a = call('askQuestion', 'Wrong?', who=bob)
        results.add('keyproxy: settings that are wrong end the call as an error, with the line in the log',
                    a.status == 500 and a.code == 'internal' and 'the effort is low, medium' in log_text()[mark:],
                    '%s %s' % (a, log_text()[mark:][-300:]))
        closed = socket.socket()
        closed.bind(('127.0.0.1', 0))
        gone = closed.getsockname()[1]
        closed.close()
        set_up(service='http://127.0.0.1:%d' % gone)
        mark = len(log_text())
        a = call('askQuestion', 'Anyone there?', who=bob)
        results.add('keyproxy: a service that cannot be reached is told in words, and the log says why',
                    a.status == 422 and a.code == 'unavailable' and 'status 0 (no_connection)' in log_text()[mark:],
                    '%s %s' % (a, log_text()[mark:][-300:]))
        set_up()

        # the limit as shipped: thirty questions an hour for a user
        eve = user('fay')
        clear_of_window_end(3600, 60)
        tries = [call('askQuestion', ' ', who=eve) for _ in range(31)]
        results.add('keyproxy: a user may send thirty questions an hour, answered or not',
                    all(x.code == 'empty' for x in tries[:30]) and tries[30].status == 429, str(tries[30]))
    finally:
        service.shutdown()
        service.server_close()
        httpd.shutdown()
        httpd.server_close()


CONTACT_OTHER_APP = """script "ContactOther"
-- the check's own: a sign-in for any user, so that one who is not the
-- owner has a session the contact form's pages see
function otherSignIn pName, pPassword
   return remoteUserSignIn(pName, pPassword)
end otherSignIn
"""

CONTACT_OTHER_PAGE = """<?lc
start using stack "../private/jsoncodec.livecodescript"
start using stack "../private/beyond-remote-server.livecodescript"
remoteApp "../private/contact-other.livecodescript"
remoteExpose "otherSignIn"
remoteSetOption "clientAddressHeader", "X-Forwarded-For"
remoteServe
?>"""

# (the check's own: 150 messages put in the store as the form would, older
# than the others, each name with a tab in it and each message with a NUL
# character and 300 quotes, which a spreadsheet's cell doubles)
CONTACT_FILL_PAGE = """<?lc
start using stack "../private/jsoncodec.livecodescript"
start using stack "../private/beyond-remote-server.livecodescript"
remoteApp "../private/contact-app.livecodescript"
repeat with tIndex = 1 to 150
   put the seconds - 86400 - tIndex into tKept["when"]
   put "Filled" & tab & tIndex into tKept["name"]
   put "fill" & tIndex & "@example.org" into tKept["email"]
   put "An order" into tKept["topic"]
   put empty into tKept["survey"]
   put "Message" && tIndex & numToCodepoint(0) & space into tKept["message"]
   repeat 300
      put quote after tKept["message"]
   end repeat
   put false into tKept["answered"]
   get remoteStoreAdd("messages", tKept)
end repeat
put "filled" & numToChar(10)
?>"""

CONTACT_USERS_PAGE = """<?lc
start using stack "../private/jsoncodec.livecodescript"
start using stack "../private/beyond-remote-server.livecodescript"
remoteApp "../private/contact-app.livecodescript"
remoteUserAdd "owl", "owl-reads-the-mail", "owner"
put "owl:" & the result & numToChar(10)
remoteUserAdd "nemo", "nemo-is-nobody-1"
put "nemo:" & the result & numToChar(10)
?>"""


def check_contact(engine, work, results, repo, node=None):
    """The contact form and survey sample (sample/contact): a message
    taken only from an address the form was shown to a moment before,
    checked, kept and mailed to the owner alone; the owner's screens
    (the messages, the survey, the spreadsheet) for the role owner
    alone; a cell that a spreadsheet would run given an apostrophe."""
    import csv
    import email
    import io
    out = os.path.join(work, 'contact')
    errors, warnings = remote_kit.deploy(os.path.join(repo, 'tools', 'remote', 'sample', 'contact'), out, repo)
    results.add('contact: the sample deploys, and passes the kit\'s check', not errors and not warnings
                and remote_kit.check(out) == ([], []), '%s %s' % (errors, warnings))
    if errors:
        return
    private = os.path.join(out, 'private')
    page = os.path.join(out, 'site', 'remote.lc')
    with open(page, encoding='utf-8') as f:
        shipped = f.read()
    mailfile = os.path.join(work, 'contact-letters.mbox')
    serve = 'remoteServe\n?>'
    results.add('contact: the page as shipped ends by serving', shipped.count(serve) == 1, shipped[-200:])
    # (the check's own: an address a proxy names, so that the check can be
    # many visitors, and the letters kept in a file)
    with open(page, 'w', encoding='utf-8', newline='\n') as f:
        f.write(shipped.replace(serve, 'remoteSetOption "clientAddressHeader", "X-Forwarded-For"\n'
                                       'remoteSetOption "mailFile", "%s"\n' % mailfile.replace('\\', '/') + serve))
    with open(os.path.join(out, 'site', 'mkusers.lc'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(CONTACT_USERS_PAGE)
    with open(os.path.join(out, 'site', 'fill.lc'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(CONTACT_FILL_PAGE)
    with open(os.path.join(out, 'site', 'other.lc'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(CONTACT_OTHER_PAGE)
    with open(os.path.join(private, 'contact-other.livecodescript'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(CONTACT_OTHER_APP)

    def letters():
        if not os.path.exists(mailfile):
            return []
        with open(mailfile, 'rb') as f:
            return [email.message_from_bytes(part.split(b'\n', 1)[1]) for part in f.read().split(b'From beyond-remote ')[1:]]

    if time.time() % 3600 > 3400:
        time.sleep(3600 - time.time() % 3600 + 1)
    lines = []
    httpd = remote_kit.server(out, engine, 0, log=lines.append)
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    port = httpd.server_address[1]
    seen = []
    try:
        def call(name, *params, **kw):
            who = kw.get('who') or {}
            return send(port, call=name, params=list(params), cookie=who.get('cookie'), token=who.get('csrf'),
                        headers={'X-Forwarded-For': kw.get('at', '198.51.100.7')})

        def screen(a, shown=None):
            s = (a.json or {}).get('result') if a.status == 200 else None
            if isinstance(s, dict):
                seen.append((s, dict((k.lower(), v) for k, v in shown.items()) if shown else None))
                return s
            return {'status': a.status, 'body': str(a)[:300]}

        def control(s, name):
            for c in s.get('controls') or []:
                if isinstance(c, dict) and c.get('name') == name:
                    return c
            return {}

        def kinds(s):
            return dict((c.get('name'), c.get('type')) for c in s.get('controls') or [] if isinstance(c, dict))

        def who(a):
            return {'cookie': session_cookie(a)[0], 'csrf': (a.json or {}).get('csrf')}

        def kept():
            folder = os.path.join(private, 'state', 'store', hashlib.sha1(b'messages').hexdigest())
            return sorted(n for n in os.listdir(folder) if n.endswith('.rec')) if os.path.isdir(folder) else []

        form = {'name': 'field', 'email': 'field', 'topic': 'list', 'message': 'area', 'survey': 'radio'}
        good = {'name': 'Ann Smith', 'email': 'ann@example.org', 'topic': 'A question', 'survey': 'A forum',
                'message': 'Do you post to Canada?\nAnd how long does it take?'}

        made = send(port, method='GET', path='/mkusers.lc', plain=True)
        results.add('contact: (the check\'s owner and another user are made)', made.status == 200 and
                    made.body.decode('utf-8', 'replace').split() == ['owl:', 'nemo:'], str(made))

        s = screen(call('contactForm'))
        results.add('contact: the form: a name, an address, what it is about, the message and the survey\'s question',
                    s.get('title') == 'Write to us' and kinds(s) == dict(form, top='heading', send='button')
                    and control(s, 'topic').get('choices') == ['A question', 'An order', 'Something else']
                    and control(s, 'survey').get('choices') == ['From a friend', 'A search', 'A forum', 'Somewhere else']
                    and control(s, 'send').get('call') == 'contactSend', str(s))
        a = call('contactSend', good)
        results.add('contact: a message sent at once after the form was shown is not taken, and the sender is told to wait',
                    screen(a, form) == {'screens': 1, 'message': 'That was quick! Wait a moment, then press Send again.'}
                    and not kept(), str(a))
        a = call('contactSend', good, at='203.0.113.9')
        results.add('contact: a message from an address the form was never shown to is not taken',
                    screen(a, form).get('message', '').startswith('The form has been open too long') and not kept(), str(a))
        screen(call('contactForm', at='198.51.100.9'))
        time.sleep(3.2)
        bad = dict(good, name='', email='ann@', topic='Spam', survey='A cat', message='Hi')
        a = call('contactSend', bad, at='198.51.100.9')
        b = call('contactSend', dict(good, message='See http://a.example and www.b.example and https://c.example now'), at='198.51.100.9')
        c = call('contactSend', dict(good, message='x' * 5001), at='198.51.100.9')
        results.add('contact: what is wrong is put beside each field, and nothing is kept',
                    screen(a, form).get('errors') == {'name': 'Write your name (100 letters at most).',
                                                      'email': 'Write an address we can answer, as ann@example.org.',
                                                      'topic': 'Choose what it is about.', 'message': 'Write a little more.',
                                                      'survey': 'Choose one of these, or none.'}
                    and screen(b, form).get('errors') == {'message': 'A message may hold 2 web addresses at most.'}
                    and screen(c, form).get('errors') == {'message': 'A message is 5000 letters at most.'} and not kept(),
                    '%s / %s / %s' % (a, b, c))
        a = call('contactSend', good)
        s = screen(a, form)
        results.add('contact: a message a moment after the form was shown is taken, and the sender thanked',
                    s.get('title') == 'Thank you' and control(s, 'thanks').get('text', '').startswith('Thank you, Ann Smith.')
                    and len(kept()) == 1, str(a))
        results.add('contact: with nobody to mail (no settings), the message is kept and nobody is mailed', not letters(), '')
        a = call('contactSend', good)
        results.add('contact: one showing of the form takes one message', screen(a, form).get('message', '').startswith(
            'The form has been open too long') and len(kept()) == 1, str(a))

        with open(os.path.join(private, 'contact-settings.txt'), 'w', encoding='utf-8', newline='\n') as f:
            f.write('# the check\'s\nto: owl@example.org\nfrom: forms@example.org\n')
        screen(call('contactForm', at='198.51.100.8'))
        time.sleep(3.2)
        a = call('contactSend', dict(good, name='=HYPERLINK("http://x.example","Bo")', email='bo@example.org', topic='An order',
                                     survey='', message='Two "mugs", please,\nand a poster.'), at='198.51.100.8')
        mail = letters()
        body = mail[0].get_payload(decode=True).decode('utf-8') if mail else ''
        results.add('contact: with the settings, a message is mailed to the owner alone, from the address they name, with the sender\'s in it',
                    screen(a, form).get('title') == 'Thank you' and len(mail) == 1 and mail[0]['To'] == 'owl@example.org'
                    and 'forms@example.org' in mail[0]['From'] and 'bo@example.org' in body and 'Two "mugs", please,' in body
                    and mail[0]['Subject'].startswith('Contact: An order from'), '%s %r' % (a, [dict(m) for m in mail]))

        # the owner
        s = screen(call('contactOwner'))
        results.add('contact: to anyone else the owner\'s page is a screen to sign in on',
                    kinds(s) == {'top': 'heading', 'name': 'field', 'password': 'password', 'signIn': 'button'}, str(s))
        owner_calls = ('contactInbox', 'contactOpen', 'contactMark', 'contactRemove', 'contactSurvey', 'contactExport', 'contactSignOut')
        nobody = [call(n, {}).status for n in owner_calls]
        a = call('contactSignIn', {'name': 'nemo', 'password': 'nemo-is-nobody-1'})
        nemo = who(a)
        said = screen(a, {'name': 'field', 'password': 'password'})
        others = [call(n, {}, who=nemo).status for n in owner_calls]
        # (signed in by a page of the check's own, which any user may use)
        a = send(port, path='/other.lc', call='otherSignIn', params=['nemo', 'nemo-is-nobody-1'],
                 headers={'X-Forwarded-For': '198.51.100.7'})
        signed = who(a)
        signed_in = [call(n, {}, who=signed).status for n in owner_calls]
        results.add('contact: the owner\'s screens are refused to nobody and to a user who is not the owner, who is told no more than for a wrong password',
                    nobody == [401] * 7 and said == {'screens': 1, 'message': 'That name and password do not match.'}
                    and others == [401] * 7 and (a.json or {}).get('result') is True and signed_in == [403] * 7,
                    '%s %s %s %s %s' % (nobody, said, others, a, signed_in))
        a = call('contactSignIn', {'name': 'owl', 'password': 'owl-reads-the-mail'})
        owl = who(a)
        s = screen(a)
        rows = control(s, 'messages').get('rows') or []
        results.add('contact: the owner signs in to the messages, the newest first, each waiting',
                    s.get('title') == 'Messages' and len(rows) == 2 and rows[0][1].startswith('=HYPERLINK')
                    and rows[1][1] == 'Ann Smith' and [r[3] for r in rows] == ['waiting', 'waiting']
                    and rows[1][4] == 'Do you post to Canada? And how long does it take?'
                    and s.get('message') == '2 waiting for an answer.', str(a))
        s = screen(call('contactOpen', {'messages': '2'}, who=owl), {'messages': 'table'})
        results.add('contact: a message opens whole, with the survey\'s answer',
                    control(s, 'message').get('value') == good['message'] and control(s, 'heard').get('text') == 'How did you hear of us? A forum'
                    and control(s, 'from').get('text', '').startswith('From Ann Smith (ann@example.org), '), str(s))
        first = control(s, 'id').get('value')
        screen(call('contactMark', {'id': first}, who=owl), {'id': 'field'})
        again = screen(call('contactMark', {'id': first}, who=owl), {'id': 'field'})
        s = screen(call('contactMark', {'id': first}, who=owl), {'id': 'field'})
        results.add('contact: a message is marked answered, and waiting again, and answered',
                    [r[3] for r in control(again, 'messages').get('rows') or []] == ['waiting', 'waiting']
                    and [r[3] for r in control(s, 'messages').get('rows') or []] == ['waiting', 'answered']
                    and s.get('message') == '1 waiting for an answer.', '%s / %s' % (again, s))
        s = screen(call('contactSurvey', who=owl))
        results.add('contact: the survey: each answer, how many gave it, and those who gave none',
                    control(s, 'answers').get('rows') == [['From a friend', '0'], ['A search', '0'], ['A forum', '1'],
                                                          ['Somewhere else', '0'], ['(none)', '1']]
                    and control(s, 'answers').get('label') == 'The answers, of 2 messages', str(s))
        s = screen(call('contactExport', who=owl))
        table = list(csv.reader(io.StringIO(control(s, 'csv').get('value') or '')))
        results.add('contact: every message as comma-separated values for a spreadsheet, a cell that would be a formula given an apostrophe',
                    len(table) == 3 and table[0] == ['When', 'Name', 'Email', 'About', 'Survey', 'Answered', 'Message']
                    and table[1][1] == '\'=HYPERLINK("http://x.example","Bo")' and table[1][4:] == ['', 'false', 'Two "mugs", please,\nand a poster.']
                    and table[2][1:] == ['Ann Smith', 'ann@example.org', 'A question', 'A forum', 'true', good['message']], repr(table))
        a = call('contactRemove', {'id': first}, who=owl)
        b = call('contactRemove', {'id': first, 'sure': True}, who=owl)
        results.add('contact: a message is removed once the box that says so is ticked',
                    screen(a, {'id': 'field', 'sure': 'checkbox'}).get('message', '').startswith('Tick the box first')
                    and len(control(screen(b, {'id': 'field', 'sure': 'checkbox'}), 'messages').get('rows') or []) == 1
                    and len(kept()) == 1, '%s / %s' % (a, b))
        s = screen(call('contactSignOut', who=owl))
        results.add('contact: the owner signs out to the sign-in screen, and is refused after',
                    'signIn' in kinds(s) and call('contactInbox', who=owl).status == 401, str(s))

        # the limit as shipped: five messages an hour from an address
        tries = [call('contactSend', good, at='192.0.2.44').status for _ in range(6)]
        results.add('contact: an address may send five messages an hour, taken or not', tries == [200] * 5 + [429], str(tries))

        # more than a screen can show (a review, 2026-12-16: the players
        # show a table of 500 rows and a text of 20,000 letters at most,
        # and a cell with no tab, and a screen with more was refused
        # whole, the owner's way to the messages with it)
        filled = send(port, method='GET', path='/fill.lc', plain=True)
        a = call('contactSignIn', {'name': 'owl', 'password': 'owl-reads-the-mail'})
        owl = who(a)
        s = screen(a)
        rows = control(s, 'messages').get('rows') or []
        results.add('contact: past a page of messages, the inbox shows a hundred, the newest first, and which page',
                    filled.status == 200 and len(rows) == 100 and rows[1][1] == 'Filled 1'
                    and control(s, 'messages').get('label') == 'Messages 1 to 100 of 151, the newest first'
                    and control(s, 'page').get('choices') == ['1', '2'] and control(s, 'show').get('call') == 'contactInbox'
                    and control(s, 'open').get('send') == ['messages', 'page'], '%s %s' % (filled, str(s)[:600]))
        results.add('contact: no cell holds a tab, a line break or a NUL, though a name was sent with a tab',
                    not [c for r in rows for c in r if '\t' in c or '\n' in c or '\x00' in c], repr(rows[:3]))
        s = screen(call('contactInbox', {'page': '2'}, who=owl), {'page': 'list'})
        later = control(s, 'messages').get('rows') or []
        o = screen(call('contactOpen', {'messages': '1', 'page': '2'}, who=owl), {'messages': 'table', 'page': 'list'})
        back = screen(call('contactInbox', {'id': control(o, 'id').get('value')}, who=owl), {'id': 'field'})
        results.add('contact: the next page, a message opened from it, and back to that page',
                    len(later) == 51 and later[-1][1] == 'Filled 150'
                    and control(s, 'messages').get('label') == 'Messages 101 to 151 of 151, the newest first'
                    and o.get('title') == 'A message from Filled 100' and '\x00' not in (control(o, 'message').get('value') or '')
                    and (control(o, 'message').get('value') or '').startswith('Message 100 ')
                    and control(back, 'messages').get('label') == 'Messages 101 to 151 of 151, the newest first',
                    '%s / %s / %s' % (str(s)[:300], str(o)[:300], str(back)[:300]))
        s = screen(call('contactExport', who=owl))
        parts = [control(s, 'csv').get('value') or '']
        count = len(control(s, 'part').get('choices') or [])
        for n in range(2, count + 1):
            parts.append(control(screen(call('contactExport', {'part': str(n)}, who=owl), {'part': 'list'}), 'csv').get('value') or '')
        table = list(csv.reader(io.StringIO('\n'.join(parts))))
        results.add('contact: the spreadsheet comes in parts that the players show, whole rows each, every message in them',
                    count > 1 and all(0 < len(x) <= 18000 for x in parts) and len(table) == 152
                    and (control(s, 'csv').get('label') or '').startswith('Part 1 of %d: ' % count)
                    and table[0][0] == 'When' and table[-1][1] == 'Filled\t150' and table[-1][6] == 'Message 150 ' + '"' * 300,
                    '%d parts of %r; %d rows; %r' % (count, [len(x) for x in parts], len(table), table[-1][:2] if table else None))

        if node:
            pairs = os.path.join(work, 'contact-screens.json')
            with open(pairs, 'w', encoding='utf-8', newline='\n') as f:
                json.dump([[s_, sh] for s_, sh in seen], f)
            done = subprocess.run([node, '-e', ADMIN_SCREENS_JS, os.path.join(repo, 'tools', 'remote', 'client', 'beyond-screens.js'),
                                   pairs], stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=120)
            said = [json.loads(x) for x in done.stdout.decode('utf-8', 'replace').splitlines() if x.strip()]
            bad = [(i, w) for i, w in enumerate(said) if w]
            results.add('contact: the web player shows every screen the sample answered (%d)' % len(seen),
                        done.returncode == 0 and len(said) == len(seen) and not bad and len(seen) >= 15,
                        '%r %s' % (bad[:3], done.stderr.decode('utf-8', 'replace')[-300:]))
        else:
            results.skip('contact: the sample\'s screens against the web player\'s rules (no node)')
    finally:
        httpd.shutdown()
        httpd.server_close()


TWOSTEP_APP = os.path.join(HERE, 'remote-check', 'twostep-app.livecodescript')
TWOSTEP_PAGE = """<?lc
set the errorMode to "stderr"
start using stack "../private/jsoncodec.livecodescript"
start using stack "../private/beyond-remote-server.livecodescript"
remoteApp "../private/twostep-app.livecodescript"
remoteExpose "signUp,signIn,signInOld,wantedAfter,offFor,beginFor,confirmFor,hasTwoStep,codesLeft,newCodesFor,info,codeAt,disableUser,checkFor"
remoteExpose "whoAmI,twoStepBegin,twoStepConfirm,newCodes,twoStepOff", "signedIn"
remoteSetOption "rateLimit", "0"
remoteSetOption "passwordRounds", 100000
remoteSetOption "clientAddressHeader", "X-Forwarded-For"
%s
remoteServe
?>
"""


def steady_step():
    """Waits out the last seconds of a thirty-second step of two-step
    sign-in, so that the server's step is the check's."""
    if time.time() % 30 > 24:
        time.sleep(30 - time.time() % 30 + 0.5)


def totp(secret, at=None, steps=0):
    """The code an authenticator app shows for a base32 key (RFC 6238,
    HMAC-SHA1, six digits, thirty seconds), steps away from the time."""
    key = base64.b32decode(secret.replace(' ', '').upper() + '=' * (-len(secret.replace(' ', '')) % 8))
    counter = int((time.time() if at is None else at) // 30) + steps
    mac = hmac.new(key, counter.to_bytes(8, 'big'), hashlib.sha1).digest()
    at_ = mac[-1] & 15
    return '%06d' % ((int.from_bytes(mac[at_:at_ + 4], 'big') & 0x7fffffff) % 1000000)


def check_twostep(engine, work, results, repo):
    """Two-step sign-in (remoteUserTwoStepBegin and the rest): the codes
    of RFC 6238, turning it on, signing in with a code or a recovery
    code, a code taken once, the tries, and turning it off; and the
    sign-in of every application written before it, unchanged."""
    t = TryOut(engine, work, 'kit-twostep', repo)
    try:
        port = t.port
        shutil.copyfile(TWOSTEP_APP, os.path.join(t.kit, 'private', 'twostep-app.livecodescript'))
        for name, extra in (('a.lc', ''), ('three.lc', 'remoteSetOption "signInTries", "3/600"'),
                            ('short.lc', 'remoteSetOption "codeLifetime", 60')):
            with open(os.path.join(t.kit, 'site', name), 'w', encoding='utf-8', newline='\n') as f:
                f.write(TWOSTEP_PAGE % extra)

        def call(name, *params, **kw):
            who = kw.get('who') or {}
            headers = {'X-Forwarded-For': kw.get('address', '198.51.100.1')}
            if 'bearer' in who:
                headers.update({'X-Beyond-Remote-Auth': 'token', 'X-Beyond-Token': who['bearer']})
                return send(port, path=kw.get('page', '/a.lc'), call=name, params=list(params), headers=headers)
            return send(port, path=kw.get('page', '/a.lc'), call=name, params=list(params), headers=headers,
                        cookie=who.get('cookie'), token=who.get('csrf'))

        def value(a):
            return (a.json or {}).get('result') if a.status == 200 else 'status %s: %s' % (a.status, a)

        def sign_in(name, password, code=None, page='/a.lc'):
            """The session of a sign-in that worked, else the answer."""
            params = [name, password] + ([code] if code is not None else [])
            a = call('signIn', *params, page=page)
            cookie = session_cookie(a)[0]
            if a.status == 200 and cookie:
                return {'cookie': cookie, 'csrf': (a.json or {}).get('csrf')}
            return a

        def code_of(a):
            return a.code if isinstance(a, Answer) else 'signed in'

        # the codes themselves
        secret = 'GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ'  # "12345678901234567890", RFC 6238's SHA-1 key
        vectors = [('59', '287082'), ('1111111109', '081804'), ('1111111111', '050471'),
                   ('1234567890', '005924'), ('2000000000', '279037'), ('20000000000', '353130')]
        got = [value(call('codeAt', secret, s)) for s, _ in vectors]
        results.add('twostep: the codes are RFC 6238\'s, for all six of its times', got == [c for _, c in vectors], str(got))
        a = call('codeAt', 'gezd gnbv gy3t qojq gezd gnbv gy3t qojq', '59')
        b = call('codeAt', 'NOT-BASE32-1', '59')
        results.add('twostep: a key is read in any case and with spaces; what is not base32 is the script\'s error',
                    value(a) == '287082' and b.status == 500, '%s / %s' % (a, b))

        # before: an application written before two-step sign-in
        for name in ('ada', 'bea', 'cyd', 'dee', 'eli', 'fay', 'gus'):
            call('signUp', name, name + '-password-1')
        # (a key that is left to wait past codeLifetime, looked at last)
        short_since = time.time()
        sg = value(call('beginFor', 'gus', page='/short.lc')) or {}
        old = call('signInOld', 'ada', 'ada-password-1')
        new = sign_in('ada', 'ada-password-1', 'anything at all')
        results.add('twostep: a user without it signs in with the password alone, by the old call and the new, '
                    'whatever code comes with it', old.status == 200 and value(old) == 'ada' and isinstance(new, dict),
                    '%s / %s' % (old, new))
        a = call('wantedAfter', 'ada', 'ada-password-1', '')
        results.add('twostep: and no code is wanted of them', value(a) is False, str(a))

        # turning it on
        ada = sign_in('ada', 'ada-password-1')
        a = call('twoStepBegin', who=ada)
        key = value(a) if isinstance(value(a), dict) else {}
        s = key.get('secret') or ''
        results.add('twostep: a key is twenty random bytes in base32, also shown in fours, and in an otpauth link',
                    re.match(r'^[A-Z2-7]{32}\Z', s) is not None and len(base64.b32decode(s)) == 20
                    and key.get('shown') == ' '.join(s[i:i + 4] for i in range(0, 32, 4))
                    and key.get('uri') == 'otpauth://totp/Check%20App:ada?secret=' + s
                    + '&issuer=Check%20App&algorithm=SHA1&digits=6&period=30', str(a))
        again = value(call('twoStepBegin', who=ada)) or {}
        results.add('twostep: each key is new', isinstance(again, dict) and again.get('secret') not in (None, s), str(again))
        s = again.get('secret') or ''
        a = call('signInOld', 'ada', 'ada-password-1')
        results.add('twostep: a key that waits changes nothing yet', value(call('hasTwoStep', 'ada')) is False and a.status == 200,
                    str(a))
        steady_step()
        wrong = call('twoStepConfirm', str((int(totp(s)) + 1) % 1000000).zfill(6), who=ada)
        right = call('twoStepConfirm', totp(s), who=ada)
        codes = (value(right) or '').split('\n') if right.status == 200 else []
        results.add('twostep: a wrong code does not turn it on; the right one does, and gives ten recovery codes',
                    wrong.code == 'bad_code' and len(codes) == 10 and len(set(codes)) == 10
                    and all(re.match(r'^[ABCDEFGHJKLMNPQRSTUVWXYZ2-9]{5}-[ABCDEFGHJKLMNPQRSTUVWXYZ2-9]{5}\Z', c) for c in codes)
                    and value(call('hasTwoStep', 'ada')) is True and value(call('codesLeft', 'ada')) == 10,
                    '%s / %s' % (wrong, right))
        a = call('info', 'ada')
        state = os.path.join(t.kit, 'private', 'state')
        kept = ''
        for top, _, files in os.walk(state):
            for f in files:
                with open(os.path.join(top, f), 'rb') as fh:
                    kept += fh.read().decode('latin-1')
        results.add('twostep: what is told of a user says it is on, and never the key; the recovery codes are kept as hashes',
                    value(a).get('twoStep') is True and s not in a.body.decode('utf-8', 'replace')
                    and 'twoStepNew' not in a.body.decode('utf-8', 'replace')
                    and not any(c.replace('-', '') in kept or c in kept for c in codes), str(a))
        a = call('whoAmI', who=ada)
        results.add('twostep: who turned it on stays signed in', value(a) == 'ada', str(a))

        # signing in
        steady_step()
        tries = [sign_in('ada', 'ada-password-1'), sign_in('ada', 'ada-password-1', ''),
                 sign_in('ada', 'ada-password-1', '000000' if totp(s) != '000000' else '111111'),
                 sign_in('ada', 'wrong-password', totp(s)), sign_in('ada', 'wrong-password'),
                 sign_in('nobody', 'ada-password-1', totp(s))]
        results.add('twostep: the password alone, or with a wrong code, wants the code; a wrong password is the same answer '
                    'as for a user without it, a code or none', [code_of(x) for x in tries]
                    == ['code_wanted', 'code_wanted', 'code_wanted', 'sign_in_failed', 'sign_in_failed', 'sign_in_failed'],
                    ' / '.join(map(str, tries)))
        old = call('signInOld', 'ada', 'ada-password-1')
        results.add('twostep: the old two-parameter sign-in cannot pass it by', old.code == 'sign_in_failed'
                    and session_cookie(old)[0] is None, str(old))
        results.add('twostep: remoteUserCheck still answers for the password alone (for a handler that asks for it again)',
                    value(call('checkFor', 'ada', 'ada-password-1')) is True, '')
        steady_step()
        # (the step after the one its confirmation took)
        code = totp(s, steps=1)
        ada = sign_in('ada', 'ada-password-1', code)
        a = call('whoAmI', who=ada) if isinstance(ada, dict) else ada
        b = sign_in('ada', 'ada-password-1', code)
        results.add('twostep: the password and the code sign in; the same code a second time is refused',
                    value(a) == 'ada' and code_of(b) == 'code_wanted', '%s / %s' % (a, b))
        a = call('wantedAfter', 'ada', 'ada-password-1', '')
        b = call('wantedAfter', 'ada', 'wrong-password', '')
        results.add('twostep: remoteUserCodeWanted is true after a right password with no code, false after a wrong one',
                    value(a) is True and value(b) is False, '%s / %s' % (a, b))

        # the window: the step before and the step after, each once, in order
        bea = sign_in('bea', 'bea-password-1')
        sb = (value(call('twoStepBegin', who=bea)) or {}).get('secret') or ''
        steady_step()
        bea_codes = (value(call('twoStepConfirm', totp(sb, steps=-1), who=bea)) or '').split('\n')
        # (into the next step: the confirmation's is then two before it)
        time.sleep(30 - time.time() % 30 + 0.5)
        tries = [sign_in('bea', 'bea-password-1', totp(sb, steps=-3)), sign_in('bea', 'bea-password-1', totp(sb, steps=3)),
                 sign_in('bea', 'bea-password-1', totp(sb, steps=-1)), sign_in('bea', 'bea-password-1', totp(sb, steps=1)),
                 sign_in('bea', 'bea-password-1', totp(sb))]
        results.add('twostep: a code of the step before or after the present one is taken, of three steps away not; '
                    'none for a step before the last one taken',
                    [code_of(x) for x in tries] == ['code_wanted', 'code_wanted', 'signed in', 'signed in', 'code_wanted']
                    and value(call('hasTwoStep', 'bea')) is True, ' / '.join(map(str, tries)))
        steady_step()
        a = call('twoStepConfirm', totp(sb, steps=-2), who=bea)
        results.add('twostep: a key that waits for no code takes none', a.code == 'bad_code', str(a))

        # recovery codes
        first = codes[0]
        tries = [sign_in('ada', 'ada-password-1', ' ' + first.lower().replace('-', ' - ') + ' '),
                 sign_in('ada', 'ada-password-1', first)]
        results.add('twostep: a recovery code signs in once (in any case, with spaces), and is used up',
                    [code_of(x) for x in tries] == ['signed in', 'code_wanted'] and value(call('codesLeft', 'ada')) == 9,
                    ' / '.join(map(str, tries)))
        ada = tries[0] if isinstance(tries[0], dict) else {}
        a = call('newCodes', 'nonsense', who=ada)
        b = call('newCodes', codes[1], who=ada)
        fresh = (value(b) or '').split('\n') if b.status == 200 else []
        c = sign_in('ada', 'ada-password-1', codes[2])
        d = sign_in('ada', 'ada-password-1', fresh[0] if fresh else 'x')
        results.add('twostep: new recovery codes need a code, and end the ones before them',
                    a.code == 'bad_code' and len(fresh) == 10 and not set(fresh) & set(codes)
                    and code_of(c) == 'code_wanted' and code_of(d) == 'signed in' and value(call('codesLeft', 'ada')) == 9,
                    ' / '.join(map(str, (a, b, c, d))))

        # a new key, for a new phone
        cyd = sign_in('cyd', 'cyd-password-1')
        sc = (value(call('twoStepBegin', who=cyd)) or {}).get('secret') or ''
        steady_step()
        cyd_codes = (value(call('twoStepConfirm', totp(sc), who=cyd)) or '').split('\n')
        sc2 = (value(call('twoStepBegin', who=cyd)) or {}).get('secret') or ''
        steady_step()
        a = sign_in('cyd', 'cyd-password-1', totp(sc, steps=1))
        b = call('twoStepConfirm', totp(sc2), who=cyd)
        cyd_new = (value(b) or '').split('\n') if b.status == 200 else []
        c = sign_in('cyd', 'cyd-password-1', cyd_codes[0])
        steady_step()
        d = sign_in('cyd', 'cyd-password-1', totp(sc))
        e = sign_in('cyd', 'cyd-password-1', cyd_new[0] if cyd_new else 'x')
        results.add('twostep: the old key holds while a new one waits; once the new one is on, the old key and its '
                    'recovery codes no longer work', code_of(a) == 'signed in' and len(cyd_new) == 10
                    and code_of(c) == 'code_wanted' and code_of(d) == 'code_wanted' and code_of(e) == 'signed in',
                    ' / '.join(map(str, (a, b, c, d, e))))

        # a key that waits ends at the fifth wrong code, and when it is old
        dee = sign_in('dee', 'dee-password-1')
        sd = (value(call('twoStepBegin', who=dee)) or {}).get('secret') or ''
        steady_step()
        bad = str((int(totp(sd)) + 500000) % 1000000).zfill(6)
        wrongs = [call('twoStepConfirm', bad, who=dee).code for _ in range(5)]
        a = call('twoStepConfirm', totp(sd), who=dee)
        results.add('twostep: the fifth wrong code ends the key that waits', wrongs == ['bad_code'] * 5 and a.code == 'bad_code'
                    and value(call('hasTwoStep', 'dee')) is False, '%s %s' % (wrongs, a))

        # tries
        clear_of_window_end(600, 60)
        eli = sign_in('eli', 'eli-password-1', page='/three.lc')
        se = (value(call('twoStepBegin', who=eli, page='/three.lc')) or {}).get('secret') or ''
        steady_step()
        eli_codes = (value(call('twoStepConfirm', totp(se), who=eli, page='/three.lc')) or '').split('\n')
        bad = str((int(totp(se, steps=1)) + 500000) % 1000000).zfill(6)
        wrongs = [code_of(sign_in('eli', 'eli-password-1', bad, page='/three.lc')) for _ in range(3)]
        steady_step()
        a = sign_in('eli', 'eli-password-1', totp(se, steps=1), page='/three.lc')
        b = sign_in('eli', 'eli-password-1', eli_codes[0], page='/three.lc')
        results.add('twostep: wrong codes are counted with the wrong passwords: past signInTries even the right code is refused',
                    wrongs == ['code_wanted'] * 3 and code_of(a) == 'sign_in_failed' and code_of(b) == 'sign_in_failed'
                    and value(call('codesLeft', 'eli')) == 10, '%s / %s / %s' % (wrongs, a, b))
        clear_of_window_end(600, 60)
        fay = sign_in('fay', 'fay-password-1', page='/three.lc')
        sf = (value(call('twoStepBegin', who=fay, page='/three.lc')) or {}).get('secret') or ''
        steady_step()
        call('twoStepConfirm', totp(sf), who=fay, page='/three.lc')
        wrongs = [code_of(sign_in('fay', 'fay-password-1', 'AAAAA-AAAAA', page='/three.lc')) for _ in range(2)]
        a = sign_in('fay', 'fay-password-1', totp(sf, steps=1), page='/three.lc')
        b = sign_in('fay', 'fay-password-1', 'AAAAA-AAAAA', page='/three.lc')
        c = sign_in('fay', 'fay-password-1', 'AAAAA-AAAAA', page='/three.lc')
        results.add('twostep: a right code takes its try out of the count again',
                    wrongs == ['code_wanted'] * 2 and code_of(a) == 'signed in' and code_of(b) == 'code_wanted'
                    and code_of(c) == 'sign_in_failed', '%s / %s / %s / %s' % (wrongs, a, b, c))

        # turning it off
        bea = sign_in('bea', 'bea-password-1', bea_codes[0])
        a = call('twoStepOff', '123', who=bea) if isinstance(bea, dict) else bea
        b = call('wantedAfter', 'bea', 'bea-password-1', '')
        results.add('twostep: turning it off needs a code', a.code == 'bad_code' and value(b) is True, '%s / %s' % (a, b))
        a = call('twoStepOff', bea_codes[1], who=bea)
        b = call('signInOld', 'bea', 'bea-password-1')
        results.add('twostep: with one it is off, and the password alone signs in again',
                    a.status == 200 and value(call('hasTwoStep', 'bea')) is False and b.status == 200
                    and value(call('codesLeft', 'bea')) == 0 and 'twoStep' not in (value(call('info', 'bea')) or {}), '%s / %s' % (a, b))
        a = call('offFor', 'cyd')
        b = call('offFor', 'nobody')
        c = call('signInOld', 'cyd', 'cyd-password-1')
        results.add('twostep: remoteUserTwoStepOff turns another\'s off (for an admin); no_user for nobody',
                    value(a) == '' and value(b) == 'no_user' and c.status == 200, '%s / %s / %s' % (a, b, c))

        # what cannot have it
        call('disableUser', 'fay')
        a = call('beginFor', 'fay')
        b = call('beginFor', 'nobody')
        c = call('newCodesFor', 'bea')
        results.add('twostep: no key for a disabled user or nobody; no recovery codes with it off',
                    value(a) == '' and value(b) == '' and value(c) == '', '%s / %s / %s' % (a, b, c))
        a = call('twoStepBegin')
        refused(results, 'twostep: nobody signed in begins nothing', a, 401, 'sign_in')

        # a key that waits too long ends (codeLifetime, at its least a minute)
        time.sleep(max(0, 62 - (time.time() - short_since)))
        steady_step()
        a = call('confirmFor', 'gus', totp(sg.get('secret') or 'AAAA'), page='/short.lc')
        results.add('twostep: a key not confirmed within codeLifetime ends', value(a) == '' and sg.get('secret')
                    and value(call('hasTwoStep', 'gus')) is False, str(a))
    finally:
        t.close()


APIKEYS_APP = os.path.join(HERE, 'remote-check', 'apikeys-app.livecodescript')
APIKEYS_PAGE = """<?lc
set the errorMode to "stderr"
start using stack "../private/jsoncodec.livecodescript"
start using stack "../private/beyond-remote-server.livecodescript"
remoteApp "../private/apikeys-app.livecodescript"
remoteExpose "signUp,signIn,publicCall,setPasswordFor,disableUser,enableUser,removeUser,keysFor,makeKeyFor,endKeyFor,info"
remoteExpose "whoAmI,listOrders,addOrder,makeKey,myKeys,endKey,endAll,changePassword,leave,leaveEverywhere", "signedIn"
remoteExpose "adminOnly", "role:admin"
remoteSetOption "rateLimit", "0"
remoteSetOption "passwordRounds", 100000
remoteSetOption "clientAddressHeader", "X-Forwarded-For"
remoteSetOption "auditFile", "%s"
remoteAdmin
remoteServe
?>
"""


# Changes one value of a record of the library's own stores (no
# application may read them), in its file: three lines, then the array.
# RECORD is the file, FIELD the key, VALUE what it becomes.
RECORD_SET_PAGE = """<?lc
local tData, tHead, tRecord, tAt
put url ("binfile:" & $RECORD) into tData
put 0 into tAt
repeat 3
   put tAt + byteOffset(numToByte(10), tData, tAt) into tAt
end repeat
put byte 1 to tAt of tData into tHead
put arrayDecode(byte tAt + 1 to -1 of tData) into tRecord
if tRecord is an array then
   if the number of items of $FIELD is 3 then
      put $VALUE into tRecord[item 1 of $FIELD][item 2 of $FIELD][item 3 of $FIELD]
   else if $FIELD contains "," then
      put $VALUE into tRecord[item 1 of $FIELD][item 2 of $FIELD]
   else
      put $VALUE into tRecord[$FIELD]
   end if
   put tHead & arrayEncode(tRecord) into url ("binfile:" & $RECORD)
   put "set"
end if
?>
"""


def record_set(engine, private, path, field, value):
    """Sets a value of a record of the library's store, as a store put
    back from an old backup, or a write the check makes by hand, would.
    A field "a,b" is the value b of the array a, and "a,b,c" one deeper."""
    with open(os.path.join(private, 'record-set.lc'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(RECORD_SET_PAGE)
    done = subprocess.run([engine, 'record-set.lc'], cwd=private,
                          env=dict(os.environ, RECORD=path.replace('\\', '/'), FIELD=field, VALUE=str(value)),
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=120)
    return done.stdout.decode('utf-8', 'replace') == 'set'


RECORD_GET_PAGE = """<?lc
local tData, tRecord, tAt, tKey, tPart
put url ("binfile:" & $RECORD) into tData
put 0 into tAt
repeat 3
   put tAt + byteOffset(numToByte(10), tData, tAt) into tAt
end repeat
put arrayDecode(byte tAt + 1 to -1 of tData) into tRecord
repeat for each item tKey in $FIELD
   if tRecord is not an array then exit repeat
   put tRecord[tKey] into tPart
   put tPart into tRecord
end repeat
if tRecord is not an array then put the seconds & "," & tRecord
?>
"""


def record_get(engine, private, path, fields):
    """A value of a record of the library's store, by the keys to it
    ("codes,signin,until"), with the seconds of the moment it was read:
    (seconds, value), or None when there is no such value."""
    with open(os.path.join(private, 'record-get.lc'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(RECORD_GET_PAGE)
    done = subprocess.run([engine, 'record-get.lc'], cwd=private,
                          env=dict(os.environ, RECORD=path.replace('\\', '/'), FIELD=fields),
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=120)
    got = done.stdout.decode('utf-8', 'replace').strip().split(',', 1)
    return (int(got[0]), got[1]) if len(got) == 2 and got[0].isdigit() else None


def apikeys_extras(kit):
    """The page of check_apikeys beside the sample, for the Python
    client's keys for programs."""
    shutil.copyfile(APIKEYS_APP, os.path.join(kit, 'private', 'apikeys-app.livecodescript'))
    audit = os.path.join(kit, 'private', 'state', 'audit.txt')
    with open(os.path.join(kit, 'site', 'a.lc'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(APIKEYS_PAGE % audit.replace('\\', '/'))


def check_apikeys(engine, work, results, repo):
    """Keys for programs (remoteUserApiKeyMake and the rest): a call that
    comes with one is its user's, held to the calls and the days it was
    made for, never an admin screen's; kept as a hash; ended one at a
    time or all together, and with a removed user; untouched by a
    sign-out or a new password; refused while its user is disabled."""
    t = TryOut(engine, work, 'kit-apikeys', repo)
    try:
        port = t.port
        apikeys_extras(t.kit)
        audit = os.path.join(t.kit, 'private', 'state', 'audit.txt')

        def call(name, *params, **kw):
            who = kw.get('who') or {}
            headers = {'X-Forwarded-For': kw.get('address', '198.51.100.1')}
            if 'key' in who:
                # (a program sends the key alone, as a sign-in token is sent)
                headers['X-Beyond-Token'] = who['key']
                if who.get('auth'):
                    headers['X-Beyond-Remote-Auth'] = 'token'
                return send(port, path='/a.lc', call=name, params=list(params), headers=headers)
            return send(port, path='/a.lc', call=name, params=list(params), headers=headers,
                        cookie=who.get('cookie'), token=who.get('csrf'))

        def value(a):
            return (a.json or {}).get('result') if a.status == 200 else 'status %s: %s' % (a.status, a)

        def sign_in(name):
            a = call('signIn', name, name + '-password-1')
            return {'cookie': session_cookie(a)[0], 'csrf': (a.json or {}).get('csrf')}

        for name, roles in (('ada', ''), ('bob', ''), ('root', 'admin')):
            call('signUp', name, name + '-password-1', roles)
        ada = sign_in('ada')

        # making one
        made = value(call('makeKey', 'The order script', 'listOrders, addOrder ,listOrders', 30, who=ada))
        made = made if isinstance(made, dict) else {}
        key = made.get('key') or ''
        results.add('apikeys: a key is "brk_" and 64 digits, shown once with its id, label, calls and days',
                    re.match(r'^brk_k[0-9a-f]{63}\Z', key) is not None and made.get('id') == key[4:20]
                    and made.get('label') == 'The order script' and made.get('calls') == 'listOrders,addOrder'
                    and abs(made.get('until', 0) - (time.time() + 30 * 86400)) < 120, str(made))
        some = {'key': key}
        a = call('listOrders', who=some)
        b = call('addOrder', 'tea', who=dict(some, auth=True))
        results.add('apikeys: a call that comes with it is its user\'s, and says which key it came with',
                    value(a) == {'user': 'ada', 'key': made.get('id')} and value(b) == 'ada ordered tea', '%s / %s' % (a, b))
        a = call('whoAmI', who=some)
        b = call('publicCall', who=some)
        refused(results, 'apikeys: a key held to some calls is refused any other', a, 403, 'forbidden')
        results.add('apikeys: a call anyone may make too', b.status == 403 and b.code == 'forbidden', str(b))
        state = os.path.join(t.kit, 'private', 'state')
        kept = ''
        for top, _, files in os.walk(state):
            for f in files:
                with open(os.path.join(top, f), 'rb') as fh:
                    kept += fh.read().decode('latin-1')
        results.add('apikeys: a key is kept as its hash alone', key[20:] not in kept and key not in kept
                    and hashlib.sha256(key.encode()).hexdigest() in kept, '')

        # a key for any call
        made2 = value(call('makeKey', 'Everything', '', '', who=ada))
        made2 = made2 if isinstance(made2, dict) else {}
        every = {'key': made2.get('key') or ''}
        a = call('whoAmI', who=every)
        b = call('adminOnly', who=every)
        results.add('apikeys: a key for any call makes the user\'s calls, and their role is still asked',
                    value(a) == 'ada' and b.status == 403 and made2.get('until') in (None, '') and made2.get('calls') in (None, ''),
                    '%s / %s / %s' % (made2, a, b))
        root = sign_in('root')
        rk = {'key': (value(call('makeKey', 'root', '', '', who=root)) or {}).get('key', '')}
        a = call('adminOnly', who=rk)
        b = call('remoteAdminHome', {}, who=rk)
        c = call('remoteAdminUsers', {}, who=rk)
        results.add('apikeys: an admin\'s key makes the admin\'s calls, never the admin screens\'',
                    value(a) == 'admin root' and b.status == 403 and c.status == 403 and c.code == 'forbidden',
                    '%s / %s / %s' % (a, b, c))
        a = call('makeKey', 'another', '', '', who=every)
        b = call('changePassword', 'new-password-9', who=every)
        results.add('apikeys: a call that came with a key makes no key, and remoteApiKey lets a handler refuse one',
                    a.code == 'not_with_a_key' and b.code == 'forbidden', '%s / %s' % (a, b))

        # what is not a key
        bad = [key[:-1] + ('0' if key[-1] != '0' else '1'), key[:20] + '0' * 48, 'brk_' + 'k' + '0' * 63, key.upper(), key + '0',
               'brk_' + key[5:]]
        codes = [call('listOrders', who={'key': b_}).status for b_ in bad]
        results.add('apikeys: a key changed in a digit, made up, or of another form is nobody\'s', codes == [401] * len(bad), str(codes))

        # the list
        listed = value(call('myKeys', who=ada))
        # (an array by number goes as a JSON list)
        rows = [r if isinstance(r, dict) else {} for r in listed] if isinstance(listed, list) else []
        results.add('apikeys: a user\'s keys are listed newest first, with when each was last used, and never the key',
                    [r.get('id') for r in rows] == [made2.get('id'), made.get('id')]
                    and rows[1].get('label') == 'The order script' and abs((rows[1].get('used') or 0) - time.time()) < 120
                    and all('key' not in r and 'hash' not in r for r in rows) and key not in str(listed)
                    and 'apiKeys' not in (value(call('info', 'ada')) or {}), str(listed))

        # a key that has run out
        made3 = value(call('makeKey', 'For a day', '', 1, who=ada))
        made3 = made3 if isinstance(made3, dict) else {}
        day = {'key': made3.get('key') or ''}
        a = call('whoAmI', who=day)
        keys_store = os.path.join(state, 'store', hashlib.sha1(b'remote.apikeys').hexdigest())
        users_store = os.path.join(state, 'store', hashlib.sha1(b'remote.users').hexdigest())

        def key_record(ident):
            return os.path.join(keys_store, hashlib.sha1((ident or '').encode()).hexdigest() + '.rec')

        record = key_record(made3.get('id'))
        private = os.path.join(t.kit, 'private')
        aged = record_set(engine, private, record, 'until', int(time.time()) - 5)
        b = call('whoAmI', who=day)
        ids = [r.get('id') for r in (value(call('myKeys', who=ada)) or []) if isinstance(r, dict)]
        call('makeKey', 'Another', '', '', who=ada)
        results.add('apikeys: a key held to some days holds until then, is nobody\'s after, is not listed, '
                    'and its record goes at the next key made', value(a) == 'ada' and aged and b.status == 401
                    and made3.get('id') not in ids and len(ids) == 2 and not os.path.exists(record),
                    '%s / %r / %s / %s' % (a, aged, b, ids))

        # what leaves it as it is
        a = call('leave', who=every)
        b = call('whoAmI', who=every)
        call('leaveEverywhere', who=sign_in('ada'))
        c = call('whoAmI', who=every)
        call('setPasswordFor', 'ada', 'ada-password-2')
        d = call('listOrders', who=some)
        results.add('apikeys: a sign-out leaves the rest of the call nobody\'s and the key as it was; so do signing out '
                    'everywhere and a new password', value(a) == '' and value(b) == 'ada' and value(c) == 'ada'
                    and (value(d) or {}).get('user') == 'ada', ' / '.join(map(str, (a, b, c, d))))
        call('disableUser', 'ada')
        a = call('listOrders', who=some)
        call('enableUser', 'ada')
        b = call('listOrders', who=some)
        results.add('apikeys: refused while its user is disabled, and good again once enabled',
                    a.status == 401 and (value(b) or {}).get('user') == 'ada', '%s / %s' % (a, b))

        # ending
        ada = {}
        a = call('signIn', 'ada', 'ada-password-2')
        ada = {'cookie': session_cookie(a)[0], 'csrf': (a.json or {}).get('csrf')}
        with open(key_record(made.get('id')), 'rb') as f:
            kept_record = f.read()
        a = call('endKey', made.get('id'), who=ada)
        b = call('listOrders', who=some)
        c = call('whoAmI', who=every)
        d = call('endKey', made.get('id'), who=ada)
        e = call('endKeyFor', 'bob', made2.get('id'))
        results.add('apikeys: a key ended is nobody\'s; another key is not; one cannot be ended twice, nor by another user',
                    value(a) == '' and b.status == 401 and value(c) == 'ada' and value(d) == 'no_key' and value(e) == 'no_key',
                    ' / '.join(map(str, (a, b, c, d, e))))
        # (its record put back, as an old backup would: the user's own list
        # of keys still says it is ended)
        with open(key_record(made.get('id')), 'wb') as f:
            f.write(kept_record)
        a = call('listOrders', who=some)
        results.add('apikeys: a key ended stays ended when its record comes back from an old backup', a.status == 401, str(a))
        os.remove(key_record(made.get('id')))
        a = call('endAll', who=ada)
        b = call('whoAmI', who=every)
        results.add('apikeys: every key of a user is ended at once', value(a) == '' and b.status == 401
                    and value(call('myKeys', who=ada)) in ('', None, {}, []), '%s / %s' % (a, b))

        # words
        words = [value(call('makeKeyFor', 'nobody', 'x', '', '')), value(call('makeKeyFor', 'bob', 'x', 'not a name!', '')),
                 value(call('makeKeyFor', 'bob', 'x', '', '0')), value(call('makeKeyFor', 'bob', 'x', '', 'soon'))]
        call('disableUser', 'bob')
        words.append(value(call('makeKeyFor', 'bob', 'x', '', '')))
        call('enableUser', 'bob')
        results.add('apikeys: no key for nobody, a disabled user, a call that is not a name, or days that are not a count',
                    words == ['no_user', 'bad_calls', 'bad_days', 'bad_days', 'no_user'], str(words))
        made = [value(call('makeKeyFor', 'bob', 'key %d' % n, '', '')) for n in range(50)]
        over = value(call('makeKeyFor', 'bob', 'one too many', '', ''))
        first = made[0] if isinstance(made[0], dict) else {}
        call('endKeyFor', 'bob', first.get('id'))
        again = value(call('makeKeyFor', 'bob', 'in its place', '', ''))
        results.add('apikeys: fifty keys a user, and one more once one is ended',
                    all(isinstance(m, dict) for m in made) and over == 'too_many_keys' and isinstance(again, dict),
                    '%s / %s' % (over, str(again)[:100]))

        # a removed user's go with them
        bk = {'key': (again if isinstance(again, dict) else {}).get('key', '')}
        bk_id = bk['key'][4:20]
        a = call('whoAmI', who=bk)
        with open(key_record(bk_id), 'rb') as f:
            kept_record = f.read()
        call('removeUser', 'bob')
        call('signUp', 'bob', 'bob-password-1', '')
        b = call('whoAmI', who=bk)
        # (and were its record, and its id in the new user's list, put
        # back by hand, it would still be the user before's)
        folder = keys_store
        left = os.listdir(folder) if os.path.isdir(folder) else []
        with open(key_record(bk_id), 'wb') as f:
            f.write(kept_record)
        listed = record_set(engine, private, os.path.join(users_store, hashlib.sha1(b'bob').hexdigest() + '.rec'), 'apiKeys', bk_id)
        c = call('whoAmI', who=bk)
        call('endKeyFor', 'bob', bk_id)
        results.add('apikeys: a removed user\'s keys end with them, and are nobody\'s when the name is taken again',
                    value(a) == 'bob' and b.status == 401 and len([n for n in left if n.endswith('.rec')]) == 1
                    and listed and c.status == 401, '%s / %s / %s / %s' % (a, b, c, left))

        # the sign-in tokens of before, and the audit
        a = send(port, path='/a.lc', call='signIn', params=['root', 'root-password-1'],
                 headers={'X-Beyond-Remote-Auth': 'token', 'X-Forwarded-For': '198.51.100.2'})
        token = (a.json or {}).get('token') or ''
        b = send(port, path='/a.lc', call='listOrders', headers={'X-Beyond-Token': token, 'X-Forwarded-For': '198.51.100.2'})
        results.add('apikeys: a sign-in token is what it was, and no key', re.match(r'^[0-9a-f]{64}\Z', token) is not None
                    and value(b) == {'user': 'root', 'key': ''}, '%s / %s' % (a, b))
        try:
            with open(audit, encoding='utf-8') as f:
                lines = f.read().splitlines()
        except OSError:
            lines = []
        results.add('apikeys: the audit says which key a call came with',
                    any(l.split('\t')[2:4] == ['adminOnly', 'root (key %s)' % rk['key'][4:20]] for l in lines)
                    and any(l.split('\t')[2:4] == ['listOrders', 'root'] for l in lines), '\n'.join(lines[-5:]))
    finally:
        t.close()


def check_mailcode(engine, work, results, repo):
    """Signing in by a mailed code (remoteUserSendSignInCode,
    remoteUserSignInByCode): only to a confirmed address, once, within a
    quarter of an hour, the fifth wrong code ending it; and the code of
    two-step sign-in asked for as well, with the mailed code held."""
    import email
    t = TryOut(engine, work, 'kit-mailcode', repo)
    try:
        port = t.port
        shutil.copyfile(TWOSTEP_APP, os.path.join(t.kit, 'private', 'twostep-app.livecodescript'))
        mailfile = os.path.join(t.kit, 'private', 'state', 'mail.txt')
        mail = ('remoteExpose "setEmailFor,confirmEmailFor,askCode,signInByCode,signInCodeFor"\n'
                'remoteSetOption "mailFrom", "no-reply@example.org"\nremoteSetOption "mailFile", "%s"\n'
                % mailfile.replace('\\', '/'))
        for name, extra in (('a.lc', mail), ('nomail.lc', 'remoteExpose "askCode"\n'),
                            ('long.lc', mail + 'remoteSetOption "codeLifetime", 7200'),
                            ('short.lc', mail + 'remoteSetOption "codeLifetime", 300')):
            with open(os.path.join(t.kit, 'site', name), 'w', encoding='utf-8', newline='\n') as f:
                f.write(TWOSTEP_PAGE % extra)

        def call(name, *params, **kw):
            who = kw.get('who') or {}
            return send(port, path=kw.get('page', '/a.lc'), call=name, params=list(params),
                        headers={'X-Forwarded-For': kw.get('address', '198.51.100.1')},
                        cookie=who.get('cookie'), token=who.get('csrf'))

        def value(a):
            return (a.json or {}).get('result') if a.status == 200 else 'status %s: %s' % (a.status, a)

        def letters():
            try:
                with open(mailfile, 'rb') as f:
                    return [email.message_from_bytes(part.split(b'\n', 1)[1]) for part in f.read().split(b'From beyond-remote ')[1:]]
            except OSError:
                return []

        def code_in(letter):
            body = letter.get_payload(decode=True).decode('utf-8', 'replace') if letter else ''
            m = re.search(r'The code is: ([A-Z0-9]{5}-[A-Z0-9]{5})', body)
            return m.group(1) if m else ''

        for name in ('ann', 'ben', 'cal', 'dot'):
            call('signUp', name, name + '-password-1')
        call('setEmailFor', 'ann', 'ann@example.org')
        call('setEmailFor', 'ben', 'ben@example.org')
        call('confirmEmailFor', 'ann')
        call('setEmailFor', 'cal', 'cal@example.org')
        call('confirmEmailFor', 'cal')
        call('setEmailFor', 'dot', 'dot@example.org')
        call('confirmEmailFor', 'dot')

        said = [value(call('askCode', n)) for n in ('ann', 'ben', 'nobody', 'cal')]
        sent = letters()
        results.add('mailcode: a code is mailed to a confirmed address alone; the answer is the same for an address '
                    'not confirmed and for nobody', said == ['', '', '', ''] and [m['To'] for m in sent]
                    == ['ann@example.org', 'cal@example.org'] and all(code_in(m) for m in sent),
                    '%s / %s' % (said, [m['To'] for m in sent]))
        body = sent[0].get_payload(decode=True).decode('utf-8', 'replace') if sent else ''
        results.add('mailcode: the letter says what the code is for, and for a quarter of an hour',
                    sent and sent[0]['Subject'] == 'Your Check App sign-in code' and 'for 15 minutes' in body
                    and 'sign in as ann at Check App' in body, body[:400])
        a = call('askCode', 'ann', page='/nomail.lc')
        results.add('mailcode: with no sender set the answer says so', value(a) == 'no_sender', str(a))

        code = code_in(sent[0]) if sent else ''
        a = call('signInByCode', 'ann', 'WRONG-CODE')
        b = call('signInByCode', 'ann', ' ' + code.lower().replace('-', ' - ') + ' ')
        c = call('whoAmI', who={'cookie': session_cookie(b)[0], 'csrf': (b.json or {}).get('csrf')})
        d = call('signInByCode', 'ann', code)
        results.add('mailcode: the code signs in once (in any case, with spaces); a wrong one does not',
                    a.code == 'bad_code' and value(b) == 'ann' and value(c) == 'ann' and d.code == 'bad_code',
                    ' / '.join(map(str, (a, b, c, d))))
        a = call('signInByCode', 'ben', value(call('signInCodeFor', 'ben')) or 'x')
        results.add('mailcode: no code for an address not confirmed', value(call('signInCodeFor', 'ben')) == ''
                    and a.code == 'bad_code', str(a))
        first = value(call('signInCodeFor', 'cal'))
        second = value(call('signInCodeFor', 'cal'))
        a = call('signInByCode', 'cal', first)
        wrongs = [call('signInByCode', 'cal', 'AAAAA-AAAAA').code for _ in range(4)]
        b = call('signInByCode', 'cal', second)
        results.add('mailcode: a new code ends the one before, and the fifth wrong code ends the code',
                    a.code == 'bad_code' and wrongs == ['bad_code'] * 4 and b.code == 'bad_code', '%s %s %s' % (a, wrongs, b))
        call('disableUser', 'cal')
        a = call('signInByCode', 'cal', value(call('signInCodeFor', 'cal')) or 'x')
        results.add('mailcode: a disabled user has no code', value(call('signInCodeFor', 'cal')) == '' and a.code == 'bad_code', str(a))

        # two-step sign-in as well
        dot_in = call('signIn', 'dot', 'dot-password-1')
        dot = {'cookie': session_cookie(dot_in)[0], 'csrf': (dot_in.json or {}).get('csrf')}
        sd = (value(call('twoStepBegin', who=dot)) or {}).get('secret') or ''
        steady_step()
        call('twoStepConfirm', totp(sd), who=dot)
        code = value(call('signInCodeFor', 'dot'))
        steady_step()
        # (a wrong mailed code while the right one waits, with no code of the app and with the right one)
        w = call('signInByCode', 'dot', 'WRONG-CODE', '')
        x = call('signInByCode', 'dot', 'WRONG-CODE', totp(sd, steps=1))
        a = call('signInByCode', 'dot', code)
        b = call('signInByCode', 'dot', code, '000000' if totp(sd, steps=1) != '000000' else '111111')
        c = call('signInByCode', 'dot', code, totp(sd, steps=1))
        d = call('signInByCode', 'dot', code, totp(sd, steps=1))
        e = call('signInByCode', 'dot', 'WRONG-CODE', '')
        results.add('mailcode: for a user who has two-step on, the code of their app is wanted as well, and the mailed code '
                    'holds until both are given; a wrong mailed code never says so, nor uses up the code of the app',
                    w.code == 'bad_code' and x.code == 'bad_code' and a.code == 'code_wanted' and b.code == 'code_wanted'
                    and value(c) == 'dot' and d.code == 'bad_code' and e.code == 'bad_code',
                    ' / '.join(map(str, (w, x, a, b, c, d, e))))

        # how long: what the letter says, and what is kept
        ann_codes, kept = [], []
        ann = os.path.join(t.kit, 'private', 'state', 'store', hashlib.sha1(b'remote.users').hexdigest(),
                           hashlib.sha1(b'ann').hexdigest() + '.rec')
        for page in ('/long.lc', '/short.lc'):
            before = len(letters())
            call('askCode', 'ann', page=page)
            got = letters()[before:]
            ann_codes.append(got[0].get_payload(decode=True).decode('utf-8', 'replace') if got else '')
            at = record_get(engine, os.path.join(t.kit, 'private'), ann, 'codes,signin,until')
            kept.append(int(at[1]) - at[0] if at and at[1].isdigit() else None)
        results.add('mailcode: a quarter of an hour, or codeLifetime when that is shorter',
                    'for 15 minutes' in ann_codes[0] and 'for 5 minutes' in ann_codes[1]
                    and kept[0] is not None and 880 <= kept[0] <= 900 and kept[1] is not None and 280 <= kept[1] <= 300,
                    '%s / %s' % (kept, [x[-120:] for x in ann_codes]))
    finally:
        t.close()


SIGNINS_APP = os.path.join(HERE, 'remote-check', 'signins-app.livecodescript')
SIGNINS_PAGE = """<?lc
set the errorMode to "stderr"
start using stack "../private/jsoncodec.livecodescript"
start using stack "../private/beyond-remote-server.livecodescript"
remoteApp "../private/signins-app.livecodescript"
remoteExpose "signUp,signIn,signInAs,signInsFor,endFor,setPasswordFor,removeUser,inAndOut,twiceIn"
remoteExpose "whoAmI,mySignIns,myId,endSignIn,leave,leaveEverywhere,asBefore", "signedIn"
remoteSetOption "rateLimit", "0"
remoteSetOption "passwordRounds", 100000
remoteSetOption "clientAddressHeader", "X-Forwarded-For"
remoteServe
?>
"""


def check_signins(engine, work, results, repo):
    """Where a user is signed in (remoteSignIns, remoteSignInEnd,
    remoteSignInId): every sign-in listed with where and with what, none
    of it a way in; one ended on its own, a session signed out and a
    token taken away; gone from the list with a sign-out, with signing
    out everywhere and with a removed user; a session unused past its
    lifetime gone; fifty at most; and a sign-in from before the list
    left as it was."""
    t = TryOut(engine, work, 'kit-signins', repo)
    try:
        port = t.port
        shutil.copyfile(SIGNINS_APP, os.path.join(t.kit, 'private', 'signins-app.livecodescript'))
        with open(os.path.join(t.kit, 'site', 'a.lc'), 'w', encoding='utf-8', newline='\n') as f:
            f.write(SIGNINS_PAGE)
        private = os.path.join(t.kit, 'private')
        state = os.path.join(private, 'state')
        signins = os.path.join(state, 'store', hashlib.sha1(b'remote.signins').hexdigest())
        tokens = os.path.join(state, 'tokens')

        def record(name):
            return os.path.join(signins, hashlib.sha1(name.lower().encode('utf-8')).hexdigest() + '.rec')

        def call(name, *params, **kw):
            who = kw.get('who') or {}
            headers = {'X-Forwarded-For': kw.get('address', '198.51.100.1')}
            if kw.get('agent'):
                headers['User-Agent'] = kw['agent']
            if who.get('bearer') or kw.get('token'):
                headers['X-Beyond-Remote-Auth'] = 'token'
                if who.get('bearer'):
                    headers['X-Beyond-Token'] = who['bearer']
                return send(port, path='/a.lc', call=name, params=list(params), headers=headers)
            return send(port, path='/a.lc', call=name, params=list(params), headers=headers,
                        cookie=who.get('cookie'), token=who.get('csrf'))

        def value(a):
            return (a.json or {}).get('result') if a.status == 200 else 'status %s: %s' % (a.status, a)

        def browser(name, password, **kw):
            a = call('signIn', name, password, **kw)
            return {'cookie': session_cookie(a)[0], 'csrf': (a.json or {}).get('csrf')}

        def app(name, password, **kw):
            a = call('signIn', name, password, token=True, **kw)
            return {'bearer': (a.json or {}).get('token') or ''}

        def listed(who):
            got = value(call('mySignIns', who=who))
            return got if isinstance(got, list) else []

        def ids(rows):
            return [r.get('id') for r in rows if isinstance(r, dict)]

        for name in ('ann', 'bob', 'cal'):
            call('signUp', name, name + '-password-1')

        now = int(time.time())
        ann_b = browser('ann', 'ann-password-1', agent='Firefox/150.0', address='198.51.100.20')
        ann_t = app('ann', 'ann-password-1', agent='NotesApp/2.1', address='203.0.113.5')
        from_b, from_t = listed(ann_b), listed(ann_t)
        mine_b, mine_t = value(call('myId', who=ann_b)), value(call('myId', who=ann_t))
        by_kind = dict((r.get('kind'), r) for r in from_b if isinstance(r, dict))
        results.add('signins: a sign-in is listed with where, when and with what, the one a request came with marked',
                    len(from_b) == 2 and set(by_kind) == {'session', 'token'}
                    and all(re.match(r'^s[0-9a-f]{15}$', i or '') for i in ids(from_b))
                    and by_kind['session'].get('address') == '198.51.100.20' and by_kind['session'].get('agent') == 'Firefox/150.0'
                    and by_kind['token'].get('address') == '203.0.113.5' and by_kind['token'].get('agent') == 'NotesApp/2.1'
                    and all(abs(r.get('at', 0) - now) < 60 and r.get('seen') == r.get('at') for r in from_b)
                    and [r.get('current') for r in from_b if r.get('id') == mine_b] == [True]
                    and [r.get('current') for r in from_b if r.get('id') != mine_b] == [False]
                    and by_kind['session'].get('id') == mine_b and by_kind['token'].get('id') == mine_t
                    and [r.get('current') for r in from_t if r.get('id') == mine_t] == [True],
                    '%s / %s / %s %s' % (from_b, from_t, mine_b, mine_t))
        # (the last use is written once the one kept is five minutes old)
        aged = [record_set(engine, private, record('ann'), i + ',seen', int(time.time()) - 400) for i in (mine_b, mine_t)]
        a = value(call('whoAmI', who=ann_b, address='198.51.100.99'))
        b = value(call('whoAmI', who=ann_t, address='203.0.113.99'))
        rows = dict((r.get('id'), r) for r in listed(ann_b))
        results.add('signins: a sign-in used again is seen again, from where it was used',
                    aged == [True, True] and a == 'ann' and b == 'ann'
                    and all(abs(rows.get(i, {}).get('seen', 0) - time.time()) < 60 for i in (mine_b, mine_t))
                    and rows.get(mine_b, {}).get('address') == '198.51.100.99'
                    and rows.get(mine_t, {}).get('address') == '203.0.113.99', str(rows))
        with open(record('ann'), 'rb') as f:
            kept = f.read()
        results.add('signins: what is kept of them is no way in: neither the token nor the session\'s id',
                    ann_t['bearer'].encode() not in kept and ann_b['cookie'].split('=', 1)[1].encode() not in kept
                    and len(ann_t['bearer']) == 64, str(kept[:200]))

        # ending one
        a = value(call('endSignIn', mine_t, who=ann_b))
        b = call('whoAmI', who=ann_t)
        results.add('signins: ending a token\'s sign-in takes the token away, and the browser stays in',
                    a == '|ann' and b.status == 401 and ids(listed(ann_b)) == [mine_b]
                    and len(os.listdir(tokens)) == 0, '%s / %s' % (a, b))
        ann_b2 = browser('ann', 'ann-password-1', address='198.51.100.21')
        mine_b2 = value(call('myId', who=ann_b2))
        a = value(call('endSignIn', mine_b, who=ann_b2))
        b, c = call('whoAmI', who=ann_b), call('whoAmI', who=ann_b2)
        results.add('signins: ending a session\'s sign-in signs that browser out, and only it',
                    a == '|ann' and b.status == 401 and value(c) == 'ann' and ids(listed(ann_b2)) == [mine_b2], '%s / %s / %s' % (a, b, c))
        bob_b = browser('bob', 'bob-password-1')
        bob_id = value(call('myId', who=bob_b))
        a = [value(call('endSignIn', x, who=ann_b2)) for x in (bob_id, 'x', 's' + '0' * 15, '')]
        results.add('signins: one user cannot end another\'s sign-in, nor one that is none',
                    a == ['no_sign_in|ann'] * 4 and value(call('whoAmI', who=bob_b)) == 'bob', str(a))
        a = value(call('endSignIn', mine_b2, who=ann_b2))
        b = call('whoAmI', who=ann_b2)
        results.add('signins: ending the sign-in a request came with signs that request out at once',
                    a == '|' and b.status == 401 and value(call('signInsFor', 'ann')) in ('', None, []), '%s / %s' % (a, b))

        # going with a sign-out, a new sign-in in its place, everywhere
        ann_b3 = browser('ann', 'ann-password-1')
        ann_t2 = app('ann', 'ann-password-1')
        first = len(value(call('signInsFor', 'ann')) or [])
        t2_id = value(call('myId', who=ann_t2))
        call('leave', who=ann_t2)
        after_token = ids(value(call('signInsFor', 'ann')) or [])
        with open(record('ann'), 'rb') as f:
            t2_kept = t2_id.encode() in f.read()
        again = call('signIn', 'ann', 'ann-password-1', who=ann_b3)
        ann_b3 = {'cookie': session_cookie(again)[0], 'csrf': (again.json or {}).get('csrf')}
        after_again = value(call('signInsFor', 'ann')) or []
        call('leave', who=ann_b3)
        in_and_out = value(call('inAndOut', 'ann'))
        twice = value(call('twiceIn', 'zed'))
        results.add('signins: a sign-out takes its sign-in off the list (and out of the store), in the same request too, '
                    'and a browser that signs in again leaves one, not two',
                    first == 2 and len(after_token) == 1 and not t2_kept and in_and_out in ('', None, []) and twice == 1
                    and len(after_again) == 1 and after_again[0].get('id') != after_token[0]
                    and value(call('signInsFor', 'ann')) in ('', None, []) and not os.path.exists(record('ann')),
                    '%s %s %s %s %s %s' % (first, after_token, after_again, t2_kept, in_and_out, twice))
        ann_t3 = app('ann', 'ann-password-1')
        again = call('signIn', 'ann', 'ann-password-1', who=ann_t3, token=True)
        ann_t4 = {'bearer': (again.json or {}).get('token') or ''}
        rows = value(call('signInsFor', 'ann')) or []
        results.add('signins: an app that signs in again with its token leaves one sign-in, its new token\'s',
                    len(rows) == 1 and rows[0].get('id') == value(call('myId', who=ann_t4)) and call('whoAmI', who=ann_t3).status == 401,
                    str(rows))
        browser('ann', 'ann-password-1')
        a = call('setPasswordFor', 'ann', 'ann-password-2')
        results.add('signins: a new password (signing out everywhere) empties the list',
                    value(a) == '' and value(call('signInsFor', 'ann')) in ('', None, []) and call('whoAmI', who=ann_t4).status == 401,
                    str(a))

        # from before the list
        cal_b = browser('cal', 'cal-password-1')
        cal_id = value(call('myId', who=cal_b))
        a = value(call('asBefore', who=cal_b))
        b = value(call('endFor', 'cal', cal_id))
        c = value(call('whoAmI', who=cal_b))
        d = value(call('myId', who=cal_b))
        cal_t = app('cal', 'cal-password-1')
        os.remove(record('cal'))
        e = value(call('whoAmI', who=cal_t))
        cal_b2 = browser('cal', 'cal-password-1')
        os.remove(record('cal'))
        f = call('whoAmI', who=cal_b2)
        results.add('signins: a session and a token from before the list work on, unlisted; a session whose listed sign-in '
                    'is gone is signed in no longer',
                    a == 'cal' and b == '' and c == 'cal' and d == '' and e == 'cal' and f.status == 401
                    and value(call('signInsFor', 'cal')) in ('', None, []), '%s %s %s %s %s / %s' % (a, b, c, d, e, f))
        call('setPasswordFor', 'cal', 'cal-password-2')
        results.add('signins: and signing out everywhere ends them', call('whoAmI', who=cal_b).status == 401
                    and call('whoAmI', who=cal_t).status == 401, '')

        # gone by themselves
        cal_b3 = browser('cal', 'cal-password-2')
        cal_t2 = app('cal', 'cal-password-2')
        id_b3, id_t2 = value(call('myId', who=cal_b3)), value(call('myId', who=cal_t2))
        aged = record_set(engine, private, record('cal'), id_b3 + ',seen', int(time.time()) - 1440 - 300 - 30)
        a = ids(value(call('signInsFor', 'cal')) or [])
        b = call('whoAmI', who=cal_b3)
        for name in os.listdir(tokens):
            os.remove(os.path.join(tokens, name))
        c = value(call('signInsFor', 'cal'))
        results.add('signins: a session unused for longer than a session lasts, and a token that has ended, go from the list',
                    aged and a == [id_t2] and b.status == 401 and c in ('', None, []), '%s %s / %s / %s' % (aged, a, b, c))
        # (fifty at most: the one unused longest goes)
        first = app('cal', 'cal-password-2')
        first_id = value(call('myId', who=first))
        aged = record_set(engine, private, record('cal'), first_id + ',seen', int(time.time()) - 100)
        made = [call('signInAs', 'cal', token=True).status for _ in range(49)]
        before = len(value(call('signInsFor', 'cal')) or [])
        call('signInAs', 'cal', token=True)
        rows = value(call('signInsFor', 'cal')) or []
        results.add('signins: a user has fifty at most; the fifty-first ends the one unused longest',
                    aged and set(made) == {200} and before == 50 and len(rows) == 50 and first_id not in ids(rows)
                    and call('whoAmI', who=first).status == 401 and len(os.listdir(tokens)) == 50,
                    '%s %s %s %s' % (aged, before, len(rows), len(os.listdir(tokens))))
        call('removeUser', 'cal')
        results.add('signins: a removed user\'s list goes with them', not os.path.exists(record('cal'))
                    and len(os.listdir(tokens)) == 0, str(os.listdir(signins)))

        # a name the store cannot key signs in as it did
        long_name = 'x' * 301
        a = call('signInAs', long_name)
        who = {'cookie': session_cookie(a)[0], 'csrf': (a.json or {}).get('csrf')}
        b = call('whoAmI', who=who)
        results.add('signins: a sign-in the list cannot hold (a name of 301 characters) holds as before, unlisted',
                    value(a) == '' and value(b) == long_name and value(call('mySignIns', who=who)) in ('', None, []),
                    '%s / %s' % (str(a)[:200], str(b)[:200]))
    finally:
        t.close()


TEAMS_APP = os.path.join(HERE, 'remote-check', 'teams-app.livecodescript')
TEAMS_PAGE = """<?lc
set the errorMode to "stderr"
start using stack "../private/jsoncodec.livecodescript"
start using stack "../private/beyond-remote-server.livecodescript"
remoteApp "../private/teams-app.livecodescript"
remoteExpose "signUp,signIn,roleOf,teamsOf,removeUser,makeFor"
remoteExpose "newTeam,myTeams,teamInfo,members,addMember,setRole,removeMember,leaveTeam,renameTeam,deleteTeam,invite,invites,endInvite,join,putNote,notes", "signedIn"
remoteSetOption "rateLimit", "0"
remoteSetOption "passwordRounds", 100000
remoteSetOption "clientAddressHeader", "X-Forwarded-For"
remoteServe
?>
"""


def check_teams(engine, work, results, repo):
    """Teams (remoteTeamMake and the rest): an account of several users,
    each with a role, the data that is the team's own, invitations by a
    code that works once, a team that always keeps an owner, and what
    goes with a removed user and a removed team."""
    t = TryOut(engine, work, 'kit-teams', repo)
    try:
        port = t.port
        shutil.copyfile(TEAMS_APP, os.path.join(t.kit, 'private', 'teams-app.livecodescript'))
        with open(os.path.join(t.kit, 'site', 'a.lc'), 'w', encoding='utf-8', newline='\n') as f:
            f.write(TEAMS_PAGE)
        private = os.path.join(t.kit, 'private')
        store = os.path.join(private, 'state', 'store')

        def folder(name):
            return os.path.join(store, hashlib.sha1(name.lower().encode('utf-8')).hexdigest())

        def call(name, *params, **kw):
            who = kw.get('who') or {}
            return send(port, path='/a.lc', call=name, params=list(params), headers={'X-Forwarded-For': '198.51.100.1'},
                        cookie=who.get('cookie'), token=who.get('csrf'))

        def value(a):
            return (a.json or {}).get('result') if a.status == 200 else 'status %s %s' % (a.status, a.code)

        def code(a):
            return a.code if a.status != 200 else 'ok'

        def sign_in(name):
            call('signUp', name, name + '-password-1')
            a = call('signIn', name, name + '-password-1')
            return {'cookie': session_cookie(a)[0], 'csrf': (a.json or {}).get('csrf')}

        ann, bob, cal, dan, eve = [sign_in(n) for n in ('ann', 'bob', 'cal', 'dan', 'eve')]

        team = value(call('newTeam', 'Acme Bakery', who=ann))
        bad = [value(call('newTeam', x, who=ann)) for x in ('', '   ', 'a\nb', 'x' * 101)]
        mine = value(call('myTeams', who=ann))
        info = value(call('teamInfo', team, who=ann))
        results.add('teams: a team is made with its maker its owner, under a label of one line',
                    re.match(r'^t[0-9a-f]{15}$', team or '') is not None and bad == ['bad_label'] * 4
                    and mine == [{'id': team, 'label': 'Acme Bakery', 'role': 'owner'}]
                    and isinstance(info, dict) and info.get('members') == 1 and info.get('owners') == 1
                    and info.get('label') == 'Acme Bakery', '%s %s %s %s' % (team, bad, mine, info))

        a = [value(call('addMember', team, 'bob', 'member', who=ann)), value(call('addMember', team, 'cal', 'admin', who=ann))]
        people = value(call('members', team, who=bob))
        results.add('teams: members are added with a role, and listed by name',
                    a == ['', ''] and [(m.get('name'), m.get('role')) for m in people or []]
                    == [('ann', 'owner'), ('bob', 'member'), ('cal', 'admin')]
                    and value(call('myTeams', who=bob)) == [{'id': team, 'label': 'Acme Bakery', 'role': 'member'}],
                    '%s %s' % (a, people))
        a = [code(call('invite', team, 'member', '', who=bob)), code(call('addMember', team, 'eve', 'member', who=bob)),
             code(call('members', team, who=dan)), code(call('notes', team, who=dan)), code(call('notes', team))]
        b = value(call('invite', team, 'member', '', who=cal))
        results.add('teams: a role is what a handler asks for: a member cannot invite, an admin can; '
                    'who is in no team reads nothing of it',
                    a == ['forbidden', 'forbidden', 'forbidden', 'forbidden', 'sign_in']
                    and re.match(r'^[A-Z0-9]{5}(-[A-Z0-9]{5}){3}$', b or '') is not None, '%s %s' % (a, b))

        # the team's own data
        call('putNote', team, 'n1', 'Flour is in', who=bob)
        other = value(call('newTeam', 'Dan Builds', who=dan))
        call('putNote', other, 'n1', 'Bricks are in', who=dan)
        a, b = value(call('notes', team, who=ann)), value(call('notes', other, who=dan))
        c = code(call('notes', other, who=ann))
        results.add('teams: what a team keeps is its own: every member reads it, and another team\'s of the same name is another',
                    a == {'n1': 'Flour is in'} and b == {'n1': 'Bricks are in'} and c == 'forbidden', '%s %s %s' % (a, b, c))

        # roles, and the owner a team keeps
        a = [value(call('setRole', team, 'dan', 'admin', who=ann)), value(call('setRole', team, 'bob', 'boss man', who=ann)),
             value(call('addMember', team, 'bob', 'x' * 33, who=ann)), value(call('addMember', 'tnothere0000000', 'bob', 'member', who=ann))]
        results.add('teams: a role is given to a member alone, and is a word',
                    a[:3] == ['not_member', 'bad_role', 'bad_role'] and a[3] == 'status 422 forbidden', str(a))
        a = [value(call('leaveTeam', team, who=ann)), value(call('setRole', team, 'ann', 'member', who=ann))]
        b = [value(call('setRole', team, 'cal', 'owner', who=ann)), value(call('setRole', team, 'ann', 'member', who=ann))]
        c = value(call('members', team, who=ann))
        results.add('teams: a team keeps an owner: its one owner can neither leave nor step down until there is another',
                    a == ['last_owner', 'last_owner'] and b == ['', '']
                    and [(m.get('name'), m.get('role')) for m in c or []] == [('ann', 'member'), ('bob', 'member'), ('cal', 'owner')],
                    '%s %s %s' % (a, b, c))
        a = value(call('renameTeam', team, 'Acme Bread', who=cal))
        b = code(call('renameTeam', team, 'Mine now', who=ann))
        results.add('teams: an owner renames it, a member does not', a == '' and b == 'forbidden'
                    and value(call('myTeams', who=bob))[0].get('label') == 'Acme Bread', '%s %s' % (a, b))

        # invitations
        inv = value(call('invite', team, 'admin', 3, who=cal))
        listed = value(call('invites', team, who=cal))
        raw = b''
        for name in os.listdir(folder('remote.teams')):
            with open(os.path.join(folder('remote.teams'), name), 'rb') as f:
                raw += f.read()
        results.add('teams: an invitation is a code of twenty letters, kept as a hash and listed by an id, never the code',
                    re.match(r'^[A-Z0-9]{5}(-[A-Z0-9]{5}){3}$', inv or '') is not None and isinstance(listed, list) and len(listed) == 2
                    and all(re.match(r'^i[0-9a-f]{15}$', x.get('id') or '') for x in listed)
                    and listed[0].get('role') == 'admin' and listed[0].get('by') == 'cal'
                    and abs(listed[0].get('until', 0) - time.time() - 3 * 86400) < 120
                    and inv.replace('-', '').encode() not in raw and all('code' not in x for x in listed),
                    '%s %s' % (inv, listed))
        a = value(call('join', ' ' + inv.lower().replace('-', ' - ') + ' ', who=eve))
        b = code(call('join', inv, who=dan))
        c = value(call('roleOf', team, 'eve'))
        results.add('teams: the code puts whoever gives it in the team, with its role, once (in any case, with spaces)',
                    a == team and b == 'bad_code' and c == 'admin', '%s %s %s' % (a, b, c))
        inv2 = value(call('invite', team, 'owner', 1, who=cal))
        a = value(call('join', inv2, who=bob))
        results.add('teams: a member who gives a code keeps the role they have', a == team
                    and value(call('roleOf', team, 'bob')) == 'member', str(a))
        inv3 = value(call('invite', team, 'member', 1, who=cal))
        first = (value(call('invites', team, who=cal)) or [{}])[0].get('id')
        a = value(call('endInvite', team, first, who=cal))
        b = [value(call('endInvite', team, x, who=cal)) for x in (first, 'nonsense')]
        c = code(call('join', inv3, who=dan))
        inv4 = value(call('invite', team, 'member', 1, who=cal))
        h = hashlib.sha256(('team invite\n' + inv4.replace('-', '')).encode('utf-8')).hexdigest()
        aged = record_set(engine, private, os.path.join(folder('remote.teams'), hashlib.sha1(team.encode()).hexdigest() + '.rec'),
                          'invites,%s,until' % h, int(time.time()) - 1)
        d = code(call('join', inv4, who=dan))
        bad = [value(call('invite', team, 'member', x, who=cal)) for x in (0, 91, 'x')] + [value(call('invite', team, 'two words', 1, who=cal))]
        results.add('teams: an invitation ended, or past its days, lets nobody in; days are 1 to 90',
                    a == '' and b == ['no_invite', 'no_invite'] and c == 'bad_code' and aged and d == 'bad_code'
                    and bad == ['bad_days', 'bad_days', 'bad_days', 'bad_role'] and value(call('roleOf', team, 'dan')) == '',
                    '%s %s %s %s %s' % (a, b, c, aged, bad))
        waiting = len(value(call('invites', team, who=cal)) or [])
        # (each with a role of its own, to see their order)
        made = [value(call('invite', team, 'fill%d' % i, 1, who=cal)) for i in range(51 - waiting)]
        listed = value(call('invites', team, who=cal)) or []
        results.add('teams: a team has fifty invitations waiting at most',
                    sum(1 for m in made if re.match(r'^[A-Z0-9]{5}-', m or '')) == 50 - waiting and made[-1] == 'too_many_invites'
                    and len(listed) == 50, '%s %s' % (waiting, made[-3:]))
        # many are made in one second: they are listed the last made first
        # all the same (2026-12-16: two made in one second came in either
        # order, and a check that took the first for the newest failed)
        roles = [x.get('role') for x in listed[:50 - waiting]]
        results.add('teams: invitations are listed the newest first, those made in one second too',
                    roles == ['fill%d' % i for i in reversed(range(50 - waiting))]
                    and len(set(x.get('created') for x in listed[:50 - waiting])) < 50 - waiting, str(roles))

        # a removed user, and a new one of the name
        a = value(call('removeUser', 'bob'))
        bob2 = sign_in('bob')
        b = [code(call('notes', team, who=bob2)), value(call('myTeams', who=bob2)), value(call('roleOf', team, 'bob'))]
        names = [m.get('name') for m in value(call('members', team, who=cal)) or []]
        # and nothing of them is kept: not their place in the team's
        # record, nor the list of the teams they were in
        team_rec = os.path.join(folder('remote.teams'), hashlib.sha1(team.encode()).hexdigest() + '.rec')
        kept = [(record_get(engine, private, team_rec, 'members,bob,name') or (0, None))[1],
                os.path.exists(os.path.join(folder('remote.teamsof'), hashlib.sha1(b'bob').hexdigest() + '.rec'))]
        results.add('teams: a removed user is in their teams no longer, and a new user of the name in none of them',
                    a == '' and b == ['forbidden', '', ''] and 'bob' not in names and kept == ['', False],
                    '%s %s %s %s' % (a, b, names, kept))

        # a team that is removed
        notes_folder = folder('notes\nteam\n' + team)
        had = os.path.isdir(notes_folder)
        a = code(call('deleteTeam', team, who=eve))
        b = value(call('deleteTeam', team, who=cal))
        c = [value(call('myTeams', who=x)) for x in (ann, cal, eve)]
        inv5_works = code(call('join', made[0], who=dan))
        left = os.listdir(folder('remote.teaminvites')) if os.path.isdir(folder('remote.teaminvites')) else []
        left = [x for x in left if x.endswith('.rec')]
        results.add('teams: an owner alone removes a team; it goes with its members\' places in it, its data and its invitations',
                    a == 'forbidden' and b == '' and c == ['', '', ''] and had and not os.path.isdir(notes_folder)
                    and inv5_works == 'bad_code' and left == [] and value(call('notes', other, who=dan)) == {'n1': 'Bricks are in'},
                    '%s %s %s %s %s %s' % (a, b, c, had, inv5_works, len(left)))

        # how many teams a user is in
        made = [value(call('makeFor', 'Team %d' % n, 'eve')) for n in range(101)]
        results.add('teams: a user is in a hundred teams at most',
                    sum(1 for m in made if re.match(r'^t[0-9a-f]{15}$', m or '')) == 100 and made[-1] == 'too_many_teams'
                    and len(value(call('myTeams', who=eve)) or []) == 100, str(made[-2:]))
        a = [value(call('addMember', made[0], 'ann', 'owner', who=eve)), value(call('leaveTeam', made[0], who=eve))]
        b = value(call('makeFor', 'Team 101', 'eve'))
        results.add('teams: a team left is a place free among the hundred',
                    a == ['', ''] and re.match(r'^t[0-9a-f]{15}$', b or '') is not None
                    and len(value(call('myTeams', who=eve)) or []) == 100, '%s %s' % (a, b))

        # records written by hand, or put back from an old backup: a
        # member's place that an earlier user of the name had is not the
        # new one's, and a team's record under another team's id is no team
        lone = value(call('newTeam', 'Left Behind', who=ann))
        call('addMember', lone, 'dan', 'member', who=ann)
        lone_rec = os.path.join(folder('remote.teams'), hashlib.sha1(lone.encode()).hexdigest() + '.rec')
        set_id = record_set(engine, private, lone_rec, 'members,dan,userId', '0123456789abcdef')
        a = [value(call('roleOf', lone, 'dan')), [m.get('name') for m in value(call('members', lone, who=ann)) or []],
             code(call('notes', lone, who=dan))]
        moved = record_set(engine, private, lone_rec, 'id', made[1])
        b = [value(call('roleOf', lone, 'ann')), code(call('members', lone, who=ann))]
        results.add('teams: a place an earlier user of the name had is not a new one\'s, and a record under another id is no team',
                    set_id and a == ['', ['ann'], 'forbidden'] and moved and b == ['', 'forbidden'], '%s %s %s %s' % (set_id, a, moved, b))
    finally:
        t.close()


class StandInProvider(http.server.ThreadingHTTPServer):
    """A stand-in for the providers of accounts that remoteServeSignIn
    signs in with, answering as OpenID Connect Core 1.0 and RFC 7636
    (PKCE) say a provider answers, and GitHub's OAuth documentation
    (December 2026) for its token and its user and emails addresses. It
    is none of them. The check is the browser: it reads where a sign-in
    begins, and give() makes the code the provider would send back, for
    an account with the claims it is given. POST /token takes a code
    once, with the client's id and secret, the redirect address and the
    PKCE verifier, and answers an ID token (or GitHub's access token);
    GET /user and /emails answer for that token. Every request it was
    sent is kept in asked."""
    daemon_threads = True
    SECRETS = {'check-client': 'check-secret-1', 'gh-client': 'gh-secret-1', 'ms-client': 'ms-secret-1'}

    def __init__(self):
        self.asked = []
        self.codes = {}
        self.tokens = {}
        super().__init__(('127.0.0.1', 0), StandInProviderHandler)
        self.base = 'http://127.0.0.1:%d' % self.server_address[1]

    def give(self, q, user=None, emails=None, **claims):
        """The code a provider sends back to a sign-in that began with
        the address q (its query, as a dict). claims change the ID
        token's (None leaves one out)."""
        now = int(time.time())
        made = {'iss': self.base, 'aud': q.get('client_id'), 'exp': now + 300, 'iat': now, 'nonce': q.get('nonce'),
                'sub': 'sub-nobody'}
        made.update(claims)
        code = 'code-' + base64.urlsafe_b64encode(os.urandom(18)).decode('ascii')
        self.codes[code] = {'client_id': q.get('client_id'), 'challenge': q.get('code_challenge'),
                            'redirect_uri': q.get('redirect_uri'), 'claims': {k: v for k, v in made.items() if v is not None},
                            'user': user, 'emails': emails}
        return code


def b64url(data):
    return base64.urlsafe_b64encode(data).rstrip(b'=').decode('ascii')


class StandInProviderHandler(http.server.BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def do_POST(self):
        body = self.rfile.read(int(self.headers.get('Content-Length') or 0))
        form = dict(urllib.parse.parse_qsl(body.decode('utf-8', 'replace')))
        self.server.asked.append({'path': self.path, 'headers': {k.lower(): v for k, v in self.headers.items()}, 'form': form})
        if self.path != '/token':
            return self.answer(404, {'error': 'not_found'})
        made = self.server.codes.pop(form.get('code'), None)
        verifier = form.get('code_verifier') or ''
        if (made is None or form.get('grant_type') != 'authorization_code' or form.get('client_id') != made['client_id']
                or form.get('client_secret') != StandInProvider.SECRETS.get(made['client_id'])
                or form.get('redirect_uri') != made['redirect_uri']
                or b64url(hashlib.sha256(verifier.encode('ascii', 'replace')).digest()) != made['challenge']):
            return self.answer(400, {'error': 'invalid_grant'})
        if made['user'] is not None:
            token = 'at-' + base64.urlsafe_b64encode(os.urandom(18)).decode('ascii')
            self.server.tokens[token] = made
            return self.answer(200, {'access_token': token, 'token_type': 'bearer', 'scope': 'read:user,user:email'})
        id_token = '.'.join([b64url(json.dumps({'alg': 'RS256', 'kid': 'stand-in'}).encode()),
                             b64url(json.dumps(made['claims']).encode()), b64url(b'not checked: the TLS is')])
        self.answer(200, {'access_token': 'at-unused', 'token_type': 'Bearer', 'expires_in': 3600, 'id_token': id_token})

    def do_GET(self):
        self.server.asked.append({'path': self.path, 'headers': {k.lower(): v for k, v in self.headers.items()}})
        auth = self.headers.get('Authorization') or ''
        made = self.server.tokens.get(auth[7:]) if auth.startswith('Bearer ') else None
        if made is None:
            return self.answer(401, {'message': 'Requires authentication'})
        if self.path == '/user':
            return self.answer(200, made['user'])
        if self.path == '/emails':
            return self.answer(200, made['emails'] or [])
        self.answer(404, {'message': 'Not Found'})

    def answer(self, status, value):
        data = json.dumps(value).encode('utf-8')
        self.send_response(status)
        self.send_header('Content-Type', 'application/json')
        self.send_header('Content-Length', str(len(data)))
        self.end_headers()
        self.wfile.write(data)


SIGNINWITH_APP = os.path.join(HERE, 'remote-check', 'signinwith-app.livecodescript')
SIGNINWITH_APP_PAGE = """<?lc
set the errorMode to "stderr"
start using stack "../private/jsoncodec.livecodescript"
start using stack "../private/beyond-remote-server.livecodescript"
remoteApp "../private/signinwith-app.livecodescript"
remoteExpose "signUp,signIn,whoAmI,handOver,linkFor,linksOf,removeUser,disableUser,enableUser,beginFor,confirmFor,codeAt,infoOf,lastAccount,providerRefusals"
remoteExpose "myLinks,unlink", "signedIn"
remoteSetOption "rateLimit", "0"
remoteSetOption "passwordRounds", 100000
remoteServe
?>
"""
# (the stand-in's addresses for every provider; Google and Apple are
# only begun, at their own addresses)
SIGNINWITH_PAGE = """<?lc
set the errorMode to "stderr"
start using stack "../private/jsoncodec.livecodescript"
start using stack "../private/beyond-remote-server.livecodescript"
remoteApp "../private/signinwith-app.livecodescript"
local tOptions
remoteSetOption "rateLimit", "0"
remoteSetOption "signInAddress", "http://127.0.0.1:%(port)d/%(page)s"
remoteSetOption "signInReturn", "/done"
remoteSetOption "signInAppReturns", "myapp://signed-in" & return & "http://127.0.0.1:9/back?from=app"
%(handler)s
put "%(base)s" into tOptions["issuer"]
put "%(base)s/authorize" into tOptions["authorize"]
put "%(base)s/token" into tOptions["token"]
put "consent" into tOptions["prompt"]
remoteSignInProvider "check", "check-client", "check-secret-1", tOptions
put empty into tOptions
put "%(base)s/login/oauth/authorize" into tOptions["authorize"]
put "%(base)s/token" into tOptions["token"]
put "%(base)s/user" into tOptions["user"]
put "%(base)s/emails" into tOptions["emails"]
remoteSignInProvider "github", "gh-client", "gh-secret-1", tOptions
put empty into tOptions
put "%(tenant)s" into tOptions["tenant"]
put "%(base)s/ms/authorize" into tOptions["authorize"]
put "%(base)s/token" into tOptions["token"]
remoteSignInProvider "microsoft", "ms-client", "ms-secret-1", tOptions
remoteSignInProvider "google", "g-client.apps.googleusercontent.com", "g-secret-1"
remoteSignInProvider "apple", "org.example.app", "apple-client-secret-jwt"
remoteServeSignIn
?>
"""


def check_signinwith(engine, work, results, repo, extensions):
    """Signing in with another account (remoteSignInProvider,
    remoteServeSignIn and the rest): the code flow with PKCE, a state and
    a nonce, tied to the browser that began it; the ID token held to its
    issuer, the client id, its time and the nonce; GitHub's user and
    addresses; accounts linked to users, or given to the application to
    say who they are; two-step sign-in and apps through a hand-over.
    Deployed with the curl extension, against StandInProvider: no
    provider is asked."""
    if remote_kit.extension_kind(os.path.join(extensions, CURL)) is None:
        results.add('signinwith: the extension %s is in %s' % (CURL, extensions), False, 'not there')
        return
    t = TryOut(engine, work, 'kit-signinwith', repo)
    provider = StandInProvider()
    threading.Thread(target=provider.serve_forever, daemon=True).start()
    try:
        port = t.port
        remote_kit.add_extension(t.kit, os.path.join(extensions, CURL))
        private = os.path.join(t.kit, 'private')
        shutil.copyfile(SIGNINWITH_APP, os.path.join(private, 'signinwith-app.livecodescript'))
        tid1, tid2 = '9188040d-6c67-4c5b-b112-36a304b66dad', '72f988bf-86f1-41af-91ab-2d7cd011db47'
        with open(os.path.join(t.kit, 'site', 'a.lc'), 'w', encoding='utf-8', newline='\n') as f:
            f.write(SIGNINWITH_APP_PAGE)
        with open(os.path.join(t.kit, 'site', 'signin.lc'), 'w', encoding='utf-8', newline='\n') as f:
            f.write(SIGNINWITH_PAGE % {'port': port, 'page': 'signin.lc', 'base': provider.base, 'handler': '',
                                       'tenant': 'common'})
        with open(os.path.join(t.kit, 'site', 'signin2.lc'), 'w', encoding='utf-8', newline='\n') as f:
            f.write(SIGNINWITH_PAGE % {'port': port, 'page': 'signin2.lc', 'base': provider.base, 'tenant': tid1,
                                       'handler': 'remoteSetOption "signInWithHandler", "accountUser"'})
        store = os.path.join(private, 'state', 'store')

        def folder(name):
            return os.path.join(store, hashlib.sha1(name.lower().encode('utf-8')).hexdigest())

        def record(store_name, key):
            return os.path.join(folder(store_name), hashlib.sha1(key.lower().encode('utf-8')).hexdigest() + '.rec')

        def link_record(provider, subject):
            # (a provider tells its subjects apart by case: the library
            # keys a link by the subject's SHA-256)
            return record('remote.links', provider + ':' + hashlib.sha256(subject.encode('utf-8')).hexdigest())

        def jar(*cookies):
            return '; '.join(c for c in cookies if c) or None

        def call(name, *params, **kw):
            who = kw.get('who') or {}
            headers = dict(kw.get('headers') or {})
            if who.get('bearer'):
                headers.update({'X-Beyond-Remote-Auth': 'token', 'X-Beyond-Token': who['bearer']})
            return send(port, path='/a.lc', call=name, params=list(params), headers=headers,
                        cookie=who.get('cookie'), token=who.get('csrf'))

        def value(a):
            return (a.json or {}).get('result') if a.status == 200 else 'status %s %s' % (a.status, a.code)

        def sign_in(name):
            call('signUp', name, name + '-password-1')
            a = call('signIn', name, name + '-password-1')
            return {'cookie': session_cookie(a)[0], 'csrf': (a.json or {}).get('csrf')}

        def who_is(cookie):
            return value(call('whoAmI', who={'cookie': cookie}))

        def begin(with_, page='signin.lc', extra='', cookie=None):
            a = send(port, method='GET', path='/%s?with=%s%s' % (page, with_, extra), cookie=cookie)
            to = (a.header('Location') or [''])[0]
            bind = None
            for v in a.header('Set-Cookie'):
                m = re.match(r'(beyondRemoteSignIn=[^;]*)', v)
                if m:
                    bind = m.group(1)
            return a, to, dict(urllib.parse.parse_qsl(urllib.parse.urlsplit(to).query)), bind

        def ended(a):
            to = (a.header('Location') or [''])[0]
            q = dict(urllib.parse.parse_qsl(urllib.parse.urlsplit(to).query))
            return to, q.get('signin'), q.get('handover')

        def back(page, fields, cookie, post=False):
            if post:
                return send(port, method='POST', path='/' + page, body=urllib.parse.urlencode(fields).encode('ascii'),
                            plain=True, headers={'Content-Type': 'application/x-www-form-urlencoded'}, cookie=cookie)
            return send(port, method='GET', path='/%s?%s' % (page, urllib.parse.urlencode(fields)), cookie=cookie)

        def through(with_='check', page='signin.lc', extra='', cookie=None, post=False, given=None, **claims):
            """A whole sign-in: begun, a code given by the provider for an
            account with these claims, and back: (the answer, where it
            went, its word, its hand-over)."""
            a, to, q, bind = begin(with_, page, extra, cookie)
            if not q.get('state'):
                return (a,) + ended(a)
            fields = {'state': q['state'], 'code': provider.give(q, **claims)}
            fields.update(given or {})
            b = back(page, fields, jar(cookie, bind), post)
            return (b,) + ended(b)

        ann, bob = sign_in('ann'), sign_in('bob')

        # --- how a sign-in begins
        a, to, q, bind = begin('check')
        cookie_line = ([v for v in a.header('Set-Cookie') if v.startswith('beyondRemoteSignIn=')] or [''])[0]
        challenge_ok = re.match(r'^[A-Za-z0-9_-]{43}$', q.get('code_challenge') or '') is not None
        results.add('signinwith: a sign-in begins at the provider with the code flow, PKCE (S256), a state, a nonce '
                    'and a cookie of its own',
                    a.status == 302 and to.startswith(provider.base + '/authorize?') and q.get('response_type') == 'code'
                    and q.get('client_id') == 'check-client' and q.get('redirect_uri') == 'http://127.0.0.1:%d/signin.lc' % port
                    and q.get('scope') == 'openid email profile' and q.get('code_challenge_method') == 'S256' and challenge_ok
                    and re.match(r'^[0-9a-f]{64}$', q.get('state') or '') is not None
                    and re.match(r'^[0-9a-f]{64}$', q.get('nonce') or '') is not None and q.get('prompt') == 'consent'
                    and re.match(r'^beyondRemoteSignIn=[0-9a-f]{64}$', bind or '') is not None
                    and all(x in cookie_line for x in ('Path=/signin.lc', 'Max-Age=600', 'HttpOnly', 'SameSite=Lax'))
                    and 'secret' not in to, '%s %s %s' % (a.status, to, cookie_line))
        a2, to2, q2, bind2 = begin('check')
        results.add('signinwith: every sign-in begun has a state, a nonce, a verifier and a cookie of its own',
                    q2.get('state') != q.get('state') and q2.get('nonce') != q.get('nonce')
                    and q2.get('code_challenge') != q.get('code_challenge') and bind2 != bind, '%s %s' % (q, q2))
        a = [begin(x)[0] for x in ('nothere', '')] + [send(port, method='GET', path='/signin.lc')]
        results.add('signinwith: a provider not named, or nothing asked, ends at once in failed',
                    [ended(x)[1] for x in a] == ['failed'] * 3 and [ended(x)[0] for x in a] == ['/done?signin=failed'] * 3,
                    str([ended(x) for x in a]))

        # --- an account linked to a user
        a = value(call('linkFor', 'ann', 'check', 'sub-ann', 'ann@example.org'))
        before = len(provider.asked)
        b, to, word, handover = through(sub='sub-ann', email='ann@example.org', email_verified=True)
        cookie = session_cookie(b)[0]
        asked = [x for x in provider.asked[before:] if x['path'] == '/token']
        form = asked[0]['form'] if asked else {}
        results.add('signinwith: an account linked to a user signs them in, and goes on to signInReturn',
                    a == '' and to == '/done?signin=ok' and cookie is not None and who_is(cookie) == 'ann',
                    '%s %s %s' % (a, to, cookie))
        results.add('signinwith: the code is taken from the server, with the client\'s secret, the redirect address and '
                    'the PKCE verifier',
                    len(asked) == 1 and form.get('client_secret') == 'check-secret-1' and form.get('client_id') == 'check-client'
                    and form.get('grant_type') == 'authorization_code' and len(form.get('code_verifier') or '') >= 43
                    and form.get('redirect_uri') == 'http://127.0.0.1:%d/signin.lc' % port, str(asked))
        b, to, word, handover = through(sub='sub-nobody-here')
        results.add('signinwith: an account linked to nobody is no account, and signs nobody in',
                    word == 'no_account' and session_cookie(b)[0] is None, '%s %s' % (to, b.header('Set-Cookie')))
        call('disableUser', 'ann')
        b, to, word, handover = through(sub='sub-ann')
        call('enableUser', 'ann')
        results.add('signinwith: a disabled user is no account', word == 'no_account' and session_cookie(b)[0] is None, to)

        # --- the state: once, with the browser that began it, for ten minutes
        a, to, q, bind = begin('check')
        code = provider.give(q, sub='sub-ann')
        fields = {'state': q['state'], 'code': code}
        first = back('signin.lc', fields, bind)
        again = back('signin.lc', fields, bind)
        ends = [x for x in first.header('Set-Cookie') if x.startswith('beyondRemoteSignIn=;')]
        a, to, q, bind = begin('check')
        other = back('signin.lc', {'state': q['state'], 'code': provider.give(q, sub='sub-ann')}, 'beyondRemoteSignIn=' + '0' * 64)
        late = back('signin.lc', {'state': q['state'], 'code': provider.give(q, sub='sub-ann')}, bind)
        a, to, q, bind = begin('check')
        none = back('signin.lc', {'state': q['state'], 'code': provider.give(q, sub='sub-ann')}, None)
        a, to, q, bind = begin('check')
        h = 's' + hashlib.sha256(q['state'].encode('ascii')).hexdigest()
        aged = record_set(engine, private, record('remote.signinwith', h), 'until', int(time.time()) - 1)
        old = back('signin.lc', {'state': q['state'], 'code': provider.give(q, sub='sub-ann')}, bind)
        made_up = back('signin.lc', {'state': 'f' * 64, 'code': 'x'}, bind)
        words = [ended(x)[1] for x in (first, again, other, late, none, old, made_up)]
        results.add('signinwith: a state signs in once, only with the cookie of the browser that began it, '
                    'for ten minutes; the cookie ends with it',
                    words == ['ok', 'expired', 'expired', 'expired', 'expired', 'expired', 'expired'] and aged
                    and len(ends) == 1 and 'Max-Age=0' in ends[0]
                    and all(session_cookie(x)[0] is None for x in (again, other, late, none, old, made_up)),
                    '%s %s %s' % (words, aged, ends))
        a, to, q, bind = begin('check')
        b = back('signin.lc', {'state': q['state'], 'error': 'access_denied'}, bind)
        c = back('signin.lc', {'state': q['state'], 'code': provider.give(q, sub='sub-ann')}, bind)
        a, to, q, bind = begin('check')
        d = back('signin.lc', {'state': q['state'], 'code': 'a code the provider never gave'}, bind)
        results.add('signinwith: a sign-in the user turned down is cancelled; a code the provider does not take fails',
                    [ended(x)[1] for x in (b, c, d)] == ['cancelled', 'expired', 'failed'], str([ended(x) for x in (b, c, d)]))

        # --- the ID token
        now = int(time.time())
        cases = [('another issuer', {'iss': 'https://elsewhere.example'}), ('another client', {'aud': 'other-client'}),
                 ('run out', {'exp': now - 120}), ('no time', {'exp': None}), ('another sign-in', {'nonce': 'f' * 64}),
                 ('no nonce', {'nonce': None}), ('nobody', {'sub': None})]
        got = [through(**dict({'sub': 'sub-ann'}, **c))[2] for _, c in cases]
        results.add('signinwith: an ID token is held to its issuer, this client, its time and this sign-in\'s nonce',
                    got == ['failed'] * len(cases), str(list(zip([n for n, _ in cases], got))))
        b, to, word, handover = through(sub='sub-ann', aud=['other-client', 'check-client'], exp=now - 30)
        results.add('signinwith: an ID token for several clients, this one among them, is taken; a minute late is not late',
                    word == 'ok' and who_is(session_cookie(b)[0]) == 'ann', to)
        mark = len(t.lines)
        through(sub='sub-ann', iss='https://elsewhere.example')
        # (what the engine wrote: the try-out server's own lines name
        # every request, its address too)
        log = '\n'.join(x for x in t.lines[mark:] if x.startswith('engine stderr'))
        results.add('signinwith: why a sign-in failed is in the log, and no secret or code is',
                    'not of the issuer' in log and 'check-secret-1' not in log and 'code-' not in log, log[-300:])

        # --- the application says who an account is
        b, to, word, handover = through(page='signin2.lc', sub='g-77', email='carl@example.org', email_verified=True,
                                        name='Carl Example')
        seen = value(call('lastAccount'))
        results.add('signinwith: the application\'s handler is given the account and names its user, who is signed in',
                    word == 'ok' and who_is(session_cookie(b)[0]) == 'carl'
                    and seen == {'provider': 'check', 'subject': 'g-77', 'email': 'carl@example.org', 'emailVerified': True,
                                 'name': 'Carl Example'}, '%s %s' % (to, seen))
        b, to, word, handover = through(page='signin2.lc', sub='g-78', email='dora@example.org', email_verified=False)
        c = through(page='signin2.lc', sub='g-79', email='eve@elsewhere.example', email_verified=True)
        results.add('signinwith: an account the handler answers empty for is no account',
                    word == 'no_account' and c[2] == 'no_account' and value(call('lastAccount')).get('emailVerified') is True
                    and session_cookie(b)[0] is None, '%s %s' % (to, c[1]))
        b = through(page='signin2.lc', sub='g-80\x07', email=['carl@example.org'], email_verified=True,
                    name='Carl\x01\x7fExample' + 'x' * 400)
        seen = value(call('lastAccount')) or {}
        results.add('signinwith: what an account says of itself is one line of 300 characters at most, and never an array',
                    b[2] == 'no_account' and seen.get('subject') == 'g-80 ' and seen.get('email') == ''
                    and (seen.get('name') or '').startswith('Carl  Examplexxx') and len(seen.get('name') or '') == 300,
                    '%s %s' % (b[1], seen))
        b, to, word, handover = through(page='signin2.lc', post=True, sub='apple-1', email='fay@example.org',
                                        email_verified='true',
                                        given={'user': json.dumps({'name': {'firstName': 'Fay', 'lastName': 'Moss'},
                                                                   'email': 'fay@example.org'})})
        results.add('signinwith: an answer sent back as a form, by POST (Apple\'s), signs in, with the name said beside it',
                    word == 'ok' and who_is(session_cookie(b)[0]) == 'fay' and value(call('lastAccount')).get('name') == 'Fay Moss',
                    '%s %s' % (to, value(call('lastAccount'))))

        # --- GitHub
        before = len(provider.asked)
        a, to, q, bind = begin('github', 'signin2.lc')
        gh_q = q
        b = back('signin2.lc', {'state': q['state'], 'code': provider.give(q, user={'id': 4242, 'login': 'gus', 'name': None},
                                                                             emails=[{'email': 'old@example.org', 'primary': False, 'verified': True},
                                                                                     {'email': 'gus@example.org', 'primary': True, 'verified': True}])}, bind)
        seen = value(call('lastAccount'))
        if isinstance(seen, dict):
            # (GitHub's id is a number: JSON says the text 4242 as one)
            seen['subject'] = str(seen.get('subject'))
        asked = provider.asked[before:]
        gets = [x for x in asked if x['path'] in ('/user', '/emails')]
        results.add('signinwith: GitHub: the account is its user\'s id, the address its primary one when GitHub has checked it',
                    to.startswith(provider.base + '/login/oauth/authorize?') and gh_q.get('scope') == 'read:user user:email'
                    and 'nonce' not in gh_q and ended(b)[1] == 'ok' and who_is(session_cookie(b)[0]) == 'gus'
                    and seen == {'provider': 'github', 'subject': '4242', 'email': 'gus@example.org', 'emailVerified': True,
                                 'name': 'gus'}
                    and len(gets) == 2 and all(x['headers'].get('authorization', '').startswith('Bearer at-') for x in gets)
                    and all(x['headers'].get('user-agent') for x in gets), '%s %s %s' % (ended(b), seen, gets))
        b = through('github', 'signin2.lc', user={'id': 4243, 'login': 'hal', 'name': 'Hal'},
                    emails=[{'email': 'hal@example.org', 'primary': True, 'verified': False}])
        c = through('github', 'signin2.lc', user={'login': 'ida'}, emails=[])
        results.add('signinwith: GitHub: an address GitHub has not checked is not taken as checked; an answer with no id fails',
                    b[2] == 'no_account' and value(call('lastAccount')).get('emailVerified') is False and c[2] == 'failed',
                    '%s %s' % (b[1], c[1]))

        # --- Microsoft: the issuer is the tenant's
        def ms(page, tid, iss_tid=None, **kw):
            claims = {'iss': 'https://login.microsoftonline.com/%s/v2.0' % (iss_tid or tid), 'tid': tid}
            claims.update(kw)
            return through('microsoft', page, sub='ms-1', email='jo@example.org', email_verified=True, **claims)
        a = ms('signin2.lc', tid1)
        results.add('signinwith: Microsoft: the issuer is the tenant\'s, as the token says it',
                    a[2] == 'ok' and who_is(session_cookie(a[0])[0]) == 'jo'
                    and a[1] is not None, str(a[1:]))
        got = [ms('signin2.lc', tid2)[2], ms('signin2.lc', tid1, iss_tid=tid2)[2], ms('signin2.lc', None, iss_tid=tid1)[2],
               ms('signin2.lc', 'not-a-tenant')[2]]
        common = ms('signin.lc', tid2)
        # (a tenant is an id, even where any tenant's is taken: it is
        # written into the issuer the token is held to)
        odd = ms('signin.lc', 'not-a-tenant')
        to = begin('microsoft', 'signin.lc')[1]
        results.add('signinwith: Microsoft: a tenant named takes no token of another; common takes any tenant\'s',
                    got == ['failed'] * 4 and common[2] == 'no_account' and odd[2] == 'failed'
                    and to.startswith(provider.base + '/ms/authorize?'), '%s %s %s' % (got, common[1:], odd[1:]))

        # --- Google and Apple, begun at their own addresses
        a, to, q, bind = begin('google')
        b, to2, q2, bind2 = begin('apple')
        results.add('signinwith: Google and Apple begin at their own addresses; Apple is asked to answer by POST',
                    to.startswith('https://accounts.google.com/o/oauth2/v2/auth?') and q.get('nonce') and q.get('scope') == 'openid email profile'
                    and to2.startswith('https://appleid.apple.com/auth/authorize?') and q2.get('response_mode') == 'form_post'
                    and q2.get('scope') == 'name email' and q2.get('client_id') == 'org.example.app', '%s %s' % (to, to2))

        # --- linking an account to whoever is signed in (ann again: a
        # user disabled is signed out everywhere)
        a = call('signIn', 'ann', 'ann-password-1')
        ann = {'cookie': session_cookie(a)[0], 'csrf': (a.json or {}).get('csrf')}
        b, to, word, handover = through(extra='&link=1', cookie=ann['cookie'], sub='sub-ann-2', email='ann@example.net')
        links = value(call('myLinks', who=ann))
        c = through(sub='sub-ann-2')
        d = through(sub='sub-ann')
        results.add('signinwith: whoever is signed in links an account to themselves, one of each provider: the new one '
                    'takes the old one\'s place',
                    word == 'linked' and isinstance(links, list) and len(links) == 1 and links[0].get('provider') == 'check'
                    and links[0].get('email') == 'ann@example.net' and c[2] == 'ok' and who_is(session_cookie(c[0])[0]) == 'ann'
                    and d[2] == 'no_account' and not os.path.exists(link_record('check', 'sub-ann'))
                    and os.path.exists(link_record('check', 'sub-ann-2')), '%s %s %s %s' % (word, links, c[1], d[1]))
        e = through(extra='&link=1', cookie=bob['cookie'], sub='sub-ann-2')
        f = through(extra='&link=1', sub='sub-x')
        g = value(call('linkFor', 'bob', 'check', 'sub-ann-2', 'x'))
        h = [value(call('linkFor', 'nobody', 'check', 'sub-y', '')), value(call('linkFor', 'bob', 'Check', 'sub-y', '')),
             value(call('linkFor', 'bob', 'check', '', '')), value(call('linkFor', 'bob', 'check', 'a\nb', ''))]
        results.add('signinwith: an account linked to one user is taken for another; linking needs someone signed in',
                    e[2] == 'taken' and f[2] == 'failed' and f[1] == '/done?signin=failed' and g == 'taken'
                    and h == ['no_user', 'bad_account', 'bad_account', 'bad_account'], '%s %s %s %s' % (e[1], f[1], g, h))
        a = [value(call('unlink', 'check', who=ann)), value(call('unlink', 'check', who=ann))]
        b = through(sub='sub-ann-2')
        results.add('signinwith: an account unlinked signs nobody in', a == ['', 'no_link'] and b[2] == 'no_account'
                    and value(call('myLinks', who=ann)) == '' and not os.path.exists(link_record('check', 'sub-ann-2')),
                    '%s %s' % (a, b[1]))

        # --- subjects that differ in case alone are two accounts, as the
        # provider says (a link store keyed without case once gave the
        # second the first one's user)
        sign_in('ora')
        sign_in('pat')
        a = [value(call('linkFor', 'ora', 'check', 'UserA', '')), value(call('linkFor', 'pat', 'check', 'usera', ''))]
        b, c, d = through(sub='UserA'), through(sub='usera'), through(sub='USERA')
        results.add('signinwith: subjects that differ in case alone are two accounts, each its own user\'s',
                    a == ['', ''] and b[2] == 'ok' and who_is(session_cookie(b[0])[0]) == 'ora'
                    and c[2] == 'ok' and who_is(session_cookie(c[0])[0]) == 'pat' and d[2] == 'no_account'
                    and os.path.exists(link_record('check', 'UserA')) and os.path.exists(link_record('check', 'usera')),
                    '%s %s %s %s' % (a, b[1:], c[1:], d[1:]))
        a = value(call('linkFor', 'ora', 'check', 'USERA', ''))
        b, c = through(sub='UserA'), through(sub='USERA')
        results.add('signinwith: a user\'s new account whose subject differs from the old in case alone takes its place',
                    a == '' and b[2] == 'no_account' and c[2] == 'ok' and who_is(session_cookie(c[0])[0]) == 'ora'
                    and not os.path.exists(link_record('check', 'UserA')), '%s %s %s' % (a, b[1:], c[1:]))

        # --- a removed user's links
        sign_in('dan')
        call('linkFor', 'dan', 'check', 'sub-dan', 'dan@example.org')
        a = value(call('removeUser', 'dan'))
        sign_in('dan')
        b = through(sub='sub-dan')
        info = value(call('infoOf', 'dan'))
        results.add('signinwith: a removed user\'s links go with them; a new user of the name has none',
                    a == '' and b[2] == 'no_account' and value(call('linksOf', 'dan')) == ''
                    and not os.path.exists(link_record('check', 'sub-dan'))
                    and isinstance(info, dict) and 'links' not in info, '%s %s %s' % (a, b[1], info))

        # a link begun by a user who is removed, and made again, before it
        # comes back; a link put back from an old backup, of a user of
        # the name before
        kim = sign_in('kim')
        a, to, q, bind = begin('check', extra='&link=1', cookie=kim['cookie'])
        call('removeUser', 'kim')
        sign_in('kim')
        b = back('signin.lc', {'state': q['state'], 'code': provider.give(q, sub='sub-kim')}, jar(kim['cookie'], bind))
        sign_in('lee')
        call('linkFor', 'lee', 'check', 'sub-lee', '')
        c = through(sub='sub-lee')
        put_back = record_set(engine, private, link_record('check', 'sub-lee'), 'userId', '0123456789abcdef')
        d = through(sub='sub-lee')
        # (and a link the user's record no longer names: one left
        # behind when another took its place)
        sign_in('nia')
        call('linkFor', 'nia', 'check', 'sub-nia', '')
        e = through(sub='sub-nia')
        moved = record_set(engine, private, record('remote.users', 'nia'), 'links,check', 'sub-nia-2')
        f = through(sub='sub-nia')
        results.add('signinwith: a link begun by a user removed before it came back links nothing; a link of an earlier '
                    'user of the name, or one the user\'s record no longer names, signs nobody in',
                    ended(b)[1] == 'failed' and value(call('linksOf', 'kim')) == '' and c[2] == 'ok' and put_back
                    and d[2] == 'no_account' and e[2] == 'ok' and moved and f[2] == 'no_account',
                    '%s %s %s %s %s %s %s' % (ended(b), c[1], put_back, d[1], e[1], moved, f[1]))

        # --- two-step sign-in: a hand-over, taken with the code
        eve = sign_in('eve')
        secret = (value(call('beginFor', 'eve')) or {}).get('secret')
        call('confirmFor', 'eve', value(call('codeAt', secret)))
        call('linkFor', 'eve', 'check', 'sub-eve', 'eve@example.org')
        b, to, word, handover = through(sub='sub-eve')
        nobody = session_cookie(b)[0]
        x = [value(call('handOver', handover, '000000', '')), value(call('handOver', handover, '', ''))]
        # (the code of the next step of time: the one before was taken
        # when two-step was turned on)
        wait = 30 - time.time() % 30 + 1
        time.sleep(wait)
        y = call('handOver', handover, value(call('codeAt', secret)), '')
        z = value(call('handOver', handover, value(call('codeAt', secret)), ''))
        results.add('signinwith: a user with two-step sign-in gives its code before they are signed in; the hand-over is '
                    'good once',
                    word == 'pending' and re.match(r'^[0-9a-f]{64}$', handover or '') is not None and nobody is None
                    and x == ['status 422 code_wanted', 'status 422 code_wanted'] and value(y) is True
                    and who_is(session_cookie(y)[0]) == 'eve' and z is False, '%s %s %s %s' % (to, x, y, z))
        b = through(sub='sub-eve')
        h = 'h' + hashlib.sha256(b[3].encode('ascii')).hexdigest()
        aged = record_set(engine, private, record('remote.signinwith', h), 'until', int(time.time()) - 1)
        c = value(call('handOver', b[3], value(call('codeAt', secret)), ''))
        results.add('signinwith: a hand-over is good for five minutes',
                    b[2] == 'pending' and aged and c is False and value(call('handOver', 'f' * 64, '', '')) is False,
                    '%s %s' % (aged, c))

        # --- an app: sent back to its own address with a hand-over, never a token
        verifier = b64url(os.urandom(32))
        challenge = b64url(hashlib.sha256(verifier.encode('ascii')).digest())
        app = '&app=%s&return=%s' % (challenge, urllib.parse.quote('myapp://signed-in', safe=''))
        call('linkFor', 'ann', 'check', 'sub-ann', 'ann@example.org')
        b, to, word, handover = through(extra=app, sub='sub-ann')
        t_headers = {'X-Beyond-Remote-Auth': 'token'}
        wrong = value(call('handOver', handover, '', b64url(os.urandom(32)), headers=t_headers))
        none = value(call('handOver', handover, '', '', headers=t_headers))
        right = call('handOver', handover, '', verifier, headers=t_headers)
        token = (right.json or {}).get('token')
        again = value(call('handOver', handover, '', verifier, headers=t_headers))
        results.add('signinwith: an app is sent back to its own address with a hand-over that only its verifier takes, '
                    'for a token, once',
                    to.startswith('myapp://signed-in?signin=pending&handover=') and 'token' not in to.split('?')[1]
                    and wrong is False and none is False and value(right) is True and token
                    and value(call('whoAmI', who={'bearer': token})) == 'ann' and again is False
                    and session_cookie(b)[0] is None, '%s %s %s %s %s' % (to, wrong, none, right, again))
        b, to, word, handover = through(extra=app, sub='sub-ann')
        call('disableUser', 'ann')
        disabled = value(call('handOver', handover, '', verifier, headers=t_headers))
        call('enableUser', 'ann')
        sign_in('mo')
        call('linkFor', 'mo', 'check', 'sub-mo', '')
        b, to, word2, handover = through(extra=app, sub='sub-mo')
        call('removeUser', 'mo')
        sign_in('mo')
        remade = value(call('handOver', handover, '', verifier, headers=t_headers))
        results.add('signinwith: a hand-over is no good once its user is disabled, or removed and made again',
                    word == 'pending' and disabled is False and word2 == 'pending' and remade is False,
                    '%s %s %s %s' % (word, disabled, word2, remade))
        a = through(extra='&app=%s&return=%s' % (challenge, urllib.parse.quote('http://127.0.0.1:9/back?from=app', safe='')),
                    given={'error': 'access_denied', 'code': ''})
        bad = [begin('check', extra='&app=%s&return=%s' % (challenge, urllib.parse.quote('https://evil.example/', safe='')))[1],
               begin('check', extra='&app=short&return=myapp%3A%2F%2Fsigned-in')[1],
               begin('check', extra='&app=%s' % challenge)[1]]
        results.add('signinwith: an app\'s sign-in ends at its own address whatever comes of it; an address not listed, '
                    'or no proper challenge, is refused before the provider',
                    a[1] == 'http://127.0.0.1:9/back?from=app&signin=cancelled' and bad == ['/done?signin=failed'] * 3,
                    '%s %s' % (a[1], bad))

        # --- what remoteSignInProvider refuses
        thrown = value(call('providerRefusals'))
        if isinstance(thrown, list):
            thrown = dict((str(n + 1), x) for n, x in enumerate(thrown))
        results.add('signinwith: remoteSignInProvider refuses a name, a secret, an option, an address and a tenant it '
                    'cannot use, and a provider of one\'s own with no issuer',
                    isinstance(thrown, dict) and all('remoteSignInProvider:' in (thrown.get(str(n)) or '') for n in range(1, 7))
                    and thrown.get('7') == 'none', str(thrown))
    finally:
        provider.shutdown()
        provider.server_close()
        t.close()


SQL_APP = os.path.join(HERE, 'remote-check', 'sql-app.livecodescript')
SQL_PAGE = """<?lc
set the errorMode to "stderr"
start using stack "../private/jsoncodec.livecodescript"
start using stack "../private/beyond-remote-server.livecodescript"
remoteApp "../private/sql-app.livecodescript"
remoteExpose "setUp,addItem,addByArray,items,item,countItems,findText,take,takeSlowly,addTwo,badSql,refusals,migrate,migrations,tables,rowsOf,backUp,putBack,rollThenWrite,migrateThenWrite,addAndBackUp,putBackAndCount"
remoteSetOption "rateLimit", "0"
remoteServe
?>
"""


def check_sql(engine, work, results, repo):
    """Databases (remoteDb, remoteSqlRun, remoteSqlRows and the rest):
    SQLite in the data folder, every value apart from the SQL, text as
    UTF-8, transactions that are whole or nothing, migrations that run
    once, in order, whatever runs at once, and a backup taken and put
    back while the database is used."""
    import sqlite3
    t = TryOut(engine, work, 'kit-sql', repo)
    try:
        port = t.port
        private = os.path.join(t.kit, 'private')
        shutil.copyfile(SQL_APP, os.path.join(private, 'sql-app.livecodescript'))
        with open(os.path.join(t.kit, 'site', 'a.lc'), 'w', encoding='utf-8', newline='\n') as f:
            f.write(SQL_PAGE)
        data = os.path.join(private, 'state', 'data')

        def call(name, *params):
            return send(port, path='/a.lc', call=name, params=list(params))

        def value(a):
            return (a.json or {}).get('result') if a.status == 200 else 'status %s %s' % (a.status, a.code)

        def at_once(n, name, *params):
            out = [None] * n

            def one(i):
                out[i] = call(name, *params)
            threads = [threading.Thread(target=one, args=(i,)) for i in range(n)]
            for th in threads:
                th.start()
            for th in threads:
                th.join()
            return out

        a = value(call('setUp'))
        b = value(call('setUp'))
        made = os.path.join(data, 'shop.sqlite')
        mode = stat.S_IMODE(os.stat(made).st_mode) if os.path.exists(made) else None
        results.add('sql: a database is a file of the data folder, made the first time, for the server\'s user alone',
                    a == 2 and b == 0 and os.path.exists(made)
                    and (os.name == 'nt' or (mode is not None and mode & 0o077 == 0)), '%s %s %s' % (a, b, oct(mode or 0)))

        nasty = "Bob's '); DROP TABLE items; --"
        words = 'Grüße € 日本 \U0001F600'
        ids = [value(call('addItem', nasty, 3, '')), value(call('addItem', words, 5, 'a note')),
               value(call('addItem', '%_\\', 1, ''))]
        rows = value(call('items'))
        results.add('sql: a value goes to the database as a value, never as words of the SQL',
                    ids == [1, 2, 3] and isinstance(rows, list) and len(rows) == 3 and rows[0].get('name') == nasty
                    and value(call('countItems')) == 3, '%s %s' % (ids, rows))
        results.add('sql: text in any writing goes in and comes back as it was, and SQLite counts its characters',
                    rows[1].get('name') == words and rows[1].get('chars') == len(words) and rows[1].get('note') == 'a note',
                    str(rows[1:2]))
        one = value(call('item', 2))
        none = value(call('item', 99))
        found = value(call('findText', '%_'))
        results.add('sql: a row comes back by its columns\' names, NULL as empty; no row is empty; a value searched for is a value',
                    isinstance(one, dict) and one.get('name') == words and one.get('count') == 5 and one.get('id') == 2
                    and none == '' and found == [{'name': '%_\\'}] and rows[0].get('note') == '',
                    '%s %s %s' % (one, none, found))
        a = [value(call('addItem', nasty, 1, '')), value(call('addItem', 'neg', -1, '')), value(call('addByArray', 'by array', 2))]
        results.add('sql: what SQLite refuses is thrown, for the application to answer in words; values may be an array',
                    a[:2] == ['status 422 exists', 'status 422 bad_count'] and a[2] == 4, str(a))

        # one statement for a change that depends on what is there
        took = [value(x) for x in at_once(8, 'take', 2, 1)]
        left = (value(call('item', 2)) or {}).get('count')
        results.add('sql: eight requests at once take one each of five: five take, none is refused for a lock, none goes below 0',
                    sorted(took) == [0, 0, 0, 1, 1, 1, 1, 1] and left == 0, '%s %s' % (took, left))
        call('addItem', 'slow', 6, '')
        slow = [value(x) for x in at_once(8, 'takeSlowly', 5)]
        left = (value(call('item', 5)) or {}).get('count')
        results.add('sql: a count read and then written in a transaction: of eight at once, six take and two find none',
                    sorted(map(str, slow)) == ['False'] * 2 + ['True'] * 6 and left == 0, '%s %s' % (slow, left))

        # transactions
        before = value(call('countItems'))
        a = [value(call('addTwo', 'r1', 'r2', 'rollback')), value(call('addTwo', 't1', 't2', 'throw')),
             value(call('addTwo', 'f1', 'f2', 'fail')), value(call('addTwo', 'n1', 'n2', 'none'))]
        mid = value(call('countItems'))
        b = value(call('addTwo', 'c1', 'c2', 'commit'))
        after = value(call('countItems'))
        results.add('sql: a transaction is whole or nothing: undone by a rollback, an error, a failure, or a request that '
                    'ends without a commit',
                    a[0] == 'rollback' and a[1].startswith('status 500') and a[2] == 'status 422 on_purpose' and a[3] == 'none'
                    and mid == before and b == 'commit' and after == before + 2, '%s %s %s %s %s' % (before, a, mid, b, after))
        a = value(call('rollThenWrite', 'x1', 'x2', 'x3'))
        names = [r.get('name') for r in value(call('items')) or []]
        results.add('sql: a rollback ends the transaction: what is written after it is kept, and another can begin',
                    a is True and 'x1' not in names and 'x2' in names and 'x3' in names, '%s %s' % (a, names[-4:]))

        # what goes wrong
        mark = len(t.lines)
        a = call('badSql')
        log = '\n'.join(x for x in t.lines[mark:] if x.startswith('engine stderr'))
        results.add('sql: SQL that fails is an error with a reference for the caller, and SQLite\'s words in the log alone',
                    a.status == 500 and 'no_such_table' not in str(a.body) and 'no such table' not in str(a.body)
                    and 'no such table: no_such_table' in log and 'secret-looking-value' not in log, '%s %s' % (a, log[-300:]))
        got = (value(call('refusals')) or '').split('\n')
        results.add('sql: remoteDb takes a small word, and the SQL handlers a database opened in this request, SQL, '
                    'values that are text and steps that are an array',
                    len(got) >= 9 and all(x.startswith('remoteDb: a database') for x in got[:5])
                    and 'not a database remoteDb opened' in got[5] and 'no SQL' in got[6]
                    and 'not an array' in got[7] and 'the steps are an array' in got[8], str(got))

        # migrations
        s1 = 'CREATE TABLE a (x INTEGER)'
        s2 = 'CREATE TABLE b (y TEXT); INSERT INTO b VALUES (\'one\')'
        s3 = 'INSERT INTO b VALUES (\'two\')'
        a = [value(call('migrate', 'mig', [s1, s2])), value(call('migrate', 'mig', [s1, s2])),
             value(call('migrate', 'mig', [s1, s2, s3]))]
        ran = value(call('migrations', 'mig')) or []
        results.add('sql: migrations run each step once, in order, and keep what ran',
                    a == [2, 0, 1] and [r.get('step') for r in ran] == [1, 2, 3]
                    and all(re.match(r'^[0-9a-f]{64}$', r.get('sha') or '') for r in ran)
                    and value(call('rowsOf', 'mig', 'b')) == 2, '%s %s' % (a, ran))
        mark = len(t.lines)
        a = [call('migrate', 'mig', [s1, s2 + ' ', s3]).status, call('migrate', 'mig', [s1, s2]).status]
        log = '\n'.join(x for x in t.lines[mark:] if x.startswith('engine stderr'))
        results.add('sql: a step that ran is never changed, and a database of a later script is refused',
                    a == [500, 500] and 'step 2 is not the step that ran' in log and 'it is of a later script' in log
                    and value(call('rowsOf', 'mig', 'b')) == 2, '%s %s' % (a, log[-400:]))
        bad4 = 'CREATE TABLE d (z); INSERT INTO no_such VALUES (1)'
        s4 = 'CREATE TABLE d (z)'
        s5 = 'INSERT INTO d VALUES (5)'
        a = call('migrate', 'mig', [s1, s2, s3, bad4, s5]).status
        names = [r.get('name') for r in value(call('tables', 'mig')) or []]
        kept = len(value(call('migrations', 'mig')) or [])
        b = value(call('migrate', 'mig', [s1, s2, s3, s4, s5]))
        results.add('sql: a step that fails leaves nothing of itself, the steps after it wait, and it runs once mended',
                    a == 500 and 'd' not in names and kept == 3 and b == 2
                    and value(call('rowsOf', 'mig', 'd')) == 1, '%s %s %s %s' % (a, names, kept, b))
        s6 = 'CREATE TABLE e (q)'
        a = call('migrate', 'mig', [s1, s2 + ' ', s3, s4, s5, s6]).status
        names = [r.get('name') for r in value(call('tables', 'mig')) or []]
        kept = len(value(call('migrations', 'mig')) or [])
        results.add('sql: a step that ran is never changed, whatever new steps come after it',
                    a == 500 and 'e' not in names and kept == 5, '%s %s %s' % (a, names, kept))
        got = value(call('migrateThenWrite', 'mig', [s1, s2, s3, s4, s5, 'INSERT INTO no_such VALUES (1)'], 'b'))
        results.add('sql: a migration refused leaves no transaction open: what the request writes after it is kept',
                    isinstance(got, str) and 'step 6' in got and value(call('rowsOf', 'mig', 'b')) == 3
                    and len(value(call('migrations', 'mig')) or []) == 5, str(got))
        # (a first step that takes a while, so that the requests meet in it)
        slow = 'WITH RECURSIVE c(n) AS (SELECT 1 UNION ALL SELECT n + 1 FROM c WHERE n < 300000) INSERT INTO r SELECT n FROM c'
        steps = ['CREATE TABLE r (x); ' + slow] + ['INSERT INTO r VALUES (%d)' % n for n in range(2, 7)]
        many = [value(x) for x in at_once(8, 'migrate', 'race', steps)]
        results.add('sql: eight requests that migrate at once run each step once between them',
                    sum(m for m in many if isinstance(m, int)) == 6 and all(isinstance(m, int) for m in many)
                    and value(call('rowsOf', 'race', 'r')) == 300005 and len(value(call('migrations', 'race')) or []) == 6,
                    str(many))

        # (SQLite answers "database is locked" to some of the requests
        # that turn a new file's log on at once, busy timeout or not)
        opened = [[value(x) for x in at_once(8, 'tables', 'fresh%d' % k)] for k in range(12)]
        results.add('sql: eight requests that open a new database at once all answer, twelve times over',
                    all(not x for o in opened for x in o),
                    str([o for o in opened if not all(not x for x in o)][:3]))

        # a backup while it is used, and putting it back
        rows_then = value(call('items'))
        keep = {}

        def writer():
            keep['ids'] = [value(call('addItem', 'during %d' % n, 1, '')) for n in range(6)]
        th = threading.Thread(target=writer)
        th.start()
        b64 = value(call('backUp'))
        th.join()
        raw = base64.b64decode(b64 or '')
        copy = os.path.join(work, 'shop-copy.sqlite')
        with open(copy, 'wb') as f:
            f.write(raw)
        try:
            db = sqlite3.connect(copy)
            check = db.execute('PRAGMA integrity_check').fetchone()[0]
            n = db.execute('SELECT COUNT(*) FROM items').fetchone()[0]
            db.close()
        except sqlite3.Error as e:
            check, n = str(e), None
        results.add('sql: a backup is an SQLite file of one moment, taken while requests write, and leaves no file behind',
                    raw[:16] == b'SQLite format 3\x00' and check == 'ok' and n is not None and len(rows_then) <= n <= len(rows_then) + 6
                    and all(isinstance(x, int) for x in keep.get('ids', []))
                    and not [x for x in os.listdir(data) if '-backup-' in x], '%s %s %s' % (check, n, os.listdir(data)))
        call('addItem', 'after the backup', 1, '')
        cut = base64.b64encode(raw[:len(raw) // 2]).decode('ascii')
        a = [call('putBack', base64.b64encode(b'not a database at all').decode('ascii')).status, call('putBack', cut).status,
             call('putBack', '').status]
        count_now = value(call('countItems'))
        # (the database as it was before the refusals: the backup's rows,
        # the writer's, and one more)
        whole = count_now == len(rows_then) + 7
        b = value(call('putBack', b64))
        back = value(call('countItems'))
        results.add('sql: a backup puts back as it was; what is no whole database is refused and changes nothing',
                    a == [500, 500, 500] and whole and b is True and back == n
                    and not [x for x in os.listdir(data) if '-restore-' in x],
                    '%s %s %s %s %s %s' % (a, count_now, b, back, n, os.listdir(data)))

        def shop_files():
            return sorted(x for x in os.listdir(data) if x.startswith('shop.'))

        def now_says():
            try:
                with open(os.path.join(data, 'shop.now'), encoding='utf-8') as f:
                    return f.read()
            except OSError:
                return None
        first, said = shop_files(), now_says()
        call('addItem', 'before the second', 1, '')
        b = value(call('putBackAndCount', b64))
        back = value(call('countItems'))
        second = shop_files()
        results.add('sql: a backup put back is the next file, and the one it replaced is kept until the next',
                    'shop.1.sqlite' in first and 'shop.sqlite' in first and said == '1'
                    and b == n and back == n and now_says() == '2'
                    and 'shop.2.sqlite' in second and 'shop.1.sqlite' in second
                    and not [x for x in second if x.startswith('shop.sqlite')],
                    '%s %s %s %s %s %s' % (first, said, b, back, n, second))

        keep = {}

        def writer():
            keep['ids'] = [value(call('addItem', 'restoring %d' % k, 1, '')) for k in range(10)]
        th = threading.Thread(target=writer)
        th.start()
        put = [value(x) for x in at_once(3, 'putBack', b64)]
        th.join()
        raw2 = base64.b64decode(value(call('backUp')) or '')
        with open(copy, 'wb') as f:
            f.write(raw2)
        try:
            db = sqlite3.connect(copy)
            check = db.execute('PRAGMA integrity_check').fetchone()[0]
            db.close()
        except sqlite3.Error as e:
            check = str(e)
        files = [x for x in shop_files() if x.endswith('.sqlite')]
        # (a file the writer had open when a restore tidied is left for
        # the next: shop.2 or shop.3 may still be there)
        results.add('sql: backups put back at once while another request writes: every request answers, '
                    'each takes a number of its own, and the database is whole',
                    put == [True] * 3 and all(isinstance(x, int) for x in keep.get('ids', [])) and check == 'ok'
                    and files[-2:] == ['shop.4.sqlite', 'shop.5.sqlite']
                    and set(files[:-2]) <= {'shop.2.sqlite', 'shop.3.sqlite'} and now_says() == '5'
                    and not [x for x in os.listdir(data) if '-restore-' in x],
                    '%s %s %s %s' % (put, keep, check, shop_files()))
        b = value(call('putBack', b64))
        files = [x for x in shop_files() if x.endswith('.sqlite')]
        results.add('sql: a file left because a request had it open is tidied by the next restore that finds it closed',
                    b is True and files == ['shop.5.sqlite', 'shop.6.sqlite'] and now_says() == '6'
                    and not [x for x in shop_files() if not x.endswith('.sqlite') and x != 'shop.now'],
                    '%s %s' % (b, shop_files()))

        # (writers that open the database over and over while restores
        # come in threes: a file is never deleted between the moment a
        # request reads its number and the moment it holds it open)
        stop = threading.Event()
        bad = []

        def writer(k):
            n = 0
            while not stop.is_set():
                got = value(call('addItem', 'opening %d %d' % (k, n), 1, ''))
                n += 1
                if not isinstance(got, int):
                    bad.append(got)
        writers = [threading.Thread(target=writer, args=(k,)) for k in range(3)]
        before_rounds = len(t.lines)
        for th in writers:
            th.start()
        rounds = []
        try:
            for _ in range(5):
                rounds.append([value(x) for x in at_once(3, 'putBack', b64)])
        finally:
            stop.set()
            for th in writers:
                th.join()
        # (a request that died with the database open, or the last two
        # that closed it at one moment, leave SQLite's log beside it:
        # the next restore folds it into the file it keeps)
        died = subprocess.run([sys.executable, '-c', 'import os, sqlite3, sys\n'
                               'db = sqlite3.connect(sys.argv[1])\n'
                               'db.execute("PRAGMA journal_mode = WAL")\n'
                               'db.execute("INSERT INTO items (name, count, note) VALUES (\'left open\', 1, \'\')")\n'
                               'db.commit()\n'
                               'os._exit(0)\n', os.path.join(data, 'shop.21.sqlite')],
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60)
        left = [x for x in shop_files() if x.startswith('shop.21.sqlite-')]
        b = value(call('putBack', b64))
        files = [x for x in shop_files() if x.endswith('.sqlite')]
        # (seen before the file is opened here, which would itself fold
        # the log in)
        after = shop_files()
        try:
            db = sqlite3.connect(os.path.join(data, 'shop.21.sqlite'))
            kept = db.execute("SELECT COUNT(*) FROM items WHERE name = 'left open'").fetchone()[0]
            db.close()
        except sqlite3.Error as e:
            kept = str(e)
        results.add('sql: the log a request that died left beside the database is folded into the file the next restore keeps',
                    died.returncode == 0 and sorted(left) == ['shop.21.sqlite-shm', 'shop.21.sqlite-wal'] and b is True
                    and files == ['shop.21.sqlite', 'shop.22.sqlite'] and kept == 1
                    and not [x for x in after if not x.endswith('.sqlite') and x != 'shop.now'],
                    '%s %s %s %s %s %s' % (died.returncode, died.stderr[-200:], left, b, kept, after))
        # (what the server wrote of a call that failed is shown with the
        # row: "status 500 internal" alone, on Windows on 2026-12-19,
        # said nothing of why)
        results.add('sql: requests that open the database while restores come and go all answer, and every file is tidied after',
                    rounds == [[True] * 3] * 5 and not bad and b is True
                    and files == ['shop.21.sqlite', 'shop.22.sqlite'] and now_says() == '22'
                    and not [x for x in shop_files() if not x.endswith('.sqlite') and x != 'shop.now'],
                    '%s %s %s %s %s' % (rounds, bad[:5], b, shop_files(),
                                        [x[:300] for x in t.lines[before_rounds:] if 'beyond-remote ' in x][:5] if bad else ''))
        # (back to two files, as the checks below began with them)
        os.rename(os.path.join(data, 'shop.21.sqlite'), os.path.join(data, 'shop.5.sqlite'))
        os.rename(os.path.join(data, 'shop.22.sqlite'), os.path.join(data, 'shop.6.sqlite'))
        with open(os.path.join(data, 'shop.now'), 'w', encoding='utf-8', newline='\n') as f:
            f.write('6')

        base = value(call('countItems'))
        # (by hand, with no request running: the two files numbered past
        # nine, an older one left behind, and files of names the library
        # never gives one)
        os.rename(os.path.join(data, 'shop.5.sqlite'), os.path.join(data, 'shop.10.sqlite'))
        os.rename(os.path.join(data, 'shop.6.sqlite'), os.path.join(data, 'shop.11.sqlite'))
        other = sqlite3.connect(os.path.join(data, 'shop.2.sqlite'))
        other.execute('CREATE TABLE items (id INTEGER PRIMARY KEY, name TEXT)')
        other.commit()
        other.close()
        for name in ('shop.0100.sqlite', 'shop.notes.sqlite'):
            with open(os.path.join(data, name), 'wb') as f:
                f.write(b'not a database')
        seen = []
        for text in ['10', '1', '0', 'junk', None, '0100', '7']:
            if text is None:
                os.remove(os.path.join(data, 'shop.now'))
            else:
                with open(os.path.join(data, 'shop.now'), 'w', encoding='utf-8', newline='\n') as f:
                    f.write(text)
            seen.append(value(call('countItems')))
        files = [x for x in shop_files() if x.endswith('.sqlite')]
        results.add('sql: what shop.now says is only a guide: behind, wrong or missing, the newest file is the database',
                    isinstance(base, int) and seen == [base] * 7
                    and files == ['shop.0100.sqlite', 'shop.10.sqlite', 'shop.11.sqlite', 'shop.2.sqlite', 'shop.notes.sqlite'],
                    '%s %s %s' % (base, seen, shop_files()))

        raw3 = base64.b64decode(value(call('addAndBackUp', 'just added')) or '')
        with open(copy, 'wb') as f:
            f.write(raw3)
        try:
            db = sqlite3.connect(copy)
            n = db.execute("SELECT COUNT(*) FROM items WHERE name = 'just added'").fetchone()[0]
            db.close()
        except sqlite3.Error as e:
            n = str(e)
        results.add('sql: a backup holds what the request that takes it wrote just before', n == 1, str(n))

        # (On Windows, SQLite that meets the file while another process
        # holds it without sharing writing, as a restore renaming it into
        # place does, opens it read-only and fails at the first write:
        # seen on 2026-12-20. A handle of that kind is held here by hand
        # on the database now, and let go the moment the request's first
        # connection shows itself, by the log files it makes.)
        if os.name != 'nt':
            results.skip('sql: a database opened read-only while another process holds it (Windows alone)')
        else:
            names = [x for x in shop_files() if re.match(r'^shop\.[1-9][0-9]*\.sqlite$', x)]
            now = os.path.join(data, max(names, key=lambda x: int(x.split('.')[1])))
            before = value(call('countItems'))
            # (no request has it open: SQLite took its log files away)
            quiet = not os.path.exists(now + '-shm') and not os.path.exists(now + '-wal')
            held = hold_without_writing(now)
            answer = {}

            def adder(label):
                answer[label] = value(call('addItem', label, 1, ''))
            th = threading.Thread(target=adder, args=('held a moment',))
            th.start()
            until = time.time() + 60
            while th.is_alive() and not os.path.exists(now + '-shm') and time.time() < until:
                time.sleep(0.001)
            seen = os.path.exists(now + '-shm')
            let_go(held)
            th.join()
            results.add('sql: a database SQLite opened read-only while another process held it is opened again, '
                        'and the write is kept',
                        quiet and seen and isinstance(answer.get('held a moment'), int)
                        and value(call('countItems')) == before + 1,
                        '%s %s %s %s' % (quiet, seen, answer, value(call('countItems'))))
            mid = value(call('countItems'))
            mark = len(t.lines)
            held = hold_without_writing(now)
            try:
                kept = value(call('addItem', 'held throughout', 1, ''))
                read = value(call('countItems'))
            finally:
                let_go(held)
            log = '\n'.join(x for x in t.lines[mark:] if x.startswith('engine stderr'))
            after = value(call('addItem', 'let go', 1, ''))
            results.add('sql: a database that stays read-only is read as before, and a write to it refused as before',
                        kept == 'status 500 internal' and 'attempt to write a readonly database' in log
                        and read == mid and isinstance(after, int),
                        '%s %s %s %s' % (kept, read, after, log[-300:]))
    finally:
        t.close()


def hold_without_writing(path):
    """A handle on path, from this process, that lets others read it but
    not write it (Windows alone)."""
    import ctypes
    from ctypes import wintypes
    k32 = ctypes.WinDLL('kernel32', use_last_error=True)
    k32.CreateFileW.restype = wintypes.HANDLE
    k32.CreateFileW.argtypes = [wintypes.LPCWSTR, wintypes.DWORD, wintypes.DWORD, ctypes.c_void_p,
                                wintypes.DWORD, wintypes.DWORD, wintypes.HANDLE]
    # (GENERIC_READ, FILE_SHARE_READ alone, OPEN_EXISTING)
    h = k32.CreateFileW(path, 0x80000000, 1, None, 3, 0, None)
    if not h or h == wintypes.HANDLE(-1).value:
        raise OSError('could not hold %s: %s' % (path, ctypes.get_last_error()))
    return h


def let_go(handle):
    import ctypes
    ctypes.WinDLL('kernel32').CloseHandle(ctypes.c_void_p(handle))


PUBLISH_PAGE = """<?lc
set the errorMode to "stderr"
start using stack "../private/jsoncodec.livecodescript"
start using stack "../private/beyond-remote-server.livecodescript"
remoteApp "../private/publish-app.livecodescript"
remoteExpose "whichRelease,keep,kept,secretOf"
remoteServe
?>
"""

PUBLISH_APP = """script "PublishCheckApp"
-- beyond-remote: server-only
-- An application of remote_check.py's own (check_publish): a release
-- that says which it is, and what every release shares.

function whichRelease
   return "%s"
end whichRelease

function keep pText
   remoteStorePut "kept", "text", pText
   return true
end keep

function kept
   return remoteStoreGet("kept", "text")
end kept

-- (how long it is: the library never lets a secret out in an answer)
function secretOf pName
   return the number of chars of remoteSecret(pName)
end secretOf
"""


def publish_app(top, release, broken=False):
    """An application folder for check_publish, whose whichRelease
    answers release; broken, its page is not one the engine can run."""
    app = os.path.join(top, 'app-' + release)
    os.makedirs(os.path.join(app, 'site'))
    os.makedirs(os.path.join(app, 'private'))
    with open(os.path.join(app, 'site', 'remote.lc'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(PUBLISH_PAGE.replace('remoteServe\n', 'put (\nremoteServe\n') if broken else PUBLISH_PAGE)
    with open(os.path.join(app, 'site', '.htaccess'), 'w', encoding='utf-8', newline='\n') as f:
        f.write('Require all granted\n')
    with open(os.path.join(app, 'private', 'publish-app.livecodescript'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(PUBLISH_APP % release)
    return app


def check_publish(engine, work, results, repo):
    """remote_kit.py publish, rollback and releases: releases side by
    side, one current, state and secrets shared, a move from one to
    another that each request sees whole, a release that answers wrong
    not left current, and the old ones pruned."""
    if os.name == 'nt':
        results.skip('publish: links between folders (Linux and macOS)')
        return
    top = os.path.join(work, 'publish')
    to = os.path.join(top, 'site-root')
    os.makedirs(top)
    errors, warnings, first = remote_kit.publish(publish_app(top, 'one'), to, repo)
    shared_state = os.path.join(to, 'shared', 'private', 'state')
    linked = os.path.join(to, 'releases', first or 'none', 'private', 'state')
    results.add('publish: a release is laid out and made current, its state a link to the state every release shares',
                not errors and first is not None and os.readlink(os.path.join(to, 'current')) == 'releases/' + first
                and os.path.islink(linked) and os.readlink(linked) == '../../../shared/private/state'
                and stat.S_IMODE(os.stat(shared_state).st_mode) == 0o700,
                '%s %s %s' % (errors, warnings, first))
    if errors or first is None:
        return
    httpd = remote_kit.server(os.path.join(to, 'current'), engine, 0)
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    port = httpd.server_address[1]
    try:
        def call(name, *params):
            a = send(port, call=name, params=list(params))
            return (a.json or {}).get('result') if a.status == 200 else 'status %s %s' % (a.status, a.code)

        a = [call('whichRelease'), call('keep', 'kept by one')]
        remote_kit.set_secret(os.path.join(to, 'current'), 'check-key', 'value-of-one-123')
        secrets = os.path.join(to, 'releases', first, 'private', 'remote-secrets.txt')
        a.append(call('secretOf', 'check-key'))
        results.add('publish: a secret kept through current goes to the file every release shares, the link left as it was',
                    a == ['one', True, 16] and os.path.islink(secrets)
                    and os.path.isfile(os.path.join(to, 'shared', 'private', 'remote-secrets.txt'))
                    and stat.S_IMODE(os.stat(secrets).st_mode) == 0o600, str(a))

        errors, warnings, second = remote_kit.publish(publish_app(top, 'two'), to, repo)
        a = [call('whichRelease'), call('kept'), call('secretOf', 'check-key')]
        results.add('publish: the next release is current from the next request, with what the one before kept',
                    not errors and second not in (None, first) and a == ['two', 'kept by one', 16],
                    '%s %s %s' % (errors, second, a))
        call('keep', 'kept by two')
        errors, warnings, back = remote_kit.rollback(to)
        a = [call('whichRelease'), call('kept')]
        names, current = remote_kit.releases(to)
        results.add('publish: rollback leads current to the release before, and the data stays as the newer one left it',
                    not errors and back == first and a == ['one', 'kept by two'] and names == [first, second]
                    and current == first, '%s %s %s %s' % (errors, back, a, names))
        errors, warnings, forward = remote_kit.rollback(to, second)
        out = subprocess.run([sys.executable, os.path.join(repo, 'tools', 'remote', 'remote_kit.py'), 'releases', '--to', to],
                             stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=60).stdout.decode('utf-8', 'replace')
        results.add('publish: rollback to a release named, and "releases" marks the current one',
                    forward == second and call('whichRelease') == 'two' and '%s   (current)' % second in out and first in out,
                    out)

        url = 'http://127.0.0.1:%d/remote.lc' % port
        errors, warnings, third = remote_kit.publish(publish_app(top, 'three', broken=True), to, repo, probe_url=url)
        names, current = remote_kit.releases(to)
        a = call('whichRelease')
        results.add('publish: a release whose page answers wrong at the address given is not left current, nor kept',
                    errors and 'answered wrong' in errors[0] and third is None and current == second and a == 'two'
                    and names == [first, second], '%s %s %s %s %s' % (errors[:2], third, current, a, names))
        errors, warnings, fourth = remote_kit.publish(publish_app(top, 'four'), to, repo, probe_url=url)
        results.add('publish: a release that answers right at the address given stays current',
                    not errors and fourth is not None and call('whichRelease') == 'four', '%s %s' % (errors, fourth))
        errors, warnings, back = remote_kit.rollback(to)
        a = call('whichRelease')
        remote_kit.rollback(to, fourth)
        results.add('publish: rollback goes to the release just before the current one, not the oldest',
                    back == second and a == 'two' and call('whichRelease') == 'four', '%s %s' % (back, a))
        # (a release changed by hand since: a script left in its site)
        left = os.path.join(to, 'releases', second, 'site', 'left-here.livecodescript')
        with open(left, 'w', encoding='utf-8', newline='\n') as f:
            f.write('on mouseUp\nend mouseUp\n')
        errors, warnings, back = remote_kit.rollback(to, second)
        os.remove(left)
        results.add('publish: a rollback to a release with something wrong in it is refused, and current stays',
                    errors and 'left-here.livecodescript' in errors[0] and back is None and call('whichRelease') == 'four',
                    '%s %s' % (errors, back))
        state_mode = stat.S_IMODE(os.stat(shared_state).st_mode)
        os.chmod(shared_state, 0o755)
        errors, warnings, refused_one = remote_kit.publish(publish_app(top, 'open'), to, repo)
        os.chmod(shared_state, state_mode)
        results.add('publish: a shared state folder that others can read is refused before the release is current',
                    errors and 'can be read by other users' in errors[0] and refused_one is None
                    and call('whichRelease') == 'four' and remote_kit.releases(to)[0] == [first, second, fourth],
                    '%s %s' % (errors, remote_kit.releases(to)))

        # requests while current moves back and forth
        seen = []

        def caller():
            for _ in range(25):
                seen.append(call('whichRelease'))
        threads = [threading.Thread(target=caller) for _ in range(3)]
        for th in threads:
            th.start()
        for n in range(6):
            remote_kit.rollback(to, second if n % 2 == 0 else fourth)
        for th in threads:
            th.join()
        results.add('publish: requests made while current moves are each answered by one release or the other',
                    len(seen) == 75 and set(seen) <= {'two', 'four'}, str(sorted(set(map(str, seen)))))

        remote_kit.rollback(to, fourth)
        errors, warnings, fifth = remote_kit.publish(publish_app(top, 'five'), to, repo, keep=2)
        names, current = remote_kit.releases(to)
        results.add('publish: the releases beyond --keep go, never the current one or the one before; what is shared stays',
                    not errors and names == [fourth, fifth] and current == fifth and call('kept') == 'kept by two'
                    and call('secretOf', 'check-key') == 16 and os.path.isdir(shared_state),
                    '%s %s %s' % (errors, names, current))
        # (rolled back to the one before, then a new release: the one
        # rolled back from is older than current's and newer than the
        # new one's before, and is kept among the newest)
        remote_kit.rollback(to)
        errors, warnings, sixth = remote_kit.publish(publish_app(top, 'six'), to, repo, keep=3)
        names, current = remote_kit.releases(to)
        results.add('publish: after a rollback, a new release keeps as many of the newest as it is told',
                    not errors and names == [fourth, fifth, sixth] and current == sixth and call('whichRelease') == 'six',
                    '%s %s %s' % (errors, names, current))
        # (a server whose clock was set back: the new release is current
        # and the oldest by name, and is kept with the newest)
        errors, warnings, old = remote_kit.publish(publish_app(top, 'old-clock'), to, repo, keep=2, now=0)
        names, current = remote_kit.releases(to)
        results.add('publish: a release made with the clock set back is kept while it is current',
                    not errors and old == '19700101-000000' and current == old and names == [old, fifth, sixth]
                    and call('whichRelease') == 'old-clock', '%s %s %s' % (errors, names, current))
    finally:
        httpd.shutdown()
        httpd.server_close()

    refused = []
    plain = os.path.join(top, 'plain')
    remote_kit.deploy(publish_app(top, 'plain'), plain, repo)
    with open(os.path.join(top, 'a-file'), 'w') as f:
        f.write('x')
    by_hand = os.path.join(top, 'by-hand')
    remote_kit.publish(publish_app(top, 'by-hand'), by_hand, repo)
    os.remove(os.path.join(by_hand, 'current'))
    os.mkdir(os.path.join(by_hand, 'current'))
    lone = os.path.join(top, 'lone')
    remote_kit.publish(publish_app(top, 'lone'), lone, repo)
    for how in ((lambda: remote_kit.publish(publish_app(top, 'seven'), plain, repo)),
                (lambda: remote_kit.publish(publish_app(top, 'eight'), os.path.join(top, 'a-file'), repo)),
                (lambda: remote_kit.publish(publish_app(top, 'nine'), by_hand, repo)),
                (lambda: remote_kit.publish(publish_app(top, 'ten'), os.path.join(top, 'new-root'), repo, keep=1)),
                (lambda: remote_kit.rollback(lone)),
                (lambda: remote_kit.rollback(lone, '20000101-000000')),
                (lambda: remote_kit.releases(plain))):
        try:
            how()
            refused.append(None)
        except remote_kit.KitError as e:
            refused.append(str(e))
    results.add('publish: a folder publish did not make, a current changed by hand, a keep below 2 and a release '
                'that is not there are refused',
                all(refused) and 'not a folder "publish" made' in refused[0] and 'is not a folder' in refused[1]
                and 'changed by hand' in refused[2] and '2 or more' in refused[3] and 'no release before' in refused[4]
                and 'has no release' in refused[5] and not os.path.exists(os.path.join(top, 'new-root', 'releases')),
                str(refused))


MAIL_PAGE = """<?lc
start using stack "jsoncodec.livecodescript"
start using stack "beyond-remote-server.livecodescript"
remoteApp "my-app.livecodescript"
local tCode, tOld, tInfo, tLong, tStep
command say pName, pValue
   put pName & "=" & pValue & numToChar(10)
end say
try
   remoteMail "ann@example.org", "Hello", "A body"
   say "nosender", the result
   remoteSetOption "mailFrom", "no-reply@example.org"
   remoteSetOption "mailName", "Check App"
   remoteSetOption "mailCommand", "%(mailer)s"
   remoteMail "ann@example.org", "Gr" & numToCodepoint(252) & numToCodepoint(223) & "e, a subject that is long enough to need more than one word of its kind " & numToCodepoint(8364), "Line one" & return & "caf" & numToCodepoint(233) & return
   say "sent", the result
   remoteSetOption "mailCommand", "%(broken)s"
   remoteMail "ann@example.org", "Hello", "A body"
   say "failed", the result
   remoteSetOption "mailCommand", "%(mailer)s"
   repeat for each line tStep in "ann@example.org" & numToChar(13) & "Bcc: eve@example.org" & return & "-oQ/tmp@example.org" & return & "ann" & return & "ann@example" & return & "a b@example.org" & return & "<ann@example.org>" & return & "ann@example.org,eve@example.org"
      remoteMail tStep, "Hello", "A body"
      say "badto", the result
   end repeat
   remoteMail "ann@example.org", "Hello" & numToChar(10) & "Bcc: eve@example.org", "A body"
   say "badsubject", the result
   remoteMail "ann@example.org", empty, "A body"
   say "nosubject", the result
   repeat 100001
      put "x" after tLong
   end repeat
   remoteMail "ann@example.org", "Hello", tLong
   say "longbody", the result
   remoteSetOption "mailFile", "%(mailfile)s"
   remoteSetOption "mailLimit", 3
   repeat 4
      remoteMail "Bob@Example.org", "Hello", "A body"
      say "limit", the result
   end repeat
   remoteMail "carol@example.org", "Hello", "A body"
   say "otheraddress", the result
   remoteSetOption "mailLimit", 0

   remoteUserAdd "dana", "dana-password-1"
   say "resetnouser", remoteUserResetCode("nobody") & "/" & remoteUserConfirmCode("nobody")
   remoteUserSetEmail "dana", "not an address"
   say "bademail", the result
   remoteUserSetEmail "nobody", "x@example.org"
   say "emailnouser", the result
   remoteUserSetEmail "dana", "dana@example.org"
   say "email", the result & "/" & remoteUserEmail("dana") & "/" & remoteUserEmailConfirmed("dana")
   put remoteUserConfirmCode("dana") into tCode
   say "codeshape", matchText(tCode, "^[A-HJ-NP-Z2-9]{5}-[A-HJ-NP-Z2-9]{5}$")
   remoteUserConfirmEmail "dana", "AAAAA-AAAAA"
   say "confirmwrong", the result & "/" & remoteUserEmailConfirmed("dana")
   remoteUserConfirmEmail "dana", " " & the toLower of char 1 to 5 of tCode & " " & char 7 to 11 of tCode & " "
   say "confirm", the result & "/" & remoteUserEmailConfirmed("dana")
   remoteUserConfirmEmail "dana", tCode
   say "confirmtwice", the result
   put remoteUserInfo("dana") into tInfo
   say "info", (tInfo["codes"] is empty) & "/" & (tInfo["hash"] is empty) & "/" & tInfo["email"] & "/" & tInfo["emailConfirmed"]

   put remoteUserResetCode("dana") into tOld
   put remoteUserResetCode("dana") into tCode
   remoteUserResetPassword "dana", tOld, "a-new-password-1"
   say "oldcode", the result
   remoteUserResetPassword "dana", tCode, "short"
   say "weak", the result
   remoteUserConfirmEmail "dana", tCode
   say "wrongkind", the result
   remoteUserResetPassword "dana", tCode, "a-new-password-1"
   say "reset", the result & "/" & remoteUserCheck("dana", "a-new-password-1") & "/" & remoteUserCheck("dana", "dana-password-1")
   remoteUserResetPassword "dana", tCode, "another-password-1"
   say "resettwice", the result & "/" & remoteUserCheck("dana", "a-new-password-1")

   put remoteUserResetCode("dana") into tCode
   repeat 5
      remoteUserResetPassword "dana", "ZZZZZ-ZZZZZ", "another-password-1"
   end repeat
   remoteUserResetPassword "dana", tCode, "another-password-1"
   say "fivetries", the result & "/" & remoteUserCheck("dana", "a-new-password-1")

   remoteSetOption "codeLifetime", 60
   put remoteUserResetCode("dana") into tCode
   remoteUserSetPassword "dana", "set-by-hand-1"
   remoteUserResetPassword "dana", tCode, "another-password-1"
   say "afterchange", the result & "/" & remoteUserCheck("dana", "set-by-hand-1")

   put remoteUserResetCode("dana") into tCode
   remoteUserDisable "dana"
   remoteUserResetPassword "dana", tCode, "another-password-1"
   say "disabled", the result & "/" & remoteUserResetCode("dana")
   remoteUserEnable "dana"

   remoteUserSetEmail "dana", "dana2@example.org"
   say "newemail", remoteUserEmailConfirmed("dana")

   put empty into url "binfile:%(mailfile)s"
   remoteUserSendReset "dana"
   say "sendreset", the result
   remoteUserSendReset "nobody"
   say "sendresetnouser", the result
   remoteUserSendConfirm "dana", "My Shop"
   say "sendconfirm", the result
   remoteUserAdd "erin", "erin-password-1"
   remoteUserSendConfirm "erin"
   say "sendconfirmnoaddress", the result
   remoteUserSendReset "erin"
   say "sendresetnoaddress", the result
   say "problem", remoteUserProblem("bad_code") & "/" & remoteUserProblem("bad_address")
   remoteTidy
   say "done", "yes"
catch tError
   say "THROWN", tError
end try
?>
"""

MAIL_EXPIRE_PAGE = """<?lc
start using stack "jsoncodec.livecodescript"
start using stack "beyond-remote-server.livecodescript"
remoteApp "my-app.livecodescript"
local tCode
remoteSetOption "codeLifetime", 60
if $MAIL_STEP is "make" then
   put remoteUserResetCode("dana")
else
   remoteUserResetPassword "dana", $MAIL_CODE, "the-last-password-1"
   put the result & "/" & remoteUserCheck("dana", "the-last-password-1")
end if
?>
"""


def check_mail(engine, work, results, repo):
    """remoteMail and the codes: a letter as a mailer takes it, nothing a
    caller wrote in its headers, and reset and confirm codes that work
    once, for a while, for one user."""
    import email
    import email.header
    top = os.path.join(work, 'mail')
    app = os.path.join(top, 'app')
    out = os.path.join(top, 'deployment')
    remote_kit.new(app, None, repo)
    errors, _ = remote_kit.deploy(app, out, repo)
    results.add('mail: the application deploys', not errors, str(errors))
    if errors:
        return
    private = os.path.join(out, 'private')
    got = os.path.join(top, 'got.eml')
    mailfile = os.path.join(top, 'letters.mbox')
    mailer = os.path.join(top, 'mailer.sh')
    broken = os.path.join(top, 'broken.sh')
    with open(mailer, 'w', newline='\n') as f:
        f.write('#!/bin/sh\necho "$@" > "%s.args"\ncat > "%s"\n' % (got, got))
    with open(broken, 'w', newline='\n') as f:
        f.write('#!/bin/sh\ncat > /dev/null\necho "no relay today" >&2\nexit 75\n')
    os.chmod(mailer, 0o755)
    os.chmod(broken, 0o755)
    with open(os.path.join(private, 'mail.lc'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(MAIL_PAGE % {'mailer': mailer.replace('\\', '/') + ' -t -i', 'broken': broken.replace('\\', '/'),
                             'mailfile': mailfile.replace('\\', '/')})
    env = dict((k, v) for k, v in os.environ.items()
               if k not in ('GATEWAY_INTERFACE', 'REQUEST_METHOD', 'DOCUMENT_ROOT', 'PATH_TRANSLATED', 'SCRIPT_FILENAME'))
    # (letters to one address are counted by the hour)
    clear_of_window_end(3600, 120)
    done = subprocess.run([engine, 'mail.lc'], cwd=private, env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=300)
    # the server engine on macOS ends each line it writes with a return
    # alone, whatever the script wrote: either ending is a line's end here
    text = done.stdout.decode('utf-8', 'replace').replace('\r\n', '\n').replace('\r', '\n')
    err = done.stderr.decode('utf-8', 'replace')
    said = {}
    for line in text.split('\n'):
        name, _, value = line.partition('=')
        if name:
            said.setdefault(name, []).append(value)
    results.add('mail: the steps ran to their end', said.get('done') == ['yes'] and 'THROWN' not in said, text[-400:] + err[-300:])

    def one(name):
        return (said.get(name) or ['(not said)'])[0]

    results.add('mail: nothing is sent until mailFrom is set', one('nosender') == 'no_sender', one('nosender'))
    windows = os.name == 'nt'
    if windows:
        # there is no sendmail there: the library says so, and mailFile
        # (below) is the way to try an application out
        results.add('mail: on Windows there is no mailer, and remoteMail says so',
                    one('sent') == 'no_mailer' and one('failed') == 'no_mailer' and not os.path.exists(got),
                    one('sent') + '/' + one('failed'))
    else:
        results.add('mail: a letter is handed to the mailer', one('sent') == '', one('sent'))
    letter = None
    if windows:
        pass
    elif os.path.exists(got):
        with open(got, 'rb') as f:
            raw = f.read()
        letter = email.message_from_bytes(raw)
        subject = str(email.header.make_header(email.header.decode_header(letter['Subject'])))
        body = letter.get_payload(decode=True).decode('utf-8')
        results.add('mail: its headers say who it is from and to, and that a program wrote it',
                    letter['From'] == '"Check App" <no-reply@example.org>' and letter['To'] == 'ann@example.org'
                    and letter['Auto-Submitted'] == 'auto-generated' and letter['Message-ID'].endswith('@example.org>')
                    and letter['Date'] is not None, str(letter.items()))
        results.add('mail: a subject that is not plain reads as it was written',
                    subject == 'Grüße, a subject that is long enough to need more than one word of its kind €', repr(subject))
        results.add('mail: and no line of it is longer than a header line may be',
                    all(len(line) <= 78 for line in raw.split(b'\n')), str(max(len(line) for line in raw.split(b'\n'))))
        results.add('mail: the body is UTF-8, whole', body == 'Line one\ncafé\n', repr(body))
        with open(got + '.args') as f:
            results.add('mail: the mailer is given the command\'s own words and nothing of the letter', f.read().strip() == '-t -i')
    else:
        results.add('mail: the mailer was given a letter', False, err[-300:])
    if not windows:
        results.add('mail: a mailer that fails is "mail_failed", and what it said is logged',
                    one('failed') == 'mail_failed' and 'no relay today' in err and 'call remoteMail' in err, one('failed') + err[-300:])
    results.add('mail: an address with a line break, a second address or the look of an option is refused',
                said.get('badto') == ['bad_address'] * 7, str(said.get('badto')))
    results.add('mail: a subject with a line break is refused, and an empty one',
                one('badsubject') == 'bad_subject' and one('nosubject') == 'bad_subject', one('badsubject') + '/' + one('nosubject'))
    results.add('mail: a body over the limit is refused', one('longbody') == 'bad_body', one('longbody'))
    results.add('mail: one address gets no more letters in an hour than mailLimit, whatever its capitals',
                said.get('limit') == ['', '', '', 'mail_limit'], str(said.get('limit')))
    results.add('mail: another address still gets one', one('otheraddress') == '', one('otheraddress'))
    letters = []
    if os.path.exists(mailfile):
        with open(mailfile, 'rb') as f:
            letters = [email.message_from_bytes(part.split(b'\n', 1)[1]) for part in f.read().split(b'From beyond-remote ')[1:]]
    results.add('mail: with mailFile the letters are kept in the file and none is sent',
                [m['To'] for m in letters] == ['dana2@example.org', 'dana2@example.org'], str([m['To'] for m in letters]))

    results.add('codes: none is made for a user there is none of', one('resetnouser') == '/', one('resetnouser'))
    results.add('codes: an address is kept only when it is one, for a user there is',
                one('bademail') == 'bad_address' and one('emailnouser') == 'no_user'
                and one('email') == '/dana@example.org/false', '%s %s %s' % (one('bademail'), one('emailnouser'), one('email')))
    results.add('codes: a code is ten characters a person can read off', one('codeshape') == 'true', one('codeshape'))
    results.add('codes: a wrong confirm code confirms nothing', one('confirmwrong') == 'bad_code/false', one('confirmwrong'))
    results.add('codes: the right one does, however it was typed', one('confirm') == '/true', one('confirm'))
    results.add('codes: and only once', one('confirmtwice') == 'bad_code', one('confirmtwice'))
    results.add('codes: remoteUserInfo gives the address and neither a hash nor a code',
                one('info') == 'true/true/dana@example.org/true', one('info'))
    results.add('codes: a new reset code ends the one before it', one('oldcode') == 'bad_code', one('oldcode'))
    results.add('codes: a weak password is refused and the code still holds', one('weak') == 'weak_password', one('weak'))
    results.add('codes: a reset code confirms no address', one('wrongkind') == 'bad_code', one('wrongkind'))
    results.add('codes: the reset code sets the new password', one('reset') == '/true/false', one('reset'))
    results.add('codes: and works once', one('resettwice') == 'bad_code/true', one('resettwice'))
    results.add('codes: the fifth wrong try ends a code', one('fivetries') == 'bad_code/true', one('fivetries'))
    results.add('codes: a password set another way ends a reset code', one('afterchange') == 'bad_code/true', one('afterchange'))
    results.add('codes: a disabled user has none', one('disabled') == 'bad_code/', one('disabled'))
    results.add('codes: a new address is not confirmed', one('newemail') == 'false', one('newemail'))
    results.add('codes: asking for a reset letter says the same for a user, a stranger and a user with no address',
                one('sendreset') == '' and one('sendresetnouser') == '' and one('sendresetnoaddress') == '',
                '%r %r %r' % (one('sendreset'), one('sendresetnouser'), one('sendresetnoaddress')))
    results.add('codes: a confirm letter for a user with no address says so',
                one('sendconfirm') == '' and one('sendconfirmnoaddress') == 'no_address', one('sendconfirm') + '/' + one('sendconfirmnoaddress'))
    results.add('codes: every word has its sentence',
                one('problem') == 'That code is wrong, used or too old. Ask for a new one./That is not an email address.', one('problem'))
    if len(letters) == 2:
        reset = letters[0].get_payload(decode=True).decode('utf-8')
        confirm = letters[1].get_payload(decode=True).decode('utf-8')
        code = re.search(r'The code is: ([A-Z2-9]{5}-[A-Z2-9]{5})\n', reset)
        results.add('codes: the reset letter names the user, the application and the code',
                    code is not None and 'for dana at Check App.' in reset and letters[0]['Subject'] == 'Your Check App code', reset)
        results.add('codes: the confirm letter names the application it was told',
                    'at My Shop.' in confirm and letters[1]['Subject'] == 'Confirm your address for My Shop', confirm)
        # the code of the letter is the one that works, and a code too old is not
        with open(os.path.join(private, 'expire.lc'), 'w', encoding='utf-8', newline='\n') as f:
            f.write(MAIL_EXPIRE_PAGE)

        def step(what, code_text=''):
            done = subprocess.run([engine, 'expire.lc'], cwd=private, env=dict(env, MAIL_STEP=what, MAIL_CODE=code_text),
                                  stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=120)
            return done.stdout.decode('utf-8', 'replace')

        if code is not None:
            results.add('codes: the code in the letter sets the password, from another process',
                        step('use', code.group(1)) == '/true', '')
        fresh = step('make')
        # make the code old by hand: there is no waiting an hour in a check
        aged = age_codes(engine, private)
        results.add('codes: a code past its time is refused', aged and step('use', fresh) == 'bad_code/true', '%s %s' % (aged, fresh))
    kept = os.path.join(private, 'state', 'mail')
    left = [name for name in (os.listdir(kept) if os.path.isdir(kept) else []) if name.startswith('letter-')]
    results.add('mail: no letter is left in the state folder', left == [], str(left))


AGE_PAGE = """<?lc
start using stack "jsoncodec.livecodescript"
start using stack "beyond-remote-server.livecodescript"
remoteApp "my-app.livecodescript"
-- the users' store is not the application's to read, so the record
-- is aged in its file: three lines, then the array
local tData, tHead, tRecord, tAt
put url ("binfile:" & $MAIL_RECORD) into tData
put 0 into tAt
repeat 3
   put tAt + byteOffset(numToByte(10), tData, tAt) into tAt
end repeat
put byte 1 to tAt of tData into tHead
put arrayDecode(byte tAt + 1 to -1 of tData) into tRecord
if tRecord["name"] is "dana" and tRecord["codes"]["reset"]["until"] > the seconds then
   put the seconds - 5 into tRecord["codes"]["reset"]["until"]
   put tHead & arrayEncode(tRecord) into url ("binfile:" & $MAIL_RECORD)
   put "aged"
end if
?>
"""


def age_codes(engine, private):
    with open(os.path.join(private, 'age.lc'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(AGE_PAGE)
    store = os.path.join(private, 'state', 'store', hashlib.sha1(b'remote.users').hexdigest(),
                         hashlib.sha1(b'dana').hexdigest() + '.rec')
    done = subprocess.run([engine, 'age.lc'], cwd=private, env=dict(os.environ, MAIL_RECORD=store.replace('\\', '/')),
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=120)
    return done.stdout.decode('utf-8', 'replace') == 'aged'


def _as_user(user):
    """A command's first words to run it as another user: root cannot
    run either database server, and has runuser to step down with."""
    if os.name == 'nt' or os.geteuid() != 0:
        return []
    return ['runuser', '-u', user, '--'] if shutil.which('runuser') else None


def _free_port():
    with socket.socket() as sock:
        sock.bind(('127.0.0.1', 0))
        return sock.getsockname()[1]


def _find(*names):
    for name in names:
        found = shutil.which(name)
        if found:
            return found
    for folder in sorted(glob.glob('/usr/lib/postgresql/*/bin'), reverse=True) + ['/usr/sbin', '/usr/local/mysql/bin']:
        for name in names:
            if os.path.isfile(os.path.join(folder, name)):
                return os.path.join(folder, name)
    return None


def start_postgresql(top):
    """A PostgreSQL server of this check's own, in a folder of its own:
    (settings, a function that runs SQL and returns its text, a function
    that stops it), or a word on why not."""
    initdb, pg_ctl, psql = _find('initdb'), _find('pg_ctl'), _find('psql')
    if not (initdb and pg_ctl and psql):
        return 'no initdb, pg_ctl and psql here'
    step = _as_user('postgres')
    if step is None:
        return 'root, and no runuser to start it as postgres'
    home = tempfile.mkdtemp(prefix='oxt-remote-pg-')
    os.chmod(home, 0o777)
    data = os.path.join(home, 'data')
    pwfile = os.path.join(home, 'pw')
    with open(pwfile, 'w') as f:
        f.write('admin-pw-1\n')
    os.chmod(pwfile, 0o644)
    port = _free_port()
    made = subprocess.run(step + [initdb, '-D', data, '-A', 'md5', '-U', 'stockadmin', '--pwfile=' + pwfile, '-E', 'UTF8', '--locale=C'],
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=180)
    if made.returncode != 0:
        return 'initdb failed: ' + made.stdout.decode('utf-8', 'replace')[-200:]
    began = subprocess.run(step + [pg_ctl, '-D', data, '-o', '-p %d -k %s -c listen_addresses=127.0.0.1' % (port, home),
                                   '-l', os.path.join(home, 'log'), '-w', 'start'],
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=180)
    if began.returncode != 0:
        return 'the server did not start: ' + began.stdout.decode('utf-8', 'replace')[-200:]

    def stop():
        subprocess.run(step + [pg_ctl, '-D', data, '-m', 'immediate', 'stop'], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=60)
        shutil.rmtree(home, ignore_errors=True)

    def sql(text, user='stock', password='stock-pw-1', base='stock'):
        done = subprocess.run([psql, '-h', '127.0.0.1', '-p', str(port), '-U', user, '-d', base, '-At', '-F', '|', '-v', 'ON_ERROR_STOP=1', '-c', text],
                              env=dict(os.environ, PGPASSWORD=password, PGCLIENTENCODING='UTF8'), stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=120)
        return done.stdout.decode('utf-8', 'replace').strip()

    sql("CREATE USER stock PASSWORD 'stock-pw-1'", 'stockadmin', 'admin-pw-1', 'postgres')
    sql("CREATE DATABASE stock OWNER stock ENCODING 'UTF8' TEMPLATE template0", 'stockadmin', 'admin-pw-1', 'postgres')
    return ({'kind': 'postgresql', 'host': '127.0.0.1:%d' % port, 'database': 'stock', 'user': 'stock', 'password': 'stock-pw-1'}, sql, stop)


def start_mysql(top):
    """The same of MySQL or MariaDB."""
    server = _find('mariadbd', 'mysqld')
    install = _find('mariadb-install-db', 'mysql_install_db')
    client = _find('mariadb', 'mysql')
    if not (server and client):
        return 'no mysqld or mariadbd, and its client, here'
    step = _as_user('mysql')
    if step is None:
        return 'root, and no runuser to start it as mysql'
    home = tempfile.mkdtemp(prefix='oxt-remote-my-')
    os.chmod(home, 0o777)
    data = os.path.join(home, 'data')
    port = _free_port()
    if install:
        made = subprocess.run(step + [install, '--no-defaults', '--datadir=' + data, '--auth-root-authentication-method=normal'],
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=300)
    else:
        made = subprocess.run(step + [server, '--no-defaults', '--initialize-insecure', '--datadir=' + data],
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=300)
    if made.returncode != 0:
        return 'the data folder could not be made: ' + made.stdout.decode('utf-8', 'replace')[-200:]
    with open(os.path.join(home, 'log'), 'wb') as log:
        running = subprocess.Popen(step + [server, '--no-defaults', '--datadir=' + data, '--socket=' + os.path.join(home, 'sock'),
                                           '--port=%d' % port, '--bind-address=127.0.0.1', '--pid-file=' + os.path.join(home, 'pid'),
                                           '--mysqlx=OFF' if 'mysqld' in os.path.basename(server) and not install else '--skip-name-resolve'],
                                   stdout=log, stderr=subprocess.STDOUT)

    def stop():
        running.terminate()
        try:
            running.wait(timeout=30)
        except subprocess.TimeoutExpired:
            running.kill()
        shutil.rmtree(home, ignore_errors=True)

    def sql(text, user='stock', password='stock-pw-1', base='stock'):
        words = [client, '--no-defaults', '-h', '127.0.0.1', '-P', str(port), '--protocol=TCP', '-u', user, '-N', '-B',
                 '--default-character-set=utf8mb4', '-e', text]
        if base:
            words.append(base)
        # the password goes by the environment: given on the command
        # line, MySQL's own client (not MariaDB's) writes a warning into
        # what is read here as the answer
        env = dict(os.environ)
        env.pop('MYSQL_PWD', None)
        if password:
            env['MYSQL_PWD'] = password
        done = subprocess.run(words, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=120, env=env)
        return done.stdout.decode('utf-8', 'replace').strip().replace('\t', '|')

    for _ in range(60):
        if sql('SELECT 1', 'root', '', '') == '1':
            break
        if running.poll() is not None:
            break
        time.sleep(1)
    else:
        stop()
        return 'the server did not answer'
    if running.poll() is not None:
        shutil.rmtree(home, ignore_errors=True)
        return 'the server did not start'
    sql("CREATE DATABASE stock CHARACTER SET utf8mb4", 'root', '', '')
    for host in ('localhost', '127.0.0.1', '%'):
        sql("CREATE USER 'stock'@'%s' IDENTIFIED BY 'stock-pw-1'" % host, 'root', '', '')
        sql("GRANT ALL ON stock.* TO 'stock'@'%s'" % host, 'root', '', '')
    return ({'kind': 'mysql', 'host': '127.0.0.1:%d' % port, 'database': 'stock', 'user': 'stock', 'password': 'stock-pw-1'}, sql, stop)


def check_stock_servers(engine, work, results, repo):
    """The stock sample with its list in PostgreSQL and in MySQL or
    MariaDB: the same script, told which by private/stock-database.txt,
    against a server this check starts for itself where the machine has
    one installed. What the script kept is then read with the
    database's own client."""
    for label, start in (('postgresql', start_postgresql), ('mysql', start_mysql)):
        if os.name == 'nt':
            results._log('SKIP  stock on %s: not started on Windows (not a pass)' % label)
            continue
        try:
            got = start(os.path.join(work, 'stock-' + label))
        except (OSError, subprocess.SubprocessError) as e:
            got = 'it could not be started: %s' % e
        if isinstance(got, str):
            results._log('SKIP  stock on %s: %s (not a pass)' % (label, got))
            continue
        settings, sql, stop = got
        try:
            stock_on_server(engine, os.path.join(work, 'stock-' + label), results, repo, label, settings, sql)
        finally:
            stop()


def stock_on_server(engine, top, results, repo, label, settings, sql):
    say = 'stock on %s: ' % label
    out = os.path.join(top, 'deployment')
    errors, _ = remote_kit.deploy(os.path.join(repo, 'tools', 'remote', 'sample', 'stock'), out, repo)
    results.add(say + 'the sample deploys', not errors, str(errors))
    if errors:
        return
    with open(os.path.join(out, 'private', 'stock-database.txt'), 'w', encoding='utf-8', newline='\n') as f:
        f.write('# where the list is kept\n' + ''.join('%s: %s\n' % (k, v) for k, v in settings.items()))
    lines = []
    httpd = remote_kit.server(out, engine, 0, log=lines.append)
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    port = httpd.server_address[1]
    try:
        def call(name, *params):
            return send(port, call=name, params=list(params))

        def value(a):
            return (a.json or {}).get('result') if a.status == 200 else 'status %s: %s' % (a.status, a)

        def names(got):
            return [i.get('name') for i in got.get('items') or []] if isinstance(got, dict) else got

        try:
            errors, warnings, _ = remote_kit.probe('http://127.0.0.1:%d/remote.lc' % port, kit=out)
        except remote_kit.KitError as e:
            errors, warnings = [str(e)], []
        results.add(say + 'looked at from outside, nothing private is served, the settings least of all',
                    not errors and not warnings and send(port, method='GET', path='/stock-database.txt').status == 404
                    and send(port, method='GET', path='/../private/stock-database.txt').status in (400, 403, 404), '; '.join(errors + warnings))
        got = value(call('items'))
        results.add(say + 'an empty list at first, its table made by the first call',
                    got == {'items': '', 'total': 0, 'pieces': 0, 'worth': 0, 'page': 1, 'pages': 1, 'most': 200}, str(got) + '\n'.join(lines[-2:]))
        if not isinstance(got, dict):
            return
        results.add(say + 'no SQLite file is made beside it',
                    not os.path.exists(os.path.join(out, 'private', 'state', 'data', 'stock.sqlite')), '')
        hinge = value(call('addItem', '  Brass hinge ', 40, 275))
        results.add(say + 'an item is added, its name trimmed',
                    hinge == {'id': 1, 'name': 'Brass hinge', 'quantity': 40, 'cents': 275}, str(hinge))
        wide = 'Zoë’s 日本 \U0001F600 panel'
        got = value(call('addItem', wide, 6, 3800))
        results.add(say + 'a name in any writing comes back as it was sent', isinstance(got, dict) and got.get('name') == wide, str(got))
        hostile = "Robert'); DROP TABLE items;-- \" % _ \\"
        got = value(call('addItem', hostile, 1, 100))
        results.add(say + 'a name that looks like SQL is kept as a name', isinstance(got, dict) and got.get('name') == hostile, str(got))
        refused(results, say + 'a name is there once, whatever its capitals', call('addItem', 'BRASS HINGE', 1, 1), 422, 'exists')
        got = value(call('items'))
        results.add(say + 'the list is by name, with what it is worth', names(got) == ['Brass hinge', hostile, wide]
                    and (got.get('total'), got.get('pieces'), got.get('worth')) == (3, 47, 40 * 275 + 6 * 3800 + 100), str(got))
        results.add(say + 'a search finds part of a name, whatever its capitals', names(value(call('items', 'HINGE'))) == ['Brass hinge']
                    and names(value(call('items', '日本'))) == [wide], str(value(call('items', 'HINGE'))))
        results.add(say + 'a search for % or _ or \\ is for those characters', names(value(call('items', '%'))) == [hostile]
                    and names(value(call('items', '_'))) == [hostile] and names(value(call('items', "'"))) == [hostile]
                    and names(value(call('items', '\\'))) == [hostile]
                    and names(value(call('items', 'hin_e'))) == [], str(value(call('items', '%'))) + str(value(call('items', '\\'))))
        got = value(call('takeItem', 1, 3))
        results.add(say + 'some are taken', isinstance(got, dict) and got.get('quantity') == 37, str(got))
        a = call('takeItem', 1, 38)
        results.add(say + 'more than there are is refused, in words', a.status == 422 and (a.json or {}).get('error', {}).get('code') == 'not_enough'
                    and (a.json or {}).get('error', {}).get('message') == 'There are only 37 of Brass hinge.', str(a))
        refused(results, say + 'nothing is taken of what is not there', call('takeItem', 999, 1), 422, 'no_item')
        got = value(call('putBack', 1, 3))
        results.add(say + 'some are put back', isinstance(got, dict) and got.get('quantity') == 40, str(got))
        refused(results, say + 'but not more than are kept of one item', call('putBack', 1, 999990), 422, 'too_many')
        taken = []
        lost = []

        def take():
            # a request that never reached the server is not an answer,
            # and is said: it is a failure of this row, with its reason
            try:
                taken.append(call('takeItem', 1, 4))
            except Exception as e:
                lost.append(repr(e)[:120])
        threads = [threading.Thread(target=take) for _ in range(20)]
        for t in threads:
            t.start()
        for t in threads:
            t.join()
        worked = [a for a in taken if a.status == 200]
        short = [a for a in taken if a.status == 422 and (a.json or {}).get('error', {}).get('code') == 'not_enough']
        left = [i for i in value(call('items', 'hinge')).get('items') or [{}]][0].get('quantity')
        results.add(say + 'of twenty requests at once for forty by fours, ten have them and none goes below nothing',
                    len(worked) == 10 and len(short) == 10 and left == 0, '%d worked, %d refused, %s left: %s' % (
                        len(worked), len(short), left, ([str(a)[:80] for a in taken if a not in worked and a not in short] + lost)[:2]))
        rows = sql('SELECT name, quantity, cents FROM items ORDER BY id').split('\n')
        results.add(say + 'in the database, read with its own client, the names are as they were typed and there is the one table',
                    rows == ['Brass hinge|0|275', wide + '|6|3800', hostile.replace('\\', '\\\\') + '|1|100']
                    or rows == ['Brass hinge|0|275', wide + '|6|3800', hostile + '|1|100'], str(rows))
        sql('INSERT INTO items (name, quantity, cents, changed) VALUES ' + ', '.join("('filler %03d', 1, 1, 0)" % n for n in range(1, 197)))
        got = value(call('items', 'filler', 3))
        results.add(say + 'the list comes a page at a time', isinstance(got, dict) and (got.get('total'), got.get('page'), got.get('pages')) == (196, 3, 20)
                    and names(got) == ['filler %03d' % n for n in range(21, 31)], str(got)[:300])
        results.add(say + 'the list takes two hundred items', isinstance(value(call('addItem', 'the two hundredth', 1, 1)), dict), '\n'.join(lines[-2:]))
        refused(results, say + 'and no more', call('addItem', 'one too many', 1, 1), 422, 'full')
        results.add(say + 'an item is removed, and removing it again is no error', value(call('removeItem', 1)) is True
                    and value(call('removeItem', 1)) is True and value(call('items', 'hinge')).get('total') == 0, '')
        results.add(say + 'which makes room', isinstance(value(call('addItem', 'one more after all', 1, 1)), dict), '')
        text = ' '.join(str(a) for a in taken) + str(call('addItem', 'x', 'y', 'z')) + str(call('items', "'"))
        results.add(say + 'no answer names the database, its user or its password',
                    not any(word in text for word in ('stock-pw-1', settings['host'], 'SQL', 'syntax')), text[:200])
        # a wrong password is the deployer's to see, in the log, and a caller's to know nothing of
        with open(os.path.join(out, 'private', 'stock-database.txt'), 'a', encoding='utf-8', newline='\n') as f:
            f.write('password: not-the-password\n')
        a = call('items')
        results.add(say + 'with a wrong password the caller is told only that it failed, and the log says why',
                    a.status == 500 and 'not-the-password' not in str(a) and 'stock-pw-1' not in str(a)
                    and any('the database could not be opened' in l for l in lines) and not any('not-the-password' in l for l in lines),
                    str(a)[:200] + '\n'.join(lines[-2:]))
    finally:
        httpd.shutdown()
        httpd.server_close()


def check_shared(engine, work, results, repo):
    """The layout "remote_kit.py shared" writes for a shared host, put
    where a host would have it and asked as its web server asks: lc.cgi
    run with a request's variables. On Windows nothing is run (lc.cgi is
    a shell script, and the hosts it is for are not Windows); what was
    written is still looked at."""
    kit = remote_kit.make(os.path.join(work, 'shared-kit'), repo)
    host = os.path.join(work, 'shared-host')
    home = os.path.join(host, 'home', 'app')
    web = os.path.join(host, 'web')
    bin_dir = os.path.join(host, 'engine')
    out = os.path.join(work, 'shared-out')
    posix = os.name != 'nt'
    # (the paths go into lc.cgi as they are, and a temporary folder's
    # name may hold what "shared" refuses: on Windows always, a colon)
    private_path = home.replace(os.sep, '/') if posix else '/home/you/beyond-remote/app'
    engine_path = bin_dir.replace(os.sep, '/') if posix else '/home/you/oxt-beyond-server'
    try:
        errors, warnings = remote_kit.shared(kit, out, '/app', private_path, engine_path)
    except remote_kit.KitError as e:
        results.add('shared: the layout is written', False, str(e))
        return
    results.add('shared: the layout is written', not errors, '; '.join(errors))
    if errors:
        return
    in_web = [name for path, name in remote_kit._files(os.path.join(out, 'web'))]
    scripts = [n for n in in_web if n.lower().endswith(('.lc', '.livecodescript', '.livecode'))]
    results.add('shared: no page and no script is in the web folder', not scripts, ', '.join(scripts))
    results.add('shared: the web folder has the starter, its rules and the pages people open',
                all(n in in_web for n in ('lc.cgi', '.htaccess', 'index.html', 'beyond-remote.js')), ', '.join(in_web))
    outside = [name for path, name in remote_kit._files(os.path.join(out, 'outside-web'))]
    results.add('shared: the page and the private scripts are outside it',
                'site/remote.lc' in outside and 'private/quote-app.livecodescript' in outside
                and 'private/beyond-remote-server.livecodescript' in outside, ', '.join(outside))
    if not posix:
        results._log('SKIP  shared: lc.cgi is a shell script and is not run on Windows (not a pass)')
        return
    shutil.copytree(os.path.join(out, 'outside-web'), home)
    os.makedirs(os.path.join(home, 'private', 'state'), mode=0o700)
    shutil.copytree(os.path.join(out, 'web'), web)
    os.makedirs(bin_dir)
    # (the engine's folder on the host holds the engine under its own
    # name: two lines that start the one under test stand for it)
    with open(os.path.join(bin_dir, 'oxt-beyond-server'), 'w') as f:
        f.write('#!/bin/sh\nexec "%s" "$@"\n' % engine)
    os.chmod(os.path.join(bin_dir, 'oxt-beyond-server'), 0o755)
    cgi = os.path.join(web, 'lc.cgi')
    results.add('shared: lc.cgi can be run', os.access(cgi, os.X_OK), 'mode %o' % os.stat(cgi).st_mode)

    def ask(uri, call='remote.hello', cookie=None):
        body = json.dumps({'v': 1, 'call': call}).encode('utf-8')
        # what a web server gives a CGI program, and no more: lc.cgi sets
        # PATH_TRANSLATED and SCRIPT_FILENAME itself
        env = {'PATH': os.environ.get('PATH', '/usr/bin:/bin'), 'GATEWAY_INTERFACE': 'CGI/1.1',
               'SERVER_PROTOCOL': 'HTTP/1.1', 'SERVER_SOFTWARE': 'remote_check.py', 'SERVER_NAME': '127.0.0.1',
               'SERVER_PORT': '80', 'REMOTE_ADDR': '127.0.0.1', 'HTTP_HOST': '127.0.0.1', 'REQUEST_METHOD': 'POST',
               'QUERY_STRING': uri.partition('?')[2], 'REQUEST_URI': uri, 'SCRIPT_NAME': '/app/lc.cgi',
               'SCRIPT_FILENAME': cgi, 'DOCUMENT_ROOT': host, 'REDIRECT_STATUS': '200',
               'CONTENT_LENGTH': str(len(body)), 'CONTENT_TYPE': 'application/json', 'HTTP_X_BEYOND_REMOTE': '1'}
        if cookie:
            env['HTTP_COOKIE'] = cookie
        p = subprocess.run([cgi], input=body, stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=env, cwd=web,
                           timeout=120)
        status, headers, out_body = remote_kit.parse_cgi(p.stdout)
        return Answer(status, headers, out_body), p

    a, p = ask('/app/remote.lc')
    results.add('shared: the page answers through lc.cgi',
                a.status == 200 and a.json is not None and a.json.get('ok') is True
                and (a.json.get('result') or {}).get('protocol') == 1,
                '%s; exit %s; %s' % (a, p.returncode, p.stderr[:300].decode('utf-8', 'replace')))
    a, p = ask('/app/remote.lc?x=1')
    results.add('shared: and with a query after its address', a.status == 200 and (a.json or {}).get('ok') is True, str(a))
    a, p = ask('/app/remote.lc', call='quoteFor')
    results.add('shared: a call of the application is the application\'s to answer',
                a.json is not None and a.json.get('v') == 1 and a.code != 'no_such_call', str(a))
    a, p = ask('/app/remote.lc', call='brStorePut')
    results.add('shared: what is not exposed is refused there as anywhere', a.code == 'no_such_call', str(a))
    state = os.path.join(home, 'private', 'state')
    results.add('shared: the server keeps its state outside the web folder',
                os.path.isdir(state) and not os.path.exists(os.path.join(web, 'state'))
                and not os.path.exists(os.path.join(web, 'private')), ', '.join(os.listdir(web)))
    for uri in ('/app/lc.cgi', '/app/', '/app/index.html', '/app/remote%2Elc', '/app/remote.lc/x',
                '/app/../outside-web/private/quote-app.livecodescript', '/remote.lc', '/app/other.lc',
                "/app/remote.lc'", '/app/remote.lc;id'):
        a, p = ask(uri)
        results.add('shared: lc.cgi runs the engine for no other address: %s' % uri,
                    a.status == 404 and b'Not found.' in a.body and b'quoteFor' not in a.body, str(a))


    # what is not in its place is said by lc.cgi in a line, with no path;
    # the real engine's folder is put back after each
    real = os.path.join(bin_dir, 'oxt-beyond-server')
    kept = real + '.kept'

    def said(name, words):
        a, p = ask('/app/remote.lc')
        text = a.body.decode('utf-8', 'replace')
        results.add('shared: lc.cgi says what is not in its place: %s' % name,
                    a.status == 500 and text.startswith('Beyond Remote, lc.cgi: ') and words in text
                    and work not in text and p.returncode == 0, '%s; exit %s' % (a, p.returncode))

    os.rename(real, kept)
    said('no engine', 'the engine is not in the folder')
    for name, text, code, words in (
            ('an older C library', "e: /lib64/libc.so.6: version `GLIBC_2.34' not found (required by e)", 1,
             'older than the engine needs'),
            ('a library missing', 'e: error while loading shared libraries: libz.so.1: cannot open', 127,
             'a library it needs is not on this host'),
            ('a program of another kind', 'sh: 1: e: Exec format error', 126, 'not a program this host can run')):
        with open(os.path.join(bin_dir, 'said'), 'w') as f:
            f.write(text + '\n')
        with open(real, 'w') as f:
            f.write('#!/bin/sh\ncat "%s" >&2\nexit %d\n' % (os.path.join(bin_dir, 'said'), code))
        os.chmod(real, 0o755)
        said(name, words)
        os.remove(real)
    os.rename(kept, real)
    page = os.path.join(home, 'site', 'remote.lc')
    os.rename(page, page + '.kept')
    said('no page', 'the page is not in the folder outside the web folder')
    os.rename(page + '.kept', page)
    a, p = ask('/app/remote.lc')
    results.add('shared: and with everything back in its place the page answers again',
                a.status == 200 and (a.json or {}).get('ok') is True, str(a))
    # a host that has a zip from before the engine's new name
    old = os.path.join(bin_dir, 'livecode-community-server')
    os.rename(real, old)
    a, p = ask('/app/remote.lc')
    results.add('shared: an engine under the name a zip had before runs too',
                a.status == 200 and (a.json or {}).get('ok') is True, str(a))
    os.rename(old, real)


def check_own_handlers(engine, work, results, repo):
    """A page that exposes a name the application script does not have
    must not reach a handler of the same name somewhere else: the server
    library's own (remoteSignIn would sign a caller in as anyone), the
    JSON library's, or a private handler of the application."""
    t = TryOut(engine, work, 'kit-own', repo)
    try:
        page_with(t.kit, 'loose.lc', 'remoteSetOption "rateLimit", "0"\n'
                  'remoteExpose "remoteSignIn,remoteUser,jsonEncode,remotePBKDF2Hex,remoteSetOption,remoteSignOut,qaRound"')
        for name, params in (('remoteSignIn', ['mallory']), ('remoteUser', []), ('jsonEncode', ['x']),
                             ('remotePBKDF2Hex', ['p', 's', 1]), ('remoteSetOption', ['allowAppInDocumentRoot', True]),
                             ('remoteSignOut', []), ('qaRound', [1.234])):
            a = send(t.port, path='/loose.lc', call=name, params=params)
            refused(results, 'own handlers: %s is exposed but not the application\'s: not run' % name, a, 500, 'internal')
        a = send(t.port, path='/loose.lc', call='remoteSignIn', params=['mallory'])
        cookie = session_cookie(a)[0]
        a = send(t.port, path='/loose.lc', call='remote.hello', headers={'Cookie': cookie} if cookie else None)
        results.add('own handlers: and nobody was signed in by it', a.code is None and (a.json or {}).get('result', {}).get('user') == '',
                    str(a))
        a = send(t.port, path='/loose.lc', call='remoteSignIn', params=['mallory'], headers={'X-Beyond-Remote-Auth': 'token'})
        results.add('own handlers: nor given a token', a.status == 500 and b'"token"' not in a.body, str(a))
        results.add('own handlers: the log says why', 'the application script has no such handler' in t.log_text(), t.log_text()[-300:])
        a = send(t.port, path='/loose.lc', call='quoteFor', params=[250, 'gold'])
        results.add('own handlers: the application\'s own still answer', a.code is None and a.json['result']['total'] == 2374.24, str(a))
    finally:
        t.close()


def check_tokens(engine, work, results, repo):
    t = TryOut(engine, work, 'kit-tokens', repo)
    try:
        port = t.port
        audit = os.path.join(t.kit, 'private', 'state', 'audit.log')
        page_with(t.kit, 'tok.lc', 'remoteSetOption "rateLimit", "0"\nremoteSetOption "auditFile", "%s"'
                  % audit.replace(os.sep, '/'), replace=(('remoteLimit "signIn", 5, 300\n', ''),))
        page_with(t.kit, 'short.lc', 'remoteSetOption "rateLimit", "0"\nremoteSetOption "tokenLifetime", 1',
                  replace=(('remoteLimit "signIn", 5, 300\n', ''),))
        want = {'X-Beyond-Remote-Auth': 'token'}

        def call(name, params=None, token=None, page='/tok.lc', extra=None):
            headers = dict(want)
            if token is not None:
                headers['X-Beyond-Token'] = token
            headers.update(extra or {})
            return send(port, path=page, call=name, params=params, headers=headers)

        refused(results, 'tokens: a signed-in call with no token', call('loyaltyQuote', [10, 'plain']), 401, 'sign_in')
        a = call('signIn', ['ada', 'lovelace-1843'])
        token = (a.json or {}).get('token', '')
        results.add('tokens: a sign-in that asks for a token gets one, and no cookie',
                    a.status == 200 and re.match(r'^[0-9a-f]{64}$', token) is not None and not a.header('Set-Cookie')
                    and 'csrf' not in a.json, '%s %s' % (a, a.headers))
        a = send(port, path='/tok.lc', call='signIn', params=['ada', 'lovelace-1843'])
        results.add('tokens: a sign-in that does not ask gets none', a.status == 200 and 'token' not in a.json, str(a))
        if not token:
            return
        a = call('loyaltyQuote', [10, 'plain'], token)
        results.add('tokens: a signed-in call with the token', a.status == 200 and a.json['result'].get('customer') == 'ada',
                    str(a))
        a = send(port, path='/tok.lc', call='loyaltyQuote', params=[10, 'plain'], headers={'X-Beyond-Token': token})
        results.add('tokens: the token alone is enough', a.status == 200, str(a))
        a = call('remote.hello', token=token)
        results.add('tokens: hello says who the token is', a.status == 200 and a.json['result'].get('user') == 'ada'
                    and not a.header('Set-Cookie'), '%s %s' % (a, a.headers))
        for label, bad in (('one the server never made', '0' * 64), ('one cut short', token[:-1]),
                           ('one in capitals', token.upper()), ('a path', '../../../etc/passwd'),
                           ('one with a letter changed', ('0' if token[0] != '0' else '1') + token[1:])):
            if bad == token:
                continue
            refused(results, 'tokens: refused with %s' % label, call('loyaltyQuote', [10, 'plain'], bad), 401, 'sign_in')

        folder = os.path.join(t.kit, 'private', 'state', 'tokens')
        names = os.listdir(folder) if os.path.isdir(folder) else []
        kept = b''.join(open(os.path.join(folder, n), 'rb').read() for n in names)
        results.add('tokens: the server keeps a digest, not the token',
                    len(names) == 1 and token not in names and token.encode() not in kept and b'ada' in kept, str(names))
        if os.name != 'nt' and names:
            mode = stat.S_IMODE(os.stat(os.path.join(folder, names[0])).st_mode)
            results.add('tokens: in a file for the server\'s user alone', mode == 0o600, oct(mode))

        a = call('signOut', token=token)
        results.add('tokens: sign-out', a.status == 200, str(a))
        refused(results, 'tokens: the token is dead after sign-out', call('loyaltyQuote', [10, 'plain'], token), 401, 'sign_in')
        results.add('tokens: and its file is gone', not os.listdir(folder), str(os.listdir(folder)))

        a = call('signIn', ['ada', 'lovelace-1843'], page='/short.lc')
        short = (a.json or {}).get('token', '')
        time.sleep(2.2)
        refused(results, 'tokens: a token that has run out', call('loyaltyQuote', [10, 'plain'], short, page='/short.lc'),
                401, 'sign_in')

        refused(results, 'tokens: another site\'s page is refused with a token too',
                call('loyaltyQuote', [10, 'plain'], token, extra={'Origin': 'https://evil.example'}), 403, 'origin_refused')

        # the password helpers
        with open(os.path.join(t.kit, 'site', 'pw.lc'), 'w', encoding='utf-8', newline='\n') as f:
            f.write('<?lc\nstart using stack "../private/jsoncodec.livecodescript"\n'
                    'start using stack "../private/beyond-remote-server.livecodescript"\n'
                    'local tHash, tOther\n'
                    'put "v1=" & remotePBKDF2Hex("passwd", "salt", 1) & ";"\n'
                    'put "v2=" & remotePBKDF2Hex("password", "salt", 4096) & ";"\n'
                    'put "v3=" & remotePBKDF2Hex("Password", "NaCl", 80000) & ";"\n'
                    'remoteSetOption "passwordRounds", 100000\n'
                    'put remotePasswordHash("s3cret " & numToCodepoint(233)) into tHash\n'
                    'put remotePasswordHash("s3cret " & numToCodepoint(233)) into tOther\n'
                    'put "shape=" & matchText(tHash, "^pbkdf2-sha256\\$100000\\$[0-9a-f]{32}\\$[0-9a-f]{64}$") & ";"\n'
                    'put "salted=" & (tHash is not tOther) & ";"\n'
                    'put "right=" & remotePasswordMatches("s3cret " & numToCodepoint(233), tHash) & ";"\n'
                    'put "wrong=" & remotePasswordMatches("s3cret e", tHash) & ";"\n'
                    'put "empty=" & remotePasswordMatches(empty, tHash) & ";"\n'
                    'put "junk=" & remotePasswordMatches("x", "junk") & remotePasswordMatches("x", empty)'
                    ' & remotePasswordMatches("x", "pbkdf2-sha256$999999999$00$" & tHash) & ";"\n?>')
        a = send(port, method='GET', path='/pw.lc')
        text = a.body.decode('utf-8', 'replace')
        # RFC 7914 section 11's first vector's first 32 bytes, RFC 6070's
        # shape with SHA-256 (the widely published 4096-round value), and
        # RFC 7914's second vector
        results.add('tokens: PBKDF2-HMAC-SHA256 gives the published values',
                    'v1=55ac046e56e3089fec1691c22544b605f94185216dde0465e68b9d57c20dacbc;' in text
                    and 'v2=c5e478d59288c841aa530db6845c4c8d962893a001ce4e11a4963873aa98134a;' in text
                    and 'v3=4ddcd8f60b98be21830cee5ef22701f9641a4418d04c0414aeff08876b34ab56;' in text, text[:300])
        results.add('tokens: a password hash is salted, says its rounds, and matches its password only',
                    'shape=true;salted=true;right=true;wrong=false;empty=false;junk=falsefalsefalse;' in text, text[-200:])

        # the audit file: a line for each request, the call only when it was one
        send(port, path='/tok.lc', call='noSuchThing<script>', params=[1])
        lines = open(audit, encoding='utf-8').read().splitlines() if os.path.isfile(audit) else []
        fields = [line.split('\t') for line in lines]
        results.add('tokens: the audit file has a line for each request',
                    len(lines) >= 12 and all(len(f) == 6 for f in fields), '%d lines: %s' % (len(lines), lines[:2]))
        results.add('tokens: with the call, the user and the status',
                    any(f[2] == 'loyaltyQuote' and f[3] == 'ada' and f[4] == '200' for f in fields if len(f) == 6)
                    and any(f[2] == 'loyaltyQuote' and f[3] == '-' and f[4] == '401' for f in fields if len(f) == 6),
                    str(lines[:6]))
        results.add('tokens: and nothing a stranger typed as a call',
                    fields[-1][2:5] == ['-', '-', '404'] and 'noSuchThing' not in '\n'.join(lines), str(lines[-1:]))
        results.add('tokens: no token or password in it',
                    token not in '\n'.join(lines) and 'lovelace' not in '\n'.join(lines), '')

        # signed out everywhere: every session and token of the user ends,
        # wherever it was made, and a new sign-in is whole
        with open(os.path.join(t.kit, 'private', 'quote-app.livecodescript'), 'a', encoding='utf-8') as f:
            f.write('\ncommand everywhereOut\n   remoteSignOutEverywhere remoteUser()\n   return true\nend everywhereOut\n'
                    '\ncommand everywhereOutAndIn\n   remoteSignOutEverywhere remoteUser()\n   remoteSignIn "ada"\n'
                    '   return true\nend everywhereOutAndIn\n')
        page_with(t.kit, 'every.lc', 'remoteSetOption "rateLimit", "0"\n'
                                      'remoteExpose "everywhereOut,everywhereOutAndIn", "signedIn"',
                  replace=(('remoteLimit "signIn", 5, 300\n', ''),))

        def session():
            a = send(port, path='/every.lc', call='signIn', params=['ada', 'lovelace-1843'])
            return session_cookie(a)[0], (a.json or {}).get('csrf')

        def loyal(cookie=None, csrf=None, token=None):
            headers = {'X-Beyond-Token': token} if token else None
            return send(port, path='/every.lc', call='loyaltyQuote', params=[10, 'plain'], cookie=cookie, token=csrf,
                        headers=headers)

        one, two = session(), session()
        held = (call('signIn', ['ada', 'lovelace-1843'], page='/every.lc').json or {}).get('token', '')
        codes = [loyal(*one).status, loyal(*two).status, loyal(token=held).status]
        results.add('everywhere: two sessions and a token, all signed in', codes == [200, 200, 200] and bool(held), str(codes))
        a = send(port, path='/every.lc', call='everywhereOut', cookie=one[0], token=one[1])
        results.add('everywhere: a signed-in user signs out everywhere', a.status == 200, str(a))
        answers = [loyal(*one), loyal(*two), loyal(token=held)]
        results.add('everywhere: that session, the other one and the token are all signed out',
                    [x.status for x in answers] == [401, 401, 401] and all(x.code == 'sign_in' for x in answers),
                    ' / '.join(str(x) for x in answers))
        a = send(port, path='/every.lc', call='remote.hello', cookie=two[0])
        results.add('everywhere: hello says nobody is signed in there',
                    a.status == 200 and not a.json['result'].get('user'), str(a))
        three = session()
        results.add('everywhere: a sign-in after it is whole', loyal(*three).status == 200, str(three))
        # the one who asks can stay signed in: out everywhere, then in
        four = session()
        a = send(port, path='/every.lc', call='everywhereOutAndIn', cookie=three[0], token=three[1])
        kept = session_cookie(a)[0] or three[0], (a.json or {}).get('csrf') or three[1]
        codes = [a.status, loyal(*kept).status, loyal(*four).status]
        results.add('everywhere: out everywhere and in again keeps the one who asked, and no other',
                    codes == [200, 200, 401], str(codes))
        state = os.path.join(t.kit, 'private', 'state', 'signedout')
        names = os.listdir(state) if os.path.isdir(state) else []
        results.add('everywhere: what is kept names no user',
                    len(names) == 1 and re.match(r'^[0-9a-f]{64}$', names[0]) is not None, str(names))
    finally:
        t.close()


def check_together(port, results):
    """Eight calls of one session at the same moment."""
    a = send(port, call='signIn', params=['ada', 'lovelace-1843'])
    cookie, _ = session_cookie(a)
    token = (a.json or {}).get('csrf')
    if a.status != 200 or not cookie:
        results.add('together: signed in', False, str(a))
        return
    answers, errors = [], []

    def one():
        try:
            answers.append(send(port, call='loyaltyQuote', params=[10, 'plain'], cookie=cookie, token=token))
        except Exception as e:     # a timeout is the failure this looks for
            errors.append(repr(e))

    threads = [threading.Thread(target=one) for _ in range(8)]
    start = time.time()
    for th in threads:
        th.start()
    for th in threads:
        th.join(TIMEOUT + 10)
    took = time.time() - start
    good = [x for x in answers if x.status == 200 and x.json and x.json['result'].get('customer') == 'ada']
    results.add('together: eight calls of one session at once are all answered',
                len(good) == 8 and not errors, '%d answered, statuses %s, errors %s'
                % (len(good), [x.status for x in answers], errors))
    results.add('together: and none waits for another to be given up', took < 30, '%.1f s' % took)
    a = send(port, call='loyaltyQuote', params=[10, 'plain'], cookie=cookie, token=token)
    results.add('together: the session is whole afterwards', a.status == 200, str(a))


FUZZ_NAMES = ('quoteFor', 'signIn', 'brokenCall', 'loyaltyQuote', 'signOut', 'remote.hello', 'qaSecretFormula',
              'qaPrice', 'remoteServe', 'remoteSignIn', 'do', 'quit', 'put', 'shell', '', 'x' * 70, 'quoteFor ',
              'quote\x00For', 'quoteFor\nquit', '../quoteFor', 'remote.', 'remote.hello.x', '‮quoteFor', '%s%n')
FUZZ_PUBLIC = ('quotefor', 'signin', 'brokencall', 'remote.hello')
FUZZ_VALUES = (None, True, False, 0, -1, 1, 250, 2 ** 31, 2 ** 63, 2 ** 70, 1e308, -1e308, 0.1, 1e-320, '', 'gold',
               'plain', ' ', '\x00', '\r\n', '"', '\\', '</script>', '\ud83d', '\U0001f600', 'x' * 5000, '9' * 400,
               '1e999', 'NaN', 'Infinity', '-0', '0x10', 'true', 'the long id of me', '$_SERVER', 'put 1', [], {},
               [[]], [None], {'': ''}, {'1': 'a', '2': 'b'}, {'a': {'b': {'c': [1, 2, {'d': None}]}}})
FUZZ_RAW = (b'', b'{', b'}', b'[', b'null', b'true', b'7', b'"quoteFor"', b'{"call"}', b'{"call":}', b'{"call":"quoteFor",}',
            b'{"call":"quoteFor","call":"qaSecretFormula"}',
            b'{"call":"qaSecretFormula","call":"quoteFor","params":[1,"gold"]}',
            b'{"CALL":"quoteFor"}', b'{"call":"quoteFor","params":[1,"gold"]}garbage', b'\xef\xbb\xbf{"call":"quoteFor"}',
            b'{"call":"\\u0071uoteFor","params":[1,"gold"]}', b'{"call":"quoteFor","params":[1e400,"gold"]}',
            b'{"call":"quoteFor","params":[' + b'[' * 3000 + b']' * 3000 + b']}',
            b'{"call":"quoteFor","params":' + b'{"a":' * 3000 + b'1' + b'}' * 3000 + b'}',
            b'{"call":"quoteFor","params":["' + b'\\u0000' * 2000 + b'"]}', b'\x00' * 64, b'\xff' * 64,
            b'{"call":"quoteFor","params":[1,"gold"]' + b' ' * 70000 + b'}',
            b'{"v":2,"call":"quoteFor","params":[1,"gold"]}', b'{"call":["quoteFor"]}', b'{"call":null}')
FUZZ_HEADERS = ({}, {'X-Beyond-Remote-Auth': 'token'}, {'X-Beyond-Token': '0' * 64}, {'X-Beyond-Token': '../' * 30},
                {'X-Beyond-Remote-Auth': 'token', 'X-Beyond-Token': 'x' * 5000}, {'X-Beyond-Remote': '2'}, {'X-Beyond-Remote': '1, 1'}, {'X-Beyond-Remote': ''},
                {'Content-Type': 'application/json; charset=utf-16'}, {'Content-Type': 'APPLICATION/JSON'},
                {'Content-Type': 'application/jsonx'}, {'Content-Type': 'text/plain'},
                {'X-Beyond-CSRF': 'x' * 5000}, {'X-Beyond-CSRF': '0' * 64}, {'Cookie': 'LCSESSION=../../etc/passwd'},
                {'Cookie': 'LCSESSION=' + 'A' * 32}, {'Cookie': 'LCSESSION=' + 'A' * 5000}, {'Cookie': 'LCSESSION='},
                {'Origin': 'null'}, {'Origin': 'https://evil.example'}, {'X-Beyond-Remote-Errors': 'body'},
                {'X-Forwarded-For': '1.2.3.4'}, {'X-Forwarded-Proto': 'https'})


def fuzz_request(rng):
    """(body, headers, the call it names when it is well-formed, else None)."""
    kind = rng.random()
    headers = dict(rng.choice(FUZZ_HEADERS)) if rng.random() < 0.3 else {}
    if kind < 0.3:
        return rng.choice(FUZZ_RAW), headers, None
    name = rng.choice(FUZZ_NAMES)
    count = rng.choice((0, 1, 2, 2, 3, 8, 9, 40))
    params = [rng.choice(FUZZ_VALUES) for _ in range(count)]
    if rng.random() < 0.15:
        params = rng.choice(FUZZ_VALUES)
    request = {'v': 1, 'call': name, 'params': params}
    if rng.random() < 0.1:
        del request['params']
    body = json.dumps(request).encode('utf-8', 'surrogatepass')
    if kind > 0.9 and len(body) > 2:
        # a well-formed call with a piece cut out, doubled or flipped
        at = rng.randrange(len(body))
        body = rng.choice((body[:at], body[:at] + body[at + 1:], body[:at] + body[at:at + 9] + body[at:],
                           body[:at] + bytes([body[at] ^ (1 << rng.randrange(8))]) + body[at + 1:]))
        return body, headers, None
    return body, headers, name


def names_exposed(body):
    """Whether a body, read as a JSON parser reads it, is a call of one of
    the sample's public handlers. (A request made by cutting or flipping a
    well-formed one can still be one.)"""
    try:
        request = json.loads(body.decode('utf-8-sig'))
    except ValueError:
        return False
    return isinstance(request, dict) and isinstance(request.get('call'), str) \
        and request['call'].lower() in FUZZ_PUBLIC


def check_fuzz(engine, work, results, repo, count, seed):
    t = TryOut(engine, work, 'kit-fuzz', repo)
    try:
        # no limit on calls here: the fuzz is about what a request holds
        page_with(t.kit, 'fuzz.lc', 'remoteSetOption "rateLimit", "0"',
                  replace=(('remoteLimit "signIn", 5, 300\n', ''),))
        rng = random.Random(seed)
        bad = collections.Counter()
        first = {}
        for n in range(count):
            body, headers, name = fuzz_request(rng)
            try:
                a = send(t.port, path='/fuzz.lc', body=body, headers=headers)
            except Exception as e:
                problem, a = 'no answer (%r)' % e, None
            else:
                text = a.body.decode('utf-8', 'replace')
                held = [w for w in SECRETS + ('quote-app', 'livecodescript', 'brHandle') if w in text]
                if a.json is None or a.json.get('v') != 1 or 'ok' not in a.json:
                    problem = 'an answer that is not the library\'s'
                elif held:
                    problem = 'an answer that holds %s' % held
                elif a.json['ok'] is True and not names_exposed(body):
                    problem = 'ok for a request that names no exposed handler'
                elif a.json['ok'] is not True and a.status == 200 and headers.get('X-Beyond-Remote-Errors') != 'body':
                    problem = 'status 200 for a refusal'
                else:
                    problem = None
            if problem:
                bad[problem] += 1
                first.setdefault(problem, 'request %d: %r %r -> %s' % (n, body[:200], headers, a))
        crashed = [line for line in t.lines if 'engine exit status' in line or 'engine: ' in line]
        results.add('fuzz: %d requests (seed %d), every answer the library\'s and none saying too much' % (count, seed),
                    not bad, '; '.join('%d x %s, first %s' % (bad[k], k, first[k]) for k in bad))
        results.add('fuzz: the engine ended every request normally', not crashed, '%d: %s' % (len(crashed), crashed[:3]))
        a = send(t.port, path='/fuzz.lc', call='quoteFor', params=[250, 'gold'])
        results.add('fuzz: the server answers as before afterwards',
                    a.status == 200 and a.json['result'].get('total') == 2374.24, str(a))
    finally:
        t.close()


def cgi_under(wrapper, engine, kit, page, body, headers, cookie=None, timeout=600):
    """One request given to the engine itself, as a web server gives it,
    with wrapper before the engine's name. (status line or None, body,
    headers, standard error)."""
    site = os.path.join(kit, 'site')
    full = os.path.join(site, page)
    keep = ('PATH', 'SYSTEMROOT', 'SystemRoot', 'TEMP', 'TMP', 'TMPDIR', 'WINDIR', 'COMSPEC', 'LANG')
    env = {k: os.environ[k] for k in keep if k in os.environ}
    env.update({'GATEWAY_INTERFACE': 'CGI/1.1', 'SERVER_PROTOCOL': 'HTTP/1.1', 'SERVER_SOFTWARE': 'remote_check.py',
                'SERVER_NAME': '127.0.0.1', 'SERVER_PORT': '80', 'REMOTE_ADDR': '127.0.0.1', 'HTTP_HOST': '127.0.0.1',
                'REQUEST_METHOD': 'POST', 'QUERY_STRING': '', 'REQUEST_URI': '/' + page,
                'SCRIPT_NAME': '/cgi/' + os.path.basename(engine), 'PATH_INFO': '/' + page, 'PATH_TRANSLATED': full,
                'SCRIPT_FILENAME': full, 'DOCUMENT_ROOT': site, 'REDIRECT_STATUS': '200',
                'CONTENT_LENGTH': str(len(body)), 'CONTENT_TYPE': 'application/json', 'HTTP_X_BEYOND_REMOTE': '1'})
    for key, value in (headers or {}).items():
        if key.lower() == 'content-type':
            env['CONTENT_TYPE'] = value
        else:
            env['HTTP_' + key.upper().replace('-', '_')] = value
    if cookie:
        env['HTTP_COOKIE'] = cookie
    p = subprocess.run(list(wrapper) + [engine], input=body, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                       env=env, cwd=site, timeout=timeout)
    head, _, rest = p.stdout.partition(b'\r\n\r\n')
    if not _:
        head, _, rest = p.stdout.partition(b'\n\n')
    lines = head.decode('latin-1').splitlines()
    pairs = [tuple(x.strip() for x in line.split(':', 1)) for line in lines if ':' in line]
    status = next((v for k, v in pairs if k.lower() == 'status'), None)
    return status, rest, pairs, p.stderr


def check_cost(engine, kit, results, log):
    """What a call costs as a process of its own (PLAN.md, phase 5): the
    engine started, the page and the three scripts loaded, one call
    answered. The middle of eleven, with a bound that only something
    badly wrong passes."""
    body = json.dumps({'v': 1, 'call': 'quoteFor', 'params': [250, 'gold']}).encode('utf-8')
    took = []
    ok = True
    for _ in range(11):
        started = time.time()
        try:
            status, rest, pairs, stderr = cgi_under([], engine, kit, 'remote.lc', body, None, timeout=TIMEOUT)
        except (OSError, subprocess.SubprocessError) as e:
            results.add('cost: a call as a process of its own', False, str(e))
            return
        took.append((time.time() - started) * 1000)
        ok = ok and b'2374.24' in rest
    middle = sorted(took)[len(took) // 2]
    log('cost: a call as a process of its own takes %.0f ms here (the middle of %d; from %.0f to %.0f)'
        % (middle, len(took), min(took), max(took)))
    results.add('cost: a call as a process of its own is answered in under two seconds', ok and middle < 2000,
                '%.0f ms, answered: %s' % (middle, ok))


def check_memcheck(engine, work, results, repo, valgrind, count, seed):
    """Fuzzed requests, then a session through a sign-in, a signed-in
    call and a sign-out (each of which ends one session and starts
    another inside one request), given to the engine under Valgrind's
    memcheck: it may report nothing. Each request is a whole engine start
    under Valgrind, some seconds."""
    kit = remote_kit.make(os.path.join(work, 'kit-memcheck'), repo)
    page_with(kit, 'fuzz.lc', 'remoteSetOption "rateLimit", "0"', replace=(('remoteLimit "signIn", 5, 300\n', ''),))
    shutil.copyfile(USERS_APP, os.path.join(kit, 'private', 'users-app.livecodescript'))
    with open(os.path.join(kit, 'site', 'users.lc'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(USERS_PAGE % 'remoteLimit "report", 2, 600, "user"\nremoteSetOption "userRateLimit", "50/600"')
    wrapper = [valgrind, '-q']
    rng = random.Random(seed + 1)
    errors, unanswered = [], []

    def one(what, page, body, headers=None, cookie=None):
        try:
            status, rest, pairs, stderr = cgi_under(wrapper, engine, kit, page, body, headers, cookie)
        except (OSError, subprocess.SubprocessError) as e:
            unanswered.append('%s: %s' % (what, e))
            return None, []
        for line in server_check.memcheck_errors(stderr):
            errors.append('%s: %s' % (what, line))
        try:
            answer = json.loads(rest.decode('utf-8'))
        except ValueError:
            answer = None
        if not isinstance(answer, dict) or 'ok' not in answer:
            unanswered.append('%s: %r %r' % (what, status, rest[:120]))
        return answer, pairs

    for n in range(count):
        body, headers, _ = fuzz_request(rng)
        # (not the sample's sign-in: its 600000 rounds of a digest are
        # minutes under Valgrind, and the same code each time)
        while b'signin' in body.lower():
            body, headers, _ = fuzz_request(rng)
        one('request %d %r' % (n, body[:80]), 'fuzz.lc', body, headers)

    def call(name, params, cookie=None, token=None):
        body = json.dumps({'v': 1, 'call': name, 'params': params}).encode('utf-8')
        answer, pairs = one(name, 'users.lc', body, {'X-Beyond-CSRF': token} if token else None, cookie)
        cookies = [v.split(';')[0] for k, v in pairs if k.lower() == 'set-cookie' and not v.startswith('LCSESSION=EXPIRE')]
        return answer or {}, (cookies[-1] if cookies else cookie)

    a, cookie = call('remote.hello', [])
    a, cookie = call('keep', ['x' * 2000], cookie)
    a, signed = call('signInAs', ['ada'], cookie)
    token = a.get('csrf')
    b, _ = call('report', [], signed, token)
    c, after = call('leave', [], signed, token)
    results.add('memcheck: a session through a sign-in, a signed-in call and a sign-out under Valgrind',
                a.get('result') == 'ada' and signed not in (None, cookie) and b.get('result') == 'ada'
                and c.get('result') is True and after not in (None, signed), '%s / %s / %s' % (a, b, c))
    results.add('memcheck: %d fuzzed requests (seed %d) and the session, each answered by the library'
                % (count, seed + 1), not unanswered, '%d: %s' % (len(unanswered), unanswered[:3]))
    results.add('memcheck: no report of a memory error', not errors, '%d: %s' % (len(errors), errors[:3]))


APACHE_CONF = '''
ServerRoot "{root}"
ServerName localhost
Listen 127.0.0.1:{port}
PidFile "{root}/httpd.pid"
ErrorLog "{root}/error.log"
TypesConfig /dev/null
<Directory />
    AllowOverride None
    Require all denied
</Directory>
Define BEYOND_SITE "{site}"
Define BEYOND_ENGINE "{engine}"
Include "{include}"
'''


def open_to_others(path, top):
    """Lets other users read and enter path and the folders above it up
    to top: Apache started by root serves as the user nobody."""
    while path.startswith(top) and path != os.path.dirname(path):
        os.chmod(path, os.stat(path).st_mode | 0o055)
        if path == top:
            break
        path = os.path.dirname(path)


class Apache(object):
    """A throw-away Apache httpd for a kit, set up with the kit's own
    webserver/apache-site.conf."""

    def __init__(self, httpd, modules, engine, kit, work):
        self.root = os.path.join(work, 'apache')
        os.makedirs(self.root, exist_ok=True)
        self.port = server_check.free_port()
        loads = []
        # (mod_setenvif when there is one: the kit's settings use it to
        # let the length of a linked file through, and do without it)
        self.setenvif = os.path.isfile(os.path.join(modules, 'mod_setenvif.so'))
        for m in server_check.APACHE_MODULES + ('dir', 'setenvif'):
            path = os.path.join(modules, 'mod_%s.so' % m)
            if os.path.isfile(path):
                loads.append('LoadModule %s_module "%s"' % (m, path))
            elif m not in ('unixd', 'log_config', 'setenvif'):
                raise remote_kit.KitError('Apache has no mod_%s in %s' % (m, modules))
        user = ''
        if hasattr(os, 'geteuid') and os.geteuid() == 0:
            group = 'nogroup' if server_check._group_exists('nogroup') else 'nobody'
            user = 'User nobody\nGroup %s\n' % group
            for folder, _, files in os.walk(kit):
                open_to_others(folder, work)
                for name in files:
                    os.chmod(os.path.join(folder, name), 0o644)
            open_to_others(os.path.dirname(engine), work)
            # private/state is the server's user's own
            state = os.path.join(kit, 'private', 'state')
            shutil.chown(state, 'nobody', group)
            os.chmod(state, 0o700)
        # The kit's settings name the engine oxt-beyond-server in its
        # folder; a zip from before that name has livecode-community-server
        # alone (find_engine takes either), and a copy of the settings
        # names that one, as the kit's words say to do for one of those
        include = os.path.join(kit, 'webserver', 'apache-site.conf')
        name = os.path.basename(engine)
        if name != 'oxt-beyond-server':
            with open(include, encoding='utf-8') as f:
                site = f.read()
            action = 'Action livecode-script /oxt-server-cgi/oxt-beyond-server\n'
            if site.count(action) != 1:
                raise remote_kit.KitError('apache-site.conf has no one "%s"' % action.strip())
            include = os.path.join(self.root, 'apache-site.conf')
            with open(include, 'w', encoding='utf-8', newline='\n') as f:
                f.write(site.replace(action, 'Action livecode-script /oxt-server-cgi/%s\n' % name))
        conf = os.path.join(self.root, 'httpd.conf')
        with open(conf, 'w') as f:
            f.write('\n'.join(loads) + '\n' + user + APACHE_CONF.format(
                root=self.root, port=self.port, site=os.path.join(kit, 'site'), engine=os.path.dirname(engine),
                include=include))
        self.start(httpd, conf)

    def start(self, httpd, conf):
        self.out = open(os.path.join(self.root, 'output.log'), 'wb')
        self.proc = subprocess.Popen([httpd, '-f', conf, '-DFOREGROUND'], stdout=self.out,
                                     stderr=subprocess.STDOUT, start_new_session=True)
        deadline = time.time() + 20
        while time.time() < deadline:
            if self.proc.poll() is not None:
                raise remote_kit.KitError('Apache stopped at once: %s' % self.log_text())
            try:
                socket.create_connection(('127.0.0.1', self.port), timeout=1).close()
                return
            except OSError:
                time.sleep(0.2)
        self.close()
        raise remote_kit.KitError('Apache did not start listening on port %d' % self.port)

    def log_text(self):
        text = ''
        for name in ('output.log', 'error.log'):
            try:
                with open(os.path.join(self.root, name), encoding='latin-1') as f:
                    text += f.read()
            except OSError:
                pass
        return text

    def close(self):
        if self.proc.poll() is None:
            self.proc.terminate()
            try:
                self.proc.wait(10)
            except subprocess.TimeoutExpired:
                self.proc.kill()
                self.proc.wait(10)
        self.out.close()


SHARED_APACHE_CONF = '''
ServerRoot "{root}"
ServerName localhost
Listen 127.0.0.1:{port}
PidFile "{root}/httpd.pid"
ErrorLog "{root}/error.log"
TypesConfig /dev/null
DocumentRoot "{web}"
<Directory />
    AllowOverride None
    Require all denied
</Directory>
<Directory "{web}">
    AllowOverride All
    Options +FollowSymLinks
    Require all granted
</Directory>
<FilesMatch "^\.ht">
    Require all denied
</FilesMatch>
'''


class SharedApache(Apache):
    """A throw-away Apache as a shared host has it: one web folder where
    .htaccess is read, and no word of .lc pages or of the engine."""

    def __init__(self, httpd, modules, web, work):
        self.root = os.path.join(work, 'apache-shared')
        os.makedirs(self.root, exist_ok=True)
        self.port = server_check.free_port()
        loads = []
        for m in server_check.APACHE_MODULES + ('dir', 'rewrite'):
            path = os.path.join(modules, 'mod_%s.so' % m)
            if os.path.isfile(path):
                loads.append('LoadModule %s_module "%s"' % (m, path))
            elif m not in ('unixd', 'log_config'):
                raise remote_kit.KitError('Apache has no mod_%s in %s' % (m, modules))
        user = ''
        if os.geteuid() == 0:
            user = 'User nobody\nGroup %s\n' % ('nogroup' if server_check._group_exists('nogroup') else 'nobody')
        conf = os.path.join(self.root, 'httpd.conf')
        with open(conf, 'w') as f:
            f.write('\n'.join(loads) + '\n' + user + SHARED_APACHE_CONF.format(root=self.root, port=self.port, web=web))
        self.start(httpd, conf)


def check_shared_apache(engine, work, results, repo, found):
    """What "remote_kit.py shared" writes, under a real Apache that reads
    its .htaccess: the check of lc.cgi alone (check_shared) cannot see an
    address the .htaccess refuses. Two applications on one site, each in
    a web folder and a private folder of its own, with one engine."""
    under = Prefixed(results, 'shared under Apache: ')
    host = os.path.join(work, 'shared-apache')
    web = os.path.join(host, 'web')
    os.makedirs(web)
    root = os.geteuid() == 0
    for app in ('one', 'two'):
        kit = remote_kit.make(os.path.join(work, 'shared-apache-kit-' + app), repo)
        out = os.path.join(work, 'shared-apache-out-' + app)
        home = os.path.join(host, 'home', app)
        engines = os.path.join(host, 'engine')
        try:
            errors, warnings = remote_kit.shared(kit, out, '/' + app, home, engines)
        except remote_kit.KitError as e:
            errors = [str(e)]
        if errors:
            under.add('the layout is written', False, '; '.join(errors))
            return
        shutil.copytree(os.path.join(out, 'web'), os.path.join(web, app))
        shutil.copytree(os.path.join(out, 'outside-web'), home)
        os.makedirs(os.path.join(home, 'private', 'state'), mode=0o700)
    os.makedirs(engines)
    start = os.path.join(engines, 'oxt-beyond-server')
    with open(start, 'w') as f:
        f.write('#!/bin/sh\nexec "%s" "$@"\n' % engine)
    os.chmod(start, 0o755)
    for name in ('left.lc', 'LEFT2.LC', 'left.livecodescript'):
        with open(os.path.join(web, 'one', name), 'w') as f:
            f.write('left-behind')
    if root:
        for folder, _, files in os.walk(host):
            open_to_others(folder, work)
            for name in files:
                path = os.path.join(folder, name)
                os.chmod(path, os.stat(path).st_mode | 0o044)
        open_to_others(os.path.dirname(engine), work)
        for app in ('one', 'two'):
            state = os.path.join(host, 'home', app, 'private', 'state')
            shutil.chown(state, 'nobody')
            os.chmod(state, 0o700)
    apache = SharedApache(found[0], found[1], web, work)
    try:
        for app in ('one', 'two'):
            a = send(apache.port, path='/%s/remote.lc' % app, call='quoteFor', params=[250, 'gold'])
            under.add('a call of /%s/ is answered' % app,
                      a.status == 200 and (a.json or {}).get('ok') is True and a.json['result']['total'] == 2374.24,
                      '%s; %s' % (a, apache.log_text()[-300:]))
            under.add('/%s/ keeps its state in its own private folder' % app,
                      bool(os.listdir(os.path.join(host, 'home', app, 'private', 'state'))), '')
        a = send(apache.port, method='GET', path='/one/')
        under.add('the page people open is served', a.status == 200 and b'beyond-remote.js' in a.body, str(a.status))
        for path in ('/one/left.lc', '/one/LEFT2.LC', '/one/left.livecodescript', '/one/.htaccess'):
            a = send(apache.port, method='GET', path=path)
            under.add('%s is not handed out' % path, a.status == 403 and b'left-behind' not in a.body, str(a))
        a = send(apache.port, method='GET', path='/one/lc.cgi')
        under.add('lc.cgi by its own address runs no page', a.status == 404 and b'Not found.' in a.body, str(a))
        url = 'http://127.0.0.1:%d/one/remote.lc' % apache.port
        errors, warnings, notes = remote_kit.probe(url)
        under.add('probe finds nothing wrong', not errors, '; '.join(errors))
        # the .htaccess of a kit from before, which refused every page
        rules = os.path.join(web, 'one', '.htaccess')
        with open(rules, encoding='utf-8') as f:
            text = f.read()
        with open(rules, 'w', encoding='utf-8', newline='\n') as f:
            f.write(text.replace('|irev)$">', '|irev|lc)$">'))
        errors, warnings, notes = remote_kit.probe(url)
        under.add('probe says so of the .htaccess kits wrote before', any('upload the new .htaccess' in e for e in errors),
                  '; '.join(errors))
    finally:
        apache.close()


class Prefixed(object):
    """Results under a prefix, for the same checks run a second way."""

    def __init__(self, results, prefix):
        self.results, self.prefix = results, prefix

    def add(self, name, ok, detail=''):
        self.results.add(self.prefix + name, ok, detail)


def check_apache(engine, work, results, repo, found):
    kit = remote_kit.make(os.path.join(work, 'kit-apache'), repo)
    hook_extras(kit)
    link_extras(kit)
    upload_extras(kit)
    apache = Apache(found[0], found[1], engine, kit, work)
    under = Prefixed(results, 'apache: ')
    try:
        check_protocol(apache.port, under, own_limit=True)
        check_privacy(apache.port, under, kit, apache.log_text)
        check_probe(apache.port, under, kit)
        check_sessions(apache.port, under)
        check_origins(apache.port, under)
        check_together(apache.port, under)
        check_hook_served(apache.port, under)
        check_link_served(apache.port, under, length=apache.setenvif)
        check_upload_served(apache.port, under)
        check_header_bytes(apache.port, under)
        # a second back end in a folder of the same site, as the guide's "A
        # site you have already" lays it out: its own private folder, and one
        # more ../ in its page
        second = os.path.join(kit, 'private', 'second')
        os.makedirs(os.path.join(second, 'state'))
        for name in ('jsoncodec', 'beyond-remote-server', 'quote-app'):
            shutil.copyfile(os.path.join(kit, 'private', name + '.livecodescript'), os.path.join(second, name + '.livecodescript'))
        os.makedirs(os.path.join(kit, 'site', 'second'))
        with open(os.path.join(kit, 'site', 'remote.lc'), encoding='utf-8') as f:
            page = f.read()
        with open(os.path.join(kit, 'site', 'second', 'remote.lc'), 'w', encoding='utf-8', newline='\n') as f:
            f.write(page.replace('"../private/', '"../../private/second/'))
        if os.geteuid() == 0:
            for folder in (second, os.path.join(kit, 'site', 'second')):
                open_to_others(folder, work)
                for name in os.listdir(folder):
                    if name != 'state':
                        os.chmod(os.path.join(folder, name), 0o644)
            shutil.chown(os.path.join(second, 'state'), 'nobody')
        a = send(apache.port, path='/second/remote.lc', call='quoteFor', params=[250, 'gold'])
        under.add('a second back end in a folder of the site answers, and keeps its own state',
                  a.status == 200 and (a.json or {}).get('ok') is True and bool(os.listdir(os.path.join(second, 'state'))),
                  '%s; %s' % (a, os.listdir(os.path.join(second, 'state'))))
        shutil.copyfile(os.path.join(kit, 'private', 'quote-app.livecodescript'),
                        os.path.join(kit, 'site', 'left.livecodescript'))
        os.chmod(os.path.join(kit, 'site', 'left.livecodescript'), 0o644)
        a = send(apache.port, method='GET', path='/left.livecodescript')
        under.add('privacy: a script left in site/ is not handed out', a.status == 403 and b'kMargin' not in a.body, str(a))
        # The engine named by its own address runs whatever file of the
        # site the rest of the address names, and prints one that is no
        # page as it is; the kit's settings let it be reached through a
        # .lc page only
        cgi = '/oxt-server-cgi/' + os.path.basename(engine)
        for path in ('', '/left.livecodescript', '/.htaccess', '/index.html', '/remote.lc',
                     '/../private/quote-app.livecodescript'):
            a = send(apache.port, method='GET', path=cgi + path)
            under.add('privacy: the engine asked for by its own address serves nothing (%s)' % (path or 'alone'),
                      a.status in (403, 404) and b'kMargin' not in a.body and b'FilesMatch' not in a.body,
                      '%s %r' % (a.status, a.body[:80]))
        a = send(apache.port, path=cgi + '/remote.lc', call='quoteFor', params=[1, 'gold'])
        under.add('privacy: nor is a call taken that way', a.status == 403, str(a))
        a = send(apache.port, method='GET', path='/')
        under.add('the sample page is served', a.status == 200 and b'beyond-remote.js' in a.body, str(a.status))
    finally:
        apache.close()


def find_docker():
    """The docker program when its daemon answers, else None."""
    docker = shutil.which('docker')
    if not docker:
        return None
    try:
        r = subprocess.run([docker, 'info', '--format', '{{.ServerVersion}}'], stdout=subprocess.PIPE,
                           stderr=subprocess.PIPE, timeout=60)
    except (OSError, subprocess.SubprocessError):
        return None
    return docker if r.returncode == 0 and r.stdout.strip() else None


def check_docker(engine, work, results, repo, docker, log):
    """The kit's Dockerfile built as its header says, from a deployment
    with the server engine's folder inside it as "server", and the
    checks run against the container: Debian's Apache with its mod_cgid,
    which the Apache leg's mod_cgi is not. OXT_REMOTE_DOCKER_BUILD_ARGS
    adds arguments to the build (a machine behind a proxy)."""
    kit = remote_kit.make(os.path.join(work, 'kit-docker'), repo)
    shutil.copytree(os.path.dirname(os.path.abspath(engine)), os.path.join(kit, 'server'))
    under = Prefixed(results, 'docker: ')
    tag = 'beyond-remote-check-%d' % os.getpid()
    name = tag + '-run'
    build = [docker, 'build', '-q'] + os.environ.get('OXT_REMOTE_DOCKER_BUILD_ARGS', '').split() \
        + ['-f', os.path.join(kit, 'webserver', 'Dockerfile'), '-t', tag, kit]
    try:
        r = subprocess.run(build, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=900)
    except (OSError, subprocess.SubprocessError) as e:
        under.add('the image builds from the kit\'s Dockerfile', False, str(e))
        return
    under.add('the image builds from the kit\'s Dockerfile', r.returncode == 0, r.stdout.decode('utf-8', 'replace')[-1500:])
    if r.returncode != 0:
        return
    with socket.socket() as s:
        s.bind(('127.0.0.1', 0))
        port = s.getsockname()[1]

    def run(*argv, **kw):
        return subprocess.run([docker] + list(argv), stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=120, **kw)

    def logs():
        return run('logs', name).stdout.decode('utf-8', 'replace')

    try:
        r = run('run', '-d', '--name', name, '-p', '127.0.0.1:%d:80' % port, tag)
        started = r.returncode == 0
        deadline = time.time() + 60
        answered = False
        while started and not answered and time.time() < deadline:
            try:
                answered = send(port, method='GET', path='/').status == 200
            except (OSError, http.client.HTTPException):
                time.sleep(0.5)
        under.add('the container starts and serves the sample page', answered, r.stdout.decode('utf-8', 'replace')[-600:] + logs()[-600:])
        if not answered:
            return
        # refusals made before the request's body is read: mod_cgid cut
        # them short while the library left the body unread
        a = send(port, body=b'{"v":1,"call":"remote.hello"}', headers={'Content-Type': 'application/json'}, plain=True)
        under.add('a request refused before its body is read is answered whole', a.status == 400 and a.code == 'not_a_call', str(a))
        check_protocol(port, under, own_limit=True)
        check_privacy(port, under, kit, logs)
        check_probe(port, under, kit)
        check_sessions(port, under)
        check_origins(port, under)
        r = run('exec', name, 'sh', '-c',
                'stat -c "%U %a %n" /srv/app/private /srv/app/private/*.livecodescript /srv/app/private/state; '
                'su -s /bin/sh www-data -c "touch /srv/app/private/x /srv/app/site/x /srv/app/private/quote-app.livecodescript" '
                '2>&1; ls /srv/app/private/x /srv/app/site/x 2>/dev/null; ps -o user= -C apache2 | sort -u | tr "\\n" " "')
        said = r.stdout.decode('utf-8', 'replace')
        lines = said.splitlines()
        under.add('the private scripts are root\'s and the state folder the web server\'s user\'s alone',
                  'www-data 700 /srv/app/private/state' in lines and 'root 644 /srv/app/private/quote-app.livecodescript' in lines
                  and 'root 755 /srv/app/private' in lines, said[:600])
        under.add('the web server\'s user can change neither the scripts nor the site',
                  said.count('Permission denied') >= 3 and '/srv/app/private/x' not in lines and '/srv/app/site/x' not in lines,
                  said[:800])
    finally:
        run('rm', '-f', name)
        run('rmi', '-f', tag)


NGINX_CONF = '''
daemon off;
pid "{root}/nginx.pid";
error_log "{root}/error.log" info;
{user}
events {{ worker_connections 64; }}
http {{
    access_log "{root}/access.log";
    client_body_temp_path "{root}/body";
    proxy_temp_path "{root}/proxy";
    fastcgi_temp_path "{root}/fastcgi";
    uwsgi_temp_path "{root}/uwsgi";
    scgi_temp_path "{root}/scgi";
    types {{ text/html html; text/javascript js; text/plain txt; }}
    default_type application/octet-stream;
    server {{
        listen 127.0.0.1:{port};
        include "{include}";
    }}
}}
'''


def find_nginx():
    """(nginx, fcgiwrap, fastcgi_params) or None."""
    nginx = shutil.which('nginx') or next((p for p in ('/usr/sbin/nginx', '/usr/local/sbin/nginx') if os.path.isfile(p)), None)
    wrap = shutil.which('fcgiwrap') or next((p for p in ('/usr/sbin/fcgiwrap', '/usr/local/sbin/fcgiwrap')
                                             if os.path.isfile(p)), None)
    params = next((p for p in ('/etc/nginx/fastcgi_params', '/usr/local/etc/nginx/fastcgi_params',
                               '/opt/homebrew/etc/nginx/fastcgi_params') if os.path.isfile(p)), None)
    if nginx and wrap and params:
        return nginx, wrap, params
    return None


class Nginx(object):
    """A throw-away nginx with fcgiwrap for a kit, set up with the kit's
    own webserver/nginx-site.conf (its three paths set; filled, the
    site folder's is set already, as "publish" writes it)."""

    def __init__(self, found, engine, kit, work, filled=False):
        nginx, wrap, params = found
        self.root = os.path.join(work, 'nginx')
        os.makedirs(self.root, exist_ok=True)
        self.port = server_check.free_port()
        self.procs = []
        user, demote = '', None
        if hasattr(os, 'geteuid') and os.geteuid() == 0:
            import grp
            import pwd
            group = 'nogroup' if server_check._group_exists('nogroup') else 'nobody'
            user = 'user nobody %s;' % group
            uid, gid = pwd.getpwnam('nobody').pw_uid, grp.getgrnam(group).gr_gid

            def demote():
                os.setgroups([])
                os.setgid(gid)
                os.setuid(uid)
            for folder, _, files in os.walk(kit):
                open_to_others(folder, work)
                for name in files:
                    os.chmod(os.path.join(folder, name), 0o644)
            open_to_others(os.path.dirname(engine), work)
            open_to_others(self.root, work)
            state = os.path.join(kit, 'private', 'state')
            shutil.chown(state, 'nobody', group)
            os.chmod(state, 0o700)
            shutil.chown(self.root, 'nobody', group)
        sock = os.path.join(self.root, 'fcgiwrap.sock')
        with open(os.path.join(kit, 'webserver', 'nginx-site.conf'), encoding='utf-8') as f:
            site = f.read()
        paths = [('/opt/oxt-beyond-server/oxt-beyond-server', engine),
                 ('unix:/run/fcgiwrap.socket', 'unix:' + sock),
                 ('include fastcgi_params;', 'include "%s";' % params)]
        if not filled:
            paths.insert(0, ('/srv/quotes/site', os.path.join(kit, 'site')))
        elif 'root %s;' % os.path.join(os.path.abspath(kit), 'site') not in site:
            raise remote_kit.KitError('nginx-site.conf does not serve %s' % os.path.join(kit, 'site'))
        for old, new in paths:
            if old not in site:
                raise remote_kit.KitError('nginx-site.conf has no %s' % old)
            site = site.replace(old, new)
        include = os.path.join(self.root, 'site.conf')
        with open(include, 'w', encoding='utf-8', newline='\n') as f:
            f.write(site)
        conf = os.path.join(self.root, 'nginx.conf')
        with open(conf, 'w', encoding='utf-8', newline='\n') as f:
            f.write(NGINX_CONF.format(root=self.root, port=self.port, include=include, user=user))
        self.out = open(os.path.join(self.root, 'output.log'), 'wb')
        try:
            # eight at once, as the calls-at-the-same-moment check makes
            self.procs.append(subprocess.Popen([wrap, '-c', '8', '-s', 'unix:' + sock], stdout=self.out,
                                               stderr=subprocess.STDOUT, preexec_fn=demote, start_new_session=True))
            deadline = time.time() + 10
            while not os.path.exists(sock):
                if self.procs[0].poll() is not None or time.time() > deadline:
                    raise remote_kit.KitError('fcgiwrap did not start: %s' % self.log_text())
                time.sleep(0.1)
            os.chmod(sock, 0o666)
            self.procs.append(subprocess.Popen([nginx, '-c', conf, '-p', self.root], stdout=self.out,
                                               stderr=subprocess.STDOUT, start_new_session=True))
            deadline = time.time() + 20
            while True:
                if self.procs[1].poll() is not None:
                    raise remote_kit.KitError('nginx stopped at once: %s' % self.log_text())
                try:
                    socket.create_connection(('127.0.0.1', self.port), timeout=1).close()
                    return
                except OSError:
                    if time.time() > deadline:
                        raise remote_kit.KitError('nginx did not start listening on port %d' % self.port)
                    time.sleep(0.2)
        except Exception:
            self.close()
            raise

    def log_text(self):
        text = ''
        for name in ('output.log', 'error.log'):
            try:
                with open(os.path.join(self.root, name), encoding='latin-1') as f:
                    text += f.read()
            except OSError:
                pass
        return text

    def close(self):
        for proc in reversed(self.procs):
            if proc.poll() is None:
                proc.terminate()
                try:
                    proc.wait(10)
                except subprocess.TimeoutExpired:
                    proc.kill()
                    proc.wait(10)
        self.out.close()


def check_nginx(engine, work, results, repo, found):
    kit = remote_kit.make(os.path.join(work, 'kit-nginx'), repo)
    hook_extras(kit)
    link_extras(kit)
    upload_extras(kit)
    nginx = Nginx(found, engine, kit, work)
    under = Prefixed(results, 'nginx: ')
    try:
        check_protocol(nginx.port, under, own_limit=True)
        check_privacy(nginx.port, under, kit, nginx.log_text)
        check_probe(nginx.port, under, kit)
        check_sessions(nginx.port, under)
        check_origins(nginx.port, under)
        check_together(nginx.port, under)
        check_hook_served(nginx.port, under)
        check_link_served(nginx.port, under)
        check_upload_served(nginx.port, under)
        check_header_bytes(nginx.port, under)
        shutil.copyfile(os.path.join(kit, 'private', 'quote-app.livecodescript'),
                        os.path.join(kit, 'site', 'left.livecodescript'))
        os.chmod(os.path.join(kit, 'site', 'left.livecodescript'), 0o644)
        a = send(nginx.port, method='GET', path='/left.livecodescript')
        under.add('privacy: a script left in site/ is not handed out', a.status == 403 and b'kMargin' not in a.body, str(a))
        # fcgiwrap runs the engine and nothing else, and the engine runs a
        # page that is there and nothing else: no longer address that
        # ends in .lc, no file that is no page
        for path in ('/remote.lc/left.livecodescript', '/left.livecodescript/x.lc', '/index.html/x.lc',
                     '/.htaccess/x.lc', '/remote.lc/../../private/quote-app.livecodescript', '/no-such.lc',
                     '/..%2fprivate%2fquote-app.livecodescript', '/remote.lc%00.html'):
            a = send(nginx.port, method='GET', path=path)
            under.add('privacy: no address makes the engine print a file (%s)' % path,
                      a.status in (400, 403, 404) and b'kMargin' not in a.body and b'FilesMatch' not in a.body,
                      '%s %r' % (a.status, a.body[:80]))
        a = send(nginx.port, path='/remote.lc', body=b'x' * (1024 * 1024 + 1024))
        under.add('a request over the limit is refused by nginx itself', a.status == 413, str(a.status))
        a = send(nginx.port, method='GET', path='/')
        under.add('the sample page is served', a.status == 200 and b'beyond-remote.js' in a.body, str(a.status))
    finally:
        nginx.close()


CADDY_CONF = '''{
	admin off
	auto_https disable_redirects
	skip_install_trust
}
http://127.0.0.1:%(port)d {
	import "%(include)s"
}
https://127.0.0.1:%(tls_port)d {
	tls internal
	import "%(include)s"
}
'''


def find_caddy():
    """(caddy, fcgiwrap) or None."""
    caddy = shutil.which('caddy') or next((p for p in ('/usr/bin/caddy', '/usr/local/bin/caddy', '/opt/homebrew/bin/caddy')
                                           if os.path.isfile(p)), None)
    wrap = shutil.which('fcgiwrap') or next((p for p in ('/usr/sbin/fcgiwrap', '/usr/local/sbin/fcgiwrap')
                                             if os.path.isfile(p)), None)
    if caddy and wrap:
        return caddy, wrap
    return None


class Caddy(object):
    """A throw-away Caddy with fcgiwrap for a kit, set up with the kit's
    own webserver/caddy-site.conf (its three paths set; filled, the
    site folder's is set already, as "publish" writes it). Run as root,
    both run as nobody, as nginx's set-up does."""

    def __init__(self, found, engine, kit, work, filled=False):
        caddy, wrap = found
        self.root = os.path.join(work, 'caddy')
        os.makedirs(self.root, exist_ok=True)
        self.port = server_check.free_port()
        # (and over https, with a certificate of Caddy's own: Caddy tells
        # the engine so itself, and a header a client sends cannot)
        self.tls_port = server_check.free_port()
        self.procs = []
        demote = None
        if hasattr(os, 'geteuid') and os.geteuid() == 0:
            import grp
            import pwd
            group = 'nogroup' if server_check._group_exists('nogroup') else 'nobody'
            uid, gid = pwd.getpwnam('nobody').pw_uid, grp.getgrnam(group).gr_gid

            def demote():
                os.setgroups([])
                os.setgid(gid)
                os.setuid(uid)
            for folder, _, files in os.walk(kit):
                open_to_others(folder, work)
                for name in files:
                    os.chmod(os.path.join(folder, name), 0o644)
            open_to_others(os.path.dirname(engine), work)
            open_to_others(self.root, work)
            state = os.path.join(kit, 'private', 'state')
            shutil.chown(state, 'nobody', group)
            os.chmod(state, 0o700)
            shutil.chown(self.root, 'nobody', group)
        sock = os.path.join(self.root, 'fcgiwrap.sock')
        with open(os.path.join(kit, 'webserver', 'caddy-site.conf'), encoding='utf-8') as f:
            site = f.read()
        paths = [('/opt/oxt-beyond-server/oxt-beyond-server', engine),
                 ('unix//run/fcgiwrap.socket', 'unix/' + sock)]
        if not filled:
            paths.insert(0, ('/srv/quotes/site', os.path.join(kit, 'site')))
        elif 'root * %s\n' % os.path.join(os.path.abspath(kit), 'site') not in site:
            raise remote_kit.KitError('caddy-site.conf does not serve %s' % os.path.join(kit, 'site'))
        for old, new in paths:
            if old not in site:
                raise remote_kit.KitError('caddy-site.conf has no %s' % old)
            site = site.replace(old, new)
        include = os.path.join(self.root, 'site.conf')
        with open(include, 'w', encoding='utf-8', newline='\n') as f:
            f.write(site)
        conf = os.path.join(self.root, 'Caddyfile')
        with open(conf, 'w', encoding='utf-8', newline='\n') as f:
            f.write(CADDY_CONF % {'port': self.port, 'tls_port': self.tls_port, 'include': include})
        # (Caddy keeps its certificates under these)
        env = dict(os.environ, HOME=self.root, XDG_DATA_HOME=self.root, XDG_CONFIG_HOME=self.root)
        self.out = open(os.path.join(self.root, 'output.log'), 'wb')
        try:
            self.procs.append(subprocess.Popen([wrap, '-c', '8', '-s', 'unix:' + sock], stdout=self.out,
                                               stderr=subprocess.STDOUT, preexec_fn=demote, start_new_session=True))
            deadline = time.time() + 10
            while not os.path.exists(sock):
                if self.procs[0].poll() is not None or time.time() > deadline:
                    raise remote_kit.KitError('fcgiwrap did not start: %s' % self.log_text())
                time.sleep(0.1)
            os.chmod(sock, 0o666)
            self.procs.append(subprocess.Popen([caddy, 'run', '--config', conf, '--adapter', 'caddyfile'],
                                               stdout=self.out, stderr=subprocess.STDOUT, env=env,
                                               preexec_fn=demote, start_new_session=True, cwd=self.root))
            deadline = time.time() + 30
            for port in (self.port, self.tls_port):
                while True:
                    if self.procs[1].poll() is not None:
                        raise remote_kit.KitError('Caddy stopped at once: %s' % self.log_text())
                    try:
                        socket.create_connection(('127.0.0.1', port), timeout=1).close()
                        break
                    except OSError:
                        if time.time() > deadline:
                            raise remote_kit.KitError('Caddy did not start listening on port %d' % port)
                        time.sleep(0.2)
        except Exception:
            self.close()
            raise

    def log_text(self):
        try:
            with open(os.path.join(self.root, 'output.log'), encoding='latin-1') as f:
                return f.read()[-4000:]
        except OSError:
            return ''

    def close(self):
        for proc in reversed(self.procs):
            if proc.poll() is None:
                proc.terminate()
                try:
                    proc.wait(10)
                except subprocess.TimeoutExpired:
                    proc.kill()
                    proc.wait(10)
        self.out.close()


def check_header_bytes(port, results):
    """A call whose request headers hold more than ASCII: a browser may
    send a cookie another page of the site set with accented letters, an
    application a name of its own as its User-Agent. A web server hands
    them on as bytes, and the engine used to give no answer at all on
    Linux when one was not text in its locale's encoding (the C locale
    of a web server's service: Apache's, fcgiwrap's), so that every
    call failed. Through a real web server, so that its own handling of
    such headers counts too."""
    utf8 = 'caf\u00e9'.encode('utf-8')
    a = send(port, call='quoteFor', params=[250, 'gold'],
             headers={'User-Agent': b'Desk ' + utf8, 'Cookie': b'theme=' + utf8 + b'; other=1'})
    b = send(port, call='quoteFor', params=[250, 'gold'], headers={'User-Agent': b'Desk caf\xe9'})
    results.add('a call whose headers hold accented letters, in UTF-8 and in a byte that is no UTF-8, is answered',
                all(x.status == 200 and ((x.json or {}).get('result') or {}).get('total') == 2374.24 for x in (a, b)),
                '%s / %s' % (a, b))


def check_caddy_https(caddy, results):
    """Over https, Caddy tells the engine so (HTTPS=on) and the session
    cookie is Secure; over http a client's X-Forwarded-Proto is not
    passed on as it came, so a cookie it asks to be Secure is not."""
    conn = http.client.HTTPSConnection('127.0.0.1', caddy.tls_port, timeout=TIMEOUT,
                                       context=ssl._create_unverified_context())
    try:
        body = json.dumps({'v': 1, 'call': 'remote.hello'}).encode('utf-8')
        conn.request('POST', '/remote.lc', body=body, headers={'Content-Type': 'application/json',
                                                                 'X-Beyond-Remote': '1'})
        r = conn.getresponse()
        a = Answer(r.status, r.getheaders(), r.read())
    finally:
        conn.close()
    _, raw = session_cookie(a)
    results.add('sessions: the cookie is Secure when the request came over https',
                a.status == 200 and 'secure' in [p.strip().lower() for p in raw.split(';')[1:]], '%s %s' % (a, raw))
    a = send(caddy.port, call='remote.hello', headers={'X-Forwarded-Proto': 'https'})
    _, raw = session_cookie(a)
    results.add('sessions: over http, a client saying https does not make the cookie Secure',
                a.status == 200 and raw and 'secure' not in [p.strip().lower() for p in raw.split(';')[1:]], raw)


def check_caddy(engine, work, results, repo, found):
    kit = remote_kit.make(os.path.join(work, 'kit-caddy'), repo)
    hook_extras(kit)
    link_extras(kit)
    upload_extras(kit)
    caddy = Caddy(found, engine, kit, work)
    under = Prefixed(results, 'caddy: ')
    try:
        check_protocol(caddy.port, under, own_limit=True)
        check_privacy(caddy.port, under, kit, caddy.log_text)
        check_probe(caddy.port, under, kit)
        # (Caddy sets X-Forwarded-Proto itself, from how the request
        # came: over https, below)
        check_sessions(caddy.port, under, forwarded=False)
        check_caddy_https(caddy, under)
        check_origins(caddy.port, under)
        check_together(caddy.port, under)
        check_hook_served(caddy.port, under)
        check_link_served(caddy.port, under)
        check_upload_served(caddy.port, under)
        check_header_bytes(caddy.port, under)
        shutil.copyfile(os.path.join(kit, 'private', 'quote-app.livecodescript'),
                        os.path.join(kit, 'site', 'left.livecodescript'))
        os.chmod(os.path.join(kit, 'site', 'left.livecodescript'), 0o644)
        a = send(caddy.port, method='GET', path='/left.livecodescript')
        under.add('privacy: a script left in site/ is not handed out', a.status == 403 and b'kMargin' not in a.body, str(a))
        # fcgiwrap runs the engine and nothing else, and the engine runs a
        # page that is there and nothing else: no longer address that
        # ends in .lc, no file that is no page, and a page's own text is
        # never handed out under another spelling of its name
        for path in ('/remote.lc/left.livecodescript', '/left.livecodescript/x.lc', '/index.html/x.lc',
                     '/.htaccess/x.lc', '/remote.lc/../../private/quote-app.livecodescript', '/no-such.lc',
                     '/..%2fprivate%2fquote-app.livecodescript', '/remote.lc%00.html', '/REMOTE.LC', '/remote.Lc',
                     '/remote.lc.', '/remote.lc/'):
            a = send(caddy.port, method='GET', path=path)
            under.add('privacy: no address makes the engine print a file or hands out a page (%s)' % path,
                      a.status in (400, 403, 404) and b'kMargin' not in a.body and b'FilesMatch' not in a.body
                      and b'remoteServe' not in a.body, '%s %r' % (a.status, a.body[:80]))
        a = send(caddy.port, path='/remote.lc', body=b'x' * (1024 * 1024 + 1024))
        under.add('a request over the limit is refused', a.status == 413, str(a.status))
        a = send(caddy.port, method='GET', path='/')
        under.add('the sample page is served', a.status == 200 and b'beyond-remote.js' in a.body, str(a.status))
    finally:
        caddy.close()


# IIS's own tool, in every Windows that has IIS
IIS_APPCMD = os.path.join(os.environ.get('SystemRoot', 'C:\\Windows'), 'System32', 'inetsrv', 'appcmd.exe')
# the engine's path in the kit's webserver/iis-web.config, which a
# deployment sets
IIS_ENGINE = 'C:\\oxt-beyond-server\\oxt-beyond-server.exe'


def find_iis():
    """appcmd.exe of an IIS with its CGI module, or None."""
    if os.name != 'nt' or not os.path.isfile(IIS_APPCMD):
        return None
    try:
        p = subprocess.run([IIS_APPCMD, 'list', 'module', 'CgiModule'], stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT, timeout=60)
    except (OSError, subprocess.TimeoutExpired):
        return None
    return IIS_APPCMD if b'CgiModule' in p.stdout else None


class IIS(object):
    """A throw-away IIS site for a kit, on a port of its own, set up with
    the kit's own webserver/iis-web.config as site/web.config (the
    engine's path set), the engine allowed as a CGI program, and the
    kit's folders opened to IIS's anonymous user (IUSR), which runs the
    pages, as its set-up says. IIS sends what a CGI program writes to
    its standard error on to the client, so under IIS the library keeps
    its log in remote.log in the state folder (log) where no logFile is
    set, and remote.lc sets none."""

    def __init__(self, appcmd, engine, kit, work):
        self.appcmd = appcmd
        self.engine = os.path.abspath(engine)
        self.kit = os.path.abspath(kit)
        self.port = server_check.free_port()
        self.name = 'BeyondRemoteCheck%d' % self.port
        self.log = os.path.join(self.kit, 'private', 'state', 'remote.log')
        self.site_made = self.allowed = False
        with open(os.path.join(kit, 'webserver', 'iis-web.config'), encoding='utf-8') as f:
            conf = f.read()
        if IIS_ENGINE not in conf:
            raise remote_kit.KitError('iis-web.config has no %s' % IIS_ENGINE)
        with open(os.path.join(kit, 'site', 'web.config'), 'w', encoding='utf-8', newline='\n') as f:
            f.write(conf.replace(IIS_ENGINE, self.engine))
        try:
            for folder, rights in ((self.kit, 'RX'), (os.path.dirname(self.engine), 'RX'),
                                   (os.path.join(self.kit, 'private', 'state'), 'M')):
                self.run('icacls', folder, '/grant', 'IUSR:(OI)(CI)%s' % rights, '/grant', 'IIS_IUSRS:(OI)(CI)RX', '/T', '/Q')
            self.appcmd_run('set', 'config', '-section:system.webServer/security/isapiCgiRestriction',
                            "/+[path='%s',description='Beyond Remote check',allowed='True']" % self.engine, '/commit:apphost')
            self.allowed = True
            self.appcmd_run('add', 'site', '/name:%s' % self.name, '/bindings:http/127.0.0.1:%d:' % self.port,
                            '/physicalPath:%s' % os.path.join(self.kit, 'site'))
            self.site_made = True
            deadline = time.time() + 60
            while True:
                try:
                    socket.create_connection(('127.0.0.1', self.port), timeout=1).close()
                    return
                except OSError:
                    if time.time() > deadline:
                        raise remote_kit.KitError('IIS did not start listening on port %d' % self.port)
                    time.sleep(0.5)
        except Exception:
            self.close()
            raise

    def run(self, *argv):
        p = subprocess.run(list(argv), stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=300)
        if p.returncode != 0:
            raise remote_kit.KitError('%s: %s' % (' '.join(argv[:2]), p.stdout.decode('utf-8', 'replace')[-600:]))
        return p.stdout.decode('utf-8', 'replace')

    def appcmd_run(self, *argv):
        return self.run(self.appcmd, *argv)

    def log_text(self):
        try:
            with open(self.log, encoding='utf-8', errors='replace') as f:
                return f.read()
        except OSError:
            return ''

    def diagnose(self):
        """What IIS and Windows say of pages that did not answer, for a
        check that fails on a runner no one can look at: the site's own
        log (each request's status, sub-status and Windows error), the
        crashes the Application log has, a page of one line through IIS,
        the engine run here, as the check's user, with the variables IIS
        gives a CGI program, and the page again with the engine run as
        IIS's worker rather than as IUSR."""
        said = []

        def attempt(what, fn):
            try:
                said.append('%s: %s' % (what, fn()))
            except Exception as e:     # (each part is said, whatever the others do)
                said.append('%s: (%s: %s)' % (what, type(e).__name__, e))

        def site_log():
            subprocess.run(['netsh', 'http', 'flush', 'logbuffer'], stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                           timeout=60)
            site_id = self.appcmd_run('list', 'site', '/name:%s' % self.name, '/text:id').strip()
            folder = os.path.join(os.environ.get('SystemDrive', 'C:') + os.sep, 'inetpub', 'logs', 'LogFiles',
                                  'W3SVC' + site_id)
            names = sorted(glob.glob(os.path.join(folder, '*.log')), key=os.path.getmtime)
            if not names:
                return 'none in %s' % folder
            with open(names[-1], encoding='utf-8', errors='replace') as f:
                lines = f.read().splitlines()
            fields = [line for line in lines if line.startswith('#Fields:')][-1:]
            return ' / '.join(fields + [line for line in lines if not line.startswith('#')][-4:])

        def crashes():
            p = subprocess.run(['wevtutil', 'qe', 'Application', '/c:3', '/rd:true', '/f:text',
                                '/q:*[System[(EventID=1000 or EventID=1026)]]'],
                               stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=60)
            return re.sub(r'\s+', ' ', p.stdout.decode('utf-8', 'replace'))[-1500:] or 'none'

        def one_line_page():
            with open(os.path.join(self.kit, 'site', 'iis-one-line.lc'), 'w', encoding='utf-8', newline='\n') as f:
                f.write('<?lc\nput "one line"\n?>')
            a = send(self.port, method='GET', path='/iis-one-line.lc')
            return '%s %r' % (a.status, a.body[:200])

        def engine_here():
            page = os.path.join(self.kit, 'site', 'remote.lc')
            body = json.dumps({'v': 1, 'call': 'quoteFor', 'params': [250, 'gold']}).encode('utf-8')
            env = dict(os.environ, GATEWAY_INTERFACE='CGI/1.1', SERVER_PROTOCOL='HTTP/1.1', REQUEST_METHOD='POST',
                       CONTENT_TYPE='application/json', CONTENT_LENGTH=str(len(body)), HTTP_X_BEYOND_REMOTE='1',
                       PATH_TRANSLATED=page, SCRIPT_NAME='/remote.lc', PATH_INFO='/remote.lc', QUERY_STRING='',
                       SERVER_SOFTWARE='Microsoft-IIS/10.0', SERVER_NAME='127.0.0.1', SERVER_PORT=str(self.port),
                       REMOTE_ADDR='127.0.0.1', HTTP_HOST='127.0.0.1:%d' % self.port)
            p = subprocess.run([self.engine], input=body, env=env, cwd=os.path.dirname(page), stdout=subprocess.PIPE,
                               stderr=subprocess.PIPE, timeout=120)
            return 'exit %s, out %r, err %r' % (p.returncode, p.stdout[:300], p.stderr[-300:])

        def as_the_worker():
            self.appcmd_run('set', 'config', self.name, '-section:system.webServer/cgi', '/createProcessAsUser:false',
                            '/commit:apphost')
            try:
                time.sleep(2)
                a = send(self.port, call='quoteFor', params=[250, 'gold'])
                return '%s %r' % (a.status, a.body[:200])
            finally:
                self.appcmd_run('set', 'config', self.name, '-section:system.webServer/cgi', '/createProcessAsUser:true',
                                '/commit:apphost')
                time.sleep(2)

        attempt('the site\'s log', site_log)
        attempt('crashes', crashes)
        attempt('a page of one line', one_line_page)
        attempt('the engine run here as a CGI program', engine_here)
        attempt('the page with the engine run as IIS\'s worker', as_the_worker)
        return ' | '.join(said)

    def close(self):
        if self.site_made:
            try:
                self.appcmd_run('delete', 'site', '/site.name:%s' % self.name)
            except (remote_kit.KitError, OSError, subprocess.TimeoutExpired):
                pass
            self.site_made = False
        if self.allowed:
            try:
                self.appcmd_run('set', 'config', '-section:system.webServer/security/isapiCgiRestriction',
                                "/-[path='%s']" % self.engine, '/commit:apphost')
            except (remote_kit.KitError, OSError, subprocess.TimeoutExpired):
                pass
            self.allowed = False


def check_iis(engine, work, results, repo, appcmd):
    """The kit's site through IIS, set up as webserver/iis-web.config
    says: what the other web servers are held to, with IIS's own ways
    of refusing (404 with a sub-status, which a client sees as 404)."""
    kit = remote_kit.make(os.path.join(work, 'kit-iis'), repo)
    hook_extras(kit)
    link_extras(kit)
    # the links' page again, with a logFile of its own: a refused link
    # is written to the log
    links_log = os.path.join(os.path.abspath(kit), 'private', 'state', 'links.log')
    with open(os.path.join(kit, 'site', 'll.lc'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(BACKEND_PAGE % ('remoteExpose "linkTo,forgetLinks"\nremoteSetOption "logFile", "%s"'
                                % links_log.replace('\\', '/')))
    # a page that writes to standard error, and one that fails before it
    # serves (an application that is not there)
    for name, line in (('iis-stderr.lc', '"X-Stderr-" & "Probe: seen"'), ('iis-stderr2.lc', '"stderr" & "-probe"')):
        with open(os.path.join(kit, 'site', name), 'w', encoding='utf-8', newline='\n') as f:
            f.write('<?lc\nwrite %s & return to stderr\nput "page"\n?>' % line)
    page_with(kit, 'iis-broken.lc', '', replace=[('"../private/quote-app.livecodescript"', '"../private/no-such-app.livecodescript"')])
    # and one that says what IIS told it of the address (for a check that
    # fails on a runner no one can look at)
    with open(os.path.join(kit, 'site', 'iis-env.lc'), 'w', encoding='utf-8', newline='\n') as f:
        f.write('<?lc\nrepeat for each item tName in "SCRIPT_NAME,PATH_INFO,PATH_TRANSLATED,SCRIPT_FILENAME,DOCUMENT_ROOT,URL"\n'
                '   put tName & "=" & $_SERVER[tName] & return\nend repeat\n?>')
    upload_extras(kit)
    page_with(kit, 'allowed.lc', 'remoteSetOption "allowedOrigins", "https://app.example"')
    under = Prefixed(results, 'iis: ')
    try:
        iis = IIS(appcmd, engine, kit, work)
    except (remote_kit.KitError, OSError, subprocess.TimeoutExpired) as e:
        under.add('a site of IIS set up as iis-web.config says', False, str(e))
        return
    try:
        port = iis.port
        # first, whether IIS takes the settings at all: a section of them
        # it will not take from a site (500.19) or a CGI program it is not
        # allowed to run (404.2) is named in its own page, which a local
        # request gets in full
        a = send(port, call='quoteFor', params=[250, 'gold'])
        first = a.status == 200 and a.json is not None
        under.add('the site takes iis-web.config and runs the engine for a page', first,
                  '%s %s%s' % (a.status, re.sub(r'\s+', ' ', re.sub(r'<[^>]*>', ' ', a.body.decode('utf-8', 'replace')))[:900],
                               '' if first else ' || ' + iis.diagnose()))
        def stuck():
            """What is running and what IIS says, for an answer that never ended."""
            try:
                p = subprocess.run(['tasklist', '/FI', 'IMAGENAME eq %s' % os.path.basename(iis.engine), '/V', '/FO', 'CSV', '/NH'],
                                   stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=60)
                running = re.sub(r'\s+', ' ', p.stdout.decode('utf-8', 'replace'))[:700]
            except (OSError, subprocess.SubprocessError) as e:
                running = repr(e)
            return 'engines running: %s || %s' % (running, iis.diagnose())

        def address_told(path):
            """For an address IIS did not answer as it should: the same
            address on a page that says what IIS told it, the engine run
            here with those variables, and what IIS says."""
            said = []
            tail = path[len('/remote.lc'):] if path.startswith('/remote.lc') else ''
            try:
                b, raw, whole = raw_get(port, '/iis-env.lc' + tail)
                said.append('iis-env.lc%s: %r' % (tail, raw[-500:]))
            except OSError as e:
                said.append('iis-env.lc%s: %r' % (tail, e))
            if tail:
                site = os.path.join(iis.kit, 'site')
                env = dict(os.environ, GATEWAY_INTERFACE='CGI/1.1', SERVER_PROTOCOL='HTTP/1.1', REQUEST_METHOD='GET',
                           SCRIPT_NAME='/remote.lc', PATH_INFO=path, QUERY_STRING='', CONTENT_LENGTH='0',
                           PATH_TRANSLATED=os.path.join(site, 'remote.lc') + tail.replace('/', os.sep),
                           SERVER_SOFTWARE='Microsoft-IIS/10.0', SERVER_NAME='127.0.0.1', SERVER_PORT=str(port),
                           REMOTE_ADDR='127.0.0.1', HTTP_HOST='127.0.0.1:%d' % port)
                try:
                    p = subprocess.run([iis.engine], input=b'', env=env, cwd=site, stdout=subprocess.PIPE,
                                       stderr=subprocess.PIPE, timeout=120)
                    said.append('the engine run here: exit %s, out %r, err %r' % (p.returncode, p.stdout[:300], p.stderr[-300:]))
                except (OSError, subprocess.SubprocessError) as e:
                    said.append('the engine run here: %r' % e)
            said.append(iis.diagnose())
            return ' | '.join(said)

        # each part on its own: one that throws is a failure, and the
        # parts after it still run
        for name, part in (('protocol', lambda: check_protocol(port, under, own_limit=True, over=(404, 413))),
                           ('privacy', lambda: check_privacy(port, under, kit, iis.log_text)),
                           ('probe', lambda: check_probe(port, under, kit)),
                           ('sessions', lambda: check_sessions(port, under)),
                           ('origins', lambda: check_origins(port, under)),
                           ('together', lambda: check_together(port, under)),
                           ('hooks', lambda: check_hook_served(port, under)),
                           ('links', lambda: check_link_served(port, under, stuck=stuck, also=('ll.lc',))),
                           ('uploads', lambda: check_upload_served(port, under, refused=(404, 413))),
                           ('header bytes', lambda: check_header_bytes(port, under))):
            try:
                part()
            except (OSError, http.client.HTTPException, ValueError) as e:
                under.add('%s: the checks ran to their end' % name, False, '%s: %s || %s' % (type(e).__name__, e, stuck()))
        # what IIS does with a CGI program's standard error, which the
        # library therefore never writes to under IIS
        a, raw, whole = raw_get(port, '/iis-stderr.lc')
        under.add('standard error: through IIS a page\'s line there is taken into its answer, one shaped like a header '
                  'sent on as one (why the library writes nothing there)',
                  whole and a.status == 200 and b'\r\nX-Stderr-Probe: seen\r\n' in raw, repr(raw[:600]))
        a, raw, whole = raw_get(port, '/iis-stderr2.lc')
        under.add('standard error: and any other line spoils the answer (a 502 of IIS\'s)',
                  whole and a.status == 502 and b'stderr-probe' not in raw, repr(raw[:600]))
        log = iis.log_text()
        under.add('the log: a refused link on a page that sets no logFile is in remote.log in the state folder',
                  'call link: refused:' in log, repr(log[-600:]))
        try:
            with open(links_log, encoding='utf-8', errors='replace') as f:
                kept = f.read()
        except OSError as e:
            kept = repr(e)
        under.add('the log: and one on a page whose logFile names another file is in that file',
                  'call link: refused:' in kept, repr(kept[-600:]))
        a, raw, whole = raw_send(port, 'POST', '/iis-broken.lc', body=json.dumps({'v': 1, 'call': 'quoteFor', 'params': [1, 'gold']}).encode('utf-8'),
                                 headers={'Content-Type': 'application/json', 'X-Beyond-Remote': '1'})
        under.add('errors: a page that fails before it serves shows its caller nothing of the server',
                  whole and b'no-such-app' not in raw and b'remoteApp' not in raw, repr(raw[:600]))
        shutil.copyfile(os.path.join(kit, 'private', 'quote-app.livecodescript'),
                        os.path.join(kit, 'site', 'left.livecodescript'))
        for path in ('/left.livecodescript', '/LEFT.LiveCodeScript'):
            a = send(port, method='GET', path=path)
            under.add('privacy: a script left in site/ is not handed out (%s)' % path,
                      a.status in (403, 404) and b'kMargin' not in a.body, str(a))
        # IIS runs the engine for a page that is there and nothing else
        for path in ('/remote.lc/left.livecodescript', '/left.livecodescript/x.lc', '/index.html/x.lc',
                     '/web.config', '/web.config/x.lc', '/remote.lc/../../private/quote-app.livecodescript', '/no-such.lc',
                     '/..%2fprivate%2fquote-app.livecodescript', '/remote.lc%00.html', '/REMOTE.LC', '/remote.lc.',
                     '/remote.lc::$DATA', '/remote.lc%20', '/.well-known/x.lc'):
            a = send(port, method='GET', path=path)
            ok = (a.status in (400, 403, 404, 405) and b'kMargin' not in a.body and b'remoteServe' not in a.body
                  and b'scriptProcessor' not in a.body)
            under.add('privacy: no address makes the engine print a file (%s)' % path, ok,
                      '%s %r%s' % (a.status, a.body[:80], '' if ok else ' || ' + address_told(path)))
        a = send(port, path='/remote.lc', body=b'x' * (1024 * 1024 + 1024))
        under.add('a request over the limit is refused by IIS itself', a.status in (404, 413) and b'kMargin' not in a.body,
                  str(a.status))
        # IIS answers OPTIONS itself unless the page's handler takes it:
        # a page of a site the library lets in needs its preflight
        a = send(port, method='OPTIONS', path='/allowed.lc',
                 headers={'Origin': 'https://app.example', 'Access-Control-Request-Method': 'POST'})
        under.add('origins: the preflight of a listed origin is the engine\'s',
                  a.status == 204 and a.header('Access-Control-Allow-Origin') == ['https://app.example']
                  and 'X-Beyond-CSRF' in ''.join(a.header('Access-Control-Allow-Headers')), '%s %s' % (a.status, a.headers))
        a = send(port, method='PUT', path='/remote.lc', call='quoteFor', params=[1, 'gold'])
        refused(under, 'a call by PUT', a, 405, 'method')
        a = send(port, method='GET', path='/')
        under.add('the sample page is served', a.status == 200 and b'beyond-remote.js' in a.body, str(a.status))
    finally:
        iis.close()


def check_publish_through(name, start, work, results, repo, inner_link=True):
    """remote_kit.py publish through a real web server, which start
    sets up on current/site: a release, the next and a rollback served
    through the link with what the first kept. The link a server takes
    is the one at the start of the path; with inner_link, one put inside
    current/site is still refused (Caddy has no setting that refuses
    one, its settings file says so)."""
    top = os.path.join(work, 'publish-' + name)
    to = os.path.join(top, 'root')
    os.makedirs(top)
    errors, warnings, first = remote_kit.publish(publish_app(top, 'one'), to, repo)
    if errors or first is None:
        results.add('%s: publish: a release is made' % name, False, str(errors))
        return
    current = os.path.join(to, 'current')
    # (a secrets file to lead the release's link to: the throw-away
    # server's set-up opens every file of the deployment to its user)
    remote_kit.set_secret(current, 'check-key', 'value-of-one-123')
    server = start(current)
    try:
        def call(name, *params):
            a = send(server.port, call=name, params=list(params))
            return (a.json or {}).get('result') if a.status == 200 else 'status %s %s' % (a.status, a.code)
        a = [call('whichRelease'), call('keep', 'kept by one')]
        # (that set-up opened the shared secrets file too, which publish
        # rightly refuses)
        os.chmod(os.path.join(to, 'shared', 'private', 'remote-secrets.txt'), 0o600)
        errors, warnings, second = remote_kit.publish(publish_app(top, 'two'), to, repo)
        b = [call('whichRelease'), call('kept')]
        back = remote_kit.rollback(to)[2]
        c = [call('whichRelease'), call('kept')]
        results.add('%s: publish: the settings serve current/site; the next release answers from the next request '
                    'with what the one before kept, and rollback goes back' % name,
                    a == ['one', True] and not errors and b == ['two', 'kept by one'] and back == first
                    and c == ['one', 'kept by one'], '%s %s %s %s %s' % (a, errors, b, back, c))
        if inner_link:
            os.symlink(os.path.join(to, 'current', 'private', 'publish-app.livecodescript'),
                       os.path.join(to, 'current', 'site', 'linked.txt'))
            d = send(server.port, method='GET', path='/linked.txt')
            results.add('%s: publish: a link put inside current/site is still not followed' % name,
                        d.status == 403 and b'whichRelease' not in d.body, str(d))
    finally:
        server.close()


def check_publish_nginx(engine, work, results, repo, found):
    """Through nginx with the settings publish wrote: its root is
    current/site, a link nginx takes at the start of the path
    (disable_symlinks ... from=) and refuses after it."""
    check_publish_through('nginx', lambda current: Nginx(found, engine, current, work, filled=True),
                          work, results, repo)


def check_publish_apache(engine, work, results, repo, found):
    """Through Apache with the kit's own apache-site.conf: the link at
    the start of the path is followed (the server's own <Directory />
    decides, and Apache's default and Debian's both follow), while the
    kit's -FollowSymLinks still holds inside site/."""
    check_publish_through('apache', lambda current: Apache(found[0], found[1], engine, current, work),
                          work, results, repo)


def check_publish_caddy(engine, work, results, repo, found):
    """Through Caddy with the settings publish wrote."""
    check_publish_through('caddy', lambda current: Caddy(found, engine, current, work, filled=True),
                          work, results, repo, inner_link=False)


def check_deploy_stack(engine, standalone, work, results, repo):
    """The Deploy to Server stack (tools/remote/ide) in a standalone
    engine: its handlers, its refusals and its window used as a user
    would. What it wrote is then looked through by the kit's own check,
    served, called and looked at from outside."""
    top = os.path.join(work, 'deploy-stack')
    kit = remote_kit.make(os.path.join(top, 'kit'), repo)
    out = os.path.join(top, 'work')
    os.makedirs(out)
    env = dict(os.environ, REMOTE_CHECK_REPO=os.path.abspath(repo).replace(os.sep, '/'),
               REMOTE_CHECK_KIT=kit.replace(os.sep, '/'), REMOTE_CHECK_WORK=out.replace(os.sep, '/'))
    run_client(results, 'deploy', [os.path.abspath(standalone), '-ui',
                                   os.path.join(HERE, 'remote-check', 'deploy-test.livecodescript')], env)
    # the Try Out window on what Deploy wrote: the kit's try-out server
    # started from the window, called, stopped
    # (on a copy: what Deploy wrote is looked through as it was below)
    tryout = os.path.join(top, 'tryout-quote')
    if os.path.isfile(os.path.join(out, 'out-quote', 'site', 'remote.lc')):
        shutil.copytree(os.path.join(out, 'out-quote'), tryout)
        run_client(results, 'tryout', [os.path.abspath(standalone), '-ui',
                                       os.path.join(HERE, 'remote-check', 'tryout-test.livecodescript')],
                   dict(env, REMOTE_CHECK_TRYOUT=tryout.replace(os.sep, '/'),
                        REMOTE_CHECK_ENGINE=os.path.abspath(engine).replace(os.sep, '/'),
                        REMOTE_CHECK_PYTHON=sys.executable.replace(os.sep, '/')))
    for name, call, params, want in (('out-quote', 'quoteFor', [250, 'gold'], lambda r: r.get('total') == 2374.24),
                                     ('out-times', 'times', [6], lambda r: r == 42)):
        made = os.path.join(out, name)
        if not os.path.isfile(os.path.join(made, 'site', 'remote.lc')):
            results.add('deploy: %s was written' % name, False, 'no site/remote.lc')
            continue
        errors, warnings = remote_kit.check(made)
        results.add('deploy: the kit\'s check finds nothing wrong with %s' % name, not errors and not warnings,
                    '; '.join(errors + warnings))
        if os.name != 'nt':
            mode = stat.S_IMODE(os.stat(os.path.join(made, 'private', 'state')).st_mode)
            results.add('deploy: the state folder of %s is its owner\'s alone' % name, mode == 0o700, oct(mode))
        lines = []
        httpd = remote_kit.server(made, engine, 0, log=lines.append)
        threading.Thread(target=httpd.serve_forever, daemon=True).start()
        port = httpd.server_address[1]
        try:
            a = send(port, call=call, params=params)
            results.add('deploy: %s serves the handler that was chosen' % name,
                        a.status == 200 and a.json.get('ok') is True and want(a.json['result']), str(a))
            for hidden in ('qaSecretFormula', 'qaPrice', 'hiddenTimes', 'remoteSignIn'):
                a = send(port, call=hidden)
                if a.status != 404 or a.code != 'no_such_call':
                    results.add('deploy: %s serves nothing that was not chosen (%s)' % (name, hidden), False, str(a))
                    break
            else:
                results.add('deploy: %s serves nothing that was not chosen' % name, True)
            signed = 'loyaltyQuote' if name == 'out-quote' else 'whoAmI'
            refused(results, 'deploy: %s keeps a signed-in handler for signed-in users' % name,
                    send(port, call=signed, params=[10, 'plain']), 401, 'sign_in')
            # what the window said of roles and parameters (deploy-test)
            role = 'account' if name == 'out-quote' else 'resetAll'
            refused(results, 'deploy: %s keeps a handler for a role for signed-in users with it' % name,
                    send(port, call=role), 401, 'sign_in')
            checked = ([('quoteFor', [250, 'platinum']), ('quoteFor', ['many', 'gold']), ('brokenCall', [1])]
                       if name == 'out-quote' else [('times', ['x']), ('times', [6, 7]), ('times', [5000])])
            for call_name, bad in checked:
                refused(results, 'deploy: %s refuses what %s was said not to take (%r)' % (name, call_name, bad),
                        send(port, call=call_name, params=bad), 422, 'bad_params')
            if name == 'out-times':
                # the users the Users window made (deploy-test): one with
                # the role calls the handler for it, one without is refused
                refused(results, 'users: a wrong password does not sign in',
                        send(port, call='logIn', params=['boss', 'not-it']), 422, 'sign_in_failed')
                for user, password, want in (('Boss', 'boss-password-1', 200), ('pleb', 'pleb-password-1', 403)):
                    a = send(port, call='logIn', params=[user, password])
                    cookie, _ = session_cookie(a)
                    token = (a.json or {}).get('csrf')
                    results.add('users: %s, made in the Users window, signs in' % user,
                                a.status == 200 and a.json.get('result') == user.lower() and cookie is not None, str(a))
                    if not cookie:
                        continue
                    a = send(port, call='resetAll', cookie=cookie, token=token)
                    if want == 200:
                        results.add('users: with the role admin, the handler for admins answers',
                                    a.status == 200 and a.json.get('result') == 'reset', str(a))
                    else:
                        refused(results, 'users: without the role, the handler for admins is refused', a, 403, 'forbidden')
            try:
                errors, warnings, notes = remote_kit.probe('http://127.0.0.1:%d/remote.lc' % port, kit=made)
            except remote_kit.KitError as e:
                errors, warnings = [str(e)], []
            results.add('deploy: the look from outside finds nothing wrong with %s' % name, not errors and not warnings,
                        '; '.join(errors + warnings))
        finally:
            httpd.shutdown()
            httpd.server_close()
    check_new_simple_app(engine, os.path.join(out, 'out-hello'), results)
    check_new_app(engine, os.path.join(out, 'out-accounts'), results, standalone, kit, repo,
                  os.path.join(out, 'my-notes-client.livecodescript'))


def check_new_simple_app(engine, made, results):
    """The simple script New... makes, deployed by the window: served."""
    if not os.path.isfile(os.path.join(made, 'site', 'remote.lc')):
        results.add('new simple app: out-hello was written', False, 'no site/remote.lc')
        return
    errors, warnings = remote_kit.check(made)
    results.add('new simple app: the kit\'s check finds nothing wrong with it', not errors and not warnings,
                '; '.join(errors + warnings))
    httpd = remote_kit.server(made, engine, 0, log=lambda line: None)
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    port = httpd.server_address[1]
    try:
        for params, want in (([], 'Hello, world!'), (['Ada'], 'Hello, Ada!')):
            a = send(port, call='hello', params=params)
            results.add('new simple app: hello %r' % params, a.status == 200 and a.json.get('result') == want, str(a))
        a = send(port, call='addUp', params=[2, 3.5])
        results.add('new simple app: addUp', a.status == 200 and a.json.get('result') == 5.5, str(a))
        refused(results, 'new simple app: addUp refuses what is no number', send(port, call='addUp', params=['x', 1]),
                422, 'bad_params')
    finally:
        httpd.shutdown()
        httpd.server_close()


def check_new_app(engine, made, results, standalone=None, kit=None, repo=REPO, client=None):
    """The script New... makes, with accounts (deploy-test), deployed by
    the window as it chose: served, signed up to, used and refused."""
    if not os.path.isfile(os.path.join(made, 'site', 'remote.lc')):
        results.add('new app: out-accounts was written', False, 'no site/remote.lc')
        return
    errors, warnings = remote_kit.check(made)
    results.add('new app: the kit\'s check finds nothing wrong with it', not errors and not warnings,
                '; '.join(errors + warnings))
    httpd = remote_kit.server(made, engine, 0, log=lambda line: None)
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    port = httpd.server_address[1]
    try:
        refused(results, 'new app: nothing for signed-in users before a sign-in',
                send(port, call='myNotes'), 401, 'sign_in')
        refused(results, 'new app: what sign-up takes is checked', send(port, call='signUp', params=['ada']),
                422, 'bad_params')
        sessions = {}
        for user, password in (('Ada', 'ada-password-1'), ('bob', 'bob-password-1')):
            a = send(port, call='signUp', params=[user, password])
            cookie, _ = session_cookie(a)
            sessions[user.lower()] = (cookie, (a.json or {}).get('csrf'))
            results.add('new app: %s signs up, and is signed in' % user,
                        a.status == 200 and a.json.get('result') == user.lower() and cookie is not None, str(a))
        refused(results, 'new app: a name that is taken',
                send(port, call='signUp', params=['ADA', 'another-pass-1']), 422, 'name_taken')
        refused(results, 'new app: a short password',
                send(port, call='signUp', params=['carl', 'short']), 422, 'weak_password')
        cookie, token = sessions['ada']
        if cookie:
            a = send(port, call='saveNote', params=['for ada alone'], cookie=cookie, token=token)
            results.add('new app: a note kept', a.status == 200 and isinstance(a.json.get('result'), str), str(a))
            a = send(port, call='myNotes', cookie=cookie, token=token)
            results.add('new app: the notes of the one who kept them',
                        a.status == 200 and list((a.json.get('result') or {}).values()) == ['for ada alone'], str(a))
            a = send(port, call='userList', cookie=cookie, token=token)
            results.add('new app: the first user is the admin, and lists the users',
                        a.status == 200 and a.json.get('result') == 'ada\nbob', str(a))
        cookie, token = sessions['bob']
        if cookie:
            a = send(port, call='myNotes', cookie=cookie, token=token)
            results.add('new app: another user sees none of them',
                        a.status == 200 and not a.json.get('result'), str(a))
            refused(results, 'new app: the second user is no admin',
                    send(port, call='userList', cookie=cookie, token=token), 403, 'forbidden')
            refused(results, 'new app: a note longer than was said is refused',
                    send(port, call='saveNote', params=['x' * 2001], cookie=cookie, token=token), 422, 'bad_params')
            a = send(port, call='signOut', cookie=cookie, token=token)
            results.add('new app: sign-out', a.status == 200, str(a))
        a = send(port, call='signIn', params=['bob', 'bob-password-1'])
        results.add('new app: sign-in', a.status == 200 and a.json.get('result') == 'bob', str(a))
        refused(results, 'new app: a wrong password', send(port, call='signIn', params=['bob', 'wrong-pass-1']),
                422, 'sign_in_failed')
        # its client half, as New... wrote it, used on the same server
        if standalone and client and os.path.isfile(client):
            run_client(results, 'new app client', [os.path.abspath(standalone), '-ui',
                                                   os.path.join(HERE, 'remote-check', 'newapp-client-test.livecodescript')],
                       dict(os.environ, REMOTE_CHECK_CLIENT=client.replace(os.sep, '/'),
                            REMOTE_CHECK_URL='http://127.0.0.1:%d/remote.lc' % port,
                            REMOTE_CHECK_KIT=kit.replace(os.sep, '/'),
                            REMOTE_CHECK_REPO=os.path.abspath(repo).replace(os.sep, '/')))
        elif standalone:
            results.add('new app: its client half was written', False, str(client))
    finally:
        httpd.shutdown()
        httpd.server_close()


SCREENS_APP = os.path.join(REPO, 'tools', 'remote', 'sample', 'screens')
HOSTILE_APP = os.path.join(HERE, 'remote-check', 'screens-hostile-app.livecodescript')
HOSTILE_PAGE = """<?lc
set the errorMode to "stderr"
start using stack "../private/jsoncodec.livecodescript"
start using stack "../private/beyond-remote-server.livecodescript"
remoteApp "../private/screens-hostile-app.livecodescript"
remoteExpose "hostile,plain"
remoteServe
?>
"""
# The web player (tools/remote/client/beyond-screens.js) on a page of the
# check's own, playing the hostile server: screens-browser-test.js asks
# it for each screen through window.player
HOSTILE_PLAY = """<!DOCTYPE html>
<html lang="en">
<head><meta charset="utf-8"><title>Hostile</title><link rel="stylesheet" href="beyond-screens.css"></head>
<body>
<div id="app"></div>
<script src="beyond-remote.js"></script>
<script src="beyond-screens.js"></script>
<script>
window.player = BeyondScreens.play(document.getElementById('app'), BeyondRemote.connect('hostile.lc'), null);
window.player.ask('hostile', { which: 'markup' });
</script>
</body>
</html>
"""


def add_hostile(out):
    """Puts the hostile server beside a deployment of the screens sample:
    its script in private, its page and a page of the web player that
    plays it in site."""
    shutil.copyfile(HOSTILE_APP, os.path.join(out, 'private', 'screens-hostile-app.livecodescript'))
    with open(os.path.join(out, 'site', 'hostile.lc'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(HOSTILE_PAGE)
    with open(os.path.join(out, 'site', 'hostile-play.html'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(HOSTILE_PLAY)


def check_pocket(engine, standalone, work, results, repo):
    """The Notes sample's app for a phone (sample/notes/client/
    notes-pocket.livecodescript), run three times as an app is started
    three times: with its server, with the server gone (the same address
    answers nothing) and with it back. A second server stands by, to see
    that it is never sent the first one's sign-in token."""
    top = os.path.join(work, 'pocket')
    out = os.path.join(top, 'deployment')
    errors, _ = remote_kit.deploy(os.path.join(repo, 'tools', 'remote', 'sample', 'notes'), out, repo)
    results.add('pocket: the Notes sample deploys with its app and the app\'s libraries',
                not errors and all(os.path.getsize(os.path.join(out, 'client', name)) > 2000 for name in (
                    'notes-pocket.livecodescript', 'beyond-remote-client.livecodescript', 'jsoncodec.livecodescript')), str(errors))
    if errors:
        return
    keep = os.path.join(top, 'kept')
    os.makedirs(keep)
    lines, heard = [], []
    port = _free_port()

    class Other(http.server.BaseHTTPRequestHandler):
        """Another server, which only listens to what it is sent."""

        def do_POST(self):
            self.rfile.read(int(self.headers.get('Content-Length') or 0))
            heard.append(dict((k.lower(), v) for k, v in self.headers.items()))
            self.send_response(404)
            self.send_header('Content-Length', '0')
            self.end_headers()

        do_GET = do_POST

        def log_message(self, *args):
            pass

    other = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Other)
    threading.Thread(target=other.serve_forever, daemon=True).start()
    env = dict(os.environ, REMOTE_CHECK_URL='http://127.0.0.1:%d/remote.lc' % port,
               REMOTE_CHECK_OTHER='http://127.0.0.1:%d/remote.lc' % other.server_address[1],
               REMOTE_CHECK_REPO=os.path.abspath(repo).replace(os.sep, '/'), REMOTE_CHECK_KIT=out.replace(os.sep, '/'),
               REMOTE_CHECK_KEEP=keep.replace(os.sep, '/'))
    test = os.path.join(HERE, 'remote-check', 'pocket-test.livecodescript')

    def serve():
        httpd = remote_kit.server(out, engine, port, log=lines.append)
        threading.Thread(target=httpd.serve_forever, daemon=True).start()
        return httpd

    try:
        httpd = serve()
        try:
            run_client(results, 'pocket', [os.path.abspath(standalone), '-ui', test], dict(env, REMOTE_CHECK_PHASE='first'))
        finally:
            httpd.shutdown()
            httpd.server_close()
        run_client(results, 'pocket', [os.path.abspath(standalone), '-ui', test], dict(env, REMOTE_CHECK_PHASE='offline'), least=6)
        httpd = serve()
        try:
            run_client(results, 'pocket', [os.path.abspath(standalone), '-ui', test], dict(env, REMOTE_CHECK_PHASE='back'), least=8)
        finally:
            httpd.shutdown()
            httpd.server_close()
    finally:
        other.shutdown()
        other.server_close()
    # what the app kept, read from outside: no password, and after the
    # last sign-in a token of the right server alone
    with open(os.path.join(keep, 'notes-pocket.txt'), 'rb') as f:
        kept = f.read()
    results.add('pocket: the kept file never held the password', b'pocket-pass-1' not in kept and kept.startswith(b'NotesPocket 1\n'), '')
    results.add('pocket: the other server was asked, in token mode, and was sent no token of the first',
                len(heard) >= 1 and all(h.get('x-beyond-remote-auth') == 'token' and 'x-beyond-token' not in h for h in heard),
                str(heard)[:300])


def _same_file(a, b):
    """True when the two files hold the same bytes."""
    try:
        with open(a, 'rb') as f, open(b, 'rb') as g:
            return f.read() == g.read()
    except OSError:
        return False


def check_screens(engine, standalone, work, results, repo, node=None):
    """Screens the server describes (tools/remote/player): the second
    sample deployed with the kit's own tool, checked, served and looked
    at from outside; then the player, from a kit, used on it as a user
    would and sent what it must refuse by a hostile server. With node,
    the web screen player (tools/remote/client/beyond-screens.js) is
    used on the same two servers, drawing into a document that holds it
    to the elements and attributes it may make (remote-check/
    screens-web-test.js); a browser's turn is the browser leg's."""
    top = os.path.join(work, 'screens')
    out = os.path.join(top, 'deployment')
    errors, warnings = remote_kit.deploy(os.path.join(repo, 'tools', 'remote', 'sample', 'screens'), out, repo)
    results.add('screens: the sample deploys with nothing wrong', not errors and not warnings, '%s %s' % (errors, warnings))
    if errors:
        return
    results.add('screens: its users are given no file of its own: its site has its pages and the web player, the kit\'s',
                not os.path.isdir(os.path.join(out, 'client')) and sorted(os.listdir(os.path.join(out, 'site')))
                == ['.htaccess', 'beyond-remote.LICENSE.txt', 'beyond-remote.js', 'beyond-screens.css', 'beyond-screens.js',
                    'index.html', 'play.html', 'remote.lc'] and all(
                    _same_file(os.path.join(out, 'site', name), os.path.join(repo, 'tools', 'remote', 'client', name))
                    for name in ('beyond-remote.js', 'beyond-screens.js', 'beyond-screens.css')),
                str(sorted(os.listdir(os.path.join(out, 'site')))))
    add_hostile(out)
    kit = remote_kit.make(os.path.join(top, 'kit'), repo)
    lines = []
    httpd = remote_kit.server(out, engine, 0, log=lines.append)
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    port = httpd.server_address[1]
    try:
        a = send(port, call='screenStart')
        screen = (a.json or {}).get('result') or {}
        results.add('screens: the first screen is data: a version, a title and a list of controls',
                    a.status == 200 and screen.get('screens') == 1 and isinstance(screen.get('controls'), list)
                    and [c.get('type') for c in screen['controls']]
                    == ['heading', 'field', 'list', 'checkbox', 'label', 'button', 'button', 'button'], str(a))
        text = json.dumps(screen)
        results.add('screens: and holds no script and nothing of how a price is made',
                    not re.search(r'\b(on|end|function|command|put|repeat) ', text) and 'kUnit' not in text
                    and '1.85' not in text and '0.62' not in text, text[:300])
        a = send(port, call='screenQuote', params=[{'quantity': '250', 'finish': 'gold', 'loyal': False}])
        results.add('screens: a press is a call with the form\'s values',
                    a.status == 200 and a.json['result'].get('set') == {'total': 'Total: 616.78'}, str(a))
        a = send(port, call='saTotal', params=[250, 'gold', False])
        refused(results, 'screens: a handler the page does not name is no call', a, 404, 'no_such_call')
        # the shop tour (screenWelcome and the screens after it)
        a = send(port, call='screenWelcome')
        screen = (a.json or {}).get('result') or {}
        results.add('screens: the tour starts with a welcome and sets no cookie',
                    a.status == 200 and screen.get('title') == 'Print shop' and not a.header('Set-Cookie'), str(a))
        a = send(port, call='screenPrice', params=[{'product': 'Enamel pin', 'quantity': '250', 'finish': 'gold', 'rush': False}])
        results.add('screens: the tour prices as the order form does',
                    a.status == 200 and a.json['result'].get('set') == {'price': '250 pieces: 2.47 each, 616.78 in all'}, str(a))
        a = send(port, call='screenPlace', params=[{'order': '250 x Enamel pin, gold finish; quit', 'note': 'x'}])
        results.add('screens: an order that comes back changed is not placed',
                    a.status == 200 and a.json['result'].get('title') == 'Print shop'
                    and 'could not be read' in a.json['result'].get('message', ''), str(a))
        refused(results, 'screens: the account is only for a signed-in user', send(port, call='screenAccount'), 401, 'sign_in')
        # the showcase of the newer player's controls: the tour above uses none
        a = send(port, call='screenShowcase')
        kinds = set(c.get('type') for c in ((a.json or {}).get('result') or {}).get('controls', []))
        results.add('screens: the showcase sends a table, radio buttons and a picture',
                    a.status == 200 and {'table', 'radio', 'image'} <= kinds, str(a))
        a = send(port, call='screenShowcasePrice', params=[{'product': '9', 'quantity': 'lots', 'finish': 'gold; quit'}])
        results.add('screens: the showcase answers what is wrong with errors beside the fields',
                    a.status == 200 and a.json['result'].get('errors') == {
                        'product': 'Choose a product in the table.', 'quantity': 'Enter a whole number from 1 to 100000.',
                        'finish': 'Choose a finish.'} and 'controls' not in a.json['result'], str(a))
        a = send(port, call='screenShowcasePrice', params=[{'product': '1', 'quantity': '250', 'finish': 'gold', 'rush': False}])
        rows = [c for c in ((a.json or {}).get('result') or {}).get('controls', []) if c.get('name') == 'ladder']
        results.add('screens: the showcase prices a good order as the tour does, in a table',
                    a.status == 200 and rows and rows[0]['rows'][2] == ['250', '2.47', '616.78']
                    and rows[0]['rows'][1] == ['100', '2.90', '289.50'], str(a))
        a = send(port, call='screenWelcome')
        kinds = set(c.get('type') for c in ((a.json or {}).get('result') or {}).get('controls', []))
        results.add('screens: the tour sends only the kinds an older player knows',
                    a.status == 200 and kinds <= {'heading', 'label', 'field', 'area', 'password', 'checkbox', 'list', 'button'}
                    and 'table' not in json.dumps(a.json), str(kinds))
        # no screen is a dead end: from each screen that needs nothing to
        # be opened, the buttons lead to every other one (reported
        # 2026-12-14: the quick form had no way to the shop, and the shop
        # none to the newer controls)
        opens = ('screenStart', 'screenWelcome', 'screenCatalogue', 'screenSignInForm', 'screenShowcase')
        leads = {}
        for name in opens:
            got = send(port, call=name)
            leads[name] = set(c.get('call') for c in ((got.json or {}).get('result') or {}).get('controls', [])
                              if c.get('type') == 'button')

        def reached(start):
            seen, todo = set(), [start]
            while todo:
                at = todo.pop()
                if at in seen or at not in leads:
                    continue
                seen.add(at)
                todo.extend(leads[at])
            return seen
        stuck = sorted('%s cannot reach %s' % (a, b) for a in opens for b in opens if b not in reached(a))
        results.add('screens: no screen is a dead end: each of the five that open by themselves leads to the others', not stuck, str(stuck))
        a = send(port, call='screenSignIn', params=[{'name': 'ada', 'password': 'wrong'}])
        results.add('screens: a wrong password is a message, and no session',
                    a.status == 200 and a.json['result'] == {'screens': 1, 'message': 'That name and password do not match.'}
                    and not a.header('Set-Cookie'), str(a))
        a = send(port, call='screenQuote', params=['<script>'])
        results.add('screens: a value that is no form is answered with a message',
                    a.status == 200 and a.json['result'].get('message') == 'Fill the form in first.', str(a))
        errors, warnings, notes = remote_kit.probe('http://127.0.0.1:%d/remote.lc' % port, (), out)
        results.add('screens: the look from outside finds nothing wrong', not errors, '%s' % errors)
        a = send(port, method='GET', path='/play.html')
        b = send(port, method='GET', path='/beyond-screens.js')
        results.add('screens: the web player\'s page and script are served',
                    a.status == 200 and b'beyond-screens.js' in a.body and b.status == 200 and b'BeyondScreens' in b.body,
                    '%s %s' % (a.status, b.status))
        if node:
            run_client(results, 'web player', [node, os.path.join(HERE, 'remote-check', 'screens-web-test.js'),
                                               'http://127.0.0.1:%d/remote.lc' % port, 'http://127.0.0.1:%d/hostile.lc' % port,
                                               os.path.join(repo, 'tools', 'remote', 'client', 'beyond-remote.js'),
                                               os.path.join(repo, 'tools', 'remote', 'client', 'beyond-screens.js')], least=30)
        else:
            results._log('SKIP  web player: no node (not a pass)')
        if standalone:
            env = dict(os.environ, REMOTE_CHECK_URL='http://127.0.0.1:%d/remote.lc' % port,
                       REMOTE_CHECK_HOSTILE_URL='http://127.0.0.1:%d/hostile.lc' % port,
                       REMOTE_CHECK_REPO=os.path.abspath(repo).replace(os.sep, '/'),
                       REMOTE_CHECK_KIT=kit.replace(os.sep, '/'))
            run_client(results, 'player', [os.path.abspath(standalone), '-ui',
                                           os.path.join(HERE, 'remote-check', 'player-test.livecodescript')], env)
        else:
            results._log('SKIP  player: no --standalone engine (not a pass)')
    finally:
        httpd.shutdown()
        httpd.server_close()


class Redirecting(object):
    """A server that answers every POST with a redirect to /caught on
    itself (with the status its path names: /r303), and keeps what came
    to it: where a call's sign-in token must never be sent on to."""

    def __init__(self):
        seen = self.seen = []

        class Handler(http.server.BaseHTTPRequestHandler):
            def log_message(self, *args):
                pass

            def note(self):
                length = int(self.headers.get('Content-Length') or 0)
                if length:
                    self.rfile.read(length)
                seen.append((self.command, self.path, self.headers.get('X-Beyond-Token'), self.headers.get('Cookie')))

            def do_POST(self):
                self.note()
                self.send_response(int(self.path[2:5]) if re.match(r'^/r30[12378]', self.path) else 404)
                self.send_header('Location', 'http://127.0.0.1:%d/caught' % self.server.server_address[1])
                self.send_header('Content-Length', '0')
                # (said, since it is so: libURL sends its next request
                # on a connection it was not told is over, and when the
                # close came late that request was lost: the call
                # failed as "network", one full run in four under load)
                self.send_header('Connection', 'close')
                self.end_headers()

            def do_GET(self):
                self.note()
                body = b'{"v":1,"ok":true,"result":"caught"}'
                self.send_response(200)
                self.send_header('Content-Type', 'application/json')
                self.send_header('Content-Length', str(len(body)))
                self.send_header('Connection', 'close')
                self.end_headers()
                self.wfile.write(body)

        self.httpd = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Handler)
        threading.Thread(target=self.httpd.serve_forever, daemon=True).start()
        self.url = 'http://127.0.0.1:%d' % self.httpd.server_address[1]

    def close(self):
        self.httpd.shutdown()
        self.httpd.server_close()


class Losing(object):
    """A server in front of another that passes every call on and, when
    told to (GET /lose/2: the next two), loses the answer on the way
    back: the call was carried out and its client is never told. For a
    stack's calls that are sent again. What it passed on is kept. Under
    /before/ it is a server from before there were uploads, which
    refuses anything but JSON; what came there is kept (its path and
    its type) in sorts."""

    def __init__(self, port):
        passed = self.passed = []
        sorts = self.sorts = []
        state = self.state = {'lose': 0}

        class Handler(http.server.BaseHTTPRequestHandler):
            def log_message(self, *args):
                pass

            def do_GET(self):
                m = re.match(r'^/lose/([0-9]+)$', self.path)
                state['lose'] = int(m.group(1)) if m else 0
                body = b'ok'
                self.send_response(200 if m else 404)
                self.send_header('Content-Length', str(len(body)))
                self.send_header('Connection', 'close')
                self.end_headers()
                self.wfile.write(body)

            def do_POST(self):
                body = self.rfile.read(int(self.headers.get('Content-Length') or 0))
                heads = dict((k, v) for k, v in self.headers.items()
                             if k.lower() in ('content-type', 'cookie') or k.lower().startswith('x-beyond-'))
                sort = (self.headers.get('Content-Type') or '').lower()
                if self.path.startswith('/before/'):
                    sorts.append((self.path, sort, len(body)))
                    self.path = self.path[len('/before'):]
                    if not sort.startswith('application/json'):
                        said = json.dumps({'v': 1, 'ok': False, 'error': {
                            'status': 415, 'code': 'content_type', 'message': 'Calls are sent as application/json.'}}).encode('utf-8')
                        self.send_response(415)
                        self.send_header('Content-Type', 'application/json; charset=utf-8')
                        self.send_header('Content-Length', str(len(said)))
                        self.send_header('Connection', 'close')
                        self.end_headers()
                        self.wfile.write(said)
                        return
                try:
                    request = json.loads(body.decode('utf-8'))
                except ValueError:
                    # (an upload: what it was, by a digest)
                    request = {'upload': hashlib.sha1(body).hexdigest()} if sort.startswith('application/octet-stream') else None
                answer = send(port, path=self.path, body=body, headers=heads, plain=True)
                lost = state['lose'] > 0
                passed.append((request, lost))
                if lost:
                    # (the answer is dropped: the connection ends with
                    # nothing said)
                    state['lose'] -= 1
                    self.close_connection = True
                    try:
                        self.connection.shutdown(socket.SHUT_RDWR)
                    except OSError:
                        pass
                    return
                self.send_response(answer.status)
                for k, v in answer.headers:
                    if k.lower() in ('content-type', 'set-cookie', 'retry-after'):
                        self.send_header(k, v)
                self.send_header('Content-Length', str(len(answer.body)))
                self.send_header('Connection', 'close')
                self.end_headers()
                self.wfile.write(answer.body)

        self.httpd = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Handler)
        threading.Thread(target=self.httpd.serve_forever, daemon=True).start()
        self.url = 'http://127.0.0.1:%d' % self.httpd.server_address[1]

    def close(self):
        self.httpd.shutdown()
        self.httpd.server_close()


def check_losing(results, losing):
    """What the losing server passed on of the stack client's test: the
    keys the calls went under."""
    def named(what):
        """(the key, lost?) of each call passed on whose first parameter is what."""
        return [(r.get('once'), lost) for r, lost in losing.passed
                if isinstance(r, dict) and (r.get('params') or [None])[:1] == [what]]

    lost_one = named('lost')
    results.add('xtalk retry: without retries a call goes once, under no key', lost_one == [(None, True)], str(lost_one))
    kept = named('kept')
    results.add('xtalk retry: with retries it is sent again under the key it went with',
                len(kept) == 2 and kept[0][1] and not kept[1][1] and re.match(r'^[0-9a-f]{32}$', kept[0][0] or '')
                and kept[1][0] == kept[0][0], str(kept))
    own = named('own')
    results.add("xtalk retry: a key of the stack's own is sent each time",
                len(own) == 3 and len(set(k for k, _ in own)) == 1 and re.match(r'^[0-9a-f]{32}$', own[0][0] or '')
                and [lost for _, lost in own] == [True, True, False], str(own))
    never = named('never')
    results.add('xtalk retry: a call is tried as often as was set, and no more', len(never) == 3 and all(lost for _, lost in never), str(never))
    sorts = losing.sorts
    results.add('xtalk upload: a server from before uploads is asked once, and then sent the file inside the call',
                [(path, sort.split(';')[0]) for path, sort, _ in sorts] == [('/before/u.lc', 'application/octet-stream'),
                                                                           ('/before/u.lc', 'application/json'),
                                                                           ('/before/u.lc', 'application/json')]
                and sorts[0][2] < 200 and sorts[1][2] > 1000, str(sorts))
    uploads = [(r['upload'], lost) for r, lost in losing.passed if isinstance(r, dict) and 'upload' in r]
    results.add('xtalk upload: sent again after a lost answer, as it is, the same request each time',
                len(uploads) == 4 and [lost for _, lost in uploads] == [False, False, True, False]
                and uploads[2][0] == uploads[3][0] and uploads[1][0] != uploads[2][0], str(uploads))
    batches = [(r, lost) for r, lost in losing.passed if isinstance(r, dict) and isinstance(r.get('calls'), list)]
    results.add('xtalk batch: sent again, each call of the request went under a key of its own, the same each time',
                len(batches) == 2 and batches[0][1] and not batches[1][1] and batches[0][0] == batches[1][0]
                and len(set(c.get('once') for c in batches[0][0]['calls'])) == 3 and all(c.get('once') for c in batches[0][0]['calls']),
                str(batches)[:400])


def check_types(results, repo, log):
    """The web client's TypeScript types, with the TypeScript compiler
    when there is one: three small programs that use the client as a
    module, as a page's global and through require() must compile, and
    each line in them marked as wrong must be refused."""
    tsc = shutil.which('tsc')
    if not tsc:
        log('SKIP  js types: no tsc (the TypeScript compiler) on the PATH (not a pass)')
        return
    where = os.path.join(HERE, 'remote-check', 'types')
    common = [tsc, '--noEmit', '--strict', '--target', 'es2020', '--lib', 'es2020,dom']
    for what, more, files in (
            ('as a module and through require()', ['--module', 'nodenext', '--moduleResolution', 'nodenext'], ['module.mts', 'common.cts']),
            ('as the global of a page', [], ['script.ts'])):
        try:
            p = subprocess.run(common + more + [os.path.join(where, name) for name in files],
                               stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=300, cwd=repo)
            said = p.stdout.decode('utf-8', 'replace').strip()
            results.add('js types: the client compiles %s' % what, p.returncode == 0, said[:600])
        except (OSError, subprocess.TimeoutExpired) as e:
            results.add('js types: the client compiles %s' % what, False, str(e))


def check_redirects(results, redirecting):
    """What the redirecting server saw of the stack client's test."""
    seen = list(redirecting.seen)
    posts = [s for s in seen if s[0] == 'POST']
    caught = [s for s in seen if s[1] == '/caught']
    results.add('xtalk redirect: the calls came with the token',
                len([s for s in posts if s[2]]) >= 6, str(posts)[:300])
    results.add('xtalk redirect: nothing of a call went on to where the redirect led',
                not [s for s in caught if s[2] or s[3]], str(caught)[:300])
    results.add('xtalk redirect: the application\'s own request went on, as it always did',
                len(caught) == 1 and caught[0][0] == 'GET', str(caught)[:300])
    again = [s for s in posts if s[1] == '/r302again']
    results.add('xtalk redirect: a redirect is not sent again as a call that got no answer is',
                len(again) == 1, str(again)[:300])


def crash_report(argv, since, returncode):
    """On a Mac, log the crash report of an engine that ended on a signal
    (the frames of the thread that crashed), with the IDE tour's reader.
    Nothing elsewhere, and nothing this cannot do is a failure of its own."""
    if sys.platform != 'darwin' or returncode is None or returncode >= 0:
        return
    try:
        import ui_tour
        ui_tour.mac_crashes(os.path.basename(argv[0]), since, None, returncode)
    except Exception as e:  # noqa: BLE001 (a report is a help, never the check)
        print('(no crash report could be read: %s)' % e, flush=True)


# What a question of macOS says (the words of each window of
# UserNotificationCenter, which shows them), for the log
MAC_QUESTION = '''tell application "System Events"
  if not (exists process "UserNotificationCenter") then return ""
  set said to ""
  tell process "UserNotificationCenter"
    repeat with w in (every window)
      try
        repeat with t in (every static text of w)
          set said to said & (value of t as text) & " "
        end repeat
        repeat with b in (every button of w)
          set said to said & "[" & (name of b as text) & "] "
        end repeat
      end try
      set said to said & "| "
    end repeat
  end tell
  return said
end tell'''


def mac_question(log, when):
    """On a Mac runner of GitHub Actions, log and take off the screen a
    question macOS put up that nobody answered: the Intel runner showed
    one from this check on (which the Apple silicon runner did not), and
    it lay over the IDE's windows in the screenshots that came after
    (the navigation bar's rows in the Inspector and a check box of
    Preferences read as grey, four runs of four). True when there was
    one. It is closed with no decision made, as the IDE tour closes its
    own (ui_tour.mac_close_consent); on a person's Mac nothing is done."""
    if sys.platform != 'darwin' or not os.environ.get('GITHUB_ACTIONS'):
        return False
    try:
        import ui_tour
        if subprocess.run(['pgrep', '-x', ui_tour.MAC_CONSENT], stdout=subprocess.DEVNULL,
                          stderr=subprocess.DEVNULL).returncode != 0:
            return False
        said = ''
        try:
            proc = subprocess.run(['osascript', '-e', MAC_QUESTION], stdout=subprocess.PIPE,
                                  stderr=subprocess.STDOUT, timeout=30)
            said = ' '.join(proc.stdout.decode('utf-8', 'replace').split())
        except (subprocess.TimeoutExpired, OSError) as e:
            said = '(its words could not be read: %s)' % e
        log('NOTE  macOS has a question on the screen %s: %s' % (when, said or '(no words read)'))
        return ui_tour.mac_close_consent()
    except Exception as e:  # noqa: BLE001 (a help to the steps after, never the check)
        log('(macOS\'s question could not be looked for: %s)' % e)
        return False


# The samples whose pages the browser leg looks at as a visitor would
# (remote-check/pages-browser-test.js), and those of them that are
# deployed with the curl extension
SAMPLE_PAGES = ('contact', 'keyproxy', 'quiz', 'scores', 'screens', 'starter', 'stock')
SAMPLE_PAGES_CURL = ('keyproxy',)


def check_sample_pages(engine, work, results, repo, node, kind, extensions, log):
    """The pages of the samples in a browser, on a phone and at a desk:
    each sample deployed with the kit's tool and served by the try-out
    server, and pages-browser-test.js given their ports."""
    curl = os.path.join(extensions, CURL) if extensions else None
    if curl and remote_kit.extension_kind(curl) is None:
        curl = None
    served = []
    pairs = []
    try:
        for name in SAMPLE_PAGES:
            carried = ()
            if name in SAMPLE_PAGES_CURL:
                if not curl:
                    log('SKIP  %s: sample pages: %s, with no --extensions folder with the curl extension (not a pass)' % (kind, name))
                    continue
                carried = [curl]
            out = os.path.join(work, 'pages-browser-%s-%s' % (kind, name))
            errors, _ = remote_kit.deploy(os.path.join(repo, 'tools', 'remote', 'sample', name), out, repo, extensions=carried)
            if errors:
                results.add('%s: sample pages: %s deploys' % (kind, name), False, str(errors))
                continue
            httpd = remote_kit.server(out, engine, 0, log=lambda line: None)
            threading.Thread(target=httpd.serve_forever, daemon=True).start()
            served.append(httpd)
            pairs.append('%s=%d' % (name, httpd.server_address[1]))
        run_client(Prefixed(results, kind + ': '), 'sample pages',
                   [node, os.path.join(HERE, 'remote-check', 'pages-browser-test.js'), kind] + pairs, least=40)
    finally:
        for httpd in served:
            httpd.shutdown()
            httpd.server_close()


def run_client(results, label, argv, env=None, least=10):
    since = time.time()
    try:
        p = subprocess.run(argv, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=TIMEOUT, env=env)
    except (OSError, subprocess.TimeoutExpired) as e:
        results.add('%s: the client test ran' % label, False, str(e))
        return
    out = p.stdout.decode('utf-8', 'replace')
    lines = [line.strip() for line in out.splitlines()]
    for line in lines:
        if line.startswith('NOTE '):
            print(line.encode('ascii', 'replace').decode('ascii'), flush=True)
    crash_report(argv, since, p.returncode)
    seen = 0
    for line in lines:
        if line.startswith('PASS '):
            results.add(line[5:], True)
            seen += 1
        elif line.startswith('FAIL '):
            name, _, why = line[5:].partition(':')
            results.add(name, False, why.strip())
            seen += 1
    results.add('%s: the client test ran to its end' % label, 'DONE' in lines and seen >= least,
                'exit %s, %d checks, output: %s %s' % (p.returncode, seen, out[-400:], p.stderr.decode('utf-8', 'replace')[-400:]))


def find_engine(args, work):
    if args.engine:
        return os.path.abspath(args.engine)
    dest = os.path.join(work, 'server')
    with zipfile.ZipFile(args.zip) as z:
        for info in z.infolist():
            path = z.extract(info, dest)
            mode = (info.external_attr >> 16) & 0o7777
            if mode and not info.is_dir():
                os.chmod(path, mode)
    for name in ENGINE_NAMES:
        path = os.path.join(dest, name)
        if os.path.isfile(path):
            if os.name != 'nt':
                os.chmod(path, os.stat(path).st_mode | stat.S_IXUSR)
            return path
    raise remote_kit.KitError('no engine in %s' % args.zip)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    src = ap.add_mutually_exclusive_group(required=True)
    src.add_argument('--zip', help='a server zip')
    src.add_argument('--engine', help='a server engine')
    ap.add_argument('--standalone', help='a standalone engine, for the xTalk client')
    ap.add_argument('--ide-engine', help="the IDE's engine, for the Standalone Builder's guard")
    ap.add_argument('--node', choices=('auto', 'yes', 'no'), default='auto')
    ap.add_argument('--apache', choices=('auto', 'yes', 'no'), default='auto')
    ap.add_argument('--nginx', choices=('auto', 'yes', 'no'), default='auto')
    ap.add_argument('--caddy', choices=('auto', 'yes', 'no'), default='auto')
    ap.add_argument('--iis', choices=('auto', 'yes', 'no'), default='no',
                    help="set up an IIS site (Windows, as an administrator) and run the checks through it")
    ap.add_argument('--browser', choices=('auto', 'yes', 'no'), default='auto')
    ap.add_argument('--extensions', metavar='DIR',
                    help="the Extensions folder of a build or of an installed OXT-Beyond, for the leg that carries "
                         "extensions into a deployment (tools); without it that leg is skipped")
    ap.add_argument('--docker', choices=('auto', 'yes', 'no'), default='no',
                    help="build the kit's Dockerfile and run the checks against the container")
    ap.add_argument('--fuzz', type=int, default=300, help='how many fuzzed requests (0: none)')
    ap.add_argument('--memcheck', choices=('auto', 'yes', 'no'), default='no',
                    help='also give fuzzed requests and a session to the engine under Valgrind (Linux)')
    ap.add_argument('--memcheck-requests', type=int, default=24, help='how many fuzzed requests under Valgrind')
    ap.add_argument('--seed', type=int, default=20261210)
    ap.add_argument('--work', help='folder to work in (default: a temporary one, removed after)')
    ap.add_argument('--log', help='write the log here too')
    ap.add_argument('--repo', default=REPO)
    args = ap.parse_args(argv)

    log_file = open(args.log, 'w', encoding='utf-8', newline='\n') if args.log else None

    def log(line):
        # (a name a test made can hold what the console cannot show:
        # Windows' is cp1252)
        encoding = getattr(sys.stdout, 'encoding', None) or 'utf-8'
        print(line.encode(encoding, 'replace').decode(encoding, 'replace'))
        sys.stdout.flush()
        if log_file:
            log_file.write(line + '\n')

    work = os.path.realpath(args.work or tempfile.mkdtemp(prefix='remote-check-'))
    os.makedirs(work, exist_ok=True)
    results = Results(log)
    httpd = clients = desk = None
    mac_question(log, 'before the check began')
    try:
        engine = find_engine(args, work)
        kit = remote_kit.make(os.path.join(work, 'kit'), args.repo)
        server_lines = []
        httpd = remote_kit.server(kit, engine, 0, log=server_lines.append)
        threading.Thread(target=httpd.serve_forever, daemon=True).start()
        port = httpd.server_address[1]
        url = 'http://127.0.0.1:%d/remote.lc' % port
        log('engine %s, kit %s, %s' % (engine, kit, url))

        a = send(port, call='quoteFor', params=[1, 'plain'])
        if a.status != 200:
            log('the sample does not answer at all: %s\n%s' % (a, '\n'.join(server_lines[-5:])))
            return 101

        check_protocol(port, results)
        check_privacy(port, results, kit, lambda: '\n'.join(server_lines))
        check_probe(port, results, kit)
        check_probe_finds(results, work, args.repo)
        check_cost(engine, kit, results, log)
        check_sessions(port, results)
        check_sample(port, results, kit)
        check_origins(port, results)
        check_together(port, results)
        check_served_app(engine, work, results)
        check_limits(engine, work, results, args.repo)
        check_users(engine, work, results, args.repo)
        check_accounts(engine, work, results, args.repo)
        check_repeat(engine, work, results, args.repo)
        check_hooks(engine, work, results, args.repo)
        check_hooks_slow_disk(engine, work, results, args.repo)
        check_held_file(engine, work, results, args.repo)
        if args.extensions:
            check_tools(engine, work, results, args.repo, args.extensions)
        else:
            results.skip('tools: no --extensions folder was named; extensions, Argon2id, secrets, calls out and '
                         'mail through a mail server were not checked')
        check_backend(engine, work, results, args.repo)
        check_links(engine, work, results, args.repo)
        check_uploads(engine, work, results, args.repo)
        check_notes(engine, work, results, args.repo)
        check_signups_at_once(engine, work, results, args.repo)
        check_stock(engine, work, results, args.repo)
        if args.extensions:
            check_shop(engine, work, results, args.repo, args.extensions)
        else:
            results.skip('shop: no --extensions folder was named; the shop sample asks its payment provider with the '
                         'curl extension, and was not checked')
        check_members(engine, work, results, args.repo, args.extensions)
        if args.extensions and remote_kit.extension_kind(os.path.join(args.extensions, CURL)) is not None:
            check_signups_at_once(engine, work, results, args.repo, 'members', 'members-app.livecodescript', args.extensions)
        check_starter(engine, work, results, args.repo)
        check_jobs(engine, work, results, args.repo)
        check_queue(engine, work, results, args.repo)
        check_admin(engine, work, results, args.repo, shutil.which('node') if args.node != 'no' else None)
        check_quiz(engine, work, results, args.repo, shutil.which('node') if args.node != 'no' else None)
        check_scores(engine, work, results, args.repo)
        if args.extensions:
            check_keyproxy(engine, work, results, args.repo, args.extensions)
        else:
            results.skip('keyproxy: no --extensions folder was named; the key proxy sample asks its service with the '
                         'curl extension, and was not checked')
        check_contact(engine, work, results, args.repo, shutil.which('node') if args.node != 'no' else None)
        check_twostep(engine, work, results, args.repo)
        check_apikeys(engine, work, results, args.repo)
        check_mailcode(engine, work, results, args.repo)
        check_signins(engine, work, results, args.repo)
        check_teams(engine, work, results, args.repo)
        check_sql(engine, work, results, args.repo)
        check_publish(engine, work, results, args.repo)
        if args.extensions:
            check_signinwith(engine, work, results, args.repo, args.extensions)
        else:
            results.skip('signinwith: no --extensions folder was named; signing in with another account asks the '
                         'provider with the curl extension, and was not checked')
        check_mail(engine, work, results, args.repo)
        check_notes_mail(engine, work, results, args.repo)
        check_stock_servers(engine, work, results, args.repo)
        check_shared(engine, work, results, args.repo)
        check_own_handlers(engine, work, results, args.repo)
        check_tokens(engine, work, results, args.repo)
        if args.fuzz > 0:
            check_fuzz(engine, work, results, args.repo, args.fuzz, args.seed)
        if args.memcheck != 'no':
            valgrind = shutil.which('valgrind') if sys.platform.startswith('linux') else None
            if valgrind:
                log('Valgrind: %s' % valgrind)
                check_memcheck(engine, work, results, args.repo, valgrind, args.memcheck_requests, args.seed)
            elif args.memcheck == 'yes':
                results.add('memcheck: valgrind on a Linux machine', False, 'none found')

        found = server_check.find_apache() if (args.apache != 'no' and os.name != 'nt') else None
        if found:
            check_apache(engine, work, results, args.repo, found)
            check_publish_apache(engine, work, results, args.repo, found)
            check_shared_apache(engine, work, results, args.repo, found)
        elif args.apache == 'yes':
            results.add('apache: an Apache httpd with mod_cgi and mod_actions', False, 'none found')
        else:
            log('SKIP  apache: none found or not asked for (not a pass)')

        found = find_caddy() if (args.caddy != 'no' and os.name != 'nt') else None
        if found:
            check_caddy(engine, work, results, args.repo, found)
            check_publish_caddy(engine, work, results, args.repo, found)
        elif args.caddy == 'yes':
            results.add('caddy: a Caddy with fcgiwrap', False, 'none found')
        else:
            log('SKIP  caddy: none found or not asked for (not a pass)')

        found = find_iis() if args.iis != 'no' else None
        if found:
            check_iis(engine, work, results, args.repo, found)
        elif args.iis == 'yes':
            results.add('iis: an IIS with its CGI module', False, 'none found')
        else:
            log('SKIP  iis: none found or not asked for (not a pass)')

        found = find_nginx() if (args.nginx != 'no' and os.name != 'nt') else None
        if found:
            check_nginx(engine, work, results, args.repo, found)
            check_publish_nginx(engine, work, results, args.repo, found)
        elif args.nginx == 'yes':
            results.add('nginx: an nginx with fcgiwrap', False, 'none found')
        else:
            log('SKIP  nginx: none found or not asked for (not a pass)')

        docker = find_docker() if args.docker != 'no' else None
        if docker:
            check_docker(engine, work, results, args.repo, docker, log)
        elif args.docker == 'yes':
            results.add('docker: a docker whose daemon answers', False, 'none found')
        else:
            log('SKIP  docker: none found or not asked for (not a pass)')

        # the clients against a deployment of their own, so that their
        # sign-ins are not counted with the ones above
        clients = TryOut(engine, work, 'kit-clients', args.repo)
        url = 'http://127.0.0.1:%d/remote.lc' % clients.port
        repeat_extras(clients.kit)
        apikeys_extras(clients.kit)
        # the Python client, which needs nothing but the Python running this
        run_client(results, 'python', [sys.executable, '-I', os.path.join(HERE, 'remote-check', 'client-test.py'), url,
                                       os.path.join(args.repo, 'tools', 'remote', 'python-client', 'beyond_remote.py')],
                   least=150)
        node = shutil.which('node') if args.node != 'no' else None
        if node:
            web_client = os.path.join(args.repo, 'tools', 'remote', 'client')
            run_client(results, 'js', [node, os.path.join(HERE, 'remote-check', 'client-test.js'), url,
                                       os.path.join(web_client, 'beyond-remote.js')])
            # the same as an ES module, which is made from the script
            run_client(results, 'js module', [node, os.path.join(HERE, 'remote-check', 'client-module-test.mjs'), url,
                                              os.path.join(web_client, 'beyond-remote.mjs'),
                                              os.path.join(web_client, 'beyond-remote.js')], least=6)
            check_types(results, args.repo, log)
        elif args.node == 'yes':
            results.add('js: node is installed', False, 'no node on the PATH')
        else:
            log('SKIP  js: no node (not a pass)')

        if args.standalone:
            redirecting = Redirecting()
            losing = Losing(clients.port)
            env = dict(os.environ, REMOTE_CHECK_URL=url, REMOTE_CHECK_REPO=os.path.abspath(args.repo).replace(os.sep, '/'),
                       REMOTE_CHECK_REDIRECT=redirecting.url, REMOTE_CHECK_LOSING=losing.url)
            try:
                run_client(results, 'xtalk', [os.path.abspath(args.standalone), '-ui',
                                              os.path.join(HERE, 'remote-check', 'client-test.livecodescript')], env)
                check_redirects(results, redirecting)
                check_losing(results, losing)
            finally:
                redirecting.close()
                losing.close()
            mac_question(log, "after the stack client's test, or before")
            # the sample's stack front end, as a user would use it,
            # with the libraries of its kit and a server of its own
            desk = TryOut(engine, work, 'kit-desk', args.repo)
            env = dict(os.environ, REMOTE_CHECK_URL='http://127.0.0.1:%d/remote.lc' % desk.port,
                       REMOTE_CHECK_REPO=os.path.abspath(args.repo).replace(os.sep, '/'), REMOTE_CHECK_KIT=desk.kit.replace(os.sep, '/'))
            run_client(results, 'desk', [os.path.abspath(args.standalone), '-ui',
                                         os.path.join(HERE, 'remote-check', 'desk-test.livecodescript')], env)
            mac_question(log, "after the desk's test")
            check_deploy_stack(engine, args.standalone, work, results, args.repo)
            mac_question(log, "after the deploy window's test")
            check_screens(engine, args.standalone, work, results, args.repo, node)
            check_pocket(engine, args.standalone, work, results, args.repo)
            mac_question(log, "after the screen player's test")
        else:
            log('SKIP  xtalk, desk, deploy: no --standalone engine (not a pass)')
            check_screens(engine, None, work, results, args.repo, node)

        # the sample's page in real browsers, where Playwright has them
        kinds = []
        if node and args.browser != 'no':
            for kind in ('chromium', 'firefox', 'webkit'):
                probe = ("const p=require('playwright');p.%s.launch().then(b=>b.close()).then(()=>console.log('ok'))"
                         ".catch(()=>console.log('no'))" % kind)
                try:
                    p = subprocess.run([node, '-e', probe], stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60)
                    if p.stdout.strip() == b'ok':
                        kinds.append(kind)
                except (OSError, subprocess.TimeoutExpired):
                    pass
        if kinds:
            for kind in kinds:
                page = TryOut(engine, work, 'kit-browser-' + kind, args.repo)
                browser_extras(page.kit, page.port, args.repo)
                try:
                    run_client(Prefixed(results, kind + ': '), 'browser',
                               [node, os.path.join(HERE, 'remote-check', 'browser-test.js'), str(page.port), kind])
                finally:
                    page.close()
                # and the third sample's, on a deployment of its own
                out = os.path.join(work, 'notes-browser-' + kind)
                errors, _ = remote_kit.deploy(os.path.join(args.repo, 'tools', 'remote', 'sample', 'notes'), out, args.repo)
                if errors:
                    results.add('%s: notes page: the sample deploys' % kind, False, str(errors))
                    continue
                httpd = remote_kit.server(out, engine, 0, log=lambda line: None)
                threading.Thread(target=httpd.serve_forever, daemon=True).start()
                try:
                    run_client(Prefixed(results, kind + ': '), 'notes page',
                               [node, os.path.join(HERE, 'remote-check', 'notes-browser-test.js'),
                                str(httpd.server_address[1]), kind])
                finally:
                    httpd.shutdown()
                    httpd.server_close()
                # and the screens sample's in the web screen player, with the
                # hostile server beside it
                out = os.path.join(work, 'screens-browser-' + kind)
                errors, _ = remote_kit.deploy(os.path.join(args.repo, 'tools', 'remote', 'sample', 'screens'), out, args.repo)
                if errors:
                    results.add('%s: web player in a browser: the sample deploys' % kind, False, str(errors))
                else:
                    add_hostile(out)
                    httpd = remote_kit.server(out, engine, 0, log=lambda line: None)
                    threading.Thread(target=httpd.serve_forever, daemon=True).start()
                    try:
                        run_client(Prefixed(results, kind + ': '), 'web player in a browser',
                                   [node, os.path.join(HERE, 'remote-check', 'screens-browser-test.js'),
                                    str(httpd.server_address[1]), kind], least=10)
                    finally:
                        httpd.shutdown()
                        httpd.server_close()
                # and the fifth sample's, with the kit's stand-in for its provider
                if args.extensions and remote_kit.extension_kind(os.path.join(args.extensions, CURL)) is not None:
                    shop = ShopTryOut(engine, work, 'shop-browser-' + kind, args.repo, args.extensions)
                    try:
                        if shop.errors:
                            results.add('%s: shop page: the sample deploys' % kind, False, str(shop.errors))
                        else:
                            run_client(Prefixed(results, kind + ': '), 'shop page',
                                       [node, os.path.join(HERE, 'remote-check', 'shop-browser-test.js'), str(shop.port), kind])
                    finally:
                        shop.close()
                else:
                    log('SKIP  %s: shop page: no --extensions folder with the curl extension (not a pass)' % kind)
                # and the pages of the other samples, on a phone and at a desk
                check_sample_pages(engine, work, results, args.repo, node, kind, args.extensions, log)
            missing = [k for k in ('chromium', 'firefox', 'webkit') if k not in kinds]
            if missing:
                log('SKIP  browser: no %s for Playwright here (not a pass)' % ', '.join(missing))
        elif args.browser == 'yes':
            results.add('browser: node with Playwright and a browser', False, 'none found')
        else:
            log('SKIP  browser: no node with Playwright and a browser (not a pass)')

        if args.ide_engine:
            # the Standalone Builder's guard, with the builder's script.
            # The IDE's engine runs it: the builder's script has commands
            # a standalone engine does not have
            guard_kit = remote_kit.make(os.path.join(work, 'kit-guard'), args.repo)
            guard_work = os.path.join(work, 'guard')
            os.makedirs(guard_work)
            env = dict(os.environ, REMOTE_CHECK_REPO=os.path.abspath(args.repo).replace(os.sep, '/'),
                       REMOTE_CHECK_KIT=guard_kit.replace(os.sep, '/'), REMOTE_CHECK_WORK=guard_work.replace(os.sep, '/'))
            run_client(results, 'guard', [os.path.abspath(args.ide_engine), '-ui',
                                          os.path.join(HERE, 'remote-check', 'guard-test.livecodescript')], env)
        else:
            log('SKIP  guard: no --ide-engine (not a pass)')
    except remote_kit.KitError as e:
        log('remote_check: %s' % e)
        return 101
    finally:
        for tryout in (clients, desk):
            if tryout:
                tryout.close()
        if httpd:
            httpd.shutdown()
            httpd.server_close()
        if not args.work:
            shutil.rmtree(work, ignore_errors=True)

    mac_question(log, 'at the end of the check')

    failed = results.failed
    log('%d checks, %d failed' % (len(results.rows), len(failed)))
    if log_file:
        log_file.close()
    return min(len(failed), 100)


if __name__ == '__main__':
    sys.exit(main())
