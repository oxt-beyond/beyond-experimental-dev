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
#include "parsedef.h"
#include "filedefs.h"
#include "objdefs.h"
#include "oxtio.h"

#include "object.h"
#include "stack.h"
#include "cdata.h"
#include "button.h"
#include "field.h"
#include "paragraf.h"
#include "nomemory.h"

OXTCdata::OXTCdata() :
  id(0),
  compact(false),
  data(nil)
{
}

OXTCdata::OXTCdata(const OXTCdata &cref) :
  OXTDLlist(cref)
{
	// Ensure that the paragraphs of the cloned data have their parent field
	// set to nil - this will catch attempts to use them without properly
	// setting the parent first.
	CloneData(cref, nil);
}

OXTCdata::OXTCdata(const OXTCdata& cref, OXTField* p_new_owner) :
  OXTDLlist(cref)
{
	CloneData(cref, p_new_owner);
}

void OXTCdata::CloneData(const OXTCdata& cref, OXTField* p_new_owner)
{
	id = cref.id;
	compact = cref.compact;
	if (cref.data != NULL && cref.data != (void *)1)
	{
		if (compact)
		{
			// OXT-Beyond: the compact text is a C string from the C heap
			//   (IO_read_cstring_legacy), as is this copy of it; it was a
			//   strclone (new[]) and freed with delete
			// (Without the memory for it this field is empty)
			char *t_copy = nil;
			OXTOrTellScript(OXTCStringClone((const char *)cref.data, t_copy));
			data = t_copy;
		}
		else
		{
			OXTParagraph *paragraphs = NULL;
			OXTParagraph *tptr = (OXTParagraph *)cref.data;
			do
			{
				// (As much of the text as there is memory for)
				if (!OXTOrTellScript(OXTMemoryHasRoom()))
					break;

				// Clone the paragraph
				// (Or one without text if there is no memory for that)
				OXTParagraph *newparagraph = new (nothrow) OXTParagraph(*tptr);
				newparagraph->setparent(p_new_owner);
				
				newparagraph->appendto(paragraphs);
				tptr = (OXTParagraph *)tptr->next();
			}
			while (tptr != cref.data);
			data = paragraphs;
		}
	}
	else
		data = cref.data;
}

OXTCdata::OXTCdata(uint4 newid)
{
	id = newid;
	compact = false;
	data = NULL;
}

OXTCdata::~OXTCdata()
{
	if (data != NULL && data != (void *)1)
	{
		if (compact)
			OXTMemoryDeallocate(data);
		else
		{
			OXTParagraph *paragraphs = (OXTParagraph *)data;
			while (paragraphs != NULL)
			{
				OXTParagraph *pptr = (OXTParagraph *)paragraphs->remove
				                    (paragraphs);
				delete pptr;
			}
		}
	}
}

OXTParagraph *OXTCdata::getparagraphs()
{
	OXTParagraph *paragraphs;
	if (compact)
	{
		paragraphs = NULL;
		// OXT-Beyond: An empty string is read as nil. With no string there is no
		//   paragraph: the field is empty, as below. Lines with nothing in them
		//   are none either.
		char *t_next = (char *)data;
		while (t_next != NULL && *(t_next += strspn(t_next, "\n")) != '\0')
		{
			OXTParagraph *tpgptr = new (nothrow) OXTParagraph;
			tpgptr->appendto(paragraphs);
			char *eptr = t_next;
			t_next += strcspn(t_next, "\n");
			if (*t_next != '\0')
				*t_next++ = '\0';
			// (With the NUL after it, as ever)
			uindex_t l = OXTCStringLength(eptr) + 1;
			OXTAutoStringRef t_string;
			OXTOrTellScript(OXTStringCreateWithNativeChars((const char_t *)eptr, l, &t_string) &&
							tpgptr->settext(*t_string));
		}
		OXTMemoryDeallocate(data);
		data = paragraphs;
		compact = false;
	}
	if (data == NULL)
		data = paragraphs = new (nothrow) OXTParagraph;
	else
		paragraphs = (OXTParagraph *)data;
	return paragraphs;
}

void OXTCdata::setparagraphs(OXTParagraph *&newpar)
{
	compact = false;
	data = newpar;
}

Boolean OXTCdata::getset()
{
	return data != NULL;
}

void OXTCdata::setset(Boolean newset)
{
	data = (void *)(newset != 0);
}

////////////////////////////////////////////////////////////////////////////////

OXTCdata *OXTCdata::find(OXTCdata *p_list, uint4 p_id)
{
	OXTCdata *t_data = p_list;
	if (t_data != nil)
		do
		{
			if (t_data->id == p_id)
				return t_data;
			t_data = t_data->next();
		}
		while (t_data != p_list);
	return nil;
}

void OXTCdata::setcard(OXTCdata *&x_list, uint4 p_from, uint4 p_to)
{
	OXTCdata *t_left = find(x_list, p_to);
	if (t_left != nil)
		delete t_left->remove(x_list);
	OXTCdata *t_data = find(x_list, p_from);
	if (t_data != nil)
		t_data->setid(p_to);
}

struct OXTCdataCardVisitor: public OXTObjectVisitor
{
	uint4 from;
	uint4 to;

	bool OnField(OXTField *p_field)
	{
		OXTCdata::setcard(p_field->getcdata(), from, to);
		return true;
	}

	bool OnButton(OXTButton *p_button)
	{
		OXTCdata::setcard(p_button->getcdata(), from, to);
		return true;
	}
};

void OXTCdataSetCard(OXTStack *p_stack, uint4 p_from, uint4 p_to)
{
	OXTCdataCardVisitor t_visitor;
	t_visitor . from = p_from;
	t_visitor . to = p_to;
	p_stack->visit(VISIT_STYLE_DEPTH_FIRST, 0, &t_visitor);
}

struct OXTCdataCopyVisitor: public OXTObjectVisitor
{
	uint4 card;

	bool OnField(OXTField *p_field)
	{
		if (!p_field->getflag(F_SHARED_TEXT))
		{
			OXTCdata *t_data = p_field->getcarddata(0);
			if (t_data != nil)
				t_data->setid(card);
		}
		return true;
	}
};

void OXTCdataSetCardOfCopy(OXTObject *p_copy, uint4 p_card)
{
	OXTCdataCopyVisitor t_visitor;
	t_visitor . card = p_card;
	p_copy->visit(VISIT_STYLE_DEPTH_LAST, 0, &t_visitor);
}
