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

// The engine's half of the CEF browser on Windows: loads libbrowser-cef.dll
// from where libcef.dll is (Externals/CEF, or CEF in a build folder) and
// makes its browser factory (libbrowser_cef_dll.h says why it is a DLL).
// If the DLL is missing, or from another build, the factory is not
// available, as when libcef.dll was missing before.

#include <core.h>
#include <libbrowser.h>

#include "libbrowser_internal.h"
#include "libbrowser_cef_dll.h"

// The engine's (engine/src/util.cpp)
extern "C" void *OXTSupportLibraryLoad(const char *p_path);
extern "C" void OXTSupportLibraryUnload(void *p_handle);
extern "C" char *OXTSupportLibraryCopyNativePath(void *p_handle);
extern "C" void *OXTSupportLibraryLookupSymbol(void *p_handle, const char *p_symbol);

static bool OXTBrowserCefListCreate(OXTBrowserListRef &r_list, uint32_t p_size)
{
	return OXTBrowserListCreate(r_list, p_size);
}

static bool OXTBrowserCefDictionaryCreate(OXTBrowserDictionaryRef &r_dict, uint32_t p_size)
{
	return OXTBrowserDictionaryCreate(r_dict, p_size);
}

static void *s_cef_library = nullptr;
static OXTBrowserCefCreateFactoryFunc s_create_factory = nullptr;

static bool OXTBrowserCefLoadLibrary()
{
	if (s_create_factory != nullptr)
		return true;

	// The order __OXTCefGetLibraryPath looks for libcef in
	const char *t_paths[] =
	{
		"./CEF/" kOXTBrowserCefLibraryName,
		"./Externals/CEF/" kOXTBrowserCefLibraryName,
	};

	for (const char *t_path : t_paths)
	{
		void *t_library = OXTSupportLibraryLoad(t_path);
		if (t_library == nullptr)
			continue;

		void *t_symbol = OXTSupportLibraryLookupSymbol(t_library, kOXTBrowserCefCreateFactoryName);
		if (t_symbol == nullptr)
		{
			OXTSupportLibraryUnload(t_library);
			continue;
		}

		// Kept loaded for the life of the process: CEF cannot be started
		// again in one process once it has shut down
		s_cef_library = t_library;
		s_create_factory = reinterpret_cast<OXTBrowserCefCreateFactoryFunc>(t_symbol);
		return true;
	}

	return false;
}

bool OXTCefBrowserFactoryCreate(OXTBrowserFactoryRef &r_factory)
{
	if (!OXTBrowserCefLoadLibrary())
		return false;

	OXTBrowserCefHost t_host = {};
	t_host.version = kOXTBrowserCefHostVersion;
	t_host.size = sizeof(OXTBrowserCefHost);

	t_host.memory_allocate = OXTBrowserMemoryAllocate;
	t_host.memory_reallocate = OXTBrowserMemoryReallocate;
	t_host.memory_deallocate = OXTBrowserMemoryDeallocate;

	t_host.add_runloop_action = OXTBrowserAddRunloopAction;
	t_host.remove_runloop_action = OXTBrowserRemoveRunloopAction;
	t_host.runloop_wait = OXTBrowserRunloopWait;
	t_host.runloop_break_wait = OXTBrowserRunloopBreakWait;
	t_host.tell_no_memory = OXTBrowserTellNoMemory;

	t_host.list_create = OXTBrowserCefListCreate;
	t_host.list_retain = OXTBrowserListRetain;
	t_host.list_release = OXTBrowserListRelease;
	t_host.list_set_boolean = OXTBrowserListSetBoolean;
	t_host.list_set_integer = OXTBrowserListSetInteger;
	t_host.list_set_double = OXTBrowserListSetDouble;
	t_host.list_set_utf8_string = OXTBrowserListSetUTF8String;
	t_host.list_set_list = OXTBrowserListSetList;
	t_host.list_set_dictionary = OXTBrowserListSetDictionary;
	t_host.dictionary_create = OXTBrowserCefDictionaryCreate;
	t_host.dictionary_release = OXTBrowserDictionaryRelease;
	t_host.dictionary_set_boolean = OXTBrowserDictionarySetBoolean;
	t_host.dictionary_set_integer = OXTBrowserDictionarySetInteger;
	t_host.dictionary_set_double = OXTBrowserDictionarySetDouble;
	t_host.dictionary_set_utf8_string = OXTBrowserDictionarySetUTF8String;
	t_host.dictionary_set_list = OXTBrowserDictionarySetList;
	t_host.dictionary_set_dictionary = OXTBrowserDictionarySetDictionary;

	t_host.library_load = OXTSupportLibraryLoad;
	t_host.library_unload = OXTSupportLibraryUnload;
	t_host.library_copy_native_path = OXTSupportLibraryCopyNativePath;
	t_host.library_lookup_symbol = OXTSupportLibraryLookupSymbol;

	OXTBrowserFactoryRef t_factory = nullptr;
	if (!s_create_factory(&t_host, &t_factory) || t_factory == nullptr)
		return false;

	r_factory = t_factory;
	return true;
}
