/*                                                                     -*-c++-*-
 Copyright (C) 2015 LiveCode Ltd.
 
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

////////////////////////////////////////////////////////////////////////////////

#include <foundation.h>
#include <foundation-auto.h>

////////////////////////////////////////////////////////////////////////////////

OXTTypeInfoRef kOXTNativeCStringTypeInfo;
OXTTypeInfoRef kOXTWStringTypeInfo;
OXTTypeInfoRef kOXTUTF8StringTypeInfo;

extern "C" OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTNativeCStringTypeInfo(void) { return kOXTNativeCStringTypeInfo; }
extern "C" OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTWStringTypeInfo(void) { return kOXTWStringTypeInfo; }
extern "C" OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTUTF8StringTypeInfo(void) { return kOXTUTF8StringTypeInfo; }

OXTTypeInfoRef kOXTForeignZStringNullErrorTypeInfo;

////////////////////////////////////////////////////////////////////////////////

/* Reject strings that contain nul characters; we can't convert
 * them to nul-terminated wide character strings without data
 * loss. */
static bool
OXTForeignEvalStringNonNull (OXTStringRef t_string)
{
	/* Reject strings that contain nul characters; we can't convert
	 * them to nul-terminated wide character strings without data
	 * loss. */
	uindex_t t_ignored;
	if (OXTStringFirstIndexOfChar (t_string, 0, 0,
	                              kOXTStringOptionCompareExact, t_ignored))
	{
		OXTErrorCreateAndThrow (kOXTForeignZStringNullErrorTypeInfo, nil);
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////

static bool __cbuffer_initialize(void *contents)
{
    *(void **)contents = nil;
    return true;
}

static void __cbuffer_finalize(void *contents)
{
    free(*(void **)contents);
}

static bool __cbuffer_defined(void *contents)
{
    return *(void **)contents != nil;
}

static bool __cbuffer_move(const OXTForeignTypeDescriptor*, void *from, void *to)
{
    *(void **)to = *(void **)from;
    return true;
}

////////////////////////////////////////////////////////////////////////////////

static bool __cstring_copy(const OXTForeignTypeDescriptor*, void *from, void *to)
{
    if (*(void **)from == nil)
    {
        *(void **)to = nil;
        return true;
    }

    const char *t_old_string = *(char **) from;
    
    uindex_t t_length;
    t_length = (uindex_t)strlen(t_old_string) + 1;
    
    char *t_new_string;
    if (!OXTMemoryNewArray(t_length, t_new_string))
        return false;
    
    OXTMemoryCopy(t_new_string, t_old_string, t_length);
    
    *(char **)to = t_new_string;
    
    return true;
}

static bool __cstring_equal(const OXTForeignTypeDescriptor*, void *left, void *right, bool& r_equal)
{
    const char *t_left = *(char **)left;
    const char *t_right = *(char **)right;
    if (t_left == nil || t_right == nil)
        r_equal = t_left == t_right;
    else
        r_equal = strcmp(t_left, t_right) == 0;
    return true;
}

static bool __cstring_hash(const OXTForeignTypeDescriptor*, void *value, hash_t& r_hash)
{
    if (*(void **)value == nil)
    {
        r_hash = 0;
        return true;
    }
    
    const char *t_value = *(char **)value;
    r_hash = OXTHashBytes(t_value, strlen(t_value));
    
    return true;
}

static bool __nativecstring_import(const OXTForeignTypeDescriptor*, void *contents, bool release, OXTValueRef& r_value)
{
    if (release)
        return OXTStringCreateWithCStringAndRelease(*(char **)contents, (OXTStringRef&)r_value);
    
    return OXTStringCreateWithCString(*(const char **)contents, (OXTStringRef&)r_value);
}

static bool __nativecstring_export(const OXTForeignTypeDescriptor*, OXTValueRef value, bool release, void *contents)
{
	if (!OXTForeignEvalStringNonNull ((OXTStringRef) value))
		return false;

    char *t_cstring_value;
    if (!OXTStringConvertToCString((OXTStringRef)value, t_cstring_value))
        return false;
    
    if (release)
        OXTValueRelease(value);
    
    *(char **)contents = t_cstring_value;
    
    return true;
}

////////////////////////////////////////////////////////////////////////////////

/* Compute length excluding trailing nul */
static size_t
__wstring_len (const unichar_t *value)
{
	uindex_t len;
	for (len = 0; value[len] != 0; ++len);
	return len;
}

static bool
__wstring_copy (const OXTForeignTypeDescriptor*,
                void *from,
                void *to)
{
	if (nil == *(void **) from)
	{
		*(void **)to = nil;
		return true;
	}

	const unichar_t *t_old_string = *(unichar_t **) from;

	/* Allocate enough space for string + trailing nul */
	uindex_t t_length;
	t_length = (uindex_t)(1 + __wstring_len (t_old_string));

	unichar_t *t_new_string;
	if (!OXTMemoryNewArray (t_length, t_new_string))
		return false;

	OXTMemoryCopy (t_new_string, t_old_string, t_length * sizeof (unichar_t));

	*(unichar_t **)to = t_new_string;

	return true;
}

static bool
__wstring_equal (const OXTForeignTypeDescriptor*,
                 void *left,
                 void *right,
                 bool & r_equal)
{
	const unichar_t *t_left = *(unichar_t **) left;
	const unichar_t *t_right = *(unichar_t **) right;

	if (nil == t_left || nil == t_right)
	{
		r_equal = t_left == t_right;
		return true;
	}

	size_t i = 0;
	while (t_left[i] != 0 && t_left[i] == t_right[i])
		++i;
	r_equal = t_left[i] == t_right[i];
	return true;
}

static bool
__wstring_hash (const OXTForeignTypeDescriptor*,
                void *value,
                hash_t & r_hash)
{
	if (nil == *(void **)value)
	{
		r_hash = 0;
		return true;
	}

	const unichar_t *t_value = *(unichar_t **) value;
	r_hash = OXTHashBytes (t_value, __wstring_len (t_value) * sizeof(unichar_t));
	return true;
}

static bool
__wstring_import (const OXTForeignTypeDescriptor*,
                  void *contents,
                  bool release,
                  OXTValueRef & r_value)
{
	if (release)
		return OXTStringCreateWithWStringAndRelease (*(unichar_t **) contents,
		                                            (OXTStringRef &) r_value);
	else
		return OXTStringCreateWithWString(*(const unichar_t **) contents,
		                                 (OXTStringRef &) r_value);
}

static bool
__wstring_export (const OXTForeignTypeDescriptor*,
                  OXTValueRef value,
                  bool release,
                  void *contents)
{
	if (!OXTForeignEvalStringNonNull ((OXTStringRef) value))
		return false;

	unichar_t *t_wstring_value;
	if (!OXTStringConvertToWString ((OXTStringRef) value, t_wstring_value))
		return false;

	if (release)
		OXTValueRelease (value);

	*(unichar_t **)contents = t_wstring_value;

	return true;
}

////////////////////////////////////////////////////////////////////////////////

static bool
__utf8string_import (const OXTForeignTypeDescriptor*,
                     void *contents,
                     bool release,
                     OXTValueRef & r_value)
{
	char *t_utf8string;
	t_utf8string = *(char **) contents;

	if (release)
		return OXTStringCreateWithBytesAndRelease((byte_t*)t_utf8string, t_utf8string?(uindex_t)strlen(t_utf8string):0, kOXTStringEncodingUTF8, false, (OXTStringRef&)r_value);
	else
		return OXTStringCreateWithBytes((byte_t*)t_utf8string, t_utf8string?(uindex_t)strlen(t_utf8string):0, kOXTStringEncodingUTF8, false, (OXTStringRef&)r_value);
}

static bool
__utf8string_export (const OXTForeignTypeDescriptor*,
                     OXTValueRef value,
                     bool release,
                     void *contents)
{
	if (!OXTForeignEvalStringNonNull ((OXTStringRef) value))
		return false;
	
	char *t_utf8string_value;
	if (!OXTStringConvertToUTF8String((OXTStringRef)value, t_utf8string_value))
		return false;
	
	if (release)
		OXTValueRelease (value);
	
	*(char **)contents = t_utf8string_value;
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

static bool __build_typeinfo(const char *p_name, OXTForeignTypeDescriptor *p_desc, OXTTypeInfoRef& r_typeinfo)
{
    OXTAutoStringRef t_name_string;
    if (!OXTStringCreateWithCString(p_name, &t_name_string))
        return false;
    OXTNewAutoNameRef t_name_name;
    if (!OXTNameCreate(*t_name_string, &t_name_name))
        return false;
	
	if (!OXTNamedForeignTypeInfoCreate(*t_name_name, p_desc, r_typeinfo))
		return false;
    
    return true;
}

////////////////////////////////////////////////////////////////////////////////

extern "C" bool com_livecode_foreign_Initialize(void)
{
    OXTForeignPrimitiveType p;
    OXTForeignTypeDescriptor d;
    d . size = sizeof(char *);
    d . basetype = kOXTNullTypeInfo;
    d . bridgetype = kOXTStringTypeInfo;
    p = kOXTForeignPrimitiveTypePointer;
    d . layout = &p;
    d . layout_size = 1;
    d . initialize = __cbuffer_initialize;
    d . finalize = __cbuffer_finalize;
    d . defined = __cbuffer_defined;
    d . move = __cbuffer_move;
    d . copy = __cstring_copy;
    d . equal = __cstring_equal;
    d . hash = __cstring_hash;
    d . doimport = __nativecstring_import;
    d . doexport = __nativecstring_export;
    d . describe = nullptr;
    d . promotedtype = kOXTNullTypeInfo;
    d . promote = nullptr;
    if (!__build_typeinfo("com.livecode.foreign.NativeCString", &d, kOXTNativeCStringTypeInfo))
        return false;

	d . size = sizeof(unichar_t *);
	d . basetype = kOXTNullTypeInfo;
	d . bridgetype = kOXTStringTypeInfo;
	p = kOXTForeignPrimitiveTypePointer;
	d . layout = &p;
	d . layout_size = 1;
	d . initialize = __cbuffer_initialize;
	d . finalize = __cbuffer_finalize;
	d . defined = __cbuffer_defined;
	d . move = __cbuffer_move;
	d . copy = __wstring_copy;
	d . equal = __wstring_equal;
	d . hash = __wstring_hash;
	d . doimport = __wstring_import;
	d . doexport = __wstring_export;
    d . describe = nullptr;
    d . promotedtype = kOXTNullTypeInfo;
    d . promote = nullptr;
	if (!__build_typeinfo("com.livecode.foreign.WString", &d, kOXTWStringTypeInfo))
		return false;

	d . size = sizeof(char *);
	d . basetype = kOXTNullTypeInfo;
	d . bridgetype = kOXTStringTypeInfo;
	p = kOXTForeignPrimitiveTypePointer;
	d . layout = &p;
	d . layout_size = 1;
	d . initialize = __cbuffer_initialize;
	d . finalize = __cbuffer_finalize;
	d . defined = __cbuffer_defined;
	d . move = __cbuffer_move;
	d . copy = __cstring_copy;
	d . equal = __cstring_equal;
	d . hash = __cstring_hash;
	d . doimport = __utf8string_import;
	d . doexport = __utf8string_export;
    d . describe = nullptr;
    d . promotedtype = kOXTNullTypeInfo;
    d . promote = nullptr;
	if (!__build_typeinfo("com.livecode.foreign.UTF8String", &d, kOXTUTF8StringTypeInfo))
		return false;
	
	/* ---------- */

	if (!OXTNamedErrorTypeInfoCreate (OXTNAME("com.livecode.foreign.NullInZStringError"), OXTNAME("foreign"), OXTSTR("cannot export char U+0000 in nul-terminated string buffer"), kOXTForeignZStringNullErrorTypeInfo))
		return false;

    return true;
}

extern "C" void com_livecode_foreign_Finalize(void)
{
    OXTValueRelease(kOXTNativeCStringTypeInfo);
	OXTValueRelease(kOXTWStringTypeInfo);
	OXTValueRelease(kOXTUTF8StringTypeInfo);

	OXTValueRelease(kOXTForeignZStringNullErrorTypeInfo);
}

////////////////////////////////////////////////////////////////////////////////
