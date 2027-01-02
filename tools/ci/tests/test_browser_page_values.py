# Copyright (C) 2026 OXT-Beyond contributors.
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

"""What a page gives a handler of a script (liveCode.clicked(this)), when it
has itself in it.

Each element of a page has what it is in, and that has the element. Such a
value was followed without an end: with CEF the page's own process ended, and
the browser was empty, and with the Mac's WebKit the program itself did. Now
the page gets an error with CEF, as it does with WebKitGTK, and on the Mac
the widget says that it can't convert the parameters, as for every value that
no script can have.

CEF takes 198 lists and objects that are one in the other, no more, and a
page that gives as many still gets them through.

Here the functions of the two browsers are taken out of their files, and built
and run with a page's values that are made up.

    python3 -m unittest discover -s tools/ci/tests -p 'test_browser_page_values.py'
"""

import os
import shutil
import subprocess
import sys
import tempfile
import unittest

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))
SOURCES = os.path.join(REPO, 'libbrowser', 'src')


def between(name, first, last):
    """What a file has from the line with first to the one before last."""
    with open(os.path.join(SOURCES, name), encoding='utf-8') as f:
        text = f.read()
    start = text.rindex('\n', 0, text.index(first)) + 1
    return text[start:text.rindex('\n', 0, text.index(last, start)) + 1]


# A page's values, and what is looked for in both browsers
VALUES = r'''
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

struct Value
{
	enum Kind { kUndefined, kNull, kBool, kNumber, kString, kArray, kObject, kSymbol } kind;
	double number = 0;
	std::string text;
	// (a page can have a function that gives the value: that is how it has itself in it)
	typedef std::function<std::shared_ptr<Value>()> Get;
	std::vector<std::pair<std::string, Get>> items;

	explicit Value(Kind p_kind) : kind(p_kind) {}
	virtual ~Value() {}
};

static int s_failed = 0;

static void expect(const char *p_what, const std::string& p_found, const std::string& p_expected)
{
	if (p_found == p_expected)
		return;
	printf("%s: \"%.300s\", not \"%.300s\"\n", p_what, p_found.c_str(), p_expected.c_str());
	s_failed++;
}

static std::string repeated(const char *p_text, int p_times)
{
	std::string t_all;
	for (int i = 0; i < p_times; i++)
		t_all += p_text;
	return t_all;
}

static int finish()
{
	if (s_failed == 0)
		puts("all passed");
	return s_failed != 0;
}
'''

CEF = VALUES + r'''
////////////////////////////////////////////////////////////////////////////////
// What the functions use of CEF

template <class T> using CefRefPtr = std::shared_ptr<T>;
typedef std::string CefString;

struct CefV8Value: public Value
{
	using Value::Value;
	bool IsBool() { return kind == kBool; }
	// (the numbers from 2147483648 to 4294967295 are ints as well)
	bool IsInt() { return kind == kNumber && number >= INT32_MIN && number <= UINT32_MAX && number == (double)(int64_t)number; }
	bool IsUInt() { return IsInt(); }
	bool IsDouble() { return kind == kNumber; }
	bool IsString() { return kind == kString; }
	bool IsArray() { return kind == kArray; }
	bool IsObject() { return kind == kObject || kind == kArray; }
	bool GetBoolValue() { return number != 0; }
	int32_t GetIntValue() { return (int32_t)(int64_t)number; }
	uint32_t GetUIntValue() { return (uint32_t)(int64_t)number; }
	double GetDoubleValue() { return number; }
	CefString GetStringValue() { return text; }
	int GetArrayLength() { return (int)items.size(); }
	CefRefPtr<CefV8Value> GetValue(int p_index) { return std::static_pointer_cast<CefV8Value>(items[p_index].second()); }
	CefRefPtr<CefV8Value> GetValue(const CefString& p_key)
	{
		for (auto& t_item : items)
			if (t_item.first == p_key)
				return std::static_pointer_cast<CefV8Value>(t_item.second());
		return nullptr;
	}
	bool GetKeys(std::vector<CefString>& r_keys)
	{
		for (auto& t_item : items)
			r_keys.push_back(t_item.first);
		return true;
	}
};

typedef std::vector<CefRefPtr<CefV8Value>> CefV8ValueList;

struct CefV8Context
{
	int inside = 0;
	void Enter() { inside++; }
	void Exit() { inside--; }
};

struct CefDictionaryValue;

struct CefListValue
{
	std::vector<std::string> items;
	static CefRefPtr<CefListValue> Create() { return std::make_shared<CefListValue>(); }
	bool SetSize(size_t p_size) { items.resize(p_size); return true; }
	bool Set(size_t p_index, const std::string& p_text) { items[p_index] = p_text; return true; }
	bool SetBool(size_t p_index, bool p_value) { return Set(p_index, p_value ? "true" : "false"); }
	bool SetInt(size_t p_index, int p_value) { return Set(p_index, std::to_string(p_value)); }
	bool SetDouble(size_t p_index, double p_value) { return Set(p_index, std::to_string(p_value)); }
	bool SetString(size_t p_index, const CefString& p_value) { return Set(p_index, "'" + p_value + "'"); }
	bool SetList(size_t p_index, CefRefPtr<CefListValue> p_value) { return Set(p_index, p_value->Text()); }
	bool SetDictionary(size_t p_index, CefRefPtr<CefDictionaryValue> p_value);
	std::string Text()
	{
		std::string t_text = "[";
		for (size_t i = 0; i < items.size(); i++)
			t_text += (i == 0 ? "" : ",") + items[i];
		return t_text + "]";
	}
};

struct CefDictionaryValue
{
	std::string items;
	static CefRefPtr<CefDictionaryValue> Create() { return std::make_shared<CefDictionaryValue>(); }
	bool Set(const CefString& p_key, const std::string& p_text) { items += (items.empty() ? "" : ",") + p_key + ":" + p_text; return true; }
	bool SetBool(const CefString& p_key, bool p_value) { return Set(p_key, p_value ? "true" : "false"); }
	bool SetInt(const CefString& p_key, int p_value) { return Set(p_key, std::to_string(p_value)); }
	bool SetDouble(const CefString& p_key, double p_value) { return Set(p_key, std::to_string(p_value)); }
	bool SetString(const CefString& p_key, const CefString& p_value) { return Set(p_key, "'" + p_value + "'"); }
	bool SetList(const CefString& p_key, CefRefPtr<CefListValue> p_value) { return Set(p_key, p_value->Text()); }
	bool SetDictionary(const CefString& p_key, CefRefPtr<CefDictionaryValue> p_value) { return Set(p_key, p_value->Text()); }
	std::string Text() { return "{" + items + "}"; }
};

bool CefListValue::SetDictionary(size_t p_index, CefRefPtr<CefDictionaryValue> p_value) { return Set(p_index, p_value->Text()); }

// (String(x) of the page, which has no text for a symbol)
static bool OXTCefV8ValueConvertToString(CefRefPtr<CefV8Context>, CefRefPtr<CefV8Value>& x_value)
{
	if (x_value->kind == Value::kSymbol)
		return false;
	auto t_text = std::make_shared<CefV8Value>(Value::kString);
	t_text->text = x_value->kind == Value::kNull ? "null" : "undefined";
	x_value = t_text;
	return true;
}

////////////////////////////////////////////////////////////////////////////////

@FUNCTIONS@

////////////////////////////////////////////////////////////////////////////////

typedef CefRefPtr<CefV8Value> V;

static V number(double p_number) { V t = std::make_shared<CefV8Value>(Value::kNumber); t->number = p_number; return t; }
static V text(const char *p_text) { V t = std::make_shared<CefV8Value>(Value::kString); t->text = p_text; return t; }
static V of_kind(Value::Kind p_kind) { return std::make_shared<CefV8Value>(p_kind); }
static void add(V p_to, const char *p_key, V p_value) { p_to->items.emplace_back(p_key, [p_value] { return p_value; }); }

// So many lists (or objects), one in the other, with a value in the last one
static V nested(Value::Kind p_kind, int p_levels, V p_last)
{
	V t_value = p_last;
	for (int i = 0; i < p_levels; i++)
	{
		V t_outer = of_kind(p_kind);
		add(t_outer, "v", t_value);
		t_value = t_outer;
	}
	return t_value;
}

// What a handler gets for these, or what is said about it
static std::string given(const CefV8ValueList& p_values)
{
	auto t_context = std::make_shared<CefV8Context>();
	bool t_too_deep = false;
	CefRefPtr<CefListValue> t_list;
	bool t_success = OXTCefV8ListToList(t_context, p_values, t_too_deep, t_list);
	if (t_context->inside != 0)
		return "the page's context was not left";
	if (t_success != (t_list != nullptr) || (t_success && t_too_deep))
		return "a list and an error";
	return t_success ? t_list->Text() : t_too_deep ? "too deep" : "no value";
}

int main()
{
	V t_true = of_kind(Value::kBool); t_true->number = 1;
	V t_list = of_kind(Value::kArray);
	add(t_list, "0", number(3)); add(t_list, "1", text("b")); add(t_list, "2", of_kind(Value::kNull));
	V t_object = of_kind(Value::kObject);
	add(t_object, "a", number(1)); add(t_object, "b", t_list); add(t_object, "c", t_true);
	expect("nothing", given({}), "[]");
	expect("values of each kind", given({number(-7), number(1.5), t_true, text("x"), of_kind(Value::kUndefined), t_list, t_object}),
		"[-7,1.500000,true,'x','undefined',[3,'b','null'],{a:1,b:[3,'b','null'],c:true}]");
	// (Those that an int can't hold came as negative ones)
	expect("whole numbers", given({number(0), number(2147483647.0), number(-2147483648.0), number(2147483648.0), number(4294967295.0), number(4294967296.0), number(-2147483649.0)}),
		"[0,2147483647,-2147483648,2147483648.000000,4294967295.000000,4294967296.000000,-2147483649.000000]");
	expect("a list and an object with nothing in them", given({of_kind(Value::kArray), of_kind(Value::kObject)}), "[[],{}]");

	expect("198 lists, one in the other", given({nested(Value::kArray, 198, number(1))}), "[" + repeated("[", 198) + "1" + repeated("]", 198) + "]");
	expect("198 objects", given({nested(Value::kObject, 198, number(1))}), "[" + repeated("{v:", 198) + "1" + repeated("}", 198) + "]");
	expect("199 lists", given({nested(Value::kArray, 199, number(1))}), "too deep");
	expect("199 lists, the last one with nothing in it", given({nested(Value::kArray, 198, of_kind(Value::kArray))}), "too deep");
	expect("199 objects", given({nested(Value::kObject, 199, number(1))}), "too deep");
	expect("198 twice, side by side", given({nested(Value::kArray, 198, number(1)), nested(Value::kObject, 198, number(1))}),
		"[" + repeated("[", 198) + "1" + repeated("]", 198) + "," + repeated("{v:", 198) + "1" + repeated("}", 198) + "]");

	// (Each of the two in it would be followed again, at each level, if the first error did not end it)
	for (Value::Kind t_kind : {Value::kArray, Value::kObject})
	{
		V t_self = of_kind(t_kind);
		CefV8Value *t_pointer = t_self.get();
		for (const char *t_key : {"0", "1"})
			t_self->items.emplace_back(t_key, [t_pointer] { return std::shared_ptr<Value>(std::shared_ptr<Value>(), t_pointer); });
		expect("one that has itself in it", given({number(1), t_self, number(2)}), "too deep");
	}
	V t_endless = of_kind(Value::kObject);
	std::function<std::shared_ptr<Value>()> t_more = [&t_more] { V t = of_kind(Value::kObject); t->items.emplace_back("next", t_more); return t; };
	t_endless->items.emplace_back("next", t_more);
	expect("one that is a new one each time", given({t_endless}), "too deep");

	V t_gives_none = of_kind(Value::kObject);
	t_gives_none->items.emplace_back("a", [] { return nullptr; });
	expect("a property whose function gives an error", given({t_gives_none}), "no value");
	expect("a symbol", given({number(1), of_kind(Value::kSymbol)}), "no value");
	expect("a symbol in a list", given({nested(Value::kArray, 2, of_kind(Value::kSymbol))}), "no value");
	return finish();
}
'''

MAC = VALUES + r'''
#include <core.h>
#include "libbrowser_internal.h"

////////////////////////////////////////////////////////////////////////////////
// What the functions use of JavaScriptCore

typedef const struct OpaqueContext *JSContextRef;
typedef const Value *JSValueRef;
typedef Value *JSObjectRef;
typedef std::string *JSStringRef;
typedef std::vector<std::string> *JSPropertyNameArrayRef;
enum JSType { kJSTypeUndefined, kJSTypeNull, kJSTypeBoolean, kJSTypeNumber, kJSTypeString, kJSTypeObject, kJSTypeSymbol };

static int s_names = 0;
static int s_strings = 0;

static JSType JSValueGetType(JSContextRef, JSValueRef p_value)
{
	switch (p_value->kind)
	{
		case Value::kUndefined: return kJSTypeUndefined;
		case Value::kNull: return kJSTypeNull;
		case Value::kBool: return kJSTypeBoolean;
		case Value::kNumber: return kJSTypeNumber;
		case Value::kString: return kJSTypeString;
		case Value::kSymbol: return kJSTypeSymbol;
		default: return kJSTypeObject;
	}
}
static bool JSValueToBoolean(JSContextRef, JSValueRef p_value) { return p_value->number != 0; }
static double JSValueToNumber(JSContextRef, JSValueRef p_value, JSValueRef *) { return p_value->number; }
static JSStringRef JSValueToStringCopy(JSContextRef, JSValueRef p_value, JSValueRef *) { s_strings++; return new std::string(p_value->text); }
static void JSStringRelease(JSStringRef p_string) { s_strings--; delete p_string; }
static size_t JSStringGetMaximumUTF8CStringSize(JSStringRef p_string) { return 3 * p_string->size() + 1; }
static size_t JSStringGetUTF8CString(JSStringRef p_string, char *p_buffer, size_t p_size) { return snprintf(p_buffer, p_size, "%s", p_string->c_str()) + 1; }
static JSPropertyNameArrayRef JSObjectCopyPropertyNames(JSContextRef, JSObjectRef p_object)
{
	s_names++;
	auto t_names = new std::vector<std::string>;
	for (auto& t_item : p_object->items)
		t_names->push_back(t_item.first);
	return t_names;
}
static size_t JSPropertyNameArrayGetCount(JSPropertyNameArrayRef p_names) { return p_names->size(); }
static JSStringRef JSPropertyNameArrayGetNameAtIndex(JSPropertyNameArrayRef p_names, size_t p_index) { return &(*p_names)[p_index]; }
static void JSPropertyNameArrayRelease(JSPropertyNameArrayRef p_names) { s_names--; delete p_names; }
static JSValueRef JSObjectGetProperty(JSContextRef, JSObjectRef p_object, JSStringRef p_name, JSValueRef *)
{
	for (auto& t_item : p_object->items)
		if (t_item.first == *p_name)
			return t_item.second().get();
	return nullptr;
}

// (libbrowser.cpp has these, with the rest of a browser)
void OXTBrowserTellNoMemory() { puts("no memory"); }
@COUNTED@
////////////////////////////////////////////////////////////////////////////////

@FUNCTIONS@

////////////////////////////////////////////////////////////////////////////////

// So many objects, one in the other, with a number in the last one
static std::shared_ptr<Value> nested(int p_levels)
{
	auto t_value = std::make_shared<Value>(Value::kNumber);
	t_value->number = 7;
	for (int i = 0; i < p_levels; i++)
	{
		auto t_outer = std::make_shared<Value>(Value::kObject);
		t_outer->items.emplace_back("v", [t_value] { return t_value; });
		t_value = t_outer;
	}
	return t_value;
}

// How many dictionaries a script gets that are one in the other, or -1 for no value
static int levels_given(Value *p_object)
{
	OXTBrowserAutoValue t_value;
	if (!OXTJSObjectToBrowserValue(nullptr, p_object, kOXTJSMostLevels - 1, t_value))
		return -1;
	int t_levels = 1;
	OXTBrowserDictionaryRef t_dictionary;
	if (!OXTBrowserValueGetDictionary(t_value, t_dictionary))
		return -2;
	while (OXTBrowserDictionaryGetDictionary(t_dictionary, "v", t_dictionary))
		t_levels++;
	double t_number;
	return OXTBrowserDictionaryGetDouble(t_dictionary, "v", t_number) && t_number == 7 ? t_levels : -3;
}

int main()
{
	expect("one object", std::to_string(levels_given(nested(1).get())), "1");
	expect("1000 objects, one in the other", std::to_string(levels_given(nested(1000).get())), "1000");
	expect("1001 objects", std::to_string(levels_given(nested(1001).get())), "-1");

	Value t_self(Value::kObject);
	for (const char *t_key : {"a", "b"})
		t_self.items.emplace_back(t_key, [&t_self] { return std::shared_ptr<Value>(std::shared_ptr<Value>(), &t_self); });
	expect("one that has itself in it", std::to_string(levels_given(&t_self)), "-1");

	expect("names that are still there", std::to_string(s_names), "0");
	expect("texts that are still there", std::to_string(s_strings), "0");
	return finish();
}
'''


@unittest.skipUnless(shutil.which('g++'), 'needs g++')
class PageValues(unittest.TestCase):
    def setUp(self):
        self.work = tempfile.mkdtemp(prefix='oxt-page-values-')
        self.addCleanup(shutil.rmtree, self.work, ignore_errors=True)

    def build_and_run(self, program, functions, *more):
        source = os.path.join(self.work, 'values.cpp')
        with open(source, 'w', encoding='utf-8') as f:
            f.write(program.replace('@FUNCTIONS@', functions))
        built = os.path.join(self.work, 'values')
        made = subprocess.run(['g++', '-std=c++17', '-O1', '-w', '-DNDEBUG', source, *more, '-o', built],
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True)
        self.assertEqual(made.returncode, 0, made.stdout[-4000:])
        run = subprocess.run([built], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True, timeout=60)
        self.assertEqual((run.returncode, run.stdout.strip()), (0, 'all passed'), run.stdout[-4000:])

    def test_cef(self):
        self.build_and_run(CEF, between('libbrowser_cefprocess.cpp', 'enum { kOXTCefMostLevels', 'bool OXTCefHandleCallScript('))

    def test_the_mac_s_webkit(self):
        functions = between('libbrowser_osx_webview.mm', 'enum { kOXTJSMostLevels', '#define LIBBROWSER_DUMMY_URL')
        # (the one that takes WebKit's own object is Objective-C)
        start = functions.index('bool OXTWebScriptObjectToBrowserValue(')
        functions = functions[:start] + functions[functions.index('\n}\n', start) + 3:]
        self.assertIn('kOXTJSMostLevels - 1', between('libbrowser_osx_webview.mm', 'bool OXTWebScriptObjectToBrowserValue(WebScriptObject *p_obj, OXTBrowserValue &r_value)\n{', 'bool OXTJSBooleanToBrowserValue('))
        counted = between('libbrowser.cpp', 'OXTBrowserRefCounted::OXTBrowserRefCounted()', 'OXTBrowserBase::OXTBrowserBase(void)')
        system = ['-D_MACOSX', '-DTARGET_PLATFORM_MACOS_X'] if sys.platform == 'darwin' else ['-D_LINUX', '-DTARGET_PLATFORM_LINUX']
        self.build_and_run(MAC.replace('@COUNTED@', counted), functions, *system,
                           *(os.path.join(REPO, *name) for name in (('libbrowser', 'src', 'libbrowser_value.cpp'), ('libbrowser', 'src', 'libbrowser_memory.cpp'),
                                                                   ('libcore', 'src', 'core.cpp'))),
                           *('-I' + os.path.join(REPO, *name) for name in (('libbrowser', 'include'), ('libbrowser', 'src'), ('libcore', 'include'))))

    def test_cef_tells_the_page(self):
        body = between('libbrowser_cefprocess.cpp', 'class OXTCefLCFuncHandler', 'class OXTCefRenderApp')
        self.assertIn('if (t_too_deep)', body)
        self.assertLess(body.index('OXTCefSendHandlerMessage('), body.index('r_exception = "'))


if __name__ == '__main__':
    unittest.main()
