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

"""SQLite, expat, FreeType and HarfBuzz from thirdparty/ give what the
versions before them gave, with no build of the engine.

  python3 -m unittest discover -s tools/ci/tests

Each library is compiled from thirdparty/ with the host's C compiler into a
static archive, as the build makes it (the sources of its .gyp file), and
linked with a small program from tools/ci/tests/thirdparty/:

- sqlite_text.c runs sqlite_values.txt on a connection set up as revDB's
  driver sets it up and prints the text of every value: the text a script
  gets. The answers, sqlite_values.expected, are SQLite 3.51.3's
  (0.2.8-dp.1); 0.2.8-dp.2's 3.54.1 must give them too, and so must the
  connection with the math and REGEXP functions that the driver adds to
  it since 0.2.8-dp.3 (thirdparty/libsqlite/src/sqlitefunctions.c).
  Those must answer as SQLite's built-in math functions do (sqlite_text
  built with SQLITE_ENABLE_MATH_FUNCTIONS instead), REGEXP as SQLite's
  regexp extension does, and a loaded extension (sqlite_extension.c)
  that defines functions of the same names must take their place, as it
  did when there were none.
- expat_events.c prints the events expat reports for the documents of
  expat/, as Skia's parsers read them. The answers are expat 2.2.0's;
  2.10.0 refuses the entity expansion of expat/amplification.xml, the one
  difference, as it should.
- freetype_metrics.c prints, for every font in the repository, what the web
  and Android engines lay text out with: face and size metrics, every
  glyph's unhinted advance (HarfBuzz measures text with them) and kerning.
  freetype.expected holds a SHA-256 of each font's output from FreeType
  2.10.4; 2.14.3 must give the same, so no measured text width moves.

- harfbuzz_shape.cpp shapes text as the web and Android engines do,
  through libgraphics/src/harfbuzz-compat.h, with the HarfBuzz and the
  FreeType of thirdparty/ and the machine's ICU, and prints every glyph:
  its number, cluster, advance and offset. The text is harfbuzz_corpus():
  every pair of ASCII characters, each character of a dozen scripts alone
  and beside others, runs of them at six sizes, and sentences in ten
  languages, in every font of the repository. harfbuzz.expected holds a
  SHA-256 of each font's glyphs for each part of the text from HarfBuzz
  0.9.28, as the engine called it; 15.2.0 must give the same, so no word
  moves. Where it does not (HARFBUZZ_MAY_DIFFER: text that is not a
  sentence of its script, in fonts that have it), harfbuzz.differences
  holds what it gives instead, and that must not move either.
  A cluster in which a glyph is missing is compared as that alone: the
  engine draws such a cluster again with another font and uses nothing
  else of it.

The answers were written with

  python3 tools/ci/tests/test_thirdparty_libraries.py --pin <thirdparty>

where <thirdparty> was the thirdparty/ folder of main before the update
(git archive); harfbuzz.differences with

  python3 tools/ci/tests/test_thirdparty_libraries.py --pin-harfbuzz-differences

after reading what differs. The compiled tests run on Linux when a C
compiler is found (cc, gcc or clang; tens of seconds), and are skipped
elsewhere; HarfBuzz's needs a C++ compiler and ICU's headers as well
(pkg-config icu-uc: libicu-dev), and in CI fails without them rather than
skips. The checks of the sources run everywhere.
"""

import ast
import fnmatch
import hashlib
import json
import os
import re
import runpy
import shutil
import struct
import subprocess
import sys
import tempfile
import unicodedata
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
FIXTURES = os.path.join(HERE, 'thirdparty')
REPO = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
THIRDPARTY = os.path.join(REPO, 'thirdparty')
SQLITE_FUNCTIONS = os.path.join(THIRDPARTY, 'libsqlite', 'src', 'sqlitefunctions.c')

# The documents of expat/ whose events must not change; amplification.xml
# is tested on its own
EXPAT_DOCUMENTS = ['fonts.xml', 'ents.xml', 'latin1.xml', 'bom.xml',
                   'utf16.xml', 'bad.xml']


def read(path):
    with open(path, encoding='utf-8') as f:
        return f.read()


def read_bytes_as_text(path):
    with open(path, 'rb') as f:
        return f.read().decode('latin-1')


def compiler():
    for name in ('cc', 'gcc', 'clang'):
        path = shutil.which(name)
        if path:
            return path
    return None


CAN_COMPILE = sys.platform.startswith('linux') and compiler() is not None
WHY_NOT = 'compiles C with the host compiler: Linux with cc, gcc or clang only'


def gyp_c_sources(gyp_path):
    """The .c files a .gyp file compiles (the build's list)."""
    data = ast.literal_eval(read(gyp_path))
    sources = data['targets'][0]['sources']
    return [s for s in sources if s.endswith('.c')]


def build_archive(work, name, root, sources, includes, defines=(), flags=()):
    """Compiles the sources into lib<name>.a, as the build does."""
    objdir = os.path.join(work, name)
    os.makedirs(objdir, exist_ok=True)
    objects = []
    for i, source in enumerate(sources):
        obj = os.path.join(objdir, '%03d.o' % i)
        subprocess.run([compiler(), '-c', '-O1', '-w'] + list(flags)
                       + ['-I' + os.path.join(root, d) for d in includes]
                       + ['-D' + d for d in defines]
                       + [os.path.join(root, source), '-o', obj],
                       check=True)
        objects.append(obj)
    archive = os.path.join(work, 'lib%s.a' % name)
    subprocess.run(['ar', 'rcs', archive] + objects, check=True)
    return archive


def build_program(work, name, source, includes, archives, libs=(), defines=()):
    program = os.path.join(work, name)
    subprocess.run([compiler(), '-O1', '-w'] + ['-I' + d for d in includes]
                   + ['-D' + d for d in defines]
                   + [os.path.join(FIXTURES, source)] + archives + list(libs)
                   + ['-o', program], check=True)
    return program


def run(program, *args, stdin=None, env=None):
    return subprocess.run([program] + list(args), input=stdin, env=env,
                          stdout=subprocess.PIPE, check=True).stdout


# A zip archive's times are local times: zip_listing runs in UTC, so that
# its answers do not depend on the machine's time zone
UTC = dict(os.environ, TZ='UTC')


def libsqlite_build(root):
    """The C files that libsqlite.gyp compiles on Linux (gethostuuid.c is
    the Mac's; the C++ files are the driver's glue, not SQLite) and the
    defines it compiles them with."""
    data = ast.literal_eval(read(os.path.join(root, 'libsqlite.gyp')))
    target = data['targets'][0]['conditions'][0][1]
    sources = [s for s in target['sources']
               if s.endswith('.c') and s != 'src/gethostuuid.c']
    return sources, target['defines']


def build_sqlite(work, thirdparty, builtin_math=False):
    """sqlite_text, with the SQLite of thirdparty/libsqlite as the build
    compiles it: sqlite3.c, and where the tree has them the functions the
    driver adds to each connection (sqlitefunctions.c), which sqlite_text
    then adds as the driver does. With builtin_math, SQLite as it would be
    with SQLITE_ENABLE_MATH_FUNCTIONS instead: sqlite3.c alone, with its
    own math functions built in."""
    root = os.path.join(thirdparty, 'libsqlite')
    sources, defines = libsqlite_build(root)
    name, program_defines = 'sqlite', []
    if builtin_math:
        name = 'sqlite_builtin_math'
        sources, defines = ['src/sqlite3.c'], defines + ['SQLITE_ENABLE_MATH_FUNCTIONS']
    elif 'src/sqlitefunctions.c' in sources:
        program_defines = ['OXT_SQLITE_FUNCTIONS']
    archive = build_archive(work, name, root, sources, ['include'], defines)
    return build_program(work, name + '_text', 'sqlite_text.c',
                         [os.path.join(root, 'include')], [archive],
                         ['-lm', '-lpthread', '-ldl'], program_defines)


def build_sqlite_extension(work, thirdparty):
    """sqlite_extension.c as a loadable extension (a shared library)."""
    path = os.path.join(work, 'sqlite_extension.so')
    subprocess.run([compiler(), '-O1', '-w', '-shared', '-fPIC',
                    '-I' + os.path.join(thirdparty, 'libsqlite', 'include'),
                    os.path.join(FIXTURES, 'sqlite_extension.c'), '-o', path, '-lm'],
                   check=True)
    return path


def sqlite_answers(program, queries, *args):
    """What sqlite_text prints for each query (one line of SQL each): a
    list of its lines, "<type> <text>" for each value (1 integer, 2 real,
    3 text, 5 NULL) or "ERR <message>"."""
    out = run(program, *args, stdin=''.join(q + '\n' for q in queries).encode('utf-8'))
    answers = []
    for line in out.decode('utf-8').splitlines():
        if line.startswith('> '):
            answers.append([])
        else:
            answers[-1].append(line.strip())
    return answers


# The functions that sqlitefunctions.c adds, as SQLite's table of built-in
# functions has them (under SQLITE_ENABLE_MATH_FUNCTIONS): those of one
# argument, and of two (log() has both)
MATH_ONE = ['ceil', 'ceiling', 'floor', 'trunc', 'ln', 'log', 'log10', 'log2', 'exp',
            'acos', 'asin', 'atan', 'cos', 'sin', 'tan', 'cosh', 'sinh', 'tanh',
            'acosh', 'asinh', 'atanh', 'sqrt', 'radians', 'degrees']
MATH_TWO = ['log', 'pow', 'power', 'mod', 'atan2']
# What a script may hand them: integers, reals, the extremes, text that is
# a number and text that is not, NULL, a blob, the infinities
MATH_VALUES = ['0', '1', '-1', '2', '10', '0.5', '-0.5', '3.75', '-3.75', '100', '1e10',
               '1e-10', '1e308', '-1e308', '9007199254740993', '-9223372036854775808',
               "'4'", "'2.5'", "' 16 '", "'abc'", "''", 'NULL', "x'3136'", '1e999', '-1e999']
MATH_PAIRS = ['0', '1', '-1', '2', '10', '0.5', '-2.5', "'3'", "'x'", 'NULL', '1e999']


def math_queries():
    """Queries on every math function, each line one statement or more."""
    queries = ['SELECT %s' % ', '.join('%s(%s)' % (f, v) for v in MATH_VALUES)
               for f in MATH_ONE]
    queries += ['SELECT %s' % ', '.join('%s(%s, %s)' % (f, a, b) for b in MATH_PAIRS)
                for f in MATH_TWO for a in MATH_PAIRS]
    queries += [
        'SELECT pi(), pi() * 2, round(pi(), 4), typeof(pi())',
        'SELECT SQRT(16), Pi(), LOG(2, 8), Mod(7, 3)',
        # the wrong number of arguments: SQLite names a built-in function
        # as the query writes it, sqlitefunctions.c in lower case, so these
        # are written in lower case
        'SELECT sqrt()', 'SELECT sqrt(1, 2)', 'SELECT pi(1)', 'SELECT log()',
        'SELECT log(1, 2, 3)', 'SELECT pow(2)', 'SELECT mod(1, 2, 3)',
        'CREATE TABLE m(x); INSERT INTO m VALUES (1), (4), (9.5), (16), (-1), (NULL), (\'a\')',
        'SELECT x, sqrt(x), log(x), floor(x) FROM m WHERE sqrt(x) > 1 ORDER BY log(x) DESC',
        'SELECT sum(sqrt(x)), max(ln(x)), group_concat(ceil(x), \',\') FROM m',
        'SELECT x FROM m ORDER BY mod(x, 3), x',
        # in a view, a generated column, a CHECK constraint and an index
        'CREATE VIEW v AS SELECT x, power(x, 2) AS p FROM m; SELECT * FROM v WHERE p > 10',
        'CREATE TABLE g(x, y AS (sqrt(x)), CHECK (x IS NULL OR abs(x) < pi() * 100))',
        'INSERT INTO g(x) VALUES (16), (2); SELECT x, y FROM g',
        'INSERT INTO g(x) VALUES (1000)',
        'CREATE INDEX gi ON g(log2(x)); SELECT x FROM g WHERE log2(x) = 4',
    ]
    return queries


def build_expat(work, thirdparty):
    root = os.path.join(thirdparty, 'libexpat')
    archive = build_archive(work, 'expat', root,
                            gyp_c_sources(os.path.join(root, 'libexpat.gyp')),
                            ['.', 'lib'], ['HAVE_EXPAT_CONFIG_H'])
    return build_program(work, 'expat_events', 'expat_events.c',
                         [os.path.join(root, 'lib')], [archive])


def build_freetype(work, thirdparty):
    root = os.path.join(thirdparty, 'libfreetype')
    archive = build_archive(work, 'freetype', root,
                            gyp_c_sources(os.path.join(root, 'libfreetype.gyp')),
                            ['include', 'src'], ['FT2_BUILD_LIBRARY'])
    return build_program(work, 'freetype_metrics', 'freetype_metrics.c',
                         [os.path.join(root, 'include')], [archive],
                         ['-lz', '-lm'])


# What make-fonts.py writes for a test of what fonts are called: a box for every
# character, which no library could lay out or draw in another way
FONTS_OF_A_BOX = 'tests/lcs-input-files/fonts/'


def font_files():
    """Every font file in the repository, as paths from its root, but
    FONTS_OF_A_BOX."""
    fonts = []
    for top, dirs, files in os.walk(REPO):
        dirs[:] = [d for d in dirs if d != '.git']
        for name in files:
            if name.lower().endswith(('.ttf', '.otf', '.ttc')):
                path = os.path.join(top, name)
                fonts.append(os.path.relpath(path, REPO).replace(os.sep, '/'))
    return sorted(font for font in fonts if not font.startswith(FONTS_OF_A_BOX))


def freetype_digests(program):
    digests = {}
    for font in font_files():
        output = run(program, os.path.join(REPO, font))
        digests[font] = hashlib.sha256(output).hexdigest()
    return digests


def expat_events(program, document, namespaces=True):
    args = [os.path.join(FIXTURES, 'expat', document)]
    if not namespaces:
        args.append('plain')
    return run(program, *args).decode('utf-8')


def gyp_target_sources(gyp_path, extra=()):
    """The .c files of a .gyp file whose library is built unless the
    system's is used (the sources of its first condition), with extra ones
    that it builds on Linux only."""
    data = ast.literal_eval(read(gyp_path))
    target = data['targets'][0]['conditions'][0][1]
    return [s for s in target['sources'] if s.endswith('.c')] + list(extra)


def build_giflib(work, thirdparty):
    root = os.path.join(thirdparty, 'libgif')
    archive = build_archive(work, 'gif', root,
                            gyp_target_sources(os.path.join(root, 'libgif.gyp')),
                            ['include', 'src'])
    return build_program(work, 'giflib_frames', 'giflib_frames.c',
                         [os.path.join(root, 'include')], [archive])


def build_libzip(work, thirdparty):
    zroot = os.path.join(thirdparty, 'libz')
    # (libz.gyp's target is inside its condition, not the other way round)
    data = ast.literal_eval(read(os.path.join(zroot, 'libz.gyp')))
    zsources = [s for s in data['conditions'][0][1]['targets'][0]['sources']
                if s.endswith('.c')]
    zlib = build_archive(work, 'z', zroot, zsources, ['include', 'src'])
    root = os.path.join(thirdparty, 'libzip')
    # the Linux sources libzip.gyp adds in its last condition
    archive = build_archive(work, 'zip', root,
                            gyp_target_sources(os.path.join(root, 'libzip.gyp'),
                                               ['src/zip_random_unix.c',
                                                'src/zip_source_file_stdio_named.c']),
                            ['include', 'src', os.path.join('..', 'libz', 'include')])
    return build_program(work, 'zip_listing', 'zip_listing.c',
                         [os.path.join(root, 'include')], [archive, zlib])


def repository_files(*extensions):
    """Every file in the repository with one of the extensions, as paths
    from its root."""
    found = []
    for top, dirs, files in os.walk(REPO):
        dirs[:] = [d for d in dirs if d != '.git']
        for name in files:
            if name.lower().endswith(extensions):
                path = os.path.join(top, name)
                found.append(os.path.relpath(path, REPO).replace(os.sep, '/'))
    return sorted(found)


# Where every GIF and archive of the repository is cut off as well: a
# file that ends early must fail, or read, as it did
CUTS = (0.25, 0.5, 0.9)


def cut_lengths(path):
    size = os.path.getsize(path)
    return [int(size * c) for c in CUTS]


def giflib_answers(program):
    """What giflib_frames prints for every GIF of the repository, whole and
    cut off, and for the pictures it encodes."""
    answers = {}
    for gif in repository_files('.gif'):
        path = os.path.join(REPO, gif)
        answers[gif] = run(program, path).decode('utf-8')
        for length in cut_lengths(path):
            answers['%s@%d' % (gif, length)] = run(program, path, str(length)).decode('utf-8')
    answers['encode'] = run(program, 'encode').decode('utf-8')
    return answers


def odd_archives(work):
    """Archives no repository file is: an empty one, one whose UTF-8
    flagged name is not UTF-8 (thirdparty/libzip/ORIGIN), one whose central
    directory says more than the file holds, and one that is not a zip.
    Written by hand with stored entries, so their bytes are always the
    same."""
    import struct
    import zlib as pyzlib

    def stored(entries):
        local, central, offset = b'', b'', 0
        for name, data, flags in entries:
            crc = pyzlib.crc32(data) & 0xffffffff
            header = struct.pack('<IHHHHHIIIHH', 0x04034b50, 20, flags, 0, 0x6000,
                                 0x3c21, crc, len(data), len(data), len(name), 0)
            central += struct.pack('<IHHHHHHIIIHHHHHII', 0x02014b50, 20, 20, flags, 0,
                                   0x6000, 0x3c21, crc, len(data), len(data), len(name),
                                   0, 0, 0, 0, 0, offset) + name
            local += header + name + data
            offset += len(header) + len(name) + len(data)
        end = struct.pack('<IHHHHIIH', 0x06054b50, 0, 0, len(entries), len(entries),
                          len(central), offset, 0)
        return local + central + end

    archives = {
        'empty.zip': stored([]),
        'flagged-cp437.zip': stored([(b'caf\x82.txt', b'hello', 0x800),
                                     (b'plain.txt', b'world', 0)]),
        'two.zip': stored([(b'a.txt', b'alpha' * 100, 0), (b'dir/b.txt', b'', 0)]),
        'not-a-zip.zip': b'GIF89a, not an archive' * 20,
    }
    whole = archives['two.zip']
    archives['short-central.zip'] = whole[:-22] + whole[-22:-12] + struct.pack(
        '<II', 9999, len(whole) - 22 - 46 * 2 - 14) + whole[-4:]
    paths = []
    for name, data in sorted(archives.items()):
        path = os.path.join(work, name)
        with open(path, 'wb') as f:
            f.write(data)
        paths.append(path)
    return paths


def libzip_answers(program, work):
    """What zip_listing prints for every archive of the repository, whole
    and cut off, for odd_archives and for the archive it writes."""
    answers = {}
    cuts = os.path.join(work, 'cuts')
    os.makedirs(cuts, exist_ok=True)
    for archive in repository_files('.zip'):
        path = os.path.join(REPO, archive)
        answers[archive] = run(program, path, env=UTC).decode('utf-8')
        with open(path, 'rb') as f:
            data = f.read()
        for length in cut_lengths(path):
            cut = os.path.join(cuts, 'cut.zip')
            with open(cut, 'wb') as f:
                f.write(data[:length])
            answers['%s@%d' % (archive, length)] = run(program, cut, env=UTC).decode('utf-8')
    for path in odd_archives(work):
        answers['odd/' + os.path.basename(path)] = run(program, path, env=UTC).decode('utf-8')
    made = os.path.join(work, 'made')
    os.makedirs(made, exist_ok=True)
    answers['write'] = run(program, 'write', made, env=UTC).decode('utf-8')
    return answers


def write_json(path, value):
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        json.dump(value, f, indent=1, sort_keys=True)
        f.write('\n')


# --------------------------------------------------------------- HarfBuzz
IN_CI = bool(os.environ.get('CI') or os.environ.get('GITHUB_ACTIONS'))
HARFBUZZ_COMPAT = os.path.join(REPO, 'libgraphics', 'src')


def cxx_compiler():
    for name in ('c++', 'g++', 'clang++'):
        path = shutil.which(name)
        if path:
            return path
    return None


def icu_flags():
    """(compiler flags, linker flags) of the machine's ICU, or None."""
    if not shutil.which('pkg-config'):
        return None
    flags = []
    for which in ('--cflags', '--libs'):
        result = subprocess.run(['pkg-config', which, 'icu-uc'], stdout=subprocess.PIPE,
                                stderr=subprocess.DEVNULL, universal_newlines=True)
        if result.returncode != 0:
            return None
        flags.append(result.stdout.split())
    return tuple(flags)


def can_shape():
    if not CAN_COMPILE:
        return WHY_NOT
    if cxx_compiler() is None:
        return 'HarfBuzz needs a C++ compiler (c++, g++ or clang++)'
    if icu_flags() is None:
        return "HarfBuzz's test needs ICU's headers (pkg-config icu-uc: the package libicu-dev)"
    return None


def harfbuzz_gyp(thirdparty):
    return ast.literal_eval(read(os.path.join(thirdparty, 'libharfbuzz', 'libharfbuzz.gyp')))['targets'][0]


def is_harfbuzz_0_9_28(thirdparty):
    return os.path.isfile(os.path.join(thirdparty, 'libharfbuzz', 'src', 'hb-ucdn', 'ucdn.c'))


def build_harfbuzz(work, thirdparty, checked=False):
    """harfbuzz_shape, built with the HarfBuzz and FreeType of a
    thirdparty/ folder: the library from the sources and defines of its
    .gyp file, the program through harfbuzz-compat.h; or, where the
    folder holds 0.9.28, as the engine called that. checked: with the
    compiler's address checks in all of it, and its checks of undefined
    behaviour in HarfBuzz and the program (tools/ci/fuzz_harfbuzz.py)."""
    address = ['-g', '-fsanitize=address', '-fno-omit-frame-pointer'] if checked else []
    undefined = ['-fsanitize=undefined', '-fno-sanitize-recover=undefined'] if checked else []
    root = os.path.join(thirdparty, 'libharfbuzz')
    target = harfbuzz_gyp(thirdparty)
    old = is_harfbuzz_0_9_28(thirdparty)
    icu_cflags, icu_libs = icu_flags()
    freetype_root = os.path.join(thirdparty, 'libfreetype')
    freetype = build_archive(work, 'freetype-for-harfbuzz', freetype_root,
                             gyp_c_sources(os.path.join(freetype_root, 'libfreetype.gyp')),
                             ['include', 'src'], ['FT2_BUILD_LIBRARY'], address)
    includes = ['-I' + os.path.join(root, d) for d in target['include_dirs']]
    includes += ['-I' + os.path.join(freetype_root, 'include')] + icu_cflags
    defines = ['-D' + d for d in target['defines']]
    objdir = os.path.join(work, 'harfbuzz')
    os.makedirs(objdir, exist_ok=True)
    objects = []
    for i, source in enumerate(target['sources']):
        obj = os.path.join(objdir, '%03d.o' % i)
        if source.endswith('.c'):
            command = [compiler(), '-O1']
        elif old:
            # 0.9.28 tests `this` against null, which a current compiler
            # takes out when it optimizes, and is not C++11; ICU's headers
            # (hb-icu.cc) need a later C++
            command = [cxx_compiler(), '-O0', '-fno-delete-null-pointer-checks',
                       '-std=gnu++17' if source.endswith('hb-icu.cc') else '-std=gnu++98']
        else:
            # (the build's -std)
            command = [cxx_compiler(), '-O1', '-std=c++17']
        subprocess.run(command + ['-c', '-w'] + address + undefined + includes + defines
                       + [os.path.join(root, source), '-o', obj], check=True)
        objects.append(obj)
    program = os.path.join(work, 'harfbuzz_shape')
    subprocess.run([cxx_compiler(), '-O1', '-w', '-std=gnu++17'] + address + undefined + includes
                   + ['-I' + HARFBUZZ_COMPAT]
                   + (['-DHARFBUZZ_AS_0_9_28'] if old else [])
                   + [os.path.join(FIXTURES, 'harfbuzz_shape.cpp')] + objects + [freetype]
                   + icu_libs + ['-lz', '-lm', '-o', program], check=True)
    return program


class Numbers:
    """The same numbers on every Python (random's are not promised)."""

    def __init__(self, seed):
        self.state = seed

    def below(self, n):
        self.state = (self.state * 6364136223846793005 + 1442695040888963407) & 0xFFFFFFFFFFFFFFFF
        return (self.state >> 33) % n


def span(first, last):
    return list(range(first, last + 1))


# Characters, by the part of the corpus they make. Each is shaped alone,
# doubled, between A and B, and in runs with the others of its part.
HARFBUZZ_CHARACTERS = [
    ('latin', span(0x20, 0x7E)),
    ('latin1', span(0xA0, 0xFF) + span(0x20, 0x7E)),
    ('latinext', span(0x100, 0x17F) + span(0x1E00, 0x1EFF) + span(0x41, 0x7A)),
    ('greek', span(0x370, 0x3FF) + [0x20, 0x2E, 0x2C]),
    ('cyrillic', span(0x400, 0x4FF) + [0x20, 0x2E, 0x2C]),
    ('punctuation', span(0x2000, 0x206F) + span(0x20A0, 0x20BF) + span(0x2100, 0x214F) + span(0x41, 0x5A)),
    ('combining', span(0x300, 0x36F) + span(0x41, 0x7A)),
    ('hebrew', span(0x590, 0x5FF) + [0x20, 0x31]),
    ('arabic', span(0x600, 0x6FF) + [0x20, 0x31]),
    ('devanagari', span(0x900, 0x97F) + [0x20]),
    ('thai', span(0xE00, 0xE7F) + [0x20]),
    ('cjk', span(0x3040, 0x30FF) + span(0x4E00, 0x4E80) + span(0xAC00, 0xAC40) + [0x20, 0x41]),
    ('emoji', span(0x1F600, 0x1F64F) + [0x200D, 0xFE0F, 0x2764, 0x1F468, 0x1F469, 0x1F466, 0x1F3FB, 0x20]),
]
HARFBUZZ_RIGHT_TO_LEFT = ('hebrew', 'arabic', 'hebrew sentences', 'arabic sentences', 'persian sentences')
# Sentences: each whole, each word, and every piece of a word up to six
# characters long that does not begin with a mark
HARFBUZZ_SENTENCES = [
    ('latin sentences', 'The quick brown fox jumps over the lazy dog. AVATAR Type Wave fi fl ffi office '
                        'affluent Tölvé naïve façade Żółć ÀÉÎÕÜ '
                        '1/2 3/4 é ä́ To. V, Y; "quoted" don\'t'),
    ('greek sentences', 'Γειά σου κόσμε αυτή '
                        'είναι μια δοκιμή '
                        'ελληνικού κειμένου '
                        'Αθήνα ΐ ά ώ'),
    ('cyrillic sentences', 'Привет мир это '
                           'проверка русского '
                           'текста Съешь ещё '
                           'этих мягких '
                           'французских булок '
                           'Київ їжак ґанок'),
    ('hebrew sentences', 'שלום עולם זהו מבחן '
                         'של טקסט בעברית '
                         'בְּרֵאשִׁית בָּרָא '
                         'אֱלֹהִים אֵת '
                         'הַשָּׁמַיִם וְאֵת '
                         'הָאָרֶץ ירושלים '
                         'תל אביב 2026'),
    ('arabic sentences', 'مرحبا بالعالم هذا '
                         'اختبار للنص العربي '
                         'بِسْمِ اللَّهِ '
                         'الرَّحْمَٰنِ '
                         'الرَّحِيمِ الحمد '
                         'لله رب العالمين لا '
                         'إله إلا الله محمد '
                         '١٢٣ القاهرة'),
    ('persian sentences', 'سلام دنیا این یک '
                          'آزمایش متن فارسی '
                          'است می‌خواهم '
                          'کتاب‌ها گچ پژ'),
    ('hindi sentences', 'नमस्ते दुनिया यह '
                        'हिंदी पाठ का '
                        'परीक्षण है '
                        'क्षत्रिय ज्ञान '
                        'श्री कृष्ण '
                        'प्रार्थना '
                        'विद्यालय '
                        'हिन्दुस्तान '
                        'किताबें द्वारा '
                        'संस्कृत'),
    ('thai sentences', 'สวัสดีชาวโลก '
                       'นี่คือการทดสอบ'
                       'ข้อความภาษาไทย '
                       'น้ำ ผู้ใหญ่ ที่นี่ '
                       'กรุงเทพมหานคร '
                       'ปีใหม่ ก็ได้ เป็ด'),
    ('bengali sentences', 'নমস্কার বিশ্ব এটি '
                          'বাংলা পাঠ্যের '
                          'পরীক্ষা ক্ষুদ্র '
                          'জ্ঞান শ্রী কৃষ্ণ '
                          'প্রার্থনা '
                          'বিদ্যালয়'),
    ('tamil sentences', 'வணக்கம் உலகம் இது '
                        'தமிழ் உரை சோதனை '
                        'ஸ்ரீ கொடுக்கை '
                        'தொழில்நுட்பம்'),
    ('korean sentences', '안녕하세요 세계 한국어 텍스트 시험입니다 값 닭 읽다 없다 '
                         '괜찮아요 대한민국 훈민정음'),
    ('japanese sentences', 'こんにちは世界、これは日本語のテストです。パーティー '
                           'ガギグゲゴ ぱぴぷぺぽ 東京都 「引用」'),
    ('chinese sentences', '你好世界，这是中文测试。繁體中文測試；「引號」《書名》 １２３'),
    ('vietnamese sentences', 'Xin chào thế giới, đây là văn bản tiếng Việt thử nghiệm. '
                             'Nguyễn Trường Tộ ưỡn ẹo quỷ quyệt'),
    ('mixed sentences', 'Hello नमस्ते 안녕 שלום مرحبا 你好 สวัสดี world 123 '
                        'नमस्ते Hello 값 é ñ; مرحبا Hello é 안녕 (x) [y]; שלום Hello (é) 값'),
]
HARFBUZZ_SIZES = (9, 12, 13, 18, 24, 36)
# Where 15.2.0 shapes otherwise than 0.9.28 did, and nowhere else. What
# it gives there is written down (harfbuzz.differences) and held too.
# - 'arabic': text that begins with a mark. 0.9.28 gave the mark a cluster
#   after the letter's, and the engine then left the mark out of what it
#   drew with another font; it is in the letter's cluster now.
HARFBUZZ_MAY_DIFFER = ('arabic',)
# - A font with no space glyph (an icon font): an invisible character
#   (a soft hyphen, a joiner, a direction mark) at the start of text the
#   font has no glyphs for was dropped by 0.9.28, and is now part of what
#   the engine draws with another font, where it is as invisible.
HARFBUZZ_FONTS_WITHOUT_A_SPACE = ('lcideicons.ttf',)


def plain_sfnt(tables):
    """A font file from its tables: the directory, in the tags' order,
    and each table's bytes on a four-byte boundary."""
    data = b'\x00\x01\x00\x00' + struct.pack('>HHHH', len(tables), 0, 0, 0)
    offset = 12 + 16 * len(tables)
    body = b''
    for tag, content in sorted(tables):
        content += b'\0' * (-len(content) % 4)
        data += struct.pack('>4sIII', tag, 0, offset + len(body), len(content))
        body += content
    return data + body


def plain_font(advances, tables=()):
    """A TrueType font with an empty glyph of the advance given for each
    character, and nothing else unless `tables` brings it: no GSUB, GPOS
    or GDEF. {character: advance}; the glyph of a character is glyph_of's."""
    characters = sorted(advances)
    count = len(characters) + 1
    head = struct.pack('>IIIIHHQQhhhhHHhhh', 0x00010000, 0x00010000, 0, 0x5F0F3CF5, 0, 1000, 0, 0,
                       0, 0, 1000, 1000, 0, 8, 2, 0, 0)
    hhea = struct.pack('>IhhhHhhhhhhhhhhhH', 0x00010000, 800, -200, 0, 1000, 0, 0, 1000, 1, 0, 0, 0, 0, 0, 0, 0, count)
    maxp = struct.pack('>IH', 0x00010000, count) + b'\0' * 26
    hmtx = struct.pack('>Hh', 500, 0) + b''.join(struct.pack('>Hh', advances[c], 0) for c in characters)
    loca = b'\0' * (2 * (count + 1))
    # cmap format 4, a segment for each character
    segments = [(c, c, (i + 1 - c) & 0xFFFF) for i, c in enumerate(characters)] + [(0xFFFF, 0xFFFF, 1)]
    n = len(segments)
    sub = (b''.join(struct.pack('>H', e) for _, e, _ in segments) + b'\0\0'
           + b''.join(struct.pack('>H', s) for s, _, _ in segments)
           + b''.join(struct.pack('>H', d) for _, _, d in segments) + b'\0\0' * n)
    sub = struct.pack('>HHHHHHH', 4, 14 + len(sub), 0, n * 2, 2, 0, 0) + sub
    cmap = struct.pack('>HHHHI', 0, 1, 3, 1, 12) + sub
    return plain_sfnt([(b'head', head), (b'hhea', hhea), (b'maxp', maxp), (b'hmtx', hmtx), (b'loca', loca),
                       (b'glyf', b''), (b'cmap', cmap)] + list(tables))


def glyph_of(advances, character):
    """The glyph plain_font gives a character."""
    return sorted(advances).index(character) + 1


def layout_coverage(glyphs):
    return struct.pack('>HH', 1, len(glyphs)) + b''.join(struct.pack('>H', g) for g in sorted(glyphs))


def layout_single(mapping):
    """(lookup type, subtable): each glyph replaced by another. {glyph: glyph}"""
    glyphs = sorted(mapping)
    table = struct.pack('>HHH', 2, 6 + 2 * len(glyphs), len(glyphs)) + b''.join(struct.pack('>H', mapping[g]) for g in glyphs)
    return 1, table + layout_coverage(glyphs)


def layout_ligature(glyphs, ligature):
    """(lookup type, subtable): the glyphs, in a row, replaced by one."""
    table = struct.pack('>HHHH', 1, 8 + 4 + 4 + 2 * (len(glyphs) - 1), 1, 8)
    table += struct.pack('>HH', 1, 4) + struct.pack('>HH', ligature, len(glyphs))
    table += b''.join(struct.pack('>H', g) for g in glyphs[1:])
    return 4, table + layout_coverage(glyphs[:1])


def layout_after(before, glyphs, lookup):
    """(lookup type, subtable): the glyphs, in a row and after the glyph
    `before`, given to another lookup of the font."""
    head = 2 + 2 + 2 + 2 + 2 * len(glyphs) + 2 + 2 + 4
    coverages = [layout_coverage([g]) for g in [before] + list(glyphs)]
    offsets = [head + sum(len(c) for c in coverages[:i]) for i in range(len(coverages))]
    table = struct.pack('>HHH', 3, 1, offsets[0]) + struct.pack('>H', len(glyphs))
    table += b''.join(struct.pack('>H', o) for o in offsets[1:]) + struct.pack('>HHHH', 0, 1, 0, lookup)
    assert len(table) == head
    return 6, table + b''.join(coverages)


def layout_multiple(glyph, glyphs):
    """(lookup type, subtable): the glyph replaced by several."""
    table = struct.pack('>HHHH', 1, 8 + 2 + 2 * len(glyphs), 1, 8)
    table += struct.pack('>H', len(glyphs)) + b''.join(struct.pack('>H', g) for g in glyphs)
    return 2, table + layout_coverage([glyph])


def layout_mark_on_base(mark, mark_anchor, base, base_anchor):
    """(lookup type, subtable) of GPOS: the mark's anchor put on the
    base's. An anchor is (x, y)."""
    marks = struct.pack('>HHH', 1, 0, 6) + struct.pack('>Hhh', 1, *mark_anchor)
    bases = struct.pack('>HH', 1, 4) + struct.pack('>Hhh', 1, *base_anchor)
    coverages = layout_coverage([mark]) + layout_coverage([base])
    table = struct.pack('>HHHHHH', 1, 12, 18, 1, 24, 24 + len(marks))
    return 4, table + coverages + marks + bases


def layout_gsub(script, features, lookups, table=b'GSUB'):
    """A GSUB table of one script (or, by `table`, a GPOS one).
    features: [(tag, [lookup])]; lookups: what layout_single,
    layout_ligature, layout_after, layout_multiple and
    layout_mark_on_base made."""
    features = sorted(features)
    language = struct.pack('>HHH', 0, 0xFFFF, len(features)) + b''.join(struct.pack('>H', i) for i in range(len(features)))
    scripts = struct.pack('>H4sH', 1, script, 8) + struct.pack('>HH', 4, 0) + language
    records, tables = b'', b''
    for tag, indexes in features:
        records += struct.pack('>4sH', tag, 2 + 6 * len(features) + len(tables))
        tables += struct.pack('>HH', 0, len(indexes)) + b''.join(struct.pack('>H', i) for i in indexes)
    feature_list = struct.pack('>H', len(features)) + records + tables
    offsets, tables = b'', b''
    for kind, subtable in lookups:
        offsets += struct.pack('>H', 2 + 2 * len(lookups) + len(tables))
        tables += struct.pack('>HHHH', kind, 0, 1, 8) + subtable
    lookup_list = struct.pack('>H', len(lookups)) + offsets + tables
    return (table, struct.pack('>IHHH', 0x00010000, 10, 10 + len(scripts), 10 + len(scripts) + len(feature_list))
            + scripts + feature_list + lookup_list)


def layout_marks(glyphs):
    """A GDEF table that calls the glyphs marks."""
    glyphs = sorted(glyphs)
    return (b'GDEF', struct.pack('>IHHHH', 0x00010000, 12, 0, 0, 0) + struct.pack('>HH', 2, len(glyphs))
            + b''.join(struct.pack('>HHH', g, g, 3) for g in glyphs))


# SARA AM in a font that has no glyph for it but has its two parts, each
# with an advance of its own: what 0.9.28 gave (written down from it), in
# Lao and in Thai. Its shaper took SARA AM apart before anything else,
# moved the Nikhahit before a tone mark, kept all of it in the cluster of
# the letter before, and left the Nikhahit the advance the font gives it
# (it had the SARA AM's category, a letter's); a Nikhahit typed as itself
# is a mark, and has none. A current HarfBuzz makes the Nikhahit a mark in
# both cases, and this file's caller would have taken the SARA AM apart
# first: a pull request review found the first in DejaVu Sans Mono's Lao,
# where every SARA AM came out narrower.
SARA_AM_FONT = {0x41: 600, 0xE99: 500, 0xEB2: 400, 0xECD: 300, 0xEC8: 200,
                0xE19: 510, 0xE32: 410, 0xE4D: 310, 0xE48: 210}
SARA_AM_AS_0_9_28 = (
    ('10 0 e99,eb3', '6@0+320,0/0,0 9@0+192,0/0,0 7@0+256,0/0,0'),
    ('10 0 e99,ec8,eb3', '6@0+320,0/0,0 9@0+192,0/0,0 8@0+0,0/0,0 7@0+256,0/0,0'),
    ('10 0 e99,ecd,eb2', '6@0+320,0/0,0 9@0+0,0/0,0 7@2+256,0/0,0'),
    ('10 0 e19,e33', '2@0+326,0/0,0 5@0+198,0/0,0 3@0+262,0/0,0'),
    ('10 0 e19,e48,e33', '2@0+326,0/0,0 5@0+198,0/0,0 4@0+0,0/0,0 3@0+262,0/0,0'),
    ('10 0 e19,e4d,e32', '2@0+326,0/0,0 5@0+0,0/0,0 3@2+262,0/0,0'),
    # in text of another script the shaper for Thai is not the one, and
    # the two parts come from the decomposition as marks do
    ('10 0 41,eb3,41', '1@0+384,0/0,0 9@1+0,0/0,0 7@1+256,0/0,0 1@2+384,0/0,0'),
)


# Arabic in a font that has the Arabic presentation forms and no GSUB (GNU
# Unifont is one): 0.9.28 chose each letter's form and made the ligatures
# of LAM with ALEF, and no others. A current HarfBuzz also makes the
# forms' other ligatures (LAM MEEM, LAM MEEM HAH, a shadda with a vowel),
# each one glyph where there were two or three, so words became narrower.
ARABIC_FORMS_FONT = dict([(c, 500) for c in list(range(0x621, 0x653)) + list(range(0xFB50, 0xFE00))
                          + list(range(0xFE70, 0xFF00))] + [(0x20, 250)])
ARABIC_FORMS_AS_0_9_28 = (
    ('10 1 644,645', '854@1+320,0/0,0 851@0+320,0/0,0'),
    ('10 1 644,627', '879@0+320,0/0,0'),
    ('10 1 645,644,627', '880@1+320,0/0,0 855@0+320,0/0,0'),
    ('10 1 644,645,62d', '790@2+320,0/0,0 856@1+320,0/0,0 851@0+320,0/0,0'),
    ('10 1 628,651,64e', '47@0+0,0/0,8 50@0+0,0/0,4 771@0+320,0/0,0'),
    ('10 1 628,64a,646', '858@2+320,0/0,0 872@1+320,0/0,0 773@0+320,0/0,0'),
    ('10 1 627,644,644,647', '862@3+320,0/0,0 852@2+320,0/0,0 851@1+320,0/0,0 769@0+320,0/0,0'),
    ('10 1 641,64a', '870@1+320,0/0,0 839@0+320,0/0,0'),
)
# Korean written in jamo, in a font that has the jamo and no syllables:
# the jamo of a syllable are one cluster (so the engine's caret steps over
# the syllable), typed as jamo or as a syllable the font does not have.
JAMO_FONT = dict((c, 600) for c in range(0x1100, 0x1200))
JAMO_AS_0_9_28 = (
    ('10 0 1112,1161,11ab', '19@0+384,0/0,0 98@0+384,0/0,0 172@0+384,0/0,0'),
    ('10 0 1100,1173', '1@0+384,0/0,0 116@0+384,0/0,0'),
    ('10 0 d55c', '19@0+384,0/0,0 98@0+384,0/0,0 172@0+384,0/0,0'),
    ('10 0 1112,1161,11ab,1100,1173,11af',
     '19@0+384,0/0,0 98@0+384,0/0,0 172@0+384,0/0,0 1@3+384,0/0,0 116@3+384,0/0,0 176@3+384,0/0,0'),
    ('10 0 111b,117e,11de', '28@0+384,0/0,0 127@0+384,0/0,0 223@0+384,0/0,0'),
)


# Sinhala in a font made as Windows fonts for it were (GNU FreeSerif is
# one). 0.9.28 shaped Sinhala in its Indic shaper; a current HarfBuzz
# gives it to another one, and three things came out differently in real
# Sinhala words:
# - a vowel sign of two parts (U+0DDA, U+0DDC to U+0DDE) is U+0DD9 before
#   the consonant and the character itself after it, which the font's
#   'pstf' feature then gives its second-half form (0xE000 here);
# - that form keeps its advance though the font calls it a mark;
# - RA with AL-LAKUNA becomes a repaya (0xE001) only when a ZERO WIDTH
#   JOINER asks for it, and the repaya goes straight after its consonant,
#   before a yansaya (0xE002).
SINHALA_FONT = {0xD9A: 600, 0xDB6: 610, 0xDB8: 620, 0xDBA: 630, 0xDBB: 640, 0xDCA: 100, 0xDCF: 300,
                0xDD9: 400, 0xDDA: 410, 0xDDC: 420, 0xDDD: 430, 0x200D: 0,
                0xE000: 350, 0xE001: 110, 0xE002: 360}


def sinhala_tables():
    def g(c):
        return glyph_of(SINHALA_FONT, c)
    return [layout_gsub(b'sinh', [(b'pstf', [0]), (b'rphf', [1]), (b'vatu', [2])],
                        [layout_single({g(0xDDD): g(0xE000)}),
                         layout_ligature([g(0xDBB), g(0xDCA), g(0x200D)], g(0xE001)),
                         layout_ligature([g(0xDCA), g(0x200D), g(0xDBA)], g(0xE002))]),
            layout_marks([g(0xDCA), g(0xE000), g(0xE001)])]


SINHALA_AS_0_9_28 = (
    ('10 0 db6,ddd', '8@0+256,0/0,0 2@0+390,0/0,0 13@0+224,0/0,0'),
    ('10 0 db6,ddc', '8@0+256,0/0,0 2@0+390,0/0,0 7@0+192,0/0,0'),
    ('10 0 db6,dd9,dcf,dca', '8@0+256,0/0,0 2@0+390,0/0,0 7@0+192,0/0,0 6@0+64,0/0,0'),
    ('10 0 dbb,dca,db8', '5@0+410,0/0,0 6@0+64,0/0,0 3@2+397,0/0,0'),
    ('10 0 dbb,dca,200d,db8', '3@0+397,0/0,0 14@0+70,0/0,0'),
    ('10 0 d9a,dcf,dbb,dca,200d,dba,dca,200d,dba', '1@0+384,0/0,0 7@0+192,0/0,0 4@2+403,0/0,0 14@2+70,0/0,0 15@2+230,0/0,0'),
    ('10 0 db8,dca,200d,dba,ddd', '8@0+256,0/0,0 3@0+397,0/0,0 15@0+230,0/0,0 13@0+224,0/0,0'),
)


# Malayalam in a font whose 'blwf' feature gives a consonant its form
# below only after certain consonants (GNU FreeSans is one). 0.9.28 asked
# such a feature about the consonant alone, as it does in the other
# scripts' newer fonts, found no form, and made that consonant the base of
# its syllable; a current HarfBuzz makes Malayalam an exception, and the
# conjuncts of real words came out as other glyphs.
MALAYALAM_FONT = {0xD15: 600, 0xD38: 610, 0xD4D: 100, 0xD3E: 300, 0xD46: 310, 0xE010: 50}


def malayalam_tables():
    def g(c):
        return glyph_of(MALAYALAM_FONT, c)
    return [layout_gsub(b'mlm2', [(b'blwf', [0])],
                        [layout_after(g(0xD38), [g(0xD4D), g(0xD15)], 1),
                         layout_ligature([g(0xD4D), g(0xD15)], g(0xE010))])]


MALAYALAM_AS_0_9_28 = (
    ('10 0 d38,d4d,d15,d3e', '2@0+390,0/0,0 5@0+64,0/0,0 1@2+384,0/0,0 3@2+192,0/0,0'),
    ('10 0 d38,d4d,d15,d46', '2@0+390,0/0,0 5@0+64,0/0,0 4@2+198,0/0,0 1@2+384,0/0,0'),
    ('10 0 d15,d4d,d15', '1@0+384,0/0,0 5@0+64,0/0,0 1@2+384,0/0,0'),
)


# A mark after a letter that the font has made two glyphs of: 0.9.28 put
# a mark on the first glyph of the two or on neither, so where the font
# has an anchor only on the second the mark stayed where it was. A
# current HarfBuzz puts it on the second. Noto Sans Myanmar is made so: it
# puts a spacer (as 0xE020 here) before the first letter of a word, and a
# consonant written under that letter is its mark.
MARK_AFTER_TWO_FONT = {0x41: 600, 0x42: 610, 0x301: 0, 0xE020: 80}


def mark_after_two_tables():
    def g(c):
        return glyph_of(MARK_AFTER_TWO_FONT, c)
    return [layout_gsub(b'latn', [(b'ccmp', [0])], [layout_multiple(g(0x41), [g(0xE020), g(0x41)])]),
            layout_gsub(b'latn', [(b'mark', [0])],
                        [layout_mark_on_base(g(0x301), (0, 500), g(0x41), (300, 700))], b'GPOS'),
            layout_marks([g(0x301)])]


MARK_AFTER_TWO_AS_0_9_28 = (
    ('10 0 41,301', '4@0+51,0/0,0 1@0+384,0/0,0 3@0+0,0/0,0'),
    ('10 0 42,41,301', '2@0+390,0/0,0 4@1+51,0/0,0 1@1+384,0/0,0 3@1+0,0/0,0'),
    ('10 0 42,301', '2@0+390,0/0,0 3@0+0,0/0,0'),
)
# (name, the font's characters, the text and 0.9.28's glyphs for it,
# the font's layout tables)
MADE_FONTS = (('sara-am', SARA_AM_FONT, SARA_AM_AS_0_9_28, None), ('arabic-forms', ARABIC_FORMS_FONT, ARABIC_FORMS_AS_0_9_28, None),
              ('jamo', JAMO_FONT, JAMO_AS_0_9_28, None), ('sinhala', SINHALA_FONT, SINHALA_AS_0_9_28, sinhala_tables),
              ('malayalam', MALAYALAM_FONT, MALAYALAM_AS_0_9_28, malayalam_tables),
              ('mark-after-two', MARK_AFTER_TWO_FONT, MARK_AFTER_TWO_AS_0_9_28, mark_after_two_tables))


def harfbuzz_corpus():
    """[(part, the program's input line)], the same on every machine."""
    numbers = Numbers(7)
    lines = []

    def add(part, size, characters):
        lines.append((part, '%d %d %s' % (size, 1 if part in HARFBUZZ_RIGHT_TO_LEFT else 0,
                                          ','.join('%x' % c for c in characters))))

    ascii_characters = HARFBUZZ_CHARACTERS[0][1]
    pairs = [(a, b) for a in ascii_characters for b in ascii_characters]
    for start in range(0, len(pairs), 40):
        characters = []
        for a, b in pairs[start:start + 40]:
            characters += [a, b, 0x20]
        add('latin', 12, characters)
    for part, characters in HARFBUZZ_CHARACTERS:
        for size in HARFBUZZ_SIZES:
            for _ in range(40):
                add(part, size, [characters[numbers.below(len(characters))]
                                 for _ in range(1 + numbers.below(24))])
        for c in characters:
            add(part, 12, [c])
            add(part, 12, [c, c])
            add(part, 12, [0x41, c, 0x42])
    for part, text in HARFBUZZ_SENTENCES:
        words = text.split(' ')
        for size in HARFBUZZ_SIZES:
            add(part, size, [ord(c) for c in text])
            for word in words:
                add(part, size, [ord(c) for c in word])
        for word in words:
            for i in range(len(word)):
                # (no word begins with a mark: see HARFBUZZ_MAY_DIFFER)
                if unicodedata.category(word[i]).startswith('M'):
                    continue
                for j in range(i + 1, min(len(word), i + 6) + 1):
                    add(part, 12, [ord(c) for c in word[i:j]])
    return lines


def as_the_engine_uses(line, right_to_left):
    """A line of harfbuzz_shape's output as OXTHarfbuzzShape uses it. A
    cluster with a missing glyph (glyph 0) is shaped again in another
    font, with every such cluster that follows it, as one piece of the
    text; all that is used of them is where the piece starts, which is
    the cluster of its first glyph, or of its last in right-to-left text
    (cluster_to_char_bounds). So such a run is that alone here."""
    glyphs = line.split()
    missing = set(g.split('@')[1].split('+')[0] for g in glyphs if g.startswith('0@'))
    used = []
    run = []
    for glyph in glyphs + ['']:
        cluster = glyph.split('@')[1].split('+')[0] if glyph else None
        if cluster in missing:
            run.append(cluster)
            continue
        if run:
            used.append('missing@' + (run[-1] if right_to_left else run[0]))
            run = []
        if glyph:
            used.append(glyph)
    return ' '.join(used)


def harfbuzz_lines(program, font, corpus):
    """{part: [line of what the engine uses]} for one font."""
    text = '\n'.join(line for _, line in corpus) + '\n'
    output = run(program, os.path.join(REPO, font), stdin=text.encode('ascii')).decode('ascii').split('\n')
    if len(output) != len(corpus) + 1:
        raise RuntimeError('harfbuzz_shape printed %d lines for %d of text in %s'
                           % (len(output) - 1, len(corpus), font))
    parts = {}
    for (part, source), line in zip(corpus, output):
        parts.setdefault(part, []).append(as_the_engine_uses(line, source.split(' ')[1] == '1'))
    return parts


def harfbuzz_digests(program):
    """{'corpus': SHA-256 of the text, 'fonts': {font: {part: SHA-256 of
    its lines}}}"""
    corpus = harfbuzz_corpus()
    digests = {}
    for font in font_files():
        parts = harfbuzz_lines(program, font, corpus)
        digests[font] = dict((part, hashlib.sha256('\n'.join(lines).encode('ascii')).hexdigest())
                             for part, lines in parts.items())
    text = '\n'.join(part + ' ' + line for part, line in corpus)
    return {'corpus': hashlib.sha256(text.encode('ascii')).hexdigest(), 'fonts': digests}


def harfbuzz_differences(expected, actual):
    """{font: {part: digest}} of what is not 0.9.28's."""
    differences = {}
    for font in sorted(actual['fonts']):
        for part in sorted(actual['fonts'][font]):
            if expected['fonts'].get(font, {}).get(part) != actual['fonts'][font][part]:
                differences.setdefault(font, {})[part] = actual['fonts'][font][part]
    return differences


def pin_harfbuzz_differences():
    work = tempfile.mkdtemp()
    try:
        expected = json.loads(read(os.path.join(FIXTURES, 'harfbuzz.expected')))
        actual = harfbuzz_digests(build_harfbuzz(work, THIRDPARTY))
        write_json(os.path.join(FIXTURES, 'harfbuzz.differences'), harfbuzz_differences(expected, actual))
    finally:
        shutil.rmtree(work)


def pin(thirdparty):
    """Writes the answers from the libraries of another thirdparty/."""
    work = tempfile.mkdtemp()
    try:
        sqlite = build_sqlite(work, thirdparty)
        corpus = read(os.path.join(FIXTURES, 'sqlite_values.txt'))
        with open(os.path.join(FIXTURES, 'sqlite_values.expected'), 'wb') as f:
            f.write(run(sqlite, stdin=corpus.encode('utf-8')))
        expat = build_expat(work, thirdparty)
        for document in EXPAT_DOCUMENTS:
            for namespaces in (True, False):
                name = document + ('.ns' if namespaces else '.plain') + '.expected'
                with open(os.path.join(FIXTURES, 'expat', name), 'w',
                          encoding='utf-8', newline='\n') as f:
                    f.write(expat_events(expat, document, namespaces))
        freetype = build_freetype(work, thirdparty)
        with open(os.path.join(FIXTURES, 'freetype.expected'), 'w',
                  encoding='utf-8', newline='\n') as f:
            json.dump(freetype_digests(freetype), f, indent=1, sort_keys=True)
            f.write('\n')
        write_json(os.path.join(FIXTURES, 'giflib.expected'),
                   giflib_answers(build_giflib(work, thirdparty)))
        write_json(os.path.join(FIXTURES, 'libzip.expected'),
                   libzip_answers(build_libzip(work, thirdparty), work))
        if can_shape() is None:
            write_json(os.path.join(FIXTURES, 'harfbuzz.expected'),
                       harfbuzz_digests(build_harfbuzz(work, thirdparty)))
        else:
            print('harfbuzz.expected is left as it is: ' + can_shape())
    finally:
        shutil.rmtree(work)


class Sources(unittest.TestCase):
    """What the updates must keep in the sources (every platform)."""

    def test_versions_agree_with_their_origin_files(self):
        sqlite = read(os.path.join(THIRDPARTY, 'libsqlite', 'include', 'sqlite3.h'))
        version = re.search(r'#\s*define SQLITE_VERSION\s+"([^"]+)"', sqlite).group(1)
        self.assertIn('sqlite-%s' % version,
                      read(os.path.join(THIRDPARTY, 'libsqlite', 'ORIGIN')))
        expat = read(os.path.join(THIRDPARTY, 'libexpat', 'lib', 'expat.h'))
        version = '.'.join(re.search(r'#\s*define XML_%s_VERSION\s+(\d+)' % part,
                                     expat).group(1)
                           for part in ('MAJOR', 'MINOR', 'MICRO'))
        self.assertIn('expat-%s' % version,
                      read(os.path.join(THIRDPARTY, 'libexpat', 'ORIGIN')))
        self.assertIn('"expat %s"' % version,
                      read(os.path.join(THIRDPARTY, 'libexpat', 'expat_config.h')))
        freetype = read(os.path.join(THIRDPARTY, 'libfreetype', 'include',
                                     'freetype', 'freetype.h'))
        version = '.'.join(re.search(r'#\s*define FREETYPE_%s\s+(\d+)' % part,
                                     freetype).group(1)
                           for part in ('MAJOR', 'MINOR', 'PATCH'))
        self.assertIn('FreeType %s' % version,
                      read(os.path.join(THIRDPARTY, 'libfreetype', 'ORIGIN')))

    def test_the_driver_keeps_fifteen_digits(self):
        # SQLite 3.53 and later write 17 digits unless told otherwise
        driver = read(os.path.join(THIRDPARTY, 'libsqlite', 'src',
                                   'sqlitedataset.cpp'))
        self.assertRegex(driver, r'sqlite3_db_config\(conn, SQLITE_DBCONFIG_FP_DIGITS, 15,')

    def test_quote_and_json_follow_the_setting(self):
        sqlite = read(os.path.join(THIRDPARTY, 'libsqlite', 'src', 'sqlite3.c'))
        self.assertEqual(sqlite.count('nFpDigit==15'), 2,
                         "OXT-Beyond's change to quote() and the JSON "
                         "functions (thirdparty/libsqlite/ORIGIN)")

    def test_regexp_is_the_releases(self):
        # The release's file, unchanged: its SHA3-256 (with the line ends
        # it was released with) is the one ORIGIN gives
        regexp = read(os.path.join(THIRDPARTY, 'libsqlite', 'ext', 'misc', 'regexp.c'))
        digest = hashlib.sha3_256(regexp.encode('utf-8')).hexdigest()
        self.assertIn(digest, read(os.path.join(THIRDPARTY, 'libsqlite', 'ORIGIN')))

    def test_the_math_functions_are_sqlites_code(self):
        # sqlitefunctions.c carries SQLite's math functions as sqlite3.c has
        # them (from its constants to the end of what
        # SQLITE_ENABLE_MATH_FUNCTIONS builds in), so they answer as
        # SQLite's would; an update of SQLite that changes them fails here
        sqlite = read(os.path.join(THIRDPARTY, 'libsqlite', 'src', 'sqlite3.c'))
        start = sqlite.index('/* Mathematical Constants */\n')
        end_marker = '#endif /* SQLITE_ENABLE_MATH_FUNCTIONS */\n'
        end = sqlite.index(end_marker, start) + len(end_marker)
        self.assertIn(sqlite[start:end], read(SQLITE_FUNCTIONS))

    def test_the_functions_are_those_of_sqlites_table(self):
        # Every math function in SQLite's table of built-in functions, for
        # the same numbers of arguments, implementation and user data (a
        # C function, or a number for logFunc, which log(B,X) does not
        # read), and regexp() and regexpi() as sqlite3_regexp_init() adds
        # them (its user data: whether to ignore case)
        sqlite = read(os.path.join(THIRDPARTY, 'libsqlite', 'src', 'sqlite3.c'))
        blocks = re.findall(r'#ifdef SQLITE_ENABLE_MATH_FUNCTIONS\n(.*?)'
                            r'#endif /\* SQLITE_ENABLE_MATH_FUNCTIONS \*/', sqlite, re.S)
        table = [b for b in blocks if 'MFUNCTION(' in b]
        self.assertEqual(len(table), 1)
        expected = {}
        for name, count, data, impl in re.findall(
                r'\bMFUNCTION\((\w+),\s*(\d+),\s*(\w+),\s*(\w+)\s*\)', table[0]):
            expected[(name, int(count))] = (impl, data)
        for name, count, data, _, impl in re.findall(
                r'(?<!M)FUNCTION\((\w+),\s*(\d+),\s*(\d+),\s*(\d+),\s*(\w+)\s*\)', table[0]):
            expected[(name, int(count))] = (impl, data)
        expected[('regexp', 2)] = ('re_sql_func', '0')
        expected[('regexpi', 2)] = ('re_sql_func', 'db')
        regexp = read(os.path.join(THIRDPARTY, 'libsqlite', 'ext', 'misc', 'regexp.c'))
        self.assertRegex(regexp, r'sqlite3_create_function\(db, "regexp", 2,[^;]*\b0, re_sql_func')
        self.assertRegex(regexp, r'sqlite3_create_function\(db, "regexpi", 2,[^;]*'
                                 r'\(void\*\)db, re_sql_func')

        ours = read(SQLITE_FUNCTIONS)
        data = {name: re.sub(r'^SQLITE_INT_TO_PTR\((\d+)\)$', r'\1', value.strip())
                .replace('NULL', '0')
                for name, value in re.findall(r'^\s*OXT_ADD_SQL_FUNCTION\((\w+), ([^;\n]+)\);$',
                                         ours, re.M)}
        actual = {}
        for name, low, high, impl in re.findall(
                r'^OXT_SQL_FUNCTION\((\w+), (\d+), (\d+), (\w+)\)$', ours, re.M):
            for count in range(int(low), int(high) + 1):
                actual[(name, count)] = (impl, data.pop(name, None) if count == int(high)
                                         else data.get(name))
        self.assertEqual(data, {}, 'added, but with no oxt_sql_ function')
        for key in expected:
            if expected[key][0] == 'logFunc' and key[1] == 2:
                expected[key] = (expected[key][0], actual.get(key, (None, None))[1])
        self.assertEqual(actual, expected)

    def test_they_are_added_for_any_number_of_arguments(self):
        # So that an extension a stack loads can add its own with a fixed
        # number while a statement runs (sqlitefunctions.c says why); the
        # compiled tests load one
        ours = read(SQLITE_FUNCTIONS)
        self.assertEqual(len(re.findall(r'sqlite3_create_function\(', ours)), 1)
        self.assertIn('rc = sqlite3_create_function(db, #zName, -1, kFlags,', ours)
        self.assertNotRegex(ours, r'sqlite3_regexp_init\(\s*\w')

    def test_the_driver_adds_them_to_every_connection(self):
        driver = read(os.path.join(THIRDPARTY, 'libsqlite', 'src', 'sqlitedataset.cpp'))
        connect = driver.split('int SqliteDatabase::connect(', 1)[1].split('\n};', 1)[0]
        self.assertRegex(connect, r'\n\s*oxt_sqlite_add_functions\(conn\);')
        # in libsqlite, which every platform builds (the web and Android
        # with it), and with SQLite's own math functions left out
        sources, defines = libsqlite_build(os.path.join(THIRDPARTY, 'libsqlite'))
        self.assertIn('src/sqlitefunctions.c', sources)
        self.assertNotIn('ext/misc/regexp.c', read(os.path.join(THIRDPARTY, 'libsqlite',
                                                                 'libsqlite.gyp')).split("'sources'")[1])
        self.assertNotIn('SQLITE_ENABLE_MATH_FUNCTIONS', defines)

    def test_asyncify_leaves_them_alone(self):
        # In the web engine they run no script, as lpad() runs none, but
        # every function that calls through a pointer, and SQLite's code
        # that calls it, is instrumented by Asyncify unless its name is in
        # the list (a larger, slower engine): the math functions call
        # libm's, and REGEXP's compiler and matcher a next-character
        # function (regexp.c names its matcher sqlite3re_match)
        tree = ast.parse(read(os.path.join(REPO, 'util', 'emscripten-javascriptify.py')))
        lists = [ast.literal_eval(n.value) for n in tree.body if isinstance(n, ast.Assign)
                 and any(getattr(t, 'id', None) == 'asyncify_remove' for t in n.targets)]
        self.assertEqual(len(lists), 1)
        ours = read(SQLITE_FUNCTIONS)
        regexp = read(os.path.join(THIRDPARTY, 'libsqlite', 'ext', 'misc', 'regexp.c'))
        names = {'oxt_sql_' + name for name in
                 re.findall(r'^OXT_SQL_FUNCTION\((\w+),', ours, re.M)}
        names.update(['ceilingFunc', 'logFunc', 'math1Func', 'math2Func'])
        self.assertIn('#define re_match   sqlite3re_match', regexp)
        callers = set()
        for name, body in re.findall(r'^static [^;{(]*?\b(\w+)\([^)]*\)\s*\{(.*?)^\}',
                                     regexp, re.M | re.S):
            if 'xNextChar(' in body:
                callers.add(name)
        self.assertEqual(callers, {'re_match', 're_subcompile_string'})
        names.update(['sqlite3re_match', 're_subcompile_string', 're_subcompile_re'])
        for name in sorted(names):
            with self.subTest(name=name):
                self.assertTrue(any(fnmatch.fnmatchcase(name, p) for p in lists[0]))

    def test_harfbuzz_is_the_origin_files_version(self):
        version = re.search(r'#define HB_VERSION_STRING "([^"]+)"',
                            read(os.path.join(THIRDPARTY, 'libharfbuzz', 'src', 'hb-version.h'))).group(1)
        self.assertIn('based on HarfBuzz %s\n' % version,
                      read(os.path.join(THIRDPARTY, 'libharfbuzz', 'ORIGIN')))
        self.assertFalse(is_harfbuzz_0_9_28(THIRDPARTY))

    def test_harfbuzz_changes_are_marked_and_in_the_patch(self):
        """Every file of the library that OXT-Beyond changed says so where
        it does, the patch holds those files and no others, and what the
        patch adds is in them: the next update finds every change."""
        root = os.path.join(THIRDPARTY, 'libharfbuzz')
        marked = set()
        for top, _, files in os.walk(os.path.join(root, 'src')):
            for name in files:
                path = os.path.join(top, name)
                if 'OXT-Beyond' in read_bytes_as_text(path):
                    marked.add(os.path.relpath(path, root).replace(os.sep, '/'))
        patch = read(os.path.join(root, 'oxt-beyond.patch'))
        patched = set(re.findall(r'^\+\+\+ (\S+)$', patch, re.M))
        # (the default shaper changes by a word, with the reason in
        # hb-ot-shape.cc, where the word is acted on)
        unmarked = {'src/hb-ot-shaper-default.cc'}
        self.assertEqual(marked | unmarked, patched)
        self.assertEqual(patched, {'src/OT/Layout/GPOS/GPOS.hh', 'src/OT/Layout/GPOS/MarkArray.hh',
                                   'src/OT/Layout/GPOS/MarkBasePosFormat1.hh',
                                   'src/hb-font.hh', 'src/hb-ot-shape-fallback.cc',
                                   'src/hb-ot-shape-normalize.cc', 'src/hb-ot-shape.cc',
                                   'src/hb-ot-shaper-arabic-fallback.hh',
                                   'src/hb-ot-shaper-arabic.cc', 'src/hb-ot-shaper-default.cc',
                                   'src/hb-ot-shaper-hangul.cc', 'src/hb-ot-shaper-hebrew.cc',
                                   'src/hb-ot-shaper-indic.cc', 'src/hb-ot-shaper-thai.cc',
                                   'src/hb-ot-shaper-use.cc',
                                   'src/hb-ot-shaper.hh', 'src/hb-unicode.hh'})
        origin = read(os.path.join(root, 'ORIGIN'))
        current = None
        added = 0
        for line in patch.split('\n'):
            if line.startswith('+++ '):
                current = read(os.path.join(root, line[4:]))
                self.assertIn(line[4:].replace('src/OT/Layout/GPOS/GPOS.hh', 'GPOS.hh'),
                              origin.replace('the default, Hebrew and', 'src/hb-ot-shaper-default.cc'))
            elif line.startswith('+') and line[1:].strip():
                self.assertIn(line[1:] + '\n', current, line)
                added += 1
        self.assertGreater(added, 40)

    def test_harfbuzz_is_built_to_shape_as_0_9_28(self):
        target = harfbuzz_gyp(THIRDPARTY)
        self.assertEqual(target['sources'], ['src/harfbuzz.cc', 'src/hb-icu.cc'])
        for define in ('HB_NO_MT', 'HAVE_ICU', 'HB_NO_OT_KERN', 'HB_NO_AAT', 'HB_NO_VAR',
                       'HB_NO_OT_LAYOUT_BLOCKLIST'):
            self.assertIn(define, target['defines'])
        # what 0.9.28 did and a smaller build would not
        for define in ('HB_TINY', 'HB_LEAN', 'HB_MINI', 'HB_NO_HINTING', 'HB_NO_LEGACY',
                       'HB_NO_OT_SHAPE_FRACTIONS', 'HB_NO_OT_SHAPE_FALLBACK', 'HB_NO_OT_LAYOUT',
                       'HB_NO_OT_SHAPE', 'HAVE_FREETYPE'):
            self.assertNotIn(define, target['defines'])
        # every file the build reads is there (harfbuzz.cc includes the
        # rest by name)
        src = os.path.join(THIRDPARTY, 'libharfbuzz', 'src')
        for name in re.findall(r'^#include "([^"]+)"', read(os.path.join(src, 'harfbuzz.cc')), re.M):
            self.assertTrue(os.path.isfile(os.path.join(src, name)), name)
        self.assertFalse(os.path.exists(os.path.join(src, 'hb-ft.cc')) and
                         'HAVE_FREETYPE' in target['defines'])

    def test_the_engine_shapes_through_the_compat_file(self):
        """Nothing of the engine gives HarfBuzz a font or text any other
        way: hb_ft_font_create would measure at one pixel, and
        hb_buffer_add_utf16 would join whole graphemes."""
        text = read(os.path.join(REPO, 'libgraphics', 'src', 'harfbuzztext.cpp'))
        self.assertIn('#include "harfbuzz-compat.h"', text)
        self.assertIn('OXTHarfbuzzCompatFontCreate(t_ft_face)', text)
        self.assertIn('OXTHarfbuzzCompatBufferAddUTF16(buffer, t_hb_sk_face->ft_face, p_text, p_char_count)', text)
        self.assertIn('hb_font_set_scale(p_face->hb_font, HB_SCALE_FACTOR, HB_SCALE_FACTOR)', text)
        self.assertIn('#define HB_SCALE_FACTOR 64', text)
        for call in ('hb_ft_font_create', 'hb_buffer_add_utf16', 'hb_buffer_add_utf8', 'hb-ft.h',
                     'hb_buffer_guess_segment_properties'):
            self.assertNotIn(call, text)
        compat = read(os.path.join(HARFBUZZ_COMPAT, 'harfbuzz-compat.h'))
        self.assertIn('HB_BUFFER_CLUSTER_LEVEL_MONOTONE_CHARACTERS', compat)
        # the test's program is built from the same file, so it includes
        # nothing of the engine's
        for include in re.findall(r'^#include\s+[<"]([^>"]+)[>"]', compat, re.M):
            self.assertRegex(include, r'^(stdlib\.h|stdint\.h|ft2build\.h|hb\.h|hb-icu\.h|unicode/\w+\.h)$')
        # ICU's C functions only, said before the first header that could
        # bring ICU in: the web and Android engines are compiled as an
        # older C++ than their ICU's classes need
        asked = compat.index('#define U_SHOW_CPLUSPLUS_API 0')
        self.assertLess(asked, compat.index('#include <hb.h>'))
        self.assertLess(asked, compat.index('#include <unicode/'))
        self.assertLess(compat.index('#define U_SHOW_CPLUSPLUS_HEADER_API 0'), compat.index('#include <hb.h>'))
        # and harfbuzztext.cpp reads it before anything else of ICU's
        first = min(text.index(include) for include in ('#include <hb-icu.h>', '#include <unicode/',
                                                        '#include "foundation-unicode.h"'))
        self.assertLess(text.index('#include "harfbuzz-compat.h"'), first)
        program = read(os.path.join(FIXTURES, 'harfbuzz_shape.cpp'))
        self.assertIn('#define HB_SCALE_FACTOR 64', program)
        self.assertIn('OXTHarfbuzzCompatBufferAddUTF16(buffer, face, s_text, length)', program)

    def test_fonts_without_layout_tables_get_what_0_9_28_gave(self):
        shaper = read(os.path.join(THIRDPARTY, 'libharfbuzz', 'src', 'hb-ot-shaper-thai.cc'))
        self.assertNotIn('HB_UNICODE_GENERAL_CATEGORY_NON_SPACING_MARK', shaper)
        compat = read(os.path.join(REPO, 'libgraphics', 'src', 'harfbuzz-compat.h'))
        self.assertIn('t_script == HB_SCRIPT_THAI || t_script == HB_SCRIPT_LAO', compat)
        self.assertIn('!(t_sara_am_is_the_shapers && (t_char == 0x0E33 || t_char == 0x0EB3))', compat)
        # the other things 0.9.28 did in fonts without layout tables
        fallback = read(os.path.join(THIRDPARTY, 'libharfbuzz', 'src', 'hb-ot-shaper-arabic-fallback.hh'))
        self.assertIn('ligature_table_0_9_28, OT::LookupFlag::IgnoreMarks', fallback)
        for table in ('ligature_3_table,', 'ligature_mark_table,', 'ligature_table,'):
            self.assertNotIn('arabic_fallback_synthesize_lookup_ligature (plan, font, ' + table, fallback, table)
        self.assertEqual(1, fallback.count("HB_TAG('r','l','i','g')"))
        hangul = read(os.path.join(THIRDPARTY, 'libharfbuzz', 'src', 'hb-ot-shaper-hangul.cc'))
        self.assertNotIn('merge_out_grapheme_clusters', hangul)
        arabic = read(os.path.join(THIRDPARTY, 'libharfbuzz', 'src', 'hb-ot-shaper-arabic.cc'))
        self.assertNotIn("enable_feature (HB_TAG('s','t','c','h'))", arabic)
        # Malayalam is asked about a form as the other scripts are, and
        # Sinhala keeps what 0.9.28's Indic shaper did for it
        indic = read(os.path.join(THIRDPARTY, 'libharfbuzz', 'src', 'hb-ot-shaper-indic.cc'))
        self.assertIn('bool zero_context = !indic_plan->is_old_spec;', indic)
        use = read(os.path.join(THIRDPARTY, 'libharfbuzz', 'src', 'hb-ot-shaper-use.cc'))
        self.assertIn('decompose_use, /* OXT-Beyond */', use)
        self.assertEqual(4, use.count('HB_SCRIPT_SINHALA'))
        shape = read(os.path.join(THIRDPARTY, 'libharfbuzz', 'src', 'hb-ot-shape.cc'))
        self.assertIn('if (props.script == HB_SCRIPT_SINHALA)\n    script_zero_marks = false;', shape)
        # a mark goes on the first glyph of a MultipleSubst sequence
        base = read(os.path.join(THIRDPARTY, 'libharfbuzz', 'src', 'OT', 'Layout', 'GPOS', 'MarkBasePosFormat1.hh'))
        self.assertNotIn('!accept (buffer, j - 1)', base)
        self.assertIn('0 != _hb_glyph_info_get_lig_comp (&buffer->info[j - 1])', base)
        # both callers set the script before they add the text
        for path in (os.path.join(REPO, 'libgraphics', 'src', 'harfbuzztext.cpp'),
                     os.path.join(FIXTURES, 'harfbuzz_shape.cpp')):
            text = read(path)
            self.assertLess(text.index('hb_buffer_set_script('), text.index('OXTHarfbuzzCompatBufferAddUTF16(buffer'), path)

    def test_the_harfbuzz_corpus_is_what_was_pinned(self):
        corpus = harfbuzz_corpus()
        self.assertGreater(len(corpus), 14000)
        parts = [name for name, _ in HARFBUZZ_CHARACTERS] + [name for name, _ in HARFBUZZ_SENTENCES]
        self.assertEqual(sorted(set(part for part, _ in corpus)), sorted(parts))
        # the same text on every Python: its digest was written with the answers
        digest = hashlib.sha256('\n'.join(part + ' ' + line for part, line in corpus).encode('ascii')).hexdigest()
        expected = json.loads(read(os.path.join(FIXTURES, 'harfbuzz.expected')))
        self.assertEqual(expected['corpus'], digest)
        self.assertEqual(sorted(expected['fonts']), font_files())
        for font, digests in expected['fonts'].items():
            self.assertEqual(sorted(digests), sorted(parts), font)

    def test_harfbuzz_differs_only_where_it_may(self):
        """harfbuzz.differences, read before it was written, names no
        sentence of any language and no Latin, Greek or Cyrillic text."""
        differences = json.loads(read(os.path.join(FIXTURES, 'harfbuzz.differences')))
        self.assertTrue(differences)
        for font, parts in differences.items():
            for part in parts:
                if os.path.basename(font) in HARFBUZZ_FONTS_WITHOUT_A_SPACE:
                    continue
                self.assertIn(part, HARFBUZZ_MAY_DIFFER, font)
        for part in HARFBUZZ_MAY_DIFFER:
            self.assertNotIn('sentences', part)

    def test_missing_glyphs_are_compared_as_the_engine_uses_them(self):
        self.assertEqual(as_the_engine_uses('5@0+10,0/0,0 0@1+7,0/0,0 0@1+0,0/0,3 0@2+7,0/0,0 6@3+9,0/0,0', False),
                         '5@0+10,0/0,0 missing@1 6@3+9,0/0,0')
        self.assertEqual(as_the_engine_uses('5@3+10,0/0,0 0@2+7,0/0,0 0@1+7,0/0,0 6@0+9,0/0,0', True),
                         '5@3+10,0/0,0 missing@1 6@0+9,0/0,0')
        # a glyph that is there, in a cluster with one that is not
        self.assertEqual(as_the_engine_uses('0@0+7,0/0,0 9@0+0,0/1,1 6@2+9,0/0,0', False), 'missing@0 6@2+9,0/0,0')
        self.assertEqual(as_the_engine_uses('0@0+7,0/0,0', False), 'missing@0')
        self.assertEqual(as_the_engine_uses('', False), '')
        # glyph 10 and cluster 0 are not glyph 0
        self.assertEqual(as_the_engine_uses('10@0+7,0/0,0', False), '10@0+7,0/0,0')

    def test_freetype_has_the_modules_it_had(self):
        modules = read(os.path.join(THIRDPARTY, 'libfreetype', 'include',
                                    'freetype', 'config', 'ftmodule.h'))
        self.assertNotIn('sdf_renderer', modules)
        self.assertNotIn('svg_renderer', modules)
        gyp = gyp_c_sources(os.path.join(THIRDPARTY, 'libfreetype',
                                         'libfreetype.gyp'))
        for source in gyp:
            self.assertTrue(os.path.exists(os.path.join(
                THIRDPARTY, 'libfreetype', source)), source)

    def test_expat_sources_exist(self):
        for source in gyp_c_sources(os.path.join(THIRDPARTY, 'libexpat',
                                                 'libexpat.gyp')):
            self.assertTrue(os.path.exists(os.path.join(
                THIRDPARTY, 'libexpat', source)), source)

    def test_giflib_and_libzip_versions_agree_with_their_origin_files(self):
        gif = read(os.path.join(THIRDPARTY, 'libgif', 'include', 'gif_lib.h'))
        version = '.'.join(re.search(r'#\s*define GIFLIB_%s\s+(\d+)' % part, gif).group(1)
                           for part in ('MAJOR', 'MINOR', 'RELEASE'))
        self.assertIn('giflib-%s' % version,
                      read(os.path.join(THIRDPARTY, 'libgif', 'ORIGIN.txt')))
        zipconf = read(os.path.join(THIRDPARTY, 'libzip', 'include', 'zipconf.h'))
        version = re.search(r'#\s*define LIBZIP_VERSION\s+"([^"]+)"', zipconf).group(1)
        self.assertEqual(version, '.'.join(
            re.search(r'#\s*define LIBZIP_VERSION_%s\s+(\d+)' % part, zipconf).group(1)
            for part in ('MAJOR', 'MINOR', 'MICRO')))
        self.assertIn('#define VERSION "%s"' % version,
                      read(os.path.join(THIRDPARTY, 'libzip', 'src', 'config.h')))
        self.assertIn('libzip %s ' % version,
                      read(os.path.join(THIRDPARTY, 'libzip', 'ORIGIN')))
        pg_config = read(os.path.join(THIRDPARTY, 'libpq', 'src', 'include', 'pg_config.h'))
        version = re.search(r'#\s*define PG_VERSION\s+"([^"]+)"', pg_config).group(1)
        major, minor = version.split('.')
        self.assertIn('#define PG_VERSION_NUM %d%04d' % (int(major), int(minor)), pg_config)
        origin = read(os.path.join(THIRDPARTY, 'libpq', 'ORIGIN'))
        self.assertIn('based on PostgreSQL %s.' % version, origin)
        self.assertIn('REL_%s_%s' % (major, minor), origin)

    def test_the_engine_does_not_use_what_giflib_6_changed(self):
        # giflib 6 changed EGifSpew's arguments and the values of the
        # E_GIF_ERR codes; the engine must call neither, or it must be
        # checked against them (thirdparty/libgif/ORIGIN.txt)
        for top in ('engine', 'libgraphics', 'revpdfprinter'):
            for folder, dirs, files in os.walk(os.path.join(REPO, top)):
                for name in files:
                    if name.endswith(('.c', '.cpp', '.h', '.mm', '.m')):
                        text = read_bytes_as_text(os.path.join(folder, name))
                        with self.subTest(file=name):
                            self.assertNotRegex(text, r'\bEGifSpew\b|\bE_GIF_ERR_')

    def test_the_libzip_and_giflib_sources_exist(self):
        for folder, gyp in (('libgif', 'libgif.gyp'), ('libzip', 'libzip.gyp')):
            for source in gyp_target_sources(os.path.join(THIRDPARTY, folder, gyp)):
                self.assertTrue(os.path.exists(os.path.join(THIRDPARTY, folder, source)),
                                source)

    def test_the_small_fonts_are_what_their_script_makes(self):
        """make_fonts.py can be read, and the files of the fonts cannot. (The
        one that it leaves out is made with fontTools.)"""
        folder = os.path.join(FIXTURES, 'fonts')
        fonts = runpy.run_path(os.path.join(folder, 'make_fonts.py'))
        cff = os.path.join(folder, 'oxt-tiny-cff.otf.fixture')
        with tempfile.TemporaryDirectory() as work:
            made = os.path.join(work, 'font')
            for name, make, *more in (('oxt-tiny.pfb', 'make_type1'), ('oxt-tiny-cid.otf', 'make_cid', cff),
                                      ('oxt-tiny-colour.ttf', 'make_colour'), ('oxt-tiny-layered.ttf', 'make_layered'),
                                      ('oxt-tiny-painted.ttf', 'make_painted'),
                                      ('oxt-tiny-letters.ttf', 'make_letters'), ('oxt-tiny-joined.ttf', 'make_joined')):
                with self.subTest(font=name):
                    fonts[make](made, *more)
                    self.assertEqual(read_bytes_as_text(os.path.join(folder, name + '.fixture')),
                                     read_bytes_as_text(made))


@unittest.skipUnless(CAN_COMPILE, WHY_NOT)
class Compiled(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.work = tempfile.mkdtemp()
        cls.built = {}

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.work)

    @classmethod
    def sqlite(cls, builtin_math=False):
        """sqlite_text (build_sqlite), built once for the class."""
        key = 'sqlite-builtin-math' if builtin_math else 'sqlite'
        if key not in cls.built:
            cls.built[key] = build_sqlite(cls.work, THIRDPARTY, builtin_math)
        return cls.built[key]

    @classmethod
    def shaper(cls):
        """harfbuzz_shape (build_harfbuzz), built once for the class."""
        if 'harfbuzz' not in cls.built:
            cls.built['harfbuzz'] = build_harfbuzz(cls.work, THIRDPARTY)
        return cls.built['harfbuzz']

    def test_sqlite_gives_scripts_the_text_it_gave(self):
        # (on a connection with the functions the driver adds, which none
        # of these queries names)
        program = self.sqlite()
        corpus = read(os.path.join(FIXTURES, 'sqlite_values.txt'))
        actual = run(program, stdin=corpus.encode('utf-8')).decode('utf-8')
        expected = read(os.path.join(FIXTURES, 'sqlite_values.expected'))
        self.assertEqual(actual.splitlines(), expected.splitlines())

    def test_math_functions_answer_as_sqlites_own(self):
        # As SQLite's built-in math functions answer, value for value and
        # error for error, with every kind of argument, in WHERE, ORDER BY,
        # aggregates, views, generated columns, CHECK constraints and indexes
        queries = math_queries()
        ours = sqlite_answers(self.sqlite(), queries)
        sqlites = sqlite_answers(self.sqlite(builtin_math=True), queries)
        self.assertEqual(len(ours), len(queries))
        for query, mine, theirs in zip(queries, ours, sqlites):
            with self.subTest(query=query):
                self.assertEqual(mine, theirs)
        # (and the queries do reach them: a few answers by hand)
        answers = dict(zip(queries, ours))
        self.assertEqual(answers['SELECT pi(), pi() * 2, round(pi(), 4), typeof(pi())'],
                         ['2 3.14159265358979', '2 6.28318530717959', '2 3.1416', '3 real'])
        self.assertEqual(answers['SELECT SQRT(16), Pi(), LOG(2, 8), Mod(7, 3)'],
                         ['2 4.0', '2 3.14159265358979', '2 3.0', '2 1.0'])
        self.assertEqual(answers['SELECT sqrt(1, 2)'],
                         ['ERR wrong number of arguments to function sqrt()'])

    def test_regexp_answers_as_sqlites_extension(self):
        # X REGEXP Y is regexp(Y, X): Y anywhere in X, unless anchored
        cases = [
            ("'abc' REGEXP 'b'", '1 1'),
            ("'abc' REGEXP '^b'", '1 0'),
            ("'abc' REGEXP '^a.c$'", '1 1'),
            ("'abc' NOT REGEXP 'z'", '1 1'),
            ("regexp('b', 'abc')", '1 1'),
            ("'ABC' REGEXP 'b'", '1 0'),
            ("regexpi('b', 'ABC')", '1 1'),
            ("'x' REGEXP 'a|x'", '1 1'),
            ("'a1b22c333' REGEXP '^([a-z][0-9]+)+$'", '1 1'),
            (r"'2026-11-21' REGEXP '^\d{4}-\d{2}-\d{2}$'", '1 1'),
            (r"'hello world' REGEXP '\bworld\b'", '1 1'),
            (r"'helloworld' REGEXP '\bworld'", '1 0'),
            ("'colour' REGEXP '^colou?r$'", '1 1'),
            ("'caf\u00e9' REGEXP '^caf.$'", '1 1'),
            ("123 REGEXP '^12'", '1 1'),
            ("NULL REGEXP 'a'", '5 NULL'),
            ("'a' REGEXP NULL", '5 NULL'),
            # a pattern that backtracking matchers take years over: an
            # automaton, its time is the pattern's size times the text's
            ("'" + 'a' * 5000 + "!' REGEXP '^(a+)+$'", '1 0'),
            ("'abc' REGEXP '('", "ERR unmatched '('"),
            ("regexp('a')", 'ERR wrong number of arguments to function regexp()'),
        ]
        answers = sqlite_answers(self.sqlite(), ['SELECT %s' % e for e, _ in cases])
        for (expression, expected), answer in zip(cases, answers):
            with self.subTest(expression=expression[:60]):
                self.assertEqual(answer, [expected])

    def test_regexp_in_a_where_clause(self):
        answers = sqlite_answers(self.sqlite(), [
            "CREATE TABLE names(n TEXT); INSERT INTO names VALUES ('Ada'), ('bob'), "
            "('Carol'), ('Dave'), ('ann'), (NULL), ('Bea')",
            "SELECT n FROM names WHERE n REGEXP '^[A-C]' ORDER BY n",
            "SELECT count(*) FROM names WHERE regexpi('^a', n)",
            "SELECT n FROM names WHERE n NOT REGEXP 'a' ORDER BY n",
        ])
        self.assertEqual(answers, [[], ['3 Ada', '3 Bea', '3 Carol'], ['1 2'], ['3 bob']])

    def test_a_loaded_extension_keeps_its_own_functions(self):
        # A stack that loads its own log(), ceil() or REGEXP gets its own,
        # as it did before the driver added any: the extension adds them
        # while SELECT load_extension() runs, which SQLite allows because
        # the driver's take any number of arguments. sqrt(), which the
        # extension does not define, is still the driver's.
        extension = build_sqlite_extension(self.work, THIRDPARTY)
        queries = [
            "SELECT log(100), ceil(1.5), 'abc' REGEXP 'a.c', sqrt(16)",
            "SELECT load_extension('%s', 'sqlite3_sqliteextension_init')" % extension,
            "SELECT log(100), ceil(1.5), 'abc' REGEXP 'a.c', 'xa.cx' REGEXP 'a.c', sqrt(16), log(2, 8)",
            "CREATE TABLE t(s); INSERT INTO t VALUES ('abc'), ('a.c'); SELECT s FROM t WHERE s REGEXP 'a.c'",
        ]
        self.assertEqual(sqlite_answers(self.sqlite(), queries, 'extensions'), [
            ['2 2.0', '2 2.0', '1 1', '2 4.0'],
            ['5 NULL'],
            ['2 4.60517018598809', '1 2', '1 0', '1 1', '2 4.0', '2 3.0'],
            ['3 a.c'],
        ])

    def test_built_in_math_functions_would_refuse_the_extension(self):
        # Why sqlitefunctions.c adds the math functions to each connection
        # rather than building SQLite with SQLITE_ENABLE_MATH_FUNCTIONS: a
        # built-in log() has one argument, as the extension's has, and
        # SQLite refuses to replace it while the statement that loads the
        # extension runs. If this fails, a newer SQLite allows it, and the
        # reason sqlitefunctions.c gives no longer holds for built-in ones.
        extension = build_sqlite_extension(self.work, THIRDPARTY)
        answers = sqlite_answers(self.sqlite(builtin_math=True), [
            "SELECT load_extension('%s', 'sqlite3_sqliteextension_init')" % extension,
            'SELECT log(100)',
        ], 'extensions')
        self.assertEqual(answers, [
            ['ERR error during initialization: unable to delete/modify user-function '
             'due to active statements'],
            ['2 2.0'],
        ])

    def test_expat_reports_the_events_it_reported(self):
        program = build_expat(self.work, THIRDPARTY)
        for document in EXPAT_DOCUMENTS:
            for namespaces in (True, False):
                name = document + ('.ns' if namespaces else '.plain') + '.expected'
                with self.subTest(document=document, namespaces=namespaces):
                    self.assertEqual(
                        expat_events(program, document, namespaces),
                        read(os.path.join(FIXTURES, 'expat', name)))

    def test_expat_refuses_entity_amplification(self):
        # A few hundred bytes that expand to about ten megabytes: expat
        # 2.2.0 expanded them, 2.4.0 and later refuse them
        program = build_expat(self.work, THIRDPARTY)
        events = expat_events(program, 'amplification.xml')
        self.assertIn('ERROR limit on input amplification factor', events)

    def test_freetype_lays_text_out_as_it_did(self):
        program = build_freetype(self.work, THIRDPARTY)
        expected = json.loads(read(os.path.join(FIXTURES, 'freetype.expected')))
        actual = freetype_digests(program)
        for font, digest in sorted(expected.items()):
            with self.subTest(font=font):
                self.assertIn(font, actual, 'the font is no longer there')
                self.assertEqual(actual[font], digest)

    def test_harfbuzz_shapes_text_as_0_9_28_did(self):
        why = can_shape()
        if why:
            if IN_CI:
                self.fail(why)
            self.skipTest(why)
        program = self.shaper()
        expected = json.loads(read(os.path.join(FIXTURES, 'harfbuzz.expected')))['fonts']
        differences = json.loads(read(os.path.join(FIXTURES, 'harfbuzz.differences')))
        actual = harfbuzz_digests(program)['fonts']
        for font in sorted(expected):
            self.assertIn(font, actual, 'the font is no longer there')
            for part, digest in sorted(expected[font].items()):
                with self.subTest(font=font, part=part):
                    # 0.9.28's answer, or the one that was read and
                    # written down in its place
                    self.assertEqual(actual[font][part], differences.get(font, {}).get(part, digest))
        # and nothing written down that is 0.9.28's after all
        for font, parts in differences.items():
            for part, digest in parts.items():
                self.assertNotEqual(digest, expected[font][part], (font, part))

    def test_fonts_made_here_are_shaped_as_0_9_28_shaped_them(self):
        """What the repository's fonts cannot show: fonts without layout
        tables of their own, where the library does the script's work
        itself (SARA_AM_FONT, ARABIC_FORMS_FONT, JAMO_FONT), and fonts
        whose layout tables are made as some real fonts' are
        (SINHALA_FONT, MALAYALAM_FONT, MARK_AFTER_TWO_FONT)."""
        why = can_shape()
        if why:
            if IN_CI:
                self.fail(why)
            self.skipTest(why)
        program = self.shaper()
        for name, characters, pinned, tables in MADE_FONTS:
            font = os.path.join(self.work, name + '.ttf')
            with open(font, 'wb') as f:
                f.write(plain_font(characters, tables() if tables else ()))
            text = '\n'.join(line for line, _ in pinned) + '\n'
            output = run(program, font, stdin=text.encode('ascii')).decode('ascii').split('\n')
            self.assertEqual(len(pinned) + 1, len(output), name)
            for (line, expected), actual in zip(pinned, output):
                with self.subTest(font=name, text=line):
                    self.assertEqual(expected, actual.strip())

    def test_a_font_of_pictures_is_as_wide_as_its_size_says(self):
        """The emoji of Android and Linux are pictures, in one size or a few.
        FreeType sets such a font to no other size, and nothing of a text was
        drawn, measured or printed on Android from its first emoji on."""
        why = can_shape()
        if why:
            if IN_CI:
                self.fail(why)
            self.skipTest(why)
        fonts = runpy.run_path(os.path.join(FIXTURES, 'fonts', 'make_fonts.py'))
        program = self.shaper()
        font = os.path.join(self.work, 'pictures.ttf')
        with open(font, 'wb') as f:
            # (a letter of 20 pixels, and two pictures 25 and 10 wide)
            f.write(fonts['colour']({'\U0001F600': (25, 0, 20, 25, 20), 'a': (10, 0, 20, 10, 20)}, 20))
        for size in (20, 10, 7, 40, 100):
            with self.subTest(size=size):
                output = run(program, font, stdin=b'%d 0 1F600,61\n' % size).decode('ascii').split()
                glyphs = [re.match(r'(\d+)@(\d+)\+(-?\d+),(-?\d+)/(-?\d+),(-?\d+)$', x).groups() for x in output]
                self.assertEqual([('2', '0'), ('1', '2')], [x[:2] for x in glyphs])
                # in 64ths of a pixel
                self.assertEqual([size * 80, size * 32], [int(x[2]) for x in glyphs])
                self.assertEqual([('0', '0', '0')] * 2, [x[3:] for x in glyphs])

    def test_giflib_reads_and_writes_gifs_as_it_did(self):
        # Every GIF of the repository, whole and cut off, gives the engine
        # the same screen, frames, colours, pixels and timing as giflib
        # 5.2.2 gave it, and the engine's way of writing a GIF makes the
        # same bytes
        program = build_giflib(self.work, THIRDPARTY)
        expected = json.loads(read(os.path.join(FIXTURES, 'giflib.expected')))
        actual = giflib_answers(program)
        for name in sorted(expected):
            with self.subTest(gif=name):
                self.assertIn(name, actual, 'the file is no longer there')
                self.assertEqual(actual[name], expected[name])
        # (the files do reach DGifSlurp, and the cut ones its errors)
        answers = ''.join(expected.values())
        self.assertIn('\nframes ', answers)
        self.assertIn('slurp error ', answers)
        # A frame copied with GifMakeSavedImage keeps its extensions
        # (thirdparty/libgif/ORIGIN.txt)
        copies = re.findall(r'^copy \d+ .* extensions (\d+ \w+) of (\d+ \w+)$',
                            ''.join(actual.values()), re.M)
        self.assertTrue(copies)
        for made, original in copies:
            self.assertEqual(made, original)

    def test_libzip_reads_and_writes_archives_as_it_did(self):
        # Every archive of the repository, whole and cut off, and a few odd
        # ones list and read as with libzip 1.12, and revZip's way of
        # making and changing an archive makes the same bytes
        program = build_libzip(self.work, THIRDPARTY)
        expected = json.loads(read(os.path.join(FIXTURES, 'libzip.expected')))
        actual = libzip_answers(program, self.work)
        for name in sorted(expected):
            with self.subTest(archive=name):
                self.assertIn(name, actual, 'the file is no longer there')
                self.assertEqual(actual[name], expected[name])
        # (the odd archives do reach the library's checks)
        self.assertIn('caf\\x82.txt', expected['odd/flagged-cp437.zip'])
        self.assertTrue(expected['odd/not-a-zip.zip'].startswith('open error 19'))


if __name__ == '__main__':
    if len(sys.argv) == 3 and sys.argv[1] == '--pin':
        pin(os.path.abspath(sys.argv[2]))
    elif sys.argv[1:] == ['--pin-harfbuzz-differences']:
        pin_harfbuzz_differences()
    else:
        unittest.main()
