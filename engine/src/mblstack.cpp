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


#include "dispatch.h"
#include "stack.h"
#include "mblstack.h"
#include "card.h"
#include "group.h"
#include "image.h"
#include "field.h"
#include "stacklst.h"
#include "cardlst.h"
#include "sellst.h"
#include "handler.h"
#include "oxterror.h"
#include "param.h"
#include "util.h"
#include "player.h"
#include "visual.h"
#include "tilecache.h"

#include "mbldc.h"
#include "region.h"

#include "globals.h"
#include "currentstacks.h"
#include "redraw.h"

#include "resolution.h"

OXTStackWindow *OXTStackWindow::Create(OXTStack& p_stack)
{
	return new (nothrow) OXTMobileStackWindow(p_stack);
}

void OXTMobileStackWindow::Make(void)
{
	// IM-2014-07-21: [[ Bug 12860 ]] Initialize window backing scale to the pixel scale
	m_stack.view_setbackingscale(OXTResGetPixelScale());

	// For now, we just use the OXTStack* as the window handle...
	m_handle = (Window)&m_stack;

	// And by default don't draw anything
	m_stack.setextendedstate(true, ECS_DONTDRAW);
}

// MW-2014-03-14: [[ Bug 11813 ]] The stack is its own window, also when it has taken that of
//   another one.
void OXTMobileStackWindow::Take(OXTStackWindow& x_other)
{
	OXTStackWindow::Take(x_other);
	m_handle = (Window)&m_stack;
}

void OXTMobileStackWindow::LeaveScreen(void)
{
	static_cast<OXTScreenDC *>(OXTscreen)->close_window((Window)&m_stack);
}

void OXTMobileStackWindow::DoOpen(bool p_override)
{
	static_cast<OXTScreenDC *>(OXTscreen)->open_window(m_handle);
}

void OXTMobileStackWindow::DoClose(void)
{
	LeaveScreen();
}

void OXTMobileStackWindow::DoRaise(void)
{
	static_cast<OXTScreenDC *>(OXTscreen)->open_window(m_handle);
}

void OXTMobileStackWindow::DoTakeKeyboard(void)
{
	static_cast<OXTScreenDC *>(OXTscreen)->focus_window(m_handle);
}

OXTRectangle OXTMobileStackWindow::GetRectWithFrame(OXTGAffineTransform& x_transform) const
{
	return m_stack.view_getrect();
}

// IM-2013-09-30: [[ FullscreenMode ]] Mobile version of setgeom now calls view methods
void OXTStack::setgeom(void)
{
	if (!opened)
		return;
	
	// IM-2013-10-03: [[ FullscreenMode ]] Use view methods to get / set the stack viewport
	// IM-2013-10-14: [[ FullscreenMode ]] Compare the new rect with the stack's existing rect
	OXTRectangle t_old_rect;
	t_old_rect = rect;
	
	rect = view_setstackviewport(rect);
	
	state &= ~CS_NEED_RESIZE;
	
	// IM-2013-10-03: [[ FullscreenMode ]] Return values from view methods are
	// in stack coords so don't need to transform
	if (t_old_rect.x != rect.x || t_old_rect.y != rect.y || t_old_rect.width != rect.width || t_old_rect.height != rect.height)
		resize(t_old_rect.width, t_old_rect.height);
	
}

////////////////////////////////////////////////////////////////////////////////

// IM-2014-01-30: [[ HiDPI ]] Platform wrapper converts logical to screen coords
void OXTMobileStackWindow::Draw(OXTRegionRef p_dirty_region)
{
	OXTRegionRef t_scaled_region;
	t_scaled_region = nil;
	
	OXTRegionRef t_screen_region;
	t_screen_region = nil;
	
	OXTGFloat t_scale;
	t_scale = OXTScreenDC::logicaltoscreenscale();
	
	if (t_scale != 1.0)
	{
		/* UNCHECKED */ OXTRegionTransform(p_dirty_region, OXTGAffineTransformMakeScale(t_scale, t_scale), t_scaled_region);
		t_screen_region = t_scaled_region;
	}
	else
		t_screen_region = p_dirty_region;
	
	DrawOnScreen(t_screen_region);
	
	if (t_scaled_region != nil)
		OXTRegionDestroy(t_scaled_region);
}

////////////////////////////////////////////////////////////////////////////////

void OXTEffectsToAnotherStack::begin(OXTStack *p_stack)
{
	OXTStack *t_shown = static_cast<OXTScreenDC *>(OXTscreen)->getshownstack();
	if (!OXTEffectsAreWaiting() || p_stack == t_shown)
		return;

	// (With nothing on the screen there is no picture, and the effects end at once)
	if (t_shown == nil)
		t_shown = OXTDefaultStackGet();
	t_shown->snapshotwindow(t_shown->getcurcard()->getrect());
	p_stack->takewindowsnapshot(t_shown);

	// An open stack forgets the effects that are waiting when it goes to a card while
	// the screen is locked, and so does one that goes to another card as it opens
	m_stack = p_stack;
	m_effects = OXTEffectsTake();
	OXTRedrawLockScreen();
}

void OXTEffectsToAnotherStack::finish(bool p_failed)
{
	if (m_effects == nil)
		return;

	OXTRedrawUnlockScreen();

	// (Those that a handler has asked for in the meantime are shown after them)
	OXTEffectList *t_later = OXTEffectsTake();
	OXTEffectsAdd(m_effects);
	OXTEffectsAdd(t_later);
	m_effects = nil;

	if (m_stack->isdeleted())
		return;

	// A handler may have gone on to yet another stack
	OXTStack *t_front = OXTOpenStacksGet(0);
	if (t_front == nil || (p_failed && t_front == static_cast<OXTScreenDC *>(OXTscreen)->getshownstack() && t_front != m_stack))
	{
		OXTEffectsForget();
		return;
	}
	if (t_front != m_stack)
		t_front->takewindowsnapshot(m_stack);

	OXTObjectKeeper t_keeper(t_front);

	// An open stack comes to the front at the next update of the screen only, and until
	// then nothing of it is drawn
	// MW-2011-10-17: [[ Bug 9811 ]] Make sure we configure the new card now.
	OXTRedrawDisableScreenUpdates();
	if (t_front->getflag(F_VISIBLE))
		t_front->getstackwindow() . Raise();
	t_front->view_configure(True);
	OXTRedrawEnableScreenUpdates();

	Boolean t_abort;
	if (!t_front->isdeleted())
		t_front->effectrect(t_front->getcurcard()->getrect(), t_abort);
}

////////////////////////////////////////////////////////////////////////////////
