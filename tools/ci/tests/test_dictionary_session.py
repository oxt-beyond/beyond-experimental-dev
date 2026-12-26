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

"""What the Dictionary's page keeps until its window is closed (session_get
and session_set, in ide/Documentation/html_viewer/js/dictionary_functions.js):
the library and the entry last looked at, which decide what a reload shows.
Until 0.2.9 a plugin did this, jquery.session.js, that stated no licence. The
page must do as it did with the plugin (these values were read from that
page), and also open where a browser keeps nothing for it, where the
plugin's did not.

The page is made from the repository's viewer with small data and opened in
Chromium through Node's Playwright, as test_dictionary_deep_link does; that
case skips when there is no node or no playwright.

  python3 -m unittest discover -s tools/ci/tests
"""

import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
VIEWER = os.path.join(REPO, 'ide', 'Documentation', 'html_viewer')
sys.path.insert(0, os.path.join(REPO, 'tools', 'pages'))
sys.path.insert(0, HERE)

import build_dictionary  # noqa: E402
import test_dictionary_deep_link as deep  # noqa: E402
import test_pages_dictionary as made  # noqa: E402

BUILDER = deep.BUILDER + [
    {'id': 'livecode_builder-2', 'name': 'bitwiseand', 'display name': 'BitwiseAnd', 'library': 'livecode_builder',
     'type': 'operator', 'syntax': ['<Left> bitwise and <Right>'], 'display syntax': ['<Left> bitwise and <Right>']},
]

RUN = r'''
const { chromium } = require('playwright');
(async () => {
  const url = process.argv[2];
  const browser = await chromium.launch();
  const out = { errors: [] };
  const look = () => ({
    library: dictionary_data.docs[tState.selected_api_id].name,
    label: document.querySelector('#lcdoc_library_chooser_text').textContent,
    title: document.querySelector('#api_entry h1')
      ? document.querySelector('#api_entry h1').childNodes[0].textContent.trim() : null,
    rows: document.querySelectorAll('#table_list tr').length,
  });
  const open = async (context) => {
    const page = await context.newPage();
    page.on('pageerror', e => out.errors.push(String(e)));
    await page.goto(url);
    await page.waitForFunction(() => document.querySelector('#table_list tr'));
    return page;
  };
  try {
    const context = await browser.newContext();
    const page = await open(context);
    out.first = await page.evaluate(look);
    out.builder = await page.evaluate((look) => {
      $.each(dictionary_data.docs, (id, library) => { if (library.name === 'livecode_builder') library_set(id); });
      displayEntryAtIndex(1);
      return eval('(' + look + ')()');
    }, look.toString());
    await page.reload();
    await page.waitForFunction(() => document.querySelector('#table_list tr'));
    out.again = await page.evaluate(look);
    out.drawn = await page.evaluate((look) => {
      displayEntryAtIndex(1);
      return eval('(' + look + ')()');
    }, look.toString());
    out.kept = await page.evaluate(() => Object.keys(sessionStorage).sort());
    await context.close();

    // a browser that keeps nothing for the page: reading sessionStorage throws
    const none = await browser.newContext();
    await none.addInitScript(() => Object.defineProperty(window, 'sessionStorage',
      { get() { throw new DOMException('denied', 'SecurityError'); } }));
    const other = await open(none);
    out.nothingKept = await other.evaluate((look) => {
      displayEntryAtIndex(1);
      return eval('(' + look + ')()');
    }, look.toString());
  } finally {
    await browser.close();
  }
  console.log(JSON.stringify(out));
})().catch(e => { console.error(e); process.exit(1); });
'''


class TheScripts(unittest.TestCase):

    def test_the_pages_load_only_scripts_that_are_there(self):
        for template in ('api.html.template', 'guide.html.template'):
            with open(os.path.join(VIEWER, template), encoding='utf-8') as f:
                names = re.findall(r'src="\[\[tDocsJSFolder\]\]/([^"]+)"', f.read())
            self.assertTrue(names, template)
            for name in names:
                self.assertTrue(os.path.isfile(os.path.join(VIEWER, 'js', name)), (template, name))

    def test_the_unlicensed_plugin_is_gone(self):
        self.assertFalse(os.path.exists(os.path.join(VIEWER, 'js', 'jquery.session.js')))
        for name in os.listdir(os.path.join(VIEWER, 'js')):
            with open(os.path.join(VIEWER, 'js', name), encoding='utf-8') as f:
                self.assertNotIn('$.session', f.read(), name)


class ThePage(unittest.TestCase):

    @unittest.skipUnless(deep.has_playwright(), 'needs node and its playwright')
    def test_a_reload_shows_what_it_did(self):
        work = tempfile.mkdtemp(prefix='test-session-')
        self.addCleanup(shutil.rmtree, work, ignore_errors=True)
        viewer = os.path.join(work, 'viewer')
        os.makedirs(viewer)
        made.make_viewer(viewer, script=deep.SCRIPT, builder=BUILDER)
        out = os.path.join(work, 'out')
        build_dictionary.build(viewer, out)
        script = os.path.join(work, 'run.js')
        with open(script, 'w', encoding='utf-8') as f:
            f.write(RUN)
        done = subprocess.run([deep.NODE, script, pathlib.Path(out, 'index.html').as_uri()],
                              capture_output=True, text=True, timeout=180,
                              env=dict(os.environ, NODE_PATH=deep.Page.node_path()))
        self.assertEqual(done.returncode, 0, done.stderr)
        shown = json.loads(done.stdout.strip().splitlines()[-1])
        self.assertEqual(shown['errors'], [])
        script = {'library': 'livecode_script', 'label': 'xTalk Script', 'rows': len(deep.SCRIPT)}
        # the first time: the first library's list, and no entry drawn
        self.assertEqual(shown['first'], dict(script, title=None))
        self.assertEqual(shown['builder'], {'library': 'livecode_builder', 'label': 'xTalk Builder',
                                            'rows': len(BUILDER), 'title': 'BitwiseAnd'})
        # after a reload: that list again, now with its first entry drawn,
        # and another entry is drawn when it is opened
        self.assertEqual(shown['again'], dict(script, title='answer'))
        self.assertEqual(shown['drawn'], dict(script, title='date'))
        self.assertEqual(shown['kept'], ['selected_api_id', 'selected_entry_index'])
        self.assertEqual(shown['nothingKept'], dict(script, title='date'))


if __name__ == '__main__':
    unittest.main()
