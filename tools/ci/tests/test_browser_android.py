# Copyright (C) 2027 OXT-Beyond contributors.
#
# This file is part of OXT-Beyond.
#
# OXT-Beyond is free software; you can redistribute it and/or modify it under
# the terms of the GNU General Public License v3 as published by the Free
# Software Foundation.
#
# OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
# WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
# FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
# details.
#
# You should have received a copy of the GNU General Public License
# along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.

"""What Android's browser hears from Java (libbrowser_android.cpp).

Java says what happens to a page in the thread of the app's windows, and what
the page calls or answers in one of the WebView's own, while the engine is at
work. All of it is for the engine's thread, where the browsers and a script's
handlers are, in the order in which it was said.

Here the browser's whole file is built with a Java that is made up, which
watches over what is asked of it: that each thread asks with what is its own,
that nothing is asked while an error is pending, and that what was borrowed
is given back. Up to Android 7 an app ends that has 512 things borrowed at
once. The queue to the engine is the real one (notificationqueue.cpp).

    python3 -m unittest discover -s tools/ci/tests -p 'test_browser_android.py'
"""

import os
import shutil
import subprocess
import sys
import tempfile
import unittest

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))

JNI = r'''
// What the browser uses of Java's jni.h, with a Java that is made up (see program.cpp)
#pragma once

#include <cstdint>
#include <memory>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>

struct JavaObject;
typedef std::shared_ptr<JavaObject> Java;
struct JNIEnv;

struct JavaObject
{
	enum Kind { kClass, kString, kBoolean, kInteger, kLong, kDouble, kNull, kArray, kObject, kView } kind;
	double number = 0;
	std::string text;
	std::vector<std::pair<std::string, Java>> items;

	explicit JavaObject(Kind p_kind) : kind(p_kind) {}
};

// Something of Java's that is borrowed: by a thread, or by all (then it has no env)
struct Borrowed
{
	Java object;
	JNIEnv *env;
};

typedef Borrowed *jobject;
typedef Borrowed *jclass;
typedef Borrowed *jstring;
typedef const char *jmethodID;
typedef int32_t jint;
typedef uint8_t jboolean;

#define JNIEXPORT
#define JNICALL

struct JNIEnv
{
	std::thread::id thread = std::this_thread::get_id();
	std::string error;
	std::set<jobject> borrowed;
	size_t most_borrowed = 0;

	~JNIEnv();

	jclass FindClass(const char *p_name);
	jmethodID GetMethodID(jclass p_class, const char *p_name, const char *p_signature);
	jboolean IsInstanceOf(jobject p_object, jclass p_class);
	jboolean IsSameObject(jobject p_left, jobject p_right);
	jboolean CallBooleanMethod(jobject p_object, jmethodID p_method);
	jint CallIntMethod(jobject p_object, jmethodID p_method);
	double CallDoubleMethod(jobject p_object, jmethodID p_method);
	jobject CallObjectMethod(jobject p_object, jmethodID p_method, ...);
	const char *GetStringUTFChars(jstring p_string, jboolean *r_is_copy);
	jint GetStringUTFLength(jstring p_string);
	void ReleaseStringUTFChars(jstring p_string, const char *p_chars);
	jobject NewGlobalRef(jobject p_object);
	void DeleteGlobalRef(jobject p_object);
	void DeleteLocalRef(jobject p_object);
	jboolean ExceptionCheck();
	void ExceptionClear();
	jint ThrowNew(jclass p_class, const char *p_message);

	// (For the program)
	jobject Lend(Java p_object);
	void Ask(const char *p_what, bool p_while_error = false);
	void Ask(const char *p_what, jobject p_object, bool p_while_error = false);
};
'''

PROGRAM = r'''
#include <core.h>
#include <jni.h>

#include <atomic>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <mutex>
#include <new>

#include "libbrowser_internal.h"
#include "notificationqueue.h"

static std::atomic<int> s_failed(0);

static void expect(const std::string& p_what, const std::string& p_found, const std::string& p_expected)
{
	if (p_found == p_expected)
		return;
	printf("%s: \"%.400s\", not \"%.400s\"\n", p_what.c_str(), p_found.c_str(), p_expected.c_str());
	s_failed++;
}

static void expect(const std::string& p_what, long p_found, long p_expected)
{
	expect(p_what, std::to_string(p_found), std::to_string(p_expected));
}

static std::string repeated(const char *p_text, int p_times)
{
	std::string t_all;
	for (int i = 0; i < p_times; i++)
		t_all += p_text;
	return t_all;
}

////////////////////////////////////////////////////////////////////////////////
// The Java that is made up

// (Something that Java ends an app for, or that goes wrong at some other time)
static void wrong(const char *p_what, const char *p_why)
{
	printf("%s: %s\n", p_what, p_why);
	s_failed++;
}

static std::mutex s_lock;
static std::set<jobject> s_global;
static std::atomic<int> s_texts(0);

// Which request for memory finds none, from 1 on. 0 for none of them
static std::atomic<int> s_none_for(0);
static std::atomic<int> s_requests(0);
static bool gives() { return ++s_requests != s_none_for; }

// What the browser and the queue make with new, asking whether there is memory for it
static std::atomic<int> s_made(0);
struct alignas(16) Made { bool counts; };
static void *make(size_t p_size, bool p_counts)
{
	Made *t_made = (Made *)malloc(sizeof(Made) + p_size);
	t_made->counts = p_counts;
	s_made += p_counts;
	return t_made + 1;
}
void *operator new(size_t p_size) { return make(p_size, false); }
void *operator new(size_t p_size, const std::nothrow_t&) noexcept { return gives() ? make(p_size, true) : nullptr; }
void operator delete(void *p_made) noexcept
{
	if (p_made == nullptr)
		return;
	s_made -= ((Made *)p_made - 1)->counts;
	free((Made *)p_made - 1);
}
void operator delete(void *p_made, size_t) noexcept { operator delete(p_made); }

static JNIEnv& env()
{
	static thread_local JNIEnv s_env;
	return s_env;
}

JNIEnv::~JNIEnv()
{
	// (Java takes what a thread has borrowed back when its function returns. The program does that)
	if (!borrowed.empty())
		wrong("a thread", "ends with things borrowed");
}

void JNIEnv::Ask(const char *p_what, bool p_while_error)
{
	if (thread != std::this_thread::get_id())
		wrong(p_what, "in a thread that this is not for");
	if (!error.empty() && !p_while_error)
		wrong(p_what, "while an error is pending");
}

void JNIEnv::Ask(const char *p_what, jobject p_object, bool p_while_error)
{
	Ask(p_what, p_while_error);
	std::lock_guard<std::mutex> t_lock(s_lock);
	if (p_object == nullptr || (borrowed.count(p_object) == 0 && s_global.count(p_object) == 0))
		wrong(p_what, "with something that is not borrowed");
}

jobject JNIEnv::Lend(Java p_object)
{
	jobject t_object = new Borrowed{p_object, this};
	borrowed.insert(t_object);
	if (borrowed.size() > most_borrowed)
		most_borrowed = borrowed.size();
	return t_object;
}

jclass JNIEnv::FindClass(const char *p_name)
{
	Ask("FindClass");
	if (!gives())
	{
		error = "NoClassDefFoundError";
		return nullptr;
	}
	Java t_class = std::make_shared<JavaObject>(JavaObject::kClass);
	t_class->text = p_name;
	return Lend(t_class);
}

jmethodID JNIEnv::GetMethodID(jclass p_class, const char *p_name, const char *p_signature)
{
	Ask("GetMethodID", p_class);
	static const char *const s_methods[] = {
		"java/lang/Boolean.booleanValue()Z", "java/lang/Integer.intValue()I", "java/lang/Double.doubleValue()D", "java/lang/Number.doubleValue()D",
		"org/json/JSONArray.length()I", "org/json/JSONArray.get(I)Ljava/lang/Object;",
		"org/json/JSONObject.names()Lorg/json/JSONArray;", "org/json/JSONObject.get(Ljava/lang/String;)Ljava/lang/Object;",
	};
	if (!gives())
	{
		error = "OutOfMemoryError";
		return nullptr;
	}
	std::string t_name = p_class->object->text + "." + p_name + p_signature;
	for (const char *t_method : s_methods)
		if (t_name == t_method)
			return t_method;
	wrong(t_name.c_str(), "is no function of Java's");
	error = "NoSuchMethodError";
	return nullptr;
}

static bool is_a(Java p_object, const std::string& p_class)
{
	switch (p_object->kind)
	{
		case JavaObject::kBoolean: return p_class == "java/lang/Boolean";
		case JavaObject::kInteger: return p_class == "java/lang/Integer" || p_class == "java/lang/Number";
		case JavaObject::kLong: return p_class == "java/lang/Long" || p_class == "java/lang/Number";
		case JavaObject::kDouble: return p_class == "java/lang/Double" || p_class == "java/lang/Number";
		case JavaObject::kString: return p_class == "java/lang/String";
		case JavaObject::kArray: return p_class == "org/json/JSONArray";
		case JavaObject::kObject: return p_class == "org/json/JSONObject";
		default: return false;
	}
}

jboolean JNIEnv::IsInstanceOf(jobject p_object, jclass p_class)
{
	Ask("IsInstanceOf", p_object);
	Ask("IsInstanceOf", p_class);
	return is_a(p_object->object, p_class->object->text);
}

jboolean JNIEnv::IsSameObject(jobject p_left, jobject p_right)
{
	Ask("IsSameObject", p_left);
	return p_right != nullptr && p_left->object == p_right->object;
}

static void of_class(const char *p_what, jobject p_object, jmethodID p_method)
{
	if (!is_a(p_object->object, std::string(p_method, strchr(p_method, '.'))))
		wrong(p_what, "a function of another class");
}

jboolean JNIEnv::CallBooleanMethod(jobject p_object, jmethodID p_method)
{
	Ask(p_method, p_object);
	of_class(p_method, p_object, p_method);
	return p_object->object->number != 0;
}

jint JNIEnv::CallIntMethod(jobject p_object, jmethodID p_method)
{
	Ask(p_method, p_object);
	of_class(p_method, p_object, p_method);
	return p_object->object->kind == JavaObject::kArray ? (jint)p_object->object->items.size() : (jint)p_object->object->number;
}

double JNIEnv::CallDoubleMethod(jobject p_object, jmethodID p_method)
{
	Ask(p_method, p_object);
	of_class(p_method, p_object, p_method);
	return p_object->object->number;
}

jobject JNIEnv::CallObjectMethod(jobject p_object, jmethodID p_method, ...)
{
	Ask(p_method, p_object);
	of_class(p_method, p_object, p_method);
	auto& t_items = p_object->object->items;
	va_list t_args;
	va_start(t_args, p_method);
	Java t_result;
	if (strstr(p_method, ".names") != nullptr)
	{
		// (Java gives null for an object with nothing in it)
		if (!t_items.empty() && gives())
		{
			t_result = std::make_shared<JavaObject>(JavaObject::kArray);
			for (auto& t_item : t_items)
			{
				Java t_name = std::make_shared<JavaObject>(JavaObject::kString);
				t_name->text = t_item.first;
				t_result->items.emplace_back("", t_name);
			}
		}
		else if (!t_items.empty())
			error = "OutOfMemoryError";
	}
	else if (p_object->object->kind == JavaObject::kArray)
		t_result = t_items[va_arg(t_args, int)].second;
	else
	{
		jstring t_key = va_arg(t_args, jstring);
		Ask(p_method, t_key);
		for (auto& t_item : t_items)
			if (t_item.first == t_key->object->text)
				t_result = t_item.second;
	}
	va_end(t_args);
	return t_result ? Lend(t_result) : nullptr;
}

const char *JNIEnv::GetStringUTFChars(jstring p_string, jboolean *)
{
	Ask("GetStringUTFChars", p_string);
	if (!gives())
	{
		error = "OutOfMemoryError";
		return nullptr;
	}
	s_texts++;
	return strdup(p_string->object->text.c_str());
}

jint JNIEnv::GetStringUTFLength(jstring p_string)
{
	Ask("GetStringUTFLength", p_string);
	return (jint)p_string->object->text.size();
}

void JNIEnv::ReleaseStringUTFChars(jstring p_string, const char *p_chars)
{
	Ask("ReleaseStringUTFChars", p_string, true);
	s_texts--;
	free((void *)p_chars);
}

jobject JNIEnv::NewGlobalRef(jobject p_object)
{
	Ask("NewGlobalRef", p_object);
	if (!gives())
		return nullptr;
	std::lock_guard<std::mutex> t_lock(s_lock);
	if (s_global.size() == 51200)
		wrong("Java", "ends the app, as all threads together have more than 51200 things");
	return *s_global.insert(new Borrowed{p_object->object, nullptr}).first;
}

void JNIEnv::DeleteGlobalRef(jobject p_object)
{
	Ask("DeleteGlobalRef", p_object, true);
	std::lock_guard<std::mutex> t_lock(s_lock);
	if (s_global.erase(p_object) == 0)
		return wrong("DeleteGlobalRef", "with something that is not for all threads");
	delete p_object;
}

void JNIEnv::DeleteLocalRef(jobject p_object)
{
	Ask("DeleteLocalRef", p_object, true);
	if (borrowed.erase(p_object) == 0)
		return wrong("DeleteLocalRef", "with something that is not this thread's");
	delete p_object;
}

jboolean JNIEnv::ExceptionCheck() { Ask("ExceptionCheck", true); return !error.empty(); }
void JNIEnv::ExceptionClear() { Ask("ExceptionClear", true); error.clear(); }

jint JNIEnv::ThrowNew(jclass p_class, const char *p_message)
{
	Ask("ThrowNew", p_class);
	error = p_class->object->text + ": " + p_message;
	return 0;
}

////////////////////////////////////////////////////////////////////////////////
// The engine

static std::thread::id s_engine = std::this_thread::get_id();
static std::atomic<int> s_script_told(0);
static OXTNotificationQueue s_queue([] {});

void OXTNoMemoryTellScriptFromThread(void) { s_script_told++; }
bool OXTNotifyPush(void (*p_function)(void *), void *p_context, bool p_wait, bool p_safe, bool p_always) { return s_queue.Add(p_function, p_context, p_wait, p_safe, p_always); }
bool OXTNotifyIsInitialized(void) { return s_queue.IsOpen(); }
JNIEnv *OXTJavaGetThreadEnv() { return &env(); }

// What the page does with a script of the app's
static std::function<void(jobject p_view, std::string p_tag)> s_page_runs;
static int s_tags = 0;

void OXTAndroidStaticRemoteCall(const char *, const char *, const char *, void *r_value, ...)
{
	jobject t_view = env().Lend(std::make_shared<JavaObject>(JavaObject::kView));
	*(jobject *)r_value = env().NewGlobalRef(t_view);
	env().DeleteLocalRef(t_view);
}

void OXTAndroidObjectRemoteCall(jobject p_view, const char *p_function, const char *, void *r_value, ...)
{
	if (strcmp(p_function, "executeJavaScript") != 0)
		return wrong(p_function, "is not expected");
	std::string t_tag = std::to_string(++s_tags);
	s_page_runs(p_view, t_tag);
	if (gives())
		OXTCStringClone(t_tag.c_str(), *(char **)r_value);
}

// (The real one sleeps until something comes. This one gives up after some seconds)
static int s_waits = 0;
static bool wait()
{
	if (s_queue.Dispatch(true))
		return true;
	if (++s_waits > 3000)
	{
		puts("an answer of the page never came");
		exit(1);
	}
	std::this_thread::sleep_for(std::chrono::milliseconds(1));
	return true;
}

////////////////////////////////////////////////////////////////////////////////
// What a script hears

static std::string s_heard;

static void hear(const std::string& p_text)
{
	if (std::this_thread::get_id() != s_engine)
		wrong(p_text.c_str(), "heard in another thread than the engine's");
	s_heard += (s_heard.empty() ? "" : "; ") + p_text;
}

static std::string heard() { std::string t_heard; t_heard.swap(s_heard); return t_heard; }

static std::string text_of(OXTBrowserListRef p_list);

static std::string text_of(OXTBrowserDictionaryRef p_dictionary)
{
	std::string t_text;
	uint32_t t_count = 0;
	OXTBrowserDictionaryGetKeyCount(p_dictionary, t_count);
	for (uint32_t i = 0; i < t_count; i++)
	{
		char *t_key = nullptr, *t_string = nullptr;
		OXTBrowserDictionaryGetKey(p_dictionary, i, t_key);
		bool t_bool; int32_t t_int; double t_double; OXTBrowserListRef t_list; OXTBrowserDictionaryRef t_dictionary;
		t_text += (i == 0 ? "" : ",") + std::string(t_key) + ":" +
			(OXTBrowserDictionaryGetBoolean(p_dictionary, t_key, t_bool) ? t_bool ? "true" : "false" :
			OXTBrowserDictionaryGetInteger(p_dictionary, t_key, t_int) ? std::to_string(t_int) :
			OXTBrowserDictionaryGetDouble(p_dictionary, t_key, t_double) ? std::to_string(t_double) :
			OXTBrowserDictionaryGetUTF8String(p_dictionary, t_key, t_string) ? "'" + std::string(t_string) + "'" :
			OXTBrowserDictionaryGetList(p_dictionary, t_key, t_list) ? text_of(t_list) :
			OXTBrowserDictionaryGetDictionary(p_dictionary, t_key, t_dictionary) ? text_of(t_dictionary) : std::string());
		free(t_string);
		free(t_key);
	}
	return "{" + t_text + "}";
}

static std::string text_of(OXTBrowserListRef p_list)
{
	std::string t_text;
	uint32_t t_count = 0;
	OXTBrowserListGetSize(p_list, t_count);
	for (uint32_t i = 0; i < t_count; i++)
	{
		char *t_string = nullptr;
		bool t_bool; int32_t t_int; double t_double; OXTBrowserListRef t_list; OXTBrowserDictionaryRef t_dictionary;
		t_text += (i == 0 ? "" : ",") +
			(OXTBrowserListGetBoolean(p_list, i, t_bool) ? t_bool ? "true" : "false" :
			OXTBrowserListGetInteger(p_list, i, t_int) ? std::to_string(t_int) :
			OXTBrowserListGetDouble(p_list, i, t_double) ? std::to_string(t_double) :
			OXTBrowserListGetUTF8String(p_list, i, t_string) ? "'" + std::string(t_string) + "'" :
			OXTBrowserListGetList(p_list, i, t_list) ? text_of(t_list) :
			OXTBrowserListGetDictionary(p_list, i, t_dictionary) ? text_of(t_dictionary) : std::string());
		free(t_string);
	}
	return "[" + t_text + "]";
}

static void on_call(void *, OXTBrowserRef, const char *p_handler, OXTBrowserListRef p_params) { hear(p_handler + text_of(p_params)); }
static void on_progress(void *, OXTBrowserRef, const char *p_url, uint32_t p_progress) { hear("progress " + std::string(p_url) + " " + std::to_string(p_progress)); }
static void on_page(void *, OXTBrowserRef, OXTBrowserNavigationEventType p_type, OXTBrowserNavigationState p_state, bool, const char *p_url, const char *p_error)
{
	hear(std::string(p_type == kOXTBrowserNavigationEventTypeNavigate ? "navigate " : "load ") +
		(p_state == kOXTBrowserNavigationStateBegin ? "begin " : p_state == kOXTBrowserNavigationStateComplete ? "complete " :
		p_state == kOXTBrowserNavigationStateFailed ? "failed " : "unhandled ") + p_url + (p_error != nullptr ? std::string(" ") + p_error : ""));
}

static OXTBrowserRef make_browser()
{
	OXTBrowserFactoryRef t_factory;
	OXTBrowserRef t_browser = nullptr;
	if (!OXTBrowserFactoryGet("WebView", t_factory) || !OXTBrowserFactoryCreateBrowser(t_factory, nullptr, nullptr, t_browser))
	{
		puts("no browser");
		exit(1);
	}
	OXTBrowserSetJavaScriptHandler(t_browser, on_call, nullptr);
	OXTBrowserSetNavigationHandler(t_browser, on_page, nullptr);
	OXTBrowserSetProgressHandler(t_browser, on_progress, nullptr);
	return t_browser;
}

////////////////////////////////////////////////////////////////////////////////
// What Java calls

#define NATIVE(name) Java_com_runrev_android_libraries_LibBrowserWebView_##name
extern "C" {
void NATIVE(doCallJSHandler)(JNIEnv *, jobject, jstring, jobject);
void NATIVE(doJSExecutionResult)(JNIEnv *, jobject, jstring, jstring);
void NATIVE(doStartedLoading)(JNIEnv *, jobject, jstring);
void NATIVE(doFinishedLoading)(JNIEnv *, jobject, jstring);
void NATIVE(doLoadingError)(JNIEnv *, jobject, jstring, jstring);
void NATIVE(doUnsupportedScheme)(JNIEnv *, jobject, jstring);
void NATIVE(doProgressChanged)(JNIEnv *, jobject, jstring, jint);
}

static jstring lend(const char *p_text)
{
	if (p_text == nullptr)
		return nullptr;
	Java t_string = std::make_shared<JavaObject>(JavaObject::kString);
	t_string->text = p_text;
	return env().Lend(t_string);
}

// One of Java's calls, in the thread that calls this. Gives the error that it ends with, as Java's code would get it
static std::string java_calls(jobject p_view, std::function<void(jobject p_this)> p_call)
{
	p_call(env().Lend(p_view->object));
	if (env().most_borrowed > 512)
		wrong("Java", "has more than 512 things borrowed by one thread");
	for (jobject t_object : env().borrowed)
		delete t_object;
	env().borrowed.clear();
	std::string t_error;
	t_error.swap(env().error);
	return t_error;
}

// The same in another thread, which this one waits for
static std::string another_thread_calls(jobject p_view, std::function<void(jobject p_this)> p_call)
{
	std::string t_error;
	std::thread([&] { t_error = java_calls(p_view, p_call); }).join();
	return t_error;
}

static std::string page_calls(jobject p_view, const char *p_handler, Java p_params)
{
	return another_thread_calls(p_view, [&](jobject p_this) { NATIVE(doCallJSHandler)(&env(), p_this, lend(p_handler), env().Lend(p_params)); });
}

static void page_answers(jobject p_view, const std::string& p_tag, const char *p_result)
{
	another_thread_calls(p_view, [&](jobject p_this) { NATIVE(doJSExecutionResult)(&env(), p_this, lend(p_tag.c_str()), lend(p_result)); });
}

////////////////////////////////////////////////////////////////////////////////
// A page's values, as Java's JSON reads them

static Java of_kind(JavaObject::Kind p_kind) { return std::make_shared<JavaObject>(p_kind); }
static Java text(const char *p_text) { Java t = of_kind(JavaObject::kString); t->text = p_text; return t; }
static Java number(double p_number)
{
	bool t_is_whole = p_number == (double)(int64_t)p_number;
	Java t = of_kind(!t_is_whole ? JavaObject::kDouble : p_number >= INT32_MIN && p_number <= INT32_MAX ? JavaObject::kInteger : JavaObject::kLong);
	t->number = p_number;
	return t;
}
static Java list(std::vector<Java> p_values)
{
	Java t = of_kind(JavaObject::kArray);
	for (auto& t_value : p_values)
		t->items.emplace_back("", t_value);
	return t;
}
static Java object(std::vector<std::pair<std::string, Java>> p_items) { Java t = of_kind(JavaObject::kObject); t->items = p_items; return t; }

static Java nested(bool p_is_list, int p_levels, Java p_last)
{
	for (int i = 0; i < p_levels; i++)
		p_last = p_is_list ? list({p_last}) : object({{"v", p_last}});
	return p_last;
}

static int s_made_at_start = 0;

static void nothing_left(const std::string& p_when)
{
	expect("what was made and is still there, " + p_when, s_made, s_made_at_start);
	expect("texts of Java's that are still there, " + p_when, s_texts, 0);
	expect("things of Java's that all threads have, " + p_when, s_global.size(), 1);
}

int main()
{
	s_queue.Open();
	OXTBrowserLibrarySetWaitFunction(wait);
	OXTBrowserRef t_browser = make_browser();
	jobject t_view = (jobject)OXTBrowserGetNativeLayer(t_browser);
	s_made_at_start = s_made;

	// What happens to a page, and a call of the page's in between, in the order in which Java says it
	java_calls(t_view, [](jobject p_this) { NATIVE(doStartedLoading)(&env(), p_this, lend("http://a/")); });
	java_calls(t_view, [](jobject p_this) { NATIVE(doProgressChanged)(&env(), p_this, lend("http://a/"), 50); });
	page_calls(t_view, "early", list({}));
	java_calls(t_view, [](jobject p_this) { NATIVE(doFinishedLoading)(&env(), p_this, lend("http://a/")); });
	page_calls(t_view, "late", list({}));
	java_calls(t_view, [](jobject p_this) { NATIVE(doLoadingError)(&env(), p_this, lend("http://b/"), lend("no such host")); });
	java_calls(t_view, [](jobject p_this) { NATIVE(doUnsupportedScheme)(&env(), p_this, lend("tel:1")); });
	expect("before the engine waits", heard(), "");
	s_queue.Dispatch(false);
	expect("the order", heard(), "navigate begin http://a/; load begin http://a/; progress http://a/ 50; early[]; load complete http://a/; navigate complete http://a/; late[]; "
		"load failed http://b/ no such host; navigate failed http://b/ no such host; navigate unhandled tel:1");

	// (The page that the browser makes for an HTML text, and a page that has no address yet)
	for (const char *t_url : {"http://libbrowser_dummy_url/", (const char *)nullptr})
	{
		java_calls(t_view, [&](jobject p_this) { NATIVE(doStartedLoading)(&env(), p_this, lend(t_url)); });
		java_calls(t_view, [&](jobject p_this) { NATIVE(doFinishedLoading)(&env(), p_this, lend(t_url)); });
		java_calls(t_view, [&](jobject p_this) { NATIVE(doLoadingError)(&env(), p_this, lend(t_url), lend("no")); });
		java_calls(t_view, [&](jobject p_this) { NATIVE(doProgressChanged)(&env(), p_this, lend(t_url), 10); });
	}
	s_queue.Dispatch(false);
	expect("pages that nobody hears of", heard(), "");
	nothing_left("after the pages");

	// Values
	auto given = [&](std::vector<Java> p_values) {
		std::string t_error = page_calls(t_view, "", list(p_values));
		s_queue.Dispatch(false);
		std::string t_heard = heard();
		return t_error.empty() ? t_heard : t_heard + t_error;
	};
	Java t_true = of_kind(JavaObject::kBoolean); t_true->number = 1;
	expect("nothing", given({}), "[]");
	expect("values of each kind", given({number(-7), number(1.5), t_true, of_kind(JavaObject::kBoolean), text("x"), of_kind(JavaObject::kNull),
			list({number(3), text("b"), of_kind(JavaObject::kNull)}), object({{"a", number(1)}, {"b", list({t_true})}, {"c", object({{"d", number(2)}})}})}),
		"[-7,1.500000,true,false,'x',,[3,'b',],{a:1,b:[true],c:{d:2}}]");
	expect("whole numbers", given({number(0), number(2147483647.0), number(-2147483648.0), number(2147483648.0), number(4294967296.0), number(-2147483649.0), number(9007199254740991.0)}),
		"[0,2147483647,-2147483648,2147483648.000000,4294967296.000000,-2147483649.000000,9007199254740991.000000]");
	expect("a list and an object with nothing in them", given({list({}), object({})}), "[[],{}]");

	std::string t_too_deep = "java/lang/IllegalArgumentException: A script can't have lists and objects more than 198 deep";
	expect("198 lists, one in the other", given({nested(true, 198, number(1))}), "[" + repeated("[", 198) + "1" + repeated("]", 198) + "]");
	expect("198 objects", given({nested(false, 198, number(1))}), "[" + repeated("{v:", 198) + "1" + repeated("}", 198) + "]");
	expect("199 lists", given({nested(true, 199, number(1))}), t_too_deep);
	expect("199 objects", given({nested(false, 199, number(1))}), t_too_deep);
	expect("2000 objects", given({number(1), nested(false, 2000, number(1))}), t_too_deep);
	expect("198 twice, side by side", given({nested(true, 198, number(1)), nested(false, 198, number(1))}),
		"[" + repeated("[", 198) + "1" + repeated("]", 198) + "," + repeated("{v:", 198) + "1" + repeated("}", 198) + "]");
	expect("how often a script was told that there is no memory", s_script_told, 0);
	nothing_left("after the values");

	// A script of the app's in the page: the answer comes from another thread, before the script's tag is known here, or while the engine waits
	char *t_result = nullptr;
	s_page_runs = [](jobject p_view, std::string p_tag) { page_answers(p_view, p_tag, "42"); };
	expect("an answer that comes at once", OXTBrowserEvaluateJavaScript(t_browser, "6 * 7", t_result) && t_result != nullptr ? t_result : "none", "42");
	free(t_result); t_result = nullptr;
	std::thread t_page;
	s_page_runs = [&](jobject p_view, std::string p_tag) {
		t_page = std::thread([=] {
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
			page_answers(p_view, "1", "an older one's");
			page_calls(p_view, "meanwhile", list({}));
			page_answers(p_view, p_tag, "late");
		});
	};
	expect("an answer that comes later", OXTBrowserEvaluateJavaScript(t_browser, "x", t_result) && t_result != nullptr ? t_result : "none", "late");
	t_page.join();
	expect("a call that comes before the answer", heard(), "meanwhile[]");
	free(t_result); t_result = nullptr;
	s_page_runs = [](jobject p_view, std::string p_tag) { page_answers(p_view, p_tag, nullptr); };
	expect("an answer that is none", OXTBrowserEvaluateJavaScript(t_browser, "undefined", t_result) ? t_result != nullptr ? t_result : "none" : "no", "none");
	nothing_left("after the answers");

	// Each request for memory finds none, in turn: what is said comes whole, or not at all, and then the script is told
	OXTBrowserLibrarySetAllocator([](size_t p_size, void *&r_memory) { return gives() && (r_memory = malloc(p_size)) != nullptr; });
	OXTBrowserLibrarySetReallocator([](void *p_memory, size_t p_size, void *&r_memory) { void *t = gives() ? realloc(p_memory, p_size) : nullptr; if (t != nullptr) r_memory = t; return t != nullptr; });
	struct { const char *what; std::function<void(jobject)> call; std::string heard; } t_calls[] = {
		{"a call", [&](jobject p_this) { NATIVE(doCallJSHandler)(&env(), p_this, lend("f"), env().Lend(list({number(1), text("b"), object({{"c", list({number(3)})}, {"d", text("e")}})}))); },
			"f[1,'b',{c:[3],d:'e'}]"},
		{"a page", [&](jobject p_this) { NATIVE(doLoadingError)(&env(), p_this, lend("http://c/"), lend("gone")); }, "load failed http://c/ gone; navigate failed http://c/ gone"},
	};
	for (auto& t_call : t_calls)
	{
		int t_none_for = 1;
		for (; t_none_for < 1000; t_none_for++)
		{
			std::string t_when = std::string(t_call.what) + " without request " + std::to_string(t_none_for);
			s_script_told = 0; s_requests = 0; s_none_for = t_none_for;
			expect("the error that Java gets, " + t_when, another_thread_calls(t_view, t_call.call), "");
			bool t_had_all = s_requests < t_none_for;
			s_none_for = 0;
			s_queue.Dispatch(false);
			expect(t_when, heard(), t_had_all ? t_call.heard : "");
			expect("how often the script was told, " + t_when, s_script_told, t_had_all ? 0 : 1);
			nothing_left(t_when);
			if (t_had_all)
				break;
		}
		if (t_none_for < 3 || t_none_for == 1000)
			wrong(t_call.what, "the requests for memory were not counted");
	}
	s_page_runs = [](jobject, std::string) {};
	s_requests = 0; s_none_for = 1;
	expect("no memory for a script's tag", OXTBrowserEvaluateJavaScript(t_browser, "x", t_result), false);
	s_none_for = 0;

	// Many calls of the page, first while the engine is busy with something else, and then as it is at work
	{
		std::string t_expected;
		for (int i = 0; i < 52000; i++)
			t_expected += (i == 0 ? "b[" : "; b[") + std::to_string(i) + "]";
		std::thread([&] {
			for (int i = 0; i < 52000; i++)
				java_calls(t_view, [&](jobject p_this) { NATIVE(doCallJSHandler)(&env(), p_this, lend("b"), env().Lend(list({number(i)}))); });
		}).join();
		s_queue.Dispatch(false);
		expect("52000 calls", heard(), t_expected);
		nothing_left("after the calls that waited");
	}
	{
		std::atomic<bool> t_done(false);
		std::thread t_other([&] {
			for (int i = 0; i < 2000; i++)
				java_calls(t_view, [&](jobject p_this) { NATIVE(doCallJSHandler)(&env(), p_this, lend("n"), env().Lend(list({number(i)}))); });
			t_done = true;
		});
		std::string t_expected;
		for (int i = 0; i < 2000; i++)
			t_expected += (i == 0 ? "n[" : "; n[") + std::to_string(i) + "]";
		while (!t_done)
			if (!s_queue.Dispatch(false))
				OXTBrowserRelease(make_browser());
		t_other.join();
		s_queue.Dispatch(false);
		expect("2000 calls", heard(), t_expected);
		nothing_left("after the many calls");
	}

	// A browser that is gone before the engine comes to what its page said, which says something else then
	OXTBrowserRef t_other_browser = make_browser();
	jobject t_other_view = env().NewGlobalRef((jobject)OXTBrowserGetNativeLayer(t_other_browser));
	java_calls(t_other_view, [](jobject p_this) { NATIVE(doStartedLoading)(&env(), p_this, lend("http://d/")); });
	OXTBrowserRelease(t_other_browser);
	java_calls(t_other_view, [](jobject p_this) { NATIVE(doFinishedLoading)(&env(), p_this, lend("http://d/")); });
	env().DeleteGlobalRef(t_other_view);
	s_queue.Dispatch(false);
	expect("a browser that is gone", heard(), "");
	nothing_left("after a browser that is gone");

	// The engine ends before it comes to what a page said, and the page goes on
	page_calls(t_view, "last", list({text("x")}));
	s_queue.Close();
	nothing_left("as the engine has ended");
	s_script_told = 0;
	page_calls(t_view, "after the last", list({text("x")}));
	java_calls(t_view, [](jobject p_this) { NATIVE(doFinishedLoading)(&env(), p_this, lend("http://a/")); });
	nothing_left("after the engine has ended");
	expect("what is heard then", heard(), "");
	// (If the app starts the engine again, its first script would get an error that is none of its own)
	expect("how often a script was told then", s_script_told, 0);

	OXTBrowserRelease(t_browser);
	expect("views that are left", s_global.size(), 0);
	if (s_failed == 0)
		puts("all passed");
	return s_failed != 0;
}
'''


@unittest.skipUnless(os.name != 'nt' and shutil.which('g++'), 'needs g++ for Linux or a Mac: it builds what Android has')
class AndroidBrowser(unittest.TestCase):
    def test_what_java_says(self):
        work = tempfile.mkdtemp(prefix='oxt-android-browser-')
        self.addCleanup(shutil.rmtree, work, ignore_errors=True)
        for name, text in (('jni.h', JNI), ('program.cpp', PROGRAM)):
            with open(os.path.join(work, name), 'w', encoding='utf-8') as f:
                f.write(text)
        built = os.path.join(work, 'program')
        system = ['-D_MACOSX', '-DTARGET_PLATFORM_MACOS_X'] if sys.platform == 'darwin' else ['-D_LINUX', '-DTARGET_PLATFORM_LINUX']
        made = subprocess.run(
            ['g++', '-std=c++17', '-O1', '-w', '-DNDEBUG', '-pthread', *system, '-I' + work,
             *('-I' + os.path.join(REPO, *name.split('/')) for name in ('libbrowser/include', 'libbrowser/src', 'libcore/include', 'engine/src')),
             os.path.join(work, 'program.cpp'),
             *(os.path.join(REPO, *name.split('/')) for name in
               ('libbrowser/src/libbrowser_android.cpp', 'libbrowser/src/libbrowser.cpp', 'libbrowser/src/libbrowser_value.cpp',
                'libbrowser/src/libbrowser_memory.cpp', 'libcore/src/core.cpp', 'engine/src/notificationqueue.cpp')),
             '-o', built],
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True)
        self.assertEqual(made.returncode, 0, made.stdout[-4000:])
        run = subprocess.run([built], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True, timeout=120)
        self.assertEqual((run.returncode, run.stdout.strip()), (0, 'all passed'), run.stdout[-4000:])


if __name__ == '__main__':
    unittest.main()
