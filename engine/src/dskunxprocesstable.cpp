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

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "osspec.h"
#include "processtable.h"
#include "startup.h"
#include "system.h"

#include "dskunxprocesstable.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>

////////////////////////////////////////////////////////////////////////////////

void OXTUnixNoteEndedProcesses(void)
{
	if (OXTprocesses.PutOffCheck())
		return;

	// What the signal interrupts can be about to look at it
	int t_errno = errno;
	for (uindex_t i = 0; i < OXTprocesses.GetCount(); i++)
	{
		Streamnode& t_process = OXTprocesses[i];
		if (t_process.pid <= 0)
			continue;

		// (another part of the engine may have waited for it already)
		int t_status = 0;
		if (waitpid(t_process.pid, &t_status, WNOHANG) != t_process.pid)
			continue;

		t_process.pid = 0;
		t_process.retcode = WEXITSTATUS(t_status);
		t_process.has_just_ended = true;
	}
	errno = t_errno;
}

void OXTUnixCheckProcesses(void)
{
	OXTUnixNoteEndedProcesses();

	for (uindex_t i = 0; i < OXTprocesses.GetCount(); i++)
	{
		Streamnode& t_process = OXTprocesses[i];
		if (!t_process.has_just_ended)
			continue;

		// What it has written can still be read, after an end that was seen
		// too early
		t_process.has_just_ended = false;
		if (t_process.ihandle != nullptr)
			clearerr(static_cast<FILE *>(t_process.ihandle->GetFilePointer()));
	}
}

void OXTUnixCloseProcess(uindex_t p_index)
{
	Streamnode& t_process = OXTprocesses[p_index];
	if (t_process.ihandle != nullptr)
		OXTS_close(t_process.ihandle);
	t_process.ihandle = nullptr;
	if (t_process.ohandle != nullptr)
		OXTS_close(t_process.ohandle);
	t_process.ohandle = nullptr;
	t_process.mode = OM_NEITHER;
}

////////////////////////////////////////////////////////////////////////////////

// Only an ID above 0 is one that fork() gave. To kill(), 0 is the engine's whole
// process group, -1 is every process the user may signal, and any other number
// below 0 is a process group: none of them the engine's to end.
static void __EndProcess(const Streamnode& p_process)
{
	if (p_process.pid <= 0 ||
		(p_process.ihandle == nullptr && p_process.ohandle == nullptr))
		return;
	kill(p_process.pid, SIGKILL);
	waitpid(p_process.pid, nullptr, 0);
}

// The engine no longer wants to hear of one that has ended. (To ignore the
// signal would do more: on macOS waitpid() then waits for one process until all
// have ended that the engine has started, those it leaves alone too.)
static void __ForgetEnds(void)
{
	struct sigaction t_action;
	memset(&t_action, 0, sizeof(t_action));
	t_action.sa_handler = SIG_DFL;
	sigaction(SIGCHLD, &t_action, nullptr);
}

void OXTUnixKillAllProcesses(void)
{
	__ForgetEnds();
	while (OXTprocesses.GetCount() > 0)
	{
		uindex_t t_last = OXTprocesses.GetCount() - 1;
		__EndProcess(OXTprocesses[t_last]);
		OXTprocesses.Remove(t_last);
	}
}

void OXTUnixKillProcessesAfterCrash(void)
{
	__ForgetEnds();
	for (uindex_t i = OXTprocesses.GetCount(); i > 0; i--)
		__EndProcess(OXTprocesses[i - 1]);
}

// It takes no memory when it can do without: converting the engine's path to the
// system's text allocates, and would wait for a lock of the heap that the crash
// has left closed. A path in ASCII is the same in every encoding these systems
// use, so it is copied as it is (reading a string's chars allocates nothing); any
// other is converted.
void OXTUnixPrintCrashMessage(int p_signal)
{
	OXTStringRef t_path = OXTStartupGetEnginePath();

	// A crash after the engine has ended (X_close has released its path and
	// cleared it): there is no path left to name, and the line says so
	// rather than converting a string that is not there.
	if (t_path == nullptr)
	{
		fprintf(stderr, "(engine closed) exiting on signal %d\n", p_signal);
		return;
	}

	char t_ascii[1024];
	uindex_t t_length = OXTStringGetLength(t_path);
	bool t_is_ascii = t_length < sizeof(t_ascii);
	for (uindex_t i = 0; t_is_ascii && i < t_length; i++)
	{
		unichar_t t_char = OXTStringGetCharAtIndex(t_path, i);
		if (t_char == 0 || t_char >= 0x80)
			t_is_ascii = false;
		else
			t_ascii[i] = char(t_char);
	}

	if (t_is_ascii)
	{
		t_ascii[t_length] = '\0';
		fprintf(stderr, "%s exiting on signal %d\n", t_ascii, p_signal);
		return;
	}

	OXTAutoStringRefAsSysString t_text;
	fprintf(stderr, "%s exiting on signal %d\n", t_text.Lock(t_path) ? *t_text : "The engine", p_signal);
}

bool OXTUnixIsFailedDivision(const siginfo_t *p_info)
{
	return p_info->si_code == FPE_INTDIV || p_info->si_code == FPE_INTOVF;
}

////////////////////////////////////////////////////////////////////////////////
