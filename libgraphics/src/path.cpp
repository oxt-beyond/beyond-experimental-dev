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

#include <SkCanvas.h>
#include <SkPaint.h>
#include <SkBitmap.h>
#include <SkDashPathEffect.h>

////////////////////////////////////////////////////////////////////////////////

static void OXTGPathDestroy(OXTGPathRef self)
{
	if (self != NULL)
	{
		if (self -> path != NULL)
			delete self -> path;
	}
	OXTMemoryDelete(self);
}

bool OXTGPathCreateMutable(OXTGPathRef& r_path)
{
	bool t_success;
	t_success = true;
	
	__OXTGPath *t_path;
	t_path = NULL;
	
	if (t_success)
		t_success = OXTMemoryNew(t_path);
	
	if (t_success)
	{
		t_path -> path = new (nothrow) SkPath();
		t_success = t_path -> path != NULL;
	}
	
	if (t_success)
	{
		t_path -> is_valid = true;
		t_path -> references = 1;
		t_path -> is_mutable = true;
	}
	
	if (t_success)
		r_path = t_path;
	else
	{
		OXTGPathDestroy(t_path);
		r_path = NULL;
	}
	
	return t_success;
}

OXTGPathRef OXTGPathRetain(OXTGPathRef self)
{
	if (self != NULL)
		self -> references++;
	return self;
}

void OXTGPathRelease(OXTGPathRef self)
{
	if (self != NULL)
	{
		self -> references--;
		if (self -> references <= 0)
			OXTGPathDestroy(self);
	}
}

////////////////////////////////////////////////////////////////////////////////

bool OXTGPathIsValid(OXTGPathRef self)
{
	return self != NULL && 	self -> is_valid;
}

bool OXTGPathIsMutable(OXTGPathRef self)
{
	return self -> is_mutable;
}

bool OXTGPathIsEmpty(OXTGPathRef self)
{
	return self -> path -> isEmpty();
}

bool OXTGPathIsEqualTo(OXTGPathRef a, OXTGPathRef b)
{
	return *a->path == *b->path;
}

////////////////////////////////////////////////////////////////////////////////

void OXTGPathCopy(OXTGPathRef self, OXTGPathRef& r_new_path)
{
	if (!OXTGPathIsValid(self))
		r_new_path = nil;
	else if(!self -> is_mutable)
		r_new_path = OXTGPathRetain(self);
	else
	{
		OXTGPathRef t_new_path;
		OXTGPathCreateMutable(t_new_path);
		if (OXTGPathIsValid(t_new_path))
			OXTGPathAddPath(t_new_path, self);
		if (OXTGPathIsValid(t_new_path))
		{	
			t_new_path -> is_mutable = false;
			r_new_path = t_new_path;
		}
		else
		{
			OXTGPathDestroy(t_new_path);
			r_new_path = nil;
		}
	}
}

void OXTGPathCopyAndRelease(OXTGPathRef self, OXTGPathRef& r_new_path)
{
	if (!OXTGPathIsValid(self))
		r_new_path = nil;
	else if (!self -> is_mutable)
		r_new_path = self;
	else if (self -> references == 1)
	{
		self -> is_mutable = false;
		r_new_path = self;
	}
	else
	{
		OXTGPathCopy(self, r_new_path);
		if (OXTGPathIsValid(r_new_path))
			OXTGPathRelease(self);
	}
}

void OXTGPathMutableCopy(OXTGPathRef self, OXTGPathRef& r_new_path)
{
	OXTGPathRef t_new_path;
	t_new_path = nil;
	
	if (OXTGPathIsValid(self))
	{
		OXTGPathCreateMutable(t_new_path);
		OXTGPathAddPath(t_new_path, self);
	}
	
	if (OXTGPathIsValid(t_new_path))
		r_new_path = t_new_path;
	else
	{
		OXTGPathDestroy(t_new_path);
		r_new_path = nil;
	}
}

////////////////////////////////////////////////////////////////////////////////

struct OXTGPathMutableCopySubpathsContext
{
	int32_t first_subpath;
	int32_t last_subpath;
	int32_t current_subpath;
	
	OXTGPathRef path;
	
	bool done;
};

bool OXTGPathMutableCopySubpathsCallback(void *p_context, OXTGPathCommand p_command, OXTGPoint *p_points, uint32_t p_point_count)
{
	OXTGPathMutableCopySubpathsContext *t_context;
	t_context = static_cast<OXTGPathMutableCopySubpathsContext*>(p_context);
	
	if (p_command == kOXTGPathCommandMoveTo)
		t_context->current_subpath++;

	// skip processing if subpath outside the requested range
	if (t_context->current_subpath < t_context->first_subpath)
		return true;
	// end iteration after last requested subpath processed
	if (t_context->current_subpath > t_context->last_subpath)
	{
		t_context->done = true;
		return false;
	}
	
	switch (p_command)
	{
		case kOXTGPathCommandMoveTo:
			OXTGPathMoveTo(t_context->path, p_points[0]);
			break;
			
		case kOXTGPathCommandLineTo:
			OXTGPathLineTo(t_context->path, p_points[0]);
			break;
			
		case kOXTGPathCommandQuadCurveTo:
			OXTGPathQuadraticTo(t_context->path, p_points[0], p_points[1]);
			break;
			
		case kOXTGPathCommandCubicCurveTo:
			OXTGPathCubicTo(t_context->path, p_points[0], p_points[1], p_points[2]);
			break;

		case kOXTGPathCommandCloseSubpath:
			OXTGPathCloseSubpath(t_context->path);
			break;
			
		case kOXTGPathCommandEnd:
			t_context->done = true;
			break;
			
		default:
			OXTAssert(false);
	}
	
	return OXTGPathIsValid(t_context->path);
}

bool OXTGPathMutableCopySubpaths(OXTGPathRef self, uint32_t p_first, uint32_t p_last, OXTGPathRef &r_subpaths)
{
	if (!OXTGPathIsValid(self))
		return false;
	
	bool t_success;
	t_success = true;
	
	OXTGPathRef t_path;
	t_path = nil;
	
	if (t_success)
		t_success = OXTGPathCreateMutable(t_path);
	
	OXTGPathMutableCopySubpathsContext t_context;
	if (t_success)
	{
		t_context.first_subpath = p_first;
		t_context.last_subpath = p_last;
		t_context.current_subpath = -1;
		t_context.path = t_path;
		t_context.done = false;
		
		t_success = OXTGPathIterate(self, OXTGPathMutableCopySubpathsCallback, &t_context) || t_context.done;
	}
	
	if (t_success)
		r_subpaths = t_path;
	else
		OXTGPathRelease(t_path);
	
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

static inline OXTGSize OXTGSizeScale(const OXTGSize &p_size, OXTGFloat p_scale)
{
	return OXTGSizeMake(p_size.width * p_scale, p_size.height * p_scale);
}

static inline OXTGPoint OXTGPointRotate(const OXTGPoint &p_point, OXTGFloat p_angle)
{
	OXTGFloat t_sin, t_cos;
	t_sin = sinf(p_angle);
	t_cos = cosf(p_angle);
	
	return OXTGPointMake(p_point.x * t_cos - p_point.y * t_sin, p_point.y * t_cos + p_point.x * t_sin);
}

static inline OXTGFloat OXTGDegreesToRadians(OXTGFloat p_degrees)
{
	return p_degrees * M_PI / 180;
}

enum OXTGPathArcBeginStyle
{
	kOXTGPathArcContinue,
	kOXTGPathArcBeginWithMove,
	kOXTGPathArcBeginWithLine,
};

// Approximate arc with angle <= 90 using Bezier curve
static void _OXTGPathAcuteArcTo(OXTGPathRef self, OXTGPathArcBeginStyle p_begin, const OXTGPoint &p_center, const OXTGSize p_radii, OXTGFloat p_start_angle, OXTGFloat p_sweep, OXTGFloat p_x_angle)
{
	OXTGFloat t_h;
	t_h = tanf(p_sweep / 4);
	
	OXTGSize t_k;
	t_k = OXTGSizeScale(p_radii, 4 * t_h / 3);
	
	OXTGFloat t_cos_a, t_sin_a, t_cos_b, t_sin_b;
	
	t_cos_a = cosf(p_start_angle);
	t_sin_a = sinf(p_start_angle);
	t_cos_b = cosf(p_start_angle + p_sweep);
	t_sin_b = sinf(p_start_angle + p_sweep);
	
	if (p_begin != kOXTGPathArcContinue)
	{
		// move to start point of arc
		OXTGPoint t_p0;
		t_p0 = OXTGPointMake(p_radii.width * t_cos_a, p_radii.height * t_sin_a);
		t_p0 = OXTGPointTranslate(OXTGPointRotate(t_p0, p_x_angle), p_center.x, p_center.y);
		
		if (p_begin == kOXTGPathArcBeginWithMove)
			OXTGPathMoveTo(self, t_p0);
		else if (p_begin == kOXTGPathArcBeginWithLine)
			OXTGPathLineTo(self, t_p0);
	}
	
	OXTGPoint t_p1, t_p2, t_p3;
	t_p1 = OXTGPointMake(p_radii.width * t_cos_a - t_k.width * t_sin_a, p_radii.height * t_sin_a + t_k.height * t_cos_a);
	t_p2 = OXTGPointMake(p_radii.width * t_cos_b + t_k.width * t_sin_b, p_radii.height * t_sin_b - t_k.height * t_cos_b);
	t_p3 = OXTGPointMake(p_radii.width * t_cos_b, p_radii.height * t_sin_b);
	
	t_p1 = OXTGPointTranslate(OXTGPointRotate(t_p1, p_x_angle), p_center.x, p_center.y);
	t_p2 = OXTGPointTranslate(OXTGPointRotate(t_p2, p_x_angle), p_center.x, p_center.y);
	t_p3 = OXTGPointTranslate(OXTGPointRotate(t_p3, p_x_angle), p_center.x, p_center.y);
	
	OXTGPathCubicTo(self, t_p1, t_p2, t_p3);
}

static void _OXTGPathArcTo(OXTGPathRef self, OXTGPathArcBeginStyle p_begin, const OXTGPoint &p_center, OXTGSize &p_radii, OXTGFloat p_start_angle, OXTGFloat p_sweep, OXTGFloat p_x_angle)
{
	p_start_angle = fmodf(p_start_angle, OXTGFloat(2 * M_PI));
	
	// The loops below take a quarter turn off the sweep at a time. From
	// 2^25 radians on (some five million turns) a float is too coarse for
	// a quarter turn to change it, so the loop never ended, adding curves
	// until memory ran out; nor did it for an infinite sweep. Such a sweep
	// is now what is left of it after whole pairs of turns, which ends at
	// the same point and fills the same under either fill rule, and an
	// infinite one adds nothing. Below 2^25 nothing changes.
	if (p_sweep - p_sweep != 0)
	{
		if (p_sweep == p_sweep)
			return;
	}
	else if (fabsf(p_sweep) >= 33554432.0f)
		p_sweep = fmodf(p_sweep, 4 * (OXTGFloat)M_PI);
	
	OXTGFloat t_delta;
	if (p_sweep > 0)
		while (p_sweep > 0)
		{
			t_delta = OXTMin(p_sweep, M_PI_2);
			p_sweep -= t_delta;
			
			_OXTGPathAcuteArcTo(self, p_begin, p_center, p_radii, p_start_angle, t_delta, p_x_angle);
			p_begin = kOXTGPathArcContinue;
			p_start_angle += t_delta;
		}
	else
		while (p_sweep < 0)
		{
			t_delta = OXTMin(-p_sweep, M_PI_2);
			p_sweep += t_delta;
			
			_OXTGPathAcuteArcTo(self, p_begin, p_center, p_radii, p_start_angle, -t_delta, p_x_angle);
			p_begin = kOXTGPathArcContinue;
			p_start_angle -= t_delta;
		}
}

////////////////////////////////////////////////////////////////////////////////

static size_t OXTGPathGetSize(const SkPath& p_path)
{
	return size_t(OXTMax(p_path . countPoints(), p_path . countVerbs()));
}

// True if the path can be changed, and there is memory for as many more points and verbs as given.
// (Skia ends the program when it has none.)
static bool OXTGPathMakeRoom(OXTGPathRef self, size_t p_count)
{
	if (!self -> is_mutable)
		return false;
	
	size_t t_size = OXTGPathGetSize(*self -> path);
	size_t t_needed = t_size + p_count;
	if (t_needed <= kOXTGPathSmallSize || t_needed <= self -> room)
		return true;
	
	// (Skia doubles the memory of a path too)
	size_t t_room = OXTMax(t_needed, t_size * 2);
	if (t_room > size_t(INT32_MAX) || !OXTGHasMemoryFor(t_room * kOXTGPathBytesPerPoint))
		return false;
	
	self -> path -> incReserve(int(t_room - t_size));
	self -> room = t_room;
	return true;
}

////////////////////////////////////////////////////////////////////////////////

void OXTGPathAddRectangle(OXTGPathRef self, OXTGRectangle p_bounds)
{	
	if (!OXTGPathIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
		t_success = OXTGPathMakeRoom(self, 5);
	
	if (t_success)
	{
		SkRect t_bounds;
		t_bounds = OXTGRectangleToSkRect(p_bounds);
		self -> path -> addRect(t_bounds);
	}
	
	self -> is_valid = t_success;
}

void OXTGPathAddRoundedRectangle(OXTGPathRef self, OXTGRectangle p_bounds, OXTGSize p_corner_radii)
{	
	if (!OXTGPathIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
		t_success = OXTGPathMakeRoom(self, 16);
	
	if (t_success)
	{
		SkRect t_bounds;
		t_bounds = OXTGRectangleToSkRect(p_bounds);
		self -> path -> addRoundRect(t_bounds, OXTGFloatToSkScalar(p_corner_radii . width), OXTGFloatToSkScalar(p_corner_radii . height));
	}
	
	self -> is_valid = t_success;
}

void OXTGPathAddEllipse(OXTGPathRef self, OXTGPoint p_center, OXTGSize p_radii, OXTGFloat p_rotation)
{
	if (!OXTGPathIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
		t_success = OXTGPathMakeRoom(self, 32);
	
	if (t_success)
	{
		if (p_rotation != 0)
		{
			// Use Bezier curve approximation
			_OXTGPathArcTo(self, kOXTGPathArcBeginWithMove, p_center, p_radii, 0, OXTGFloat(2 * M_PI), OXTGDegreesToRadians(p_rotation));
			
		}
		else
		{
			// Use Skia implementation
			SkRect t_bounds;
			t_bounds = SkRect::MakeXYWH(OXTGCoordToSkCoord(p_center . x - p_radii . width), OXTGCoordToSkCoord(p_center . y - p_radii . height),
										OXTGFloatToSkScalar(p_radii . width * 2), OXTGFloatToSkScalar(p_radii . height * 2));
			self -> path -> addOval(t_bounds);
		}
	}
	
	self -> is_valid = t_success;
}

void OXTGPathAddArc(OXTGPathRef self, OXTGPoint p_center, OXTGSize p_radii, OXTGFloat p_rotation, OXTGFloat p_start_angle, OXTGFloat p_finish_angle)
{	
	if (!OXTGPathIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
		t_success = OXTGPathMakeRoom(self, 32);
	
	if (t_success)
	{
		if (p_rotation != 0)
		{
			// Use Bezier curve approximation
			_OXTGPathArcTo(self, kOXTGPathArcBeginWithMove, p_center, p_radii, OXTGDegreesToRadians(p_start_angle), OXTGDegreesToRadians(p_finish_angle - p_start_angle), OXTGDegreesToRadians(p_rotation));
		}
		else
		{
			// Use Skia implementation
			SkRect t_bounds;
			t_bounds = SkRect::MakeXYWH(OXTGCoordToSkCoord(p_center . x - p_radii . width), OXTGCoordToSkCoord(p_center . y - p_radii . height),
			                            OXTGFloatToSkScalar(p_radii . width * 2.0), OXTGFloatToSkScalar(p_radii . height * 2.0));
			self -> path -> addArc(t_bounds, OXTGFloatToSkScalar(p_start_angle), OXTGFloatToSkScalar(p_finish_angle - p_start_angle));
		}
	}
	
	self -> is_valid = t_success;
}

void OXTGPathAddSegment(OXTGPathRef self, OXTGPoint p_center, OXTGSize p_radii, OXTGFloat p_rotation, OXTGFloat p_start_angle, OXTGFloat p_finish_angle)
{
	if (!OXTGPathIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
		t_success = OXTGPathMakeRoom(self, 32);
	
	if (t_success)
	{		
		if (p_rotation != 0)
		{
			// Use Bezier curve approximation
			_OXTGPathArcTo(self, kOXTGPathArcBeginWithMove, p_center, p_radii, OXTGDegreesToRadians(p_start_angle), OXTGDegreesToRadians(p_finish_angle - p_start_angle), OXTGDegreesToRadians(p_rotation));
			self -> path -> close();
		}
		else
		{
			// Use Skia implementation
			SkRect t_bounds;
			t_bounds = SkRect::MakeXYWH(OXTGCoordToSkCoord(p_center . x - (p_radii . width * 0.5f)), OXTGCoordToSkCoord(p_center . y - (p_radii . height * 0.5f)),
										OXTGFloatToSkScalar(p_radii . width), OXTGFloatToSkScalar(p_radii . height));
			
			self -> path -> arcTo(t_bounds, OXTGFloatToSkScalar(p_start_angle), OXTGFloatToSkScalar(p_finish_angle - p_start_angle), false);		
			self -> path -> close();
		}
	}
	
	self -> is_valid = t_success;
}

void OXTGPathAddSector(OXTGPathRef self, OXTGPoint p_center, OXTGSize p_radii, OXTGFloat p_rotation, OXTGFloat p_start_angle, OXTGFloat p_finish_angle)
{
	if (!OXTGPathIsValid(self))
		return;
	
	bool t_success;
	t_success = true;	
	
	if (t_success)
		t_success = OXTGPathMakeRoom(self, 32);
	
	if (t_success)
	{
		if (p_rotation != 0)
		{
			// Use Bezier curve approximation
			self -> path -> moveTo(OXTGCoordToSkCoord(p_center . x), OXTGCoordToSkCoord(p_center . y));
			_OXTGPathArcTo(self, kOXTGPathArcBeginWithLine, p_center, p_radii, OXTGDegreesToRadians(p_start_angle), OXTGDegreesToRadians(p_finish_angle - p_start_angle), OXTGDegreesToRadians(p_rotation));
			self -> path -> close();
		}
		else
		{
			// Use Skia implementation
			SkRect t_bounds;
			t_bounds = SkRect::MakeXYWH(OXTGCoordToSkCoord(p_center . x - (p_radii . width * 0.5f)), OXTGCoordToSkCoord(p_center . y - (p_radii . height * 0.5f)),
										OXTGFloatToSkScalar(p_radii . width), OXTGFloatToSkScalar(p_radii . height));
			
			self -> path -> moveTo(OXTGCoordToSkCoord(p_center . x), OXTGCoordToSkCoord(p_center . y));		
			self -> path -> arcTo(t_bounds, OXTGFloatToSkScalar(p_start_angle), OXTGFloatToSkScalar(p_finish_angle - p_start_angle), false);		
			self -> path -> close();
		}
	}
	
	self -> is_valid = t_success;	
}

void OXTGPathAddLine(OXTGPathRef self, OXTGPoint p_start, OXTGPoint p_finish)
{
	if (!OXTGPathIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
		t_success = OXTGPathMakeRoom(self, 2);
	
	if (t_success)
	{
		self -> path -> moveTo(OXTGCoordToSkCoord(p_start . x), OXTGCoordToSkCoord(p_start . y));
		self -> path -> lineTo(OXTGCoordToSkCoord(p_finish . x), OXTGCoordToSkCoord(p_finish . y));
	}	
	
	self -> is_valid = t_success;
}

void OXTGPathAddPolygon(OXTGPathRef self, const OXTGPoint *p_points, uindex_t p_arity)
{
	if (!OXTGPathIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
		t_success = OXTGPathMakeRoom(self, size_t(p_arity) + 1);
	
	SkPoint *t_points = NULL;
	if (t_success)
		t_success = OXTMemoryNewArray(p_arity, t_points);
	
	if (t_success)
		for (uint32_t i = 0; i < p_arity; i++)
			t_points[i] = OXTGPointToSkPoint(p_points[i]);
	
	if (t_success)
		self -> path -> addPoly(t_points, p_arity, true);
	
	OXTMemoryDeleteArray(t_points);
	
	self -> is_valid = t_success;
}

void OXTGPathAddPolyline(OXTGPathRef self, const OXTGPoint *p_points, uindex_t p_arity)
{
	if (!OXTGPathIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
		t_success = OXTGPathMakeRoom(self, size_t(p_arity) + 1);
	
	SkPoint *t_points = NULL;
	if (t_success)
		t_success = OXTMemoryNewArray(p_arity, t_points);
	
	if (t_success)
		for (uint32_t i = 0; i < p_arity; i++)
			t_points[i] = OXTGPointToSkPoint(p_points[i]);
	
	if (t_success)
		self -> path -> addPoly(t_points, p_arity, false);
	
	OXTMemoryDeleteArray(t_points);
	
	self -> is_valid = t_success;	
}

void OXTGPathAddPath(OXTGPathRef self, OXTGPathRef p_path_to_add)
{
	if (!OXTGPathIsValid(self))
		return;
	
	bool t_success;
	t_success = true;	
	
	if (t_success)
		t_success = OXTGPathIsValid(p_path_to_add) && OXTGPathMakeRoom(self, OXTGPathGetSize(*p_path_to_add -> path));
	
	if (t_success)
		self -> path -> addPath(*p_path_to_add -> path);
	
	self -> is_valid = t_success;	
}

////////////////////////////////////////////////////////////////////////////////

void OXTGPathMoveTo(OXTGPathRef self, OXTGPoint p_end_point)
{	
	if (!OXTGPathIsValid(self))
		return;
	
	bool t_success;
	t_success = true;	
	
	if (t_success)
		t_success = OXTGPathMakeRoom(self, 1);
	
	if (t_success)
		self -> path -> moveTo(OXTGPointToSkPoint(p_end_point));
	
	self -> is_valid = t_success;
}

void OXTGPathLineTo(OXTGPathRef self, OXTGPoint p_end_point)
{
	if (!OXTGPathIsValid(self))
		return;
	
	bool t_success;
	t_success = true;	
	
	if (t_success)
		t_success = OXTGPathMakeRoom(self, 2);
	
	if (t_success)
		self -> path -> lineTo(OXTGPointToSkPoint(p_end_point));	
	
	self -> is_valid = t_success;
}

void OXTGPathQuadraticTo(OXTGPathRef self, OXTGPoint p_control_point, OXTGPoint p_end_point)
{
	if (!OXTGPathIsValid(self))
		return;
	
	bool t_success;
	t_success = true;	
	
	if (t_success)
		t_success = OXTGPathMakeRoom(self, 3);
	
	if (t_success)
		self -> path -> quadTo(OXTGPointToSkPoint(p_control_point), OXTGPointToSkPoint(p_end_point));	
	
	self -> is_valid = t_success;
}

void OXTGPathCubicTo(OXTGPathRef self, OXTGPoint p_first_control_point, OXTGPoint p_second_control_point, OXTGPoint p_end_point)
{
	if (!OXTGPathIsValid(self))
		return;
	
	bool t_success;
	t_success = true;	
	
	if (t_success)
		t_success = OXTGPathMakeRoom(self, 4);
	
	if (t_success)
		self -> path -> cubicTo(OXTGPointToSkPoint(p_first_control_point), OXTGPointToSkPoint(p_second_control_point), OXTGPointToSkPoint(p_end_point));	
	
	self -> is_valid = t_success;	
}

////////////////////////////////////////////////////////////////////////////////

static inline OXTGFloat _sqr(OXTGFloat p_val)
{
	return p_val * p_val;
}

static inline OXTGFloat OXTGVectorMagnitude(const OXTGPoint &v)
{
	return sqrtf(_sqr(v.x) + _sqr(v.y));
}

static inline OXTGFloat OXTGVectorDotProduct(const OXTGPoint &u, const OXTGPoint &v)
{
	return u.x * v.x + u.y * v.y;
}

static inline OXTGFloat OXTGAngleBetweenVectors(const OXTGPoint &u, const OXTGPoint &v)
{
	compare_t t_s;
	t_s = OXTSgn(u.x * v.y - u.y * v.x);
	if (t_s == 0)
		t_s = 1;
	
	return t_s * acosf(OXTClamp(OXTGVectorDotProduct(u, v) / (OXTGVectorMagnitude(u) * OXTGVectorMagnitude(v)), -1, 1));
}

static inline OXTGPoint OXTGVectorMake(const OXTGPoint p_start, OXTGPoint p_end)
{
	return OXTGPointMake(p_end.x - p_start.x, p_end.y - p_start.y);
}

static inline OXTGPoint OXTGVectorNormalize(const OXTGPoint p_vector)
{
	return OXTGPointScale(p_vector, 1 / OXTGVectorMagnitude(p_vector));
}

static inline OXTGPoint OXTGVectorAdd(const OXTGPoint &p_left, const OXTGPoint &p_right)
{
	return OXTGPointMake(p_left.x + p_right.x, p_left.y + p_right.y);
}

static inline OXTGPoint OXTGVectorScale(const OXTGPoint &p_vector, OXTGFloat p_scale)
{
	return OXTGPointMake(p_vector.x * p_scale, p_vector.y * p_scale);
}

static inline OXTGPoint OXTGVectorRotate90(const OXTGPoint &p_vector)
{
	return OXTGPointMake(-p_vector.y, p_vector.x);
}

//////////

static inline OXTGPoint OXTGPointGetMidPoint(const OXTGPoint &p_a, const OXTGPoint &p_b)
{
	return OXTGPointMake((p_a.x + p_b.x) / 2, (p_a.y + p_b.y) / 2);
}

static void _OXTGPathEllipticArc(OXTGPathRef self, const OXTGSize &p_radii, OXTGFloat p_angle, bool p_large_arc, bool p_sweep, const OXTGPoint &p_end_point)
{
	if (p_radii.width == 0 || p_radii.height == 0)
	{
		OXTGPathLineTo(self, p_end_point);
		return;
	}
	
	OXTGPoint t_current;
	if (!OXTGPathGetCurrentPoint(self, t_current))
		t_current = OXTGPointMake(0, 0);
	
	if (OXTGPointIsEqual(t_current, p_end_point))
		return;
	
	OXTGPoint t_mid;
	t_mid = OXTGPointGetMidPoint(t_current, p_end_point);
	
	OXTGPoint t_p;
	t_p = OXTGPointRotate(OXTGPointTranslate(t_current, -t_mid.x, -t_mid.y), -p_angle);
	
	OXTGSize t_radii;
	t_radii = OXTGSizeMake(OXTAbs(p_radii.width), OXTAbs(p_radii.height));
	
	OXTGFloat t_rx2, t_ry2, t_x2, t_y2;
	t_rx2 = _sqr(t_radii.width);
	t_ry2 = _sqr(t_radii.height);
	t_x2 = _sqr(t_p.x);
	t_y2 = _sqr(t_p.y);
	
	OXTGFloat t_a;
	t_a = (t_x2 / t_rx2) + (t_y2 / t_ry2);
	
	OXTGPoint t_c;
	
	// Adjust if radii are too small
	if (t_a > 1)
	{
		t_radii = OXTGSizeScale(t_radii, sqrtf(t_a));
		
		t_c = OXTGPointMake(0, 0);
	}
	else
	{
		// When the end points are (all but) a diameter apart, t_a is 1 give
		// or take rounding and the numerator can come out a tiny negative:
		// sqrtf of it is NaN, so is the centre, and the arc drew as a
		// sliver or not at all (an SVG half circle, such as the Korean
		// flag's). It is zero there: the centre is the mid point
		// (OXT-Beyond).
		OXTGFloat t_numerator;
		t_numerator = t_rx2 * t_ry2 - t_rx2 * t_y2 - t_ry2 * t_x2;
		if (t_numerator < 0)
			t_numerator = 0;
		OXTGFloat t_scale;
		t_scale = sqrtf(t_numerator / (t_rx2 * t_y2 + t_ry2 * t_x2));
		if (p_large_arc == p_sweep)
			t_scale *= -1;
		
		t_c = OXTGPointMake(t_scale * t_radii.width * t_p.y / t_radii.height, t_scale * -t_radii.height * t_p.x / t_radii.width);
	}
	
	OXTGPoint t_center;
	t_center = OXTGPointTranslate(OXTGPointRotate(t_c, p_angle), t_mid.x, t_mid.y);
	
	OXTGPoint t_v0, t_v1, t_v2;
	t_v0 = OXTGPointMake(1, 0);
	t_v1 = OXTGPointMake((t_p.x - t_c.x) / t_radii.width, (t_p.y - t_c.y) / t_radii.height);
	t_v2 = OXTGPointMake((-t_p.x - t_c.x) / t_radii.width, (-t_p.y - t_c.y) / t_radii.height);
	
	OXTGFloat t_start_angle, t_sweep;
	t_start_angle = OXTGAngleBetweenVectors(t_v0, t_v1);
	t_sweep = OXTGAngleBetweenVectors(t_v1, t_v2);
	t_sweep = fmodf(t_sweep, OXTGFloat(2 * M_PI));
	
	if (!p_sweep && t_sweep > 0)
		t_sweep = OXTGFloat(t_sweep - 2 * M_PI);
	else if (p_sweep && t_sweep < 0)
		t_sweep = OXTGFloat(t_sweep + 2 * M_PI);
	
	_OXTGPathArcTo(self, kOXTGPathArcContinue, t_center, t_radii, t_start_angle, t_sweep, p_angle);
}

static OXTGPoint _OXTGEllipseTangentLineVector(const OXTGPoint &p_center, const OXTGSize &p_radii, const OXTGPoint &p_tangent_point)
{
	OXTGPoint t_tangent_a;
	t_tangent_a = OXTGPointScale(OXTGPointTranslate(p_tangent_point, -p_center.x, -p_center.y), 1 / p_radii.width, 1 / p_radii.height);
	
	OXTGPoint t_tangent_vector;
	t_tangent_vector = OXTGVectorRotate90(OXTGVectorMake(t_tangent_a, OXTGPointMake(0,0)));
	
	OXTGPoint t_tangent_b;
	t_tangent_b = OXTGPointTranslate(t_tangent_a, t_tangent_vector.x, t_tangent_vector.y);
	t_tangent_b = OXTGPointTranslate(OXTGPointScale(t_tangent_b, p_radii.width, p_radii.height), p_center.x, p_center.y);
	
	return OXTGVectorMake(p_tangent_point, t_tangent_b);
}

static void _OXTGPathEllipticArc(OXTGPathRef self, const OXTGSize &p_radii, OXTGFloat p_angle, const OXTGPoint &p_end_point)
{
	if (p_radii.width == 0 || p_radii.height == 0)
	{
		OXTGPathLineTo(self, p_end_point);
		return;
	}
	
	OXTGPoint t_current;
	if (!OXTGPathGetCurrentPoint(self, t_current))
		t_current = OXTGPointMake(0, 0);
	
	if (OXTGPointIsEqual(t_current, p_end_point))
		return;
	
	OXTGPoint t_mid;
	t_mid = OXTGPointGetMidPoint(t_current, p_end_point);
	
	OXTGPoint t_p;
	t_p = OXTGPointRotate(OXTGPointTranslate(t_current, -t_mid.x, -t_mid.y), -p_angle);
	
	OXTGSize t_radii;
	t_radii = OXTGSizeMake(OXTAbs(p_radii.width), OXTAbs(p_radii.height));
	
	OXTGFloat t_rx2, t_ry2, t_x2, t_y2;
	t_rx2 = _sqr(t_radii.width);
	t_ry2 = _sqr(t_radii.height);
	t_x2 = _sqr(t_p.x);
	t_y2 = _sqr(t_p.y);
	
	OXTGFloat t_a;
	t_a = (t_x2 / t_rx2) + (t_y2 / t_ry2);
	
	OXTGPoint t_c;
	
	// Adjust if radii are too small
	if (t_a > 1)
	{
		t_radii = OXTGSizeScale(t_radii, sqrtf(t_a));
		
		t_c = OXTGPointMake(0, 0);
	}
	else
	{
		// When the end points are (all but) a diameter apart, t_a is 1 give
		// or take rounding and the numerator can come out a tiny negative:
		// sqrtf of it is NaN, so is the centre, and the arc drew as a
		// sliver or not at all (an SVG half circle, such as the Korean
		// flag's). It is zero there: the centre is the mid point
		// (OXT-Beyond).
		OXTGFloat t_numerator;
		t_numerator = t_rx2 * t_ry2 - t_rx2 * t_y2 - t_ry2 * t_x2;
		if (t_numerator < 0)
			t_numerator = 0;
		OXTGFloat t_scale;
		t_scale = sqrtf(t_numerator / (t_rx2 * t_y2 + t_ry2 * t_x2));
		
		t_c = OXTGPointMake(t_scale * t_radii.width * t_p.y / t_radii.height, t_scale * -t_radii.height * t_p.x / t_radii.width);
	}
	
	OXTGPoint t_previous;
	if (!OXTGPathGetPreviousPoint(self, t_previous))
		t_previous = OXTGPointMake(0, 0);
	
	bool t_large, t_sweep;
	if (OXTGPointIsEqual(t_current, t_previous))
	{
		t_large = false;
		t_sweep = true;
	}
	else
	{
		OXTGPoint t_current_vector;
		t_current_vector = OXTGVectorMake(OXTGPointRotate(OXTGPointTranslate(t_previous, -t_mid.x, -t_mid.y), -p_angle), t_p);
		
		OXTGPoint t_tangent_vector_a, t_tangent_vector_b;
		t_tangent_vector_a = _OXTGEllipseTangentLineVector(t_c, t_radii, t_p);
		t_tangent_vector_b = _OXTGEllipseTangentLineVector(OXTGPointScale(t_c, -1), t_radii, t_p);
		
		OXTGFloat t_a_positive, t_a_negative, t_b_positive, t_b_negative;
		t_a_positive = OXTAbs(OXTGAngleBetweenVectors(t_current_vector, t_tangent_vector_a));
		t_a_negative = M_PI - t_a_positive;
		t_b_positive = OXTAbs(OXTGAngleBetweenVectors(t_current_vector, t_tangent_vector_b));
		t_b_negative = M_PI - t_b_positive;
		
		if (OXTMin(t_a_positive, t_a_negative) <= OXTMin(t_b_positive, t_b_negative))
		{
			t_sweep = t_a_positive > t_a_negative;
			t_large = !t_sweep;
		}
		else
		{
			t_sweep = t_b_positive > t_b_negative;
			t_large = t_sweep;
		}
	}
	
	if (t_large == t_sweep)
		t_c = OXTGPointScale(t_c, -1);
	
	OXTGPoint t_center;
	t_center = OXTGPointTranslate(OXTGPointRotate(t_c, p_angle), t_mid.x, t_mid.y);
	
	OXTGPoint t_v0, t_v1, t_v2;
	t_v0 = OXTGPointMake(1, 0);
	t_v1 = OXTGPointMake((t_p.x - t_c.x) / t_radii.width, (t_p.y - t_c.y) / t_radii.height);
	t_v2 = OXTGPointMake((-t_p.x - t_c.x) / t_radii.width, (-t_p.y - t_c.y) / t_radii.height);
	
	OXTGFloat t_start_angle, t_sweep_angle;
	t_start_angle = OXTGAngleBetweenVectors(t_v0, t_v1);
	t_sweep_angle = OXTGAngleBetweenVectors(t_v1, t_v2);
	t_sweep_angle = fmodf(t_sweep_angle, OXTGFloat(2 * M_PI));
	
	if (!t_sweep && t_sweep_angle > 0)
		t_sweep_angle = OXTGFloat(t_sweep_angle - 2 * M_PI);
	else if (t_sweep && t_sweep_angle < 0)
		t_sweep_angle = OXTGFloat(t_sweep_angle + 2 * M_PI);
	
	_OXTGPathArcTo(self, kOXTGPathArcContinue, t_center, t_radii, t_start_angle, t_sweep_angle, p_angle);
}

////////////////////////////////////////////////////////////////////////////////

void OXTGPathArcTo(OXTGPathRef self, OXTGSize p_radii, OXTGFloat p_rotation, bool p_large_arc, bool p_sweep, OXTGPoint p_end_point)
{	
	if (!OXTGPathIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
		t_success = OXTGPathMakeRoom(self, 32);
	
	if (t_success)
		_OXTGPathEllipticArc(self, p_radii, p_rotation * M_PI / 180, p_large_arc, p_sweep, p_end_point);
	
	self -> is_valid = t_success;	
}

void OXTGPathArcToBestFit(OXTGPathRef self, OXTGSize p_radii, OXTGFloat p_rotation, OXTGPoint p_end_point)
{
	if (!OXTGPathIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
		t_success = OXTGPathMakeRoom(self, 32);
	
	if (t_success)
		_OXTGPathEllipticArc(self, p_radii, p_rotation * M_PI / 180, p_end_point);
	
	self -> is_valid = t_success;
}

void OXTGPathArcToTangent(OXTGPathRef self, const OXTGPoint &p_tangent, const OXTGPoint &p_end, OXTGFloat p_radius)
{
	if (!OXTGPathIsValid(self))
		return;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
		t_success = OXTGPathMakeRoom(self, 2);
	
	if (t_success)
	{
		OXTGPoint t_start;
		if (!OXTGPathGetCurrentPoint(self, t_start))
			t_start = OXTGPointMake(0, 0);
		
		OXTGPoint t_vec1, t_vec2;
		t_vec1 = OXTGVectorMake(p_tangent, t_start);
		t_vec2 = OXTGVectorMake(p_tangent, p_end);
		
		OXTGFloat t_angle;
		t_angle = OXTGAngleBetweenVectors(t_vec1, t_vec2);
		
		OXTGFloat t_dist;
		t_dist = OXTAbs(p_radius / tanf(t_angle / 2));
		
		OXTGPoint t_start_tangent, t_end_tangent;
		if (OXTGVectorMagnitude(t_vec1) > t_dist)
			t_start_tangent = OXTGVectorAdd(p_tangent, OXTGVectorScale(OXTGVectorNormalize(t_vec1), t_dist));
		else
			t_start_tangent = t_start;
		
		if (OXTGVectorMagnitude(t_vec2) > t_dist)
			t_end_tangent = OXTGVectorAdd(p_tangent, OXTGVectorScale(OXTGVectorNormalize(t_vec2), t_dist));
		else
			t_end_tangent = p_end;
		
		OXTGPathLineTo(self, t_start_tangent);
		OXTGPathArcTo(self, OXTGSizeMake(p_radius, p_radius), 0, false, t_angle < 0, t_end_tangent);
		OXTGPathLineTo(self, p_end);
	}
}

void OXTGPathCloseSubpath(OXTGPathRef self)
{
	if (!OXTGPathIsValid(self))
		return;
	
	bool t_success;
	t_success = true;	
	
	if (t_success)
		t_success = OXTGPathMakeRoom(self, 1);
	
	if (t_success)
		self -> path -> close();
	
	self -> is_valid = t_success;		
}

////////////////////////////////////////////////////////////////////////////////

bool OXTGPathGetBoundingBox(OXTGPathRef self, OXTGRectangle &r_bounds)
{
	if (!OXTGPathIsValid(self))
		return false;
	
	r_bounds = OXTGRectangleFromSkRect(self->path->getBounds());
	
	return true;
}

bool OXTGPathGetCurrentPoint(OXTGPathRef self, OXTGPoint &r_current)
{
	SkPoint t_point;
	if (!self->path->getLastPt(&t_point))
		return false;
	
	r_current = OXTGPointFromSkPoint(t_point);
	return true;
}

bool OXTGPathGetPreviousPoint(OXTGPathRef self, OXTGPoint &r_last)
{
	int t_count;
	t_count = self->path->countPoints();
	if (t_count < 2)
		return false;
	
	r_last = OXTGPointFromSkPoint(self->path->getPoint(t_count - 2));
	return true;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTGPathTransform(OXTGPathRef self, const OXTGAffineTransform &p_transform)
{
	if (!OXTGPathIsValid(self))
		return false;
	
	if (!OXTGPathIsMutable(self))
		return false;
	
	SkMatrix t_matrix;
	OXTGAffineTransformToSkMatrix(p_transform, t_matrix);
	self->path->transform(t_matrix);
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTGPathIterate(OXTGPathRef self, OXTGPathIterateCallback p_callback, void *p_context)
{
	if (!OXTGPathIsValid(self))
		return false;

	OXTGPoint t_points[3];
	uint32_t t_point_count = 0;
	OXTGPathCommand t_command = kOXTGPathCommandEnd;
	
	SkPath::Iter t_iter(*self->path, false);
	SkPath::Verb t_verb;
	SkPoint t_sk_points[4];
	
	// IM-2015-03-20: [[ Bug 15035 ]] The first point returned by SkPath::Iter::next() is
	//  always the last moveTo point; the points for the current verb start at index 1.
	while ((t_verb = t_iter.next(t_sk_points)) != SkPath::kDone_Verb)
	{

		switch(t_verb)
		{
			case SkPath::kMove_Verb:
				t_command = kOXTGPathCommandMoveTo;
				t_points[0] = OXTGPointFromSkPoint(t_sk_points[0]);
				t_point_count = 1;
				break;
				
			case SkPath::kLine_Verb:
				// Don't call callback for implicit lineto from close command
				if (t_iter.isCloseLine())
					continue;
				
				t_command = kOXTGPathCommandLineTo;
				t_points[0] = OXTGPointFromSkPoint(t_sk_points[1]);
				t_point_count = 1;
				break;
				
			case SkPath::kQuad_Verb:
				t_command = kOXTGPathCommandQuadCurveTo;
				t_points[0] = OXTGPointFromSkPoint(t_sk_points[1]);
				t_points[1] = OXTGPointFromSkPoint(t_sk_points[2]);
				t_point_count = 2;
				break;
				
			case SkPath::kCubic_Verb:
				t_command = kOXTGPathCommandCubicCurveTo;
				t_points[0] = OXTGPointFromSkPoint(t_sk_points[1]);
				t_points[1] = OXTGPointFromSkPoint(t_sk_points[2]);
				t_points[2] = OXTGPointFromSkPoint(t_sk_points[3]);
				t_point_count = 3;
				break;
				
			case SkPath::kConic_Verb:
			{
				// Skia draws circles, arcs and round corners as conics, each a quarter of
				// an ellipse or less. Nothing that reads a path knows those, so each is
				// given as the cubic curve that is next to it. (It is the one that
				// _OXTGPathAcuteArcTo draws, and nowhere farther from the ellipse than 3
				// in 10,000 of its radius.)
				OXTGFloat t_weight, t_part;
				t_weight = OXTGFloatFromSkScalar(t_iter.conicWeight());
				t_part = 4 * t_weight / (3 * (1 + t_weight));
				
				OXTGPoint t_start, t_control;
				t_start = OXTGPointFromSkPoint(t_sk_points[0]);
				t_control = OXTGPointFromSkPoint(t_sk_points[1]);
				
				t_command = kOXTGPathCommandCubicCurveTo;
				t_points[2] = OXTGPointFromSkPoint(t_sk_points[2]);
				t_points[0] = OXTGPointMake(t_start.x + t_part * (t_control.x - t_start.x), t_start.y + t_part * (t_control.y - t_start.y));
				t_points[1] = OXTGPointMake(t_points[2].x + t_part * (t_control.x - t_points[2].x), t_points[2].y + t_part * (t_control.y - t_points[2].y));
				t_point_count = 3;
				break;
			}
				
			case SkPath::kClose_Verb:
				t_command = kOXTGPathCommandCloseSubpath;
				t_point_count = 0;
				break;
				
			default:
				// Unknown path instruction
				return false;
		}
		if (!p_callback(p_context, t_command, t_points, t_point_count))
			return false;
	}
	
	return p_callback(p_context, kOXTGPathCommandEnd, nil, 0);
}
