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

// OXT-Beyond: the list of the engine's sockets (socket_list.h).

#include "gtest/gtest.h"

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "osspec.h"

#include "globals.h"
#include "scriptresult.h"
#include "socket.h"
#include "socket_list.h"
#include "socket_system.h"
#include "system.h"
#include "variable.h"

#include <errno.h>

#include <string>

#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
// Where the main thread has its error number (the engine's main sets this)
extern int *g_mainthread_errno;
#endif

namespace
{

class socket_list : public ::testing::Test
{
protected:
	void SetUp() override
	{
		ASSERT_TRUE(MCInitialize());
		// What Windows' sockets reach of a running engine when they start
		// (MCS_init_sockets): the system, which sets the error number, and the
		// result
		if (MCsystem == nil)
			MCS_preinit();
#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
		g_mainthread_errno = _errno();
#endif
		ASSERT_TRUE(MCScriptResultInitialize());
		m_a = Name("localhost:80");
		m_b = Name("localhost:8080");
		m_c = Name("LocalHost:80");
	}

	void TearDown() override
	{
		// (what a socket does when it is deleted can look at the engine's list)
		MCsockets.Clear();
		MCValueRelease(m_a);
		MCValueRelease(m_b);
		MCValueRelease(m_c);
		MCScriptResultFinalize();
		MCFinalize();
	}

	static MCNameRef Name(const char *p_name)
	{
		MCNameRef t_name = nullptr;
		EXPECT_TRUE(MCNameCreateWithNativeChars((const char_t *)p_name, strlen(p_name), t_name));
		return t_name;
	}

	// A socket that has no descriptor, and no object to send messages to
	static MCSocket *Socket(MCNameRef p_name)
	{
		return new MCSocket(p_name, nullptr, nullptr, nullptr, False, 0, False, False, False);
	}

	static std::string Contents(const MCSocketList& p_list)
	{
		std::string t_contents;
		for (uindex_t i = 0; i < p_list.GetCount(); i++)
		{
			if (i > 0)
				t_contents += ' ';
			t_contents += MCStringGetCString(MCNameGetString(p_list[i]->name));
		}
		return t_contents;
	}

	MCNameRef m_a = nullptr;
	MCNameRef m_b = nullptr;
	MCNameRef m_c = nullptr;
};

} // namespace

////////////////////////////////////////////////////////////////////////////////

TEST_F(socket_list, a_new_one_has_nothing)
{
	MCSocketList t_list;
	EXPECT_EQ(t_list.GetCount(), 0u);
	uindex_t t_index = 10;
	EXPECT_FALSE(t_list.Find(m_a, t_index));
	EXPECT_EQ(t_index, 10u);
	t_list.Clear();
	EXPECT_EQ(t_list.GetCount(), 0u);
}

TEST_F(socket_list, add)
{
	MCSocketList t_list;
	MCSocket *t_first = Socket(m_b), *t_second = Socket(m_a);
	ASSERT_TRUE(t_list.Add(t_first));
	ASSERT_TRUE(t_list.Add(t_second));
	EXPECT_EQ(t_list.GetCount(), 2u);
	EXPECT_EQ(t_list[0], t_first);
	EXPECT_EQ(t_list[1], t_second);
	t_list.Clear();
}

// As a script names a socket: in upper or lower case. Of two that are the same
// the first one is found.
TEST_F(socket_list, find)
{
	MCSocketList t_list;
	ASSERT_TRUE(t_list.Add(Socket(m_b)));
	ASSERT_TRUE(t_list.Add(Socket(m_a)));
	ASSERT_TRUE(t_list.Add(Socket(m_c)));

	uindex_t t_index = 10;
	EXPECT_TRUE(t_list.Find(m_c, t_index));
	EXPECT_EQ(t_index, 1u);
	EXPECT_TRUE(t_list.Find(m_b, t_index));
	EXPECT_EQ(t_index, 0u);

	MCNewAutoNameRef t_other;
	ASSERT_TRUE(MCNameCreateWithNativeChars((const char_t *)"localhost", 9, &t_other));
	EXPECT_FALSE(t_list.Find(*t_other, t_index));
	EXPECT_EQ(t_index, 0u);
	t_list.Clear();
}

// One that is taken out is deleted, and with it its name
TEST_F(socket_list, remove)
{
	uindex_t t_names = MCValueGetRetainCount(m_a);

	MCSocketList t_list;
	ASSERT_TRUE(t_list.Add(Socket(m_a)));
	ASSERT_TRUE(t_list.Add(Socket(m_b)));
	ASSERT_TRUE(t_list.Add(Socket(m_a)));
	ASSERT_TRUE(t_list.Add(Socket(m_c)));
	EXPECT_EQ(MCValueGetRetainCount(m_a), t_names + 2);

	t_list.Remove(2);
	EXPECT_EQ(Contents(t_list), "localhost:80 localhost:8080 LocalHost:80");
	EXPECT_EQ(MCValueGetRetainCount(m_a), t_names + 1);
	t_list.Remove(0);
	EXPECT_EQ(Contents(t_list), "localhost:8080 LocalHost:80");
	EXPECT_EQ(MCValueGetRetainCount(m_a), t_names);
	t_list.Remove(1);
	EXPECT_EQ(Contents(t_list), "localhost:8080");

	// (and another one can come after them)
	ASSERT_TRUE(t_list.Add(Socket(m_a)));
	EXPECT_EQ(Contents(t_list), "localhost:8080 localhost:80");
	t_list.Clear();
}

TEST_F(socket_list, clear)
{
	uindex_t t_names = MCValueGetRetainCount(m_a);

	MCSocketList t_list;
	for (int i = 0; i < 100; i++)
		ASSERT_TRUE(t_list.Add(Socket(m_a)));
	EXPECT_EQ(MCValueGetRetainCount(m_a), t_names + 100);
	t_list.Clear();
	EXPECT_EQ(t_list.GetCount(), 0u);
	EXPECT_EQ(MCValueGetRetainCount(m_a), t_names);

	ASSERT_TRUE(t_list.Add(Socket(m_b)));
	EXPECT_EQ(Contents(t_list), "localhost:8080");
	t_list.Clear();
}

// A socket can get the descriptor of one that has been closed, but not its number
TEST_F(socket_list, numbers)
{
	uint64_t t_numbers[4];
	for (int i = 0; i < 4; i++)
	{
		MCSocket *t_socket = Socket(m_a);
		t_numbers[i] = t_socket->number;
		if (i > 0)
			EXPECT_GT(t_numbers[i], t_numbers[i - 1]);
		ASSERT_TRUE(MCsockets.Add(t_socket));
		EXPECT_EQ(t_socket->number, t_numbers[i]);
	}

	uindex_t t_index = 10;
	for (uindex_t i = 0; i < 4; i++)
	{
		EXPECT_TRUE(MCsockets.FindNumber(t_numbers[i], t_index));
		EXPECT_EQ(t_index, i);
	}

	MCsockets.Remove(1);
	EXPECT_FALSE(MCsockets.FindNumber(t_numbers[1], t_index));
	EXPECT_EQ(t_index, 3u);
	EXPECT_TRUE(MCsockets.FindNumber(t_numbers[2], t_index));
	EXPECT_EQ(t_index, 1u);

	MCsockets.Remove(2);
	ASSERT_TRUE(MCsockets.Add(Socket(m_a)));
	EXPECT_FALSE(MCsockets.FindNumber(t_numbers[3], t_index));
	EXPECT_GT(MCsockets[2]->number, t_numbers[3]);
	EXPECT_FALSE(MCsockets.FindNumber(0, t_index));
	EXPECT_FALSE(MCsockets.FindNumber(t_numbers[3] + 100, t_index));
}

#if defined(_WINDOWS_DESKTOP)
// What Windows posts about a socket stays in the queue when that is closed. The next one
// gets its descriptor, but does not take the message for its own.
TEST_F(socket_list, windows_messages)
{
	UINT t_last = 0;
	for (int i = 0; i < 100; i++)
	{
		MCSocket *t_socket = Socket(m_a);
		UINT t_message = t_socket->windowmessage();
		// (WM_USER + 1 and so on have a meaning for any window of the engine)
		EXPECT_GE(t_message, UINT(WM_USER + 0x100));
		EXPECT_LT(t_message, UINT(WM_APP));
		EXPECT_NE(t_message, t_last);
		EXPECT_EQ(t_message, t_socket->windowmessage());
		t_last = t_message;
		delete t_socket;
	}

	// (another window's message with that number is not about a socket)
	EXPECT_FALSE(MCSocketsHandleWindowMessage((HWND)1, t_last, 0, 0));
}
#endif

// The engine's own list: when a listener for datagrams goes, those that write
// through its descriptor are told (MCSocket::orphansharers looks for them in
// the list)
TEST_F(socket_list, removed_listener_and_its_senders)
{
	ASSERT_TRUE(MCS_init_sockets());
	MCSocketHandle t_listener = socket(AF_INET, SOCK_DGRAM, 0);
	ASSERT_TRUE(MCS_valid_socket(t_listener));
	MCSocketHandle t_other = socket(AF_INET, SOCK_DGRAM, 0);
	ASSERT_TRUE(MCS_valid_socket(t_other));

	ASSERT_TRUE(MCsockets.Add(new MCSocket(m_a, nullptr, nullptr, nullptr, True, t_other, True, False, False)));
	ASSERT_TRUE(MCsockets.Add(new MCSocket(m_b, nullptr, nullptr, nullptr, True, t_listener, True, False, False)));
	// (a sender that the listener has heard, and one of the other)
	ASSERT_TRUE(MCsockets.Add(new MCSocket(m_c, nullptr, nullptr, nullptr, True, t_listener, False, True, False)));
	ASSERT_TRUE(MCsockets.Add(new MCSocket(m_c, nullptr, nullptr, nullptr, True, t_other, False, True, False)));

	MCsockets.Remove(1);
	ASSERT_EQ(MCsockets.GetCount(), 3u);
	EXPECT_FALSE(MCsockets[0]->orphaned);
	EXPECT_TRUE(MCsockets[1]->orphaned);
	EXPECT_FALSE(MCsockets[2]->orphaned);
}
