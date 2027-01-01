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
#include "parsedef.h"
#include "objdefs.h"


#include "object.h"
#include "undolst.h"

#include "card.h"
#include "oxtcontrol.h"
#include "field.h"
#include "paragraf.h"
#include "sellst.h"
#include "stack.h"
#include "uidc.h"

#include "globals.h"
#include "currentstacks.h"
#include "lockmessages.h"

#include <vector>

////////////////////////////////////////////////////////////////////////////////

struct OXTUndoRecord
{
	OXTObject *object;
	Ustruct *state;
	// Which one it is
	uint32_t id;
};

typedef std::vector<OXTUndoRecord> OXTUndoRecords;

// What an undo is at. The records are in here meanwhile, so that what a handler of its
// messages does has a list of its own.
struct OXTUndoing
{
	// Those that come next, and those that have been undone
	OXTUndoRecords waiting;
	OXTUndoRecords undone;
	// What a handler has done meanwhile, when that has been undone too
	OXTUndoRecords taken_back;
	// The object of the one that is being undone, or nil when its record is no use any more
	OXTObject *current;
	// The undo that has sent the message in which this one was asked for
	OXTUndoing *outer;
};

static OXTUndoRecords s_records;
static uint32_t s_last_id;
static bool s_undone;
static OXTUndoing *s_undoing;

////////////////////////////////////////////////////////////////////////////////

void OXTFieldFreeParagraphs(OXTParagraph *&x_paragraphs)
{
	while (x_paragraphs != NULL)
		delete x_paragraphs->remove(x_paragraphs);
}

static void freerecord(const OXTUndoRecord& p_record)
{
	Ustruct *t_state = p_record . state;
	p_record . object -> freeundo(t_state);
	switch (t_state -> type)
	{
	case UT_DELETE:
		// Only the record had it. It goes as any other that is deleted: what frees the
		// record can be a handler of a message that it, or a control in it, is being sent
		p_record . object -> scheduledelete();
		break;
	case UT_DELETE_TEXT:
	case UT_REPLACE_TEXT:
	case UT_TYPE_TEXT:
	case UT_MOVE_TEXT:
		OXTFieldFreeParagraphs(t_state -> ud . text . data);
		break;
	default:
		break;
	}
	delete t_state;
}

// Free all of them, or every one of an object: it can have more than one, as deletetext, for
//   a text drag out of a field, adds its record to the list as it stands. The record left
//   behind pointed at the freed field once its stack was deleted, and the next keystroke in
//   any field, which frees the list, crashed (openxtalk.org, October 2026,
//   p=25397). Each is out of the list when it is freed, and the search starts again then: a
//   control that goes with its record takes others with it.
static void freerecords(OXTUndoRecords& x_records, OXTObject *p_object = nil)
{
	size_t i = 0;
	while (i < x_records . size())
	{
		if (p_object != nil && x_records[i] . object != p_object)
		{
			i++;
			continue;
		}

		OXTUndoRecord t_record = x_records[i];
		x_records . erase(x_records . begin() + i);
		freerecord(t_record);
		i = 0;
	}
}

void OXTUndoInitialize(void)
{
	s_records . clear();
	s_last_id = 0;
	s_undone = false;
	s_undoing = nil;
}

void OXTUndoFinalize(void)
{
	OXTUndoForget();
}

////////////////////////////////////////////////////////////////////////////////

bool OXTUndoSave(OXTObject *p_object, Ustruct *p_state)
{
	OXTUndoRecord t_record = { p_object, p_state, ++s_last_id };
	s_records . push_back(t_record);
	s_undone = false;

	if (OXTDefaultStackGet() != nil)
		OXTDefaultStackGet() -> getcurcard() -> message(OXTM_undo_changed);

	for (size_t i = 0; i < s_records . size(); i++)
		if (s_records[i] . id == t_record . id)
			return true;
	return false;
}

void OXTUndoForget(void)
{
	freerecords(s_records);
}

void OXTUndoForgetObject(OXTObject *p_object)
{
	freerecords(s_records, p_object);
	for (OXTUndoing *t_undoing = s_undoing; t_undoing != nil; t_undoing = t_undoing -> outer)
	{
		freerecords(t_undoing -> waiting, p_object);
		freerecords(t_undoing -> undone, p_object);
		freerecords(t_undoing -> taken_back, p_object);
		if (t_undoing -> current == p_object)
			t_undoing -> current = nil;
	}
}

Ustruct *OXTUndoGetState(OXTObject *p_object)
{
	if (s_records . empty() || s_records . front() . object != p_object)
		return nil;
	return s_records . front() . state;
}

bool OXTUndoIsUndone(void)
{
	return s_undone;
}

////////////////////////////////////////////////////////////////////////////////

// Whether what a deleted control was on, its stack, card and groups, is still there: the
// control can only come back then, or go once more
static bool canundo(const OXTUndoRecord& p_record)
{
	Undo_type t_type = p_record . state -> type;
	if (t_type != UT_DELETE && t_type != UT_REPLACE)
		return true;

	OXTObject *t_owner = p_record . object -> getparent();
	while (t_owner != nil && !t_owner -> isdeleted() && t_owner -> gettype() != CT_STACK)
		t_owner = t_owner -> getparent();
	return t_owner != nil && !t_owner -> isdeleted();
}

// Undo the records that there are now, and put them in the other list
static void undorecords(OXTUndoing& x_undoing, OXTUndoRecords& x_undone)
{
	if (s_records . empty())
		return;
	x_undoing . waiting . swap(s_records);

	// The layer of a deleted control is the one it had when those before it were gone
	// already. So they come back the other way round, and the list stays in the order in
	// which they went. (With all else, what was undone last comes first the next time)
	Undo_type t_type = x_undoing . waiting . front() . state -> type;
	bool t_controls_return = t_type == UT_DELETE;
	bool t_controls_go = t_type == UT_REPLACE;

	while (!x_undoing . waiting . empty())
	{
		OXTUndoRecords::iterator t_next = x_undoing . waiting . begin();
		if (t_controls_return)
			t_next = x_undoing . waiting . end() - 1;
		OXTUndoRecord t_record = *t_next;
		x_undoing . waiting . erase(t_next);

		if (!canundo(t_record))
		{
			freerecord(t_record);
			continue;
		}

		OXTObjectKeeper t_keeper(t_record . object);
		x_undoing . current = t_record . object;
		t_record . object -> undo(t_record . state);
		bool t_of_use = x_undoing . current != nil;
		x_undoing . current = nil;

		if (!t_of_use)
			freerecord(t_record);
		else if (t_controls_go)
			x_undone . push_back(t_record);
		else
			x_undone . insert(x_undone . begin(), t_record);
	}

	if (!t_controls_return)
		return;

	// The controls that are back are selected, in that order
	for (size_t i = 0; i < x_undone . size(); i++)
	{
		OXTObject *t_control = x_undone[i] . object;
		if (t_control -> isdeleted())
			continue;

		{
			OXTMessagesLocked t_locked;
			OXTSelectedObjectsAdd(t_control);
		}
		OXTscreen -> delaymessage(t_control, OXTM_selected_object_changed);
	}
}

bool OXTUndoPerform(void)
{
	if (s_records . empty())
		return false;

	OXTUndoing t_undoing;
	t_undoing . current = nil;
	t_undoing . outer = s_undoing;
	s_undoing = &t_undoing;
	bool t_undone = !s_undone;

	undorecords(t_undoing, t_undoing . undone);

	// What a handler of the messages has done that can be undone is undone too, so that
	// the next time things are done again where they were. (When a handler does something
	// then too, it stays: this would never end)
	if (!s_undone)
		undorecords(t_undoing, t_undoing . taken_back);
	freerecords(t_undoing . taken_back);
	OXTUndoForget();

	s_undoing = t_undoing . outer;
	s_records . swap(t_undoing . undone);
	s_undone = t_undone;
	return true;
}

////////////////////////////////////////////////////////////////////////////////
