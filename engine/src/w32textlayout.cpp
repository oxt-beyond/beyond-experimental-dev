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
   Tom Perry (2026); its Git history and CHANGELOG.md say what changed. */

////////////////////////////////////////////////////////////////////////////////
//
//  Description:
//    This file contains the implementation of OXTTextLayout for Windows. This
//    is intended to be an emulation of GDI TextOut calls for arbitrary Unicode
//    strings that produces runs of glyphs in specific fonts, rather than
//    graphics output.
//
//    The implementation is quite complex as it has to take into account font
//    fallback as well as linking. The general process the implementation
//    follows is thus:
//        1) Use ScriptItemize to generate individual runs of text using
//           consistent 'script engine' and direction.
//        2) Pass each item through ScriptStringAnalyse into a metafile and
//           parse the metafile to work out what fonts to use for ranges of
//           characters (there's no other way to get at this info as fallback
//           is hard-coded into the ScriptString APIs!).
//        3) If a run found in this manner uses a font which is 'linked' to
//           others, break it into clusters using ScriptBreak and attempt to
//           shape with each linked font in order. This results in one or
//           more additional runs.
//        4) For each run with specific font, use ScriptShape to generate glyph
//           indices and then pass these through to ScriptPlace.
//        5) Build a 'span' for each shaped and placed run, ensuring the glyph
//           order is visual rather than logical.
//        6) Use ScriptLayout to re-order all the runs.
//
//    These steps correspond loosely to the functions:
//      1) (first half of) OXTTextLayout
//      2) OXTTextLayoutStyleItem
//      3) OXTTextLayoutLinkItem
//      4) OXTTextLayoutShapeItem 
//      5) OXTTextLayoutPlaceItem
//      6) (last half of) OXTTextLayout
//
//    Here, the use of a metafile at step (2) allows direct use of the hard-coded
//    font fallback mechanism used by Uniscribe.
//
//    The font-linking process mentioned in (3) uses the keys that are set in
//    the registry to effectively build 'super fonts' incorporating glyphs from
//    many fonts into one.
//
////////////////////////////////////////////////////////////////////////////////

#include "prefix.h"
#include <usp10.h>

#include "globdefs.h"
#include "textlayout.h"

////////////////////////////////////////////////////////////////////////////////

// The linked font structures are built in OXTTextLayoutInitialize and taken
// from the appropriate registry key.

struct OXTTextLayoutLinkedFontEntry
{
	WCHAR *face;
	uint32_t u, v;
};

struct OXTTextLayoutLinkedFont
{
	OXTTextLayoutLinkedFont *next;
	WCHAR *name;
	OXTTextLayoutLinkedFontEntry *entries;
	uint32_t entry_count;
};

// Allocated font structures are cached in between calls to Initialize/
// Finalize to speed up processing and also to allow sequential spans of
// equal font to be elided.

struct OXTTextLayoutFont
{
	OXTTextLayoutFont *next;
	OXTTextLayoutLinkedFont *linking;
	LOGFONTW info;
	HFONT handle;
	SCRIPT_CACHE cache;
	uint16_t default_glyph;
};

// The text layout runs are generated after glyph placement and represent
// a single contiguous sequence of glyphs/chars in a single font.

struct OXTTextLayoutRun
{
	unichar_t *chars;
	uint16_t *clusters;
	uint32_t char_count;

	uint16_t *glyphs;
	int *advances;
	GOFFSET *goffsets;
	uint32_t glyph_count;

	uint8_t embedding_level;

	OXTTextLayoutFont *font;
};

// The layout state contains various info that is used across all the layout
// methods.

struct OXTTextLayoutState
{
	HDC dc;
	OXTTextLayoutFont *primary_font;
	OXTTextLayoutRun *runs;
	uint32_t run_count;
	uint32_t run_limit;

	OXTTextLayoutState(void)
		: dc(nil), primary_font(nil), runs(nil), run_count(0), run_limit(0)
	{
	}

	OXTTextLayoutState(const OXTTextLayoutState&) = delete;
	OXTTextLayoutState& operator = (const OXTTextLayoutState&) = delete;

	// The runs own what was made for them
	~OXTTextLayoutState(void)
	{
		for(uint32_t i = 0; i < run_count; i++)
		{
			OXTMemoryDeallocate(runs[i] . chars);
			OXTMemoryDeallocate(runs[i] . clusters);
			OXTMemoryDeallocate(runs[i] . glyphs);
			OXTMemoryDeallocate(runs[i] . advances);
			OXTMemoryDeallocate(runs[i] . goffsets);
		}
		OXTMemoryDeleteArray(runs);
	}
};

////////////////////////////////////////////////////////////////////////////////

template<typename T> inline void OXTSwap(T& a, T& b)
{
	T t;
	t = a;
	a = b;
	b = t;
}

////////////////////////////////////////////////////////////////////////////////

static OXTTextLayoutLinkedFont *s_linked_fonts = nil;
static OXTTextLayoutFont *s_fonts = nil;
static HDC s_layout_dc = nil;

static void OXTTextLayoutFontDestroy(OXTTextLayoutFont *self)
{
	if (self == nil)
		return;
	
	DeleteObject(self -> handle);
	ScriptFreeCache(&self -> cache);
	OXTMemoryDelete(self);
}

static OXTTextLayoutFont *OXTTextLayoutFontFind(const LOGFONTW& p_info)
{
	for(OXTTextLayoutFont *t_font = s_fonts; t_font != nil; t_font = t_font -> next)
		if (OXTMemoryEqual(&p_info, &t_font -> info, sizeof(LOGFONTW)))
			return t_font;

	return nil;
}

// OXT-Beyond: OXTTextLayoutFontFind compares every byte of a LOGFONT, so those
// behind the end of the face's name must always be the same. GetObject leaves
// them as they were, which was whatever the stack held: a font that was there
// already was not found and was made again, and a line of text was printed to a
// PDF in one run at one time and in two at another.
static void OXTTextLayoutSetFace(LOGFONTW& x_info, const WCHAR *p_face)
{
	WCHAR t_face[LF_FACESIZE];
	OXTMemoryClear(t_face, sizeof(t_face));
	for(uint32_t i = 0; i < LF_FACESIZE - 1 && p_face[i] != '\0'; i++)
		t_face[i] = p_face[i];
	OXTMemoryCopy(x_info . lfFaceName, t_face, sizeof(t_face));
}

static bool OXTTextLayoutFontFromHFONT(void *p_font, OXTTextLayoutFont*& r_font)
{
	bool t_success;
	t_success = true;

	// First fetch the HFONT's LOGFONT structure, whose name can have the letters of
	// every alphabet
	LOGFONTW t_logfont;
	if (t_success)
		if (!GetObjectW(p_font, sizeof(LOGFONTW), &t_logfont))
			t_success = false;

	if (t_success)
	{
		t_logfont . lfHeight = -256;
		OXTTextLayoutSetFace(t_logfont, t_logfont . lfFaceName);
	}

	// Now use this to search for an existing layout font
	OXTTextLayoutFont *self;
	self = nil;
	if (t_success)
	{
		self = OXTTextLayoutFontFind(t_logfont);
		if (self != nil)
		{
			r_font = self;
			return true;
		}
	}

	// Otherwise we must go ahead and create a new font
	if (t_success)
		t_success = OXTMemoryNew(self);

	if (t_success)
	{
		self -> handle = CreateFontIndirectW(&t_logfont);
		if (self -> handle == nil)
			t_success = false;
	}

	if (t_success)
	{
		OXTListPushFront(s_fonts, self);
		self -> info = t_logfont;

		// Now see if the font is a linked font
		for(OXTTextLayoutLinkedFont *t_links = s_linked_fonts; t_links != nil; t_links = t_links -> next)
			if (_wcsicmp(t_links -> name, self -> info . lfFaceName) == 0)
			{
				self -> linking = t_links;
				break;
			}

		r_font = self;
	}
	else
		OXTTextLayoutFontDestroy(self);
	
	return t_success;
}

static bool OXTTextLayoutFontWithLink(OXTTextLayoutFont *p_base, OXTTextLayoutLinkedFontEntry *p_link, OXTTextLayoutFont*& r_font)
{
	LOGFONTW t_logfont;
	t_logfont = p_base -> info;
	OXTTextLayoutSetFace(t_logfont, p_link -> face);

	OXTTextLayoutFont *t_font;
	t_font = OXTTextLayoutFontFind(t_logfont);
	if (t_font != nil)
	{
		r_font = t_font;
		return true;
	}
	
	HFONT t_hfont;
	t_hfont = CreateFontIndirectW(&t_logfont);
	if (t_hfont == nil)
		return false;

	bool t_success;
	t_success = OXTTextLayoutFontFromHFONT(t_hfont, t_font);
	
	DeleteObject(t_hfont);

	r_font = t_font;

	return t_success;
}

static void OXTTextLayoutLinkedFontDestroy(OXTTextLayoutLinkedFont *self)
{
	if (self == nil)
		return;

	for(uint32_t i = 0; i < self -> entry_count; i++)
		OXTMemoryDeleteArray(self -> entries[i] . face);
	OXTMemoryDeleteArray(self -> entries);
	OXTMemoryDeleteArray(self -> name);
	OXTMemoryDelete(self);
}

// A copy of the first p_length characters, with a NUL behind them
static bool OXTTextLayoutCopyName(const WCHAR *p_name, size_t p_length, WCHAR*& r_name)
{
	if (!OXTMemoryNewArray(uindex_t(p_length + 1), r_name))
		return false;

	OXTMemoryCopy(r_name, p_name, p_length * sizeof(WCHAR));
	return true;
}

//////////

typedef bool (*OXTRegistryListValuesCallback)(void *context, const WCHAR *name, DWORD p_type, void *value, uint32_t value_length);

static bool OXTRegistryListValues(HKEY p_root, const WCHAR *p_key, OXTRegistryListValuesCallback p_callback, void *p_context)
{
	bool t_success;
	t_success = true;

	// Attempt to open the given key.
	HKEY t_handle;
	t_handle = nil;
	if (t_success)
		if (RegOpenKeyExW(p_root, p_key, 0, KEY_QUERY_VALUE, &t_handle) != ERROR_SUCCESS)
			t_success = false;

	// Next determine the maximum length of the value names.
	DWORD t_max_name_length;
	if (t_success)
		if (RegQueryInfoKeyW(t_handle, nil, nil, nil, nil, nil, nil, nil, &t_max_name_length, nil, nil, nil) != ERROR_SUCCESS)
			t_success = false;

	// Allocate a buffer big enough for the name
	OXTAutoArray<WCHAR> t_name_buffer;
	if (t_success)
		t_success = t_name_buffer . New(t_max_name_length + 1);

	if (t_success)
	{
		DWORD t_index;
		t_index = 0;
		while(t_success)
		{
			DWORD t_name_length, t_value_length;
			t_name_length = t_max_name_length + 1;
			t_value_length = 0;

			LSTATUS t_result;
			if (t_success)
			{
				t_result = RegEnumValueW(t_handle, t_index, t_name_buffer . Ptr(), &t_name_length, nil, nil, nil, &t_value_length);
				if (t_result == ERROR_NO_MORE_ITEMS)
					break;
				if (t_result != ERROR_SUCCESS)
					t_success = false;
			}

			// A text in the registry doesn't have to end with a NUL. The two
			// more that are here, and are 0, end it and a list of texts.
			OXTAutoArray<byte_t> t_value_buffer;
			if (t_success)
				t_success = t_value_buffer . New(t_value_length + 2 * sizeof(WCHAR));

			DWORD t_type;
			if (t_success)
			{
				t_name_length = t_max_name_length + 1;
				if (RegEnumValueW(t_handle, t_index, t_name_buffer . Ptr(), &t_name_length, nil, &t_type, (LPBYTE)t_value_buffer . Ptr(), &t_value_length) != ERROR_SUCCESS)
					t_success = false;
			}

			if (t_success && p_callback != nil)
				p_callback(p_context, t_name_buffer . Ptr(), t_type, t_value_buffer . Ptr(), t_value_length);

			t_index++;
		}
	}

	if (t_handle != nil)
		RegCloseKey(t_handle);

	return t_success;
}

static bool OXTTextLayoutFontLinkCallback(void *p_context, const WCHAR *p_key, DWORD p_type, void *p_value, uint32_t p_value_length)
{
	bool t_success;
	t_success = true;

	// Ignore the empty key
	if (p_key[0] == '\0')
		return true;

	// Ignore a non REG_MULTI_SZ type
	if (p_type != REG_MULTI_SZ)
		return true;

	// Create a new linked font structure
	OXTTextLayoutLinkedFont *t_font;
	t_font = nil;
	if (t_success)
		t_success = OXTMemoryNew(t_font);

	if (t_success)
		t_success = OXTTextLayoutCopyName(p_key, wcslen(p_key), t_font -> name);

	// Attempt to parse the font link string - it should be of type
	// REG_MULTI_SZ and be a list of entries of the form:
	//   file, face, [ scale, scale ]
	if (t_success)
	{
		const WCHAR *t_ptr;
		uint32_t t_len;
		t_ptr = (const WCHAR *)p_value;
		t_len = p_value_length / sizeof(WCHAR);
		while(t_success && t_len > 0)
		{
			const WCHAR *t_end;
			for(t_end = t_ptr; t_len > 0 && *t_end != '\0'; t_end += 1, t_len -= 1)
				;

			// The face is what is between the first comma and the second one, if there is
			// a second one
			const WCHAR *t_face;
			t_face = wcschr(t_ptr, ',');
			if (t_face != nil)
			{
				t_face += 1;
				t_success = OXTMemoryResizeArray(t_font -> entry_count + 1, t_font -> entries, t_font -> entry_count) &&
							OXTTextLayoutCopyName(t_face, wcscspn(t_face, L","), t_font -> entries[t_font -> entry_count - 1] . face);
			}

			// The last text may have no NUL behind it
			t_ptr = t_end + 1;
			if (t_len > 0)
				t_len -= 1;
		}
	}

	if (t_success)
		OXTListPushFront(s_linked_fonts, t_font);
	else
		OXTTextLayoutLinkedFontDestroy(t_font);

	return t_success;
}

bool OXTTextLayoutInitialize(void)
{
	OXTRegistryListValues(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\FontLink\\SystemLink", OXTTextLayoutFontLinkCallback, nil);
	return true;
}

void OXTTextLayoutFinalize(void)
{
	// Release the pooled DC before freeing font handles so nothing is
	// still selected into the DC when the underlying HFONT is deleted.
	if (s_layout_dc != nil)
	{
		DeleteDC(s_layout_dc);
		s_layout_dc = nil;
	}

	while(s_linked_fonts != nil)
		OXTTextLayoutLinkedFontDestroy(OXTListPopFront(s_linked_fonts));

	while(s_fonts != nil)
		OXTTextLayoutFontDestroy(OXTListPopFront(s_fonts));
}

////////////////////////////////////////////////////////////////////////////////

static bool OXTTextLayoutPlaceItem(OXTTextLayoutState& self, SCRIPT_ANALYSIS p_analysis, const unichar_t *p_chars, uint32_t p_char_count, const uint16_t *p_clusters, const uint16_t *p_glyphs, const SCRIPT_VISATTR *p_attrs, uint32_t p_glyph_count, OXTTextLayoutFont *p_font)
{
	bool t_success;
	t_success = true;

	OXTTextLayoutRun *t_run;
	if (self . run_count != 0)
		t_run = &self . runs[self . run_count - 1];
	else
		t_run = nil;

	// We need to append a new run if the font or embedding level has changed.
	if (t_run == nil ||
		t_run -> font != p_font ||
		t_run -> embedding_level != p_analysis . s . uBidiLevel)
	{
		if (self . run_count + 1 > self . run_limit)
			t_success = OXTMemoryResizeArray(self . run_limit + 8, self . runs, self . run_limit);

		if (t_success)
		{
			t_run = &self . runs[self . run_count];
			t_run -> font = p_font;
			t_run -> embedding_level = p_analysis . s . uBidiLevel;
		
			self . run_count += 1;
		}
	}

	// Allocate the cluster, glyph, goffset and advance arrays that we need.
	if (t_success)
		t_success =
			OXTMemoryReallocate(t_run -> chars, (t_run -> char_count + p_char_count) * sizeof(unichar_t), t_run -> chars) &&
			OXTMemoryReallocate(t_run -> clusters, (t_run -> char_count + p_char_count) * sizeof(uint16_t), t_run -> clusters) &&
			OXTMemoryReallocate(t_run -> glyphs, (t_run -> glyph_count + p_glyph_count) * sizeof(uint16_t), t_run -> glyphs) &&
			OXTMemoryReallocate(t_run -> goffsets, (t_run -> glyph_count + p_glyph_count) * sizeof(GOFFSET), t_run -> goffsets) &&
			OXTMemoryReallocate(t_run -> advances, (t_run -> glyph_count + p_glyph_count) * sizeof(int), t_run -> advances);

	// The item's glyphs go behind those the run has already. OXT-Beyond: when
	// things are going Right to Left they go in front of them, as the glyphs
	// are kept in visual order. They went behind them there too: the run's
	// clusters then went down and up again, which cairo refuses, and nothing
	// of the whole document was printed.
	bool t_right_to_left;
	t_right_to_left = (p_analysis . s . uBidiLevel & 1) != 0;

	uint32_t t_glyph_start;
	t_glyph_start = 0;
	if (t_success)
	{
		if (!t_right_to_left)
			t_glyph_start = t_run -> glyph_count;
		else
		{
			OXTMemoryMove(t_run -> glyphs + p_glyph_count, t_run -> glyphs, t_run -> glyph_count * sizeof(uint16_t));
			OXTMemoryMove(t_run -> goffsets + p_glyph_count, t_run -> goffsets, t_run -> glyph_count * sizeof(GOFFSET));
			OXTMemoryMove(t_run -> advances + p_glyph_count, t_run -> advances, t_run -> glyph_count * sizeof(int));
			for(uint32_t i = 0; i < t_run -> char_count; i++)
				t_run -> clusters[i] += p_glyph_count;
		}
	}

	// Run the script placement method
	if (t_success)
	{
		SelectObject(self . dc, p_font -> handle);
		if (ScriptPlace(
				self . dc,
				&p_font -> cache,
				p_glyphs,
				p_glyph_count,
				p_attrs,
				&p_analysis,
				t_run -> advances + t_glyph_start,
				t_run -> goffsets + t_glyph_start,
				nil) != S_OK)
			t_success = false;
	}

	// Fill in the span structure
	if (t_success)
	{
		OXTMemoryCopy(t_run -> chars + t_run -> char_count, p_chars, sizeof(unichar_t) * p_char_count);

		if (!t_right_to_left)
		{
			OXTMemoryCopy(t_run -> glyphs + t_glyph_start, p_glyphs, sizeof(uint16_t) * p_glyph_count);

			// As we might have elided a span, we need to shift all the cluster offsets up by the current
			// glyph count.
			for(uint32_t i = 0; i < p_char_count; i++)
				t_run -> clusters[i + t_run -> char_count] = p_clusters[i] + t_glyph_start;
		}
		else
		{
			// In this case things are going Right to Left, so remap into visual order.

			// OXT-Beyond: a cluster's first glyph is its last one here, the one
			// in front of the next cluster's. The index of its first was turned
			// round instead, which is the same only for clusters of one glyph:
			// a text that ended in a letter with a mark was refused.
			uint32_t t_next_cluster;
			t_next_cluster = p_glyph_count;
			for(uint32_t i = p_char_count; i > 0; i--)
			{
				if (i < p_char_count && p_clusters[i] != p_clusters[i - 1])
					t_next_cluster = p_clusters[i];
				t_run -> clusters[i - 1 + t_run -> char_count] = p_glyph_count - t_next_cluster;
			}

			for(uint32_t i = 0; i < p_glyph_count; i++)
				t_run -> glyphs[i] = p_glyphs[p_glyph_count - i - 1];

			for(uint32_t i = 0; i < p_glyph_count / 2; i++)
			{
				OXTSwap(t_run -> advances[i], t_run -> advances[p_glyph_count - i - 1]);
				OXTSwap(t_run -> goffsets[i], t_run -> goffsets[p_glyph_count - i - 1]);
			}
		}

		t_run -> char_count += p_char_count;
		t_run -> glyph_count += p_glyph_count;
	}

	return t_success;
}

static bool OXTTextLayoutShapeItem(OXTTextLayoutState& self, SCRIPT_ANALYSIS p_analysis, const unichar_t *p_chars, uint32_t p_char_count, OXTTextLayoutFont *p_font, bool* p_try)
{
	bool t_success;
	t_success = true;

	// We do everything in logical order, doing any swizzling of glyphs at the
	// end.
	p_analysis . fLogicalOrder = true;

	// We start off by using the given font, however if this causes an issue
	// with shaping we fall back to the primary font.
	OXTTextLayoutFont *t_layout_font;
	t_layout_font = p_font;

	// If the initial font is nil, then we use the primary font and undefined
	// script.
	if (t_layout_font == nil)
	{
		p_analysis . eScript = SCRIPT_UNDEFINED;
		t_layout_font = self . primary_font;
	}

	// Allocate a big enough cluster array for the item
	OXTAutoArray<WORD> t_clusters;
	if (t_success)
		t_success = t_clusters . New(p_char_count);

	// Loop until we succeed in generating some glyphs - note that this loop
	// is a little hairy. It loops until we don't get E_OUTOFMEMORY, but
	// additionally, may loop with USP_E_SCRIPT_NOT_IN_FONT, in which case
	// t_script_font will have changed, as might p_analysis.
	OXTAutoArray<WORD> t_glyphs;
	OXTAutoArray<SCRIPT_VISATTR> t_attrs;
	uint32_t t_glyph_count;
	t_glyph_count = 0;
	while(t_success)
	{
		// Make sure we have enough room in the glyph buffer
		uint32_t t_new_glyph_limit;
		t_new_glyph_limit = (t_glyphs . Size() == 0 ? p_char_count + p_char_count / 2 + 16 : t_glyphs . Size() + p_char_count / 2 + 16);
		t_success = 
			t_glyphs . Resize(t_new_glyph_limit) &&
			t_attrs . Resize(t_new_glyph_limit);

		// Now try to shape
		HRESULT t_result;
		if (t_success)
		{
			SelectObject(self . dc, t_layout_font -> handle);
			t_result = ScriptShape(self . dc, &t_layout_font -> cache, p_chars, p_char_count, t_glyphs . Size(), &p_analysis, t_glyphs . Ptr(), t_clusters . Ptr(), t_attrs . Ptr(), (int *)&t_glyph_count);
			if (t_result != S_OK && t_result != E_OUTOFMEMORY && t_result != USP_E_SCRIPT_NOT_IN_FONT)
				t_success = false;
		}

		// If the result was 'script not in font' then reprocess with the undefined
		// script with the primary font.
		if (t_success && t_result == USP_E_SCRIPT_NOT_IN_FONT)
		{
			// If we are just testing for shaping success, break on no font.
			if (p_try != nil)
				break;

			t_layout_font = self . primary_font;
			p_analysis . eScript = SCRIPT_UNDEFINED;
			continue;
		}

		// If the result is S_OK, we can break
		if (t_success && t_result == S_OK)
			break;
	}

	// Assuming nothing failed, we now have a sequence of glyphs to place (only
	// if we aren't just testing for shaping success).
	if (t_success && p_try == nil)
		t_success = OXTTextLayoutPlaceItem(self, p_analysis, p_chars, p_char_count, t_clusters . Ptr(), t_glyphs . Ptr(), t_attrs . Ptr(), t_glyph_count, t_layout_font);
	
	// If we are testing for shaping success then scan the glyph buffer for
	// undefined glyphs.
	if (t_success && p_try != nil)
	{
		uint32_t t_undefined;
		t_undefined = 0;
		for(uint32_t i = 0; i < t_glyph_count; i++)
			if (t_glyphs[i] == t_layout_font -> default_glyph)
				t_undefined += 1;

		// We use the following heuristic - if the first glyph is undefined
		// then shaping failed, otherwise shaping only fails if *all* the
		// glyphs are undefined.
		*p_try = t_glyph_count != 0 && t_undefined != t_glyph_count && t_glyphs[0] != t_layout_font -> default_glyph;
	}

	// Placing copied what the arrays hold into the buffers of the run.
	return t_success;
}

static bool OXTTextLayoutLinkItem(OXTTextLayoutState& self, SCRIPT_ANALYSIS p_analysis, const unichar_t *p_chars, uint32_t p_char_count, OXTTextLayoutFont *p_font)
{
	bool t_success;
	t_success = true;

	// If the font is not linked, we can move directly to shaping
	if (p_font -> linking == nil)
		return OXTTextLayoutShapeItem(self, p_analysis, p_chars, p_char_count, p_font, nil);

	// Otherwise we need to split up the run further into font ranges resulting
	// from font linking. Unfortunately, this is more complex than just looking
	// up each UTF-16 codepoint in the fonts support since we need to handle
	// combining cases and surrogates.

	// Make an array to hold cached text layout fonts, we get these as needed.
	OXTAutoArray<OXTTextLayoutFont *> t_fonts;
	if (t_success)
		t_success = t_fonts . New(p_font -> linking -> entry_count + 1);

	// The first entry in the array is always the font we start with.
	if (t_success)
		t_fonts[0] = p_font;

	// We shape cluster by cluster, so determine the cluster boundaries using
	// ScriptBreak.
	OXTAutoArray<SCRIPT_LOGATTR> t_breaks;
	if (t_success)
		t_success = t_breaks . New(p_char_count);

	if (t_success)
		if (ScriptBreak(p_chars, p_char_count, &p_analysis, t_breaks . Ptr()) != S_OK)
			t_success = false;

	// Now loop cluster by cluster, determining the font of each one. Note that
	// we can't use the results of shaping individual clusters to build up the
	// glyphs of the item since adjacent clusters may interact. For example, in
	// Sylfaen 'f' and 'i' and elide to form a proper 'fi' ligature.
	if (t_success)
	{
		OXTTextLayoutFont *t_span_font;
		uint32_t t_span_start, t_span_finish;
		t_span_start = t_span_finish = 0;
		t_span_font = nil;
		while(t_success && t_span_finish < p_char_count)
		{
			// Compute bounds of next cluster
			uint32_t t_cluster_start, t_cluster_finish;
			t_cluster_start = t_span_finish;
			t_cluster_finish = t_cluster_start + 1;
			while(t_cluster_finish < p_char_count && !t_breaks[t_cluster_finish] . fCharStop)
				t_cluster_finish++;

			// Now try to shape the cluster in each font successively.
			OXTTextLayoutFont *t_cluster_font;
			t_cluster_font = nil;
			for(uint32_t i = 0; i < p_font -> linking -> entry_count + 1 && t_success; i++)
			{
				// Get the font, if it doesn't already exist
				if (t_fonts[i] == nil)
					t_success = OXTTextLayoutFontWithLink(p_font, &p_font -> linking -> entries[i - 1], t_fonts[i]);

				// Now try to shape the cluster with it
				bool t_shaped;
				if (t_success)
					t_success = OXTTextLayoutShapeItem(self, p_analysis, p_chars + t_cluster_start, t_cluster_finish - t_cluster_start, t_fonts[i], &t_shaped);

				// If the shaping was successful we are done
				if (t_success && t_shaped)
				{
					t_cluster_font = t_fonts[i];
					break;
				}
			}

			// If the cluster's font is not the same as the span's font then we
			// have a run to shape.
			if (t_success && t_cluster_font != t_span_font)
			{
				if (t_span_start != t_span_finish)
					t_success = OXTTextLayoutShapeItem(self, p_analysis, p_chars + t_span_start, t_span_finish - t_span_start, t_span_font, nil);

				// The next span starts where the previous one finishes and has
				// the font of the cluster we just shaped.
				if (t_success)
				{
					t_span_start = t_span_finish;
					t_span_font = t_cluster_font;
				}
			}
			
			// End of span is end of cluster
			t_span_finish = t_cluster_finish;
		}

		// Shape the trailing span
		if (t_success)
			t_success = OXTTextLayoutShapeItem(self, p_analysis, p_chars + t_span_start, t_span_finish - t_span_start, t_span_font, nil);
	}

	return t_success;
}

//////////

// One piece of an item's text, as an ExtTextOut record of the metafile has it.

struct OXTTextLayoutPiece
{
	OXTTextLayoutFont *font;
	int32_t x;
	unichar_t *chars;
	uint32_t char_count;
};

struct OXTTextLayoutStyleItemContext
{
	OXTTextLayoutFont *primary_font;
	OXTTextLayoutFont *current_font;

	OXTTextLayoutPiece *pieces;
	uint32_t piece_count;

	OXTTextLayoutStyleItemContext(OXTTextLayoutFont *p_primary_font)
		: primary_font(p_primary_font), current_font(p_primary_font), pieces(nil), piece_count(0)
	{
	}

	OXTTextLayoutStyleItemContext(const OXTTextLayoutStyleItemContext&) = delete;
	OXTTextLayoutStyleItemContext& operator = (const OXTTextLayoutStyleItemContext&) = delete;

	// The pieces own their characters
	~OXTTextLayoutStyleItemContext(void)
	{
		for(uint32_t i = 0; i < piece_count; i++)
			OXTMemoryDeleteArray(pieces[i] . chars);
		OXTMemoryDeleteArray(pieces);
	}
};

static int CALLBACK OXTTextLayoutStyleItemCallback(HDC p_dc, HANDLETABLE *p_handles, const ENHMETARECORD *p_record, int p_object_count, LPARAM p_context)
{
	// This method assumes that all printable chars (i.e. non-control) in
	// the analysed string will be part of some ExtTextOut record, even if the
	// suggested font (with linking) doesn't contain the characters.

	OXTTextLayoutStyleItemContext *context;
	context = (OXTTextLayoutStyleItemContext *)p_context;

	bool t_success;
	t_success = true;

	switch(p_record -> iType)
	{
	case EMR_EXTCREATEFONTINDIRECTW:
		{
			EMREXTCREATEFONTINDIRECTW *t_record;
			t_record = (EMREXTCREATEFONTINDIRECTW *)p_record;

			// Attempt to create the font with the given info.
			p_handles -> objectHandle[t_record -> ihFont] = CreateFontIndirectW(&t_record -> elfw . elfLogFont);
			if (p_handles -> objectHandle[t_record -> ihFont] == nil)
				t_success = false;
		}
		break;
	case EMR_SELECTOBJECT:
		{
			EMRSELECTOBJECT *t_record;
			t_record = (EMRSELECTOBJECT *)p_record;

			// If the object being selected is a font, update our current font.
			if (GetObjectType(p_handles -> objectHandle[t_record -> ihObject]) == OBJ_FONT)
				t_success = OXTTextLayoutFontFromHFONT((HFONT)p_handles -> objectHandle[t_record -> ihObject], context -> current_font);
		}
		break;
	case EMR_DELETEOBJECT:
		{
			EMRDELETEOBJECT *t_record;
			t_record = (EMRDELETEOBJECT *)p_record;

			// If the object being deleted is our current font, reset selection
			// to nil.
			if (p_handles -> objectHandle[t_record -> ihObject] == context -> current_font)
				context -> current_font = context -> primary_font;

			DeleteObject(p_handles -> objectHandle[t_record -> ihObject]);
			p_handles -> objectHandle[t_record -> ihObject] = nil;
		}
		break;
	case EMR_EXTTEXTOUTW:
		{
			EMREXTTEXTOUTW *t_record;
			t_record = (EMREXTTEXTOUTW *)p_record;

			uint32_t t_char_count;
			t_char_count = t_record -> emrtext . nChars;
			if (t_char_count == 0)
				break;

			OXTAutoMallocPointer<unichar_t> t_chars;
			t_success =
				OXTMemoryNewArray(t_char_count, &t_chars) &&
				OXTMemoryResizeArray(context -> piece_count + 1, context -> pieces, context -> piece_count);
			if (t_success)
			{
				OXTMemoryCopy(*t_chars, (char *)p_record + t_record -> emrtext . offString, t_char_count * sizeof(unichar_t));

				OXTTextLayoutPiece *t_piece;
				t_piece = &context -> pieces[context -> piece_count - 1];
				t_piece -> font = context -> current_font;
				t_piece -> x = t_record -> emrtext . ptlReference . x;
				t_piece -> chars = t_chars . Release();
				t_piece -> char_count = t_char_count;
			}
		}
		break;
	}

	return t_success;
}

// OXT-Beyond: puts the pieces of an item in the order of its text. Windows
// writes them so, one behind the other, as long as they are all in one font.
// Where some have to be in another font, they come first, and a space at the
// start of the text can come last. In front of them all is always a space at 0
// that the text does not have. All of it was taken to be the text, in the order
// it came in, and the PDF had a space too many in one place and none in another.
//
// r_first is the first piece that is of the text. Returns false, and leaves the
// pieces as they are, when they do not make up the text.
static bool OXTTextLayoutOrderPieces(OXTTextLayoutStyleItemContext& x_context, const unichar_t *p_chars, uint32_t p_char_count, bool p_right_to_left, uint32_t& r_first)
{
	uint32_t t_total;
	t_total = 0;
	for(uint32_t i = 0; i < x_context . piece_count; i++)
		t_total += x_context . pieces[i] . char_count;

	uint32_t t_first;
	t_first = 0;
	if (t_total == p_char_count + 1 && x_context . pieces[0] . char_count == 1 && x_context . pieces[0] . chars[0] == ' ')
		t_first = 1;
	else if (t_total != p_char_count)
		return false;

	OXTAutoArray<OXTTextLayoutPiece> t_ordered;
	if (!t_ordered . New(x_context . piece_count))
		return false;
	OXTMemoryCopy(t_ordered . Ptr(), x_context . pieces, x_context . piece_count * sizeof(OXTTextLayoutPiece));

	// Look for the piece that the text goes on with, time and again. Two can
	// have the same characters: the nearer one is next.
	uint32_t t_offset;
	t_offset = 0;
	for(uint32_t i = t_first; i < x_context . piece_count; i++)
	{
		uint32_t t_next;
		t_next = x_context . piece_count;
		for(uint32_t j = i; j < x_context . piece_count; j++)
			if (t_ordered[j] . char_count <= p_char_count - t_offset &&
				OXTMemoryEqual(t_ordered[j] . chars, p_chars + t_offset, t_ordered[j] . char_count * sizeof(unichar_t)) &&
				(t_next == x_context . piece_count ||
				 (p_right_to_left ? t_ordered[j] . x > t_ordered[t_next] . x : t_ordered[j] . x < t_ordered[t_next] . x)))
				t_next = j;

		if (t_next == x_context . piece_count)
			return false;

		OXTTextLayoutPiece t_piece;
		t_piece = t_ordered[t_next];
		OXTMemoryMove(&t_ordered[i + 1], &t_ordered[i], (t_next - i) * sizeof(OXTTextLayoutPiece));
		t_ordered[i] = t_piece;
		t_offset += t_piece . char_count;
	}

	OXTMemoryCopy(x_context . pieces, t_ordered . Ptr(), x_context . piece_count * sizeof(OXTTextLayoutPiece));

	r_first = t_first;
	return true;
}

static bool OXTTextLayoutStyleItem(OXTTextLayoutState& self, SCRIPT_ANALYSIS p_analysis, const unichar_t *p_chars, uint32_t p_char_count, OXTTextLayoutFont *p_primary_font)
{
	// Fast path: ASCII-only runs never require font fallback; skip the
	// metafile analysis entirely and use the primary font directly.
	bool t_all_ascii;
	t_all_ascii = true;
	for (uint32_t i = 0; i < p_char_count; i++)
	{
		if (p_chars[i] > 127)
		{
			t_all_ascii = false;
			break;
		}
	}
	if (t_all_ascii)
		return OXTTextLayoutLinkItem(self, p_analysis, p_chars, p_char_count, p_primary_font);

	bool t_success;
	t_success = true;

	bool t_right_to_left;
	t_right_to_left = (p_analysis . s . uBidiLevel & 1) != 0;

	// Create a metafile dc into which we render the text
	HDC t_metafile_dc;
	t_metafile_dc = nil;
	if (t_success)
	{
		t_metafile_dc = CreateEnhMetaFile(nil, nil, nil, nil);
		if (t_metafile_dc == nil)
			t_success = false;
	}

	// Choose the primary font
	if (t_success)
		SelectObject(t_metafile_dc, p_primary_font -> handle);

	// Now use ScriptStringAnalyse to output the text into the metafile.
	SCRIPT_STRING_ANALYSIS t_ssa;
	t_ssa = nil;
	if (t_success)
	{
		SCRIPT_STATE t_script_state;
		SCRIPT_CONTROL t_script_control;
		OXTMemoryClear(&t_script_state, sizeof(SCRIPT_STATE));
		OXTMemoryClear(&t_script_control, sizeof(SCRIPT_CONTROL));

		// OXT-Beyond: a space at either end of an item that goes from right
		// to left does so too.
		if (t_right_to_left)
			t_script_state . uBidiLevel = 1;

		if (ScriptStringAnalyse(t_metafile_dc, p_chars, p_char_count, 0, -1, SSA_METAFILE | SSA_FALLBACK | SSA_GLYPHS | SSA_LINK, 0, &t_script_control, &t_script_state, nil, nil, nil, &t_ssa) != S_OK)
			t_success = false;
	}

	// Render the analysed text into the metafile.
	if (t_success)
		if (ScriptStringOut(t_ssa, 0, 0, 0, nil, 0, 0, FALSE) != S_OK)
			t_success = false;

	if (t_ssa != nil)
		ScriptStringFree(&t_ssa);

	// Fetch the metafile (we are done with the DC now)
	HENHMETAFILE t_metafile;
	t_metafile = nil;
	if (t_metafile_dc != nil)
	{
		t_metafile = CloseEnhMetaFile(t_metafile_dc);
		if (t_metafile == nil)
			t_success = false;
	}

	// Now process the metafile to get the subranges of text styled to the
	// appropriate fallback font.
	OXTTextLayoutStyleItemContext t_context(p_primary_font);
	if (t_success)
		if (!EnumEnhMetaFile(nil, t_metafile, OXTTextLayoutStyleItemCallback, &t_context, nil))
			t_success = false;

	if (t_success && t_context . piece_count > 0)
	{
		uint32_t t_first;
		t_first = 0;

		bool t_ordered;
		t_ordered = OXTTextLayoutOrderPieces(t_context, p_chars, p_char_count, t_right_to_left, t_first);

		// Errant records which should not be rendered cause a reference point
		// advance of 0, so a piece that has the place of the next one is not
		// part of the text. (The next one to the right: when things are going
		// Right to Left that is the one before.)
		for(uint32_t i = t_first; i < t_context . piece_count && t_success; i++)
		{
			const OXTTextLayoutPiece& t_piece = t_context . pieces[i];
			if (t_ordered && t_right_to_left)
			{
				if (i > t_first && t_piece . x == t_context . pieces[i - 1] . x)
					continue;
			}
			else if (i + 1 < t_context . piece_count && t_piece . x == t_context . pieces[i + 1] . x)
				continue;

			t_success = OXTTextLayoutLinkItem(self, p_analysis, t_piece . chars, t_piece . char_count, t_piece . font);
		}
	}

	// Free the metafile
	if (t_metafile != nil)
		DeleteEnhMetaFile(t_metafile);

	return t_success;
}

bool OXTTextLayout(const unichar_t *p_chars, uint32_t p_char_count, OXTFontStruct *p_font, bool p_right_to_left, OXTTextLayoutCallback p_callback, void *p_context)
{
	bool t_success;
	t_success = true;

	// The state structure we use to record the list of runs and the dc we use
	// for processing.
	OXTTextLayoutState self;

	// OXT-Beyond: leave out a NUL. The screen shows nothing for one, and the
	// PDF would have the box of a character that the font does not have.
	OXTAutoArray<unichar_t> t_chars;
	uint32_t t_char_count;
	t_char_count = 0;
	if (t_success)
		t_success = t_chars . New(p_char_count);
	for(uint32_t i = 0; i < p_char_count && t_success; i++)
		if (p_chars[i] != 0)
			t_chars[t_char_count++] = p_chars[i];

	if (t_success && t_char_count == 0)
		return true;

	if (t_success)
	{
		if (s_layout_dc == nil)
			s_layout_dc = CreateCompatibleDC(nil);
		if (s_layout_dc == nil)
			t_success = false;
		else
			self . dc = s_layout_dc;
	}

	// Fetch a layout font for the provided HFONT.
	if (t_success)
		t_success = OXTTextLayoutFontFromHFONT(p_font -> fid, self . primary_font);

	// First thing we need to do is itemize the input string. The ScriptItemize
	// function splits up the chars into runs, each run being potentially
	// processed differently by Uniscribe.
	// Unfortunately, there is no way to predict for an arbitrary string how
	// many items might be generated, nor is the ScriptItemize function
	// incremental, thus we must loop with an every increasing buffer until
	// we have enough room.
	OXTAutoArray<SCRIPT_ITEM> t_items;
	uint32_t t_item_count;
	SCRIPT_STATE t_script_state;
	SCRIPT_CONTROL t_script_control;
	t_item_count = 0;
	OXTMemoryClear(&t_script_state, sizeof(SCRIPT_STATE));
	OXTMemoryClear(&t_script_control, sizeof(SCRIPT_CONTROL));
	// OXT-Beyond: the order of the items, and the direction of a space, a
	// bracket or a number at either end of the text, go by that of the whole.
	if (p_right_to_left)
		t_script_state . uBidiLevel = 1;
	while(t_success)
	{
		// Increase the item array by 32 each time
		if (t_success)
			t_success = t_items . Resize(t_items . Size() + 32);
		
		// Attempt to itemize
		// (OXT-Beyond: it adds an item for the end to those it is allowed, and
		// a text of 32 items had no room for that one.)
		HRESULT t_result;
		if (t_success)
		{
			t_result = ScriptItemize(t_chars . Ptr(), t_char_count, t_items . Size() - 1, &t_script_control, &t_script_state, t_items . Ptr(), (int *)&t_item_count);
			if (t_result != S_OK && t_result != E_OUTOFMEMORY)
				t_success = false;
		}

		if (t_success && t_result == S_OK)
			break;
	}

	// Next we loop through the items one by one, processing them as we go, this
	// process is slightly recursive - LayoutItem may recurse to fill in any
	// 'holes' caused by glyphs not in the primary font.
	for(uint32_t i = 0; i < t_item_count && t_success; i++)
		t_success = OXTTextLayoutStyleItem(
						self,
						t_items[i] . a,
						t_chars . Ptr() + t_items[i] . iCharPos,
						t_items[i + 1] . iCharPos - t_items[i] . iCharPos,
						self . primary_font);

	// At this point we should have an array of runs to render. First though we
	// need to compute the visual to logical mapping.
	OXTAutoArray<uint8_t> t_levels;
	OXTAutoArray<int> t_map;
	if (t_success)
		t_success =
			t_levels . New(self . run_count) &&
			t_map . New(self . run_count);

	// Work out the run mapping, but only if we have runs to map!
	if (t_success && self . run_count > 0)
	{
		for(uint32_t i = 0; i < self . run_count; i++)
			t_levels[i] = self . runs[i] . embedding_level;

		if (ScriptLayout(self . run_count, t_levels . Ptr(), t_map . Ptr(), nil) != S_OK)
			t_success = false;
	}

	// Now we have the mapping we loop through the runs in the correct order
	// dispatching them to the callback.
	if (t_success && p_callback != nil)
	{
		double t_x;
		t_x = 0.0;
		for(uint32_t i = 0; i < self . run_count && t_success; i++)
		{
			OXTTextLayoutRun *t_run;
			t_run = &self . runs[t_map[i]];

			// Allocate a temporary array for the glyph structures
			OXTAutoArray<OXTTextLayoutGlyph> t_glyphs;
			if (t_success)
				t_success = t_glyphs . New(t_run -> glyph_count);

			if (t_success)
			{
				// OXT-Beyond: an offset (of a mark above or below its letter)
				// is in the direction of the text, so to the left when things
				// are going Right to Left, and it is upwards. It was taken to
				// the right and downwards.
				int t_direction;
				t_direction = (t_run -> embedding_level & 1) != 0 ? -1 : 1;

				// Compute the position for each glyph, keeping a running
				// total of the advance width.
				for(uint32_t i = 0; i < t_run -> glyph_count; i++)
				{
					// MW-2013-11-07: [[ Bug 10508 ]] We lay out in 256px units, so scale.
					t_glyphs[i] . index = t_run -> glyphs[i];
					t_glyphs[i] . x = (t_x + t_direction * t_run -> goffsets[i] . du) * p_font -> size / 256.0;
					t_glyphs[i] . y = (-t_run -> goffsets[i] . dv) * p_font -> size / 256.0;
					t_x += t_run -> advances[i];
				}

				// Dispatch the span to the callback.
				OXTTextLayoutSpan t_span;
				t_span . chars = t_run -> chars;
				t_span . clusters = t_run -> clusters;
				t_span . char_count = t_run -> char_count;
				t_span . glyphs = t_glyphs . Ptr();
				t_span . glyph_count = t_run -> glyph_count;
				t_span . font = t_run -> font -> handle;
				t_success = p_callback(p_context, &t_span);
			}
		}
	}

	// self.dc is the pooled s_layout_dc; do not delete it here.

	return t_success;
}

////////////////////////////////////////////////////////////////////////////////
