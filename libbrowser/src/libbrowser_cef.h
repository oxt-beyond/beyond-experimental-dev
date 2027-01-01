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

#ifndef __LIBBROWSER_CEF_H__
#define __LIBBROWSER_CEF_H__

#include <libbrowser.h>
#include "libbrowser_internal.h"

#include <include/cef_browser.h>
#include <include/cef_client.h>
#include <mutex>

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

// OXT-Beyond: a page, or something on it, needs a name and a password
struct OXTCefAuthRequest
{
	// What asks for them, a server or a proxy, and its name for what they open
	bool is_proxy;
	CefString host;
	int port;
	CefString realm;
	OXTCefAuthScheme scheme;
	
	// What was to be loaded
	CefString url;
	
	// Takes the answer, on any thread and at any time
	CefRefPtr<CefAuthCallback> callback;
};

enum OXTCefScrollbarDirection
{
	kOXTCefScrollbarVertical = 1<<0,
	kOXTCefScrollbarHorizontal = 1<<1,
};

class OXTCefBrowserBase : public OXTBrowserBase
{
public:
	virtual void *GetNativeLayer();
	
	virtual bool GetRect(OXTBrowserRect &r_rect);
	virtual bool SetRect(const OXTBrowserRect &p_rect);
	
	virtual bool GetBoolProperty(OXTBrowserProperty p_property, bool &r_value);
	virtual bool SetBoolProperty(OXTBrowserProperty p_property, bool p_value);
	virtual bool GetStringProperty(OXTBrowserProperty p_property, char *&r_utf8_string);
	virtual bool SetStringProperty(OXTBrowserProperty p_property, const char *p_utf8_string);
	virtual bool GetIntegerProperty(OXTBrowserProperty p_property, int32_t &r_value);
	virtual bool SetIntegerProperty(OXTBrowserProperty p_property, int32_t p_value);

	virtual bool GoBack();
	virtual bool GoForward();
	virtual bool GoToURL(const char *p_url);
	virtual bool LoadHTMLText(const char *p_htmltext, const char *p_base_url);
	virtual bool StopLoading();
	virtual bool Reload();
	virtual bool EvaluateJavaScript(const char *p_script, char *&r_result);
	
	virtual void Destroy();
	
private:
	CefRefPtr<CefBrowser> m_browser;
	CefRefPtr<OXTCefBrowserClient> m_client;
	
	CefString m_user_agent;
	OXTBrowserAutoString m_javascript_handlers;
	
	CefRefPtr<CefListValue> m_js_handler_list;
	// OXT-Beyond: guards the user agent and the handler list. A script sets
	// them on the engine's thread, and a page that loads takes them on CEF's.
	std::mutex m_page_settings_mutex;
	
	bool m_show_context_menu;
	bool m_allow_new_window;
	bool m_send_advanced_messages;
	int m_instance_id;
	
	CefRefPtr<CefListValue> GetJavaScriptHandlerList();
	void SyncJavaScriptHandlers();
	// OXT-Beyond: the handler list through one frame (the frame a navigation
	// committed in, or the main frame whose render process asked for it)
	void SyncJavaScriptHandlers(CefRefPtr<CefFrame> p_frame);
	
	bool GetMessageResult(CefProcessId p_target, CefRefPtr<CefProcessMessage> p_message, CefRefPtr<OXTCefMessageResult> &r_result);
	bool EvalJavaScript(const CefString &p_script, CefRefPtr<OXTCefMessageResult> &r_result);
	
	bool EvalJavaScript(const CefString &p_script, CefString &r_value);
	bool EvalJavaScript(const CefString &p_script, int &r_value);
	
	bool GetMessageResultString(CefProcessId p_target, CefRefPtr<CefProcessMessage> p_message, CefString &r_result);
	
	bool GetOverflowHidden(OXTCefScrollbarDirection);
	void SetOverflowHidden(OXTCefScrollbarDirection, bool p_hidden);
	
public:
	bool GetUserAgent(CefString &r_user_agent);
	
	// CWebBrowserBase Interface
public:
	OXTCefBrowserBase();
	virtual ~OXTCefBrowserBase(void);
	
	bool Initialize();
	void Finalize();
	
	// Browser Properties
	
	virtual bool GetSource(char *&r_source);
	virtual void SetSource(const char *p_source);
	
	virtual bool GetVerticalScrollbarEnabled(void);
	virtual void SetVerticalScrollbarEnabled(bool p_scrollbars);
	
	virtual bool GetHorizontalScrollbarEnabled(void);
	virtual void SetHorizontalScrollbarEnabled(bool p_scrollbars);
	
	virtual bool GetUserAgent(char *&r_user_agent);
	virtual void SetUserAgent(const char *p_user_agent);
	
	virtual bool GetAllowNewWindow(void);
	virtual void SetAllowNewWindow(bool p_allow);
	
	virtual bool GetEnableContextMenu(void);
	virtual void SetEnableContextMenu(bool p_enable);
	
	virtual bool GetURL(char *&r_url);
	virtual bool GetImage(void*& r_data, int& r_length);

	virtual bool GetIsSecure();

	virtual bool GetAllowUserInteraction(void);
	virtual void SetAllowUserInteraction(bool p_allow);

	// Browser Actions
	
	virtual bool SetJavaScriptHandlers(const char *p_handlers);
	virtual bool GetJavaScriptHandlers(char *&r_handlers);
	
	// Platform-specific methods
	
	virtual void PlatformConfigureWindow(CefWindowInfo &r_info) = 0;
	
	virtual bool PlatformGetRect(OXTBrowserRect &r_rect) = 0;
	virtual bool PlatformSetRect(const OXTBrowserRect &p_rect) = 0;
	
	virtual bool PlatformGetNativeLayer(void *&r_layer) = 0;
	
	// OXT-Beyond: asks the user for a name and a password, and gives them to the
	// request's callback once they are typed. Called on a thread of CEF's, so it
	// does not wait for them. False if the platform has no way to ask.
	virtual bool PlatformRequestAuthCredentials(const OXTCefAuthRequest &p_request) = 0;
	// The user goes to another page, which may ask again for what was cancelled
	// on this one. If p_page_left, this one needs none any more; else it is only
	// a frame that gets another page. Called on a thread of CEF's too.
	virtual void PlatformResetAuthRequests(bool p_page_left) = 0;

	virtual bool PlatformGetAllowUserInteraction(bool &r_allow_interaction) = 0;
	virtual bool PlatformSetAllowUserInteraction(bool p_allow_interaction) = 0;

	// Access methods
	
	CefRefPtr<CefBrowser> GetCefBrowser(void);
	
	// Browser event handlers
	virtual void OnCefBrowserCreated(CefRefPtr<CefBrowser> p_browser);
	virtual void OnCefBrowserClosed(CefRefPtr<CefBrowser> p_browser);
	
	friend class OXTCefBrowserClient;
};

class OXTCefBrowserFactory : public OXTBrowserFactory
{
public:
	OXTCefBrowserFactory();
	virtual ~OXTCefBrowserFactory();
	
	bool CreateBrowser(void *p_display, void *p_parent_view, OXTBrowser *&r_browser);
	
	//////////
	
	bool Initialize();
	void Finalize();
};

bool OXTCefBrowserFactoryCreate(OXTBrowserFactoryRef &r_factory);

bool OXTCefPlatformCreateBrowser(void *p_display, void *p_parent_window, OXTCefBrowserBase *&r_browser);

bool OXTCefStringToUtf8String(const CefString &p_cef_string, char *&r_u8_string);
bool OXTCefStringFromUtf8String(const char *p_u8_string, CefString &r_cef_string);

bool OXTCefAuthSchemeFromCefString(const CefString &p_string, OXTCefAuthScheme &r_scheme);

// If these fail there was no memory, or there is a value of a type that no list here has: then
// x_has_unknown_type is true
bool OXTCefListToBrowserList(CefRefPtr<CefListValue> p_list, OXTBrowserListRef &r_list, bool &x_has_unknown_type);
bool OXTCefDictionaryToBrowserDictionary(CefRefPtr<CefDictionaryValue> p_dict, OXTBrowserDictionaryRef &r_dict, bool &x_has_unknown_type);

//////////

#define OXT_CEF_HIDPI_SWITCH "lc-enable-hi-dpi"
bool OXTCefPlatformEnableHiDPI();
bool OXTCefPlatformGetHiDPIEnabled();

#if defined(TARGET_PLATFORM_LINUX)
// OXT-Beyond: [[ HiDPI ]] The scale CEF draws its pages at (the engine's
// logical-to-screen scale; 1 where the desktop does not scale)
double OXTCefPlatformGetDeviceScaleFactor();
#endif

//////////

// OXT-Beyond: a request to the page that it answers with OXT_CEFMSG_RESULT has
// the request's number as its last argument. The answer brings it back, as the
// last of its own (success, value, number): libbrowser_cef_result.h.
#define OXT_CEFMSG_EXECUTE_SCRIPT "cefbrowser_request_execute_script"
#define OXT_CEFMSG_CALL_SCRIPT "cefbrowser_request_call_script"
#define OXT_CEFMSG_GET_SELECTED_TEXT "cefbrowser_request_get_seleted_text"
#define OXT_CEFMSG_GET_TITLE "cefbrowser_request_get_title"
#define OXT_CEFMSG_SET_JS_HANDLER_LIST "cebrowser_request_set_js_handler_list"
// OXT-Beyond: a render process that made a main frame's script context and
// has not been sent the handler list yet asks the browser process for it
// (see OXTCefRenderApp::OnContextCreated)
#define OXT_CEFMSG_GET_JS_HANDLER_LIST "cefbrowser_request_get_js_handler_list"

#define OXT_CEFMSG_JS_HANDLER "cefbrowser_js_handler"

// OXT-Beyond: the render process tells the browser process that the page was
// clicked, so that the browser takes the keyboard (Linux only: see
// OXTCefRenderApp::OnContextCreated)
#define OXT_CEFMSG_TAKE_FOCUS "cefbrowser_take_focus"

#define OXT_CEFMSG_RESULT "cefbrowser_result"

//////////

#if defined (_WIN32)
#define OXT_CEF_USE_MULTITHREADED_MESSAGELOOP 1
#else
#define OXT_CEF_USE_MULTITHREADED_MESSAGELOOP 0
#endif

#endif
