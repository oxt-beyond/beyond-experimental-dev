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

#include "stack.h"
#include "mblstack.h"
#include "region.h"
#include "uidc.h"
#include "graphics.h"
#include "graphics_util.h"

#include "globals.h"

#include "mblandroidutil.h"
#include "mblandroidthreads.h"
#include "mblandroidopengl.h"
#include "mblandroidwindow.h"

#include <android/bitmap.h>

// How a stack gets into the window of the app: into its bitmap (mblandroidwindow.h), or onto the
// view with OpenGL (mblandroidopengl.h). What else a window does with a stack is in mblstack.cpp

////////////////////////////////////////////////////////////////////////////////

// What draws a visual effect, while one is drawn (OXTMobileStackWindow::DrawWith)
static OXTStackUpdateCallback s_updatewindow_callback = nullptr;
static void *s_updatewindow_context = nullptr;

static inline const OXTAndroidBitmap& window_bitmap(void)
{
	return OXTAndroidWindowGetBitmap();
}

////////////////////////////////////////////////////////////////////////////////

// MM-2014-07-31: [[ ThreadedRendering ]] Updated to use the new stack surface API.
class OXTAndroidStackSurface: public OXTStackSurface
{
	OXTGRegionRef m_region;
	void *m_pixels;

public:
	OXTAndroidStackSurface(OXTGRegionRef p_region)
	{
		m_region = p_region;
		m_pixels = nil;
    }

	bool Lock(void)
	{
		if (window_bitmap().bitmap == nil)
			return false;

		if (m_pixels != nil)
			return false;

		if (AndroidBitmap_lockPixels((JNIEnv *)OXTAndroidGetScriptJavaEnv(), window_bitmap().bitmap, &m_pixels) < 0)
			return false;

		return true;
	}
	
	void Unlock(void)
	{
		if (m_pixels == nil)
			return;
		
		AndroidBitmap_unlockPixels((JNIEnv *)OXTAndroidGetScriptJavaEnv(), window_bitmap().bitmap);
		m_pixels = nil;
	}
    
    bool LockGraphics(OXTGIntegerRectangle p_area, OXTGContextRef &r_context, OXTGRaster &r_raster)
	{
		OXTGRaster t_raster;
		OXTGIntegerRectangle t_locked_area;
		if (LockPixels(p_area, t_raster, t_locked_area))
		{
            OXTGContextRef t_context;
            if (OXTGContextCreateWithRaster(t_raster, t_context))
			{
				// Set origin
                OXTGContextTranslateCTM(t_context, -t_locked_area . origin . x, -t_locked_area . origin . y);
                
				// Set clipping rect
                OXTGContextClipToRegion(t_context, m_region);
				OXTGContextClipToRect(t_context, OXTGIntegerRectangleToOXTGRectangle(t_locked_area));
				
				r_context = t_context;
                r_raster = t_raster;
				
				return true;
			}
			
			UnlockPixels(t_locked_area, t_raster, false);
		}
		
		return false;
	}

	void UnlockGraphics(OXTGIntegerRectangle p_area, OXTGContextRef p_context, OXTGRaster &p_raster)
	{
		if (p_context == nil)
			return;
		
		OXTGContextRelease(p_context);
		UnlockPixels(p_area, p_raster, false);
		
		// IM-2014-06-11: [[ Graphics Performance ]] Mark the locked region for redraw
		OXTAndroidViewRegionChanged(m_region);
	}
    
    bool LockPixels(OXTGIntegerRectangle p_area, OXTGRaster& r_raster, OXTGIntegerRectangle &r_locked_area)
    {
        OXTGIntegerRectangle t_actual_area;
        t_actual_area = OXTGIntegerRectangleIntersection(p_area, OXTGRegionGetBounds(m_region));
        
        if (OXTGIntegerRectangleIsEmpty(t_actual_area))
            return false;
        
        r_raster . width = t_actual_area . size . width ;
        r_raster . height = t_actual_area . size . height;
        r_raster . stride = window_bitmap().stride;
        r_raster . format = kOXTGRasterFormat_xRGB;
		r_raster.pixels = (uint8_t*)m_pixels + t_actual_area . origin . y * window_bitmap().stride + t_actual_area . origin . x * sizeof(uint32_t);

		r_locked_area = t_actual_area;

        return true;
    }

	void UnlockPixels(OXTGIntegerRectangle p_area, OXTGRaster& p_raster)
	{
		UnlockPixels(p_area, p_raster, true);
	}
	
	void UnlockPixels(OXTGIntegerRectangle p_area, OXTGRaster& p_raster, bool p_update)
	{
		if (p_raster . pixels == nil)
			return;
        
		if (p_update)
			OXTAndroidViewRectChanged(p_area);
	}

	bool LockTarget(OXTStackSurfaceTargetType p_type, void*& r_target)
	{
        return false;
	}

	void UnlockTarget(void)
	{
	}

    bool Composite(OXTGRectangle p_dst_rect, OXTGImageRef p_src, OXTGRectangle p_src_rect, OXTGFloat p_alpha, OXTGBlendMode p_blend)
	{
		bool t_success = true;
        
        OXTGIntegerRectangle t_bounds;
        OXTGContextRef t_context = nil;
        OXTGRaster t_raster;
		if (t_success)
        {
            t_bounds = OXTGRectangleGetBounds(p_dst_rect);
            t_success = LockGraphics(t_bounds, t_context, t_raster);
        }
		
		if (t_success)
		{
            OXTGContextSetBlendMode(t_context, p_blend);
			OXTGContextSetOpacity(t_context, p_alpha);

            // MM-2014-01-27: [[ UpdateImageFilters ]] Updated to use new libgraphics image filter types (was nearest).
			OXTGContextDrawRectOfImage(t_context, p_src, p_src_rect, p_dst_rect, kOXTGImageFilterNone);
		}
		
		UnlockGraphics(t_bounds, t_context, t_raster);
		
		return t_success;
	}
};

// MM-2014-07-31: [[ ThreadedRendering ]] Updated to use the new stack surface API.
class OXTOpenGLStackSurface: public OXTStackSurface
{
	void *m_buffer_pixels;
	uint32_t m_buffer_stride;
	
	bool m_locked;
	bool m_update;

public:
	OXTOpenGLStackSurface(void)
	{
		m_buffer_pixels = nil;
		m_locked = false;
		m_update = false;
	}

	bool Lock(void)
	{
		if (m_buffer_pixels != nil)
			return false;

		m_buffer_stride = window_bitmap().width * sizeof(uint32_t);
		if (!OXTMemoryAllocate(window_bitmap().height * m_buffer_stride, m_buffer_pixels))
			return false;

		return true;
	}

	void Unlock()
	{
		if (m_buffer_pixels == nil)
			return;
		
		if (m_update)
			FlushBits(m_buffer_pixels, m_buffer_stride);
		
		OXTMemoryDeallocate(m_buffer_pixels);
		m_buffer_pixels = nil;
	}
    
    bool LockGraphics(OXTGIntegerRectangle p_area, OXTGContextRef &r_context, OXTGRaster &r_raster)
	{
		OXTGRaster t_raster;
		OXTGIntegerRectangle t_locked_area;
		if (LockPixels(p_area, t_raster, t_locked_area))
		{
            OXTGContextRef t_context;
            if (OXTGContextCreateWithRaster(t_raster, t_context))
            {
                r_context = t_context;
                r_raster = t_raster;
				return true;
			}
			UnlockPixels(t_locked_area, t_raster, false);
		}
		return false;
	}
    
	void UnlockGraphics(OXTGIntegerRectangle p_area, OXTGContextRef p_context, OXTGRaster &p_raster)
	{
		if (p_context == nil)
			return;
		
		OXTGContextRelease(p_context);
		UnlockPixels(p_area, p_raster);
	}

    bool LockPixels(OXTGIntegerRectangle p_area, OXTGRaster &r_raster, OXTGIntegerRectangle &r_locked_area)
	{
		if (m_locked)
			return false;
        
		r_raster.width = window_bitmap().width;
		r_raster.height = window_bitmap().height;
		r_raster.stride = m_buffer_stride;
		r_raster.pixels = m_buffer_pixels;
		r_raster.format = kOXTGRasterFormat_xRGB;
        
		r_locked_area = p_area;

		m_locked = true;
        
		return true;
	}
    
	void UnlockPixels(OXTGIntegerRectangle p_area, OXTGRaster& p_raster)
	{
		UnlockPixels(p_area, p_raster, true);
	}

	void UnlockPixels(OXTGIntegerRectangle p_area, OXTGRaster& p_raster, bool p_update)
	{
		if (!m_locked)
			return;
		
		if (p_update)
			m_update = true;
		
		m_locked = false;
	}
    
	bool LockTarget(OXTStackSurfaceTargetType p_type, void*& r_context)
	{
		if (p_type != kOXTStackSurfaceTargetEAGLContext)
			return false;

		return true;
	}

	void UnlockTarget(void)
	{
	}
    
    bool Composite(OXTGRectangle p_dst_rect, OXTGImageRef p_src, OXTGRectangle p_src_rect, OXTGFloat p_alpha, OXTGBlendMode p_blend)
	{
		bool t_success = true;
        
        OXTGIntegerRectangle t_bounds;
        OXTGContextRef t_context = nil;
        OXTGRaster t_raster;
		if (t_success)
        {
            t_bounds = OXTGRectangleGetBounds(p_dst_rect);
            t_success = LockGraphics(t_bounds, t_context, t_raster);
        }
		
		if (t_success)
		{
            OXTGContextSetBlendMode(t_context, p_blend);
			OXTGContextSetOpacity(t_context, p_alpha);
            
            // MM-2014-01-27: [[ UpdateImageFilters ]] Updated to use new libgraphics image filter types (was nearest).
			OXTGContextDrawRectOfImage(t_context, p_src, p_src_rect, p_dst_rect, kOXTGImageFilterNone);
		}
		
		UnlockGraphics(t_bounds, t_context, t_raster);
		
		return t_success;
	}

protected:
	void FlushBits(void *p_bits, uint32_t p_stride)
	{
		OXTAssert(OXTPlatformGetOpenGLContext() != nil);
		GLuint t_texture;
		glGenTextures(1, &t_texture);
		glBindTexture(GL_TEXTURE_2D, t_texture);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        // MW-2011-10-07: iOS 5 doesn't like an inconsistency in input format between
        //   TexImage2D and TexSubImage2D.
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 256, 256, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);

		OXTGLContextSelectProgram(OXTPlatformGetOpenGLContext(), kOXTGLProgramTypeTexture);
		OXTGLContextSetWorldTransform(OXTPlatformGetOpenGLContext(), OXTGAffineTransformMakeIdentity());
		OXTGLContextSetTextureTransform(OXTPlatformGetOpenGLContext(), OXTGAffineTransformMakeIdentity());

		glDisable(GL_BLEND);

		OXTGLTextureVertex t_vertices[4];
		t_vertices[0].texture_position[0] = 0.0; t_vertices[0].texture_position[1] = 0.0;
		t_vertices[1].texture_position[0] = 1.0; t_vertices[1].texture_position[1] = 0.0;
		t_vertices[2].texture_position[0] = 0.0; t_vertices[2].texture_position[1] = 1.0;
		t_vertices[3].texture_position[0] = 1.0; t_vertices[3].texture_position[1] = 1.0;

		for(int32_t y = 0; y < (window_bitmap().height + 255) / 256; y++)
			for(int32_t x = 0; x < (window_bitmap().width + 255) / 256; x++)
			{
				int32_t t_tw, t_th;
				t_tw = OXTMin(256, window_bitmap().width - x * 256);
				t_th = OXTMin(256, window_bitmap().height - y * 256);

				// Fill the texture scanline by scanline
				for(int32_t s = 0; s < t_th; s++)
					glTexSubImage2D(GL_TEXTURE_2D, 0, 0, s, t_tw, 1, GL_RGBA, GL_UNSIGNED_BYTE, (uint8_t *)p_bits + (y * 256 + s) * p_stride + x * 256 * sizeof(uint32_t));

				int32_t t_px, t_py;
				t_px = x * 256;
				t_py = window_bitmap().height - y * 256 - 256;

				// Setup co-ords.
				t_vertices[0].position[0] = t_px; t_vertices[0].position[1] = t_py + 256;
				t_vertices[1].position[0] = t_px + 256; t_vertices[1].position[1] = t_py + 256;
				t_vertices[2].position[0] = t_px; t_vertices[2].position[1] = t_py;
				t_vertices[3].position[0] = t_px + 256; t_vertices[3].position[1] = t_py;

				glBufferData(GL_ARRAY_BUFFER, sizeof(OXTGLTextureVertex) * 4, t_vertices, GL_STREAM_DRAW);
				glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
			}

		glDeleteTextures(1, &t_texture);
	}
};

OXTRectangle OXTMobileStackWindow::GetRect(void) const
{
	return OXTscreen->screentologicalrect(OXTAndroidWindowGetBounds());
}

void OXTMobileStackWindow::DrawOnScreen(OXTRegionRef p_region)
{
	// Check if stack should be drawn before rendering
	if (m_stack.getextendedstate(ECS_DONTDRAW))
		return;

	// IM-2014-01-31: [[ HiDPI ]] If using a callback, render to the Android bitmap view
	if (s_updatewindow_callback != nil || !OXTAndroidOpenGLIsOn())
	{
		// MW-2011-10-01: [[ Bug 9772 ]] At the moment, dirtyrect() calls that
		//   occur prior to 'configure()' being called for the first time will
		//   result in an update region being too big. Thus we must restrict.

		OXTGRegionRef t_region;
		t_region = (OXTGRegionRef)p_region;
		
		OXTGRegionIntersectRect(t_region, OXTGIntegerRectangleMake(0, 0, window_bitmap().width, window_bitmap().height));

        OXTAndroidStackSurface t_surface(t_region);
        if (t_surface.Lock())
        {
            // IM-2014-01-31: [[ HiDPI ]] If a callback is given then use it to render to the surface
            if (s_updatewindow_callback != nil)
                s_updatewindow_callback(&t_surface, (OXTRegionRef)t_region, s_updatewindow_context);
            else
                m_stack.view_surface_redrawwindow(&t_surface, t_region);
            
            t_surface.Unlock();
        }
        
		// MW-2012-09-04: [[ Bug 10333 ]] Make sure we cause a screen flush.
		co_yield_to_android_and_wait(0.0, true);
	}
	else
	{
		OXTOpenGLStackSurface t_surface;

		glClear(GL_COLOR_BUFFER_BIT);

		glViewport(0, 0, window_bitmap().width, window_bitmap().height);
		// create transform from {0, 0, surface_width, surface_height} to GL normaized coords
		OXTGAffineTransform t_projection;
		t_projection = OXTGAffineTransformFromRectangles(OXTGRectangleMake(0, 0, window_bitmap().width, window_bitmap().height), OXTGRectangleMake(-1,-1,2,2));
		OXTGLContextSetProjectionTransform(OXTPlatformGetOpenGLContext(), t_projection);
		OXTGLContextSetWorldTransform(OXTPlatformGetOpenGLContext(), OXTGAffineTransformMakeIdentity());
		OXTGLContextSetTextureTransform(OXTPlatformGetOpenGLContext(), OXTGAffineTransformMakeIdentity());

		glDisable(GL_DEPTH_TEST);

		OXTGRegionRef t_dirty_rgn;
		OXTGRegionCreate(t_dirty_rgn);
		OXTGRegionSetRect(t_dirty_rgn, OXTGIntegerRectangleMake(0, 0, window_bitmap().width, window_bitmap().height));
		
		if (t_surface.Lock())
		{
			m_stack.view_surface_redrawwindow(&t_surface, t_dirty_rgn);
			t_surface.Unlock();
		}
		
		OXTAndroidOpenGLSwap();
		OXTGRegionDestroy(t_dirty_rgn);

		// If the OpenGL view is not visible, then hide the bitmap view
		// to reveal it.
		if (!OXTAndroidOpenGLIsVisible())
		{
			OXTAndroidOpenGLSetVisible(true);

			// MW-2011-12-12: [[ Bug 9908 ]] Make sure both front and back buffers hold the same image
			//   to prevent a flicker back to an old frame when making the opengl layer visible.
			m_stack.dirtyall();

            // MW-2015-05-06: [[ Bug 15232 ]] Prevent black flash when enabling setting acceleratedRendering to true
			OXTAndroidEngineRemoteCall("hideBitmapViewInTime", "v", nil);
		}
	}

}

void OXTMobileStackWindow::DrawWith(OXTRegionRef p_region, OXTStackUpdateCallback p_callback, void *p_context)
{
	s_updatewindow_callback = p_callback;
	s_updatewindow_context = p_context;

	Draw(p_region);

	s_updatewindow_callback = nil;
	s_updatewindow_context = nil;

	// If we are in OpenGL mode, then show the bitmap view.
	if (OXTAndroidOpenGLIsOn())
	{
		OXTAndroidOpenGLSetVisible(false);
		OXTAndroidEngineRemoteCall("showBitmapView", "v", nil);
	}
}

// MW-2012-12-09: [[ Bug 9901 ]] In OpenGL mode, we use the Android bitmap view for
//   effects, however this will be out of sync for partial screen effects. Thus, this
//   makes sure it contains the current contents of the screen.
void OXTMobileStackWindow::PrepareForEffect(const OXTRectangle& p_rect)
{
	// If we are not in OpenGL mode, then there's nothing to sync.
	if (!OXTAndroidOpenGLIsOn() || !OXTAndroidOpenGLIsVisible())
		return;

	// IM-2013-10-03: [[ FullscreenMode ]] get region in device coords for comparison
	OXTRectangle t_device_rect;
	t_device_rect = OXTRectangleGetTransformedBounds(p_rect, m_stack.getdevicetransform());
	
	// If we are doing a full screen effect, we don't need to ensure the rest
	// of the bitmap is in sync.
	if (t_device_rect . width == window_bitmap().width && t_device_rect . height == window_bitmap().height)
		return;

	OXTGIntegerRectangle t_rect;
	t_rect = OXTGIntegerRectangleMake(0, 0, window_bitmap().width, window_bitmap().height);
	
	OXTGRegionRef t_actual_region;
	OXTGRegionCreate(t_actual_region);
	OXTGRegionSetRect(t_actual_region, t_rect);

	OXTAndroidStackSurface t_surface(t_actual_region);

	if (t_surface . Lock())
	{
		OXTGRaster t_raster;
		OXTGIntegerRectangle t_locked_area;
		// Lock the whole surface of the bitmap.
		if (t_surface . LockPixels(t_rect, t_raster, t_locked_area))
		{
			// We need the contents of the last presented framebuffer. To ensure
			// we get that, force an (OpenGL) update before reading the pixels.
			DrawOnScreen((OXTRegionRef)t_actual_region);

			// Fetch the contents of the framebuffer.
			glReadPixels(0, 0, window_bitmap().width, window_bitmap().height, GL_RGBA, GL_UNSIGNED_BYTE, t_raster . pixels);

			// glReadPixels gives us the bitmap the wrong way up, so swap it round.
			void *t_scanline;
			/* UNCHECKED */ t_scanline = malloc(t_raster . stride);
			for(int y = 0; y < window_bitmap().height / 2; y++)
			{
				memcpy(t_scanline, (char *)t_raster . pixels + y * t_raster . stride, t_raster . stride);
				memcpy((char *)t_raster . pixels + y * t_raster . stride, (char *)t_raster . pixels + (window_bitmap().height - y - 1) * t_raster . stride, t_raster . stride);
				memcpy((char *)t_raster . pixels + (window_bitmap().height - y - 1) * t_raster . stride, t_scanline, t_raster . stride);
			}
			free(t_scanline);
		}
		t_surface . Unlock();
	}

	OXTGRegionDestroy(t_actual_region);
}
