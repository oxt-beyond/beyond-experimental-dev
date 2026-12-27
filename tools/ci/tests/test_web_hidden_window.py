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

"""Where a hidden window of the web engine is: the engine's window library
(engine/src/em-dc.js) run by node in a page of plain objects, whose
elements have the place their style gives them and, as in a browser, none
(0,0,0,0) while they or what they are in is not displayed.

The engine asks the page where a window is whenever the window's canvas
changes its place there, which hiding it does. The answer was 0,0,0,0, so
the hidden stack moved to 0,0, heard moveStack, and came back in the top
left corner of the page with its title bar off the page.

web_check.py (a palette) and the web IDE's tour (hidden-window) check the
same in a browser with the engine; these run on every pull request.

  python3 -m unittest discover -s tools/ci/tests
"""

import json
import os
import shutil
import subprocess
import unittest

REPO = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
NODE = shutil.which('node')
DC_JS = os.path.join(REPO, 'engine', 'src', 'em-dc.js')

HARNESS = r'''
var fs = require('fs');
// (what Emscripten's preprocessor writes in for {{{ makeSetValue(...) }}})
var source = fs.readFileSync(process.argv[process.argv.length - 1], 'utf8').replace(
  /\{\{\{ makeSetValue\('(\w+)', '0', '([\w.]+)', 'i32'\) \}\}\}/g, 'memory[$1] = $2 | 0');

function px(value) { return parseInt(value, 10) || 0; }
var page = null;
function element(tag) {
  var e = {tagName: tag.toUpperCase(), style: {}, dataset: {}, parentElement: null, children: [],
           addEventListener: function() {},
           appendChild: function(child) { child.parentElement = child.parentNode = e; e.children.push(child); },
           removeChild: function(child) { child.parentElement = child.parentNode = null; }};
  e.style.setProperty = function(name, value) { e.style[name] = value; };
  e.getBoundingClientRect = function() {
    for (var up = e; up; up = up.parentElement) {
      if (up.style.display == 'none') return {left: 0, top: 0, right: 0, bottom: 0, width: 0, height: 0};
    }
    // a canvas fills its window; a frame's border is outside it
    var box = e.tagName == 'CANVAS' || e.border ? e.parentElement.style : e.style;
    var rect = {left: px(box.left), top: px(box.top)};
    rect.right = rect.left + px(box.width);
    rect.bottom = rect.top + px(box.height);
    if (e.border) {
      rect = {left: rect.left - 1, top: rect.top - 31, right: rect.right + 1, bottom: rect.bottom + 1};
    }
    rect.width = rect.right - rect.left;
    rect.height = rect.bottom - rect.top;
    return rect;
  };
  return e;
}
var document = {body: element('body'), createElement: element, querySelector: function() { return null; }};
var window = {addEventListener: function() {}};
var changed = null;
function MutationObserver(callback) { changed = callback; this.observe = function() {}; }
var objects = {}, last = 0, memory = {}, told = [];
var LiveCodeUtil = {storeObject: function(o) { objects[++last] = o; return last; },
                    fetchObject: function(id) { return objects[id]; },
                    releaseObject: function(id) { delete objects[id]; }};
var LiveCodeEvents = {addEventListeners: function() {},
                      postWindowMoved: function(id) { told.push('moved ' + id); },
                      postWindowReshape: function(id) { told.push('reshape ' + id); }};
var LiveCodeAsync = {};
var main = element('div');
main.appendChild(element('canvas'));
main.style.width = '640px';
main.style.height = '480px';
var Module = {canvas: main.children[0]};
var LibraryManager = {library: {}}, library = null;
var mergeInto = function(to, from) { library = from; };
eval(source);
var LiveCodeDC = library.$LiveCodeDC;
LiveCodeDC._createFrame = function(owner) {
  var border = element('div');
  border.border = true;
  owner.appendChild(border);
  return {border: border};
};
LiveCodeDC._attachFrame = function() {};
LiveCodeDC.initialize();

// what the engine reads (MCEmscriptenGetWindowRect, em-dc.cpp)
function engineReads(id, frame) {
  library[frame ? 'MCEmscriptenGetWindowFrameRect' : 'MCEmscriptenGetWindowRect'](id, 'l', 't', 'r', 'b');
  return [memory.l, memory.t, memory.r, memory.b];
}
function hears() { changed(); var t = told; told = []; return t; }

var out = {};
var first = LiveCodeDC.createWindow(), id = LiveCodeDC.createWindow();
out.never = engineReads(id);
library.MCEmscriptenSetWindowRect(id, 300, 280, 700, 520);
library.MCEmscriptenSetWindowVisible(id, true);
hears();
out.shown = engineReads(id);
out.shownFrame = engineReads(id, true);
library.MCEmscriptenSetWindowVisible(id, false);
out.hides = hears();
out.hidden = engineReads(id);
out.hiddenFrame = engineReads(id, true);
library.MCEmscriptenSetWindowRect(id, 420, 330, 720, 570);
out.movedHidden = engineReads(id);
library.MCEmscriptenSetWindowVisible(id, true);
out.shownAgain = engineReads(id);
// the main window, the page's canvas: hidden, it keeps its place in the
// page, which is where the page has it now
library.MCEmscriptenSetWindowVisible(first, true);
library.MCEmscriptenSetWindowVisible(first, false);
main.style.left = '50px';
out.mainHidden = engineReads(first);
library.MCEmscriptenSetWindowVisible(id, false);
LiveCodeDC.destroyWindow(id);
out.gone = engineReads(id);
console.log(JSON.stringify(out));
'''


@unittest.skipIf(NODE is None, 'no node')
class HiddenWindow(unittest.TestCase):

    @classmethod
    def setUpClass(cls):
        run = subprocess.run([NODE, '-e', HARNESS, DC_JS], capture_output=True, text=True, timeout=60)
        if run.returncode != 0:
            raise AssertionError('node: %s' % run.stderr.strip()[-800:])
        cls.out = json.loads(run.stdout)

    def test_a_shown_window_is_where_the_page_has_it(self):
        self.assertEqual(self.out['shown'], [300, 280, 700, 520])
        self.assertEqual(self.out['shownFrame'], [299, 249, 701, 521])

    def test_a_hidden_window_is_where_it_was(self):
        # the page tells the engine of the change (reshape), and the engine
        # then reads the window's rect
        self.assertEqual(self.out['hides'], ['reshape 2'])
        self.assertEqual(self.out['hidden'], [300, 280, 700, 520])
        self.assertEqual(self.out['hiddenFrame'], [300, 280, 700, 520])

    def test_a_window_moved_while_hidden_is_where_it_was_moved_to(self):
        self.assertEqual(self.out['movedHidden'], [420, 330, 720, 570])
        self.assertEqual(self.out['shownAgain'], [420, 330, 720, 570])

    def test_the_page_s_canvas_is_where_the_page_has_it(self):
        self.assertEqual(self.out['mainHidden'], [50, 0, 690, 480])

    def test_a_window_with_no_place_yet_or_no_more_has_none(self):
        self.assertEqual(self.out['never'], [0, 0, 0, 0])
        self.assertEqual(self.out['gone'], [0, 0, 0, 0])


class CheckedInABrowser(unittest.TestCase):
    """The same with the engine, in a browser."""

    def read(self, *path):
        with open(os.path.join(REPO, *path), encoding='utf-8') as f:
            return f.read()

    def test_the_web_engine_s_check(self):
        probe = self.read('tools', 'ci', 'web-probe.livecodescript')
        body = probe.split('\ncommand probeWindowHide\n', 1)[1].split('\nend probeWindowHide', 1)[0]
        self.assertLess(body.index('hide stack "Probe Palette"'), body.index('show stack "Probe Palette"'))
        self.assertIn('probeInfo "window-back", tHidden && the rect of stack "Probe Palette"', body)
        self.assertIn('send "probeWindowHide" to me in 0 milliseconds', probe)
        check = self.read('tools', 'ci', 'web_check.py')
        self.assertIn("page.evaluate(stack_js + '.probeReport(\"window-hide\")')", check)
        self.assertIn("if info.get('window-back') != '%s %s' % (moved, moved) or 'window-moved' in info:", check)

    def test_the_web_ide_s_tour(self):
        tour = self.read('tools', 'ci', 'web-ide-tour.livecodescript')
        steps = [line for line in tour.splitlines() if line.startswith('constant kSteps')][0]
        self.assertIn('hidden-window', steps.split('"')[1].split(','))
        step = tour.split('\non tour_hidden_window\n', 1)[1].split('\nend tour_hidden_window', 1)[0]
        for words in ('hide stack kSample', 'show stack kSample', 'dispatch "iconifyStack" to stack "revMenubar"',
                      'dispatch "unIconifyStack" to stack "revMenubar"', 'throw tProblem'):
            self.assertIn(words, step)


if __name__ == '__main__':
    unittest.main()
