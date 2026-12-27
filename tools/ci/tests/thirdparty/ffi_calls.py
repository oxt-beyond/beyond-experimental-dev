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

"""Writes a C program that calls functions through libffi, and through the
callbacks that libffi makes, with random types and values.

  python3 tools/ci/tests/thirdparty/ffi_calls.py SEED COUNT [win32] [scalars] > calls.c

For each of COUNT functions the program has

- a C function that notes the arguments it is given and returns an answer,
  which it calls with ffi_call;
- a callback with the same arguments and answer (a libffi closure), which it
  calls from C.

Both must be given every argument as it was, and give back the answer. The C
compiler's idea of the call is thus held against libffi's, in both
directions. A fifth as many functions again take a variable number of
arguments ("..."). Last, it makes thousands of callbacks at once, frees half
of them, makes more, and calls each.

The types are what the engine can pass (integers of every size, float,
double, pointers and structures of these, nested ones too), with up to 16
arguments. "scalars" leaves the structures out. "win32" adds the calling
conventions of 32-bit Windows that Microsoft's C compiler has (all of them are
in ffi_conventions.c, beside this file).

The program prints a line for each mistake (the function's number, what was
wrong and its declaration), then "<n> functions, <m> mistakes", and ends with
status 1 if there was any. tools/ci/tests/test_libffi.py builds and runs it.
"""

import random
import sys

# (C type, libffi's type, bytes)
INTEGERS = [
    ('signed char', 'ffi_type_sint8', 1),
    ('unsigned char', 'ffi_type_uint8', 1),
    ('short', 'ffi_type_sint16', 2),
    ('unsigned short', 'ffi_type_uint16', 2),
    ('int', 'ffi_type_sint32', 4),
    ('unsigned int', 'ffi_type_uint32', 4),
    ('long long', 'ffi_type_sint64', 8),
    ('unsigned long long', 'ffi_type_uint64', 8),
]
SMALL = INTEGERS[:4]
FLOAT = ('float', 'ffi_type_float', 4)
DOUBLE = ('double', 'ffi_type_double', 8)
POINTER = ('pointer', 'ffi_type_pointer', 0)
SCALARS = INTEGERS + [FLOAT, DOUBLE, POINTER]
# What an argument in the "..." of a declaration can be, as C passes it
PROMOTED = INTEGERS[4:] + [DOUBLE, POINTER]

DEFAULT = ('FFI_DEFAULT_ABI', '')
WIN32 = [DEFAULT, ('FFI_STDCALL', '__stdcall'), ('FFI_FASTCALL', '__fastcall'),
         ('FFI_MS_CDECL', '__cdecl')]

HEAD = '''\
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "ffi.h"

typedef void *pointer;

static int called, mistakes;

static void mistake(int number, const char *what, const char *declaration)
{
  mistakes++;
  printf("%d\\t%s\\t%s\\n", number, what, declaration);
}
'''

MANY = '''
/* Many callbacks at once: more than fit in one page of memory, and in the
   places of some that were freed */

#define MANY 5000

static ffi_closure *closures[MANY];
static void *codes[MANY];
static int numbers[MANY];
static ffi_cif many_cif;
static ffi_type *many_types[] = { &ffi_type_sint32, NULL };

static void add_number(ffi_cif *cif, void *result, void **values, void *data)
{
  (void)cif;
  *(ffi_sarg *)result = *(int *)values[0] + *(int *)data;
}

static int make_callbacks(int first, int step)
{
  int i;
  for (i = first; i < MANY; i += step)
    {
      codes[i] = NULL;
      closures[i] = (ffi_closure *)ffi_closure_alloc(sizeof(ffi_closure), &codes[i]);
      if (closures[i] == NULL
          || ffi_prep_closure_loc(closures[i], &many_cif, add_number, &numbers[i], codes[i]) != FFI_OK)
        return 0;
    }
  return 1;
}

static int call_callbacks(int first, int step)
{
  int i;
  for (i = first; i < MANY; i += step)
    if (((int (*)(int))codes[i])(1000000) != 1000000 + numbers[i])
      return 0;
  return 1;
}

static void free_callbacks(int first, int step)
{
  int i;
  for (i = first; i < MANY; i += step)
    ffi_closure_free(closures[i]);
}

static int writable_code(void)
{
  /* Linux: memory that is writable and executable */
  int found = 0;
#ifdef __linux__
  char line[4096];
  FILE *maps = fopen("/proc/self/maps", "r");
  while (maps != NULL && fgets(line, sizeof(line), maps) != NULL)
    if (strstr(line, " rwx") != NULL)
      found = 1;
  if (maps != NULL)
    fclose(maps);
#endif
  return found;
}

static void test_many(void)
{
  int i;
  for (i = 0; i < MANY; i++)
    numbers[i] = i * 7;
  if (ffi_prep_cif(&many_cif, FFI_DEFAULT_ABI, 1, &ffi_type_sint32, many_types) != FFI_OK
      || !make_callbacks(0, 1) || !call_callbacks(0, 1))
    mistake(-1, "many callbacks", "");
  free_callbacks(0, 2);
  if (!call_callbacks(1, 2))
    mistake(-1, "the callbacks that are left", "");
  if (!make_callbacks(0, 2) || !call_callbacks(0, 1))
    mistake(-1, "callbacks in the places of others", "");
  if (writable_code())
    mistake(-1, "memory that is writable and executable", "");
  free_callbacks(0, 1);
}
'''


class Struct:
    """A structure type: its fields are scalars and structures."""

    def __init__(self, number, fields):
        self.name = 'S%d' % number
        self.fields = fields


def c_type(t):
    return 'void' if t is None else t.name if isinstance(t, Struct) else t[0]


def ffi_type(t):
    return '&ffi_type_void' if t is None else '&ffi_' + t.name if isinstance(t, Struct) else '&' + t[1]


def shown(t):
    """A type as the program's messages show it: short, a structure with
    its fields."""
    if isinstance(t, Struct):
        return '{%s}' % ' '.join(shown(f) for f in t.fields)
    name = c_type(t)
    for long_name, short_name in (('unsigned ', 'u'), ('signed ', 's'), ('long long', 'i64'),
                                  ('pointer', 'ptr')):
        name = name.replace(long_name, short_name)
    return name


def declaration(convention, answer, arguments, fixed=None):
    names = [shown(t) for t in arguments]
    if fixed is not None:
        names.insert(fixed, '...')
    return (convention + ' ' if convention else '') + '%s(%s)' % (shown(answer), ', '.join(names))


def same(t, a, b):
    """The C expression that is true when <a> and <b> have the same value."""
    if isinstance(t, Struct):
        return ' && '.join(same(f, '%s.f%d' % (a, i), '%s.f%d' % (b, i)) for i, f in enumerate(t.fields))
    return '%s == %s' % (a, b)


class Program:

    def __init__(self, seed, conventions, structures=True):
        self.random = random.Random(seed)
        self.conventions = conventions
        self.structures = structures
        self.structs = []
        self.lines = []

    def write(self, *lines):
        self.lines.extend(lines)

    # What is called

    def struct(self, depth=0):
        r = self.random
        kind = r.random()
        if kind < 0.35:
            # all of a kind: an array, and what the ARM processors pass in
            # registers for real numbers
            fields = [r.choice(SCALARS)] * r.randint(1, 5)
        elif kind < 0.55:
            # small fields, several of which share a register
            pool = r.choice([SMALL, [FLOAT, DOUBLE], SMALL + [FLOAT], [FLOAT, INTEGERS[4]]])
            fields = [r.choice(pool) for _ in range(r.randint(1, 8))]
        else:
            fields = [r.choice(SCALARS) for _ in range(r.randint(1, 6))]
        if depth < 2 and r.random() < 0.15:
            fields.insert(r.randint(0, len(fields)), self.struct(depth + 1))
        self.structs.append(Struct(len(self.structs), fields))
        return self.structs[-1]

    def value(self, t):
        """A value of the type, in C."""
        r = self.random
        if isinstance(t, Struct):
            return '{ %s }' % ', '.join(self.value(f) for f in t.fields)
        if t is POINTER:
            return '(pointer)(size_t)0x%xu' % r.getrandbits(31)
        if t in (FLOAT, DOUBLE):
            # (a number that both have exactly)
            return '%d.%s%s' % (r.randint(-99999, 99999), r.choice(['0', '5', '25']),
                                'f' if t is FLOAT else '')
        bits = t[2] * 8
        v = r.choice([r.getrandbits(bits), r.getrandbits(bits), 0, (1 << bits) - 1, 1 << (bits - 1)])
        if t[0].startswith('unsigned'):
            return '0x%x%s' % (v, 'ull' if bits == 64 else 'u')
        if bits == 64:
            return '(long long)0x%xull' % v
        if v >> (bits - 1):
            v -= 1 << bits
        return '(-2147483647 - 1)' if v == -(1 << 31) else str(v)

    def function(self):
        """(convention, answer's type, arguments' types)"""
        r = self.random
        structs = r.choice([0, 0.15, 0.5]) if self.structures else 0
        count = r.choice([0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 14, 16])
        arguments = [self.struct() if r.random() < structs else r.choice(SCALARS) for _ in range(count)]
        kind = r.random()
        answer = None if kind < 0.08 else self.struct() if kind < 0.45 and self.structures else r.choice(SCALARS)
        return r.choice(self.conventions), answer, arguments

    def variadic_function(self):
        """(answer's type, arguments' types, how many of them are declared)"""
        r = self.random
        declared = [r.choice(SCALARS) for _ in range(r.randint(0, 4))] + [r.choice(PROMOTED)]
        more = [r.choice(PROMOTED) for _ in range(r.randint(0, 8))]
        return r.choice(PROMOTED), declared + more, len(declared)

    # The C code

    def write_structs(self):
        for s in self.structs:
            self.write('typedef struct { %s } %s;' % (' '.join('%s f%d;' % (c_type(f), i)
                                                              for i, f in enumerate(s.fields)), s.name),
                       'static ffi_type *fields_%s[] = { %s, NULL };' % (
                           s.name, ', '.join(ffi_type(f) for f in s.fields)),
                       'static ffi_type ffi_%s = { 0, 0, FFI_TYPE_STRUCT, fields_%s };' % (s.name, s.name))

    def write_values(self, n, answer, arguments):
        """What the function is given, what it sees and what it answers."""
        for i, t in enumerate(arguments):
            self.write('static %s seen_%d_%d, given_%d_%d = %s;' % (c_type(t), n, i, n, i, self.value(t)))
        if answer:
            self.write('static %s answer_%d = %s;' % (c_type(answer), n, self.value(answer)))
        self.write('static int seen_as_given_%d(void)' % n, '{', '  return called == 1%s;' % ''.join(
            ' && ' + same(t, 'seen_%d_%d' % (n, i), 'given_%d_%d' % (n, i))
            for i, t in enumerate(arguments)), '}')

    def write_forget(self, n, arguments):
        self.write('  called = 0;', '  memset(&result, 0xa5, sizeof(result));')
        self.write(*['  memset(&seen_%d_%d, 0x5a, sizeof(seen_%d_%d));' % (n, i, n, i)
                     for i in range(len(arguments))])

    def write_check(self, n, how, answer, text):
        self.write('  if (!seen_as_given_%d()) mistake(%d, "%s, arguments", "%s");' % (n, n, how, text))
        if answer:
            self.write('  if (!(%s)) mistake(%d, "%s, answer", "%s");' % (
                same(answer, 'result.value', 'answer_%d' % n), n, how, text))

    def write_call(self, n, answer, arguments):
        """The call with ffi_call; the variables that follow it in <test_n>."""
        self.write('  ffi_type *types[] = { %s };' % ', '.join([ffi_type(t) for t in arguments] + ['NULL']),
                   '  void *values[] = { %s };' % ', '.join(['&given_%d_%d' % (n, i)
                                                            for i in range(len(arguments))] + ['NULL']),
                   '  union { ffi_arg word; char room[256]; %s } result;' % (
                       c_type(answer) + ' value;' if answer else ''),
                   '  ffi_cif cif;')

    def write_function(self, n, convention, answer, arguments):
        abi, keyword = convention
        text = declaration(keyword, answer, arguments)
        parameters = ', '.join('%s a%d' % (c_type(t), i) for i, t in enumerate(arguments)) or 'void'
        self.write('', '/* %d: %s */' % (n, text))
        self.write_values(n, answer, arguments)

        self.write('static %s %s function_%d(%s)' % (c_type(answer), keyword, n, parameters), '{')
        self.write(*['  seen_%d_%d = a%d;' % (n, i, i) for i in range(len(arguments))])
        self.write('  called++;')
        if answer:
            self.write('  return answer_%d;' % n)
        self.write('}')

        self.write('static void callback_%d(ffi_cif *cif, void *result, void **values, void *data)' % n, '{',
                   '  (void)cif; (void)values; (void)result;')
        self.write(*['  memcpy(&seen_%d_%d, values[%d], sizeof(%s));' % (n, i, i, c_type(t))
                     for i, t in enumerate(arguments)])
        self.write('  if (data == &called) called++;')
        if answer in INTEGERS and answer[2] < 4:
            self.write('  *(ffi_sarg *)result = (ffi_sarg)answer_%d;' % n)
        elif answer:
            self.write('  memcpy(result, &answer_%d, sizeof(answer_%d));' % (n, n))
        self.write('}')

        self.write('static void test_%d(void)' % n, '{')
        self.write_call(n, answer, arguments)
        self.write('  ffi_closure *closure;',
                   '  void *code = NULL;',
                   '  if (ffi_prep_cif(&cif, %s, %d, %s, types) != FFI_OK)' % (abi, len(arguments), ffi_type(answer)),
                   '    { mistake(%d, "ffi_prep_cif", "%s"); return; }' % (n, text))
        if keyword == '__fastcall' and isinstance(answer, Struct):
            # (see "What it does not do" in thirdparty/libffi/ORIGIN)
            self.write('  if (sizeof(answer_%d) > 8 || (sizeof(answer_%d) & (sizeof(answer_%d) - 1)) != 0) return;' % (n, n, n))
        for s in {t.name: t for t in arguments + [answer] if isinstance(t, Struct)}:
            self.write('  if (ffi_%s.size != sizeof(%s)) mistake(%d, "size of %s", "%s");' % (s, s, n, s, text))
        self.write_forget(n, arguments)
        self.write('  ffi_call(&cif, FFI_FN(function_%d), &result, values);' % n)
        self.write_check(n, 'call', answer, text)

        self.write('  closure = (ffi_closure *)ffi_closure_alloc(sizeof(ffi_closure), &code);',
                   '  if (closure == NULL || ffi_prep_closure_loc(closure, &cif, callback_%d, &called, code) != FFI_OK)' % n,
                   '    { mistake(%d, "ffi_prep_closure_loc", "%s"); return; }' % (n, text))
        self.write_forget(n, arguments)
        self.write('  %s((%s (%s *)(%s))code)(%s);' % (
            'result.value = ' if answer else '', c_type(answer), keyword,
            ', '.join(c_type(t) for t in arguments) or 'void',
            ', '.join('given_%d_%d' % (n, i) for i in range(len(arguments)))))
        self.write_check(n, 'callback', answer, text)
        self.write('  ffi_closure_free(closure);', '}')

    def write_variadic_function(self, n, answer, arguments, declared):
        text = declaration('', answer, arguments, declared)
        self.write('', '/* %d: %s */' % (n, text))
        self.write_values(n, answer, arguments)

        self.write('static %s function_%d(%s, ...)' % (c_type(answer), n, ', '.join(
            '%s a%d' % (c_type(t), i) for i, t in enumerate(arguments[:declared]))), '{', '  va_list list;')
        self.write(*['  seen_%d_%d = a%d;' % (n, i, i) for i in range(declared)])
        self.write('  va_start(list, a%d);' % (declared - 1))
        self.write(*['  seen_%d_%d = va_arg(list, %s);' % (n, i, c_type(arguments[i]))
                     for i in range(declared, len(arguments))])
        self.write('  va_end(list);', '  called++;', '  return answer_%d;' % n, '}')

        self.write('static void test_%d(void)' % n, '{')
        self.write_call(n, answer, arguments)
        self.write('  if (ffi_prep_cif_var(&cif, FFI_DEFAULT_ABI, %d, %d, %s, types) != FFI_OK)' % (
            declared, len(arguments), ffi_type(answer)),
                   '    { mistake(%d, "ffi_prep_cif_var", "%s"); return; }' % (n, text))
        self.write_forget(n, arguments)
        self.write('  ffi_call(&cif, FFI_FN(function_%d), &result, values);' % n)
        self.write_check(n, 'call', answer, text)
        self.write('}')


def program(seed, count, conventions=(DEFAULT,), structures=True):
    p = Program(seed, list(conventions), structures)
    functions = [p.function() for _ in range(count)]
    p.write(HEAD)
    p.write_structs()
    for n, (convention, answer, arguments) in enumerate(functions):
        p.write_function(n, convention, answer, arguments)
    total = count + count // 5
    for n in range(count, total):
        p.write_variadic_function(n, *p.variadic_function())
    # (what is printed before a crash is there)
    p.write(MANY, 'int main(void)', '{', '  setvbuf(stdout, NULL, _IONBF, 0);')
    p.write(*['  test_%d();' % n for n in range(total)])
    p.write('  test_many();', '  printf("%d functions, %%d mistakes\\n", mistakes);' % total,
            '  return mistakes != 0;', '}', '')
    return '\n'.join(p.lines)


if __name__ == '__main__':
    sys.stdout.write(program(int(sys.argv[1]), int(sys.argv[2]),
                             WIN32 if 'win32' in sys.argv[3:] else [DEFAULT], 'scalars' not in sys.argv[3:]))
