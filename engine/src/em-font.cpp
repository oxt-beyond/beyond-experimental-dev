/* Copyright (C) 2020 LiveCode Ltd.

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

#include <foundation.h>

#include "prefix.h"

#include "filedefs.h"

#include "system.h"

#include <ft2build.h>
#include FT_FREETYPE_H
#include <freetype/ftsnames.h>

#include "customfont.h"
#include "fonttext.h"
#include "freetype-font.h"
#include "skiatypeface.h"

#include "em-font.h"
#include "textlayout.h"

#define OXTEMSCRIPTEN_FONT_FOLDER "/boot/standalone"

void *OXTFontTextGetHandle(OXTNameRef p_name, OXTFontStyle p_style, OXTFontStruct *p_struct)
{
	return p_struct->fid;
}

static bool OXTEmscriptenCreateCustomFontFromPath(OXTStringRef p_path, FT_Library p_library, OXTCustomFont *&r_custom_font)
{
	bool t_success;
	t_success = true;
	
	OXTAutoStringRef t_font_path;
	
	OXTAutoDataRef t_buffer;
	if (t_success)
		t_success = OXTS_loadbinaryfile(p_path, &t_buffer);
	
	OXTCustomFont *t_font;
	t_font = nil;
	if (t_success)
		t_success = OXTMemoryNew(t_font);
	
	if (t_success)
		t_success = OXTFreeTypeGetFontInfoFromData(p_library, *t_buffer, t_font->name, t_font->family, t_font->style, t_font->distance_from_plain);

	if (t_success)
	{
		OXTValueAssign(t_font->path, p_path);
		r_custom_font = t_font;
	}
	else
		OXTCustomFontDelete(t_font);
	
	return t_success;
}

static bool OXTEmscriptenCustomFontLoadCallback(void *p_context, const OXTSystemFolderEntry *p_entry)
{
	FT_Library t_ft_library = reinterpret_cast<FT_Library>(p_context);

	if (!p_entry->is_folder)
	{
		/* OXT-Beyond: the entry's name is the file's name alone, and the
		 * font keeps a path that it is read from again whenever a font is
		 * made from it: by then the defaultFolder is seldom the fonts
		 * folder, the file was not found, and the text drew in the face
		 * that Skia finds by the family's name (so "Arimo" drew in Arimo,
		 * but "Arimo Bold" and a desktop name in Droid Sans). It keeps the
		 * whole path. */
		OXTAutoStringRef t_path;
		OXTMust(OXTStringFormat(&t_path, "%s/%@", OXTEMSCRIPTEN_FONT_FOLDER, p_entry->name));

		// (a file that is no font is passed over)
		OXTCustomFont *t_font;
		if (OXTEmscriptenCreateCustomFontFromPath(*t_path, t_ft_library, t_font))
			OXTCustomFontListAddFont(t_font);
	}

	return true;
}

// Parse the fonts folder (as set up by the standalone builder), locating any font files.
// For each font file found, attempt to parse using freetype and if successful, add to the custom font list.
// If particularly intensive, the parsing step could be moved to the IDE, which would just generate the required meta-data.
bool OXTEmscriptenCustomFontsLoad()
{
	bool t_success;
	t_success = true;
	
	FT_Library t_ft_library;
	t_ft_library = nil;
	if (t_success)
		t_success = FT_Init_FreeType(&t_ft_library) == 0;
	
	if (t_success)
		t_success = OXTsystem->ListFolderEntries(OXTSTR(OXTEMSCRIPTEN_FONT_FOLDER), OXTEmscriptenCustomFontLoadCallback, t_ft_library);
	
	if (t_ft_library != nil)
		FT_Done_FreeType(t_ft_library);

	return t_success;
}

/* OXT-Beyond: "start using font file" (OXTScreenDC::loadfont(), em-dc.cpp).
 * The file's font joins those of the standalone's folder, as on the
 * desktop, where the engine reads the file again whenever it makes a font
 * from it. Its handle is the font in the list. */
bool OXTEmscriptenCustomFontLoadFile(OXTStringRef p_path, void *&r_handle)
{
	FT_Library t_ft_library;
	t_ft_library = nil;
	if (FT_Init_FreeType(&t_ft_library) != 0)
		return false;

	OXTCustomFont *t_font;
	t_font = nil;
	bool t_success;
	t_success = OXTEmscriptenCreateCustomFontFromPath(p_path, t_ft_library, t_font);
	FT_Done_FreeType(t_ft_library);
	if (!t_success)
		return false;

	OXTCustomFontListAddFont(t_font);
	r_handle = t_font;
	return true;
}

/* OXT-Beyond: "stop using font file" (OXTScreenDC::unloadfont()): the
 * font that "start using font file" loaded (its handle) leaves the list */
bool OXTEmscriptenCustomFontUnloadFile(void *p_handle)
{
	OXTCustomFont *t_font;
	t_font = static_cast<OXTCustomFont *>(p_handle);
	if (t_font == nil || !OXTCustomFontListRemoveFont(t_font))
		return false;

	OXTCustomFontDelete(t_font);
	return true;
}


/* OXT-Beyond: desktop font names on the web.
 *
 * A browser has none of the desktop's fonts, so text in Arial, Helvetica,
 * Times or Courier drew in Droid Sans, the face every standalone has, and
 * wrapped where Droid Sans's widths put it rather than where it wraps on
 * the desktop. A standalone that carries the metric-compatible open fonts
 * (Arimo, Tinos and Cousine, from Google's Croscore set: each glyph is as
 * wide as Arial's, Times New Roman's or Courier New's), as one built with
 * the Web pane's "Desktop fonts" does, draws those names in them. The
 * table maps a name to the family that stands in for it. A font loaded
 * under the name itself (from the Copy Files pane, or by "start using font
 * file") always wins, and without the family loaded nothing changes: text
 * draws in Droid Sans, as before.
 *
 * The Mac names that HyperCard stacks use (Geneva, New York, Monaco,
 * Palatino) map to the nearest of the three, and so do the desktop fonts
 * that File > Import Stack puts in their place on a desktop without them
 * (oxtHyperCardMacFonts: Verdana, Palatino Linotype, Lucida Console), so
 * that a stack imported on the desktop draws on the web as one imported
 * there. Those last are not as wide as their stand-ins: they draw in the
 * nearer face, not at the desktop's widths. */
static const char * const kOXTEmscriptenFontStandIns[][2] =
{
	{"Arial", "Arimo"},
	{"Helvetica", "Arimo"},
	{"Helvetica Neue", "Arimo"},
	{"Liberation Sans", "Arimo"},
	{"Geneva", "Arimo"},
	{"Verdana", "Arimo"},
	{"Times New Roman", "Tinos"},
	{"Times", "Tinos"},
	{"Liberation Serif", "Tinos"},
	{"New York", "Tinos"},
	{"Palatino", "Tinos"},
	{"Palatino Linotype", "Tinos"},
	{"Courier New", "Cousine"},
	{"Courier", "Cousine"},
	{"Liberation Mono", "Cousine"},
	{"Monaco", "Cousine"},
	{"Menlo", "Cousine"},
	{"Lucida Console", "Cousine"},
};

/* The family that stands in for p_name, if that family is loaded */
static bool OXTEmscriptenFontStandIn(OXTStringRef p_name, OXTStringRef &r_family)
{
	for (size_t i = 0; i < sizeof(kOXTEmscriptenFontStandIns) / sizeof(kOXTEmscriptenFontStandIns[0]); i++)
	{
		if (!OXTStringIsEqualToCString(p_name, kOXTEmscriptenFontStandIns[i][0], kOXTStringOptionCompareCaseless))
			continue;
		OXTAutoStringRef t_family;
		if (!OXTStringCreateWithCString(kOXTEmscriptenFontStandIns[i][1], &t_family))
			return false;
		if (OXTCustomFontListGetStylesForName(*t_family) == 0)
			return false;
		r_family = OXTValueRetain(*t_family);
		return true;
	}
	return false;
}

/* For the fontNames: the names of the table whose family is loaded and
 * that no loaded font has itself, so that a stack that checks for its
 * fonts (as HyperCard stacks did: "These fonts are missing from your
 * system: Helvetica 9...") finds them */
static bool OXTEmscriptenFontStandInNames(OXTListRef p_list)
{
	for (size_t i = 0; i < sizeof(kOXTEmscriptenFontStandIns) / sizeof(kOXTEmscriptenFontStandIns[0]); i++)
	{
		OXTAutoStringRef t_name;
		if (!OXTStringCreateWithCString(kOXTEmscriptenFontStandIns[i][0], &t_name))
			return false;
		if (OXTCustomFontListGetStylesForName(*t_name) != 0)
			continue;
		OXTAutoStringRef t_family;
		if (!OXTEmscriptenFontStandIn(*t_name, &t_family))
			continue;
		if (!OXTListAppend(p_list, *t_name))
			return false;
	}
	return true;
}

bool OXTEmscriptenListFontFamilies(OXTListRef& r_names)
{
	OXTAutoListRef t_list;
	if (!OXTListCreateMutable('\n', &t_list))
		return false;
	
	OXTAutoStringRef t_custom_font_names;
	if (!OXTCustomFontListGetNames(&t_custom_font_names) ||
			!OXTListAppend(*t_list, *t_custom_font_names))
		return false;

	/* OXT-Beyond: the desktop names that a loaded family stands in for */
	if (!OXTEmscriptenFontStandInNames(*t_list))
		return false;
	
	return OXTListCopy(*t_list, r_names);
}

bool OXTEmscriptenListFontsForFamily(OXTStringRef p_family, uint32_t p_fsize, OXTListRef& r_styles)
{
	uint32_t t_styles;
	t_styles = 0;
	
	if (t_styles == 0)
		t_styles = OXTCustomFontListGetStylesForName(p_family);

	/* OXT-Beyond: a desktop name has the styles of its stand-in */
	if (t_styles == 0)
	{
		OXTAutoStringRef t_stand_in;
		if (OXTEmscriptenFontStandIn(p_family, &t_stand_in))
			t_styles = OXTCustomFontListGetStylesForName(*t_stand_in);
	}
	
	OXTAutoListRef t_list;
	if (!OXTListCreateMutable('\n', &t_list))
		return false;

	if (t_styles & kOXTCustomFontStyleRegular)
		if (!OXTListAppendCString(*t_list, "plain"))
			return false;
	if (t_styles & kOXTCustomFontStyleBold)
		if (!OXTListAppendCString(*t_list, "bold"))
			return false;
	if (t_styles & kOXTCustomFontStyleItalic)
		if (!OXTListAppendCString(*t_list, "italic"))
			return false;
	if (t_styles & kOXTCustomFontStyleBoldItalic)
		if (!OXTListAppendCString(*t_list, "bold-italic"))
			return false;

	return OXTListCopy(*t_list, r_styles);
}


static bool OXTEmscriptenCustomFontsCreateTypefaceFromNameAndStyle(OXTStringRef p_name, bool p_bold, bool p_italic, OXTSkiaTypefaceRef &r_typeface)
{
	bool t_success;
	t_success = true;
	
	OXTCustomFont *t_font;
	t_font = nil;
	if (t_success)
	{
		t_success = OXTCustomFontListLookupFont(p_name, p_bold, p_italic, t_font);
		/* OXT-Beyond: a desktop name, in the family that stands in for it */
		if (!t_success)
		{
			OXTAutoStringRef t_family;
			if (OXTEmscriptenFontStandIn(p_name, &t_family))
				t_success = OXTCustomFontListLookupFont(*t_family, p_bold, p_italic, t_font);
		}
	}
	
	OXTAutoDataRef t_buffer;
	if (t_success)
		t_success = OXTS_loadbinaryfile(t_font->path, &t_buffer);
	
	OXTSkiaTypefaceRef t_typeface;
	t_typeface = nil;
	if (t_success)
		t_success = OXTSkiaTypefaceCreateWithData(*t_buffer, t_typeface);
	
	if (t_success)
		r_typeface = t_typeface;
	
	return t_success;
}

void* OXTEmscriptenFontCreate(OXTStringRef p_name, uint32_t p_size, bool p_bold, bool p_italic)
{
	OXTSkiaFont *t_font = nil;
	OXTMust(OXTMemoryNew(t_font));

	t_font -> typeface = nil;
	// MM-2012-03-06: Check to see if we have a custom font of the given style and name available
	if (!OXTEmscriptenCustomFontsCreateTypefaceFromNameAndStyle(p_name, p_bold, p_italic, t_font->typeface))
	{
		/* OXT-Beyond: a desktop name, by its stand-in's family name,
		 * as the family's own name is found below */
		OXTAutoStringRef t_stand_in;
		bool t_made;
		t_made = OXTEmscriptenFontStandIn(p_name, &t_stand_in) &&
			OXTSkiaTypefaceCreateWithName(*t_stand_in, p_bold, p_italic, t_font->typeface);
		// AL-2014-09-10: [[ Bug 13335 ]] If the font does not exist, fall back to the default family
		//  but retain the styling.
		if (!t_made && !OXTSkiaTypefaceCreateWithName(p_name, p_bold, p_italic, t_font->typeface))
			OXTSkiaTypefaceCreateWithName(nil, p_bold, p_italic, t_font->typeface);
	}
	
	OXTAssert(t_font->typeface != NULL);
	t_font->size = p_size;
	
	/* OXT-Beyond: an italic asked of a family with no italic face
	 * (Droid Sans, the default font, has none; nor may a font a stack
	 * loads) came back upright, and every italic was drawn upright in
	 * a web standalone and the web IDE (jacque on the forum,
	 * 2026-12-15: Markdown Notes). The upright face is drawn slanted
	 * then, as the desktop's font systems do: the drawing only, so
	 * the text keeps the upright face's widths and wraps where it
	 * did. */
	t_font->synthetic_italic = p_italic && !OXTSkiaTypefaceIsItalic(t_font->typeface);
	
	return t_font;
}

void OXTEmscriptenFontDestroy(void *font)
{
	OXTSkiaFont *t_font = (OXTSkiaFont*)font;
	if (t_font != nil && t_font->typeface != nil)
		OXTSkiaTypefaceRelease(t_font->typeface);
	OXTMemoryDelete(font);
}

void OXTEmscriptenFontGetMetrics(void *p_font, float &r_ascent, float &r_descent, float &r_leading, float &r_xheight)
{
	OXTSkiaFont *t_font = (OXTSkiaFont*)p_font;
	
	if (!OXTSkiaTypefaceGetMetrics(t_font->typeface, t_font->size, r_ascent, r_descent, r_leading, r_xheight))
		r_ascent = r_descent = r_leading = r_xheight = 0;
}

/* ================================================================
 * Text layout for printing
 *
 * Printing to PDF (customprinter.cpp) lays text out with these on the
 * desktop; as on the server, the web engine has no text layout of its
 * own for it.
 * ================================================================ */

bool
OXTTextLayoutInitialize()
{
	return false;
}

void
OXTTextLayoutFinalize()
{
}

bool
OXTTextLayout(const unichar_t *p_chars,
             uint32_t p_char_count,
             OXTFontStruct *p_font,
             bool p_right_to_left,
             OXTTextLayoutCallback p_callback,
             void *p_context)
{
	return false;
}
