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

"""revDB gives scripts over ODBC what it gave with iODBC 3.52.5, with the
iODBC of thirdparty/ and no build of the engine.

  python3 -m unittest discover -s tools/ci/tests

iODBC (thirdparty/libiodbc) stands between revDB's ODBC driver and the
database's own on Linux and the Mac. Here revDB's driver (revdb/src) is
compiled with it into a small program, thirdparty/odbc_scripts.cpp, that
prints what a script gets; the database's driver is a pretend one,
thirdparty/odbc_driver.c, compiled as each kind of driver that iODBC
treats in its own way. The answers:

- iodbc.expected: iODBC 3.52.5's (0.2.10-dp.1 and earlier), for each
  driver, each way it can fail and each kind of cursor, and for the
  connection strings of CONNECTIONS. It crashed for one of them.
- iodbc.fixed: what 3.52.16 gives instead, where 3.52.5 crashed, could not
  open what it should have, or gave text that was not the database's
  (MAY_DIFFER). That must not move either.

They were written with

  python3 tools/ci/tests/test_iodbc.py --pin <thirdparty>
  python3 tools/ci/tests/test_iodbc.py --pin-fixed

where <thirdparty> was the thirdparty/ folder of main before the update
(git archive): iODBC's answers, with revDB's driver as it is now.

The same program is made once more without iODBC and with wide characters
of two bytes, as on Windows: what is in the database must come whole there
too.

The compiled tests run on Linux and on the Mac, where the names of the ini
files and iODBC's code that looks for them are the Mac's own; the answers
are compared on Linux.
"""

import ast
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import test_thirdparty_libraries as libraries  # noqa: E402

FIXTURES = libraries.FIXTURES
REPO = libraries.REPO
THIRDPARTY = libraries.THIRDPARTY
IODBC = os.path.join(THIRDPARTY, 'libiodbc')

ON_A_MAC = sys.platform == 'darwin'
CAN_BUILD = ((sys.platform.startswith('linux') or ON_A_MAC)
             and libraries.compiler() is not None and libraries.cxx_compiler() is not None)
WHY_NOT = 'compiles C and C++ with the host compiler: Linux and macOS only'

# The pretend drivers, by how each is compiled
DRIVERS = {
    'odbc3': [],
    'odbc2': ['ODBC2'],
    'both': ['BOTH'],
    'wide': ['WIDE'],
    'wide_both': ['WIDE', 'BOTH'],
    'utf16': ['UTF16'],
}
# What each makes go wrong ($ODBC_DRIVER_ERROR: enum Failure)
FAILURES = ['nothing', 'connect fails', 'connect fails at length', 'connect warns',
            'prepare fails', 'prepare fails at length', 'execute fails', 'execute warns',
            'cursor type changes', 'ODBC 2 environment', 'NULL in a wide column', 'long values',
            'long values of no length', 'whole characters', 'numbers and times', 'columns of no size']
# The next numbers: what it refuses or does not say. What a script then gets
# is revDB's own doing, whatever the version of iODBC
REFUSALS = ['no statement', 'no cursor of that type', 'columns not counted', 'records counted',
            'records not counted', 'not said whether counted']
CURSORS = ['forward only', 'static', 'emulated static']


def cases():
    """{how it goes: ($ODBC_DRIVER_ERROR, kind of cursor)}. Without a query
    that ran with a warning and has a static cursor: every iODBC refuses to
    fetch its rows, and revDB then gives what was in memory."""
    return {'%s, %s' % (failure, cursor): (number, cursor)
            for number, failure in enumerate(FAILURES) for cursor in CURSORS
            if failure != 'execute warns' or cursor == 'forward only'}


# Connection strings, as the first argument of revOpenDatabase("odbc", ...);
# <work> is the folder with the drivers and the ini files
LONG = 'd' * 220 + '/' + 'e' * 220
CONNECTIONS = [
    'by_name', 'BY_NAME', ' by_name', 'with spaces', 'braced', 'quoted', 'no driver named',
    'no such driver', 'long path', 'not a library', 'not a driver', 'nosuch', 'Default', '',
    'DSN=by_name', 'dsn=by_name;uid=a;pwd=b;', 'DSN=nosuch', 'DSN=', 'DSN=odbc3;DSN=odbc2',
    'DSN=odbc3;DRIVER=<work>/odbc2.lib', 'UID=x;DSN=odbc3;PWD=', 'DSN = odbc3 ; UID = q',
    'DRIVER=Pretend', 'DRIVER={Pretend Two};Database=/x;Server=y',
    'Driver={Pretend};UID=a b;PWD={p;w}', 'DRIVER=Broken', 'DRIVER={Unknown}', 'DRIVER=',
    'DRIVER=<work>/wide.lib;X=1', 'DRIVER={<work>/odbc3.lib};X=1', 'DRIVER=/no/such.lib',
    'DRIVER=/' + LONG + '.lib', 'DRIVER=Pretend;DRIVER={Pretend Two}',
    'HOST=h;DSN=odbc2;long=' + 'z' * 600,
    'FILEDSN=<work>/file.dsn', 'FILEDSN=<work>/file.dsn;UID=over', 'FILEDSN=<work>/none.dsn',
    'Database=x', 'junk;;=', ';', '=',
]
# Those that 3.52.16 answers otherwise: a library that is not a driver
# crashed 3.52.5, and it did not know what a file DSN is
CONNECTIONS_MAY_DIFFER = ['not a driver', 'FILEDSN=<work>/file.dsn',
                          'FILEDSN=<work>/file.dsn;UID=over']
# And of the drivers, one whose text is UTF-16 and that says so when 3.52.16
# asks: 3.52.5 read, and wrote, its text as if each character were four bytes
DRIVERS_MAY_DIFFER = ['utf16']
# A NULL in a column of wide text, from a driver without functions for wide
# text: 3.52.5 gave its length, -1 for a NULL, in bytes, -4, and revDB took
# that for the length of a text
NULL_MAY_DIFFER = ['odbc3', 'odbc2', 'both']

ODBC_INI = """[ODBC Data Sources]
by_name = Pretend
nosection = Pretend

[by_name]
Driver = Pretend

[with spaces]
Driver = <work>/odbc3.lib

[braced]
Driver={Pretend Two}

[quoted]
Driver = "<work>/odbc3.lib"

[no driver named]
Description = x

[no such driver]
Driver = /no/such.lib

[long path]
Driver = /%s.lib

[not a library]
Driver = <work>/odbc.ini

[not a driver]
Driver = <work>/not_a_driver.lib

[Default]
Driver = <work>/odbc3.lib

""" % LONG + ''.join('[%s]\nDriver = <work>/%s.lib\n\n' % (d, d) for d in sorted(DRIVERS))

ODBCINST_INI = """[ODBC Drivers]
Pretend = Installed
Pretend Two = Installed

[Pretend]
Driver = <work>/odbc3.lib

[Pretend Two]
Driver = <work>/odbc2.lib

[Broken]
Driver = /none
"""

FILE_DSN = """[ODBC]
DRIVER = <work>/odbc3.lib
UID = someone
"""


def gyp_target(path):
    """The library's target, built unless the system's is used."""
    return ast.literal_eval(libraries.read(path))['targets'][0]['conditions'][0][1]


def revdb_sources():
    """The files of revDB's ODBC driver (revdb.gyp)."""
    gyp = ast.literal_eval(libraries.read(os.path.join(REPO, 'revdb', 'revdb.gyp')))
    return [os.path.join(REPO, 'revdb', s) for s in gyp['variables']['dbodbc_sources']
            if s.endswith('.cpp')]


# The functions with text that revDB calls by the names that a driver manager
# has for them, and a driver has not
ANSI_FUNCTIONS = ('SQLConnect', 'SQLDescribeCol', 'SQLDriverConnect', 'SQLError', 'SQLGetDiagRec',
                  'SQLGetInfo', 'SQLPrepare', 'SQLTables')


def platform_flags():
    if ON_A_MAC:
        return ['-D_MACOSX', '-DTARGET_PLATFORM_MACOS_X', '-DTARGET_PLATFORM_POSIX']
    return ['-D_LINUX', '-DTARGET_PLATFORM_LINUX', '-DTARGET_PLATFORM_POSIX']


class Build:
    """revDB's ODBC driver with the iODBC of a thirdparty/ folder, the
    pretend drivers and the ini files, in one folder."""

    def __init__(self, work, thirdparty, flags=()):
        self.work = work
        root = os.path.join(thirdparty, 'libiodbc')
        target = gyp_target(os.path.join(root, 'libiodbc.gyp'))
        sources = [s for s in target['sources'] if s.endswith('.c')]
        # (a function that is not declared is a link error in the engine's
        # build of the extension at best, and at worst a pointer cut short)
        archive = libraries.build_archive(
            work, 'iodbc', root, sources, target['include_dirs'], target['defines'],
            ['-Werror=implicit-function-declaration'] + platform_flags() + list(flags))
        include = '-I' + os.path.join(root, 'include')
        self.program = os.path.join(work, 'odbc_scripts')
        libs = (['-framework', 'CoreFoundation', '-framework', 'CoreServices']
                if ON_A_MAC else ['-ldl'])
        support = 'osxsupport.cpp' if ON_A_MAC else 'unxsupport.cpp'
        includes = [include] + ['-I' + os.path.join(REPO, *folder) for folder in (
            ('revdb', 'src'), ('libexternal', 'include'), ('libfoundation', 'include'))]
        scripts = ([libraries.cxx_compiler(), '-O1', '-g', '-w', '-std=c++17'] + platform_flags()
                   + list(flags) + includes + [os.path.join(FIXTURES, 'odbc_scripts.cpp')]
                   + revdb_sources() + [os.path.join(REPO, 'libexternal', 'src', support)])
        subprocess.run(scripts + [archive] + libs + ['-lpthread', '-o', self.program], check=True)
        # As on Windows: wide characters of two bytes, and nothing between
        # revDB and the driver that changes what they say to each other (one
        # with ODBC 3's functions and ODBC 2's)
        driver = self.path('driver.o')
        short = ['-fshort-wchar'] + platform_flags()
        subprocess.run([libraries.compiler(), '-O1', '-w', '-c', '-DBOTH'] + short + list(flags)
                       + [include, os.path.join(FIXTURES, 'odbc_driver.c'), '-o', driver], check=True)
        self.short_program = os.path.join(work, 'odbc_scripts_short')
        subprocess.run(scripts + short + ['-D%sA=%s' % (name, name) for name in ANSI_FUNCTIONS]
                       + [driver] + libs + ['-lpthread', '-o', self.short_program], check=True)
        shared = ['-dynamiclib'] if ON_A_MAC else ['-shared', '-Wl,-Bsymbolic']
        for name in sorted(DRIVERS):
            subprocess.run([libraries.compiler(), '-O1', '-w', '-fPIC'] + shared + platform_flags()
                           + ['-D' + d for d in DRIVERS[name]]
                           + ['-I' + os.path.join(IODBC, 'include'),
                              os.path.join(FIXTURES, 'odbc_driver.c'), '-o',
                              self.path(name + '.lib')], check=True)
        empty = self.path('not_a_driver.c')
        with open(empty, 'w') as f:
            f.write('int not_a_driver(void) { return 1; }\n')
        subprocess.run([libraries.compiler(), '-fPIC'] + shared
                       + [empty, '-o', self.path('not_a_driver.lib')], check=True)
        for name, text in (('odbc.ini', ODBC_INI), ('odbcinst.ini', ODBCINST_INI),
                           ('file.dsn', FILE_DSN)):
            self.write(name, text)
        os.mkdir(self.path('home'))

    def path(self, *parts):
        return os.path.join(self.work, *parts)

    def write(self, name, text):
        os.makedirs(os.path.dirname(self.path(name)), exist_ok=True)
        with open(self.path(name), 'w', encoding='utf-8', newline='\n') as f:
            f.write(text.replace('<work>', self.work))

    def run(self, connection, cursor='forward only', query=False, failure=0, environment=(), program=None):
        """What odbc_scripts prints, and the calls the driver got."""
        env = {key: value for key, value in os.environ.items()
               if not key.startswith(('ODBC', 'FILEDSN', 'LC_', 'LANG'))}
        log = self.path('calls.txt')
        if os.path.exists(log):
            os.remove(log)
        env.update({'HOME': self.path('home'), 'ODBCINI': self.path('odbc.ini'),
                    'ODBCINSTINI': self.path('odbcinst.ini'), 'LC_ALL': 'C',
                    # (glibc: what is freed, and what is not filled in, is
                    # not by chance what was there before)
                    'MALLOC_PERTURB_': '165',
                    'ODBC_DRIVER_LOG': log, 'ODBC_DRIVER_ERROR': str(failure)})
        for key, value in dict(environment).items():
            if value is None:
                env.pop(key, None)
            else:
                env[key] = value
        result = subprocess.run(
            [program or self.program, connection.replace('<work>', self.work), 'me', 'secret', cursor]
            + (['query'] if query else []), env=env, cwd=self.work, stdin=subprocess.DEVNULL,
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60)
        text = result.stdout.decode('ascii').replace(self.work, '<work>')
        if result.returncode < 0:
            text = 'crashes\n'
        elif result.returncode:
            text += 'exit %d %s\n' % (result.returncode,
                                      result.stderr.decode('utf-8', 'replace')[-3000:])
        calls = []
        if os.path.exists(log):
            calls = libraries.read_bytes_as_text(log).replace(self.work, '<work>').splitlines()
        return text, calls


def all_answers(build):
    answers = {'connections': {}, 'drivers': {}}
    for connection in CONNECTIONS:
        text, calls = build.run(connection)
        # with what the driver was given to connect with
        answers['connections'][connection] = text + ''.join(
            c + '\n' for c in calls if c.startswith(('SQLDriverConnect', 'SQLConnect')))
    for driver in sorted(DRIVERS):
        answers['drivers'][driver] = {
            case: build.run(driver, cursor, True, number)[0]
            for case, (number, cursor) in cases().items()}
    return answers


def differences(expected, actual):
    """The answers of actual that expected has otherwise."""
    found = {}
    for part in ('connections', 'drivers'):
        for name in expected[part]:
            if part == 'connections':
                if actual[part].get(name) != expected[part][name]:
                    found.setdefault(part, {})[name] = actual[part].get(name)
                continue
            for case in expected[part][name]:
                if actual[part].get(name, {}).get(case) != expected[part][name][case]:
                    found.setdefault(part, {}).setdefault(name, {})[case] = \
                        actual[part].get(name, {}).get(case)
    return found


def hash_of(value):
    """odbc_scripts.cpp's hash of a long value."""
    found = 14695981039346656037
    for byte in value:
        found = ((found ^ byte) * 1099511628211) % (1 << 64)
    return '%016x' % found


def shown_as(value):
    """How odbc_scripts.cpp prints a value."""
    text = ''.join(chr(byte) if 32 <= byte < 127 else '<%02x>' % byte
                   for byte in (value[:20] if len(value) > 80 else value))
    return '(%d bytes, %s) %s' % (len(value), hash_of(value), text) if len(value) > 80 else text


def held(name):
    return json.loads(libraries.read(os.path.join(FIXTURES, name)))


def pin(thirdparty):
    work = os.path.realpath(tempfile.mkdtemp())
    try:
        libraries.write_json(os.path.join(FIXTURES, 'iodbc.expected'),
                             all_answers(Build(work, thirdparty)))
    finally:
        shutil.rmtree(work)


def pin_fixed():
    work = os.path.realpath(tempfile.mkdtemp())
    try:
        libraries.write_json(os.path.join(FIXTURES, 'iodbc.fixed'),
                             differences(held('iodbc.expected'), all_answers(Build(work, THIRDPARTY))))
    finally:
        shutil.rmtree(work)


class Sources(unittest.TestCase):
    """What the update must keep in the sources (every platform)."""

    def test_the_version_is_the_origin_files(self):
        origin = libraries.read(os.path.join(IODBC, 'ORIGIN'))
        version = re.search(r'libiodbc-(\d+\.\d+\.\d+)\.tar\.gz', origin).group(1)
        for name in ('config.linux.h', 'config.mac.x86.h', 'config.mac.ppc.h'):
            config = libraries.read_bytes_as_text(os.path.join(IODBC, 'src', name))
            self.assertIn('#define VERSION "%s"' % version, config, name)
        notices = libraries.read(os.path.join(REPO, 'THIRD-PARTY-NOTICES.md'))
        self.assertIn(version, notices)

    def test_every_source_is_built(self):
        # a file left out of the .gyp file is a symbol the extension does
        # not find when a script gets there, not an error of the build
        sources = gyp_target(os.path.join(IODBC, 'libiodbc.gyp'))['sources']
        there = set()
        for folder in ('include', 'src', 'src/inst', 'src/trace'):
            there.update(folder + '/' + name for name in os.listdir(os.path.join(IODBC, folder))
                         if name.endswith(('.c', '.h')))
        self.assertEqual(sorted(there), sorted(sources))

    def test_changes_are_marked(self):
        origin = libraries.read(os.path.join(IODBC, 'ORIGIN'))
        for name in ('src/henv.h', 'src/inst/misc.c', 'src/inst/inifile.c', 'src/fetch.c',
                     'src/inst/unicode.c'):
            self.assertIn('OXT-Beyond', libraries.read_bytes_as_text(os.path.join(IODBC, name)), name)
            self.assertIn(name, origin)

    def test_the_answers_differ_only_where_they_may(self):
        expected, fixed = held('iodbc.expected'), held('iodbc.fixed')
        self.assertEqual(sorted(CONNECTIONS), sorted(expected['connections']))
        self.assertEqual(sorted(DRIVERS), sorted(expected['drivers']))
        for driver in DRIVERS:
            self.assertEqual(sorted(cases()), sorted(expected['drivers'][driver]))
        self.assertEqual(sorted(CONNECTIONS_MAY_DIFFER), sorted(fixed['connections']))
        self.assertEqual(sorted(DRIVERS_MAY_DIFFER + NULL_MAY_DIFFER), sorted(fixed['drivers']))
        for driver in NULL_MAY_DIFFER:
            for case in fixed['drivers'][driver]:
                self.assertTrue(case.startswith('NULL in a wide column, '), case)
                self.assertEqual('crashes\n', expected['drivers'][driver][case])
        self.assertEqual('crashes\n', expected['connections']['not a driver'])
        self.assertNotIn('crashes', json.dumps(fixed))
        # a file DSN opens now, and its settings reach the driver
        for connection in CONNECTIONS_MAY_DIFFER[1:]:
            self.assertTrue(expected['connections'][connection].startswith('open 0\n'))
            self.assertTrue(fixed['connections'][connection].startswith('open 1\n'))
        # the UTF-16 driver's text is what the other drivers' is
        for case, text in fixed['drivers']['utf16'].items():
            self.assertNotEqual(text, expected['drivers']['utf16'][case])


@unittest.skipUnless(CAN_BUILD, WHY_NOT)
class Compiled(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.work = os.path.realpath(tempfile.mkdtemp())
        cls.build = Build(cls.work, THIRDPARTY)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.work)

    @unittest.skipIf(ON_A_MAC, 'the answers were written on Linux')
    def test_scripts_get_what_they_got(self):
        expected, fixed = held('iodbc.expected'), held('iodbc.fixed')
        actual = differences(expected, all_answers(self.build))
        for part in sorted(set(actual) | set(fixed)):
            for name in sorted(set(actual.get(part, {})) | set(fixed.get(part, {}))):
                with self.subTest(part=part, name=name):
                    self.assertEqual(actual.get(part, {}).get(name), fixed.get(part, {}).get(name))

    def test_a_query_answers(self):
        # Every driver, on the Mac too: rows come and cursors move
        for driver in sorted(DRIVERS):
            with self.subTest(driver=driver):
                # (an ODBC 2 driver has no cursor that moves back)
                cursor = 'forward only' if driver == 'odbc2' else 'static'
                text, _ = self.build.run(driver, cursor, True)
                self.assertTrue(text.startswith('open 1\n'), text)
                self.assertIn('  2: row 1 column 2<e9>\n', text)
                self.assertIn('  1: row 3 column 1\n', text)
                self.assertIn('move l %d\nrow ' % (driver != 'odbc2'), text)
                self.assertTrue(text.endswith('closed\n'), text)

    def test_wide_text_is_utf16(self):
        for driver in ('wide', 'wide_both', 'utf16'):
            text, _ = self.build.run(driver, query=True)
            # the third column: U+00E9, U+4E16 and U+1F600, and no more (the
            # last takes two of the UTF-16 driver's characters and one of
            # revDB's, which iODBC's own count of them forgot)
            self.assertIn('n<00> <00>3<00><e9><00><16>N=<d8><00><de>\n', text, driver)

    def test_a_null_in_a_wide_column(self):
        # The driver puts nothing in the buffer for it, and iODBC must not
        # look there for a text to convert
        for driver in sorted(DRIVERS):
            text, _ = self.build.run(driver, query=True, failure=FAILURES.index('NULL in a wide column'))
            self.assertIn('\n  2: row 2 column 2<e9>\n  3 (null): \n', text, driver)
            self.assertTrue(text.endswith('closed\n'), text)

    def programs(self):
        """(name, how to run it, the wide characters it has)"""
        for driver in sorted(DRIVERS):
            defines = DRIVERS[driver]
            kind = 'utf16' if 'UTF16' in defines else 'wide' if 'WIDE' in defines else 'narrow'
            yield driver, {'connection': driver}, kind
        yield 'as on Windows', {'connection': 'x', 'program': self.build.short_program}, 'utf16'

    def values(self, failure, wanted, row=2, only=None):
        """Checks what a script gets in a row: {column: value}."""
        for name, how, kind in self.programs():
            if only is not None and kind not in only:
                continue
            with self.subTest(driver=name, failure=failure, row=row):
                text, _ = self.build.run(query=True, failure=FAILURES.index(failure), **how)
                got = text.split('\nmove n 1\nrow %d, ' % (row - 1))[1] if row > 1 else text.split(' rows\n')[-1]
                got = got.split('\nmove ')[0]
                for number, value in wanted.items():
                    value = value(kind) if callable(value) else value
                    self.assertIn('\n  %d: %s\n' % (number, shown_as(value)), got + '\n')
                self.assertTrue(text.endswith('closed\n'), text)

    def test_long_values_are_whole(self):
        # A wide column that is full (four bytes for each of its characters,
        # where revDB had room for two), and values of more pieces than one,
        # some of which end in the middle of a character of the UTF-16
        # driver's. revDB lost the last character of a text in pieces, put a
        # zero between pieces that were full, and with iODBC gave garbage for
        # wide text, and wrote past the end of its buffer
        letters = [97 + i % 26 for i in range(90006)]

        def wide(count):
            def value(kind):
                units = letters[:count]
                for i in range(5, count - 1, 7) if kind != 'narrow' else ():
                    units[i] = 0x1f600
                    if kind == 'utf16':
                        units[i + 1] = None
                return ''.join(chr(unit) for unit in units if unit is not None).encode('utf-16-le')
            return value
        wanted = {3: wide(40), 4: bytes(letters[:90005]), 5: wide(90006)}
        self.values('long values', wanted)
        # and the same when the driver does not say how long they are
        self.values('long values of no length', wanted)
        # three pieces of text, which the second row always has
        self.values('nothing', {4: bytes(97 + i % 26 for i in range(150000))})

    def test_pieces_of_whole_characters(self):
        # A driver whose text has characters of more than one byte leaves
        # room at the end of a piece rather than split one; a text with zeros
        # of its own there keeps them
        self.values('whole characters', {4: b'x' + b'\xc3\xa9' * 35000 + b'\xe4\xb8\x96' * 6666})
        self.values('whole characters', {4: bytes(0 if 63995 <= i < 64003 else 97 + i % 26
                                                  for i in range(90000))}, row=1)

    def test_numbers_and_times_are_whole(self):
        # A column's size does not count the sign of a number, and revDB asked
        # for no fractions of a second. A driver need not give the rest of
        # these after the first piece
        for row in (1, 2):
            self.values('numbers and times', {7: b'-12345.67', 8: b'2026-12-23 12:00:0%d.1234567' % row}, row=row)

    def test_columns_of_no_size(self):
        # SQL Server says that a varchar(max) column's size is 0; revDB then
        # asks for one character first
        self.values('columns of no size', {2: b'row 2 column 2\xe9', 4: bytes(97 + i % 26 for i in range(150000))})
        self.values('columns of no size', {3: 'row 2 column 3\u00e9\u4e16\U0001f600'.encode('utf-16-le')},
                    only=('wide', 'utf16'))

    def test_a_message_longer_than_its_room(self):
        # The driver says that it did not fit, and revDB took that for no
        # message: a script saw that something failed, and not what. It gets
        # the message's beginning
        def error(text):
            return '  error: %s\n' % shown_as(
                text + bytes(97 + i % 26 for i in range(len(text), 510)))
        for name, how, _ in self.programs():
            with self.subTest(driver=name):
                text, _ = self.build.run(failure=FAILURES.index('connect fails at length'), **how)
                self.assertEqual('open 0\n' + error(b'[Pretend]no entry: '), text)
                text, _ = self.build.run(query=True, failure=FAILURES.index('prepare fails at length'), **how)
                wanted = error(b'[Pretend]what is this: ')
                self.assertIn('execute 0, 0 rows\n' + wanted + 'execute 0, 0 rows\n' + wanted
                              + 'query 0\n' + wanted, text)
                self.assertTrue(text.endswith('closed\n'), text)

    def refused(self, refusal, wanted):
        """Checks what a script gets, with each driver and kind of cursor."""
        for name, how, _ in self.programs():
            for cursor in CURSORS:
                with self.subTest(driver=name, cursor=cursor, refusal=refusal):
                    text, _ = self.build.run(cursor=cursor, query=True,
                                             failure=len(FAILURES) + REFUSALS.index(refusal), **how)
                    self.assertTrue(text.startswith('open 1\n'), text)
                    self.assertIn('\n' + wanted, text)
                    self.assertTrue(text.endswith('\nclosed\n'), text)

    def test_a_statement_that_is_refused(self):
        # The error is the driver's message. revDB went on with a statement
        # that was none, or asked one that was gone what had been wrong
        for refusal in ('no statement', 'no cursor of that type'):
            error = '  error: [Pretend]%s\n' % refusal
            self.refused(refusal, ('execute 0, 0 rows\n' + error) * 2 + 'query 0\n' + error + 'tables: ')

    def test_what_a_driver_does_not_count(self):
        # revDB took what was in memory for the number of columns, and for
        # whether the driver counts the records of a query
        self.refused('columns not counted',
                     'execute 1, 3 rows\n  error: \n' * 2 + 'query 0\n  error: \ntables: \n')
        for refusal, count in (('records counted', 3), ('records not counted', -1),
                               ('not said whether counted', -1)):
            self.refused(refusal, 'query 1\n  error: \n8 columns, %d rows\n' % count)

    def test_an_odbc_2_application_gets_odbc_3_functions(self):
        # revDB calls SQLAllocEnv, so it is an ODBC 2 application to iODBC;
        # 3.52.6 and later then call the ODBC 2 functions of a driver that
        # has them, with which SQLite's driver gave no error messages and
        # its static cursors did not move (PREFER_ODBC2_CALLS in henv.h)
        for driver in ('both', 'wide_both'):
            _, calls = self.build.run(driver, 'static', True)
            _, failed = self.build.run(driver, 'static', True, FAILURES.index('prepare fails'))
            names = {call.split(' ')[0] for call in calls + failed}
            self.assertLessEqual({'SQLAllocHandle', 'SQLFetchScroll', 'SQLGetDiagRec',
                                  'SQLSetStmtAttr'}, names)
            self.assertFalse(names & {'SQLAllocEnv', 'SQLAllocConnect', 'SQLAllocStmt', 'SQLError',
                                      'SQLExtendedFetch', 'SQLSetConnectOption'},
                             names)

    def test_a_library_that_is_not_a_driver_is_an_error(self):
        text, _ = self.build.run('not a driver')
        self.assertEqual("open 0\n  error: [iODBC][Driver Manager]Driver's SQLAllocEnv() failed\n", text)

    def test_wide_text_stays_as_it_is_whatever_the_settings(self):
        # A machine's setting of the characters that programs want is for
        # programs that do not say (odbc_connection.cpp says)
        expected = {driver: self.build.run(driver, query=True) for driver in ('wide', 'odbc3')}
        settings = [{'ODBC_APP_UNICODE_TYPE': value} for value in ('utf16', 'utf8', 'ucs4')]
        for value in ('utf16', 'utf8'):
            name = 'odbcinst_%s.ini' % value
            self.build.write(name, '[ODBC]\nAppUnicodeType = %s\n\n' % value + ODBCINST_INI)
            settings.append({'ODBCINSTINI': self.build.path(name)})
        for driver in sorted(expected):
            for setting in settings:
                with self.subTest(driver=driver, setting=setting):
                    self.assertEqual(expected[driver][0],
                                     self.build.run(driver, query=True, environment=setting)[0])

    def test_the_users_ini_files_are_read_and_left_alone(self):
        # ~/.odbc.ini and ~/.odbcinst.ini, on the Mac before the files of
        # ~/Library/ODBC, which are read when there are none (3.52.5's
        # order; later versions made the first two into links to the
        # second when a database was opened)
        home = self.build.path('home')
        outside = {'ODBCINI': None, 'ODBCINSTINI': None}
        dotted = {'home/.odbc.ini': '[mine]\nDriver = Pretend Mine\nWhere = dotted\n',
                  'home/.odbcinst.ini': '[Pretend Mine]\nDriver = <work>/odbc3.lib\n'}
        library = {'home/Library/ODBC/odbc.ini': '[mine]\nDriver = <work>/no.lib\n\n'
                                                 '[library]\nDriver = Pretend Library\n',
                   'home/Library/ODBC/odbcinst.ini': '[Pretend Library]\nDriver = <work>/odbc3.lib\n'}

        def files():
            found = {}
            for top, _, names in os.walk(home):
                for name in names:
                    path = os.path.join(top, name)
                    self.assertFalse(os.path.islink(path), path)
                    found[os.path.relpath(path, home)] = libraries.read(path)
            return found

        try:
            text, _ = self.build.run('mine', environment=outside)
            self.assertTrue(text.startswith('open 0\n'), text)
            self.assertEqual({}, files())
            if ON_A_MAC:
                for name in library:
                    self.build.write(name, library[name])
                before = files()
                text, _ = self.build.run('library', environment=outside)
                self.assertTrue(text.startswith('open 1\n'), text)
                self.assertEqual(before, files())
            for name in dotted:
                self.build.write(name, dotted[name])
            before = files()
            text, _ = self.build.run('mine', environment=outside)
            self.assertTrue(text.startswith('open 1\n'), text)
            text, _ = self.build.run('DRIVER=Pretend Mine', environment=outside)
            self.assertTrue(text.startswith('open 1\n'), text)
            self.assertEqual(before, files())
        finally:
            shutil.rmtree(home)
            os.mkdir(home)

    def test_savefile_writes_a_file_dsn(self):
        # (its function, SQLWriteFileDSN, was not in the build with 3.52.5)
        saved = self.build.path('saved.dsn')
        text, _ = self.build.run('SAVEFILE=<work>/saved.dsn;DRIVER=Pretend;UID=a')
        self.assertTrue(text.startswith('open 1\n'), text)
        self.assertIn('DRIVER', libraries.read(saved))
        os.remove(saved)


if __name__ == '__main__':
    if len(sys.argv) == 3 and sys.argv[1] == '--pin':
        pin(os.path.abspath(sys.argv[2]))
    elif sys.argv[1:] == ['--pin-fixed']:
        pin_fixed()
    else:
        unittest.main()
