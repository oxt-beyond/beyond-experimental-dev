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

"""Check a server zip (tools/oxt/package_server.py) as a web server uses it:
the engine runs pages as a CGI program, and what LiveCode Community's
server scripts rely on gives the results it gave there.

  python3 tools/ci/server_check.py --zip FILE [--platform P]
      [--apache auto|yes|no] [--work DIR] [--log FILE] [--repo DIR]

The zip is extracted to a neutral folder (--work, default a temporary
one), with the Unix modes it stores, and its layout checked: the engine
(oxt-beyond-server, and the same file as livecode-community-server, its
name up to 0.2.9), externals/ (revdb, revxml, revzip), drivers/
(dbsqlite, dbmysql, dbpostgresql, dbodbc), README.txt and the licence
files. Then the pages
of PAGES are written to a site folder and each case of CASES requested:

  cgi     the engine started as a CGI program, as Apache's mod_cgi or IIS
          start it: the request in the environment (GATEWAY_INTERFACE,
          REQUEST_METHOD, QUERY_STRING, CONTENT_TYPE, CONTENT_LENGTH,
          HTTP_COOKIE, DOCUMENT_ROOT, PATH_TRANSLATED, SCRIPT_FILENAME...)
          and the body on standard input; every platform
  apache  the same cases through a real Apache httpd (a configuration of
          its own on a free local port, mod_cgi and mod_actions, the
          "AddHandler livecode-script .lc" and "Action" lines of the zip's
          README), when one is installed (apache2 or httpd, with its
          modules where Debian, Ubuntu or Fedora keep them); --apache yes
          fails when there is none, auto skips it; then requests that
          name the engine itself (/livecode-cgi/<engine>/<path>), which
          the README's set-up must refuse, by both of its names, and,
          through a second Apache with the set-up the README gave up to
          0.2.9, that the hole they close is there to see; then every
          case again through a third Apache whose "Action" names the
          engine's old name, as a set-up made for an earlier zip does

A case is a request (method, query, form or multipart body, cookies) and
the checks on the answer: the status, headers and body. They cover the
page syntax (<?lc ?> blocks and literal text), $_GET, $_GET_RAW, $_POST,
$_POST_RAW, $_FILES with the uploaded file's contents, forms that say
less of a file than a browser does, $_COOKIE,
$_SERVER, put header, put new header, a "Status:" header, put cookie
with its attributes, include and require, start session and $_SESSION
over two requests, a session's cookie name, lifetime and end, characters of
a query and a cookie that nobody escaped, what "put
content", "put markup", "put unicode" and "put binary" write, the
outputTextEncoding and outputLineEndings, the errorMode (a script error
shown in the page, then hidden), revDB with SQLite, revXML and revZip
loaded from externals/ and drivers/, and the colors in a picture that a
page makes of a card. On Linux and macOS a page that names
the engine on its first line ("#!") is also run as a program of its own,
as fcgiwrap and Apache's ExecCGI do. On the command line it checks the
version, the $# and $0... variables, errors on standard error and quit's
exit status, that a script run by the engine's old name answers as by
its new one, and that "encrypt" works without settings for OpenSSL and
goes by those of the file that OPENSSL_CONF names. And a form of which the
web server hands on only the first bytes gives the page an error that it
can catch, whatever it does with $_POST first.

And scripts that are no pages, as a service or a cron job runs them: they
open sockets and listen for others, with messages and without, and read
from a program. On Linux the engine's own tests of sockets and programs
(tests/lcs) run too. "get url" gets https addresses of servers with
certificates of their own (not on macOS). On Linux it does so on what
looks to it like other systems, as each keeps what it trusts somewhere
else, and a script waits where there is no GLib, and no /proc, as in a
container. Some of that needs root, or a sudo that asks for nothing.

The results these pin are the engine's as it was when the checks were
written, which is LiveCode Community's: a change that alters one is a
change for every server script that relies on it (CONTRIBUTING.md,
"Keeping old stacks working").

Each result is logged (PASS/FAIL with what was wanted and what came);
the exit status is the number of failed checks (at most 100), or 101
when the zip could not be checked at all. Under GitHub Actions every
failure is an ::error:: annotation and a table goes to the job summary.

Only the Python 3 standard library is used.
"""

import argparse
import collections
import concurrent.futures
import glob
import hashlib
import os
import re
import shutil
import socket
import stat
import subprocess
import sys
import tempfile
import threading
import time
import urllib.error
import urllib.request
import uuid
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, '..', '..'))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(REPO, 'tools', 'oxt'))
import memcheck_tests  # noqa: E402
import package_server  # noqa: E402

TIMEOUT = 60
# How many session ids the session check sends to be read back
SESSION_IDS = 25
GHA = os.environ.get('GITHUB_ACTIONS') == 'true'

# The pages of the site. {sessions} is replaced by the session folder.
PAGES = collections.OrderedDict([
    ('hello.lc', 'before <?lc put "hello" && the version ?> after <?lc put 6 * 7 ?>.\n'),
    ('get.lc', '<?lc\n'
               'put "name=" & $_GET["name"] & ";" & return\n'
               'put "two=" & $_GET["two"] & ";" & return\n'
               'put "keys=" & the number of lines of the keys of $_GET & ";" & return\n'
               'put "raw=" & $_GET_RAW & ";" & return\n'
               'put "method=" & $_SERVER["REQUEST_METHOD"] & ";" & return\n'
               'put "query=" & $_SERVER["QUERY_STRING"] & ";" & return\n'
               'put "root=" & ($_SERVER["DOCUMENT_ROOT"] is not empty) & ";" & return\n'
               '?>'),
    ('post.lc', '<?lc\n'
                'put "a=" & $_POST["a"] & ";" & return\n'
                'put "b=" & $_POST["b"] & ";" & return\n'
                'put "raw=" & $_POST_RAW & ";" & return\n'
                'put "method=" & $_SERVER["REQUEST_METHOD"] & ";" & return\n'
                '?>'),
    ('upload.lc', '<?lc\n'
                  'put "field=" & $_POST["note"] & ";" & return\n'
                  'put "name=" & $_FILES["doc"]["name"] & ";" & return\n'
                  'put "type=" & $_FILES["doc"]["type"] & ";" & return\n'
                  'put "size=" & $_FILES["doc"]["size"] & ";" & return\n'
                  'put "error=" & $_FILES["doc"]["error"] & ";" & return\n'
                  'put "exists=" & (there is a file $_FILES["doc"]["filename"]) & ";" & return\n'
                  'put "data=" & url ("binfile:" & $_FILES["doc"]["filename"]) & ";" & return\n'
                  '?>'),
    ('headers.lc', '<?lc\n'
                   'put header "Content-Type: text/plain; charset=utf-8"\n'
                   'put new header "X-OXT-Check: one"\n'
                   'put new header "X-OXT-Check-Two: two"\n'
                   'put secure httponly cookie "flavour" for "/" with "ginger"\n'
                   'put cookie "plain" with "yes"\n'
                   'put "cookie=" & $_COOKIE["incoming"] & ";" & return\n'
                   '?>'),
    ('status.lc', '<?lc\nput header "Status: 404 Not Found"\nput "gone"\n?>'),
    ('inc.lc', '<?lc\nfunction oxtGreet pWho\n  return "hello" && pWho\nend oxtGreet\n?>'),
    ('include.lc', '<?lc\ninclude "inc.lc"\nput oxtGreet("include") & ";" & return\n?>'),
    ('lib.lc', '<?lc\nfunction oxtLib pWho\n  return "from the library to" && pWho\nend oxtLib\n?>'),
    # Files that end where the start of a comment or of a tag may have been
    # met: nothing behind a file's last character is read for the rest of it
    # (scriptpt.cpp, OXTScriptPoint::next)
    ('ends-text.lc', '<?lc put 1 ?>ab'),
    ('ends-comment.lc', 'a <!-'),
    ('ends-tag.lc', 'b <?'),
    ('ends-lc.lc', 'c <?l'),
    ('ends-rev.lc', 'd <?re'),
    ('ends-livecode.lc', 'e <?livecod'),
    ('ends.lc', '<?lc\n'
                'repeat for each item tEnd in "text,comment,tag,lc,rev,livecode"\n'
                '  put "["\n'
                '  include "ends-" & tEnd & ".lc"\n'
                '  put "]"\n'
                'end repeat\n'
                '?>'),
    # require loads a file once however often it is asked: the second
    # require of lib.lc used to crash the engine (srvscript.cpp, Include)
    ('require.lc', '<?lc\nrequire "lib.lc"\nput oxtLib("one") & ";" & return\n'
                   'require "lib.lc"\nput oxtLib("two") & ";" & return\n?>'),
    ('session.lc', '<?lc\n'
                   'set the sessionSavePath to "{sessions}"\n'
                   'start session\n'
                   'add 1 to $_SESSION["count"]\n'
                   'put "count=" & $_SESSION["count"] & ";" & return\n'
                   'put "id=" & (the sessionID is not empty) & ";" & return\n'
                   'put "incoming=" & $_COOKIE["LCSESSION"] & ";" & return\n'
                   'stop session\n'
                   '?>'),
    # The session cookie's opt-in attributes (0.2.8): off until a script
    # sets them, read back as set, and a value that is none of SameSite's
    # refused
    # (the cookie goes out with the headers, at the page's first output,
    # so the session starts before the page puts anything: the Windows
    # engine had sent its headers by "start session" otherwise)
    ('cookieattrs.lc', '<?lc\n'
                       'local tOut\n'
                       'set the sessionSavePath to "{sessions}"\n'
                       'put "defaults=" & the sessionCookieSecure & "," & the sessionCookieSameSite & ";" & return into tOut\n'
                       'set the sessionCookieSecure to true\n'
                       'set the sessionCookieSameSite to "Lax"\n'
                       'put "set=" & the sessionCookieSecure & "," & the sessionCookieSameSite & ";" & return after tOut\n'
                       'try\n'
                       '  set the sessionCookieSameSite to "sideways"\n'
                       '  put "bad=taken;" & return after tOut\n'
                       'catch tError\n'
                       '  put "bad=refused;" & return after tOut\n'
                       'end try\n'
                       'put "after=" & the sessionCookieSameSite & ";" & return after tOut\n'
                       'start session\n'
                       'stop session\n'
                       'put tOut\n'
                       '?>'),
    # The sessionStrictMode (0.2.9): off until a script sets it; when it is
    # on, start session takes the id a request's cookie names only for a
    # session there is (run_cases)
    ('strict.lc', '<?lc\n'
                  'local tDefault\n'
                  'put the sessionStrictMode into tDefault\n'
                  'set the sessionSavePath to "{sessions}"\n'
                  'set the sessionStrictMode to true\n'
                  'start session\n'
                  'add 1 to $_SESSION["count"]\n'
                  'put "default=" & tDefault & ";" & return\n'
                  'put "strict=" & the sessionStrictMode & ";" & return\n'
                  'put "count=" & $_SESSION["count"] & ";" & return\n'
                  'stop session\n'
                  '?>'),
    # A request that starts a session, says the session's id in a file and
    # holds the session until another file appears (or 20 seconds have
    # passed), so that a second request of the same session can come in
    # while the first still has it (run_overlap)
    ('hold.lc', '<?lc\n'
                'set the sessionSavePath to "{sessions}"\n'
                'if $_GET["strict"] is "true" then set the sessionStrictMode to true\n'
                'start session\n'
                'put the sessionID into URL ("file:{sessions}/hold.id")\n'
                'repeat 400 times\n'
                '  if there is a file "{sessions}/hold.go" then exit repeat\n'
                '  wait 50 milliseconds\n'
                'end repeat\n'
                'add 1 to $_SESSION["count"]\n'
                'put "count=" & $_SESSION["count"] & ";" & return\n'
                'stop session\n'
                '?>'),
    # Values as $_GET, $_POST and $_COOKIE decode them, each as the hex of
    # its bytes, so that a CR shows
    ('decode.lc', '<?lc\n'
                  'local tHex\n'
                  'repeat for each item tKey in "a,b,c,d"\n'
                  '  get binaryDecode("H*", $_GET[tKey], tHex)\n'
                  '  put tKey & "=" & tHex & ";" & return\n'
                  'end repeat\n'
                  'get binaryDecode("H*", $_POST["p"], tHex)\n'
                  'put "p=" & tHex & ";" & return\n'
                  'get binaryDecode("H*", $_COOKIE["k"], tHex)\n'
                  'put "k=" & tHex & ";" & return\n'
                  '?>'),
    # The cookies a request sent, as the page reads them
    ('cookies.lc', '<?lc\n'
                   'put "session=" & $_COOKIE["LCSESSION"] & ";" & return\n'
                   'put "one=" & $_COOKIE["one"] & ";" & return\n'
                   '?>'),
    ('utf8.lc', '<?lc\nput header "Content-Type: text/plain; charset=utf-8"\n'
                'set the outputTextEncoding to "utf-8"\n'
                'put "caf" & numToCodepoint(233) & " " & numToCodepoint(0x263A)\n?>'),
    # Text with a character that the output's encoding has (an e acute) and
    # two that it has not (a euro in ISO 8859-1, a Chinese one in all)
    ('encodings.lc', '<?lc\nlocal tText, tEncoding\n'
                     'put "caf" & numToCodepoint(233) & "-" & numToCodepoint(8364) & "-" & numToCodepoint(0x4E2D) & "!" into tText\n'
                     'repeat for each item tEncoding in "iso-8859-1,windows-1252,macroman,utf-8,native"\n'
                     'set the outputTextEncoding to tEncoding\n'
                     'put tEncoding & "=" & tText & ";" & return\n'
                     'put tEncoding & "-markup="\nput markup "<b>" & tText & "</b>"\nput ";" & return\n'
                     'put tEncoding & "-content="\nput content "<b>" & tText & "</b>"\nput ";" & return\n'
                     'end repeat\n?>'),
    # An emoji is one character, also when it is not the first one of a text
    ('emoji.lc', '<?lc\nlocal tText, tEncoding\n'
                 'put "a" & numToCodepoint(0x1F600) & "b" & numToCodepoint(0x1F600) into tText\n'
                 'repeat for each item tEncoding in "iso-8859-1,windows-1252,macroman,utf-8"\n'
                 'set the outputTextEncoding to tEncoding\n'
                 'put tEncoding & "="\nput tText\nput ";" & return\n'
                 'put tEncoding & "-markup="\nput markup tText\nput ";" & return\n'
                 'put tEncoding & "-content="\nput content tText\nput ";" & return\n'
                 'end repeat\n?>'),
    # Signs that Windows and Mac keep in one byte, as a euro and a dash, and
    # that take three in UTF-8. More of them than the engine writes at once
    ('signs.lc', '<?lc\nlocal tText, tCode, tEncoding\n'
                 'repeat for each item tCode in "8364,8216,8217,8220,8221,8211,8212,8226,8230,8482"\n'
                 'put numToCodepoint(tCode) after tText\nend repeat\n'
                 'repeat 3\nput tText & "." after tText\nend repeat\n'
                 'repeat for each item tEncoding in "iso-8859-1,windows-1252,macroman,utf-8"\n'
                 'set the outputTextEncoding to tEncoding\n'
                 'put tEncoding & "="\nput tText\nput ";" & return\n'
                 'put tEncoding & "-markup="\nput markup tText\nput ";" & return\n'
                 'put tEncoding & "-content="\nput content tText\nput ";" & return\n'
                 'end repeat\n?>'),
    # Letters with accents, each of which is an entity where the encoding has
    # none of them. The engine has room for some at once, and ended at one more:
    # at a thousand, but also at the three of a Hebrew letter with its vowel
    # sign, where it was the 61st to 63rd letter
    ('accents.lc', '<?lc\nlocal tText, tEncoding\n'
                   'put "xa" into tText\n'
                   'repeat 1000\nput numToCodepoint(0x0301) after tText\nend repeat\n'
                   'put "y" after tText\n'
                   'repeat for each item tEncoding in "iso-8859-1,windows-1252,macroman,utf-8"\n'
                   'set the outputTextEncoding to tEncoding\n'
                   'put tEncoding & "="\nput tText\nput ";" & return\n'
                   'put tEncoding & "-markup="\nput markup tText\nput ";" & return\n'
                   'put tEncoding & "-content="\nput content tText\nput ";" & return\n'
                   'end repeat\n'
                   'set the outputTextEncoding to "windows-1252"\n'
                   'put numToCodepoint(0x05E9) & numToCodepoint(0x05BC) & numToCodepoint(0x05C1) & '
                   'numToCodepoint(0x05B8) into tText\n'
                   'put "places="\n'
                   'repeat 70\nput markup tText\nput "." before tText\nend repeat\n'
                   'put ";" & return\n?>'),
    # What the debugger looks at can be the page, which is no handler. The
    # engine crashed when a script asked for the debugContext then, or when
    # another script was compiled
    ('debug.lc', '<?lc\n'
                 'local tPage\n'
                 'put "the page" into tPage\n'
                 'create stack "Other"\n'
                 'on oxtDebug\n'
                 '  set the debugContext to 1\n'
                 '  put "context=" & the debugContext & ";" & return\n'
                 '  set the script of stack "Other" to "function oxtOther" & return & "return tPage" & return & "end oxtOther"\n'
                 '  put "other=" & value("oxtOther()", stack "Other") & ";" & return\n'
                 '  debugDo "put 5 into tPage"\n'
                 'end oxtDebug\n'
                 'oxtDebug\n'
                 'put "page=" & tPage & ";" & return\n'
                 '?>'),
    # What a page may put, in UTF-8: as it is, "content" with the characters
    # that mean something in HTML written out, "markup", each of them given
    # as UTF-16 too, and bytes
    ('puts.lc', '<?lc\n'
                'local tText\n'
                'put "caf" & numToCodepoint(233) & numToCodepoint(0x263A) & " <b> &" into tText\n'
                'set the outputTextEncoding to "utf-8"\n'
                'put "plain=" & tText & ";" & return\n'
                'put "content="\nput content tText\nput ";" & return\n'
                'put "markup="\nput markup tText\nput ";" & return\n'
                'put "unicode="\nput unicode textEncode(tText, "UTF-16")\nput ";" & return\n'
                'put "unicodecontent="\nput unicode content textEncode(tText, "UTF-16")\nput ";" & return\n'
                'put "unicodemarkup="\nput unicode markup textEncode(tText, "UTF-16")\nput ";" & return\n'
                'put "binary="\nput binary "<" & numToByte(233) & numToByte(0) & numToByte(200)\nput ";" & return\n'
                '?>'),
    # The line ends of what a page puts (and of bytes: none are changed)
    ('lineends.lc', '<?lc\n'
                    'set the outputLineEndings to "crlf"\n'
                    'put "crlf=a" & return & "b;" & return\n'
                    'put "content="\nput content "a" & return & "b;" & return\n'
                    'put "binary="\nput binary "a" & numToByte(10) & "b;"\nput return\n'
                    'set the outputLineEndings to "cr"\n'
                    'put "cr=a" & return & "b;" & return\n'
                    'set the outputLineEndings to "lf"\n'
                    'put "lf=a" & return & "b;" & return\n'
                    '?>'),
    # A page that reads what was sent to it itself: to a text, some
    # characters, to the end. (Nothing is left then, nor for $_POST_RAW)
    ('stdin.lc', '<?lc\n'
                 'read from stdin until return\n'
                 'put "line=" & it & ";" & return\n'
                 'read from stdin for 3\n'
                 'put "three=" & it & ";" & return\n'
                 'read from stdin until "z"\n'
                 'put "toz=" & it & ";" & return\n'
                 'read from stdin until eof\n'
                 'put "rest=" & it & ";" & return\n'
                 'read from stdin until eof\n'
                 'put "nothing=" & it & "," & the result & ";" & return\n'
                 '?>'),
    # The settings of a page read back, by every name an encoding has, and
    # names that are none
    ('settings.lc', '<?lc\n'
                    'local tOut, tLine, tSettings\n'
                    'put "session=" & the sessionCookieName & "," & the sessionLifetime & "," & the sessionID & ";" & return after tOut\n'
                    'put "errormode=" & the errorMode & ";" & return after tOut\n'
                    'repeat for each item tName in "windows-1252,windows,macintosh,macroman,mac,iso-8859-1,linux,utf-8,utf8"\n'
                    '  set the outputTextEncoding to tName\n'
                    '  put tName & "=" & the outputTextEncoding & ";" & return after tOut\n'
                    'end repeat\n'
                    'repeat for each item tName in "lf,cr,crlf"\n'
                    '  set the outputLineEndings to tName\n'
                    '  put tName & "=" & the outputLineEndings & ";" & return after tOut\n'
                    'end repeat\n'
                    'set the sessionSavePath to "{sessions}"\n'
                    'set the sessionLifetime to 120\n'
                    'set the sessionCookieName to "OXTNAME"\n'
                    'set the sessionID to "0123456789ABCDEF"\n'
                    'put "set=" & the sessionCookieName & "," & the sessionLifetime & "," & the sessionID & ";" & return after tOut\n'
                    'put "savepath=" & (the sessionSavePath is "{sessions}") & ";" & return after tOut\n'
                    'repeat for each item tName in "outputTextEncoding,outputLineEndings,errorMode,sessionLifetime"\n'
                    '  try\n'
                    '    do "set the" && tName && "to" && quote & "sideways" & quote\n'
                    '    put "bad" & tName & "=taken;" & return after tOut\n'
                    '  catch tError\n'
                    '    put "bad" & tName & "=refused;" & return after tOut\n'
                    '  end try\n'
                    'end repeat\n'
                    'put tOut\n'
                    '?>'),
    # A session with a cookie name of the page's own, that ends with the
    # page ("stop session") or for good ("delete session"), or by itself
    # when its lifetime is over (run_cases)
    ('ownsession.lc', '<?lc\n'
                      'local tOut\n'
                      'set the sessionSavePath to "{sessions}"\n'
                      'set the sessionCookieName to "OXTNAME"\n'
                      'if $_GET["life"] is not empty then set the sessionLifetime to $_GET["life"]\n'
                      'start session\n'
                      'add 1 to $_SESSION["count"]\n'
                      'put "count=" & $_SESSION["count"] & ";" & return into tOut\n'
                      'if $_GET["delete"] is "true" then\n'
                      '  delete session\n'
                      'else\n'
                      '  stop session\n'
                      'end if\n'
                      'put "idafter=" & the sessionID & ";" & return after tOut\n'
                      'put tOut\n'
                      '?>'),
    ('error.lc', '<?lc\nput "before;"\nput 1 / 0\n?>'),
    ('quiet.lc', '<?lc\nset the errorMode to "quiet"\nput "before;"\nput 1 / 0\n?>'),
    ('externals.lc', '<?lc\n'
                     'local tDb, tTree, tZip, tData\n'
                     'put revOpenDatabase("sqlite", ":memory:") into tDb\n'
                     'put "db=" & (tDb is an integer) & ";" & return\n'
                     'revExecuteSQL tDb, "create table t (x integer, y text)"\n'
                     'revExecuteSQL tDb, "insert into t values (42, ' "'forty-two'" ')"\n'
                     'put "query=" & revDataFromQuery(",", return, tDb, "select x, y from t") & ";" & return\n'
                     'revCloseDatabase tDb\n'
                     'put revXMLCreateTree("<a><b>xml</b></a>", false, true, false) into tTree\n'
                     'put "xml=" & revXMLNodeContents(tTree, "/a/b") & ";" & return\n'
                     'revXMLDeleteTree tTree\n'
                     'put "{sessions}/check.zip" into tZip\n'
                     'revZipOpenArchive tZip, "write"\n'
                     'put "zipped" into tData\n'
                     'revZipAddItemWithData tZip, "inside.txt", "tData"\n'
                     'revZipCloseArchive tZip\n'
                     'revZipOpenArchive tZip, "read"\n'
                     'put "zip=" & revZipEnumerateItems(tZip) & ";" & return\n'
                     'revZipCloseArchive tZip\n'
                     'delete file tZip\n'
                     '?>'),
    # The MySQL and PostgreSQL drivers set themselves up and fail to
    # connect (nothing listens on port 1). On macOS the MySQL driver's setup
    # called an empty OpenSSL stub and the server crashed in its first
    # revOpenDatabase (neville, openxtalk.org p=27719): the page then never
    # reached its end. With TLS asked for, the answer is a connection error
    # where the server has OpenSSL, or "Unable to load SSL library" where
    # it has none; never a crash.
    ('netdb.lc', '<?lc\n'
                 'put "mysql=" & revOpenDatabase("mysql", "127.0.0.1:1", "db", "u", "p") & ";" & return\n'
                 'put "mysqltls=" & revOpenDatabase("mysql", "127.0.0.1:1", "db", "u", "p", true) & ";" & return\n'
                 'put "postgresql=" & line 1 of revOpenDatabase("postgresql", "127.0.0.1:1", "db", "u", "p") & ";" & return\n'
                 'put "end=true;" & return\n'
                 '?>'),
    # A picture that a page makes of a card whose parts have no color of
    # their own: a field with words, a combo box, a button and a line. A
    # place of each is put as its red, green and blue, and of the field the
    # darkest and the lightest place. On a Mac all of it was black up to
    # 0.2.10, the words too: there the system says its colors only to a
    # program with windows, or to one that says for which appearance it
    # asks (mac-theme.mm)
    ('picture.lc', '<?lc\n'
                   'local tPicture, tPixels, tDark, tLight\n'
                   'create stack "Pictured"\n'
                   'set the defaultStack to "Pictured"\n'
                   'set the rect of stack "Pictured" to 0,0,200,200\n'
                   'create field "Words"\n'
                   'set the rect of field "Words" to 10,10,110,60\n'
                   'set the textSize of field "Words" to 30\n'
                   'set the text of field "Words" to "MMMM"\n'
                   'create button "Combo"\n'
                   'set the style of button "Combo" to "menu"\n'
                   'set the menuMode of button "Combo" to "comboBox"\n'
                   'set the rect of button "Combo" to 10,80,110,110\n'
                   'create button "Plain"\n'
                   'set the rect of button "Plain" to 10,120,110,150\n'
                   'create graphic "Line"\n'
                   'set the style of graphic "Line" to "line"\n'
                   'set the lineSize of graphic "Line" to 6\n'
                   'set the points of graphic "Line" to "20,180" & return & "100,180"\n'
                   'export snapshot from rect "0,0,200,200" of this card to tPicture as PNG\n'
                   'create image "Seen"\n'
                   'set the text of image "Seen" to tPicture\n'
                   'put the imageData of image "Seen" into tPixels\n'
                   'put "size=" & the width of image "Seen" & "x" & the height of image "Seen" & ";" & return\n'
                   'function ColorAt pX, pY\n'
                   '  local tNone, tRed, tGreen, tBlue\n'
                   '  get binaryDecode("CCCC", byte (pY * 200 + pX) * 4 + 1 to (pY * 200 + pX) * 4 + 4 of tPixels, '
                   'tNone, tRed, tGreen, tBlue)\n'
                   '  return tRed & "," & tGreen & "," & tBlue\n'
                   'end ColorAt\n'
                   'put "card=" & ColorAt(160, 20) & ";" & return\n'
                   'put "combo=" & ColorAt(30, 105) & ";" & return\n'
                   'put "button=" & ColorAt(60, 145) & ";" & return\n'
                   'put "line=" & ColorAt(60, 180) & ";" & return\n'
                   'put 255 into tDark\n'
                   'put 0 into tLight\n'
                   'repeat with tY = 14 to 50\n'
                   '  repeat with tX = 14 to 100\n'
                   '    get item 2 of ColorAt(tX, tY)\n'
                   '    put min(it, tDark) into tDark\n'
                   '    put max(it, tLight) into tLight\n'
                   '  end repeat\n'
                   'end repeat\n'
                   'put "words=" & tDark & ";" & return\n'
                   'put "field=" & tLight & ";" & return\n'
                   '?>'),
])

Request = collections.namedtuple('Request', 'page method query body content_type cookie')


def request(page, method='GET', query='', body=b'', content_type='', cookie=''):
    return Request(page, method, query, body, content_type, cookie)


def multipart(fields, files):
    boundary = '----oxtcheck' + uuid.uuid4().hex
    out = b''
    for name, value in fields:
        out += ('--%s\r\nContent-Disposition: form-data; name="%s"\r\n\r\n%s\r\n'
                % (boundary, name, value)).encode()
    for name, filename, ctype, data in files:
        out += ('--%s\r\nContent-Disposition: form-data; name="%s"; filename="%s"\r\n'
                'Content-Type: %s\r\n\r\n' % (boundary, name, filename, ctype)).encode() + data + b'\r\n'
    out += ('--%s--\r\n' % boundary).encode()
    return out, 'multipart/form-data; boundary=%s' % boundary


def form(*parts):
    """A multipart form as no browser sends it: each part is what its header
    says, as it is, and its data."""
    out = b''.join(('--oxtcheck\r\n%s\r\n\r\n' % header).encode() + data + b'\r\n'
                   for header, data in parts)
    return out + b'--oxtcheck--\r\n', 'multipart/form-data; boundary=oxtcheck'


def form_request(page, *parts):
    body, content_type = form(*parts)
    return request(page, method='POST', body=body, content_type=content_type)


NOTE = ('Content-Disposition: form-data; name="note"', b'a note')
UPLOAD_BODY, UPLOAD_TYPE = multipart([('note', 'a note')],
                                     [('doc', 'report.txt', 'text/plain', b'uploaded\x00bytes')])

# What puts.lc puts, and the same as the content of a page
PUT_TEXT = 'caf\u00e9\u263a <b> &'.encode('utf-8')
PUT_CONTENT = 'caf\u00e9\u263a &lt;b&gt; &amp;'.encode('utf-8')

# What signs.lc puts: a euro, quotation marks, dashes, a bullet, three dots and
# a trade mark, 87 characters with the points between them
SIGNS = '\u20ac\u2018\u2019\u201c\u201d\u2013\u2014\u2022\u2026\u2122'
for _ in range(3):
    SIGNS += SIGNS + '.'
# A color of picture.lc, as its red, green and blue or as one of them
LIGHT = re.compile(r'^(1[6-9]\d|2\d\d)(,(1[6-9]\d|2\d\d))*$')
DARK = re.compile(r'^\d\d?(,\d\d?)*$')
ENCODING_NAMES = ('windows-1252', 'windows', 'macintosh', 'macroman', 'mac', 'iso-8859-1', 'linux', 'utf-8', 'utf8')

# (name, request, checks): a check is (what, function(response) -> value,
# wanted); a response has status, headers ([(name, value)]) and body
# (bytes). Results LiveCode Community's server gave; see the docstring.
CASES = [
    ('page syntax', request('hello.lc'), [
        ('body', lambda r: r.body_text(), re.compile(r'^before hello 9\.\d+\.\d+\S* after 42\.\s*$')),
        ('content type', lambda r: r.header('Content-Type'), re.compile(r'^text/html')),
        ('status', lambda r: r.status, 200)]),
    ('$_GET', request('get.lc', query='name=a%20b+c&two=2&two=3&flag'), [
        ('name', lambda r: r.field('name'), 'a b c'),
        ('two', lambda r: r.field('two'), '3'),
        ('keys', lambda r: r.field('keys'), '3'),
        ('raw', lambda r: r.field('raw'), 'name=a%20b+c&two=2&two=3&flag'),
        ('method', lambda r: r.field('method'), 'GET'),
        ('query', lambda r: r.field('query'), 'name=a%20b+c&two=2&two=3&flag'),
        ('document root', lambda r: r.field('root'), 'true')]),
    ('$_POST', request('post.lc', method='POST', body=b'a=b%20c&b=%C3%A9',
                       content_type='application/x-www-form-urlencoded'), [
        ('a', lambda r: r.field('a'), 'b c'),
        ('b (bytes, not decoded)', lambda r: r.field_bytes('b'), b'\xc3\xa9'),
        ('raw', lambda r: r.field('raw'), 'a=b%20c&b=%C3%A9'),
        ('method', lambda r: r.field('method'), 'POST')]),
    ('$_FILES', request('upload.lc', method='POST', body=UPLOAD_BODY, content_type=UPLOAD_TYPE), [
        ('field', lambda r: r.field('field'), 'a note'),
        ('name', lambda r: r.field('name'), 'report.txt'),
        ('type', lambda r: r.field('type'), 'text/plain'),
        ('size', lambda r: r.field('size'), '14'),
        ('error', lambda r: r.field('error'), ''),
        ('temporary file', lambda r: r.field('exists'), 'true'),
        ('contents', lambda r: r.field_bytes('data'), b'uploaded\x00bytes')]),
    # Forms that say less of a part than a browser does, as a program can send
    # them (srvcgi.cpp, srvmultipart.cpp). The type of a file is optional
    # (RFC 7578, 4.4) and is then empty; a part that says no name, a file or
    # a field, is passed over, and the page has the others
    ('$_FILES without a type', form_request('upload.lc', NOTE, (
        'Content-Disposition: form-data; name="doc"; filename="report.txt"', b'bytes')), [
            ('the page ran', lambda r: r.status, 200),
            ('field', lambda r: r.field('field'), 'a note'),
            ('name', lambda r: r.field('name'), 'report.txt'),
            ('type', lambda r: r.field('type'), ''),
            ('size', lambda r: r.field('size'), '5'),
            ('contents', lambda r: r.field_bytes('data'), b'bytes')]),
    ('$_FILES: a file without a name of its field', form_request('upload.lc', (
        'Content-Disposition: form-data; filename="report.txt"\r\nContent-Type: text/plain', b'bytes'), NOTE), [
            ('the page ran', lambda r: r.status, 200),
            ('no file', lambda r: r.field('name'), ''),
            ('the field after it', lambda r: r.field('field'), 'a note'),
            ('to its end', lambda r: r.field('data'), '')]),
    ('a field without a name', form_request(
        'upload.lc', ('Content-Disposition: form-data', b'bytes'), NOTE), [
            ('the page ran', lambda r: r.status, 200),
            ('the field after it', lambda r: r.field('field'), 'a note')]),
    ('a form whose quotation mark does not end', form_request(
        'upload.lc', ('Content-Disposition: form-data; name="note', b'a note')), [
            ('the page ran', lambda r: r.status, 200),
            ('field', lambda r: r.field('field'), 'a note')]),
    ('a form whose last parameter is a name alone', form_request(
        'upload.lc', ('Content-Disposition: form-data; name="note"; flag', b'a note')), [
            ('the page ran', lambda r: r.status, 200),
            ('field', lambda r: r.field('field'), 'a note')]),
    ('headers and cookies', request('headers.lc', cookie='incoming=from%20browser; other=1'), [
        ('content type', lambda r: r.header('Content-Type'), 'text/plain; charset=utf-8'),
        ('new header', lambda r: r.header('X-OXT-Check'), 'one'),
        ('second new header', lambda r: r.header('X-OXT-Check-Two'), 'two'),
        ('cookie in', lambda r: r.field('cookie'), 'from browser'),
        ('secure cookie', lambda r: r.cookie('flavour'), re.compile(
            r'^flavour=ginger;.*Path=/;.*Secure; HttpOnly$')),
        ('plain cookie', lambda r: r.cookie('plain'), re.compile(r'^plain=yes(;|$)')),
        # a cookie put with no path or domain goes without either, not
        # with "Path=; Domain=", for which Python's http.cookiejar
        # dropped it (a browser ignores an empty one)
        ('plain cookie: no empty Path or Domain',
         lambda r: [a for a in session_attributes(r.cookie('plain')) if a in ('path=', 'domain=')], [])]),
    # The last cookie of the header, whose end is the header's end, read
    # whole: the engine's cookie parser read one byte past the header and
    # dropped the value's last character when that byte was a space, so
    # now and then a session's second request came with an id one
    # character short (Windows, 8 Nov 2026). run_session asks it again
    # with ids of its own, as the session check does
    ('last cookie whole', request('cookies.lc', cookie='LCSESSION=0123456789ABCDEF0123456789ABCDEF'), [
        ('the value', lambda r: r.field('session'), '0123456789ABCDEF0123456789ABCDEF')]),
    ('cookie header ending in "; "', request('cookies.lc', cookie='one=abc; '), [
        ('the value', lambda r: r.field('one'), 'abc')]),
    # URL decoding (srvcgi.cpp, cgi_unescape_url). A "%" with no two hex
    # digits after it, after two bytes copied as they were, made the
    # decoder read four gigabytes past its data, and the engine exited on
    # signal 11 before the page put anything (0.2.8, a query, a form or a
    # cookie). What a value decodes to is as it was: the escape is
    # dropped, and an encoded CR LF keeps its CR (the decoder means to drop
    # it, but its count of the bytes is not the data's length, so it rarely
    # does; of eight, only the first loses it). Those results are LiveCode
    # Community's, and pages rely on them.
    ('URL decoding: $_GET', request('decode.lc', query='a=ab%zzz&b=%0Aab%zzz&c=x%0D%0Ay&d=' + '%0D%0A' * 8), [
        ('the page ran', lambda r: r.status, 200),
        ('"ab%zzz"', lambda r: r.field('a'), '61627a'),
        ('"%0Aab%zzz"', lambda r: r.field('b'), '0a61627a'),
        ('"x%0D%0Ay" (the CR kept)', lambda r: r.field('c'), '780d0a79'),
        ('eight "%0D%0A" (the first CR dropped)', lambda r: r.field('d'), '0a' + '0d0a' * 7)]),
    ('URL decoding: $_POST', request('decode.lc', method='POST', body=b'p=ab%zzz',
                                     content_type='application/x-www-form-urlencoded'), [
        ('the page ran', lambda r: r.status, 200),
        ('"ab%zzz"', lambda r: r.field('p'), '61627a')]),
    ('URL decoding: $_COOKIE', request('decode.lc', cookie='k=ab%zzz'), [
        ('the page ran', lambda r: r.status, 200),
        ('"ab%zzz"', lambda r: r.field('k'), '61627a')]),
    ('Status header', request('status.lc'), [
        ('status', lambda r: r.status, 404),
        ('body', lambda r: r.body_text().strip(), 'gone')]),
    ('include', request('include.lc'), [
        ('a handler of the included file', lambda r: r.body_text().strip(), 'hello include;')]),
    ('files that end in a comment\'s or a tag\'s first characters', request('ends.lc'), [
        ('each as it is', lambda r: r.body_text().strip(), '[1ab][a <!-][b <?][c <?l][d <?re][e <?livecod]')]),
    ('require twice', request('require.lc'), [
        ('the page ran to its end', lambda r: r.body_text().split(), ['from', 'the', 'library', 'to', 'one;',
                                                                   'from', 'the', 'library', 'to', 'two;'])]),
    ('outputTextEncoding', request('utf8.lc'), [
        ('bytes', lambda r: r.body.strip(), 'café ☺'.encode('utf-8'))]),
    ('what an encoding has not', request('encodings.lc'), [
        (encoding + kind, lambda r, name=encoding + kind: r.field_bytes(name), wanted)
        for encoding, e_acute, euro in (('iso-8859-1', b'\xe9', None), ('windows-1252', b'\xe9', b'\x80'),
                                        ('macroman', b'\x8e', b'\xdb'),
                                        ('utf-8', b'\xc3\xa9', b'\xe2\x82\xac'))
        for kind, wanted in (
            ('', b'caf' + e_acute + b'-' + (euro or b'?') + b'-' +
             (b'\xe4\xb8\xad' if encoding == 'utf-8' else b'?') + b'!'),
            ('-markup', b'<b>caf' + e_acute + b'-' + (euro or b'&#8364;') + b'-' +
             (b'\xe4\xb8\xad' if encoding == 'utf-8' else b'&#20013;') + b'!</b>'),
            ('-content', b'&lt;b&gt;caf' + e_acute + b'-' + (euro or b'&#8364;') + b'-' +
             (b'\xe4\xb8\xad' if encoding == 'utf-8' else b'&#20013;') + b'!&lt;/b&gt;'))]),
    ('emoji', request('emoji.lc'), [
        (encoding + kind, lambda r, name=encoding + kind: r.field_bytes(name),
         'a\U0001f600b\U0001f600'.encode('utf-8') if encoding == 'utf-8' else wanted)
        for encoding in ('iso-8859-1', 'windows-1252', 'macroman', 'utf-8')
        for kind, wanted in (('', b'a?b?'), ('-markup', b'a&#128512;b&#128512;'), ('-content', b'a&#128512;b&#128512;'))]),
    ('signs of Windows and Mac', request('signs.lc'), [
        (encoding + kind, lambda r, name=encoding + kind: r.field_bytes(name),
         SIGNS.encode(codec, 'xmlcharrefreplace' if kind else 'replace'))
        for encoding, codec in (('iso-8859-1', 'iso-8859-1'), ('windows-1252', 'cp1252'),
                                ('macroman', 'mac_roman'), ('utf-8', 'utf-8'))
        for kind in ('', '-markup', '-content')]),
    ('letters with many accents', request('accents.lc'), [
        ('three of them at each place', lambda r: r.field_bytes('places'),
         b''.join(b'.' * n + b'&#1513;&#1468;&#1473;&#1464;' for n in range(70)))] + [
        (encoding + kind, lambda r, name=encoding + kind: r.field_bytes(name),
         ('xa' + '\u0301' * 1000 + 'y').encode('utf-8') if encoding == 'utf-8' else wanted)
        for encoding in ('iso-8859-1', 'windows-1252', 'macroman', 'utf-8')
        for kind, wanted in (('', b'x?y'), ('-markup', b'x&#97;' + b'&#769;' * 1000 + b'y'),
                             ('-content', b'x&#97;' + b'&#769;' * 1000 + b'y'))]),
    ('what a page puts', request('puts.lc'), [
        ('text', lambda r: r.field_bytes('plain'), PUT_TEXT),
        ('content', lambda r: r.field_bytes('content'), PUT_CONTENT),
        ('markup', lambda r: r.field_bytes('markup'), PUT_TEXT),
        ('unicode', lambda r: r.field_bytes('unicode'), PUT_TEXT),
        ('unicode content', lambda r: r.field_bytes('unicodecontent'), PUT_CONTENT),
        ('unicode markup', lambda r: r.field_bytes('unicodemarkup'), PUT_TEXT),
        ('binary', lambda r: r.field_bytes('binary'), b'<\xe9\x00\xc8')]),
    ('outputLineEndings', request('lineends.lc'), [
        ('crlf', lambda r: r.field_bytes('crlf'), b'a\r\nb'),
        ('crlf in content', lambda r: r.field_bytes('content'), b'a\r\nb'),
        ('bytes are left as they are', lambda r: r.field_bytes('binary'), b'a\nb'),
        ('cr', lambda r: r.field_bytes('cr'), b'a\rb'),
        ('lf', lambda r: r.field_bytes('lf'), b'a\nb')]),
    ('settings', request('settings.lc'), [
        ('session, at first', lambda r: r.field('session'), 'LCSESSION,1440,'),
        ('errorMode, at first', lambda r: r.field('errormode'), 'inline'),
        ('names of encodings', lambda r: [r.field(n) for n in ENCODING_NAMES],
         ['windows-1252'] * 2 + ['macintosh'] * 3 + ['iso-8859-1'] * 2 + ['utf-8'] * 2),
        ('names of line ends', lambda r: [r.field(n) for n in ('lf', 'cr', 'crlf')], ['lf', 'cr', 'crlf']),
        ('session, once set', lambda r: r.field('set'), 'OXTNAME,120,0123456789ABCDEF'),
        ('sessionSavePath', lambda r: r.field('savepath'), 'true'),
        ('names that are none', lambda r: [r.field('bad' + n) for n in (
            'outputTextEncoding', 'outputLineEndings', 'errorMode', 'sessionLifetime')], ['refused'] * 4)]),
    ('read from stdin', request('stdin.lc', method='POST', body=b'line one\nabcxyz rest\nlast',
                                content_type='text/plain'), [
        ('until return', lambda r: r.field('line'), re.compile(r'^line one\s+$')),
        ('for 3', lambda r: r.field('three'), 'abc'),
        ('until a text', lambda r: r.field('toz'), 'xyz'),
        ('until eof', lambda r: line_ends(r.field('rest') or ''), ' rest\nlast'),
        ('at the end', lambda r: r.field('nothing'), ',eof')]),
    ('script error shown', request('error.lc'), [
        ('status', lambda r: r.status, 200),
        ('output before the error', lambda r: r.body_text().startswith('before;'), True),
        ('error in the page', lambda r: 'divide by zero' in r.body_text(), True),
        ('the page named', lambda r: 'error.lc' in r.body_text(), True)]),
    ('errorMode quiet', request('quiet.lc'), [
        ('no error in the page', lambda r: 'divide by zero' in r.body_text(), False),
        ('output before the error', lambda r: r.body_text().startswith('before;'), True)]),
    ('the debugger looks at the page', request('debug.lc'), [
        ('the debugContext', lambda r: r.field('context'), re.compile(r'^stack "[^"]*debug\.lc",\d+$')),
        ('another script compiled then', lambda r: r.field('other'), 'the page'),
        ('debugDo', lambda r: r.field('page'), '5'),
        ('status', lambda r: r.status, 200)]),
    ('externals and drivers', request('externals.lc'), [
        ('revDB with SQLite', lambda r: r.field('db'), 'true'),
        ('query', lambda r: r.field('query'), '42,forty-two'),
        ('revXML', lambda r: r.field('xml'), 'xml'),
        # The engine writes the return after the item as its platform's
        # line end (see field_bytes): what is checked is one item, then
        # one line end.
        ('revZip (one line per item)', lambda r: line_ends((r.field('zip') or '')), 'inside.txt\n')]),
    ('MySQL and PostgreSQL drivers', request('netdb.lc'), [
        ('the page ran to its end', lambda r: r.field('end'), 'true'),
        ('MySQL says it cannot connect', lambda r: r.field('mysql'), re.compile(r"(?is).*can't connect")),
        ('MySQL with TLS says why it cannot', lambda r: r.field('mysqltls'),
         re.compile(r"(?is).*(can't connect|unable to load ssl library|ssl connection error|tls)")),
        ('PostgreSQL says it cannot connect', lambda r: r.field('postgresql'), re.compile(r'(?is).*(could not connect|connection refused)'))]),
    ('a picture of a card', request('picture.lc'), [
        ('its size', lambda r: r.field('size'), '200x200'),
        ('the card is light', lambda r: r.field('card'), LIGHT),
        ('a combo box is light', lambda r: r.field('combo'), LIGHT),
        ('a button is light', lambda r: r.field('button'), LIGHT),
        ('a field is light', lambda r: r.field('field'), LIGHT),
        ('and its words are dark', lambda r: r.field('words'), DARK),
        ('a line is dark', lambda r: r.field('line'), DARK)]),
]


def line_ends(text):
    """Text with every line end, CR LF, CR or LF, written as LF."""
    return text.replace('\r\n', '\n').replace('\r', '\n')


class Response(object):
    def __init__(self, status, headers, body):
        self.status, self.headers, self.body = status, headers, body

    def header(self, name):
        for k, v in self.headers:
            if k.lower() == name.lower():
                return v
        return None

    def cookie(self, name):
        for k, v in self.headers:
            if k.lower() == 'set-cookie' and v.startswith(name + '='):
                return v
        return None

    def body_text(self):
        return self.body.decode('latin-1')

    def field_bytes(self, name):
        """The bytes between "name=" and ";" on a line of the body. A
        line ends as the engine writes "return" on its platform: LF on
        Linux, CR LF on Windows and CR on macOS (as LiveCode's server
        engines did), so all three end a line here."""
        m = re.search(rb'(?:^|(?<=[\r\n]))' + re.escape(name.encode()) + rb'=(.*?);(?=[\r\n]|$)', self.body, re.S)
        return m.group(1) if m else None

    def field(self, name):
        v = self.field_bytes(name)
        return None if v is None else v.decode('latin-1')

    def describe(self):
        head = ', '.join('%s: %s' % h for h in self.headers)
        return 'status %s; headers %s; body %r' % (self.status, head, self.body[:400])


def parse_cgi(out):
    """A CGI program's output: headers, a blank line, the body."""
    m = re.search(rb'\r?\n\r?\n', out)
    if not m:
        return Response(None, [], out)
    headers = []
    for line in re.split(rb'\r?\n', out[:m.start()]):
        if b':' in line:
            k, v = line.split(b':', 1)
            headers.append((k.decode('latin-1').strip(), v.decode('latin-1').strip()))
    status = 200
    for k, v in headers:
        if k.lower() == 'status':
            status = int(v.split()[0])
    return Response(status, headers, out[m.end():])


def base_env():
    """What a web server passes on besides the request: the system's
    variables a program needs to start (Windows needs SYSTEMROOT)."""
    keep = ('PATH', 'SYSTEMROOT', 'SystemRoot', 'TEMP', 'TMP', 'TMPDIR', 'WINDIR', 'COMSPEC', 'LANG')
    return {k: os.environ[k] for k in keep if k in os.environ}


class CgiTransport(object):
    name = 'cgi'

    def __init__(self, engine, www, wrapper=()):
        self.engine, self.www, self.wrapper = engine, www, list(wrapper)

    def send(self, req):
        page = os.path.join(self.www, req.page)
        env = base_env()
        env.update({
            'GATEWAY_INTERFACE': 'CGI/1.1', 'SERVER_PROTOCOL': 'HTTP/1.1', 'SERVER_SOFTWARE': 'server_check.py',
            'SERVER_NAME': 'localhost', 'SERVER_PORT': '80', 'REMOTE_ADDR': '127.0.0.1',
            'REQUEST_METHOD': req.method, 'QUERY_STRING': req.query,
            'REQUEST_URI': '/' + req.page + ('?' + req.query if req.query else ''),
            'SCRIPT_NAME': '/livecode-cgi/' + os.path.basename(self.engine), 'PATH_INFO': '/' + req.page,
            'PATH_TRANSLATED': page, 'SCRIPT_FILENAME': page, 'DOCUMENT_ROOT': self.www,
            'HTTP_HOST': 'localhost', 'REDIRECT_STATUS': '200'})
        if req.body:
            env['CONTENT_LENGTH'] = str(len(req.body))
            env['CONTENT_TYPE'] = req.content_type
        if req.cookie:
            env['HTTP_COOKIE'] = req.cookie
        return run_cgi(self.wrapper + [self.engine], env, req.body, self.www)


def run_cgi(argv, env, body, cwd):
    p = subprocess.run(argv, input=body, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                       env=env, cwd=cwd, timeout=TIMEOUT)
    r = parse_cgi(p.stdout)
    r.returncode, r.stderr = p.returncode, p.stderr
    return r


APACHE_MODULE_DIRS = ('/usr/lib/apache2/modules', '/usr/lib64/httpd/modules', '/usr/lib/httpd/modules',
                      '/usr/libexec/apache2', '/opt/homebrew/lib/httpd/modules', '/usr/local/lib/httpd/modules')
APACHE_MODULES = ('mpm_prefork', 'authz_core', 'mime', 'alias', 'cgi', 'actions', 'unixd', 'log_config')


def find_apache():
    """(httpd program, modules folder) or None."""
    for exe in ('apache2', 'httpd'):
        path = shutil.which(exe) or next((p for p in ('/usr/sbin/' + exe,) if os.path.isfile(p)), None)
        if not path:
            continue
        for d in APACHE_MODULE_DIRS:
            if os.path.isfile(os.path.join(d, 'mod_cgi.so')) and os.path.isfile(os.path.join(d, 'mod_actions.so')):
                return path, d
    return None


def free_port():
    s = socket.socket()
    s.bind(('127.0.0.1', 0))
    port = s.getsockname()[1]
    s.close()
    return port


# The engine folder's access line in the README's Apache set-up: only a
# request Apache has passed on itself (mod_actions' Action, which sets
# REDIRECT_STATUS) may run the engine. Up to 0.2.9 the README granted the
# folder to everyone, so /livecode-cgi/<engine>/<any path> ran the engine
# on any file of the site: a page was run where a rule would have refused
# it, and any other file came back as it is (.htaccess, a file that
# FilesMatch or a password kept out). run_direct asks for both.
ENGINE_ACCESS = 'Require env REDIRECT_STATUS'
# A file of the site that the site's own rule refuses, and its contents
PRIVATE_FILE = 'private.txt'
PRIVATE_TEXT = 'oxt-private-3f1c9a not for visitors\n'


class ApacheTransport(object):
    """A throw-away Apache with the configuration the zip's README gives."""
    name = 'apache'

    def __init__(self, httpd, modules, server_dir, www, work, log, guarded=True, name='apache', engine=None):
        """guarded=False writes the engine folder's access line as the
        README gave it up to 0.2.9 ("Require all granted"), which lets a
        request name the engine itself (run_direct). engine is the name
        the Action line runs (package_server.OLD_ENGINE: a set-up made
        for the name of up to 0.2.9)."""
        self.httpd, self.www, self.log, self.name = httpd, www, log, name
        self.root = os.path.join(work, name)
        os.makedirs(self.root, exist_ok=True)
        self.port = free_port()
        loads = []
        for m in APACHE_MODULES:
            path = os.path.join(modules, 'mod_%s.so' % m)
            if os.path.isfile(path):
                loads.append('LoadModule %s_module "%s"' % (m, path))
            elif m not in ('unixd', 'log_config'):
                raise CheckError('Apache has no mod_%s in %s' % (m, modules))
        user = ''
        if hasattr(os, 'geteuid') and os.geteuid() == 0:
            # Apache refuses to serve as root; the site must be readable
            user = 'User nobody\nGroup %s\n' % ('nogroup' if _group_exists('nogroup') else 'nobody')
        self.conf = os.path.join(self.root, 'httpd.conf')
        with open(self.conf, 'w') as f:
            f.write('\n'.join(loads) + '\n' + user + '''
ServerRoot "{root}"
ServerName localhost
Listen 127.0.0.1:{port}
PidFile "{root}/httpd.pid"
ErrorLog "{root}/error.log"
DocumentRoot "{www}"
TypesConfig /dev/null
<Directory />
    AllowOverride None
    Require all denied
</Directory>
ScriptAlias /livecode-cgi/ "{server}/"
<Directory "{server}">
    Options +ExecCGI
    {engine_access}
</Directory>
<Directory "{www}">
    Options +ExecCGI
    Require all granted
    AddHandler livecode-script .lc
    Action livecode-script /livecode-cgi/{engine}
    <Files "{private}">
        Require all denied
    </Files>
</Directory>
'''.format(root=self.root, port=self.port, www=www, server=server_dir, engine=engine or package_server.ENGINE,
           engine_access=ENGINE_ACCESS if guarded else 'Require all granted', private=PRIVATE_FILE))
        self.out = open(os.path.join(self.root, 'output.log'), 'wb')
        self.proc = subprocess.Popen([httpd, '-f', self.conf, '-DFOREGROUND'],
                                     stdout=self.out, stderr=subprocess.STDOUT,
                                     # Apache signals its process group when it stops
                                     start_new_session=True)
        deadline = time.time() + 20
        while time.time() < deadline:
            if self.proc.poll() is not None:
                raise CheckError('Apache stopped at once: %s' % self.error_log())
            try:
                socket.create_connection(('127.0.0.1', self.port), timeout=1).close()
                return
            except OSError:
                time.sleep(0.2)
        self.close()
        raise CheckError('Apache did not start listening on port %d' % self.port)

    def error_log(self):
        text = ''
        for name in ('output.log', 'error.log'):
            try:
                with open(os.path.join(self.root, name), encoding='latin-1') as f:
                    text += f.read()[-3000:]
            except OSError:
                pass
        return text

    def get(self, path):
        """A GET of a path of the server's own, not of a page."""
        return self.send(request(path.lstrip('/')))

    def send(self, req):
        url = 'http://127.0.0.1:%d/%s%s' % (self.port, req.page, '?' + req.query if req.query else '')
        r = urllib.request.Request(url, data=req.body if req.method == 'POST' else None, method=req.method)
        if req.body:
            r.add_header('Content-Type', req.content_type)
        if req.cookie:
            r.add_header('Cookie', req.cookie)
        opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
        try:
            with opener.open(r, timeout=TIMEOUT) as resp:
                return Response(resp.status, list(resp.headers.items()), resp.read())
        except urllib.error.HTTPError as e:
            return Response(e.code, list(e.headers.items()), e.read())

    def close(self):
        if self.proc.poll() is None:
            self.proc.terminate()
            try:
                self.proc.wait(10)
            except subprocess.TimeoutExpired:
                self.proc.kill()
                self.proc.wait(10)
        self.out.close()


def _group_exists(name):
    try:
        import grp
        grp.getgrnam(name)
        return True
    except (ImportError, KeyError):
        return False


class CheckError(Exception):
    pass


class Results(object):
    def __init__(self, log):
        self.log, self.rows = log, []

    def add(self, where, what, ok, detail=''):
        self.rows.append((where, what, ok, detail))
        self.log('%s  %s: %s%s' % ('PASS' if ok else 'FAIL', where, what, '' if ok else ' - ' + detail))
        if not ok and GHA:
            print('::error title=Server check::%s: %s - %s' % (where, what, detail[:500]))

    @property
    def failed(self):
        return sum(1 for r in self.rows if not r[2])


def matches(value, wanted):
    if hasattr(wanted, 'match'):
        return isinstance(value, str) and wanted.match(value) is not None
    return value == wanted


def session_attributes(cookie):
    """The attributes of a Set-Cookie value after its name=value, lower
    case, without their values' spaces."""
    return [a.strip().lower() for a in (cookie or '').split(';')[1:]]


def files_named(root, part, but_under=None):
    """Every file or folder under root whose name contains part, except
    those under but_under."""
    found = []
    for folder, dirs, files in os.walk(root):
        if but_under and os.path.abspath(folder).startswith(os.path.abspath(but_under)):
            continue
        found += [os.path.join(folder, n) for n in dirs + files if part in n]
    return found


def run_overlap(transport, sessions, hold, second_page, cookie='', meanwhile=None):
    """Two requests of one session at a time: hold.lc (the request hold)
    starts a session and keeps it until told to go on, and a second request
    of second_page with that session's id comes in meanwhile. meanwhile,
    if given, is called with the session's id and whether the second request
    is still waiting, before the first is told to go on. Gives the two
    answers (a Response, or the error sending raised), the session's id and
    the seconds both took."""
    id_file = os.path.join(sessions, 'hold.id')
    go_file = os.path.join(sessions, 'hold.go')
    for name in (id_file, go_file):
        if os.path.exists(name):
            os.remove(name)
    answers = {}

    def send(key, req):
        try:
            answers[key] = transport.send(req)
        except (OSError, subprocess.SubprocessError, ValueError) as e:
            answers[key] = e

    started = time.monotonic()
    first = threading.Thread(target=send, args=('first', hold))
    first.start()
    sid = ''
    while not sid and first.is_alive() and time.monotonic() < started + TIMEOUT:
        try:
            with open(id_file) as f:
                sid = f.read().strip()
        except OSError:
            pass
        time.sleep(0.05)
    second = threading.Thread(target=send, args=('second', request(second_page, cookie='LCSESSION=' + sid)))
    if sid:
        second.start()
        # it looks the session up and waits for the first request's lock
        # on the session file; give it time to get there
        second.join(2)
    if meanwhile is not None:
        meanwhile(sid, sid != '' and second.is_alive())
    with open(go_file, 'w'):
        pass
    first.join(TIMEOUT + 5)
    if sid:
        second.join(TIMEOUT + 5)
    return answers.get('first'), answers.get('second'), sid, time.monotonic() - started


def run_overlaps(transport, results, where, sessions):
    """Two requests of one session at a time (a page's two calls at once)
    each waited for the other until the web server ended one: the second
    held the session index while it waited for the first's session file,
    and the first needed the index to end. Now the second waits for the
    first to finish with the session and goes on from there. And in the
    sessionStrictMode a session a request has just made is one there is: a
    second request with its id while the first runs (the cookie goes out
    with the first output) takes it, where it used to get another id. And
    by default a second request of a session the first has just made goes
    on from what the first wrote too: it had read the session's expiry
    before it waited, when the session still had none, and started from an
    empty $_SESSION that it then wrote over the first's. And a second
    request whose session file was deleted before it had locked it (the
    clean-up at the end of another request deletes the file of a session
    just made and not yet ended, when nobody has it locked) opens it again,
    so that what it writes is in the session's file (not on Windows, where
    an open file is not deleted)."""
    def cookie_id(r):
        return (r.cookie('LCSESSION') or '').split(';')[0].split('=', 1)[-1]

    def describe(first, second, sid, took):
        def one(r):
            return r.describe() if isinstance(r, Response) else repr(r)
        return 'took %.1f s; id %r; first: %s; second: %s' % (took, sid, one(first), one(second))

    begun = transport.send(request('session.lc'))
    sid = cookie_id(begun)
    first, second, held, took = run_overlap(transport, sessions,
                                            request('hold.lc', cookie='LCSESSION=' + sid), 'session.lc')
    both = isinstance(first, Response) and isinstance(second, Response)
    results.add(where, 'two requests of one session at a time: both end, neither waits for the server to end it',
                both and took < TIMEOUT, describe(first, second, held, took))
    results.add(where, 'two requests of one session at a time: the second goes on from what the first wrote',
                both and held == sid and first.field('count') == '2' and second.field('count') == '3'
                and cookie_id(second) == sid, describe(first, second, held, took))

    first, second, held, took = run_overlap(transport, sessions, request('hold.lc'), 'session.lc')
    both = isinstance(first, Response) and isinstance(second, Response)
    results.add(where, 'two requests of a session the first has just made: the second goes on from what the first wrote',
                both and held != '' and cookie_id(first) == held and cookie_id(second) == held
                and first.field('count') == '1' and second.field('count') == '2' and took < TIMEOUT,
                describe(first, second, held, took))

    if os.name != 'nt':
        # The session's file is deleted while the first request has it and
        # the second has opened it and waits for its lock: the second then
        # locks a file that is no longer in the folder, as when the clean-up
        # deletes it between the second's open and its lock
        deleted = []

        def delete_session_file(sid, waiting):
            for name in glob.glob(os.path.join(sessions, '*_' + sid)) if sid else []:
                os.remove(name)
                deleted.append((name, waiting))

        first, second, held, took = run_overlap(transport, sessions, request('hold.lc'), 'session.lc',
                                                meanwhile=delete_session_file)
        third = None
        if held:
            try:
                third = transport.send(request('session.lc', cookie='LCSESSION=' + held))
            except (OSError, subprocess.SubprocessError, ValueError) as e:
                third = e
        all_three = all(isinstance(r, Response) for r in (first, second, third))
        results.add(where, 'a session file deleted before the second request locked it: the second opens it again, '
                    'and the next request goes on from what the second wrote',
                    all_three and len(deleted) == 1 and deleted[0][1] and cookie_id(second) == held
                    and (second.field('count') or '').isdigit()
                    and third.field('count') == str(int(second.field('count')) + 1) and took < TIMEOUT,
                    '%s; deleted %r; third: %s' % (describe(first, second, held, took), deleted,
                                                   third.describe() if isinstance(third, Response) else repr(third)))

    first, second, held, took = run_overlap(transport, sessions,
                                            request('hold.lc', query='strict=true',
                                                    cookie='LCSESSION=' + uuid.uuid4().hex.upper()), 'strict.lc')
    both = isinstance(first, Response) and isinstance(second, Response)
    results.add(where, 'sessionStrictMode: a second request while the first has the session it made takes it',
                both and held != '' and cookie_id(second) == held and second.field('count') == '2'
                and took < TIMEOUT, describe(first, second, held, took))


def run_cases(transport, results, work=None, sessions=None):
    for name, req, checks in CASES:
        where = '%s %s' % (transport.name, name)
        try:
            r = transport.send(req)
        except (OSError, subprocess.SubprocessError, ValueError) as e:
            results.add(where, 'request', False, str(e))
            continue
        for what, get, wanted in checks:
            try:
                value = get(r)
            except Exception as e:  # a check that cannot read the answer fails
                value = '<%s: %s>' % (type(e).__name__, e)
            ok = matches(value, wanted)
            want = 'matching %s' % wanted.pattern if hasattr(wanted, 'pattern') else repr(wanted)
            results.add(where, what, ok, 'wanted %s, got %r; %s' % (want, value, r.describe()))
    # Two requests of one session: the second sends the first's cookie
    where = '%s session' % transport.name
    try:
        first = transport.send(request('session.lc'))
        sid = None
        for k, v in first.headers:
            if k.lower() == 'set-cookie' and v.startswith('LCSESSION='):
                sid = v.split(';')[0]
        results.add(where, 'first request', first.field('count') == '1' and first.field('id') == 'true',
                    first.describe())
        results.add(where, 'session cookie (HttpOnly)', sid is not None and 'HttpOnly' in (first.cookie('LCSESSION') or ''),
                    first.describe())
        second = transport.send(request('session.lc', cookie=sid or ''))
        # (what the second request sent and what the page read of it, so
        # that a failure says whether the cookie arrived whole)
        sent = sid.split('=', 1)[1] if sid else ''
        read = second.field('incoming')
        results.add(where, 'second request sees the first', second.field('count') == '2',
                    'sent LCSESSION %r (%d characters), the page read %r (%s); %s'
                    % (sent, len(sent), read, 'none' if read is None else '%d characters' % len(read),
                       second.describe()))
        # Session ids as the engine makes them, each sent alone: every one
        # must be read whole (the byte past the header is whatever the
        # heap holds, so one request proves little)
        short = []
        for _ in range(SESSION_IDS):
            want = uuid.uuid4().hex.upper()
            got = transport.send(request('cookies.lc', cookie='LCSESSION=' + want)).field('session')
            if got != want:
                short.append('%s read as %r' % (want, got))
        results.add(where, 'every session id read whole (%d)' % SESSION_IDS, not short, '; '.join(short[:5]))
        # The session cookie as LiveCode sent it, until a script asks
        # for more: no Secure and no SameSite attribute
        attrs = session_attributes(first.cookie('LCSESSION'))
        results.add(where, 'session cookie has no Secure or SameSite attribute by default',
                    'secure' not in attrs and not [a for a in attrs if a.startswith('samesite')], first.describe())
        results.add(where, 'session cookie has no empty Path or Domain attribute',
                    first.cookie('LCSESSION') is not None and 'path=' not in attrs and 'domain=' not in attrs, first.describe())
        opted = transport.send(request('cookieattrs.lc'))
        attrs = session_attributes(opted.cookie('LCSESSION'))
        results.add(where, 'sessionCookieSecure and sessionCookieSameSite: off by default',
                    opted.field('defaults') == 'false,', opted.describe())
        results.add(where, 'sessionCookieSecure and sessionCookieSameSite: read back as set',
                    opted.field('set') == 'true,lax', opted.describe())
        results.add(where, 'sessionCookieSameSite: a value that is not one of its four is refused',
                    opted.field('bad') == 'refused' and opted.field('after') == 'lax', opted.describe())
        results.add(where, 'session cookie: Secure, SameSite=Lax and HttpOnly once set',
                    'secure' in attrs and 'samesite=lax' in attrs and 'httponly' in attrs, opted.describe())
        # A session ID that names a file outside the session folder (the
        # cookie is the browser's to write): the session gets a new ID,
        # and no file is made anywhere else. With "/" on every system;
        # with "\\" the ID is a file's name except on Windows, so there
        # only the files are looked at.
        for sep, quoted in (('/', '%2F'), ('\\', '%5C')):
            hostile = transport.send(request('session.lc', cookie='LCSESSION=..%s..%soxt-escape' % (quoted, quoted)))
            got = (hostile.cookie('LCSESSION') or '').split(';')[0].split('=', 1)[-1]
            if sep == '/' or os.name == 'nt':
                results.add(where, 'a session ID with %r in it: a new session, with an ID of the engine\'s' % sep,
                            hostile.field('count') == '1' and re.match(r'^[0-9A-F]{32}$', got) is not None,
                            hostile.describe())
            if work:
                outside = files_named(work, 'oxt-escape', but_under=sessions)
                results.add(where, 'a session ID with %r in it: no file outside the session folder' % sep,
                            not outside, ', '.join(outside))
        # A session ID a page chose (the cookie is the browser's to write):
        # by default start session takes it and makes a session under it,
        # as LiveCode did; in the sessionStrictMode the session gets an ID
        # of the engine's, and that session goes on as any other. (A new ID
        # for each request, so that none names a session made before.)
        chosen = uuid.uuid4().hex.upper()
        legacy = transport.send(request('session.lc', cookie='LCSESSION=' + chosen))
        got = (legacy.cookie('LCSESSION') or '').split(';')[0].split('=', 1)[-1]
        results.add(where, 'a session ID the engine never made: taken by default, as LiveCode took it',
                    legacy.field('count') == '1' and got == chosen, legacy.describe())
        chosen = uuid.uuid4().hex.upper()
        strict = transport.send(request('strict.lc', cookie='LCSESSION=' + chosen))
        got = (strict.cookie('LCSESSION') or '').split(';')[0].split('=', 1)[-1]
        results.add(where, 'sessionStrictMode: false by default, true once set',
                    (strict.field('default'), strict.field('strict')) == ('false', 'true'), strict.describe())
        results.add(where, 'sessionStrictMode: a session ID the engine never made gets one of the engine\'s',
                    strict.field('count') == '1' and got != chosen and re.match(r'^[0-9A-F]{32}$', got) is not None,
                    strict.describe())
        again = transport.send(request('strict.lc', cookie='LCSESSION=' + got))
        kept = (again.cookie('LCSESSION') or '').split(';')[0].split('=', 1)[-1]
        results.add(where, 'sessionStrictMode: the session it made goes on under its ID',
                    again.field('count') == '2' and kept == got, again.describe())
        # A session under a cookie name of the page's own: the page goes on
        # with it, deletes it, and starts again from nothing under its ID;
        # and one whose lifetime is over starts from nothing too
        own = transport.send(request('ownsession.lc'))
        sid = (own.cookie('OXTNAME') or '').split(';')[0]
        results.add(where, 'sessionCookieName: the cookie has it',
                    re.match(r'^OXTNAME=[0-9A-F]{32}$', sid) is not None and own.field('count') == '1', own.describe())
        gone = transport.send(request('ownsession.lc', query='delete=true', cookie=sid))
        ends = [v for k, v in gone.headers if k.lower() == 'set-cookie' and v.startswith('OXTNAME=EXPIRE;')]
        results.add(where, 'delete session: the page had the session, and its cookie is sent to end',
                    gone.field('count') == '2' and len(ends) == 1 and 'Expires=' in ends[0], gone.describe())
        results.add(where, 'stop session and delete session: the sessionID is empty',
                    (own.field('idafter'), gone.field('idafter')) == ('', ''), own.describe() + '; ' + gone.describe())
        after = transport.send(request('ownsession.lc', cookie=sid))
        results.add(where, 'delete session: nothing is left of it', after.field('count') == '1', after.describe())
        short = [transport.send(request('ownsession.lc', query='life=1', cookie=sid)).field('count')]
        time.sleep(2.1)
        short.append(transport.send(request('ownsession.lc', query='life=1', cookie=sid)).field('count'))
        results.add(where, 'sessionLifetime: a session starts from nothing when its time is over',
                    short == ['2', '1'], 'counts %s' % short)
        if sessions:
            run_overlaps(transport, results, where, sessions)
        # The session files and their index hold $_SESSION and every
        # visitor's address: their owner alone may read them (they were
        # readable by every user of the machine)
        if sessions and os.name != 'nt':
            kept = [n for n in os.listdir(sessions) if n == 'lcsessions.idx' or n.startswith('127.0.0.1_')]
            loose = ['%s %o' % (n, os.stat(os.path.join(sessions, n)).st_mode & 0o777) for n in kept
                     if os.stat(os.path.join(sessions, n)).st_mode & 0o077]
            results.add(where, 'session files and the index are private to their owner (%d files)' % len(kept),
                        len(kept) >= 2 and not loose, ', '.join(loose) or 'files: %s' % kept)
    except (OSError, subprocess.SubprocessError, ValueError) as e:
        results.add(where, 'requests', False, str(e))


# The requests run under Valgrind's memcheck by --memcheck: the cookie
# parser's cases, where it read past the end of the header (each request
# is a whole engine start under Valgrind, some seconds)
MEMCHECK_COOKIES = ('LCSESSION=0123456789ABCDEF0123456789ABCDEF', 'one=abc; ', 'one=abc; LCSESSION=x',
                    'one=abc;two', ' one = abc ')
# and the URL decoder's (srvcgi.cpp, cgi_unescape_url), where it read past
# its data after an encoded CR LF, and four gigabytes past it after a "%"
# with no hex digits
MEMCHECK_QUERIES = ('a=' + '%0D%0A' * 200, 'a=ab%zzz', 'a=%0Aab%zzz&b=x%0D%0Ay')
# and a form (srvcgi.cpp, cgi_compute_post_raw_var), whose bytes were not
# given back as they were got
MEMCHECK_FORMS = (b'p=ab%zzz',)
# and the end of a page, behind which its reader looked for the rest of a
# comment's or a tag's first characters
MEMCHECK_PAGES = ('ends.lc',)


def run_direct(transport, results, guarded=True):
    """Requests that name the engine itself rather than a page. Through
    the README's set-up each is refused (403) and no file comes back.
    With guarded=False, the set-up the README gave up to 0.2.9, the file
    the site refuses must come back through the engine: that the check
    sees the hole is what makes its passing through the README's set-up
    mean something. The engine is asked for by both its names: the old
    one is a second address of the same engine."""
    engine = '/livecode-cgi/' + package_server.ENGINE
    where = '%s direct' % transport.name

    def get(path):
        try:
            return transport.get(path)
        except (OSError, ValueError) as e:
            results.add(where, 'request %s' % path, False, str(e))
            return None

    r = get('/' + PRIVATE_FILE)
    if r is not None:
        results.add(where, 'the site refuses /%s itself (403)' % PRIVATE_FILE, r.status == 403, r.describe())
    if not guarded:
        r = get(engine + '/' + PRIVATE_FILE)
        if r is not None:
            results.add(where, 'the old set-up hands out %s through the engine (the check can see the hole)'
                        % PRIVATE_FILE, PRIVATE_TEXT.strip() in r.body_text(), r.describe())
        return
    old = '/livecode-cgi/' + package_server.OLD_ENGINE
    for path in (engine + '/' + PRIVATE_FILE, engine + '/hello.lc', engine, engine + '/',
                 old + '/' + PRIVATE_FILE, old + '/hello.lc', old):
        r = get(path)
        if r is None:
            continue
        results.add(where, '%s is refused (403) and hands out nothing' % path,
                    r.status == 403 and PRIVATE_TEXT.strip() not in r.body_text() and 'hello' not in r.body_text(),
                    r.describe())
    # and a page asked for as a page still runs
    r = get('/hello.lc')
    if r is not None:
        results.add(where, '/hello.lc still runs as a page', r.status == 200 and 'hello' in r.body_text(),
                    r.describe())


def memcheck_errors(stderr):
    """memcheck's reports in what the engine it ran wrote to its standard
    error, each as its first line and the two frames after it."""
    return [' / '.join(line.strip() for line in whole.splitlines()[:3])
            for _, whole in memcheck_tests.memcheck_reports(stderr.decode('utf-8', 'replace'))]


def run_memcheck(engine, www, valgrind, results):
    """The engine's cookie parsing and URL decoding, a form and the end of a
    page under memcheck: no request may give a report. The engine read one
    byte past the cookie header, and the session id of a request came one
    character short whenever that byte was a space (Windows, 8 Nov 2026); on
    Linux the byte is rarely one, so the read itself is what is checked."""
    requests = [('cookie %r' % cookie, request('cookies.lc', cookie=cookie), None) for cookie in MEMCHECK_COOKIES]
    requests += [('query %.40r' % query, request('decode.lc', query=query), 'a') for query in MEMCHECK_QUERIES]
    requests += [('form %.40r' % body, request('decode.lc', method='POST', body=body,
                                               content_type='application/x-www-form-urlencoded'), 'p')
                 for body in MEMCHECK_FORMS]
    requests += [('page %s' % page, request(page), None) for page in MEMCHECK_PAGES]
    transport = CgiTransport(engine, www, [valgrind, '-q'])
    for name, req, field in requests:
        try:
            r = transport.send(req)
        except (OSError, subprocess.SubprocessError) as e:
            results.add('memcheck', name, False, str(e))
            continue
        errors = memcheck_errors(r.stderr)
        results.add('memcheck', '%s: no report of a memory error' % name,
                    r.status is not None and (field is None or r.field(field) is not None) and not errors,
                    '; '.join(errors[:3]) or r.describe())


def run_command_line(engine, work, repo, results):
    where = 'command line'
    script = os.path.join(work, 'cli.lc')
    with open(script, 'w', newline='\n') as f:
        f.write('<?lc\nput "count=" & $# & ";" & return\nput "zero=" & $0 & ";" & return\n'
                'put "one=" & $1 & ";" & return\nput "version=" & the version & ";" & return\n'
                'put "environment=" & the environment & ";" & return\n?>')
    p = subprocess.run([engine, script, 'first', 'second'], stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                       env=base_env(), cwd=work, timeout=TIMEOUT)
    r = Response(None, [], p.stdout)
    want_version = engine_version(repo)
    results.add(where, 'exit status 0', p.returncode == 0, 'status %s, stderr %r' % (p.returncode, p.stderr[:300]))
    # LiveCode's numbering: the arguments after the script are $0, $1...
    results.add(where, '$# is 2', r.field('count') == '2', r.describe())
    results.add(where, '$0 and $1 are the arguments', (r.field('zero'), r.field('one')) == ('first', 'second'),
                r.describe())
    results.add(where, 'the version is %s...' % want_version,
                (r.field('version') or '').startswith(want_version), r.describe())
    results.add(where, 'the environment is server', r.field('environment') == 'server', r.describe())
    bad = os.path.join(work, 'bad.lc')
    with open(bad, 'w', newline='\n') as f:
        f.write('<?lc\nput 1 +\n?>')
    p = subprocess.run([engine, bad], stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=base_env(),
                       cwd=work, timeout=TIMEOUT)
    results.add(where, 'a compile error goes to standard error, status 0',
                p.returncode == 0 and p.stdout.strip() == b'' and b'bad expression' in p.stderr,
                'status %s, stdout %r, stderr %r' % (p.returncode, p.stdout[:200], p.stderr[:300]))
    quit_ = os.path.join(work, 'quit.lc')
    with open(quit_, 'w', newline='\n') as f:
        f.write('<?lc\nquit 3\n?>')
    p = subprocess.run([engine, quit_], stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=base_env(),
                       cwd=work, timeout=TIMEOUT)
    results.add(where, 'quit 3 exits with status 3', p.returncode == 3, 'status %s' % p.returncode)


def run_shebang(engine, www, results):
    """A page that names the engine on its first line, run as a CGI
    program itself (fcgiwrap; Apache with ExecCGI on the page): no
    PATH_TRANSLATED, the page in SCRIPT_FILENAME."""
    where = 'cgi #! page'
    page = os.path.join(www, 'direct.lc')
    with open(page, 'w', newline='\n') as f:
        # After a "#!" line the file is script throughout, without <?lc ?>
        f.write('#!%s\nput "direct=" & $_GET["q"] & ";"\n' % engine)
    os.chmod(page, 0o755)
    env = base_env()
    env.update({'GATEWAY_INTERFACE': 'CGI/1.1', 'REQUEST_METHOD': 'GET', 'QUERY_STRING': 'q=shebang',
                'SCRIPT_FILENAME': page, 'SCRIPT_NAME': '/direct.lc', 'DOCUMENT_ROOT': www})
    try:
        r = run_cgi([page], env, b'', www)
    except (OSError, subprocess.SubprocessError) as e:
        results.add(where, 'run', False, str(e))
        return
    results.add(where, 'the page runs as script, without its first line', r.body_text().strip() == 'direct=shebang;',
                r.describe())


# What run_env_bytes's page prints of the request
ENV_BYTES_PAGE = ('<?lc\nput "ran=yes;" & return\n'
                  'put "agent=" & the number of chars of $_SERVER["HTTP_USER_AGENT"] & ";" & return\n'
                  'put "code=" & codepointToNum(char 4 of $_SERVER["HTTP_USER_AGENT"]) & ";" & return\n'
                  'put "b=" & $_COOKIE["b"] & ";" & return\nput "q=" & $_GET["q"] & ";" & return\n?>')


def run_env_bytes(engine, www, results):
    """Requests whose variables hold bytes beyond ASCII, as a web server
    hands a header with an accented letter on (Linux and macOS: their
    servers pass bytes as they came). The Linux server read each
    variable in the system's encoding and stopped before the page ran,
    with no answer at all, when one was not text in it: UTF-8 under the
    C locale Apache (Debian's sets LANG=C) and systemd start programs
    with, or a byte that is no UTF-8 under any. One such header, or one
    such variable of the server's own, was enough."""
    where = 'cgi bytes'
    page = os.path.join(www, 'envbytes.lc')
    with open(page, 'w', newline='\n') as f:
        f.write(ENV_BYTES_PAGE)

    def run(lang, agent, cookie, extra=None):
        env = {k: v for k, v in base_env().items() if k != 'LANG'}
        env['LANG'] = lang
        env.update({'GATEWAY_INTERFACE': 'CGI/1.1', 'SERVER_PROTOCOL': 'HTTP/1.1', 'REQUEST_METHOD': 'GET',
                    'QUERY_STRING': 'q=2', 'REQUEST_URI': '/envbytes.lc?q=2', 'SCRIPT_NAME': '/envbytes.lc',
                    'PATH_INFO': '/envbytes.lc', 'PATH_TRANSLATED': page, 'SCRIPT_FILENAME': page,
                    'DOCUMENT_ROOT': www, 'REMOTE_ADDR': '127.0.0.1', 'REDIRECT_STATUS': '200'})
        env = {k.encode(): v.encode() for k, v in env.items()}
        env[b'HTTP_USER_AGENT'] = agent
        env[b'HTTP_COOKIE'] = cookie
        env.update(extra or {})
        try:
            return run_cgi([engine], env, b'', www)
        except (OSError, subprocess.SubprocessError) as e:
            return Response(None, [], repr(e).encode())

    def say(r):
        return 'exit %s, %s, stderr %r' % (getattr(r, 'returncode', None), r.describe(), getattr(r, 'stderr', b'')[:200])

    utf8 = 'caf\u00e9'.encode('utf-8')
    for lang, why in (('C', 'under the C locale'), ('C.UTF-8', 'under a UTF-8 locale, as before')):
        r = run(lang, utf8, b'a=' + utf8 + b'; b=1')
        results.add(where, 'a header and a cookie in UTF-8 %s: the page runs and reads them as text' % why,
                    r.field('ran') == 'yes' and r.field('agent') == '4' and r.field('code') == '233'
                    and r.field('b') == '1' and r.field('q') == '2', say(r))
    r = run('C', b'caf\xe9', b'a=caf\xe9; b=1')
    results.add(where, 'a header and a cookie with a byte that is no UTF-8: the page runs, and the rest of the '
                'request is read', r.field('ran') == 'yes' and r.field('b') == '1' and r.field('q') == '2', say(r))
    r = run('C', b'plain', b'b=1', {b'OXT_CHECK_NOTE': utf8})
    results.add(where, 'a variable of the server\'s own in UTF-8 under the C locale: the page runs',
                r.field('ran') == 'yes' and r.field('agent') == '5' and r.field('b') == '1', say(r))


def run_without_md5(engine, work, results):
    """OpenSSL makes the key for a password with MD5. Where its settings (here
    those of a file that leaves it with the older ciphers alone) have no MD5,
    "encrypt ... with password" is an error and encrypts nothing."""
    where = 'without MD5'
    script = os.path.join(work, 'password.lc')
    with open(script, 'w', newline='\n') as f:
        f.write('<?lc\nput "nothing" into it\n'
                'encrypt "text" using "bf" with password "secret" and salt "12345678"\n'
                'put "it=" & base64Encode(it) & ";" & return\nput "error=" & the result & ";" & return\n?>')
    settings = os.path.join(work, 'nomd5.cnf')
    with open(settings, 'w', newline='\n') as f:
        f.write('openssl_conf = all\n[all]\nalg_section = algorithms\n'
                '[algorithms]\ndefault_properties = provider=legacy\n')
    # (what comes back in base64: the text encrypted, then the word "nothing")
    for what, named, it, error in (
            ('with MD5 a password encrypts', None, 'U2FsdGVkX18xMjM0NTY3OCqlL8Ofhy85', ''),
            ('without it that is an error', settings, 'bm90aGluZw==', 'SSL error')):
        env = base_env()
        if named:
            env['OPENSSL_CONF'] = named
        p = subprocess.run([engine, script], stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=env,
                           cwd=work, timeout=TIMEOUT)
        r = Response(None, [], p.stdout)
        given = r.field('error') or ''
        results.add(where, what, r.field('it') == it and (error in given if error else given == ''),
                    r.describe())


# What run_no_document_root's page prints
NO_ROOT_PAGE = '<?lc\nput "ran=yes;" & return\nput "root=" & $_SERVER["DOCUMENT_ROOT"] & ";" & return\n?>'


def run_no_document_root(engine, www, results, windows):
    """Requests as IIS passes them to a CGI program: no DOCUMENT_ROOT,
    and no SCRIPT_FILENAME. The engine stopped before the page ran, with
    no answer at all (IIS's 502.2), for want of DOCUMENT_ROOT. Now the
    page runs and its root is its path less its address (SCRIPT_NAME),
    when the one ends with the other, and empty when it does not. A
    request that has DOCUMENT_ROOT keeps the root it gave."""
    where = 'cgi no document root'
    sub = os.path.join(www, 'noroot')
    os.makedirs(sub, exist_ok=True)
    for folder in (www, sub):
        with open(os.path.join(folder, 'noroot.lc'), 'w', newline='\n') as f:
            f.write(NO_ROOT_PAGE)

    def run(page, script_name, root=None):
        env = base_env()
        env.update({'GATEWAY_INTERFACE': 'CGI/1.1', 'SERVER_PROTOCOL': 'HTTP/1.1',
                    'SERVER_SOFTWARE': 'Microsoft-IIS/10.0', 'REQUEST_METHOD': 'GET', 'QUERY_STRING': '',
                    'SCRIPT_NAME': script_name, 'PATH_INFO': script_name, 'PATH_TRANSLATED': page,
                    'REMOTE_ADDR': '127.0.0.1'})
        if root is not None:
            env['DOCUMENT_ROOT'] = root
        try:
            return run_cgi([engine], env, b'', www)
        except (OSError, subprocess.SubprocessError) as e:
            return Response(None, [], repr(e).encode())

    def say(r):
        return 'exit %s, %s, stderr %r' % (getattr(r, 'returncode', None), r.describe(), getattr(r, 'stderr', b'')[:200])

    def same(got, wanted):
        # The engine writes a Windows path with forward slashes, and
        # Windows names a file in any case
        if got is None:
            return False
        if windows:
            return got.replace('\\', '/').lower() == wanted.replace('\\', '/').lower()
        return got == wanted

    page = os.path.join(www, 'noroot.lc')
    r = run(page, '/noroot.lc')
    results.add(where, 'no DOCUMENT_ROOT: the page runs, and its root is the folder its address starts from',
                r.field('ran') == 'yes' and same(r.field('root'), www), say(r))
    r = run(os.path.join(sub, 'noroot.lc'), '/noroot/noroot.lc')
    results.add(where, 'no DOCUMENT_ROOT, a page in a folder: its root is the same folder',
                r.field('ran') == 'yes' and same(r.field('root'), www), say(r))
    r = run(page, '/elsewhere/noroot.lc')
    results.add(where, 'no DOCUMENT_ROOT, an address the path does not end with: the page runs, with no root',
                r.field('ran') == 'yes' and r.field('root') == '', say(r))
    if windows:
        r = run(page, '/NoRoot.LC')
        results.add(where, 'no DOCUMENT_ROOT, the address in another case (Windows): the same root',
                    r.field('ran') == 'yes' and same(r.field('root'), www), say(r))
    r = run(page, '/noroot.lc', root=sub)
    results.add(where, 'a DOCUMENT_ROOT given is kept as given', r.field('ran') == 'yes' and r.field('root') == sub,
                say(r))


# What run_body_in_pieces's page prints of the body
PIECES_PAGE = ('<?lc\nlocal tHex\nput "len=" & the number of bytes of $_POST_RAW & ";" & return\n'
               'get binaryDecode("H*", md5Digest($_POST_RAW), tHex)\nput "md5=" & tHex & ";" & return\n?>')


def run_body_in_pieces(engine, www, results):
    """A body that comes through the pipe a piece at a time, as IIS
    gives one over 48 KB and as a slow client's comes. On Windows a read
    of a pipe gives what has come so far, and each read was put at the
    start of $_POST_RAW, over the one before: the body was spoiled. (On
    Linux and macOS one read waits for all of it, so this passes on the
    released engine there too.)"""
    where = 'cgi body in pieces'
    page = os.path.join(www, 'pieces.lc')
    with open(page, 'w', newline='\n') as f:
        f.write(PIECES_PAGE)
    body = bytes((i * 7) % 251 for i in range(150000))
    env = base_env()
    env.update({'GATEWAY_INTERFACE': 'CGI/1.1', 'SERVER_PROTOCOL': 'HTTP/1.1', 'REQUEST_METHOD': 'POST',
                'CONTENT_TYPE': 'application/octet-stream', 'CONTENT_LENGTH': str(len(body)),
                'SCRIPT_NAME': '/pieces.lc', 'PATH_TRANSLATED': page, 'SCRIPT_FILENAME': page, 'DOCUMENT_ROOT': www,
                'REMOTE_ADDR': '127.0.0.1'})
    p = None
    try:
        p = subprocess.Popen([engine], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                             env=env, cwd=www)
        for at in range(0, len(body), 4096):
            p.stdin.write(body[at:at + 4096])
            p.stdin.flush()
            time.sleep(0.005)
        # communicate() closes stdin itself; closing it first made it
        # flush a closed file, which Python 3.12 refuses.
        out, err = p.communicate(timeout=TIMEOUT)
        r = parse_cgi(out)
    except (OSError, ValueError, subprocess.SubprocessError) as e:
        if p is not None and p.poll() is None:
            p.kill()
            p.communicate()
        results.add(where, 'run', False, repr(e))
        return
    results.add(where, 'a body of 150,000 bytes written 4 KB at a time is read whole and in its order',
                r.field('len') == str(len(body)) and r.field('md5') == hashlib.md5(body).hexdigest(),
                'exit %s, %s, stderr %r' % (p.returncode, r.describe(), err[:200]))


# What a page does with $_POST before anything else, and how that is said
BROKEN_OFF_USES = (('reads', 'get $_POST["a"]'), ('puts something into', 'put "x" into $_POST["a"]'),
                   ('replaces', 'put "x" into $_POST'), ('adds to', 'add 1 to $_POST["a"]'),
                   ('deletes a part of', 'delete $_POST["a"]'), ('splits', 'split $_POST["a"] by ","'))
BROKEN_OFF_PAGE = ('<?lc\nlocal tError\ntry\n  %s\ncatch tError\nend try\n'
                   'put "error=" & (tError is not empty) & ";" & return\n'
                   'put "again=" & $_POST["a"] & ";" & return\n?>')


def run_broken_off_form(engine, www, results):
    """A form that ends before its CONTENT_LENGTH says, as when an upload
    breaks off. $_POST cannot be made then: a page that reads it gets an
    error, once, and finds it empty after that. But where a page wrote
    into it before it had read it, the engine crashed, up to 0.2.10.
    LiveCode Community's source has the same lines."""
    where = 'cgi form that breaks off'
    page = os.path.join(www, 'brokenoff.lc')
    for says, statement in BROKEN_OFF_USES:
        with open(page, 'w', newline='\n') as f:
            f.write(BROKEN_OFF_PAGE % statement)
        env = base_env()
        env.update({'GATEWAY_INTERFACE': 'CGI/1.1', 'SERVER_PROTOCOL': 'HTTP/1.1', 'REQUEST_METHOD': 'POST',
                    'CONTENT_TYPE': 'application/x-www-form-urlencoded', 'CONTENT_LENGTH': '500',
                    'SCRIPT_NAME': '/brokenoff.lc', 'PATH_TRANSLATED': page, 'SCRIPT_FILENAME': page,
                    'DOCUMENT_ROOT': www, 'REMOTE_ADDR': '127.0.0.1'})
        try:
            r = run_cgi([engine], env, b'a=1&b=', www)
        except (OSError, subprocess.SubprocessError) as e:
            results.add(where, 'a page that %s $_POST' % says, False, repr(e))
            continue
        results.add(where, 'a page that %s $_POST gets an error, and goes on' % says,
                    r.returncode == 0 and r.field('error') == 'true' and r.field('again') == '',
                    'exit %s, %s, stderr %r' % (r.returncode, r.describe(), r.stderr[:200]))


# The parts of a form that a program of its own sends, and what a page has of them: (what, the
# part's headers, the field that $_POST or $_FILES has, or none). The fields of a file are its
# name, its size and its type
ODD_UPLOADS = [
    ('a file with no Content-Type', 'Content-Disposition: form-data; name="doc"; filename="x.txt"', 'x.txt,4,'),
    ('a file with no name of a field',
     'Content-Disposition: form-data; filename="x.txt"\r\nContent-Type: text/plain', ',,'),
    ('a file that is no field of a form',
     'Content-Disposition: file; filename="x.txt"\r\nContent-Type: text/plain', ',,'),
    ('a name whose quotation mark is not closed', 'Content-Disposition: form-data; name="note', 'note:data'),
    ('a name that ends in a backslash', 'Content-Disposition: form-data; name="note\\', 'note:data'),
]

ODD_UPLOAD_PAGE = ('<?lc\n'
                   'put "file=" & $_FILES["doc"]["name"] & "," & $_FILES["doc"]["size"] & "," '
                   '& $_FILES["doc"]["type"] & ";" & return\n'
                   'put "note=" & the keys of $_POST & ":" & $_POST["note"] & ";" & return\n'
                   'put "end=yes;" & return\n'
                   '?>')


def run_odd_uploads(engine, www, results):
    """Forms with a part that no browser sends, but a program can. A file
    with no Content-Type or no name ended the page's engine up to 0.2.10,
    and a quotation mark that isn't closed had it read on behind the
    header. LiveCode Community's source has the same lines."""
    where = 'cgi odd uploads'
    with open(os.path.join(www, 'oddupload.lc'), 'w', newline='\n') as f:
        f.write(ODD_UPLOAD_PAGE)
    for what, headers, wanted in ODD_UPLOADS:
        body = ('--XyZ\r\n%s\r\n\r\ndata\r\n--XyZ--\r\n' % headers).encode()
        try:
            r = CgiTransport(engine, www).send(request('oddupload.lc', method='POST', body=body,
                                                       content_type='multipart/form-data; boundary=XyZ'))
        except (OSError, subprocess.SubprocessError) as e:
            results.add(where, what, False, repr(e))
            continue
        field = 'note' if wanted.startswith('note') else 'file'
        results.add(where, what, r.returncode == 0 and r.field('end') == 'yes' and r.field(field) == wanted,
                    'exit %s, %s, stderr %r' % (r.returncode, r.describe(), r.stderr[:200]))


def run_unescaped(engine, www, results):
    """A query and a cookie with characters that nobody escaped, as some
    programs send them. The page has them as it has the escaped ones, as
    the bytes of UTF-8. Up to 0.2.10 one that the native encoding does not
    have garbled every name and value of $_GET or $_COOKIE."""
    where = 'cgi unescaped characters'
    text = '\u65e5\u672c'
    try:
        r = CgiTransport(engine, www).send(request('decode.lc', query='a=%s&b=after' % text, cookie='one=1; k=' + text))
    except (OSError, subprocess.SubprocessError) as e:
        results.add(where, 'run', False, repr(e))
        return
    for what, field, wanted in (('a value in the query', 'a', text), ('the value after it', 'b', 'after'),
                                ('a cookie', 'k', text)):
        results.add(where, what, r.field(field) == wanted.encode('utf-8').hex(),
                    'exit %s, %s, stderr %r' % (r.returncode, r.describe(), r.stderr[:200]))


def run_odd_names(engine, work, results):
    """Linux takes any bytes in the name of a file. A page that included
    one through a link ended its engine with a crash where the name was no
    text in the system's encoding, and so did every page that was run in a
    folder with such a name (up to 0.2.10, and LiveCode Community's)."""
    where = 'odd names'
    folder = os.path.join(work, 'names')
    odd = os.path.join(folder.encode(), b'caf\xe9')
    os.makedirs(odd, exist_ok=True)
    with open(os.path.join(odd, b'd\xe9but.lc'), 'wb') as f:
        f.write(b'part=<?lc put 1 + 1 ?>;\n')
    link = os.path.join(folder, 'link.lc')
    if not os.path.lexists(link):
        os.symlink(b'caf\xe9/d\xe9but.lc', link.encode())
    page = os.path.join(folder, 'page.lc')
    with open(page, 'w', newline='\n') as f:
        f.write('<?lc\nput "begin=yes;" & return\ninclude "link.lc"\nput "end=yes;" & return\n?>')
    env = dict(base_env(), LANG='C.UTF-8')
    request_env = dict(env, GATEWAY_INTERFACE='CGI/1.1', REQUEST_METHOD='GET', PATH_TRANSLATED=page)
    for what, argv, its_env, cwd in (
            ('a page that includes a link to a file whose name is no text', [engine], request_env, folder),
            ('a page that is run in a folder whose name is no text', [engine, page], env, odd)):
        try:
            r = run_cgi(argv, its_env, b'', cwd)
        except (OSError, subprocess.SubprocessError) as e:
            results.add(where, what, False, repr(e))
            continue
        results.add(where, what,
                    r.returncode == 0 and r.body_text().split() == ['begin=yes;', 'part=2;', 'end=yes;'],
                    'exit %s, %s, stderr %r' % (r.returncode, r.describe(), r.stderr[:200]))


# A command whose background children end while it is still writing, so
# SIGCHLD comes in the middle of shell()'s wait for more output.
SHELL_COMMAND = ('for i in 1 2 3 4 5; do (sleep 0.0$i; exit 0) & done; '
                 'printf a; sleep 0.03; printf b; sleep 0.03; printf c; wait')


def shell_script(runs):
    return ('<?lc\nput 0 into tWhole\nrepeat %d times\n'
            '  if shell("%s") is "abc" then add 1 to tWhole\n'
            'end repeat\nput "whole=" & tWhole & ";" & return\n?>' % (runs, SHELL_COMMAND))


def run_shell(engine, work, results, runs=20):
    """shell() on the server: the whole output each time, and no spin.
    The server's wait for more output looked at errno after a poll that
    had succeeded, where errno is whatever came before it, and could loop
    there at 100% CPU (HyperXTalk's fix, by Stam Kapetanakis); a hang is
    a timeout here."""
    where = 'command line'
    script = os.path.join(work, 'shell.lc')
    with open(script, 'w', newline='\n') as f:
        f.write(shell_script(runs))
    try:
        p = subprocess.run([engine, script], stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                           env=base_env(), cwd=work, timeout=TIMEOUT)
    except subprocess.TimeoutExpired:
        results.add(where, 'shell() ends', False, 'no answer in %s s' % TIMEOUT)
        return
    r = Response(None, [], p.stdout)
    results.add(where, 'shell() gives the whole output %d times out of %d' % (runs, runs),
                p.returncode == 0 and r.field('whole') == str(runs),
                'status %s, %s, stderr %r' % (p.returncode, r.describe(), p.stderr[:300]))


# What a script says to a server and hears from it, a step at a time. $0 is the server's port.
TALK_SCRIPT = ('<?lc\nset the socketTimeoutInterval to 20000\n'
               'put "127.0.0.1:" & $0 into tSocket\n'
               'open socket to tSocket\n'
               'put "opened=" & the result & ";" & return\n'
               'write "hello" & return to socket tSocket\n'
               'put "written=" & the result & ";" & return\n'
               'read from socket tSocket for 1 line\n'
               'put "read=" & line 1 of it & "," & the result & ";" & return\n'
               'close socket tSocket\n?>')
# The same with messages. The server connects to the script then, which listens.
MESSAGES_SCRIPT = ('''<?lc
local sLog, sDone, sSocket
set the socketTimeoutInterval to 20000
put false into sDone
put "127.0.0.1:" & $0 into sSocket
open socket to sSocket with message "isOpen"
send "giveUp" to me in 20 seconds
wait until sDone with messages
put "log=" & sLog & ";" & return

on isOpen pSocket
  put "opened" into sLog
  accept connections on port 0 with message "hasCome"
  write "call" && it & return to socket pSocket with message "isWritten"
end isOpen

on isWritten pSocket
  put ", written" after sLog
  read from socket pSocket for 1 line with message "isRead"
end isWritten

on hasCome pSocket
  put ", somebody came" after sLog
  read from socket pSocket for 1 line with message "asks"
end hasCome

on asks pSocket, pData
  put ", asked" && quote & line 1 of pData & quote after sLog
  write "a script" & return to socket pSocket
end asks

on isRead pSocket, pData
  put ", read" && quote & line 1 of pData & quote after sLog
end isRead

on socketClosed pSocket
  if pSocket is sSocket then
    put ", closed" after sLog
    put true into sDone
  end if
end socketClosed

on socketError pSocket, pError
  put ", error" && quote & pError & quote after sLog
  put true into sDone
end socketError

on giveUp
  put ", nothing more came" after sLog
  put true into sDone
end giveUp
?>''')
MESSAGES_LOG = 'opened, written, somebody came, asked "who is there", read "I met a script", closed'
# A line of a program that takes its time
PROGRAM_SCRIPT = ('<?lc\nput "/bin/sh -c" && quote & "sleep 1; echo ready; sleep 1" & quote into tProgram\n'
                  'open process tProgram for binary read\n'
                  'read from process tProgram until return in 20 seconds\n'
                  'put "read=" & line 1 of it & "," & the result & ";" & return\n'
                  'close process tProgram\n?>')
# Seconds until the server of run_sockets answers
ANSWER_AFTER = 2.0


def answer(connection):
    """The other end of the scripts of run_sockets: it answers "hello" after
    a while, and for "call PORT" it asks at that port first."""
    try:
        with connection, connection.makefile('rwb') as talk:
            words = talk.readline().split()
            if words[:1] == [b'call']:
                with socket.create_connection(('127.0.0.1', int(words[1])), timeout=20) as s, s.makefile('rwb') as there:
                    there.write(b'who is there\n')
                    there.flush()
                    talk.write(b'I met ' + there.readline())
            elif words == [b'hello']:
                time.sleep(ANSWER_AFTER)
                talk.write(b'hello to you\n')
    except (OSError, ValueError, IndexError):
        pass  # the script says what it missed


def processor_time():
    """The seconds that the programs started from here have used the
    processor for, or None on Windows."""
    try:
        import resource
    except ImportError:
        return None
    used = resource.getrusage(resource.RUSAGE_CHILDREN)
    return used.ru_utime + used.ru_stime


def run_sockets(engine, work, results, windows):
    """Scripts that open a socket, and that listen. No socket was ever
    connected in a server engine of LiveCode since version 8: each write
    and read ended with "timeout", and no message came. They are run as
    a service or a cron job is, without an input, which ended every wait
    for a socket or a program at once on Linux: a processor was busy all
    the time, and a read from a program "timed out" before it had said
    anything."""
    where = 'sockets'

    def run(name, text, *arguments):
        script = os.path.join(work, name)
        with open(script, 'w', newline='\n') as f:
            f.write(text)
        try:
            p = subprocess.run([engine, script] + list(arguments), stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                               stderr=subprocess.PIPE, env=base_env(), cwd=work, timeout=TIMEOUT)
        except subprocess.TimeoutExpired:
            return Response(None, [], b'no answer in %d s' % TIMEOUT), ''
        return Response(None, [], p.stdout), ', exit %s, stderr %r' % (p.returncode, p.stderr[:300])

    with socket.socket() as listener:
        listener.bind(('127.0.0.1', 0))
        listener.listen(5)
        port = str(listener.getsockname()[1])

        def serve():
            while True:
                try:
                    connection = listener.accept()[0]
                except OSError:
                    return  # closed: the scripts have ended
                threading.Thread(target=answer, args=(connection,), daemon=True).start()

        threading.Thread(target=serve, daemon=True).start()

        before = processor_time()
        r, end = run('talk.lc', TALK_SCRIPT, port)
        results.add(where, 'a script connects, writes and reads', (r.field('opened'), r.field('written'), r.field('read'))
                    == ('', '', 'hello to you,'), r.describe() + end)
        if before is not None:
            used = processor_time() - before
            results.add(where, 'and sleeps until the answer comes', used < ANSWER_AFTER / 2,
                        '%.2f s of the processor in the %.0f s that it waited' % (used, ANSWER_AFTER))
        r, end = run('messages.lc', MESSAGES_SCRIPT, port)
        results.add(where, 'the messages of a socket and of a listener come', r.field('log') == MESSAGES_LOG,
                    r.describe() + end)
    if not windows:
        r, end = run('program.lc', PROGRAM_SCRIPT)
        results.add('programs', 'a script without an input waits for the line of a program', r.field('read') == 'ready,',
                    r.describe() + end)


# What "get url" gives a script. $0 is what it is told to trust, $1 is the address.
URL_SCRIPT = ('<?lc\nset the sslCertificates to $0\n'
              'put url $1 into tPage\n'
              'put "result=" & the result & ";" & return & "page=" & tPage & ";" & return\n?>')


def secure_servers(repo, folder):
    """The Python module of the tests' own secure servers, and certificates
    of them in the folder."""
    import importlib.util
    path = os.path.join(repo, 'tests', 'lcs', 'core', 'network', '_secure-server.py')
    spec = importlib.util.spec_from_file_location('secure_server', path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    os.makedirs(folder)
    return module, module.Certificates(folder)


def apart(mount, *arguments):
    """How a command starts that is the only one to see what the shell
    command mount puts in the place of a folder, or None when that can't be
    done here: for it this has to be root, or sudo must ask for nothing."""
    start = ['unshare', '--mount', 'sh', '-c', mount + ' && exec "$@"', *(arguments or ('sh',))]
    if os.geteuid() != 0:
        start = ['sudo', '-n'] + start
    try:
        tried = subprocess.run(start + ['true'], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                               stderr=subprocess.DEVNULL, timeout=TIMEOUT)
    except FileNotFoundError:
        return None
    return start if tried.returncode == 0 else None


def other_system(work, name, files):
    """How a command starts for which the folder /etc has nothing but what
    names and libraries are found with, and files: {path in it: file to copy}.
    That is what other systems look like to it. None as for apart()."""
    etc = os.path.join(work, name)
    for there in ('hosts', 'nsswitch.conf', 'ld.so.cache'):
        files = dict(files, **{there: '/etc/' + there})
    for there, source in files.items():
        os.makedirs(os.path.dirname(os.path.join(etc, there)), exist_ok=True)
        if os.path.exists(source):
            shutil.copy(source, os.path.join(etc, there))
    return apart('mount --bind "$0" /etc', etc)


def run_urls(engine, work, repo, results, family, log):
    """"get url" of an https address, of servers with certificates of their
    own. What it trusts is what a secure socket does: what the sslCertificates
    name, or else the system. Each Linux keeps that in a place of its own; on
    those of Red Hat and on openSUSE every such address ended with an error."""
    where = 'https addresses'
    if family == 'mac':
        return  # its curl is the system's, which trusts what the system does
    if family == 'windows' and not shutil.which('openssl'):
        os.environ['PATH'] += r';C:\Program Files\OpenSSL\bin;C:\Program Files\Git\usr\bin'
    if not shutil.which('openssl'):
        results.add(where, 'the openssl command, which makes the certificates', False, 'none found')
        return
    certificates_folder = os.path.join(work, 'certificates')
    secure_server, certificates = secure_servers(repo, certificates_folder)
    another = secure_servers(repo, os.path.join(work, 'other-certificates'))[1].path('authority.pem')
    authority = certificates.path('authority.pem')
    page = secure_server.start(certificates, 'DNS:localhost', 'page')
    leads = secure_server.start(certificates, '-', 'to:%d' % page)
    page, leads = 'https://localhost:%d/' % page, 'http://localhost:%d/' % leads
    script = os.path.join(work, 'url.lc')
    with open(script, 'w', newline='\n') as f:
        f.write(URL_SCRIPT)

    def check(what, trusted, url, error, start=()):
        try:
            # (a path in the engine has slashes, on Windows too)
            p = subprocess.run(list(start) + [engine, script, trusted.replace(os.sep, '/'), url],
                               stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                               env=base_env(), cwd=work, timeout=TIMEOUT)
        except subprocess.TimeoutExpired:
            results.add(where, what, False, 'no answer in %d s' % TIMEOUT)
            return
        r = Response(None, [], p.stdout)
        result, text = r.field('result'), r.field('page')
        if error:
            ok = text == '' and re.match('(?i)error .*(%s)' % error, result or '') is not None
        else:
            ok = (result, text) == ('', 'hello')
        results.add(where, what, ok, r.describe() + ', exit %s, stderr %r' % (p.returncode, p.stderr[:300]))

    check('a server whose authority is named', authority, page, None)
    check('an http address that leads there', authority, leads, None)
    check('a server whose name is not in its certificate', authority, page.replace('localhost', '127.0.0.1'), 'name')
    check('a server whose authority nobody trusts', '', page, 'certificate')
    check('one whose authority is not the one that is named', another, page, 'certificate')
    check('a certificate file that is not there', os.path.join(work, 'none.pem'), page, 'none.pem|certificate')
    if family != 'linux':
        return

    # The places of Debian and Ubuntu, Red Hat, Fedora (since 44), openSUSE, and a folder alone
    for name, place in (('debian', 'ssl/certs/ca-certificates.crt'), ('red-hat', 'pki/tls/certs/ca-bundle.crt'),
                        ('fedora', 'pki/ca-trust/extracted/pem/tls-ca-bundle.pem'), ('opensuse', 'ssl/ca-bundle.pem'),
                        ('folder', 'ssl/certs/some.pem')):
        start = other_system(work, 'etc-' + name, {place: authority})
        if start is None:
            # (the machines of the builds can)
            if GHA:
                results.add(where, 'systems with other places for certificates', False, 'sudo and unshare do not work')
            else:
                log('%s: only this system\'s place for certificates is tried (the others need root)' % where)
            return
        check('what the system trusts in /etc/' + place, '', page, None, start)
        check('an http address that leads there, with /etc/' + place, '', leads, None, start)
        check('another authority is named than the one in /etc/' + place, another, page, 'certificate', start)


# A page that waits: for a time, for messages, for a program. Its name has an accent,
# and beside it is a file whose name is no text
WAIT_PAGE = 'wait-\xe9.lc'
WAIT_SCRIPT = ('<?lc\nput the files into tFiles\n'
               'put "found=" & ("wait-" & numToCodepoint(233) & ".lc" is among the lines of tFiles) & ","'
               ' & ("odd-" & numToCodepoint(0xFFFD) is among the lines of tFiles) & ";" & return\n'
               'wait 20 milliseconds\nwait 20 milliseconds with messages\n'
               'open process "/bin/cat" for update\n'
               'write "a line" & return to process "/bin/cat"\n'
               'read from process "/bin/cat" until return in 20 seconds\n'
               'put "read=" & line 1 of it & "," & the result & ";" & return\n'
               'close process "/bin/cat"\n?>')


def run_small_system(engine, work, results, log):
    """On a server and in a container (Linux) much can be missing. Without
    GLib every wait of a script was a crash, and so was the start of the
    engine without a /proc. Without the files that iconv converts text with
    it ended at the start."""
    where = 'a small system'
    script = os.path.join(work, WAIT_PAGE)
    with open(script, 'w', newline='\n') as f:
        f.write(WAIT_SCRIPT)
    open(os.path.join(work.encode(), b'odd-\xe9'), 'w').close()
    # (a library that can't be loaded, before the one that can)
    nothing = os.path.join(work, 'no-glib')
    os.makedirs(nothing)
    open(os.path.join(nothing, 'libglib-2.0.so.0'), 'w').close()
    no_glib = base_env()
    no_glib['LD_LIBRARY_PATH'] = ':'.join([nothing] + no_glib.get('LD_LIBRARY_PATH', '').split(':')).rstrip(':')
    load = subprocess.run([sys.executable, '-c', 'import ctypes; ctypes.CDLL("libglib-2.0.so.0")'], env=no_glib,
                          stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=TIMEOUT)
    results.add(where, '(GLib can not be loaded)', load.returncode != 0, 'it can')

    def check(what, command, env):
        try:
            p = subprocess.run(command, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                               env=env, cwd=work, timeout=TIMEOUT)
        except subprocess.TimeoutExpired:
            results.add(where, what, False, 'no answer in %d s' % TIMEOUT)
            return
        r = Response(None, [], p.stdout)
        results.add(where, what, (p.returncode, r.field('found'), r.field('read')) == (0, 'true,true', 'a line,'),
                    r.describe() + ', exit %s, stderr %r' % (p.returncode, p.stderr[:300]))

    check('a script waits, without GLib', [engine, script], no_glib)
    converters = glob.glob('/usr/lib*/gconv') + glob.glob('/usr/lib/*/gconv')
    for what, folders in (('a /proc', ['/proc']), ("iconv's converters", converters)):
        start = apart(' && '.join('mount -t tmpfs none ' + folder for folder in folders))
        if start or GHA:
            check('the engine starts without ' + what, (start or ['false']) + [engine, script], base_env())
        else:
            log('%s: not tried without %s (that needs root)' % (where, what))


# The script tests (tests/lcs) that a server engine has to pass as well
SCRIPT_TESTS = ('core/files/process', 'core/network/socket', 'core/network/socket-reopen', 'core/network/socket-timeout',
                'core/network/socket-of-deleted-object', 'core/network/datagram', 'core/network/network-settings',
                'core/network/secure-sockets', 'core/network/secure-sockets-read-first')


def run_script_tests(engine, repo, results):
    """The engine's own tests of sockets and of programs, each file in an
    engine of its own (on Linux, where the most of them run)."""
    def run(name):
        try:
            p = subprocess.run([engine, 'tests/_testrunner.lc', 'run', 'tests/lcs/%s.livecodescript' % name],
                               stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, cwd=repo,
                               timeout=2 * TIMEOUT)
        except subprocess.TimeoutExpired:
            return False, 'it did not end in %d s' % (2 * TIMEOUT)
        lines = p.stdout.decode('utf-8', 'replace').splitlines()
        ran = [line for line in lines if line.startswith(('PASS', 'SKIP'))]
        wrong = [line for line in lines if line.startswith(('FAIL', 'not ok'))] or lines[-5:]
        return p.returncode == 0 and bool(ran), 'exit %s, %s' % (p.returncode, '; '.join(wrong)[:600])

    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        for name, (ok, detail) in zip(SCRIPT_TESTS, pool.map(run, SCRIPT_TESTS)):
            results.add('script tests', 'tests/lcs/' + name, ok, detail)


def engine_version(repo):
    """"9.7.1" from the version file: the engine's version starts with it."""
    with open(os.path.join(repo, 'version'), encoding='utf-8') as f:
        text = f.read()
    parts = [re.search(r'BUILD_%s_VERSION\s*=\s*(\d+)' % k, text).group(1) for k in ('MAJOR', 'MINOR', 'POINT')]
    return '.'.join(parts)


def extract(zip_path, dest):
    """Extract with the stored Unix modes (zipfile drops them)."""
    with zipfile.ZipFile(zip_path) as z:
        for zi in z.infolist():
            parts = zi.filename.rstrip('/').split('/')
            if zi.filename.startswith('/') or '\\' in zi.filename or any(p in ('', '.', '..') for p in parts):
                raise CheckError('%s: unsafe entry %r' % (zip_path, zi.filename))
            target = os.path.join(dest, *parts)
            if zi.is_dir():
                os.makedirs(target, exist_ok=True)
                continue
            os.makedirs(os.path.dirname(target), exist_ok=True)
            with z.open(zi) as src, open(target, 'wb') as out:
                shutil.copyfileobj(src, out)
            mode = (zi.external_attr >> 16) & 0o777
            if mode and os.name != 'nt':
                os.chmod(target, mode)
            if stat.S_ISLNK(zi.external_attr >> 16):
                raise CheckError('%s: %s is a symbolic link' % (zip_path, zi.filename))


def check_layout(p, server_dir, results):
    where = 'layout'
    expected = [name for name, _ in package_server.wanted(p)] + \
        [name for _, name in package_server.LICENCES] + ['README.txt']
    found = []
    for dirpath, _, files in os.walk(server_dir):
        for f in files:
            found.append(os.path.relpath(os.path.join(dirpath, f), server_dir).replace(os.sep, '/'))
    results.add(where, 'the files of LiveCode\'s server zip', sorted(found) == sorted(expected),
                'missing %s, not expected %s' % (sorted(set(expected) - set(found)), sorted(set(found) - set(expected))))
    engine = os.path.join(server_dir, package_server.wanted(p)[0][0])
    if os.name != 'nt':
        results.add(where, 'the engine is executable', os.access(engine, os.X_OK), engine)
    # the engine under its name of up to 0.2.9 too, the same file, so that
    # a set-up made for that name runs it
    old = old_engine(engine)
    same = False
    if os.path.isfile(engine) and os.path.isfile(old):
        with open(engine, 'rb') as a, open(old, 'rb') as b:
            same = a.read() == b.read()
    results.add(where, 'the engine is there under its old name too, the same file', same, old)
    if os.name != 'nt':
        results.add(where, 'and executable', os.access(old, os.X_OK), old)
    return engine


def old_engine(engine):
    """The engine's path under its name of up to 0.2.9."""
    folder, name = os.path.split(engine)
    return os.path.join(folder, package_server.OLD_ENGINE + name[len(package_server.ENGINE):])


def run_old_name(engine, work, results):
    """The engine run by its old name answers as by its new one: the
    engine finds its externals from its folder, never by its name."""
    where = 'old name'
    script = os.path.join(work, 'names.lc')
    with open(script, 'w', newline='\n') as f:
        # (revDB with its SQLite driver and revXML: the externals and
        # drivers are found beside the engine, whichever name ran it)
        f.write('<?lc\nlocal tDb, tTree\nput "version=" & the version & ";" & return\n'
                'put revOpenDatabase("sqlite", ":memory:") into tDb\n'
                'put "db=" & (tDb is an integer) & ";" & return\nrevCloseDatabase tDb\n'
                'put revXMLCreateTree("<a><b>xml</b></a>", false, true, false) into tTree\n'
                'put "xml=" & revXMLNodeContents(tTree, "/a/b") & ";" & return\n?>')
    answers = []
    for path in (engine, old_engine(engine)):
        p = subprocess.run([path, script], stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=base_env(),
                           cwd=work, timeout=TIMEOUT)
        answers.append((p.returncode, p.stdout, p.stderr))
    results.add(where, 'a script run by the old name answers as by the new one, exit status 0',
                answers[0] == answers[1] and answers[0][0] == 0
                and b'db=true;' in answers[0][1] and b'xml=xml;' in answers[0][1],
                repr(answers)[:600])


# Where OpenSSL looks for its settings and certificates on Windows
# (prebuilt/build-libraries-windows.ps1)
OPENSSL_FOLDER = rb'C:\Program Files\Common Files\OXT-Beyond\SSL'
# OpenSSL's settings that want approved algorithms alone, of which the engine's
# OpenSSL has none
APPROVED_ONLY = ('openssl_conf = all\n[all]\nalg_section = algorithms\n'
                 '[algorithms]\ndefault_properties = fips=yes\n')


def run_openssl_settings(engine, work, results, windows):
    """"encrypt" goes by the settings of the file that OPENSSL_CONF names, and
    needs none. On Windows OpenSSL's own folder is one of this computer."""
    where = 'OpenSSL settings'
    script = os.path.join(work, 'settings.lc')
    with open(script, 'w', newline='\n') as f:
        f.write('<?lc\nput "nothing" into it\n'
                'encrypt "text" using "aes-128-cbc" with key "0123456789abcdef" and IV "fedcba9876543210"\n'
                'put "it=" & base64Encode(it) & ";" & return\nput "error=" & the result & ";" & return\n?>')
    settings = os.path.join(work, 'openssl.cnf')
    with open(settings, 'w', newline='\n') as f:
        f.write(APPROVED_ONLY)
    # (what comes back in base64: the text encrypted, then the word "nothing")
    for what, named, it, error in (
            ('without a file "encrypt" works', None, 'Zx3TgczGx+PCwfGjhqnLow==', ''),
            ('a file that OPENSSL_CONF names counts', settings, 'bm90aGluZw==', 'SSL error')):
        env = base_env()
        if named:
            env['OPENSSL_CONF'] = named
        p = subprocess.run([engine, script], stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=env,
                           cwd=work, timeout=TIMEOUT)
        r = Response(None, [], p.stdout)
        given = r.field('error') or ''
        results.add(where, what, r.field('it') == it and (error in given if error else given == ''),
                    r.describe())
    if windows:
        with open(engine, 'rb') as f:
            results.add(where, "the engine's OpenSSL has the folder that it was built with", OPENSSL_FOLDER in f.read(),
                        'no %r in %s' % (OPENSSL_FOLDER, engine))


def default_platform():
    if sys.platform.startswith('win'):
        return 'win-x86_64'
    if sys.platform == 'darwin':
        return 'mac-universal'
    import platform as pf
    return 'linux-arm64' if pf.machine().lower() in ('aarch64', 'arm64') else 'linux-x86_64'


def write_site(www, sessions):
    os.makedirs(www, exist_ok=True)
    os.makedirs(sessions, exist_ok=True)
    for name, text in PAGES.items():
        with open(os.path.join(www, name), 'w', encoding='utf-8', newline='\n') as f:
            f.write(text.replace('{sessions}', sessions.replace('\\', '/')))
    with open(os.path.join(www, PRIVATE_FILE), 'w', encoding='utf-8', newline='\n') as f:
        f.write(PRIVATE_TEXT)


def summary(results, transports):
    path = os.environ.get('GITHUB_STEP_SUMMARY')
    if not path:
        return
    lines = ['### Server check', '',
             '%d checks, %d failed; requests sent %s.' % (len(results.rows), results.failed, ' and '.join(transports)),
             '']
    failed = [r for r in results.rows if not r[2]]
    if failed:
        lines += ['| Where | Check | Detail |', '| --- | --- | --- |']
        lines += ['| %s | %s | `%s` |' % (w, c, d[:200].replace('|', '\\|').replace('`', "'")) for w, c, _, d in failed]
    with open(path, 'a', encoding='utf-8') as f:
        f.write('\n'.join(lines) + '\n')


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--zip', required=True, help='the server zip')
    ap.add_argument('--platform', choices=list(package_server.PLATFORMS), default=None)
    ap.add_argument('--apache', choices=('auto', 'yes', 'no'), default='auto')
    ap.add_argument('--memcheck', choices=('auto', 'yes', 'no'), default='no',
                    help='also run some requests under Valgrind (Linux): yes fails without valgrind, '
                         'auto skips them (default: no)')
    ap.add_argument('--work', help='folder to work in (default: a temporary one, removed after)')
    ap.add_argument('--log', help='write the log here too')
    ap.add_argument('--repo', default=REPO)
    args = ap.parse_args(argv)
    p = package_server.PLATFORMS[args.platform or default_platform()]

    log_file = open(args.log, 'w', encoding='utf-8') if args.log else None

    def log(msg=''):
        print(msg)
        sys.stdout.flush()
        if log_file:
            log_file.write(msg + '\n')
            log_file.flush()

    work = args.work or tempfile.mkdtemp(prefix='oxt-server-check-')
    os.makedirs(work, exist_ok=True)
    if hasattr(os, 'geteuid') and os.geteuid() == 0:
        os.chmod(work, 0o755)
    results = Results(log)
    transports = []
    apache = None
    try:
        server_dir = os.path.join(work, 'livecode-server')
        www = os.path.join(work, 'www')
        sessions = os.path.join(work, 'sessions')
        shutil.rmtree(server_dir, ignore_errors=True)
        os.makedirs(server_dir)
        extract(args.zip, server_dir)
        log('Server zip   : %s, extracted to %s' % (args.zip, server_dir))
        engine = check_layout(p, server_dir, results)
        write_site(www, sessions)
        if hasattr(os, 'geteuid') and os.geteuid() == 0:
            os.chmod(sessions, 0o777)
        run_command_line(engine, work, args.repo, results)
        run_old_name(engine, work, results)
        run_openssl_settings(engine, work, results, p.family == 'windows')
        run_cases(CgiTransport(engine, www), results, work, sessions)
        transports.append('as a CGI program')
        if p.family != 'windows':
            run_shebang(engine, www, results)
            run_shell(engine, work, results)
            run_env_bytes(engine, www, results)
        run_sockets(engine, work, results, p.family == 'windows')
        run_urls(engine, work, args.repo, results, p.family, log)
        if p.family == 'linux':
            run_odd_names(engine, work, results)
            run_small_system(engine, work, results, log)
            run_script_tests(engine, args.repo, results)
        run_without_md5(engine, work, results)
        run_no_document_root(engine, www, results, p.family == 'windows')
        run_body_in_pieces(engine, www, results)
        run_broken_off_form(engine, www, results)
        run_odd_uploads(engine, www, results)
        run_unescaped(engine, www, results)
        if args.memcheck != 'no':
            valgrind = shutil.which('valgrind') if p.family == 'linux' else None
            if valgrind:
                log('Valgrind     : %s' % valgrind)
                run_memcheck(engine, www, valgrind, results)
                transports.append('under Valgrind')
            elif args.memcheck == 'yes':
                results.add('memcheck', 'valgrind on a Linux runner', False, 'none found')
            else:
                log('Valgrind     : none found, skipped')
        if args.apache != 'no':
            found = find_apache() if p.family != 'windows' else None
            if found:
                # A session folder of its own: the engine runs as another
                # user under Apache when this runs as root
                shutil.rmtree(sessions, ignore_errors=True)
                os.makedirs(sessions)
                if hasattr(os, 'geteuid') and os.geteuid() == 0:
                    os.chmod(sessions, 0o777)
                apache = ApacheTransport(found[0], found[1], server_dir, www, work, log)
                log('Apache       : %s, port %d' % (found[0], apache.port))
                run_cases(apache, results, work, sessions)
                run_direct(apache, results)
                transports.append('through Apache')
                # The set-up the README gave up to 0.2.9, which must leak
                old = ApacheTransport(found[0], found[1], server_dir, www, work, log, guarded=False,
                                      name='apache-0.2.9')
                try:
                    run_direct(old, results, guarded=False)
                finally:
                    old.close()
                # A set-up made for the engine's name of up to 0.2.9 (and
                # LiveCode Community's), as the README gives it otherwise:
                # every case answers as through the new name, and the
                # engine's own address is refused
                named = ApacheTransport(found[0], found[1], server_dir, www, work, log, name='apache-old-name',
                                        engine=package_server.OLD_ENGINE)
                try:
                    run_cases(named, results, work, sessions)
                    run_direct(named, results)
                finally:
                    named.close()
                transports.append('through Apache set up for the old name')
            elif args.apache == 'yes':
                results.add('apache', 'an Apache httpd with mod_cgi and mod_actions', False, 'none found')
            else:
                log('Apache       : none found, skipped')
    except (CheckError, OSError, subprocess.SubprocessError, zipfile.BadZipFile) as e:
        log('error: %s' % e)
        if GHA:
            print('::error title=Server check::%s' % e)
        if apache:
            log(apache.error_log())
        return 101
    finally:
        if apache:
            if results.failed:
                log('Apache error log:\n' + apache.error_log())
            apache.close()
        if not args.work:
            shutil.rmtree(work, ignore_errors=True)
    log('%d checks, %d failed' % (len(results.rows), results.failed))
    summary(results, transports)
    if log_file:
        log_file.close()
    return min(results.failed, 100)


if __name__ == '__main__':
    sys.exit(main())
