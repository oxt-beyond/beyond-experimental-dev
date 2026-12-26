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

// OXT-Beyond: two things about the pictures that a Windows theme is made of
// (w32theme.cpp).
//
// How many points a part of the theme needs (MCThemePointsForPixels, for
// MCNativeTheme::getwidgetrect). Windows says how large a part is in pixels of
// the screen, and has a larger picture of it for each scale: a slider's knob is
// 11 by 19 pixels at 100 percent and 15 by 27 at 150. The engine lays out in
// points, and took those pixels for points. At 150 percent the knob was 15 by
// 27 points, so 23 by 41 pixels: a blurred picture that did not fit into the
// sliders made for the usual knob, which cut its tip off.
//
// When a picture has to be fitted into its place (MCThemePictureNeedsFitting
// and what follows it, for MCThemeDraw). The theme has the check mark, the
// arrow of a menu or a slider's knob in the size that the screen shows, and
// leaves it that small in a larger place. A printed page is drawn four times
// as large as the card, so a check box was a quarter of its size there. (On a
// screen of 125 percent or more Windows enlarges some of them by itself, which
// MCThemePictureGrows finds out.)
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

// Whether a picture for a screen of p_screen_scale (1.5 at 150 percent) has to
// be fitted into a place that is drawn at p_scale: from a quarter larger than
// on the screen. In a place that is only a little larger, the picture in its
// own size is sharper and hardly smaller; in a smaller one Windows reduces it.
inline bool MCThemePictureNeedsFitting(float p_scale, float p_screen_scale)
{
	return p_screen_scale > 0 && p_scale >= p_screen_scale * 1.25f;
}

// How many pixels long a part of p_points is on a screen of p_screen_scale, to
// the nearest whole one: a check box, 13 points, is 20 at 150 percent, which is
// how large Windows' picture for that scale is.
inline int32_t MCThemePicturePixels(int32_t p_points, float p_screen_scale)
{
	int32_t t_pixels = (int32_t)(p_points * p_screen_scale + 0.5f);
	return t_pixels > 1 ? t_pixels : 1;
}

// Whether a picture grows with its place, or nearly so: Windows says that it
// draws it p_usual pixels long in the place that it has on the screen, of p_size
// pixels, and p_drawn pixels long in one of p_place. (A knob keeps its shape, so
// it does not always fill its place: at 125 percent it is 22 pixels high in one
// of 24, and 70 in one of 76.)
inline bool MCThemePictureGrows(int32_t p_usual, int32_t p_size, int32_t p_drawn, int32_t p_place)
{
	return p_usual > 0 && 10 * (int64_t)p_drawn * p_size >= 9 * (int64_t)p_usual * p_place;
}

// How many pixels at each side of a part, which is p_width by p_height on a
// screen of p_screen_scale, are its frame and not its picture, when they are
// p_frame at 100 percent: two in the button of a combo box. (Rounded down, so
// that no end of an arrow counts as frame.) None when nothing would be left for
// the picture; it is fitted with its frame then.
inline int32_t MCThemePictureFrame(int32_t p_width, int32_t p_height, int32_t p_frame, float p_screen_scale)
{
	int32_t t_frame = (int32_t)(p_frame * p_screen_scale);
	int32_t t_least = p_width < p_height ? p_width : p_height;
	return t_frame > 0 && t_least > 2 * t_frame ? t_frame : 0;
}

// Where a line p_at pixels from the start of a part that is p_size pixels long
// on the screen lies in a place of p_place pixels, to the nearest whole one.
inline int32_t MCThemePictureLine(int32_t p_at, int32_t p_size, int32_t p_place)
{
	if (p_size <= 0)
		return 0;
	return (int32_t)((2 * (int64_t)p_at * p_place + p_size) / (2 * (int64_t)p_size));
}

#endif
