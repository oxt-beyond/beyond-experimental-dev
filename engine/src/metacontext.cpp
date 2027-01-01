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

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "dispatch.h"
#include "image.h"
#include "stack.h"
#include "util.h"

#include "globals.h"

#include "oxttheme.h"

#include "context.h"
#include "metacontext.h"
#include "bitmapeffect.h"
#include "gradient.h"
#include "path.h"

#include "graphics.h"
#include "graphics_util.h"
#include "graphicscontext.h"
#include "nomemory.h"

#include <algorithm>

// How long the corner of a line can be, times the width of the line, unless a script says
// how long
#define MITER_LIMIT 10.0

inline bool operator != (const OXTColor& a, const OXTColor& b)
{
	return a . red != b . red || a . green != b . green || a . blue != b . blue;
}

OXTMetaContext::OXTMetaContext(const OXTRectangle& p_page)
{
	f_function = GXcopy;
	f_opacity = 255;
	f_clip = p_page;
	f_stroke = NULL;
	f_dashes . data = NULL;
	f_dashes . length = 0;
	f_dashes . offset = 0;
	f_fill_foreground = NULL;
	f_fill_background = NULL;
    // SN-2014-08-25: [[ Bug 13187 ]] Image marks added
    f_image = NULL;
	f_stroke_used = false;
	f_fill_foreground_used = false;
	f_fill_background_used = false;
	f_state_stack = NULL;
	f_in_layer = false;
	
	m_saved_stack = nil;
	m_saved_stack_size = 0;
	m_saved_stack_index = 0;
    
	begin(true);
}

OXTMetaContext::~OXTMetaContext(void)
{
	while(f_state_stack != NULL)
		end();

	while (f_fill_foreground != nil)
	{
		OXTPatternRelease(f_fill_foreground -> pattern);
		f_fill_foreground = f_fill_foreground -> previous;
	}

	while (f_fill_background != nil)
	{
		OXTPatternRelease(f_fill_background -> pattern);
		f_fill_background = f_fill_background -> previous;
	}
    
    // SN-2014-08-25: [[ Bug 13187 ]] Image marks added
    while(f_image != nil)
    {
        OXTGImageRelease(f_image -> descriptor . image);
        f_image = f_image -> previous;
    }
	
	OXTMemoryDeleteArray(m_saved_stack);
}


void OXTMetaContext::begin(bool p_overlap)
{
	if (!p_overlap && f_opacity == 255 && (f_function == GXcopy || f_function == GXblendSrcOver) && f_state_stack -> root -> group . effects == NULL)
	{
		f_state_stack -> nesting += 1;
		return;
	}

	OXTMarkState *t_new_state;
	t_new_state = new (nothrow) OXTMarkState;
	
	OXTMark *t_root_mark;
	t_root_mark = NULL;
	if (t_new_state != NULL)
		t_root_mark = new_mark(MARK_TYPE_GROUP, false, false);
		
	if (t_root_mark != NULL)
	{
		t_root_mark -> group . head = NULL;
		t_root_mark -> group . tail = NULL;
		t_root_mark -> group . opacity = f_opacity;
		t_root_mark -> group . function = f_function;
		t_root_mark -> group . effects = NULL;
		
		t_new_state -> parent = f_state_stack;
		t_new_state -> nesting = 0;
		t_new_state -> root = t_root_mark;

		f_state_stack = t_new_state;
	}
	else
	{
		// (The first one is what everything goes into. What another one is for is drawn without it)
		OXTMust(f_state_stack != NULL);
		f_state_stack -> nesting += 1;
		OXTNoMemoryTellScript();
		
		if (t_new_state != NULL)
			delete t_new_state;
	}
}

bool OXTMetaContext::begin_with_effects(OXTBitmapEffectsRef p_effects, const OXTRectangle& p_shape)
{
	// Compute the region of the shape required to correctly render the given
	// clip.
	OXTRectangle t_layer_clip;
	OXTBitmapEffectsComputeClip(p_effects, p_shape, getclip(), t_layer_clip);

	// If the clip is empty, return.
	if (t_layer_clip . width == 0 || t_layer_clip . height == 0)
		return false;

	// Begin a new layer - making sure it won't be nested.
	begin(true);

	// If we didn't manage to create a new layer, then we are done.
	if (f_state_stack -> nesting != 0)
		return true;

	// Add in the effects
	f_state_stack -> root -> group . effects = p_effects;
	f_state_stack -> root -> group . effects_shape = p_shape;

	// Set the clip to be used by the source - note that this is different
	// from the clip stored in the mask because that's the region of the
	// destination we want to render.
	setclip(t_layer_clip);

	return true;
}

void OXTMetaContext::end(void)
{
	assert(f_state_stack != NULL);

	if (f_state_stack -> nesting > 0)
	{
		f_state_stack -> nesting -= 1;
		return;
	}

	OXTMarkState *t_state;
	t_state = f_state_stack;
	f_state_stack = f_state_stack -> parent;
	delete t_state;
}

OXTContextType OXTMetaContext::gettype(void) const
{
	return CONTEXT_TYPE_PRINTER;
}

bool OXTMetaContext::changeopaque(bool p_new_value)
{
	return false;
}

void OXTMetaContext::setprintmode(void)
{
}

void OXTMetaContext::save()
{
	if (m_saved_stack_index + 1 > m_saved_stack_size)
		OXTMust(OXTMemoryResizeArray(m_saved_stack_size + 1, m_saved_stack, m_saved_stack_size));
	m_saved_stack[m_saved_stack_index++] = {f_clip, f_fill_foreground};

	// What is set from here on is another fill, so that this one stays as it is
	f_fill_foreground_used = true;
}

// OXT-Beyond: what is filled with comes back too, as on the screen: an object whose pattern
//   is missing has dots in the colour of what it is on, and had them in that of the object
//   printed before it.
void OXTMetaContext::restore()
{
	if (m_saved_stack_index == 0)
		return;

	const Saved& t_saved = m_saved_stack[--m_saved_stack_index];
	f_clip = t_saved . clip;
	if (t_saved . fill == f_fill_foreground)
		return;

	if (t_saved . fill != NULL)
	{
		setforeground(t_saved . fill -> colour);
		setfillstyle(t_saved . fill -> style, t_saved . fill -> pattern, t_saved . fill -> origin . x, t_saved . fill -> origin . y);
		setgradient(t_saved . fill -> gradient);
	}
	else
	{
		setforeground(getblack());
		setfillstyle(FillSolid, NULL, 0, 0);
	}
}

void OXTMetaContext::cliprect(const OXTRectangle &p_rect)
{
	f_clip = OXTU_intersect_rect(f_clip, p_rect);
}

void OXTMetaContext::setclip(const OXTRectangle& rect)
{
	f_clip = rect;
}

OXTRectangle OXTMetaContext::getclip(void) const
{
	return f_clip;
}

void OXTMetaContext::clearclip(void)
{
	f_clip = f_state_stack -> root -> clip;
}

void OXTMetaContext::setorigin(int2 x, int2 y)
{
	OXTUnreachable();
}

void OXTMetaContext::setquality(uint1 quality)
{
}

void OXTMetaContext::setfunction(uint1 function)
{
	f_function = function;
}

uint1 OXTMetaContext::getfunction(void)
{
	return f_function;
}

void OXTMetaContext::setopacity(uint1 opacity)
{
	f_opacity = opacity;
}

uint1 OXTMetaContext::getopacity(void)
{
	return f_opacity;
}

// OXT-Beyond: a colour takes the place of a pattern and of a gradient, as it does on the
//   screen, whether it is another one than before them or the same.
void OXTMetaContext::setforeground(const OXTColor& c)
{
	if (f_fill_foreground == NULL || c != f_fill_foreground -> colour ||
		f_fill_foreground -> style == FillTiled || f_fill_foreground -> gradient != NULL)
	{
		new_fill_foreground();
		
		if (f_fill_foreground != NULL)
		{
			f_fill_foreground -> colour = c;
			f_fill_foreground -> gradient = NULL;
			if (f_fill_foreground -> style == FillTiled)
				set_fill_foreground_style(FillSolid, NULL, 0, 0);
		}
	}
}

void OXTMetaContext::setbackground(const OXTColor& c)
{
	if (f_fill_background == NULL || c != f_fill_background -> colour)
	{
		new_fill_background();
	
		if (f_fill_background != NULL)
			f_fill_background -> colour = c;
	}
}

// OXT-Beyond: as on the screen, the dashes are there for the lines that have some
//   (setlineatts): a solid line stays solid, and nothing else about a line changes.
//   (Dashes and gaps that all have no length, which only a damaged stack has, are none.)
void OXTMetaContext::setdashes(uint2 offset, const uint1 *dashes, uint2 ndashes)
{
	if (std::all_of(dashes, dashes + ndashes, [](uint1 p_length) { return p_length == 0; }))
		ndashes = 0;

	f_dashes . offset = offset;
	f_dashes . data = new_array<uint1>(ndashes);
	f_dashes . length = f_dashes . data != NULL ? ndashes : 0;
	if (f_dashes . length != 0)
		memcpy(f_dashes . data, dashes, ndashes);

	if (f_stroke != NULL && f_stroke -> style != LineSolid)
	{
		new_stroke();
		if (f_stroke != NULL)
			f_stroke -> dash = f_dashes;
	}
}

void OXTMetaContext::setfillstyle(uint2 style, OXTPatternRef p, int2 x, int2 y)
{
	if (style == FillTiled && p == NULL)
	{
		style = FillSolid;
		x = 0;
		y = 0;
	}

	if (f_fill_foreground == NULL || style != f_fill_foreground -> style || p != f_fill_foreground -> pattern || x != f_fill_foreground -> origin . x || y != f_fill_foreground -> origin . y)
	{
		new_fill_foreground();
	
		if (f_fill_foreground != NULL)
			set_fill_foreground_style(style, p, x, y);
	}
}

// (each fill keeps its own hold of its pattern, until the context is gone)
void OXTMetaContext::set_fill_foreground_style(uint2 p_style, OXTPatternRef p_pattern, int2 p_x, int2 p_y)
{
	OXTPatternRetain(p_pattern);
	OXTPatternRelease(f_fill_foreground -> pattern);
	f_fill_foreground -> pattern = p_pattern;
	f_fill_foreground -> style = p_style;
	f_fill_foreground -> origin . x = p_x;
	f_fill_foreground -> origin . y = p_y;
}

void OXTMetaContext::getfillstyle(uint2& style, OXTPatternRef& p, int2& x, int2& y)
{
	if (f_fill_foreground != NULL)
	{
		style = f_fill_foreground -> style;
		p = f_fill_foreground -> pattern;
		x = f_fill_foreground -> origin . x;
		y = f_fill_foreground -> origin . y;
	}
	else
	{
		style = FillSolid;
		p = NULL;
		x = 0;
		y = 0;
	}
}

void OXTMetaContext::setgradient(OXTGradientFill *p_gradient)
{
	// OXT-Beyond: one without a colour is none, and leaves what was there, as on the screen
	if (p_gradient != NULL && (p_gradient -> kind == kOXTGradientKindNone || p_gradient -> ramp_length == 0))
		return;

	if (f_fill_foreground == NULL || p_gradient != f_fill_foreground -> gradient)
	{
		new_fill_foreground();
		
		if (f_fill_foreground != NULL)
		{
			f_fill_foreground -> gradient = p_gradient;
		}
	}
}

void OXTMetaContext::setlineatts(uint2 linesize, uint2 linestyle, uint2 capstyle, uint2 joinstyle)
{
	// OXT-Beyond: that a line has an arrow at an end (graphic.cpp) says nothing of how its
	//   ends look. (The line was as long as if they were square.) The screen leaves it out, too.
	capstyle &= ~(NoStartCap | NoEndCap);

	if (f_stroke == NULL || linesize != f_stroke -> width || linestyle != f_stroke -> style || capstyle != f_stroke -> cap || joinstyle != f_stroke -> join)
		new_stroke();
	
	if (f_stroke != NULL)
	{
		f_stroke -> width = linesize;
		f_stroke -> style = linestyle;
		f_stroke -> cap = capstyle;
		f_stroke -> join = joinstyle;

		// OXT-Beyond: a solid line has no dashes, and one with dashes has those that are set
		if (linestyle == LineSolid)
			f_stroke -> dash . length = 0;
		else if (linestyle == LineOnOffDash)
			f_stroke -> dash = f_dashes;
	}
}

void OXTMetaContext::getlineatts(uint2& linesize, uint2& linestyle, uint2& capstyle, uint2& joinstyle)
{
	if (f_stroke != nil)
	{
		linesize = f_stroke->width;
		linestyle = f_stroke->style;
		capstyle = f_stroke->cap;
		joinstyle = f_stroke->join;
	}
	else
	{
		linesize = 0;
		linestyle = LineSolid;
		capstyle = CapButt;
		joinstyle = JoinBevel;
	}
}

void OXTMetaContext::setmiterlimit(real8 p_limit)
{
	if (f_stroke == NULL || p_limit != f_stroke->miter_limit)
		new_stroke();

	if (f_stroke != NULL)
	{
		f_stroke->miter_limit = p_limit;
	}
}

void OXTMetaContext::getmiterlimit(real8 &r_limit)
{
	if (f_stroke != nil)
		r_limit = f_stroke->miter_limit;
	else
		r_limit = MITER_LIMIT;
}

void OXTMetaContext::drawline(int2 x1, int2 y1, int2 x2, int2 y2)
{
	OXTMark *t_mark;
	
	t_mark = new_mark(MARK_TYPE_LINE, true, false);
	if (t_mark != NULL)
	{
		t_mark -> line . start . x = x1;
		t_mark -> line . start . y = y1;
		t_mark -> line . end . x = x2;
		t_mark -> line . end . y = y2;
	}
}

void OXTMetaContext::drawlines(OXTPoint *points, uint2 npoints, bool p_closed)
{
	// OXT-Beyond: a line of one point is a dot, as large as the line is wide, as on the screen
	//   (OXTGraphicsContext::drawlines). It was nothing on paper.
	if (npoints == 1)
	{
		dot_mark(points[0]);
		return;
	}

	polygon_mark(true, false, points, npoints, p_closed);
}

void OXTMetaContext::drawsegments(OXTLineSegment *segments, uint2 nsegs)
{
	for(uint2 t_segment = 0; t_segment < nsegs; ++t_segment)
		drawline(segments[t_segment] . x1, segments[t_segment] . y1, segments[t_segment] . x2, segments[t_segment] . y2);
}

void OXTMetaContext::drawtext(coord_t x, int2 y, OXTStringRef p_string, OXTFontRef p_font, Boolean image, OXTDrawTextBreaking p_can_break, OXTDrawTextDirection p_direction)
{
    OXTRange t_range;
    t_range = OXTRangeMake(0, OXTStringGetLength(p_string));
    drawtext_substring(x, y, p_string, t_range, p_font, image, p_can_break, p_direction);
}

void OXTMetaContext::drawtext_substring(coord_t x, int2 y, OXTStringRef p_string, OXTRange p_range, OXTFontRef p_font, Boolean image, OXTDrawTextBreaking p_can_break, OXTDrawTextDirection p_direction)
{
	// MW-2009-12-22: Make sure we don't generate 0 length text mark records
	if (OXTStringIsEmpty(p_string) || p_range.length == 0)
		return;
	
	// (The mark has its text, or there is none)
	bool t_is_native;
	t_is_native = OXTStringIsNative(p_string);
	char *t_native_chars;
	t_native_chars = t_is_native ? new_array<char>(p_range . length) : NULL;
	unichar_t *t_chars;
	t_chars = !t_is_native ? new_array<unichar_t>(p_range . length) : NULL;
	if (t_native_chars == NULL && t_chars == NULL)
		return;

	OXTMark *t_mark;
	t_mark = new_mark(MARK_TYPE_TEXT, false, true);
	if (t_mark != NULL)
	{
		// MW-2012-02-28: [[ Bug ]] Use the fontstruct from the parameter as 'setfont()' is no
		//   longer used.
		t_mark -> text . font = p_font;
		t_mark -> text . position . x = x;
		t_mark -> text . position . y = y;
		t_mark -> text . right_to_left = p_direction == kOXTDrawTextDirectionRTL;
		t_mark -> text . can_break = p_can_break == kOXTDrawTextBreak;
		if (image && f_fill_background != NULL)
		{
			t_mark -> text . background = f_fill_background;
			f_fill_background_used = true;
		}
		else
			t_mark -> text . background = NULL;
        
        uindex_t t_length = p_range.length;
        if (t_is_native)
        {
            t_mark -> text . data = t_native_chars;
            t_mark -> text . length = t_length;
            OXTStringGetNativeChars(p_string, p_range, (char_t *)t_native_chars);
            t_mark -> text . unicode_override = false;
        }
        else
        {
            t_mark -> text . data = t_chars;
            t_mark -> text . length = t_length;
            // SN-2014-06-17 [[ Bug 12595 ]] Printing to PDF does not yield all information
            OXTStringGetChars(p_string, p_range, t_chars);
            t_mark -> text . unicode_override = true;
        }
	}
}

void OXTMetaContext::drawrect(const OXTRectangle& rect, bool inside)
{
	rectangle_mark(true, false, rect, inside);
}
	
void OXTMetaContext::fillrect(const OXTRectangle& rect, bool inside)
{
    // MM-2014-04-23: [[ Bug 11884 ]] Make sure we store the inside param for fills. This ensures the fill path is the samde as the stroke.
	rectangle_mark(false, true, rect, inside); 
}

void OXTMetaContext::fillrects(OXTRectangle *rects, uint2 nrects)
{
	for(uint4 t_index = 0; t_index < nrects; ++t_index)
		rectangle_mark(false, true, rects[t_index], false);
}

void OXTMetaContext::fillpolygon(OXTPoint *points, uint2 npoints)
{
	polygon_mark(false, true, points, npoints, true);
}

void OXTMetaContext::drawroundrect(const OXTRectangle& rect, uint2 radius, bool inside)
{
	round_rectangle_mark(true, false, rect, radius, inside);
}

void OXTMetaContext::fillroundrect(const OXTRectangle& rect, uint2 radius, bool inside)
{
        // MM-2014-04-23: [[ Bug 11884 ]] Make sure we store the inside param for fills. This ensures the fill path is the samde as the stroke.
	round_rectangle_mark(false, true, rect, radius, inside);
}

void OXTMetaContext::drawarc(const OXTRectangle& rect, uint2 start, uint2 angle, bool inside)
{
	arc_mark(true, false, rect, start, angle, false, inside);
}

void OXTMetaContext::drawsegment(const OXTRectangle& rect, uint2 start, uint2 angle, bool inside)
{
	arc_mark(true, false, rect, start, angle, true, inside);
}

void OXTMetaContext::fillarc(const OXTRectangle& rect, uint2 start, uint2 angle, bool inside)
{
        // MM-2014-04-23: [[ Bug 11884 ]] Make sure we store the inside param for fills. This ensures the fill path is the samde as the stroke.
	arc_mark(false, true, rect, start, angle, true, inside);
}


void OXTMetaContext::drawpath(OXTPath *path)
{
	path_mark(true, false, path, false);
}

void OXTMetaContext::fillpath(OXTPath *path, bool p_evenodd)
{
	path_mark(false, true, path, p_evenodd);
}


void OXTMetaContext::drawimage(const OXTImageDescriptor& p_image, int2 sx, int2 sy, uint2 sw, uint2 sh, int2 dx, int2 dy)
{
	OXTMark *t_mark;
	bool t_need_group;

	t_need_group = (!OXTGImageIsOpaque(p_image.image) || f_function != GXcopy || f_opacity != 255);

	OXTRectangle t_old_clip;
	t_old_clip = getclip();
	
	OXTRectangle t_clip;
	OXTU_set_rect(t_clip, dx, dy, sw, sh);
	t_clip = OXTU_intersect_rect(t_clip, f_clip);
	setclip(t_clip);

	if (t_need_group)
		begin(true);
		
	t_mark = new_mark(MARK_TYPE_IMAGE, false, false);
	if (t_mark != NULL)
	{
        // SN-2014-08-25: [[ Bug 13187 ]] Image marks added
		t_mark -> image . descriptor = p_image;
        OXTGImageRetain(t_mark -> image . descriptor . image);
		t_mark -> image . sx = sx;
		t_mark -> image . sy = sy;
		t_mark -> image . sw = sw;
		t_mark -> image . sh = sh;
		t_mark -> image . dx = dx;
		t_mark -> image . dy = dy;
        
        t_mark -> image . previous = f_image;
        f_image = &t_mark -> image;
	}
	
	if (t_need_group)
		end();

	setclip(t_old_clip);
}

void OXTMetaContext::drawlink(OXTStringRef p_link, const OXTRectangle& p_region)
{
	OXTMark *t_mark;
	t_mark = new_mark(MARK_TYPE_LINK, false, false);
	if (t_mark != NULL)
	{
		t_mark -> link . region = p_region;
		t_mark -> link . text = NULL;

		// OXT-Beyond: the text is copied, as UTF-8, into the context's own
		//   memory. (It was a C string of native text that nothing freed.)
		OXTAutoStringRefAsUTF8String t_link;
		if (!t_link . Lock(p_link))
			OXTNoMemoryTellScript();
		else
			t_mark -> link . text = new_array<char>(t_link . Size() + 1);
		if (t_mark -> link . text != NULL)
		{
			memcpy(t_mark -> link . text, *t_link, t_link . Size());
			t_mark -> link . text[t_link . Size()] = '\0';
		}
	}
}

void OXTMetaContext::applywindowshape(OXTWindowShape *p_mask, unsigned int p_update_width, unsigned int p_update_height)
{
	OXTUnreachable();
}


void OXTMetaContext::drawtheme(OXTThemeDrawType type, OXTThemeDrawInfo* p_info)
{
	OXTMark *t_mark;

	begin(true);
	
	t_mark = new_mark(MARK_TYPE_THEME, false, false);
	if (t_mark != NULL)
	{
		t_mark -> theme . type = type;

		// MW-2011-09-14: [[ Bug 9719 ]] Query the current OXTTheme object for the OXTThemeDrawInfo size.
		memcpy(t_mark -> theme . GetInfo(), p_info, OXTThemeGetCurrent() != nil ? OXTThemeGetCurrent() -> getthemedrawinfosize() : 0);
	}
	
	end();
}

uint2 OXTMetaContext::getdepth(void) const
{
	return 32;
}

const OXTColor& OXTMetaContext::getblack(void) const
{
	return OXTscreen -> black_pixel;
}

const OXTColor& OXTMetaContext::getwhite(void) const
{
	return OXTscreen -> white_pixel;
}

const OXTColor& OXTMetaContext::getgray(void) const
{
	return OXTscreen -> gray_pixel;
}

const OXTColor& OXTMetaContext::getbg(void) const
{
	if (getdepth() == 32)
		return OXTscreen -> background_pixel;
	
	return OXTscreen -> white_pixel;
}

// OXT-Beyond: how many dots there are for a point, across and down, in the picture of what is
// drawn through lockgcontext: as many as in that of a mark which the printer can't draw. It had
// one for a point, so a drawing (an icon of the SVG library) was coarse on paper.
static int32_t get_locked_scale(const OXTRectangle& p_clip)
{
	// (A picture of a whole page this fine has 10 million dots)
	return int64_t(p_clip . width) * p_clip . height <= 1024 * 1024 ? 4 : 1;
}

bool OXTMetaContext::lockgcontext(OXTGContextRef& r_ctxt)
{
    // SN-2014-08-25: [[ Bug 13187 ]] Implementation of OXTMetaContext::lockgcontext needed
    //  by the printers.    
    bool t_success;
    OXTGContextRef t_context;
    
    save();

    int32_t t_scale;
    t_scale = get_locked_scale(f_clip);

    t_success = OXTGContextCreate(f_clip.width * t_scale, f_clip.height * t_scale, true, t_context);
    
    if (t_success)
    {
        OXTGContextScaleCTM(t_context, t_scale, t_scale);

        // Set the origin appropriately
        OXTGContextTranslateCTM(t_context, -1.0 * f_clip.x, -1.0*f_clip.y);
        r_ctxt = t_context;
    }
    else
        // OXT-Beyond: nobody calls unlockgcontext then
        restore();
    
    return t_success;
}

void OXTMetaContext::unlockgcontext(OXTGContextRef ctxt)
{
    // SN-2014-08-25: [[ Bug 13187 ]] Implementation of OXTMetaContext::unlockgcontext needed
    //  by the printers.
    OXTGImageRef t_image;
    
    restore();
    
    // Get the image we want to get drawn
    bool t_success = OXTGContextCopyImage(ctxt, t_image);
    OXTGContextRelease(ctxt);
    if (!t_success)
        return;
    
    OXTImageDescriptor t_desc;
    t_desc . has_transform = false;
    t_desc . has_center = false;
    t_desc . filter = kOXTGImageFilterNone;
    t_desc . x_scale = t_desc . y_scale = get_locked_scale(f_clip);
    t_desc . image = t_image;
    t_desc . data_type = kOXTImageDataNone;
    
    // Add the image in the MetaContext drawing queue.
    drawimage(t_desc, 0, 0, f_clip . width, f_clip . height, f_clip . x, f_clip . y);
    
    OXTGImageRelease(t_image);
}

// What is inside of a border goes as far as the middle of its line, which is as wide as the
// inset of the mark
static bool set_inset(OXTContext *p_context, uint2 p_inset)
{
	if (p_inset != 0)
		p_context -> setlineatts(p_inset, LineSolid, CapButt, JoinBevel);
	return p_inset != 0;
}

static bool mark_indirect(OXTContext *p_context, OXTMark *p_mark, OXTMark *p_upto_mark, const OXTRectangle& p_clip)
{
	OXTRectangle t_clip;
	t_clip = OXTU_intersect_rect(p_mark -> clip, p_clip);
	
	if (t_clip . width == 0 || t_clip . height == 0)
		return false;

	bool t_finished;
	t_finished = false;

	if (p_mark == p_upto_mark)
		t_finished = true;
		
	if (p_mark -> type == MARK_TYPE_GROUP)
	{
		p_context -> setopacity(p_mark -> group . opacity);
		p_context -> setfunction(p_mark -> group . function);
		p_context -> setclip(t_clip);

		bool t_have_layer;
		t_have_layer = true;

		if (p_mark -> group . effects == NULL)
			p_context -> begin(true);
		else
			t_have_layer = p_context -> begin_with_effects(p_mark -> group . effects, p_mark -> group . effects_shape);

		if (t_have_layer)
		{
			p_context -> setopacity(255);
			p_context -> setfunction(GXcopy);

			for(OXTMark *t_group_mark = p_mark -> group . head; t_group_mark != NULL; t_group_mark = t_group_mark -> next)
			{
				t_finished = mark_indirect(p_context, t_group_mark, p_upto_mark, t_clip);
				if (t_finished)
					break;
			}
		
			p_context -> end();
		}

		// OXT-Beyond: (these are the group's again. What comes after it was as clear as it.)
		p_context -> setopacity(255);
		p_context -> setfunction(GXcopy);
	}
	else
	{
		if (p_mark -> stroke != NULL)
		{
			p_context -> setlineatts(p_mark -> stroke -> width, p_mark -> stroke -> style, p_mark -> stroke -> cap, p_mark -> stroke -> join);
			if (p_mark -> stroke -> style != LineSolid)
				p_context -> setdashes(p_mark -> stroke -> dash . offset, p_mark -> stroke -> dash . data, p_mark -> stroke -> dash . length);
			p_context -> setmiterlimit(p_mark -> stroke -> miter_limit);
		}
		
		if (p_mark -> fill != NULL)
		{
			p_context -> setforeground(p_mark -> fill -> colour);

			p_context -> setfillstyle(p_mark -> fill -> style, p_mark -> fill -> pattern, p_mark -> fill -> origin . x, p_mark -> fill -> origin . y);

			p_context->setgradient(p_mark->fill->gradient);	
		}
		
		if (p_mark->fill != NULL && p_mark->fill->gradient != NULL)
			p_context->setquality(QUALITY_SMOOTH);
		else
			p_context->setquality(QUALITY_DEFAULT);

		p_context -> setclip(t_clip);
	
		switch(p_mark -> type)
		{
			case MARK_TYPE_LINE:
				p_context -> drawline(p_mark -> line . start . x, p_mark -> line . start . y, p_mark -> line . end . x, p_mark -> line . end . y);
			break;
			
			case MARK_TYPE_POLYGON:
				if (p_mark -> stroke != NULL)
					p_context -> drawlines(p_mark -> polygon . vertices, p_mark -> polygon . count, p_mark -> polygon . closed);
				else
					p_context -> fillpolygon(p_mark -> polygon . vertices, p_mark -> polygon . count);
			break;
			
			case MARK_TYPE_TEXT:
            {
				if (p_mark -> text . background != NULL)
					p_context -> setbackground(p_mark -> text . background -> colour);
                
                OXTAutoStringRef t_string;
                if (p_mark -> text . unicode_override ?
                    !OXTStringCreateWithChars((const unichar_t*)p_mark -> text . data, p_mark -> text . length, &t_string) :
                    !OXTStringCreateWithNativeChars((const char_t*)p_mark -> text . data, p_mark -> text . length, &t_string))
                {
                    OXTNoMemoryTellScript();
                    break;
                }
                
                p_context -> drawtext(p_mark -> text . position . x, p_mark -> text . position . y, *t_string, p_mark -> text . font, p_mark -> text . background != NULL,
                                      p_mark -> text . can_break ? kOXTDrawTextBreak : kOXTDrawTextNoBreak, p_mark -> text . right_to_left ? kOXTDrawTextDirectionRTL : kOXTDrawTextDirectionLTR);

                break;
            }
			
			case MARK_TYPE_RECTANGLE:
				if (p_mark -> stroke != NULL)
					p_context -> drawrect(p_mark -> rectangle . bounds, p_mark -> rectangle . inset > 0);
				else
					p_context -> fillrect(p_mark -> rectangle . bounds, set_inset(p_context, p_mark -> rectangle . inset));
			break;
			
			case MARK_TYPE_ROUND_RECTANGLE:
				if (p_mark -> stroke != NULL)
					p_context -> drawroundrect(p_mark -> round_rectangle . bounds, p_mark -> round_rectangle . radius, p_mark -> round_rectangle . inset > 0);
				else
					p_context -> fillroundrect(p_mark -> round_rectangle . bounds, p_mark -> round_rectangle . radius, set_inset(p_context, p_mark -> round_rectangle . inset));
			break;
			
			case MARK_TYPE_ARC:
				if (p_mark -> stroke != NULL)
				{
					if (p_mark -> arc . complete)
						p_context -> drawsegment(p_mark -> arc . bounds, p_mark -> arc . start, p_mark -> arc . angle, p_mark -> arc . inset > 0);
					else
						p_context -> drawarc(p_mark -> arc . bounds, p_mark -> arc . start, p_mark -> arc . angle, p_mark -> arc . inset > 0);
				}
				else
					p_context -> fillarc(p_mark -> arc . bounds, p_mark -> arc . start, p_mark -> arc . angle, set_inset(p_context, p_mark -> arc . inset));
			break;
			
			case MARK_TYPE_IMAGE:
				p_context -> drawimage(p_mark -> image . descriptor, p_mark -> image . sx, p_mark -> image . sy, p_mark -> image . sw, p_mark -> image . sh, p_mark -> image . dx, p_mark -> image . dy);
			break;
			
			case MARK_TYPE_THEME:
				p_context -> drawtheme(p_mark -> theme . type, (OXTThemeDrawInfo*)p_mark -> theme . GetInfo());
			break;

			case MARK_TYPE_PATH:
			{
				OXTPath *t_path;
				t_path = OXTPath::create_path(p_mark -> path . commands, p_mark -> path . command_count, p_mark -> path . ordinates, p_mark -> path . point_count);
				if (t_path == NULL)
				{
					OXTNoMemoryTellScript();
					break;
				}
				if (p_mark -> stroke != NULL)
					p_context -> drawpath(t_path);
				else
					p_context -> fillpath(t_path, p_mark -> path . evenodd);
				t_path -> release();
			}
			break;
				
			case MARK_TYPE_END:
			case MARK_TYPE_LINK:
			case MARK_TYPE_GROUP:
				break;
		}
	}

	return t_finished;
}

void OXTMetaContext::execute(void)
{
	executegroup(f_state_stack -> root);
}

void OXTMetaContext::executegroup(OXTMark *p_group_mark)
{
	bool t_was_in_layer;
	t_was_in_layer = f_in_layer;
	f_in_layer = f_in_layer || is_layer(p_group_mark);

	for(OXTMark *t_mark = p_group_mark -> group . head; t_mark != NULL; t_mark = t_mark -> next)
	{
		if (canexecute(t_mark))
			domark(t_mark);
		else
			mixmark(t_mark);
	}

	f_in_layer = t_was_in_layer;
}

// Whether a mark is laid over what is under it, as if both were on paper
static bool is_laid_over(uint1 p_function)
{
	return p_function == GXcopy || p_function == GXblendSrcOver;
}

// Whether a group comes onto what is under it as a whole, and not one mark after the other
bool OXTMetaContext::is_layer(const OXTMark *p_group_mark)
{
	return p_group_mark -> group . opacity != 255 || !is_laid_over(p_group_mark -> group . function);
}

// Whether a mark can be mixed in a picture of its own, with nothing under it, which then
// is laid over what is there.
static bool can_be_alone(const OXTMark *p_mark)
{
	if (p_mark -> type != MARK_TYPE_GROUP)
		return true;

	if (!is_laid_over(p_mark -> group . function))
		return false;

	// What an effect does to the colours under it can be seen only on them. (In a group that
	// comes as a whole, only those of the group are under it.)
	if (p_mark -> group . effects != NULL && p_mark -> group . opacity == 255)
		for(uint32_t t_type = 0; t_type < kOXTBitmapEffectType_Count; t_type++)
			if ((p_mark -> group . effects -> mask & (1 << t_type)) != 0 &&
				p_mark -> group . effects -> effects[t_type] . layer . blend_mode != kOXTBitmapEffectBlendModeNormal)
				return false;

	return true;
}

// Whether a mark needs something that only the screen's way of drawing has: a picture that
// is stretched around its centre, whose edges stay as they are, or the dots that stand for a
// pattern that is missing.
static bool needs_mixing(const OXTMark *p_mark)
{
	if (p_mark -> type == MARK_TYPE_IMAGE)
		return p_mark -> image . descriptor . has_center &&
			p_mark -> image . descriptor . transform . b == 0 && p_mark -> image . descriptor . transform . c == 0;

	// (text stays text, in its colour)
	return p_mark -> fill != NULL && p_mark -> type != MARK_TYPE_TEXT &&
		(p_mark -> fill -> style == FillStippled || p_mark -> fill -> style == FillOpaqueStippled);
}

// Whether the printer can draw a mark. A group that it draws as a whole must not have a
// mark in it that needs to be mixed with what is under it: what is under the group would
// come into it.
bool OXTMetaContext::canexecute(OXTMark *p_mark)
{
	return !needs_mixing(p_mark) && candomark(p_mark) &&
		(p_mark -> type != MARK_TYPE_GROUP || !is_layer(p_mark) || canexecutelayer(p_mark));
}

bool OXTMetaContext::canexecutelayer(OXTMark *p_group_mark)
{
	for(OXTMark *t_mark = p_group_mark -> group . head; t_mark != NULL; t_mark = t_mark -> next)
	{
		if (!canexecute(t_mark))
		{
			if (!cancompositeclear() || !can_be_alone(t_mark))
				return false;
		}
		else if (t_mark -> type == MARK_TYPE_GROUP && !is_layer(t_mark) && !canexecutelayer(t_mark))
			return false;
	}

	return true;
}

// Draw a mark that the printer can't: as a picture of it, and of all that is under it.
void OXTMetaContext::mixmark(OXTMark *p_mark)
{
	// Compute the region of the destination we need to rasterize.
	// OXT-Beyond: of what the effects of a group touch, only what the group's clip shows
	OXTRectangle t_dst_clip;
	t_dst_clip = p_mark -> clip;
	if (p_mark -> type == MARK_TYPE_GROUP && p_mark -> group . effects != NULL)
	{
		OXTBitmapEffectsComputeBounds(p_mark -> group . effects, p_mark -> group . effects_shape, t_dst_clip);
		t_dst_clip = OXTU_intersect_rect(t_dst_clip, p_mark -> clip);
	}

	// Get a raster context for the given clip - but only if there is something to
	// render.
	if (t_dst_clip . width == 0 || t_dst_clip . height == 0)
		return;

	OXTGContextRef t_context;
	t_context = nil;
	if (!begincomposite(t_dst_clip, t_context))
		return;

	OXTContext *t_gfx_context;
	t_gfx_context = new (nothrow) OXTGraphicsContext(t_context);
	if (t_gfx_context != nil)
	{
		t_gfx_context -> setprintmode();
		t_gfx_context -> setfunction(GXcopy);
		t_gfx_context -> setopacity(255);

		// OXT-Beyond: in a group that the printer draws as a whole, what is under the mark is
		//   there. (It came into the group with the picture, and what is seen through was drawn
		//   with the opacity of the group for a second time.)
		if (f_in_layer)
			mark_indirect(t_gfx_context, p_mark, nil, t_dst_clip);
		else
		{
			// Render all marks from the bottom up to and including the current mark - clipped
			// by the dst bounds.
			// PM-2014-11-25: [[ Bug 14093 ]] nil-check to prevent a crash
			for(OXTMark *t_raster_mark = f_state_stack -> root -> group . head; t_raster_mark != p_mark -> next && t_raster_mark != NULL; t_raster_mark = t_raster_mark -> next)
				if (mark_indirect(t_gfx_context, t_raster_mark, p_mark, t_dst_clip))
					break;
		}

		delete t_gfx_context;
	}

	endcomposite();
	executelinks(p_mark);
}

// OXT-Beyond: a link is a place on the page, which the picture of a mark does not have
void OXTMetaContext::executelinks(OXTMark *p_mark)
{
	if (p_mark -> type == MARK_TYPE_LINK)
		domark(p_mark);
	else if (p_mark -> type == MARK_TYPE_GROUP)
		for(OXTMark *t_mark = p_mark -> group . head; t_mark != NULL; t_mark = t_mark -> next)
			executelinks(t_mark);
}

void OXTMetaContext::new_fill_foreground(void)
{
	if (f_fill_foreground_used || f_fill_foreground == NULL)
	{
		OXTMarkFill *t_new_fill = f_heap . allocate<OXTMarkFill>();
		if (t_new_fill != NULL)
		{
			// OXT-Beyond: what is not set anew stays as it is, as on the screen
			if (f_fill_foreground != NULL)
			{
				*t_new_fill = *f_fill_foreground;
				OXTPatternRetain(t_new_fill -> pattern);
			}
			else
			{
				t_new_fill -> style = FillSolid;
				t_new_fill -> colour = getblack();
				t_new_fill -> pattern = NULL;
				t_new_fill -> origin . x = 0;
				t_new_fill -> origin . y = 0;
				t_new_fill -> gradient = NULL;
			}

			t_new_fill -> previous = f_fill_foreground;
			f_fill_foreground = t_new_fill;
		}
		OXTMust(f_fill_foreground != NULL);
		
		f_fill_foreground_used = false;
	}
}

void OXTMetaContext::new_fill_background(void)
{
	if (f_fill_background_used || f_fill_background == NULL)
	{
		OXTMarkFill *t_new_fill = f_heap . allocate<OXTMarkFill>();
		if (t_new_fill != NULL)
		{
			t_new_fill -> style = FillSolid;
			t_new_fill -> colour = getwhite();
			t_new_fill -> pattern = NULL;
			t_new_fill -> origin . x = 0;
			t_new_fill -> origin . y = 0;
			t_new_fill -> gradient = NULL;

			t_new_fill -> previous = f_fill_background;
			f_fill_background = t_new_fill;
		}
		OXTMust(f_fill_background != NULL);
		
		f_fill_background_used = false;
	}
}

void OXTMetaContext::new_stroke(void)
{
	if (f_stroke_used || f_stroke == NULL)
	{
		OXTMarkStroke *t_new_stroke = f_heap . allocate<OXTMarkStroke>();
		if (t_new_stroke != NULL)
		{
			// OXT-Beyond: what is not set anew stays as it is, as on the screen. (Where only
			//   the miter limit changed, the line was one point wide.)
			if (f_stroke != NULL)
				*t_new_stroke = *f_stroke;
			else
			{
				t_new_stroke -> width = 0;
				t_new_stroke -> style = LineSolid;
				t_new_stroke -> cap = CapButt;
				t_new_stroke -> join = JoinBevel;
				t_new_stroke -> dash . data = NULL;
				t_new_stroke -> dash . length = 0;
				t_new_stroke -> dash . offset = 0;
				t_new_stroke -> miter_limit = MITER_LIMIT;
			}
			f_stroke = t_new_stroke;
		}
		OXTMust(f_stroke != NULL);
		
		f_stroke_used = false;
	}
}

template<typename T> T *OXTMetaContext::new_array(uint4 p_size)
{
	return f_heap . heap_t::allocate_array<T>(p_size);
}

OXTMark *OXTMetaContext::new_mark(uint4 p_type, bool p_stroke, bool p_fill)
{
	static uint4 s_mark_sizes[] =
	{
		0,
		sizeof(OXTMarkLine),
		sizeof(OXTMarkPolygon),
		sizeof(OXTMarkText),
		sizeof(OXTMarkRectangle),
		sizeof(OXTMarkRoundRectangle),
		sizeof(OXTMarkArc),
		sizeof(OXTMarkImage),
		sizeof(OXTMarkTheme),
		sizeof(OXTMarkGroup),
		sizeof(OXTMarkLink),
		sizeof(OXTMarkPath),
	};
	
	// IM-2013-06-11: dynamically allocate sufficient memory for a
	// OXTThemeDrawInfo struct (previous fixed size of 64bytes was too
	// small.
	uint32_t t_mark_size;
	t_mark_size = sizeof(OXTMarkHeader) + s_mark_sizes[p_type];
	if (p_type == MARK_TYPE_THEME && OXTThemeGetCurrent() != nil)
		t_mark_size += OXTThemeGetCurrent()->getthemedrawinfosize();
		
	OXTMark *t_mark;
	t_mark = f_heap . allocate<OXTMark>(t_mark_size);
	if (t_mark != NULL)
	{
		if (p_stroke)
		{
			if (f_stroke == NULL)
				new_stroke();
		}
		
		if (p_stroke || p_fill)
		{
				if (f_fill_foreground == NULL)
					new_fill_foreground();
		}
		
		t_mark -> type = (OXTMarkType)p_type;
		t_mark -> stroke = (p_stroke ? f_stroke : NULL);
		t_mark -> fill = (p_stroke || p_fill ? f_fill_foreground : NULL);
		
		if (p_stroke)
			f_stroke_used = true;
		
		if (p_fill || p_stroke)
			f_fill_foreground_used = true;
			
		t_mark -> clip = f_clip;
		
		if (f_state_stack != NULL)
		{
			assert(f_state_stack -> root != NULL && f_state_stack -> root -> type == MARK_TYPE_GROUP);

			t_mark -> previous = f_state_stack -> root -> group . tail;
			t_mark -> next = NULL;
			
			if (t_mark -> previous != NULL)
				t_mark -> previous -> next = t_mark;
			else
				f_state_stack -> root -> group . head = t_mark;
				
			f_state_stack -> root -> group . tail = t_mark;
		}
	}
	
	return t_mark;
}

void OXTMetaContext::rectangle_mark(bool p_stroke, bool p_fill, const OXTRectangle& rect, bool inside)
{
	OXTMark *t_mark;
	t_mark = new_mark(MARK_TYPE_RECTANGLE, p_stroke, p_fill);
	if (t_mark != NULL)
	{
		t_mark -> rectangle . bounds = rect;
        // MM-2014-04-23: [[ Bug 11884 ]] Store by how much we want to inset (rather than we just want to inset).
        // SN-2014-08-25: [[ Bug 13187 ]] Makes sure that there is an f_stroke for this context
		t_mark -> rectangle . inset = (inside && f_stroke) ? f_stroke -> width : 0 ;
	}
}

void OXTMetaContext::round_rectangle_mark(bool p_stroke, bool p_fill, const OXTRectangle& rect, uint2 radius, bool inside)
{
	OXTMark *t_mark;
	t_mark = new_mark(MARK_TYPE_ROUND_RECTANGLE, p_stroke, p_fill);
	if (t_mark != NULL)
	{
		t_mark -> round_rectangle . bounds = rect;
		t_mark -> round_rectangle . radius = radius;
        // MM-2014-04-23: [[ Bug 11884 ]] Store by how much we want to inset (rather than we just want to inset).
        // SN-2014-08-25: [[ Bug 13187 ]] Makes sure that there is an f_stroke for this context
		t_mark -> round_rectangle . inset = (inside && f_stroke) ? f_stroke -> width : 0 ;
	}
}

void OXTMetaContext::polygon_mark(bool p_stroke, bool p_fill, OXTPoint *p_vertices, uint2 p_arity, bool p_closed)
{
	OXTPoint *t_vertices;
	t_vertices = new_array<OXTPoint>(p_arity);
	if (t_vertices == NULL)
		return;

	OXTMark *t_mark;
	
	t_mark = new_mark(MARK_TYPE_POLYGON, p_stroke, p_fill);
	if (t_mark != NULL)
	{
		t_mark -> polygon . count = p_arity;
		t_mark -> polygon . vertices = t_vertices;
		if (p_arity != 0)
			memcpy(t_mark -> polygon . vertices, p_vertices, sizeof(OXTPoint) * p_arity);
		t_mark -> polygon . closed = p_closed;
	}
}

// A square around the middle of the point's pixel. One whose sides are an even number of
// pixels ends in the middles of others, as polygons do and rectangles do not.
void OXTMetaContext::dot_mark(const OXTPoint& p_point)
{
	uint2 t_width;
	t_width = f_stroke != NULL && f_stroke -> width != 0 ? f_stroke -> width : 1;

	int2 t_x, t_y;
	t_x = p_point . x - t_width / 2;
	t_y = p_point . y - t_width / 2;

	if (t_width % 2 != 0)
	{
		rectangle_mark(false, true, OXTRectangleMake(t_x, t_y, t_width, t_width), false);
		return;
	}

	OXTPoint t_corners[] =
	{
		{t_x, t_y},
		{(int2)(t_x + t_width), t_y},
		{(int2)(t_x + t_width), (int2)(t_y + t_width)},
		{t_x, (int2)(t_y + t_width)},
	};
	polygon_mark(false, true, t_corners, 4, true);
}

void OXTMetaContext::arc_mark(bool p_stroke, bool p_fill, const OXTRectangle& p_bounds, uint2 p_start, uint2 p_angle, bool p_complete, bool inside)
{
	OXTMark *t_mark;
	
	t_mark = new_mark(MARK_TYPE_ARC, p_stroke, p_fill);
	if (t_mark != NULL)
	{
		t_mark -> arc . bounds = p_bounds;
		t_mark -> arc . start = p_start;
		t_mark -> arc . angle = p_angle;
		t_mark -> arc . complete = p_complete;
        // MM-2014-04-23: [[ Bug 11884 ]] Store by how much we want to inset (rather than we just want to inset).
        // SN-2014-08-25: [[ Bug 13187 ]] Makes sure that there is an f_stroke for this context
		t_mark -> arc . inset = (inside && f_stroke) ? f_stroke -> width : 0 ;
	}
}

void OXTMetaContext::path_mark(bool p_stroke, bool p_fill, OXTPath *p_path, bool p_evenodd)
{
	// OXT-Beyond: (both ordinates of each point; the second half of them was left out)
	uint4 t_command_count, t_point_count;
	p_path -> get_lengths(t_command_count, t_point_count);

	uint1 *t_commands;
	t_commands = new_array<uint1>(t_command_count);
	int4 *t_ordinates;
	t_ordinates = new_array<int4>(t_point_count * 2);
	if (t_commands == NULL || t_ordinates == NULL)
		return;

	OXTMark *t_mark;
	t_mark = new_mark(MARK_TYPE_PATH, p_stroke, p_fill);
	if (t_mark != NULL)
	{
		t_mark -> path . command_count = t_command_count;
		t_mark -> path . point_count = t_point_count;
		t_mark -> path . evenodd = p_evenodd;
		t_mark -> path . commands = t_commands;
		t_mark -> path . ordinates = t_ordinates;
		memcpy(t_mark -> path . commands, p_path -> get_commands(), t_mark -> path . command_count);
		if (t_mark -> path . point_count != 0)
			memcpy(t_mark -> path . ordinates, p_path -> get_ordinates(), t_mark -> path . point_count * 2 * sizeof(int4));
	}
}
