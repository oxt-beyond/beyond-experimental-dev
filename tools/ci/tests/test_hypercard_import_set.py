"""Tests of File > Import Stack's import of several stacks of a disk image.

The dialog that chooses them is tested by the engine tests of
tests/lcs/core/interface/hypercard-disk-images.livecodescript. These hold
the IDE library's side: one stack goes the way it went, several are each
imported, and a stack whose name is taken is left out, not replaced.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import unittest

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
LIBRARY = os.path.join(REPO, 'ide', 'Toolset', 'libraries', 'revidelibrary.8.livecodescript')


def handler(text, name):
    m = re.search(r'^(?:private\s+)?(?:on|command|function)\s+' + re.escape(name) + r'\b.*?^end\s+' +
                  re.escape(name) + r'\b', text, re.M | re.S)
    if not m:
        raise AssertionError('no handler ' + name)
    return m.group(0)


class ImportSet(unittest.TestCase):
    def setUp(self):
        with open(LIBRARY, encoding='utf-8-sig') as f:
            text = f.read()
        self.several = handler(text, 'oxtIDEImportHyperCardFromDiskImage')
        self.one = handler(text, '__revIDEImportHyperCardFromImage')
        self.taken = handler(text, '__revIDEHyperCardNameTaken')
        self.loop = self.several[self.several.index('repeat with i'):]

    def test_one_stack_goes_straight_to_the_import(self):
        one = self.several.index('if the number of lines of pStackPath < 2')
        self.assertLess(one, self.several.index('repeat with i'))
        self.assertRegex(self.several[one:],
                         r'^[^\n]*\n\s*__revIDEImportHyperCardFromImage pImage, pStackPath\n\s*return the result')

    def test_an_open_stack_of_that_name_is_left_out_before_the_import(self):
        self.assertLess(self.loop.index('if __revIDEHyperCardNameTaken(tName)'),
                        self.loop.index('__revIDEImportHyperCardFromImage'))
        self.assertIn('next repeat', self.loop)

    def test_a_stack_file_on_disk_does_not_take_a_name(self):
        self.assertNotIn('there is a stack', self.loop)
        self.assertIn('the mainStacks', self.taken)
        self.assertNotIn('there is a stack', self.taken)

    def test_the_first_is_imported_last_and_an_error_does_not_stop_the_rest(self):
        self.assertIn('down to 1', self.loop)
        self.assertNotIn('exit repeat', self.loop)

    def test_the_copy_is_deleted_after_each_import(self):
        self.assertLess(self.one.index('oxtIDEImportHyperCardStack tPath, pImage, pStackPath'),
                        self.one.rindex('__revIDEDeleteHyperCardCopy tFolder'))


if __name__ == '__main__':
    unittest.main()
