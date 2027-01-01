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

namespace
{

class socket_list : public ::testing::Test
{
protected:
	void SetUp() override
	{
		ASSERT_TRUE(OXTInitialize());
		// What Windows' sockets reach of a running engine when they start
		// (OXTS_init_sockets): the system, which sets the error number, and the
		// result
		if (OXTsystem == nil)
			OXTS_preinit();
#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
		OXTWindowsUseErrnoOfThisThread();
#endif
		ASSERT_TRUE(OXTScriptResultInitialize());
		m_a = Name("localhost:80");
		m_b = Name("localhost:8080");
		m_c = Name("LocalHost:80");
	}

	void TearDown() override
	{
		// (what a socket does when it is deleted can look at the engine's list)
		OXTsockets.Clear();
		OXTValueRelease(m_a);
		OXTValueRelease(m_b);
		OXTValueRelease(m_c);
		OXTScriptResultFinalize();
		OXTFinalize();
	}

	static OXTNameRef Name(const char *p_name)
	{
		OXTNameRef t_name = nullptr;
		EXPECT_TRUE(OXTNameCreateWithNativeChars((const char_t *)p_name, OXTCStringLength(p_name), t_name));
		return t_name;
	}

	// A socket that has no descriptor, and no object to send messages to
	static OXTSocket *Socket(OXTNameRef p_name)
	{
		return new OXTSocket(p_name, nullptr, nullptr, nullptr, False, 0, False, False, False);
	}

	static std::string Contents(const OXTSocketList& p_list)
	{
		std::string t_contents;
		for (uindex_t i = 0; i < p_list.GetCount(); i++)
		{
			if (i > 0)
				t_contents += ' ';
			t_contents += OXTStringGetCString(OXTNameGetString(p_list[i]->name));
		}
		return t_contents;
	}

	OXTNameRef m_a = nullptr;
	OXTNameRef m_b = nullptr;
	OXTNameRef m_c = nullptr;
};

} // namespace

////////////////////////////////////////////////////////////////////////////////

TEST_F(socket_list, a_new_one_has_nothing)
{
	OXTSocketList t_list;
	EXPECT_EQ(t_list.GetCount(), 0u);
	uindex_t t_index = 10;
	EXPECT_FALSE(t_list.Find(m_a, t_index));
	EXPECT_EQ(t_index, 10u);
	t_list.Clear();
	EXPECT_EQ(t_list.GetCount(), 0u);
}

TEST_F(socket_list, add)
{
	OXTSocketList t_list;
	OXTSocket *t_first = Socket(m_b), *t_second = Socket(m_a);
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
	OXTSocketList t_list;
	ASSERT_TRUE(t_list.Add(Socket(m_b)));
	ASSERT_TRUE(t_list.Add(Socket(m_a)));
	ASSERT_TRUE(t_list.Add(Socket(m_c)));

	uindex_t t_index = 10;
	EXPECT_TRUE(t_list.Find(m_c, t_index));
	EXPECT_EQ(t_index, 1u);
	EXPECT_TRUE(t_list.Find(m_b, t_index));
	EXPECT_EQ(t_index, 0u);

	OXTNewAutoNameRef t_other;
	ASSERT_TRUE(OXTNameCreateWithNativeChars((const char_t *)"localhost", 9, &t_other));
	EXPECT_FALSE(t_list.Find(*t_other, t_index));
	EXPECT_EQ(t_index, 0u);
	t_list.Clear();
}

// The name of one that has ended, with nothing left to read, can be given again. It is
// still found until somebody cleans up
TEST_F(socket_list, is_taken)
{
	OXTSocketList t_list;
	EXPECT_FALSE(t_list.IsTaken(m_a));
	OXTSocket *t_socket = Socket(m_a);
	ASSERT_TRUE(t_list.Add(t_socket));
	uindex_t t_index = 10;
	EXPECT_TRUE(t_list.Find(m_a, t_index));
	EXPECT_FALSE(t_list.IsTaken(m_a));

	t_socket->nread = 1;
	EXPECT_TRUE(t_list.IsTaken(m_a));
	EXPECT_TRUE(t_list.IsTaken(m_c));
	EXPECT_FALSE(t_list.IsTaken(m_b));
	t_socket->nread = 0;
	t_socket->waiting = True;
	EXPECT_TRUE(t_list.IsTaken(m_a));
	t_socket->waiting = False;
	t_socket->resolve_state = kOXTSocketStateResolving;
	EXPECT_TRUE(t_list.IsTaken(m_a));
	t_socket->resolve_state = kOXTSocketStateNew;
	EXPECT_FALSE(t_list.IsTaken(m_a));

	// (one behind it)
	t_socket = Socket(m_c);
	t_socket->nread = 1;
	ASSERT_TRUE(t_list.Add(t_socket));
	EXPECT_TRUE(t_list.IsTaken(m_a));
	t_socket->nread = 0;
	t_list.Clear();
}

// One that is taken out is deleted, and with it its name
TEST_F(socket_list, remove)
{
	uindex_t t_names = OXTValueGetRetainCount(m_a);

	OXTSocketList t_list;
	ASSERT_TRUE(t_list.Add(Socket(m_a)));
	ASSERT_TRUE(t_list.Add(Socket(m_b)));
	ASSERT_TRUE(t_list.Add(Socket(m_a)));
	ASSERT_TRUE(t_list.Add(Socket(m_c)));
	EXPECT_EQ(OXTValueGetRetainCount(m_a), t_names + 2);

	t_list.Remove(2);
	EXPECT_EQ(Contents(t_list), "localhost:80 localhost:8080 LocalHost:80");
	EXPECT_EQ(OXTValueGetRetainCount(m_a), t_names + 1);
	t_list.Remove(0);
	EXPECT_EQ(Contents(t_list), "localhost:8080 LocalHost:80");
	EXPECT_EQ(OXTValueGetRetainCount(m_a), t_names);
	t_list.Remove(1);
	EXPECT_EQ(Contents(t_list), "localhost:8080");

	// (and another one can come after them)
	ASSERT_TRUE(t_list.Add(Socket(m_a)));
	EXPECT_EQ(Contents(t_list), "localhost:8080 localhost:80");
	t_list.Clear();
}

TEST_F(socket_list, clear)
{
	uindex_t t_names = OXTValueGetRetainCount(m_a);

	OXTSocketList t_list;
	for (int i = 0; i < 100; i++)
		ASSERT_TRUE(t_list.Add(Socket(m_a)));
	EXPECT_EQ(OXTValueGetRetainCount(m_a), t_names + 100);
	t_list.Clear();
	EXPECT_EQ(t_list.GetCount(), 0u);
	EXPECT_EQ(OXTValueGetRetainCount(m_a), t_names);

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
		OXTSocket *t_socket = Socket(m_a);
		t_numbers[i] = t_socket->number;
		if (i > 0)
		{
			EXPECT_GT(t_numbers[i], t_numbers[i - 1]);
		}
		ASSERT_TRUE(OXTsockets.Add(t_socket));
		EXPECT_EQ(t_socket->number, t_numbers[i]);
	}

	uindex_t t_index = 10;
	for (uindex_t i = 0; i < 4; i++)
	{
		EXPECT_TRUE(OXTsockets.FindNumber(t_numbers[i], t_index));
		EXPECT_EQ(t_index, i);
	}

	OXTsockets.Remove(1);
	EXPECT_FALSE(OXTsockets.FindNumber(t_numbers[1], t_index));
	EXPECT_EQ(t_index, 3u);
	EXPECT_TRUE(OXTsockets.FindNumber(t_numbers[2], t_index));
	EXPECT_EQ(t_index, 1u);

	OXTsockets.Remove(2);
	ASSERT_TRUE(OXTsockets.Add(Socket(m_a)));
	EXPECT_FALSE(OXTsockets.FindNumber(t_numbers[3], t_index));
	EXPECT_GT(OXTsockets[2]->number, t_numbers[3]);
	EXPECT_FALSE(OXTsockets.FindNumber(0, t_index));
	EXPECT_FALSE(OXTsockets.FindNumber(t_numbers[3] + 100, t_index));
}

#if defined(_WINDOWS_DESKTOP)
// What Windows posts about a socket stays in the queue when that is closed. The next one
// gets its descriptor, but does not take the message for its own.
TEST_F(socket_list, windows_messages)
{
	UINT t_last = 0;
	for (int i = 0; i < 100; i++)
	{
		OXTSocket *t_socket = Socket(m_a);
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
	EXPECT_FALSE(OXTSocketsHandleWindowMessage((HWND)1, t_last, 0, 0));
}
#endif

// The engine's own list: when a listener for datagrams goes, those that write
// through its descriptor are told (OXTSocket::orphansharers looks for them in
// the list)
TEST_F(socket_list, removed_listener_and_its_senders)
{
	ASSERT_TRUE(OXTS_init_sockets());
	OXTSocketHandle t_listener = socket(AF_INET, SOCK_DGRAM, 0);
	ASSERT_TRUE(OXTS_valid_socket(t_listener));
	OXTSocketHandle t_other = socket(AF_INET, SOCK_DGRAM, 0);
	ASSERT_TRUE(OXTS_valid_socket(t_other));

	ASSERT_TRUE(OXTsockets.Add(new OXTSocket(m_a, nullptr, nullptr, nullptr, True, t_other, True, False, False)));
	ASSERT_TRUE(OXTsockets.Add(new OXTSocket(m_b, nullptr, nullptr, nullptr, True, t_listener, True, False, False)));
	// (a sender that the listener has heard, and one of the other)
	ASSERT_TRUE(OXTsockets.Add(new OXTSocket(m_c, nullptr, nullptr, nullptr, True, t_listener, False, True, False)));
	ASSERT_TRUE(OXTsockets.Add(new OXTSocket(m_c, nullptr, nullptr, nullptr, True, t_other, False, True, False)));

	OXTsockets.Remove(1);
	ASSERT_EQ(OXTsockets.GetCount(), 3u);
	EXPECT_FALSE(OXTsockets[0]->orphaned);
	EXPECT_TRUE(OXTsockets[1]->orphaned);
	EXPECT_FALSE(OXTsockets[2]->orphaned);
}
