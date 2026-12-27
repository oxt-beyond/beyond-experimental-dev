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

"""Check that the browsers call nobody by themselves, that programs with one
can run side by side, and that they leave nothing behind.

  python tools/ci/browser_calls_check.py (--install DIR | --package FILE)
      [--platform P] [--seconds N] [--set-proxy] [--log FILE] [--shots DIR]

The layout is one of run_livecode_check.py's; its own platform's standalone
runtime is staged as media_check.py does. Three programs are started from it,
tools/ci/browser-calls-check.livecodescript in each: one with the browser
widget and two with revBrowser. All three run at the same time, and each shows
a page of this check with a form (a name, a password, an address, a card).

Side by side
  Each program must get its browser and show its page, though they have one
  user and so one home folder. Chromium has a folder that only one program at a
  time can use, and revBrowser gave it none of its own (cefbrowser.cpp,
  kCefFolderPrefix): from 0.2.8-dp.2 to 0.2.10 the second program got no browser
  ("creation failed"), and the first opened a window of Chromium's own, with
  Google's start page. So no window may come up that is not one of the
  programs' (looked at on Linux).

Calls
  Each program is told that the way to the internet is a proxy, which this
  check runs: it lets nobody through, and writes down who is asked for. (The
  page is on this machine, and Chromium goes to such a page without a proxy.)
  A page on this machine needs nobody, so nobody may be asked for, in the
  minute and more that the programs run: CEF 156 is a whole Chrome, which
  asks Google's servers for the time, for components, about each form and
  about passwords (libbrowser_cef_quiet.h has the list). Components are looked
  for a minute after the start, so --seconds must be more than that.

  On Linux someone writes into the page of the widget and of one revBrowser
  (xdotool), and sends the form. From then on, and no sooner, these two may
  ask for one thing: the spelling dictionary. They must, or the check of the
  spelling did not start.

Left behind
  On Linux there must be nothing in the folder that a program was given for
  temporary files after it has quit, and nothing of Chromium's in the home
  folder. Windows does not take away a folder with files that are open, so
  revBrowser's is still there; the next program with a revBrowser takes it away,
  and must leave no other than its own.

On Linux it runs on an Xvfb of its own and needs xdotool, xwininfo (x11-utils)
and import (ImageMagick). On Windows Chromium takes the proxy from the
Internet settings of the user, so there --set-proxy is needed: these settings
are changed for the time of the check, and put back.

Exit status 0 when every check passed, 1 otherwise. Under GitHub Actions
failures are annotations and the results go into the job summary. Only
the Python 3 standard library is used (3.8 or later).
"""

import argparse
import base64
import contextlib
import http.server
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'oxt'))
sys.path.insert(0, HERE)
import package  # noqa: E402
import run_livecode_check as rlc  # noqa: E402
import media_check  # noqa: E402

SCRIPT = os.path.join(HERE, 'browser-calls-check.livecodescript')
SECONDS = 75

FORM = """<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><title>OXT browser calls check</title>
<style>input { position: absolute; left: 20px; width: 300px; height: 28px; font-size: 16px }</style></head>
<body><form action="sent.html" method="get">
<input style="top:20px" name="username" autocomplete="username">
<input style="top:60px" name="password" type="password" autocomplete="current-password">
<input style="top:100px" name="email" type="email">
<input style="top:140px" name="address">
<input style="top:180px" name="card" autocomplete="cc-number">
<button style="position:absolute;top:220px;left:20px">Send</button>
</form></body></html>
"""
SENT = '<!DOCTYPE html>\n<html lang="en"><head><meta charset="utf-8"><title>Sent</title></head><body>Sent</body></html>\n'
# The middle of the first field, from the corner of the page
FIRST_FIELD = (170, 34)
NAME, PASSWORD = 'someone', 'Secret-word-1'

# Where the one thing is that may be asked for, once someone has written into a
# page. (By https the proxy hears no more than the server's name.)
DICTIONARY = re.compile(r'(CONNECT redirector\.gvt1\.com:443|GET http://redirector\.gvt1\.com/edgedl/chrome/dict/.*)$')

# A window in xwininfo's tree of the whole screen that is directly on it: its
# number, name and size. Chromium's helpers are windows too, of a few pixels
# and not shown.
TOP_WINDOW = re.compile(r'^ {5}(0x[0-9a-f]+) "(.*?)": \(.*\) +(\d+)x(\d+)\+')
HELPER = 50

# What tells a program to use a proxy, or not to
PROXY_VARIABLES = ('http_proxy', 'https_proxy', 'all_proxy', 'no_proxy', 'ftp_proxy', 'auto_proxy', 'socks_server')


class Proxy:
    """A proxy that lets nobody through and knows who was asked for: asked
    has (seconds since the start, 'METHOD address') for each time."""

    def __init__(self):
        proxy = self

        class Handler(http.server.BaseHTTPRequestHandler):
            def refuse(self):
                with proxy.lock:
                    proxy.asked.append((time.time() - proxy.start, '%s %s' % (self.command, self.path)))
                self.rfile.read(int(self.headers.get('Content-Length') or 0))
                self.send_response(403)
                self.send_header('Content-Length', '0')
                self.send_header('Connection', 'close')
                self.end_headers()

            do_CONNECT = do_GET = do_HEAD = do_POST = do_PUT = refuse

            def log_message(self, *args):
                pass

        self.asked, self.lock, self.start = [], threading.Lock(), time.time()
        self.server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Handler)
        self.server.daemon_threads = True
        self.address = '127.0.0.1:%d' % self.server.server_address[1]
        threading.Thread(target=self.server.serve_forever, daemon=True).start()

    def so_far(self):
        with self.lock:
            return list(self.asked)

    def close(self):
        self.server.shutdown()
        self.server.server_close()


def in_words(asked):
    """Who was asked for, each once, in the order of the first time."""
    first = {}
    for seconds, what in asked:
        first.setdefault(what.split('?')[0], seconds)
    return ', '.join('%s after %d s' % (what, seconds) for what, seconds in first.items())


@contextlib.contextmanager
def windows_proxy(address):
    """The Internet settings of this Windows user with the proxy address in
    them; what was there comes back at the end."""
    import winreg
    path = r'Software\Microsoft\Windows\CurrentVersion\Internet Settings'
    new = {'ProxyEnable': (1, winreg.REG_DWORD), 'ProxyServer': (address, winreg.REG_SZ),
           'ProxyOverride': None, 'AutoConfigURL': None}
    with winreg.OpenKey(winreg.HKEY_CURRENT_USER, path, 0, winreg.KEY_READ | winreg.KEY_WRITE) as key:
        def value_of(name):
            try:
                return winreg.QueryValueEx(key, name)
            except FileNotFoundError:
                return None

        def put(values):
            for name, value in values.items():
                if value is not None:
                    winreg.SetValueEx(key, name, 0, value[1], value[0])
                elif value_of(name) is not None:
                    winreg.DeleteValue(key, name)

        old = {name: value_of(name) for name in new}
        try:
            put(new)
            yield
        finally:
            put(old)


def foreign_windows(tree, ours):
    """The windows in xwininfo's tree that are directly on the screen, larger
    than a helper and named otherwise than ours: (number, name)."""
    found = [m for m in map(TOP_WINDOW.match, tree.splitlines()) if m]
    return [(m.group(1), m.group(2)) for m in found
            if m.group(2) not in ours and int(m.group(3)) > HELPER and int(m.group(4)) > HELPER]


def is_shown(window, env):
    out = subprocess.run(['xwininfo', '-id', window], env=env, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                         timeout=10)
    return b'IsViewable' in out.stdout


class Program:
    """One of the three: a standalone with one browser."""

    def __init__(self, name, browser, rect, types, about):
        self.name, self.browser, self.rect, self.types, self.about = name, browser, rect, types, about
        self.proxy = self.proc = None
        self.dir = self.temp = self.log = None

    def begin(self, engine, work, env, proxy=None, temp=None):
        """Starts it. Without a proxy or a folder for temporary files it has
        one of its own."""
        self.dir = os.path.join(work, self.name)
        self.temp = temp or os.path.join(self.dir, 'temp')
        for folder in (self.dir, self.temp):
            os.makedirs(folder, exist_ok=True)
        self.log = os.path.join(self.dir, 'log.txt')
        self.proxy = proxy or Proxy()
        env = dict(env, OXT_CALLS_DIR=self.dir.replace('\\', '/'), OXT_CALLS_NAME=self.name,
                   OXT_CALLS_RECT=','.join(map(str, self.rect)), OXT_CALLS_BROWSER=self.browser,
                   TMPDIR=self.temp, TEMP=self.temp, TMP=self.temp)
        if os.name != 'nt':
            env.update(http_proxy='http://' + self.proxy.address, https_proxy='http://' + self.proxy.address)
        with open(os.path.join(self.dir, 'output.txt'), 'wb') as out:
            self.proc = subprocess.Popen([engine, SCRIPT], cwd=self.dir, env=env, stdin=subprocess.DEVNULL,
                                         stdout=out, stderr=subprocess.STDOUT)

    def lines(self):
        if not os.path.exists(self.log):
            return []
        with open(self.log, encoding='utf-8', errors='replace') as f:
            return [x.strip() for x in f if x.strip()]

    def shows(self, page, seconds):
        """Whether the program says that it shows page, in so many seconds."""
        end = time.time() + seconds
        while time.time() < end:
            lines = self.lines()
            if any(x.startswith('PAGE ') and page in x for x in lines):
                return True
            if self.proc.poll() is not None or any(x.startswith('ERROR') for x in lines):
                return False
            time.sleep(0.1)
        return False

    def trouble(self):
        """What the program says went wrong."""
        lines = [x for x in self.lines() if x.startswith('ERROR')]
        if lines:
            return '; '.join(x[6:] for x in lines)
        if self.proc.poll() is not None:
            return 'it ended with the exit status %s' % self.proc.returncode
        return 'no message in time'

    def write(self, env):
        """Someone writes into the first two fields of the page, and sends it."""
        at = [str(a + b) for a, b in zip(self.rect[:2], FIRST_FIELD)]
        for command in (['mousemove'] + at, ['click', '1'], ['type', '--delay', '60', NAME], ['key', 'Tab'],
                        ['type', '--delay', '60', PASSWORD], ['key', 'Return']):
            subprocess.run(['xdotool'] + command, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                           timeout=60)
            time.sleep(0.5)

    def end(self):
        """The program quits; whether it did so by itself."""
        open(os.path.join(self.dir, 'quit'), 'w').close()
        try:
            return self.proc.wait(30) == 0
        except subprocess.TimeoutExpired:
            self.proc.kill()
            self.proc.wait()
            return False

    def output(self):
        """The last of what the program wrote, without Chromium's words on the
        desktop's message bus, which is not there."""
        try:
            with open(os.path.join(self.dir, 'output.txt'), encoding='utf-8', errors='replace') as f:
                return [x for x in f.read().splitlines() if ':ERROR:dbus/' not in x][-15:]
        except OSError:
            return []


def left_in_home(home):
    """What is Chromium's in a home folder."""
    left = []
    for folder in ('.config', '.cache'):
        if os.path.isdir(os.path.join(home, folder)):
            left += [folder + '/' + x for x in sorted(os.listdir(os.path.join(home, folder)))
                     if re.search('cef|chrom', x, re.I)]
    return left


def programs():
    return [
        Program('OXTCallsWidget', 'widget', (0, 0, 420, 300), True, 'browser widget'),
        Program('OXTCallsRevBrowser1', 'revbrowser', (430, 0, 850, 300), True, 'revBrowser'),
        Program('OXTCallsRevBrowser2', 'revbrowser', (0, 310, 420, 610), False, 'revBrowser in a second program'),
    ]


def calls_result(about, before, after, types):
    """The lines for whom a program asked for before and after someone wrote
    into its page (types: someone did)."""
    lines = []
    if before:
        lines.append('FAIL %s: it asks for something by itself: %s' % (about, in_words(before)))
    others = [x for x in after if not (types and DICTIONARY.match(x[1]))]
    if others:
        lines.append('FAIL %s: it asks for more than its page needs: %s' % (about, in_words(others)))
    if types and not [x for x in after if DICTIONARY.match(x[1])]:
        lines.append('FAIL %s: nobody asked for the spelling dictionary after someone wrote into the page' % about)
    return lines or ['PASS %s: it asks for nothing by itself%s'
                     % (about, ', and for the spelling dictionary once someone writes into a page' if types else '')]


def main(argv=None):
    ap = argparse.ArgumentParser(description='Check that the browsers call nobody by themselves, run side by side in '
                                             'several programs, and leave nothing behind.')
    ap.add_argument('--install', metavar='DIR', help='installed layout')
    ap.add_argument('--package', metavar='FILE', help='a package to extract and check like --install')
    ap.add_argument('--platform', choices=list(package.PLATFORMS),
                    help='the layout (default: this machine\'s, %s)' % rlc.default_platform())
    ap.add_argument('--seconds', type=int, default=SECONDS,
                    help='how long the programs run (default: %(default)s; Chromium looks for components after 60)')
    ap.add_argument('--set-proxy', action='store_true',
                    help='on Windows: change the proxy in the Internet settings of this user for the time of the check')
    ap.add_argument('--log', metavar='FILE', help='write the results here too')
    ap.add_argument('--shots', metavar='DIR', help='on Linux: write pictures of the screen here')
    args = ap.parse_args(argv)
    if bool(args.install) == bool(args.package):
        ap.error('pass --install or --package')
    p = package.PLATFORMS[args.platform or rlc.default_platform()]
    if p.name != 'linux-x86_64' and p.family != 'windows':
        ap.error('%s has no CEF' % p.name)
    if p.family == 'windows' and not args.set_proxy:
        ap.error('on Windows this check needs --set-proxy')

    lines, problems, temp_dirs, all_programs, xvfb, server, common = [], [], [], [], None, None, None
    env = {k: v for k, v in os.environ.items() if k.lower() not in PROXY_VARIABLES}
    try:
        base = os.environ.get('RUNNER_TEMP') or tempfile.gettempdir()
        work = tempfile.mkdtemp(prefix='oxt-calls-', dir=base)
        temp_dirs.append(work)
        args.bin_dir, args.engine = None, None
        lay = rlc.find_layout(args, p, temp_dirs)
        engine, revbrowser = media_check.stage_runtime(lay.tools, p, work)
        rlc.log('Engine  : %s' % engine)
        site = os.path.join(work, 'site')
        os.makedirs(site)
        for name, text in (('index.html', FORM), ('sent.html', SENT)):
            with open(os.path.join(site, name), 'w', encoding='utf-8', newline='\n') as f:
                f.write(text)
        server, port = media_check.serve(site)
        env = dict(env, OXT_CALLS_URL='http://127.0.0.1:%d/index.html' % port,
                   OXT_CALLS_EXTENSIONS=os.path.join(lay.tools, 'Extensions').replace('\\', '/'),
                   OXT_CALLS_REVBROWSER=revbrowser.replace('\\', '/'))
        if p.family == 'linux':
            for tool in ('Xvfb', 'xdotool', 'xwininfo', 'import'):
                if not shutil.which(tool):
                    raise rlc.CheckError('%s is not installed' % tool)
            try:
                xvfb, env['DISPLAY'] = media_check.hidpi_check.start_xvfb(900, 640)
            except RuntimeError as e:
                raise rlc.CheckError(str(e))
            for name in media_check.DESKTOP_VARIABLES + ('XDG_CONFIG_HOME', 'XDG_CACHE_HOME', 'XDG_SESSION_TYPE',
                                                         'WAYLAND_DISPLAY'):
                env.pop(name, None)
            env['HOME'] = os.path.join(work, 'home')
            os.makedirs(env['HOME'])
        with contextlib.ExitStack() as stack:
            temp = None
            if p.family == 'windows':
                # (there is one proxy for all that the user runs)
                common, temp = Proxy(), os.path.join(work, 'temp')
                stack.enter_context(windows_proxy(common.address))

            def begin(program):
                program.begin(engine, work, env, common, temp)
                all_programs.append(program)
                shown = program.shows('/index.html', 40)
                lines.append('PASS %s: it shows its page' % program.about if shown
                             else 'FAIL %s: it does not show its page (%s)' % (program.about, program.trouble()))

            def end(program):
                if not program.end():
                    lines.append('FAIL %s: the program did not quit as it should (%s)'
                                 % (program.about, program.trouble()))

            for program in programs():
                begin(program)
            start = time.time()

            # (what is asked for as a browser starts comes in the first seconds)
            time.sleep(min(10, args.seconds / 2))
            before = [len(x.proxy.so_far()) for x in all_programs]
            if p.family == 'linux':
                for program in all_programs:
                    if program.types and program.proc.poll() is None:
                        program.write(env)
                        if not program.shows('/sent.html?username=%s&password=%s&' % (NAME, PASSWORD), 15):
                            lines.append('FAIL %s: what someone writes into its page does not get there'
                                         % program.about)
            time.sleep(max(0, start + args.seconds - time.time()))

            if p.family == 'linux':
                others = [name for window, name in foreign_windows(media_check.x_window_tree(env),
                                                                   [x.name for x in all_programs])
                          if is_shown(window, env)]
                lines.append('FAIL a window comes up that is none of the programs\': %s' % ', '.join(others) if others
                             else 'PASS no window comes up but those of the programs')
                if args.shots:
                    os.makedirs(args.shots, exist_ok=True)
                    subprocess.run(['import', '-window', 'root', os.path.join(args.shots, 'screen.png')], env=env,
                                   timeout=60)
            for program in all_programs:
                end(program)
            if p.family == 'windows':
                last = Program('OXTCallsRevBrowser3', 'revbrowser', (0, 0, 420, 300), False,
                               'revBrowser in the next program')
                begin(last)
                end(last)
        if common:
            asked = common.so_far()
            lines += calls_result('one of the browsers' if asked else 'each of the browsers', asked, [], False)
        else:
            for program, count in zip(all_programs, before):
                asked = program.proxy.so_far()
                lines += calls_result(program.about, asked[:count], asked[count:],
                                      program.types and p.family == 'linux')
        if p.family == 'windows':
            left = [x for x in sorted(os.listdir(temp)) if not x.startswith('oxt-revbrowser-%d_' % last.proc.pid)]
            lines.append('FAIL temporary files of programs that have quit stay behind: %s' % ', '.join(left) if left
                         else 'PASS the next program takes away what those before it left')
        else:
            for program in all_programs:
                left = sorted(os.listdir(program.temp))
                lines.append('FAIL %s: temporary files stay behind when the program has quit: %s'
                             % (program.about, ', '.join(left))
                             if left else 'PASS %s: no temporary files stay behind when the program has quit'
                             % program.about)
            left = left_in_home(env['HOME'])
            lines.append('FAIL files of Chromium\'s are in the home folder: %s' % ', '.join(left) if left
                         else 'PASS no files of Chromium\'s are in the home folder')
    except (rlc.CheckError, OSError) as e:
        problems.append(str(e))
    finally:
        for program in all_programs:
            if program.proc and program.proc.poll() is None:
                program.proc.kill()
                program.proc.wait()
            if program.proxy and program.proxy is not common:
                program.proxy.close()
        if common:
            common.close()
        if xvfb:
            xvfb.kill()
            xvfb.wait()
        if server:
            server.shutdown()
        problems += [x[5:] for x in lines if x.startswith('FAIL ')]
        if problems:
            for program in all_programs:
                output = program.output()
                if output:
                    rlc.log('Output of %s (last lines):' % program.name)
                    for x in output:
                        rlc.log('  ' + x[:300])
        for d in temp_dirs:
            shutil.rmtree(d, ignore_errors=True)

    if args.shots and media_check.gha() and problems and os.path.isdir(args.shots):
        rlc.log('::group::Screenshots (base64 PNG)')
        for name in sorted(os.listdir(args.shots)):
            with open(os.path.join(args.shots, name), 'rb') as f:
                rlc.log('%s %s' % (name, base64.b64encode(f.read()).decode('ascii')))
        rlc.log('::endgroup::')
    rlc.log('')
    for x in lines:
        rlc.log(x)
    for msg in problems:
        rlc.log('::error title=Browser calls check::%s' % msg if media_check.gha() else 'error: %s' % msg)
    result = 'passed' if not problems else 'FAILED (%d problems)' % len(problems)
    rlc.log('Browser calls check %s.' % result)
    rlc._append('GITHUB_STEP_SUMMARY', '### Browser calls check (%s)\n\n%s\n\nResult: **%s**\n\n'
                % (p.name, '\n'.join('- ' + x for x in lines + ['problem: ' + m for m in problems
                                                                  if 'FAIL ' + m not in lines]), result))
    if args.log:
        with open(args.log, 'w', encoding='utf-8', newline='\n') as f:
            f.write('\n'.join(lines + problems + [result]) + '\n')
    return 1 if problems else 0


if __name__ == '__main__':
    sys.exit(main())
