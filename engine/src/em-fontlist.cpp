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
#include "mcio.h"

#include <SkPaint.h>
#include <SkTypeface.h>

#include "skiatypeface.h"
#include "systemfonts.h"

#include "em-util.h"
#include "em-font.h"

/* ================================================================
 * The fonts of a web page
 * ================================================================ */

class MCEmscriptenFonts: public MCSystemFonts
{
public:
	void make(MCNameRef p_name, uint2 p_size, uint2 p_style, bool p_printer, MCFontStruct& r_font) override;
	void unmake(MCFontStruct& p_font) override;

	NoSize nosize(void) const override { return kNoSizeIsAnyOfTheStyle; }

	bool listnames(MCStringRef p_type, MCListRef& r_names) override;
	bool listsizes(MCStringRef p_name, MCListRef& r_sizes) override;
	bool liststyles(MCStringRef p_name, uint2 p_size, MCListRef& r_styles) override;
	bool listfaces(MCStringRef p_name, MCListRef& r_faces) override;
};

MCSystemFonts *
MCSystemFonts::open(void)
{
	return new (nothrow) MCEmscriptenFonts;
}

void
MCEmscriptenFonts::make(MCNameRef p_name, uint2 p_size, uint2 p_style, bool p_printer, MCFontStruct& r_font)
{
	MCAutoStringRef t_name;
	/* UNCHECKED */ MCFontNameWithoutEncoding(p_name, &t_name);

	MCSkiaFont *t_font = static_cast<MCSkiaFont *>(MCEmscriptenFontCreate(*t_name, p_size, (p_style & FA_WEIGHT) > 0x05, (p_style & FA_ITALIC) != 0));
	r_font.fid = (MCSysFontHandle)t_font;
	r_font.typeface = t_font->typeface;
	r_font.synthetic_italic = t_font->synthetic_italic;
	MCEmscriptenFontGetMetrics(t_font, r_font.m_ascent, r_font.m_descent, r_font.m_leading, r_font.m_xheight);
}

void
MCEmscriptenFonts::unmake(MCFontStruct& p_font)
{
	MCEmscriptenFontDestroy(p_font.fid);
}

bool
MCEmscriptenFonts::listnames(MCStringRef p_type, MCListRef& r_names)
{
	return MCEmscriptenListFontFamilies(r_names);
}

/* All fonts are scalable on Emscripten, so return 0 */
bool
MCEmscriptenFonts::listsizes(MCStringRef p_name, MCListRef& r_sizes)
{
	return MCFontListAnySize(r_sizes);
}

bool
MCEmscriptenFonts::liststyles(MCStringRef p_name, uint2 p_size, MCListRef& r_styles)
{
	return MCEmscriptenListFontsForFamily(p_name, p_size, r_styles);
}

// OXT-Beyond: fontStyles(name, size, "faces"). This platform lists no faces
//   by name (fontNames("faces") gives its fontNames), so the list is empty.
bool
MCEmscriptenFonts::listfaces(MCStringRef p_name, MCListRef& r_faces)
{
	r_faces = MCValueRetain(kMCEmptyList);
	return true;
}
