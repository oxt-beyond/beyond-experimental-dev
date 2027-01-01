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
   Seth Morrow (2027); its Git history and CHANGELOG.md say what changed. */

#include "dbdriver.h"

#include <revolution/owned.h>

typedef DBConnection *(*new_connectionrefptr) ();
typedef void (*release_connectionrefptr) (DBConnection *dbref);
typedef void (*idcounterrefptr) (unsigned int *tidcounter);
typedef void (*set_callbacksrefptr)(const DBcallbacks *callbacks);

struct DATABASEREC
{
    ExternalOwned<char> dbname;
    idcounterrefptr idcounterptr;
    new_connectionrefptr  newconnectionptr;
    release_connectionrefptr releaseconnectionptr;
    set_callbacksrefptr setcallbacksptr;
    void *driverref;
};

typedef vector<DATABASEREC *> DATABASERECList;
