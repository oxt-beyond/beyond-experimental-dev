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

#ifndef	FDATA_H
#define	FDATA_H

#include "dllst.h"

class OXTParagraph;
class OXTField;
class OXTStack;

// In a stack file the highest bit of the card's id of a field's text says that this is a C string, as versions before
// 2.7 wrote it. (An id has 32 bits: see OXTStack::completetextids)
#define COMPACT_PARAGRAPHS 0x80000000

class OXTCdata : public OXTDLlist
{
	// The id of the card that this is for, or 0 when it is for all of them
	uint4 id;
	// Whether 'data' is such a C string, until the paragraphs are asked for
	bool compact;
	void *data;
public:
	OXTCdata();
	OXTCdata(uint4 newid);
	OXTCdata(const OXTCdata &fref);
	OXTCdata(const OXTCdata &fref, OXTField* p_new_owner);
	~OXTCdata();
	IO_stat load(IO_handle stream, OXTObject *parent, uint32_t version);
	IO_stat save(IO_handle stream, Object_type type, uint4 p_part, OXTObject *parent, uint32_t p_version);
	uint4 getid()
	{
		return id;
	}
	void setid(uint4 newid)
	{
		id = newid;
	}
	// Whether the text of a field is still as it was in the file
	bool iscompact(void) const
	{
		return compact;
	}
	// The one in this list that is for that card, or nil
	static OXTCdata *find(OXTCdata *p_list, uint4 p_id);
	// What this list holds for the card with the first id is for the card with the second one from now on. (What is for
	// that one already is from a card that was deleted, and goes)
	static void setcard(OXTCdata *&x_list, uint4 p_from, uint4 p_to);
	OXTParagraph *getparagraphs();
	void setparagraphs(OXTParagraph *&newpar);
	Boolean getset();
	void setset(Boolean newdata);
	void setdata(uintptr_t newdata)
	{
		data = (void *)newdata;
	}
	uintptr_t getdata()
	{
		return (uintptr_t)data;
	}
	OXTCdata *next()
	{
		return (OXTCdata *)OXTDLlist::next();
	}
	OXTCdata *prev()
	{
		return (OXTCdata *)OXTDLlist::prev();
	}
	void totop(OXTCdata *&list)
	{
		OXTDLlist::totop((OXTDLlist *&)list);
	}
	void insertto(OXTCdata *&list)
	{
		OXTDLlist::insertto((OXTDLlist *&)list);
	}
	void appendto(OXTCdata *&list)
	{
		OXTDLlist::appendto((OXTDLlist *&)list);
	}
	void append(OXTCdata *node)
	{
		OXTDLlist::append((OXTDLlist *)node);
	}
	void splitat(OXTCdata *node)
	{
		OXTDLlist::splitat((OXTDLlist *)node);
	}
	OXTCdata *remove(OXTCdata *&list)
	{
		return (OXTCdata *)OXTDLlist::remove((OXTDLlist *&)list);
	}
	
private:
	
	// Clones the data from the given other OXTCdata object, setting the
	// paragraphs of the data to have the given field as the parent object
	// (set to nil for non-field card data).
	void CloneData(const OXTCdata& fref, OXTField* p_new_owner);
};

// The same for all the fields and buttons in this stack
void OXTCdataSetCard(OXTStack *p_stack, uint4 p_from, uint4 p_to);

// What was copied has the text of its fields for the card 0. Where the text is not shared, it is for this card from now on.
// (A copied button comes without the hilite that it has: nothing here looks for that)
void OXTCdataSetCardOfCopy(OXTObject *p_copy, uint4 p_card);

#endif
