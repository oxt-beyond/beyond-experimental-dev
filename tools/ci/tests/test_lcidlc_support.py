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

"""What an external made with lcidlc has in it besides its author's code
(lcidlc/src/Support.mm and Support.java): looking up in arrays, sending
messages, "it" and the result, waits, and on Android the way to Java and back.
No build of the engine is needed.

  python3 -m unittest discover -s tools/ci/tests

It is compiled with a pretend engine (lcidlc_support.cpp) that counts what it
gives away and what comes back, for each of the three kinds of engines that
such an external meets, and once more with a pretend Java (lcidlc_java), with
the checkers for memory and for undefined behaviour. And lcidlc is compiled
too, and then what it writes for an interface with values of every type.
"""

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

CAN_BUILD = sys.platform.startswith('linux') and libraries.cxx_compiler() is not None
WHY_NOT = 'compiles C++ with the host compiler: Linux only'

LCIDLC = os.path.join(libraries.REPO, 'lcidlc')

ENGINES = ('older', 'released', 'next')

# The array of these questions is {a: {b: {c: 1, d: 2}, e: }, n: 5, t: true, é: xé}
ANSWERS = {
    'count': '''\
without a path: 4
all: 4
a: 2
a b: 2
A B: 2
a e, which is empty: 0
a b c, which is no array: error 14
z, which is not there: 0
a z y, which is not there: 0
n y, in what is no array: error 14
with an option: error 16387
then: {a: {b: {c: 1, d: 2}, e: }, n: 5, t: true, é: xé}
''',
    # ("(none)" is a place that got nothing, "-" one that was not touched)
    'list': '''\
without a path: a n t é (none) -
all: a n t é (none) -
a: b e (none) (none) (none) -
a b: c d (none) (none) (none) -
A B: c d (none) (none) (none) -
a e, which is empty: (none) (none) (none) (none) (none) -
a b c, which is no array: error 14
z, which is not there: (none) (none) (none) (none) (none) -
a z y, which is not there: (none) (none) (none) (none) (none) -
n y, in what is no array: error 14
all, with room for them: a n t é - -
all, with too little room: error 16389
a b, with room for them: c d - - - -
a b, with too little room: error 16389
a z y, with no room: - - - - - -
then: {a: {b: {c: 1, d: 2}, e: }, n: 5, t: true, é: xé}
''',
    'remove-keys': '''\
all: 
a: {a: , n: 5, t: true, é: xé}
a b: {a: {b: , e: }, n: 5, t: true, é: xé}
A B: {a: {b: , e: }, n: 5, t: true, é: xé}
a e, which is empty: {a: {b: {c: 1, d: 2}, e: }, n: 5, t: true, é: xé}
a b c, which is no array: {a: {b: {c: , d: 2}, e: }, n: 5, t: true, é: xé}
z, which is not there: {a: {b: {c: 1, d: 2}, e: }, n: 5, t: true, é: xé}
a z y, which is not there: {a: {b: {c: 1, d: 2}, e: }, n: 5, t: true, é: xé}
n y, in what is no array: error 14
without a path: 
''',
    'remove-key': '''\
n: {a: {b: {c: 1, d: 2}, e: }, t: true, é: xé}
N: {a: {b: {c: 1, d: 2}, e: }, t: true, é: xé}
the letter e with an accent: {a: {b: {c: 1, d: 2}, e: }, n: 5, t: true}
d of a b: {a: {b: {c: 1}, e: }, n: 5, t: true, é: xé}
d of a: {a: {b: {c: 1, d: 2}, e: }, n: 5, t: true, é: xé}
d of a z y: {a: {b: {c: 1, d: 2}, e: }, n: 5, t: true, é: xé}
d of a b c: error 14
without a path: {n: 5, t: true, é: xé}
''',
    'has': '''\
all: error 16388
a: yes
a b: yes
A B: yes
a e, which is empty: yes
a b c, which is no array: yes
z, which is not there: no
a z y, which is not there: no
n y, in what is no array: error 14
''',
    'fetch': '''\
all, as a text: error 16388
all, as an array: error 16388
a, as a text: error 12
a, as an array: {b: {c: 1, d: 2}, e: }
a b, as a text: error 12
a b, as an array: {c: 1, d: 2}
A B, as a text: error 12
A B, as an array: {c: 1, d: 2}
a e, which is empty, as a text: ""
a e, which is empty, as an array: 
a b c, which is no array, as a text: "1"
a b c, which is no array, as an array: error 14
z, which is not there, as a text: (nothing)
z, which is not there, as an array: (nothing)
a z y, which is not there, as a text: (nothing)
a z y, which is not there, as an array: (nothing)
n y, in what is no array, as a text: error 14
n y, in what is no array, as an array: error 14
n, as an integer: 5
n, as a real number: 5.0
t, as a boolean: true
n, as a boolean: error 9
n, as a character: 5
t, as a character: error 16393
t, as data: 4
''',
    'store': '''\
n: {a: {b: {c: 1, d: 2}, e: }, n: 7, t: true, é: xé}
new: {a: {b: {c: 1, d: 2}, e: }, n: 5, t: true, é: xé, new: 7}
a b d: {a: {b: {c: 1, d: 7}, e: }, n: 5, t: true, é: xé}
a b new: {a: {b: {c: 1, d: 2, new: 7}, e: }, n: 5, t: true, é: xé}
a new y x: {a: {b: {c: 1, d: 2}, e: , new: {y: {x: 7}}}, n: 5, t: true, é: xé}
a e new, in what is empty: {a: {b: {c: 1, d: 2}, e: {new: 7}}, n: 5, t: true, é: xé}
n new, in what is no array: error 14
without a path: error 16388
an array: {a: {b: {c: 1, d: {n: 5, t: true, é: xé}}, e: }, n: 5, t: true, é: xé}
something that is no value: error 16387
''',
    'arguments': '''\
in: {k: v}
out: {k: v}
in: "parameter 'pArray' is not an array"
in: 
out: 
''',
    'messages': '''\
  gets hello
sent with nothing: done
  gets hello true, 5, 2.5, c, nativeé, utf8é, wideé, bytesé, utf8é, wideé
sent with everything: done
sent to nobody: error 23
posted with nothing: done
posted with a text: done
posted to nobody: error 23
and when nothing else is done:
  gets hello
  gets hello text, 3
''',
    'objects': '''\
its name: "a button"
an array is set: done
and got: {a: {b: {c: 1, d: 2}, e: }, n: 5, t: true, é: xé}
its name as an array: error 14
''',
    'context': '''\
it: "this is it"
the result: "the result"
it: "this is it"
the result: "the result"
the itemDelimiter: ","
the itemDelimiter as a character: ,
''',
    'waits': '''\
created: done
retained: done
released by another thread in between: done
released: done
''',
}

# Engines before LiveCode 7 know no UTF-8
ANSWERS_OF_OLDER = {
    'messages': ANSWERS['messages'].replace('''\
  gets hello true, 5, 2.5, c, nativeé, utf8é, wideé, bytesé, utf8é, wideé
sent with everything: done
''', '''\
sent with everything: error 8
'''),
}

# What these do does not arrive in the array with the engines that are released:
# what they look up in an array is a copy of it
CHANGES = ('remove-keys', 'remove-key', 'store')

JAVA_TEXTS = ('', 'plain', 'éÿ', '가한힣', '\U0001f600', 'a€\U0001f600한\U00020000z')

JAVA_MESSAGES = '''\
sent:
  gets hello
  gets hello
  gets hello true, -70000, 2.5, text é 한, bytes, in a buffer
  gets 한
posted:
  gets hello
  gets hello
  gets hello true, -70000, 2.5, text é 한, bytes, in a buffer
  gets 한
  looks for button "한"
'''


def native(text):
    """A text in the system's own characters, where each half of a letter beyond 16 bits is a "?"."""
    return ''.join(c if ord(c) < 256 else '?' * (len(c.encode('utf-16-le')) // 2) for c in text)


def java_values(has_unicode):
    """What comes of each text in Java, and of that when it comes back."""
    kinds = ('native', 'UTF-8', 'UTF-16') if has_unicode else ('native',)
    wanted = []
    for text in JAVA_TEXTS:
        for what in ('text', 'data'):
            for kind in kinds:
                arrives = native(text) if kind == 'native' else text
                encoding = {'native': 'latin-1', 'UTF-8': 'utf-8', 'UTF-16': 'utf-16-le'}[kind]
                wanted += ['%s %s of %s: %s' % (kind, what, text, '"%s"' % arrives if what == 'text'
                                                else '[%s]' % arrives.encode(encoding).hex()),
                           '  back: %s' % arrives]
    for what in ('text', 'data'):
        wanted += ['%s %s of null: ""' % (kind, what) for kind in ('native', 'UTF-8', 'UTF-16')]
    for what in ('text', 'data'):
        wanted += ['%s %s of an array: "parameter \'pText\' is not a binary string"' % (kind, what) for kind in kinds]
    return ''.join(line + '\n' for line in wanted)


@unittest.skipUnless(CAN_BUILD, WHY_NOT)
class SupportOfExternals(unittest.TestCase):
    maxDiff = None

    @classmethod
    def setUpClass(cls):
        cls.work = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.work.cleanup)
        cls.program = os.path.join(cls.work.name, 'support')
        cls.for_java = os.path.join(cls.work.name, 'support-java')
        command = [libraries.cxx_compiler(), '-std=c++17', '-O1', '-g', '-w', '-fsanitize=address,undefined',
                   '-fno-sanitize-recover=undefined', '-I' + os.path.join(LCIDLC, 'include'),
                   os.path.join(HERE, 'lcidlc_support.cpp'), '-lpthread', '-o']
        both = [subprocess.Popen(command + [cls.program]),
                subprocess.Popen(command + [cls.for_java, '-DANDROID', '-I' + os.path.join(HERE, 'lcidlc_java')])]
        if [one.wait(timeout=600) for one in both] != [0, 0]:
            raise AssertionError('lcidlc_support.cpp does not compile')

    def answers(self, program, *arguments):
        # (The program counts by itself what is left over)
        ran = subprocess.run([program] + list(arguments), stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=300,
                             env=dict(os.environ, ASAN_OPTIONS='detect_leaks=0'))
        said = ran.stdout.decode('utf-8', 'replace')
        self.assertEqual(ran.returncode, 0, said)
        self.assertNotIn('FAULT', said)
        return said

    def test_what_each_engine_gets_and_gives(self):
        for engine in ENGINES:
            for what, wanted in ANSWERS.items():
                with self.subTest(engine=engine, what=what):
                    said = self.answers(self.program, engine, what)
                    if engine == 'older':
                        wanted = ANSWERS_OF_OLDER.get(what, wanted)
                    if engine != 'released' or what not in CHANGES:
                        self.assertEqual(said, wanted)

    def test_memory_that_runs_out(self):
        for engine in ENGINES:
            for what in ANSWERS:
                with self.subTest(engine=engine, what=what):
                    self.assertEqual(self.answers(self.program, engine, what, 'memory'), 'memory ran out at every step\n')

    def test_texts_and_data_in_java(self):
        for engine in ENGINES:
            with self.subTest(engine=engine):
                self.assertEqual(self.answers(self.for_java, engine, 'java-values'), java_values(engine != 'older'))

    def test_messages_from_java(self):
        for engine in ENGINES:
            with self.subTest(engine=engine):
                self.assertEqual(self.answers(self.for_java, engine, 'java-messages'),
                                 JAVA_MESSAGES.replace('한', '?') if engine == 'older' else JAVA_MESSAGES)

    def test_what_java_runs_on_the_systems_thread(self):
        for engine in ENGINES:
            with self.subTest(engine=engine):
                self.assertEqual(self.answers(self.for_java, engine, 'java-system-thread'), 'run 1 times\n')

    def test_memory_that_runs_out_in_java(self):
        for engine in ENGINES:
            for what in ('java-values', 'java-messages', 'java-system-thread'):
                with self.subTest(engine=engine, what=what):
                    self.assertEqual(self.answers(self.for_java, engine, what, 'memory'), 'memory ran out at every step\n')


# As much of the foundation as lcidlc needs
FOUNDATION = r'''
#include <foundation.h>
#include <stdlib.h>
#include <string.h>

bool OXTInitialize(void) { return true; }
bool OXTMemoryAllocate(size_t p_size, void *&r_block) { return (r_block = malloc(p_size)) != NULL; }
bool OXTMemoryReallocate(void *p_block, size_t p_size, void *&r_block) { return (r_block = realloc(p_block, p_size)) != NULL; }
void OXTMemoryDeallocate(void *p_block) { free(p_block); }
bool OXTMemoryNew(size_t p_size, void *&r_record) { return (r_record = calloc(1, p_size)) != NULL; }
void OXTMemoryDelete(void *p_record) { free(p_record); }
bool OXTMemoryNewArray(uindex_t p_count, size_t p_size, void *&r_array) { return (r_array = calloc(p_count, p_size)) != NULL; }
void OXTMemoryDeleteArray(void *p_array) { free(p_array); }
bool OXTMemoryResizeArray(uindex_t p_count, size_t p_size, void *&x_array, uindex_t &x_count)
{
	x_array = realloc(x_array, p_count * p_size);
	if (p_count > x_count)
		memset((char *) x_array + x_count * p_size, 0, (p_count - x_count) * p_size);
	x_count = p_count;
	return x_array != NULL;
}
'''

# Each type of a value that is not Objective-C's, and what it is when it is left out (None: that needs a value)
TYPES = {'boolean': ' default true', 'integer': ' default 5', 'real': ' default 2.5', 'c-string': ' default "text"',
         'utf8-c-string': '', 'utf16-c-string': '', 'c-data': None, 'utf8-c-data': None, 'utf16-c-data': None,
         'lc-array': ''}


@unittest.skipUnless(CAN_BUILD and shutil.which('perl'), WHY_NOT + ', with Perl')
class CompilerOfExternals(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.work = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.work.cleanup)
        cls.lcidlc = os.path.join(cls.work.name, 'lcidlc')
        foundation = os.path.join(cls.work.name, 'foundation.cpp')
        with open(foundation, 'w') as f:
            f.write(FOUNDATION)
        encoded = []
        for name, template in (('Support.mm', 'g_support_template'), ('Support.java', 'g_java_support_template')):
            encoded.append(os.path.join(cls.work.name, template + '.c'))
            subprocess.run(['perl', os.path.join(libraries.REPO, 'util', 'encode_source.pl'), os.path.join(LCIDLC, 'src', name),
                            encoded[-1], template], check=True, timeout=60)
        source = os.path.join(LCIDLC, 'src')
        subprocess.run([libraries.cxx_compiler(), '-std=c++17', '-g', '-w', '-fsanitize=address,undefined',
                        '-fno-sanitize-recover=undefined', '-D_LINUX', '-D__LINUX__', '-D_FILE_OFFSET_BITS=64',
                        '-I' + os.path.join(libraries.REPO, 'libfoundation', 'include'), '-I' + os.path.join(LCIDLC, 'include'),
                        '-I' + source, foundation]
                       + sorted(os.path.join(source, name) for name in os.listdir(source) if name.endswith('.cpp'))
                       + ['-x', 'c'] + encoded + ['-o', cls.lcidlc], check=True, timeout=600)

    def written(self, name, lines):
        """The file that lcidlc writes for this interface."""
        folder = os.path.join(self.work.name, name)
        os.mkdir(folder)
        interface = os.path.join(folder, name + '.lcidl')
        with open(interface, 'w') as f:
            f.write('\n'.join(['external ' + name] + lines) + '\n')
        # (It frees nothing before it ends)
        ran = subprocess.run([self.lcidlc, interface, folder + os.sep], stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                             timeout=120, env=dict(os.environ, ASAN_OPTIONS='detect_leaks=0'))
        self.assertEqual((ran.returncode, ran.stdout), (0, b''))
        return interface + '.cpp'

    def test_all_of_the_support_is_in_an_external(self):
        written = self.written('small', ['', 'command smallDo'])
        for name, made in (('Support.mm', written), ('Support.java', os.path.join(os.path.dirname(written), 'LC.java'))):
            with open(os.path.join(LCIDLC, 'src', name), encoding='utf-8') as f, open(made, encoding='utf-8') as g:
                first, rest = f.read().split('\n', 1)
                there = g.read()
                self.assertIn(rest.strip(), there)
                # (Java's first line names the external's own package)
                if name == 'Support.java':
                    self.assertEqual((first, there.split('\n', 1)[0]), ('package com.runrev.external;', 'package small;'))

    def test_values_of_every_type_in_every_direction(self):
        commands = []
        for kind, default in TYPES.items():
            name = kind.replace('-', '_')
            for way in ('in', 'out', 'inout'):
                commands += ['command %s_%s' % (way, name), '\t%s pValue as %s' % (way, kind),
                             'command %s_%s_and_more' % (way, name), '\tin pMore as integer',
                             '\t%s pValue as %s' % (way, kind), '\treturn %s indirect' % kind]
            commands += ['function return_%s' % name, '\treturn %s' % kind]
            if default is not None:
                commands += ['command optional_%s' % name, '\toptional in pValue as %s%s' % (kind, default)]
        uses = ([], ['use c++-naming'], ['use c++-exceptions'], ['use c++-naming', 'use c++-exceptions'])
        compiled = [subprocess.Popen([libraries.cxx_compiler(), '-std=c++17', '-fsyntax-only', '-w',
                                      '-I' + os.path.join(LCIDLC, 'include'), self.written('every%d' % n, use + commands)],
                                     stdout=subprocess.PIPE, stderr=subprocess.STDOUT) for n, use in enumerate(uses)]
        for use, one in zip(uses, compiled):
            said = one.communicate(timeout=300)[0].decode('utf-8', 'replace')
            with self.subTest(use=use):
                self.assertEqual(one.returncode, 0, said)


def support_java():
    with open(os.path.join(LCIDLC, 'src', 'Support.java'), encoding='utf-8') as f:
        return re.sub(r'/\*.*?\*/|//[^\n]*', '', f.read(), flags=re.DOTALL)


NATIVE = re.compile(r'private static native ([\w.]+) __(\w+)\(([^)]*)\);')


class JavaOfExternals(unittest.TestCase):
    # How a type of Java is called in C; all others are objects
    IN_C = {'void': 'void', 'boolean': 'jboolean', 'int': 'jint', 'long': 'jlong', 'double': 'jdouble',
            'java.lang.Object[]': 'jobjectArray'}

    def test_functions_of_c_are_what_java_takes_them_for(self):
        with open(os.path.join(LCIDLC, 'src', 'InterfaceGenerate.cpp'), encoding='utf-8') as f:
            table = f.read().split('s_java_exports[] =', 1)[1].split('};', 1)[0]
        in_c = {name: (result, [a.split()[0] for a in arguments.split(',')] if arguments else [])
                for name, result, arguments in re.findall(r'\{ "(\w+)", "(\w+)", (?:nil|"([^"]*)"), (?:nil|"[^"]*") \}', table)}
        in_java = {name: (self.IN_C.get(result, 'jobject'),
                          [self.IN_C.get(a.split()[0], 'jobject') for a in arguments.split(',')] if arguments else [])
                   for result, name, arguments in NATIVE.findall(support_java())}
        self.assertGreater(len(in_java), 15)
        for name, types in in_java.items():
            with self.subTest(function=name):
                self.assertEqual(in_c.get(name), types)

    @unittest.skipUnless(shutil.which('javac') and shutil.which('java'), 'needs Java')
    def test_what_java_asks_for(self):
        def stands_in(native_function):
            result, name, arguments = native_function.groups()
            names = ' + ", " + '.join(a.split()[1] for a in arguments.split(',')) if arguments else '""'
            answer = {'void': '', 'boolean': 'return object == 7;', 'int': 'return 1;', 'long': 'return 7;',
                      'double': 'return 1.5;'}.get(result, 'return null;')
            if name == 'WaitIsRunning':
                answer = 'return true;'
            return 'private static %s __%s(%s) { System.out.println("%s " + %s); %s }' % (
                result, name, arguments, name, names, answer)

        with open(os.path.join(libraries.REPO, 'engine', 'src', 'java', 'com', 'runrev', 'android', 'EngineApi.java'),
                  encoding='utf-8') as f:
            engine = f.read()
        files = {
            'android/app/Activity.java': 'package android.app; public class Activity {}',
            'android/view/ViewGroup.java': 'package android.view; public class ViewGroup {}',
            'android/content/Intent.java': 'package android.content; public class Intent {}',
            'com/runrev/android/EngineApi.java': engine,
            'com/runrev/external/LC.java': NATIVE.sub(stands_in, support_java()),
            'Main.java': '''\
import com.runrev.external.LC;
public class Main
{
	public static void main(String[] args)
	{
		LC.Object object = new LC.Object("button 1");
		System.out.println(object.Exists());
		object.Send("hello");
		object.Post("bye");
		object.Release();
		object.Release();
		LC.Wait wait = new LC.Wait(true);
		System.out.println(wait.IsRunning());
		wait.Run();
		wait.Break();
		wait.Reset();
		wait.Release();
		wait.Release();
	}
}
'''}
        with tempfile.TemporaryDirectory() as work:
            for name, text in files.items():
                path = os.path.join(work, 'source', name)
                os.makedirs(os.path.dirname(path), exist_ok=True)
                with open(path, 'w', encoding='utf-8') as f:
                    f.write(text)
            made = os.path.join(work, 'made')
            os.mkdir(made)
            compiled = subprocess.run(['javac', '-nowarn', '-encoding', 'UTF-8', '-d', made]
                                      + [os.path.join(work, 'source', name) for name in files],
                                      stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=300)
            self.assertEqual(compiled.returncode, 0, compiled.stdout.decode('utf-8', 'replace'))
            # (Java ends a line as its system does)
            ran = subprocess.run(['java', '-cp', made, 'Main'], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                                 universal_newlines=True, check=True, timeout=120)
        said = re.sub(r'\[Ljava\.lang\.Object;@\w+', '[]', ran.stdout)
        self.assertEqual(said, '''\
ObjectResolve button 1
ObjectExists 7
true
ObjectSend 7, hello, []
ObjectPost 7, bye, []
ObjectRelease 7
WaitCreate 1
WaitIsRunning 7
true
WaitRun 7
WaitBreak 7
WaitReset 7
WaitRelease 7
''')


if __name__ == '__main__':
    unittest.main()
