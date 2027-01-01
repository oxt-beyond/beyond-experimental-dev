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

#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"
#include "globals.h"
#include "stack.h"
#include "stack-window.h"
#include "card.h"

#include "util.h"
#include "region.h"

#include "resolution.h"

#include "tilecache.h"
#include "redraw.h"
#include "player.h"

////////////////////////////////////////////////////////////////////////////////

void OXTStack::view_init(void)
{
	m_view_fullscreen = false;
	m_view_fullscreenmode = kOXTStackFullscreenModeDefault;
	m_view_rect_was_set = m_view_keeps_window = false;

	m_view_adjusted_stack_rect = m_view_requested_stack_rect = m_view_rect = OXTRectangleMake(0, 0, 0, 0);
	m_view_stack_visible_rect = OXTRectangleMake(0, 0, 0, 0);
	
	// MW-2011-08-26: [[ TileCache ]] Stacks start off with no tilecache.
	m_view_tilecache = nil;
	m_view_bg_layer_id = 0;
	
	// MW-2011-08-19: [[ Redraw ]] Initialize the view's update region
	m_view_update_region = nil;
	
	m_view_transform = OXTGAffineTransformMakeIdentity();
	
	m_view_content_scale = 1.0;

	// IM-2014-01: [[ HiDPI ]] Initialize the view backing surface scale
	m_view_backing_scale = 1.0;
}

void OXTStack::view_copy(const OXTStack &p_view)
{
	m_view_fullscreen = p_view.m_view_fullscreen;
	m_view_fullscreenmode = p_view.m_view_fullscreenmode;
	m_view_rect_was_set = m_view_keeps_window = false;

	m_view_requested_stack_rect = p_view.m_view_requested_stack_rect;
	m_view_adjusted_stack_rect = p_view.m_view_adjusted_stack_rect;
	
	m_view_stack_visible_rect = p_view.m_view_stack_visible_rect;
	
    // FG-2014-01-30 [[ Valgrind ]] Unitinialized value
    m_view_rect = p_view.m_view_rect;

	// MW-2011-08-26: [[ TileCache ]] Stacks start off with no tilecache.
	m_view_tilecache = nil;
	m_view_bg_layer_id = 0;

	// MW-2011-08-19: [[ Redraw ]] Initialize the view's update region
	m_view_update_region = nil;
	
	m_view_transform = p_view.m_view_transform;
	
	m_view_content_scale = p_view.m_view_content_scale;

	// IM-2014-01: [[ HiDPI ]] Initialize the view backing surface scale
	m_view_backing_scale = p_view.m_view_backing_scale;

    // SN-2014-14-10: [[ ViewRect ]] Ensure that the view rect is copied (uninitialised m_view_rect
    //  might lead to a crash)
    m_view_rect = p_view.m_view_rect;
}

void OXTStack::view_destroy(void)
{
	// MW-2011-08-26: [[ TileCache ]] Destroy the stack's tilecache - if any.
	OXTTileCacheDestroy(m_view_tilecache);
	m_view_tilecache = nil;

	// MW-2011-08-19: [[ Redraw ]] Destroy the view's update region.
	OXTRegionDestroy(m_view_update_region);
}

void OXTStack::view_setfullscreen(bool p_fullscreen)
{
	bool t_fullscreen = view_getfullscreen();
	
	// IM-2014-02-12: [[ Bug 11783 ]] We may also need to reset the fonts on Windows when
	//   fullscreen is changed
	bool t_ideal_layout;
	t_ideal_layout = getuseideallayout();

	m_view_fullscreen = p_fullscreen;
	
	// OXT-Beyond: a stack that leaves full screen has the rect again that it
	// had before. (The view was last asked for the screen's when a script had
	// set the stack's rect meanwhile, and the new window was as large as that)
#ifdef _MAC_DESKTOP
	// On a Mac, one that was full screen when it opened stays as large as the
	// screen, until a script gives it a rect or it opens again. Stacks from
	// before can count on that
	bool t_as_before = opened && !m_view_rect_was_set;
#else
	bool t_as_before = false;
#endif
	if (!p_fullscreen && !t_as_before)
		m_view_requested_stack_rect = rect;
	m_view_rect_was_set = false;

	// (And one that a script has made full screen while it was closed has kept
	// its window then, so it was not told that it loses the keyboard and has it
	// again, as with another window)
	bool t_keep_window = m_view_keeps_window && !p_fullscreen && opened && haswindow();
#ifdef _MAC_DESKTOP
	m_view_keeps_window = p_fullscreen && !opened && haswindow() && getflag(F_VISIBLE);
#endif
	
	// IM-2014-01-16: [[ StackScale ]] Reopen the window after changing fullscreen
	if (t_fullscreen != view_getfullscreen())
	{
		// IM-2014-05-27: [[ Bug 12321 ]] Work out here whether or not we need to purge fonts
		if ((t_ideal_layout != getuseideallayout()) && opened)
			m_purge_fonts = true;

		if (t_keep_window)
		{
			if (m_purge_fonts)
			{
				purgefonts();
				m_purge_fonts = false;
			}
			view_update_transform();
			m_window->UpdateStyle();
			dirtyall();
		}
		else
			remakewindow();
		
		// IM-2014-05-27: [[ Bug 12321 ]] Move view transform update to reopenwindow() to allow stack rect to be reset correctly before reopening
	}
}

void OXTStack::view_setfullscreenmode(OXTStackFullscreenMode p_mode)
{
	m_view_fullscreenmode = p_mode;
	
	// IM-2014-01-16: [[ StackScale ]] Update view transform after changing view property
	view_update_transform();
}

OXTStackFullscreenMode OXTStack::view_getfullscreenmode(void) const
{
	return m_view_fullscreenmode;
}

OXTRectangle OXTStack::view_getrect(void) const
{
	return m_view_rect;
}

//////////

void OXTStack::view_set_content_scale(OXTGFloat p_scale)
{
	if (m_view_content_scale == p_scale)
		return;
	
	m_view_content_scale = p_scale;
	
	// IM-2014-01-16: [[ StackScale ]] Update view transform after changing view property
	view_update_transform(true);
	// IM-2014-10-22: [[ Bug 13746 ]] Update window mask when stack scale changes
	loadwindowshape();
}

OXTGFloat OXTStack::view_get_content_scale(void) const
{
	return m_view_content_scale;
}

//////////

// IM-2014-02-13: [[ StackScale ]] Update to work with OXTGRectangles
OXTGRectangle OXTStack::view_constrainstackviewport(const OXTGRectangle &p_rect) const
{
	// IM-2014-01-16: [[ StackScale ]] stack rect now constrained to min/max size elsewhere
	OXTGRectangle t_stackrect;
	t_stackrect = p_rect;
	
	// MW-2012-10-04: [[ Bug 10436 ]] Make sure we constrain stack size to screen size
	//   if in fullscreen mode.
	OXTGRectangle t_new_rect;
	// OXT-Beyond: an engine without windows (-ui, the server) has no screen to
	//   fill, and it ended here. The stack keeps its own rect there.
	OXTDisplay t_display;
	if (view_getfullscreen() && OXTscreen -> getnearestdisplay(OXTGRectangleGetIntegerInterior(t_stackrect), t_display))
	{
		switch (m_view_fullscreenmode)
		{
			case kOXTStackFullscreenResize:
				// resize stack to fullscreen rect
				t_new_rect = OXTRectangleToOXTGRectangle(OXTscreen->fullscreenrect(t_display));
				break;
				
			case kOXTStackFullscreenNoScale:
				// center rect on screen
				t_new_rect = OXTGRectangleCenterOnRect(t_stackrect, OXTRectangleToOXTGRectangle(OXTscreen->fullscreenrect(t_display)));
				break;
				
			case kOXTStackFullscreenExactFit:
			case kOXTStackFullscreenLetterbox:
			case kOXTStackFullscreenNoBorder:
			case kOXTStackFullscreenShowAll:
				// scaling modes should return the requested stack rect
				t_new_rect = t_stackrect;
				break;
				
			default:
				OXTAssert(false);
		}
	}
	else
	{
		// IM-2014-02-28: [[ Bug 11844 ]] Don't constrain stack rect here unless fullscreen
		t_new_rect = t_stackrect;
	}
	
	return t_new_rect;
}

OXTGAffineTransform view_get_stack_transform(OXTStackFullscreenMode p_mode, OXTRectangle p_stack_rect, OXTRectangle p_screen_rect)
{
	OXTGFloat t_scale;
	OXTGAffineTransform t_transform;

	switch (p_mode)
	{
	case kOXTStackFullscreenModeNone:
		return OXTGAffineTransformMakeIdentity();
		
	case kOXTStackFullscreenResize:
		return OXTGAffineTransformMakeIdentity();

	case kOXTStackFullscreenExactFit:
		return OXTGAffineTransformMakeScale((OXTGFloat)p_screen_rect.width / (OXTGFloat)p_stack_rect.width, (OXTGFloat)p_screen_rect.height / (OXTGFloat)p_stack_rect.height);

	case kOXTStackFullscreenLetterbox:
	case kOXTStackFullscreenShowAll:
		t_scale = OXTMin((OXTGFloat)p_screen_rect.width / (OXTGFloat)p_stack_rect.width, (OXTGFloat)p_screen_rect.height / (OXTGFloat)p_stack_rect.height);
		t_transform = OXTGAffineTransformMakeTranslation(-(OXTGFloat)p_stack_rect.width / 2.0, -(OXTGFloat)p_stack_rect.height / 2.0);
		t_transform = OXTGAffineTransformPreScale(t_transform, t_scale, t_scale);
		t_transform = OXTGAffineTransformPreTranslate(t_transform, (OXTGFloat)p_screen_rect.width / 2.0, (OXTGFloat)p_screen_rect.height / 2.0);

		return t_transform;

	case kOXTStackFullscreenNoBorder:
		t_scale = OXTMax((OXTGFloat)p_screen_rect.width / (OXTGFloat)p_stack_rect.width, (OXTGFloat)p_screen_rect.height / (OXTGFloat)p_stack_rect.height);
		t_transform = OXTGAffineTransformMakeTranslation(-(OXTGFloat)p_stack_rect.width / 2.0, -(OXTGFloat)p_stack_rect.height / 2.0);
		t_transform = OXTGAffineTransformPreScale(t_transform, t_scale, t_scale);
		t_transform = OXTGAffineTransformPreTranslate(t_transform, (OXTGFloat)p_screen_rect.width / 2.0, (OXTGFloat)p_screen_rect.height / 2.0);

		return t_transform;

	case kOXTStackFullscreenNoScale:
		// offset so stack is centered in screen
		OXTRectangle t_rect;
		t_rect = OXTU_center_rect(p_screen_rect, p_stack_rect);
		// IM-2013-12-19: [[ Bug 11590 ]] Adjust for screen rect origins other than 0,0
		return OXTGAffineTransformMakeTranslation(t_rect.x - p_screen_rect.x, t_rect.y - p_screen_rect.y);
    default:
        OXTUnreachableReturn(OXTGAffineTransformMakeIdentity());
	}
}

void OXTStack::view_on_rect_changed(void)
{
	// IM-2013-10-03: [[ FullscreenMode ]] if the view rect has changed, update the tilecache geometry
	view_updatetilecacheviewport();
	
	if (view_getfullscreen() || m_window->IsEmptyWhenResized())
		dirtyall();
}

void OXTStack::view_setrect(const OXTRectangle &p_rect)
{
	if (OXTU_equal_rect(p_rect, m_view_rect))
		return;
	
	OXTRectangle t_old_rect;
	t_old_rect = m_view_rect;
	
	// IM-2013-10-08: [[ FullscreenMode ]] Update view rect before calling setsizehints()
	m_view_rect = p_rect;
	
	// IM-2014-01-16: [[ StackScale ]] Update window geometry if we have a window
	// IM-2014-02-27: [[ Bug 11858 ]] Allow window geometry update when stack is closed
	if (haswindow())
	{
		// IM-2013-10-03: [[ FullscreenMode ]] if the view rect has changed, update the window geometry

		// IM-2014-01-24: [[ HiDPI ]] Change to use logical coordinates - device coordinate conversion no longer needed
		/* CODE REMOVED */

		// IM-2013-10-08: [[ FullscreenMode ]] Update window size hints when setting the view geometry.
		m_window->UpdateSizeLimits();
		view_setgeom(m_view_rect);
	}
	
	view_on_rect_changed();
}

// IM-2014-01-16: [[ StackScale ]] Utility method to calculate new rects and view transform
void OXTStack::view_calculate_viewports(const OXTRectangle &p_stack_rect, OXTRectangle &r_adjusted_stack_rect, OXTRectangle &r_view_rect, OXTGAffineTransform &r_transform) const
{
	OXTRectangle t_view_rect;

	OXTGAffineTransform t_transform;
	t_transform = OXTGAffineTransformMakeScale(m_view_content_scale, m_view_content_scale);
	
	OXTRectangle t_stack_rect;
	
	// IM-2014-01-16: [[ StackScale ]] Constrain stack size within the min/max size
	t_stack_rect = constrainstackrect(p_stack_rect);
	
	// IM-2014-01-16: [[ StackScale ]] transform stack rect using scale factor
	// IM-2014-02-13: [[ StackScale ]] Use OXTGRectangle to avoid resizing due to rounding errors
	OXTGRectangle t_scaled_rect;
	t_scaled_rect = OXTGRectangleApplyAffineTransform(OXTRectangleToOXTGRectangle(t_stack_rect), t_transform);

	t_scaled_rect = view_constrainstackviewport(t_scaled_rect);
	
	OXTStackFullscreenMode t_mode;
	
	// OXT-Beyond: (There is none in an engine without windows, as above)
	OXTDisplay t_display;
	if (view_getfullscreen() && OXTscreen -> getnearestdisplay(OXTGRectangleGetIntegerInterior(t_scaled_rect), t_display))
	{
		t_mode = m_view_fullscreenmode;

		t_view_rect = OXTscreen->fullscreenrect(t_display);
		// IM-2013-12-19: [[ Bug 11590 ]] Removed adjustment of screen rect to 0,0 origin
	}
	else
	{
		t_mode = kOXTStackFullscreenModeNone;
		t_view_rect = OXTGRectangleGetIntegerInterior(t_scaled_rect);
	}
	
	// IM-2014-01-16: [[ StackScale ]] store adjusted rect in stack coords
	OXTGRectangle t_adjusted;
	t_adjusted = OXTGRectangleApplyAffineTransform(t_scaled_rect, OXTGAffineTransformInvert(t_transform));
	
	r_adjusted_stack_rect = OXTGRectangleGetIntegerRect(t_adjusted);
	
	r_view_rect = t_view_rect;
	
	// IM-2014-01-16: [[ StackScale ]] append scale transform to fullscreenmode transform
	r_transform = OXTGAffineTransformConcat(view_get_stack_transform(t_mode, OXTGRectangleGetIntegerBounds(t_scaled_rect), t_view_rect), t_transform);
}

#if defined(_MOBILE)
#include "mblsyntax.h"
#include "exec-mobile.h"
#endif
	
void OXTStack::view_update_transform(bool p_ensure_onscreen)
{
	OXTRectangle t_view_rect;
	OXTGAffineTransform t_transform;
    
#if defined(_MOBILE)
    OXTOrientation t_orientation;
    OXTSystemGetOrientation(t_orientation);
    OXTOrientationGetRectForOrientation(t_orientation ,m_view_requested_stack_rect);
#endif
	
	// IM-2014-01-16: [[ StackScale ]] Use utility method to calculate new values
	view_calculate_viewports(m_view_requested_stack_rect, m_view_adjusted_stack_rect, t_view_rect, t_transform);
	
	// IM-2013-12-20: [[ ShowAll ]] Calculate new stack visible rect
	OXTRectangle t_stack_visible_rect;
	t_stack_visible_rect = OXTRectangleGetTransformedBounds(OXTRectangleMake(0, 0, t_view_rect.width, t_view_rect.height), OXTGAffineTransformInvert(t_transform));
	if (m_view_fullscreenmode == kOXTStackFullscreenLetterbox || m_view_fullscreenmode == kOXTStackFullscreenNoScale)
		t_stack_visible_rect = OXTU_intersect_rect(t_stack_visible_rect, OXTRectangleMake(0, 0, m_view_adjusted_stack_rect.width, m_view_adjusted_stack_rect.height));
	
	// IM-2013-10-03: [[ FullscreenMode ]] if the transform has changed, redraw everything
	// IM-2013-12-20: [[ ShowAll ]] if the stack viewport has changed, redraw everything
	bool t_rect_changed, t_transform_changed;
	t_rect_changed = !OXTU_equal_rect(t_stack_visible_rect, m_view_stack_visible_rect);
	t_transform_changed = !OXTGAffineTransformIsEqual(t_transform, m_view_transform);
	if (t_rect_changed || t_transform_changed)
	{
		m_view_transform = t_transform;
		m_view_stack_visible_rect = t_stack_visible_rect;
		
		dirtyall();
		if (t_transform_changed)
			this->OnViewTransformChanged();
	}
	
	// PM-2015-07-17: [[ Bug 13754 ]] Make sure stack does not disappear off screen when changing the scalefactor
    OXTRectangle t_bounded_rect;
    if (p_ensure_onscreen)
    {
        // AL-2015-10-01: [[ Bug 16017 ]] Remember location of stacks on a second monitor
        OXTDisplay t_nearest_display;
        if (OXTscreen -> getnearestdisplay(t_view_rect, t_nearest_display))
        {
			OXTRectangle t_screen_rect;
            t_screen_rect = t_nearest_display . viewport;
            t_bounded_rect = OXTU_bound_rect(t_view_rect, t_screen_rect . x, t_screen_rect . y, t_screen_rect . width, t_screen_rect . height);
        }
        else
        {
            // In noUI mode, we don't have a nearest display.
            t_bounded_rect = OXTU_bound_rect(t_view_rect, 0, 0, OXTscreen -> getwidth(), OXTscreen -> getheight());
        }
    }
    else
    {
        t_bounded_rect = t_view_rect;
    }
    
    // IM-2014-01-16: [[ StackScale ]] Update view rect if needed
    view_setrect(t_bounded_rect);
}

OXTRectangle OXTStack::view_setstackviewport(const OXTRectangle &p_rect)
{
	m_view_requested_stack_rect = p_rect;

	// IM-2014-01-16: [[ StackScale ]] Update view transform after changing view property
	view_update_transform();
	
	return m_view_adjusted_stack_rect;
}

void OXTStack::view_configure(bool p_user)
{
	view_configure_with_rect(p_user, m_window->GetRect());
}

void OXTStack::view_configure_with_rect(bool p_user, const OXTRectangle& p_view_rect)
{
	// IM-2014-10-29: [[ Bug 13812 ]] Remove need resize check and unset flag
	m_view_need_resize = false;

	if (!OXTU_equal_rect(p_view_rect, m_view_rect))
	{
		// IM-2014-02-13: [[ StackScale ]] Test if the view size has changed
		bool t_resize;
		t_resize = p_view_rect.width != m_view_rect.width || p_view_rect.height != m_view_rect.height;
		
		m_view_rect = p_view_rect;
		
		view_on_rect_changed();
		
		if (view_getfullscreen())
		{
			// IM-2014-01-16: [[ StackScale ]] recalculate fullscreenmode transform after view rect change
			view_update_transform();
		}
		else
		{
			uint32_t t_current_width, t_current_height;
			t_current_width = m_view_adjusted_stack_rect.width;
			t_current_height = m_view_adjusted_stack_rect.height;
			
			// IM-2014-01-16: [[ StackScale ]] set the stack rects to the scaled down view rect
			m_view_requested_stack_rect = m_view_adjusted_stack_rect = OXTRectangleGetTransformedBounds(m_view_rect, OXTGAffineTransformInvert(m_view_transform));
			
			// IM-2014-02-13: [[ StackScale ]] If the view size has not changed then make sure
			//   the stack size also remains the same
			if (!t_resize)
			{
				//restore current logical width & height
				m_view_requested_stack_rect.width = m_view_adjusted_stack_rect.width = t_current_width;
				m_view_requested_stack_rect.height = m_view_adjusted_stack_rect.height = t_current_height;
			}
			
			// IM-2014-02-06: [[ ShowAll ]] Update the visible stack rect
			m_view_stack_visible_rect = OXTRectangleMake(0, 0, m_view_adjusted_stack_rect.width, m_view_adjusted_stack_rect.height);
		}
	}
	configure(p_user);
}

OXTRectangle OXTStack::view_getstackviewport()
{
	return m_view_adjusted_stack_rect;
}

void OXTStack::view_render(OXTGContextRef p_target, OXTRectangle p_rect)
{
    if (getextendedstate(ECS_DONTDRAW))
        return;
    
    // redraw borders if visible

	// scale & position stack redraw rect
	// update stack region
	// IM-2014-01-16: [[ StackScale ]] Transform redraw rect to stack coords in all cases
	OXTRectangle t_update_rect;
	t_update_rect = OXTRectangleGetTransformedBounds(p_rect, OXTGAffineTransformInvert(m_view_transform));
	
	OXTGContextSave(p_target);
	OXTGContextConcatCTM(p_target, m_view_transform);
	
	if (view_getfullscreen())
	{
		
		// IM-2013-12-19: [[ ShowAll ]] Check if the view background needs to be drawn
		// IM-2013-12-20: [[ ShowAll ]] Draw the stack into its viewport
		if (!OXTU_rect_in_rect(t_update_rect, m_view_stack_visible_rect))
		{
			// IM-2013-10-08: [[ FullscreenMode ]] draw the view backdrop if the render area
			// falls outside the stack rect
			/* OVERHAUL - REVISIT: currently just draws black behind the stack area */
			OXTGContextAddRectangle(p_target, OXTRectangleToOXTGRectangle(t_update_rect));
			OXTGContextSetFillRGBAColor(p_target, 0.0, 0.0, 0.0, 1.0);
			OXTGContextFill(p_target);
		}

		t_update_rect = OXTU_intersect_rect(t_update_rect, m_view_stack_visible_rect);
		
		OXTGContextClipToRect(p_target, OXTRectangleToOXTGRectangle(t_update_rect));
	}

		render(p_target, t_update_rect);
		OXTGContextRestore(p_target);
	}

// IM-2013-10-14: [[ FullscreenMode ]] Move update region tracking into view abstraction
void OXTStack::view_updatewindow(void)
{
	if (m_view_update_region == nil)
		return;
	
	// IM-2014-01-24: [[ HiDPI ]] Change to use logical coordinates - device coordinate conversion no longer needed
	/* CODE REMOVED */
	
	m_window->Draw(m_view_update_region);
}

void OXTStack::view_updatestack(OXTRegionRef p_region)
{
	// transform stack region to view region
	OXTRegionRef t_view_region;
	t_view_region = nil;

	// IM-2014-01-24: [[ HiDPI ]] Change to use logical coordinates - convert to view coordinates rather than device coords
	
	/* UNCHECKED */ OXTRegionTransform(p_region, getviewtransform(), t_view_region);
	
	m_window->Draw(t_view_region);

	OXTRegionDestroy(t_view_region);
}

OXTPoint OXTStack::view_viewtostackloc(const OXTPoint &p_loc) const
{
	return OXTPointTransform(p_loc, OXTGAffineTransformInvert(m_view_transform));
}

////////////////////////////////////////////////////////////////////////////////

bool OXTStack::view_getacceleratedrendering(void)
{
	return m_view_tilecache != nil;
}

void OXTStack::view_setacceleratedrendering(bool p_value)
{
#ifdef _SERVER
    // We don't have accelerated rendering on Server
    return;
#else
    
	// If we are turning accelerated rendering off, then destroy the tilecache.
	if (!p_value)
	{
		OXTTileCacheDestroy(m_view_tilecache);
		m_view_tilecache = nil;
		
		// MW-2012-03-15: [[ Bug ]] Make sure we dirty the stack to ensure all the
		//   layer mode attrs are rest.
		dirtyall();
		
		return;
	}
	
	// If we are turning accelerated rendering on, and we already have a tile-
	// cache, then do nothing.
	if (m_view_tilecache != nil)
		return;
	
	// Otherwise, we configure based on platform settings.
	int32_t t_tile_size;
	int32_t t_cache_limit;
	OXTTileCacheCompositorType t_compositor_type;
#ifdef _MAC_DESKTOP
	t_compositor_type = kOXTTileCacheCompositorCoreGraphics;
	t_tile_size = 32;
	t_cache_limit = 32 * 1024 * 1024;
#elif defined(_WINDOWS_DESKTOP) || defined(_LINUX_DESKTOP) || defined(__EMSCRIPTEN__)
	t_compositor_type = kOXTTileCacheCompositorSoftware;
	t_tile_size = 32;
	t_cache_limit = 32 * 1024 * 1024;
#elif defined(_ANDROID_MOBILE)
	t_compositor_type = kOXTTileCacheCompositorStaticOpenGL;
	
	OXTRectangle t_viewport;
	t_viewport = OXTscreen -> getdisplays() . get_main() . viewport;
	
	// IM-2014-01-30: [[ HiDPI ]] Use backing-surface size to determine small, medium, or large
	t_viewport = OXTRectangleGetScaledBounds(t_viewport, view_getbackingscale());
	
	bool t_small_screen, t_medium_screen;
	t_small_screen = OXTMin(t_viewport . width, t_viewport . height) <= 480 && OXTMax(t_viewport . width, t_viewport . height) <= 640;
	t_medium_screen = OXTMin(t_viewport . width, t_viewport . height) <= 768 && OXTMax(t_viewport . width, t_viewport . height) <= 1024;
	
	if (t_small_screen)
		t_tile_size = 32, t_cache_limit = 16 * 1024 * 1024;
	else if (t_medium_screen)
		t_tile_size = 64, t_cache_limit = 32 * 1024 * 1024;
	else
		t_tile_size = 64, t_cache_limit = 64 * 1024 * 1024;
#else
#   error "No tile cache implementation defined for this platform"
#endif
	
	OXTTileCacheCreate(t_tile_size, t_cache_limit, m_view_tilecache);
	view_updatetilecacheviewport();
	view_setcompositor(t_compositor_type);
	
	dirtyall();
#endif /* !_SERVER */
}

//////////

OXTTileCacheCompositorType OXTStack::view_getcompositortype(void)
{
	if (m_view_tilecache == nil)
		return kOXTTileCacheCompositorNone;
	else
		return OXTTileCacheGetCompositor(m_view_tilecache);
}

void OXTStack::view_setcompositortype(OXTTileCacheCompositorType p_type)
{
	if (p_type == kOXTTileCacheCompositorNone)
	{
		OXTTileCacheDestroy(m_view_tilecache);
		m_view_tilecache = nil;
	}
	else
	{
		if (m_view_tilecache == nil)
		{
			OXTTileCacheCreate(32, 4096 * 1024, m_view_tilecache);
			
			view_updatetilecacheviewport();
		}
		
		view_setcompositor(p_type);
	}
	
	dirtyall();
}

void OXTStack::view_setcompositor(OXTTileCacheCompositorType p_type)
{
#ifdef _ANDROID_MOBILE
	// A phone's app draws with OpenGL or without it, and only the stack on the screen says
	// which. One that is not there gets its compositor when it comes to the front: made
	// before, it turned OpenGL on for the stack on the screen, and turned it off for that
	// one when it went, which then drew with an OpenGL context that was gone.
	if (!haswindow() || getextendedstate(ECS_DONTDRAW))
	{
		OXTTileCacheSetCompositorForLater(m_view_tilecache, p_type);
		return;
	}
#endif
	OXTTileCacheSetCompositor(m_view_tilecache, p_type);
}

//////////

uint32_t OXTStack::view_getcompositorcachelimit()
{
	if (m_view_tilecache == nil)
		return 0;
	else
		return OXTTileCacheGetCacheLimit(m_view_tilecache);
}

void OXTStack::view_setcompositorcachelimit(uint32_t p_limit)
{
	if (m_view_tilecache != nil)
	{
		OXTTileCacheSetCacheLimit(m_view_tilecache, p_limit);
		dirtyall();
	}
}

//////////

bool OXTStack::view_isvalidcompositortilesize(uint32_t p_size)
{
	return OXTIsPowerOfTwo(p_size) && p_size >= 16 && p_size <= 256;
}

uint32_t OXTStack::view_getcompositortilesize()
{
	if (m_view_tilecache == nil)
		return 0;
	else
		return OXTTileCacheGetTileSize(m_view_tilecache);
}

void OXTStack::view_setcompositortilesize(uint32_t p_size)
{
	if (m_view_tilecache != nil)
	{
		OXTTileCacheSetTileSize(m_view_tilecache, p_size);
		dirtyall();
	}
}

////////////////////////////////////////////////////////////////////////////////

bool view_device_render_background(void *p_context, OXTGContextRef p_target, const OXTRectangle32& p_rectangle)
{
	/* OVERHAUL - REVISIT: currently just draws black behind the stack area */
	OXTGContextAddRectangle(p_target, OXTRectangle32ToOXTGRectangle(p_rectangle));
	OXTGContextSetFillRGBAColor(p_target, 0.0, 0.0, 0.0, 1.0);
	OXTGContextFill(p_target);
	
	return true;
}

void OXTStack::view_updatetilecache(void)
{
	if (m_view_tilecache == nil)
		return;
	
	// If the tilecache is not valid, flush it.
	if (!OXTTileCacheIsValid(m_view_tilecache))
		OXTTileCacheFlush(m_view_tilecache);
	
	OXTTileCacheBeginFrame(m_view_tilecache);
	curcard -> render();

	// IM-2013-10-14: [[ FullscreenMode ]] Add tilecache scenery layer to render the view background
	
	// Final step is to render the background. Note that the background layer
	// really only needs to be the rect rounded outward to the nearest tile
	// boundaries, but 8192, 8192 is bigger than it can ever be at present so
	// is an easier alternative.
	OXTTileCacheLayer t_bg_layer;
	t_bg_layer . id = m_view_bg_layer_id;
	t_bg_layer . region = OXTRectangle32Make(0, 0, 8192, 8192);
	t_bg_layer . clip = OXTRectangle32Make(0, 0, 8192, 8192);
	t_bg_layer . is_opaque = true;
	t_bg_layer . opacity = 255;
	t_bg_layer . ink = GXblendSrcOver;
	t_bg_layer . callback = view_device_render_background;
	t_bg_layer . context = this;
	OXTTileCacheRenderScenery(m_view_tilecache, t_bg_layer);
	m_view_bg_layer_id = t_bg_layer . id;
	
	OXTTileCacheEndFrame(m_view_tilecache);
}

void OXTStack::view_deactivatetilecache(void)
{
    if (m_view_tilecache == nil)
        return;
    
    OXTTileCacheDeactivate(m_view_tilecache);
}

void OXTStack::view_activatetilecache(void)
{
	if (m_view_tilecache == nil)
		return;
	
	OXTTileCacheActivate(m_view_tilecache);
}

void OXTStack::view_compacttilecache(void)
{
	if (m_view_tilecache == nil)
		return;
	
	OXTTileCacheCompact(m_view_tilecache);
}

void OXTStack::view_updatetilecacheviewport(void)
{
	if (m_view_tilecache == nil)
		return;
	
	// IM-2013-10-02: [[ FullscreenMode ]] Use view rect when setting the size of the tilecache
	// IM-2013-10-10: [[ FullscreenMode ]] Align tilecache viewport to origin
	// IM-2014-01-24: [[ HiDPI ]] Set tilecache viewport in backing surface coords
	OXTRectangle t_view_rect;
	t_view_rect = OXTRectangleMake(0, 0, m_view_rect.width, m_view_rect.height);
	
	OXTRectangle t_surface_rect;
	t_surface_rect = OXTRectangleGetScaledBounds(t_view_rect, view_getbackingscale());
	
	OXTTileCacheSetViewport(m_view_tilecache, t_surface_rect);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTStack::view_snapshottilecache(const OXTRectangle &p_stack_rect, OXTGImageRef &r_image)
{
	if (m_view_tilecache == nil)
		return false;
	
	// MW-2013-10-29: [[ Bug 11330 ]] Transform stack to (local) view co-ords.
	OXTRectangle t_view_rect;
	t_view_rect = OXTRectangleGetTransformedBounds(p_stack_rect, getviewtransform());
	t_view_rect = OXTU_intersect_rect(t_view_rect, OXTU_make_rect(0, 0, view_getrect() . width, view_getrect() . height));
	
	// IM-2014-01-24: [[ HiDPI ]] use backing surface coords for tilecache operations
	OXTRectangle t_device_rect;
	t_device_rect = OXTRectangleGetScaledBounds(t_view_rect, view_getbackingscale());
	return OXTTileCacheSnapshot(m_view_tilecache, t_device_rect, r_image);
}

////////////////////////////////////////////////////////////////////////////////

// IM-2013-10-14: [[ FullscreenMode ]] Move update region tracking into view abstraction
void OXTStack::view_apply_updates()
{
	// IM-2014-09-23: [[ Bug 13349 ]] Sync window geometry before any redraw updates.
	if (m_view_need_resize)
	{
		view_update_geometry();
		m_view_need_redraw = true;
	}
	
	// Ensure the content is up to date.
	if (m_view_need_redraw)
	{
		// IM-2014-09-30: [[ Bug 13501 ]] Unset need_redraw flag here to prevent further updates while drawing

		// We no longer need to redraw.
		m_view_need_redraw = false;
		
		// MW-2012-04-20: [[ Bug 10185 ]] Only update if there is a window to update.
		//   (we can get here if a stack has its window taken over due to go in window).
		if (haswindow())
		{
			
			// MW-2011-09-08: [[ TileCache ]] If we have a tilecache, then attempt to update
			//   it.
			updatetilecache();
			
			// MW-2011-09-08: [[ TileCache ]] Perform a redraw of the window within
			//   the update region.
			view_updatewindow();
			
			// Clear the update region.
			OXTRegionSetEmpty(m_view_update_region);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////

OXTRectangle OXTStack::view_getwindowrect(OXTGAffineTransform& r_transform) const
{
	r_transform = view_getviewtransform();
	return m_window->GetRectWithFrame(r_transform);
}

void OXTStack::view_setgeom(const OXTRectangle &p_rect)
{
	// IM-2014-09-23: [[ Bug 13349 ]] Defer window resizing if the screen is locked.
	if ((OXTRedrawIsScreenLocked() || !OXTRedrawIsScreenUpdateEnabled()) && (opened && getflag(F_VISIBLE)))
	{
		m_view_need_resize = true;
		OXTRedrawScheduleUpdateForStack(this);
		
		return;
	}
	
	dirtyall();
	m_window->SetRect(p_rect);
}

void OXTStack::view_update_geometry()
{
	if (m_view_need_resize &&
        haswindow())
		m_window->SetRect(m_view_rect);
	
	m_view_need_resize = false;
}

void OXTStack::view_setbackingscale(OXTGFloat p_scale)
{
	if (p_scale == m_view_backing_scale)
		return;
	
	m_view_backing_scale = p_scale;

	// IM-2014-06-30: [[ Bug 12715 ]] backing scale changes occur when redrawing the whole stack,
	// so we need to update the tilecache here before continuing to draw.
	
	view_flushtilecache();
	view_updatetilecacheviewport();
	view_updatetilecache();
	// IM-2014-10-22: [[ Bug 13746 ]] Update window mask when backing scale changes
	loadwindowshape();
}

////////////////////////////////////////////////////////////////////////////////
