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

#include "dskunxprocess.h"
#include "unixthread.h"
#include "nomemory.h"

#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <new>

extern char **environ;

////////////////////////////////////////////////////////////////////////////////

// (On macOS isspace takes parts of accented letters in UTF-8 for spaces)
static bool __IsSpace(char p_char)
{
	return p_char == ' ' || (p_char >= '\t' && p_char <= '\r');
}

bool OXTUnixSplitCommandLine(char *x_line, char **&r_arguments, uint32_t &r_count)
{
	// An argument takes one character at least and the one after it, but for
	// an empty one at the end
	char **t_arguments = new (std::nothrow) char *[strlen(x_line) / 2 + 3];
	if (t_arguments == nullptr)
		return false;

	uint32_t t_count = 0;
	char *t_next = x_line;
	while (*t_next != '\0')
	{
		while (__IsSpace(*t_next))
			t_next++;
		if (*t_next == '"')
		{
			t_arguments[t_count++] = ++t_next;
			while (*t_next != '\0' && *t_next != '"')
				t_next++;
		}
		else
		{
			t_arguments[t_count++] = t_next;
			while (*t_next != '\0' && !__IsSpace(*t_next))
				t_next++;
		}
		if (*t_next != '\0')
			*t_next++ = '\0';
	}
	t_arguments[t_count] = nullptr;

	r_arguments = t_arguments;
	r_count = t_count;
	return true;
}

////////////////////////////////////////////////////////////////////////////////

// Makes p_to what p_from is, or closes it
static void __Connect(int p_from, int p_to)
{
	if (p_from == -1)
		close(p_to);
	else
		dup2(p_from, p_to);
}

// Makes the new process, from a thread that takes no signals. p_blocked are
// those that the program is to block, as the engine does.
//
// Until it runs the program, the new process is a copy of this one, signal
// handlers and all. A signal that comes then would be handled as the engine's
// own (it asks the stack whether to quit, say) and never get to the program. So
// signals wait until the handlers are gone.
static pid_t __Start(const OXTUnixProgram& p_program, const sigset_t& p_blocked)
{
	pid_t t_pid = fork();
	if (t_pid != 0)
		return t_pid;

	// This is the new process. Other threads may have held any lock at the
	// fork, so nothing here allocates memory.

	// (A signal that is ignored stays so, as when a program is run)
	for (int i = 1; i < NSIG; i++)
	{
		struct sigaction t_action;
		if (sigaction(i, nullptr, &t_action) != 0 ||
			t_action.sa_handler == SIG_DFL || t_action.sa_handler == SIG_IGN)
			continue;
		memset(&t_action, 0, sizeof(t_action));
		t_action.sa_handler = SIG_DFL;
		sigaction(i, &t_action, nullptr);
	}
	pthread_sigmask(SIG_SETMASK, &p_blocked, nullptr);

	__Connect(p_program.input, 0);
	__Connect(p_program.output, 1);
	__Connect(p_program.output, 2);

	if (p_program.environment != nullptr)
		environ = p_program.environment;

	if (p_program.path != nullptr)
	{
		if (p_program.search_path)
			execvp(p_program.path, p_program.arguments);
		else
			execv(p_program.path, p_program.arguments);
	}
	_exit(255);
}

#if defined(__APPLE__)

struct __StartInThread
{
	const OXTUnixProgram *program;
	sigset_t blocked;
	pid_t pid;
	int error;
};

static void *__RunStartInThread(void *x_start)
{
	sigset_t t_signals;
	sigfillset(&t_signals);
	pthread_sigmask(SIG_BLOCK, &t_signals, nullptr);

	__StartInThread *t_start = static_cast<__StartInThread *>(x_start);
	t_start->pid = __Start(*t_start->program, t_start->blocked);
	t_start->error = errno;
	return nullptr;
}

#endif

pid_t OXTUnixStartProgram(const OXTUnixProgram& p_program)
{
	sigset_t t_signals, t_before;

#if defined(__APPLE__)
	// The main thread of macOS may not block a signal (unixthread.h): a thread
	// that lives as long as this takes does it.
	__StartInThread t_start;
	t_start.program = &p_program;
	pthread_sigmask(SIG_SETMASK, nullptr, &t_start.blocked);
	pthread_t t_thread;
	if (OXTUnixStartThread(__RunStartInThread, &t_start, t_thread))
	{
		pthread_join(t_thread, nullptr);
		errno = t_start.error;
		return t_start.pid;
	}
#endif

	// On Linux the thread that makes the process has to stay: when it ends, the
	// system can tell the program that its parent has (PR_SET_PDEATHSIG).
	//
	// The end of a child does not wait. The new process has none; and here
	// another thread would be told of it meanwhile, and its handler look
	// through the processes just as this thread adds one (processtable.h).
	sigfillset(&t_signals);
	sigdelset(&t_signals, SIGCHLD);
	pthread_sigmask(SIG_BLOCK, &t_signals, &t_before);
	pid_t t_pid = __Start(p_program, t_before);
	int t_error = errno;
	pthread_sigmask(SIG_SETMASK, &t_before, nullptr);
	errno = t_error;
	return t_pid;
}

bool OXTUnixStartProgramWithPipes(const OXTUnixProgram& p_program, OXTUnixPipe *x_input, OXTUnixPipe *x_output, pid_t& r_pid)
{
	if ((x_input != nullptr && !x_input->Open()) ||
		(x_output != nullptr && !x_output->Open()))
		return false;

	OXTUnixProgram t_program = p_program;
	if (x_input != nullptr)
		t_program.input = x_input->GetReadEnd();
	if (x_output != nullptr)
		t_program.output = x_output->GetWriteEnd();
	r_pid = OXTUnixStartProgram(t_program);

	int t_error = errno;
	if (x_input != nullptr)
		x_input->CloseReadEnd();
	if (x_output != nullptr)
		x_output->CloseWriteEnd();
	errno = t_error;
	return true;
}

////////////////////////////////////////////////////////////////////////////////

static bool __TryAgain(int p_error)
{
	return p_error == EAGAIN || p_error == EWOULDBLOCK || p_error == EINTR;
}

OXTUnixOutput::Result OXTUnixOutput::Read(int p_fd)
{
	const size_t kChunk = 65536;
	char *t_room = MakeRoom(kChunk);
	if (t_room == nullptr)
	{
		OXTNoMemoryTellScript();
		return kTooMuch;
	}

	ssize_t t_read = read(p_fd, t_room, kChunk);
	if (t_read > 0)
	{
		Added(t_read);
		return kRead;
	}
	return t_read == -1 && __TryAgain(errno) ? kNothingYet : kEnd;
}

bool OXTUnixWriteAll(int p_input, const char *p_bytes, size_t p_count, int p_output, OXTUnixOutput& x_output)
{
	OXTUnixSetNonBlocking(p_input);
	OXTUnixSetNonBlocking(p_output);

	bool t_has_output = true;
	size_t t_written = 0;
	while (t_written < p_count)
	{
		struct pollfd t_ends[2];
		t_ends[0].fd = p_input;
		t_ends[0].events = POLLOUT;
		t_ends[0].revents = 0;
		t_ends[1].fd = p_output;
		t_ends[1].events = POLLIN;
		t_ends[1].revents = 0;
		if (poll(t_ends, t_has_output ? 2 : 1, -1) == -1 && !__TryAgain(errno))
			break;

		if (t_ends[1].revents != 0)
		{
			OXTUnixOutput::Result t_result = x_output.Read(p_output);
			if (t_result == OXTUnixOutput::kTooMuch)
				return false;
			t_has_output = t_result != OXTUnixOutput::kEnd;
		}

		if (t_ends[0].revents != 0)
		{
			ssize_t t_count = write(p_input, p_bytes + t_written, p_count - t_written);
			if (t_count > 0)
				t_written += t_count;
			else if (t_count == -1 && !__TryAgain(errno))
				break;
		}
	}
	return true;
}
