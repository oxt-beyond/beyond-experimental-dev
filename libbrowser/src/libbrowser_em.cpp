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

/* The web engine's browser: an <iframe> of the page (engine/src/em-browser.js),
 * which the browser widget places over the stack's canvas as its native
 * layer, as the player places its <video> (engine/src/em-player.cpp).
 *
 * The frame shows what a page can frame: the pages of the stack's own site,
 * the widget's htmlText, files of the engine's file system, and the pages of
 * other sites that let other sites frame them (many do not). A page of the
 * stack's site is the stack's to script, as every page is on the desktop:
 * the engine reads its URL and HTML text, runs JavaScript in it (do ... in
 * widget), and gives it the liveCode object of the javascriptHandlers. A
 * page of another site is the browser's alone: the engine knows only the
 * URL it gave the frame, and the page reaches the javascriptHandlers through
 * postMessage (see em-browser.js).
 */

#include <core.h>

#include "libbrowser_internal.h"

#include <stdlib.h>

#include <memory>

////////////////////////////////////////////////////////////////////////////////

// The engine's (engine/src/em-javascript.cpp and libfoundation): the frame
// as the value that the engine's native layers take, and its release
extern "C" void *OXTEmscriptenJSObjectFromID(uintptr_t p_id);
extern "C" void OXTValueRelease(void *p_value);

// em-browser.js. The strings these return are the caller's, allocated with
// malloc, or nil.
extern "C" uintptr_t OXTEmscriptenBrowserCreate(uint32_t p_id);
extern "C" void OXTEmscriptenBrowserDestroy(uint32_t p_id);
extern "C" bool OXTEmscriptenBrowserGoToURL(uint32_t p_id, const char *p_url);
extern "C" bool OXTEmscriptenBrowserLoadHTMLText(uint32_t p_id, const char *p_html);
extern "C" void OXTEmscriptenBrowserGoBack(uint32_t p_id);
extern "C" void OXTEmscriptenBrowserGoForward(uint32_t p_id);
extern "C" void OXTEmscriptenBrowserReload(uint32_t p_id);
extern "C" void OXTEmscriptenBrowserStop(uint32_t p_id);
extern "C" char *OXTEmscriptenBrowserEvaluate(uint32_t p_id, const char *p_script);
extern "C" bool OXTEmscriptenBrowserGetBoolean(uint32_t p_id, uint32_t p_property);
extern "C" void OXTEmscriptenBrowserSetBoolean(uint32_t p_id, uint32_t p_property, bool p_value);
extern "C" char *OXTEmscriptenBrowserGetString(uint32_t p_id, uint32_t p_property);
extern "C" void OXTEmscriptenBrowserSetString(uint32_t p_id, uint32_t p_property, const char *p_value);

// The properties that em-browser.js keeps (LiveCodeBrowser.kVScrollbar, ...)
enum OXTEmscriptenBrowserProperty
{
	kOXTEmscriptenBrowserPropertyNone = 0,
	kOXTEmscriptenBrowserPropertyVScrollbar = 1,
	kOXTEmscriptenBrowserPropertyHScrollbar = 2,
	kOXTEmscriptenBrowserPropertyAllowUserInteraction = 3,
	kOXTEmscriptenBrowserPropertyIsSecure = 4,
	kOXTEmscriptenBrowserPropertyURL = 5,
	kOXTEmscriptenBrowserPropertyHTMLText = 6,
	kOXTEmscriptenBrowserPropertyUserAgent = 7,
	kOXTEmscriptenBrowserPropertyJavaScriptHandlers = 8,
	kOXTEmscriptenBrowserPropertyCanGoBack = 9,
	kOXTEmscriptenBrowserPropertyCanGoForward = 10,
};

// The events that em-browser.js tells the engine of
// (LiveCodeBrowser.kNavigateBegin, ...)
enum OXTEmscriptenBrowserEvent
{
	kOXTEmscriptenBrowserEventNavigateBegin = 1,
	kOXTEmscriptenBrowserEventNavigateComplete = 2,
	kOXTEmscriptenBrowserEventNavigateFailed = 3,
	kOXTEmscriptenBrowserEventDocumentLoadBegin = 4,
	kOXTEmscriptenBrowserEventDocumentLoadComplete = 5,
	kOXTEmscriptenBrowserEventDocumentLoadFailed = 6,
	kOXTEmscriptenBrowserEventUnhandled = 7,
	kOXTEmscriptenBrowserEventProgress = 8,
};

static uint32_t OXTEmscriptenBrowserPropertyFor(OXTBrowserProperty p_property)
{
	switch (p_property)
	{
		case kOXTBrowserVerticalScrollbarEnabled:
			return kOXTEmscriptenBrowserPropertyVScrollbar;
		case kOXTBrowserHorizontalScrollbarEnabled:
			return kOXTEmscriptenBrowserPropertyHScrollbar;
		case kOXTBrowserAllowUserInteraction:
			return kOXTEmscriptenBrowserPropertyAllowUserInteraction;
		case kOXTBrowserIsSecure:
			return kOXTEmscriptenBrowserPropertyIsSecure;
		case kOXTBrowserURL:
			return kOXTEmscriptenBrowserPropertyURL;
		case kOXTBrowserHTMLText:
			return kOXTEmscriptenBrowserPropertyHTMLText;
		case kOXTBrowserUserAgent:
			return kOXTEmscriptenBrowserPropertyUserAgent;
		case kOXTBrowserJavaScriptHandlers:
			return kOXTEmscriptenBrowserPropertyJavaScriptHandlers;
		case kOXTBrowserCanGoBack:
			return kOXTEmscriptenBrowserPropertyCanGoBack;
		case kOXTBrowserCanGoForward:
			return kOXTEmscriptenBrowserPropertyCanGoForward;
		default:
			// The other platforms' own (data detectors, the iOS
			// properties, new windows and the context menu): the frame
			// has none of them
			return kOXTEmscriptenBrowserPropertyNone;
	}
}

////////////////////////////////////////////////////////////////////////////////

class OXTEmscriptenBrowser : public OXTBrowserBase
{
public:
	OXTEmscriptenBrowser() : m_id(++s_last_id)
	{
		OXTBrowserBase::BrowserListAdd(this);
	}

	~OXTEmscriptenBrowser()
	{
		OXTBrowserBase::BrowserListRemove(this);

		OXTEmscriptenBrowserDestroy(m_id);
	}

	bool Init()
	{
		uintptr_t t_element_id;
		t_element_id = OXTEmscriptenBrowserCreate(m_id);
		if (t_element_id == 0)
			return false;

		m_element.reset(OXTEmscriptenJSObjectFromID(t_element_id));
		return m_element != nil;
	}

	uint32_t GetId()
	{
		return m_id;
	}

	virtual void *GetNativeLayer()
	{
		return m_element.get();
	}

	// The native layer places the frame
	virtual bool GetRect(OXTBrowserRect &r_rect)
	{
		return false;
	}

	virtual bool SetRect(const OXTBrowserRect &p_rect)
	{
		return false;
	}

	virtual bool GetBoolProperty(OXTBrowserProperty p_property, bool &r_value)
	{
		uint32_t t_property;
		t_property = OXTEmscriptenBrowserPropertyFor(p_property);

		r_value = t_property != kOXTEmscriptenBrowserPropertyNone &&
			OXTEmscriptenBrowserGetBoolean(m_id, t_property);
		return true;
	}

	virtual bool SetBoolProperty(OXTBrowserProperty p_property, bool p_value)
	{
		uint32_t t_property;
		t_property = OXTEmscriptenBrowserPropertyFor(p_property);

		if (t_property != kOXTEmscriptenBrowserPropertyNone)
			OXTEmscriptenBrowserSetBoolean(m_id, t_property, p_value);
		return true;
	}

	virtual bool GetStringProperty(OXTBrowserProperty p_property, char *&r_utf8_string)
	{
		uint32_t t_property;
		t_property = OXTEmscriptenBrowserPropertyFor(p_property);

		char *t_value;
		t_value = nil;
		if (t_property != kOXTEmscriptenBrowserPropertyNone)
			t_value = OXTEmscriptenBrowserGetString(m_id, t_property);

		if (t_value == nil)
			return OXTCStringClone("", r_utf8_string);

		r_utf8_string = t_value;
		return true;
	}

	virtual bool SetStringProperty(OXTBrowserProperty p_property, const char *p_utf8_string)
	{
		if (p_property == kOXTBrowserHTMLText)
			return LoadHTMLText(p_utf8_string, nil);

		uint32_t t_property;
		t_property = OXTEmscriptenBrowserPropertyFor(p_property);

		if (t_property != kOXTEmscriptenBrowserPropertyNone)
			OXTEmscriptenBrowserSetString(m_id, t_property, p_utf8_string != nil ? p_utf8_string : "");
		return true;
	}

	virtual bool GetIntegerProperty(OXTBrowserProperty p_property, int32_t &r_value)
	{
		r_value = 0;
		return true;
	}

	virtual bool SetIntegerProperty(OXTBrowserProperty p_property, int32_t p_value)
	{
		return true;
	}

	virtual bool GoBack()
	{
		OXTEmscriptenBrowserGoBack(m_id);
		return true;
	}

	virtual bool GoForward()
	{
		OXTEmscriptenBrowserGoForward(m_id);
		return true;
	}

	virtual bool GoToURL(const char *p_url)
	{
		return OXTEmscriptenBrowserGoToURL(m_id, p_url != nil ? p_url : "");
	}

	// The page's base URL is the stack's page: the text's relative URLs
	// are of the stack's site
	virtual bool LoadHTMLText(const char *p_htmltext, const char *p_base_url)
	{
		return OXTEmscriptenBrowserLoadHTMLText(m_id, p_htmltext != nil ? p_htmltext : "");
	}

	virtual bool StopLoading()
	{
		OXTEmscriptenBrowserStop(m_id);
		return true;
	}

	virtual bool Reload()
	{
		OXTEmscriptenBrowserReload(m_id);
		return true;
	}

	// Fails for a page of another site, which the engine cannot script
	virtual bool EvaluateJavaScript(const char *p_script, char *&r_result)
	{
		char *t_result;
		t_result = OXTEmscriptenBrowserEvaluate(m_id, p_script != nil ? p_script : "");
		if (t_result == nil)
			return false;

		r_result = t_result;
		return true;
	}

private:
	static uint32_t s_last_id;

	uint32_t m_id;
	// libfoundation's value for the page's element
	struct ReleaseElement
	{
		void operator () (void *p_element) const { OXTValueRelease(p_element); }
	};
	std::unique_ptr<void, ReleaseElement> m_element;
};

uint32_t OXTEmscriptenBrowser::s_last_id = 0;

////////////////////////////////////////////////////////////////////////////////

struct OXTEmscriptenBrowserFindContext
{
	uint32_t id;
	OXTEmscriptenBrowser *browser;
};

static bool OXTEmscriptenBrowserFindCallback(OXTBrowser *p_browser, void *p_context)
{
	OXTEmscriptenBrowserFindContext *t_context;
	t_context = static_cast<OXTEmscriptenBrowserFindContext *>(p_context);

	OXTEmscriptenBrowser *t_browser;
	t_browser = static_cast<OXTEmscriptenBrowser *>(p_browser);
	if (t_browser->GetId() != t_context->id)
		return true;

	t_context->browser = t_browser;
	return false;
}

// The browser with <p_id>, if it has not been released
static OXTEmscriptenBrowser *OXTEmscriptenBrowserFind(uint32_t p_id)
{
	OXTEmscriptenBrowserFindContext t_context;
	t_context.id = p_id;
	t_context.browser = nil;
	OXTBrowserBase::BrowserListIterate(OXTEmscriptenBrowserFindCallback, &t_context);
	return t_context.browser;
}

// em-browser.js tells the engine of what the frame does: the widget sends
// its messages (browserNavigateBegin, ...). The frame's page is its main
// frame's.
extern "C" OXT_BROWSER_DLLEXPORT_DEF
void OXTEmscriptenBrowserHandleEvent(uint32_t p_id, uint32_t p_event, const char *p_url, const char *p_error, uint32_t p_progress)
{
	OXTEmscriptenBrowser *t_browser;
	t_browser = OXTEmscriptenBrowserFind(p_id);
	if (t_browser == nil)
		return;

	if (p_url == nil)
		p_url = "";
	if (p_error == nil)
		p_error = "";

	// The widget may release the browser in its handlers
	t_browser->Retain();
	switch (p_event)
	{
		case kOXTEmscriptenBrowserEventNavigateBegin:
			t_browser->OnNavigationBegin(false, p_url);
			break;
		case kOXTEmscriptenBrowserEventNavigateComplete:
			t_browser->OnNavigationComplete(false, p_url);
			break;
		case kOXTEmscriptenBrowserEventNavigateFailed:
			t_browser->OnNavigationFailed(false, p_url, p_error);
			break;
		case kOXTEmscriptenBrowserEventDocumentLoadBegin:
			t_browser->OnDocumentLoadBegin(false, p_url);
			break;
		case kOXTEmscriptenBrowserEventDocumentLoadComplete:
			t_browser->OnDocumentLoadComplete(false, p_url);
			break;
		case kOXTEmscriptenBrowserEventDocumentLoadFailed:
			t_browser->OnDocumentLoadFailed(false, p_url, p_error);
			break;
		case kOXTEmscriptenBrowserEventUnhandled:
			t_browser->OnNavigationRequestUnhandled(false, p_url);
			break;
		case kOXTEmscriptenBrowserEventProgress:
			t_browser->OnProgressChanged(p_url, p_progress);
			break;
		default:
			break;
	}
	t_browser->Release();
}

// The page called one of the javascriptHandlers, with <p_params>
extern "C" OXT_BROWSER_DLLEXPORT_DEF
void OXTEmscriptenBrowserHandleJavaScriptCall(uint32_t p_id, const char *p_handler, OXTBrowserListRef p_params)
{
	OXTEmscriptenBrowser *t_browser;
	t_browser = OXTEmscriptenBrowserFind(p_id);
	if (t_browser == nil || p_handler == nil || p_params == nil)
		return;

	t_browser->Retain();
	t_browser->OnJavaScriptCall(p_handler, p_params);
	t_browser->Release();
}

// The parameters of a call, as em-browser.js makes them: a list of values,
// each a boolean, an integer, a number, a string, a list or a dictionary
// (OXTBrowserValueType), as the desktop's browsers convert JavaScript's
// values. A list or dictionary given to another is retained by it.

extern "C" OXT_BROWSER_DLLEXPORT_DEF
OXTBrowserListRef OXTEmscriptenBrowserListCreate(void)
{
	OXTBrowserListRef t_list;
	if (!OXTBrowserOrTellNoMemory(OXTBrowserListCreate(t_list)))
		return nil;
	return t_list;
}

extern "C" OXT_BROWSER_DLLEXPORT_DEF
OXTBrowserDictionaryRef OXTEmscriptenBrowserDictionaryCreate(void)
{
	OXTBrowserDictionaryRef t_dict;
	if (!OXTBrowserOrTellNoMemory(OXTBrowserDictionaryCreate(t_dict)))
		return nil;
	return t_dict;
}

extern "C" OXT_BROWSER_DLLEXPORT_DEF
void OXTEmscriptenBrowserValueRelease(uint32_t p_type, void *p_value)
{
	if (p_value == nil)
		return;
	if (p_type == kOXTBrowserValueTypeList)
		OXTBrowserListRelease(static_cast<OXTBrowserListRef>(p_value));
	else if (p_type == kOXTBrowserValueTypeDictionary)
		OXTBrowserDictionaryRelease(static_cast<OXTBrowserDictionaryRef>(p_value));
}

extern "C" OXT_BROWSER_DLLEXPORT_DEF
bool OXTEmscriptenBrowserListAppend(OXTBrowserListRef p_list, uint32_t p_type, double p_number, const char *p_string, void *p_value)
{
	switch (p_type)
	{
		case kOXTBrowserValueTypeBoolean:
			return OXTBrowserOrTellNoMemory(OXTBrowserListAppendBoolean(p_list, p_number != 0));
		case kOXTBrowserValueTypeInteger:
			return OXTBrowserOrTellNoMemory(OXTBrowserListAppendInteger(p_list, int32_t(p_number)));
		case kOXTBrowserValueTypeDouble:
			return OXTBrowserOrTellNoMemory(OXTBrowserListAppendDouble(p_list, p_number));
		case kOXTBrowserValueTypeUTF8String:
			return OXTBrowserOrTellNoMemory(OXTBrowserListAppendUTF8String(p_list, p_string != nil ? p_string : ""));
		case kOXTBrowserValueTypeList:
			return OXTBrowserOrTellNoMemory(OXTBrowserListAppendList(p_list, static_cast<OXTBrowserListRef>(p_value)));
		case kOXTBrowserValueTypeDictionary:
			return OXTBrowserOrTellNoMemory(OXTBrowserListAppendDictionary(p_list, static_cast<OXTBrowserDictionaryRef>(p_value)));
		default:
			return false;
	}
}

extern "C" OXT_BROWSER_DLLEXPORT_DEF
bool OXTEmscriptenBrowserDictionarySet(OXTBrowserDictionaryRef p_dict, const char *p_key, uint32_t p_type, double p_number, const char *p_string, void *p_value)
{
	if (p_key == nil)
		return false;

	switch (p_type)
	{
		case kOXTBrowserValueTypeBoolean:
			return OXTBrowserOrTellNoMemory(OXTBrowserDictionarySetBoolean(p_dict, p_key, p_number != 0));
		case kOXTBrowserValueTypeInteger:
			return OXTBrowserOrTellNoMemory(OXTBrowserDictionarySetInteger(p_dict, p_key, int32_t(p_number)));
		case kOXTBrowserValueTypeDouble:
			return OXTBrowserOrTellNoMemory(OXTBrowserDictionarySetDouble(p_dict, p_key, p_number));
		case kOXTBrowserValueTypeUTF8String:
			return OXTBrowserOrTellNoMemory(OXTBrowserDictionarySetUTF8String(p_dict, p_key, p_string != nil ? p_string : ""));
		case kOXTBrowserValueTypeList:
			return OXTBrowserOrTellNoMemory(OXTBrowserDictionarySetList(p_dict, p_key, static_cast<OXTBrowserListRef>(p_value)));
		case kOXTBrowserValueTypeDictionary:
			return OXTBrowserOrTellNoMemory(OXTBrowserDictionarySetDictionary(p_dict, p_key, static_cast<OXTBrowserDictionaryRef>(p_value)));
		default:
			return false;
	}
}

////////////////////////////////////////////////////////////////////////////////

class OXTEmscriptenBrowserFactory : public OXTBrowserFactory
{
	virtual bool CreateBrowser(void *p_display, void *p_parent_view, OXTBrowser *&r_browser)
	{
		OXTBrowserAuto<OXTEmscriptenBrowser *> t_browser;
		&t_browser = new (nothrow) OXTEmscriptenBrowser();

		if (*t_browser == nil || !t_browser->Init())
			return false;

		r_browser = t_browser.Take();

		return true;
	}
};

bool OXTEmscriptenBrowserFactoryCreate(OXTBrowserFactoryRef &r_factory)
{
	OXTBrowserFactory *t_factory = new (nothrow) OXTEmscriptenBrowserFactory();

	if (t_factory == nil)
		return false;

	r_factory = t_factory;
	return true;
}

////////////////////////////////////////////////////////////////////////////////
