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

// What the pointer tool does to one object: it is pressed and selected, moves with the pointer,
// or is sized by a handle, until it is let go; and a new object is drawn with its tool in the
// same way

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "util.h"
#include "sellst.h"
#include "stack.h"
#include "card.h"
#include "oxtcontrol.h"
#include "control-host.h"
#include "controldrag.h"
#include "undolst.h"
#include "graphics_util.h"

#include "scriptflow.h"
#include "globals.h"
#include "inputstate.h"
#include "oxttheme.h"
#include "interface-settings.h"

////////////////////////////////////////////////////////////////////////////////

// What the pointer has hold of. This stays bound to a control that a handler deletes, until the
// button comes up
static OXTControlHandle s_held;

// Where the pointer is on the card of that, or was as the button came up
static OXTPoint s_pointer;

void OXTControlDragStart(OXTControl *p_control)
{
	s_held = p_control;
	OXTControlGetHost()->HoldPointer(p_control->getcard(), p_control);
	p_control->setstate(True, CS_MFOCUSED);
}

bool OXTControlDragIsOn(void)
{
	return s_held.IsBound();
}

void OXTControlDragSetPointer(OXTCard *p_card, int2 p_x, int2 p_y)
{
	if (s_held.IsValid() && s_held->getcard() == p_card)
		s_pointer = OXTPointMake(p_x, p_y);
}

OXTPoint OXTControlDragGetPointer(void)
{
	return s_pointer;
}

void OXTControlDragPause(int2 p_x, int2 p_y)
{
	s_pointer = OXTPointMake(p_x, p_y);
	if (s_held.IsValid())
		s_held->setstate(False, CS_MOVE);
}

void OXTControlDragCopy(const OXTControlHandle& p_copy)
{
	// (A handler of what this sends may delete any of them, or wait until the button is up)
	if (p_copy.IsValid() && OXTControlDragIsOn())
		p_copy->mfocustake(p_copy);

	bool t_is_on = OXTControlDragIsOn();
	if (s_held.IsValid())
		s_held->setstate(False, CS_MFOCUSED);
	s_held = nullptr;
	if (!p_copy.IsValid())
		return;

	p_copy->setstate(True, CS_MOVE);
	if (t_is_on)
	{
		p_copy->setstate(True, CS_MFOCUSED);
		s_held = p_copy;
	}
}

OXTControlHandle OXTControlDragEnd(void)
{
	OXTControlHandle t_held = s_held;
	s_held = nullptr;
	return t_held;
}

void OXTControlDragFinish(const OXTControlHandle& p_control, bool p_send_mouse_up, bool p_release)
{
	// (A handler may have closed it, or the pointer has taken hold of it again)
	if (!p_control.IsValid() || !p_control->getopened() || s_held.IsBoundTo(p_control))
		return;
	// (It does not move while copies are made of it, but gets the mouseUp then)
	if (p_control->getstate(CS_MOVE | CS_SIZE | CS_CREATE) ||
	        (p_send_mouse_up && p_control->getstate(CS_MFOCUSED)))
		OXTKeptControl(p_control)->letgo(p_send_mouse_up, p_release);
}

void OXTControlDragLetGo(uint2 p_which, bool p_release)
{
	if (p_which == Button1)
		OXTControlDragFinish(OXTControlDragEnd(), true, p_release);
}

OXTControlDragByScript::OXTControlDragByScript(void)
{
	m_held = s_held;
	m_pointer = s_pointer;
	s_held = nullptr;
}

OXTControlDragByScript::~OXTControlDragByScript(void)
{
	s_held = m_held;
	s_pointer = m_pointer;
}

////////////////////////////////////////////////////////////////////////////////

void OXTControl::continuesize(int2 x, int2 y)
{
	OXTRectangle newrect = rect;
	if (state & CS_SIZEL)
	{
		int2 rx = newrect.x + newrect.width;
		newrect.x = x - xoffset;
		OXTU_snap(newrect.x);
		if (newrect.x > rx)
			newrect.x = rx;
		newrect.width = rx - newrect.x;
	}
	else
		if (state & CS_SIZER)
		{
			int2 rx = x + xoffset;
			OXTU_snap(rx);
			if (rx - newrect.x < 0)
				newrect.width = 0;
			else
				newrect.width = rx - newrect.x;
		}
	if (state & CS_SIZET)
	{
		int2 ly = newrect.y + newrect.height;
		newrect.y = y - yoffset;
		OXTU_snap(newrect.y);
		if (newrect.y > ly)
			newrect.y = ly;
		newrect.height = ly - newrect.y;
	}
	else
		if (state & CS_SIZEB)
		{
			int2 ly = y + yoffset;
			OXTU_snap(ly);
			if (ly - newrect.y < 0)
				newrect.height = 0;
			else
				newrect.height = ly - newrect.y;
		}
	if (OXTInputGetModifiers() & MS_SHIFT)
	{
		double newaspect, newwidth;
        newwidth = newrect.width != 0 ? (double)newrect.width : 1;
        newaspect = newrect.height / newwidth;

		if (aspect < newaspect)
		{
			int2 newheight;
			newheight = OXTRealToInteger<int2>(newrect.width * aspect);
			if (state & CS_SIZET)
				newrect.y += newrect.height - newheight;
			newrect.height = newheight;
		}
		else
		{
			int2 t_newwidth;
			t_newwidth = OXTRealToInteger<int2>(newrect.height / aspect);
			if (state & CS_SIZEL)
				newrect.x += newrect.width - t_newwidth;
			newrect.width = t_newwidth;
		}
	}
	else if (OXTInputGetModifiers() & MS_MOD1)
	{
		if (newrect.height > newrect.width)
		{
			if (state & CS_SIZET)
				newrect.y += newrect.height - newrect.width;
			newrect.height = newrect.width;
		}
		else
		{
			if (state & CS_SIZEL)
				newrect.x += newrect.width - newrect.height;
			newrect.width = newrect.height;
		}
	}
	mx = x;
	my = y;
	if (mx < newrect.x && state & CS_SIZER)
	{
		state &= ~CS_SIZER;
		state |= CS_SIZEL;
		fliph();
	}
	else
		if (mx > newrect.x + newrect.width && state & CS_SIZEL)
		{
			state &= ~CS_SIZEL;
			state |= CS_SIZER;
			fliph();
		}
	if (my < newrect.y && state & CS_SIZEB)
	{
		state &= ~CS_SIZEB;
		state |= CS_SIZET;
		flipv();
	}
	else
		if (my > newrect.y + newrect.height && state & CS_SIZET)
		{
			state &= ~CS_SIZET;
			state |= CS_SIZEB;
			flipv();
		}
	if (OXTInterfacePaintToolSettings() . centered)
	{
		// OXT-Beyond: the same sums in whole numbers with a sign. A handle
		// dragged past the middle in one move (a fast drag across a small
		// control) made the width or height less than nothing, which wrapped
		// round to about 65,500 pixels; the control now closes up at its
		// middle there, and a drag on from it grows it the other way, as a
		// drag past the other side does without the centered.
		int4 t_x, t_y, t_width, t_height;
		t_x = newrect.x;
		t_width = newrect.width;
		if (rect.x == newrect.x)
			t_x += rect.width - newrect.width;
		t_width += rect.x - t_x;
		if (t_width < 0)
		{
			t_x = rect.x + rect.width / 2;
			t_width = 0;
		}
		t_y = newrect.y;
		t_height = newrect.height;
		if (rect.y == newrect.y)
			t_y += rect.height - newrect.height;
		t_height += rect.y - t_y;
		if (t_height < 0)
		{
			t_y = rect.y + rect.height / 2;
			t_height = 0;
		}
		newrect.x = t_x;
		newrect.width = t_width;
		newrect.y = t_y;
		newrect.height = t_height;
	}

	// MW-2011-08-18: [[ Layers ]] Set the rect.
	layer_setrect(newrect, true);
	
	// MW-2011-10-03: [[ Scrolling ]] Make sure the parent is notified.
	resizeparent();
}

#define SIZE_HANDLE_HIT_TOLERANCE 1

uint2 OXTControl::sizehandles(int2 px, int2 py)
{
	uint2 newstate = 0;
	if (!(flags & F_LOCK_LOCATION))
	{
		OXTRectangle rects[8];
		sizerects(rect, rects);
		int2 i;
		for (i = 7 ; i >= 0 ; i--)
        {
            // Be more forgiving about handle hit detection
            rects[i] = OXTU_reduce_rect(rects[i], -SIZE_HANDLE_HIT_TOLERANCE);
			if (OXTU_point_in_rect(rects[i], px, py))
			{
				if (i < 3)
				{
					newstate |= CS_SIZET;
					yoffset = py - rect.y;
				}
				else
					if (i > 4)
					{
						newstate |= CS_SIZEB;
						yoffset = rect.y + rect.height - py;
					}
				if (i == 0 || i == 3 || i == 5)
				{
					newstate |= CS_SIZEL;
					xoffset = px - rect.x;
				}
				else
					if (i == 2 || i == 4 || i == 7)
					{
						newstate |= CS_SIZER;
						xoffset = rect.x + rect.width - px;
					}
				break;
			}
        }
	}
	return newstate;
}

void OXTControl::start(Boolean canclone)
{
	// A handler of the messages may delete the control
	OXTObjectKeeper t_keeper(this);
	if (message_with_valueref_args(OXTM_mouse_down, OXTSTR("1")) == ES_NORMAL && !OXTExitToTop::IsAsked())
		return;
	OXTExitToTop::SetAsked(false);
	OXTControlGetHost()->SetKeyFocus(getstack(), nil);
	kunfocus();
	
	// (A handler has ungrouped it, and what was in it is selected now)
	if (isungrouped())
		return;

	state |= sizehandles(mx, my);
	if (!(state & CS_SELECTED))
	{
		if (OXTInputGetModifiers() & MS_SHIFT)
			OXTSelectedObjectsAdd(this);
		else
			OXTSelectedObjectsReplace(this);
	}
	else
	{
		if (OXTInputGetModifiers() & MS_SHIFT && sizehandles(mx, my) == 0)
		{
			OXTSelectedObjectsRemove(this);
			return;
		}
		else
		{
			OXTSelectedObjectsBringToFront(this);
		}
	}
	if (OXTInputGetButtons() == 0)
	{
		state &= ~(CS_MOVE | CS_SIZE | CS_CREATE);
	}
	else
	{
		if (canclone)
		{
			if (!(state & CS_SIZE))
			{
				state |= CS_MOVE;
				Boolean hascontrol = IsMacLF()
				                     ? (OXTInputGetModifiers() & MS_MOD1) != 0
				                     : (OXTInputGetModifiers() & MS_CONTROL) != 0;
				Boolean noshift = IsMacLF()
				                  ? !(OXTInputGetModifiers() & (MS_SHIFT | MS_CONTROL))
				                  : !(OXTInputGetModifiers() & (MS_SHIFT | MS_MOD1));
				OXTSelectedObjectsStartMove(mx, my, canclone && hascontrol
				                           && noshift && !(state & CS_SIZE));
			}
			else
			{
				Ustruct *us = new (nothrow) Ustruct(UT_SIZE);
				us->ud.rect = rect;
				OXTUndoForget();
				OXTUndoSave(this, us);
				aspect = rect . height / (double)rect . width;
			}
		}

		// A handler of what this has sent may have taken the pointer away from the control: it has
		// clicked it, or put it into a group. (Or it has left the card, or ended this already)
		if (opened && state & (CS_MOVE | CS_SIZE | CS_CREATE) && OXTInputGetButtons() != 0)
			OXTControlDragStart(this);
	}
	
	// MM-2012-11-06: [[ Property Listener ]]
	if (state & CS_SIZE)
		signallistenerswithmessage(kOXTPropertyChangedMessageTypeResizeControlStarted);
}

// MW-2010-10-15: [[ Bug 9055 ]] 'end' is invoked in cases where we don't want to send
//   mouseUp, the new parameter controls this (default 'true').
void OXTControl::end(bool p_send_mouse_up, bool p_release)
{
	// OXT-Beyond: a graphic resized by hand keeps room for its line. A
	// horizontal or vertical line's rect is as thick as its stroke, and a
	// drag of a handle across it left it with no height (or width): the
	// rect clips the stroke, so the line was not drawn at all and could not
	// be found to be picked again (micmac, openxtalk.org p=27021). When the
	// drag ends, a graphic thinner than its line needs (the rect the engine
	// gives a line whose points are all on one row: its line size, its
	// arrows, its caps) grows to that, about its own middle, in a direction
	// that was being dragged only, and before resizeControl is sent. The
	// drag itself is unchanged (its handles, shift, the centered, a drag
	// past the other side), and so is setting the rect from a script.
	if ((state & CS_SIZE) != 0)
	{
		OXTRectangle t_min;
		if (getminresize(t_min))
		{
			OXTRectangle t_rect = rect;
			if ((state & (CS_SIZET | CS_SIZEB)) != 0 && t_rect.height < t_min.height)
			{
				t_rect.y -= (t_min.height - t_rect.height) / 2;
				t_rect.height = t_min.height;
			}
			if ((state & (CS_SIZEL | CS_SIZER)) != 0 && t_rect.width < t_min.width)
			{
				t_rect.x -= (t_min.width - t_rect.width) / 2;
				t_rect.width = t_min.width;
			}
			if (!OXTU_equal_rect(t_rect, rect))
			{
				layer_setrect(t_rect, true);
				resizeparent();
			}
		}
	}

	uint4 oldstate = state;
	state &= ~(CS_MOVE | CS_SIZE | CS_CREATE);
	if (oldstate & CS_MOVE)
	{
		if (OXTSelectedObjectsEndMove())
			message(OXTM_move_control);
	}
	else if (oldstate & CS_CREATE)
		newmessage();
	else if (oldstate & CS_SIZE)
		message(OXTM_resize_control);

	// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
	layer_redrawall();
	
	if (p_send_mouse_up)
    {
		if (p_release)
            message_with_valueref_args(OXTM_mouse_release, OXTSTR("1"));
        else
            message_with_valueref_args(OXTM_mouse_up, OXTSTR("1"));
    }
	
	// MM-2012-11-06: [[ Property Listener ]]
	if (oldstate & CS_SIZE)
		signallistenerswithmessage(kOXTPropertyChangedMessageTypeResizeControlEnded);
}

// The release has gone to something else: a handler has chosen another tool, or taken the
// pointer away from the control
void OXTControl::letgo(bool p_send_mouse_up, bool p_release)
{
	state &= ~CS_MFOCUSED;
	end(p_send_mouse_up, p_release);
}

void OXTControl::create(int2 x, int2 y)
{
	OXTU_snap(x);
	OXTU_snap(y);
	OXTRectangle trect;
	trect.x = x;
	trect.y = y;
	trect.width = trect.height = OXTminsize;
	setrect(trect);
	mx = x + OXTminsize - 1;
	my = y + OXTminsize - 1;
	state |= CS_MFOCUSED | CS_CREATE;
	start(False);
	mfocus(x, y);
}
