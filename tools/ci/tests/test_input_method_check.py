# Copyright (C) 2027 OXT-Beyond contributors.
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

"""Tests of the check of input methods (tools/ci/input_method_check.py) that need none: how it
reads what is typed, when what comes of it is right, and that the workflows run it for both
builds with what it needs.

  python3 -m unittest discover -s tools/ci/tests
"""

import contextlib
import io
import os
import re
import sys
import tempfile
import unittest
from unittest import mock

import yaml

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
sys.path.insert(0, os.path.join(REPO, 'tools', 'ci'))

import input_method_check as imc  # noqa: E402

INSTALL, STEP = 'Install GNOME for its check', 'Input method check'


def package_steps(name):
    with open(os.path.join(REPO, '.github', 'workflows', name), encoding='utf-8') as f:
        return {step['name']: step for step in yaml.safe_load(f)['jobs']['package']['steps']}


class Typed:
    """What is in the fields each time"""
    def __init__(self, *texts):
        self.texts = list(texts)
        self.was_typed = []

    def typed(self, name, keys):
        self.was_typed.append((name, keys))

    def becomes(self, wanted):
        return self.texts.pop(0)


class TheCheck(unittest.TestCase):
    def test_what_is_typed(self):
        self.assertEqual(imc.parts('<Hangul>gks<field two>rmf '),
                         [(True, 'Hangul'), (False, 'gks'), (True, 'field two'), (False, 'rmf ')])
        self.assertEqual(imc.parts('abc DEF'), [(False, 'abc DEF')])

    def test_each_is_known_and_has_words_of_its_own(self):
        # (what is no name of a key of X11's is done by the check)
        cases = imc.CASES + sum(imc.CASES_OF.values(), ())
        done = {part for _, _, keys, _ in cases for is_named, part in imc.parts(keys) if is_named and not part.isalpha()}
        self.assertEqual(done, {'field two', 'start of field one'} | set(imc.DOES))
        self.assertLessEqual(done, set(imc.CLICKS) | set(imc.DOES))
        self.assertLessEqual(set(imc.CASES_OF), {way for way, _ in imc.WAYS})
        names = [what for way, how in imc.WAYS for what, _ in imc.checks(way, how)]
        # (each way has all that are for both, and its own)
        self.assertEqual(len(names), len(cases) + len(imc.CASES) + len(imc.WAYS))
        self.assertEqual(len(set(names)), len(names))
        # (every input method is used, and the text of both fields is looked at)
        self.assertEqual({name for _, name, _, _ in imc.CASES}, {imc.PLAIN, imc.KOREAN, imc.HINDI, imc.ETHIOPIC})
        for what, _, _, wanted in cases:
            self.assertEqual(wanted.count('|'), 1, what)

    def test_the_handler_of_a_key_takes_longer_than_the_next_key(self):
        self.assertGreater(imc.LONGER, 0)
        self.assertIn('put the milliseconds + %d into tEnd' % (imc.DELAY + imc.LONGER), imc.START)

    def test_right_at_once_or_later(self):
        check = imc.types(imc.KOREAN, 'gksrmf ', '한글 |')
        t = Typed('한글 |')
        self.assertIsNone(check(t))
        self.assertEqual(t.was_typed, [(imc.KOREAN, 'gksrmf ')])
        self.assertEqual(check(Typed('|', '한글 |')), 'after 2 tries')

    def test_letters_that_change_places(self):
        check = imc.types(imc.KOREAN, 'gks<Return>rmf ', '한\n글 |')
        t = Typed(*['ㄱ한\nㄹㅡ |'] * imc.TRIES)
        with self.assertRaises(imc.Wrong) as e:
            check(t)
        self.assertEqual(str(e.exception), '"ㄱ한\\nㄹㅡ |" comes of gks<Return>rmf , not "한\\n글 |"')
        self.assertEqual(t.texts, [])

    def test_a_machine_without_it(self):
        with tempfile.TemporaryDirectory() as folder, mock.patch.dict(os.environ, {'PATH': folder}), \
                mock.patch.object(imc, 'NEEDED', ('xdotool', 'ibus')), contextlib.redirect_stdout(io.StringIO()) as out:
            self.assertEqual(imc.main(['--engine', '/engine']), 1)
        self.assertEqual(out.getvalue(), 'Not here: xdotool, ibus\n')


class TheWorkflows(unittest.TestCase):
    def test_both_builds_run_it_with_what_it_needs(self):
        for workflow in ('build-linux.yml', 'linux-gtk3.yml'):
            with self.subTest(workflow=workflow):
                steps = package_steps(workflow)
                self.assertIn('tools/ci/input_method_check.py --engine "$OXT_ROOT/', steps[STEP]['run'])
                self.assertEqual(steps[STEP]['if'], steps[INSTALL]['if'])
                self.assertLessEqual({'ibus', 'ibus-hangul', 'ibus-m17n', 'm17n-db'},
                                     set(re.split(r'[\s()\\]+', steps[INSTALL]['run'])))


if __name__ == '__main__':
    unittest.main()
