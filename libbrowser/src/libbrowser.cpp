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

#include <core.h>

#include <stdlib.h>
#include <memory.h>

#include <libbrowser.h>
#include "libbrowser_internal.h"

////////////////////////////////////////////////////////////////////////////////
// Browser base implementation

OXTBrowserRefCounted::OXTBrowserRefCounted()
{
	m_ref_count = 1;
}

void OXTBrowserRefCounted::Retain()
{
	m_ref_count++;
}

void OXTBrowserRefCounted::Release()
{
	if (m_ref_count-- > 1)
		return;
	
	Destroy();
}

void OXTBrowserRefCounted::Destroy()
{
	delete this;
}

////////////////////////////////////////////////////////////////////////////////

OXTBrowserBase::OXTBrowserBase(void)
    : m_navigation_request_handler(nil),
	  m_event_handler(nil),
      m_javascript_handler(nil),
      m_progress_handler(nil)
{
}

OXTBrowserBase::~OXTBrowserBase(void)
{
	if (m_navigation_request_handler)
		m_navigation_request_handler->Release();
	
    if (m_event_handler)
        m_event_handler->Release();
    
    if (m_javascript_handler)
        m_javascript_handler->Release();

	if (m_progress_handler)
		m_progress_handler->Release();
}

void OXTBrowserBase::SetNavigationRequestHandler(OXTBrowserNavigationRequestHandler *p_handler)
{
	if (p_handler)
		p_handler->Retain();
	
	if (m_navigation_request_handler)
		m_navigation_request_handler->Release();
	
	m_navigation_request_handler = p_handler;
}

bool OXTBrowserBase::OnNavigationRequest(OXTBrowserNavigationRequest *p_request)
{
	if (m_navigation_request_handler)
		return m_navigation_request_handler->OnNavigationRequest(this, p_request);
	
	return false;
}

void OXTBrowserBase::SetEventHandler(OXTBrowserEventHandler *p_handler)
{
	if (p_handler)
		p_handler->Retain();
	
	if (m_event_handler)
		m_event_handler->Release();
	
	m_event_handler = p_handler;
}

OXTBrowserEventHandler *OXTBrowserBase::GetEventHandler(void)
{
	return m_event_handler;
}

void OXTBrowserBase::OnNavigationBegin(bool p_in_frame, const char *p_url)
{
	if (m_event_handler)
		m_event_handler->OnNavigationBegin(this, p_in_frame, p_url);
}

void OXTBrowserBase::OnNavigationComplete(bool p_in_frame, const char *p_url)
{
	if (m_event_handler)
		m_event_handler->OnNavigationComplete(this, p_in_frame, p_url);
}

void OXTBrowserBase::OnNavigationFailed(bool p_in_frame, const char *p_url, const char *p_error)
{
	if (m_event_handler)
		m_event_handler->OnNavigationFailed(this, p_in_frame, p_url, p_error);
}

void OXTBrowserBase::OnDocumentLoadBegin(bool p_in_frame, const char *p_url)
{
	if (m_event_handler)
		m_event_handler->OnDocumentLoadBegin(this, p_in_frame, p_url);
}

void OXTBrowserBase::OnDocumentLoadComplete(bool p_in_frame, const char *p_url)
{
	if (m_event_handler)
		m_event_handler->OnDocumentLoadComplete(this, p_in_frame, p_url);
}

void OXTBrowserBase::OnDocumentLoadFailed(bool p_in_frame, const char *p_url, const char *p_error)
{
	if (m_event_handler)
		m_event_handler->OnDocumentLoadFailed(this, p_in_frame, p_url, p_error);
}

void OXTBrowserBase::OnNavigationRequestUnhandled(bool p_in_frame, const char *p_url)
{
	if (m_event_handler)
		m_event_handler->OnNavigationRequestUnhandled(this, p_in_frame, p_url);
}

void OXTBrowserBase::SetJavaScriptHandler(OXTBrowserJavaScriptHandler *p_handler)
{
	if (p_handler)
		p_handler->Retain();
	
	if (m_javascript_handler)
		m_javascript_handler->Release();
	
	m_javascript_handler = p_handler;
}

OXTBrowserJavaScriptHandler *OXTBrowserBase::GetJavaScriptHandler(void)
{
	return m_javascript_handler;
}

void OXTBrowserBase::OnJavaScriptCall(const char *p_handler, OXTBrowserListRef p_params)
{
	if (m_javascript_handler)
		m_javascript_handler->OnJavaScriptCall(this, p_handler, p_params);
}

//////////

void OXTBrowserBase::SetProgressHandler(OXTBrowserProgressHandler *p_handler)
{
	if (p_handler != nil)
		p_handler->Retain();

	if (m_progress_handler != nil)
		m_progress_handler->Release();

	m_progress_handler = p_handler;
}

void OXTBrowserBase::OnProgressChanged(const char *p_url, uint32_t p_progress)
{
	if (m_progress_handler != nil)
		m_progress_handler->OnProgressChanged(this, p_url, p_progress);
}

//////////

OXTBrowserBase::OXTBrowserListEntry *OXTBrowserBase::s_browser_list = nil;

bool OXTBrowserBase::BrowserListAdd(OXTBrowser *p_browser)
{
	OXTBrowserListEntry *t_entry;
	if (!OXTBrowserMemoryNew(t_entry))
		return false;
	
	t_entry->browser = p_browser;
	t_entry->next = s_browser_list;
	
	s_browser_list = t_entry;
	
	return true;
}

void OXTBrowserBase::BrowserListRemove(OXTBrowser *p_browser)
{
	OXTBrowserListEntry *t_entry;
	OXTBrowserListEntry *t_previous = nil;

	for (t_entry = s_browser_list; t_entry != nil; t_entry = t_entry->next)
	{
		if (t_entry->browser == p_browser)
			break;
		t_previous = t_entry;
	}
	
	if (t_entry == nil)
		return;

	if (t_entry == s_browser_list)
		s_browser_list = t_entry->next;
	else
		t_previous->next = t_entry->next;
	
	OXTBrowserMemoryDelete(t_entry);
}

bool OXTBrowserBase::BrowserListIterate(OXTBrowserIterateCallback p_callback, void *p_context)
{
	for (OXTBrowserListEntry *t_entry = s_browser_list; t_entry != nil; t_entry = t_entry->next)
	{
		if (!p_callback(t_entry->browser, p_context))
			return false;
	}
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

// Browser navigation request base

OXTBrowserNavigationRequestBase::OXTBrowserNavigationRequestBase(const char *p_url, bool p_frame, OXTBrowserNavigationType p_type)
	: m_url(nil)
{
	// (Who asks for it is told that there is none)
	if (!OXTCStringClone(p_url, m_url))
		OXTBrowserTellNoMemory();
	m_frame = p_frame;
	m_navigation_type = p_type;
}

OXTBrowserNavigationRequestBase::~OXTBrowserNavigationRequestBase()
{
	if (m_url != nil)
		OXTCStringFree(m_url);
}

const char *OXTBrowserNavigationRequestBase::GetURL()
{
	return m_url;
}

bool OXTBrowserNavigationRequestBase::IsFrame()
{
	return m_frame;
}

OXTBrowserNavigationType OXTBrowserNavigationRequestBase::GetNavigationType()
{
	return m_navigation_type;
}

// libbrowser-cef.dll (Windows) has the classes above, which its browsers
// derive from, and none of the library's functions below: it calls the
// engine's (libbrowser_cef_dll.h)
#if !defined(OXTBROWSER_CEF_DLL)

////////////////////////////////////////////////////////////////////////////////

// Init functions

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserLibraryInitialize()
{
	return true;
}

OXT_BROWSER_DLLEXPORT_DEF
void OXTBrowserLibraryFinalize()
{
	// IM-2016-03-10: [[ Bug 17029 ]] Delete any instantiated browser factories.
	if (s_factory_list != nil)
	{
		for (uint32_t i = 0; s_factory_list[i].factory_id != nil; i++)
		{
			if (s_factory_list[i].instance != nil)
			{
				delete s_factory_list[i].instance;
				s_factory_list[i].instance = nil;
			}
		}
	}
}

//////////

// Factory
bool OXTBrowserFactoryEnsureAvailable(OXTBrowserFactoryMap &p_map, OXTBrowserFactoryRef &r_instance)
{
	if (p_map.instance != nil)
	{
		r_instance = p_map.instance;
		return true;
	}
	
	if (p_map.constructor == nil)
		return false;
	
	if (!p_map.constructor(p_map.instance))
		return false;
	
	r_instance = p_map.instance;
	return true;
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserFactoryGet(const char *p_factory, OXTBrowserFactoryRef &r_factory)
{
    if (s_factory_list == nil)
        return false; // no browser factories available;
	
	if (p_factory == nil || OXTCStringIsEmpty(p_factory) || OXTCStringEqualCaseless(p_factory, "default"))
	{
		// OXT-Beyond: OXT_BROWSER_BACKEND names the one browser to use
		// (on Linux "CEF" or "WebKitGTK", in any case), for testing each and
		// for a machine where the first does not do: the default browser is
		// then that one or none. A value that names no browser of this
		// platform changes nothing, so the default stays the first browser
		// that loads, as it always was.
		const char *t_backend = getenv("OXT_BROWSER_BACKEND");
		if (t_backend != nil && !OXTCStringIsEmpty(t_backend))
		{
			for (uint32_t i = 0; s_factory_list[i].factory_id != nil; i++)
				if (OXTCStringEqualCaseless(t_backend, s_factory_list[i].factory_id))
					return OXTBrowserFactoryEnsureAvailable(s_factory_list[i], r_factory);
		}

		// use first available browser factory
		for (uint32_t i = 0; s_factory_list[i].factory_id != nil; i++)
		{
			if (OXTBrowserFactoryEnsureAvailable(s_factory_list[i], r_factory))
				return true;
		}
        
        // no browser factories were available
        return false;
	}
	
	for (uint32_t i = 0; s_factory_list[i].factory_id != nil; i++)
		if (OXTCStringEqualCaseless(p_factory, s_factory_list[i].factory_id))
			return OXTBrowserFactoryEnsureAvailable(s_factory_list[i], r_factory);

	return false;
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserFactoryCreateBrowser(OXTBrowserFactoryRef p_factory, void *p_display, void *p_parent_window, OXTBrowserRef &r_browser)
{
	if (p_factory == nil)
		return false;
	
	OXTBrowser *t_browser;
	if (!p_factory->CreateBrowser(p_display, p_parent_window, t_browser))
		return false;
	
	r_browser = t_browser;
	return true;
}

//////////

OXT_BROWSER_DLLEXPORT_DEF
OXTBrowserNavigationRequestRef OXTBrowserNavigationRequestRetain(OXTBrowserNavigationRequestRef p_request)
{
	if (p_request == nil)
		return nil;
	
	p_request->Retain();
	return p_request;
}

OXT_BROWSER_DLLEXPORT_DEF
void OXTBrowserNavigationRequestRelease(OXTBrowserNavigationRequestRef p_request)
{
	if (p_request == nil)
		return;
	
	p_request->Release();
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserNavigationRequestGetURL(OXTBrowserNavigationRequestRef p_request, char *&r_url)
{
	if (p_request == nil || p_request->GetURL() == nil)
		return false;
	
	return OXTCStringClone(p_request->GetURL(), r_url);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserNavigationRequestGetNavigationType(OXTBrowserNavigationRequestRef p_request, OXTBrowserNavigationType &r_type)
{
	if (p_request == nil)
		return false;
	
	r_type = p_request->GetNavigationType();
	return true;
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserNavigationRequestIsFrame(OXTBrowserNavigationRequestRef p_request, bool &r_frame)
{
	if (p_request == nil)
		return false;
	
	r_frame = p_request->IsFrame();
	return true;
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserNavigationRequestContinue(OXTBrowserNavigationRequestRef p_request)
{
	if (p_request == nil)
		return false;
	
	p_request->Continue();
	return true;
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserNavigationRequestCancel(OXTBrowserNavigationRequestRef p_request)
{
	if (p_request == nil)
		return false;
	
	p_request->Cancel();
	return true;
}

//////////

OXT_BROWSER_DLLEXPORT_DEF
OXTBrowserRef OXTBrowserRetain(OXTBrowserRef p_browser)
{
	if (p_browser == nil)
		return nil;
	
	p_browser->Retain();
	return p_browser;
}

OXT_BROWSER_DLLEXPORT_DEF
void OXTBrowserRelease(OXTBrowserRef p_browser)
{
	if (p_browser == nil)
		return;
	
	p_browser->Release();
}

//////////

OXT_BROWSER_DLLEXPORT_DEF
void *OXTBrowserGetNativeLayer(OXTBrowserRef p_browser)
{
	if (p_browser == nil)
		return nil;
	
	return p_browser->GetNativeLayer();
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserGetRect(OXTBrowserRef p_browser, OXTBrowserRect &r_rect)
{
	if (p_browser == nil)
		return false;
	
	return p_browser->GetRect(r_rect);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserSetRect(OXTBrowserRef p_browser, const OXTBrowserRect &p_rect)
{
	if (p_browser == nil)
		return false;
	
	return p_browser->SetRect(p_rect);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserGetBoolProperty(OXTBrowserRef p_browser, OXTBrowserProperty p_property, bool &r_value)
{
	if (p_browser == nil)
		return false;
	
	return p_browser->GetBoolProperty(p_property, r_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserSetBoolProperty(OXTBrowserRef p_browser, OXTBrowserProperty p_property, bool p_value)
{
	if (p_browser == nil)
		return false;
	
	return p_browser->SetBoolProperty(p_property, p_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserGetStringProperty(OXTBrowserRef p_browser, OXTBrowserProperty p_property, char *&r_value)
{
	if (p_browser == nil)
		return false;
	
	return p_browser->GetStringProperty(p_property, r_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserSetStringProperty(OXTBrowserRef p_browser, OXTBrowserProperty p_property, const char *p_value)
{
	if (p_browser == nil)
		return false;
	
	return p_browser->SetStringProperty(p_property, p_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserGetIntegerProperty(OXTBrowserRef p_browser, OXTBrowserProperty p_property, int32_t &r_value)
{
	if (p_browser == nil)
		return false;
	
	return p_browser->GetIntegerProperty(p_property, r_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserSetIntegerProperty(OXTBrowserRef p_browser, OXTBrowserProperty p_property, int32_t p_value)
{
	if (p_browser == nil)
		return false;
	
	return p_browser->SetIntegerProperty(p_property, p_value);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserGoBack(OXTBrowserRef p_browser)
{
	if (p_browser == nil)
		return false;
	
	return p_browser->GoBack();
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserGoForward(OXTBrowserRef p_browser)
{
	if (p_browser == nil)
		return false;
	
	return p_browser->GoForward();
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserGoToURL(OXTBrowserRef p_browser, const char *p_url)
{
	if (p_browser == nil)
		return false;
	
	return p_browser->GoToURL(p_url);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserLoadHTMLText(OXTBrowserRef p_browser, const char *p_htmltext, const char *p_baseurl)
{
	if (p_browser == nil)
		return false;
	
	return p_browser->LoadHTMLText(p_htmltext, p_baseurl);
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserStopLoading(OXTBrowserRef p_browser)
{
	if (p_browser == nil)
		return false;
	
	return p_browser->StopLoading();
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserReload(OXTBrowserRef p_browser)
{
	if (p_browser == nil)
		return false;
	
	return p_browser->Reload();
}

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserEvaluateJavaScript(OXTBrowserRef p_browser, const char *p_script, char *&r_result)
{
	if (p_browser == nil)
		return false;
	
	return p_browser->EvaluateJavaScript(p_script, r_result);
}

//////////

// Navigation request handler c++ wrapper
class OXTBrowserNavigationRequestHandlerWrapper : public OXTBrowserNavigationRequestHandler
{
public:
	OXTBrowserNavigationRequestHandlerWrapper(OXTBrowserNavigationRequestCallback p_callback, void *p_context)
	{
		m_callback = p_callback;
		m_context = p_context;
	}
	
	bool OnNavigationRequest(OXTBrowser *p_browser, OXTBrowserNavigationRequest *p_request)
	{
		if (m_callback)
			return m_callback(m_context, p_browser, p_request);
		
		return false;
	}

private:
	OXTBrowserNavigationRequestCallback m_callback;
	void *m_context;
};

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserSetNavigationRequestHandler(OXTBrowserRef p_browser, OXTBrowserNavigationRequestCallback p_callback, void *p_context)
{
	if (p_browser == nil)
		return false;
	
	if (p_callback == nil)
	{
		p_browser->SetNavigationRequestHandler(nil);
		return true;
	}
	
	OXTBrowserNavigationRequestHandlerWrapper *t_wrapper;
	t_wrapper = new (nothrow) OXTBrowserNavigationRequestHandlerWrapper(p_callback, p_context);
	
	if (t_wrapper == nil)
		return false;
	
	p_browser->SetNavigationRequestHandler(t_wrapper);
	
    t_wrapper->Release();
	
	return true;
}

//////////

// Event handler c++ wrapper
class OXTBrowserEventHandlerWrapper : public OXTBrowserEventHandler
{
public:
	OXTBrowserEventHandlerWrapper(OXTBrowserNavigationCallback p_callback, void *p_context)
	{
		m_callback = p_callback;
		m_context = p_context;
	}
	
	virtual void OnNavigationBegin(OXTBrowser *p_browser, bool p_in_frame, const char *p_url)
	{
		if (m_callback)
			m_callback(m_context, p_browser, kOXTBrowserNavigationEventTypeNavigate, kOXTBrowserNavigationStateBegin, p_in_frame, p_url, nil);
	}
	
	virtual void OnNavigationComplete(OXTBrowser *p_browser, bool p_in_frame, const char *p_url)
	{
		if (m_callback)
			m_callback(m_context, p_browser, kOXTBrowserNavigationEventTypeNavigate, kOXTBrowserNavigationStateComplete, p_in_frame, p_url, nil);
	}
	
	virtual void OnNavigationFailed(OXTBrowser *p_browser, bool p_in_frame, const char *p_url, const char *p_error)
	{
		if (m_callback)
			m_callback(m_context, p_browser, kOXTBrowserNavigationEventTypeNavigate, kOXTBrowserNavigationStateFailed, p_in_frame, p_url, p_error);
	}
	
	virtual void OnDocumentLoadBegin(OXTBrowser *p_browser, bool p_in_frame, const char *p_url)
	{
		if (m_callback)
			m_callback(m_context, p_browser, kOXTBrowserNavigationEventTypeDocumentLoad, kOXTBrowserNavigationStateBegin, p_in_frame, p_url, nil);
	}
	
	virtual void OnDocumentLoadComplete(OXTBrowser *p_browser, bool p_in_frame, const char *p_url)
	{
		if (m_callback)
			m_callback(m_context, p_browser, kOXTBrowserNavigationEventTypeDocumentLoad, kOXTBrowserNavigationStateComplete, p_in_frame, p_url, nil);
	}
	
	virtual void OnDocumentLoadFailed(OXTBrowser *p_browser, bool p_in_frame, const char *p_url, const char *p_error)
	{
		if (m_callback)
			m_callback(m_context, p_browser, kOXTBrowserNavigationEventTypeDocumentLoad, kOXTBrowserNavigationStateFailed, p_in_frame, p_url, p_error);
	}
	
	virtual void OnNavigationRequestUnhandled(OXTBrowser *p_browser, bool p_in_frame, const char *p_url)
	{
		if (m_callback)
			m_callback(m_context, p_browser, kOXTBrowserNavigationEventTypeNavigate, kOXTBrowserNavigationStateUnhandled, p_in_frame, p_url, nil);
	}
	
private:
	OXTBrowserNavigationCallback m_callback;
	void *m_context;
};

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserSetNavigationHandler(OXTBrowserRef p_browser, OXTBrowserNavigationCallback p_callback, void *p_context)
{
	if (p_browser == nil)
		return false;
	
	if (p_callback == nil)
	{
		p_browser->SetEventHandler(nil);
		return true;
	}
	
	OXTBrowserEventHandlerWrapper *t_wrapper;
	t_wrapper = new (nothrow) OXTBrowserEventHandlerWrapper(p_callback, p_context);
	
	if (t_wrapper == nil)
		return false;
	
	p_browser->SetEventHandler(t_wrapper);
    
    t_wrapper->Release();
    
	return true;
}

//////////

// JavaScript handler c++ wrapper
class OXTBrowserJavaScriptHandlerWrapper : public OXTBrowserJavaScriptHandler
{
public:
	OXTBrowserJavaScriptHandlerWrapper(OXTBrowserJavaScriptCallback p_callback, void *p_context)
	{
		m_callback = p_callback;
		m_context = p_context;
	}
	
	virtual void OnJavaScriptCall(OXTBrowser *p_browser, const char *p_handler, OXTBrowserListRef p_params)
	{
		if (m_callback)
			m_callback(m_context, p_browser, p_handler, p_params);
	}
	
private:
	OXTBrowserJavaScriptCallback m_callback;
	void *m_context;
};

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserSetJavaScriptHandler(OXTBrowserRef p_browser, OXTBrowserJavaScriptCallback p_callback, void *p_context)
{
	if (p_browser == nil)
		return false;
	
	if (p_callback == nil)
	{
		p_browser->SetJavaScriptHandler(nil);
		return true;
	}
	
	OXTBrowserJavaScriptHandlerWrapper *t_wrapper;
	t_wrapper = new (nothrow) OXTBrowserJavaScriptHandlerWrapper(p_callback, p_context);
	
	if (t_wrapper == nil)
		return false;
	
	p_browser->SetJavaScriptHandler(t_wrapper);
    
    t_wrapper->Release();
    
	return true;
}

//////////

class OXTBrowserProgressHandlerWrapper : public OXTBrowserProgressHandler
{
public:
	OXTBrowserProgressHandlerWrapper(OXTBrowserProgressCallback p_callback, void *p_context)
	{
		m_callback = p_callback;
		m_context = p_context;
	}

	virtual void OnProgressChanged(OXTBrowser *p_browser, const char *p_url, uint32_t p_progress)
	{
		if (m_callback)
			m_callback(m_context, p_browser, p_url, p_progress);
	}

private:
	OXTBrowserProgressCallback m_callback;
	void *m_context;
};

OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserSetProgressHandler(OXTBrowserRef p_browser, OXTBrowserProgressCallback p_callback, void *p_context)
{
	if (p_browser == nil)
		return false;

	if (p_callback == nil)
	{
		p_browser->SetProgressHandler(nil);
		return true;
	}

	OXTBrowserProgressHandlerWrapper *t_wrapper;
	t_wrapper = new (nothrow) OXTBrowserProgressHandlerWrapper(p_callback, p_context);

	if (t_wrapper == nil)
		return false;

	p_browser->SetProgressHandler(t_wrapper);

	t_wrapper->Release();

	return true;
}

//////////

static OXTBrowserWaitFunction s_browser_wait_func = nil;

extern "C" OXT_BROWSER_DLLEXPORT_DEF
void OXTBrowserLibrarySetWaitFunction(OXTBrowserWaitFunction p_wait)
{
	s_browser_wait_func = p_wait;
}

static OXTBrowserBreakWaitFunction s_browser_breakwait_func = nil;

extern "C" OXT_BROWSER_DLLEXPORT_DEF
void OXTBrowserLibrarySetBreakWaitFunction(OXTBrowserBreakWaitFunction p_breakwait)
{
	s_browser_breakwait_func = p_breakwait;
}

////////////////////////////////////////////////////////////////////////////////

struct OXTBrowserRunloopAction
{
	OXTBrowserRunloopCallback callback;
	void *context;
	
	uint32_t references;
	bool remove;
	
	OXTBrowserRunloopAction *next;
};

static OXTBrowserRunloopAction *s_runloop_actions = nil;
static uint32_t s_in_runloop_callback = 0;

//////////

void OXTBrowserLibraryRunloopCallback(void *p_context)
{
	s_in_runloop_callback++;
	
	OXTBrowserRunloopAction **t_current_ptr;
	t_current_ptr = &s_runloop_actions;
	
	while (*t_current_ptr != nil)
	{
		OXTBrowserRunloopAction *t_action;
		t_action = *t_current_ptr;
		
		if (t_action->remove)
		{
			// perform deferred delete.
			*t_current_ptr = t_action->next;
			
			OXTBrowserMemoryDelete(t_action);
		}
		else
		{
			t_action->callback(t_action->context);
			t_current_ptr = &t_action->next;
		}
	}
	
	s_in_runloop_callback--;
}

extern "C" OXT_BROWSER_DLLEXPORT_DEF
bool OXTBrowserLibraryGetRunloopCallback(OXTBrowserRunloopCallback &r_callback, void *&r_context)
{
	r_callback = OXTBrowserLibraryRunloopCallback;
	r_context = nil;
	
	return true;
}

//////////

bool OXTBrowserFindRunloopAction(OXTBrowserRunloopCallback p_callback, void *p_context, OXTBrowserRunloopAction *&r_action)
{
	for (OXTBrowserRunloopAction *t_action = s_runloop_actions; t_action != nil; t_action = t_action->next)
		if (t_action->callback == p_callback && t_action->context == p_context && !t_action->remove)
		{
			r_action = t_action;
			return true;
		}
	
	return false;
}

bool OXTBrowserAddRunloopAction(OXTBrowserRunloopCallback p_callback, void *p_context)
{
	OXTBrowserRunloopAction *t_action = nil;
	if (OXTBrowserFindRunloopAction(p_callback, p_context, t_action))
	{
		t_action->references++;
		return true;
	}
	
	if (!OXTBrowserMemoryNew(t_action))
		return false;
	
	t_action->callback = p_callback;
	t_action->context = p_context;
	t_action->references = 1;
	t_action->remove = false;
	
	t_action->next = s_runloop_actions;
	s_runloop_actions = t_action;
	
	return true;
}

void OXTBrowserRemoveRunloopAction(OXTBrowserRunloopCallback p_callback, void *p_context)
{
	OXTBrowserRunloopAction *t_action = nil;
	if (!OXTBrowserFindRunloopAction(p_callback, p_context, t_action))
		return;
	
	if (t_action->remove)
		return;
	
	if (t_action->references-- > 1)
		return;
	
	// defer delete if called from within the browser runloop callback
	if (s_in_runloop_callback)
	{
		t_action->remove = true;
		return;
	}
	
	if (t_action == s_runloop_actions)
		s_runloop_actions = t_action->next;
	else
	{
		for (OXTBrowserRunloopAction *t_prev = s_runloop_actions; t_prev != nil; t_prev = t_prev->next)
		{
			if (t_prev->next == t_action)
			{
				t_prev->next = t_action->next;
				break;
			}
		}
	}
	
	OXTBrowserMemoryDelete(t_action);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTBrowserRunloopWait()
{
	if (s_browser_wait_func)
		return s_browser_wait_func();
	
	return true;
}

void OXTBrowserRunloopBreakWait()
{
	if (s_browser_breakwait_func)
		s_browser_breakwait_func();
}

////////////////////////////////////////////////////////////////////////////////

// The engine's (engine/src/nomemory.cpp)
extern void OXTNoMemoryTellScriptFromThread(void);

void OXTBrowserTellNoMemory(void)
{
	OXTNoMemoryTellScriptFromThread();
}

////////////////////////////////////////////////////////////////////////////////

#endif // !OXTBROWSER_CEF_DLL
