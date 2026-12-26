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

"""Check the xTalk Suite Showcase in a built Stack Player, on a desktop, a
phone and a tablet.

  python3 tools/ci/suite_showcase_check.py --player DIR
      [--stack FILE] [--shots DIR] [--timeout SECONDS]

--player is a built Stack Player's folder (the folder of
OXT-Beyond-<version>-web-player.zip, or what build_player.py made), whose
web engine has the xTalk Suite's libraries linked in. The showcase is
opened in its bare player (play/) with ?fill=yes, as a page of its own: the
player's own sample by its title, or with --stack that file instead (a
stack built now, for a player made before the sample was), which this
script's server gives under a name of its own. build_player.py --check
calls check_player on the player it has just built.

The stack tells the page what it shows (ssState, one of its
cJavascriptHandlers) and takes what a visitor would do (ssCheckOpen,
ssCheckAct, ssCheckType); the taps on the list, Back and Code are real
ones.

  desktop  (1280 x 800) the list is a sidebar, a demo is open beside it
           with its code in a column; each of the twelve demos opens, names
           its library's version and does what its buttons say: shapes
           fall, a ball is thrown where the picture is clicked, the
           renderer changes, notes play, MIDI bytes are made and read
           back, a virtual controller is plugged in, two peers join and
           twenty messages go there and back, a message is hashed (the
           published BLAKE2b-256 of "abc"), sealed, opened, signed and a
           changed one refused, a wallet gives a Bitcoin and an Ethereum
           address and signs, a barcode of each kind is read back, a WebP
           file and an Excel workbook reach the browser as downloads that
           are what they say; the look changes and changes back
  phone    (iPhone 13) the list has the screen; a tap on a row opens its
           demo over it, everything within the screen; Code shows the
           code over the stage, Back goes back to the list; on its side
           the stage still has room
  tablet   (iPad Mini) the list and a demo side by side, the code when
           asked for

No demo may say that its extension is missing or that it stopped, and the
player may report no script error. Screenshots go in --shots. Ends with
"SUITE SHOWCASE CHECK OK" or the names of what failed, and exit status 1.
"""

import argparse
import functools
import http.server
import io
import os
import re
import sys
import tempfile
import threading
import time
import urllib.parse
import zipfile

NAME = 'xTalk Suite Showcase'
DEMOS = ('box2d', 'box3d', 'render3d', 'audio', 'midi', 'gamepad', 'datachannel', 'sodium', 'coin', 'barcode',
         'webp', 'xlsx')
STACK_PATH = '/__suite-showcase.oxtstack'
# BLAKE2b-256 of "abc", as the page shows it (in groups of eight bytes)
BLAKE2B_ABC = 'bddd813c63423972 3171ef3fee98579b 94964e3bb1cb3e42 7262c8c068d52319'
# What a demo says when it could not run
TROUBLE = ('not in this engine', 'did not start here', 'Stopped:', 'That did not work')

CALL = ("([n, h, a]) => { var s = document.liveCode && document.liveCode.findStackWithName(n);"
        " if (!s || !s[h]) return null; return String(s[h].apply(s, a)); }")


class Handler(http.server.SimpleHTTPRequestHandler):
    stack = None

    def log_message(self, *args):
        pass

    def end_headers(self):
        self.send_header('Cache-Control', 'no-store')
        super().end_headers()

    def do_GET(self):
        if self.stack and urllib.parse.urlsplit(self.path).path == STACK_PATH:
            with open(self.stack, 'rb') as f:
                data = f.read()
            self.send_response(200)
            self.send_header('Content-Type', 'application/octet-stream')
            self.send_header('Content-Length', str(len(data)))
            self.end_headers()
            self.wfile.write(data)
            return
        super().do_GET()


def serve(folder, stack=None):
    handler = type('ShowcaseHandler', (Handler,), {'stack': stack})
    server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), functools.partial(handler, directory=folder))
    threading.Thread(target=server.serve_forever, daemon=True).start()
    return server


def page_url(server, stack=None):
    base = 'http://127.0.0.1:%d/play/' % server.server_address[1]
    if stack:
        return base + '?stack=' + urllib.parse.quote(STACK_PATH) + '&fill=yes'
    return base + '?play=' + urllib.parse.quote(NAME) + '&fill=yes'


def parse_state(text):
    out = {}
    for line in (text or '').split('\n'):
        if '=' in line:
            key, value = line.split('=', 1)
            out[key] = value
    return out


def rect(text):
    """[l, t, r, b] of "l,t,r,b", or of the part after "true;" or "false;"."""
    text = (text or '').split(';')
    for part in text:
        try:
            r = [int(x) for x in part.split(',')]
        except ValueError:
            continue
        if len(r) == 4:
            return r
    return None


def shown(text):
    return (text or '').startswith('true')


def centre(r):
    return (r[0] + r[2]) / 2, (r[1] + r[3]) / 2


def inside(r, box, slack=0):
    return bool(r and box) and r[0] >= box[0] - slack and r[1] >= box[1] - slack and \
        r[2] <= box[2] + slack and r[3] <= box[3] + slack


class Screen:
    """One page with the showcase open, and what a check does with it"""

    def __init__(self, context, url, name, shots, expect, timeout):
        self.name, self.shots, self.expect = name, shots, expect
        self.errors = []
        self.page = context.new_page()
        self.page.on('console', self.console)
        self.page.on('pageerror', lambda e: self.errors.append('page error: %s' % e))
        self.page.goto(url)
        end = time.time() + timeout
        while not self.call('ssState') and time.time() < end:
            self.page.wait_for_timeout(300)
        self.page.wait_for_timeout(800)

    def console(self, message):
        text = message.text
        if 'script error' in text or text.startswith('PLAYER status Could'):
            self.errors.append(text[:300])

    def call(self, handler, *args):
        return self.page.evaluate(CALL, [NAME, handler, list(args)])

    def state(self):
        return parse_state(self.call('ssState'))

    def wait(self, test, seconds=8.0):
        """The state once test(state) is true, or the last one"""
        end = time.time() + seconds
        while True:
            s = self.state()
            try:
                ok = test(s)
            except (KeyError, ValueError, TypeError, IndexError):
                ok = False
            if ok or time.time() > end:
                return s
            self.page.wait_for_timeout(150)

    def open(self, demo):
        self.call('ssCheckOpen', demo)
        return self.wait(lambda s: s['demo'] == demo and s['sub'] != '', 6)

    def act(self, number, test, seconds=8.0):
        self.call('ssCheckAct', number)
        return self.wait(test, seconds)

    def type(self, text, test):
        self.call('ssCheckType', text)
        return self.wait(test)

    def resize(self, width, height):
        """The window at another size, once the stack has it"""
        self.page.set_viewport_size({'width': width, 'height': height})
        return self.wait(lambda s: rect(s['rect'])[2:] == [width, height])

    def shot(self, what):
        if self.shots:
            self.page.screenshot(path=os.path.join(self.shots, '%s-%s.png' % (self.name, what)))

    def ok(self, what, passed, detail=''):
        self.expect('showcase-%s-%s' % (self.name, what), bool(passed), detail)

    def done(self):
        self.ok('no-script-error', not self.errors, ' | '.join(self.errors[:3]))
        self.page.close()


def said(s):
    """What a demo says: its line of output and its page of words"""
    return (s.get('out', '') + ' ' + s.get('paper', ''))[:400]


def trouble(s):
    text = s.get('sub', '') + ' ' + said(s)
    return any(x in text for x in TROUBLE)


def act_label(s, number):
    return (s.get('act%d' % number, '').split(';') + ['', '', ''])[2]


def download(screen, number, seconds=15):
    """The file that pressing a button of the demo gives the browser:
    (its suggested name, its bytes)."""
    with screen.page.expect_download(timeout=seconds * 1000) as got:
        screen.call('ssCheckAct', number)
    item = got.value
    path = item.path()
    with open(path, 'rb') as f:
        return item.suggested_filename, f.read()


def check_demos(screen):
    """Each demo opens and does what its buttons say"""
    ok = screen.ok

    s = screen.open('box2d')
    s = screen.wait(lambda s: int(s['fps']) > 0 and 'shapes' in s['out'], 6)
    ok('box2d', not trouble(s) and s.get('stagecontrols') == '8' and s['out'].startswith('8 shapes'), said(s))
    s = screen.act(1, lambda s: s['out'].startswith('13 shapes'))
    ok('box2d-add', s['out'].startswith('13 shapes') and s.get('stagecontrols') == '13', said(s))
    ok('box2d-version', s['sub'].startswith('box2dxt ABI'), s['sub'])
    s = screen.act(4, lambda s: s['out'].startswith('0 shapes'))
    ok('box2d-clear', s.get('stagecontrols') == '0', said(s))

    s = screen.open('box3d')
    s = screen.wait(lambda s: s['out'].startswith('15 bodies') and int(s['fps']) > 0, 6)
    view = rect(s.get('view'))
    ok('box3d', not trouble(s) and s['out'].startswith('15 bodies') and inside(view, rect(s['stage'])), said(s))
    # a real click on the picture throws a ball along the ray through it
    if view:
        screen.page.mouse.click(*centre(view))
    s = screen.wait(lambda s: s['out'].startswith('16 bodies'))
    ok('box3d-click-throws', s['out'].startswith('16 bodies'), said(s))
    screen.shot('box3d')

    s = screen.open('render3d')
    s = screen.wait(lambda s: 'frames a second' in s['out'] and int(s['fps']) > 0, 8)
    was = act_label(s, 1)
    ok('render3d', not trouble(s) and re.match(r'\d+ by \d+ on the (graphics card|processor)', s['out']) and
       was in ('Draw: gpu', 'Draw: cpu'), said(s) + ' ' + was)
    if was == 'Draw: gpu':
        s = screen.act(1, lambda s: act_label(s, 1) == 'Draw: cpu' and 'on the processor' in s['out'])
        ok('render3d-on-the-processor', 'on the processor' in s['out'], said(s))
    s = screen.act(2, lambda s: act_label(s, 2) == 'Shadows: on')
    ok('render3d-shadows', act_label(s, 2) == 'Shadows: on' and not trouble(s), said(s))
    screen.shot('render3d')

    s = screen.open('audio')
    ok('audio-pads', not trouble(s) and s.get('stagecontrols') == '9', said(s))
    # a chord: the device opens (or says why not), and the scope goes on
    s = screen.act(2, lambda s: ' Hz' in s['out'] or 'no sound device' in s['out'])
    ok('audio-chord', ' Hz' in s['out'] or 'no sound device' in s['out'], said(s))
    s = screen.act(1, lambda s: act_label(s, 1) == 'Wave: square')
    ok('audio-wave', act_label(s, 1) == 'Wave: square', act_label(s, 1))

    s = screen.open('midi')
    ok('midi-keys', not trouble(s) and s.get('stagecontrols') == '12', said(s))
    s = screen.act(2, lambda s: '903c64: noteOn, channel 1, 60 100' in s['out'])
    ok('midi-bytes-read-back', '903c64: noteOn, channel 1, 60 100' in s['out'], said(s))

    s = screen.open('gamepad')
    ok('gamepad', not trouble(s) and s.get('stagecontrols') == '15', said(s))
    s = screen.act(1, lambda s: s['out'].startswith('Web Pad') and 'button,' in s['out'])
    ok('gamepad-virtual-pad', s['out'].startswith('Web Pad') and 'button,' in s['out'], said(s))
    screen.shot('gamepad')
    screen.call('ssCheckAct', 3)

    s = screen.open('datachannel')
    ok('datachannel', not trouble(s) and 'browser WebRTC' in s['sub'], s['sub'] + ' ' + said(s))
    s = screen.act(1, lambda s: s['out'].startswith('Joined in'), 20)
    ok('datachannel-joined', s['out'].startswith('Joined in'), said(s))
    s = screen.act(3, lambda s: s['out'].startswith('Twenty messages'), 20)
    ok('datachannel-ping', s['out'].startswith('Twenty messages'), said(s))
    screen.shot('datachannel')
    # the window changes size and the look changes: the stage is made again
    # and the two peers stay joined (a demo closed and opened again says
    # "Connect joins the two peers")
    s = screen.resize(1100, 720)
    screen.call('ssToggleTheme')
    screen.page.wait_for_timeout(1200)
    s = screen.state()
    ok('datachannel-kept-when-the-window-changes', rect(s['rect'])[2:] == [1100, 720] and
       s['out'].startswith('Twenty messages'), '%s %s' % (s['rect'], said(s)))
    screen.call('ssToggleTheme')
    screen.resize(1280, 800)
    s = screen.act(4, lambda s: not s['out'].startswith('Twenty messages'))
    s = screen.act(1, lambda s: s['out'].startswith('Joined in'), 20)
    ok('datachannel-joined-again', s['out'].startswith('Joined in'), said(s))
    screen.call('ssCheckAct', 4)

    s = screen.open('sodium')
    s = screen.type('abc', lambda s: BLAKE2B_ABC in s['paper'])
    ok('sodium-blake2b-of-abc', not trouble(s) and BLAKE2B_ABC in s['paper'], said(s))
    screen.call('ssCheckAct', 1)
    s = screen.act(2, lambda s: 'Opened with the key / abc' in s['paper'])
    ok('sodium-sealed-and-opened', 'Sealed with the key' in s['paper'] and 'Opened with the key / abc' in s['paper'],
       s.get('paper', '')[-200:])
    screen.call('ssCheckAct', 3)
    s = screen.wait(lambda s: 'the message is unchanged' in s['paper'])
    ok('sodium-signed', 'the message is unchanged' in s['paper'], s.get('paper', '')[-160:])
    s = screen.act(4, lambda s: 'the signature is refused' in s['paper'])
    ok('sodium-tampering-caught', 'the signature is refused' in s['paper'] and 'it does not open' in s['paper'],
       s.get('paper', '')[-160:])
    screen.shot('sodium')

    s = screen.open('coin')
    words = re.search(r'the whole wallet / ([a-z ]+?) / ', s.get('paper', ''))
    ok('coin-wallet', not trouble(s) and words and len(words.group(1).split()) == 12 and
       re.search(r'\bbc1q[0-9a-z]{38}\b', s['paper']) and re.search(r'\b0x[0-9a-fA-F]{40}\b', s['paper']),
       s.get('paper', '')[:300])
    first = re.search(r'\bbc1q[0-9a-z]{38}\b', s.get('paper', ''))
    s = screen.act(2, lambda s: 'Bitcoin address 1' in s['paper'])
    second = re.search(r'\bbc1q[0-9a-z]{38}\b', s.get('paper', ''))
    ok('coin-next-address', first and second and first.group(0) != second.group(0), said(s))
    s = screen.act(3, lambda s: "The signature is this key's" in s['paper'])
    ok('coin-signed', "The signature is this key's" in s['paper'], s.get('paper', '')[-160:])

    s = screen.open('barcode')
    s = screen.type('Hello, xTalk 123', lambda s: 'It says: Hello, xTalk 123' in s['out'])
    ok('barcode-qr', not trouble(s) and 'QR Code' in s['out'] and 'It says: Hello, xTalk 123' in s['out'] and
       inside(rect(s.get('view')), rect(s['stage'])), said(s))
    for number, kind in ((2, 'Data Matrix'), (3, 'Code 128'), (4, 'Aztec')):
        s = screen.act(number, lambda s: kind in s['out'] and 'It says: Hello, xTalk 123' in s['out'])
        ok('barcode-' + kind.lower().replace(' ', '-'), kind in s['out'] and 'It says: Hello, xTalk 123' in s['out'] and
           inside(rect(s.get('view')), rect(s['stage'])), said(s))
    screen.shot('barcode')

    s = screen.open('webp')
    s = screen.wait(lambda s: s['out'].startswith('WebP, quality 60'))
    ok('webp', not trouble(s) and s['out'].startswith('WebP, quality 60') and inside(rect(s.get('view')),
                                                                                    rect(s['stage'])), said(s))
    s = screen.act(3, lambda s: s['out'].startswith('WebP, lossless'))
    ok('webp-lossless', s['out'].startswith('WebP, lossless'), said(s))
    try:
        name, data = download(screen, 4)
        ok('webp-download', name == 'sunset.webp' and data[:4] == b'RIFF' and data[8:12] == b'WEBP',
           '%s, %d bytes' % (name, len(data)))
    except Exception as e:  # noqa: BLE001 (a download that never came is the failure)
        ok('webp-download', False, str(e)[:200])
    screen.shot('webp')

    s = screen.open('xlsx')
    ok('xlsx-table', not trouble(s) and s.get('paper', '').startswith('Month\tUnits\tPrice'), said(s))
    s = screen.act(1, lambda s: 'Read back' in s['out'])
    ok('xlsx-written-and-read-back', '=SUM(B2:B4) = 34' in s['out'] and 'came back the same' in s['out'], said(s))
    # a row added after the file was made is in the file that is downloaded,
    # and still in the table when the window has changed size
    s = screen.act(2, lambda s: 'April' in s.get('paper', ''))
    screen.resize(1100, 720)
    screen.page.wait_for_timeout(800)
    s = screen.state()
    ok('xlsx-row-kept-when-the-window-changes', 'April' in s.get('paper', ''), s.get('paper', '')[-60:])
    screen.resize(1280, 800)
    try:
        name, data = download(screen, 3)
        with zipfile.ZipFile(io.BytesIO(data)) as z:
            words, sheet = z.read('xl/sharedStrings.xml'), z.read('xl/worksheets/sheet1.xml')
        ok('xlsx-download', name == 'suite-showcase.xlsx' and b'January' in words, '%s, %d bytes' % (name, len(data)))
        ok('xlsx-download-has-the-added-row', b'April' in words and b'SUM(B2:B5)' in sheet, '%d bytes' % len(data))
    except Exception as e:  # noqa: BLE001
        ok('xlsx-download', False, str(e)[:200])


def check_desktop(browser, url, shots, expect, timeout):
    context = browser.new_context(viewport={'width': 1280, 'height': 800}, accept_downloads=True)
    screen = Screen(context, url, 'desktop', shots, expect, timeout)
    ok = screen.ok
    s = screen.state()
    whole = rect(s.get('rect'))
    ok('fills-the-window', s.get('class') == 'desktop' and whole == [0, 0, 1280, 800], '%s %s' % (s.get('class'), whole))
    lst, pane, code = rect(s.get('list')), rect(s.get('pane')), rect(s.get('code'))
    ok('list-beside-a-demo', shown(s.get('list')) and shown(s.get('pane')) and s.get('demo') == DEMOS[0] and
       lst and pane and lst[2] <= pane[0], 'list %s pane %s demo %s' % (s.get('list'), s.get('pane'), s.get('demo')))
    ok('code-in-a-column', shown(s.get('code')) and inside(code, pane) and code[0] >= rect(s['stage'])[2] and
       not shown(s.get('codebutton')) and not shown(s.get('back')), 'code %s stage %s' % (s.get('code'), s.get('stage')))
    rows = dict(x.split(':') for x in s.get('rows', '').split(';') if ':' in x)
    ok('twelve-rows', sorted(rows) == sorted(DEMOS) and all(inside(rect(r), lst, 1) for r in rows.values()),
       '%d rows' % len(rows))
    screen.shot('start')
    # a real click on a row opens its demo
    screen.page.mouse.click(*centre(rect(rows['sodium'])))
    s = screen.wait(lambda s: s['demo'] == 'sodium')
    ok('click-opens-a-demo', s.get('demo') == 'sodium' and s.get('title') == 'SodiumXT' and shown(s.get('input')),
       '%s %s' % (s.get('demo'), s.get('title')))
    check_demos(screen)
    # the look
    was = s.get('look')
    screen.call('ssToggleTheme')
    s = screen.wait(lambda s: s['look'] != was)
    ok('look-changes', s.get('look') in ('light', 'dark') and s.get('look') != was and not trouble(s), s.get('look', ''))
    screen.shot('other-look')
    screen.call('ssToggleTheme')
    screen.done()
    context.close()


def check_phone(playwright, browser, url, shots, expect, timeout):
    device = dict(playwright.devices['iPhone 13'])
    device.pop('default_browser_type', None)
    context = browser.new_context(**device)
    screen = Screen(context, url, 'phone', shots, expect, timeout)
    ok = screen.ok
    s = screen.state()
    whole = rect(s.get('rect'))
    ok('list-has-the-screen', s.get('class') == 'phone' and shown(s.get('list')) and not shown(s.get('pane')) and
       s.get('demo') == '' and whole and whole[2] == device['viewport']['width'],
       '%s list %s pane %s' % (s.get('class'), s.get('list'), s.get('pane')))
    rows = dict(x.split(':') for x in s.get('rows', '').split(';') if ':' in x)
    lefts = {rect(r)[0] for r in rows.values()}
    ok('rows-in-one-column', len(rows) == 12 and len(lefts) == 1 and
       all(rect(r)[2] <= whole[2] and rect(r)[3] - rect(r)[1] >= 44 for r in rows.values()), str(sorted(lefts)))
    screen.shot('list')
    # a tap opens the demo over the list
    screen.page.touchscreen.tap(*centre(rect(rows['box3d'])))
    s = screen.wait(lambda s: s['demo'] == 'box3d' and 'bodies' in s['out'])
    ok('tap-opens-a-demo', s.get('demo') == 'box3d' and shown(s.get('pane')) and not shown(s.get('list')) and
       shown(s.get('back')) and shown(s.get('codebutton')) and not shown(s.get('code')) and not trouble(s),
       'demo %s pane %s list %s' % (s.get('demo'), s.get('pane'), s.get('list')))
    parts = [rect(s.get(k)) for k in ('stage', 'out_rect', 'act1', 'act2', 'act3', 'view', 'back', 'codebutton', 'theme')]
    ok('all-within-the-screen', all(inside(r, whole) for r in parts), str(parts))
    stage = rect(s['stage'])
    ok('stage-has-room', stage[3] - stage[1] >= 200 and stage[2] - stage[0] >= 300, str(stage))
    ok('buttons-a-thumb-can-press', all(rect(s['act%d' % n])[3] - rect(s['act%d' % n])[1] >= 40 for n in (1, 2, 3)),
       s.get('act1', ''))
    # a tap on the picture throws a ball
    screen.page.touchscreen.tap(*centre(rect(s['view'])))
    s = screen.wait(lambda s: s['out'].startswith('16 bodies'))
    ok('tap-throws-a-ball', s['out'].startswith('16 bodies'), said(s))
    screen.shot('demo')
    screen.page.touchscreen.tap(*centre(rect(s['codebutton'])))
    s = screen.wait(lambda s: shown(s['code']))
    ok('code-over-the-stage', shown(s.get('code')) and inside(rect(s.get('code')), rect(s.get('pane'))) and
       rect(s['code'])[1] <= rect(s['stage'])[1], 'code %s' % s.get('code'))
    screen.shot('code')
    screen.page.touchscreen.tap(*centre(rect(s['back'])))
    s = screen.wait(lambda s: s['demo'] == '')
    ok('back-to-the-list', s.get('demo') == '' and shown(s.get('list')) and not shown(s.get('pane')),
       'demo %s list %s' % (s.get('demo'), s.get('list')))
    # every demo opens on a phone too, with its buttons within the screen
    for demo in DEMOS:
        s = screen.open(demo)
        acts = [rect(s['act%d' % n]) for n in (1, 2, 3, 4) if shown(s.get('act%d' % n))]
        ok('opens-' + demo, s.get('demo') == demo and not trouble(s) and acts and all(inside(r, whole) for r in acts) and
           inside(rect(s['stage']), whole), said(s)[:160])
    # on its side: a list and a demo side by side, and the stage still has room
    screen.open('render3d')
    screen.page.set_viewport_size({'width': device['viewport']['height'], 'height': device['viewport']['width']})
    s = screen.wait(lambda s: rect(s['rect'])[2] > rect(s['rect'])[3] and 'took' in s['out'])
    stage = rect(s.get('stage'))
    ok('on-its-side', rect(s['rect'])[2] > rect(s['rect'])[3] and shown(s.get('pane')) and stage and
       stage[3] - stage[1] >= 120 and inside(rect(s.get('view')), stage) and not trouble(s),
       'rect %s stage %s view %s' % (s.get('rect'), s.get('stage'), s.get('view')))
    screen.shot('on-its-side')
    screen.done()
    context.close()


def check_tablet(playwright, browser, url, shots, expect, timeout):
    device = dict(playwright.devices['iPad Mini'])
    device.pop('default_browser_type', None)
    context = browser.new_context(**device)
    screen = Screen(context, url, 'tablet', shots, expect, timeout)
    ok = screen.ok
    s = screen.state()
    lst, pane = rect(s.get('list')), rect(s.get('pane'))
    ok('list-beside-a-demo', s.get('class') == 'tablet' and shown(s.get('list')) and shown(s.get('pane')) and
       s.get('demo') == DEMOS[0] and lst and pane and lst[2] <= pane[0] and not shown(s.get('back')),
       '%s list %s pane %s' % (s.get('class'), s.get('list'), s.get('pane')))
    ok('code-when-asked', shown(s.get('codebutton')) and not shown(s.get('code')), 'code %s' % s.get('code'))
    screen.page.touchscreen.tap(*centre(rect(s['codebutton'])))
    s = screen.wait(lambda s: shown(s['code']))
    ok('code-shown', shown(s.get('code')) and inside(rect(s.get('code')), pane), 'code %s' % s.get('code'))
    screen.page.touchscreen.tap(*centre(rect(s['codebutton'])))
    rows = dict(x.split(':') for x in s.get('rows', '').split(';') if ':' in x)
    screen.page.touchscreen.tap(*centre(rect(rows['barcode'])))
    s = screen.wait(lambda s: s['demo'] == 'barcode' and 'It says' in s['out'])
    ok('tap-opens-a-demo', s.get('demo') == 'barcode' and 'It says: https://openxtalk.org/' in s.get('out', '') and
       shown(s.get('list')), said(s))
    screen.shot('demo')
    screen.done()
    context.close()


def check_player(playwright, browser, player, shots, expect, stack=None, timeout=120):
    """build_player.py --check's call: the showcase in the player it has
    just built (its folder). browser must let a page play sound."""
    if shots:
        os.makedirs(shots, exist_ok=True)
    server = serve(player, stack)
    try:
        url = page_url(server, stack)
        check_desktop(browser, url, shots, expect, timeout)
        check_phone(playwright, browser, url, shots, expect, timeout)
        check_tablet(playwright, browser, url, shots, expect, timeout)
    finally:
        server.shutdown()


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--player', required=True, help='a built Stack Player: its folder or its zip')
    ap.add_argument('--stack', help='the showcase stack to open instead of the player\'s sample')
    ap.add_argument('--shots', help='a folder for screenshots')
    ap.add_argument('--timeout', type=int, default=120, help='seconds for the stack to open (default 120)')
    args = ap.parse_args(argv)
    try:
        from playwright.sync_api import sync_playwright
    except ImportError:
        print('FAILED: the Python package playwright is missing')
        return 2
    player = args.player
    if os.path.isfile(player):
        folder = tempfile.mkdtemp(prefix='suite-showcase-player-')
        with zipfile.ZipFile(player) as z:
            z.extractall(folder)
        player = folder
    if not os.path.isfile(os.path.join(player, 'play', 'index.html')):
        inner = [d for d in sorted(os.listdir(player)) if os.path.isfile(os.path.join(player, d, 'play', 'index.html'))]
        if not inner:
            print('FAILED: %s has no play/index.html' % args.player)
            return 1
        player = os.path.join(player, inner[0])
    if args.stack and not os.path.isfile(args.stack):
        print('FAILED: there is no %s' % args.stack)
        return 1
    problems = []

    def expect(name, ok, detail=''):
        print('%s  %s%s' % ('PASS' if ok else 'FAIL', name, (': ' + detail) if detail else ''), flush=True)
        if not ok:
            problems.append(name)

    with sync_playwright() as p:
        browser = p.chromium.launch(executable_path=os.environ.get('OXT_CHROMIUM') or None,
                                    args=['--autoplay-policy=no-user-gesture-required'])
        try:
            check_player(p, browser, player, args.shots, expect, args.stack, args.timeout)
        finally:
            browser.close()
    if problems:
        print('SUITE SHOWCASE CHECK FAILED: %s' % ', '.join(problems))
        return 1
    print('SUITE SHOWCASE CHECK OK')
    return 0


if __name__ == '__main__':
    sys.exit(main())
