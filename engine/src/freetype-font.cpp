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
#include <foundation-auto.h>

#include "foundation-legacy.h"
#include "customfont.h"

#include <ft2build.h>
#include FT_FREETYPE_H
#include <freetype/ftsnames.h>

#include "freetype-font.h"

bool OXTFreeTypeGetFontInfoFromData(FT_Library p_library, OXTDataRef p_data, OXTStringRef &r_name, OXTStringRef &r_family, OXTCustomFontStyle &r_style)
{
	bool t_success = true;

	FT_Face t_font_face;
	t_font_face = nil;
	if (t_success)
		t_success = FT_New_Memory_Face(p_library, (FT_Byte *)OXTDataGetBytePtr(p_data), OXTDataGetLength(p_data), 0, &t_font_face) == 0;

	OXTAutoStringRef t_family;
	if (t_success)
		t_success = OXTStringCreateWithCString(t_font_face->family_name, &t_family);
	
	uint32_t t_style = 0;
	if (t_success)
	{
		if (OXTCStringEqualCaseless(t_font_face->style_name, "bold"))
			t_style = kOXTCustomFontStyleBold;
		else if (OXTCStringEqualCaseless(t_font_face->style_name, "italic"))
			t_style = kOXTCustomFontStyleItalic;
		else if (OXTCStringEqualCaseless(t_font_face->style_name, "bold italic"))
			t_style = kOXTCustomFontStyleBoldItalic;
		else
			t_style = kOXTCustomFontStyleRegular;
	}
	
	OXTAutoStringRef t_name;
	if (t_success)
	{
		FT_SfntName t_sft_name;
		for (uint32_t i = 0; i < FT_Get_Sfnt_Name_Count(t_font_face); i++)
		{
			// Attempt to fetch the name of the font.  The name is name id 4 as defined in https://developer.apple.com/fonts/TTRefMan/RM06/Chap6name.html
			// It appears that the platform to use here is 1 (Macintosh according to the spec).
			FT_Get_Sfnt_Name(t_font_face, i, &t_sft_name);
			if (t_sft_name.name_id == 4 && t_sft_name.platform_id == 1 && t_sft_name.encoding_id == 0 && t_sft_name.language_id == 0 && t_sft_name.string_len != 0)
			{
				t_success = OXTStringCreateWithNativeChars((char_t *)t_sft_name.string, t_sft_name.string_len, &t_name);
				break;
			}
		}
	}
	
	if (t_success)
		t_success = t_name.IsSet();
	
	if (t_success)
	{
		r_name = t_name.Take();
		r_family = t_family.Take();
		r_style = t_style;
	}
	
	if (t_font_face != nil)
		FT_Done_Face(t_font_face);
	
	return t_success;
}
