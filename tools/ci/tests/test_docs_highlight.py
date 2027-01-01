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

"""The docs highlighter's multi-line text (ide/Documentation/html_viewer/js/
oxt_highlight.js, loaded after highlight.pack.js by the Dictionary, the
guides and the user guide builder): the body of a text is one string, the
code after its closing quotes is code, and every example that has no text
is coloured exactly as highlight.pack.js alone colours it (the whole of
docs/dictionary and docs/guides, read both ways). A name that begins with
oxt is coloured as the one that begins with rev, which is the one
highlight.pack.js knows. Run under Node; skipped when there is no node.

  python3 -m unittest discover -s tools/ci/tests
"""

import json
import os
import re
import shutil
import subprocess
import unittest

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
JS = os.path.join(REPO, 'ide', 'Documentation', 'html_viewer', 'js')
PAGES = (os.path.join(REPO, 'ide', 'Documentation', 'html_viewer', 'api.html.template'),
         os.path.join(REPO, 'ide', 'Documentation', 'html_viewer', 'guide.html.template'),
         os.path.join(REPO, 'builder', 'user-guide-template.html'))
NODE = shutil.which('node')

# Reads a JSON list of texts on stdin and prints each one highlighted as
# livecode, by highlight.pack.js alone and with oxt_highlight.js after it.
HARNESS = r'''
var fs = require('fs'), vm = require('vm');
function load(withOurs) {
  // Each in a context of its own, as a page is: the pack sets window.hljs
  var page = {};
  page.window = page;
  vm.createContext(page);
  vm.runInContext(fs.readFileSync(%(pack)s, 'utf8'), page);
  if (withOurs) vm.runInContext(fs.readFileSync(%(ours)s, 'utf8'), page);
  return page.hljs;
}
var before = load(false), after = load(true);
var texts = JSON.parse(fs.readFileSync(0, 'utf8'));
var out = texts.map(function (t) {
  // highlight.pack.js gets the names it knows, and both results have them
  function older(s) { return s.replace(/\boxt(?=[A-Z]|db_)/g, 'rev'); }
  return [before.highlight('livecode', older(t), true).value, older(after.highlight('livecode', t, true).value)];
});
console.log(JSON.stringify(out));
'''

# An opener: three quotes that end a line (the engine's rule)
OPENER = re.compile(r'"""[ \t]*$', re.M)


@unittest.skipIf(NODE is None, 'no node')
class DocsHighlightTest(unittest.TestCase):
    def highlight(self, texts):
        script = HARNESS % {'pack': json.dumps(os.path.join(JS, 'highlight.pack.js')),
                            'ours': json.dumps(os.path.join(JS, 'oxt_highlight.js'))}
        out = subprocess.run([NODE, '-e', script], input=json.dumps(texts), capture_output=True, encoding='utf-8',
                             timeout=600)
        self.assertEqual(out.returncode, 0, out.stderr)
        return json.loads(out.stdout)

    def test_text_is_one_string(self):
        code = ('on a\n   local tText\n   put """\n   end a "x\n   -- not a comment\n'
                '   """ into tText -- c\nend a\n')
        before, after = self.highlight([code])[0]
        self.assertIn('<span class="hljs-string">"""\n   end a "x\n   -- not a comment\n   """</span>', after)
        # The code after the closing quotes is code
        self.assertIn('<span class="hljs-keyword">into</span> tText <span class="hljs-comment">-- c</span>', after)
        # The body's lines are not coloured as code
        self.assertEqual(after.count('hljs-control_st'), 2)
        self.assertNotIn('hljs-comment">-- not', after)
        # highlight.pack.js alone could not read it
        self.assertNotEqual(before, after)

    def test_quotes_that_open_nothing(self):
        # Three quotes with more after them, and three quotes in a string or
        # a comment, open no text: coloured as before
        for code in ('put """ & x into y\n', 'put quote & """ & quote\n', '-- """\nput 1\n',
                     'put "a""" into x\nput 1\n'):
            before, after = self.highlight([code])[0]
            self.assertEqual(before, after, code)

    def test_docs_without_a_text_are_coloured_as_before(self):
        files = []
        for folder in ('dictionary', 'guides'):
            for root, _, names in os.walk(os.path.join(REPO, 'docs', folder)):
                files += [os.path.join(root, n) for n in names if n.endswith(('.lcdoc', '.md'))]
        self.assertGreater(len(files), 1000)
        texts = []
        for path in sorted(files):
            with open(path, encoding='utf-8', errors='replace') as f:
                text = f.read()
            if not OPENER.search(text):
                texts.append(text)
        self.assertGreater(len(texts), 1000)
        for text, (before, after) in zip(texts, self.highlight(texts)):
            if before != after:
                self.fail('coloured differently: %s' % text[:200])

    def test_newer_names_are_coloured_as_the_older_ones(self):
        code = ('oxtCopyFile tFrom, tTo\nput oxtXMLCreateTree(tText, true, true, false) into tTree\n'
                'put the oxtAvailableHandlers of me\nput oxtdb_connections()\n')
        before, after = self.highlight([code])[0]
        self.assertIn('<span class="hljs-command">revCopyFile</span>', before)
        self.assertEqual(before, after)

    def test_every_page_loads_it_after_the_pack(self):
        for page in PAGES:
            with open(page, encoding='utf-8') as f:
                text = f.read()
            pack, ours = text.find('highlight.pack.js"'), text.find('oxt_highlight.js"')
            self.assertGreater(pack, 0, page)
            self.assertGreater(ours, pack, page)


if __name__ == '__main__':
    unittest.main()
