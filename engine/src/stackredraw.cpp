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

#include "card.h"
#include "graphics_util.h"
#include "objptr.h"
#include "redraw.h"
#include "region.h"
#include "stack.h"
#include "stack-window.h"
#include "tilecache.h"
#include "util.h"

#include "interface-settings.h"

////////////////////////////////////////////////////////////////////////////////

// How a place on a stack becomes one in its window and on the screen

OXTGAffineTransform OXTStack::view_getviewtransform(void) const
{
	return m_view_transform;
}

OXTRectangle OXTStack::view_getstackvisiblerect(void)
{
	return m_view_stack_visible_rect;
}

OXTGFloat OXTStack::view_getbackingscale(void) const
{
	return m_view_backing_scale;
}

// MW-2011-09-12: [[ MacScroll ]] Return the scroll of the stack as currently
//   applied.
int32_t OXTStack::getscroll(void) const
{
	return m_scroll;
}

OXTGAffineTransform OXTStack::gettransform(void) const
{
	OXTGAffineTransform t_transform;
	// IM-2013-10-11: [[ FullscreenMode ]] Add scroll offset to stack transform
	t_transform = OXTGAffineTransformMakeTranslation(0.0, -(OXTGFloat)getscroll());
	
	return t_transform;
}

OXTGAffineTransform OXTStack::getviewtransform(void) const
{
	return OXTGAffineTransformConcat(view_getviewtransform(), gettransform());
}

OXTPoint OXTStack::stacktowindowloc(const OXTPoint &p_stackloc) const
{
	// IM-2014-01-07: [[ StackScale ]] Use stack->view transform to convert coords
	return OXTGPointToOXTPoint(OXTGPointApplyAffineTransform(OXTPointToOXTGPoint(p_stackloc), getviewtransform()));
}

OXTPoint OXTStack::windowtostackloc(const OXTPoint &p_windowloc) const
{
	// IM-2014-01-07: [[ StackScale ]] Use view->stack transform to convert coords
	return OXTGPointToOXTPoint(OXTGPointApplyAffineTransform(OXTPointToOXTGPoint(p_windowloc), OXTGAffineTransformInvert(getviewtransform())));
}

OXTGAffineTransform OXTStack::getdevicetransform(void) const
{
	OXTGFloat t_scale;
	t_scale = view_getbackingscale();
	
	return OXTGAffineTransformConcat(OXTGAffineTransformMakeScale(t_scale, t_scale), getviewtransform());
}

OXTGFloat OXTStack::getdevicescale(void) const
{
	OXTGAffineTransform t_transform;
	t_transform = getdevicetransform();
	
	return OXTMax(fabsf(t_transform.a), fabsf(t_transform.d));
}

OXTGAffineTransform OXTStack::view_getroottransform(void) const
{
	return OXTGAffineTransformMakeTranslation(m_view_rect.x, m_view_rect.y);
}

OXTGAffineTransform OXTStack::getroottransform(void) const
{
	return OXTGAffineTransformConcat(view_getroottransform(), getviewtransform());
}

OXTPoint OXTStack::globaltostackloc(const OXTPoint &p_windowloc) const
{
	// IM-2014-01-07: [[ StackScale ]] Use root->stack transform to convert coords
	return OXTGPointToOXTPoint(OXTGPointApplyAffineTransform(OXTPointToOXTGPoint(p_windowloc), OXTGAffineTransformInvert(getroottransform())));
}

OXTPoint OXTStack::stacktogloballoc(const OXTPoint &p_stackloc) const
{
	// IM-2014-01-07: [[ StackScale ]] Use stack->root transform to convert coords
	return OXTGPointToOXTPoint(OXTGPointApplyAffineTransform(OXTPointToOXTGPoint(p_stackloc), getroottransform()));
}

OXTRectangle OXTStack::recttoroot(const OXTRectangle& p_rect)
{
	// IM-2014-01-07: [[ StackScale ]] Use stack->root transform to convert coords
	return OXTRectangleGetTransformedBounds(p_rect, getroottransform());
}

// (util.h)
OXTRectangle OXTU_recttoroot(OXTStack *sptr, const OXTRectangle &orect)
{
	return sptr -> recttoroot(orect);
}

void OXTStack::translatecoords(OXTStack *dest, int2 &x, int2 &y)
{
	// WEBREV
	// IM-2013-10-09: [[ FullscreenMode ]] Reimplement using OXTStack::stacktogloballoc
	OXTPoint t_loc;
	t_loc = OXTPointMake(x, y);

	t_loc = stacktogloballoc(t_loc);
	t_loc = dest->globaltostackloc(t_loc);

	x = t_loc.x;
	y = t_loc.y;
}

////////////////////////////////////////////////////////////////////////////////

// What of a stack, and of its card, must be drawn again

// IM-2013-10-14: [[ FullscreenMode ]] Move update region tracking into view abstraction
void OXTStack::view_dirty_rect(const OXTRectangle &p_rect)
{
    OXTRectangle t_visible_rect = OXTRectangleGetTransformedBounds(view_getstackvisiblerect(), view_getviewtransform());
    OXTRectangle t_dirty_rect = OXTU_intersect_rect(p_rect, t_visible_rect);

	if (t_dirty_rect.width == 0 || t_dirty_rect.height == 0)
		return;
	
	// If there is no region yet, make one.
	if (m_view_update_region == nil)
		/* UNCHECKED */ OXTRegionCreate(m_view_update_region);
	
	OXTRegionIncludeRect(m_view_update_region, t_dirty_rect);
	
	// Mark the stack as needing a redraw and schedule an update.
	m_view_need_redraw = true;

	OXTRedrawScheduleUpdateForStack(this);
}

void OXTStack::dirtyrect(const OXTRectangle& p_dirty_rect)
{
	// Make sure we are open and visible.
	if (!opened || !getflag(F_VISIBLE))
		return;

	// Make sure we have a card.
	if (curcard == nil)
		return;

	// IM-2013-12-19: [[ ShowAll ]] clip the transformed dirty rect to the visible viewport
	OXTRectangle t_dirty_rect;
	t_dirty_rect = OXTRectangleGetTransformedBounds(p_dirty_rect, gettransform());
	
	t_dirty_rect = OXTU_intersect_rect(view_getstackvisiblerect(), t_dirty_rect);

	// Make sure the dirty rect falls within the windowshape bounds.
	const OXTWindowShape *t_shape;
	t_shape = m_window->GetShape();
	if (t_shape != nil)
		t_dirty_rect = OXTU_intersect_rect(OXTU_make_rect(0, 0, t_shape -> width, t_shape -> height), t_dirty_rect);

	if (OXTU_empty_rect(t_dirty_rect))
		return;
	
	OXTRectangle t_view_rect;
	t_view_rect = OXTRectangleGetTransformedBounds(t_dirty_rect, view_getviewtransform());
	
	view_dirty_rect(t_view_rect);
}

void OXTStack::view_flushtilecache(void)
{
	if (m_view_tilecache == nil)
		return;
	
	OXTTileCacheFlush(m_view_tilecache);
}

OXTRectangle OXTStack::getvisiblerect(void)
{
	OXTRectangle t_rect;
	t_rect = view_getstackvisiblerect();
	
	return OXTRectangleGetTransformedBounds(t_rect, OXTGAffineTransformInvert(gettransform()));
}

void OXTStack::dirtyall(void)
{
	// Make sure we are open and visible.
	if (!opened || !getflag(F_VISIBLE))
		return;

	// Make sure we have a card.
	if (curcard == nil)
		return;

	// MW-2011-09-08: [[ TileCache ]] A 'dirtyall' request means wipe all cached
	//   data.
	view_flushtilecache();

	// MW-2011-09-21: [[ Layers ]] Make sure all the layers on the current card
	//   recompute their id's and other attrs.
	OXTObjptr *t_objptr;
	t_objptr = curcard -> getobjptrs();
	if (t_objptr != nil)
	{
		do
		{
			t_objptr -> getref() -> layer_resetattrs();
			t_objptr = t_objptr -> next();
		}
		while(t_objptr != curcard -> getobjptrs());
	}

    // The forum's report of 2026-11-28 (neville, p=27062; inherited from
    //   LiveCode): on a Mac, with the menu bar hack (a stack whose menubar
    //   group is shifted up out of view, editMenus false), "go to card"
    //   left the bottom of the window drawn as the card before, as tall as
    //   the menu bar. The visible rect is in stack coordinates; dirtyrect()
    //   takes card coordinates and shifts them up by the scroll, so the
    //   bottom 'scroll' pixels were never dirtied. Hand it the visible rect
    //   in card coordinates. Where the scroll is 0 (every other platform,
    //   and a Mac stack without the hack) the two are the same rect.
    dirtyrect(getvisiblerect());
}

OXTRectangle OXTStack::getcardrect() const
{
	OXTRectangle t_stackrect;
	t_stackrect = OXTRectangleMake(0, 0, rect.width, rect.height);
	
	OXTRectangle t_cardrect;
	t_cardrect = OXTRectangleGetTransformedBounds(t_stackrect, OXTGAffineTransformInvert(gettransform()));
	
	t_cardrect.x = t_cardrect.y = 0;
	t_cardrect.height += getscroll();
	
	return t_cardrect;
}

void OXTStack::dirtywindowname(void)
{
	state |= CS_TITLE_CHANGED;
	OXTValueAssign(titlestring, kOXTEmptyString);

	OXTRedrawScheduleUpdateForStack(this);
}

void OXTCard::layer_dirtyrect(const OXTRectangle& p_dirty_rect)
{
	getstack() -> dirtyrect(p_dirty_rect);
}

void OXTCard::dirtyselection(const OXTRectangle &p_rect)
{
    OXTRectangle t_rect = OXTU_reduce_rect(p_rect, -(1 + OXTsizewidth / 2));
    
    OXTTileCacheRef t_tilecache = getstack()->view_gettilecache();
    if (t_tilecache != nullptr)
    {
        OXTGAffineTransform t_transform =
                getstack()->getdevicetransform();
        
        OXTRectangle32 t_device_rect =
                OXTRectangle32GetTransformedBounds(t_rect, t_transform);
        
        OXTTileCacheUpdateScenery(t_tilecache, m_fg_layer_id, t_device_rect);
    }
    
    layer_dirtyrect(t_rect);
}

////////////////////////////////////////////////////////////////////////////////
