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
#include "oxtio.h"


#include "util.h"
#include "undolst.h"
#include "sellst.h"
#include "image.h"
#include "button.h"
#include "stack.h"
#include "card.h"
#include "oxterror.h"
#include "objectstream.h"

#include "context.h"
#include "graphics.h"

#include "globals.h"
#include "inputstate.h"
#include "toolstate.h"
#include "interface-settings.h"

#include "graphics_util.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

void surface_combine_blendSrcOver_masked(void *p_dst, int32_t p_dst_stride, const void *p_src, uint32_t p_src_stride, uint32_t p_width, uint32_t p_height, uint8_t p_opacity);

////////////////////////////////////////////////////////////////////////////////

bool OXTImageAllocMask(uint32_t p_width, uint32_t p_height, OXTGRaster &r_mask)
{
	r_mask.width = p_width;
	r_mask.height = p_height;
	r_mask.stride = p_width;
	r_mask.format = kOXTGRasterFormat_A;
	r_mask.pixels = nil;
	if (OXTMemoryAllocate(r_mask.height * r_mask.stride, r_mask.pixels))
	{
		OXTMemoryClear(r_mask.pixels, r_mask.height * r_mask.stride);
		return true;
	}
	else
		return false;
}

void OXTImageFreeMask(OXTGRaster &p_mask)
{
	OXTMemoryDeallocate(p_mask.pixels);
	p_mask.pixels = nil;
}

////////////////////////////////////////////////////////////////////////////////

#define MIN_SELRECT 3

#define PEMPTY MAXINT2
#define PSTACKSIZE 4096

////////////////////////////////////////////////////////////////////////////////

bool OXTMutableImageRep::LockImageFrame(uindex_t p_frame, OXTGFloat p_density, OXTGImageFrame& r_frame)
{
	if (p_frame > 0)
		return false;

	OXTGRaster t_raster;
	t_raster = OXTImageBitmapGetOXTGRaster(m_bitmap, true);
	
    OXTGImageFrame t_frame;
    t_frame.x_scale = t_frame.y_scale = 1.0;
    
	if (!OXTGImageCreateWithRasterNoCopy(t_raster, t_frame.image))
		return false;

	Retain();

    r_frame = t_frame;

	return true;
}

void OXTMutableImageRep::UnlockImageFrame(uindex_t p_index, OXTGImageFrame& p_frame)
{
	if (p_index > 0)
		return;

	OXTGImageRelease(p_frame.image);

	Release();
}

bool OXTMutableImageRep::LockBitmap(uindex_t p_frame, OXTGFloat p_density, OXTImageBitmap *&r_bitmap)
{
    OXTAssert(m_locked_bitmap == nullptr);
    
	if (p_frame > 0)
		return false;
	
	if (!OXTImageCopyBitmap(m_bitmap, m_locked_bitmap))
		return false;
	OXTImageBitmapUnpremultiply(m_locked_bitmap);
	
	Retain();
	
	r_bitmap = m_locked_bitmap;
	
	return true;
}

void OXTMutableImageRep::UnlockBitmap(uindex_t p_index, OXTImageBitmap *p_bitmap)
{
	// (Where LockBitmap had no memory for it there is none, and no reference to give back)
	if (p_index > 0 || p_bitmap == nil || p_bitmap != m_locked_bitmap)
		return;
	
	OXTImageFreeBitmap(m_locked_bitmap);
	m_locked_bitmap = nil;
	
	Release();
}

uindex_t OXTMutableImageRep::GetFrameCount()
{
	return 1;
}

bool OXTMutableImageRep::GetFrameDuration(uindex_t p_index, uint32_t &r_duration)
{
	if (p_index > 0)
		return false;
	
	r_duration = 0;
	return true;
}

bool OXTMutableImageRep::GetGeometry(uindex_t &r_width, uindex_t &r_height)
{
	r_width = m_bitmap->width;
	r_height = m_bitmap->height;

	return true;
}

uint32_t OXTMutableImageRep::GetDataCompression()
{
	return F_RLE;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTMutableImageRep::Create(OXTImage *p_owner, OXTImageBitmap *p_bitmap, OXTMutableImageRep *&r_rep)
{
	OXTImageBitmap *t_bitmap = nil;
	if (!OXTImageCopyBitmap(p_bitmap, t_bitmap))
		return false;

	OXTMutableImageRep *t_rep = new (nothrow) OXTMutableImageRep(p_owner, t_bitmap);
	if (t_rep == nil)
	{
		OXTImageFreeBitmap(t_bitmap);
		return false;
	}

	r_rep = t_rep;
	return true;
}

OXTMutableImageRep::OXTMutableImageRep(OXTImage *p_owner, OXTImageBitmap *p_bitmap)
{
	m_owner = p_owner;
	rect = m_owner->getrect();

	m_bitmap = p_bitmap;
	m_selection_image = nil;
	m_rub_image = nil;

	m_draw_mask.pixels = nil;

	mx = my = 0;
	startx = starty = 0;
	state = 0;
	OXTU_set_rect(selrect, 0, 0, 0, 0);

	drawtool = T_UNDEFINED;
	erasing = False;
	OXTU_set_rect(newrect, 0, 0, 0, 0);
	points = NULL;
	polypoints = 0;
	grabbed = false;

	m_locked_bitmap = nil;
	m_gframe.image = nil;
	
	m_gframe.x_scale = m_gframe.y_scale = 1.0;
    
    m_is_locked = false;
}

OXTMutableImageRep::~OXTMutableImageRep()
{
	dropdraw();

	OXTImageFreeBitmap(m_bitmap);
	OXTImageFreeBitmap(m_selection_image);

	OXTImageFreeBitmap(m_locked_bitmap);
	OXTGImageRelease(m_gframe.image);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTMutableImageRep::copy_selection(OXTImageBitmap *&r_bitmap)
{
	if (!has_selection())
		return OXTImageCopyBitmap(m_bitmap, r_bitmap);
	else if (state & CS_BEEN_MOVED)
		return m_selection_image != nil && OXTImageCopyBitmap(m_selection_image, r_bitmap);
	else
		return OXTImageCopyBitmapRegion(m_bitmap, selrect, r_bitmap);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTMutableImageRep::has_selection()
{
	return state & CS_OWN_SELECTION;
}

bool OXTMutableImageRep::isbusy() const
{
	return (state & (CS_DRAW | CS_DRAG | CS_OWN_SELECTION)) != 0;
}

////////////////////////////////////////////////////////////////////////////////

Boolean OXTMutableImageRep::image_mfocus(int2 x, int2 y)
{
	mx = x; my = y;

	if (isdrawing())
	{
		continuedraw();
		return True;
	}

	if (state & CS_OWN_SELECTION)
	{
		if (m_owner->getstack() -> gettool(m_owner) == T_SELECT)
			return True;
		else
			endsel();
	}
	return False;
}

Boolean OXTMutableImageRep::image_mdown(uint2 which)
{
	// Only a polygon goes on with another click. Any other drawing would have ended before
	// it, if the image had been told that the button was let go.
	if (isdrawing() && drawtool != T_POLYGON)
		dropdraw();

	switch(which)
	{
	case Button3:
		if (!(state & CS_DRAW))
			erasing = True;
		[[fallthrough]];
	case Button1:
		if (state & CS_DRAW)
		{
			OXTAssert(points != nil);
			if ((mx == points[0].x && my == points[0].y)
			    || (which == Button1 && erasing)
			    || (which == Button3 && !erasing))
			{
				if (mx == points[0].x && my == points[0].y)
					points[polypoints++] = points[0];
				enddraw();
				erasing = False;
			}
			else
				if (polypoints < OXTscreen->getmaxpoints() - 1)
				{
					points[polypoints].x = mx;
					points[polypoints].y = my;
					polypoints++;

					// (Without memory for it the line before this one is not seen until the
					// polygon is done, and is drawn then)
					OXTImageBitmap *t_rub_image = nil;
					if (OXTImageCopyBitmap(m_bitmap, t_rub_image))
					{
						OXTImageFreeBitmap(m_rub_image);
						m_rub_image = t_rub_image;
					}
					else
						OXTNoMemoryTellScript();

					startx = mx;
					starty = my;
				}
			return True;
		}
		else
		{
			// (The image, and this, can be gone after it)
			startdraw();
			return True;
		}
		default:
			break;
	}
	
	return False;
}

Boolean OXTMutableImageRep::image_doubledown(uint2 which)
{
	return isdrawing() && drawtool == T_POLYGON
	        && (which == Button1 || (which == Button3 && erasing));
}

Boolean OXTMutableImageRep::image_doubleup(uint2 which)
{
	if (isdrawing() && drawtool == T_POLYGON
	        && (which == Button1 || (which == Button3 && erasing)))
	{
		enddraw();
		erasing = False;
		return True;
	}
	return False;
}

Boolean OXTMutableImageRep::image_mup(uint2 which)
{
	switch(m_owner->getstack() -> gettool(m_owner))
	{
	case T_BROWSE:
	case T_IMAGE:
	case T_POINTER:
	case T_HELP:
		return False;
	case T_POLYGON:
		return True;
	default:
		if (state & (CS_DRAW | CS_DRAG | CS_MAG_DRAG))
			enddraw();
		erasing = False;
		return True;
	}
	return False;
}

///////////////////////////////////////////////////////////////////////////////

void OXTMutableImageRep::drawsel(OXTDC *dc)
{
	if (state & CS_OWN_SELECTION)
	{
		if (state & CS_BEEN_MOVED && m_selection_image != nil)
		{
			OXTImageDescriptor t_image;
			memset(static_cast<void *>(&t_image), 0, sizeof(OXTImageDescriptor));

			OXTGRaster t_raster;
			t_raster = OXTImageBitmapGetOXTGRaster(m_selection_image, true);
			
			OXTGImageRef t_gimage;
			t_gimage = nil;
			
			OXTMust(OXTGImageCreateWithRasterNoCopy(t_raster, t_gimage));
			
			t_image . image = t_gimage;
			
			dc -> drawimage(t_image, 0, 0, selrect . width, selrect . height, selrect . x + rect . x, selrect . y + rect . y);
			
			OXTGImageRelease(t_gimage);
		}
		drawselrect(dc);
	}
}

void OXTMutableImageRep::drawselrect(OXTDC *dc)
{
	if (OXTInputIsDragging())
		return;
	dc->setlineatts(0, LineDoubleDash, CapButt, JoinBevel);
	dc->setforeground(OXTscreen->getblack());
	dc->setbackground(OXTscreen->getwhite());

	uint16_t t_dashcount;
	uint8_t *t_dashlist;
	int8_t t_dashoffset;
	t_dashcount = m_owner->getdashes(t_dashlist, t_dashoffset);

	dc->setdashes(t_dashoffset, t_dashlist, t_dashcount);
	OXTRectangle trect = selrect;
	trect.x += rect.x;
	trect.y += rect.y;
	dc->drawrect(trect);
	dc->setlineatts(0, LineSolid, CapButt, JoinBevel);
	dc->setbackground(OXTscreen->zero_pixel);
}

///////////////////////////////////////////////////////////////////////////////

void OXTMutableImageRep::startdraw()
{
	OXTImage::editedimage = m_owner;

	Tool t_tool = m_owner->getstack()->gettool(m_owner);

	startx = mx;
	starty = my;
	OXTRectangle brect;
	brect.width = brect.height = 0;
	OXTImage *t_active = OXTImage::getactive();
	if (t_active != nil && t_active != m_owner
	        && t_tool == T_SELECT)
		t_active->endsel();

	state |= CS_EDITED;
	
	// (Nothing is drawn when a handler of undoChanged gives the image another size)
	bool t_to_size = m_owner->iseditingtosize();
	if (!saveundo() || t_to_size != m_owner->iseditingtosize())
		return;

	OXTImage::editedimage = m_owner;
	drawtool = t_tool;
	switch (t_tool)
	{
	case T_BRUSH:
	case T_SPRAY:
	case T_ERASER:
		// Note that in brush/spray/eraser mode, we accumulate the mask that has
		// been affected.
		// (Without memory for what a tool needs nothing is drawn: candraw() says so below)
		if (!OXTImageAllocMask(rect.width, rect.height, m_draw_mask))
		{
			OXTNoMemoryTellScript();
			break;
		}
		brect = drawbrush(t_tool);
		state |= CS_DRAW;
		break;
	case T_BUCKET:
		if (OXTU_point_in_rect(rect, mx, my))
			drawbucket();
		brect = rect;
		break;
	case T_POLYGON:
		OXTscreen->grabpointer(m_owner->getw());
		grabbed = true;
		if (!startrub())
			break;
		brect = drawline(True);
		[[fallthrough]];
	case T_CURVE:
		// OXT-Beyond: the paint tools' points are made with new[], so they
		//   are freed with delete[] (here, below and in dropdraw), not delete.
		if (points != NULL)
			delete[] points;
		points = new (nothrow) OXTPoint[OXTscreen->getmaxpoints()];
		if (points == NULL)
		{
			OXTNoMemoryTellScript();
			break;
		}
		points[0].x = mx;
		points[0].y = my;
		polypoints = 1;
		state |= CS_DRAW;
		break;
	case T_LASSO:
		break;
	case T_LINE:
		if (startrub())
			brect = drawline(True);
		break;
	case T_OVAL:
		if (startrub())
			brect = drawoval();
		break;
	case T_PENCIL:
		state |= CS_DRAW;
		brect = drawpencil();
		break;
	case T_RECTANGLE:
		if (startrub())
			brect = drawrectangle();
		break;
	case T_REGULAR_POLYGON:
		if (startrub())
			brect = drawreg();
		break;
	case T_ROUND_RECT:
		if (startrub())
			brect = drawroundrect();
		break;
	case T_SELECT:
		t_active = OXTImage::getactive();
		if (t_active != nil && t_active != m_owner)
			t_active->endsel();
		if (state & CS_OWN_SELECTION)
		{
			if (OXTU_point_in_rect(selrect, mx - rect.x, my - rect.y))
			{
				// MW-2007-12-05: [[ Bug 1247 ]] Grid spacing not respected by select tool
				OXTU_snap(mx);
				OXTU_snap(my);
				startx = mx;
				starty = my;
				startseldrag();
				break;
			}
			else
			{
				if (OXTToolsReturnSelect())
				{
					endsel();
					return;
				}
				endsel();
			}
		}
		// MW-2007-12-05: [[ Bug 1247 ]] Grid spacing not respected by select tool
		OXTU_snap(mx);
		OXTU_snap(my);
		startx = mx;
		starty = my;
		selrect.x = mx - rect.x;
		selrect.y = my - rect.y;
		selrect.width = selrect.height = 1;
		brect = selrect = OXTU_bound_rect(selrect, rect.x, rect.y, rect.width, rect.height);
		state |= CS_DRAW | CS_OWN_SELECTION;

		OXTImage::activeimage = m_owner;
		OXTscreen->addtimer(m_owner, OXTM_internal, OXTInterfaceRateSettings() . move_speed);
		break;
	case T_TEXT:
		break;
	default:
		break;
	}
	if (brect.width != 0 && brect.height != 0)
	{
		// MW-2011-08-18: [[ Layers ]] Invalidate the brush rect.
		m_owner->invalidate_rep(brect);
	}

	// A handler of undoChanged can have chosen another tool. That one goes on with what this
	// one began then, if it can.
	drawtool = m_owner->getstack()->gettool(m_owner);
	if (state & (CS_DRAW | CS_DRAG) && !candraw())
		dropdraw();
}

void OXTMutableImageRep::continuedraw()
{
	OXTRectangle brect;
	brect.width = brect.height = 0;

	switch (drawtool)
	{
	case T_BRUSH:
		brect = drawbrush(T_BRUSH);
		startx = mx;
		starty = my;
		break;
	case T_SPRAY:
		brect = drawbrush(T_SPRAY);
		startx = mx;
		starty = my;
		break;
	case T_DROPPER:
		break;
	case T_CURVE:
		if (polypoints < OXTscreen->getmaxpoints() - 1)
		{
			points[polypoints].x = mx;
			points[polypoints].y = my;

			OXTRectangle trect = OXTU_compute_rect(mx - rect.x, my - rect.y,
			                                     points[polypoints - 1].x - rect.x,
			                                     points[polypoints - 1].y - rect.y);
			OXTRectangle t_clip;
			t_clip = OXTU_reduce_rect(trect, -((OXTInterfacePaintToolSettings() . line_size >> 1) + 1));

			OXTGPathRef t_path = nil;
			OXTMust(OXTGPathCreateMutable(t_path));
			OXTGPathAddLine(t_path, OXTGPointMake(mx - rect.x, my - rect.y), OXTGPointMake(points[polypoints - 1].x - rect.x, points[polypoints - 1].y - rect.y));

			stroke_path(t_path);

            OXTGPathRelease(t_path);
            
			brect = OXTU_compute_rect(points[polypoints-1].x,
			                         points[polypoints-1].y, mx, my);
			brect = OXTU_reduce_rect(brect, -((OXTInterfacePaintToolSettings() . line_size >> 1) + 1));
			polypoints++;
		}
		else
			brect.width = brect.height = 0;
		break;
	case T_ERASER:
		brect = drawbrush(T_ERASER);
		startx = mx;
		starty = my;
		break;
	case T_LASSO:
		break;
	case T_LINE:
		brect = drawline(True);
		break;
	case T_POLYGON:
		brect = drawline(False);
		break;
	case T_OVAL:
		brect = drawoval();
		break;
	case T_PENCIL:
		brect = drawpencil();
		startx = mx;
		starty = my;
		break;
	case T_RECTANGLE:
		brect = drawrectangle();
		break;
	case T_REGULAR_POLYGON:
		brect = drawreg();
		break;
	case T_ROUND_RECT:
		brect = drawroundrect();
		break;
	case T_SELECT:
		OXTU_snap(mx);
		OXTU_snap(my);
		if (state & CS_DRAG)
		{
			brect = selrect;
			selrect.x += mx - startx;
			selrect.y += my - starty;
			int2 oldx = selrect.x;
			int2 oldy = selrect.y;
			selrect = OXTU_bound_rect(selrect, 0, 0, rect.width, rect.height);
			brect = OXTU_union_rect(brect, selrect);
			brect.x += rect.x;
			brect.y += rect.y;
			startx = mx + (selrect.x - oldx);
			starty = my + (selrect.y - oldy);
		}
		else
		{
			int2 oldx = startx;
			int2 oldy = starty;
			if (OXTInputGetModifiers() & MS_SHIFT)
			{
				if (OXTU_abs(oldx - mx) > OXTU_abs(oldy - my))
				{
					if (oldx > mx)
						mx = oldx - OXTU_abs(my - oldy);
					else
						mx = oldx + OXTU_abs(my - oldy);
				}
				else
				{
					if (oldy > my)
						my = oldy - OXTU_abs(mx - oldx);
					else
						my = oldy + OXTU_abs(mx - oldx);
				}
			}
			if (OXTInterfacePaintToolSettings() . centered)
			{
				oldx -= mx - oldx;
				oldy -= my - oldy;
			}
			brect = selrect;
			brect.x += rect.x;
			brect.y += rect.y;
			selrect = OXTU_compute_rect(oldx, oldy, mx, my);
			selrect = OXTU_clip_rect(selrect, rect.x, rect.y,
			                        rect.width, rect.height);
			brect = OXTU_union_rect(brect, selrect);
			selrect.x -= rect.x;
			selrect.y -= rect.y;
		}
		break;
	default:
		break;
	}

	if (brect.width != 0 && brect.height != 0)
	{
		// MW-2011-08-18: [[ Layers ]] Invalidate the brush rect.
		m_owner->invalidate_rep(brect);
	}
}

void OXTMutableImageRep::enddraw()
{
	if (!isdrawing())
		return;

	state &= ~CS_DRAW;
	switch (drawtool)
	{
	case T_BRUSH:
	case T_SPRAY:
	case T_ERASER:
		break;
	case T_POLYGON:
	case T_CURVE:
		{
			OXTU_offset_points(points, polypoints, -rect.x, -rect.y);

			if (polypoints > 0)
			{
                /* OVERHAUL - REVISIT: for now convert points to OXTGPathRef,
                 * but we should be able to build the path directly */
                OXTGPathRef t_path = nil;
                OXTMust(OXTGPathCreateMutable(t_path));
                
				OXTGPathMoveTo(t_path, OXTGPointMake(points[0].x, points[0].y));
				for (uint32_t i = 0; i < polypoints; i++)
					OXTGPathLineTo(t_path, OXTGPointMake(points[i].x, points[i].y));

				if (OXTInterfacePaintToolSettings() . filled && polypoints > 2)
				{
					OXTGPathCloseSubpath(t_path);
					fill_path(t_path);
				}
				stroke_path(t_path);
                
                OXTGPathRelease(t_path);
            }

			// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
			m_owner->invalidate_rep(rect);
		}
		break;
	case T_LASSO:
		break;
	case T_LINE:
		if (!erasing)
			drawline(true);
		break;
	case T_OVAL:
		drawoval();
		break;
	case T_RECTANGLE:
		drawrectangle();
		break;
	case T_REGULAR_POLYGON:
		drawreg();
		break;
	case T_ROUND_RECT:
		drawroundrect();
		break;
	case T_SELECT:
		if (state & CS_DRAG)
			state &= ~CS_DRAG;
		else
		{
			OXTImageFreeBitmap(m_selection_image);
			m_selection_image = nil;
			selrect = clipsel();
		}
		if (selrect.width < MIN_SELRECT || selrect.height < MIN_SELRECT)
			endsel();
		break;
	case T_TEXT:
		break;
	default:
		break;
	}

	dropdraw();
}

void OXTMutableImageRep::canceldraw()
{
	if ((state & CS_DRAW) != 0)
		enddraw();
}

bool OXTMutableImageRep::isdrawing()
{
	if ((state & (CS_DRAW | CS_DRAG)) == 0)
		return false;

	if (m_owner->getstack()->gettool(m_owner) == drawtool)
		return true;

	dropdraw();
	return false;
}

bool OXTMutableImageRep::candraw() const
{
	switch (drawtool)
	{
	case T_BRUSH:
	case T_SPRAY:
	case T_ERASER:
		return m_draw_mask.pixels != nil;
	case T_LINE:
	case T_OVAL:
	case T_RECTANGLE:
	case T_ROUND_RECT:
	case T_REGULAR_POLYGON:
		return m_rub_image != nil;
	case T_CURVE:
		return points != NULL;
	case T_POLYGON:
		return points != NULL && m_rub_image != nil;
	case T_PENCIL:
		return true;
	case T_SELECT:
		return (state & CS_OWN_SELECTION) != 0;
	default:
		return false;
	}
}

void OXTMutableImageRep::dropdraw()
{
	if (grabbed)
		OXTscreen->ungrabpointer();
	grabbed = false;
	state &= ~(CS_DRAW | CS_DRAG);
	erasing = False;

	OXTImageFreeMask(m_draw_mask);
	endrub();
	delete[] points;
	points = NULL;
	polypoints = 0;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTMutableImageRep::startrub()
{
	state |= CS_DRAW;
	OXTU_snap(mx);
	OXTU_snap(my);
	startx = newrect.x = mx;
	starty = newrect.y = my;
	newrect.width = newrect.height = 1;
	newrect.x -= rect.x;
	newrect.y -= rect.y;

	OXTImageFreeBitmap(m_rub_image);
	m_rub_image = nil;
	if (OXTImageCopyBitmap(m_bitmap, m_rub_image))
		return true;

	OXTNoMemoryTellScript();
	return false;
}

OXTRectangle OXTMutableImageRep::continuerub(Boolean line)
{
	int2 oldx = startx;
	int2 oldy = starty;

	OXTU_snap(mx);
	OXTU_snap(my);
	OXTRectangle brect = newrect;
	if (OXTInputGetModifiers() & MS_SHIFT)
	{
		if (line)
		{
			real8 dx = (real8)(mx - oldx);
			real8 dy = (real8)(my - oldy);
			real8 length = sqrt(dx * dx + dy * dy);
			real8 angle = atan2(dy, dx);
			real8 quanta = M_PI * 2.0 / (real8)OXTInterfacePaintToolSettings() . slices;
			angle = floor((angle + quanta / 2.0) / quanta) * quanta;
			mx = oldx + (int2)(cos(angle) * length);
			my = oldy + (int2)(sin(angle) * length);
			newrect = OXTU_compute_rect(oldx, oldy, mx, my);
		}
		else
		{
			if (OXTU_abs(oldx - mx) > OXTU_abs(oldy - my))
			{
				if (oldx > mx)
					mx = oldx - OXTU_abs(my - oldy);
				else
					mx = oldx + OXTU_abs(my - oldy);
			}
			else
			{
				if (oldy > my)
					my = oldy - OXTU_abs(mx - oldx);
				else
					my = oldy + OXTU_abs(mx - oldx);
			}
		}
	}
	if (OXTInterfacePaintToolSettings() . centered)
	{
		oldx -= mx - oldx;
		oldy -= my - oldy;
	}
	newrect = OXTU_compute_rect(oldx, oldy, mx, my);
	newrect.x -= rect.x;
	newrect.y -= rect.y;
	brect = OXTU_union_rect(brect, newrect);
	brect = OXTU_reduce_rect(brect, -((OXTInterfacePaintToolSettings() . line_size >> 1) + 1));
	brect.width++;
	brect.height++;

	if (m_rub_image != nil)
		OXTImageBitmapCopyRegionToBitmap(m_rub_image, m_bitmap, brect.x, brect.y, brect.x, brect.y, brect.width, brect.height);

	brect.x += rect.x;
	brect.y += rect.y;
	return brect;
}

void OXTMutableImageRep::endrub()
{
	OXTImageFreeBitmap(m_rub_image);
	m_rub_image = nil;
}

////////////////////////////////////////////////////////////////////////////////

void OXTMutableImageRep::startseldrag()
{
    //OXTLog("OXTMutableImageRep<%p>::startseldrag()", this);
	state |= CS_DRAG;
	if (state & CS_BEEN_MOVED)
	{
		if (OXTInputGetModifiers() & MS_CONTROL)
			stampsel();
	}
	else if (!getsel(!(OXTInputGetModifiers() & MS_CONTROL)))
		state &= ~CS_DRAG;
}

void OXTMutableImageRep::endsel()
{
    //OXTLog("OXTMutableImageRep<%p>::endsel()", this);
	putdownsel();
	state &= ~(CS_DRAG | CS_OWN_SELECTION);
	OXTImage::activeimage = nil;
	selrect.x += rect.x;
	selrect.y += rect.y;
	// MW-2011-08-18: [[ Layers ]] Invalidate the selected rect.
	m_owner->invalidate_rep(selrect);

	OXTToolsKeepSelect();
}

////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////

void OXTMutableImageRep::put_brush(int2 x, int2 y, OXTBrush *bmptr)
{	
	uint32_t bwidth = OXTGImageGetWidth(bmptr->image);
	uint32_t bheight = OXTGImageGetHeight(bmptr->image);

	x -= bmptr->xhot - 1;
	y -= bmptr->yhot - 1;

	OXTGContextRef t_context = nil;
	OXTMust(OXTGContextCreateWithRaster(m_draw_mask, t_context));
	OXTGRectangle t_dst = OXTGRectangleMake(x, y, bwidth, bheight);
    // MM-2014-01-27: [[ UpdateImageFilters ]] Updated to use new libgraphics image filter types (was nearest).
	OXTGContextDrawImage(t_context, bmptr->image, t_dst, kOXTGImageFilterNone);
	OXTGContextRelease(t_context);
}

OXTRectangle OXTMutableImageRep::drawbrush(Tool which)
{
	OXTBrush *bmptr = NULL;

	bmptr = OXTImage::getbrush(which);
	if (bmptr -> image == nil)
		return OXTU_make_rect(0, 0, 0, 0);
	
	if (which == T_SPRAY)
	{
		newrect = OXTU_compute_rect(mx, my, mx, my);
		newrect.x -= rect.x;
		newrect.y -= rect.y;
		put_brush(newrect.x, newrect.y, bmptr);
	}
	else
	{
		int2 yinc;
		int2 x, y;
		int2 dx, dy;
		int2 e, e1, e2;

		newrect = OXTU_compute_rect(startx, starty, mx, my);
		if (newrect.x == startx)
			if (newrect.y == starty)
				yinc = 1;
			else
				yinc = -1;
		else
			if (newrect.y == my)
				yinc = 1;
			else
				yinc = -1;
		newrect.x -= rect.x;
		newrect.y -= rect.y;
		x = newrect.x;
		if (yinc == 1)
			y = newrect.y - 1; // PM-2015-06-29: [[ Bug 4123]] Eraser/Brush tool in Magnify palette is one pixel off in y-axis
		else
			y = newrect.y + newrect.height - 1;
		dx = newrect.width - 1;
		dy = newrect.height - 1;
		if (dx >= dy)
		{
			e2 = dy << 1;
			e = e2 - dx;
			e1 = e - dx;
			while (dx-- >= 0)
			{
				put_brush(x++, y, bmptr);
				if (e > 0)
				{
					y += yinc;
					e += e1;
				}
				else
					e += e2;
			}
		}
		else
		{
			e2 = dx << 1;
			e = e2 - dy;
			e1 = e - dy;
			while (dy-- >= 0)
			{
				put_brush(x, y, bmptr);
				y += yinc;
				if (e > 0)
				{
					x++;
					e += e1;
				}
				else
					e += e2;
			}
		}
	}
	newrect.x -= bmptr->xhot;
	newrect.y -= bmptr->yhot;
	newrect.width += OXTGImageGetWidth(bmptr->image);
	newrect.height += OXTGImageGetHeight(bmptr->image);
	newrect = OXTU_clip_rect(newrect, 0, 0, rect.width, rect.height);
	if (which == T_ERASER || erasing)
		eraseimage(newrect);
	else
		fillimage(newrect);
	newrect.x += rect.x;
	newrect.y += rect.y;
	return newrect;
}

void OXTMutableImageRep::fill_line(OXTGRaster &plane, int2 left, int2 right, int2 y)
{
	uint1 *sptr = (uint1 *)plane.pixels + y * plane.stride + left;
	uint1 *eptr = (uint1 *)plane.pixels + y * plane.stride + right;

	while (sptr <= eptr)
		*sptr++ = 0xFF;
}

bool OXTMutableImageRep::bucket_line(OXTImageBitmap *p_src, uint4 color,
                             int2 x, int2 y, int2 &l, int2 &r)
{
	l = r = x;
	if (y < 0 || (uint32_t)y >= p_src->height || x < 0 || (uint32_t)x >= p_src->width)
		return false;

	uint32_t *t_src_row = (uint32_t*)((uint8_t*)p_src->data + y * p_src->stride) + x ;
	if (*t_src_row != color)
		return false;
	if (l)
	{
		uint32_t *t_left_ptr = t_src_row;
		while (l-- && *--t_left_ptr == color)
			;
		l++;
	}
	if ((uint32_t)r < p_src->width - 1)
	{
		uint32_t *t_right_ptr = t_src_row;
		while ((uint32_t)r++ < p_src->width - 1 && *++t_right_ptr == color)
			;
		r--;
	}

	return true;
}

bool OXTMutableImageRep::bucket_point(OXTImageBitmap *p_src, uint4 color, OXTGRaster &dimage,
                              OXTstacktype pstack[], uint2 &pstacktop,
                              uint2 &pstackptr, int2 xin, int2 yin,
                              int2 direction, int2 &xleftout, int2 &xrightout,
                              bool &collide)
{
	collide = false;
	uint2 pstacktmp;
	uint2 pstackhole;

	if (bucket_line(p_src, color, xin, yin, xleftout, xrightout))
	{
		for (pstacktmp = 0, pstackhole = PEMPTY ;
		        pstacktmp < pstacktop ; pstacktmp++)
		{
			if (pstack[pstacktmp].lx == xleftout
			        && pstack[pstacktmp].y == yin)
			{
				fill_line(dimage, xleftout, xrightout, yin);
				pstack[pstacktmp].y = PEMPTY;
				if ((pstacktmp + 1) == pstacktop)
				{
					while (pstacktop && pstack[pstacktop - 1].y == PEMPTY)
						pstacktop--;
					if (pstackptr >= pstacktop)
						pstackptr = 0;
				}
				collide = true;
				return false;
			}
			if (pstack[pstacktmp].y == PEMPTY && pstackhole == PEMPTY)
				pstackhole = pstacktmp;
		}

		if (pstackhole == PEMPTY)
		{
			if (++pstacktop >= PSTACKSIZE)
				return false;
		}
		else
			pstacktmp = pstackhole;
		pstack[pstacktmp].y = yin;
		pstack[pstacktmp].lx = xleftout;
		pstack[pstacktmp].rx = xrightout;
		pstack[pstacktmp].direction = direction;
		return true;
	}
	else
		return false;
}

void OXTMutableImageRep::bucket_fill(OXTImageBitmap *p_src, uint4 scolor, OXTGRaster &dimage,
                          int2 xleft, int2 oldy)
{
	int2 oldxleft;
	int2 oldxright;

	bool gotpoint = bucket_line(p_src, scolor, xleft, oldy, oldxleft, oldxright);
	if (!gotpoint)
		return;

	OXTstacktype *pstack = new (nothrow) OXTstacktype[PSTACKSIZE];
	if (pstack == nil)
	{
		OXTNoMemoryTellScript();
		return;
	}
	uint2 pstackptr = 0;
	uint2 pstacktop = 1;
	bool collision;

	pstack[0].y = oldy;
	pstack[0].lx = oldxleft;
	pstack[0].rx = oldxright;
	pstack[0].direction = 1;
	int2 direction = -1;

	bool getpoint = false;

	do
	{
		if (getpoint)
		{
			while (pstack[pstackptr].y == PEMPTY)
			{
				pstackptr++;
				if (pstackptr == pstacktop)
					pstackptr = 0;
			}

			oldy = pstack[pstackptr].y;
			direction = pstack[pstackptr].direction;
			pstack[pstackptr].y = PEMPTY;
			oldxleft = pstack[pstackptr].lx;
			oldxright = pstack[pstackptr++].rx;
			if (pstackptr == pstacktop)
			{
				while (pstacktop && pstack[pstacktop - 1].y == PEMPTY)
					pstacktop--;
				if (pstackptr >= pstacktop)
					pstackptr = 0;
			}
			fill_line(dimage, oldxleft, oldxright, oldy);
		}
		getpoint = True;
		int2 newxleft;
		int2 newxright;
		int2 xright;
		gotpoint = bucket_point(p_src, scolor, dimage, pstack,
			pstacktop, pstackptr,
			oldxleft, oldy + direction, direction,
			newxleft, newxright, collision);

		int2 leftdirection = direction;
		bool leftpoint = gotpoint;
		bool leftcollision = collision;
		int2 leftoldy = oldy;
		while (newxleft < (oldxleft - 1) && (leftpoint || leftcollision))
		{
			xleft = oldxleft;
			while (xleft > newxleft)
				leftpoint = bucket_point(p_src, scolor, dimage, pstack, pstacktop,
				pstackptr, --xleft, leftoldy, -leftdirection,
				xleft, xright, leftcollision);
			oldxleft = newxleft;
			if ((xleft < (newxleft - 1)) && (leftpoint || leftcollision))
			{
				newxleft = xleft;
				leftoldy += leftdirection;
				leftdirection = -leftdirection;
			}
		}
		while (newxright < oldxright)
		{
			gotpoint = bucket_point(p_src, scolor, dimage, pstack, pstacktop,
				pstackptr, ++newxright, oldy + direction,
				direction, xleft, newxright, collision);
		}
		while ((newxright > (oldxright + 1)) && (gotpoint || collision))
		{
			xright = oldxright;
			while (xright < newxright)
			{
				gotpoint = bucket_point(p_src, scolor, dimage, pstack, pstacktop,
					pstackptr, ++xright, oldy, -direction,
					xleft, xright, collision);
			}
			oldxright = newxright;
			if ((xright > (newxright + 1)) && (gotpoint || collision))
			{
				newxright = xright;
				oldy += direction;
				direction = -direction;
			}
		}
	}
	while (pstacktop);
	delete[] pstack;
}

void OXTMutableImageRep::drawbucket()
{
	OXTU_watchcursor(m_owner->getstack(), True);
	uint32_t t_color = OXTImageBitmapGetPixel(m_bitmap, mx - rect.x, my - rect.y);
	OXTRectangle trect;
	OXTU_set_rect(trect, 0, 0, rect.width, rect.height);
	if (OXTImageAllocMask(rect.width, rect.height, m_draw_mask))
	{
		bucket_fill(m_bitmap, t_color, m_draw_mask, mx - rect.x, my - rect.y);
		if (erasing)
			eraseimage(trect);
		else
			fillimage(trect);
	}
	else
		OXTNoMemoryTellScript();
	OXTImageFreeMask(m_draw_mask);
	OXTU_unwatchcursor(m_owner->getstack(), True);
}

void OXTMutableImageRep::apply_stroke_style(OXTGContextRef p_context, bool p_miter)
{
	const OXTPaintToolSettings& t_tools = OXTInterfacePaintToolSettings();
	if (t_tools . dashes)
	{
		/* OVERHAUL - REVISIT: change type of the dashes to OXTGFloat[] */
		OXTAutoArray<OXTGFloat> t_lengths;
		if (t_lengths . New(t_tools . dash_count))
		{
			for (uint32_t i = 0; i < t_tools . dash_count; i++)
				t_lengths[i] = t_tools . dashes[i];

			OXTGContextSetStrokeDashes(p_context, 0, t_lengths . Ptr(), t_tools . dash_count);
		}
		else
			OXTNoMemoryTellScript();
	}

	if (t_tools . round_ends)
		OXTGContextSetStrokeCapStyle(p_context, kOXTGCapStyleRound);
	else
	{
		OXTGContextSetStrokeCapStyle(p_context, kOXTGCapStyleSquare);
		OXTGContextSetStrokeJoinStyle(p_context, p_miter ? kOXTGJoinStyleMiter : kOXTGJoinStyleBevel);
		/* OVERHAUL - REVISIT: is this configured elsewhere? */
		OXTGContextSetStrokeMiterLimit(p_context, 1.0);
	}

	OXTGContextSetStrokeWidth(p_context, t_tools . line_size == 0 ? 1 : t_tools . line_size);
}

// What is painted with the right button is taken away, as eraseimage does. (A clear
// color alone is laid over what is there, and changes nothing)
void OXTMutableImageRep::apply_fill_paint(OXTGContextRef p_context, OXTPatternRef p_pattern, const OXTColor &p_color)
{
	if (erasing)
	{
		OXTGContextSetBlendMode(p_context, kOXTGBlendModeClear);
		OXTGContextSetFillRGBAColor(p_context, 1, 1, 1, 1);
	}
	else if (p_pattern == nil)
		OXTGContextSetFillRGBAColor(p_context, p_color.red / 65535.0, p_color.green / 65535.0, p_color.blue / 65535.0, 1.0);
	else
	{
		OXTGImageRef t_image;
		OXTGAffineTransform t_transform;
		
		// IM-2014-05-13: [[ HiResPatterns ]] Update pattern access to use lock function
		if (OXTPatternLockForContextTransform(p_pattern, OXTGContextGetDeviceTransform(p_context), t_image, t_transform))
		{
			// MM-2014-01-27: [[ UpdateImageFilters ]] Updated to use new libgraphics image filter types (was nearest).
			OXTGContextSetFillPattern(p_context, t_image, t_transform, kOXTGImageFilterNone);
			
			OXTPatternUnlock(p_pattern, t_image);
		}
	}
}

void OXTMutableImageRep::apply_stroke_paint(OXTGContextRef p_context, OXTPatternRef p_pattern, const OXTColor &p_color)
{
	if (erasing)
	{
		OXTGContextSetBlendMode(p_context, kOXTGBlendModeClear);
		OXTGContextSetStrokeRGBAColor(p_context, 1, 1, 1, 1);
	}
	else if (p_pattern == nil)
		OXTGContextSetStrokeRGBAColor(p_context, p_color.red / 65535.0, p_color.green / 65535.0, p_color.blue / 65535.0, 1.0);
	else
	{
		OXTGImageRef t_image;
		OXTGAffineTransform t_transform;
		
		// IM-2014-05-13: [[ HiResPatterns ]] Update pattern access to use lock function
		if (OXTPatternLockForContextTransform(p_pattern, OXTGContextGetDeviceTransform(p_context), t_image, t_transform))
		{
			// MM-2014-01-27: [[ UpdateImageFilters ]] Updated to use new libgraphics image filter types (was nearest).
			OXTGContextSetStrokePattern(p_context, t_image, t_transform, kOXTGImageFilterNone);
			
			OXTPatternUnlock(p_pattern, t_image);
		}
	}
}

void OXTMutableImageRep::fill_path(OXTGPathRef p_path)
{
	OXTGContextRef t_context = nil;
	OXTMust(OXTGContextCreateWithPixels(m_bitmap->width, m_bitmap->height, m_bitmap->stride, m_bitmap->data, true, t_context));

	//OXTGContextSetShouldAntialias(t_context, true);
	apply_fill_paint(t_context, OXTInterfacePaintToolSettings() . brush_pattern, OXTInterfacePaintToolSettings() . brush_color);
	OXTGContextAddPath(t_context, p_path);
	OXTGContextFill(t_context);

	OXTGContextRelease(t_context);

	OXTImageBitmapCheckTransparency(m_bitmap);
}

void OXTMutableImageRep::stroke_path(OXTGPathRef p_path)
{
	OXTGContextRef t_context = nil;
	OXTMust(OXTGContextCreateWithPixels(m_bitmap->width, m_bitmap->height, m_bitmap->stride, m_bitmap->data, true, t_context));

	//OXTGContextSetShouldAntialias(t_context, true);
	apply_stroke_style(t_context, true);
	if ((OXTInputGetModifiers() & MS_MOD1) == 0)
		apply_stroke_paint(t_context, OXTInterfacePaintToolSettings() . pen_pattern, OXTInterfacePaintToolSettings() . pen_color);
	else
		apply_stroke_paint(t_context, OXTInterfacePaintToolSettings() . brush_pattern, OXTInterfacePaintToolSettings() . brush_color);

	OXTGContextAddPath(t_context, p_path);
	OXTGContextStroke(t_context);

	OXTGContextRelease(t_context);

	OXTImageBitmapCheckTransparency(m_bitmap);
}

void OXTMutableImageRep::draw_path(OXTGPathRef p_path)
{
	const OXTPaintToolSettings& t_tools = OXTInterfacePaintToolSettings();
	if (t_tools . filled)
		fill_path(p_path);
	if (t_tools . line_size != 0)
		stroke_path(p_path);
}

OXTRectangle OXTMutableImageRep::drawline(Boolean cancenter)
{
		
	OXTRectangle brect = continuerub(True);
	int2 oldx = startx;
	int2 oldy = starty;
	if (cancenter && OXTInterfacePaintToolSettings() . centered)
	{
		oldx -= mx - startx;
		oldy -= my - starty;
	}

	OXTGPathRef t_path = nil;
	OXTMust(OXTGPathCreateMutable(t_path));
	OXTGPathAddLine(t_path, OXTGPointMake(oldx - rect.x, oldy - rect.y), OXTGPointMake(mx - rect.x, my - rect.y));
	stroke_path(t_path);
    
    OXTGPathRelease(t_path);
    
	return brect;
}

OXTRectangle OXTMutableImageRep::drawreg()
{
	int32_t t_start_x, t_start_y, t_end_x, t_end_y;
	t_start_x = startx - rect.x;
	t_start_y = starty - rect.y;
	t_end_x = mx - rect.x;
	t_end_y = my - rect.y;

	OXTGPathRef t_path = nil;
	OXTMust(OXTGPathCreateMutable(t_path));

	real8 dx = (real8)(t_end_x - t_start_x);
	real8 dy = (real8)(t_end_y - t_start_y);
	real8 length = sqrt(dx * dx + dy * dy);
	real8 angle;
	if (dx == 0 && dy == 0)
		angle = 0;
	else
		angle = atan2(dy, dx);
	if (OXTInputGetModifiers() & MS_SHIFT)
	{
		real8 quanta = M_PI * 2.0 / (real8)OXTInterfacePaintToolSettings() . slices;
		angle = floor((angle + quanta / 2.0) / quanta) * quanta;
		t_end_x = t_start_x + (int2)(cos(angle) * length);
		t_end_y = t_start_y + (int2)(sin(angle) * length);
	}

	OXTGPathMoveTo(t_path, OXTGPointMake(t_end_x, t_end_y));
	int2 minx = t_end_x;
	int2 miny = t_end_y;
	int2 maxx = t_end_x;
	int2 maxy = t_end_y;
	uint2 t_sides = OXTInterfacePaintToolSettings() . poly_sides;
	real8 factor = 2.0 * M_PI / (real8)t_sides;
	uint2 i;
	for (i = 1 ; i < t_sides ; i++)
	{
		real8 iangle = angle + (real8)i * factor;
		int32_t t_new_x = t_start_x + (int2)(cos(iangle) * length);
		int32_t t_new_y = t_start_y + (int2)(sin(iangle) * length);

		OXTGPathLineTo(t_path, OXTGPointMake(t_new_x, t_new_y));
		minx = OXTU_min(minx, t_new_x);
		miny = OXTU_min(miny, t_new_y);
		maxx = OXTU_max(maxx, t_new_x);
		maxy = OXTU_max(maxy, t_new_y);
	}
	//OXTU_offset_points(points, t_sides + 1, -rect.x, -rect.y);

	OXTRectangle brect = newrect;

	newrect = OXTU_compute_rect(minx, miny, maxx, maxy);

	brect = OXTU_union_rect(brect, newrect);
	brect = OXTU_reduce_rect(brect, -((OXTInterfacePaintToolSettings() . line_size >> 1) + 1));

	// 2013-01-22-IM - restore the image data to the previous state before drawing
	// - the other drawing tools do the same thing by calling continuerub, but
	// reg poly can't use that due to its different way of dragging out the shape.

	if (m_rub_image != nil)
		OXTImageBitmapCopyRegionToBitmap(m_rub_image, m_bitmap, brect.x, brect.y, brect.x, brect.y, brect.width, brect.height);

	brect.x += rect.x;
	brect.y += rect.y;

	OXTGPathCloseSubpath(t_path);
	draw_path(t_path);

	OXTGPathRelease(t_path);

	return brect;
}

OXTRectangle OXTMutableImageRep::drawroundrect()
{
	OXTRectangle brect = continuerub(False);
	uint2 t_radius = OXTInterfacePaintToolSettings() . round_radius;
	//OXTU_roundrect(points, npoints, newrect, t_radius);

	OXTGSize t_radii;
	t_radii . width = t_radius;
	t_radii . height = t_radius;

	OXTGRectangle t_bounds = OXTRectangleToOXTGRectangle(newrect);

	OXTGPathRef t_path = nil;
	OXTMust(OXTGPathCreateMutable(t_path));
	OXTGPathAddRoundedRectangle(t_path, t_bounds, t_radii);

	draw_path(t_path);

	OXTGPathRelease(t_path);

	return brect;
}

OXTRectangle OXTMutableImageRep::drawoval()
{
	OXTRectangle brect = continuerub(False);
	
	OXTGPoint t_center;
	t_center.x = newrect.x + 0.5 * newrect.width;
	t_center.y = newrect.y + 0.5 * newrect.height;

	OXTGSize t_radii;
	t_radii.width = newrect.width * 0.5;
	t_radii.height = newrect.height * 0.5;

	OXTGPathRef t_path = nil;
	OXTMust(OXTGPathCreateMutable(t_path));
	uint2 t_start = OXTInterfacePaintToolSettings() . start_angle;
	uint2 t_arc = OXTInterfacePaintToolSettings() . arc_angle;
	if (t_arc != 0 && t_arc % 360 == 0)
		OXTGPathAddArc(t_path, t_center, t_radii, 0.0, 360 - (t_start + t_arc), 360 - t_start);
	else
		OXTGPathAddSector(t_path, t_center, t_radii, 0.0, 360 - (t_start + t_arc), 360 - t_start);
	
	draw_path(t_path);

	OXTGPathRelease(t_path);

	return brect;
}

OXTRectangle OXTMutableImageRep::drawrectangle()
{
	// miter = False;
	OXTRectangle brect = continuerub(False);

	OXTGPathRef t_path = nil;
	OXTMust(OXTGPathCreateMutable(t_path));
	OXTGPathAddRectangle(t_path, OXTRectangleToOXTGRectangle(newrect));

	draw_path(t_path);

	OXTGPathRelease(t_path);

	return brect;
}

OXTRectangle OXTMutableImageRep::drawpencil()
{
	OXTGContextRef t_context = nil;
	OXTMust(OXTGContextCreateWithPixels(m_bitmap->width, m_bitmap->height, m_bitmap->stride, m_bitmap->data, true, t_context));

	// (The pencil has the color of the pen, and never its pattern)
	apply_stroke_paint(t_context, nil, OXTInterfacePaintToolSettings() . pen_color);
	OXTGContextAddLine(t_context, OXTGPointMake(startx - rect.x, starty - rect.y), OXTGPointMake(mx - rect.x, my - rect.y));
	OXTGContextStroke(t_context);

	// A line ends before the dot it goes to, and one that goes nowhere is empty. So that dot
	// is painted by itself, and a click paints one.
	apply_fill_paint(t_context, nil, OXTInterfacePaintToolSettings() . pen_color);
	OXTGContextAddRectangle(t_context, OXTGRectangleMake(mx - rect.x, my - rect.y, 1, 1));
	OXTGContextFill(t_context);

	OXTGContextRelease(t_context);

	OXTImageBitmapCheckTransparency(m_bitmap);

	return OXTU_compute_rect(startx, starty, mx, my);
}

void OXTMutableImageRep::fillimage(const OXTRectangle &drect)
{
	OXTGContextRef t_context = nil;
	OXTMust(OXTGContextCreateWithPixels(m_bitmap->width, m_bitmap->height, m_bitmap->stride, m_bitmap->data, true, t_context));

	apply_fill_paint(t_context, OXTInterfacePaintToolSettings() . brush_pattern, OXTInterfacePaintToolSettings() . brush_color);
    // MM-2014-01-27: [[ UpdateImageFilters ]] Updated to use new libgraphics image filter types (was nearest).
	OXTGContextDrawPixels(t_context, m_draw_mask, OXTGRectangleMake(0, 0, m_bitmap->width, m_bitmap->height), kOXTGImageFilterNone);

	OXTGContextRelease(t_context);

	OXTImageBitmapCheckTransparency(m_bitmap);
}

void OXTMutableImageRep::eraseimage(const OXTRectangle &drect)
{
	OXTGContextRef t_context = nil;
	OXTMust(OXTGContextCreateWithPixels(m_bitmap->width, m_bitmap->height, m_bitmap->stride, m_bitmap->data, true, t_context));

	OXTGContextSetBlendMode(t_context, kOXTGBlendModeClear);
	OXTGContextSetFillRGBAColor(t_context, 1, 1, 1, 1);
    // MM-2014-01-27: [[ UpdateImageFilters ]] Updated to use new libgraphics image filter types (was nearest).
	OXTGContextDrawPixels(t_context, m_draw_mask, OXTGRectangleMake(0, 0, m_bitmap->width, m_bitmap->height), kOXTGImageFilterNone);

	OXTGContextRelease(t_context);

	OXTImageBitmapCheckTransparency(m_bitmap);
}

////////////////////////////////////////////////////////////////////////////////

bool opaque_scan_horizontal(OXTImageBitmap *p_bitmap, uindex_t p_x, uindex_t p_y, uindex_t p_length, uint8_t p_threshold)
{
	uint32_t *t_src_ptr = (uint32_t*)((uint8_t*)p_bitmap->data + p_y * p_bitmap->stride) + p_x;

	while (p_length--)
		if (((*t_src_ptr++) >> 24) > p_threshold)
			return true;

	return false;
}

bool opaque_scan_vertical(OXTImageBitmap *p_bitmap, uindex_t p_x, uindex_t p_y, uindex_t p_length, uint8_t p_threshold)
{
	uint8_t *t_src_ptr = (uint8_t*)p_bitmap->data + p_y * p_bitmap->stride + p_x * sizeof(uint32_t);

	while (p_length--)
	{
		if (((*(uint32_t*)t_src_ptr) >> 24) > p_threshold)
			return true;
		t_src_ptr += p_bitmap->stride;
	}

	return false;
}

OXTRectangle OXTImageBitmapGetOpaqueBounds(OXTImageBitmap *p_bitmap, uint8_t p_threshold)
{
	if (!OXTImageBitmapHasTransparency(p_bitmap))
		return OXTU_make_rect(0, 0, p_bitmap->width, p_bitmap->height);

	// OXT-Beyond: a bitmap in which nothing is opaque has no bounds, and that
	//   is known when its last row or column has been looked at. The rows went
	//   past each other when there was an odd number of them, and what followed
	//   the bitmap in memory was read as 4294967295 rows more.
	if (p_bitmap->width == 0 || p_bitmap->height == 0)
		return OXTU_make_rect(0, 0, 0, 0);

	uindex_t t_top, t_bottom, t_left, t_right;
	bool t_have_top, t_have_bottom, t_have_left, t_have_right;

	t_top = 0;
	t_bottom = p_bitmap->height - 1;
	t_left = 0;
	t_right = p_bitmap->width - 1;

	t_have_top = t_have_bottom = t_have_left = t_have_right = false;

	while (!(t_have_top && t_have_bottom && t_have_left && t_have_right))
	{
		// find topmost opaque pixel
		if (!t_have_top)
		{
			t_have_top = opaque_scan_horizontal(p_bitmap, t_left, t_top, t_right - t_left + 1, p_threshold);
			if (!t_have_top && t_top++ == t_bottom)
				return OXTU_make_rect(0, 0, 0, 0);
		}
		// find bottommost opaque pixel
		if (!t_have_bottom)
		{
			t_have_bottom = opaque_scan_horizontal(p_bitmap, t_left, t_bottom, t_right - t_left + 1, p_threshold);
			if (!t_have_bottom && t_bottom-- == t_top)
				return OXTU_make_rect(0, 0, 0, 0);
		}
		// find leftmost opaque pixel
		if (!t_have_left)
		{
			t_have_left = opaque_scan_vertical(p_bitmap, t_left, t_top, t_bottom - t_top + 1, p_threshold);
			if (!t_have_left && t_left++ == t_right)
				return OXTU_make_rect(0, 0, 0, 0);
		}
		// find rightmost opaque pixel
		if (!t_have_right)
		{
			t_have_right = opaque_scan_vertical(p_bitmap, t_right, t_top, t_bottom - t_top + 1, p_threshold);
			if (!t_have_right && t_right-- == t_left)
				return OXTU_make_rect(0, 0, 0, 0);
		}
	}

	return OXTU_make_rect(t_left, t_top, t_right - t_left + 1, t_bottom - t_top + 1);
}

////////////////////////////////////////////////////////////////////////////////

void OXTMutableImageRep::selimage()
{
    //OXTLog("OXTMutableImageRep<%p>::selimage()", this);
	OXTToolsBorrowSelect();

	if (state & CS_OWN_SELECTION)
		endsel();

	state |= CS_EDITED | CS_OWN_SELECTION;
	OXTU_set_rect(selrect, 0, 0, rect.width, rect.height);
	OXTscreen->addtimer(m_owner, OXTM_internal, OXTInterfaceRateSettings() . repeat_rate);
	OXTImage::activeimage = m_owner;
	OXTImage::editedimage = m_owner;
	state |= CS_EDITED;
	if (!saveundo())
		return;

	// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
	m_owner->invalidate_rep(rect);
}

bool OXTMutableImageRep::getsel(Boolean cut)
{
    //OXTLog("OXTMutableImageRep<%p>::getsel()", this);
	OXTImageFreeBitmap(m_selection_image);
	m_selection_image = nil;

	// (Nothing is cut out of the picture that isn't held here)
	if (!OXTImageCopyBitmapRegion(m_bitmap, selrect, m_selection_image))
	{
		OXTNoMemoryTellScript();
		return false;
	}
	
	if (cut)
		cutoutsel();

	state |= CS_BEEN_MOVED;
	return true;
}

void OXTMutableImageRep::cutoutsel()
{
    //OXTLog("OXTMutableImageRep<%p>::cutoutsel()", this);
	if (state & CS_BEEN_MOVED)
	{
		if (m_selection_image != nil)
			OXTImageBitmapClear(m_selection_image);
	}
	else
	{
		OXTRectangle t_region = clipsel();
		if (t_region.width != 0 && t_region.height != 0)
			OXTImageBitmapClearRegion(m_bitmap, t_region);
	}
}

// The part of the selection that is in the picture. What was moved or pasted can be partly
// outside it, or be larger than it is.
OXTRectangle OXTMutableImageRep::clipsel() const
{
	return OXTU_intersect_rect(selrect, OXTU_make_rect(0, 0, m_bitmap->width, m_bitmap->height));
}

void OXTImageBitmapMerge(OXTImageBitmap *p_dst, OXTImageBitmap *p_src, uindex_t p_dst_x, uindex_t p_dst_y, uindex_t p_src_x, uindex_t p_src_y, uindex_t p_width, uindex_t p_height)
{
	OXTAssert(p_src_x + p_width <= p_src->width && p_src_y + p_height <= p_src->height);
	OXTAssert(p_dst_x + p_width <= p_dst->width && p_dst_y + p_height <= p_dst->height);
	OXTImageBitmapPremultiply(p_dst);
	surface_combine_blendSrcOver_masked((uint8_t*)p_dst->data + p_dst_y * p_dst->stride + p_dst_x * sizeof(uint32_t), p_dst->stride, (uint8_t*)p_src->data + p_src_y * p_src->stride + p_src_x * sizeof(uint32_t), p_src->stride, p_width, p_height, 0xFF);
	OXTImageBitmapUnpremultiply(p_dst);
}

void OXTMutableImageRep::stampsel()
{
    //OXTLog("OXTMutableImageRep<%p>::stampsel()", this);
	// merge m_selection_image(0, 0) onto m_bitmap(selrect) srcOver
	OXTRectangle t_region = clipsel();
	if (m_selection_image != nil && t_region.width != 0 && t_region.height != 0)
		OXTImageBitmapMerge(m_bitmap, m_selection_image, t_region.x, t_region.y, t_region.x - selrect.x, t_region.y - selrect.y, t_region.width, t_region.height);
	
	state |= CS_EDITED;
}

void OXTMutableImageRep::putdownsel()
{
	if (state & CS_BEEN_MOVED)
	{
		stampsel();
		OXTImageFreeBitmap(m_selection_image);
		m_selection_image = nil;
		state &= ~CS_BEEN_MOVED;
	}
}

void OXTMutableImageRep::rotatesel(int2 angle)
{
	OXTImageBitmap *t_dst_image = nil;
	OXTImageBitmap *t_cutout = nil;
	OXTImageBitmap *t_rotated = nil;
	OXTRectangle trect;
	int2 xoffset, yoffset;

	bool clearundo = false;

	if (!has_selection())
		selrect = OXTU_make_rect(0, 0, rect.width, rect.height);

	if (has_selection() && ((state & CS_BEEN_MOVED) == 0) && !getsel(True))
		return;

	// Everything there has to be memory for is made before the picture changes
	if (copy_selection(t_cutout))
	{
		OXTImageBitmapPremultiply(t_cutout);
		if (OXTImageRotateBitmap(t_cutout, angle, m_owner->getresizequality(), 0x00, t_rotated))
			OXTImageBitmapUnpremultiply(t_rotated);
		OXTImageFreeBitmap(t_cutout);
	}

	if (t_rotated == nil)
	{
		OXTNoMemoryTellScript();
		return;
	}

	OXTRectangle t_opaque = OXTImageBitmapGetOpaqueBounds(t_rotated, 0);

	if (t_opaque.width == 0 || t_opaque.height == 0)
	{
		// no opaque pixels, leave things as they are
		cutoutsel();
		OXTImageFreeBitmap(t_rotated);
		return;
	}

	xoffset = t_opaque.x;
	yoffset = t_opaque.y;

	// Where the selection is then, in the picture as it is then
	OXTRectangle t_new_selrect;
	OXTImageBitmap *t_new_image = nil;
	bool t_success = true;
	bool t_keeps_size = m_owner->getflag(F_LOCK_LOCATION) || state & CS_BEEN_MOVED;
	if (t_keeps_size)
	{
		int32_t t_new_x, t_new_y;
		t_new_x = selrect.x + ((int32_t)selrect.width - (int32_t)t_opaque.width) / 2;
		t_new_y = selrect.y + ((int32_t)selrect.height - (int32_t)t_opaque.height) / 2;

		// ensure new selrect fits within rect
		t_new_selrect.x = OXTU_max(OXTU_min(t_new_x, (int32_t)rect.width - (int32_t)t_opaque.width), 0);
		t_new_selrect.y = OXTU_max(OXTU_min(t_new_y, (int32_t)rect.height - (int32_t)t_opaque.height), 0);
		t_new_selrect.width = OXTU_min(t_opaque.width, rect.width);
		t_new_selrect.height = OXTU_min(t_opaque.height, rect.height);

		if (t_new_selrect.width != t_opaque.width)
			xoffset += (t_opaque.width - t_new_selrect.width) / 2;
		if (t_new_selrect.height != t_opaque.height)
			yoffset += (t_opaque.height - t_new_selrect.height) / 2;

		if (state & CS_BEEN_MOVED && (t_new_selrect.width > selrect.width
		                              || t_new_selrect.height > selrect.height))
			t_success = OXTImageBitmapCreate(t_new_selrect.width, t_new_selrect.height, t_new_image);
	}
	else
	{
		t_new_selrect = OXTU_make_rect(0, 0, t_opaque.width, t_opaque.height);

		if (m_bitmap->width != t_opaque.width || m_bitmap->height != t_opaque.height)
			t_success = OXTImageBitmapCreate(t_opaque.width, t_opaque.height, t_new_image);
	}

	if (!t_success)
	{
		OXTImageFreeBitmap(t_rotated);
		OXTNoMemoryTellScript();
		return;
	}

	if (t_new_image != nil)
		OXTImageBitmapClear(t_new_image);

	cutoutsel();

	if (state & CS_BEEN_MOVED)
	{
		if (t_new_image != nil)
		{
			OXTImageFreeBitmap(m_selection_image);
			m_selection_image = t_new_image;
		}
		t_dst_image = m_selection_image;
		OXTU_set_rect(trect, 0, 0, selrect.width, selrect.height);
	}
	else
	{
		if (t_new_image != nil)
		{
			OXTImageFreeBitmap(m_bitmap);
			m_bitmap = t_new_image;

			clearundo = true;
		}
		t_dst_image = m_bitmap;
		trect = t_keeps_size ? selrect : t_new_selrect;
	}

	if (!t_keeps_size)
	{
		rect.x = rect.x + (((int32_t)rect.width - t_opaque.width) / 2);
		rect.y = rect.y + (((int32_t)rect.height - t_opaque.height) / 2);
		rect.width = t_opaque.width;
		rect.height = t_opaque.height;
	}
	selrect = t_new_selrect;

	OXTImageBitmapCopyRegionToBitmap(t_rotated, t_dst_image, xoffset, yoffset, trect.x, trect.y, selrect.width, selrect.height);

	OXTImageFreeBitmap(t_rotated);

	if (clearundo && !saveundo())
		return;

	m_owner->sourcerectchanged(rect);
}

bool OXTImageBitmapFlipVertical(OXTImageBitmap *p_src, OXTImageBitmap *&r_flipped)
{
	if (!OXTImageBitmapCreate(p_src->width, p_src->height, r_flipped))
		return false;

	uint8_t *t_src_ptr = (uint8_t*)p_src->data;
	uint8_t *t_dst_ptr = (uint8_t*)r_flipped->data + r_flipped->stride * (r_flipped->height - 1);
	for (uindex_t y = 0; y < p_src->height; y++)
	{
		OXTMemoryCopy(t_dst_ptr, t_src_ptr, r_flipped->stride);
		t_src_ptr += p_src->stride;
		t_dst_ptr -= r_flipped->stride;
	}

	r_flipped->has_transparency = p_src->has_transparency;
	r_flipped->has_alpha = p_src->has_alpha;

	return true;
}

bool OXTImageBitmapFlipHorizontal(OXTImageBitmap *p_src, OXTImageBitmap *&r_flipped)
{
	if (!OXTImageBitmapCreate(p_src->width, p_src->height, r_flipped))
		return false;

	uint8_t *t_src_ptr = (uint8_t*)p_src->data;
	uint8_t *t_dst_ptr = (uint8_t*)r_flipped->data + (r_flipped->width - 1) * sizeof(uint32_t);
	for (uindex_t y = 0; y < p_src->height; y++)
	{
		uint32_t *t_src_row = (uint32_t*)t_src_ptr;
		uint32_t *t_dst_row = (uint32_t*)t_dst_ptr;
		for (uindex_t x = 0; x < p_src->width; x++)
			*t_dst_row-- = *t_src_row++;
		t_src_ptr += p_src->stride;
		t_dst_ptr += r_flipped->stride;
	}

	r_flipped->has_transparency = p_src->has_transparency;
	r_flipped->has_alpha = p_src->has_alpha;

	return true;
}

bool OXTImageBitmapFlip(OXTImageBitmap *p_src, bool p_horizontal, OXTImageBitmap *&r_flipped)
{
	if (p_horizontal)
		return OXTImageBitmapFlipHorizontal(p_src, r_flipped);
	else
		return OXTImageBitmapFlipVertical(p_src, r_flipped);
}

// MW-2007-09-22: [[ Bug 4512 ]] Add support for flipping the alpha channel
void OXTMutableImageRep::flipsel(Boolean ishorizontal)
{
	OXTImageBitmap *t_dst_image = m_bitmap;
	OXTImageBitmap *t_flipped = nil;
	OXTRectangle trect;

	if (!has_selection())
		selrect = OXTU_make_rect(0, 0, m_bitmap->width, m_bitmap->height);

	if (state & CS_BEEN_MOVED)
	{
		if (m_selection_image == nil)
			return;

		if (!OXTImageBitmapFlip(m_selection_image, ishorizontal, t_flipped))
		{
			OXTNoMemoryTellScript();
			return;
		}

		t_dst_image = m_selection_image;
		OXTU_set_rect(trect, 0, 0, selrect.width, selrect.height);
	}
	else
	{
		OXTImageBitmap *t_cutout = nil;
		bool t_is_flipped = OXTImageCopyBitmapRegion(m_bitmap, selrect, t_cutout)
				&& OXTImageBitmapFlip(t_cutout, ishorizontal, t_flipped);
		OXTImageFreeBitmap(t_cutout);
		if (!t_is_flipped)
		{
			OXTNoMemoryTellScript();
			return;
		}
		trect = selrect;
	}

	OXTImageBitmapCopyRegionToBitmap(t_flipped, t_dst_image, 0, 0, trect.x, trect.y, trect.width, trect.height);

	OXTImageFreeBitmap(t_flipped);

	// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
	m_owner->invalidate_rep(rect);
}

////////////////////////////////////////////////////////////////////////////////

void OXTMutableImageRep::pasteimage(OXTImageBitmap *p_bitmap)
{
    //OXTLog("OXTMutableImageRep<%p>::pasteimage()", this);
	OXTImageBitmap *t_selection_image = nil;
	if (!OXTImageCopyBitmap(p_bitmap, t_selection_image))
	{
		OXTNoMemoryTellScript();
		return;
	}

	OXTToolsBorrowSelect();
	
	// MW-2007-12-05: [[ Bug 1931 ]] If we currently own the selection, then make sure
	//   we paste at the centre of the current selection location
	OXTRectangle t_target_rect;
	if (state & CS_OWN_SELECTION)
	{
		t_target_rect = selrect;
		endsel();
	}
	else
	{
		t_target_rect = rect;
		t_target_rect . x = 0;
		t_target_rect . y = 0;
	}
	
	state |= CS_OWN_SELECTION | CS_BEEN_MOVED;
	
	selrect . width = p_bitmap->width;
	selrect . height = p_bitmap->height;
	selrect = OXTU_center_rect(t_target_rect, selrect);
	
	OXTImageFreeBitmap(m_selection_image);
	m_selection_image = t_selection_image;

	OXTImage::activeimage = m_owner;
	// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
	m_owner->invalidate_rep(rect);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTMutableImageRep::saveundo()
{
	OXTUndoForget();

	Ustruct *us = new (nothrow) Ustruct(UT_PAINT);

	OXTImageHandle t_owner = m_owner->GetHandle();
	Retain();

	Lock();
	OXTUndoSave(m_owner, us);
	Unlock();

	bool t_still_there = t_owner.IsValid() && t_owner->getrep() == this;
	if (t_still_there)
	{
		// (Unless the handler has done something else that can be undone)
		us = OXTUndoGetState(m_owner);
		if (us != nil && us->type == UT_PAINT)
		{
			OXTImageFreeBitmap(us->ud.picture);
			us->ud.picture = nil;
			// (Without memory for it there is nothing to go back to)
			OXTOrTellScript(OXTImageCopyBitmap(m_bitmap, us->ud.picture));
		}
	}

	Release();
	return t_still_there;
}

void OXTMutableImageRep::image_undo(Ustruct *us)
{
	if (state & CS_DRAW)
		return;
    
	// (There is none yet when a handler of undoChanged undoes what is about to be painted.
	// One of another size isn't of the picture that the image has now.)
	OXTImageBitmap *t_picture = us->ud.picture;
	if (t_picture == nil || t_picture->width != m_bitmap->width || t_picture->height != m_bitmap->height)
		return;

    // PM-2014-10-01: [[ Bug 13568 ]] Make sure that pressing undo (cmd+z) twice when using paint tools, the second undo undoes the first one.
	us->ud.picture = m_bitmap;
	m_bitmap = t_picture;
    
    // MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
    m_owner->invalidate_rep(rect);
   
}

void OXTMutableImageRep::owner_rect_changed(const OXTRectangle &p_new_rect)
{
	rect = p_new_rect;
}

////////////////////////////////////////////////////////////////////////////////

// MERG-2014-09-16: [[ ImageMetadata ]] Support for image metadata property
bool OXTMutableImageRep::GetMetadata(OXTImageMetadata& r_metadata)
{
    r_metadata = m_metadata;
    
    return true;
}

void OXTMutableImageRep::Lock()
{
    OXTAssert(!m_is_locked);
    m_is_locked = true;
}

void OXTMutableImageRep::Unlock()
{
    OXTAssert(m_is_locked);
    m_is_locked = false;
}

bool OXTMutableImageRep::IsLocked() const
{
    return m_is_locked;
}
