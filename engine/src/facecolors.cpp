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
   Seth Morrow (2026), Tom Perry (2026) and Emily-Elizabeth Howard (2026);
   its Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "graphic.h"
#include "util.h"

#include "globals.h"

////////////////////////////////////////////////////////////////////////////////

// What the words of a control can be on, where that is not simply a color of its own: the fill of a
// graphic. The other one is the face that is drawn for a button, by the Mac (mac-facecolors.cpp)
// and by the engine in a web page (em-facecolors.cpp).

// OXT-Beyond: where the middle of p_part, half as wide and half as high, is in
// a rectangle with round corners (add_legacy_rounded_rectangle in
// graphicscontext.cpp): 1 when it is all on its fill; 2, 4, 8 or 16 when one
// of the corners cuts all of it off; and a sum of these when it is on an edge
static uint4 OXTGraphicGetRoundedPart(const OXTRectangle &p_rect, uint2 p_round_radius, const OXTRectangle &p_part)
{
	// (each corner is a quarter of an ellipse, t_across by t_down)
	double t_across = OXTU_min(p_rect . width, p_round_radius) / 2.0;
	double t_down = OXTU_min(p_rect . height, p_round_radius) / 2.0;
	uint4 t_found = 0;
	for (uint2 i = 0; i < 4; i++)
	{
		double t_x = p_part . x + p_part . width * ((i & 1) != 0 ? 0.75 : 0.25) - (p_rect . x + p_rect . width / 2.0);
		double t_y = p_part . y + p_part . height * ((i & 2) != 0 ? 0.75 : 0.25) - (p_rect . y + p_rect . height / 2.0);
		double t_in_x = fabs(t_x) - (p_rect . width / 2.0 - t_across);
		double t_in_y = fabs(t_y) - (p_rect . height / 2.0 - t_down);
		if (t_in_x <= 0 || t_in_y <= 0 ||
		    (t_in_x * t_in_x) / (t_across * t_across) + (t_in_y * t_in_y) / (t_down * t_down) <= 1)
			t_found |= 1;
		else
			t_found |= 2 << ((t_x > 0 ? 1 : 0) + (t_y > 0 ? 2 : 0));
	}
	return t_found;
}

// OXT-Beyond: whether p_part, a part of this graphic's rect, is all on the
// graphic's fill (r_filled), or on nothing that the graphic draws. A line or a
// border of 2 pixels or less that crosses it does not count, nor does the
// graphic's name. False when it is neither, or cannot be told without the
// shape's points: a gradient, a filled shape that is not a rectangle, and a
// thicker line. A round corner can cut off as much as a circle's does, and
// words are in the middle of a control, so there the middle of p_part counts
bool OXTGraphic::getfillon(const OXTRectangle &p_part, bool &r_filled)
{
	uint2 t_style = getstyleint(flags);
	bool t_rectangle = t_style == F_G_RECTANGLE || t_style == F_ROUNDRECT;
	uint2 t_edge = linesize + ((flags & F_SHOW_BORDER) != 0 ? borderwidth : 0);
	if (t_edge > 2 && (!t_rectangle || !OXTU_rect_in_rect(p_part, OXTU_reduce_rect(rect, t_edge))))
		return false;
	r_filled = (flags & F_OPAQUE) != 0 && t_style != F_LINE;
	if (r_filled && t_style == F_ROUNDRECT)
	{
		uint4 t_where = OXTGraphicGetRoundedPart(rect, roundradius, p_part);
		if (t_where == 1 && t_edge > 2)
			t_where |= OXTGraphicGetRoundedPart(OXTU_reduce_rect(rect, t_edge), roundradius, p_part);
		if (t_where != 1)
		{
			r_filled = false;
			return (t_where & (t_where - 1)) == 0;
		}
	}
	return !r_filled || (t_rectangle && m_fill_gradient == NULL);
}

////////////////////////////////////////////////////////////////////////////////
