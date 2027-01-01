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

// The browser widget's CEF code on Windows, in a DLL of its own
//
// CEF 156's headers need C++20, which the engine is not compiled as (and
// could not be when this DLL was made: until December 2026 its compiler was
// Visual Studio 2017's, v141). On Windows the CEF half of libbrowser
// (libbrowser_cef.cpp, libbrowser_cef_win.cpp, CEF's C++ wrapper) is
// compiled as C++20 into libbrowser-cef.dll, which the engine loads from
// Externals/CEF the first time a script makes a browser
// (libbrowser_cef_loader_win.cpp).
//
// What crosses between the two:
//
// - OXTBrowserFactory, OXTBrowser and the handlers, as C++ objects called
//   through their virtual functions. One compiler, Visual Studio 2022's,
//   makes both modules (and Microsoft's toolsets v140 to v143 lay out
//   classes and vtables alike), and each object is deleted by the module
//   that made it (OXTBrowserRefCounted::Destroy is virtual).
// - Everything libbrowser keeps one of, which the DLL must not have a
//   second copy of: the memory functions the engine set, the run loop
//   actions and wait functions, and the lists and dictionaries of values
//   handed to the JavaScript handler. The engine passes its own functions
//   for these in OXTBrowserCefHost, and the DLL's copies of them only
//   forward (libbrowser_cef_dll_win.cpp).
// - UTF-8 strings the DLL returns (a property's value, a script's result),
//   which the engine frees with free(): both modules link the static
//   Universal CRT, whose malloc and free use the process heap, in Release.
//   (Debug builds of the two would not agree: the debug CRT keeps its own
//   records of each module's blocks.)
//
// Nothing else is shared: the DLL links its own copy of libCore, and the
// weak stubs of libcef load libcef.dll through the engine's support library
// functions, as they did inside the engine.

#ifndef __LIBBROWSER_CEF_DLL_H__
#define __LIBBROWSER_CEF_DLL_H__

#include <libbrowser.h>

#include <stddef.h>
#include <stdint.h>

// Bumped whenever OXTBrowserCefHost or the factory's interface changes: the
// DLL refuses a host of another version, so an engine and a DLL from
// different builds fail to make a browser instead of crashing
#define kOXTBrowserCefHostVersion 2

#define kOXTBrowserCefLibraryName "libbrowser-cef"
#define kOXTBrowserCefCreateFactoryName "MCBrowserCefCreateFactory"

struct OXTBrowserCefHost
{
	uint32_t version;
	uint32_t size;

	// libbrowser_memory.cpp
	OXTBrowserAllocator memory_allocate;
	OXTBrowserReallocator memory_reallocate;
	OXTBrowserDeallocator memory_deallocate;

	// libbrowser.cpp
	bool (*add_runloop_action)(OXTBrowserRunloopCallback p_callback, void *p_context);
	void (*remove_runloop_action)(OXTBrowserRunloopCallback p_callback, void *p_context);
	bool (*runloop_wait)(void);
	void (*runloop_break_wait)(void);
	void (*tell_no_memory)(void);

	// libbrowser_value.cpp
	bool (*list_create)(OXTBrowserListRef &r_list, uint32_t p_size);
	OXTBrowserListRef (*list_retain)(OXTBrowserListRef p_list);
	void (*list_release)(OXTBrowserListRef p_list);
	bool (*list_set_boolean)(OXTBrowserListRef p_list, uint32_t p_index, bool p_value);
	bool (*list_set_integer)(OXTBrowserListRef p_list, uint32_t p_index, int32_t p_value);
	bool (*list_set_double)(OXTBrowserListRef p_list, uint32_t p_index, double p_value);
	bool (*list_set_utf8_string)(OXTBrowserListRef p_list, uint32_t p_index, const char *p_value);
	bool (*list_set_list)(OXTBrowserListRef p_list, uint32_t p_index, OXTBrowserListRef p_value);
	bool (*list_set_dictionary)(OXTBrowserListRef p_list, uint32_t p_index, OXTBrowserDictionaryRef p_value);
	bool (*dictionary_create)(OXTBrowserDictionaryRef &r_dict, uint32_t p_size);
	void (*dictionary_release)(OXTBrowserDictionaryRef p_dict);
	bool (*dictionary_set_boolean)(OXTBrowserDictionaryRef p_dict, const char *p_key, bool p_value);
	bool (*dictionary_set_integer)(OXTBrowserDictionaryRef p_dict, const char *p_key, int32_t p_value);
	bool (*dictionary_set_double)(OXTBrowserDictionaryRef p_dict, const char *p_key, double p_value);
	bool (*dictionary_set_utf8_string)(OXTBrowserDictionaryRef p_dict, const char *p_key, const char *p_value);
	bool (*dictionary_set_list)(OXTBrowserDictionaryRef p_dict, const char *p_key, OXTBrowserListRef p_value);
	bool (*dictionary_set_dictionary)(OXTBrowserDictionaryRef p_dict, const char *p_key, OXTBrowserDictionaryRef p_value);

	// The engine's (engine/src/util.cpp), which the weak stubs of libcef
	// and the search for libcef.dll use
	void *(*library_load)(const char *p_path);
	void (*library_unload)(void *p_handle);
	char *(*library_copy_native_path)(void *p_handle);
	void *(*library_lookup_symbol)(void *p_handle, const char *p_symbol);
};

// libbrowser-cef.dll's one export: checks the host's version, keeps its
// functions and makes the CEF browser factory (OXTCefBrowserFactoryCreate)
typedef bool (*OXTBrowserCefCreateFactoryFunc)(const OXTBrowserCefHost *p_host, OXTBrowserFactoryRef *r_factory);

#endif
