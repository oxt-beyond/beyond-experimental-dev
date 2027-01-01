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
#include <pthread.h>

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
	// How many lists and objects of a page there can be one in the other, as with CEF. (Up to Android 7
	// Java ends the app that has 512 of its objects at hand, and each of these takes two)
	enum { kMostLevels = 198 };
	
	OXTBrowserJavaConverter(JNIEnv *p_env) : m_env(p_env), m_is_too_deep(false)
	{
	}
	
	// Finds the classes and functions of Java's that the others use. False if there is no memory for
	// them
	bool Init()
	{
		return InitClass("java/lang/Boolean", m_boolean_class) &&
			InitMethod(m_boolean_class, "booleanValue", "()Z", m_boolean_value_method) &&
			InitClass("java/lang/Integer", m_integer_class) &&
			InitMethod(m_integer_class, "intValue", "()I", m_integer_value_method) &&
			// (A whole number that an Integer can't hold is a Long)
			InitClass("java/lang/Number", m_double_class) &&
			InitMethod(m_double_class, "doubleValue", "()D", m_double_value_method) &&
			InitClass("java/lang/String", m_string_class) &&
			InitClass("org/json/JSONArray", m_jsonarray_class) &&
			InitMethod(m_jsonarray_class, "length", "()I", m_jsonarray_length_method) &&
			InitMethod(m_jsonarray_class, "get", "(I)Ljava/lang/Object;", m_jsonarray_get_method) &&
			InitClass("org/json/JSONObject", m_jsonobject_class) &&
			InitMethod(m_jsonobject_class, "names", "()Lorg/json/JSONArray;", m_jsonobject_names_method) &&
			InitMethod(m_jsonobject_class, "get", "(Ljava/lang/String;)Ljava/lang/Object;", m_jsonobject_get_method);
	}
	
	bool IsBoolean(jobject p_obj)
	{
		return m_env->IsInstanceOf(p_obj, m_boolean_class);
	}
	
	bool IsInteger(jobject p_obj)
	{
		return m_env->IsInstanceOf(p_obj, m_integer_class);
	}
	
	bool IsDouble(jobject p_obj)
	{
		return m_env->IsInstanceOf(p_obj, m_double_class);
	}
	
	bool IsString(jobject p_obj)
	{
		return m_env->IsInstanceOf(p_obj, m_string_class);
	}
	
	bool IsJSONArray(jobject p_obj)
	{
		return m_env->IsInstanceOf(p_obj, m_jsonarray_class);
	}
	
	bool IsJSONObject(jobject p_obj)
	{
		return m_env->IsInstanceOf(p_obj, m_jsonobject_class);
	}
	
	bool GetStringValue(jstring p_string, char *&r_string)
	{
		return OXTBrowserJavaStringToUtf8String(m_env, p_string, r_string);
	}
	
	// Whether a value was not converted as there is too much in it, one in the other
	bool IsTooDeep() const
	{
		return m_is_too_deep;
	}
	
	// (p_levels is how many lists and objects there can be in it, one in the other)
	bool GetBrowserValue(jobject p_obj, uint32_t p_levels, OXTBrowserValue &r_value)
	{
		bool t_success;
		t_success = true;
		
		if (IsBoolean(p_obj))
		{
			bool t_val;
			t_val = m_env->CallBooleanMethod(p_obj, m_boolean_value_method);
			t_success = HasNoError() && OXTBrowserValueSetBoolean(r_value, t_val);
		}
		else if (IsInteger(p_obj))
		{
			int32_t t_val;
			t_val = m_env->CallIntMethod(p_obj, m_integer_value_method);
			t_success = HasNoError() && OXTBrowserValueSetInteger(r_value, t_val);
		}
		else if (IsDouble(p_obj))
		{
			double t_val;
			t_val = m_env->CallDoubleMethod(p_obj, m_double_value_method);
			t_success = HasNoError() && OXTBrowserValueSetDouble(r_value, t_val);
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
			t_success = HasLevels(p_levels) &&
				GetJSONArrayValue(p_obj, p_levels - 1, &t_val) &&
				OXTBrowserValueSetList(r_value, *t_val);
		}
		else if (IsJSONObject(p_obj))
		{
			OXTBrowserAutoDictionary t_val;
			t_success = HasLevels(p_levels) &&
				GetJSONObjectValue(p_obj, p_levels - 1, &t_val) &&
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
		r_length = m_env->CallIntMethod(p_array, m_jsonarray_length_method);
		return HasNoError();
	}
	
	bool GetJSONArrayElement(jobject p_array, uint32_t p_index, jobject &r_element)
	{
		r_element = m_env->CallObjectMethod(p_array, m_jsonarray_get_method, (int)p_index);
		return HasNoError();
	}
	
	bool GetJSONArrayValue(jobject p_array, uint32_t p_levels, OXTBrowserListRef &r_list)
	{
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
				t_success = GetBrowserValue(t_obj, p_levels, t_value);
			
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
		r_names_array = m_env->CallObjectMethod(p_object, m_jsonobject_names_method);
		return HasNoError();
	}
	
	bool GetJSONObjectElement(jobject p_object, jstring p_key, jobject &r_element)
	{
		r_element = m_env->CallObjectMethod(p_object, m_jsonobject_get_method, p_key);
		return HasNoError();
	}
	
	bool GetJSONObjectValue(jobject p_object, uint32_t p_levels, OXTBrowserDictionaryRef &r_dict)
	{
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
			
			// (Before the value, which can have more of them in it)
			if (t_key != nil)
				m_env->DeleteLocalRef(t_key);
			
			if (t_success)
				t_success = GetBrowserValue(t_obj, p_levels, t_value);
			
			if (t_success)
				t_success = OXTBrowserDictionarySetValue(*t_dict, *t_key_string, t_value);
			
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
	bool HasLevels(uint32_t p_levels)
	{
		if (p_levels == 0)
			m_is_too_deep = true;
		return p_levels > 0;
	}
	
	bool InitClass(const char *p_class, jclass &r_class)
	{
		r_class = m_env->FindClass(p_class);
		return HasNoError();
	}
	
	bool InitMethod(jclass p_class, const char *p_method, const char *p_signature, jmethodID &r_method)
	{
		r_method = m_env->GetMethodID(p_class, p_method, p_signature);
		return HasNoError();
	}
	
	// Java has an error of its own pending where it had no memory for what it was to give
	bool HasNoError()
	{
		if (!m_env->ExceptionCheck())
			return true;
		m_env->ExceptionClear();
		return false;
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
	bool m_is_too_deep;
};

////////////////////////////////////////////////////////////////////////////////

extern void OXTAndroidObjectRemoteCall(jobject p_object, const char *p_method, const char *p_signature, void *p_return_value, ...);
extern void OXTAndroidStaticRemoteCall(const char *p_class_name, const char *p_method, const char *p_signature, void *p_return_value, ...);
extern JNIEnv *OXTJavaGetThreadEnv();

// What other threads have for the engine (engine/src/notify.h)
extern bool OXTNotifyPush(void (*callback)(void *), void *state, bool block, bool safe, bool required);
extern bool OXTNotifyIsInitialized(void);

class OXTAndroidWebViewBrowser : public OXTBrowserBase
{
private:
	jobject m_view;
	
	// The browsers there are, each with a number that no other one gets. What Java says of a browser
	// comes with its number, and the browser can be gone by then. (They come and go in the engine's
	// thread. The lock, which has no end, is for the others')
	static pthread_mutex_t s_lock;
	static OXTAndroidWebViewBrowser *s_first;
	static uint32_t s_last_number;
	uint32_t m_number;
	OXTAndroidWebViewBrowser *m_next;
	
	// The script that the page runs, until it has answered
	OXTBrowserAutoString m_js_tag;
	OXTBrowserAutoString m_js_result;

public:
	OXTAndroidWebViewBrowser() : m_view(nil), m_number(0), m_next(nil)
	{
	}
	
	~OXTAndroidWebViewBrowser()
	{
		if (m_view == nil)
			return;
		
		pthread_mutex_lock(&s_lock);
		OXTAndroidWebViewBrowser **t_link;
		t_link = &s_first;
		while (*t_link != this)
			t_link = &(*t_link)->m_next;
		*t_link = m_next;
		pthread_mutex_unlock(&s_lock);
		
		OXTJavaGetThreadEnv()->DeleteGlobalRef(m_view);
	}
	
	bool Init()
	{
		jobject t_view;
		t_view = nil;
		
		OXTAndroidStaticRemoteCall("com/runrev/android/libraries/LibBrowser", "createBrowserView", "o", &t_view);
		
		if (t_view == nil)
			return false;
		
		pthread_mutex_lock(&s_lock);
		m_view = t_view;
		m_number = ++s_last_number;
		m_next = s_first;
		s_first = this;
		pthread_mutex_unlock(&s_lock);
		
		return true;
	}
	
	// The number of the browser with a view, or 0 if it is gone. For any thread
	static uint32_t GetNumberOfView(JNIEnv *env, jobject p_view)
	{
		uint32_t t_number;
		t_number = 0;
		
		pthread_mutex_lock(&s_lock);
		for (OXTAndroidWebViewBrowser *t_browser = s_first; t_browser != nil && t_number == 0; t_browser = t_browser->m_next)
			if (env->IsSameObject(p_view, t_browser->m_view))
				t_number = t_browser->m_number;
		pthread_mutex_unlock(&s_lock);
		
		return t_number;
	}
	
	// The browser with a number, or nil if it is gone. For the engine's thread
	static OXTAndroidWebViewBrowser *FindByNumber(uint32_t p_number)
	{
		OXTAndroidWebViewBrowser *t_browser;
		t_browser = s_first;
		while (t_browser != nil && t_browser->m_number != p_number)
			t_browser = t_browser->m_next;
		return t_browser;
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
		if (t_js_tag == nil)
			return false;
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
	
	// (Comes in the engine's wait, which ends with it)
	void SetJavaScriptResult(const char *p_tag, OXTBrowserAutoString &x_result)
	{
		if (p_tag != nil && *m_js_tag != nil && OXTCStringEqual(*m_js_tag, p_tag))
		{
			m_js_tag.Clear();
			&m_js_result = x_result.Take();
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

pthread_mutex_t OXTAndroidWebViewBrowser::s_lock = PTHREAD_MUTEX_INITIALIZER;
OXTAndroidWebViewBrowser *OXTAndroidWebViewBrowser::s_first = nil;
uint32_t OXTAndroidWebViewBrowser::s_last_number = 0;

//////////

// What Java says of a browser, on its way to the engine
//
// Java says it in threads of its own: what happens to a page in the one of the app's windows, and what
// the page calls or answers in one of the WebView's, where the engine is at work meanwhile. Browsers and
// the handlers of scripts are for the engine's thread alone, so that is where all of it goes, in the
// order in which it was said. What Java has is for the calling thread alone, so this has its own copies.
// (Java can lend its things to all threads, but ends the app at the 51,200th, and a page can call more
// often than that while a script is busy)
struct OXTAndroidBrowserEvent
{
	// Tells the browser
	void (*tell)(OXTAndroidWebViewBrowser *p_browser, OXTAndroidBrowserEvent &x_event);
	
	// The browser's number
	uint32_t browser;
	
	// Of a page
	OXTBrowserAutoString url;
	OXTBrowserAutoString error;
	int32_t progress;
	
	// Of a handler that the page calls
	OXTBrowserAutoString handler;
	OXTBrowserAutoList params;
	
	// Of a script that the page was given
	OXTBrowserAutoString tag;
	OXTBrowserAutoString result;
	
	OXTAndroidBrowserEvent() : tell(nil), browser(0), progress(0)
	{
	}
};

inline void OXTBrowserGiveBack(OXTAndroidBrowserEvent *p_event) { delete p_event; }
typedef OXTBrowserAuto<OXTAndroidBrowserEvent *> OXTAndroidBrowserAutoEvent;

// (An event is left out where there is no memory for it, and the script is told)

// (False as well if the browser is gone)
static bool OXTAndroidBrowserEventCreate(JNIEnv *env, jobject p_view, OXTAndroidBrowserAutoEvent &r_event)
{
	uint32_t t_browser;
	t_browser = OXTAndroidWebViewBrowser::GetNumberOfView(env, p_view);
	if (t_browser == 0)
		return false;
	
	&r_event = new (nothrow) OXTAndroidBrowserEvent();
	if (!OXTBrowserOrTellNoMemory(*r_event != nil))
		return false;
	
	r_event->browser = t_browser;
	return true;
}

static bool OXTAndroidBrowserGetText(JNIEnv *env, jstring p_text, OXTBrowserAutoString &r_text)
{
	return OXTBrowserOrTellNoMemory(OXTBrowserJavaStringToUtf8String(env, p_text, &r_text));
}

// (False as well for what is too deep for a script. That is an error in the page, where it called the
// handler, as it is with CEF)
static bool OXTAndroidBrowserGetList(JNIEnv *env, jobject p_array, OXTBrowserAutoList &r_list)
{
	OXTBrowserJavaConverter t_converter(env);
	if (t_converter.Init() && t_converter.GetJSONArrayValue(p_array, OXTBrowserJavaConverter::kMostLevels, &r_list))
		return true;
	
	if (!t_converter.IsTooDeep())
		OXTBrowserTellNoMemory();
	else if (jclass t_error = env->FindClass("java/lang/IllegalArgumentException"))
		env->ThrowNew(t_error, "A script can't have lists and objects more than 198 deep");
	return false;
}

// (False as well before there is a page, and for the page that the browser makes for an HTML text)
static bool OXTAndroidBrowserPageEventCreate(JNIEnv *env, jobject p_view, jstring p_url, OXTAndroidBrowserAutoEvent &r_event)
{
	return OXTAndroidBrowserEventCreate(env, p_view, r_event) &&
		OXTAndroidBrowserGetText(env, p_url, r_event->url) &&
		*r_event->url != nil && !OXTCStringBeginsWith(*r_event->url, LIBBROWSER_DUMMY_URL);
}

// The engine has come to an event, or ends without it
static void OXTAndroidBrowserEventArrive(void *p_event, int p_is_ending)
{
	OXTAndroidBrowserAutoEvent t_event;
	&t_event = (OXTAndroidBrowserEvent *)p_event;
	
	OXTAndroidWebViewBrowser *t_browser;
	t_browser = OXTAndroidWebViewBrowser::FindByNumber(t_event->browser);
	if (!p_is_ending && t_browser != nil)
		t_event->tell(t_browser, **t_event);
}

static void OXTAndroidBrowserEventSend(OXTAndroidBrowserAutoEvent &x_event, void (*p_tell)(OXTAndroidWebViewBrowser *p_browser, OXTAndroidBrowserEvent &x_event))
{
	x_event->tell = p_tell;
	
	OXTAndroidBrowserEvent *t_event;
	t_event = x_event.Take();
	if (OXTNotifyPush(reinterpret_cast<void (*)(void *)>(reinterpret_cast<void (*)(void)>(OXTAndroidBrowserEventArrive)), t_event, false, false, true))
		return;
	
	// (Once the engine has ended it takes none)
	if (OXTNotifyIsInitialized())
		OXTBrowserTellNoMemory();
	delete t_event;
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_libraries_LibBrowserWebView_doCallJSHandler(JNIEnv *env, jobject object, jstring handler, jobject args) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_libraries_LibBrowserWebView_doCallJSHandler(JNIEnv *env, jobject object, jstring handler, jobject args)
{
	OXTAndroidBrowserAutoEvent t_event;
	if (OXTAndroidBrowserEventCreate(env, object, t_event) &&
		OXTAndroidBrowserGetText(env, handler, t_event->handler) &&
		OXTAndroidBrowserGetList(env, args, t_event->params))
		OXTAndroidBrowserEventSend(t_event, [](OXTAndroidWebViewBrowser *p_browser, OXTAndroidBrowserEvent &x_event) {
			p_browser->OnJavaScriptCall(*x_event.handler, *x_event.params);
		});
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_libraries_LibBrowserWebView_doJSExecutionResult(JNIEnv *env, jobject object, jstring tag, jstring result) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_libraries_LibBrowserWebView_doJSExecutionResult(JNIEnv *env, jobject object, jstring tag, jstring result)
{
	OXTLog("doJSExecutionResult");
	
	OXTAndroidBrowserAutoEvent t_event;
	if (OXTAndroidBrowserEventCreate(env, object, t_event) &&
		OXTAndroidBrowserGetText(env, tag, t_event->tag) &&
		OXTAndroidBrowserGetText(env, result, t_event->result))
		OXTAndroidBrowserEventSend(t_event, [](OXTAndroidWebViewBrowser *p_browser, OXTAndroidBrowserEvent &x_event) {
			p_browser->SetJavaScriptResult(*x_event.tag, x_event.result);
		});
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_libraries_LibBrowserWebView_doStartedLoading(JNIEnv *env, jobject object, jstring url) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_libraries_LibBrowserWebView_doStartedLoading(JNIEnv *env, jobject object, jstring url)
{
	OXTAndroidBrowserAutoEvent t_event;
	if (OXTAndroidBrowserPageEventCreate(env, object, url, t_event))
		OXTAndroidBrowserEventSend(t_event, [](OXTAndroidWebViewBrowser *p_browser, OXTAndroidBrowserEvent &x_event) {
			p_browser->OnNavigationBegin(false, *x_event.url);
			p_browser->OnDocumentLoadBegin(false, *x_event.url);
		});
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_libraries_LibBrowserWebView_doFinishedLoading(JNIEnv *env, jobject object, jstring url) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_libraries_LibBrowserWebView_doFinishedLoading(JNIEnv *env, jobject object, jstring url)
{
	OXTAndroidBrowserAutoEvent t_event;
	if (OXTAndroidBrowserPageEventCreate(env, object, url, t_event))
		OXTAndroidBrowserEventSend(t_event, [](OXTAndroidWebViewBrowser *p_browser, OXTAndroidBrowserEvent &x_event) {
			p_browser->OnDocumentLoadComplete(false, *x_event.url);
			p_browser->OnNavigationComplete(false, *x_event.url);
		});
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_libraries_LibBrowserWebView_doLoadingError(JNIEnv *env, jobject object, jstring url, jstring error) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_libraries_LibBrowserWebView_doLoadingError(JNIEnv *env, jobject object, jstring url, jstring error)
{
	OXTAndroidBrowserAutoEvent t_event;
	if (OXTAndroidBrowserPageEventCreate(env, object, url, t_event) &&
		OXTAndroidBrowserGetText(env, error, t_event->error))
		OXTAndroidBrowserEventSend(t_event, [](OXTAndroidWebViewBrowser *p_browser, OXTAndroidBrowserEvent &x_event) {
			p_browser->OnDocumentLoadFailed(false, *x_event.url, *x_event.error);
			p_browser->OnNavigationFailed(false, *x_event.url, *x_event.error);
		});
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_libraries_LibBrowserWebView_doUnsupportedScheme(JNIEnv *env, jobject object, jstring url) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_libraries_LibBrowserWebView_doUnsupportedScheme(JNIEnv *env, jobject object, jstring url)
{
	OXTAndroidBrowserAutoEvent t_event;
	if (OXTAndroidBrowserPageEventCreate(env, object, url, t_event))
		OXTAndroidBrowserEventSend(t_event, [](OXTAndroidWebViewBrowser *p_browser, OXTAndroidBrowserEvent &x_event) {
			p_browser->OnNavigationRequestUnhandled(false, *x_event.url);
		});
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_libraries_LibBrowserWebView_doProgressChanged(JNIEnv *env, jobject object, jstring url, jint progress) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_libraries_LibBrowserWebView_doProgressChanged(JNIEnv *env, jobject object, jstring url, jint progress)
{
	OXTAndroidBrowserAutoEvent t_event;
	if (!OXTAndroidBrowserPageEventCreate(env, object, url, t_event))
		return;
	
	t_event->progress = progress;
	OXTAndroidBrowserEventSend(t_event, [](OXTAndroidWebViewBrowser *p_browser, OXTAndroidBrowserEvent &x_event) {
		p_browser->OnProgressChanged(*x_event.url, x_event.progress);
	});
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
