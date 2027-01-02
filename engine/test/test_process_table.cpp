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

// OXT-Beyond: the programs that the engine has started (processtable.h), and
// what Linux and macOS do with them (dskunxprocesstable.h).

#include "gtest/gtest.h"

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "osspec.h"
#include "system.h"

#include "processtable.h"

#include <atomic>
#include <string>
#include <thread>

#if defined(__linux__) || defined(_MACOSX)
#define TEST_UNIX
#include "dskunxprocess.h"
#include "dskunxprocesstable.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

#include <atomic>
#include <thread>
#endif

namespace
{

class process_table : public ::testing::Test
{
protected:
	void SetUp() override
	{
		ASSERT_TRUE(OXTInitialize());
		// (its files, and what looks which processes have ended)
		if (OXTsystem == nil)
			OXTS_preinit();
		m_a = Name("a");
		m_b = Name("b");
		m_c = Name("c");
	}

	void TearDown() override
	{
		OXTprocesses.Clear();
		OXTValueRelease(m_a);
		OXTValueRelease(m_b);
		OXTValueRelease(m_c);
		OXTFinalize();
	}

	static OXTNameRef Name(const char *p_name)
	{
		OXTNameRef t_name = nullptr;
		EXPECT_TRUE(OXTNameCreateWithNativeChars((const char_t *)p_name, OXTCStringLength(p_name), t_name));
		return t_name;
	}

	// Adds a process that has the ID p_pid
	static uindex_t Add(OXTProcessTable& x_table, OXTNameRef p_name, int4 p_pid)
	{
		uindex_t t_index = UINDEX_MAX;
		EXPECT_TRUE(x_table.Add(p_name, OM_UPDATE, t_index));
		x_table[t_index].pid = p_pid;
		return t_index;
	}

	// "a1 b2 c3" for a table of those names and IDs
	static std::string Contents(OXTProcessTable& p_table)
	{
		std::string t_contents;
		for (uindex_t i = 0; i < p_table.GetCount(); i++)
		{
			if (i > 0)
				t_contents += ' ';
			t_contents += OXTStringGetCString(OXTNameGetString(p_table[i].name));
			t_contents += std::to_string(p_table[i].pid);
		}
		return t_contents;
	}

	OXTNameRef m_a = nullptr;
	OXTNameRef m_b = nullptr;
	OXTNameRef m_c = nullptr;
};

} // namespace

////////////////////////////////////////////////////////////////////////////////

TEST_F(process_table, a_new_one_has_nothing)
{
	OXTProcessTable t_table;
	EXPECT_EQ(t_table.GetCount(), 0u);
	uindex_t t_index;
	EXPECT_FALSE(t_table.Find(m_a, t_index));
	EXPECT_FALSE(t_table.PutOffCheck());
	t_table.Clear();
	EXPECT_EQ(t_table.GetCount(), 0u);
}

TEST_F(process_table, add)
{
	OXTProcessTable t_table;
	uindex_t t_index = 10;
	ASSERT_TRUE(t_table.Add(m_a, OM_READ, t_index));
	EXPECT_EQ(t_index, 0u);
	ASSERT_TRUE(t_table.Add(m_b, OM_WRITE, t_index));
	EXPECT_EQ(t_index, 1u);
	ASSERT_EQ(t_table.GetCount(), 2u);

	EXPECT_EQ(t_table[0].name, m_a);
	EXPECT_EQ(t_table[0].mode, OM_READ);
	EXPECT_EQ(t_table[1].name, m_b);
	EXPECT_EQ(t_table[1].mode, OM_WRITE);
	EXPECT_FALSE(t_table.PutOffCheck());
	t_table.Clear();
}

// Nothing of an earlier process shows in a new one. (Without that a process
// was once listed with the ID of another.)
TEST_F(process_table, a_new_process_has_not_been_started)
{
	OXTProcessTable t_table;
	for (int i = 0; i < 20; i++)
	{
		uindex_t t_index;
		ASSERT_TRUE(t_table.Add(m_a, OM_UPDATE, t_index));
		Streamnode& t_process = t_table[t_index];
		EXPECT_EQ(t_process.pid, 0);
		EXPECT_EQ(t_process.retcode, 0);
		EXPECT_EQ(t_process.ihandle, nullptr);
		EXPECT_EQ(t_process.ohandle, nullptr);
		EXPECT_FALSE(t_process.read_to_end);
		EXPECT_FALSE(t_process.has_just_ended);
#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
		EXPECT_EQ(t_process.phandle, nullptr);
#elif defined(_MAC_DESKTOP) || defined(_MAC_SERVER)
		EXPECT_EQ(t_process.app.pid, 0);
		EXPECT_EQ(t_process.app.started, 0u);
#endif

		t_process.pid = 4711;
		t_process.retcode = 13;
		t_process.read_to_end = true;
		t_process.has_just_ended = true;
		if (i % 3 == 2)
			t_table.Remove(0);
	}
	t_table.Clear();
}

TEST_F(process_table, remove_keeps_the_order)
{
	OXTProcessTable t_table;
	Add(t_table, m_a, 1);
	Add(t_table, m_b, 2);
	Add(t_table, m_c, 3);
	Add(t_table, m_a, 4);
	EXPECT_EQ(Contents(t_table), "a1 b2 c3 a4");
	t_table.Remove(1);
	EXPECT_EQ(Contents(t_table), "a1 c3 a4");
	t_table.Remove(2);
	EXPECT_EQ(Contents(t_table), "a1 c3");
	t_table.Remove(0);
	EXPECT_EQ(Contents(t_table), "c3");
	Add(t_table, m_b, 5);
	EXPECT_EQ(Contents(t_table), "c3 b5");
	t_table.Remove(0);
	t_table.Remove(0);
	EXPECT_EQ(Contents(t_table), "");
	Add(t_table, m_b, 6);
	EXPECT_EQ(Contents(t_table), "b6");
	t_table.Clear();
	EXPECT_EQ(Contents(t_table), "");
}

// Two processes can have one name: scripts then get the later one
TEST_F(process_table, find)
{
	OXTNameRef t_capital = Name("B");
	OXTProcessTable t_table;
	Add(t_table, m_a, 1);
	Add(t_table, m_b, 2);
	Add(t_table, m_a, 3);

	uindex_t t_index = 10;
	EXPECT_TRUE(t_table.Find(m_a, t_index));
	EXPECT_EQ(t_index, 2u);
	EXPECT_TRUE(t_table.Find(m_b, t_index));
	EXPECT_EQ(t_index, 1u);
	EXPECT_FALSE(t_table.Find(m_c, t_index));
	EXPECT_FALSE(t_table.Find(t_capital, t_index));

	t_table.Remove(2);
	EXPECT_TRUE(t_table.Find(m_a, t_index));
	EXPECT_EQ(t_index, 0u);
	t_table.Clear();
	EXPECT_FALSE(t_table.Find(m_a, t_index));
	OXTValueRelease(t_capital);
}

TEST_F(process_table, holds_the_names)
{
	uindex_t t_a = OXTValueGetRetainCount(m_a);
	uindex_t t_b = OXTValueGetRetainCount(m_b);

	OXTProcessTable t_table;
	Add(t_table, m_a, 1);
	Add(t_table, m_b, 2);
	Add(t_table, m_a, 3);
	EXPECT_EQ(OXTValueGetRetainCount(m_a), t_a + 2);
	EXPECT_EQ(OXTValueGetRetainCount(m_b), t_b + 1);
	t_table.Remove(0);
	EXPECT_EQ(OXTValueGetRetainCount(m_a), t_a + 1);
	EXPECT_EQ(OXTValueGetRetainCount(m_b), t_b + 1);
	t_table.Clear();
	EXPECT_EQ(OXTValueGetRetainCount(m_a), t_a);
	EXPECT_EQ(OXTValueGetRetainCount(m_b), t_b);
}

////////////////////////////////////////////////////////////////////////////////

#if defined(TEST_UNIX)

namespace
{

// Starts "/bin/sh -c <script>"
pid_t StartScript(const char *p_script, OXTUnixPipe *x_input = nullptr, OXTUnixPipe *x_output = nullptr)
{
	const char *t_arguments[] = { "/bin/sh", "-c", p_script, nullptr };
	OXTUnixProgram t_program;
	t_program.path = t_arguments[0];
	t_program.arguments = (char *const *)t_arguments;
	pid_t t_pid = -1;
	EXPECT_TRUE(OXTUnixStartProgramWithPipes(t_program, x_input, x_output, t_pid));
	EXPECT_GT(t_pid, 0);
	return t_pid;
}

// Waits until it has ended, but leaves the news of it to others. One that goes
// on for 10 seconds is ended here.
void WaitUntilEnded(pid_t p_pid)
{
	for (int i = 0; i < 10000; i++)
	{
		siginfo_t t_info;
		memset(&t_info, 0, sizeof(t_info));
		ASSERT_EQ(waitid(P_PID, p_pid, &t_info, WEXITED | WNOWAIT | WNOHANG), 0);
		if (t_info.si_pid == p_pid)
			return;
		usleep(1000);
	}
	kill(p_pid, SIGKILL);
	FAIL() << "it goes on";
}

// Whether the process is there (one that has ended is, until it was waited for)
bool IsThere(pid_t p_pid)
{
	return kill(p_pid, 0) == 0;
}

// The handler of a signal is as it was after a test
class KeepSignalHandler
{
public:
	KeepSignalHandler(int p_signal)
		: m_signal(p_signal)
	{
		sigaction(m_signal, nullptr, &m_action);
	}
	~KeepSignalHandler(void)
	{
		sigaction(m_signal, &m_action, nullptr);
	}

private:
	int m_signal;
	struct sigaction m_action;
};

volatile sig_atomic_t s_ticks;
volatile sig_atomic_t s_ticks_in_a_change;
volatile sig_atomic_t s_faults;

void SetTimer(int p_microseconds)
{
	struct itimerval t_timer;
	memset(&t_timer, 0, sizeof(t_timer));
	t_timer.it_value.tv_usec = p_microseconds;
	setitimer(ITIMER_REAL, &t_timer, nullptr);
}

// This looks through the table as the engine does when a child ends, but not in
// the middle of a change. The processes are numbered there, by their exit code;
// only the last can be without a number, when it has just been added.
void Tick(int)
{
	s_ticks++;
	if (OXTprocesses.PutOffCheck())
		s_ticks_in_a_change++;
	else
		for (uindex_t i = 0; i < OXTprocesses.GetCount(); i++)
		{
			const Streamnode& t_process = OXTprocesses[i];
			if (t_process.name == nullptr || t_process.mode != OM_UPDATE ||
				(i > 0 && t_process.retcode <= OXTprocesses[i - 1].retcode &&
				 !(t_process.retcode == 0 && i == OXTprocesses.GetCount() - 1)))
				s_faults++;
		}
}

} // namespace

TEST_F(process_table, check)
{
	pid_t t_ended = StartScript("exit 7");
	pid_t t_running = StartScript("exec sleep 60");
	pid_t t_other = StartScript("exit 8");
	Add(OXTprocesses, m_a, t_ended);
	Add(OXTprocesses, m_b, t_running);
	// (what a process that could not be started has)
	Add(OXTprocesses, m_c, 0);
	Add(OXTprocesses, m_c, -1);
	WaitUntilEnded(t_ended);
	WaitUntilEnded(t_other);

	OXTS_checkprocesses();
	EXPECT_EQ(OXTprocesses[0].pid, 0);
	EXPECT_EQ(OXTprocesses[0].retcode, 7);
	EXPECT_EQ(OXTprocesses[1].pid, t_running);
	EXPECT_EQ(OXTprocesses[2].pid, 0);
	EXPECT_EQ(OXTprocesses[3].pid, -1);
	EXPECT_FALSE(IsThere(t_ended));

	// The end of a process that the engine does not know is still to be told
	int t_status = 0;
	EXPECT_EQ(waitpid(t_other, &t_status, WNOHANG), t_other);
	EXPECT_EQ(WEXITSTATUS(t_status), 8);

	kill(t_running, SIGKILL);
	WaitUntilEnded(t_running);
	OXTS_checkprocesses();
	EXPECT_EQ(OXTprocesses[1].pid, 0);
}

// What a process has written can be read after it has ended
TEST_F(process_table, output_after_the_end)
{
	OXTUnixPipe t_output;
	pid_t t_pid = StartScript("echo late", nullptr, &t_output);
	Add(OXTprocesses, m_a, t_pid);
	OXTprocesses[0].ihandle = OXTsystem->OpenFd(t_output.TakeReadEnd(), kOXTOpenFileModeRead);
	WaitUntilEnded(t_pid);
	OXTS_checkprocesses();
	EXPECT_EQ(OXTprocesses[0].pid, 0);

	char t_bytes[6] = "";
	uint32_t t_read = 0;
	OXTprocesses[0].ihandle->Read(t_bytes, 5, t_read);
	EXPECT_EQ(t_read, 5u);
	EXPECT_STREQ(t_bytes, "late\n");
	OXTUnixCloseProcess(0);
}

// The handler of a signal can come while the engine reads from a process that
// ends. The stream is locked then, and the handler does not wait for it.
TEST_F(process_table, a_process_that_ends_while_it_is_read)
{
	OXTUnixPipe t_output;
	pid_t t_pid = StartScript("echo late; exit 3", nullptr, &t_output);
	Add(OXTprocesses, m_a, t_pid);
	OXTprocesses[0].ihandle = OXTsystem->OpenFd(t_output.TakeReadEnd(), kOXTOpenFileModeRead);
	FILE *t_stream = static_cast<FILE *>(OXTprocesses[0].ihandle->GetFilePointer());
	WaitUntilEnded(t_pid);

	// (whoever reads here gives the stream back after some seconds, so that this fails and
	// does not wait for ever)
	std::atomic<bool> t_is_locked(false), t_is_noted(false), t_was_noted(false);
	std::thread t_reader([&]
	{
		flockfile(t_stream);
		t_is_locked = true;
		for (int i = 0; i < 5000 && !t_is_noted; i++)
			usleep(1000);
		t_was_noted = t_is_noted.load();
		funlockfile(t_stream);
	});
	while (!t_is_locked)
		usleep(1000);
	OXTUnixNoteEndedProcesses();
	t_is_noted = true;
	t_reader.join();
	EXPECT_TRUE(t_was_noted);
	EXPECT_EQ(OXTprocesses[0].pid, 0);
	EXPECT_EQ(OXTprocesses[0].retcode, 3);

	// An end that was seen before is forgotten with the next look, once
	while (fgetc(t_stream) != EOF)
		;
	EXPECT_TRUE(feof(t_stream));
	OXTS_checkprocesses();
	EXPECT_FALSE(feof(t_stream));
	EXPECT_EQ(fgetc(t_stream), EOF);
	OXTS_checkprocesses();
	EXPECT_TRUE(feof(t_stream));
	OXTUnixCloseProcess(0);
}

// ...and the handler leaves errno as it was, as what it interrupts can be about to look
// at it
TEST_F(process_table, the_error_of_what_a_signal_interrupts)
{
	pid_t t_pid = StartScript("exit 3");
	Add(OXTprocesses, m_a, t_pid);
	// (the system says that there is no such process once somebody has waited for it)
	EXPECT_EQ(waitpid(t_pid, nullptr, 0), t_pid);
	errno = EAGAIN;
	OXTUnixNoteEndedProcesses();
	EXPECT_EQ(errno, EAGAIN);
}

TEST_F(process_table, close)
{
	OXTUnixPipe t_input, t_output;
	// (it ends when its input does)
	pid_t t_pid = StartScript("exec cat", &t_input, &t_output);
	Add(OXTprocesses, m_a, t_pid);
	OXTprocesses[0].ihandle = OXTsystem->OpenFd(t_output.TakeReadEnd(), kOXTOpenFileModeRead);
	OXTprocesses[0].ohandle = OXTsystem->OpenFd(t_input.TakeWriteEnd(), kOXTOpenFileModeWrite);

	OXTUnixCloseProcess(0);
	ASSERT_EQ(OXTprocesses.GetCount(), 1u);
	EXPECT_EQ(OXTprocesses[0].ihandle, nullptr);
	EXPECT_EQ(OXTprocesses[0].ohandle, nullptr);
	EXPECT_EQ(OXTprocesses[0].mode, OM_NEITHER);
	EXPECT_EQ(OXTprocesses[0].pid, t_pid);

	WaitUntilEnded(t_pid);
	OXTS_checkprocesses();
	EXPECT_EQ(OXTprocesses[0].pid, 0);
	EXPECT_EQ(OXTprocesses[0].retcode, 0);
	// (and again, with nothing left to close)
	OXTUnixCloseProcess(0);
}

TEST_F(process_table, kill_all)
{
	KeepSignalHandler t_keep(SIGCHLD);
	uindex_t t_names = OXTValueGetRetainCount(m_a);

	OXTUnixPipe t_output;
	pid_t t_open = StartScript("exec sleep 60", nullptr, &t_output);
	pid_t t_closed = StartScript("exec sleep 60");
	Add(OXTprocesses, m_a, t_open);
	OXTprocesses[0].ihandle = OXTsystem->OpenFd(t_output.TakeReadEnd(), kOXTOpenFileModeRead);
	Add(OXTprocesses, m_a, t_closed);

	OXTUnixKillAllProcesses();
	EXPECT_EQ(OXTprocesses.GetCount(), 0u);
	EXPECT_EQ(OXTValueGetRetainCount(m_a), t_names);
	EXPECT_FALSE(IsThere(t_open));
	// (the engine leaves those alone that it no longer talks to)
	EXPECT_TRUE(IsThere(t_closed));
	kill(t_closed, SIGKILL);
	waitpid(t_closed, nullptr, 0);
}

// The memory of an engine that has crashed can be damaged: it only ends them
TEST_F(process_table, kill_after_a_crash)
{
	KeepSignalHandler t_keep(SIGCHLD);
	uindex_t t_names = OXTValueGetRetainCount(m_a);

	OXTUnixPipe t_output;
	pid_t t_open = StartScript("exec sleep 60", nullptr, &t_output);
	pid_t t_closed = StartScript("exec sleep 60");
	Add(OXTprocesses, m_a, t_open);
	OXTprocesses[0].ihandle = OXTsystem->OpenFd(t_output.TakeReadEnd(), kOXTOpenFileModeRead);
	Add(OXTprocesses, m_a, t_closed);

	OXTUnixKillProcessesAfterCrash();
	EXPECT_EQ(OXTprocesses.GetCount(), 2u);
	EXPECT_EQ(OXTValueGetRetainCount(m_a), t_names + 2);
	EXPECT_FALSE(IsThere(t_open));
	EXPECT_TRUE(IsThere(t_closed));
	kill(t_closed, SIGKILL);
	waitpid(t_closed, nullptr, 0);
	OXTUnixCloseProcess(0);
}

// To kill(), the ID 0 is every process of its group: were it given that, this
// test's child would end by a signal (it has a group of its own for that)
TEST_F(process_table, kill_all_without_an_id)
{
	OXTUnixPipe t_output;
	pid_t t_program = StartScript("exit 0", nullptr, &t_output);
	waitpid(t_program, nullptr, 0);
	Add(OXTprocesses, m_a, 0);
	OXTprocesses[0].ihandle = OXTsystem->OpenFd(t_output.TakeReadEnd(), kOXTOpenFileModeRead);

	pid_t t_child = fork();
	if (t_child == 0)
	{
		if (setsid() == -1)
			_exit(2);
		OXTUnixKillProcessesAfterCrash();
		_exit(0);
	}
	int t_status = -1;
	ASSERT_EQ(waitpid(t_child, &t_status, 0), t_child);
	EXPECT_EQ(t_status, 0);
	OXTUnixCloseProcess(0);
}

// Signals come at any time. The table is whole whenever their handler gets to
// look through it, and a look that it has put off is taken after the change.
TEST_F(process_table, signals_in_a_change)
{
	pid_t t_ended = StartScript("exit 7");
	WaitUntilEnded(t_ended);
	Add(OXTprocesses, m_a, t_ended);

	// (with this many it takes some time to change the table)
	const uindex_t kCount = 2000;
	int4 t_number = 1000;
	for (uindex_t i = 0; i < kCount; i++)
		OXTprocesses[Add(OXTprocesses, m_b, 0)].retcode = t_number++;

	KeepSignalHandler t_keep(SIGALRM);
	struct sigaction t_action;
	memset(&t_action, 0, sizeof(t_action));
	t_action.sa_handler = Tick;
	t_action.sa_flags = SA_RESTART;
	sigaction(SIGALRM, &t_action, nullptr);
	s_ticks = s_ticks_in_a_change = s_faults = 0;
	// The next signal is asked for here and not by the handler, where a slow
	// machine could have the next one before it gets back to the changes. Each
	// comes after another time, so that one comes in a change however long that
	// takes. (Some milliseconds in all; given up after 10 seconds)
	int t_asked_for = 0;
	time_t t_end = time(nullptr) + 10;
	while (s_ticks_in_a_change < 20 && time(nullptr) < t_end)
	{
		if (s_ticks == t_asked_for)
		{
			t_asked_for++;
			SetTimer(20 + t_asked_for % 50 * 20);
		}
		OXTprocesses[Add(OXTprocesses, m_b, 0)].retcode = t_number++;
		OXTprocesses.Remove(1 + t_number % 100);
	}
	signal(SIGALRM, SIG_IGN);
	SetTimer(0);

	EXPECT_EQ(s_faults, 0);
	EXPECT_GE(s_ticks_in_a_change, 20);
	EXPECT_EQ(OXTprocesses.GetCount(), kCount + 1);

	// (nothing else has looked for processes that have ended)
	EXPECT_EQ(OXTprocesses[0].pid, 0);
	EXPECT_EQ(OXTprocesses[0].retcode, 7);
}

#endif
