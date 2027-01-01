/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
PARTICULAR PURPOSE.  See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

#include "gtest/gtest.h"

#include "prefix.h"

// (the engine of a server has no windows, and with that no events)
#if defined(_LINUX_DESKTOP) && !defined(MODE_SERVER)

#include "lnxprefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "field.h"

#include "globals.h"
#include "inputstate.h"

#include "lnxdc.h"

#include "foundation-system.h"

#include <vector>

extern "C" void initialise_required_weak_link_glib();
extern "C" int initialise_required_weak_link_X11();
extern "C" int initialise_required_weak_link_gobject();
extern "C" int initialise_required_weak_link_gdk();

////////////////////////////////////////////////////////////////////////////////

// The events that wait for their turn (lnx-eventqueue.cpp), with no X server: they
// are made here

namespace
{

// One of each kind that comes, in this order
const std::vector<GdkEventType> kKinds = {
	GDK_DELETE, GDK_DESTROY, GDK_EXPOSE, GDK_MOTION_NOTIFY, GDK_BUTTON_PRESS, GDK_BUTTON_RELEASE, GDK_KEY_PRESS,
	GDK_KEY_RELEASE, GDK_ENTER_NOTIFY, GDK_LEAVE_NOTIFY, GDK_FOCUS_CHANGE, GDK_CONFIGURE, GDK_PROPERTY_NOTIFY,
	GDK_SELECTION_CLEAR, GDK_SELECTION_REQUEST, GDK_SELECTION_NOTIFY, GDK_CLIENT_EVENT, GDK_SCROLL, GDK_WINDOW_STATE};

bool is_any(GdkEvent *, void *)
{
	return true;
}

class LinuxEvents : public ::testing::Test
{
protected:
	void SetUp() override
	{
		OXTInitialize();
		OXTSInitialize();
		initialise_required_weak_link_glib();
		initialise_required_weak_link_X11();
		initialise_required_weak_link_gobject();
		initialise_required_weak_link_gdk();
		m_screen = new OXTScreenDC;
	}

	void TearDown() override
	{
		delete m_screen;
		OXTSFinalize();
		OXTFinalize();
	}

	void Queue(const std::vector<GdkEventType>& p_kinds)
	{
		for (GdkEventType t_kind : p_kinds)
			m_screen->EnqueueEvent(gdk_event_new(t_kind));
	}

	// The kinds of those that are left, which are gone then
	std::vector<GdkEventType> Left(void)
	{
		std::vector<GdkEventType> t_kinds;
		GdkEvent *t_event;
		while (m_screen->TakeFilteredEvent(is_any, t_event, nullptr))
		{
			t_kinds.push_back(t_event->type);
			gdk_event_free(t_event);
		}
		return t_kinds;
	}

	std::vector<GdkEventType> Flushed(uint2 p_which)
	{
		Queue(kKinds);
		m_screen->flushevents(p_which);
		std::vector<GdkEventType> t_flushed = kKinds;
		for (GdkEventType t_left : Left())
			for (auto t_it = t_flushed.begin(); t_it != t_flushed.end(); ++t_it)
				if (*t_it == t_left)
				{
					t_flushed.erase(t_it);
					break;
				}
		return t_flushed;
	}

	OXTScreenDC *m_screen;
};

typedef std::vector<GdkEventType> Kinds;

} // namespace

TEST_F(LinuxEvents, FlushEventsTakesOneKind)
{
	EXPECT_EQ(Kinds({GDK_BUTTON_PRESS}), Flushed(FE_MOUSEDOWN));
	EXPECT_EQ(Kinds({GDK_BUTTON_RELEASE}), Flushed(FE_MOUSEUP));
	EXPECT_EQ(Kinds({GDK_KEY_PRESS}), Flushed(FE_KEYDOWN));
	EXPECT_EQ(Kinds({GDK_KEY_RELEASE}), Flushed(FE_KEYUP));
	EXPECT_EQ(Kinds({GDK_FOCUS_CHANGE}), Flushed(FE_ACTIVATE));
}

// Nothing of these on Linux. (That a window of another program is gone was thrown away
// for them, and what it was being sent never ended.)
TEST_F(LinuxEvents, FlushEventsOfOtherSystems)
{
	for (uint2 t_which : {FE_AUTOKEY, FE_DISK, FE_HIGHLEVEL, FE_SYSTEM})
		EXPECT_EQ(Kinds(), Flushed(t_which)) << t_which;
}

// What the user did goes, and what a window or another program needs stays
TEST_F(LinuxEvents, FlushEventsOfAllKinds)
{
	EXPECT_EQ(Kinds({GDK_DELETE, GDK_MOTION_NOTIFY, GDK_BUTTON_PRESS, GDK_BUTTON_RELEASE, GDK_KEY_PRESS,
					 GDK_KEY_RELEASE, GDK_ENTER_NOTIFY, GDK_LEAVE_NOTIFY, GDK_FOCUS_CHANGE, GDK_SCROLL}),
			  Flushed(FE_ALL));
}

// A script that looks for a click itself ("the mouseClick") gets one that waits, and no
// button is down then. (The engine went on as if it were, and a menu that popped up next
// began with a mouseRelease.)
TEST_F(LinuxEvents, AClickThatIsTakenIsOver)
{
	OXTUIDC *t_screen = OXTscreen;
	OXTScreenReplace(m_screen);

	GdkEvent *t_press = gdk_event_new(GDK_BUTTON_PRESS);
	t_press->button.button = 3;
	GdkEvent *t_release = gdk_event_new(GDK_BUTTON_RELEASE);
	t_release->button.button = 3;
	t_release->button.state = GDK_BUTTON3_MASK;
	m_screen->EnqueueEvent(t_press);
	m_screen->EnqueueEvent(t_release);

	Boolean t_abort = True;
	EXPECT_TRUE(m_screen->getmouseclick(0, t_abort));
	EXPECT_FALSE(t_abort);
	EXPECT_EQ(0, OXTInputGetButtons());
	EXPECT_EQ(Kinds(), Left());

	EXPECT_FALSE(m_screen->getmouseclick(0, t_abort));

	OXTScreenReplace(t_screen);
}

TEST_F(LinuxEvents, FlushEventsWithNothingThere)
{
	m_screen->flushevents(FE_ALL);
	EXPECT_EQ(Kinds(), Left());
	Queue({GDK_KEY_PRESS, GDK_KEY_PRESS});
	m_screen->flushevents(FE_KEYDOWN);
	EXPECT_EQ(Kinds(), Left());
	Queue({GDK_KEY_PRESS, GDK_KEY_RELEASE, GDK_KEY_PRESS});
	m_screen->flushevents(FE_KEYDOWN);
	EXPECT_EQ(Kinds({GDK_KEY_RELEASE}), Left());
}

// An input method that answers when the field no longer has the focus (it is another
// program, and can take its time)
TEST_F(LinuxEvents, AnInputMethodThatIsLate)
{
	EXPECT_EQ(nullptr, OXTField::getactive());
	char t_letter[] = "a";
	char t_word[] = "\xe6\xbc\xa2\xe5\xad\x97";
	m_screen->IME_OnCommit(nullptr, t_letter);
	m_screen->IME_OnCommit(nullptr, t_word);
}

#endif
