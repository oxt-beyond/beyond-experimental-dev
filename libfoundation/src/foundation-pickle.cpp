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

enum
{
    kOXTEncodedValueKindNull,
    kOXTEncodedValueKindTrue,
    kOXTEncodedValueKindFalse,
    kOXTEncodedValueKindIntegerZero,
    kOXTEncodedValueKindIntegerOne,
    kOXTEncodedValueKindIntegerMinusOne,
    kOXTEncodedValueKindIntegerPositive,
    kOXTEncodedValueKindIntegerNegative,
    kOXTEncodedValueKindRealZero,
    kOXTEncodedValueKindRealOne,
    kOXTEncodedValueKindRealMinusOne,
    kOXTEncodedValueKindReal,
    kOXTEncodedValueKindName,
    kOXTEncodedValueKindString,
    kOXTEncodedValueKindData,
    kOXTEncodedValueKindArray,
    kOXTEncodedValueKindProperList,
    
    kOXTEncodedValueKindAliasTypeInfo,
    kOXTEncodedValueKindNamedTypeInfo,
    kOXTEncodedValueKindOptionalTypeInfo,
    
    kOXTEncodedValueKindAnyTypeInfo,
    kOXTEncodedValueKindNullTypeInfo,
    kOXTEncodedValueKindBooleanTypeInfo,
    kOXTEncodedValueKindNumberTypeInfo,
    kOXTEncodedValueKindNameTypeInfo,
    kOXTEncodedValueKindStringTypeInfo,
    kOXTEncodedValueKindDataTypeInfo,
    kOXTEncodedValueKindArrayTypeInfo,
    kOXTEncodedValueKindProperListTypeInfo,
    
    kOXTEncodedValueKindRecordTypeInfo,
    kOXTEncodedValueKindHandlerTypeInfo,
    kOXTEncodedValueKindErrorTypeInfo,
};

static bool failed(void)
{
    return false;
}

// OXT-Beyond: values in values (an array of lists of arrays ...) are read by
//   functions that call themselves, and a damaged file can have any number of
//   levels. More than this many are refused.
static const uindex_t kOXTPickleMaxDepth = 1000;

////////////////////////////////////////////////////////////////////////////////

static bool OXTPickleReadCompactUInt(OXTStreamRef stream, uint32_t& r_value)
{
    uint32_t t_value;
    t_value = 0;
    
    int t_shift;
    t_shift = 0;
    
    uint8_t t_byte;
    for(;;)
    {
        if (!OXTStreamReadUInt8(stream, t_byte))
            return failed();
        
        // OXT-Beyond: 32 bits are in five bytes at most. (A damaged file can
        //   have more.)
        if (t_shift > 28)
            return failed();
        
        t_value |= uint32_t(t_byte & 0x7f) << t_shift;
        
        if ((t_byte & 0x80) == 0)
            break;
        
        t_shift += 7;
    }
    
    r_value = t_value;
    
    return true;
}

// Reads how many bytes or elements come next.
//
// OXT-Beyond: each of them has a byte at least, so when the stream has fewer
//   bytes left the file is damaged. The number was believed, and memory taken
//   for up to 4 billion elements, or for too few of them where their size does
//   not fit into 32 bits.
static bool OXTPickleReadCount(OXTStreamRef stream, uindex_t& r_count)
{
    uindex_t t_count;
    if (!OXTPickleReadCompactUInt(stream, t_count))
        return failed();
    
    size_t t_available;
    if (OXTStreamGetAvailableForRead(stream, t_available) &&
        t_count > t_available)
        return failed();
    
    r_count = t_count;
    return true;
}

static bool OXTPickleReadStringRef(OXTStreamRef stream, OXTStringRef& r_value)
{
    uindex_t t_length;
    if (!OXTPickleReadCount(stream, t_length))
        return failed();
    
    uint8_t *t_bytes;
    if (!OXTMemoryNewArray(t_length, t_bytes))
        return failed();
    
    if (!OXTStreamRead(stream, t_bytes, t_length) ||
        !OXTStringCreateWithBytesAndRelease(t_bytes, t_length, kOXTStringEncodingUTF8, false, r_value))
    {
        free(t_bytes);
        return failed();
    }
    
    return true;
}

static bool OXTPickleReadNameRef(OXTStreamRef stream, OXTNameRef& r_value)
{
    OXTAutoStringRef t_string;
    if (!OXTPickleReadStringRef(stream, &t_string))
        return failed();
    return OXTNameCreate(*t_string, r_value);
}

static bool OXTPickleReadTypeInfoRefContents(OXTStreamRef stream, uint8_t p_kind, uindex_t p_depth, OXTTypeInfoRef& r_value);
static bool OXTPickleReadTypeInfoRef(OXTStreamRef stream, uindex_t p_depth, OXTTypeInfoRef& r_typeinfo)
{
    if (p_depth == kOXTPickleMaxDepth)
        return failed();
    
    uint8_t t_kind;
    if (!OXTStreamReadUInt8(stream, t_kind))
        return failed();
    return OXTPickleReadTypeInfoRefContents(stream, t_kind, p_depth, r_typeinfo);
}

static bool OXTPickleReadTypeInfoRefContents(OXTStreamRef stream, uint8_t p_kind, uindex_t p_depth, OXTTypeInfoRef& r_value)
{
    if (p_kind == kOXTEncodedValueKindAliasTypeInfo)
    {
        OXTNewAutoNameRef t_name;
        if (!OXTPickleReadNameRef(stream, &t_name))
            return failed();
        OXTAutoTypeInfoRef t_base;
        if (!OXTPickleReadTypeInfoRef(stream, p_depth + 1, &t_base))
            return failed();
        if (!OXTAliasTypeInfoCreate(*t_name, *t_base, r_value))
            return failed();
    }
    else if (p_kind == kOXTEncodedValueKindNamedTypeInfo)
    {
        OXTNewAutoNameRef t_name;
        if (!OXTPickleReadNameRef(stream, &t_name))
            return failed();
        if (!OXTNamedTypeInfoCreate(*t_name, r_value))
            return failed();
    }
    else if (p_kind == kOXTEncodedValueKindOptionalTypeInfo)
    {
        OXTAutoTypeInfoRef t_base;
        if (!OXTPickleReadTypeInfoRef(stream, p_depth + 1, &t_base))
            return failed();
        if (!OXTOptionalTypeInfoCreate(*t_base, r_value))
            return failed();
    }
    else if (p_kind == kOXTEncodedValueKindAnyTypeInfo)
        r_value = OXTValueRetain(kOXTAnyTypeInfo);
    else if (p_kind == kOXTEncodedValueKindNullTypeInfo)
        r_value = OXTValueRetain(kOXTNullTypeInfo);
    else if (p_kind == kOXTEncodedValueKindBooleanTypeInfo)
        r_value = OXTValueRetain(kOXTBooleanTypeInfo);
    else if (p_kind == kOXTEncodedValueKindNumberTypeInfo)
        r_value = OXTValueRetain(kOXTNumberTypeInfo);
    else if (p_kind == kOXTEncodedValueKindNameTypeInfo)
        r_value = OXTValueRetain(kOXTNameTypeInfo);
    else if (p_kind == kOXTEncodedValueKindStringTypeInfo)
        r_value = OXTValueRetain(kOXTStringTypeInfo);
    else if (p_kind == kOXTEncodedValueKindDataTypeInfo)
        r_value = OXTValueRetain(kOXTDataTypeInfo);
    else if (p_kind == kOXTEncodedValueKindArrayTypeInfo)
        r_value = OXTValueRetain(kOXTArrayTypeInfo);
    else if (p_kind == kOXTEncodedValueKindProperListTypeInfo)
        r_value = OXTValueRetain(kOXTProperListTypeInfo);
    else if (p_kind == kOXTEncodedValueKindHandlerTypeInfo)
    {
        bool t_success;
        t_success = true;
        
        uindex_t t_param_count = 0;
        if (t_success)
            t_success = OXTPickleReadCount(stream, t_param_count);
        
        OXTAutoArray<OXTHandlerTypeFieldInfo> t_param_info;
        if (t_success)
            t_success = t_param_info . New(t_param_count);
        
        for(uindex_t i = 0; t_success && i < t_param_count; i++)
        {
            uint8_t t_mode;
            t_success = OXTStreamReadUInt8(stream, t_mode) &&
                        t_mode <= kOXTHandlerTypeFieldModeVariadic &&
                        OXTPickleReadTypeInfoRef(stream, p_depth + 1, t_param_info[i] . type);
            if (t_success)
                t_param_info[i] . mode = (OXTHandlerTypeFieldMode)t_mode;
        }
        
        OXTAutoTypeInfoRef t_return_type;
        if (t_success)
            t_success = OXTPickleReadTypeInfoRef(stream, p_depth + 1, &t_return_type);
        
        if (t_success)
            t_success = OXTHandlerTypeInfoCreate(t_param_info . Ptr(), t_param_info . Size(), *t_return_type, r_value);
        
        for(uindex_t i = 0; i < t_param_info . Size(); i++)
        {
            if (t_param_info[i] . type != nil)
                OXTValueRelease(t_param_info[i] . type);
        }
        
        if (!t_success)
            return failed();
    }
    else
    {
        // TODO: Implement record typeinfo reader.
        // TODO: Implement error typeinfo reader.
        // OXT-Beyond: until then they are refused, and so is what is no kind of
        //   typeinfo. These two were read as no typeinfo at all, which nobody
        //   looked for.
        return failed();
    }
    
    return true;
}

static bool OXTPickleReadValueRef(OXTStreamRef stream, uindex_t p_depth, OXTValueRef& r_value)
{
    if (p_depth == kOXTPickleMaxDepth)
        return failed();
    
    uint8_t t_kind;
    if (!OXTStreamReadUInt8(stream, t_kind))
        return failed();
    
    switch(t_kind)
    {
        case kOXTEncodedValueKindNull:
            r_value = OXTValueRetain(kOXTNull);
            break;
            
        case kOXTEncodedValueKindTrue:
            r_value = OXTValueRetain(kOXTTrue);
            break;
        
        case kOXTEncodedValueKindFalse:
            r_value = OXTValueRetain(kOXTFalse);
            break;
            
        case kOXTEncodedValueKindIntegerZero:
            r_value = OXTValueRetain(kOXTZero);
            break;
            
        case kOXTEncodedValueKindIntegerOne:
            r_value = OXTValueRetain(kOXTOne);
            break;
            
        case kOXTEncodedValueKindIntegerMinusOne:
            r_value = OXTValueRetain(kOXTMinusOne);
            break;
            
        case kOXTEncodedValueKindIntegerPositive:
            {
                uint32_t t_value;
                if (!OXTPickleReadCompactUInt(stream, t_value))
                    return failed();
                if (!OXTNumberCreateWithInteger(t_value, (OXTNumberRef&)r_value))
                    return failed();
            }
            break;
        
        case kOXTEncodedValueKindIntegerNegative:
            {
                uint32_t t_value;
                if (!OXTPickleReadCompactUInt(stream, t_value))
                    return failed();
                if (!OXTNumberCreateWithInteger(0 - t_value, (OXTNumberRef&)r_value))
                    return failed();
            }
            break;
            
        case kOXTEncodedValueKindRealZero:
            r_value = OXTValueRetain(kOXTZero); // TODO - this needs to be real zero
            break;
            
        case kOXTEncodedValueKindRealOne:
            r_value = OXTValueRetain(kOXTOne); // TODO - this needs to be real one
            break;
            
        case kOXTEncodedValueKindRealMinusOne:
            r_value = OXTValueRetain(kOXTMinusOne); // TODO - this needs to be real minus one
            break;
            
        case kOXTEncodedValueKindReal:
            {
                double t_value;
                if (!OXTStreamReadDouble(stream, t_value))
                    return failed();
                if (!OXTNumberCreateWithReal(t_value, (OXTNumberRef&)r_value))
                    return failed();
            }
            break;
            
        case kOXTEncodedValueKindName:
            if (!OXTPickleReadNameRef(stream, (OXTNameRef&)r_value))
                return failed();
            break;
            
        case kOXTEncodedValueKindString:
            if (!OXTPickleReadStringRef(stream, (OXTStringRef&)r_value))
                return failed();
            break;
            
        case kOXTEncodedValueKindData:
            {
                uindex_t t_size;
                if (!OXTPickleReadCount(stream, t_size))
                    return failed();
                
                uint8_t *t_bytes;
                if (!OXTMemoryNewArray(t_size, t_bytes))
                    return failed();
                
                if (!OXTStreamRead(stream, t_bytes, t_size) ||
                    !OXTDataCreateWithBytesAndRelease(t_bytes, t_size, (OXTDataRef&)r_value))
                {
                    free(t_bytes);
                    return failed();
                }
            }
            break;
            
        case kOXTEncodedValueKindArray:
            {
                uindex_t t_size;
                if (!OXTPickleReadCount(stream, t_size))
                    return failed();
                
                OXTArrayRef t_array;
                if (!OXTArrayCreateMutable(t_array))
                    return failed();
                
                while(t_size > 0)
                {
                    OXTNewAutoNameRef t_key;
                    OXTAutoValueRef t_element;
                    if (!OXTPickleReadNameRef(stream, &t_key) ||
                        !OXTPickleReadValueRef(stream, p_depth + 1, &t_element) ||
                        !OXTArrayStoreValue(t_array, true, *t_key, *t_element))
                    {
                        OXTValueRelease(t_array);
                        return failed();
                    }
                    
                    t_size -= 1;
                }
                
                r_value = t_array;
            }
            break;
            
        case kOXTEncodedValueKindProperList:
            {
                uindex_t t_size;
                if (!OXTPickleReadCount(stream, t_size))
                    return failed();
                
                OXTProperListRef t_list;
                if (!OXTProperListCreateMutable(t_list))
                    return failed();
                
                while(t_size > 0)
                {
                    OXTAutoValueRef t_value;
                    if (!OXTPickleReadValueRef(stream, p_depth + 1, &t_value) ||
                        !OXTProperListPushElementOntoBack(t_list, *t_value))
                    {
                        OXTValueRelease(t_list);
                        return failed();
                    }
                    
                    t_size -= 1;
                }
                
                r_value = t_list;
            }
            break;
            
        case kOXTEncodedValueKindAliasTypeInfo:
        case kOXTEncodedValueKindNamedTypeInfo:
        case kOXTEncodedValueKindOptionalTypeInfo:
        case kOXTEncodedValueKindAnyTypeInfo:
        case kOXTEncodedValueKindNullTypeInfo:
        case kOXTEncodedValueKindBooleanTypeInfo:
        case kOXTEncodedValueKindNumberTypeInfo:
        case kOXTEncodedValueKindNameTypeInfo:
        case kOXTEncodedValueKindStringTypeInfo:
        case kOXTEncodedValueKindDataTypeInfo:
        case kOXTEncodedValueKindArrayTypeInfo:
        case kOXTEncodedValueKindProperListTypeInfo:
        case kOXTEncodedValueKindRecordTypeInfo:
        case kOXTEncodedValueKindHandlerTypeInfo:
        case kOXTEncodedValueKindErrorTypeInfo:
            if (!OXTPickleReadTypeInfoRefContents(stream, t_kind, p_depth, (OXTTypeInfoRef&)r_value))
                return failed();
            break;
            
        default:
            // OXT-Beyond: a kind that there is not was read as no value at all.
            return failed();
    }

    return true;
}

static bool OXTPickleReadField(OXTStreamRef stream, OXTPickleFieldType p_kind, void *p_base_ptr, void *p_field_ptr, const void *p_aux_ptr, const void *p_extra)
{
    bool t_success;
    t_success = true;
    
    
    switch(p_kind)
    {
        case kOXTPickleFieldTypeNone:
            break;
        case kOXTPickleFieldTypeByte:
            t_success = OXTStreamReadUInt8(stream, *(uint8_t *)p_field_ptr);
            break;
        case kOXTPickleFieldTypeUIndex:
            t_success = OXTPickleReadCompactUInt(stream, *(uindex_t *)p_field_ptr);
            break;
        case kOXTPickleFieldTypeIntEnum:
            t_success = OXTPickleReadCompactUInt(stream, *(uint32_t *)p_field_ptr);
            break;
        case kOXTPickleFieldTypeValueRef:
            t_success = OXTPickleReadValueRef(stream, 0, *(OXTValueRef *)p_field_ptr);
            break;
        case kOXTPickleFieldTypeStringRef:
            t_success = OXTPickleReadStringRef(stream, *(OXTStringRef *)p_field_ptr);
            break;
        case kOXTPickleFieldTypeNameRef:
            t_success = OXTPickleReadNameRef(stream, *(OXTNameRef *)p_field_ptr);
            break;
        case kOXTPickleFieldTypeTypeInfoRef:
            t_success = OXTPickleReadTypeInfoRef(stream, 0, *(OXTTypeInfoRef *)p_field_ptr);
            break;
        case kOXTPickleFieldTypeArrayOfByte:

            t_success = OXTPickleReadCount(stream, *(uindex_t *)p_aux_ptr) &&
                            OXTMemoryNewArray(*(uindex_t *)p_aux_ptr, *(uint8_t **)p_field_ptr) &&
                            OXTStreamRead(stream, *(void **)p_field_ptr, *(uindex_t *)p_aux_ptr);
            break;
        case kOXTPickleFieldTypeArrayOfUIndex:
            
            t_success = OXTPickleReadCount(stream, *(uindex_t *)p_aux_ptr) &&
                        OXTMemoryNewArray(*(uindex_t *)p_aux_ptr, *(uindex_t **)p_field_ptr);
            for(uindex_t i = 0; t_success && i < *(uindex_t *)p_aux_ptr; i++)
                t_success = OXTPickleReadCompactUInt(stream, (*(uindex_t **)p_field_ptr)[i]);
            break;
        case kOXTPickleFieldTypeArrayOfValueRef:
            t_success = OXTPickleReadCount(stream, *(uindex_t *)p_aux_ptr) &&
                            OXTMemoryNewArray(*(uindex_t *)p_aux_ptr, *(OXTValueRef **)p_field_ptr);
            for(uindex_t i = 0; t_success && i < *(uindex_t *)p_aux_ptr; i++)
                t_success = OXTPickleReadValueRef(stream, 0, (*(OXTValueRef **)p_field_ptr)[i]);
            break;
        case kOXTPickleFieldTypeArrayOfNameRef:
            t_success = OXTPickleReadCount(stream, *(uindex_t *)p_aux_ptr) &&
                            OXTMemoryNewArray(*(uindex_t *)p_aux_ptr, *(OXTValueRef **)p_field_ptr);
            for(uindex_t i = 0; t_success && i < *(uindex_t *)p_aux_ptr; i++)
                t_success = OXTPickleReadNameRef(stream, (*(OXTNameRef **)p_field_ptr)[i]);
            break;
        case kOXTPickleFieldTypeArrayOfTypeInfoRef:
            t_success = OXTPickleReadCount(stream, *(uindex_t *)p_aux_ptr) &&
                            OXTMemoryNewArray(*(uindex_t *)p_aux_ptr, *(OXTValueRef **)p_field_ptr);
            for(uindex_t i = 0; t_success && i < *(uindex_t *)p_aux_ptr; i++)
                t_success = OXTPickleReadTypeInfoRef(stream, 0, (*(OXTTypeInfoRef **)p_field_ptr)[i]);
            break;
        case kOXTPickleFieldTypeArrayOfRecord:
            t_success = OXTPickleReadCount(stream, *(uindex_t *)p_aux_ptr) &&
                            OXTMemoryNewArray(*(uindex_t *)p_aux_ptr, ((OXTPickleRecordInfo *)p_extra) -> size, *(void **)p_field_ptr);
            for(uindex_t i = 0; t_success && i < *(uindex_t *)p_aux_ptr; i++)
                t_success = OXTPickleRead(stream, (OXTPickleRecordInfo *)p_extra, *((uint8_t **)p_field_ptr) + i * ((OXTPickleRecordInfo *)p_extra) -> size);
            break;
        case kOXTPickleFieldTypeArrayOfVariant:
            t_success = OXTPickleReadCount(stream, *(uindex_t *)p_aux_ptr) &&
                            OXTMemoryNewArray(*(uindex_t *)p_aux_ptr, *(void ***)p_field_ptr);
            for(uindex_t i = 0; t_success && i < *(uindex_t *)p_aux_ptr; i++)
            {
                OXTPickleVariantInfo *t_info;
                t_info = (OXTPickleVariantInfo *)p_extra;
                
                uint32_t t_kind;
                t_success = OXTPickleReadCompactUInt(stream, t_kind);
                if (!t_success)
                    break;
                
                OXTPickleRecordInfo *t_record_info;
                t_record_info = nil;
                for(int j = 0; t_info -> cases[j] . kind != -1; j++)
	                if (t_kind < INT_MAX &&
	                    int(t_kind) == t_info -> cases[j] . kind)
                    {
                        t_record_info = t_info -> cases[j] . record;
                        break;
                    }
                
                if (t_record_info != nil)
                {
                    void *t_new_record = nil;
                    t_success = OXTMemoryNew(t_record_info -> size, t_new_record);
                    if (t_success)
                        t_success = OXTPickleRead(stream, t_record_info, t_new_record);
                    if (t_success)
                    {
                        *(uint32_t *)(((uint8_t *)t_new_record) + t_info -> kind_offset) = t_kind;
                        (*(void ***)p_field_ptr)[i] = t_new_record;
                    }
                    else
                        free(t_new_record);
                }
                else
                    t_success = false;
            }
            break;
    }
    
    if (!t_success)
        return failed();
    
    return t_success;
}

OXT_DLLEXPORT_DEF
bool OXTPickleRead(OXTStreamRef stream, OXTPickleRecordInfo *p_info, void* r_record)
{
    bool t_success;
    t_success = true;
    
    for(uindex_t i = 0; t_success && p_info -> fields[i] . kind != kOXTPickleFieldTypeNone; i++)
    {
        OXTPickleRecordFieldInfo *t_field;
        t_field = &p_info -> fields[i];
        
        void *t_field_ptr, *t_extra_field_ptr;
        t_field_ptr = static_cast<uint8_t *>(r_record) + t_field -> field_offset;
        t_extra_field_ptr = static_cast<uint8_t *>(r_record) + t_field -> aux_field_offset;
        t_success = OXTPickleReadField(stream, t_field -> kind, r_record, t_field_ptr, t_extra_field_ptr, t_field -> extra);
    }

    if (!t_success)
        OXTPickleRelease(p_info, r_record);

    return t_success;
}

////////////////////////////////////////////////////////////////////////////////

// We encode uint's as a sequence of bytes, each byte containing 7-bits of the
// final value. The last byte in the sequence has 0 as the top-bit, the rest have
// 1 as the top-bit.
static bool OXTPickleWriteCompactUInt(OXTStreamRef stream, uint32_t p_value)
{
    // We encode 7 bits per byte, meaning a maximum of 5 bytes to encode a 32-bit
    // integer.
    uint8_t t_bytes[5];
    uindex_t t_index;
    t_index = 0;
    do
    {
        // Fetch the next 7 bits.
        uint8_t t_byte;
        t_byte = p_value & 0x7f;
        
        // Remove from the value.
        p_value = p_value >> 7;
        
        // If there is anything left in the value, mark the top-bit.
        if (p_value != 0)
            t_byte |= 1 << 7;
        
        t_bytes[t_index++] = t_byte;
    }
    while(p_value != 0);
    
    return OXTStreamWrite(stream, t_bytes, t_index);
}

static bool OXTPickleWriteStringRef(OXTStreamRef stream, OXTStringRef p_value)
{
    OXTAutoStringRefAsUTF8String t_utf8_string;
    if (!t_utf8_string . Lock(p_value))
        return failed();
    
    return OXTPickleWriteCompactUInt(stream, t_utf8_string . Size()) &&
            OXTStreamWrite(stream, *t_utf8_string, t_utf8_string . Size());
}

static bool OXTPickleWriteTypeInfoRef(OXTStreamRef stream, OXTTypeInfoRef p_value)
{
    bool t_success;
    t_success = true;
    
    if (OXTTypeInfoIsAlias(p_value))
    {
        if (t_success)
            t_success = OXTStreamWriteUInt8(stream, kOXTEncodedValueKindAliasTypeInfo);
        if (t_success)
            t_success = OXTPickleWriteStringRef(stream, OXTNameGetString(OXTAliasTypeInfoGetName(p_value)));
        if (t_success)
            t_success = OXTPickleWriteTypeInfoRef(stream, OXTAliasTypeInfoGetTarget(p_value));
    }
    else if (OXTTypeInfoIsNamed(p_value))
    {
        if (t_success)
            t_success = OXTStreamWriteUInt8(stream, kOXTEncodedValueKindNamedTypeInfo);
        if (t_success)
            t_success = OXTPickleWriteStringRef(stream, OXTNameGetString(OXTNamedTypeInfoGetName(p_value)));
    }
    else if (OXTTypeInfoIsOptional(p_value))
    {
        if (t_success)
            t_success = OXTStreamWriteUInt8(stream, kOXTEncodedValueKindOptionalTypeInfo);
        if (t_success)
            t_success = OXTPickleWriteTypeInfoRef(stream, OXTOptionalTypeInfoGetBaseTypeInfo(p_value));
    }
    else if (OXTTypeInfoIsHandler(p_value))
    {
        t_success = OXTStreamWriteUInt8(stream, kOXTEncodedValueKindHandlerTypeInfo) &&
                        OXTPickleWriteCompactUInt(stream, OXTHandlerTypeInfoGetParameterCount(p_value));
        for(uindex_t i = 0; t_success && i < OXTHandlerTypeInfoGetParameterCount(p_value); i++)
            t_success = OXTStreamWriteUInt8(stream, OXTHandlerTypeInfoGetParameterMode(p_value, i)) &&
                            OXTPickleWriteTypeInfoRef(stream, OXTHandlerTypeInfoGetParameterType(p_value, i));
        if (t_success)
            t_success = OXTPickleWriteTypeInfoRef(stream, OXTHandlerTypeInfoGetReturnType(p_value));
    }
    else if (p_value == kOXTAnyTypeInfo)
        t_success = OXTStreamWriteUInt8(stream, kOXTEncodedValueKindAnyTypeInfo);
    else if (p_value == kOXTNullTypeInfo)
        t_success = OXTStreamWriteUInt8(stream, kOXTEncodedValueKindNullTypeInfo);
    else if (p_value == kOXTBooleanTypeInfo)
        t_success = OXTStreamWriteUInt8(stream, kOXTEncodedValueKindBooleanTypeInfo);
    else if (p_value == kOXTNumberTypeInfo)
        t_success = OXTStreamWriteUInt8(stream, kOXTEncodedValueKindNumberTypeInfo);
    else if (p_value == kOXTStringTypeInfo)
        t_success = OXTStreamWriteUInt8(stream, kOXTEncodedValueKindStringTypeInfo);
    else if (p_value == kOXTNameTypeInfo)
        t_success = OXTStreamWriteUInt8(stream, kOXTEncodedValueKindNameTypeInfo);
    else if (p_value == kOXTDataTypeInfo)
        t_success = OXTStreamWriteUInt8(stream, kOXTEncodedValueKindDataTypeInfo);
    else if (p_value == kOXTArrayTypeInfo)
        t_success = OXTStreamWriteUInt8(stream, kOXTEncodedValueKindArrayTypeInfo);
    else if (p_value == kOXTProperListTypeInfo)
        t_success = OXTStreamWriteUInt8(stream, kOXTEncodedValueKindProperListTypeInfo);
    else
    {
        // TODO: Write out record typeinfo.
        // TODO: Write out error typeinfo.
        // OXT-Beyond: only their kind was written, or for some nothing, and
        //   what came next could not be read then.
        t_success = false;
    }
    
    if (!t_success)
        return failed();
    
    return t_success;
}

static bool OXTPickleWriteValueRef(OXTStreamRef stream, OXTValueRef p_value)
{
    bool t_success;
    t_success = true;
    
    switch(OXTValueGetTypeCode(p_value))
    {
        case kOXTValueTypeCodeNull:
            t_success = OXTStreamWriteUInt8(stream, kOXTEncodedValueKindNull);
            break;
        case kOXTValueTypeCodeBoolean:
            t_success = OXTStreamWriteUInt8(stream, (OXTBooleanRef)p_value == kOXTTrue ? kOXTEncodedValueKindTrue : kOXTEncodedValueKindFalse);
            break;
        case kOXTValueTypeCodeNumber:
            if (OXTNumberIsInteger((OXTNumberRef)p_value))
            {
                integer_t t_integer;
                t_integer = OXTNumberFetchAsInteger((OXTNumberRef)p_value);
                if (OXTAbs(t_integer) <= 1)
                {
                    if (t_success)
                        t_success = OXTStreamWriteUInt8(stream,
                                                       t_integer == 0 ? kOXTEncodedValueKindIntegerZero :
                                                        (t_integer == 1 ? kOXTEncodedValueKindIntegerOne : kOXTEncodedValueKindIntegerMinusOne));
                }
                else
                {
                    if (t_success)
                        t_success = OXTStreamWriteUInt8(stream, t_integer > 0 ? kOXTEncodedValueKindIntegerPositive : kOXTEncodedValueKindIntegerNegative);
                    if (t_success)
                        t_success = OXTPickleWriteCompactUInt(stream, OXTAbs(t_integer));
                }
            }
            else
            {
                double t_real;
                t_real = OXTNumberFetchAsReal((OXTNumberRef)p_value);
                if (t_real == 0.0)
                {
                    if (t_success)
                        t_success = OXTStreamWriteUInt8(stream, kOXTEncodedValueKindRealZero);
                }
                else if (t_real == 1.0)
                {
                    if (t_success)
                        t_success = OXTStreamWriteUInt8(stream, kOXTEncodedValueKindRealOne);
                }
                else if (t_real == -1.0)
                {
                    if (t_success)
                        t_success = OXTStreamWriteUInt8(stream, kOXTEncodedValueKindRealMinusOne);
                }
                else
                {
                    if (t_success)
                        t_success = OXTStreamWriteUInt8(stream, kOXTEncodedValueKindReal);
                    if (t_success)
                        t_success = OXTStreamWriteDouble(stream, t_real);
                }
            }
            break;
        case kOXTValueTypeCodeName:
            if (t_success)
                t_success = OXTStreamWriteUInt8(stream, kOXTEncodedValueKindName);
            if (t_success)
                t_success = OXTPickleWriteStringRef(stream, OXTNameGetString((OXTNameRef)p_value));
            break;
        case kOXTValueTypeCodeString:
            if (t_success)
                t_success = OXTStreamWriteUInt8(stream, kOXTEncodedValueKindString);
            if (t_success)
                t_success = OXTPickleWriteStringRef(stream, (OXTStringRef)p_value);
            break;
        case kOXTValueTypeCodeData:
            if (t_success)
                t_success = OXTStreamWriteUInt8(stream, kOXTEncodedValueKindData);
            if (t_success)
                t_success = OXTPickleWriteCompactUInt(stream, OXTDataGetLength((OXTDataRef)p_value));
            if (t_success)
                t_success = OXTStreamWrite(stream, OXTDataGetBytePtr((OXTDataRef)p_value), OXTDataGetLength((OXTDataRef)p_value));
            break;
        case kOXTValueTypeCodeArray:
            if (t_success)
                t_success = OXTStreamWriteUInt8(stream, kOXTEncodedValueKindArray);
            if (t_success)
                t_success = OXTPickleWriteCompactUInt(stream, OXTArrayGetCount((OXTArrayRef)p_value));
            if (t_success)
            {
                OXTNameRef t_key;
                OXTValueRef t_element;
                uintptr_t t_iterator;
                t_iterator = 0;
                while(t_success &&
                      OXTArrayIterate((OXTArrayRef)p_value, t_iterator, t_key, t_element))
                    t_success = OXTPickleWriteStringRef(stream, OXTNameGetString(t_key)) &&
                                    OXTPickleWriteValueRef(stream, t_element);
                
            }
            break;
        case kOXTValueTypeCodeProperList:
            if (t_success)
                t_success = OXTStreamWriteUInt8(stream, kOXTEncodedValueKindProperList);
            if (t_success)
                t_success = OXTPickleWriteCompactUInt(stream, OXTProperListGetLength((OXTProperListRef)p_value));
            if (t_success)
            {
                OXTValueRef t_element;
                uintptr_t t_iterator;
                t_iterator = 0;
                while(t_success &&
                      OXTProperListIterate((OXTProperListRef)p_value, t_iterator, t_element))
                    t_success = OXTPickleWriteValueRef(stream, t_element);
            }
            break;
        case kOXTValueTypeCodeTypeInfo:
            if (t_success)
                t_success = OXTPickleWriteTypeInfoRef(stream, (OXTTypeInfoRef)p_value);
            break;
        default:
            // Unsupported value for pickle.
            return failed();
    }
    
    if (!t_success)
        return failed();
    
    return t_success;
}

static bool OXTPickleWriteField(OXTStreamRef stream, OXTPickleFieldType p_kind, void *p_base_ptr, void *p_field_ptr, const void *p_aux_ptr, const void *p_extra)
{
    bool t_success;
    t_success = true;
    
    switch(p_kind)
    {
        case kOXTPickleFieldTypeNone:
            break;
        case kOXTPickleFieldTypeByte:
            t_success = OXTStreamWriteUInt8(stream, *(uint8_t *)p_field_ptr);
            break;
        case kOXTPickleFieldTypeUIndex:
            t_success = OXTPickleWriteCompactUInt(stream, *(uindex_t *)p_field_ptr);
            break;
        case kOXTPickleFieldTypeIntEnum:
            t_success = OXTPickleWriteCompactUInt(stream, *(intenum_t *)p_field_ptr);
            break;
        case kOXTPickleFieldTypeValueRef:
            t_success = OXTPickleWriteValueRef(stream, *(OXTValueRef *)p_field_ptr);
            break;
        case kOXTPickleFieldTypeStringRef:
            t_success = OXTPickleWriteStringRef(stream, *(OXTStringRef *)p_field_ptr);
            break;
        case kOXTPickleFieldTypeNameRef:
            t_success = OXTPickleWriteStringRef(stream, OXTNameGetString(*(OXTNameRef *)p_field_ptr));
            break;
        case kOXTPickleFieldTypeTypeInfoRef:
            t_success = OXTPickleWriteTypeInfoRef(stream, *(OXTTypeInfoRef *)p_field_ptr);
            break;
        case kOXTPickleFieldTypeArrayOfByte:
            t_success = OXTPickleWriteCompactUInt(stream, *(uindex_t *)p_aux_ptr) &&
                            OXTStreamWrite(stream, *(const uint8_t **)p_field_ptr, *(uindex_t *)p_aux_ptr);
            break;
        case kOXTPickleFieldTypeArrayOfUIndex:
            t_success = OXTPickleWriteCompactUInt(stream, *(uindex_t *)p_aux_ptr);
            for(uindex_t i = 0; t_success && i < *(uindex_t *)p_aux_ptr; i++)
                t_success = OXTPickleWriteCompactUInt(stream, (*(uindex_t **)p_field_ptr)[i]);
            break;
        case kOXTPickleFieldTypeArrayOfValueRef:
            t_success = OXTPickleWriteCompactUInt(stream, *(uindex_t *)p_aux_ptr);
            for(uindex_t i = 0; t_success && i < *(uindex_t *)p_aux_ptr; i++)
                t_success = OXTPickleWriteValueRef(stream, (*(OXTValueRef **)p_field_ptr)[i]);
            break;
        case kOXTPickleFieldTypeArrayOfNameRef:
            t_success = OXTPickleWriteCompactUInt(stream, *(uindex_t *)p_aux_ptr);
            for(uindex_t i = 0; t_success && i < *(uindex_t *)p_aux_ptr; i++)
                t_success = OXTPickleWriteStringRef(stream, OXTNameGetString((*(OXTNameRef **)p_field_ptr)[i]));
            break;
        case kOXTPickleFieldTypeArrayOfTypeInfoRef:
            t_success = OXTPickleWriteCompactUInt(stream, *(uindex_t *)p_aux_ptr);
            for(uindex_t i = 0; t_success && i < *(uindex_t *)p_aux_ptr; i++)
                t_success = OXTPickleWriteTypeInfoRef(stream, (*(OXTTypeInfoRef **)p_field_ptr)[i]);
            break;
        case kOXTPickleFieldTypeArrayOfRecord:
            t_success = OXTPickleWriteCompactUInt(stream, *(uindex_t *)p_aux_ptr);
            for(uindex_t i = 0; t_success && i < *(uindex_t *)p_aux_ptr; i++)
                t_success = OXTPickleWrite(stream, (OXTPickleRecordInfo *)p_extra, *((uint8_t **)p_field_ptr) + i * ((OXTPickleRecordInfo *)p_extra) -> size);
            break;
        case kOXTPickleFieldTypeArrayOfVariant:
            t_success = OXTPickleWriteCompactUInt(stream, *(uindex_t *)p_aux_ptr);
            for(uindex_t i = 0; t_success && i < *(uindex_t *)p_aux_ptr; i++)
            {
                void *t_variant;
                t_variant = (*(void ***)p_field_ptr)[i];
                
                OXTPickleVariantInfo *t_info;
                t_info = (OXTPickleVariantInfo *)p_extra;
                
                int t_kind;
                t_kind = *((int *)((uint8_t *)t_variant + t_info -> kind_offset));
                
                OXTPickleRecordInfo *t_record_info;
                t_record_info = nil;
                for(int t_cases = 0; t_info -> cases[t_cases] . kind != -1; t_cases++)
                    if (t_kind == t_info -> cases[t_cases] . kind)
                    {
                        t_record_info = t_info -> cases[t_cases] . record;
                        break;
                    }
                
                if (t_record_info != nil)
                {
                    t_success = OXTPickleWriteCompactUInt(stream, t_kind) &&
                                    OXTPickleWrite(stream, t_record_info, t_variant);
                }
                else
                    t_success = false;
            }
            break;
    }
    
    if (!t_success)
        return failed();
    
    return t_success;
}

OXT_DLLEXPORT_DEF
bool OXTPickleWrite(OXTStreamRef stream, OXTPickleRecordInfo *p_info, void *p_record)
{
    bool t_success;
    t_success = true;
    
    for(uindex_t i = 0; t_success && p_info -> fields[i] . kind != kOXTPickleFieldTypeNone; i++)
    {
        OXTPickleRecordFieldInfo *t_field;
        t_field = &p_info -> fields[i];
        
        void *t_field_ptr, *t_extra_field_ptr;
        t_field_ptr = static_cast<uint8_t *>(p_record) + t_field -> field_offset;
        t_extra_field_ptr = static_cast<uint8_t *>(p_record) + t_field -> aux_field_offset;
        t_success = OXTPickleWriteField(stream, t_field -> kind, p_record, t_field_ptr, t_extra_field_ptr, t_field -> extra);
    }
        
    return t_success;
}

////////////////////////////////////////////////////////////////////////////////

static void OXTPickleReleaseField(OXTPickleFieldType p_kind, void *p_base_ptr, void *p_field_ptr, const void *p_aux_ptr, const void *p_extra)
{
    switch(p_kind)
    {
        case kOXTPickleFieldTypeValueRef:
        case kOXTPickleFieldTypeStringRef:
        case kOXTPickleFieldTypeNameRef:
        case kOXTPickleFieldTypeTypeInfoRef:
            OXTValueRelease(*(OXTValueRef *)p_field_ptr);
            *(OXTValueRef *)p_field_ptr = nil;
            break;
            
        // (An array that there was no memory for has its number of elements all the same. It
        // has to be 0 afterwards, as whoever has the record can look at it.)
        case kOXTPickleFieldTypeArrayOfByte:
        case kOXTPickleFieldTypeArrayOfUIndex:
            free(*(void **)p_field_ptr);
            *(uindex_t *)p_aux_ptr = 0;
            *(OXTValueRef *)p_field_ptr = nil;
            break;
            
        // (The number of elements is read before there is memory for them, so
        //  that there can be a number and no array)
        case kOXTPickleFieldTypeArrayOfValueRef:
        case kOXTPickleFieldTypeArrayOfNameRef:
        case kOXTPickleFieldTypeArrayOfTypeInfoRef:
            if (*(OXTValueRef **)p_field_ptr != nil)
            {
                for(uindex_t i = 0; i < *(uindex_t *)p_aux_ptr; i++)
                    OXTValueRelease((*(OXTValueRef **)p_field_ptr)[i]);
                free(*(OXTValueRef **)p_field_ptr);
                *(OXTValueRef *)p_field_ptr = nil;
            }
            *(uindex_t *)p_aux_ptr = 0;
            break;
        
        case kOXTPickleFieldTypeArrayOfRecord:
            if (*(void **)p_field_ptr != nil)
            {
                for(uindex_t i = 0; i < *(uindex_t *)p_aux_ptr; i++)
                    OXTPickleRelease((OXTPickleRecordInfo *)p_extra, *((uint8_t **)p_field_ptr) + i * ((OXTPickleRecordInfo *)p_extra) -> size);
                free(*(void **)p_field_ptr);
                *(OXTValueRef *)p_field_ptr = nil;
            }
            *(uindex_t *)p_aux_ptr = 0;
            break;
            
        case kOXTPickleFieldTypeArrayOfVariant:
            if (*(void **)p_field_ptr != nil)
            {
                for(uindex_t i = 0; i < *(uindex_t *)p_aux_ptr; i++)
                {
                    void *t_variant;
                    t_variant = (*(void ***)p_field_ptr)[i];
                
                    if (t_variant != nil)
                    {
                        OXTPickleVariantInfo *t_info;
                        t_info = (OXTPickleVariantInfo *)p_extra;
                        
                        int t_kind;
                        t_kind = *((int *)((uint8_t *)t_variant + t_info -> kind_offset));

                        for(int t_case = 0; t_info -> cases[t_case] . kind != -1; t_case++)
                            if (t_kind == t_info -> cases[t_case] . kind)
                            {
                                OXTPickleRelease(t_info -> cases[t_case] . record, t_variant);
                                break;
                            }
                        
                        free(t_variant);
                    }
                }
                free(*(void **)p_field_ptr);
                *(OXTValueRef *)p_field_ptr = nil;
            }
            *(uindex_t *)p_aux_ptr = 0;
            break;
            
        default:
            break;
    }
}

OXT_DLLEXPORT_DEF
void OXTPickleRelease(OXTPickleRecordInfo *p_info, void *p_record)
{
    for(uindex_t i = 0; p_info -> fields[i] . kind != kOXTPickleFieldTypeNone; i++)
    {
        void *t_field_ptr, *t_extra_field_ptr;
        t_field_ptr = static_cast<uint8_t *>(p_record) + p_info -> fields[i] . field_offset;
        t_extra_field_ptr = static_cast<uint8_t *>(p_record) + p_info -> fields[i] . aux_field_offset;
        OXTPickleReleaseField(p_info -> fields[i] . kind, p_record, t_field_ptr, t_extra_field_ptr, p_info -> fields[i] . extra);
    }
}

////////////////////////////////////////////////////////////////////////////////
