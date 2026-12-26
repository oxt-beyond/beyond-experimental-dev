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

/* What cairo's and pixman's own builds would find on the platforms that the
   engine is built for, as far as the files that are here ask. */

#ifndef __CAIRO_CONFIG_H__
#define __CAIRO_CONFIG_H__

/* What cairo is built with: the public part is in cairo-features.h. zlib is
   thirdparty/libz. */
#define HAVE_ZLIB 1
#define HAS_PIXMAN_GLYPHS 1

/* Only revpdfprinter calls cairo, and the engine prints from one thread. */
#define CAIRO_NO_MUTEX 1

#define HAVE_STDINT_H 1
#define HAVE_INTTYPES_H 1
#define HAVE_UINT64_T 1

#if defined(__GNUC__)
/* GCC and Clang: C11's atomic types (with the older __atomic functions
   cairo keeps pointers as numbers, and compilers since Clang 15 and GCC 14
   refuse what cairo-image-source.c does with those), 128-bit integers on
   64-bit processors */
#define HAVE_C11_ATOMIC_PRIMITIVES 1
#if defined(__SIZEOF_INT128__)
#define HAVE___UINT128_T 1
#endif
#define WARN_UNUSED_RESULT __attribute__((__warn_unused_result__))
#else
/* Microsoft's compiler: cairo uses Windows' Interlocked functions there.
   It knows C11's word for a variable of each thread's own only when it is
   asked for C11, which older Windows SDKs do not compile with. */
#define WARN_UNUSED_RESULT
#define _Thread_local __declspec(thread)
#endif

#if !defined(_WIN32)
#define HAVE_FCNTL_H 1
#define HAVE_UNISTD_H 1
#define HAVE_STRNDUP 1
#define HAVE_LOCALTIME_R 1
#define HAVE_GMTIME_R 1
#define HAVE_CLOCK_GETTIME 1
#endif

#if defined(__linux__)
#define HAVE_BYTESWAP_H 1
#endif

#if defined(__APPLE__)
#define HAVE_XLOCALE_H 1
#endif

#endif
