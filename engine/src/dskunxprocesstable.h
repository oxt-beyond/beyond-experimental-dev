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

#ifndef __DSKUNXPROCESSTABLE_H__
#define __DSKUNXPROCESSTABLE_H__

#include "globdefs.h"

#include <signal.h>

////////////////////////////////////////////////////////////////////////////////

// What Linux and macOS do alike with the processes that the engine has started
// (processtable.h). dskunxprocess.h is how they are started.

// Notes each process that has ended: its ID is 0 then, and its exit code kept
void OXTUnixCheckProcesses(void);

// The same for the handler of a signal, which can come while the engine reads
// what such a process has written. It leaves the stream to the next
// OXTUnixCheckProcesses: a stream that is being read is locked, and the handler
// waited for that lock for ever now and then, and the engine with it.
void OXTUnixNoteEndedProcesses(void);

// Closes the streams of a process, which stays in the table until it has ended
void OXTUnixCloseProcess(uindex_t p_index);

// Ends the processes that the engine still talks to, and forgets all of them
void OXTUnixKillAllProcesses(void);

// The same for an engine that has crashed, whose memory may be damaged and
// locked: it frees nothing
void OXTUnixKillProcessesAfterCrash(void);

// Writes "<engine> exiting on signal <n>" to the standard error, before that
void OXTUnixPrintCrashMessage(int p_signal);

// Whether a SIGFPE is a division that the processor could not do: by zero, or with a result
// that has no room. (p_info is what the signal's handler is told.) When the handler returns,
// the processor does the same instruction again, and the next signal comes, for ever. So that
// is a crash, and a SIGFPE that a program has sent is none.
bool OXTUnixIsFailedDivision(const siginfo_t *p_info);

////////////////////////////////////////////////////////////////////////////////

#endif
