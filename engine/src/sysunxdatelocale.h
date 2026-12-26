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

#ifndef __SYSUNXDATELOCALE_H__
#define __SYSUNXDATELOCALE_H__

#include "date.h"

#include <langinfo.h>

////////////////////////////////////////////////////////////////////////////////

// What says how a language writes dates and times: the C library's nl_langinfo(),
// or a test
typedef char *(*MCUnixLanguageInfo)(nl_item p_item);

// The names, words and formats of that language, as the engine has them (date.h)
void MCUnixFetchDateTimeLocale(MCUnixLanguageInfo p_language, MCDateTimeLocale& r_locale);

////////////////////////////////////////////////////////////////////////////////

#endif
