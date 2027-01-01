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

#include <foundation.h>
#include <foundation-auto.h>
#include <foundation-stdlib.h>

#include "foundation-private.h"
#include "foundation-hash.h"
#include "foundation-string-hash.h"

#if defined(__WINDOWS__)
#   include <Windows.h>
#endif

////////////////////////////////////////////////////////////////////////////////

#ifdef __LINUX__
const char *__OXTSysCharset;
#endif

////////////////////////////////////////////////////////////////////////////////

bool OXTInitialize(void)
{
    if (!__OXTMemoryInitialize())
        return false;
    
    if (!__OXTUnicodeInitialize())
        return false;
    
    if (!__OXTValueInitialize())
		return false;
    
	if (!__OXTStringInitialize())
		return false;
    
	if (!__OXTNameInitialize())
		return false;
    
    if (!__OXTErrorInitialize())
        return false;
    
    if (!__OXTTypeInfoInitialize())
        return false;
    
    if (!__OXTForeignValueInitialize())
        return false;
    
    if (!__OXTNumberInitialize())
        return false;
    
	if (!__OXTArrayInitialize())
		return false;
    
	if (!__OXTListInitialize())
		return false;
    
	if (!__OXTSetInitialize())
		return false;
    
    if (!__OXTDataInitialize())
        return false;
    
    if (!__OXTRecordInitialize())
        return false;
    
    if (!__OXTLocaleInitialize())
        return false;

    if (!__OXTProperListInitialize())
        return false;
    
    if (!__OXTStreamInitialize())
        return false;
    
    if (!__OXTJavaInitialize())
        return false;
    
    if (!__OXTObjcInitialize())
        return false;

	return true;
}

void OXTFinalize(void)
{
    __OXTStreamFinalize();
    __OXTProperListFinalize();
	__OXTLocaleFinalize();
    __OXTRecordFinalize();
    __OXTDataFinalize();
    __OXTSetFinalize();
	__OXTListFinalize();
	__OXTArrayFinalize();
    __OXTNumberFinalize();
    __OXTForeignValueFinalize();
    __OXTTypeInfoFinalize();
    __OXTErrorFinalize();
	__OXTNameFinalize();
	__OXTStringFinalize();
    __OXTUnicodeFinalize();
    __OXTJavaFinalize();
    __OXTObjcFinalize();

    // Finalize values last
	__OXTValueFinalize();
    __OXTMemoryFinalize();
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
hash_t OXTHashBool(bool b)
{
    return hash_t(b);
}

OXT_DLLEXPORT_DEF
hash_t OXTHashInteger(integer_t i)
{
	return OXTHashInt(i);
}

OXT_DLLEXPORT_DEF
hash_t
OXTHashUInteger (uinteger_t i)
{
	return OXTHashInt(i);
}

OXT_DLLEXPORT_DEF
hash_t
OXTHashSize (ssize_t i)
{
	return OXTHashInt(i);
}

OXT_DLLEXPORT_DEF
hash_t
OXTHashUSize (size_t i)
{
	return OXTHashInt(i);
}

OXT_DLLEXPORT_DEF
hash_t
OXTHashInt64(int64_t i)
{
	return OXTHashInt(i);
}

hash_t
OXTHashUInt64(uint64_t i)
{
	return OXTHashInt(i);
}
OXT_DLLEXPORT_DEF
hash_t OXTHashPointer(const void *p)
{
	return OXTHashInt(reinterpret_cast<uintptr_t>(p));
}

OXT_DLLEXPORT_DEF
hash_t OXTHashDouble(double d)
{
    return OXTHashFloatingPoint(d);
}

OXT_DLLEXPORT_DEF
hash_t OXTHashBytes(const void *p_bytes, size_t length)
{
    OXTHashBytesContext t_context;
    t_context.consume(reinterpret_cast<const byte_t *>(p_bytes), length);
    return t_context;
}

OXT_DLLEXPORT_DEF
hash_t OXTHashBytes(OXTSpan<const byte_t> p_bytes)
{
    return OXTHashBytes(p_bytes.data(), p_bytes.size());
}

OXT_DLLEXPORT_DEF
hash_t OXTHashBytesStream(hash_t p_start, const void *p_bytes, size_t length)
{
    OXTHashBytesContext t_context(p_start);
    t_context.consume(reinterpret_cast<const byte_t *>(p_bytes), length);
    return t_context;
}

OXT_DLLEXPORT_DEF
hash_t OXTHashBytesStream(hash_t p_start, OXTSpan<const byte_t> p_bytes)
{
    return OXTHashBytesStream(p_start, p_bytes.data(), p_bytes.size());
}

template <typename CodeUnit>
static hash_t hash_chars(CodeUnit *p_chars, size_t char_count)
{
    OXTHashCharsContext t_context;
    while (char_count-- > 0) t_context.consume(*p_chars++);
    return t_context;
}

OXT_DLLEXPORT_DEF
hash_t OXTHashNativeChars(const char_t *chars, size_t char_count)
{
    return hash_chars(chars, char_count);
}

OXT_DLLEXPORT_DEF
hash_t OXTHashNativeChars(OXTSpan<const char_t> p_chars)
{
    return hash_chars(p_chars.data(), p_chars.size());
}

OXT_DLLEXPORT
hash_t OXTHashChars(const unichar_t *chars, size_t char_count)
{
    return hash_chars(chars, char_count);
}

OXT_DLLEXPORT_DEF
hash_t OXTHashChars(OXTSpan<const unichar_t> p_chars)
{
    return hash_chars(p_chars.data(), p_chars.size());
}

////////////////////////////////////////////////////////////////////////////////
