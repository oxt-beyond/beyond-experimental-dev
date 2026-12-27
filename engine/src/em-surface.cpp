/*                                                                     -*-c++-*-

Copyright (C) 2003-2015 LiveCode Ltd.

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

#include "em-surface.h"
#include "em-util.h"

/* ================================================================
 * Functions implemented in em-surface.js
 * ================================================================ */


extern "C" void MCEmscriptenBlitToWindowCanvas(uint32_t p_window_id,
                                               const uint8_t* p_rgba_buffer,
                                               uint32_t p_dest_x,
                                               uint32_t p_dest_y,
                                               uint32_t p_width,
                                               uint32_t p_height);


/* ================================================================
 * HTML canvas surface
 * ================================================================ */

MCHtmlCanvasStackSurface::MCHtmlCanvasStackSurface(uint32_t p_window_id, const MCGIntegerRectangle& p_rect)
	: m_window_id(p_window_id), m_rect(p_rect), m_surface(nil)
{
}

MCHtmlCanvasStackSurface::~MCHtmlCanvasStackSurface()
{
	delete[] m_surface;
}

bool MCHtmlCanvasStackSurface::Lock()
{
	if (m_surface != nil)
		return false;

	m_surface = new (nothrow) uint8_t[m_rect.size.width * m_rect.size.height * sizeof(uint32_t)];
	if (m_surface == nil)
		return false;

	SetPixels(m_surface, m_rect.size.width * sizeof(uint32_t), m_rect, kMCGRasterFormat_ARGB);
	return true;
}

void MCHtmlCanvasStackSurface::Unlock()
{
	if (!HasPixels())
		return;

	TakePixels();
	MCEmscriptenBlitToWindowCanvas(m_window_id, m_surface, m_rect.origin.x, m_rect.origin.y, m_rect.size.width, m_rect.size.height);
}
