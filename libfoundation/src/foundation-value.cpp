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

#include "foundation-private.h"

////////////////////////////////////////////////////////////////////////////////

static bool __OXTValueInter(__OXTValue *value, bool release, OXTValueRef& r_unique_value);
static void __OXTValueUninter(__OXTValue *value);

////////////////////////////////////////////////////////////////////////////////

OXTTypeInfoRef __OXTCustomValueResolveTypeInfo(__OXTValue *p_value)
{
    __OXTCustomValue *t_value;
    t_value = (__OXTCustomValue*)p_value;
    return __OXTTypeInfoResolve(t_value -> typeinfo);
}

OXT_DLLEXPORT_DEF
bool OXTValueCreateCustom(OXTTypeInfoRef p_typeinfo, size_t p_extra_bytes, OXTValueRef& r_value)
{
	__OXTAssertIsTypeInfo(p_typeinfo);

	__OXTValue *t_value;
	if (!__OXTValueCreate(kOXTValueTypeCodeCustom, sizeof(__OXTCustomValue) + p_extra_bytes, t_value))
		return false;

	__OXTCustomValue *self;
	self = (__OXTCustomValue *)t_value;
	self -> typeinfo = OXTValueRetain(p_typeinfo);

	r_value = self;
	
	return true;
}

OXT_DLLEXPORT_DEF
OXTValueTypeCode OXTValueGetTypeCode(OXTValueRef p_value)
{
	__OXTValue *self = (__OXTValue *)p_value;

	OXTAssert(self != nil);
    __OXTAssertIsValue(self);

	return __OXTValueGetTypeCode(self);
}

OXT_DLLEXPORT_DEF
OXTTypeInfoRef OXTValueGetTypeInfo(OXTValueRef p_value)
{
	OXTAssert(p_value != nil);
    __OXTAssertIsValue(p_value);
    
    switch(OXTValueGetTypeCode(p_value))
    {
        case kOXTValueTypeCodeNull:
            return kOXTNullTypeInfo;
        case kOXTValueTypeCodeBoolean:
            return kOXTBooleanTypeInfo;
        case kOXTValueTypeCodeNumber:
            return kOXTNumberTypeInfo;
        case kOXTValueTypeCodeName:
            return kOXTNameTypeInfo;
        case kOXTValueTypeCodeString:
            return kOXTStringTypeInfo;
        case kOXTValueTypeCodeData:
            return kOXTDataTypeInfo;
        case kOXTValueTypeCodeArray:
            return kOXTArrayTypeInfo;
        case kOXTValueTypeCodeList:
            return kOXTListTypeInfo;
        case kOXTValueTypeCodeSet:
            return kOXTSetTypeInfo;
        case kOXTValueTypeCodeProperList:
            return kOXTProperListTypeInfo;
        case kOXTValueTypeCodeCustom:
            return ((__OXTCustomValue *)p_value) -> typeinfo;
        case kOXTValueTypeCodeRecord:
            return ((__OXTRecord *)p_value) -> typeinfo;
        case kOXTValueTypeCodeHandler:
            return ((__OXTHandler *)p_value) -> typeinfo;
        case kOXTValueTypeCodeError:
            return ((__OXTError *)p_value) -> typeinfo;
        case kOXTValueTypeCodeForeignValue:
            return ((__OXTForeignValue *)p_value) -> typeinfo;
    }
    
    OXTLog("%p, %d", p_value, OXTValueGetTypeCode(p_value));
    
    OXTUnreachableReturn(kOXTNullTypeInfo);
}

OXT_DLLEXPORT_DEF
uindex_t OXTValueGetRetainCount(OXTValueRef p_value)
{
	__OXTValue *self = (__OXTValue *)p_value;
    
	OXTAssert(self != nil);
    __OXTAssertIsValue(self);
    
    return self -> references;
}

OXT_DLLEXPORT_DEF
OXTValueRef OXTValueRetain(OXTValueRef p_value)
{
	__OXTValue *self = (__OXTValue *)p_value;

	OXTAssert(self != nil);
    __OXTAssertIsValue(self);
    
	OXTAssert(self -> references != UINT32_MAX);
	self -> references += 1;

	return self;
}

OXT_DLLEXPORT_DEF
void OXTValueRelease(OXTValueRef p_value)
{
	__OXTValue *self = (__OXTValue *)p_value;

	if (self == nil)
        return;
    
    __OXTAssertIsValue(self);
        
    uint32_t t_new_references;
    t_new_references = self -> references - 1;
    if (t_new_references == 0)
    {
        __OXTValueDestroy(self);
        return;
    }
    
    self -> references = t_new_references;
    return;
}

OXT_DLLEXPORT_DEF
bool OXTValueCopy(OXTValueRef p_value, OXTValueRef& r_immutable_copy)
{
	OXTAssert(p_value != nil);
    __OXTAssertIsValue(p_value);
    
	__OXTValue *t_copy;
	if (__OXTValueImmutableCopy((__OXTValue *)p_value, false, t_copy))
	{
		r_immutable_copy = (OXTValueRef)t_copy;
		return true;
	}
	
	return false;
}

OXT_DLLEXPORT_DEF
bool OXTValueCopyAndRelease(OXTValueRef p_value, OXTValueRef& r_immutable_copy)
{
	OXTAssert(p_value != nil);
    __OXTAssertIsValue(p_value);
    
	__OXTValue *t_copy;
	if (__OXTValueImmutableCopy((__OXTValue *)p_value, true, t_copy))
	{
		r_immutable_copy = (OXTValueRef)t_copy;
		return true;
	}
	
	return false;
}

OXT_DLLEXPORT_DEF
hash_t OXTValueHash(OXTValueRef p_value)
{
	__OXTValue *self = (__OXTValue *)p_value;
    
	OXTAssert(self != nil);
    __OXTAssertIsValue(self);
    
	switch(__OXTValueGetTypeCode(self))
	{
	case kOXTValueTypeCodeNull:
		return (hash_t)0xdeadbeef;
	case kOXTValueTypeCodeBoolean:
		return p_value == kOXTTrue ? 0xfeedbeef : 0xdeadfeed;
	case kOXTValueTypeCodeName:
		return __OXTNameHash((__OXTName *)self);
	case kOXTValueTypeCodeNumber:
		return __OXTNumberHash((__OXTNumber *)self);
	case kOXTValueTypeCodeString:
		return __OXTStringHash((__OXTString *)self);
	case kOXTValueTypeCodeArray:
		return __OXTArrayHash((__OXTArray *)self);
	case kOXTValueTypeCodeList:
		return __OXTListHash((__OXTList *)self);
	case kOXTValueTypeCodeSet:
		return __OXTSetHash((__OXTSet *)self);
    case kOXTValueTypeCodeData:
        return __OXTDataHash((__OXTData*) self);
	case kOXTValueTypeCodeCustom:
		{
			OXTTypeInfoRef t_typeinfo;
			hash_t (*t_hash_func)(OXTValueRef);
			t_typeinfo = __OXTCustomValueResolveTypeInfo(self);
			t_hash_func = t_typeinfo -> custom . callbacks . hash;
			return ((t_hash_func != NULL) ?
			        t_hash_func (p_value) :
			        __OXTCustomDefaultHash (p_value));
		}
    case kOXTValueTypeCodeProperList:
        return __OXTProperListHash((__OXTProperList *)self);
    case kOXTValueTypeCodeRecord:
        return __OXTRecordHash((__OXTRecord*) self);
    case kOXTValueTypeCodeHandler:
        return __OXTHandlerHash((__OXTHandler*) self);    
    case kOXTValueTypeCodeTypeInfo:
        return __OXTTypeInfoHash((__OXTTypeInfo*) self);
    case kOXTValueTypeCodeError:
        return __OXTErrorHash((__OXTError*)self);
    case kOXTValueTypeCodeForeignValue:
        return __OXTForeignValueHash((__OXTForeignValue *)self);
	default:
        break;
	}

	OXTUnreachableReturn(false);
}

OXT_DLLEXPORT_DEF
bool OXTValueIsEqualTo(OXTValueRef p_value, OXTValueRef p_other_value)
{
	__OXTValue *self = (__OXTValue *)p_value;
	__OXTValue *other_self = (__OXTValue *)p_other_value;

	OXTAssert(self != nil);
    __OXTAssertIsValue(self);
    
	OXTAssert(other_self != nil);
    __OXTAssertIsValue(other_self);
    
	// If the pointers are the same, we are equal.
	if (self == other_self)
		return true;

	// If the typecodes are different, we are not equal.
	if (__OXTValueGetTypeCode(self) != __OXTValueGetTypeCode(other_self))
		return false;

    // If both values are interred, then they can't be equal.
    if (OXTValueIsUnique(p_value) && OXTValueIsUnique(p_other_value))
        return false;
    
	switch(__OXTValueGetTypeCode(self))
	{
	// There is only one null value, so if we get here, we are not equal.
	case kOXTValueTypeCodeNull:
		return false;
	// Booleans are singletons, so if we get here, we are not equal.
	case kOXTValueTypeCodeBoolean:
		return false;
	// Names are singletons, so if we get here, we are not equal.
	case kOXTValueTypeCodeName:
		return false;
	// Defer to the number comparison method.
	case kOXTValueTypeCodeNumber:
		return __OXTNumberIsEqualTo((__OXTNumber *)self, (__OXTNumber *)other_self);
	// Defer to the string comparison method.
	case kOXTValueTypeCodeString:
		return __OXTStringIsEqualTo((__OXTString *)self, (__OXTString *)other_self);
	// Defer to the array comparison method.
	case kOXTValueTypeCodeArray:
		return __OXTArrayIsEqualTo((__OXTArray *)self, (__OXTArray *)other_self);
	// Defer to the list comparison method.
	case kOXTValueTypeCodeList:
		return __OXTListIsEqualTo((__OXTList *)self, (__OXTList *)other_self);
	case kOXTValueTypeCodeSet:
		return __OXTSetIsEqualTo((__OXTSet *)self, (__OXTSet *)other_self);
    case kOXTValueTypeCodeData:
        return __OXTDataIsEqualTo((__OXTData*)self, (__OXTData*)other_self);
	// Defer to the custom comparison method, but only if the typeinfo are
	// the same.
	case kOXTValueTypeCodeCustom:
		if (((__OXTCustomValue *)self) -> typeinfo == ((__OXTCustomValue *)other_self) -> typeinfo)
		{
			OXTTypeInfoRef t_typeinfo;
			bool (*t_equal_func)(OXTValueRef, OXTValueRef);
			t_typeinfo = __OXTCustomValueResolveTypeInfo(self);
			t_equal_func = t_typeinfo -> custom . callbacks . equal;
			return ((t_equal_func != NULL) ?
			        t_equal_func (p_value, p_other_value) :
			        __OXTCustomDefaultEqual (p_value, p_other_value));
		}
		return false;
    case kOXTValueTypeCodeProperList:
        return __OXTProperListIsEqualTo((__OXTProperList*)self, (__OXTProperList*)other_self);
    case kOXTValueTypeCodeRecord:
        return __OXTRecordIsEqualTo((__OXTRecord*)self, (__OXTRecord*)other_self);
    case kOXTValueTypeCodeHandler:
        return __OXTHandlerIsEqualTo((__OXTHandler*)self, (__OXTHandler*)other_self);    
    case kOXTValueTypeCodeTypeInfo:
        return __OXTTypeInfoIsEqualTo((__OXTTypeInfo *)self, (__OXTTypeInfo *)other_self);
    case kOXTValueTypeCodeError:
        return __OXTErrorIsEqualTo((__OXTError *)self, (__OXTError *)other_self);
    case kOXTValueTypeCodeForeignValue:
        return __OXTForeignValueIsEqualTo((__OXTForeignValue *)self, (__OXTForeignValue *)other_self);
	// Shouldn't happen!
	default:
		break;
	}

	// We should never get here!
	OXTUnreachableReturn(false);
}

OXT_DLLEXPORT_DEF
bool OXTValueCopyDescription(OXTValueRef p_value, OXTStringRef& r_desc)
{
	__OXTValue *self = (__OXTValue *)p_value;
    
	OXTAssert(self != nil);
    __OXTAssertIsValue(self);
    
	switch(__OXTValueGetTypeCode(self))
	{
	case kOXTValueTypeCodeNull:
		return OXTStringCopy (OXTSTR("<null>"), r_desc);
	case kOXTValueTypeCodeBoolean:
		return OXTStringCopy (OXTSTR(p_value == kOXTTrue ? "true" : "false"), r_desc);
	case kOXTValueTypeCodeNumber:
		return __OXTNumberCopyDescription((__OXTNumber *)p_value, r_desc);
	case kOXTValueTypeCodeString:
		return __OXTStringCopyDescription((__OXTString *)p_value, r_desc);
	case kOXTValueTypeCodeName:
		return __OXTNameCopyDescription((__OXTName *)p_value, r_desc);
	case kOXTValueTypeCodeArray:
		return __OXTArrayCopyDescription((__OXTArray *)p_value, r_desc);
	case kOXTValueTypeCodeList:
		return __OXTListCopyDescription((__OXTList *)p_value, r_desc);
	case kOXTValueTypeCodeSet:
		return __OXTSetCopyDescription((__OXTSet *)p_value, r_desc);
    case kOXTValueTypeCodeData:
        return __OXTDataCopyDescription((__OXTData*)p_value, r_desc);
	case kOXTValueTypeCodeCustom:
		return __OXTCustomCopyDescription((__OXTCustomValue *) p_value, r_desc);
    case kOXTValueTypeCodeProperList:
        return __OXTProperListCopyDescription((__OXTProperList*)p_value, r_desc);
    case kOXTValueTypeCodeRecord:
        return __OXTRecordCopyDescription((__OXTRecord*)p_value, r_desc);
    case kOXTValueTypeCodeHandler:
        return __OXTHandlerCopyDescription((__OXTHandler*)p_value, r_desc);
    case kOXTValueTypeCodeTypeInfo:
        return __OXTTypeInfoCopyDescription((__OXTTypeInfo*)p_value, r_desc);
    case kOXTValueTypeCodeError:
        return __OXTErrorCopyDescription((__OXTError*)p_value, r_desc);
    case kOXTValueTypeCodeForeignValue:
        return __OXTForeignValueCopyDescription((__OXTForeignValue *)p_value, r_desc);
	default:
		return OXTStringCopy (OXTSTR("<unknown>"), r_desc);
	}
	OXTUnreachableReturn(false);
}

OXT_DLLEXPORT_DEF
void OXTValueLog(OXTValueRef p_value)
{
    OXTAutoStringRef t_desc;
    if (OXTValueCopyDescription(p_value, &t_desc))
        OXTLog("%p: %@", p_value, *t_desc);
    else
        OXTLog("%p: Cannot describe", p_value);
}

//////////

OXT_DLLEXPORT_DEF
bool OXTValueIsMutable(OXTValueRef p_value)
{
	__OXTValue *self = (__OXTValue *)p_value;
    
	OXTAssert(self != nil);
    __OXTAssertIsValue(self);
    
    if (__OXTValueGetTypeCode(self) != kOXTValueTypeCodeCustom)
        return false;

	OXTTypeInfoRef t_typeinfo;
	bool (*t_is_mutable_func)(OXTValueRef);
	t_typeinfo = __OXTCustomValueResolveTypeInfo(self);
	t_is_mutable_func = t_typeinfo -> custom . callbacks . is_mutable;
	return ((t_is_mutable_func != NULL) ?
	        t_is_mutable_func (p_value) :
	        __OXTCustomDefaultIsMutable (p_value));
}

OXT_DLLEXPORT_DEF
bool OXTValueMutableCopy(OXTValueRef p_value, OXTValueRef& r_mutable_copy)
{
	__OXTValue *self = (__OXTValue *)p_value;
    
	OXTAssert(self != nil);
    __OXTAssertIsValue(self);
    
    if (__OXTValueGetTypeCode(self) != kOXTValueTypeCodeCustom)
        return false;
    
	OXTTypeInfoRef t_typeinfo;
	bool (*t_mutable_copy_func)(OXTValueRef, bool, OXTValueRef &);
	t_typeinfo = __OXTCustomValueResolveTypeInfo(self);
	t_mutable_copy_func = t_typeinfo -> custom . callbacks . mutable_copy;
	return ((t_mutable_copy_func != NULL) ?
	        t_mutable_copy_func (p_value, false, r_mutable_copy) :
	        __OXTCustomDefaultMutableCopy (p_value, false, r_mutable_copy));
}

OXT_DLLEXPORT_DEF
bool OXTValueMutableCopyAndRelease(OXTValueRef p_value, OXTValueRef& r_mutable_copy)
{
	__OXTValue *self = (__OXTValue *)p_value;
    
	OXTAssert(self != nil);
    __OXTAssertIsValue(self);
    
    if (__OXTValueGetTypeCode(self) != kOXTValueTypeCodeCustom)
        return false;
    
	OXTTypeInfoRef t_typeinfo;
	bool (*t_mutable_copy_func)(OXTValueRef, bool, OXTValueRef &);
	t_typeinfo = __OXTCustomValueResolveTypeInfo(self);
	t_mutable_copy_func = t_typeinfo -> custom . callbacks . mutable_copy;
	return ((t_mutable_copy_func != NULL) ?
	        t_mutable_copy_func (p_value, true, r_mutable_copy) :
	        __OXTCustomDefaultMutableCopy (p_value, true, r_mutable_copy));
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTValueIsUnique(OXTValueRef p_value)
{
	__OXTValue *self = (__OXTValue *)p_value;
    
	OXTAssert(self != nil);
    __OXTAssertIsValue(self);
    
	switch(__OXTValueGetTypeCode(self))
	{
	case kOXTValueTypeCodeNull:
	case kOXTValueTypeCodeBoolean:
	case kOXTValueTypeCodeName:
		return true;
	case kOXTValueTypeCodeCustom:
		if (__OXTCustomValueResolveTypeInfo(self) -> custom . callbacks . is_singleton)
			return true;
	default:
		break;
	}

	return (self -> flags & kOXTValueFlagIsInterred) != 0;
}

OXT_DLLEXPORT_DEF
bool OXTValueInter(OXTValueRef p_value, OXTValueRef& r_unique_value)
{
	OXTAssert(p_value != nil);
    __OXTAssertIsValue(p_value);
    
	// If the value is already unique then this is just a copy.
	if (OXTValueIsUnique(p_value))
	{
		OXTValueRetain(p_value);
		r_unique_value = p_value;
		return true;
	}

	return __OXTValueInter((__OXTValue *)p_value, false, r_unique_value);
}

OXT_DLLEXPORT_DEF
bool OXTValueInterAndRelease(OXTValueRef p_value, OXTValueRef& r_unique_value)
{
	OXTAssert(p_value != nil);
    __OXTAssertIsValue(p_value);
    
	// If the value is already unique then this is just a copy but since
	// we also need to release value, we just return ourselves.
	if (OXTValueIsUnique(p_value))
	{
		r_unique_value = p_value;
		return true;
	}

	return __OXTValueInter((__OXTValue *)p_value, true, r_unique_value);
}

////////////////////////////////////////////////////////////////////////////////

// This is the layout of a valueref which is on the free-list.
struct __OXTFreedValue: public __OXTValue
{
    __OXTFreedValue *next;
};

// MW-2014-03-21: [[ Faster ]] Memory allocation is relatively slow, therefore
//   we use a per-typecode pool of previously used __OXTValue's. This saves a
//   a per-value malloc, particularly for types which are short-lived (such
//   as numbers).
struct OXTValuePool
{
    __OXTFreedValue *values;
    // OXT-Beyond: how many more values it takes
    uindex_t room;
};
static OXTValuePool *s_value_pools;

// Stores the number of pools that we have.
uindex_t kOXTValuePoolCount = kOXTValueTypeCodeList + 1;

bool __OXTValueCreate(OXTValueTypeCode p_type_code, size_t p_size, __OXTValue*& r_value)
{
	void *t_value;
	
    // MW-2014-03-21: [[ Faster ]] If we are pooling this typecode, and the
    //   pool isn't empty grab the ptr from there.
    if (p_type_code <= kOXTValueTypeCodeList && s_value_pools[p_type_code] . values != nil)
    {
        t_value = s_value_pools[p_type_code] . values;

        // Check that the value we are about to return has not been corrupted
        // due to a dangling reference.
        OXTAssert(((__OXTFreedValue *)t_value) -> references == 0 &&
                 ((__OXTFreedValue *)t_value) -> flags == UINT32_MAX);
        
        s_value_pools[p_type_code] . room += 1;
        s_value_pools[p_type_code] . values = ((__OXTFreedValue *)t_value) -> next;
        OXTMemoryClear(t_value, p_size);
	}
    else
    {
        // The minimum size of a valueref has to be sizeof(OXTValuePoolLink).
        // This is to ensure we have enough space to chain in the free list.
        
        if (p_size < sizeof(__OXTFreedValue))
            p_size = sizeof(__OXTFreedValue);
        
        if (!OXTMemoryNew(p_size, t_value))
            return false;
    }
    
	__OXTValue *self = (__OXTValue *)t_value;

	self -> references = 1;
	self -> flags = (p_type_code << 28);
    
	r_value = self;

	return true;
}

bool __OXTWaitingValues::Add(__OXTValue *p_value)
{
	if (m_count == m_room)
	{
		uindex_t t_room = m_room != 0 ? m_room * 2 : 64;
		void *t_values = realloc(m_values, t_room * sizeof(__OXTValue *));
		if (t_values == nil)
			return false;
		m_values = static_cast<__OXTValue **>(t_values);
		m_room = t_room;
	}

	m_values[m_count++] = p_value;
	return true;
}

void __OXTNestedValues::Release(OXTValueRef p_value)
{
	__OXTValue *self = (__OXTValue *)p_value;
	if (self == nil)
		return;

	OXTValueTypeCode t_code = __OXTValueGetTypeCode(self);
	if (self -> references != 1 ||
		(t_code != kOXTValueTypeCodeArray && t_code != kOXTValueTypeCodeProperList))
	{
		OXTValueRelease(self);
		return;
	}

	// (With no memory for the list of those that wait, it is destroyed all the same.)
	if (m_nested >= kMostNested && m_waiting . Add(self))
		return;

	m_nested += 1;
	__OXTValueDestroy(self, this);
	m_nested -= 1;
}

void __OXTNestedValues::Finish(void)
{
	while (m_waiting . GetCount() > 0)
		__OXTValueDestroy(m_waiting . RemoveLast(), this);
}

bool __OXTMutableValues::Finish(void)
{
	// (More are added while it goes from one to the next.)
	for (uindex_t i = 0; i < m_waiting . GetCount(); i++)
	{
		__OXTValue *t_value = m_waiting[i];
		if (__OXTValueGetTypeCode(t_value) == kOXTValueTypeCodeArray
				? !__OXTArrayMakeContentsImmutable((__OXTArray *)t_value, *this)
				: !__OXTProperListMakeContentsImmutable((__OXTProperList *)t_value, *this))
			return false;
	}

	// (Nothing can fail from here on, so there is never an immutable one with a mutable one in it.)
	while (m_waiting . GetCount() > 0)
	{
		__OXTValue *t_value = m_waiting . RemoveLast();
		t_value -> flags &= __OXTValueGetTypeCode(t_value) == kOXTValueTypeCodeArray
				? ~kOXTArrayFlagIsMutable
				: ~kOXTProperListFlagIsMutable;
	}
	return true;
}

void __OXTValueDestroy(__OXTValue *self)
{
	__OXTValueDestroy(self, nil);
}

void __OXTValueDestroy(__OXTValue *self, __OXTNestedValues *x_nested)
{
    OXTValueTypeCode t_code;
    t_code = __OXTValueGetTypeCode(self);
    
	if ((self -> flags & kOXTValueFlagIsInterred) != 0)
    {
        if (t_code != kOXTValueTypeCodeName)
        {
            __OXTValueUninter(self);
        }
    }

	switch(t_code)
	{
	case kOXTValueTypeCodeNull:
	case kOXTValueTypeCodeBoolean:
	case kOXTValueTypeCodeNumber:
		break;
	case kOXTValueTypeCodeString:
		__OXTStringDestroy((__OXTString *)self);
		break;
	case kOXTValueTypeCodeName:
		__OXTNameDestroy((__OXTName *)self);
		break;
	case kOXTValueTypeCodeArray:
		if (x_nested != nil)
			__OXTArrayDestroy((__OXTArray *)self, *x_nested);
		else
		{
			__OXTNestedValues t_nested;
			__OXTArrayDestroy((__OXTArray *)self, t_nested);
			t_nested . Finish();
		}
		break;
	case kOXTValueTypeCodeList:
		__OXTListDestroy((__OXTList *)self);
		break;
	case kOXTValueTypeCodeSet:
		__OXTSetDestroy((__OXTSet *)self);
		break;
    case kOXTValueTypeCodeData:
        __OXTDataDestroy((__OXTData *)self);
        break;
    case kOXTValueTypeCodeProperList:
		if (x_nested != nil)
			__OXTProperListDestroy((__OXTProperList *)self, *x_nested);
		else
		{
			__OXTNestedValues t_nested;
			__OXTProperListDestroy((__OXTProperList *)self, t_nested);
			t_nested . Finish();
		}
        break;
	case kOXTValueTypeCodeCustom:
		{
			OXTTypeInfoRef t_typeinfo;
			void (*t_destroy_func)(OXTValueRef);
			t_typeinfo = __OXTCustomValueResolveTypeInfo(self);
			t_destroy_func = t_typeinfo -> custom . callbacks . destroy;
			if (t_destroy_func != NULL)
				t_destroy_func (self);
			else
				__OXTCustomDefaultDestroy (self);
		}
        break;
    case kOXTValueTypeCodeRecord:
        __OXTRecordDestroy((__OXTRecord *)self);
        break;
    case kOXTValueTypeCodeHandler:
        __OXTHandlerDestroy((__OXTHandler *)self);
        break;
    case kOXTValueTypeCodeTypeInfo:
        __OXTTypeInfoDestroy((__OXTTypeInfo *)self);
        break;
    case kOXTValueTypeCodeError:
        __OXTErrorDestroy((__OXTError *)self);
        break;
    case kOXTValueTypeCodeForeignValue:
        __OXTForeignValueDestroy((__OXTForeignValue *)self);
        break;
    default:
        // Shouldn't get here
        { OXTUnreachable(); return; }
	}
	
	// Ensure that an immediate abort will be caused in Debug mode if a destroyed OXTValueRef pointer is passed to
	// a libfoundation function
#ifdef _DEBUG
    self -> references = 0;
	self -> flags = UINT32_MAX;
#endif

    // MW-2014-03-21: [[ Faster ]] If we are pooling this typecode, and the
    //   pool isn't full, add it to the pool.
    if (t_code <= kOXTValueTypeCodeList && s_value_pools[t_code] . room > 0)
    {
        s_value_pools[t_code] . room -= 1;
        ((__OXTFreedValue *)self) -> next = s_value_pools[t_code] . values;
        s_value_pools[t_code] . values = (__OXTFreedValue *)self;

		return;
    }
	
	OXTMemoryDelete(self);
}

////////////////////////////////////////////////////////////////////////////////

struct __OXTUniqueValueBucket
{
	hash_t hash;
	uintptr_t value;
};

// Prime numbers. Values above 100 have been adjusted up so that the
// malloced block size will be just below a multiple of 512; values
// above 1200 have been adjusted up to just below a multiple of 4096.
 const uindex_t __kOXTValueHashTableSizes[] = {
    0, 3, 7, 13, 23, 41, 71, 127, 191, 251, 383, 631, 1087, 1723,
    2803, 4523, 7351, 11959, 19447, 31231, 50683, 81919, 132607,
    214519, 346607, 561109, 907759, 1468927, 2376191, 3845119,
    6221311, 10066421, 16287743, 26354171, 42641881, 68996069,
    111638519, 180634607, 292272623, 472907251,
#ifdef __HUGE__
    765180413UL, 1238087663UL, 2003267557UL, 3241355263UL, 5244622819UL,
#if NEED_64_BIT_INDICIES
    8485977589UL, 13730600407UL, 22216578047UL, 35947178479UL,
    58163756537UL, 94110934997UL, 152274691561UL, 246385626107UL,
    398660317687UL, 645045943807UL, 1043706260983UL, 1688752204787UL,
    2732458465769UL, 4421210670577UL, 7153669136377UL,
    11574879807461UL, 18728548943849UL, 30303428750843UL,
#endif
#endif
    UINDEX_MAX /* Custodian */
};

const uindex_t __kOXTValueHashTableCapacities[] = {
    0, 3, 6, 11, 19, 32, 52, 85, 118, 155, 237, 390, 672, 1065,
    1732, 2795, 4543, 7391, 12019, 19302, 31324, 50629, 81956,
    132580, 214215, 346784, 561026, 907847, 1468567, 2376414,
    3844982, 6221390, 10066379, 16287773, 26354132, 42641916,
    68996399, 111638327, 180634415, 292272755,
#ifdef __HUGE__
    472907503UL, 765180257UL, 1238087439UL, 2003267722UL, 3241355160UL,
#if NEED_64_BIT_INDICIES
    5244622578UL, 8485977737UL, 13730600347UL, 22216578100UL,
    35947178453UL, 58163756541UL, 94110935011UL, 152274691274UL,
    246385626296UL, 398660317578UL, 645045943559UL, 1043706261135UL,
    1688752204693UL, 2732458465840UL, 4421210670552UL,
    7153669136706UL, 11574879807265UL, 18728548943682UL,
#endif
#endif
    UINDEX_MAX /* Custodian */
};

static uindex_t s_unique_value_count = 0;
// OXT-Beyond: the buckets that have a value or had one since the table was made
static uindex_t s_unique_value_used_count = 0;
static uint8_t s_unique_value_capacity_idx = 0;
static __OXTUniqueValueBucket *s_unique_values = nil;

static uindex_t __OXTValueFindUniqueValueBucket(__OXTValue *p_value, hash_t p_hash)
{
	// Compute the number of buckets.
	uindex_t t_capacity;
	t_capacity = __kOXTValueHashTableSizes[s_unique_value_capacity_idx];

	// Fold the hash code appropriately.
	uindex_t t_h1;
#if defined(__ARM__) && 0 // TODO 
	t_h1 = __OXTHashFold(p_hash, s_unique_value_capacity_idx);
#else
	t_h1 = p_hash % t_capacity;
#endif

	// The initial index to probe.
	uindex_t t_probe;
	t_probe = t_h1;

	// The target for a new entry - if it ens up being UINDX_MAX it means the
	// table is full.
	uindex_t t_target_slot;
	t_target_slot = UINDEX_MAX;

	// Loop over all possible entries in the table - this is done starting at
	// probe.
	for(uindex_t i = 0; i < t_capacity; i++)
	{
		// Fetch the ptr to the bucket under consideration.
		__OXTUniqueValueBucket *t_bucket;
		t_bucket = &s_unique_values[t_probe];

		// Take action depending on what is stored there.
		if (t_bucket -> value == UINTPTR_MIN)
		{
			// If the bucket's value is 0 then it means it is the end of the
			// chain. This means we are done, so set the target slot to this
			// bucket if there hasn't been a deleted one before now.
			if (t_target_slot == UINDEX_MAX)
				t_target_slot = t_probe;
		
			// We are done so exit the loop.
			break;
		}
		else if (t_bucket -> value == UINTPTR_MAX)
		{
			// If we encounter a deleted bucket then take that as the potential
			// target slot - if we haven't found one before.
			if (t_target_slot == UINDEX_MAX)
				t_target_slot = t_probe;
		}
		else
		{
			// If the slot has a value and it is equal to the one we are looking
			// for, we are done.
			if (p_value == (__OXTValue *)t_bucket -> value ||
				(p_hash == t_bucket -> hash && OXTValueIsEqualTo(p_value, (__OXTValue *)t_bucket -> value)))
				return t_probe;
		}

		// Move to the next bucket.
		t_probe += 1;

		// Make sure we loop around to the start.
		if (t_capacity <= t_probe)
			t_probe -= t_capacity;
	}

	// If we get here it means the value was not found, so return the last target
	// slot we encountered.
	return t_target_slot;
}

static uindex_t __OXTValueFindUniqueValueBucketForRemove(__OXTValue *p_value, hash_t p_hash)
{
	// Compute the number of buckets.
	uindex_t t_capacity;
	t_capacity = __kOXTValueHashTableSizes[s_unique_value_capacity_idx];

	// Fold the has code appropriately.
	uindex_t t_h1;
#if defined(__ARM__) && 0 // TODO
	t_h1 = __OXTHashFold(p_hash, s_unique_value_capacity_idx);
#else
	t_h1 = p_hash % t_capacity;
#endif

	// The initial index to probe.
	uindex_t t_probe;
	t_probe = t_h1;

	// Loop over all possible entries in the table.
	for(uindex_t i = 0; i < t_capacity; i++)
	{
		// Fetch the ptr to the bucket under consideration.
		__OXTUniqueValueBucket *t_bucket;
		t_bucket = &s_unique_values[t_probe];

		// If we find an undefined entry, then the value isn't present so we are done.
		if (t_bucket -> value == UINTPTR_MIN)
			return UINDEX_MAX;

		// If we find an entry containing p_value, we are done.
		if (t_bucket -> value == (uintptr_t)p_value)
			return t_probe;

		// Move to the next bucket.
		t_probe += 1;

		// Make sure we loop around to the start.
		if (t_capacity <= t_probe)
			t_probe -= t_capacity;
	}

	// If we get here then it means we couldn't find the value - this shouldn't happen
	// as we only call this method if the value is in the table. Anyhow, we return
	// 'UINDEX_MAX' to mark as not found.
	return UINDEX_MAX;
}

static uindex_t __OXTValueFindUniqueValueBucketAfterRehash(__OXTValue *p_value, hash_t p_hash)
{
	// Compute the number of buckets. (Only a table that is not in use yet has
	// none, and the table was just made large enough for the values in it.)
	uindex_t t_capacity;
	t_capacity = __kOXTValueHashTableSizes[s_unique_value_capacity_idx];
	OXTAssert(t_capacity != 0);

	// Fold the has code appropriately.
	uindex_t t_h1;
#if defined(__ARM__) && 0 // TODO
	t_h1 = __OXTHashFold(p_hash, s_unique_value_capacity_idx);
#else
	t_h1 = p_hash % t_capacity;
#endif

	// The initial index to probe.
	uindex_t t_probe;
	t_probe = t_h1;

	// Loop over all possible entries in the table.
	for(uindex_t i = 0; i < t_capacity; i++)
	{
		// Fetch the ptr to the bucket under consideration.
		__OXTUniqueValueBucket *t_bucket;
		t_bucket = &s_unique_values[t_probe];

		// If we find an undefined entry, then we are done.
		if (t_bucket -> value == UINTPTR_MIN)
			return t_probe;

		// Move to the next bucket.
		t_probe += 1;

		// Make sure we loop around to the start.
		if (t_capacity <= t_probe)
			t_probe -= t_capacity;
	}

	// If we get here then it means there was no free space in the table - this shouldn't
	// be possible as we only call this method when there will be free space. Anyhow, we
	// return 'UINDEX_MAX' to mark as failed.
	return UINDEX_MAX;
}

static bool __OXTValueRehashUniqueValues(index_t p_new_item_count)
{
	// Get the current capacity index.
	uindex_t t_new_capacity_idx;
	t_new_capacity_idx = s_unique_value_capacity_idx;
	if (p_new_item_count != 0)
	{
		// If we are shrinking we just shrink down to the level needed by the currently
		// used buckets.
		if (p_new_item_count < 0)
			p_new_item_count = 0;

		// Work out the smallest possible capacity greater than the requested capacity.
		uindex_t t_new_capacity_req;
		t_new_capacity_req = s_unique_value_count + p_new_item_count;
		for(t_new_capacity_idx = 0;
		    t_new_capacity_req > __kOXTValueHashTableCapacities[t_new_capacity_idx];
		    ++t_new_capacity_idx);
	}

	// Fetch the old capacity and table.
	uindex_t t_old_capacity;
	__OXTUniqueValueBucket *t_old_buckets;
	t_old_capacity = __kOXTValueHashTableSizes[s_unique_value_capacity_idx];
	t_old_buckets = s_unique_values;

	// Create the new table.
	uindex_t t_new_capacity;
	__OXTUniqueValueBucket *t_new_buckets;
	t_new_capacity = __kOXTValueHashTableSizes[t_new_capacity_idx];
	if (!OXTMemoryNewArray(t_new_capacity, t_new_buckets))
		return false;

	// Update the vars.
	s_unique_value_capacity_idx = t_new_capacity_idx;
	s_unique_values = t_new_buckets;

	s_unique_value_used_count = s_unique_value_count;

	// Now rehash the values from the old table.
	for(uindex_t i = 0; i < t_old_capacity; i++)
	{
		if (t_old_buckets[i] . value != UINTPTR_MIN && t_old_buckets[i] . value != UINTPTR_MAX)
		{
			uindex_t t_target_slot;
			t_target_slot = __OXTValueFindUniqueValueBucketAfterRehash((__OXTValue *)t_old_buckets[i] . value, t_old_buckets[i] . hash);

			// This assertion should never trigger - something is very wrong if it does!
			OXTAssert(t_target_slot != UINDEX_MAX);

			s_unique_values[t_target_slot] . hash = t_old_buckets[i] . hash;
			s_unique_values[t_target_slot] . value = t_old_buckets[i] . value;
		}
	}

	// Delete the old table.
	OXTMemoryDeleteArray(t_old_buckets);

	// We are done!
	return true;
}

static bool __OXTValueInter(__OXTValue *self, bool p_release, OXTValueRef& r_unique_self)
{
	// Compute the hash code for the value.
	hash_t t_hash;
	t_hash = OXTValueHash(self);

	// See if the value is already in the table.
	uindex_t t_target_slot;
	t_target_slot = __OXTValueFindUniqueValueBucket(self, t_hash);

	// If a slot wasn't found, then rehash.
	// OXT-Beyond: also when a new value would need a bucket that was never used
	// and few of them are left, as they are what a search ends at. The table
	// was used up to the last one, and from then on each new value was compared
	// with all of them. There is room for a quarter more after it, so that it
	// isn't made again soon.
	if (t_target_slot == UINDEX_MAX ||
		(s_unique_values[t_target_slot] . value == UINTPTR_MIN &&
			s_unique_value_used_count >= __kOXTValueHashTableCapacities[s_unique_value_capacity_idx]))
	{
		// (Without memory for it, the table stays as it is.)
		if (__OXTValueRehashUniqueValues(index_t(1 + s_unique_value_count / 4)))
			t_target_slot = __OXTValueFindUniqueValueBucketAfterRehash(self, t_hash);
	}

	// If we still don't have a slot then just fail (this could happen if
	// memory is exhausted).
	if (t_target_slot == UINDEX_MAX)
		return false;

	// If the slot is not empty and not deleted then take that value.
	if (s_unique_values[t_target_slot] . value != UINTPTR_MIN &&
		s_unique_values[t_target_slot] . value != UINTPTR_MAX)
	{
		if (p_release && (OXTValueRef)s_unique_values[t_target_slot] . value == self)
			r_unique_self = self;
        else
        {
            r_unique_self = OXTValueRetain((OXTValueRef)s_unique_values[t_target_slot] . value);
            
            if (p_release)
                OXTValueRelease(self);
        }
        
		return true;
	}

	// Otherwise we must first ensure we have an immutable version of the
	// value and then insert it into the table.
	if (!__OXTValueImmutableCopy(self, p_release, self))
		return false;

	self -> flags |= kOXTValueFlagIsInterred;
	if (s_unique_values[t_target_slot] . value == UINTPTR_MIN)
		s_unique_value_used_count += 1;

	s_unique_values[t_target_slot] . hash = t_hash;
	s_unique_values[t_target_slot] . value = (uintptr_t)self;
	s_unique_value_count += 1;

	// Finally return the value in the target slot.
	r_unique_self = self;
	return true;
}

static void __OXTValueUninter(__OXTValue *self)
{
	// Compute the hash code for the value.
	hash_t t_hash;
	t_hash = OXTValueHash(self);

	// Search for the value in the table.
	uindex_t t_target_slot;
	t_target_slot = __OXTValueFindUniqueValueBucketForRemove(self, t_hash);

	// If we found it (we always should) then mark the bucket as deleted.
	if (t_target_slot != UINDEX_MAX)
	{
		s_unique_values[t_target_slot] . hash = 0;
		s_unique_values[t_target_slot] . value = (uintptr_t)UINTPTR_MAX;
		self -> flags &= ~kOXTValueFlagIsInterred;
		s_unique_value_count -= 1;

		// TODO: Shrink the table if necessary (?)
	}
}

bool __OXTValueImmutableCopy(__OXTValue *self, bool p_release, __OXTValue*& r_new_value)
{
	switch(__OXTValueGetTypeCode(self))
	{
	case kOXTValueTypeCodeString:
	{
		__OXTString *t_new_value;
		if (__OXTStringImmutableCopy((__OXTString *)self, p_release, t_new_value))
			return r_new_value = t_new_value, true;
	}
	return false;

	case kOXTValueTypeCodeArray:
	{
		__OXTArray *t_new_value;
		if (__OXTArrayImmutableCopy((__OXTArray *)self, p_release, t_new_value))
			return r_new_value = t_new_value, true;
	}
	return false;

	case kOXTValueTypeCodeList:
	{
		__OXTList *t_new_value;
		if (__OXTListImmutableCopy((__OXTList *)self, p_release, t_new_value))
			return r_new_value = t_new_value, true;
	}
	return false;

	case kOXTValueTypeCodeSet:
	{
		__OXTSet *t_new_value;
		if (__OXTSetImmutableCopy((__OXTSet *)self, p_release, t_new_value))
			return r_new_value = t_new_value, true;
	}
	return false;

    case kOXTValueTypeCodeData:
    {
        __OXTData *t_new_value;
        if (__OXTDataImmutableCopy((__OXTData*)self, p_release, t_new_value))
            return r_new_value = t_new_value, true;
    }
    return false;
            
    case kOXTValueTypeCodeProperList:
    {
        __OXTProperList *t_new_value;
        if (__OXTProperListImmutableCopy((__OXTProperList*)self, p_release, t_new_value))
            return r_new_value = t_new_value, true;
    }
    return false;

	case kOXTValueTypeCodeCustom:
	{
		OXTValueRef t_new_value;
		OXTTypeInfoRef t_typeinfo;
		bool (*t_copy_func)(OXTValueRef, bool, OXTValueRef &);
		t_typeinfo = __OXTCustomValueResolveTypeInfo(self);
		t_copy_func = t_typeinfo -> custom . callbacks . copy;
		if ((t_copy_func != NULL) ?
		    t_copy_func (self, p_release, t_new_value) :
		    __OXTCustomDefaultCopy (self, p_release, t_new_value))
			return r_new_value = (__OXTValue *) t_new_value, true;
	}
	return false;
            
    case kOXTValueTypeCodeRecord:
    {
        __OXTRecord *t_new_value;
        if (__OXTRecordImmutableCopy((__OXTRecord*)self, p_release, t_new_value))
            return r_new_value = t_new_value, true;
    }
    return false;
            
	default:
		break;
	}

	if (!p_release)
		OXTValueRetain(self);

	r_new_value = self;

	return true;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTBooleanCreateWithBool(bool p_value, OXTBooleanRef& r_boolean)
{
    r_boolean = OXTValueRetain(p_value ? kOXTTrue : kOXTFalse);
    return true;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF OXTNullRef kOXTNull;
OXT_DLLEXPORT_DEF OXTBooleanRef kOXTTrue;
OXT_DLLEXPORT_DEF OXTBooleanRef kOXTFalse;

bool __OXTValueInitialize(void)
{
    if (!OXTMemoryNewArray(kOXTValuePoolCount, s_value_pools))
        return false;

    // OXT-Beyond: a pool takes 32 values. None when a tool watches the memory,
    // which would see no use of a freed value while it is here.
    if (!OXTMemoryIsWatched())
        for(uindex_t i = 0; i < kOXTValuePoolCount; i++)
            s_value_pools[i] . room = 32;
    
	if (!__OXTValueCreate(kOXTValueTypeCodeNull, kOXTNull))
		return false;

	if (!__OXTValueCreate(kOXTValueTypeCodeBoolean, kOXTTrue))
		return false;
	
	if (!__OXTValueCreate(kOXTValueTypeCodeBoolean, kOXTFalse))
		return false;

	if (!__OXTValueRehashUniqueValues(1))
		return false;
    
	return true;
}

void __OXTValueFinalize(void)
{
    // First delete the constant valuerefs.
    OXTValueRelease(kOXTFalse);
    kOXTFalse = nil;
    
    OXTValueRelease(kOXTTrue);
    kOXTTrue = nil;
    
    OXTValueRelease(kOXTNull);
    kOXTNull = nil;
    
    // Next delete the unique value array.
    OXTMemoryDeleteArray(s_unique_values);
    s_unique_values = nil;
    s_unique_value_count = 0;
    s_unique_value_used_count = 0;
    s_unique_value_capacity_idx = 0;
    
    // Make sure to delete the value pools last, as they need to be around until
    // all other valuerefs have been deleted.
    for(uindex_t i = 0; i < kOXTValuePoolCount; i++)
        while(s_value_pools[i] . values != nil)
        {
            __OXTFreedValue *t_value;
            t_value = s_value_pools[i] . values;
            
			s_value_pools[i] . values = t_value -> next;
            OXTMemoryDelete(t_value);
        }
	OXTMemoryDeleteArray(s_value_pools);
    s_value_pools = nil;
}

////////////////////////////////////////////////////////////////////////////////
