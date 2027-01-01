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

#ifndef __OXT_CUSTOMFONT_H__
#define __OXT_CUSTOMFONT_H__

typedef uint32_t OXTCustomFontStyle;
enum
{
	kOXTCustomFontStyleRegular = 1 << 0,
	kOXTCustomFontStyleBold = 1 << 1,
	kOXTCustomFontStyleItalic = 1 << 2,
	kOXTCustomFontStyleBoldItalic = 1 << 3
};

typedef bool (*OXTCustomFontLoadTypefaceCallback(void *p_context, void *&r_typeface));

struct OXTCustomFont {
	OXTStringRef path;
	OXTStringRef name;
	OXTStringRef family;
	OXTCustomFontStyle style;
	/* OXT-Beyond: how far its looks are from those of plain text, for a family
	 * with more than one font that is neither bold nor italic (a light and a
	 * black one, for example) */
	uint32_t distance_from_plain;

	OXTCustomFont *next;
};

bool OXTCustomFontListInitialize();
void OXTCustomFontListFinalize();

void OXTCustomFontDelete(OXTCustomFont* p_custom_font);

void OXTCustomFontListAddFont(OXTCustomFont *p_font);
/* OXT-Beyond: takes a font out of the list (customfont.cpp) */
bool OXTCustomFontListRemoveFont(OXTCustomFont *p_font);
bool OXTCustomFontListLookupFontByName(OXTStringRef p_name, OXTCustomFont* &r_font);
bool OXTCustomFontListLookupFontByFamilyAndStyle(OXTStringRef p_family, bool p_bold, bool p_italic, OXTCustomFont* &r_font);
bool OXTCustomFontListLookupFont(OXTStringRef p_name, bool p_bold, bool p_italic, OXTCustomFont* &r_font);

bool OXTCustomFontListGetNames(OXTStringRef& r_names);
OXTCustomFontStyle OXTCustomFontListGetStylesForName(OXTStringRef p_name);

#endif // __OXT_CUSTOMFONT_H__
