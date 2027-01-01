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
   Seth Morrow (2026) and Tom Perry (2026); its Git history and CHANGELOG.md
   say what changed. */

// OXT-Beyond: all that there is of WebView is what Apple wants nobody to use any
// more. What it has in its place, WKWebView, runs the page in another process and
// answers a script later, so a browser made with it would be another one.
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

#import <Foundation/Foundation.h>
#import <WebKit/WebKit.h>
#import <WebKit/WebFrameLoadDelegate.h>
#import <JavaScriptCore/JavaScriptCore.h>

#include <core.h>

#include "libbrowser_internal.h"
#include "libbrowser_osx_webview.h"
#include "libbrowser_nsvalue.h"

////////////////////////////////////////////////////////////////////////////////

bool OXTWebScriptObjectToBrowserValue(WebScriptObject *p_obj, OXTBrowserValue &r_value);

static bool OXTNSObjectConvertWebScriptObject(id p_obj, OXTBrowserValue &r_value)
{
	if ([p_obj isKindOfClass: [WebScriptObject class]])
		return OXTWebScriptObjectToBrowserValue((WebScriptObject*)p_obj, r_value);
	
	return false;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTJSObjectToBrowserValue(JSContextRef p_context, JSObjectRef p_value, OXTBrowserValue &r_value);
JSContextRef OXTGetCurrentJSContext();

bool OXTWebScriptObjectToBrowserValue(WebScriptObject *p_obj, OXTBrowserValue &r_value)
{
	JSContextRef t_context;
	t_context = OXTGetCurrentJSContext();
	
	JSObjectRef t_js_obj;
	t_js_obj = [p_obj JSObject];
	
	return OXTJSObjectToBrowserValue(t_context, t_js_obj, r_value);
}

bool OXTJSBooleanToBrowserValue(JSContextRef p_context, JSValueRef p_value, OXTBrowserValue &r_value)
{
	return OXTBrowserValueSetBoolean(r_value, JSValueToBoolean(p_context, p_value));
}

bool OXTJSNumberToBrowserValue(JSContextRef p_context, JSValueRef p_value, OXTBrowserValue &r_value)
{
	return OXTBrowserValueSetDouble(r_value, JSValueToNumber(p_context, p_value, nil));
}

bool OXTJSStringToUTF8String(JSStringRef p_string, char *&r_utf8_string)
{
	uint32_t t_bytes;
	t_bytes = JSStringGetMaximumUTF8CStringSize(p_string);
	
	char *t_string;
	t_string = nil;
	
	if (!OXTBrowserMemoryAllocate(t_bytes, (void*&)t_string))
		return false;
	
	JSStringGetUTF8CString(p_string, t_string, t_bytes);
	
	r_utf8_string = t_string;
	return true;
}

bool OXTJSStringToBrowserValue(JSContextRef p_context, JSValueRef p_value, OXTBrowserValue &r_value)
{
	bool t_success;
	t_success = true;
	
	JSStringRef t_string;
	t_string = JSValueToStringCopy(p_context, p_value, nil);
	
	char *t_utf8_string;
	t_utf8_string = nil;
	
	if (t_success)
		t_success = OXTJSStringToUTF8String(t_string, t_utf8_string);
	
	if (t_success)
		t_success = OXTBrowserValueSetUTF8String(r_value, t_utf8_string);
	
	if (t_string != nil)
		JSStringRelease(t_string);
	
	if (t_utf8_string != nil)
		OXTBrowserMemoryDeallocate(t_utf8_string);
	
	return t_success;
}

bool OXTJSValueToBrowserValue(JSContextRef p_context, JSValueRef p_value, OXTBrowserValue &r_value)
{
	switch (JSValueGetType(p_context, p_value))
	{
		case kJSTypeUndefined:
			break;
			
		case kJSTypeNull:
			OXTBrowserValueClear(r_value);
			return true;
			
		case kJSTypeBoolean:
			return OXTJSBooleanToBrowserValue(p_context, p_value, r_value);
			
		case kJSTypeNumber:
			return OXTJSNumberToBrowserValue(p_context, p_value, r_value);
			
		case kJSTypeString:
			return OXTJSStringToBrowserValue(p_context, p_value, r_value);
			
		case kJSTypeObject:
			return OXTJSObjectToBrowserValue(p_context, (JSObjectRef)p_value, r_value);
			
		case kJSTypeSymbol:
			// Symbols are not supported, treat as undefined
			break;

		default:
			// Types added by newer SDKs (e.g. kJSTypeBigInt in macOS 15) are
			// not supported either
			break;
	}
	
	return false;
}

bool OXTJSObjectToBrowserValue(JSContextRef p_context, JSObjectRef p_object, OXTBrowserValue &r_value)
{
	bool t_success;
	t_success = true;
	
	JSPropertyNameArrayRef t_prop_names;
	t_prop_names = nil;
	
	if (t_success)
	{
		t_prop_names = JSObjectCopyPropertyNames(p_context, p_object);
		t_success = t_prop_names != nil;
	}
	
	uint32_t t_count;
	t_count = 0;
	
	if (t_success)
		t_count = JSPropertyNameArrayGetCount(t_prop_names);
	
	OXTBrowserDictionaryRef t_dict;
	t_dict = nil;
	
	if (t_success)
		t_success = OXTBrowserDictionaryCreate(t_dict);
	
	for (uint32_t i = 0; t_success && i < t_count; i++)
	{
		JSStringRef t_name;
		t_name = JSPropertyNameArrayGetNameAtIndex(t_prop_names, i);
		
		JSValueRef t_js_value;
		t_js_value = JSObjectGetProperty(p_context, p_object, t_name, nil);
		
		char *t_utf8_name;
		t_utf8_name = nil;
		
		if (t_success)
			t_success = OXTJSStringToUTF8String(t_name, t_utf8_name);
		
		OXTBrowserValue t_value;
		OXTBrowserMemoryClear(&t_value, sizeof(OXTBrowserValue));
		
		if (t_success)
			t_success = OXTJSValueToBrowserValue(p_context, t_js_value, t_value);
		
		if (t_success)
			t_success = OXTBrowserDictionarySetValue(t_dict, t_utf8_name, t_value);
		
		OXTBrowserValueClear(t_value);
	}
	
	if (t_success)
		OXTBrowserValueSetDictionary(r_value, t_dict);
	
	OXTBrowserDictionaryRelease(t_dict);
	
	if (t_prop_names != nil)
		JSPropertyNameArrayRelease(t_prop_names);
	
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

#define LIBBROWSER_DUMMY_URL "http://libbrowser_dummy_url/"

////////////////////////////////////////////////////////////////////////////////

@interface OXTWebView : WebView
@property bool allowInteraction;
@end

@implementation OXTWebView

- (NSView *) hitTest: (NSPoint) p_point
{
	if ([self allowInteraction])
		return [super hitTest: p_point];
	else
		return nil;
}

@end

////////////////////////////////////////////////////////////////////////////////

@interface OXTWebViewFrameLoadDelegate : NSObject
{
	OXTWebViewBrowser *m_instance;
	bool m_pending_request;
	char *m_request_url;
	char *m_frame_request_url;
}

- (id)initWithInstance:(OXTWebViewBrowser*)instance;
- (void)dealloc;

- (void)webView:(WebView *)sender didStartProvisionalLoadForFrame:(WebFrame *)frame;
- (void)webView:(WebView *)sender didCommitLoadForFrame:(WebFrame *)frame;
- (void)webView:(WebView *)sender didFinishLoadForFrame:(WebFrame *)frame;
- (void)webView:(WebView *)sender didFailProvisionalLoadWithError:(NSError *)error forFrame:(WebFrame *)frame;
- (void)webView:(WebView *)sender didFailLoadWithError:(NSError *)error forFrame:(WebFrame *)frame;

- (void)setPendingRequest: (bool)newValue;

@end

@interface OXTWebViewPolicyDelegate : NSObject
{
	OXTWebViewBrowser *m_instance;
}

- (id)initWithInstance:(OXTWebViewBrowser *)instance;
- (void)dealloc;

- (void)webView:(WebView *)webView decidePolicyForMIMEType:(NSString *)type request:(NSURLRequest *)request frame:(WebFrame *)frame decisionListener:(id<WebPolicyDecisionListener>)listener;
- (void)webView:(WebView *)webView decidePolicyForNavigationAction:(NSDictionary *)actionInformation request:(NSURLRequest *)request frame:(WebFrame *)frame decisionListener:(id<WebPolicyDecisionListener>)listener;

@end

@interface OXTWebUIDelegate : NSObject
{
}

- (NSUInteger)webView:(WebView *)webView dragDestinationActionMaskForDraggingInfo:(id<NSDraggingInfo>)draggingInfo;
- (NSUInteger)webView:(WebView *)webView dragSourceActionMaskForPoint:(NSPoint)point;

- (void)webView:(WebView *)webView runJavaScriptAlertPanelWithMessage:(NSString*)message initiatedByFrame:(WebFrame*)frame;
- (BOOL)webView:(WebView *)sender runJavaScriptConfirmPanelWithMessage:(NSString *)message initiatedByFrame:(WebFrame *)frame;
- (void)webView:(WebView *)sender runOpenPanelForFileButtonWithResultListener:(id<WebOpenPanelResultListener>)resultListener;
- (void)webView:(WebView *)sender runOpenPanelForFileButtonWithResultListener:(id<WebOpenPanelResultListener>)resultListener allowMultipleFiles:(BOOL)allowMultipleFiles;

@end

@interface OXTWebViewProgressDelegate : NSObject
{
	OXTWebViewBrowser *m_instance;
	WebView *m_view;
	char *m_request_url;
}

- (id) initWithInstance: (OXTWebViewBrowser *) instance view: (WebView *) view;
- (void) dealloc;

- (void) progressStarted: (NSNotification *) notification;
- (void) progressChanged: (NSNotification *) notification;
- (void) progressEnded: (NSNotification *) notification;

@end

////////////////////////////////////////////////////////////////////////////////

inline void OXTBrowserRunBlockOnMainFiber(void (^p_block)(void))
{
	p_block();
}

////////////////////////////////////////////////////////////////////////////////

OXTWebViewBrowser::OXTWebViewBrowser(void)
{
	m_view = nil;
	m_delegate = nil;
	m_policy_delegate = nil;
	m_ui_delegate = nil;
	m_progress_delegate = nil;

	m_js_handlers = nil;
	m_js_handler_list =nil;
}

OXTWebViewBrowser::~OXTWebViewBrowser(void)
{
	OXTBrowserRunBlockOnMainFiber(^{
		if (m_view != nil)
		{
			[m_view setFrameLoadDelegate: nil];
			[m_view setPolicyDelegate: nil];
			[m_view setUIDelegate: nil];
			[m_view release];
		}
		
		if (m_delegate != nil)
			[m_delegate release];
		
		if (m_policy_delegate != nil)
			[m_policy_delegate release];
		
		if (m_ui_delegate != nil)
			[m_ui_delegate release];
		
        if (m_js_handlers != nil)
            OXTCStringFree(m_js_handlers);
        
		if (m_js_handler_list != nil)
			[m_js_handler_list release];

		if (m_progress_delegate != nil)
			[m_progress_delegate release];
	});
}

bool OXTWebViewBrowser::GoToURL(const char *p_url)
{
	WebView *t_view;
	if (!GetView(t_view))
		return false;
	
	OXTBrowserRunBlockOnMainFiber(^{
		[t_view.mainFrame loadRequest: [NSURLRequest requestWithURL: [NSURL URLWithString: [NSString stringWithCString: p_url encoding:NSUTF8StringEncoding]]]];
	});
	
	return true;
}

bool OXTWebViewBrowser::GetUrl(char *&r_url)
{
	WebView *t_view;
	if (!GetView(t_view))
		return false;
	
	__block bool t_success;
	OXTBrowserRunBlockOnMainFiber(^{
		t_success = OXTCStringClone([[t_view mainFrameURL] cStringUsingEncoding: NSUTF8StringEncoding], r_url);
	});
	
	return t_success;
}

bool OXTWebViewBrowser::FrameIsSecure(WebFrame *p_frame)
{
	WebDataSource *t_source = [p_frame dataSource];
	if (t_source == nil || [t_source isLoading])
		return false;

	NSString *t_scheme = [[[t_source request] URL] scheme];
	if (![t_scheme isEqualToString: @"https"] && ![t_scheme isEqualToString: @"about"])
		return false;

	for (WebResource *t_resource in [t_source subresources])
	{
		if (![[[t_resource URL] scheme] isEqualToString: @"https"])
			return false;
	}

	for (WebFrame *t_child_frame in [p_frame childFrames])
	{
		if (!FrameIsSecure(t_child_frame))
			return false;
	}

	return true;
}

bool OXTWebViewBrowser::GetIsSecure(bool &r_value)
{
	WebView *t_view;
	if (!GetView(t_view))
		return false;

	OXTBrowserRunBlockOnMainFiber(^{
		if ([t_view mainFrameURL] != nil && [t_view mainFrame] != nil)
			r_value = FrameIsSecure([t_view mainFrame]);
	});

	return true;
}

bool OXTWebViewBrowser::GetAllowUserInteraction(bool &r_value)
{
	r_value = [m_view allowInteraction];
	return true;
}

bool OXTWebViewBrowser::SetAllowUserInteraction(bool p_value)
{
	[m_view setAllowInteraction: p_value];
	return true;
}

//bool OXTWebViewBrowser::SetVerticalScrollbarEnabled(bool p_value)
//{
//	WebView *t_view;
//	if (!GetView(t_view))
//		return false;
//	
//	OXTBrowserRunBlockOnMainFiber(^{
//		GetScrollView().showsVerticalScrollIndicator = p_value ? YES : NO;
//	});
//	
//	return true;
//}

//bool OXTUIWebViewBrowser::GetVerticalScrollbarEnabled(bool& r_value)
//{
//	UIWebView *t_view;
//	if (!GetView(t_view))
//		return false;
//	
//	OXTBrowserRunBlockOnMainFiber(^{
//		r_value = GetScrollView().showsVerticalScrollIndicator;
//	});
//	
//	return true;
//}

//bool OXTUIWebViewBrowser::SetHorizontalScrollbarEnabled(bool p_value)
//{
//	UIWebView *t_view;
//	if (!GetView(t_view))
//		return false;
//	
//	OXTBrowserRunBlockOnMainFiber(^{
//		GetScrollView().showsHorizontalScrollIndicator = p_value ? YES : NO;
//	});
//	
//	return true;
//}

//bool OXTUIWebViewBrowser::GetHorizontalScrollbarEnabled(bool& r_value)
//{
//	UIWebView *t_view;
//	if (!GetView(t_view))
//		return false;
//	
//	OXTBrowserRunBlockOnMainFiber(^{
//		r_value = GetScrollView().showsHorizontalScrollIndicator;
//	});
//	
//	return true;
//}

bool OXTWebViewBrowser::GetHTMLText(char *&r_htmltext)
{
	/* TODO - obtain directly from mainFrame dataSource data */
	return EvaluateJavaScript("document.documentElement.outerHTML", r_htmltext);
}

bool OXTWebViewBrowser::SetHTMLText(const char *p_htmltext)
{
	return LoadHTMLText(p_htmltext, LIBBROWSER_DUMMY_URL);
}

bool OXTWebViewBrowser::GetUserAgent(char*& r_user_agent)
{
	WebView *t_view;
	if (!GetView(t_view))
		return false;
	
	__block char *t_result;
	t_result = nil;
	OXTBrowserRunBlockOnMainFiber(^{
		NSString *t_user_agent;
		t_user_agent = [t_view customUserAgent];
		
		t_result = strdup(t_user_agent != nil ? [t_user_agent cStringUsingEncoding: NSUTF8StringEncoding] : "");
	});
	
	if (t_result == nil)
		return false;
	
	r_user_agent = t_result;
	
	return true;
}

bool OXTWebViewBrowser::SetUserAgent(const char *p_user_agent)
{
	WebView *t_view;
	if (!GetView(t_view))
		return false;
	
	OXTBrowserRunBlockOnMainFiber(^{
		NSString *t_ns_user_agent;
		if (strcmp(p_user_agent, "") == 0)
			t_ns_user_agent = nil;
		else
			t_ns_user_agent = [NSString stringWithCString: p_user_agent encoding: NSUTF8StringEncoding];
		
		[t_view setCustomUserAgent: t_ns_user_agent];
	});
	
	return true;
}

bool OXTWebViewBrowser::GetJavaScriptHandlers(char *&r_handlers)
{
	return OXTCStringClone(m_js_handlers ? m_js_handlers : "", r_handlers);
}

bool OXTWebViewBrowser::SetJavaScriptHandlers(const char *p_handlers)
{
	char *t_handlers;
	t_handlers = nil;
	
	if (!OXTCStringIsEmpty(p_handlers) && !OXTCStringClone(p_handlers, t_handlers))
		return false;
	
	if (m_js_handlers != nil)
	{
		OXTCStringFree(m_js_handlers);
		m_js_handlers = nil;
	}
	
	m_js_handlers = t_handlers;
	t_handlers = nil;
	
	if (m_js_handlers != nil)
	{
		if (m_js_handler_list != nil)
			[m_js_handler_list release];
		m_js_handler_list = nil;
		
		m_js_handler_list = [[[NSString stringWithCString: m_js_handlers encoding:NSUTF8StringEncoding] componentsSeparatedByString: @"\n"] retain];
	}
	
	OXTBrowserRunBlockOnMainFiber(^{
		SyncJavaScriptHandlers(m_js_handler_list);
	});
	
	return true;
}

static JSContextRef s_js_context;
JSContextRef OXTGetCurrentJSContext()
{
	return s_js_context;
}

@interface OXTWebViewJSInterface : NSObject
{
	OXTWebViewBrowser *m_instance;
	NSArray *m_js_handlers;
}

- (id)initWithBrowser: (OXTWebViewBrowser *)browser;
- (void)dealloc;

- (void)setJSHandlers: (NSArray*)handlers;
- (id)invokeUndefinedMethodFromWebScript: (NSString*)name withArguments:(NSArray *)arguments;

+ (BOOL)isSelectorExcludedFromWebScript:(SEL)selector;

@end

@implementation OXTWebViewJSInterface

- (id)initWithBrowser:(OXTWebViewBrowser *)browser
{
	self = [super init];
	if (self == nil)
		return nil;
	
	m_instance = browser;
	m_js_handlers = nil;
	
	return self;
}

- (void)dealloc
{
	if (m_js_handlers != nil)
		[m_js_handlers release];
	
	[super dealloc];
}

- (void)setJSHandlers:(NSArray *)handlers
{
	if (m_js_handlers != nil)
		[m_js_handlers release];
	
	m_js_handlers = [handlers retain];
}

- (id)invokeUndefinedMethodFromWebScript: (NSString*)name withArguments:(NSArray *)arguments
{
	if ([m_js_handlers containsObject: name])
	{
		OXTBrowserListRef t_args;
		t_args = nil;
		/* UNCHECKED */ OXTNSArrayToBrowserList(arguments, t_args, OXTNSObjectConvertWebScriptObject);
		
		m_instance->OnJavaScriptCall([name cStringUsingEncoding: NSUTF8StringEncoding], t_args);
		
		OXTBrowserListRelease(t_args);
	}
	
	return nil;
}

+ (BOOL)isSelectorExcludedFromWebScript:(SEL)selector
{
	return YES;
}

@end

bool OXTWebViewBrowser::SyncJavaScriptHandlers(NSArray *p_handlers)
{
	bool t_success;
	t_success = true;
	
	WebView *t_view;
	t_success = GetView(t_view);
	
	OXTWebViewJSInterface *t_js_interface;
	t_js_interface = nil;
	
	s_js_context = t_view.mainFrame.globalContext;
	
	if (t_success)
	{
		t_js_interface = [[[OXTWebViewJSInterface alloc] initWithBrowser:this] autorelease];
		t_success = t_js_interface != nil;
	}
	
	if (t_success)
	{
		[t_js_interface setJSHandlers:p_handlers];
		[t_view.windowScriptObject setValue:t_js_interface forKey:@"liveCode"];
	}
	
	return t_success;
}

void OXTWebViewBrowser::SyncJavaScriptHandlers()
{
	if (m_js_handler_list != nil)
		/* UNCHECKED */ SyncJavaScriptHandlers(m_js_handler_list);
}

//////////

bool OXTWebViewBrowser::SetBoolProperty(OXTBrowserProperty p_property, bool p_value)
{
	switch (p_property)
	{
		//case kOXTBrowserVerticalScrollbarEnabled:
		//	return SetVerticalScrollbarEnabled(p_value);
			
		//case kOXTBrowserHorizontalScrollbarEnabled:
		//	return SetHorizontalScrollbarEnabled(p_value);
			
		case kOXTBrowserAllowUserInteraction:
			return SetAllowUserInteraction(p_value);

		default:
			break;
	}
	
	return true;
}

bool OXTWebViewBrowser::GetBoolProperty(OXTBrowserProperty p_property, bool &r_value)
{
	switch (p_property)
	{
		//case kOXTBrowserVerticalScrollbarEnabled:
		//	return GetVerticalScrollbarEnabled(r_value);
			
		//case kOXTBrowserHorizontalScrollbarEnabled:
		//	return GetHorizontalScrollbarEnabled(r_value);
			
		case kOXTBrowserIsSecure:
			return GetIsSecure(r_value);

		case kOXTBrowserAllowUserInteraction:
			return GetAllowUserInteraction(r_value);

		default:
			break;
	}
	
	return true;
}

bool OXTWebViewBrowser::SetStringProperty(OXTBrowserProperty p_property, const char *p_utf8_string)
{
	switch (p_property)
	{
		case kOXTBrowserHTMLText:
			return SetHTMLText(p_utf8_string);
			
		case kOXTBrowserJavaScriptHandlers:
			return SetJavaScriptHandlers(p_utf8_string);
			
		case kOXTBrowserUserAgent:
			return SetUserAgent(p_utf8_string);
			
		default:
			break;
	}
	
	return true;
}

bool OXTWebViewBrowser::GetStringProperty(OXTBrowserProperty p_property, char *&r_utf8_string)
{
	switch (p_property)
	{
		case kOXTBrowserURL:
			return GetUrl(r_utf8_string);
			
		case kOXTBrowserHTMLText:
			return GetHTMLText(r_utf8_string);
			
		case kOXTBrowserJavaScriptHandlers:
			return GetJavaScriptHandlers(r_utf8_string);
			
		case kOXTBrowserUserAgent:
			return GetUserAgent(r_utf8_string);
			
		default:
			break;
	}
	
	return true;
}

bool OXTWebViewBrowser::SetIntegerProperty(OXTBrowserProperty p_property, int32_t p_value)
{
	switch (p_property)
	{
		default:
			break;
	}
	
	return true;
}

bool OXTWebViewBrowser::GetIntegerProperty(OXTBrowserProperty p_property, int32_t &r_value)
{
	switch (p_property)
	{
		default:
			break;
	}
	
	return true;
}

bool OXTWebViewBrowser::GetRect(OXTBrowserRect &r_rect)
{
	WebView *t_view;
	if (!GetView(t_view))
		return false;
	
	OXTBrowserRunBlockOnMainFiber(^{
		NSRect t_frame = [t_view frame];
		r_rect.left = t_frame.origin.x;
		r_rect.top = t_frame.origin.y;
		r_rect.right = t_frame.origin.x + t_frame.size.width;
		r_rect.bottom = t_frame.origin.y + t_frame.size.height;
	});
	
	return true;
}

bool OXTWebViewBrowser::SetRect(const OXTBrowserRect &p_rect)
{
	WebView *t_view;
	if (!GetView(t_view))
		return false;
	
	NSRect t_rect;
	t_rect = NSMakeRect(p_rect.left, p_rect.top, p_rect.right - p_rect.left, p_rect.bottom - p_rect.top);
	
	OXTBrowserRunBlockOnMainFiber(^{
		[t_view setFrame:t_rect];
	});

	return true;
}

bool OXTWebViewBrowser::StopLoading()
{
	WebView *t_view;
	if (!GetView(t_view))
		return false;
	
	OXTBrowserRunBlockOnMainFiber(^{
		[t_view.mainFrame stopLoading];
	});
	
	return true;
}

bool OXTWebViewBrowser::GoForward()
{
	WebView *t_view;
	if (!GetView(t_view))
		return false;
	
	OXTBrowserRunBlockOnMainFiber(^{
		[t_view goForward];
	});
	
	return true;
}

bool OXTWebViewBrowser::GoBack()
{
	WebView *t_view;
	if (!GetView(t_view))
		return false;
	
	OXTBrowserRunBlockOnMainFiber(^{
		[t_view goBack];
	});
	
	return true;
}

bool OXTWebViewBrowser::Reload()
{
	WebView *t_view;
	if (!GetView(t_view))
		return false;
	
	OXTBrowserRunBlockOnMainFiber(^{
		[t_view.mainFrame reload];
	});
	
	return true;
}

bool OXTWebViewBrowser::EvaluateJavaScript(const char *p_script, char *&r_result)
{
	WebView *t_view;
	if (!GetView(t_view))
		return false;
	
	__block NSString *t_result;
	OXTBrowserRunBlockOnMainFiber(^{
		t_result = [t_view stringByEvaluatingJavaScriptFromString: [NSString stringWithCString: p_script encoding:NSUTF8StringEncoding]];
	});
	
	if (t_result == nil)
		return false;

	return OXTCStringClone([t_result cStringUsingEncoding:NSUTF8StringEncoding], r_result);
}

bool OXTWebViewBrowser::LoadHTMLText(const char *p_html, const char *p_url)
{
	WebView *t_view;
	if (!GetView(t_view))
		return false;
	
	// MW-2012-10-01: [[ Bug 10422 ]] Make sure we mark a pending request so the
	//   HTML loading doesn't divert through a loadRequested message.

	OXTBrowserRunBlockOnMainFiber(^{
		[m_delegate setPendingRequest: true];
		[t_view.mainFrame loadHTMLString: [NSString stringWithCString: p_html encoding:NSUTF8StringEncoding] baseURL: [NSURL URLWithString: [NSString stringWithCString: p_url encoding:NSUTF8StringEncoding]]];
	});
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

//
// MW-2012-09-20: [[ Bug 10304 ]] Returns the UIScrollView which is embedded in
//   the UIWebView.
//UIScrollView *OXTUIWebViewBrowser::GetScrollView(void)
//{
//	UIWebView *t_view;
//	if (!GetView(t_view))
//		return nil;
//	
//	__block UIScrollView *t_scroll;
//
//	OXTBrowserRunBlockOnMainFiber(^{
//		t_scroll = [t_view scrollView];
//	});
//	
//	return t_scroll;
//}

bool OXTWebViewBrowser::GetView(WebView *&r_view)
{
	if (m_view == nil)
		return false;
	
	r_view = m_view;
	return true;
}

void *OXTWebViewBrowser::GetNativeLayer()
{
	WebView *t_view;
	if (!GetView(t_view))
		return nil;
	
	return t_view;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTWebViewBrowser::Init(void)
{
	__block bool t_success;
	t_success = true;
	
	OXTBrowserRunBlockOnMainFiber(^{
		OXTWebView *t_view;
		t_view = [[OXTWebView alloc] initWithFrame: NSMakeRect(0, 0, 0, 0)];
		t_success = t_view != nil;
		
		if (t_success)
		{
			m_delegate = [[OXTWebViewFrameLoadDelegate alloc] initWithInstance: this];
			t_success = m_delegate != nil;
		}
		
		if (t_success)
		{
			m_policy_delegate = [[OXTWebViewPolicyDelegate alloc] initWithInstance: this];
			t_success = m_policy_delegate != nil;
		}
		
		if (t_success)
		{
			m_ui_delegate = [[OXTWebUIDelegate alloc] init];
			t_success = m_ui_delegate != nil;
		}

		if (t_success)
		{
			m_progress_delegate = [[OXTWebViewProgressDelegate alloc] initWithInstance: this view: t_view];
			t_success = m_progress_delegate != nil;
		}

		if (t_success)
		{
			[t_view setHidden: YES];
			[t_view setFrameLoadDelegate: (id<WebFrameLoadDelegate>)m_delegate];
			[t_view setPolicyDelegate: (id<WebPolicyDelegate>)m_policy_delegate];
			[t_view setUIDelegate: (id<WebUIDelegate>)m_ui_delegate];
			[t_view setAllowInteraction: true];
			m_view = t_view;
		}
		else if (t_view != nil)
			[t_view release];
	});
	
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

@implementation OXTWebViewFrameLoadDelegate

- (id)initWithInstance:(OXTWebViewBrowser*)instance
{
	self = [super init];
	if (self == nil)
		return nil;
	
	m_instance = instance;
	m_pending_request = false;
	m_request_url = nil;
	m_frame_request_url = nil;
	
	return self;
}

- (void)dealloc
{
	if (m_request_url != nil)
		OXTCStringFree(m_request_url);
	if (m_frame_request_url != nil)
		OXTCStringFree(m_frame_request_url);
	
	[super dealloc];
}

- (void)webView:(WebView *)sender didStartProvisionalLoadForFrame:(WebFrame *)frame
{
	bool t_frame_request = ![sender.mainFrame isEqual: frame];
	
	if (m_pending_request)
	{
		m_pending_request = false;
		return;
	}
	
	NSURLRequest *t_request;
	t_request = frame.provisionalDataSource.initialRequest;

	char *&t_url = t_frame_request ? m_frame_request_url : m_request_url;
	if (t_url != nil)
		OXTCStringFree(t_url);
	t_url = nil;
	
	/* UNCHECKED */ OXTCStringClone([t_request.URL.absoluteString cStringUsingEncoding: NSUTF8StringEncoding], t_url);
	
	if (!t_frame_request)
		m_instance->OnNavigationBegin(false, t_url);
	
	return;
}

- (void)webView:(WebView *)sender didCommitLoadForFrame:(WebFrame *)frame
{
	bool t_frame_request = ![sender.mainFrame isEqual: frame];
	
	if (!t_frame_request)
		m_instance->SyncJavaScriptHandlers();
	
	char *t_url = t_frame_request ? m_frame_request_url : m_request_url;
	if (t_url == nil)
		return;
	
	m_instance->OnDocumentLoadBegin(t_frame_request, t_url);
}

- (void)webView:(WebView *)sender didFinishLoadForFrame:(WebFrame *)frame
{
	bool t_frame_request = ![sender.mainFrame isEqual: frame];
	
	char *&t_url = t_frame_request ? m_frame_request_url : m_request_url;
	if (t_url == nil)
		return;
	
	m_instance->OnDocumentLoadComplete(t_frame_request, t_url);
	if (!t_frame_request)
		m_instance->OnNavigationComplete(false, t_url);
	
	OXTCStringFree(t_url);
	t_url = nil;
}

- (void)webView:(WebView *)sender didFailProvisionalLoadWithError:(NSError *)error forFrame:(WebFrame *)frame
{
	bool t_frame_request = ![sender.mainFrame isEqual: frame];
	
	char *&t_url = t_frame_request ? m_frame_request_url : m_request_url;
	if (t_url == nil)
		return;
	
	const char *t_error;
	t_error = [[error localizedDescription] cStringUsingEncoding:NSUTF8StringEncoding];
	
	m_instance->OnDocumentLoadFailed(t_frame_request, t_frame_request ? m_frame_request_url : m_request_url, t_error);
	if (!t_frame_request)
		m_instance->OnNavigationFailed(false, m_request_url, t_error);
	
	OXTCStringFree(t_url);
	t_url = nil;
}

- (void)webView:(WebView *)sender didFailLoadWithError:(NSError *)error forFrame:(WebFrame *)frame
{
	bool t_frame_request = ![sender.mainFrame isEqual: frame];
	
	char *&t_url = t_frame_request ? m_frame_request_url : m_request_url;
	if (t_url == nil)
		return;
	
	const char *t_error;
	t_error = [[error localizedDescription] cStringUsingEncoding:NSUTF8StringEncoding];
	
	m_instance->OnDocumentLoadFailed(t_frame_request, t_frame_request ? m_frame_request_url : m_request_url, t_error);
	if (!t_frame_request)
		m_instance->OnNavigationFailed(false, m_request_url, t_error);
	
	OXTCStringFree(t_url);
	t_url = nil;
}

- (void)setPendingRequest:(bool)p_new_value
{
	m_pending_request = p_new_value;
}

@end

@implementation OXTWebViewPolicyDelegate

- (id)initWithInstance:(OXTWebViewBrowser*)instance
{
	self = [super init];
	if (self == nil)
		return nil;
	
	m_instance = instance;
	
	return self;
}

- (void)dealloc
{
	[super dealloc];
}

- (void)webView:(WebView *)webView
        decidePolicyForNewWindowAction:(NSDictionary *)actionInformation
        request:(NSURLRequest *)request
        newFrameName:(NSString *)frameName
        decisionListener:(id<WebPolicyDecisionListener>)listener
{
    [listener ignore];
    [[webView mainFrame] loadRequest:request];
}

- (void)webView:(WebView *)webView decidePolicyForMIMEType:(NSString *)type request:(NSURLRequest *)request frame:(WebFrame *)frame decisionListener:(id<WebPolicyDecisionListener>)listener
{
	if ([WebView canShowMIMEType:type])
		[listener use];
	else
	{
		[listener ignore];
        if (request.URL.absoluteString != nil)
        {
            m_instance->OnNavigationRequestUnhandled(![webView.mainFrame isEqual: frame], [request.URL.absoluteString cStringUsingEncoding: NSUTF8StringEncoding]);
        }
	}
}

- (void)webView:(WebView *)webView decidePolicyForNavigationAction:(NSDictionary *)actionInformation request:(NSURLRequest *)request frame:(WebFrame *)frame decisionListener:(id<WebPolicyDecisionListener>)listener
{
	if ([NSURLConnection canHandleRequest:request])
		[listener use];
	else
	{
		[listener ignore];
        if (request.URL.absoluteString != nil)
        {
            m_instance->OnNavigationRequestUnhandled(![webView.mainFrame isEqual: frame], [request.URL.absoluteString cStringUsingEncoding: NSUTF8StringEncoding]);
        }
	}
}

@end

@implementation OXTWebUIDelegate

- (WebView *)webView:(WebView *)webView
            createWebViewWithRequest:(NSURLRequest *)request
{
    [(OXTWebViewFrameLoadDelegate *)[webView frameLoadDelegate] setPendingRequest: false];
    [[webView mainFrame] loadRequest:request];
    return webView;
}

- (NSUInteger)webView:(WebView *)webView dragDestinationActionMaskForDraggingInfo:(id<NSDraggingInfo>)draggingInfo
{
	return WebDragDestinationActionNone;
}

- (NSUInteger)webView:(WebView *)webView dragSourceActionMaskForPoint:(NSPoint)point
{
	return WebDragSourceActionNone;
}

- (void)webView:(WebView *)webView runJavaScriptAlertPanelWithMessage:(NSString*)message initiatedByFrame:(WebFrame*)frame
{
    NSAutoreleasePool* t_pool = [[NSAutoreleasePool alloc] init];
    NSAlert* t_alert = [[[NSAlert alloc] init] autorelease];
    [t_alert setMessageText:message];
    [t_alert runModal];
    [t_pool release];
}

- (BOOL)webView:(WebView *)sender runJavaScriptConfirmPanelWithMessage:(NSString *)message initiatedByFrame:(WebFrame *)frame
{
    NSAutoreleasePool* t_pool = [[NSAutoreleasePool alloc] init];
    NSAlert* t_alert = [[[NSAlert alloc] init] autorelease];
    NSInteger t_response;
    [t_alert setMessageText:message];
    [t_alert addButtonWithTitle:@"Cancel"];
    t_response = [t_alert runModal];
    [t_pool release];
    return (t_response == NSAlertFirstButtonReturn);
}

- (void)webView:(WebView *)sender runOpenPanelForFileButtonWithResultListener:(id<WebOpenPanelResultListener>)resultListener
{
    [self webView: sender runOpenPanelForFileButtonWithResultListener: resultListener allowMultipleFiles: NO];
}

- (void)webView:(WebView *)sender runOpenPanelForFileButtonWithResultListener:(id<WebOpenPanelResultListener>)resultListener allowMultipleFiles:(BOOL)allowMultipleFiles
{
    NSAutoreleasePool* t_pool = [[NSAutoreleasePool alloc] init];
    
    // Create an open-file panel that allows a single file to be chosen
    NSOpenPanel* t_dialog = [NSOpenPanel openPanel];
    [t_dialog setCanChooseDirectories:NO];
    [t_dialog setCanChooseFiles:YES];
    [t_dialog setAllowsMultipleSelection:allowMultipleFiles];
    
    // Run the dialogue
    NSInteger t_result = [t_dialog runModal];
    
    // If the user didn't cancel it, get the selection
    if (t_result == NSModalResponseOK)
    {
        NSMutableArray *t_paths = [[[NSMutableArray alloc] init] autorelease];
        for(NSURL *t_url in [t_dialog URLs])
        {
            [t_paths addObject: [[t_url filePathURL] path]];
        }
        [resultListener chooseFilenames: t_paths];
    }
    else
    {
        // The dialogue was cancelled and no selection was made
        [resultListener cancel];
    }
    
    [t_pool release];
}

@end

@implementation OXTWebViewProgressDelegate

- (id) initWithInstance: (OXTWebViewBrowser *) p_instance view: (WebView *) p_view
{
	self = [super init];
	if (self == nil)
		return nil;

	[[NSNotificationCenter defaultCenter] addObserver: self
											 selector: @selector(progressStarted:)
												 name: WebViewProgressStartedNotification
											   object: m_view];
	[[NSNotificationCenter defaultCenter] addObserver: self
											 selector: @selector(progressChanged:)
												 name: WebViewProgressEstimateChangedNotification
											   object: m_view];
	[[NSNotificationCenter defaultCenter] addObserver: self
											 selector: @selector(progressEnded:)
												 name: WebViewProgressFinishedNotification
											   object: m_view];

	m_instance = p_instance;
	m_instance->Retain();
	m_view = [p_view retain];
	m_request_url = nil;

	return self;
}

- (void) dealloc
{
	[[NSNotificationCenter defaultCenter] removeObserver: self
													name: WebViewProgressStartedNotification
												  object: m_view];
	[[NSNotificationCenter defaultCenter] removeObserver: self
													name: WebViewProgressEstimateChangedNotification
												  object: m_view];
	[[NSNotificationCenter defaultCenter] removeObserver: self
													name: WebViewProgressFinishedNotification
												  object: m_view];

	if (m_instance != nil)
		m_instance->Release();
	if (m_view != nil)
		[m_view release];
	if (m_request_url != nil)
		OXTCStringFree(m_request_url);

	[super dealloc];
}

- (void) progressStarted: (NSNotification *) p_notification
{
	if (m_request_url != nil)
		OXTCStringFree(m_request_url);

	__block bool t_success = true;
	OXTBrowserRunBlockOnMainFiber(^{
		t_success = OXTCStringClone([[m_view mainFrameURL] cStringUsingEncoding: NSUTF8StringEncoding], m_request_url);
	});

	if (t_success)
		[self progressUpdate];
}

- (void) progressChanged: (NSNotification *) p_notification
{
	if ([m_view estimatedProgress] != 0)
		[self progressUpdate];
}

- (void) progressEnded: (NSNotification *) p_notification
{
	if ([m_view estimatedProgress] != 0)
		[self progressUpdate];

	if (m_request_url != nil)
	{
		OXTCStringFree(m_request_url);
		m_request_url = nil;
	}
}

- (void) progressUpdate
{
	if (m_request_url != nil)
		m_instance->OnProgressChanged(m_request_url, [m_view estimatedProgress] * 100);
}

@end

////////////////////////////////////////////////////////////////////////////////

class OXTWebViewBrowserFactory : public OXTBrowserFactory
{
	virtual bool CreateBrowser(void *p_display, void *p_parent_view, OXTBrowser *&r_browser)
	{
		OXTWebViewBrowser *t_browser;
		t_browser = new OXTWebViewBrowser();
		if (t_browser == nil)
			return false;
		
		if (!t_browser->Init())
		{
			delete t_browser;
			return false;
		}
		
		r_browser = t_browser;
		return true;
	}
};

bool OXTWebViewBrowserFactoryCreate(OXTBrowserFactoryRef &r_factory)
{
	OXTBrowserFactory *t_factory;
	t_factory = new OXTWebViewBrowserFactory();
	
	if (t_factory == nil)
		return false;
	
	r_factory = (OXTBrowserFactoryRef)t_factory;
	return true;
}

////////////////////////////////////////////////////////////////////////////////
