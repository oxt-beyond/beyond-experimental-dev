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


#include "exec.h"
#include "sellst.h"
#include "undolst.h"
#include "stack.h"
#include "card.h"
#include "cdata.h"
#include "field.h"
#include "OXTBlock.h"
#include "paragraf.h"
#include "line.h"
#include "segment.h"
#include "scrolbar.h"
#include "control-host.h"
#include "oxterror.h"
#include "util.h"
#include "date.h"
#include "font.h"
#include "styledtext.h"
#include "cmds.h"
#include "redraw.h"
#include "scrollmessages.h"

#include "graphics_util.h"
#include "globals.h"
#include "scriptresult.h"
#include "inputstate.h"
#include "clipboard.h"
#include "dragdrop.h"
#include "nomemory.h"

#include <algorithm>

const char * const OXTliststylestrings[] =
{
	"",
	"disc",
	"circle",
	"square",
	"decimal",
	"lower latin",
	"upper latin",
	"lower roman",
	"upper roman",
	"skip",
	nil
};

Exec_stat OXTField::sort(OXTExecContext &ctxt, uint4 parid, Chunk_term type,
                        Sort_type dir, Sort_type form, OXTExpression *by)
{
	OXTScrollMessagesWait t_wait;

	if (flags & F_SHARED_TEXT)
        parid = 0;
    else if (parid == 0)
        parid = getcard()->getid();
    
    // SN-2014-09-17: [[ Bug 13461 ]] We might get CT_FIELD as a chunk type.
    if (type == CT_FIELD)
        type = CT_PARAGRAPH;

    // SN-2014-09-17: [[ Bug 13461 ]] CT_LINE and CT_PARAGRAPH are equivalent in
    // the way they don't modify the content of the paragraphs
	// OXT-Beyond: (a function that says what to sort by can delete the field)
	OXTObjectHandle t_there(this);
	
	if (type != CT_PARAGRAPH && type != CT_LINE)
	{
		// MW-2012-02-21: [[ FieldExport ]] Use the new text export method.
        OXTAutoStringRef t_text_string, t_sorted;
		if (!exportastext(parid, 0, INT32_MAX, &t_text_string) ||
			!OXTStringsExecSortContainer(ctxt, *t_text_string, type, dir, form, by, &t_sorted) ||
            !t_there.IsValid())
            return ES_ERROR;
        
        return settext(parid, *t_sorted, False);
	}

    OXTAutoArrayZeroedNonPod<OXTSortnode> items;
	uint4 nitems = 0;
    auto t_get_lines = [this, parid](void) -> OXTParagraph * {
        if (opened && parid == 0)
            return paragraphs;
        return getcarddata(fdata, parid, True)->getparagraphs();
    };
    // (A field can have more lines than there is memory to list)
    auto t_list_lines = [](OXTParagraph *p_first, OXTAutoArray<OXTParagraph *>& x_lines) -> bool {
        OXTParagraph *tpgptr = p_first;
        do
        {
            if (!x_lines.Push(tpgptr))
                return false;
            tpgptr = tpgptr->next();
        }
        while (tpgptr != p_first);
        return true;
    };
	OXTParagraph *pgptr = t_get_lines();
	OXTAutoArray<OXTParagraph *> t_lines;
    
    // MW-2008-02-29: [[ Bug 5763 ]] The crash report seems to suggest a problem with
    //   a NULL-pointer access on a paragraph - this is the only place I can see this
    //   happening, so we will guard against it.
    if (pgptr != NULL)
    {
        // OXT-Beyond: all of the lines before the first is asked about, as a
        //   function that says what to sort by can change the text of the field
        if (!t_list_lines(pgptr, t_lines))
            return ES_ERROR;
        uindex_t t_line_count = t_lines.Size();
        OXTAutoStringRefArray t_strings;
        if (!t_strings.New(t_line_count) || !items.Extend(t_line_count))
            return ES_ERROR;
        for (uindex_t i = 0; i < t_line_count; i++)
            if (!OXTStringCopy(t_lines[i]->GetInternalStringRef(), t_strings[i]))
                return ES_ERROR;
        
        extern void OXTStringsSortAddItem(OXTExecContext &ctxt, OXTSortnode *items, uint4 &nitems, int form, OXTValueRef p_input, OXTExpression *by, OXTErrorKeyCapture *p_capture);
        
        // QC 24321: when the sort ends in an error, the first failing
        // key's lines are added to it (oxterror.h)
        OXTErrorKeyCapture t_capture;
        for (uindex_t i = 0; i < t_line_count; i++)
        {
            // (an empty line at the end stays there)
            if (i + 1 == t_line_count && OXTStringIsEmpty(t_strings[i]))
                break;
            OXTStringsSortAddItem(ctxt, items.Ptr(), nitems, form, t_strings[i], by, by != nil ? &t_capture : nil);
            items[nitems - 1].data = (void *)t_lines[i];
        }
        t_capture . Finish(ctxt);
    }
    
    // OXT-Beyond: when a function has changed which lines there are, those that
    //   are gone are left out, and those that are new stay behind the others
    if (!t_there.IsValid())
        return ES_ERROR;
    if (by != NULL && pgptr != NULL)
    {
        OXTAutoArray<OXTParagraph *> t_lines_now;
        pgptr = t_get_lines();
        if (pgptr != NULL && !t_list_lines(pgptr, t_lines_now))
            return ES_ERROR;
        OXTParagraph **t_now = t_lines_now.Ptr();
        OXTParagraph **t_now_end = t_now + t_lines_now.Size();
        if (!std::equal(t_now, t_now_end, t_lines.Ptr(), t_lines.Ptr() + t_lines.Size()))
        {
            std::sort(t_now, t_now_end);
            for (uint4 i = 0; i < nitems; i++)
                if (!std::binary_search(t_now, t_now_end, (OXTParagraph *)items[i].data))
                    items[i].data = NULL;
        }
    }
    
    extern void OXTStringsSort(OXTSortnode *p_items, uint4 nitems, Sort_type p_dir, Sort_type p_form, OXTStringOptions p_options);

    OXTStringsSort(items.Ptr(), nitems, dir, form, ctxt . GetStringComparisonType());
    
    if (nitems > 0)
	{
		OXTParagraph *newparagraphs = NULL;
		uint4 i;
		for (i = 0 ; i < nitems ; i++)
		{
			OXTParagraph *tpgptr = (OXTParagraph *)items[i].data;
			if (tpgptr == NULL)
				continue;
			tpgptr->remove(pgptr);
			tpgptr->appendto(newparagraphs);

		}
		while (pgptr != NULL)
			pgptr->remove(pgptr)->appendto(newparagraphs);
		getcarddata(fdata, parid, True)->setparagraphs(newparagraphs);
		if (opened && (parid == 0 || parid == getcard()->getid()))
		{
			paragraphs = newparagraphs;
			resetparagraphs();
			do_recompute(true);

			// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
			layer_redrawall();
		}
	}
    
	return ES_NORMAL;
}

Boolean OXTField::find(OXTExecContext &ctxt, uint4 cardid, Find_mode mode,
                      OXTStringRef tofind, Boolean first)
{
	if (fdata == NULL || flags & F_F_DONT_SEARCH)
		return False;
	if (opened)
		fdata->setparagraphs(paragraphs);
    
	if (flags & F_SHARED_TEXT)
		cardid = 0;
	else if (cardid == 0)
        cardid = getcard()->getid();
    
	OXTCdata *tptr = fdata;
	do
	{
		if (tptr->getid() == cardid)
		{
			OXTParagraph *paragraphptr = tptr->getparagraphs();
			OXTParagraph *tpgptr = paragraphptr;
			findex_t flength = OXTStringGetLength(tofind);
			findex_t toffset, oldoffset;
			if (first && foundlength != 0)
			{
				findex_t junk = toffset = oldoffset = foundoffset + foundlength;
				tpgptr = indextoparagraph(tpgptr, oldoffset, junk);
				toffset -= oldoffset;
			}
			else
				toffset = oldoffset = 0;
			do
			{
				uindex_t t_length = OXTStringGetLength(tpgptr->GetInternalStringRef());
				OXTRange t_range, t_where;
				t_range = OXTRangeMakeMinMax(oldoffset, t_length);
				while (OXTStringFind(tpgptr->GetInternalStringRef(), t_range, tofind, 
									ctxt.GetStringComparisonType(),
									&t_where))
				{
					switch (mode)
					{
					case FM_NORMAL:
						if (t_where.offset == 0 
							|| tpgptr->TextIsWordBreak(tpgptr->GetCodepointAtIndex(tpgptr->DecrementIndex(t_where.offset)))
							|| tpgptr->TextIsPunctuation(tpgptr->GetCodepointAtIndex(tpgptr->DecrementIndex(t_where.offset))))
						{
							if (first)
							{
								if (foundfield && foundfield != this)
									foundfield->clearfound();
								foundoffset = toffset + t_where.offset;
								toffset = t_where.offset;
								t_where.offset = tpgptr->IncrementIndex(t_where.offset);
								while (t_where.offset < t_length
									   && !tpgptr->TextIsWordBreak(tpgptr->GetCodepointAtIndex(t_where.offset))
									   && !tpgptr->TextIsPunctuation(tpgptr->GetCodepointAtIndex(t_where.offset)))
								{
									t_where.offset = tpgptr->IncrementIndex(t_where.offset);
								}
								foundlength = t_where.offset - toffset;
								foundfield = this;
							}
							return True;
						}
						t_where.offset = tpgptr->IncrementIndex(t_where.offset);
						break;
					case FM_WHOLE:
					case FM_WORD:
						if ((t_where.offset == 0 
								|| tpgptr->TextIsWordBreak(tpgptr->GetCodepointAtIndex(tpgptr->DecrementIndex(t_where.offset))))
							 && (t_where.offset + flength == t_length
								|| tpgptr->TextIsWordBreak(tpgptr->GetCodepointAtIndex(t_where.offset + flength))
								|| tpgptr->TextIsPunctuation(tpgptr->GetCodepointAtIndex(t_where.offset + flength))))

						{
							if (first)
							{
								if (foundfield && foundfield != this)
									foundfield->clearfound();
								foundoffset = toffset + t_where.offset;
								foundlength = OXTStringGetLength(tofind);
								foundfield = this;
							}
							return True;
						}
						t_where.offset = tpgptr->IncrementIndex(t_where.offset);
						break;
					case FM_CHARACTERS:
					case FM_STRING:
						if (first)
						{
							if (foundfield && foundfield != this)
								foundfield->clearfound();
							foundoffset = toffset + t_where.offset;
							foundlength = OXTStringGetLength(tofind);
							foundfield = this;
						}
						// Fall through...
					default:
						return True;
					}
					oldoffset = t_where.offset;
					t_range.offset = oldoffset;
					t_range.length = t_length - oldoffset;
				}
				toffset += tpgptr->gettextlengthcr();
				tpgptr = tpgptr->next();
				oldoffset = 0;
			}
			while (tpgptr != paragraphptr);
			return False;
		}
		tptr = tptr->next();
	}
	while (tptr != fdata);
	return False;
}

void OXTField::verifyindex(OXTParagraph *top, findex_t &si, bool p_is_end)
{
	// Does nothing at the moment
	// TODO: this will become useful again for surrogate pairs
}

// MW-2012-02-08: [[ Field Indices ]] If 'index' is non-nil then we return the
//   1-based index of the paragraph that si resides in.
OXTParagraph *OXTField::indextoparagraph(OXTParagraph *top, findex_t &si, findex_t &ei, findex_t* index)
{
	int4 t_index;
	findex_t l = top->gettextlengthcr();
	OXTParagraph *pgptr = top;
	t_index = 1;
	while (si >= l)
	{
		si -= l;
		ei -= l;
		t_index += 1;
		pgptr = pgptr->next();
		if (pgptr == top)
		{
			t_index -= 1;
			pgptr = pgptr->prev();
			si = ei = l - 1;
		}
		l = pgptr->gettextlengthcr();
	}
	if (index != nil)
		*index = t_index;
	return pgptr;
}

findex_t OXTField::getpgsize(OXTParagraph *pgptr)
{
	if (pgptr == NULL)
		pgptr = paragraphs;
	// The templateField has none
	if (pgptr == NULL)
		return 0;
	OXTParagraph *tpgptr = pgptr;
	findex_t length = 0;
	do
	{
		length += tpgptr->gettextlengthcr();
		tpgptr = tpgptr->next();
	}
	while (tpgptr != pgptr);
	return length;
}

////////////////////////////////////////////////////////////////////////////////

// A text is many small things in a field: its paragraphs, what they say of how it looks, and the
// lines that it is shown in. All of them together can be more than the reserve has (foundation.h),
// and a field can't do with half of them. So a text is measured before the field takes it.
struct OXTFieldTextSize
{
	size_t paragraphs = 0;
	size_t runs = 0;
	size_t tabs = 0;
	size_t chars = 0;
	size_t native_chars = 0;
	size_t longest = 0;
	size_t bytes = 0;
	bool has_isolates = false;

	// A text in which each line is a paragraph
	void AddText(OXTStringRef p_text)
	{
		uindex_t t_length = OXTStringGetLength(p_text);
		chars += t_length;
		paragraphs += 1;
		if (OXTStringIsNative(p_text))
		{
			bytes += t_length;
			native_chars += t_length;
			AddBreaks(OXTStringGetNativeCharPtr(p_text), t_length);
		}
		else
		{
			bytes += t_length * sizeof(unichar_t);
			AddBreaks(OXTStringGetCharPtr(p_text), t_length);
		}
	}

	void AddParagraphs(OXTParagraph *p_paragraphs)
	{
		OXTParagraph *t_paragraph = p_paragraphs;
		do
		{
			AddText(t_paragraph->GetInternalStringRef());
			OXTBlock *t_run = t_paragraph->getblocks();
			if (t_run != nil)
				do
				{
					runs += 1;
					t_run = t_run->next();
				}
				while (t_run != t_paragraph->getblocks());
			t_paragraph = t_paragraph->next();
		}
		while (t_paragraph != p_paragraphs);
	}

	// What the paragraphs take. (A text that has been added to can have room for as much again)
	size_t SizeOfParagraphs(void) const
	{
		return paragraphs * (sizeof(OXTParagraph) + sizeof(OXTParagraphAttrs) + 2 * kOverhead + kSizeOfEmptyText) +
			OXTMax(runs, paragraphs) * kSizeOfRun + 2 * bytes;
	}

	// What the lines take in which the field shows the text
	size_t SizeOfLines(OXTField *p_field) const
	{
		size_t t_lines = paragraphs;
		if ((p_field->getflags() & F_DONT_WRAP) == 0)
		{
			// (Most chars are half as wide as their line is high, or less)
			size_t t_chars_of_a_line = 2 * p_field->getlayoutwidth() / OXTMax((int32_t)p_field->gettextheight(), 1);
			t_lines += chars / OXTMax(t_chars_of_a_line, (size_t)1);
		}
		// (What is after a tab is a part of the line for itself. And the run of text ends where a part does)
		return t_lines * (sizeof(OXTLine) + kOverhead) + (t_lines + tabs) * (sizeof(OXTSegment) + kOverhead + kSizeOfRun) +
			native_chars * sizeof(unichar_t) + SizeOfLongest();
	}

	// The way that each char of a paragraph goes is worked out for all of it at once
	// (OXTBidiResolveTextDirection): with three bytes for each, and three numbers if it has isolates
	size_t SizeOfLongest(void) const
	{
		return longest * (3 + (has_isolates ? 3 * sizeof(uindex_t) : 0));
	}

	// The text of a paragraph is one block, and so is each of those
	size_t LargestBlockOfLines(void) const
	{
		return longest * (has_isolates ? sizeof(uindex_t) : sizeof(unichar_t));
	}

private:
	// What a block of memory takes beside what was asked for
	static const size_t kOverhead = 16;
	static const size_t kSizeOfEmptyText = 64;
	static const size_t kSizeOfRun = sizeof(OXTBlock) + sizeof(Blockatts) + 2 * kOverhead;

	template<typename T>
	void AddBreaks(const T *p_chars, uindex_t p_count)
	{
		uindex_t t_breaks = 0;
		uindex_t t_tabs = 0;
		uindex_t t_start = 0;
		uindex_t t_longest = 0;
		bool t_has_isolates = false;
		for (uindex_t i = 0; i < p_count; i++)
		{
			unichar_t t_char = p_chars[i];
			t_tabs += t_char == '\t';
			t_has_isolates |= t_char >= 0x2066 && t_char <= 0x2068;
			if (t_char == '\n' || t_char == 0x2029)
			{
				t_breaks += 1;
				t_longest = OXTMax(t_longest, i - t_start);
				t_start = i + 1;
			}
		}
		paragraphs += t_breaks;
		tabs += t_tabs;
		has_isolates |= t_has_isolates;
		longest = OXTMax(longest, (size_t)OXTMax(t_longest, p_count - t_start));
	}
};

bool OXTField::isshown(uint4 parid)
{
	return opened && getcarddata(fdata, parid, False) == fdata;
}

bool OXTField::hasroomforcopyof(OXTParagraph *p_paragraphs)
{
	OXTFieldTextSize t_text;
	t_text . AddParagraphs(p_paragraphs);
	return OXTOrTellScript(OXTMemoryHasRoomFor(t_text . SizeOfParagraphs() + t_text . SizeOfLines(this), t_text . LargestBlockOfLines()));
}

bool OXTField::hasroomfortext(OXTStringRef p_text, bool p_is_shown)
{
	OXTFieldTextSize t_text;
	t_text . AddText(p_text);
	if (!p_is_shown)
		return OXTMemoryHasRoomFor(t_text . SizeOfParagraphs());
	return OXTMemoryHasRoomFor(t_text . SizeOfParagraphs() + t_text . SizeOfLines(this), t_text . LargestBlockOfLines());
}

// The size of a copy of one of its texts, with the lines that it is shown in if p_is_shown
static size_t getsizeoftext(OXTField *p_field, OXTCdata *p_data, bool p_is_shown, size_t& x_largest)
{
	if (p_data->getdata() <= 1)
		return 64;
	if (p_data->iscompact())
	{
		size_t t_length = strlen(reinterpret_cast<const char *>(p_data->getdata()));
		x_largest = OXTMax(x_largest, t_length + 1);
		return 64 + t_length;
	}
	OXTFieldTextSize t_text;
	t_text . AddParagraphs(reinterpret_cast<OXTParagraph *>(p_data->getdata()));
	x_largest = OXTMax(x_largest, t_text . LargestBlockOfLines());
	return 64 + t_text . SizeOfParagraphs() + (p_is_shown ? t_text . SizeOfLines(p_field) : 0);
}

size_t OXTField::getsizeofcopy(size_t& x_largest)
{
	size_t t_size = OXTControl::getsizeofcopy(x_largest);
	if (fdata != NULL)
	{
		OXTCdata *t_data = fdata;
		do
		{
			t_size += getsizeoftext(this, t_data, t_data == fdata, x_largest);
			t_data = t_data->next();
		}
		while (t_data != fdata);
	}
	return t_size;
}

size_t OXTField::getsizeofcarddata(uint4 p_card_id, size_t& x_largest)
{
	OXTCdata *t_data = getflag(F_SHARED_TEXT) ? NULL : getcarddata(p_card_id);
	return t_data != NULL ? getsizeoftext(this, t_data, true, x_largest) : OXTControl::getsizeofcarddata(p_card_id, x_largest);
}

////////////////////////////////////////////////////////////////////////////////

// SN-2014-06-23: [[ Bug 12303 ]] Refactoring of the bugfix: new param added
bool OXTField::setparagraphs(OXTParagraph *newpgptr, uint4 parid, bool p_preserve_zero_length_styles)
{
    return setparagraphs(newpgptr, parid, INTEGER_MIN, INTEGER_MIN, p_preserve_zero_length_styles);
}

// SN-2014-06-23: [[ Bug 12303 ]] Refactoring of the bugfix: new param added
bool OXTField::setparagraphs(OXTParagraph *newpgptr, uint4 parid, findex_t p_start, findex_t p_end, bool p_preserve_zero_length_styles)
{
	OXTScrollMessagesWait t_wait;

	if (flags & F_SHARED_TEXT)
		parid = 0;
	else if (parid == 0)
        parid = getcard()->getid();
    
	if (isshown(parid))
	{
		OXTFieldTextSize t_text;
		t_text . AddParagraphs(newpgptr);
		if (!OXTMemoryHasRoomFor(t_text . SizeOfLines(this), t_text . LargestBlockOfLines()))
		{
			OXTFieldFreeParagraphs(newpgptr);
			return false;
		}
	}

	// Must simply delete the whole lot of paragraphs (old execution)
	bool t_whole;
	t_whole = p_start == p_end && p_end == INTEGER_MIN;
	
	uint4 oldstate = state;
	bool t_refocus;
	t_refocus = focused.IsBoundTo(this);
	
	// OXT-Beyond: the field gives up the focus while it is still open with its
	// text as it was. The handlers of the messages about that ran when its
	// paragraphs were closed: when one asked how high a line is, the engine
	// crashed.
	OXTObjectKeeper t_keeper(this);
	if (!t_whole && (state & CS_KFOCUSED) != 0)
	{
		kunfocus();
		if (isdeleted())
		{
			while (newpgptr != NULL)
				delete newpgptr->remove(newpgptr);
			return true;
		}
	}
	
	// New execution, only deleting a part of the paragraphs. The field is closed
	// for that.
	// OXT-Beyond: and with the text that it shows. When the text to be changed was
	// that of another card, scripts were told that it is also that of the card that
	// is open, until the field was closed again.
	uint4 oc = 0;
	bool t_was_dragdest, t_was_dragsource;
	t_was_dragdest = OXTDragDropGetDestination() . IsBoundTo(this);
	t_was_dragsource = OXTDragDropGetSource() . IsBoundTo(this);
	if (!t_whole)
	{
		while (opened)
		{
			close();
			oc++;
		}
	}
    
	OXTCdata *fptr = getcarddata(fdata, parid, True);
	OXTParagraph *pgptr = fptr->getparagraphs();
    OXTParagraph *t_old_pgptr;

	if (opened && fptr == fdata)
		closeparagraphs(pgptr);
	if (pgptr == paragraphs)
		paragraphs = NULL;
	if (pgptr == oldparagraphs)
        oldparagraphs = NULL;

    // Save the current paragraphs and switch to the one to be processed
    t_old_pgptr = paragraphs;
    paragraphs = pgptr;

    if (t_whole)
    {
        while (paragraphs != NULL)
        {
            OXTParagraph *tpgptr = paragraphs->remove(paragraphs);
            delete tpgptr;
        }
        paragraphs = newpgptr;

        fptr->setparagraphs(paragraphs);
    }
    else
    {
        // delete the text to be replaced
        settextindex(parid, p_start, p_end, kOXTEmptyString, False);
        
        OXTParagraph *t_lastpgptr;
        OXTParagraph *t_insert_paragraph;
        // Fetch the paragraph in which to insert the new paragraphs (and update the position)
        t_insert_paragraph = indextoparagraph(paragraphs, p_start, p_end);

        if (newpgptr -> prev() == newpgptr)
            t_lastpgptr = NULL;
        else
            t_lastpgptr = newpgptr -> prev();

        // Ensure the point at which the paragraph will be split is at p_start
        t_insert_paragraph->setselectionindex(p_start, p_start, False, False);
        t_insert_paragraph->split();
        // Now ensure the selection for the initial paragraph is unset
        t_insert_paragraph->setselectionindex(PARAGRAPH_MAX_LEN, PARAGRAPH_MAX_LEN, False, False);
        
        t_insert_paragraph->append(newpgptr);
        // SN-2014-20-06: [[ Bug 12303 ]] Refactoring of the bugfix
        t_insert_paragraph->join(p_preserve_zero_length_styles);
        if (t_lastpgptr == NULL)
            t_lastpgptr = t_insert_paragraph;
        else
            t_insert_paragraph->defrag();
        
        // MW-2014-05-28: [[ Bug 10593 ]] When replacing a range of text with styles, paragraph styles from
        //   the new content should replace paragraph styles for the old content whenever the range touches
        //   the 0 index of a paragraph. Thus when joining the end of the range again, we want to preserve
        //   the new contents styles even if it is an empty paragraph.
        t_lastpgptr->join(true);
        t_lastpgptr->defrag();

        fptr->setparagraphs(paragraphs);

        while (oc--)
        {
            open();
        }

        // MW-2012-09-07: [[ 10374 ]] Make sure we preseve the drag* vars since
        //   closing and opening the field will clear them.
        if (t_was_dragsource)
            OXTDragDropSetSource(this);
        if (t_was_dragdest)
            OXTDragDropSetDestination(this);

        if (oldstate & CS_KFOCUSED)
            kfocus();
        // MW-2008-03-25: Make sure we reset focused to this field - otherwise mouseMoves aren't
        //   sent to the field after doing a partial htmlText update.
        if (t_refocus)
            focused = this;
        state = oldstate;
    }


	// MW-2008-03-13: [[ Bug 5383 ]] Crash when saving after initiating a URL download
	//   Here it is important to 'setparagraphs' on the OXTCdata object *before* opening. This
	//   is because it is possible for URL downloads to be initiated in openparagraphs, which 
	//   allow messages to be processed which allows a save to occur and its important that
	//   the field be in a consistent state.
	if (opened && fptr == fdata)
    {
		if (t_whole)
			openparagraphs();
		else
			reopenedparagraphs();
		do_recompute(true);

		// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
		layer_redrawall();
	}
	else
    {
        paragraphs = t_old_pgptr;
    }
	return true;
}

// OXT-Beyond: puts the field at the start of its text after it was closed and
// opened again to change a part of it. When it has the focus and its first line
// is selected, that is what scripts are told: with autoTab, kfocus has selected
// all of the text, and a handler of openField can have selected anything. The
// other lines went on being shown as selected, for good, as nothing knew of it.
void OXTField::reopenedparagraphs()
{
	findex_t si = 0;
	findex_t ei = 0;
	Boolean t_selected = False;
	if (!(flags & F_LIST_BEHAVIOR))
	{
		t_selected = paragraphs->isselection();
		paragraphs->getselectionindex(si, ei);
		OXTParagraph *pgptr = paragraphs;
		do
		{
			pgptr->setselectionindex(PARAGRAPH_MAX_LEN, PARAGRAPH_MAX_LEN, False, False);
			pgptr = pgptr->next();
		}
		while (pgptr != paragraphs);
	}
	
	focusedparagraph = NULL;
	resetparagraphs();
	
	if (t_selected)
	{
		focusedparagraph->setselectionindex(si, ei, False, False);
		firstparagraph = lastparagraph = focusedparagraph;
		firsty = focusedy;
	}
}

Exec_stat OXTField::settext(uint4 parid, OXTStringRef p_text, Boolean formatted)
{
	state &= ~CS_CHANGED;
	if (opened)
	{
		if (OXTUndoGetState(this) != nil)
			OXTUndoForget();
		clearfound();
		fdata->setparagraphs(paragraphs);
		unselect(False, True);
    }

	OXTParagraph *pgptr = NULL;
    if (OXTStringGetLength(p_text))
    {
        uindex_t t_text_length;
        uindex_t t_start;

        t_text_length = OXTStringGetLength(p_text);
        t_start = 0;

		while (True)
		{
            if (!OXTMemoryHasRoom())
            {
                OXTFieldFreeParagraphs(pgptr);
                return ES_ERROR;
            }

            uindex_t t_pos;
            t_pos = t_start;

			if (formatted)
                while (t_pos < t_text_length)
				{
                    if (OXTStringFirstIndexOfChar(p_text, '\n', t_pos, kOXTStringOptionCompareExact, t_pos))
                    {
                        if (OXTStringGetCharAtIndex(p_text, t_pos + 1) == '\n')
                            break;
                        else
                            ++t_pos;
                    }
                    else
                        t_pos = t_text_length;
				}
			else
            {
                if (!OXTStringFirstIndexOfChar(p_text, '\n', t_start, kOXTStringOptionCompareExact, t_pos))
                    t_pos = t_text_length;
            }

            if (t_pos > PARAGRAPH_MAX_LEN - 2)
                t_pos = PARAGRAPH_MAX_LEN - 2;

            // (A range with nothing in it gives the empty string)
            OXTAutoStringRef t_paragraph_text;
            bool t_has_text;
            if (!formatted)
                t_has_text = OXTStringCopySubstring(p_text, OXTRangeMakeMinMax(t_start, t_pos), &t_paragraph_text);
            else
                t_has_text = OXTStringMutableCopySubstring(p_text, OXTRangeMakeMinMax(t_start, t_pos), &t_paragraph_text) &&
                             OXTStringFindAndReplaceChar(*t_paragraph_text, '\n', ' ', kOXTStringOptionCompareExact);

			OXTParagraph *tpgptr = new (nothrow) OXTParagraph;
			tpgptr->setparent(this);
			tpgptr->appendto(pgptr);

			// MW-2012-02-16: [[ IntrinsicUnicode ]] Make sure we pass the correct setting for
			//   'unicode'.
            // SN-2014-01-17: [[ Unicodification ]] Now input is directly handled as a unicode input
            if (!t_has_text || !tpgptr->settext(*t_paragraph_text))
            {
                OXTFieldFreeParagraphs(pgptr);
                return ES_ERROR;
            }

            if (t_pos < t_text_length)
			{
                t_start = t_pos + 1;

                if (formatted && t_pos < t_text_length)
                    ++t_start;
			}
			else
				break;
		}
	}
	else
	{
		pgptr = new (nothrow) OXTParagraph;
		pgptr->setparent(this);
	}
	if (!setparagraphs(pgptr, parid))
		return ES_ERROR;
    signallisteners(P_TEXT);
	return ES_NORMAL;
}



// On input (si, ei) are relative to p_top
// On output we return the paragraph in which si is placed, and (si, ei) is
// relative to it.
// We also verify that (si, ei) fall on character boundaries.
OXTParagraph *OXTField::verifyindices(OXTParagraph *p_top, findex_t& si, findex_t& ei)
{
	OXTParagraph *t_start_pg;
	t_start_pg = indextoparagraph(p_top, si, ei);

	return t_start_pg;
}

Exec_stat OXTField::settextindex(uint4 parid, findex_t si, findex_t ei, OXTStringRef p_text, Boolean undoing, OXTFieldStylingMode p_styling_mode)
{
	OXTScrollMessagesWait t_wait;

	if (flags & F_SHARED_TEXT)
		parid = 0;
	else if (parid == 0)
        parid = getcard()->getid();
    
	if (!OXTStringIsEmpty(p_text) && !hasroomfortext(p_text, isshown(parid)))
		return ES_ERROR;

	state &= ~CS_CHANGED;
	if (!undoing)
		OXTUndoForget();
    
	OXTCdata *fptr = getcarddata(fdata, parid, True);
	if (opened && fptr == fdata && focusedparagraph != NULL)
	{
		clearfound();
		unselect(False, True);
        
        // SN-2014-05-12 [[ Bug 12365 ]]
        // There might be several paragraph to be inserted, the cursor must be removed
        removecursor();

		// OXT-Beyond: the hilited line of a list field is drawn anew when it
		// loses its hilite here (of other fields unselect took the selection).
		// Only what is inside the frame around it was, and the hilite is wider.
		if (focusedparagraph->isselection())
			layer_redrawlines(getcontenty() + focusedy, focusedparagraph->getheight(fixedheight));
		focusedparagraph->setselectionindex(PARAGRAPH_MAX_LEN, PARAGRAPH_MAX_LEN, False, False);
	}
    findex_t oldsi;

    OXTParagraph *toppgptr = fptr->getparagraphs();

    // 'put after' puts at PARAGRAPH_MAX_LEN...
    if (si == PARAGRAPH_MAX_LEN)
    {
        OXTParagraph* t_paragraph;
        t_paragraph = fptr -> getparagraphs();
        oldsi = 0;
        // Loop up to the penultimate paragraph
        while (t_paragraph -> next() != toppgptr)
        {
            oldsi += t_paragraph -> gettextlengthcr();
            t_paragraph = t_paragraph -> next();
        }
        // Add the length of the last paragraph
        oldsi += t_paragraph -> gettextlength();
    }
    else
        oldsi = si;

	OXTParagraph *pgptr;
	pgptr = verifyindices(toppgptr, si, ei);

	// The end can be beyond the end of the text: in "delete line 1 of field 1 and
	// line 2 of field 1", where line 2 is has been worked out before line 1 is deleted.
	if (pgptr->next() == pgptr)
	{
		// In a text of one paragraph, what is beyond its end has always been taken from
		// its start: with the text "one two", "delete word 1 of field 1 and word 2 of
		// field 1" leaves nothing. There is no more to take than what is left of it.
		ei = OXTU_min(ei, si + pgptr->gettextlengthcr());
	}
	else
	{
		// In a longer one it is the end of the text, as in a variable
		OXTParagraph *t_end_pgptr = pgptr;
		findex_t t_end_offset = 0;
		while (ei > t_end_offset + t_end_pgptr->gettextlength())
		{
			t_end_offset += t_end_pgptr->gettextlengthcr();
			t_end_pgptr = t_end_pgptr->next();
			if (t_end_pgptr == toppgptr)
				ei = t_end_offset - 1;
		}
	}


	// MW-2013-10-24: [[ FasterField ]] If affect_many is true then multiple
	//   paragraphs have been affected, so we need to redraw everything below
	//   the initial one. We also store the initial height of the paragraph
	//   so we can see if it has changed.
	bool t_affect_many;
	t_affect_many = false;
	
	OXTParagraph *t_initial_pgptr;
	t_initial_pgptr = pgptr;
	
	int32_t t_initial_height = 0;
	if (opened && fptr == fdata)
		t_initial_height = t_initial_pgptr -> getheight(fixedheight);
	
    if (si < ei)
	{
        // MW-2014-05-28: [[ Bug 11928 ]] Reworked code here so that it is the same as
        //   OXTField::deleteselection (makes sure paragraph styles work the same way
        //   when deleting a paragraph break).
		OXTParagraph *saveparagraph = pgptr;
		int4 savey = 0;
		if (opened && pgptr == paragraphs)
			savey = paragraphtoy(saveparagraph);
        
        // First delete the portion of the first paragraph in the range.
        int4 tei;
        tei = OXTMin(ei, pgptr -> gettextlength());
		
		// Pass through the first style preservation flag. This will leave us with
		// a zero length block at si (which finsertnew will extend).
		pgptr->deletestring(si, tei, p_styling_mode);
        ei -= (tei - si);
        
		if (ei > pgptr -> gettextlength())
		{
            // End index is reduced by the amount we just deleted.
            ei -= si;
            
            // MW-2014-06-10: [[ Bug 11928 ]] Adjust for the CR that will be removed by the
            //   final join in this consequent.
            ei -= 1;
			pgptr = pgptr->next();
			while (ei >= pgptr->gettextlengthcr())
			{
				ei -= pgptr->gettextlengthcr();
				OXTParagraph *tpgptr = pgptr->remove
				                      (pgptr);
				if (tpgptr == curparagraph)
				{
					curparagraph = saveparagraph;
					cury = savey;
				}
				if (tpgptr == focusedparagraph)
				{
					focusedparagraph = saveparagraph;
					focusedy = savey;
				}
				delete tpgptr;
				
				// MW-2013-10-24: [[ FasterField ]] Removing paragraphs affects multiple paragraphs.
				t_affect_many = true;
			}
			pgptr->deletestring(0, ei);
			if (pgptr == curparagraph)
			{
				curparagraph = saveparagraph;
				cury = savey;
			}
			if (pgptr == focusedparagraph)
			{
				focusedparagraph = saveparagraph;
				focusedy = savey;
			}
			if (pgptr != pgptr->prev())
			{
				pgptr = pgptr->prev();
				pgptr->join();
				
				// MW-2013-10-24: [[ FasterField ]] Join affects multiple paragraphs.
				t_affect_many = true;
			}
		}
	}
	pgptr->setparent(this);
	pgptr->setselectionindex(si, si, False, False);

	// MM-2014-04-09: [[ Bug 12088 ]] Get the width of the paragraph before insertion and layout.
	//  If as a result of the update the width of the field has changed, we need to recompute.
    // MW-2014-06-06: [[ Bug 12385 ]] Don't do anything layout related if not open.
	int32_t t_initial_width = 0;
    if (opened != 0)
        t_initial_width = pgptr -> getwidth();
	
	// MW-2012-02-13: [[ Block Unicode ]] Use the new finsert method in native mode.
	// MW-2012-02-23: [[ PutUnicode ]] Pass through the encoding to finsertnew.
	if (!OXTStringIsEmpty(p_text))
	{
		// MW-2013-10-24: [[ FasterField ]] If finsertnew() returns true then multiple
		//   paragraphs were created, so we've affected many.
		if (pgptr->finsertnew(p_text))
			t_affect_many = true;
    }

	if (opened && fptr == fdata)
    {
        oldsi += OXTStringGetLength(p_text);
        ei = oldsi;
        focusedparagraph = indextoparagraph(paragraphs, oldsi, ei);
		if (state & CS_KFOCUSED)
			focusedparagraph->setselectionindex(ei, ei, False, False);
		
		// If we haven't already affected many, then lay out the paragraph and see if the
		// height has changed. If it has we must do a recompute and need to redraw below.
		// MM-2014-04-09: [[ Bug 12088 ]] If the height hasn't changed, then check to see 
		//  if the width has changed and a re-compute is needed.
		if (!t_affect_many)
			t_initial_pgptr -> layout(false);
		if (t_affect_many || t_initial_pgptr -> getheight(fixedheight) != t_initial_height)
		{
				do_recompute(false);
				t_affect_many = true;
		}
        else if ((t_initial_width == textwidth && pgptr -> getwidth() != textwidth)
                 || pgptr -> getwidth() > textwidth)
			do_recompute(false);
		
		// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
		// MW-2013-10-24: [[ FasterField ]] Tweak to minimize redraw.
		int32_t t_paragraph_y;
		t_paragraph_y = getcontenty() + paragraphtoy(t_initial_pgptr);
		
		// If affecting many, redraw everything below y of the initial pg in the
		// field, otherwise just redraw the paragraph.
		int32_t t_redraw_height;
		if (t_affect_many)
			t_redraw_height = getfrect() . y + getfrect() . height - t_paragraph_y;
		else
			t_redraw_height = t_initial_pgptr -> getheight(fixedheight);
		
		layer_redrawlines(t_paragraph_y, t_redraw_height);
		
		focusedy = paragraphtoy(focusedparagraph);
        
        // SN-2014-05-12 [[ Bug 12365 ]]
        // Redraw the cursor after the update
        // SN-2014-10-17: [[ Bug 13493 ]] Don't replace the cursor - unnecessary and causes
        //  unwanted scrolling
//        replacecursor(True, True);
	}
    
    signallisteners(P_TEXT);
	return ES_NORMAL;
}

// MW-2011-03-13: [[ Bug 9447 ]] Make sure we update linksi/linkei with the appropriate
//   indices after stretching out the region.
void OXTField::getlinkdata(OXTRectangle &lrect, OXTBlock *&sb, OXTBlock *&eb)
{
	findex_t si, ei;
	si = linksi;
	ei = linkei;
	OXTParagraph *sptr = indextoparagraph(paragraphs, si, ei);
	linksi -= si;
	linkei -= si;
	ei = OXTU_min(ei, sptr->gettextlengthcr());
	sb = sptr->indextoblock(si, False);
	if (!sb->islink())
	{
		sb = NULL;
		return;
	}
	eb = sptr->indextoblock(ei - 1, False);
	
	// MW-2011-02-26: [[ Bug 9416 ]] Make sure the linkrect and block extends to the
	//   extremities of the link.
	// MW-2013-05-21: [[ Bug 10794 ]] Make sure we update sb/eb with the actual blocks
	//   the indices are within.
	findex_t t_index;
	t_index = si;
	sb = sptr -> extendup(sb, t_index);
	si = t_index;
	t_index = (ei - 1);
	eb = sptr -> extenddown(eb, t_index);
	ei = t_index;
	
	linksi += si;
	linkei = linksi + (ei - si);

    coord_t t_x, t_y;
	sptr->indextoloc(si, fixedheight, t_x, t_y);

	OXTRectangle32 t_rect;
	t_rect.y = OXTRealToInteger<int32_t>(t_y);
	t_rect.height = sptr->getyextent(ei, fixedheight) - t_rect.y;
    coord_t minxf, maxxf;
	sptr->getxextents(si, ei, minxf, maxxf);
	t_rect.x = OXTRealToInteger<int32_t>(minxf);
	t_rect.width = OXTRealToInteger<int32_t>(maxxf) - t_rect.x;

	// MW-2012-01-25: [[ FieldMetrics ]] Make sure the linkrect is in card coords.
	t_rect.y += getcontenty() + paragraphtoy(sptr);
	t_rect.x += getcontentx();
	lrect = OXTRectangle32CropToOXTRectangle(t_rect);
}

void OXTField::marklink(bool p_marked)
{
	linkmarked = p_marked;

	// (A handler can have put a return between them)
	if (linkstart != nullptr && linkstart->getparent() != linkend->getparent())
		linkstart = linkend = nullptr;

	if (linkstart != nullptr)
	{
		OXTBlock *bptr = linkstart;
		do
		{
			bptr->sethilite(p_marked);
			bptr = bptr->next();
		}
		while (bptr != linkend->next());
	}

	// MW-2011-08-18: [[ Layers ]] Invalidate the links part of the field.
	layer_redrawlines(linkrect.y, linkrect.height);

	// When a handler has changed the text meanwhile, parts of the link can be anywhere
	// in the field, and copies of them have the mark too
	if (!p_marked && paragraphs != nullptr
	        && (linkstart == nullptr
	            || linkend->GetOffset() + linkend->GetLength() - linkstart->GetOffset() != linkei - linksi))
	{
		OXTParagraph *pgptr = paragraphs;
		do
		{
			OXTBlock *bptr = pgptr->getblocks();
			do
			{
				bptr->sethilite(False);
				bptr = bptr->next();
			}
			while (bptr != pgptr->getblocks());
			pgptr = pgptr->next();
		}
		while (pgptr != paragraphs);
		layer_redrawall();
	}
}

bool OXTField::clicklink(OXTStringRef& r_clicked)
{
	if (!linkfield.IsBoundTo(this))
		return false;

	bool t_clicked = linkmarked;
	if (t_clicked)
	{
		marklink(false);
		OXTStringRef t_link_text = nullptr;
		if (linkstart != nullptr)
		{
			OXTBlock *bptr = linkstart;
			do
			{
				bptr->setvisited();
				bptr = bptr->next();
			}
			while (bptr != linkend->next());
			t_link_text = linkstart->getlinktext();
		}
		if (t_link_text != nullptr)
			r_clicked = OXTValueRetain(t_link_text);
		else if (!returntext(linksi, linkei, r_clicked))
			r_clicked = OXTValueRetain(kOXTEmptyString);
	}
	forgetlink();
	return t_clicked;
}

void OXTField::forgetlink(void)
{
	if (linkmarked && linkfield.IsValid())
		linkfield->marklink(false);
	linkfield = nullptr;
	linkmarked = false;
	linkstart = linkend = nullptr;
}

void OXTField::forgetlinkblock(OXTBlock *p_block)
{
	if (p_block == linkstart || p_block == linkend)
		linkstart = linkend = nullptr;
}

// MW-2008-01-30: [[ Bug 5754 ]] If update is true the new selection will be
//   updated - this is used by OXTDispatch::dodrop to ensure dropped text is
//   rendered selected.
Exec_stat OXTField::seltext(findex_t si, findex_t ei, Boolean focus, Boolean update)
{
	OXTScrollMessagesWait t_wait;

	if (!opened || !(flags & F_TRAVERSAL_ON))
		return ES_NORMAL;

	// A handler of the messages about the focus may delete the field
	OXTObjectKeeper t_keeper(this);
	if (activefield)
	{
		if (activefield != this && focus && !(state & CS_KFOCUSED))
			activefield->kunfocus();
		if (activefield)
			activefield->unselect(True, True);
		if (isdeleted())
			return ES_NORMAL;
		if (focusedparagraph != NULL)
			focusedparagraph->setselectionindex(PARAGRAPH_MAX_LEN, PARAGRAPH_MAX_LEN, False, False);
	}
	if (focus && !(state & CS_KFOCUSED))
	{
		OXTControlGetHost() -> SetKeyFocus(getstack(), this);
		// (A handler of openField may take its group from the card, which closes it)
		if (!(state & CS_KFOCUSED) || isdeleted() || !stillopen())
			return ES_NORMAL;

		// OXT-Beyond: a field with autoTab selects all of its text when it gets
		// the focus. What is not selected below went on being shown as selected,
		// for good: nothing knew of it any more.
		if (firstparagraph != NULL && !(flags & F_LIST_BEHAVIOR))
		{
			OXTParagraph *t_selected;
			t_selected = firstparagraph;
			for(;;)
			{
				t_selected->setselectionindex(PARAGRAPH_MAX_LEN, PARAGRAPH_MAX_LEN, False, False);
				if (t_selected == lastparagraph)
					break;
				t_selected = t_selected->next();
			}
			layer_redrawrect(getshownrect());
		}
    }
    // SN-2014-12-08: [[ Bug 12784 ]] Only make this field the selectedfield
    //  if it is Focusable
	else if (flags & F_TRAVERSAL_ON)
		activefield = this;
	removecursor();
	
	OXTParagraph *pgptr;
	pgptr = verifyindices(paragraphs, si, ei);
	
	firstparagraph = pgptr;
	firsty = paragraphtoy(firstparagraph);
	if (flags & F_LIST_BEHAVIOR)
		sethilitedlines(NULL, 0);
	findex_t l;
	do
	{
		l = pgptr->gettextlengthcr();
		pgptr->setselectionindex(si, OXTU_min(ei, l-1),
		                         pgptr != firstparagraph, ei > l);
		if (flags & F_LIST_BEHAVIOR)
			pgptr->sethilite(True);
		si = 0;
		ei -= l;
		pgptr = pgptr->next();
	}
	while (ei >= 0 && pgptr != paragraphs);
	lastparagraph = pgptr->prev();
	focusedparagraph = lastparagraph;
	focusedy = paragraphtoy(focusedparagraph);
	if (focus || update)
	{
		// MW-2011-08-18: [[ Layers ]] Invalidate the dirty rect.
		if (flags & F_LIST_BEHAVIOR)
			layer_redrawrect(rect);
		else
			layer_redrawlines(getcontenty() + firsty, focusedy - firsty + lastparagraph->getheight(fixedheight));
		updateparagraph(False, False);
		if (focus)
			endselection();
		replacecursor(True, True);
	}
	return ES_NORMAL;
}

uint2 OXTField::hilitedline()
{
	uint2 line = 0;
	OXTParagraph *pgptr = paragraphs;
	do
	{
		line++;
		if (pgptr->gethilite())
			break;
		pgptr = pgptr->next();
	}
	while (pgptr != paragraphs);
	return line;
}

void OXTField::hilitedlines(OXTAutoArray<uint32_t>& r_lines)
{
	if (!opened || !(flags & F_LIST_BEHAVIOR))
		return;
    
	uinteger_t line = 0;

	OXTParagraph *pgptr = paragraphs;
	do
	{
		line++;
		if (pgptr->gethilite())
		{
            OXTOrTellScript(r_lines . Push(line));
		}
		pgptr = pgptr->next();
	}
	while (pgptr != paragraphs);
}

Exec_stat OXTField::sethilitedlines(const uint32_t *p_lines, uint32_t p_line_count, Boolean forcescroll)
{
	OXTScrollMessagesWait t_wait;

	if (flags & F_LIST_BEHAVIOR)
	{
		uint4 line = 0;
		OXTParagraph *pgptr = paragraphs;
		Boolean done = False;
		do
		{
			line++;
			uint4 i;
			for (i = 0 ; i < p_line_count ; i++)
				if (p_lines[i] == line)
				{
					pgptr->sethilite(True);
					if (i == 0)
					{
						focusedparagraph = pgptr;
						focusedy = paragraphtoy(focusedparagraph);
						done = True;
					}
					break;
				}
			if (i == p_line_count)
				pgptr->sethilite(False);
			pgptr = pgptr->next();
		}
		while (pgptr != paragraphs);

		// TS-2005-01-06: Fix for bug 2381
		//   Don't scroll to first hilitedline unless hilitedlines was set by prop
		// MW-2008-08-14: [[ Bug ]] Setting the hilitedLine(s) of a list field when
		//   it doesn't have focus can mess up arrow movements because it resets
		//   'goalx'.
		if (done)
		{
			int4 t_old_goalx;
			t_old_goalx = goalx;
			replacecursor(forcescroll, True); // force scroll
			if (cursorfield != this)
				goalx = t_old_goalx;
		}
	}
	return ES_NORMAL;
}

void OXTField::hiliteline(int2 x, int2 y)
{
	OXTRectangle frect = getfrect();
	if (x < frect.x || x > frect.x + frect.width
	        || y < frect.y || y > frect.y + frect.height)
		return;
	uint2 cy = y - rect.y;
	OXTParagraph *pgptr = paragraphs;
	while (pgptr != curparagraph)
	{
		pgptr->sethilite(False);
		pgptr = pgptr->next();
	}
	int4 ty = cury - TEXT_Y_OFFSET;
	while (pgptr->next() != paragraphs
	        && ty + pgptr->getheight(fixedheight) < cy)
	{
		if (pgptr->gethilite())
		{
			pgptr->sethilite(False);
			// MW-2011-08-18: [[ Layers ]] Invalidate the dirty rect.
			layer_redrawlines(ty + frect.y, pgptr->getheight(fixedheight));
		}
		ty += pgptr->getheight(fixedheight);
		pgptr = pgptr->next();
	}
	if (!pgptr->gethilite())
	{
		pgptr->sethilite(True);
		focusedparagraph = pgptr;
		focusedy = paragraphtoy(focusedparagraph);
		// MW-2011-08-18: [[ Layers ]] Invalidate the dirty rect.
		layer_redrawlines(ty + frect.y, pgptr->getheight(fixedheight));
	}
	while (pgptr->next() != paragraphs)
	{
		ty += pgptr->getheight(fixedheight);
		pgptr = pgptr->next();
		if (pgptr->gethilite())
		{
			pgptr->sethilite(False);
			// MW-2011-08-18: [[ Layers ]] Invalidate the dirty rect.
			layer_redrawlines(ty + frect.y, pgptr->getheight(fixedheight));
		}
	}
}

bool OXTField::locchar(Boolean click, OXTStringRef& r_string)
{
	findex_t si, ei;
	if (locmark(False, False, click, True, True, si, ei))
		return returntext(si, ei, r_string);
	r_string = OXTValueRetain(kOXTEmptyString);
	return true;
}

bool OXTField::loccharchunk(Boolean click, OXTStringRef& r_string)
{
	findex_t si, ei;
	if (locmark(False, False, click, True, True, si, ei))
		return returnchunk(si, ei, r_string);
	r_string = OXTValueRetain(kOXTEmptyString);
	return true;
}

bool OXTField::locchunk(Boolean click, OXTStringRef& r_string)
{
	findex_t si, ei;
	if (locmark(False, True, click, True, True, si, ei))
		return returnchunk(si, ei, r_string);
	r_string = OXTValueRetain(kOXTEmptyString);
	return true;
}

bool OXTField::locline(Boolean click, OXTStringRef& r_string)
{
	findex_t si, ei;
	if (locmark(True, True, click, True, True, si, ei))
		return returnline(si, ei, r_string);
	r_string = OXTValueRetain(kOXTEmptyString);
	return true;
}

bool OXTField::loctext(Boolean click, OXTStringRef& r_string)
{
	findex_t si, ei;
	if (locmark(False, True, click, True, True, si, ei))
		return returntext(si, ei, r_string);
	r_string = OXTValueRetain(kOXTEmptyString);
	return true;
}
				 
Boolean OXTField::locmark(Boolean wholeline, Boolean wholeword,
                         Boolean click, Boolean chunk, Boolean inc_cr, findex_t &si, findex_t &ei)
{
	int4 cx, cy;
	
	// MW-2012-01-25: [[ FieldMetrics ]] Fetch which co-ords should be used.
	if (click)
	{
		cx = clickx;
		cy = clicky;
	}
	else
	{
		cx = OXTInputGetMouseX();
		cy = OXTInputGetMouseY();
	}

	OXTPoint p;
	p . x = cx;
	p . y = cy;
	
	return locmarkpoint(p, wholeline, wholeword, chunk, inc_cr, si, ei);
}

bool OXTField::foundchunk(OXTStringRef& r_string)
{
	findex_t si, ei;
	if (foundmark(False, True, si, ei))
		return returnchunk(si, ei, r_string);
	r_string = OXTValueRetain(kOXTEmptyString);
	return true;
}

bool OXTField::foundline(OXTStringRef& r_string)
{
	findex_t si, ei;
	if (foundmark(False, True, si, ei))
		return returnline(si, ei, r_string);
	r_string = OXTValueRetain(kOXTEmptyString);
	return true;
}

bool OXTField::foundloc(OXTStringRef& r_string)
{
	findex_t si, ei;
	if (foundmark(False, True, si, ei))
		return returnloc(si, r_string);
	r_string = OXTValueRetain(kOXTEmptyString);
	return true;
}

bool OXTField::foundtext(OXTStringRef& r_string)
{
	findex_t si, ei;
	if (foundmark(False, True, si, ei))
		return returntext(si, ei, r_string);
	r_string = OXTValueRetain(kOXTEmptyString);
	return true;
}

Boolean OXTField::foundmark(Boolean wholeline, Boolean inc_cr, findex_t &si, findex_t &ei)
{
	if (foundlength == 0)
		return False;
	if (wholeline)
	{
		// OXT-Beyond: the paragraphs on the field's card, open or not (see
		//   returnline)
		OXTParagraph *t_paragraphs = resolveparagraphs(0);
		if (t_paragraphs == nil)
			return False;
		OXTParagraph *pgptr = t_paragraphs;
		si = 0;
		while (si + pgptr->gettextlengthcr() <= foundoffset)
		{
			si += pgptr->gettextlengthcr();
			pgptr = pgptr->next();
		}
		ei = si + pgptr->gettextlengthcr();
		if (!inc_cr || pgptr->next() == t_paragraphs)
			ei--;
	}
	else
	{
		si = foundoffset;
		ei = foundoffset + foundlength;
	}
	return True;
}

bool OXTField::selectedchunk(OXTStringRef& r_string)
{
	findex_t si, ei;
	if (selectedmark(False, si, ei, False, true))
		return returnchunk(si, ei, r_string, true);
	r_string = OXTValueRetain(kOXTEmptyString);
	return true;
}

bool OXTField::selectedline(OXTStringRef& r_string)
{
	findex_t si, ei;
	if (selectedmark(False, si, ei, False))
		return returnline(si, ei, r_string);
	r_string = OXTValueRetain(kOXTEmptyString);
	return true;
}

bool OXTField::selectedloc(OXTStringRef& r_string)
{
	findex_t si, ei;
	if (selectedmark(False, si, ei, False))
		return returnloc(si, r_string);
	r_string = OXTValueRetain(kOXTEmptyString);
	return true;
}

bool OXTField::selectedtext(OXTStringRef& r_string)
{
	if (paragraphs == NULL) // never been opened
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return true;
	}
	if (flags & F_LIST_BEHAVIOR)
	{
		OXTParagraph *pgptr = paragraphs;
		OXTAutoListRef t_list;
		if (!OXTListCreateMutable('\n', &t_list))
			return false;
		do
		{
			if (pgptr->gethilite())
			{
				OXTAutoStringRef t_string;
				if (!pgptr -> copytextasstringref(&t_string))
					return false;
				if (!OXTListAppend(*t_list, *t_string))
					return false;
			}
			pgptr = pgptr->next();
		}
		while (pgptr != paragraphs);

		if (!OXTListCopyAsString(*t_list, r_string))
			return false;

		return true;
	}
	else
	{
		findex_t si, ei;
		if (selectedmark(False, si, ei, False))
			return returntext(si, ei, r_string);
		r_string = OXTValueRetain(kOXTEmptyString);
		return true;
	}
}

// SN-2014-04-04 [[ CombiningChars ]] We need to pay attention whether we are execpted characters or codeunit
// indices as a return value.
// MW-2014-05-28: [[ Bug 11928 ]] The 'inc_cr' parameter is not necessary - this is determined
//   by 'whole' - i.e. if 'whole' is true then select the whole paragraph inc CR.
Boolean OXTField::selectedmark(Boolean whole, int4 &si, int4 &ei, Boolean force, bool p_char_indices)
{
    // SN-2014-04-03 selectedchunk return codepoint range instead of char range
    OXTRange t_cu_range;
    OXTRange t_char_range;
    
	OXTParagraph *pgptr = paragraphs;
	si = ei = 0;
	if (flags & F_LIST_BEHAVIOR)
	{
		// MW-2005-01-12: [[Crash]] If selectedLine of a field is accessed when the field is closed
		//   we get a crash
		if (pgptr == NULL)
			return False;
			
		while (!pgptr->gethilite())
		{
            si += pgptr->gettextlengthcr(p_char_indices);
            
			pgptr = pgptr->next();
			if (pgptr == paragraphs)
				return False;
		}
		ei = si;
		ei += pgptr->gettextlengthcr(p_char_indices);
		pgptr = pgptr->next();
		while (pgptr != paragraphs && pgptr->gethilite())
		{
			ei += pgptr->gettextlengthcr(p_char_indices);
			pgptr = pgptr->next();
		}
		ei--;
	}
	else
	{
		findex_t s, e;
		if (!force && activefield != this)
			return False;
		if (firstparagraph == NULL)
		{
			firstparagraph = lastparagraph = focusedparagraph;
			firsty = focusedy;
		}
		if (!focusedparagraph->isselection() && firstparagraph == lastparagraph)
		{
			while (pgptr != focusedparagraph)
			{
                si += pgptr -> gettextlengthcr(p_char_indices);
				pgptr = pgptr->next();
			}
			if (whole)
            {
                ei = si + focusedparagraph->gettextlengthcr(p_char_indices);
            }
			else
			{
				focusedparagraph->getselectionindex(s, e);
                if (p_char_indices)
                {
                    t_cu_range . offset = 0;
                    t_cu_range . length = s;
                    OXTOrTellScript(OXTStringUnmapIndices(focusedparagraph -> GetInternalStringRef(), kOXTCharChunkTypeGrapheme, t_cu_range, t_char_range));
                    ei = si += t_char_range . length;
                }
                else
                    ei = si += s;
			}
		}
		else
		{
			while (pgptr != firstparagraph)
			{
                si += pgptr->gettextlengthcr(p_char_indices);                
				pgptr = pgptr->next();
			}
			ei = si;
			if (!whole)
			{
				pgptr->getselectionindex(s, e);
                if (p_char_indices)
                {
                    t_cu_range . offset = 0;
                    t_cu_range . length = s;
                    OXTOrTellScript(OXTStringUnmapIndices(pgptr -> GetInternalStringRef(), kOXTCharChunkTypeGrapheme, t_cu_range, t_char_range));
                    si += t_char_range . length;
                }
                else
                    si += s;
			}
			while (pgptr != lastparagraph)
			{
                ei += pgptr->gettextlengthcr(p_char_indices);                
				pgptr = pgptr->next();
			}
			if (whole)
			{
                ei += pgptr->gettextlengthcr(p_char_indices);
                
				if (pgptr->next() == paragraphs)
					ei--;
			}
			else
			{
				pgptr->getselectionindex(s, e);
                if (p_char_indices)
                {
                    t_cu_range . offset = 0;
                    t_cu_range . length = e;
                    OXTOrTellScript(OXTStringUnmapIndices(pgptr -> GetInternalStringRef(), kOXTCharChunkTypeGrapheme, t_cu_range, t_char_range));
                    ei += t_char_range . length;
                }
                else
                    ei += e;
			}
		}
//        MW-2014-05-28: [[ Bug 11928 ]] 
//		if (include_cr && pgptr != NULL && e == pgptr->gettextlength() && pgptr->next() != paragraphs)
//			ei++;
	}
    
	return True;
}

bool OXTField::returnchunk(findex_t p_si, findex_t p_ei, OXTStringRef& r_chunk, bool p_char_indices)
{
    OXTExecContext ctxt(nil, nil, nil);
	uinteger_t t_number;
	GetNumber(ctxt, 0, t_number);

	// MW-2012-02-23: [[ CharChunk ]] Map the internal field indices (si, ei) to
	//   char indices.
    // SN-2014-02-11: [[ Unicodify ]] The functions calling returnchunk already have field indices.
    // SN-2014-05-16 [[ Bug 12432 ]] Re-establish unresolving of the chars indices
    if (!p_char_indices)
        unresolvechars(0, p_si, p_ei);
	
	const char *sptr = parent->gettype() == CT_CARD && getstack()->hcaddress()
										 ? "char %d to %d of card field %d" : "char %d to %d of field %d";
	return OXTStringFormat(r_chunk, sptr, p_si + 1, p_ei, t_number);
}

bool OXTField::returnline(findex_t si, findex_t ei, OXTStringRef& r_string)
{
    OXTExecContext ctxt(nil, nil, nil);
	uinteger_t t_number;
	GetNumber(ctxt, 0, t_number);

	uint4 line = 0;
	int4 offset = 0;
	// OXT-Beyond: the paragraphs of the field's text on its card, which a
	//   field that is not open (a find in a stack that was never opened, as
	//   with -ui or in a stack loaded but not shown) has only in its card
	//   data: "paragraphs" is nil then, and "the foundLine" crashed. For an
	//   open field resolveparagraphs(0) is "paragraphs", as before.
	OXTParagraph *pgptr = resolveparagraphs(0);
	if (pgptr == nil)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return true;
	}
	do
	{
		line++;
		offset += pgptr->gettextlengthcr();
		pgptr = pgptr->next();
	}
	while (offset <= si);
	if (offset >= ei)
	{
		const char *sptr = parent->gettype() == CT_CARD && getstack()->hcaddress()
											 ? "line %d of card field %d" : "line %d of field %d";
		return OXTStringFormat(r_string, sptr, line, t_number);
	}
	else
	{
		uint4 endline = line;
		do
		{
			endline++;
			offset += pgptr->gettextlengthcr();
			pgptr = pgptr->next();
		}
		while (offset < ei);
		const char *sptr = parent->gettype() == CT_CARD && getstack()->hcaddress()
											 ? "line %d to %d of card field %d" : "line %d to %d of field %d";
		return OXTStringFormat(r_string, sptr, line, endline, t_number);
	}
}

//unicode fine
bool OXTField::returnloc(findex_t si, OXTStringRef& r_string)
{
	// MW-2006-04-26: If the field is not opened we cannot call indextoloc so must return empty.
	if (!opened)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return true;
	}

	findex_t ei = si;
	OXTParagraph *pgptr = indextoparagraph(paragraphs, si, ei);
	coord_t x, y;
	pgptr->indextoloc(si, fixedheight, x, y);

	// MW-2012-01-25: [[ FieldMetrics ]] The x, y are in paragraph coords, so
	//   translate to field, then card.
	return OXTStringFormat(r_string, "%d,%d", OXTRealToInteger<int32_t>(x + getcontentx()), OXTRealToInteger<int32_t>(y + paragraphtoy(pgptr) + getcontenty()));
}

bool OXTField::returntext(findex_t p_si, findex_t p_ei, OXTStringRef& r_string)
{
	return exportastext(0, p_si, p_ei, r_string);
}

void OXTField::charstoparagraphs(findex_t si, findex_t ei, OXTParagraph*& rsp, OXTParagraph*& rep, uint4& rsl, uint4& rel)
{
	OXTParagraph *sp, *ep;
	uint4 sl, el;

	OXTParagraph *pgptr = paragraphs;
	int4 offset = 0;

	si -= 1;

	sl = 0;
	do
	{
		sl++;
		sp = pgptr;
		offset += pgptr->gettextlengthcr();
		pgptr = pgptr->next();
	}
	while (offset < si);

	el = sl;
	ep = sp;
	if (offset < ei)
	{
		do
		{
			el++;
			ep = pgptr;
			offset += pgptr->gettextlengthcr();
			pgptr = pgptr->next();
		}
		while (offset < ei);
	}

	rsp = sp;
	rep = ep;

	rsl = sl;
	rel = el;
}

void OXTField::linestoparagraphs(findex_t si, findex_t ei, OXTParagraph*& rsp, OXTParagraph*& rep)
{
	OXTParagraph *sp, *ep;

	OXTParagraph *pgptr = paragraphs;
	int4 offset = 0;

	do
	{
		offset++;
		sp = pgptr;
		pgptr = pgptr->next();
	}
	while (offset < si);

	ep = sp;
	if (offset < ei)
	{
		do
		{
			offset++;
			ep = pgptr;
			pgptr = pgptr->next();
		}
		while (offset < ei);
	}

	rsp = sp;
	rep = ep;
}

OXTParagraph *OXTField::cloneselection()
{
	OXTParagraph *t_paragraphs;
	return cloneselection(t_paragraphs) ? t_paragraphs : NULL;
}

bool OXTField::cloneselection(OXTParagraph *&r_paragraphs)
{
	r_paragraphs = NULL;
	OXTParagraph *cutptr = NULL;
	if (flags & F_LIST_BEHAVIOR)
	{
		OXTParagraph *pgptr = paragraphs;
		do
		{
			if (pgptr->gethilite())
			{
				OXTParagraph *tpgptr = OXTMemoryHasRoom() ? OXTParagraph::Copy(*pgptr) : NULL;
				if (tpgptr == NULL)
				{
					OXTFieldFreeParagraphs(cutptr);
					return false;
				}
				tpgptr->appendto(cutptr);
			}
			pgptr = pgptr->next();
		}
		while (pgptr != paragraphs);
	}
	else
	{
		if ((focusedparagraph == NULL || !focusedparagraph->isselection())
						&& firstparagraph == lastparagraph)
			return true;
		OXTParagraph *pgptr = firstparagraph;
		if (pgptr == NULL)
			return true;
		for (;;)
		{
			OXTParagraph *t_copy = OXTMemoryHasRoom() ? pgptr->copyselection() : NULL;
			if (t_copy == NULL)
			{
				OXTFieldFreeParagraphs(cutptr);
				return false;
			}
			t_copy->appendto(cutptr);
			if (pgptr == lastparagraph)
				break;
			pgptr = pgptr->next();
		}
		// MW-2007-10-11: [[ Bug 1531 ]] - No check necessary here:
		//   if the user wishes to copy the line-ending at the end of a paragraph
		//   they can do so by selecting up until the beginning of the next
		//   paragraph
	}
	r_paragraphs = cutptr;
	return true;
}


bool OXTField::pickleselection(OXTDataRef& r_string)
{
	// MW-2012-02-17: [[ SplitTextAttrs ]] When pickling in the field, make the
	//   styledtext's parent the field so that font attr inheritence works.
	OXTParagraph *t_paragraphs;
	if (!cloneselection(t_paragraphs))
		return false;
	OXTStyledText t_styled_text;
	t_styled_text . setparent(this);
	t_styled_text . setparagraphs(t_paragraphs);
	
	OXTDataRef t_data = nil;
	OXTObject::pickle(&t_styled_text, 0, t_data);
	if (t_data == nil)
		return false;

	r_string = t_data;
	return true;
}

// Will reflow
void OXTField::cuttext()
{
	OXTScrollMessagesWait t_wait;

	// OXT-Beyond: what is cut has to be on the clipboard before it goes. It was
	// lost if another program kept the clipboard to itself.
	if (!copytext())
	{
		OXTScriptResultSet("can't write to clipboard");
		return;
	}
	
	// (A handler of undoChanged may delete the field)
	OXTObjectKeeper t_keeper(this);

	// MW-2012-02-16: [[ Bug ]] Bracket any actions that result in
	//   textChanged message by a lock screen pair.
	OXTRedrawLockScreen();
	removecursor();
	deleteselection(True);
	
	// MW-2012-03-16: [[ Bug 3173 ]] Make sure the width is updated and such
	//   so that the caret repositions itself correctly.
	do_recompute(true);
	layer_redrawall();
	
	replacecursor(True, True);
	state |= CS_CHANGED;

	// MW-2012-09-21: [[ Bug 10401 ]] Make sure we unlock the screen!.
	OXTRedrawUnlockScreen();
	
	// MW-2012-02-08: [[ TextChanged ]] Invoke textChanged as this method
	//   was called as a result of a user action (cut key, cut command). 
	textchanged();
}

bool OXTField::copytext()
{
    // Do nothing if there is nothing to copy
    if (!focusedparagraph->isselection() && firstparagraph == lastparagraph)
		return true;

    // OXT-Beyond: nor if the selection has come to nothing. Extended with Shift
    //   past the first line from its start (or past the last from its end), it
    //   still counts as one, but copying it only emptied the clipboard.
    if (firstparagraph != nil && firstparagraph == lastparagraph)
    {
        findex_t t_start, t_end;
        firstparagraph->getselectionindex(t_start, t_end);
        if (t_start == t_end)
            return true;
    }

    // Serialise the text. What the clipboard has stays there if that fails, and
    // what was to be cut stays in the field.
	OXTAutoDataRef t_data;
	if (!pickleselection(&t_data))
		return false;
	
    // Clear the clipboard and copy the selection to it, as one change: other
    // programs can put something else on a clipboard that is empty.
    OXTClipboard::AutoLock t_lock(OXTClipboard::GetSystemClipboard(), true);
    OXTClipboard::GetSystemClipboard()->Clear();
    OXTClipboard::GetSystemClipboard()->AddLiveCodeStyledText(*t_data);
    return t_lock.Unlock();
}

void OXTField::cuttextindex(uint4 parid, findex_t si, findex_t ei)
{
	if (!opened || getcard()->getid() != parid)
		return;
	seltext(si, ei, False);
	cuttext();
}

void OXTField::copytextindex(uint4 parid, findex_t si, findex_t ei)
{
	if (!opened || getcard()->getid() != parid)
		return;
	seltext(si, ei, False);
	copytext();
}

// MW-2006-04-26: Only paste text into open fields. Also, we should honor dodel
//   regardless.
void OXTField::pastetext(OXTParagraph *newtext, Boolean dodel)
{
	OXTScrollMessagesWait t_wait;

	// A handler of undoChanged may delete the field, or close it
	// (Without the memory for the text nothing is deleted for it)
	OXTObjectKeeper t_keeper(this);
	if ((flags & F_LOCK_TEXT) == 0 && !getstack()->islocked() && newtext != NULL && opened && hasroomforcopyof(newtext))
	{
		OXTUndoForget();
		deleteselection(False);

		// The text goes with the selection that it replaces, or has a record of its own
		if (stillopen())
		{
			findex_t si, ei;
			selectedmark(False, si, ei, True);
			Ustruct *us = OXTUndoGetState(this);
			if (us == nil || us->type != UT_DELETE_TEXT || us->ud.text.data == NULL || us->ud.text.index != (uint4)si)
			{
				OXTUndoForget();
				us = new (nothrow) Ustruct(UT_TYPE_TEXT);
				us->ud.text.index = si;
				OXTUndoSave(this, us);
			}
		}

		findex_t t_index = insertparagraph(newtext);
		Ustruct *us = OXTUndoGetState(this);
		if (t_index >= 0 && us != nil && us->ud.text.index == (uint4)t_index
			&& ((us->type == UT_DELETE_TEXT && us->ud.text.data != NULL)
				|| (us->type == UT_TYPE_TEXT && us->ud.text.newchars == 0)))
		{
			us->type = UT_TYPE_TEXT;
			us->ud.text.newchars = getpgsize(newtext) - 1;
		}
		// MW-2012-03-16: [[ Bug ]] When pasting text ensure we replace the cursor
		//   forcing a scroll in view.
		replacecursor(True, True);
	}

	if (dodel)
		while (newtext != NULL)
		{
			OXTParagraph *tpgptr;
			tpgptr = newtext->remove(newtext);
			delete tpgptr;
		}
}

void OXTField::movetext(OXTParagraph *newtext, findex_t p_to_index)
{
	OXTScrollMessagesWait t_wait;

	// A handler of undoChanged may delete the field, or close it
	// (Without the memory for the text it stays where it is)
	OXTObjectKeeper t_keeper(this);
	if ((flags & F_LOCK_TEXT) == 0 && !getstack()->islocked() && opened && hasroomforcopyof(newtext))
	{
		findex_t si, ei;
		selectedmark(False, si, ei, False);
		if (si < p_to_index)
			p_to_index -= ei - si;

		OXTUndoForget();
		deleteselection(False);

		// (Or it has done something else that can be undone)
		Ustruct *us = OXTUndoGetState(this);
		if (us != nil && us->type == UT_DELETE_TEXT && us->ud.text.index == (uint4)si)
		{
			us->type = UT_MOVE_TEXT;
			us->ud.text.newchars = getpgsize(newtext) - 1;
			us->ud.text.old_index = us->ud.text.index;
			us->ud.text.index = p_to_index;
		}
		seltext(p_to_index, p_to_index, True);
		insertparagraph(newtext);
	}

	while (newtext != NULL)
	{
		OXTParagraph *tpgptr;
		tpgptr = newtext->remove(newtext);
		delete tpgptr;
	}
}

void OXTField::deletetext(findex_t si, findex_t ei)
{
	OXTScrollMessagesWait t_wait;

	OXTParagraph *t_deleted_text;
	t_deleted_text = clonetext(si, ei);
	if (t_deleted_text == NULL)
		return;

	// (A handler of undoChanged may delete the field)
	OXTObjectKeeper t_keeper(this);
	Ustruct *us;
	us = new (nothrow) Ustruct(UT_DELETE_TEXT);
	us->ud.text.index=si;
	us->ud.text.data = t_deleted_text;
	OXTUndoSave(this, us);
	if (!isdeleted())
		settextindex(0, si, ei, kOXTEmptyString, True);
}

OXTParagraph *OXTField::clonetext(findex_t si, findex_t ei)
{
	OXTParagraph *t_paragraph;
	t_paragraph = verifyindices(paragraphs, si, ei);

	OXTParagraph *t_new_paragraphs;
	t_new_paragraphs = NULL;

	findex_t l;
	do
	{
		l = t_paragraph -> gettextlengthcr();
		
		OXTParagraph *t_new_paragraph = NULL;
		if (OXTMemoryHasRoom())
			t_new_paragraph = t_paragraph -> copystring(si, OXTU_min(l - 1, ei));
		if (t_new_paragraph == NULL)
		{
			OXTFieldFreeParagraphs(t_new_paragraphs);
			return NULL;
		}
		if (t_new_paragraphs == NULL)
			t_new_paragraphs = t_new_paragraph;
		else
			t_new_paragraph -> appendto(t_new_paragraphs);

		si = 0;
		ei -= l;
		t_paragraph = t_paragraph -> next();
	}
	while(ei >= 0 && t_paragraph != paragraphs);

	return t_new_paragraphs;
}

findex_t OXTField::insertparagraph(OXTParagraph *newtext)
{
	OXTScrollMessagesWait t_wait;

	if (!stillopen())
		return -1;

	uint4 oldflags = flags;
	flags &= ~F_VISIBLE;
	deleteselection(False);
	// (A handler of undoChanged may have changed the others, or closed the field)
	oldflags = flags | (oldflags & F_VISIBLE);
	if (!stillopen())
	{
		flags = oldflags;
		return -1;
	}

	findex_t t_index, t_end;
	selectedmark(False, t_index, t_end, True);
    // MW-2014-06-10: [[ Bug 12589 ]] Make sure the paragraph's selection is unset.
    //   If we don't do this portions of the paragraph will still think they are
    //   selected causing strange behavior.
    focusedparagraph -> deleteselection();
	uncountparagraph(focusedparagraph);
	focusedparagraph->split();
	OXTParagraph *oldend = focusedparagraph->next();
	OXTParagraph *pgptr = newtext;
	OXTParagraph *tfptr = focusedparagraph;
	do
	{
		OXTParagraph *newptr = new (nothrow) OXTParagraph(*pgptr);
		newptr->setparent(this);
		newptr->open(m_font);
		tfptr->append(newptr);
		pgptr = pgptr->next();
		tfptr = tfptr->next();
	}
	while (pgptr != newtext && OXTOrTellScript(OXTMemoryHasRoom()));
	focusedparagraph->join();
	updateparagraph(True, False, False);
	while (focusedparagraph->next() != oldend)
	{
		focusedy += focusedparagraph->getheight(fixedheight);
		focusedparagraph = focusedparagraph->next();
		updateparagraph(True, False, False);
	}
	uncountparagraph(focusedparagraph);
	findex_t si = focusedparagraph->gettextlength();
	focusedparagraph->join();
	firstparagraph = lastparagraph = NULL;
	flags = oldflags;
	updateparagraph(True, True);
	coord_t x, y;
	focusedparagraph->indextoloc(si, fixedheight, x, y);

	// MW-2012-01-25: [[ FieldMetrics ]] Translate the para coords to field, then
	//   card.
	x += getcontentx();
	y += getcontenty() + focusedy;
	firstparagraph = lastparagraph = NULL;
	setfocus(OXTRealToInteger<int4>(x), OXTRealToInteger<int4>(y));
	state |= CS_CHANGED;
	return t_index;
}

////////////////////////////////////////////////////////////////////////////////
