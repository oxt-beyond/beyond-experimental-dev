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

#ifndef __MC_STACK_SURFACE__
#define __MC_STACK_SURFACE__

#include "stack.h"

// What a stack is painted on where the program has the pixels of its window in memory: on
// Windows, on Linux and in a web page. (macOS has surfaces of its own, mac-surface.mm.)
//
// The platform's class sets the pixels when the surface is locked, and shows them in the
// window when it is unlocked. All that is drawn between these is written once, here.
class MCRasterStackSurface: public MCStackSurface
{
public:
	bool LockGraphics(MCGIntegerRectangle p_area, MCGContextRef& r_context, MCGRaster& r_raster) override;
	void UnlockGraphics(MCGIntegerRectangle p_area, MCGContextRef p_context, MCGRaster& p_raster) override;

	bool LockPixels(MCGIntegerRectangle p_area, MCGRaster& r_raster, MCGIntegerRectangle& r_locked_area) override;
	void UnlockPixels(MCGIntegerRectangle p_area, MCGRaster& p_raster) override;

	// (there is nothing but the pixels)
	bool LockTarget(MCStackSurfaceTargetType p_type, void*& r_context) override;
	void UnlockTarget(void) override;

	bool Composite(MCGRectangle p_to, MCGImageRef p_image, MCGRectangle p_from, MCGFloat p_opacity, MCGBlendMode p_blend) override;

protected:
	// Nothing is drawn outside p_region. Without one all of the pixels can be drawn on
	explicit MCRasterStackSurface(MCGRegionRef p_region = nil);

	// These pixels are what the window shows in p_area. They are drawn on as p_format says.
	// Before they are set, and once they are taken away, nothing can be drawn
	void SetPixels(void *p_pixels, uint32_t p_stride, const MCGIntegerRectangle& p_area, MCGRasterFormat p_format);
	void TakePixels(void);
	bool HasPixels(void) const { return m_raster . pixels != nil; }
	const MCGIntegerRectangle& GetArea(void) const { return m_area; }

	// Something may be drawn here now
	virtual void WillBeDrawnOn(const MCGIntegerRectangle& p_area) {}

	// Makes the pixels as clear as the windowShape is, where that has more than an edge
	void MaskPixels(const MCWindowShape *p_shape);

private:
	MCGRegionRef m_region;
	MCGRaster m_raster;
	MCGIntegerRectangle m_area;
};

// As long as one of these lives, the stack is painted by this and not with what its card
// shows: for each picture of a visual effect. MCStack::view_surface_paint does it
class MCStackPaintedBy
{
public:
	MCStackPaintedBy(MCStack *p_stack, MCStackUpdateCallback p_callback, void *p_context);
	~MCStackPaintedBy(void);

	MCStackPaintedBy(const MCStackPaintedBy&) = delete;
	MCStackPaintedBy& operator=(const MCStackPaintedBy&) = delete;
};

#endif
