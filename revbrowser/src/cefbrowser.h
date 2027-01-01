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

#ifndef __OXTCEF_BROWSER_H__
#define __OXTCEF_BROWSER_H__

#include "revbrowser.h"

#include <include/cef_browser.h>
#include <include/cef_client.h>

class OXTCefBrowserClient;
class OXTCefMessageResult;

enum OXTCefAuthScheme
{
	kOXTCefAuthBasic = 0,
	kOXTCefAuthDigest,
	kOXTCefAuthNTLM,
	kOXTCefAuthNegotiate,
	kOXTCefAuthSPDYProxy,
};

class OXTCefBrowserBase : public CWebBrowserBase
{
private:
	CefRefPtr<CefBrowser> m_browser;

	CefRefPtr<OXTCefBrowserClient> m_client;

	CefString m_user_agent;

	bool m_show_context_menu;
	bool m_allow_new_window;
	bool m_send_advanced_messages;
	int m_instance_id;
	bool m_is_closed = false;

	void SetJavaScriptHandlerEnabled(const char *p_handler, bool p_enabled);

	// OXT-Beyond: these wait for the page, and other handlers run meanwhile. They
	// end without an answer when the page goes away or the browser is closed
	bool GetMessageResult(CefProcessId p_target, CefRefPtr<CefProcessMessage> p_message, CefRefPtr<OXTCefMessageResult> &r_result);
	bool GetMessageResultString(CefProcessId p_target, CefRefPtr<CefProcessMessage> p_message, CefString &r_result);

	bool EvalJavaScript(const CefString &p_script, CefRefPtr<OXTCefMessageResult> &r_result);
	bool EvalJavaScript(const CefString &p_script, CefString &r_value);
	bool EvalJavaScript(const CefString &p_script, int &r_value);


public:
	bool GetUserAgent(CefString &r_user_agent);

// CWebBrowserBase Interface
public:
	OXTCefBrowserBase();
	virtual ~OXTCefBrowserBase(void);

	void Close(void) override;

	bool Initialize();

	// Browser Properties

	bool GetVisible(void);
	void SetVisible(bool p_visible);

	char *GetBrowser(void);
	void SetBrowser(const char *p_type);

	bool GetMessages(void);
	void SetMessages(bool p_value);

	char *GetSelectedText(void);
	void SetSelectedText(const char *p_text);

	virtual bool GetOffline(void);
	virtual void SetOffline(bool p_value);

	virtual bool GetContextMenu(void);
	virtual void SetContextMenu(bool p_menu);

	virtual bool GetNewWindow(void);
	virtual void SetNewWindow(bool p_new_window);

	virtual char *GetSource(void);
	virtual void SetSource(const char *p_source);

	virtual bool GetScale(void);
	virtual void SetScale(bool p_scale);

	virtual bool GetBorder(void);
	virtual void SetBorder(bool p_border);

	bool GetOverflowHidden(void);
	void SetOverflowHidden(bool p_hidden);
	
	virtual bool GetScrollbars(void);
	virtual void SetScrollbars(bool p_scrollbars);

	virtual void GetRect(int& r_left, int& r_top, int& r_right, int& r_bottom);
	virtual void SetRect(int p_left, int p_top, int p_right, int p_bottom);

	virtual int GetInst(void);
	virtual void SetInst(int p_id);

	virtual int GetVScroll(void);
	virtual void SetVScroll(int p_vscroll_pixels);

	virtual int GetHScroll(void);
	virtual void SetHScroll(int p_hscroll_pixels);

	virtual uintptr_t GetWindowId(void);
	virtual void SetWindowId(uintptr_t p_new_id);

	virtual char *GetUserAgent(void);
	virtual void SetUserAgent(const char *p_user_agent);

	virtual bool GetBusy(void);
	virtual char *GetURL(void);
	virtual char *GetTitle(void);
	virtual bool GetImage(void*& r_data, int& r_length);
	virtual int GetFormattedHeight(void);
	virtual int GetFormattedWidth(void);
	virtual void GetFormattedRect(int& r_left, int& r_top, int& r_right, int& r_bottom);

	// Browser Actions

	virtual char *ExecuteScript(const char *p_javascript_string);
	virtual char *CallScript(const char *p_function_name, char **p_arguments, unsigned int p_argument_count);
	virtual bool FindString(const char *p_string, bool p_search_up);
	virtual void GoURL(const char *p_url, const char *target_frame = NULL);
	virtual void GoBack(void);
	virtual void GoForward(void);
	virtual void Focus(void);
	virtual void Unfocus(void);
	virtual void Refresh(void);
	virtual void Stop(void);
	virtual void Print(void);
	virtual void Redraw(void);
	virtual void MakeTextBigger(void);
	virtual void MakeTextSmaller(void);

	virtual void AddJavaScriptHandler(const char *p_handler);
	virtual void RemoveJavaScriptHandler(const char *p_handler);

	// Platform-specific methods

	virtual void PlatformConfigureWindow(CefWindowInfo &r_info) = 0;

	virtual bool PlatformGetVisible(bool &r_visible) = 0;
	virtual bool PlatformSetVisible(bool p_visible) = 0;

	virtual bool PlatformGetRect(int32_t &t_left, int32_t &t_top, int32_t &t_right, int32_t &t_bottom) = 0;
	virtual bool PlatformSetRect(int32_t t_left, int32_t t_top, int32_t t_right, int32_t t_bottom) = 0;

	virtual bool PlatformGetWindowID(uintptr_t &r_id) = 0;
	
	virtual bool PlatformGetAuthCredentials(bool p_is_proxy, const CefString &p_url, const CefString &p_realm, OXTCefAuthScheme p_auth_scheme, CefString &r_user, CefString &r_password) = 0;

	// Access methods

	CefRefPtr<CefBrowser> GetCefBrowser(void);

	// Browser event handlers
	virtual void OnCefBrowserCreated(CefRefPtr<CefBrowser> p_browser);
	virtual void OnCefBrowserClosed(CefRefPtr<CefBrowser> p_browser);
};

bool OXTCefPlatformCreateBrowser(int p_window_id, OXTCefBrowserBase *&r_browser);
void OXTCefPlatformCloseBrowserWindow(CefRefPtr<CefBrowser> p_browser);

// OXT-Beyond: Chromium's folder (cefbrowser.cpp, kCefFolderPrefix), which has
// to go although Chromium is still there as the program quits (the CEF library
// is not shut down, see OXTCefBrowserFinalise). Linux takes away a folder whose
// files are open, at once. Windows does not: a program takes away what those
// before it left.
void OXTCefPlatformRemoveFolder(const char *p_folder);
void OXTCefPlatformRemoveOldFolders(const CefString &p_parent, const char *p_prefix);

bool OXTCefStringToUtf8String(const CefString &p_cef_string, char *&r_u8_string);
bool OXTCefStringFromUtf8String(const char *p_u8_string, CefString &r_cef_string);
bool OXTCefStringToUInt(const CefString &p_string, uint32_t &r_int);

bool OXTCefAuthSchemeFromCefString(const CefString &p_string, OXTCefAuthScheme &r_scheme);

#endif /* __CEF_BROWSER_H__ */
