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

// The text of a drawing, for a printer that the engine drives itself: each piece of
// it as glyphs with their places, and as the UTF-8 that they stand for.

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "customprinter-context.h"

#include "textlayout.h"
#include "font.h"

////////////////////////////////////////////////////////////////////////////////

struct dotextmark_callback_state
{
	OXTCustomPrintingDevice *device;
	OXTCustomPrinterPaint paint;
	OXTCustomPrinterTransform transform;
	OXTCustomPrinterRectangle clip;
	double font_size;

	// Whether there was no memory for a part of the text. (Not every layout looks at what the
	// callback returns.)
	bool is_out_of_memory;
};

// OXT-Beyond: cairo prints nothing at all of a document in which a text has
// half of a surrogate pair or a noncharacter (U+FFFF, say). The text of a PDF
// is there to be copied and searched, and says U+FFFD in such a place, the
// "replacement character"; what is drawn is the glyphs. Both halves of a pair
// become one each, so that every character keeps its place in the text.
static void dotextmark_replace_invalid(unichar_t *x_chars, uint32_t p_count)
{
	for(uint32_t i = 0; i < p_count; i++)
	{
		uint32_t t_codepoint, t_length;
		t_codepoint = x_chars[i];
		t_length = 1;
		if (i + 1 < p_count && t_codepoint >= 0xD800 && t_codepoint < 0xDC00 &&
			x_chars[i + 1] >= 0xDC00 && x_chars[i + 1] < 0xE000)
		{
			t_codepoint = 0x10000 + ((t_codepoint - 0xD800) << 10) + (x_chars[i + 1] - 0xDC00);
			t_length = 2;
		}

		if ((t_codepoint >= 0xD800 && t_codepoint < 0xE000) ||
			(t_codepoint >= 0xFDD0 && t_codepoint < 0xFDF0) ||
			(t_codepoint & 0xFFFE) == 0xFFFE)
			for(uint32_t j = 0; j < t_length; j++)
				x_chars[i + j] = 0xFFFD;

		i += t_length - 1;
	}
}

// OXT-Beyond: a layout can give a glyph in front of that of the character
// before (some vowels of Hindi are drawn in front of the consonant that they
// are written behind), or more than one for the first character of a text, and
// cairo prints nothing at all of a document with such clusters.
void OXTTextLayoutSortClusters(uint16_t *x_clusters, uint32_t p_char_count)
{
	if (p_char_count == 0)
		return;

	// A cluster starts no later than any of those that have to come behind it
	if (x_clusters[p_char_count - 1] >= x_clusters[0])
	{
		for(uint32_t i = p_char_count - 1; i > 0; i--)
			x_clusters[i - 1] = OXTMin(x_clusters[i - 1], x_clusters[i]);
		for(uint32_t i = p_char_count; i > 0; i--)
			if (x_clusters[i - 1] == x_clusters[0])
				x_clusters[i - 1] = 0;
	}
	else
	{
		for(uint32_t i = 1; i < p_char_count; i++)
			x_clusters[i] = OXTMin(x_clusters[i], x_clusters[i - 1]);
		for(uint32_t i = 0; i < p_char_count; i++)
			if (x_clusters[i] == x_clusters[p_char_count - 1])
				x_clusters[i] = 0;
	}
}

static bool dotextmark_callback(void *p_context, const OXTTextLayoutSpan *p_span)
{
	dotextmark_callback_state *context;
	context = (dotextmark_callback_state *)p_context;
	
	OXTAutoArray<unichar_t> t_chars;
	OXTAutoArray<uint16_t> t_char_clusters;
	if (!t_chars . New(p_span -> char_count) || !t_char_clusters . New(p_span -> char_count))
	{
		context -> is_out_of_memory = true;
		return false;
	}
	OXTMemoryCopy(t_chars . Ptr(), p_span -> chars, p_span -> char_count * sizeof(unichar_t));
	OXTMemoryCopy(t_char_clusters . Ptr(), p_span -> clusters, p_span -> char_count * sizeof(uint16_t));
	dotextmark_replace_invalid(t_chars . Ptr(), p_span -> char_count);
	OXTTextLayoutSortClusters(t_char_clusters . Ptr(), p_span -> char_count);

	OXTAutoStringRef t_string;
    // SN-2014-06-17 [[ Bug 12595 ]] Not properly causing the bug, but it never hurts to get to use the right encoding
	OXTAutoMallocPointer<byte_t> t_utf8;
	uindex_t t_byte_count;
	if (!OXTStringCreateWithBytes((byte_t*)t_chars . Ptr(), p_span->char_count * 2, kOXTStringEncodingUTF16, false, &t_string) ||
		!OXTStringConvertToBytes(*t_string, kOXTStringEncodingUTF8, false, &t_utf8, t_byte_count))
	{
		context -> is_out_of_memory = true;
		return false;
	}
	const byte_t *t_bytes;
	t_bytes = *t_utf8;
	
	// Allocate a cluster index for every UTF-8 byte
	OXTAutoArray<uint32_t> t_clusters;
	if (!t_clusters . New(t_byte_count))
	{
		context -> is_out_of_memory = true;
		return false;
	}
	
	// Now loop through and build up the cluster array. Notice we keep track of
	// UTF-16 codepoint index by taking note of leading UTF-8 bytes.
	uint32_t t_char_index, t_next_char_index;
	t_char_index = t_next_char_index = 0;
	for(uint32_t i = 0; i < t_byte_count; i++)
	{
		if ((t_bytes[i] & 0x80) == 0)
		{
			// This is a single byte char - so it comes from a single UTF-16 code point
			t_char_index = t_next_char_index;
			t_next_char_index += 1;
		}
		else if ((t_bytes[i] & 0xC0) == 0xC0)
		{
			t_char_index = t_next_char_index;
			
			if ((t_bytes[i] & 0xf0) != 0xf0)
			{
				// This is a 2 or 3 byte char - so it comes from a single UTF-16 code point
				t_next_char_index += 1;
			}
			else
			{
				// This is a 4 byte char - so it must come from a surrogate pair, i.e. 2 UTF-16 code points
				t_next_char_index += 2;
			}
		}
		
		t_clusters[i] = t_char_clusters[t_char_index];
	}
	
	double t_font_size;
	void *t_font_handle;
#if defined(_WINDOWS_DESKTOP)
	// MW-2013-11-07: [[ Bug 10508 ]] Pass the font size into computefontsize so it can
	//   be scaled (layout uses 256px fonts).
	extern int32_t OXTCustomPrinterComputeFontSize(double size, void *font);
	t_font_size = OXTCustomPrinterComputeFontSize(context -> font_size, p_span -> font);
	t_font_handle = p_span -> font;
#elif defined(_MAC_DESKTOP)
	t_font_size = context -> font_size;
	t_font_handle = p_span -> font;
#elif defined(_LINUX_DESKTOP)
	t_font_size = context -> font_size;
	t_font_handle = p_span -> font;
#elif defined(ANDROID)
	t_font_size = context->font_size;
	t_font_handle = p_span->font;
#else
    // Neither servers nor Android have an implementation
	t_font_size = 0;
	t_font_handle = NULL;
#endif

	OXTCustomPrinterFont t_font;
	t_font . size = t_font_size;
	t_font . handle = t_font_handle;

	return context -> device -> DrawText((const OXTCustomPrinterGlyph *)p_span -> glyphs, p_span -> glyph_count, (const char *)t_bytes, t_byte_count, t_clusters . Ptr(), t_font, context -> paint, context -> transform, context -> clip);
}

void OXTCustomMetaContext::dotextmark(OXTMark *p_mark)
{
    OXTFontStruct *f = OXTFontGetFontStruct(p_mark -> text . font);
    
	OXTAutoStringRef t_text_str;
	bool t_success;
	if (p_mark -> text . unicode_override)
		t_success = OXTStringCreateWithChars((const unichar_t*)p_mark -> text . data, p_mark -> text . length, &t_text_str);
	else
		t_success = OXTStringCreateWithNativeChars((const char_t*)p_mark -> text . data, p_mark -> text . length, &t_text_str);

	if (!t_success)
	{
		m_execute_error = true;
		return;
	}

	// OXT-Beyond: the colour behind the text, if it has one, as the screen draws it
	// (OXTGraphicsContext::drawtext_substring)
	if (p_mark -> text . background != nil)
	{
		int32_t t_width, t_ascent;
		t_width = (int32_t)ceilf(OXTFontMeasureText(p_mark -> text . font, *t_text_str, OXTGAffineTransformMakeIdentity()));
		t_ascent = OXTFontGetAscent(p_mark -> text . font);

		dofillbehind(p_mark, OXTU_make_rect(p_mark -> text . position . x, p_mark -> text . position . y - t_ascent,
				t_width, t_ascent + OXTFontGetDescent(p_mark -> text . font)), p_mark -> text . background);
	}

	OXTAutoMallocPointer<unichar_t> t_chars;
	uindex_t t_char_count = 0;
	if (!OXTStringConvertToUnicode(*t_text_str, &t_chars, t_char_count))
	{
		m_execute_error = true;
		return;
	}
	
	dotextmark_callback_state t_state;
	t_state . device = m_device;
	t_state . is_out_of_memory = false;

	t_state . paint . type = kOXTCustomPrinterPaintSolid;
	t_state . paint . solid . red = p_mark -> fill -> colour . red / 65535.0;
	t_state . paint . solid . green = p_mark -> fill -> colour . green / 65535.0;
	t_state . paint . solid . blue = p_mark -> fill -> colour . blue / 65535.0;

	t_state . transform . scale_x = m_scale_x;
	t_state . transform . scale_y = m_scale_y;
	t_state . transform . skew_x = 0;
	t_state . transform . skew_y = 0;
	t_state . transform . translate_x = m_translate_x + m_scale_x * p_mark -> text . position . x;
	t_state . transform . translate_y = m_translate_y + m_scale_y * p_mark -> text . position . y;

	t_state . font_size = f -> size;

	compute_clip(p_mark -> clip, t_state . clip);

	if (!OXTTextLayout(*t_chars, t_char_count, f, p_mark -> text . right_to_left, dotextmark_callback, &t_state) ||
		t_state . is_out_of_memory)
		m_execute_error = true;
}
