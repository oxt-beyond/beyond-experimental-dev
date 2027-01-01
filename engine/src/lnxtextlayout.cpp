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

#include "lnxprefix.h"

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "filedefs.h"

#include "util.h"

#include "dispatch.h"
#include "globals.h"
#include "flst.h"
#include "lnxflst.h"

bool OXTTextLayoutInitialize(void)
{
	return true;
}

void OXTTextLayoutFinalize(void)
{
}

// OXT-Beyond: the characters of a run of Pango's as UTF-16, and for each of its
// bytes which of them it belongs to. Each array has room for as many as there are
// bytes; the number of characters is returned.
//
// Pango's text is not always the one that it was given. Half of a surrogate pair is
// no character: Pango has a byte of 0xff for each of the three that it was given for
// one, and shows U+FFFD for each, so that is what each is here. They were left out of
// the characters, but the clusters counted them, and were written past the end of
// their array.
static uint32_t OXTLinuxMapCharactersOfRun(const uint8_t *p_bytes, uint32_t p_byte_count, unichar_t *r_chars, uint32_t *r_char_map)
{
	uint32_t t_char_count;
	t_char_count = 0;
	for(uint32_t i = 0; i < p_byte_count;)
	{
		// The first byte says how many there are
		uint32_t t_length;
		t_length = p_bytes[i] < 0xc0 || p_bytes[i] >= 0xf8 ? 1 : p_bytes[i] < 0xe0 ? 2 : p_bytes[i] < 0xf0 ? 3 : 4;
		if (t_length > p_byte_count - i)
			t_length = 1;

		uint32_t t_codepoint;
		if (t_length > 1)
			t_codepoint = p_bytes[i] & (0x7f >> t_length);
		else
			t_codepoint = p_bytes[i] < 0x80 ? p_bytes[i] : 0xfffd;

		r_char_map[i] = t_char_count;
		for(uint32_t j = 1; j < t_length; j++)
		{
			t_codepoint = t_codepoint << 6 | (p_bytes[i + j] & 0x3f);
			r_char_map[i + j] = t_char_count;
		}
		i += t_length;

		if (t_codepoint < 0x10000)
			r_chars[t_char_count++] = (unichar_t)t_codepoint;
		else
		{
			r_chars[t_char_count++] = (unichar_t)(0xd800 + ((t_codepoint - 0x10000) >> 10));
			r_chars[t_char_count++] = (unichar_t)(0xdc00 + ((t_codepoint - 0x10000) & 0x3ff));
		}
	}
	return t_char_count;
}

bool OXTLinuxFonts::layouttext(const unichar_t *p_chars, uint32_t p_char_count, const OXTFontStruct& p_font, OXTTextLayoutCallback p_callback, void *p_context)
{
	OXTAutoMallocPointer<char> t_utf8;
	if (!OXTCStringFromUnicodeSubstring(p_chars, p_char_count, &t_utf8))
		return false;
	
	pango_layout_set_text(m_layout, *t_utf8, -1);

	pango_layout_set_font_description(m_layout, (PangoFontDescription *)p_font . fid);

	PangoLayoutIter *t_iter;
	t_iter = pango_layout_get_iter(m_layout);

	bool t_success;
	double t_running_x;
	t_running_x = 0.0;
	t_success = true;
	while(t_success)
	{
		PangoLayoutRun *t_run;
		t_run = pango_layout_iter_get_run(t_iter);
		if (t_run == nil)
			break;

		OXTAutoArray<OXTTextLayoutGlyph> t_glyphs;
		if (!t_glyphs . New(t_run -> glyphs -> num_glyphs))
			t_success = false;
        
		PangoFcFont *t_font;
		t_font = PANGO_FC_FONT(t_run -> item -> analysis . font);
		if (t_success)
			for(int i = 0; i < t_run -> glyphs -> num_glyphs; i++)
			{
				t_glyphs[i] . index = t_run -> glyphs -> glyphs[i] . glyph;
				t_glyphs[i] . x = t_running_x + (double)t_run -> glyphs -> glyphs[i] . geometry . x_offset / PANGO_SCALE;
				t_glyphs[i] . y = (double)t_run -> glyphs -> glyphs[i] . geometry . y_offset / PANGO_SCALE;
				t_running_x += (double)t_run -> glyphs -> glyphs[i] . geometry . width / PANGO_SCALE;
			}
        
		// We must now compute the cluster information. Pango gives this to us
		// as an array of byte offsets into the UTF-8 string for each glyph.
		// So first, we create a map from UTF-8 byte to UTF-16 char, then use this
		// to build the cluster array.
		OXTAutoArray<uint32_t> t_char_map;
		OXTAutoArray<uint16_t> t_clusters;
		OXTAutoArray<unichar_t> t_chars;
		if (t_success)
			t_success =
				t_char_map . New(t_run -> item -> length) &&
				t_clusters . New(t_run -> item -> length) &&
				t_chars . New(t_run -> item -> length);
		
		if (t_success)
		{
			uint32_t t_char_count;
			t_char_count = OXTLinuxMapCharactersOfRun((const uint8_t *)pango_layout_get_text(m_layout) + t_run -> item -> offset,
													 t_run -> item -> length, t_chars . Ptr(), t_char_map . Ptr());
			
			// Now we have the byte -> char mapping we can compute the clusters.
			for(uint32_t i = 0; i < t_char_count; i++)
				t_clusters[i] = 65535;
			for(int i = 0; i < t_run -> glyphs -> num_glyphs; i++)
			{
				uint32_t t_byte_offset;
				t_byte_offset = t_run -> glyphs -> log_clusters[i];
				t_clusters[t_char_map[t_byte_offset]] = OXTMin(t_clusters[t_char_map[t_byte_offset]], i);
			}
			for(uint32_t i = 1; i < t_char_count; i++)
				if (t_clusters[i] == 65535)
					t_clusters[i] = t_clusters[i - 1];

			// Now emit the span
			OXTTextLayoutSpan t_span;
			t_span . chars = t_chars . Ptr();
			t_span . clusters = t_clusters . Ptr();
			t_span . char_count = t_char_count;
			t_span . glyphs = t_glyphs . Ptr();
			t_span . glyph_count = t_run -> glyphs -> num_glyphs;
			t_span . font = t_font;
			p_callback(p_context, &t_span);
		}

        if (t_success)
        {
            if (!pango_layout_iter_next_run(t_iter))
                break;
        }
	}
	
	pango_layout_iter_free(t_iter);

	return t_success;
}

bool OXTTextLayout(const unichar_t *p_chars, uint32_t p_char_count, OXTFontStruct *p_font, bool p_right_to_left, OXTTextLayoutCallback p_callback, void *p_context)
{
	OXTSystemFonts *t_fonts;
	t_fonts = OXTdispatcher -> getfontlist() -> getsystem();
	return t_fonts != nil &&
		static_cast<OXTLinuxFonts *>(t_fonts) -> layouttext(p_chars, p_char_count, *p_font, p_callback, p_context);
}
