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

// libbrowser-cef.dll: the CEF browser factory, and libbrowser's shared
// functions forwarded to the engine's (libbrowser_cef_dll.h says why)

#include <core.h>
#include <libbrowser.h>

#include "libbrowser_internal.h"
#include "libbrowser_cef_dll.h"

#include <string.h>

extern bool OXTCefBrowserFactoryCreate(OXTBrowserFactoryRef &r_factory);

static OXTBrowserCefHost s_host;
static bool s_have_host = false;

extern "C" __declspec(dllexport)
bool MCBrowserCefCreateFactory(const OXTBrowserCefHost *p_host, OXTBrowserFactoryRef *r_factory)
{
	if (p_host == nullptr || r_factory == nullptr)
		return false;
	if (p_host->version != kOXTBrowserCefHostVersion || p_host->size != sizeof(OXTBrowserCefHost))
		return false;

	// The engine passes the same functions each time
	memcpy(&s_host, p_host, sizeof(OXTBrowserCefHost));
	s_have_host = true;

	return OXTCefBrowserFactoryCreate(*r_factory);
}

////////////////////////////////////////////////////////////////////////////////
// libbrowser_memory.cpp

bool OXTBrowserMemoryAllocate(size_t p_size, void *&r_mem)
{
	return s_host.memory_allocate(p_size, r_mem);
}

bool OXTBrowserMemoryReallocate(void *p_mem, size_t p_new_size, void *&r_new_mem)
{
	return s_host.memory_reallocate(p_mem, p_new_size, r_new_mem);
}

void OXTBrowserMemoryDeallocate(void *p_mem)
{
	s_host.memory_deallocate(p_mem);
}

void OXTBrowserMemoryClear(void *p_mem, size_t p_size)
{
	memset(p_mem, 0, p_size);
}

////////////////////////////////////////////////////////////////////////////////
// libbrowser.cpp

bool OXTBrowserAddRunloopAction(OXTBrowserRunloopCallback p_callback, void *p_context)
{
	return s_host.add_runloop_action(p_callback, p_context);
}

void OXTBrowserRemoveRunloopAction(OXTBrowserRunloopCallback p_callback, void *p_context)
{
	// OXTCefFinalise may run after a failed start, before any host was kept
	if (s_have_host)
		s_host.remove_runloop_action(p_callback, p_context);
}

bool OXTBrowserRunloopWait()
{
	return s_host.runloop_wait();
}

void OXTBrowserRunloopBreakWait()
{
	s_host.runloop_break_wait();
}

void OXTBrowserTellNoMemory(void)
{
	s_host.tell_no_memory();
}

////////////////////////////////////////////////////////////////////////////////
// libbrowser_value.cpp

bool OXTBrowserListCreate(OXTBrowserListRef &r_list, uint32_t p_size)
{
	return s_host.list_create(r_list, p_size);
}

OXTBrowserListRef OXTBrowserListRetain(OXTBrowserListRef p_list)
{
	return s_host.list_retain(p_list);
}

void OXTBrowserListRelease(OXTBrowserListRef p_list)
{
	s_host.list_release(p_list);
}

bool OXTBrowserListSetBoolean(OXTBrowserListRef p_list, uint32_t p_index, bool p_value)
{
	return s_host.list_set_boolean(p_list, p_index, p_value);
}

bool OXTBrowserListSetInteger(OXTBrowserListRef p_list, uint32_t p_index, int32_t p_value)
{
	return s_host.list_set_integer(p_list, p_index, p_value);
}

bool OXTBrowserListSetDouble(OXTBrowserListRef p_list, uint32_t p_index, double p_value)
{
	return s_host.list_set_double(p_list, p_index, p_value);
}

bool OXTBrowserListSetUTF8String(OXTBrowserListRef p_list, uint32_t p_index, const char *p_value)
{
	return s_host.list_set_utf8_string(p_list, p_index, p_value);
}

bool OXTBrowserListSetList(OXTBrowserListRef p_list, uint32_t p_index, OXTBrowserListRef p_value)
{
	return s_host.list_set_list(p_list, p_index, p_value);
}

bool OXTBrowserListSetDictionary(OXTBrowserListRef p_list, uint32_t p_index, OXTBrowserDictionaryRef p_value)
{
	return s_host.list_set_dictionary(p_list, p_index, p_value);
}

bool OXTBrowserDictionaryCreate(OXTBrowserDictionaryRef &r_dict, uint32_t p_size)
{
	return s_host.dictionary_create(r_dict, p_size);
}

void OXTBrowserDictionaryRelease(OXTBrowserDictionaryRef p_dict)
{
	s_host.dictionary_release(p_dict);
}

bool OXTBrowserDictionarySetBoolean(OXTBrowserDictionaryRef p_dict, const char *p_key, bool p_value)
{
	return s_host.dictionary_set_boolean(p_dict, p_key, p_value);
}

bool OXTBrowserDictionarySetInteger(OXTBrowserDictionaryRef p_dict, const char *p_key, int32_t p_value)
{
	return s_host.dictionary_set_integer(p_dict, p_key, p_value);
}

bool OXTBrowserDictionarySetDouble(OXTBrowserDictionaryRef p_dict, const char *p_key, double p_value)
{
	return s_host.dictionary_set_double(p_dict, p_key, p_value);
}

bool OXTBrowserDictionarySetUTF8String(OXTBrowserDictionaryRef p_dict, const char *p_key, const char *p_value)
{
	return s_host.dictionary_set_utf8_string(p_dict, p_key, p_value);
}

bool OXTBrowserDictionarySetList(OXTBrowserDictionaryRef p_dict, const char *p_key, OXTBrowserListRef p_value)
{
	return s_host.dictionary_set_list(p_dict, p_key, p_value);
}

bool OXTBrowserDictionarySetDictionary(OXTBrowserDictionaryRef p_dict, const char *p_key, OXTBrowserDictionaryRef p_value)
{
	return s_host.dictionary_set_dictionary(p_dict, p_key, p_value);
}

////////////////////////////////////////////////////////////////////////////////
// engine/src/util.cpp: libbrowser_cef.cpp and the weak stubs of libcef
// (libcefstubs.cpp) name these

extern "C" void *OXTSupportLibraryLoad(const char *p_path)
{
	return s_have_host ? s_host.library_load(p_path) : nullptr;
}

// engine/src/util.h's signature (libbrowser_cef.cpp declares it returning
// void *, which it never reads)
extern "C" void OXTSupportLibraryUnload(void *p_handle)
{
	if (s_have_host)
		s_host.library_unload(p_handle);
}

extern "C" void *OXTSupportLibraryLookupSymbol(void *p_handle, const char *p_symbol)
{
	return s_have_host ? s_host.library_lookup_symbol(p_handle, p_symbol) : nullptr;
}

extern "C" char *OXTSupportLibraryCopyNativePath(void *p_handle)
{
	return s_have_host ? s_host.library_copy_native_path(p_handle) : nullptr;
}
