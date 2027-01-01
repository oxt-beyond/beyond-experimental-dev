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

#include "globals.h"
#include "region.h"
#include "image.h"

#include "w32dc.h"

void surface_extract_alpha(void *p_pixels, uint4 p_pixel_stride, void *p_alpha, uint4 p_alpha_stride, uint4 p_width, uint4 p_height);

OXTWindowShape *OXTImage::makewindowshape(const OXTGIntegerSize &p_size)
{
	bool t_success;
	t_success = true;

	OXTWindowShape *t_mask;
	if (!OXTMemoryNew(t_mask))
		return nil;
	
	OXTImageBitmap *t_bitmap = nil;
	bool t_has_mask = false, t_has_alpha = false;
	
	t_success = lockbitmap(true, true, &p_size, t_bitmap);

	if (t_success)
	{
		// Get the width / height.
		t_mask -> width = t_bitmap -> width;
		t_mask -> height = t_bitmap -> height;
		
		t_has_mask = OXTImageBitmapHasTransparency(t_bitmap, t_has_alpha);
		if (t_has_alpha)
		{
			// The mask is not sharp.
			t_mask -> is_sharp = false;
			
			// Set the stride;
			t_mask -> stride = (t_mask -> width + 3) & ~3;
			
			// Allocate.
			t_success = nil != (t_mask -> data = (char *)malloc(t_mask -> stride * t_mask -> height));

			if (t_success)
				surface_extract_alpha(t_bitmap->data, t_bitmap->stride, t_mask->data, t_mask->stride, t_mask->width, t_mask->height);
		}
		else if (t_has_mask)
		{
			// The mask is sharp.
			t_mask -> is_sharp = true;

			// Stride and data are zero.
			t_mask -> stride = 0;
			t_mask -> data = nil;

			// Handle is region.
			t_success = nil != (t_mask -> handle = ((OXTScreenDC *)OXTscreen) -> BitmapToRegion(t_bitmap));
		}
		else
			t_success = false;
	}
	unlockbitmap(t_bitmap);

	if (t_success)
		return t_mask;

	OXTMemoryDelete(t_mask);

	return nil;
}

///////////////////////////////////////////////////////////////////////////////

extern bool OXTImageBitmapSplitHBITMAPWithMask(HDC p_dc, OXTImageBitmap *p_bitmap, HBITMAP &r_bitmap, HBITMAP &r_mask);

bool OXTImageBitmapToDragImage(OXTImageBitmap *p_bitmap, OXTDataRef &r_dragimage)
{
	uint32_t t_header_size;
	if (OXTOSVersionGetCurrent() <= OXTOSVersionMake(5,0,0))
		t_header_size = sizeof(BITMAPINFOHEADER);
	else
		t_header_size = sizeof(BITMAPV4HEADER);

	uint32_t t_image_size;
	t_image_size = p_bitmap->stride * p_bitmap->height;

	uint32_t t_data_size;
	t_data_size = t_header_size + t_image_size;

	char *t_data = nil;
	OXTAutoByteArray t_buffer;
	if (!t_buffer.New(t_data_size))
		return false;

	t_data = (char*)t_buffer.Bytes();

	// Location of the bits in the DIB data we are producing
	char *t_out_bits;
	t_out_bits = t_data + t_header_size;

	// First we copy the bits of the image into our DIB
	OXTMemoryCopy(t_out_bits, p_bitmap->data, t_image_size);

	// For pre-Vista versions, we composite each pixel against white then set
	// all transparent pixels to a color key value. This value at the moment
	// is a fixed, arbitrarily chosen value.
	if (OXTOSVersionGetCurrent() <= OXTOSVersionMake(5,0,0))
	{
		char *t_ptr;
		t_ptr = t_out_bits;
		for(uint4 y = 0; y < p_bitmap->height; ++y, t_ptr += p_bitmap->stride)
			for(uint4 x = 0; x < p_bitmap->width; ++x)
			{
				uint4 t_pixel;
				t_pixel = ((uint4 *)t_ptr)[x];
				
				uint1 t_alpha;
				t_alpha = t_pixel >> 24;

				if (t_alpha == 0)
					t_pixel = 0x010101;
				else
				{
					t_pixel = 0xFFFFFF & (t_pixel + (0x010101 * (255 - t_alpha)));
					//t_pixel = packed_bilinear_bounded(t_pixel & 0xFFFFFF, t_alpha, 0xFFFFFF, 255 - t_alpha);
					if (t_pixel == 0x010101)
						t_pixel = 0x020202;
				}

				((uint4 *)t_ptr)[x] = t_pixel;
			}

		BITMAPINFOHEADER *t_header;
		t_header = (BITMAPINFOHEADER *)t_data;
		memset(t_header, 0, sizeof(BITMAPINFOHEADER));
		t_header -> biSize = sizeof(BITMAPINFOHEADER);
		t_header -> biWidth = p_bitmap->width;
		t_header -> biHeight = -(int32_t)p_bitmap->height;
		t_header -> biPlanes = 1;
		t_header -> biCompression = BI_RGB;
		t_header -> biBitCount = 32;
	}
	else
	{
		BITMAPV4HEADER *t_header;
		t_header = (BITMAPV4HEADER *)t_data;
		OXTMemoryClear(t_header, sizeof(BITMAPV4HEADER));
		t_header -> bV4Size = sizeof(BITMAPV4HEADER);
		t_header -> bV4Width = p_bitmap->width;
		t_header -> bV4Height = -(int32_t)p_bitmap->height;
		t_header -> bV4Planes = 1;
		t_header -> bV4BitCount = 32;
		t_header -> bV4V4Compression = BI_RGB; // BI_BITFIELDS;
		t_header -> bV4SizeImage = 0;
		t_header -> bV4XPelsPerMeter = 0;
		t_header -> bV4YPelsPerMeter = 0;
		t_header -> bV4ClrUsed = 0;
		t_header -> bV4ClrImportant = 0;
		t_header -> bV4RedMask = 0x00FF0000;
		t_header -> bV4GreenMask = 0x0000FF00;
		t_header -> bV4BlueMask = 0x000000FF;
		t_header -> bV4AlphaMask = 0xFF000000;
		t_header -> bV4CSType = LCS_WINDOWS_COLOR_SPACE;
	}

	return t_buffer.CreateDataAndRelease(r_dragimage);
}

void OXTImage::converttodragimage(OXTDataRef& r_output)
{
	OXTImageBitmap *t_bitmap = nil;
    
	if (!lockbitmap(t_bitmap, true))
		return;

	// (What is dragged has no picture then)
	OXTImageBitmapToDragImage(t_bitmap, r_output);

	unlockbitmap(t_bitmap);
}
