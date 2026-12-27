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

#ifndef __MC_LIBBROWSER_CEF_WINDOW_LNX_H__
#define __MC_LIBBROWSER_CEF_WINDOW_LNX_H__

// OXT-Beyond: The window that CEF creates its browser windows in, for the
// browser widget (libbrowser_cef_lnx.cpp) and revBrowser
// (revbrowser/src/cefbrowser_lnx.cpp), until each one is moved into its
// stack's window: by the native layer (MCNativeLayerX11), or by revBrowser.
//
// It cannot be the stack's window. CEF's window takes its colormap from the
// window around it, and the X server refuses that when the two have different
// visuals. A stack's window has one with an alpha channel on a desktop that
// composites its windows, as nearly all do: revBrowser showed an empty place
// there, and with CEF 74 the program ended.
//
// It cannot be the root window. A browser window made directly on that is a
// top-level window, so the window manager takes it as soon as CEF maps it:
// depending on the window manager and on timing, the browser widget then
// stayed unmapped after the native layer took it (an empty browser, typically
// from the second browser on) or was shown and focused as a window of its own.
//
// This window is a child of the root window with the root's visual, the visual
// CEF needs. It is never mapped and is override-redirect, so the window manager
// never sees it or its children. One for the process, never destroyed.

#include <X11/Xlib.h>

static inline Window MCCefLinuxGetHolderWindow(Display *p_display)
{
	static Window s_cef_holder_window = None;
	
	if (s_cef_holder_window == None && p_display != nullptr)
	{
		XSetWindowAttributes t_attributes;
		t_attributes.override_redirect = True;
		s_cef_holder_window = XCreateWindow(p_display, DefaultRootWindow(p_display),
		                                    -100, -100, 1, 1, 0,
		                                    CopyFromParent, InputOutput, CopyFromParent,
		                                    CWOverrideRedirect, &t_attributes);
		// CEF uses a connection of its own, so the window must exist on the
		// server before CEF creates the browser window in it
		XSync(p_display, False);
	}
	
	return s_cef_holder_window;
}

#endif
