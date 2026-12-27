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

#ifndef __MC_FONT_LIST__
#define __MC_FONT_LIST__

class MCSystemFonts;

// The fonts that were asked for so far. Each is made once
class MCFontlist
{
public:
	// p_system goes with the list. nil if the system has no fonts
	explicit MCFontlist(MCSystemFonts *p_system);
	~MCFontlist(void);
	MCFontlist(const MCFontlist&) = delete;
	MCFontlist& operator = (const MCFontlist&) = delete;

	// nil only if the system has no fonts
	MCFontStruct *getfont(MCNameRef p_name, uint2 p_size, uint2 p_style, Boolean p_printer);
	// The font behind a handle that the system gave, named p_name, or as the font is for nil.
	// nil where no such handles come (MCSystemFonts::adopt)
	MCFontStruct *getfontbyhandle(MCSysFontHandle p_handle, MCNameRef p_name);

	// What a font was asked for with. False for one that is not in the list. The name is the
	// list's own
	bool getfontstructinfo(MCNameRef& r_name, uint2& r_size, uint2& r_style, Boolean& r_printer, const MCFontStruct *p_font) const;

	bool getfontnames(MCStringRef p_type, MCListRef& r_names);
	bool getfontsizes(MCStringRef p_name, MCListRef& r_sizes);
	bool getfontstyles(MCStringRef p_name, uint2 p_size, MCListRef& r_styles);
	bool getfontfaces(MCStringRef p_name, MCListRef& r_faces);

	MCSystemFonts *getsystem(void) const { return m_system; }

private:
	struct Entry;

	Entry *add(void);

	MCSystemFonts *m_system;
	Entry *m_first;
	Entry *m_last;
};

#endif
