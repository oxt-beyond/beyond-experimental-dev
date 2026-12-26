/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

/* What libffi's configure would find out, for every platform that the engine
   is built for. libffi's own sources include it, C and assembly files, and
   nothing else does. tools/ci/tests/test_libffi.py compares it with what
   configure wrote on Linux. */

#ifndef OXT_BEYOND_FFICONFIG_H
#define OXT_BEYOND_FFICONFIG_H

/* The engine has no use for the calls that take their arguments packed */
#define FFI_NO_RAW_API 1

/* string.h and the rest of the C89 headers */
#define STDC_HEADERS 1
#define HAVE_MEMCPY 1

#ifndef _MSC_VER
#define HAVE_ALLOCA_H 1
#define HAVE_HIDDEN_VISIBILITY_ATTRIBUTE 1
#endif

/* The assembler writes unwind information (.cfi_startproc and the like), so
   that debuggers, crash reports and Objective-C exceptions see past a call.
   ARM Linux has tables of its own for that. */
#if !defined(_MSC_VER) && !(defined(__arm__) && !defined(__APPLE__))
#define HAVE_AS_CFI_PSEUDO_OP 1
#endif

#if defined(__SIZEOF_INT128__)
#define HAVE_INT128 1
#endif

#if defined(__SIZEOF_LONG_DOUBLE__) && __SIZEOF_LONG_DOUBLE__ > __SIZEOF_DOUBLE__
#define HAVE_LONG_DOUBLE 1
#endif

/* x86: relocations relative to the place in the unwind information that
   libffi writes itself, and that information's section */
#if defined(__i386__) || defined(__x86_64__)
#define HAVE_AS_X86_PCREL 1
#endif
#if defined(__x86_64__) && defined(__ELF__)
#define HAVE_AS_X86_64_UNWIND_SECTION_TYPE 1
#endif
#if defined(__APPLE__)
#define EH_FRAME_FLAGS "aw"
#else
#define EH_FRAME_FLAGS "a"
#define HAVE_RO_EH_FRAME 1
#endif

/* Where the code of a callback (a "closure") goes.

   Linux and Android: the code is a part of the program's own file, mapped
   once more beside each page of callbacks' data ("static trampolines"), so
   that no memory is ever writable and executable. Where that cannot be done,
   libffi goes on as it did before: on Linux with a temporary file, on Android
   with memory that is both.

   Macs with Apple Silicon: the same, with the system's vm_remap().
   Intel Macs and Windows: memory that is writable and executable. */
#if defined(__linux__)
#define FFI_EXEC_STATIC_TRAMP 1
#endif
#if defined(__APPLE__) && defined(__aarch64__)
#define FFI_EXEC_TRAMPOLINE_TABLE 1
#elif defined(__APPLE__) || defined(__ANDROID__)
#define FFI_MMAP_EXEC_WRIT 1
#endif

/* (glibc has both from 2.27 on; Android has them from versions 11 and 6 on,
   later than the first that the engine runs on) */
#if defined(__linux__) && !defined(__ANDROID__)
#define HAVE_MEMFD_CREATE 1
#define HAVE_MKOSTEMP 1
#endif

#ifdef HAVE_HIDDEN_VISIBILITY_ATTRIBUTE
#ifdef LIBFFI_ASM
#ifdef __APPLE__
#define FFI_HIDDEN(name) .private_extern name
#else
#define FFI_HIDDEN(name) .hidden name
#endif
#else
#define FFI_HIDDEN __attribute__ ((visibility ("hidden")))
#endif
#else
#ifdef LIBFFI_ASM
#define FFI_HIDDEN(name)
#else
#define FFI_HIDDEN
#endif
#endif

#endif
