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

#include "controldrag.h"
#include "globals.h"
#include "graphics_util.h"
#include "oxtcontrol.h"
#include "selectedobjects.h"
#include "sellst.h"
#include "undolst.h"
#include "util.h"

////////////////////////////////////////////////////////////////////////////////

// The pointer tool drags what is selected, or copies of it.

typedef OXTSelectedObjectsList Objects;

// The drag: where it began, and where the pointer was last
static OXTPoint s_move_start;
static OXTPoint s_move_last;
static bool s_move_with_copies;

void OXTSelectedObjectsInitializeMove(void)
{
	s_move_start = s_move_last = OXTPointMake(0, 0);
	s_move_with_copies = false;
}

////////////////////////////////////////////////////////////////////////////////

// The controls among them: not a card or a stack, which are not dragged when a handler selects
// them meanwhile
static Objects controls(void)
{
	Objects& t_selected = OXTSelectedObjectsGetList();
	OXTSelectedObjectsForgetDeleted();
	Objects t_controls;
	for (size_t i = 0; i < t_selected . size(); i++)
		if (t_selected[i] -> gettype() >= CT_GROUP)
			t_controls . push_back(t_selected[i]);
	return t_controls;
}

// Makes a copy of each, and the copies are what is selected then. Gives the copy of an object,
// or nil. (A handler of the messages may delete any of them)
static OXTControl *copyall(OXTControl *p_object)
{
	OXTSelectedObjectsSortByLayer();
	Objects t_objects = controls();
	OXTSelectedObjectsClear(false);

	OXTControlHandle t_copy_of_object;
	for (size_t i = 0; i < t_objects . size(); i++)
	{
		if (!t_objects[i] . IsValid() || !t_objects[i] -> hasroomforcopy())
			continue;

		OXTControl *t_copy = t_objects[i] . GetAs<OXTControl>() -> clone(True, OP_NONE, false);
		if (t_copy -> isdeleted() || !t_objects[i] . IsValid())
			continue;
		if (t_objects[i] . IsBoundTo(p_object))
			t_copy_of_object = t_copy -> GetHandle();
		t_objects[i] -> deselect();
		OXTSelectedObjectsAddQuietly(t_copy);
	}

	if (t_copy_of_object . IsValid())
		t_copy_of_object -> message(OXTM_selected_object_changed);
	return t_copy_of_object . IsValid() ? t_copy_of_object . Get() : nil;
}

// Makes a copy of each, and the pointer drags the copies from here on
static void dragcopies(OXTControl *p_first, int2 p_x, int2 p_y)
{
	// A handler of what the copies send may wait. The pointer goes on then, or the button comes up
	OXTControlDragPause(p_x, p_y);
	OXTControlHandle t_copy(copyall(p_first));
	if (t_copy . IsValid())
		t_copy -> setflag(False, F_LOCK_LOCATION);
	OXTControlDragCopy(t_copy);
	if (!t_copy . IsValid())
		return;

	OXTPoint t_pointer = OXTControlDragGetPointer();
	OXTSelectedObjectsContinueMove(t_pointer . x, t_pointer . y);
	if (!OXTControlDragIsOn())
		OXTControlDragFinish(t_copy, false, false);
}

void OXTSelectedObjectsStartMove(int2 p_x, int2 p_y, bool p_with_copies)
{
	s_move_with_copies = p_with_copies;
	s_move_start = s_move_last = OXTPointMake(p_x, p_y);
}

void OXTSelectedObjectsContinueMove(int2 p_x, int2 p_y)
{
	// (What a widget does as it moves may delete another)
	Objects t_objects = controls();
	if (t_objects . empty())
	{
		// What a handler selects from here on begins to move here
		s_move_start = s_move_last = OXTPointMake(p_x, p_y);
		return;
	}

	int2 t_moved_x = s_move_last . x - s_move_start . x;
	int2 t_moved_y = s_move_last . y - s_move_start . y;
	for (size_t i = 0; i < t_objects . size(); i++)
	{
		if (!t_objects[i] . IsValid())
			continue;

		OXTControl *t_control = t_objects[i] . GetAs<OXTControl>();
		OXTRectangle t_start_rect = t_control -> getrect();
		t_start_rect . x -= t_moved_x;
		t_start_rect . y -= t_moved_y;
		OXTRectangle t_rect = t_start_rect;
		t_rect . x += p_x - s_move_start . x;
		t_rect . y += p_y - s_move_start . y;

		// The first one snaps to the grid, and the others keep their distance to it
		if (i == 0)
		{
			OXTU_snap(t_rect . x);
			OXTU_snap(t_rect . y);
			if (s_move_with_copies &&
				(t_rect . x != t_control -> getrect() . x || t_rect . y != t_control -> getrect() . y))
			{
				s_move_with_copies = false;
				dragcopies(t_control, p_x, p_y);
				return;
			}
			p_x = s_move_start . x + (t_rect . x - t_start_rect . x);
			p_y = s_move_start . y + (t_rect . y - t_start_rect . y);
		}
		if (t_control -> moveable())
		{
			// IM-2016-09-27: [[ Bug 17779 ]] Change to always calling layer_setrect, which invalidates selection handles if required.
			t_control -> layer_setrect(t_rect, false);
			if (t_objects[i] . IsValid())
				t_control -> resizeparent();
		}
	}
	s_move_last = OXTPointMake(p_x, p_y);
}

bool OXTSelectedObjectsEndMove(void)
{
	int2 t_moved_x = s_move_last . x - s_move_start . x;
	int2 t_moved_y = s_move_last . y - s_move_start . y;

	// (A handler of undoChanged may select something else)
	Objects t_moved = controls();
	if (t_moved . empty() || (t_moved_x == 0 && t_moved_y == 0))
		return false;

	OXTUndoForget();
	for (size_t i = 0; i < t_moved . size(); i++)
	{
		if (!t_moved[i] . IsValid())
			continue;
		Ustruct *t_state = new (nothrow) Ustruct(UT_MOVE);
		t_state -> ud . deltas . x = t_moved_x;
		t_state -> ud . deltas . y = t_moved_y;
		OXTUndoSave(t_moved[i], t_state);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////
