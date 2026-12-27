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

// What a stack is painted on, and by whom (stack-surface.h)
#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "stack-surface.h"

#include "graphics_util.h"

////////////////////////////////////////////////////////////////////////////////

MCRasterStackSurface::MCRasterStackSurface(MCGRegionRef p_region)
	: m_region(p_region), m_raster(), m_area(MCGIntegerRectangleMake(0, 0, 0, 0))
{
}

void MCRasterStackSurface::SetPixels(void *p_pixels, uint32_t p_stride, const MCGIntegerRectangle& p_area, MCGRasterFormat p_format)
{
	m_raster . width = p_area . size . width;
	m_raster . height = p_area . size . height;
	m_raster . stride = p_stride;
	m_raster . format = p_format;
	m_raster . pixels = p_pixels;
	m_area = p_area;
}

void MCRasterStackSurface::TakePixels(void)
{
	m_raster . pixels = nil;
}

bool MCRasterStackSurface::LockPixels(MCGIntegerRectangle p_area, MCGRaster& r_raster, MCGIntegerRectangle& r_locked_area)
{
	if (!HasPixels())
		return false;

	MCGIntegerRectangle t_area = MCGIntegerRectangleIntersection(p_area, m_area);
	if (MCGIntegerRectangleIsEmpty(t_area))
		return false;

	WillBeDrawnOn(t_area);

	r_raster = m_raster;
	r_raster . width = t_area . size . width;
	r_raster . height = t_area . size . height;
	r_raster . pixels = (uint8_t *)m_raster . pixels + (t_area . origin . y - m_area . origin . y) * m_raster . stride +
		(t_area . origin . x - m_area . origin . x) * sizeof(uint32_t);

	r_locked_area = t_area;
	return true;
}

void MCRasterStackSurface::UnlockPixels(MCGIntegerRectangle p_area, MCGRaster& p_raster)
{
}

bool MCRasterStackSurface::LockGraphics(MCGIntegerRectangle p_area, MCGContextRef& r_context, MCGRaster& r_raster)
{
	MCGRaster t_raster;
	MCGIntegerRectangle t_area;
	if (!LockPixels(p_area, t_raster, t_area))
		return false;

	MCGContextRef t_context;
	if (!MCGContextCreateWithRaster(t_raster, t_context))
	{
		UnlockPixels(t_area, t_raster);
		return false;
	}

	// (it is drawn on with the window's coordinates)
	MCGContextTranslateCTM(t_context, -t_area . origin . x, -t_area . origin . y);
	if (m_region != nil)
		MCGContextClipToRegion(t_context, m_region);
	MCGContextClipToRect(t_context, MCGIntegerRectangleToMCGRectangle(t_area));

	r_context = t_context;
	r_raster = t_raster;
	return true;
}

void MCRasterStackSurface::UnlockGraphics(MCGIntegerRectangle p_area, MCGContextRef p_context, MCGRaster& p_raster)
{
	if (p_context == nil)
		return;

	MCGContextRelease(p_context);
	UnlockPixels(p_area, p_raster);
}

bool MCRasterStackSurface::LockTarget(MCStackSurfaceTargetType p_type, void*& r_context)
{
	return false;
}

void MCRasterStackSurface::UnlockTarget(void)
{
}

bool MCRasterStackSurface::Composite(MCGRectangle p_to, MCGImageRef p_image, MCGRectangle p_from, MCGFloat p_opacity, MCGBlendMode p_blend)
{
	MCGIntegerRectangle t_area = MCGRectangleGetBounds(p_to);
	MCGContextRef t_context = nil;
	MCGRaster t_raster;
	if (!LockGraphics(t_area, t_context, t_raster))
		return false;

	MCGContextSetBlendMode(t_context, p_blend);
	MCGContextSetOpacity(t_context, p_opacity);
	MCGContextDrawRectOfImage(t_context, p_image, p_from, p_to, kMCGImageFilterNone);

	UnlockGraphics(t_area, t_context, t_raster);
	return true;
}

void MCRasterStackSurface::MaskPixels(const MCWindowShape *p_shape)
{
	if (!HasPixels() || p_shape == nil || p_shape -> data == nil || p_shape -> is_sharp)
		return;

	MCGRaster t_mask;
	t_mask . width = p_shape -> width;
	t_mask . height = p_shape -> height;
	t_mask . stride = p_shape -> stride;
	t_mask . format = kMCGRasterFormat_A;
	t_mask . pixels = p_shape -> data;

	// (the shape begins at the window's corner, and the pixels where they are in it)
	m_raster . format = kMCGRasterFormat_xRGB;
	MCGRasterApplyAlpha(m_raster, t_mask, MCGIntegerPointMake(-m_area . origin . x, -m_area . origin . y));
}

////////////////////////////////////////////////////////////////////////////////

// Who paints a stack, while it isn't the stack itself
static struct
{
	MCStack *stack;
	MCStackUpdateCallback callback;
	void *context;
} s_painter;

MCStackPaintedBy::MCStackPaintedBy(MCStack *p_stack, MCStackUpdateCallback p_callback, void *p_context)
{
	s_painter . stack = p_stack;
	s_painter . callback = p_callback;
	s_painter . context = p_context;
}

MCStackPaintedBy::~MCStackPaintedBy(void)
{
	s_painter = {};
}

void MCStack::view_surface_paint(MCStackSurface *p_surface, MCGRegionRef p_region)
{
	if (s_painter . stack == this)
		s_painter . callback(p_surface, (MCRegionRef)p_region, s_painter . context);
	else
		view_surface_redrawwindow(p_surface, p_region);
}
