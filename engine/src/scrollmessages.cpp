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

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "globals.h"
#include "lockmessages.h"
#include "oxtcontrol.h"

#include "scrollmessages.h"

#include <vector>

////////////////////////////////////////////////////////////////////////////////

struct OXTScrolled
{
	OXTControlHandle control;
	int4 where;
	OXTObjectHandle because_of;
};

// How many are at work that the messages wait for
static uindex_t s_waits;
static std::vector<OXTScrolled> s_scrolled;
static OXTObjectHandle s_because_of;

////////////////////////////////////////////////////////////////////////////////

Exec_stat OXTScrollMessagesScrolled(OXTControl *p_control, int4 p_where)
{
	if (s_waits == 0)
		return p_control -> message_with_args(OXTM_scrollbar_drag, p_where);

	// (One that would not be sent now is not sent later)
	if (!OXTMessagesAreLocked() && !p_control -> getstate(CS_NO_MESSAGES))
	{
		OXTScrolled t_scrolled = { p_control -> GetHandle(), p_where, s_because_of };
		s_scrolled . push_back(t_scrolled);
	}
	return ES_NORMAL;
}

bool OXTScrollMessagesAreWaiting(void)
{
	return !s_scrolled . empty();
}

void OXTScrollMessagesSend(void)
{
	// (What a handler scrolls comes before the next of these, as it always has)
	std::vector<OXTScrolled> t_scrolled;
	t_scrolled . swap(s_scrolled);
	OXTObjectKeeper t_keeper(nullptr);
	for (size_t i = 0; i < t_scrolled . size(); i++)
		if (t_scrolled[i] . because_of . IsValid())
			t_keeper . keep(t_scrolled[i] . because_of);
	for (size_t i = 0; i < t_scrolled . size(); i++)
		if (t_scrolled[i] . control . IsValid())
			t_scrolled[i] . control -> message_with_args(OXTM_scrollbar_drag, t_scrolled[i] . where);
}

////////////////////////////////////////////////////////////////////////////////

OXTScrollMessagesWait::OXTScrollMessagesWait(void)
{
	s_waits++;
}

OXTScrollMessagesWait::~OXTScrollMessagesWait(void)
{
	if (--s_waits == 0 && OXTScrollMessagesAreWaiting())
		OXTScrollMessagesSend();
}

OXTScrollMessagesBecauseOf::OXTScrollMessagesBecauseOf(OXTObject *p_object)
	: m_was(s_because_of)
{
	s_because_of = p_object;
}

OXTScrollMessagesBecauseOf::~OXTScrollMessagesBecauseOf(void)
{
	s_because_of = m_was;
}

OXTScrollMessagesDoNotWait::OXTScrollMessagesDoNotWait(void)
	: m_waits(s_waits)
{
	s_waits = 0;
}

OXTScrollMessagesDoNotWait::~OXTScrollMessagesDoNotWait(void)
{
	s_waits = m_waits;
}

////////////////////////////////////////////////////////////////////////////////
