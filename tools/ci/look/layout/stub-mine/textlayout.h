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

#ifndef __MC_TEXT_LAYOUT__
#define __MC_TEXT_LAYOUT__

////////////////////////////////////////////////////////////////////////////////

struct MCTextLayoutGlyph
{
	uint32_t index;
	double x, y;
};

struct MCTextLayoutSpan
{
	// The char array holds the sequence of characters that this span represents
	const unichar_t *chars;
	// The clusters array is the mapping from character to glyph. It is indexed
	// by character index, and each entry contains the index of the first glyph
	// in the cluster to which the character is part. e.g.
	//   Chars:    | c1u1 | c2u1 | c3u1 c3u2 c3u3 | c4u1 c4u2 |
	//   Glyphs:   | c1g1 | c2g1 c2g2 c2g3 | c3g1 | c4g1 c4g2 c4g3 |
	//   Clusters: | 0 | 1 | 4 4 4 | 5 5 |
	//
	const uint16_t *clusters;
	// The number of characters in the span
	uint32_t char_count;

	// The glyphs array contains the sequence of glyphs this span encodes.
	const MCTextLayoutGlyph *glyphs;
	// The number of glyphs in the glyph array
	uint32_t glyph_count;

	// A system-dependent pointer to the font. This is an HFONT on Windows,
	// a ATSUFontId on Mac, PangoFcFont on Linux and a CTFontRef on iOS.
	void *font;
};

bool MCTextLayoutInitialize(void);
void MCTextLayoutFinalize(void);

typedef bool (*MCTextLayoutCallback)(void *context, const MCTextLayoutSpan *span);
// OXT-Beyond: right_to_left is the direction that the text as a whole goes in,
// which is that of a space, a bracket or a number at either end of it. Windows
// has to be told. (Pango and CoreText find it out from the text.)
bool MCTextLayout(const unichar_t *chars, uint32_t char_count, MCFontStruct *p_font, bool right_to_left, MCTextLayoutCallback callback, void *context);

// OXT-Beyond: makes the clusters of a span go from one end of its glyphs to the
// other, with none left out: up from 0 when the text's first glyph is the first
// one, down to 0 when it is the last one (right to left). What draws a text
// with its characters (cairo, for a PDF) takes no others. Characters whose
// glyphs are mixed up become one cluster. Clusters that go so already stay as
// they are.
void MCTextLayoutSortClusters(uint16_t *x_clusters, uint32_t p_char_count);

////////////////////////////////////////////////////////////////////////////////

#endif
