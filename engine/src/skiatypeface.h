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

#ifndef __OXT_SKIA_TYPEFACE__
#define __OXT_SKIA_TYPEFACE__

struct __OXTSkiaTypeface;
typedef __OXTSkiaTypeface *OXTSkiaTypefaceRef;

struct OXTSkiaFont
{
	uint32_t size;
	OXTSkiaTypefaceRef typeface;
	/* OXT-Beyond: italic was asked for and the typeface is upright, so the
	 * text is drawn slanted (OXTGFont's synthetic_italic). Set by the web
	 * engine only (em-font.cpp). */
	bool synthetic_italic = false;
};

bool OXTSkiaTypefaceCreateWithData(OXTDataRef p_data, OXTSkiaTypefaceRef &r_typeface);
bool OXTSkiaTypefaceCreateWithName(OXTStringRef p_name, bool p_bold, bool p_italic, OXTSkiaTypefaceRef &r_typeface);
void OXTSkiaTypefaceRelease(OXTSkiaTypefaceRef p_typeface);
/* OXT-Beyond: whether the typeface is an italic or oblique face */
bool OXTSkiaTypefaceIsItalic(OXTSkiaTypefaceRef p_typeface);
bool OXTSkiaTypefaceGetMetrics(OXTSkiaTypefaceRef p_typeface, uint32_t p_size, float &r_ascent, float &r_descent, float& r_leading, float& r_xheight);

#endif
