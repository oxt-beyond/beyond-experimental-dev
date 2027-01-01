/* Copyright (C) 2003-2015 LiveCode Ltd.
 
 This file is part of LiveCode.
 
 LiveCode is free software; you can redistribute it and/or modify it under
 the terms of the GNU General Public License v3 as published by the Free
 Software Foundation.
 
 LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
 WARRANTY; without even the implied warranty of MERCHANTABILITY or
 FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
 for more details.
 
 You should have received a copy of the GNU General Public License
 along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

/* Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
   (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
   Seth Morrow (2026) and Emily-Elizabeth Howard (2026); its Git history and
   CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "osspec.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

// The system locale is the one the user's environment names for collation,
// as libc would choose it: LC_ALL, then LC_COLLATE, then LANG. A POSIX
// name such as "tr_TR.UTF-8" or "de_DE@euro" becomes the ICU name "tr_TR"
// or "de_DE". When none is set, or the environment names the C or POSIX
// locale, the system locale is en_US (as it always was on Linux before).
OXTLocaleRef OXTS_getsystemlocale()
{
    const char *t_env_name = nil;
    const char *t_vars[] = { "LC_ALL", "LC_COLLATE", "LANG" };
    for (const char *t_var : t_vars)
    {
        const char *t_value = getenv(t_var);
        if (t_value != nil && *t_value != '\0')
        {
            t_env_name = t_value;
            break;
        }
    }

    // Keep the language, script and region; drop the codeset and modifier.
    char t_name[64];
    size_t t_length = 0;
    if (t_env_name != nil)
    {
        while (t_env_name[t_length] != '\0' &&
               t_env_name[t_length] != '.' &&
               t_env_name[t_length] != '@' &&
               t_length < sizeof(t_name) - 1)
        {
            char t_char = t_env_name[t_length];
            if (!isalnum((unsigned char)t_char) && t_char != '_' && t_char != '-')
            {
                t_length = 0;
                break;
            }
            t_name[t_length] = t_char;
            t_length++;
        }
    }
    t_name[t_length] = '\0';

    if (t_length == 0 || strcmp(t_name, "C") == 0 || strcmp(t_name, "POSIX") == 0)
        strcpy(t_name, "en_US");

    OXTAutoStringRef t_locale_name;
    OXTLocaleRef t_locale;
    if (!OXTStringCreateWithCString(t_name, &t_locale_name) ||
        !OXTLocaleCreateWithName(*t_locale_name, t_locale))
    {
        /* UNCHECKED */ OXTLocaleCreateWithName(OXTSTR("en_US"), t_locale);
    }
    return t_locale;
}
