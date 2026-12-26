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

// OXT-Beyond: how the Linux and macOS engines start a program and talk to it
// (dskunxprocess.h).
//
// Nothing of the engine is used here, so this can be built by itself:
//   g++ -std=c++17 -DTARGET_PLATFORM_LINUX -iquote engine/src
//     -Ilibcpptest/googletest/googletest/include
//     -Ilibcpptest/googletest/googletest engine/test/test_unix_process.cpp
//     engine/src/dskunxprocess.cpp engine/src/processoutput.cpp
//     engine/src/sysunxpipe.cpp
//     libcpptest/googletest/googletest/src/gtest-all.cc
//     libcpptest/googletest/googletest/src/gtest_main.cc -lpthread

#include "gtest/gtest.h"

#if defined(__linux__) || defined(TARGET_PLATFORM_MACOS_X)

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>

#include <atomic>
#include <fstream>
#include <string>
#include <vector>

#include "dskunxprocess.h"
#include "unixthread.h"

namespace
{

typedef std::vector<std::string> Strings;

Strings Split(const std::string& p_line)
{
	std::vector<char> t_line(p_line.begin(), p_line.end());
	t_line.push_back('\0');

	char **t_arguments = nullptr;
	uint32_t t_count = 0;
	EXPECT_TRUE(MCUnixSplitCommandLine(t_line.data(), t_arguments, t_count));
	EXPECT_EQ(t_arguments[t_count], nullptr);

	Strings t_split(t_arguments, t_arguments + t_count);
	delete[] t_arguments;
	return t_split;
}

// Starts "/bin/sh -c <script>"
pid_t StartScript(const char *p_script, int p_input, int p_output)
{
	const char *t_arguments[] = { "/bin/sh", "-c", p_script, nullptr };
	MCUnixProgram t_program;
	t_program.path = t_arguments[0];
	t_program.arguments = (char *const *)t_arguments;
	t_program.input = p_input;
	t_program.output = p_output;
	return MCUnixStartProgram(t_program);
}

// The exit code, or minus the signal that ended it
int WaitFor(pid_t p_pid)
{
	int t_status = 0;
	while (waitpid(p_pid, &t_status, 0) == -1)
		if (errno != EINTR)
			return -1000;
	return WIFEXITED(t_status) ? WEXITSTATUS(t_status) : -WTERMSIG(t_status);
}

// The same, but 1000 when it goes on for 10 seconds (it is ended then)
int WaitAWhileFor(pid_t p_pid)
{
	for (int i = 0; i < 1000; i++)
	{
		int t_status = 0;
		if (waitpid(p_pid, &t_status, WNOHANG) == p_pid)
			return WIFEXITED(t_status) ? WEXITSTATUS(t_status) : -WTERMSIG(t_status);
		usleep(10000);
	}
	kill(p_pid, SIGKILL);
	WaitFor(p_pid);
	return 1000;
}

void ReadToEnd(int p_fd, MCUnixOutput& x_output)
{
	for (;;)
	{
		MCUnixOutput::Result t_result = x_output.Read(p_fd);
		ASSERT_NE(t_result, MCUnixOutput::kTooMuch);
		if (t_result == MCUnixOutput::kEnd)
			return;
		if (t_result == MCUnixOutput::kNothingYet)
		{
			struct pollfd t_poll = { p_fd, POLLIN, 0 };
			ASSERT_NE(poll(&t_poll, 1, 10000), 0) << "nothing for 10 seconds";
		}
	}
}

std::string BytesOf(const MCUnixOutput& p_output)
{
	return std::string(p_output.GetBytes(), p_output.GetLength());
}

// What the script writes. Its exit code is in r_code.
std::string OutputOf(const char *p_script, int& r_code)
{
	MCUnixPipe t_pipe;
	EXPECT_TRUE(t_pipe.Open());
	pid_t t_pid = StartScript(p_script, -1, t_pipe.GetWriteEnd());
	t_pipe.CloseWriteEnd();
	MCUnixSetNonBlocking(t_pipe.GetReadEnd());
	MCUnixOutput t_output;
	ReadToEnd(t_pipe.GetReadEnd(), t_output);
	r_code = WaitFor(t_pid);
	return BytesOf(t_output);
}

// Bytes of every kind, that are not the same all over again
std::string SomeBytes(size_t p_count)
{
	std::string t_bytes(p_count, '\0');
	uint32_t t_number = 1;
	for (size_t i = 0; i < p_count; i++)
	{
		t_number = t_number * 1103515245 + 12345;
		t_bytes[i] = (char)(t_number >> 16);
	}
	return t_bytes;
}

volatile sig_atomic_t s_signals = 0;

void CountSignal(int)
{
	s_signals = s_signals + 1;
}

// While there is one, p_signal is handled by p_handler. The signal is not blocked
// while it is handled: macOS would lose one that comes just then (unixthread.h).
class SignalHandler
{
public:
	SignalHandler(int p_signal, void (*p_handler)(int))
		: m_signal(p_signal)
	{
		struct sigaction t_action;
		memset(&t_action, 0, sizeof(t_action));
		t_action.sa_handler = p_handler;
		t_action.sa_flags = SA_NODEFER;
		sigaction(p_signal, &t_action, &m_before);
	}

	~SignalHandler(void)
	{
		sigaction(m_signal, &m_before, nullptr);
	}

private:
	int m_signal;
	struct sigaction m_before;
};

}

////////////////////////////////////////////////////////////////////////////////

TEST(unixprocess, arguments)
{
	EXPECT_EQ(Split("ls -l /tmp"), (Strings{"ls", "-l", "/tmp"}));
	EXPECT_EQ(Split("  ls\t-l\n/tmp\r\v\fx"), (Strings{"ls", "-l", "/tmp", "x"}));

	// Double quotes keep an argument together, but only from its start
	EXPECT_EQ(Split("\"/a b/c\" \"d e\""), (Strings{"/a b/c", "d e"}));
	EXPECT_EQ(Split("a \"\" b"), (Strings{"a", "", "b"}));
	EXPECT_EQ(Split("a x\"b c\""), (Strings{"a", "x\"b", "c\""}));
	EXPECT_EQ(Split("\"a\"b c"), (Strings{"a", "b", "c"}));
	EXPECT_EQ(Split("a \"b c"), (Strings{"a", "b c"}));

	// These are letters
	EXPECT_EQ(Split("'a b' c\\ d $e *"), (Strings{"'a", "b'", "c\\", "d", "$e", "*"}));
	// (these end in A0 and 85)
	EXPECT_EQ(Split("caf\xC3\xA0 \xC3\x85"), (Strings{"caf\xC3\xA0", "\xC3\x85"}));
}

// As it has always been: what a program gets for spaces at the end
TEST(unixprocess, argumentsWithSpacesAtTheEnd)
{
	EXPECT_EQ(Split(""), Strings());
	EXPECT_EQ(Split(" "), (Strings{""}));
	EXPECT_EQ(Split("a "), (Strings{"a"}));
	EXPECT_EQ(Split("a  "), (Strings{"a", ""}));
	EXPECT_EQ(Split("\"a\" "), (Strings{"a", ""}));
	EXPECT_EQ(Split("\""), (Strings{""}));
}

////////////////////////////////////////////////////////////////////////////////

TEST(unixprocess, pipeEnds)
{
	MCUnixPipe t_pipe;
	EXPECT_EQ(t_pipe.GetReadEnd(), -1);
	EXPECT_EQ(t_pipe.GetWriteEnd(), -1);

	ASSERT_TRUE(t_pipe.Open());
	int t_read_end = t_pipe.GetReadEnd();
	int t_write_end = t_pipe.GetWriteEnd();
	EXPECT_GE(t_read_end, 3);
	EXPECT_GE(t_write_end, 3);
	EXPECT_TRUE(fcntl(t_read_end, F_GETFD) & FD_CLOEXEC);
	EXPECT_TRUE(fcntl(t_write_end, F_GETFD) & FD_CLOEXEC);

	t_pipe.CloseReadEnd();
	EXPECT_EQ(fcntl(t_read_end, F_GETFD), -1);
	EXPECT_EQ(t_pipe.GetReadEnd(), -1);

	EXPECT_EQ(t_pipe.TakeWriteEnd(), t_write_end);
	EXPECT_EQ(t_pipe.GetWriteEnd(), -1);
	EXPECT_EQ(close(t_write_end), 0);
}

TEST(unixprocess, pipeIsClosedAtTheEnd)
{
	int t_read_end, t_taken;
	{
		MCUnixPipe t_pipe;
		ASSERT_TRUE(t_pipe.Open());
		t_read_end = t_pipe.GetReadEnd();
		t_taken = t_pipe.TakeWriteEnd();
	}
	EXPECT_EQ(fcntl(t_read_end, F_GETFD), -1);
	EXPECT_EQ(close(t_taken), 0);
}

// An engine can be started without an input or an output of its own
TEST(unixprocess, pipeWithoutInputOrOutput)
{
	pid_t t_pid = fork();
	if (t_pid == 0)
	{
		close(0);
		close(1);
		close(2);
		MCUnixPipe t_to_program, t_from_program;
		if (!t_to_program.Open() || !t_from_program.Open())
			_exit(1);
		if (t_to_program.GetReadEnd() < 3 || t_to_program.GetWriteEnd() < 3 ||
			t_from_program.GetReadEnd() < 3 || t_from_program.GetWriteEnd() < 3)
			_exit(2);

		pid_t t_program = StartScript("read x; echo \"got $x\"", t_to_program.GetReadEnd(), t_from_program.GetWriteEnd());
		t_to_program.CloseReadEnd();
		t_from_program.CloseWriteEnd();
		if (write(t_to_program.GetWriteEnd(), "it\n", 3) != 3)
			_exit(3);
		char t_got[16] = "";
		if (read(t_from_program.GetReadEnd(), t_got, 15) != 7 || strcmp(t_got, "got it\n") != 0)
			_exit(4);
		_exit(WaitFor(t_program) == 0 ? 0 : 5);
	}
	EXPECT_EQ(WaitAWhileFor(t_pid), 0);
}

////////////////////////////////////////////////////////////////////////////////

TEST(unixprocess, outputAndExitCode)
{
	int t_code;
	EXPECT_EQ(OutputOf("echo out; echo err >&2; exit 7", t_code), "out\nerr\n");
	EXPECT_EQ(t_code, 7);
	EXPECT_EQ(OutputOf("exit 0", t_code), "");
	EXPECT_EQ(t_code, 0);
}

TEST(unixprocess, programThatIsNotThere)
{
	const char *t_arguments[] = { "no-such-program-here", nullptr };
	MCUnixProgram t_program;
	t_program.path = t_arguments[0];
	t_program.arguments = (char *const *)t_arguments;

	pid_t t_pid = MCUnixStartProgram(t_program);
	ASSERT_GT(t_pid, 0);
	EXPECT_EQ(WaitFor(t_pid), 255);

	t_program.search_path = true;
	t_pid = MCUnixStartProgram(t_program);
	ASSERT_GT(t_pid, 0);
	EXPECT_EQ(WaitFor(t_pid), 255);

	t_program.path = nullptr;
	t_pid = MCUnixStartProgram(t_program);
	ASSERT_GT(t_pid, 0);
	EXPECT_EQ(WaitFor(t_pid), 255);
}

TEST(unixprocess, programInPath)
{
	const char *t_arguments[] = { "sh", "-c", "exit 4", nullptr };
	MCUnixProgram t_program;
	t_program.path = t_arguments[0];
	t_program.arguments = (char *const *)t_arguments;

	// "sh" is not in this folder
	EXPECT_EQ(WaitFor(MCUnixStartProgram(t_program)), 255);
	t_program.search_path = true;
	EXPECT_EQ(WaitFor(MCUnixStartProgram(t_program)), 4);
}

TEST(unixprocess, environment)
{
	const char *t_arguments[] = { "/bin/sh", "-c", "test \"$OXT_TEST_WORD\" = here", nullptr };
	const char *t_environment[] = { "OXT_TEST_WORD=here", nullptr };
	MCUnixProgram t_program;
	t_program.path = t_arguments[0];
	t_program.arguments = (char *const *)t_arguments;
	EXPECT_EQ(WaitFor(MCUnixStartProgram(t_program)), 1);

	t_program.environment = (char **)t_environment;
	EXPECT_EQ(WaitFor(MCUnixStartProgram(t_program)), 0);

	// This process keeps its own
	EXPECT_EQ(getenv("OXT_TEST_WORD"), nullptr);
}

TEST(unixprocess, noInputNoOutput)
{
	// "cat" can't read an input that is closed
	EXPECT_NE(WaitFor(StartScript("cat", -1, -1)), 0);

	MCUnixPipe t_input, t_output;
	ASSERT_TRUE(t_input.Open());
	ASSERT_TRUE(t_output.Open());
	pid_t t_pid = StartScript("cat", t_input.GetReadEnd(), t_output.GetWriteEnd());
	t_input.CloseWriteEnd();
	EXPECT_EQ(WaitAWhileFor(t_pid), 0);

	EXPECT_NE(WaitFor(StartScript("echo x", -1, -1)), 0);
}

// The program's own pipe is closed for it when the engine closes its end,
// whatever else was started meanwhile
TEST(unixprocess, pipesAreNotInherited)
{
	MCUnixPipe t_input;
	ASSERT_TRUE(t_input.Open());
	pid_t t_reader = StartScript("cat >/dev/null; exit 6", t_input.GetReadEnd(), -1);
	t_input.CloseReadEnd();
	pid_t t_other = StartScript("exec sleep 60", -1, -1);
	// (so that it has been run)
	usleep(200000);

	t_input.CloseWriteEnd();
	EXPECT_EQ(WaitAWhileFor(t_reader), 6);

	kill(t_other, SIGTERM);
	EXPECT_EQ(WaitAWhileFor(t_other), -SIGTERM);
}

////////////////////////////////////////////////////////////////////////////////

// A signal that is sent at once gets to the program: neither lost nor handled
// as this process handles it
TEST(unixprocess, signalAtOnce)
{
	SignalHandler t_handler(SIGTERM, CountSignal);
	for (int i = 0; i < 50; i++)
	{
		pid_t t_pid = StartScript("exec sleep 60", -1, -1);
		ASSERT_GT(t_pid, 0);
		ASSERT_EQ(kill(t_pid, SIGTERM), 0);
		ASSERT_EQ(WaitAWhileFor(t_pid), -SIGTERM) << "start " << i;
	}
}

TEST(unixprocess, signalsAfterwards)
{
	SignalHandler t_handler(SIGUSR1, CountSignal);
	SignalHandler t_ignored(SIGUSR2, SIG_IGN);
	// (nohup ignores the one for what it starts, and a shell the other for what it
	// starts in the background)
	SignalHandler t_hangup(SIGHUP, SIG_DFL);
	SignalHandler t_interrupt(SIGINT, SIG_DFL);
	sigset_t t_before, t_after;
	pthread_sigmask(SIG_SETMASK, nullptr, &t_before);

	// Handled here: what the program does with it is its own matter
	EXPECT_EQ(WaitFor(StartScript("kill -USR1 $$; exit 5", -1, -1)), -SIGUSR1);
	// Nor does the program begin with any of the others blocked
	EXPECT_EQ(WaitFor(StartScript("kill -TERM $$; exit 5", -1, -1)), -SIGTERM);
	EXPECT_EQ(WaitFor(StartScript("kill -HUP $$; exit 5", -1, -1)), -SIGHUP);
	EXPECT_EQ(WaitFor(StartScript("kill -INT $$; exit 5", -1, -1)), -SIGINT);
	EXPECT_EQ(WaitFor(StartScript("kill -ALRM $$; exit 5", -1, -1)), -SIGALRM);
#if defined(__linux__)
	// It has the same blocked as this process. (No shell here: that would change
	// it.)
	std::string t_blocked_here;
	std::ifstream t_status("/proc/self/status");
	while (t_blocked_here.compare(0, 7, "SigBlk:") != 0 && std::getline(t_status, t_blocked_here))
		;
	const char *t_arguments[] = { "grep", "SigBlk:", "/proc/self/status", nullptr };
	MCUnixProgram t_program;
	t_program.path = t_arguments[0];
	t_program.search_path = true;
	t_program.arguments = (char *const *)t_arguments;
	MCUnixPipe t_pipe;
	pid_t t_pid = -1;
	ASSERT_TRUE(MCUnixStartProgramWithPipes(t_program, nullptr, &t_pipe, t_pid));
	MCUnixOutput t_output;
	ReadToEnd(t_pipe.GetReadEnd(), t_output);
	EXPECT_EQ(WaitFor(t_pid), 0);
	EXPECT_EQ(BytesOf(t_output), t_blocked_here + "\n");
#endif
	// Ignored here: then the program ignores it too
	EXPECT_EQ(WaitFor(StartScript("kill -USR2 $$; exit 5", -1, -1)), 5);

	// Here nothing has changed
	s_signals = 0;
	raise(SIGUSR1);
	EXPECT_EQ(s_signals, 1);
	pthread_sigmask(SIG_SETMASK, nullptr, &t_after);
	for (int i = 1; i < 32; i++)
		EXPECT_EQ(sigismember(&t_after, i), sigismember(&t_before, i)) << "signal " << i;
}

namespace
{

// Sends SIGUSR1 to this process again and again, each time when the last one was
// handled, on a thread of its own that takes none
struct Sender
{
	std::atomic<bool> stop;
	int lost;
};

void *Send(void *x_sender)
{
	Sender *t_sender = static_cast<Sender *>(x_sender);
	sigset_t t_signals;
	sigfillset(&t_signals);
	pthread_sigmask(SIG_BLOCK, &t_signals, nullptr);
	while (!t_sender->stop)
	{
		int t_before = s_signals;
		kill(getpid(), SIGUSR1);
		int t_waited = 0;
		while (s_signals == t_before && t_waited < 1000)
		{
			usleep(t_waited == 0 ? 20 : 1000);
			t_waited++;
		}
		if (t_waited == 1000)
			t_sender->lost++;
	}
	return nullptr;
}

}

// No signal is lost that comes while a program is started
TEST(unixprocess, signalsMeanwhile)
{
	SignalHandler t_handler(SIGUSR1, CountSignal);
	s_signals = 0;
	Sender t_sender;
	t_sender.stop = false;
	t_sender.lost = 0;
	pthread_t t_thread;
	ASSERT_EQ(pthread_create(&t_thread, nullptr, Send, &t_sender), 0);
	for (int i = 0; i < 300 && t_sender.lost == 0; i++)
		EXPECT_EQ(WaitFor(StartScript("exit 5", -1, -1)), 5);
	t_sender.stop = true;
	pthread_join(t_thread, nullptr);
	EXPECT_EQ(t_sender.lost, 0);
	EXPECT_GT(s_signals, 0);
}

// The end of a program is told, also when it comes while others are started
TEST(unixprocess, endMeanwhile)
{
	SignalHandler t_handler(SIGCHLD, CountSignal);
	for (int i = 0; i < 50; i++)
	{
		s_signals = 0;
		pid_t t_short = StartScript("exit 5", -1, -1);
		std::vector<pid_t> t_long;
		for (int j = 0; j < 10; j++)
			t_long.push_back(StartScript("exec sleep 60", -1, -1));
		for (int j = 0; j < 1000 && s_signals == 0; j++)
			usleep(1000);
		EXPECT_GT(s_signals, 0) << i;
		EXPECT_EQ(WaitFor(t_short), 5);
		for (pid_t t_pid : t_long)
		{
			kill(t_pid, SIGKILL);
			EXPECT_EQ(WaitFor(t_pid), -SIGKILL);
		}
		// (The signal of the last one can come just after it was waited for)
		usleep(1000);
	}
}

namespace
{

struct StartedThread
{
	sigset_t blocked;
	int runs;
};

void *RunThread(void *x_thread)
{
	StartedThread *t_thread = static_cast<StartedThread *>(x_thread);
	pthread_sigmask(SIG_SETMASK, nullptr, &t_thread->blocked);
	t_thread->runs++;
	return nullptr;
}

}

// A thread of the engine's own takes no signals but those of a fault in it, and
// the one that starts it takes what it did before
TEST(unixthread, signals)
{
	sigset_t t_usual, t_before, t_after;
	sigemptyset(&t_usual);
	sigaddset(&t_usual, SIGUSR2);
	pthread_sigmask(SIG_SETMASK, &t_usual, &t_before);

	StartedThread t_context;
	t_context.runs = 0;
	pthread_t t_thread;
	ASSERT_TRUE(MCUnixStartThread(RunThread, &t_context, t_thread));
	pthread_join(t_thread, nullptr);
	pthread_sigmask(SIG_SETMASK, &t_before, &t_after);

	EXPECT_EQ(t_context.runs, 1);
	const int kBlocked[] = {SIGHUP, SIGINT, SIGQUIT, SIGALRM, SIGTERM, SIGCHLD, SIGPIPE, SIGIO, SIGUSR1, SIGUSR2};
	for (int t_signal : kBlocked)
		EXPECT_EQ(sigismember(&t_context.blocked, t_signal), 1) << t_signal;
	const int kTaken[] = {SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT, SIGTRAP, SIGSYS};
	for (int t_signal : kTaken)
		EXPECT_EQ(sigismember(&t_context.blocked, t_signal), 0) << t_signal;
	for (int t_signal : kBlocked)
		EXPECT_EQ(sigismember(&t_after, t_signal), t_signal == SIGUSR2 ? 1 : 0) << t_signal;
}

// ...nor is a signal lost that comes while it is started
TEST(unixthread, signalsMeanwhile)
{
	SignalHandler t_handler(SIGUSR1, CountSignal);
	s_signals = 0;
	Sender t_sender;
	t_sender.stop = false;
	t_sender.lost = 0;
	pthread_t t_sending;
	ASSERT_EQ(pthread_create(&t_sending, nullptr, Send, &t_sender), 0);
	StartedThread t_context;
	t_context.runs = 0;
	for (int i = 1; i <= 2000 && t_sender.lost == 0; i++)
	{
		pthread_t t_thread;
		ASSERT_TRUE(MCUnixStartThread(RunThread, &t_context, t_thread));
		pthread_join(t_thread, nullptr);
		ASSERT_EQ(t_context.runs, i);
	}
	t_sender.stop = true;
	pthread_join(t_sending, nullptr);
	EXPECT_EQ(t_sender.lost, 0);
	EXPECT_GT(s_signals, 0);
}

////////////////////////////////////////////////////////////////////////////////

// What is written comes back while it is written: more than either pipe holds
TEST(unixprocess, writeAndRead)
{
	std::string t_bytes = SomeBytes(3000000);
	MCUnixPipe t_input, t_from_program;
	ASSERT_TRUE(t_input.Open());
	ASSERT_TRUE(t_from_program.Open());
	pid_t t_pid = StartScript("cat", t_input.GetReadEnd(), t_from_program.GetWriteEnd());
	t_input.CloseReadEnd();
	t_from_program.CloseWriteEnd();

	MCUnixOutput t_output;
	EXPECT_TRUE(MCUnixWriteAll(t_input.GetWriteEnd(), t_bytes.data(), t_bytes.size(), t_from_program.GetReadEnd(), t_output));
	t_input.CloseWriteEnd();
	ReadToEnd(t_from_program.GetReadEnd(), t_output);
	EXPECT_EQ(WaitFor(t_pid), 0);
	EXPECT_TRUE(BytesOf(t_output) == t_bytes);

	size_t t_length = 0;
	char *t_taken = t_output.Take(t_length);
	ASSERT_NE(t_taken, nullptr);
	EXPECT_TRUE(std::string(t_taken, t_length) == t_bytes);
	free(t_taken);
	EXPECT_EQ(t_output.GetLength(), (size_t)0);
}

// Nothing is lost when signals keep coming (the engine has a timer)
TEST(unixprocess, writeAndReadWithSignals)
{
	SignalHandler t_handler(SIGALRM, CountSignal);
	s_signals = 0;
	struct itimerval t_timer = { { 0, 500 }, { 0, 500 } };
	struct itimerval t_before;
	ASSERT_EQ(setitimer(ITIMER_REAL, &t_timer, &t_before), 0);

	std::string t_bytes = SomeBytes(20000000);
	MCUnixPipe t_input, t_from_program;
	ASSERT_TRUE(t_input.Open());
	ASSERT_TRUE(t_from_program.Open());
	pid_t t_pid = StartScript("cat", t_input.GetReadEnd(), t_from_program.GetWriteEnd());
	t_input.CloseReadEnd();
	t_from_program.CloseWriteEnd();

	MCUnixOutput t_output;
	EXPECT_TRUE(MCUnixWriteAll(t_input.GetWriteEnd(), t_bytes.data(), t_bytes.size(), t_from_program.GetReadEnd(), t_output));
	setitimer(ITIMER_REAL, &t_before, nullptr);
	t_input.CloseWriteEnd();
	ReadToEnd(t_from_program.GetReadEnd(), t_output);
	EXPECT_EQ(WaitFor(t_pid), 0);
	EXPECT_TRUE(BytesOf(t_output) == t_bytes);
	EXPECT_GT(s_signals, 0);
}

// A program need not read its input
TEST(unixprocess, writeToProgramThatEnds)
{
	SignalHandler t_ignored(SIGPIPE, SIG_IGN);
	std::string t_bytes = SomeBytes(1000000);
	MCUnixPipe t_input, t_from_program;
	ASSERT_TRUE(t_input.Open());
	ASSERT_TRUE(t_from_program.Open());
	pid_t t_pid = StartScript("echo done; exit 3", t_input.GetReadEnd(), t_from_program.GetWriteEnd());
	t_input.CloseReadEnd();
	t_from_program.CloseWriteEnd();

	MCUnixOutput t_output;
	EXPECT_TRUE(MCUnixWriteAll(t_input.GetWriteEnd(), t_bytes.data(), t_bytes.size(), t_from_program.GetReadEnd(), t_output));
	ReadToEnd(t_from_program.GetReadEnd(), t_output);
	EXPECT_EQ(WaitFor(t_pid), 3);
	EXPECT_EQ(BytesOf(t_output), "done\n");
}

// Nor need it write until its input is read
TEST(unixprocess, writeToProgramWithoutOutput)
{
	std::string t_bytes = SomeBytes(1000000);
	MCUnixPipe t_input, t_from_program;
	ASSERT_TRUE(t_input.Open());
	ASSERT_TRUE(t_from_program.Open());
	pid_t t_pid = StartScript("exec >&- 2>&-; test $(wc -c) -eq 1000000", t_input.GetReadEnd(), t_from_program.GetWriteEnd());
	t_input.CloseReadEnd();
	t_from_program.CloseWriteEnd();

	MCUnixOutput t_output;
	EXPECT_TRUE(MCUnixWriteAll(t_input.GetWriteEnd(), t_bytes.data(), t_bytes.size(), t_from_program.GetReadEnd(), t_output));
	t_input.CloseWriteEnd();
	EXPECT_EQ(WaitAWhileFor(t_pid), 0);
	EXPECT_EQ(t_output.GetLength(), (size_t)0);
}

TEST(unixprocess, noOutput)
{
	MCUnixPipe t_pipe;
	ASSERT_TRUE(t_pipe.Open());
	ASSERT_TRUE(MCUnixSetNonBlocking(t_pipe.GetReadEnd()));

	MCUnixOutput t_output;
	EXPECT_EQ(t_output.Read(t_pipe.GetReadEnd()), MCUnixOutput::kNothingYet);
	t_pipe.CloseWriteEnd();
	EXPECT_EQ(t_output.Read(t_pipe.GetReadEnd()), MCUnixOutput::kEnd);

	// There are bytes to own all the same
	size_t t_length = 1;
	char *t_taken = t_output.Take(t_length);
	EXPECT_NE(t_taken, nullptr);
	EXPECT_EQ(t_length, (size_t)0);
	free(t_taken);
}

#endif
