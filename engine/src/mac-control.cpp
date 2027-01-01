/* Copyright (C) 2003-2015 LiveCode Ltd.

This file is part of LiveCode.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

/* Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
   (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
   Seth Morrow (2026); its Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "oxtcontrol.h"
#include "stack.h"
#include "uidc.h"

#include "globals.h"

////////////////////////////////////////////////////////////////////////////////

// Before OS X 10.10 a default button pulsed and a progress bar moved. For that they were
// drawn again at every tick of a timer, which is not done any more. The ticks are still
// there for as long as the control can be seen: each one ends a "wait for messages", and a
// script may need that without knowing it
void OXTControl::posttick(OXTNameRef p_message, uint4 p_delay)
{
	if (m_tick_posted)
		return;
	m_tick_posted = true;
	OXTscreen -> addtimer(this, p_message, p_delay);
}

void OXTControl::tick(OXTNameRef p_message, uint4 p_delay, bool p_again)
{
	m_tick_posted = false;
	if (opened == 0 || !p_again || !isvisible())
		return;
	if (getstack() -> isvisible() && !getstack() -> isiconic())
		posttick(p_message, p_delay);
	else
		// (the ticks go on when the control is drawn again)
		layer_redrawall();
}

////////////////////////////////////////////////////////////////////////////////
