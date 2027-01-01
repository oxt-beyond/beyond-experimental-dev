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

#include "gtest/gtest.h"

#include "foundation.h"
#include "graphics.h"

#include <vector>

// A path of many points asks for its memory before Skia does, which ends the program when there is
// none (libgraphics/src/path.cpp). However it is made, it has each of its points once, in order, and
// it is drawn as it always was.

namespace
{

const uindex_t kCount = 20000;

OXTGPoint PointAt(uindex_t p_index)
{
	return OXTGPointMake(OXTGFloat((p_index * 7919) % 1000), OXTGFloat((p_index * 7907) % 997));
}

struct Found
{
	std::vector<OXTGPoint> points;
	int moves = 0;
	int lines = 0;
	int ends = 0;
};

bool FindPoints(void *p_context, OXTGPathCommand p_command, OXTGPoint *p_points, uint32_t p_count)
{
	Found *t_found = static_cast<Found *>(p_context);
	if (p_command == kOXTGPathCommandMoveTo)
		t_found -> moves++;
	else if (p_command == kOXTGPathCommandLineTo)
		t_found -> lines++;
	else
		t_found -> ends++;
	for (uint32_t i = 0; i < p_count; i++)
		t_found -> points . push_back(p_points[i]);
	return true;
}

void ExpectAllPoints(OXTGPathRef p_path)
{
	ASSERT_TRUE(OXTGPathIsValid(p_path));
	Found t_found;
	ASSERT_TRUE(OXTGPathIterate(p_path, FindPoints, &t_found));
	EXPECT_EQ(1, t_found . moves);
	EXPECT_EQ(int(kCount) - 1, t_found . lines);
	ASSERT_EQ(size_t(kCount), t_found . points . size());
	for (uindex_t i = 0; i < kCount; i++)
	{
		OXTGPoint t_point = PointAt(i);
		ASSERT_EQ(t_point . x, t_found . points[i] . x) << i;
		ASSERT_EQ(t_point . y, t_found . points[i] . y) << i;
	}
}

}

TEST(large_paths, line_by_line)
{
	OXTGPathRef t_path = nil;
	ASSERT_TRUE(OXTGPathCreateMutable(t_path));
	OXTGPathMoveTo(t_path, PointAt(0));
	for (uindex_t i = 1; i < kCount; i++)
		OXTGPathLineTo(t_path, PointAt(i));
	ExpectAllPoints(t_path);

	// Nor is anything lost when one is made from another
	OXTGPathRef t_copy = nil;
	OXTGPathMutableCopy(t_path, t_copy);
	ExpectAllPoints(t_copy);
	OXTGPathAddPath(t_copy, t_path);
	ASSERT_TRUE(OXTGPathIsValid(t_copy));
	Found t_found;
	ASSERT_TRUE(OXTGPathIterate(t_copy, FindPoints, &t_found));
	EXPECT_EQ(2, t_found . moves);
	EXPECT_EQ(size_t(kCount) * 2, t_found . points . size());
	ExpectAllPoints(t_path);
	OXTGPathRelease(t_copy);
	OXTGPathRelease(t_path);
}

TEST(large_paths, all_lines_at_once)
{
	std::vector<OXTGPoint> t_points;
	for (uindex_t i = 0; i < kCount; i++)
		t_points . push_back(PointAt(i));

	OXTGPathRef t_path = nil;
	ASSERT_TRUE(OXTGPathCreateMutable(t_path));
	OXTGPathAddPolyline(t_path, t_points . data(), kCount);
	ExpectAllPoints(t_path);
	OXTGPathRelease(t_path);
}

// A path that is none takes nothing, and is not looked at
TEST(large_paths, no_path)
{
	OXTGPathMoveTo(nil, PointAt(0));
	OXTGPathLineTo(nil, PointAt(1));
	EXPECT_FALSE(OXTGPathIsValid(nil));
}

// A disc of many short lines is filled and has an edge, as a small one does
TEST(large_paths, drawn)
{
	const uint32_t kSize = 200;
	std::vector<OXTGPoint> t_points;
	for (uindex_t i = 0; i < kCount; i++)
	{
		double t_angle = 2 * M_PI * i / kCount;
		t_points . push_back(OXTGPointMake(OXTGFloat(100 + 80 * cos(t_angle)), OXTGFloat(100 + 80 * sin(t_angle))));
	}

	OXTGContextRef t_context = nil;
	ASSERT_TRUE(OXTGContextCreate(kSize, kSize, true, t_context));
	OXTGContextSetFillRGBAColor(t_context, 1, 0, 0, 1);
	OXTGContextBeginPath(t_context);
	OXTGContextAddPolygon(t_context, t_points . data(), kCount);
	OXTGContextFill(t_context);
	OXTGContextSetStrokeRGBAColor(t_context, 0, 0, 1, 1);
	OXTGContextSetStrokeWidth(t_context, 6);
	OXTGContextBeginPath(t_context);
	OXTGContextAddPolygon(t_context, t_points . data(), kCount);
	OXTGContextStroke(t_context);
	ASSERT_TRUE(OXTGContextIsValid(t_context));

	const uint32_t *t_pixels = static_cast<const uint32_t *>(OXTGContextGetPixelPtr(t_context));
	EXPECT_EQ(OXTGPixelPackNative(255, 0, 0, 255), t_pixels[100 * kSize + 100]);
	EXPECT_EQ(OXTGPixelPackNative(0, 0, 255, 255), t_pixels[100 * kSize + 180]);
	EXPECT_EQ(0u, t_pixels[100 * kSize + 190]);
	EXPECT_EQ(0u, t_pixels[5 * kSize + 5]);
	OXTGContextRelease(t_context);
}
