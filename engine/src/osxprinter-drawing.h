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

// What a card draws, on a printer of the Mac: the marks of a drawing (metacontext.h),
// drawn with Quartz. What Quartz isn't asked to do, it gets as a picture.

#ifndef __OXT_OSXPRINTER_DRAWING__
#define __OXT_OSXPRINTER_DRAWING__

#include "metacontext.h"
#include "printer.h"

class OXTQuartzMetaContext: public OXTMetaContext
{
public:
	OXTQuartzMetaContext(const OXTRectangle& p_rect, int p_width, int p_height);
	~OXTQuartzMetaContext(void);
	
	void render(PMPrintSession p_session, const OXTPrinterRectangle& p_src_rect, const OXTPrinterRectangle& p_dst_rect, bool p_color);

	// The page can be any that Quartz draws on, whose first point is at the bottom left
	void render(CGContextRef p_context, const OXTPrinterRectangle& p_src_rect, const OXTPrinterRectangle& p_dst_rect, bool p_color);

protected:
	void domark(OXTMark *p_mark);
	bool candomark(OXTMark *p_mark);
	
	bool begincomposite(const OXTRectangle &p_region, OXTGContextRef &r_context);
	void endcomposite(void);
	bool cancompositeclear(void);

private:
	// OXT-Beyond: the parts of domark
	void domark_stroke(const OXTMarkStroke *p_stroke);
	bool domark_pattern(const OXTMarkFill *p_fill, bool p_is_stroke);
	void domark_colour(const OXTMarkFill *p_fill, bool p_is_stroke);
	void domark_polygon(const OXTMarkPolygon& p_polygon, bool p_is_stroke);
	void domark_text_background(const OXTMarkText& p_text, OXTStringRef p_string);
	void domark_text(const OXTMarkText& p_text);
	void domark_rectangle(const OXTMarkRectangle& p_rectangle, bool p_is_stroke);
	void domark_round_rectangle(const OXTMarkRoundRectangle& p_rectangle, bool p_is_stroke);
	void domark_arc(const OXTMarkArc& p_arc, bool p_is_stroke);
	void domark_image(const OXTMarkImage& p_image);
	void domark_group(OXTMark *p_mark);

	bool m_color;
	
	int m_page_width, m_page_height;
	
	CGContextRef m_context;

	OXTGContextRef m_composite_context;
	OXTRectangle m_composite_rect;
};

#endif
