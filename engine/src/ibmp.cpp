/* Copyright (C) 2003-2016 LiveCode Ltd.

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
#include "oxtio.h"
#include "util.h"
#include "globals.h"

#include "image.h"

#include "imageloader.h"

#include "uidc.h"

#if kOXTGPixelFormatNative == kOXTGPixelFormatBGRA
#define NATIVE_IMAGE_FORMAT EX_RAW_BGRA
#elif kOXTGPixelFormatNative == kOXTGPixelFormatRGBA
#define NATIVE_IMAGE_FORMAT EX_RAW_RGBA
#elif kOXTGPixelFormatNative == kOXTGPixelFormatARGB
#define NATIVE_IMAGE_FORMAT EX_RAW_ARGB
#elif kOXTGPixelFormatNative == kOXTGPixelFormatABGR
#define NATIVE_IMAGE_FORMAT EX_RAW_ABGR
#endif

////////////////////////////////////////////////////////////////////////////////

static inline uint32_t OXTImageDepth(uint32_t p_color_count)
{
	uint32_t t_depth = 1;
	// skip depths not a power of 2
	// OXT-Beyond: stop at 32. For a count above 65536 the depth went on
	// doubling past 32, where the shift below is undefined, and the loop
	// never ended (seen on x86-64): a BMP whose header gave such a count
	// hung the engine. Every count that ended before ends the same way.
	while (t_depth < 32 && p_color_count > (1U << t_depth))
		t_depth <<= 1;
	return t_depth;
}

////////////////////////////////////////////////////////////////////////////////

static inline uint32_t OXTBMPDepth(uint32_t p_color_count)
{
	uint32_t t_depth =  OXTImageDepth(p_color_count);
	// skip (unsupported?) 2-bpp depth
	if (t_depth == 2)
		t_depth = 4;
	return t_depth;
}

static inline uint32_t OXTBMPStride(uint32_t p_width, uint32_t p_depth)
{
	// rows are padded to a multiple of 4 bytes
	return ((p_width * p_depth + 31) & ~0x1F ) / 8;
}

// OXT-Beyond: OXTBMPStride for a width and a depth that come from a file. The
// bits of a very wide row (134 million pixels of 32 bits, say) do not fit in
// 32 bits: the length wrapped round to a few bytes, and the engine crashed
// reading the pixels of the row from a buffer of that length. Such a file is
// refused: its rows would be half a gigabyte each.
static bool OXTBMPReadStride(uint32_t p_width, uint32_t p_depth, uint32_t &r_stride)
{
	if (uint64_t(p_width) * p_depth > UINT32_MAX - 31)
		return false;

	r_stride = OXTBMPStride(p_width, p_depth);
	return true;
}

// The numbers in a BMP file have their lowest byte first, unlike those that IO_read_uint4
// and the others are for.
static IO_stat bmp_read_uint4(uint32_t *r_value, IO_handle p_stream)
{
	IO_stat t_stat = OXTS_readfixed(r_value, sizeof(uint32_t), p_stream);
	if (t_stat != IO_ERROR)
		*r_value = OXTSwapIntLittleToHost(*r_value);
	return t_stat;
}

static IO_stat bmp_read_uint2(uint16_t *r_value, IO_handle p_stream)
{
	IO_stat t_stat = OXTS_readfixed(r_value, sizeof(uint16_t), p_stream);
	if (t_stat != IO_ERROR)
		*r_value = OXTSwapIntLittleToHost(*r_value);
	return t_stat;
}

static IO_stat bmp_write_uint4(uint32_t p_value, IO_handle p_stream)
{
	p_value = OXTSwapIntHostToLittle(p_value);
	return OXTS_write(&p_value, sizeof(uint32_t), 1, p_stream);
}

static IO_stat bmp_write_uint2(uint16_t p_value, IO_handle p_stream)
{
	p_value = OXTSwapIntHostToLittle(p_value);
	return OXTS_write(&p_value, sizeof(uint16_t), 1, p_stream);
}

////////////////////////////////////////////////////////////////////////////////

static void OXTBitmapPackRow(uint8_t *p_dst, const uint8_t *p_src, uint32_t p_width, uint32_t p_depth, bool p_msb_first = true)
{
	//uint32_t t_pixel_mask = (1 << p_depth) - 1;
	const uint8_t *t_src_row = p_src;
	uint8_t *t_dst_row = p_dst;

	uint32_t t_first_shift, t_last_shift;
	uint32_t t_current_shift;
	int32_t t_shift_adjust;

	if (p_msb_first)
	{
		t_first_shift = 8 - p_depth;
		t_last_shift = 0;
		t_shift_adjust = -(int32_t)p_depth;
	}
	else
	{
		t_first_shift = 0;
		t_last_shift = 8 - p_depth;
		t_shift_adjust = p_depth;
	}

	t_current_shift = t_first_shift;

	uint8_t t_byte = 0;
	while (p_width--)
	{
		t_byte |= *t_src_row++ << t_current_shift;
		if (t_current_shift == t_last_shift)
		{
			*t_dst_row++ = t_byte;
			t_byte = 0;
			t_current_shift = t_first_shift;
		}
		else
			t_current_shift += t_shift_adjust;
	}
	if (t_current_shift != t_first_shift)
		*t_dst_row = t_byte;
}

void OXTBitmapUnpackRow(uint8_t *p_dst, const uint8_t *p_src, uint32_t p_width, uint32_t p_depth, bool p_msb_first = true)
{
	if (p_width == 0)
		return;

	//uint32_t t_pixel_mask = (1 << p_depth) - 1;
	const uint8_t *t_src_row = p_src;
	uint8_t *t_dst_row = p_dst;

	uint8_t t_pixel_mask;
	uint32_t t_first_shift, t_last_shift;
	uint32_t t_current_shift;
	int32_t t_shift_adjust;

	if (!p_msb_first)
	{
		t_first_shift = 8 - p_depth;
		t_last_shift = 0;
		t_shift_adjust = -(int32_t)p_depth;
	}
	else
	{
		t_first_shift = 0;
		t_last_shift = 8 - p_depth;
		t_shift_adjust = p_depth;
	}

	t_dst_row += p_width - 1;
	uindex_t t_pixels_per_byte = 8 / p_depth;
	uindex_t t_src_bytes = (p_width + t_pixels_per_byte - 1) / t_pixels_per_byte;
	uindex_t t_remainder = p_width % t_pixels_per_byte;
	t_src_row += t_src_bytes - 1;

	t_pixel_mask = (1 << p_depth) - 1;
	t_current_shift = t_last_shift;

	uint8_t t_byte = 0;
	if (t_remainder != 0)
	{
		t_byte = *t_src_row--;
		t_current_shift = t_last_shift - t_shift_adjust * t_remainder;
	}

	while (p_width--)
	{
		if (t_current_shift == t_last_shift)
		{
			t_byte = *t_src_row--;
			t_current_shift = t_first_shift;
		}
		else
			t_current_shift += t_shift_adjust;

		*t_dst_row-- = (t_byte >> t_current_shift) & t_pixel_mask;
	}
}

template <Export_format FSrc, Export_format FDst>
static void OXTBitmapConvertRow(uint8_t *p_dst, const uint8_t *p_src, uint32_t p_width)
{
	while (p_width--)
	{
		uint8_t a, r, g, b;
		switch (FSrc)
		{
		case EX_RAW_RGBA:
			r = *p_src++;
			g = *p_src++;
			b = *p_src++;
			a = *p_src++;
			break;
		case EX_RAW_BGRA:
			b = *p_src++;
			g = *p_src++;
			r = *p_src++;
			a = *p_src++;
			break;
		case EX_RAW_ARGB:
			a = *p_src++;
			r = *p_src++;
			g = *p_src++;
			b = *p_src++;
			break;
		case EX_RAW_ABGR:
			a = *p_src++;
			b = *p_src++;
			g = *p_src++;
			r = *p_src++;
			break;
		case EX_RAW_RGB:
			r = *p_src++;
			g = *p_src++;
			b = *p_src++;
			a = 0xFF;
			break;
		case EX_RAW_BGR:
			b = *p_src++;
			g = *p_src++;
			r = *p_src++;
			a = 0xFF;
			break;
		case EX_RAW_BGRX:
			b = *p_src++;
			g = *p_src++;
			r = *p_src++;
			a = 0xFF;
			p_src++;
			break;
		case EX_RAW_GRAY:
			r = g = b = *p_src++;
			a = 0xFF;
			break;
		}

		switch (FDst)
		{
		case EX_RAW_RGBA:
			*p_dst++ = r;
			*p_dst++ = g;
			*p_dst++ = b;
			*p_dst++ = a;
			break;
		case EX_RAW_BGRA:
			*p_dst++ = b;
			*p_dst++ = g;
			*p_dst++ = r;
			*p_dst++ = a;
			break;
		case EX_RAW_ARGB:
			*p_dst++ = a;
			*p_dst++ = r;
			*p_dst++ = g;
			*p_dst++ = b;
			break;
		case EX_RAW_ABGR:
			*p_dst++ = a;
			*p_dst++ = b;
			*p_dst++ = g;
			*p_dst++ = r;
			break;
		case EX_RAW_RGB:
			*p_dst++ = r;
			*p_dst++ = g;
			*p_dst++ = b;
			break;
		case EX_RAW_BGR:
			*p_dst++ = b;
			*p_dst++ = g;
			*p_dst++ = r;
			break;
		case EX_RAW_BGRX:
			*p_dst++ = b;
			*p_dst++ = g;
			*p_dst++ = r;
			*p_dst++ = 0;
			break;
		case EX_RAW_GRAY:
			// simple averaging
			*p_dst++ = ((r + g + b) * a) / (0xFF * 3);
			break;
		}
	}
}

template <Export_format FDst>
static void OXTBitmapConvertRow(uint8_t *p_dst, const uint32_t *p_src, uint32_t p_width)
{
	OXTBitmapConvertRow<NATIVE_IMAGE_FORMAT, FDst>(p_dst, (uint8_t*)p_src, p_width);
}

bool OXTImageEncodeBMP(OXTImageBitmap *p_bitmap, IO_handle p_stream, uindex_t &r_bytes_written)
{
	bool t_success = true;

	OXTImageIndexedBitmap *t_indexed = nil;

	uindex_t t_width = p_bitmap->width;
	uindex_t t_height = p_bitmap->height;

	uint32_t t_depth = 0;
	uint32_t t_color_count = 0;

	if (OXTImageConvertBitmapToIndexed(p_bitmap, false, t_indexed))
	{
		t_depth = OXTBMPDepth(t_indexed->palette_size);
		t_color_count = t_indexed->palette_size;
	}
	else
		t_depth = 24;

	uint32_t t_stride = OXTBMPStride(t_width, t_depth);
	uint32_t t_data_size = t_stride * t_height;
	uint32_t t_header_size = 14 + 40;
	uint32_t t_data_offset = t_header_size + t_color_count * 4;
	uint32_t t_size = t_data_offset + t_data_size;
	uint32_t t_reserved_32 = 0;

	// write BMP file header
	t_success = (IO_NORMAL == IO_write("BM", 1, 2, p_stream)) &&
		(IO_NORMAL == bmp_write_uint4(t_size, p_stream)) &&
		(IO_NORMAL == bmp_write_uint4(t_reserved_32, p_stream)) &&
		(IO_NORMAL == bmp_write_uint4(t_data_offset, p_stream));
	// write V3 DIB header
	if (t_success)
		t_success = (IO_NORMAL == bmp_write_uint4(40, p_stream)) &&
		(IO_NORMAL == bmp_write_uint4(t_width, p_stream)) &&
		(IO_NORMAL == bmp_write_uint4(t_height, p_stream)) &&
		(IO_NORMAL == bmp_write_uint2(1, p_stream)) &&
		(IO_NORMAL == bmp_write_uint2(t_depth, p_stream)) &&
		(IO_NORMAL == bmp_write_uint4(0, p_stream)) &&
		(IO_NORMAL == bmp_write_uint4(t_data_size, p_stream)) &&
		(IO_NORMAL == bmp_write_uint4(0, p_stream)) &&
		(IO_NORMAL == bmp_write_uint4(0, p_stream)) &&
		(IO_NORMAL == bmp_write_uint4(t_color_count, p_stream)) &&
		(IO_NORMAL == bmp_write_uint4(0, p_stream));

	uint8_t *t_row_buffer = nil;

	if (t_success)
		t_success = OXTMemoryNewArray(t_stride, t_row_buffer);

	if (t_indexed != nil)
	{
		// write color table
		for (uint32_t i = 0; t_success && i < t_color_count; i++)
		{
			uint8_t t_color[4];
			t_color[0] = t_indexed->palette[i].blue >> 8;
			t_color[1] = t_indexed->palette[i].green >> 8;
			t_color[2] = t_indexed->palette[i].red >> 8;
			t_color[3] = 0;
			t_success = IO_NORMAL == IO_write(t_color, sizeof(uint8_t), 4, p_stream);
		}

		// bmp row order is bottom to top, so point to last row
		uint8_t *t_src_ptr = (uint8_t*)t_indexed->data + (t_height - 1) * t_indexed->stride;
		while (t_success && t_src_ptr >= t_indexed->data)
		{
			OXTBitmapPackRow(t_row_buffer, t_src_ptr, t_width, t_depth);
			t_success = IO_NORMAL == IO_write(t_row_buffer, sizeof(uint8_t), t_stride, p_stream);
			t_src_ptr -= t_indexed->stride;
		}
	}
	else
	{
		// bmp row order is bottom to top, so point to last row
		uint8_t *t_src_ptr = (uint8_t*)p_bitmap->data + (t_height - 1) * p_bitmap->stride;
		while (t_success && t_src_ptr >= (uint8_t*)p_bitmap->data)
		{
			OXTBitmapConvertRow<EX_RAW_BGR>(t_row_buffer, (uint32_t*)t_src_ptr, t_width);
			t_success = IO_NORMAL == IO_write(t_row_buffer, sizeof(uint8_t), t_stride, p_stream);
			t_src_ptr -= p_bitmap->stride;
		}
	}

	OXTImageFreeIndexedBitmap(t_indexed);
	OXTMemoryDeleteArray(t_row_buffer);

	if (t_success)
		r_bytes_written = t_size;

	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

#define BMP_FILE_TYPE_BMP ('BM')
#define BMP_FILE_TYPE_OS2_BMP ('BA')
#define BMP_FILE_TYPE_OS2_COLOR_ICON ('CI')
#define BMP_FILE_TYPE_OS2_COLOR_POINTER ('CP')
#define BMP_FILE_TYPE_OS2_ICON ('IC')
#define BMP_FILE_TYPE_OS2_POINTER ('PT')

// IM-2013-08-16: [[ Bugfix 10278 ]] Add support for reading RLE compressed BMP images
#define BMP_COMPRESSION_RGB (0)
#define BMP_COMPRESSION_RLE8 (1)
#define BMP_COMPRESSION_RLE4 (2)
#define BMP_COMPRESSION_BITFIELDS (3)

#define BMP_FILE_HEADER_SIZE (14)

#define BMP_BITMAPCOREHEADER_SIZE (12)
#define BMP_BITMAPINFOHEADER_SIZE (40)
#define BMP_BITMAPV2INFOHEADER_SIZE (52)
#define BMP_BITMAPV3INFOHEADER_SIZE (56)
#define BMP_BITMAPV4HEADER_SIZE (108)
#define BMP_BITMAPV5HEADER_SIZE (124)

typedef struct _mcbitmapheader
{
	uint32_t header_size;
	uint32_t width;
	uint32_t height;
	uint16_t color_planes;
	uint16_t bits_per_pixel;
	uint32_t compression;
	uint32_t image_size;
	uint32_t hres;
	uint32_t vres;
	uint32_t color_count;
	uint32_t important_color_count;
	uint32_t red_mask;
	uint32_t green_mask;
	uint32_t blue_mask;
	uint32_t alpha_mask;
} OXTBitmapHeader;

bool bmp_read_file_header(IO_handle p_stream, uindex_t &x_bytes_read, uint16_t &r_file_type, uint32_t &r_file_size, uint16_t &r_reserved_1, uint16_t &r_reserved_2, uint32_t &r_image_offset)
{
	bool t_success = true;

	t_success = IO_NORMAL == bmp_read_uint2(&r_file_type, p_stream) &&
		IO_NORMAL == bmp_read_uint4(&r_file_size, p_stream) &&
		IO_NORMAL == bmp_read_uint2(&r_reserved_1, p_stream) &&
		IO_NORMAL == bmp_read_uint2(&r_reserved_2, p_stream) &&
		IO_NORMAL == bmp_read_uint4(&r_image_offset, p_stream);

	if (t_success)
		x_bytes_read += BMP_FILE_HEADER_SIZE;
	return t_success;
}

bool bmp_read_dib_header(IO_handle p_stream, uindex_t &x_bytes_read, OXTBitmapHeader &r_header, bool &r_is_os2)
{
	bool t_success = true;

	OXTMemoryClear(&r_header, sizeof(OXTBitmapHeader));

	t_success = IO_NORMAL == bmp_read_uint4(&r_header.header_size, p_stream);
	if (t_success)
	{
		switch (r_header.header_size)
		{
		case BMP_BITMAPINFOHEADER_SIZE:
		case BMP_BITMAPV2INFOHEADER_SIZE:
		case BMP_BITMAPV3INFOHEADER_SIZE:
		case BMP_BITMAPV4HEADER_SIZE:
		case BMP_BITMAPV5HEADER_SIZE:
			{
				// Windows BITMAPINFOHEADER
				if (t_success)
					t_success = IO_NORMAL == bmp_read_uint4(&r_header.width, p_stream) &&
					IO_NORMAL == bmp_read_uint4(&r_header.height, p_stream) &&

					IO_NORMAL == bmp_read_uint2(&r_header.color_planes, p_stream) &&
					IO_NORMAL == bmp_read_uint2(&r_header.bits_per_pixel, p_stream) &&
					IO_NORMAL == bmp_read_uint4(&r_header.compression, p_stream) &&
					IO_NORMAL == bmp_read_uint4(&r_header.image_size, p_stream) &&
					IO_NORMAL == bmp_read_uint4(&r_header.hres, p_stream) &&
					IO_NORMAL == bmp_read_uint4(&r_header.vres, p_stream) &&
					IO_NORMAL == bmp_read_uint4(&r_header.color_count, p_stream) &&
					IO_NORMAL == bmp_read_uint4(&r_header.important_color_count, p_stream);

				if (r_header.header_size >= BMP_BITMAPV2INFOHEADER_SIZE)
				{
					// Windows BITMAPINFOHEADER + rgb bitfield masks
					if (t_success)
						t_success = IO_NORMAL == bmp_read_uint4(&r_header.red_mask, p_stream) &&
						IO_NORMAL == bmp_read_uint4(&r_header.green_mask, p_stream) &&
						IO_NORMAL == bmp_read_uint4(&r_header.blue_mask, p_stream);
				}

				if (r_header.header_size >= BMP_BITMAPV3INFOHEADER_SIZE)
				{
					// Windows BITMAPV2INFOHEADER + alpha bitfield mask
					if (t_success)
						t_success = IO_NORMAL == bmp_read_uint4(&r_header.alpha_mask, p_stream);
				}

				if (r_header.header_size >= BMP_BITMAPV4HEADER_SIZE)
				{
					// Windows BITMAPV3INFOHEADER + color space type & gamma
					/* OVERHAUL - REVISIT - apply colorspace info to decoded bitmap */
					/* UNIMPLEMENTED - skip to end of header */
					if (t_success)
						t_success = IO_NORMAL == OXTS_seek_cur(p_stream, r_header.header_size - BMP_BITMAPV3INFOHEADER_SIZE);
				}
			}

			t_success &= r_header.color_planes == 1;
			if (t_success)
				r_is_os2 = false;

			break;

		case BMP_BITMAPCOREHEADER_SIZE:
			{
				// OS/2 BITMAPCOREHEADER
				uint16_t t_width, t_height;
				t_success = IO_NORMAL == bmp_read_uint2(&t_width, p_stream) &&
					IO_NORMAL == bmp_read_uint2(&t_height, p_stream) &&
					IO_NORMAL == bmp_read_uint2(&r_header.color_planes, p_stream) &&
					IO_NORMAL == bmp_read_uint2(&r_header.bits_per_pixel, p_stream);
				t_success &= r_header.color_planes == 1;
				if (t_success)
				{
					r_header.width = t_width;
					r_header.height = t_height;
					r_header.compression = BMP_COMPRESSION_RGB;
					r_header.color_count = 0;
					r_header.image_size = t_height * OXTBMPStride(t_width, 24);
					r_is_os2 = true;
				}
			}
			break;

		default:
			t_success = false;
			break;
		}
	}

	if (t_success)
		x_bytes_read += r_header.header_size;

	return t_success;
}

bool bmp_read_color_table(IO_handle p_stream, uindex_t &x_bytes_read, uint32_t p_color_count, uint32_t p_depth, bool p_is_os2, uint32_t *&r_color_table)
{
	bool t_success = true;

	// OXT-Beyond: the colour count comes from the file. Above 65536 colours
	// (a table for 16 bits a pixel, more than a BMP of 8 bits or fewer can
	// use) the table size below overflowed, and finding the depth for it
	// hung the engine, so no such file loaded: refuse it.
	if (p_color_count > 65536)
		return false;

	uint32_t *t_color_table = nil;
	// color table may be larger than color count in case of invalid image data
	uindex_t t_table_size = 1 << OXTBMPDepth(p_color_count);
	// OXT-Beyond: and as large as the indices a pixel of the bitmap's depth
	// can hold. A BMP of 8 bits a pixel with two colours had a table of two,
	// and a pixel of 200 was read from past its end; a colour the file does
	// not give is 0 (transparent) now, as the table is cleared.
	if (p_depth <= 8 && t_table_size < (1U << p_depth))
		t_table_size = 1U << p_depth;
	t_success = OXTMemoryNewArray(t_table_size, t_color_table);

	uint32_t *t_dst_ptr = t_color_table;
	uint8_t t_color[4];
	uindex_t t_color_size = p_is_os2 ? 3 : 4;

	for (uindex_t i = 0; t_success && i < p_color_count; i++)
	{
		uindex_t t_byte_count = t_color_size;
		t_success = IO_NORMAL == OXTS_readfixed(t_color, t_byte_count * sizeof(uint8_t), p_stream);
		OXTBitmapConvertRow<EX_RAW_RGB, NATIVE_IMAGE_FORMAT>((uint8_t*)t_dst_ptr, t_color, 1);
		*t_dst_ptr++ = OXTGPixelPackNative(t_color[2], t_color[1], t_color[0], 255);
	}

	if (t_success)
	{
		r_color_table = t_color_table;
		x_bytes_read += p_color_count * t_color_size;
	}
	else
		OXTMemoryDeleteArray(t_color_table);

	return t_success;
}

// IM-2013-08-16: [[ Bugfix 10278 ]] Add support for reading RLE compressed BMP images
bool bmp_read_rle4_image(IO_handle p_stream, uindex_t &x_bytes_read, OXTImageBitmap *p_bitmap, uint32_t *p_color_table, uindex_t p_color_count, bool p_topdown)
{
	bool t_success;
	t_success = true;
	
	bool t_end_bitmap;
	t_end_bitmap = false;
	
	uint32_t x, y;
	x = y = 0;
	
	while (t_success && !t_end_bitmap)
	{
		uint8_t t_count, t_value;
		t_success = IO_NORMAL == IO_read_uint1(&t_count, p_stream);
		if (t_success)
			t_success = IO_NORMAL == IO_read_uint1(&t_value, p_stream);
		if (t_success)
		{
			x_bytes_read += 2;
			if (t_count > 0)
			{
				// encoded mode
				uint8_t t_upper, t_lower;
				t_upper = t_value >> 4;
				t_lower = t_value & 0x0F;
				
				for (uint32_t i = 0; i < t_count; i++)
				{
					uint8_t t_index;
					t_index = ((i & 0x1) == 0) ? t_upper : t_lower;
					
					if (t_index < p_color_count && x < p_bitmap->width && y < p_bitmap->height)
						OXTImageBitmapSetPixel(p_bitmap, x, p_topdown ? y : (p_bitmap->height - 1 - y), p_color_table[t_index]);
					x++;
				}
			}
			else if (t_value == 0)
			{
				// end-of-line escape
				x = 0;
				y++;
			}
			else if (t_value == 1)
			{
				// end-of-bitmap escape
				t_end_bitmap = true;
			}
			else if (t_value == 2)
			{
				// delta escape
				uint8_t t_dx, t_dy;
				t_success = IO_NORMAL == IO_read_uint1(&t_dx, p_stream);
				if (t_success)
					t_success = IO_NORMAL == IO_read_uint1(&t_dy, p_stream);
				if (t_success)
				{
					x_bytes_read += 2;
					x += t_dx;
					y += t_dy;
				}
			}
			else
			{
				// absolute mode
				uint8_t t_byte, t_upper;
				uint8_t t_lower = 0;
				
				uint8_t t_run_buffer[128];
				uint32_t t_run_bytes;
				t_run_bytes = (t_value + 1) / 2;
				t_run_bytes = (t_run_bytes + 1) & ~0x1;
				
				t_success = IO_NORMAL == OXTS_readfixed(t_run_buffer, t_run_bytes, p_stream);
				
				if (t_success)
					x_bytes_read += t_run_bytes;
				
				for (uint32_t i = 0; t_success && i < t_value; i++)
				{
					if ((i & 0x1) == 0)
					{
						t_byte = t_run_buffer[i / 2];
						t_upper = t_byte >> 4;
						t_lower = t_byte & 0x0F;
					}
					
					uint8_t t_index;
					t_index = ((i & 0x1) == 0) ? t_upper : t_lower;
					
					if (t_index < p_color_count && x < p_bitmap->width && y < p_bitmap->height)
						OXTImageBitmapSetPixel(p_bitmap, x, p_topdown ? y : (p_bitmap->height - 1 - y), p_color_table[t_index]);
					x++;
				}
			}
		}
	}
	
	return t_success;
}

// IM-2013-08-16: [[ Bugfix 10278 ]] Add support for reading RLE compressed BMP images
bool bmp_read_rle8_image(IO_handle p_stream, uindex_t &x_bytes_read, OXTImageBitmap *p_bitmap, uint32_t *p_color_table, uindex_t p_color_count, bool p_topdown)
{
	bool t_success;
	t_success = true;
	
	bool t_end_bitmap;
	t_end_bitmap = false;
	
	uint32_t x, y;
	x = y = 0;
	
	while (t_success && !t_end_bitmap)
	{
		uint8_t t_count, t_value;
		t_success = IO_NORMAL == IO_read_uint1(&t_count, p_stream);
		if (t_success)
			t_success = IO_NORMAL == IO_read_uint1(&t_value, p_stream);
		if (t_success)
		{
			x_bytes_read += 2;
			if (t_count > 0)
			{
				// encoded mode
				for (uint32_t i = 0; i < t_count; i++)
				{
					uint8_t t_index;
					t_index = t_value;
					
					if (t_index < p_color_count && x < p_bitmap->width && y < p_bitmap->height)
						OXTImageBitmapSetPixel(p_bitmap, x, p_topdown ? y : (p_bitmap->height - 1 - y), p_color_table[t_index]);
					x++;
				}
			}
			else if (t_value == 0)
			{
				// end-of-line escape
				x = 0;
				y++;
			}
			else if (t_value == 1)
			{
				// end-of-bitmap escape
				t_end_bitmap = true;
			}
			else if (t_value == 2)
			{
				// delta escape
				uint8_t t_dx, t_dy;
				t_success = IO_NORMAL == IO_read_uint1(&t_dx, p_stream);
				if (t_success)
					t_success = IO_NORMAL == IO_read_uint1(&t_dy, p_stream);
				if (t_success)
				{
					x_bytes_read += 2;
					x += t_dx;
					y += t_dy;
				}
			}
			else
			{
				// absolute mode
				uint8_t t_run_buffer[256];
				uint32_t t_run_bytes;
				t_run_bytes = (t_value + 1) & ~0x1;
				
				t_success = IO_NORMAL == OXTS_readfixed(t_run_buffer, t_run_bytes, p_stream);
				
				if (t_success)
					x_bytes_read += t_run_bytes;
				
				for (uint32_t i = 0; t_success && i < t_value; i++)
				{
					uint8_t t_index;
					t_index = t_run_buffer[i];
					
					if (t_index < p_color_count && x < p_bitmap->width && y < p_bitmap->height)
						OXTImageBitmapSetPixel(p_bitmap, x, p_topdown ? y : (p_bitmap->height - 1 - y), p_color_table[t_index]);
					x++;
				}
			}
		}
	}
	
	return t_success;
}

bool bmp_read_image(IO_handle p_stream, uindex_t &x_bytes_read, OXTImageBitmap *p_bitmap, uindex_t p_depth, uint32_t *p_color_table, uindex_t p_color_count, bool p_top_down)
{
	bool t_success = true;

	// OXT-Beyond: with no width there is nothing to read, but there may be
	// billions of rows of it, which took minutes to go through.
	if (p_bitmap->width == 0 || p_bitmap->height == 0)
		return true;

	uindex_t t_src_stride = 0;
	if (!OXTBMPReadStride(p_bitmap->width, p_depth, t_src_stride))
		return false;
	uint8_t *t_src_buffer = nil;
	uint8_t *t_dst_ptr = (uint8_t*)p_bitmap->data;

	// OXT-Beyond: a depth that is not 24 is read as 32, four bytes a pixel.
	// One that no BMP has (12, say) gives rows shorter than that, and the
	// rest of the pixels were read from past the end of the buffer: they are
	// black now.
	uint32_t t_row_pixels = p_bitmap->width;
	if (p_depth > 8 && p_depth != 24)
		t_row_pixels = OXTMin(t_row_pixels, t_src_stride / 4);

	uint32_t t_pixel_mask, t_first_shift;

	if (p_depth <= 8)
	{
		t_pixel_mask = (1 << p_depth) - 1;
		t_first_shift = 8 - p_depth;
	}

	if (!p_top_down)
		t_dst_ptr += (p_bitmap->height - 1) * p_bitmap->stride;

	// OXT-Beyond: not cleared, as every row is read before it is used: of a
	// damaged file's row of gigabytes there may be nothing to read.
	t_success = OXTMemoryAllocate(t_src_stride, t_src_buffer);

	for (uindex_t y = 0; t_success && y < p_bitmap->height; y++)
	{
		t_success = IO_NORMAL == OXTS_readfixed(t_src_buffer, t_src_stride, p_stream);
		if (t_success)
		{
			if (p_depth <= 8)
			{
				uint8_t *t_src_row = t_src_buffer;
				uint32_t *t_dst_row = (uint32_t*)t_dst_ptr;
				
				uint32_t t_current_shift = t_first_shift;
				
                for (uint32_t x = 0; x < p_bitmap->width; x++)
				{
					*t_dst_row++ = p_color_table[(*t_src_row >> t_current_shift) & t_pixel_mask];
					if (t_current_shift == 0)
					{
						t_src_row++;
						t_current_shift = t_first_shift;
					}
					else
						t_current_shift -= p_depth;
				}
			}
			else
			{
				if (p_depth == 24)
					OXTBitmapConvertRow<EX_RAW_BGR, NATIVE_IMAGE_FORMAT>(t_dst_ptr, t_src_buffer, t_row_pixels);
				else
					OXTBitmapConvertRow<EX_RAW_BGRX, NATIVE_IMAGE_FORMAT>(t_dst_ptr, t_src_buffer, t_row_pixels);

				for (uint32_t x = t_row_pixels; x < p_bitmap->width; x++)
					((uint32_t*)t_dst_ptr)[x] = OXTGPixelPackNative(0, 0, 0, 255);
			}
		}

		if (p_top_down)
			t_dst_ptr += p_bitmap->stride;
		else
			t_dst_ptr -= p_bitmap->stride;
	}

	if (t_success)
		x_bytes_read += t_src_stride * p_bitmap->height;

	OXTMemoryDeallocate(t_src_buffer);

	return t_success;
}

static uint32_t bmp_mask_to_shift(uint32_t t_mask)
{
	// A mask without a bit has no colour behind it. (Shifting by all 32 bits, as this said
	// before, is not defined.)
	if (t_mask == 0)
		return 0;

	uint32_t t_shift = 0;
	while (((t_mask >> t_shift) & 1) == 0)
		t_shift++;

	return t_shift;
}

static void bmp_convert_bitfield_row(uint32_t *p_dst, const uint8_t *p_src, uint32_t p_width, uint32_t p_depth, uint32_t p_a_mask, uint32_t p_r_mask, uint32_t p_g_mask, uint32_t p_b_mask)
{
	uint32_t t_a_shift, t_r_shift, t_g_shift, t_b_shift;
	uint32_t t_a_max, t_r_max, t_g_max, t_b_max;
	t_a_shift = bmp_mask_to_shift(p_a_mask);
	t_r_shift = bmp_mask_to_shift(p_r_mask);
	t_g_shift = bmp_mask_to_shift(p_g_mask);
	t_b_shift = bmp_mask_to_shift(p_b_mask);

	t_a_max = p_a_mask >> t_a_shift;
	t_r_max = p_r_mask >> t_r_shift;
	t_g_max = p_g_mask >> t_g_shift;
	t_b_max = p_b_mask >> t_b_shift;

	if (t_a_max == 0)
		t_a_max = 1;
	if (t_r_max == 0)
		t_r_max = 1;
	if (t_g_max == 0)
		t_g_max = 1;
	if (t_b_max == 0)
		t_b_max = 1;

	while (p_width--)
	{
		uint32_t t_src_val = 0;
		for (uint32_t i = p_depth; i > 0; i -= 8)
			t_src_val |= (*p_src++) << (p_depth - i);

		uint8_t a, r, g, b;

		if (p_a_mask == 0)
			a = 0xFF;
		else
		{
			a = (t_src_val & p_a_mask) >> t_a_shift;
			a = (a * 0xFF) / t_a_max;
		}

		r = (t_src_val & p_r_mask) >> t_r_shift;
		g = (t_src_val & p_g_mask) >> t_g_shift;
		b = (t_src_val & p_b_mask) >> t_b_shift;

		r = (r * 0xFF) / t_r_max;
		g = (g * 0xFF) / t_g_max;
		b = (b * 0xFF) / t_b_max;

		*p_dst++ = OXTGPixelPackNative(r, g, b, a);
	}
}

bool bmp_read_bitfield_image(IO_handle p_stream, uindex_t &x_bytes_read, OXTImageBitmap *p_bitmap, uindex_t p_depth, uint32_t p_a_mask, uint32_t p_r_mask, uint32_t p_g_mask, uint32_t p_b_mask, bool p_top_down)
{
	// OXT-Beyond: as in bmp_read_image, no pixels may still be many rows.
	if (p_bitmap->width == 0 || p_bitmap->height == 0)
		return true;

	// OXT-Beyond: a pixel is read a byte at a time until its bits are all
	// read, which never came to an end for a depth that is not a whole
	// number of bytes (15, say): the engine crashed.
	if (p_depth % 8 != 0)
		return false;

	uindex_t t_src_stride = 0;
	if (!OXTBMPReadStride(p_bitmap->width, p_depth, t_src_stride))
		return false;
	uint8_t *t_dst_ptr = (uint8_t*)p_bitmap->data;

	if (!p_top_down)
		t_dst_ptr += (p_bitmap->height - 1) * p_bitmap->stride;

    OXTAutoPointer<uint8_t[]> t_src_buffer = new (std::nothrow) uint8_t[t_src_stride];
    if (!t_src_buffer)
    {
        return false;
    }

	for (uindex_t y = 0; y < p_bitmap->height; y++)
	{
        if (IO_NORMAL != OXTS_readfixed(t_src_buffer.Get(), t_src_stride, p_stream))
        {
            return false;
        }

        bmp_convert_bitfield_row((uint32_t*)t_dst_ptr, t_src_buffer.Get(),
                                 p_bitmap->width, p_depth,
                                 p_a_mask, p_r_mask, p_g_mask, p_b_mask);

		if (p_top_down)
			t_dst_ptr += p_bitmap->stride;
		else
			t_dst_ptr -= p_bitmap->stride;
	}

    x_bytes_read += t_src_stride * p_bitmap->height;

    return true;
}

bool bmp_read_rgb_bitfields(IO_handle p_stream, uindex_t &x_bytes_read, uint32_t &r_r_mask, uint32_t &r_g_mask, uint32_t &r_b_mask)
{
	bool t_success = true;


	t_success = IO_NORMAL == bmp_read_uint4(&r_r_mask, p_stream) &&
		IO_NORMAL == bmp_read_uint4(&r_g_mask, p_stream) &&
		IO_NORMAL == bmp_read_uint4(&r_b_mask, p_stream);


	if (t_success)
		x_bytes_read += 3 * sizeof(uint32_t);

	return t_success;
}

class OXTBitmapStructImageLoader : public OXTImageLoader
{
public:
	OXTBitmapStructImageLoader(IO_handle p_stream) : OXTImageLoader(p_stream) {}
	
	virtual OXTImageLoaderFormat GetFormat() { return kOXTImageFormatBMP; }

protected:
	virtual bool LoadHeader(uint32_t &r_width, uint32_t &r_height, uint32_t &r_xhot, uint32_t &r_yhot, OXTStringRef &r_name, uint32_t &r_frame_count, OXTImageMetadata &r_metadata);
	virtual bool LoadFrames(OXTBitmapFrame *&r_frames, uint32_t &r_count);
	
private:
	OXTBitmapHeader m_header;
	bool m_is_topdown;
	bool m_is_os2;
};

bool OXTBitmapStructImageLoader::LoadHeader(uint32_t &r_width, uint32_t &r_height, uint32_t &r_xhot, uint32_t &r_yhot, OXTStringRef &r_name, uint32_t &r_frame_count, OXTImageMetadata &r_metadata)
{
	bool t_success;
	t_success = true;
	
	IO_handle t_stream;
	t_stream = GetStream();
	
	m_is_topdown = false;
	m_is_os2 = false;
	
	uint32_t t_bytes_read;
	t_bytes_read = 0;
	
	if (t_success)
		t_success = bmp_read_dib_header(t_stream, t_bytes_read, m_header, m_is_os2);

	// IM-2013-08-16: [[ Bugfix 10278 ]] Add support for reading RLE compressed BMP images
	if (t_success)
		t_success = m_header.compression == BMP_COMPRESSION_RGB ||
		m_header.compression == BMP_COMPRESSION_RLE8 ||
		m_header.compression == BMP_COMPRESSION_RLE4 ||
		m_header.compression == BMP_COMPRESSION_BITFIELDS;
	
	if (t_success)
	{
		if (m_header.compression == BMP_COMPRESSION_BITFIELDS)
		{
			if (m_header.header_size == BMP_BITMAPINFOHEADER_SIZE)
				t_success = bmp_read_rgb_bitfields(t_stream, t_bytes_read, m_header.red_mask, m_header.green_mask, m_header.blue_mask);
		}
		else if (m_header.compression == BMP_COMPRESSION_RGB)
		{
			if (m_header.bits_per_pixel == 16)
			{
				m_header.compression = BMP_COMPRESSION_BITFIELDS;
				m_header.red_mask = 0x1F << 10;
				m_header.green_mask = 0x1F << 5;
				m_header.blue_mask = 0x1F;
			}
		}
	}

	if (t_success)
	{
        // IM-2012-04-30 - [[bz 10193]] bitmap images may have negative height indicating rows read from
        // the top down, rather than the bottom up.
        if (!m_is_os2 && ((int32_t)m_header.height) < 0)
        {
			m_header.height = -((int32_t)m_header.height);
			m_is_topdown = true;
        }
	}
	
	if (t_success)
	{
		r_width = m_header.width;
		r_height = m_header.height;
		
		r_xhot = r_yhot = 0;
		
		r_name = OXTValueRetain(kOXTEmptyString);
		r_frame_count = 1;
	}
	
	return t_success;
}

bool OXTBitmapStructImageLoader::LoadFrames(OXTBitmapFrame *&r_frames, uint32_t &r_count)
{
	bool t_success;
	t_success = true;

	IO_handle t_stream;
	t_stream = GetStream();

	uint32_t t_bytes_read;
	t_bytes_read = 0;

	OXTBitmapFrame *t_frame;
	t_frame = nil;

	uint32_t *t_color_table;
	t_color_table = nil;

	if (t_success)
	{
		if (m_header.bits_per_pixel <= 8)
		{
			if (m_header.color_count == 0)
				m_header.color_count = 1 << m_header.bits_per_pixel;
			
			t_success = bmp_read_color_table(t_stream, t_bytes_read, m_header.color_count, m_header.bits_per_pixel, m_is_os2, t_color_table);
		}
	}

	// OXT-Beyond: a BMP of more than 8 bits a pixel has no colour table, so
	// an RLE one has no colours: none of its pixels is set, as when its
	// header gives no colour count. With a count, they were looked up in the
	// table that was not there, and the engine crashed.
	uint32_t t_rle_color_count = t_color_table != nil ? m_header.color_count : 0;

	if (t_success)
		t_success = OXTMemoryNew(t_frame);

	if (t_success)
		t_success = OXTImageBitmapCreate(m_header.width, m_header.height, t_frame->image);

	// OXT-Beyond: an RLE bitmap need not set every pixel (a delta or an
	// early end of line skips some, and with no colours none is set), and the
	// new bitmap's memory is not cleared: such pixels showed whatever it
	// held before. They are 0 now, which a large bitmap's fresh memory held
	// anyway.
	if (t_success && (m_header.compression == BMP_COMPRESSION_RLE8 || m_header.compression == BMP_COMPRESSION_RLE4))
		OXTMemoryClear(t_frame->image->data, t_frame->image->height * t_frame->image->stride);

	if (t_success)
	{
		switch (m_header.compression)
		{
			case BMP_COMPRESSION_RGB:
				t_success = bmp_read_image(t_stream, t_bytes_read, t_frame->image, m_header.bits_per_pixel, t_color_table, m_header.color_count, m_is_topdown);
				break;
				
				// IM-2013-08-16: [[ Bugfix 10278 ]] Add support for reading RLE compressed BMP images
			case BMP_COMPRESSION_RLE8:
				t_success = bmp_read_rle8_image(t_stream, t_bytes_read, t_frame->image, t_color_table, t_rle_color_count, m_is_topdown);
				break;
				
				// IM-2013-08-16: [[ Bugfix 10278 ]] Add support for reading RLE compressed BMP images
			case BMP_COMPRESSION_RLE4:
				t_success = bmp_read_rle4_image(t_stream, t_bytes_read, t_frame->image, t_color_table, t_rle_color_count, m_is_topdown);
				break;
				
			case BMP_COMPRESSION_BITFIELDS:
				t_success = bmp_read_bitfield_image(t_stream, t_bytes_read, t_frame->image, m_header.bits_per_pixel, m_header.alpha_mask, m_header.red_mask, m_header.green_mask, m_header.blue_mask, m_is_topdown);
				break;
		}
	}

	if (t_success)
	{
		if (m_header.compression == BMP_COMPRESSION_BITFIELDS && m_header.alpha_mask != 0)
			OXTImageBitmapCheckTransparency(t_frame->image);
		
		r_frames = t_frame;
		r_count = 1;
	}
	else
		OXTImageFreeFrames(t_frame, 1);

	OXTMemoryDeleteArray(t_color_table);

	return t_success;
}

class OXTBitmapImageLoader : public OXTBitmapStructImageLoader
{
public:
	OXTBitmapImageLoader(IO_handle p_stream) : OXTBitmapStructImageLoader(p_stream) {} ;

	virtual OXTImageLoaderFormat GetFormat() { return kOXTImageFormatBMP; }

protected:
	virtual bool LoadHeader(uint32_t &r_width, uint32_t &r_height, uint32_t &r_xhot, uint32_t &r_yhot, OXTStringRef &r_name, uint32_t &r_frame_count, OXTImageMetadata &r_metadata);

private:
};

bool OXTBitmapImageLoader::LoadHeader(uint32_t &r_width, uint32_t &r_height, uint32_t &r_xhot, uint32_t &r_yhot, OXTStringRef &r_name, uint32_t &r_frame_count, OXTImageMetadata &r_metadata)
{
	bool t_success;
	t_success = true;

	uint32_t t_bytes_read;
	t_bytes_read = 0;

	uint32_t t_file_size, t_image_offset;
	uint16_t t_file_type, t_reserved_1, t_reserved_2;

	if (t_success)
		t_success = bmp_read_file_header(GetStream(), t_bytes_read, t_file_type, t_file_size, t_reserved_1, t_reserved_2, t_image_offset);

	if (t_success)
		t_success = OXTBitmapStructImageLoader::LoadHeader(r_width, r_height, r_xhot, r_yhot, r_name, r_frame_count, r_metadata);

	if (t_success)
	{
		r_xhot = t_reserved_1;
		r_yhot = t_reserved_2;
	}

	return t_success;
}

bool OXTImageLoaderCreateForBMPStream(IO_handle p_stream, OXTImageLoader *&r_loader)
{
	OXTBitmapImageLoader *t_loader;
	t_loader = new (nothrow) OXTBitmapImageLoader(p_stream);
	
	if (t_loader == nil)
		return false;
	
	r_loader = t_loader;
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

#define PBM_MAX_LINE 256

bool OXTImageEncodePPM(OXTImageBitmap *p_bitmap, IO_handle p_stream, uindex_t &r_bytes_written)
{
	bool t_success = true;

	uindex_t t_byte_count = 0;
	char *t_header = nil;
	uint32_t t_header_size;
	uint8_t *t_row_buffer = nil;

	t_success = OXTCStringFormat(t_header, "P6\n%d %d\n255\n", p_bitmap->width, p_bitmap->height);

	if (t_success)
	{
		t_header_size = OXTCStringLength(t_header);
		t_success = IO_NORMAL == IO_write(t_header, sizeof(char), t_header_size, p_stream);
	}

	uint32_t t_stride = p_bitmap->width * 3;

	if (t_success)
	{
		t_byte_count += t_header_size;
		t_success = OXTMemoryNewArray(t_stride, t_row_buffer);
	}

	uint8_t *t_src_ptr = (uint8_t*)p_bitmap->data;
	for (uindex_t y = 0; t_success && y < p_bitmap->height; y++)
	{
		OXTBitmapConvertRow<EX_RAW_RGB>(t_row_buffer, (uint32_t*)t_src_ptr, p_bitmap->width);
		t_success = IO_NORMAL == IO_write(t_row_buffer, sizeof(uint8_t), t_stride, p_stream);
		t_src_ptr += p_bitmap->stride;
		t_byte_count += t_stride;
	}

	OXTMemoryDeleteArray(t_row_buffer);

	if (t_success)
		r_bytes_written = t_byte_count;

	return t_success;
}

void surface_extract_mask(void *p_pixels, uint4 p_pixel_stride, void *p_mask, uint4 p_mask_stride, uint4 p_width, uint4 p_height, uint1 p_threshold);

// creates a 1 bpp mask image - 0 == transparent, 1 == opaque
bool OXTImageEncodePBM(OXTImageBitmap *p_bitmap, IO_handle p_stream, uindex_t &r_bytes_written)
{
	bool t_success = true;

	uindex_t t_byte_count = 0;
	char *t_header = nil;
	uint32_t t_header_size;
	uint8_t *t_row_buffer = nil;

	t_success = OXTCStringFormat(t_header, "P4\n%d %d\n", p_bitmap->width, p_bitmap->height);

	if (t_success)
	{
		t_header_size = OXTCStringLength(t_header);
		t_success = IO_NORMAL == IO_write(t_header, sizeof(char), t_header_size, p_stream);
	}

	uint32_t t_stride = (p_bitmap->width + 7) / 8;

	if (t_success)
	{
		t_byte_count += t_header_size;
		t_success = OXTMemoryNewArray(t_stride, t_row_buffer);
	}

	uint8_t *t_src_ptr = (uint8_t*)p_bitmap->data;
	for (uindex_t y = 0; t_success && y < p_bitmap->height; y++)
	{
		surface_extract_mask(t_src_ptr, p_bitmap->stride, t_row_buffer, t_stride, p_bitmap->width, 1, 0);
		t_success = IO_NORMAL == IO_write(t_row_buffer, sizeof(uint8_t), t_stride, p_stream);
		t_src_ptr += p_bitmap->stride;
		t_byte_count += t_stride;
	}

	OXTMemoryDeleteArray(t_row_buffer);

	if (t_success)
		r_bytes_written = t_byte_count;

	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

class OXTNetPBMTokenReader
{
public:
	OXTNetPBMTokenReader(IO_handle p_stream)
	{
		m_start = m_end = 0;
		m_size = 0;
		m_buffer = nil;
		m_stream = p_stream;
	}
	
	~OXTNetPBMTokenReader()
	{
		OXTMemoryDeleteArray(m_buffer);
	}

	bool Allocate(uindex_t p_size)
	{
		if (!OXTMemoryNewArray(p_size, m_buffer))
			return false;

		m_size = p_size;
		return true;
	}

	bool GetToken(const uint8_t *&r_token, uindex_t &r_token_size)
	{
		SkipWhitespace();

		uindex_t t_token_size = 0;
		bool t_have_token = false;
		while (!t_have_token)
		{
			if (!Ensure(t_token_size + 1))
				t_have_token = true;
			else
			{
				if (m_buffer[m_start + t_token_size] == '#')
					RemoveComment(t_token_size);

				if (!Ensure(t_token_size + 1) || IsWhitespace(m_buffer[m_start + t_token_size]))
					t_have_token = true;
				else
					t_token_size++;
			}
		}

		if (t_token_size == 0)
			return false;

		r_token = m_buffer + m_start;
		r_token_size = t_token_size;

		m_start += t_token_size;

		return true;
	}

	bool Read(uint8_t *t_buffer, uindex_t p_count)
	{
		while (p_count > 0)
		{
			if (m_start < m_end)
			{
				uindex_t t_count = OXTMin(p_count, m_end - m_start);
				OXTMemoryCopy(t_buffer, m_buffer + m_start, t_count);
				m_start += t_count;
				t_buffer += t_count;
				p_count -= t_count;
			}
			if (p_count > 0 && !Ensure(OXTMin(p_count, m_size)))
				return false;
		}

		return true;
	}

private:
	bool Ensure(uindex_t p_count)
	{
		if (m_buffer == nil && !Allocate(PBM_MAX_LINE))
			return false;

		if (p_count <= (m_end - m_start))
			return true;

		if (OXTS_eof(m_stream))
			return false;

		p_count -= (m_end - m_start);
		if ((m_size - m_end) < p_count)
		{
			if ((m_size - (m_end - m_start)) < p_count) // can't fit in buffer
				return false;
			OXTMemoryMove(m_buffer, m_buffer + m_start, m_end - m_start);
			m_end -= m_start;
			m_start = 0;
		}

		if (IO_NORMAL != OXTS_readfixed(m_buffer + m_end, p_count, m_stream))
			return false;

		m_end += p_count;

		return true;
	}

	bool IsWhitespace(char p_char)
	{
		return p_char == ' ' || p_char == '\t' || p_char == '\r' || p_char == '\n';
	}

	// move ahead to the next non-whitespace char
	void SkipWhitespace()
	{
		while (Ensure(1) && IsWhitespace(m_buffer[m_start]))
			m_start++;
	}

	// keep chars before offset but skip all chars until next new line
	void RemoveComment(uindex_t p_offset)
	{
		// IM-2014-01-16: [[ Bug 11675 ]] Rework to avoid infinite loop when skipping comment
		bool t_new_line;
		t_new_line = false;
		
		uindex_t t_start;
		t_start = m_start + p_offset;
		
		while (!t_new_line)
		{
			uindex_t t_index;
			t_index = 0;
			
			while (!t_new_line && t_start + t_index < m_end)
			{
				t_new_line = m_buffer[t_start + t_index] == '\n' || m_buffer[t_start + t_index] == '\r';
				t_index++;
			}

			// OXT-Beyond: move down what follows the comment in the buffer.
			// As many bytes as the comment has were moved, so one was read
			// past the end of a full buffer.
			OXTMemoryMove(m_buffer + t_start, m_buffer + t_start + t_index, m_end - (t_start + t_index));

			m_end -= t_index;

			// fetch next char or end comment at eof
			if (!t_new_line)
				t_new_line = !Ensure(p_offset + 1);
		}
	}

	IO_handle m_stream;
	uint8_t *m_buffer;
	uindex_t m_size;
	uindex_t m_start;
	uindex_t m_end;
};

void netpbm_scale_to_byte(uint8_t *p_buffer, uint32_t p_max_value, uindex_t p_width)
{
	uindex_t t_bytes_per_value;
	t_bytes_per_value = p_max_value < 256 ? 1 : 2;

	// 1-bit bitmaps - 0 == white, 1 == black.
	// All others - 0 == black, max-value == white
	
	// IM-2014-01-23: [[ Bug 11698 ]] Invert color order for 1-bit bitmaps.
	bool t_invert_value;
	t_invert_value = p_max_value == 1;
	
	// OXT-Beyond: a damaged header can say that the highest value is 0, and
	// each value is divided by it. On an Intel processor that raises a
	// signal, whose handler returned to the same division, so the engine
	// hung. An ARM one makes the result 0, so the picture loaded, all black,
	// as it now does on both.
	if (p_max_value == 0)
	{
		OXTMemoryClear(p_buffer, p_width);
		return;
	}

	uint8_t *t_src_row = p_buffer;
	uint8_t *t_dst_row = p_buffer;

	for (uindex_t x = 0; x < p_width; x++)
	{
		uint32_t t_value = 0;
		if (t_bytes_per_value == 2)
			t_value = *t_src_row++ << 8;
		t_value |= *t_src_row++;
		
		if (t_invert_value)
			t_value = p_max_value - t_value;

		*t_dst_row++ = (t_value * 255) / p_max_value;
	}
}

class OXTNetPBMImageLoader : public OXTImageLoader
{
public:
	OXTNetPBMImageLoader(IO_handle p_stream);
	virtual ~OXTNetPBMImageLoader();
	
	virtual OXTImageLoaderFormat GetFormat() { return kOXTImageFormatNetPBM; }
	
protected:
	virtual bool LoadHeader(uint32_t &r_width, uint32_t &r_height, uint32_t &r_xhot, uint32_t &r_yhot, OXTStringRef &r_name, uint32_t &r_frame_count, OXTImageMetadata &r_metadata);
	virtual bool LoadFrames(OXTBitmapFrame *&r_frames, uint32_t &r_count);
	
private:
	OXTNetPBMTokenReader *m_reader;
	uint8_t m_format;
	uint32_t m_max_value;
};

OXTNetPBMImageLoader::OXTNetPBMImageLoader(IO_handle p_stream) : OXTImageLoader(p_stream)
{
	m_reader = nil;
	m_max_value = 1;
}

OXTNetPBMImageLoader::~OXTNetPBMImageLoader()
{
	if (m_reader != nil)
		delete m_reader;
}

bool OXTNetPBMImageLoader::LoadHeader(uint32_t &r_width, uint32_t &r_height, uint32_t &r_xhot, uint32_t &r_yhot, OXTStringRef &r_name, uint32_t &r_frame_count, OXTImageMetadata &r_metadata)
{
	bool t_success = true;

	uint32_t t_width, t_height;
	const uint8_t *t_token;
	uindex_t t_token_size;

	if (t_success)
		t_success = nil != (m_reader = new (nothrow) OXTNetPBMTokenReader(GetStream()));

	if (t_success)
		t_success = m_reader->GetToken(t_token, t_token_size);

	if (t_success)
		t_success = t_token_size == 2 &&
		t_token[0] == 'P' && t_token[1] >= '1' && t_token[1] <= '6';

	if (t_success)
	{
		m_format = t_token[1] - '0';

		t_success = m_reader->GetToken(t_token, t_token_size) &&
			OXTU_stoui4(OXTString((const char*)t_token, t_token_size), t_width);
	}

	if (t_success)
		t_success = m_reader->GetToken(t_token, t_token_size) &&
		OXTU_stoui4(OXTString((const char*)t_token, t_token_size), t_height);

	if (t_success && m_format != 1 && m_format != 4)
		t_success = m_reader->GetToken(t_token, t_token_size) &&
		OXTU_stoui4(OXTString((const char*)t_token, t_token_size), m_max_value);

	if (t_success)
		t_success = t_width > 0 && t_height > 0 && m_max_value < 65536;

	if (t_success)
	{
		r_width = t_width;
		r_height = t_height;
		
		r_xhot = r_yhot = 0;
		r_name = OXTValueRetain(kOXTEmptyString);
		r_frame_count = 1;
	}

	return t_success;
}

bool OXTNetPBMImageLoader::LoadFrames(OXTBitmapFrame *&r_frames, uint32_t &r_count)
{
	bool t_success = true;
	
	OXTBitmapFrame *t_frame = nil;
	
	uint8_t *t_row_buffer = nil;
	uint8_t *t_unpacked_buffer = nil;
	
	const uint8_t *t_token;
	uindex_t t_token_size;
	
	bool t_binary;
	uindex_t t_depth = 1;
	uindex_t t_channel_count = 1;
	uindex_t t_stride;

	uint32_t t_width, t_height;
	
	if (t_success)
		t_success = GetGeometry(t_width, t_height);
	
	if (t_success)
		t_success = OXTMemoryNew(t_frame);
	
	if (t_success)
		t_success = OXTImageBitmapCreate(t_width, t_height, t_frame->image);
	
	if (t_success)
	{
		t_binary = m_format > 3;

		switch (m_format)
		{
		case 1: // monochrome ascii
			t_depth = 8;
			break;

		case 4: // monochrome binary
			t_depth = 1;
			break;

		case 2: // gray ascii
		case 5: // gray binary
			t_depth = m_max_value < 256 ? 8 : 16;
			break;

		case 3: // rgb ascii
		case 6: // rgb binary
			t_depth = m_max_value < 256 ? 8 : 16;
			t_channel_count = 3;
			break;
		}

		// OXT-Beyond: the width comes from the file, so a row's size is worked
		// out in 64 bits: in 32, that of half a gigabyte or more wrapped round
		// to a small one, and the row was written far past its buffer. The
		// buffer is not cleared (each row is read whole before it is used), so
		// that a short file that claims such a row takes no memory for it.
		uint64_t t_row_size = (uint64_t(t_width) * t_depth * t_channel_count + 7) / 8;
		t_success = t_row_size <= UINDEX_MAX && OXTMemoryAllocate(size_t(t_row_size), t_row_buffer);
		t_stride = uindex_t(t_row_size);
	}

	uint8_t *t_src_ptr = t_row_buffer;
	uint8_t *t_dst_ptr;
	if (t_success)
		t_dst_ptr = (uint8_t*)t_frame->image->data;

	if (t_success && m_format == 4)
	{
		t_success = OXTMemoryNewArray(t_width, t_unpacked_buffer);
		t_src_ptr = t_unpacked_buffer;
	}

	// there should be a single whitespace char before the start of the binary data
	if (t_success && t_binary)
		t_success = m_reader->Read(t_row_buffer, 1);

	for (uindex_t y = 0; t_success && y < t_height; y++)
	{
		if (t_binary)
		{
			t_success = m_reader->Read(t_row_buffer, t_stride);

			if (t_success && m_format == 4)
				OXTBitmapUnpackRow(t_unpacked_buffer, t_row_buffer, t_width, 1);
		}
		else
		{
			uint32_t t_value;

			uint8_t *t_buffer_ptr = t_row_buffer;
			for (uindex_t x = 0; t_success && x < t_width * t_channel_count; x++)
			{
				t_success = m_reader->GetToken(t_token, t_token_size) &&
				OXTU_stoui4(OXTString((const char*)t_token, t_token_size), t_value);

				if (t_success)
					t_success = t_value <= m_max_value;

				if (t_success)
				{
					if (t_depth == 16)
						*t_buffer_ptr++ = t_value >> 8;
					*t_buffer_ptr++ = t_value & 0xFF;
				}
			}
		}

		if (t_success)
		{
			netpbm_scale_to_byte(t_src_ptr, m_max_value, t_width * t_channel_count);
			if (t_channel_count == 1)
				OXTBitmapConvertRow<EX_RAW_GRAY, NATIVE_IMAGE_FORMAT>(t_dst_ptr, t_src_ptr, t_width);
			else
				OXTBitmapConvertRow<EX_RAW_RGB, NATIVE_IMAGE_FORMAT>(t_dst_ptr, t_src_ptr, t_width);

			t_dst_ptr += t_frame->image->stride;
		}
	}

	OXTMemoryDeleteArray(t_row_buffer);
	OXTMemoryDeleteArray(t_unpacked_buffer);

	if (t_success)
	{
		r_frames = t_frame;
		r_count = 1;
	}
	else
		OXTImageFreeFrames(t_frame, 1);

	return t_success;
}

bool OXTImageLoaderCreateForNetPBMStream(IO_handle p_stream, OXTImageLoader *&r_loader)
{
	OXTNetPBMImageLoader *t_loader;
	t_loader = new (nothrow) OXTNetPBMImageLoader(p_stream);
	
	if (t_loader == nil)
		return false;
	
	r_loader = t_loader;
	
	return true;
}

bool OXTImageDecodeNetPBM(IO_handle p_stream, OXTImageBitmap *&r_bitmap)
{
	bool t_success;
	t_success = true;
	
	OXTImageLoader *t_loader;
	t_loader = nil;
	if (t_success)
		t_success = OXTImageLoaderCreateForNetPBMStream(p_stream, t_loader);
	
	OXTBitmapFrame *t_frames;
	t_frames = nil;
	
	uint32_t t_count;
	t_count = 0;
	
	if (t_success)
		t_success = t_loader->TakeFrames(t_frames, t_count);
	
	if (t_success)
	{
		r_bitmap = t_frames->image;
		t_frames->image = nil;
	}
	
	if (t_loader != nil)
		delete t_loader;
	
	OXTImageFreeFrames(t_frames, t_count);
	
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

typedef enum
{
	kOXTDefineUnknown,
	kOXTDefineWidth,
	kOXTDefineHeight,
	kOXTDefineXHot,
	kOXTDefineYHot,
} c_bitmap_define;

struct c_bitmap_key_define
{
	const char *key;
	c_bitmap_define define;
};

static c_bitmap_key_define s_c_bitmap_defines[] = {
	{"_width", kOXTDefineWidth},
	{"_height", kOXTDefineHeight},
	{"_x_hot", kOXTDefineXHot},
	{"_y_hot", kOXTDefineYHot},

	{nil, kOXTDefineUnknown}
};

bool c_bitmap_split_define(const char *p_line, char *&r_name, c_bitmap_define &r_key, int32_t &r_value)
{
	bool t_success = true;

	char *t_name = nil;
	c_bitmap_define t_define = kOXTDefineUnknown;
	const char *t_key = nil;
	int32_t t_value = 0;

	if (!OXTCStringBeginsWith(p_line, "#define "))
		return false;

	const char *t_name_ptr = p_line + 8; // skip over #define
	while (*t_name_ptr == ' ')
		t_name_ptr++;

	uindex_t t_value_index = 0;
	if (!OXTCStringFirstIndexOf(t_name_ptr, ' ', t_value_index))
		return false;

	t_success = OXTCStringCloneSubstring(t_name_ptr, t_value_index, t_name);

	if (t_success)
	{
		while (t_name_ptr[t_value_index] == ' ')
			t_value_index++;

		t_success = True == OXTU_stoi4(OXTString(t_name_ptr + t_value_index), t_value);
	}

	if (t_success)
	{
		c_bitmap_key_define *t_defines = s_c_bitmap_defines;
		while (t_define == kOXTDefineUnknown && t_defines->key != nil)
		{
			if (OXTCStringEndsWith(t_name, t_defines->key))
			{
				t_define = t_defines->define;
				t_key = t_defines->key;
			}
			t_defines++;
		}
	}

	if (t_success)
	{
		if (t_define != kOXTDefineUnknown)
			t_name[OXTCStringLength(t_name) - OXTCStringLength(t_key)] = '\0';

		r_name = t_name;
		r_key = t_define;
		r_value = t_value;
	}
	else
		OXTCStringFree(t_name);

	return t_success;
}

bool c_get_string_content_bounds(const char *p_line, uindex_t &r_content_start, uindex_t &r_content_end)
{
	if (!OXTCStringFirstIndexOf(p_line, "\"", r_content_start) ||
		!OXTCStringLastIndexOf(p_line + r_content_start + 1, "\"", r_content_end))
		return false;

	r_content_start += 1;
	r_content_end += r_content_start;
	return true;
}

#define XBM_MAX_LINE 128

class OXTXBMImageLoader : public OXTImageLoader
{
public:
	OXTXBMImageLoader(IO_handle p_stream);
	virtual ~OXTXBMImageLoader();
	
	virtual OXTImageLoaderFormat GetFormat() { return kOXTImageFormatXBM; }
	
protected:
	virtual bool LoadHeader(uint32_t &r_width, uint32_t &r_height, uint32_t &r_xhot, uint32_t &r_yhot, OXTStringRef &r_name, uint32_t &r_frame_count, OXTImageMetadata &r_metadata);
	virtual bool LoadFrames(OXTBitmapFrame *&r_frames, uint32_t &r_count);
	
private:
	char m_line[XBM_MAX_LINE];
};

OXTXBMImageLoader::OXTXBMImageLoader(IO_handle p_stream) : OXTImageLoader(p_stream)
{
	// OXT-Beyond: LoadFrames may read on past the end of a line (see there).
	OXTMemoryClear(m_line, sizeof(m_line));
}

OXTXBMImageLoader::~OXTXBMImageLoader()
{
}

bool OXTXBMImageLoader::LoadHeader(uint32_t &r_width, uint32_t &r_height, uint32_t &r_xhot, uint32_t &r_yhot, OXTStringRef &r_name, uint32_t &r_frame_count, OXTImageMetadata &r_metadata)
{
	bool t_success = true;
	
	char *t_name = nil;
	uint32_t t_xhot, t_yhot;
	t_xhot = t_yhot = 0;
	
	uint32_t t_width, t_height;
	t_width = t_height = 0;
	
	IO_handle t_stream;
	t_stream = GetStream();
	
	while (t_success)
	{
		t_success = IO_ERROR != IO_fgets(m_line, XBM_MAX_LINE, t_stream);

		if (t_success)
		{
			if (m_line[0] == '#')
			{
				int32_t t_value = 0;
				char *t_newname = nil;
				c_bitmap_define t_define = kOXTDefineUnknown;

				t_success = c_bitmap_split_define(m_line, t_newname, t_define, t_value);
				if (t_success && t_define != kOXTDefineUnknown)
				{
					if (t_name == nil)
					{
						t_name = t_newname;
						t_newname = nil;
					}

					if (t_newname == nil || OXTCStringEqual(t_name, t_newname))
					{
						switch (t_define)
						{
						case kOXTDefineWidth:
							t_width = t_value;
							t_xhot = t_width / 2;
							break;

						case kOXTDefineHeight:
							t_height = t_value;
							t_yhot = t_height / 2;
							break;

						case kOXTDefineXHot:
							t_xhot = t_value;
							break;

						case kOXTDefineYHot:
							t_yhot = t_value;
							break;

						// (not here: see above)
						case kOXTDefineUnknown:
							break;
						}
					}
				}
				OXTCStringFree(t_newname);
			}
			else // t_line[0] != '#'
			{
				// check we have the start of the <name>_bits array
				uindex_t t_bits_index = 0;

				t_success = t_name != nil && t_width != 0 && t_height != 0;

				if (t_success)
					t_success = OXTCStringFirstIndexOf(m_line, t_name, t_bits_index);
				if (t_success)
				{
					t_bits_index += OXTCStringLength(t_name);
					t_success = OXTCStringEqualSubstring(m_line + t_bits_index, "_bits[] = {", 11);
				}

				break;
			}
		}
	}

	if (t_success)
		t_success = OXTStringCreateWithCString(t_name, r_name);

	if (t_success)
	{
		r_width = t_width;
		r_height = t_height;
		r_xhot = t_xhot;
		r_yhot = t_yhot;
		r_frame_count = 1;
	}
	else
    {
        r_name = OXTValueRetain(kOXTEmptyString);
    }

	OXTCStringFree(t_name);
	return t_success;
}

bool OXTXBMImageLoader::LoadFrames(OXTBitmapFrame *&r_frames, uint32_t &r_count)
{
	bool t_success = true;
	
	uint32_t t_width, t_height;
	
	OXTBitmapFrame *t_frame;
	t_frame = nil;
	
	uint8_t *t_row_buffer;
	t_row_buffer = nil;

	IO_handle t_stream;
	t_stream = GetStream();

	if (t_success)
		t_success = GetGeometry(t_width, t_height);
	
	if (t_success)
		t_success = OXTMemoryNew(t_frame);
	
	if (t_success)
		t_success = OXTImageBitmapCreate(t_width, t_height, t_frame->image);

	const char *t_ptr = m_line;
	if (t_success)
		t_success = IO_ERROR != IO_fgets(m_line, XBM_MAX_LINE, t_stream);

    uint8_t *t_dst_ptr = nil;

	if (t_success)
    {
        uindex_t t_stride = (t_width + 7) / 8;
		t_dst_ptr = (uint8_t*)t_frame->image->data;
		t_success = OXTMemoryAllocate(t_stride, t_row_buffer);
	}

	uint32_t t_black_pixel, t_white_pixel;
	t_black_pixel = OXTGPixelPackNative(0, 0, 0, 255);
	t_white_pixel = OXTGPixelPackNative(255, 255, 255, 255);
	for (uindex_t y = 0 ; t_success && y < t_height ; y++)
	{
		uindex_t t_stride = (t_width + 7) >> 3;
		uint8_t *t_dst_row = t_row_buffer;
		uindex_t t_byte_count = t_stride;
		while (t_success && t_byte_count)
		{
			const char *t_sptr = t_ptr;
			*t_dst_row = (uint1)strtol(t_sptr, (char **)&t_ptr, 16);
			if (t_ptr == t_sptr)
			{
				t_success = IO_NORMAL == IO_fgets(m_line, XBM_MAX_LINE, t_stream);
				t_ptr = m_line;
			}
			else
			{
				t_byte_count--;
				t_dst_row++;
				// OXT-Beyond: step over the comma, but stay in the buffer. A
				// line that fills it and ends in a number, as one cut at 127
				// characters may, was read on past its end.
				if (t_ptr < m_line + XBM_MAX_LINE - 1)
					t_ptr++;
			}
		}
		if (t_success)
		{
			OXTBitmapUnpackRow(t_dst_ptr, t_row_buffer, t_width, 1, false);
			// convert 8 bit 0 / 1 values to 32bit black / white pixels
			uint32_t *t_pixel_ptr = (uint32_t*)t_dst_ptr;
			uint8_t *t_index_ptr = t_dst_ptr + (t_width - 1);
			t_pixel_ptr += t_width - 1;
			uindex_t x = t_width;
			while (x--)
			{
				uint8_t t_index = *t_index_ptr--;
				*t_pixel_ptr-- = t_index == 0 ? t_black_pixel : t_white_pixel;
			}
		}
		t_dst_ptr += t_frame->image->stride;
	}

	OXTMemoryDeallocate(t_row_buffer);

	if (t_success)
	{
		r_frames = t_frame;
		r_count = 1;
	}
	else
		OXTImageFreeFrames(t_frame, 1);

	return t_success;
}

bool OXTImageLoaderCreateForXBMStream(IO_handle p_stream, OXTImageLoader *&r_loader)
{
	OXTXBMImageLoader *t_loader;
	t_loader = new (nothrow) OXTXBMImageLoader(p_stream);
	
	if (t_loader == nil)
		return false;
	
	r_loader = t_loader;
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

#define XPM_MAX_LINE 2048

static const char *s_xpm_color_keys[] =
{
    "s",					/* key #1: symbol */
    "m",					/* key #2: mono visual */
    "g4",					/* key #3: 4 grays visual */
    "g",					/* key #4: gray visual */
    "c",					/* key #5: color visual */
};

typedef enum
{
	kOXTXPMKeySymbol,
	kOXTXPMKeyMono,
	kOXTXPMKey4Gray,
	kOXTXPMKeyGray,
	kOXTXPMKeyColor,
} xpm_color_key_t;

static bool xpm_lookup_color_key(const char *p_line, uindex_t p_start, uindex_t p_end, uindex_t &r_key)
{
	uindex_t t_len = p_end - p_start;
	const char *t_string = p_line + p_start;
	for (uindex_t i = 0; i < ELEMENTS(s_xpm_color_keys); i++)
	{
		if (OXTCStringLength(s_xpm_color_keys[i]) == t_len && OXTCStringEqualSubstring(s_xpm_color_keys[i], t_string, t_len))
		{
			r_key = i;
			return true;
		}
	}

	return false;
}

static bool xpm_next_token(const char *p_line, uindex_t p_line_start, uindex_t p_line_end, uint32_t &r_token_start, uint32_t &r_token_end)
{
	r_token_start = p_line_start;
	while (r_token_start < p_line_end && (p_line[r_token_start] == ' ' || p_line[r_token_start] == '\t' || p_line[r_token_start] == '\"' || p_line[r_token_start] == ','))
		r_token_start++;

	r_token_end = r_token_start;
	while (r_token_end < p_line_end && (p_line[r_token_end] != ' ') && (p_line[r_token_end] != '\t') && (p_line[r_token_end] != '\"'))
		r_token_end++;

	return r_token_start < r_token_end;
}

static bool xpm_next_key(const char *p_line, uindex_t &x_line_start, uindex_t p_line_end, uindex_t &r_key)
{
	uindex_t t_key_start, t_key_end;
	if (!xpm_next_token(p_line, x_line_start, p_line_end, t_key_start, t_key_end) ||
		!xpm_lookup_color_key(p_line, t_key_start, t_key_end, r_key))
		return false;

	x_line_start = t_key_end;
	return true;
}

static bool xpm_next_color(const char *p_line, uindex_t p_line_start, uindex_t p_line_end, uindex_t &r_color_start, uindex_t &r_color_end)
{
	uindex_t t_next_token_start, t_next_token_end;
	uindex_t t_key;
	
	r_color_end = r_color_start = p_line_start;

	if (!xpm_next_token(p_line, p_line_start, p_line_end, r_color_start, r_color_end))
		return false;

	while (xpm_next_token(p_line, r_color_end, p_line_end, t_next_token_start, t_next_token_end) &&
		!xpm_lookup_color_key(p_line, t_next_token_start, t_next_token_end, t_key))
	{
		r_color_end = t_next_token_end;
	}

	return true;
}

static bool hex_value(char p_char, uint8_t &r_value)
{
	if (p_char >= '0' && p_char <= '9')
	{
		r_value = p_char - '0';
		return true;
	}
	else if (p_char >= 'A' && p_char <= 'F')
	{
		r_value = 10 + p_char - 'A';
		return true;
	}
	else if (p_char >= 'a' && p_char <= 'f')
	{
		r_value = 10 + p_char - 'a';
		return true;
	}

	return false;
}

static bool xpm_parse_color(const char *p_line, uindex_t p_color_start, uindex_t p_color_end, uint32_t p_key, uint32_t &r_color)
{
	// TODO - color parsing code is incomplete - ignores the key type
	// & assumes colors are hex RGB values
	if (p_color_end - p_color_start != 7 || p_line[p_color_start] != '#')
	{
		OXTColor t_color;
        OXTAutoStringRef t_s;
        if (!OXTStringCreateWithNativeChars((const char_t *) p_line + p_color_start, p_color_end - p_color_start, &t_s))
			return false;
		if (OXTscreen->lookupcolor(*t_s, &t_color))
		{
			r_color = OXTGPixelPackNative(t_color.red >> 8, t_color.green >> 8, t_color.blue >> 8, 255);
			return true;
		}
		if (OXTCStringEqualSubstring(p_line + p_color_start, "none", p_color_end - p_color_start))
		{
			r_color = 0x00000000;
			return true;
		}
		return false;
	}
	
	// IM-2014-07-31: [[ ImageLoader ]] Skip over the '#' char
	p_color_start++;
	
	// are there enough bytes for a rrggbb hex string?
	if (p_color_end - p_color_start < 6)
		return false;
	
	uint8_t t_color[3];
	for (uint32_t i = 0; i < 3; i++)
	{
		uint8_t t_high, t_low;
		if (!hex_value(p_line[p_color_start + i * 2], t_high) || !hex_value(p_line[p_color_start + i * 2 + 1], t_low))
			return false;
		t_color[i] = (t_high << 4) | t_low;
	}

	r_color = OXTGPixelPackNative(t_color[0], t_color[1], t_color[2], 255);
	return true;
}

static bool xpm_parse_v3_color_line(const char *p_line, uint32_t p_chars_per_pixel, uint32_t &r_color, uint32_t &r_color_char)
{
	uindex_t t_line_start, t_line_end;
	
	if (!c_get_string_content_bounds(p_line, t_line_start, t_line_end))
		return false;

	uint32_t t_index = 0;

	if ((t_line_end - t_line_start) < p_chars_per_pixel)
		return false;

	while (p_chars_per_pixel--)
		t_index = (t_index << 8) + p_line[t_line_start++];

	bool t_have_color = false;

	uindex_t t_highest_key = 0;
	uindex_t t_key;
	while (xpm_next_key(p_line, t_line_start, t_line_end, t_key))
	{
		uindex_t t_color_start, t_color_end;
		if (!xpm_next_color(p_line, t_line_start, t_line_end, t_color_start, t_color_end))
			return false;

		if (t_key >= t_highest_key)
		{
			if (!xpm_parse_color(p_line, t_color_start, t_color_end, t_key, r_color))
				return false;
			t_have_color = true;
			t_highest_key = t_key;
		}
		t_line_start = t_color_end;
	}

	r_color_char = t_index;
	return t_have_color;
}

bool xpm_read_v3_header(IO_handle p_stream, uindex_t &r_width, uindex_t &r_height, uindex_t &r_chars_per_pixel, uint32_t *&r_colors, uint32_t *&r_color_chars, uindex_t &r_color_count) //, OXTPoint &r_hotspot, char *&r_name)
{
	bool t_success = true;

	int32_t t_width, t_height, t_color_count, t_chars_per_pixel;
	uint32_t *t_colors = nil;
	uint32_t *t_color_chars = nil;
	uindex_t t_colors_size = 0, t_color_chars_size = 0;

	char t_line[XPM_MAX_LINE];

	/* read the assignment line */
	t_success = IO_NORMAL == IO_fgets(t_line, XPM_MAX_LINE, p_stream);
	if (t_success)
		t_success = OXTCStringBeginsWith(t_line, "static char");

	/* read the hints line */
	if (t_success)
		t_success = IO_NORMAL == IO_fgets(t_line, XPM_MAX_LINE, p_stream);

	/* skip the comments line if any */
	if (t_success)
	{
		while (t_success && OXTCStringBeginsWith(t_line, "/*"))
		{
			while (t_success && !OXTCStringContains(t_line, "*/"))
				t_success = IO_NORMAL == IO_fgets(t_line, XPM_MAX_LINE, p_stream);
			if (t_success)
				t_success = IO_NORMAL == IO_fgets(t_line, XPM_MAX_LINE, p_stream);
		}
	}

	/* The values line may go on after these four numbers with an x, y
	 * hotspot and "XPMEXT"; sscanf() stops once it has the four and the
	 * rest is ignored, so such a picture loads
	 * (tests/lcs/core/graphics/xpm-header.livecodescript). */
	if (t_success)
		t_success = 4 == sscanf(t_line, "\"%d %d %d %d\",", &t_width, &t_height, &t_color_count, &t_chars_per_pixel);

	/* A negative number here would be taken as a huge unsigned one below: a
	 * colour table or a picture of many gigabytes, which the engine could
	 * spend seconds zeroing, or be killed for, before failing to read it
	 * (the 64-bit ARM Linux engine was). Such a picture never loaded, so
	 * refusing it here gives the same result sooner. */
	if (t_success)
		t_success = t_width >= 0 && t_height >= 0 && t_color_count >= 0 && t_chars_per_pixel >= 0;

	for (uindex_t i = 0; t_success && i < (uindex_t)t_color_count; i++)
	{
		/* OXT-Beyond: the tables grow as the colours are read. They were made
		 * for all that the values line said, and cleared: 16 GB for two
		 * thousand million, for which the system ended the engine, whatever
		 * the file held (and in a 32-bit engine the size of the tables could
		 * wrap round to less than the file's colours take). */
		if (i == t_colors_size)
		{
			uindex_t t_size = OXTMin(OXTMax(i, 128U) * 2, uindex_t(t_color_count));
			t_success = OXTMemoryResizeArray(t_size, t_colors, t_colors_size) &&
				OXTMemoryResizeArray(t_size, t_color_chars, t_color_chars_size);
		}

		if (t_success)
			t_success = IO_NORMAL == IO_fgets(t_line, XPM_MAX_LINE, p_stream);
		/* skip the comment line if any */
		if (t_success && OXTCStringBeginsWith(t_line, "/*"))
			t_success = IO_NORMAL == IO_fgets(t_line, XPM_MAX_LINE, p_stream);

		if (t_success)
			t_success = xpm_parse_v3_color_line(t_line, t_chars_per_pixel, t_colors[i], t_color_chars[i]);
	}

	if (t_success)
	{
		r_width = t_width;
		r_height = t_height;
		r_chars_per_pixel = t_chars_per_pixel;
		r_colors = t_colors;
		r_color_chars = t_color_chars;
		r_color_count = t_color_count;
	}
	else
	{
		OXTMemoryDeleteArray(t_colors);
		OXTMemoryDeleteArray(t_color_chars);
	}

	return t_success;
}

class OXTXPMImageLoader : public OXTImageLoader
{
public:
	OXTXPMImageLoader(IO_handle p_stream);
	virtual ~OXTXPMImageLoader();
	
	virtual OXTImageLoaderFormat GetFormat() { return kOXTImageFormatXPM; }
	
protected:
	virtual bool LoadHeader(uint32_t &r_width, uint32_t &r_height, uint32_t &r_xhot, uint32_t &r_yhot, OXTStringRef &r_name, uint32_t &r_frame_count, OXTImageMetadata &r_metadata);
	virtual bool LoadFrames(OXTBitmapFrame *&r_frames, uint32_t &r_count);
	
private:
	char m_line[XPM_MAX_LINE];
	uindex_t m_chars_per_pixel;
	uindex_t m_color_count;
	uint32_t *m_colors;
	uint32_t *m_color_chars;
};

OXTXPMImageLoader::OXTXPMImageLoader(IO_handle p_stream) : OXTImageLoader(p_stream)
{
	m_chars_per_pixel = 0;
	m_color_count = 0;
	m_colors = nil;
	m_color_chars = nil;
}

OXTXPMImageLoader::~OXTXPMImageLoader()
{
	OXTMemoryDeleteArray(m_colors);
	OXTMemoryDeleteArray(m_color_chars);
}

bool OXTXPMImageLoader::LoadHeader(uint32_t &r_width, uint32_t &r_height, uint32_t &r_xhot, uint32_t &r_yhot, OXTStringRef &r_name, uint32_t &r_frame_count, OXTImageMetadata &r_metadata)
{
	bool t_success = true;
	
	uindex_t t_width = 0;
	uindex_t t_height = 0;
	
	IO_handle t_stream;
	t_stream = GetStream();

	// OXT-Beyond: an XPM of the third version, which says so on its first
	// line. (There was a reader of the first version too, of 1989. It never
	// came to read one: a picture that begins as they do, with a #define, is
	// taken to be an XBM.)
	t_success = IO_NORMAL == IO_fgets(m_line, XPM_MAX_LINE, t_stream) &&
		OXTCStringBeginsWith(m_line, "/* XPM") && OXTCStringContains(m_line + 6, " */") &&
		xpm_read_v3_header(t_stream, t_width, t_height, m_chars_per_pixel, m_colors, m_color_chars, m_color_count);

	if (t_success)
	{
		r_width = t_width;
		r_height = t_height;
		
		r_xhot = r_yhot = 0;
		
		r_name = OXTValueRetain(kOXTEmptyString);
		r_frame_count = 1;
	}
	
	return t_success;
}

bool OXTXPMImageLoader::LoadFrames(OXTBitmapFrame *&r_frames, uint32_t &r_count)
{
	bool t_success;
	t_success = true;
	
	OXTBitmapFrame *t_frame;
	t_frame = nil;
	
	IO_handle t_stream;
	t_stream = GetStream();
	
	uint32_t t_width, t_height;
	if (t_success)
		t_success = GetGeometry(t_width, t_height);
	
	if (t_success)
		t_success = OXTMemoryNew(t_frame);

	if (t_success)
		t_success = OXTImageBitmapCreate(t_width, t_height, t_frame->image);

	uint8_t *t_dst_ptr = nil;

	if (t_success)
		t_dst_ptr = (uint8_t*)t_frame->image->data;

	for (uindex_t y = 0 ; t_success && y < t_height ; y++)
	{
		uindex_t t_row_start, t_row_end;

		if (t_success)
			t_success = IO_NORMAL == IO_fgets(m_line, XPM_MAX_LINE, t_stream);
		while (t_success && OXTCStringBeginsWith(m_line, "/*"))
			t_success = IO_NORMAL == IO_fgets(m_line, XPM_MAX_LINE, t_stream);
		
		// OXT-Beyond: in 64 bits, as the product may not fit in 32: a picture
		// 65536 wide of 65536 characters a pixel needed no characters at all,
		// and its pixels were read from past the end of the line.
		if (t_success)
			t_success = c_get_string_content_bounds(m_line, t_row_start, t_row_end) &&
			(t_row_end - t_row_start) >= uint64_t(t_width) * m_chars_per_pixel;

		uint32_t *t_dst_row = (uint32_t*)t_dst_ptr;
		for (uindex_t x = 0; t_success && x < t_frame->image->width; x++)
		{
			uint32_t t_index = 0;
			for (uindex_t i = 0; i < m_chars_per_pixel; i++)
				t_index = (t_index << 8) | m_line[t_row_start++];
			bool t_found_color = false;
			uint32_t t_color = OXTGPixelPackNative(0, 0, 0, 255);
			for (uindex_t i = 0; !t_found_color && i < m_color_count; i++)
			{
				if (m_color_chars[i] == t_index)
				{
					t_found_color = true;
					t_color = m_colors[i];
					// check for 'none' - transparent color
					if (t_color == 0x00)
						t_frame->image->has_transparency = true;
				}
			}

			*t_dst_row++ = t_color;
		}

		t_dst_ptr += t_frame->image->stride;
	}

	if (t_success)
	{
		r_frames = t_frame;
		r_count = 1;
	}
	else
		OXTImageFreeFrames(t_frame, 1);

	return t_success;
}

bool OXTImageLoaderCreateForXPMStream(IO_handle p_stream, OXTImageLoader *&r_loader)
{
	OXTXPMImageLoader *t_loader;
	t_loader = new (nothrow) OXTXPMImageLoader(p_stream);
	
	if (t_loader == nil)
		return false;
	
	r_loader = t_loader;
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

typedef struct
{
	uint32_t header_size;
	uint32_t file_version;
	uint32_t pixmap_format;
	uint32_t pixmap_depth;
	uint32_t pixmap_width;
	uint32_t pixmap_height;
	uint32_t xoffset;
	uint32_t byte_order;
	uint32_t bitmap_unit;
	uint32_t bitmap_bit_order;
	uint32_t bitmap_pad;
	uint32_t bits_per_pixel;
	uint32_t bytes_per_line;
	uint32_t visual_class;
	uint32_t red_mask;
	uint32_t green_mask;
	uint32_t blue_mask;
	uint32_t bits_per_rgb;
	uint32_t colormap_entries;
	uint32_t ncolors;
	uint32_t window_width;
	uint32_t window_height;
	uint32_t window_x;
	uint32_t window_y;
	uint32_t window_bdr_width;
} xwd_file_header_t;

#define xwd_file_header_size 100

class OXTXWDImageLoader : public OXTImageLoader
{
public:
	OXTXWDImageLoader(IO_handle p_stream);
	virtual ~OXTXWDImageLoader();
	
	virtual OXTImageLoaderFormat GetFormat() { return kOXTImageFormatXWD; }
	
protected:
	virtual bool LoadHeader(uint32_t &r_width, uint32_t &r_height, uint32_t &r_xhot, uint32_t &r_yhot, OXTStringRef &r_name, uint32_t &r_frame_count, OXTImageMetadata &r_metadata);
	virtual bool LoadFrames(OXTBitmapFrame *&r_frames, uint32_t &r_count);
	
private:
	xwd_file_header_t m_fh;
};

OXTXWDImageLoader::OXTXWDImageLoader(IO_handle p_stream) : OXTImageLoader(p_stream)
{
}

OXTXWDImageLoader::~OXTXWDImageLoader()
{
}

bool OXTXWDImageLoader::LoadHeader(uint32_t &r_width, uint32_t &r_height, uint32_t &r_xhot, uint32_t &r_yhot, OXTStringRef &r_name, uint32_t &r_frame_count, OXTImageMetadata &r_metadata)
{
	bool t_success = true;
	
	IO_handle stream;
	stream = GetStream();
	
	uint2 i;
	uint4 *fourptr = (uint4 *)&m_fh;
	for (i = 0 ; i < (uint2)(sizeof(m_fh) >> 2) ; i++)
		if (IO_read_uint4(fourptr++, stream) != IO_NORMAL)
			return false;
	uint4 namesize = m_fh.header_size - xwd_file_header_size;
	if (m_fh.file_version != 7 || m_fh.ncolors > 256 || namesize > 256)
		return false;

	char *newname = nil;

	if (t_success)
        // SN-2015-06-19: [[ CID 48071 ]] Use OXTMemoryNewArray for consistency
        // OXT-Beyond: one character more, a zero, as the name in the file may
        // not end in one: what followed it in memory became part of the name.
        t_success = OXTMemoryNewArray(namesize + 1, newname)
            && IO_read(newname, namesize, stream) == IO_NORMAL
            && OXTStringCreateWithCString(newname, r_name);

	if (t_success)
	{
		r_width = m_fh.pixmap_width;
		r_height = m_fh.pixmap_height;
		
		r_xhot = r_yhot = 0;
		
		r_frame_count = 1;
	}
	else
        r_name = OXTValueRetain(kOXTEmptyString);

	// OXT-Beyond: the string above is a copy, and this was never freed.
	OXTMemoryDeleteArray(newname);

	return t_success;
}

bool OXTXWDImageLoader::LoadFrames(OXTBitmapFrame *&r_frames, uint32_t &r_count)
{
	IO_handle stream;
	stream = GetStream();
	
    // OXT-Beyond: as many as a pixel of 8 bits can name, those that the file
    // does not give black. There were only as many as it gives, and a pixel
    // that named one of the others was given what lay past them in memory.
    OXTAutoPointer<OXTColor[]> colors = new (nothrow) OXTColor[256];
    if (!colors)
        return false;
    OXTMemoryClear(colors.Get(), 256 * sizeof(OXTColor));

	for (uint32_t i = 0 ; i < (uint2)m_fh.ncolors ; i++)
	{
		uint32_t t_pixel;
		uint8_t t_flags, t_pad;
        if (IO_read_uint4(&t_pixel, stream) != IO_NORMAL ||
            IO_read_uint2(&colors[i].red, stream) != IO_NORMAL ||
            IO_read_uint2(&colors[i].green, stream) != IO_NORMAL ||
            IO_read_uint2(&colors[i].blue, stream) != IO_NORMAL ||
            IO_read_uint1(&t_flags, stream) != IO_NORMAL ||
            IO_read_uint1(&t_pad, stream) != IO_NORMAL)
        {
            return false;
        }
	}

    if (m_fh.pixmap_depth == 24)
        m_fh.pixmap_depth = 32;
    if (m_fh.pixmap_depth == 1)
        m_fh.pixmap_format = XYPixmap;
    // OXT-Beyond: rows of more than 4 GB between them do not fit in the size
    // below, which wrapped round to less than they take: the rows past that
    // were read from outside the buffer, and the engine crashed.
    if (m_fh.pixmap_width != 0 &&
        uint64_t(m_fh.bytes_per_line) * m_fh.pixmap_height > UINT32_MAX)
        return false;

    uint4 bytes = m_fh.bytes_per_line * m_fh.pixmap_height;
    if (m_fh.bits_per_pixel == 1)
        bytes *= m_fh.pixmap_depth;

    OXTAutoPointer<char[]> t_newimage_data = new (nothrow) char[bytes];
    if (!t_newimage_data)
        return false;

    if (IO_read(t_newimage_data.Get(), bytes, stream) != IO_NORMAL)
        return false;

    uint32_t t_width, t_height;
    if (!GetGeometry(t_width, t_height))
        return false;

    OXTBitmapFrame *t_frame = nullptr;
    if (!OXTMemoryNew(t_frame))
        return false;

    if (!OXTImageBitmapCreate(t_width, t_height, t_frame->image))
    {
        OXTImageFreeFrames(t_frame, 1);
        return false;
    }

    uint2 redshift, greenshift, blueshift, redbits, greenbits, bluebits;

    if (m_fh.bits_per_pixel > 8)
    {
        OXTU_getshift(m_fh.red_mask, redshift, redbits);
        OXTU_getshift(m_fh.green_mask, greenshift, greenbits);
        OXTU_getshift(m_fh.blue_mask, blueshift, bluebits);
    }

    uint32_t t_black = OXTGPixelPackNative(0,   0,   0,   255);
    uint32_t t_white = OXTGPixelPackNative(255, 255, 255, 255);

    // The bits the loop below reads for a pixel: 32 for all it does not know
    uint32_t t_pixel_bits = 32;
    if (m_fh.bits_per_pixel == 1 || m_fh.bits_per_pixel == 4 ||
        m_fh.bits_per_pixel == 8 || m_fh.bits_per_pixel == 16)
        t_pixel_bits = m_fh.bits_per_pixel;

    // OXT-Beyond: x and y were 16 bits, so a picture of more than 65,535 rows
    // or pixels across never came to an end, and hung or crashed the engine.
    // With no width there is nothing to do, however many rows there are.
    for (uint32_t y = 0 ; t_width != 0 && y < t_height ; y++)
    {
        uint4 *dptr = (uint4 *) ((uint8_t*)t_frame->image->data + y * t_frame->image->stride);
        uint4 t_offset = y * m_fh.bytes_per_line;
        uint1 *oneptr = (uint1 *)t_newimage_data.Get() + t_offset;
        uint2 *twoptr = (uint2 *)oneptr;
        uint4 *fourptr = (uint4 *)oneptr;

        // OXT-Beyond: the header's bytes per line may be fewer than the
        // pixels of a line take (always so at 24 bits a pixel, which are read
        // as 32), so the last lines go on past the end of the data. What lay
        // there in memory was read as pixels, or the engine crashed: only
        // the pixels that the data holds are read now, and the rest are
        // black.
        uint32_t t_held = 0;
        if (t_offset < bytes)
            t_held = uint32_t(OXTMin(uint64_t(bytes - t_offset) * 8 / t_pixel_bits, uint64_t(t_width)));

        uint32_t x;
        for (x = 0 ; x < t_held ; x++)
        {
            uint4 pixel;
            switch (m_fh.bits_per_pixel)
            {
            case 1:
                *dptr++ = 0x80 >> (x & 0x7) & oneptr[x >> 3] ? t_white : t_black;
                break;
            case 4:
                pixel = oneptr[x >> 1] >> 4 * (x & 1) & 0x0F;
                *dptr++ = OXTColorGetPixel(colors[pixel]);
                break;
            case 8:
                pixel = oneptr[x];
                *dptr++ = OXTColorGetPixel(colors[pixel]);
                break;
            case 16:
                pixel = twoptr[x];
                *dptr++ = OXTGPixelPackNative(
                    ((pixel & m_fh.red_mask) >> redshift) << (8 - redbits),
                    ((pixel & m_fh.green_mask) >> greenshift) << (8 - greenbits),
                    ((pixel & m_fh.blue_mask) >> blueshift) << (8 - bluebits),
                    255);
                break;
            case 32:
                swap_uint4(&fourptr[x]);
                *dptr++ = OXTGPixelPackNative(
                    (fourptr[x] >> 24) & 0xFF,
                    (fourptr[x] >> 16) & 0xFF,
                    (fourptr[x] >> 8) & 0xFF,
                    255);
                break;
            default:
                *dptr++ = OXTGPixelPackNative(
                    (fourptr[x] >> 24) & 0xFF,
                    (fourptr[x] >> 16) & 0xFF,
                    (fourptr[x] >> 8) & 0xFF,
                    255);
                break;
            }
        }
        for ( ; x < t_width ; x++)
            *dptr++ = t_black;
    }

    r_frames = t_frame;
    r_count = 1;
    return true;
}

bool OXTImageLoaderCreateForXWDStream(IO_handle p_stream, OXTImageLoader *&r_loader)
{
	OXTXWDImageLoader *t_loader;
	t_loader = new (nothrow) OXTXWDImageLoader(p_stream);
	
	if (t_loader == nil)
		return false;
	
	r_loader = t_loader;
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTImageEncodeRawTrueColor(OXTImageBitmap *p_bitmap, IO_handle p_stream, Export_format p_format, uindex_t &r_bytes_written)
{
	bool t_success = true;

	uindex_t t_byte_count = 0;

	uint8_t *t_row_buffer = nil;
	uint32_t t_stride = p_bitmap->width * 4;

	t_success = OXTMemoryAllocate(t_stride, t_row_buffer);

	uint8_t *t_src_ptr = (uint8_t*)p_bitmap->data;
	for (uindex_t y = 0; t_success && y < p_bitmap->height; y++)
	{
		switch (p_format)
		{
		case EX_RAW_RGBA:
			OXTBitmapConvertRow<EX_RAW_RGBA>(t_row_buffer, (uint32_t*)t_src_ptr, p_bitmap->width);
			break;
		case EX_RAW_BGRA:
			OXTBitmapConvertRow<EX_RAW_BGRA>(t_row_buffer, (uint32_t*)t_src_ptr, p_bitmap->width);
			break;
		case EX_RAW_ARGB:
			OXTBitmapConvertRow<EX_RAW_ARGB>(t_row_buffer, (uint32_t*)t_src_ptr, p_bitmap->width);
			break;
		case EX_RAW_ABGR:
			OXTBitmapConvertRow<EX_RAW_ABGR>(t_row_buffer, (uint32_t*)t_src_ptr, p_bitmap->width);
			break;
		default:
			OXTUnreachable();
		}
		t_success = IO_NORMAL == IO_write(t_row_buffer, sizeof(uint8_t), t_stride, p_stream);
		t_byte_count += t_stride;
		t_src_ptr += p_bitmap->stride;
	}

	OXTMemoryDeleteArray(t_row_buffer);

	if (t_success)
		r_bytes_written = t_byte_count;

	return t_success;
}

bool OXTImageEncodeRawIndexed(OXTImageIndexedBitmap *p_indexed, IO_handle p_stream, uindex_t &r_bytes_written)
{
	bool t_success = true;

	// set transparent pixels to the last index in the palette
	// TODO


	uint32_t t_depth = OXTImageDepth(p_indexed->palette_size);

	uint32_t t_byte_count = 0;

	uint8_t *t_row_buffer = nil;
	uint32_t t_stride = (p_indexed->width * t_depth + 0x7) >> 3;

	t_success = OXTMemoryNewArray(t_stride, t_row_buffer);

	uint8_t *t_src_ptr;
	if (t_success)
		t_src_ptr = p_indexed->data;

	for (uint32_t y = 0; t_success && y < p_indexed->height && t_success; y++)
	{
		OXTBitmapPackRow(t_row_buffer, t_src_ptr, p_indexed->width, t_depth);
		t_success = IO_NORMAL == IO_write(t_row_buffer, sizeof(uint8_t), t_stride, p_stream);
		t_byte_count += t_stride;
		t_src_ptr += p_indexed->stride;
	}

	OXTMemoryDeleteArray(t_row_buffer);

	if (t_success)
		r_bytes_written = t_byte_count;

	return t_success;
}

bool OXTImageEncodeRawIndexed(OXTImageBitmap *p_bitmap, IO_handle p_stream, uindex_t &r_bytes_written)
{
	bool t_success = true;

	OXTImageIndexedBitmap *t_indexed = nil;
	if (!OXTImageConvertBitmapToIndexed(p_bitmap, false, t_indexed))
		return false;

	t_success = OXTImageEncodeRawIndexed(t_indexed, p_stream, r_bytes_written);

	OXTImageFreeIndexedBitmap(t_indexed);

	return t_success;
}

////////////////////////////////////////////////////////////////////////////////
