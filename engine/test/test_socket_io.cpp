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

// OXT-Beyond: what comes for a socket while a command waits for it (socket_io.cpp,
// socket_events.cpp). The engine's thread looks at the sockets all the time, and
// the command only when the engine has dealt with what the thread found. On a busy
// computer that can be much at once. In these tests it always is: all that there is
// to hear of the socket is dealt with before the command looks again.
//
// (Windows tells the engine of one thing at a time. What scripts see there and
// elsewhere is in tests/lcs/core/network/socket.livecodescript.)

#include "gtest/gtest.h"

#include "prefix.h"

#if defined(__linux__) || defined(TARGET_PLATFORM_MACOS_X)

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "osspec.h"

#include "globals.h"
#include "exec.h"
#include "mcstring.h"
#include "object.h"
#include "param.h"
#include "undolst.h"
#include "variable.h"

#include "socket.h"
#include "socket_events.h"
#include "sysunxsocketwatch.h"
#include "system.h"
#include "uidc.h"

#include <errno.h>
#include <signal.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

namespace
{

typedef std::vector<std::string> Log;

// A command waits here for what the test makes happen
class Screen : public MCUIDC
{
public:
	std::function<void(void)> during;

	Boolean wait(real8, Boolean, Boolean) override
	{
		// (one that goes on waiting has not got what it should have: "interrupted")
		if (during == nullptr)
			return ++m_idle > 10;
		std::function<void(void)> t_during;
		std::swap(t_during, during);
		t_during();
		return False;
	}

	// Sends the messages that are to be sent by now
	void sendmessages(void)
	{
		for (int i = 0; i < 20; i++)
			MCUIDC::wait(0, True, False);
	}

private:
	int m_idle = 0;
};

// The object whose script has the socket. It writes down what it is sent.
class Owner : public MCObject
{
public:
	Log log;

	bool visit_self(MCObjectVisitor *) override
	{
		return true;
	}

	void timer(MCNameRef p_message, MCParameter *p_parameters) override
	{
		std::string t_line = MCStringGetCString(MCNameGetString(p_message));
		for (MCParameter *t_parameter = p_parameters; t_parameter != nullptr; t_parameter = t_parameter->getnext())
			t_line += " " + Text(t_parameter->getvalueref_argument());
		log.push_back(t_line);
	}

	static std::string Text(MCValueRef p_value)
	{
		switch (MCValueGetTypeCode(p_value))
		{
		case kMCValueTypeCodeName:
			return MCStringGetCString(MCNameGetString((MCNameRef)p_value));
		case kMCValueTypeCodeString:
			return MCStringGetCString((MCStringRef)p_value);
		case kMCValueTypeCodeData:
			return "[" + std::string((const char *)MCDataGetBytePtr((MCDataRef)p_value), MCDataGetLength((MCDataRef)p_value)) + "]";
		default:
			return "?";
		}
	}
};

class socket_io : public ::testing::Test
{
protected:
	void SetUp() override
	{
		ASSERT_TRUE(MCInitialize());

		// The parts of a running engine that an object, its messages and a socket
		// reach
		if (MCsystem == nil)
			MCS_preinit();
		m_old_sigpipe = signal(SIGPIPE, SIG_IGN);
		m_old_screen = MCscreen;
		m_old_undos = MCundos;
		m_old_result = MCresult;
		m_old_idle = MCM_idle;
		m_old_closed = MCM_socket_closed;
		m_old_error = MCM_socket_error;
		MCundos = new MCUndolist;
		ASSERT_TRUE(MCVariable::createwithname(MCNAME("result"), MCresult));
		MCM_idle = MCNAME("idle");
		MCM_socket_closed = MCNAME("socketClosed");
		MCM_socket_error = MCNAME("socketError");
		MCDeletedObjectsSetup();
		m_screen = new Screen;
		MCscreen = m_screen;
		m_owner = new Owner;

		int t_ends[2];
		ASSERT_EQ(socketpair(AF_UNIX, SOCK_STREAM, 0, t_ends), 0);
		ASSERT_TRUE(MCUnixSetNonBlocking(t_ends[0]) && MCUnixSetNonBlocking(t_ends[1]));
		m_other_end = t_ends[1];
		m_socket = new MCSocket(MCNAME("a"), nullptr, m_owner, nullptr, False, t_ends[0], False, False, False);
		m_socket->connected = True;
	}

	void TearDown() override
	{
		delete m_socket;
		MCSocketsDeleteAll();
		if (m_other_end != -1)
			close(m_other_end);
		delete m_owner;
		MCDeletedObjectsTeardown();
		delete m_screen;
		delete MCresult;
		delete MCundos;
		MCscreen = m_old_screen;
		MCundos = m_old_undos;
		MCresult = m_old_result;
		MCM_idle = m_old_idle;
		MCM_socket_closed = m_old_closed;
		MCM_socket_error = m_old_error;
		signal(SIGPIPE, m_old_sigpipe);
		MCFinalize();
	}

	// Deals with what there is to hear of the socket, as the engine does when its
	// thread has found something (sysunxsocketwatch.cpp). It looks again at once, until
	// there is nothing more, or a hundred times.
	void HandleAll(void)
	{
		for (int i = 0; i < 100; i++)
		{
			uint32_t t_wanted = m_socket->eventswanted();
			if (t_wanted == 0)
				return;

			fd_set t_read, t_write;
			FD_ZERO(&t_read);
			FD_ZERO(&t_write);
			if (t_wanted & kMCSocketEventRead)
				FD_SET(m_socket->fd, &t_read);
			if (t_wanted & kMCSocketEventWrite)
				FD_SET(m_socket->fd, &t_write);
			struct timeval t_no_time = {0, 0};
			if (select(m_socket->fd + 1, &t_read, &t_write, nullptr, &t_no_time) <= 0)
				return;

			uint32_t t_found = 0;
			if (FD_ISSET(m_socket->fd, &t_read))
				t_found |= kMCSocketEventRead;
			if (FD_ISSET(m_socket->fd, &t_write))
				t_found |= kMCSocketEventWrite;
			m_socket->handleevents(t_found);
		}
	}

	// What the other end does

	void OtherEndWrites(const char *p_text)
	{
		ASSERT_EQ(write(m_other_end, p_text, strlen(p_text)), (ssize_t)strlen(p_text));
	}

	// (while the engine writes, as it is not given all at once)
	void OtherEndReads(size_t p_count)
	{
		std::vector<char> t_buffer(1 << 16);
		while (p_count > 0)
		{
			ssize_t t_read = read(m_other_end, t_buffer.data(), std::min(p_count, t_buffer.size()));
			ASSERT_TRUE(t_read > 0 || (t_read < 0 && errno == EAGAIN));
			if (t_read > 0)
				p_count -= t_read;
			HandleAll();
		}
	}

	void OtherEndCloses(void)
	{
		close(m_other_end);
		m_other_end = -1;
	}

	// "read from socket until p_until with message p_message"
	void Read(const char *p_until, MCNameRef p_message)
	{
		MCExecContext t_context(m_owner, nil, nil);
		MCS_read_socket(m_socket, t_context, 0, p_until, p_message);
	}

	// "read from socket until p_until": what it gets
	std::string Read(const char *p_until)
	{
		MCExecContext t_context(m_owner, nil, nil);
		MCresult->clear();
		MCAutoDataRef t_data;
		t_data.Give(MCS_read_socket(m_socket, t_context, 0, p_until, nullptr));
		return *t_data == nil ? "nothing" : Owner::Text(*t_data);
	}

	// "write p_count bytes to socket": the result
	std::string Write(size_t p_count)
	{
		std::vector<char_t> t_bytes(p_count, 'x');
		MCAutoStringRef t_text;
		EXPECT_TRUE(MCStringCreateWithNativeChars(t_bytes.data(), p_count, &t_text));
		MCresult->clear();
		MCS_write_socket(*t_text, m_socket, m_owner, nullptr);
		return Result();
	}

	static std::string Result(void)
	{
		return MCresult->isclear() ? "" : Owner::Text(MCresult->getvalueref());
	}

	// The messages that have come since the last time
	Log Messages(void)
	{
		m_screen->sendmessages();
		Log t_log;
		std::swap(t_log, m_owner->log);
		return t_log;
	}

	// More than the system takes at once, so that a write of it has to wait
	const size_t kMuch = 4 << 20;

	Screen *m_screen = nullptr;
	Owner *m_owner = nullptr;
	MCSocket *m_socket = nullptr;
	int m_other_end = -1;

private:
	void (*m_old_sigpipe)(int);
	MCUIDC *m_old_screen;
	MCUndolist *m_old_undos;
	MCVariable *m_old_result;
	MCNameRef m_old_idle, m_old_closed, m_old_error;
};

} // namespace

////////////////////////////////////////////////////////////////////////////////

TEST_F(socket_io, a_write_that_has_to_wait)
{
	m_screen->during = [&] {
		OtherEndReads(kMuch);
	};
	EXPECT_EQ(Write(kMuch), "");
	EXPECT_EQ(Messages(), Log());
}

// The reads with a message are answered in the meantime
TEST_F(socket_io, reads_while_a_write_waits)
{
	Read("\n", MCNAME("first"));
	Read("\n", MCNAME("second"));
	Read("\n", MCNAME("third"));
	m_screen->during = [&] {
		OtherEndWrites("one\ntw");
		HandleAll();
		OtherEndWrites("o\nthr");
		OtherEndReads(kMuch);
	};
	EXPECT_EQ(Write(kMuch), "");
	EXPECT_EQ(Messages(), Log({"first a [one\n]", "second a [two\n]"}));

	OtherEndWrites("ee\n");
	HandleAll();
	EXPECT_EQ(Messages(), Log({"third a [three\n]"}));
}

// A write is over when all of it was written. That the other end has answered by
// then, and closed the connection, comes after it.
TEST_F(socket_io, all_is_written_before_the_end)
{
	Read("\n", MCNAME("answered"));
	m_screen->during = [&] {
		OtherEndReads(kMuch);
		OtherEndWrites("answer\n");
		OtherEndCloses();
		HandleAll();
	};
	EXPECT_EQ(Write(kMuch), "");
	HandleAll();
	EXPECT_EQ(Messages(), Log({"answered a [answer\n]", "socketClosed a"}));
}

// (The other end takes no more, but it could still read)
TEST_F(socket_io, the_end_while_a_write_waits)
{
	Read("\n", MCNAME("first"));
	Read("\n", MCNAME("second"));
	Read("\n", MCNAME("third"));
	m_screen->during = [&] {
		OtherEndWrites("one\ntw");
		ASSERT_EQ(shutdown(m_other_end, SHUT_WR), 0);
		HandleAll();
	};
	EXPECT_EQ(Write(kMuch), "socket closed");
	EXPECT_EQ(Messages(), Log({"first a [one\n]", "second a [tw]", "socketClosed a"}));
}

TEST_F(socket_io, an_error_while_a_write_waits)
{
	Read("\n", MCNAME("first"));
	Read("\n", MCNAME("second"));
	m_screen->during = [&] {
		OtherEndWrites("one\n");
		OtherEndCloses();
		HandleAll();
	};
	EXPECT_EQ(Write(kMuch).substr(0, 6), "Error ");
	// (the result has told of the error)
	EXPECT_EQ(Messages(), Log({"first a [one\n]"}));
}

// A read without a message gets what the ones before it leave
TEST_F(socket_io, reads_while_a_read_waits)
{
	Read("\n", MCNAME("first"));
	Read("\n", MCNAME("second"));
	m_screen->during = [&] {
		OtherEndWrites("one\ntwo\nthree\nfour\n");
		HandleAll();
	};
	EXPECT_EQ(Read("\n"), "[three\n]");
	EXPECT_EQ(Result(), "");
	EXPECT_EQ(Messages(), Log({"first a [one\n]", "second a [two\n]"}));
	EXPECT_EQ(Read("\n"), "[four\n]");
}

TEST_F(socket_io, the_end_while_a_read_waits)
{
	Read("\n", MCNAME("first"));
	Read("\n", MCNAME("second"));
	Read("\n", MCNAME("third"));
	m_screen->during = [&] {
		OtherEndWrites("one\ntw");
		OtherEndCloses();
		HandleAll();
	};
	EXPECT_EQ(Read("\n"), "[]");
	EXPECT_EQ(Result(), "eof");
	EXPECT_EQ(Messages(), Log({"first a [one\n]", "second a [tw]", "socketClosed a"}));
}

////////////////////////////////////////////////////////////////////////////////

#endif
