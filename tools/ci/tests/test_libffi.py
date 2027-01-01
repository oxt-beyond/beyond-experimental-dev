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

"""The libffi of thirdparty/libffi makes the calls that a C compiler makes,
with no build of the engine.

  python3 -m unittest discover -s tools/ci/tests

LiveCode Builder's foreign handlers call the functions of other libraries
with it, and it makes the callbacks that such functions are given
(libscript/src/script-execute.cpp, libfoundation/src/foundation-handler-ffi.cpp).

The library is built from what libffi.gyp has for this machine, on Windows
with Microsoft's compiler and assembler for 64-bit and 32-bit programs, on a
Mac with Apple's for both processors when the machine runs both, and then
calls functions with random types and values (thirdparty/ffi_calls.py here).

The checks of the sources run everywhere. thirdparty/libffi/ORIGIN says where
they come from, and

  python3 tools/ci/tests/test_libffi.py --write-asm

makes the two assembly files of the Windows build again after an update.
"""

import ast
import concurrent.futures
import os
import platform
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
LIBFFI = os.path.join(REPO, 'thirdparty', 'libffi')
CALLS = os.path.join(HERE, 'thirdparty', 'ffi_calls.py')
CONVENTIONS_C = os.path.join(HERE, 'thirdparty', 'ffi_conventions.c')

SEEDS = range(1, 5)
FUNCTIONS = 250     # for each seed, and a fifth more with "..."

# What the build is for: (gyp's toolset_os, gyp's toolset_arch)
PLATFORMS = [('linux', 'x86_64'), ('linux', 'x86'), ('linux', 'arm64'), ('linux', 'armv7'),
             ('linux', 'armv6hf'),
             ('android', 'x86_64'), ('android', 'x86'), ('android', 'arm64'), ('android', 'armv7'),
             ('mac', 'x86_64'), ('mac', 'arm64'), ('win', 'x64'), ('win', 'x86'),
             ('emscripten', 'js')]

# The assembly files of the Windows build: the file of the release that each
# is made from, and what the C preprocessor is told. (Microsoft's assembler
# has no such preprocessor, and MSBuild gives it the file as it is.)
WINDOWS_ASSEMBLY = {
    'win64.asm': ('win64_intel.S', ['_MSC_VER=1944', '_WIN32=1', '_WIN64=1', '_M_X64=100']),
    'win32.asm': ('sysv_intel.S', ['_MSC_VER=1944', '_WIN32=1', '_M_IX86=600']),
}
WINDOWS_ASSEMBLY_HEAD = '''\
; libffi 3.8.3's {}, for Microsoft's assembler: what the C
; preprocessor makes of it (see ../../ORIGIN, "The Windows assembly").
; Its copyright and licence are in that file. Do not edit this one.

'''

# What the configure of libffi 3.8.3 found on Linux, for each processor: the
# names in its fficonfig.h that the sources here ask about. The macros are
# those by which the compiler says which processor it is.
CONFIGURED_ALWAYS = {'EH_FRAME_FLAGS', 'FFI_EXEC_STATIC_TRAMP', 'HAVE_ALLOCA_H',
                     'HAVE_HIDDEN_VISIBILITY_ATTRIBUTE', 'HAVE_MEMCPY', 'HAVE_MEMFD_CREATE',
                     'HAVE_MKOSTEMP', 'HAVE_RO_EH_FRAME', 'STDC_HEADERS'}
CONFIGURED = {
    'x86_64': (['__x86_64__', '__SIZEOF_LONG_DOUBLE__=16', '__SIZEOF_INT128__=16'],
               {'HAVE_AS_CFI_PSEUDO_OP', 'HAVE_AS_X86_64_UNWIND_SECTION_TYPE', 'HAVE_AS_X86_PCREL',
                'HAVE_INT128', 'HAVE_LONG_DOUBLE'}),
    'x86': (['__i386__', '__SIZEOF_LONG_DOUBLE__=12'],
            {'HAVE_AS_CFI_PSEUDO_OP', 'HAVE_AS_X86_PCREL', 'HAVE_LONG_DOUBLE'}),
    'arm64': (['__aarch64__', '__SIZEOF_LONG_DOUBLE__=16', '__SIZEOF_INT128__=16'],
              {'HAVE_AS_CFI_PSEUDO_OP', 'HAVE_INT128', 'HAVE_LONG_DOUBLE'}),
    'armv7': (['__arm__', '__SIZEOF_LONG_DOUBLE__=8'], set()),
}


# The calling conventions of 32-bit Windows, which a foreign handler names in
# its binding ("c:lib>function!pascal"): the registers that take the first
# arguments of at most 32 bits that are no structure and no float; whether the
# last argument is on top of the stack, not the first; and whether the function
# takes them from the stack, not its caller.
CONVENTIONS = {
    'sysv': ([], False, False),
    'stdcall': ([], False, True),
    'thiscall': (['ecx'], False, True),
    'fastcall': (['ecx', 'edx'], False, True),
    'cdecl': ([], False, False),
    'pascal': ([], True, True),
    'register': (['eax', 'edx', 'ecx'], True, True),
}


def places(convention, answer, arguments):
    """Where the arguments of a call are, {name: [the place of each word]}, and
    how many bytes the function takes from the stack. A place is a register or
    the number of a word of the stack, whose top is 0. "R" is the pointer to
    the place for a structure that is too large for registers: it is the first
    argument, or the last where that is on top of the stack."""
    registers, last_on_top, taken = CONVENTIONS[convention]
    registers = list(registers)
    given = [('a%d' % i, a) for i, a in enumerate(arguments)]
    in_memory = answer in ('{3}', '{16}', '{20}')
    if in_memory:
        given.insert(len(given) if last_on_top else 0, ('R', 'ptr'))
    found, on_stack = {}, []
    for name, a in given:
        size = {'i64': 8, 'double': 8}.get(a) or (int(a[1:-1]) if a[0] == '{' else 4)
        if size <= 4 and a[0] != '{' and a != 'float' and registers:
            found[name] = [registers.pop(0)]
        else:
            on_stack.append((name, (size + 3) // 4))
    top = 0
    for name, words in reversed(on_stack) if last_on_top else on_stack:
        found[name] = list(range(top, top + words))
        top += words
    return found, 4 * top if taken else 4 if convention == 'sysv' and in_memory else 0


def read(*path):
    with open(os.path.join(*path), encoding='utf-8') as f:
        return f.read()


def sources(toolset_os, toolset_arch):
    """What libffi.gyp has for a platform, from its own conditions (Python
    expressions, as gyp reads them)."""
    target = ast.literal_eval(read(LIBFFI, 'libffi.gyp'))['targets'][0]
    found = list(target['sources'])
    for condition, then in target['conditions']:
        if eval(condition, {'__builtins__': {}}, {'toolset_os': toolset_os, 'toolset_arch': toolset_arch}):
            found += then['sources']
    return found


def preprocessor():
    for name in ('cc', 'gcc', 'clang'):
        if shutil.which(name):
            return [shutil.which(name), '-E', '-undef']
    return None


def windows_assembly(name):
    """<name> as it is made from the release's file."""
    source, macros = WINDOWS_ASSEMBLY[name]
    text = subprocess.run(preprocessor() + ['-P', '-x', 'assembler-with-cpp']
                          + ['-D' + m for m in macros]
                          + ['-I' + os.path.join(LIBFFI, 'include'), os.path.join(LIBFFI, 'src', 'x86', source)],
                          stdout=subprocess.PIPE, check=True).stdout.decode('ascii')
    lines = [line.rstrip() for line in text.splitlines()]
    return WINDOWS_ASSEMBLY_HEAD.format(source) + '\n'.join(line for line in lines if line) + '\n'


def instructions(text):
    """An assembly file without its comments and spaces: compilers put
    different ones where a macro was."""
    lines = [re.sub(r'\s+', '', line.split(';')[0]) for line in text.splitlines()]
    return [line for line in lines if line]


class Sources(unittest.TestCase):
    """What the copy of libffi is, and how it is built."""

    def test_the_version_is_the_origin_files(self):
        version, = re.findall(r'#define FFI_VERSION_STRING "([^"]+)"', read(LIBFFI, 'include', 'ffi.h'))
        self.assertTrue(read(LIBFFI, 'ORIGIN').startswith('Files in this folder are based on libffi %s\n' % version))
        self.assertRegex(re.search(r'^\| libffi .*', read(REPO, 'THIRD-PARTY-NOTICES.md'), re.M).group(0),
                         r'^\| libffi \| %s, ' % re.escape(version))
        for name in WINDOWS_ASSEMBLY:
            self.assertTrue(read(LIBFFI, 'src', 'x86', name).startswith("; libffi %s's " % version), name)

    def test_what_is_ours_is_in_the_patch(self):
        """include/ffi.h is the release's ffi.h.in with changes, and
        src/x86/ffi.c has some too, each marked where it is made; the patch
        has them for the next update."""
        changed = {}
        for line in read(LIBFFI, 'oxt-beyond.patch').split('\n'):
            if line.startswith('+++ '):
                added = changed.setdefault(line.split()[1], [])
            elif line.startswith('+'):
                added.append(line[1:])
        self.assertEqual(sorted(changed), ['include/ffi.h', 'src/x86/ffi.c'])
        for name, added in changed.items():
            lines = read(LIBFFI, name).split('\n')
            self.assertGreater(len(added), 50, name)
            for line in added:
                self.assertIn(line, lines, name)
            self.assertEqual(sum('OXT-Beyond' in line for line in added),
                             sum('OXT-Beyond' in line for line in lines), name)
        header = read(LIBFFI, 'include', 'ffi.h').split('\n')
        # no other file of the release is changed
        for folder, _, names in os.walk(os.path.join(LIBFFI, 'src')):
            for name in names:
                path = os.path.relpath(os.path.join(folder, name), LIBFFI).replace(os.sep, '/')
                if path not in changed:
                    self.assertNotIn('OXT-Beyond', read(folder, name), name)
        # and nothing that configure fills in is left as it was
        self.assertEqual(re.findall(r'^(?!.*OXT-Beyond).*@\w+@', '\n'.join(header), re.M), [])

    def test_the_conventions_have_the_engines_numbers(self):
        """The engine gives libffi the number of the name that a binding has
        in its own list (32-bit Windows only)."""
        text = read(REPO, 'libscript', 'src', 'script-instance.cpp')
        names = re.search(r's_callconvs\[\] =\s*\{(.*?)nil', text, re.S).group(1)
        names = re.findall(r'"(\w+)"', names)
        self.assertEqual(sorted(names[1:]), sorted(CONVENTIONS))
        text = read(LIBFFI, 'src', 'x86', 'ffitarget.h')
        numbers = re.search(r'defined\(X86_WIN32\)\n  FFI_FIRST_ABI(.*?)#else', text, re.S).group(1)
        numbers = dict(re.findall(r'FFI_(\w+)\s*= (\w+)', numbers))
        self.assertEqual({'cdecl' if name == 'MS_CDECL' else name.lower(): int(number)
                          for name, number in numbers.items() if number.isdigit()},
                         {name: names.index(name) for name in names[1:]})
        self.assertEqual(numbers['DEFAULT_ABI'], 'FFI_MS_CDECL')

    def test_every_source_is_built_somewhere(self):
        built = set()
        for toolset_os, toolset_arch in PLATFORMS:
            listed = sources(toolset_os, toolset_arch)
            for name in listed:
                self.assertTrue(os.path.isfile(os.path.join(LIBFFI, *name.split('/'))), name)
            # each processor has the C half and the assembly half of a call,
            # the web neither (libfoundation/src/foundation-ffi-js.cpp)
            of_processor = [n for n in listed if n.count('/') == 2]
            self.assertEqual(bool(of_processor), toolset_os != 'emscripten', (toolset_os, toolset_arch))
            if of_processor:
                self.assertEqual({os.path.splitext(n)[1] for n in of_processor},
                                 {'.c', '.asm' if toolset_os == 'win' else '.S'})
            built.update(listed)
        there = set()
        for folder in ('src', 'include'):
            for path, _, names in os.walk(os.path.join(LIBFFI, folder)):
                there.update(os.path.relpath(os.path.join(path, n), LIBFFI).replace(os.sep, '/') for n in names)
        # (the headers of a processor and dlmalloc.c are included by the
        # files that are built, and the .asm files are made from the other two)
        self.assertEqual({n for n in there - built if not n.endswith('.h')},
                         {'src/dlmalloc.c', 'src/x86/win64_intel.S', 'src/x86/sysv_intel.S'})

    def test_there_is_one_set_of_headers(self):
        """The build of libffi and the build of the engine (which has it from
        a download) read the same."""
        target = ast.literal_eval(read(LIBFFI, 'libffi.gyp'))['targets'][0]
        self.assertEqual(target['include_dirs'], ['include'])
        self.assertEqual(target['direct_dependent_settings'], {'include_dirs': ['include']})
        prebuilt, = [t for t in ast.literal_eval(read(REPO, 'prebuilt', 'thirdparty.gyp'))['targets']
                     if t['target_name'] == 'thirdparty_prebuilt_ffi']
        self.assertEqual(prebuilt['direct_dependent_settings'], {'include_dirs': ['../thirdparty/libffi/include']})
        self.assertEqual([path for path, _, names in os.walk(LIBFFI) if 'ffi.h' in names],
                         [os.path.join(LIBFFI, 'include')])

    @unittest.skipUnless(preprocessor(), 'no C preprocessor here')
    def test_the_windows_assembly_is_the_releases(self):
        for name in WINDOWS_ASSEMBLY:
            made = windows_assembly(name)
            self.assertEqual(instructions(read(LIBFFI, 'src', 'x86', name)), instructions(made), name)
            self.assertGreater(len(instructions(made)), 100)

    @unittest.skipUnless(preprocessor(), 'no C preprocessor here')
    def test_the_configuration_is_what_configure_finds(self):
        """include/fficonfig.h says for Linux what libffi's own configure
        wrote there, but that the calls with packed arguments are left out."""
        path = os.path.join(LIBFFI, 'include', 'fficonfig.h')
        for processor, (macros, more) in CONFIGURED.items():
            macros = macros + ['__linux__', '__ELF__', '__SIZEOF_DOUBLE__=8']
            text = subprocess.run(preprocessor() + ['-dM', path] + ['-D' + m for m in macros],
                                  stdout=subprocess.PIPE, check=True).stdout.decode()
            names = set(re.findall(r'^#define (\w+)', text, re.M)) - {m.split('=')[0] for m in macros}
            names = {n for n in names if not n.startswith('_')} - {'OXT_BEYOND_FFICONFIG_H', 'FFI_HIDDEN'}
            self.assertEqual(names, CONFIGURED_ALWAYS | more | {'FFI_NO_RAW_API'}, processor)


# ---------------------------------------------------------------------------
# The library, built for this machine


class Unix:
    """A C compiler that takes gcc's options."""

    def __init__(self, toolset_os, toolset_arch, command):
        self.toolset_os, self.toolset_arch, self.command = toolset_os, toolset_arch, command
        self.conventions = []

    def compile(self, source, output):
        subprocess.run(self.command + ['-w', '-O1', '-c', '-I' + os.path.join(LIBFFI, 'include'), source,
                                       '-o', output + '.o'], check=True)
        return output + '.o'

    def link(self, objects, output):
        subprocess.run(self.command + objects + ['-o', output, '-lpthread'], check=True)
        return output


class VisualStudio:
    """Microsoft's compiler and assembler, for 64-bit or 32-bit programs."""

    def __init__(self, toolset_arch, environment):
        self.toolset_os, self.toolset_arch, self.environment = 'win', toolset_arch, environment
        # (libffi's numbers for them; only 32-bit programs have them)
        self.conventions = ['win32'] if toolset_arch == 'x86' else []

    def run(self, command):
        # (the program is looked for on the PATH of this environment)
        program = shutil.which(command[0], path=self.environment['PATH'])
        done = subprocess.run([program] + command[1:], env=self.environment, stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT)
        if done.returncode != 0:
            raise AssertionError('%s\n%s' % (' '.join(command), done.stdout.decode(errors='replace')))

    def compile(self, source, output):
        if source.endswith('.asm'):
            self.run(['ml64' if self.toolset_arch == 'x64' else 'ml', '/nologo', '/W0', '/c',
                      '/Fo' + output + '.obj', source])
        else:
            self.run(['cl', '/nologo', '/w', '/O2', '/MT', '/c', '/I' + os.path.join(LIBFFI, 'include'),
                      '/Fo' + output + '.obj', source])
        return output + '.obj'

    def link(self, objects, output):
        self.run(['link', '/nologo', '/OUT:' + output + '.exe'] + objects)
        return output + '.exe'


def visual_studio(toolset_arch):
    """The environment that Visual Studio's own script sets up, or None."""
    vswhere = os.path.join(os.environ.get('ProgramFiles(x86)', ''), 'Microsoft Visual Studio', 'Installer',
                           'vswhere.exe')
    if not os.path.isfile(vswhere):
        return None
    folder = subprocess.run([vswhere, '-latest', '-products', '*', '-requires',
                             'Microsoft.VisualStudio.Component.VC.Tools.x86.x64', '-property', 'installationPath'],
                            stdout=subprocess.PIPE).stdout.decode(errors='replace').strip()
    script = os.path.join(folder, 'VC', 'Auxiliary', 'Build', 'vcvarsall.bat')
    if not folder or not os.path.isfile(script):
        return None
    done = subprocess.run('cmd /d /s /c ""%s" %s >nul && set"' % (script, 'x64' if toolset_arch == 'x64' else 'x64_x86'),
                          stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    environment = dict(line.split('=', 1) for line in done.stdout.decode(errors='replace').splitlines()
                       if '=' in line[1:])
    # (Windows' names have no case of their own; the rest of this file asks for PATH)
    environment = {name.upper(): value for name, value in environment.items()}
    return environment if done.returncode == 0 and shutil.which('cl', path=environment.get('PATH')) else None


def works(command, *arguments):
    try:
        return subprocess.run(command + list(arguments), stdout=subprocess.DEVNULL,
                              stderr=subprocess.DEVNULL).returncode == 0
    except OSError:
        return False


def toolchains():
    """How to build for each kind of program that this machine runs."""
    found = []
    if sys.platform == 'win32':
        for arch in ('x64', 'x86'):
            environment = visual_studio(arch)
            if environment:
                found.append(VisualStudio(arch, environment))
        return found
    compiler = shutil.which('cc') or shutil.which('gcc') or shutil.which('clang')
    machine = {'aarch64': 'arm64', 'i686': 'x86', 'armv7l': 'armv7'}.get(platform.machine(), platform.machine())
    if not compiler:
        return found
    if sys.platform == 'darwin':
        for arch in ('arm64', 'x86_64'):
            if arch == machine or works(['/usr/bin/arch', '-' + arch, '/usr/bin/true']):
                found.append(Unix('mac', arch, [compiler, '-arch', arch]))
    elif sys.platform.startswith('linux') and ('linux', machine) in PLATFORMS:
        found.append(Unix('linux', machine, [compiler]))
        if machine == 'x86_64':
            # (32-bit programs too, where the compiler has what they need)
            with tempfile.TemporaryDirectory() as work:
                with open(os.path.join(work, 'probe.c'), 'w') as f:
                    f.write('#include <stdio.h>\nint main(void) { return printf("") != 0; }\n')
                program = os.path.join(work, 'probe')
                if works([compiler, '-m32', program + '.c', '-o', program]) and works([program]):
                    found.append(Unix('linux', 'x86', [compiler, '-m32']))
    return found


class Compiled(unittest.TestCase):
    """The library, built as libffi.gyp says, against the C compiler."""

    @classmethod
    def setUpClass(cls):
        cls.toolchains = toolchains()
        if not cls.toolchains:
            raise unittest.SkipTest('no C compiler here')
        cls.work = tempfile.mkdtemp()
        cls.addClassCleanup(shutil.rmtree, cls.work, ignore_errors=True)
        cls.pool = concurrent.futures.ThreadPoolExecutor(os.cpu_count() or 1)
        cls.addClassCleanup(cls.pool.shutdown)
        cls.libraries = {}
        for chain in cls.toolchains:
            names = [n for n in sources(chain.toolset_os, chain.toolset_arch) if not n.endswith('.h')]
            folder = os.path.join(cls.work, chain.toolset_arch)
            os.mkdir(folder)
            cls.libraries[chain] = list(cls.pool.map(
                lambda n, c=chain, f=folder: c.compile(os.path.join(LIBFFI, *n.split('/')),
                                                       os.path.join(f, re.sub(r'\W', '_', n))), names))

    def answer(self, chain, seed, count, name, change=lambda text: text, options=()):
        """(what the program for the seed says, its exit status)"""
        text = subprocess.run([sys.executable, CALLS, str(seed), str(count)] + chain.conventions + list(options),
                              stdout=subprocess.PIPE, check=True).stdout.decode()
        path = os.path.join(self.work, chain.toolset_arch, '%s_%d' % (name, seed))
        with open(path + '.c', 'w') as f:
            f.write(change(text))
        return self.run_program(chain, path + '.c', path)

    def run_program(self, chain, source, path):
        """(what the program says, its exit status)"""
        program = chain.link([chain.compile(source, path)] + self.libraries[chain], path)
        done = subprocess.run([program], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        return done.stdout.decode(errors='replace').replace('\r\n', '\n').split('\n'), done.returncode

    def test_every_argument_and_answer_arrives(self):
        for chain in self.toolchains:
            with self.subTest(os=chain.toolset_os, arch=chain.toolset_arch):
                runs = self.pool.map(lambda seed, c=chain: self.answer(c, seed, FUNCTIONS, 'calls'), SEEDS)
                for seed, (lines, status) in zip(SEEDS, runs):
                    self.assertEqual((lines[-20:], status),
                                     (['%d functions, 0 mistakes' % (FUNCTIONS * 6 // 5), ''], 0), 'seed %d' % seed)

    def test_the_program_sees_a_mistake(self):
        """Told that every float is a whole number, libffi puts them where the
        function does not look, and the program says so. (Only numbers and
        pointers: a structure can be passed as its address, and one that is
        looked for in the wrong place would end the program.)"""
        for chain in self.toolchains:
            with self.subTest(os=chain.toolset_os, arch=chain.toolset_arch):
                lines, status = self.answer(chain, 1, 60, 'mistakes',
                                            lambda text: text.replace('&ffi_type_float', '&ffi_type_sint32'),
                                            ['scalars'])
                self.assertNotEqual(status, 0)
                self.assertRegex('\n'.join(lines), r'(?m)^\d+\t(call|callback), (arguments|answer)\t.*\bfloat\b')

    def test_every_convention_of_32_bit_windows(self):
        """thirdparty/ffi_conventions.c says where the arguments of its calls
        and callbacks were; places() here, where they should be."""
        chains = [chain for chain in self.toolchains if chain.conventions]
        if not chains:
            self.skipTest('only 32-bit Windows has more than one convention')
        for chain in chains:
            path = os.path.join(self.work, chain.toolset_arch, 'conventions')
            lines, status = self.run_program(chain, CONVENTIONS_C, path)
            tried = dict.fromkeys(CONVENTIONS, 0)
            for line in lines[:-1]:
                self.assertEqual(line.count('|'), 4, line)
                declaration, registers, stack, callback, popped = line.split('|')
                convention, answer, arguments = re.fullmatch(r'(\w+) (\S+)\((.*)\)', declaration).groups()
                found, taken = places(convention, answer, arguments.split(',') if arguments else [])
                registers = dict(place.split('=') for place in registers.split(' '))
                stack = stack.split(' ')
                for name, where in found.items():
                    seen = [registers[place] if isinstance(place, str) else stack[place] for place in where]
                    self.assertEqual(seen, ['%s.%d' % (name, i) for i in range(len(where))]
                                     if len(where) > 1 else [name], line)
                self.assertEqual(dict(place.split('=') for place in callback.split(' ') if place),
                                 {name: '+'.join(place if isinstance(place, str) else 's%d' % place for place in where)
                                  for name, where in found.items()}, line)
                self.assertEqual(int(popped), taken, line)
                tried[convention] += 1
            # (CASES in the program)
            self.assertEqual((tried, status), (dict.fromkeys(CONVENTIONS, 400), 0), lines[-1])


def write_windows_assembly():
    for name in WINDOWS_ASSEMBLY:
        with open(os.path.join(LIBFFI, 'src', 'x86', name), 'w', encoding='ascii', newline='\n') as f:
            f.write(windows_assembly(name))


if __name__ == '__main__':
    if sys.argv[1:] == ['--write-asm']:
        write_windows_assembly()
    else:
        unittest.main()
