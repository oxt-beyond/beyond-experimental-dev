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

#include "lnxprefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "globals.h"
#include "image.h"

#include "lnxdc.h"
#include "imagebitmap.h"

#include "graphics.h"

// Linux image conversion functions
bool OXTImageBitmapCreateWithGdkPixbuf(GdkPixbuf *p_image, OXTImageBitmap *&r_bitmap)
{
    OXTImageBitmap *t_bitmap;
    uindex_t t_width = gdk_pixbuf_get_width(p_image);
    uindex_t t_height = gdk_pixbuf_get_height(p_image);
    
    if (!OXTImageBitmapCreate(t_width, t_height, t_bitmap))
        return false;
    
    uint8_t *t_src_ptr = (uint8_t*)gdk_pixbuf_get_pixels(p_image);
    uint8_t *t_dst_ptr = (uint8_t*)t_bitmap->data;
    while (t_height--)
    {
        OXTMemoryCopy(t_dst_ptr, t_src_ptr, t_width * gdk_pixbuf_get_n_channels(p_image));
        t_src_ptr += gdk_pixbuf_get_rowstride(p_image);
        t_dst_ptr += t_bitmap->stride;
    }
    
    OXTImageBitmapSetAlphaValue(t_bitmap, 0xFF);
    r_bitmap = t_bitmap;
    return true;
}

bool OXTX11BitmapToX11Pixmap(OXTBitmap *p_bitmap, Pixmap &r_pixmap)
{
	bool t_success;
	t_success = true;
	
	Pixmap t_pixmap;
	t_pixmap = nil;
	
	if (t_success)
		t_success = nil != (t_pixmap = ((OXTScreenDC*)OXTscreen)->createpixmap(gdk_pixbuf_get_width(p_bitmap),
                                                                             gdk_pixbuf_get_height(p_bitmap),
                                                                             32, False));
		
	if (t_success)
	{
#ifdef _LINUX_GTK3
		cairo_t *t_cr = cairo_create(t_pixmap);
#else
		cairo_t *t_cr = gdk_cairo_create(t_pixmap);
#endif
		// (in place of what is there, and not over it)
		cairo_set_operator(t_cr, CAIRO_OPERATOR_SOURCE);
		t_success = OXTLinuxDrawPicture(t_cr, p_bitmap, 0, 0);
		cairo_destroy(t_cr);
	}

	if (t_success)
		r_pixmap = t_pixmap;
	else
		((OXTScreenDC*)OXTscreen)->freepixmap(t_pixmap);
	
	return t_success;
}

// IM-2014-04-15: [[ Bug 11603 ]] Convert pattern ref to GDK Pixmap with scale transform applied
bool OXTPatternToX11Pixmap(OXTPatternRef p_pattern, Pixmap &r_pixmap)
{
	bool t_success;
	
	uint32_t t_width, t_height;
	t_success = OXTPatternGetGeometry(p_pattern, t_width, t_height);
	
	
	OXTBitmap *t_bitmap;
	t_bitmap = nil;
	
	if (t_success)
		t_success = nil != (t_bitmap = ((OXTScreenDC*)OXTscreen)->createimage(32, t_width, t_height, true, 0));

	OXTGContextRef t_context;
	t_context = nil;
	
	if (t_success)
		t_success = OXTGContextCreateWithPixels(t_width, t_height, gdk_pixbuf_get_rowstride(t_bitmap), gdk_pixbuf_get_pixels(t_bitmap), false, t_context);
		
	OXTGImageRef t_image;
	t_image = nil;

	OXTGAffineTransform t_transform;
	
	// IM-2014-05-13: [[ HiResPatterns ]] Update pattern access to use lock function
	if (t_success)
		t_success = OXTPatternLockForContextTransform(p_pattern, OXTGAffineTransformMakeIdentity(), t_image, t_transform);

	if (t_success)
	{
		// Fill background with black
		OXTGContextSetFillRGBAColor(t_context, 0.0, 0.0, 0.0, 1.0);
		OXTGContextAddRectangle(t_context, OXTGRectangleMake(0.0, 0.0, t_width, t_height));
		OXTGContextFill(t_context);
		
		OXTGRectangle t_src_rect;
		t_src_rect = OXTGRectangleMake(0, 0, OXTGImageGetWidth(t_image), OXTGImageGetHeight(t_image));
		
		// draw transformed pattern image
		OXTGContextConcatCTM(t_context, t_transform);
		OXTGContextDrawImage(t_context, t_image, t_src_rect, kOXTGImageFilterHigh);
		
		OXTPatternUnlock(p_pattern, t_image);
	}
	
	if (t_context != nil)
		OXTGContextRelease(t_context);
	
	if (t_success)
		t_success = OXTX11BitmapToX11Pixmap(t_bitmap, r_pixmap);
		
	if (t_bitmap != nil)
		((OXTScreenDC*)OXTscreen)->destroyimage(t_bitmap);
	
	return t_success;
}
