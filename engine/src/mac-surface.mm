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

#include <Cocoa/Cocoa.h>

#include "globdefs.h"
#include "region.h"
#include "graphics.h"
#include "graphics_util.h"

#include "platform.h"
#include "platform-internal.h"

#include "mac-internal.h"

#include <objc/objc-runtime.h>

////////////////////////////////////////////////////////////////////////////////


// COCOA-TODO: Clean up external linkage for surface.
extern OXTRectangle OXTU_intersect_rect(const OXTRectangle&, const OXTRectangle&);
extern bool OXTGRasterToCGImage(const OXTGRaster &p_raster, const OXTGIntegerRectangle &p_src_rect, CGColorSpaceRef p_colorspace, bool p_copy, bool p_invert, CGImageRef &r_image);
extern bool OXTGImageToCGImage(OXTGImageRef p_src, const OXTGIntegerRectangle &p_src_rect, bool p_invert, CGImageRef &r_image);
extern OXTGFloat OXTResGetDeviceScale(void);

////////////////////////////////////////////////////////////////////////////////

// IM-2014-10-03: [[ Bug 13432 ]] Add src_rect, alpha & blend mode parameters to OXTMacRenderRasterToCG().
static void OXTMacRenderRasterToCG(CGContextRef p_target, CGRect p_dst_rect, const OXTGRaster &p_src, OXTGRectangle p_src_rect, OXTGFloat p_alpha, OXTGBlendMode p_blend);
static void OXTMacRenderImageToCG(CGContextRef p_target, CGRect p_dst_rect, OXTGImageRef &p_src, OXTGRectangle p_src_rect, OXTGFloat p_alpha, OXTGBlendMode p_blend);

static void OXTMacClipCGContextToRegion(CGContextRef p_context, OXTGRegionRef p_region, uint32_t p_surface_height);

////////////////////////////////////////////////////////////////////////////////

CGRect OXTGIntegerRectangleToCGRect(const OXTGIntegerRectangle &p_rect)
{
	return CGRectMake(p_rect.origin.x, p_rect.origin.y, p_rect.size.width, p_rect.size.height);
}

CGRect OXTMacFlipCGRect(const CGRect &p_rect, uint32_t p_surface_height)
{
	return CGRectMake(p_rect.origin.x, p_surface_height - (p_rect.origin.y + p_rect.size.height), p_rect.size.width, p_rect.size.height);
}

////////////////////////////////////////////////////////////////////////////////

OXTMacPlatformSurface::OXTMacPlatformSurface(OXTMacPlatformWindow *p_window, CGContextRef p_cg_context, OXTGRegionRef p_update_rgn)
{
	// Retain the window to ensure it doesn't vanish whilst the surface is alive.
	m_window = p_window;
	m_window -> Retain();
	
	// IM-2015-02-23: [[ WidgetPopup ]] Find out if this surface is for an opaque window
	OXTPlatformGetWindowProperty(p_window, kOXTPlatformWindowPropertyIsOpaque, kOXTPlatformPropertyTypeBool, &m_opaque);
	
	// Borrow the CGContext and OXTRegion for now.
	m_cg_context = p_cg_context;
	m_cg_context_first_lock = true;
	
	m_update_rgn = p_update_rgn;
    
    m_raster . pixels = nil;
    
	// Setup everything so that its ready for use.
	Lock();
}

OXTMacPlatformSurface::~OXTMacPlatformSurface(void)
{
	// Teardown any setup.
	Unlock();
	
	m_window -> Release();
}

// MM-2014-07-31: [[ ThreadedRendering ]] Updated to use the new platform surface API.
bool OXTMacPlatformSurface::LockGraphics(OXTGIntegerRectangle p_region, OXTGContextRef& r_context, OXTGRaster &r_raster)
{
	OXTGRaster t_raster;
	OXTGIntegerRectangle t_locked_area;
	if (LockPixels(p_region, t_raster, t_locked_area))
	{
        OXTGContextRef t_gcontext;
		if (OXTGContextCreateWithRaster(t_raster, t_gcontext))
		{
            OXTGFloat t_scale;
            t_scale = GetBackingScaleFactor();
            
			// Scale by backing scale
			OXTGContextScaleCTM(t_gcontext, t_scale, t_scale);
			
			// Set origin
			OXTGContextTranslateCTM(t_gcontext, -t_locked_area . origin . x, -t_locked_area . origin . y);
			
			// Set clipping rect
            OXTGContextClipToRegion(t_gcontext, m_update_rgn);
            OXTGContextClipToRect(t_gcontext, OXTGIntegerRectangleToOXTGRectangle(p_region));
			
			r_context = t_gcontext;
            r_raster = t_raster;
			
			return true;
		}
		
		UnlockPixels(t_locked_area, t_raster);
	}
    return false;
}

// MM-2014-07-31: [[ ThreadedRendering ]] Updated to use the new platform surface API.
void OXTMacPlatformSurface::UnlockGraphics(OXTGIntegerRectangle p_region, OXTGContextRef p_context, OXTGRaster &p_raster)
{
	if (p_context == nil)
		return;
    
	OXTGContextRelease(p_context);
	UnlockPixels(p_region, p_raster);
}

// MM-2014-07-31: [[ ThreadedRendering ]] Updated to use the new platform surface API.
//  We create a single backing buffer for the entire surface (created the first time lock pixels is called)
//  and return a raster that points to the desired region of the backing buffer.
bool OXTMacPlatformSurface::LockPixels(OXTGIntegerRectangle p_region, OXTGRaster& r_raster, OXTGIntegerRectangle &r_locked_area)
{
    OXTGIntegerRectangle t_bounds;
    t_bounds = OXTGRegionGetBounds(m_update_rgn);
    
    OXTGFloat t_scale;
    t_scale = GetBackingScaleFactor();
    
    if (m_raster . pixels == nil)
    {
        void *t_bits;
        t_bits = malloc(t_bounds . size . height * t_scale * t_bounds . size . width * t_scale * sizeof(uint32_t));
        if (t_bits == nil)
            return false;
        
        m_raster . width = t_bounds . size . width * t_scale;
        m_raster . height = t_bounds . size . height * t_scale;
        m_raster . stride = m_raster . width * sizeof(uint32_t);
		// IM-2015-02-23: [[ WidgetPopup ]] Specify ARGB format for non-opaque surfaces
		m_raster . format = m_opaque ? kOXTGRasterFormat_xRGB : kOXTGRasterFormat_ARGB;
        m_raster . pixels = t_bits;
    }
    
	OXTGIntegerRectangle t_actual_area;
	t_actual_area = OXTGIntegerRectangleIntersection(p_region, t_bounds);
	
	if (OXTGIntegerRectangleIsEmpty(t_actual_area))
		return false;
	
    r_raster . width = t_actual_area . size . width * t_scale;
    r_raster . height = t_actual_area . size . height * t_scale;
    r_raster . stride = m_raster . stride;
    r_raster . format = m_raster . format;
    r_raster . pixels = (uint8_t*)m_raster . pixels + (int32_t)((t_actual_area . origin . y - t_bounds . origin.y) * t_scale * m_raster . stride + (t_actual_area . origin . x - t_bounds . origin . x) * t_scale * sizeof(uint32_t));
    
	r_locked_area = t_actual_area;
	
    return true;
}

// MM-2014-07-31: [[ ThreadedRendering ]] Updated to use the new platform surface API.
void OXTMacPlatformSurface::UnlockPixels(OXTGIntegerRectangle p_region, OXTGRaster& p_raster)
{
}

bool OXTMacPlatformSurface::LockSystemContext(void*& r_context)
{
	// IM-2014-10-03: [[ Bug 13432 ]] Make sure the window mask has been applied to the context.
	if (m_cg_context_first_lock)
	{
		m_cg_context_first_lock = false;
		ApplyMaskToCGContext();
	}
	
	// IM-2014-06-12: [[ Bug 12354 ]] Lock the surface context without scaling
	CGFloat t_scale;
	t_scale = 1.0 / GetBackingScaleFactor();
	
	CGContextSaveGState(m_cg_context);
	CGContextScaleCTM(m_cg_context, t_scale, t_scale);
	
	r_context = m_cg_context;
	return true;
}

void OXTMacPlatformSurface::UnlockSystemContext(void)
{
	CGContextRestoreGState(m_cg_context);
}

bool OXTMacPlatformSurface::Composite(OXTGRectangle p_dst_rect, OXTGImageRef p_src_image, OXTGRectangle p_src_rect, OXTGFloat p_opacity, OXTGBlendMode p_blend_mode)
{
	// IM-2013-08-21: [[ RefactorGraphics]] Rework to fix positioning of composited src image
	// compute transform from src rect to dst rect
	OXTGFloat t_sx, t_sy, t_dx, t_dy;
	t_sx = p_dst_rect.size.width / p_src_rect.size.width;
	t_sy = p_dst_rect.size.height / p_src_rect.size.height;
	
	t_dx = p_dst_rect.origin.x - (p_src_rect.origin.x * t_sx);
	t_dy = p_dst_rect.origin.y - (p_src_rect.origin.y * t_sy);
	
	// COCOA-TODO: Getting the height to flip round is dependent on a friend.
	int t_surface_height;
	// IM-2014-06-12: [[ Bug 12354 ]] Apply the backing scale to get the surface pixel height
	t_surface_height = m_window -> m_content . height * GetBackingScaleFactor();
	
	// apply transformation to rect (0, 0, image width, image height)
	OXTGRectangle t_dst_rect, t_src_rect;
	t_src_rect = OXTGRectangleMake(0, 0, OXTGImageGetWidth(p_src_image), OXTGImageGetHeight(p_src_image));
	t_dst_rect = OXTGRectangleMake(t_dx, t_dy, t_src_rect.size.width * t_sx, t_src_rect.size.height * t_sy);
    
	CGContext *t_context;
	t_context = nil;
	
	// IM-2014-06-12: [[ Bug 12354 ]] Use lock method to get the context for compositing
	if (!LockSystemContext((void*&)t_context))
		return false;
	
	// clip to dst rect
	OXTRectangle t_bounds;
	t_bounds = OXTGRectangleGetIntegerBounds(p_dst_rect);
	CGRect t_dst_clip;
	t_dst_clip = CGRectMake(t_bounds . x, t_surface_height - (t_bounds . y + t_bounds . height), t_bounds . width, t_bounds . height);
	CGContextClipToRect(t_context, t_dst_clip);
	
	// render image to transformed rect
	CGRect t_dst_cgrect;
	t_dst_cgrect = CGRectMake(t_dst_rect . origin . x, t_surface_height - (t_dst_rect . origin . y + t_dst_rect . size . height), t_dst_rect . size . width, t_dst_rect . size . height);
	OXTMacRenderImageToCG(t_context, t_dst_cgrect, p_src_image, t_src_rect, p_opacity, p_blend_mode);
	
	UnlockSystemContext();
	
	return true;
}

void OXTMacPlatformSurface::ApplyMaskToCGContext()
{
    CGImageRef t_mask;
	t_mask = nil;
	if (m_window -> m_mask != nil)
		t_mask = ((OXTMacPlatformWindowMask*)m_window -> m_mask) -> cg_mask;
    
	if (t_mask != nil)
	{
		// COCOA-TODO: Getting the height to flip round is dependent on a friend.
		int t_surface_height;
		t_surface_height = m_window -> m_content . height;
		
        OXTGIntegerRectangle t_rect;
        t_rect = OXTGRegionGetBounds(m_update_rgn);
        
		CGContextClearRect(m_cg_context, OXTMacFlipCGRect(OXTGIntegerRectangleToCGRect(t_rect), t_surface_height));
		
		OXTGFloat t_mask_height, t_mask_width;
		t_mask_width = CGImageGetWidth(t_mask);
		t_mask_height = CGImageGetHeight(t_mask);
		
		CGRect t_dst_rect;
		t_dst_rect . origin . x = 0;
		t_dst_rect . origin . y = t_surface_height - t_mask_height;
		t_dst_rect . size . width = t_mask_width;
		t_dst_rect . size . height = t_mask_height;
		CGContextClipToMask(m_cg_context, t_dst_rect, t_mask);
	}
}

void OXTMacPlatformSurface::Lock(void)
{
	CGContextSaveGState(m_cg_context);
}

void OXTMacPlatformSurface::Unlock(void)
{
    // MM-2014-07-31: [[ ThreadedRendering ]] Moved the drawing to the system context to unlock from unlock pixels.
    //  This way, we only blit to screen once, after all individual tiles have been rendered.
    if (m_raster . pixels != nil)
    {
        // COCOA-TODO: Getting the height to flip round is dependent on a friend.
        int t_surface_height;
        t_surface_height = m_window -> m_content . height;
        
        OXTGIntegerRectangle t_bounds;
        t_bounds = OXTGRegionGetBounds(m_update_rgn);
        
        CGRect t_dst_rect;
        t_dst_rect = OXTMacFlipCGRect(OXTGIntegerRectangleToCGRect(t_bounds), t_surface_height);
        
		if (m_window->m_mask != nil)
		{
			// IM-2014-10-22: [[ Bug 13746 ]] Apply the backing scale to the mask offset
			OXTGFloat t_scale;
			t_scale = GetBackingScaleFactor();
			
			// IM-2014-10-03: [[ Bug 13432 ]] Set the buffer alpha directly from the mask raster.
			OXTMacPlatformWindowMask *t_mask;
			t_mask = (OXTMacPlatformWindowMask*)m_window->m_mask;
			OXTGRasterApplyAlpha(m_raster, t_mask->mask, OXTGIntegerPointMake(-t_bounds.origin.x * t_scale, -t_bounds.origin.y * t_scale));
		}
			
        OXTMacClipCGContextToRegion(m_cg_context, m_update_rgn, t_surface_height);
        // IM-2014-10-03: [[ Bug 13432 ]] Render with copy blend mode to replace destination alpha with the source alpha.
        OXTMacRenderRasterToCG(m_cg_context, t_dst_rect, m_raster, OXTGRectangleMake(0, 0, m_raster.width, m_raster.height), 1.0, kOXTGBlendModeCopy);
        
        m_raster . pixels = nil;
    }

	CGContextRestoreGState(m_cg_context);
}

OXTGFloat OXTMacPlatformSurface::GetBackingScaleFactor(void)
{
	if ([m_window -> GetHandle() respondsToSelector: @selector(backingScaleFactor)])
    {
        return static_cast<OXTGFloat>([m_window -> GetHandle() backingScaleFactor]);
    }
	return 1.0f;
}

////////////////////////////////////////////////////////////////////////////////

static inline CGBlendMode OXTGBlendModeToCGBlendMode(OXTGBlendMode p_blend)
{
	// MM-2013-08-28: [[ RefactorGraphics ]] Tweak for 10.4 SDK support.
	switch (p_blend)
	{
		case kOXTGBlendModeClear:
			return kCGBlendModeClear;
		case kOXTGBlendModeCopy:
			return kCGBlendModeCopy;
		case kOXTGBlendModeSourceIn:
			return kCGBlendModeSourceIn;
		case kOXTGBlendModeSourceOut:
			return kCGBlendModeSourceOut;
		case kOXTGBlendModeSourceAtop:
			return kCGBlendModeSourceAtop;
		case kOXTGBlendModeDestinationOver:
			return kCGBlendModeDestinationOver;
		case kOXTGBlendModeDestinationIn:
			return kCGBlendModeDestinationIn;
		case kOXTGBlendModeDestinationOut:
			return kCGBlendModeDestinationOut;
		case kOXTGBlendModeDestinationAtop:
			return kCGBlendModeDestinationAtop;
		case kOXTGBlendModeXor:
			return kCGBlendModeXOR;
		case kOXTGBlendModePlusDarker:
			return kCGBlendModePlusDarker;
		case kOXTGBlendModePlusLighter:
			return kCGBlendModePlusLighter;
		case kOXTGBlendModeSourceOver:
			return kCGBlendModeNormal;
		case kOXTGBlendModeMultiply:
			return kCGBlendModeMultiply;
		case kOXTGBlendModeScreen:
			return kCGBlendModeScreen;
		case kOXTGBlendModeOverlay:
			return kCGBlendModeOverlay;
		case kOXTGBlendModeDarken:
			return kCGBlendModeDarken;
		case kOXTGBlendModeLighten:
			return kCGBlendModeLighten;
		case kOXTGBlendModeColorDodge:
			return kCGBlendModeColorDodge;
		case kOXTGBlendModeColorBurn:
			return kCGBlendModeColorBurn;
		case kOXTGBlendModeSoftLight:
			return kCGBlendModeSoftLight;
		case kOXTGBlendModeHardLight:
			return kCGBlendModeHardLight;
		case kOXTGBlendModeDifference:
			return kCGBlendModeDifference;
		case kOXTGBlendModeExclusion:
			return kCGBlendModeExclusion;
		case kOXTGBlendModeHue:
			return kCGBlendModeHue;
		case kOXTGBlendModeSaturation:
			return kCGBlendModeSaturation;
		case kOXTGBlendModeColor:
			return kCGBlendModeColor;
		case kOXTGBlendModeLuminosity:
			return kCGBlendModeLuminosity;
		default:
			OXTUnreachableReturn(kCGBlendModeNormal); // unknown blend mode
	}
	
}

static void OXTMacRenderCGImage(CGContextRef p_target, CGRect p_dst_rect, CGImageRef p_src, OXTGFloat p_alpha, OXTGBlendMode p_blend)
{
	CGContextSaveGState(p_target);
	
	CGContextClipToRect(p_target, p_dst_rect);
	CGContextSetAlpha(p_target, p_alpha);
	CGContextSetBlendMode(p_target, OXTGBlendModeToCGBlendMode(p_blend));
	CGContextDrawImage(p_target, p_dst_rect, p_src);
	
	CGContextRestoreGState(p_target);
}

static void OXTMacRenderImageToCG(CGContextRef p_target, CGRect p_dst_rect, OXTGImageRef &p_src, OXTGRectangle p_src_rect, OXTGFloat p_alpha, OXTGBlendMode p_blend)
{
	bool t_success = true;
	
	CGImageRef t_image = nil;
	
	t_success = OXTGImageToCGImage(p_src, OXTGRectangleGetBounds(p_src_rect), false, t_image);
	if (t_success)
	{
		OXTMacRenderCGImage(p_target, p_dst_rect, t_image, p_alpha, p_blend);
		CGImageRelease(t_image);
	}
}

static void OXTMacRenderRasterToCG(CGContextRef p_target, CGRect p_dst_rect, const OXTGRaster &p_src, OXTGRectangle p_src_rect, OXTGFloat p_alpha, OXTGBlendMode p_blend)
{
	CGColorSpaceRef t_colorspace;
	if (OXTMacPlatformGetImageColorSpace(t_colorspace))
	{
		CGImageRef t_image;
		t_image = nil;
		
		if (OXTGRasterToCGImage(p_src, OXTGRectangleGetBounds(p_src_rect), t_colorspace, false, false, t_image))
		{
			OXTMacRenderCGImage(p_target, p_dst_rect, t_image, p_alpha, p_blend);
			CGImageRelease(t_image);
		}
		
		CGColorSpaceRelease(t_colorspace);
	}
}

////////////////////////////////////////////////////////////////////////////////

struct OXTGRegionConvertToCGRectsState
{
	CGRect *rects;
	uint32_t count;
};

static bool OXTGRegionConvertToCGRectsCallback(void *p_state, const OXTGIntegerRectangle &p_rect)
{
	OXTGRegionConvertToCGRectsState *state;
	state = static_cast<OXTGRegionConvertToCGRectsState*>(p_state);
	
	if (!OXTMemoryResizeArray(state -> count + 1, state -> rects, state -> count))
		return false;
	
	state -> rects[state -> count - 1] = OXTGIntegerRectangleToCGRect(p_rect);
	
	return true;
}

bool OXTGRegionConvertToCGRects(OXTGRegionRef self, CGRect *&r_cgrects, uint32_t& r_cgrect_count)
{
	OXTGRegionConvertToCGRectsState t_state;
	t_state . rects = nil;
	t_state . count = 0;
	
	if (!OXTGRegionIterate(self, OXTGRegionConvertToCGRectsCallback, &t_state))
	{
		OXTMemoryDeleteArray(t_state . rects);
		return false;
	}
	
	r_cgrects = t_state . rects;
	r_cgrect_count = t_state . count;
	
	return true;
}

static void OXTMacClipCGContextToRegion(CGContextRef p_context, OXTGRegionRef p_region, uint32_t p_surface_height)
{
	CGRect *t_rects;
	t_rects = nil;
	
	uint32_t t_count;
	
	if (!OXTGRegionConvertToCGRects(p_region, t_rects, t_count))
		return;
	
	for (uint32_t i = 0; i < t_count; i++)
		t_rects[i] = OXTMacFlipCGRect(t_rects[i], p_surface_height);
	
	CGContextClipToRects(p_context, t_rects, t_count);
	OXTMemoryDeleteArray(t_rects);
}

////////////////////////////////////////////////////////////////////////////////

