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

// The Mac's kinds of values that an external can give and be given: NSString, CFNumber and so on.
// (What turns arrays into them is in externalv1.mm)

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "externalv1.h"

#include <CoreFoundation/CoreFoundation.h>

typedef const void* id;
extern void OXTCFAutorelease(id);

// MW-2013-06-14: [[ ExternalsApiV5 ]] New methods to convert to/from objc-arrays
//   and dictionaries.
// SN-2015-01-14: [[ Bug 14057 ]] Update the prototype to use OXTArrays directly
extern "C" OXTExternalError OXTArrayFromObjcArray(CFArrayRef p_src, OXTArrayRef& r_array);
extern "C" OXTExternalError OXTArrayToObjcArray(OXTArrayRef p_src, CFArrayRef& r_array);
extern "C" OXTExternalError OXTArrayFromObjcDictionary(CFDictionaryRef p_src, OXTArrayRef &r_array);
extern "C" OXTExternalError OXTArrayToObjcDictionary(OXTArrayRef p_src, CFDictionaryRef& r_dictionary);

// SN-2015-01-14: [[ Bug 14057 ]] Added conversion functions
extern "C" OXTExternalError OXTValueFromObjcValue(id src, OXTValueRef &var);
extern "C" OXTExternalError OXTValueToObjcValue(OXTValueRef p_input, id& r_dst);

////////////////////////////////////////////////////////////////////////////////

OXTExternalError OXTExternalVariableStoreSystemValue(OXTExternalVariableRef var, OXTExternalValueOptions p_options, void *p_value)
{
	OXTExternalError t_error;

	switch(p_options & 0xff)
	{
    case kOXTExternalValueOptionAsNSNumber:
    {
        OXTAutoValueRef t_value;
        
        t_error = OXTValueFromObjcValue(*(CFNumberRef*)p_value, &t_value);
        
        if (t_error != kOXTExternalErrorNone)
            return t_error;
        
        // A yes or a no is an NSNumber for the Mac, but not a number here. It is 1 or 0, as where
        // it is appended
        if (OXTValueGetTypeCode(*t_value) == kOXTValueTypeCodeBoolean)
            return var -> SetReal(*t_value == kOXTTrue ? 1 : 0);
        
        // (nil comes as empty)
        if (OXTValueGetTypeCode(*t_value) != kOXTValueTypeCodeNumber)
            return var -> SetValue(*t_value);
        
        return var -> SetReal(OXTNumberFetchAsReal((OXTNumberRef)*t_value));
    }
    case kOXTExternalValueOptionAsNSString:
    {
        OXTAutoValueRef t_value;
        
        t_error = OXTValueFromObjcValue(*(CFStringRef*)p_value, &t_value);
        
        if (t_error != kOXTExternalErrorNone)
            return t_error;
        
        return var -> SetString((OXTStringRef)*t_value);
    }
    case kOXTExternalValueOptionAsNSData:
    {
        OXTAutoValueRef t_value;
        
        t_error = OXTValueFromObjcValue(*(CFDataRef*)p_value, &t_value);
        
        if (t_error != kOXTExternalErrorNone)
            return t_error;
        
        return var -> SetString((OXTStringRef)*t_value);
    }
    case kOXTExternalValueOptionAsNSArray:
    {
        OXTAutoArrayRef t_array;
        
        t_error = OXTArrayFromObjcArray(*(CFArrayRef*)p_value, &t_array);
        
        if (t_error != kOXTExternalErrorNone)
            return t_error;
        
        return var -> SetValue(*t_array);
    }
    case kOXTExternalValueOptionAsNSDictionary:
    {
        OXTAutoArrayRef t_array;
        
        t_error = OXTArrayFromObjcDictionary(*(CFDictionaryRef*)p_value, &t_array);
        
        if (t_error != kOXTExternalErrorNone)
            return t_error;
        
        return var -> SetValue(*t_array);
    }
	default:
		return kOXTExternalErrorInvalidValueType;
	}
}

OXTExternalError OXTExternalVariableFetchSystemValue(OXTExternalVariableRef var, OXTExternalValueOptions p_options, void *p_value)
{
	OXTExternalError t_error;

	switch(p_options & 0xff)
	{
    case kOXTExternalValueOptionAsNSNumber:
    case kOXTExternalValueOptionAsCFNumber:
    {
        real64_t t_real;
        
        t_error = var -> GetReal(p_options, t_real);
        if (t_error != kOXTExternalErrorNone)
            return t_error;
        
        *(CFNumberRef*)p_value = CFNumberCreate(NULL, kCFNumberFloat64Type, &t_real);
        
        // SN-2014-11-24: [[ Bug 14057 ]] NS types are allocated in an autrelease pool
        if ((p_options & 0xff) == kOXTExternalValueOptionAsNSNumber)
            OXTCFAutorelease(*(CFNumberRef*)p_value);
        
        break;
    }
    case kOXTExternalValueOptionAsNSString:
    case kOXTExternalValueOptionAsCFString:
    {
        OXTAutoStringRef t_stringref;
        
        t_error = var -> GetString(p_options, &t_stringref);
        if (t_error != kOXTExternalErrorNone)
            return t_error;
        
        if (!OXTStringConvertToCFStringRef(*t_stringref, *(CFStringRef*)p_value))
            return kOXTExternalErrorOutOfMemory;
        
        // SN-2014-11-24: [[ Bug 14057 ]] NS types are allocated in an autrelease pool
        if ((p_options & 0xff) == kOXTExternalValueOptionAsNSString)
            OXTCFAutorelease(*(CFStringRef*)p_value);
        break;
    }
    case kOXTExternalValueOptionAsNSData:
    case kOXTExternalValueOptionAsCFData:
    {
        OXTAutoStringRef t_stringref;
        char *t_chars;
        uindex_t t_char_count;
        
        t_error = var -> GetString(p_options, &t_stringref);
        if (t_error != kOXTExternalErrorNone)
            return t_error;
        
        if (!OXTStringConvertToNative(*t_stringref, (char_t*&)t_chars, t_char_count))
            return kOXTExternalErrorOutOfMemory;
        
        *(CFDataRef*)p_value = CFDataCreateWithBytesNoCopy(NULL, (UInt8*)t_chars, t_char_count, NULL);
        
        // SN-2014-11-24: [[ Bug 14057 ]] NS types are allocated in an autrelease pool
        if ((p_options & 0xff) == kOXTExternalValueOptionAsNSData)
            OXTCFAutorelease(*(CFDataRef*)p_value);
        break;
    }
    case kOXTExternalValueOptionAsNSArray:
    case kOXTExternalValueOptionAsCFArray:
    {
        CFArrayRef t_value;
        
        t_error = kOXTExternalErrorNone;
        
        OXTValueRef t_valueref;
        t_valueref = var -> GetValueRef();
        if (OXTValueGetTypeCode(t_valueref) != kOXTValueTypeCodeArray)
            t_error = kOXTExternalErrorNotAnArray;
        
        if (t_error == kOXTExternalErrorNone)
            t_error = OXTArrayToObjcArray((OXTArrayRef)var -> GetValueRef(), t_value);
        
        if (t_error != kOXTExternalErrorNone)
            return t_error;
        
        // SN-2014-11-24: [[ Bug 14057 ]] Sets the return value.
        *(CFArrayRef*)p_value = t_value;
        
        // SN-2014-11-24: [[ Bug 14057 ]] NS types are allocated in an autrelease pool
        if ((p_options & 0xff) == kOXTExternalValueOptionAsNSArray)
            OXTCFAutorelease(*(CFArrayRef*)p_value);
        return t_error;
    }
    case kOXTExternalValueOptionAsNSDictionary:
    case kOXTExternalValueOptionAsCFDictionary:
    {
        CFDictionaryRef t_value;
        
        t_error = kOXTExternalErrorNone;
        
        OXTValueRef t_valueref;
        t_valueref = var -> GetValueRef();
        
        if (OXTValueGetTypeCode(t_valueref) != kOXTValueTypeCodeArray)
            t_error = kOXTExternalErrorNotAnArray;
        
        if (t_error == kOXTExternalErrorNone)
            t_error = OXTArrayToObjcDictionary((OXTArrayRef)var -> GetValueRef(), t_value);
        
        if (t_error != kOXTExternalErrorNone)
            return t_error;
        
        // SN-2014-11-24: [[ Bug 14057 ]] Sets the return value.
        *(CFDictionaryRef*)p_value = t_value;
        
        // SN-2014-11-24: [[ Bug 14057 ]] NS types are allocated in an autrelease pool
        if ((p_options & 0xff) == kOXTExternalValueOptionAsNSDictionary)
            OXTCFAutorelease(*(CFDictionaryRef*)p_value);
        
        return t_error;
    }
	default:
		return kOXTExternalErrorInvalidValueType;
	}

	return kOXTExternalErrorNone;
}

OXTExternalError OXTExternalVariableAppendSystemValue(OXTExternalVariableRef var, OXTExternalValueOptions p_options, void *p_value)
{
	switch(p_options & 0xff)
	{
    case kOXTExternalValueOptionAsNSNumber:
    {
        CFNumberRef t_number;
        t_number = *(CFNumberRef*)p_value;
        
        if (CFNumberIsFloatType(t_number))
        {
            real64_t t_double;
            if (!CFNumberGetValue(t_number, kCFNumberFloat64Type, &t_double))
                return kOXTExternalErrorNotANumber;
            else
                return var -> AppendReal(p_options, t_double);
        }
        else
        {
            int32_t t_integer;
            if (!CFNumberGetValue(t_number, kCFNumberIntType, &t_integer))
                return kOXTExternalErrorNotANumber;
            else
                return var -> AppendInteger(p_options, t_integer);
        }
    }
    case kOXTExternalValueOptionAsNSString:
    {
        OXTAutoStringRef t_string;
        
        if (!OXTStringCreateWithCFStringRef(*(CFStringRef*)p_value, &t_string))
            return kOXTExternalErrorNotAString;
        
        return var -> AppendString(p_options, *t_string);
    }
    case kOXTExternalValueOptionAsNSData:
    {
        OXTAutoStringRef t_string;
        CFDataRef t_data;
        t_data = *(CFDataRef*)p_value;
        
        if (!OXTStringCreateWithBytes(CFDataGetBytePtr(t_data), CFDataGetLength(t_data), kOXTStringEncodingNative, false, &t_string))
            return kOXTExternalErrorOutOfMemory;
        
        return var -> AppendString(p_options, *t_string);
    }
    // SN-2014-07-01: [[ ExternalsApiV6 ]] CFArray and CFDictionary can't be appended.
    case kOXTExternalValueOptionAsNSArray:
    case kOXTExternalValueOptionAsNSDictionary:
	default:
		return kOXTExternalErrorInvalidValueType;
	}
}
