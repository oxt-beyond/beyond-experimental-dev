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
   Tom Perry (2026); its Git history and CHANGELOG.md say what changed. */

#include "osxprefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "dispatch.h"
#include "stack.h"
#include "card.h"
#include "group.h"
#include "player.h"
#include "field.h"
#include "stacklst.h"
#include "cardlst.h"
#include "sellst.h"
#include "mcerror.h"
#include "util.h"
#include "param.h"

#include "globals.h"
#include "mode.h"
#include "image.h"
#include "redraw.h"
#include "license.h"
#include "context.h"
#include "region.h"

#include "graphicscontext.h"
#include "resolution.h"

////////////////////////////////////////////////////////////////////////////////

MCStack *MCStack::findstackd(Window w)
{
	if (w == NULL)
		return NULL;
	
	if (w == window)
		return this;
	if (substacks != NULL)
	{
		MCStack *tptr = substacks;
		do
		{
			if (w == tptr->window)
				return tptr;
			tptr = (MCStack *)tptr->next();
		}
		while (tptr != substacks);
	}
	return NULL;
}

void MCStack::setsizehints()
{
}

void MCStack::sethints(void)
{
}

// MW-2011-09-12: [[ MacScroll ]] This is called to apply the Mac menu scroll. It
//   causes the stack to be shrunk and the content to be shifted up.
void MCStack::applyscroll(void)
{
	int32_t t_new_scroll;
	t_new_scroll = getnextscroll(false);
	
	// If the scroll isn't changing, do nothing.
	if (t_new_scroll == m_scroll)
		return;
	
    // dirty the current view
	dirtyall();
    
    // Otherwise, set the scroll back to the unmolested version.
	rect . height += m_scroll;
	
	// Update the scroll value.
	m_scroll = t_new_scroll;
	
	// Update the rect...
	rect . height -= t_new_scroll;
	
	// Make sure window contents reflects the new scroll.
	syncscroll();
	
	// IM-2013-10-11: [[ FullscreenMode ]] Trigger redraw of stack after scroll changes
	dirtyall();
}

// MW-2011-09-12: [[ MacScroll ]] This is called to clear any currently applied
//   Mac menu scroll.
void MCStack::clearscroll(void)
{
	if (m_scroll == 0)
		return;
	
	// Set the rect back.
	rect . height += m_scroll;

	// Reset the scroll.
	m_scroll = 0;
	
	// Make sure window contents reflects the new scroll.
	syncscroll();
}

void MCStack::platform_openwindow(Boolean p_override)
{
	if (MCModeMakeLocalWindows() && window != NULL)
	{
		MCscreen -> openwindow(window, p_override);
	}
}

void MCStack::redrawicon()
{
}

void MCStack::enablewindow(bool p_enable)
{
}

////////////////////////////////////////////////////////////////////////////////

bool MCStack::configure_window_buffer()
{
	return true;
}

void MCStack::release_window_buffer()
{
}

////////////////////////////////////////////////////////////////////////////////
