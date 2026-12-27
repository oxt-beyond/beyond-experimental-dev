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

#ifndef __MC_EMSCRIPTEN_STACK_SURFACE_H__
#define __MC_EMSCRIPTEN_STACK_SURFACE_H__

#include "stack-surface.h"

/* The part of a window's canvas that is painted. */
class MCHtmlCanvasStackSurface : public MCRasterStackSurface
{
public:
	MCHtmlCanvasStackSurface(uint32_t p_window_id, const MCGIntegerRectangle& p_rect);
	~MCHtmlCanvasStackSurface();

	bool Lock() override;
	void Unlock() override;

private:
	uint32_t m_window_id;
	MCGIntegerRectangle m_rect;
	uint8_t *m_surface;
};

#endif /* !__MC_EMSCRIPTEN_STACK_SURFACE_H__ */
