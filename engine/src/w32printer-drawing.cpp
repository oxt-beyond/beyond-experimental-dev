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

// What a card draws, on a printer of Windows: lines, shapes, text and pictures, drawn
// with GDI.

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "image.h"
#include "imagelist.h"
#include "util.h"
#include "graphics_util.h"
#include "font.h"
#include "path.h"
#include "pathprivate.h"

#include "w32dc.h"
#include "w32printer-drawing.h"
#include "nomemory.h"

///////////////////////////////////////////////////////////////////////////////

extern bool OXTGImageSplitHBITMAPWithMask(HDC p_dc, OXTGImageRef p_image, HBITMAP &r_bitmap, HBITMAP &r_mask);
extern bool create_temporary_dib(HDC p_dc, uint4 p_width, uint4 p_height, HBITMAP& r_bitmap, void*& r_bits);

///////////////////////////////////////////////////////////////////////////////

OXTGDIMetaContext::OXTGDIMetaContext(const OXTRectangle& p_page)
	: OXTMetaContext(p_page)
{
}

OXTGDIMetaContext::~OXTGDIMetaContext(void)
{
}

void OXTGDIMetaContext::render(HDC p_dc, const OXTPrinterRectangle& p_src_rect, const OXTPrinterRectangle& p_dst_rect)
{
	// OXT-Beyond: nothing of a card, or a card made as small as nothing, leaves the page as it
	//   is. (GDI takes no such scale, and keeps the one of the card before.)
	if (OXTPrinterRectangleIsEmpty(p_src_rect) || OXTPrinterRectangleIsEmpty(p_dst_rect))
		return;

	m_dc = p_dc;

	int32_t t_dpi_x, t_dpi_y;
	t_dpi_x = GetDeviceCaps(m_dc, LOGPIXELSX);
	t_dpi_y = GetDeviceCaps(m_dc, LOGPIXELSY);

	int32_t t_origin_x, t_origin_y;
	t_origin_x = GetDeviceCaps(m_dc, PHYSICALOFFSETX);
	t_origin_y = GetDeviceCaps(m_dc, PHYSICALOFFSETY);

	int32_t t_width, t_height;
	t_width = GetDeviceCaps(m_dc, PHYSICALWIDTH);
	t_height = GetDeviceCaps(m_dc, PHYSICALHEIGHT);

	int32_t t_device_left, t_device_top, t_device_right, t_device_bottom;
	t_device_left = (int32_t)floor(p_dst_rect . left * t_dpi_x / 72.0) - t_origin_x;
	t_device_top = (int32_t)floor(p_dst_rect . top * t_dpi_y / 72.0) - t_origin_y;
	t_device_right = (int32_t)floor(p_dst_rect . right * t_dpi_x / 72.0) - t_origin_x;
	t_device_bottom = (int32_t)floor(p_dst_rect . bottom * t_dpi_y / 72.0) - t_origin_y;

	int32_t t_logical_left, t_logical_top, t_logical_right, t_logical_bottom;
	t_logical_left = (int32_t)floor(p_src_rect . left);
	t_logical_top = (int32_t)floor(p_src_rect . top);
	t_logical_right = (int32_t)floor(p_src_rect . right);
	t_logical_bottom = (int32_t)floor(p_src_rect . bottom);

	SetMapMode(m_dc, MM_ANISOTROPIC);
	SetTextAlign(m_dc, TA_LEFT | TA_BASELINE);
	SetWindowOrgEx(m_dc, t_logical_left, t_logical_top, NULL);
	SetWindowExtEx(m_dc, t_logical_right - t_logical_left, t_logical_bottom - t_logical_top, NULL);
	SetViewportOrgEx(m_dc, t_device_left, t_device_top, NULL);
	SetViewportExtEx(m_dc, t_device_right - t_device_left, t_device_bottom - t_device_top, NULL);

	execute();
}

static inline DWORD colour_to_pixel(const OXTColor& p_colour)
{
	return RGB(p_colour . red >> 8, p_colour . green >> 8, p_colour . blue >> 8);
}

// OXT-Beyond: how many dashes and gaps a pen has for a line, and how many it can have. An odd
//   number of them goes round twice: after a gap comes a dash.
#define MAX_DASHES 16

static uint32_t count_dashes(const OXTMarkStroke *p_stroke)
{
	uint32_t t_count;
	t_count = p_stroke -> dash . length;
	return t_count % 2 == 0 ? t_count : 2 * t_count;
}

// OXT-Beyond: adds what a path has to the one that the device has begun, with its ordinates
//   shifted to the right by p_shift
static void OXTGDIAddPath(HDC p_dc, const uint1 *p_commands, uint32_t p_command_count, const int4 *p_ordinates, int p_shift)
{
	POINT t_points[3], t_first, t_last;
	t_first . x = t_first . y = 0;
	t_last = t_first;

	const int4 *t_next;
	t_next = p_ordinates;
	auto t_fetch = [&](int p_count)
	{
		for(int i = 0; i < p_count; i++, t_next += 2)
		{
			t_points[i] . x = t_next[0] >> p_shift;
			t_points[i] . y = t_next[1] >> p_shift;
		}
	};

	for(uint32_t i = 0; i < p_command_count; i++)
		switch(p_commands[i])
		{
		case PATH_COMMAND_MOVE_TO:
			t_fetch(1);
			MoveToEx(p_dc, t_points[0] . x, t_points[0] . y, NULL);
			t_first = t_last = t_points[0];
			break;
		case PATH_COMMAND_LINE_TO:
			t_fetch(1);
			LineTo(p_dc, t_points[0] . x, t_points[0] . y);
			t_last = t_points[0];
			break;
		case PATH_COMMAND_CUBIC_TO:
			t_fetch(3);
			PolyBezierTo(p_dc, t_points, 3);
			t_last = t_points[2];
			break;
		case PATH_COMMAND_QUADRATIC_TO:
			t_fetch(2);
			t_points[2] = t_points[1];
			t_points[1] . x = t_points[2] . x + 2 * (t_points[0] . x - t_points[2] . x) / 3;
			t_points[1] . y = t_points[2] . y + 2 * (t_points[0] . y - t_points[2] . y) / 3;
			t_points[0] . x = t_last . x + 2 * (t_points[0] . x - t_last . x) / 3;
			t_points[0] . y = t_last . y + 2 * (t_points[0] . y - t_last . y) / 3;
			PolyBezierTo(p_dc, t_points, 3);
			t_last = t_points[2];
			break;
		case PATH_COMMAND_CLOSE:
			CloseFigure(p_dc);
			t_last = t_first;
			break;
		default:
			break;
		}
}

// OXT-Beyond: the units of a path are this many times smaller than those of everything else,
//   which is a shift by so much
#define PATH_SCALE 256
#define PATH_SHIFT 8

// OXT-Beyond: where a mark lies that has bounds, and by how much its shape is smaller than
//   that. (The mark stays as it is, for the picture of something above it that this printer
//   can't draw.)
static OXTRectangle OXTGDIGetBounds(const OXTMark *p_mark, uint2& r_inset)
{
	switch(p_mark -> type)
	{
	case MARK_TYPE_RECTANGLE:
		r_inset = p_mark -> rectangle . inset;
		return p_mark -> rectangle . bounds;
	case MARK_TYPE_ROUND_RECTANGLE:
		r_inset = p_mark -> round_rectangle . inset;
		return p_mark -> round_rectangle . bounds;
	case MARK_TYPE_ARC:
		r_inset = p_mark -> arc . inset;
		return p_mark -> arc . bounds;
	default:
		r_inset = 0;
		return OXTRectangleMake(0, 0, 0, 0);
	}
}

// OXT-Beyond: the first dot of the printer at or behind an ordinate of a path
static int4 OXTGDIDotOfOrdinate(int4 p_ordinate, int32_t p_window_origin, int32_t p_window_extent, int32_t p_viewport_origin, int32_t p_viewport_extent)
{
	int64_t t_dots, t_scale;
	t_dots = ((int64_t)p_ordinate - (int64_t)p_window_origin * PATH_SCALE) * p_viewport_extent;
	t_scale = (int64_t)p_window_extent * PATH_SCALE;
	if (t_scale < 0)
		t_dots = -t_dots, t_scale = -t_scale;
	return (int4)(t_dots / t_scale + (t_dots % t_scale > 0 ? 1 : 0)) + p_viewport_origin;
}

// OXT-Beyond: adds a shape that has bounds to the path that the device has begun, where the
//   screen has it. If p_on_dots, its points are moved to the dots of the printer: a box has
//   the dots from its left and top edges up to those before its right and bottom ones, and
//   this is what GDI's own function for it tells a printer that draws no dots, as one that
//   makes a PDF.
static void OXTGDIAddShape(HDC p_dc, const OXTMark *p_mark, bool p_on_dots)
{
	uint2 t_inset;
	OXTRectangle t_bounds;
	t_bounds = OXTGDIGetBounds(p_mark, t_inset);
	// (as the pen has it for a line that is not two units wide)
	if (p_mark -> stroke != NULL && p_mark -> stroke -> width < 2)
		t_inset = 1;
	// (There is something of a shape, however wide its line is. An odd number is the most that
	// can be taken from its smaller side.)
	int32_t t_most;
	t_most = OXTMin((int32_t)t_bounds . width, (int32_t)t_bounds . height);
	if (t_inset > t_most)
		t_inset = (uint2)t_most;
	if (t_inset == t_most && t_inset != 0 && t_inset % 2 == 0)
		t_inset -= 1;

	// (what is left of an odd one is half a unit on each side)
	bool t_adjust;
	t_adjust = t_inset % 2 != 0;
	t_inset /= 2;
	t_bounds = OXTRectangleMake(t_bounds . x + t_inset, t_bounds . y + t_inset, t_bounds . width - 2 * t_inset, t_bounds . height - 2 * t_inset);

	OXTPath *t_path;
	if (p_mark -> type == MARK_TYPE_RECTANGLE)
		t_path = OXTPath::create_rectangle(t_bounds, t_adjust);
	else if (p_mark -> type == MARK_TYPE_ROUND_RECTANGLE)
		t_path = OXTPath::create_rounded_rectangle(t_bounds, p_mark -> round_rectangle . radius / 2 * 2, t_adjust);
	else if (p_mark -> arc . complete || (p_mark -> stroke == NULL && p_mark -> arc . angle < 360))
		t_path = OXTPath::create_segment(t_bounds, p_mark -> arc . start, p_mark -> arc . angle, t_adjust);
	else
		t_path = OXTPath::create_arc(t_bounds, p_mark -> arc . start, p_mark -> arc . angle, t_adjust);
	if (t_path == nil)
		return;

	POINT t_origin;
	SIZE t_extent;
	GetWindowOrgEx(p_dc, &t_origin);
	GetWindowExtEx(p_dc, &t_extent);

	uint32_t t_command_count, t_point_count;
	t_path -> get_lengths(t_command_count, t_point_count);

	const int4 *t_ordinates;
	t_ordinates = t_path -> get_ordinates();

	OXTAutoArray<int4> t_dots;
	if (p_on_dots && t_extent . cx != 0 && t_extent . cy != 0 && t_dots . New(t_point_count * 2))
	{
		POINT t_view_origin;
		SIZE t_view_extent;
		GetViewportOrgEx(p_dc, &t_view_origin);
		GetViewportExtEx(p_dc, &t_view_extent);
		for(uint32_t i = 0; i < t_point_count; i++)
		{
			t_dots[2 * i] = OXTGDIDotOfOrdinate(t_ordinates[2 * i], t_origin . x, t_extent . cx, t_view_origin . x, t_view_extent . cx);
			t_dots[2 * i + 1] = OXTGDIDotOfOrdinate(t_ordinates[2 * i + 1], t_origin . y, t_extent . cy, t_view_origin . y, t_view_extent . cy);
		}
		t_ordinates = t_dots . Ptr();

		// (now a unit is a dot)
		SetWindowOrgEx(p_dc, t_view_origin . x, t_view_origin . y, NULL);
		SetWindowExtEx(p_dc, t_view_extent . cx, t_view_extent . cy, NULL);
	}
	else
	{
		SetWindowOrgEx(p_dc, t_origin . x * PATH_SCALE, t_origin . y * PATH_SCALE, NULL);
		SetWindowExtEx(p_dc, t_extent . cx * PATH_SCALE, t_extent . cy * PATH_SCALE, NULL);
	}

	OXTGDIAddPath(p_dc, t_path -> get_commands(), t_command_count, t_ordinates, 0);

	SetWindowOrgEx(p_dc, t_origin . x, t_origin . y, NULL);
	SetWindowExtEx(p_dc, t_extent . cx, t_extent . cy, NULL);

	t_path -> release();
}

// OXT-Beyond: draws the path that the device has begun
static void OXTGDIDrawPath(HDC p_dc, bool p_is_stroke)
{
	EndPath(p_dc);
	if (p_is_stroke)
		StrokePath(p_dc);
	else
		FillPath(p_dc);
}

// OXT-Beyond: draws a shape that has bounds with GDI's own function for it, if that shows what
//   the screen does. The pen sees to it that the line is within the bounds (PS_INSIDEFRAME).
//   False if it doesn't: of a shape without a line, those functions leave out the last row
//   and the last column of dots. A piece of an oval gets other ends, and is a curve and two
//   lines that don't join. And a pen with dashes doesn't stay within the bounds by itself.
static bool OXTGDIDrawShape(HDC p_dc, const OXTMark *p_mark)
{
	if (p_mark -> stroke == NULL || p_mark -> stroke -> dash . length != 0)
		return false;

	uint2 t_inset;
	OXTRectangle t_bounds;
	t_bounds = OXTGDIGetBounds(p_mark, t_inset);

	int32_t t_right, t_bottom;
	t_right = t_bounds . x + t_bounds . width;
	t_bottom = t_bounds . y + t_bounds . height;

	switch(p_mark -> type)
	{
	case MARK_TYPE_RECTANGLE:
		Rectangle(p_dc, t_bounds . x, t_bounds . y, t_right, t_bottom);
		return true;
	case MARK_TYPE_ROUND_RECTANGLE:
		RoundRect(p_dc, t_bounds . x, t_bounds . y, t_right, t_bottom, p_mark -> round_rectangle . radius, p_mark -> round_rectangle . radius);
		return true;
	default:
		if (p_mark -> arc . complete || p_mark -> arc . angle < 360)
			return false;
		Ellipse(p_dc, t_bounds . x, t_bounds . y, t_right, t_bottom);
		return true;
	}
}

bool OXTGDIMetaContext::candomark(OXTMark *mark)
{
	// printing transformed images does not seem to work reliably
	if (mark -> type == MARK_TYPE_IMAGE && mark -> image . descriptor . has_transform)
	{
		// we can handle scaled images through StretchBlt, only return false here
		// if the transform includes rotation
		// OXT-Beyond: by half a turn as well, which came out beside its place
		OXTGAffineTransform t_transform = mark -> image . descriptor . transform;
		if (t_transform.b != 0 || t_transform.c != 0 || t_transform.a < 0 || t_transform.d < 0)
			return false;
	}
	// OXT-Beyond: a pen starts with a dash, and has no more than a few of them
	if (mark -> stroke != NULL && (count_dashes(mark -> stroke) > MAX_DASHES || (mark -> stroke -> dash . length != 0 && mark -> stroke -> dash . offset != 0)))
		return false;
	// Group marks are only generated precisely when the (most feable)
	// system context cannot render it.
	return mark -> type != MARK_TYPE_GROUP;
}

// OXT-Beyond: the text of a mark is printed in units this many times smaller
// than those of everything else. GDI takes a whole number of them for the width
// of a font.
#define TEXT_SCALE 16

// OXT-Beyond: the font to print a text in, that is as wide as the layout has
// measured it. DirectWrite, which measures all text and draws it on the screen,
// takes the textSize for the size of the letters. The font that the screen has
// a handle of (w32flst.cpp) is made for the height of a line, which is another
// size, and text that was printed in it was up to 13% too large or 16% too small:
// the pieces of a line ran into each other or stood apart. Only a stack whose
// formatForPrinting is true had it printed at the right size, in whole points,
// and has it so still (p_scale 1).
static HFONT OXTGDICreateTextFont(OXTFontStruct *p_font, int p_scale)
{
	LOGFONTW t_logfont;
	if (GetObjectW((HFONT)p_font -> fid, sizeof(LOGFONTW), &t_logfont) == 0)
		return nil;

	t_logfont . lfHeight = -(int32_t)p_font -> size * p_scale;
	return CreateFontIndirectW(&t_logfont);
}

// OXT-Beyond: the font, made from the one selected into p_dc, that draws the
//   text at the width the layout measured it at, for a face whose width
//   a LOGFONT cannot hold (OXTGFontGetPlatformFaceStretch): GDI knows a
//   condensed or expanded face only by its family, and draws the family's
//   normal width. nil for every other font, and whenever the widths cannot be
//   found or already agree.
static HFONT OXTGDIFontAtMeasuredWidth(HDC p_dc, OXTFontRef p_font, int p_scale, OXTStringRef p_text, const unichar_t *p_chars, uindex_t p_char_count)
{
	if (OXTGFontGetPlatformFaceStretch(OXTFontGetFontStruct(p_font) -> fid) == 5)
		return nil;

	OXTGFloat t_measured;
	t_measured = OXTFontMeasureTextFloat(p_font, p_text, OXTGAffineTransformMakeIdentity()) * p_scale;

	SIZE t_extent;
	TEXTMETRICW t_metrics;
	LOGFONTW t_logfont;
	if (!GetTextExtentPoint32W(p_dc, p_chars, p_char_count, &t_extent) || t_extent . cx <= 0 || t_measured <= 0 ||
		!GetTextMetricsW(p_dc, &t_metrics) || t_metrics . tmAveCharWidth <= 0 ||
		GetObjectW(GetCurrentObject(p_dc, OBJ_FONT), sizeof(LOGFONTW), &t_logfont) == 0)
		return nil;

	int32_t t_width;
	t_width = (int32_t)(t_metrics . tmAveCharWidth * t_measured / t_extent . cx + 0.5);
	if (t_width < 1 || t_width == t_metrics . tmAveCharWidth)
		return nil;

	t_logfont . lfWidth = t_width;
	return CreateFontIndirectW(&t_logfont);
}

static void OXTGDIDrawText(HDC p_dc, OXTMark *p_mark)
{
	OXTFontStruct *f;
	f = OXTFontGetFontStruct(p_mark -> text . font);

	OXTAutoStringRef t_text;
	bool t_has_text;
	if (p_mark -> text . unicode_override)
		t_has_text = OXTStringCreateWithChars((const unichar_t *)p_mark -> text . data, p_mark -> text . length, &t_text);
	else
		t_has_text = OXTStringCreateWithNativeChars((const char_t *)p_mark -> text . data, p_mark -> text . length, &t_text);

	OXTAutoStringRefAsWString t_chars;
	if (!t_has_text || !t_chars . Lock(*t_text))
	{
		OXTNoMemoryTellScript();
		return;
	}

	int t_scale;
	t_scale = f -> printer ? 1 : TEXT_SCALE;

	HFONT t_font;
	t_font = OXTGDICreateTextFont(f, t_scale);
	if (t_font == nil)
		return;

	POINT t_origin;
	SIZE t_extent;
	GetWindowOrgEx(p_dc, &t_origin);
	GetWindowExtEx(p_dc, &t_extent);
	SetWindowOrgEx(p_dc, t_origin . x * t_scale, t_origin . y * t_scale, NULL);
	SetWindowExtEx(p_dc, t_extent . cx * t_scale, t_extent . cy * t_scale, NULL);

	HGDIOBJ t_old_font;
	t_old_font = SelectObject(p_dc, t_font);

	HFONT t_width_font;
	t_width_font = OXTGDIFontAtMeasuredWidth(p_dc, p_mark -> text . font, t_scale, *t_text, *t_chars, t_chars . Size());
	if (t_width_font != nil)
		SelectObject(p_dc, t_width_font);

	int t_x, t_y;
	t_x = (int)floor(p_mark -> text . position . x * t_scale + 0.5);
	t_y = (int)floor(p_mark -> text . position . y * t_scale + 0.5);

	// The characters of a font of symbols go by their numbers in the font, and
	// GDI gets there from the bytes only.
	if (!p_mark -> text . unicode_override && GetTextCharset(p_dc) == SYMBOL_CHARSET)
		TextOutA(p_dc, t_x, t_y, (LPCSTR)p_mark -> text . data, p_mark -> text . length);
	else
		ExtTextOutW(p_dc, t_x, t_y, p_mark -> text . right_to_left ? ETO_RTLREADING : 0, NULL, *t_chars, t_chars . Size(), NULL);

	SelectObject(p_dc, t_old_font);
	DeleteObject(t_font);
	if (t_width_font != nil)
		DeleteObject(t_width_font);

	SetWindowOrgEx(p_dc, t_origin . x, t_origin . y, NULL);
	SetWindowExtEx(p_dc, t_extent . cx, t_extent . cy, NULL);
}

void OXTGDIMetaContext::domark(OXTMark *p_mark)
{
	HDC t_dc;
	HGDIOBJ t_old_pen = NULL;
	HGDIOBJ t_old_brush = NULL;
	
	t_dc = m_dc;

	RECT t_clip;
	t_clip . left = p_mark -> clip . x;
	t_clip . top = p_mark -> clip . y;
	t_clip . right = p_mark -> clip . x + p_mark -> clip . width;
	t_clip . bottom = p_mark -> clip . y + p_mark -> clip . height;
	LPtoDP(m_dc, (POINT *)&t_clip, 2);
	HRGN t_clip_rgn;
	t_clip_rgn = CreateRectRgnIndirect(&t_clip);
	SelectClipRgn(m_dc, t_clip_rgn);
	DeleteObject(t_clip_rgn);

	bool t_is_geometric_mark;
	t_is_geometric_mark = (p_mark -> type != MARK_TYPE_TEXT && p_mark -> type != MARK_TYPE_IMAGE && p_mark -> type != MARK_TYPE_IMAGE);

	bool t_is_pattern_fill, t_is_stroke;
	t_is_pattern_fill = false;
	t_is_stroke = false;
	
	if (p_mark -> stroke != NULL)
	{
		uint4 t_style;
		uint4 t_width;
		LOGBRUSH t_brush;

		if (p_mark -> stroke -> width == 0)
		{
			t_style = PS_JOIN_MITER | PS_ENDCAP_FLAT | PS_GEOMETRIC | PS_INSIDEFRAME;
			t_width = 1;
		}
		else
		{
			t_style = PS_GEOMETRIC;
			
			// MW-2012-02-28: [[ Bug 9997 ]] Map the internal join style to GDI flags. Previously
			//   this wasn't being done causing incorrect line styles when printing.
			switch(p_mark -> stroke -> join)
			{
			case JoinRound:
				t_style |= PS_JOIN_ROUND;
				break;
			case JoinMiter:
				t_style |= PS_JOIN_MITER;
				break;
			case JoinBevel:
				t_style |= PS_JOIN_BEVEL;
				break;
			}

			switch(p_mark -> stroke -> cap)
			{
			case CapButt:
				t_style |= PS_ENDCAP_FLAT;
				break;
			case CapRound:
				t_style |= PS_ENDCAP_ROUND;
				break;
			case CapProjecting:
				t_style |= PS_ENDCAP_SQUARE;
				break;
			}

			t_width = p_mark -> stroke -> width;

            // MM-2014-04-23: [[ Bug 11884 ]] If we want to inset this mark, use the PS_INSIDEFRAME pen type.
			uint2 t_inset;
			OXTGDIGetBounds(p_mark, t_inset);
			if (t_width < 2 || t_inset > 0)
				t_style |= PS_INSIDEFRAME;
		}

		t_brush . lbStyle = BS_SOLID;
		t_brush . lbHatch = 0;
		if (p_mark -> fill -> style == FillTiled && t_is_geometric_mark)
		{
			t_is_pattern_fill = true;
			t_is_stroke = true;
		}

		// OXT-Beyond: (candomark has seen that there is room for them)
		DWORD t_dashes[MAX_DASHES];
		uint32_t t_dash_count;
		t_dash_count = count_dashes(p_mark -> stroke);
		if (t_dash_count != 0)
		{
			t_style |= PS_USERSTYLE;
			
			for(uint32_t i = 0; i < t_dash_count; i++)
				t_dashes[i] = p_mark -> stroke -> dash . data[i % p_mark -> stroke -> dash . length];
		}

		t_brush . lbColor = colour_to_pixel(p_mark -> fill -> colour);
		t_old_pen = SelectObject(t_dc, ExtCreatePen(t_style, t_width, &t_brush, t_dash_count, t_dash_count != 0 ? t_dashes : NULL));
		SelectObject(t_dc, GetStockObject(NULL_BRUSH));

		// OXT-Beyond: how long a corner can be is for the graphic to say
		SetMiterLimit(t_dc, p_mark -> stroke -> width == 0 ? 10.0f : OXTMax((FLOAT)p_mark -> stroke -> miter_limit, 1.0f), NULL);
	}
	else if (p_mark -> fill != NULL)
	{
		LOGBRUSH t_brush;
		t_brush . lbStyle = BS_SOLID;
		t_brush . lbHatch = 0;
		if (p_mark -> fill -> style == FillTiled && t_is_geometric_mark)
			t_is_pattern_fill = true;

		t_brush . lbColor = colour_to_pixel(p_mark -> fill -> colour);
		t_old_brush = SelectObject(t_dc, CreateBrushIndirect(&t_brush));

		POINT t_origin;
		t_origin.x = p_mark->fill->origin.x;
		t_origin.y = p_mark->fill->origin.y;
		LPtoDP(t_dc, &t_origin, 1);

		SetBrushOrgEx(t_dc, t_origin.x, t_origin.y, NULL);
		SelectObject(t_dc, GetStockObject(NULL_PEN));
	}
	else
	{
		SelectObject(t_dc, GetStockObject(NULL_PEN));
		SelectObject(t_dc, GetStockObject(NULL_BRUSH));
	}

	if (t_is_pattern_fill)
		BeginPath(t_dc);

	switch(p_mark -> type)
	{
		case MARK_TYPE_LINE:
			MoveToEx(t_dc, p_mark -> line . start . x, p_mark -> line . start . y, NULL);
			LineTo(t_dc, p_mark -> line . end . x, p_mark -> line . end . y);
		break;

		case MARK_TYPE_POLYGON:
		{
			OXTAutoArray<POINT> t_points;
			if (!t_points . New(p_mark -> polygon . count))
			{
				OXTNoMemoryTellScript();
				break;
			}

			for(uint4 t_vertex = 0; t_vertex < p_mark -> polygon . count; ++t_vertex)
			{
				t_points[t_vertex] . x = p_mark -> polygon . vertices[t_vertex] . x;
				t_points[t_vertex] . y = p_mark -> polygon . vertices[t_vertex] . y;
			}
					
			// OXT-Beyond: the line around a closed polygon is closed as well
			if (p_mark -> stroke != NULL && !p_mark -> polygon . closed)
				Polyline(t_dc, t_points . Ptr(), p_mark -> polygon . count);
			else
				Polygon(t_dc, t_points . Ptr(), p_mark -> polygon . count);
		}
		break;

		// OXT-Beyond: a shape with a fillRule, which can have holes. It was not printed. (For
		//   a pattern a path has begun already. The points of this one are in the middle of
		//   a unit. Lines and polygons are drawn at its corner here.)
		case MARK_TYPE_PATH:
			SetPolyFillMode(t_dc, p_mark -> path . evenodd ? ALTERNATE : WINDING);
			if (!t_is_pattern_fill)
				BeginPath(t_dc);
			OXTGDIAddPath(t_dc, p_mark -> path . commands, p_mark -> path . command_count, p_mark -> path . ordinates, PATH_SHIFT);
			if (!t_is_pattern_fill)
				OXTGDIDrawPath(t_dc, p_mark -> stroke != NULL);
		break;

		case MARK_TYPE_TEXT:
			SetTextColor(t_dc, colour_to_pixel(p_mark -> fill -> colour));
			if (p_mark -> text . background != NULL)
			{
				SetBkColor(t_dc, colour_to_pixel(p_mark -> text . background -> colour));
				SetBkMode(t_dc, OPAQUE);
			}
			else
				SetBkMode(t_dc, TRANSPARENT);
			OXTGDIDrawText(t_dc, p_mark);
		break;

		case MARK_TYPE_RECTANGLE:
		case MARK_TYPE_ROUND_RECTANGLE:
		case MARK_TYPE_ARC:
			if (!OXTGDIDrawShape(t_dc, p_mark))
			{
				if (!t_is_pattern_fill)
					BeginPath(t_dc);
				OXTGDIAddShape(t_dc, p_mark, p_mark -> type == MARK_TYPE_RECTANGLE && p_mark -> stroke == NULL && !t_is_pattern_fill);
				if (!t_is_pattern_fill)
				{
					// (None of these crosses itself, so either mode fills all of it. This is the
					// one that GDI's own functions for these shapes give to the printer.)
					SetPolyFillMode(t_dc, WINDING);
					OXTGDIDrawPath(t_dc, p_mark -> stroke != NULL);
				}
			}
		break;

		case MARK_TYPE_IMAGE:
		{
			// OXT-Beyond: has a DC in no-UI mode too (w32dc.h)
			HDC t_src_dc;
			t_src_dc = OXTWin32GetScreenSourceDC();

			// Work out source/dst sizes and decompressed bitmap
			HBITMAP t_src_bitmap = nil;
			HBITMAP t_src_mask = nil;
			uint32_t t_src_width = 0, t_src_height = 0, t_dst_width, t_dst_height;

			int32_t t_src_x = p_mark->image.dx - p_mark->image.sx;
			int32_t t_src_y = p_mark->image.dy - p_mark->image.sy;

			if (p_mark->image.descriptor.image != nil)
			{
				// (A printer that takes the JPEG data itself can do without the bitmap)
				if (!OXTGImageSplitHBITMAPWithMask(t_src_dc, p_mark->image.descriptor.image, t_src_bitmap, t_src_mask))
					t_src_bitmap = nil;
				t_src_width = OXTGImageGetWidth(p_mark->image.descriptor.image);
				t_src_height = OXTGImageGetHeight(p_mark->image.descriptor.image);
			}

			// OXT-Beyond: an image with two pixels to a point was printed twice as large, and
			//   one that is resized could be a point too small.
			OXTGFloat t_across, t_down;
			t_across = t_src_width / p_mark -> image . xscale();
			t_down = t_src_height / p_mark -> image . yscale();
			if (p_mark->image.descriptor.has_transform)
			{
				// here, we only handle scaling transforms
				t_across *= p_mark -> image . descriptor . transform . a;
				t_down *= p_mark -> image . descriptor . transform . d;
			}
			t_dst_width = (uint32_t)(t_across + 0.5f);
			t_dst_height = (uint32_t)(t_down + 0.5f);

			// Pass JPEG data straight through to the printer, if it supports such data.
			bool t_handled;
			t_handled = false;
			if (p_mark -> image . descriptor . data_type == kOXTImageDataJPEG)
			{
				DWORD t_test;
				t_test = CHECKJPEGFORMAT;
				if (ExtEscape(t_dc, QUERYESCSUPPORT, sizeof(t_test), (LPCSTR)&t_test, 0, 0) > 0 &&
					ExtEscape(t_dc, CHECKJPEGFORMAT, p_mark -> image . descriptor . data_size, (LPCSTR)p_mark -> image . descriptor . data_bits, sizeof(t_test), (LPSTR)&t_test) > 0 &&
					t_test == 1)
				{
					BITMAPINFO t_bitmap;
					memset(&t_bitmap, 0, sizeof(t_bitmap));
					t_bitmap . bmiHeader . biSize = sizeof(BITMAPINFOHEADER);
					t_bitmap . bmiHeader . biWidth = t_src_width;
					t_bitmap . bmiHeader . biHeight = -(signed)t_src_height; // top-down image
					t_bitmap . bmiHeader . biPlanes = 1;
					t_bitmap . bmiHeader . biBitCount = 0;
					t_bitmap . bmiHeader . biCompression = BI_JPEG;
					t_bitmap . bmiHeader . biSizeImage = p_mark -> image . descriptor . data_size;

					if (StretchDIBits(t_dc,
							t_src_x, t_src_y, t_dst_width, t_dst_height,
							0, 0, t_src_width, t_src_height,
							p_mark -> image . descriptor . data_bits,
							&t_bitmap,
							DIB_RGB_COLORS,
							SRCCOPY) != GDI_ERROR)
						t_handled = true;
				}
			}
			
			if (!t_handled && t_src_bitmap == nil)
			{
				if (OXTNoMemoryIsWhy())
					OXTNoMemoryTellScript();
			}
			else if (!t_handled)
			{
				HGDIOBJ t_old_bitmap;
				t_old_bitmap = SelectObject(t_src_dc, t_src_bitmap);
				StretchBlt(t_dc, t_src_x, t_src_y, t_dst_width, t_dst_height,
							t_src_dc, 0, 0, t_src_width, t_src_height,
							SRCCOPY);
				SelectObject(t_src_dc, t_old_bitmap);
			}

			if (t_src_bitmap != nil)
				DeleteObject(t_src_bitmap);
			if (t_src_mask != nil)
				DeleteObject(t_src_mask);
		}
		break;
	}

	if (t_is_pattern_fill)
	{
		// Set the clip path to the area we want to fill
		EndPath(t_dc);
		if (t_is_stroke)
		{
			// OXT-Beyond: (where a line crosses itself there is no hole)
			WidenPath(t_dc);
			SetPolyFillMode(t_dc, WINDING);
		}
		SelectClipPath(t_dc, RGN_AND);

		// Compute the region we need to tile
		RECT t_clip;
		GetClipBox(t_dc, &t_clip);

		OXTGImageRef t_image;
		OXTGAffineTransform t_transform;

		// IM-2014-05-13: [[ HiResPatterns ]] Update pattern access to use lock function
		if (OXTPatternLockForContextTransform(p_mark->fill->pattern, OXTGAffineTransformMakeIdentity(), t_image, t_transform))
		{
			OXTGRectangle t_src_rect;
			t_src_rect = OXTGRectangleMake(0, 0,
				OXTGImageGetWidth(t_image), OXTGImageGetHeight(t_image));

			OXTGRectangle t_dst_rect;
			t_dst_rect = OXTGRectangleApplyAffineTransform(t_src_rect, t_transform);

			// Now create a suitable pattern by tiling out the selected pattern to be
			// at least 32x32

			int32_t t_x_tiles, t_y_tiles;
			t_x_tiles = ceilf(32.0 / t_dst_rect.size.width);
			t_y_tiles = ceilf(32.0 / t_dst_rect.size.height);

			int32_t t_width, t_height;
			t_width = ceilf(t_x_tiles * t_dst_rect.size.width);
			t_height = ceilf(t_y_tiles * t_dst_rect.size.height);

			HDC t_src_dc;
			t_src_dc = CreateCompatibleDC(m_dc);

			// draw the pattern image into a bitmap
			HBITMAP t_pattern = nil;
			void *t_bits = nil;
			OXTGContextRef t_context = nil;
			bool t_has_tile;
			t_has_tile = create_temporary_dib(t_src_dc, t_width, t_height, t_pattern, t_bits) &&
				OXTGContextCreateWithPixels(t_width, t_height, t_width * sizeof(uint32_t), t_bits, true, t_context);

			if (t_has_tile)
			{
				// IM-2013-08-14: [[ ResIndependence ]] Apply pattern scale factor
				// MM-2014-01-27: [[ UpdateImageFilters ]] Updated to use new libgraphics image filter types (was nearest).
				OXTGContextSetFillPattern(t_context, t_image, t_transform, kOXTGImageFilterNone);
				OXTGContextAddRectangle(t_context, OXTGRectangleMake(0, 0, t_width, t_height));
				OXTGContextFill(t_context);
			}
			else
				OXTNoMemoryTellScript();

			OXTGContextRelease(t_context);

			OXTPatternUnlock(p_mark->fill->pattern, t_image);


			// Finally adjust the starting position based on origin, and tile the clip.
			int32_t x, y;
			x = p_mark -> fill -> origin . x;
			y = p_mark -> fill -> origin . y;
			while(x > t_clip . left)
				x -= t_width;
			while(x + t_width < t_clip . left)
				x += t_width;
			while(y > t_clip . top)
				y -= t_height;
			while(y + t_height < t_clip . top)
				y += t_height;

			SelectObject(t_src_dc, t_pattern);
			for(; t_has_tile && y < t_clip . bottom; y += t_height)
				for(int32_t tx = x; tx < t_clip . right; tx += t_width)
					BitBlt(m_dc, tx, y, t_width, t_height, t_src_dc, 0, 0, SRCCOPY);

			// OXT-Beyond: (a bitmap can't be deleted while a DC has it)
			if (t_src_dc != nil)
				DeleteDC(t_src_dc);
			if (t_pattern != nil)
				DeleteObject(t_pattern);
		}
	}

	SetPolyFillMode(t_dc, ALTERNATE);

	if (t_old_pen != NULL)
		DeleteObject(SelectObject(t_dc, t_old_pen));

	if (t_old_brush != NULL)
		DeleteObject(SelectObject(t_dc, t_old_brush));

	SelectClipRgn(t_dc, NULL);
}

#define SCALE 4

bool OXTGDIMetaContext::begincomposite(const OXTRectangle& p_mark_clip, OXTGContextRef &r_context)
{
	bool t_success = true;

	OXTGContextRef t_context = nil;
	void *t_bits = nil;

	HBITMAP t_bitmap;
	t_bitmap = nil;

	uint4 t_scale = SCALE;

	uint32_t t_width, t_height;
	t_width = p_mark_clip . width * t_scale;
	t_height = p_mark_clip . height * t_scale;

	// OXT-Beyond: has a DC in no-UI mode too (w32dc.h)
	t_success = create_temporary_dib(OXTWin32GetScreenSourceDC(), t_width, t_height, t_bitmap, t_bits);

	if (t_success)
		t_success = OXTGContextCreateWithPixels(t_width, t_height, t_width * sizeof(uint32_t), t_bits, true, t_context);
	
	if (t_success)
	{
		OXTGContextScaleCTM(t_context, t_scale, t_scale);
		OXTGContextTranslateCTM(t_context, -(OXTGFloat)p_mark_clip . x, -(OXTGFloat)p_mark_clip . y);

		m_composite_context = t_context;
		m_composite_bitmap = t_bitmap;
		m_composite_rect = p_mark_clip;

		r_context = m_composite_context;
	}
	else
	{
		OXTGContextRelease(t_context);
		
		if (t_bitmap != nil)
			DeleteObject(t_bitmap);
	}

	return t_success;
}

// (the picture is copied onto the page, over all that is there)
bool OXTGDIMetaContext::cancompositeclear(void)
{
	return false;
}

void OXTGDIMetaContext::endcomposite(void)
{
	POINT t_old_org;
	SIZE t_old_ext;
	GetWindowOrgEx(m_dc, &t_old_org);
	GetWindowExtEx(m_dc, &t_old_ext);

	SetWindowOrgEx(m_dc, t_old_org . x * SCALE, t_old_org . y * SCALE, NULL);
	SetWindowExtEx(m_dc, t_old_ext . cx * SCALE, t_old_ext . cy * SCALE, NULL);

	SelectClipRgn(m_dc, NULL);

	// OXT-Beyond: has a DC in no-UI mode too (w32dc.h)
	HDC t_src_dc = OXTWin32GetScreenSourceDC();
	HGDIOBJ t_old_bitmap = SelectObject(t_src_dc, m_composite_bitmap);

	BitBlt(m_dc, m_composite_rect . x * SCALE, m_composite_rect . y * SCALE, m_composite_rect . width * SCALE, m_composite_rect . height * SCALE, t_src_dc, 0, 0, SRCCOPY);

	// OXT-Beyond: (a bitmap can't be deleted while a DC has it, and each of these stayed)
	SelectObject(t_src_dc, t_old_bitmap);

	SetWindowOrgEx(m_dc, t_old_org . x, t_old_org . y, NULL);
	SetWindowExtEx(m_dc, t_old_ext . cx, t_old_ext . cy, NULL);

	OXTGContextRelease(m_composite_context);
	m_composite_context = nil;

	DeleteObject(m_composite_bitmap);
	m_composite_bitmap = nil;
}
