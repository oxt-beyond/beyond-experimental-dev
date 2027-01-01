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

#include "prefix.h"

#include "system.h"
#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "osspec.h"

#undef isatty
#include <unistd.h>
#include <stdio.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <sys/time.h>
#include <pwd.h>
#include <dirent.h>
#include <dlfcn.h>
#include <poll.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <signal.h>
#include <netdb.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/utsname.h>
#include <sys/wait.h>

#include <sys/file.h>

#include <iconv.h>
#include "text.h"

struct OXTDateTime
{
	int4 year;
	int4 month;
	int4 day;
	int4 hour;
	int4 minute;
	int4 second;
	int4 bias;
};

////////////////////////////////////////////////////////////////////////////////

bool OXTS_get_temporary_folder(OXTStringRef &r_temp_folder)
{
	bool t_success = true;

	// OXT-Beyond: one that is empty says no folder either. There was none at all then,
	// and the engine ended when it needed one.
	OXTAutoStringRef t_tmpdir_string;
	if (!OXTS_getenv(OXTSTR("TMPDIR"), &t_tmpdir_string) || OXTStringIsEmpty(*t_tmpdir_string))
	{
		t_tmpdir_string . Reset();
		t_tmpdir_string = OXTSTR("/tmp");
	}

	if (OXTStringGetNativeCharAtIndex(*t_tmpdir_string, OXTStringGetLength(*t_tmpdir_string) - 1) == '/')
		t_success = OXTStringCopySubstring(*t_tmpdir_string, OXTRangeMake(0, OXTStringGetLength(*t_tmpdir_string) - 1), r_temp_folder);
	else
		t_success = OXTStringCopy(*t_tmpdir_string, r_temp_folder);

	return t_success;
}

class OXTStdioFileHandle;

bool OXTS_create_temporary_file(OXTStringRef p_path, OXTStringRef p_prefix, IO_handle &r_file, OXTStringRef &r_name)
{
    OXTAutoCustomPointer<char,OXTCStringFree> t_temp_file;
    if (!OXTCStringFormat(&t_temp_file, "%s/%sXXXXXXXX", OXTStringGetCString(p_path), OXTStringGetCString(p_prefix)))
		return false;
	
	int t_fd;
    t_fd = mkstemp(*t_temp_file);
    if (t_fd == -1)
        return false;
	
    if (!OXTStringCreateWithCString(*t_temp_file, r_name))
        return false;

    // OXT-Beyond: to be read too. A request of more than 64 KB is kept in such a file, and
    // could not be read a second time: a page that took $_POST_RAW had no $_FILES.
    r_file = OXTsystem->OpenFd(t_fd, kOXTOpenFileModeUpdate);
	return r_file != nil;
}

bool OXTSystemLockFile(IO_handle p_file, bool p_shared, bool p_wait)
{
    // FRAGILE? In case p_file is a OXTMemoryMappedFile, getFilePointer returns a char*...
	int t_fd = fileno((FILE*)p_file->GetFilePointer());
	int32_t t_op = 0;
	
	if (p_shared)
		t_op = LOCK_SH;
	else
		t_op = LOCK_EX;
	
	if (!p_wait)
		t_op |= LOCK_NB;
	
	return 0 == flock(t_fd, t_op);
}

// OXT-Beyond: whether a file that is open still has a name in its folder:
// false once it has been deleted (OXTSessionOpenSession). A file whose state
// cannot be read is taken to have one, as before.
bool OXTSystemFileIsLinked(IO_handle p_file)
{
	int t_fd = fileno((FILE*)p_file->GetFilePointer());
	struct stat t_stat;
	if (t_fd < 0 || fstat(t_fd, &t_stat) != 0)
		return true;
	return t_stat.st_nlink > 0;
}

// OXT-Beyond: a session file or the session index: its owner alone reads
// and writes it. A file another user owns stays as it is.
void OXTSystemMakeFilePrivate(IO_handle p_file)
{
	int t_fd = fileno((FILE*)p_file->GetFilePointer());
	if (t_fd >= 0)
		fchmod(t_fd, S_IRUSR | S_IWUSR);
}
