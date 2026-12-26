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

#include <include/cef_app.h>

#include <map>

#include <core.h>

#include "libbrowser_cef.h"

// CEF 156 sends process messages through a frame, not a browser, and
// does not say whether one was sent. Messages go through the main frame,
// as CEF 74 sent a browser's: false when the browser has none (it has
// closed), as CEF 74's CefBrowser::SendProcessMessage returned then.
static inline bool MCCefSendProcessMessage(CefRefPtr<CefBrowser> p_browser, CefProcessId p_target, CefRefPtr<CefProcessMessage> p_message)
{
	if (p_browser == nullptr || p_message == nullptr)
		return false;
	CefRefPtr<CefFrame> t_frame = p_browser->GetMainFrame();
	if (t_frame == nullptr || !t_frame->IsValid())
		return false;
	t_frame->SendProcessMessage(p_target, p_message);
	return true;
}

// A message the page's own script sends goes through the frame of that
// script: an iframe of another origin runs in a renderer of its own, which
// has no main frame (CefBrowser::GetMainFrame is null there), and CEF 74's
// CefBrowser::SendProcessMessage reached the browser from it all the same.
static inline bool MCCefSendProcessMessageFromScript(CefRefPtr<CefV8Context> p_context, CefProcessId p_target, CefRefPtr<CefProcessMessage> p_message)
{
	if (p_context == nullptr || p_message == nullptr)
		return false;
	CefRefPtr<CefFrame> t_frame = p_context->GetFrame();
	if (t_frame != nullptr && t_frame->IsValid())
	{
		t_frame->SendProcessMessage(p_target, p_message);
		return true;
	}
	return MCCefSendProcessMessage(p_context->GetBrowser(), p_target, p_message);
}

////////////////////////////////////////////////////////////////////////////////

// Use JS "String" function to convert values to string
bool MCCefV8ValueConvertToString(CefRefPtr<CefV8Context> p_context, CefRefPtr<CefV8Value> &x_value)
{
	if (x_value->IsString())
		return true;
	
	bool t_success;
	t_success = true;
	
	CefRefPtr<CefV8Exception> t_exception;
	
	CefRefPtr<CefV8Value> t_string_func;
	if (t_success)
		t_success = p_context->Eval("String", "", 1, t_string_func, t_exception);

	CefRefPtr<CefV8Value> t_string_value;
	if (t_success)
	{
		CefV8ValueList t_args;
		t_args.push_back(x_value);
		
		t_string_value = t_string_func->ExecuteFunctionWithContext(p_context, nullptr, t_args);
		
		t_success = t_string_value != NULL;
	}
	
	if (t_success)
		x_value = t_string_value;
	
	return t_success;
}

bool MCCefHandleExecuteScript(CefRefPtr<CefBrowser> p_browser, const CefString &p_script, CefRefPtr<CefV8Value> &r_return_value)
{
	bool t_success;
	t_success = true;
	
	CefRefPtr<CefFrame> t_frame;
	t_frame = p_browser->GetMainFrame();
	
	CefRefPtr<CefV8Context> t_context;
	t_context = t_frame->GetV8Context();
	
	CefRefPtr<CefV8Value> t_return_value;
	CefRefPtr<CefV8Exception> t_exception;
	
	t_success = t_context != NULL;
	
	if (t_success)
		t_success = t_context->Eval(p_script, "", 1, t_return_value, t_exception);

	if (t_success)
		r_return_value = t_return_value;
	
	return t_success;
}

//////////

bool MCCefListToV8List(CefRefPtr<CefV8Context> p_context, CefRefPtr<CefListValue> p_list, CefV8ValueList &x_list)
{
	bool t_success;
	t_success = true;
	
	p_context->Enter();
	
	size_t t_size;
	t_size = p_list->GetSize();
	
	x_list.clear();
	
	for (uint32_t i = 0; t_success && i < t_size; i++)
	{
		CefValueType t_type;
		t_type = p_list->GetType(i);
		
		CefRefPtr<CefV8Value> t_v8;
		
		switch (t_type)
		{
			case VTYPE_NULL:
				t_v8 = CefV8Value::CreateNull();
				break;
				
			case VTYPE_BOOL:
				t_v8 = CefV8Value::CreateBool(p_list->GetBool(i));
				break;
				
			case VTYPE_INT:
				t_v8 = CefV8Value::CreateInt(p_list->GetInt(i));
				break;
				
			case VTYPE_DOUBLE:
				t_v8 = CefV8Value::CreateDouble(p_list->GetDouble(i));
				break;
				
			case VTYPE_STRING:
				t_v8 = CefV8Value::CreateString(p_list->GetString(i));
				break;
				
			case VTYPE_BINARY:
			case VTYPE_DICTIONARY:
			case VTYPE_LIST:
				/* TODO - IMPLEMENT */
				t_success = false;
				break;
			case VTYPE_INVALID:
				t_success = false;
		}
		
		t_success = t_v8 != NULL;
		
		if (t_success)
			x_list.push_back(t_v8);
	}
	
	p_context->Exit();
	
	return t_success;
}

bool MCCefV8ArrayToList(CefRefPtr<CefV8Context> p_context, CefRefPtr<CefV8Value> p_array, CefRefPtr<CefListValue> &r_list);
bool MCCefV8ObjectToDictionary(CefRefPtr<CefV8Context> p_context, CefRefPtr<CefV8Value> p_obj, CefRefPtr<CefDictionaryValue> &r_dict);

bool MCCefV8ArrayToList(CefRefPtr<CefV8Context> p_context, CefRefPtr<CefV8Value> p_array, CefRefPtr<CefListValue> &r_list)
{
	bool t_success;
	t_success = true;
	
	p_context->Enter();
	
	CefRefPtr<CefListValue> t_list;
	if (t_success)
		t_list = CefListValue::Create();
	
	uint32_t t_length;
	t_length = p_array->GetArrayLength();
	
	if (t_success)
		t_success = t_list->SetSize(t_length);
	
	for (uint32_t i = 0; i < t_length; i++)
	{
		CefRefPtr<CefV8Value> t_val;
		t_val = p_array->GetValue(i);
		
		if (t_val->IsBool())
			t_success = t_list->SetBool(i, t_val->GetBoolValue());
		else if (t_val->IsInt())
			t_success = t_list->SetInt(i, t_val->GetIntValue());
		else if (t_val->IsUInt())
			t_success = t_list->SetInt(i, t_val->GetUIntValue());
		else if (t_val->IsDouble())
			t_success = t_list->SetDouble(i, t_val->GetDoubleValue());
		else if (t_val->IsString())
			t_success = t_list->SetString(i, t_val->GetStringValue());
		else if (t_val->IsArray())
		{
			CefRefPtr<CefListValue> t_list_val;
			t_success = MCCefV8ArrayToList(p_context, t_val, t_list_val);
			if (t_success)
				t_success = t_list->SetList(i, t_list_val);
		}
		else if (t_val->IsObject())
		{
			CefRefPtr<CefDictionaryValue> t_dict_val;
			t_success = MCCefV8ObjectToDictionary(p_context, t_val, t_dict_val);
			if (t_success)
				t_success = t_list->SetDictionary(i, t_dict_val);
		}
		else
		{
			t_success = MCCefV8ValueConvertToString(p_context, t_val);
			if (t_success)
				t_success = t_list->SetString(i, t_val->GetStringValue());
		}
	}
	
	p_context->Exit();
	
	if (t_success)
		r_list = t_list;

	return t_success;
}

bool MCCefV8ObjectToDictionary(CefRefPtr<CefV8Context> p_context, CefRefPtr<CefV8Value> p_obj, CefRefPtr<CefDictionaryValue> &r_dict)
{
	bool t_success;
	t_success = true;
	
	p_context->Enter();
	
	CefRefPtr<CefDictionaryValue> t_dict;
	if (t_success)
		t_dict = CefDictionaryValue::Create();
	
	std::vector<CefString> t_keys;
	if (t_success)
		t_success = p_obj->GetKeys(t_keys);
	
	for (std::vector<CefString>::const_iterator i = t_keys.begin(); t_success && i != t_keys.end(); i++)
	{
		CefRefPtr<CefV8Value> t_val;
		t_val = p_obj->GetValue(*i);

		if (t_val->IsBool())
			t_success = t_dict->SetBool(*i, t_val->GetBoolValue());
		else if (t_val->IsInt())
			t_success = t_dict->SetInt(*i, t_val->GetIntValue());
		else if (t_val->IsUInt())
			t_success = t_dict->SetInt(*i, t_val->GetUIntValue());
		else if (t_val->IsDouble())
			t_success = t_dict->SetDouble(*i, t_val->GetDoubleValue());
		else if (t_val->IsString())
			t_success = t_dict->SetString(*i, t_val->GetStringValue());
		else if (t_val->IsArray())
		{
			CefRefPtr<CefListValue> t_list_val;
			t_success = MCCefV8ArrayToList(p_context, t_val, t_list_val);
			if (t_success)
				t_success = t_dict->SetList(*i, t_list_val);
		}
		else if (t_val->IsObject())
		{
			CefRefPtr<CefDictionaryValue> t_dict_val;
			t_success = MCCefV8ObjectToDictionary(p_context, t_val, t_dict_val);
			if (t_success)
				t_success = t_dict->SetDictionary(*i, t_dict_val);
		}
		else
		{
			t_success = MCCefV8ValueConvertToString(p_context, t_val);
			if (t_success)
				t_success = t_dict->SetString(*i, t_val->GetStringValue());
		}
	}
	
	p_context->Exit();
	
	if (t_success)
		r_dict = t_dict;

	return t_success;
}

bool MCCefV8ListToList(CefRefPtr<CefV8Context> p_context, const CefV8ValueList &p_list, CefRefPtr<CefListValue> &r_list)
{
	bool t_success;
	t_success = true;
	
	p_context->Enter();
	
	CefRefPtr<CefListValue> t_list;
	if (t_success)
		t_list = CefListValue::Create();
	
	if (t_success)
		t_success = t_list->SetSize(p_list.size());
	
	for (CefV8ValueList::const_iterator i = p_list.begin(); t_success && i != p_list.end(); i++)
	{
		CefRefPtr<CefV8Value> t_val;
		t_val = *i;
		
		uint32_t t_index;
		t_index = i - p_list.begin();
		
		if (t_val->IsBool())
			t_success = t_list->SetBool(t_index, t_val->GetBoolValue());
		else if (t_val->IsInt())
			t_success = t_list->SetInt(t_index, t_val->GetIntValue());
		else if (t_val->IsUInt())
			t_success = t_list->SetInt(t_index, t_val->GetUIntValue());
		else if (t_val->IsDouble())
			t_success = t_list->SetDouble(t_index, t_val->GetDoubleValue());
		else if (t_val->IsString())
			t_success = t_list->SetString(t_index, t_val->GetStringValue());
		else if (t_val->IsArray())
		{
			CefRefPtr<CefListValue> t_list_val;
			t_success = MCCefV8ArrayToList(p_context, t_val, t_list_val);
			if (t_success)
				t_success = t_list->SetList(t_index, t_list_val);
		}
		else if (t_val->IsObject())
		{
			CefRefPtr<CefDictionaryValue> t_dict_val;
			t_success = MCCefV8ObjectToDictionary(p_context, t_val, t_dict_val);
			if (t_success)
				t_success = t_list->SetDictionary(t_index, t_dict_val);
		}
		else
		{
			t_success = MCCefV8ValueConvertToString(p_context, t_val);
			if (t_success)
				t_success = t_list->SetString(t_index, t_val->GetStringValue());
		}
	}
	
	p_context->Exit();
	
	if (t_success)
		r_list = t_list;

	return t_success;
}

bool MCCefHandleCallScript(CefRefPtr<CefBrowser> p_browser, const CefString &p_function_name, CefRefPtr<CefListValue> p_args, CefString &r_return_value)
{
	bool t_success;
	t_success = true;
	
	CefRefPtr<CefFrame> t_frame;
	t_frame = p_browser->GetMainFrame();
	
	CefRefPtr<CefV8Context> t_context;
	t_context = t_frame->GetV8Context();
	
	CefRefPtr<CefV8Value> t_function;
	CefV8ValueList t_args;
	
	CefRefPtr<CefV8Value> t_return_value;
	CefRefPtr<CefV8Exception> t_exception;
	
	t_success = t_context != NULL;
	
	if (t_success)
		t_success = t_context->Eval(p_function_name, "", 1, t_function, t_exception);

	if (t_success)
		t_success = MCCefListToV8List(t_context, p_args, t_args);
	
	if (t_success)
	{
		t_return_value = t_function->ExecuteFunctionWithContext(t_context, nullptr, t_args);
		t_success = t_return_value != NULL;
	}
	
	if (t_success && !t_return_value->IsString())
		t_success = MCCefV8ValueConvertToString(t_context, t_return_value);
	
	if (t_success)
		r_return_value = t_return_value->GetStringValue();
	
	return t_success;
}

//////////

class MCGetSelectedTextDOMVisitor : public CefDOMVisitor
{
private:
	CefString m_selected_text;
	
public:
	CefString GetSelectedText() { return m_selected_text; };
	
	void Visit(CefRefPtr<CefDOMDocument> p_document) override
	{
		if (p_document->HasSelection())
			m_selected_text = p_document->GetSelectionAsText();
	}
	
	IMPLEMENT_REFCOUNTING(MCGetSelectedTextDOMVisitor);
};

bool MCCefHandleGetSelectedText(CefRefPtr<CefBrowser> p_browser, CefString &r_return_value)
{
	bool t_success;
	t_success = true;
	
	MCGetSelectedTextDOMVisitor *t_dom_visitor;
	t_dom_visitor = new (nothrow) MCGetSelectedTextDOMVisitor();
	t_success = t_dom_visitor != nil;
	
	CefRefPtr<CefDOMVisitor> t_visitor_ref;
	t_visitor_ref = t_dom_visitor;
	
	if (t_success)
	{
		p_browser->GetMainFrame()->VisitDOM(t_visitor_ref);
		
		r_return_value = t_dom_visitor->GetSelectedText();
	}
	
	return t_success;
}

//////////

class MCGetTitleDOMVisitor : public CefDOMVisitor
{
private:
	CefString m_title;
	
public:
	CefString GetTitle() { return m_title; };
	
	void Visit(CefRefPtr<CefDOMDocument> p_dom) override
	{
		m_title = p_dom->GetTitle();
	}
	
	IMPLEMENT_REFCOUNTING(MCGetTitleDOMVisitor);
};

bool MCCefHandleGetTitle(CefRefPtr<CefBrowser> p_browser, CefString &r_return_value)
{
	bool t_success;
	t_success = true;
	
	MCGetTitleDOMVisitor *t_dom_visitor;
	t_dom_visitor = new (nothrow) MCGetTitleDOMVisitor();
	t_success = t_dom_visitor != nil;
	
	CefRefPtr<CefDOMVisitor> t_visitor_ref;
	t_visitor_ref = t_dom_visitor;
	
	if (t_success)
	{
		p_browser->GetMainFrame()->VisitDOM(t_visitor_ref);
		
		r_return_value = t_dom_visitor->GetTitle();
	}
	
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

bool MCCefSendStringResult(CefRefPtr<CefBrowser> p_browser, int p_request, bool p_success, const CefString &p_return_value)
{
	bool t_success;
	t_success = true;
	
	CefRefPtr<CefProcessMessage> t_message;
	t_message = CefProcessMessage::Create(MC_CEFMSG_RESULT);
	t_success = t_message != nil;
	
	if (t_success)
	{
		CefRefPtr<CefListValue> t_args;
		
		t_args = t_message->GetArgumentList();
		
		t_success = t_args->SetBool(0, p_success) &&
		t_args->SetString(1, p_return_value) &&
		t_args->SetInt(2, p_request);
	}
	
	if (t_success)
		t_success = MCCefSendProcessMessage(p_browser, PID_BROWSER, t_message);
	
	return t_success;
}

bool MCCefSendIntResult(CefRefPtr<CefBrowser> p_browser, int p_request, bool p_success, int p_return_value)
{
	bool t_success;
	t_success = true;
	
	CefRefPtr<CefProcessMessage> t_message;
	t_message = CefProcessMessage::Create(MC_CEFMSG_RESULT);
	t_success = t_message != nil;
	
	if (t_success)
	{
		CefRefPtr<CefListValue> t_args;
		
		t_args = t_message->GetArgumentList();
		
		t_success = t_args->SetBool(0, p_success) &&
		t_args->SetInt(1, p_return_value) &&
		t_args->SetInt(2, p_request);
	}
	
	if (t_success)
		t_success = MCCefSendProcessMessage(p_browser, PID_BROWSER, t_message);
	
	return t_success;
}

bool MCCefSendHandlerMessage(CefRefPtr<CefBrowser> p_browser, const CefString &p_handler, const CefV8ValueList &p_args)
{
	bool t_success;
	t_success = true;
	
	CefRefPtr<CefProcessMessage> t_message;
	t_message = CefProcessMessage::Create(MC_CEFMSG_JS_HANDLER);
	t_success = t_message != nil;
	
	if (t_success)
	{
		CefRefPtr<CefListValue> t_args;
		
		t_args = t_message->GetArgumentList();
		
		t_success = t_args->SetString(0, p_handler);
		
		CefRefPtr<CefListValue> t_params;
		if (t_success)
			t_success = MCCefV8ListToList(CefV8Context::GetCurrentContext(), p_args, t_params);
		
		if (t_success)
			t_success = t_args->SetList(1, t_params);
	}
	
	if (t_success)
		t_success = MCCefSendProcessMessageFromScript(CefV8Context::GetCurrentContext(), PID_BROWSER, t_message);
	
	return t_success;
}

class MCCefLCFuncHandler : public CefV8Handler
{
private:
	CefString m_name;
	
public:
	MCCefLCFuncHandler(const CefString &p_name)
	{
		m_name = p_name;
	}
	
	virtual bool Execute(const CefString &p_name, CefRefPtr<CefV8Value> p_object, const CefV8ValueList &p_args, CefRefPtr<CefV8Value> &r_retval, CefString &r_exception) override
	{
		if (p_name == m_name)
		{
			/* UNCHECKED */ MCCefSendHandlerMessage(CefV8Context::GetCurrentContext()->GetBrowser(), m_name, p_args);
			
			r_retval = CefV8Value::CreateNull();
			
			return true;
		}
		
		return false;
	}
	
	IMPLEMENT_REFCOUNTING(MCCefLCFuncHandler);
};

#if defined(TARGET_PLATFORM_LINUX)
// OXT-Beyond: the page's mousedown listener (MCCefRenderApp::OnContextCreated)
class MCCefTakeFocusHandler : public CefV8Handler
{
public:
	virtual bool Execute(const CefString &p_name, CefRefPtr<CefV8Value> p_object, const CefV8ValueList &p_args, CefRefPtr<CefV8Value> &r_retval, CefString &r_exception) override
	{
		CefRefPtr<CefV8Context> t_context;
		t_context = CefV8Context::GetCurrentContext();
		
		if (t_context != nil)
		{
			CefRefPtr<CefProcessMessage> t_message;
			t_message = CefProcessMessage::Create(MC_CEFMSG_TAKE_FOCUS);
			if (t_message != nil)
				/* UNCHECKED */ MCCefSendProcessMessageFromScript(t_context, PID_BROWSER, t_message);
		}
		
		r_retval = CefV8Value::CreateUndefined();
		return true;
	}
	
	IMPLEMENT_REFCOUNTING(MCCefTakeFocusHandler);
};
#endif

class MCCefRenderApp : public CefApp, CefRenderProcessHandler
{
public:
	virtual CefRefPtr<CefRenderProcessHandler> GetRenderProcessHandler() override { return this; }
	
	// OXT-Beyond: [[ CEF 156 ]] A page's liveCode object (its JavaScript
	// handlers, the javascriptHandlers of the widget) came only with the
	// handler list the browser process sends when a page starts to load
	// (OnLoadStart in libbrowser_cef.cpp). With CEF 156 that message can
	// reach the render process before the new document has its script
	// context, and is then put into the document being replaced, or reach
	// the process of the page before when the new page is of another site:
	// on Windows, rarely, a page and the Dictionary never had liveCode at
	// all. The render process now keeps the last list it was sent for each
	// browser and gives every new main-frame document its liveCode object
	// before the page's own script runs; a process that has no list yet asks
	// the browser process for it. The object is as the message makes it (the
	// same handlers, read-only), and the message still replaces it as before.
	virtual void OnContextCreated(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefFrame> p_frame, CefRefPtr<CefV8Context> p_context) override
	{
#if defined(TARGET_PLATFORM_LINUX)
		AddTakeFocusListener(p_context);
#endif
		
		if (p_browser == nil || p_frame == nil || !p_frame->IsMain())
			return;
		
		std::map<int, CefRefPtr<CefListValue> >::const_iterator t_known;
		t_known = m_handler_lists.find(p_browser->GetIdentifier());
		if (t_known != m_handler_lists.end())
		{
			/* UNCHECKED */ InstallLiveCodeHandlers(p_browser, p_context, t_known->second);
			return;
		}
		
		CefRefPtr<CefProcessMessage> t_message;
		t_message = CefProcessMessage::Create(MC_CEFMSG_GET_JS_HANDLER_LIST);
		if (t_message != nil && p_frame->IsValid())
			p_frame->SendProcessMessage(PID_BROWSER, t_message);
	}
	
	virtual void OnBrowserDestroyed(CefRefPtr<CefBrowser> p_browser) override
	{
		if (p_browser != nil)
			m_handler_lists.erase(p_browser->GetIdentifier());
	}
	
#if defined(TARGET_PLATFORM_LINUX)
	// OXT-Beyond: on Linux the browser's window took the X input focus when it
	// was clicked only under some window managers (xfwm4), so under openbox,
	// Mutter (GNOME, X11 or Xwayland) and others the keys stayed with the
	// stack, and nothing could be typed into a page (the Dictionary's search
	// field). A click into a page, in each of its frames, now asks the browser
	// process to give the browser the focus (MC_CEFMSG_TAKE_FOCUS). The
	// listener is added to the window before any script of the page runs, in
	// the capture phase, so a page cannot stop it; it does nothing to the
	// event itself. Only a click: a page that focuses one of its fields as it
	// loads does not take the keyboard (OnSetFocus in libbrowser_cef.cpp).
	void AddTakeFocusListener(CefRefPtr<CefV8Context> p_context)
	{
		CefRefPtr<CefV8Value> t_window;
		t_window = p_context->GetGlobal();
		if (t_window == nil)
			return;
		
		CefRefPtr<CefV8Value> t_add_listener;
		t_add_listener = t_window->GetValue("addEventListener");
		if (t_add_listener == nil || !t_add_listener->IsFunction())
			return;
		
		CefRefPtr<CefV8Handler> t_handler;
		t_handler = new (nothrow) MCCefTakeFocusHandler();
		if (t_handler == nil)
			return;
		
		CefRefPtr<CefV8Value> t_listener;
		t_listener = CefV8Value::CreateFunction("oxtTakeFocus", t_handler);
		if (t_listener == nil)
			return;
		
		CefV8ValueList t_args;
		t_args.push_back(CefV8Value::CreateString("mousedown"));
		t_args.push_back(t_listener);
		t_args.push_back(CefV8Value::CreateBool(true));
		
		/* UNCHECKED */ t_add_listener->ExecuteFunction(t_window, t_args);
	}
#endif
	
	virtual void OnBeforeCommandLineProcessing(const CefString &p_process_type, CefRefPtr<CefCommandLine> p_command_line) override
	{
		// Turn on hi-dpi support if enabled by command-line switch
		if (p_command_line->HasSwitch(MC_CEF_HIDPI_SWITCH))
			MCCefPlatformEnableHiDPI();
	}

	// RenderProcessHandler interface
	virtual bool OnProcessMessageReceived(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefFrame> p_frame, CefProcessId p_source_process, CefRefPtr<CefProcessMessage> p_message) override
	{
		CefString t_message_name;
		t_message_name = p_message->GetName();
		
		if (t_message_name == MC_CEFMSG_EXECUTE_SCRIPT)
		{
			bool t_success;
			CefRefPtr<CefV8Value> t_return_value;
			
			t_success = MCCefHandleExecuteScript(p_browser, p_message->GetArgumentList()->GetString(0), t_return_value);
			
			if (t_success && t_return_value->IsInt())
			{
				/* UNCHECKED */ MCCefSendIntResult(p_browser, GetRequestNumber(p_message), t_success, t_return_value->GetIntValue());
				return true;
			}
			
			CefString t_return_string;
			if (t_success)
				t_success = MCCefV8ValueConvertToString(p_browser->GetMainFrame()->GetV8Context(), t_return_value);
			
			if (t_success)
				t_return_string = t_return_value->GetStringValue();
			/* UNCHECKED */ MCCefSendStringResult(p_browser, GetRequestNumber(p_message), t_success, t_return_string);
			
			return true;
		}
		else if (t_message_name == MC_CEFMSG_CALL_SCRIPT)
		{
			bool t_success;
			CefString t_return_value;
			
			CefRefPtr<CefListValue> t_args_list;
			t_args_list = p_message->GetArgumentList();
			t_success = MCCefHandleCallScript(p_browser, t_args_list->GetString(0), t_args_list->GetList(1), t_return_value);
			
			/* UNCHECKED */ MCCefSendStringResult(p_browser, GetRequestNumber(p_message), t_success, t_return_value);
			
			return true;
		}
		else if (t_message_name == MC_CEFMSG_GET_SELECTED_TEXT)
		{
			bool t_success;
			CefString t_return_value;
			
			t_success = MCCefHandleGetSelectedText(p_browser, t_return_value);
			
			/* UNCHECKED */ MCCefSendStringResult(p_browser, GetRequestNumber(p_message), t_success, t_return_value);
			
			return true;
		}
		else if (t_message_name == MC_CEFMSG_GET_TITLE)
		{
			bool t_success;
			CefString t_return_value;
			
			t_success = MCCefHandleGetTitle(p_browser, t_return_value);
			
			/* UNCHECKED */ MCCefSendStringResult(p_browser, GetRequestNumber(p_message), t_success, t_return_value);
			
			return true;
		}
		else if (t_message_name == MC_CEFMSG_SET_JS_HANDLER_LIST)
		{
			bool t_success;
			
			t_success = SetLiveCodeHandlers(p_browser, p_message->GetArgumentList()->GetList(0));
			
			/* UNCHECKED */
			
			return true;
		}
		else
			return CefRenderProcessHandler::OnProcessMessageReceived(p_browser, p_frame, p_source_process, p_message);
	}
	
private:
	// The number the answer to a request brings back: its last argument
	static int GetRequestNumber(CefRefPtr<CefProcessMessage> p_message)
	{
		CefRefPtr<CefListValue> t_args;
		t_args = p_message->GetArgumentList();
		return t_args->GetInt(t_args->GetSize() - 1);
	}
	
	bool GetV8Context(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefV8Context> &r_context)
	{
		CefRefPtr<CefFrame> t_frame;
		t_frame = p_browser->GetMainFrame();
		
		if (t_frame == nil)
			return false;
		
		CefRefPtr<CefV8Context> t_context;
		t_context = t_frame->GetV8Context();
		
		if (t_context == nil)
			return false;
		
		r_context = t_context;
		
		return true;
	}
	
	bool GetLiveCodeGlobalObj(CefRefPtr<CefV8Context> p_context, CefRefPtr<CefV8Value> &r_global_obj)
	{
		CefString t_obj_name("liveCode");
		
		bool t_success;
		t_success = true;
		
		CefRefPtr<CefV8Value> t_global;
		t_global = p_context->GetGlobal();
		
		t_success = t_global != nil;
		
		CefRefPtr<CefV8Value> t_obj;
		
		if (t_success)
		{
			if (t_global->HasValue(t_obj_name))
			{
				t_obj = t_global->GetValue(t_obj_name);
				t_success = t_obj != nil;
			}
			else
			{
				t_obj = CefV8Value::CreateObject(nullptr, nullptr);
				t_success = t_obj != nil;
				
				if (t_success)
					t_success = t_global->SetValue(t_obj_name, t_obj, V8_PROPERTY_ATTRIBUTE_READONLY);
			}
		}
		
		if (t_success)
			r_global_obj = t_obj;
		
		return t_success;
	}
	
	bool DeleteLiveCodeGlobalObj(CefRefPtr<CefV8Context> p_context)
	{
		CefString t_obj_name("liveCode");
		
		bool t_success;
		t_success = true;
		
		CefRefPtr<CefV8Value> t_global;
		t_global = p_context->GetGlobal();
		
		t_success = t_global != nil;
		
		if (t_success)
		{
			if (t_global->HasValue(t_obj_name))
				t_success = t_global->DeleteValue(t_obj_name);
		}
		
		return t_success;
	}
	
	bool AddHandler(CefRefPtr<CefV8Value> p_container, const CefString &p_name)
	{
		bool t_success;
		t_success = true;
		
		if (!p_container->HasValue(p_name))
		{
			CefRefPtr<CefV8Handler> t_handler;
			t_success = nil != (t_handler = new (nothrow) MCCefLCFuncHandler(p_name));
			
			CefRefPtr<CefV8Value> t_func;
			if (t_success)
				t_success = nil != (t_func = CefV8Value::CreateFunction(p_name, t_handler));
			
			if (t_success)
				t_success = p_container->SetValue(p_name, t_func, V8_PROPERTY_ATTRIBUTE_NONE);
		}
		
		return t_success;
	}
	
	bool AddHandlerList(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefV8Value> p_container, CefRefPtr<CefListValue> p_list)
	{
		if (p_list == nil)
			return true;
		
		size_t t_size;
		t_size = p_list->GetSize();
		
		for (uint32_t i = 0; i < t_size; i++)
		{
			if (p_list->GetType(i) != VTYPE_STRING)
				return false;
			if (p_list->GetString(i).empty())
				return false;
			if (!AddHandler(p_container, p_list->GetString(i)))
				return false;
		}
		
		return true;
	}
	
	bool SetLiveCodeHandlers(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefListValue> p_handlers)
	{
		// OXT-Beyond: kept for the documents the main frame has next (see
		// OnContextCreated)
		if (p_browser != nil)
		{
			CefRefPtr<CefListValue> t_kept;
			if (p_handlers != nil)
				t_kept = p_handlers->Copy();
			else
				t_kept = CefListValue::Create();
			if (t_kept != nil)
				m_handler_lists[p_browser->GetIdentifier()] = t_kept;
		}
		
		CefRefPtr<CefV8Context> t_context;
		if (!GetV8Context(p_browser, t_context))
			return false;
		
		return InstallLiveCodeHandlers(p_browser, t_context, p_handlers);
	}
	
	// The page's liveCode object, made anew with the handlers of the list
	bool InstallLiveCodeHandlers(CefRefPtr<CefBrowser> p_browser, CefRefPtr<CefV8Context> p_context, CefRefPtr<CefListValue> p_handlers)
	{
		bool t_success;
		t_success = p_context != nil;
		
		bool t_entered;
		t_entered = false;
		
		if (t_success)
			t_success = t_entered = p_context->Enter();
		
		if (t_success)
			t_success = DeleteLiveCodeGlobalObj(p_context);
		
		CefRefPtr<CefV8Value> t_livecode_obj;
		if (t_success)
			t_success = GetLiveCodeGlobalObj(p_context, t_livecode_obj);
		
		// Add new handlers
		if (t_success)
			if (p_handlers != nil && p_handlers->GetSize() > 0)
				t_success = AddHandlerList(p_browser, t_livecode_obj, p_handlers);
		
		if (t_entered)
			p_context->Exit();
		
		return t_success;
	}
	
	
	// OXT-Beyond: the last handler list each browser's main frame was sent
	// in this render process, by browser identifier (OnContextCreated). Only
	// the render process's main thread uses it.
	std::map<int, CefRefPtr<CefListValue> > m_handler_lists;
	
	IMPLEMENT_REFCOUNTING(MCCefRenderApp);
};

////////////////////////////////////////////////////////////////////////////////

// IM-2014-03-13: [[ revBrowserCEF ]] create the app handler
bool MCCefCreateApp(CefRefPtr<CefApp> &r_app)
{
	MCCefRenderApp *t_app;
	t_app = new (nothrow) MCCefRenderApp();
	
	if (t_app == nil)
	{
		//MCLog("failed to create app", nil);
		return false;
	}
	
	r_app = t_app;
	
	return true;
}
