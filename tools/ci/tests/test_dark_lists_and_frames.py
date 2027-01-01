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
"""Who asks the IDE's library for the dark appearance's colours and pictures.

What the library's handlers do is tested on an engine
(ide/tests/core/idelibrary/appearancecolours and appearancepictures), and so
are the windows that a test can open (the tests named appearance, panerows
and rowpictures in ide/tests). These hold the pieces together:

- a list's empty space has its window's colour (oxtIDEListGround): on macOS
  in the dark appearance it was a lighter grey than the window;
- a field's frame is one line in one colour there (oxtIDEPlainFieldFrames);
- when the desktop's appearance changes, the windows that are open get the
  other pictures (oxtIDEIconsAppearanceChanged);
- the rulers are dark in the dark appearance (oxtIDEColorRulers);
- the frames of the Extension Builder's two empty pictures can be seen on a
  light and on a dark window.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import unittest

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
TOOLSET = os.path.join(REPO, 'ide', 'Toolset')
PATCHES = os.path.join(REPO, 'tools', 'oxt', 'ide-stack-patches')
MODEL = os.path.join(REPO, 'stack-scripts', 'ide', 'Toolset', 'palettes')

LISTS = {
    'the Extension Manager': ('extension manager/revideextensionmanagerlistbehavior', 'setUpExtensionList'),
    'the Message Box': ('message box/behaviors/revmessageboxbehavior', 'setUpDataView'),
    'the Project Browser': ('project browser/revprojectbrowserbehavior', None),
    "Standalone Settings' Inclusions": ('standalone settings/revstandalonesettingsinclusionsbehavior',
                                        'setUpExtensionList'),
    "the Script Editor's errors": ('script editor/behaviors/revseerrorspanebehavior', 'ensureListObject'),
    "the Script Editor's breakpoints": ('script editor/behaviors/revsebreakpointpanebehavior', 'ensureListObject'),
}


def read(*path):
    with open(os.path.join(*path), encoding='utf-8') as f:
        return f.read().lstrip('\ufeff')


def handler(text, name):
    m = re.search(r'^[ \t]*(?:private[ \t]+)?(?:command|on|function)[ \t]+%s\b(.*?)^[ \t]*end[ \t]+%s\b'
                  % (re.escape(name), re.escape(name)), text, re.M | re.S)
    if m is None:
        raise AssertionError('no handler ' + name)
    return m.group(1)


def code(body):
    """The handler without its comments, each statement on one line"""
    lines = [re.sub(r'(^|\s)--.*$', '', line) for line in body.splitlines()]
    return re.sub(r'\\[ \t]*\n[ \t]*', ' ', '\n'.join(lines))


def luminance(colour):
    total = 0
    for c, w in zip(colour, (0.2126, 0.7152, 0.0722)):
        v = c / 255
        v = v / 12.92 if v <= 0.03928 else ((v + 0.055) / 1.055) ** 2.4
        total += v * w
    return total


def contrast(a, b):
    a, b = sorted((luminance(a), luminance(b)), reverse=True)
    return (a + 0.05) / (b + 0.05)


class Lists(unittest.TestCase):

    def test_the_empty_space_has_the_windows_colour(self):
        for name, (path, where) in LISTS.items():
            with self.subTest(list=name):
                text = read(TOOLSET, 'palettes', path + '.livecodescript')
                body = code(handler(text, where) if where else text)
                self.assertRegex(body, r'set the (?:viewProp\["background color"\]|backgroundColor) of [^\n]*'
                                       r'oxtIDEListGround\(the long id of ')
                self.assertNotRegex(body, r'set the viewProp\["background color"\] of [^\n]* to empty')


class Frames(unittest.TestCase):

    def test_the_windows_with_fields_in_a_frame(self):
        text = read(TOOLSET, 'palettes', 'message box', 'behaviors', 'revmessageboxbehavior.livecodescript')
        self.assertIn('oxtIDEPlainFieldFrames the long id of me', code(handler(text, 'openStack')))
        text = read(MODEL, 'revpreferencesgui.rev.bst', 'scripts', 'stack_revPreferencesGUI.livecodescript')
        self.assertIn('oxtIDEPlainFieldFrames the long id of me', code(handler(text, 'preOpenStack')))

    def test_the_extension_builders_pictures(self):
        text = read(PATCHES, 'revextensionbuilder-picture-frames.txt')
        colours = re.findall(r'^property: borderColor\nfrom:\nto: (\d+),(\d+),(\d+)$', text, re.M)
        self.assertEqual(len(colours), 2)
        for colour in colours:
            for window in ((236, 236, 236), (50, 50, 50), (37, 37, 37)):
                with self.subTest(colour=colour, window=window):
                    self.assertGreater(contrast(tuple(int(c) for c in colour), window), 3)


class TheDesktopChanges(unittest.TestCase):

    def test_open_windows_get_the_other_pictures(self):
        text = read(TOOLSET, 'libraries', 'revidemessagehandlerlibrary.livecodescript')
        body = code(handler(text, 'systemAppearanceChanged'))
        # (an error there must not keep the message from the rest)
        self.assertRegex(body, r'try\s+oxtIDEIconsAppearanceChanged\s+catch tError\s+end try')

    def test_the_rulers(self):
        text = read(TOOLSET, 'libraries', 'revbackscriptlibrary.livecodescript')
        self.assertIn('oxtIDEColorRulers', code(handler(text, 'oxtCalculateRulers')))


if __name__ == '__main__':
    unittest.main()
