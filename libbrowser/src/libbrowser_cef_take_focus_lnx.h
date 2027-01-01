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

#ifndef __OXT_LIBBROWSER_CEF_TAKE_FOCUS_LNX_H__
#define __OXT_LIBBROWSER_CEF_TAKE_FOCUS_LNX_H__

// OXT-Beyond: A click into a page gives its browser the keyboard, in the
// browser widget (libbrowser_cefprocess.cpp) and revBrowser
// (revbrowser/src/cefprocess.cpp).
//
// On Linux the browser's window took the X input focus when it was clicked
// only under some window managers (xfwm4), so under openbox, Mutter (GNOME, X11
// or Xwayland) and others the keys stayed with the stack, and nothing could be
// typed into a page (the Dictionary's search field). A click into a page, in
// each of its frames, now asks the browser process to give the browser the
// focus (OXT_CEFMSG_TAKE_FOCUS). The listener is added to the window before any
// script of the page runs, in the capture phase, so a page cannot stop it; it
// does nothing to the event itself. Only a click: a page that focuses one of
// its fields as it loads does not take the keyboard for that (for the browser
// widget, OnSetFocus in libbrowser_cef.cpp keeps it from the browser then).
//
// (Included by the files of the browser's processes that run pages, below
// their OXTCefSendProcessMessageFromScript.)

#include <include/cef_v8.h>

// The page's mousedown listener
class OXTCefTakeFocusHandler : public CefV8Handler
{
public:
	virtual bool Execute(const CefString &p_name, CefRefPtr<CefV8Value> p_object, const CefV8ValueList &p_args, CefRefPtr<CefV8Value> &r_retval, CefString &r_exception) override
	{
		CefRefPtr<CefV8Context> t_context;
		t_context = CefV8Context::GetCurrentContext();
		
		if (t_context != nullptr)
		{
			CefRefPtr<CefProcessMessage> t_message;
			t_message = CefProcessMessage::Create(OXT_CEFMSG_TAKE_FOCUS);
			// (it can't be sent where the browser is closed)
			if (t_message != nullptr)
				OXTCefSendProcessMessageFromScript(t_context, PID_BROWSER, t_message);
		}
		
		r_retval = CefV8Value::CreateUndefined();
		return true;
	}
	
	IMPLEMENT_REFCOUNTING(OXTCefTakeFocusHandler);
};

// To be called in CefRenderProcessHandler::OnContextCreated
static inline void OXTCefAddTakeFocusListener(CefRefPtr<CefV8Context> p_context)
{
	CefRefPtr<CefV8Value> t_window;
	t_window = p_context->GetGlobal();
	if (t_window == nullptr)
		return;
	
	CefRefPtr<CefV8Value> t_add_listener;
	t_add_listener = t_window->GetValue("addEventListener");
	if (t_add_listener == nullptr || !t_add_listener->IsFunction())
		return;
	
	CefRefPtr<CefV8Handler> t_handler;
	t_handler = new (std::nothrow) OXTCefTakeFocusHandler();
	if (t_handler == nullptr)
		return;
	
	CefRefPtr<CefV8Value> t_listener;
	t_listener = CefV8Value::CreateFunction("oxtTakeFocus", t_handler);
	if (t_listener == nullptr)
		return;
	
	CefV8ValueList t_args;
	t_args.push_back(CefV8Value::CreateString("mousedown"));
	t_args.push_back(t_listener);
	t_args.push_back(CefV8Value::CreateBool(true));
	
	// (the page's own addEventListener, if it has one, may do anything)
	t_add_listener->ExecuteFunction(t_window, t_args);
}

#endif
