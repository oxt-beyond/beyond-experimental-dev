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

#include "textlayout.h"

#include <SkTypeface_FreeType.h>

#include "graphics.h"
#include "graphics_util.h"

////////////////////////////////////////////////////////////////////////////////

bool OXTTextLayoutInitialize(void)
{
	return true;
}

void OXTTextLayoutFinalize(void)
{
}

////////////////////////////////////////////////////////////////////////////////

bool make_textlayout_glyphs(const OXTGGlyphInfo *p_glyph_infos, uindex_t p_glyph_count, OXTGPoint &x_location, OXTTextLayoutGlyph *&r_glyphs)
{
	OXTTextLayoutGlyph *t_glyphs;
	if (!OXTMemoryNewArray(p_glyph_count, t_glyphs))
		return false;
	
	for (uindex_t i = 0; i < p_glyph_count; i++)
	{
		t_glyphs[i].index = p_glyph_infos[i].codepoint;
		t_glyphs[i].x = x_location.x + p_glyph_infos[i].x_offset;
		t_glyphs[i].y = x_location.y + p_glyph_infos[i].y_offset;
		
		x_location.x += p_glyph_infos[i].x_advance;
		x_location.y += p_glyph_infos[i].y_advance;
	}
	
	r_glyphs = t_glyphs;
	return true;
}

bool make_textlayout_clusters(const OXTGGlyphInfo *p_glyph_infos, uindex_t p_glyph_count, uindex_t p_char_count, uint16_t *&r_clusters)
{
	uint16_t *t_clusters;
	if (!OXTMemoryNewArray(p_char_count, t_clusters))
		return false;

	// OXT-Beyond: each character has the number of the first glyph of its cluster. The clusters of a text from
	//   right to left go down from the last glyph to the first one, and this only knew those that go up.
	for (uindex_t i = 0; i < p_char_count; i++)
		t_clusters[i] = UINT16_MAX;

	for (uindex_t i = p_glyph_count; i > 0; i--)
		if (p_glyph_infos[i - 1] . cluster < p_char_count)
			t_clusters[p_glyph_infos[i - 1] . cluster] = i - 1;

	// A character that no cluster starts at is in that of the character before
	for (uindex_t i = 0; i < p_char_count; i++)
		if (t_clusters[i] == UINT16_MAX)
			t_clusters[i] = i > 0 ? t_clusters[i - 1] : 0;

	r_clusters = t_clusters;
	return true;
}

//////////

struct _layout_context_t
{
	OXTTextLayoutCallback callback;
	void *context;
	OXTGPoint location;
	bool success;
};

static bool _layout_callback(void *p_context, const OXTGFont &p_font, const OXTGGlyphInfo *p_glyphs, uindex_t p_glyph_count, const unichar_t *p_chars, uindex_t p_char_count)
{
	_layout_context_t *self;
	self = (_layout_context_t*)p_context;

	bool t_success;
	t_success = true;
	bool t_continue;
	t_continue = true;

	OXTAutoMallocPointer<OXTTextLayoutGlyph> t_glyphs;
	if (t_success)
		t_success = make_textlayout_glyphs(p_glyphs, p_glyph_count, self->location, &t_glyphs);
	
	OXTAutoMallocPointer<uint16_t> t_clusters;
	if (t_success)
		t_success = make_textlayout_clusters(p_glyphs, p_glyph_count, p_char_count, &t_clusters);
	
	if (t_success)
	{
		// Android-specific - get freetype font face
		FT_Face t_face;
		t_face = SkTypeface_GetFTFace((SkTypeface*)p_font.fid);

		OXTTextLayoutSpan t_span;
		t_span.chars = p_chars;
		t_span.char_count = p_char_count;
		t_span.clusters = *t_clusters;
		t_span.glyphs = *t_glyphs;
		t_span.glyph_count = p_glyph_count;
		t_span.font = t_face;
		
		t_continue = self->callback(self->context, &t_span);

		FT_Done_Face(t_face);
	}
	
	self->success = t_success;

	return t_success && t_continue;
}

bool OXTTextLayout(const unichar_t *p_chars, uint32_t p_char_count, OXTFontStruct *p_font, bool p_right_to_left, OXTTextLayoutCallback p_callback, void *p_context)
{
	_layout_context_t t_context;
	t_context.callback = p_callback;
	t_context.context = p_context;
	t_context.location = OXTGPointMake(0.0, 0.0);
	t_context.success = true;

	// OXT-Beyond: HarfBuzz lays a text out in the one direction that it is told, and was always told from left to
	//   right, so that Hebrew and Arabic letters were back to front in a PDF. Each part of the text that goes one
	//   way is laid out on its own, as OXTFontDrawTextSubstring draws it on the screen.
	OXTAutoStringRef t_text;
	OXTAutoArray<OXTBidiRun> t_runs;
	bool t_success;
	t_success = OXTStringCreateWithChars(p_chars, p_char_count, &t_text) &&
		OXTBidiGetVisualRuns(*t_text, p_right_to_left ? kOXTTextDirectionRTL : kOXTTextDirectionLTR, t_runs.PtrRef(), t_runs.SizeRef());

	for (uindex_t i = 0; t_success && t_context.success && i < t_runs.Size(); i++)
		t_success = OXTGFontLayoutText(OXTFontStructToOXTGFont(p_font), p_chars + t_runs[i].range.offset, t_runs[i].range.length, (t_runs[i].level & 1) != 0, _layout_callback, &t_context);

	return t_success && t_context.success;
}

////////////////////////////////////////////////////////////////////////////////
