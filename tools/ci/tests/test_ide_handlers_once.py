#!/usr/bin/env python3
"""A script of the IDE has one handler of each name.

The engine keeps the first of two handlers of one name and one kind, tells
nobody, and never runs the second (OXTHandlerlist::parse,
engine/src/hndlrlst.cpp). Names differ in their letters' case only by
looks: from 0.2.7-rc.2 to 0.2.10 revIDELibrary had oxtIDEEnsureOnscreen and
a second oxtIDEEnsureOnscreen, with another rule for where a window may be,
which never ran.

Run: python3 tools/ci/tests/test_ide_handlers_once.py
"""

import os
import re
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, '..', '..', '..'))
TOOLSET = os.path.join(REPO, 'ide', 'Toolset')

# the kinds the engine keeps apart; on and command are one
KINDS = {'on': 'message', 'command': 'message', 'function': 'function', 'getprop': 'getProp',
         'setprop': 'setProp', 'before': 'before', 'after': 'after'}
# (a name may have dots in it, as the Data Grid's _list.Draw)
HANDLER = re.compile(r'\s*(?:private\s+)?(on|command|function|getprop|setprop|before|after)\s+([\w.]+)', re.I)


def handlers(script):
    """(kind, name in small letters, line) of every handler of the script."""
    script = re.sub(r'/\*.*?\*/', lambda m: '\n' * m.group(0).count('\n'), script, flags=re.S)
    found, inside = [], None
    for number, line in enumerate(script.splitlines(), 1):
        if inside:
            if re.match(r'\s*end\s+%s(?![\w.])' % re.escape(inside), line, re.I):
                inside = None
            continue
        match = HANDLER.match(line)
        if match:
            inside = match.group(2)
            found.append((KINDS[match.group(1).lower()], inside.lower(), number))
    return found


def twice(script):
    """(kind, name, first line, second line) of the handlers that never run."""
    first, again = {}, []
    for kind, name, line in handlers(script):
        if (kind, name) in first:
            again.append((kind, name, first[kind, name], line))
        else:
            first[kind, name] = line
    return again


class HandlersOnce(unittest.TestCase):

    def test_the_scan_finds_a_second_handler(self):
        script = '\n'.join([
            'on revIDEEnsureOnscreen pStackName', '   get 1', 'end revIDEEnsureOnscreen',
            '/*', 'on revIDEEnsureOnScreen', '*/',
            'function revIDEEnsureOnScreen', '   -- a function of the name is another handler',
            '   return 1', 'end revIDEEnsureOnScreen',
            'private command revIDEEnsureOnScreen pStackName', 'end revIDEEnsureOnScreen',
            'on _list.draw', 'end _list.draw', 'on _list.drawHeader', 'end _list.drawHeader'])
        self.assertEqual(twice(script), [('message', 'revideensureonscreen', 1, 11)])

    def test_each_script_of_the_ide_has_a_handler_once(self):
        scripts, found = 0, []
        for folder, _, names in os.walk(TOOLSET):
            for name in names:
                if not name.endswith('.livecodescript'):
                    continue
                path = os.path.join(folder, name)
                with open(path, encoding='utf-8', errors='replace') as f:
                    text = f.read()
                scripts += 1
                found += ['%s:%d: %s %s is there from line %d, so this one never runs'
                          % (os.path.relpath(path, REPO), line, kind, handler, first)
                          for kind, handler, first, line in twice(text)]
        self.assertGreater(scripts, 100)
        self.assertEqual(found, [])

    def test_the_windows_are_kept_on_the_screen_by_the_one_that_runs(self):
        with open(os.path.join(TOOLSET, 'libraries', 'revidelibrary.8.livecodescript'), encoding='utf-8') as f:
            library = f.read()
        body = library.split('\non oxtIDEEnsureOnscreen pStackName\n', 1)[1].split('\nend oxtIDEEnsureOnscreen', 1)[0]
        self.assertIn('if the effective top of stack pStackName < item 2 of tScreenRect then', body)
        self.assertIn('oxtWebIDEKeepOnPage pStackName', body)
        with open(os.path.join(TOOLSET, 'libraries', 'revbackscriptlibrary.livecodescript'), encoding='utf-8') as f:
            back = f.read()
        # with the screen locked the engine works out the frame of a window
        # from where its stack is to be, not from where the window still is
        # (OXTStackWindow::GetRectWithFrame)
        opened = back.split('\non preOpenStack\n', 1)[1].split('\nend preOpenStack', 1)[0]
        self.assertLess(opened.index('lock screen'), opened.index('oxtIDEEnsureOnscreen the short name of tTargetStack'))
        self.assertLess(opened.index('oxtIDEEnsureOnscreen'), opened.index('unlock screen'))


if __name__ == '__main__':
    unittest.main()
