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

// The computer's screens on Windows, and the scale that Windows draws at

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "globals.h"
#include "dispatch.h"
#include "stack.h"
#include "card.h"
#include "util.h"

#include "w32dc.h"
#include "w32compat.h"
#include "mode.h"
#include "graphics_util.h"
#include "resolution.h"

extern "C"
{
#define COMPILE_MULTIMON_STUBS  1
#include <multimon.h>
};

////////////////////////////////////////////////////////////////////////////////

#define NORMAL_DENSITY (96.0)

// IM-2014-01-28: [[ HiDPI ]] Return the DPI scale factor of the main screen.
//   This gives us the pixelscale for system-DPI-aware applications.
MCGFloat MCWin32GetLogicalToScreenScale(void)
{
	// TODO - determine the correct value on Win8.1 - this may depend on the display in question

	// IM-2014-08-08: [[ Bug 12372 ]] If pixel scaling is disabled, then
	// we don't need to scale from logical -> screen.
	if (!MCResGetUsePixelScaling())
		return 1.0;

	uint32_t t_x, t_y;
	t_x = ((MCScreenDC *)MCscreen)->getscreenxdpi();
	t_y = ((MCScreenDC *)MCscreen)->getscreenydpi();

	return (MCGFloat) MCMax(t_x, t_y) / NORMAL_DENSITY;
}

////////////////////////////////////////////////////////////////////////////////

// IM-2014-01-28: [[ HiDPI ]] Return the DPI scale factor of the given monitor.
//   For system-DPI-aware applications this will be the global system DPI value.
//   For Per-Monitor-DPI-aware applications, this will be the effective DPI scale of the given monitor
bool MCWin32GetMonitorPixelScale(HMONITOR p_monitor, MCGFloat &r_pixel_scale)
{
	UINT t_xdpi, t_ydpi;
	HRESULT t_result;
	
	// try to get per-monitor DPI setting
	if (!MCWin32GetDpiForMonitor(t_result, p_monitor, kMCWin32MDTDefault, &t_xdpi, &t_ydpi) ||
		t_result != S_OK)
	{
		t_xdpi = ((MCScreenDC *)MCscreen)->getscreenxdpi();
		t_ydpi = ((MCScreenDC *)MCscreen)->getscreenydpi();
	}

	r_pixel_scale = (MCGFloat)MCMax(t_xdpi, t_ydpi) / NORMAL_DENSITY;

	return true;
}

///////////////////////////////////////////////////////////////////////////////

// IM-2014-08-08: [[ Bug 12372 ]] Set up dpi-awareness if pixel scaling is enabled
void MCResPlatformInitPixelScaling()
{
	if (MCModeCanEnablePixelScaling() && MCModeGetPixelScalingEnabled())
	{
		BOOL t_result;
		/* UNCHECKED */ MCWin32SetProcessDPIAware(t_result);
	}
}

// IM-2014-01-27: [[ HiDPI ]] Return whether the application is DPI-aware
bool MCResPlatformSupportsPixelScaling(void)
{
	BOOL t_aware;
	if (!MCWin32IsProcessDPIAware(t_aware) || !t_aware)
		return false;

	// IM-2014-08-08: [[ Bug 12372 ]] Support for pixel scaling depends on
	// whether or not it is enabled for the current environment.
	return MCModeGetPixelScalingEnabled();
}

// IM-2014-01-27: [[ HiDPI ]] On Windows, DPI-awareness can only be set at app startup or in the app manifest
bool MCResPlatformCanChangePixelScaling(void)
{
	return false;
}

// IM-2014-01-30: [[ HiDPI ]] Pixel scale cannot be set on Windows
bool MCResPlatformCanSetPixelScale(void)
{
	return false;
}

// IM-2014-01-30: [[ HiDPI ]] Pixel scale is 1.0 on Windows
MCGFloat MCResPlatformGetDefaultPixelScale(void)
{
	return 1.0;
}

// IM-2014-03-14: [[ HiDPI ]] UI scale is 1.0 on Windows
MCGFloat MCResPlatformGetUIDeviceScale(void)
{
	return 1.0;
}

// IM-2014-01-30: [[ HiDPI ]] No-op as this cannot be modified at runtime on Windows
void MCResPlatformHandleScaleChange(void)
{
}

///////////////////////////////////////////////////////////////////////////////

extern MCGFloat MCWin32GetLogicalToScreenScale(void);

MCPoint MCScreenDC::logicaltoscreenpoint(const MCPoint &p_point)
{
	MCGFloat t_scale;
	t_scale = MCWin32GetLogicalToScreenScale();
	return MCPointTransform(p_point, MCGAffineTransformMakeScale(t_scale, t_scale));
}

MCPoint MCScreenDC::screentologicalpoint(const MCPoint &p_point)
{
	MCGFloat t_scale;
	t_scale = 1 / MCWin32GetLogicalToScreenScale();
	return MCPointTransform(p_point, MCGAffineTransformMakeScale(t_scale, t_scale));
}

MCRectangle MCScreenDC::logicaltoscreenrect(const MCRectangle &p_rect)
{
	// IM-2014-04-21: [[ Bug 12236 ]] Switch to scaled floor function which
	// gives consistent width & height for different x, y values
	return MCRectangleGetScaledFloorRect(p_rect, MCWin32GetLogicalToScreenScale());
}

MCRectangle MCScreenDC::screentologicalrect(const MCRectangle &p_rect)
{
	// IM-2014-04-21: [[ Bug 12236 ]] Switch to scaled ceiling function which
	// gives consistent width & height for different x, y values
	return MCRectangleGetScaledCeilingRect(p_rect, 1 / MCWin32GetLogicalToScreenScale());
}

////////////////////////////////////////////////////////////////////////////////

static inline MCRectangle MCRectangleFromWin32RECT(const RECT &p_rect)
{
	return MCRectangleMake(p_rect.left, p_rect.top, p_rect.right - p_rect.left, p_rect.bottom - p_rect.top);
}

////////////////////////////////////////////////////////////////////////////////

// IM-2014-01-28: [[ HiDPI ]] Set MCDisplay fields directly in monitor enumeration callback
static BOOL CALLBACK AddMonitorCallback(HMONITOR p_monitor, HDC p_monitor_dc, LPRECT p_rect, LPARAM p_displays)
{
	MONITORINFO t_info;
	t_info.cbSize = sizeof(MONITORINFO);

	if (GetMonitorInfo(p_monitor, &t_info))
	{
		// IM-2014-01-28: [[ HiDPI ]] Get the pixel scale for each display
		MCGFloat t_scale;
		if (!MCWin32GetMonitorPixelScale(p_monitor, t_scale))
			t_scale = 1.0;

		// IM-2014-01-28: [[ HiDPI ]] Convert screen to logical coords
		((MCDisplayList *)p_displays) -> add(MCscreen->screentologicalrect(MCRectangleFromWin32RECT(t_info.rcMonitor)),
			MCscreen->screentologicalrect(MCRectangleFromWin32RECT(t_info.rcWork)), t_scale, (t_info.dwFlags & MONITORINFOF_PRIMARY) != 0);
	}

	return TRUE;
}

// IM-2014-01-28: [[ HiDPI ]] Refactored to handle display info caching in MCUIDC superclass
bool MCScreenDC::platform_getdisplays(bool p_effective, MCDisplayList& x_displays)
{
	if (!EnumDisplayMonitors(NULL, NULL, AddMonitorCallback, (LPARAM)&x_displays) || x_displays . get_count() == 0)
	{
		RECT r;
		SystemParametersInfoA(SPI_GETWORKAREA, 0, &r, 0);

		// IM-2014-01-28: [[ HiDPI ]] Convert screen to logical coords
		x_displays . clear();
		x_displays . add(MCRectangleMake(0, 0, platform_getwidth(), platform_getheight()), screentologicalrect(MCRectangleFromWin32RECT(r)), 1.0);
	}

	// While the engine hides the taskbar, all of a screen can be used
	if (taskbarhidden)
	{
		MCDisplayList t_displays = std::move(x_displays);
		x_displays . clear();
		for (uindex_t i = 0; i < t_displays . get_count(); i++)
			x_displays . add(t_displays[i] . viewport, t_displays[i] . viewport, t_displays[i] . pixel_scale);
	}

	return true;
}

// IM-2014-01-29: [[ HiDPI ]] We receive notification of desktop changes on Windows, so can safely cache display info
bool MCScreenDC::platform_displayinfocacheable(void)
{
	return true;
}

////////////////////////////////////////////////////////////////////////////////

uint2 MCScreenDC::platform_getwidth()
{
	HDC winhdc = GetDC(NULL);

	uint32_t t_width;
	t_width = GetDeviceCaps(winhdc, HORZRES);

	ReleaseDC(NULL, winhdc);

	// IM-2014-01-28: [[ HiDPI ]] Convert screen width to logical size
	t_width = t_width / MCWin32GetLogicalToScreenScale();

	return t_width;
}

uint2 MCScreenDC::platform_getheight()
{
	HDC winhdc = GetDC(NULL);

	uint32_t t_height;
	t_height = (uint2)GetDeviceCaps(winhdc, VERTRES);

	ReleaseDC(NULL, winhdc);

	// IM-2014-01-28: [[ HiDPI ]] Convert screen height to logical size
	t_height = t_height / MCWin32GetLogicalToScreenScale();

	return t_height;
}

////////////////////////////////////////////////////////////////////////////////

void MCScreenDC::processdesktopchanged(bool p_notify, bool p_update_fonts)
{
	// IM-2014-01-28: [[ HiDPI ]] Use updatedisplayinfo() method to update & compare display details
	bool t_changed;
	t_changed = false;

	/* Update any system metrics which are used often and are cached. */
	updatemetrics();

	updatedisplayinfo(t_changed);

	if (t_changed && backdrop_active)
	{
		// The workarea is in logical coordinates but SetWindowPos wants
		// physical screen pixels, so convert it as initialisebackdrop does;
		// otherwise the backdrop came out the wrong size and in the wrong
		// place at 125% or 150% scaling after a display change.
		MCRectangle t_screen_rect;
		t_screen_rect = logicaltoscreenrect(getdisplays() . get_main() . workarea);
		SetWindowPos(backdrop_window, NULL, t_screen_rect . x, t_screen_rect . y, t_screen_rect . width, t_screen_rect . height, 0);
	}

    // Force a recompute of fonts as they may have changed
	if (p_update_fonts)
	    MCdispatcher->recomputefonts(NULL, true);
    //MCRedrawDirtyScreen();
    
	// OXT-Beyond: (without a stack there is nobody to tell)
	if (p_notify && t_changed && MCdefaultstackptr != NULL)
		MCscreen -> delaymessage(MCdefaultstackptr -> getcurcard(), MCM_desktop_changed);
}
