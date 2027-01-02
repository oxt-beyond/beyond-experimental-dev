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

"""The Linux build with GTK 3 beside the GTK 2 one (BUILDING.md, "The GTK 3
build"): what each of the two compiles and where it goes, the functions of
the system's libraries that the engine loads as it starts (engine/src/
linux.stubs, and linux-gtk3.stubs over it), the folders by which the IDE knows
a checkout, the libraries that a package's launcher looks for, and the names of
its files.

  python3 -m unittest discover -s tools/ci/tests

Two tests compile against GTK 3's headers (Debian's and Ubuntu's libgtk-3-dev)
and one against GTK 2's (libgtk2.0-dev, with those of the other libraries). They
are skipped without them, but not where OXT_REQUIRE_GTK3 or OXT_REQUIRE_GTK2 is
1, as in the jobs that build with them (.github/workflows/linux-gtk3.yml and
build-linux.yml).
"""

import ast
import contextlib
import hashlib
import io
import json
import os
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import unittest
import unittest.mock

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
STUB_MAKER = os.path.join(REPO, 'util', 'weak_stub_maker.pl')
STUBS = os.path.join(REPO, 'engine', 'src', 'linux.stubs')
GTK3_STUBS = os.path.join(REPO, 'engine', 'src', 'linux-gtk3.stubs')
sys.path.insert(0, os.path.join(REPO, 'tools', 'ci'))
sys.path.insert(0, os.path.join(REPO, 'tools', 'oxt'))
import check_linux_libraries  # noqa: E402
import gyp_compare  # noqa: E402
import package  # noqa: E402
import package_dist  # noqa: E402

# (gyp runs Unix shell commands for the Linux build)
UNIX = os.name == 'posix'


def read(*path):
    with open(os.path.join(REPO, *path), encoding='utf-8') as f:
        return f.read()


def modules(text):
    """{module: (its line's rest, {symbol: signature})} of a .stubs file."""
    found, current = {}, None
    for line in text.splitlines():
        if not line.strip() or line.lstrip().startswith('#'):
            continue
        if not line.startswith('\t'):
            name, _, rest = line.partition(' ')
            current = found.setdefault(name, (rest.strip(), {}))
            continue
        name, _, signature = line.strip().partition(':')
        if name in current[1]:
            raise AssertionError('%s is there twice' % name)
        current[1][name] = signature.strip()
    return found


def headers(test, packages, required, what, *asked):
    """(What pkg-config says of the packages, the compiler), or the test is
    skipped where their headers are not there."""
    config = shutil.which(os.environ.get('PKG_CONFIG', 'pkg-config'))
    compiler = shutil.which(os.environ.get('CXX', 'g++'))
    have = config and compiler and subprocess.run([config, '--exists'] + packages).returncode == 0
    if not have and os.environ.get(required) != '1':
        test.skipTest('needs a compiler and the headers of %s' % what)
    test.assertTrue(have, '%s is 1, but there are no headers of %s' % (required, what))
    said = subprocess.run([config] + list(asked) + packages, stdout=subprocess.PIPE, check=True,
                          universal_newlines=True).stdout
    return said.split(), compiler


def as_the_headers_say(test, symbols, includes, flags, compiler, *more):
    """Compares what the lines of a .stubs file ({symbol: signature}) say of
    each function with what the headers of this machine say of it, and looks
    that the library has it. Gives what the compiler wrote. One with a "?",
    which the engine does without where the library is older, is left out where
    the headers are older too."""
    wanted, optional = {}, set()
    for symbol, signature in symbols.items():
        if symbol.startswith('@ '):
            symbol, signature = symbol[2:], None    # (takes any number of arguments)
        elif symbol.startswith('? '):
            symbol = symbol[2:]    # (an older library may not have it)
            optional.add(symbol)
        wanted[symbol] = signature
    with tempfile.TemporaryDirectory() as work:
        while True:
            source = SIGNATURES % ('\n'.join('#include <%s>' % name for name in includes),
                                   '\n'.join('\tshow("%s", &%s);' % (name, name) for name in sorted(wanted)))
            with open(os.path.join(work, 'signatures.cpp'), 'w') as f:
                f.write(source)
            made = subprocess.run([compiler, '-std=c++17'] + list(more) + ['-o', 'signatures', 'signatures.cpp'] + flags,
                                  cwd=work, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True,
                                  env=dict(os.environ, LC_ALL='C'))
            unknown = set(re.findall(r"error: '(\w+)' was not declared|error: use of undeclared identifier '(\w+)'",
                                     made.stdout))
            unknown = {name for names in unknown for name in names if name} & optional & set(wanted)
            if made.returncode == 0 or not unknown:
                break
            for name in unknown:
                del wanted[name]
        test.assertEqual(made.returncode, 0, made.stdout[-6000:])
        said = subprocess.run([os.path.join(work, 'signatures')], stdout=subprocess.PIPE, check=True,
                              universal_newlines=True).stdout
    have = dict(line.split(': ', 1) for line in said.splitlines())
    wrong = ['%s: %s, and the header says %s' % (name, signature or 'any number of arguments', have[name])
             for name, signature in sorted(wanted.items()) if have[name] != (signature or '...')]
    test.assertEqual(wrong, [], '\n' + '\n'.join(wrong))
    return made.stdout


@unittest.skipUnless(shutil.which('perl'), 'needs perl')
class Overlay(unittest.TestCase):
    """weak_stub_maker.pl --overlay: one file of modules over another."""

    BASE = ('glib libglib.so.0\n\tg_free: (pointer) -> ()\n\n'
            'gtk libgtk-two.so.0\n\tgtk_init: (pointer, pointer) -> ()\n'
            '\tgtk_two_only: () -> (integer)\n')

    def make(self, base, *overlays):
        """(exit status, the C++ made, what was said)"""
        with tempfile.TemporaryDirectory() as work:
            args = []
            for i, text in enumerate((base,) + overlays):
                name = os.path.join(work, '%d.stubs' % i)
                with open(name, 'w', newline='\n') as f:
                    f.write(text)
                args += [name] if i == 0 else ['--overlay', name]
            made = os.path.join(work, 'made.cpp')
            done = subprocess.run(['perl', STUB_MAKER] + args[1:] + [args[0], made],
                                  stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            text = ''
            if os.path.exists(made):
                with open(made, encoding='utf-8') as f:
                    text = f.read()
            return done.returncode, text, done.stdout.decode('utf-8', 'replace')

    def test_a_module_goes_in_the_place_of_its_name(self):
        code, text, said = self.make(self.BASE, 'gtk libgtk-three.so.0\n\tgtk_init: (pointer, pointer) -> ()\n')
        self.assertEqual(code, 0, said)
        self.assertIn('libgtk-three.so.0', text)
        self.assertNotIn('libgtk-two.so.0', text)
        self.assertIn('gtk_init', text)
        self.assertNotIn('gtk_two_only', text)
        self.assertIn('g_free', text)

    def test_a_plus_adds_to_the_module(self):
        code, text, said = self.make(self.BASE, '+gtk\n\tgtk_added: () -> ()\n')
        self.assertEqual(code, 0, said)
        for name in ('libgtk-two.so.0', 'gtk_init', 'gtk_two_only', 'gtk_added'):
            self.assertIn(name, text)

    def test_a_plus_needs_a_module(self):
        code, _, said = self.make(self.BASE, '+gdk\n\tgdk_beep: () -> ()\n')
        self.assertNotEqual(code, 0)
        self.assertIn('No module "gdk" to add to', said)

    def test_a_new_module(self):
        code, text, said = self.make(self.BASE, 'gdk libgdk.so.0\n\tgdk_beep: () -> ()\n')
        self.assertEqual(code, 0, said)
        for name in ('libgdk.so.0', 'gdk_beep', 'gtk_two_only'):
            self.assertIn(name, text)

    def test_the_later_overlay_wins(self):
        code, text, said = self.make(self.BASE, 'gtk one.so\n\tgtk_a: () -> ()\n', 'gtk two.so\n\tgtk_b: () -> ()\n')
        self.assertEqual(code, 0, said)
        self.assertIn('two.so', text)
        self.assertIn('gtk_b', text)
        self.assertNotIn('one.so', text)
        self.assertNotIn('gtk_a', text)

    def test_an_overlay_that_is_not_there(self):
        with tempfile.TemporaryDirectory() as work:
            done = subprocess.run(['perl', STUB_MAKER, '--overlay', os.path.join(work, 'none.stubs'), STUBS,
                                   os.path.join(work, 'made.cpp')], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        self.assertNotEqual(done.returncode, 0)
        self.assertIn(b'Could not open overlay file', done.stdout)

    def test_the_engines_own(self):
        with open(STUBS, encoding='utf-8') as f:
            base = f.read()
        with open(GTK3_STUBS, encoding='utf-8') as f:
            overlay = f.read()
        code, both, said = self.make(base, overlay)
        self.assertEqual(code, 0, said)
        code, gtk2, said = self.make(base)
        self.assertEqual(code, 0, said)
        old, new = re.compile(r'lib(?:gtk|gdk)-x11-2\.0'), re.compile(r'lib(?:gtk|gdk)-3\.so\.0')
        self.assertTrue(old.search(gtk2))
        self.assertFalse(new.search(gtk2))
        self.assertTrue(new.search(both))
        self.assertFalse(old.search(both), 'a module of GTK 2 is left in the GTK 3 build')


class Gtk3Stubs(unittest.TestCase):
    """engine/src/linux-gtk3.stubs. When a library lacks one function of a
    module, the engine has none of that module, and does not start."""

    @classmethod
    def setUpClass(cls):
        cls.base = modules(read('engine', 'src', 'linux.stubs'))
        cls.over = modules(read('engine', 'src', 'linux-gtk3.stubs'))

    def test_what_is_added_was_not_there(self):
        for name, (rest, symbols) in self.over.items():
            if name.startswith('+'):
                self.assertEqual(rest, '', '%s: an addition names no library' % name)
                self.assertFalse(set(symbols) & set(self.base[name[1:]][1]), name)

    def test_every_module_of_gtk_2_has_one_of_gtk_3(self):
        for name, (library, _) in self.base.items():
            if re.search(r'lib(gtk|gdk)-x11-2\.0', library):
                self.assertRegex(self.over[name][0], r'^lib(gtk|gdk)-3\.so\.0$', name)

    def gtk3_flags(self, *asked):
        packages = ['gtk+-3.0', 'gtk+-unix-print-3.0', 'gdk-x11-3.0', 'gobject-2.0', 'cairo-xlib', 'x11']
        return headers(self, packages, 'OXT_REQUIRE_GTK3', 'GTK 3 (libgtk-3-dev)', *asked)

    def test_they_are_as_the_headers_say(self):
        """Each function is in GTK 3.20 (or older), and takes and gives what
        its line says: a compiler is asked, with the headers of this
        machine."""
        flags, compiler = self.gtk3_flags('--cflags', '--libs')
        symbols = {}
        for _, of_module in self.over.values():
            symbols.update(of_module)
        includes = ('gtk/gtk.h', 'gtk/gtkx.h', 'gtk/gtkunixprint.h', 'gdk/gdkx.h', 'cairo-xlib.h')
        # (the headers warn of a function newer than the version given as the
        # last allowed, and of the ones GTK 3 only keeps for programs like
        # this one)
        said = as_the_headers_say(self, symbols, includes, flags, compiler, '-Wdeprecated-declarations',
                                  '-DGDK_VERSION_MIN_REQUIRED=GDK_VERSION_3_0',
                                  '-DGDK_VERSION_MAX_ALLOWED=GDK_VERSION_3_20')
        newer = [line for line in said.splitlines() if 'Not available before' in line]
        self.assertEqual(newer, [], '\n'.join(newer))

    def test_a_cast_asks_for_no_function(self):
        """With the build's defines, GTK_WIDGET() and the like call nothing. A
        compiler is asked without optimization, where every GLib has them
        checked by functions that the stubs do not have; in an optimized
        build GLib 2.64 does so too and 2.80 does not, and the engine linked
        with the one and not with the other."""
        flags, compiler = self.gtk3_flags('--cflags')
        gypi = ast.literal_eval(read('engine', 'linux-gtk.gypi'))
        defines = gypi['conditions'][0][1]['target_defaults']['defines']
        with tempfile.TemporaryDirectory() as work:
            with open(os.path.join(work, 'casts.cpp'), 'w') as f:
                f.write(CASTS)
            subprocess.run([compiler, '-std=c++17', '-O0', '-c', 'casts.cpp'] + ['-D' + x for x in defines] + flags,
                           cwd=work, check=True)
            asked = subprocess.run(['nm', '-u', 'casts.o'], cwd=work, stdout=subprocess.PIPE, check=True,
                                   universal_newlines=True).stdout
        self.assertEqual([x for x in asked.split() if x.startswith(('gtk_', 'g_type_'))], [], asked)


class Gtk2Stubs(unittest.TestCase):
    """engine/src/linux.stubs. The engine calls a function of a library as the
    library's header declares it, and what it reaches is a stub that passes on
    what its line says (util/weak_stub_maker.pl). Where the line says something
    else, whole numbers in the place of fractions or half of a long one, that
    works only as long as the compiler makes nothing but a jump of the stub."""

    PACKAGES = ['gtk+-2.0', 'gtk+-unix-print-2.0', 'pangoxft', 'pangoft2', 'pangocairo', 'lcms2', 'xft', 'xinerama',
                'xv', 'xcursor', 'x11']
    HEADERS = ('X11/Xlib.h', 'X11/Xutil.h', 'X11/XKBlib.h', 'X11/extensions/Xinerama.h', 'X11/extensions/Xvlib.h',
               'X11/Xcursor/Xcursor.h', 'X11/Xft/Xft.h', 'pango/pangoxft.h', 'pango/pangofc-fontmap.h',
               'pango/pangoft2.h', 'pango/pangocairo.h', 'cairo-ft.h', 'lcms2.h', 'gtk/gtk.h', 'gtk/gtkunixprint.h',
               'gdk/gdkx.h', 'gio/gio.h')
    # (of GNOME 2. No system has had their headers for years, and the engine
    # does without them where they are not there)
    WITHOUT_HEADERS = ('gnome_vfs', 'libgnome')

    def test_they_are_as_the_headers_say(self):
        flags, compiler = headers(self, self.PACKAGES, 'OXT_REQUIRE_GTK2',
                                  'GTK 2 and the X libraries (the packages of build-linux.yml)', '--cflags', '--libs')
        stubs = modules(read('engine', 'src', 'linux.stubs'))
        symbols = {}
        for module, (_, of_module) in stubs.items():
            if module not in self.WITHOUT_HEADERS:
                symbols.update(of_module)
        self.assertGreater(len(symbols), 500)
        as_the_headers_say(self, symbols, self.HEADERS, flags, compiler, '-w')


@unittest.skipUnless(os.name != 'nt' and shutil.which('g++'), 'needs g++')
class OlderHeaders(unittest.TestCase):
    """A function that the headers of this machine are too old for"""

    def asked(self, **symbols):
        as_the_headers_say(self, {name.replace('q_', '? '): says for name, says in symbols.items()}, ('stdlib.h',), [],
                           'g++', '-w')

    def test_one_that_may_be_missing_is_left_out(self):
        self.asked(atoi='(pointer) -> (integer)', q_newer_than_this='(pointer) -> (pointer)')

    def test_one_that_may_be_missing_is_compared_where_it_is_there(self):
        with self.assertRaisesRegex(AssertionError, 'atol: .*the header says'):
            self.asked(q_atol='(pointer) -> (pointer)')

    def test_one_that_must_be_there_is_an_error(self):
        with self.assertRaisesRegex(AssertionError, 'newer_than_this'):
            self.asked(newer_than_this='(pointer) -> (pointer)')


# Casts that the engine has
CASTS = """
#include <gtk/gtk.h>
#include <gtk/gtkunixprint.h>
void *casts(void *p)
{
	return GTK_PRINT_UNIX_DIALOG(GTK_FILE_CHOOSER(GTK_DIALOG(GTK_CONTAINER(GTK_WINDOW(GTK_WIDGET(p))))));
}
"""


# A program that writes a line of a .stubs file for each function given to it
SIGNATURES = r"""
%s
#include <stdarg.h>
#include <stdio.h>
#include <type_traits>

template <class T, bool V = std::is_void<T>::value> struct Kind
{
	static const char *name()
	{
		// (a va_list is a struct on 64-bit ARM, larger than what goes in registers: its place is given)
		return std::is_pointer<T>::value || std::is_same<T, va_list>::value ? "pointer" : std::is_same<T, float>::value ? "float" :
			std::is_floating_point<T>::value ? "double" : !std::is_integral<T>::value && !std::is_enum<T>::value ? "struct" :
			sizeof(T) == 8 ? "intsize" : "integer";
	}
};
template <class T> struct Kind<T, true> { static const char *name() { return ""; } };

template <class R, class... A> void show(const char *p_name, R (*)(A...))
{
	const char *t_kinds[] = { Kind<A>::name()..., nullptr };
	printf("%%s: (", p_name);
	for (int i = 0; t_kinds[i] != nullptr; i++)
		printf("%%s%%s", i == 0 ? "" : ", ", t_kinds[i]);
	printf(") -> (%%s)\n", Kind<R>::name());
}
template <class R, class... A> void show(const char *p_name, R (*)(A..., ...))
{
	printf("%%s: ...\n", p_name);
}

int main(void)
{
%s
	return 0;
}
"""


# The engine's parts that use GTK, and the programs (and their C++ tests) that
# are made of them
KERNELS = ('kernel', 'kernel-language', 'kernel-development', 'kernel-standalone', 'kernel-installer')
PROGRAMS = ('development', 'standalone', 'installer', 'test-kernel-development', 'test-kernel-standalone',
            'test-kernel-installer')
# (a program without windows, which links nothing of GTK)
LANGUAGE_TESTS = ('test-kernel-language',)


@unittest.skipUnless(UNIX, 'gyp runs Unix shell commands for the Linux build')
class TheProjects(unittest.TestCase):
    """The makefiles of both builds, as config.py has them made."""

    PLATFORMS = {2: 'linux-x86_64', 3: 'linux-x86_64-gtk3'}

    @classmethod
    def setUpClass(cls):
        cls.work = tempfile.mkdtemp()
        cls.addClassCleanup(shutil.rmtree, cls.work)
        cls.made = {}
        for gtk, platform in cls.PLATFORMS.items():
            out = os.path.join(cls.work, platform)
            env = dict(gyp_compare.platform_env(platform, 0), PYTHONDONTWRITEBYTECODE='1')
            env.setdefault('JAVA_SDK', '/opt/java')
            done = subprocess.run([sys.executable, 'config.py', '--platform', platform, '--generator-output', out],
                                  cwd=REPO, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            if done.returncode:
                raise AssertionError('config.py failed for %s:\n%s' % (
                    platform, done.stdout.decode('utf-8', 'replace')[-4000:]))
            cls.made[gtk] = {}
            for folder, _, names in os.walk(out):
                for name in names:
                    path = os.path.join(folder, name)
                    with open(path, encoding='utf-8', errors='replace') as f:
                        # (the folder of the clone can be named after GTK 3 itself)
                        cls.made[gtk][os.path.relpath(path, out)] = f.read().replace(platform + '-bin', 'BIN') \
                            .replace(os.path.relpath(out, REPO), 'OUT').replace(out, 'OUT') \
                            .replace(os.path.relpath(REPO, out), 'REPO').replace(REPO, 'REPO')

    def target(self, gtk, name):
        return self.made[gtk][os.path.join('engine', name + '.target.mk')]

    def test_the_default_is_gtk_2_and_knows_nothing_of_3(self):
        for name, text in self.made[2].items():
            self.assertNotRegex(text, r'(?i)gtk-?3', name)
        self.assertIn('lnxgtkthemedrawing.o', self.target(2, 'kernel'))
        for name in PROGRAMS:
            self.assertIn('/linux.stubs.o', self.target(2, name), name)

    def test_the_engines_with_windows_are_built_for_gtk_3(self):
        for name in KERNELS + tuple(n for n in PROGRAMS if n.startswith('test-')):
            self.assertIn('-D_LINUX_GTK3', self.target(3, name), name)
            self.assertIn('-DG_DISABLE_CAST_CHECKS', self.target(3, name), name)
        self.assertIn('lnxgtk3themedrawing.o', self.target(3, 'kernel'))
        self.assertNotIn('lnxgtkthemedrawing.o', self.target(3, 'kernel'))
        for name in PROGRAMS:
            self.assertIn('/linux-gtk3.stubs.o', self.target(3, name), name)
            self.assertNotIn('/linux.stubs.o', self.target(3, name), name)

    def test_only_they_differ(self):
        # (so the server engine, which has no windows, the externals and the
        # extensions are the same in both builds)
        self.assertEqual(sorted(self.made[2]), sorted(self.made[3]))
        differ = set(name for name, text in self.made[2].items() if text != self.made[3][name])
        # (the Makefile has config.py's own arguments, to run it again)
        self.assertEqual(differ, set(os.path.join('engine', name + '.target.mk')
                                     for name in KERNELS + PROGRAMS + LANGUAGE_TESTS + ('create_linux_stubs',))
                         | {'Makefile'})
        self.assertEqual(self.made[2]['Makefile'], self.made[3]['Makefile'].replace(' "-Dlinux_gtk=3"', ''))

    def test_each_has_a_folder_of_its_own(self):
        for gtk, made in self.made.items():
            self.assertIn('BIN', made['binzip-copy.target.mk'])
            for name, text in made.items():
                self.assertNotRegex(text, r'linux-x86_64[\w-]*-bin', name)


class TheSharedDrawing(unittest.TestCase):
    """What the code that every platform draws with does for GTK 3 alone"""

    def test_only_gtk_fills_a_field_up_to_its_frame(self):
        # The themes of Windows and macOS say that they have this type of
        # widget too, and would draw it: a field with its frame
        asked = 'OXTThemeGetCurrent()->iswidgetsupported(WTHEME_TYPE_TEXTFIELD_FILL)'
        found = []
        for name in sorted(os.listdir(os.path.join(REPO, 'engine', 'src'))):
            if not name.endswith(('.cpp', '.mm')):
                continue
            before = read('engine', 'src', name).split(asked)[:-1]
            for text in before:
                self.assertIn('IsNativeGTK()', text[text.rindex('if ('):], name)
                found.append(name)
        self.assertEqual(found, ['buttondraw.cpp', 'fieldtext-painting.cpp', 'fieldtext-painting.cpp'])


class TheFolders(unittest.TestCase):
    """An engine that is in a folder of a build knows its checkout by the
    folder's name, and runs the checkout's IDE."""

    NAMES = ('build-linux-%s-gtk3', 'linux-%s-gtk3-bin')

    def test_config_knows_the_platforms(self):
        text = read('config.py')
        for arch in ('x86_64', 'arm64'):
            self.assertIn("'linux-%s-gtk3'" % arch, text)

    def test_the_packager_warns_of_them(self):
        for platform, arch in (('linux-x86_64', 'x86_64'), ('linux-arm64', 'arm64')):
            for name in self.NAMES:
                name %= arch
                self.assertEqual(package.repository_mode_trap('/home/me/%s/program' % name,
                                                              package.PLATFORMS[platform]), name)
        self.assertIsNone(package.repository_mode_trap('/home/me/linux-gtk3/program',
                                                       package.PLATFORMS['linux-x86_64']))

    def test_the_ide_looks_for_them(self):
        for path in (('ide', 'Toolset', 'home.livecodescript'),
                     ('engine', 'src', 'environment', 'stackbehavior.livecodescript')):
            text = read(*path)
            self.assertIn('put tBuildDir & "-gtk3" into tGtk3BuildDir', text)
            self.assertIn('put tPlatform & "-" & tProcessor & "-gtk3-bin" into tGtk3PackageDir', text)
            for name in ('tBuildDir', 'tPackageDir', 'tGtk3BuildDir', 'tGtk3PackageDir'):
                self.assertRegex(text, r'if %s is among the items of \w+ then\s+'
                                       r'put item 1 to \(itemOffset\(%s, ?\w+\) ?- ?1\) of' % (name, name), path)

    @unittest.skipUnless(sys.platform.startswith('linux') and shutil.which('sh'), 'the launcher is for Linux')
    def test_the_launcher_warns_of_them(self):
        def said(folder):
            root = os.path.join(work, folder, 'program')
            os.makedirs(root)
            shutil.copy(os.path.join(REPO, 'Installer', 'linux', 'oxt-beyond'), root)
            with open(os.path.join(root, 'OXT-Beyond'), 'w', newline='\n') as f:
                f.write('#!/bin/sh\necho the engine runs\n')
            os.chmod(os.path.join(root, 'OXT-Beyond'), 0o755)
            done = subprocess.run(['sh', os.path.join(root, 'oxt-beyond')], stdout=subprocess.PIPE,
                                  stderr=subprocess.STDOUT, env=dict(os.environ, OXT_BEYOND_SKIP_LIBRARY_CHECK='1'))
            self.assertIn(b'the engine runs', done.stdout)
            return b'repository mode' in done.stdout

        work = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, work)
        for arch in ('x86_64', 'arm64'):
            for name in self.NAMES + ('build-linux-%s', 'linux-%s-bin'):
                self.assertTrue(said(name % arch), name % arch)
        self.assertFalse(said('linux-gtk3'))


class ThePackage(unittest.TestCase):
    """The launcher of a package looks for the libraries of
    linux/libraries.txt before it starts the engine. The GTK 3 build is for
    systems without GTK 2, so its list must not have it."""

    def setUp(self):
        self.work = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.work)
        self.list = read('Installer', 'linux', 'libraries.txt')

    def file(self, name, data):
        path = os.path.join(self.work, name)
        with open(path, 'wb') as f:
            f.write(data)
        return path

    def libraries(self, text):
        libs, problems = check_linux_libraries.read_list(self.file('list.txt', text.encode('utf-8')))
        self.assertEqual(problems, [])
        return libs

    def packaged(self, engine):
        """linux/libraries.txt of a package with this engine."""
        self.file('LiveCode-Community', engine)
        planner = package.Planner(package.PLATFORMS['linux-x86_64'], self.work)
        package.plan_linux_desktop(planner, REPO)
        self.assertEqual(planner.problems, [])
        return next(item for item in planner.items if item.target == 'linux/libraries.txt').data.decode('utf-8')

    def test_an_engine_names_the_gtk_it_is_for(self):
        for gtk, name in ((2, b'libgtk-x11-2.0.so.0'), (3, b'libgtk-3.so.0')):
            self.assertEqual(package.linux_engine_gtk(self.file('engine', b'\x7fELF' + name + b'\0')), gtk)

    def test_the_gtk_2_build_has_the_list_as_it_is(self):
        self.assertEqual(self.packaged(b'\x7fELF libgtk-x11-2.0.so.0'), self.list.replace('\r\n', '\n'))

    def test_the_gtk_3_build_has_gtk_3_in_the_place_of_2(self):
        text = self.packaged(b'\x7fELF libgtk-3.so.0')
        for gone in ('libgtk2', 'x11-2.0', 'GTK 2'):
            self.assertIn(gone, self.list)
            self.assertNotIn(gone, text)
        old, new = self.libraries(self.list), self.libraries(text)
        self.assertEqual([package.GTK3_LIBRARIES.get(name, (name,))[0] for name in old], list(new))
        for name in ('libgdk-3.so.0', 'libgtk-3.so.0'):
            self.assertEqual(new[name], ('gui', 'libgtk-3-0', 'gtk3'))
        self.assertEqual(dict((name, new[name]) for name in new if name in old),
                         dict((name, old[name]) for name in old if name not in package.GTK3_LIBRARIES))

    def test_the_check_of_a_package_knows_which_gtk_its_engine_loads(self):
        two = self.libraries(self.list)
        three = self.libraries(package.gtk3_library_list(self.list))
        self.assertEqual(check_linux_libraries.check_dlopen(REPO, two), [])
        self.assertEqual(check_linux_libraries.check_dlopen(REPO, three, 3), [])
        wrong = '\n'.join(check_linux_libraries.check_dlopen(REPO, two, 3))
        self.assertIn('the engine loads libgdk-3.so.0', wrong)
        wrong = '\n'.join(check_linux_libraries.check_dlopen(REPO, three, 2))
        self.assertIn('the engine loads libgdk-x11-2.0.so.0', wrong)


class TheNames(unittest.TestCase):
    """A release has both Linux packages, and somebody may have both of them
    in one folder: the names say which is which, and the program folders do
    not go over each other. The names of the GTK 2 one are what they always
    were."""

    VERSION = '9.8.7-experimental.6'
    ROOT = 'OXT-Beyond-' + VERSION
    ENGINES = {2: b'\x7fELF libgtk-x11-2.0.so.0', 3: b'\x7fELF libgtk-3.so.0'}

    def test_the_program_folder(self):
        for gtk, name in ((2, self.ROOT), (3, self.ROOT + '-gtk3')):
            self.assertEqual(package.package_root(self.VERSION, gtk), name)
            self.assertEqual(package.read_package_root(name), (self.VERSION, gtk))
        self.assertEqual(package.package_root('1.2.3', None), 'OXT-Beyond-1.2.3')    # (not a Linux one)
        self.assertEqual(package.read_package_root('OXT-Beyond-1.2.3-gtk3'), ('1.2.3', 3))
        for name in ('OXT-Beyond', 'OXT-Beyond-', 'OXT-Beyond--gtk3', 'Other-1.2.3', 'OXT-Beyond-1.2.3 (copy)'):
            self.assertIsNone(package.read_package_root(name), name)

    def test_the_files(self):
        for arch in ('x86_64', 'arm64'):
            p = package.PLATFORMS['linux-' + arch]
            self.assertEqual(sorted(package_dist.archive_names(p, self.ROOT).values()),
                             ['%s-linux-%s%s' % (self.ROOT, arch, end)
                              for end in ('-binaries.tar.xz', '-symbols.tar.xz', '.tar.xz')])
            self.assertEqual(sorted(package_dist.archive_names(p, self.ROOT, gtk=3).values()),
                             ['%s-linux-%s-gtk3%s' % (self.ROOT, arch, end)
                              for end in ('-binaries.tar.xz', '-symbols.tar.xz', '.tar.xz')])
            self.assertEqual(package_dist.archive_names(p, self.ROOT, 'core', 3)['package'],
                             '%s-linux-%s-gtk3-core.tar.xz' % (self.ROOT, arch))
            self.assertEqual(package_dist.bin_top(p), 'linux-%s-bin' % arch)
            self.assertEqual(package_dist.bin_top(p, 3), 'linux-%s-gtk3-bin' % arch)

    def layout(self, gtk, folder=None):
        """A program folder and a build folder with the engine of that GTK, as
        far as package_dist.py looks at them."""
        work = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, work)
        why = package.unix_tree_problem(work, True)
        if why:
            self.skipTest('the file system of the temporary folder %s' % why)
        stage = os.path.join(work, folder or package.package_root(self.VERSION, gtk))
        build = os.path.join(work, 'build')
        for path, data in [(os.path.join(stage, 'OXT-Beyond'), self.ENGINES[gtk]),
                           (os.path.join(build, 'LiveCode-Community'), self.ENGINES[gtk]),
                           (os.path.join(build, 'LiveCode-Community.dbg'), b'\x7fELF symbols')] + \
                [(os.path.join(stage, name), b'words') for name in package.ALL_LICENCE_FILES]:
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, 'wb') as f:
                f.write(data)
        return stage, build, os.path.join(work, 'dist')

    def archive(self, stage, out, *more):
        """(exit status, what it said)"""
        said = io.StringIO()
        env = {'GITHUB_OUTPUT': '', 'GITHUB_STEP_SUMMARY': ''}
        with unittest.mock.patch.dict(os.environ, env), contextlib.redirect_stdout(said), \
                contextlib.redirect_stderr(said):
            code = package_dist.main(['--platform', 'linux-x86_64', '--stage', stage, '--out', out,
                                      '--xz-preset', '0'] + list(more))
        return code, said.getvalue()

    @unittest.skipUnless(UNIX, 'package_dist.py writes the Linux archives on Linux or macOS only')
    def test_the_archives_that_are_written(self):
        for gtk, mark in ((2, ''), (3, '-gtk3')):
            stage, build, out = self.layout(gtk)
            summary = os.path.join(os.path.dirname(out), 'dist.json')
            code, said = self.archive(stage, out, '--bin', build, '--summary-json', summary)
            self.assertEqual(code, 0, said)
            core = shutil.copytree(stage, os.path.join(os.path.dirname(out), 'core', os.path.basename(stage)))
            code, said = self.archive(core, out, '--no-binaries', '--flavor', 'core')
            self.assertEqual(code, 0, said)
            base = '%s-linux-x86_64%s' % (self.ROOT, mark)
            folders = {'.tar.xz': self.ROOT + mark, '-core.tar.xz': self.ROOT + mark,
                       '-binaries.tar.xz': 'linux-x86_64%s-bin' % mark,
                       '-symbols.tar.xz': 'linux-x86_64%s-bin' % mark}
            self.assertEqual(sorted(os.listdir(out)), sorted([base + end for end in folders] + ['SHA256SUMS']))
            for end, folder in folders.items():
                with tarfile.open(os.path.join(out, base + end)) as t:
                    tops = set(name.split('/')[0] for name in t.getnames())
                self.assertEqual(tops - set(package.ALL_LICENCE_FILES), {folder}, end)
            with open(os.path.join(out, 'SHA256SUMS'), encoding='utf-8') as f:
                sums = dict(reversed(line.split('  ')) for line in f.read().splitlines())
            for end in folders:
                with open(os.path.join(out, base + end), 'rb') as f:
                    self.assertEqual(sums[base + end], hashlib.sha256(f.read()).hexdigest())
            with open(summary, encoding='utf-8') as f:
                made = json.load(f)
            self.assertEqual((made['platform'], made['gtk'], made['version'], made['package_root']),
                             ('linux-x86_64', gtk, self.VERSION, self.ROOT + mark))

    @unittest.skipUnless(UNIX, 'package_dist.py writes the Linux archives on Linux or macOS only')
    def test_a_name_that_says_the_wrong_gtk(self):
        for gtk, folder, right in ((3, self.ROOT, self.ROOT + '-gtk3'), (2, self.ROOT + '-gtk3', self.ROOT)):
            stage, build, out = self.layout(gtk, folder)
            code, said = self.archive(stage, out, '--bin', build)
            self.assertEqual(code, 2)
            self.assertIn('has the engine of the build with GTK %d: that one\'s folder is %s\n' % (gtk, right), said)
            self.assertFalse(os.path.exists(out))


if __name__ == '__main__':
    unittest.main()
