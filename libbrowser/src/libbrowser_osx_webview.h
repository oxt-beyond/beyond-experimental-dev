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

#ifndef __LIBBROWSER_OSX_WEBVIEW_H__
#define __LIBBROWSER_OSX_WEBVIEW_H__

#include "libbrowser_internal.h"

@class OXTWebView;
@class OXTWebViewFrameLoadDelegate;
@class OXTWebViewPolicyDelegate;
@class OXTWebUIDelegate;
@class OXTWebViewProgressDelegate;

class OXTWebViewBrowser : public OXTBrowserBase
{
public:
	OXTWebViewBrowser();
	virtual ~OXTWebViewBrowser();
	
	bool Init(void);
	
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
	
	void SyncJavaScriptHandlers();

protected:
	bool GetUrl(char *& r_url);
	
	bool GetHTMLText(char *&r_htmltext);
	bool SetHTMLText(const char *p_htmltext);
	
	//bool GetVerticalScrollbarEnabled(bool& r_value);
	//bool SetVerticalScrollbarEnabled(bool p_value);
	//bool GetHorizontalScrollbarEnabled(bool& r_value);
	//bool SetHorizontalScrollbarEnabled(bool p_value);
	
	bool GetUserAgent(char*& r_user_agent);
	bool SetUserAgent(const char *p_user_agent);
	
	bool GetJavaScriptHandlers(char *&r_handlers);
	bool SetJavaScriptHandlers(const char *p_handlers);

	bool GetIsSecure(bool& r_value);

	bool GetAllowUserInteraction(bool& r_value);
	bool SetAllowUserInteraction(bool p_value);

	// Browser-specific actions
	bool ExecExecute(const char * p_script, char *&r_result);
	
	//UIScrollView *GetScrollView(void);
	
private:
	bool GetView(WebView *&r_view);
	
	void SyncJavaScriptHandlers(NSArray *p_handlers);

	bool FrameIsSecure(WebFrame *p_frame);
	
	OXTWebView *m_view;
	OXTWebViewFrameLoadDelegate *m_delegate;
	OXTWebViewPolicyDelegate *m_policy_delegate;
	OXTWebUIDelegate *m_ui_delegate;
	OXTWebViewProgressDelegate *m_progress_delegate;

	OXTBrowserAutoString m_js_handlers;
	NSArray *m_js_handler_list;
};

//////////

bool OXTWebViewBrowserFactoryCreate(OXTBrowserFactoryRef &r_factory);

#endif // __LIBBROWSER_OSX_WEBVIEW_H__
