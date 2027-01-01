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

////////////////////////////////////////////////////////////////////////////////

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "handler.h"
#include "hndlrlst.h"
#include "object.h"
#include "variable.h"

#include "module-engine.h"

////////////////////////////////////////////////////////////////////////////////

// The value that is an object of a stack in xTalk Builder code ("resolve script object ..."), and
// what the script of one has.

struct __OXTScriptObjectImpl
{
    OXTObjectHandle handle;
    uint32_t part_id;
};

OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTEngineScriptObjectTypeInfo;

extern "C" OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTEngineScriptObjectTypeInfo()
{ return kOXTEngineScriptObjectTypeInfo; }

OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTEngineScriptObjectDoesNotExistErrorTypeInfo = nil;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTEngineScriptObjectNoContextErrorTypeInfo = nil;

////////////////////////////////////////////////////////////////////////////////

static void __OXTScriptObjectDestroy(OXTValueRef p_value)
{
    __OXTScriptObjectImpl *self;
    self = (__OXTScriptObjectImpl *)OXTValueGetExtraBytesPtr(p_value);
    
    self->~__OXTScriptObjectImpl();
}

static bool __OXTScriptObjectCopy(OXTValueRef p_value, bool p_release, OXTValueRef& r_copy)
{
    if (p_release)
        r_copy = p_value;
    else
        r_copy = OXTValueRetain(p_value);
    
    return true;
}

static bool __OXTScriptObjectEqual(OXTValueRef p_left, OXTValueRef p_right)
{
	__OXTScriptObjectImpl *t_left, *t_right;
	t_left = (__OXTScriptObjectImpl *)OXTValueGetExtraBytesPtr(p_left);
	t_right = (__OXTScriptObjectImpl *)OXTValueGetExtraBytesPtr(p_right);
	
	return t_left->handle == t_right->handle && t_left->part_id == t_right->part_id;
}

static hash_t __OXTScriptObjectHash(OXTValueRef p_value)
{
	__OXTScriptObjectImpl *self;
	self = (__OXTScriptObjectImpl *)OXTValueGetExtraBytesPtr(p_value);

	return OXTHashPointer(self->handle) ^ OXTHashInteger(self->part_id);
}

static bool __OXTScriptObjectDescribe(OXTValueRef p_value, OXTStringRef& r_description)
{
    auto self =
            reinterpret_cast<__OXTScriptObjectImpl *>(OXTValueGetExtraBytesPtr(p_value));
    
    if (!self->handle.IsValid())
    {
        return OXTStringCopy(OXTSTR("<deleted script object>"),
                            r_description);
    }
    
    OXTAutoValueRef t_object_name;
    if (!self->handle->names(P_LONG_NAME_NO_FILENAME,
                             &t_object_name))
    {
        return false;
    }
    
    return OXTStringFormat(r_description,
                          "<script object %@>",
                          *t_object_name);
}

static OXTValueCustomCallbacks kOXTScriptObjectCustomValueCallbacks =
{
    false,
    __OXTScriptObjectDestroy,
    __OXTScriptObjectCopy,
    __OXTScriptObjectEqual,
    __OXTScriptObjectHash,
    __OXTScriptObjectDescribe,
    nil,
    nil,
};

////////////////////////////////////////////////////////////////////////////////

bool OXTEngineScriptObjectCreate(OXTObject *p_object, uint32_t p_part_id, OXTScriptObjectRef& r_script_object)
{
    OXTScriptObjectRef t_script_object;
    if (!OXTValueCreateCustom(kOXTEngineScriptObjectTypeInfo, sizeof(__OXTScriptObjectImpl), t_script_object))
        return false;
    
    __OXTScriptObjectImpl *t_script_object_imp;
    t_script_object_imp = (__OXTScriptObjectImpl *)OXTValueGetExtraBytesPtr(t_script_object);
    t_script_object_imp -> handle = p_object != nil ? p_object -> GetHandle() : OXTObjectHandle(nil);
    t_script_object_imp -> part_id = p_part_id;
    
    r_script_object = t_script_object;
    
    return true;
}

static bool OXTEngineThrowScripObjectDoesNotExistError(void)
{
	OXTErrorCreateAndThrow(kOXTEngineScriptObjectDoesNotExistErrorTypeInfo, nil);
	return false;
}

bool OXTEngineEvalObjectOfScriptObject(OXTScriptObjectRef p_object, OXTObject *&r_object, uint32_t &r_part_id)
{
	__OXTScriptObjectImpl *t_script_object_imp;
	t_script_object_imp = (__OXTScriptObjectImpl *)OXTValueGetExtraBytesPtr(p_object);
	if (!t_script_object_imp->handle.IsValid())
	{
		return OXTEngineThrowScripObjectDoesNotExistError();
	}
	
	r_object = t_script_object_imp->handle;
	r_part_id = t_script_object_imp->part_id;
	return true;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTEngineThrowNoScriptContextError(void)
{
    OXTErrorCreateAndThrow(kOXTEngineScriptObjectNoContextErrorTypeInfo, nil);
    return false;
}

////////////////////////////////////////////////////////////////////////////////

static uint32_t s_script_object_access_lock_count;

bool OXTEngineEnsureScriptObjectAccessIsAllowed(void)
{
    if (s_script_object_access_lock_count != 0)
    {
        return OXTEngineThrowNoScriptContextError();
    }
    
    return true;
}

void OXTEngineScriptObjectPreventAccess(void)
{
    s_script_object_access_lock_count += 1;
}

void OXTEngineScriptObjectAllowAccess(void)
{
    s_script_object_access_lock_count -= 1;
}

////////////////////////////////////////////////////////////////////////////////

extern "C" OXT_DLLEXPORT_DEF void OXTEngineEvalScriptObjectExists(OXTScriptObjectRef p_object, bool& r_exists)
{
    // This method does't require any script interaction so it always allowed.
    
    __OXTScriptObjectImpl *t_script_object_imp;
    t_script_object_imp = (__OXTScriptObjectImpl *)OXTValueGetExtraBytesPtr(p_object);
    
    r_exists = t_script_object_imp->handle.IsValid();
}

extern "C" OXT_DLLEXPORT_DEF void OXTEngineEvalScriptObjectDoesNotExist(OXTScriptObjectRef p_object, bool& r_not_exists)
{
    // This method does't require any script interaction so it always allowed.
    
    bool t_exists;
    OXTEngineEvalScriptObjectExists(p_object, t_exists);
    r_not_exists = !t_exists;
}

////////////////////////////////////////////////////////////////////////////////

static bool
__OXTEngineDescribeScriptOfScriptObject_ConstantCallback(void *p_context,
                                                        OXTHandlerConstantInfo *p_info)
{
    OXTArrayRef t_array = (OXTArrayRef)p_context;
    
    if (!OXTArrayStoreValue(t_array,
                           false,
                           p_info->name,
                           p_info->value))
    {
        return false;
    }
    
    return true;
}

static bool
__OXTEngineDescribeScriptOfScriptObject_VariableCallback(void *p_context,
                                                        OXTVariable *p_variable)
{
    OXTProperListRef t_list = (OXTProperListRef)p_context;
    
    if (!OXTProperListPushElementOntoBack(t_list,
                           p_variable->getname()))
    {
        return false;
    }
    
    return true;
}

static bool
__OXTEngineDescribeScriptOfScriptObject_HandlerCallback(void *p_context,
                                                       Handler_type p_type,
                                                       OXTHandler* p_handler,
                                                       bool p_include_all)
{
    
    if (!p_include_all && p_handler->isprivate())
    {
        // skip
        return true;
    }
    
    OXTArrayRef t_array = (OXTArrayRef)p_context;
    
    OXTAutoArrayRef t_entry;
    if (!OXTArrayCreateMutable(&t_entry))
    {
        return false;
    }
    
    OXTValueRef t_value;
    switch(p_type)
    {
        case HT_MESSAGE:
            t_value = OXTNameGetString(OXTNAME("command"));
            break;
        case HT_FUNCTION:
            t_value = OXTNameGetString(OXTNAME("function"));
            break;
        case HT_GETPROP:
            t_value = OXTNameGetString(OXTNAME("getprop"));
            break;
        case HT_SETPROP:
            t_value = OXTNameGetString(OXTNAME("setprop"));
            break;
        case HT_BEFORE:
            t_value = OXTNameGetString(OXTNAME("before"));
            break;
        case HT_AFTER:
            t_value = OXTNameGetString(OXTNAME("after"));
            break;
        default:
            OXTUnreachable();
            break;
    }
    
    if (!OXTArrayStoreValue(*t_entry,
                           false,
                           OXTNAME("type"),
                           t_value))
    {
        return false;
    }
    
    if (!OXTArrayStoreValue(*t_entry,
                           false,
                           OXTNAME("is_private"),
                           p_handler->isprivate() ? kOXTTrue : kOXTFalse))
    {
        return false;
    }
    
    OXTAutoProperListRef t_param_names;
    if (!p_handler->getparamnames_as_properlist(&t_param_names))
    {
        return false;
    }
    
    if (!OXTArrayStoreValue(*t_entry,
                           false,
                           OXTNAME("parameters"),
                           *t_param_names))
    {
        return false;
    }
    
    OXTAutoNumberRef t_start_line;
    if (!OXTNumberCreateWithInteger(p_handler->getstartline(), &t_start_line))
    {
        return false;
    }
    
    if (!OXTArrayStoreValue(*t_entry,
                           false,
                           OXTNAME("start_line"),
                           *t_start_line))
    {
        return false;
    }
    
    OXTAutoNumberRef t_end_line;
    if (!OXTNumberCreateWithInteger(p_handler->getendline(), &t_end_line))
    {
        return false;
    }
    
    if (!OXTArrayStoreValue(*t_entry,
                           false,
                           OXTNAME("end_line"),
                           *t_end_line))
    {
        return false;
    }
    
    if (p_include_all)
    {
        OXTAutoProperListRef t_global_names;
        if (!p_handler->getglobalnames_as_properlist(&t_global_names))
        {
            return false;
        }
        
        if (!OXTArrayStoreValue(*t_entry,
                               false,
                               OXTNAME("globals"),
                               *t_global_names))
        {
            return false;
        }
        
        OXTAutoProperListRef t_variable_names;
        if (!p_handler->getvariablenames_as_properlist(&t_variable_names))
        {
            return false;
        }
        
        if (!OXTArrayStoreValue(*t_entry,
                               false,
                               OXTNAME("locals"),
                               *t_variable_names))
        {
            return false;
        }
        
        OXTAutoProperListRef t_constant_names;
        if (!p_handler->getconstantnames_as_properlist(&t_constant_names))
        {
            return false;
        }
        
        if (!OXTArrayStoreValue(*t_entry,
                               false,
                               OXTNAME("constants"),
                               *t_constant_names))
        {
            return false;
        }
        
    }
    
    if (!OXTArrayStoreValue(t_array,
                           false,
                           p_handler->getname(),
                           *t_entry))
    {
        return false;
    }
    
    return true;
}



// OXT-Beyond: the other name of a handler (OXTHandlerlist::addothernames), and the one it is
// written with
static bool __OXTEngineDescribeScriptOfScriptObject_OtherNameCallback(void *p_context, OXTNameRef p_other, OXTHandler *p_handler)
{
	return OXTArrayStoreValue((OXTArrayRef)p_context, false, p_other, OXTNameGetString(p_handler->getname()));
}

extern "C" OXT_DLLEXPORT_DEF OXTArrayRef OXTEngineExecDescribeScriptOfScriptObject(OXTScriptObjectRef p_object, bool p_include_all)
{
    // This does not require script access.
    
    OXTObject *t_object = nil;
    uint32_t t_part_id = 0;
    if (!OXTEngineEvalObjectOfScriptObject(p_object, t_object, t_part_id))
    {
        return nil;
    }
    
    OXTAutoArrayRef t_description;
    if (!OXTArrayCreateMutable(&t_description))
    {
        return nil;
    }
    
    bool t_valid = t_object->parsescript(False);
    
    if (!OXTArrayStoreValue(*t_description,
                           false,
                           OXTNAME("valid"),
                           t_valid ? kOXTTrue : kOXTFalse))
    {
        return nil;
    }
    
    if (t_valid)
    {
        OXTHandlerlist *t_hlist = t_object->gethandlers();
        
        if (p_include_all)
        {
            OXTAutoArrayRef t_constants;
            if (!OXTArrayCreateMutable(&t_constants) ||
                (t_hlist != nil &&
                 !t_hlist->listconstants(__OXTEngineDescribeScriptOfScriptObject_ConstantCallback,
                                         *t_constants)) ||
                !t_constants.MakeImmutable() ||
                !OXTArrayStoreValue(*t_description,
                                   false,
                                   OXTNAME("constants"),
                                   *t_constants))
            {
                return nil;
            }
        
            OXTAutoProperListRef t_variables;
            if (!OXTProperListCreateMutable(&t_variables) ||
                (t_hlist != nil &&
                 !t_hlist->listvariables(__OXTEngineDescribeScriptOfScriptObject_VariableCallback,
                                         *t_variables)) ||
                !t_variables.MakeImmutable() ||
                !OXTArrayStoreValue(*t_description,
                                   false,
                                   OXTNAME("locals"),
                                   *t_variables))
            {
                return nil;
            }

            OXTAutoProperListRef t_globals;
            if (!OXTProperListCreateMutable(&t_globals) ||
                (t_hlist != nil &&
                 !t_hlist->listglobals(__OXTEngineDescribeScriptOfScriptObject_VariableCallback,
                                         *t_globals)) ||
                !t_globals.MakeImmutable() ||
                !OXTArrayStoreValue(*t_description,
                                   false,
                                   OXTNAME("globals"),
                                   *t_globals))
            {
                return nil;
            }
        }
        
        OXTAutoArrayRef t_handlers;
        if (!OXTArrayCreateMutable(&t_handlers) ||
            (t_hlist != nil &&
             !t_hlist->listhandlers(__OXTEngineDescribeScriptOfScriptObject_HandlerCallback,
                                    *t_handlers, p_include_all)) ||
            !t_handlers.MakeImmutable() ||
            !OXTArrayStoreValue(*t_description,
                               false,
                               OXTNAME("handlers"),
                               *t_handlers))
        {
            return nil;
        }

        // OXT-Beyond: and the other names that the handlers have, if there are any
        OXTAutoArrayRef t_aliases;
        if (!OXTArrayCreateMutable(&t_aliases) ||
            (t_hlist != nil &&
             !t_hlist->listothernames(__OXTEngineDescribeScriptOfScriptObject_OtherNameCallback,
                                      *t_aliases)) ||
            (OXTArrayGetCount(*t_aliases) != 0 &&
             (!t_aliases.MakeImmutable() ||
              !OXTArrayStoreValue(*t_description,
                                 false,
                                 OXTNAME("aliases"),
                                 *t_aliases))))
        {
            return nil;
        }
    }
    
    if (!t_description.MakeImmutable())
    {
        return nil;
    }
    
    return t_description.Take();
}

////////////////////////////////////////////////////////////////////////////////

bool OXTEngineScriptObjectInitialize(void)
{
	s_script_object_access_lock_count = 0;
	
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("com.livecode.engine.ScriptObjectNoContextError"), OXTNAME("engine"), OXTSTR("script access not allowed"), kOXTEngineScriptObjectNoContextErrorTypeInfo))
		return false;
	
	if (!OXTNamedErrorTypeInfoCreate(OXTNAME("com.livecode.engine.ScriptObjectDoesNotExistError"), OXTNAME("engine"), OXTSTR("object does not exist"), kOXTEngineScriptObjectDoesNotExistErrorTypeInfo))
		return false;
	
	return OXTNamedCustomTypeInfoCreate(OXTNAME("com.livecode.engine.ScriptObject"), kOXTNullTypeInfo, &kOXTScriptObjectCustomValueCallbacks, kOXTEngineScriptObjectTypeInfo);
}

void OXTEngineScriptObjectFinalize(void)
{
	OXTValueRelease(kOXTEngineScriptObjectTypeInfo);
	OXTValueRelease(kOXTEngineScriptObjectDoesNotExistErrorTypeInfo);
	OXTValueRelease(kOXTEngineScriptObjectNoContextErrorTypeInfo);
}

////////////////////////////////////////////////////////////////////////////////
