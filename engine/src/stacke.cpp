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

#include "stack.h"
#include "stack-window.h"
#include "aclip.h"
#include "card.h"
#include "oxtcontrol.h"
#include "player.h"
#include "sellst.h"
#include "visual.h"
#include "util.h"
#include "mode.h"
#include "osspec.h"
#include "redraw.h"
#include "region.h"
#include "globals.h"
#include "lockmessages.h"
#include "inputstate.h"
#include "interface-settings.h"
#include "context.h"


#include "graphicscontext.h"

#include "graphics.h"
#include "resolution.h"

////////////////////////////////////////////////////////////////////////////////

#define DISSOLVE_SIZE 16
#define DISSOLVE_MASK 15

static uint2 Checkersize = 64;
static uint2 Venetiansize = 64;

static Boolean barneffect_step(const OXTRectangle &drect, OXTStackSurface *p_target, OXTGImageRef p_start, OXTGImageRef p_end, Visual_effects dir, uint4 delta, uint4 duration);
static Boolean checkerboardeffect_step(const OXTRectangle &drect, OXTStackSurface *p_target, OXTGImageRef p_start, OXTGImageRef p_end, Visual_effects dir, uint4 delta, uint4 duration);
static Boolean dissolveeffect_step(const OXTRectangle &drect, OXTStackSurface *p_target, OXTGImageRef p_start, OXTGImageRef p_end, Visual_effects dir, uint4 delta, uint4 duration);
static Boolean iriseffect_step(const OXTRectangle &drect, OXTStackSurface *p_target, OXTGImageRef p_start, OXTGImageRef p_end, Visual_effects dir, uint4 delta, uint4 duration);
static Boolean pusheffect_step(const OXTRectangle &drect, OXTStackSurface *p_target, OXTGImageRef p_start, OXTGImageRef p_end, Visual_effects dir, uint4 delta, uint4 duration);
static Boolean revealeffect_step(const OXTRectangle &drect, OXTStackSurface *p_target, OXTGImageRef p_start, OXTGImageRef p_end, Visual_effects dir, uint4 delta, uint4 duration);
static Boolean scrolleffect_step(const OXTRectangle &drect, OXTStackSurface *p_target, OXTGImageRef p_start, OXTGImageRef p_end, Visual_effects dir, uint4 delta, uint4 duration);
static Boolean shrinkeffect_step(const OXTRectangle &drect, OXTStackSurface *p_target, OXTGImageRef p_start, OXTGImageRef p_end, Visual_effects dir, uint4 delta, uint4 duration);
static Boolean stretcheffect_step(const OXTRectangle &drect, OXTStackSurface *p_target, OXTGImageRef p_start, OXTGImageRef p_end, Visual_effects dir, uint4 delta, uint4 duration);
static Boolean venetianeffect_step(const OXTRectangle &drect, OXTStackSurface *p_target, OXTGImageRef p_start, OXTGImageRef p_end, Visual_effects dir, uint4 delta, uint4 duration);
static Boolean wipeeffect_step(const OXTRectangle &drect, OXTStackSurface *p_target, OXTGImageRef p_start, OXTGImageRef p_end, Visual_effects dir, uint4 delta, uint4 duration);
static Boolean zoomeffect_step(const OXTRectangle &drect, OXTStackSurface *p_target, OXTGImageRef p_start, OXTGImageRef p_end, Visual_effects dir, uint4 delta, uint4 duration);

extern bool OXTCoreImageEffectBegin(const char *p_name, OXTGImageRef p_source_a, OXTGImageRef p_source_b, const OXTRectangle& p_rect, OXTGFloat p_surface_height, OXTEffectArgument *p_arguments);
extern bool OXTCoreImageEffectStep(OXTStackSurface *p_target, float p_time);
extern void OXTCoreImageEffectEnd(void);

extern void OXTMacDisableScreenUpdates(void);
extern void OXTMacEnableScreenUpdates(void);

// OXT-Beyond: wipe, push, reveal and scroll move one way, left, right, up or
// down, and their steps below switch on it with an unreachable default. A
// script can still name one with no direction ("visual effect wipe", or "wipe"
// in a variable, as HyperCard stacks do) or with one that is not a side (open,
// in, top), and the parser lets it through. That reached the default, which a
// release build compiles as __builtin_unreachable: clang's code (macOS, iOS,
// Android, the web) jumped off and the engine crashed (the forum's report on
// 0.2.8-dp.1, 2026-11-19: wipe, reveal, push and scroll crash the IDE). GCC's
// (Linux) fell into a case instead: a direction before the sides in
// Visual_effects (none, close, open, in, out) played wipe, push and reveal
// down and scroll left, and one after them (bottom, center, top) played up.
// Those are the directions such an effect takes off Apple's systems, so Linux
// plays it as before and no build reaches the default.
//
// On Apple's systems (macOS and iOS) it goes left, as LiveCode 8 played it
// there (the forum's report on 0.2.8-dp.3, richmond62, 2026-11-28: "visual
// effect push" goes up and down, where LiveCode 8.2.0 on a Mac pushed it
// sideways). Every step's switch names left first, and the clang of Xcode
// then (LLVM 8 and earlier) made an unreachable default the case the most
// cases go to, the first of them on a tie (SelectionDAGBuilder::visitSwitch,
// "Replace an unreachable default with the most popular destination"): left.
// LLVM 9 dropped that and the range check with it, so LiveCode 9's Mac builds
// jumped off and crashed. Inferred from LLVM's code and the report, not from a
// LiveCode 8 build run here. LiveCode 8's wipe, push and reveal went only as
// far as the card is high and then jumped to the end, since the distance was
// taken before the switch; that is not kept: they go the card's whole width.
static Visual_effects effectside(Visual_effects p_direction, Visual_effects p_none)
{
	switch (p_direction)
	{
		case VE_LEFT:
		case VE_RIGHT:
		case VE_UP:
		case VE_DOWN:
			return p_direction;
			
#if defined(__APPLE__)
		default:
			(void) p_none;
			return VE_LEFT;
#else
		case VE_BOTTOM:
		case VE_CENTER:
		case VE_TOP:
			return VE_UP;
			
		default:
			return p_none;
#endif
	}
}

// OXT-Beyond: shrink goes to and stretch comes from top, center or bottom,
// and their steps below switch on it with an unreachable default too, which
// any other direction reached, none above all ("visual effect shrink"). That
// did not crash, but where the effect played was the compiler's choice:
// clang's code (macOS, iOS, Android, the web) played center, GCC's (Linux)
// bottom, and MSVC's (Windows), whose default does nothing, left the place
// unset. Center is now the place such an effect takes everywhere, as most
// builds played it (2026-11-20; Linux's bottom is the difference, listed in
// the release notes).
static Visual_effects effectplace(Visual_effects p_direction)
{
	switch (p_direction)
	{
		case VE_TOP:
		case VE_CENTER:
		case VE_BOTTOM:
			return p_direction;
			
		default:
			return VE_CENTER;
	}
}

////////////////////////////////////////////////////////////////////////////////

struct OXTStackEffectContext
{
	OXTGImageRef initial_image;
	OXTGImageRef final_image;
	
	OXTEffectList *effect;
	OXTRectangle effect_area;
	
	uint32_t delta;
	uint32_t duration;
};

bool OXTStackRenderInitial(OXTStackSurface *p_target, OXTRegionRef p_region, void *p_context)
{
	OXTStackEffectContext *context = static_cast<OXTStackEffectContext*>(p_context);
	
	p_target->Composite(OXTRectangleToOXTGRectangle(context->effect_area), context->initial_image, OXTGRectangleMake(0, 0, context->effect_area.width, context->effect_area.height), 1.0, kOXTGBlendModeCopy);
	
	return true;
}

bool OXTStackRenderEffect(OXTStackSurface *p_target, OXTRegionRef p_region, void *p_context)
{
	bool t_drawn = false;
	OXTStackEffectContext *context = static_cast<OXTStackEffectContext*>(p_context);
	
	// Render the effect into the dst image buffer.
	switch(context->effect->type)
	{
		case VE_BARN:
			t_drawn = barneffect_step(context->effect_area, p_target, context->initial_image, context->final_image, context->effect->direction, context->delta, context->duration);
			break;
			
		case VE_CHECKERBOARD:
			t_drawn = checkerboardeffect_step(context->effect_area, p_target, context->initial_image, context->final_image, context->effect->direction, context->delta, context->duration);
			break;
			
		case VE_DISSOLVE:
			t_drawn = dissolveeffect_step(context->effect_area, p_target, context->initial_image, context->final_image, context->effect->direction, context->delta, context->duration);
			break;
			
		case VE_IRIS:
			t_drawn = iriseffect_step(context->effect_area, p_target, context->initial_image, context->final_image, context->effect->direction, context->delta, context->duration);
			break;
			
		case VE_PUSH:
			t_drawn = pusheffect_step(context->effect_area, p_target, context->initial_image, context->final_image, context->effect->direction, context->delta, context->duration);
			break;
			
		case VE_REVEAL:
			t_drawn = revealeffect_step(context->effect_area, p_target, context->initial_image, context->final_image, context->effect->direction, context->delta, context->duration);
			break;
			
		case VE_SCROLL:
			t_drawn = scrolleffect_step(context->effect_area, p_target, context->initial_image, context->final_image, context->effect->direction, context->delta, context->duration);
			break;
			
		case VE_SHRINK:
			t_drawn = shrinkeffect_step(context->effect_area, p_target, context->initial_image, context->final_image, context->effect->direction, context->delta, context->duration);
			break;
			
		case VE_STRETCH:
			t_drawn = stretcheffect_step(context->effect_area, p_target, context->initial_image, context->final_image, context->effect->direction, context->delta, context->duration);
			break;
			
		case VE_VENETIAN:
			t_drawn = venetianeffect_step(context->effect_area, p_target, context->initial_image, context->final_image, context->effect->direction, context->delta, context->duration);
			break;
			
		case VE_WIPE:
			t_drawn = wipeeffect_step(context->effect_area, p_target, context->initial_image, context->final_image, context->effect->direction, context->delta, context->duration);
			break;
			
		case VE_ZOOM:
			t_drawn = zoomeffect_step(context->effect_area, p_target, context->initial_image, context->final_image, context->effect->direction, context->delta, context->duration);
			break;
			
#ifdef _MAC_DESKTOP
		case VE_CIEFFECT:
			t_drawn = OXTCoreImageEffectStep(p_target, (float)context->delta / context->duration);
			break;
#endif
			
		default:
			break;
	}
	
	return t_drawn;
}

//////////

void OXTStack::effectrect(const OXTRectangle& p_area, Boolean& r_abort)
{
	// Get the list of effects.
	OXTEffectList *t_effects = OXTEffectsTake();

	// If the window isn't opened or hasn't been attached (plugin) or if we have no
	// snapshot to use, this is a no-op.
	if (!opened || !haswindow() || m_snapshot == nil)
	{
		while(t_effects != NULL)
		{
			OXTEffectList *t_effect;
			t_effect = t_effects;
			t_effects = t_effects -> next;
			delete t_effect;
		}
		return;
	}

	// Mark the stack as being in an effect.
	state |= CS_EFFECT;

	// Lock messages while the effect is happening.
	OXTMessagesLocked t_locked;

	// Calculate the area of interest.
	OXTRectangle t_effect_area;
	t_effect_area = curcard -> getrect();
	t_effect_area . y = getscroll();
	t_effect_area . height -= t_effect_area . y;
	t_effect_area = OXTU_intersect_rect(t_effect_area, p_area);
	
	// IM-2013-08-21: [[ ResIndependence ]] Scale effect area to device coords
	// Align snapshot rect to device pixels
	// IM-2013-09-30: [[ FullscreenMode ]] Use stack transform to get device coords
	OXTGAffineTransform t_transform;
	t_transform = getdevicetransform();
	
    // MW-2013-10-29: [[ Bug 11330 ]] Make sure the effect area is cropped to the visible
    //   area.
    t_effect_area = OXTRectangleGetTransformedBounds(t_effect_area, getviewtransform());
    t_effect_area = OXTU_intersect_rect(t_effect_area, OXTU_make_rect(0, 0, view_getrect() . width, view_getrect() . height));
	
	// IM-2014-01-24: [[ HiDPI ]] scale effect region to backing surface coords
	OXTGFloat t_scale;
	t_scale = view_getbackingscale();
	
    OXTRectangle t_device_rect, t_user_rect;
	t_device_rect = OXTRectangleGetScaledBounds(t_effect_area, t_scale);
	t_user_rect = OXTRectangleGetTransformedBounds(t_device_rect, OXTGAffineTransformInvert(t_transform));
	
#ifdef _MAC_DESKTOP
	// IM-2013-08-29: [[ RefactorGraphics ]] get device height for CoreImage effects
	// IM-2013-09-30: [[ FullscreenMode ]] Use view rect to get device height
	uint32_t t_device_height;
	t_device_height = floor(view_getrect().height * t_scale);
#endif /* _MAC_DESKTOP */
	
	// Make a region of the effect area
	// IM-2013-08-29: [[ ResIndependence ]] scale effect region to device coords
	OXTRegionRef t_effect_region;
	t_effect_region = nil;
	/* UNCHECKED */ OXTRegionCreate(t_effect_region);
	/* UNCHECKED */ OXTRegionSetRect(t_effect_region, t_effect_area);
	
	// Lock the screen to prevent any updates occuring until we want them.
	OXTRedrawLockScreen();

	// By default, we have not aborted.
	r_abort = False;
	
	OXTGImageRef t_initial_image;
	t_initial_image = OXTGImageRetain(m_snapshot);
	
	while(t_effects != nil)
	{
		uint32_t t_duration;
		t_duration = OXTU_max(1, OXTInterfaceRateSettings() . effect_rate / (t_effects -> speed - VE_VERY));
		if (t_effects -> type == VE_DISSOLVE)
			t_duration *= 2;
		
		uint32_t t_delta;
		t_delta = 0;
		
		// Create surface at effect_area size.
		// Render into surface based on t_effects -> image
		OXTGImageRef t_final_image = nil;
		
		// If this isn't a plain effect, then we must fetch first and last images.
		if (t_effects -> type != VE_PLAIN)
		{
			// Render the final image.
			OXTGContextRef t_context = nil;
			
			// IM-2014-05-20: [[ GraphicsPerformance ]] Create opaque context for snapshot
			/* UNCHECKED */ OXTGContextCreate(t_device_rect.width, t_device_rect.height, false, t_context);
			
			OXTGContextTranslateCTM(t_context, -t_device_rect.x, -t_device_rect.y);
			
			// IM-2013-10-03: [[ FullscreenMode ]] Apply device transform to context
			OXTGContextConcatCTM(t_context, t_transform);
			
			// Configure the context.
			OXTGContextClipToRect(t_context, OXTRectangleToOXTGRectangle(t_user_rect));
			
			// Render an appropriate image
			switch(t_effects -> image)
			{
				case VE_INVERSE:
					{
						OXTContext *t_old_context = nil;
						/* UNCHECKED */ t_old_context = new (nothrow) OXTGraphicsContext(t_context);
						curcard->draw(t_old_context, t_user_rect, false);
						delete t_old_context;
						
						OXTGContextSetFillRGBAColor(t_context, 1.0, 1.0, 1.0, 1.0);
						OXTGContextSetBlendMode(t_context, kOXTGBlendModeDifference);
						OXTGContextAddRectangle(t_context, OXTRectangleToOXTGRectangle(t_user_rect));
						OXTGContextFill(t_context);
					}
					break;
					
				case VE_BLACK:
					OXTGContextSetFillRGBAColor(t_context, 0.0, 0.0, 0.0, 1.0);
					OXTGContextAddRectangle(t_context, OXTRectangleToOXTGRectangle(t_user_rect));
					OXTGContextFill(t_context);
					break;
					
				case VE_WHITE:
					OXTGContextSetFillRGBAColor(t_context, 1.0, 1.0, 1.0, 1.0);
					OXTGContextAddRectangle(t_context, OXTRectangleToOXTGRectangle(t_user_rect));
					OXTGContextFill(t_context);
					break;
					
				case VE_GRAY:
					OXTGContextSetFillRGBAColor(t_context, 0.5, 0.5, 0.5, 1.0);
					OXTGContextAddRectangle(t_context, OXTRectangleToOXTGRectangle(t_user_rect));
					OXTGContextFill(t_context);
					break;
					
				default:
				{
					OXTContext *t_old_context = nil;
					/* UNCHECKED */ t_old_context = new (nothrow) OXTGraphicsContext(t_context);
					curcard->draw(t_old_context, t_user_rect, false);
					delete t_old_context;
				}
			}
			
			/* UNCHECKED */ OXTGContextCopyImage(t_context, t_final_image);
			OXTGContextRelease(t_context);
		}
		
		OXTStackEffectContext t_context;
		t_context.delta = t_delta;
		t_context.duration = t_duration;
		t_context.effect = t_effects;
		t_context.effect_area = t_device_rect;
		t_context.initial_image = t_initial_image;
		t_context.final_image = t_final_image;
		
		// MW-2011-10-20: [[ Bug 9824 ]] Make sure dst point is correct.
		// Initialize the destination with the start image.
		m_window->DrawWith(t_effect_region, OXTStackRenderInitial, &t_context);
		
		// If there is a sound, then start playing it.
		if (t_effects -> sound != NULL)
		{
			OXTAudioClip *acptr;
            OXTNewAutoNameRef t_sound;
            /* UNCHECKED */ OXTNameCreate(t_effects->sound, &t_sound);
			if ((acptr = (OXTAudioClip *)getobjname(CT_AUDIO_CLIP, *t_sound)) == NULL)
			{
				IO_handle stream;
				if ((stream = OXTS_open(t_effects->sound, kOXTOpenFileModeRead, True, False, 0)) != NULL)
				{
					acptr = new (nothrow) OXTAudioClip;
					acptr->setdisposable();
					if (!acptr->import(t_effects->sound, stream))
					{
						delete acptr;
						acptr = NULL;
					}
					OXTS_close(stream);
				}
			}
			
			if (acptr != NULL)
			{
				OXTU_play_stop();
				OXTAudioClip::setplaying(acptr);
				// (Once, whatever the last `play` command did)
				acptr->setlooping(False);
				OXTU_play();
				if (OXTAudioClip::getplaying() != nil)
					OXTscreen->addtimer(OXTAudioClip::getplaying(), OXTM_internal, PLAY_RATE);
			}
			
			if (OXTscreen->wait((real8)OXTInterfaceRateSettings() . sync_rate / 1000.0, False, True))
			{
				r_abort = True;
				break;
			}
		}
		
		// Initialize CoreImage if needed.
		if (t_effects -> type != VE_PLAIN)
		{
            OXTAutoMallocPointer<char> t_name;
            /* UNCHECKED */ OXTStringConvertToCString(t_effects -> name, &t_name);
#ifdef _MAC_DESKTOP
			// IM-2013-08-29: [[ ResIndependence ]] use scaled effect rect for CI effects
			if (t_effects -> type == VE_UNDEFINED && OXTCoreImageEffectBegin(*t_name, t_initial_image, t_final_image, t_device_rect, t_device_height, t_effects -> arguments))
				t_effects -> type = VE_CIEFFECT;
#endif
		}
		
		// Run effect
		// Now perform the effect loop, but only if there is something to do.
		if (t_effects -> type != VE_PLAIN || m_window->GetBlendLevel() != blendlevel)
		{
			// Calculate timing parameters.
			double t_start_time;
			t_start_time = 0.0;
			
			for(;;)
			{
				t_context.delta = t_delta;
				
				m_window->DrawWith(t_effect_region, OXTStackRenderEffect, &t_context);
				
                OXTscreen -> sync(getw());
				
				// Update the window's blendlevel (if needed)
				if (m_window->GetBlendLevel() != blendlevel)
				{
					float t_fraction = float(t_delta) / t_duration;
					uint1 t_from = m_window->GetBlendLevel();
					m_window->SetOpacity(uint1((t_from * 255 + (float(blendlevel) - t_from) * 255 * t_fraction) / 100));
				}
				
				// If the start time is zero, then start counting from here.
				if (t_start_time == 0.0)
					t_start_time = OXTS_time();
				
				// If we've reached the end of the transition, we are done.
				if (t_delta == t_duration)
				{
#ifdef _ANDROID_MOBILE
					// MW-2011-12-12: [[ Bug 9907 ]] Make sure we let the screen sync at this point
					OXTscreen -> wait(0.01, False, False);
#endif
					break;
				}
				
				// Get the time now.
				double t_now;
				t_now = OXTS_time();
				
				// Compute the new delta value.
				uint32_t t_new_delta;
				t_new_delta = (uint32_t)ceil((t_now - t_start_time) * 1000.0);
				
				// If the new value is same as the old, then advance one step.
				if (t_new_delta == t_delta)
					t_delta = t_new_delta + 1;
				else
					t_delta = t_new_delta;
				
				// If the new delta is beyond the end point, set it to the end.
				if (t_delta > t_duration)
					t_delta = t_duration;
				
				// Wait until the next boundary, making sure we break for no reason
				// other than abort.
				if (OXTscreen -> wait((t_start_time + (t_delta / 1000.0)) - t_now, False, False))
					r_abort = True;
				
				// If we aborted, we render the final step and are thus done.
				if (r_abort)
					t_delta = t_duration;
			}
		}		
#ifdef _MAC_DESKTOP
		if (t_effects -> type == VE_CIEFFECT)
			OXTCoreImageEffectEnd();
#endif
		
		// Free initial surface.
		OXTGImageRelease(t_initial_image);
		
		// initial surface becomes final surface.
		t_initial_image = t_final_image;
		t_final_image = nil;
		
		// Move to the next effect.
		OXTEffectList *t_current_effect;
		t_current_effect = t_effects;
		t_effects = t_effects -> next;
		delete t_current_effect;
	}

	// Make sure the pixmaps are freed and any dangling effects
	// are cleaned up.
	if (t_effects != NULL)
	{
		/* OVERHAUL - REVISIT: error cleanup needs revised */
		OXTGImageRelease(t_initial_image);
//		OXTGSurfaceRelease(t_final_image);

		while(t_effects != NULL)
		{
			OXTEffectList *t_current_effect;
			t_current_effect = t_effects;
			t_effects = t_effects -> next;
			delete t_current_effect;
		}
	}

	OXTRegionDestroy(t_effect_region);
	
	OXTGImageRelease(m_snapshot);
	m_snapshot = nil;
	
	m_snapshot = t_initial_image;
	
	// Unlock the screen.
	OXTRedrawUnlockScreen();
	
	// Turn off effect mode.
	state &= ~CS_EFFECT;
	
	// The stack's blendlevel is now the new one.
	m_window->SetBlendLevel(blendlevel);
	
	// Finally, mark the affected area of the stack for a redraw.
	dirtyrect(p_area);
}


Boolean barneffect_step(const OXTRectangle &drect, OXTStackSurface *p_target, OXTGImageRef p_start, OXTGImageRef p_end, Visual_effects dir, uint4 delta, uint4 duration)
{
	uint32_t width, x;
	OXTGImageRef t_top, t_bottom;
	OXTGRectangle t_top_src, t_bottom_src;
	
	if (dir == VE_CLOSE)
	{
		width = (drect.width) * (duration - delta) / duration;
		x = (drect.width / 2) * delta / duration;
		
		t_top = p_start;
		t_bottom = p_end;

	}
	else
	{
		width = (drect.width) * delta / duration;
		x = (drect.width / 2) * (duration - delta) / duration;
		
		t_top = p_end;
		t_bottom = p_start;
	}
	
	t_bottom_src = OXTGRectangleMake(0, 0, drect.width, drect.height);
	t_top_src = OXTGRectangleMake(x, 0, width, drect.height);
	
	p_target->Composite(OXTGRectangleTranslate(t_bottom_src, drect.x, drect.y), t_bottom, t_bottom_src, 1.0, kOXTGBlendModeCopy);
	p_target->Composite(OXTGRectangleTranslate(t_top_src, drect.x, drect.y), t_top, t_top_src, 1.0, kOXTGBlendModeCopy);

	return True;
}

Boolean checkerboardeffect_step(const OXTRectangle &drect, OXTStackSurface *p_target, OXTGImageRef p_start, OXTGImageRef p_end, Visual_effects dir, uint4 delta, uint4 duration)
{
	int2 newy = (Checkersize << 1) * delta / duration;

	OXTGRectangle t_src_rect, t_dst_rect;
	
	t_src_rect = OXTGRectangleMake(0, 0, drect.width, drect.height);
	t_dst_rect = OXTGRectangleTranslate(t_src_rect, drect.x, drect.y);
	
	p_target->Composite(t_dst_rect, p_start, t_src_rect, 1.0, kOXTGBlendModeCopy);
	
	bool t_odd = false;
	for (uint32_t x = 0; x < drect.width; x += Checkersize)
	{
		for (int32_t y = (t_odd ? -Checkersize : 0); y < drect.height; y += Checkersize * 2)
		{
			t_src_rect = OXTGRectangleMake(x, y, Checkersize, newy);
			t_dst_rect = OXTGRectangleTranslate(t_src_rect, drect.x, drect.y);
			p_target->Composite(t_dst_rect, p_end, t_src_rect, 1.0, kOXTGBlendModeCopy);
		}
		t_odd = !t_odd;
	}
	
	return True;
}

Boolean dissolveeffect_step(const OXTRectangle &drect, OXTStackSurface *p_target, OXTGImageRef p_start, OXTGImageRef p_end, Visual_effects dir, uint4 delta, uint4 duration)
{
	OXTGFloat t_alpha;
	t_alpha = (OXTGFloat)delta / (OXTGFloat)duration;
	
	OXTGRectangle t_src_rect, t_dst_rect;
	t_dst_rect = OXTRectangleToOXTGRectangle(drect);
	t_src_rect = OXTGRectangleMake(0.0, 0.0, t_dst_rect.size.width, t_dst_rect.size.height);
	
	p_target->Composite(t_dst_rect, p_start, t_src_rect, 1.0, kOXTGBlendModeSourceOver);
	p_target->Composite(t_dst_rect, p_end, t_src_rect, t_alpha, kOXTGBlendModeSourceOver);
	
	return True;
}

Boolean iriseffect_step(const OXTRectangle &drect, OXTStackSurface *p_target, OXTGImageRef p_start, OXTGImageRef p_end, Visual_effects dir, uint4 delta, uint4 duration)
{
	OXTGFloat t_position = (OXTGFloat) delta / (OXTGFloat) duration;
	uint32_t width, height, x, y;
	OXTGImageRef t_top, t_bottom;
	OXTGRectangle t_top_src, t_bottom_src;
	
	if (dir == VE_CLOSE)
	{
		width = drect.width * (1.0 - t_position);
		height = drect.height * (1.0 - t_position);
		x = (drect.width / 2) * t_position;
		y = (drect.height / 2) * t_position;
		
		t_top = p_start;
		t_bottom = p_end;
		
	}
	else
	{
		width = drect.width * t_position;
		height = drect.height * t_position;
		x = (drect.width / 2) * (1.0 - t_position);
		y = (drect.height / 2) * (1.0 - t_position);
		
		t_top = p_end;
		t_bottom = p_start;
	}
	
	t_bottom_src = OXTGRectangleMake(0, 0, drect.width, drect.height);
	t_top_src = OXTGRectangleMake(x, y, width, height);
	
	p_target->Composite(OXTGRectangleTranslate(t_bottom_src, drect.x, drect.y), t_bottom, t_bottom_src, 1.0, kOXTGBlendModeCopy);
	p_target->Composite(OXTGRectangleTranslate(t_top_src, drect.x, drect.y), t_top, t_top_src, 1.0, kOXTGBlendModeCopy);
	
	return True;
}

Boolean pusheffect_step(const OXTRectangle &drect, OXTStackSurface *p_target, OXTGImageRef p_start, OXTGImageRef p_end, Visual_effects dir, uint4 delta, uint4 duration)
{
	// OXT-Beyond: one of the four sides (see effectside)
	dir = effectside(dir, VE_DOWN);
	
	uint2 size;
	
	if (dir == VE_LEFT || dir == VE_RIGHT)
		size = drect.width * delta / duration;
	else
		size = drect.height * delta / duration;
	
	OXTGRectangle t_src_rect, t_dst_rect;
	t_src_rect = OXTGRectangleMake(0, 0, drect.width, drect.height);
	t_dst_rect = OXTRectangleToOXTGRectangle(drect);
	OXTGRectangle t_start_dst, t_end_dst;
	switch (dir)
	{
		case VE_LEFT:
			t_start_dst = OXTGRectangleTranslate(t_dst_rect, -(OXTGFloat)size, 0.0);
			t_end_dst = OXTGRectangleTranslate(t_start_dst, drect.width, 0.0);
			break;
			
		case VE_RIGHT:
			t_start_dst = OXTGRectangleTranslate(t_dst_rect, size, 0.0);
			t_end_dst = OXTGRectangleTranslate(t_start_dst, -(OXTGFloat)drect.width, 0.0);
			break;
			
		case VE_UP:
			t_start_dst = OXTGRectangleTranslate(t_dst_rect, 0.0, -(OXTGFloat)size);
			t_end_dst = OXTGRectangleTranslate(t_start_dst, 0.0, drect.height);
			break;
			
		case VE_DOWN:
			t_start_dst = OXTGRectangleTranslate(t_dst_rect, 0.0, size);
			t_end_dst = OXTGRectangleTranslate(t_start_dst, 0.0, -(OXTGFloat)drect.height);
			break;
			
		default:
			OXTUnreachable();
			break;
	}
	
	p_target->Composite(t_start_dst, p_start, t_src_rect, 1.0, kOXTGBlendModeCopy);
	p_target->Composite(t_end_dst, p_end, t_src_rect, 1.0, kOXTGBlendModeCopy);
	
	return True;
}

Boolean revealeffect_step(const OXTRectangle &drect, OXTStackSurface *p_target, OXTGImageRef p_start, OXTGImageRef p_end, Visual_effects dir, uint4 delta, uint4 duration)
{
	// OXT-Beyond: one of the four sides (see effectside)
	dir = effectside(dir, VE_DOWN);
	
	uint2 size;
	if (dir == VE_LEFT || dir == VE_RIGHT)
		size = drect.width * delta / duration;
	else
		size = drect.height * delta / duration;
	
	OXTGRectangle t_start_src, t_end_src, t_dst_rect;
	OXTGRectangle t_start_dst, t_end_dst;
	t_dst_rect = OXTRectangleToOXTGRectangle(drect);
	
	t_start_src = OXTGRectangleMake(0, 0, drect.width, drect.height);
	switch (dir)
	{
		case VE_LEFT:
			t_start_dst = OXTGRectangleTranslate(t_dst_rect, -(OXTGFloat)size, 0.0);
			t_end_src = OXTGRectangleMake(t_dst_rect.size.width - size, 0.0, size, t_dst_rect.size.height);
			break;
			
		case VE_RIGHT:
			t_start_dst = OXTGRectangleTranslate(t_dst_rect, size, 0.0);
			t_end_src = OXTGRectangleMake(0.0, 0.0, size, t_dst_rect.size.height);
			break;
			
		case VE_UP:
			t_start_dst = OXTGRectangleTranslate(t_dst_rect, 0.0, -(OXTGFloat)size);
			t_end_src = OXTGRectangleMake(0.0, t_dst_rect.size.height - size, t_dst_rect.size.width, size);
			break;
			
		case VE_DOWN:
			t_start_dst = OXTGRectangleTranslate(t_dst_rect, 0.0, size);
			t_end_src = OXTGRectangleMake(0.0, 0.0, t_dst_rect.size.width, size);
			break;
			
		default:
			OXTUnreachable();
			break;
	}
	
	t_end_dst = OXTGRectangleTranslate(t_end_src, t_dst_rect.origin.x, t_dst_rect.origin.y);
	p_target->Composite(t_start_dst, p_start, t_start_src, 1.0, kOXTGBlendModeCopy);
	p_target->Composite(t_end_dst, p_end, t_end_src, 1.0, kOXTGBlendModeCopy);
	
	return True;
}

Boolean scrolleffect_step(const OXTRectangle &drect, OXTStackSurface *p_target, OXTGImageRef p_start, OXTGImageRef p_end, Visual_effects dir, uint4 delta, uint4 duration)
{
	// OXT-Beyond: one of the four sides (see effectside)
	dir = effectside(dir, VE_LEFT);
	
	OXTGFloat t_position = (OXTGFloat)delta / (OXTGFloat)duration;
	
	OXTGRectangle t_end_src, t_end_dst;
	OXTGRectangle t_start_src, t_start_dst;
	t_start_dst = OXTRectangleToOXTGRectangle(drect);
	
	t_start_src = t_end_src = OXTGRectangleMake(0.0, 0.0, drect.width, drect.height);
	
	uint32_t width, height;
	
	switch (dir)
	{
		case VE_LEFT:
			width = drect.width * t_position;
			t_end_dst = OXTGRectangleTranslate(t_end_src, t_end_src.size.width - width, 0.0);
			break;
			
		case VE_RIGHT:
			width = drect.width * t_position;
			t_end_dst = OXTGRectangleTranslate(t_end_src, -t_end_src.size.width + width, 0.0);
			break;
			
		case VE_UP:
			height = drect.height * t_position;
			t_end_dst = OXTGRectangleTranslate(t_end_src, 0.0, t_end_src.size.height - height);
			break;
			
		case VE_DOWN:
			height = drect.height * t_position;
			t_end_dst = OXTGRectangleTranslate(t_end_src, 0.0, -t_end_src.size.height + height);
			break;
			
		default:
			OXTUnreachable();
			break;
	}
	
	t_end_dst.origin.x += drect.x;
	t_end_dst.origin.y += drect.y;
    
	p_target->Composite(t_start_dst, p_start, t_start_src, 1.0, kOXTGBlendModeCopy);
	p_target->Composite(t_end_dst, p_end, t_end_src, 1.0, kOXTGBlendModeCopy);
	
	return True;
}

Boolean shrinkeffect_step(const OXTRectangle &drect, OXTStackSurface *p_target, OXTGImageRef p_start, OXTGImageRef p_end, Visual_effects dir, uint4 delta, uint4 duration)
{
	uint2 height = drect.height - drect.height * delta / duration;
	
	uint32_t t_top, t_bottom;
	
	// OXT-Beyond: top, center or bottom (see effectplace)
	dir = effectplace(dir);
	
	switch (dir)
	{
		case VE_TOP:
			t_top = 0;
			break;
			
		case VE_CENTER:
			t_top = (drect.height - height) / 2;
			break;
			
		case VE_BOTTOM:
			t_top = drect.height - height;
			break;
			
		default:
			OXTUnreachable();
			break;
	}
	t_bottom = t_top + height;
	
	OXTGRectangle t_start_src, t_start_dst;
	t_start_src = OXTGRectangleMake(0.0, 0.0, drect.width, drect.height);
	t_start_dst = OXTGRectangleMake(drect.x, drect.y + t_top, drect.width, height);
	
	p_target->Composite(t_start_dst, p_start, t_start_src, 1.0, kOXTGBlendModeCopy);
	
	OXTGRectangle t_end_src, t_end_dst;
	if (t_top > 0)
	{
		t_end_src = OXTGRectangleMake(0, 0, drect.width, t_top);
		t_end_dst = OXTGRectangleTranslate(t_end_src, drect.x, drect.y);
		p_target->Composite(t_end_dst, p_end, t_end_src, 1.0, kOXTGBlendModeCopy);
	}
	
	if (t_bottom < drect.height)
	{
		t_end_src = OXTGRectangleMake(0, t_bottom, drect.width, drect.height - t_bottom);
		t_end_dst = OXTGRectangleTranslate(t_end_src, drect.x, drect.y);
		p_target->Composite(t_end_dst, p_end, t_end_src, 1.0, kOXTGBlendModeCopy);
	}
	
	return True;
}

Boolean stretcheffect_step(const OXTRectangle &drect, OXTStackSurface *p_target, OXTGImageRef p_start, OXTGImageRef p_end, Visual_effects dir, uint4 delta, uint4 duration)
{
	uint2 height = drect.height * delta / duration;
	
	uint32_t t_top;
	
	// OXT-Beyond: top, center or bottom (see effectplace)
	dir = effectplace(dir);
	
	switch (dir)
	{
		case VE_TOP:
			t_top = 0;
			break;
			
		case VE_CENTER:
			t_top = (drect.height - height) / 2;
			break;
			
		case VE_BOTTOM:
			t_top = drect.height - height;
			break;
			
		default:
			OXTUnreachable();
			break;
	}
	
	OXTGRectangle t_start_src, t_start_dst;
	OXTGRectangle t_end_src, t_end_dst;
	t_start_src = OXTGRectangleMake(0.0, 0.0, drect.width, drect.height);
	t_start_dst = OXTGRectangleTranslate(t_start_src, drect.x, drect.y);
	t_end_src = OXTGRectangleMake(0.0, 0.0, drect.width, drect.height);
	t_end_dst = OXTGRectangleMake(drect.x, drect.y + t_top, drect.width, height);
	
	p_target->Composite(t_start_dst, p_start, t_start_src, 1.0, kOXTGBlendModeCopy);
	p_target->Composite(t_end_dst, p_end, t_end_src, 1.0, kOXTGBlendModeCopy);
	
	return True;
}

Boolean venetianeffect_step(const OXTRectangle &drect, OXTStackSurface *p_target, OXTGImageRef p_start, OXTGImageRef p_end, Visual_effects dir, uint4 delta, uint4 duration)
{
	int2 newy = Venetiansize * delta / duration;
	
	OXTGRectangle t_src_rect, t_dst_rect;
	
	t_src_rect = OXTGRectangleMake(0, 0, drect.width, drect.height);
	t_dst_rect = OXTGRectangleTranslate(t_src_rect, drect.x, drect.y);
	
	p_target->Composite(t_dst_rect, p_start, t_src_rect, 1.0, kOXTGBlendModeCopy);
	
	uint2 height = newy;
	int2 y = 0;
	while (y <= drect.height)
	{
		OXTGRectangle t_end_src, t_end_dst;
		t_end_src = OXTGRectangleMake(0, y, drect.width, height);
		t_end_dst = OXTGRectangleTranslate(t_end_src, drect.x, drect.y);
		p_target->Composite(t_end_dst, p_end, t_end_src, 1.0, kOXTGBlendModeCopy);
		y += Venetiansize;
	}
	
	return True;
}

Boolean wipeeffect_step(const OXTRectangle &drect, OXTStackSurface *p_target, OXTGImageRef p_start, OXTGImageRef p_end, Visual_effects dir, uint4 delta, uint4 duration)
{
	// OXT-Beyond: one of the four sides (see effectside)
	dir = effectside(dir, VE_DOWN);
	
	int2 size;
	if (dir == VE_LEFT || dir == VE_RIGHT)
		size = drect.width * delta / duration;
	else
		size = drect.height * delta / duration;
	
	OXTGRectangle t_start_src, t_start_dst;
	OXTGRectangle t_end_src, t_end_dst;
	switch (dir)
	{
		case VE_LEFT:
			t_start_src = OXTGRectangleMake(0.0, 0.0, drect.width - size, drect.height);
			t_end_src = OXTGRectangleMake(drect.width - size, 0.0, size, drect.height);
			break;
			
		case VE_RIGHT:
			t_start_src = OXTGRectangleMake(size, 0.0, drect.width - size, drect.height);
			t_end_src = OXTGRectangleMake(0.0, 0.0, size, drect.height);
			break;
			
		case VE_UP:
			t_start_src = OXTGRectangleMake(0.0, 0.0, drect.width, drect.height - size);
			t_end_src = OXTGRectangleMake(0.0, drect.height - size, drect.width, size);
			break;
			
		case VE_DOWN:
			t_start_src = OXTGRectangleMake(0.0, size, drect.width, drect.height - size);
			t_end_src = OXTGRectangleMake(0.0, 0.0, drect.width, size);
			break;
			
		default:
			OXTUnreachable();
			break;
	}
	
	t_start_dst = OXTGRectangleTranslate(t_start_src, drect.x, drect.y);
	t_end_dst = OXTGRectangleTranslate(t_end_src, drect.x, drect.y);
	p_target->Composite(t_start_dst, p_start, t_start_src, 1.0, kOXTGBlendModeCopy);
	p_target->Composite(t_end_dst, p_end, t_end_src, 1.0, kOXTGBlendModeCopy);
	
	return True;
}

Boolean zoomeffect_step(const OXTRectangle &drect, OXTStackSurface *p_target, OXTGImageRef p_start, OXTGImageRef p_end, Visual_effects dir, uint32_t p_delta, uint32_t p_duration)
{
	OXTGFloat t_position = (OXTGFloat)p_delta / (OXTGFloat)p_duration;
	uint32_t t_width, t_height;
	
	OXTGImageRef t_top, t_bottom;
	if (dir == VE_OUT || dir == VE_OPEN)
	{
		t_bottom = p_start;
		t_top = p_end;
		
		t_width = drect.width * t_position;
		t_height = drect.height * t_position;
	}
	else
	{
		t_bottom = p_end;
		t_top = p_start;
		
		t_width = drect.width * (1.0 - t_position);
		t_height = drect.height * (1.0 - t_position);
	}
	
	OXTGRectangle t_src, t_dst, t_top_dst;
	t_src = OXTGRectangleMake(0.0, 0.0, drect.width, drect.height);
	t_dst = OXTGRectangleTranslate(t_src, drect.x, drect.y);
	t_top_dst = OXTGRectangleMake(drect.x + (drect.width - t_width) / 2, drect.y + (drect.height - t_height) / 2, t_width, t_height);
	
	p_target->Composite(t_dst, t_bottom, t_src, 1.0, kOXTGBlendModeCopy);
	p_target->Composite(t_top_dst, t_top, t_src, 1.0, kOXTGBlendModeCopy);
	
	return True;
}
