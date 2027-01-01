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

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#endif

#include "LiveCode.h"

////////////////////////////////////////////////////////////////////////////////

#undef __WINDOWS__
#undef __LINUX__
#undef __MAC__
#undef __IOS__
#undef __ANDROID__

#if defined(_MSC_VER) && !defined(WINCE)
#define __WINDOWS__ 1
#elif defined(__GNUC__) && defined(__APPLE__) && defined(TARGET_OS_MAC) && !defined(TARGET_OS_IPHONE)
#define __MAC__ 1
#elif defined(__GNUC__) && !defined(__APPLE__) && !defined(ANDROID)
#define __LINUX__ 1
#elif defined(__GNUC__) && defined(__APPLE__) && defined(TARGET_OS_MAC) && defined(TARGET_OS_IPHONE)
#define __IOS__ 1
#elif defined(ANDROID)
#define __ANDROID__ 1
#endif

////////////////////////////////////////////////////////////////////////////////

#ifdef __WINDOWS__
#include <windows.h>
#define strcasecmp _stricmp
#else
#include <pthread.h>
#endif

////////////////////////////////////////////////////////////////////////////////

#ifndef nil
#define nil NULL
#endif

#define BEGIN_EXTERN_C extern "C" {
#define END_EXTERN_C }

////////////////////////////////////////////////////////////////////////////////

typedef struct __OXTVariable *OXTVariableRef;
typedef struct __OXTVariableIterator *OXTVariableIteratorRef;
typedef struct __OXTObject *OXTObjectRef;

typedef enum OXTError
{
	kOXTErrorNone = 0,
	kOXTErrorOutOfMemory = 1,
	kOXTErrorNotImplemented = 2,
	kOXTErrorNoVariable = 3,
	kOXTErrorNoValue = 4,
	kOXTErrorNoIterator = 5,
	kOXTErrorNoBuffer = 6,
	kOXTErrorNotAnExternalTemporary = 7,
	kOXTErrorInvalidValueType = 8,
	kOXTErrorNotABoolean = 9,
	kOXTErrorNotANumber = 10,
	kOXTErrorNotAnInteger = 11,
	kOXTErrorNotAString = 12,
	kOXTErrorNotACString = 13,
	kOXTErrorNotAnArray = 14,
	kOXTErrorDstNotAString = 15,
	kOXTErrorNumericOverflow = 16,
	kOXTErrorInvalidCovertOctalsOption = 17,
	kOXTErrorInvalidCaseSensitiveOption = 18,
	kOXTErrorInvalidVariableQuery = 19,
	kOXTErrorInvalidContextQuery = 20,
	kOXTErrorVariableNoLongerExists = 21,
	kOXTErrorVariableInvalidEdit = 22,
	kOXTErrorNoObject = 23,
	kOXTErrorNoObjectId = 24,
	kOXTErrorNoObjectMessage = 25,
	kOXTErrorNoObjectArguments = 26,
	kOXTErrorMalformedObjectChunk = 27,
	kOXTErrorCouldNotResolveObject = 28,
	kOXTErrorObjectDoesNotExist = 29,
	kOXTErrorNoDefaultStack = 30,
	kOXTErrorAborted = 31,
	kOXTErrorFailed = 32,
	kOXTErrorExited = 33,
	kOXTErrorNoObjectProperty = 34,
	kOXTErrorNoObjectPropertyValue = 35,
	kOXTErrorInvalidInterfaceQuery = 36,
    kOXTErrorNotSupported = 37,
    kOXTErrorUnlicensed = 42,
} OXTError;

typedef uint32_t OXTValueOptions;
enum
{
	kOXTOptionAsVariable = 0,
	kOXTOptionAsBoolean = 1,
	kOXTOptionAsInteger = 2,
	kOXTOptionAsCardinal = 3,
	kOXTOptionAsReal = 4,
	kOXTOptionAsString = 5,
	kOXTOptionAsCString = 6,
    
    // SN-2014-07-01: [[ ExternalsApiV6 ]] New encoding for the strings
    // and addition of the possibility to handle Obj-C parameter
    kOXTOptionAsUTF8String = 7,
    kOXTOptionAsUTF8CString = 8,
    kOXTOptionAsUTF16String = 9,
    kOXTOptionAsUTF16CString = 10,
    
    // SN-2014-07-16: [[ ExternalsApiV6 ]] Update the numbering of the enum
    //  to match the enum in externalv1.cpp
    // SN-2015-01-19: [[ Bug 14057 ]] Do not modify the enum in Support.mm,
    //  to avoid breaking backward-compatibility.
	kOXTOptionAsObjcNumber = 17,
    kOXTOptionAsObjcString = 18,
    kOXTOptionAsObjcData = 19,
    kOXTOptionAsObjcArray = 20,
    kOXTOptionAsObjcDictionary = 21,
    
    // SN-2015-02-13: [[ Bug 14057 ]] Added forgotten C-char type
    kOXTOptionAsCChar = 22,
    
    // SN-2015-02-13:[[ Bug 14057 ]] Added CF-types (non-releasing)
    kOXTOptionAsCFNumber = 23,
    kOXTOptionAsCFString = 24,
    kOXTOptionAsCFData = 25,
    kOXTOptionAsCFArray = 26,
    kOXTOptionAsCFDictionary = 27,
    
    kOXTOptionAsNothing = 28,
    
	kOXTOptionNumberFormatDefault = 0 << 26,
	kOXTOptionNumberFormatDecimal = 1 << 26,
	kOXTOptionNumberFormatScientific = 2 << 26,
	kOXTOptionNumberFormatGeneral = 3 << 26,
	kOXTOptionConvertOctalsDefault = 0 << 28,
	kOXTOptionConvertOctalsTrue = 1 << 28,
	kOXTOptionConvertOctalsFalse = 2 << 28,
	kOXTOptionCaseSensitiveDefault = 0 << 30,
	kOXTOptionCaseSensitiveTrue = 1 << 30,
	kOXTOptionCaseSensitiveFalse = 2 << 30
};

typedef enum OXTDispatchType
{
	kOXTDispatchTypeCommand = 0,
	kOXTDispatchTypeFunction = 1
} OXTDispatchType;

typedef enum OXTDispatchStatus
{
	kOXTDispatchStatusHandled = 0,
	kOXTDispatchStatusNotHandled = 1,
	kOXTDispatchStatusPassed = 2,
	kOXTDispatchStatusError = 3,
	kOXTDispatchStatusExit = 4,
	kOXTDispatchStatusAbort = 5,
} OXTDispatchStatus;

enum
{
	kOXTRunOnMainThreadSend = 0 << 0,
	kOXTRunOnMainThreadPost = 1 << 0,
	kOXTRunOnMainThreadOptional = 0 << 1,
	kOXTRunOnMainThreadRequired = 1 << 1,
	kOXTRunOnMainThreadSafe = 0 << 2,
	kOXTRunOnMainThreadUnsafe = 1 << 2,
	kOXTRunOnMainThreadImmediate = 0 << 3,
	kOXTRunOnMainThreadDeferred = 1 << 3,
	kOXTRunOnMainThreadJumpToUI = 1 << 4,
	kOXTRunOnMainThreadJumpToEngine = 2 << 4,
};

typedef struct OXTExternalHandler
{
	uint32_t type;
	const char *name;
	bool (*function)(OXTVariableRef *, uint32_t, OXTVariableRef);
} OXTExternalHandler;

typedef enum OXTExternalContextVar
{
	kOXTExternalContextVarMe = 1,
	kOXTExternalContextVarTarget = 2,
	kOXTExternalContextVarResult = 3,
	kOXTExternalContextVarIt = 4,
	kOXTExternalContextVarCaseSensitive = 5,
	kOXTExternalContextVarConvertOctals = 6,
	kOXTExternalContextVarNumberFormat = 7,
	kOXTExternalContextVarItemDelimiter = 8,
	kOXTExternalContextVarLineDelimiter = 9,
	kOXTExternalContextVarColumnDelimiter = 10,
	kOXTExternalContextVarRowDelimiter = 11,
	kOXTExternalContextVarDefaultStack = 12,
	kOXTExternalContextVarDefaultCard = 13,
	kOXTExternalContextVarWholeMatches = 14,
    
    // SN-2015-01-19: [[ Bug 14057 ]] Add the enum for the
    // unicode delimiters.
    kOXTExternalContextVarUnicodeItemDelimiter = 15,
    kOXTExternalContextVarUnicodeLineDelimiter = 16,
    kOXTExternalContextVarUnicodeColumnDelimiter = 17,
    kOXTExternalContextVarUnicodeRowDelimiter = 18,
	
	kOXTExternalContextVarHasLicenseCheck = 19,
} OXTExternalContextVar;

typedef enum OXTExternalVariableQuery
{
	kOXTExternalVariableQueryIsTemporary = 1,
	kOXTExternalVariableQueryIsTransient = 2,
	kOXTExternalVariableQueryFormat = 3,
	kOXTExternalVariableQueryRetention = 4,
	kOXTExternalVariableQueryIsAnArray = 5,
	kOXTExternalVariableQueryIsASequence = 6,
	kOXTExternalVariableQueryIsEmpty = 7,
} OXTExternalVariableQuery;

typedef enum OXTExternalInterfaceQuery
{
	kOXTExternalInterfaceQueryView = 1,
	kOXTExternalInterfaceQueryViewScale = 2,
	kOXTExternalInterfaceQueryViewController = 3,
	kOXTExternalInterfaceQueryActivity = 4,
	kOXTExternalInterfaceQueryContainer = 5,
	kOXTExternalInterfaceQueryScriptJavaEnv = 6,
	kOXTExternalInterfaceQuerySystemJavaEnv = 7,
	kOXTExternalInterfaceQueryEngine = 8,
} OXTExternalInterfaceQuery;

enum
{
	kOXTExternalObjectUpdateOptionRect = 1 << 0,
};

typedef struct OXTExternalInterface
{
	uint32_t version;
	OXTError (*engine_run_on_main_thread)(void *callback, void *callback_state, uint32_t options);
    // SN-2015-01-26: [[ Bug 14057 ]] Former context query set as legacy function
	OXTError (*context_query_legacy)(OXTExternalContextVar op, void *result);
	OXTError (*variable_create)(OXTVariableRef* var);
	OXTError (*variable_retain)(OXTVariableRef var);
	OXTError (*variable_release)(OXTVariableRef var);
	OXTError (*variable_query)(OXTVariableRef var, OXTExternalVariableQuery query, void *result);
	OXTError (*variable_clear)(OXTVariableRef var);
	OXTError (*variable_exchange)(OXTVariableRef var_a, OXTVariableRef var_b);
	OXTError (*variable_store)(OXTVariableRef var, OXTValueOptions options, void *value);
	OXTError (*variable_fetch)(OXTVariableRef var, OXTValueOptions options, void *value);
	OXTError (*variable_append)(OXTVariableRef var, OXTValueOptions options, void *value);
	OXTError (*variable_prepend)(OXTVariableRef var, OXTValueOptions options, void *value);
	OXTError (*variable_edit)(OXTVariableRef var, OXTValueOptions options, uint32_t reserve_length, void **r_buffer, uint32_t *r_current_length);
	OXTError (*variable_count_keys)(OXTVariableRef var, uint32_t* r_count);
	OXTError (*variable_iterate_keys)(OXTVariableRef var, OXTVariableIteratorRef *iterator, OXTValueOptions options, void *key, OXTVariableRef *r_value);
	OXTError (*variable_remove_key)(OXTVariableRef var, OXTValueOptions options, void *key);
	OXTError (*variable_lookup_key)(OXTVariableRef var, OXTValueOptions options, void *key, bool p_ensure, OXTVariableRef *r_var);
	OXTError (*object_resolve)(const char *chunk, OXTObjectRef* r_object);
	OXTError (*object_exists)(OXTObjectRef object, bool *r_exists);
	OXTError (*object_retain)(OXTObjectRef object);
	OXTError (*object_release)(OXTObjectRef object);
	OXTError (*object_dispatch)(OXTObjectRef object, OXTDispatchType type, const char *message, OXTVariableRef *argv, uint32_t argc, OXTDispatchStatus *r_status);
	OXTError (*wait_run)(void *unused, unsigned int options);
	OXTError (*wait_break)(void *unused, unsigned int options);
	OXTError (*object_get)(OXTObjectRef object, unsigned int options, const char *name, const char *key, OXTVariableRef value);
	OXTError (*object_set)(OXTObjectRef object, unsigned int options, const char *name, const char *key, OXTVariableRef value);
	OXTError (*interface_query)(OXTExternalInterfaceQuery query, void *result);
	OXTError (*object_update)(OXTObjectRef object, unsigned int options, void *region);
	
	// MW-2013-06-14: [[ ExternalsApiV5 ]] New context methods for script execution.
	OXTError (*context_evaluate)(const char *p_expression, unsigned int options, OXTVariableRef *binds, unsigned int bind_count, OXTVariableRef result);
	OXTError (*context_execute)(const char *p_expression, unsigned int options, OXTVariableRef *binds, unsigned int bind_count);
    
    // SN-2015-01-26: [[ Bug 14057 ]] Added new function in the API v6, to allow the users to choose their return type (for the delimiters)
    OXTError (*context_query)(OXTExternalContextVar op, OXTValueOptions p_options, void *result);
    
    // MW-2016-02-17: [[ LicenseCheck ]] Method to check the engine's license
    OXTError (*license_check_edition)(unsigned int options, unsigned int min_edition);
} OXTExternalInterface;

typedef struct OXTExternalInfo
{
	uint32_t version;
	uint32_t flags;
	const char *name;
	OXTExternalHandler *handlers;
} OXTExternalInfo;

typedef struct OXTExternalLibraryExport
{
	const char *name;
	void *address;
} OXTExternalLibraryExport;

typedef struct OXTExternalLibraryInfo
{
	const char **name;
	struct OXTExternalLibraryExport *exports;
} OXTExternalLibraryInfo;

static OXTExternalInterface *s_interface = 0;

////////////////////////////////////////////////////////////////////////////////

static OXTError OXTVariableCreate(OXTVariableRef *r_var)
{
	return s_interface -> variable_create(r_var);
}

static OXTError OXTVariableRetain(OXTVariableRef var)
{
	return s_interface -> variable_retain(var);
}

static OXTError OXTVariableRelease(OXTVariableRef var)
{
	return s_interface -> variable_release(var);
}

static OXTError OXTVariableClear(OXTVariableRef var)
{
	return s_interface -> variable_clear(var);
}

static OXTError OXTVariableIsTransient(OXTVariableRef var, bool *r_transient)
{
	return s_interface -> variable_query(var, kOXTExternalVariableQueryIsTransient, r_transient);
}

static OXTError OXTVariableIsEmpty(OXTVariableRef var, bool *r_empty)
{
	return s_interface -> variable_query(var, kOXTExternalVariableQueryIsEmpty, r_empty);
}

static OXTError OXTVariableIsAnArray(OXTVariableRef var, bool *r_array)
{
	return s_interface -> variable_query(var, kOXTExternalVariableQueryIsAnArray, r_array);
}

static OXTError OXTVariableIsASequence(OXTVariableRef var, bool *r_sequence)
{
	return s_interface -> variable_query(var, kOXTExternalVariableQueryIsASequence, r_sequence);
}

static OXTError OXTVariableStore(OXTVariableRef var, OXTValueOptions options, void *value)
{
	return s_interface -> variable_store(var, options, value);
}

////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////

BEGIN_EXTERN_C

// MW-2013-06-14: [[ ExternalsApiV5 ]] New methods to convert to/from an internal
//   variable.
static LCError LCValueFetch(OXTVariableRef var, unsigned int options, void *r_value);
static LCError LCValueStore(OXTVariableRef var, unsigned int options, void *r_value);


// SN-2014-07-01: [[ ExternalsApiV6 ]] Keep the pre-7.0 way to build arrays in case
//  the engine is pre-7.0
#ifdef __OBJC__

// MW-2013-06-14: [[ ExternalsApiV5 ]] New methods to convert to/from objc-arrays
//   and dictionaries.
static LCError LCValueArrayToObjcArray(OXTVariableRef src, NSArray*& r_dst);
static LCError LCValueArrayFromObjcArray(OXTVariableRef src, NSArray* r_dst);
static LCError LCValueArrayToObjcDictionary(OXTVariableRef src, NSDictionary*& r_dst);
static LCError LCValueArrayFromObjcDictionary(OXTVariableRef src, NSDictionary* r_dst);

// Convert a LiveCode value into an element of an Objc Array/Dictionary. This
// converts all non-array values to strings, arrays which are sequences to
// NSArray, and arrays which are maps to NSDictionary.
static LCError LCValueArrayValueToObjcValue(OXTVariableRef var, id& r_dst)
{
	OXTError t_error;
	t_error = kOXTErrorNone;
	
	if (t_error == kOXTErrorNone)
	{
		bool t_is_empty;
		t_error = OXTVariableIsEmpty(var, &t_is_empty);
		if (t_error == kOXTErrorNone && t_is_empty)
		{
			r_dst = @"";
			return kLCErrorNone;
		}
	}
	
	if (t_error == kOXTErrorNone)
	{
		bool t_is_array;
		t_error = OXTVariableIsAnArray(var, &t_is_array);
		if (t_error == kOXTErrorNone && !t_is_array)
			return LCValueFetch(var, kLCValueOptionAsObjcString, &r_dst);
	}
	
	if (t_error == kOXTErrorNone)
	{
		bool t_is_sequence;
		t_error = OXTVariableIsASequence(var, &t_is_sequence);
		if (t_error == kOXTErrorNone && t_is_sequence)
			return LCValueArrayToObjcArray(var, (NSArray*&)r_dst);
	}
	
	if (t_error == kOXTErrorNone)
		return LCValueArrayToObjcDictionary(var, (NSDictionary*&)r_dst);
	
	return (LCError)t_error;
}

static LCError LCValueArrayValueFromObjcValue(OXTVariableRef var, id src)
{
	if ([src isKindOfClass: [NSNull class]])
		return (LCError)OXTVariableClear(var);
	
	if ((CFBooleanRef)src == kCFBooleanTrue || (CFBooleanRef)src == kCFBooleanFalse)
	{
		bool t_bool;
		t_bool = (CFBooleanRef)src == kCFBooleanTrue;
		return LCValueStore(var, kLCValueOptionAsBoolean, &t_bool);
	}
		
	if ([src isKindOfClass: [NSNumber class]])
		return LCValueStore(var, kLCValueOptionAsObjcNumber, &src);
		
	if ([src isKindOfClass: [NSString class]])
		return LCValueStore(var, kLCValueOptionAsObjcString, &src);
		
	if ([src isKindOfClass: [NSData class]])
		return LCValueStore(var, kLCValueOptionAsObjcData, &src);
    
	if ([src isKindOfClass: [NSArray class]])
		return LCValueArrayFromObjcArray(var, (NSArray *)src);
	
	if ([src isKindOfClass: [NSDictionary class]])
		return LCValueArrayFromObjcDictionary(var, (NSDictionary *)src);
	
	NSString *t_as_string;
	t_as_string = [src description];
	return LCValueStore(var, kLCValueOptionAsObjcString, &t_as_string);
}

// Convert a LiveCode array into an NSArray. The returned NSArray is alloc'd.
static LCError LCValueArrayToObjcArray(OXTVariableRef src, NSArray*& r_dst)
{
	LCError t_error;
	t_error = kLCErrorNone;
	
	if (t_error == kLCErrorNone)
	{
		bool t_is_sequence;
		t_error = (LCError)OXTVariableIsASequence(src, &t_is_sequence);
		if (t_error == kLCErrorNone && !t_is_sequence)
			t_error = kLCErrorNotASequence;
	}
	
	uint32_t t_count;
	t_count = 0;
	if (t_error == kLCErrorNone)
		t_error = (LCError)s_interface -> variable_count_keys(src, &t_count);
	
	id *t_objects;
	t_objects = nil;
	if (t_error == kLCErrorNone)
	{
		t_objects = (id *)calloc(sizeof(id), t_count);
		if (t_objects == nil)
			t_error = kLCErrorOutOfMemory;
	}
	
	OXTVariableIteratorRef t_iterator;
	t_iterator = nil;
	for(uint32_t i = 0; i < t_count && t_error == kLCErrorNone; i++)
	{
		// Fetch the key and value.
		const char *t_key;
		OXTVariableRef t_value;
		if (t_error == kLCErrorNone)
			t_error = (LCError)s_interface -> variable_iterate_keys(src, &t_iterator, kOXTOptionAsCString, &t_key, &t_value);
		
		// Now convert the value - remembering that LC sequences are 1 based, and
		// Objc arrays are 0 based. Note that we don't have to validate the key as
		// its guaranteed to be of the correct form as we checked the array was a
		// sequence.
		if (t_error == kLCErrorNone)
			t_error = LCValueArrayValueToObjcValue(t_value, t_objects[strtoul(t_key, nil, 10) - 1]);
	}
	
	// If we succeeded, then try to build an NSArray.
	NSArray *t_array;
	if (t_error == kLCErrorNone)
	{
		t_array = [[NSArray alloc] initWithObjects: t_objects count: t_count];
		if (t_array == nil)
			t_error = kLCErrorOutOfMemory;
	}
	
	if (t_error == kLCErrorNone)
		r_dst = t_array;
	
	// We free the objects array since its copied by NSArray.
	for(uint32_t i = 0; i < t_count; i++)
		[t_objects[i] release];
	free(t_objects);
	
	return t_error;
}

static LCError LCValueArrayFromObjcArray(OXTVariableRef var, NSArray *src)
{
	LCError t_error;
	t_error = kLCErrorNone;
	
	for(unsigned int t_index = 0; t_index < [src count] && t_error == kLCErrorNone; t_index++)
    {
        // We need to pass a pointer to the buffer variable to the lookup call so
        // we use an array big enough to store an integer as a string and then
        // assign that to a ptr var.
        char t_key[12];
        char *t_key_ptr;
        t_key_ptr = t_key;
        
		if (t_error == kLCErrorNone)
			snprintf(t_key, sizeof(t_key), "%u", t_index + 1);
		
		OXTVariableRef t_value;
		if (t_error == kLCErrorNone)
			t_error = (LCError)s_interface -> variable_lookup_key(var, kOXTOptionAsCString, (void*)&t_key_ptr, true, &t_value);
        
		if (t_error == kLCErrorNone)
			t_error = LCValueArrayValueFromObjcValue(t_value, [src objectAtIndex: t_index]);
	}
	
	return t_error;
}

static LCError LCValueArrayToObjcDictionary(OXTVariableRef src, NSDictionary*& r_dst)
{
	LCError t_error;
	t_error = kLCErrorNone;
	
	uint32_t t_count;
	t_count = 0;
	if (t_error == kLCErrorNone)
        t_error = (LCError)s_interface -> variable_count_keys(src, &t_count);
	
	id *t_keys, *t_values;
	t_keys = t_values = nil;
	if (t_error == kLCErrorNone)
	{
		t_keys = (id *)calloc(sizeof(id), t_count);
		t_values = (id *)calloc(sizeof(id), t_count);
		if (t_keys == nil || t_values == nil)
			t_error = kLCErrorOutOfMemory;
	}
	
	OXTVariableIteratorRef t_iterator;
	t_iterator = nil;
	for(uint32_t i = 0; i < t_count && t_error == kLCErrorNone; i++)
	{
		// Fetch the key and value.
		const char *t_key;
		OXTVariableRef t_value;
		if (t_error == kLCErrorNone)
			t_error = (LCError)s_interface -> variable_iterate_keys(src, &t_iterator, kOXTOptionAsCString, &t_key, &t_value);
		
		// Convert the key.
		if (t_error == kLCErrorNone)
		{
			t_keys[i] = [[NSString alloc] initWithCString: t_key encoding: NSMacOSRomanStringEncoding];
			if (t_keys[i] == nil)
				t_error = kLCErrorOutOfMemory;
		}
		
		// Now convert the value.
		if (t_error == kLCErrorNone)
			t_error = LCValueArrayValueToObjcValue(t_value, t_values[i]);
	}
	
	// If we succeeded then build the dictionary.
	NSDictionary *t_dictionary;
	if (t_error == kLCErrorNone)
	{
		t_dictionary = [[NSDictionary alloc] initWithObjects: t_values forKeys: t_keys count: t_count];
		if (t_dictionary == nil)
			t_error = kLCErrorOutOfMemory;
	}
	
	if (t_error == kLCErrorNone)
		r_dst = t_dictionary;
	
	for(uint32_t i = 0; i < t_count; i++)
	{
		[t_keys[i] release];
		[t_values[i] release];
	}
	free(t_keys);
	free(t_values);
	
	return t_error;
}

static LCError LCValueArrayFromObjcDictionary(OXTVariableRef var, NSDictionary *p_src)
{
	LCError t_error;
	t_error = kLCErrorNone;
	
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
		if (t_error == kLCErrorNone && ![t_key isKindOfClass: [NSString class]])
			t_error = kLCErrorCannotEncodeMap;
		
		const char *t_key_cstring;
		if (t_error == kLCErrorNone)
		{
			t_key_cstring = [(NSString *)t_key cStringUsingEncoding: NSMacOSRomanStringEncoding];
			if (t_key_cstring == nil)
				t_error = kLCErrorCannotEncodeCString;
		}
		
		OXTVariableRef t_value;
		if (t_error == kLCErrorNone)
			t_error = (LCError)s_interface -> variable_lookup_key(var, kOXTOptionAsCString, (void *)&t_key_cstring, true, &t_value);
		
		if (t_error == kLCErrorNone)
			t_error = LCValueArrayValueFromObjcValue(t_value, [p_src objectForKey: t_key]);
	}
	[t_pool release];
	
	return t_error;
}

#endif

static unsigned int LCValueOptionsGetCaseSensitive(unsigned int p_options)
{
	if ((p_options & kLCValueOptionMaskCaseSensitive) == 0)
		return kOXTOptionCaseSensitiveFalse;
	
	return ((p_options & kLCValueOptionMaskCaseSensitive) + (1 << 30)) & kLCValueOptionMaskCaseSensitive;
}

static unsigned int LCValueOptionsGetConvertOctals(unsigned int p_options)
{
	if ((p_options & kLCValueOptionMaskConvertOctals) == 0)
		return kLCValueOptionConvertOctalsFalse;
	
	return ((p_options & kLCValueOptionMaskConvertOctals) + (1 << 30)) & kLCValueOptionMaskConvertOctals;
}

static unsigned int LCValueOptionsGetNumberFormat(unsigned int p_options)
{
	if ((p_options & kLCValueOptionMaskNumberFormat) == 0)
		return kLCValueOptionConvertOctalsFalse;
	
	return ((p_options & kLCValueOptionMaskNumberFormat) + (1 << 26)) & kLCValueOptionMaskNumberFormat;
}

static LCError LCValueFetch(OXTVariableRef p_var, unsigned int p_options, void *r_value)
{
	LCError t_error;
	t_error = kLCErrorNone;

	unsigned int t_options_to_use;
	void *t_value_to_use;
	union
	{
		double t_number_value;
		LCBytes t_cdata_value;
		char *t_cstring_value;
	};
	OXTVariableRef t_array_value;
	t_array_value = nil;
	if (t_error == kLCErrorNone)
	{
		switch(p_options & kLCValueOptionMaskAs)
		{
			case kLCValueOptionAsBoolean:
				t_options_to_use = kOXTOptionAsBoolean;
				t_value_to_use = r_value;
				break;
			case kLCValueOptionAsInteger:
				t_options_to_use = kOXTOptionAsInteger;
				t_options_to_use |= LCValueOptionsGetConvertOctals(p_options);
				t_value_to_use = r_value;
				break;
			case kLCValueOptionAsReal:
				t_options_to_use = kOXTOptionAsReal;
				t_options_to_use |= LCValueOptionsGetConvertOctals(p_options);
				t_value_to_use = r_value;
				break;
			case kLCValueOptionAsCData:
				t_options_to_use = kOXTOptionAsString;
				t_options_to_use |= LCValueOptionsGetNumberFormat(p_options);
				t_value_to_use = &t_cdata_value;
				break;
			case kLCValueOptionAsCString:
				t_options_to_use = kOXTOptionAsCString;
				t_options_to_use |= LCValueOptionsGetNumberFormat(p_options);
				t_value_to_use = &t_cstring_value;
				break;
			case kLCValueOptionAsCChar:
				t_options_to_use = kOXTOptionAsString;
				t_options_to_use |= LCValueOptionsGetNumberFormat(p_options);
				t_value_to_use = &t_cdata_value;
				break;
			case kLCValueOptionAsLCArray:
				t_options_to_use = kOXTOptionAsVariable;
				t_error = (LCError)OXTVariableCreate(&t_array_value);
				t_value_to_use = t_array_value;
				break;
                
            // SN-2014-07-01: [[ ExternalsApiV6 ]] Handling unicode types
            //  There is no need to duplicate the strings fetched from the variable
            //  since the Unicode strings are already user-free'd
            case kLCValueOptionAsUTF8CData:
                t_options_to_use = kOXTOptionAsUTF8String;
                t_options_to_use |= LCValueOptionsGetNumberFormat(p_options);
                t_value_to_use = r_value;
                break;
            case kLCValueOptionAsUTF8CString:
                t_options_to_use = kOXTOptionAsUTF8CString;
                t_options_to_use |= LCValueOptionsGetNumberFormat(p_options);
                t_value_to_use = r_value;
                break;
            case kLCValueOptionAsUTF16CData:
                t_options_to_use = kOXTOptionAsUTF16String;
                t_options_to_use |= LCValueOptionsGetNumberFormat(p_options);
                t_value_to_use = r_value;
                break;
            case kLCValueOptionAsUTF16CString:
                t_options_to_use = kOXTOptionAsUTF16CString;
                t_options_to_use |= LCValueOptionsGetNumberFormat(p_options);
                t_value_to_use = r_value;
                break;
				
#ifdef __OBJC__                
            // SN-2014-07-01: [[ ExternalsApiV6 ]] Obj-C types can now be returned when asked so
            // so no further conversion is required
			case kLCValueOptionAsObjcNumber:
                if (s_interface -> version < 6)
                {
                    t_options_to_use = kOXTOptionAsReal;
                    t_value_to_use = &t_number_value;
                }
                else
                {
                    t_options_to_use = kOXTOptionAsObjcNumber;
                    t_options_to_use |= LCValueOptionsGetConvertOctals(p_options);
                    t_value_to_use = r_value;
                }
				break;
			case kLCValueOptionAsObjcString:
                if (s_interface -> version < 6)
                {
                    t_options_to_use = kOXTOptionAsCString;
                    t_value_to_use = &t_cstring_value;
                }
                else
                {
                    t_options_to_use = kOXTOptionAsObjcString;
                    t_options_to_use |= LCValueOptionsGetNumberFormat(p_options);
                    t_value_to_use = r_value;
                }
				break;
			case kLCValueOptionAsObjcData:
                if (s_interface -> version < 6)
                {
                    t_options_to_use = kOXTOptionAsString;
                    t_value_to_use = &t_cdata_value;
                }
                else
                {
                    t_options_to_use = kOXTOptionAsObjcData;
                    t_options_to_use |= LCValueOptionsGetNumberFormat(p_options);
                    t_value_to_use = r_value;
                }
				break;
			case kLCValueOptionAsObjcArray:
                if (s_interface -> version < 6)
                {
                    t_options_to_use = kOXTOptionAsVariable;
                    t_error = (LCError)OXTVariableCreate(&t_array_value);
                    t_value_to_use = t_array_value;
                }
                else
                {
                    t_options_to_use = kOXTOptionAsObjcArray;
                    t_value_to_use = r_value;
                }
                break;
            case kLCValueOptionAsObjcDictionary:
                if (s_interface -> version < 6)
                {
                    t_options_to_use = kOXTOptionAsVariable;
                    t_error = (LCError)OXTVariableCreate(&t_array_value);
                    t_value_to_use = t_array_value;
                }
                else
                {
                    t_options_to_use = kOXTOptionAsObjcDictionary;
                    t_value_to_use = r_value;
                }
				break;
#endif
				
			default:
				t_error = kLCErrorBadValueOptions;
		}
		if (t_error == kLCErrorNone)
			t_error = (LCError)s_interface -> variable_fetch(p_var, t_options_to_use, t_value_to_use);
	}
	
	// If the output value pointer was the one passed in, we are done.
	if (t_error == kLCErrorNone && t_value_to_use == r_value)
		return kLCErrorNone;
	
	// Otherwise we need to process the output value.
	if (t_error == kLCErrorNone)
	{
		switch(p_options & kLCValueOptionMaskAs)
		{
			case kLCValueOptionAsCString:
				t_cstring_value = strdup(t_cstring_value);
				if (t_cstring_value != nil)
					*(char **)r_value = t_cstring_value;
				else
					t_error = kLCErrorOutOfMemory;
				break;
			case kLCValueOptionAsCData:
			{
				void *t_buffer;
				t_buffer = malloc(t_cdata_value . length);
				if (t_buffer != nil)
				{
					memcpy(t_buffer, t_cdata_value . buffer, t_cdata_value . length);
					((LCBytes *)r_value) -> buffer = t_buffer;
					((LCBytes *)r_value) -> length = t_cdata_value . length;
				}
				else
					t_error = kLCErrorOutOfMemory;
			}
			break;
			case kLCValueOptionAsCChar:
			{
				if (t_cdata_value . length == 1)
					*(char *)r_value = *(char *)t_cdata_value . buffer;
				else
					t_error = kLCErrorNotAChar;
			}
            break;
			case kLCValueOptionAsLCArray:
			{
				// Check the value is actually an array.
				bool t_is_array;
				t_is_array = false;
				if (t_error == kLCErrorNone)
					t_error = (LCError)OXTVariableIsAnArray(t_array_value, &t_is_array);
				if (t_error == kLCErrorNone && !t_is_array)
					t_error = kLCErrorNotAnArray;
				
				// What has been fetched is a copy, and the caller's now.
				if (t_error == kLCErrorNone)
				{
					*(LCArrayRef *)r_value = (LCArrayRef)t_array_value;
					t_array_value = nil;
				}
			}
			break;

        }
        // SN-2014-07-01: [[ ExternalsApiV6 ]] Obj-C types now passed straight to the externals
        //  but we want to keep the old code for the former externals
#ifdef __OBJC__
        if (s_interface -> version < 6)
        {
            switch (p_options & kLCValueOptionMaskAs)
            {
			case kLCValueOptionAsObjcNumber:
				*(NSNumber **)r_value = [NSNumber numberWithDouble: t_number_value];
				break;
			case kLCValueOptionAsObjcString:
				*(NSString **)r_value = [NSString stringWithCString: t_cstring_value encoding: NSMacOSRomanStringEncoding];
				break;
			case kLCValueOptionAsObjcData:
				*(NSData **)r_value = [NSData dataWithBytes: t_cdata_value . buffer length: t_cdata_value . length];
				break;
			case kLCValueOptionAsObjcArray:
				t_error = LCValueArrayToObjcArray(t_array_value, *(NSArray **)r_value);
				if (t_error == kLCErrorNone)
					[*(NSArray **)r_value autorelease];
				break;
			case kLCValueOptionAsObjcDictionary:
				t_error = LCValueArrayToObjcDictionary(t_array_value, *(NSDictionary **)r_value);
				if (t_error == kLCErrorNone)
					[*(NSDictionary **)r_value autorelease];
				break;
            }
		}
#endif
	}
	
	// An array that nobody gets: it is none, or has been converted.
	if (t_array_value != nil)
		OXTVariableRelease(t_array_value);

	return t_error;
}	

static LCError LCValueStore(OXTVariableRef p_var, unsigned int p_options, void *p_value)
{
	LCError t_error;
	t_error = kLCErrorNone;

	unsigned int t_options_to_use;
	void *t_value_to_use;
	union
	{
		double t_number_value;
		const char *t_cstring_value;
		LCBytes t_cdata_value;
	};
	
	switch(p_options & kLCValueOptionMaskAs)
	{
		case kLCValueOptionAsBoolean:
		case kLCValueOptionAsInteger:
		case kLCValueOptionAsReal:
		case kLCValueOptionAsCString:
		case kLCValueOptionAsCData:
        // SN-2014-07-01: [[ ExternalsApiV6 ]] Obj-C types can now be passed as parameter to the externals
        // and unicode-encoded string/data exist as well
        case kLCValueOptionAsUTF8CData:
        case kLCValueOptionAsUTF8CString:
        case kLCValueOptionAsUTF16CData:
        case kLCValueOptionAsUTF16CString:
			t_options_to_use = p_options & kLCValueOptionMaskAs;
			t_value_to_use = p_value;
			break;
		case kLCValueOptionAsCChar:
			t_options_to_use = kOXTOptionAsString;
			t_value_to_use = &t_cdata_value;
			t_cdata_value . buffer = p_value;
			t_cdata_value . length = 1;
			break;
		case kLCValueOptionAsLCArray:
			t_options_to_use = kOXTOptionAsVariable;
			t_value_to_use = *(void **)p_value;
            break;
#ifdef __OBJC__
        case kLCValueOptionAsObjcNumber:
            if (s_interface -> version >= 6)
            {
                t_options_to_use = p_options & kLCValueOptionMaskAs;
                t_value_to_use = p_value;
            }
            else
            {
                t_options_to_use = kOXTOptionAsReal;
                t_number_value = [*(NSNumber **)p_value doubleValue];
                t_value_to_use = &t_number_value;
            }
            break;
        case kLCValueOptionAsObjcString:
            if (s_interface -> version >= 6)
            {
                t_options_to_use = p_options & kLCValueOptionMaskAs;
                t_value_to_use = p_value;
            }
            else
            {
                t_options_to_use = kOXTOptionAsCString;
                t_cstring_value = [*(NSString **)p_value cStringUsingEncoding: NSMacOSRomanStringEncoding];
                if (t_cstring_value != nil)
                    t_value_to_use = &t_cstring_value;
                else
                    t_error = kLCErrorCannotEncodeCString;
            }
            break;
        case kLCValueOptionAsObjcData:
            if (s_interface -> version >= 6)
            {
                t_options_to_use = p_options & kLCValueOptionMaskAs;
                t_value_to_use = p_value;
            }
            else
            {
                t_options_to_use = kOXTOptionAsString;
                t_cdata_value . buffer = (char *)[*(NSData **)p_value bytes];
                t_cdata_value . length = [*(NSData **)p_value length];
                t_value_to_use = &t_cdata_value;
            }
            break;
        case kLCValueOptionAsObjcArray:
            if (s_interface -> version >= 6)
            {
                t_options_to_use = p_options & kLCValueOptionMaskAs;
                t_value_to_use = p_value;
            }
            else
            {
                // For efficiency, we use 'exchange' - this prevents copying a temporary array.
                OXTVariableRef t_tmp_array;
                t_tmp_array = nil;
                if (t_error == kLCErrorNone)
                    t_error = (LCError)OXTVariableCreate(&t_tmp_array);
                if (t_error == kLCErrorNone)
                    t_error = LCValueArrayFromObjcArray(t_tmp_array, *(NSArray **)p_value);
                if (t_error == kLCErrorNone)
                    t_error = (LCError)s_interface -> variable_exchange(p_var, t_tmp_array);
                if (t_tmp_array != nil)
                    OXTVariableRelease(t_tmp_array);
                return t_error;
            }
            break;
        case kLCValueOptionAsObjcDictionary:
            if (s_interface -> version >= 6)
            {
                t_options_to_use = p_options & kLCValueOptionMaskAs;
                t_value_to_use = p_value;
            }
            else
            {
                // For efficiency, we use 'exchange' - this prevents copying a temporary array.
                OXTVariableRef t_tmp_array;
                t_tmp_array = nil;
                if (t_error == kLCErrorNone)
                    t_error = (LCError)OXTVariableCreate(&t_tmp_array);
                if (t_error == kLCErrorNone)
                    t_error = LCValueArrayFromObjcDictionary(t_tmp_array, *(NSDictionary **)p_value);
                if (t_error == kLCErrorNone)
                    t_error = (LCError)s_interface -> variable_exchange(p_var, t_tmp_array);
                if (t_tmp_array != nil)
                    OXTVariableRelease(t_tmp_array);
                return t_error;
            }
            break;
#endif
		default:
			t_error = kLCErrorBadValueOptions;
			break;
	}

	if (t_error == kLCErrorNone)
		t_error = (LCError)s_interface -> variable_store(p_var, t_options_to_use, t_value_to_use);
	
	return t_error;
}

// MW-2013-06-14: [[ ExternalsApiV5 ]] New internal method to convert between
//   values.
static LCError LCValueConvert(unsigned int p_in_options, void *p_in_value, unsigned int p_out_options, void *r_out_value)
{
	LCError t_error;
	t_error = kLCErrorNone;
	
	OXTVariableRef t_temp_var;
	t_temp_var = nil;
	if (t_error == kLCErrorNone)
		t_error = (LCError)OXTVariableCreate(&t_temp_var);
	
	if (t_error == kLCErrorNone)
		t_error = LCValueStore(t_temp_var, p_in_options, p_in_value);
		
	if (t_error == kLCErrorNone)
		t_error = LCValueFetch(t_temp_var, p_out_options, r_out_value);
		
	if (t_temp_var != nil)
		OXTVariableRelease(t_temp_var);
		
	return t_error;
}

//////////

LCError LCArrayCreate(unsigned int p_options, LCArrayRef* r_array)
{
	return (LCError)s_interface -> variable_create((OXTVariableRef *)r_array);
}

LCError LCArrayRetain(LCArrayRef p_array)
{
	return (LCError)s_interface -> variable_retain((OXTVariableRef)p_array);
}

LCError LCArrayRelease(LCArrayRef p_array)
{
	return (LCError)s_interface -> variable_release((OXTVariableRef)p_array);
}

//////////

// From version 6 of the interface on, who looks up a key or goes through the keys
// of an array gets a variable, and releases it. Before that, what is given belongs
// to the array.
static void LCVariableReleaseLookedUp(OXTVariableRef p_var)
{
	if (s_interface -> version >= 6 && p_var != nil)
		OXTVariableRelease(p_var);
}

// How to look up a key.
static OXTValueOptions LCArrayKeyOptions(unsigned int p_options)
{
    // SN-2015-01-15: [[ Bug 14057 ]] Use the UTF8 string if possible.
	return LCValueOptionsGetCaseSensitive(p_options) |
			(s_interface -> version < 6 ? kOXTOptionAsCString : kOXTOptionAsUTF8CString);
}

// Gives what a path leads to, or nil if that is nowhere. LCVariableReleaseLookedUp
// is for what it gives.
static LCError LCArrayResolvePath(LCArrayRef p_array, unsigned int p_options, const char **p_path, unsigned int p_path_length, const char *p_key, OXTVariableRef& r_var)
{
	LCError t_error;
	t_error = kLCErrorNone;
	
	OXTVariableRef t_key;
	t_key = (OXTVariableRef)p_array;
    
	for(unsigned int i = 0; i <= p_path_length; i++)
	{
		OXTVariableRef t_previous_key;
		t_previous_key = t_key;
		t_key = nil;
		t_error = (LCError)s_interface -> variable_lookup_key(t_previous_key, LCArrayKeyOptions(p_options), i < p_path_length ? (void *)&p_path[i] : (void *)&p_key, false, &t_key);
		
		// What is on the way was looked up too. (The array was not)
		if (i != 0)
			LCVariableReleaseLookedUp(t_previous_key);
		
		if (t_error != kLCErrorNone || t_key == nil)
			break;
	}
	
	if (t_error == kLCErrorNone)
		r_var = t_key;
	
	return t_error;
}

// The same for a path that may have no keys: what it leads to is then the array.
static LCError LCArrayResolvePathOrArray(LCArrayRef p_array, unsigned int p_options, const char **p_path, unsigned int p_path_length, OXTVariableRef& r_var)
{
	if (p_path_length != 0)
		return LCArrayResolvePath(p_array, p_options, p_path, p_path_length - 1, p_path[p_path_length - 1], r_var);
	
	// It is released as if it had been looked up.
	LCError t_error;
	t_error = kLCErrorNone;
	if (s_interface -> version >= 6)
		t_error = (LCError)OXTVariableRetain((OXTVariableRef)p_array);
	
	if (t_error == kLCErrorNone)
		r_var = (OXTVariableRef)p_array;
	
	return t_error;
}

//////////

LCError LCArrayCountKeysOnPath(LCArrayRef p_array, unsigned int p_options, const char **p_path, unsigned int p_path_length, unsigned int *r_count)
{
	LCError t_error;
	t_error = kLCErrorNone;
	
	if (p_options != 0)
		t_error = kLCErrorBadValueOptions;
	
	OXTVariableRef t_var;
	t_var = nil;
	if (t_error == kLCErrorNone)
		t_error = LCArrayResolvePathOrArray(p_array, p_options, p_path, p_path_length, t_var);
	
	if (t_error == kLCErrorNone)
	{
		if (t_var == nil)
			*r_count = 0;
		else
			t_error = (LCError)s_interface -> variable_count_keys(t_var, r_count);
	}
	
	LCVariableReleaseLookedUp(t_var);
	
	return t_error;
}

LCError LCArrayListKeysOnPath(LCArrayRef p_array, unsigned int p_options, const char **p_path, unsigned int p_path_length, char **p_key_buffer, unsigned int p_key_buffer_size)
{
	LCError t_error;
	t_error = kLCErrorNone;
	
	if (p_options != 0)
		t_error = kLCErrorBadValueOptions;
	
	OXTVariableRef t_var;
	t_var = nil;
	if (t_error == kLCErrorNone)
		t_error = LCArrayResolvePathOrArray(p_array, p_options, p_path, p_path_length, t_var);
	
	// (A path that leads nowhere has no keys)
	unsigned int t_key_count;
	t_key_count = 0;
	if (t_error == kLCErrorNone && t_var != nil)
		t_error = (LCError)s_interface -> variable_count_keys(t_var, &t_key_count);
	
	if (t_error == kLCErrorNone && t_key_count > p_key_buffer_size)
		t_error = kLCErrorArrayBufferTooSmall;
	
	char **t_keys;
	t_keys = nil;
	if (t_error == kLCErrorNone && t_key_count != 0)
	{
		t_keys = (char **)calloc(t_key_count, sizeof(char *));
		if (t_keys == nil)
			t_error = kLCErrorOutOfMemory;
	}
	
	OXTVariableIteratorRef t_iterator;
	t_iterator = nil;
	for(unsigned int i = 0; i < t_key_count && t_error == kLCErrorNone; i++)
	{
		char *t_key;
		t_key = nil;
		OXTVariableRef t_key_var;
		t_key_var = nil;
		
        // SN-2015-01-14: [[ Bug 14057 ]] Only return a UTF-8 string if the interface version allows it
		t_error = (LCError)s_interface -> variable_iterate_keys(t_var, &t_iterator, s_interface -> version < 6 ? kOXTOptionAsCString : kOXTOptionAsUTF8CString, &t_key, &t_key_var);
		LCVariableReleaseLookedUp(t_key_var);
        
		// SN-2015-01-15: [[ Bug 14057 ]] From version 6, the key is caller-free
		if (t_error == kLCErrorNone && s_interface -> version < 6)
		{
			t_key = strdup(t_key);
			if (t_key == nil)
				t_error = kLCErrorOutOfMemory;
		}
		
		if (t_error == kLCErrorNone)
			t_keys[i] = t_key;
	}
	
	if (t_error == kLCErrorNone)
	{
		for(unsigned int i = 0; i < p_key_buffer_size; i++)
			p_key_buffer[i] = i < t_key_count ? t_keys[i] : nil;
	}
	else if (t_keys != nil)
	{
		for(unsigned int i = 0; i < t_key_count; i++)
			free(t_keys[i]);
	}
	free(t_keys);
	
	LCVariableReleaseLookedUp(t_var);
	
	return t_error;
}

LCError LCArrayRemoveKeysOnPath(LCArrayRef p_array, unsigned int p_options, const char **p_path, unsigned int p_path_length)
{
	LCError t_error;
	t_error = kLCErrorNone;
	
	if (p_options != 0)
		t_error = kLCErrorBadValueOptions;
	
	OXTVariableRef t_var;
	t_var = nil;
	if (t_error == kLCErrorNone)
		t_error = LCArrayResolvePathOrArray(p_array, p_options, p_path, p_path_length, t_var);
	
	// (A path that leads nowhere has no keys)
	if (t_error == kLCErrorNone && t_var != nil)
		t_error = (LCError)OXTVariableClear(t_var);
	
	LCVariableReleaseLookedUp(t_var);
	
	return t_error;
}

LCError LCArrayHasKeyOnPath(LCArrayRef p_array, unsigned int p_options, const char **p_path, unsigned int p_path_length, const char *p_key, bool *r_exists)
{
	LCError t_error;
	t_error = kLCErrorNone;
	
	if ((p_options & ~kLCValueOptionMaskCaseSensitive) != 0)
		t_error = kLCErrorBadValueOptions;

	OXTVariableRef t_var;
	t_var = nil;
	if (t_error == kLCErrorNone)
		t_error = LCArrayResolvePath(p_array, p_options, p_path, p_path_length, p_key, t_var);
	
	if (t_error == kLCErrorNone)
		*r_exists = t_var != nil;
	
	LCVariableReleaseLookedUp(t_var);
	
	return t_error;
}

LCError LCArrayHasKeyWithPath(LCArrayRef p_array, unsigned int p_options, const char **p_path, unsigned int p_path_length, bool *r_exists)
{
	if (p_path_length == 0)
		return kLCErrorBadArrayPath;
	
	return LCArrayHasKeyOnPath(p_array, p_options, p_path, p_path_length - 1, p_path[p_path_length - 1], r_exists);
}

LCError LCArrayLookupKeyOnPath(LCArrayRef p_array, unsigned int p_options, const char **p_path, unsigned int p_path_length, const char *p_key, bool *r_exists, void *r_value)
{
	LCError t_error;
	t_error = kLCErrorNone;
	
	OXTVariableRef t_var;
	t_var = nil;
	if (t_error == kLCErrorNone)
		t_error = LCArrayResolvePath(p_array, p_options, p_path, p_path_length, p_key, t_var);
	
	if (t_error == kLCErrorNone && t_var == nil)
	{
		switch(p_options & kLCValueOptionMaskAs)
		{
		case kLCValueOptionAsBoolean:
			*(bool *)r_value = false;
			break;
		case kLCValueOptionAsInteger:
			*(int *)r_value = 0;
			break;
		case kLCValueOptionAsReal:
			*(double *)r_value = 0.0;
			break;
		case kLCValueOptionAsCChar:
			*(char *)r_value = '\0';
			break;
		case kLCValueOptionAsCData:
        case kLCValueOptionAsUTF8CData:
        case kLCValueOptionAsUTF16CData:
			((LCBytes *)r_value) -> length = 0;
			((LCBytes *)r_value) -> buffer = nil;
			break;
		case kLCValueOptionAsCString:
        case kLCValueOptionAsUTF8CString:
        case kLCValueOptionAsUTF16CString:
		case kLCValueOptionAsLCArray:
		case kLCValueOptionAsObjcNumber:
		case kLCValueOptionAsObjcString:
		case kLCValueOptionAsObjcData:
			*(void **)r_value = nil;
			break;
		default:
			t_error = kLCErrorBadValueOptions;
			break;
		}
		
		if (t_error == kLCErrorNone)
			*r_exists = false;
		
		return t_error;
	}

	if (t_error == kLCErrorNone)
		t_error = LCValueFetch(t_var, p_options, r_value);
	
	if (t_error == kLCErrorNone)
		*r_exists = true;
	
	LCVariableReleaseLookedUp(t_var);
	
	return t_error;
}

LCError LCArrayLookupKeyWithPath(LCArrayRef p_array, unsigned int p_options, const char **p_path, unsigned int p_path_length, bool *r_exists, void *r_value)
{
	if (p_path_length == 0)
		return kLCErrorBadArrayPath;
	
	return LCArrayLookupKeyOnPath(p_array, p_options, p_path, p_path_length - 1, p_path[p_path_length - 1], r_exists, r_value);
}

LCError LCArrayFetchKeyOnPath(LCArrayRef p_array, unsigned int p_options, const char **p_path, unsigned int p_path_length, const char *p_key, void *r_value)
{
	bool t_exists;
	return LCArrayLookupKeyOnPath(p_array, p_options, p_path, p_path_length, p_key, &t_exists, r_value);
}

LCError LCArrayFetchKeyWithPath(LCArrayRef p_array, unsigned int p_options, const char **p_path, unsigned int p_path_length, void *r_value)
{
	bool t_exists;
	return LCArrayLookupKeyWithPath(p_array, p_options, p_path, p_path_length, &t_exists, r_value);
}

// Gives a key of an array, which need not be there yet, the value of a variable.
// (For efficiency with 'exchange', which doesn't copy it)
static LCError LCArrayExchangeKey(OXTVariableRef p_array, unsigned int p_options, const char *p_key, OXTVariableRef p_value)
{
	LCError t_error;
	OXTVariableRef t_key;
	t_key = nil;
	t_error = (LCError)s_interface -> variable_lookup_key(p_array, LCArrayKeyOptions(p_options), (void *)&p_key, true, &t_key);
	if (t_error == kLCErrorNone)
		t_error = (LCError)s_interface -> variable_exchange(t_key, p_value);
	
	LCVariableReleaseLookedUp(t_key);
	
	return t_error;
}

LCError LCArrayStoreKeyOnPath(LCArrayRef p_array, unsigned int p_options, const char **p_path, unsigned int p_path_length, const char *p_key, void *p_value)
{
	LCError t_error;
	
	// Go along the path, which ends with the key, as far as it is there.
	OXTVariableRef t_var;
	t_var = nil;
	t_error = LCArrayResolvePathOrArray(p_array, p_options, nil, 0, t_var);
	
	unsigned int t_index;
	t_index = 0;
	while(t_error == kLCErrorNone && t_index <= p_path_length)
	{
		OXTVariableRef t_next_var;
		t_next_var = nil;
		t_error = (LCError)s_interface -> variable_lookup_key(t_var, LCArrayKeyOptions(p_options), t_index < p_path_length ? (void *)&p_path[t_index] : (void *)&p_key, false, &t_next_var);
		if (t_error != kLCErrorNone || t_next_var == nil)
			break;
		
		LCVariableReleaseLookedUp(t_var);
		t_var = t_next_var;
		t_index += 1;
	}
	
	if (t_error == kLCErrorNone && t_index > p_path_length)
		t_error = LCValueStore(t_var, p_options, p_value);
	else if (t_error == kLCErrorNone)
	{
		// What is missing is made from the value outwards, an array for each key of
		// the path, and put in at the end: nothing changes if one of them fails.
		OXTVariableRef t_new_var;
		t_new_var = nil;
		t_error = (LCError)OXTVariableCreate(&t_new_var);
		if (t_error == kLCErrorNone)
			t_error = LCValueStore(t_new_var, p_options, p_value);
		
		for(unsigned int i = p_path_length; i > t_index && t_error == kLCErrorNone; i--)
		{
			OXTVariableRef t_outer_var;
			t_outer_var = nil;
			t_error = (LCError)OXTVariableCreate(&t_outer_var);
			if (t_error == kLCErrorNone)
				t_error = LCArrayExchangeKey(t_outer_var, p_options, i < p_path_length ? p_path[i] : p_key, t_new_var);
			if (t_error == kLCErrorNone)
			{
				OXTVariableRelease(t_new_var);
				t_new_var = t_outer_var;
			}
			else if (t_outer_var != nil)
				OXTVariableRelease(t_outer_var);
		}
		
		if (t_error == kLCErrorNone)
			t_error = LCArrayExchangeKey(t_var, p_options, t_index < p_path_length ? p_path[t_index] : p_key, t_new_var);
		
		if (t_new_var != nil)
			OXTVariableRelease(t_new_var);
	}
	
	LCVariableReleaseLookedUp(t_var);
	
	return t_error;
}

LCError LCArrayStoreKeyWithPath(LCArrayRef p_array, unsigned int p_options, const char **p_path, unsigned int p_path_length, void *p_value)
{
	if (p_path_length == 0)
		return kLCErrorBadArrayPath;
	
	return LCArrayStoreKeyOnPath(p_array, p_options, p_path, p_path_length - 1, p_path[p_path_length - 1], p_value);
}

LCError LCArrayRemoveKeyOnPath(LCArrayRef p_array, unsigned int p_options, const char **p_path, unsigned int p_path_length, const char *p_key)
{
	LCError t_error;
	t_error = kLCErrorNone;
	
	if ((p_options & ~kLCValueOptionMaskCaseSensitive) != 0)
		t_error = kLCErrorBadValueOptions;
	
	OXTVariableRef t_var;
	t_var = nil;
	if (t_error == kLCErrorNone)
		t_error = LCArrayResolvePathOrArray(p_array, p_options, p_path, p_path_length, t_var);
	
	if (t_error == kLCErrorNone && t_var != nil)
		t_error = (LCError)s_interface -> variable_remove_key(t_var, LCArrayKeyOptions(p_options), (void *)&p_key);
	
	LCVariableReleaseLookedUp(t_var);
	
	return t_error;
}

LCError LCArrayRemoveKeyWithPath(LCArrayRef p_array, unsigned int p_options, const char **p_path, unsigned int p_path_length)
{
	if (p_path_length == 0)
		return kLCErrorBadArrayPath;
	
	return LCArrayRemoveKeyOnPath(p_array, p_options, p_path, p_path_length - 1, p_path[p_path_length - 1]);
}

//////////

LCError LCArrayCountKeys(LCArrayRef array, unsigned int options, unsigned int *r_count)
{
	return LCArrayCountKeysOnPath(array, options, nil, 0, r_count);
}

LCError LCArrayListKeys(LCArrayRef array, unsigned int options, char **key_buffer, unsigned int key_buffer_size)
{
	return LCArrayListKeysOnPath(array, options, nil, 0, key_buffer, key_buffer_size);
}

LCError LCArrayRemoveKeys(LCArrayRef array, unsigned int options)
{
	return LCArrayRemoveKeysOnPath(array, options, nil, 0);
}

LCError LCArrayHasKey(LCArrayRef array, unsigned int options, const char *key, bool *r_exists)
{
	return LCArrayHasKeyWithPath(array, options, &key, 1, r_exists);
}

LCError LCArrayLookupKey(LCArrayRef array, unsigned int options, const char *key, bool *r_exists, void *r_value)
{
	return LCArrayLookupKeyWithPath(array, options, &key, 1, r_exists, r_value);
}

LCError LCArrayFetchKey(LCArrayRef array, unsigned int options, const char *key, void *r_value)
{
	return LCArrayFetchKeyWithPath(array, options, &key, 1, r_value);
}

LCError LCArrayStoreKey(LCArrayRef array, unsigned int options, const char *key, void *value)
{
	return LCArrayStoreKeyWithPath(array, options, &key, 1, value);
}

LCError LCArrayRemoveKey(LCArrayRef array, unsigned int options, const char *key)
{
	return LCArrayRemoveKeyWithPath(array, options, &key, 1);
}

END_EXTERN_C

////////////////////////////////////////////////////////////////////////////////

BEGIN_EXTERN_C

typedef struct __LCObject *LCObjectRef;
typedef struct __LCWait *LCWaitRef;

//////////

LCError LCContextMe(LCObjectRef *r_object)
{
	return (LCError)s_interface -> context_query_legacy(kOXTExternalContextVarMe, r_object);
}

LCError LCContextTarget(LCObjectRef *r_target)
{
	return (LCError)s_interface -> context_query_legacy(kOXTExternalContextVarTarget, r_target);
}

LCError LCContextDefaultStack(LCObjectRef *r_object)
{
	return (LCError)s_interface -> context_query_legacy(kOXTExternalContextVarDefaultStack, r_object);
}

LCError LCContextDefaultCard(LCObjectRef *r_object)
{
	return (LCError)s_interface -> context_query_legacy(kOXTExternalContextVarDefaultCard, r_object);
}

//////////

LCError LCContextCaseSensitive(bool *r_case_sensitive)
{
	return (LCError)s_interface -> context_query_legacy(kOXTExternalContextVarCaseSensitive, r_case_sensitive);
}

LCError LCContextConvertOctals(bool *r_convert_octals)
{
	return (LCError)s_interface -> context_query_legacy(kOXTExternalContextVarConvertOctals, r_convert_octals);
}

LCError LCContextWholeMatches(bool *r_whole_matches)
{
	if (s_interface -> version < 5)
		return kLCErrorNotImplemented;
	return (LCError)s_interface -> context_query_legacy(kOXTExternalContextVarWholeMatches, r_whole_matches);
}

//////////

static LCError LCContextQueryDelimiter(OXTExternalContextVar p_var, unsigned int p_options, void *r_value)
{
	LCError t_error;
	t_error = kLCErrorNone;
	
    // SN-2015-01-26: [[ Bug 14057 ]] Keep the old execution against pre V6.
    if (s_interface -> version < 6)
    {
        // Fetch the delimiter char from the context - this is returned as a uint32_t, but is just
        // a native char.
        uint32_t t_delimiter_char;
        t_delimiter_char = '\0';
        if (t_error == kLCErrorNone)
            t_error = (LCError)s_interface -> context_query_legacy(p_var, &t_delimiter_char);
        
        // Convert the native char to the requested output.
        if (t_error == kLCErrorNone)
        {
            char t_native_delimiter_char;
            t_native_delimiter_char = (char)t_delimiter_char;
            t_error = LCValueConvert(kLCValueOptionAsCChar, &t_native_delimiter_char, p_options, r_value);
        }
    }
    else
    {
        // SN-2015-01-26: [[ Bug 14057 ]] From version 6, no conversion needed for the delimiters.
        if (t_error == kLCErrorNone)
            t_error = (LCError)s_interface -> context_query(p_var, p_options, r_value);
    }
	
	return t_error;
}

LCError LCContextItemDelimiter(unsigned int p_options, void *r_value)
{
	return LCContextQueryDelimiter(kOXTExternalContextVarItemDelimiter, p_options, r_value);
}

LCError LCContextLineDelimiter(unsigned int p_options, void *r_value)
{
	return LCContextQueryDelimiter(kOXTExternalContextVarLineDelimiter, p_options, r_value);
}

LCError LCContextRowDelimiter(unsigned int p_options, void *r_value)
{
	return LCContextQueryDelimiter(kOXTExternalContextVarRowDelimiter, p_options, r_value);
}

LCError LCContextColumnDelimiter(unsigned int p_options, void *r_value)
{
	return LCContextQueryDelimiter(kOXTExternalContextVarColumnDelimiter, p_options, r_value);
}

//////////

static LCError LCContextQueryVariable(OXTExternalContextVar p_var, unsigned int p_options, void *r_value)
{
	LCError t_error;
	t_error = kLCErrorNone;

	// Request (direct) access to the variable. It is the engine's own, and not
	// released here: there are engines that give it without retaining it for the
	// caller, and for them that was its end.
	OXTVariableRef t_var;
	t_var = nil;
	if (t_error == kLCErrorNone)
		t_error = (LCError)s_interface -> context_query_legacy(p_var, &t_var);
	
	// Fetch the value in the format requested.
	if (t_error == kLCErrorNone)
		t_error = LCValueFetch(t_var, p_options, r_value);
		
	return t_error;
}

LCError LCContextIt(unsigned int p_options, void *r_value)
{
	return LCContextQueryVariable(kOXTExternalContextVarIt, p_options, r_value);
}

LCError LCContextResult(unsigned int p_options, void *r_value)
{
	return LCContextQueryVariable(kOXTExternalContextVarResult, p_options, r_value);
}

//////////

LCError LCContextEvaluate(const char *p_expression, unsigned int p_options, void *r_value)
{	
	if (s_interface -> version < 5)
		return kLCErrorNotImplemented;
		
	//////////

	LCError t_error;
	t_error = kLCErrorNone;

	OXTVariableRef t_value_var;
	t_value_var = nil;
	if (t_error == kLCErrorNone)
		t_error = (LCError)OXTVariableCreate(&t_value_var);
		
	if (t_error == kLCErrorNone)
		t_error = (LCError)s_interface -> context_evaluate(p_expression, 0, nil, 0, t_value_var);
		
	if (t_error == kLCErrorNone)
		t_error = LCValueFetch(t_value_var, p_options, r_value);
		
	if (t_value_var != nil)
		OXTVariableRelease(t_value_var);
		
	return t_error;
}

LCError LCContextExecute(const char *p_commands, unsigned int p_options)
{
	if (s_interface -> version < 5)
		return kLCErrorNotImplemented;
		
	return (LCError)s_interface -> context_execute(p_commands, 0, nil, 0);
}

//////////

LCError LCObjectResolve(const char *chunk, LCObjectRef *r_object)
{
	return (LCError)s_interface -> object_resolve(chunk, (OXTObjectRef *)r_object);
}

LCError LCObjectRetain(LCObjectRef object)
{
	return (LCError)s_interface -> object_retain((OXTObjectRef)object);
}

LCError LCObjectRelease(LCObjectRef object)
{
	return (LCError)s_interface -> object_release((OXTObjectRef)object);
}

LCError LCObjectExists(LCObjectRef object, bool *r_exists)
{
	return (LCError)s_interface -> object_exists((OXTObjectRef)object, r_exists);
}

static void LCArgumentsDestroy(OXTVariableRef *p_argv, uint32_t p_argc)
{
	for(uint32_t i = 0; i < p_argc; i++)
		if (p_argv[i] != nil)
			OXTVariableRelease(p_argv[i]);
	free(p_argv);
}
	
static OXTError LCArgumentsCreateV(const char *p_signature, va_list p_args, OXTVariableRef*& r_argv, uint32_t& r_argc)
{
	uint32_t t_argc;
	t_argc = strlen(p_signature);
	
	OXTVariableRef *t_argv;
	t_argv = (OXTVariableRef *)calloc(t_argc, sizeof(OXTVariableRef));
	if (t_argv == nil)
		return kOXTErrorOutOfMemory;
	
	OXTError t_error;
	t_error = kOXTErrorNone;
	for(uint32_t i = 0; i < t_argc; i++)
	{
		t_error = OXTVariableCreate(&t_argv[i]);
		if (t_error != kOXTErrorNone)
			break;
		
		switch(p_signature[i])
		{
			case 'b': // boolean
			{
				bool t_boolean;
				t_boolean = va_arg(p_args, int) != 0;
				t_error = (OXTError) LCValueStore(t_argv[i], kLCValueOptionAsBoolean, &t_boolean);
			}
			break;

			case 'i': // integer
			{
				int t_integer;
				t_integer = va_arg(p_args, int);
				t_error = (OXTError) LCValueStore(t_argv[i], kLCValueOptionAsInteger, &t_integer);
			}
			break;
				
			case 'r': // real
			{
				double t_real;
				t_real = va_arg(p_args, double);
				t_error = (OXTError) LCValueStore(t_argv[i], kLCValueOptionAsReal, &t_real);
			}
			break;
				
			case 'c': // char
			{
				char t_char;
				t_char = (char)va_arg(p_args, int);
				t_error = (OXTError) LCValueStore(t_argv[i], kLCValueOptionAsCChar, &t_char);
			}
			break;
				
			case 'z': // cstring
			{
				const char *t_cstring;
				t_cstring = va_arg(p_args, const char *);
				t_error = (OXTError) LCValueStore(t_argv[i], kLCValueOptionAsCString, &t_cstring);
			}
			break;
				
            case 'u': // utf8 cstring
            {
                const char *t_cstring;
                t_cstring = va_arg(p_args, const char *);
                t_error = (OXTError) LCValueStore(t_argv[i], kLCValueOptionAsUTF8CString, &t_cstring);
            }
            break;
                
            case 'w': // utf16 cstring
            {
                const uint16_t *t_cstring;
                t_cstring = va_arg(p_args, const uint16_t *);
                t_error = (OXTError) LCValueStore(t_argv[i], kLCValueOptionAsUTF16CString, &t_cstring);
            }
            break;
                
            case 'y': // bytes
			{
				const LCBytes *t_bytes;
				t_bytes = va_arg(p_args, const LCBytes *);
				t_error = (OXTError) LCValueStore(t_argv[i], kLCValueOptionAsCData, (void *)t_bytes);
			}
			break;
                
            case 'v': // utf8 bytes
            {
                const LCBytes *t_bytes;
                t_bytes = va_arg(p_args, const LCBytes *);
                t_error = (OXTError) LCValueStore(t_argv[i], kLCValueOptionAsUTF8CData, (void *)t_bytes);
            }
				break;
                
            case 't': // utf16 bytes
            {
                const LCBytes *t_bytes;
                t_bytes = va_arg(p_args, const LCBytes *);
                t_error = (OXTError) LCValueStore(t_argv[i], kLCValueOptionAsUTF16CData, (void *)t_bytes);
            }
				break;
#ifdef __OBJC__
			case 'N': // NSNumber*
			{
				NSNumber* t_number;
                t_number = va_arg(p_args, NSNumber *);
                t_error = (OXTError) LCValueStore(t_argv[i], kLCValueOptionAsObjcNumber, &t_number);
			}
			break;
				
			case 'S': // NSString*
			{
				NSString *t_string;
				t_string = va_arg(p_args, NSString *);
				t_error = (OXTError) LCValueStore(t_argv[i], kLCValueOptionAsObjcString, &t_string);
			}
			break;
				
			case 'D': // NSData*
			{
				NSData *t_data;
				t_data = va_arg(p_args, NSData *);
				t_error = (OXTError) LCValueStore(t_argv[i], kLCValueOptionAsObjcData, &t_data);
			}
			break;
                
            case 'A': // NSArray *
            {
                NSArray * t_array;
                t_array = va_arg(p_args, NSArray *);
                t_error = (OXTError) LCValueStore(t_argv[i], kLCValueOptionAsObjcArray, &t_array);
            }
                break;
                
            case 'M': // NSDictionary *
            {
                NSDictionary * t_dictionary;
                t_dictionary = va_arg(p_args, NSDictionary *);
                t_error = (OXTError) LCValueStore(t_argv[i], kLCValueOptionAsObjcDictionary, &t_dictionary);
            }
                break;
#endif
		}
		
		// (After another error the argument is empty, and the message goes out. Only
		// that of the last argument is told)
		if (t_error == kOXTErrorOutOfMemory)
			break;
	}
	
	if (t_error == kOXTErrorNone)
	{
		r_argv = t_argv;
		r_argc = t_argc;
	}
	else
		LCArgumentsDestroy(t_argv, t_argc);
	
	return t_error;
}		
	
struct LCObjectPostV_event
{
	OXTObjectRef object;
	char *message;
	OXTVariableRef *argv;
	uint32_t argc;
};

struct LCObjectPostV_context
{
	OXTObjectRef object;
	const char *message;
	const char *signature;
	va_list args;
	LCError result;
};

static void LCObjectPostV_dispatch(void *p_context, int p_flags)
{
	LCObjectPostV_event *event;
	event = (LCObjectPostV_event *)p_context;
	if ((p_flags & 1) == 0)
	{
		OXTDispatchStatus t_status;
		s_interface -> object_dispatch(event -> object, kOXTDispatchTypeCommand, event -> message, event -> argv, event -> argc, &t_status);
	}
	
	s_interface -> object_release(event -> object);
	free(event -> message);
	LCArgumentsDestroy(event -> argv, event -> argc);
	free(event);
}

static void LCObjectPostV_perform(void *p_context)
{
	LCObjectPostV_context *context;
	context = (LCObjectPostV_context *)p_context;
	
	OXTError t_error;
	t_error = kOXTErrorNone;
	
	OXTVariableRef *t_argv;
	uint32_t t_argc;
	t_argv = nil;
	t_argc = 0;
	if (t_error == kOXTErrorNone)
		t_error = LCArgumentsCreateV(context -> signature, context -> args, t_argv, t_argc);
	
	struct LCObjectPostV_event *t_event;
	t_event = nil;
	if (t_error == kOXTErrorNone)
	{
		t_event = (LCObjectPostV_event *)calloc(1, sizeof(LCObjectPostV_event));
		if (t_event == nil)
			t_error = kOXTErrorOutOfMemory;
	}
	
	if (t_error == kOXTErrorNone)
	{
		t_error = s_interface -> object_retain(context -> object);
		if (t_error == kOXTErrorNone)
			t_event -> object = context -> object;
	}
	
	if (t_error == kOXTErrorNone)
	{
		t_event -> message = strdup(context -> message);
		if (t_event -> message == nil)
			t_error = kOXTErrorOutOfMemory;
	}
	
	if (t_error == kOXTErrorNone)
	{
		t_event -> argc = t_argc;
		t_event -> argv = t_argv;
		t_error = s_interface -> engine_run_on_main_thread((void *)LCObjectPostV_dispatch, t_event, kOXTRunOnMainThreadPost | kOXTRunOnMainThreadRequired | kOXTRunOnMainThreadSafe | kOXTRunOnMainThreadDeferred);
	}
	
	if (t_error != kOXTErrorNone)
	{
		if (t_event != nil)
		{
			if (t_event -> object != nil)
				s_interface -> object_release(t_event -> object);
			free(t_event -> message);
			free(t_event);
		}
		LCArgumentsDestroy(t_argv, t_argc);
	}
	
	context -> result = (LCError)t_error;
}

LCError LCObjectPostV(LCObjectRef p_object, const char *p_message, const char *p_signature, va_list p_args)
{
	LCObjectPostV_context t_context;
	t_context . object = (OXTObjectRef)p_object;
	t_context . message = p_message;
	t_context . signature = p_signature;
    // SN-2015-01-28: [[ Bug 13781 ]] Use va_copy instead of assigning.
    va_copy(t_context . args, p_args);
    
	OXTError t_error;
	t_error = s_interface -> engine_run_on_main_thread((void *)LCObjectPostV_perform, &t_context, kOXTRunOnMainThreadSend | kOXTRunOnMainThreadOptional | kOXTRunOnMainThreadUnsafe | kOXTRunOnMainThreadImmediate);
    
    va_end(t_context . args);
	
	// (If it didn't get to run, there is no result)
	if (t_error != kOXTErrorNone)
		return (LCError)t_error;
	return t_context . result;
}

LCError LCObjectPost(LCObjectRef p_object, const char *p_message, const char *p_signature, ...)
{
	LCError t_error;
	
	va_list t_args;
	va_start(t_args, p_signature);
	t_error = LCObjectPostV(p_object, p_message, p_signature, t_args);
	va_end(t_args);
	
	return t_error;
}

LCError LCObjectSendV(LCObjectRef p_object, const char *p_message, const char *p_signature, va_list p_args)
{
	OXTError t_error;
	t_error = kOXTErrorNone;
	
	OXTVariableRef *t_argv;
	uint32_t t_argc;
	t_argv = nil;
	t_argc = 0;
	if (t_error == kOXTErrorNone)
		t_error = LCArgumentsCreateV(p_signature, p_args, t_argv, t_argc);
	
	if (t_error == kOXTErrorNone)
	{
		OXTDispatchStatus t_status;
		t_error = s_interface -> object_dispatch((OXTObjectRef)p_object, kOXTDispatchTypeCommand, p_message, t_argv, t_argc, &t_status);
		if (t_error == kOXTErrorNone)
		{
			switch(t_status)
			{
				case kOXTDispatchStatusError:
					t_error = kOXTErrorFailed;
					break;
				case kOXTDispatchStatusExit:
					t_error = kOXTErrorExited;
					break;
				case kOXTDispatchStatusAbort:
					t_error = kOXTErrorAborted;
					break;
				default:
					break;
			}
		}
	}
	
	LCArgumentsDestroy(t_argv, t_argc);
	
	return (LCError)t_error;
	
}

LCError LCObjectSend(LCObjectRef p_object, const char *p_message, const char *p_signature, ...)
{
	LCError t_error;
	
	va_list t_args;
	va_start(t_args, p_signature);
	t_error = LCObjectSendV(p_object, p_message, p_signature, t_args);
	va_end(t_args);
	
	return t_error;
}

LCError LCObjectGet(LCObjectRef p_object, unsigned int p_options, const char *p_name, const char *p_key, void *r_value)
{
	LCError t_error;
	t_error = kLCErrorNone;
	
	OXTVariableRef t_var;
	t_var = nil;
	if (t_error == kLCErrorNone)
		t_error = (LCError)OXTVariableCreate(&t_var);
	
	if (t_error == kLCErrorNone)
		t_error = (LCError)s_interface -> object_get((OXTObjectRef)p_object, p_options, p_name, p_key, t_var);
	
	if (t_error == kLCErrorNone)
		t_error = LCValueFetch(t_var, p_options, r_value);
	
	if (t_var != nil)
		OXTVariableRelease(t_var);
	
	return t_error;
}

LCError LCObjectSet(LCObjectRef p_object, unsigned int p_options, const char *p_name, const char *p_key, void *p_value)
{
	LCError t_error;
	t_error = kLCErrorNone;
		
	OXTVariableRef t_var;
	t_var = nil;
	if (t_error == kLCErrorNone)
		t_error = (LCError)OXTVariableCreate(&t_var);
	
	if (t_error == kLCErrorNone)
		t_error = LCValueStore(t_var, p_options, p_value);
	
	if (t_error == kLCErrorNone)
		t_error = (LCError)s_interface -> object_set((OXTObjectRef)p_object, p_options, p_name, p_key, t_var);
	
	if (t_var != nil)
		OXTVariableRelease(t_var);
	
	return t_error;
}

/////////

struct __LCWait
{
	unsigned int references;
	unsigned int options;
	bool running;
	bool broken;
#ifdef __WINDOWS__
	HANDLE lock;
#else
	pthread_mutex_t lock;
#endif
};

static void LCWaitLock(LCWaitRef p_wait)
{
#ifdef __WINDOWS__
	WaitForSingleObject(p_wait -> lock, INFINITE);
#else
	pthread_mutex_lock(&p_wait -> lock);
#endif
}

static void LCWaitUnlock(LCWaitRef p_wait)
{
#ifdef __WINDOWS__
	ReleaseMutex(p_wait -> lock);
#else
	pthread_mutex_unlock(&p_wait -> lock);
#endif
}
	
LCError LCWaitCreate(unsigned int p_options, LCWaitRef* r_wait)
{		
	LCWaitRef t_wait;
	t_wait = (LCWaitRef)malloc(sizeof(struct __LCWait));
	if (t_wait == nil)
		return (LCError)kOXTErrorOutOfMemory;
	
	t_wait -> references = 1;
	t_wait -> options = p_options;
	t_wait -> running = false;
	t_wait -> broken = false;
#ifdef __WINDOWS__
	t_wait -> lock = CreateMutex(NULL, FALSE, NULL);
#else
	pthread_mutex_init(&t_wait -> lock, nil);
#endif
	
	*r_wait = t_wait;
	
	return (LCError)kOXTErrorNone;
}

static void LCWaitDestroy(LCWaitRef p_wait)
{
#ifdef __WINDOWS__
	CloseHandle(p_wait -> lock);
#else
	pthread_mutex_destroy(&p_wait -> lock);
#endif
	free(p_wait);
}

LCError LCWaitRetain(LCWaitRef p_wait)
{
	if (p_wait == nil)
		return kLCErrorNoWait;
	
	LCWaitLock(p_wait);
	p_wait -> references += 1;
	LCWaitUnlock(p_wait);
	
	return kLCErrorNone;
}

LCError LCWaitRelease(LCWaitRef p_wait)
{
	if (p_wait == nil)
		return kLCErrorNoWait;
	
	// Once it is unlocked, another thread may release it too, which can be its end.
	bool t_is_last;
	LCWaitLock(p_wait);
	p_wait -> references -= 1;
	t_is_last = p_wait -> references == 0;
	LCWaitUnlock(p_wait);
	
	if (t_is_last)
		LCWaitDestroy(p_wait);
	
	return kLCErrorNone;
}

LCError LCWaitIsRunning(LCWaitRef p_wait, bool *r_running)
{
	if (p_wait == nil)
		return kLCErrorNoWait;
	
	LCWaitLock(p_wait);
	*r_running = p_wait -> running;
	LCWaitUnlock(p_wait);
	
	return kLCErrorNone;
}	

LCError LCWaitRun(LCWaitRef p_wait)
{
	if (p_wait == nil)
		return kLCErrorNoWait;
	
	if (p_wait -> running)
		return kLCErrorWaitRunning;
	
	LCWaitLock(p_wait);
	
	p_wait -> running = true;

	OXTError t_error;
	t_error = kOXTErrorNone;
	for(;;)
	{
		if (p_wait -> broken)
			break;
		
		LCWaitUnlock(p_wait);
		
		t_error = s_interface -> wait_run(nil, p_wait -> options & kLCWaitOptionDispatching);
		
		LCWaitLock(p_wait);
		
		if (t_error != kOXTErrorNone)
			break;
	}	

	p_wait -> running = false;
	
	LCWaitUnlock(p_wait);
	
	return (LCError)t_error;
}

static void LCWaitBreak_perform(void *context)
{
	s_interface -> wait_break(nil, 0);
}
	
LCError LCWaitBreak(LCWaitRef p_wait)
{
	if (p_wait == nil)
		return kLCErrorNoWait;
	
	LCWaitLock(p_wait);
	if (p_wait -> running && !p_wait -> broken)
	{
		p_wait -> broken = true;
		s_interface -> wait_break(nil, 0);
	}
	LCWaitUnlock(p_wait);
	
	return kLCErrorNone;
}

LCError LCWaitReset(LCWaitRef p_wait)
{
	if (p_wait == nil)
		return kLCErrorNoWait;
		
	if (p_wait -> running)
		return kLCErrorWaitRunning;
	
	LCWaitLock(p_wait);
	p_wait -> broken = false;
	LCWaitUnlock(p_wait);
	
	return (LCError)kOXTErrorNone;
}
	
/////////

// SN-2015-01-28: [[ Bug 13781 ]] Bitmap functions removed, as imagePixmapId and maskPixmapId
//  does not work reliably
    
/*
struct Mobile_Bitmap
{
	int width;
	int height;
	int stride;
	bool is_mono;
	void *data;
};

static LCError alloc_bitmap(int p_width, int p_height, bool p_is_mask, void*& r_bits, int& r_stride, int& r_handle)
{
	LCError t_error;
	t_error = kLCErrorNone;
	
	Mobile_Bitmap *t_bitmap;
	t_bitmap = nil;
	if (t_error == kLCErrorNone)
	{
		t_bitmap = (Mobile_Bitmap *)calloc(1, sizeof(Mobile_Bitmap));
		if (t_bitmap == nil)
			t_error = kLCErrorOutOfMemory;
	}
	
	if (t_error == kLCErrorNone)
	{
		t_bitmap -> width = p_width;
		t_bitmap -> height = p_height;
		t_bitmap -> stride = p_is_mask ? ((p_width + 31) & ~31) / 8 : p_width * 4;
		t_bitmap -> is_mono = p_is_mask;
	}
	
	if (t_error == kLCErrorNone)
	{
		t_bitmap -> data = calloc(1, t_bitmap -> stride * t_bitmap -> height);
		if (t_bitmap -> data == nil)
			t_error = kLCErrorOutOfMemory;
	}
	
	if (t_error == kLCErrorNone)
	{
		r_bits = t_bitmap -> data;
		r_stride = t_bitmap -> stride;
		r_handle = (int)t_bitmap;
	}
	else
	{
		if (t_bitmap != nil)
			free(t_bitmap -> data);
		free(t_bitmap);
	}
	
	return t_error;
}

static void free_bitmap(int handle)
{
	if (handle == 0)
		return;

	free(((Mobile_Bitmap *)handle) -> data);
	free((Mobile_Bitmap *)handle);
}

struct __LCImage
{
	LCObjectRef object;
	unsigned int options;
	
	int width;
	int height;
	
	void *bitmap_data;
	int bitmap_stride;
	int bitmap_handle;
	
	void *mask_bitmap_data;
	int mask_bitmap_stride;
	int mask_bitmap_handle;
};

LCError LCImageAttach(LCObjectRef p_object, unsigned int p_options, LCImageRef *r_image)
{		
	if (p_object == nil)
		return kLCErrorNoObject;
	
	LCError t_error;
	t_error = kLCErrorNone;
	
	// MERG-2013-06-14: [[ Bug ]] Make sure 'name' is initialized to nil.
	char *t_name;
	t_name = nil;
	if (t_error == kLCErrorNone)
		t_error = LCObjectGet(p_object, kLCValueOptionAsCString, "name", nil, &t_name);
	
	if (t_error == kLCErrorNone && strncmp(t_name, "image ", 6) != 0)
		t_error = kLCErrorNotAnImageObject;
	
	int t_width, t_height;
	if (t_error == kLCErrorNone)
		t_error = LCObjectGet(p_object, kLCValueOptionAsInteger, "width", nil, &t_width);
	if (t_error == kLCErrorNone)
		t_error = LCObjectGet(p_object, kLCValueOptionAsInteger, "height", nil, &t_height);
	
	struct __LCImage *t_image;
	t_image = nil;
	if (t_error == kLCErrorNone)
	{
		t_image = (struct __LCImage *)calloc(1, sizeof(struct __LCImage));
		if (t_image == nil)
			t_error = kLCErrorOutOfMemory;
	}
	
	if (t_error == kLCErrorNone)
		t_error = alloc_bitmap(t_width, t_height, false, t_image -> bitmap_data, t_image -> bitmap_stride, t_image -> bitmap_handle);
	
	if (t_error == kLCErrorNone && (p_options & kLCImageOptionMasked) != 0)
		t_error = alloc_bitmap(t_width, t_height, true, t_image -> mask_bitmap_data, t_image -> mask_bitmap_stride, t_image -> mask_bitmap_handle);

	bool t_set_image_pixmap;
	t_set_image_pixmap = false;
	if (t_error == kLCErrorNone)
	{
		t_error = LCObjectSet(p_object, kLCValueOptionAsInteger, "imagePixmapId", nil, &t_image -> bitmap_handle);
		if (t_error == kLCErrorNone)
			t_set_image_pixmap = true;
	}
	
	bool t_set_mask_pixmap;
	t_set_mask_pixmap = false;
	if (t_error == kLCErrorNone && (p_options & kLCImageOptionMasked) != 0)
	{
		t_error = LCObjectSet(p_object, kLCValueOptionAsInteger, "maskPixmapId", nil, &t_image -> mask_bitmap_handle);
		if (t_error == kLCErrorNone)
			t_set_mask_pixmap = true;
	}
	
	if (t_error == kLCErrorNone)
	{
		t_image -> width = t_width;
		t_image -> height = t_height;
		t_image -> options = p_options;
		t_image -> object = p_object;
		LCObjectRetain(t_image -> object);
		*r_image = t_image;
	}
	else
	{
		const char *t_nil;
		t_nil = "";
		if (t_set_mask_pixmap)
			LCObjectSet(p_object, kLCValueOptionAsCString, "maskPixmapId", nil, &t_nil);
		
		if (t_set_image_pixmap)
			LCObjectSet(p_object, kLCValueOptionAsCString, "imagePixmapId", nil, &t_nil);
		
		if (t_image != nil)
		{
			free_bitmap(t_image -> mask_bitmap_handle);
			free_bitmap(t_image -> bitmap_handle);
			free(t_image);
		}
	}
	
	free(t_name);
	
	return t_error;
}

LCError LCImageDetach(LCImageRef p_image)
{
	if (p_image == nil)
		return kLCErrorNoImage;
	
	const char *t_nil;
	t_nil = "";
	if (p_image -> mask_bitmap_handle != 0)
	{
		LCObjectSet(p_image -> object, kLCValueOptionAsCString, "maskPixmapId", nil, &t_nil);
		free_bitmap(p_image -> mask_bitmap_handle);
	}
		
	LCObjectSet(p_image -> object, kLCValueOptionAsCString, "imagePixmapId", nil, &t_nil);
	free_bitmap(p_image -> bitmap_handle);
	
	LCObjectRelease(p_image -> object);
	
	free(p_image);
		
	return kLCErrorNone;
}

LCError LCImageDescribe(LCImageRef p_image, LCImageRaster *r_raster)
{
	if (p_image == nil)
		return kLCErrorNoImage;
	
	r_raster -> format = kLCImageRasterFormat_RGBx_8888;
	r_raster -> width = p_image -> width;
	r_raster -> height = p_image -> height;
	r_raster -> stride = p_image -> bitmap_stride;
	r_raster -> data = p_image -> bitmap_data;
	
	return kLCErrorNone;
}

LCError LCImageDescribeMask(LCImageRef p_image, LCImageRaster *r_raster)
{
	if (p_image == nil)
		return kLCErrorNoImage;
	
	if (p_image -> mask_bitmap_handle == 0)
		return kLCErrorMaskNotAttached;
	
	r_raster -> format = kLCImageRasterFormat_G_1;
	r_raster -> width = p_image -> width;
	r_raster -> height = p_image -> height;
	r_raster -> stride = p_image -> mask_bitmap_stride;
	r_raster -> data = p_image -> mask_bitmap_data;
	
	return kLCErrorNone;
}

LCError LCImageUpdate(LCImageRef p_image)
{
	if (p_image == nil)
		return kLCErrorNoImage;
	
	return (LCError)s_interface -> object_update((OXTObjectRef)p_image -> object, 0, nil);
}

LCError LCImageUpdateRect(LCImageRef p_image, int p_left, int p_top, int p_right, int p_bottom)
{
	if (p_image == nil)
		return kLCErrorNoImage;
	
	int t_rect[4];
	t_rect[0] = p_left;
	t_rect[1] = p_top;
	t_rect[2] = p_right;
	t_rect[3] = p_bottom;
	
	return (LCError)s_interface -> object_update((OXTObjectRef)p_image -> object, kOXTExternalObjectUpdateOptionRect, t_rect);
}
*/

/////////

LCError LCRunOnSystemThread(LCRunOnSystemThreadCallback p_callback, void *p_context)
{
	if (s_interface -> version >= 4)
		return (LCError)s_interface -> engine_run_on_main_thread((void *)p_callback, p_context, kOXTRunOnMainThreadJumpToUI);
	
	p_callback(p_context);
	
	return kLCErrorNone;
}

LCError LCRunOnMainThread(unsigned int p_options, LCRunOnMainThreadCallback p_callback, void *p_context)
{
	return (LCError)s_interface -> engine_run_on_main_thread((void *)p_callback, p_context, p_options | kOXTRunOnMainThreadOptional | kOXTRunOnMainThreadUnsafe | kOXTRunOnMainThreadImmediate);
}

LCError LCPostOnMainThread(unsigned int p_options, LCPostOnMainThreadCallback p_callback, void *p_context)
{
	return (LCError)s_interface -> engine_run_on_main_thread((void *)p_callback, p_context, kOXTRunOnMainThreadPost | kOXTRunOnMainThreadRequired | kOXTRunOnMainThreadSafe | kOXTRunOnMainThreadDeferred);
}

#if defined(__OBJC__) && defined(__BLOCKS__)
static void LCRunBlockOnSystemThreadCallback(void *p_context)
{
	void (^t_callback)(void) = (void (^)(void))p_context;
	t_callback();
}

LCError LCRunBlockOnSystemThread(void (^p_callback)(void))
{
	if (s_interface -> version >= 4)
		return (LCError)s_interface -> engine_run_on_main_thread((void *)LCRunBlockOnSystemThreadCallback, p_callback, kOXTRunOnMainThreadJumpToUI);
		
	p_callback();
	
	return kLCErrorNone;
}
#endif
	
/////////
    
LCError LCInterfaceQueryViewScale(double* r_scale)
{
    return (LCError)s_interface -> interface_query(kOXTExternalInterfaceQueryViewScale, r_scale);
}
    
#if TARGET_OS_IPHONE
	
#import <UIKit/UIKit.h>

LCError LCInterfaceQueryView(UIView** r_view)
{
	return (LCError)s_interface -> interface_query(kOXTExternalInterfaceQueryView, r_view);
}

LCError LCInterfaceQueryViewController(UIViewController** r_controller)
{
	return (LCError)s_interface -> interface_query(kOXTExternalInterfaceQueryViewController, r_controller);
}
	
LCError LCInterfacePresentModalViewController(UIViewController *p_controller, bool p_animated)
{
	UIViewController *t_controller;
	LCInterfaceQueryViewController(&t_controller);
	if (s_interface -> version < 4)
		[t_controller presentModalViewController: p_controller animated: p_animated ? YES : NO];
	else
	{
		LCRunBlockOnSystemThread(^(void) {
			[t_controller presentModalViewController: p_controller animated: p_animated ? YES : NO];
		});
	}
	return kLCErrorNone;
}

static void perform_DismissBreak(CFRunLoopTimerRef p_timer, void *p_info)
{
	s_interface -> wait_break(nil, 0);
}

LCError LCInterfaceDismissModalViewController(UIViewController *p_controller, bool p_animated)
{
	UIViewController *t_controller;
	LCInterfaceQueryViewController(&t_controller);

	if (s_interface -> version < 4)
		[p_controller dismissModalViewControllerAnimated: p_animated ? YES : NO];
	else
	{
		LCRunBlockOnSystemThread(^(void) {
			[p_controller dismissModalViewControllerAnimated: p_animated ? YES : NO];
		});
	}
	
	CFRunLoopTimerContext t_timer_context;
	t_timer_context . version = 0;
	t_timer_context . info = p_controller;
	t_timer_context . retain = NULL;
	t_timer_context . release = NULL;
	t_timer_context . copyDescription = NULL;

	CFRunLoopTimerRef t_timer;
	t_timer = CFRunLoopTimerCreate(NULL, CFAbsoluteTimeGetCurrent() + 0.01, 0.01, 0, 0, perform_DismissBreak, &t_timer_context);
	CFRunLoopAddTimer(CFRunLoopGetMain(), t_timer, kCFRunLoopCommonModes);
	for(;;)
	{
		s_interface -> wait_run(nil, 0);
		if ([p_controller parentViewController] == nil)
			break;
	}
	
	CFRunLoopRemoveTimer(CFRunLoopGetMain(), t_timer, kCFRunLoopCommonModes);
	CFRunLoopTimerInvalidate(t_timer);
	CFRelease(t_timer);

	return kLCErrorNone;
}
	
#endif
    
/////////

LCError LCLicenseCheckEdition(unsigned int p_min_version)
{
    // If the external requires license calls, then abort if the engine is too
    // old.
    if (s_interface -> version < 7)
	{
        // Make sure we use the legacy context query API as older engines
        // don't have the new one.
		bool t_has_license_check;
		if (s_interface -> context_query_legacy(kOXTExternalContextVarHasLicenseCheck, &t_has_license_check) != kOXTErrorNone ||
			t_has_license_check == false)
			return kLCErrorUnlicensed;
	}
	
    return (LCError)s_interface -> license_check_edition(0, p_min_version);
}
    
END_EXTERN_C

////////////////////////////////////////////////////////////////////////////////

static char *s_error = nil;

extern "C"
{

void LCExceptionRaise(const char *p_format, ...)
{
	va_list args;
	int length;
	va_start(args, p_format);
	length = vsnprintf(nil, 0, p_format, args);
	va_end(args);
	
	free(s_error);
	s_error = (char *)malloc(length+1);
	if (s_error == nil)
		return;
	
	va_start(args, p_format);
	vsnprintf(s_error, length + 1, p_format, args);
	va_end(args);
	
	return;
}

}

static void error__clear(void)
{
	free(s_error);
	s_error = nil;
}

static bool error__catch(void)
{
	return s_error == nil;
}

static bool error__raise(const char *message)
{
	free(s_error);
	s_error = strdup(message);
	return false;
}

static bool error__format(const char *format, ...)
{
	va_list args;
	int length;
	va_start(args, format);
	length = vsnprintf(nil, 0, format, args);
	va_end(args);
	
	free(s_error);
	s_error = (char *)malloc(length + 1);
	if (s_error == nil)
		return false;
	
	va_start(args, format);
	vsnprintf(s_error, length + 1, format, args);
	va_end(args);
	
	return false;
}

static bool error__unknown(void)
{
	error__raise("uncaught c++ exception");
	return false;
}

static bool error__out_of_memory(void)
{
	error__format("out of memory");
	return false;
}

static bool error__bad_enum_element(const char *arg, const char *element)
{
	error__format("unknown enum element passed to parameter '%s'", arg);
	return false;
}

static bool error__bad_out_parameter(const char *arg)
{
	error__format("parameter '%s' is not a variable", arg);
	return false;
}

static bool error__bad_string_conversion(void)
{
	error__format("string conversion failed");
	return false;
}

static bool error__bad_api_call(LCError err)
{
	error__format("internal api error (%d)", err);
	return false;
}

static bool error__report(OXTVariableRef result)
{
	const char *error;
	if (s_error != nil)
		error = s_error;
	else
		error = "unknown error";
	OXTVariableStore(result, kOXTOptionAsCString, &error);
	free(s_error);
	s_error = nil;
	return false;
}

static bool error__report_bad_parameter_count(OXTVariableRef result)
{
	const char *msg = "invalid number of parameters";
	OXTVariableStore(result, kOXTOptionAsCString, &msg);
	return false;
}

static bool error__report_not_supported(OXTVariableRef result)
{
	const char *msg = "not supported";
	OXTVariableStore(result, kOXTOptionAsCString, &msg);
	return false;
}

////////////////////////////////////////////////////////////////////////////////

static bool default__cstring(const char *arg, char*& r_value)
{
	char *t_arg_copy;
	t_arg_copy = strdup(arg);
	if (t_arg_copy != nil)
	{
		r_value = t_arg_copy;
		return true;
	}
	return error__out_of_memory();
}

////////////////////////////////////////////////////////////////////////////////

static bool fetch__report_error(LCError err, const char *arg)
{
	if (err == kLCErrorOutOfMemory)
		return error__out_of_memory();
	if (err == kLCErrorNotABoolean)
		return error__format("parameter '%s' is not a boolean", arg);
	if (err == kLCErrorNotAString)
		return error__format("parameter '%s' is not a string", arg);
	if (err == kLCErrorNotABinaryString)
		return error__format("parameter '%s' is not a binary string", arg);
	if (err == kLCErrorNotAnInteger)
		return error__format("parameter '%s' is not an integer", arg);
	if (err == kLCErrorNotANumber)
		return error__format("parameter '%s' is not a number", arg);
	if (err == kLCErrorNumberTooBig)
		return error__format("parameter '%s' is too big", arg);
	if (err == kLCErrorNotASequence)
		return error__format("parameter '%s' is not a sequence", arg);
	if (err == kLCErrorNotAnArray)
		return error__format("parameter '%s' is not an array", arg);
	return error__bad_api_call(err);
}

static bool fetch__bool(const char *arg, OXTVariableRef var, bool& r_value)
{
	LCError err;
	err = LCValueFetch(var, kLCValueOptionAsBoolean, &r_value);
	if (err == kLCErrorNone)
		return true;
	return fetch__report_error(err, arg);
}

static bool fetch__cstring(const char *arg, OXTVariableRef var, char*& r_value)
{
    LCError err;
    err = LCValueFetch(var, kLCValueOptionAsCString, &r_value);
    if (err == kLCErrorNone)
        return true;
    return fetch__report_error(err, arg);
}

static bool fetch__utf8cstring(const char *arg, OXTVariableRef var, char*& r_value)
{
    LCError err;
    err = LCValueFetch(var, kLCValueOptionAsUTF8CString, &r_value);
    if (err == kLCErrorNone)
        return true;
    return fetch__report_error(err, arg);
}

static bool fetch__utf16cstring(const char *arg, OXTVariableRef var, char*& r_value)
{
    LCError err;
    err = LCValueFetch(var, kLCValueOptionAsUTF16CString, &r_value);
    if (err == kLCErrorNone)
        return true;
    return fetch__report_error(err, arg);
}

static bool fetch__cdata(const char *arg, OXTVariableRef var, LCBytes& r_value)
{
	LCError err;
	err = LCValueFetch(var, kLCValueOptionAsCData, &r_value);
	if (err == kLCErrorNone)
		return true;
	return fetch__report_error(err, arg);
}

static bool fetch__utf8cdata(const char *arg, OXTVariableRef var, LCBytes& r_value)
{
    LCError err;
    err = LCValueFetch(var, kLCValueOptionAsUTF8CData, &r_value);
    if (err == kLCErrorNone)
        return true;
    return fetch__report_error(err, arg);
}

static bool fetch__utf16cdata(const char *arg, OXTVariableRef var, LCBytes& r_value)
{
    LCError err;
    err = LCValueFetch(var, kLCValueOptionAsUTF16CData, &r_value);
    if (err == kLCErrorNone)
        return true;
    return fetch__report_error(err, arg);
}

static bool fetch__int(const char *arg, OXTVariableRef var, int& r_value)
{
	LCError err;
	err = LCValueFetch(var, kLCValueOptionAsInteger, &r_value);
	if (err == kLCErrorNone)
		return true;
	return fetch__report_error(err, arg);
}

static bool fetch__double(const char *arg, OXTVariableRef var, double& r_value)
{
	LCError err;
	err = LCValueFetch(var, kLCValueOptionAsReal, &r_value);
	if (err == kLCErrorNone)
		return true;
	return fetch__report_error(err, arg);
}

static bool fetch__lc_array(const char *arg, OXTVariableRef var, LCArrayRef& r_array)
{
	LCError err;
	err = LCValueFetch(var, kLCValueOptionAsLCArray, &r_array);
	if (err == kLCErrorNone)
		return true;
	return fetch__report_error(err, arg);
}

#ifdef __OBJC__
static bool fetch__objc_string(const char *arg, OXTVariableRef var, NSString*& r_string)
{
	LCError err;
	err = LCValueFetch(var, kLCValueOptionAsObjcString, &r_string);
	if (err == kLCErrorNone)
		return true;
	return fetch__report_error(err, arg);
}

static bool fetch__objc_number(const char *arg, OXTVariableRef var, NSNumber*& r_number)
{
	LCError err;
	err = LCValueFetch(var, kLCValueOptionAsObjcNumber, &r_number);
	if (err == kLCErrorNone)
		return true;
	return fetch__report_error(err, arg);
}

static bool fetch__objc_data(const char *arg, OXTVariableRef var, NSData*& r_data)
{
	LCError err;
	err = LCValueFetch(var, kLCValueOptionAsObjcData, &r_data);
	if (err == kLCErrorNone)
		return true;
	return fetch__report_error(err, arg);
}

static bool fetch__objc_array(const char *arg, OXTVariableRef var, NSArray*& r_array)
{
	LCError err;
    if (s_interface -> version < 6)
        err = LCValueArrayToObjcArray(var, r_array);
    else
        err = LCValueFetch(var, kLCValueOptionAsObjcArray, &r_array);
	if (err == kLCErrorNone)
		return true;
	return fetch__report_error(err, arg);
}

static bool fetch__objc_dictionary(const char *arg, OXTVariableRef var, NSDictionary*& r_dictionary)
{
    LCError err;
    if (s_interface -> version < 6)
        err = LCValueArrayToObjcDictionary(var, r_dictionary);
    else
        err = LCValueFetch(var, kLCValueOptionAsObjcDictionary, &r_dictionary);
	if (err == kLCErrorNone)
		return true;
	return fetch__report_error(err, arg);
}
#endif

////////////////////////////////////////////////////////////////////////////////

static bool store__report_error(LCError err)
{
	if (err == kLCErrorOutOfMemory)
		return error__out_of_memory();
	if (err == kLCErrorCannotEncodeCString)
		return error__bad_string_conversion();
	return error__bad_api_call(err);
}

static bool store__int(OXTVariableRef var, int value)
{
	LCError err;
	err = LCValueStore(var, kLCValueOptionAsInteger, &value);
	if (err == kLCErrorNone)
		return true;
	return store__report_error(err);
}

static bool store__double(OXTVariableRef var, double value)
{
	LCError err;
	err = LCValueStore(var, kLCValueOptionAsReal, &value);
	if (err == kLCErrorNone)
		return true;
	return store__report_error(err);
}

static bool store__bool(OXTVariableRef var, bool value)
{
	LCError err;
	err = LCValueStore(var, kLCValueOptionAsBoolean, &value);
	if (err == kLCErrorNone)
		return true;
	return store__report_error(err);
}
    
static bool store__cstring(OXTVariableRef var, const char* value)
{
    LCError err;
    err = LCValueStore(var, kLCValueOptionAsCString, &value);
    if (err == kLCErrorNone)
        return true;
    return store__report_error(err);
}

static bool store__cdata(OXTVariableRef var, LCBytes value)
{
    LCError err;
    err = LCValueStore(var, kLCValueOptionAsCData, &value);
    if (err == kLCErrorNone)
        return true;
    return store__report_error(err);
}

static bool store__utf8cstring(OXTVariableRef var, const char* value)
{
    LCError err;
    err = LCValueStore(var, kLCValueOptionAsUTF8CString, &value);
    if (err == kLCErrorNone)
        return true;
    return store__report_error(err);
}

static bool store__utf8cdata(OXTVariableRef var, LCBytes value)
{
    LCError err;
    err = LCValueStore(var, kLCValueOptionAsUTF8CData, &value);
    if (err == kLCErrorNone)
        return true;
    return store__report_error(err);
}

static bool store__utf16cstring(OXTVariableRef var, const char* value)
{
    LCError err;
    err = LCValueStore(var, kLCValueOptionAsUTF16CString, &value);
    if (err == kLCErrorNone)
        return true;
    return store__report_error(err);
}

static bool store__utf16cdata(OXTVariableRef var, LCBytes value)
{
    LCError err;
    err = LCValueStore(var, kLCValueOptionAsUTF16CData, &value);
    if (err == kLCErrorNone)
        return true;
    return store__report_error(err);
}

static bool store__lc_array(OXTVariableRef var, LCArrayRef value)
{
	LCError err;
	err = LCValueStore(var, kLCValueOptionAsLCArray, &value);
	if (err == kLCErrorNone)
		return true;
	return store__report_error(err);
}

#ifdef __OBJC__
static bool store__objc_string(OXTVariableRef var, NSString* value)
{
	LCError err;
	err = LCValueStore(var, kLCValueOptionAsObjcString, &value);
	if (err == kLCErrorNone)
		return true;
	return store__report_error(err);
}

static bool store__objc_number(OXTVariableRef var, NSNumber* value)
{
	LCError err;
	err = LCValueStore(var, kLCValueOptionAsObjcNumber, &value);
	if (err == kLCErrorNone)
		return true;
	return store__report_error(err);
}

static bool store__objc_data(OXTVariableRef var, NSData* value)
{
	LCError err;
	err = LCValueStore(var, kLCValueOptionAsObjcData, &value);
	if (err == kLCErrorNone)
		return true;
	return store__report_error(err);
}

static bool store__objc_array(OXTVariableRef var, NSArray* value)
{
	LCError err;
    if (s_interface -> version < 6)
        err = LCValueArrayFromObjcArray(var, value);
    else
        err = LCValueStore(var, kLCValueOptionAsObjcArray, &value);
	if (err == kLCErrorNone)
		return true;
	return store__report_error(err);
}

static bool store__objc_dictionary(OXTVariableRef var, NSDictionary* value)
{
    LCError err;
    if (s_interface -> version < 6)
        err = LCValueArrayFromObjcDictionary(var, value);
    else
        err = LCValueStore(var, kLCValueOptionAsObjcDictionary, &value);
    if (err == kLCErrorNone)
        return true;
    return store__report_error(err);
}
#endif

////////////////////////////////////////////////////////////////////////////////

static bool verify__out_parameter(const char *arg, OXTVariableRef var)
{
	LCError err;
	bool transient;
	err = (LCError)OXTVariableIsTransient(var, &transient);
	if (err == kLCErrorNone)
	{
		if (!transient)
			return true;
		else
			return error__bad_out_parameter(arg);
	}
	return error__bad_api_call(err);
}

////////////////////////////////////////////////////////////////////////////////

#ifdef __ANDROID__

#include <jni.h>
#include <android/log.h>

extern "C" JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM *vm, void *reserved) __attribute__((visibility("default")));

static JavaVM *s_java_vm = nil;
static JNIEnv *s_android_env = nil;
static JNIEnv *s_engine_env = nil;
static jclass s_java_class = nil;

//////////

enum JavaNativeType
{
	kJavaNativeTypeBoolean,
	kJavaNativeTypeInteger,
	kJavaNativeTypeDouble,
	kJavaNativeTypeString,
	kJavaNativeTypeData,
};

struct JavaNativeMapping
{
	JavaNativeType type;
	const char *class_name; 
	const char *method_name; 
	const char *method_sig; 
	jclass java_class; 
	jmethodID java_method; 
};

static JavaNativeMapping s_native_mappings[] =
{
	{ kJavaNativeTypeBoolean, "java/lang/Boolean", "booleanValue", "()Z", nil, nil },
	{ kJavaNativeTypeInteger, "java/lang/Integer", "intValue", "()I", nil, nil },
	{ kJavaNativeTypeDouble, "java/lang/Double", "doubleValue", "()D", nil, nil },
	{ kJavaNativeTypeString, "java/lang/String", nil, nil, nil, nil },
	{ kJavaNativeTypeData, "[B", nil, nil, nil, nil },
	{ kJavaNativeTypeData, "java/nio/ByteBuffer", "array", "()[B", nil, nil },
};

LCError LCAttachCurrentThread(void)
{
	JNIEnv *t_env;

	t_env = nil;
	if (s_java_vm -> AttachCurrentThread(&t_env, nil) < 0)
		return kLCErrorFailed;

	return kLCErrorNone;
}

LCError LCDetachCurrentThread(void)
{
	if (s_java_vm -> DetachCurrentThread() < 0)
		return kLCErrorFailed;

	return kLCErrorNone;
}

static bool java__initialize(JNIEnv *env)
{
	for(uint32_t i = 0; i < sizeof(s_native_mappings) / sizeof(s_native_mappings[0]); i++)
	{
		jclass t_class;
		t_class = env -> FindClass(s_native_mappings[i] . class_name);
		if (t_class == nil)
			return false;
		
		s_native_mappings[i] . java_class = (jclass)env -> NewGlobalRef(t_class);
		if (s_native_mappings[i] . java_class == nil)
			return false;
		
		if (s_native_mappings[i] . method_name != nil)
		{
			s_native_mappings[i] . java_method = env -> GetMethodID(t_class, s_native_mappings[i] . method_name, s_native_mappings[i] . method_sig);
			if (s_native_mappings[i] . java_method == nil)
				return false;
		}
		else
			s_native_mappings[i] . java_method = nil;
	}
	
	return true;
}
	
static void java__finalize(JNIEnv *env)
{
	for(uint32_t i = 0; i < sizeof(s_native_mappings) / sizeof(s_native_mappings[0]); i++)
		env -> DeleteGlobalRef(s_native_mappings[i] . java_class);
}
	
//////////
	
static jobject java__get_activity(void)
{
	jobject t_activity;
	t_activity = nil;
	s_interface -> interface_query(kOXTExternalInterfaceQueryActivity, &t_activity);
	return t_activity;
}

static jobject java__get_container(void)
{
	jobject t_activity;
	t_activity = nil;
	s_interface -> interface_query(kOXTExternalInterfaceQueryContainer, &t_activity);
	return t_activity;
}

static jobject java__get_engine(void)
{
	jobject t_activity;
	t_activity = nil;
	s_interface -> interface_query(kOXTExternalInterfaceQueryEngine, &t_activity);
	return t_activity;
}

//////////
// UTF-8 Modified uses CESU-8 encoding for surrogate pairs (http://en.wikipedia.org/wiki/CESU-8)
//  so that we need to decode/encode the UTF-8 string when interacting with the JNI engine

// We write the transcoding straight to the UTF-8 string
// and the index given is updated
static void cesu8_to_utf8(const char* x_cesu8, uint32_t& x_cesu8_index, char* x_utf8, uint32_t& x_utf8_index)
{
    const unsigned char *t_bytes;
    t_bytes = (const unsigned char *)x_cesu8 + x_cesu8_index;
    x_cesu8_index += 6;
    
    // We assume that the CESU-8 surrogate is valid and at least 6-byte long.
    //  We decode the UTF16 surrogate pair which is
    //  UTF-8 encoded and thus stored as:   1110xxxx 10xxxxxx 10xxxxxx 1110xxxx 10xxxxxx 10xxxxxx
    uint16_t t_surrogate_pair[2];
    t_surrogate_pair[0] = (uint16_t)((t_bytes[0] & 0x0f) << 12 | (t_bytes[1] & 0x3f) << 6 | (t_bytes[2] & 0x3f));
    t_surrogate_pair[1] = (uint16_t)((t_bytes[3] & 0x0f) << 12 | (t_bytes[4] & 0x3f) << 6 | (t_bytes[5] & 0x3f));
    
    // Convert the UTF16 surrogate to the initial codepoint
    uint32_t t_codepoint;
    t_codepoint = 0x10000 + ((t_surrogate_pair[0] & 0x3FF) << 10) + (t_surrogate_pair[1] & 0x3FF);
    
    // Now we can encode in UTF-8 the 4-byte codepoint
    //  being comprised between 0x10000 and 0x1FFFFF
    x_utf8[x_utf8_index++] = 0xf0 | (t_codepoint >> 18);          	// ........|...xxx..|........|........
    x_utf8[x_utf8_index++] = 0x80 | ((t_codepoint >> 12) & 0x3F);  	// ........|......xx|xxxx....|........
    x_utf8[x_utf8_index++] = 0x80 | ((t_codepoint >> 6) & 0x3F);   	// ........|........|....xxxx|xx......
    x_utf8[x_utf8_index++] = 0x80 | (t_codepoint & 0x3F);        	// ........|........|........|..xxxxxx
}
    
// We write the transcoding straight to the CESU-8 string
static void utf8_to_cesu8(const char* x_utf8, uint32_t& x_utf8_index, char* x_cesu8, uint32_t& x_cesu8_index)
{
    const unsigned char *t_bytes;
    t_bytes = (const unsigned char *)x_utf8 + x_utf8_index;
    x_utf8_index += 4;
    
    // We assume that the UTF-8 surrogate is correctly encoded on 4-bytes
    //  and thus that the pointer given has least 4 bytes following.
    //  The surrogate pair is encoded as 11110xxx 10xxxxxx 10xxxxxx 10xxxxxx
    uint32_t t_codepoint;
    t_codepoint = (t_bytes[0] & 0x07) << 18  //  ........|..xxx...|........|........
                | (t_bytes[1] & 0x3F) << 12  //  ........|......xx|xxxx....|........
                | (t_bytes[2] & 0x3F) << 6   //  ........|........|....xxxx|xx......
                | (t_bytes[3] & 0x3F);       //  ........|........|........|..xxxxxx
    
    // We need the UTF-16 surrogate pair
    uint16_t t_surrogate_pair[2] = {0, 0};
    t_surrogate_pair[0] = (((t_codepoint - 0x10000) & 0xFFC00) >> 10) + 0xD800;
    t_surrogate_pair[1] = (t_codepoint & 0x3FF) + 0xDC00;
    
    // We now encode the pair in UTF-8
    // We assume that r_cesu8 is 6-byte long
    // The pair is stored as 1110xxxx 10xxxxxx 10xxxxxx 1110xxxx 10xxxxxx 10xxxxx
    x_cesu8[x_cesu8_index++] = 0xe0 | ((t_surrogate_pair[0] & 0xf000) >> 12);   // xxxx....|........ ........|........ -> ....xxxx
    x_cesu8[x_cesu8_index++] = 0x80 | ((t_surrogate_pair[0] & 0x0f00) >> 6)     // ....xxxx|........ ........|........ -> ..xxxx..
                                    | ((t_surrogate_pair[0] & 0x00c0) >> 6);    // ........|xx...... ........|........ -> ......xx
    x_cesu8[x_cesu8_index++] = 0x80 | ((t_surrogate_pair[0] & 0x003f));         // ........|..xxxxxx ........|........ -> ..xxxxxx
    x_cesu8[x_cesu8_index++] = 0xe0 | ((t_surrogate_pair[1] & 0xf000) >> 12);   // ........|........ xxxx....|........ -> ....xxxx
    x_cesu8[x_cesu8_index++] = 0x80 | ((t_surrogate_pair[1] & 0x0f00) >> 6)     // ........|........ ....xxxx|........ -> ..xxxx..
                                    | ((t_surrogate_pair[1] & 0x00c0) >> 6);    // ........|........ ........|xx...... -> ......xx
    x_cesu8[x_cesu8_index++] = 0x80 | ((t_surrogate_pair[1] & 0x003f));         // ........|........ ........|..xxxxxx -> ..xxxxxx
}
    
// Are the next characters a surrogate pair of 6 bytes? (0xED starts others as well:
// the last letters of Korean)
static bool starts_cesu8_surrogate(const char *p_chars, uint32_t p_count)
{
    const unsigned char *t_bytes;
    t_bytes = (const unsigned char *)p_chars;
    return p_count >= 6 &&
            t_bytes[0] == 0xED && (t_bytes[1] & 0xF0) == 0xA0 &&
            t_bytes[3] == 0xED && (t_bytes[4] & 0xF0) == 0xB0;
}

static bool starts_utf8_surrogate(const char *p_chars, uint32_t p_count)
{
    return p_count >= 4 && ((unsigned char)p_chars[0] & 0xF8) == 0xF0;
}
    
//////////
    

static LCError java_from__cstring(JNIEnv *env, const char* p_value, jobject& r_value)
{
    LCError err;
    err = kLCErrorNone;
    
    size_t t_char_count;
    jchar *t_jchar_value;
    t_jchar_value = nil;
    if (err == kLCErrorNone)
    {
        t_char_count = strlen(p_value);
        t_jchar_value = (jchar *)malloc(sizeof(jchar) * t_char_count);
        if (t_jchar_value == nil)
            err = kLCErrorOutOfMemory;
    }
    
    if (err == kLCErrorNone)
    {
        for(uint32_t i = 0; i < t_char_count; i++)
            t_jchar_value[i] = (unsigned char)p_value[i];
    }
    
    jobject t_java_value;
    if (err == kLCErrorNone)
    {
        t_java_value = (jobject)env -> NewString(t_jchar_value, t_char_count);
        if (t_java_value == nil || env -> ExceptionOccurred() != nil)
        {
            env -> ExceptionClear();
            err = kLCErrorOutOfMemory;
        }
    }
    
    free(t_jchar_value);
    
    if (err == kLCErrorNone)
        r_value = t_java_value;
    
    return err;
}
    
// SN-2014-07-16: [[ ExternalsApiV6 ]] Added conversion methods
static LCError java_from__utf8cstring(JNIEnv *env, const char* p_value, jobject& r_value)
{
    LCError err;
    err = kLCErrorNone;
    
    uint32_t t_utf8_char_count;
    uint32_t t_cesu8_char_count;
    
    t_cesu8_char_count = 0;
    t_utf8_char_count = strlen(p_value);
    char *t_cesu8_chars;
    t_cesu8_chars = nil;
    
    jobject t_java_value;
    if (err == kLCErrorNone)
    {
        //  JNI uses UTF-8 Modified instead of UTF-8
        //  so we need to update all the surrogate pairs
        //  We first want the new size.        
        for (uint32_t i = 0; i < t_utf8_char_count; )
        {
            if (starts_utf8_surrogate(p_value + i, t_utf8_char_count - i))
            {
                t_cesu8_char_count += 6;
                i += 4;
            }
            else
            {
                ++i;
                ++t_cesu8_char_count;
            }
        }
        
        // NULL-terminated string
        t_cesu8_chars = (char*)malloc(t_cesu8_char_count + 1);
        
        if (t_cesu8_chars == nil)
            err = kLCErrorOutOfMemory;
    }
    
    if (err == kLCErrorNone)
    {
        // We now encode the UTF-8 string to UTF-8 Modified
        for (uint32_t cesu8_index = 0, utf8_index = 0; utf8_index < t_utf8_char_count; )
        {
            if (starts_utf8_surrogate(p_value + utf8_index, t_utf8_char_count - utf8_index))
                utf8_to_cesu8(p_value, utf8_index, t_cesu8_chars, cesu8_index);
            else
                t_cesu8_chars[cesu8_index++] = p_value[utf8_index++];
        }
        t_cesu8_chars[t_cesu8_char_count] = '\0';
        
        t_java_value = (jobject)env -> NewStringUTF(t_cesu8_chars);
        if (t_java_value == nil || env -> ExceptionOccurred() != nil)
        {
            env -> ExceptionClear();
            err = kLCErrorOutOfMemory;
        }
    }
    
    free(t_cesu8_chars);
    
    if (err == kLCErrorNone)
        r_value = t_java_value;
    
    return err;
}
    
static LCError java_from__utf16cstring(JNIEnv *env, const char* p_value, jobject& r_value)
{
    LCError err;
    err = kLCErrorNone;
    
    size_t t_char_count;
    uint16_t *t_unichar_value;
    t_unichar_value = (uint16_t*)p_value;
    
    t_char_count = 0;
    
    // We only need to find the length of the string, and pass it straight to NewString
    while(*t_unichar_value++ != 0)
        ++t_char_count;
    
    jobject t_java_value;
    if (err == kLCErrorNone)
    {
        t_java_value = (jobject)env -> NewString((jchar*)p_value, t_char_count);
        if (t_java_value == nil || env -> ExceptionOccurred() != nil)
        {
            env -> ExceptionClear();
            err = kLCErrorOutOfMemory;
        }
    }
    
    if (err == kLCErrorNone)
        r_value = t_java_value;
    
    return err;
}

static bool default__java_string(JNIEnv *env, const char *p_value, jobject& r_java_value)
{
    LCError err;
    err = kLCErrorNone;
    
    err = java_from__cstring(env, p_value, r_java_value);
    
    if (err == kLCErrorNone)
        return true;
    else
        return error__out_of_memory();
}
    
// SN-2014-07-17: [[ ExternalsApiV6 ]] Added Java string conversion
static bool fetch__java_string(JNIEnv *env, const char *arg, OXTVariableRef var, int p_value_as, jobject& r_value)
{
    LCError err;
    err = kLCErrorNone;
    
    if (p_value_as != kLCValueOptionAsCString
            && p_value_as != kLCValueOptionAsUTF8CString
            && p_value_as != kLCValueOptionAsUTF16CString)
        return false;
    
    char *t_cstring_value;
    t_cstring_value = nil;
    if (err == kLCErrorNone)
        err = LCValueFetch(var, p_value_as, &t_cstring_value);
    
    jobject t_java_value;
    t_java_value = nil;
    if (err == kLCErrorNone)
    {
        if (p_value_as == kLCValueOptionAsCString)
            err = java_from__cstring(env, t_cstring_value, t_java_value);
        else if (p_value_as == kLCValueOptionAsUTF8CString)
            err = java_from__utf8cstring(env, t_cstring_value, t_java_value);
        else
            err = java_from__utf16cstring(env, t_cstring_value, t_java_value);
    }
    
    free(t_cstring_value);
    
    if (err == kLCErrorNone)
    {
        r_value = t_java_value;
        return true;
    }
    
    return fetch__report_error(err, arg);
}
 
static bool fetch__java_cstring(JNIEnv *env, const char *arg, OXTVariableRef var, jobject& r_value)
{
    jobject t_return;
    bool t_success;
    
    t_success = fetch__java_string(env, arg, var, kLCValueOptionAsCString, t_return);
    
    if (t_success)
        r_value = t_return;
    
    return t_success;
}

static bool fetch__java_utf8cstring(JNIEnv *env, const char *arg, OXTVariableRef var, jobject& r_value)
{
    jobject t_return;
    bool t_success;
    
    t_success = fetch__java_string(env, arg, var, kLCValueOptionAsUTF8CString, t_return);
    
    if (t_success)
        r_value = t_return;
    
    return t_success;
}

static bool fetch__java_utf16cstring(JNIEnv *env, const char *arg, OXTVariableRef var, jobject& r_value)
{
    jobject t_return;
    bool t_success;
    
    t_success = fetch__java_string(env, arg, var, kLCValueOptionAsUTF16CString, t_return);
    
    if (t_success)
        r_value = t_return;
    
    return t_success;
}

// SN-2014-07-17: [[ ExternalsApiV6 ]] Added Java data conversion
static bool fetch__java_data(JNIEnv *env, const char *arg, OXTVariableRef var, int p_value_as, jobject& r_value)
{
	LCError err;
	err = kLCErrorNone;
    
    if (p_value_as != kLCValueOptionAsCData
            && p_value_as != kLCValueOptionAsUTF8CData
            && p_value_as != kLCValueOptionAsUTF16CData)
        return false;
	
	LCBytes t_cdata_value;
	t_cdata_value . buffer = nil;
	t_cdata_value . length = 0;
	if (err == kLCErrorNone)
		err = LCValueFetch(var, p_value_as, &t_cdata_value);
	
	jobject t_java_value;
	t_java_value = nil;
    // The UTF16 data carry the char count, not the byte length.
    int t_data_length;
    if (p_value_as == kLCValueOptionAsUTF16CData)
        t_data_length = 2 * t_cdata_value . length;
    else
        t_data_length = t_cdata_value . length;
    
	if (err == kLCErrorNone)
	{
		t_java_value = (jobject)env -> NewByteArray(t_data_length);
		if (t_java_value == nil || env -> ExceptionOccurred() != nil)
		{
			env -> ExceptionClear();
			err = kLCErrorOutOfMemory;
		}
	}
	
	if (err == kLCErrorNone)
	{
		env -> SetByteArrayRegion((jbyteArray)t_java_value, 0, t_data_length, (const jbyte *)t_cdata_value . buffer);
		if (env -> ExceptionOccurred() != nil)
		{
			env -> ExceptionClear();
			err = kLCErrorOutOfMemory;
		}
	}
	
	free(t_cdata_value . buffer);
	
	if (err == kLCErrorNone)
	{
		r_value = t_java_value;
		return true;
	}
	
	return fetch__report_error(err, arg);
}
    
static bool fetch__java_cdata(JNIEnv *env, const char *arg, OXTVariableRef var, jobject& r_value)
{
    jobject t_return;
    bool t_success;
    
    t_success = fetch__java_data(env, arg, var, kLCValueOptionAsCData, t_return);
    
    if (t_success)
        r_value = t_return;
    
    return t_success;
}
static bool fetch__java_utf8cdata(JNIEnv *env, const char *arg, OXTVariableRef var, jobject& r_value)
{
    jobject t_return;
    bool t_success;
    
    t_success = fetch__java_data(env, arg, var, kLCValueOptionAsUTF8CData, t_return);
    
    if (t_success)
        r_value = t_return;
    
    return t_success;
}
static bool fetch__java_utf16cdata(JNIEnv *env, const char *arg, OXTVariableRef var, jobject& r_value)
{
    jobject t_return;
    bool t_success;
    
    t_success = fetch__java_data(env, arg, var, kLCValueOptionAsUTF16CData, t_return);
    
    if (t_success)
        r_value = t_return;
    
    return t_success;
}

static LCError java_to__cstring(JNIEnv *env, jobject value, char*& r_cstring)
{
	LCError err;
	err = kLCErrorNone;
	
	const jchar *t_unichars;
	uint32_t t_unichar_count;
	t_unichars = 0;
	t_unichar_count = 0;
	if (err == kLCErrorNone)
	{
		t_unichars = env -> GetStringChars((jstring)value, nil);
		if (t_unichars == nil || env -> ExceptionOccurred() != nil)
		{
			env -> ExceptionClear();
			err = kLCErrorOutOfMemory;
		}
	}
	
	char *t_native_value;
	t_native_value = nil;
	if (err == kLCErrorNone)
	{
		t_unichar_count = env -> GetStringLength((jstring)value);
		t_native_value = (char *)malloc(t_unichar_count + 1);
		if (t_native_value == nil)
			err = kLCErrorOutOfMemory;
	}
	
	if (err == kLCErrorNone)
	{
		for(uint32_t i = 0; i < t_unichar_count; i++)
			t_native_value[i] = t_unichars[i] < 256 ? t_unichars[i] : '?';
		t_native_value[t_unichar_count] = 0;
	}

	if (err == kLCErrorNone)
		r_cstring = t_native_value;
	else
		free(t_native_value);

	if (t_unichars != nil)
		env -> ReleaseStringChars((jstring)value, t_unichars);

	return err;
}
    
// SN-2014-07-16: [[ ExternalsApiV6 ]] Added new conversion functions
static LCError java_to__utf8cstring(JNIEnv *env, jobject value, char*& r_cstring)
{
    // JNI uses UTF-8 Modified (http://en.wikipedia.org/wiki/UTF-8#Modified_UTF-8)
    //  but we don't expect any nil char returned for a string
    LCError err;
    err = kLCErrorNone;
    
    const char *t_cesu8_chars;
    uint32_t t_cesu8_char_count;
    
    t_cesu8_chars = nil;
    t_cesu8_char_count = 0;
    if (err == kLCErrorNone)
    {
        t_cesu8_chars = env -> GetStringUTFChars((jstring)value, nil);
        if (t_cesu8_chars == nil || env -> ExceptionOccurred() != nil)
        {
            env -> ExceptionClear();
            err = kLCErrorOutOfMemory;
        }
    }
    
    char *t_utf8_chars;
    uint32_t t_utf8_char_count;
    t_utf8_chars = nil;
    t_utf8_char_count = 0;
    
    if (err == kLCErrorNone)
    {
        t_cesu8_char_count = env -> GetStringUTFLength((jstring)value);
        
        // Mesure the string's length when encoded in UTF-8 (converting 6-byte long CESU-8 surrogate pairs
        //  to 4-byte long UTF-8 surrogate pairs
        for (uint32_t i = 0; i < t_cesu8_char_count; )
        {
            if (starts_cesu8_surrogate(t_cesu8_chars + i, t_cesu8_char_count - i))
            {
                t_utf8_char_count += 4;
                i += 6;
            }
            else
            {
                ++t_utf8_char_count;
                ++i;
            }
        }
        
        t_utf8_chars = (char *)malloc(t_utf8_char_count + 1);
        if (t_utf8_chars == nil)
            err = kLCErrorOutOfMemory;
    }
    
    if (err == kLCErrorNone)
    {
        // Convert the UTF-8 Modified to UTF-8
        for (uint32_t utf8_index = 0, cesu8_index = 0; cesu8_index < t_cesu8_char_count; )
        {
            if (starts_cesu8_surrogate(t_cesu8_chars + cesu8_index, t_cesu8_char_count - cesu8_index))
                cesu8_to_utf8(t_cesu8_chars, cesu8_index, t_utf8_chars, utf8_index);
            else
                t_utf8_chars[utf8_index++] = t_cesu8_chars[cesu8_index++];
        }
        t_utf8_chars[t_utf8_char_count] = '\0';
    }
    
    if (err == kLCErrorNone)
        r_cstring = t_utf8_chars;
    else
        free(t_utf8_chars);
    
    if (t_cesu8_chars != nil)
        env -> ReleaseStringUTFChars((jstring)value, t_cesu8_chars);
    
    return err;
}

static LCError java_to__utf16cstring(JNIEnv *env, jobject value, char*& r_cstring)
{
    LCError err;
    err = kLCErrorNone;
    
    const jchar *t_unichars;
    uint32_t t_unichar_count;
    t_unichars = 0;
    t_unichar_count = 0;
    if (err == kLCErrorNone)
    {
        t_unichars = env -> GetStringChars((jstring)value, nil);
        if (t_unichars == nil || env -> ExceptionOccurred() != nil)
        {
            env -> ExceptionClear();
            err = kLCErrorOutOfMemory;
        }
    }
    
    // GetStringChars returns a non nil-terminated string...
    jchar* t_terminated_unichars;
    t_terminated_unichars = nil;
    
    if (err == kLCErrorNone)
    {
        t_unichar_count = env -> GetStringLength((jstring)value);
        t_terminated_unichars = (jchar *)malloc((t_unichar_count + 1) * sizeof(jchar));
        
        if (t_terminated_unichars == nil)
            err = kLCErrorOutOfMemory;
        else
        {
            memcpy(t_terminated_unichars, t_unichars, t_unichar_count * sizeof(jchar));
            t_terminated_unichars[t_unichar_count] = '\0';
        }
    }
    
    if (err == kLCErrorNone)
        r_cstring = (char*)t_terminated_unichars;
    else
        free(t_terminated_unichars);
    
    if (t_unichars != nil)
        env -> ReleaseStringChars((jstring)value, t_unichars);
    
    return err;
}
    
// SN-2014-07-17: [[ ExternalsApiV6 ]] Updated unicode setter for data/string
static bool store__java_string(JNIEnv *env, OXTVariableRef var, int p_value_as, jobject value)
{
	LCError err;
	err = kLCErrorNone;
    
    if (p_value_as != kLCValueOptionAsCString
            && p_value_as != kLCValueOptionAsUTF8CString
            && p_value_as != kLCValueOptionAsUTF16CString)
        return false;
	
	// What is null in Java is empty.
	if (value == nil)
	{
		err = (LCError)OXTVariableClear(var);
		return err == kLCErrorNone || store__report_error(err);
	}
	
	char *t_native_value;
	t_native_value = nil;
	if (err == kLCErrorNone)
    {
        if (p_value_as == kLCValueOptionAsCString)
            err = java_to__cstring(env, value, t_native_value);
        else if (p_value_as == kLCValueOptionAsUTF8CString)
            err = java_to__utf8cstring(env, value, t_native_value);
        else
            err = java_to__utf16cstring(env, value, t_native_value);
    }
	
	if (err == kLCErrorNone)
		err = LCValueStore(var, p_value_as, &t_native_value);
		
	free(t_native_value);
		
	if (err == kLCErrorNone)
		return true;
		
	return store__report_error(err);
}
    
static bool store__java_cstring(JNIEnv *env, OXTVariableRef var, jobject value)
{
    return store__java_string(env, var, kLCValueOptionAsCString, value);
}

static bool store__java_utf8cstring(JNIEnv *env, OXTVariableRef var, jobject value)
{
    return store__java_string(env, var, kLCValueOptionAsUTF8CString, value);
}

static bool store__java_utf16cstring(JNIEnv *env, OXTVariableRef var, jobject value)
{
    return store__java_string(env, var, kLCValueOptionAsUTF16CString, value);
}

static bool store__java_data(JNIEnv *env, OXTVariableRef var, int p_value_as, jobject value)
{
	LCError err;
	err = kLCErrorNone;
    
    if (p_value_as != kLCValueOptionAsCData
            && p_value_as != kLCValueOptionAsUTF8CData
            && p_value_as != kLCValueOptionAsUTF16CData)
        return false;
	
	// What is null in Java is empty.
	if (value == nil)
	{
		err = (LCError)OXTVariableClear(var);
		return err == kLCErrorNone || store__report_error(err);
	}
	
	LCBytes t_native_value;
	t_native_value . buffer = nil;
	t_native_value . length = 0;
	if (err == kLCErrorNone)
	{
		t_native_value . buffer = env -> GetByteArrayElements((jbyteArray)value, nil);
		if (t_native_value . buffer == nil || env -> ExceptionOccurred() != nil)
		{
			env -> ExceptionClear();
			err = kLCErrorOutOfMemory;
		}
	}
	
	if (err == kLCErrorNone)
	{
		t_native_value . length = env -> GetArrayLength((jbyteArray)value);
        // SN-2014-07-17: [[ ExternalsApiV6 ]] UTF-16 data carry the char count, not the byte length
        if (p_value_as == kLCValueOptionAsUTF16CData)
            t_native_value . length /= 2;
		err = LCValueStore(var, p_value_as, &t_native_value);
	}
	
	if (t_native_value . buffer != nil)
		env -> ReleaseByteArrayElements((jbyteArray)value, (jbyte *)t_native_value . buffer, 0);
		
	if (err == kLCErrorNone)
		return true;
		
	return store__report_error(err);
}

static bool store__java_cdata(JNIEnv *env, OXTVariableRef var, jobject value)
{
    return store__java_data(env, var, kLCValueOptionAsCData, value);
}

static bool store__java_utf8cdata(JNIEnv *env, OXTVariableRef var, jobject value)
{
    return store__java_data(env, var, kLCValueOptionAsUTF8CData, value);
}

static bool store__java_utf16cdata(JNIEnv *env, OXTVariableRef var, jobject value)
{
    return store__java_data(env, var, kLCValueOptionAsUTF16CData, value);
}

static void free__java_string(JNIEnv *env, jobject value)
{
	env -> DeleteLocalRef(value);
}

static void free__java_data(JNIEnv *env, jobject value)
{
	env -> DeleteLocalRef(value);
}

//////////

// A text for the engine: an object's name, a message's name, or what a message carries.
// From version 6 on it reads them as UTF-8. (For null it is nil)
static LCError java_to__engine_cstring(JNIEnv *env, jobject value, char*& r_cstring)
{
	if (value == nil)
	{
		r_cstring = nil;
		return kLCErrorNone;
	}
	if (s_interface -> version < 6)
		return java_to__cstring(env, value, r_cstring);
	return java_to__utf8cstring(env, value, r_cstring);
}

static void java_lcapi__throw(JNIEnv *env, LCError p_error)
{
	// TODO
}
	
static jlong java_lcapi_ObjectResolve(JNIEnv *env, jobject chunk)
{
	LCError t_error;
	t_error = kLCErrorNone;
	
	char *t_chunk_cstring;
	t_chunk_cstring = nil;
	if (t_error == kLCErrorNone)
		t_error = java_to__engine_cstring(env, chunk, t_chunk_cstring);
	
	LCObjectRef t_object;
	t_object = nil;
	if (t_error == kLCErrorNone)
		t_error = LCObjectResolve(t_chunk_cstring, &t_object);
	
	free(t_chunk_cstring);

	if (t_error != kLCErrorNone)
	{
		java_lcapi__throw(env, t_error);
		return 0;
	}
	
	return (jlong)t_object;
}

static void java_lcapi_ObjectRetain(JNIEnv *env, jlong object)
{
	LCError t_error;
	t_error = LCObjectRetain((LCObjectRef)object);
	if (t_error != kLCErrorNone)
		java_lcapi__throw(env, t_error);
}

static void java_lcapi_ObjectRelease(JNIEnv *env, jlong object)
{
	LCError t_error;
	t_error = LCObjectRelease((LCObjectRef)object);
	if (t_error != kLCErrorNone)
	{
		java_lcapi__throw(env, t_error);
		return;
	}
}

static jboolean java_lcapi_ObjectExists(JNIEnv *env, jlong object)
{
	LCError t_error;
	bool t_exists;
	t_error = LCObjectExists((LCObjectRef)object, &t_exists);
	if (t_error != kLCErrorNone)
	{
		java_lcapi__throw(env, t_error);
		return false;
	}
	return t_exists;
}
	
static LCError java_lcapi_LCCreateArguments(JNIEnv *env, jobjectArray arguments, OXTVariableRef*& r_argv, uint32_t& r_argc)
{	
    LCError t_error;
    t_error = kLCErrorNone;
    
    uint32_t t_argc;
    t_argc = arguments != nil ? env->GetArrayLength(arguments) : 0;
    
    OXTVariableRef *t_argv;
    
    if (t_error == kLCErrorNone)
    {
        t_argv = nil;
        t_argv = (OXTVariableRef *)calloc(t_argc, sizeof(OXTVariableRef));
        if (t_argv == nil)
            return kLCErrorOutOfMemory;
    }

    for (uint32_t i = 0; i < t_argc; i++)
    {
		if (t_error == kLCErrorNone)
			t_error = (LCError)OXTVariableCreate(&t_argv[i]);
		
        jobject t_param;
        t_param = nil;
		if (t_error == kLCErrorNone)
        {
            t_param = env->GetObjectArrayElement(arguments, i);
            if (t_param == nil)
                t_error = kLCErrorFailed;
        }
                
        if (t_error == kLCErrorNone)
        {
			for(uint32_t j = 0; j < sizeof(s_native_mappings) / sizeof(s_native_mappings[0]); j++)
			{
				if (!env -> IsInstanceOf(t_param, s_native_mappings[j] . java_class) == JNI_TRUE)
					continue;
				
				JavaNativeMapping *t_mapping;
				t_mapping = &s_native_mappings[j];
				switch(t_mapping -> type)
				{
					case kJavaNativeTypeBoolean:
					{
						bool t_boolean;
						t_boolean = (bool)env -> CallBooleanMethod(t_param, t_mapping -> java_method);
						t_error = LCValueStore(t_argv[i], kLCValueOptionAsBoolean, &t_boolean);
					}
					break;
					case kJavaNativeTypeInteger:
					{
						int t_integer;
						t_integer = env -> CallIntMethod(t_param, t_mapping -> java_method);
						t_error = LCValueStore(t_argv[i], kLCValueOptionAsInteger, &t_integer);
					}
					break;
					case kJavaNativeTypeDouble:
					{
						double t_double;
						t_double = env -> CallDoubleMethod(t_param, t_mapping -> java_method);
						t_error = LCValueStore(t_argv[i], kLCValueOptionAsReal, &t_double);
					}
					break;
					case kJavaNativeTypeString:
					{
						jobject t_java_string;
						if (t_mapping -> java_method != nil)
							t_java_string = (jobject)env -> CallObjectMethod(t_param, t_mapping -> java_method);
						else
							t_java_string = t_param;
						
						char *t_cstring;
						t_cstring = nil;
						if (t_error == kLCErrorNone)
							t_error = java_to__engine_cstring(env, t_java_string, t_cstring);
						if (t_error == kLCErrorNone)
							t_error = LCValueStore(t_argv[i], s_interface -> version < 6 ? kLCValueOptionAsCString : kLCValueOptionAsUTF8CString, &t_cstring);
						free(t_cstring);
					}
					break;
					case kJavaNativeTypeData:
					{
						jobject t_java_data;
						if (t_mapping -> java_method != nil)
							t_java_data = (jobject)env -> CallObjectMethod(t_param, t_mapping -> java_method);
						else
							t_java_data = t_param;
						
						// (A buffer may have no array that it gives)
						if (t_java_data == nil || env -> ExceptionOccurred() != nil)
						{
							env -> ExceptionClear();
							t_error = kLCErrorFailed;
						}
						
						LCBytes t_cdata;
						t_cdata . buffer = nil;
						if (t_error == kLCErrorNone)
						{
							t_cdata . buffer = env -> GetByteArrayElements((jbyteArray)t_java_data, nil);
							if (t_cdata . buffer == nil)
							{
								env -> ExceptionClear();
								t_error = kLCErrorOutOfMemory;
							}
						}
						if (t_error == kLCErrorNone)
						{
							t_cdata . length = env -> GetArrayLength((jbyteArray)t_java_data);
							t_error = LCValueStore(t_argv[i], kLCValueOptionAsCData, &t_cdata);
							env -> ReleaseByteArrayElements((jbyteArray)t_java_data, (jbyte *)t_cdata . buffer, JNI_ABORT);
						}
					}
					break;
				}
			}
		}
	}
    
    if (t_error == kLCErrorNone)
    {
        r_argv = t_argv;
        r_argc = t_argc;
    }
    else
        LCArgumentsDestroy(t_argv, t_argc);

    return t_error;
}

static void java_lcapi_ObjectSend(JNIEnv *env, jlong object, jobject message, jobjectArray arguments)
{
	LCError t_error;
	t_error = kLCErrorNone;
	
	char *t_message_cstring;
	t_message_cstring = nil;
	if (t_error == kLCErrorNone)
		t_error = java_to__engine_cstring(env, message, t_message_cstring);

	OXTVariableRef *t_argv;
	uint32_t t_argc;
	t_argv = nil;
	t_argc = 0;
	if (t_error == kLCErrorNone)
		t_error = java_lcapi_LCCreateArguments(env, arguments, t_argv, t_argc);
	
	if (t_error == kLCErrorNone)
	{
		OXTDispatchStatus t_status;
		t_error = (LCError)s_interface -> object_dispatch((OXTObjectRef)object, kOXTDispatchTypeCommand, t_message_cstring, t_argv, t_argc, &t_status);
		if (t_error == kLCErrorNone)
		{
			switch(t_status)
			{
				case kOXTDispatchStatusError:
					t_error = kLCErrorFailed;
					break;
				case kOXTDispatchStatusExit:
					t_error = kLCErrorExited;
					break;
				case kOXTDispatchStatusAbort:
					t_error = kLCErrorAborted;
					break;
				default:
					break;
			}
		}
	}
	
	LCArgumentsDestroy(t_argv, t_argc);

	free(t_message_cstring);
	
	if (t_error != kLCErrorNone)
	{
		java_lcapi__throw(env, t_error);
		return;
	}
}

struct java_lcapi_LCObjectPost_context
{
    OXTObjectRef object;
    char *message;
    OXTVariableRef *argv;
	uint32_t argc;
    LCError result;
};

static void java_lcapi_ObjectPost_perform(void *p_context)
{
    java_lcapi_LCObjectPost_context *context;
	context = (java_lcapi_LCObjectPost_context *)p_context;
    
    LCError t_error;
    t_error = kLCErrorNone;
	
	struct LCObjectPostV_event *t_event;
	t_event = nil;
	if (t_error == kLCErrorNone)
	{
		t_event = (LCObjectPostV_event *)calloc(1, sizeof(LCObjectPostV_event));
		if (t_event == nil)
			t_error = kLCErrorOutOfMemory;
	}
	
	if (t_error == kLCErrorNone)
		t_error = (LCError)s_interface -> object_retain(context -> object);
	
	if (t_error == kLCErrorNone)
	{
		t_event -> object = context -> object;
		t_event -> message = context -> message;
		t_event -> argv = context -> argv;
		t_event -> argc = context -> argc;
		t_error = (LCError)s_interface -> engine_run_on_main_thread((void *)LCObjectPostV_dispatch, t_event, kOXTRunOnMainThreadPost | kOXTRunOnMainThreadRequired | kOXTRunOnMainThreadSafe | kOXTRunOnMainThreadDeferred);
	}
    
	// (What the event would have freed)
	if (t_error != kLCErrorNone)
	{
		if (t_event != nil && t_event -> object != nil)
			s_interface -> object_release(t_event -> object);
		free(context -> message);
		LCArgumentsDestroy(context -> argv, context -> argc);
		free(t_event);
	}

    context -> result = (LCError)t_error;
}

static void java_lcapi_ObjectPost(JNIEnv *env, jlong object, jobject message, jobjectArray arguments)
{
	LCError t_error;
    t_error = kLCErrorNone;
    
	// The cstring will be given to the perform method.
	char *t_message_cstring;
	t_message_cstring = nil;
	if (t_error == kLCErrorNone)
		t_error = java_to__engine_cstring(env, message, t_message_cstring);

	// Create the arguments array here to make sure we don't get JNI thread problems.
	// (this could be called from any thread, and we want to avoid having to make 
	//  globalref's to the arguments array). The arguments array will be freed
	// by the perform method (to stop threading problems engine-side).
	OXTVariableRef *t_argv;
	uint32_t t_argc;
	t_argv = nil;
	t_argc = 0;
	if (t_error == kLCErrorNone)
        t_error = java_lcapi_LCCreateArguments(env, arguments, t_argv, t_argc);
	
    struct java_lcapi_LCObjectPost_context t_context;
    t_context . object = (OXTObjectRef)object;
	t_context . message = t_message_cstring;
	t_context . argv = t_argv;
	t_context . argc = t_argc;
	if (t_error == kLCErrorNone)
		t_error = (LCError)s_interface -> engine_run_on_main_thread((void *)java_lcapi_ObjectPost_perform, &t_context, kOXTRunOnMainThreadSend | kOXTRunOnMainThreadOptional | kOXTRunOnMainThreadUnsafe | kOXTRunOnMainThreadImmediate);
    
    if (t_error == kLCErrorNone)
        t_error = t_context . result;
	else
	{
		// The perform method did not get to run, which would have freed them.
		free(t_message_cstring);
		LCArgumentsDestroy(t_argv, t_argc);
	}
	
	if (t_error != kLCErrorNone)
	{
		java_lcapi__throw(env, t_error);
		return;
	}	
}

static jlong java_lcapi_ContextMe(JNIEnv *env)
{
	LCError t_error;
	LCObjectRef t_me;
	t_error = LCContextMe(&t_me);
	if (t_error != kLCErrorNone)
	{
		java_lcapi__throw(env, t_error);
		return false;
	}
	return (jlong)t_me;
}

static jlong java_lcapi_ContextTarget(JNIEnv *env)
{
	LCError t_error;
	LCObjectRef t_target;
	t_error = LCContextTarget(&t_target);
	if (t_error != kLCErrorNone)
	{
		java_lcapi__throw(env, t_error);
		return false;
	}
	return (jlong)t_target;
}

static jobject java_lcapi_InterfaceQueryActivity(JNIEnv *env)
{
	return java__get_activity();
}
	
static jobject java_lcapi_InterfaceQueryContainer(JNIEnv *env)
{
	return java__get_container();
}

static jobject java_lcapi_InterfaceQueryEngine(JNIEnv *env)
{
	return java__get_engine();
}
    
static jdouble java_lcapi_InterfaceQueryViewScale(JNIEnv *env)
{
    LCError t_error;
    double t_scale;
    t_error = LCInterfaceQueryViewScale(&t_scale);
    if (t_error != kLCErrorNone)
    {
        java_lcapi__throw(env, t_error);
        return (jdouble)1.0;
    }
    return (jdouble)t_scale;
}

static void java_lcapi_RunOnSystemThread_callback(void *context)
{
	jclass t_class;
	t_class = s_android_env -> GetObjectClass((jobject)context);
	
	jmethodID t_method;
	t_method = s_android_env -> GetMethodID(t_class, "run", "()V");
	
	if (t_method != 0)
		s_android_env -> CallVoidMethod((jobject)context, t_method);
}		
	
static void java_lcapi_RunOnSystemThread(JNIEnv *env, jobject runnable)
{
	jobject t_global_runnable;
	t_global_runnable = env -> NewGlobalRef(runnable);
	if (t_global_runnable == nil)
	{
		java_lcapi__throw(env, runnable == nil ? kLCErrorFailed : kLCErrorOutOfMemory);
		return;
	}
	
	LCError t_error;
	t_error = LCRunOnSystemThread(java_lcapi_RunOnSystemThread_callback, t_global_runnable);
	env -> DeleteGlobalRef(t_global_runnable);
	
	if (t_error != kLCErrorNone)
		java_lcapi__throw(env, t_error);
}		

static jlong java_lcapi_WaitCreate(JNIEnv *env, jint options)
{
	LCError t_error;
	LCWaitRef t_wait;
	t_error = LCWaitCreate(options, &t_wait);
	if (t_error != kLCErrorNone)
	{
		java_lcapi__throw(env, t_error);
		return false;
	}
	return (jlong)t_wait;
}

static void java_lcapi_WaitRelease(JNIEnv *env, jlong wait)
{
	LCError t_error;
	t_error = LCWaitRelease((LCWaitRef)wait);
	if (t_error != kLCErrorNone)
	{
		java_lcapi__throw(env, t_error);
		return;
	}
}

static jboolean java_lcapi_WaitIsRunning(JNIEnv *env, jlong wait)
{
	LCError t_error;
	bool t_running;
	t_error = LCWaitIsRunning((LCWaitRef)wait, &t_running);
	if (t_error != kLCErrorNone)
	{
		java_lcapi__throw(env, t_error);
		return false;
	}
	return t_running;
}
	
static void java_lcapi_WaitRun(JNIEnv *env, jlong wait)
{
	LCError t_error;
	t_error = LCWaitRun((LCWaitRef)wait);
	if (t_error != kLCErrorNone)
	{
		java_lcapi__throw(env, t_error);
		return;
	}
}

static void java_lcapi_WaitReset(JNIEnv *env, jlong wait)
{
	LCError t_error;
	t_error = LCWaitReset((LCWaitRef)wait);
	if (t_error != kLCErrorNone)
	{
		java_lcapi__throw(env, t_error);
		return;
	}
}

static void java_lcapi_WaitBreak(JNIEnv *env, jlong wait)
{
	LCError t_error;
	t_error = LCWaitBreak((LCWaitRef)wait);
	if (t_error != kLCErrorNone)
	{
		java_lcapi__throw(env, t_error);
		return;
	}
}
	
#endif

////////////////////////////////////////////////////////////////////////////////
