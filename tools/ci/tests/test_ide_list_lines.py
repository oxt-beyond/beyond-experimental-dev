"""The IDE's sidebar lists: the last line scrolls wholly into view, and
each line's words sit in the middle of its hilite.

Community Stacks' index had both faults in 0.2.8-dp.2's first builds
(bwmilby on the forum): the engine sets a fixed line's text at the bottom
of the line, and stops a field's scroll 12 points short of its text and
margins, so with margins of 2 the end of the scroll left the lower part of
the last line below the field. The fix (d089b46) was two handlers of the
kit, lkListLines and lkListCentre, and the Community Stacks window used
them.

On 2026-11-30 bwmilby reported the same cut-off bottom item in Home: its
Academy, How-to, Guides and Examples places draw lists that scroll, and
Release Notes draws one more. They set their lines by hand, with the
margins "8,2,2,2" that cut the last one. Now every such list is the kit's.

What the source can show without an engine is held here: no kit-styled
list (a field with lines of a fixed height that acts as a list) sets its
lines by hand, every one goes through lkListLines, and every put of its
text is followed by lkListCentre, after anything that changes that text
(the fit that ends a long name with an ellipsis). What the engine does
with those lines, the margins the scroll needs and the shift that centres
the text, test_community_stacks.py holds against the engine's own code.
The tour measures both in the IDE: tour_home_places in the smallest
window, for every place with an index, and tour_release_notes.
"""

import os
import re
import unittest

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
TOOLSET = os.path.join(REPO, 'ide', 'Toolset')
PALETTES = os.path.join(TOOLSET, 'palettes')
KIT = os.path.join(PALETTES, 'learn', 'revlearnkit.livecodescript')
TOUR = os.path.join(REPO, 'tools', 'ci', 'ui-tour.livecodescript')

# The windows with a kit-styled index, the handlers that put its text,
# and the handler, if any, that changes that text after it is put
LISTS = {
    os.path.join('learn', 'revlearn.livecodescript'): [
        ('leFillIndex', 'leFitIndex'), ('leFillExamplesIndex', 'leFitIndex')],
    os.path.join('academy', 'revacademy.livecodescript'): [('acFillIndex', 'acFitIndex')],
    os.path.join('updates', 'revreleasenotes.livecodescript'): [('rnFillIndex', None)],
    os.path.join('community', 'revcommunitystacks.livecodescript'): [('csFillIndex', None)],
}


def read(path):
    with open(path, encoding='utf-8-sig') as f:
        return f.read()


def handler(text, name):
    m = re.search(r'^(?:private +)?(?:on|command|function) +%s\b.*?^end +%s\b' % (re.escape(name), re.escape(name)),
                  text, re.M | re.S)
    if m is None:
        raise AssertionError('no handler %s' % name)
    return m.group(0)


def code(text):
    text = re.sub(r'/\*.*?\*/', '', text, flags=re.S)
    return '\n'.join(line for line in text.split('\n') if not re.match(r'\s*(--|#)', line))


def scripts():
    for root, _dirs, files in os.walk(PALETTES):
        for name in files:
            if name.endswith('.livecodescript'):
                yield os.path.join(root, name)


class TheLists(unittest.TestCase):
    def test_the_names_of_the_fill_handlers_are_right(self):
        for path, fills in LISTS.items():
            text = read(os.path.join(PALETTES, path))
            for fill, fit in fills:
                handler(text, fill)
                if fit:
                    handler(text, fit)

    def test_no_window_sets_a_lists_lines_by_hand(self):
        # A field that acts as a list, with lines of a fixed height, set in
        # one handler outside the kit: that is a list whose last line the
        # end of the scroll cuts (unless its margins are the kit's)
        kit = os.path.abspath(KIT)
        found = []
        for path in scripts():
            if os.path.abspath(path) == kit:
                continue
            text = code(read(path))
            for m in re.finditer(r'^(?:private +)?(?:on|command|function) +(\w+)\b.*?^end +\1\b', text, re.M | re.S):
                body = m.group(0)
                if re.search(r'set the listBehavior of \w+ to true', body) and \
                        re.search(r'set the fixedLineHeight of \w+ to true', body):
                    found.append('%s: %s' % (os.path.relpath(path, PALETTES), m.group(1)))
        self.assertEqual(found, [], 'lists whose lines are set by hand, not with lkListLines')

    def test_every_index_has_the_kits_lines(self):
        for path in LISTS:
            text = code(read(os.path.join(PALETTES, path)))
            calls = re.findall(r'^\s*lkListLines tObj, kIndexLine, (\d+)$', text, re.M)
            self.assertTrue(calls, '%s has no lkListLines' % path)
            # the left margin each had before: the words stay where they were across
            self.assertTrue(all(left in ('8', '12') for left in calls), (path, calls))
            for m in re.finditer(r'^\s*lkListLines tObj, kIndexLine, \d+$', text, re.M):
                after = text[m.end():m.end() + 600].split('\n\n')[0]
                for prop in ('margins', 'fixedLineHeight', 'textHeight', 'listBehavior'):
                    self.assertNotIn('set the %s of tObj' % prop, after, path)

    def test_the_margins_were_the_only_change_to_the_left_and_right(self):
        # The fits measure the room for a name as the field's width less 8
        # and 2, its old left and right margins: lkListLines keeps a right
        # margin of 2, so they still measure what the line has
        lines = code(handler(read(KIT), 'lkListLines'))
        self.assertIn('set the margins of pObj to pLeft & ",4,2,10"', lines)
        for path in ('learn/revlearn.livecodescript', 'academy/revacademy.livecodescript'):
            text = read(os.path.join(PALETTES, path))
            self.assertIn('put the width of field "idx" - 8 - 2 - 12 into', text)

    def test_every_put_of_an_index_is_centred_after_it(self):
        centre = 'lkListCentre the long id of field "idx"'
        for path, fills in LISTS.items():
            text = read(os.path.join(PALETTES, path))
            whole = code(text)
            puts = re.findall(r'set the htmlText of field "idx" to', whole)
            self.assertEqual(len(puts), len(fills), '%s puts its index in other handlers too' % path)
            for fill, fit in fills:
                body = code(handler(text, fill))
                at = body.index('set the htmlText of field "idx" to')
                self.assertIn(centre, body[at:], '%s: %s puts the index and does not centre it' % (path, fill))
                if fit:
                    # after the fit, whose ellipsis would otherwise not be shifted
                    self.assertLess(body.index(fit, at), body.index(centre, at), (path, fill))
            # and nothing else puts text into a line of it but the fit's ellipsis
            for m in re.finditer(r'^\s*put .* (?:after|before|into) line \w+ of field "idx"', whole, re.M):
                self.assertIn('numToCodepoint(8230)', m.group(0), path)


class TheTour(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tour = read(TOUR)

    def test_the_tour_measures_homes_places(self):
        places = handler(self.tour, 'tour_home_places')
        smallest = places[places.index('the smallest window'):]
        self.assertIn('tourIdxLastLine kHub, "Home at" && tPlace, "at the end of the scroll"', smallest)
        self.assertIn('get tourSelectedLineMiddle(kHub, "Home at" && tPlace)', smallest)
        self.assertIn('if tPlace is not "home" then', smallest)
        # the middle from a picture of the list as the place drew it, before
        # the scroll moves it (on macOS a picture just after the scroll was
        # put back caught the list mid-redraw: 4 points high, CI on #668)
        self.assertLess(smallest.index('tourSelectedLineMiddle(kHub'), smallest.index('tourIdxLastLine kHub'))
        # the Tools palette, over the sidebar on a screen 1024 wide, away
        # for the whole of the smallest window and back after, error or not
        self.assertLess(smallest.index('hide stack "revTools"'), smallest.index('repeat for each item tPlace'))
        self.assertIn('catch tError\n   end try\n   if tToolsHidden is true then tourToolsBack', places)

    def test_the_tour_measures_release_notes(self):
        notes = handler(self.tour, 'tour_release_notes')
        self.assertIn('tourIdxLastLine tNew, "Release Notes", "at the end of the scroll"', notes)
        self.assertIn('put tourSelectedLineMiddle(tNew, "Release Notes") into tFails', notes)
        self.assertLess(notes.index('tourSelectedLineMiddle(tNew'), notes.index('tourIdxLastLine tNew'))

    def test_the_last_line_check(self):
        last = code(handler(self.tour, 'tourIdxLastLine'))
        self.assertIn('set the vScroll of field "idx" of stack pStack to 30000', last)
        self.assertIn('put the formattedRect of line -1 of field "idx" of stack pStack into tRect', last)
        self.assertIn('if item 2 of tRect < tTop or item 4 of tRect > tBottom then\n      throw', last)
        # the scroll put back before a throw, so what follows sees the list as it was
        self.assertLess(last.index('set the vScroll of field "idx" of stack pStack to tScroll'), last.index('throw "the last line'))
        self.assertIn('set the vScroll of field "idx" of stack pStack to tScroll\n   tourWait 300', last)


if __name__ == '__main__':
    unittest.main()
