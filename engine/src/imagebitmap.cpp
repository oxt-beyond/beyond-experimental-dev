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
#include "globals.h"

#include "uidc.h"
#include "nomemory.h"

#include "image.h"

#include "imagebitmap.h"
#include "iquantization.h"

////////////////////////////////////////////////////////////////////////////////

static bool check_point(OXTImageBitmap *p_bitmap, int32_t x, int32_t y)
{
	return (x >= 0) && ((uint32_t)x < p_bitmap->width) && (y >= 0) && ((uint32_t)y < p_bitmap->height);
}

static bool check_bounds(OXTImageBitmap *p_bitmap, int32_t x, int32_t y, uint32_t width, uint32_t height)
{
	return check_point(p_bitmap, x, y) && check_point(p_bitmap, x + width - 1, y + height - 1);
}

static void clamp_region(OXTImageBitmap *p_bitmap, int32_t &x, int32_t &y, uint32_t &width, uint32_t &height)
{
	int32_t t_x1, t_y1, t_x2, t_y2;

	t_x1 = OXTMax(0, OXTMin((int32_t)p_bitmap->width, x));
	t_y1 = OXTMax(0, OXTMin((int32_t)p_bitmap->height, y));
	t_x2 = OXTMax(0, OXTMin((int32_t)p_bitmap->width, x + (int32_t)width));
	t_y2 = OXTMax(0, OXTMin((int32_t)p_bitmap->height, y + (int32_t)height));

	x = t_x1;
	y = t_y1;
	width = t_x2 - t_x1;
	height = t_y2 - t_y1;
}

bool OXTImageBitmapCreate(uindex_t p_width, uindex_t p_height, OXTImageBitmap *&r_bitmap)
{
	OXTImageBitmap *t_bitmap = nil;

	if (!OXTMemoryNew(t_bitmap))
		return false;

	t_bitmap->width = p_width;
	t_bitmap->height = p_height;
	
	t_bitmap->has_alpha = false;
	t_bitmap->has_transparency = false;

	// The stride and the size are 32-bit, so a bitmap of more than 4 GiB
	// (a snapshot of a group about 33,000 pixels square, say) used to wrap
	// round to a small buffer that drawing then wrote far past. Refuse it.
	uint64_t t_stride = uint64_t(p_width) * 4;
	uint64_t t_size = t_stride * p_height;
	if (t_stride > UINT32_MAX || t_size > UINT32_MAX)
	{
		OXTMemoryDelete(t_bitmap);
		return false;
	}

	t_bitmap->stride = uint32_t(t_stride);
	uindex_t t_data_size = uindex_t(t_size);

	if (!OXTMemoryAllocate(t_data_size, t_bitmap->data))
	{
		OXTMemoryDelete(t_bitmap);
		return false;
	}

	r_bitmap = t_bitmap;
	return true;
}

void OXTImageFreeBitmap(OXTImageBitmap *p_bitmap)
{
	if (p_bitmap != nil)
	{
		OXTMemoryDeallocate(p_bitmap->data);
		OXTMemoryDelete(p_bitmap);
	}
}

bool OXTImageCopyBitmap(OXTImageBitmap *p_bitmap, OXTImageBitmap *&r_copy)
{
	if (p_bitmap == nil || !OXTImageBitmapCreate(p_bitmap->width, p_bitmap->height, r_copy))
		return false;

	r_copy->has_alpha = p_bitmap->has_alpha;
	r_copy->has_transparency = p_bitmap->has_transparency;
	
	OXTMemoryCopy(r_copy->data, p_bitmap->data, r_copy->stride * r_copy->height);
	return true;
}

bool OXTImageCopyBitmapRegion(OXTImageBitmap *p_bitmap, OXTRectangle &p_region, OXTImageBitmap *&r_copy)
{
	if (p_region.x == 0 && p_region.y == 0 && 
		p_region.width == p_bitmap->width && p_region.height == p_bitmap->height)
		return OXTImageCopyBitmap(p_bitmap, r_copy);

	OXTAssert(check_bounds(p_bitmap, p_region.x, p_region.y, p_region.width, p_region.height));

	if (!OXTImageBitmapCreate(p_region.width, p_region.height, r_copy))
		return false;

	OXTImageBitmapCopyRegionToBitmap(p_bitmap, r_copy, p_region.x, p_region.y, 0, 0, p_region.width, p_region.height);

	if (p_bitmap->has_transparency)
		OXTImageBitmapCheckTransparency(r_copy);
	
	return true;
}

//////////

void OXTImageBitmapClear(OXTImageBitmap *p_bitmap)
{
	OXTMemoryClear(p_bitmap->data, p_bitmap->height * p_bitmap->stride);

	p_bitmap->has_transparency = true;
}

void OXTImageBitmapClearRegion(OXTImageBitmap *p_bitmap, OXTRectangle p_region)
{
	OXTAssert(check_bounds(p_bitmap, p_region.x, p_region.y, p_region.width, p_region.height));

	uint32_t t_line_bytes = p_region.width * sizeof(uint32_t);
	uint8_t *t_row_ptr = (uint8_t*)p_bitmap->data + p_region.y * p_bitmap->stride + p_region.x * sizeof(uint32_t);
	for (uindex_t i = 0; i < p_region.height; i++)
	{
		OXTMemoryClear(t_row_ptr, t_line_bytes);
		t_row_ptr += p_bitmap->stride;
	}

	p_bitmap->has_transparency = true;
}

//////////

void OXTImageBitmapSet(OXTImageBitmap *p_bitmap, uint32_t p_pixel_value)
{
	uint8_t *t_row_ptr = (uint8_t*)p_bitmap->data;
	for (uindex_t y = 0; y < p_bitmap->height; y++)
	{
		uint32_t *t_pix_ptr = (uint32_t*)t_row_ptr;
		for (uindex_t x = 0; x < p_bitmap->width; x++)
			*t_pix_ptr++ = p_pixel_value;
		t_row_ptr += p_bitmap->stride;
	}
}

//////////

static void copy_bitmap_data(uint8_t *p_dst, uindex_t p_dst_stride, const uint8_t *p_src, uindex_t p_src_stride, uindex_t p_width, uindex_t p_height)
{
	uint32_t t_line_bytes = p_width * sizeof(uint32_t);
	for (uindex_t y = 0; y < p_height; y++)
	{
		OXTMemoryCopy(p_dst, p_src, t_line_bytes);
		p_dst += p_dst_stride;
		p_src += p_src_stride;
	}
}

void OXTImageBitmapCopyRegionToBitmap(OXTImageBitmap *p_src, OXTImageBitmap *p_dst, int32_t sx, int32_t sy, int32_t dx, int32_t dy, uint32_t sw, uint32_t sh)
{
	int32_t t_src_x, t_src_y;
	int32_t t_dst_x, t_dst_y;
	uint32_t t_width, t_height;

	t_src_x = OXTMax(0, sx);
	t_src_y = OXTMax(0, sy);

	t_dst_x = OXTMax(0, dx);
	t_dst_y = OXTMax(0, dy);

    // SN-2014-01-31: [[ Bug 10910 ]] Make sure width and height
    // aren't less than 0 in the signed comparison.
    // The second comparison is done with unsigned integers, since the
    // floor of t_height/t_width is ensured to be 0.
	t_width = OXTMax(OXTMin((int32_t)p_src->width - t_src_x, (int32_t)sw), 0);
	t_height = OXTMax(OXTMin((int32_t)p_src->height - t_src_y, (int32_t)sh), 0);

	// (All of it can be beyond the destination's right or bottom edge)
	t_width = OXTMax(OXTMin((int32_t)p_dst->width - t_dst_x, (int32_t)t_width), 0);
	t_height = OXTMax(OXTMin((int32_t)p_dst->height - t_dst_y, (int32_t)t_height), 0);
	if (t_width == 0 || t_height == 0)
		return;

	copy_bitmap_data((uint8_t*)p_dst->data + p_dst->stride * t_dst_y + t_dst_x * sizeof(uint32_t), p_dst->stride, (uint8_t*)p_src->data + p_src->stride * t_src_y + t_src_x * sizeof(uint32_t), p_src->stride, t_width, t_height);

	if (p_src->has_transparency || p_dst->has_transparency)
		OXTImageBitmapCheckTransparency(p_dst);
}

void OXTImageBitmapCopyRegionToBitmap(OXTImageBitmap *p_dst, OXTImageBitmap *p_src, OXTPoint p_dst_offset, OXTRectangle p_src_rect)
{
	int32_t t_src_x, t_src_y;
	int32_t t_dst_x, t_dst_y;
	uint32_t t_width, t_height;

	t_src_x = p_src_rect.x;
	t_src_y = p_src_rect.y;

	t_width = p_src_rect.width;
	t_height = p_src_rect.height;

	t_dst_x = p_dst_offset.x;
	t_dst_y = p_dst_offset.y;

	clamp_region(p_src, t_src_x, t_src_y, t_width, t_height);
	clamp_region(p_dst, t_dst_x, t_dst_y, t_width, t_height);

	if (t_width == 0 || t_height == 0)
		return;

	copy_bitmap_data((uint8_t*)p_dst->data + p_dst->stride * t_dst_y + t_dst_x * sizeof(uint32_t), p_dst->stride, (uint8_t*)p_src->data + p_src->stride * t_src_y + t_src_x * sizeof(uint32_t), p_src->stride, t_width, t_height);

	if (p_src->has_transparency || p_dst->has_transparency)
		OXTImageBitmapCheckTransparency(p_dst);
}

//////////

void OXTImageBitmapCheckTransparency(OXTImageBitmap *p_bitmap)
{
    if (p_bitmap == nil)
        return;
	uint8_t *t_row_ptr = (uint8_t*)p_bitmap->data;
	p_bitmap->has_transparency = false;
	p_bitmap->has_alpha = false;
	for (uindex_t y = 0; y < p_bitmap->height; y++)
	{
		uint32_t *t_pixel_ptr = (uint32_t*)t_row_ptr;
		
		for (uindex_t x = 0; x < p_bitmap->width; x++)
		{
			uint8_t t_alpha = *t_pixel_ptr++ >> 24;
			if (t_alpha < 255)
			{
				p_bitmap->has_transparency = true;
				if (t_alpha > 0)
				{
					p_bitmap->has_alpha = true;
					return;
				}
			}
		}
		
		t_row_ptr += p_bitmap->stride;
	}
}

bool OXTImageBitmapHasTransparency(OXTImageBitmap *p_bitmap)
{
    if (p_bitmap == nil)
        return false;
	return p_bitmap->has_transparency;
}

bool OXTImageBitmapHasTransparency(OXTImageBitmap *p_bitmap, bool &r_has_alpha)
{
    if (p_bitmap == nil)
        return false;
	r_has_alpha = p_bitmap->has_alpha;
	return p_bitmap->has_transparency;
}

//////////

uint32_t OXTImageBitmapGetPixel(OXTImageBitmap *p_bitmap, uindex_t x, uindex_t y)
{
	if (p_bitmap == nil || x >= p_bitmap->width || y >= p_bitmap->height)
		return 0;

	return p_bitmap->data[y * p_bitmap->stride / 4 + x];
}

void OXTImageBitmapSetPixel(OXTImageBitmap *p_bitmap, uindex_t x, uindex_t y, uint32_t p_pixel)
{
	p_bitmap->data[y * p_bitmap->stride / 4 + x] = p_pixel;
}

//////////

void OXTImageBitmapPremultiplyRegion(OXTImageBitmap *p_bitmap, int32_t p_sx, int32_t p_sy, int32_t p_sw, int32_t p_sh, uint32_t p_pixel_stride, uint32_t *p_pixel_ptr)
{
	int32_t t_src_x = OXTMax(0, p_sx);
	int32_t t_src_y = OXTMax(0, p_sy);

	int32_t t_dst_x = t_src_x - p_sx;
	int32_t t_dst_y = t_src_y - p_sy;

	int32_t t_width = OXTMin((int32_t)p_bitmap->width - t_src_x, (int32_t)p_sw);
	int32_t t_height = OXTMin((int32_t)p_bitmap->height - t_src_y, (int32_t)p_sh);

	if (t_width <= 0 || t_height <= 0)
		return;

	uint8_t *t_src_ptr = (uint8_t*)p_bitmap->data + t_src_x * 4 + t_src_y * p_bitmap -> stride;
	uint8_t *t_dst_ptr = (uint8_t*)p_pixel_ptr + t_dst_x * 4 + t_dst_y * p_pixel_stride;
	for (int32_t y = 0; y < t_height; y++)
	{
		uint32_t *t_src_row = (uint32_t*)t_src_ptr;
		uint32_t *t_dst_row = (uint32_t *)t_dst_ptr;
		for (int32_t x = 0; x < t_width; x++)
		{
			uint32_t t_pixel = *t_src_row++;
			uint8_t t_alpha = t_pixel >> 24;

			if (t_alpha == 0)
				t_pixel = 0;
			else if (t_alpha != 0xFF)
			{
				uint4 u, v;
				u = ((t_pixel & 0xff00ff) * t_alpha) + 0x800080;
				u = ((u + ((u >> 8) & 0xff00ff)) >> 8) & 0xff00ff;
				v = ((t_pixel & 0x00ff00) * t_alpha) + 0x8000;
				v = ((v + ((v >> 8) & 0x00ff00)) >> 8) & 0x00ff00;
				t_pixel = (u + v) | (t_alpha << 24);
			}
			*t_dst_row++ = t_pixel;
		}
		t_src_ptr += p_bitmap->stride;
		t_dst_ptr += p_pixel_stride;
	}
}

void OXTImageBitmapPremultiply(OXTImageBitmap *p_bitmap)
{
	if (!p_bitmap->has_transparency)
		return;

	uint8_t *t_src_ptr = (uint8_t*) p_bitmap->data;
	for (uindex_t y = 0; y < p_bitmap->height; y++)
	{
		uint32_t *t_src_row = (uint32_t*)t_src_ptr;
		for (uindex_t x = 0; x < p_bitmap->width; x++)
		{
			uint32_t t_pixel = *t_src_row;
			uint8_t t_alpha = t_pixel >> 24;

			if (t_alpha == 0)
				t_pixel = 0;
			else if (t_alpha != 0xFF)
			{
				uint4 u, v;
				u = ((t_pixel & 0xff00ff) * t_alpha) + 0x800080;
				u = ((u + ((u >> 8) & 0xff00ff)) >> 8) & 0xff00ff;
				v = ((t_pixel & 0x00ff00) * t_alpha) + 0x8000;
				v = ((v + ((v >> 8) & 0x00ff00)) >> 8) & 0x00ff00;
				t_pixel = (u + v) | (t_alpha << 24);
			}
			*t_src_row++ = t_pixel;
		}
		t_src_ptr += p_bitmap->stride;
	}
}

static inline uint32_t packed_divide_bounded(uint32_t x, uint8_t a)
{
	uint32_t u, v, w;
	u = ((((x & 0xff0000) << 8) - (x & 0xff0000)) / a) & 0xff0000;
	v = ((((x & 0x00ff00) << 8) - (x & 0x00ff00)) / a) & 0x00ff00;
	w = ((((x & 0x0000ff) << 8) - (x & 0x0000ff)) / a) & 0x0000ff;
	return u | v | w;
}

void OXTImageBitmapUnpremultiply(OXTImageBitmap *p_bitmap)
{
	if (!p_bitmap->has_transparency)
		return;

	uint8_t *t_src_ptr = (uint8_t*) p_bitmap->data;
	for (uindex_t y = 0; y < p_bitmap->height; y++)
	{
		uint32_t *t_src_row = (uint32_t*)t_src_ptr;
		for (uindex_t x = 0; x < p_bitmap->width; x++)
		{
			uint32_t t_pixel = *t_src_row;
			uint8_t t_alpha = t_pixel >> 24;

			if (t_alpha == 0)
				t_pixel = 0;
			else if (t_alpha != 255)
				t_pixel = (t_alpha << 24) | packed_divide_bounded(t_pixel, t_alpha);

			*t_src_row++ = t_pixel;
		}
		t_src_ptr += p_bitmap->stride;
	}
}

////////////////////////////////////////////////////////////////////////////////

bool OXTImageCreateIndexedBitmap(uindex_t p_width, uindex_t p_height, OXTImageIndexedBitmap *&r_indexed)
{
	bool t_success;

	OXTImageIndexedBitmap *t_indexed = nil;

	t_success = OXTMemoryNew(t_indexed) && OXTMemoryNewArray(256, t_indexed->palette) && OXTMemoryAllocate(p_width * p_height, t_indexed->data);

	if (t_success)
	{
		t_indexed->width = p_width;
		t_indexed->height = p_height;
		t_indexed->stride = p_width;

		t_indexed->palette_size = 0;
		t_indexed->transparent_index = 256;

		OXTMemoryClear(t_indexed->data, p_width * p_height);
		r_indexed = t_indexed;
	}
	else
	{
		if (t_indexed != nil)
		{
			OXTMemoryDeleteArray(t_indexed->palette);
			OXTMemoryDeallocate(t_indexed->data);
			OXTMemoryDelete(t_indexed);
		}
	}

	return t_success;
}

void OXTImageFreeIndexedBitmap(OXTImageIndexedBitmap *p_bitmap)
{
	if (p_bitmap != nil)
	{
		OXTMemoryDeallocate(p_bitmap->palette);
		OXTMemoryDeallocate(p_bitmap->data);
		OXTMemoryDelete(p_bitmap);
	}
}

bool OXTImageIndexedBitmapHasTransparency(OXTImageIndexedBitmap *p_bitmap)
{
	return p_bitmap->transparent_index < p_bitmap->palette_size;
}

bool OXTImageIndexedBitmapAddTransparency(OXTImageIndexedBitmap *p_bitmap)
{
	if (OXTImageIndexedBitmapHasTransparency(p_bitmap))
		return true;
	if (p_bitmap->palette_size == 256)
		return false;

	p_bitmap->transparent_index = p_bitmap->palette_size;
	p_bitmap->palette_size++;
	p_bitmap->palette[p_bitmap->transparent_index].red = 0xFFFF;
	p_bitmap->palette[p_bitmap->transparent_index].green = 0xFFFF;
	p_bitmap->palette[p_bitmap->transparent_index].blue = 0xFFFF;

	return true;
}

////////////////////////////////////////////////////////////////////////////////

#define COLOR_HASH_SIZE 719

typedef struct _OXTimagehash
{
	_OXTimagehash *next;
	uint4 pixel;
	uint2 index;
} OXTimagehash;

void OXTImageFreeHashTable(OXTimagehash **hashtable)
{
	uint2 i;
	for (i = 0 ; i < COLOR_HASH_SIZE ; i++)
		if (hashtable[i] != NULL)
		{
			OXTimagehash *hashentry = hashtable[i];
			while (hashentry != NULL)
			{
				OXTimagehash *tentry = hashentry;
				hashentry = hashentry->next;
				// OXT-Beyond: (OXTMemoryNew in OXTImageConvertBitmapToIndexed)
				OXTMemoryDelete(tentry);
			}
		}
}

bool OXTImageConvertBitmapToIndexed(OXTImageBitmap *p_bitmap, bool p_ignore_transparent, OXTImageIndexedBitmap *&r_indexed)
{
	bool t_success = true;

	OXTImageIndexedBitmap *t_indexed = nil;

	OXTimagehash *hashtable[COLOR_HASH_SIZE];
	memset((char *)hashtable, 0, COLOR_HASH_SIZE * sizeof(OXTimagehash *));

	t_success = OXTImageCreateIndexedBitmap(p_bitmap->width, p_bitmap->height, t_indexed);

	if (t_success)
	{
		uint8_t *t_src_ptr = (uint8_t*) p_bitmap->data;
		uint8_t *t_dst_ptr = (uint8_t*) t_indexed->data;
		for (uindex_t y = 0; t_success && y < t_indexed->height; y++)
		{
			uint32_t *t_src_row = (uint32_t*)t_src_ptr;
			uint8_t *t_dst_row = t_dst_ptr;
			for (uindex_t x = 0; t_success && x < t_indexed->width; x++)
			{
				uint32_t t_pixel = *t_src_row++;
				uint8_t t_r, t_g, t_b, t_alpha;
				OXTGPixelUnpackNative(t_pixel, t_r, t_g, t_b, t_alpha);
				if (t_alpha > 0 && t_alpha < 255)
				{
					t_success = false;
					break;
				}
				bool t_transparent = t_alpha == 0;

				if (t_transparent && p_ignore_transparent)
				{
					// transparency / alpha handled elsewhere, set to 1st color
					*t_dst_row++ = 0;
				}
				else if (t_transparent)
				{
					t_success = OXTImageIndexedBitmapAddTransparency(t_indexed);
					if (t_success)
						*t_dst_row++ = t_indexed->transparent_index;
				}
				else
				{
					uint4 i = t_pixel % COLOR_HASH_SIZE;
					OXTimagehash *hashentry = hashtable[i];
					while (hashentry != NULL && hashentry->pixel != t_pixel	&&
						hashentry->index != t_indexed->transparent_index)
						hashentry = hashentry->next;
					if (hashentry == NULL)
					{
						if (t_indexed->palette_size == 256)
						{
							// no room in palette for new colour
							t_success = false;
							break;
						}
						t_success = OXTMemoryNew(hashentry);
						if (t_success)
						{
							hashentry->pixel = t_pixel;

							uint16_t t_component;
							t_component = t_r;
							t_indexed->palette[t_indexed->palette_size].red = t_component << 8 | t_component;
							t_component = t_g;
							t_indexed->palette[t_indexed->palette_size].green = t_component << 8 | t_component;
							t_component = t_b;
							t_indexed->palette[t_indexed->palette_size].blue = t_component << 8 | t_component;

							hashentry->index = t_indexed->palette_size++;
							hashentry->next = hashtable[i];
							hashtable[i] = hashentry;
						}
					}

					if (t_success)
						*t_dst_row++ = hashentry->index;
				}
			}
			t_src_ptr += p_bitmap->stride;
			t_dst_ptr += t_indexed->stride;
		}
	}

	OXTImageFreeHashTable(hashtable);

	if (t_success)
		t_success = OXTMemoryResizeArray(t_indexed->palette_size, t_indexed->palette, t_indexed->palette_size);

	if (t_success)
		r_indexed = t_indexed;
	else
		OXTImageFreeIndexedBitmap(t_indexed);

	return t_success;
}

bool OXTImageConvertIndexedToBitmap(OXTImageIndexedBitmap *p_indexed, OXTImageBitmap *&r_bitmap)
{
	bool t_success = true;

	OXTImageBitmap *t_bitmap = nil;
	uint32_t *t_pixels = nil;

	t_success = OXTImageBitmapCreate(p_indexed->width, p_indexed->height, t_bitmap);
	if (t_success)
		t_success = OXTMemoryNewArray(p_indexed->palette_size, t_pixels);

	if (t_success)
	{
		for (uindex_t i = 0; i < p_indexed->palette_size; i++)
		{
			t_pixels[i] = OXTGPixelPackNative(
									   p_indexed->palette[i].red >> 8,
									   p_indexed->palette[i].green >> 8,
									   p_indexed->palette[i].blue >> 8,
									   255);
		}

		if (OXTImageIndexedBitmapHasTransparency(p_indexed))
			t_pixels[p_indexed->transparent_index] = 0x0;

		uint8_t *t_src_ptr = p_indexed->data;
		uint8_t *t_dst_ptr = (uint8_t*)t_bitmap->data;
		for (uindex_t y = 0; y < t_bitmap->height; y++)
		{
			uint8_t *t_src_row = t_src_ptr;
			uint32_t *t_dst_row = (uint32_t*)t_dst_ptr;
			for (uindex_t x = 0; x < t_bitmap->width; x++)
			{
				uindex_t t_color = *t_src_row++;
				if (t_color == p_indexed->transparent_index)
					t_bitmap->has_transparency = true;
				*t_dst_row++ = t_pixels[t_color];
			}
			t_src_ptr += p_indexed->stride;
			t_dst_ptr += t_bitmap->stride;
		}
	}

	OXTMemoryDeleteArray(t_pixels);

	if (t_success)
		r_bitmap = t_bitmap;
	else
		OXTImageFreeBitmap(t_bitmap);

	return t_success;
}

bool OXTImageForceBitmapToIndexed(OXTImageBitmap *p_bitmap, bool p_dither, OXTImageIndexedBitmap *&r_indexed)
{
	bool t_success = true;

	if (OXTImageConvertBitmapToIndexed(p_bitmap, false, r_indexed))
		return true;
	
	// (Without memory for that nobody knows whether these few colors would have done)
	if (OXTNoMemoryIsWhy())
		return false;

	OXTColor *t_colors = nil;
	
	t_success = OXTMemoryNewArray(255, t_colors);

	if (t_success)
	{
		for (uindex_t i = 0; i < 255; i++)
			OXTImageGetStandardPaletteColor(i, t_colors[i]);

		t_success = OXTImageQuantizeImageBitmap(p_bitmap, t_colors, 255, p_dither, true, r_indexed);
	}

	OXTMemoryDeleteArray(t_colors);

	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

void surface_extract_mask(void *p_pixels, uint4 p_pixel_stride, void *p_mask, uint4 p_mask_stride, uint4 p_width, uint4 p_height, uint1 p_threshold);
void OXTImageBitmapExtractMask(OXTImageBitmap *p_bitmap, void *p_mask, uint32_t p_mask_stride, uint8_t p_threshold)
{
	surface_extract_mask(p_bitmap->data, p_bitmap->stride, p_mask, p_mask_stride, p_bitmap->width, p_bitmap->height, p_threshold);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTImageDataIsJPEG(OXTDataRef p_input)
{
	const byte_t *t_data;
	t_data = OXTDataGetBytePtr(p_input);
    
	uint4 t_length;
	t_length = OXTDataGetLength(p_input);
    
	if (t_length < 9)
		return false;
    
	// The start of an image, and then any marker: a camera's picture has its Exif there
	// (0xE1), and other programs put a profile, a comment or a table.
	return t_data[0] == 0xFF && t_data[1] == 0xD8 && t_data[2] == 0xFF;
}

bool OXTImageDataIsPNG(OXTDataRef p_input)
{
	const byte_t *t_data;
	t_data = OXTDataGetBytePtr(p_input);
	
	uint4 t_length;
	t_length = OXTDataGetLength(p_input);
    
	if (t_length < 8)
		return false;
    
	return memcmp(t_data, "\x89PNG\x0d\x0a\x1a\x0a", 8) == 0;
}

bool OXTImageDataIsGIF(OXTDataRef p_input)
{
    const byte_t *t_data;
	t_data = OXTDataGetBytePtr(p_input);
	
	uint4 t_length;
	t_length = OXTDataGetLength(p_input);
    
	if (t_length < 6)
		return false;
    
	return memcmp(t_data, "GIF87a", 6) == 0 || memcmp(t_data, "GIF89a", 6) == 0;
}

bool OXTImageDataIsBMP(OXTDataRef p_input)
{
	const byte_t* t_data = OXTDataGetBytePtr(p_input);
	uindex_t t_length = OXTDataGetLength(p_input);

	// This only recognises Win32-format BMPs (all other formats are obsolete)
	if (t_length < 2)
		return false;

	return memcmp(t_data, "BM", 2) == 0;
}

////////////////////////////////////////////////////////////////////////////////

OXTGRaster OXTImageBitmapGetOXTGRaster(OXTImageBitmap *p_bitmap, bool p_is_premultiplied)
{
	OXTGRaster t_raster;
	t_raster.width = p_bitmap->width;
	t_raster.height = p_bitmap->height;
	t_raster.stride = p_bitmap->stride;
	t_raster.pixels = p_bitmap->data;
	t_raster.format = OXTImageBitmapHasTransparency(p_bitmap) ? (p_is_premultiplied ? kOXTGRasterFormat_ARGB : kOXTGRasterFormat_U_ARGB) : kOXTGRasterFormat_xRGB;
	
	return t_raster;
}

OXTImageBitmap OXTImageBitmapFromOXTGRaster(const OXTGRaster &p_raster)
{
	OXTImageBitmap t_bitmap;
	t_bitmap.width = p_raster.width;
	t_bitmap.height = p_raster.height;
	t_bitmap.stride = p_raster.stride;
	t_bitmap.data = (uint32_t*)p_raster.pixels;
	t_bitmap.has_alpha = t_bitmap.has_transparency = p_raster.format != kOXTGRasterFormat_xRGB;
	
	return t_bitmap;
}

bool OXTImageBitmapCopyAsOXTGImageAndRelease(OXTImageBitmap *&x_bitmap, bool p_is_premultiplied, OXTGImageRef &r_image)
{
	OXTGRaster t_raster;
	t_raster = OXTImageBitmapGetOXTGRaster(x_bitmap, p_is_premultiplied);

	bool t_success;
	t_success = OXTGImageCreateWithRasterAndRelease(t_raster, r_image);

	if (t_success)
	{
		x_bitmap->data = nil;
		OXTImageFreeBitmap(x_bitmap);
		x_bitmap = nil;
	}

	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

void OXTImageFreeFrames(OXTBitmapFrame *p_frames, uindex_t p_count)
{
	if (p_frames != nil)
	{
		for (uindex_t i = 0; i < p_count; i++)
			OXTImageFreeBitmap(p_frames[i].image);
		OXTMemoryDeleteArray(p_frames);
	}
}

////////////////////////////////////////////////////////////////////////////////

bool OXTImageBitmapApplyColorTransform(OXTImageBitmap *p_bitmap, OXTColorTransformRef p_transform)
{
	return OXTscreen->transformimagecolors(p_transform, p_bitmap);
}

////////////////////////////////////////////////////////////////////////////////

// Legacy Functions

void OXTImageBitmapSetAlphaValue(OXTImageBitmap *p_bitmap, uint8_t p_alpha)
{
	uint8_t *t_dst_ptr = (uint8_t*)p_bitmap->data;
	uindex_t t_height = p_bitmap->height;
	while (t_height--)
	{
		uint32_t *t_dst_row = (uint32_t*)t_dst_ptr;
		uindex_t t_width = p_bitmap->width;
		while (t_width--)
		{
			*t_dst_row = (*t_dst_row & 0x00FFFFFF) | p_alpha << 24;
			t_dst_row++;
		}
		t_dst_ptr += p_bitmap->stride;
	}
	
	p_bitmap->has_transparency = p_alpha != 0xFF;
	p_bitmap->has_alpha = p_alpha != 0x00 && p_alpha != 0xFF;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTImageCreateCompressedBitmap(uint32_t p_compression, OXTImageCompressedBitmap *&r_compressed)
{
	if (!OXTMemoryNew(r_compressed))
		return false;

	r_compressed->compression = p_compression;
	return true;
}

bool OXTImageCopyCompressedBitmap(OXTImageCompressedBitmap *p_src, OXTImageCompressedBitmap *&r_dst)
{
	bool t_success = true;

	OXTImageCompressedBitmap *t_copy = nil;

	t_success = OXTImageCreateCompressedBitmap(p_src->compression, t_copy);
	if (t_success && p_src->data != nil)
	{
		t_copy->size = p_src->size;
		t_success = OXTMemoryAllocateCopy(p_src->data, p_src->size, t_copy->data);
	}

	if (t_success && p_src->colors != nil)
	{
		t_copy->color_count = p_src->color_count;
		t_success = OXTMemoryAllocateCopy(p_src->colors, sizeof(OXTColor) * p_src->color_count, t_copy->colors);
	}

	if (t_success && p_src->mask != nil)
	{
		t_copy->mask_size = p_src->mask_size;
		t_success = OXTMemoryAllocateCopy(p_src->mask, p_src->mask_size, t_copy->mask);
	}

	if (t_success && p_src->planes != nil)
	{
		t_success = OXTMemoryNewArray(p_src->color_count, t_copy->planes) &&
			OXTMemoryAllocateCopy(p_src->plane_sizes, sizeof(p_src->plane_sizes[0]) * p_src->color_count, t_copy->plane_sizes);

		for (uindex_t i = 0; t_success && i < p_src->color_count; i++)
			t_success = OXTMemoryAllocateCopy(p_src->planes[i], p_src->plane_sizes[i], t_copy->planes[i]);
	}

	if (t_success)
	{
		t_copy->width = p_src->width;
		t_copy->height = p_src->height;

		r_dst = t_copy;
	}
	else
		OXTImageFreeCompressedBitmap(t_copy);

	return t_success;
}

void OXTImageFreeCompressedBitmap(OXTImageCompressedBitmap *p_compressed)
{
	if (p_compressed != nil)
	{
		OXTMemoryDeleteArray(p_compressed->data);

		if (p_compressed->planes != nil)
		{
			for (uindex_t i = 0; i < p_compressed->color_count; i++)
				OXTMemoryDeleteArray(p_compressed->planes[i]);
		}
		OXTMemoryDeleteArray(p_compressed->planes);
		OXTMemoryDeleteArray(p_compressed->plane_sizes);

		OXTMemoryDeleteArray(p_compressed->colors);
		OXTMemoryDeleteArray(p_compressed->mask);

		OXTMemoryDelete(p_compressed);
	}
}

////////////////////////////////////////////////////////////////////////////////
