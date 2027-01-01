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

"""lc-compile ends with an error, and names the file, when one of the files it
makes can't be written in full. On a full disk it left a part of the manifest
or of the interface file there and ended as if all was well, and it said
nothing of a manifest in a folder that isn't there. lc-compile-ffi-java writes
its two files with the same code.

A public handler of C that takes any number of parameters ("...") is in the
manifest and in the interface as it is in the source: the compiler had no rule
for it, and said so instead of making a file.

/dev/full is a Linux device on which every write fails as it does on a full
disk. The tests run when OXT_BUILD_BIN names a build's folder (with lc-compile,
lc-compile-ffi-java and modules/lci).

  python3 -m unittest discover -s tools/ci/tests -p test_compiler_output_files.py
"""

import os
import subprocess
import tempfile
import unittest

MODULE = '''library org.openxtalk.test.outputfiles

public handler TwiceOf(in pNumber as Integer) returns Integer
   return pNumber * 2
end handler

end library
'''

# A public handler of C that takes any number of parameters after the second
VARIADIC = '''library org.openxtalk.test.variadic

use com.livecode.foreign

public foreign handler CFormat(in pTarget as Pointer, in pFormat as ZStringNative, ...) returns CInt binds to "sprintf"

end library
'''

VARIADIC_USER = '''library org.openxtalk.test.variadicuser

use com.livecode.foreign
use org.openxtalk.test.variadic

public handler FormatTwo(in pTarget as Pointer)
   variable tNumber as CInt
   put 5 into tNumber
   unsafe
      CFormat(pTarget, "%d and %d", tNumber, tNumber)
   end unsafe
end handler

end library
'''

JAVA_PACKAGE = '''foreign package java.test
class A
end class
end package
'''


@unittest.skipUnless(os.environ.get('OXT_BUILD_BIN'), 'OXT_BUILD_BIN names a build folder')
class TheFilesOfTheCompiler(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.tmp = tmp.name
        self.source = os.path.join(self.tmp, 'outputfiles.lcb')
        self.write_source(MODULE)

    def write_source(self, module):
        with open(self.source, 'w') as f:
            f.write(module)

    def compile(self, **files):
        b = os.environ['OXT_BUILD_BIN']
        args = [os.path.join(b, 'lc-compile'), '--modulepath', os.path.join(b, 'modules', 'lci'),
                '--modulepath', self.tmp]
        # An interface file goes into the first module path when none is named
        files.setdefault('interface', os.path.join(self.tmp, 'default.lci'))
        for option, path in files.items():
            args += ['--' + option, path]
        return subprocess.run(args + [self.source], stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                              universal_newlines=True, timeout=120)

    def compile_java(self, output, check):
        source = os.path.join(self.tmp, 'package.txt')
        with open(source, 'w') as f:
            f.write(JAVA_PACKAGE)
        return subprocess.run([os.path.join(os.environ['OXT_BUILD_BIN'], 'lc-compile-ffi-java'),
                               '--output', output, '--check', check, '--modulename',
                               'org.openxtalk.test.java', source],
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                              universal_newlines=True, timeout=120)

    def check_refused(self, kind, path, run):
        self.assertEqual(run.returncode, 1, run.stderr)
        self.assertIn("error: Could not write %s file '%s'\n" % (kind, path), run.stderr)
        self.assertNotIn('(null)', run.stderr)

    def test_all_of_them_are_there(self):
        paths = {option: os.path.join(self.tmp, option) for option in ('output', 'manifest', 'interface')}
        run = self.compile(**paths)
        self.assertEqual((run.returncode, run.stderr), (0, ''))
        for path in paths.values():
            self.assertGreater(os.path.getsize(path), 0)
        with open(paths['manifest']) as f:
            self.assertTrue(f.read().rstrip().endswith('</package>'))

    def test_a_public_handler_with_any_number_of_parameters(self):
        manifest = os.path.join(self.tmp, 'manifest')
        interface = os.path.join(self.tmp, 'org.openxtalk.test.variadic.lci')
        out = os.path.join(self.tmp, 'out.lcm')
        self.write_source(VARIADIC)
        run = self.compile(output=out, manifest=manifest, interface=interface)
        self.assertEqual((run.returncode, run.stderr), (0, ''))
        with open(interface) as f:
            self.assertIn('foreign handler CFormat(in pTarget as Pointer, in pFormat as ZStringNative, ...)'
                          ' returns CSInt\n', f.read())
        with open(manifest) as f:
            self.assertIn('<handler name="CFormat" parameters="in Pointer,in ZStringNative,..." return="CSInt"/>',
                          f.read())
        # Another module can use it
        self.write_source(VARIADIC_USER)
        run = self.compile(output=out)
        self.assertEqual((run.returncode, run.stderr), (0, ''))

    def test_a_folder_that_is_not_there(self):
        path = os.path.join(self.tmp, 'none', 'file')
        out = os.path.join(self.tmp, 'out.lcm')
        self.check_refused('output', path, self.compile(output=path))
        self.check_refused('output', path, self.compile(outputc=path))
        self.check_refused('output', path, self.compile(output=out, manifest=path))
        self.check_refused('interface', path, self.compile(output=out, interface=path))

    @unittest.skipUnless(os.path.exists('/dev/full'), 'needs /dev/full')
    def test_a_full_disk(self):
        path = '/dev/full'
        out = os.path.join(self.tmp, 'out.lcm')
        self.check_refused('output', path, self.compile(output=path))
        self.check_refused('output', path, self.compile(outputc=path))
        self.check_refused('output', path, self.compile(output=out, manifest=path))
        self.check_refused('interface', path, self.compile(output=out, interface=path))

    def test_the_files_of_the_java_compiler(self):
        out = os.path.join(self.tmp, 'out.lcb')
        check = os.path.join(self.tmp, 'check.txt')
        run = self.compile_java(out, check)
        self.assertEqual((run.returncode, run.stderr), (0, ''))
        for path, end in ((out, 'end module'), (check, 'end package')):
            with open(path) as f:
                self.assertTrue(f.read().rstrip().endswith(end))
        for path in [os.path.join(self.tmp, 'none', 'file')] + (
                ['/dev/full'] if os.path.exists('/dev/full') else []):
            self.check_refused('output', path, self.compile_java(path, check))
            self.check_refused('output', path, self.compile_java(out, path))


if __name__ == '__main__':
    unittest.main()
