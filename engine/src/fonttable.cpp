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
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"

#include "object.h"
#include "OXTBlock.h"
#include "button.h"
#include "graphic.h"
#include "group.h"
#include "oxtio.h"
#include "field.h"
#include "styledtext.h"
#include "font.h"
#include "oxtstring.h"

#include "stackfileformat.h"

////////////////////////////////////////////////////////////////////////////////

struct OXTLogicalFontTableEntry
{
	OXTNameRef textfont;
	uint2 textstyle;
	uint2 textsize;
};

inline bool operator== (const OXTLogicalFontTableEntry& a, const OXTLogicalFontTableEntry& b)
{
    return a.textfont == b.textfont
            && a.textstyle == b.textstyle
            && a.textsize == b.textsize;
}

static uint32_t s_logical_font_table_size = 0;
static uint32_t s_logical_font_table_capacity = 0;
static OXTLogicalFontTableEntry *s_logical_font_table = nil;

// OXT-Beyond: whether a font is not in the table, as there was no memory for it, or as a file has no
//   number for more than 65,535 of them. What is written with the others would come back in other
//   fonts, so OXTLogicalFontTableSave fails then
static bool s_logical_font_table_lacks_one = false;

////////////////////////////////////////////////////////////////////////////////

static void OXTLogicalFontTableGetEntry(uint32_t p_index, OXTNameRef& r_textfont, uint2& r_textstyle, uint2& r_textsize, bool& r_unicode)
{
	r_textfont = s_logical_font_table[p_index] . textfont;
	r_textstyle = s_logical_font_table[p_index] . textstyle;
	r_textsize = s_logical_font_table[p_index] . textsize & 0x7fff;
	r_unicode = (s_logical_font_table[p_index] . textsize & 0x8000) != 0;
}

static void OXTLogicalFontTableSetEntry(uint32_t p_index, OXTNameRef p_textfont, uint2 p_textstyle, uint2 p_textsize, bool p_unicode)
{
    s_logical_font_table[p_index] . textfont = p_textfont;
	s_logical_font_table[p_index] . textstyle = p_textstyle;
	s_logical_font_table[p_index] . textsize = p_textsize & 0x7fff;
	if (p_unicode)
		s_logical_font_table[p_index] . textsize |= 0x8000;
}

static uint32_t OXTLogicalFontTableLookupEntry(OXTNameRef p_textfont, uint2 p_textstyle, uint2 p_textsize, bool p_unicode, bool p_add)
{
	OXTLogicalFontTableEntry t_entry;
	t_entry . textfont = p_textfont;
	t_entry . textstyle = p_textstyle;
	t_entry . textsize = p_textsize & 0x7fff;
	if (p_unicode)
		t_entry . textsize |= 0x8000;
	
	for(uint32_t i = 0; i < s_logical_font_table_size; i++)
		if (t_entry == s_logical_font_table[i])
			return i;

	if (p_add)
	{
		if (s_logical_font_table_size == UINT16_MAX ||
			(s_logical_font_table_size == s_logical_font_table_capacity &&
			 !OXTMemoryResizeArray(s_logical_font_table_capacity > 0 ? s_logical_font_table_capacity * 2 : 32, s_logical_font_table, s_logical_font_table_capacity)))
		{
			s_logical_font_table_lacks_one = true;
			return s_logical_font_table_size - 1;
		}
		
		s_logical_font_table[s_logical_font_table_size++] = t_entry;
        OXTValueRetain(t_entry.textfont);
	}

	return s_logical_font_table_size - 1;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTLogicalFontTableInitialize(void)
{
	s_logical_font_table_size = 0;
	s_logical_font_table_capacity = 0;
	s_logical_font_table = nil;
	return true;
}

void OXTLogicalFontTableFinalize(void)
{
	OXTLogicalFontTableFinish();
}

void OXTLogicalFontTableFinish(void)
{
	for(uint32_t i = 0; i < s_logical_font_table_size; i++)
	{
		OXTNameRef t_textfont;
		uint2 t_textstyle;
		uint2 t_textsize;
		bool t_unicode;
		OXTLogicalFontTableGetEntry(i, t_textfont, t_textstyle, t_textsize, t_unicode);
		OXTValueRelease(t_textfont);
	}
	OXTMemoryDeleteArray(s_logical_font_table);

	s_logical_font_table_size = 0;
	s_logical_font_table_capacity = 0;
	s_logical_font_table = nil;
	s_logical_font_table_lacks_one = false;
}

IO_stat OXTLogicalFontTableLoad(IO_handle p_stream, uint32_t p_version)
{
	// Delete any existing font table.
	OXTLogicalFontTableFinish();

	// Keep track of any IO errors.
	IO_stat t_stat;
	t_stat = IO_NORMAL;

	// Read the number of entries.
	uint2 t_count;
	if (t_stat == IO_NORMAL)
		t_stat = IO_read_uint2(&t_count, p_stream);

	// Allocate an array big enough to hold all of them.
	if (t_stat == IO_NORMAL)
		if (!OXTMemoryNewArray(t_count, s_logical_font_table))
			t_stat = IO_ERROR;

	if (t_stat == IO_NORMAL)
	{
		// The size and capacity of the table are equal to the count.
		s_logical_font_table_size = s_logical_font_table_capacity = t_count;

		// Iterate t_count times to load each entry in.
		for(uint32_t i = 0; i < t_count && t_stat == IO_NORMAL; i++)
		{
			OXTAutoStringRef t_textfont_string;
			uint2 t_textsize, t_textstyle;

			// Read in the textSize, textStyle and (original) textFont props.
			t_stat = IO_read_uint2(&t_textsize, p_stream);
			if (t_stat == IO_NORMAL)
				t_stat = IO_read_uint2(&t_textstyle, p_stream);
			
			// MW-2013-11-20: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
			if (t_stat == IO_NORMAL)
				t_stat = IO_read_stringref_new(&t_textfont_string, p_stream, p_version >= kOXTStackFileFormatVersion_7_0);

			// Now convert the textFont string into a name, splitting off the
			// lang tag (if any).
			OXTAutoStringRef t_textfont;
			bool t_is_unicode;
			if (t_stat == IO_NORMAL)
			{
				uindex_t t_offset;
				if (OXTStringFirstIndexOfChar(*t_textfont_string, ',', 0, kOXTStringOptionCompareExact, t_offset))
				{
					if (!OXTStringCopySubstring(*t_textfont_string, OXTRangeMake(0, t_offset), &t_textfont))
						t_stat = IO_ERROR;
					t_is_unicode = true;
				}
				else
				{
					t_textfont = *t_textfont_string;
					t_is_unicode = false;
				}

			}
				
			OXTNameRef t_textfont_name;
			if (t_stat == IO_NORMAL)
				if (!OXTNameCreate(*t_textfont, t_textfont_name))
					t_stat = IO_ERROR;

			// Set the appropriate table entry.
			if (t_stat == IO_NORMAL)
				OXTLogicalFontTableSetEntry(i, t_textfont_name, t_textstyle, t_textsize, t_is_unicode);
		}
	}

	return t_stat;
}

IO_stat OXTLogicalFontTableSave(IO_handle p_stream, uint32_t p_version)
{
	IO_stat t_stat;
	t_stat = s_logical_font_table_lacks_one ? IO_ERROR : IO_NORMAL;

	if (t_stat == IO_NORMAL)
		t_stat = IO_write_uint2(s_logical_font_table_size, p_stream);
	
	if (t_stat == IO_NORMAL)
		for(uint32_t i = 0; i < s_logical_font_table_size && t_stat == IO_NORMAL; i++)
		{
			OXTNameRef t_textfont;
			uint2 t_textstyle;
			uint2 t_textsize;
			bool t_is_unicode;
			OXTLogicalFontTableGetEntry(i, t_textfont, t_textstyle, t_textsize, t_is_unicode);

			if (t_textfont == nil)
				t_textfont = kOXTEmptyName;

			t_stat = IO_write_uint2(t_textsize, p_stream);
			if (t_stat == IO_NORMAL)
				t_stat = IO_write_uint2(t_textstyle, p_stream);

			// MW-2012-05-03: [[ Values* ]] Use a stringref and format to build
			//   the actual font name.
			OXTAutoStringRef t_unicode_textfont;
			if (t_stat == IO_NORMAL)
			{
				if (t_is_unicode)
				{
                    if (!OXTStringFormat(&t_unicode_textfont, "%@,unicode", OXTNameGetString(t_textfont)))
						t_stat = IO_ERROR;
				}
				else
					t_unicode_textfont = OXTNameGetString(t_textfont);
			}
			
			// MW-2013-11-20: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
            if (t_stat == IO_NORMAL)
                t_stat = IO_write_stringref_new(*t_unicode_textfont, p_stream, p_version >= kOXTStackFileFormatVersion_7_0);
		}

	return t_stat;
}

void OXTLogicalFontTableAdd(OXTNameRef p_font, uint16_t p_style, uint16_t p_size, bool p_is_unicode)
{
	OXTLogicalFontTableLookupEntry(p_font, p_style, p_size, p_is_unicode, true);
}

uint16_t OXTLogicalFontTableMap(OXTNameRef p_font, uint16_t p_style, uint16_t p_size, bool p_is_unicode)
{
	return OXTLogicalFontTableLookupEntry(p_font, p_style, p_size, p_is_unicode, false);
}

void OXTLogicalFontTableLookup(uint16_t p_index, OXTNameRef& r_font, uint16_t& r_style, uint16_t& r_size, bool& r_is_unicode)
{
	// MW-2012-02-17: [[ LogFonts ]] It appears that it is possible for objects
	//   to be saved with invalid font indices from previous engines, rather than
	//   abort we take the previous engines behavior - substitute the default
	//   font!
	if (p_index < s_logical_font_table_size)
		OXTLogicalFontTableGetEntry(p_index, r_font, r_style, r_size, r_is_unicode);
	else
	{
		r_font = OXTN_default_text_font;
		r_style = FA_DEFAULT_STYLE;
		r_size = DEFAULT_TEXT_SIZE;
		r_is_unicode = false;
	}

}

////////////////////////////////////////////////////////////////////////////////

