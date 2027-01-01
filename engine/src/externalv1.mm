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


#include "param.h"
#include "scriptpt.h"
#include "chunk.h"
#include "handler.h"
#include "license.h"
#include "util.h"
#include "oxterror.h"
#include "osspec.h"
#include "globals.h"
#include "object.h"
#include "oxtcontrol.h"
#include "notify.h"
#include "stack.h"
#include "card.h"
#include "eventqueue.h"

#include "external.h"
#include "externalv1.h"

#import "Foundation/Foundation.h"

extern "C"
{
    OXTExternalError OXTValueFromObjcValue(id, OXTValueRef&);
    OXTExternalError OXTArrayToObjcArray(OXTArrayRef, NSArray*&);
    OXTExternalError OXTArrayFromObjcDictionary(NSDictionary*, OXTArrayRef&);
    OXTExternalError OXTArrayFromObjcArray(NSArray*, OXTArrayRef&);
    OXTExternalError OXTValueToObjcValue(OXTValueRef, id&);
}

extern "C" OXTExternalError OXTValueFromObjcValue(id src, OXTValueRef &var)
{
    if (src == nil || [src isKindOfClass: [NSNull class]])
    {
        var = OXTValueRetain(kOXTEmptyString);
    }
    else if ((CFBooleanRef)src == kCFBooleanTrue || (CFBooleanRef)src == kCFBooleanFalse)
    {
        if ((CFBooleanRef)src == kCFBooleanTrue)
            var = OXTValueRetain(kOXTTrue);
        else
            var = OXTValueRetain(kOXTFalse);
    }
    else if ([src isKindOfClass: [NSNumber class]])
    {
        CFNumberRef t_number;
        t_number = (CFNumberRef)src;
        
        if (CFNumberIsFloatType(t_number))
        {
            real64_t t_double;
            if (!CFNumberGetValue(t_number, kCFNumberFloat64Type, &t_double))
                return kOXTExternalErrorNotANumber;
            else if (!OXTNumberCreateWithReal(t_double, (OXTNumberRef&)var))
                return kOXTExternalErrorNotANumber;
        }
        else
        {
            int32_t t_integer;
            if (!CFNumberGetValue(t_number, kCFNumberIntType, &t_integer))
                return kOXTExternalErrorNotANumber;
            else if (!OXTNumberCreateWithInteger(t_integer, (OXTNumberRef&)var))
                return kOXTExternalErrorNotAnInteger;
        }
    }
    else if ([src isKindOfClass: [NSString class]])
    {
        OXTAutoStringRef t_string;
        
        if (!OXTStringCreateWithCFStringRef((CFStringRef)src, &t_string))
            return kOXTExternalErrorNotAString;
        
        var = OXTValueRetain(*t_string);
    }
    else if ([src isKindOfClass: [NSData class]])
    {
        OXTAutoStringRef t_string;
        CFDataRef t_data;
        t_data = (CFDataRef)src;
        
        if (!OXTStringCreateWithBytes(CFDataGetBytePtr(t_data), CFDataGetLength(t_data), kOXTStringEncodingNative, false, &t_string))
            return kOXTExternalErrorOutOfMemory;
        
        var = OXTValueRetain(*t_string);
    }
    else if ([src isKindOfClass: [NSArray class]])
        return OXTArrayFromObjcArray((NSArray*)src, (OXTArrayRef&)var);
    
    else if ([src isKindOfClass: [NSDictionary class]])
        return OXTArrayFromObjcDictionary((NSDictionary*)src, (OXTArrayRef&)var);
    else
    {
        OXTAutoStringRef t_string;
        NSString *t_as_string;
        t_as_string = [src description];
        if (!OXTStringCreateWithCFStringRef((CFStringRef)t_as_string, &t_string))
            return kOXTExternalErrorOutOfMemory;
        
        var = OXTValueRetain(*t_string);
    }
    
    return kOXTExternalErrorNone;
}

static void OXTObjcRelease(id p_object)
{
    [p_object release];
}

// The objects that go into an NSArray or an NSDictionary, which makes its own of them
typedef OXTAutoCustomPointerArray<id, OXTObjcRelease> OXTAutoObjcObjects;

// Convert a LiveCode array into an NSArray. The returned NSArray is alloc'd.
extern "C" OXTExternalError OXTArrayToObjcArray(OXTArrayRef src, NSArray*& r_dst)
{
    OXTExternalError t_error;
    t_error = kOXTExternalErrorNone;
    
    if (t_error == kOXTExternalErrorNone)
    {
        bool t_is_sequence;
        t_is_sequence = OXTArrayIsSequence(src);
        if (t_error == kOXTExternalErrorNone && !t_is_sequence)
            t_error = kOXTExternalErrorNotASequence;
    }
    
    uint32_t t_count;
    t_count = 0;
    if (t_error == kOXTExternalErrorNone)
        t_count = OXTArrayGetCount(src);
    
    OXTAutoObjcObjects t_objects;
    if (t_error == kOXTExternalErrorNone && !t_objects . New(t_count))
        t_error = kOXTExternalErrorOutOfMemory;
    
    uintptr_t t_iterator;
    t_iterator = 0;
    for(uintptr_t i = 0; i < t_count && t_error == kOXTExternalErrorNone; ++i)
    {
        // Fetch the key and value.
        OXTNameRef t_key;
        OXTValueRef t_value;
        
        if (t_error == kOXTExternalErrorNone)
        {
            if (!OXTArrayIterate(src, t_iterator, t_key, t_value))
                t_error = kOXTExternalErrorNotAnArray;
        }
        
        // Now convert the value - remembering that LC sequences are 1 based, and
        // Objc arrays are 0 based. Note that we don't have to validate the key as
        // its guaranteed to be of the correct form as we checked the array was a
        // sequence.
        int4 t_index;
        if (t_error == kOXTExternalErrorNone
            && !OXTU_strtol(OXTNameGetString(t_key), t_index))
            t_error= kOXTExternalErrorNotASequence;
        
        if (t_error == kOXTExternalErrorNone)
            t_error = OXTValueToObjcValue(t_value, t_objects[t_index - 1]);
    }
    
    // If we succeeded, then try to build an NSArray.
    NSArray *t_array;
    if (t_error == kOXTExternalErrorNone)
    {
        t_array = [[NSArray alloc] initWithObjects: t_objects . Ptr() count: t_count];
        if (t_array == nil)
            t_error = kOXTExternalErrorOutOfMemory;
    }
    
    if (t_error == kOXTExternalErrorNone)
        r_dst = t_array;
    
    return t_error;
}

extern "C" OXTExternalError OXTArrayFromObjcArray(NSArray *src, OXTArrayRef &r_array)
{
    OXTExternalError t_error;
    t_error = kOXTExternalErrorNone;
    
    OXTAutoArrayRef t_array;
    
    if (!OXTArrayCreateMutable(&t_array))
        return kOXTExternalErrorOutOfMemory;
    
    for(unsigned int t_index = 0; t_index < [src count] && t_error == kOXTExternalErrorNone; t_index++)
    {
        // SN-2014-11-24: [[ Bug 14057 ]] Function rewritten as ExternalVariable are not anymore the values
        //  stored in the arrays.
        OXTAutoValueRef t_value;
        if (t_error == kOXTExternalErrorNone)
            t_error = OXTValueFromObjcValue([src objectAtIndex: t_index], &t_value);
        
        if (t_error == kOXTExternalErrorNone)
        {
            if (!OXTArrayStoreValueAtIndex(*t_array, t_index + 1, *t_value))
                t_error = kOXTExternalErrorOutOfMemory;
        }
    }
    
    if (t_error == kOXTExternalErrorNone)
    {
        if (!OXTArrayCopy(*t_array, r_array))
            t_error = kOXTExternalErrorOutOfMemory;
    }
    
    return t_error;
}

extern "C" OXTExternalError OXTArrayToObjcDictionary(OXTArrayRef p_input, NSDictionary*& r_dst)
{
    OXTExternalError t_error;
    t_error = kOXTExternalErrorNone;
    
    uint32_t t_count;
    t_count = 0;
    if (t_error == kOXTExternalErrorNone)
        t_count = OXTArrayGetCount(p_input);
    
    OXTAutoObjcObjects t_keys, t_values;
    if (t_error == kOXTExternalErrorNone &&
        (!t_keys . New(t_count) || !t_values . New(t_count)))
        t_error = kOXTExternalErrorOutOfMemory;
    
    uintptr_t t_iterator;
    t_iterator = 0;
    for(uint32_t i = 0; i < t_count && t_error == kOXTExternalErrorNone; ++i)
    {
        // Fetch the key and value.
        OXTNameRef t_key;
        OXTValueRef t_value;
        if (t_error == kOXTExternalErrorNone)
            if (!OXTArrayIterate(p_input, t_iterator, t_key, t_value))
                t_error = kOXTExternalErrorNotAnArray;
        
        // Convert the key.
        if (t_error == kOXTExternalErrorNone)
        {
            if (!OXTStringConvertToCFStringRef(OXTNameGetString(t_key), (CFStringRef&)t_keys[i]))
                t_error = kOXTExternalErrorOutOfMemory;
        }
        
        // Now convert the value.
        if (t_error == kOXTExternalErrorNone)
            t_error = OXTValueToObjcValue(t_value, t_values[i]);
    }
    
    // If we succeeded then build the dictionary.
    NSDictionary *t_dictionary;
    if (t_error == kOXTExternalErrorNone)
    {
        t_dictionary = [[NSDictionary alloc] initWithObjects: t_values . Ptr() forKeys: t_keys . Ptr() count: t_count];
        if (t_dictionary == nil)
            t_error = kOXTExternalErrorOutOfMemory;
    }
    
    if (t_error == kOXTExternalErrorNone)
        r_dst = t_dictionary;
    
    return t_error;
}

extern "C" OXTExternalError OXTArrayFromObjcDictionary(NSDictionary *p_src, OXTArrayRef &r_array)
{
    OXTExternalError t_error;
    t_error = kOXTExternalErrorNone;
    
    OXTAutoArrayRef t_array;
    if (!OXTArrayCreateMutable(&t_array))
        return kOXTExternalErrorOutOfMemory;
    
    NSAutoreleasePool *t_pool;
    t_pool = [[NSAutoreleasePool alloc] init];
#ifndef __OBJC2__
    NSEnumerator *t_enumerator;
    t_enumerator = [p_src keyEnumerator];
    for(;;)
    {
        id t_key;
        t_key = [t_enumerator nextObject];
        if (t_key == nil)
            break;
#else
        for(id t_key in p_src)
        {
#endif
            if (t_error == kOXTExternalErrorNone && ![t_key isKindOfClass: [NSString class]])
                t_error = kOXTExternalErrorCannotEncodeMap;
            
            // SN-2014-11-24: [[ Bug 14057 ]] Function rewritten as ExternalVariable are not anymore the values
            //  stored in the arrays.
            OXTAutoStringRef t_key_stringref;
            OXTNewAutoNameRef t_key_nameref;
            
            if (t_error == kOXTExternalErrorNone)
            {
                if (!OXTStringCreateWithCFStringRef((CFStringRef)t_key, &t_key_stringref) ||
                    !OXTNameCreate(*t_key_stringref, &t_key_nameref))
                    t_error = kOXTExternalErrorOutOfMemory;
            }
            
            OXTAutoValueRef t_value;
            
            if (t_error == kOXTExternalErrorNone)
                t_error = OXTValueFromObjcValue([p_src objectForKey: t_key], &t_value);
            
            if (t_error == kOXTExternalErrorNone)
            {
                if (!OXTArrayStoreValue(*t_array, false, *t_key_nameref, *t_value))
                    t_error = kOXTExternalErrorOutOfMemory;
            }
        }
        [t_pool release];
        
        if (t_error == kOXTExternalErrorNone
            && !OXTArrayCopy(*t_array, r_array))
            t_error = kOXTExternalErrorOutOfMemory;
        
        return t_error;
    }

// Convert a LiveCode value into an element of an Objc Array/Dictionary. This
// converts all non-array values to strings, arrays which are sequences to
// NSArray, and arrays which are maps to NSDictionary.
extern "C" OXTExternalError OXTValueToObjcValue(OXTValueRef p_input, id& r_dst)
{
    OXTExternalError t_error;
    t_error = kOXTExternalErrorNone;
    
    if (OXTValueIsEmpty(p_input))
    {
        r_dst = @"";
    }
    else if (OXTValueGetTypeCode(p_input) != kOXTValueTypeCodeArray)
    {
        OXTAutoStringRef t_stringref;
        
        t_error = OXTExternalVariable::ConvertToString(p_input, kOXTExternalValueOptionDefaultNumberFormat, &t_stringref);
        
        if (t_error != kOXTExternalErrorNone)
            return t_error;
        
        if (!OXTStringConvertToCFStringRef(*t_stringref, (CFStringRef&)r_dst))
            return kOXTExternalErrorOutOfMemory;
    }
    // p_input is an OXTArrayRef
    else if (OXTArrayIsSequence((OXTArrayRef)p_input))
        return OXTArrayToObjcArray((OXTArrayRef)p_input, (NSArray*&)r_dst);
    else
        return OXTArrayToObjcDictionary((OXTArrayRef)p_input, (NSDictionary*&)r_dst);
    
    return (OXTExternalError)t_error;
}
    
