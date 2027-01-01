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

#include "customfont.h"

static OXTCustomFont *s_custom_font_list = nil;

bool OXTCustomFontListInitialize()
{
	s_custom_font_list = nil;

	return true;
}

void OXTCustomFontListFinalize()
{
	for (OXTCustomFont *t_font = s_custom_font_list; t_font != nil; )
	{
		OXTCustomFont *t_next_font;
		t_next_font = t_font->next;
		OXTCustomFontDelete(t_font);
		t_font = t_next_font;
	}
	s_custom_font_list = nil;
}

void OXTCustomFontDelete(OXTCustomFont *p_font)
{
	if (p_font != nil)
	{
		OXTValueRelease(p_font->path);
		OXTValueRelease(p_font->name);
		OXTValueRelease(p_font->family);
		OXTMemoryDelete(p_font);
	}
}

void OXTCustomFontListAddFont(OXTCustomFont *p_font)
{
	if (s_custom_font_list == nil)
		s_custom_font_list = p_font;
	else
	{
		OXTCustomFont *t_font = s_custom_font_list;
		while (t_font->next != nil)
			t_font = t_font->next;
		t_font->next = p_font;
	}
	p_font->next = nil;
}

/* OXT-Beyond: takes <p_font> out of the list, which then no longer owns
 * it; false when it is not in the list (em-font.cpp, for "stop using font
 * file") */
bool OXTCustomFontListRemoveFont(OXTCustomFont *p_font)
{
	OXTCustomFont **t_link = &s_custom_font_list;
	while (*t_link != nil && *t_link != p_font)
		t_link = &(*t_link)->next;
	if (*t_link == nil)
		return false;
	*t_link = p_font->next;
	p_font->next = nil;
	return true;
}

bool OXTCustomFontListGetNames(OXTStringRef& r_names)
{
	bool t_success;
	t_success = true;
	
	OXTAutoListRef t_list;
	if (!OXTListCreateMutable('\n', &t_list))
		return false;
	
	for (OXTCustomFont *t_font = s_custom_font_list; t_success && t_font != nil; t_font = t_font->next)
		t_success = OXTListAppend(*t_list, t_font->name);
	
	if (t_success)
		return OXTListCopyAsString(*t_list, r_names);
	
	return false;
}

bool OXTCustomFontListLookupFontByName(OXTStringRef p_name, OXTCustomFont* &r_font)
{
	for (OXTCustomFont *t_font = s_custom_font_list; t_font != nil; t_font = t_font->next)
	{
		if (OXTStringIsEqualTo(p_name, t_font->name, kOXTStringOptionCompareCaseless))
		{
			r_font = t_font;
			return true;
		}
	}

	return false;
}

bool OXTCustomFontListLookupFontByFamilyAndStyle(OXTStringRef p_family, bool p_bold, bool p_italic, OXTCustomFont* &r_font)
{
	/* OXT-Beyond: the font of the family that has the style, if there is one.
	 * Plain text had the first font of the family, whatever its style: in an
	 * Android app that is the first in the alphabet, such as Arimo-Bold.ttf. And
	 * text that is both bold and italic had the bold font if that came before
	 * the one that is both. */
	OXTCustomFontStyle t_style;
	if (p_bold)
		t_style = p_italic ? kOXTCustomFontStyleBoldItalic : kOXTCustomFontStyleBold;
	else
		t_style = p_italic ? kOXTCustomFontStyleItalic : kOXTCustomFontStyleRegular;

	OXTCustomFont *t_font_of_style;
	t_font_of_style = nil;
	for (OXTCustomFont *t_font = s_custom_font_list; t_font != nil; t_font = t_font->next)
		if (t_font->style == t_style && OXTStringIsEqualTo(p_family, t_font->family, kOXTStringOptionCompareCaseless) &&
			(t_font_of_style == nil || (t_style == kOXTCustomFontStyleRegular && t_font->distance_from_plain < t_font_of_style->distance_from_plain)))
			t_font_of_style = t_font;
	if (t_font_of_style != nil)
	{
		r_font = t_font_of_style;
		return true;
	}

	OXTCustomFont *t_closest_font;
	t_closest_font = nil;
	for (OXTCustomFont *t_font = s_custom_font_list; t_font != nil; t_font = t_font->next)
	{
		if (OXTStringIsEqualTo(p_family, t_font->family, kOXTStringOptionCompareCaseless))
		{
			if ((p_bold && p_italic && t_font->style == kOXTCustomFontStyleBoldItalic) || 
				(p_bold && t_font->style == kOXTCustomFontStyleBold) || 
				(p_italic && t_font->style == kOXTCustomFontStyleItalic))
			{
				r_font = t_font;
				return true;
			}
			else if (t_closest_font == nil)
				t_closest_font = t_font;
		}
	}

	if (t_closest_font != nil)
	{
		r_font = t_closest_font;
		return true;
	}

	return false;
}

bool OXTCustomFontListLookupFont(OXTStringRef p_name, bool p_bold, bool p_italic, OXTCustomFont* &r_font)
{
	OXTAutoStringRef t_styled_name;
	if (!OXTStringMutableCopy(p_name, &t_styled_name))
		return false;
	if (p_bold && !OXTStringAppend(*t_styled_name, OXTSTR(" Bold")))
		return false;
	if (p_italic && !OXTStringAppend(*t_styled_name, OXTSTR(" Italic")))
		return false;
	
	// First of all, attempt to look the font up by taking into account its name and style.
	// e.g. textFont:Arial textStyle:Bold - look for a font named Arial Bold.
	// This will fail for textFonts which include style information e.g. textFont:Arial textStyle:Bold will search for Arial Bold Bold
	if (OXTCustomFontListLookupFontByName(*t_styled_name, r_font))
		return true;
	
	// If no font found, look up based purely on the name.  This will solve cases where style
	// information is included in the name e.g. Arial Bold.
	if (p_bold || p_italic)
	{
		if (OXTCustomFontListLookupFontByName(p_name, r_font))
			return true;
	}
	
	// If we've still not found a matching font, look up based on the family and style.
	// This function will attempt to provide a closest match e.g. Arial Bold is requested but only Arial is installed.
	if (OXTCustomFontListLookupFontByFamilyAndStyle(p_name, p_bold, p_italic, r_font))
		return true;

	return false;
}

OXTCustomFontStyle OXTCustomFontListGetStylesForName(OXTStringRef p_name)
{
	OXTCustomFontStyle t_styles;
	t_styles = 0;
	
	for (OXTCustomFont *t_font = s_custom_font_list; t_font != nil; t_font = t_font->next)
	{
		if (OXTStringIsEqualTo(p_name, t_font->family, kOXTStringOptionCompareCaseless))
			t_styles |= t_font->style;
	}
	
	if (t_styles == 0)
	{
		OXTCustomFont *t_font = nil;
		if (OXTCustomFontListLookupFontByName(p_name, t_font))
			t_styles |= t_font->style;
	}
	
	return t_styles;
}
