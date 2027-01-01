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

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "eventqueue.h"
#include "graphics_util.h"
#include "stack.h"
#include "card.h"
#include "resolution.h"
#include "util.h"

#include "mbldc.h"
#include "mblandroidutil.h"
#include "mblandroidwindow.h"

#include <jni.h>
#include "mblandroidjava.h"

// The screen of the device and its pixels, and the place that the window has on it

////////////////////////////////////////////////////////////////////////////////

// IM-2014-01-31: [[ HiDPI ]] Return the screen pixel density
OXTGFloat OXTAndroidGetSystemScale(void)
{
	OXTGFloat t_scale;
	OXTAndroidEngineCall("getPixelDensity", "f", &t_scale);
	
	return t_scale;
}

////////////////////////////////////////////////////////////////////////////////

void OXTResPlatformInitPixelScaling(void)
{
}

// IM-2014-01-31: [[ HiDPI ]] Pixel scaling supported on android
bool OXTResPlatformSupportsPixelScaling(void)
{
	return true;
}

// IM-2014-01-31: [[ HiDPI ]] Pixel scaling cannot be disabled on Android
bool OXTResPlatformCanChangePixelScaling(void)
{
	return false;
}

// IM-2014-01-31: [[ HiDPI ]] The pixelScale can be set on Android
bool OXTResPlatformCanSetPixelScale(void)
{
	return true;
}

//////////

// IM-2014-01-31: [[ HiDPI ]] The default pixel scale on android is the display density
OXTGFloat OXTResPlatformGetDefaultPixelScale(void)
{
	return OXTAndroidGetSystemScale();
}

// IM-2014-03-14: [[ HiDPI ]] UI scale is 1.0 on Android
OXTGFloat OXTResPlatformGetUIDeviceScale(void)
{
	return 1.0;
}

// IM-2014-01-31: [[ HiDPI ]] On Android use the configured pixelScale
OXTGFloat OXTScreenDC::logicaltoscreenscale(void)
{
	return OXTResGetPixelScale();
}

//////////

void OXTResPlatformHandleScaleChange(void)
{
	// IM-2014-01-31: [[ HiDPI ]] Update the main stack geometry
	static_cast<OXTScreenDC *>(OXTscreen) -> do_fit_window();
}

////////////////////////////////////////////////////////////////////////////////

OXTPoint OXTScreenDC::logicaltoscreenpoint(const OXTPoint &p_point)
{
	OXTGFloat t_scale;
	t_scale = logicaltoscreenscale();
	return OXTPointTransform(p_point, OXTGAffineTransformMakeScale(t_scale, t_scale));
}

OXTPoint OXTScreenDC::screentologicalpoint(const OXTPoint &p_point)
{
	OXTGFloat t_scale;
	t_scale = 1 / logicaltoscreenscale();
	return OXTPointTransform(p_point, OXTGAffineTransformMakeScale(t_scale, t_scale));
}

OXTRectangle OXTScreenDC::logicaltoscreenrect(const OXTRectangle &p_rect)
{
	return OXTRectangleGetScaledInterior(p_rect, logicaltoscreenscale());
}

OXTRectangle OXTScreenDC::screentologicalrect(const OXTRectangle &p_rect)
{
	return OXTRectangleGetScaledBounds(p_rect, 1 / logicaltoscreenscale());
}

////////////////////////////////////////////////////////////////////////////////

uint2 OXTScreenDC::device_getwidth()
{
	return 320;
}

uint2 OXTScreenDC::device_getheight()
{
	return 480;
}

// IM-2014-01-31: [[ HiDPI ]] Refactor to return display rects in logical coords and include pixel scale
bool OXTScreenDC::platform_getdisplays(bool p_effective, OXTDisplayList& x_displays)
{
	OXTRectangle t_viewport, t_workarea;

	OXTAutoStringRef t_rect_string;
	int2 t_left = 0, t_top = 0, t_right = 0, t_bottom = 0;

	// The workarea is the rect of the screen
	// not covered by any OS furniture, the viewport the whole area of the sreen.

	// IM-2013-11-15: [[ Bug 10485 ]] Use appropriate java method to get (effective) working screenrect
	if (p_effective)
		OXTAndroidEngineCall("getEffectiveWorkareaAsString", "x", &(&t_rect_string));
	else
        OXTAndroidEngineCall("getWorkareaAsString", "x", &(&t_rect_string));
	// (An area that Java can't say is empty)
	if (!t_rect_string . IsSet() || !OXTU_stoi2x4(*t_rect_string, t_left, t_top, t_right, t_bottom))
		t_left = t_top = t_right = t_bottom = 0;

	t_workarea = OXTRectangleMake(t_left, t_top, t_right - t_left, t_bottom - t_top);

    OXTAutoStringRef t_viewport_string;
	OXTAndroidEngineCall("getViewportAsString", "x", &(&t_viewport_string));
	if (!t_viewport_string . IsSet() || !OXTU_stoi2x4(*t_viewport_string, t_left, t_top, t_right, t_bottom))
		t_left = t_top = t_right = t_bottom = 0;

	t_viewport = OXTRectangleMake(t_left, t_top, t_right - t_left, t_bottom - t_top);

	// IM-2014-01-31: [[ HiDPI ]] Convert screen to logical coords
	t_viewport = OXTScreenDC::screentologicalrect(t_viewport);
	t_workarea = OXTScreenDC::screentologicalrect(t_workarea);

	OXTLog("getdisplays(effective=%s): workarea(%d,%d,%d,%d) viewport(%d,%d,%d,%d)", p_effective?"true":"false",
		  t_workarea.x, t_workarea.y, t_workarea.width, t_workarea.height,
		  t_viewport.x, t_viewport.y, t_viewport.width, t_viewport.height);

	x_displays . add(t_viewport, t_workarea, OXTAndroidGetSystemScale());
	return true;
}

// IM-2014-01-31: [[ HiDPI ]] Display info updating not yet implemented on Android
bool OXTScreenDC::platform_displayinfocacheable(void)
{
	return true;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTScreenDC::platform_getwindowgeometry(Window w, OXTRectangle &r_rect)
{
	OXTRectangle t_rect;
	if (!device_getwindowgeometry(w, t_rect))
		return false;
	
	// IM-2014-01-31: [[ HiDPI ]] Convert screen to logical coords
	r_rect = screentologicalrect(t_rect);
	
	return true;
}

bool OXTScreenDC::device_getwindowgeometry(Window w, OXTRectangle &drect)
{
	drect = OXTAndroidWindowGetBounds();
	return true;
}

////////////////////////////////////////////////////////////////////////////////

void OXTScreenDC::do_fit_window(void)
{
	if (m_current_window == nil)
		return;

	// Make sure view is configured to be the right size...
	OXTRectangle drect;
	drect = OXTAndroidWindowGetBounds();

	// IM-2014-03-03: [[ Bug 11836 ]] Store window topleft in logical coords
	OXTPoint t_topleft;
	t_topleft = OXTPointMake(drect.x, drect.y);

	t_topleft = screentologicalpoint(t_topleft);

	m_window_left = t_topleft . x;
	m_window_top = t_topleft . y;

	// IM-2014-02-14: [[ HiDPI ]] Post backing scale changes with window reshape message
	OXTEventQueuePostWindowReshape((OXTStack *)m_current_window, OXTResGetPixelScale());

	// When we get a resize from android, we need to redraw the whole thing
	// as the buffer will have changed!
	((OXTStack *)m_current_window) -> dirtyrect(((OXTStack *)m_current_window) -> getcurcard() -> getrect());
}
