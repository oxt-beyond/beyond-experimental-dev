/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

// OXT-Beyond: how many points a part of the Windows theme needs (w32theme.cpp,
// MCNativeTheme::getwidgetrect). Windows says how large a part is in pixels of
// the screen, and has a larger picture of it for each scale: a slider's knob is
// 11 by 19 pixels at 100 percent and 15 by 27 at 150. The engine lays out in
// points, and took those pixels for points. At 150 percent the knob was 15 by
// 27 points, so 23 by 41 pixels: a blurred picture that did not fit into the
// sliders made for the usual knob, which cut its tip off.
//
// Plain C++ with no platform calls, so that the C++ tests (engine/test/
// test_theme_pixels.cpp) run it on every platform.

#ifndef THEME_PIXELS_H
#define THEME_PIXELS_H

#include <stdint.h>

// The fewest points that hold p_pixels whole pixels wherever they begin, on a
// screen of p_dpi dots per inch (96 is 100 percent, where a point is a pixel
// and nothing changes). Rounding up is not enough: at 150 percent every other
// point begins in the middle of a pixel, so 10 points hold 15 whole pixels in
// one place and 14 in the next. Windows shrinks a picture that has too few,
// and the knob would change its size while it is dragged. 11 points hold 16
// everywhere.
inline int32_t MCThemePointsForPixels(int32_t p_pixels, int32_t p_dpi)
{
	if (p_pixels <= 0 || p_dpi <= 0)
		return p_pixels;

	// Points begin at steps of this many 96ths of a pixel (the greatest
	// common divisor of the two), so what is lost at the two ends is at most
	// a pixel less one step.
	int32_t t_step = 96;
	for (int32_t t_rest = p_dpi; t_rest != 0; )
	{
		int32_t t_next = t_step % t_rest;
		t_step = t_rest;
		t_rest = t_next;
	}

	return (96 * p_pixels + (96 - t_step) + p_dpi - 1) / p_dpi;
}

#endif
