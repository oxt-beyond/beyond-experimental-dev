/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
PARTICULAR PURPOSE.  See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

/* Where libffi puts the arguments of a call, and where its callbacks look for
   them, for every calling convention of 32-bit Windows that a foreign handler
   can name ("c:lib>function!pascal"). C compilers have only some of these, so
   the function that is called here, and the caller of the callback, are a few
   bytes of machine code that say what is where.

   tools/ci/tests/test_libffi.py builds and runs it, and knows where each
   argument should be. A line for each case:

     pascal {16}(u8,i64)|eax=? edx=? ecx=?|R a1.0 a1.1 a0|R=s0 a0=s3 a1=s1+s2|16

   the convention and the declaration; then for a call what the function finds
   in the registers and, from the top, on the stack (a1.0 is the first word of
   the second argument, R the pointer to the place for a structure, ? something
   else); then for a callback where it found each argument (s0 is the top of the
   stack), and how many bytes it took from the stack. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "ffi.h"

#define CASES 400       /* for each convention */
#define ARGUMENTS 8
#define WORDS 48        /* of the stack */

/* What is called: it keeps the registers and WORDS words of the stack, from
   what follows the return address, and returns. */
static unsigned seen_registers[3], seen_stack[WORDS];
static const char FUNCTION[] =
  "A3 @0"               /* mov [seen_registers + 0], eax */
  "89 15 @1"            /* mov [seen_registers + 4], edx */
  "89 0D @2"            /* mov [seen_registers + 8], ecx */
  "56 57"               /* push esi, edi */
  "8D 74 24 0C"         /* lea esi, [esp + 12] */
  "BF @3"               /* mov edi, seen_stack */
  "B9 30 00 00 00"      /* mov ecx, WORDS */
  "FC F3 A5"            /* cld, rep movsd */
  "5F 5E"               /* pop edi, esi */
  "C3";                 /* ret (libffi puts the stack back itself) */

/* What calls the callback:
   void caller(void *code, unsigned registers[3], unsigned stack[WORDS],
               int *popped) */
static const char CALLER[] =
  "55 89 E5 53 56 57"   /* push ebp; mov ebp, esp; push ebx, esi, edi */
  "8B 75 10"            /* mov esi, [ebp + 16] */
  "B9 30 00 00 00"      /* mov ecx, WORDS */
  "81 EC C0 00 00 00"   /* sub esp, WORDS * 4 */
  "89 E7 89 E3"         /* mov edi, esp; mov ebx, esp */
  "FC F3 A5"            /* cld, rep movsd */
  "8B 45 0C"            /* mov eax, [ebp + 12] */
  "8B 50 04 8B 48 08"   /* mov edx, [eax + 4]; mov ecx, [eax + 8] */
  "8B 00"               /* mov eax, [eax] */
  "FF 55 08"            /* call [ebp + 8] */
  "89 E0 29 D8"         /* mov eax, esp; sub eax, ebx */
  "8B 4D 14 89 01"      /* mov ecx, [ebp + 20]; mov [ecx], eax */
  "DB E3"               /* fninit (an answer may be on the FPU's stack) */
  "8D 65 F4"            /* lea esp, [ebp - 12] */
  "5F 5E 5B 5D C3";     /* pop edi, esi, ebx, ebp; ret */

typedef void (__cdecl *caller_t)(void *, unsigned *, unsigned *, int *);

static unsigned char *machine_code(unsigned char *at, const char *text)
{
  void *addresses[4];
  addresses[0] = &seen_registers[0];
  addresses[1] = &seen_registers[1];
  addresses[2] = &seen_registers[2];
  addresses[3] = seen_stack;
  while (*text)
    if (*text == ' ')
      text++;
    else if (*text == '@')
      {
        memcpy(at, &addresses[text[1] - '0'], 4);
        at += 4;
        text += 2;
      }
    else
      {
        char digits[3];
        digits[0] = text[0];
        digits[1] = text[1];
        digits[2] = 0;
        *at++ = (unsigned char)strtoul(digits, NULL, 16);
        text += 2;
      }
  return at;
}

/* The types: a structure is named by its size */
static ffi_type *in_2[] = { &ffi_type_sint16, NULL };
static ffi_type *in_3[] = { &ffi_type_sint8, &ffi_type_sint8, &ffi_type_sint8, NULL };
static ffi_type *in_4[] = { &ffi_type_sint32, NULL };
static ffi_type *in_8[] = { &ffi_type_sint32, &ffi_type_sint32, NULL };
static ffi_type *in_16[] = { &ffi_type_double, &ffi_type_sint32, NULL };
static ffi_type *in_20[] = { &ffi_type_sint32, &ffi_type_sint32, &ffi_type_sint32, &ffi_type_float,
                             &ffi_type_sint32, NULL };
static ffi_type struct_2 = { 0, 0, FFI_TYPE_STRUCT, in_2 }, struct_3 = { 0, 0, FFI_TYPE_STRUCT, in_3 };
static ffi_type struct_4 = { 0, 0, FFI_TYPE_STRUCT, in_4 }, struct_8 = { 0, 0, FFI_TYPE_STRUCT, in_8 };
static ffi_type struct_16 = { 0, 0, FFI_TYPE_STRUCT, in_16 }, struct_20 = { 0, 0, FFI_TYPE_STRUCT, in_20 };

static const struct { const char *name; ffi_type *type; } types[] = {
  { "i8", &ffi_type_sint8 }, { "u8", &ffi_type_uint8 }, { "i16", &ffi_type_sint16 },
  { "u16", &ffi_type_uint16 }, { "i32", &ffi_type_sint32 }, { "u32", &ffi_type_uint32 },
  { "ptr", &ffi_type_pointer },
  { "float", &ffi_type_float }, { "i64", &ffi_type_sint64 }, { "double", &ffi_type_double },
  { "{2}", &struct_2 }, { "{3}", &struct_3 }, { "{4}", &struct_4 }, { "{8}", &struct_8 },
  { "{16}", &struct_16 }, { "{20}", &struct_20 },
  { "void", &ffi_type_void } };
#define TYPES (sizeof(types) / sizeof(types[0]) - 1)

static const struct { const char *name; ffi_abi abi; } conventions[] = {
  { "sysv", FFI_SYSV }, { "stdcall", FFI_STDCALL }, { "thiscall", FFI_THISCALL },
  { "fastcall", FFI_FASTCALL }, { "cdecl", FFI_MS_CDECL }, { "pascal", FFI_PASCAL },
  { "register", FFI_REGISTER } };

static unsigned state;

static unsigned any(unsigned below)
{
  state = state * 1103515245u + 12345u;
  return (state >> 16) % below;
}

/* The call: no byte of a value is in another value too, so a word says which
   argument it is of. */
static unsigned char values[ARGUMENTS][32];
static int count, of_type[ARGUMENTS];

static void print_word(unsigned word, const void *result)
{
  int i, k;
  if (result != NULL && word == (unsigned)(size_t)result)
    {
      printf("R");
      return;
    }
  for (i = 0; i < count; i++)
    {
      const ffi_type *type = types[of_type[i]].type;
      int size = (int)type->size;
      for (k = 0; k < size; k += 4)
        {
          unsigned expected, mask = size - k >= 4 ? 0xffffffffu : (1u << (8 * (size - k))) - 1;
          memcpy(&expected, values[i] + k, 4);
          if (type->type == FFI_TYPE_SINT8)
            expected = (unsigned)(int)*(signed char *)values[i], mask = 0xffffffffu;
          else if (type->type == FFI_TYPE_SINT16)
            expected = (unsigned)(int)*(short *)values[i], mask = 0xffffffffu;
          else if (type->type == FFI_TYPE_UINT8 || type->type == FFI_TYPE_UINT16)
            expected &= mask, mask = 0xffffffffu;
          /* (what follows a structure in its last word says nothing) */
          if ((word & mask) == (expected & mask))
            {
              printf(size > 4 ? "a%d.%d" : "a%d", i, k / 4);
              return;
            }
        }
    }
  printf("?");
}

/* The callback */
static unsigned given_registers[3], given_stack[WORDS];

static void print_place(const void *value, unsigned size)
{
  static const char *const names[] = { "eax", "edx", "ecx" };
  unsigned k, i;
  for (k = 0; k < size; k += 4)
    {
      unsigned n = size - k < 4 ? size - k : 4;
      if (k)
        printf("+");
      for (i = 0; i < 3 && memcmp((const char *)value + k, &given_registers[i], n) != 0; i++)
        ;
      if (i < 3)
        {
          printf("%s", names[i]);
          continue;
        }
      for (i = 0; i < WORDS && memcmp((const char *)value + k, &given_stack[i], n) != 0; i++)
        ;
      printf(i < WORDS ? "s%u" : "?", i);
    }
}

static void callback(ffi_cif *cif, void *result, void **arguments, void *in_memory)
{
  unsigned i;
  if (in_memory)
    {
      printf("R=");
      print_place(&result, sizeof(result));
    }
  else
    memset(result, 0, 8);
  for (i = 0; i < cif->nargs; i++)
    {
      printf("%sa%u=", i || in_memory ? " " : "", i);
      print_place(arguments[i], (unsigned)cif->arg_types[i]->size);
    }
}

static int test(unsigned char *function, caller_t caller, const char *name, ffi_abi abi)
{
  ffi_cif cif;
  ffi_type *arguments[ARGUMENTS], *answer;
  void *pointers[ARGUMENTS];
  char result[64];
  ffi_closure *closure;
  void *code = NULL;
  int i, words, in_memory, popped = 0, kind = (int)any(3), byte = 0x80, of_answer;

  count = (int)any(ARGUMENTS + 1);
  words = 0;
  for (i = 0; i < count; i++)
    {
      int k;
      of_type[i] = (int)any(kind == 0 ? 7 : kind == 1 ? 10 : TYPES);
      arguments[i] = types[of_type[i]].type;
      pointers[i] = values[i];
      for (k = 0; k < 32; k += 4)
        memset(values[i] + k, k < 20 ? byte++ : 0, 4);
    }
  of_answer = any(2) ? TYPES : (int)any(TYPES);
  answer = types[of_answer].type;

  printf("%s %s(", name, types[of_answer].name);
  for (i = 0; i < count; i++)
    printf(i ? ",%s" : "%s", types[of_type[i]].name);
  printf(")|");
  if (ffi_prep_cif(&cif, abi, count, answer, arguments) != FFI_OK)
    return 0;
  in_memory = answer->type == FFI_TYPE_STRUCT && answer->size != 2 && answer->size != 4 && answer->size != 8;
  words = in_memory;
  for (i = 0; i < count; i++)
    words += ((int)arguments[i]->size + 3) / 4;

  ffi_call(&cif, FFI_FN(function), result, pointers);
  printf("eax=");
  print_word(seen_registers[0], in_memory ? result : NULL);
  printf(" edx=");
  print_word(seen_registers[1], in_memory ? result : NULL);
  printf(" ecx=");
  print_word(seen_registers[2], in_memory ? result : NULL);
  printf("|");
  for (i = 0; i < words; i++)
    {
      if (i)
        printf(" ");
      print_word(seen_stack[i], in_memory ? result : NULL);
    }
  printf("|");

  closure = (ffi_closure *)ffi_closure_alloc(sizeof(ffi_closure), &code);
  if (closure == NULL
      || ffi_prep_closure_loc(closure, &cif, callback, in_memory ? result : NULL, code) != FFI_OK)
    return 0;
  for (i = 0; i < 3; i++)
    memset(&given_registers[i], 0x21 + i, 4);
  for (i = 0; i < WORDS; i++)
    memset(&given_stack[i], 0x41 + i, 4);
  caller(code, given_registers, given_stack, &popped);
  printf("|%d\n", popped);
  ffi_closure_free(closure);
  return 1;
}

int main(void)
{
  unsigned char *function = VirtualAlloc(NULL, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
  unsigned char *caller = machine_code(function, FUNCTION);
  unsigned i, k;
  machine_code(caller, CALLER);
  /* (what is printed before a crash is there) */
  setvbuf(stdout, NULL, _IONBF, 0);
  for (i = 0; i < sizeof(conventions) / sizeof(conventions[0]); i++)
    for (k = 0; k < CASES; k++)
      {
        state = k;
        if (!test(function, (caller_t)caller, conventions[i].name, conventions[i].abi))
          return 1;
      }
  return 0;
}
