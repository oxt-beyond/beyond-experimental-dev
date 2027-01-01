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

#include "uidc.h"

#include "image.h"
#include "nomemory.h"
#include "imagebitmap.h"
#include "packed.h"

// Universal double comparison threshold
#define EPS 1e-8

#ifndef __VISUALC__
#define __forceinline inline
#endif

// ---------------
// Resizing 32-32
// ---------------
static void resize_seq_32_32(	const uint1* const src_data, const int src_n, const int src_step,
                              uint1*       const dst_data, const int dst_n, const int dst_step,
                              const uint1 low_bit,
                              real8* const aa, real8* const bb)
{
#define GETINT(offs) ( (*(const uint4*)(curs + (offs)) >> low_bit) & 0xFF )
#define GET(offs)    ( (real8) GETINT(offs) / 0xFF )
#define SETINT(tv)   ( \
	*(uint4*)curd |= (tv) << low_bit )
#define SET(tv)   ( SETINT((uint4)((tv) * 0xFF + 0.5)) )

	int i;

	// Current source and destination pointers
	const uint1* curs = src_data;
	uint1*       curd = dst_data;

	if(src_n == dst_n) // copy case
	{
		for(i = src_n ; i ; i--)
			SETINT(GETINT(0)), curs += src_step, curd += dst_step;

		return;
	}

	if(src_n == 1) // fill case
	{
		const real8 tv = GET(0);

		for(i = dst_n ; i ; i--)
			SET(tv), curd += dst_step;

		return;
	}

	if(dst_n == 1) // median case
	{
		real8 tv = 0.0;

		for(i = src_n ; i ; i--)
			tv += GET(0), curs += src_step;

		tv /= src_n;

		SET(tv);

		return;
	}

	if(src_n == 2) // linear case
	{
		const real8 v1 = (real8)GET(0);
		const real8 v2 = (real8)GET(src_step);

		const real8 k = (v2-v1)/(dst_n-1);

		// OXT-Beyond: (SET rounds. Half of a whole channel was added here too,
		//   and what went past 255 ran into the next channel)
		for(i=0 ; i<dst_n ; i++)
			SET(v1 + k*i), curd += dst_step;

		return;
	}

	// Evaluating derivatives gaussian coefs
	curs = src_data + (src_n - 1) * src_step;

	aa[src_n-1] = 2.0, bb[src_n-1] = 3.0*(GET(0) - GET(-src_step)), curs -= src_step;
	for(i=src_n-2 ; i>0 ; i--, curs -= src_step)
	{
		aa[i] = 4.0 - 1.0/aa[i+1]; bb[i] = 3.0*(GET(src_step) - GET(-src_step)) - bb[i+1]/aa[i+1];
	}
	aa[0] = 2.0 - 1.0/aa[1], bb[0] = 3.0*(GET(src_step) - GET(0)) - bb[1]/aa[1];

	real8 csx = 0.0; // current src x
	int    cdx = 0;   // current dst x

	real8 CD, ND = bb[0] / aa[0]; // initial derivative values

	const real8 k = (real8)(src_n-1) / dst_n;
	const real8 _1_k = 1.0 / k;

	real8 v1 = 0.0;          // current value,
  real8 v2 = 0.0;          // next value
	real8 a, b, c, d; // polynom coefs
  a = b = c = d = 0.0;
	real8 t = 0.0;          // polynom argument

	curs = src_data, curd = dst_data;

	if(src_n < dst_n) // enlarging
	{
		for(i=0 ; cdx < dst_n ; i++, curs += src_step)
		{
			if(i < src_n-1) // permission to move forwards
			{
				// Updating current and next derivative values
				CD = ND, ND = (bb[i+1] - CD) / aa[i+1];

				v1 = GET(0), v2 = GET(src_step);

				// Updating polynom coefs
				a = v1;
				b = CD;
				c = 3.0*(v2 - v1) - 2.0*CD - ND;
				d = 2.0*(v1 - v2) + CD + ND;
			}

			t = csx - i;

			// Filling output pixels with corresponding source segment interpolated values
			while(cdx < dst_n && (i == src_n-1 || t < 1.0 - EPS))
			{
				// Evaluating output color
				real8 tv = a+t*(b+t*(c+t*d));

				// Bounding output color
				if(tv < 0)
					tv = 0;
				else if(tv > 1.0)
					tv = 1.0;

				// Setting output color
				SET(tv), curd += dst_step;

				// Advancing to next destination pixel
				cdx++, t+=k;
			}

			csx = i + t;
		}
	}
	else // shrinking
	{
		// Locking onto first segment
		t = 0.0;

		i = 0;
		CD = ND, ND = (bb[i+1] - CD) / aa[i+1];
		v1 = GET(0), v2 = GET(src_step);
		a = v1;
		b = CD * 0.5;
		c = (v2 - v1) - (2.0*CD - ND) * 0.33333333333333;
		d = 0.5*(v1 - v2) + (CD + ND) * 0.25;

		for( ; cdx < dst_n ; cdx++)
		{
			real8 tv = 0.0; // total integral sum for this output pixel
			real8 cs = 0.0; // total source length run

			if(t > EPS) // past segment start
			{
				// Adding current segment left-over
				tv += a+b+c+d - t*(a+t*(b+t*(c+t*d))), cs += 1.0 - t, t = 0.0;

				// Moving to the next segment
				if(i<src_n-2)
				{
					i++, curs += src_step;
					CD = ND, ND = (bb[i+1] - CD) / aa[i+1];
					v1 = GET(0), v2 = GET(src_step);
					a = v1;
					b = CD * 0.5;
					c = (v2 - v1) - (2.0*CD - ND) * 0.3333333333;
					d = 0.5*(v1 - v2) + (CD + ND) * 0.25;
				}
			}

			// Adding completely covered segments
			while(cs + 1.0 < k + EPS)
			{
				tv += a+b+c+d, cs += 1.0;

				if(i<src_n-2)
				{
					i++, curs += src_step;
					CD = ND, ND = (bb[i+1] - CD) / aa[i+1];
					v1 = GET(0), v2 = GET(src_step);
					a = v1;
					b = CD * 0.5;
					c = (v2 - v1) - (2.0*CD - ND) * 0.3333333333;
					d = 0.5*(v1 - v2) + (CD + ND) * 0.25;
				}
			}

			// Adding first part of the last segment
			if(cs < k - EPS)
				t = k - cs, tv += t*(a+t*(b+t*(c+t*d)));

			// Normalizing output color
			tv *= _1_k;

			// Bounding output color
			if(tv < 0.0)
				tv = 0.0;
			else if(tv > 1.0)
				tv = 1.0;

			// Setting output color
			SET(tv), curd += dst_step;
		}
	}

#undef SET
#undef GET
}

#define ALPHA_OFFSET 24
#define RED_OFFSET 16
#define GREEN_OFFSET 8
#define BLUE_OFFSET 0

// Sizing

static void scaleimage_nearest(void *p_src_ptr, uint4 p_src_stride, void *p_dst_ptr, uint4 p_dst_stride, uint4 p_src_width, uint4 p_src_height, uint4 p_dst_width, uint4 p_dst_height)
{
	unsigned int t_ix, t_iy;
	t_ix = (65536 * p_src_width) / p_dst_width;
	t_iy = (65536 * p_src_height) / p_dst_height;

	unsigned int t_sy;
	t_sy = 0;

	unsigned int t_src_stride, t_dst_stride;
	t_src_stride = p_src_stride >> 2;
	t_dst_stride = p_dst_stride >> 2;

	unsigned int *t_src_pixel, *t_dst_pixel;
	t_src_pixel = (unsigned int *)p_src_ptr;
	t_dst_pixel = (unsigned int *)p_dst_ptr;

	unsigned int t_dy;
	t_dy = p_dst_height;
	while(t_dy-- > 0)
	{
		unsigned int *t_src_pixel_current;
		t_src_pixel_current = t_src_pixel + (t_sy >> 16) * t_src_stride;

		unsigned int *t_dst_pixel_current;
		t_dst_pixel_current = t_dst_pixel;

		unsigned int t_sx;
		t_sx = 0;

		unsigned int t_dx;
		t_dx = p_dst_width;

		while(t_dx-- > 0)
		{
			*t_dst_pixel_current++ = t_src_pixel_current[t_sx >> 16];
			t_sx += t_ix;
		}

		t_sy += t_iy;
		t_dst_pixel += t_dst_stride;
	}
}

static void scaleimage_box(void *p_src_ptr, uint4 p_src_stride, void *p_dst_ptr, uint4 p_dst_stride, uint4 p_src_width, uint4 p_src_height, uint4 p_dst_width, uint4 p_dst_height, bool p_has_alpha)
{
	scaleimage_nearest(p_src_ptr, p_src_stride, p_dst_ptr, p_dst_stride, p_src_width, p_src_height, p_dst_width, p_dst_height);
}

__forceinline unsigned int packed_bilinear_bounded_4(unsigned int x, unsigned char a, unsigned int y, unsigned char b, unsigned z, unsigned char c, unsigned int w, unsigned char d)
{
	unsigned int u, v;

	u = (x & 0xff00ff) * a + (y & 0xff00ff) * b + (z & 0xff00ff) * c + (w & 0xff00ff) * d + 0x800080;
	u = ((u + ((u >> 8) & 0xff00ff)) >> 8) & 0xff00ff;

	v = ((x >> 8) & 0xff00ff) * a + ((y >> 8) & 0xff00ff) * b + ((z >> 8) & 0xff00ff) * c + ((w >> 8) & 0xff00ff) * d + 0x800080;
	v = (v + ((v >> 8) & 0xff00ff)) & 0xff00ff00;

	return u | v;
}

__forceinline unsigned int packed_bilinear_combine_4(unsigned char x, unsigned char y, unsigned int f00, unsigned int f10, unsigned int f01, unsigned int f11)
{
	unsigned char x_y, ix_y, x_iy, ix_iy;

	unsigned int u;
	u = x * y + 0x80;
	u = (u + (u >> 8)) >> 8;

	x_y = u ;
	ix_y = y - x_y;
	x_iy = x - x_y;
	ix_iy = (255 - y) - x_iy;

	return packed_bilinear_bounded_4(f00, ix_iy, f10, x_iy, f01, ix_y, f11, x_y);
}

static void scaleimage_bilinear(void *p_src_ptr, uint4 p_src_stride, void *p_dst_ptr, uint4 p_dst_stride, uint4 p_src_width, uint4 p_src_height, uint4 p_dst_width, uint4 p_dst_height)
{
	unsigned int t_dst_stride;
	t_dst_stride = p_dst_stride / 4;
	unsigned int *t_dst_pixel;
	t_dst_pixel = (unsigned int *)p_dst_ptr;

	unsigned int t_src_stride;
	t_src_stride = p_src_stride / 4;
	unsigned int *t_src_pixel;
	t_src_pixel = (unsigned int *)p_src_ptr;

	unsigned int t_ax;
	t_ax = p_src_width * 256;
	int t_bx;
	t_bx = p_dst_width;
	unsigned int t_sx;
	t_sx = t_ax / t_bx;
	unsigned int t_tx;
	t_tx = t_ax % t_bx;

	unsigned int t_ay;
	t_ay = p_src_height * 256;
	int t_by;
	t_by = p_dst_height;
	unsigned int t_sy;
	t_sy = t_ay / t_by;
	unsigned int t_ty;
	t_ty = t_ay % t_by;

	unsigned int t_qy;
	t_qy = 0;
	
	int t_ry;
	t_ry = -t_by;

	unsigned int t_y;
	t_y = p_dst_height;
	while(t_y-- > 0)
	{
		unsigned int t_qx;
		t_qx = 0;
		
		int t_rx;
		t_rx = -t_bx;	
		
		unsigned int t_iy, t_fy;
		t_iy = t_qy / 256;
		t_fy = t_qy & 0xFF;

		unsigned int *t_src_pixel_0, *t_src_pixel_1;
		t_src_pixel_0 = t_src_pixel + t_iy * t_src_stride;
		t_src_pixel_1 = t_src_pixel_0;
		if (t_iy < p_src_height - 1)
			t_src_pixel_1 += t_src_stride;

		unsigned int t_x;
		t_x = p_dst_width;

		unsigned int *t_dst_pixel_current;
		t_dst_pixel_current = t_dst_pixel;

		while(t_x-- > 0)
		{
			unsigned int t_ix, t_fx;
			t_ix = t_qx / 256;
			t_fx = t_qx & 0xFF;

			unsigned int t_p00, t_p10, t_p01, t_p11;
			t_p00 = t_src_pixel_0[t_ix];
			t_p01 = t_src_pixel_1[t_ix];
			if (t_ix < p_src_width - 1)
			{
				t_p10 = t_src_pixel_0[t_ix + 1];
				t_p11 = t_src_pixel_1[t_ix + 1];
			}
			else
			{
				t_p10 = t_p00;
				t_p11 = t_p01;
			}

			*t_dst_pixel_current = packed_bilinear_combine_4(t_fx, t_fy, t_p00, t_p10, t_p01, t_p11);
			t_dst_pixel_current++;

			t_qx += t_sx;
			t_rx += t_tx;
			if (t_rx >= 0)
			{
				t_qx++;
				t_rx -= t_bx;
			}
		}

		t_dst_pixel += t_dst_stride;

		t_qy += t_sy;
		t_ry += t_ty;
		if (t_ry >= 0)
		{
			t_qy++;
			t_ry -= t_by;
		}
	}
}

// (False if there is no memory for it)
static bool scaleimage_bicubic(void *p_src_ptr, uint4 p_src_stride, void *p_dst_ptr, uint4 p_dst_stride, uint4 p_src_width, uint4 p_src_height, uint4 p_dst_width, uint4 p_dst_height)
{
	int i;

	// Temporary resizes rows data
	const int tmp_bytes_per_line = p_dst_width << 2;

	uint1* const tmp_data = new (nothrow) uint1[tmp_bytes_per_line * p_src_height];

	// Temporary derivative arrays
	real8* aa;
	real8* bb;

	if(p_src_width > p_src_height)
		aa = new (nothrow) real8[p_src_width], bb = new (nothrow) real8[p_src_width];
	else
		aa = new (nothrow) real8[p_src_height], bb = new (nothrow) real8[p_src_height];

	if (tmp_data == nullptr || aa == nullptr || bb == nullptr)
	{
		delete[] bb;
		delete[] aa;
		delete[] tmp_data;
		return OXTErrorThrowOutOfMemory();
	}

	// Clearing temp and destination data
	memset(tmp_data, 0, tmp_bytes_per_line * p_src_height);
	memset(p_dst_ptr, 0, p_dst_stride * p_dst_height);

	// resizing rows
	for(i=0 ; i< (signed)p_src_height ; i++)
	{
		// R
		resize_seq_32_32(	(const uint1*)p_src_ptr + i * p_src_stride, p_src_width, 4,
		                  (uint1*)tmp_data + i * tmp_bytes_per_line, p_dst_width, 4,
		                  RED_OFFSET,
		                  aa, bb);

		// G
		resize_seq_32_32(	(const uint1*)p_src_ptr + i * p_src_stride, p_src_width, 4,
		                  (uint1*)tmp_data + i * tmp_bytes_per_line, p_dst_width, 4,
		                  GREEN_OFFSET,
		                  aa, bb);

		// B
		resize_seq_32_32(	(const uint1*)p_src_ptr + i * p_src_stride, p_src_width, 4,
		                  (uint1*)tmp_data + i * tmp_bytes_per_line, p_dst_width, 4,
		                  BLUE_OFFSET,
		                  aa, bb);

		// A
		resize_seq_32_32(	(const uint1*)p_src_ptr + i * p_src_stride, p_src_width, 4,
		                  (uint1*)tmp_data + i * tmp_bytes_per_line, p_dst_width, 4,
		                  ALPHA_OFFSET,
		                  aa, bb);
	}

	// resizing cols
	for(i=0 ; i< (signed)p_dst_width ; i++)
	{
		// R
		resize_seq_32_32(	(const uint1*)tmp_data + (i << 2), p_src_height, tmp_bytes_per_line,
		                  (uint1*)p_dst_ptr + (i << 2), p_dst_height, p_dst_stride,
		                  RED_OFFSET,
		                  aa, bb);

		// G
		resize_seq_32_32(	(const uint1*)tmp_data + (i << 2), p_src_height, tmp_bytes_per_line,
		                  (uint1*)p_dst_ptr + (i << 2), p_dst_height, p_dst_stride,
		                  GREEN_OFFSET,
		                  aa, bb);

		// B
		resize_seq_32_32(	(const uint1*)tmp_data + (i << 2), p_src_height, tmp_bytes_per_line,
		                  (uint1*)p_dst_ptr + (i << 2), p_dst_height, p_dst_stride,
		                  BLUE_OFFSET,
		                  aa, bb);

		// A
		resize_seq_32_32(	(const uint1*)tmp_data + (i << 2), p_src_height, tmp_bytes_per_line,
		                  (uint1*)p_dst_ptr + (i << 2), p_dst_height, p_dst_stride,
		                  ALPHA_OFFSET,
		                  aa, bb);
	}	

	delete[] bb;
	delete[] aa;
	delete[] tmp_data;
	return true;
}

bool OXTImageScaleBitmap(OXTImageBitmap *p_src_bitmap, uindex_t p_width, uindex_t p_height, uint8_t p_quality, OXTImageBitmap *&r_scaled)
{
	if (!OXTImageBitmapCreate(p_width, p_height, r_scaled))
		return false;

	/* If the target bitmap has 0 pixels, then no scaling is required. */
	if (0 == p_width || 0 == p_height)
	{
		return true;
	}

	uindex_t owidth = p_src_bitmap->width;
	uindex_t oheight = p_src_bitmap->height;

	uint32_t *t_src_ptr = p_src_bitmap->data;
	uindex_t t_src_stride = p_src_bitmap->stride;
	uint32_t *t_dst_ptr = r_scaled->data;
	uindex_t t_dst_stride = r_scaled->stride;

	/* OVERHAUL - REVISIT - keep transparency flags of source image, unless BILINEAR or BICUBIC in which case assume
	 * scaled image has alpha if source has transparency */
	r_scaled->has_transparency = p_src_bitmap->has_transparency;
	r_scaled->has_alpha = p_src_bitmap->has_alpha;
	if (p_quality == INTERPOLATION_BILINEAR || p_quality == INTERPOLATION_BICUBIC)
		r_scaled->has_alpha = p_src_bitmap->has_transparency;
	
	// MW-2013-04-05: [[ Bug 10812 ]] Make sure we pass whether the image has transparency through to the box
	//   filter - otherwise nearest is used.
	if (p_quality == INTERPOLATION_NEAREST)
		scaleimage_nearest(t_src_ptr, t_src_stride, t_dst_ptr, t_dst_stride, owidth, oheight, p_width, p_height);
	else if (p_quality == INTERPOLATION_BOX)
		scaleimage_box(t_src_ptr, t_src_stride, t_dst_ptr, t_dst_stride, owidth, oheight, p_width, p_height, p_src_bitmap -> has_transparency);
	else if (p_quality == INTERPOLATION_BILINEAR)
		scaleimage_bilinear(t_src_ptr, t_src_stride, t_dst_ptr, t_dst_stride, owidth, oheight, p_width, p_height);
	else if (p_quality == INTERPOLATION_BICUBIC &&
			 !scaleimage_bicubic(t_src_ptr, t_src_stride, t_dst_ptr, t_dst_stride, owidth, oheight, p_width, p_height))
	{
		OXTImageFreeBitmap(r_scaled);
		r_scaled = nullptr;
		return false;
	}

	return true;
}

static inline void OXTSwap(uint32_t &x_a, uint32_t &x_b)
{
	uint32_t t_tmp;
	t_tmp = x_a;
	x_a = x_b;
	x_b = t_tmp;
}

void OXTImageFlipBitmapInPlaceVertical(OXTImageBitmap *p_bitmap)
{
	if (p_bitmap == nil)
		return;

	uint8_t *t_src_ptr, *t_dst_ptr;
	t_src_ptr = t_dst_ptr = (uint8_t*)p_bitmap->data;
	t_dst_ptr += (p_bitmap->height - 1) * (p_bitmap->stride);

	for (uint32_t y = 0; y < p_bitmap->height / 2; y++)
	{
		uint32_t *t_src_pixel, *t_dst_pixel;
		t_src_pixel = (uint32_t*)t_src_ptr;
		t_dst_pixel = (uint32_t*)t_dst_ptr;

		for (uint32_t x = 0; x < p_bitmap->width; x++)
		{
			OXTSwap(*t_dst_pixel++, *t_src_pixel++);
		}

		t_src_ptr += p_bitmap->stride;
		t_dst_ptr -= p_bitmap->stride;
	}
}

void OXTImageFlipBitmapInPlaceHorizontal(OXTImageBitmap *p_bitmap)
{
	if (p_bitmap == nil)
		return;

	uint8_t *t_src_ptr, *t_dst_ptr;
	t_src_ptr = t_dst_ptr = (uint8_t*)p_bitmap->data;
	t_dst_ptr += (p_bitmap->width - 1) * sizeof(uint32_t);

	for (uint32_t y = 0; y < p_bitmap->height; y++)
	{
		uint32_t *t_src_pixel, *t_dst_pixel;
		t_src_pixel = (uint32_t*)t_src_ptr;
		t_dst_pixel = (uint32_t*)t_dst_ptr;

		for (uint32_t x = 0; x < p_bitmap->width / 2; x++)
			OXTSwap(*t_dst_pixel--, *t_src_pixel++);

		t_src_ptr += p_bitmap->stride;
		t_dst_ptr += p_bitmap->stride;
	}
}

void OXTImageFlipBitmapInPlaceHV(OXTImageBitmap *p_bitmap)
{
	if (p_bitmap == nil)
		return;

	uint8_t *t_src_ptr, *t_dst_ptr;
	t_src_ptr = t_dst_ptr = (uint8_t*)p_bitmap->data;
	t_dst_ptr += (p_bitmap->height - 1) * p_bitmap->stride + (p_bitmap->width - 1) * sizeof(uint32_t);

	for (uint32_t y = 0; y < p_bitmap->height; y++)
	{
		uint32_t *t_src_pixel, *t_dst_pixel;
		t_src_pixel = (uint32_t*)t_src_ptr;
		t_dst_pixel = (uint32_t*)t_dst_ptr;

		for (uint32_t x = 0; x < p_bitmap->width / 2; x++)
			OXTSwap(*t_dst_pixel--, *t_src_pixel++);

		t_src_ptr += p_bitmap->stride;
		t_dst_ptr -= p_bitmap->stride;
	}
}

void OXTImageFlipBitmapInPlace(OXTImageBitmap *p_bitmap, bool p_horizontal, bool p_vertical)
{
	if (p_bitmap == nil)
		return;

	if (p_horizontal && p_vertical)
		OXTImageFlipBitmapInPlaceHV(p_bitmap);
	else if (p_horizontal)
		OXTImageFlipBitmapInPlaceHorizontal(p_bitmap);
	else if (p_vertical)
		OXTImageFlipBitmapInPlaceVertical(p_bitmap);
}

////////////////////////////////////////////////////////////////////////////////

template <uint1 quality>
bool OXTImageRotateRotate(OXTImageBitmap *p_src, real64_t p_angle, uint32_t p_backing_color, OXTImageBitmap *&r_rotated);

bool OXTImageRotateBitmap(OXTImageBitmap *p_src, real64_t p_angle, uint8_t p_quality, uint32_t p_backing_color, OXTImageBitmap *&r_rotated)
{
	bool t_success = true;

	OXTImageBitmap *t_midimage = nil;

	if (p_angle > 45.0 && p_angle <= 135.0)
	{
		p_angle -= 90.0;
		t_success = OXTImageBitmapCreate(p_src->height, p_src->width, t_midimage);

		if (t_success)
		{
			for (uindex_t y = 0; y < p_src->height; y++)
				for (uindex_t x = 0; x < p_src->width; x++)
					OXTImageBitmapSetPixel(t_midimage, y, p_src->width - x - 1,
					OXTImageBitmapGetPixel(p_src, x, y));
		}
	}
	else if (p_angle > 135.0 && p_angle <= 225.0)
	{
		p_angle -= 180.0;
		t_success = OXTImageBitmapCreate(p_src->width, p_src->height, t_midimage);

		if (t_success)
		{
			for (uindex_t y = 0; y < p_src->height; y++)
				for (uindex_t x = 0; x < p_src->width; x++)
					OXTImageBitmapSetPixel(t_midimage, p_src->width - x - 1, p_src->height - y - 1,
					OXTImageBitmapGetPixel(p_src, x, y));
		}
	}
	else if ((p_angle > 225.0) && (p_angle <= 315.0))
	{
		p_angle -= 270.0;
		t_success = OXTImageBitmapCreate(p_src->height, p_src->width, t_midimage);

		if (t_success)
		{
			for (uindex_t y = 0; y < p_src->height; y++)
				for (uindex_t x = 0; x < p_src->width; x++)
					OXTImageBitmapSetPixel(t_midimage, p_src-> height - y - 1, x,
					OXTImageBitmapGetPixel(p_src, x, y));
		}
	}

	if (t_success && t_midimage != nil)
	{
		t_midimage->has_transparency = p_src->has_transparency;
		t_midimage->has_alpha = p_src->has_alpha;
		p_src = t_midimage;
	}

	if (t_success && p_angle == 0)
	{
		if (t_midimage == nil)
			return OXTImageCopyBitmap(p_src, r_rotated);

		r_rotated = t_midimage;
		return true;
	}

	if (t_success)
	{
		if (p_quality == INTERPOLATION_BOX)
			t_success = OXTImageRotateRotate<INTERPOLATION_BOX>(p_src, p_angle, p_backing_color, r_rotated);
		else
			t_success = OXTImageRotateRotate<INTERPOLATION_BILINEAR>(p_src, p_angle, p_backing_color, r_rotated);
	}

	OXTImageFreeBitmap(t_midimage);

	return t_success;
}

template <uint1 quality>
bool OXTImageRotateRotate(OXTImageBitmap *p_src, real64_t p_angle, uint32_t p_backing_color, OXTImageBitmap *&r_rotated)
{
	if (p_angle == 0)
		return OXTImageCopyBitmap(p_src, r_rotated);

	real8 t_angle = p_angle * M_PI / 180.0;
	real8 t_cos = cos(t_angle);
	real8 t_sin = sin(t_angle);

	uint2 t_width = OXTRealToInteger<uint2>(ceil(p_src->width * fabs(t_cos) + p_src->height * fabs(t_sin)));
	uint2 t_height = OXTRealToInteger<uint2>(ceil(p_src->width * fabs(t_sin) + p_src->height * fabs(t_cos)));

	if (!OXTImageBitmapCreate(t_width, t_height, r_rotated))
		return false;

	int4 t_icos = (int4) (256 * t_cos);
	int4 t_isin = (int4) (256 * t_sin);

	int4 t_isinh = t_isin * - (t_height >> 1);
	int4 t_icosh = t_icos * - (t_height >> 1);
	int4 t_icosw = t_icos * - (t_width >> 1);
	int4 t_isinw = t_isin * - (t_width >> 1);

	t_icosw += -t_isinh + (p_src->width << 7);
	t_isinw += t_icosh + (p_src->height << 7);

	uint8_t *t_dst_ptr = (uint8_t*)r_rotated->data;
	for (uint2 t_y=0; t_y < t_height; t_y++)
	{
		int4 t_xinc = t_icosw;
		int4 t_yinc = t_isinw;

		uint32_t *t_dst_row = (uint32_t*)t_dst_ptr;
		t_dst_ptr += r_rotated->stride;
		for (uint2 t_x=0; t_x < t_width; t_x++)
		{
			int4 t_ix, t_iy;
			uint4 t_rem_x, t_rem_y;
			t_ix = t_xinc >> 8;  t_iy = t_yinc >> 8;
			t_rem_x = t_xinc & 0xFF;  t_rem_y = t_yinc & 0xFF;
			t_xinc += t_icos;
			t_yinc += t_isin;
			
			uint4 t_pixel;

			if (quality == INTERPOLATION_BOX)
			{
				if (t_ix < 0 || t_ix >= (int4)p_src->width || t_iy < 0 || t_iy >= (int4)p_src->height)
					t_pixel = p_backing_color;
				else
					t_pixel = OXTImageBitmapGetPixel(p_src, t_ix, t_iy);
			}
			else
			{
				if (t_ix < -1 || t_ix >= (int4)p_src->width || t_iy < -1 || t_iy >= (int4)p_src->height)
					t_pixel = p_backing_color;
				else
				{
					uint4 t_p1, t_p2, t_p3, t_p4;
					uint4 t_pleft, t_pright;
					if (t_ix == -1)
					{
						t_pleft = p_backing_color;
						if (t_iy == -1)
						{
							t_p2 = p_backing_color;
							t_p4 = OXTImageBitmapGetPixel(p_src, t_ix + 1, t_iy + 1);
						}
						else if (t_iy == (int4)p_src->height - 1)
						{
							t_p2 = OXTImageBitmapGetPixel(p_src, t_ix + 1, t_iy);
							t_p4 = p_backing_color;
						}
						else
						{
							t_p2 = OXTImageBitmapGetPixel(p_src, t_ix + 1, t_iy);
							t_p4 = OXTImageBitmapGetPixel(p_src, t_ix + 1, t_iy + 1);
						}
						t_pright = packed_bilinear_bounded(t_p2, 255 - t_rem_y, t_p4, t_rem_y);
						t_pixel = packed_bilinear_bounded(t_pleft, 255 - t_rem_x, t_pright, t_rem_x);
					}
					else if (t_iy == -1)
					{
						t_pleft = p_backing_color;
						if (t_ix == (int4)p_src->width - 1)
						{
							t_p3 = OXTImageBitmapGetPixel(p_src, t_ix, t_iy + 1);
							t_p4 = p_backing_color;
						}
						else
						{
							t_p3 = OXTImageBitmapGetPixel(p_src, t_ix, t_iy + 1);
							t_p4 = OXTImageBitmapGetPixel(p_src, t_ix + 1, t_iy + 1);
						}
						t_pright = packed_bilinear_bounded(t_p3, 255 - t_rem_x, t_p4, t_rem_x);
						t_pixel = packed_bilinear_bounded(t_pleft, 255 - t_rem_y, t_pright, t_rem_y);
					}
					else if (t_ix == (int4)p_src->width - 1)
					{
						t_pright = p_backing_color;
						if (t_iy == (int4)p_src->height - 1)
						{
							t_p1 = OXTImageBitmapGetPixel(p_src, t_ix, t_iy);
							t_p3 = p_backing_color;
						}
						else
						{
							t_p1 = OXTImageBitmapGetPixel(p_src, t_ix, t_iy);
							t_p3 = OXTImageBitmapGetPixel(p_src, t_ix, t_iy + 1);
						}
						t_pleft = packed_bilinear_bounded(t_p1, 255 - t_rem_y, t_p3, t_rem_y);
						t_pixel = packed_bilinear_bounded(t_pleft, 255 - t_rem_x, t_pright, t_rem_x);
					}
					else if (t_iy == (int4)p_src->height - 1)
					{
						t_pright = p_backing_color;
						t_p1 = OXTImageBitmapGetPixel(p_src, t_ix, t_iy);
						t_p2 = OXTImageBitmapGetPixel(p_src, t_ix + 1, t_iy);
						t_pleft = packed_bilinear_bounded(t_p1, 255 - t_rem_x, t_p2, t_rem_x);
						t_pixel = packed_bilinear_bounded(t_pleft, 255 - t_rem_y, t_pright, t_rem_y);
					}
					else
					{
						t_p1 = OXTImageBitmapGetPixel(p_src, t_ix, t_iy);
						t_p2 = OXTImageBitmapGetPixel(p_src, t_ix + 1, t_iy);
						t_p3 = OXTImageBitmapGetPixel(p_src, t_ix, t_iy + 1);
						t_p4 = OXTImageBitmapGetPixel(p_src, t_ix + 1, t_iy + 1);

						t_pleft = packed_bilinear_bounded(t_p1, 255 - t_rem_y, t_p3, t_rem_y);
						t_pright = packed_bilinear_bounded(t_p2, 255 - t_rem_y, t_p4, t_rem_y);
						t_pixel = packed_bilinear_bounded(t_pleft, 255 - t_rem_x, t_pright, t_rem_x);
					}
				}
			}
			*t_dst_row++ = t_pixel;
		}
		t_icosw -= t_isin;
		t_isinw += t_icos;
	}
	
	/* OVERHAUL - REVISIT - rotated images will have added transparency & alpha at the edges */
	r_rotated->has_transparency = r_rotated->has_alpha = true;

	return true;
}

////////////////////////////////////////////////////////////////////////////////

// IM-2013-11-06: [[ RefactorGraphics ]] Return a copy of the bitmap with the given transform applied
// IM-2014-05-12: [[ ImageRepUpdate ]] Modify function to take OXTGImage parameter
// IM-2014-09-02: [[ Bug 13295 ]] Add optional target size param.
bool OXTImageBitmapCreateWithTransformedOXTGImage(OXTGImageRef p_src, OXTGAffineTransform p_transform, OXTGImageFilter p_quality, const OXTGIntegerSize *p_target_size, OXTImageBitmap *&r_bitmap)
{
	if (p_src == nil)
		return false;
	
	bool t_success;
	
	OXTGRectangle t_image_rect;
	t_image_rect = OXTGRectangleMake(0, 0, OXTGImageGetWidth(p_src), OXTGImageGetHeight(p_src));
	
	// IM-2013-11-06: [[ Bug 11390 ]] Calculate target bitmap dimensions by transforming the source image rect.
	OXTGRectangle t_trans_rect;
	t_trans_rect = OXTGRectangleApplyAffineTransform(t_image_rect, p_transform);
	
	uint32_t t_trans_width, t_trans_height;
	if (p_target_size != nil)
	{
		// IM-2014-09-02: [[ Bug 13295 ]] Adjust transform to fit transformed image within target size
		p_transform = OXTGAffineTransformConcat(OXTGAffineTransformMakeScale(p_target_size->width / t_trans_rect.size.width, p_target_size->height / t_trans_rect.size.height), p_transform);
		t_trans_width = p_target_size->width;
		t_trans_height = p_target_size->height;
	}
	else
	{
		t_trans_width = OXTRealToInteger<uint32_t>(ceilf(t_trans_rect.size.width));
		t_trans_height = OXTRealToInteger<uint32_t>(ceilf(t_trans_rect.size.height));
	}

	OXTImageBitmap *t_bitmap;
	t_bitmap = nil;
	
	t_success = OXTImageBitmapCreate(t_trans_width, t_trans_height, t_bitmap);
	
	OXTGContextRef t_context;
	t_context = nil;
	
	if (t_success)
	{
		OXTImageBitmapClear(t_bitmap);
		t_success = OXTGContextCreateWithPixels(t_bitmap->width, t_bitmap->height, t_bitmap->stride, t_bitmap->data, true, t_context);
	}
	
	if (t_success)
	{
		OXTGContextConcatCTM(t_context, p_transform);
		OXTGContextDrawImage(t_context, p_src, t_image_rect, p_quality);
		
		// (Without memory for it there is nothing in the bitmap)
		t_success = OXTGContextIsValid(t_context) || !OXTNoMemoryIsWhy();
		OXTImageBitmapCheckTransparency(t_bitmap);
	}
	
	OXTGContextRelease(t_context);
	
	if (t_success)
		r_bitmap = t_bitmap;
	else
		OXTImageFreeBitmap(t_bitmap);
	
	return t_success;
}
