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

#ifndef	LNXFLST_H
#define	LNXFLST_H

#include "systemfonts.h"
#include "textlayout.h"

#include <pango/pangoft2.h>

// The fonts of Linux, which are Pango's
class MCLinuxFonts: public MCSystemFonts
{
public:
	~MCLinuxFonts(void) override;

	// False without Pango
	bool create(void);

	void make(MCNameRef p_name, uint2 p_size, uint2 p_style, bool p_printer, MCFontStruct& r_font) override;
	void unmake(MCFontStruct& p_font) override;

	NoSize nosize(void) const override { return kNoSizeIsASize; }

	bool listnames(MCStringRef p_type, MCListRef& r_names) override;
	bool listsizes(MCStringRef p_name, MCListRef& r_sizes) override;
	bool liststyles(MCStringRef p_name, uint2 p_size, MCListRef& r_styles) override;
	bool listfaces(MCStringRef p_name, MCListRef& r_faces) override;

	// What MCTextLayout does (lnxtextlayout.cpp). p_font is one of these fonts
	bool layouttext(const unichar_t *p_chars, uint32_t p_char_count, const MCFontStruct& p_font, MCTextLayoutCallback p_callback, void *p_context);

private:
	PangoFontFamily *findfamily(const char *p_name, PangoFontFamily **p_families, int p_count);
	PangoFontDescription *findface(const char *p_name);

	PangoContext *m_pango = nullptr;
	PangoLayout *m_layout = nullptr;
	PangoFontMap *m_font_map = nullptr;
};

#endif
