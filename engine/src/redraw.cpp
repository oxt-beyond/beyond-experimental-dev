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
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"
#include "oxtio.h"

#include "globals.h"
#include "currentstacks.h"
#include "stack.h"
#include "stacklst.h"
#include "card.h"
#include "oxtcontrol.h"
#include "objptr.h"
#include "group.h"
#include "field.h"
#include "button.h"
#include "image.h"
#include "redraw.h"
#include "util.h"
#include "oxttheme.h"
#include "bitmapeffect.h"
#include "tilecache.h"
#include "visual.h"
#include "context.h"
#include "scriptresult.h"
#include "variable.h"

#include "graphicscontext.h"

#include "resolution.h"
#include "scrollmessages.h"

#include <time.h>

////////////////////////////////////////////////////////////////////////////////

// IM-2013-08-21: [[ ResIndependence ]] callback wrapper function to create scaled OXTContext
// IM-2013-08-21: [[ ResIndependence ]] Use device coords for tilecache operation
typedef bool (*OXTTileCacheDeviceRenderCallback)(void *context, OXTContext *target, const OXTRectangle& region);
static bool tilecache_device_renderer(OXTTileCacheDeviceRenderCallback p_callback, void *p_context, OXTGContextRef p_target, const OXTRectangle32 &p_rectangle, bool p_is_sprite)
{
	OXTControl *t_control;
	t_control = static_cast<OXTControl*>(p_context);
	
	// IM-2013-09-30: [[ FullscreenMode ]] Apply stack transform to device context
	OXTGAffineTransform t_transform;
	t_transform = t_control->getstack()->getdevicetransform();
	
	// MW-2013-10-29: [[ Bug 11329 ]] Tilecache expects sprite rects to be
	//   relative to top-left of sprite.
	if (p_is_sprite)
	{
		t_transform . tx = 0.0f;
		t_transform . ty = 0.0f;
	}
	
	OXTGContextSave(p_target);
	OXTGContextConcatCTM(p_target, t_transform);
	
	OXTGraphicsContext *t_gfx_context;
	t_gfx_context = new (nothrow) OXTGraphicsContext(p_target);
	OXTMust(t_gfx_context != nullptr);
	
	OXTRectangle t_user_rect;
	t_user_rect = OXTRectangleGetTransformedBounds(p_rectangle, OXTGAffineTransformInvert(t_transform));
    
	bool t_success;
	t_success = p_callback(p_context, t_gfx_context, t_user_rect);
	
	delete t_gfx_context;
	
	OXTGContextRestore(p_target);
	
	return t_success;
}

static bool testtilecache_sprite_renderer(void *p_context, OXTContext *p_target, const OXTRectangle& p_rectangle)
{
	OXTControl *t_control;
	t_control = (OXTControl *)p_context;
				
	// A scrolling layer is an unadorned group.
	bool t_scrolling;
	t_scrolling = t_control -> layer_isscrolling();

	OXTRectangle t_control_rect, t_dirty_rect;
	t_control_rect = t_control -> layer_getoriginrect();
	t_dirty_rect = OXTU_offset_rect(p_rectangle, t_control_rect . x, t_control_rect . y);

	// OXT-Beyond: A scrolling layer is rendered beyond the content rect: that can become
	// larger, and the background of an opaque group is not redrawn for it.
	if (!t_scrolling)
		t_dirty_rect = OXTU_intersect_rect(t_control_rect, t_dirty_rect);
	
	if (OXTU_empty_rect(t_dirty_rect))
		return true;
	
	// IM-2014-07-03: [[ GraphicsPerformance ]] Context origin is the topleft of the sprite so adjust to card coords.
	p_target -> setorigin(-t_control_rect . x, -t_control_rect . y);
	p_target -> cliprect(t_dirty_rect);
	p_target -> setfunction(GXcopy);
	p_target -> setopacity(255);

	t_control -> draw(p_target, t_dirty_rect, false, true);

	return true;
}

static bool testtilecache_device_sprite_renderer(void *p_context, OXTGContextRef p_target, const OXTRectangle32& p_rectangle)
{
	return tilecache_device_renderer(testtilecache_sprite_renderer, p_context, p_target, p_rectangle, true);
}

static bool testtilecache_scenery_renderer(void *p_context, OXTContext *p_target, const OXTRectangle& p_rectangle)
{
	OXTControl *t_control;
	t_control = (OXTControl *)p_context;
    
    p_target->setclip(t_control->getstack()->getvisiblerect());

	// OXT-Beyond: no more of it can be seen than of the containers that it is in
	for(OXTObject *t_parent = t_control->getparent(); t_parent->gettype() == CT_GROUP; t_parent = t_parent->getparent())
	{
		OXTGroup *t_group;
		t_group = static_cast<OXTGroup *>(t_parent);
		if (!t_group->getflag(F_VISIBLE) && !t_group->showinvisible())
			return true;
		p_target->cliprect(t_group->getrect());
		if (t_group->layer_has_clip_rect())
			p_target->cliprect(t_group->layer_get_clip_rect());
	}

	// IM-2014-07-02: [[ GraphicsPerformance ]] Use the redraw() method instead of 
	// reproducing the visibility tests and context clipping here.
	t_control->redraw(p_target, p_rectangle);

	return true;
}

static bool testtilecache_device_scenery_renderer(void *p_context, OXTGContextRef p_target, const OXTRectangle32& p_rectangle)
{
	return tilecache_device_renderer(testtilecache_scenery_renderer, p_context, p_target, p_rectangle, false);
}

bool OXTCard::tilecache_render_foreground(void *p_context, OXTContext *p_target, const OXTRectangle& p_dirty)
{
	OXTCard *t_card;
	t_card = (OXTCard *)p_context;
	
	p_target -> setfunction(GXcopy);
	p_target -> setopacity(255);
    
    t_card -> drawcardborder(p_target, p_dirty);
    t_card -> drawselection(p_target, p_dirty);
    
	return true;
}

bool device_render_foreground(void *p_context, OXTGContextRef p_target, const OXTRectangle32& p_rectangle)
{
	return tilecache_device_renderer(OXTCard::tilecache_render_foreground, p_context, p_target, p_rectangle, false);
}

bool OXTCard::tilecache_render_background(void *p_context, OXTContext *p_target, const OXTRectangle& p_dirty)
{
	OXTCard *t_card;
	t_card = (OXTCard *)p_context;
	
	// MW-2013-10-23: [[ FullscreenMode ]] Make sure we set the clip to the visible rect.
	// IM-2013-12-20: [[ ShowAll ]] Use OXTStack::getvisiblerect() to get the visible area
	OXTRectangle t_visible_rect;
	t_visible_rect = t_card->getstack()->getvisiblerect();
	
	// IM-2014-07-02: [[ GraphicsPerformance ]] Use cliprect() to reduce the clipping region.
	p_target -> cliprect(t_visible_rect);
	p_target -> setfunction(GXcopy);
	p_target -> setopacity(255);

	// IM-2013-09-13: [[ RefactorGraphics ]] Use shared code to render card background
	t_card -> drawbackground(p_target, p_dirty);

	return true;
}

bool device_render_background(void *p_context, OXTGContextRef p_target, const OXTRectangle32& p_rectangle)
{
	return tilecache_device_renderer(OXTCard::tilecache_render_background, p_context, p_target, p_rectangle, false);
}

void OXTCard::render_control(OXTTileCacheRef p_tiler, OXTControl *p_control, const OXTRectangle& p_visible_rect, const OXTGAffineTransform& p_transform)
{
	// Take note of what kind of layer it was.
	bool t_was_container, t_was_sprite, t_was_scrolling;
	t_was_container = p_control -> layer_iscontainer();
	t_was_sprite = p_control -> layer_issprite();
	t_was_scrolling = p_control -> layer_isscrolling();
    
    // Sync the attributes, make sure we commit the new values. OXT-Beyond: Always, for not
	// everything that they depend on (the colors and the blendLevel of a group, the format of
	// an image) takes note of a change.
	p_control -> layer_attrschanged();
    p_control -> layer_computeattrs(true);

    // Now compute the layer's region/clip.
    OXTRectangle t_layer_region, t_layer_clip;
    if (!p_control -> getflag(F_VISIBLE) && !showinvisible())
    {
        // Invisible layers just have empty region/clip.
        t_layer_region = OXTU_make_rect(0, 0, 0, 0);
        t_layer_clip = OXTU_make_rect(0, 0, 0, 0);
    }
    else if (!p_control -> layer_isscrolling())
    {
        // Non-scrolling layer's are the size of their effective rects.
        t_layer_region = p_control -> geteffectiverect();
        t_layer_clip = t_layer_region;
    }
    else
    {
        // For a scrolling layer, the clip is the bounds of the control, while
        // the region we draw is the group's minrect.
        t_layer_region = p_control -> layer_getcontentrect();
        t_layer_clip = p_control -> geteffectiverect();
    }
    
    // IM-2013-10-14: [[ FullscreenMode ]] Constrain each layer to the visible area
    t_layer_clip = OXTU_intersect_rect(t_layer_clip, p_visible_rect);
    
    /* If the layer has a layerClipRect, then apply it here. */
    if (p_control->layer_has_clip_rect())
    {
        t_layer_clip = OXTU_intersect_rect(t_layer_clip, p_control->layer_get_clip_rect());
    }

	// OXT-Beyond: a container is no layer, but the controls in it are
	if (p_control -> layer_iscontainer())
	{
		p_control -> layer_setid(0);

		OXTControl *t_controls, *t_child;
		t_controls = static_cast<OXTGroup *>(p_control) -> getfirstcontrol();
		if (t_controls != nil)
		{
			t_child = t_controls -> prev();
			do
			{
				render_control(p_tiler, t_child, t_layer_clip, p_transform);
				t_child = t_child -> prev();
			}
			while(t_child != t_controls -> prev());
		}

		return;
	}

	// OXT-Beyond: ... and if it was one, those no longer are.
	if (t_was_container)
	{
		p_control -> layer_resetattrs();
		p_control -> layer_computeattrs(true);
	}

	// OXT-Beyond: Scenery and sprites are cached in different ways, and so are sprites that
	// scroll and others. What was cached of a layer that is of another kind now goes as that of
	// one that is gone.
	if (p_control -> layer_issprite() != t_was_sprite || p_control -> layer_isscrolling() != t_was_scrolling)
		p_control -> layer_setid(0);

    // Initialize the layer props.
    OXTTileCacheLayer t_layer;
    t_layer . id = p_control -> layer_getid();
    t_layer . opacity = p_control -> getopacity();
    t_layer . ink = p_control -> getink();
    t_layer . context = p_control;
    
    // The opaqueness of a layer has already been computed. OXT-Beyond: But what is below it
	// is needed for the inks that mix it with that.
    t_layer . is_opaque = p_control -> layer_isopaque() &&
							(t_layer . ink == GXcopy || t_layer . ink == GXblendSrcOver);
    
    // IM-2013-08-21: [[ ResIndependence ]] Use device coords for tilecache operation
    // IM-2013-09-30: [[ FullscreenMode ]] Use stack transform to get device coords
    t_layer . region = OXTRectangle32GetTransformedBounds(t_layer_region, p_transform);
    t_layer . clip = OXTRectangle32GetTransformedBounds(t_layer_clip, p_transform);
	
	OXTRectangle32 t_origin_rect;
	t_origin_rect = OXTRectangle32GetTransformedBounds(p_control -> layer_getoriginrect(), p_transform);
	t_layer . origin_x = t_origin_rect . x;
	t_layer . origin_y = t_origin_rect . y;

	// Now render the layer - what method we use depends on whether the
	// layer is a sprite or not.
	if (p_control -> layer_issprite())
	{
		t_layer . callback = testtilecache_device_sprite_renderer;
		OXTTileCacheRenderSprite(p_tiler, t_layer);
	}
	else
	{
		t_layer . callback = testtilecache_device_scenery_renderer;
		OXTTileCacheRenderScenery(p_tiler, t_layer);
	}
    
    OXTLog("Layer %d - sprite %d, region %d,%d,%d,%d", t_layer.id, p_control->layer_issprite(), t_layer.region.x, t_layer.region.y, t_layer.region.width, t_layer.region.height);
    
    // Upate the id.
    p_control -> layer_setid(t_layer . id);
}

void OXTCard::render(void)
{
	OXTTileCacheRef t_tiler;
	t_tiler = getstack() -> view_gettilecache();
    
    OXTObjptr *t_objptrs;
    t_objptrs = getobjptrs();
    
	if (t_objptrs != nullptr && OXTTileCacheIsClean(t_tiler))
    {
        OXTObjptr *t_objptr;
        t_objptr = t_objptrs -> prev();
        do
        {
            OXTControl *t_control;
            t_control = t_objptr -> getref();
            
            t_control -> layer_resetattrs();
            
            t_objptr = t_objptr -> prev();
        }
        while(t_objptr != t_objptrs -> prev());
    }

	// IM-2013-09-30: [[ FullscreenMode ]] Use stack transform to get device coords
	OXTGAffineTransform t_transform;
	t_transform = getstack()->getdevicetransform();
	
	// IM-2013-10-14: [[ FullscreenMode ]] Get the visible area of the stack
	// IM-2013-12-20: [[ ShowAll ]] Use OXTStack::getvisiblerect() to get the visible area
	OXTRectangle t_visible_rect;
	t_visible_rect = getstack()->getvisiblerect();
    
    OXTTileCacheLayer t_fg_layer;
    t_fg_layer . id = m_fg_layer_id;
    t_fg_layer . region = OXTRectangle32GetTransformedBounds(rect, t_transform);
    t_fg_layer . clip = OXTRectangle32GetTransformedBounds(t_visible_rect, t_transform);
    t_fg_layer . is_opaque = false;
    t_fg_layer . opacity = 255;
    t_fg_layer . ink = GXblendSrcOver;
    t_fg_layer . callback = device_render_foreground;
    t_fg_layer . context = this;
    OXTTileCacheRenderScenery(t_tiler, t_fg_layer);
    m_fg_layer_id = t_fg_layer . id;
    
	if (t_objptrs != nil)
	{
		OXTObjptr *t_objptr;
		t_objptr = t_objptrs -> prev();
		do
		{
			OXTControl *t_control;
			t_control = t_objptr -> getref();
            
            render_control(t_tiler, t_control, t_visible_rect, t_transform);

			// Advance to the object below.
			t_objptr = t_objptr -> prev();
		}
		while(t_objptr != t_objptrs -> prev());
	}

	// IM-2013-10-14: [[ FullscreenMode ]] Render the background into the card's visible area
	OXTTileCacheLayer t_bg_layer;
	t_bg_layer . id = m_bg_layer_id;
	t_bg_layer . region = OXTRectangle32GetTransformedBounds(t_visible_rect, t_transform);
	t_bg_layer . clip = t_bg_layer . region;
	t_bg_layer . is_opaque = true;
	t_bg_layer . opacity = 255;
	t_bg_layer . ink = GXblendSrcOver;
	t_bg_layer . callback = device_render_background;
	t_bg_layer . context = this;
	OXTTileCacheRenderScenery(t_tiler, t_bg_layer);
	m_bg_layer_id = t_bg_layer . id;
}

////////////////////////////////////////////////////////////////////////////////

void OXTRedrawUnlockScreenWithEffects(void)
{
	// MW-2011-09-20: [[ Bug ]] If the screen is unlocked, do nothing.
	if (!OXTRedrawIsScreenLocked())
		return;

	OXTRedrawTakeLock();
	if (!OXTRedrawIsScreenLocked() && OXTEffectsAreWaiting())
	{
		Boolean t_abort;
		
		// MW-2011-09-24: [[ Effects ]] Play an effect in the chosen rect.
		OXTDefaultStackGet() -> effectrect(OXTEffectsGetRect(), t_abort);
	}
	
	OXTRedrawScheduleUpdate();
}

////////////////////////////////////////////////////////////////////////////////

void OXTRedrawDirtyScreen(void)
{
	for (uindex_t i = OXTOpenStacksGetCount(); i > 0; i--)
		OXTOpenStacksGet(i - 1) -> dirtyall();
}

// A script updates the screen after each of its statements that changed
// what is shown (OXTActionsRunAfterStatement). On macOS 11 and later a
// window update waits until AppKit has drawn the window, a display frame
// or more (OXTMacPlatformWindow::DoUpdate), so a script that changed a
// field at every statement spent nearly all its time waiting: a Sudoku
// stack filling its 81 cells with the screen unlocked took 30 seconds on
// an Intel Mac CI runner, and a fifth of a second on Linux. There, the
// first few updates a script asks for after a wait are still made at once
// (a message it shows before a long command is on screen while that
// runs), and after those an update is made once the script has run twice
// as long as the last update took (at least a sixtieth of a second, at
// most a quarter): the screen follows the script many times a second, and
// the script gets two thirds of the time. Until then the update stays
// scheduled; a wait (wait, a dialog, the end of the handler), lock screen
// and a snapshot of the screen make it at once. An update that comes after a
// later statement leaves the script's result as it was (OXTRedrawKeepResult).
#if defined(_MAC_DESKTOP)
// When the next update after a statement is due, how many were made
// before they were due since the last wait, and whether one was left
static real8 s_screen_update_due = 0.0;
static uint32_t s_screen_early_updates = 0;
static bool s_screen_update_left = false;
static const uint32_t kOXTRedrawEarlyUpdates = 3;

// Seconds on a clock that a change of the time of day does not move
static real8 OXTRedrawClock(void)
{
	struct timespec t_time;
	clock_gettime(CLOCK_MONOTONIC, &t_time);
	return t_time.tv_sec + t_time.tv_nsec / 1e9;
}
#endif

bool OXTRedrawIsScreenUpdateDue(void)
{
#if defined(_MAC_DESKTOP)
	if (OXTRedrawClock() >= s_screen_update_due)
		return true;
	if (s_screen_early_updates < kOXTRedrawEarlyUpdates)
	{
		s_screen_early_updates++;
		return true;
	}
	s_screen_update_left = true;
	return false;
#else
	return true;
#endif
}

void OXTRedrawUpdateScreenForWait(void)
{
	OXTRedrawUpdateScreen();
#if defined(_MAC_DESKTOP)
	s_screen_early_updates = 0;
#endif
}

void OXTRedrawCatchUpScreen(void)
{
#if defined(_MAC_DESKTOP)
	if (s_screen_update_left)
		OXTRedrawUpdateScreen();
#endif
}

void OXTRedrawDoUpdateScreen(void)
{
	if (OXTRedrawIsScreenLocked())
		return;

	if (!OXTRedrawIsScreenDirty())
		return;
	
	if (!OXTRedrawIsScreenUpdateEnabled())
		return;
		
	if (OXTOpenStacksGetCount() == 0)
		return;

	// A window update on macOS 11 and later runs the run loop for a moment
	// (OXTMacPlatformWindow::DoUpdate), and a message that comes in there
	// (suspendStack and resumeStack, when a window that was minimized, restored
	// or shown has moved the focus) runs its handler at once; every handler
	// starts by emptying the result.
	// An update can come after any later statement (OXTRedrawIsScreenUpdateDue),
	// so also after a return and before the caller has the value, and before the
	// caller looks at the result of a command. So what runs in an update starts
	// with no result, and what it leaves goes when the script gets its own back.
#if defined(_MAC_DESKTOP)
	OXTScriptResultKeeper t_keep_result;
	real8 t_started = OXTRedrawClock();
#endif

	// (What a widget draws can run a script, which can close a stack)
	for (uindex_t i = OXTOpenStacksGetCount(); i > 0; i--)
	{
		OXTStack *sptr = OXTOpenStacksGet(i - 1);
		if (sptr == nil)
			continue;

		if (sptr->getstate(CS_NEED_RESIZE))
		{
			sptr->setgeom();
            sptr->openrect(sptr->getrect(), WM_LAST, NULL, WP_DEFAULT, OP_NONE);

            // SN-2015-08-31: [[ Bug 15705 ]] From 6.7.7, OXTRedrawUpdateScreen
            //  also removes kOXTActionUpdateScreen from the actions required,
            //  which was not the case beforehand - and the redrawing could nest
            //  here, and eventually set s_screen_is_dirty to false (l.1383)
            OXTRedrawScheduleUpdate();

            OXTRedrawUpdateScreen();
			return;
		}

		sptr -> applyupdates();
	}

	OXTRedrawScreenIsDrawn();

#if defined(_MAC_DESKTOP)
	real8 t_finished = OXTRedrawClock();
	s_screen_update_due = t_finished + OXTMin(OXTMax(2 * (t_finished - t_started), 1.0 / 60), 0.25);
	s_screen_update_left = false;
#endif
}

////////////////////////////////////////////////////////////////////////////////
