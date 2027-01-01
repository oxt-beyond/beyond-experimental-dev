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
#include "currentstacks.h"

#include "platform.h"

#include "desktop-dc.h"

////////////////////////////////////////////////////////////////////////////////

void OXTScreenDC::enactraisewindows(void)
{
	// If the backdrop is already enabled, there is nothing to do.
	if (backdrop_enabled)
		return;
	
	// If raiseWindows mode is active and there is no backdrop then resize the
	// backdrop window and set it.
	if (OXTInterfaceWindowSettings() . raise_windows)
	{
		OXTRectangle t_rect;
		t_rect = OXTRectangleMake(0, 0, 0, 0);
		OXTPlatformSetWindowProperty(backdrop_window, kOXTPlatformWindowPropertyFrameRect, kOXTPlatformPropertyTypeRectangle, &t_rect);
        OXTPlatformConfigureBackdrop(backdrop_window);
		OXTPlatformShowWindow(backdrop_window);
	}
	else
	{
		OXTPlatformHideWindow(backdrop_window);
        OXTPlatformConfigureBackdrop(nil);
	}
}

void OXTScreenDC::enablebackdrop(void)
{
	if (backdrop_enabled)
		return;
	
	backdrop_enabled = true;
	m_backdrop_away = false;
	showbackdrop();
}

void OXTScreenDC::showbackdrop(void)
{
	placebackdrop();
	OXTPlatformConfigureBackdrop(backdrop_window);
	OXTPlatformShowWindow(backdrop_window);
}

// It covers the main screen, also when that has another size than before
void OXTScreenDC::placebackdrop(void)
{
	if (!backdrop_enabled)
		return;

	OXTRectangle t_rect;
	OXTPlatformGetScreenViewport(0, t_rect);
	OXTPlatformSetWindowProperty(backdrop_window, kOXTPlatformWindowPropertyContentRect, kOXTPlatformPropertyTypeRectangle, &t_rect);
}

// Another program comes to the front, or this one does again
void OXTScreenDC::hidebackdrop(bool p_hide)
{
	if (!backdrop_enabled || p_hide == m_backdrop_away)
		return;

	if (p_hide && !OXTInterfaceWindowSettings() . hide_backdrop)
		return;

	m_backdrop_away = p_hide;
	if (p_hide)
	{
		OXTPlatformHideWindow(backdrop_window);
		return;
	}

	showbackdrop();
	OXTPlatformRaiseWindowsWithBackdrop();
}

void OXTScreenDC::disablebackdrop(void)
{
	if (!backdrop_enabled)
		return;
	
	backdrop_enabled = false;
	
	enactraisewindows();
}

void OXTScreenDC::configurebackdrop(const OXTColor& p_colour, OXTPatternRef p_pattern)
{
	backdrop_pattern = p_pattern;
	backdrop_colour = p_colour;
	
	OXTPlatformInvalidateWindow(backdrop_window, nil);
    OXTPlatformUpdateWindow(backdrop_window);
}

void OXTScreenDC::assignbackdrop(Window_mode p_mode, Window p_window)
{
}

//////////

bool OXTScreenDC::isbackdrop(OXTPlatformWindowRef p_window)
{
	return backdrop_window == p_window;
}

void OXTScreenDC::redrawbackdrop(OXTPlatformSurfaceRef p_surface, OXTGRegionRef p_region)
{
    // MM-2014-07-31: [[ ThreadedRendering ]] Updated to use new platform surface API.
	OXTGContextRef t_context;
    OXTGRaster t_raster;
    OXTGIntegerRectangle t_bounds;
    t_bounds = OXTGRegionGetBounds(p_region);
	if (OXTPlatformSurfaceLockGraphics(p_surface, t_bounds, t_context, t_raster))
	{
		OXTGraphicsContext t_gfxcontext(t_context);
		t_gfxcontext . setforeground(backdrop_colour);
		if (backdrop_pattern != NULL)
			t_gfxcontext . setfillstyle(FillTiled, backdrop_pattern, 0, 0);
		else
			t_gfxcontext . setfillstyle(FillSolid, NULL, 0, 0);
		t_gfxcontext . fillrect(OXTRectangleFromOXTGIntegerRectangle(OXTGRegionGetBounds(p_region)), false);
		
		OXTPlatformSurfaceUnlockGraphics(p_surface, t_bounds, t_context, t_raster);
	}
}

void OXTScreenDC::mousedowninbackdrop(uint32_t p_button, uint32_t p_count)
{
	OXTDefaultStackGet() -> getcard() -> message_with_args(OXTM_mouse_down_in_backdrop, p_button + 1);
}

void OXTScreenDC::mouseupinbackdrop(uint32_t p_button, uint32_t p_count)
{
	OXTDefaultStackGet() -> getcard() -> message_with_args(OXTM_mouse_up_in_backdrop, p_button + 1);
}

void OXTScreenDC::mousereleaseinbackdrop(uint32_t p_button)
{
}
