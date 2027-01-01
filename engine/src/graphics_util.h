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

#ifndef __GRAPHICS_UTIL_H_
#define __GRAPHICS_UTIL_H_

////////////////////////////////////////////////////////////////////////////////

inline OXTRectangle OXTRectangleMake(int16_t x, int16_t y, uint16_t width, uint16_t height)
{
	OXTRectangle t_rect;
	t_rect.x = x;
	t_rect.y = y;
	t_rect.width = width;
	t_rect.height = height;
	
	return t_rect;
}

inline OXTRectangle OXTRectangleOffset(const OXTRectangle &p_rect, int16_t p_dx, int16_t p_dy)
{
	return OXTRectangleMake(p_rect.x + p_dx, p_rect.y + p_dy, p_rect.width, p_rect.height);
}

////////////////////////////////////////////////////////////////////////////////
// OXTRectangle32 Utility Functions

inline void OXTRectangle32Set(OXTRectangle32 &x_rect, int32_t x, int32_t y, int32_t width, int32_t height)
{
	x_rect.x = x;
	x_rect.y = y;
	x_rect.width = width;
	x_rect.height = height;
}

inline OXTRectangle32 OXTRectangle32Make(int32_t x, int32_t y, int32_t width, int32_t height)
{
	OXTRectangle32 t_rect;
	OXTRectangle32Set(t_rect, x, y, width, height);
	
	return t_rect;
}

inline OXTRectangle32 OXTRectangle32Offset(const OXTRectangle32 &p_rect, int32_t x_off, int32_t y_off)
{
	return OXTRectangle32Make(p_rect.x + x_off, p_rect.y + y_off, p_rect.width, p_rect.height);
}

inline OXTRectangle32 OXTRectangle32Intersect(const OXTRectangle32 &a, const OXTRectangle32 &b)
{
	int32_t t_left, t_top, t_right, t_bottom;
	t_left = OXTMax(a.x, b.x);
	t_top = OXTMax(a.y, b.y);
	t_right = OXTMin(a.x + a.width, b.x + b.width);
	t_bottom = OXTMin(a.y + a.height, b.y + b.height);
	
	int32_t t_width, t_height;
	t_width = OXTMax(0, t_right - t_left);
	t_height = OXTMax(0, t_bottom - t_top);
	
	return OXTRectangle32Make(t_left, t_top, t_width, t_height);
}

////////////////////////////////////////////////////////////////////////////////
// Rectangle conversion functions

inline OXTRectangle32 OXTRectangle32FromOXTRectangle(const OXTRectangle &p_rect)
{
	return OXTRectangle32Make(p_rect.x, p_rect.y, p_rect.width, p_rect.height);
}

inline OXTRectangle OXTRectangle32ToOXTRectangle(const OXTRectangle32 &p_rect)
{
	return OXTRectangleMake(int16_t(OXTClamp(p_rect.x, INT16_MIN, INT16_MAX)),
                           int16_t(OXTClamp(p_rect.y, INT16_MIN, INT16_MAX)),
                           uint16_t(OXTClamp(p_rect.width, 0, UINT16_MAX)),
                           uint16_t(OXTClamp(p_rect.height, 0, UINT16_MAX)));
}

// The part of a rect that there is room for in an OXTRectangle: all of it, if it can be. The rest
// is far outside of every window. (OXTRectangle32ToOXTRectangle moves a rect that begins out there.)
inline OXTRectangle OXTRectangle32CropToOXTRectangle(const OXTRectangle32 &p_rect)
{
	if (p_rect.x == int16_t(p_rect.x) && p_rect.y == int16_t(p_rect.y) &&
	    p_rect.width == uint16_t(p_rect.width) && p_rect.height == uint16_t(p_rect.height))
		return OXTRectangleMake(p_rect.x, p_rect.y, p_rect.width, p_rect.height);

	return OXTRectangle32ToOXTRectangle(OXTRectangle32Intersect(p_rect, OXTRectangle32Make(INT16_MIN, INT16_MIN, UINT16_MAX, UINT16_MAX)));
}

inline OXTGRectangle OXTRectangleToOXTGRectangle(const OXTRectangle &p_rect)
{
	return OXTGRectangleMake(p_rect.x, p_rect.y, p_rect.width, p_rect.height);
}

inline OXTGRectangle OXTRectangle32ToOXTGRectangle(const OXTRectangle32 &p_rect)
{
	/* Possible loss of precision */
	return OXTGRectangleMake(OXTGFloat(p_rect.x),
	                        OXTGFloat(p_rect.y),
	                        OXTGFloat(p_rect.width),
	                        OXTGFloat(p_rect.height));
}

inline OXTRectangle32 OXTRectangle32FromOXTGIntegerRectangle(const OXTGIntegerRectangle &p_rect)
{
	return OXTRectangle32Make(p_rect.origin.x, p_rect.origin.y,
	                         int32_t(OXTMin(p_rect.size.width, uint32_t(INT32_MAX))),
	                         int32_t(OXTMin(p_rect.size.height, uint32_t(INT32_MAX))));
}

////////////////////////////////////////////////////////////////////////////////

inline OXTGIntegerRectangle OXTRectangleToOXTGIntegerRectangle(const OXTRectangle &p_rect)
{
	return OXTGIntegerRectangleMake(p_rect.x, p_rect.y, p_rect.width, p_rect.height);
}

inline OXTRectangle OXTRectangleFromOXTGIntegerRectangle(const OXTGIntegerRectangle &p_rect)
{
	return OXTRectangleMake(int16_t(OXTClamp(p_rect.origin.x,     INT16_MIN, INT16_MAX)),
                           int16_t(OXTClamp(p_rect.origin.y,     INT16_MIN, INT16_MAX)),
	                       uint16_t(OXTClamp(p_rect.size.width,  0U, uint32_t(UINT16_MAX))),
	                       uint16_t(OXTClamp(p_rect.size.height, 0U, uint32_t(UINT16_MAX))));
}

////////////////////////////////////////////////////////////////////////////////

inline OXTRectangle32 OXTGRectangleGetInt32Bounds(const OXTGRectangle &p_rect)
{
	return OXTRectangle32FromOXTGIntegerRectangle(OXTGRectangleGetBounds(p_rect));
}

inline OXTRectangle OXTGRectangleGetIntegerBounds(OXTGRectangle p_rect)
{
	return OXTRectangleFromOXTGIntegerRectangle(OXTGRectangleGetBounds(p_rect));
}

/* There are a number of "correct" ways to convert a rectangle on the
 * real plane to a rectangle on the integer plane, and this template
 * function enables them to be performed correctly.
 *
 * The UpperAdjust() function is used to move upper left coordinates
 * onto the integer grid, and the LowerAdjust() function is used to
 * move lower right coordinates onto the integer grid.
 *
 * If AdjustPerimeter is true, then LowerAdjust is applied to the
 * right and bottom coordinates; otherwise, LowerAdjust is applied to
 * the width and height.
 *
 * Finally, the resulting rectangle is clamped to the extents of the
 * target integer plane.
 */
template<OXTGFloat (UpperAdjust)(OXTGFloat),
         OXTGFloat (LowerAdjust)(OXTGFloat),
         bool AdjustPerimeter>
inline OXTRectangle
OXTGRectangleGetIntegerRect(const OXTGRectangle &p_rect)
{
	OXTGFloat t_left, t_top, t_width, t_height;
	t_left = UpperAdjust(p_rect.origin.x);
	t_top = UpperAdjust(p_rect.origin.y);

	if (AdjustPerimeter)
	{
		t_width = LowerAdjust(p_rect.origin.x + p_rect.size.width) - t_left;
		t_height = LowerAdjust(p_rect.origin.y + p_rect.size.height) - t_top;
	}
	else
	{
		t_width = LowerAdjust(p_rect.size.width);
		t_height = LowerAdjust(p_rect.size.height);
	}

	return OXTRectangleMake( int16_t(OXTClamp(t_left,   INT16_MIN,  INT16_MAX)),
	                        int16_t(OXTClamp(t_top,    INT16_MIN,  INT16_MAX)),
	                       uint16_t(OXTClamp(t_width,  0,         UINT16_MAX)),
	                       uint16_t(OXTClamp(t_height, 0,         UINT16_MAX)));
}

inline OXTRectangle OXTGRectangleGetIntegerInterior(OXTGRectangle p_rect)
{
	return OXTGRectangleGetIntegerRect<ceilf, floorf, true>(p_rect);
}

inline OXTRectangle OXTGRectangleGetIntegerExterior(const OXTGRectangle& p_rect)
{
	return OXTGRectangleGetIntegerRect<floorf, ceilf, true>(p_rect);
}

inline OXTRectangle OXTGRectangleGetIntegerRect(const OXTGRectangle &p_rect)
{
	return OXTGRectangleGetIntegerRect<roundf, roundf, true>(p_rect);
}

inline OXTRectangle OXTGRectangleGetIntegerFloorRect(const OXTGRectangle &p_rect)
{
	return OXTGRectangleGetIntegerRect<floorf, floorf, false>(p_rect);
}

inline OXTRectangle OXTGRectangleGetIntegerCeilingRect(const OXTGRectangle &p_rect)
{
	return OXTGRectangleGetIntegerRect<ceilf, ceilf, false>(p_rect);
}

////////////////////////////////////////////////////////////////////////////////

static inline OXTPoint OXTPointMake(int16_t x, int16_t y)
{
	OXTPoint t_point;
	t_point.x = x;
	t_point.y = y;

	return t_point;
}

static inline bool OXTPointIsEqual(const OXTPoint &a, const OXTPoint &b)
{
	return a.x == b.x && a.y == b.y;
}

static inline OXTPoint OXTGPointToOXTPoint(const OXTGPoint &p_point)
{
	return OXTPointMake(int16_t(OXTClamp(p_point.x, INT16_MIN, INT16_MAX)),
	                   int16_t(OXTClamp(p_point.y, INT16_MIN, INT16_MAX)));
}

inline OXTGPoint OXTPointToOXTGPoint(OXTPoint p_point, OXTGFloat p_adjustment = 0.0f)
{
	OXTGPoint t_point;
	t_point . x = (OXTGFloat) p_point . x + p_adjustment;
	t_point . y = (OXTGFloat) p_point . y + p_adjustment;
	return t_point;
}

static inline OXTPoint OXTPointOffset(const OXTPoint &p_point, int16_t p_x, int16_t p_y)
{
	return OXTPointMake(OXTClamp(p_point.x + p_x, INT16_MIN, INT16_MAX), OXTClamp(p_point.y + p_y, INT16_MIN, INT16_MAX));
}

////////////////////////////////////////////////////////////////////////////////

inline OXTRectangle32 OXTRectangle32GetTransformedBounds(const OXTRectangle32 &p_rect, const OXTGAffineTransform &p_transform)
{
	return OXTGRectangleGetInt32Bounds(OXTGRectangleApplyAffineTransform(OXTRectangle32ToOXTGRectangle(p_rect), p_transform));
}

inline OXTRectangle32 OXTRectangle32GetTransformedBounds(const OXTRectangle &p_rect, const OXTGAffineTransform &p_transform)
{
	return OXTRectangle32GetTransformedBounds(OXTRectangle32FromOXTRectangle(p_rect), p_transform);
}

inline OXTRectangle OXTRectangleGetTransformedBounds(const OXTRectangle &p_rect, const OXTGAffineTransform &p_transform)
{
	return OXTGRectangleGetIntegerBounds(OXTGRectangleApplyAffineTransform(OXTRectangleToOXTGRectangle(p_rect), p_transform));
}

inline OXTRectangle OXTRectangleGetTransformedBounds(const OXTRectangle32 &p_rect, const OXTGAffineTransform &p_transform)
{
	return OXTGRectangleGetIntegerBounds(OXTGRectangleApplyAffineTransform(OXTRectangle32ToOXTGRectangle(p_rect), p_transform));
}

inline OXTRectangle OXTRectangleGetTransformedInterior(const OXTRectangle &p_rect, const OXTGAffineTransform &p_transform)
{
	return OXTGRectangleGetIntegerInterior(OXTGRectangleApplyAffineTransform(OXTRectangleToOXTGRectangle(p_rect), p_transform));
}

inline OXTRectangle OXTRectangleGetTransformedFloorRect(const OXTRectangle &p_rect, const OXTGAffineTransform &p_transform)
{
	return OXTGRectangleGetIntegerFloorRect(OXTGRectangleApplyAffineTransform(OXTRectangleToOXTGRectangle(p_rect), p_transform));
}

inline OXTRectangle OXTRectangleGetTransformedCeilingRect(const OXTRectangle &p_rect, const OXTGAffineTransform &p_transform)
{
	return OXTGRectangleGetIntegerCeilingRect(OXTGRectangleApplyAffineTransform(OXTRectangleToOXTGRectangle(p_rect), p_transform));
}

static inline OXTRectangle OXTRectangleGetScaledBounds(const OXTRectangle &p_rect, OXTGFloat p_scale)
{
	return OXTRectangleGetTransformedBounds(p_rect, OXTGAffineTransformMakeScale(p_scale, p_scale));
}

static inline OXTRectangle OXTRectangleGetScaledInterior(const OXTRectangle &p_rect, OXTGFloat p_scale)
{
	return OXTRectangleGetTransformedInterior(p_rect, OXTGAffineTransformMakeScale(p_scale, p_scale));
}

static inline OXTRectangle OXTRectangleGetScaledFloorRect(const OXTRectangle &p_rect, OXTGFloat p_scale)
{
	return OXTRectangleGetTransformedFloorRect(p_rect, OXTGAffineTransformMakeScale(p_scale, p_scale));
}

static inline OXTRectangle OXTRectangleGetScaledCeilingRect(const OXTRectangle &p_rect, OXTGFloat p_scale)
{
	return OXTRectangleGetTransformedCeilingRect(p_rect, OXTGAffineTransformMakeScale(p_scale, p_scale));
}

inline OXTPoint OXTPointTransform(const OXTPoint &p_point, const OXTGAffineTransform &p_transform)
{
	return OXTGPointToOXTPoint(OXTGPointApplyAffineTransform(OXTPointToOXTGPoint(p_point), p_transform));
}

////////////////////////////////////////////////////////////////////////////////

inline OXTGFloat OXTGAffineTransformGetEffectiveScale(const OXTGAffineTransform &p_transform)
{
	return OXTMax(OXTAbs(p_transform.a) + OXTAbs(p_transform.c), OXTAbs(p_transform.d) + OXTAbs(p_transform.b));
}

////////////////////////////////////////////////////////////////////////////////

inline OXTGPoint OXTGRectangleGetCenter(const OXTGRectangle &p_rect)
{
	return OXTGPointMake(p_rect.origin.x + p_rect.size.width / 2.0f, p_rect.origin.y + p_rect.size.height / 2.0f);
}

inline OXTGRectangle OXTGRectangleCenterOnPoint(const OXTGRectangle &p_rect, const OXTGPoint &p_point)
{
	return OXTGRectangleMake(p_point.x - p_rect.size.width / 2.0f, p_point.y - p_rect.size.height / 2.0f, p_rect.size.width, p_rect.size.height);
}

inline OXTGRectangle OXTGRectangleCenterOnRect(const OXTGRectangle &p_rect_a, const OXTGRectangle &p_rect_b)
{
	return OXTGRectangleCenterOnPoint(p_rect_a, OXTGRectangleGetCenter(p_rect_b));
}

////////////////////////////////////////////////////////////////////////////////
// The font as libgraphics takes it, or an empty one if there is none
static inline OXTGFont OXTFontStructToOXTGFont(const OXTFontStruct *p_font)
{
	OXTGFont t_font;
	if (p_font == nil)
		return t_font;
	
	t_font . fid = p_font -> typeface;
	t_font . size = p_font -> size;
	t_font . m_ascent = p_font -> m_ascent;
	t_font . m_descent = p_font -> m_descent;
	t_font . m_leading = p_font -> m_leading;
	t_font . ideal = p_font -> printer == True;
	t_font . synthetic_italic = p_font -> synthetic_italic;
	return t_font;
}

////////////////////////////////////////////////////////////////////////////////

// IM-2014-10-22: [[ Bug 13746 ]] Raster modifying utility functions
void OXTGRasterClearRect(OXTGRaster &x_raster, const OXTGIntegerRectangle &p_rect);
void OXTGRasterApplyAlpha(OXTGRaster &x_raster, const OXTGRaster &p_alpha, const OXTGIntegerPoint &p_offset);

#endif // __GRAPHICS_UTIL_H_
