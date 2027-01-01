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
#include "oxtio.h"


#include "globals.h"
#include "startup.h"
#include "dispatch.h"
#include "stack.h"
#include "card.h"
#include "field.h"
#include "notify.h"
#include "statemnt.h"
#include "funcs.h"
#include "eventqueue.h"

#include "mode.h"
#include "util.h"
#include "osspec.h"

#include "system.h"

#include "mblandroidutil.h"
#include "skiatypeface.h"
#include "customfont.h"
#include "fonttext.h"

#include <ft2build.h>
#include FT_FREETYPE_H
#include <freetype/ftsnames.h>

#include "freetype-font.h"

////////////////////////////////////////////////////////////////////////////////

// For the moment the Droid * font details are hard coded in (used to populate the fontNames and fontStyles properties).
// The built in font support is limited by the Skia library, so we don't support any custom fonts the user may have installed.
// None the less, it might be a better idea to get the built in font names dynamically (if possible).

struct OXTAndroidDroidFontMap
{
	const char *name;
	OXTCustomFontStyle styles;
};

static const OXTAndroidDroidFontMap s_droid_fonts[] = {
	{"Droid Sans", kOXTCustomFontStyleRegular | kOXTCustomFontStyleBold},
	{"Droid Sans Mono", kOXTCustomFontStyleRegular},
	{"Droid Serif", kOXTCustomFontStyleRegular | kOXTCustomFontStyleBold | kOXTCustomFontStyleItalic | kOXTCustomFontStyleBoldItalic},
	{nil, 0}
};

////////////////////////////////////////////////////////////////////////////////

bool OXTSystemListFontFamilies(OXTListRef& r_names)
{
	OXTAutoListRef t_list;
	if (!OXTListCreateMutable('\n', &t_list))
		return false;
	for (uint32_t i = 0; s_droid_fonts[i].name != nil; i++)
		if (!OXTListAppendCString(*t_list, s_droid_fonts[i].name))
			return false;

	OXTAutoStringRef t_custom_font_names;
	if (!OXTCustomFontListGetNames(&t_custom_font_names) ||
		!OXTListAppend(*t_list, *t_custom_font_names))
		return false;

	return OXTListCopy(*t_list, r_names);
}

bool OXTSystemListFontsForFamily(OXTStringRef p_family, uint32_t p_fsize, OXTListRef& r_styles)
{
	uint32_t t_styles;
	t_styles = 0;

	for (uint32_t i = 0; s_droid_fonts[i].name != nil; i++)
	{
		if (OXTStringIsEqualToCString(p_family, s_droid_fonts[i].name, kOXTCompareCaseless))
		{
			t_styles = s_droid_fonts[i].styles;
			break;
		}
	}

	if (t_styles == 0)
		t_styles = OXTCustomFontListGetStylesForName(p_family);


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

////////////////////////////////////////////////////////////////////////////////

static OXTStringRef s_font_folder = nil;

static bool create_custom_font_from_path(OXTStringRef p_path, FT_Library p_library, OXTCustomFont *&r_custom_font);

void OXTAndroidCustomFontsInitialize()
{
	OXTCustomFontListInitialize();
	s_font_folder = OXTSTR("fonts/");
}

void OXTAndroidCustomFontsFinalize()
{
	OXTCustomFontListFinalize();
}

// Parse the fonts folder (as set up by the standalone builder), locating any font files.
// For each font file found, attempt to parse using freetype and if successful, add to the custom font list.
// If particularly intensive, the parsing step could be moved to the IDE, which would just generate the required meta-data.
void OXTAndroidCustomFontsLoad()
{
	bool t_success;
	t_success = true;
	
	FT_Library t_ft_library;
	t_ft_library = nil;
	if (t_success)
		t_success = FT_Init_FreeType(&t_ft_library) == 0;
	
	OXTAutoStringRef t_file_list;
	if (t_success)
	{
		OXTAndroidEngineCall("getAssetFolderEntryList", "xx", &(&t_file_list), s_font_folder);
		t_success = *t_file_list != nil;
	}
	
	uindex_t t_offset = 0;
	uindex_t t_old_offset;
	uindex_t t_length = OXTStringGetLength(*t_file_list);
	
	while (t_success && t_offset < t_length)
	{
		t_old_offset = t_offset;
		OXTAutoStringRef t_file;
		OXTAutoStringRef t_is_folder_string;
		bool t_is_folder;
		
		if (!OXTStringFirstIndexOfChar(*t_file_list, '\n', t_old_offset, kOXTCompareExact, t_offset))
			break;
			
		t_success = OXTStringCopySubstring(*t_file_list, OXTRangeMakeMinMax(t_old_offset, t_offset), &t_file);
		
		if (t_success)
		{
			if (!OXTStringFirstIndexOfChar(*t_file_list, ',', ++t_offset, kOXTCompareExact, t_offset))
				break;
			
			t_old_offset = t_offset++;
			
			if (!OXTStringFirstIndexOfChar(*t_file_list, '\n', ++t_old_offset, kOXTCompareExact, t_offset))
				t_offset = t_length;
			
		   t_success = OXTStringCopySubstring(*t_file_list, OXTRangeMakeMinMax(t_old_offset, t_offset), &t_is_folder_string);
		}
	
		if (t_success)
			t_success = OXTU_stob(*t_is_folder_string, t_is_folder);
		
		if (t_success)
			if (!t_is_folder)
			{
				OXTCustomFont *t_font;
				t_font = nil;
				if (create_custom_font_from_path(*t_file, t_ft_library, t_font))
					OXTCustomFontListAddFont(t_font);
			}
		t_offset++;
	}
	
	if (t_ft_library != nil)
		FT_Done_FreeType(t_ft_library);
}

////////////////////////////////////////////////////////////////////////////////

static bool load_custom_font_file_into_buffer_from_path(OXTStringRef p_path, OXTDataRef &r_data)
{
	bool t_success;
	t_success = true;
	
	OXTAutoStringRef t_font_path;
	
	if (t_success)
		t_success = OXTStringFormat(&t_font_path, "%@/%@%@", OXTStartupGetEnginePath(), s_font_folder, p_path);
	
	return OXTS_loadbinaryfile(*t_font_path, r_data);
}

static bool create_custom_font_from_path(OXTStringRef p_path, FT_Library p_library, OXTCustomFont *&r_custom_font)
{
	bool t_success;
	t_success = true;
	
	OXTAutoStringRef t_font_path;
	
	OXTAutoDataRef t_buffer;
	if (t_success)
		t_success = load_custom_font_file_into_buffer_from_path(p_path, &t_buffer);
	
	OXTCustomFont *t_font;
	t_font = nil;
	if (t_success)
		t_success = OXTMemoryNew(t_font);
	
	if (t_success)
		t_success = OXTFreeTypeGetFontInfoFromData(p_library, *t_buffer, t_font->name, t_font->family, t_font->style);

	if (t_success)
	{
		OXTValueAssign(t_font->path, p_path);
		r_custom_font = t_font;
	}
	else
		OXTCustomFontDelete(t_font);
	
	return t_success;
}

static bool create_font_face_from_custom_font_name_and_style(OXTStringRef p_name, bool p_bold, bool p_italic, OXTSkiaTypefaceRef &r_typeface)
{
	bool t_success;
	t_success = true;
	
	OXTCustomFont *t_font;
	t_font = nil;
	if (t_success)
		t_success = OXTCustomFontListLookupFont(p_name, p_bold, p_italic, t_font);
	
	OXTAutoDataRef t_buffer;
	if (t_success)
		t_success = load_custom_font_file_into_buffer_from_path(t_font->path, &t_buffer);
	
	OXTSkiaTypefaceRef t_typeface;
	t_typeface = nil;
	if (t_success)
		t_success = OXTSkiaTypefaceCreateWithData(*t_buffer, t_typeface);
	
	if (t_success)
		r_typeface = t_typeface;
	
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

// The font as Android's own views take it
void *OXTFontTextGetHandle(OXTFontRef p_font, OXTFontStruct *p_struct)
{
	OXTStringRef t_name = OXTNameGetString(OXTFontGetName(p_font));
	bool t_bold = (OXTFontGetStyle(p_font) & kOXTFontStyleBold) != 0;
	bool t_italic = (OXTFontGetStyle(p_font) & kOXTFontStyleItalic) != 0;

	jobject t_typeface = nil;
	
	OXTCustomFont *t_font;
	if (OXTCustomFontListLookupFont(t_name, t_bold, t_italic, t_font))
	{
		OXTAutoStringRef t_font_path;
		if (!OXTStringFormat(&t_font_path, "%@%@", s_font_folder, t_font->path))
			return nullptr;
		OXTAndroidEngineCall("createTypefaceFromAsset", "ox", &t_typeface, *t_font_path);
	}

	return t_typeface;
}
////////////////////////////////////////////////////////////////////////////////

void *android_font_create(OXTStringRef name, uint32_t size, bool bold, bool italic)
{
	OXTSkiaFont *t_font = nil;
	
	if (OXTMemoryNew(t_font))
	{
		t_font -> typeface = nil;
		// MM-2012-03-06: Check to see if we have a custom font of the given style and name available
		if (!create_font_face_from_custom_font_name_and_style(name, bold, italic, t_font->typeface))
		{
			// AL-2014-09-10: [[ Bug 13335 ]] If the font does not exist, fall back to the default family
			//  but retain the styling.
			if (!OXTSkiaTypefaceCreateWithName(name, bold, italic, t_font->typeface))
				OXTSkiaTypefaceCreateWithName(nil, bold, italic, t_font->typeface);
		}
		
		OXTAssert(t_font->typeface != NULL);
		t_font->size = size;
	}
	
	return t_font;
}

void android_font_destroy(void *font)
{
	OXTSkiaFont *t_font = (OXTSkiaFont*)font;
	if (t_font != nil && t_font->typeface != nil)
		OXTSkiaTypefaceRelease(t_font->typeface);
	OXTMemoryDelete(font);
}

void android_font_get_metrics(void *font, float& a, float& d, float& leading, float& xheight)
{
	OXTSkiaFont *t_font = (OXTSkiaFont*)font;
	
	/* UNCHECKED */ OXTSkiaTypefaceGetMetrics(t_font->typeface, t_font->size, a, d, leading, xheight);
}

////////////////////////////////////////////////////////////////////////////////
