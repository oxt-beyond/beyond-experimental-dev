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
   Seth Morrow (2026-2027); its Git history and CHANGELOG.md say what
   changed. */

#include <core.h>
#include <jni.h>

#include "libbrowser_internal.h"

////////////////////////////////////////////////////////////////////////////////

#define LIBBROWSER_DUMMY_URL "http://libbrowser_dummy_url/"

////////////////////////////////////////////////////////////////////////////////

bool OXTAndroidWebViewBrowserFactoryCreate(OXTBrowserFactoryRef &r_factory);

OXTBrowserFactoryMap kOXTBrowserFactoryMap[] =
{
	{ "WebView", nil, OXTAndroidWebViewBrowserFactoryCreate },
	{ nil, nil, nil },
};

OXTBrowserFactoryMap* s_factory_list = kOXTBrowserFactoryMap;

////////////////////////////////////////////////////////////////////////////////

#include <sys/time.h>

double OXTBrowserTimeInSeconds()
{
	struct timezone tz;
	struct timeval tv;

	gettimeofday(&tv, &tz);
	return tv.tv_sec + (double)tv.tv_usec / 1000000.0;
}

bool OXTBrowserJavaStringToUtf8String(JNIEnv* env, jstring p_java_string, char *&r_utf8_string)
{
    bool t_success = true;
    
    const char *t_utf8_string = nil;
    
    if (p_java_string == nil)
    {
		r_utf8_string = nil;
		return true;
	}
	
	// (Java has an error of its own pending where there is no memory for it)
	t_success = nil != (t_utf8_string = env -> GetStringUTFChars(p_java_string, NULL));
	if (!t_success)
		env -> ExceptionClear();
    
    if (t_success)
    {
		t_success = OXTCStringCloneSubstring(t_utf8_string, env -> GetStringUTFLength(p_java_string), r_utf8_string);
        env -> ReleaseStringUTFChars(p_java_string, t_utf8_string);
    }
    
    return t_success;
}

class OXTBrowserJavaConverter
{
public:
	OXTBrowserJavaConverter(JNIEnv *p_env) : m_env(p_env)
	{
		m_boolean_class = nil;
		m_boolean_value_method = nil;

		m_integer_class = nil;
		m_integer_value_method = nil;

		m_double_class = nil;
		m_double_value_method = nil;

		m_string_class = nil;
		
		m_jsonarray_class = nil;
		m_jsonarray_length_method = nil;
		m_jsonarray_get_method = nil;
		
		m_jsonobject_class = nil;
		m_jsonobject_names_method = nil;
		m_jsonobject_get_method = nil;
	}
	
	~OXTBrowserJavaConverter()
	{
	}
	
	bool IsBoolean(jobject p_obj)
	{
		if (!InitBoolean())
			return false;
		
		return m_env->IsInstanceOf(p_obj, m_boolean_class);
	}
	
	bool IsInteger(jobject p_obj)
	{
		if (!InitInteger())
			return false;
		
		return m_env->IsInstanceOf(p_obj, m_integer_class);
	}
	
	bool IsDouble(jobject p_obj)
	{
		if (!InitDouble())
			return false;
		
		return m_env->IsInstanceOf(p_obj, m_double_class);
	}
	
	bool IsString(jobject p_obj)
	{
		if (!InitString())
			return false;
		
		return m_env->IsInstanceOf(p_obj, m_string_class);
	}
	
	bool IsJSONArray(jobject p_obj)
	{
		if (!InitJSONArray())
			return false;
		
		return m_env->IsInstanceOf(p_obj, m_jsonarray_class);
	}
	
	bool IsJSONObject(jobject p_obj)
	{
		if (!InitJSONObject())
			return false;
		
		return m_env->IsInstanceOf(p_obj, m_jsonobject_class);
	}
	
	bool GetBooleanValue(jobject p_obj, bool &r_value)
	{
		if (!InitBoolean())
			return false;
		
		r_value = m_env->CallBooleanMethod(p_obj, m_boolean_value_method);
		return true;
	}
	
	bool GetIntegerValue(jobject p_obj, int &r_value)
	{
		if (!InitInteger())
			return false;
		
		r_value = m_env->CallIntMethod(p_obj, m_integer_value_method);
		return true;
	}
	
	bool GetDoubleValue(jobject p_obj, double &r_value)
	{
		if (!InitDouble())
			return false;
		
		r_value = m_env->CallDoubleMethod(p_obj, m_double_value_method);
		return true;
	}
	
	bool GetStringValue(jstring p_string, char *&r_string)
	{
		return OXTBrowserJavaStringToUtf8String(m_env, p_string, r_string);
	}
	
	bool GetBrowserValue(jobject p_obj, OXTBrowserValue &r_value)
	{
		bool t_success;
		t_success = true;
		
		if (IsBoolean(p_obj))
		{
			bool t_val;
			t_success = GetBooleanValue(p_obj, t_val);
			
			if (t_success)
				t_success = OXTBrowserValueSetBoolean(r_value, t_val);
		}
		else if (IsInteger(p_obj))
		{
			int t_val;
			t_success = GetIntegerValue(p_obj, t_val);
			
			if (t_success)
				t_success = OXTBrowserValueSetInteger(r_value, t_val);
		}
		else if (IsDouble(p_obj))
		{
			double t_val;
			t_success = GetDoubleValue(p_obj, t_val);
			
			if (t_success)
				t_success = OXTBrowserValueSetDouble(r_value, t_val);
		}
		else if (IsString(p_obj))
		{
			OXTBrowserAutoString t_val;
			t_success = GetStringValue((jstring)p_obj, &t_val) &&
				OXTBrowserValueSetUTF8String(r_value, *t_val);
		}
		else if (IsJSONArray(p_obj))
		{
			OXTBrowserAutoList t_val;
			t_success = GetJSONArrayValue(p_obj, &t_val) &&
				OXTBrowserValueSetList(r_value, *t_val);
		}
		else if (IsJSONObject(p_obj))
		{
			OXTBrowserAutoDictionary t_val;
			t_success = GetJSONObjectValue(p_obj, &t_val) &&
				OXTBrowserValueSetDictionary(r_value, *t_val);
		}
		else
		{
			OXTLog("Convert: unhandled object class: %p", p_obj);
			OXTBrowserValueClear(r_value);
		}
		
		return t_success;
	}
	
	bool GetJSONArrayLength(jobject p_array, uint32_t &r_length)
	{
		if (!InitJSONArray())
			return false;
		
		r_length = m_env->CallIntMethod(p_array, m_jsonarray_length_method);
		return true;
	}
	
	bool GetJSONArrayElement(jobject p_array, uint32_t p_index, jobject &r_element)
	{
		if (!InitJSONArray())
			return false;
		
		r_element = m_env->CallObjectMethod(p_array, m_jsonarray_get_method, (int)p_index);
		return true;
	}
	
	bool GetJSONArrayValue(jobject p_array, OXTBrowserListRef &r_list)
	{
		if (!InitJSONArray())
			return  false;
		
		bool t_success;
		t_success = true;
		
		uint32_t t_size;
		if (t_success)
			t_success = GetJSONArrayLength(p_array, t_size);

		OXTBrowserAutoList t_list;
		
		if (t_success)
			t_success = OXTBrowserListCreate(&t_list, t_size);
		
		for (uint32_t i = 0; t_success && i < t_size; i++)
		{
			OXTBrowserAutoValue t_value;
			
			jobject t_obj;
			t_obj = nil;
			
			t_success = GetJSONArrayElement(p_array, i, t_obj);
			
			if (t_success)
				t_success = GetBrowserValue(t_obj, t_value);
			
			if (t_success)
				t_success = OXTBrowserListSetValue(*t_list, i, t_value);
			
			if (t_obj != nil)
				m_env->DeleteLocalRef(t_obj);
		}
		
		if (t_success)
			r_list = t_list.Take();
			
		return t_success;
	}
	
	bool GetJSONObjectNames(jobject p_object, jobject &r_names_array)
	{
		if (!InitJSONObject())
			return false;
		
		r_names_array = m_env->CallObjectMethod(p_object, m_jsonobject_names_method);
		return true;
	}
	
	bool GetJSONObjectElement(jobject p_object, jstring p_key, jobject &r_element)
	{
		if (!InitJSONObject())
			return false;
		
		r_element = m_env->CallObjectMethod(p_object, m_jsonobject_get_method, p_key);
		return true;
	}
	
	bool GetJSONObjectValue(jobject p_object, OXTBrowserDictionaryRef &r_dict)
	{
		if (!InitJSONObject())
			return true;
		
		bool t_success;
		t_success = true;
		
		jobject t_names;
		t_names = nil;
		if (t_success)
			t_success = GetJSONObjectNames(p_object, t_names);
		
		// (No names is no error)
		uint32_t t_size;
		t_size = 0;
		if (t_success && t_names != nil)
			t_success = GetJSONArrayLength(t_names, t_size);

		OXTBrowserAutoDictionary t_dict;
		
		if (t_success)
			t_success = OXTBrowserDictionaryCreate(&t_dict, t_size);
		
		for (uint32_t i = 0; t_success && i < t_size; i++)
		{
			OXTBrowserAutoValue t_value;
			
			jstring t_key;
			t_key = nil;
			
			if (t_success)
				t_success = GetJSONArrayElement(t_names, i, (jobject&)t_key);
			
			OXTBrowserAutoString t_key_string;
			if (t_success)
				t_success = GetStringValue(t_key, &t_key_string);
			
			jobject t_obj;
			t_obj = nil;
			if (t_success)
				t_success = GetJSONObjectElement(p_object, t_key, t_obj);
			
			if (t_success)
				t_success = GetBrowserValue(t_obj, t_value);
			
			if (t_success)
				t_success = OXTBrowserDictionarySetValue(*t_dict, *t_key_string, t_value);
			
			if (t_key != nil)
				m_env->DeleteLocalRef(t_key);
			
			if (t_obj != nil)
				m_env->DeleteLocalRef(t_obj);
		}
		
		if (t_names != nil)
			m_env->DeleteLocalRef(t_names);
		
		if (t_success)
			r_dict = t_dict.Take();
			
		return t_success;
	}
	
private:
	bool InitClass(const char *p_class, jclass &r_class)
	{
		if (m_env == nil)
			return false;

		jclass t_class;
		t_class = nil;
		
		t_class = m_env->FindClass(p_class);
		if (t_class == nil)
			return false;
		
		r_class = t_class;
		return true;
	}
	
	bool InitMethod(jclass p_class, const char *p_method, const char *p_signature, jmethodID &r_method)
	{
		if (m_env == nil || p_class == nil)
			return false;

		jmethodID t_method;
		t_method = nil;
		
		t_method = m_env->GetMethodID(p_class, p_method, p_signature);
		if (t_method == nil)
			return false;
		
		r_method = t_method;
		return true;
	}
	
	bool InitBoolean()
	{
		if (m_boolean_class == nil && !InitClass("java/lang/Boolean", m_boolean_class))
			return false;
		
		if (m_boolean_value_method == nil && !InitMethod(m_boolean_class, "booleanValue", "()Z", m_boolean_value_method))
			return false;
		
		return true;
	}
	
	bool InitInteger()
	{
		if (m_integer_class == nil && !InitClass("java/lang/Integer", m_integer_class))
			return false;
		
		if (m_integer_value_method == nil && !InitMethod(m_integer_class, "intValue", "()I", m_integer_value_method))
			return false;
		
		return true;
	}
	
	bool InitDouble()
	{
		if (m_double_class == nil && !InitClass("java/lang/Double", m_double_class))
			return false;
		
		if (m_double_value_method == nil && !InitMethod(m_double_class, "doubleValue", "()D", m_double_value_method))
			return false;
		
		return true;
	}
	
	bool InitString()
	{
		if (m_string_class == nil && !InitClass("java/lang/String", m_string_class))
			return false;
		
		return true;
	}
	
	bool InitJSONArray()
	{
		if (m_jsonarray_class == nil && !InitClass("org/json/JSONArray", m_jsonarray_class))
			return false;
		
		if (m_jsonarray_length_method == nil && !InitMethod(m_jsonarray_class, "length", "()I", m_jsonarray_length_method))
			return false;
		
		if (m_jsonarray_get_method == nil && !InitMethod(m_jsonarray_class, "get", "(I)Ljava/lang/Object;", m_jsonarray_get_method))
			return false;
		
		return true;
	}
	
	bool InitJSONObject()
	{
		if (m_jsonobject_class == nil && !InitClass("org/json/JSONObject", m_jsonobject_class))
			return false;
		
		if (m_jsonobject_names_method == nil && !InitMethod(m_jsonobject_class, "names", "()Lorg/json/JSONArray;", m_jsonobject_names_method))
			return false;
		
		if (m_jsonobject_get_method == nil && !InitMethod(m_jsonobject_class, "get", "(Ljava/lang/String;)Ljava/lang/Object;", m_jsonobject_get_method))
			return false;
		
		return true;
	}
	
	jclass m_boolean_class;
	jmethodID m_boolean_value_method;

	jclass m_integer_class;
	jmethodID m_integer_value_method;

	jclass m_double_class;
	jmethodID m_double_value_method;

	jclass m_string_class;

	jclass m_jsonarray_class;
	jmethodID m_jsonarray_length_method;
	jmethodID m_jsonarray_get_method;
	
	jclass m_jsonobject_class;
	jmethodID m_jsonobject_names_method;
	jmethodID m_jsonobject_get_method;
	
	JNIEnv *m_env;
};

bool OXTBrowserJavaJSONArrayToOXTBrowserList(JNIEnv *env, jobject p_array, OXTBrowserListRef &r_list)
{
	OXTBrowserJavaConverter t_converter(env);
	
	return t_converter.GetJSONArrayValue(p_array, r_list);
}

////////////////////////////////////////////////////////////////////////////////

extern void OXTAndroidObjectRemoteCall(jobject p_object, const char *p_method, const char *p_signature, void *p_return_value, ...);
extern void OXTAndroidStaticRemoteCall(const char *p_class_name, const char *p_method, const char *p_signature, void *p_return_value, ...);
extern JNIEnv *OXTJavaGetThreadEnv();

class OXTAndroidWebViewBrowser : public OXTBrowserBase
{
private:
	jobject m_view;
	
	// The script that the page runs, until it has answered
	OXTBrowserAutoString m_js_tag;
	OXTBrowserAutoString m_js_result;

public:
	OXTAndroidWebViewBrowser() : m_view(nil)
	{
		OXTBrowserBase::BrowserListAdd(this);
	}
	
	~OXTAndroidWebViewBrowser()
	{
		OXTBrowserBase::BrowserListRemove(this);
		
		if (m_view != nil)
		{
			JNIEnv *env;
			env = OXTJavaGetThreadEnv();
			
			env->DeleteGlobalRef(m_view);
		}
	}
	
	bool Init()
	{
		jobject t_view;
		t_view = nil;
		
		OXTAndroidStaticRemoteCall("com/runrev/android/libraries/LibBrowser", "createBrowserView", "o", &t_view);
		
		if (t_view == nil)
			return false;
		
		m_view = t_view;
		
		return true;
	}
	
	virtual void *GetNativeLayer()
	{
		return m_view;
	}
	
	virtual bool GetRect(OXTBrowserRect &r_rect)
	{
		// TODO - implement (not needed when used with native layers)
		return false;
	}
	
	virtual bool SetRect(const OXTBrowserRect &p_rect)
	{
		// TODO - implement (not needed when used with native layers)
		return false;
	}
	
	virtual bool GetBoolProperty(OXTBrowserProperty p_property, bool &r_value)
	{
		switch (p_property)
		{
			case kOXTBrowserVerticalScrollbarEnabled:
				return GetVerticalScrollbarEnabled(r_value);
				
			case kOXTBrowserHorizontalScrollbarEnabled:
				return GetHorizontalScrollbarEnabled(r_value);
			
			case kOXTBrowserIsSecure:
				return GetIsSecure(r_value);

			case kOXTBrowserAllowUserInteraction:
				return GetAllowUserInteraction(r_value);

			default:
				break;
		}
		
		return true;
	}
	
	virtual bool SetBoolProperty(OXTBrowserProperty p_property, bool p_value)
	{
		switch (p_property)
		{
			case kOXTBrowserVerticalScrollbarEnabled:
				return SetVerticalScrollbarEnabled(p_value);
			
			case kOXTBrowserHorizontalScrollbarEnabled:
				return SetHorizontalScrollbarEnabled(p_value);

			case kOXTBrowserAllowUserInteraction:
				return SetAllowUserInteraction(p_value);

			default:
				break;
		}
		
		return true;
	}
	
	virtual bool GetStringProperty(OXTBrowserProperty p_property, char *&r_utf8_string)
	{
		switch (p_property)
		{
			case kOXTBrowserURL:
				return GetUrl(r_utf8_string);
			
			case kOXTBrowserUserAgent:
				return GetUserAgent(r_utf8_string);
				
			case kOXTBrowserJavaScriptHandlers:
				return GetJavaScriptHandlers(r_utf8_string);
				
			case kOXTBrowserHTMLText:
				return GetHTMLText(r_utf8_string);
				
			default:
				break;
		}
		
		return true;
	}
	
	virtual bool SetStringProperty(OXTBrowserProperty p_property, const char *p_utf8_string)
	{
		switch (p_property)
		{
			case kOXTBrowserUserAgent:
				return SetUserAgent(p_utf8_string);
			
			case kOXTBrowserJavaScriptHandlers:
				return SetJavaScriptHandlers(p_utf8_string);
				
			case kOXTBrowserHTMLText:
				return SetHTMLText(p_utf8_string);
				
			default:
				break;
		}
		
		return true;
	}
	
	virtual bool SetIntegerProperty(OXTBrowserProperty p_property, int32_t p_value)
	{
		switch (p_property)
		{
			default:
				break;
		}
		
		return true;
	}

	virtual bool GetIntegerProperty(OXTBrowserProperty p_property, int32_t &r_value)
	{
		switch (p_property)
		{
			default:
				break;
		}
		
		return true;
	}

	virtual bool GoBack()
	{
		OXTAndroidObjectRemoteCall(m_view, "goBack", "vi", nil, 1);
		return true;
	}
	
	virtual bool GoForward()
	{
		OXTAndroidObjectRemoteCall(m_view, "goForward", "vi", nil, 1);
		return true;
	}
	
	virtual bool GoToURL(const char *p_url)
	{
		OXTAndroidObjectRemoteCall(m_view, "setUrl", "vt", nil, p_url);
		return true;
	}
	
	virtual bool LoadHTMLText(const char *p_htmltext, const char *p_base_url)
	{
		OXTAndroidObjectRemoteCall(m_view, "loadHtml", "vtt", nil, p_base_url, p_htmltext);
		return true;
	}

	virtual bool StopLoading(void)
	{
		OXTAndroidObjectRemoteCall(m_view, "stopLoading", "v", nil);
		return true;
	}
	
	virtual bool Reload(void)
	{
		OXTAndroidObjectRemoteCall(m_view, "reload", "v", nil);
		return true;
	}
	
	virtual bool EvaluateJavaScript(const char *p_script, char *&r_result)
	{
		if (*m_js_tag != nil)
			return false;
			
		char *t_js_tag;
		t_js_tag = nil;
		OXTAndroidObjectRemoteCall(m_view, "executeJavaScript", "tt", &t_js_tag, p_script);
		&m_js_tag = t_js_tag;
		
		// wait for result, timeout after 30 seconds    
		double t_current_time = OXTBrowserTimeInSeconds();
		double t_timeout = t_current_time + 30.0;
		
		while (*m_js_tag != nil && t_current_time < t_timeout)
		{
			OXTBrowserRunloopWait();
			t_current_time = OXTBrowserTimeInSeconds();
		}
		
		if (*m_js_tag != nil)
		{
			// timeout
			m_js_tag.Clear();
			return false;
		}
		
		r_result = m_js_result.Take();
		
		return true;
	}
	
	void SetJavaScriptResult(const char *p_tag, const char *p_result)
	{
		if (p_tag != nil && *m_js_tag != nil && OXTCStringEqual(*m_js_tag, p_tag))
		{
			m_js_tag.Clear();
			if (!OXTCStringClone(p_result, &m_js_result))
				OXTBrowserTellNoMemory();
			
			OXTBrowserRunloopBreakWait();
		}
	}
	
	//////////
	
private:
	bool GetVerticalScrollbarEnabled(bool &r_value)
	{
		OXTAndroidObjectRemoteCall(m_view, "getVerticalScrollbarEnabled", "b", &r_value);
		return true;
	}
	
	bool SetVerticalScrollbarEnabled(bool p_value)
	{
		OXTAndroidObjectRemoteCall(m_view, "setVerticalScrollbarEnabled", "vb", nil, p_value);
		return true;
	}
	
	bool GetHorizontalScrollbarEnabled(bool &r_value)
	{
		OXTAndroidObjectRemoteCall(m_view, "getHorizontalScrollbarEnabled", "b", &r_value);
		return true;
	}
	
	bool SetHorizontalScrollbarEnabled(bool p_value)
	{
		OXTAndroidObjectRemoteCall(m_view, "setHorizontalScrollbarEnabled", "vb", nil, p_value);
		return true;
	}
	
	bool GetUrl(char *&r_utf8_string)
	{
		char *t_url;
		t_url = nil;
		
		OXTAndroidObjectRemoteCall(m_view, "getUrl", "t", &t_url);
		if (t_url == nil)
			return OXTCStringClone("", r_utf8_string);
			
		r_utf8_string = t_url;
		return true;
	}
	
	bool GetHTMLText(char *&r_htmltext)
	{
		return EvaluateJavaScript("document.documentElement.outerHTML", r_htmltext);
	}
	
	bool SetHTMLText(const char *p_utf8_string)
	{
		return LoadHTMLText(p_utf8_string, LIBBROWSER_DUMMY_URL);
	}
	
	bool GetUserAgent(char *&r_useragent)
	{
		char *t_useragent;
		t_useragent = nil;
		OXTAndroidObjectRemoteCall(m_view, "getUserAgent", "t", &t_useragent);

		if (t_useragent == nil)
			return false;
			
		r_useragent = t_useragent;
		return true;
	}
	
	bool SetUserAgent(const char *p_useragent)
	{
		OXTAndroidObjectRemoteCall(m_view, "setUserAgent", "vt", nil, p_useragent);
		return true;
	}
	
	bool GetJavaScriptHandlers(char *&r_js_handlers)
	{
		char *t_handlers;
		t_handlers = nil;
		OXTAndroidObjectRemoteCall(m_view, "getJavaScriptHandlers", "t", &t_handlers);
		
		if (t_handlers == nil)
			return false;
		
		r_js_handlers = t_handlers;
		return true;
	}
	
	bool SetJavaScriptHandlers(const char *p_js_handlers)
	{
		OXTAndroidObjectRemoteCall(m_view, "setJavaScriptHandlers", "vt", nil, p_js_handlers);
		return true;
	}

	bool GetIsSecure(bool &r_value)
	{
		OXTAndroidObjectRemoteCall(m_view, "getIsSecure", "b", &r_value);
		return true;
	}

	bool GetAllowUserInteraction(bool &r_value)
	{
		OXTAndroidObjectRemoteCall(m_view, "getAllowUserInteraction", "b", &r_value);
		return true;
	}

	bool SetAllowUserInteraction(bool p_value)
	{
		OXTAndroidObjectRemoteCall(m_view, "setAllowUserInteraction", "vb", nil, p_value);
		return true;
	}
};

//////////

struct __browser_find_with_java_view_context
{
	JNIEnv* env;
	jobject view;
	OXTBrowser *browser;
};

static bool __browser_find_with_java_view_callback(OXTBrowser *p_browser, void *p_context)
{
	__browser_find_with_java_view_context *context;
	context = (__browser_find_with_java_view_context*)p_context;
	
	if (context->env->IsSameObject(context->view, (jobject)p_browser->GetNativeLayer()))
	{
		context->browser = p_browser;
		return false; // End iterator once browser found
	}
	
	return true;
}

bool OXTBrowserFindWithJavaView(JNIEnv *env, jobject p_view, OXTBrowser *&r_browser)
{
	__browser_find_with_java_view_context context;
	context.env = env;
	context.view = p_view;
	context.browser = nil;
	
	OXTBrowserBase::BrowserListIterate(__browser_find_with_java_view_callback, &context);
	
	if (context.browser == nil)
		return false;
		
	r_browser = context.browser;
	return true;
}

// What Java says of a page is left out where there is no memory for it

static bool OXTBrowserGetJavaText(JNIEnv *env, jstring p_text, OXTBrowserAutoString &r_text)
{
	return OXTBrowserOrTellNoMemory(OXTBrowserJavaStringToUtf8String(env, p_text, &r_text));
}

// The browser that Java's view is part of, and the address of the page that it means. False if there
// is none yet, and if the page is the one that the browser makes for an HTML text
static bool OXTBrowserGetJavaPage(JNIEnv *env, jobject p_view, jstring p_url, OXTAndroidWebViewBrowser *&r_browser, OXTBrowserAutoString &r_url)
{
	if (!OXTBrowserGetJavaText(env, p_url, r_url) ||
		*r_url == nil || OXTCStringBeginsWith(*r_url, LIBBROWSER_DUMMY_URL))
		return false;
	
	OXTBrowser *t_browser;
	if (!OXTBrowserFindWithJavaView(env, p_view, t_browser))
		return false;
	
	r_browser = (OXTAndroidWebViewBrowser*)t_browser;
	return true;
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_libraries_LibBrowserWebView_doCallJSHandler(JNIEnv *env, jobject object, jstring handler, jobject args) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_libraries_LibBrowserWebView_doCallJSHandler(JNIEnv *env, jobject object, jstring handler, jobject args)
{
	OXTBrowserAutoString t_handler;
	OXTBrowserAutoList t_args;
	if (!OXTBrowserGetJavaText(env, handler, t_handler) ||
		!OXTBrowserOrTellNoMemory(OXTBrowserJavaJSONArrayToOXTBrowserList(env, args, &t_args)))
		return;
	
	OXTBrowser *t_browser;
	if (OXTBrowserFindWithJavaView(env, object, t_browser))
		((OXTAndroidWebViewBrowser*)t_browser)->OnJavaScriptCall(*t_handler, *t_args);
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_libraries_LibBrowserWebView_doJSExecutionResult(JNIEnv *env, jobject object, jstring tag, jstring result) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_libraries_LibBrowserWebView_doJSExecutionResult(JNIEnv *env, jobject object, jstring tag, jstring result)
{
	OXTLog("doJSExecutionResult");
	
	OXTBrowserAutoString t_tag;
	OXTBrowserAutoString t_result;
	if (!OXTBrowserGetJavaText(env, tag, t_tag) ||
		!OXTBrowserGetJavaText(env, result, t_result))
		return;
	
	OXTBrowser *t_browser;
	if (OXTBrowserFindWithJavaView(env, object, t_browser))
		((OXTAndroidWebViewBrowser*)t_browser)->SetJavaScriptResult(*t_tag, *t_result);
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_libraries_LibBrowserWebView_doStartedLoading(JNIEnv *env, jobject object, jstring url) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_libraries_LibBrowserWebView_doStartedLoading(JNIEnv *env, jobject object, jstring url)
{
	OXTAndroidWebViewBrowser *t_browser;
	OXTBrowserAutoString t_url;
	if (!OXTBrowserGetJavaPage(env, object, url, t_browser, t_url))
		return;
	
	t_browser->OnNavigationBegin(false, *t_url);
	t_browser->OnDocumentLoadBegin(false, *t_url);
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_libraries_LibBrowserWebView_doFinishedLoading(JNIEnv *env, jobject object, jstring url) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_libraries_LibBrowserWebView_doFinishedLoading(JNIEnv *env, jobject object, jstring url)
{
	OXTAndroidWebViewBrowser *t_browser;
	OXTBrowserAutoString t_url;
	if (!OXTBrowserGetJavaPage(env, object, url, t_browser, t_url))
		return;
	
	t_browser->OnDocumentLoadComplete(false, *t_url);
	t_browser->OnNavigationComplete(false, *t_url);
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_libraries_LibBrowserWebView_doLoadingError(JNIEnv *env, jobject object, jstring url, jstring error) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_libraries_LibBrowserWebView_doLoadingError(JNIEnv *env, jobject object, jstring url, jstring error)
{
	OXTBrowserAutoString t_error;
	if (!OXTBrowserGetJavaText(env, error, t_error))
		return;
	
	OXTAndroidWebViewBrowser *t_browser;
	OXTBrowserAutoString t_url;
	if (!OXTBrowserGetJavaPage(env, object, url, t_browser, t_url))
		return;
	
	t_browser->OnDocumentLoadFailed(false, *t_url, *t_error);
	t_browser->OnNavigationFailed(false, *t_url, *t_error);
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_libraries_LibBrowserWebView_doUnsupportedScheme(JNIEnv *env, jobject object, jstring url) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_libraries_LibBrowserWebView_doUnsupportedScheme(JNIEnv *env, jobject object, jstring url)
{
	OXTAndroidWebViewBrowser *t_browser;
	OXTBrowserAutoString t_url;
	if (!OXTBrowserGetJavaPage(env, object, url, t_browser, t_url))
		return;
	
	t_browser->OnNavigationRequestUnhandled(false, *t_url);
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_libraries_LibBrowserWebView_doProgressChanged(JNIEnv *env, jobject object, jstring url, jint progress) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_libraries_LibBrowserWebView_doProgressChanged(JNIEnv *env, jobject object, jstring url, jint progress)
{
	OXTAndroidWebViewBrowser *t_browser;
	OXTBrowserAutoString t_url;
	if (!OXTBrowserGetJavaPage(env, object, url, t_browser, t_url))
		return;
	
	t_browser->OnProgressChanged(*t_url, progress);
}

////////////////////////////////////////////////////////////////////////////////

class OXTAndroidWebViewBrowserFactory : public OXTBrowserFactory
{
	virtual bool CreateBrowser(void *p_display, void *p_parent_view, OXTBrowser *&r_browser)
	{
		OXTBrowserAuto<OXTAndroidWebViewBrowser *> t_browser;
		&t_browser = new (nothrow) OXTAndroidWebViewBrowser();
		
		if (*t_browser == nil || !t_browser->Init())
			return false;
		
		r_browser = t_browser.Take();
		
		return true;
	}
};

bool OXTAndroidWebViewBrowserFactoryCreate(OXTBrowserFactoryRef &r_factory)
{
	OXTBrowserFactory *t_factory = new (nothrow) OXTAndroidWebViewBrowserFactory();
	
	if (t_factory == nil)
		return false;
		
	r_factory = t_factory;
	return true;
}

////////////////////////////////////////////////////////////////////////////////
