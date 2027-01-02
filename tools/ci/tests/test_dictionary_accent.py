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

"""The Dictionary's pages in the colour chosen for the IDE (View > IDE
Color). The palette gives a page two shades of it, one for words and one
behind white words: in its address, ?accent=0f766e-0f766e, as it opens; by
the page's own function oxtAccent when another one is chosen; and in the web
IDE, where the address cannot say it, on the IDE's own page. Held here:

  - the sheet css/oxt-accent.css does nothing to a page without the class
    oxt-accent, and takes its colours from those two shades alone;
  - the script in the head of both templates, run under Node with stand-ins
    for the window, its parent and the page (skipped when there is no node):
    it takes a pair of colours and nothing else, and without one it leaves
    the page as it is;
  - the palette (revdictionarybehavior) gives the pair before a page is asked
    for, and again when another colour is chosen or the desktop is switched.

That a page in a browser is drawn in the colour is the IDE's tour's
(tools/ci/ui-tour.livecodescript, look-dictionary).

  python3 -m unittest discover -s tools/ci/tests
"""

import json
import os
import re
import shutil
import subprocess
import unittest

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
VIEWER = os.path.join(REPO, 'ide', 'Documentation', 'html_viewer')
TEMPLATES = ('api.html.template', 'guide.html.template')
BEHAVIOR = os.path.join(REPO, 'ide', 'Toolset', 'palettes', 'dictionary', 'behaviors',
                        'revdictionarybehavior.livecodescript')
LIBRARY = os.path.join(REPO, 'ide', 'Toolset', 'libraries', 'revidelibrary.8.livecodescript')
NODE = shutil.which('node')

# Each case is a page: its address's query, what its parent's page says the
# colours are (null for nothing), whether it is the top window, whether
# reading the parent throws, and the pairs that are given to it afterwards.
# The class and the two properties are said after each
HARNESS = r'''
var source = %(source)s;
var cases = %(cases)s;
var out = cases.map(function (c) {
  var names = ['was'], set = {}, calls = 0, threw = false, seen = [];
  var page = {
    classList: {toggle: function (name, on) {
      calls += 1;
      names = names.filter(function (n) { return n !== name; });
      if (on) names.push(name);
    }},
    style: {setProperty: function (name, value) {
      calls += 1;
      if (value === '') delete set[name]; else set[name] = value;
    }}
  };
  var parent = {document: {documentElement: {getAttribute: function (name) {
    if (c.throws) throw new Error('another site');
    return name === 'data-oxt-dictionary-accent' ? c.says : null;
  }}}};
  var win = {location: {search: c.search}};
  win.parent = c.top ? win : parent;
  var say = function () { seen.push([names.join(' '), set['--oxt-ink'] || '', set['--oxt-solid'] || '']); };
  var accent;
  try {
    accent = new Function('window', 'document', source + '\nreturn oxtAccent;')(win, {documentElement: page});
  } catch (e) { threw = true; }
  var opened = calls;
  say();
  c.then.forEach(function (pair) { accent(pair); say(); });
  return {seen: seen, opened: opened, threw: threw};
});
console.log(JSON.stringify(out));
'''

PLAIN = ['was', '', '']


def coloured(ink, solid):
    return ['was oxt-accent', ink, solid]


def case(search='', says=None, top=True, throws=False, then=()):
    return {'search': search, 'says': says, 'top': top, 'throws': throws, 'then': list(then)}


def read(*path):
    with open(os.path.join(*path), encoding='utf-8') as f:
        return f.read()


def handler(source, kind, name):
    found = re.search(r'^%s %s\b[^\n]*\n(.*?)^end %s$' % (kind, name, name), source, flags=re.S | re.M)
    if found is None:
        raise AssertionError('no %s %s' % (kind, name))
    return [line.strip() for line in re.sub(r'\\\n\s*', '', found.group(1)).split('\n')
            if line.strip() and not line.strip().startswith('--')]


class TheSheet(unittest.TestCase):
    def setUp(self):
        css = read(VIEWER, 'css', 'oxt-accent.css')
        self.rules = re.sub(r'/\*.*?\*/', '', css, flags=re.S).replace('@charset "UTF-8";', '')

    def test_a_page_without_a_choice_is_as_it_was(self):
        selectors = [s.strip() for found in re.findall(r'([^{}]+)\{', self.rules) for s in found.split(',')]
        self.assertGreater(len(selectors), 10)
        for selector in selectors:
            self.assertTrue(selector.startswith('html.oxt-accent '), selector)

    def test_its_colours_are_the_two_it_is_given(self):
        found = set(re.findall(r'var\((--[a-z-]+)\)', self.rules))
        self.assertEqual(found, {'--oxt-ink', '--oxt-solid'})
        for body in re.findall(r'\{([^{}]*)\}', self.rules):
            for name, value in re.findall(r'([a-z-]+):\s*([^;]+);', body):
                if name in ('color', 'background-color', 'border-color', 'border-left-color'):
                    self.assertIn(value, ('var(--oxt-ink)', 'var(--oxt-solid)', '#ffffff', 'inherit'), name)
            # the darker of the two is behind white words, and only there
            self.assertEqual('var(--oxt-solid)' in body, '#ffffff' in body, body)


class ThePages(unittest.TestCase):
    def script(self, template):
        head = read(VIEWER, template).split('</head>')[0]
        found = [s for s in re.findall(r'<script>(.*?)</script>', head, flags=re.S) if 'oxtAccent' in s]
        self.assertEqual(len(found), 1, template)
        return head, found[0]

    def test_each_has_the_sheet_and_the_script_in_its_head(self):
        scripts = []
        for template in TEMPLATES:
            head, script = self.script(template)
            dark = head.index('<link href="[[tDocsCSSFolder]]/oxt-dark.css" rel="stylesheet">')
            accent = head.index('<link href="[[tDocsCSSFolder]]/oxt-accent.css" rel="stylesheet">')
            # (the rules of both weigh the same in places: the later has it)
            self.assertLess(dark, accent, template)
            self.assertLess(accent, head.index(script), template)
            # (the templates are merged: neither marker of an expression)
            self.assertNotIn('[[', script, template)
            self.assertNotIn('<?', script, template)
            scripts.append(re.sub(r'\n\s*', '\n', script))
        self.assertEqual(scripts[0], scripts[1])

    @unittest.skipIf(NODE is None, 'no node')
    def test_what_a_page_takes_as_its_colours(self):
        teal, dark = coloured('#0f766e', '#115e59'), coloured('#86bab6', '#0f766e')
        cases = [
            # as the desktops' palette asks for it
            (case('?accent=0f766e-115e59'), [teal]),
            (case('?appearance=dark&accent=86bab6-0f766e'), [dark]),
            # with no colour chosen
            (case(), [PLAIN]),
            (case('?appearance=dark'), [PLAIN]),
            # what is no pair of colours is none
            (case('?accent='), [PLAIN]),
            (case('?accent=0f766e'), [PLAIN]),
            (case('?accent=teal-teal'), [PLAIN]),
            (case('?accent=0f766e-115e59-115e59'), [PLAIN]),
            (case('?accent=0f766e-115e5'), [PLAIN]),
            (case('?accent=%22%3E-115e59'), [PLAIN]),
            (case('?myaccent=0f766e-115e59'), [PLAIN]),
            # another one chosen while the page is open, and none again
            (case('?accent=0f766e-115e59', then=['86bab6-0f766e', '']), [teal, dark, PLAIN]),
            (case(then=['0f766e-115e59', 'nonsense']), [PLAIN, teal, PLAIN]),
            # in the web IDE, from the page that holds this one
            (case(says='0f766e-115e59', top=False), [teal]),
            (case(says='', top=False), [PLAIN]),
            (case(says=None, top=False), [PLAIN]),
            (case(says='x" onload="', top=False), [PLAIN]),
            (case(says='0f766e-115e59', top=False, throws=True), [PLAIN]),
        ]
        for template in TEMPLATES:
            _, script = self.script(template)
            run = HARNESS % {'source': json.dumps(script), 'cases': json.dumps([c for c, _ in cases])}
            out = subprocess.run([NODE, '-e', run], capture_output=True, text=True, timeout=60)
            self.assertEqual(out.returncode, 0, out.stderr)
            for (given, want), got in zip(cases, json.loads(out.stdout)):
                self.assertFalse(got['threw'], given)
                self.assertEqual(got['seen'], want, (template, given))
                if not given['search'].count('accent') and not given['says']:
                    self.assertEqual(got['opened'], 0, 'a page without a colour is not touched: %s' % given)


class ThePalette(unittest.TestCase):
    def setUp(self):
        self.source = read(BEHAVIOR)

    def test_it_asks_for_a_page_in_the_colour(self):
        tab = handler(self.source, 'on', 'showTab')
        given = tab.index('put "accent=" & dictAccent() after tUrl')
        self.assertLess(given, tab.index('set the url of widget "Dictionary" of me to tUrl'))
        # after the appearance, each with what an address has before it
        self.assertLess(tab.index('put "?appearance=dark" after tUrl'), given)
        self.assertEqual(tab[given - 6:given], ['if dictAccent() is not empty then', 'if sDark is true then',
                                                'put "&" after tUrl', 'else', 'put "?" after tUrl', 'end if'])

    def test_it_gives_an_open_page_another_one(self):
        opened = handler(self.source, 'on', 'openStack')
        self.assertIn('oxtIDESubscribe "ideLookColorChanged"', opened)
        self.assertIn('dictApplyAppearance', handler(self.source, 'on', 'ideLookColorChanged'))
        # (at a switch of the desktop too: the shades are others in the dark)
        apply = '\n'.join(handler(self.source, 'private command', 'dictApplyAppearance'))
        self.assertIn("if (typeof oxtAccent === 'function') oxtAccent('\" & dictAccent() & \"');", apply)
        self.assertLess(apply.index('oxt-dark'), apply.index('oxtAccent'))

    def test_it_says_it_on_the_web_ides_page(self):
        mark = '\n'.join(handler(self.source, 'private command', 'dictMarkWebPage'))
        self.assertIn("setAttribute('data-oxt-dictionary-accent', '\" & dictAccent() & \"')", mark)
        self.assertLess(mark.index('exit dictMarkWebPage'), mark.index('data-oxt-dictionary-accent'))

    def test_by_default_there_is_none(self):
        code = handler(self.source, 'private function', 'dictAccent')
        at = code.index('if oxtIDELookAccent() is "Default" then')
        self.assertEqual(code[at + 1], 'return empty')
        self.assertLess(at, min(i for i, line in enumerate(code) if 'oxtIDELookColor(' in line))

    def test_a_page_of_an_earlier_version_is_made_anew(self):
        # the pages are kept with the preferences; one that an earlier version
        # in the same folder made has neither the sheet nor the script
        code = '\n'.join(handler(read(LIBRARY), 'private function', '__dictionaryPageIsOurs'))
        self.assertIn('"/html_viewer/css/oxt-accent.css"', code)


if __name__ == '__main__':
    unittest.main()
