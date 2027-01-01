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

"""What jacque met testing the web IDE on a Chromebook (openxtalk.org
p=27442), in the web engine's event library (engine/src/em-event.js) run
by node in a page of plain objects, as test_ipad_full_screen.py runs it:

- on a page that asks for its stacks to have its keys
  (<meta name="oxt-keyboard" content="stacks">, the web IDE's), a key
  pressed with the page's keyboard on no window goes to the window that
  had it last and the browser is kept from it: Ctrl+S was Chrome's Save
  Page (a .mhtml file), Ctrl+O its Open File, Ctrl+9 its last tab. A
  page without it (a web standalone's) is as it was;
- a move or a press in a window the engine does not know the mouse is in
  tells it so first, and a dialog of the page that closes tells it where
  the mouse is: a browser need not send mouseenter again, and the engine
  dropped the first click.

And what came up when windows were opened, closed and pressed at random: a
window that has just closed does not take the keyboard, and a stack that is
gone is told nothing about it.

The tour (web-ide-tour.livecodescript's answer-mouse and page-keys steps)
checks the same in Chromium and Firefox.

  python3 -m unittest discover -s tools/ci/tests
"""

import json
import os
import re
import shutil
import subprocess
import unittest

REPO = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
NODE = shutil.which('node')
EVENT_JS = os.path.join(REPO, 'engine', 'src', 'em-event.js')
DIALOG_JS = os.path.join(REPO, 'engine', 'src', 'em-dialog.js')


def read(*parts):
    with open(os.path.join(REPO, *parts), encoding='utf-8') as f:
        return f.read()


# The engine's event library in a page of plain objects, with two windows
# (canvas and other). ccall records what the engine is told; their stacks
# are 7 and 8, and no stack is a menu or under a modal dialog.
HARNESS = r'''
var fs = require('fs');
var source = fs.readFileSync(process.argv[process.argv.length - 1], 'utf8');

function page(withMeta) {
  var told = [], windowListeners = {}, active = null, backdrop = null;
  var focus = [], keys = [], closed = {}, gone = {};
  function element(tag) {
    var e = {tagName: tag, style: {setProperty: function() {}}, setAttribute: function() {},
             addEventListener: function() {}, removeEventListener: function() {},
             appendChild: function() {}, removeChild: function() {},
             getBoundingClientRect: function() { return {left: 100, top: 50}; },
             clientLeft: 0, clientTop: 0, scrollLeft: 0, scrollTop: 0,
             focus: function() { active = e; }, blur: function() { if (active === e) active = body; }};
    return e;
  }
  var body = element('BODY');
  active = body;
  var canvas = element('CANVAS'), other = element('CANVAS');
  var meta = {getAttribute: function() { return 'stacks'; }};
  var document = {
    body: body, documentElement: element('HTML'),
    get activeElement() { return active; },
    createElement: function(tag) { return element(tag.toUpperCase()); },
    addEventListener: function() {},
    contains: function(e) { return e === canvas || e === body || e === other && !gone[2]; },
    querySelector: function(q) {
      if (q.indexOf('oxt-keyboard') >= 0) return withMeta ? meta : null;
      if (q.indexOf('oxt-dialog-backdrop') >= 0) return backdrop;
      return null;
    },
    elementFromPoint: function() { return canvas; }
  };
  var window = {devicePixelRatio: 1,
                addEventListener: function(type, f) { (windowListeners[type] = windowListeners[type] || []).push(f); },
                removeEventListener: function() {},
                matchMedia: function() { return {addEventListener: function() {}}; }};
  var navigator = {platform: 'Linux x86_64', maxTouchPoints: 0};
  var performance = {now: function() { return 1; }};
  var Module = {ccall: function(name, ret, types, args) {
    told.push(name);
    if (name == 'OXTEventQueuePostKeyFocus') focus.push(args);
    if (name == 'OXTEventQueuePostKeyPress') keys.push(args[0]);
    if (name == 'OXTEmscriptenStackIsMenu') return 0;
    if (name == 'OXTEmscriptenGetStackForWindow') return gone[args[0]] ? 0 : args[0] == 2 ? 8 : 7;
    return 1;
  }};
  var LiveCodeDC = {getWindowIDForCanvas: function(c) { return c === canvas ? 1 : c === other ? 2 : 0; },
                    setActiveWindow: function() {},
                    getWindowCanvas: function(id) { return id == 2 ? other : canvas; },
                    getWindowVisible: function(id) { return !closed[id] && !gone[id]; },
                    raiseWindow: function() {}};
  var LiveCodeAsync = {delay: function(f) { f(); }, resume: function() {}};
  var LiveCodeClipboard = {beginKey: function() {}};
  var setTimeout = function() { return 1; };
  var clearTimeout = function() {};
  var library = null;
  var LibraryManager = {library: {}};
  var mergeInto = function(to, from) { library = from; };
  eval(source);
  var LiveCodeEvents = library.$LiveCodeEvents;
  eval('LiveCodeEvents = library.$LiveCodeEvents');
  LiveCodeEvents.initialize();
  var input = LiveCodeEvents._inputelement;
  function key(target, k, ctrl, shift) {
    var e = {type: 'keydown', key: k, ctrlKey: !!ctrl, shiftKey: !!shift, altKey: false, metaKey: false,
             keyCode: 65, target: target, repeat: false, prevented: false,
             get defaultPrevented() { return this.prevented; },
             preventDefault: function() { this.prevented = true; }};
    if (target === input) {
      LiveCodeEvents._handleKeyboardEvent(e);
    }
    (windowListeners['keydown'] || []).forEach(function(f) { f(e); });
    return e.prevented;
  }
  function mouse(type) {
    var e = {type: type, target: canvas, clientX: 130, clientY: 80, button: 0, timeStamp: 1,
             shiftKey: false, altKey: false, ctrlKey: false, metaKey: false,
             preventDefault: function() {}};
    LiveCodeEvents._handleMouseEvent(e);
  }
  return {
    events: LiveCodeEvents, input: input, canvas: canvas, other: other, body: body,
    close: function(id) { closed[id] = true; }, remove: function(id) { gone[id] = true; },
    keyboard: function() {
      var c = LiveCodeEvents._inputtarget;
      return c === null ? 'none' : c === canvas ? 'canvas' : c === other ? 'other' : 'something else';
    },
    focusTold: function() { var f = focus; focus = []; return f; },
    keysOf: function() { var k = keys; keys = []; return k; },
    who: function() { return active === input ? 'input' : active.tagName; },
    key: key, mouse: mouse,
    dialog: function(open) { backdrop = open ? {} : null; },
    told: function() { var t = told; told = []; return t; },
    listens: function() { return (windowListeners['keydown'] || []).length; }
  };
}

function posted(names) {
  return names.filter(function(n) { return n.indexOf('OXTEventQueuePost') == 0 || n.indexOf('OXTEmscriptenHandleMouse') == 0; });
}

var out = {};

// The web IDE's page: the stacks have its keys
var p = page(true);
out.ideListens = p.listens();
out.ideDigits = [p.key(p.input, '9', true), p.key(p.input, '0', true),
                 p.key(p.input, '9', true, true), p.key(p.input, 'w', true), p.key(p.input, 's', true)];
out.ideFunctionKeys = ['F5', 'F10', 'F11', 'F12'].map(function(k) { return p.key(p.input, k); });
// the keyboard on a window, then on nothing of the page
p.events._setInputFocus(p.canvas);
p.input.blur();
p.told();
out.ideBodySave = p.key(p.body, 's', true);
out.ideBodySaveTold = posted(p.told());
out.ideBodySaveFocus = p.who();
p.input.blur();
out.ideBodyNine = p.key(p.body, '9', true);
p.input.blur();
out.ideBodyW = p.key(p.body, 'w', true);
p.input.blur();
p.dialog(true);
p.told();
out.ideBodyUnderDialog = [p.key(p.body, 's', true), posted(p.told()).length, p.who()];
p.dialog(false);

// A web standalone's page, without the meta: as it was
var q = page(false);
out.standaloneListens = q.listens();
out.standaloneDigits = [q.key(q.input, '9', true), q.key(q.input, '0', true), q.key(q.input, 's', true)];

out.standaloneFunctionKeys = ['F5', 'F10', 'F11', 'F12'].map(function(k) { return q.key(q.input, k); });

// The mouse: a move in a window the engine was not told the mouse is in
var m = page(false);
m.told();
m.mouse('mousemove');
out.firstMove = posted(m.told());
m.mouse('mousemove');
out.secondMove = posted(m.told());
// it leaves: the next press tells the engine it is back first
m.mouse('mouseleave');
m.told();
m.mouse('mousedown');
out.pressAfterLeave = posted(m.told());
m.mouse('mouseup');
// a dialog of the page closes over the window
m.mouse('mouseleave');
m.told();
m.events.givePointerBack();
out.pointerBack = posted(m.told());
m.events.givePointerBack();
out.pointerBackAgain = posted(m.told());

// A press comes to the window that it has just closed
var c = page(false);
c.events._setInputFocus(c.canvas);
c.focusTold();
c.close(2);
c.events._setInputFocus(c.other);
out.closedTakesNone = [c.keyboard(), c.focusTold(), c.who()];
c.events._setInputFocus(null);
c.focusTold();
c.events._setInputFocus(c.other);
out.closedTakesNoneOfThePages = [c.keyboard(), c.focusTold()];

// The stack with the keyboard is gone when another one takes it
var g = page(false);
g.events._setInputFocus(g.other);
g.remove(2);
g.focusTold();
g.events._setInputFocus(g.canvas);
out.goneIsToldNothing = [g.keyboard(), g.focusTold()];

// The web IDE's page: the window that had the keyboard last closes while
// the page has it. The next key goes to the window after it
function keyAfter(close) {
  var l = page(true);
  l.events._setInputFocus(l.canvas);
  l.events._setInputFocus(l.other);
  l.events._setInputFocus(null);
  l.input.blur();
  close(l);
  l.keysOf();
  l.key(l.body, 's', true);
  return [l.keyboard(), l.keysOf()];
}
out.keyToTheLast = keyAfter(function() {});
out.keyToTheNext = keyAfter(function(l) { l.close(2); l.events.passKeyboard(2, 1); });
out.keyToTheNextOfOneThatIsGone = keyAfter(function(l) { l.events.passKeyboard(2, 1); l.remove(2); });
out.keyToTheLastWhenAnotherCloses = keyAfter(function(l) { l.close(1); l.events.passKeyboard(1, 2); });

console.log(JSON.stringify(out));
'''


@unittest.skipIf(NODE is None, 'no node')
class KeysAndMouse(unittest.TestCase):

    @classmethod
    def setUpClass(cls):
        run = subprocess.run([NODE, '-e', HARNESS, EVENT_JS], capture_output=True, text=True, timeout=60)
        if run.returncode != 0:
            raise AssertionError('node: %s' % run.stderr.strip()[-800:])
        cls.out = json.loads(run.stdout)

    def test_the_web_ide_listens_on_the_page_and_a_standalone_does_not(self):
        self.assertEqual(self.out['ideListens'], 1)
        self.assertEqual(self.out['standaloneListens'], 0)

    def test_the_digits_are_the_ide_s(self):
        # Ctrl+9, Ctrl+0 kept from the browser; Ctrl+Shift+9 and Ctrl+W
        # are not (Chrome keeps Ctrl+W whatever a page does); Ctrl+S is,
        # as it was
        self.assertEqual(self.out['ideDigits'], [True, True, False, False, True])

    def test_a_standalone_s_digits_are_as_they_were(self):
        self.assertEqual(self.out['standaloneDigits'], [False, False, True])

    def test_the_ide_s_function_keys_are_as_they_were(self):
        # the browser still has them too: F5 loads the page again
        self.assertEqual(self.out['ideFunctionKeys'], [False] * 4)

    def test_a_standalone_s_function_keys_are_as_they_were(self):
        self.assertEqual(self.out['standaloneFunctionKeys'], [False] * 4)

    def test_a_key_with_the_keyboard_on_no_window_goes_to_the_last_one(self):
        self.assertTrue(self.out['ideBodySave'])
        # (the key goes to the window; the hidden input takes the
        # keyboard again, for the keys after it)
        self.assertIn('OXTEventQueuePostKeyPress', self.out['ideBodySaveTold'])
        self.assertEqual(self.out['ideBodySaveFocus'], 'input')
        self.assertTrue(self.out['ideBodyNine'])
        self.assertFalse(self.out['ideBodyW'])

    def test_a_window_that_has_closed_does_not_take_the_keyboard(self):
        # It stays where it is: with the other window, or with the page
        self.assertEqual(self.out['closedTakesNone'], ['canvas', [], 'input'])
        self.assertEqual(self.out['closedTakesNoneOfThePages'], ['none', []])

    def test_a_stack_that_is_gone_is_not_told_that_the_keyboard_leaves_it(self):
        self.assertEqual(self.out['goneIsToldNothing'], ['canvas', [[7, True]]])

    def test_a_key_goes_to_the_window_after_the_last_one_when_that_has_closed(self):
        self.assertEqual(self.out['keyToTheLast'], ['other', [8]])
        self.assertEqual(self.out['keyToTheNext'], ['canvas', [7]])
        self.assertEqual(self.out['keyToTheNextOfOneThatIsGone'], ['canvas', [7]])
        self.assertEqual(self.out['keyToTheLastWhenAnotherCloses'], ['other', [8]])

    def test_a_dialog_of_the_page_keeps_its_keys(self):
        self.assertEqual(self.out['ideBodyUnderDialog'], [False, 0, 'BODY'])

    def test_a_move_where_the_engine_did_not_know_the_mouse_tells_it_first(self):
        self.assertEqual(self.out['firstMove'][:2],
                         ['OXTEventQueuePostMouseFocus', 'OXTEmscriptenHandleMousePosition'])
        self.assertNotIn('OXTEventQueuePostMouseFocus', self.out['secondMove'])

    def test_a_press_after_the_mouse_left_tells_the_engine_it_is_back(self):
        told = self.out['pressAfterLeave']
        self.assertIn('OXTEventQueuePostMouseFocus', told)
        self.assertLess(told.index('OXTEventQueuePostMouseFocus'), told.index('OXTEmscriptenHandleMousePress'))

    def test_a_dialog_that_closes_gives_the_mouse_back(self):
        self.assertEqual(self.out['pointerBack'],
                         ['OXTEventQueuePostMouseFocus', 'OXTEmscriptenHandleMousePosition'])
        self.assertEqual(self.out['pointerBackAgain'], [])


class ThePieces(unittest.TestCase):
    """The page, the dialogs, the IDE, the tour and the workflow, held to
    each other."""

    def test_the_web_ide_page_asks_for_the_keys(self):
        self.assertIn('<meta name="oxt-keyboard" content="stacks">', read('tools', 'web-ide', 'index.html'))
        # the player's page and the standalone's template do not
        self.assertNotIn('oxt-keyboard', read('engine', 'rsrc', 'emscripten-html-template.html'))

    def test_a_closing_dialog_gives_the_mouse_back(self):
        close = read('engine', 'src', 'em-dialog.js').split('_close: function(id) {', 1)[1].split('isOpen:', 1)[0]
        self.assertIn('LiveCodeEvents.givePointerBack();', close)
        self.assertIn("'$LiveCodeEvents'", read('engine', 'src', 'em-dialog.js'))

    def test_the_page_stops_a_stalled_load(self):
        page = read('tools', 'web-ide', 'index.html')
        self.assertIn("fail('The web IDE stopped loading. Reload the page to try again.');", page)
        self.assertIn('+window.oxtStallDownload || 90000', page)
        self.assertIn('+window.oxtStallStart || 240000', page)

    def test_the_ide_keeps_picked_and_opened_stacks(self):
        lib = read('ide', 'Toolset', 'libraries', 'revwebidelibrary.livecodescript')
        keep = lib.split('function oxtWebIDEKeepFile pPath', 1)[1].split('end oxtWebIDEKeepFile', 1)[0]
        self.assertIn('__webCopyFile pPath, tPath', keep)
        self.assertIn('command oxtWebIDEKeepStack pStackID', lib)
        save = read('ide', 'Toolset', 'libraries', 'revidelibrary.8.livecodescript').split(
            'on oxtIDEActionSaveStack pStackID', 1)[1].split('end oxtIDEActionSaveStack', 1)[0]
        self.assertIn('oxtWebIDEKeepStack pStackID', save)
        self.assertIn('put the result into pStackID', save)
        self.assertIn('oxtEnvironmentIsWeb()', save)
        # Download Stack (and Download Stack To...) saves the stack first
        # (__webSavedStackFile), which finds its stack again by name after
        # the save moves its file (a main stack's long id is its file)
        for command in ('oxtWebIDEDownloadStack', 'oxtWebIDEDownloadStackTo'):
            body = lib.split('command %s pStackID' % command, 1)[1].split('end %s' % command, 1)[0]
            self.assertIn('put __webSavedStackFile(pStackID) into tPath', body)
        down = lib.split('private function __webSavedStackFile pStackID', 1)[1].split(
            'end __webSavedStackFile', 1)[0]
        self.assertIn('put the short name of tMainStack into tName', down)
        self.assertIn('if not exists(tMainStack) and there is a stack tName then', down)
        self.assertLess(down.index('oxtIDEActionSaveStack tMainStack'),
                        down.index('put the long id of stack tName into tMainStack'))
        tour = read('tools', 'ci', 'web-ide-tour.livecodescript')
        self.assertIn('revWebIDEDownloadStack the long id of stack kPicked', tour)

    def test_the_engine_says_that_debugging_ended(self):
        # as the desktop's and the mobile engines' main loops do
        said = 'OXTDebugger::NoneRuns();'
        for name in ('dskmain.cpp', 'mblmain.cpp', 'em-dc-mainloop.cpp'):
            loop = read('engine', 'src', name).split('X_main_loop_iteration(', 1)[1]
            self.assertIn(said, loop, name)

    def test_the_debugger_s_keys_in_a_browser(self):
        editor = ('ide', 'Toolset', 'palettes', 'script editor', 'behaviors')
        prefs = read(*editor, 'revseutilities.livecodescript')
        web = prefs.split('if seGetPlatform() is "HTML5" then', 1)[1].split('end if', 1)[0]
        # (after the function key, which stays; the first of two is Chrome's
        # own debugger's, which no browser and no Chromebook has for itself,
        # as they have Ctrl+O, and the second 0.2.10's)
        for action, keys in (('StepInto', ('command ;', 'command i')),
                             ('StepOver', ("command '", 'command o')),
                             ('StepOut', ('command shift :', 'command shift o')),
                             ('Run', ('command shift >',)), ('Stop', ('command y',))):
            put = 'put return & ' + ' & return & '.join('"%s"' % key for key in keys)
            self.assertIn('%s after tPrefs["shortcuts,Debug%s"]' % (put, action), web)
        # The Debug menu shows them, in a browser only
        menu = read(*editor, 'revsemenubarbehavior.livecodescript').split(
            'private command buildDebugMenu', 1)[1].split('end buildDebugMenu', 1)[0]
        shown = menu.split('if seGetPlatform() is "HTML5" then', 1)[1].split('end if', 1)[0]
        for item, key in (('Step Into', 'Ctrl+;'), ('Step Over', "Ctrl+'"),
                          ('Step Out', 'Ctrl+Shift+:'), ('Run', 'Ctrl+Shift+>'),
                          ('Stop', 'Ctrl+Y'), ('Toggle Breakpoint', 'Ctrl+\\\\')):
            self.assertRegex(shown, r'put " \(%s\)/(F\d+)?\|%s" into' % (re.escape(key), item))
        # Ctrl+O opens a stack while no script is paused
        find = read(*editor, 'revsestackbehavior.livecodescript').split(
            'private function shortcutFindAction', 1)[1].split('end shortcutFindAction', 1)[0]
        self.assertIn('if seGetPlatform() is "HTML5" and pCommandKey then', find)
        self.assertIn('if not tPaused and item 2 of tAction begins with "Debug" then', find)
        # and while one is, Ctrl+' is the debugger's, not Send Window to Back's
        self.assertIn('if seGetPlatform() is "HTML5" and tFoundAction begins with "Debug" then', find)
        # and the editor has the keyboard while one is, only in a browser
        library = read('ide', 'Toolset', 'libraries', 'revdebuggerlibrary.livecodescript')
        self.assertIn('if pState is "debug" and oxtEnvironmentIsWeb() then', library)

    def test_the_debugger_s_keys_after_an_older_version(self):
        # A browser that had the web IDE before 0.2.10 keeps the function
        # keys alone as the Script Editor's shortcuts, as every setting is
        # saved: Ctrl+O still opened a file (jacque, on a Chromebook)
        prefs = read('ide', 'Toolset', 'palettes', 'script editor', 'behaviors',
                     'revseutilities.livecodescript')
        init = prefs.split('command sePrefInit', 1)[1].split('end sePrefInit', 1)[0]
        self.assertIn('if seGetPlatform() is "HTML5" and tKey begins with "shortcuts," and \\\n'
                      '            sePrefKeysAreAmong(tValue, tPrefs[tKey]) then', init)
        tour = read('tools', 'ci', 'web-ide-debugger.livecodescript')
        self.assertIn('revIDESetPreference "cScriptEditor,shortcuts,DebugStepOver", "f10"', tour)

    def test_the_debugger_s_keys_on_any_window(self):
        # While a script is paused, the engine gives a key pressed on the
        # stack being debugged to the frontscripts alone: the debugger's
        # library is always one. The shortcuts library can be in front of it.
        library = read('ide', 'Toolset', 'libraries', 'revdebuggerlibrary.livecodescript')
        done = library.split('function oxtDebuggerKeyDone pKey', 1)[1].split('end oxtDebuggerKeyDone', 1)[0]
        self.assertLess(done.index('if not oxtEnvironmentIsWeb() then'), done.index('dispatch "oxtSEDebuggerKey"'))
        self.assertIn('on commandKeyDown pKey\n   if oxtDebuggerKeyDone(pKey) then\n', library)
        shortcuts = read('ide', 'Toolset', 'libraries', 'revshortcutslibrary.livecodescript')
        key = shortcuts.split('on commandKeyDown pWhich', 1)[1].split('end commandKeyDown', 1)[0]
        self.assertLess(key.index('if oxtDebuggerKeyDone(pWhich) then'), key.index('case ";"'))
        tour = read('tools', 'ci', 'web-ide-debugger.livecodescript')
        self.assertIn(',away,key Control+Quote,at 4,away,key Control+o,at 5,', tour)

    def test_a_file_in_the_browser_s_storage_can_be_downloaded(self):
        lib = read('ide', 'Toolset', 'libraries', 'revwebidelibrary.livecodescript')
        self.assertIn('command oxtWebIDEDownloadFile pPath', lib)
        pick = read('ide', 'Toolset', 'palettes', 'menubar', 'revmenubar.livecodescript')
        self.assertIn('case "Download File"\n               oxtWebIDEDownloadFile item 2 of pWhich', pick)

    def test_the_tour_and_the_workflow(self):
        tour = read('tools', 'ci', 'web-ide-tour.livecodescript')
        steps = [line for line in tour.splitlines() if line.startswith('constant kSteps')][0]
        for step in ('answer-mouse', 'page-keys', 'keep-picked', 'download-file'):
            self.assertIn(step, steps)
            self.assertIn('\non tour_%s\n' % step.replace('-', '_'), tour)
        flow = read('.github', 'workflows', 'web-ide.yml')
        self.assertIn('--only start,answer-mouse,page-keys,keep-picked --timeout 480', flow)
        self.assertIn('--browser "$BROWSER" --stall --timeout 180', flow)
        self.assertIn('--tour tools/ci/web-ide-debugger.livecodescript --timeout 480', flow)


if __name__ == '__main__':
    unittest.main()
