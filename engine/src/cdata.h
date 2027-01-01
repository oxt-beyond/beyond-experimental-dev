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

#define COMPACT_PARAGRAPHS 0x80000000

class OXTCdata : public OXTDLlist
{
	uint4 id;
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
		return (id & ~COMPACT_PARAGRAPHS);
	}
	void setid(uint4 newid)
	{
		id = newid | (id & COMPACT_PARAGRAPHS);
	}
	// Whether the text of a field is still as it was in the file
	bool iscompact(void) const
	{
		return (id & COMPACT_PARAGRAPHS) != 0;
	}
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

#endif
