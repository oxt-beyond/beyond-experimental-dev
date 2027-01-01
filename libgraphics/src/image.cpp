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

#include "graphics.h"
#include "graphics-internal.h"

////////////////////////////////////////////////////////////////////////////////

static void OXTGImageDestroy(OXTGImageRef self)
{
	if (self != NULL)
	{
		if (self -> bitmap != NULL)
        {
            self -> bitmap -> unlockPixels();
			delete self -> bitmap;
        }
		OXTMemoryDelete(self);
	}
}

bool OXTGImageCreateWithSkBitmap(const SkBitmap &p_bitmap, OXTGImageRef &r_image)
{
	bool t_success;
	t_success = true;
	
	__OXTGImage *t_image;
	t_image = nil;
	if (t_success)
		t_success = OXTMemoryNew(t_image);
	
	SkBitmap *t_bitmap;
	t_bitmap = nil;
	if (t_success)
	{
		t_bitmap = new (nothrow) SkBitmap(p_bitmap);
		t_success = nil != t_bitmap;
	}
	
	if (t_success)
	{
		t_bitmap -> lockPixels();
		t_image -> bitmap = t_bitmap;
		t_image -> is_valid = true;
		t_image -> references = 1;
		r_image = t_image;
	}
	else
	{
		if (t_bitmap != nil)
			delete t_bitmap;
		OXTMemoryDelete(t_image);
	}
	
	return t_success;
}

bool OXTGImageCreateWithRaster(const OXTGRaster &p_raster, OXTGPixelOwnershipType p_ownership, OXTGImageRef &r_image)
{
	// What the image needs for itself comes first. If that failed once the
	// pixels are its own they would go with it, and the caller, who has them
	// after a failure, would free them again.
	__OXTGImage *t_image = nil;
	if (!OXTMemoryNew(t_image))
		return false;

	t_image->bitmap = new (nothrow) SkBitmap;
	if (t_image->bitmap == nil || !OXTGRasterToSkBitmap(p_raster, p_ownership, *t_image->bitmap))
	{
		delete t_image->bitmap;
		OXTMemoryDelete(t_image);
		return false;
	}

	t_image->bitmap->lockPixels();
	t_image->is_valid = true;
	t_image->references = 1;
	r_image = t_image;

	return true;
}

bool OXTGImageCreateWithRasterAndRelease(const OXTGRaster &p_raster, OXTGImageRef &r_image)
{
	return OXTGImageCreateWithRaster(p_raster, kOXTGPixelOwnershipTypeTake, r_image);
}

bool OXTGImageCreateWithRasterNoCopy(const OXTGRaster& p_raster, OXTGImageRef& r_image)
{
	return OXTGImageCreateWithRaster(p_raster, kOXTGPixelOwnershipTypeBorrow, r_image);
}

bool OXTGImageCreateWithRaster(const OXTGRaster& p_raster, OXTGImageRef& r_image)
{
	return OXTGImageCreateWithRaster(p_raster, kOXTGPixelOwnershipTypeCopy, r_image);
}

bool OXTGImageGetRaster(OXTGImageRef p_image, OXTGRaster &r_raster)
{
	if (p_image == nil)
		return false;

	__OXTGImage *t_image = (__OXTGImage*)p_image;
	if (!t_image->is_valid || t_image->bitmap == nil)
		return false;

	// IM-2013-06-18: lock pixels here to force skia to update the pixel ptr
	// from the bitmap's pixel ref
	t_image->bitmap->lockPixels();
	
	// IM-2014-05-20: [[ GraphicsPerformance ]] Use bitmap opaqueness when setting the raster format.
	r_raster.format = OXTGRasterFormatFromSkImageInfo(t_image->bitmap->info(), t_image->bitmap->isOpaque());
	r_raster.width = t_image->bitmap->width();
	r_raster.height = t_image->bitmap->height();
	r_raster.pixels = t_image->bitmap->getPixels();
	r_raster.stride = (uint32_t)t_image->bitmap->rowBytes();

	t_image->bitmap->unlockPixels();
	
	return true;
}

bool OXTGImageGetPixel(OXTGImageRef p_image, uint32_t x, uint32_t y, uint32_t &r_pixel)
{
	OXTGRaster t_raster;
	if (!OXTGImageGetRaster(p_image, t_raster) || x >= t_raster.width || y >= t_raster.height)
		return false;

	uint8_t* t_row_ptr;
	t_row_ptr = ((uint8_t*)t_raster.pixels) + y * t_raster.stride;

	if (t_raster.format == kOXTGRasterFormat_A)
		r_pixel = t_row_ptr[x];
	else
		r_pixel = ((uint32_t*)t_row_ptr)[x];

	return true;
}

////////////////////////////////////////////////////////////////////////////////

OXTGImageRef OXTGImageRetain(OXTGImageRef self)
{
	if (self != NULL)
        sk_atomic_inc((int32_t *)&self -> references);
	return self;	
}

void OXTGImageRelease(OXTGImageRef self)
{
	if (self != NULL)
	{
        if (sk_atomic_dec((int32_t *)&self -> references) == 1)
			OXTGImageDestroy(self);
	}	
}

////////////////////////////////////////////////////////////////////////////////

bool OXTGImageIsValid(OXTGImageRef self)
{
	return self != NULL && 	self -> is_valid;
}

////////////////////////////////////////////////////////////////////////////////

int32_t OXTGImageGetWidth(OXTGImageRef self)
{
	return self -> bitmap -> width();
}

int32_t OXTGImageGetHeight(OXTGImageRef self)
{
	return self -> bitmap -> height();
}

OXTGSize OXTGImageGetSize(OXTGImageRef self)
{
	OXTGSize t_size;
	t_size . width = 0;
	t_size . height = 0;
	
	if (!OXTGImageIsValid(self))
		return t_size;
	
	t_size . width = (OXTGFloat) self -> bitmap -> width();
	t_size . height = (OXTGFloat) self -> bitmap -> height();	
	return t_size;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTGImageIsOpaque(OXTGImageRef self)
{
	return self != nil && self -> bitmap -> isOpaque();
}

bool OXTGImageHasPartialTransparency(OXTGImageRef self)
{
	if (self == nil)
		return false;

	if (self->bitmap->isOpaque())
		return false;

	OXTGRaster t_raster;
	if (!OXTGImageGetRaster(self, t_raster))
        return false;

	if (t_raster.format == kOXTGRasterFormat_A)
		return true;

	uint8_t *t_row_ptr;
	t_row_ptr = (uint8_t*)t_raster.pixels;

	for (uint32_t y = 0; y < t_raster.height; y++)
	{
		uint32_t *t_pixel_ptr;
		t_pixel_ptr = (uint32_t*)t_row_ptr;
		for (uint32_t x = 0; x < t_raster.width; x++)
		{
			uint8_t t_alpha;
			t_alpha = OXTGPixelGetNativeAlpha(*t_pixel_ptr++);
			if (t_alpha > 0 && t_alpha < 255)
				return true;
		}

		t_row_ptr += t_raster.stride;
	}

	return false;
}

////////////////////////////////////////////////////////////////////////////////
