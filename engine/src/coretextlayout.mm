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

#include "unicode.h"
#include "textlayout.h"

#include <Foundation/Foundation.h>

#if defined(_MACOSX) && MAC_OS_X_VERSION_MAX_ALLOWED <= MAC_OS_X_VERSION_10_6
#include <ApplicationServices/ApplicationServices.h>
#else
#include <CoreText/CoreText.h>
#endif

struct OXTTextLayoutFont
{
	OXTTextLayoutFont *next;
	NSString *name;
	CGFloat size;
	CTFontRef handle;
};

static OXTTextLayoutFont *s_fonts = nil;

bool OXTTextLayoutInitialize(void)
{
	return true;
}

void OXTTextLayoutFinalize(void)
{
	while(s_fonts != nil)
	{
		OXTTextLayoutFont *t_font;
		t_font = s_fonts;
		s_fonts = s_fonts -> next;
		
		[t_font -> name release];
		CFRelease(t_font -> handle);
		delete t_font;
	}
}

CTFontRef ctfont_from_fontstruct(OXTFontStruct *p_font_struct)
{
    // MM-2014-06-04: [[ CoreText ]] Fonts are now already coretext font refs. No extra work needed here anymore.
    return (CTFontRef)CFRetain((CTFontRef) p_font_struct -> fid);
}

static CTFontRef ctfont_from_ctfont(CTFontRef p_ct_font)
{
	NSString *t_ct_font_name;
	CGFloat t_ct_font_size;
	t_ct_font_name = (NSString *)CTFontCopyPostScriptName(p_ct_font);
	t_ct_font_size = CTFontGetSize(p_ct_font);
	
	CTFontRef t_handle;
	t_handle = nil;
	for(OXTTextLayoutFont *t_font = s_fonts; t_font != nil && t_handle == nil; t_font = t_font -> next)
	{
		NSString *t_font_name;
		float t_font_size;
		t_font_name = (NSString *)CTFontCopyPostScriptName(t_font -> handle);
		t_font_size = CTFontGetSize(t_font -> handle);
		if ([t_font_name isEqualToString: t_ct_font_name] && t_font_size == t_ct_font_size)
			t_handle = t_font -> handle;
		[t_font_name release];
	}
	
	if (t_handle == nil)
	{
		OXTTextLayoutFont *t_font;
		t_font = new OXTTextLayoutFont;
		t_font -> next = s_fonts;
		t_font -> name = [t_ct_font_name retain];
		t_font -> size = t_ct_font_size;
		t_font -> handle = p_ct_font;
		CFRetain(p_ct_font);
		s_fonts = t_font;
		
		t_handle = p_ct_font;
	}
	
	[t_ct_font_name release];
	
	return t_handle;
}

bool OXTTextLayout(const unichar_t *p_chars, uint32_t p_char_count, OXTFontStruct *p_font_struct, bool p_right_to_left, OXTTextLayoutCallback p_callback, void *p_context)
{
	bool t_success;
	t_success = true;
	
	// Make the font
	
	CTFontRef t_font;
	t_font = nil;
	if (t_success)
	{
		t_font = ctfont_from_fontstruct(p_font_struct);
		if (t_font == nil)
			t_success = false;
	}
	
	// Build the typesetter
	CTTypesetterRef t_typesetter;
	t_typesetter = nil;
	if (t_success)
	{
		NSString *t_string;
		t_string = [[NSString alloc] initWithCharacters: (unichar_t *)p_chars length: p_char_count];
		
		NSDictionary *t_attributes;
		t_attributes = [[NSDictionary alloc] initWithObjectsAndKeys: (id)t_font, kCTFontAttributeName, nil];
		
		NSAttributedString *t_text;
		t_text = [[NSAttributedString alloc] initWithString: t_string attributes: t_attributes];
		[t_string release];
		[t_attributes release];
        
		t_typesetter = CTTypesetterCreateWithAttributedString((CFAttributedStringRef)t_text);
		[t_text release];
		if (t_typesetter == nil)
			t_success = false;
	}
	
	CTLineRef t_line;
	t_line = nil;
	if (t_success)
	{
		t_line = CTTypesetterCreateLine(t_typesetter, CFRangeMake(0, 0));
		if (t_line == nil)
			t_success = false;
	}
	
	if (t_success)
	{
		NSArray *t_runs;
		t_runs = (NSArray *)CTLineGetGlyphRuns(t_line);

		// OXT-Beyond: which characters have a glyph. One that has none goes with
		// the character before it, wherever that is: the second half of a
		// surrogate pair and of a flag, the letters of a ligature behind its
		// first. (At the end of a run they were not in the text of the PDF.)
		OXTAutoPointer<bool[]> t_has_glyph(new (nothrow) bool[p_char_count + 1]());
		if (!t_has_glyph)
			t_success = OXTErrorThrowOutOfMemory();
		for(id t_run_id in t_runs)
		{
			if (!t_success)
				break;
			
			CTRunRef t_run;
			t_run = (CTRunRef)t_run_id;
			for(CFIndex i = 0; i < CTRunGetGlyphCount(t_run); i++)
			{
				CFIndex t_index;
				CTRunGetStringIndices(t_run, CFRangeMake(i, 1), &t_index);
				t_has_glyph[t_index] = true;
			}
		}

		for(id t_run_id in t_runs)
		{
			if (!t_success)
				break;
			
			CTRunRef t_run;
			t_run = (CTRunRef)t_run_id;
			
			CFIndex t_glyph_count;
			t_glyph_count = CTRunGetGlyphCount(t_run);
			if (t_glyph_count <= 0)
				continue;
			
			OXTAutoPointer<CGGlyph[]> t_glyphs(new (nothrow) CGGlyph[t_glyph_count]);
			OXTAutoPointer<CGPoint[]> t_positions(new (nothrow) CGPoint[t_glyph_count]);
			OXTAutoPointer<CFIndex[]> t_indices(new (nothrow) CFIndex[t_glyph_count]);
			if (!t_glyphs || !t_positions || !t_indices)
			{
				t_success = OXTErrorThrowOutOfMemory();
				break;
			}
			CTRunGetGlyphs(t_run, CFRangeMake(0, t_glyph_count), *t_glyphs);
			CTRunGetPositions(t_run, CFRangeMake(0, t_glyph_count), *t_positions);
			CTRunGetStringIndices(t_run, CFRangeMake(0, t_glyph_count), *t_indices);
			
			// Work out the string range of the run - the value returned by
			// CTRunGetCharRange() can't be trusted as it considers a line
			// 'as a whole' rather than individual runs. (This can happen with
			// abugida scripts where you get several runs for one cluster due
			// to font fallback).
			CFIndex t_min_char_range = p_char_count;
			CFIndex t_max_char_range = 0;
			for(CFIndex i = 0; i < t_glyph_count; i++)
			{
				t_min_char_range = OXTMin(t_min_char_range, t_indices[i]);
				t_max_char_range = OXTMax(t_max_char_range, t_indices[i] + 1);
			}
			while(t_max_char_range < (CFIndex)p_char_count && !t_has_glyph[t_max_char_range])
				t_max_char_range++;
			CFRange t_char_range = CFRangeMake(t_min_char_range,
											   t_max_char_range - t_min_char_range);

			OXTAutoPointer<OXTTextLayoutGlyph[]> t_layout_glyphs(new (nothrow) OXTTextLayoutGlyph[t_glyph_count]);
			OXTAutoPointer<uint16_t[]> t_clusters(new (nothrow) uint16_t[t_char_range . length]);
			if (!t_layout_glyphs || !t_clusters)
			{
				t_success = OXTErrorThrowOutOfMemory();
				break;
			}
			for(uint32_t i = 0; i < t_glyph_count; i++)
			{
				t_layout_glyphs[i] . index = t_glyphs[i];
				t_layout_glyphs[i] . x = t_positions[i] . x;
				// OXT-Beyond: CoreText's places go up, and a page's go down. (A mark
				// stood as far below its place as it should have been above it.)
				t_layout_glyphs[i] . y = -t_positions[i] . y;
			}
			
			// Compute the clusters.
			//
			// OXT-Beyond: the cluster of a character is the first of its glyphs, as
			// they are seen. (It was the last, so that the others had none.)
			for(CFIndex i = 0; i < t_char_range . length; i++)
				t_clusters[i] = 65535;
			for(CFIndex i = 0; i < t_glyph_count; i++)
			{
				uint16_t& t_cluster = t_clusters[t_indices[i] - t_char_range . location];
				t_cluster = (uint16_t)OXTMin(i, (CFIndex)t_cluster);
			}
			
			for(uint32_t i = 1; i < t_char_range . length; i++)
			{
				// If a cluster has 0xffff as its value it means it was never set and must be
				// part of a surrogate (or an out of order cluster), so we just set it to the
				// previous char.
				if (t_clusters[i] == 0xffff)
					t_clusters[i] = t_clusters[i - 1];
			}
			
			// OXT-Beyond: glyphs that are in another order than their characters, as
			// a vowel of Devanagari that is written before the letter it follows,
			// are of one cluster with them. cairo takes only clusters that go up, or
			// down where the text goes from right to left, and printed nothing.
			if ((CTRunGetStatus(t_run) & kCTRunStatusRightToLeft) == 0)
			{
				for(CFIndex i = t_char_range . length - 1; i > 0; i--)
					t_clusters[i - 1] = OXTMin(t_clusters[i - 1], t_clusters[i]);
			}
			else
			{
				for(CFIndex i = 1; i < t_char_range . length; i++)
					t_clusters[i] = OXTMin(t_clusters[i], t_clusters[i - 1]);
			}
			
			OXTTextLayoutSpan t_span;
			t_span . chars = p_chars + t_char_range . location;
			t_span . clusters = *t_clusters;
			t_span . char_count = (uint32_t)t_char_range . length;
			t_span . glyphs = *t_layout_glyphs;
			t_span . glyph_count = (uint32_t)t_glyph_count;
			t_span . font = (void *)ctfont_from_ctfont((CTFontRef)CFDictionaryGetValue(CTRunGetAttributes(t_run), kCTFontAttributeName));
			p_callback(p_context, &t_span);
		}
	}
	
	if (t_line != nil)
		CFRelease(t_line);
	if (t_typesetter != nil)
		CFRelease(t_typesetter);
	if (t_font != nil)
		CFRelease(t_font);
	
	return t_success;
}


