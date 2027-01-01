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

"""tools/ci/check_ide_stacks.py's reading and checking of clone patches (a
copy of a control in a binary IDE stack), on made-up patch files and stack
files, and the Android card's "Post Notifications" box: its patches, and
the card, the builder and the Java layer agreeing on its name. No engine
is needed (tools/oxt/ide-stack-patch.sh --check, in the Linux build, checks
the copy's properties with one).

  python3 -m unittest discover -s tools/ci/tests
"""

import contextlib
import io
import os
import re
import sys
import tempfile
import unittest

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, CI)

import check_ide_stacks as cis  # noqa: E402

PATCHES = os.path.join(REPO, 'tools', 'oxt', 'ide-stack-patches')
CLONE = ('file: Toolset/x.rev\n'
         'object: button "A" of card 1\n'
         'clone: B\n'
         'unique-id: 1793989825265\n'
         'property: label\n'
         'to: Bee\n'
         'property: rect\n'
         'to: 1,2,3,4\n')


def read(*path):
    with open(os.path.join(REPO, *path), encoding='utf-8') as f:
        return f.read()


class ReadClonePatch(unittest.TestCase):
    """read_patch reads a clone patch as the patch tool does, and refuses
    what the patch tool refuses"""

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()

    def tearDown(self):
        self.tmp.cleanup()

    def patch(self, text):
        path = os.path.join(self.tmp.name, 'p.txt')
        with open(path, 'w', encoding='utf-8') as f:
            f.write(text)
        return cis.read_patch(path)

    def refused(self, text, says):
        with self.assertRaises(ValueError) as e:
            self.patch(text)
        self.assertIn(says, str(e.exception))

    def test_reads_a_clone_patch(self):
        self.assertEqual(self.patch('# a comment\n\n' + CLONE),
                         ('clone', 'Toolset/x.rev', 'button "A" of card 1', 'B', '1793989825265',
                          [('label', 'Bee'), ('rect', '1,2,3,4')]))
        # no properties: the copy where clone puts it
        self.assertEqual(self.patch(CLONE.split('property:')[0])[5], [])

    def test_refusals(self):
        for text, says in (
                (CLONE.replace('unique-id: 1793989825265\n', ''), 'needs file:, object:, clone: and unique-id:'),
                (CLONE.replace('1793989825265', '179398982526'), 'unique-id: (13 digits'),
                (CLONE.replace('1793989825265', '0793989825265'), 'unique-id: (13 digits'),
                (CLONE.replace('file: Toolset/x.rev\n', ''), 'needs file:'),
                (CLONE.replace('clone: B', 'clone: '), 'needs file:, object:, clone:'),
                (CLONE.replace('clone: B', 'clone: "B"'), 'no quote'),
                (CLONE.replace('clone: B', 'clone: A > B'), 'no quote and no " > "'),
                (CLONE.replace('property: label', 'property: name'), 'does not set name'),
                (CLONE.replace('property: label', 'property: Layer'), 'does not set Layer'),
                (CLONE.replace('property: label', 'property: id'), 'does not set id'),
                (CLONE.replace('property: label', 'property: the label'), 'not a property name'),
                (CLONE.replace('property: rect', 'property: label'), 'label is set twice'),
                (CLONE.replace('to: Bee\n', ''), 'the property label of the clone needs to:'),
                (CLONE.replace('property: label\n', ''), 'to: without its property:'),
                (CLONE.replace('to: Bee\n', 'to: Bee\nto: Bea\n'), 'to: without its property:'),
                (CLONE + 'property: width\n', 'the property width of the clone needs to:'),
                (CLONE + 'object: button "C" of card 1\n', 'a clone patch copies one object'),
                (CLONE + 'file: Toolset/y.rev\n', 'a clone patch copies one object'),
                ('file: Toolset/x.rev\nclone: B\nunique-id: 1793989825265\n', 'clone: before object:'),
                ('file: Toolset/x.rev\nobject: button "A" of card 1\nproperty: label\nfrom: a\nto: b\nclone: B\n',
                 'a clone patch is a file of its own'),
                (CLONE + 'from: x\n', 'not a patch line'),
                (CLONE + 'replace:\n|a|\n', 'not a patch line: replace:'),
                (CLONE + 'with:\n|a|\n', 'not a patch line: with:'),
                (CLONE + 'image: x.png\n', 'a patch is a script, a property or an image patch')):
            with self.subTest(says=says, text=text):
                self.refused(text, says)

    def test_other_patches_read_as_before(self):
        self.assertEqual(self.patch('file: Toolset/x.rev\nobject: button "A" of card 1\nproperty: label\n'
                                    'from: a\nto: b\n'),
                         ('property', 'Toolset/x.rev', [('button "A" of card 1', 'label', 'a', 'b')]))
        self.assertEqual(self.patch('file: Toolset/x.rev\nobject: stack\nreplace:\n|on a|\nwith:\n|on b|\n'),
                         ('script', 'Toolset/x.rev', 'stack', b'on a\n', b'on b\n'))

    def test_every_patch_of_the_repository_reads(self):
        kinds = {}
        for name in sorted(os.listdir(PATCHES)):
            if name.endswith('.txt'):
                kind = cis.read_patch(os.path.join(PATCHES, name))[0]
                kinds[kind] = kinds.get(kind, 0) + 1
        self.assertGreaterEqual(kinds.get('clone', 0), 1)
        self.assertGreater(kinds.get('script', 0), 10)
        self.assertGreater(kinds.get('scripts', 0), 10)


class CheckClonePatches(unittest.TestCase):
    """check_patches finds a clone's name and unique id in its stack file's
    bytes, and says which is missing"""

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        os.makedirs(os.path.join(self.tmp.name, *cis.PATCH_DIR.split(os.sep)))
        os.makedirs(os.path.join(self.tmp.name, 'ide', 'Toolset'))
        with open(os.path.join(self.tmp.name, cis.PATCH_DIR, 'x-1.txt'), 'w', encoding='utf-8') as f:
            f.write(CLONE)

    def tearDown(self):
        self.tmp.cleanup()

    def check(self, data):
        with open(os.path.join(self.tmp.name, 'ide', 'Toolset', 'x.rev'), 'wb') as f:
            f.write(data)
        failures = []
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            cis.check_patches(self.tmp.name, failures)
        return failures, out.getvalue()

    def test_applied(self):
        failures, out = self.check(b'REVO8100\x00\x01B\x00\x0e1793989825265\x00')
        self.assertEqual(failures, [])
        self.assertIn('ok      x-1.txt: B, the copy of button "A" of card 1, is in ide/Toolset/x.rev', out)

    def test_not_applied(self):
        for data, missing in ((b'REVO8100 B', 'the unique id of B, the copy of button "A" of card 1, is not'),
                              (b'REVO8100 1793989825265', 'the name of B, the copy of button "A" of card 1, is not'),
                              (b'REVO8100', 'the name and the unique id of B, the copy of button "A" of card 1, are not')):
            with self.subTest(missing=missing):
                failures, _ = self.check(data)
                self.assertEqual(len(failures), 1)
                self.assertEqual(failures[0][0], 'ide/Toolset/x.rev')
                self.assertIn('x-1.txt is not applied: ' + missing, failures[0][1])
                self.assertIn('run tools/oxt/ide-stack-patch.sh', failures[0][1])

    def test_a_bad_patch_is_a_failure(self):
        with open(os.path.join(self.tmp.name, cis.PATCH_DIR, 'x-1.txt'), 'w', encoding='utf-8') as f:
            f.write(CLONE.replace('1793989825265', '1'))
        failures, _ = self.check(b'B 1793989825265')
        self.assertEqual(len(failures), 1)
        self.assertIn('unique-id: (13 digits', failures[0][1])


class ScriptPatchOfAClone(unittest.TestCase):
    """A script patch of a copy that a clone patch makes (the Card
    Navigator's "Clone Card", "New Card" with one line changed) leaves the
    replaced text in the copy's source: it may stay once for each such
    patch, and not for a patch of an object that is no copy"""

    SCRIPT = ('file: Toolset/x.rev\nobject: button "%s" of card 1\n'
              'replace:\n|   new card|\nwith:\n|   clone this card|\n')

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        os.makedirs(os.path.join(self.tmp.name, *cis.PATCH_DIR.split(os.sep)))
        os.makedirs(os.path.join(self.tmp.name, 'ide', 'Toolset'))
        with open(os.path.join(self.tmp.name, cis.PATCH_DIR, 'x-1.txt'), 'w', encoding='utf-8') as f:
            f.write(CLONE)

    def tearDown(self):
        self.tmp.cleanup()

    def check(self, target, data):
        with open(os.path.join(self.tmp.name, cis.PATCH_DIR, 'x-2.txt'), 'w', encoding='utf-8') as f:
            f.write(self.SCRIPT % target)
        with open(os.path.join(self.tmp.name, 'ide', 'Toolset', 'x.rev'), 'wb') as f:
            f.write(data)
        failures = []
        with contextlib.redirect_stdout(io.StringIO()):
            cis.check_patches(self.tmp.name, failures)
        return failures

    def test_the_source_keeps_the_text(self):
        # A ("new card") and its copy B ("clone this card")
        self.assertEqual(self.check('B', b'REVO8100 B 1793989825265 '
                                         b'  new card\n   clone this card\n'), [])

    def test_only_once(self):
        failures = self.check('B', b'REVO8100 B 1793989825265 '
                                   b'\n   new card\n   new card\n   clone this card\n')
        self.assertEqual(len(failures), 1)
        self.assertIn('replaced text 2 time(s)', failures[0][1])

    def test_not_for_an_object_that_is_no_copy(self):
        failures = self.check('A', b'REVO8100 B 1793989825265 '
                                   b'  new card\n   clone this card\n')
        self.assertEqual(len(failures), 1)
        self.assertIn('x-2.txt is not applied to button "A" of card 1', failures[0][1])
        self.assertIn('replaced text 1 time(s)', failures[0][1])

    def test_the_copy_must_be_patched(self):
        failures = self.check('B', b'REVO8100 B 1793989825265   new card\n')
        self.assertEqual(len(failures), 1)
        self.assertIn('replacement found 0 time(s)', failures[0][1])


# A script patch file with three pairs: two for one object, one for another
PAIRS = ('file: Toolset/x.rev\n'
         'object: button id 1003 of card id 1002\n'
         'replace:\n|on mouseUp|\n|   put 1 into tA|\nwith:\n|on mouseUp|\n|   local tA|\n|   put 1 into tA|\n'
         'replace:\n|   send go to me|\nwith:\n|   send "go" to me|\n'
         'object: card id 1002\n'
         'replace:\n|   set the style of me to modeless|\nwith:\n|   set the style of me to "modeless"|\n')


class ScriptPatchPairs(unittest.TestCase):
    """A script patch file may hold several replace:/with: pairs, for one
    object or, after another object:, for another object of the same stack
    file: each pair is a patch of its own (<file>, <file> #2, ...), read
    and checked as the patch tool reads and applies them"""

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        os.makedirs(os.path.join(self.tmp.name, *cis.PATCH_DIR.split(os.sep)))
        os.makedirs(os.path.join(self.tmp.name, 'ide', 'Toolset'))

    def tearDown(self):
        self.tmp.cleanup()

    def patch(self, text):
        path = os.path.join(self.tmp.name, 'p.txt')
        with open(path, 'w', encoding='utf-8') as f:
            f.write(text)
        return cis.read_patch(path)

    def test_reads_the_pairs(self):
        self.assertEqual(self.patch('# three pairs\n' + PAIRS), ('scripts', 'Toolset/x.rev', [
            ('button id 1003 of card id 1002', b'on mouseUp\n   put 1 into tA\n',
             b'on mouseUp\n   local tA\n   put 1 into tA\n'),
            ('button id 1003 of card id 1002', b'   send go to me\n', b'   send "go" to me\n'),
            ('card id 1002', b'   set the style of me to modeless\n',
             b'   set the style of me to "modeless"\n')]))

    def test_one_pair_reads_as_before(self):
        one = PAIRS.split('replace:\n|   send')[0]
        self.assertEqual(self.patch(one), ('script', 'Toolset/x.rev', 'button id 1003 of card id 1002',
                                           b'on mouseUp\n   put 1 into tA\n',
                                           b'on mouseUp\n   local tA\n   put 1 into tA\n'))

    def test_each_pair_is_a_patch_named_as_the_tool_names_it(self):
        patches = cis.script_patches('strict-x.txt', self.patch(PAIRS))
        self.assertEqual([n for n, _ in patches], ['strict-x.txt', 'strict-x.txt #2', 'strict-x.txt #3'])
        self.assertEqual([p[0] for _, p in patches], ['script'] * 3)
        self.assertEqual(patches[2][1][2], 'card id 1002')

    def test_refusals(self):
        for text, says in (
                (PAIRS.replace('with:\n|on mouseUp|\n|   local tA|', 'replace:\n|on mouseUp|\n|   local tA|'),
                 'replace: again before with:'),
                (PAIRS.replace('replace:\n|   send go to me|\n', ''), 'with: without its replace:'),
                (PAIRS.replace('with:\n|   set the style of me to "modeless"|\n', ''),
                 'needs file:, object:, replace: and with:'),
                (PAIRS.replace('|   send "go" to me|', '|   send go to me|\n|   send "go" to me|'),
                 'the replacement contains the text to replace'),
                (PAIRS + 'file: Toolset/y.rev\n', 'a script patch file patches one stack file'),
                (PAIRS.replace('with:\n|   send "go" to me|\n', 'object: card id 1002\n'),
                 'object: in a replace: without its with:')):
            with self.subTest(says=says):
                with self.assertRaises(ValueError) as e:
                    self.patch(text)
                self.assertIn(says, str(e.exception))

    def check(self, data):
        with open(os.path.join(self.tmp.name, cis.PATCH_DIR, 'strict-x.txt'), 'w', encoding='utf-8') as f:
            f.write(PAIRS)
        with open(os.path.join(self.tmp.name, 'ide', 'Toolset', 'x.rev'), 'wb') as f:
            f.write(data)
        failures = []
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            cis.check_patches(self.tmp.name, failures)
        return failures, out.getvalue()

    def test_every_pair_applied(self):
        failures, out = self.check(b'REVO8100 on mouseUp\n   local tA\n   put 1 into tA\n   send "go" to me\n'
                                   b'end mouseUp\n\x00   set the style of me to "modeless"\n')
        self.assertEqual(failures, [])
        self.assertIn('ok      strict-x.txt: applied to ide/Toolset/x.rev, button id 1003 of card id 1002', out)
        self.assertIn('ok      strict-x.txt #2: applied', out)
        self.assertIn('ok      strict-x.txt #3: applied to ide/Toolset/x.rev, card id 1002', out)

    def test_one_pair_not_applied(self):
        failures, _ = self.check(b'REVO8100 on mouseUp\n   local tA\n   put 1 into tA\n   send go to me\n'
                                 b'end mouseUp\n\x00   set the style of me to "modeless"\n')
        self.assertEqual(len(failures), 1)
        self.assertIn('strict-x.txt #2 is not applied to button id 1003 of card id 1002', failures[0][1])
        self.assertEqual(failures[0][0], 'ide/Toolset/x.rev')


class LaterPatchOfTheSameText(unittest.TestCase):
    """A later patch may change the text that an earlier one wrote (forum,
    bwmilby, December 2026: a call that the strict-compilation patch had
    put in quotes got a new name). The earlier patch is applied then,
    though neither of its texts is in the stack file"""

    PATCH = ('file: Toolset/x.rev\nobject: %s\n'
             'replace:\n%s|   send %s to stack "home"|\nwith:\n%s|   send %s to stack "home"|\n')
    ONE = 'button id 1461 of card id 1402'
    LINE = '|   set the cMem of me to 1|\n'

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        os.makedirs(os.path.join(self.tmp.name, *cis.PATCH_DIR.split(os.sep)))
        os.makedirs(os.path.join(self.tmp.name, 'ide', 'Toolset'))

    def tearDown(self):
        self.tmp.cleanup()

    def patch(self, name, old, new, obj=ONE, line=''):
        with open(os.path.join(self.tmp.name, cis.PATCH_DIR, name), 'w', encoding='utf-8') as f:
            f.write(self.PATCH % (obj, line, old, line, new))

    def check(self, *calls):
        with open(os.path.join(self.tmp.name, 'ide', 'Toolset', 'x.rev'), 'wb') as f:
            f.write(b'REVO7000')
            for call in calls:
                f.write(b'\x00on mouseUp\n   set the cMem of me to 1\n   send %s to stack "home"\nend mouseUp\n'
                        % call.encode())
        failures = []
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            cis.check_patches(self.tmp.name, failures)
        return [text for _, text in failures], out.getvalue()

    def test_a_later_file(self):
        # the later patch finds less of the script than the first one wrote
        self.patch('strict-x.txt', 'hToggle', '"hToggle"', line=self.LINE)
        self.patch('x-names.txt', '"hToggle"', '"revToggle"')
        failures, out = self.check('"revToggle"')
        self.assertEqual(failures, [])
        self.assertIn('ok      strict-x.txt: applied to ide/Toolset/x.rev, %s, and changed again by x-names.txt'
                      % self.ONE, out)
        self.assertIn('ok      x-names.txt: applied to ide/Toolset/x.rev, %s\n' % self.ONE, out)

    def test_two_later_files(self):
        self.patch('a.txt', 'one', 'two')
        self.patch('b.txt', 'two', 'three')
        self.patch('c.txt', 'three', 'four')
        self.assertEqual(self.check('four')[0], [])

    def test_a_later_file_that_puts_it_back(self):
        self.patch('a.txt', 'one', 'two')
        self.patch('b.txt', 'two', 'one')
        self.assertEqual(self.check('one')[0], [])

    def test_a_later_file_that_writes_the_first_ones_text_again(self):
        # two patches write "two", and the script has it once
        self.patch('a.txt', 'one', 'two')
        self.patch('b.txt', 'two', 'three')
        self.patch('c.txt', 'three', 'two')
        self.assertEqual(self.check('two')[0], [])
        failures, _ = self.check('three')
        self.assertEqual([f.split(' ')[0] for f in failures], ['c.txt'])

    def test_only_a_later_one(self):
        # x-2.txt comes before x.txt: "-" is before "."
        self.patch('x.txt', 'hToggle', '"hToggle"')
        self.patch('x-2.txt', '"hToggle"', '"revToggle"')
        failures, _ = self.check('"revToggle"')
        self.assertEqual(len(failures), 1)
        self.assertIn('x.txt is not applied', failures[0])

    def test_the_later_one_must_be_applied(self):
        self.patch('a.txt', 'one', 'two')
        self.patch('b.txt', 'two', 'three')
        for call, missing in (('one', ['a.txt', 'b.txt']), ('two', ['b.txt']), ('five', ['a.txt', 'b.txt'])):
            with self.subTest(call=call):
                failures, _ = self.check(call)
                self.assertEqual([f.split(' ')[0] for f in failures], missing)

    def test_two_objects_with_the_same_script(self):
        # as the two copies of a script editor pane: each change is made twice
        two = 'button id 1462 of card id 1402'
        self.patch('a-1.txt', 'one', 'two')
        self.patch('a-2.txt', 'one', 'two', obj=two)
        self.patch('b-1.txt', 'two', 'three')
        self.patch('b-2.txt', 'two', 'three', obj=two)
        self.assertEqual(self.check('three', 'three')[0], [])
        failures, _ = self.check('one', 'three')
        self.assertEqual([f.split(' ')[0] for f in failures], ['a-1.txt', 'a-2.txt', 'b-1.txt', 'b-2.txt'])


class AndroidPermissions(unittest.TestCase):
    """The permissions that the Android page of Standalone Settings offers
    under "Notifications" and "Local network": each is kept under the name
    that the builder declares as android.permission.<name>, and it is the one
    the Java layer asks for (the local network's for an app that targets API
    37 or newer, test_android_builder.py)"""

    def test_each_is_the_one_the_java_layer_asks_for(self):
        rows = read('ide', 'Toolset', 'palettes', 'standalone settings', 'revstandalonesettingsrows.livecodescript')
        offered = dict(one.split('|')[:2] for one in
                       re.search(r'^constant kPermissions = "([^"]+)"', rows, re.M).group(1).split(';'))
        self.assertEqual(offered['POST_NOTIFICATIONS'], 'Notifications')
        self.assertEqual(offered['ACCESS_LOCAL_NETWORK'], 'Local network')
        self.assertIn('saNamedRows kPermissions, "perm_", "android,application permissions"', rows)
        builder = read('ide-support', 'revsaveasandroidstandalone.livecodescript')
        self.assertIn('repeat for each key tPermission in pSettings["android,application permissions"]', builder)
        self.assertIn('"android.permission."&tPermission&quote', builder)
        folder = ('engine', 'src', 'java', 'com', 'runrev', 'android')
        self.assertIn('POST_NOTIFICATIONS = "android.permission.POST_NOTIFICATIONS";',
                      read(*folder, 'NotificationModule.java'))
        self.assertIn('ACCESS_LOCAL_NETWORK = "android.permission.ACCESS_LOCAL_NETWORK";',
                      read(*folder, 'LocalNetwork.java'))
        probe = read('tools', 'ci', 'android-check.livecodescript')
        self.assertIn('tSettings["android,application permissions"]["POST_NOTIFICATIONS"]', probe)

    def test_the_docs_name_them(self):
        guide = read('ide', 'Documentation', 'guides', 'Deploying Your Application.md')
        for label, since in (('Notifications', 'Android 13 and newer'), ('Local network', 'Android 17')):
            row = [line for line in guide.split('\n') if line.startswith('| **%s**' % label)]
            self.assertEqual(len(row), 1, label)
            self.assertIn(since, row[0])
        entry = read('docs', 'dictionary', 'command', 'mobileCreateLocalNotification.lcdoc')
        self.assertIn('Turn on "Notifications" among the\nPermissions on the Android page of the standalone settings', entry)


if __name__ == '__main__':
    unittest.main()
