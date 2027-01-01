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

#include "field.h"
#include "paragraf.h"
#include "text.h"
#include "osspec.h"

#include "oxtstring.h"
#include "uidc.h"

////////////////////////////////////////////////////////////////////////////////

// Platform-specific ifdefs (mac is different from linux/windows in some ways).
#ifdef _MACOSX
#define EXPORT_RTF_PLATFORM_TAG "\\mac"
#define EXPORT_RTF_PLATFORM_CHARSET "77"
#define EXPORT_RTF_PLATFORM_DPI 72
#else
#define EXPORT_RTF_PLATFORM_TAG "\\ansi"
#define EXPORT_RTF_PLATFORM_CHARSET "0"
#define EXPORT_RTF_PLATFORM_DPI 96
#endif

// Simple class managing a set of unique (indexed) values.
template<class T> class export_rtf_table_t
{
public:
	export_rtf_table_t(void)
	{
		m_count = m_capacity = 0;
		m_array = nil;
	}

	~export_rtf_table_t(void)
	{
		OXTMemoryDeleteArray(m_array);
	}

	uint32_t count(void) const
	{
		return m_count;
	}

	void add(T p_entry)
	{
		uint32_t t_index;
		if (find(p_entry, t_index))
			return;

		if (m_count + 1 > m_capacity)
			if (!OXTMemoryResizeArray(m_capacity == 0 ? 16 : m_capacity * 2, m_array, m_capacity))
				return;

		if (m_count - t_index > 0)
			memmove(m_array + t_index + 1, m_array + t_index, sizeof(T) * (m_count - t_index));

		m_array[t_index] = p_entry;
		m_count += 1;
	}

	uint32_t lookup(T p_entry) const
	{
		uint32_t t_index;
		if (!find(p_entry, t_index))
			t_index = 0;
		return t_index;
	}

	T operator[] (uint32_t p_index) const
	{
		return m_array[p_index];
	}

private:
	bool find(T p_entry, uint32_t& r_index) const
	{
		for(r_index = 0; r_index < m_count; r_index++)
			if (p_entry == m_array[r_index])
				return true;

		return false;
	}

	uint32_t m_count;
	uint32_t m_capacity;
	T *m_array;
};

// Simple class managing an array of values.
template<class T> class export_rtf_array_t
{
public:
	export_rtf_array_t(void)
	{
		m_count = m_capacity = 0;
		m_array = nil;
	}

	~export_rtf_array_t(void)
	{
		OXTMemoryDeleteArray(m_array);
	}

	uint32_t count(void) const
	{
		return m_count;
	}

	void append(T p_entry)
	{
		if (m_count + 1 > m_capacity)
			if (!OXTMemoryResizeArray(m_capacity == 0 ? 16 : m_capacity * 2, m_array, m_capacity))
				return;

		m_array[m_count++] = p_entry;
	}


	T operator[] (uint32_t p_index) const
	{
		return m_array[p_index];
	}

private:
	uint32_t m_count;
	uint32_t m_capacity;
	T *m_array;
};

// A collection of char styles that are applied to a run.
struct export_rtf_char_style_t
{
	bool italic_on : 1;
	bool bold_on : 1;
	bool strike_on : 1;
	bool underline_on : 1;
	bool superscript_on : 1;
	bool subscript_on : 1;
	bool link_on : 1;
	int32_t font_index;
	int32_t font_size;
	int32_t text_color_index;
	int32_t background_color_index;
	// OXT-Beyond: what was last written for the characters of complex scripts, which have a
	// font, a size and so on of their own in RTF
	bool complex_italic_on : 1;
	bool complex_bold_on : 1;
	int32_t complex_font_index;
	int32_t complex_font_size;
	OXTStringRef link_text;
	OXTStringRef metadata;
};

// The rtf export context structure.
struct export_rtf_t
{
	// The list of fonts that are in the font table.
	export_rtf_table_t<OXTNameRef> fonts;
	// The list of colors that are in the color table.
	export_rtf_table_t<uint32_t> colors;
	// The list styles that are in the list table, one for each list of the text.
	// OXT-Beyond: (A second list that looked like one before it had no entry, and
	// its paragraphs were in no list.)
	export_rtf_array_t<uint32_t> lists;
	// The mapping from paragraph index to list style id (if an entry is zero
	// then the paragraph has no list styling).
	export_rtf_array_t<uint32_t> list_ids;
	// The buffer containing the output text.
	OXTStringRef m_text;

	// The styles we inherit from the field (used for list labels).
	export_rtf_char_style_t parent_style;
	
	// The stack of styles currently in play. This will have at most three
	// levels at the moment, as the maximum nesting is (link, metadata, bgcolor).
	export_rtf_char_style_t styles[4];
	// The current 'top' style in the stack.
	uint32_t style_index;

	// The 0-based index of the paragraph (used to get list_ids).
	uint32_t paragraph_index;

	// The encoded list style in effect at this point.
	uint32_t list_style;
};

////////////////////////////////////////////////////////////////////////////////

// Convert pixels to twentieth's of a point.
static int32_t pixels_to_twips(int32_t p_pixels)
{
	return p_pixels * 20;
}

// Convert pixels to half points.
// OXT-Beyond: rounded up. A size of 13 pixels is 9.75 points. It was written as 9.5, which is
// 12 pixels when it is read again, so that text of an odd size got smaller each time.
static int32_t pixels_to_half_points(int32_t p_pixels)
{
	return (p_pixels * 144 + EXPORT_RTF_PLATFORM_DPI - 1) / EXPORT_RTF_PLATFORM_DPI;
}

// Fetch the depth of an encoded list style.
static uint32_t export_rtf_get_list_style_depth(uint32_t p_style)
{
	return p_style & 0xf;
}

// Get the type of list at level p_level in the given encoded list style.
static uint32_t export_rtf_get_list_style_level(uint32_t p_style, uint32_t p_level)
{
	return (((p_style >> 4) >> (p_level * 3)) & 0x7) + 1;
}

// Set the depth of the encoded list style.
static void export_rtf_set_list_style_depth(uint32_t& x_style, uint32_t p_depth)
{
	x_style = (x_style & ~0xf) | (p_depth & 0xf);
}

// Set the level of the encoded list style to the given style.
static void export_rtf_set_list_style_level(uint32_t& x_style, uint32_t p_depth, uint32_t p_list_type)
{
	x_style = (x_style & ~(0x7 << (4 + p_depth * 3))) | ((p_list_type - 1) << (4 + p_depth * 3));
}

// Compute a new encoded list style when presented with a new depth/style
// for an additional paragraph. It returns 'true' if the style has changed,
// 'false' otherwise. (If it returns true, it means 'base_style' should be
// recorded and a new list is beginning as 'new_style', or none if that is 0).
static bool export_rtf_process_list_style(uint32_t p_base_style, uint32_t p_list_style, uint32_t p_list_depth, uint32_t& r_new_style)
{
	// If this is a skip style, then do nothing.
	if (p_list_style == kOXTParagraphListStyleSkip)
	{
		r_new_style = p_base_style;
		return false;
	}

	// If this paragraph has no list style set, then that terminates the list.
	if (p_list_style == kOXTParagraphListStyleNone)
	{
		r_new_style = 0;

		// If the base style is 0, then this isn't terminating anything so return
		// false.
		return p_base_style != 0;
	}

	// We can emit a maximum of 9 levels into RTF.
	if (p_list_depth > 8)
		p_list_depth = 8;

	// Get the current number of levels assigned.
	uint32_t t_base_depth;
	t_base_depth = p_base_style & 0xf;

	// If this paragraph is at greater depth, then add the style in to the existing
	// list and return.
	if (p_list_depth + 1 > t_base_depth)
	{
		r_new_style = p_base_style;
		export_rtf_set_list_style_depth(r_new_style, p_list_depth + 1);
		export_rtf_set_list_style_level(r_new_style, p_list_depth, p_list_style);
		return false;
	}

	// Otherwise, we must be adding another paragraph to an existing level so check
	// the style is the same.
	// OXT-Beyond: where it is not, the new list begins with this paragraph's style.
	// That was left out, so the list had the style of its second paragraph, and
	// none if it had only one. The levels above are as they were.
	if (export_rtf_get_list_style_level(p_base_style, p_list_depth) != p_list_style)
	{
		r_new_style = p_base_style & ((1U << (4 + p_list_depth * 3)) - 1);
		export_rtf_set_list_style_depth(r_new_style, p_list_depth + 1);
		export_rtf_set_list_style_level(r_new_style, p_list_depth, p_list_style);
		return true;
	}

	// If we get here, no changes have been made to the style, so continue.
	r_new_style = p_base_style;
	return false;
}

// Accumulate all the tables needed to export the rtf.
static bool export_rtf_build_tables(void *p_context, OXTFieldExportEventType p_event_type, const OXTFieldExportEventData& p_event_data)
{
	export_rtf_t& ctxt = *(export_rtf_t *)p_context;

	if (p_event_type == kOXTFieldExportEventNativeRun || p_event_type == kOXTFieldExportEventUnicodeRun)
	{
		ctxt . fonts . add(p_event_data . character_style . text_font);
		ctxt . colors . add(p_event_data . character_style . text_color);
		if (p_event_data . character_style . has_background_color)
			ctxt . colors . add(p_event_data . character_style . background_color);
	}
	else if (p_event_type == kOXTFieldExportEventBeginParagraph)
	{
		ctxt . colors . add(p_event_data . paragraph_style . border_color);
		if (p_event_data . paragraph_style . has_background_color)
			ctxt . colors . add(p_event_data . paragraph_style . background_color);

		uint32_t t_new_list_style;
		if (export_rtf_process_list_style(ctxt . list_style, p_event_data . paragraph_style . list_style, p_event_data . paragraph_style . list_depth, t_new_list_style))
			ctxt . lists . append(ctxt . list_style);
		ctxt . list_style = t_new_list_style;

		if (p_event_data . paragraph_style . list_style != kOXTParagraphListStyleNone)
			ctxt . list_ids . append(ctxt . lists . count() + 1);
		else
			ctxt . list_ids . append(0);
	}

	return true;
}

// Emit a run of native text, taking care to encode appropriate chars
// (in particular, line break - 0x0b).
static void export_rtf_emit_native_text(OXTStringRef& x_buffer, const uint8_t *p_chars, uint32_t p_char_count)
{
	for(;;)
	{
		uint32_t t_end;
		for(t_end = 0; t_end < p_char_count; t_end++)
			if (p_chars[t_end] < 0x20 ||
				p_chars[t_end] >= 0x80 ||
				p_chars[t_end] == 0x5c ||
				p_chars[t_end] == 0x7b ||
				p_chars[t_end] == 0x7d ||
				p_chars[t_end] == 0x0b)
				break;

		if (t_end > 0)
		{
			/* UNCHECKED */ OXTStringAppendFormat(x_buffer, "%.*s", t_end, p_chars);
			p_char_count -= t_end;
			p_chars += t_end;
		}

		if (p_char_count == 0)
			break;

		if (*p_chars != 0x0b)
			/* UNCHECKED */ OXTStringAppendFormat(x_buffer, "\\'%02X", *p_chars);
		else
			/* UNCHECKED */ OXTStringAppendFormat(x_buffer, "\\line ");
		p_chars += 1;
		p_char_count -= 1;
	}
}

// OXT-Beyond: emit a text that is not one of the field's, such as a link or the metadata. It was
// written as it is, and a brace in it ended the group that it stands in. Where it is in quotes, in
// the instruction of a field, a quote and a backslash have a backslash before them.
static void export_rtf_emit_escaped_text(OXTStringRef x_buffer, OXTStringRef p_text, bool p_quoted)
{
	for(uindex_t i = 0; i < OXTStringGetLength(p_text); i++)
	{
		unichar_t t_char;
		t_char = OXTStringGetCharAtIndex(p_text, i);

		char_t t_native;
		if (t_char == '\\')
			/* UNCHECKED */ OXTStringAppendFormat(x_buffer, p_quoted ? "\\\\\\\\" : "\\\\");
		else if (t_char == '"' && p_quoted)
			/* UNCHECKED */ OXTStringAppendFormat(x_buffer, "\\\\\"");
		else if (t_char == '{' || t_char == '}')
			/* UNCHECKED */ OXTStringAppendFormat(x_buffer, "\\%c", t_char);
		else if (t_char >= 0x20 && t_char < 0x7f)
			/* UNCHECKED */ OXTStringAppendChar(x_buffer, t_char);
		else if ((t_char < 0x20 || t_char >= 0xa0) && OXTUnicodeMapToNative(&t_char, 1, t_native))
			/* UNCHECKED */ OXTStringAppendFormat(x_buffer, "\\'%02X", t_native);
		else
			/* UNCHECKED */ OXTStringAppendFormat(x_buffer, "\\u%d?", (int16_t)t_char);
	}
}

// Clear an rtf char style.
static void export_rtf_clear_char_style(export_rtf_char_style_t& x_style)
{
	x_style . italic_on = false;
	x_style . bold_on = false;
	x_style . underline_on = false;
	x_style . strike_on = false;
	x_style . superscript_on = false;
	x_style . subscript_on = false;
	x_style . font_index = -1;
	x_style . font_size = -1;
	x_style . text_color_index = -1;
	x_style . background_color_index = -1;
	x_style . complex_italic_on = false;
	x_style . complex_bold_on = false;
	x_style . complex_font_index = -1;
	x_style . complex_font_size = -1;
	x_style . link_text = nil;
	x_style . metadata = nil;
}

// Fetch an rtf char style from a field char style.
static void export_rtf_fetch_char_style(export_rtf_t& ctxt, export_rtf_char_style_t& r_style, const OXTFieldCharacterStyle& p_field_style)
{
	r_style . italic_on = (p_field_style . text_style & (FA_ITALIC | FA_OBLIQUE)) != 0;
	r_style . bold_on = (p_field_style . text_style & FA_WEIGHT) == (FA_BOLD & FA_WEIGHT);
	r_style . strike_on = (p_field_style . text_style & FA_STRIKEOUT) != 0;
	r_style . underline_on = (p_field_style . text_style & FA_UNDERLINE) != 0;
	// OXT-Beyond: (the textShift counts downwards)
	r_style . superscript_on = p_field_style . text_shift < 0;
	r_style . subscript_on = p_field_style . text_shift > 0;
	r_style . link_on = (p_field_style . text_style & FA_LINK) != 0;
	r_style . font_index = ctxt . fonts . lookup(p_field_style . text_font);
	r_style . font_size = pixels_to_half_points(p_field_style . text_size);
	r_style . text_color_index = ctxt . colors . lookup(p_field_style . text_color);
	
	if (p_field_style . has_link_text)
		r_style . link_text = p_field_style . link_text;
	else
		r_style . link_text = nil;
	
	if (p_field_style . has_metadata)
		r_style . metadata = p_field_style . metadata;
	else
		r_style . metadata = nil;
	
	if (p_field_style . has_background_color)
		r_style . background_color_index = ctxt . colors . lookup(p_field_style . background_color);
	else
		r_style . background_color_index = -1;
}

// Emit the changes in char style from old to new.
static void export_rtf_emit_char_style_changes(OXTStringRef p_buffer, export_rtf_char_style_t& p_old, export_rtf_char_style_t& p_new)
{
	if (p_new . italic_on != p_old . italic_on)
		/* UNCHECKED */ OXTStringAppendFormat(p_buffer, p_new . italic_on ? "\\i " : "\\i0 ");
	if (p_new . bold_on != p_old . bold_on)
		/* UNCHECKED */ OXTStringAppendFormat(p_buffer, p_new . bold_on ? "\\b " : "\\b0 ");
	if (p_new . strike_on != p_old . strike_on)
		/* UNCHECKED */ OXTStringAppendFormat(p_buffer, p_new . strike_on ? "\\strike " : "\\strike0 ");
	// MW-2012-03-13: [[ Bug ]] Incorrect tag used for underline - should be 'ul' not 'u'.
	if (p_new . underline_on != p_old . underline_on)
		/* UNCHECKED */ OXTStringAppendFormat(p_buffer, p_new . underline_on ? "\\ul " : "\\ul0 ");
	if (p_new . superscript_on != p_old . superscript_on || p_new . subscript_on != p_old . subscript_on)
		/* UNCHECKED */ OXTStringAppendFormat(p_buffer, p_new . subscript_on ? "\\sub " : (p_new . superscript_on ? "\\super " : "\\nosupersub "));
	if (p_new . font_index != p_old . font_index)
		/* UNCHECKED */ OXTStringAppendFormat(p_buffer, "\\f%d ", p_new . font_index);
	if (p_new . font_size != p_old . font_size)
		/* UNCHECKED */ OXTStringAppendFormat(p_buffer, "\\fs%d ", p_new . font_size);
	if (p_new . text_color_index != p_old . text_color_index)
		/* UNCHECKED */ OXTStringAppendFormat(p_buffer, "\\cf%d ", p_new . text_color_index + 1);
	if (p_new . background_color_index != p_old . background_color_index && p_new . background_color_index != -1)
		/* UNCHECKED */ OXTStringAppendFormat(p_buffer, "\\cb%d\\chcbpat%d ", p_new . background_color_index + 1, p_new . background_color_index + 1);
}

// OXT-Beyond: whether RTF counts a character among those of a complex script: the scripts that
// are written from right to left, those of India and South East Asia, Ethiopic and others. These
// are the blocks that LibreOffice 24.2 takes for such, found out with a letter of each. A few
// scripts among those above U+FFFF are not, but what is written for them does no harm.
static bool export_rtf_is_complex(codepoint_t p_char)
{
	static const struct { codepoint_t first, last; } s_complex[] =
	{
		{ 0x0590, 0x109F },		// Hebrew to Myanmar (and then Georgian, which is none)
		{ 0x1200, 0x139F },		// Ethiopic
		{ 0x1700, 0x18AF },		// Tagalog to Mongolian
		{ 0x1900, 0x1C7F },		// Limbu to Ol Chiki
		{ 0x1CC0, 0x1CFF },		// Sundanese Supplement, Vedic Extensions
		{ 0x2D30, 0x2DDF },		// Tifinagh, Ethiopic Extended
		{ 0xA4D0, 0xA63F },		// Lisu, Vai
		{ 0xA6A0, 0xA6FF },		// Bamum
		{ 0xA800, 0xA95F },		// Syloti Nagri to Rejang
		{ 0xA980, 0xAB2F },		// Javanese to Ethiopic Extended-A
		{ 0xABC0, 0xABFF },		// Meetei Mayek
		{ 0xFB1D, 0xFDFF },		// Hebrew and Arabic Presentation Forms
		{ 0xFE70, 0xFEFE },		// Arabic Presentation Forms-B
		{ 0x10000, 0x16FDF },	// Linear B to Miao, with Old South Arabian
		{ 0x1E000, 0x1EFFF },	// Glagolitic Supplement to Arabic Mathematical Symbols
	};

	for(uindex_t i = 0; i < sizeof(s_complex) / sizeof(s_complex[0]); i++)
		if (p_char >= s_complex[i] . first && p_char <= s_complex[i] . last)
			return true;
	return false;
}

static bool export_rtf_has_complex_text(OXTStringRef p_text, OXTRange p_range)
{
	if (OXTStringIsNative(p_text))
		return false;

	uindex_t t_end = p_range . offset + p_range . length;
	for(uindex_t i = p_range . offset; i < t_end; i++)
	{
		codepoint_t t_char = OXTStringGetCharAtIndex(p_text, i);
		if (OXTUnicodeCodepointIsHighSurrogate(t_char) && i + 1 < t_end)
		{
			codepoint_t t_low = OXTStringGetCharAtIndex(p_text, i + 1);
			if (OXTUnicodeCodepointIsLowSurrogate(t_low))
			{
				t_char = OXTUnicodeSurrogatesToCodepoint(t_char, t_low);
				i++;
			}
		}
		if (export_rtf_is_complex(t_char))
			return true;
	}
	return false;
}

// OXT-Beyond: \f, \fs, \b and \i are for the characters of other scripts only. Those of a complex
// one have \af, \afs, \ab and \ai after \rtlch, and LibreOffice showed such text in the font and
// the size that it has for text without any. (WordPad goes by the others for every character. The
// \ltrch is there because \rtlch also says that the text goes from right to left.)
static void export_rtf_emit_complex_style_changes(OXTStringRef p_buffer, export_rtf_char_style_t& x_style)
{
	if (x_style . complex_italic_on == x_style . italic_on &&
		x_style . complex_bold_on == x_style . bold_on &&
		x_style . complex_font_index == x_style . font_index &&
		x_style . complex_font_size == x_style . font_size)
		return;

	/* UNCHECKED */ OXTStringAppendFormat(p_buffer, "\\rtlch");
	if (x_style . complex_italic_on != x_style . italic_on)
		/* UNCHECKED */ OXTStringAppendFormat(p_buffer, x_style . italic_on ? "\\ai" : "\\ai0");
	if (x_style . complex_bold_on != x_style . bold_on)
		/* UNCHECKED */ OXTStringAppendFormat(p_buffer, x_style . bold_on ? "\\ab" : "\\ab0");
	if (x_style . complex_font_index != x_style . font_index)
		/* UNCHECKED */ OXTStringAppendFormat(p_buffer, "\\af%d", x_style . font_index);
	if (x_style . complex_font_size != x_style . font_size)
		/* UNCHECKED */ OXTStringAppendFormat(p_buffer, "\\afs%d", x_style . font_size);
	/* UNCHECKED */ OXTStringAppendFormat(p_buffer, "\\ltrch ");

	x_style . complex_italic_on = x_style . italic_on;
	x_style . complex_bold_on = x_style . bold_on;
	x_style . complex_font_index = x_style . font_index;
	x_style . complex_font_size = x_style . font_size;
}

// Properly close any open style.
static void close_open_styles(export_rtf_t& ctxt)
{
    // We close all the previous styles when a link is over
    while(ctxt . style_index > 0)
    {
        if (ctxt . styles[ctxt . style_index - 1] . metadata != ctxt . styles[ctxt.style_index] . metadata)
            /* UNCHECKED */ OXTStringAppend(ctxt . m_text, OXTSTR("}}"));
        
        if (ctxt . styles[ctxt . style_index - 1] . link_text != ctxt . styles[ctxt.style_index] . link_text)
            /* UNCHECKED */ OXTStringAppend(ctxt . m_text, OXTSTR("}}"));
        
        if (ctxt . styles[ctxt . style_index - 1] . background_color_index != ctxt . styles[ctxt.style_index] . background_color_index)
            /* UNCHECKED */ OXTStringAppend(ctxt . m_text, OXTSTR("}"));
        
        ctxt . style_index -= 1;
    }
}

// Emit the paragraph content. This is the second pass of rtf generation, the
// first pass constructs the necessary tables.
static bool export_rtf_emit_paragraphs(void *p_context, OXTFieldExportEventType p_event_type, const OXTFieldExportEventData& p_event_data)
{
	export_rtf_t& ctxt = *(export_rtf_t *)p_context;

	// If this is the first paragraph, then emit the tables first.
	if (p_event_type == kOXTFieldExportEventBeginParagraph && p_event_data . is_first_paragraph)
	{
		// Output the inital info.
		/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "{\\rtf1" EXPORT_RTF_PLATFORM_TAG " ");
		
		// Output the font table.
		if (ctxt . fonts . count() > 0)
		{
			/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "{\\fonttbl");
			for(uint32_t i = 0; i < ctxt . fonts . count(); i++)
				/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "{\\f%d\\fnil \\fcharset" EXPORT_RTF_PLATFORM_CHARSET " %@;}", i, OXTNameGetString(ctxt.fonts[i]));
			/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "}\n");
		}
		
		// Output the color table.
		if (ctxt . colors . count() > 0)
		{
			/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "{\\colortbl;");
			for(uint32_t i = 0; i < ctxt . colors . count(); i++)
            {
                // SN-2015-11-19: [[ Bug 16451 ]] OXTscreen knows better than
                // us how to unpack a colour pixel.
                OXTColor t_color;
				OXTColorSetPixel(t_color, ctxt . colors[i]);
                /* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text,
                                                     "\\red%d\\green%d\\blue%d;",
                                                     OXTClamp(t_color.red >> 8, 0, 255),
                                                     OXTClamp(t_color.green >> 8, 0, 255),
                                                     OXTClamp(t_color.blue >> 8, 0, 255));
            }
			/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "}\n");
		}
		
		// Fetch the char rtf styles that are inherited (for listtext labels).
		// OXT-Beyond: (also if there is no list: a line of the style "skip" has such a label
		// then too, and it got what was in memory)
		export_rtf_fetch_char_style(ctxt, ctxt . parent_style, p_event_data . character_style);

		// Output the list table.
		if (ctxt . lists . count() > 0)
		{
			/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "{\\*\\listtable");
			for(uint32_t i = 0; i < ctxt . lists . count(); i++)
			{
				/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "{\\list\n");
				for(uint32_t j = 0; j < export_rtf_get_list_style_depth(ctxt . lists[i]); j++)
				{
					uint32_t t_list_style;
					t_list_style = export_rtf_get_list_style_level(ctxt . lists[i], j);
					if (t_list_style < kOXTParagraphListStyleNumeric)
					{
						int32_t t_char;
						const char *t_marker;
						if (t_list_style == kOXTParagraphListStyleDisc)
							t_char = 0x2022, t_marker = "disc";
						else if (t_list_style == kOXTParagraphListStyleSquare)
							t_char = 0x25AA, t_marker = "square";
						else if (t_list_style == kOXTParagraphListStyleCircle)
							t_char = 0x25E6, t_marker = "circle";
                        else // kOXTParagraphListStyleNone
                        {
                            OXTAssert(t_list_style == kOXTParagraphListStyleNone);
                            return false;
                        }
						/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "{\\listlevel\\levelnfc23\\leveljc0\\levelstartat1\\levelfollow0{\\*\\levelmarker \\{%s\\}}{\\leveltext\\'01\\u%d.;}{\\levelnumbers;}",
													t_marker, t_char);
					}
					else
					{
						int32_t t_type;
						switch(t_list_style)
						{
							case kOXTParagraphListStyleNumeric: t_type = 0; break;
							case kOXTParagraphListStyleLowerCase: t_type = 4; break;
							case kOXTParagraphListStyleUpperCase: t_type = 3; break;
							case kOXTParagraphListStyleLowerRoman: t_type = 2; break;
							case kOXTParagraphListStyleUpperRoman: t_type = 1; break;
						}
						/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "{\\listlevel\\levelnfc%d\\leveljc0\\levelstartat1\\levelfollow0{\\leveltext\\'02\\'0%d.;}{\\levelnumbers\\'01;}", t_type, j);
					}
					
					export_rtf_emit_char_style_changes(ctxt.m_text, ctxt . styles[0], ctxt . parent_style);
					
					/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "}\n");
				}
				/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "\\listid%d}\n", i + 1);
			}
			/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "}\n");
		
			/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "{\\*\\listoverridetable");
			for(uint32_t i = 0; i < ctxt . lists . count(); i++)
				/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "{\\listoverride\\listid%d\\listoverridecount0\\ls%d}\n",
													 i + 1, i + 1);
			/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "}\n");
		}		
	}
	
	if (p_event_type == kOXTFieldExportEventBeginParagraph)
	{
		// If we aren't on the first paragraph, then emit a paragraph separator.
		if (!p_event_data . is_first_paragraph)
			/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "\\par ");

		// Clear all the paragraph properties.
		/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "\\pard ");
		
		// OXT-Beyond: the metadata of a line was left out. It is no field, as that of
		// characters is: a word processor that brings its fields up to date would put
		// an error in place of the line's text. A program that does not know the word
		// passes over the group.
		if (p_event_data . paragraph_style . has_metadata)
		{
			/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "{\\*\\oxtlinemetadata ");
			export_rtf_emit_escaped_text(ctxt.m_text, p_event_data . paragraph_style . metadata, false);
			/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "}");
		}

		// If we have a background color set, then emit a 'cbpat' control. Note that
		// putting this control later on breaks in openoffice :(
		if (p_event_data . paragraph_style . has_background_color)
			/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "\\cbpat%d ", ctxt.colors.lookup(p_event_data.paragraph_style.background_color) + 1);
		
		// If we have a border set, then emit the border controls.
		// OXT-Beyond: the word for the space inside it is "brsp". "brdsp" is no word of
		// RTF. It follows for engines before this one, which know no other. Without
		// "brdrs" (a simple line) other programs draw no border.
		if (p_event_data . paragraph_style . border_width != 0)
		{
			/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "\\box\\brdrs\\brdrw%d\\brdrcf%d\\brsp%d\\brdsp%d ",
											pixels_to_twips(p_event_data . paragraph_style . border_width),
											ctxt . colors . lookup(p_event_data . paragraph_style . border_color) + 1,
											pixels_to_twips(p_event_data . paragraph_style . padding),
											pixels_to_twips(p_event_data . paragraph_style . padding));
		}
		
		// Compute the left / first indent depending on whether the paragraph has a list
		// style or not.
		int32_t t_left_indent, t_first_indent;
		t_left_indent = 0;
		t_first_indent = 0;
		if (p_event_data . paragraph_style . list_style == kOXTParagraphListStyleNone)
		{
			// If no list style, then just use the (effective) settings.
			t_left_indent = p_event_data . paragraph_style . left_indent;
			t_first_indent = p_event_data . paragraph_style . first_indent;
		}
		else
		{
			if (p_event_data . paragraph_style . has_list_indent)
			{
				// If there is a list indent, then left indent is a multiple of it (based on
				// depth).
				t_left_indent = p_event_data . paragraph_style . left_indent + (p_event_data . paragraph_style . list_depth + 1) * p_event_data . paragraph_style . list_indent;
				t_first_indent = -(signed)OXTAbs(p_event_data . paragraph_style . list_indent);
			}
			else
			{
				// Otherwise, the user has overriden things, so use left / first indent
				// directly.
				t_left_indent = p_event_data . paragraph_style . left_indent;
				t_first_indent = -(signed)OXTAbs(p_event_data . paragraph_style . first_indent);
			}
		}
		
		// Emit the controls for first / left / right indent.
		if (t_first_indent != 0)
			/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "\\fi%d ", pixels_to_twips(t_first_indent));
		if (t_left_indent != 0)
			/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "\\li%d ", pixels_to_twips(t_left_indent));
		if (p_event_data . paragraph_style . right_indent != 0)
			/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "\\ri%d ", pixels_to_twips(p_event_data.paragraph_style.right_indent));
		
		// If we have a list style assigned to this paragraph, then process it.
		if (ctxt . list_ids[ctxt . paragraph_index] != 0)
		{
			// Emit a tab-stop at the text indent level.
			/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "\\tx%d", pixels_to_twips(-t_first_indent));
			
			// Emit the level and list style controls.
			/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "\\ls%d", ctxt.list_ids[ctxt.paragraph_index]);
			/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "\\ilvl%d", OXTMin(p_event_data.paragraph_style.list_depth, 8U));
			
			// Emit the tag prefix and styling.
			/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "{\\listtext\\tab");
			export_rtf_emit_char_style_changes(ctxt.m_text, ctxt . styles[ctxt . style_index], ctxt . parent_style);
			
			// Now fetch the list style of the current paragraph and output the
			// appropriate 'listtext' tag.
			uint32_t t_list_style;
			t_list_style = p_event_data . paragraph_style . list_style;
			switch(t_list_style)
			{
			case kOXTParagraphListStyleDisc:
			case kOXTParagraphListStyleCircle:
			case kOXTParagraphListStyleSquare:
			{
				// Emit the correct bullet char in the 'listtext' section.
				uint32_t t_char;
				t_char = (t_list_style == kOXTParagraphListStyleDisc ? 0x2022 : (t_list_style == kOXTParagraphListStyleCircle ? 0x25E6 : 0x25AA));
				/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "\\u%d.\\tab}", t_char);			
			}
			break;
			case kOXTParagraphListStyleNumeric:
			case kOXTParagraphListStyleUpperRoman:
			case kOXTParagraphListStyleLowerRoman:
			case kOXTParagraphListStyleUpperCase:
			case kOXTParagraphListStyleLowerCase:
			{
				// Format the label using the paragraph number supplied by the export process
				// and emit it in the 'listtext' section.
				char t_label_buffer[PG_MAX_INDEX_SIZE];
				const char *t_label_string;
				uint32_t t_label_length;
				OXTParagraph::formatliststyleindex(t_list_style, p_event_data . paragraph_number, t_label_buffer, t_label_string, t_label_length);
				/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, " %.*s\\tab}", t_label_length, t_label_string);
			}
			break;
			case kOXTParagraphListStyleSkip:
				// Just emit a tab in the listtext section. This causes the paragraph to be
				// aligned after an (invisible) number.
				/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "\\tab}");
				break;
			}
		}

		// Emit the appropriate alignment tag.
		switch(p_event_data . paragraph_style . text_align)
		{
		case kOXTParagraphTextAlignLeft:
		case kOXTParagraphTextAlignJustify:
			break;
		case kOXTParagraphTextAlignRight:
			/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "\\qr ");
			break;
		case kOXTParagraphTextAlignCenter:
			/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "\\qc ");
			break;
		}

		// Emit the spacing above and below controls.
		// NOTE: \sa is "space after" and \sb "space before" (opposite of "above" and "below")
		if (p_event_data . paragraph_style . space_above != 0)
			/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "\\sb%d ", pixels_to_twips(p_event_data.paragraph_style.space_above));
		if (p_event_data . paragraph_style . space_below != 0)
			/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "\\sa%d ", pixels_to_twips(p_event_data.paragraph_style.space_below));

		// Increment the paragraph index.
		ctxt . paragraph_index += 1;
	}
	else if (p_event_type == kOXTFieldExportEventEndParagraph)
	{
        close_open_styles(ctxt);
		
		// For neatness, emit a newline after each paragraph.
		if (!p_event_data . is_last_paragraph)
			/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "\n");
	}
	else if (p_event_type == kOXTFieldExportEventNativeRun || p_event_type == kOXTFieldExportEventUnicodeRun)
	{
		// Fetch the new (basic) textstyles - these are ones which can be turned on and off
		// with tags.
		export_rtf_char_style_t t_new_style;
		export_rtf_fetch_char_style(ctxt, t_new_style, p_event_data . character_style);

        // SN-2015-11-17: [[ Bug 16308 ]] Fix RTF export with styles
        // For any change in either the background colour, the metadata or the
        // link associated with the text, we want to reset the style and start
        // with all of them synchronised.
        // That may not be the most efficient way, but that allows styles to
        // overlap without any friction.
        // OXT-Beyond: (a link and a name with the same text, side by side, are two)
        if (t_new_style . link_text != ctxt . styles[ctxt . style_index] . link_text
                || (t_new_style . link_text != nil && t_new_style . link_on != ctxt . styles[ctxt . style_index] . link_on)
                || t_new_style . metadata != ctxt . styles[ctxt . style_index] . metadata
                || t_new_style . background_color_index != ctxt . styles[ctxt . style_index] . background_color_index)
            close_open_styles(ctxt);
        
		// Handle a change in link text.
		if (t_new_style . link_text != ctxt . styles[ctxt . style_index] . link_text)
        {
			if (t_new_style . link_text != nil)
			{
				/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text,
													 "{\\field{\\*\\fldinst %s \"",
													 t_new_style . link_on ? "HYPERLINK" : "LCANCHOR");
				export_rtf_emit_escaped_text(ctxt.m_text, t_new_style . link_text, true);
				/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "\"}{\\fldrslt ");
				ctxt . styles[ctxt . style_index + 1] = ctxt . styles[ctxt . style_index];
                ctxt . styles[ctxt . style_index + 1] . link_text = t_new_style . link_text;
				ctxt . style_index += 1;
			}
		}

		// Handle a change in metadata.
		if (t_new_style . metadata != ctxt . styles[ctxt . style_index] . metadata)
		{
			if (t_new_style . metadata != nil)
			{
				/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "{\\field{\\*\\fldinst LCMETADATA \"");
				export_rtf_emit_escaped_text(ctxt.m_text, t_new_style . metadata, true);
				/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "\"}{\\fldrslt ");
				ctxt . styles[ctxt . style_index + 1] = ctxt . styles[ctxt . style_index];
                ctxt . styles[ctxt . style_index + 1] . metadata = t_new_style . metadata;
				ctxt . style_index += 1;
			}
		}

		// Handle a change in background color.
		if (t_new_style . background_color_index != ctxt . styles[ctxt . style_index] . background_color_index)
		{
            if (t_new_style . background_color_index != -1)
			{
                /* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "{");
				ctxt . styles[ctxt . style_index + 1] = ctxt . styles[ctxt . style_index];
				ctxt . style_index += 1;
			}
		}

		// Emit any style changes.
		export_rtf_emit_char_style_changes(ctxt.m_text, ctxt . styles[ctxt . style_index], t_new_style);
		t_new_style . complex_italic_on = ctxt . styles[ctxt . style_index] . complex_italic_on;
		t_new_style . complex_bold_on = ctxt . styles[ctxt . style_index] . complex_bold_on;
		t_new_style . complex_font_index = ctxt . styles[ctxt . style_index] . complex_font_index;
		t_new_style . complex_font_size = ctxt . styles[ctxt . style_index] . complex_font_size;
		if (export_rtf_has_complex_text(p_event_data . m_text, p_event_data . m_range))
			export_rtf_emit_complex_style_changes(ctxt.m_text, t_new_style);
		ctxt . styles[ctxt . style_index] = t_new_style;

		// Now emit the text, if native its easy, otherwise we must process.
		if (OXTStringIsNative(p_event_data.m_text))
			export_rtf_emit_native_text(ctxt.m_text,
										OXTStringGetNativeCharPtr(p_event_data.m_text) + p_event_data.m_range.offset, 
										p_event_data.m_range.length);
		else
		{
			const unichar_t *t_chars;
			uint32_t t_char_count;
			t_chars = OXTStringGetCharPtr(p_event_data.m_text) + p_event_data.m_range.offset;
			t_char_count = p_event_data.m_range.length;

			// A temporary buffer to store any native converted text in.
			uint8_t *t_native_text;
			t_native_text = new (nothrow) uint8_t[t_char_count];

			// Loop until we are done.
			while(t_char_count > 0)
			{
				// Scan for the next replacement character
				
				
				// Attempt to convert as much as possible to native text. This returns
				// the number of unicode chars consumed in 'used', and the number of native
				// chars created in made.
				uint32_t t_made, t_used;
				OXTTextRunnify(t_chars, t_char_count, t_native_text, t_used, t_made);

				// If made is 0 then we have 'used' unicode chars to emit; otherwise we
				// have 'made' native chars to emit.
				if (t_made == 0)
					for(uint32_t i = 0; i < t_used; i++)
						/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "\\u%d?", t_chars[i]);
				else
					export_rtf_emit_native_text(ctxt.m_text, t_native_text, t_made);
			
				// Update the char / char_count.
				t_chars += t_used;
				t_char_count -= t_used;
			}
		
			// Delete the temporary buffer.
			delete[] t_native_text; // OXT-Beyond: (an array)
		}
	}

	return true;
}

// MW-2012-02-29: [[ FieldExport ]] New RTF export method.
bool OXTField::exportasrtftext(uint32_t p_part_id, int32_t p_start_index, int32_t p_finish_index, OXTStringRef &r_string)
{
	return exportasrtftext(resolveparagraphs(p_part_id), p_start_index, p_finish_index, r_string);
}

/* UNSAFE */ bool OXTField::exportasrtftext(OXTParagraph *p_paragraphs, int32_t p_start_index, int32_t p_finish_index, OXTStringRef &r_string)
{
	export_rtf_t ctxt;
	
	// Create the text buffer
	/* UNCHECKED */ OXTStringCreateMutable(0, ctxt.m_text);

	// Reset the list-style info.
	ctxt . list_style = 0;

	// Execute the first pass which collects all the data that's needed in the header - the font table,
	// color table and list table.
	doexport(kOXTFieldExportParagraphs | kOXTFieldExportRuns | kOXTFieldExportParagraphStyles | kOXTFieldExportCharacterStyles | kOXTFieldExportFlattenStyles, p_paragraphs, p_start_index, p_finish_index, export_rtf_build_tables, &ctxt);

	// Add the final list style, if any.
	if (ctxt . list_style != 0)
		ctxt . lists . append(ctxt . list_style);
	
	// Setup the initial format settings.
	for(uint32_t i = 0; i < 4; i++)
		export_rtf_clear_char_style(ctxt . styles[i]);
	ctxt . style_index = 0;
	ctxt . list_style = 0;
	ctxt . paragraph_index = 0;

	// Now execute the second pass which generates all the paragraph content.
	doexport(kOXTFieldExportParagraphs | kOXTFieldExportRuns | kOXTFieldExportParagraphStyles | kOXTFieldExportCharacterStyles | kOXTFieldExportFlattenStyles | kOXTFieldExportNumbering, p_paragraphs, p_start_index, p_finish_index, export_rtf_emit_paragraphs, &ctxt);

	// Output the final info.
	/* UNCHECKED */ OXTStringAppendFormat(ctxt.m_text, "\n}");

	// Return the buffer.
	if (!OXTStringCopyAndRelease(ctxt.m_text, r_string))
    {
        OXTValueRelease(ctxt . m_text);
        return false;
    }
    
    return true;
}

////////////////////////////////////////////////////////////////////////////////
