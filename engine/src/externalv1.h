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

#ifndef __OXT_EXTERNALV1_H__
#define __OXT_EXTERNALV1_H__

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

////////////////////////////////////////////////////////////////////////////////

typedef class OXTExternalVariable *OXTExternalVariableRef;
typedef OXTObjectProxy<OXTObject>* OXTExternalObjectRef;

typedef void *OXTExternalVariableIteratorRef;
typedef uint32_t OXTExternalValueOptions;
typedef uint32_t OXTExternalRunOnMainThreadOptions;
typedef void (*OXTExternalThreadOptionalCallback)(void *state);
typedef void (*OXTExternalThreadRequiredCallback)(void *state, int flags);

// MW-2013-06-14: [[ ExternalsApiV5 ]] Update the interface version.
// MW-2014-06-26: [[ ExternalsApiV6 ]] Update the interface version for unicode changes.
// MW-2016-02-17: [[ ExternalsApiV7 ]] Update the interface version for license check.
#define kOXTExternalInterfaceVersion 7

enum
{
    // Post the callback and wait until the callback is invoked
    kOXTExternalRunOnMainThreadSend = 0 << 0,
    // Post the callback and return immediately
    kOXTExternalRunOnMainThreadPost = 1 << 0,
    // The callback does not have to be executed
    kOXTExternalRunOnMainThreadOptional = 0 << 1,
    // The callback has to be executed (changes signature)
    kOXTExternalRunOnMainThreadRequired = 1 << 1,
    // The callback should be invoked in a script-safe environment
    kOXTExternalRunOnMainThreadSafe = 0 << 2,
    // The callback should can be invoked in a non-script-safe environment
    kOXTExternalRunOnMainThreadUnsafe = 1 << 2,
    // The callback should be invoked as soon as possible
    kOXTExternalRunOnMainThreadImmediate = 0 << 3,
    // The callback should be invoked synchronized to the event queue
    kOXTExternalRunOnMainThreadDeferred = 1 << 3,
    
    // The mask for the JumpTo options.
    kOXTExternalRunOnMainThreadJumpTo = 3 << 4,
    
    // Call the callback on the UI thread (V4+).
    kOXTExternalRunOnMainThreadJumpToUI = 1 << 4,
    // Call the callback on the Engine thread (V4+)
    kOXTExternalRunOnMainThreadJumpToEngine = 2 << 4,
};

enum
{
    kOXTExternalWaitOptionBlocking = 0,
    kOXTExternalWaitOptionDispatching = 1 << 0
};

enum
{
    kOXTExternalValueOptionAsVariable = 0,
    kOXTExternalValueOptionAsBoolean = 1,
    kOXTExternalValueOptionAsInteger = 2,
    kOXTExternalValueOptionAsCardinal = 3,
    kOXTExternalValueOptionAsReal = 4,
    
    // This fetches the value as a native string with length
    kOXTExternalValueOptionAsString = 5,
    // This fetchs the value as a native string with NUL terminator
    kOXTExternalValueOptionAsCString = 6,
    
    // V6-ADDITIONS-START
    kOXTExternalValueOptionAsUTF8String = 7,
    kOXTExternalValueOptionAsUTF8CString = 8,
    kOXTExternalValueOptionAsUTF16String = 9,
    kOXTExternalValueOptionAsUTF16CString = 10,
    
    // SN-2015-01-19: [[ Bug 14057 ]] Update the enum to match
    //  the ones declared in lcidlc/include/LiveCode.h
    //  and lcidlc/src/Support.mm
#ifdef __HAS_CORE_FOUNDATION__
    kOXTExternalValueOptionAsNSNumber = 17,
    kOXTExternalValueOptionAsNSString = 18,
    kOXTExternalValueOptionAsNSData = 19,
    kOXTExternalValueOptionAsNSArray = 20,
    kOXTExternalValueOptionAsNSDictionary = 21,
#endif
    // V6-ADDITIONS-END
    
    // SN-2015-01-19: [[ Bug 14057 ]] Added forgotten C-char value type
    kOXTExternalValueOptionAsCChar = 22,
    
    // SN-2015-02-13:[[ Bug 14057 ]] Added CF-types (non-releasing)
    kOXTExternalValueOptionAsCFNumber = 23,
    kOXTExternalValueOptionAsCFString = 24,
    kOXTExternalValueOptionAsCFData = 25,
    kOXTExternalValueOptionAsCFArray = 26,
    kOXTExternalValueOptionAsCFDictionary = 27,
    
    kOXTExternalValueOptionCaseSensitiveMask = 3 << 30,
    kOXTExternalValueOptionDefaultCaseSensitive = 0 << 30,
    kOXTExternalValueOptionCaseSensitive = 1 << 30,
    kOXTExternalValueOptionNotCaseSensitive = 2 << 30,
    
    kOXTExternalValueOptionConvertOctalsMask = 3 << 28,
    kOXTExternalValueOptionDefaultConvertOctals = 0 << 28,
    kOXTExternalValueOptionConvertOctals = 1 << 28,
    kOXTExternalValueOptionDoNotConvertOctals = 2 << 28,
    
    kOXTExternalValueOptionNumberFormatMask = 3 << 26,
    kOXTExternalValueOptionDefaultNumberFormat = 0 << 26,
    kOXTExternalValueOptionDecimalNumberFormat = 1 << 26,
    kOXTExternalValueOptionScientificNumberFormat = 2 << 26,
    kOXTExternalValueOptionCompactNumberFormat = 3 << 26
};

enum OXTExternalError
{
    kOXTExternalErrorNone = 0,
    
    kOXTExternalErrorOutOfMemory = 1,
    kOXTExternalErrorNotImplemented = 2,
    
    kOXTExternalErrorNoVariable = 3,
    kOXTExternalErrorNoValue = 4,
    kOXTExternalErrorNoIterator = 5,
    kOXTExternalErrorNoBuffer = 6,
    kOXTExternalErrorNotAnExternalTemporary = 7,
    kOXTExternalErrorInvalidValueType = 8,
    kOXTExternalErrorNotABoolean = 9,
    kOXTExternalErrorNotANumber = 10,
    kOXTExternalErrorNotAnInteger = 11,
    kOXTExternalErrorNotAString = 12,
    kOXTExternalErrorNotACString = 13,
    kOXTExternalErrorNotAnArray = 14,
    kOXTExternalErrorDstNotAString = 15,
    kOXTExternalErrorNumericOverflow = 16,
    kOXTExternalErrorInvalidConvertOctalsOption = 17,
    kOXTExternalErrorInvalidCaseSensitiveOption = 18,
    kOXTExternalErrorInvalidVariableQuery = 19,
    kOXTExternalErrorInvalidContextQuery = 20,
    kOXTExternalErrorVariableDoesNotExist = 21,
    kOXTExternalErrorInvalidEdit = 22,
    
    kOXTExternalErrorNoObject = 23,
    kOXTExternalErrorNoObjectId = 24,
    kOXTExternalErrorNoObjectMessage = 25,
    kOXTExternalErrorNoObjectArguments = 26,
    kOXTExternalErrorMalformedObjectChunk = 27,
    kOXTExternalErrorCouldNotResolveObject = 28,
    kOXTExternalErrorObjectDoesNotExist = 29,
    
    kOXTExternalErrorNoDefaultStack = 30,
    
    kOXTExternalErrorAborted = 31,
    kOXTExternalErrorFailed = 32,
    kOXTExternalErrorExited = 33,
    
    kOXTExternalErrorNoObjectProperty = 34,
    kOXTExternalErrorNoObjectPropertyValue = 35,
    
    kOXTExternalErrorInvalidInterfaceQuery = 36,
    
    // SN-2014-07-01" [[ ExternalsApiV6 ]] Errors which might get triggered when converting from an MC* type to a CF* type
    // Following the definitions in Support.mm
    kOXTExternalErrorNotASequence = 40,
    kOXTExternalErrorCannotEncodeMap = 41,
	
	kOXTExternalErrorUnlicensed = 42,
};

// (An external can hand the engine any number for some of these, such as a query that only a
// later engine knows, and gets an error for it. So each of them has its type, which makes
// every number a value that it can have.)
enum OXTExternalContextQueryTag : unsigned int
{
    kOXTExternalContextQueryMe = 1,
    kOXTExternalContextQueryTarget,
    kOXTExternalContextQueryResult,
    kOXTExternalContextQueryIt,
    
    kOXTExternalContextQueryCaseSensitive,
    kOXTExternalContextQueryConvertOctals,
    kOXTExternalContextQueryNumberFormat,
    
    // V6-TODO: Make sure these return the same as they did in previous versions - i.e. native char
    kOXTExternalContextQueryItemDelimiter,
    kOXTExternalContextQueryLineDelimiter,
    kOXTExternalContextQueryColumnDelimiter,
    kOXTExternalContextQueryRowDelimiter,
    
    kOXTExternalContextQueryDefaultStack,
    kOXTExternalContextQueryDefaultCard,
    
    // MW-2013-06-14: [[ ExternalsApiV5 ]] Accessor to fetch 'the wholeMatches'.
    kOXTExternalContextQueryWholeMatches,
    
    // SN-2014-07-01: [[ ExternalsApiV6 ]] These return a UTF16CString
    kOXTExternalContextQueryUnicodeItemDelimiter,
    kOXTExternalContextQueryUnicodeLineDelimiter,
    kOXTExternalContextQueryUnicodeColumnDelimiter,
	kOXTExternalContextQueryUnicodeRowDelimiter,
	
	// If fetching this accessor works, and it returns true then
	// the license check API is present.
	kOXTExternalContextQueryHasLicenseCheck,
};

enum OXTExternalVariableQueryTag : unsigned int
{
    kOXTExternalVariableQueryIsTemporary = 1,
    kOXTExternalVariableQueryIsTransient,
    kOXTExternalVariableQueryFormat,
    kOXTExternalVariableQueryRetention,
    kOXTExternalVariableQueryIsAnArray,
    
    // MW-2013-06-14: [[ ExternalsApiV5 ]] Accessor to determine if a variable
    //   is a 1-based, dense, numerically keyed array (aka a sequence).
    kOXTExternalVariableQueryIsASequence, // V5
    
    // MW-2013-06-14: [[ ExternalsApiV5 ]] Accessor to determine if a variable
    //   is empty.
    kOXTExternalVariableQueryIsEmpty, // V5
};

enum OXTExternalInterfaceQueryTag : unsigned int
{
    kOXTExternalInterfaceQueryView = 1,
    kOXTExternalInterfaceQueryViewScale = 2,
    kOXTExternalInterfaceQueryViewController = 3,
    kOXTExternalInterfaceQueryActivity = 4, // V4
    kOXTExternalInterfaceQueryContainer = 5, // V4
    
    // MW-2013-06-14: [[ ExternalsApiV5 ]] Accessor to get the JavaEnv for the
    //   script thread.
    kOXTExternalInterfaceQueryScriptJavaEnv = 6, // V5
    
    // MW-2013-06-14: [[ ExternalsApiV5 ]] Accessor to get the JavaEnv for the
    //   system thread.
    kOXTExternalInterfaceQuerySystemJavaEnv = 7, // V5
    
    // MW-2013-07-25: [[ ExternalsApiV5 ]] Accessor to get the EngineApi object
    kOXTExternalInterfaceQueryEngine = 8, // V5
};

enum
{
    kOXTExternalObjectUpdateOptionRect = 1 << 0,
};

enum OXTExternalDispatchType : unsigned int
{
    kOXTExternalDispatchCommand,
    kOXTExternalDispatchFunction
};

enum OXTExternalDispatchStatus
{
    kOXTExternalDispatchStatusHandled,
    kOXTExternalDispatchStatusNotHandled,
    kOXTExternalDispatchStatusPassed,
    kOXTExternalDispatchStatusError,
    kOXTExternalDispatchStatusExit,
    kOXTExternalDispatchStatusAbort,
};

enum OXTExternalLicenseType
{
	kOXTExternalLicenseTypeNone = 0,
	kOXTExternalLicenseTypeCommunity = 1000,
    kOXTExternalLicenseTypeCommunityPlus = 1500,
    kOXTExternalLicenseTypeIndy = 2000,
	kOXTExternalLicenseTypeBusiness = 3000,
};

enum OXTExternalHandlerType : unsigned int
{
    kOXTExternalHandlerTypeNone,
    kOXTExternalHandlerTypeCommand,
    kOXTExternalHandlerTypeFunction
};

struct OXTExternalHandler
{
    OXTExternalHandlerType type;
    const char *name;
    bool (*handler)(OXTExternalVariableRef *argv, uint32_t argc, OXTExternalVariableRef result);
};

struct OXTExternalInfo
{
    uint32_t version;
    uint32_t flags;
    const char *name;
    OXTExternalHandler *handlers;
};

struct OXTExternalInterface
{
    uint32_t version;
    
    //////////
    
    OXTExternalError (*engine_run_on_main_thread)(void *callback, void *callback_state, OXTExternalRunOnMainThreadOptions options);
    
    //////////
    
    OXTExternalError (*context_query_legacy)(OXTExternalContextQueryTag op, void *result);
    
    //////////
    
    OXTExternalError (*variable_create)(OXTExternalVariableRef* var);
    OXTExternalError (*variable_retain)(OXTExternalVariableRef var);
    OXTExternalError (*variable_release)(OXTExternalVariableRef var);
    
    OXTExternalError (*variable_query)(OXTExternalVariableRef var, OXTExternalVariableQueryTag tag, void *result);
    OXTExternalError (*variable_clear)(OXTExternalVariableRef var);
    OXTExternalError (*variable_exchange)(OXTExternalVariableRef var_a, OXTExternalVariableRef var_b);
    
    OXTExternalError (*variable_store)(OXTExternalVariableRef var, OXTExternalValueOptions options, void *value);
    OXTExternalError (*variable_fetch)(OXTExternalVariableRef var, OXTExternalValueOptions options, void *value);
    OXTExternalError (*variable_append)(OXTExternalVariableRef var, OXTExternalValueOptions options, void *value);
    OXTExternalError (*variable_prepend)(OXTExternalVariableRef var, OXTExternalValueOptions options, void *value);
    
    // V6-TODO: This method was never exposed / used so is now unimplemented.
    OXTExternalError (*variable_edit)(OXTExternalVariableRef var, OXTExternalValueOptions options, uint32_t reserve_length, void **r_buffer, uint32_t *r_length);
    
    // V6-TODO: These methods are not valid for V6, the array interface needs rethinking at a later
    //   date. The only use for them at the moment is in the lcidl support layer for converting between
    //   obj-c and LiveCode arrays / dictionaries. If we move this ability into the variable_fetch/store
    //   methods we don't have to give external access to arrays right now.
    OXTExternalError (*variable_count_keys)(OXTExternalVariableRef var, uint32_t* r_count);
    OXTExternalError (*variable_iterate_keys)(OXTExternalVariableRef var, OXTExternalVariableIteratorRef *iterator, OXTExternalValueOptions options, void *key, OXTExternalVariableRef *r_value);
    OXTExternalError (*variable_remove_key)(OXTExternalVariableRef var, OXTExternalValueOptions options, void *key);
    OXTExternalError (*variable_lookup_key)(OXTExternalVariableRef var, OXTExternalValueOptions options, void *key, bool ensure, OXTExternalVariableRef *r_var);
    
    /////////
    
    OXTExternalError (*object_resolve)(const char *chunk, OXTExternalObjectRef* r_object);
    OXTExternalError (*object_exists)(OXTExternalObjectRef object, bool *r_exists);
    OXTExternalError (*object_retain)(OXTExternalObjectRef object);
    OXTExternalError (*object_release)(OXTExternalObjectRef object);
    OXTExternalError (*object_dispatch)(OXTExternalObjectRef object, OXTExternalDispatchType type, const char *message, OXTExternalVariableRef *argv, uint32_t argc, OXTExternalDispatchStatus *r_status);
    
    /////////
    
    OXTExternalError (*wait_run)(void *unused, unsigned int options); // V2, changed in V3
    OXTExternalError (*wait_break)(void *unused, unsigned int options); // V2, changed in V3
    
    /////////
    
    OXTExternalError (*object_get)(OXTExternalObjectRef object, unsigned int options, const char *name, const char *key, OXTExternalVariableRef value); // V3
    OXTExternalError (*object_set)(OXTExternalObjectRef object, unsigned int options, const char *name, const char *key, OXTExternalVariableRef value); // V3
    
    /////////
    
    OXTExternalError (*interface_query)(OXTExternalInterfaceQueryTag op, void *result); // V3
    
    /////////
    
    OXTExternalError (*object_update)(OXTExternalObjectRef object, unsigned int options, void *region); // V3
    
    /////////
    
    // MW-2013-06-14: [[ ExternalsApiV5 ]] Method to evaluate the given expression
    //   in the current context.
    // MW-2013-06-21: [[ ExternalsApiV5 ]] Added binds parameters for future extension.
    OXTExternalError (*context_evaluate)(const char *p_expression, unsigned int options, OXTExternalVariableRef *binds, unsigned int bind_count, OXTExternalVariableRef result); // V5
    
    // MW-2013-06-14: [[ ExternalsApiV5 ]] Method to execute the given expression
    //   in the current context.
    // MW-2013-06-21: [[ ExternalsApiV5 ]] Added binds parameters for future extension.
    OXTExternalError (*context_execute)(const char *p_expression, unsigned int options, OXTExternalVariableRef *binds, unsigned int bind_count); // V5
    
    // SN-2015-01-26: [[ Bug 14057 ]] Update context query, to allow the user to set the return type
    OXTExternalError (*context_query)(OXTExternalContextQueryTag op, OXTExternalValueOptions p_options, void *r_result); // V6
	
	// MW-2016-02-17: [[ LicenseCheck ]] Method to check the licensing of the engine
	OXTExternalError (*license_check_edition)(unsigned int options, unsigned int min_edition); // V7
};

typedef OXTExternalInfo *(*OXTExternalDescribeProc)(void);
typedef bool (*OXTExternalInitializeProc)(const OXTExternalInterface *intf);
typedef void (*OXTExternalFinalizeProc)(void);

extern OXTExternalInterface g_external_interface;

////////////////////////////////////////////////////////////////////////////////

class OXTElementExternalVariable;

// MW-2014-01-22: [[ CompatV1 ]] Shim classes that emulate the old OXTVariableValue
//   semantics using the new OXTValueRef imp.
class OXTExternalVariable
{
public:
    OXTExternalVariable(void);
    virtual ~OXTExternalVariable(void);
    
    uint32_t GetReferenceCount(void);
    void Retain(void);
    void Release(void);
    
    Value_format GetFormat(void);
    
    OXTExternalError Set(OXTExternalVariable *other);
    OXTExternalError SetValue(OXTValueRef value);
    OXTExternalError SetBoolean(bool value);
    OXTExternalError SetInteger(int32_t value);
    OXTExternalError SetCardinal(uint32_t value);
    OXTExternalError SetReal(real64_t value);
    // SN-2014-07-01 [[ ExternalsApiV6 ]] Default string in use is now a StringRef
    OXTExternalError SetString(OXTStringRef string);
    OXTExternalError SetCString(const char *cstring);
    
    OXTExternalError Append(OXTExternalValueOptions options, OXTExternalVariable *other);
    OXTExternalError AppendBoolean(OXTExternalValueOptions options, bool value);
    OXTExternalError AppendInteger(OXTExternalValueOptions options, int32_t value);
    OXTExternalError AppendCardinal(OXTExternalValueOptions options, uint32_t value);
    OXTExternalError AppendReal(OXTExternalValueOptions options, real64_t value);
    // SN-2014-07-01: [[ ExternalsApiV6 ]] Default string in use is now a StringRef
    OXTExternalError AppendString(OXTExternalValueOptions options, OXTStringRef string);
    OXTExternalError AppendCString(OXTExternalValueOptions options, const char *cstring);
    
    OXTExternalError GetBoolean(OXTExternalValueOptions options, bool& r_value);
    OXTExternalError GetInteger(OXTExternalValueOptions options, int32_t& r_value);
    OXTExternalError GetCardinal(OXTExternalValueOptions options, uint32_t& r_value);
    OXTExternalError GetReal(OXTExternalValueOptions options, real64_t& r_value);
    // SN-2014-07-01: [[ ExternalsApiV6 ]] Default string in use is now a StringRef
    //  New function added to get the CData - allowing nil bytes in the string
    OXTExternalError GetString(OXTExternalValueOptions options, OXTStringRef& r_string);
    OXTExternalError GetCData(OXTExternalValueOptions options, void* r_data);
    OXTExternalError GetCString(OXTExternalValueOptions options, const char*& r_cstring);
    
    // SN-2015-01-14: [[ Bug 14057 ]] Function added to uniformise the External conversion
    //  to string, and make it accessible outside of a OXTExternalVariable
    static OXTExternalError ConvertToString(OXTValueRef t_value, OXTExternalValueOptions options, OXTStringRef& r_string);
    
    virtual bool IsTemporary(void) = 0;
    virtual bool IsTransient(void) = 0;
    
    // The value itself. An array is changed where it is, so what is to be kept of it is a
    // copy (OXTValueCopy)
    virtual OXTValueRef GetValueRef(void) = 0;
    
    // The variable gets a copy of the value. For this one and the next, false is that there is
    // no memory for it, and that the variable has what it had
    [[nodiscard]] virtual bool SetValueRef(OXTValueRef value) = 0;
    
    // The array of a variable that has one, to change it where it is: no other variable has it
    [[nodiscard]] virtual bool GetArrayToChange(OXTArrayRef& r_array) = 0;
    
    // This one if it is an element of another, or has been, and nil if it isn't
    virtual OXTElementExternalVariable *AsElement(void);
    
protected:
    // Its elements that were looked up keep what they have, and are variables of their own
    void LetElementsGo(void);
    
private:
    friend class OXTElementExternalVariable;
    
    uint32_t m_references;
    OXTAutoMallocPointer<char> m_string_conversion;
    OXTElementExternalVariable *m_elements;
};

class OXTTransientExternalVariable: public OXTExternalVariable
{
public:
    // (An array is one that nobody changes)
    OXTTransientExternalVariable(OXTValueRef value);
    ~OXTTransientExternalVariable(void);
    
    virtual bool IsTemporary(void);
    virtual bool IsTransient(void);
    virtual OXTValueRef GetValueRef(void);
    virtual bool SetValueRef(OXTValueRef value);
    virtual bool GetArrayToChange(OXTArrayRef& r_array);
    
protected:
    OXTAutoValueRef m_value;
};

class OXTTemporaryExternalVariable: public OXTTransientExternalVariable
{
public:
    OXTTemporaryExternalVariable(OXTValueRef value);
    
    virtual bool IsTemporary(void);
};

// What a key of a variable's array has, as it was when it was looked up. What is stored in it is
// stored in the array, as long as the key is there. When it isn't any more, or the variable has
// another value or is gone, this is a variable of its own.
// (It was that from the start, so what an external stored in it was in no array)
class OXTElementExternalVariable: public OXTTemporaryExternalVariable
{
public:
    OXTElementExternalVariable(OXTExternalVariable *variable, bool case_sensitive, OXTNameRef key, OXTValueRef value);
    ~OXTElementExternalVariable(void);
    
    virtual bool SetValueRef(OXTValueRef value);
    virtual bool GetArrayToChange(OXTArrayRef& r_array);
    virtual OXTElementExternalVariable *AsElement(void);
    
private:
    friend class OXTExternalVariable;
    
    // It keeps what it has, and is a variable of its own from then on
    void LetGo(void);
    // The same without a copy of its value. What comes back is for the caller to release
    OXTExternalVariable *Leave(void);
    
    // The variable that it is an element of, or nil. If that is an element too, it stays as long
    // as this one: who has looked up the two can release that one first
    OXTExternalVariable *m_variable;
    OXTNewAutoNameRef m_key;
    bool m_case_sensitive;
    
    // The next element of the variable, and what points to this one
    OXTElementExternalVariable *m_next;
    OXTElementExternalVariable **m_link;
};

class OXTReferenceExternalVariable: public OXTExternalVariable
{
public:
    OXTReferenceExternalVariable(OXTContainer& value);
    ~OXTReferenceExternalVariable(void);
    
    virtual bool IsTemporary(void);
    virtual bool IsTransient(void);
    virtual OXTValueRef GetValueRef(void);
    virtual bool SetValueRef(OXTValueRef value);
    virtual bool GetArrayToChange(OXTArrayRef& r_array);
    
private:
    OXTContainer& m_container;
};

////////////////////////////////////////////////////////////////////////////////

class OXTExternalV1: public OXTExternal
{
public:
    OXTExternalV1(void);
    virtual ~OXTExternalV1(void);
    
    virtual const char *GetName(void) const;
    virtual Handler_type GetHandlerType(uint32_t index) const;
    virtual bool ListHandlers(OXTExternalListHandlersCallback callback, void *state);
    virtual Exec_stat Handle(OXTObject *p_context, Handler_type p_type, uint32_t p_index, OXTParameter *p_parameters);
	
	void SetWasLicensed(bool p_value);
	
private:
    virtual bool Prepare(void);
    virtual bool Initialize(void);
    virtual void Finalize(void);
	
	OXTExternalInfo *m_info;
	
	// This is true if startup succeeded (returned true) and license_fail was
	// not called.
	bool m_licensed : 1;
	
	// This is set to true if the last external handler call on this external
	// did not call license_fail.
	bool m_was_licensed : 1;
};

////////////////////////////////////////////////////////////////////////////////

// What each system has of its own for externals.

// The Mac's kinds of values (NSString, CFNumber and so on: mac-externalv1.cpp). Where there are
// none (externalv1-nomac.cpp), and for a kind that nobody knows, these answer
// kOXTExternalErrorInvalidValueType.
OXTExternalError OXTExternalVariableStoreSystemValue(OXTExternalVariableRef var, OXTExternalValueOptions p_options, void *p_value);
OXTExternalError OXTExternalVariableFetchSystemValue(OXTExternalVariableRef var, OXTExternalValueOptions p_options, void *p_value);
OXTExternalError OXTExternalVariableAppendSystemValue(OXTExternalVariableRef var, OXTExternalValueOptions p_options, void *p_value);

// (In externalv1-android.cpp, and in externalv1-notify.cpp for the other systems.)
OXTExternalError OXTExternalEngineRunOnMainThread(void *p_callback, void *p_callback_state, OXTExternalRunOnMainThreadOptions p_options);
OXTExternalError OXTExternalInterfaceQuerySystem(OXTExternalInterfaceQueryTag op, void *r_value);

#endif
