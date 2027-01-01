/* Copyright (C) 2003-2015 LiveCode Ltd.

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

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "diagnostics.h"
#include "dispatch.h"
#include "osspec.h"
#include "startup.h"
#include "system.h"

#include "util.h"

////////////////////////////////////////////////////////////////////////////////

/* Why a library didn't load. When several extensions are tried, the reason
 * from a file that is there but didn't load (a missing dependency, the wrong
 * architecture) says more than the others not being there, so it is kept. */
struct OXTULibraryLoadFailure
{
    OXTAutoStringRef reason;
    bool file_exists = false;
};

static bool
OXTU_path_has_extension(OXTStringRef p_path)
{
    uindex_t t_sep;
    if (!OXTStringLastIndexOfChar(p_path,
                                 '/',
                                 UINDEX_MAX,
                                 kOXTStringOptionCompareExact,
                                 t_sep))
    {
        t_sep = 0;
    }
    
    uindex_t t_ext;
    return OXTStringFirstIndexOfChar(p_path,
                                    '.',
                                    t_sep,
                                    kOXTStringOptionCompareExact,
                                    t_ext);
}

#if defined(_LINUX_DESKTOP)
// Why the engine cannot use a library that it has just loaded for a stack or an
// extension, or nullptr. GTK 2 and GTK 3 have
// types of the same names, and a program has one of each name: the first widget
// that a library makes with GTK 2 beside this engine's GTK 3 waits for its type
// for ever, and the engine with it. So the engine that uses GTK 3 takes no
// library that needs GTK 2, itself or for another one. (An engine without
// windows has not started its GTK. GTK 3 knows GTK 2 by the same function.)
static OXTStringRef OXTLinuxLibraryUnfit(OXTSLibraryRef p_library)
{
#ifdef _LINUX_GTK3
	if (OXTStartupHasUI() && OXTSLibraryLookupSymbol(p_library, OXTSTR("gtk_progress_get_type")) != nullptr)
		return OXTSTR("it uses GTK 2, which cannot be in one program with this engine's GTK 3");
#endif
	return nullptr;
}
#endif

static bool
__OXTU_library_load_verbatim(OXTStringRef p_path,
                            OXTSLibraryRef& r_library,
                            OXTULibraryLoadFailure& x_failure)
{
    if (!OXTSLibraryCreateWithPath(p_path,
                                  r_library))
    {
        OXTAutoErrorRef t_error;
        OXTErrorCatch(&t_error);
        OXTLog("OXTU_library_load failed for %@", p_path);
        
        if (!x_failure.file_exists)
        {
            x_failure.file_exists = OXTS_exists(p_path, true) ||
                                    OXTS_exists(p_path, false);
            x_failure.reason.Reset(t_error.IsSet() ?
                                   OXTErrorGetMessage(*t_error) :
                                   nullptr);
        }
        
        return false;
    }
    
#if defined(_LINUX_DESKTOP)
    // OXT-Beyond: a library that the engine cannot use beside its own is not
    // used
    OXTStringRef t_unfit = OXTLinuxLibraryUnfit(r_library);
    if (t_unfit != nullptr)
    {
        OXTValueRelease(r_library);
        r_library = nullptr;
        x_failure.file_exists = true;
        x_failure.reason.Reset(t_unfit);
        // (a stack's externals that cannot be loaded are left out without a word)
        OXTDiagnosticsWriteEngineLine("%@ was not loaded: %@", p_path, t_unfit);
        return false;
    }
#endif
    
    return true;
}

static bool
__OXTU_library_load_adding_extension(OXTStringRef p_path,
                                    const char *p_extension,
                                    OXTSLibraryRef& r_library,
                                    OXTULibraryLoadFailure& x_failure)
{
    OXTAutoStringRef t_library_path;
    if (!OXTStringFormat(&t_library_path,
                        "%@.%s",
                        p_path,
                        p_extension))
    {
        return false;
    }
    return __OXTU_library_load_verbatim(*t_library_path,
                                       r_library,
                                       x_failure);
}

static bool
__OXTU_library_map_path(OXTStringRef p_path,
                       OXTStringRef& r_mapped_library_path)
{
    // If the path does not begin with './', then we are done.
    if (!OXTStringBeginsWithCString(p_path,
                                   reinterpret_cast<const char_t *>("./"),
                                   kOXTStringOptionCompareExact))
    {
        r_mapped_library_path = OXTValueRetain(p_path);
        return true;
    }
    
    // Extract the base path (i.e. remove the ./)
    OXTAutoStringRef t_base_path;
    if (!OXTStringCopySubstring(p_path,
                               OXTRangeMake(2, UINDEX_MAX),
                               &t_base_path))
    {
        return false;
    }
    
    // Apply any mappings which are present.
    OXTAutoStringRef t_mapped_path;
    if (OXTdispatcher == nullptr ||
        !OXTdispatcher->fetchlibrarymapping(*t_base_path,
                                           &t_mapped_path))
    {
        // If there is no mapping, restore the original path including ./
        // if it was there.
        t_mapped_path = p_path;
    }
    
    // If the mapped path does not begin with './', then we just resolve.
    OXTAutoStringRef t_unresolved_library_path;
    if (OXTStringBeginsWithCString(*t_mapped_path,
                                  reinterpret_cast<const char_t *>("./"),
                                  kOXTStringOptionCompareExact))
    {
        
        // Concatenate the mapped path onto the app code path
        if (!OXTStringFormat(&t_unresolved_library_path,
                            "%@/%@",
                            OXTStartupGetCodePath(),
                            *t_mapped_path))
        {
            return false;
        }
    }
    else
    {
        t_unresolved_library_path = *t_mapped_path;
    }
    
    // resolve the oath to ensure that all '.' and '..' type components are
    // removed. (otherwise things might go awry if we have a //?/ type path on
    // Windows).
    if (!OXTS_resolvepath(*t_unresolved_library_path,
                         r_mapped_library_path))
    {
        return false;
    }
    
    return true;
}

OXTSLibraryRef OXTU_library_load(OXTStringRef p_path,
                              OXTStringRef *r_reason)
{
    if (r_reason != nullptr)
        *r_reason = nullptr;
    
    // If the path is not absolute, apply the internal mapping to the name.
    // This uses any mapping section in the standalone capsule, and ensures
    // that revsecurity and revpdfprinter map correctly.
    OXTAutoStringRef t_library_path;
    if (!__OXTU_library_map_path(p_path,
                                &t_library_path))
    {
        OXTAutoErrorRef t_error;
        OXTErrorCatch(&t_error);
        return nullptr;
    }

    OXTLog("OXTU_library_load %@ -> %@",
        p_path,
        *t_library_path);
    
    // If the path already has an extension, we don't need to add one. Otherwise
    // we try the various appropriate extensions per-platform.
    OXTSAutoLibraryRef t_library;
    OXTULibraryLoadFailure t_failure;
    if (OXTU_path_has_extension(*t_library_path))
    {
        __OXTU_library_load_verbatim(*t_library_path,
                                    &t_library,
                                    t_failure);
    }
    else
    {
#if defined(__MAC__)
        __OXTU_library_load_adding_extension(*t_library_path,
                                            "framework",
                                            &t_library,
                                            t_failure);
        if (!t_library.IsSet())
            __OXTU_library_load_adding_extension(*t_library_path,
                                                "bundle",
                                                &t_library,
                                                t_failure);
        if (!t_library.IsSet())
            __OXTU_library_load_adding_extension(*t_library_path,
                                                "dylib",
                                                &t_library,
                                                t_failure);
#elif defined(__WINDOWS__)
        __OXTU_library_load_adding_extension(*t_library_path,
                                            "dll",
                                            &t_library,
                                            t_failure);
#elif defined(__LINUX__) || defined(__ANDROID__) || defined(__EMSCRIPTEN__)
        __OXTU_library_load_adding_extension(*t_library_path,
                                            "so",
                                            &t_library,
                                            t_failure);
#else
#       error OXTU_library_load not implemented for this platform
#endif
    }
    
    if (!t_library.IsSet() &&
        r_reason != nullptr)
    {
        *r_reason = t_failure.reason.Take();
    }
    
    return t_library.Take();
}

void OXTU_library_unload(OXTSLibraryRef p_module)
{
    if (p_module != nullptr)
        OXTValueRelease(p_module);
}

void *OXTU_library_lookup(OXTSLibraryRef p_module,
                         OXTStringRef p_symbol)
{
    return OXTSLibraryLookupSymbol(p_module,
                                  p_symbol);
}

//////////

void *OXTSupportLibraryLoad(const char *p_name_cstr)
{
    OXTAutoStringRef t_name;
    if (!OXTStringCreateWithBytes(reinterpret_cast<const byte_t *>(p_name_cstr),
                                 OXTCStringLength(p_name_cstr),
                                 kOXTStringEncodingUTF8,
                                 false,
                                 &t_name))
    {
        return nullptr;
    }

    OXTSAutoLibraryRef t_module;
    &t_module = OXTU_library_load(*t_name);
    if (!t_module.IsSet())
    {
        // try a relative path
        OXTAutoStringRef t_relative_filename;
        if (OXTStringFormat(&t_relative_filename, "./%@", *t_name))
        {
            &t_module = OXTU_library_load(*t_relative_filename);
        }
    }
    
    if (!t_module.IsSet())
    {
        return nullptr;
    }
    
    return t_module.Take();
}

void OXTSupportLibraryUnload(void *p_handle)
{
    OXTU_library_unload(static_cast<OXTSLibraryRef>(p_handle));
}

char *OXTSupportLibraryCopyNativePath(void *p_handle)
{
    OXTAutoStringRef t_path;
    if (!OXTSLibraryCopyPath(static_cast<OXTSLibraryRef>(p_handle),
                            &t_path))
    {
        return nullptr;
    }

    OXTAutoStringRef t_native_path;
    if (!OXTS_pathtonative(*t_path,
                          &t_native_path))
    {
        return nullptr;
    }

    char *t_path_str;
    if (!OXTStringConvertToUTF8String(*t_native_path,
                                     t_path_str))
    {
        return nullptr;
    }

    return t_path_str;
}

void *OXTSupportLibraryLookupSymbol(void *p_handle,
                                   const char *p_symbol_cstr)
{
    OXTAutoStringRef t_symbol;
    if (!OXTStringCreateWithBytes(reinterpret_cast<const byte_t *>(p_symbol_cstr),
                                 OXTCStringLength(p_symbol_cstr),
                                 kOXTStringEncodingUTF8,
                                 false,
                                 &t_symbol))
    {
        return nullptr;
    }
 
    return OXTU_library_lookup(static_cast<OXTSLibraryRef>(p_handle),
                              *t_symbol);
}

////////////////////////////////////////////////////////////////////////////////

// AL-2015-02-10: [[ Standalone Inclusions ]] Add functions to fetch relative paths present
//  in the resource mapping array of OXTdispatcher.
// (dispatch.h; only the paths of libraries are looked up in it)
void OXTDispatch::addlibrarymapping(OXTStringRef p_mapping)
{
    OXTAutoStringRef t_name, t_target;
    OXTNewAutoNameRef t_name_as_nameRef;

    if (!OXTStringDivideAtChar(p_mapping, ':', kOXTStringOptionCompareExact, &t_name, &t_target)
            || !OXTNameCreate(*t_name, &t_name_as_nameRef))
        return;

    OXTMust(OXTArrayStoreValue(m_library_mapping, false, *t_name_as_nameRef, *t_target));
}

// SN-2015-04-07: [[ Bug 15164 ]] Change p_name to be a StringRef.
bool OXTDispatch::fetchlibrarymapping(OXTStringRef p_name, OXTStringRef& r_path)
{
    OXTNewAutoNameRef t_name;
    OXTStringRef t_value;

    if (!OXTNameCreate(p_name, &t_name))
        return false;

    // m_library_mapping only stores strings (function above)
    if (!OXTArrayFetchValue(m_library_mapping, false, *t_name, (OXTValueRef&)t_value))
        return false;

    if (OXTStringIsEmpty(t_value))
        return false;

    r_path = OXTValueRetain(t_value);
    return true;
}

bool OXTDispatch::haslibrarymapping(OXTStringRef p_name)
{
    OXTAutoStringRef t_mapping;
    return fetchlibrarymapping(p_name, &t_mapping);
}
