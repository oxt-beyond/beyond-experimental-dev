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

#ifndef __DSKUNXPROCESS_H__
#define __DSKUNXPROCESS_H__

#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#include "processoutput.h"
#include "sysunxpipe.h"

////////////////////////////////////////////////////////////////////////////////

// How Linux and macOS start a program and talk to it: what dsklnxprocess.cpp
// and dskmacprocess.cpp have in common.
//
// Nothing of the engine is used here, so that its C++ tests can start programs
// without one (test/test_unix_process.cpp).

////////////////////////////////////////////////////////////////////////////////

// Splits a command line into the arguments of "open process": at its spaces,
// but for those between double quotes. A quote is one only at the start of an
// argument; a backslash and a single quote are letters like any other.
//
// The arguments are parts of x_line, which is changed. r_arguments has nullptr
// after the last one, and is for delete[].
bool MCUnixSplitCommandLine(char *x_line, char **&r_arguments, uint32_t &r_count);

////////////////////////////////////////////////////////////////////////////////

struct MCUnixProgram
{
	const char *path = nullptr;
	// Whether a path without a "/" is looked for in PATH
	bool search_path = false;
	// With nullptr after the last
	char *const *arguments = nullptr;
	// The same, or nullptr for the environment of this process
	char **environment = nullptr;
	// What the program reads, and what it writes to, its errors too: above 2,
	// as the ends of a MCUnixPipe are. With -1 it has none.
	int input = -1;
	int output = -1;
};

// Starts a program. Gives its process ID, or -1 with errno set. When there is no
// such program there is a process all the same, which ends with the code 255.
pid_t MCUnixStartProgram(const MCUnixProgram& p_program);

// The same, with x_input made for what the program reads and x_output for what
// it writes. Either can be nullptr. The program's ends are closed here after it
// was started.
//
// False with errno set when there can be no pipe; then nothing was started.
bool MCUnixStartProgramWithPipes(const MCUnixProgram& p_program, MCUnixPipe *x_input, MCUnixPipe *x_output, pid_t& r_pid);

////////////////////////////////////////////////////////////////////////////////

class MCUnixOutput: public MCProcessOutput
{
public:
	enum Result
	{
		kRead,
		// There is nothing now, but there can be more
		kNothingYet,
		// The program has closed its output (and so has each that it started)
		kEnd,
		// There is no memory left for more
		kTooMuch,
	};

	// Reads some of what is there. p_fd must not wait (MCUnixSetNonBlocking).
	Result Read(int p_fd);
};

// Writes all of p_bytes to a program, however long it takes to read them, and
// reads what it writes meanwhile. (With that left in the pipe, a program that
// waits for room there would never read the rest of its input.)
//
// It is no failure when the program reads no more: then the rest is not
// written. False when there is no memory left. Neither p_input nor p_output
// waits after this.
bool MCUnixWriteAll(int p_input, const char *p_bytes, size_t p_count, int p_output, MCUnixOutput& x_output);

////////////////////////////////////////////////////////////////////////////////

#endif
