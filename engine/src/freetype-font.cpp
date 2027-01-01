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
#include <freetype/ttnameid.h>
#include <freetype/tttables.h>

#include <stdlib.h>

#include "freetype-font.h"

// OXT-Beyond: a font can have each of its names in more than one encoding and
//   language. The engine took the one that a Mac used before OS X, which many
//   fonts of these years have not: they were not used at all. It is still the
//   first that is taken, so that a font has the name that it had.
//   Returns how good a name is to have: the higher, the better, and 0 for one
//   that cannot be read.
static int OXTFreeTypeRateName(const FT_SfntName& p_name)
{
	switch (p_name.platform_id)
	{
		case TT_PLATFORM_MACINTOSH:
			if (p_name.encoding_id != TT_MAC_ID_ROMAN || p_name.language_id != TT_MAC_LANGID_ENGLISH)
				return 0;
			// (MacRoman is not the native encoding here, so the name is only
			// right if all of it is ASCII)
			for (FT_UInt i = 0; i < p_name.string_len; i++)
				if (p_name.string[i] >= 0x80)
					return 1;
			return 6;

		case TT_PLATFORM_MICROSOFT:
			if (p_name.string_len < 2)
				return 0;
			if (p_name.encoding_id != TT_MS_ID_SYMBOL_CS && p_name.encoding_id != TT_MS_ID_UNICODE_CS && p_name.encoding_id != TT_MS_ID_UCS_4)
				return 0;
			if (p_name.language_id == TT_MS_LANGID_ENGLISH_UNITED_STATES)
				return 5;
			return (p_name.language_id & 0x3ff) == (TT_MS_LANGID_ENGLISH_UNITED_STATES & 0x3ff) ? 4 : 2;

		case TT_PLATFORM_APPLE_UNICODE:
			return p_name.string_len < 2 ? 0 : 3;
	}
	return 0;
}

// The name of a font that has p_id in its table (TT_NAME_ID_FULL_NAME and so
// on); false if it has none
static bool OXTFreeTypeGetName(FT_Face p_face, FT_UShort p_id, OXTStringRef& r_name)
{
	int t_rating = 0;
	FT_SfntName t_name = {};
	for (FT_UInt i = 0; i < FT_Get_Sfnt_Name_Count(p_face); i++)
	{
		FT_SfntName t_this_name;
		if (FT_Get_Sfnt_Name(p_face, i, &t_this_name) != 0 || t_this_name.name_id != p_id || t_this_name.string_len == 0)
			continue;
		int t_this_rating = OXTFreeTypeRateName(t_this_name);
		if (t_this_rating > t_rating)
		{
			t_name = t_this_name;
			t_rating = t_this_rating;
		}
	}

	return t_rating != 0 &&
		OXTStringCreateWithBytes(t_name.string, t_name.string_len, t_name.platform_id == TT_PLATFORM_MACINTOSH ? kOXTStringEncodingNative : kOXTStringEncodingUTF16BE, false, r_name);
}

// How far the looks of a font are from those of plain text: its weight, its
// width and its slant
static uint32_t OXTFreeTypeGetDistanceFromPlain(FT_Face p_face)
{
	uint32_t t_distance = 0;
	const TT_OS2 *t_os2 = static_cast<const TT_OS2 *>(FT_Get_Sfnt_Table(p_face, FT_SFNT_OS2));
	if (t_os2 != nil && t_os2->version != 0xffff)
		t_distance = abs(t_os2->usWeightClass - 400) + 100 * abs(t_os2->usWidthClass - 5);
	if ((p_face->style_flags & FT_STYLE_FLAG_ITALIC) != 0)
		t_distance += 1000;
	return t_distance;
}

bool OXTFreeTypeGetFontInfoFromData(FT_Library p_library, OXTDataRef p_data, OXTStringRef &r_name, OXTStringRef &r_family, OXTCustomFontStyle &r_style, uint32_t &r_distance_from_plain)
{
	bool t_success = true;

	FT_Face t_font_face;
	t_font_face = nil;
	if (t_success)
		t_success = FT_New_Memory_Face(p_library, (FT_Byte *)OXTDataGetBytePtr(p_data), OXTDataGetLength(p_data), 0, &t_font_face) == 0;

	// (FreeType takes the family's name from the first of these three that the
	// font has, and has a "?" for each of its letters that ASCII has not)
	OXTAutoStringRef t_family;
	if (t_success)
	{
		const char *t_family_name = t_font_face->family_name;
		if ((t_family_name != nil && strchr(t_family_name, '?') == nil) ||
			!(OXTFreeTypeGetName(t_font_face, TT_NAME_ID_WWS_FAMILY, &t_family) ||
			  OXTFreeTypeGetName(t_font_face, TT_NAME_ID_TYPOGRAPHIC_FAMILY, &t_family) ||
			  OXTFreeTypeGetName(t_font_face, TT_NAME_ID_FONT_FAMILY, &t_family)))
			t_success = OXTStringCreateWithCString(t_family_name, &t_family);
	}
	
	uint32_t t_style = 0;
	if (t_success)
	{
		if (t_font_face->style_name == nil)
			t_style = kOXTCustomFontStyleRegular;
		else if (OXTCStringEqualCaseless(t_font_face->style_name, "bold"))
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
		t_success = OXTFreeTypeGetName(t_font_face, TT_NAME_ID_FULL_NAME, &t_name);
	
	if (t_success)
	{
		r_name = t_name.Take();
		r_family = t_family.Take();
		r_style = t_style;
		r_distance_from_plain = OXTFreeTypeGetDistanceFromPlain(t_font_face);
	}
	
	if (t_font_face != nil)
		FT_Done_Face(t_font_face);
	
	return t_success;
}
