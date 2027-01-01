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

#ifndef GRAPHICSCONTEXT_H
#define GRAPHICSCONTEXT_H

#include "context.h"
#include "graphics.h"

class OXTGraphicsContext : public OXTContext
{
public:
	OXTGraphicsContext(OXTGContextRef p_context);
	OXTGraphicsContext(uint32_t p_width, uint32_t p_height, bool p_alpha);
	OXTGraphicsContext(uint32_t p_width, uint32_t p_height, uint32_t p_stride, void *p_pixels, bool p_alpha);
	~OXTGraphicsContext();
	
	void begin(bool p_group);
	bool begin_with_effects(OXTBitmapEffectsRef effects, const OXTRectangle &shape);
	void end(void);
	
	OXTContextType gettype(void) const;
	
	bool changeopaque(bool p_value);
	
	void save();
	void restore();
	
	void cliprect(const OXTRectangle &p_rect);
	
	void setclip(const OXTRectangle& rect);
	OXTRectangle getclip(void) const;
	void clearclip(void);
	
	void setorigin(int2 x, int2 y);
	
	void setquality(uint1 quality);
	void setfunction(uint1 function);
	uint1 getfunction(void);
	void setopacity(uint1 opacity);
	uint1 getopacity(void);
	void setforeground(const OXTColor& c);
	void setbackground(const OXTColor& c);
	void setdashes(uint2 offset, const uint1 *dashes, uint2 ndashes);
	void setfillstyle(uint2 style, OXTPatternRef p, int2 x, int2 y);
	void getfillstyle(uint2& style, OXTPatternRef& p, int2& x, int2& y);
	void setlineatts(uint2 linesize, uint2 linestyle, uint2 capstyle, uint2 joinstyle);
	void getlineatts(uint2 &r_linesize, uint2 &r_linestyle, uint2 &r_capstyle, uint2 &r_joinstyle);
	void setmiterlimit(real8 p_limit);
	void getmiterlimit(real8 &r_limit);
	void setgradient(OXTGradientFill *p_gradient);
	
	void drawline(int2 x1, int2 y1, int2 x2, int2 y2);
	void drawlines(OXTPoint *points, uint2 npoints, bool p_closed = false);
	void drawsegments(OXTLineSegment *segments, uint2 nsegs);
	void drawtext(coord_t x, int2 y, OXTStringRef p_string, OXTFontRef p_font, Boolean image, OXTDrawTextBreaking = kOXTDrawTextBreak, OXTDrawTextDirection = kOXTDrawTextDirectionLTR);
    void drawtext_substring(coord_t x, int2 y, OXTStringRef p_string, OXTRange p_range, OXTFontRef p_font, Boolean image, OXTDrawTextBreaking = kOXTDrawTextBreak, OXTDrawTextDirection = kOXTDrawTextDirectionLTR);
	void drawrect(const OXTRectangle& rect, bool inside);
	void fillrect(const OXTRectangle& rect, bool inside);
	void fillrects(OXTRectangle *rects, uint2 nrects);
	void fillpolygon(OXTPoint *points, uint2 npoints);
	void drawroundrect(const OXTRectangle& rect, uint2 radius, bool inside);
	void fillroundrect(const OXTRectangle& rect, uint2 radius, bool inside);
	void drawarc(const OXTRectangle& rect, uint2 start, uint2 angle, bool inside);
	void drawsegment(const OXTRectangle& rect, uint2 start, uint2 angle, bool inside);
	void fillarc(const OXTRectangle& rect, uint2 start, uint2 angle, bool inside);
	
	void drawpath(OXTPath *path);
	void fillpath(OXTPath *path, bool p_evenodd = true);
	
	void drawimage(const OXTImageDescriptor& p_image, int2 sx, int2 sy, uint2 sw, uint2 sh, int2 dx, int2 dy);

	void drawlink(OXTStringRef link, const OXTRectangle& region);
	//int4 textwidth(OXTFontStruct *f, const char *s, uint2 l, bool p_unicode_override = false);
	
	void applywindowshape(OXTWindowShape *p_mask, uint4 p_u_width, uint4 p_u_height);
	
	void drawtheme(OXTThemeDrawType p_type, OXTThemeDrawInfo* p_parameters);
	
		
	uint2 getdepth(void) const;
	
	const OXTColor& getblack(void) const;
	const OXTColor& getwhite(void) const;
	const OXTColor& getgray(void) const;
	const OXTColor& getbg(void) const;
	
	void setprintmode(void);
		
	// IM-2014-01-31: [[ HiDPI ]] Return the underlying OXTGContextRef
	OXTGContextRef getgcontextref(void) const;
	
	bool lockgcontext(OXTGContextRef& r_gcontext);
	void unlockgcontext(OXTGContextRef gcontext);
	
	OXTGAffineTransform getdevicetransform(void);
	
private:
	void init(OXTGContextRef p_context);

	OXTGContextRef m_gcontext;
	OXTColor m_background;
	uint8_t m_function;
	uint8_t m_opacity;
	int32_t m_pattern_x;
	int32_t m_pattern_y;
	OXTPatternRef m_pattern;
	uint2 m_fill_style;

	uint16_t m_line_width;
	uint16_t m_line_style;
	uint16_t m_cap_style;
	uint16_t m_join_style;

	real64_t m_miter_limit;

	OXTGFloat m_dash_phase;
	OXTGFloat *m_dash_lengths;
	uint32_t m_dash_count;

	// IM-2014-06-19: [[ Bug 12557 ]] Override for the antialias setting
	bool m_force_antialiasing;
};

// MW-2014-01-07: [[ Bug 11632 ]] The player object distinguishes between 'screen' and 'offscreen' - in the
//   latter case it caches the bitmap and blits it rather than relying on the OS to overlay it. This derived
//   class handles this case by changing the 'type' appropriately.
class OXTOffscreenGraphicsContext: public OXTGraphicsContext
{
public:
	OXTOffscreenGraphicsContext(OXTGContextRef ctxt): OXTGraphicsContext(ctxt) {}

	virtual OXTContextType gettype(void) const { return CONTEXT_TYPE_OFFSCREEN; }
};

#endif
