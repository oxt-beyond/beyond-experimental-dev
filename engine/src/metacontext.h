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

#ifndef __META_CONTEXT_H
#define __META_CONTEXT_H

#ifndef __CONTEXT_H
#include "context.h"
#endif

#include "nomemory.h"

// A meta-context is an implementation of the OXTContext interface which records
// all drawing primitives allowing global analysis to be done before rendering.
// This is necessary for printing, since such target devices will not support the
// full range of graphics operations needed.
//
// The OXTMetaContext base-class requires three virtual methods to be implemented.
//
// domark:
//   This should render the given mark to the target device. You can assume that
//   the mark trys to do nothing that the target device will not support
// begincomposite:
//   This should return a raster context covering the rectangle passed in. This
//   context is used to render all pixels affected by the mark
// endcomposite:
//   This should take the raster context and render the image to the target
//   device. It is called when begincomposite was successful.
//
// At present, a platform specific implementation of the OXTPrinter will create
// a derived meta-context when 'beginrendering' is called, executing the contents
// of the context on 'endrendering'.

struct OXTMark;
struct OXTMarkState;
struct OXTMarkStroke;
struct OXTMarkFill;

class heap_t
{
public:
	heap_t(void)
	{
		f_chunks = NULL;
	}
	
	~heap_t(void)
	{
		while(f_chunks != NULL)
		{
			chunk_t *t_previous = f_chunks -> previous;
			free(f_chunks);
			f_chunks = t_previous;
		}
	}
	
	template<typename T> T *allocate(void)
	{
		return allocate<T>(sizeof(T));
	}
	
	template<typename T> T *allocate_array(uint4 count)
	{
		return allocate<T>(count * sizeof(T));
	}
	
	template<typename T> T *allocate(uint4 size)
	{
		// (what is here has pointers and real8s in it, whose place is a multiple of eight)
		size = (size + 7) & ~7;
		
		if (f_chunks == NULL || f_chunks -> remaining < size)
			if (!extend(size))
				return NULL;
				
		void *t_data;
		f_chunks -> remaining -= size;
		t_data = f_chunks -> frontier;
		f_chunks -> frontier = (uint1 *)f_chunks -> frontier + size;
		
		return (T *)t_data;
	}
	
private:
	struct chunk_t
	{
		chunk_t *previous;
		void *frontier;
		uint4 remaining;
	};
	
	chunk_t *f_chunks;
	
	bool extend(uint4 p_size)
	{
		// MW-2008-03-10: [[ Bug 5469 ]] Hmmm... for some strange reason I got it into my
		//   head that 'realloc' wouldn't move a block if you resize it as smaller... I was
		//   wrong!!!!
		p_size = (p_size + sizeof(chunk_t) + 4095) & ~4095;
		
		chunk_t *t_chunk;
		t_chunk = (chunk_t *)malloc(p_size);
		if (t_chunk != NULL)
		{
			t_chunk -> previous = f_chunks;
			t_chunk -> frontier = t_chunk + 1;
			t_chunk -> remaining = p_size - sizeof(chunk_t);
			f_chunks = t_chunk;
		}
		else
		{
			// (the page then lacks what had to be kept here)
			OXTNoMemoryTellScript();
			return false;
		}
			
		return true;
	}
};

struct OXTMarkImage;

// The dashes of a line: how long each is, and where in them it begins
struct OXTMarkDashes
{
	uint1 *data;
	uint2 length;
	uint2 offset;
};

class OXTMetaContext: public OXTContext
{
public:
	OXTMetaContext(const OXTRectangle& p_page);
	~OXTMetaContext(void);

	// MW-2009-06-10: [[ Bitmap Effects ]]
	void begin(bool p_group);
	bool begin_with_effects(OXTBitmapEffectsRef effects, const OXTRectangle& shape);
	void end(void);
	
	OXTContextType gettype(void) const;
	
	bool changeopaque(bool p_new_value);
	void setprintmode(void);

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
	void setfillstyle(uint2 style, OXTPatternRef p_pattern, int2 x, int2 y);
	void getfillstyle(uint2& style, OXTPatternRef& r_pattern, int2& x, int2& y);
	void setlineatts(uint2 linesize, uint2 linestyle, uint2 capstyle, uint2 joinstyle);
	void getlineatts(uint2& linesize, uint2& linestyle, uint2& capstyle, uint2& joinstyle);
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

	void applywindowshape(OXTWindowShape *p_mask, unsigned int p_update_width, unsigned int p_update_height);

	void drawtheme(OXTThemeDrawType type, OXTThemeDrawInfo* p_parameters);

	bool lockgcontext(OXTGContextRef& r_ctxt);
	void unlockgcontext(OXTGContextRef ctxt);
	
	OXTGAffineTransform getdevicetransform(void) { return OXTGAffineTransformMakeIdentity(); }

	uint2 getdepth(void) const;
	const OXTColor& getblack(void) const;
	const OXTColor& getwhite(void) const;
	const OXTColor& getgray(void) const;
	const OXTColor& getbg(void) const;
	
	void execute(void);

protected:
	// Execute the contents of the given group mark - used by derived classes
	// when doing a group mark.
	void executegroup(OXTMark *group_mark);

	// Return 'true' if the current group mark can be handled natively.
	virtual bool candomark(OXTMark *p_mark) = 0;

	// Execute the given mark - this should result in the appropriate drawing
	// primitives being executed on the target device.
	virtual void domark(OXTMark *p_mark) = 0;

	// Begin rendering into an offscreen buffer for a drawing operation not
	// supported by the target device.
	virtual bool begincomposite(const OXTRectangle &p_region, OXTGContextRef &r_context) = 0;

	// Render the offscreen buffer to the target device.
	virtual void endcomposite(void) = 0;

	// Return 'true' if what is under a picture can be seen through the pixels of
	// it that are partly clear.
	virtual bool cancompositeclear(void) = 0;

private:
	uint1 f_function;
	uint1 f_opacity;
	OXTRectangle f_clip;
	OXTMarkStroke *f_stroke;
	// What setdashes was given, for the lines that have dashes (setlineatts)
	OXTMarkDashes f_dashes;
	OXTMarkFill *f_fill_foreground;
	OXTMarkFill *f_fill_background;
    // SN-2014-08-25: [[ Bug 13187 ]] MarkImage added to save the image to be drawn
    OXTMarkImage *f_image;
	bool f_stroke_used;
	bool f_fill_foreground_used;
	bool f_fill_background_used;
	
	OXTMarkState *f_state_stack;

	// Whether what is executed is in a group that comes onto the page as a whole
	bool f_in_layer;
	
	// What save() keeps for restore(): the clip, and what is filled with (NULL if nothing
	// has said it yet)
	struct Saved
	{
		OXTRectangle clip;
		const OXTMarkFill *fill;
	};
	Saved *m_saved_stack;
	uint32_t m_saved_stack_size;
	uint32_t m_saved_stack_index;
	
	heap_t f_heap;

	OXTMark *new_mark(uint4 p_type, bool p_stroke, bool p_fill);
	template<typename T> T *new_array(uint4 p_size);
	void new_fill_foreground(void);
	void new_fill_background(void);
	void new_stroke(void);
	void set_fill_foreground_style(uint2 style, OXTPatternRef pattern, int2 x, int2 y);

	static bool is_layer(const OXTMark *group_mark);
	bool canexecute(OXTMark *mark);
	bool canexecutelayer(OXTMark *group_mark);
	void mixmark(OXTMark *mark);
	void executelinks(OXTMark *mark);
	
	void rectangle_mark(bool p_stroke, bool p_fill, const OXTRectangle& rect, bool inside);
	void round_rectangle_mark(bool p_stroke, bool p_fill, const OXTRectangle& rect, uint2 radius, bool inside);
	void polygon_mark(bool p_stroke, bool p_fill, OXTPoint *p_vertices, uint2 p_arity, bool p_closed);
	void dot_mark(const OXTPoint& p_point);
	void arc_mark(bool p_stroke, bool p_fill, const OXTRectangle& p_bounds, uint2 p_start, uint2 p_angle, bool p_complete, bool inside);
	void path_mark(bool stroke, bool fill, OXTPath *path, bool evenodd);
};


enum OXTMarkType
{
	MARK_TYPE_END,
	MARK_TYPE_LINE,
	MARK_TYPE_POLYGON,
	MARK_TYPE_TEXT,
	MARK_TYPE_RECTANGLE,
	MARK_TYPE_ROUND_RECTANGLE,
	MARK_TYPE_ARC,
	MARK_TYPE_IMAGE,
	MARK_TYPE_THEME,
	MARK_TYPE_GROUP,
	MARK_TYPE_LINK,
	MARK_TYPE_PATH
};

struct OXTMarkLine
{
	OXTPoint start;
	OXTPoint end;
};

struct OXTMarkPolygon
{
	OXTPoint *vertices;
	uint2 count;
	bool closed;
};

struct OXTMarkRectangle
{
	OXTRectangle bounds;
    // MM-2014-04-23: [[ Bug 11884 ]] Store by how much we want to inset (rather than we just want to inset).
	uint2 inset;
};

struct OXTMarkRoundRectangle
{
	OXTRectangle bounds;
	uint2 radius;
    // MM-2014-04-23: [[ Bug 11884 ]] Store by how much we want to inset (rather than we just want to inset).
	uint2 inset;
};

struct OXTMarkArc
{
	OXTRectangle bounds;
	uint2 start, angle;
    bool complete : 1;
    // MM-2014-04-23: [[ Bug 11884 ]] Store by how much we want to inset (rather than we just want to inset).
	uint2 inset;
};

struct OXTMarkImage
{
	// The details of the image to be rendered.
	OXTImageDescriptor descriptor;

	// The part of the image to be rendered in src pixels *after*
	// rotation and scaling has been applied.
	int2 sx, sy;
	uint2 sw, sh;

	// The place to render the top-left of the src rect
	int2 dx, dy;

	// OXT-Beyond: how many pixels of the image there are for a point, across and down. (Where
	// nothing has set it, that is 0.)
	OXTGFloat xscale(void) const { return descriptor . x_scale == 0 ? 1 : descriptor . x_scale; }
	OXTGFloat yscale(void) const { return descriptor . y_scale == 0 ? 1 : descriptor . y_scale; }

    // SN-2014-08-25: [[ Bug 13187 ]] Added to allow listing of MarkImages
    OXTMarkImage *previous;
};

struct OXTMarkText
{
	OXTMarkFill *background;
    OXTFontRef font;
	// OXT-Beyond: a text can begin between two points, as on the screen
	struct
	{
		coord_t x;
		coord_t y;
	} position;
	void *data;
	uindex_t length;
	bool unicode_override;
	// OXT-Beyond: how drawtext was asked to draw it, which was dropped
	bool right_to_left;
	bool can_break;
};

struct OXTMarkTheme
{
	OXTThemeDrawType type;

	// The info stands after it (OXTMetaContext::new_mark)
	void *GetInfo(void) { return this + 1; }
};

// MW-2009-06-14: [[ Bitmap Effects ]] Added reference to any effects that may
//   have been requested with the group.
struct OXTMarkGroup
{
	OXTMark *head;
	OXTMark *tail;
	uint1 opacity;
	uint1 function;
	OXTBitmapEffectsRef effects;
	OXTRectangle effects_shape;
};

struct OXTMarkStroke
{
	uint2 style;
	uint2 width;
	uint2 cap;
	uint2 join;
	// (without any, the line is a solid one)
	OXTMarkDashes dash;
	real8 miter_limit;
};

struct OXTMarkFill
{
	uint2 style;
	OXTColor colour;
	OXTPatternRef pattern;
	OXTPoint origin;
	OXTGradientFill *gradient;

	OXTMarkFill *previous;
};

struct OXTMarkLink
{
	// As UTF-8, or NULL if there was no memory for it.
	char *text;
	OXTRectangle region;
};

struct OXTMarkPath
{
	uint32_t command_count;
	uint1 *commands;
	// (two ordinates each)
	uint32_t point_count;
	int4 *ordinates;
	bool evenodd;
};

struct OXTMarkHeader
{
	OXTMarkType type;
	OXTMark *next;
	OXTMark *previous;
	OXTRectangle clip;
	OXTMarkStroke *stroke;
	OXTMarkFill *fill;
};

struct OXTMark
{
	OXTMarkType type;
	OXTMark *next;
	OXTMark *previous;
	OXTRectangle clip;
	OXTMarkStroke *stroke;
	OXTMarkFill *fill;
	union
	{
		OXTMarkLine line;
		OXTMarkPolygon polygon;
		OXTMarkRectangle rectangle;
		OXTMarkRoundRectangle round_rectangle;
		OXTMarkArc arc;
		OXTMarkImage image;
		OXTMarkText text;
		OXTMarkTheme theme;
		OXTMarkGroup group;
		OXTMarkLink link;
		OXTMarkPath path;
	};
};

struct OXTMarkState
{
	OXTMarkState *parent;
	uint4 nesting;
	OXTMark *root;
};


#endif
