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

#include <stdlib.h>

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTOutOfMemoryErrorTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTGenericErrorTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTUnboundTypeErrorTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTUnimplementedErrorTypeInfo;

static OXTErrorRef s_last_error = nil;

static OXTErrorRef s_out_of_memory_error = nil;

////////////////////////////////////////////////////////////////////////////////

static bool OXTErrorFormatMessage(OXTStringRef p_format, OXTArrayRef p_info, OXTStringRef& r_message)
{
    OXTAutoStringRef t_message;
    if (!OXTStringCreateMutable(0, &t_message))
        return false;
    
    uindex_t t_limit;
    t_limit = OXTStringGetLength(p_format);
    
    uindex_t t_index;
    t_index = 0;
    while(t_index < t_limit)
    {
        unichar_t t_char;
        t_char = OXTStringGetCharAtIndex(p_format, t_index);
        
        // If the sequence is '%{' and there is at least one more char after
        // the '%{' then assume it is a key index.
        if (t_char == '%' &&
            t_index + 2 < t_limit &&
            OXTStringGetCharAtIndex(p_format, t_index + 1) == '{')
        {
            OXTAutoStringRef t_key_string;
            if (!OXTStringCreateMutable(0, &t_key_string))
                return false;
            
            t_index += 2;
            while(t_index < t_limit)
            {
                t_char = OXTStringGetCharAtIndex(p_format, t_index);
                if (t_char == '}')
                    break;
                
                if (!OXTStringAppendChar(*t_key_string, t_char))
                    return false;
                
                t_index += 1;
            }
            
            // If it is a well-formed %{...} sequence then process it as a key
            // of the info array. Otherwise just append the accumulated string.
            if (t_char == '}')
            {
                OXTNewAutoNameRef t_key;
                if (!OXTNameCreate(*t_key_string, &t_key))
                    return false;
                
                OXTValueRef t_value;
                if (p_info != nil &&
                    OXTArrayFetchValue(p_info, false, *t_key, t_value))
                {
                    OXTAutoStringRef t_formatted_value;
                    if (!OXTStringFormat(&t_formatted_value, "%@", t_value))
                        return false;
                    
                    if (!OXTStringAppend(*t_message, *t_formatted_value))
                        return false;
                }
            }
            else
            {
                if (!OXTStringAppend(*t_message, *t_key_string))
                    return false;
            }
        }
        else if (t_char == '%' &&
                 t_index + 1 < t_limit &&
                 OXTStringGetCharAtIndex(p_format, t_index + 1) == '%')
        {
            if (!OXTStringAppendChar(*t_message, '%'))
                return false;
            
            t_index += 1;
        }
        else
        {
            if (!OXTStringAppendChar(*t_message, t_char))
                return false;
        }
        
        t_index += 1;
    }
    
    r_message = OXTValueRetain(*t_message);
    
    return true;
}

OXT_DLLEXPORT_DEF bool
OXTErrorCreateWithMessage (OXTTypeInfoRef p_typeinfo,
                          OXTStringRef p_message,
                          OXTArrayRef p_info,
                          OXTErrorRef & r_error)
{
	__OXTAssertIsErrorTypeInfo(p_typeinfo);
	__OXTAssertIsString(p_message);
	if (nil != p_info)
		__OXTAssertIsArray(p_info);

    __OXTError *self;
    if (!__OXTValueCreate(kOXTValueTypeCodeError, self))
        return false;
    
    if (!OXTErrorFormatMessage(p_message, p_info, self -> message))
    {
        OXTValueRelease(self);
        return false;
    }
        
    self -> typeinfo = OXTValueRetain(p_typeinfo);
    if (p_info != nil)
        self -> info = OXTValueRetain(p_info);
    
    self -> backtrace = nil;
    
    r_error = self;
    
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTErrorCreateWithMessageV(OXTErrorRef& r_error,
							   OXTTypeInfoRef p_error_type,
							   OXTStringRef p_message,
							   va_list p_args)
{
	__OXTAssertIsErrorTypeInfo(p_error_type);
	__OXTAssertIsString(p_message);
	OXTAutoArrayRef t_info;
	if (!OXTArrayCreateMutable(&t_info))
		return false;
	
	for(;;)
	{
		const char *t_key;
		t_key = va_arg(p_args, const char *);
		if (t_key == nil)
			break;
		
		OXTValueRef t_value;
		t_value = va_arg(p_args, OXTValueRef);
		
		// If a value is nil, then it means don't include it.
		if (t_value == nil)
			continue;
		
		OXTNewAutoNameRef t_name;
		if (!OXTNameCreateWithNativeChars((const char_t *)t_key,
										 (uindex_t)strlen(t_key),
										 &t_name))
			return false;
		
		if (!OXTArrayStoreValue(*t_info,
							   true,
							   *t_name,
							   t_value))
		{
			return false;
		}
	}
	
	if (!OXTErrorCreateWithMessage(p_error_type,
								  p_message,
								  *t_info,
								  r_error))
	{
		return false;
	}
	
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTErrorCreateWithMessageS(OXTErrorRef& r_error,
							   OXTTypeInfoRef p_error_type,
							   OXTStringRef p_message,
							   ...)
{
	va_list t_args;
	va_start(t_args, p_message);
	
	bool t_result;
	t_result = OXTErrorCreateWithMessageV(r_error,
										 p_error_type,
										 p_message,
										 t_args);
	
	va_end(t_args);
	
	return t_result;
	
}

OXT_DLLEXPORT_DEF
bool OXTErrorCreate(OXTTypeInfoRef p_typeinfo, OXTArrayRef p_info, OXTErrorRef& r_error)
{
	return OXTErrorCreateWithMessage (p_typeinfo,
	                                 OXTErrorTypeInfoGetMessage (p_typeinfo),
	                                 p_info,
	                                 r_error);
}

OXT_DLLEXPORT_DEF
bool OXTErrorCreateV(OXTErrorRef& r_error,
					OXTTypeInfoRef p_typeinfo,
					va_list p_args)
{
	return OXTErrorCreateWithMessageV(r_error,
									 p_typeinfo,
									 OXTErrorTypeInfoGetMessage (p_typeinfo),
									 p_args);
}

OXT_DLLEXPORT_DEF
bool OXTErrorCreateS(OXTErrorRef& r_error,
					OXTTypeInfoRef p_typeinfo,
					...)
{
	va_list t_args;
	va_start(t_args, p_typeinfo);
	
	bool t_result;
	t_result = OXTErrorCreateV(r_error,
							  p_typeinfo,
							  t_args);
	
	va_end(t_args);
	
	return t_result;
}

OXT_DLLEXPORT_DEF
bool OXTErrorUnwind(OXTErrorRef p_error, OXTValueRef p_target, uindex_t p_row, uindex_t p_column)
{
	__OXTAssertIsError(p_error);
    OXTErrorFrame *t_frame;
    if (!OXTMemoryNew(t_frame))
        return false;
    
    t_frame -> caller = nil;
    t_frame -> target = OXTValueRetain(p_target);
    t_frame -> row = p_row;
    t_frame -> column = p_column;
    
    if (p_error -> backtrace == nil)
        p_error -> backtrace = t_frame;
    else
    {
        OXTErrorFrame *t_other_frame;
        for(t_other_frame = p_error -> backtrace; t_other_frame -> caller != nil; t_other_frame = t_other_frame -> caller)
            ;
        t_other_frame -> caller = t_frame;
    }
    
    return true;
}

OXT_DLLEXPORT_DEF
OXTNameRef OXTErrorGetDomain(OXTErrorRef self)
{
	__OXTAssertIsError(self);
    return OXTErrorTypeInfoGetDomain(self -> typeinfo);
}

OXT_DLLEXPORT_DEF
OXTArrayRef OXTErrorGetInfo(OXTErrorRef self)
{
	__OXTAssertIsError(self);
    return self -> info;
}

OXT_DLLEXPORT_DEF
OXTStringRef OXTErrorGetMessage(OXTErrorRef self)
{
	__OXTAssertIsError(self);
    return self -> message;
}

OXT_DLLEXPORT_DEF
uindex_t OXTErrorGetDepth(OXTErrorRef self)
{
	__OXTAssertIsError(self);

    if (self -> backtrace == nil)
        return 0;
    
    uindex_t t_depth;
    t_depth = 0;
    for(OXTErrorFrame *t_frame = self -> backtrace; t_frame != nil; t_frame = t_frame -> caller)
        t_depth += 1;
    
    return t_depth;
}

////////////////////////////////////////////////////////////////////////////////

static OXTErrorFrame *__OXTErrorGetFrameAtLevel(OXTErrorRef self, uindex_t p_level)
{
    OXTErrorFrame *t_frame;
    for(t_frame = self -> backtrace; t_frame != nil && p_level != 0; t_frame = t_frame -> caller)
        p_level -= 1;
    
    if (p_level != 0)
        return nil;
    
    return t_frame;
}

OXT_DLLEXPORT_DEF
OXTValueRef OXTErrorGetTargetAtLevel(OXTErrorRef self, uindex_t p_level)
{
	__OXTAssertIsError(self);

    OXTErrorFrame *t_frame;
    t_frame = __OXTErrorGetFrameAtLevel(self, p_level);
    if (t_frame == nil)
        return nil;
    
    return t_frame -> target;
}

OXT_DLLEXPORT_DEF
uindex_t OXTErrorGetRowAtLevel(OXTErrorRef self, uindex_t p_level)
{
	__OXTAssertIsError(self);

    OXTErrorFrame *t_frame;
    t_frame = __OXTErrorGetFrameAtLevel(self, p_level);
    if (t_frame == nil)
        return 0;
    
    return t_frame -> row;
}

OXT_DLLEXPORT_DEF
uindex_t OXTErrorGetColumnAtLevel(OXTErrorRef self, uindex_t p_level)
{
	__OXTAssertIsError(self);

    OXTErrorFrame *t_frame;
    t_frame = __OXTErrorGetFrameAtLevel(self, p_level);
    if (t_frame == nil)
        return 0;
    
    return t_frame -> column;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTErrorThrow(OXTErrorRef p_error)
{
	__OXTAssertIsError(p_error);

    // OXT-Beyond: the new one first, as it can be the last one again
    OXTValueRetain(p_error);
    if (s_last_error != nil)
        OXTValueRelease(s_last_error);
    
    s_last_error = p_error;
	
    return false;
}

OXT_DLLEXPORT_DEF
bool OXTErrorCatch(OXTErrorRef& r_error)
{
    if (s_last_error == nil)
        return false;
    
    r_error = s_last_error;
    s_last_error = nil;
    
    return true;
}

OXT_DLLEXPORT_DEF
void OXTErrorReset(void)
{
    OXTAutoErrorRef t_error;
    OXTErrorCatch(&t_error);
}

OXT_DLLEXPORT_DEF
OXTErrorRef OXTErrorPeek(void)
{
    return s_last_error;
}

OXT_DLLEXPORT_DEF
bool OXTErrorIsPending(void)
{
    return s_last_error != nil;
}

OXT_DLLEXPORT_DEF
bool OXTErrorIsOutOfMemoryPending(void)
{
    return s_last_error != nil && s_last_error == s_out_of_memory_error;
}

////////////////////////////////////////////////////////////////////////////////

static bool
OXTErrorCreateAndThrowWithMessageV (OXTTypeInfoRef p_error_type,
                                   OXTStringRef p_message,
                                   va_list p_args)
{
	
	OXTAutoErrorRef t_error;
	if (!OXTErrorCreateWithMessageV(&t_error,
								   p_error_type,
								   p_message,
								   p_args))
	{
		return false;
	}
	
    return OXTErrorThrow(*t_error);
}

OXT_DLLEXPORT_DEF bool
OXTErrorCreateAndThrowWithMessage (OXTTypeInfoRef p_error_type,
                                  OXTStringRef p_message,
                                  ...)
{
	va_list t_args;
	va_start (t_args, p_message);

	bool t_result;
	t_result = OXTErrorCreateAndThrowWithMessageV (p_error_type,
	                                              p_message,
	                                              t_args);

	va_end (t_args);
	return t_result;
}

OXT_DLLEXPORT_DEF bool
OXTErrorCreateAndThrow (OXTTypeInfoRef p_error_type, ...)
{
	va_list t_args;
	va_start (t_args, p_error_type);

	bool t_result;
	t_result = OXTErrorCreateAndThrowWithMessageV (p_error_type,
	                                              OXTErrorTypeInfoGetMessage (p_error_type),
	                                              t_args);

	va_end (t_args);
	return t_result;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTErrorThrowOutOfMemory(void)
{
    if (s_out_of_memory_error == nil)
    {
	    /* This function may be being called from within
	     * OXTMemoryNew().  If there is no error structure already
	     * allocated, calling OXTErrorCreate() to obtain one will call
	     * OXTMemoryNew()... which will re-enter this function,
	     * probably recursively until the stack overflows. */
	    OXTMemoryNoneLeft();
    }
    
    __OXTMemoryHasFailed = true;
    return OXTErrorThrow(s_out_of_memory_error);
}

OXT_DLLEXPORT_DEF
bool OXTErrorThrowUnboundType(OXTTypeInfoRef p_type)
{
	__OXTAssertIsTypeInfo(p_type);
    return OXTErrorCreateAndThrow(kOXTUnboundTypeErrorTypeInfo, "type", OXTNamedTypeInfoGetName(p_type), nil);
}

OXT_DLLEXPORT_DEF
bool OXTErrorThrowUnimplemented(OXTStringRef p_reason)
{
	__OXTAssertIsString(p_reason);
    return OXTErrorCreateAndThrow(kOXTUnimplementedErrorTypeInfo, "reason", p_reason, nil);
}

OXT_DLLEXPORT_DEF
bool OXTErrorThrowGeneric(OXTStringRef p_reason)
{
	__OXTAssertIsString(p_reason);
    return OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", p_reason, nil);
}

OXT_DLLEXPORT_DEF
bool OXTErrorThrowGenericWithMessage(OXTStringRef p_message, ...)
{
    va_list t_args;
    va_start(t_args, p_message);
    
    bool t_success;
    t_success = OXTErrorCreateAndThrowWithMessageV(kOXTGenericErrorTypeInfo, p_message, t_args);
    
    va_end(t_args);
    
    return t_success;
}

////////////////////////////////////////////////////////////////////////////////

void __OXTErrorDestroy(__OXTError *self)
{
    OXTValueRelease(self -> typeinfo);
    OXTValueRelease(self -> message);
    OXTValueRelease(self -> info);
    while(self -> backtrace != nil)
    {
        OXTErrorFrame *t_frame;
        t_frame = self -> backtrace;
        self -> backtrace = self -> backtrace -> caller;
        
        OXTValueRelease(t_frame -> target);
        OXTMemoryDelete(t_frame);
    }
}

hash_t __OXTErrorHash(__OXTError *self)
{
    return 0;
}

bool __OXTErrorIsEqualTo(__OXTError *self, __OXTError *other_error)
{
    return OXTValueIsEqualTo(self -> typeinfo, other_error -> typeinfo);
}

bool __OXTErrorCopyDescription(__OXTError *self, OXTStringRef& r_string)
{
	return OXTStringCopy (OXTErrorGetMessage (self), r_string);
}

bool __OXTErrorInitialize(void)
{
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("livecode.lang.OutOfMemoryError"), OXTNAME("runtime"), OXTSTR("out of memory"), kOXTOutOfMemoryErrorTypeInfo))
        return false;
	
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("livecode.lang.GenericError"), OXTNAME("runtime"), OXTSTR("%{reason}"), kOXTGenericErrorTypeInfo))
        return false;
	
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("livecode.lang.UnboundTypeError"), OXTNAME("runtime"), OXTSTR("attempt to use unbound named type %{type}"), kOXTUnboundTypeErrorTypeInfo))
        return false;
    
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("livecode.lang.UnimplementedError"), OXTNAME("runtime"), OXTSTR("%{reason}"), kOXTUnimplementedErrorTypeInfo))
        return false;
    
    if (!OXTErrorCreate(kOXTOutOfMemoryErrorTypeInfo, nil, s_out_of_memory_error))
        return false;
    
    return true;
}

void __OXTErrorFinalize(void)
{
    OXTValueRelease(s_last_error);
    // OXT-Beyond: forgotten, so that after OXTInitialize again no error is
    // pending (OXTErrorIsPending) and the next OXTErrorThrow does not
    // release it a second time
    s_last_error = nil;
    OXTValueRelease(s_out_of_memory_error);
    s_out_of_memory_error = nil;
    OXTValueRelease(kOXTOutOfMemoryErrorTypeInfo);
    OXTValueRelease(kOXTGenericErrorTypeInfo);
    OXTValueRelease(kOXTUnboundTypeErrorTypeInfo);
    OXTValueRelease(kOXTUnimplementedErrorTypeInfo);
}

////////////////////////////////////////////////////////////////////////////////
