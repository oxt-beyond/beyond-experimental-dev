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

//
// The fonts of the Mac
//

#include "osxprefix.h"
#include "osxprefix-legacy.h"

#include "globdefs.h"
#include "filedefs.h"
#include "parsedef.h"
#include "objdefs.h"


#include "util.h"
#include "globals.h"
#include "osspec.h"

#include "systemfonts.h"

extern void *coretext_font_create_with_name_size_and_style(OXTStringRef p_name, uint32_t p_size, bool p_bold, bool p_italic);
extern bool coretext_font_destroy(void *p_font);
extern bool coretext_font_get_metrics(void *p_font, float& r_ascent, float& r_descent, float& r_leading, float& r_xheight);
extern bool coretext_get_font_names(OXTListRef &r_names);
extern bool core_text_get_font_styles(OXTStringRef p_name, uint32_t p_size, OXTListRef &r_styles);
extern bool coretext_get_font_face_names(OXTListRef &r_names);
extern bool coretext_get_font_faces(OXTStringRef p_name, OXTListRef &r_faces);
extern void coretext_get_font_name(void *p_font, OXTNameRef& r_name);
extern uint32_t coretext_get_font_size(void *p_font);

////////////////////////////////////////////////////////////////////////////////

class OXTMacFonts: public OXTSystemFonts
{
public:
	void make(OXTNameRef p_name, uint2 p_size, uint2 p_style, bool p_printer, OXTFontStruct& r_font) override;
	void unmake(OXTFontStruct& p_font) override;
	bool adopt(OXTSysFontHandle p_handle, OXTNameRef p_name, OXTNewAutoNameRef& r_name, uint2& r_size, uint2& r_style, OXTFontStruct& r_font) override;

	bool listnames(OXTStringRef p_type, OXTListRef& r_names) override;
	bool listsizes(OXTStringRef p_name, OXTListRef& r_sizes) override;
	bool liststyles(OXTStringRef p_name, uint2 p_size, OXTListRef& r_styles) override;
	bool listfaces(OXTStringRef p_name, OXTListRef& r_faces) override;
};

OXTSystemFonts *OXTSystemFonts::open(void)
{
	return new (nothrow) OXTMacFonts;
}

////////////////////////////////////////////////////////////////////////////////

static void set_handle(OXTFontStruct& x_font, OXTSysFontHandle p_handle)
{
	x_font . fid = p_handle;
	x_font . typeface = p_handle;
	coretext_font_get_metrics(p_handle, x_font . m_ascent, x_font . m_descent, x_font . m_leading, x_font . m_xheight);
}

void OXTMacFonts::make(OXTNameRef p_name, uint2 p_size, uint2 p_style, bool p_printer, OXTFontStruct& r_font)
{
	OXTAutoStringRef t_name;
	OXTMust(OXTFontNameWithoutEncoding(p_name, &t_name));
	
	// MM-2014-06-02: [[ CoreText ]] Updated to use core text fonts.
	set_handle(r_font, (OXTSysFontHandle)coretext_font_create_with_name_size_and_style(*t_name, p_size, (p_style & FA_WEIGHT) > 0x05, (p_style & FA_ITALIC) != 0));
}

void OXTMacFonts::unmake(OXTFontStruct& p_font)
{
	// MM-2014-06-02: [[ CoreText ]] Updated to use core text fonts.
	coretext_font_destroy(p_font . fid);
}

// (the handles of the system's own fonts are kept by mac-theme.mm)
bool OXTMacFonts::adopt(OXTSysFontHandle p_handle, OXTNameRef p_name, OXTNewAutoNameRef& r_name, uint2& r_size, uint2& r_style, OXTFontStruct& r_font)
{
	if (p_name == nil)
		coretext_get_font_name(p_handle, &r_name);
	else
		r_name = p_name;
	
	r_size = coretext_get_font_size(p_handle);
	r_style = FA_DEFAULT_STYLE | FA_SYSTEM_FONT;
	
	r_font . size = r_size;
	set_handle(r_font, p_handle);
	return true;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTMacFonts::listnames(OXTStringRef p_type, OXTListRef& r_names)
{
    // OXT-Beyond: fontNames("faces") (coretextfonts.mm); any other type is
    //   as it was
    if (OXTStringIsEqualToCString(p_type, "faces", kOXTCompareCaseless))
        return coretext_get_font_face_names(r_names);

    // MM-2014-06-02: [[ CoreText ]] Updated to use core text routines.
    return coretext_get_font_names(r_names);
}

bool OXTMacFonts::listfaces(OXTStringRef p_name, OXTListRef& r_faces)
{
    return coretext_get_font_faces(p_name, r_faces);
}

bool OXTMacFonts::listsizes(OXTStringRef p_name, OXTListRef& r_sizes)
{
    // MM-2014-06-02: [[ CoreText ]] Assume all core text fonts are scaleable.
	r_sizes = OXTValueRetain(kOXTEmptyList);
	return true;
}

bool OXTMacFonts::liststyles(OXTStringRef p_name, uint2 p_size, OXTListRef& r_styles)
{
    // MM-2014-06-02: [[ CoreText ]] Updated to use core text routines.
    return core_text_get_font_styles(p_name, p_size, r_styles);
}
