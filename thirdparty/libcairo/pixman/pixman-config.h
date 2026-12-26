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

/* pixman draws what of a page a PDF cannot say, which is little, so it is
   built without the parts in each processor's assembly: they are only
   faster. */

#ifndef __PIXMAN_CONFIG_H__
#define __PIXMAN_CONFIG_H__

#define PACKAGE "pixman"

/* The engine prints from one thread. */
#define PIXMAN_NO_TLS 1

#if defined(__GNUC__)
#define SIZEOF_LONG __SIZEOF_LONG__
#define HAVE_BUILTIN_CLZ 1
#define TOOLCHAIN_SUPPORTS_ATTRIBUTE_CONSTRUCTOR 1
#else
#define SIZEOF_LONG 4
#endif

#endif
