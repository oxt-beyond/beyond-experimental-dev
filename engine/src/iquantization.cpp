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
#include "parsedef.h"
#include "globals.h"

#include "uidc.h"
#include "objdefs.h"

#include "image.h"

#include "iquantization.h"
#include "packed.h"

#define IQDISTLOOKUP

#if defined(IQDISTLOOKUP)
uint32_t *s_dist_lookup = NULL;
bool init_s_dist_lookup()
{
	if (s_dist_lookup)
		return true;
	if (!OXTMemoryNewArray<uint32_t>(256*256, s_dist_lookup))
		return false;
	for (uint32_t i=0; i<256; i++)
		for (uint32_t j=0; j<256; j++)
		{
			int32_t t_dist = (int32_t)i - j;
			s_dist_lookup[(i << 8) + j] = t_dist * t_dist;
		}
	return true;
}
#endif

uint32_t OXTImageMapColorToPalette(uint32_t p_pixel, OXTColor *p_palette, uint32_t p_palette_size)
{
	uint8_t rb, gb, bb, ab;
	OXTGPixelUnpackNative(p_pixel, rb, gb, bb, ab);

	uint32_t t_mindist = MAXUINT4;
	uint32_t t_mincell = 0;
#if defined(IQDISTLOOKUP)
	uint32_t *t_rlt = s_dist_lookup + (rb << 8);
	uint32_t *t_glt = s_dist_lookup + (gb << 8);
	uint32_t *t_blt = s_dist_lookup + (bb << 8);
#endif
	for (uint32_t i = 0 ; i < p_palette_size && t_mindist != 0 ; i++)
	{
#if defined IQDISTLOOKUP
		uint32_t t_dist = 0;
		t_dist += t_rlt[(p_palette[i].red >> 8)];
		if (t_dist < t_mindist)
		{
			t_dist += t_glt[(p_palette[i].green >> 8)];
			if (t_dist < t_mindist)
			{
				t_dist += t_blt[(p_palette[i].blue >> 8)];
				if (t_dist < t_mindist)
				{
					t_mindist = t_dist;
					t_mincell = i;
				}
			}
		}
#else
		uint32_t t_dist = r * r + g * g + b * b;
		if (t_dist < t_mindist)
		{
			t_mindist = t_dist;
			t_mincell = i;
		}
#endif
	}

	return t_mincell;
}

static inline uint32_t apply_error(uint32_t p_pixel, int32_t p_re, int32_t p_ge, int32_t p_be)
{
	uint8_t r, g, b, a;
	OXTGPixelUnpackNative(p_pixel, r, g, b, a);
	r = OXTClamp(int32_t(r) + p_re, 0, 255);
	g = OXTClamp(int32_t(g) + p_ge, 0, 255);
	b = OXTClamp(int32_t(b) + p_be, 0, 255);
	return OXTGPixelPackNative(r, g, b, a);
}

static inline uint32_t apply_error(uint32_t p_pixel, int32_t *p_errors)
{
	return apply_error(p_pixel, p_errors[0], p_errors[1], p_errors[2]);
}

static void accumulate_error(int32_t *p_errors, int32_t p_re, int32_t p_ge, int32_t p_be, int32_t p_weight)
{
	p_errors[0] += (p_weight * p_re + 8) / 16;
	p_errors[1] += (p_weight * p_ge + 8) / 16;
	p_errors[2] += (p_weight * p_be + 8) / 16;
}

bool OXTImageQuantizeImageBitmap(OXTImageBitmap *p_bitmap, OXTColor *p_colors, uindex_t p_color_count, bool p_dither, bool p_add_transparency_index, OXTImageIndexedBitmap *&r_indexed)
{
	bool t_success = true;

#if defined(IQDISTLOOKUP)
	t_success = init_s_dist_lookup();
#endif

	OXTImageIndexedBitmap *t_indexed = nil;

	int32_t *t_error_buffer = nil;

	if (t_success)
		t_success = OXTMemoryNewArray<int32_t>(p_bitmap->width * 3 * 2, t_error_buffer);
	int32_t *t_current_errors = t_error_buffer;
	int32_t *t_next_errors = t_success ? t_error_buffer + p_bitmap->width * 3 : nil;

	if (t_success)
		t_success = OXTImageCreateIndexedBitmap(p_bitmap->width, p_bitmap->height, t_indexed);

	if (t_success)
	{
		OXTMemoryCopy(t_indexed->palette, p_colors, p_color_count * sizeof(OXTColor));
		t_indexed->palette_size = p_color_count;
	}

	uint8_t *t_src_ptr, *t_dst_ptr;
	if (t_success)
	{
		t_src_ptr = (uint8_t*)p_bitmap->data;
		t_dst_ptr = (uint8_t*)t_indexed->data;
	}

	for (uint32_t y = 0; t_success && y < p_bitmap->height; y++)
	{
		uint32_t *t_src_row = (uint32_t*)t_src_ptr;
		uint8_t *t_dst_row = t_dst_ptr;

		uint32_t width = p_bitmap->width;
		uint32_t t_error_index = 0;
		if (!p_dither)
		{
			while (width--)
			{
				uint32_t t_pixel = *t_src_row++;
				if (OXTGPixelGetNativeAlpha(t_pixel) == 0 && p_add_transparency_index)
				{
					t_success = OXTImageIndexedBitmapAddTransparency(t_indexed);
					if (t_success)
						*t_dst_row++ = t_indexed->transparent_index;
				}
				else
					*t_dst_row++ = OXTImageMapColorToPalette(t_pixel, p_colors, p_color_count);
			}
		}
		else
		{
			int32_t t_direction = 1;
			if (y & 1)
			{
				t_src_row += width - 1;
				t_dst_row += width - 1;
				t_direction = -1;
				t_error_index = (width - 1) * 3;
			}
			while (width--)
			{
				uint32_t t_pixel = *t_src_row;
				if (OXTGPixelGetNativeAlpha(t_pixel) == 0 && p_add_transparency_index)
				{
					t_success = OXTImageIndexedBitmapAddTransparency(t_indexed);
					if (t_success)
						*t_dst_row = t_indexed->transparent_index;
				}
				else
				{
					t_pixel = apply_error(t_pixel, &t_current_errors[t_error_index]);
					uint32_t t_index = OXTImageMapColorToPalette(t_pixel, p_colors, p_color_count);
					uint8_t r, g, b, a;
					OXTGPixelUnpackNative(t_pixel, r, g, b, a);
					
					int32_t re = (int32_t)(r) - (int32_t)(p_colors[t_index].red >> 8);
					int32_t ge = (int32_t)(g) - (int32_t)(p_colors[t_index].green >> 8);
					int32_t be = (int32_t)(b) - (int32_t)(p_colors[t_index].blue >> 8);
					*t_dst_row = t_index;
					if (width > 0)
						accumulate_error(t_current_errors + t_error_index + (t_direction * 3), re, ge, be, 7);
					if (y + 1 < p_bitmap->height)
					{
						if (width + 1 < p_bitmap->width)
							accumulate_error(t_next_errors + t_error_index - (t_direction * 3), re, ge, be, 3);
						accumulate_error(t_next_errors + t_error_index, re, ge, be, 5);
						if (width > 0)
							accumulate_error(t_next_errors + t_error_index + (t_direction * 3), re, ge, be, 1);
					}
				}
				t_src_row += t_direction;
				t_dst_row += t_direction;
				t_error_index += (t_direction * 3);
			}
			int32_t *t_tmp_ptr;
			t_tmp_ptr = t_next_errors; t_next_errors = t_current_errors; t_current_errors = t_tmp_ptr;
			OXTMemoryClear(t_next_errors, sizeof(int32_t) * 3 * p_bitmap->width);
		}
		t_src_ptr += p_bitmap->stride;
		t_dst_ptr += t_indexed->stride;
	}

	OXTMemoryDeleteArray(t_error_buffer);

	if (t_success)
		r_indexed = t_indexed;
	else
		OXTImageFreeIndexedBitmap(t_indexed);

	return t_success;
}

// IM-2013-11-11: [[ RefactorGraphics ]] Fix broken implementation and modify
// to work on bitmap data in-place.
bool OXTImageDitherAlphaInPlace(OXTImageBitmap *p_bitmap)
{
	uint8_t *t_src_ptr = (uint8_t*)p_bitmap->data;

	int32_t *t_error_buffer;
	if (!OXTMemoryNewArray<int32_t>(p_bitmap->width * 2, t_error_buffer))
		return false;

	int32_t *t_current_errors = t_error_buffer;
	int32_t *t_next_errors = t_error_buffer + p_bitmap->width;

	for (uint32_t y = 0; y < p_bitmap->height; y++)
	{
		uint32_t *t_src_row = (uint32_t*)t_src_ptr;

		uint32_t width = p_bitmap->width;
		uint32_t t_error_index = 0;

		int32_t t_direction = 1;

		if (y & 1)
		{
			t_src_row += width - 1;

			t_direction = -1;

			t_error_index = (width - 1);
		}

		while (width--)
		{
			int32_t t_alpha = (int32_t)OXTGPixelGetNativeAlpha(*t_src_row) + t_current_errors[t_error_index];
			int32_t t_newalpha = t_alpha < 128 ? 0 : 255;

			int32_t t_error = t_alpha - t_newalpha;
			*t_src_row = OXTGPixelSetNativeAlpha(*t_src_row, t_newalpha);

			if (width > 0)
				t_current_errors[t_error_index + t_direction] += (7 * t_error + 8) / 16;
			if (y + 1 < p_bitmap->height)
			{
				if (width + 1 < p_bitmap->width)
					t_next_errors[t_error_index - t_direction] += (3 * t_error + 8) / 16;
				t_next_errors[t_error_index] += (5 * t_error + 8) / 16;
				if (width > 0)
					t_next_errors[t_error_index + t_direction] += (1 * t_error + 8) / 16;
			}

			t_src_row += t_direction;
			t_error_index += t_direction;
		}
		int32_t *t_tmp_ptr;
		t_tmp_ptr = t_next_errors; t_next_errors = t_current_errors; t_current_errors = t_tmp_ptr;
		OXTMemoryClear(t_next_errors, sizeof(int32_t) * p_bitmap->width);

		t_src_ptr += p_bitmap->stride;
	}

	OXTMemoryDeleteArray(t_error_buffer);

	p_bitmap->has_alpha = false;

	return true;
}

static const uint4 stdcmap[256] =
    {
        0x000000, 0x800000, 0x008000, 0x808000, 0x000080,
        0x800080, 0x008080, 0xC0C0C0, 0xC0DCC0, 0xA6CAF0,
        0x000000, 0x000033, 0x000066, 0x000099, 0x0000CC, 0x0000FF,
        0x003300, 0x003333, 0x003366, 0x003399, 0x0033CC, 0x0033FF,
        0x006600, 0x006633, 0x006666, 0x006699, 0x0066CC, 0x0066FF,
        0x009900, 0x009933, 0x009966, 0x009999, 0x0099CC, 0x0099FF,
        0x00CC00, 0x00CC33, 0x00CC66, 0x00CC99, 0x00CCCC, 0x00CCFF,
        0x00FF00, 0x00FF33, 0x00FF66, 0x00FF99, 0x00FFCC, 0x00FFFF,
        0x330000, 0x330033, 0x330066, 0x330099, 0x3300CC, 0x3300FF,
        0x333300, 0x333333, 0x333366, 0x333399, 0x3333CC, 0x3333FF,
        0x336600, 0x336633, 0x336666, 0x336699, 0x3366CC, 0x3366FF,
        0x339900, 0x339933, 0x339966, 0x339999, 0x3399CC, 0x3399FF,
        0x33CC00, 0x33CC33, 0x33CC66, 0x33CC99, 0x33CCCC, 0x33CCFF,
        0x33FF00, 0x33FF33, 0x33FF66, 0x33FF99, 0x33FFCC, 0x33FFFF,
        0x660000, 0x660033, 0x660066, 0x660099, 0x6600CC, 0x6600FF,
        0x663300, 0x663333, 0x663366, 0x663399, 0x6633CC, 0x6633FF,
        0x666600, 0x666633, 0x666666, 0x666699, 0x6666CC, 0x6666FF,
        0x669900, 0x669933, 0x669966, 0x669999, 0x6699CC, 0x6699FF,
        0x66CC00, 0x66CC33, 0x66CC66, 0x66CC99, 0x66CCCC, 0x66CCFF,
        0x66FF00, 0x66FF33, 0x66FF66, 0x66FF99, 0x66FFCC, 0x66FFFF,
        0x990000, 0x990033, 0x990066, 0x990099, 0x9900CC, 0x9900FF,
        0x993300, 0x993333, 0x993366, 0x993399, 0x9933CC, 0x9933FF,
        0x996600, 0x996633, 0x996666, 0x996699, 0x9966CC, 0x9966FF,
        0x999900, 0x999933, 0x999966, 0x999999, 0x9999CC, 0x9999FF,
        0x99CC00, 0x99CC33, 0x99CC66, 0x99CC99, 0x99CCCC, 0x99CCFF,
        0x99FF00, 0x99FF33, 0x99FF66, 0x99FF99, 0x99FFCC, 0x99FFFF,
        0xCC0000, 0xCC0033, 0xCC0066, 0xCC0099, 0xCC00CC, 0xCC00FF,
        0xCC3300, 0xCC3333, 0xCC3366, 0xCC3399, 0xCC33CC, 0xCC33FF,
        0xCC6600, 0xCC6633, 0xCC6666, 0xCC6699, 0xCC66CC, 0xCC66FF,
        0xCC9900, 0xCC9933, 0xCC9966, 0xCC9999, 0xCC99CC, 0xCC99FF,
        0xCCCC00, 0xCCCC33, 0xCCCC66, 0xCCCC99, 0xCCCCCC, 0xCCCCFF,
        0xCCFF00, 0xCCFF33, 0xCCFF66, 0xCCFF99, 0xCCFFCC, 0xCCFFFF,
        0xFF0000, 0xFF0033, 0xFF0066, 0xFF0099, 0xFF00CC, 0xFF00FF,
        0xFF3300, 0xFF3333, 0xFF3366, 0xFF3399, 0xFF33CC, 0xFF33FF,
        0xFF6600, 0xFF6633, 0xFF6666, 0xFF6699, 0xFF66CC, 0xFF66FF,
        0xFF9900, 0xFF9933, 0xFF9966, 0xFF9999, 0xFF99CC, 0xFF99FF,
        0xFFCC00, 0xFFCC33, 0xFFCC66, 0xFFCC99, 0xFFCCCC, 0xFFCCFF,
        0xFFFF00, 0xFFFF33, 0xFFFF66, 0xFFFF99, 0xFFFFCC, 0xFFFFFF,
        0x101010, 0x1C1C1C, 0x282828, 0x343434, 0x404040,
        0x4C4C4C, 0x585858, 0x646464, 0x707070, 0x7C7C7C,
        0x888888, 0x949494, 0xA0A0A0, 0xACACAC, 0xB8B8B8,
        0xC4C4C4, 0xD0D0D0, 0xDCDCDC, 0xE8E8E8, 0xF4F4F4,
        0xFFF6F0, 0xA0A0A4, 0x808080, 0xFF0000, 0x00FF00,
        0xFFFF00, 0x0000FF, 0xFF00FF, 0x00FFFF, 0xFFFFFF
    };

void OXTImageGetStandardPaletteColor(uint4 n, OXTColor& r_color)
{
	uint32_t t_pixel;
	if (n < 256)
		t_pixel = stdcmap[n];
	else
		t_pixel = 0;
	OXTColorSetPixel(r_color, t_pixel);
}

bool OXTImageGenerateWebsafePalette(uint32_t &r_palette_size, OXTColor *&r_colours)
{
	bool t_success = true;

	if (r_colours == NULL)
		t_success = OXTMemoryNewArray<OXTColor>(216, r_colours);

	if (t_success)
	{
		int32_t t_index = 0;
		for (int32_t red = 0xFF; red >= 0; red -= 0x33)
			for (int32_t green = 0xFF; green >= 0; green -= 0x33)
				for (int32_t blue = 0xFF; blue >=0; blue -= 0x33)
				{
					r_colours[t_index].red = (red << 8) | red;
					r_colours[t_index].green = (green << 8) | green;
					r_colours[t_index].blue = (blue << 8) | blue;
				}
		r_palette_size = t_index;
	}

	return t_success;
}

bool OXTImageParseColourList(OXTStringRef p_input, uint32_t &r_ncolours, OXTColor *&r_colours)
{
	bool t_success = true;

	t_success = !OXTStringIsEmpty(p_input);

	OXTColor *t_colours = NULL;
	uint32_t t_ncolours = 0;
	
	if (t_success)
	{
		OXTAutoArrayRef t_lines;
        uindex_t t_nlines = 0;
        t_success = OXTStringSplit(p_input, OXTSTR("\n"), nil, kOXTStringOptionCompareExact, &t_lines);
        if (t_success)
        {
            t_nlines = OXTArrayGetCount(*t_lines);
            t_success = OXTMemoryNewArray<OXTColor>(t_nlines, t_colours);
        }
        
        for (uindex_t i = 0; t_success && i < t_nlines; i++)
        {
            OXTValueRef t_line = nil;
            if (!OXTArrayFetchValueAtIndex(*t_lines, i + 1, t_line) ||
                !OXTscreen->parsecolor((OXTStringRef)t_line, t_colours[i], NULL))
			{
				t_success = false;
				break;
			}
		}
        
        // PM-2015-05-12: [[ Bug 15359 ]] Update t_ncolours var
        t_ncolours = t_nlines;
	}

	if (t_success)
	{
		r_ncolours = t_ncolours;
		r_colours = t_colours;
	}
	else
		OXTMemoryDeleteArray(t_colours);

	return t_success;
}

// composite image against black, opaque = alpha > 0
void OXTImageBitmapFlattenAlpha(OXTImageBitmap *p_bitmap, bool p_preserve_mask)
{
	if (!p_bitmap->has_transparency || (!p_bitmap->has_alpha && p_preserve_mask))
		return;

	uint8_t *t_src_ptr = (uint8_t*)p_bitmap->data;
	for (uindex_t y = 0; y < p_bitmap->height; y++)
	{
		uint32_t *t_src_row = (uint32_t*)t_src_ptr;
		for (uindex_t x = 0; x < p_bitmap->width; x++)
		{
			uint8_t t_alpha = *t_src_row >> 24;
			if (t_alpha == 0)
				*t_src_row = p_preserve_mask ? 0x00000000 : 0xFF000000;
			else if (t_alpha < 0xFF)
				*t_src_row = 0xFF000000 | packed_scale_bounded(*t_src_row, t_alpha);
			t_src_row++;
		}
		t_src_ptr += p_bitmap->stride;
	}

	p_bitmap->has_transparency = p_bitmap->has_alpha && p_preserve_mask;
	p_bitmap->has_alpha = false;
}

bool OXTImageQuantizeColors(OXTImageBitmap *p_bitmap, OXTImagePaletteSettings *p_palette_settings, bool p_dither, bool p_transparency_index, OXTImageIndexedBitmap *&r_indexed)
{
	bool t_success = true;

	bool t_has_transparency = false;
	uint32_t t_bits = 0;
	uint32_t t_maxcolours = 0;

	OXTImageBitmap *t_flattened = nil;
	OXTColor *t_colors = nil;
	uindex_t t_color_count = 0;

	t_success = OXTImageCopyBitmap(p_bitmap, t_flattened);

	if (t_success)
	{
		OXTImageBitmapFlattenAlpha(t_flattened, p_transparency_index);
		t_has_transparency = p_transparency_index && OXTImageBitmapHasTransparency(t_flattened);

		if (p_palette_settings->ncolors <= 2)
			t_bits = 1;
		else if (p_palette_settings->ncolors <= 4)
			t_bits = 2;
		else if (p_palette_settings->ncolors <= 16)
			t_bits = 4;
		else
			t_bits = 8;

		t_maxcolours = 1 << t_bits;
		if (t_has_transparency)
			t_maxcolours -= 1;

		t_maxcolours = OXTU_min(p_palette_settings->ncolors, t_maxcolours);

		switch (p_palette_settings->type)
		{
		case kOXTImagePaletteTypeOptimal:
			t_color_count = t_maxcolours;
			t_success = OXTImageGenerateOptimalPaletteWithWeightedPixels(t_flattened, t_color_count, t_colors);
			break;
		case kOXTImagePaletteTypeWebSafe:
			t_success = OXTImageGenerateWebsafePalette(t_color_count, t_colors);
			break;
		case kOXTImagePaletteTypeCustom:
			t_color_count = t_maxcolours;
			t_colors = p_palette_settings->colors;
			break;
		default:
			t_success = false;
		}
	}

	if (t_success)
		t_success = OXTImageQuantizeImageBitmap(t_flattened, t_colors, t_color_count, p_dither, t_has_transparency, r_indexed);

	OXTImageFreeBitmap(t_flattened);
	if (p_palette_settings->type != kOXTImagePaletteTypeCustom)
		OXTMemoryDeallocate(t_colors);

	return t_success;
}
