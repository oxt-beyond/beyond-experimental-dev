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

// The backdrop on macOS: the colour or the picture behind all stacks. Its window is made and
// kept behind the others in mac-backdrop.mm

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "card.h"
#include "globals.h"
#include "graphics_util.h"
#include "graphicscontext.h"
#include "interface-settings.h"
#include "stack.h"

#include "platform.h"

#include "desktop-dc.h"

////////////////////////////////////////////////////////////////////////////////

void MCScreenDC::enactraisewindows(void)
{
	// If the backdrop is already enabled, there is nothing to do.
	if (backdrop_enabled)
		return;
	
	// If raiseWindows mode is active and there is no backdrop then resize the
	// backdrop window and set it.
	if (MCInterfaceWindowSettings() . raise_windows)
	{
		MCRectangle t_rect;
		t_rect = MCRectangleMake(0, 0, 0, 0);
		MCPlatformSetWindowProperty(backdrop_window, kMCPlatformWindowPropertyFrameRect, kMCPlatformPropertyTypeRectangle, &t_rect);
        MCPlatformConfigureBackdrop(backdrop_window);
		MCPlatformShowWindow(backdrop_window);
	}
	else
	{
		MCPlatformHideWindow(backdrop_window);
        MCPlatformConfigureBackdrop(nil);
	}
}

void MCScreenDC::enablebackdrop(void)
{
	if (backdrop_enabled)
		return;
	
	backdrop_enabled = true;
	m_backdrop_away = false;
	showbackdrop();
}

void MCScreenDC::showbackdrop(void)
{
	placebackdrop();
	MCPlatformConfigureBackdrop(backdrop_window);
	MCPlatformShowWindow(backdrop_window);
}

// It covers the main screen, also when that has another size than before
void MCScreenDC::placebackdrop(void)
{
	if (!backdrop_enabled)
		return;

	MCRectangle t_rect;
	MCPlatformGetScreenViewport(0, t_rect);
	MCPlatformSetWindowProperty(backdrop_window, kMCPlatformWindowPropertyContentRect, kMCPlatformPropertyTypeRectangle, &t_rect);
}

// Another program comes to the front, or this one does again
void MCScreenDC::hidebackdrop(bool p_hide)
{
	if (!backdrop_enabled || p_hide == m_backdrop_away)
		return;

	if (p_hide && !MCInterfaceWindowSettings() . hide_backdrop)
		return;

	m_backdrop_away = p_hide;
	if (p_hide)
	{
		MCPlatformHideWindow(backdrop_window);
		return;
	}

	showbackdrop();
	MCPlatformRaiseWindowsWithBackdrop();
}

void MCScreenDC::disablebackdrop(void)
{
	if (!backdrop_enabled)
		return;
	
	backdrop_enabled = false;
	
	enactraisewindows();
}

void MCScreenDC::configurebackdrop(const MCColor& p_colour, MCPatternRef p_pattern)
{
	backdrop_pattern = p_pattern;
	backdrop_colour = p_colour;
	
	MCPlatformInvalidateWindow(backdrop_window, nil);
    MCPlatformUpdateWindow(backdrop_window);
}

void MCScreenDC::assignbackdrop(Window_mode p_mode, Window p_window)
{
}

//////////

bool MCScreenDC::isbackdrop(MCPlatformWindowRef p_window)
{
	return backdrop_window == p_window;
}

void MCScreenDC::redrawbackdrop(MCPlatformSurfaceRef p_surface, MCGRegionRef p_region)
{
    // MM-2014-07-31: [[ ThreadedRendering ]] Updated to use new platform surface API.
	MCGContextRef t_context;
    MCGRaster t_raster;
    MCGIntegerRectangle t_bounds;
    t_bounds = MCGRegionGetBounds(p_region);
	if (MCPlatformSurfaceLockGraphics(p_surface, t_bounds, t_context, t_raster))
	{
		MCGraphicsContext *t_gfxcontext;
		/* UNCHECKED */ t_gfxcontext = new (nothrow) MCGraphicsContext(t_context);
		t_gfxcontext -> setforeground(backdrop_colour);
		if (backdrop_pattern != NULL)
			t_gfxcontext -> setfillstyle(FillTiled, backdrop_pattern, 0, 0);
		else
			t_gfxcontext -> setfillstyle(FillSolid, NULL, 0, 0);
		t_gfxcontext -> fillrect(MCRectangleFromMCGIntegerRectangle(MCGRegionGetBounds(p_region)), false);
		delete t_gfxcontext;
		
		MCPlatformSurfaceUnlockGraphics(p_surface, t_bounds, t_context, t_raster);
	}
}

void MCScreenDC::mousedowninbackdrop(uint32_t p_button, uint32_t p_count)
{
	MCdefaultstackptr -> getcard() -> message_with_args(MCM_mouse_down_in_backdrop, p_button + 1);
}

void MCScreenDC::mouseupinbackdrop(uint32_t p_button, uint32_t p_count)
{
	MCdefaultstackptr -> getcard() -> message_with_args(MCM_mouse_up_in_backdrop, p_button + 1);
}

void MCScreenDC::mousereleaseinbackdrop(uint32_t p_button)
{
}
