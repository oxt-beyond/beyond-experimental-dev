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

#include "core.h"

#include "revolution/external.h"

#include "cefbrowser.h"
#include "libbrowser_cef_window_lnx.h"

#include <X11/Xlib.h>
#include <dirent.h>
#include <dlfcn.h>
#include <ftw.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include <string>

////////////////////////////////////////////////////////////////////////////////

class OXTCefLinuxBrowser : public OXTCefBrowserBase
{
public:
	OXTCefLinuxBrowser(Window p_parent_window);
	virtual ~OXTCefLinuxBrowser(void);

	static bool GetXDisplay(Display *&r_display);
	bool GetXWindow(Window &r_window);

	virtual void PlatformConfigureWindow(CefWindowInfo &r_info);
	virtual void OnCefBrowserCreated(CefRefPtr<CefBrowser> p_browser);

	virtual bool PlatformSetVisible(bool p_visible);
	virtual bool PlatformGetVisible(bool &r_visible);

	virtual bool PlatformGetRect(int32_t &r_left, int32_t &r_top, int32_t &r_right, int32_t &r_bottom);
	virtual bool PlatformSetRect(int32_t p_left, int32_t p_top, int32_t p_right, int32_t p_bottom);
	virtual bool PlatformGetWindowID(uintptr_t &r_id);

	virtual bool PlatformGetAuthCredentials(bool p_is_proxy, const CefString &p_url, const CefString &p_realm, OXTCefAuthScheme p_auth_scheme, CefString &r_user, CefString &r_password);

private:
	Window m_parent_window;
	// Whether Chromium's window is made in the holder window
	bool m_uses_holder;
};

//////////

OXTCefLinuxBrowser::OXTCefLinuxBrowser(Window p_parent_window)
{
	m_parent_window = p_parent_window;
	m_uses_holder = false;
}

OXTCefLinuxBrowser::~OXTCefLinuxBrowser()
{
}

//////////

bool OXTCefLinuxBrowser::GetXDisplay(Display *&r_display)
{
	void *t_display;
	int t_result;
	
	GetXDisplayHandle(&t_display, &t_result);
	
	if (t_result == EXTERNAL_FAILURE)
		return false;
		
	r_display = (Display*)t_display;
	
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

static bool s_x_request_failed = false;

static int OXTCefLinuxNoteXError(Display *, XErrorEvent *)
{
	s_x_request_failed = true;
	return 0;
}

// OXT-Beyond: Move CEF's window into the stack's. CEF made it through a
// connection of its own, which the server may not have read yet, and a script
// can give the id of a window that is not there: either is an error, and those
// of the engine's connection end the program.
static void OXTCefLinuxMoveWindow(Display *p_display, Window p_window, Window p_parent)
{
	XSync(p_display, False);
	
	XErrorHandler t_handler;
	t_handler = XSetErrorHandler(OXTCefLinuxNoteXError);
	
	for (int i = 0; i < 50; i++)
	{
		s_x_request_failed = false;
		XReparentWindow(p_display, p_window, p_parent, 0, 0);
		XSync(p_display, False);
		if (!s_x_request_failed)
			break;
		
		usleep(10000);
	}
	
	XSetErrorHandler(t_handler);
}

void OXTCefLinuxBrowser::PlatformConfigureWindow(CefWindowInfo &r_info)
{
	Window t_window;
	t_window = m_parent_window;
	
	// OXT-Beyond: not in the stack's window yet (libbrowser_cef_window_lnx.h,
	// OnCefBrowserCreated). Without a window id the browser is a window on
	// the desktop, and that is where it is made.
	Display *t_display;
	if (m_parent_window != None && GetXDisplay(t_display) && OXTCefLinuxGetHolderWindow(t_display) != None)
	{
		m_uses_holder = true;
		t_window = OXTCefLinuxGetHolderWindow(t_display);
	}
	
	r_info.SetAsChild(t_window, CefRect(0,0,1,1));
}

void OXTCefLinuxBrowser::OnCefBrowserCreated(CefRefPtr<CefBrowser> p_browser)
{
	OXTCefBrowserBase::OnCefBrowserCreated(p_browser);
	
	Display *t_display;
	Window t_window;
	if (m_uses_holder && GetXDisplay(t_display) && GetXWindow(t_window))
		OXTCefLinuxMoveWindow(t_display, t_window, m_parent_window);
}

bool OXTCefLinuxBrowser::PlatformGetRect(int32_t &r_left, int32_t &r_top, int32_t &r_right, int32_t &r_bottom)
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

	r_left = t_win_x;
	r_top = t_win_y;
	r_right = t_win_x + t_width;
	r_bottom = t_win_y + t_height;

	return true;
}

bool OXTCefLinuxBrowser::PlatformSetRect(int32_t p_left, int32_t p_top, int32_t p_right, int32_t p_bottom)
{
	Display *t_display;
	if (!GetXDisplay(t_display))
		return false;

	Window t_window;
	if (!GetXWindow(t_window))
		return false;

	XMoveResizeWindow(t_display, t_window, p_left, p_top, p_right - p_left, p_bottom - p_top);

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

	// (There are none when the window is gone, with the stack that it was in)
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

bool OXTCefLinuxBrowser::PlatformGetWindowID(uintptr_t &r_id)
{
	r_id = uintptr_t(m_parent_window);
	return true;
}

bool OXTCefLinuxBrowser::PlatformGetAuthCredentials(bool p_is_proxy, const CefString &p_url, const CefString &p_realm, OXTCefAuthScheme p_auth_scheme, CefString &r_user, CefString &r_password)
{
	/* TODO - implement */
	return false;
}

//////////

void OXTCefPlatformCloseBrowserWindow(CefRefPtr<CefBrowser> p_browser)
{
	Window t_window;
	t_window = p_browser->GetHost()->GetWindowHandle();
	
	Display *t_display;
	if (!OXTCefLinuxBrowser::GetXDisplay(t_display))
		return;
	
	XDestroyWindow(t_display, t_window);
}

//////////

static int OXTCefLinuxRemoveEntry(const char *p_path, const struct stat *, int, struct FTW *)
{
	// (what cannot be removed does not keep the rest)
	remove(p_path);
	return 0;
}

// Ends the processes that Chromium has started for the program with p_folder,
// which all have its name on their command line. Whether there still were any.
static bool OXTCefLinuxEndProcesses(const char *p_folder)
{
	DIR *t_processes;
	t_processes = opendir("/proc");
	if (t_processes == nil)
		return false;
	
	std::string t_option;
	t_option = std::string("--user-data-dir=") + p_folder;
	
	bool t_found;
	t_found = false;
	while (struct dirent *t_entry = readdir(t_processes))
	{
		pid_t t_process;
		t_process = atoi(t_entry->d_name);
		if (t_process <= 0 || t_process == getpid())
			continue;
		
		FILE *t_file;
		t_file = fopen((std::string("/proc/") + t_entry->d_name + "/cmdline").c_str(), "r");
		if (t_file == nil)
			continue;
		
		std::string t_command;
		char t_part[4096];
		size_t t_length;
		while ((t_length = fread(t_part, 1, sizeof(t_part), t_file)) > 0)
			t_command.append(t_part, t_length);
		fclose(t_file);
		
		// (one that has ended and that nobody has asked about has no command
		// line any more)
		size_t t_at;
		t_at = t_command.find(t_option);
		if (t_at == std::string::npos)
			continue;
		
		// (with a space or a null after it, or it is the name of another)
		t_at += t_option.size();
		if (t_at < t_command.size() && t_command[t_at] != ' ' && t_command[t_at] != '\0')
			continue;
		
		if (kill(t_process, SIGKILL) == 0)
			t_found = true;
	}
	closedir(t_processes);
	
	return t_found;
}

// (CefDeleteFile does nothing on this thread, which is the one of Chromium's
// windows)
void OXTCefPlatformRemoveFolder(const char *p_folder)
{
	// Chromium's network is in a process of its own. When this program is gone
	// that one writes what it has into the folder, and makes the folder again
	// for it. (CefShutdown would end it before.) So it ends first.
	for (int i = 0; i < 100 && OXTCefLinuxEndProcesses(p_folder); i++)
		usleep(10000);
	
	// The socket by which Chromium knows that the folder is in use is in one
	// more folder for temporary files, and this one has a link to it.
	// (CefShutdown would take that away.)
	char t_path[PATH_MAX];
	ssize_t t_length;
	t_length = readlink((std::string(p_folder) + "/SingletonSocket").c_str(), t_path, sizeof(t_path));
	if (t_length > 0 && t_length < ssize_t(sizeof(t_path)))
	{
		std::string t_socket(t_path, t_length);
		std::string t_socket_folder = t_socket.substr(0, t_socket.rfind('/'));
		unlink(t_socket.c_str());
		unlink((t_socket_folder + "/SingletonCookie").c_str());
		rmdir(t_socket_folder.c_str());
	}
	
	// What is in a folder comes before it, and links are not followed. (Once
	// more where a thread of Chromium's put something into it meanwhile.)
	for (int i = 0; i < 10 && access(p_folder, F_OK) == 0; i++)
		nftw(p_folder, OXTCefLinuxRemoveEntry, 16, FTW_DEPTH | FTW_PHYS);
}

void OXTCefPlatformRemoveOldFolders(const CefString &p_parent, const char *p_prefix)
{
}

////////////////////////////////////////////////////////////////////////////////

bool OXTCefPlatformCreateBrowser(int p_window_id, OXTCefBrowserBase *&r_browser)
{
	OXTCefLinuxBrowser *t_browser;
	t_browser = new (nothrow) OXTCefLinuxBrowser((Window)p_window_id);
	
	if (t_browser == nil)
		return false;
	
	r_browser = t_browser;
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

