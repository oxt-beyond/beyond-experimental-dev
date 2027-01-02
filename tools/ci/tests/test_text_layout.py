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

"""The text of a PDF that is printed on macOS (engine/src/coretextlayout.mm):
the check that lays out texts of many scripts and draws them beside CoreText's
own drawing (tools/ci/coretext-layout-check.mm), built with that file and
nothing else of the engine. It runs in "CI checks (Windows, macOS)", before any
build, and here each fault that the file once had is put back to see that the
check finds it.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))
SOURCE = os.path.join(REPO, 'engine', 'src', 'coretextlayout.mm')

# What the file includes of the engine, as much of it as it needs (and its class
# for arrays, as it is)
PREFIX = '''#pragma once
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <new>
using std::nothrow;
#ifndef nil
#define nil nullptr
#endif
#define ATTRIBUTE_UNUSED __attribute__((unused))
#define OXTAssert(x) assert(x)
typedef uint16_t unichar_t;
struct OXTFontStruct { void *fid; };
template <class T, class U> inline T OXTMin(T a, U b) { return a < b ? a : T(b); }
template <class T, class U> inline T OXTMax(T a, U b) { return a > b ? a : T(b); }
inline bool OXTErrorThrowOutOfMemory(void) { return false; }
template <typename T> class OXTAutoPointer;
%s
'''

# The faults that it had: what is right, what was there, and what is said of it
FAULTS = (
    ('the places go up', 't_layout_glyphs[i] . y = -t_positions[i] . y;', 't_layout_glyphs[i] . y = t_positions[i] . y;',
     'dots are not where CoreText draws them'),
    ('the last glyph of a character', 't_cluster = (uint16_t)OXTMin(i, (CFIndex)t_cluster);', 't_cluster = (uint16_t)i;',
     'the first glyph is in no cluster'),
    ('glyphs in another order', 'if ((CTRunGetStatus(t_run) & kCTRunStatusRightToLeft) == 0)',
     'if (true) {} else if ((CTRunGetStatus(t_run) & kCTRunStatusRightToLeft) == 0)', 'the clusters go both ways'),
    ('the end of the text', 'while(t_max_char_range < (CFIndex)p_char_count && !t_has_glyph[t_max_char_range])', 'while(false)',
     'is in 0 of the pieces'),
)


def read(*parts):
    with open(os.path.join(REPO, *parts), encoding='utf-8') as f:
        return f.read()


def prefix():
    header = read('libfoundation', 'include', 'foundation-auto.h')
    start = header.index('template<typename T> class OXTAutoPointer<T[]>')
    return PREFIX % header[start:header.index('\n};\n', start) + 4]


class TheFile(unittest.TestCase):
    def test_each_fault_can_be_put_back(self):
        source = read('engine', 'src', 'coretextlayout.mm')
        for name, right, _, _ in FAULTS:
            self.assertEqual(source.count(right), 1, name)

    @unittest.skipIf(sys.platform == 'win32', "the runner's Clang is older than its C++ headers want")
    @unittest.skipUnless(shutil.which('g++') or shutil.which('clang++'), 'needs a C++ compiler')
    def test_what_the_check_has_of_the_engine_is_all_that_the_file_uses(self):
        # (the file itself is built on a Mac only: this says on Linux too that a name is missing)
        names = set(re.findall(r'\bOXT(?!TextLayout)\w+', re.sub(r'//.*', '', read('engine', 'src', 'coretextlayout.mm'))))
        for name in names:
            self.assertRegex(prefix(), r'\b%s\b' % name)
        with tempfile.TemporaryDirectory(prefix='oxt-text-layout-test-') as work:
            file = os.path.join(work, 'prefix.cpp')
            with open(file, 'w', encoding='utf-8') as f:
                f.write(prefix().replace('#pragma once', '') + '''
struct Glyph { int index; };
int main()
{
	OXTAutoPointer<bool[]> t_has(new (nothrow) bool[4]());
	OXTAutoPointer<Glyph[]> t_glyphs(new (nothrow) Glyph[2]);
	if (!t_has || !t_glyphs)
		return OXTErrorThrowOutOfMemory();
	t_has[3] = true;
	(*t_glyphs)[1].index = 7;
	return t_has[3] && !t_has[0] && t_glyphs[1].index == 7 ? 0 : 1;
}
''')
            program = os.path.join(work, 'check')
            built = subprocess.run([shutil.which('clang++') or shutil.which('g++'), '-std=c++17', '-o', program, file],
                                   stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True)
            self.assertEqual(built.returncode, 0, built.stdout)
            self.assertEqual(subprocess.run([program]).returncode, 0)

    def test_the_mac_checks_it_when_it_changes(self):
        import yaml
        workflow = yaml.safe_load(read('.github', 'workflows', 'ci-checks-other-os.yml'))
        triggers = workflow[True] if True in workflow else workflow['on']
        for event in ('push', 'pull_request'):
            for name in ('engine/src/coretextlayout.mm', 'engine/src/textlayout.h',
                         'libfoundation/include/foundation-auto.h'):
                self.assertIn(name, triggers[event]['paths'])


@unittest.skipUnless(sys.platform == 'darwin', "CoreText is macOS's")
class OnMac(unittest.TestCase):
    def setUp(self):
        self.work = tempfile.mkdtemp(prefix='oxt-text-layout-test-')

    def tearDown(self):
        shutil.rmtree(self.work, ignore_errors=True)

    def start(self, name, source):
        """Builds the check with a version of the file, in a folder of its own."""
        folder = os.path.join(self.work, name)
        os.makedirs(folder)
        for file, text in (('prefix.h', prefix()), ('unicode.h', ''), ('coretextlayout.mm', source)):
            with open(os.path.join(folder, file), 'w', encoding='utf-8') as f:
                f.write(text)
        shutil.copyfile(os.path.join(REPO, 'engine', 'src', 'textlayout.h'), os.path.join(folder, 'textlayout.h'))
        return subprocess.Popen(['clang++', '-std=c++17', '-g', '-O1', '-fsanitize=address,undefined',
                                 '-fno-sanitize-recover=undefined', '-I', folder, '-o', os.path.join(folder, 'check'),
                                 os.path.join(folder, 'coretextlayout.mm'), os.path.join(CI, 'coretext-layout-check.mm'),
                                 '-framework', 'Foundation', '-framework', 'CoreText', '-framework', 'CoreGraphics'],
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True)

    def test_each_text_is_as_coretext_draws_it_and_each_fault_is_found(self):
        source = read('engine', 'src', 'coretextlayout.mm')
        versions = [('as it is', source, None)] + [(name, source.replace(right, wrong), says) for name, right, wrong, says in FAULTS]
        builds = [self.start('version-%d' % i, version[1]) for i, version in enumerate(versions)]
        outputs = [build.communicate(timeout=300)[0] for build in builds]
        for i, (name, _, says) in enumerate(versions):
            with self.subTest(name):
                self.assertEqual(builds[i].returncode, 0, outputs[i][-3000:])
                run = subprocess.run([os.path.join(self.work, 'version-%d' % i, 'check')], stdout=subprocess.PIPE,
                                     stderr=subprocess.STDOUT, universal_newlines=True, timeout=300)
                print('%s: %s' % (name, run.stdout[-6000:]))
                if says is None:
                    self.assertEqual(run.returncode, 0, run.stdout[-6000:])
                    self.assertIn(' 0 wrong', run.stdout)
                else:
                    self.assertEqual(run.returncode, 1, run.stdout[-6000:])
                    self.assertIn(says, run.stdout)


if __name__ == '__main__':
    unittest.main()
