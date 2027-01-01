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
   Seth Morrow (2026); its Git history and CHANGELOG.md say what changed. */

///////////////////////////////////////////////////////////////////////////////
// Mac OS X support function definitions

#include <CoreServices/CoreServices.h>
#include <Carbon/Carbon.h>
#include <sys/stat.h>
#include "revdb.h"

#define VXCMD_STRING "VXCMD_macho"

extern "C" 
{
// not used
#define ppcNoLocation 0
#include <pwd.h>
#include <time.h>

#ifdef __BIG_ENDIAN__
#define ntohl(x)       (x)
#define ntohs(x)       (x)
#define htonl(x)       (x)
#define htons(x)       (x)
#endif

#include <unistd.h>
#include <sys/fcntl.h>

extern int lstat(const char *path, struct stat *sb);

#include <sys/stat.h>
#include <sys/utsname.h>
}


inline char *pStrcpy(unsigned char *dest, const unsigned char *src)
{
    memmove(dest, src, ((size_t)*src) + 1);
    return (char*)dest;
}
