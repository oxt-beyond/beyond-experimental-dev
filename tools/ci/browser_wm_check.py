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

"""Check the Linux browser widget and revBrowser under real window
managers: that they are shown, and that they do not keep the keyboard.

  python tools/ci/browser_wm_check.py (--install DIR | --package FILE)
      [--browser widget,revbrowser] [--wm xfwm4,openbox] [--log FILE]
      [--shots DIR]

A standalone of the layout (media_check.stage_runtime) runs
tools/ci/browser-wm-check.livecodescript on an Xvfb screen of its own
under each window manager in turn, once for each browser. The script opens
a page of one colour in a browser widget or in revBrowser (the external),
and this script checks from outside:

  1. a browser in a new stack: the page is on the screen (its colour at
     the browser's middle), drawn at the desktop's scale (its
     devicePixelRatio); after the page loaded, typing into a field of the
     stack reaches the field; after a click into the page's text box,
     typing reaches the text box; a click on the field then gives the keys
     back to the field; the application got no suspend while the keyboard
     was in the browser;
  2. the stack closed and opened again: the page is on the screen. (A
     suspend and resume that come as it closes do not count: a window that
     closes with the keyboard leaves it in no window of the program until
     the window manager puts it in the next one, and a program that is
     quick to ask sees that. Under openbox it does nearly each time that a
     stack without a browser closes, and now and then with one, in the
     released engines too: 2 of 30 closes, 2026-12-25);
  3. a second stack with a browser: the page is on the screen, and typing
     reaches its field;
  4. that stack at a scaleFactor of 2: the page is on the screen where the
     browser's middle now is, at twice its place in the card.

Each window manager runs at 1x, and those named with a scale (mutter@2)
also on a screen of twice the size with GDK_SCALE=2: there the stacks
keep their sizes in points, and every place the check looks at or clicks
is twice as far in pixels. revBrowser is no part of a card, and its rect is
in the pixels of the window, so it has no step 4 and no run at 2x.

Before OXT-Beyond 0.2.4 (pull request #57) the browser window was made
on the root window, so the window manager could take it and leave it
unmapped (openbox: an empty browser, from the second one on), and CEF
gave it the X input focus on each page load, which the engine did not
take back (xfwm4: the keys went to the browser, and the application
suspended). Up to 0.2.7-rc.6.1 a click into a page gave the browser the
keyboard under xfwm4 only (openbox, Mutter: nothing could be typed into
the Dictionary's search field), at 2x the page was drawn at half its
size, and a stack's scaleFactor left the browser at its size and place.

Up to 0.2.10 revBrowser's window stayed empty wherever the desktop
composites its windows (mutter here; KDE and Xfce too): CEF made it in the
stack's window, which has another visual than the screen there, and the X
server refused it. With the CEF of 0.2.8-dp.1 and before (LiveCode's) the
program ended. It is made in a window with the screen's visual now, and
moved into the stack's (revbrowser/src/cefbrowser_lnx.cpp).

Needs Xvfb, xdotool, xwininfo and ImageMagick's import, and the window
managers. Exit status 0 when every check passed, 1 otherwise. Only the
Python 3 standard library is used.
"""

import argparse
import base64
import functools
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

SCRIPT = os.path.join(HERE, 'browser-wm-check.livecodescript')
COLOUR = (255, 0, 255)
PAGE = """<!DOCTYPE html>
<html><head><meta charset="utf-8"><title>OXT window manager check</title></head>
<body style="margin:0;background:#ff00ff">
<input id="box" type="text" style="position:absolute;left:20px;top:20px;width:200px;height:30px;font-size:16px"
 oninput="liveCode.wmPage(this.value)">
</body></html>
"""
WMS = {
    'xfwm4': ['xfwm4', '--compositor=off', '--replace'],
    'openbox': ['openbox', '--replace'],
    'mutter': ['mutter', '--x11', '--replace', '--sm-disable'],
}
BROWSERS = ('widget', 'revbrowser')
# Where the script puts the browser and the field in a card, and the page its
# text box in the browser (in points, which are the page's CSS pixels)
BROWSER_MIDDLE = (205, 175)
BROWSER_ORIGIN = (10, 10)
PAGE_BOX = (60, 35)
FIELD_MIDDLE = (450, 35)


def gha():
    return bool(os.environ.get('GITHUB_ACTIONS'))


class _QuietHandler(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass


def x(cmd, env, check=False):
    proc = subprocess.run(cmd, env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60)
    if check and proc.returncode != 0:
        raise rlc.CheckError('%s: %s' % (' '.join(cmd), proc.stderr.decode('utf-8', 'replace').strip()))
    return proc.stdout.decode('utf-8', 'replace')


def pixel(at, env):
    out = x(['import', '-window', 'root', '-crop', '1x1+%d+%d' % at, '-depth', '8', 'txt:-'], env, check=True)
    m = re.search(r'\((\d+),(\d+),(\d+)', out.splitlines()[-1])
    return tuple(int(v) for v in m.groups()) if m else None


def close_to(a, b):
    return a is not None and all(abs(p - q) <= 24 for p, q in zip(a, b))


def click(at, env):
    x(['xdotool', 'mousemove', str(at[0]), str(at[1])], env)
    time.sleep(0.3)
    x(['xdotool', 'click', '1'], env)
    time.sleep(0.7)


def type_text(text, env):
    x(['xdotool', 'type', '--delay', '60', text], env)
    time.sleep(0.8)


class Run(object):
    """The engine under one window manager, at one desktop scale, with a
    browser that is the browser widget or revBrowser."""

    def __init__(self, wm, scale, browser, engine, revbrowser, work, url, extensions, shots):
        self.wm, self.scale, self.browser, self.engine, self.revbrowser = wm, scale, browser, engine, revbrowser
        self.work, self.url, self.extensions = work, url, extensions
        self.name = wm if scale == 1 else '%s@%d' % (wm, scale)
        if browser == 'revbrowser':
            self.name += ' (revBrowser)'
        self.file_name = self.name.replace('@', '-').replace(' (revBrowser)', '-revbrowser')
        self.shots = shots
        self.lines, self.problems, self.procs = [], [], []
        self.engine_proc = None
        self.dir = os.path.join(work, 'wm-' + self.file_name)
        os.makedirs(self.dir)
        self.log = os.path.join(self.dir, 'log.txt')

    def check(self, name, ok, detail=''):
        line = '%s %s: %s%s' % ('PASS' if ok else 'FAIL', self.name, name, (' (%s)' % detail) if detail else '')
        self.lines.append(line)
        if not ok:
            self.problems.append(line[5:])

    def script_lines(self):
        if not os.path.exists(self.log):
            return []
        with open(self.log, encoding='utf-8', errors='replace') as f:
            return [v.rstrip('\r\n') for v in f if v.strip()]

    def wait_line(self, prefix, seconds=90):
        end = time.time() + seconds
        while time.time() < end:
            for v in self.script_lines():
                if v.startswith(prefix):
                    return v
            if self.engine_proc.poll() is not None:
                return None
            time.sleep(0.2)
        return None

    def go(self, step):
        open(os.path.join(self.dir, 'go-%d' % step), 'w').close()

    def shot(self, name):
        if not self.shots:
            return
        path = os.path.join(self.shots, '%s-%s.png' % (self.file_name, name))
        subprocess.run(['import', '-window', 'root', path], env=self.env, timeout=60)

    def card_origin(self, stack):
        """The screen position of the stack's card in pixels, from the last
        rect the script gave for it (in points)."""
        rect = None
        for v in self.script_lines():
            if v.startswith('RECT %s ' % stack):
                rect = v.split(' ', 2)[2]
        if not rect:
            raise rlc.CheckError('no rect of %s' % stack)
        left, top = [int(v) for v in rect.split(',')[:2]]
        return left * self.scale, top * self.scale

    def at(self, origin, point, factor=1):
        """A point of a card (in points, at a scaleFactor of factor) on the screen."""
        return (origin[0] + int(point[0] * factor * self.scale), origin[1] + int(point[1] * factor * self.scale))

    def browser_shown(self, stack, what, factor=1):
        origin = self.card_origin(stack)
        colour = pixel(self.at(origin, BROWSER_MIDDLE, factor), self.env)
        self.check('%s: the page is on the screen' % what, close_to(colour, COLOUR), 'colour %s' % (colour,))
        return origin

    def typing(self, origin, text):
        click(self.at(origin, FIELD_MIDDLE), self.env)
        type_text(text, self.env)

    def page_lines(self, stack):
        return [v.split(' ', 2)[2] for v in self.script_lines()
                if v.startswith('PAGE %s ' % stack) and len(v.split(' ', 2)) == 3]

    def run(self):
        display = None
        for n in range(91, 120):
            if not os.path.exists('/tmp/.X%d-lock' % n):
                display = ':%d' % n
                break
        self.env = dict(os.environ, DISPLAY=display, OXT_WM_DIR=self.dir, OXT_WM_URL=self.url,
                        OXT_WM_BROWSER=self.browser, OXT_WM_EXTENSIONS=self.extensions,
                        OXT_WM_REVBROWSER=self.revbrowser)
        self.env.pop('GDK_SCALE', None)
        if self.scale != 1:
            self.env['GDK_SCALE'] = str(self.scale)
        screen = '%dx%dx24' % (1600 * self.scale, 1000 * self.scale)
        try:
            self.procs.append(subprocess.Popen(['Xvfb', display, '-screen', '0', screen, '-nolisten', 'tcp'],
                                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL))
            time.sleep(1.5)
            self.procs.append(subprocess.Popen(WMS[self.wm], env=self.env, stdout=subprocess.DEVNULL,
                                               stderr=subprocess.DEVNULL))
            time.sleep(2)
            self.engine_proc = subprocess.Popen([self.engine, SCRIPT], cwd=self.dir, env=self.env,
                                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            self.procs.append(self.engine_proc)

            # 1
            if not self.wait_line('READY 1'):
                raise rlc.CheckError('the first stack did not get ready')
            self.shot('1-loaded')
            origin = self.browser_shown('WMCheckA', 'a new stack')
            dpr = [v for v in self.page_lines('WMCheckA') if v.startswith('dpr=')]
            self.check('a new stack: the page is drawn at the desktop\'s scale',
                       bool(dpr) and dpr[-1] == 'dpr=%d' % self.scale, 'the page says %s' % (dpr[-1] if dpr else 'nothing'))
            self.typing(origin, 'abc')
            click(self.at(origin, (BROWSER_ORIGIN[0] + PAGE_BOX[0], BROWSER_ORIGIN[1] + PAGE_BOX[1])), self.env)
            self.shot('1-browser-clicked')
            type_text('xyz', self.env)
            typed = [v for v in self.page_lines('WMCheckA') if not v.startswith('dpr=')]
            self.check('a new stack: typing reaches the page\'s text box after a click into it',
                       bool(typed) and typed[-1] == 'xyz', 'the text box has %r' % (typed[-1] if typed else ''))
            self.typing(origin, 'def')
            self.shot('1-typed')
            self.go(1)
            field = self.wait_line('FIELD 1')
            text = field[len('FIELD 1'):].strip() if field else None
            self.check('a new stack: typing reaches its field after the page loaded', text is not None and
                       text.startswith('abc'), 'the field has %r' % text)
            self.check('a new stack: clicking the field after the browser takes the keys back', text == 'abcdef',
                       'the field has %r' % text)

            # 2
            if not self.wait_line('READY 2'):
                raise rlc.CheckError('the stack opened again did not get ready')
            self.shot('2-reopened')
            self.browser_shown('WMCheckA', 'the stack closed and opened again')
            self.go(2)

            # 3
            if not self.wait_line('READY 3'):
                raise rlc.CheckError('the second stack did not get ready')
            self.shot('3-second')
            origin = self.browser_shown('WMCheckB', 'a second stack')
            self.typing(origin, 'ghi')
            self.go(3)
            field = self.wait_line('FIELD 3')
            text = field[len('FIELD 3'):].strip() if field else None
            self.check('a second stack: typing reaches its field', text == 'ghi', 'the field has %r' % text)

            # 4 (revBrowser is no part of the card: its rect is in pixels)
            if self.browser != 'revbrowser':
                if not self.wait_line('READY 4'):
                    raise rlc.CheckError('the stack at a scaleFactor of 2 did not get ready')
                self.shot('4-scalefactor')
                self.browser_shown('WMCheckB', 'a stack at a scaleFactor of 2', 2)
                self.go(4)
            self.wait_line('DONE', 30)
        except (rlc.CheckError, OSError, subprocess.SubprocessError) as e:
            self.problems.append('%s: %s' % (self.name, e))
            self.shot('error')
        finally:
            for p in reversed(self.procs):
                if p.poll() is None:
                    p.terminate()
                    try:
                        p.wait(10)
                    except subprocess.TimeoutExpired:
                        p.kill()
        lines = self.script_lines()
        found = suspends(lines)
        self.check('no suspend while the keyboard was in the browser', not found,
                   ' | '.join(around(lines, i) for i in found))
        for v in lines:
            if v.startswith('ERROR') or v.startswith('INFO'):
                self.lines.append('%s %s: %s' % (v.split(' ', 1)[0], self.name, v.split(' ', 1)[-1]))
                if v.startswith('ERROR'):
                    self.problems.append('%s: %s' % (self.name, v[6:]))
        if not any(v.startswith('DONE') for v in lines):
            self.problems.append('%s: the engine did not finish' % self.name)
            out = b''
            if self.engine_proc and self.engine_proc.stdout:
                out = self.engine_proc.stdout.read()
            for v in out.decode('utf-8', 'replace').splitlines()[-30:]:
                rlc.log('  ' + v)


def suspends(lines):
    """The numbers of the script's lines that say that the application was
    suspended, but for those that came as a stack closed."""
    found, closing = [], False
    for i, line in enumerate(lines):
        if line.startswith(('CLOSE ', 'CLOSED ')):
            closing = line.startswith('CLOSE ')
        elif line.startswith('EVENT suspend') and not closing:
            found.append(i)
    return found


def around(lines, i):
    """The script's lines from the step before line i to the line after
    it, with line i marked: where in the run a suspend came. (mutter@2 on
    Linux x86_64, 2026-12-19: "EVENT suspend: WMCheckA" alone said
    nothing of when, and its log was gone with the run.)"""
    start = i
    while start > 0 and not lines[start].startswith(('READY', 'FIELD', 'CLOSED')):
        start -= 1
    return ' / '.join(('>> %s' % v) if k == i else v
                      for k, v in enumerate(lines[start:i + 2], start)
                      if not v.startswith(('RECT', 'PAGE')) or k == i)


def runs_of(browsers, wms):
    """The runs that --browser and --wm ask for: (browser, window manager
    with its scale). revBrowser has none at a desktop scale of 2."""
    return [(b.strip(), w.strip()) for b in browsers.split(',') if b.strip()
            for w in wms.split(',') if w.strip() and not (b.strip() == 'revbrowser' and w.strip().endswith('@2'))]


def main(argv=None):
    ap = argparse.ArgumentParser(description='Check the Linux browser widget and revBrowser under window managers.')
    ap.add_argument('--install', metavar='DIR', help='installed layout')
    ap.add_argument('--package', metavar='FILE', help='a package to extract and check like --install')
    ap.add_argument('--platform', default='linux-x86_64', choices=list(package.PLATFORMS))
    ap.add_argument('--wm', default='xfwm4,openbox,mutter,mutter@2',
                    help='comma-separated window managers, each with @2 to run it at a desktop scale of 2 '
                         '(default: %(default)s)')
    ap.add_argument('--browser', default='widget,revbrowser',
                    help='comma-separated: widget (the browser widget), revbrowser (at a desktop scale of 1 only; '
                         'default: %(default)s)')
    ap.add_argument('--log', metavar='FILE', help='write the results here too')
    ap.add_argument('--shots', metavar='DIR', help='write screenshots here')
    args = ap.parse_args(argv)
    if bool(args.install) == bool(args.package):
        ap.error('pass --install or --package')
    p = package.PLATFORMS[args.platform]
    lines, problems, temp_dirs, server = [], [], [], None
    try:
        for tool in ('Xvfb', 'xdotool', 'xwininfo', 'import'):
            if not shutil.which(tool):
                raise rlc.CheckError('%s is not installed' % tool)
        base = os.environ.get('RUNNER_TEMP') or tempfile.gettempdir()
        work = tempfile.mkdtemp(prefix='oxt-wm-', dir=base)
        temp_dirs.append(work)
        args.bin_dir, args.engine = None, None
        lay = rlc.find_layout(args, p, temp_dirs)
        engine, revbrowser = media_check.stage_runtime(lay.tools, p, work)
        rlc.log('Engine  : %s' % engine)
        site = os.path.join(work, 'site')
        os.makedirs(site)
        with open(os.path.join(site, 'index.html'), 'w', encoding='utf-8', newline='\n') as f:
            f.write(PAGE)
        handler = functools.partial(_QuietHandler, directory=site)
        server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), handler)
        threading.Thread(target=server.serve_forever, daemon=True).start()
        url = 'http://127.0.0.1:%d/index.html' % server.server_address[1]
        if args.shots:
            os.makedirs(args.shots, exist_ok=True)
        for browser, item in runs_of(args.browser, args.wm):
            wm, _, scale = item.partition('@')
            if browser not in BROWSERS:
                problems.append('%s: no browser that is checked' % browser)
                continue
            if wm not in WMS or not shutil.which(WMS[wm][0]):
                problems.append('%s: the window manager is not installed' % wm)
                continue
            if scale not in ('', '1', '2'):
                problems.append('%s: only the scales 1 and 2 are checked' % item)
                continue
            rlc.log('Window manager: %s, %s' % (item, browser))
            r = Run(wm, int(scale or 1), browser, engine, revbrowser, work, url,
                    os.path.join(lay.tools, 'Extensions'), args.shots)
            r.run()
            lines += r.lines
            problems += r.problems
    except (rlc.CheckError, OSError) as e:
        problems.append(str(e))
    finally:
        if server:
            server.shutdown()
        for d in temp_dirs:
            shutil.rmtree(d, ignore_errors=True)

    if args.shots and gha() and os.path.isdir(args.shots) and problems:
        rlc.log('::group::Screenshots (base64 PNG)')
        for name in sorted(os.listdir(args.shots)):
            with open(os.path.join(args.shots, name), 'rb') as f:
                rlc.log('%s %s' % (name, base64.b64encode(f.read()).decode('ascii')))
        rlc.log('::endgroup::')
    rlc.log('')
    for v in lines:
        rlc.log(v)
    for msg in problems:
        rlc.log('::error title=Browser window manager check::%s' % msg if gha() else 'error: %s' % msg)
    result = 'passed' if not problems else 'FAILED (%d problems)' % len(problems)
    rlc.log('Browser window manager check %s.' % result)
    rlc._append('GITHUB_STEP_SUMMARY', '### Browser window manager check (%s)\n\n%s\n\nResult: **%s**\n\n'
                % (p.name, '\n'.join('- ' + v for v in lines), result))
    if args.log:
        with open(args.log, 'w', encoding='utf-8', newline='\n') as f:
            f.write('\n'.join(lines + problems + [result]) + '\n')
    return 1 if problems else 0


if __name__ == '__main__':
    sys.exit(main())
