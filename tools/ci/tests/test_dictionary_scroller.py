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

"""The Dictionary and the guides scroll in a box of their own, as a
window's content does (Brian Milby, #684): the page itself no longer
scrolls or bounces, and the Dictionary's toolbar stays where it is. What
the page did before must still work in the box (seth, 2026-12-02):

- printing (Print to PDF, or the online Dictionary printed) gives the
  whole entry or guide, on as many pages as it needs, not one page of
  what was on the screen;
- Page Down and Page Up scroll the Dictionary from its search box, where
  it opens with the focus, and a key that does not change the search
  leaves the page where it is;
- the toolbar keeps its side padding and ends where the scrollbar
  starts, so it hides no part of it;
- the guide's section list marks the section at the top, also after the
  guide's height changed while it was scrolled.

The pages are made from the repository's viewer with long test entries
(the Dictionary as tools/pages/build_dictionary.py makes the online one,
the guide from guide.html.template as the IDE fills it) and opened in
Chromium through Node's Playwright, with its scrollbars shown; those
cases skip when there is no node or no playwright, and the ones on the
files' text run everywhere.

  python3 -m unittest discover -s tools/ci/tests
"""

import json
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile
import unittest

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, os.path.join(REPO, 'tools', 'pages'))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import build_dictionary  # noqa: E402
import test_dictionary_deep_link as deep  # noqa: E402
import test_pages_dictionary as made  # noqa: E402

VIEWER = made.VIEWER
PARAGRAPH = ('Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod '
             'tempor incididunt ut labore et dolore magna aliqua. ') * 4

# Entries long enough to need several screens and several printed pages
SCRIPT = [
    {'id': 'livecode_script-%d' % i, 'name': 'cmd%02d' % i, 'display name': 'cmd%02d' % i,
     'library': 'livecode_script', 'type': 'command', 'syntax': ['cmd%02d <x>' % i],
     'display syntax': ['cmd%02d <x>' % i], 'summary': 'The summary of cmd%02d.' % i,
     'description': '\n\n'.join('Paragraph %d. %s' % (p, PARAGRAPH) for p in range(40))}
    for i in range(1, 30)
]
BUILDER = [dict(e, **{'display syntax': e['syntax']}) for e in made.BUILDER]

GUIDE_HOLES = {
    '[[tDocsCSSFolder]]': 'css',
    '[[tDocsJSFolder]]': 'js',
    '[[tDataPath]]': 'built_guide.js',
    '[[tRepoGuidesFolder]]': 'repo',
    '[[tIDEGuidesFolder]]': 'ide',
}


def guide_markdown():
    parts = []
    for s in range(1, 11):
        parts.append('# Section %d\n' % s)
        for p in range(1, 4):
            parts.append('## Part %d.%d\n\n%s\n\n%s\n' % (s, p, PARAGRAPH, PARAGRAPH))
    return '\n'.join(parts)


def make_guide(folder):
    """guide.html with the viewer's css/ and js/, and one long guide, as
    the IDE writes built_guide.js (oxtIDERegenerateBuiltGuides)."""
    for part in ('css', 'js', 'fonts'):
        shutil.copytree(os.path.join(VIEWER, part), os.path.join(folder, part))
    with open(os.path.join(VIEWER, 'guide.html.template'), encoding='utf-8') as f:
        page = f.read()
    for hole, value in GUIDE_HOLES.items():
        page = page.replace(hole, value)
    with open(os.path.join(folder, 'guide.html'), 'w', encoding='utf-8') as f:
        f.write(page)
    data = {'guides': [{'name': 'long', 'display name': 'A Long Guide', 'group': 'Guides',
                        'location': 'ide', 'data': guide_markdown()}]}
    with open(os.path.join(folder, 'built_guide.js'), 'w', encoding='utf-8') as f:
        f.write('var tUserGuideData =\n' + json.dumps(data) + '\n')


SCRIPT_JS = r'''
const { chromium } = require('playwright');
const pages = (pdf) => (pdf.toString('latin1').match(/\/Type\s*\/Page[^s]/g) || []).length;
(async () => {
  const [dictionary_url, guide_url] = process.argv.slice(2);
  // scrollbars shown, as they are on Windows and Linux
  const browser = await chromium.launch({ ignoreDefaultArgs: ['--hide-scrollbars'] });
  const out = { errors: [] };
  try {
    let page = await browser.newPage({ viewport: { width: 1100, height: 700 } });
    page.on('pageerror', e => out.errors.push(String(e)));
    await page.goto(dictionary_url + '?entry=cmd05');
    await page.waitForFunction(() => document.querySelector('#api_entry h1'));
    await page.waitForTimeout(400);
    const scroll = () => page.evaluate(() => document.getElementById('lcdoc_scroller').scrollTop);
    out.focus = await page.evaluate(() => document.activeElement.id);
    out.page_down = [await scroll()];
    await page.keyboard.press('PageDown');
    await page.waitForTimeout(600);  // past the search box's 250 ms
    out.page_down.push(await scroll());
    await page.keyboard.press('PageDown');
    await page.waitForTimeout(600);
    out.page_down.push(await scroll());
    await page.keyboard.press('PageUp');
    await page.waitForTimeout(600);
    out.page_down.push(await scroll());
    // typing still searches, and brings the page back to its top
    await page.keyboard.type('cmd1');
    await page.waitForTimeout(700);
    out.searched = await page.evaluate(() => ({
      rows: document.querySelectorAll('#table_list tbody tr').length,
      scroll: document.getElementById('lcdoc_scroller').scrollTop }));
    out.toolbar = await page.evaluate(() => {
      const nav = document.getElementById('lcnavbar'), s = document.getElementById('lcdoc_scroller');
      const cs = getComputedStyle(nav);
      return { right: nav.getBoundingClientRect().right, width: window.innerWidth,
               scrollbar: s.offsetWidth - s.clientWidth,
               padding: [cs.paddingLeft, cs.paddingRight] };
    });
    await page.emulateMedia({ media: 'print' });
    out.dictionary_pages = pages(await page.pdf({ format: 'A4' }));
    await page.close();

    page = await browser.newPage({ viewport: { width: 1100, height: 700 } });
    page.on('pageerror', e => out.errors.push(String(e)));
    await page.goto(guide_url);
    await page.waitForTimeout(400);
    await page.click('#lcdoc_landing_list a[guide="0"]');
    await page.waitForTimeout(400);
    await page.mouse.move(700, 400);
    await page.mouse.wheel(0, 3000);
    await page.waitForTimeout(400);
    // the guide grows while it is scrolled, as when a picture loads late
    await page.evaluate(() => {
      const d = document.createElement('div');
      d.style.height = '300px';
      document.getElementById('documentation').appendChild(d);
    });
    await page.mouse.wheel(0, 100);
    await page.waitForTimeout(400);
    await page.evaluate(() => {
      const s = document.getElementById('lcdoc_scroller'), h = document.getElementById('part-7-1');
      s.scrollTop += h.getBoundingClientRect().top - s.getBoundingClientRect().top + 5;
    });
    await page.waitForTimeout(400);
    out.guide_active = await page.evaluate(() =>
      Array.from(document.querySelectorAll('.lc_docs_nav li.active > a')).map(a => a.textContent));
    await page.emulateMedia({ media: 'print' });
    out.guide_pages = pages(await page.pdf({ format: 'A4' }));
    await page.close();
  } finally {
    await browser.close();
  }
  console.log(JSON.stringify(out));
})().catch(e => { console.error(e); process.exit(1); });
'''


class Files(unittest.TestCase):
    """What the files say, held where no browser is."""

    def read(self, *path):
        with open(os.path.join(VIEWER, *path), encoding='utf-8') as f:
            return f.read()

    def test_both_pages_scroll_in_the_box(self):
        self.assertIn('<div id="lcdoc_scroller">', self.read('api.html.template'))
        self.assertIn('<div id="lcdoc_scroller" data-spy="scroll"', self.read('guide.html.template'))

    def test_printing_lets_the_box_flow(self):
        for sheet in ('lcdoc.css', 'userguide.css'):
            text = self.read('css', sheet)
            print_rules = text[text.index('@media print'):]
            self.assertIn('#lcdoc_scroller', print_rules, sheet)
            self.assertIn('position: static', print_rules, sheet)

    def test_the_guide_text_is_not_positioned(self):
        # (ScrollSpy measures the headings from their offsetParent, which
        # must be the scroller)
        page = self.read('guide.html.template')
        line = [l for l in page.splitlines() if 'id="documentation"' in l][0]
        self.assertNotIn('position', line)


@unittest.skipUnless(deep.has_playwright(), 'needs node and its playwright')
class InABrowser(unittest.TestCase):

    @classmethod
    def setUpClass(cls):
        cls.work = tempfile.mkdtemp(prefix='test-scroller-')
        viewer = os.path.join(cls.work, 'viewer')
        os.makedirs(viewer)
        made.make_viewer(viewer, script=SCRIPT, builder=BUILDER)
        dictionary = os.path.join(cls.work, 'dictionary')
        build_dictionary.build(viewer, dictionary)
        guide = os.path.join(cls.work, 'guide')
        os.makedirs(guide)
        make_guide(guide)
        script = os.path.join(cls.work, 'scroller.js')
        with open(script, 'w', encoding='utf-8') as f:
            f.write(SCRIPT_JS)
        done = subprocess.run(
            [deep.NODE, script, pathlib.Path(dictionary, 'index.html').as_uri(),
             pathlib.Path(guide, 'guide.html').as_uri()],
            capture_output=True, text=True, timeout=180,
            env=dict(os.environ, NODE_PATH=deep.Page.node_path()))
        if done.returncode != 0:
            raise AssertionError(done.stderr)
        cls.seen = json.loads(done.stdout.strip().splitlines()[-1])

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.work, ignore_errors=True)

    def test_no_errors(self):
        self.assertEqual(self.seen['errors'], [])

    def test_page_down_from_the_search_box(self):
        self.assertEqual(self.seen['focus'], 'ui_filer')
        start, down, down_again, up = self.seen['page_down']
        self.assertEqual(start, 0)
        self.assertGreater(down, 300)
        self.assertGreater(down_again, down)
        self.assertEqual(up, down)

    def test_typing_still_searches(self):
        # cmd10 to cmd19
        self.assertEqual(self.seen['searched'], {'rows': 10, 'scroll': 0})

    def test_the_toolbar_ends_at_the_scrollbar(self):
        bar = self.seen['toolbar']
        self.assertGreater(bar['scrollbar'], 0, 'the browser showed no scrollbar')
        self.assertEqual(bar['right'], bar['width'] - bar['scrollbar'])
        self.assertEqual(bar['padding'], ['15px', '15px'])

    def test_printing_gives_every_page(self):
        self.assertGreater(self.seen['dictionary_pages'], 2)
        self.assertGreater(self.seen['guide_pages'], 5)

    def test_the_section_list_follows_after_the_guide_grew(self):
        self.assertEqual(self.seen['guide_active'], ['Section 7', 'Part 7.1'])


if __name__ == '__main__':
    unittest.main()
