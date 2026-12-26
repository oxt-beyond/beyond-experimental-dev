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

"""The pictures of tools/ci/ui_tour_more.py of the web IDE, in a browser:
its menus, open, the small dialogs, the Script Editor's panes and every
section of the Inspector for each kind of object, light or dark, under the
names they have on a desktop.

  python3 tools/ci/ui_tour_more_web.py --site DIR|ZIP --out DIR
      [--appearance light|dark] [--with-tour] [--only NAMES] [--browsers N]

--site is a web IDE: the zip that a release and each build of main have
(OXT-Beyond-<version>-web-ide.zip), the folder of it, or the site that
tools/web-ide/build_site.py makes. No build runs this: it is for a look
through all of the web IDE's windows, by hand (the workflow ui-tour.yml with
"runner" at "web", or this command), so that two builds can be compared.
tools/ci/web_ide_tour.py is the check of the web IDE that every build runs.

The steps are the desktop's, tools/ci/ui-tour-more.livecodescript's, and
with --with-tour the IDE tour's own before them. What they ask of the system
is asked of the page (tools/ci/ui-tour-more-web.livecodescript, web_script),
and the PageHand here does it with Chromium's mouse, keyboard and pictures.
The page knows which windows are open on it, so a menu or a dialog need not
be found by what changes on the screen, as on a desktop. The script goes
into a copy of the site as an extension of the IDE's, as web_ide_tour.py's
does.

A picture has the page as a person sees it, with the title bars that the
page gives the IDE's windows. The steps are shared out between --browsers
browsers (4), a page for no more than 40 of them; some want a page of their
own (FRESH), and some have nothing to show in a browser (NOT_HERE). A step
that ends the page fails alone: a new page goes on after it.

<out>/shots, <out>/tour.txt and <out>/words.txt are as ui_tour_more.py
leaves them, and so is the list of words that do not fit. The steps look
after more than their pictures, and for some a browser is not what they want
(a shell, the system's fonts, a printer, a file beside the IDE): these say
so, after their pictures or before them, and are named at the end.

Exit status 0 when every step was run to its end, whether or not it found
what it wanted. Needs Python 3.8 or later and the Python package playwright
with its Chromium (python3 -m playwright install chromium).
"""

import argparse
import concurrent.futures
import os
import re
import shutil
import sys
import tempfile
import time
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import ui_tour  # noqa: E402
import ui_tour_more  # noqa: E402
import ui_tour_words  # noqa: E402
import web_ide_tour  # noqa: E402
from ui_tour_more import Hand, HandError, System  # noqa: E402

LAYER = os.path.join(HERE, 'ui-tour-more-web.livecodescript')
log = ui_tour.log

# The steps that begin a page of their own. The tour's minimize-restore puts
# the web IDE's windows into the page's corner, where no menu opens in full;
# and the engine's own print dialog comes up later than its step waits for
# it, in front of the plugins' windows
FRESH = 'more-menu-file', 'more-plugin-dictionary'
MOST = 40

# The browser's own file picker and print dialog are no part of its page: a
# picture of the page has nothing of them
NOT_HERE = ('more-system-open', 'more-system-open-several', 'more-system-folder', 'more-system-printer',
            'more-system-page-setup')

# The page's side of the script, there before the IDE starts: go and only
# are for the script, which records its lines; ready and done are the number
# of the last acts the hand is ready with and has done, and said is what it
# says of them
PAGE_SCRIPT = '''
window.oxtTour = {
  go: false, only: '', ready: 0, done: 0, said: '', lines: [], numbers: new WeakMap(), last: 0,
  record: function(line) { this.lines.push(String(line)); },
  take: function() { var lines = this.lines; this.lines = []; return lines; }
};
'''

# The menus and the page's own dialogs that are to be seen, a number for
# each that it keeps, with where they are. (Layer 3 is the engine's menus and
# tooltips: setWindowFrame in engine/src/em-dc.js)
WINDOWS = '''() => {
  var tour = window.oxtTour, found = {};
  document.querySelectorAll('.oxt-window, .oxt-dialog').forEach(function(e) {
    if (e.classList.contains('oxt-window') && e.oxtLayer !== 3) return;
    var at = e.getBoundingClientRect();
    if (!at.width || !at.height || getComputedStyle(e).visibility === 'hidden') return;
    if (!tour.numbers.has(e)) tour.numbers.set(e, ++tour.last);
    found[tour.numbers.get(e)] = [at.left, at.top, at.right, at.bottom].map(Math.round);
  });
  return found;
}'''


# ---------------------------------------------------------------------------
# The script

def handlers(script):
    """The handlers of a script, in order: (the kind, the name, what it
    takes)."""
    return re.findall(r'(?m)^(?:private )?(on|command|function) (\w+) *(.*)$', script)


def web_script(tour, more, layer, with_tour=False):
    """The script the web IDE runs: the desktop's (ui_tour_more.compose),
    with the layer's handlers after it. Of the desktop's, a handler that the
    layer has too gets another name, desktop before its own, by which the
    layer's can call it, or goes when it does not; and nothing starts it but
    the layer."""
    text = ui_tour_more.compose(tour, more, with_tour)
    theirs = {name: (kind, takes) for kind, name, takes in handlers(text)}
    text = without(text, 'openStack')
    for kind, name, takes in handlers(layer):
        if name.startswith('web') or name == 'extensionInitialize':
            continue
        if theirs.get(name) != (kind, takes):
            raise ValueError('the layer has %s %s %s, the desktop %s' % (kind, name, takes, theirs.get(name)))
        other = 'desktop' + name[0].upper() + name[1:]
        if re.search(r'\b%s\b' % other, layer):
            block = handler(text, name)
            text = text.replace(block, re.sub(r'\b(on|command|function|end|exit|pass) %s\b' % name,
                                              r'\g<1> ' + other, block))
        else:
            text = without(text, name)
    return text.rstrip('\n') + '\n\n' + layer


def handler(text, name):
    found = re.findall(r'(?ms)^(?:private )?(?:on|command|function) %s\b.*?^end %s$\n?' % (name, name), text)
    if len(found) != 1:
        raise ValueError('the desktop\'s script has %d handlers %s' % (len(found), name))
    return found[0]


def without(text, name):
    return text.replace(handler(text, name), '')


def parts(names):
    """The steps, shared out: those of each page."""
    found = []
    for name in names:
        if not found or name in FRESH or len(found[-1]) == MOST:
            found.append([])
        found[-1].append(name)
    return found


# ---------------------------------------------------------------------------
# The page

# What Playwright calls the keys of the hand's acts
KEYS = {'Return': 'Enter', 'Left': 'ArrowLeft', 'Right': 'ArrowRight', 'Up': 'ArrowUp', 'Down': 'ArrowDown'}


class PageSystem(System):
    """The web IDE's page: the mouse, the keyboard, its pictures, and the
    menus and dialogs that are open on it."""

    def __init__(self, page):
        self.page = page

    def move(self, x, y):
        self.page.mouse.move(x, y)

    def press(self, x, y, right=False):
        self.page.mouse.click(x, y, button='right' if right else 'left')

    def beside(self):
        size = self.page.viewport_size
        self.press(size['width'] - 12, size['height'] - 12)

    def key(self, name):
        self.page.keyboard.press(KEYS.get(name, name))

    def type(self, words):
        self.page.keyboard.type(words, delay=90)

    def windows(self):
        return {number: tuple(box) for number, box in self.page.evaluate(WINDOWS).items()}

    def asks(self):
        """Whether a dialog of the page's is open."""
        return self.page.evaluate("document.querySelector('.oxt-dialog') !== null")

    def picture(self, path, box=None):
        """A picture of the page, or of what of the box is on it."""
        size = self.page.viewport_size
        left, top, right, bottom = box or (0, 0, size['width'], size['height'])
        left, top, right, bottom = max(0, left), max(0, top), min(size['width'], right), min(size['height'], bottom)
        if right <= left or bottom <= top:
            raise HandError('nothing of %s is on the page' % (box,))
        self.page.screenshot(path=path, clip={'x': left, 'y': top, 'width': right - left, 'height': bottom - top})


class PageHand(Hand):
    """The hand in a page. What opened is the windows that were not there at
    the look (or any, when there was none): no picture is compared."""

    def start(self):
        super().start()
        self.there = {}
        self.open = {}

    def act_look(self, words):
        self.there, self.open = self.system.windows(), {}

    def opened(self):
        return {k: v for k, v in self.system.windows().items() if k not in self.there}

    def act_opened(self, words):
        started = self.clock()
        if not self.settle(int(words.split()[0]) / 1000.0, 1):
            raise HandError('nothing opened in %s ms' % words.split()[0])
        self.said.append('said open after %d ms, %s' % (1000 * (self.clock() - started), self.around()))

    def submenu(self, x, y):
        if not self.open:
            raise HandError('no menu was open to go onto an item of')
        many = len(self.open) + 1
        self.system.move(x - 8, y - 2)
        self.sleep(0.05)
        self.system.move(x, y)
        if not self.settle(4.0, many):
            raise HandError('no submenu opened beside the item in 4 s')

    def settle(self, seconds, least):
        """Looks until at least so many windows have opened and are the same
        twice; False when they are not in time."""
        until, last = self.clock() + seconds, None
        while True:
            self.open = self.opened()
            if len(self.open) >= least and self.open == last:
                # (drawn, too)
                self.sleep(0.2)
                return True
            if self.clock() > until:
                return False
            last = self.open
            self.sleep(0.1)

    def around(self):
        """The box round all that opened."""
        boxes = list(self.open.values())
        return tuple(f(box[side] for box in boxes) for side, f in enumerate((min, min, max, max)))

    def act_take(self, words):
        self.open = self.opened()
        if not self.open:
            raise HandError('no picture %s: nothing is open' % words)
        self.shoot(words, self.around(), self.MARGIN)

    def act_shot(self, words):
        """shot NAME LEFT,TOP,RIGHT,BOTTOM: a picture of that part of the
        page"""
        name, box = words.split()
        self.shoot(name, tuple(round(float(x)) for x in box.split(',')))

    def shoot(self, name, box, margin=0):
        self.system.picture(os.path.join(self.shots, name + '.png'), ui_tour_more.grow(box, margin))
        self.said.append('took %s %d,%d,%d,%d' % ((name,) + box))

    def act_away(self, words):
        """away: closes what opened: a menu with Escape, and its submenu
        first; a dialog of the page's with Escape when it has a button
        Cancel, and else with Return, for its last button. As on a desktop,
        a menu that Escape does not close (the Script Editor keeps the key)
        goes with a press where nothing is, the page's last corner"""
        for attempt in range(8):
            was = self.opened()
            if not was:
                return
            if self.system.asks():
                self.system.key('Return' if attempt % 2 else 'Escape')
            elif attempt < 4:
                self.system.key('Escape')
            else:
                self.system.beside()
            until = self.clock() + 0.6
            while self.clock() < until and self.opened() == was:
                self.sleep(0.05)
        raise HandError('what opened is still there after Escape')

    def witness(self, text):
        names = [x.split()[1] for x in text.splitlines() if x.split()[:1] == ['take'] and len(x.split()) > 1]
        if names:
            try:
                self.system.picture(os.path.join(self.shots, names[0] + '-failed.png'))
            except Exception as e:  # noqa: BLE001 (the first failure is the one to tell)
                log('No picture of the page of %s: %s' % (names[0], e))


def session(page, url, names, shots, quiet=150):
    """The steps names in a page that is new; the lines the script records,
    and those of its windows' words. The last is DONE when it went to its
    end; the page can end before (the engine stops, or the script says
    nothing for quiet seconds)."""
    lines, words = [], []
    hand = PageHand(PageSystem(page), shots, sleep=lambda seconds: page.wait_for_timeout(1000 * seconds))
    page.on('pageerror', lambda e: lines.append('INFO an error in the page: %s' % ' '.join(str(e).split())))
    page.on('crash', lambda _: lines.append('INFO the browser\'s page crashed'))
    try:
        page.goto(url)
        page.wait_for_function('%s || %s' % (web_ide_tour.OPENED, web_ide_tour.FAILED), timeout=1000 * quiet)
        page.wait_for_timeout(3000)
        # (what it tells who comes for the first time)
        note = page.locator('#note button')
        if note.is_visible():
            note.click()
        page.evaluate('names => { oxtTour.only = names; oxtTour.go = true; }', ','.join(names))
        heard = time.monotonic()
        while True:
            told = page.evaluate('oxtTour.take()')
            for line in told:
                first, _, rest = line.partition('\n')
                if first == 'WORDS':
                    words += [x for x in rest.split('\n') if x]
                elif first.startswith('HAND '):
                    number = int(first.split()[1])
                    said = hand.do(rest, lambda: page.evaluate('n => { oxtTour.ready = n; }', number))
                    page.evaluate('x => { oxtTour.said = x[1]; oxtTour.ready = oxtTour.done = x[0]; }',
                                  [number, '\n'.join(said)])
                else:
                    lines.append(line)
            if told:
                heard = time.monotonic()
                if any(x.startswith('DONE') for x in lines):
                    break
            elif page.evaluate(web_ide_tour.FAILED):
                lines.append('INFO the page stopped: %s' % ' '.join(
                    page.evaluate("document.getElementById('error').textContent").split()))
                break
            elif time.monotonic() - heard > quiet:
                lines.append('INFO nothing from the script for %d s: the page is closed' % quiet)
                break
            else:
                page.wait_for_timeout(50)
    except Exception as e:  # noqa: BLE001 (the browser's own error: the page is gone, or did not open)
        lines.append('INFO the page ended: %s' % ' '.join(str(e).split())[:300])
    return lines, words


def run_part(number, names, url, shots, appearance):
    """The steps of one part in a browser of its own, in as many pages as it
    takes; its lines and its windows' words."""
    from playwright.sync_api import sync_playwright

    lines, words, left = [], [], names
    with sync_playwright() as p:
        browser = p.chromium.launch()
        try:
            while left:
                started = time.monotonic()
                page = browser.new_page(viewport={'width': web_ide_tour.WIDTH, 'height': web_ide_tour.HEIGHT},
                                        color_scheme=appearance)
                page.add_init_script(PAGE_SCRIPT)
                its, more = session(page, url, left, shots)
                try:
                    page.close()
                except Exception:  # noqa: BLE001 (it crashed)
                    browser.close()
                    browser = p.chromium.launch()
                words += more
                lines += [x for x in its if not x.startswith('DONE')]
                done = [x for x in its if x.startswith('STEP ')]
                log('Page %d: %d steps in %d s' % (number, len(done), time.monotonic() - started))
                if any(x.startswith('DONE') for x in its):
                    break
                left, stopped = ui_tour_more.steps_left(left, its)
                if stopped:
                    lines.append('STEP %s FAILED the page ended in it' % stopped)
                    log('Page %d: %s' % (number, lines[-1]))
                elif not done:
                    log('Page %d: the IDE did not start: %s' % (number, its[-1] if its else ''))
        finally:
            browser.close()
    return lines, words


# ---------------------------------------------------------------------------
# The run

def site_folder(site, folder):
    """The folder with the web IDE's page: site, or where in the folder a
    zip was unpacked to it is."""
    if os.path.isfile(site):
        with zipfile.ZipFile(site) as z:
            z.extractall(folder)
        site = folder
    for path, _, names in os.walk(site):
        if 'index.html' in names and 'ide.zip' in names:
            return path
    raise ValueError('%s is no web IDE: it has no index.html with an ide.zip beside it' % site)


def read(path):
    # (the tour's script begins with a byte order mark)
    with open(path, encoding='utf-8-sig') as f:
        return f.read()


def main(argv=None):
    ap = argparse.ArgumentParser(description='Screenshots of the web IDE\'s menus, small dialogs and panes.')
    ap.add_argument('--site', required=True, metavar='DIR|ZIP', help='the web IDE')
    ap.add_argument('--out', required=True, metavar='DIR', help='folder for the pictures and the lines')
    ap.add_argument('--appearance', choices=('light', 'dark'), default='light',
                    help='the appearance the browser asks pages for (default: %(default)s)')
    ap.add_argument('--with-tour', action='store_true', help='the IDE tour\'s own steps too, before the added ones')
    ap.add_argument('--only', default='', help='comma-separated steps to run (default: all)')
    ap.add_argument('--browsers', type=int, default=4, metavar='N', help='how many at a time (default: %(default)s)')
    args = ap.parse_args(argv)

    tour, more, layer = read(ui_tour.SCRIPT), read(ui_tour_more.STEPS), read(LAYER)
    names = [x for x in ui_tour_more.all_steps(tour, more, args.with_tour) if x not in NOT_HERE]
    if args.only:
        only = args.only.split(',')
        unknown = [x for x in only if x not in names]
        if unknown:
            ap.error('no step %s, or not in a browser' % ', '.join(unknown))
        names = [x for x in names if x in only]

    out = os.path.abspath(args.out)
    if os.path.isdir(out):
        shutil.rmtree(out)
    shots = os.path.join(out, 'shots')
    os.makedirs(shots)
    script = os.path.join(out, 'oxt_ui_tour.livecodescript')
    with open(script, 'w', encoding='utf-8', newline='\n') as f:
        f.write(web_script(tour, more, layer, args.with_tour))
    work = tempfile.mkdtemp(prefix='oxt-web-ide-')
    try:
        site = web_ide_tour.make_site(site_folder(args.site, os.path.join(work, 'zip')), work, script)
        server = web_ide_tour.serve(site)
        url = 'http://127.0.0.1:%d/' % server.server_address[1]
        try:
            with concurrent.futures.ThreadPoolExecutor(max(1, args.browsers)) as pool:
                ran = list(pool.map(lambda part: run_part(part[0], part[1], url, shots, args.appearance),
                                    enumerate(parts(names), 1)))
        finally:
            server.shutdown()
            server.server_close()
    finally:
        shutil.rmtree(work, ignore_errors=True)

    lines = [x for part in ran for x in part[0]]
    for name, its in (('tour.txt', lines), ('words.txt', [x for part in ran for x in part[1]])):
        with open(os.path.join(out, name), 'w', encoding='utf-8', newline='\n') as f:
            f.writelines(x + '\n' for x in its)
    # (the log is as the desktop's, for tools/ci/print_images.py and whoever
    # reads the lines of the run out of it)
    log('::group::The script\'s lines (%s)' % args.appearance)
    for x in lines:
        log(x)
    log('::endgroup::')
    words = ui_tour_words.lines(out)
    log('::group::Words that do not fit, lie over others or can hardly be read (%d)' % len(words))
    for x in words:
        log(x)
    log('::endgroup::')
    # (which steps ended, and how)
    said = {x.split()[1]: x for x in lines if x.startswith('STEP ') and len(x.split()) > 2}
    lost = [x for x in names if x not in said or 'the page ended in it' in said[x]]
    with open(os.path.join(out, 'tour.txt'), 'a', encoding='utf-8', newline='\n') as f:
        f.writelines(x + '\n' for x in words + ([] if lost else ['DONE']))
    pictures = sorted(os.listdir(shots))
    if os.environ.get('GITHUB_ACTIONS') == 'true':
        log('::group::Snapshots (%d, base64 for tools/ci/print_images.py)' % len(pictures))
        for name in pictures:
            ui_tour.print_image('%s/%s' % (args.appearance, name), os.path.join(shots, name))
        log('::endgroup::')
    failed = [x for x in names if x not in lost and ' FAILED' in said[x]]
    log('The added IDE screenshots (%s): %d pictures of the web IDE, %d of %d steps run to their end%s; not as they '
        'want it on a desktop: %s; script errors in the IDE\'s windows: %d.' % (
            args.appearance, len(pictures), len(names) - len(lost), len(names),
            ' (not ' + ', '.join(lost) + ')' if lost else '', ', '.join(failed) or 'none',
            sum(x.startswith('ERROR ') for x in lines)))
    return 1 if lost else 0


if __name__ == '__main__':
    sys.exit(main())
