/*                                                                     -*-c++-*-

Copyright (C) 2003-2015 LiveCode Ltd.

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

#include <SkPaint.h>
#include <SkTypeface.h>

#include "skiatypeface.h"
#include "systemfonts.h"

#include "em-util.h"
#include "em-font.h"

/* ================================================================
 * The fonts of a web page
 * ================================================================ */

class OXTEmscriptenFonts: public OXTSystemFonts
{
public:
	void make(OXTNameRef p_name, uint2 p_size, uint2 p_style, bool p_printer, OXTFontStruct& r_font) override;
	void unmake(OXTFontStruct& p_font) override;

	NoSize nosize(void) const override { return kNoSizeIsAnyOfTheStyle; }

	bool listnames(OXTStringRef p_type, OXTListRef& r_names) override;
	bool listsizes(OXTStringRef p_name, OXTListRef& r_sizes) override;
	bool liststyles(OXTStringRef p_name, uint2 p_size, OXTListRef& r_styles) override;
	bool listfaces(OXTStringRef p_name, OXTListRef& r_faces) override;
};

OXTSystemFonts *
OXTSystemFonts::open(void)
{
	return new (nothrow) OXTEmscriptenFonts;
}

void
OXTEmscriptenFonts::make(OXTNameRef p_name, uint2 p_size, uint2 p_style, bool p_printer, OXTFontStruct& r_font)
{
	OXTAutoStringRef t_name;
	OXTMust(OXTFontNameWithoutEncoding(p_name, &t_name));

	OXTSkiaFont *t_font = static_cast<OXTSkiaFont *>(OXTEmscriptenFontCreate(*t_name, p_size, (p_style & FA_WEIGHT) > 0x05, (p_style & FA_ITALIC) != 0));
	r_font.fid = (OXTSysFontHandle)t_font;
	r_font.typeface = t_font->typeface;
	r_font.synthetic_italic = t_font->synthetic_italic;
	OXTEmscriptenFontGetMetrics(t_font, r_font.m_ascent, r_font.m_descent, r_font.m_leading, r_font.m_xheight);
}

void
OXTEmscriptenFonts::unmake(OXTFontStruct& p_font)
{
	OXTEmscriptenFontDestroy(p_font.fid);
}

bool
OXTEmscriptenFonts::listnames(OXTStringRef p_type, OXTListRef& r_names)
{
	return OXTEmscriptenListFontFamilies(r_names);
}

/* All fonts are scalable on Emscripten, so return 0 */
bool
OXTEmscriptenFonts::listsizes(OXTStringRef p_name, OXTListRef& r_sizes)
{
	return OXTFontListAnySize(r_sizes);
}

bool
OXTEmscriptenFonts::liststyles(OXTStringRef p_name, uint2 p_size, OXTListRef& r_styles)
{
	return OXTEmscriptenListFontsForFamily(p_name, p_size, r_styles);
}

// OXT-Beyond: fontStyles(name, size, "faces"). This platform lists no faces
//   by name (fontNames("faces") gives its fontNames), so the list is empty.
bool
OXTEmscriptenFonts::listfaces(OXTStringRef p_name, OXTListRef& r_faces)
{
	r_faces = OXTValueRetain(kOXTEmptyList);
	return true;
}
