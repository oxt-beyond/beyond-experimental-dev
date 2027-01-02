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
#include "scriptflow.h"
#include "usersignals.h"
#include "engine-stop.h"
#include "srvdebug.h"
#include "srvmain.h"
#include "dskunxprocesstable.h"

#undef isatty
#include <unistd.h>
#include <stdio.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <sys/time.h>
#include <pwd.h>
#include <dirent.h>
#include <cxxabi.h>
#include <dlfcn.h>
#include <execinfo.h>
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
    // The system gets the folder's name as it gets all others. As native text, a name with a
    // letter such as "ä" was that of another folder, and one with a Japanese letter was none.
    OXTAutoStringRefAsSysString t_folder, t_prefix;
    OXTAutoCustomPointer<char,OXTCStringFree> t_temp_file;
    if (!t_folder.Lock(p_path) || !t_prefix.Lock(p_prefix)
            || !OXTCStringFormat(&t_temp_file, "%s/%sXXXXXXXX", *t_folder, *t_prefix))
		return false;
	
	int t_fd;
    t_fd = mkstemp(*t_temp_file);
    if (t_fd == -1)
        return false;
	
    // OXT-Beyond: to be read too. A request of more than 64 KB is kept in such a file, and
    // could not be read a second time: a page that took $_POST_RAW had no $_FILES.
    OXTAutoStringRef t_name;
    IO_handle t_file = nil;
    if (OXTStringCreateWithSysString(*t_temp_file, &t_name))
        t_file = OXTsystem->OpenFd(t_fd, kOXTOpenFileModeUpdate);
    if (t_file == nil)
    {
        close(t_fd);
        unlink(*t_temp_file);
        return false;
    }

    r_file = t_file;
    r_name = t_name.Take();
	return true;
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

////////////////////////////////////////////////////////////////////////////////

// Says on stderr which functions the engine was in
static void handle_backtrace(void)
{
	void *t_callstack[16];
	int t_frame_count;
	t_frame_count = backtrace(t_callstack, 16);
	
	for(int i = 1; i < t_frame_count; i++)
	{
		Dl_info t_info;
		if (dladdr(t_callstack[i], &t_info) != 0 && t_info . dli_sname != NULL)
		{
			bool t_handled;
			t_handled = false;
			
			if (t_info . dli_sname[0] == '_' && t_info . dli_sname[1] == 'Z')
			{
				int t_status;
				char *t_symbol;
				t_symbol = abi::__cxa_demangle(t_info . dli_sname, NULL, NULL, &t_status);
				if (t_status == 0)
				{
					fprintf(stderr, "  in %s @ %td\n", t_symbol, (char *)t_callstack[i] - (char *)t_info . dli_saddr);
					t_handled = true;
				}
			}
			
			if (!t_handled)
				fprintf(stderr, "  in %s @ %td\n", t_info . dli_sname, (char *)t_callstack[i] - (char *)t_info . dli_saddr);
		}
		else
			fprintf(stderr, "  in <unknown> @ %p\n", t_callstack[i]);
	}
}

static void end_after_crash(int p_signal)
{
	fprintf(stderr, "livecode-server exited due to fatal signal %d\n", p_signal);
	handle_backtrace();
	exit(-1);
}

// What ends the server, or asks it for something, comes as a signal

static void handle_signal(int p_signal)
{
	switch(p_signal)
	{
		case SIGUSR1:
			OXTUserSignalCame(1);
			break;
		case SIGUSR2:
			OXTUserSignalCame(2);
			break;
		case SIGTERM:
			fprintf(stderr, "livecode-server exited by request\n");
			OXTEngineQuit();
			OXTExitToTop::SetAsked(true);
			break;
		case SIGILL:
		case SIGSEGV:
		case SIGBUS:
		case SIGABRT:
			end_after_crash(p_signal);
			break;
		case SIGINT:
			// We received an interrupt so let the debugger (if present) handle it.
			OXTServerDebugInterrupt();
			break;
		case SIGHUP:
		case SIGQUIT:
			fprintf(stderr, "livecode-server exited due to termination signal %d\n", p_signal);
			exit(1);
			break;
		case SIGCHLD:
			break;
		case SIGALRM:
			break;
		case SIGPIPE:
			break;
		default:
			break;
	}
}

static void handle_arithmetic_signal(int p_signal, siginfo_t *p_info, void *)
{
	if (OXTUnixIsFailedDivision(p_info))
		end_after_crash(p_signal);
	OXTS_seterrno(EDOM);
}

void OXTServerCatchSignals(void)
{
	struct sigaction t_action;
	memset(&t_action, 0, sizeof(t_action));
	t_action.sa_sigaction = handle_arithmetic_signal;
	t_action.sa_flags = SA_RESTART | SA_SIGINFO;
	sigaction(SIGFPE, &t_action, nullptr);

	signal(SIGUSR1, handle_signal);
	signal(SIGUSR2, handle_signal);
	signal(SIGBUS, handle_signal);
	signal(SIGHUP, handle_signal);
	signal(SIGQUIT, handle_signal);
	signal(SIGCHLD, handle_signal);
	signal(SIGALRM, handle_signal);
	signal(SIGPIPE, handle_signal);
	signal(SIGTERM, handle_signal);
	signal(SIGILL, handle_signal);
	signal(SIGSEGV, handle_signal);
	signal(SIGINT, handle_signal);
	signal(SIGABRT, handle_signal);
}
