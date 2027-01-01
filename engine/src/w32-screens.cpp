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
#include "currentstacks.h"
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
OXTGFloat OXTWin32GetLogicalToScreenScale(void)
{
	// TODO - determine the correct value on Win8.1 - this may depend on the display in question

	// IM-2014-08-08: [[ Bug 12372 ]] If pixel scaling is disabled, then
	// we don't need to scale from logical -> screen.
	if (!OXTResGetUsePixelScaling())
		return 1.0;

	uint32_t t_x, t_y;
	t_x = ((OXTScreenDC *)OXTscreen)->getscreenxdpi();
	t_y = ((OXTScreenDC *)OXTscreen)->getscreenydpi();

	return (OXTGFloat) OXTMax(t_x, t_y) / NORMAL_DENSITY;
}

////////////////////////////////////////////////////////////////////////////////

// IM-2014-01-28: [[ HiDPI ]] Return the DPI scale factor of the given monitor.
//   For system-DPI-aware applications this will be the global system DPI value.
//   For Per-Monitor-DPI-aware applications, this will be the effective DPI scale of the given monitor
bool OXTWin32GetMonitorPixelScale(HMONITOR p_monitor, OXTGFloat &r_pixel_scale)
{
	UINT t_xdpi, t_ydpi;
	HRESULT t_result;
	
	// try to get per-monitor DPI setting
	if (!OXTWin32GetDpiForMonitor(t_result, p_monitor, kOXTWin32MDTDefault, &t_xdpi, &t_ydpi) ||
		t_result != S_OK)
	{
		t_xdpi = ((OXTScreenDC *)OXTscreen)->getscreenxdpi();
		t_ydpi = ((OXTScreenDC *)OXTscreen)->getscreenydpi();
	}

	r_pixel_scale = (OXTGFloat)OXTMax(t_xdpi, t_ydpi) / NORMAL_DENSITY;

	return true;
}

///////////////////////////////////////////////////////////////////////////////

// IM-2014-08-08: [[ Bug 12372 ]] Set up dpi-awareness if pixel scaling is enabled
void OXTResPlatformInitPixelScaling()
{
	if (OXTModeCanEnablePixelScaling() && OXTModeGetPixelScalingEnabled())
	{
		// (A Windows that can't do it shows everything larger itself)
		BOOL t_result;
		OXTWin32SetProcessDPIAware(t_result);
	}
}

// IM-2014-01-27: [[ HiDPI ]] Return whether the application is DPI-aware
bool OXTResPlatformSupportsPixelScaling(void)
{
	BOOL t_aware;
	if (!OXTWin32IsProcessDPIAware(t_aware) || !t_aware)
		return false;

	// IM-2014-08-08: [[ Bug 12372 ]] Support for pixel scaling depends on
	// whether or not it is enabled for the current environment.
	return OXTModeGetPixelScalingEnabled();
}

// IM-2014-01-27: [[ HiDPI ]] On Windows, DPI-awareness can only be set at app startup or in the app manifest
bool OXTResPlatformCanChangePixelScaling(void)
{
	return false;
}

// IM-2014-01-30: [[ HiDPI ]] Pixel scale cannot be set on Windows
bool OXTResPlatformCanSetPixelScale(void)
{
	return false;
}

// IM-2014-01-30: [[ HiDPI ]] Pixel scale is 1.0 on Windows
OXTGFloat OXTResPlatformGetDefaultPixelScale(void)
{
	return 1.0;
}

// IM-2014-03-14: [[ HiDPI ]] UI scale is 1.0 on Windows
OXTGFloat OXTResPlatformGetUIDeviceScale(void)
{
	return 1.0;
}

// IM-2014-01-30: [[ HiDPI ]] No-op as this cannot be modified at runtime on Windows
void OXTResPlatformHandleScaleChange(void)
{
}

///////////////////////////////////////////////////////////////////////////////

extern OXTGFloat OXTWin32GetLogicalToScreenScale(void);

OXTPoint OXTScreenDC::logicaltoscreenpoint(const OXTPoint &p_point)
{
	OXTGFloat t_scale;
	t_scale = OXTWin32GetLogicalToScreenScale();
	return OXTPointTransform(p_point, OXTGAffineTransformMakeScale(t_scale, t_scale));
}

OXTPoint OXTScreenDC::screentologicalpoint(const OXTPoint &p_point)
{
	OXTGFloat t_scale;
	t_scale = 1 / OXTWin32GetLogicalToScreenScale();
	return OXTPointTransform(p_point, OXTGAffineTransformMakeScale(t_scale, t_scale));
}

OXTRectangle OXTScreenDC::logicaltoscreenrect(const OXTRectangle &p_rect)
{
	// IM-2014-04-21: [[ Bug 12236 ]] Switch to scaled floor function which
	// gives consistent width & height for different x, y values
	return OXTRectangleGetScaledFloorRect(p_rect, OXTWin32GetLogicalToScreenScale());
}

OXTRectangle OXTScreenDC::screentologicalrect(const OXTRectangle &p_rect)
{
	// IM-2014-04-21: [[ Bug 12236 ]] Switch to scaled ceiling function which
	// gives consistent width & height for different x, y values
	return OXTRectangleGetScaledCeilingRect(p_rect, 1 / OXTWin32GetLogicalToScreenScale());
}

////////////////////////////////////////////////////////////////////////////////

static inline OXTRectangle OXTRectangleFromWin32RECT(const RECT &p_rect)
{
	return OXTRectangleMake(p_rect.left, p_rect.top, p_rect.right - p_rect.left, p_rect.bottom - p_rect.top);
}

////////////////////////////////////////////////////////////////////////////////

// IM-2014-01-28: [[ HiDPI ]] Set OXTDisplay fields directly in monitor enumeration callback
static BOOL CALLBACK AddMonitorCallback(HMONITOR p_monitor, HDC p_monitor_dc, LPRECT p_rect, LPARAM p_displays)
{
	MONITORINFO t_info;
	t_info.cbSize = sizeof(MONITORINFO);

	if (GetMonitorInfo(p_monitor, &t_info))
	{
		// IM-2014-01-28: [[ HiDPI ]] Get the pixel scale for each display
		OXTGFloat t_scale;
		if (!OXTWin32GetMonitorPixelScale(p_monitor, t_scale))
			t_scale = 1.0;

		// IM-2014-01-28: [[ HiDPI ]] Convert screen to logical coords
		((OXTDisplayList *)p_displays) -> add(OXTscreen->screentologicalrect(OXTRectangleFromWin32RECT(t_info.rcMonitor)),
			OXTscreen->screentologicalrect(OXTRectangleFromWin32RECT(t_info.rcWork)), t_scale, (t_info.dwFlags & MONITORINFOF_PRIMARY) != 0);
	}

	return TRUE;
}

// IM-2014-01-28: [[ HiDPI ]] Refactored to handle display info caching in OXTUIDC superclass
bool OXTScreenDC::platform_getdisplays(bool p_effective, OXTDisplayList& x_displays)
{
	if (!EnumDisplayMonitors(NULL, NULL, AddMonitorCallback, (LPARAM)&x_displays) || x_displays . get_count() == 0)
	{
		RECT r;
		SystemParametersInfoA(SPI_GETWORKAREA, 0, &r, 0);

		// IM-2014-01-28: [[ HiDPI ]] Convert screen to logical coords
		x_displays . clear();
		x_displays . add(OXTRectangleMake(0, 0, platform_getwidth(), platform_getheight()), screentologicalrect(OXTRectangleFromWin32RECT(r)), 1.0);
	}

	// While the engine hides the taskbar, all of a screen can be used
	if (taskbarhidden)
	{
		OXTDisplayList t_displays = std::move(x_displays);
		x_displays . clear();
		for (uindex_t i = 0; i < t_displays . get_count(); i++)
			x_displays . add(t_displays[i] . viewport, t_displays[i] . viewport, t_displays[i] . pixel_scale);
	}

	return true;
}

// IM-2014-01-29: [[ HiDPI ]] We receive notification of desktop changes on Windows, so can safely cache display info
bool OXTScreenDC::platform_displayinfocacheable(void)
{
	return true;
}

////////////////////////////////////////////////////////////////////////////////

uint2 OXTScreenDC::platform_getwidth()
{
	HDC winhdc = GetDC(NULL);

	uint32_t t_width;
	t_width = GetDeviceCaps(winhdc, HORZRES);

	ReleaseDC(NULL, winhdc);

	// IM-2014-01-28: [[ HiDPI ]] Convert screen width to logical size
	t_width = t_width / OXTWin32GetLogicalToScreenScale();

	return t_width;
}

uint2 OXTScreenDC::platform_getheight()
{
	HDC winhdc = GetDC(NULL);

	uint32_t t_height;
	t_height = (uint2)GetDeviceCaps(winhdc, VERTRES);

	ReleaseDC(NULL, winhdc);

	// IM-2014-01-28: [[ HiDPI ]] Convert screen height to logical size
	t_height = t_height / OXTWin32GetLogicalToScreenScale();

	return t_height;
}

////////////////////////////////////////////////////////////////////////////////

void OXTScreenDC::updatemetrics(void)
{
	/* Get the DC representing the whole 'screen' so we can get default dpi
	 * metrics from it. */
	HDC t_dc;
	t_dc = GetDC(NULL);
	if (t_dc != NULL)
	{
		m_metrics_x_dpi = GetDeviceCaps(t_dc, LOGPIXELSX);
		m_metrics_y_dpi = GetDeviceCaps(t_dc, LOGPIXELSY);
		ReleaseDC(NULL, t_dc);
	}
	else
	{
		m_metrics_x_dpi = 96;
		m_metrics_y_dpi = 96;
	}

	/* Fetch the 'non-client-metrics' which contains the names of fonts to use
	 * which match the current system settings. */
	m_metrics_non_client.cbSize = sizeof(m_metrics_non_client);
	if (!SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(m_metrics_non_client), &m_metrics_non_client, 0))
	{
		memset(&m_metrics_non_client, 0, sizeof(m_metrics_non_client));
	}
}

void OXTScreenDC::processdesktopchanged(bool p_notify, bool p_update_fonts)
{
	// IM-2014-01-28: [[ HiDPI ]] Use updatedisplayinfo() method to update & compare display details
	bool t_changed;
	t_changed = false;

	/* Update any system metrics which are used often and are cached. */
	updatemetrics();

	updatedisplayinfo(t_changed);

	if (t_changed && backdrop_active)
		placebackdrop();

    // Force a recompute of fonts as they may have changed
	if (p_update_fonts)
	    OXTdispatcher->recomputefonts(NULL, true);
    //OXTRedrawDirtyScreen();
    
	// OXT-Beyond: (without a stack there is nobody to tell)
	if (p_notify && t_changed && OXTDefaultStackGet() != NULL)
		OXTscreen -> delaymessage(OXTDefaultStackGet() -> getcurcard(), OXTM_desktop_changed);
}
