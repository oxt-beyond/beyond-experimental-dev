/* Copyright (C) 2015 LiveCode Ltd.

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

#include "core.h"

#include "libbrowser_cef.h"
#include "libbrowser_cef_window_lnx.h"

#include <X11/Xlib.h>

////////////////////////////////////////////////////////////////////////////////

class OXTCefLinuxBrowser : public OXTCefBrowserBase
{
public:
	OXTCefLinuxBrowser(Display *p_display, Window p_parent_window);
	virtual ~OXTCefLinuxBrowser(void);

	bool GetXDisplay(Display *&r_display);
	bool GetXWindow(Window &r_window);

	virtual void PlatformConfigureWindow(CefWindowInfo &r_info);
	virtual bool PlatformGetNativeLayer(void *&r_layer);

	virtual bool PlatformSetVisible(bool p_visible);
	virtual bool PlatformGetVisible(bool &r_visible);

	virtual bool PlatformGetRect(OXTBrowserRect &r_rect);
	virtual bool PlatformSetRect(const OXTBrowserRect &p_rect);
	virtual bool PlatformRequestAuthCredentials(const OXTCefAuthRequest &p_request);
	virtual void PlatformResetAuthRequests(bool p_page_left);

	virtual bool PlatformGetAllowUserInteraction(bool &r_allow_interaction);
	virtual bool PlatformSetAllowUserInteraction(bool p_allow_interaction);

private:
	Display *m_display;
	Window m_parent_window;
};

//////////

OXTCefLinuxBrowser::OXTCefLinuxBrowser(Display *p_display, Window p_parent_window)
{
	m_display = p_display;
	m_parent_window = p_parent_window;
}

OXTCefLinuxBrowser::~OXTCefLinuxBrowser()
{
}

//////////

bool OXTCefLinuxBrowser::GetXDisplay(Display *&r_display)
{
	r_display = m_display;
	return true;
}

bool OXTCefLinuxBrowser::GetXWindow(Window &r_window)
{
	CefRefPtr<CefBrowser> t_browser;
	t_browser = GetCefBrowser();

	if (t_browser == nil)
		return false;

	Window t_window;
	t_window = t_browser->GetHost()->GetWindowHandle();

	if (t_window == None)
		return false;

	r_window = t_window;

	return true;
}

//////////

bool OXTCefLinuxBrowser::PlatformGetNativeLayer(void *&r_layer)
{
	return GetXWindow((Window&)r_layer);
}

void OXTCefLinuxBrowser::PlatformConfigureWindow(CefWindowInfo &r_info)
{
	// Only the parent: the size stays CEF's default, as when the root
	// window was the parent, and the native layer sets the real one
	r_info.parent_window = OXTCefLinuxGetHolderWindow(m_display);
}

bool OXTCefLinuxBrowser::PlatformGetRect(OXTBrowserRect &r_rect)
{
	Display *t_display;
	if (!GetXDisplay(t_display))
		return false;

	Window t_window;
	if (!GetXWindow(t_window))
		return false;

	Window t_root;
	int32_t t_win_x, t_win_y;
	uint32_t t_width, t_height, t_border_width, t_depth;

	// (There is none when the window is gone, with the stack that it was in)
	if (XGetGeometry(t_display, t_window, &t_root, &t_win_x, &t_win_y, &t_width, &t_height, &t_border_width, &t_depth) == 0)
		return false;

	r_rect.left = t_win_x;
	r_rect.top = t_win_y;
	r_rect.right = t_win_x + t_width;
	r_rect.bottom = t_win_y + t_height;

	return true;
}

bool OXTCefLinuxBrowser::PlatformSetRect(const OXTBrowserRect &p_rect)
{
	Display *t_display;
	if (!GetXDisplay(t_display))
		return false;

	Window t_window;
	if (!GetXWindow(t_window))
		return false;

	XMoveResizeWindow(t_display, t_window, p_rect.left, p_rect.top, p_rect.right - p_rect.left, p_rect.bottom - p_rect.top);

	return true;
}

bool OXTCefLinuxBrowser::PlatformGetVisible(bool &r_visible)
{
	Display *t_display;
	if (!GetXDisplay(t_display))
		return false;

	Window t_window;
	if (!GetXWindow(t_window))
		return false;

	XWindowAttributes t_attributes;
	if (XGetWindowAttributes(t_display, t_window, &t_attributes) == 0)
		return false;
	
	r_visible = t_attributes.map_state != IsUnmapped;
	
	return true;
}

bool OXTCefLinuxBrowser::PlatformSetVisible(bool p_visible)
{
	Display *t_display;
	if (!GetXDisplay(t_display))
		return false;

	Window t_window;
	if (!GetXWindow(t_window))
		return false;

	if (p_visible)
		XMapWindow(t_display, t_window);
	else
		XUnmapWindow(t_display, t_window);
		
	return true;
}

bool OXTCefLinuxBrowser::PlatformRequestAuthCredentials(const OXTCefAuthRequest &p_request)
{
	/* TODO - implement */
	return false;
}

void OXTCefLinuxBrowser::PlatformResetAuthRequests(bool p_page_left)
{
}

bool OXTCefLinuxBrowser::PlatformGetAllowUserInteraction(bool &r_value)
{
	/* TODO - implement */
	r_value = true;
	return false;
}

bool OXTCefLinuxBrowser::PlatformSetAllowUserInteraction(bool p_value)
{
	/* TODO - implement */
	return false;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTCefPlatformCreateBrowser(void *p_display, void *p_window_id, OXTCefBrowserBase *&r_browser)
{
	OXTCefLinuxBrowser *t_browser;
	t_browser = new (nothrow) OXTCefLinuxBrowser((Display*)p_display, (Window)p_window_id);
	
	if (t_browser == nil)
		return false;
	
	r_browser = t_browser;
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTCefPlatformEnableHiDPI()
{
    return true;
}

bool OXTCefPlatformGetHiDPIEnabled()
{
    return false;
}

// OXT-Beyond: [[ HiDPI ]] The engine's scale from points to the screen's
// pixels (lnxdc.cpp), weak so that an engine without the desktop's display
// code (the server engine, which never makes a browser) still links.
extern "C" double OXTLinuxGetBrowserDeviceScale(void) __attribute__((weak));

double OXTCefPlatformGetDeviceScaleFactor()
{
	if (OXTLinuxGetBrowserDeviceScale == nullptr)
		return 1.0;
	return OXTLinuxGetBrowserDeviceScale();
}

////////////////////////////////////////////////////////////////////////////////
