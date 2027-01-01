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

"""Check what a user and a script get for the windows of stacks in a web page.

  python3 tools/ci/web_window_check.py --runtime DIR (--engine FILE | --engine-cache DIR)
      [--browser NAME] [--work DIR] [--log FILE] [--only WORDS]... [--record]

What window_check.py does on a desktop, with its scenarios, its script and its way of
writing down what comes, for a web standalone in a browser. Playwright is the other
program: it moves the mouse, and what it says of the windows is what the page has of each
(engine/src/em-dc.js): where it is, its title bar, its close box, its edges, how much it
can be seen through, and the colour in the middle of it. tools/ci/window-check/web.txt
has what that was. The first stack that opens in a page has the page's own canvas and no
title bar. In "web" that is none of the stacks of the check, so that each is a window in
the page, and in "web-page" it is stack "Main", for the scenarios of PAGE.

Left out is what a page has not: a backdrop, another program in front, and minimizing and
maximizing.

--runtime is the web runtime and --engine the development engine that makes the
standalone, or --engine-cache where the one of the release that tools/ci/build_docs.sh
pins is or goes (web_check.py). "--record" writes the files anew, for a change that is
meant. What is written down is of Chromium. Exit status 0 when every scenario is as it
was, 1 otherwise. Needs the Python package playwright with its browser.
"""

import argparse
import json
import os
import shutil
import sys
import tempfile
import time

import web_check
import window_check
from clipboard_exchange import HERE, Wrong, log, report, run
from input_check import together, write_expected
from window_check import FOLDER, MAIN, NOWHERE, SCRIPT, Windows

MAIN_SCRIPT = os.path.join(HERE, 'web-window-check.livecodescript')
# The screen: what the browser shows of a page
SCREEN = {'width': 1280, 'height': 1024}
# What a page has none of, by the first word of an action
NOT_THERE = {'leave', 'come', 'show', 'minimize', 'maximize', 'restore', 'keyboard', 'busy', 'manage', 'quit'}
# The scenarios for the stack that has the page's canvas, by what their names begin with
PAGE = ('a stack is opened and closed', 'a stack is made', 'the style is "modeless"', 'one way to be open',
        '"go invisible"', 'another stack in the same window', 'it is deleted while it is open', 'the screen is locked',
        'a script moves it', 'a script resizes it', 'smaller and larger', 'its card is scaled', 'what a script sees',
        'and in full screen', 'full screen', 'it is full screen when it opens', 'it is closed while it is full screen',
        'it is resized while it is full screen', 'it is translucent', 'the mouse goes through it', 'two stacks',
        'a palette over two stacks', 'a modal stack', 'a popup', 'a user moves a palette')

# The steps for the script, one after the other. It asks for the next one (next) and says
# what it said (said); "oxtStep" gives it one, and is over when it has been done.
STEPS = """
window.oxtSteps = {
  waiting: [], doing: [],
  next: function() {
    var step = this.waiting.shift();
    if (!step) { return ''; }
    this.doing.push(step);
    return encodeURIComponent(step.script);
  },
  said: function(text) {
    this.doing.pop().over(decodeURIComponent(text.replace(/\\+/g, ' ')).replace(/\\r\\n/g, '\\n'));
  }
};
window.oxtStep = function(script) {
  return new Promise(function(over, fails) {
    window.oxtSteps.waiting.push({script: script, over: over});
    setTimeout(function() { fails(new Error('the engine did not do it: ' + script)); }, 30000);
  });
};
"""

# The windows that the page shows, the one in front first
LOOK = """() => {
  const main = document.querySelector('canvas').parentElement;
  const shown = element => element.getClientRects().length > 0;
  const all = [main, ...document.querySelectorAll('.oxt-window')].filter(
    (element, n) => shown(element) && element.querySelector('canvas[data-lc-window-id]'));
  // (each later one is above what has the same z-index, as the page has it)
  const order = all.map((element, n) => [element === main ? -1 : Number(element.style.zIndex), n, element])
    .sort((a, b) => b[0] - a[0] || b[1] - a[1]).map(one => one[2]);
  const canvasOf = element => element.querySelector('canvas[data-lc-window-id]');
  return order.map(element => {
    const canvas = canvasOf(element), at = canvas.getBoundingClientRect();
    const part = name => [...element.children].find(one => one.classList.contains('oxt-window-' + name));
    const there = one => one && shown(one);
    const title = part('title'), is = [];
    if (element === main) {
      is.push("the page's canvas");
    } else if (!there(title)) {
      is.push('no title bar');
    } else {
      is.push((element.classList.contains('oxt-window-utility') ? 'narrow title bar' : 'title bar') +
              (there(title.querySelector('.oxt-window-close')) ? ' with a close box' : ''));
    }
    const edges = [...element.children].filter(one => one.classList.contains('oxt-window-edge') && shown(one)).length;
    if (edges) { is.push(edges + ' edges'); }
    if (element.oxtLayer) { is.push('layer ' + element.oxtLayer); }
    if (element.classList.contains('oxt-window-active')) { is.push('active'); }
    if (element.classList.contains('oxt-window-disabled')) { is.push('disabled'); }
    if (element.classList.contains('oxt-ignores-mouse')) { is.push('the mouse goes through'); }
    if (element.style.opacity) { is.push('opacity ' + Number(element.style.opacity).toFixed(2)); }
    if (document.fullscreenElement && document.fullscreenElement.contains(element)) { is.push('on all of the screen'); }
    const has = {name: element === main ? 'the page' : title.textContent ? title.firstElementChild.textContent : '',
                 at: [Math.round(at.left), Math.round(at.top)], size: [Math.round(at.width), Math.round(at.height)], is: is};
    if (there(title)) { has.frame = [0, title.offsetHeight, 0, 0]; }
    // The colour in the middle: of the first window there that is not seen through at that place
    const x = at.left + at.width / 2, y = at.top + at.height / 2;
    if (x >= 0 && y >= 0 && x < innerWidth && y < innerHeight) {
      for (const other of order) {
        const its = canvasOf(other), place = its.getBoundingClientRect();
        if (x < place.left || y < place.top || x >= place.right || y >= place.bottom || !its.width) { continue; }
        const pixel = its.getContext('2d').getImageData(Math.floor((x - place.left) * its.width / place.width),
                                                        Math.floor((y - place.top) * its.height / place.height), 1, 1).data;
        if (pixel[3] > 0) { has.looks = [pixel[0], pixel[1], pixel[2]]; break; }
      }
      has.looks = has.looks || [255, 255, 255];
    }
    return has;
  });
}"""


def scenarios(kind):
    """Those of window_check.py that a page has all of: their names and actions"""
    out = []
    for name, actions in window_check.scenarios('web'):
        if 'backdrop' in name or any(action.split(' ')[0] in NOT_THERE for action in actions):
            continue
        if kind == 'web-page':
            if not name.startswith(PAGE):
                continue
            # (the canvas has no title bar to take hold of, and no close box)
            actions = [action for action in actions if not action.startswith(('drag Main', 'size Main', 'close Main'))]
        out.append((name, actions))
    return out


class Engine:
    """The engine in a page of its own, as clipboard_exchange.py has one that is a program"""
    def __init__(self, browser, url):
        self.browser = browser
        self.url = url
        self.context = self.page = None
        self.errors = []
        # (what window_check.py asks whether it runs)
        self.proc = self

    def start(self):
        self.errors = []
        self.context = self.browser.new_context(viewport=SCREEN)
        self.page = self.context.new_page()
        self.page.on('pageerror', lambda error: self.errors.append(str(error)))
        self.page.on('crash', lambda _: self.errors.append('the page crashed'))
        self.page.add_init_script(STEPS)
        self.page.goto(self.url)

    def poll(self):
        """None while it runs"""
        return None if self.page is not None and not self.errors else 1

    def stop(self):
        if self.context is not None:
            self.context.close()
        self.context = self.page = None

    def quit(self):
        """Closes the page, and 0 when it had no error"""
        said = self.errors
        self.stop()
        if said:
            raise Wrong('the page threw: %s' % '; '.join(said)[:1000])
        return 0


class Test:
    """A browser with the page, as the checks on a desktop have a screen with an engine"""
    def __init__(self, browser_name, url):
        from playwright.sync_api import sync_playwright
        self.playwright = sync_playwright().start()
        self.browser = getattr(self.playwright, browser_name).launch()
        self.engine = Engine(self.browser, url)

    def do(self, script):
        """What these lines of script say"""
        from playwright.sync_api import Error
        if self.engine.page is None:
            self.engine.start()
        try:
            said = self.engine.page.evaluate('script => window.oxtStep(script)', script)
        except Error as error:
            raise Wrong('%s%s' % (error, ''.join('\n    the page threw: %s' % line for line in self.engine.errors)))
        return said[:-1] if said.endswith('\n') else said

    def close(self):
        self.engine.stop()
        self.browser.close()
        self.playwright.stop()


class WebWindows(Windows):
    """The engine with its stacks, and the browser's mouse and what the page has of their windows"""
    def __init__(self, test, platform, words):
        self.test = test
        self.platform = platform
        self.do('start using stack (specialFolderPath("resources") & "/%s")\nwindowCheckStart' % os.path.basename(SCRIPT))
        self.clear()

    def clear(self):
        super().clear()
        # (the keyboard is the page's at the start of each, as after a click beside the stacks.
        # Before the first click it is nobody's)
        self.tell(['press 1', 'release 1'])
        self.do('windowCheckSettle\nget windowCheckGot()')

    def do(self, script):
        if self.test.engine.page is not None and self.test.engine.poll() is not None:
            raise Wrong('the engine has ended: %s' % '; '.join(self.test.engine.errors)[:1000])
        return self.test.do(script)

    def tell(self, lines):
        """The browser does these, which are those of the other programs (x11_peer.py)"""
        page, out = self.test.engine.page, []
        buttons = {'1': 'left', '2': 'middle', '3': 'right'}
        for line in lines:
            word, _, rest = line.partition(' ')
            if word == 'move':
                page.mouse.move(*(int(n) for n in rest.split()))
            elif word == 'press':
                page.mouse.down(button=buttons[rest])
            elif word == 'release':
                page.mouse.up(button=buttons[rest])
            elif word == 'down':
                page.keyboard.down(rest)
            elif word == 'up':
                page.keyboard.up(rest)
            elif word == 'wait':
                page.wait_for_timeout(int(rest))
            elif word == 'taskbar' and rest.startswith('close '):
                self.close_box(rest[6:])
            elif word == 'windows':
                out += ['WINDOW ' + json.dumps(window) for window in self.seen_by_page()]
            else:
                raise Wrong('a page cannot do "%s"' % line)
        return out

    def seen_by_page(self):
        windows = self.test.engine.page.evaluate(LOOK)
        for window in windows:
            window.setdefault('looks', None)
        # (the canvas of "Exchange", which is there all the time)
        return [window for window in windows if self.platform == 'web-page' or window['name'] != 'the page']

    def windows(self):
        return [json.loads(line[7:]) for line in self.tell(['windows'])]

    def close_box(self, name):
        """A click on its close box"""
        window = self.named(name)
        if not any(word.endswith('close box') for word in window['is']):
            raise Wrong('"%s" has no close box' % name)
        (x, y), (width, _) = window['at'], window['size']
        self.tell(['move %d %d' % (x + width - 14, y - window['frame'][1] // 2), 'press 1', 'release 1',
                   'move ' + NOWHERE.replace(',', ' ')])

    def named(self, name):
        # (the stack that has the page's canvas has no title there)
        return super().named('the page' if self.platform == 'web-page' and 'stack "%s"' % name == MAIN else name)

    def works(self):
        return self.test.engine.poll() is None

    def close(self):
        pass


def make_site(args, work):
    """The standalone that the check opens"""
    runtime = os.path.abspath(args.runtime)
    version, js, wasm, html = web_check.runtime_files(runtime)
    engine = (os.path.abspath(args.engine) if args.engine else
              web_check.fetch_engine(os.path.abspath(args.engine_cache)))
    log('Deploying with %s' % engine)
    startup = web_check.deploy(engine, runtime, version, work, 180, kind='tests', script=MAIN_SCRIPT)
    site = os.path.join(work, 'site')
    shutil.rmtree(site, ignore_errors=True)
    web_check.make_standalone(runtime, js, wasm, html, startup, site, title='Window Check',
                              files=[('boot/standalone/' + os.path.basename(SCRIPT), SCRIPT)])
    return site


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--runtime', required=True, help='the web runtime folder')
    ap.add_argument('--engine', help='a development engine (LiveCode-Community)')
    ap.add_argument('--engine-cache', help='download the pinned development engine into this folder')
    ap.add_argument('--browser', choices=('chromium', 'firefox', 'webkit'), default='chromium',
                    help='the browser that opens the page (default: chromium)')
    ap.add_argument('--work', help='the work folder (default: a temporary folder)')
    ap.add_argument('--log', help='write the results to this file too')
    ap.add_argument('--only', action='append', metavar='WORDS',
                    help='only the scenarios with these words in their names (may be given more than once)')
    ap.add_argument('--kind', action='append', choices=('web', 'web-page'),
                    help='only these windows: those in a page, or the page\'s own canvas (default: both)')
    ap.add_argument('--record', action='store_true', help='write down what comes instead of comparing it')
    ap.add_argument('--parts', type=int, default=3, metavar='N', help='how many pages at the same time (default: 3)')
    args = ap.parse_args(argv)
    if bool(args.engine) == bool(args.engine_cache):
        ap.error('pass one of --engine and --engine-cache')
    work = os.path.abspath(args.work) if args.work else tempfile.mkdtemp(prefix='oxt-web-windows-')
    os.makedirs(work, exist_ok=True)
    try:
        server = web_check.make_server(make_site(args, work))
    except web_check.CheckError as error:
        log('error: %s' % error)
        return 2
    status = 0
    folder = os.path.join(HERE, FOLDER)
    try:
        for kind in args.kind or ('web', 'web-page'):
            began = time.time()
            url = 'http://127.0.0.1:%d/%s.html%s' % (server.server_address[1], web_check.STACK_NAME,
                                                     '?page' if kind == 'web-page' else '')
            record = {} if args.record else None

            def one(part, parts):
                # (Playwright is for the thread that started it)
                checks = window_check.checks(kind, kind, lambda test: [], record, part, parts, windows=WebWindows,
                                             what=scenarios, folder=folder)
                yield from run(Test(args.browser, url), checks, args.only)

            parts = 1 if args.only else args.parts
            log('The windows in a page:' if kind == 'web' else "The stack that has the page's canvas:")
            status |= report(together([one(part, parts) for part in range(parts)]),
                             args.log and args.log.replace('.log', '-%s.log' % kind))
            log('%d seconds' % (time.time() - began))
            if record:
                known = window_check.known_of(kind, folder) if args.only is not None else {}
                known.update(record)
                write_expected(kind, {name: known[name] for name, _ in scenarios(kind) if name in known},
                               folder, FOLDER)
    finally:
        server.shutdown()
    return status


if __name__ == '__main__':
    sys.exit(main())
