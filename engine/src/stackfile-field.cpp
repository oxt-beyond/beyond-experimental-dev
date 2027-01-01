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

// Fields in a stack file, and the text of a card in one: its paragraphs, and the
// runs of a paragraph that have a font, a color, a link or metadata of their own.

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "stack.h"
#include "cdata.h"
#include "field.h"
#include "scrolbar.h"
#include "paragraf.h"
#include "OXTBlock.h"
#include "segment.h"
#include "styledtext.h"
#include "util.h"
#include "font.h"
#include "objectstream.h"
#include "exec-interface.h"
#include "stackfileformat.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

#define FIELD_EXTRA_TEXTDIRECTION   (1 << 0)
// SN-2015-04-30: [[ Bug 15175 ]] TabAlignment flag added
#define FIELD_EXTRA_TABALIGN        (1 << 1)
#define FIELD_EXTRA_KEYBOARDTYPE    (1 << 2)
#define FIELD_EXTRA_RETURNKEYTYPE    (1 << 3)

IO_stat OXTField::extendedsave(OXTObjectOutputStream& p_stream, uint4 p_part, uint32_t p_version)
{
	uint32_t t_size, t_flags;
	t_size = 0;
	t_flags = 0;
    
    // MW-2014-06-20: [[ Bug 13315 ]] Save the textDirection of the field
    if (text_direction != kOXTTextDirectionAuto)
    {
        t_flags |= FIELD_EXTRA_TEXTDIRECTION;
        t_size += sizeof(uint8_t);
    }
    
    // SN-2015-04-30: [[ Bug 15175 ]] Save the tabalign property of the field
    if (nalignments != 0)
    {
        t_flags |= FIELD_EXTRA_TABALIGN;
        // Save number of tab alignments, and then each of them.
        t_size += sizeof(uint16_t);
        t_size += sizeof(int8_t) * nalignments;
    }
    
    if (keyboard_type != kOXTInterfaceKeyboardTypeNone)
    {
        t_flags |= FIELD_EXTRA_KEYBOARDTYPE;
        t_size += sizeof(int8_t);
    }
    
    if (return_key_type != kOXTInterfaceReturnKeyTypeNone)
    {
        t_flags |= FIELD_EXTRA_RETURNKEYTYPE;
        t_size += sizeof(int8_t);
    }

	IO_stat t_stat;
	t_stat = p_stream . WriteTag(t_flags, t_size);

    if (t_stat == IO_NORMAL && (t_flags & FIELD_EXTRA_TEXTDIRECTION))
        t_stat = p_stream . WriteU8(text_direction);

    if (t_stat == IO_NORMAL && (t_flags & FIELD_EXTRA_TABALIGN))
    {
        t_stat = p_stream . WriteU16(nalignments);

        for (uint2 i = 0; i < nalignments && t_stat == IO_NORMAL; ++i)
            t_stat = p_stream . WriteS8((int8_t)alignments[i]);
    }
    
    if (t_stat == IO_NORMAL && (t_flags & FIELD_EXTRA_KEYBOARDTYPE))
    {
        t_stat = p_stream . WriteS8((int8_t)keyboard_type);
    }
    
    if (t_stat == IO_NORMAL && (t_flags & FIELD_EXTRA_RETURNKEYTYPE))
    {
        t_stat = p_stream . WriteS8((int8_t)return_key_type);
    }
    
    if (t_stat == IO_NORMAL)
		t_stat = OXTObject::extendedsave(p_stream, p_part, p_version);
    
	return t_stat;
}

IO_stat OXTField::extendedload(OXTObjectInputStream& p_stream, uint32_t p_version, uint4 p_length)
{
    IO_stat t_stat;
	t_stat = IO_NORMAL;
    
    if (p_length > 0)
    {
		uint4 t_flags, t_length, t_header_length;
		t_stat = checkloadstat(p_stream . ReadTag(t_flags, t_length, t_header_length));
        
		if (t_stat == IO_NORMAL)
			t_stat = checkloadstat(p_stream . Mark());
        
        // MW-2014-06-20: [[ 13315 ]] Load the textDirection of the field.
        if (t_stat == IO_NORMAL && (t_flags & FIELD_EXTRA_TEXTDIRECTION) != 0)
        {
            uint8_t t_value;
            t_stat = checkloadstat(p_stream . ReadU8(t_value));
            if (t_stat == IO_NORMAL)
                text_direction = (OXTTextDirection)t_value;
        }

        // SN-2015-04-30: [[ Bug 15175 ]] Read the tablAlign property, if saved
        if (t_stat == IO_NORMAL && (t_flags & FIELD_EXTRA_TABALIGN) != 0)
        {
            uint16_t t_nalign;
            intenum_t *t_alignments;
            t_alignments = NULL;

            t_stat = checkloadstat(p_stream . ReadU16(t_nalign));

            if (t_stat == IO_NORMAL && t_nalign != 0)
            {
                if (!OXTMemoryAllocate(sizeof(intenum_t) * t_nalign, t_alignments))
                    t_stat = checkloadstat(IO_ERROR);

                for (uint2 i = 0; i < t_nalign && t_stat == IO_NORMAL; ++i)
                {
                    int8_t t_align;
                    if ((t_stat = checkloadstat(p_stream . ReadS8(t_align))) == IO_NORMAL)
                        t_alignments[i] = t_align;
                }

                if (t_stat == IO_NORMAL)
                {
                    nalignments = t_nalign;
                    alignments = t_alignments;
                }
                else
                    OXTMemoryDelete(t_alignments);
            }
        }
        
        if (t_stat == IO_NORMAL && (t_flags & FIELD_EXTRA_KEYBOARDTYPE) != 0)
        {
            int8_t t_value;
            t_stat = checkloadstat(p_stream . ReadS8(t_value));
            if (t_stat == IO_NORMAL)
            {
                keyboard_type = static_cast<OXTInterfaceKeyboardType>(t_value);
            }
        }
        
        if (t_stat == IO_NORMAL && (t_flags & FIELD_EXTRA_RETURNKEYTYPE) != 0)
        {
            int8_t t_value;
            t_stat = checkloadstat(p_stream . ReadS8(t_value));
            if (t_stat == IO_NORMAL)
            {
                return_key_type =  static_cast<OXTInterfaceReturnKeyType>(t_value);
            }
        }
        
        if (t_stat == IO_NORMAL)
            t_stat = checkloadstat(p_stream . Skip(t_length));
        
        if (t_stat == IO_NORMAL)
            p_length -= t_length + t_header_length;
    }
    
	if (t_stat == IO_NORMAL)
		t_stat = OXTObject::extendedload(p_stream, p_version, p_length);
    
	return t_stat;
}

IO_stat OXTField::save(IO_handle stream, uint4 p_part, bool p_force_ext, uint32_t p_version)
{
	IO_stat stat;
	int4 savex = textx;
	int4 savey = texty;

	if ((stat = IO_write_uint1(OT_FIELD, stream)) != IO_NORMAL)
		return stat;

    // AL-2014-09-12: [[ Bug 13315 ]] Force an extension if field has explicit textDirection.
    // SN-2015-04-30: [[ Bug 15175 ]] Force an extension if field has tabalign.
    bool t_has_extension;
    t_has_extension = text_direction != kOXTTextDirectionAuto ||
                      nalignments != 0 ||
                      keyboard_type != kOXTInterfaceKeyboardTypeNone ||
                      return_key_type != kOXTInterfaceReturnKeyTypeNone;
    
    if ((stat = OXTObject::save(stream, p_part, t_has_extension || p_force_ext, p_version)) != IO_NORMAL)
		return stat;

	if ((stat = IO_write_int2(leftmargin, stream)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write_int2(rightmargin, stream)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write_int2(topmargin, stream)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write_int2(bottommargin, stream)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write_int2(indent, stream)) != IO_NORMAL)
		return stat;
	if (flags & F_TABS)
	{
		if ((stat = IO_write_uint2(ntabs, stream)) != IO_NORMAL)
			return stat;
		uint2 i;
		for (i = 0 ; i < ntabs ; i++)
			if ((stat = IO_write_uint2(tabs[i], stream)) != IO_NORMAL)
				return stat;
	}
	if ((stat = savepropsets(stream, p_version)) != IO_NORMAL)
		return stat;
	if (fdata != NULL)
	{
		if (opened)
		{
			resetparagraphs();
			fdata->setparagraphs(paragraphs);
		}

		// If p_part != 0, and the field is shared, we only want to save the '0' part.
		if (getflag(F_SHARED_TEXT))
		{
			OXTCdata *tptr;
			tptr = getcarddata(fdata, 0, False);
			if (tptr != NULL)
				if ((stat = tptr -> save(stream, OT_FDATA, 0, this, p_version)) != IO_NORMAL)
					return stat;
		}
		else
		{
			OXTCdata *tptr = fdata;
			do
			{
				if ((stat = tptr->save(stream, OT_FDATA, p_part, this, p_version)) != IO_NORMAL)
					return stat;
				tptr = tptr->next();
			}
			while (tptr != fdata);
		}
	}
	if (vscrollbar != NULL)
		if ((stat = vscrollbar->save(stream, p_part, p_force_ext, p_version)) != IO_NORMAL)
			return stat;
	if (hscrollbar != NULL)
		if ((stat = hscrollbar->save(stream, p_part, p_force_ext, p_version)) != IO_NORMAL)
			return stat;
	if (opened)
	{
		// OK-2009-01-27: [[Bug 6884]] - Prevent messages being sent here as code execution while saving
		// is a bad idea.
		setstate(True, CS_NO_MESSAGES);

		if (fdata == NULL)
			resetparagraphs();
		do_recompute(false);
		hscroll(savex - textx, False);
		vscroll(savey - texty, False);
		resetscrollbars(True);

		setstate(False, CS_NO_MESSAGES);
	}
	return IO_NORMAL;
}

IO_stat OXTField::load(IO_handle stream, uint32_t version)
{
	IO_stat stat;

	if ((stat = OXTObject::load(stream, version)) != IO_NORMAL)
		return checkloadstat(stat);
	if ((stat = IO_read_int2(&leftmargin, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	if ((stat = IO_read_int2(&rightmargin, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	if ((stat = IO_read_int2(&topmargin, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	if ((stat = IO_read_int2(&bottommargin, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	if ((stat = IO_read_int2(&indent, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	if (flags & F_TABS)
	{
		if ((stat = IO_read_uint2(&ntabs, stream)) != IO_NORMAL)
			return checkloadstat(stat);
		// OXT-Beyond: C heap memory, as the copy constructor says.
		if (!OXTMemoryNewArray(ntabs, tabs))
		{
			ntabs = 0;
			return checkloadstat(IO_ERROR);
		}
		uint2 i;
		for (i = 0 ; i < ntabs ; i++)
			if ((stat = IO_read_uint2(&tabs[i], stream)) != IO_NORMAL)
				return checkloadstat(stat);
	}
	if (version <= kOXTStackFileFormatVersion_2_0)
	{
		rect = OXTU_reduce_rect(rect, OXTfocuswidth);
		if (flags & F_LIST_BEHAVIOR)
			flags |= F_TRAVERSAL_ON;
	}
	if (flags & F_VGRID)
		flags |= F_DONT_WRAP;
	if ((stat = loadpropsets(stream, version)) != IO_NORMAL)
		return checkloadstat(stat);
	while (True)
	{
		if (!OXTMemoryHasRoom())
			return checkloadstat(IO_ERROR);

		uint1 type;
		if ((stat = IO_read_uint1(&type, stream)) != IO_NORMAL)
			return checkloadstat(stat);
		if (type == OT_FDATA)
		{
			OXTAutoPointer<OXTCdata> newfdata = new (nothrow) OXTCdata;
			if ((stat = newfdata->load(stream, this, version)) != IO_NORMAL)
				return checkloadstat(stat);
			newfdata.Release()->appendto(fdata);
		}
		else
			if (type == OT_SCROLLBAR)
			{
				if (flags & F_VSCROLLBAR && vscrollbar == NULL)
				{
					vscrollbar = new (nothrow) OXTScrollbar;
					vscrollbar->setparent(this);
					if ((stat = vscrollbar->load(stream, version)) != IO_NORMAL)
						return checkloadstat(stat);
					vscrollbar->setflag(getflag(F_DISABLED), F_DISABLED);
					vscrollbar->allowmessages(False);
					vscrollbar->setembedded();
					scrollbarwidth = vscrollbar->getrect().width;
				}
				else
					if (flags & F_HSCROLLBAR && hscrollbar == NULL)
					{
						hscrollbar = new (nothrow) OXTScrollbar;
						hscrollbar->setparent(this);
						if ((stat = hscrollbar->load(stream, version)) != IO_NORMAL)
							return checkloadstat(stat);
						hscrollbar->setflag(getflag(F_DISABLED), F_DISABLED);
						hscrollbar->allowmessages(False);
						hscrollbar->setembedded();
						if (!(flags & F_VSCROLLBAR))
							scrollbarwidth = hscrollbar->getrect().height;
					}
					else
					{
						OXTS_seek_cur(stream, -1);
						break;
					}
			}
			else
			{
				OXTS_seek_cur(stream, -1);
				break;
			}
	}

	// OXT-Beyond: In a damaged file a scroll bar can be missing that the flags
	//   say the field has. Opening the field went to it, and the engine ended.
	if (vscrollbar == NULL)
		flags &= ~F_VSCROLLBAR;
	if (hscrollbar == NULL)
		flags &= ~F_HSCROLLBAR;
	return IO_NORMAL;
}

////////////////////////////////////////////////////////////////////////////////

// Reads the paragraphs that come next in the file. Those that could be read are in x_paragraphs,
// whatever the result is.
static IO_stat load_paragraphs(IO_handle stream, OXTField *p_field, uint32_t version, OXTParagraph*& x_paragraphs)
{
	while (true)
	{
		// (The file says how many there are)
		if (!OXTMemoryHasRoom())
			return IO_ERROR;

		IO_stat stat;
		uint1 type;
		if ((stat = IO_read_uint1(&type, stream)) != IO_NORMAL)
			return stat;

		// MW-2012-03-04: [[ StackFile5500 ]] Handle either the paragraph or extended
		//   paragraph tag.
		if (type != OT_PARAGRAPH && type != OT_PARAGRAPH_EXT)
		{
			OXTS_seek_cur(stream, -1);
			return IO_NORMAL;
		}

		OXTAutoPointer<OXTParagraph> newpar = new (nothrow) OXTParagraph;
		if (p_field != nullptr)
			newpar->setparent(p_field);

		// MW-2012-03-04: [[ StackFile5500 ]] If the paragraph tab was the extended
		//   variant, then pass the correct is_ext parameter.
		if ((stat = newpar->load(stream, version, type == OT_PARAGRAPH_EXT)) != IO_NORMAL)
			return stat;
		newpar.Release()->appendto(x_paragraphs);
	}
}

IO_stat OXTCdata::load(IO_handle stream, OXTObject *parent, uint32_t version)
{
	IO_stat stat;

	if ((stat = IO_read_uint4(&id, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	compact = false;
	if (parent->gettype() == CT_BUTTON)
	{
		uint1 set;
		stat = IO_read_uint1(&set, stream);
		data = reinterpret_cast<void *>(uintptr_t(set ? 1 : 0));
		return checkloadstat(stat);
	}
	else
	{
		compact = (id & COMPACT_PARAGRAPHS) != 0;
		id &= ~COMPACT_PARAGRAPHS;
		if (compact)
		{
			// MW-2013-11-19: [[ UnicodeFileFormat ]] This flag is never set by newer engines
			//   so is just legacy.
			char *string;
			if ((stat = IO_read_cstring_legacy(string, stream, sizeof(uint1))) != IO_NORMAL)
				return checkloadstat(stat);
			data = string;
		}
		else
		{
			OXTParagraph *paragraphs = NULL;
			stat = load_paragraphs(stream, static_cast<OXTField *>(parent), version, paragraphs);
			data = paragraphs;
			return checkloadstat(stat);
		}
	}
	return IO_NORMAL;
}

IO_stat OXTCdata::save(IO_handle stream, Object_type type, uint4 p_part, OXTObject *p_parent, uint32_t p_version)
{
	IO_stat stat;

	// If p_part is non-zero it means we only want to save data specific
	// to a given card. In this case, we simply don't save the rest.
	if (p_part != 0 && id != p_part)
		return IO_NORMAL;

	uint4 t_id = p_part != 0 ? 0 : id;
	if (type == OT_FDATA)
	{
		// A field's text has only 31 bits for the id of its card. Where another card has an id that is the same in those,
		// its text must not become that of this one: it stays away, as what such an id had ever did.
		if ((t_id & COMPACT_PARAGRAPHS) != 0 && p_parent != nil
			&& p_parent->getstack()->findcardbyid(t_id & ~COMPACT_PARAGRAPHS) != nil)
			return IO_NORMAL;
		t_id = (t_id & ~COMPACT_PARAGRAPHS) | (compact ? COMPACT_PARAGRAPHS : 0);
	}

	if ((stat = IO_write_uint1(type, stream)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write_uint4(t_id, stream)) != IO_NORMAL)
		return stat;
	if (type == OT_BDATA)
	{
		uint1 set = data ? 1 : 0;
		return IO_write_uint1(set, stream);
	}
	else
		if (compact)
		{
			// MW-2013-11-19: [[ UnicodeFileFormat ]] This flag is never set by newer engines
			//   so is just legacy. (Indeed, this codepath should never be hit!).
			return IO_write_cstring_legacy((char *)data, stream, sizeof(uint1));
		}
		else
		{
			OXTParagraph *tptr = (OXTParagraph *)data;
			if (tptr != NULL)
				do
				{
                    // Ensure field's saved OXTCdata paragraphs have a parent when needed
                    if (p_parent != nil)
                        tptr -> setparent(OXTObjectCast<OXTField>(p_parent));
					if ((stat = tptr->save(stream, p_part, p_version)) != IO_NORMAL)
						return stat;
					tptr = (OXTParagraph *)tptr->next();
				}
				while (tptr != data);
		}
	return IO_NORMAL;
}

////////////////////////////////////////////////////////////////////////////////

// MW-2011-01-13: As styledtext is an internal (not published in anyway) format
//   we can change it to include the paragraph style for now.
IO_stat OXTStyledText::save(IO_handle p_stream, uint4 p_part, bool p_force_ext, uint32_t p_version)
{
	IO_stat stat;

	if ((stat = IO_write_uint1(OT_STYLED_TEXT, p_stream)) != IO_NORMAL)
		return stat;

	OXTParagraph *tptr = m_paragraphs;
	if (tptr != NULL)
		do
		{
			if ((stat = tptr->save(p_stream, p_part, p_version)) != IO_NORMAL)
				return stat;

			tptr = (OXTParagraph *)tptr->next();
		}
		while (tptr != m_paragraphs);

	return IO_NORMAL;
}

IO_stat OXTStyledText::load(IO_handle p_stream, uint32_t p_version)
{
	OXTParagraph *paragraphs = NULL;
	IO_stat stat = load_paragraphs(p_stream, parent ? parent.GetAs<OXTField>() : nullptr, p_version, paragraphs);
	m_paragraphs = paragraphs;
	return checkloadstat(stat);
}

////////////////////////////////////////////////////////////////////////////////

// **** mutate blocks
IO_stat OXTParagraph::load(IO_handle stream, uint32_t version, bool is_ext)
{
	IO_stat stat;
	uint1 type;

    // The constructor-created string of the paragraph must be reset
    m_text.Reset();

	// MW-2013-11-20: [[ UnicodeFileFormat ]] Prior to 7.0, paragraphs were mixed runs
	//   of UTF-16 and native text. 7.0 plus they are just a stringref.
	if (version < kOXTStackFileFormatVersion_7_0)
	{
		uint32_t t_length;
		OXTAutoCustomPointer<char,OXTMemoryDeleteArray> t_text_data;
        
		// This string can contain a mixture of Unicode and native - t_length is the number
        // of bytes.
        if ((stat = IO_read_string_legacy_full(&t_text_data, t_length, stream, 2, true, false)) != IO_NORMAL)
			return checkloadstat(stat);

        if (!OXTStringCreateMutable(0, &m_text))
			return checkloadstat(IO_ERROR);

        // MW-2012-03-04: [[ StackFile5500 ]] If this is an extended paragraph then
        //   load in the attribute extension record.
        if (is_ext)
            if (loadattrs(stream, version) != IO_NORMAL)
                return checkloadstat(IO_ERROR);
		
		while (True)
		{
			if (!OXTMemoryHasRoom())
				return checkloadstat(IO_ERROR);
			if ((stat = IO_read_uint1(&type, stream)) != IO_NORMAL)
				return checkloadstat(stat);
			switch (type)
			{
				// MW-2012-03-04: [[ StackFile5500 ]] Handle either a normal block, or
				//   an extended block.
				case OT_BLOCK:
				case OT_BLOCK_EXT:
				{
					OXTAutoPointer<OXTBlock> newblock = new (nothrow) OXTBlock;
					newblock->setparent(this);
					
					// MW-2012-03-04: [[ StackFile5500 ]] If the tag was actually an
					//   extended block, then pass in 'true' for is_ext.
					if (newblock->load(stream, version, type == OT_BLOCK_EXT) != IO_NORMAL)
					{
						return checkloadstat(IO_ERROR);
					}
					
					// The indices returned here are *wrong* from the point of view
					// of the refactored Unicode paragraph - the block as loaded
					// stores byte indices, not UTF-16 value indices. These wrong
					// values are needed to ensure the paragraph text is loaded 
					// using the correct encoding and get fixed up below.
					findex_t index, len;
					newblock->GetRange(index, len);

                    // SN-2014-10-31: [[ Bug 13881 ]] Ensure that the block hasn't been corrupted.
                    //  (leads to a potential crash, in case the corrupted stack ends up to be valid).
                    if ((uint32_t)index > t_length)
                        return checkloadstat(IO_ERROR);
                    
                    // Some stacks seem to be saved with invalid blocks that
                    // exceed the length of the paragraph character data
                    // SN-2014-09-29: [[ Bug 13552 ]] Clamp the length appropriately
                    if ((uint32_t)(len + index) > t_length)
                    {
                        // MW-2014-09-29: [[ Bug 13552 ]] Make sure we only recalculate if the length
                        //   is not 0.
                        if (len != 0)
                            len = t_length - index;
                    }
                    
                    uindex_t t_index;
                    t_index = OXTStringGetLength(*m_text);

					if (newblock->IsSavedAsUnicode())
					{
						//len >>= 1;
						if (len > 0 && t_length > 0)
						{
							// Copy to a new buffer to ensure alignment
							OXTAutoArray<unichar_t> t_unicode_buffer;
							if (!t_unicode_buffer.New(len / sizeof(unichar_t)))
							{
								return checkloadstat(IO_ERROR);
							}

							uindex_t t_buffer_len = t_unicode_buffer.Size() * sizeof(unichar_t);
							OXTMemoryCopy(t_unicode_buffer.Ptr(),
							             *t_text_data + index, t_buffer_len);
                            
							// Byte swap, if required
							for (uindex_t i = 0; i < t_unicode_buffer.Size(); ++i)
							{
								uint2 t_char = uint2(t_unicode_buffer[i]);
								swap_uint2(&t_char);
								t_unicode_buffer[i] = t_char;
							}

                            // Append to the paragraph text
							if (!OXTStringAppendChars(*m_text, t_unicode_buffer.Ptr(),
							                         t_unicode_buffer.Size()))
							{
                                return checkloadstat(IO_ERROR);
							}

							// Take into account possible trailing junk
							uindex_t t_unicode_count = t_unicode_buffer.Size();
							for (uindex_t i = t_buffer_len; i < uindex_t(len); ++i)
							{
								unichar_t t_trailing = (*t_text_data)[index + i];
								if (!OXTStringAppendChar(*m_text, t_trailing))
								{
									return checkloadstat(IO_ERROR);
								}
								++t_unicode_count;
							}

							// The indices used by the block are incorrect and need
							// to be updated (offsets into the stored string and
							// the string held by the paragraph will differ if any
							// portion of the stored string was non-UTF-16)
                            newblock->SetRange(t_index, t_unicode_count);
						}
                        // SN-2014-09-29: [[ Bug 13552 ]] Update the block range, even if its length is 0
                        else
                            newblock->SetRange(t_index, 0);
					}
					else
					{
						if (len && t_length > 0)
							IO_translate_text(*t_text_data + index, len);

						// String is in native format. Append to paragraph text
                        if (!OXTStringAppendNativeChars(*m_text, (const char_t*)(*t_text_data + index), len))
                            return checkloadstat(IO_ERROR);

                        // Fix the indices used by the block
                        newblock->SetRange(t_index, len);
					}
					newblock.Release()->appendto(blocks);
				}
					break;
				default:
					if (blocks == NULL && t_length && *t_text_data != nil)
						IO_translate_text(*t_text_data, t_length);
					
					// If we have no blocks, add all the text to the paragraph. Because
					// there were no blocks to say it was unicode, it must be native.
					//
					// OXT-Beyond: with blocks it is theirs alone. When the last one
					//   had no text, all of the text was added here, with no block
					//   for it, which no field showed: a paragraph of more than one
					//   block was then laid out for ever.
					if (blocks == NULL)
					{
                        if (!OXTStringAppendNativeChars(*m_text, (const char_t*)*t_text_data, t_length))
							return checkloadstat(IO_ERROR);
					}
					
                    OXTS_seek_cur(stream, -1);
					return IO_NORMAL;
			}
		}		
	}
	else
	{
		// MW-2013-11-20: [[ UnicodeFileFormat ]] The text is just a stringref, so no
		//   magical swizzling to be done.
        OXTAutoStringRef t_read_text;
		if ((stat = IO_read_stringref_new(&t_read_text, stream, true)) != IO_NORMAL)
			return checkloadstat(stat);
        
        // The paragraph text *must* be mutable
        if (!t_read_text.MakeMutable())
            return checkloadstat(IO_ERROR);
        m_text.Give(t_read_text.Take());

        // MW-2012-03-04: [[ StackFile5500 ]] If this is an extended paragraph then
        //   load in the attribute extension record.
        if (is_ext)
            if ((stat = loadattrs(stream, version)) != IO_NORMAL)
                return checkloadstat(stat);
		
		// OXT-Beyond: How much of the text in the file, before the next block,
		//   no block has (see below)
		findex_t t_left_out = 0;
		while (True)
		{
			if (!OXTMemoryHasRoom())
				return checkloadstat(IO_ERROR);
			if ((stat = IO_read_uint1(&type, stream)) != IO_NORMAL)
				return checkloadstat(stat);
			switch (type)
			{
					// MW-2012-03-04: [[ StackFile5500 ]] Handle either a normal block, or
					//   an extended block.
				case OT_BLOCK:
				case OT_BLOCK_EXT:
				{
					OXTAutoPointer<OXTBlock> newblock = new (nothrow) OXTBlock;
					newblock->setparent(this);
					
					// MW-2012-03-04: [[ StackFile5500 ]] If the tag was actually an
					//   extended block, then pass in 'true' for is_ext.
					if ((stat = newblock->load(stream, version, type == OT_BLOCK_EXT)) != IO_NORMAL)
						return checkloadstat(stat);
					
                    // De-(plitter about with) the block indices (the saving code doubles them because
                    // the 7.0 blocks are always Unicode).
                    newblock->SetRange(newblock->GetOffset()/2, newblock->GetLength()/2);

                    // OXT-Beyond: Each block starts where the one before it ends,
                    //   inside the paragraph's text, as the engine writes them (the
                    //   loader of the format before 7.0 above makes sure of it its
                    //   own way, Bug 13552). A damaged file's block could run past
                    //   the text (from 8.1 its offset or length could even be
                    //   negative), and what read the text through it, such as the
                    //   htmlText, read past the end of the string. Or it began later
                    //   on, and the text that no block had ended the engine when the
                    //   field was shown: that text is left out, as it is from a file
                    //   of the format before 7.0. A block the engine wrote is left
                    //   as it is.
                    findex_t t_text_length, t_start, t_offset, t_length;
                    t_text_length = findex_t(OXTMin(OXTStringGetLength(*m_text), uindex_t(INT32_MAX)));
                    t_start = 0;
                    if (blocks != nil)
                        t_start = blocks->prev()->GetOffset() + blocks->prev()->GetLength();
                    newblock->GetRange(t_offset, t_length);
                    t_offset = OXTMin(OXTMax(t_offset, t_start + t_left_out) - t_left_out, t_text_length);
                    t_length = OXTMin(OXTMax(t_length, findex_t(0)), t_text_length - t_offset);
                    if (t_offset > t_start)
                    {
                        if (!OXTStringRemove(*m_text, OXTRangeMake(uindex_t(t_start), uindex_t(t_offset - t_start))))
                            return checkloadstat(IO_ERROR);
                        t_left_out += t_offset - t_start;
                        t_offset = t_start;
                    }
                    newblock->SetRange(t_offset, t_length);
                    
					newblock.Release()->appendto(blocks);
				}
				break;
				default:
					// OXT-Beyond: and the text after the last block. No field showed
					//   it, and a paragraph of more than one block was laid out for
					//   ever.
					if (blocks != nil)
					{
						uindex_t t_end = uindex_t(blocks->prev()->GetOffset() + blocks->prev()->GetLength());
						uindex_t t_text_length = OXTStringGetLength(*m_text);
						if (t_end < t_text_length &&
						    !OXTStringRemove(*m_text, OXTRangeMake(t_end, t_text_length - t_end)))
							return checkloadstat(IO_ERROR);
					}
					OXTS_seek_cur(stream, -1);
					return IO_NORMAL;
			}
		}		
	}

	// This point shouldn't be reached
	assert(false);
	
	return IO_NORMAL;
}

// OXT-Beyond: The most bytes that the text of a paragraph can have in a stack
//   file before 7.0. Two bytes say how many there are, with the nul after them.
enum { kOXTLegacyTextMaximumSize = UINT16_MAX - 1 };

// Whether a stack file of a version has the text of a paragraph as unicode: it
// always has since 7.0, and before that when it is kept as unicode.
// OXT-Beyond: unless there is no room for it, and none of its characters needs
//   that. A text that a script put into a field is kept as unicode too, and a
//   native one has room for twice as many.
static bool saves_as_unicode(OXTParagraph *p_paragraph, uint32_t p_version)
{
	if (p_version >= kOXTStackFileFormatVersion_7_0)
		return true;

	OXTStringRef t_text;
	t_text = p_paragraph -> GetInternalStringRef();
	if (OXTStringIsNative(t_text))
		return false;
	return OXTStringGetLength(t_text) <= kOXTLegacyTextMaximumSize / sizeof(unichar_t) ||
		!OXTStringCanBeNative(t_text);
}

// OXT-Beyond: The blocks that are written are not always the ones that are
//   here. While the field is shown each of its lines is broken between two
//   blocks, and save() first joins the ones that look the same. So a line of
//   32,775 characters was in blocks that the two bytes of the 7.0 format can
//   say, was saved in that format as one block that they can't, and was cut to
//   its first 7 characters. The blocks are looked at here as save() joins them.
uint32_t OXTParagraph::getminimumstackfileversion(void)
{
	if (blocks == nil)
		return kOXTStackFileFormatMinimumExportVersion;

	OXTBlock *t_block;
	t_block = blocks;
	do
	{
		findex_t t_size;
		t_size = t_block -> GetLength();

		OXTBlock *t_next;
		t_next = t_block -> next();
		while (t_next != blocks && t_block -> sameatts(t_next, false))
		{
			t_size += t_next -> GetLength();
			t_next = t_next -> next();
		}

		// The text is always unicode when saved as version 7.0 or later, and
		// where a block starts is asked of each of them (stackfile-object.cpp).
		if (uint32_t(t_size) * sizeof(unichar_t) > UINT16_MAX)
			return kOXTStackFileFormatVersion_8_1;

		t_block = t_next;
	}
	while (t_block != blocks);

	return kOXTStackFileFormatMinimumExportVersion;
}

// **** require blocks
IO_stat OXTParagraph::save(IO_handle stream, uint4 p_part, uint32_t p_version)
{
	IO_stat stat;
	defrag();
	
	// MW-2012-03-04: [[ StackFile5500 ]] If the paragraph has attributes and 5.5
	//   stackfile format has been requested, then output an extended paragraph.
	bool t_is_ext;
	if (p_version >= kOXTStackFileFormatVersion_5_5 && attrs != nil)
		t_is_ext = true;
	else
		t_is_ext = false;
	
	if ((stat = IO_write_uint1(t_is_ext ? OT_PARAGRAPH_EXT : OT_PARAGRAPH, stream)) != IO_NORMAL)
		return stat;
	
	// OXT-Beyond: How much of the text is written. That is all of it, but for a
	//   line that a version before 7.0 has no room for (see below).
	uindex_t t_length;
	t_length = OXTStringGetLength(*m_text);

	if (p_version < kOXTStackFileFormatVersion_7_0)
	{
		bool t_is_unicode;
		t_is_unicode = saves_as_unicode(this, p_version);

		// OXT-Beyond: Two bytes say how long the text is, and where its blocks
		//   are. A longer text was written with four bytes for its length (AL-
		//   2014-07-15, [[ Bug 12672 ]]), which no version reads: the file
		//   could not be opened, or had lost the card from here on. Now it is
		//   cut where the room ends, as every other text of these versions is,
		//   and not between the two halves of a character.
		uindex_t t_char_size;
		t_char_size = t_is_unicode ? sizeof(unichar_t) : sizeof(char_t);
		if (t_length > kOXTLegacyTextMaximumSize / t_char_size)
		{
			t_length = kOXTLegacyTextMaximumSize / t_char_size;
			if (t_is_unicode && OXTUnicodeCodepointIsHighSurrogate(OXTStringGetCharAtIndex(*m_text, t_length - 1)))
				t_length -= 1;
		}

		// The string data that will get written out. It can't be just done as a
		// StringRef without breaking file format compatibility.
		OXTAutoArray<unichar_t> t_swapped_data;
		OXTAutoArray<char_t> t_native_data;
		const char *t_data;
		if (t_is_unicode)
		{
			// The paragraph is not native. If it does not contain any blocks,
			// one will have to be created to ensure Unicodeness is preserved.
			if (blocks == nil)
				inittext();
			
			// For file format compatibility, swap_uint2 must be called on each 
			// character in the UTF-16 string (Unicodeness is now a paragraph
			// property, not a block property, so it is done for all the text)
			if (!t_swapped_data.New(t_length))
			{
				OXTNoMemoryTellScript();
				return IO_ERROR;
			}
			OXTStringGetChars(*m_text, OXTRangeMake(0, t_length), t_swapped_data.Ptr());
			for (uindex_t i = 0; i < t_length; i++)
				swap_uint2((uint2 *)&t_swapped_data[i]);
			t_data = (const char *)t_swapped_data.Ptr();
		}
		else if (OXTStringIsNative(*m_text))
			t_data = (const char *)OXTStringGetNativeCharPtr(*m_text);
		else
		{
			if (!t_native_data.New(t_length))
			{
				OXTNoMemoryTellScript();
				return IO_ERROR;
			}
			OXTStringGetNativeChars(*m_text, OXTRangeMake(0, t_length), t_native_data.Ptr());
			t_data = (const char *)t_native_data.Ptr();
		}

		if ((stat = IO_write_string_legacy_full(OXTString(t_data, t_length * t_char_size), stream, 2, true)) != IO_NORMAL)
			return stat;
	}
	else
	{
		// MW-2013-11-20: [[ UnicodeFileFormat ]] The text is just a stringref, so no
		//   magical swizzling to be done.
		if ((stat = IO_write_stringref_new(*m_text, stream, true)) != IO_NORMAL)
			return stat;
	}
		
	// MW-2012-03-04: [[ StackFile5500 ]] If this is an extended paragraph then
	//   write out the attribtues.
	if (t_is_ext)
		if (saveattrs(stream, p_version) != IO_NORMAL)
			return IO_ERROR;
 
	// Write out the blocks
	// OXT-Beyond: Before 8.1 two bytes say where a block starts and how long it
	//   is, and in 7.0 each character counts as two. The length of a longer one
	//   lost what doesn't fit, and the line was cut to that when it was read: of
	//   40,000 characters 7,232 were left, of 32,768 none. Such a block is now
	//   written in pieces. Where they start is not needed to read them (load()
	//   puts each block behind the one before it), but older versions go by it:
	//   they have the first 65,534 characters right. A line that is one plain
	//   block can do without, and is right in all of them.
	uindex_t t_most;
	t_most = UINDEX_MAX;
	if (p_version >= kOXTStackFileFormatVersion_7_0 && p_version < kOXTStackFileFormatVersion_8_1)
		t_most = UINT16_MAX / sizeof(unichar_t);

	if (blocks != NULL &&
	    (t_length <= t_most || blocks -> next() != blocks || blocks -> hasatts()))
	{
		OXTBlock *tptr = blocks;
		do
		{
			findex_t t_block_index, t_block_length;
			tptr -> GetRange(t_block_index, t_block_length);

			// No block has text that isn't written
			if (t_length < OXTStringGetLength(*m_text))
			{
				if (uindex_t(t_block_index) >= t_length)
					break;
				t_block_length = OXTMin(t_block_length, findex_t(t_length) - t_block_index);
			}

			do
			{
				findex_t t_piece;
				t_piece = t_block_length;
				if (uindex_t(t_piece) > t_most)
				{
					t_piece = findex_t(t_most);
					if (OXTUnicodeCodepointIsHighSurrogate(OXTStringGetCharAtIndex(*m_text, uindex_t(t_block_index + t_piece - 1))))
						t_piece -= 1;
				}

				if ((stat = tptr->save(stream, p_part, p_version, t_block_index, t_piece)) != IO_NORMAL)
					return stat;

				t_block_index += t_piece;
				t_block_length -= t_piece;
			}
			while (t_block_length > 0);

			tptr = tptr->next();
		}
		while (tptr != blocks);
	}
	
	return IO_NORMAL;
}

////////////////////////////////////////////////////////////////////////////////

IO_stat OXTParagraph::loadattrs(IO_handle stream, uint32_t version)
{
	IO_stat t_stat;
	t_stat = IO_NORMAL;

	// Make sure the paragraph has no attrs.
	clearattrs();

	// Read in the size of the attrs.
	uint32_t t_size;
	if (t_stat == IO_NORMAL)
		t_stat = checkloadstat(IO_read_uint2or4(&t_size, stream));
	
	// Fetch the stream position at this point and use it to compute
	// the end of the record.
	int64_t t_attr_end;
	if (t_stat == IO_NORMAL)
		t_attr_end = OXTS_tell(stream) + t_size;

	// Read the (first) flags word
	uint2 t_flags;
	if (t_stat == IO_NORMAL)
		t_stat = checkloadstat(IO_read_uint2(&t_flags, stream));
		
	// Initialize the paragraph attrs to default values.
    if (t_stat == IO_NORMAL)
    {
        attrs = new (nothrow) OXTParagraphAttrs;
        attrs -> flags = t_flags;
    }

	// Now read each attribute in turn.
	if (t_stat == IO_NORMAL && (attrs -> flags & (PA_HAS_TEXT_ALIGN | PA_HAS_LIST_STYLE | PA_HAS_VGRID | PA_HAS_HGRID | PA_HAS_DONT_WRAP)) != 0)
	{
		uint2 t_value;
		t_stat = checkloadstat(IO_read_uint2(&t_value, stream));
		if (t_stat == IO_NORMAL)
		{
			attrs -> text_align = (t_value & 0x03);
			attrs -> list_style = ((t_value >> 2) & 0x0f);
			attrs -> list_depth = (t_value >> 6) & 0x0f;
			attrs -> vgrid = ((t_value >> 10) & 0x01) != 0;
			attrs -> hgrid = ((t_value >> 11) & 0x01) != 0;
			attrs -> dont_wrap = ((t_value >> 12) & 0x01) != 0;
		}
	}
	if (t_stat == IO_NORMAL && (attrs -> flags & (PA_HAS_BORDER_WIDTH)) != 0)
		t_stat = checkloadstat(IO_read_uint1(&attrs -> border_width, stream));
	// MW-2012-02-29: [[ Bug ]] Read the first indent field if either has first
	//   or has list indent.
	if (t_stat == IO_NORMAL && ((attrs -> flags & PA_HAS_FIRST_INDENT) != 0 || (attrs -> flags & PA_HAS_LIST_INDENT) != 0))
		t_stat = checkloadstat(IO_read_int2(&attrs -> first_indent, stream));
	if (t_stat == IO_NORMAL && (attrs -> flags & PA_HAS_LEFT_INDENT) != 0)
		t_stat = checkloadstat(IO_read_int2(&attrs -> left_indent, stream));
	if (t_stat == IO_NORMAL && (attrs -> flags & PA_HAS_RIGHT_INDENT) != 0)
		t_stat = checkloadstat(IO_read_int2(&attrs -> right_indent, stream));
	if (t_stat == IO_NORMAL && (attrs -> flags & PA_HAS_SPACE_ABOVE) != 0)
		t_stat = checkloadstat(IO_read_int2(&attrs -> space_above, stream));
	if (t_stat == IO_NORMAL && (attrs -> flags & PA_HAS_SPACE_BELOW) != 0)
		t_stat = checkloadstat(IO_read_int2(&attrs -> space_below, stream));
	if (t_stat == IO_NORMAL && (attrs -> flags & PA_HAS_TABS) != 0)
	{
		t_stat = checkloadstat(IO_read_uint2(&attrs -> tab_count, stream));
		// OXT-Beyond: a paragraph's tab stops are C heap memory, as copyattrs
		//   says.
		if (t_stat == IO_NORMAL &&
		    !OXTMemoryNewArray(attrs -> tab_count, attrs -> tabs))
		{
			attrs -> tab_count = 0;
			t_stat = checkloadstat(IO_ERROR);
		}
		if (t_stat == IO_NORMAL)
		{
			for(uint32_t i = 0; i < attrs -> tab_count && t_stat == IO_NORMAL; i++)
				t_stat = checkloadstat(IO_read_uint2(&attrs -> tabs[i], stream));
		}
	}
	if (t_stat == IO_NORMAL && (attrs -> flags & PA_HAS_BACKGROUND_COLOR) != 0)
		t_stat = checkloadstat(IO_read_uint4(&attrs -> background_color, stream));
	if (t_stat == IO_NORMAL && (attrs -> flags & PA_HAS_BORDER_COLOR) != 0)
		t_stat = checkloadstat(IO_read_uint4(&attrs -> border_color, stream));
	// MW-2012-02-22: [[ Bug ]] Load the padding setting from the stream.
	if (t_stat == IO_NORMAL && (attrs -> flags & PA_HAS_PADDING) != 0)
		t_stat = checkloadstat(IO_read_uint1(&attrs -> padding, stream));

	// MW-2012-03-19: [[ HiddenText ]] If there is still more to read, we must have
	//   a second flags word.
	if (t_stat == IO_NORMAL && OXTS_tell(stream) + 2 <= t_attr_end)
	{
		uint2 t_flags_2;
		if (t_stat == IO_NORMAL)
			t_stat = checkloadstat(IO_read_uint2(&t_flags_2, stream));
		if (t_stat == IO_NORMAL)
		{
				attrs -> flags |= t_flags_2 << 16;
		
			// When saving, the 'hidden' attr is only saved as a flag, so set its value.
			if ((attrs -> flags & PA_HAS_HIDDEN) != 0)
				attrs -> hidden = true;
		}
		
		// MW-2013-11-20: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
		if (t_stat == IO_NORMAL && (attrs -> flags & PA_HAS_METADATA) != 0)
            t_stat = checkloadstat(IO_read_stringref_new(attrs -> metadata, stream, version >= kOXTStackFileFormatVersion_7_0));

		if (t_stat == IO_NORMAL && (attrs -> flags & PA_HAS_LIST_INDEX) != 0)
			t_stat = checkloadstat(IO_read_uint2(&attrs -> list_index, stream));
        
        // SN-2015-05-01: [[ Bug 15175 ]] Load the paragraph's tab alignments
        if (t_stat == IO_NORMAL && (attrs -> flags & PA_HAS_TAB_ALIGNMENTS) != 0)
        {
            intenum_t *t_alignments;
            uint16_t t_nalignments;
            t_alignments = NULL;
            
            t_stat = checkloadstat(IO_read_uint2(&t_nalignments, stream));
            
            if (t_stat == IO_NORMAL)
            {
                if (!OXTMemoryAllocate(sizeof(intenum_t) * t_nalignments, t_alignments))
                    t_stat = checkloadstat(IO_ERROR);
                
                for (uint16_t i = 0; i < t_nalignments && t_stat == IO_NORMAL; ++i)
                {
                    int1 t_alignment;
                    if ((t_stat = IO_read_int1(&t_alignment, stream)) == IO_NORMAL)
                        t_alignments[i] = t_alignment;
                }
                
                if (t_stat == IO_NORMAL)
                {
                    attrs -> alignments_count = t_nalignments;
                    attrs -> alignments = t_alignments;
                }
                else
                    OXTMemoryDeallocate(t_alignments);
            }
        }
	}
	
	// Finally skip to the end of the record for future modifications.
	if (t_stat == IO_NORMAL)
		t_stat = checkloadstat(OXTS_seek_set(stream, t_attr_end));

	return checkloadstat(t_stat);
}

IO_stat OXTParagraph::saveattrs(IO_handle stream, uint32_t p_version)
{
	IO_stat t_stat;
	t_stat = IO_NORMAL;

	// First we work out the size of the attrs.
	uint32_t t_attr_size;
	if (!measureattrs(p_version, t_attr_size))
		return IO_ERROR;
	
	// Write out the size as either a 2 byte or 4 byte size.
	if (t_stat == IO_NORMAL)
		t_stat = IO_write_uint2or4(t_attr_size, stream);

	// Write out the (first) flags field.
	if (t_stat == IO_NORMAL)
		t_stat = IO_write_uint2(attrs -> flags, stream);
		
	// Now write out all the attrs.
	
	if (t_stat == IO_NORMAL && (attrs -> flags & (PA_HAS_TEXT_ALIGN | PA_HAS_LIST_STYLE | PA_HAS_VGRID | PA_HAS_HGRID | PA_HAS_DONT_WRAP)) != 0)
		t_stat = IO_write_uint2(attrs -> text_align | ((attrs -> list_style << 2) | (attrs -> list_depth << 6) | (attrs -> vgrid << 10) | (attrs -> hgrid << 11) | (attrs -> dont_wrap << 12)), stream);
	if (t_stat == IO_NORMAL && (attrs -> flags & (PA_HAS_BORDER_WIDTH)) != 0)
		t_stat = IO_write_uint1(attrs -> border_width, stream);
	// MW-2012-02-29: [[ Bug ]] Write the first indent field if either has first
	//   or has list indent.
	if (t_stat == IO_NORMAL && ((attrs -> flags & PA_HAS_FIRST_INDENT) != 0 || (attrs -> flags & PA_HAS_LIST_INDENT) != 0))
		t_stat = IO_write_int2(attrs -> first_indent, stream);
	if (t_stat == IO_NORMAL && (attrs -> flags & PA_HAS_LEFT_INDENT) != 0)
		t_stat = IO_write_int2(attrs -> left_indent, stream);
	if (t_stat == IO_NORMAL && (attrs -> flags & PA_HAS_RIGHT_INDENT) != 0)
		t_stat = IO_write_int2(attrs -> right_indent, stream);
	if (t_stat == IO_NORMAL && (attrs -> flags & PA_HAS_SPACE_ABOVE) != 0)
		t_stat = IO_write_int2(attrs -> space_above, stream);
	if (t_stat == IO_NORMAL && (attrs -> flags & PA_HAS_SPACE_BELOW) != 0)
		t_stat = IO_write_int2(attrs -> space_below, stream);
	if (t_stat == IO_NORMAL && (attrs -> flags & PA_HAS_TABS) != 0)
	{
		t_stat = IO_write_uint2(attrs -> tab_count, stream);
		for(uint32_t i = 0; i < attrs -> tab_count && t_stat == IO_NORMAL; i++)
			t_stat = IO_write_uint2(attrs -> tabs[i], stream);
	}
	if (t_stat == IO_NORMAL && (attrs -> flags & PA_HAS_BACKGROUND_COLOR) != 0)
		t_stat = IO_write_uint4(attrs -> background_color, stream);
	if (t_stat == IO_NORMAL && (attrs -> flags & PA_HAS_BORDER_COLOR) != 0)
		t_stat = IO_write_uint4(attrs -> border_color, stream);
	// MW-2012-02-22: [[ Bug ]] Save the padding setting out to the stream.
	if (t_stat == IO_NORMAL && (attrs -> flags & PA_HAS_PADDING) != 0)
		t_stat = IO_write_uint1(attrs -> padding, stream);

	// MW-2012-03-19: [[ HiddenText ]] If the hidden prop is set, then save out the second flags
	//   word. Note that PA_HAS_HIDDEN is only set if the prop is true, so there's no need to
	//   add any more data.
	// MW-2012-11-13: [[ ParaMetadata ]] Write out the extended flags word if we have metadata.
	// MW-2012-11-13: [[ ParaListIndex ]] Write out the extended flags word if we have list index.
    // SN-2015-05-01: [[ Bug 15175 ]] AdUse refactored function
	if (t_stat == IO_NORMAL && hasextraflag())
		t_stat = IO_write_uint2(attrs -> flags >> 16, stream);

	// MW-2012-11-13: [[ ParaMetadata ]] Write out the metadata, if any.
	// MW-2013-11-20: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
	if (t_stat == IO_NORMAL && (attrs -> flags & PA_HAS_METADATA) != 0)
        t_stat = IO_write_stringref_new(attrs -> metadata, stream, p_version >= kOXTStackFileFormatVersion_7_0);

	// MW-2012-11-13: [[ ParaListIndex ]] Write out the list index, if any.
	if (t_stat == IO_NORMAL && (attrs -> flags & PA_HAS_LIST_INDEX) != 0)
		t_stat = IO_write_uint2(attrs -> list_index, stream);
    
    // SN-2015-05-01: [[ Bug 15175 ]] Save the paragraph tabAlign property
    if (t_stat == IO_NORMAL && (attrs -> flags & PA_HAS_TAB_ALIGNMENTS) != 0)
    {
        t_stat = IO_write_uint2(attrs -> alignments_count, stream);
        for (uint2 i = 0; i < attrs -> alignments_count && t_stat == IO_NORMAL; ++i)
            t_stat = IO_write_int1((int1)attrs->alignments[i], stream);
    }
	
	return t_stat;
}

bool OXTParagraph::measureattrs(uint32_t p_version, uint32_t& r_size)
{
	// If there are no attrs, then the size is 0.
	if (attrs == nil)
	{
		r_size = 0;
		return true;
	}

	uint32_t t_size;
	
	// The flags field.
	t_size = 2;
	// The textAlign / listStyle / listDepth / vGrid / hGrid / dontWrap field.
	if ((attrs -> flags & (PA_HAS_TEXT_ALIGN | PA_HAS_LIST_STYLE | PA_HAS_VGRID | PA_HAS_HGRID | PA_HAS_DONT_WRAP)) != 0)
		t_size += 2;
	// The borderWidth field.
	if ((attrs -> flags & PA_HAS_BORDER_WIDTH) != 0)
		t_size += 1;
	// The firstIndent / listIndent field.
	if ((attrs -> flags & PA_HAS_FIRST_INDENT) != 0 || (attrs -> flags & PA_HAS_LIST_INDENT) != 0)
		t_size += 2;
	// The leftIndent field.
	if ((attrs -> flags & PA_HAS_LEFT_INDENT) != 0)
		t_size += 2;
	// The rightIndent field.
	if ((attrs -> flags & PA_HAS_RIGHT_INDENT) != 0)
		t_size += 2;
	// The spaceAbove field.
	if ((attrs -> flags & PA_HAS_SPACE_ABOVE) != 0)
		t_size += 2;
	// The spaceBelow field.
	if ((attrs -> flags & PA_HAS_SPACE_BELOW) != 0)
		t_size += 2;
	// The tabStops field.
	if ((attrs -> flags & PA_HAS_TABS) != 0)
		t_size += 2 + attrs -> tab_count * 2;
	// The backgroundColor field.
	if ((attrs -> flags & PA_HAS_BACKGROUND_COLOR) != 0)
		t_size += 4;
	// The borderColor field.
	if ((attrs -> flags & PA_HAS_BORDER_COLOR) != 0)
		t_size += 4;
	// The padding field.
	if ((attrs -> flags & PA_HAS_PADDING) != 0)
		t_size += 1;
	
	// MW-2012-03-19: [[ HiddenText ]] If the hidden prop is set, then we need a second flags
	//   word.
	if (hasextraflag())
		t_size += 2;
	
	// MW-2012-11-13: [[ ParaMetadata ]] If the paragraph has metadata then add that on.
	extern bool measure_stringref(OXTStringRef string, uint32_t p_version, uint32_t& x_size);
	if ((attrs -> flags & PA_HAS_METADATA) != 0 &&
	    !measure_stringref(attrs -> metadata, p_version, t_size))
		return false;

	// MW-2012-11-13: [[ ParaListIndex ]] If the paragraph has a list index, then add that on.
	if ((attrs -> flags & PA_HAS_LIST_INDEX) != 0)
		t_size += 2;
    
    // SN-2015-05-01: [[ Bug 15175 ]] Need 2 bytes for the uint16_t size, and 1
    //  byte per alignment.
    if ((attrs -> flags & PA_HAS_TAB_ALIGNMENTS) != 0)
        t_size += 2 + attrs->alignments_count;

	r_size = t_size;
	return true;
}

////////////////////////////////////////////////////////////////////////////////

// MW-2012-03-04: [[ StackFile5500 ]] If 'is_ext' is true then the record is an extended
//   record.
IO_stat OXTBlock::load(IO_handle stream, uint32_t version, bool is_ext)
{
	IO_stat stat;

	// MW-2012-03-04: [[ StackFile5500 ]] If this is an extended block, then work out
	//   where to skip to when all the attrs currently recognized have been read.
	int64_t t_attr_end = 0;
	if (is_ext)
	{
		// Read the size.
		uint32_t t_size;
		if ((stat = IO_read_uint2or4(&t_size, stream)) != IO_NORMAL)
			return stat;
		
		// The end is the current stream position + the size of the attrs.
		t_attr_end = OXTS_tell(stream) + t_size;
	}

	if ((stat = IO_read_uint4(&flags, stream)) != IO_NORMAL)
		return checkloadstat(stat);

	// MW-2012-03-04: [[ StackFile5500 ]] If this isn't an extended block, then strip the
	//   metadata flag.
	if (!is_ext)
		flags &= ~F_HAS_METADATA;
	
	// MW-2012-01-26: [[ FlaggedField ]] Make sure we ignore the setting of FLAGGED flag.
	flags &= ~F_FLAGGED;

	if (atts == NULL)
		atts = new (nothrow) Blockatts;

	// MW-2012-02-17: [[ SplitTextAttrs ]] If the font flag is present, it means there
	//   is a font record to read.
	if (flags & F_FONT)
    {
		if (version > kOXTStackFileFormatVersion_1_3)
		{
			uint2 t_font_index;
			if ((stat = IO_read_uint2(&t_font_index, stream)) != IO_NORMAL)
				return checkloadstat(stat);

			// MW-2012-02-17: [[ LogFonts ]] Map the font index we have to the font attrs.
			//   Note that we ignore the 'unicode' tag since that is encoded in flags.
			OXTNameRef t_fontname;
			uint2 t_fontstyle, t_fontsize;
			bool t_is_unicode;
			OXTLogicalFontTableLookup(t_font_index, t_fontname, t_fontstyle, t_fontsize, t_is_unicode);

			// MW-2012-02-17: [[ SplitTextAttrs ]] Only set the font attrs if they are
			//   not inherited.
			if (!getflag(F_INHERIT_FNAME))
                atts->fontname = OXTValueRetain(t_fontname);
			if (!getflag(F_INHERIT_FSIZE))
				atts -> fontsize = t_fontsize;
			if (!getflag(F_INHERIT_FSTYLE))
				atts -> fontstyle = t_fontstyle;
		}
		else
		{
			// MW-2012-02-17: [[ LogFonts ]] Read a nameref directly.
			// MW-2013-11-19: [[ UnicodeFileFormat ]] This path only happens sfv < 1300
			//   so is legacy.
			if ((stat = IO_read_nameref_legacy(atts->fontname, stream, false)) != IO_NORMAL)
				return checkloadstat(stat);
			if ((stat = IO_read_uint2(&atts->fontsize, stream)) != IO_NORMAL)
				return checkloadstat(stat);
			if ((stat = IO_read_uint2(&atts->fontstyle, stream)) != IO_NORMAL)
				return checkloadstat(stat);

			// MW-2012-02-17; [[ SplitTextAttrs ]] All the font attrs are set.
			// OXT-Beyond: in a file these flags say what is inherited, until
			//   they are turned round below. This set them, so all three were
			//   taken for inherited, and the text of a stack of MetaCard 1.0
			//   to 1.3 had its field's font, size and style.
			flags &= ~F_FATTR_MASK;
		}
    }
	if (flags & F_HAS_COLOR)
	{
		atts->color = new (nothrow) OXTColor;
		if ((stat = IO_read_mccolor(*atts->color, stream)) != IO_NORMAL)
			return checkloadstat(stat);
		if (flags & F_HAS_COLOR_NAME)
		{
			// MW-2012-01-06: [[ Block Changes ]] We no longer use the color name
			//   so load, delete and unset the flag.
			// MW-2013-11-19: [[ UnicodeFileFormat ]] The storage of this is ignored,
			//   so is legacy,
			char *colorname;
			if ((stat = IO_read_cstring_legacy(colorname, stream, 2)) != IO_NORMAL)
				return checkloadstat(stat);
			OXTCStringFree(colorname);
			flags &= ~F_HAS_COLOR_NAME;
		}
	}
	if (flags & F_HAS_BACK_COLOR)
	{
		atts->backcolor = new (nothrow) OXTColor;
		if ((stat = IO_read_mccolor(*atts->backcolor, stream)) != IO_NORMAL)
			return checkloadstat(stat);
		if (version < kOXTStackFileFormatVersion_2_0 || flags & F_HAS_BACK_COLOR_NAME)
		{
			// MW-2012-01-06: [[ Block Changes ]] We no longer use the backcolor name
			//   so load, delete and unset the flag.
			// MW-2013-11-19: [[ UnicodeFileFormat ]] The storage of this is ignored,
			//   so is legacy,
			if ((stat = IO_discard_cstring_legacy(stream, 2)) != IO_NORMAL)
				return checkloadstat(stat);
			flags &= ~F_HAS_BACK_COLOR_NAME;
		}
	}
	if (flags & F_HAS_SHIFT)
		if ((stat = IO_read_int2(&atts->shift, stream)) != IO_NORMAL)
			return checkloadstat(stat);

	// MW-2012-05-04: [[ Values ]] linkText / imageSource / metaData are now uniqued
	//   strings.
	if (flags & F_HAS_LINK)
	{
		// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
		if ((stat = IO_read_stringref_new(atts->linktext, stream, version >= kOXTStackFileFormatVersion_7_0)) != IO_NORMAL)
			return checkloadstat(stat);
		if (!OXTValueInterAndRelease(atts -> linktext, atts -> linktext))
			return checkloadstat(IO_ERROR);
	}

	if (flags & F_HAS_IMAGE)
	{
		// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
		if ((stat = IO_read_stringref_new(atts->imagesource, stream, version >= kOXTStackFileFormatVersion_7_0)) != IO_NORMAL)
			return checkloadstat(stat);
		if (!OXTValueInterAndRelease(atts -> imagesource, atts -> imagesource))
			return checkloadstat(IO_ERROR);
	}

	// MW-2012-03-04: [[ StackFile5500 ]] If there is a metadata attr then read
	//   it in.
	if (flags & F_HAS_METADATA)
	{
		// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
		if ((stat = IO_read_stringref_new(atts->metadata, stream, version >= kOXTStackFileFormatVersion_7_0)) != IO_NORMAL)
			return checkloadstat(stat);
		if (!OXTValueInterAndRelease(atts -> metadata, atts -> metadata))
			return checkloadstat(IO_ERROR);
	}

	// MW-2012-03-04: [[ StackFile5500 ]] If this is an extended block, then skip
	//   to the end of the attrs record.
	if (is_ext)
		if ((stat = OXTS_seek_set(stream, t_attr_end)) != IO_NORMAL)
			return checkloadstat(stat);
	
	// ***** IMPORTANT *****
	// The "index" and "size" values loaded below are byte indices into the
	// parent paragraph's text buffer and are almost certainly wrong if the
	// paragraph contains any Unicode text.
	//
	// Things are this way to maintain file format compatibility with engines
	// that do not support the full Unicode refactor.
	//
	// Helpfully, the paragraph loading code makes a SetRanges call to inform
	// the block of the correct offsets as soon as it knows them.

	// IM-2016-07-11: [[ Bug 17690 ]] change storage format for index & size from
	//   16bit to 32bit in stack file format v8.1.
	if (version >= kOXTStackFileFormatVersion_8_1)
	{
		uint32_t t_index, t_size;
		stat = IO_read_uint4(&t_index, stream);
		if (stat != IO_NORMAL)
			return checkloadstat(stat);
		
		stat = IO_read_uint4(&t_size, stream);
		if (stat != IO_NORMAL)
			return checkloadstat(stat);
		
		m_index = t_index;
		m_size = t_size;
	}
	else
	{
		uint2 index, size;
		if ((stat = IO_read_uint2(&index, stream)) != IO_NORMAL)
			return checkloadstat(stat);
		if ((stat = IO_read_uint2(&size, stream)) != IO_NORMAL)
			return checkloadstat(stat);
		m_index = index;
		m_size = size;
	}

	// MW-2012-02-17: [[ SplitTextAttrs ]] Adjust the flags to their in-memory
	//   representation. We ditch F_FONT because it is superceeded by the HAS_F*
	//   flags.
	if (getflag(F_FONT))
	{
		flags &= ~F_FONT;
		flags = (flags & ~F_FATTR_MASK) | (~(flags & F_FATTR_MASK) & F_FATTR_MASK);
	}
	else
		flags &= ~F_FATTR_MASK;

	// MW-2012-02-17: [[ SplitTextAttrs ]] If the block has no atts flags set
	//   then clear the atts struct.
	if ((flags & F_HAS_ATTS) == 0)
	{
		delete atts;
		atts = nil;
	}

	return IO_NORMAL;
}

// OXT-Beyond: The paragraph says what part of its text the record is for: all
//   that the block has, or a piece of it.
IO_stat OXTBlock::save(IO_handle stream, uint4 p_part, uint32_t p_version, findex_t p_index, findex_t p_length)
{
	IO_stat stat;

	// MW-2012-03-04: [[ StackFile5500 ]] If the block has metadata and 5.5 stackfile
	//   format has been requested then this is an extended block.
	bool t_is_ext;
	if (p_version >= kOXTStackFileFormatVersion_5_5 && getflag(F_HAS_METADATA))
		t_is_ext = true;
	else
		t_is_ext = false;

	// MW-2012-03-04: [[ StackFile5500 ]] If this is an extended block then use the EXT
	//   tag.
	if ((stat = IO_write_uint1(t_is_ext ? OT_BLOCK_EXT : OT_BLOCK, stream)) != IO_NORMAL)
		return stat;
	
	// MW-2012-03-04: [[ StackFile5500 ]] If this is an extended block then write out
	//   the length of the attrs.
	if (t_is_ext)
	{
		uint32_t t_attr_size;
		if (!measureattrs(p_version, t_attr_size))
			return IO_ERROR;
		if ((stat = IO_write_uint2or4(t_attr_size, stream)) != IO_NORMAL)
			return stat;
	}

	uint4 oldflags = flags;

	// MW-2012-01-06: [[ StackFile5500 ]] If this isn't an extended block, then remove
	//   the metadata flag.
	if (!t_is_ext)
		flags &= ~F_HAS_METADATA;
		
	flags &= ~F_VISITED;
	// MW-2012-01-26: [[ FlaggedField ]] Make sure we don't save the flagged flag.
	flags &= ~F_FLAGGED;
	
    // The "has unicode" flag depends on whether the paragraph is native
	bool t_is_unicode;
	t_is_unicode = saves_as_unicode(parent, p_version);
	if (t_is_unicode)
        flags |= F_HAS_UNICODE;
	else
        flags &= ~F_HAS_UNICODE;

    // SN-2014-12-04: [[ Bug 14149 ]] Add the F_HAS_TAB flag, for legacy saving
    // OXT-Beyond: the block's segment is only there while its paragraph is
    //   laid out. Once the paragraph's segments are deleted (a field of a
    //   card that is not open, for one), this read the freed segment, and
    //   the flag was whatever the allocator had left in it; the paragraph
    //   now says whether it had more than one segment when it was laid out.
    if (p_version < kOXTStackFileFormatVersion_7_0)
    {
        bool t_several_segments;
        if (parent -> getsegments() != nil)
            t_several_segments = segment != nil && segment != segment -> next();
        else
            t_several_segments = parent -> hadseveralsegments();
        if (t_several_segments)
            flags |= F_HAS_TAB;
    }
	
	// MW-2012-02-17: [[ SplitTextAttrs ]] If we have unicode, or one of the font attr are
	//   set then we must serialize a font.
	bool t_need_font;
	if ((flags & (F_FATTR_MASK | F_HAS_UNICODE)) != 0)
	{
		// Add in the font record flag.
		flags |= F_FONT;

		// Invert the font attr flags (from has to inherit).
		flags = (flags & ~F_FATTR_MASK) | (~(flags & F_FATTR_MASK) & F_FATTR_MASK);
		
		t_need_font = true;
	}
	else
		t_need_font = false;
    
	if ((stat = IO_write_uint4(flags, stream)) != IO_NORMAL)
		return stat;
		
	flags = oldflags;

	// MW-2012-02-17: [[ SplitTextAttrs ]] If any one of the font attrs are set, or we
	//   are unicode we must serialize a font.
	if (t_need_font)
	{
		// MW-2012-02-17: [[ SplitTextAttrs ]] Compute the attrs to write out.
		OXTNameRef t_fontname;
		uint2 t_fontstyle, t_fontsize;
		getfontattrs(nil, t_fontname, t_fontsize, t_fontstyle);

		// MW-2012-02-17: [[ LogFonts ]] Map the font attrs to the appropriate font
		//   index and write.
		uint2 t_font_index;
		t_font_index = OXTLogicalFontTableMap(t_fontname, t_fontstyle, t_fontsize, true);
		if ((stat = IO_write_uint2(t_font_index, stream)) != IO_NORMAL)
			return stat;
	}
	if (flags & F_HAS_COLOR)
		if ((stat = IO_write_mccolor(*atts->color, stream)) != IO_NORMAL)
			return stat;
	if (flags & F_HAS_BACK_COLOR)
		if ((stat = IO_write_mccolor(*atts->backcolor, stream)) != IO_NORMAL)
			return stat;
	if (flags & F_HAS_SHIFT)
		if ((stat = IO_write_int2(atts->shift, stream)) != IO_NORMAL)
			return stat;

	// MW-2012-05-04: [[ Values ]] linkText / imageSource / metaData are now uniqued
	//   strings.
	// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
    if (flags & F_HAS_LINK)
        if ((stat = IO_write_stringref_new(atts->linktext, stream, p_version >= kOXTStackFileFormatVersion_7_0)) != IO_NORMAL)
			return stat;
	// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
    if (flags & F_HAS_IMAGE)
        if ((stat = IO_write_stringref_new(atts->imagesource, stream, p_version >= kOXTStackFileFormatVersion_7_0)) != IO_NORMAL)
			return stat;
	
	// MW-2012-03-04: [[ StackFile5500 ]] If this is an extended block then emit the
	//   new attributes.
	if (t_is_ext)
	{
		// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
        if (flags & F_HAS_METADATA)
            if ((stat = IO_write_stringref_new(atts -> metadata, stream, p_version >= kOXTStackFileFormatVersion_7_0)) != IO_NORMAL)
				return stat;
	}
	
	uint32_t t_index_size;
	t_index_size = t_is_unicode ? sizeof(unichar_t) : sizeof(char_t);
	
	// IM-2016-07-11: [[ Bug 17690 ]] change storage format for index & size from
	//   16bit to 32bit in stack file format v8.1.
	if (p_version >= kOXTStackFileFormatVersion_8_1)
	{
		stat = IO_write_uint4(p_index * t_index_size, stream);
		if (stat != IO_NORMAL)
			return checkloadstat(stat);
		
		stat = IO_write_uint4(p_length * t_index_size, stream);
		if (stat != IO_NORMAL)
			return checkloadstat(stat);
	}
	else
	{
		if ((stat = IO_write_uint2(p_index * t_index_size, stream)) != IO_NORMAL)
			return stat;
		if ((stat = IO_write_uint2(p_length * t_index_size, stream)) != IO_NORMAL)
			return stat;
	}

	return IO_NORMAL;
}

// SN-2014-10-31: [[ Bug 13879 ]] Update the way the string is measured.
// Adds the bytes that the string takes up in the file to x_size. False, and the script is told,
// if there is no memory to find that out
bool measure_stringref(OXTStringRef p_string, uint32_t p_version, uint32_t& x_size)
{
    OXTStringEncoding t_encoding;
    uint32_t t_additional_bytes = 0;
    

    if (p_version < kOXTStackFileFormatVersion_7_0)
        t_encoding = kOXTStringEncodingNative;
    else
        t_encoding = kOXTStringEncodingUTF8;
   
    // Encode the string to get the right length
    OXTAutoDataRef t_data;
    if (!OXTStringEncode(p_string, t_encoding, false, &t_data))
    {
        OXTNoMemoryTellScript();
        return false;
    }

    uint32_t t_length;
    t_length = OXTDataGetLength(*t_data);
    
    if (p_version < kOXTStackFileFormatVersion_7_0)
    {
        // Full string is written in 5.5 format:
        //  - length is written as a uint2
        //  - NULL char is included
        // OXT-Beyond: as IO_write_string_legacy_full writes it: nothing but
        //   the length of an empty one, and no more than fits in that.
        if (t_length != 0)
            t_length = OXTU_min(t_length + 1, MAXUINT2);
        t_additional_bytes = 2;
    }
    else
    {
        // 7.0 format may write the length as a uint4
        if (t_length < 16384)
            t_additional_bytes = 2;
        else
            t_additional_bytes = 4;
    }
    
    x_size += t_length + t_additional_bytes;
    return true;
}

// MW-2012-03-04: [[ StackFile5500 ]] Compute the number of bytes the attributes will
//   take up when serialized.
bool OXTBlock::measureattrs(uint32_t p_version, uint32_t& r_size)
{
	// If there are no attrs, then the size is 0.
	if (!hasatts())
	{
		r_size = 0;
		return true;
	}

	uint32_t t_size;
	
	// The flags field.
	t_size = 4;
	// The font index (if any)
	// OXT-Beyond: when save() writes one. This counted it always, so a block
	//   with metadata and nothing of its own about the font, in a paragraph
	//   of native characters, had two bytes more in the 5.5 format than were
	//   written: what read the file took them from what follows.
	if ((flags & F_FATTR_MASK) != 0 || saves_as_unicode(parent, p_version))
		t_size += 2;
	if ((flags & F_HAS_COLOR) != 0)
		t_size += 6;
	if ((flags & F_HAS_BACK_COLOR) != 0)
		t_size += 6;
	if ((flags & F_HAS_SHIFT) != 0)
		t_size += 2;

	// MW-2012-05-04: [[ Values ]] linkText / imageSource / metaData are now uniqued
	//   strings.
	if ((flags & F_HAS_LINK) != 0 &&
	    !measure_stringref(atts -> linktext, p_version, t_size))
		return false;
	if ((flags & F_HAS_IMAGE) != 0 &&
	    !measure_stringref(atts -> imagesource, p_version, t_size))
		return false;
	if ((flags & F_HAS_METADATA) != 0 &&
	    !measure_stringref((OXTStringRef)atts -> metadata, p_version, t_size))
		return false;

	r_size = t_size;
	return true;
}
