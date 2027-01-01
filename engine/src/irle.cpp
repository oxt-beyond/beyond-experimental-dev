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

#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "uidc.h"
#include "image.h"

#include "graphics.h"

////////////////////////////////////////////////////////////////////////////////

void surface_extract_mask(void *p_pixels, uint4 p_pixel_stride, void *p_mask, uint4 p_mask_stride, uint4 p_width, uint4 p_height, uint1 p_threshold);

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: a buffer for the runs of a picture, which can be p_size bytes at the most. For a
//   very large picture that is more than fits in 32 bits. Nearly every picture gets smaller, so
//   such a one is tried with the largest buffer, and given up when that gets full. (What is not
//   used of it takes no memory)
static bool rle_new_buffer(uint64_t p_size, uint4& r_size, uint1*& r_buffer)
{
	r_size = uint4(OXTMin(p_size, uint64_t(UINT32_MAX)));
	return OXTMemoryAllocate(r_size, r_buffer);
}

static inline bool rle_buffer_is_full(uint4 p_size, uint4 p_used, uint4 p_longest_run)
{
	return p_size == UINT32_MAX && p_size - p_used < p_longest_run;
}

bool rle_true_encode(const uint4 *sptr, uint4 ssize, uint1 *&dptr, uint4 &dsize)
{
	// (At most a byte for every 127 pixels, and for two runs more than it takes for them all)
	static const uint4 kLongestRun = 1 + 127 * sizeof(uint4);
	uint4 osize;
	uint1 *destptr;
	if (!rle_new_buffer(uint64_t(ssize) + ssize / 127 + 2, osize, destptr))
		return false;
	const uint4 *eptr = sptr + ssize / sizeof(uint4);
	dsize = 0;
	uint2 run;
	do
	{
		if (rle_buffer_is_full(osize, dsize, kLongestRun))
		{
			OXTMemoryDeallocate(destptr);
			return OXTErrorThrowOutOfMemory();
		}

		run = 1;
		if (sptr < (eptr - 1) && *sptr == *(sptr + 1))
		{
			uint4 pixel = *sptr;
			while (++sptr < eptr && *sptr == pixel && run < 127)
				run++;
			destptr[dsize++] = run | 0x80;
			// pixels encoded as ARGB
			uint8_t t_r, t_g, t_b, t_a;
			OXTGPixelUnpackNative(pixel, t_r, t_g, t_b, t_a);
			destptr[dsize++] = t_a;
			destptr[dsize++] = t_r;
			destptr[dsize++] = t_g;
			destptr[dsize++] = t_b;
		}
		else
		{
			while (++sptr < (eptr - 1) && *sptr != *(sptr + 1) && run < 127)
				run++;
			destptr[dsize++] = (uint1)run;
			// move back to start of run
			sptr -= run;
			while (run--)
			{
				// pixels encoded as ARGB
				uint8_t t_r, t_g, t_b, t_a;
				OXTGPixelUnpackNative(*sptr++, t_r, t_g, t_b, t_a);
				destptr[dsize++] = t_a;
				destptr[dsize++] = t_r;
				destptr[dsize++] = t_g;
				destptr[dsize++] = t_b;
			}
		}
	}
	while (sptr < eptr);

	if (!OXTMemoryReallocate(destptr, dsize, dptr))
	{
		OXTMemoryDeallocate(destptr);
		return false;
	}

	return true;
}

// OXT-Beyond: this reads the byte after the last one (it compares the last
// byte with the next, as the first step of a run). Where several planes share
// one buffer that byte is the next plane's first, and it decides how a lone
// last byte is written (both ways decode to the same byte), so the comparison
// stays as it was. Every buffer passed here is allocated with one more byte,
// zeroed, so the last one is never read from past its end.
bool rle_run_encode(const uint1 *sptr, uint4 ssize, uint1 *&dptr, uint4 &dsize)
{
	static const uint4 kLongestRun = 1 + 127;
	uint4 osize;
	uint1 *destptr;
	if (!rle_new_buffer(uint64_t(ssize) + (ssize >> 1), osize, destptr))
		return false;

	const uint1 *eptr = sptr + ssize;
	dsize = 0;
	uint2 run;
	do
	{
		if (rle_buffer_is_full(osize, dsize, kLongestRun))
		{
			OXTMemoryDeallocate(destptr);
			return OXTErrorThrowOutOfMemory();
		}

		run = 1;
		if (*sptr == *(sptr + 1))
		{
			uint1 byte = *sptr;
			while (++sptr < eptr && *sptr == byte && run < 127)
				run++;
			destptr[dsize++] = run | 0x80;
			destptr[dsize++] = byte;
		}
		else
		{
			// MW-2008-02-05: [[ Bug 5232 ]] Crash when importing HC stack
			while (++sptr < eptr && ((sptr == eptr - 1) || *sptr != *(sptr + 1)) && run < 127)
				run++;
			destptr[dsize++] = (uint1)run;
			memcpy(&destptr[dsize], sptr - run, run);
			dsize += run;
		}
	}
	while (sptr < eptr);

	if (!OXTMemoryReallocate(destptr, dsize, dptr))
	{
		OXTMemoryDeallocate(destptr);
		return false;
	}

	return true;
}

bool rle_plane_encode(const uint8_t *sptr, uindex_t p_stride, uindex_t p_height, uint1 *&dptr, uint4 &dsize)
{
	// OXT-Beyond: the padded row length and the row counter were 16 bits.
	// A plane of a picture over 524,256 pixels wide (rows of 65,536 bytes
	// or more) lost its high bits here, so its rows were copied into a
	// buffer sized by what was left of the length, past its end: setting
	// the text of an image to a BMP that wide crashed the engine.
	uindex_t newbpl = (p_stride + 3) & 0xFFFFFFFC;
	if (newbpl == p_stride)
		return rle_run_encode(sptr, p_stride * p_height, dptr, dsize);
	else
	{
		uint1 *data = nil;
		// One byte more: rle_run_encode reads one past the end.
		if (!OXTMemoryNewArray(newbpl * p_height + 1, data))
			return false;
		uindex_t y;
		for (y = 0 ; y < p_height ; y++)
			memcpy(&data[y * newbpl], &sptr[y * p_stride], p_stride);
		bool t_success = rle_run_encode(data, newbpl * p_height, dptr, dsize);
		OXTMemoryDeleteArray(data);
		return t_success;
	}
}

//////////

// OXT-Beyond: where the data of a picture ends too early there is nothing in the rest of it.
//   (What the memory for it had been used for before was seen there)
bool rle_true_decode(const uint8_t *sptr, uindex_t ssize, uint32_t *dptr, uindex_t dsize)
{
	const uint1 *eptr = sptr + ssize;
	while (sptr < eptr)
	{
		bool t_repeat = (*sptr & 0x80) != 0;
		uint1 count = *sptr++ & 0x7F;
		uint32_t t_consumed = 4 * (t_repeat ? 1 : count);

		if (count * sizeof(uint32_t) > dsize || (size_t)(eptr - sptr) < t_consumed)
			return false;

		dsize -= count * sizeof(uint32_t);
		
		if (t_repeat)
		{
			// pixels encoded as ARGB
			uint32_t t_pixel;
			t_pixel = OXTGPixelPackNative(sptr[1], sptr[2], sptr[3], sptr[0]);
			while (count--)
				*dptr++ = t_pixel;
		}
		else
		{
			const uint8_t *t_src_ptr = sptr;
			while (count--)
			{
				*dptr++ = OXTGPixelPackNative(t_src_ptr[1], t_src_ptr[2], t_src_ptr[3], t_src_ptr[0]);
				t_src_ptr += 4;
			}
		}

		sptr += t_consumed;
	}

	OXTMemoryClear(dptr, dsize);
	return true;
}

// OXT-Beyond: (the same here)
bool rle_run_decode(const uint8_t *sptr, uindex_t ssize, uint8_t *dptr, uindex_t dsize)
{
	const uint1 *eptr = sptr + ssize;
	while (sptr < eptr)
	{
		bool t_repeat = (*sptr & 0x80) != 0;
		uint1 count = *sptr++ & 0x7F;
		uint8_t t_consumed = t_repeat ? 1 : count;

		if (count > dsize || (size_t)(eptr - sptr) < t_consumed)
			return false;

		if (t_repeat)
			memset((char *)dptr, *sptr, count);
		else
			memcpy(dptr, sptr, count);

		sptr += t_consumed;
		dptr += count;
		dsize -= count;
	}

	OXTMemoryClear(dptr, dsize);
	return true;
}

bool rle_plane_decode(uint1 *sptr, uint4 ssize, uindex_t p_stride, uindex_t p_height, uint8_t *p_dptr, uindex_t p_dsize)
{
	if (p_stride * p_height > p_dsize)
		return false;

	// OXT-Beyond: 16 bits here too, so rows that long were read from past
	// the end of the buffer they were decoded into.
	uindex_t newbpl = (p_stride + 3) & 0xFFFFFFFC;
	if (newbpl == p_stride)
		return rle_run_decode(sptr, ssize, p_dptr, p_dsize);
	else
	{
		uint8_t *t_data = nil;
		uindex_t t_size = newbpl * p_height;
		bool t_success;
		t_success = OXTMemoryAllocate(t_size, t_data) && rle_run_decode(sptr, ssize, t_data, t_size);
		if (t_success)
		{
			for (uindex_t y = 0 ; y < p_height ; y++)
				OXTMemoryCopy(&p_dptr[y * p_stride], &t_data[y * newbpl], p_stride);
		}
		OXTMemoryDeallocate(t_data);
		return t_success;
	}
}

////////////////////////////////////////////////////////////////////////////////

uint32_t OXTImagePlaneStride(uint32_t p_width)
{
	// pad plane masks to 4byte alignment to avoid re-alignment by rle_plane_encode
	return (((p_width + 7) / 8) + 3) & ~0x3;
}

// split color indexes into a series of 'mask' planes for each color
bool rle_split_planes(OXTImageIndexedBitmap *p_src, uindex_t t_first_plane, uindex_t p_plane_count, uint8_t *&r_planes, uindex_t &r_plane_stride)
{
	r_plane_stride = OXTImagePlaneStride(p_src->width);

	// OXT-Beyond: the size of the planes is 32-bit, and those of a tall,
	// narrow picture (a BMP one pixel wide and 600 million tall, which run
	// length encoding makes a file of a few bytes) are more than 4 GB
	// between them: the size wrapped round to a small buffer, which every
	// plane after the first was then written far past. Refuse them, as
	// OXTImageBitmapCreate refuses a bitmap of more than 4 GB.
	uint64_t t_plane_size_64 = uint64_t(r_plane_stride) * p_src->height;
	if (p_plane_count != 0 && t_plane_size_64 > (UINT32_MAX - 1) / p_plane_count)
		return false;
	uindex_t t_plane_size = uindex_t(t_plane_size_64);

	// OXT-Beyond: one byte more, zeroed, for rle_run_encode to read past the
	// last plane.
	if (!OXTMemoryNewArray(t_plane_size * p_plane_count + 1, r_planes))
		return false;

	uint8_t *t_src_ptr = p_src->data;
	uint8_t *t_dst_ptr = r_planes;
	for (uindex_t y = 0; y < p_src->height; y++)
	{
		uint32_t t_bit = 0x80;
		uint8_t *t_src_row = t_src_ptr;
		uint8_t *t_dst_row = t_dst_ptr;
		for (uindex_t x = 0; x < p_src->width; x++)
		{
			uint8_t t_index = *t_src_row++;
			if (t_index >= t_first_plane && t_index < t_first_plane + p_plane_count)
				t_dst_row[(t_index - t_first_plane) * t_plane_size] |= t_bit;

			t_bit >>= 1;
			if (t_bit == 0)
			{
				t_dst_row++;
				t_bit = 0x80;
			}
		}
		t_src_ptr += p_src->stride;
		t_dst_ptr += r_plane_stride;
	}

	return true;
}

static inline uint8_t rle_remap_transparent(uint8_t p_index, uindex_t p_last, uindex_t p_transparent)
{
	if (p_index == p_last)
	{
		if (p_last == p_transparent)
			return 0;
		return p_transparent;
	}
	return p_index;
}

bool OXTImageCompressRLE(OXTImageIndexedBitmap *p_indexed, OXTImageCompressedBitmap *&r_compressed)
{
	bool t_success = true;

	OXTImageCompressedBitmap *t_compressed = nil;

	bool t_has_transparency = OXTImageIndexedBitmapHasTransparency(p_indexed);

	uindex_t t_colors = p_indexed->palette_size;
	// if one of the colors is transparency, then we store it separately as a mask
	if (t_has_transparency)
		t_colors--;

	t_success = OXTImageCreateCompressedBitmap(F_RLE, t_compressed);

	if (t_success)
	{
		t_compressed->width = p_indexed->width;
		t_compressed->height = p_indexed->height;
		t_compressed->depth = 8;

		// IM-2014-09-10: [[ Bug 10703 ]] Special case handling of blank (fully transparent) images
		if (t_has_transparency && t_colors == 0)
		{
			// if the image is completely blank (has no color planes) then we need to create
			// a single blank color plane
			uint8_t *t_plane;
			t_plane = nil;
			
			uint32_t t_plane_stride, t_plane_size;
			t_plane_stride = OXTImagePlaneStride(p_indexed->width);
			t_plane_size = t_plane_stride * p_indexed->height;
			
			// create blank mask plane
			// OXT-Beyond: one byte more, for rle_run_encode to read.
			if (t_success)
				t_success = OXTMemoryNewArray(t_plane_size + 1, t_plane);
			
			if (t_success)
				t_success = OXTMemoryNewArray(1, t_compressed->planes) &&
				OXTMemoryNewArray(1, t_compressed->plane_sizes);
			
			// encode mask plane
			if (t_success)
				t_success = rle_plane_encode(t_plane, t_plane_stride, p_indexed->height, t_compressed->mask, t_compressed->mask_size);
			
			// copy encoded mask plane to 1st color plane
			if (t_success)
				t_success = OXTMemoryAllocateCopy(t_compressed->mask, t_compressed->mask_size, t_compressed->planes[0]);
			
			if (t_success)
			{
				t_compressed->plane_sizes[0] = t_compressed->mask_size;
				t_colors = 1;
			}
			
			OXTMemoryDeleteArray(t_plane);
		}
		else if (t_colors <= MAX_PLANES)
		{
			// separate color planes
			uint8_t *t_planes = nil;
			uindex_t t_plane_stride = 0;
			t_success = rle_split_planes(p_indexed, 0, p_indexed->palette_size, t_planes, t_plane_stride);

			uindex_t t_plane_size = t_plane_stride * p_indexed->height;
			if (t_success)
				t_success = OXTMemoryNewArray(p_indexed->palette_size, t_compressed->planes) &&
				OXTMemoryNewArray(p_indexed->palette_size, t_compressed->plane_sizes);

			if (t_success && t_has_transparency)
			{
				// invert transparency plane so 0 -> transparent, 1 -> opaque
				uint8_t *t_trans_plane = t_planes + t_plane_size * p_indexed->transparent_index;
				for (uindex_t i = 0; i < t_plane_size; i++)
					t_trans_plane[i] = ~t_trans_plane[i];
			}

			uint8_t *t_plane_ptr = t_planes;
			// compress planes
			for (uindex_t i = 0; t_success && i < p_indexed->palette_size; i++)
			{
				t_success = rle_plane_encode(t_plane_ptr, t_plane_stride, p_indexed->height, t_compressed->planes[i], t_compressed->plane_sizes[i]);
				t_plane_ptr += t_plane_size;
			}

			OXTMemoryDeleteArray(t_planes);

			// move transparency plane to mask
			// OXT-Beyond: only when the planes were made. When there was no
			// memory for them (a picture of hundreds of millions of pixels on
			// a smaller machine), there are none, and this read through nil.
			if (t_success && t_has_transparency)
			{
				t_compressed->mask = t_compressed->planes[p_indexed->transparent_index];
				t_compressed->mask_size = t_compressed->plane_sizes[p_indexed->transparent_index];

				// move last plane to fill gap left by transparency plane
				if (p_indexed->transparent_index != t_colors)
				{
					t_compressed->planes[p_indexed->transparent_index] = t_compressed->planes[t_colors];
					t_compressed->plane_sizes[p_indexed->transparent_index] = t_compressed->plane_sizes[t_colors];
				}
			}
		}
		else
		{
			uint8_t *t_data = nil;
			uindex_t t_data_size = 0;
			uindex_t t_stride;

			if (t_colors <= 16)
				// pack 2 4bit values into bytes
				t_stride = (p_indexed->width + 1) / 2;
			else
				t_stride = p_indexed->width;

			t_data_size = p_indexed->height * t_stride;
			// OXT-Beyond: one byte more, for rle_run_encode to read.
			t_success = OXTMemoryNewArray(t_data_size + 1, t_data);

			if (t_success)
			{
				uint8_t *t_dst_ptr = t_data;
				uint8_t *t_src_ptr = p_indexed->data;

				for (uindex_t y = 0; y < p_indexed->height; y++)
				{
					uint8_t *t_dst_row = t_dst_ptr;
					uint8_t *t_src_row = t_src_ptr;
					for (uindex_t x = 0; x < p_indexed->width; x++)
					{
						/* if the image has transparency, then we swap the transparency color
						with the last non-transparent color */
						uint8_t t_value = *t_src_row++;
						if (t_has_transparency)
							t_value = rle_remap_transparent(t_value, t_colors, p_indexed->transparent_index);
						*t_dst_row = t_value;

						if (t_colors <= 16 && ++x < p_indexed->width)
						{
							t_value = *t_src_row++;
							if (t_has_transparency)
								t_value = rle_remap_transparent(t_value, t_colors, p_indexed->transparent_index);
							*t_dst_row |= t_value << 4;
						}
						t_dst_row++;
					}
					t_dst_ptr += t_stride;
					t_src_ptr += p_indexed->stride;
				}

				// encode bytes
				t_success = rle_run_encode(t_data, t_data_size, t_compressed->data, t_compressed->size);
			}
			OXTMemoryDeleteArray(t_data);

			// OXT-Beyond: only when the colours were encoded; this set
			// t_success again, so a picture whose colours there was no memory
			// for came back as compressed, with no data.
			if (t_success && t_has_transparency)
			{
				// extract transparency plane & encode
				uint8_t *t_mask_plane = nil;
				uindex_t t_mask_plane_stride = 0;
				t_success = rle_split_planes(p_indexed, p_indexed->transparent_index, 1, t_mask_plane, t_mask_plane_stride);
				if (t_success)
				{
					// IM-2013-07-23: Invert bits of mask (split plane will produce transparent == 1, opaque == 0 bitmap)
					for (uint32_t i = 0; i < t_mask_plane_stride * p_indexed->height; i++)
						t_mask_plane[i] ^= 0xFF;
					t_success = rle_plane_encode(t_mask_plane, t_mask_plane_stride, p_indexed->height, t_compressed->mask, t_compressed->mask_size);
				}
				OXTMemoryDeleteArray(t_mask_plane);
			}
		}
	}

	// IM-2014-09-10: [[ Bug 10703 ]] Copy all palette colors (including transparent color)
	if (t_success)
		t_success = OXTMemoryAllocateCopy(p_indexed->palette, sizeof(OXTColor) * p_indexed->palette_size, t_compressed->colors);

	if (t_success)
	{
		t_compressed->color_count = t_colors;
		if (t_has_transparency && t_colors != p_indexed->transparent_index)
		{
			// IM-2014-09-10: [[ Bug 10703 ]] swap transparent color with the end color
			OXTColor t_color;
			t_color = t_compressed->colors[p_indexed->transparent_index];
			t_compressed->colors[p_indexed->transparent_index] = p_indexed->palette[p_indexed->palette_size - 1];
			t_compressed->colors[p_indexed->palette_size - 1] = t_color;
		}
	}

	if (t_success)
		r_compressed = t_compressed;
	else
		OXTImageFreeCompressedBitmap(t_compressed);

	return t_success;
}

bool OXTImageCompressRLE(OXTImageBitmap *p_bitmap, OXTImageCompressedBitmap *&r_compressed)
{
	bool t_success = true;

	OXTImageIndexedBitmap *t_indexed = nil;
	OXTImageCompressedBitmap *t_compressed = nil;

	// OXT-Beyond: a picture with no width or no height (a BMP, XPM or XWD
	// file can say so) has no pixels, and so no colors. A color count of 0
	// means that the data holds the colors, and there was no data: reading
	// the text of the image crashed the engine, or gave what was in memory,
	// and a stack saved with the image could not be opened again. Such a
	// picture is one color with an empty plane.
	if (p_bitmap->width == 0 || p_bitmap->height == 0)
	{
		t_success = OXTImageCreateCompressedBitmap(F_RLE, t_compressed) &&
			OXTMemoryNewArray(1, t_compressed->planes) &&
			OXTMemoryNewArray(1, t_compressed->plane_sizes) &&
			OXTMemoryNewArray(1, t_compressed->colors);
		if (t_success)
		{
			t_compressed->width = p_bitmap->width;
			t_compressed->height = p_bitmap->height;
			t_compressed->depth = 8;
			t_compressed->color_count = 1;
			r_compressed = t_compressed;
		}
		else
			OXTImageFreeCompressedBitmap(t_compressed);
		return t_success;
	}

	if (OXTImageConvertBitmapToIndexed(p_bitmap, false, t_indexed))
	{
		t_success = OXTImageCompressRLE(t_indexed, r_compressed);
		OXTImageFreeIndexedBitmap(t_indexed);
		return t_success;
	}

	t_success = OXTImageCreateCompressedBitmap(F_RLE, t_compressed);

	if (t_success)
	{
		t_compressed->width = p_bitmap->width;
		t_compressed->height = p_bitmap->height;

		t_compressed->depth = 32;

		t_success = rle_true_encode(p_bitmap->data, p_bitmap->height * p_bitmap->stride, t_compressed->data, t_compressed->size);
	}

	if (t_success && OXTImageBitmapHasTransparency(p_bitmap))
	{
		// align to 4 bytes so rle_plane_encode won't copy everything to a new buffer
		uindex_t t_mask_stride = (((p_bitmap->width + 7) / 8) + 3) & ~0x3;
		uint8_t *t_mask_data = nil;
		// OXT-Beyond: one byte more, for rle_run_encode to read.
		t_success = OXTMemoryNewArray(t_mask_stride * p_bitmap->height + 1, t_mask_data);
		if (t_success)
		{
			surface_extract_mask(p_bitmap->data, p_bitmap->stride, t_mask_data, t_mask_stride, p_bitmap->width, p_bitmap->height, 0);
			t_success = rle_plane_encode(t_mask_data, t_mask_stride, p_bitmap->height, t_compressed->mask, t_compressed->mask_size);
		}
		OXTMemoryDeleteArray(t_mask_data);
	}

	if (t_success)
		r_compressed = t_compressed;
	else
		OXTImageFreeCompressedBitmap(t_compressed);

	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

void OXTBitmapUnpackRow(uint8_t *p_dst, const uint8_t *p_src, uint32_t p_width, uint32_t p_depth, bool p_msb_first = true);
void surface_merge_with_mask(void *p_pixels, uint4 p_pixel_stride, void *p_mask, uint4 p_mask_stride, uint4 p_offset, uint4 p_width, uint4 p_height);

void OXTImageBitmapApplyPlane(OXTImageBitmap *p_dst, uint8_t *p_src, uindex_t p_src_stride, uint32_t p_value)
{
	uint8_t *t_src_ptr = p_src;
	uint8_t *t_dst_ptr = (uint8_t*)p_dst->data;

	for (uindex_t y = 0; y < p_dst->height; y++)
	{
		uint8_t *t_src_row = t_src_ptr;
		uint32_t *t_dst_row = (uint32_t*)t_dst_ptr;
		uint8_t t_byte = 0;
		uint8_t t_bit = 0;
		for (uindex_t x = 0; x < p_dst->width; x++)
		{
			if (t_bit == 0)
			{
				t_byte = *t_src_row++;
				t_bit = 0x80;
			}
			if (t_byte & t_bit)
				*t_dst_row = p_value;
			t_dst_row++;
			t_bit >>= 1;
		}
		t_src_ptr += p_src_stride;
		t_dst_ptr += p_dst->stride;
	}
}

bool OXTImageDecompressRLE(OXTImageCompressedBitmap *p_compressed, OXTImageBitmap *&r_bitmap)
{
	bool t_success = true;

	// don't expect more than 256 colors as there's no way in the current engine to generate such images
	OXTAssert(p_compressed->color_count <= 256);

	OXTImageBitmap *t_bitmap = nil;

	t_success = OXTImageBitmapCreate(p_compressed->width, p_compressed->height, t_bitmap);

	if (t_success)
	{
		if (p_compressed->color_count == 0)
			t_success = rle_true_decode(p_compressed->data, p_compressed->size, t_bitmap->data, t_bitmap->stride * t_bitmap->height);
		else if (p_compressed->color_count <= MAX_PLANES)
		{
			uint8_t *t_plane = nil;
			uindex_t t_stride = (((p_compressed->width + 7) / 8) + 3) & ~0x3;
			uindex_t t_plane_size = t_stride * p_compressed->height;

			// (A point can be in none of the planes, as the data of one can end too early)
			OXTImageBitmapClear(t_bitmap);

			t_success = OXTMemoryAllocate(t_plane_size, t_plane);
			for (uindex_t i = 0; t_success && i < p_compressed->color_count; i++)
			{
				t_success = rle_plane_decode(p_compressed->planes[i], p_compressed->plane_sizes[i], t_stride, p_compressed->height, t_plane, t_plane_size);
				if (t_success)
				{
					uint32_t t_pixel;
					t_pixel = OXTGPixelPackNative(
										   p_compressed->colors[i].red >> 8,
										   p_compressed->colors[i].green >> 8,
										   p_compressed->colors[i].blue >> 8,
										   255);

					OXTImageBitmapApplyPlane(t_bitmap, t_plane, t_stride, t_pixel);
				}
			}
			OXTMemoryDeallocate(t_plane);
		}
		else
		{
			uint8_t *t_indexed = nil;
			t_success = OXTMemoryNewArray(p_compressed->width * p_compressed->height, t_indexed);
			if (t_success)
			{
				uindex_t t_stride;
				if (p_compressed->color_count <= 16)
					t_stride = (p_compressed->width + 1) / 2;
				else
					t_stride = p_compressed->width;

				t_success = rle_run_decode(p_compressed->data, p_compressed->size, t_indexed, t_stride * p_compressed->height);
				if (t_success && p_compressed->color_count <= 16)
				{
					uindex_t t_height = p_compressed->height;
					uint8_t *t_src_ptr = t_indexed + t_stride * (t_height - 1);
					uint8_t *t_dst_ptr = t_indexed + p_compressed->width * (t_height - 1);
					while (t_height--)
					{
						OXTBitmapUnpackRow(t_dst_ptr, t_src_ptr, p_compressed->width, 4, false);
						t_src_ptr -= t_stride;
						t_dst_ptr -= p_compressed->width;
					}
				}
			}
			if (t_success)
			{
				uint8_t *t_src_ptr = t_indexed;
				uint8_t *t_dst_ptr = (uint8_t*)t_bitmap->data;
				for (uindex_t y = 0; y < p_compressed->height; y++)
				{
					uint32_t *t_dst_row = (uint32_t*)t_dst_ptr;
					for (uindex_t x = 0; x < p_compressed->width; x++)
					{
						uint8_t t_value = *t_src_ptr++;
						uint32_t t_pixel = 0;
						if (t_value < p_compressed->color_count)
						{
							t_pixel = OXTGPixelPackNative(
												   p_compressed->colors[t_value].red >> 8,
												   p_compressed->colors[t_value].green >> 8,
												   p_compressed->colors[t_value].blue >> 8,
												   255);
						}
						*t_dst_row++ = t_pixel;
					}
					t_dst_ptr += t_bitmap->stride;
				}
			}
			OXTMemoryDeleteArray(t_indexed);
		}
	}

	if (t_success)
	{
		if (p_compressed->mask != nil)
	{
		uint8_t *t_mask = nil;
		uindex_t t_mask_stride = (((p_compressed->width + 7) / 8) + 3) & ~0x3;
		uindex_t t_mask_size = t_mask_stride * p_compressed->height;

		t_success = OXTMemoryAllocate(t_mask_size, t_mask);
		if (t_success)
			t_success = rle_plane_decode(p_compressed->mask, p_compressed->mask_size, t_mask_stride, p_compressed->height, t_mask, t_mask_size);
		if (t_success)
			surface_merge_with_mask(t_bitmap->data, t_bitmap->stride, t_mask, t_mask_stride, 0, p_compressed->width, p_compressed->height);

		OXTMemoryDeallocate(t_mask);
		
			// update image transparency after merging with mask
			OXTImageBitmapCheckTransparency(t_bitmap);
		}
		else
		{
			// If no mask, set all pixels to full opacity
			OXTImageBitmapSetAlphaValue(t_bitmap, 0xFF);
		}
	}

	if (t_success)
		r_bitmap = t_bitmap;
	else
		OXTImageFreeBitmap(t_bitmap);

	return t_success;
}

////////////////////////////////////////////////////////////////////////////////
