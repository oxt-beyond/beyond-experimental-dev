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

// OXT-Beyond: the thread that waits for the engine's sockets on Linux, macOS and
// Android (sysunxsocketwatch.h).

#include "gtest/gtest.h"

#include "prefix.h"

#if defined(__linux__) || defined(_MACOSX)

#include "socket_events.h"
#include "sysunxsocketwatch.h"
#include "unixthread.h"

#include <arpa/inet.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <unistd.h>

#include <atomic>
#include <string>
#include <vector>

namespace
{

// How often the thread said that it found something
std::atomic<int> s_told(0);

// ...and could not say it, as there was nobody to tell it to
std::atomic<int> s_not_told(0);

bool Tell(void)
{
	if (s_not_told < 0)
	{
		s_not_told++;
		return false;
	}
	s_told++;
	return true;
}

const uint32_t kRead = kOXTSocketEventRead;
const uint32_t kWrite = kOXTSocketEventWrite;
const uint32_t kException = kOXTSocketEventException;

class socket_watcher : public ::testing::Test
{
protected:
	socket_watcher(void) : m_watcher(Tell) {}

	void SetUp() override
	{
		ASSERT_TRUE(OXTInitialize());
		s_told = 0;
	}

	void TearDown() override
	{
		m_watcher.Stop();
		for (size_t i = 0; i < m_open.size(); i++)
			close(m_open[i]);
		OXTFinalize();
	}

	// Two ends of a connection through the network, as the engine's are
	void Connect(int (&r_ends)[2])
	{
		int t_listener = Socket(SOCK_STREAM);
		struct sockaddr_in t_address = Bind(t_listener);
		ASSERT_EQ(listen(t_listener, 1), 0);
		r_ends[0] = Socket(SOCK_STREAM);
		ASSERT_EQ(connect(r_ends[0], (struct sockaddr *)&t_address, sizeof(t_address)), 0);
		r_ends[1] = accept(t_listener, nullptr, nullptr);
		ASSERT_GE(r_ends[1], 0);
		m_open.push_back(r_ends[1]);
		Close(t_listener);
	}

	int Socket(int p_type)
	{
		int t_socket = socket(AF_INET, p_type, 0);
		EXPECT_GE(t_socket, 0);
		m_open.push_back(t_socket);
		return t_socket;
	}

	// To a port that nobody uses
	static struct sockaddr_in Bind(int p_socket)
	{
		struct sockaddr_in t_address;
		memset(&t_address, 0, sizeof(t_address));
		t_address.sin_family = AF_INET;
		t_address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		EXPECT_EQ(bind(p_socket, (struct sockaddr *)&t_address, sizeof(t_address)), 0);
		socklen_t t_length = sizeof(t_address);
		EXPECT_EQ(getsockname(p_socket, (struct sockaddr *)&t_address, &t_length), 0);
		return t_address;
	}

	void Close(int p_socket)
	{
		for (size_t i = 0; i < m_open.size(); i++)
			if (m_open[i] == p_socket)
			{
				m_open.erase(m_open.begin() + i);
				close(p_socket);
				return;
			}
		FAIL();
	}

	void Watch(std::vector<OXTWatchedSocket> p_sockets)
	{
		ASSERT_TRUE(m_watcher.Watch(p_sockets.data(), p_sockets.size()));
	}

	// What is found within five seconds, as "number:events number:events", or
	// "nothing" after p_milliseconds. The watcher then looks again.
	std::string Found(int p_milliseconds = 5000)
	{
		std::string t_found = Taken(p_milliseconds);
		m_watcher.LookAgain();
		return t_found;
	}

	std::string Taken(int p_milliseconds = 5000)
	{
		for (int i = 0; s_told == 0; i++)
		{
			if (i == p_milliseconds)
				return "nothing";
			usleep(1000);
		}
		EXPECT_EQ(s_told, 1);
		s_told = 0;

		OXTAutoArray<OXTWatchedSocket> t_found;
		m_watcher.TakeFound(t_found);
		std::string t_text;
		for (uindex_t i = 0; i < t_found.Size(); i++)
		{
			if (i > 0)
				t_text += ' ';
			t_text += std::to_string(t_found[i].number) + ":";
			if (t_found[i].events & kRead)
				t_text += "read";
			if (t_found[i].events & kWrite)
				t_text += "write";
			if (t_found[i].events & kException)
				t_text += "exception";
		}
		return t_text;
	}

	static void Write(int p_socket, const char *p_bytes)
	{
		EXPECT_EQ(write(p_socket, p_bytes, strlen(p_bytes)), (ssize_t)strlen(p_bytes));
	}

	static std::string Read(int p_socket)
	{
		char t_bytes[100];
		ssize_t t_count = read(p_socket, t_bytes, sizeof(t_bytes));
		return t_count < 0 ? "error" : std::string(t_bytes, t_count);
	}

	// The processor time that this program has used, in milliseconds
	static double ProcessorTime(void)
	{
		struct rusage t_usage;
		getrusage(RUSAGE_SELF, &t_usage);
		return (t_usage.ru_utime.tv_sec + t_usage.ru_stime.tv_sec) * 1000.0
			+ (t_usage.ru_utime.tv_usec + t_usage.ru_stime.tv_usec) / 1000.0;
	}

	static double Time(void)
	{
		struct timeval t_time;
		gettimeofday(&t_time, nullptr);
		return t_time.tv_sec * 1000.0 + t_time.tv_usec / 1000.0;
	}

	// How much of a processor this program uses, from the time when this is made: all of one for a
	// thread that looks again and again. (A number of milliseconds is soon reached on a busy computer,
	// where each of the many short waits of Taken takes longer.)
	class Use
	{
	public:
		Use(void) : m_time(Time()), m_processor_time(ProcessorTime()) {}
		double Get(void) { return (ProcessorTime() - m_processor_time) / (Time() - m_time); }

	private:
		double m_time, m_processor_time;
	};

	OXTSocketWatcher m_watcher;
	std::vector<int> m_open;
};

} // namespace

////////////////////////////////////////////////////////////////////////////////

TEST_F(socket_watcher, finds_what_can_be_read)
{
	int t_a[2], t_b[2];
	Connect(t_a);
	Connect(t_b);
	Watch({{11, t_a[0], kRead | kException}, {12, t_b[0], kRead | kException}});
	EXPECT_EQ(Found(50), "nothing");

	Write(t_b[1], "hello");
	EXPECT_EQ(Found(), "12:read");
	// (it is there until it is read)
	EXPECT_EQ(Found(), "12:read");
	EXPECT_EQ(Taken(), "12:read");
	EXPECT_EQ(Read(t_b[0]), "hello");
	m_watcher.LookAgain();
	EXPECT_EQ(Found(50), "nothing");

	Write(t_a[1], "one");
	Write(t_b[1], "two");
	std::string t_found = Taken();
	// (it can have been quick enough to find the first one alone)
	EXPECT_TRUE(t_found == "11:read 12:read" || t_found == "11:read") << t_found;
}

// Nobody is told of the same thing twice
TEST_F(socket_watcher, waits_until_what_it_found_was_dealt_with)
{
	int t_a[2], t_b[2];
	Connect(t_a);
	Connect(t_b);
	Watch({{1, t_a[0], kRead}, {2, t_b[0], kRead}});
	Write(t_a[1], "hello");
	EXPECT_EQ(Taken(), "1:read");
	EXPECT_EQ(Taken(50), "nothing");
	Write(t_b[1], "hello");
	EXPECT_EQ(Taken(50), "nothing");
	// (a new list changes nothing about it)
	Watch({{2, t_b[0], kRead}});
	EXPECT_EQ(Taken(50), "nothing");
	m_watcher.LookAgain();
	EXPECT_EQ(Taken(), "2:read");
}

// There can be no memory to tell the engine. It is told a moment later, and the
// thread does not wait for an engine that knows nothing of it.
TEST_F(socket_watcher, says_it_again_when_nobody_could_be_told)
{
	int t_a[2];
	Connect(t_a);
	s_not_told = -3;
	Watch({{1, t_a[0], kRead}});
	Write(t_a[1], "hello");
	EXPECT_EQ(Taken(), "1:read");
	EXPECT_EQ(s_not_told, 0);
	EXPECT_EQ(Read(t_a[0]), "hello");
	m_watcher.LookAgain();
	EXPECT_EQ(Found(50), "nothing");

	// (and it can be stopped meanwhile)
	s_not_told = -1000000;
	Write(t_a[1], "hello");
	while (s_not_told == -1000000)
		usleep(1000);
	m_watcher.Stop();
	EXPECT_LT(s_not_told, 0);
	s_not_told = 0;
	EXPECT_EQ(s_told, 0);
}

// What was found is there for the engine even when it changes the list before it
// asks for it. The engine knows which sockets are gone.
TEST_F(socket_watcher, keeps_what_it_found)
{
	int t_a[2], t_b[2];
	Connect(t_a);
	Connect(t_b);
	Watch({{1, t_a[0], kRead}});
	Write(t_a[1], "hello");
	while (s_told == 0)
		usleep(1000);
	Watch({{2, t_b[0], kRead}});
	EXPECT_EQ(Found(), "1:read");
	EXPECT_EQ(Found(50), "nothing");
}

TEST_F(socket_watcher, finds_what_can_be_written)
{
	int t_ends[2];
	Connect(t_ends);
	Watch({{7, t_ends[0], kRead}});
	EXPECT_EQ(Found(50), "nothing");
	Watch({{7, t_ends[0], kRead | kWrite}});
	EXPECT_EQ(Found(), "7:write");
	Write(t_ends[1], "hello");
	usleep(50000);
	Taken();
	m_watcher.LookAgain();
	EXPECT_EQ(Taken(), "7:readwrite");
}

// Until it takes more
TEST_F(socket_watcher, waits_for_a_full_socket)
{
	int t_ends[2];
	Connect(t_ends);
	ASSERT_TRUE(OXTUnixSetNonBlocking(t_ends[0]) && OXTUnixSetNonBlocking(t_ends[1]));
	std::vector<char> t_much(1 << 20, 'x');
	size_t t_written = 0;
	// (the system can move some of it on meanwhile)
	for (int i = 0; i < 20; i++)
	{
		ssize_t t_count;
		while ((t_count = write(t_ends[0], t_much.data(), t_much.size())) > 0)
			t_written += t_count;
		usleep(5000);
	}
	Watch({{7, t_ends[0], kWrite}});
	EXPECT_EQ(Found(100), "nothing");
	while (t_written > 0)
	{
		ssize_t t_count = read(t_ends[1], t_much.data(), t_much.size());
		if (t_count > 0)
			t_written -= t_count;
		else
			usleep(1000);
	}
	EXPECT_EQ(Found(), "7:write");
}

TEST_F(socket_watcher, finds_a_connection_to_accept)
{
	int t_listener = Socket(SOCK_STREAM);
	struct sockaddr_in t_address = Bind(t_listener);
	ASSERT_EQ(listen(t_listener, 5), 0);
	Watch({{1, t_listener, kRead | kException}});
	EXPECT_EQ(Found(50), "nothing");
	int t_client = Socket(SOCK_STREAM);
	ASSERT_EQ(connect(t_client, (struct sockaddr *)&t_address, sizeof(t_address)), 0);
	EXPECT_EQ(Found(), "1:read");
}

TEST_F(socket_watcher, finds_a_connection_that_was_made)
{
	int t_listener = Socket(SOCK_STREAM);
	struct sockaddr_in t_address = Bind(t_listener);
	ASSERT_EQ(listen(t_listener, 5), 0);
	int t_client = Socket(SOCK_STREAM);
	ASSERT_TRUE(OXTUnixSetNonBlocking(t_client));
	int t_result = connect(t_client, (struct sockaddr *)&t_address, sizeof(t_address));
	ASSERT_TRUE(t_result == 0 || errno == EINPROGRESS);
	Watch({{1, t_client, kWrite | kException}});
	EXPECT_EQ(Found(), "1:write");
}

// (To a port that nobody listens on. The engine's write then finds out what it is.)
TEST_F(socket_watcher, finds_a_connection_that_was_refused)
{
	int t_unused = Socket(SOCK_STREAM);
	struct sockaddr_in t_address = Bind(t_unused);
	int t_client = Socket(SOCK_STREAM);
	Bind(t_client);
	// (As long as somebody has the port, macOS refuses nothing: it does not
	// answer. The client has a port of its own by now. Else it could get this
	// one, and connect to itself.)
	Close(t_unused);
	ASSERT_TRUE(OXTUnixSetNonBlocking(t_client));
	int t_result = connect(t_client, (struct sockaddr *)&t_address, sizeof(t_address));
	ASSERT_TRUE(t_result == -1 && (errno == EINPROGRESS || errno == ECONNREFUSED));
	Watch({{1, t_client, kWrite | kException}});
	EXPECT_EQ(Found(), "1:write");
}

// The end of a connection can be read, and is nothing out of the ordinary
TEST_F(socket_watcher, finds_the_end_of_a_connection)
{
	int t_ends[2];
	Connect(t_ends);
	Watch({{1, t_ends[0], kRead | kException}});
	Close(t_ends[1]);
	EXPECT_EQ(Taken(), "1:read");
	EXPECT_EQ(Read(t_ends[0]), "");
}

TEST_F(socket_watcher, finds_a_connection_that_was_cut)
{
	int t_ends[2];
	Connect(t_ends);
	Watch({{1, t_ends[0], kRead | kException}});
	struct linger t_linger = {1, 0};
	ASSERT_EQ(setsockopt(t_ends[1], SOL_SOCKET, SO_LINGER, &t_linger, sizeof(t_linger)), 0);
	Close(t_ends[1]);
	EXPECT_EQ(Taken(), "1:read");
	EXPECT_EQ(Read(t_ends[0]), "error");
}

TEST_F(socket_watcher, finds_urgent_data)
{
	int t_ends[2];
	Connect(t_ends);
	Watch({{1, t_ends[0], kException}});
	Write(t_ends[1], "ordinary");
	EXPECT_EQ(Found(50), "nothing");
	EXPECT_EQ(send(t_ends[1], "!", 1, MSG_OOB), 1);
	EXPECT_EQ(Found(), "1:exception");
}

////////////////////////////////////////////////////////////////////////////////

// The next socket gets the descriptor of the one that was closed. What is found
// is of the one that has the number.
TEST_F(socket_watcher, descriptor_used_again)
{
	int t_first[2];
	Connect(t_first);
	Watch({{1, t_first[0], kRead | kException}});
	usleep(20000);

	for (int i = 2; i < 200; i++)
	{
		int t_descriptor = t_first[0];
		Close(t_first[0]);
		Close(t_first[1]);
		Watch({});
		Connect(t_first);
		if (t_first[0] != t_descriptor && t_first[1] == t_descriptor)
			std::swap(t_first[0], t_first[1]);
		Watch({{(uint64_t)i, t_first[0], kRead | kException}});
	}
	// (the thread can have found the close of one before, and tells of that one)
	std::string t_found;
	while ((t_found = Found(50)) != "nothing")
		EXPECT_NE(t_found.substr(0, 4), "199:");
	Write(t_first[1], "hello");
	EXPECT_EQ(Found(), "199:read");
}

// The engine closes a descriptor before it says so. Until then there is nothing to
// tell, and nothing to do.
TEST_F(socket_watcher, closed_descriptor)
{
	int t_a[2], t_b[2];
	Connect(t_a);
	Connect(t_b);
	Watch({{1, t_a[0], kRead | kWrite | kException}, {2, t_b[0], kRead}});
	EXPECT_EQ(Taken(), "1:write");
	Close(t_a[0]);
	m_watcher.LookAgain();
	EXPECT_EQ(Found(50), "nothing");
	Use t_use;
	EXPECT_EQ(Found(300), "nothing");
	EXPECT_LT(t_use.Get(), 0.5);
	Write(t_b[1], "hello");
	EXPECT_EQ(Found(), "2:read");
}

// The other end hears of the close at once, though the thread was waiting for the
// socket (on Linux the connection is kept until it no longer is)
TEST_F(socket_watcher, closed_while_it_is_watched)
{
	int t_ends[2];
	Connect(t_ends);
	Watch({{1, t_ends[0], kRead | kException}});
	usleep(20000);
	ASSERT_TRUE(OXTUnixSetNonBlocking(t_ends[1]));
	EXPECT_EQ(Read(t_ends[1]), "error");
	Close(t_ends[0]);
	Watch({});
	int i = 0;
	while (Read(t_ends[1]) != "" && i++ < 5000)
		usleep(1000);
	EXPECT_LT(i, 5000);
	EXPECT_EQ(Found(0), "nothing");
}

// (The engine may change the list any number of times while it runs a script)
TEST_F(socket_watcher, many_changes_do_not_wait)
{
	int t_a[2], t_b[2];
	Connect(t_a);
	Connect(t_b);
	Watch({{1, t_a[0], kRead}});
	Write(t_a[1], "hello");
	while (s_told == 0)
		usleep(1000);

	double t_before = Time();
	for (int i = 0; i < 200000; i++)
		if (i % 2 == 0)
			Watch({{2, t_b[0], kRead}});
		else
			Watch({{2, t_b[0], kRead | kException}});
	EXPECT_LT(Time() - t_before, 5000);

	EXPECT_EQ(Found(), "1:read");
	Write(t_b[1], "hello");
	EXPECT_EQ(Found(), "2:read");
}

// select()'s own sets have room for those up to 1,023
TEST_F(socket_watcher, large_descriptors)
{
	struct rlimit t_limit;
	ASSERT_EQ(getrlimit(RLIMIT_NOFILE, &t_limit), 0);
	struct rlimit t_larger = t_limit;
	if (t_larger.rlim_cur != RLIM_INFINITY && t_larger.rlim_cur < 4000)
	{
		t_larger.rlim_cur = 4000;
		ASSERT_EQ(setrlimit(RLIMIT_NOFILE, &t_larger), 0) << strerror(errno);
	}

	int t_ends[2];
	Connect(t_ends);
	int t_high[3];
	int t_from[3] = {1023, 1500, 3500};
	std::vector<OXTWatchedSocket> t_sockets;
	for (int i = 0; i < 3; i++)
	{
		t_high[i] = fcntl(t_ends[0], F_DUPFD, t_from[i]);
		ASSERT_GE(t_high[i], t_from[i]) << strerror(errno);
		m_open.push_back(t_high[i]);
		t_sockets.push_back({(uint64_t)i + 1, t_high[i], kRead | (i == 1 ? kWrite : 0) | kException});
	}
	Watch(t_sockets);
	EXPECT_EQ(Taken(), "2:write");
	Write(t_ends[1], "hello");
	usleep(20000);
	m_watcher.LookAgain();
	EXPECT_EQ(Taken(), "1:read 2:readwrite 3:read");

	m_watcher.Stop();
	setrlimit(RLIMIT_NOFILE, &t_limit);
}

////////////////////////////////////////////////////////////////////////////////

TEST_F(socket_watcher, stop)
{
	// (that never ran)
	m_watcher.Stop();

	int t_ends[2];
	Connect(t_ends);
	Watch({{1, t_ends[0], kRead}});
	m_watcher.Stop();
	m_watcher.Stop();
	Write(t_ends[1], "hello");
	EXPECT_EQ(Taken(50), "nothing");

	// Another one starts, and with something that nobody asked for it ends too
	Watch({{2, t_ends[0], kRead}});
	while (s_told == 0)
		usleep(1000);
	m_watcher.Stop();
	EXPECT_EQ(Taken(), "");
	m_watcher.LookAgain();

	// What the first ones found is forgotten
	Watch({});
	EXPECT_EQ(Taken(50), "nothing");
	Watch({{3, t_ends[0], kRead}});
	EXPECT_EQ(Found(), "3:read");
}

TEST_F(socket_watcher, waits_without_a_processor)
{
	int t_ends[2];
	Connect(t_ends);
	Watch({{1, t_ends[0], kRead | kException}});
	EXPECT_EQ(Found(50), "nothing");
	Use t_use;
	EXPECT_EQ(Found(300), "nothing");
	EXPECT_LT(t_use.Get(), 0.5);
}

namespace
{

volatile sig_atomic_t s_signals = 0;
volatile sig_atomic_t s_signals_elsewhere = 0;
volatile sig_atomic_t s_signals_of_others = 0;
pthread_t s_main;

#if defined(__linux__)

// The threads that were there before the watcher's. A library of the system can
// keep one that takes signals: a newer Pango does, once a text was laid
// out, and the tests before these can have done that.
std::vector<pid_t> s_others;

void FindOtherThreads(void)
{
	s_others.clear();
	DIR *t_threads = opendir("/proc/self/task");
	ASSERT_NE(t_threads, nullptr);
	while (struct dirent *t_thread = readdir(t_threads))
	{
		pid_t t_id = (pid_t)atoi(t_thread->d_name);
		if (t_id > 0 && t_id != getpid())
			s_others.push_back(t_id);
	}
	closedir(t_threads);
}

bool IsOtherThread(void)
{
	pid_t t_id = (pid_t)syscall(SYS_gettid);
	for (size_t i = 0; i < s_others.size(); i++)
		if (s_others[i] == t_id)
			return true;
	return false;
}

#else

// (The main thread of macOS never blocks a signal, so it gets them all)
void FindOtherThreads(void)
{
}

bool IsOtherThread(void)
{
	return false;
}

#endif

void HandleSignal(int)
{
	if (pthread_equal(s_main, pthread_self()))
		s_signals = s_signals + 1;
	else if (IsOtherThread())
		s_signals_of_others = s_signals_of_others + 1;
	else
		s_signals_elsewhere = s_signals_elsewhere + 1;
}

// While there is one, SIGUSR1 is counted, and the main thread takes it (a build
// can start this program with it blocked), also while it handles another: macOS
// would lose one that comes just then (unixthread.h)
class SignalCounter
{
public:
	SignalCounter(void)
	{
		s_main = pthread_self();
		s_signals = s_signals_elsewhere = s_signals_of_others = 0;
		FindOtherThreads();
		struct sigaction t_action;
		memset(&t_action, 0, sizeof(t_action));
		t_action.sa_handler = HandleSignal;
		t_action.sa_flags = SA_RESTART | SA_NODEFER;
		sigaction(SIGUSR1, &t_action, &m_action);
		Set(SIG_UNBLOCK, &m_blocked);
	}

	~SignalCounter(void)
	{
		pthread_sigmask(SIG_SETMASK, &m_blocked, nullptr);
		sigaction(SIGUSR1, &m_action, nullptr);
	}

	// SIG_BLOCK or SIG_UNBLOCK, for the main thread
	static void Set(int p_how, sigset_t *r_before = nullptr)
	{
		sigset_t t_signals;
		sigemptyset(&t_signals);
		sigaddset(&t_signals, SIGUSR1);
		pthread_sigmask(p_how, &t_signals, r_before);
	}

	static int Count(void)
	{
		return s_signals + s_signals_elsewhere + s_signals_of_others;
	}

	// False when p_count of them have not come after a second
	static bool WaitFor(int p_count)
	{
		for (int i = 0; i < 1000 && Count() < p_count; i++)
			usleep(i == 0 ? 20 : 1000);
		return Count() >= p_count;
	}

private:
	struct sigaction m_action;
	sigset_t m_blocked;
};

// Sends SIGUSR1 to this process again and again, each time when the last one was
// handled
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
		int t_count = SignalCounter::Count();
		kill(getpid(), SIGUSR1);
		if (!SignalCounter::WaitFor(t_count + 1))
			t_sender->lost++;
	}
	return nullptr;
}

} // namespace

// What the engine does when it gets a signal is for the main thread
TEST_F(socket_watcher, leaves_signals_to_the_main_thread)
{
	SignalCounter t_counter;
	Watch({});

	for (int i = 1; i <= 100; i++)
	{
		ASSERT_EQ(kill(getpid(), SIGUSR1), 0);
		ASSERT_TRUE(SignalCounter::WaitFor(i)) << i;
	}
	EXPECT_EQ(s_signals, 100);
	EXPECT_EQ(s_signals_elsewhere, 0);

#if defined(__linux__)
	// Nor does the watcher's thread take one when that one does not: it waits,
	// or one of the others takes it. (macOS would give it to a thread of the
	// system's own, unixthread.h)
	SignalCounter::Set(SIG_BLOCK);
	ASSERT_EQ(kill(getpid(), SIGUSR1), 0);
	usleep(50000);
	EXPECT_EQ(s_signals, 100);
	EXPECT_EQ(s_signals_elsewhere, 0);
	SignalCounter::Set(SIG_UNBLOCK);
	EXPECT_TRUE(SignalCounter::WaitFor(101));
	EXPECT_EQ(s_signals + s_signals_of_others, 101);
	EXPECT_EQ(s_signals_elsewhere, 0);
#endif
}

// ...nor is one lost that comes while the thread is started
TEST_F(socket_watcher, loses_no_signal_when_it_starts)
{
	SignalCounter t_counter;
	Sender t_sender;
	t_sender.stop = false;
	t_sender.lost = 0;
	pthread_t t_thread;
	ASSERT_EQ(pthread_create(&t_thread, nullptr, Send, &t_sender), 0);
	for (int i = 0; i < 1000 && t_sender.lost == 0; i++)
	{
		Watch({});
		m_watcher.Stop();
	}
	t_sender.stop = true;
	pthread_join(t_thread, nullptr);
	EXPECT_EQ(t_sender.lost, 0);
	EXPECT_GT(s_signals, 0);
	EXPECT_EQ(s_signals_elsewhere, 0);
}

#if defined(__linux__) && !defined(__SANITIZE_ADDRESS__)
namespace
{

void *Answer(void *x_answer)
{
	*static_cast<int *>(x_answer) = 7;
	return nullptr;
}

// In a process that gets 4 MB more, which is not enough for the stack that a thread has on most
// systems
int StartWithLittleRoom(void)
{
	unsigned long t_pages = 0;
	FILE *t_file = fopen("/proc/self/statm", "r");
	if (t_file == nullptr)
		return 1;
	bool t_is_read = fscanf(t_file, "%lu", &t_pages) == 1;
	fclose(t_file);
	if (!t_is_read)
		return 1;

	struct rlimit t_limit;
	t_limit.rlim_cur = t_limit.rlim_max = t_pages * sysconf(_SC_PAGESIZE) + 4 * 1024 * 1024;
	if (setrlimit(RLIMIT_AS, &t_limit) != 0)
		return 1;

	int t_answer = 0;
	pthread_t t_thread;
	if (!OXTUnixStartThread(Answer, &t_answer, t_thread))
		return 2;
	pthread_join(t_thread, nullptr);
	return t_answer == 7 ? 0 : 3;
}

} // namespace

TEST(unix_thread, starts_with_little_room)
{
	EXPECT_EXIT(_exit(StartWithLittleRoom()), ::testing::ExitedWithCode(0), "");
}
#endif

#endif
