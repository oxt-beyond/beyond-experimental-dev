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
#include "parsedef.h"
#include "objdefs.h"


#include "font.h"
#include "util.h"
#include "globals.h"

#include "skiatypeface.h"
#include "systemfonts.h"

extern void *android_font_create(OXTStringRef name, uint32_t size, bool bold, bool italic);
extern void android_font_destroy(void *font);
extern void android_font_get_metrics(void *font, float& a, float& d, float& leading, float& xheight);

extern bool OXTSystemListFontFamilies(OXTListRef& r_names);
extern bool OXTSystemListFontsForFamily(OXTStringRef p_family, uint32_t p_size, OXTListRef& r_styles);

////////////////////////////////////////////////////////////////////////////////

// The fonts of Android

class OXTAndroidFonts: public OXTSystemFonts
{
public:
	void make(OXTNameRef p_name, uint2 p_size, uint2 p_style, bool p_printer, OXTFontStruct& r_font) override;
	void unmake(OXTFontStruct& p_font) override;

	bool listnames(OXTStringRef p_type, OXTListRef& r_names) override;
	bool listsizes(OXTStringRef p_name, OXTListRef& r_sizes) override;
	bool liststyles(OXTStringRef p_name, uint2 p_size, OXTListRef& r_styles) override;
	bool listfaces(OXTStringRef p_name, OXTListRef& r_faces) override;
};

OXTSystemFonts *OXTSystemFonts::open(void)
{
	return new (nothrow) OXTAndroidFonts;
}

void OXTAndroidFonts::make(OXTNameRef p_name, uint2 p_size, uint2 p_style, bool p_printer, OXTFontStruct& r_font)
{
	OXTAutoStringRef t_name;
	OXTMust(OXTFontNameWithoutEncoding(p_name, &t_name));
	
	OXTSkiaFont *t_font;
	t_font = static_cast<OXTSkiaFont *>(android_font_create(*t_name, p_size, (p_style & FA_WEIGHT) > 0x05, (p_style & FA_ITALIC) != 0));
	r_font . fid = (OXTSysFontHandle)t_font;
	r_font . typeface = t_font -> typeface;
	r_font . synthetic_italic = t_font -> synthetic_italic;
	android_font_get_metrics(t_font, r_font . m_ascent, r_font . m_descent, r_font . m_leading, r_font . m_xheight);
}

void OXTAndroidFonts::unmake(OXTFontStruct& p_font)
{
	android_font_destroy(p_font . fid);
}

bool OXTAndroidFonts::listnames(OXTStringRef p_type, OXTListRef& r_names)
{
	return OXTSystemListFontFamilies(r_names);
}

bool OXTAndroidFonts::listsizes(OXTStringRef p_name, OXTListRef& r_sizes)
{
	// MW-2013-03-14: [[ Bug 10744 ]] All fonts are scalable on mobile - so return 0.
	return OXTFontListAnySize(r_sizes);
}

bool OXTAndroidFonts::liststyles(OXTStringRef p_name, uint2 p_size, OXTListRef& r_styles)
{
	return OXTSystemListFontsForFamily(p_name, p_size, r_styles);
}

// OXT-Beyond: fontStyles(name, size, "faces"). This platform lists no faces
//   by name (fontNames("faces") gives its fontNames), so the list is empty.
bool OXTAndroidFonts::listfaces(OXTStringRef p_name, OXTListRef& r_faces)
{
	r_faces = OXTValueRetain(kOXTEmptyList);
	return true;
}
