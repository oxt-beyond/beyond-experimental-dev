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

"""Beyond Remote's kit (EXPERIMENTAL): lay a deployment out, and serve one
on this computer to try it.

  python3 tools/remote/remote_kit.py make --out DIR [--repo DIR]
      Writes the sample deployment to DIR (which must not exist or be
      empty):

        DIR/site/      what the web server serves: remote.lc (the page
                       clients call), index.html, beyond-remote.js with
                       its MIT licence, .htaccess
        DIR/private/   what it must never serve: the application script,
                       the server library and the JSON Codec library, and
                       state/, where the library keeps its counts and
                       sessions (give it to the web server's user: chown)
        DIR/webserver/ settings for Apache, nginx and Caddy

      Point the web server's document root at DIR/site, with the .lc
      handler of OXT-Beyond Server's README.

  python3 tools/remote/remote_kit.py pack --out FILE.zip [--repo DIR]
      Writes what "make" writes into one zip, with this tool, the
      kit's README and the licences beside it: the kit for someone who
      has the IDE and no checkout. Unzipped, its
      ide/remote-deploy.livecodescript opens in the IDE as the Deploy to
      Server window, which finds the kit it sits in; every command of
      the tool in it but "make", "pack" and "module" works as it does
      here. The same sources give the same zip, byte for byte. Its
      web-client folder is the client
      for web pages for a project of your own: the script for a page,
      the same as an ES module, their TypeScript types and a
      package.json for a bundler.

  python3 tools/remote/remote_kit.py module [--check] [--repo DIR]
      For whoever changes the web client: makes
      tools/remote/client/beyond-remote.mjs (the ES module) from
      beyond-remote.js beside it. With --check it writes nothing and
      says whether the module is what would be made (exit status 1 when
      not).

  python3 tools/remote/remote_kit.py serve --kit DIR --engine FILE [--port N]
      Serves DIR/site on 127.0.0.1 and runs its .lc pages with the server
      engine FILE as a CGI program, one request at a time each in a
      process of its own, as Apache's mod_cgi does. For trying a
      deployment out on your own computer; it is no web server for the
      internet (no TLS, no limits), and it listens on the loopback only.

  python3 tools/remote/remote_kit.py new --out DIR [--name "Stock Desk"]
      Writes a small application of your own to start from: DIR/private
      with its script (a call anyone may make, a rule that stays on the
      server, accounts, and something each user keeps) and DIR/site with
      the page clients call and a web page that calls it. Edit them,
      then "deploy --app DIR". DIR must not exist or be empty.

  python3 tools/remote/remote_kit.py deploy --app DIR --out DIR
      [--site-path PATH] [--engine-path PATH] [--repo DIR]
      Lays your own application out as a deployment. --app is a folder
      shaped as the sample is: site/ (your pages, among them the .lc page
      that calls remoteServe), private/ (your application scripts) and,
      if you have one, client/ (a stack front end). Written to --out:
      your files, the kit's libraries as this checkout has them, an empty
      private/state for the server's user alone, and webserver/ settings
      with the paths filled in (IIS's engine only when --engine-path is a
      Windows one, C:\\...). A state folder in --app is not copied,
      nor a remote-secrets.txt (see "secret").
      The deployment is then checked as "check" does, and nothing is left
      in --out if anything is wrong.
      --with FOLDER (as often as needed) carries an extension of
      OXT-Beyond into the deployment, for the application script's
      remoteUseExtension: FOLDER is one of the folders in the Extensions
      folder of an installed OXT-Beyond, such as
      org.openxtalk.library.sodium. Its module, its licences and its
      native libraries for Linux, macOS and Windows go into
      private/extensions/ under the folder's own name.

  python3 tools/remote/remote_kit.py publish --app DIR --to DIR [--engine-path PATH]
      [--with FOLDER ...] [--keep N] [--probe URL] [--repo DIR]
  python3 tools/remote/remote_kit.py rollback --to DIR [--release NAME]
  python3 tools/remote/remote_kit.py releases --to DIR
      Publishing with a way back, on a server of your own (Linux or
      macOS: it needs links between folders). "publish" lays the
      application out as "deploy" does, as a new release in
      DIR/releases/, checks it, and makes it the current one: the web
      server serves DIR/current/site (the settings in each release's
      webserver/ say so), and DIR/current is moved from one release to
      the next in one rename, so a request is answered by one release
      or the other, never a mix. Every release shares one state folder
      and one secrets file, DIR/shared/private/state and
      remote-secrets.txt beside it, so users, stores and databases stay
      as they are ("secret --kit DIR/current" keeps a secret there,
      "backup --state DIR/shared/private/state" backs them up). With
      --probe URL, the page is looked at as "probe" does once the
      release is current, and current goes back to the release before
      when anything is wrong. The --keep newest releases are kept (5
      unless said), and always the current one and the one before.
      "rollback" leads current back to the release before it (or the
      one --release names); "releases" lists them. Files go back; data
      does not: what a newer release wrote stays, and a database its
      script migrated is refused by an older one (remoteSqlMigrate), so
      a release that changes the tables is rolled back with a backup.

  python3 tools/remote/remote_kit.py extension --kit DIR --from FOLDER
      Carries an extension into a deployment that is there already, as
      "deploy --with" does. One of the same name is replaced.

  python3 tools/remote/remote_kit.py secret --kit DIR --name NAME [--remove]
  python3 tools/remote/remote_kit.py secret --kit DIR --list
      Keeps a secret of the deployment (the key of another service,
      which the application script reads with remoteSecret) in
      private/remote-secrets.txt, a file for its owner alone. The value
      is asked for, or read from the standard input when that is no
      terminal; it is never given on the command line, where the
      shell's history would keep it. --list prints the names and no
      value. Run it on the server as the web server's user, or give the
      file to that user afterwards (chown).

  python3 tools/remote/remote_kit.py hook URL --kit DIR --secret NAME
      [--scheme stripe|github|standard|hmac|token] [--body FILE]
      [--id ID] [--header NAME] [--encoding hex|base64] [--prefix TEXT]
      Sends one delivery to a webhook's page (a page that calls
      remoteServeHook), signed as a service signs with the secret NAME
      of the deployment in --kit: for trying a handler out before the
      service itself is pointed at the page. The body is the file
      --body names, or a small event of the tool's own; --id is the
      delivery's id (a new one each time when left out; the same one
      given twice shows a delivery handled once). For the hmac and
      token schemes --header names the header the signature or the
      secret goes in, as the page's options do, and --encoding and
      --prefix say how the signature is written. It prints the status
      and the answer; exit status 1 when the answer was not 200. The
      secret is read from the kit's private/remote-secrets.txt and is
      never printed. The token scheme sends the secret itself, so only
      over https or to this computer.

  python3 tools/remote/remote_kit.py provider --kit DIR --hook URL [--port N]
      A stand-in for a payment provider on 127.0.0.1 (port 8090 unless
      said), for trying the shop sample (tools/remote/sample/shop) with
      no account anywhere. It answers the three things of Stripe's
      Checkout that the sample uses, as Stripe's documentation of
      December 2026 describes them: a checkout is made (POST
      /v1/checkout/sessions, with the deployment's secret payments-key),
      read again (GET), and paid, left or let expire on a page of the
      stand-in's own; what happens is sent to URL, the webhook's page,
      signed with the deployment's secret payments-hook as Stripe signs,
      and sent again twice while the page does not take it. It takes no
      card and moves no money, keeps everything in memory, and is no
      model of Stripe beyond that. It prints the two lines for the
      sample's private/shop-settings.txt.

  python3 tools/remote/remote_kit.py shared --kit DIR --out DIR
      --web-path /PATH --private-path PATH --engine-path PATH
      Lays a deployment out for a shared host, where you have a web
      folder and a home folder and cannot change the web server's own
      settings (cPanel and the like, on Apache or LiteSpeed). --kit is
      a deployment as "make" or "deploy" writes one. Written to --out:

        OUT/web/           what goes into the web folder: your pages, the
                           web client, a .htaccess, and lc.cgi, a few
                           lines of shell that start the engine for
                           your .lc pages by name and for nothing else
        OUT/outside-web/   what goes outside it: the .lc pages
                           themselves (site/) and private/
        OUT/SHARED-HOSTING.txt   the steps, with your paths in them

      --web-path is the address of the web folder on the site (/app for
      https://example.org/app/, / for the whole site), --private-path
      where outside-web/ will be on the host (a folder that is not under
      the web folder, such as /home/you/beyond-remote/app) and
      --engine-path the folder OXT-Beyond Server is unzipped in there.
      The deployment is checked as "check" does first; nothing is
      written when anything is wrong. It runs nothing and uploads
      nothing.

  python3 tools/remote/remote_kit.py probe URL [--kit DIR] [--name FILE ...]
      Looks at a deployment that is running from outside, as anyone on
      the network can: URL is the address of its page. A few dozen
      requests that sign nobody in and change nothing: that the page
      answers as the server library does and is not handed out as text,
      that it refuses what is not a call and other sites' pages, that
      the session cookie is HttpOnly (and Secure over https), and that
      no private file can be fetched where a mistake in the web server's
      settings would put one. --kit names your copy of the deployment,
      whose private file names are then looked for; --name adds one.
      Exit status 1 when something is wrong. Use it on your own server.

  python3 tools/remote/remote_kit.py backup --state DIR --out FILE
  python3 tools/remote/remote_kit.py restore --state DIR --from FILE [--replace]
      "backup" writes everything an application keeps through the server
      library (its stores, its users with their password hashes, its
      files) from the deployment's state folder (private/state) into one
      file, for its owner alone; FILE must not be there yet. "restore"
      puts a backup's records back. What was kept since under other keys
      stays; with --replace it is removed, after a backup of what was
      there is written into the state folder (before-restore-....brbackup).
      A file that is not a whole backup changes nothing. Sessions,
      sign-in tokens and the counts of the limits are not in a backup.
      The file is what the library's remoteBackupData gives and its
      remoteRestoreData takes, so a backup made by a call can be put back
      from a shell and the other way round. Run both as the web server's
      user, or give the files to it afterwards (chown), at a quiet
      moment: a record written while a backup is made may be of before
      or after.

  python3 tools/remote/remote_kit.py check --kit DIR
      Looks through a deployment for what would give a private script
      out, and says so (exit status 1): private inside site; a script, a
      stack or an editor's leftover in site; a file marked
      "-- beyond-remote: server-only" in site or client; a line of a
      private script found word for word in a file that is given out; a
      page that loads a script from inside site or names one that is not
      there; a state folder other users can read; a secret's value in a
      file that is given out, or a secrets file others can read; an
      extension a script asks for that the deployment does not carry; a
      webhook's handler that clients can call as well; a page that sends
      something before its first <?lc (a byte-order mark, say), which
      loses its headers. It warns of a page that sends something after
      its last ?> (a Windows line end, say), of an exposed handler with
      no return, of a webhook's secret the deployment does not have, and
      of a private script that is not marked and of a missing .htaccess.
      It reads files and runs nothing; what it cannot see (a rule
      restated in other words, a web server set up by hand) it does not
      find.

Only the Python 3 standard library is used.
"""

import argparse
import base64
import binascii
import hashlib
import hmac
import html
import http.client
import http.server
import json
import os
import re
import shutil
import ssl
import subprocess
import sys
import threading
import time
import urllib.parse

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))

# (source in the checkout, place in the kit)
SAMPLE = (
    ('tools/remote/sample/quote/site/remote.lc', 'site/remote.lc'),
    ('tools/remote/sample/quote/site/index.html', 'site/index.html'),
    ('tools/remote/sample/quote/site/.htaccess', 'site/.htaccess'),
    ('tools/remote/client/beyond-remote.js', 'site/beyond-remote.js'),
    ('tools/remote/client/LICENSE', 'site/beyond-remote.LICENSE.txt'),
    ('tools/remote/sample/quote/private/quote-app.livecodescript', 'private/quote-app.livecodescript'),
    ('tools/remote/server/beyond-remote-server.livecodescript', 'private/beyond-remote-server.livecodescript'),
    ('extensions/script-libraries/jsoncodec/jsoncodec.livecodescript', 'private/jsoncodec.livecodescript'),
    # the front end as a stack: what a user of the application is given
    ('tools/remote/sample/quote/client/quote-desk.livecodescript', 'client/quote-desk.livecodescript'),
    ('extensions/script-libraries/remoteclient/remoteclient.livecodescript', 'client/beyond-remote-client.livecodescript'),
    ('extensions/script-libraries/jsoncodec/jsoncodec.livecodescript', 'client/jsoncodec.livecodescript'),
    # the screen player: the same open stack for every application
    ('tools/remote/player/remote-player.livecodescript', 'client/beyond-remote-player.livecodescript'),
    ('tools/remote/webserver/apache-site.conf', 'webserver/apache-site.conf'),
    ('tools/remote/webserver/nginx-site.conf', 'webserver/nginx-site.conf'),
    ('tools/remote/webserver/caddy-site.conf', 'webserver/caddy-site.conf'),
    ('tools/remote/webserver/iis-web.config', 'webserver/iis-web.config'),
    ('tools/remote/webserver/Dockerfile', 'webserver/Dockerfile'),
    ('tools/remote/ide/remote-deploy.livecodescript', 'ide/remote-deploy.livecodescript'),
    ('tools/remote/ide/remote-tryout.livecodescript', 'ide/remote-tryout.livecodescript'),
    ('tools/remote/ide/remote-users.livecodescript', 'ide/remote-users.livecodescript'),
    ('tools/remote/ide/templates/simple-server.txt', 'ide/templates/simple-server.txt'),
    ('tools/remote/ide/templates/simple-client.txt', 'ide/templates/simple-client.txt'),
    ('tools/remote/ide/templates/accounts-server.txt', 'ide/templates/accounts-server.txt'),
    ('tools/remote/ide/templates/accounts-client.txt', 'ide/templates/accounts-client.txt'),
)
# The folder the server library keeps its counts and sessions in. The web
# server's user must be able to write to it, and nobody else.
STATE = 'private/state'

# What the try-out server hands out as a file. A script never is one.
STATIC_TYPES = {
    '.html': 'text/html; charset=utf-8', '.js': 'text/javascript; charset=utf-8',
    '.mjs': 'text/javascript; charset=utf-8',
    '.css': 'text/css; charset=utf-8', '.txt': 'text/plain; charset=utf-8',
    '.json': 'application/json', '.png': 'image/png', '.jpg': 'image/jpeg',
    '.svg': 'image/svg+xml', '.ico': 'image/x-icon', '.wasm': 'application/wasm',
    '.zip': 'application/zip',
}
CGI_TIMEOUT = 60


class KitError(Exception):
    pass


def make(out, repo=REPO):
    if os.path.exists(out) and os.listdir(out):
        raise KitError('%s is not empty' % out)
    for source, place in SAMPLE:
        src = os.path.join(repo, *source.split('/'))
        if not os.path.isfile(src):
            raise KitError('missing %s' % source)
        dst = os.path.join(out, *place.split('/'))
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copyfile(src, dst)
    state = os.path.join(out, *STATE.split('/'))
    os.makedirs(state, exist_ok=True)
    os.chmod(state, 0o700)
    return out


# What "pack" adds to the sample deployment: (source, place in the zip)
PACK_EXTRAS = (
    # the licence of the kit: of every file but the web client and the
    # Python client, which are MIT and have their own beside them
    ('LICENSE', 'LICENSE'),
    ('LICENSE-EXCEPTION.md', 'LICENSE-EXCEPTION.md'),
    ('ADDITIONAL-TERMS.md', 'ADDITIONAL-TERMS.md'),
    ('tools/remote/remote_kit.py', 'remote_kit.py'),
    ('tools/remote/README.md', 'README.md'),
    # the application "new" starts one from
    ('tools/remote/sample/starter/private/my-app.livecodescript', 'starter/private/my-app.livecodescript'),
    ('tools/remote/sample/starter/site/remote.lc', 'starter/site/remote.lc'),
    ('tools/remote/sample/starter/site/index.html', 'starter/site/index.html'),
    ('tools/remote/sample/starter/site/.htaccess', 'starter/site/.htaccess'),
    ('tools/remote/sample/starter/site/beyond-remote.js', 'starter/site/beyond-remote.js'),
    # the showcase: a members' club with accounts, two-step sign-in,
    # mailed codes, roles and Pro paid for at Stripe ("deploy --app members")
    ('tools/remote/sample/members/README.md', 'members/README.md'),
    ('tools/remote/sample/members/private/members-app.livecodescript', 'members/private/members-app.livecodescript'),
    ('tools/remote/sample/members/site/remote.lc', 'members/site/remote.lc'),
    ('tools/remote/sample/members/site/payment-hook.lc', 'members/site/payment-hook.lc'),
    ('tools/remote/sample/members/site/index.html', 'members/site/index.html'),
    ('tools/remote/sample/members/site/.htaccess', 'members/site/.htaccess'),
    ('tools/remote/sample/members/site/beyond-remote.js', 'members/site/beyond-remote.js'),
    # the web client for a project of one's own: the script for a page,
    # the same as a module, their types, and what a bundler reads
    ('tools/remote/client/beyond-remote.js', 'web-client/beyond-remote.js'),
    ('tools/remote/client/beyond-remote.mjs', 'web-client/beyond-remote.mjs'),
    ('tools/remote/client/beyond-remote.d.ts', 'web-client/beyond-remote.d.ts'),
    ('tools/remote/client/beyond-remote.d.mts', 'web-client/beyond-remote.d.mts'),
    ('tools/remote/client/package.json', 'web-client/package.json'),
    ('tools/remote/client/README.md', 'web-client/README.md'),
    ('tools/remote/client/LICENSE', 'web-client/LICENSE'),
    # the screen player for a web page, and its look
    ('tools/remote/client/beyond-screens.js', 'web-client/beyond-screens.js'),
    ('tools/remote/client/beyond-screens.css', 'web-client/beyond-screens.css'),
    # the client for Python programs
    ('tools/remote/python-client/beyond_remote.py', 'python-client/beyond_remote.py'),
    ('tools/remote/python-client/README.md', 'python-client/README.md'),
    ('tools/remote/python-client/LICENSE', 'python-client/LICENSE'),
)


def kit_files():
    """(source in the checkout, place in the kit) of every file of the kit
    that "pack" writes: the sample deployment and what pack adds to it.
    The IDE's package carries the same files in its Toolset/remote-kit
    (tools/oxt/package.py, REMOTE_KIT), where File > Deploy to Server
    (Experimental)... opens the Deploy window of the kit's ide folder."""
    return SAMPLE + PACK_EXTRAS


# The application "new" writes, as it is in a checkout and in the kit.
STARTER = ('private/my-app.livecodescript', 'site/remote.lc', 'site/index.html', 'site/.htaccess', 'site/beyond-remote.js')
# One date for every file of the zip, so that the same sources give the
# same bytes (the day the kit was first packed).
PACK_DATE = (2026, 12, 11, 0, 0, 0)


def pack(out, repo=REPO):
    """Write the kit as one zip (see the docstring). Returns the names in
    it."""
    import tempfile
    import zipfile
    if os.path.exists(out):
        raise KitError('%s exists' % out)
    work = tempfile.mkdtemp(prefix='beyond-remote-kit-')
    try:
        kit = make(os.path.join(work, 'kit'), repo)
        for source, place in PACK_EXTRAS:
            src = os.path.join(repo, *source.split('/'))
            if not os.path.isfile(src):
                raise KitError('missing %s' % source)
            dst = os.path.join(kit, *place.split('/'))
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            shutil.copyfile(src, dst)
        errors, _ = check(kit)
        if errors:
            raise KitError('the kit does not pass its own check: ' + '; '.join(errors))
        names = sorted(os.path.relpath(path, kit).replace(os.sep, '/')
                       for path, _ in _files(kit))
        os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
        with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as z:
            # the state folder, empty: a zip has no folder without an entry
            info = zipfile.ZipInfo('beyond-remote-kit/' + STATE + '/', PACK_DATE)
            info.external_attr = (0o40700 << 16) | 0x10
            z.writestr(info, b'')
            for name in names:
                info = zipfile.ZipInfo('beyond-remote-kit/' + name, PACK_DATE)
                info.compress_type = zipfile.ZIP_DEFLATED
                info.external_attr = 0o100644 << 16
                with open(os.path.join(kit, *name.split('/')), 'rb') as f:
                    z.writestr(info, f.read())
        return names
    finally:
        shutil.rmtree(work, ignore_errors=True)


# The web client as an ES module: beyond-remote.js as it is, with a
# module's exports after it. The file is kept in the checkout, made by
# "module" and held to the script by a test, so that it can be taken
# from there as the script can.
WEB_CLIENT = 'tools/remote/client/beyond-remote.js'
WEB_MODULE = 'tools/remote/client/beyond-remote.mjs'
_MODULE_HEAD = """// beyond-remote.mjs: beyond-remote.js as an ES module.
//
//   import { connect } from './beyond-remote.mjs';
//
// Made from beyond-remote.js by "remote_kit.py module": change that file
// and make this one again. SPDX-License-Identifier: MIT (the LICENSE
// file beside it).
const module = { exports: {} };
"""


def web_module(script):
    """The text of beyond-remote.mjs for the text of beyond-remote.js:
    the script whole, which hands what it has to the "module" declared
    before it, and an export for each name of that."""
    found = re.search(r'\n  var api = \{([^{}]*)\};\n  if \(typeof module === \'object\' && module\.exports\) '
                      r'module\.exports = api;\n', script)
    if not found:
        raise KitError('beyond-remote.js does not end as it did: no "var api = {...}" handed to module.exports')
    names = [pair.split(':')[0].strip() for pair in found.group(1).split(',')]
    if not names or [n for n in names if not re.match(r'^[A-Za-z][A-Za-z0-9]*\Z', n)]:
        raise KitError('beyond-remote.js: the names of its api could not be read: %r' % names)
    if re.search(r'^\s*(import|export)\b', script, re.M):
        raise KitError('beyond-remote.js has a line that begins with import or export')
    out = [_MODULE_HEAD, script if script.endswith('\n') else script + '\n', 'const api = module.exports;\n']
    out += ['export const %s = api.%s;\n' % (name, name) for name in names]
    out.append('export default api;\n')
    return ''.join(out)


def write_web_module(repo=REPO, check_only=False):
    """Makes beyond-remote.mjs from beyond-remote.js in a checkout, or
    with check_only says whether it is what would be made. Returns True
    when the file is (now) as it should be."""
    # (both read with their line ends as "\n": a checkout on Windows
    # may have them otherwise, and the two files alike)
    with open(os.path.join(repo, *WEB_CLIENT.split('/')), encoding='utf-8') as f:
        text = web_module(f.read())
    path = os.path.join(repo, *WEB_MODULE.split('/'))
    try:
        with open(path, encoding='utf-8') as f:
            same = f.read() == text
    except OSError:
        same = False
    if same or check_only:
        return same
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write(text)
    return True


# The line that marks a script as one that stays on the server (in two
# halves: this file is given out with the kit and marks nothing).
SERVER_ONLY = '-- beyond-remote: ' + 'server-only'
# What a site folder may not hold: a script the server would hand out as
# text, a stack, or what an editor leaves behind.
SCRIPT_SUFFIXES = ('.livecodescript', '.oxtscript', '.livecode', '.oxtstack', '.rev', '.mc', '.stk', '.irev')
LEFTOVER_SUFFIXES = ('~', '.bak', '.orig', '.swp', '.swo', '.tmp', '.old', '.save')
# The kit's own files in a deployment, refreshed by deploy: (source, place)
LIBRARIES = (
    ('tools/remote/server/beyond-remote-server.livecodescript', 'private/beyond-remote-server.livecodescript'),
    ('extensions/script-libraries/jsoncodec/jsoncodec.livecodescript', 'private/jsoncodec.livecodescript'),
    ('tools/remote/client/beyond-remote.js', 'site/beyond-remote.js'),
    ('tools/remote/client/LICENSE', 'site/beyond-remote.LICENSE.txt'),
    # the screen player for a web page, where a site has it (in the packed
    # kit it is in web-client, as the rest of the web client)
    ('tools/remote/client/beyond-screens.js', 'site/beyond-screens.js'),
    ('tools/remote/client/beyond-screens.css', 'site/beyond-screens.css'),
    ('extensions/script-libraries/remoteclient/remoteclient.livecodescript', 'client/beyond-remote-client.livecodescript'),
    ('extensions/script-libraries/jsoncodec/jsoncodec.livecodescript', 'client/jsoncodec.livecodescript'),
    # the screen player: the same open stack for every application
    ('tools/remote/player/remote-player.livecodescript', 'client/beyond-remote-player.livecodescript'),
    ('tools/remote/webserver/apache-site.conf', 'webserver/apache-site.conf'),
    ('tools/remote/webserver/nginx-site.conf', 'webserver/nginx-site.conf'),
    ('tools/remote/webserver/caddy-site.conf', 'webserver/caddy-site.conf'),
    ('tools/remote/webserver/iis-web.config', 'webserver/iis-web.config'),
    ('tools/remote/webserver/Dockerfile', 'webserver/Dockerfile'),
)
# Where a library of LIBRARIES is in the packed kit, when that is not
# where it goes in a deployment
PACKED_PLACES = {
    'site/beyond-screens.js': 'web-client/beyond-screens.js',
    'site/beyond-screens.css': 'web-client/beyond-screens.css',
}
# A line of a private script this long, found word for word in a file that
# is given out, is reported as copied.
COPIED_LINE = 28
# Where a deployment keeps its extensions and its secrets (the server
# library's remoteUseExtension and remoteSecret look there).
EXTENSIONS = 'private/extensions'
SECRETS = 'private/remote-secrets.txt'
SECRETS_NAME = 'remote-secrets.txt'
# The native libraries a server can load: an extension's code folders
# are named <processor>-<platform>, and these are the platforms
# OXT-Beyond Server runs on.
SERVER_PLATFORMS = ('linux', 'mac', 'win32')
# The extensions the server library loads by itself, and what in a
# script says it will: (extension, what it is for, patterns)
NEEDED_EXTENSIONS = (
    ('org.openxtalk.library.sodium', 'the passwordScheme "argon2id"',
     (re.compile(r'remoteSetOption\s+"passwordScheme"\s*,\s*"argon2id"', re.I),)),
    ('org.openxtalk.library.curl', 'remoteFetch and the mailServer option',
     (re.compile(r'\bremoteFetch\s*\(', re.I), re.compile(r'remoteSetOption\s+"mailServer"', re.I))),
)
_EXTENSION_NAME = re.compile(r'^[A-Za-z0-9][A-Za-z0-9._-]{0,99}\Z')
_SECRET_NAME = re.compile(r'^[a-z][a-z0-9._-]{0,63}\Z')
_USES_EXTENSION = re.compile(r'^\s*remoteUseExtension\s+"([^"]*)"', re.I | re.M)


def _files(top):
    """Every file under top as (path, name relative to top with /)."""
    found = []
    for where, folders, names in os.walk(top):
        folders.sort()
        for name in sorted(names):
            path = os.path.join(where, name)
            found.append((path, os.path.relpath(path, top).replace(os.sep, '/')))
    return found


def _text(path, limit=8 * 1024 * 1024):
    try:
        with open(path, 'rb') as f:
            return f.read(limit).decode('utf-8', 'replace')
    except OSError:
        return ''


# where the engine's code in a page begins: <?lc, <?rev or <?livecode,
# as it reads them (engine/src/scriptpt.cpp), letters as written
_OPEN_TAG = re.compile(rb'<\?(?:rev|lc|livecode)')


def page_outside(data):
    """What a page (its bytes) sends with every answer besides what its
    code puts out, as (before, after): the bytes before its first <?lc,
    and those after its last ?>. The engine leaves out one LF right after
    a ?> (and a CR after that LF), but not a CR LF: a page saved with
    Windows line ends that ends in ?> and a line end sends that CR LF
    after every answer, and a byte-order mark before <?lc goes out ahead
    of the headers the page sets."""
    first = _OPEN_TAG.search(data)
    if first is None:
        return data, b''
    before = data[:first.start()]
    last = data.rfind(b'?>')
    if last < first.start():
        return before, b''
    after = data[last + 2:]
    if after.startswith(b'\n'):
        after = after[2:] if after[1:2] == b'\r' else after[1:]
    return before, after


def _bytes_said(data):
    """A few bytes put in words for a warning."""
    if data == b'\xef\xbb\xbf':
        return 'a byte-order mark (saved as "UTF-8 with BOM")'
    if data == b'\r\n':
        return 'a Windows line end (CR LF)'
    if not data.strip():
        return '%d byte%s of spaces or line ends' % (len(data), '' if len(data) == 1 else 's')
    shown = data[:24].decode('utf-8', 'replace')
    return '%d byte%s (%r%s)' % (len(data), '' if len(data) == 1 else 's', shown, '...' if len(data) > 24 else '')


def is_server_only(text):
    """The mark is a line of its own, as the Standalone Builder reads it."""
    return any(line.strip() == SERVER_ONLY for line in text.replace('\r', '\n').split('\n'))


def _telling_lines(text):
    """The lines of a private script that would give it away elsewhere:
    code, not comments, long enough not to be anybody's line."""
    lines = set()
    for line in text.replace('\r', '\n').split('\n'):
        line = ' '.join(line.split())
        if len(line) < COPIED_LINE or line.startswith(('--', '#', '//', '/*', '*')):
            continue
        lines.add(line)
    return lines


def _handlers_without_return(script, names, kinds=('function', 'command', 'on')):
    """The handlers of script, among names, with no return statement in
    them (comments left out; names without regard to case). kinds: the
    words they may begin with."""
    wanted = dict((n.lower(), n) for n in names)
    found = []
    for m in re.finditer(r'(?ims)^[ \t]*(?:private[ \t]+)?(function|command|on)[ \t]+(\w+)\b[^\n]*\n(.*?)^[ \t]*end[ \t]+\2\b',
                         script):
        if m.group(2).lower() not in wanted or m.group(1).lower() not in kinds:
            continue
        body = re.sub(r'(?m)(--|#|//).*$', '', m.group(3))
        if not re.search(r'(?im)^[ \t]*(?:.*\bthen[ \t]+|else[ \t]+)?return\b', body):
            found.append(wanted[m.group(2).lower()])
    return found


def check(kit):
    """What is wrong with the deployment in kit, as (errors, warnings):
    lists of sentences. An error is something that would give a private
    script out, or stop the deployment from working; a warning is a
    protection that is missing."""
    errors, warnings = [], []
    site, private, client = (os.path.join(kit, name) for name in ('site', 'private', 'client'))
    if not os.path.isdir(site):
        return ['%s has no site folder' % kit], warnings
    if not os.path.isdir(private):
        return ['%s has no private folder beside site' % kit], warnings

    real_site = os.path.realpath(site)
    real_private = os.path.realpath(private)
    if (real_private + os.sep).startswith(real_site + os.sep) or real_private == real_site:
        errors.append('private is inside the site folder: the web server would hand its scripts out')

    # what the private scripts say, to look for it where it must not be
    telling = {}
    private_scripts = []
    for path, name in _files(private):
        if name.startswith(('state/', 'extensions/')):
            continue        # (an extension is published code, as the kit's own is)
        if os.path.basename(name) in ('beyond-remote-server.livecodescript', 'jsoncodec.livecodescript'):
            continue        # the kit's own, which anyone may read
        if name.lower().endswith(SCRIPT_SUFFIXES + ('.lc',)):
            text = _text(path)
            private_scripts.append((name, text))
            for line in _telling_lines(text):
                telling.setdefault(line, name)
    for name, text in private_scripts:
        if not is_server_only(text):
            warnings.append('private/%s is not marked "%s": the Standalone Builder would not refuse to build it '
                            'into a standalone' % (name, SERVER_ONLY))

    given_out = [(path, 'site/' + name) for path, name in _files(site)]
    if os.path.isdir(client):
        given_out += [(path, 'client/' + name) for path, name in _files(client)]
    # a folder that is a link is not walked into (os.walk), so its files
    # are not in the lists above; a web server would follow it. One that
    # leads out of the site folder, to private/ say, is refused
    for where, folders, names in os.walk(site):
        for folder in sorted(folders):
            path = os.path.join(where, folder)
            if os.path.islink(path):
                target = os.path.realpath(path)
                if not (target + os.sep).startswith(real_site + os.sep):
                    errors.append('site/%s is a link to the folder %s, outside the site folder'
                                  % (os.path.relpath(path, site).replace(os.sep, '/'), target))
    pages = []
    for path, name in given_out:
        lower = name.lower()
        base = os.path.basename(lower)
        if os.path.islink(path):
            target = os.path.realpath(path)
            if not (target + os.sep).startswith(real_site + os.sep) and name.startswith('site/'):
                errors.append('%s is a link to %s, outside the site folder' % (name, target))
                continue
        if name.startswith('site/'):
            if lower.endswith(SCRIPT_SUFFIXES):
                errors.append('%s is a script or a stack in the site folder: it belongs in private' % name)
            elif lower.endswith(LEFTOVER_SUFFIXES) or (base.startswith('.') and base not in ('.htaccess', '.well-known')):
                errors.append('%s looks like a file an editor or a tool left behind: a web server may hand it out '
                              'as text' % name)
            if lower.endswith('.lc'):
                pages.append((path, name))
        text = _text(path)
        if is_server_only(text):
            errors.append('%s is marked "%s" and is where clients can get it' % (name, SERVER_ONLY))
            continue
        if base in ('beyond-remote.js', 'beyond-screens.js', 'beyond-remote-client.livecodescript', 'jsoncodec.livecodescript'):
            continue
        copied = [line for line in _telling_lines(text) if line in telling]
        if copied:
            errors.append('%s holds %d line%s of private/%s word for word, the first: %s'
                          % (name, len(copied), '' if len(copied) == 1 else 's', telling[copied[0]], sorted(copied)[0][:80]))

    # each page that serves calls names an application script in private
    serving = 0
    all_exposed, all_hooked = {}, {}
    for path, name in pages:
        text = _text(path)
        if 'remoteServe' not in text:
            continue
        serving += 1
        # what goes out with every answer: before the code, ahead of the
        # headers the page sets (the status, the session's cookie), which
        # are then lost; after it, at the end of every answer, a file a
        # link gives out included
        try:
            with open(path, 'rb') as f:
                before, after = page_outside(f.read())
        except OSError:
            before, after = b'', b''
        if before:
            errors.append('%s sends %s before its first <?lc, ahead of every answer: the headers the page sets '
                          '(its status, its sign-in cookie) are lost. Start the page with <?lc'
                          % (name, _bytes_said(before)))
        if after:
            warnings.append('%s sends %s after its last ?>, at the end of every answer and of every file a link '
                            'gives out: end the page with ?> and nothing after it' % (name, _bytes_said(after)))
        named = [line.split('"')[1] for line in text.split('\n')
                 if line.strip().startswith(('remoteApp ', 'start using stack ')) and line.count('"') >= 2]
        for target in named:
            there = os.path.realpath(os.path.join(os.path.dirname(path), *target.split('/')))
            if not os.path.isfile(there):
                errors.append('%s names %s, which is not there' % (name, target))
            elif (there + os.sep).startswith(real_site + os.sep):
                errors.append('%s loads %s from inside the site folder' % (name, target))
        # an exposed handler that never says "return" answers with
        # whatever the engine's "the result" last held, which can be
        # something of another handler's that was never meant to go out
        exposed = []
        for line in text.split('\n'):
            if line.strip().startswith('remoteExpose ') and line.count('"') >= 2:
                exposed += [x.strip() for x in re.split(r'[,\s]+', line.split('"')[1]) if x.strip()]
        # a webhook's page (remoteServeHook): its handler and its secrets
        hooked, wanted = [], []
        for line in text.split('\n'):
            if line.strip().startswith('remoteServeHook ') and line.count('"') >= 2:
                hooked.append(line.split('"')[1].strip())
                if line.count('"') >= 4:
                    wanted += [x.strip().lower() for x in line.split('"')[3].split(',') if x.strip()]
        for handler in exposed:
            all_exposed.setdefault(handler.lower(), (name, handler))
        for handler in hooked:
            all_hooked.setdefault(handler.lower(), (name, handler))
        for target in named:
            there = os.path.realpath(os.path.join(os.path.dirname(path), *target.split('/')))
            if not os.path.isfile(there) or os.path.basename(there) in (
                    'beyond-remote-server.livecodescript', 'jsoncodec.livecodescript'):
                continue
            for handler in _handlers_without_return(_text(there), exposed):
                warnings.append('%s exposes %s, which never says "return": a client is answered with whatever '
                                'the engine\'s result held last' % (name, handler))
            # (a command's result is not a webhook's answer; a function's is)
            for handler in _handlers_without_return(_text(there), hooked, ('function',)):
                warnings.append('%s runs the function %s for a webhook, which never says "return": the service is '
                                'answered with whatever the engine\'s result held last' % (name, handler))
        if wanted:
            kept = secret_names(kit)
            for secret in sorted(set(wanted)):
                if secret not in kept:
                    warnings.append('%s signs with the secret %s, which %s does not have: on the server, '
                                    '"remote_kit.py secret --kit ... --name %s" keeps it' % (name, secret, SECRETS, secret))
        if 'allowAppInDocumentRoot' in text:
            warnings.append('%s sets allowAppInDocumentRoot: the library will not refuse an application script '
                            'the web server can hand out' % name)
    # a handler that a webhook's page runs must not be a call as well:
    # what the signature keeps out would come in by the other page
    for key in sorted(set(all_exposed) & set(all_hooked)):
        errors.append('%s exposes %s, which %s runs for a webhook: a client could send it an event that nobody signed'
                      % (all_exposed[key][0], all_exposed[key][1], all_hooked[key][0]))
    if not serving:
        errors.append('no page of the site calls remoteServe: there is nothing for a client to call')

    if not os.path.isfile(os.path.join(site, '.htaccess')):
        warnings.append('site/.htaccess is missing: with Apache, nothing stops a script that lands in the site '
                        'folder from being handed out')
    state = os.path.join(kit, *STATE.split('/'))
    if not os.path.isdir(state):
        warnings.append('%s is missing: the library keeps its counts, sessions and sign-in tokens there' % STATE)
    elif os.name != 'nt' and os.stat(state).st_mode & 0o077:
        errors.append('%s can be read by other users of the server (mode %o): chmod 700 it and give it to the '
                      'web server\'s user' % (STATE, os.stat(state).st_mode & 0o777))
    seen = _open_to_all(private, state)
    if seen:
        warnings.append(_OPEN_TO_ALL % (seen[0], ' and %d more' % (len(seen) - 1) if len(seen) > 1 else ''))
    _check_extensions(kit, private_scripts, pages, errors, warnings)
    _check_secrets(kit, given_out, errors)
    return errors, warnings


def extension_kind(folder):
    """'lcb' for a folder with a compiled module, 'lcs' for one with one
    script library and no module, None for anything else."""
    if os.path.isfile(os.path.join(folder, 'module.lcm')):
        return 'lcb'
    try:
        scripts = [n for n in os.listdir(folder) if n.lower().endswith('.livecodescript')]
    except OSError:
        return None
    return 'lcs' if len(scripts) == 1 else None


def _server_platforms(folder):
    """The names of folder's code folders a server can load from."""
    code = os.path.join(folder, 'code')
    if not os.path.isdir(code):
        return None
    return sorted(n for n in os.listdir(code)
                  if os.path.isdir(os.path.join(code, n)) and n.rsplit('-', 1)[-1] in SERVER_PLATFORMS
                  and any(not f.startswith('.') for f in os.listdir(os.path.join(code, n))))


def _check_extensions(kit, private_scripts, pages, errors, warnings):
    """The extensions a deployment carries, and those its scripts ask for."""
    top = os.path.join(kit, *EXTENSIONS.split('/'))
    carried = set()
    if os.path.isdir(top):
        for name in sorted(os.listdir(top)):
            folder = os.path.join(top, name)
            if not os.path.isdir(folder):
                continue
            if not _EXTENSION_NAME.match(name) or '..' in name:
                errors.append('%s/%s is not a name remoteUseExtension takes' % (EXTENSIONS, name))
                continue
            if extension_kind(folder) is None:
                errors.append('%s/%s has neither a module.lcm nor one script library: remoteUseExtension would '
                              'refuse it' % (EXTENSIONS, name))
                continue
            carried.add(name.lower())
            if _server_platforms(folder) == []:
                warnings.append('%s/%s has a code folder with no library for Linux, macOS or Windows: it cannot '
                                'be loaded on a server' % (EXTENSIONS, name))
    texts = list(private_scripts) + [(name, _text(path)) for path, name in pages]
    asked = {}
    for name, text in texts:
        where = name if name.startswith('site/') else 'private/' + name
        # (what a comment says of an extension asks for none)
        text = '\n'.join(line for line in text.split('\n') if not line.strip().startswith(('--', '#', '//')))
        for wanted in _USES_EXTENSION.findall(text):
            asked.setdefault(wanted, where)
        for extension, what, patterns in NEEDED_EXTENSIONS:
            if any(p.search(text) for p in patterns):
                asked.setdefault(extension, '%s (%s)' % (where, what))
    for wanted in sorted(asked):
        if wanted.lower() not in carried:
            errors.append('%s needs the extension %s, which the deployment does not carry: add it with '
                          '"remote_kit.py extension --kit ... --from" its folder' % (asked[wanted], wanted))


def read_secrets(path):
    """The secrets of a secrets file as {name: value}, read as the server
    library reads it."""
    secrets = {}
    with open(path, 'rb') as f:
        text = f.read().decode('utf-8', 'replace')
    for line in text.replace('\r\n', '\n').replace('\r', '\n').split('\n'):
        line = line.strip()
        if not line or line.startswith('#') or '=' not in line[1:]:
            continue
        name, value = line.split('=', 1)
        name = name.strip().lower()
        if _SECRET_NAME.match(name):
            secrets[name] = value.strip()
    return secrets


def _check_secrets(kit, given_out, errors):
    """A secrets file that others can read, or where clients can get it;
    a secret's value in a file that is given out."""
    for path, name in given_out:
        if os.path.basename(name).lower() == SECRETS_NAME:
            errors.append('%s is a secrets file where clients can get it: it belongs in private' % name)
    path = os.path.join(kit, *SECRETS.split('/'))
    if not os.path.isfile(path):
        return
    if os.name != 'nt' and os.stat(path).st_mode & 0o077:
        errors.append('%s can be read by other users of the server (mode %o): chmod 600 it and give it to the '
                      'web server\'s user' % (SECRETS, os.stat(path).st_mode & 0o777))
    secrets = dict((n, v) for n, v in read_secrets(path).items() if len(v) >= 8)
    if not secrets:
        return
    for where, name in given_out:
        try:
            with open(where, 'rb') as f:
                data = f.read(8 * 1024 * 1024)
        except OSError:
            continue
        for secret in sorted(secrets):
            if secrets[secret].encode('utf-8') in data:
                # (the name, never the value: this is printed)
                errors.append('%s holds the value of the secret "%s": anyone can read it there' % (name, secret))


def add_extension(kit, folder):
    """Carries the extension in folder (a folder of an installed
    OXT-Beyond's Extensions) into the deployment in kit, under the
    folder's own name: its module or script library, its manifest, its
    licences and its native libraries for the platforms a server runs
    on. One of the name that is there is replaced. Returns (name,
    platforms): platforms is None for an extension with no native
    library."""
    folder = os.path.abspath(folder)
    name = os.path.basename(folder.rstrip('/\\'))
    if not os.path.isdir(folder):
        raise KitError('no folder %s' % folder)
    if not _EXTENSION_NAME.match(name) or '..' in name:
        raise KitError('an extension\'s folder is named with letters, digits, ".", "_" and "-": %s' % name)
    kind = extension_kind(folder)
    if kind is None:
        raise KitError('%s is no extension: it has neither a module.lcm nor one script library' % folder)
    if not os.path.isdir(os.path.join(kit, 'private')):
        raise KitError('%s has no private folder' % kit)
    platforms = _server_platforms(folder)
    if platforms == []:
        raise KitError('%s has native libraries, but none for Linux, macOS or Windows' % folder)
    dst = os.path.join(kit, *EXTENSIONS.split('/'), name)
    if os.path.realpath(dst) == os.path.realpath(folder):
        raise KitError('%s is the deployment\'s own copy' % folder)
    if os.path.exists(dst):
        shutil.rmtree(dst)
    os.makedirs(dst)
    for item in sorted(os.listdir(folder)):
        src = os.path.join(folder, item)
        lower = item.lower()
        if os.path.islink(src):
            continue
        if os.path.isfile(src) and (lower in ('module.lcm', 'manifest.xml') or lower.startswith(('license', 'licence', 'notice', 'third-party'))
                                    or (kind == 'lcs' and lower.endswith('.livecodescript'))):
            shutil.copyfile(src, os.path.join(dst, item))
        elif os.path.isdir(src) and lower in ('licenses', 'licences'):
            shutil.copytree(src, os.path.join(dst, item))
    for platform in platforms or ():
        shutil.copytree(os.path.join(folder, 'code', platform), os.path.join(dst, 'code', platform))
    return name, platforms


def secret_names(kit):
    path = os.path.join(kit, *SECRETS.split('/'))
    return sorted(read_secrets(path)) if os.path.isfile(path) else []


def set_secret(kit, name, value=None):
    """Keeps value as the secret name of the deployment in kit, in a file
    for its owner alone; None removes it. Returns True when the file
    changed."""
    name = (name or '').strip().lower()
    if not _SECRET_NAME.match(name):
        raise KitError('a secret\'s name is letters, digits, ".", "_" and "-", and starts with a letter: %s' % name)
    private = os.path.join(kit, 'private')
    if not os.path.isdir(private):
        raise KitError('%s has no private folder' % kit)
    if value is not None:
        value = value.strip('\r\n').strip()
        if not value:
            raise KitError('the value is empty')
        if re.search(r'[\x00-\x1f\x7f]', value):
            raise KitError('a secret is one line of text')
    path = os.path.join(kit, *SECRETS.split('/'))
    if os.path.islink(path):
        # (a release's link to the secrets every release shares: they
        # are written there, and the link stays)
        path = os.path.realpath(path)
    lines = []
    if os.path.isfile(path):
        with open(path, 'rb') as f:
            lines = f.read().decode('utf-8', 'replace').replace('\r\n', '\n').replace('\r', '\n').split('\n')
        while lines and not lines[-1].strip():
            lines.pop()
    else:
        lines = ['# The secrets of this deployment (remoteSecret reads them). A name and a',
                 '# value on a line. Keep the file for the web server\'s user alone, and',
                 '# out of version control.']
    kept, found = [], False
    for line in lines:
        stripped = line.strip()
        if stripped and not stripped.startswith('#') and '=' in stripped[1:] \
                and stripped.split('=', 1)[0].strip().lower() == name:
            found = True
            continue
        kept.append(line)
    if value is None and not found:
        return False
    if value is not None:
        kept.append('%s = %s' % (name, value))
    data = ('\n'.join(kept) + '\n').encode('utf-8')
    # written beside its place and moved into it, for its owner alone
    # from its first byte
    temp = path + '.new'
    if os.path.exists(temp):
        os.remove(temp)
    fd = os.open(temp, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
    try:
        os.write(fd, data)
    finally:
        os.close(fd)
    os.replace(temp, path)
    if os.name != 'nt':
        os.chmod(path, 0o600)
    return True


_OPEN_TO_ALL = ('private/ can be read by every user of this computer (%s%s), and its state folder is another '
                'account\'s: give private/ to the web server\'s user too (chown -R) and then "chmod -R go-rwx private"')


def _open_to_all(private, state, euid=None):
    """The files under private (state aside) that every user of this
    computer can read, where the deployment serves under another
    account: its state folder is then another user's than the one who
    asks (euid; the caller's until given). A kit is written so that it
    can be copied, its scripts readable, and on a computer of one's own
    that is how they stay; on a server with a web server's user, and so
    with other accounts, the scripts are for that user and nobody else.
    Nothing on Windows, where a folder's access list says who reads a
    file."""
    if os.name == 'nt':
        return []
    if euid is None:
        euid = os.geteuid()
    try:
        if not os.path.isdir(state) or os.stat(state).st_uid == euid or not os.stat(private).st_mode & 0o005:
            return []
    except OSError:
        return []
    seen = []
    for where, folders, names in os.walk(private):
        if os.path.realpath(where) == os.path.realpath(private) and 'state' in folders:
            folders.remove('state')
        folders.sort()
        for name in sorted(names):
            path = os.path.join(where, name)
            try:
                if not os.path.islink(path) and os.stat(path).st_mode & 0o004:
                    seen.append(os.path.relpath(path, private).replace(os.sep, '/'))
            except OSError:
                pass
    return seen


def _kit_file(repo, source, place):
    """A file of the kit: source in a checkout, or place beside this tool
    in the packed kit (which holds every library where "make" puts it)."""
    src = os.path.join(repo, *source.split('/'))
    if os.path.isfile(src):
        return src
    packed = os.path.join(HERE, *PACKED_PLACES.get(place, place).split('/'))
    if os.path.isfile(packed) and os.path.isfile(os.path.join(HERE, 'private', 'beyond-remote-server.livecodescript')):
        return packed
    raise KitError('missing %s' % source)


def new(out, name=None, repo=REPO):
    """Writes a small application of your own to start from into out
    (which must not exist or be empty): site/ and private/, shaped as
    "deploy --app" takes them. name, when given, names the application:
    its script, its script's file and its page's title. Returns the
    script's path."""
    words = re.findall(r'[A-Za-z0-9]+', name or '')
    if name is not None and not re.match(r'^[A-Za-z][A-Za-z0-9 ]{0,39}\Z', name):
        raise KitError('a name is a few words of letters and digits that start with a letter: %s' % name)
    if os.path.exists(out) and (not os.path.isdir(out) or os.listdir(out)):
        raise KitError('%s is not empty' % out)
    slug = '-'.join(w.lower() for w in words) if words else 'my'
    script = (''.join(w[0].upper() + w[1:] for w in words) if words else 'My') + 'App'
    title = ' '.join(words) if words else 'My application'
    for place in STARTER:
        src = os.path.join(repo, 'tools', 'remote', 'sample', 'starter', *place.split('/'))
        if not os.path.isfile(src):
            src = os.path.join(HERE, 'starter', *place.split('/'))
        if not os.path.isfile(src):
            raise KitError('missing the starter application (%s)' % place)
        with open(src, encoding='utf-8') as f:
            text = f.read()
        text = text.replace('my-app.livecodescript', slug + '-app.livecodescript').replace('script "MyApp"', 'script "%s"' % script)
        text = text.replace('My application', title)
        dst = os.path.join(out, *place.replace('my-app', slug + '-app').split('/'))
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        with open(dst, 'w', encoding='utf-8', newline='\n') as f:
            f.write(text)
    return os.path.join(out, 'private', slug + '-app.livecodescript')


def deploy(app, out, repo=REPO, site_path=None, engine_path=None, extensions=()):
    """Lays the application in app (its own site/ and private/, and
    client/ if it has one) out in out as a deployment: its files, the
    kit's libraries as this checkout has them, the extensions whose
    folders are given, an empty state folder for the server's user
    alone, and web server settings with the paths filled in. Then
    checks it; returns (errors, warnings). Nothing is left in out when
    there are errors."""
    for name in ('site', 'private'):
        if not os.path.isdir(os.path.join(app, name)):
            raise KitError('%s has no %s folder' % (app, name))
    if os.path.exists(out) and os.listdir(out):
        raise KitError('%s is not empty' % out)
    inside = os.path.realpath(out) + os.sep
    if inside.startswith(os.path.realpath(app) + os.sep):
        raise KitError('%s is inside %s' % (out, app))
    made = not os.path.exists(out)
    for name in ('site', 'private', 'client'):
        src = os.path.join(app, name)
        if os.path.isdir(src):
            # the state of a deployment that ran (counts, sessions,
            # sign-in tokens) is not the application's, and is never
            # copied; nor are secrets, which are a deployment's own and
            # are written into it ("secret")
            shutil.copytree(src, os.path.join(out, name), symlinks=True,
                            ignore=(lambda where, names: ['state', SECRETS_NAME] if os.path.realpath(where) == os.path.realpath(src)
                                    else []) if name == 'private' else None)
    for folder in extensions:
        add_extension(out, folder)
    for source, place in LIBRARIES:
        src = _kit_file(repo, source, place)
        dst = os.path.join(out, *place.split('/'))
        # a client is refreshed where the application has one: a site
        # with no JavaScript client is given none, nor its licence, and
        # one with no web screen player is given none
        if place.startswith('site/') and not os.path.isfile(os.path.join(
                out, 'site', 'beyond-remote.js' if place == 'site/beyond-remote.LICENSE.txt' else place[len('site/'):])):
            continue
        if place.startswith('client/') and not os.path.isfile(dst):
            continue
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copyfile(src, dst)
    state = os.path.join(out, *STATE.split('/'))
    os.makedirs(state, exist_ok=True)
    os.chmod(state, 0o700)
    for name in ('apache-site.conf', 'nginx-site.conf', 'caddy-site.conf', 'iis-web.config'):
        conf = os.path.join(out, 'webserver', name)
        with open(conf, encoding='utf-8') as f:
            text = f.read()
        text = text.replace('/srv/quotes/site', site_path or os.path.abspath(os.path.join(out, 'site')).replace(os.sep, '/'))
        if engine_path:
            text = text.replace('/opt/oxt-beyond-server', engine_path)
            # (IIS's names a Windows path, and only one is put there; a
            # web.config names no site folder, since it goes into it)
            if re.match(r'^[A-Za-z]:[\\/]', engine_path):
                text = text.replace('C:\\oxt-beyond-server', engine_path.replace('/', '\\').rstrip('\\'))
        with open(conf, 'w', encoding='utf-8') as f:
            f.write(text)
    errors, warnings = check(out)
    if os.path.isfile(os.path.join(app, *SECRETS.split('/'))):
        warnings.append('%s of the application was not copied: a deployment\'s secrets are written into it '
                        'with "remote_kit.py secret"' % SECRETS)
    if errors:
        if made:
            shutil.rmtree(out, ignore_errors=True)
        else:
            for name in os.listdir(out):
                path = os.path.join(out, name)
                shutil.rmtree(path, ignore_errors=True) if os.path.isdir(path) else os.remove(path)
    return errors, warnings


# Publishing with a way back. A folder that holds the releases of an
# application side by side, and serves the one current/ leads to:
#
#   TO/releases/20261216-021500/        a deployment, as "deploy" lays one out
#   TO/shared/private/state/            what every release keeps: stores,
#                                       users, files, databases, sessions
#   TO/shared/private/remote-secrets.txt    and the secrets
#   TO/current -> releases/20261216-021500
#
# A release's private/state and private/remote-secrets.txt are links
# into shared/, so what one release kept the next one has. The web
# server's document root is TO/current/site, and moving current from
# one release to another is one rename: each request is answered by
# the one release or the other, never by a mix of their files. The
# files go back; the data does not (what a newer release wrote stays,
# and remoteSqlMigrate refuses a database a later script migrated).
RELEASES = 'releases'
CURRENT = 'current'
SHARED_FOLDER = 'shared'
_RELEASE_NAME = re.compile(r'^([0-9]{8}-[0-9]{6})(?:-([1-9][0-9]{0,2}))?\Z')


def _release_key(name):
    found = _RELEASE_NAME.match(name)
    return (found.group(1), int(found.group(2) or 1))


def _publish_root(to, make):
    """Refuses a folder that "publish" did not make (an empty one too,
    unless make)."""
    if os.name == 'nt':
        raise KitError('publishing with a way back needs links between folders, which Windows gives few '
                       'accounts: on Windows, "deploy" to a new folder and point the web server at it')
    if os.path.lexists(to) and not os.path.isdir(to):
        raise KitError('%s is not a folder' % to)
    if os.path.isdir(to) and os.listdir(to):
        if not os.path.isdir(os.path.join(to, RELEASES)) or not os.path.isdir(os.path.join(to, SHARED_FOLDER, 'private')):
            raise KitError('%s is not a folder "publish" made (it has no %s/ and %s/private/): give a new or an empty '
                           'folder' % (to, RELEASES, SHARED_FOLDER))
        current = os.path.join(to, CURRENT)
        if os.path.lexists(current) and _current(to) is None:
            raise KitError('%s is not a link to one of %s/: it was changed by hand' % (current, RELEASES))
    elif not make:
        raise KitError('%s is not a folder "publish" made' % to)


def _current(to):
    """The name of the release current leads to, or None."""
    link = os.path.join(to, CURRENT)
    if not os.path.islink(link):
        return None
    parts = os.readlink(link).split('/')
    if len(parts) == 2 and parts[0] == RELEASES and _RELEASE_NAME.match(parts[1]) \
            and os.path.isdir(os.path.join(to, RELEASES, parts[1])):
        return parts[1]
    return None


def releases(to):
    """The releases in to, oldest first, and the name of the current one
    (None when current leads to none)."""
    _publish_root(to, False)
    folder = os.path.join(to, RELEASES)
    names = [name for name in os.listdir(folder)
             if _RELEASE_NAME.match(name) and os.path.isdir(os.path.join(folder, name)) and not os.path.islink(os.path.join(folder, name))]
    return sorted(names, key=_release_key), _current(to)


def _switch(to, name):
    """Leads current to the release name, in one rename: a link made
    beside it and moved onto it."""
    temp = os.path.join(to, '.%s.new' % CURRENT)
    if os.path.lexists(temp):
        os.remove(temp)
    os.symlink(RELEASES + '/' + name, temp)
    os.replace(temp, os.path.join(to, CURRENT))


def publish(app, to, repo=REPO, engine_path=None, extensions=(), keep=5, probe_url=None, now=None):
    """Lays the application in app out as a new release in to (see
    "Publishing with a way back" above), checks it, and makes it the
    current one. With probe_url, the page there is then looked at as
    "probe" does, and when anything is wrong current goes back to the
    release before and the new one is removed (so that no rollback ever
    leads to it). Of the releases, the keep newest are kept, and always
    the current one and the one before it. Returns (errors, warnings,
    release): release is the new one's name, None when it was not left
    current."""
    _publish_root(to, True)
    if keep < 2:
        raise KitError('--keep is 2 or more: the current release and the one before it')
    if probe_url is not None:
        parts = urllib.parse.urlsplit(probe_url)
        if parts.scheme not in ('http', 'https') or not parts.hostname:
            raise KitError('--probe is an http or https address: %s' % probe_url)
    shared_private = os.path.join(to, SHARED_FOLDER, 'private')
    state = os.path.join(to, SHARED_FOLDER, *STATE.split('/'))
    os.makedirs(os.path.join(to, RELEASES), exist_ok=True)
    os.makedirs(shared_private, exist_ok=True)
    if not os.path.isdir(state):
        os.makedirs(state)
        os.chmod(state, 0o700)
    stamp = time.strftime('%Y%m%d-%H%M%S', time.gmtime(now))
    name, count = stamp, 1
    while os.path.lexists(os.path.join(to, RELEASES, name)):
        count += 1
        name = '%s-%d' % (stamp, count)
    release = os.path.join(to, RELEASES, name)
    site_path = os.path.join(os.path.abspath(to), CURRENT, 'site').replace(os.sep, '/')
    errors, warnings = deploy(app, release, repo, site_path, engine_path, extensions)
    if errors:
        return errors, warnings, None
    # its state and its secrets: those every release shares (a link
    # with no file behind it yet is a deployment with no secrets)
    os.rmdir(os.path.join(release, *STATE.split('/')))
    inside = os.path.join(release, 'private')
    os.symlink(os.path.relpath(state, inside), os.path.join(release, *STATE.split('/')))
    os.symlink(os.path.relpath(os.path.join(shared_private, SECRETS_NAME), inside), os.path.join(release, *SECRETS.split('/')))
    errors, more = check(release)
    warnings += [line for line in more if line not in warnings]
    if errors:
        shutil.rmtree(release)
        return errors, warnings, None
    before = _current(to)
    _switch(to, name)
    if probe_url:
        # a page that cannot be reached at all (refused, timed out, a
        # certificate that is not good) is the worst answer of all: the
        # release goes back out for it as for any other
        try:
            wrong, more, notes = probe(probe_url, kit=release)
        except Exception as e:
            wrong = ['the probe could not finish: %s' % e]
        if wrong:
            if before:
                _switch(to, before)
                back = 'current leads to %s again' % before
            else:
                os.remove(os.path.join(to, CURRENT))
                back = 'current leads nowhere: there was no release before it'
            shutil.rmtree(release)
            return (['the release %s was made current and %s answered wrong, so %s and the release was removed'
                     % (name, probe_url, back)] + wrong), warnings, None
    names, current = releases(to)
    keepers = set(names[-keep:])
    if current in names:
        keepers.add(current)
        if names.index(current) > 0:
            keepers.add(names[names.index(current) - 1])
    for old in names:
        if old not in keepers:
            shutil.rmtree(os.path.join(to, RELEASES, old))
    return [], warnings, name


def rollback(to, release=None):
    """Leads current back to the release before it, or to the release
    named; it is checked as "check" does first. Returns (errors,
    warnings, release)."""
    names, current = releases(to)
    if release is None:
        if current is None:
            raise KitError('%s/%s leads to no release: name one with --release' % (to, CURRENT))
        older = [name for name in names if _release_key(name) < _release_key(current)]
        if not older:
            raise KitError('there is no release before %s' % current)
        release = older[-1]
    elif release not in names:
        raise KitError('%s has no release %s (remote_kit.py releases --to %s lists them)' % (to, release, to))
    errors, warnings = check(os.path.join(to, RELEASES, release))
    if errors:
        return errors, warnings, None
    _switch(to, release)
    return [], warnings, release


# What a path or a page's name may hold to be written into lc.cgi and
# .htaccess: letters, digits, dot, underscore, hyphen, slash. Anything
# else (a space, a quote, a dollar) is refused, not escaped: lc.cgi is a
# shell script, and a name is written into it as it is.
_SHARED_SAFE = re.compile(r'^[A-Za-z0-9._/-]+$')

SHARED_HTACCESS = """# Beyond Remote on a shared host. The .lc pages clients call are run by
# lc.cgi, which starts OXT-Beyond Server for them; nothing else in this
# folder is a program, and no script is kept here: the pages themselves
# and the private scripts are outside the web folder.
Options -Indexes
DirectoryIndex index.html
RewriteEngine On
RewriteBase %(base)s
%(rules)s
# Any other .lc file here is refused by a rule, not in the list at the
# end: Apache reads that list before it rewrites an address, so .lc in it
# would refuse the pages above as well.
RewriteRule \\.lc$ - [F,NC]
<Files "lc.cgi">
    Options +ExecCGI
    SetHandler cgi-script
</Files>
<FilesMatch "(?i)\\.(livecodescript|oxtscript|livecode|oxtstack|rev|mc|stk|irev)$">
    Require all denied
</FilesMatch>
"""

SHARED_CGI = """#!/bin/sh
# Beyond Remote on a shared host: .htaccess sends the addresses of the
# .lc pages here, and this starts OXT-Beyond Server for the page of
# that name and for no other file. The pages, the application scripts
# and the engine are all outside the web folder.
#
# Written by "remote_kit.py shared". Run it again when a page is added.
BASE='%(private)s'
ENGINE='%(engine)s'
uri=${REQUEST_URI%%%%\\?*}
case "$uri" in
%(cases)s
  *) printf 'Status: 404 Not Found\\r\\nContent-Type: text/plain\\r\\n\\r\\nNot found.\\n'; exit 0 ;;
esac
PATH_TRANSLATED=$BASE/site/$page
SCRIPT_FILENAME=$PATH_TRANSLATED
export PATH_TRANSLATED SCRIPT_FILENAME
# What is not in its place is said in a line, with no path in it: the
# host's own error page says nothing, and its error log is not always
# yours to read. "remote_kit.py probe" shows the line.
wrong() {
  printf 'Status: 500 Internal Server Error\r\nContent-Type: text/plain\r\nCache-Control: no-store\r\n\r\n'
  printf 'Beyond Remote, lc.cgi: %%s. SHARED-HOSTING.txt has the steps.\n' "$1"
  exit 0
}
# The engine by its name, or by the one a server zip had before it
PROGRAM=$ENGINE/oxt-beyond-server
[ -f "$PROGRAM" ] || PROGRAM=$ENGINE/livecode-community-server
[ -f "$PROGRAM" ] || wrong 'the engine is not in the folder lc.cgi was made for (step 1, or make the files again with the engine path the host has)'
[ -x "$PROGRAM" ] || wrong 'the engine is there and is not executable: give it mode 755 (step 1)'
[ -f "$PATH_TRANSLATED" ] || wrong 'the page is not in the folder outside the web folder that lc.cgi was made for (step 2, or make the files again with the private path the host has)'
[ -r "$PATH_TRANSLATED" ] || wrong 'the page outside the web folder cannot be read by the account the web server runs lc.cgi as (step 2)'
cd "${PATH_TRANSLATED%%/*}" || wrong 'the folder of the page outside the web folder cannot be entered (step 2)'
# The engine is started with its own words for the host's error log kept
# aside for a moment. A program the host cannot load says so before it
# writes anything, and it is the host's loader or this shell that says
# it: those words alone are answered here, with what to do.
start() {
  exec 3>&1
  said=$("$@" 2>&1 1>&3)
  rc=$?
  exec 3>&-
  if [ "$rc" -ne 0 ]; then
    case "$said" in
      *'not found (required by'*)
        wrong 'the C library of this host is older than the engine needs (see "GLIBC" in SHARED-HOSTING.txt)' ;;
      *'Exec format error'*|*'cannot execute binary file'*)
        wrong 'the engine is not a program this host can run: it wants the Linux zip of OXT-Beyond Server for its own kind of processor, x86-64 on most hosts (step 1)' ;;
      *'error while loading shared libraries'*)
        wrong 'the engine cannot start: a library it needs is not on this host (see "GLIBC" in SHARED-HOSTING.txt)' ;;
    esac
  fi
  [ -z "$said" ] || printf '%%s\n' "$said" >&2
  exit "$rc"
}
# A host whose C library is older than the engine needs: put a newer C
# library set in $ENGINE/compat with its loader at $ENGINE/ld-compat.so
# (SHARED-HOSTING.txt says how), and the engine is started through it.
if [ -x "$ENGINE/ld-compat.so" ]; then
  GCONV_PATH=$ENGINE/compat/gconv
  export GCONV_PATH
  start "$ENGINE/ld-compat.so" --library-path "$ENGINE/compat:/lib64:/usr/lib64" "$PROGRAM"
fi
start "$PROGRAM"
"""

SHARED_STEPS = """Beyond Remote on a shared host: the steps
=========================================

For a host where you have a web folder and a home folder, and the web
server's own settings are not yours to change. Made by
"remote_kit.py shared" for these places:

  the web folder's address on the site   %(web)s
  outside the web folder, on the host    %(private)s
  OXT-Beyond Server, on the host         %(engine)s

1. The engine. Unzip OXT-Beyond Server's Linux zip on the host so that
   %(engine)s/oxt-beyond-server
   is there, and make that file executable (mode 755). (A zip from
   before the engine had that name has livecode-community-server
   instead, which lc.cgi runs when there is no oxt-beyond-server.)

2. Outside the web folder. Upload the CONTENTS of outside-web/ to
   %(private)s
   so that %(private)s/site and
   %(private)s/private are there. That
   folder must not be under the web folder. Make an empty folder
   %(private)s/private/state
   with mode 700: the server keeps its sessions, counts and store there.
   Give %(private)s/private
   itself mode 700 as well, where the host lets you: your scripts are
   then for your account alone.

3. The web folder. Upload the CONTENTS of web/ to the web folder that
   answers at %(web)s (dot files too: .htaccess). Make lc.cgi
   executable (mode 755).

4. Look at it from outside, from your own computer:
   python3 remote_kit.py probe https://YOUR-SITE%(page)s

The pages lc.cgi runs the engine for, and no others:
%(pages)s

If the page answers with an error (status 500)
----------------------------------------------

Run the probe of step 4: it says how far a request gets.

- "lc.cgi says why": lc.cgi ran and found something not in its place
  (the engine, its mode, the page). The line names the step.
- lc.cgi is answered 500 or 403 by itself: it is not run. It must have
  mode 755 and no more (a host refuses a program that its group or
  others can write), its folder mode 755, and Unix line ends (upload
  it as binary, not as text). Some hosts run CGI programs only in
  cgi-bin: ask the host.
- every address of the folder is answered 500: the host refuses a line
  of .htaccess, and its error log names the line.
- lc.cgi runs and the page still gives no answer: the engine started
  and ended. The engine must be OXT-Beyond Server's Linux build for the
  host's processor (an older engine cannot read the libraries), and the
  account must be able to write in
  %(private)s/private

GLIBC: when lc.cgi says the host's C library is older than the engine
needs, or the host's error log speaks of GLIBC or GLIBCXX, put the C
library set of a newer Linux (libc.so.6, libm.so.6, libdl.so.2,
libpthread.so.0, librt.so.1, libstdc++.so.6, libgcc_s.so.1 and the
gconv folder) in
%(engine)s/compat
and its loader (ld-linux-x86-64.so.2) at
%(engine)s/ld-compat.so
(executable). lc.cgi starts the engine through them when they are
there, and the host's own libraries are not touched. OXT-Beyond Server
starts on glibc 2.28, which most shared hosts have (CloudLinux 8,
AlmaLinux 8); its builds up to 14 December 2026 wanted glibc 2.29, so
with one of those take a newer build first. A host older than glibc
2.28 needs the set. The files are those of any 64-bit Ubuntu 22.04 or
Debian 12 (a computer, a virtual machine or a container will do), in
/lib/x86_64-linux-gnu and /usr/lib/x86_64-linux-gnu. Copy the files
themselves, not the links to them.

Serve the site over https only. Nothing here is a web server setting
of the whole site: to take it down, delete the three folders.
"""


def shared(kit, out, web_path, private_path, engine_path):
    """Lays the deployment in kit out for a shared host in out: web/ for
    the web folder (pages, client, .htaccess, lc.cgi), outside-web/ for a
    folder outside it (the .lc pages and private/), and the steps.
    Returns (errors, warnings) of "check" on kit; writes nothing when
    there are errors."""
    site = os.path.join(kit, 'site')
    private = os.path.join(kit, 'private')
    for d in (site, private):
        if not os.path.isdir(d):
            raise KitError('%s has no %s folder' % (kit, os.path.basename(d)))
    if os.path.exists(out) and os.listdir(out):
        raise KitError('%s is not empty' % out)
    web_path = '/' + web_path.strip('/')
    for what, value in (('--web-path', web_path), ('--private-path', private_path), ('--engine-path', engine_path)):
        if not _SHARED_SAFE.match(value) or '..' in value.split('/'):
            raise KitError('%s may hold letters, digits, ".", "_", "-" and "/" only: %s' % (what, value))
    for what, value in (('--private-path', private_path), ('--engine-path', engine_path)):
        if not value.startswith('/'):
            raise KitError('%s is a whole path on the host, from /: %s' % (what, value))
    private_path = private_path.rstrip('/')
    engine_path = engine_path.rstrip('/')
    errors, warnings = check(kit)
    if errors:
        return errors, warnings
    pages, others = [], []
    for full, rel in _files(site):
        if os.path.islink(full):
            raise KitError('a link in the site folder: %s' % rel)
        if rel.lower().endswith('.lc'):
            if not _SHARED_SAFE.match(rel):
                raise KitError('a page\'s name may hold letters, digits, ".", "_", "-" and "/" only: %s' % rel)
            pages.append(rel)
        elif os.path.basename(rel) not in ('.htaccess', 'lc.cgi'):
            others.append(rel)
    if not pages:
        raise KitError('%s has no .lc page' % site)
    pages.sort()
    base = web_path if web_path.endswith('/') else web_path + '/'
    web = os.path.join(out, 'web')
    outside = os.path.join(out, 'outside-web')
    for rel in others:
        dst = os.path.join(web, *rel.split('/'))
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copyfile(os.path.join(site, *rel.split('/')), dst)
    for rel in pages:
        dst = os.path.join(outside, 'site', *rel.split('/'))
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copyfile(os.path.join(site, *rel.split('/')), dst)
    # (a deployment that ran has state: sessions, counts, a store. It is
    # the server's, and is never copied)
    shutil.copytree(private, os.path.join(outside, 'private'), symlinks=True,
                    ignore=lambda where, names: ['state'] if os.path.realpath(where) == os.path.realpath(private) else [])
    os.makedirs(web, exist_ok=True)
    rules = '\n'.join('RewriteRule ^%s$ lc.cgi [L]' % re.escape(rel) for rel in pages)
    with open(os.path.join(web, '.htaccess'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(SHARED_HTACCESS % {'base': base, 'rules': rules})
    cases = '\n'.join("  '%s%s') page='%s' ;;" % (base, rel, rel) for rel in pages)
    cgi = os.path.join(web, 'lc.cgi')
    with open(cgi, 'w', encoding='utf-8', newline='\n') as f:
        f.write(SHARED_CGI % {'private': private_path, 'engine': engine_path, 'cases': cases})
    os.chmod(cgi, 0o755)
    with open(os.path.join(out, 'SHARED-HOSTING.txt'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(SHARED_STEPS % {'web': base, 'private': private_path, 'engine': engine_path,
                                'page': base + pages[0],
                                'pages': '\n'.join('   %s%s' % (base, rel) for rel in pages)})
    return errors, warnings


BACKUP_MARK = b'BeyondRemoteBackup 1'
STORE_MARK = b'beyond-remote-store 1'
_HEX40 = re.compile(r'^[0-9a-f]{40}\Z')
_BACKUP_RECORD = re.compile(rb'^record ([0-9a-f]{40}) ([0-9a-f]{40}) ([0-9]{1,9}) ([0-9a-f]{40})\Z')


def _is_record(data):
    """Whether data is a record as the server library writes one: the
    mark, "text" or "array", the key, then the value."""
    lines = data.split(b'\n', 3)
    return len(lines) == 4 and lines[0] == STORE_MARK and lines[1] in (b'text', b'array')


def _store_records(state):
    """[(store, name, path)] of the records under state/store, sorted."""
    root = os.path.join(state, 'store')
    found = []
    if not os.path.isdir(root):
        return found
    for store in sorted(os.listdir(root)):
        folder = os.path.join(root, store)
        if not _HEX40.match(store) or not os.path.isdir(folder) or os.path.islink(folder):
            continue
        for name in sorted(os.listdir(folder)):
            path = os.path.join(folder, name)
            if name.endswith('.rec') and _HEX40.match(name[:-4]) and os.path.isfile(path) and not os.path.islink(path):
                found.append((store, name[:-4], path))
    return found


def backup_bytes(state, now=None):
    """What the server library's remoteBackupData gives for the state
    folder: every record of its stores, users and files. Returns
    (bytes, how many records)."""
    if not os.path.isdir(state):
        raise KitError('no folder %s' % state)
    out = [BACKUP_MARK + b'\nmade %d\n' % int(time.time() if now is None else now)]
    count = 0
    for store, name, path in _store_records(state):
        try:
            with open(path, 'rb') as f:
                data = f.read()
        except FileNotFoundError:
            continue    # removed by a request since it was listed
        if not _is_record(data):
            continue
        out.append(('record %s %s %d %s\n' % (store, name, len(data), hashlib.sha1(data).hexdigest())).encode('ascii'))
        out.append(data + b'\n')
        count += 1
    data = b''.join(out)
    return data + ('end %d %s\n' % (count, hashlib.sha1(data).hexdigest())).encode('ascii'), count


def read_backup(data):
    """The records of a backup, {(store, name): bytes}, and when it was
    made (seconds, or None). KitError unless all of data is a backup
    that is whole: nothing of a damaged one is used."""
    if not data.startswith(BACKUP_MARK + b'\n'):
        raise KitError('not a backup')
    at = len(BACKUP_MARK) + 1
    records, made = {}, None
    while True:
        end = data.find(b'\n', at, at + 200)
        if end < 0:
            raise KitError('the backup is not whole')
        line = data[at:end]
        at = end + 1
        if not records and re.match(rb'^made [0-9]{1,12}\Z', line):
            made = int(line[5:])
            continue
        if line.startswith(b'end'):
            whole = ('end %d %s' % (len(records), hashlib.sha1(data[:at - len(line) - 1]).hexdigest())).encode('ascii')
            if line != whole or at != len(data):
                raise KitError('the backup is not whole')
            return records, made
        m = _BACKUP_RECORD.match(line)
        if not m:
            raise KitError('the backup is not whole')
        size = int(m.group(3))
        body = data[at:at + size]
        if len(body) != size or data[at + size:at + size + 1] != b'\n':
            raise KitError('the backup is not whole')
        at += size + 1
        key = (m.group(1).decode('ascii'), m.group(2).decode('ascii'))
        if hashlib.sha1(body).hexdigest() != m.group(4).decode('ascii') or not _is_record(body) or key in records:
            raise KitError('the backup is not whole')
        records[key] = body


def backup(state, out):
    """Writes a backup of the state folder to the file out (which must
    not exist), for its owner alone. Returns how many records."""
    if os.path.lexists(out):
        raise KitError('%s is there already' % out)
    data, count = backup_bytes(state)
    fd = os.open(out, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
    with os.fdopen(fd, 'wb') as f:
        f.write(data)
    return count


def restore(state, source, replace=False):
    """Puts the records of the backup file source back into the state
    folder. What was kept since under other keys stays, unless replace:
    then what the backup does not hold is removed, after a backup of
    what was there is written beside the state's store. Returns
    (how many records, how many removed, that backup's path or None)."""
    if not os.path.isdir(state):
        raise KitError('no folder %s' % state)
    try:
        with open(source, 'rb') as f:
            records, _ = read_backup(f.read())
    except OSError as e:
        raise KitError('%s could not be read: %s' % (source, e.strerror))
    before = None
    if replace and _store_records(state):
        before = os.path.join(state, 'before-restore-%d.brbackup' % int(time.time()))
        n = 1
        while os.path.lexists(before):
            n += 1
            before = os.path.join(state, 'before-restore-%d-%d.brbackup' % (int(time.time()), n))
        backup(state, before)
    root = os.path.join(state, 'store')
    for (store, name), body in sorted(records.items()):
        folder = os.path.join(root, store)
        if os.path.islink(folder):
            raise KitError('a link in the state folder: store/%s' % store)
        os.makedirs(folder, mode=0o700, exist_ok=True)
        temp = os.path.join(folder, '%s.%s.new' % (name, os.urandom(6).hex()))
        fd = os.open(temp, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
        with os.fdopen(fd, 'wb') as f:
            f.write(body)
        os.replace(temp, os.path.join(folder, name + '.rec'))
    removed = 0
    if replace:
        for store, name, path in _store_records(state):
            if (store, name) not in records:
                os.remove(path)
                removed += 1
    return len(records), removed, before


def report(errors, warnings, out=sys.stdout):
    for line in errors:
        print('WRONG    ' + line, file=out)
    for line in warnings:
        print('WARNING  ' + line, file=out)


# ---------------------------------------------------------------------
# probe: a deployment looked at from outside, as anyone on the network can

PROBE_TIMEOUT = 30


def _fetch(url, method='GET', body=None, headers=None, raw_path=None):
    """(status, headers as (name, value) pairs, body) of one request.
    raw_path replaces the URL's path as it is, ".." included, which a
    browser would tidy away and an attacker would not."""
    parts = urllib.parse.urlsplit(url)
    if parts.scheme not in ('http', 'https') or not parts.hostname:
        raise KitError('not an http or https address: %s' % url)
    if parts.scheme == 'https':
        conn = http.client.HTTPSConnection(parts.hostname, parts.port, timeout=PROBE_TIMEOUT,
                                           context=ssl.create_default_context())
    else:
        conn = http.client.HTTPConnection(parts.hostname, parts.port, timeout=PROBE_TIMEOUT)
    path = raw_path if raw_path is not None else (parts.path or '/') + ('?' + parts.query if parts.query else '')
    try:
        conn.putrequest(method, path, skip_accept_encoding=True)
        for k, v in (headers or {}).items():
            conn.putheader(k, v)
        if body is not None:
            conn.putheader('Content-Length', str(len(body)))
        conn.endheaders(body)
        r = conn.getresponse()
        return r.status, r.getheaders(), r.read(4 * 1024 * 1024)
    except (OSError, http.client.HTTPException) as e:
        raise KitError('%s %s: %s' % (method, url if raw_path is None else raw_path, e))
    finally:
        conn.close()


def _json(body):
    try:
        value = json.loads(body.decode('utf-8'))
    except ValueError:
        return None
    return value if isinstance(value, dict) else None


def _looks_like_script(body):
    """Whether what a request got back is a script or a stack: the page's
    own source, a script-only stack, a stack file."""
    head = body[:4096].lstrip(b'\xef\xbb\xbf \t\r\n')
    text = body.decode('utf-8', 'replace')
    return (b'<?lc' in body or b'<?rev' in body or head.startswith((b'script "', b'REVO', b'#!/bin/sh\n# MetaCard'))
            or is_server_only(text) or re.search(r'(?m)^\s*(on|command|function|private)\s+\w+', text) is not None)


def probe_paths(page_path, names):
    """Where a private file could be reachable by mistake: beside the
    page, in a private folder beside or above it, and at the top."""
    folder = page_path.rsplit('/', 1)[0]
    places = [folder, folder + '/private', folder + '/../private', '/private', '',
              folder + '/private/state', folder + '/../private/state']
    out = []
    for name in names:
        for place in places:
            path = place + '/' + urllib.parse.quote(name)
            if path not in out:
                out.append(path)
    return out


# Names that a deployment made by this kit has in private/. The secrets'
# file is there only once a secret was set; it is looked for all the
# same, being what a stranger would most want to find.
PROBE_NAMES = ('beyond-remote-server.livecodescript', 'jsoncodec.livecodescript', SECRETS_NAME)


def _probe_private(url, parts, names, kit, errors, notes):
    """Nothing private can be fetched (see probe)."""
    wanted, site_scripts = list(PROBE_NAMES), []
    for name in names:
        if name not in wanted:
            wanted.append(name)
    if kit:
        private = os.path.join(kit, 'private')
        for path, rel in _files(private) if os.path.isdir(private) else ():
            if rel.startswith('state/') or rel in wanted:
                continue
            # of an extension, the one file that says it is there: its
            # licences and its native libraries would be dozens of
            # requests that find out nothing more
            if rel.startswith(EXTENSIONS.split('/', 1)[1] + '/') \
                    and not rel.lower().endswith(('/module.lcm', '.livecodescript')):
                continue
            wanted.append(rel)
        site = os.path.join(kit, 'site')
        for path, rel in _files(site) if os.path.isdir(site) else ():
            if rel.lower().endswith(SCRIPT_SUFFIXES):
                site_scripts.append(rel)
    page_path = parts.path or '/'
    folder = page_path.rsplit('/', 1)[0]
    # a server that answers 200 whatever is asked for says nothing by it
    status, headers, body = _fetch(url, raw_path=folder + '/private/br-probe-no-such-file.livecodescript')
    any_is_200 = status == 200
    tried = 0
    for path in probe_paths(page_path, wanted):
        tried += 1
        status, headers, body = _fetch(url, raw_path=path)
        if status == 200 and body and (_looks_like_script(body) or not any_is_200):
            errors.append('%s can be fetched (%d bytes): a private file is reachable from outside' % (path, len(body)))
    for place in (folder + '/private/', folder + '/../private/', '/private/', folder + '/private/state/'):
        tried += 1
        status, headers, body = _fetch(url, raw_path=place)
        if status == 200 and re.search(rb'(?i)index of|<a href', body):
            errors.append('%s lists its files' % place)
    for rel in site_scripts:
        tried += 1
        status, headers, body = _fetch(url, raw_path=folder + '/' + urllib.parse.quote(rel))
        if status == 200:
            errors.append('%s/%s, a script in the site folder, can be fetched' % (folder, rel))
    if not [e for e in errors if 'fetch' in e or 'lists' in e]:
        notes.append('none of %d places a private file could be reachable at gives one' % tried)


SHARED_SAYS = b'Beyond Remote, lc.cgi: '


def _probe_shared(url, parts, status, body):
    """For a page that did not answer: when the deployment is one that
    "shared" laid out (an lc.cgi beside the page), how far a request
    gets, in a line. Empty when there is no lc.cgi there."""
    if body.startswith(SHARED_SAYS):
        return 'lc.cgi says why: ' + body[len(SHARED_SAYS):300].decode('utf-8', 'replace').strip()
    folder = (parts.path or '/').rsplit('/', 1)[0]
    try:
        page_status = status
        status, headers, cgi = _fetch(url, raw_path=folder + '/lc.cgi')
    except KitError:
        return ''
    if page_status == 403 and status == 404 and cgi.startswith(b'Not found.'):
        return ('lc.cgi beside the page runs, and the page itself is refused before it gets there: the .htaccess is '
                'one a kit of December 2026 made, which Apache reads as refusing every .lc address. '
                'Make the files again with "shared" and upload the new .htaccess')
    if status == 404 and cgi.startswith(b'Not found.'):
        return ('lc.cgi beside the page runs, so the stop is after it, at the engine. An lc.cgi made by a kit '
                'of today says what is not in its place (make the files again with "shared" and upload the new '
                'lc.cgi). When it says nothing, the engine started and ended without an answer: is it OXT-Beyond '
                'Server (an older engine cannot read the libraries), and can the account write in the private '
                'folder? The host\'s error log has the engine\'s own words')
    if cgi.startswith(b'#!/bin/sh'):
        return ('lc.cgi beside the page is given out as text, not run: the host does not let .htaccess make it a '
                'CGI program in this folder. Ask the host how a CGI program is run there (often only in cgi-bin)')
    if status in (500, 403):
        try:
            other = _fetch(url, raw_path=folder + '/')[0]
        except KitError:
            other = None
        if other == status:
            return ('every address of the folder is answered %d, its own page too: the host refuses a line of '
                    '.htaccess (its error log names the line), or the folder\'s mode is not 755' % status)
        return ('lc.cgi beside the page is answered %d by itself, so it is not run: give it mode 755 (not writable '
                'by group or others, and its folder 755 too), upload it as it was made (Unix line ends), and see '
                'that the host runs CGI programs outside cgi-bin' % status)
    return ''


def probe(url, names=(), kit=None):
    """Looks at the deployment whose page is at url from outside, with a
    few requests that sign nobody in and change nothing. names are file
    names of private scripts to look for; kit, a local copy of the
    deployment, gives the names of everything in its private folder and
    of the scripts in its site folder. Returns (errors, warnings, notes)."""
    errors, warnings, notes = [], [], []
    parts = urllib.parse.urlsplit(url)
    if parts.scheme not in ('http', 'https') or not parts.hostname:
        raise KitError('not an http or https address: %s' % url)
    local = parts.hostname in ('127.0.0.1', 'localhost', '::1')
    if parts.scheme != 'https':
        (notes if local else errors).append(
            'the address is http, not https%s' % (' (this computer, so nothing travels)' if local else
                                                   ': passwords, cookies and every answer travel readable by anyone on the way'))
    call_headers = {'Content-Type': 'application/json', 'X-Beyond-Remote': '1'}

    def call(name, extra=None):
        h = dict(call_headers)
        h.update(extra or {})
        return _fetch(url, 'POST', json.dumps({'v': 1, 'call': name}).encode('utf-8'), h)

    # 1. it is the library that answers
    status, headers, body = call('remote.hello')
    hello = _json(body)
    if status != 200 or not hello or hello.get('ok') is not True or not isinstance(hello.get('result'), dict):
        errors.append('the page did not answer remote.hello as the server library does (status %s, %r)'
                      % (status, body[:120]))
        hint = _probe_shared(url, parts, status, body)
        if hint:
            errors[-1] += '\n         ' + hint
        status, headers, body = _fetch(url)
        if _looks_like_script(body):
            errors.append('a GET of the page returns its script: the web server does not run .lc pages, and '
                          'gives the page to anyone as text')
        _probe_private(url, parts, names, kit, errors, notes)
        return errors, warnings, notes
    notes.append('the page answers, protocol %s' % hello['result'].get('protocol'))
    lower = dict((k.lower(), v) for k, v in headers)
    if 'no-store' not in lower.get('cache-control', ''):
        warnings.append('answers have no "Cache-Control: no-store": something between the server and the client '
                        'changes the headers')
    cookies = [v for k, v in headers if k.lower() == 'set-cookie' and not v.split('=', 1)[-1].startswith('EXPIRE')]
    if cookies:
        attrs = [x.strip().lower() for x in cookies[-1].split(';')[1:]]
        if 'httponly' not in attrs:
            errors.append('the session cookie is not HttpOnly: a script in the page could read it')
        if not any(x.startswith('samesite=') for x in attrs):
            errors.append('the session cookie has no SameSite')
        if parts.scheme == 'https' and 'secure' not in attrs:
            errors.append('the session cookie is not Secure over https (behind a proxy? the proxy must send '
                          'X-Forwarded-Proto, or set the secureCookies option to true)')
        if not [e for e in errors if 'cookie' in e]:
            notes.append('the session cookie is %s' % ', '.join(x for x in attrs if x.split('=')[0] in
                                                                ('httponly', 'secure', 'samesite')))

    # 2. the page is not readable, and refuses what is not a call
    status, headers, body = _fetch(url)
    if _looks_like_script(body):
        errors.append('a GET of the page returns its script')
    elif status != 405:
        warnings.append('a GET of the page is answered %s, not 405' % status)
    status, headers, body = _fetch(url, 'POST', b'{"v":1,"call":"remote.hello"}', {'Content-Type': 'application/json'})
    answer = _json(body) or {}
    if answer.get('ok') is not False:
        errors.append('a request without the X-Beyond-Remote header is answered (status %s): another site\'s '
                      'form could call the server' % status)
    status, headers, body = call('brNoSuchHandlerProbe')
    answer = _json(body) or {}
    if status != 404 or (answer.get('error') or {}).get('code') != 'no_such_call':
        errors.append('a call of a name that cannot be exposed is not refused as no_such_call (status %s, %r)'
                      % (status, body[:120]))
    status, headers, body = call('remote.hello', {'Origin': 'https://probe.invalid'})
    answer = _json(body) or {}
    allowed = dict((k.lower(), v) for k, v in headers).get('access-control-allow-origin')
    if answer.get('ok') is True or allowed:
        errors.append('a page of another site (Origin: https://probe.invalid) may call the server')
    else:
        notes.append('another site\'s page is refused')

    _probe_private(url, parts, names, kit, errors, notes)
    return errors, warnings, notes


HOOK_SCHEMES = ('stripe', 'github', 'standard', 'hmac', 'token')


def hook_headers(scheme, secret, body, when=None, delivery_id=None, header=None, encoding='hex', prefix=''):
    """The headers a service sends the bytes body with, signed with
    secret as scheme says: the schemes of the server library's
    remoteServeHook. when is the time that is signed (now), delivery_id
    the delivery's id where a header carries one."""
    when = int(time.time()) if when is None else int(when)
    key = secret.encode('utf-8')

    def mac(data, how='hex'):
        made = hmac.new(key, data, hashlib.sha256).digest()
        return base64.b64encode(made).decode('ascii') if how == 'base64' else made.hex()

    if delivery_id is not None and (not delivery_id.strip() or len(delivery_id) > 256 or re.search(r'[\x00-\x1f\x7f]', delivery_id)):
        raise KitError('a delivery\'s id is one line of at most 256 characters')
    if scheme == 'stripe':
        return {'Stripe-Signature': 't=%d,v1=%s' % (when, mac(('%d.' % when).encode('ascii') + body))}
    if scheme == 'github':
        headers = {'X-Hub-Signature-256': 'sha256=' + mac(body)}
        if delivery_id:
            headers['X-GitHub-Delivery'] = delivery_id
        return headers
    if scheme == 'standard':
        if not delivery_id:
            raise KitError('the standard scheme signs the delivery\'s id: give one')
        text = secret[6:] if secret.startswith('whsec_') else secret
        try:
            key = base64.b64decode(text.encode('ascii'), validate=True)
        except (ValueError, binascii.Error):
            raise KitError('the secret is not base64, as the standard scheme\'s secrets are')
        return {'webhook-id': delivery_id, 'webhook-timestamp': str(when),
                'webhook-signature': 'v1,' + mac(('%s.%d.' % (delivery_id, when)).encode('utf-8') + body, 'base64')}
    if scheme in ('hmac', 'token'):
        if not header or not re.match(r'^[A-Za-z][A-Za-z0-9-]{0,63}$', header):
            raise KitError('the %s scheme needs the name of the header the %s goes in'
                           % (scheme, 'signature' if scheme == 'hmac' else 'secret'))
        if scheme == 'token':
            return {header: secret}
        if encoding not in ('hex', 'base64'):
            raise KitError('a signature is written as hex or as base64')
        return {header: (prefix or '') + mac(body, encoding)}
    raise KitError('not a way of signing: %s (%s)' % (scheme, ', '.join(HOOK_SCHEMES)))


def _is_this_computer(host):
    return (host or '').lower() in ('localhost', '127.0.0.1', '::1') or (host or '').lower().endswith('.localhost')


def hook(url, kit, secret_name, scheme='stripe', body=None, delivery_id=None, header=None, encoding='hex', prefix='',
         content_type=None, when=None):
    """Sends one delivery to the webhook's page at url, signed with the
    secret secret_name of the deployment in kit. Returns (status, the
    answer's bytes, the id the delivery went under or None)."""
    if scheme not in HOOK_SCHEMES:
        raise KitError('not a way of signing: %s (%s)' % (scheme, ', '.join(HOOK_SCHEMES)))
    parts = urllib.parse.urlsplit(url)
    if parts.scheme not in ('http', 'https') or not parts.hostname:
        raise KitError('not an http or https address: %s' % url)
    if scheme == 'token' and parts.scheme != 'https' and not _is_this_computer(parts.hostname):
        raise KitError('the token scheme sends the secret itself: only over https, or to this computer')
    name = (secret_name or '').strip().lower()
    path = os.path.join(kit, *SECRETS.split('/'))
    secrets = read_secrets(path) if os.path.isfile(path) else {}
    if name not in secrets:
        raise KitError('%s has no secret named %s ("remote_kit.py secret" keeps one)' % (kit, name or '(none)'))
    # GitHub and the standard scheme carry the id in a header; for the
    # others it is the event's own, in the body
    in_header = scheme in ('github', 'standard')
    made = delivery_id
    if body is None:
        made = made or 'test_' + binascii.hexlify(os.urandom(12)).decode('ascii')
        body = json.dumps({'id': made, 'object': 'event', 'type': 'kit.test', 'created': int(time.time()),
                           'data': {'object': {'note': 'A test delivery of remote_kit.py hook.'}}}).encode('utf-8')
        content_type = content_type or 'application/json'
    elif in_header:
        made = made or 'test_' + binascii.hexlify(os.urandom(12)).decode('ascii')
    elif made is not None:
        raise KitError('an id beside a body of your own: the %s scheme has the id in the body, which is your file' % scheme)
    headers = {'Content-Type': content_type or 'application/octet-stream', 'User-Agent': 'beyond-remote-kit'}
    headers.update(hook_headers(scheme, secrets[name], body, when, made if in_header else None, header, encoding, prefix))
    status, _, answer = _fetch(url, 'POST', body, headers)
    return status, answer, made


# ---- a stand-in for a payment provider -------------------------------
#
# For trying the shop sample (tools/remote/sample/shop) with no account
# anywhere, and for the check of it: the three things of Stripe's
# Checkout that the sample uses, as Stripe's documentation of December
# 2026 describes them. It keeps everything in memory, takes no card,
# moves no money and is no model of Stripe beyond what is written here.
PROVIDER_PORT = 8090
PROVIDER_EVENTS = ('checkout.session.completed', 'checkout.session.async_payment_succeeded',
                   'checkout.session.async_payment_failed', 'checkout.session.expired')
_PROVIDER_PAGE = """<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="color-scheme" content="light dark"><meta name="theme-color" content="#0a0f1a">
<title>Stand-in payment provider</title>
<style>
/* the colours and shapes of the samples' pages (tools/remote/sample-theme.css) */
:root{--page:#fbf7f1;--card:#fff;--ink:#18212e;--muted:#556275;--line:#e7dfd3;--focus:#a84300}
@media (prefers-color-scheme: dark){:root{--page:#0d1420;--card:#141d2c;--ink:#e8edf4;--muted:#9aa8ba;--line:#223047;--focus:#ffb347}}
*{box-sizing:border-box}
body{margin:0;font:16px/1.55 Inter,system-ui,-apple-system,"Segoe UI",Roboto,Ubuntu,sans-serif;color:var(--ink);background:var(--page)}
header{color:#fff;background:linear-gradient(180deg,#0a0f1a,#111a2b);border-bottom:3px solid #ff7a00}
header div{max-width:34rem;margin:0 auto;padding:1rem 1.25rem;display:flex;flex-wrap:wrap;align-items:center;gap:.5rem .8rem}
h1{flex:1 1 12rem;margin:0;font-size:1.15rem;font-weight:800;letter-spacing:-.01em}
header span{font:700 .68rem/1.3 ui-monospace,Menlo,Consolas,monospace;letter-spacing:.08em;text-transform:uppercase;white-space:nowrap;
  padding:.32rem .7rem .28rem;border-radius:999px;color:#ffb347;background:rgba(255,179,71,.1);box-shadow:inset 0 0 0 1px rgba(255,179,71,.4)}
main{max-width:34rem;margin:1.75rem auto 2.5rem;padding:0 1.25rem}
section{background:var(--card);border:1px solid var(--line);border-radius:16px;padding:1.4rem 1.5rem 1.5rem;
  box-shadow:0 1px 2px rgba(24,33,46,.06),0 12px 32px rgba(24,33,46,.08)}
table{border-collapse:collapse;width:100%%;margin:0 0 1.1rem;font-variant-numeric:tabular-nums}
td{padding:.55rem 0;border-bottom:1px solid var(--line)} td.n{text-align:right;white-space:nowrap}
tr:last-child td{border-bottom:0}
form{margin:-.3rem 0}
button{font:inherit;font-weight:700;line-height:1.2;min-height:2.75rem;padding:.5rem 1.2rem;margin:.3rem .5rem .3rem 0;
  border:1px solid var(--line);border-radius:999px;background:var(--card);color:var(--ink);cursor:pointer}
button:hover{border-color:#ffb347}
button.pay{border-color:transparent;background:linear-gradient(180deg,#ffc04d,#ff6a00);color:#1a1206;
  box-shadow:0 6px 18px rgba(255,122,0,.4),inset 0 1px 0 rgba(255,255,255,.45)}
:focus-visible{outline:3px solid var(--focus);outline-offset:2px}
p{margin:0 0 1rem} section>:last-child{margin-bottom:0}
p.note{color:var(--muted);font-size:.9rem;margin:0 0 1.25rem}
</style></head><body>
<header><div><h1>Stand-in payment provider</h1><span>No card, no money</span></div></header>
<main>
<p class="note">This page stands in for a payment provider's checkout while you try the shop sample.
It takes no card and moves no money.</p>
<section>
%s
</section>
</main>
</body></html>
"""


def _provider_money(amount, currency):
    return '%d.%02d %s' % (amount // 100, amount % 100, currency.upper())


class ProviderState(object):
    """What the stand-in knows: the checkouts by id, the answers kept
    by Idempotency-Key, and what it sent to the webhook's page."""

    def __init__(self, key, hook_secret, hook_url, log=None):
        self.key = key
        self.hook_secret = hook_secret
        self.hook_url = hook_url
        self.log = log or (lambda line: None)
        self.address = ''
        self.sessions = {}
        self.lines = {}           # what each checkout is for, by its id
        self.by_key = {}
        self.deliveries = []      # (event id, type, status or None)
        self.sent = []            # (event id, type, the body's bytes)
        self.reads = 0            # how often a checkout was read back (GET)
        self.waits = (1, 3)       # seconds before a delivery is sent again
        self.lock = threading.Lock()

    def error(self, status, message, kind='invalid_request_error', **more):
        return status, dict({'error': dict({'type': kind, 'message': message}, **more)})

    def create(self, fields, idem):
        """POST /v1/checkout/sessions: (status, the answer as a value)."""
        asked = json.dumps(sorted(fields.items()))
        with self.lock:
            if idem and idem in self.by_key:
                if self.by_key[idem][0] != asked:
                    return self.error(400, 'Keys for idempotent requests can only be used with the same parameters '
                                           'they were first used with.', 'idempotency_error')
                return 200, dict(self.sessions[self.by_key[idem][1]])
        if fields.get('mode') != 'payment':
            return self.error(400, 'The stand-in makes checkouts of mode "payment" only.', param='mode')
        for name in ('success_url', 'cancel_url'):
            if fields.get(name) and not re.match(r'^https?://[^\s]+$', fields[name]):
                return self.error(400, 'Not a valid URL', param=name)
        if not fields.get('success_url'):
            return self.error(400, 'Missing required param: success_url.', param='success_url')
        lines = []
        for index in range(100):
            stem = 'line_items[%d]' % index
            if not any(k.startswith(stem + '[') for k in fields):
                break
            quantity = fields.get(stem + '[quantity]', '')
            amount = fields.get(stem + '[price_data][unit_amount]', '')
            currency = fields.get(stem + '[price_data][currency]', '')
            name = fields.get(stem + '[price_data][product_data][name]', '')
            if not re.match(r'^[1-9][0-9]{0,5}$', quantity):
                return self.error(400, 'Invalid integer: %s' % quantity[:40], param=stem + '[quantity]')
            if not re.match(r'^[0-9]{1,8}$', amount):
                return self.error(400, 'Invalid integer: %s' % amount[:40], param=stem + '[price_data][unit_amount]')
            if not re.match(r'^[A-Za-z]{3}$', currency):
                return self.error(400, 'Invalid currency: %s' % currency[:40], param=stem + '[price_data][currency]')
            if not name.strip():
                return self.error(400, 'Missing required param: name.', param=stem + '[price_data][product_data][name]')
            lines.append({'name': name, 'quantity': int(quantity), 'amount': int(amount), 'currency': currency.lower()})
        if not lines:
            return self.error(400, 'Missing required param: line_items.', param='line_items')
        if len(set(line['currency'] for line in lines)) != 1:
            return self.error(400, 'All line items must use the same currency.', param='line_items')
        total = sum(line['quantity'] * line['amount'] for line in lines)
        now = int(time.time())
        expires = fields.get('expires_at', '')
        if expires and not (re.match(r'^[0-9]{1,12}$', expires) and now + 1800 <= int(expires) <= now + 86400 + 60):
            return self.error(400, 'The `expires_at` timestamp must be between 30 minutes and 24 hours from Checkout '
                                   'Session creation.', param='expires_at')
        an_id = 'cs_test_' + binascii.hexlify(os.urandom(24)).decode('ascii')
        session = {
            'id': an_id, 'object': 'checkout.session', 'amount_subtotal': total, 'amount_total': total,
            'cancel_url': fields.get('cancel_url') or None, 'client_reference_id': fields.get('client_reference_id') or None,
            'created': now, 'currency': lines[0]['currency'], 'expires_at': int(expires) if expires else now + 86400,
            'livemode': False, 'mode': 'payment', 'payment_intent': None, 'payment_status': 'unpaid', 'status': 'open',
            'metadata': dict((k[len('metadata['):-1], v) for k, v in fields.items() if k.startswith('metadata[') and k.endswith(']')),
            'success_url': fields['success_url'], 'ui_mode': 'hosted_page', 'url': '%s/pay/%s' % (self.address, an_id)}
        with self.lock:
            if idem and idem in self.by_key:
                return 200, dict(self.sessions[self.by_key[idem][1]])
            self.sessions[an_id] = session
            self.lines[an_id] = lines
            if idem:
                self.by_key[idem] = (asked, an_id)
        self.log('made checkout %s for %s' % (an_id, _provider_money(total, session['currency'])))
        return 200, dict(session)

    def event(self, kind, session):
        """Sends the event to the webhook's page, signed as Stripe
        signs, and again after a wait while it is not taken (twice).
        The first try is made before this returns, the later ones in
        a thread. Returns the first try's status, or None."""
        body = json.dumps({'id': 'evt_test_' + binascii.hexlify(os.urandom(12)).decode('ascii'), 'object': 'event',
                           'type': kind, 'created': int(time.time()), 'livemode': False,
                           'data': {'object': dict(session)}}).encode('utf-8')
        an_id = json.loads(body.decode('utf-8'))['id']
        with self.lock:
            self.sent.append((an_id, kind, body))

        def send():
            headers = {'Content-Type': 'application/json; charset=utf-8', 'User-Agent': 'beyond-remote-kit provider'}
            headers.update(hook_headers('stripe', self.hook_secret, body))
            try:
                status = _fetch(self.hook_url, 'POST', body, headers)[0]
            except KitError as e:
                self.log('event %s %s: not delivered (%s)' % (an_id, kind, e))
                status = None
            else:
                self.log('event %s %s: answered %s' % (an_id, kind, status))
            with self.lock:
                self.deliveries.append((an_id, kind, status))
            return status

        def again():
            for wait in self.waits:
                time.sleep(wait)
                status = send()
                if status is not None and 200 <= status < 300:
                    return

        if not self.hook_url:
            return None
        first = send()
        if first is None or not 200 <= first < 300:
            threading.Thread(target=again, daemon=True).start()
        return first

    def act(self, an_id, what):
        """What the buttons of the stand-in's pages do. Returns
        (the address to send the browser to or None, a sentence)."""
        with self.lock:
            session = self.sessions.get(an_id)
            if session is None:
                return None, 'There is no such checkout.'
            session = dict(session)
        back = session['success_url'].replace('{CHECKOUT_SESSION_ID}', an_id)
        if what in ('pay', 'later'):
            if session['status'] != 'open':
                return None, 'This checkout is %s.' % session['status']
            session['status'] = 'complete'
            session['payment_intent'] = 'pi_test_' + binascii.hexlify(os.urandom(12)).decode('ascii')
            session['payment_status'] = 'paid' if what == 'pay' else 'unpaid'
            kind = 'checkout.session.completed'
        elif what in ('arrived', 'bounced'):
            if session['status'] != 'complete' or session['payment_status'] != 'unpaid':
                return None, 'This checkout is not waiting for a payment to arrive.'
            if what == 'arrived':
                session['payment_status'] = 'paid'
            kind = 'checkout.session.async_payment_succeeded' if what == 'arrived' else 'checkout.session.async_payment_failed'
            back = None
        elif what == 'expire':
            if session['status'] != 'open':
                return None, 'This checkout is %s.' % session['status']
            session['status'] = 'expired'
            kind = 'checkout.session.expired'
            back = session['cancel_url'] or back
        elif what == 'back':
            return session['cancel_url'] or back, ''
        else:
            return None, 'Not something this page does.'
        with self.lock:
            self.sessions[an_id] = session
        self.event(kind, session)
        if what == 'later':
            self.log('checkout %s waits for its money: %s/bank/%s' % (an_id, self.address, an_id))
        return back, 'Done.'

    def page(self, an_id, bank=False):
        """The stand-in's page for a checkout, as HTML, or None."""
        with self.lock:
            session = self.sessions.get(an_id)
            lines = self.lines.get(an_id, [])
        if session is None:
            return None
        rows = ''.join('<tr><td>%s &times; %s</td><td class="n">%s</td></tr>' % (
            line['quantity'], html.escape(line['name']), _provider_money(line['quantity'] * line['amount'], line['currency']))
            for line in lines)
        rows += '<tr><td><b>Total</b></td><td class="n"><b>%s</b></td></tr>' % _provider_money(session['amount_total'], session['currency'])
        inner = '<table>%s</table>' % rows

        def button(what, label, css=''):
            return '<button name="what" value="%s"%s>%s</button>' % (what, ' class="%s"' % css if css else '', label)

        if bank:
            if session['status'] == 'complete' and session['payment_status'] == 'unpaid':
                inner += ('<p>This checkout was completed with a payment that arrives later.</p><form method="post" action="/bank/%s">'
                          % an_id + button('arrived', 'The money arrived', 'pay') + button('bounced', 'The money did not arrive') + '</form>')
            else:
                inner += '<p>This checkout is not waiting for a payment to arrive.</p>'
        elif session['status'] == 'open':
            inner += ('<form method="post" action="/pay/%s">' % an_id + button('pay', 'Pay', 'pay')
                      + button('later', 'Pay by bank transfer (the money arrives later)') + '<br>'
                      + button('back', 'Go back without paying') + button('expire', 'Let the checkout expire') + '</form>')
        else:
            inner += '<p>This checkout is %s.</p>' % html.escape(session['status'])
        return (_PROVIDER_PAGE % inner).encode('utf-8')


def provider_handler_class(state):
    class Handler(http.server.BaseHTTPRequestHandler):
        server_version = 'BeyondRemoteProvider'
        protocol_version = 'HTTP/1.1'

        def log_message(self, fmt, *args):
            pass

        def answer(self, status, body, kind='application/json; charset=utf-8', headers=()):
            if not isinstance(body, (bytes, bytearray)):
                body = json.dumps(body, indent=2).encode('utf-8')
            self.send_response(status)
            self.send_header('Content-Type', kind)
            self.send_header('Content-Length', str(len(body)))
            self.send_header('Cache-Control', 'no-store')
            for name, value in headers:
                self.send_header(name, value)
            self.end_headers()
            if self.command != 'HEAD':
                self.wfile.write(body)

        def has_key(self):
            given = self.headers.get('Authorization', '')
            if given.startswith('Basic '):
                try:
                    given = 'Bearer ' + base64.b64decode(given[6:].encode('ascii')).decode('utf-8').split(':')[0]
                except (ValueError, UnicodeError):
                    given = ''
            return hmac.compare_digest(given.encode('utf-8'), ('Bearer ' + state.key).encode('utf-8'))

        def body(self):
            try:
                length = int(self.headers.get('Content-Length', '0'))
            except ValueError:
                length = 0
            return self.rfile.read(length) if 0 < length <= 1024 * 1024 else b''

        def api(self, path, fields):
            if not self.has_key():
                status, value = state.error(401, 'Invalid API Key provided.')
            elif path == '/v1/checkout/sessions' and self.command == 'POST':
                status, value = state.create(fields, self.headers.get('Idempotency-Key', '').strip())
            elif self.command == 'GET' and re.match(r'^/v1/checkout/sessions/cs_test_[0-9a-f]+$', path):
                with state.lock:
                    state.reads += 1
                    session = state.sessions.get(path.rsplit('/', 1)[1])
                if session is None:
                    status, value = state.error(404, 'No such checkout.session: %s' % path.rsplit('/', 1)[1], code='resource_missing')
                else:
                    status, value = 200, dict(session)
            else:
                status, value = state.error(404, 'Unrecognized request URL (%s: %s). The stand-in has the checkout '
                                                 'sessions alone.' % (self.command, path[:80]))
            self.answer(status, value)

        def do_GET(self):
            path = urllib.parse.urlsplit(self.path).path
            if path.startswith('/v1/'):
                return self.api(path, {})
            found = re.match(r'^/(pay|bank)/(cs_test_[0-9a-f]+)$', path)
            page = state.page(found.group(2), found.group(1) == 'bank') if found else None
            if page is None:
                return self.answer(404, (_PROVIDER_PAGE % '<p>There is no such page here.</p>').encode('utf-8'), 'text/html; charset=utf-8')
            self.answer(200, page, 'text/html; charset=utf-8')

        def do_POST(self):
            path = urllib.parse.urlsplit(self.path).path
            try:
                fields = dict(urllib.parse.parse_qsl(self.body().decode('utf-8'), keep_blank_values=True))
            except UnicodeError:
                fields = {}
            if path.startswith('/v1/'):
                return self.api(path, fields)
            found = re.match(r'^/(pay|bank)/(cs_test_[0-9a-f]+)$', path)
            if not found:
                return self.answer(404, (_PROVIDER_PAGE % '<p>There is no such page here.</p>').encode('utf-8'), 'text/html; charset=utf-8')
            allowed = ('arrived', 'bounced') if found.group(1) == 'bank' else ('pay', 'later', 'back', 'expire')
            what = fields.get('what', '')
            where, said = state.act(found.group(2), what) if what in allowed else (None, 'Not something this page does.')
            if where:
                return self.answer(303, b'', 'text/plain', (('Location', where),))
            self.answer(200, (_PROVIDER_PAGE % ('<p>%s</p>' % html.escape(said))).encode('utf-8'), 'text/html; charset=utf-8')

    return Handler


def provider(kit, hook_url, port=0, log=None):
    """The stand-in for a payment provider, on the loopback, for the
    deployment in kit: it takes that deployment's payments-key and
    signs its events with its payments-hook, and sends them to
    hook_url (the webhook's page). The caller runs serve_forever (and
    server_close); the state is the server's .state."""
    path = os.path.join(kit, *SECRETS.split('/'))
    secrets = read_secrets(path) if os.path.isfile(path) else {}
    for name in ('payments-key', 'payments-hook'):
        if name not in secrets:
            raise KitError('%s has no secret named %s ("remote_kit.py secret --kit %s --name %s" keeps one; '
                           'for the stand-in any text of your own will do)' % (kit, name, kit, name))
    if hook_url:
        parts = urllib.parse.urlsplit(hook_url)
        if parts.scheme not in ('http', 'https') or not parts.hostname:
            raise KitError('not an http or https address: %s' % hook_url)
    state = ProviderState(secrets['payments-key'], secrets['payments-hook'], hook_url, log)
    httpd = TryOutServer(('127.0.0.1', port), provider_handler_class(state), bind_and_activate=False)
    httpd.request_queue_size = TRYOUT_WAITING
    try:
        httpd.server_bind()
        httpd.server_activate()
    except BaseException:
        httpd.server_close()
        raise
    state.address = 'http://127.0.0.1:%d' % httpd.server_address[1]
    httpd.state = state
    return httpd


def parse_cgi(out):
    """A CGI program's output as (status, [(name, value)], body)."""
    for sep in (b'\r\n\r\n', b'\n\n'):
        at = out.find(sep)
        if at >= 0:
            head, body = out[:at], out[at + len(sep):]
            break
    else:
        head, body = out, b''
    status, headers = 200, []
    for line in head.replace(b'\r\n', b'\n').split(b'\n'):
        name, colon, value = line.decode('latin-1').partition(':')
        if not colon:
            continue
        value = value.strip()
        if name.lower() == 'status':
            try:
                status = int(value.split()[0])
            except (ValueError, IndexError):
                status = 500
        else:
            headers.append((name, value))
    return status, headers, body


def handler_class(site, engine, log=None):
    # (the site folder is found again for each request, as a web server
    # finds it: one reached through a link that is moved, as "publish"
    # moves current, is the new one from the next request on)
    given = os.path.abspath(site)

    class Handler(http.server.BaseHTTPRequestHandler):
        server_version = 'BeyondRemoteTryOut/1'
        protocol_version = 'HTTP/1.1'

        def log_message(self, fmt, *args):
            if log:
                log('%s %s' % (self.address_string(), fmt % args))

        def _plain(self, status, text):
            body = (text + '\n').encode('utf-8')
            self.send_response(status)
            self.send_header('Content-Type', 'text/plain; charset=utf-8')
            self.send_header('Content-Length', str(len(body)))
            self.end_headers()
            if self.command != 'HEAD':
                self.wfile.write(body)

        def _file_for(self):
            site = self.site = os.path.realpath(given)
            path, _, query = self.path.partition('?')
            if '\\' in path or '\0' in path or '%' in path:
                return None, query
            parts = [p for p in path.split('/') if p]
            if any(p.startswith('.') for p in parts):
                return None, query
            full = os.path.realpath(os.path.join(site, *parts)) if parts else site
            if os.path.isdir(full):
                full = os.path.join(full, 'index.html')
            if full != site and not full.startswith(site + os.sep):
                return None, query
            return full, query

        def _serve(self):
            full, query = self._file_for()
            if full is None or not os.path.isfile(full):
                return self._plain(404, 'Not found')
            ext = os.path.splitext(full)[1].lower()
            if ext == '.lc':
                return self._cgi(full, query)
            if self.command not in ('GET', 'HEAD'):
                return self._plain(405, 'Method not allowed')
            if ext not in STATIC_TYPES:
                # in particular .livecodescript: a script is never a download
                return self._plain(403, 'Forbidden')
            with open(full, 'rb') as f:
                body = f.read()
            self.send_response(200)
            self.send_header('Content-Type', STATIC_TYPES[ext])
            self.send_header('Content-Length', str(len(body)))
            self.send_header('Cache-Control', 'no-cache')
            self.end_headers()
            if self.command != 'HEAD':
                self.wfile.write(body)

        def _cgi(self, page, query):
            try:
                length = int(self.headers.get('Content-Length') or 0)
            except ValueError:
                return self._plain(400, 'Bad request')
            body = self.rfile.read(length) if length > 0 else b''
            if len(body) < length:
                # The client went before its body had come (an upload it
                # stopped): a web server runs no page for it, and the
                # part that came is not a request of its own.
                self.close_connection = True
                return
            site = self.site
            keep = ('PATH', 'SYSTEMROOT', 'SystemRoot', 'TEMP', 'TMP', 'TMPDIR', 'WINDIR', 'COMSPEC', 'LANG')
            env = {k: os.environ[k] for k in keep if k in os.environ}
            name = '/' + os.path.relpath(page, site).replace(os.sep, '/')
            env.update({
                'GATEWAY_INTERFACE': 'CGI/1.1', 'SERVER_PROTOCOL': 'HTTP/1.1',
                'SERVER_SOFTWARE': self.server_version, 'SERVER_NAME': '127.0.0.1',
                'SERVER_PORT': str(self.server.server_address[1]), 'REMOTE_ADDR': self.client_address[0],
                'REQUEST_METHOD': self.command, 'QUERY_STRING': query,
                'REQUEST_URI': self.path, 'SCRIPT_NAME': '/cgi/' + os.path.basename(engine),
                'PATH_INFO': name, 'PATH_TRANSLATED': page, 'SCRIPT_FILENAME': page,
                'DOCUMENT_ROOT': site, 'REDIRECT_STATUS': '200'})
            if body or 'Content-Length' in self.headers:
                env['CONTENT_LENGTH'] = str(len(body))
            if self.headers.get('Content-Type'):
                env['CONTENT_TYPE'] = self.headers['Content-Type']
            for key, value in self.headers.items():
                if key.lower() in ('content-type', 'content-length', 'proxy'):
                    continue
                env['HTTP_' + key.upper().replace('-', '_')] = value
            try:
                p = subprocess.run([engine], input=body, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                   env=env, cwd=os.path.dirname(page), timeout=CGI_TIMEOUT)
            except (OSError, subprocess.TimeoutExpired) as e:
                if log:
                    log('engine: %s' % e)
                return self._plain(502, 'The engine did not answer')
            if p.returncode != 0 and log:
                log('engine exit status %s' % p.returncode)
            if p.stderr and log:
                log('engine stderr: ' + p.stderr.decode('utf-8', 'replace').rstrip())
            if p.returncode != 0 and not p.stdout:
                return self._plain(502, 'The engine stopped')
            status, headers, out = parse_cgi(p.stdout)
            self.send_response(status)
            for key, value in headers:
                if key.lower() not in ('content-length', 'connection', 'transfer-encoding'):
                    self.send_header(key, value)
            if status in (204, 304):
                out = b''
            told = [value.strip() for key, value in headers if key.lower() == 'content-length']
            if status == 304:
                # (nothing follows, and the length of what did not change
                # is not said to be none)
                pass
            elif self.command == 'HEAD' and told and told[0].isdigit():
                # a page that says how long its answer to a GET would be
                # (a link to a file) is taken at its word, as a web
                # server takes it
                self.send_header('Content-Length', told[0])
            else:
                self.send_header('Content-Length', str(len(out)))
            self.end_headers()
            if self.command != 'HEAD':
                self.wfile.write(out)

        def do_GET(self):
            self._serve()

        do_HEAD = do_POST = do_OPTIONS = do_PUT = do_DELETE = do_GET

    return Handler


# How many connections may wait for the try-out server to take them
TRYOUT_WAITING = 128


class TryOutServer(http.server.ThreadingHTTPServer):
    """The try-out server. A browser that ends a connection it kept
    open (a closed tab, a reload) is no error of the server's: nothing
    is printed for it, where http.server prints a traceback."""

    def handle_error(self, request, client_address):
        if isinstance(sys.exc_info()[1], (ConnectionError, TimeoutError)):
            return
        http.server.ThreadingHTTPServer.handle_error(self, request, client_address)


def server(kit, engine, port=0, log=None):
    """An http.server on the loopback for the kit; the caller runs
    serve_forever (and server_close)."""
    site = os.path.join(kit, 'site')
    if not os.path.isdir(site):
        raise KitError('%s has no site folder' % kit)
    if not os.path.isfile(engine):
        raise KitError('no engine at %s' % engine)
    httpd = TryOutServer(('127.0.0.1', port), handler_class(site, os.path.abspath(engine), log),
                         bind_and_activate=False)
    # http.server lets five connections wait to be taken, and Windows
    # refuses the sixth outright: of twenty requests made at once to the
    # try-out server there, four never reached the application (the
    # stock check on Windows x64, 2026-12-14). A page with a few people
    # on it, or one test of what happens at once, needs more room.
    httpd.request_queue_size = TRYOUT_WAITING
    try:
        httpd.server_bind()
        httpd.server_activate()
    except BaseException:
        httpd.server_close()
        raise
    return httpd


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='command', required=True)
    m = sub.add_parser('make')
    m.add_argument('--out', required=True)
    m.add_argument('--repo', default=REPO)
    pk = sub.add_parser('pack')
    pk.add_argument('--out', required=True)
    pk.add_argument('--repo', default=REPO)
    nw = sub.add_parser('new')
    nw.add_argument('--out', required=True)
    nw.add_argument('--name', help='what your application is called, such as "Stock Desk"')
    nw.add_argument('--repo', default=REPO)
    d = sub.add_parser('deploy')
    d.add_argument('--app', required=True)
    d.add_argument('--out', required=True)
    d.add_argument('--site-path', help='where the site folder will be on the server (default: where it is written)')
    d.add_argument('--engine-path', help="the folder of OXT-Beyond Server's engine on the server")
    d.add_argument('--with', dest='extensions', action='append', default=[], metavar='FOLDER',
                   help="an extension's folder, from the Extensions folder of an installed OXT-Beyond")
    d.add_argument('--repo', default=REPO)
    ex = sub.add_parser('extension')
    ex.add_argument('--kit', required=True)
    ex.add_argument('--from', dest='source', required=True, metavar='FOLDER',
                    help="an extension's folder, from the Extensions folder of an installed OXT-Beyond")
    sc = sub.add_parser('secret')
    sc.add_argument('--kit', required=True)
    sc.add_argument('--name', help='the name the application script asks for it by')
    sc.add_argument('--remove', action='store_true', help='take the secret out')
    sc.add_argument('--list', action='store_true', help='print the names (never a value)')
    hk = sub.add_parser('hook')
    hk.add_argument('url', help="the address of the webhook's page, such as http://127.0.0.1:8088/payments.lc")
    hk.add_argument('--kit', required=True, help='the deployment whose secret signs the delivery')
    hk.add_argument('--secret', required=True, help='the name of the secret, as the page names it')
    hk.add_argument('--scheme', default='stripe', choices=HOOK_SCHEMES, help='how the page expects a delivery to be signed')
    hk.add_argument('--body', help='a file to send as the body (default: a small event of the tool\'s own)')
    hk.add_argument('--type', dest='content_type', help='the content type of --body (default: application/json for a .json file)')
    hk.add_argument('--id', help="the delivery's id (default: a new one)")
    hk.add_argument('--header', help='hmac and token: the header the signature or the secret goes in')
    hk.add_argument('--encoding', default='hex', choices=('hex', 'base64'), help='hmac: how the signature is written')
    hk.add_argument('--prefix', default='', help='hmac: what stands before the signature, such as sha256=')
    sh = sub.add_parser('shared')
    sh.add_argument('--kit', required=True)
    sh.add_argument('--out', required=True)
    sh.add_argument('--web-path', required=True, help="the web folder's address on the site, such as /app")
    sh.add_argument('--private-path', required=True, help='where outside-web/ will be on the host, outside the web folder')
    sh.add_argument('--engine-path', required=True, help="the folder of OXT-Beyond Server's engine on the host")
    bk = sub.add_parser('backup')
    bk.add_argument('--state', required=True, help="the deployment's state folder (private/state)")
    bk.add_argument('--out', required=True, help='the file to write, which must not be there yet')
    rs = sub.add_parser('restore')
    rs.add_argument('--state', required=True, help="the deployment's state folder (private/state)")
    rs.add_argument('--from', dest='source', required=True, help='a backup file')
    rs.add_argument('--replace', action='store_true', help='remove what the backup does not hold')
    c = sub.add_parser('check')
    c.add_argument('--kit', required=True)
    pr = sub.add_parser('probe')
    pr.add_argument('url', help="the address of the deployment's page, such as https://example.org/app/remote.lc")
    pr.add_argument('--kit', help='a copy of the deployment on this computer: its private file names are looked for')
    pr.add_argument('--name', action='append', default=[], help='the file name of a private script to look for')
    mo = sub.add_parser('module')
    mo.add_argument('--check', action='store_true', help='write nothing; say whether the module is what would be made')
    mo.add_argument('--repo', default=REPO)
    pv = sub.add_parser('provider')
    pv.add_argument('--kit', required=True, help='the deployment whose secrets payments-key and payments-hook it uses')
    pv.add_argument('--hook', required=True, help="the address of the webhook's page, such as http://127.0.0.1:8088/payment-hook.lc")
    pv.add_argument('--port', type=int, default=PROVIDER_PORT)
    pb = sub.add_parser('publish')
    pb.add_argument('--app', required=True)
    pb.add_argument('--to', required=True, help='the folder of the releases, which the web server serves current/site of')
    pb.add_argument('--engine-path', help="the folder of OXT-Beyond Server's engine on the server")
    pb.add_argument('--with', dest='extensions', action='append', default=[], metavar='FOLDER',
                    help="an extension's folder, from the Extensions folder of an installed OXT-Beyond")
    pb.add_argument('--keep', type=int, default=5, help='how many releases to keep (default 5)')
    pb.add_argument('--probe', metavar='URL', help='the address of the page: looked at once the release is current, '
                    'and current goes back when anything is wrong')
    pb.add_argument('--repo', default=REPO)
    rb = sub.add_parser('rollback')
    rb.add_argument('--to', required=True)
    rb.add_argument('--release', help='the release to lead current to (default: the one before it)')
    rl = sub.add_parser('releases')
    rl.add_argument('--to', required=True)
    s = sub.add_parser('serve')
    s.add_argument('--kit', required=True)
    s.add_argument('--engine', required=True)
    s.add_argument('--port', type=int, default=8088)
    args = ap.parse_args(argv)
    try:
        if args.command == 'make':
            print('wrote', make(args.out, args.repo))
            return 0
        if args.command == 'new':
            script = new(args.out, args.name, args.repo)
            print('wrote %s: your application script is %s' % (args.out, script))
            print('next: remote_kit.py deploy --app %s --out A-NEW-FOLDER' % args.out)
            return 0
        if args.command == 'module':
            if write_web_module(args.repo, args.check):
                print('%s is %s' % (WEB_MODULE, 'what beyond-remote.js makes' if args.check else 'made'))
                return 0
            print('%s is not what beyond-remote.js makes: run "remote_kit.py module"' % WEB_MODULE)
            return 1
        if args.command == 'pack':
            names = pack(args.out, args.repo)
            print('wrote %s (%d files)' % (args.out, len(names)))
            return 0
        if args.command in ('deploy', 'check'):
            if args.command == 'deploy':
                errors, warnings = deploy(args.app, args.out, args.repo, args.site_path, args.engine_path,
                                          args.extensions)
            else:
                if not os.path.isdir(args.kit):
                    raise KitError('no folder %s' % args.kit)
                errors, warnings = check(args.kit)
            report(errors, warnings)
            if errors:
                print('%d thing%s wrong%s' % (len(errors), '' if len(errors) == 1 else 's',
                                              ': nothing was written' if args.command == 'deploy' else ''))
                return 1
            print('wrote ' + args.out if args.command == 'deploy' else 'nothing wrong')
            return 0
        if args.command in ('publish', 'rollback'):
            if args.command == 'publish':
                errors, warnings, name = publish(args.app, args.to, args.repo, args.engine_path, args.extensions,
                                                 args.keep, args.probe)
            else:
                errors, warnings, name = rollback(args.to, args.release)
            report(errors, warnings)
            if errors:
                print('%d thing%s wrong' % (len(errors), '' if len(errors) == 1 else 's'))
                return 1
            print('%s/%s leads to %s/%s' % (args.to, CURRENT, RELEASES, name))
            return 0
        if args.command == 'releases':
            names, current = releases(args.to)
            for name in names:
                print('%s%s' % (name, '   (current)' if name == current else ''))
            if current is None:
                print('%s leads to no release' % CURRENT)
            return 0
        if args.command == 'extension':
            if not os.path.isdir(args.kit):
                raise KitError('no folder %s' % args.kit)
            name, platforms = add_extension(args.kit, args.source)
            print('carried %s into %s/%s%s' % (name, EXTENSIONS, name,
                                              '' if platforms is None else ' (for %s)' % ', '.join(platforms)))
            print('a script uses it with: remoteUseExtension "%s"' % name)
            return 0
        if args.command == 'secret':
            if not os.path.isdir(args.kit):
                raise KitError('no folder %s' % args.kit)
            if args.list:
                for name in secret_names(args.kit):
                    print(name)
                return 0
            if not args.name:
                raise KitError('--name NAME, or --list')
            if args.remove:
                print('removed %s' % args.name if set_secret(args.kit, args.name, None) else 'there was no secret %s' % args.name)
                return 0
            if sys.stdin is not None and sys.stdin.isatty():
                import getpass
                value = getpass.getpass('The value of %s (it is not shown): ' % args.name)
            else:
                value = sys.stdin.readline()
            set_secret(args.kit, args.name, value)
            print('kept %s in %s, a file for its owner alone; a script reads it with remoteSecret("%s")'
                  % (args.name.strip().lower(), SECRETS, args.name.strip().lower()))
            return 0
        if args.command == 'hook':
            if not os.path.isdir(args.kit):
                raise KitError('no folder %s' % args.kit)
            body = content_type = None
            if args.body:
                try:
                    with open(args.body, 'rb') as f:
                        body = f.read()
                except OSError as e:
                    raise KitError('%s cannot be read: %s' % (args.body, e))
                content_type = args.content_type or ('application/json' if args.body.lower().endswith('.json') else None)
            status, answer, made = hook(args.url, args.kit, args.secret, args.scheme, body, args.id, args.header,
                                        args.encoding, args.prefix, content_type)
            if made:
                print('sent the delivery %s' % made)
            print('%d %s' % (status, answer[:2000].decode('utf-8', 'replace')))
            if status == 401:
                print('the page did not take the signature: its log says why (the secret, the scheme or the header)')
            return 0 if status == 200 else 1
        if args.command == 'shared':
            if not os.path.isdir(args.kit):
                raise KitError('no folder %s' % args.kit)
            errors, warnings = shared(args.kit, args.out, args.web_path, args.private_path, args.engine_path)
            report(errors, warnings)
            if errors:
                print('%d thing%s wrong: nothing was written' % (len(errors), '' if len(errors) == 1 else 's'))
                return 1
            print('wrote %s: its SHARED-HOSTING.txt has the steps' % args.out)
            return 0
        if args.command == 'backup':
            print('wrote %s (%d records)' % (args.out, backup(args.state, args.out)))
            return 0
        if args.command == 'restore':
            count, removed, before = restore(args.state, args.source, args.replace)
            print('put back %d record%s' % (count, '' if count == 1 else 's')
                  + (', removed %d' % removed if args.replace else ''))
            if before:
                print('what was there before is in ' + before)
            return 0
        if args.command == 'probe':
            errors, warnings, notes = probe(args.url, args.name, args.kit)
            for line in notes:
                print('ok: ' + line)
            report(errors, warnings)
            print('%d thing%s wrong' % (len(errors), '' if len(errors) == 1 else 's') if errors else 'nothing wrong seen from outside')
            return 1 if errors else 0
        if args.command == 'provider':
            if not os.path.isdir(args.kit):
                raise KitError('no folder %s' % args.kit)
            try:
                httpd = provider(args.kit, args.hook, args.port, log=lambda line: print(line, file=sys.stderr))
            except OSError as e:
                raise KitError('port %d cannot be listened on (%s): give another with --port' % (args.port, e))
            site = urllib.parse.urlsplit(args.hook)
            print('The stand-in payment provider is at %s  (Ctrl+C stops it).' % httpd.state.address)
            print('It takes no card and moves no money. Its events go to %s.' % args.hook)
            print('For the shop sample, %s says:' % os.path.join(args.kit, 'private', 'shop-settings.txt'))
            print('    site: %s://%s' % (site.scheme, site.netloc))
            print('    provider: %s' % httpd.state.address)
        else:
            httpd = server(args.kit, args.engine, args.port, log=lambda line: print(line, file=sys.stderr))
    except KitError as e:
        print('remote_kit: %s' % e, file=sys.stderr)
        return 2
    if args.command == 'serve':
        print('http://127.0.0.1:%d/  (Ctrl+C stops it)' % httpd.server_address[1])
    try:
        httpd.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        httpd.server_close()
    return 0


if __name__ == '__main__':
    sys.exit(main())
