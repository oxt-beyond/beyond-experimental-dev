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
#include "oxtio.h"

#include "globals.h"
#include "messagepath.h"
#include "currentstacks.h"
#include "scriptresult.h"
#include "scriptcontexts.h"
#include "scriptpt.h"
#include "mode.h"
#include "handler.h"
#include "osspec.h"
#include "uidc.h"
#include "license.h"
#include "param.h"
#include "property.h"
#include "hndlrlst.h"

#include "stack.h"
#include "card.h"

#include "exec.h"
#include "util.h"

#include "express.h"
#include "variable.h"
#include "chunk.h"
#include "securemode.h"
#include "dispatch.h"
#include "callstack.h"

#include "uuid.h"

#include "libscript/script.h"
#include "libscript/script-auto.h"

////////////////////////////////////////////////////////////////////////////////

struct OXTLoadedExtension
{
    OXTLoadedExtension *next;
    OXTNameRef module_name;
	OXTStringRef resource_path;
    OXTScriptModuleRef module;
    OXTScriptInstanceRef instance;
};

OXTLoadedExtension *OXTextensions = nil;
bool OXTextensionschanged = false;
OXTArrayRef OXTextensionshandlermap = nil;

////////////////////////////////////////////////////////////////////////////////

static void __rebuild_library_handler_list(void)
{
    if (OXTextensionshandlermap != nil)
        OXTValueRelease(OXTextensionshandlermap);
    
    OXTMust(OXTArrayCreateMutable(OXTextensionshandlermap));
    
    for(OXTLoadedExtension *t_ext = OXTextensions; t_ext != nil; t_ext = t_ext -> next)
        if (OXTScriptIsModuleALibrary(t_ext -> module))
        {
            OXTAutoProperListRef t_handlers;
            OXTMust(OXTScriptListHandlerNamesOfModule(t_ext -> module, &t_handlers));
            for(uindex_t i = 0; i < OXTProperListGetLength(*t_handlers); i++)
            {
                OXTNameRef t_name;
                t_name = (OXTNameRef)OXTProperListFetchElementAtIndex(*t_handlers, i);
                
                OXTValueRef t_value;
                if (OXTArrayFetchValue(OXTextensionshandlermap, false, t_name, t_value))
                    continue;
                
                OXTAutoValueRef t_ptr;
                OXTMust(OXTForeignValueCreate(kOXTPointerTypeInfo, &t_ext, (OXTForeignValueRef&)t_ptr) &&
                        OXTArrayStoreValue(OXTextensionshandlermap, false, t_name, *t_ptr));
            }
        }
}

bool OXTEngineAddExtensionFromModule(OXTScriptModuleRef p_module)
{
    if (!OXTScriptEnsureModuleIsUsable(p_module))
    {
        OXTAutoErrorRef t_error;
        if (OXTErrorCatch(&t_error))
        {
            OXTScriptResultSetValue(OXTErrorGetMessage(*t_error));
        }
        else
        {
            OXTScriptResultSet("module is not usable");
        }
        return false;
    }
    
    OXTScriptInstanceRef t_instance;
    t_instance = nil;
    if (OXTScriptIsModuleALibrary(p_module))
    {
        if (!OXTScriptCreateInstanceOfModule(p_module, t_instance))
        {
            OXTScriptResultSet("could not instantiate module");
            return false;
        }
    }
    
    OXTLoadedExtension *t_ext;
    if (!OXTMemoryNew(t_ext))
    {
      return false;
    }
    
    t_ext -> module_name = OXTValueRetain(OXTScriptGetNameOfModule(p_module));
    t_ext -> module = OXTScriptRetainModule(p_module);
    t_ext -> instance = t_instance;
    
    t_ext -> next = OXTextensions;
    OXTextensions = t_ext;
    
    OXTextensionschanged = true;
    
    return true;
}

bool OXTEngineAddResourcePathForModule(OXTScriptModuleRef p_module, OXTStringRef p_resource_path)
{
	for (OXTLoadedExtension *t_ext = OXTextensions; t_ext != nil; t_ext = t_ext->next)
	{
		if (t_ext->module == p_module)
		{
			OXTAutoStringRef t_resolved_path;
			if (!OXTS_resolvepath(p_resource_path, &t_resolved_path))
				return false;
			
			OXTValueAssign(t_ext->resource_path, *t_resolved_path);
			return true;
		}
	}
	
	return false;
}

bool OXTEngineLookupResourcePathForModule(OXTScriptModuleRef p_module, OXTStringRef &r_resource_path)
{
	for (const OXTLoadedExtension *t_ext = OXTextensions; t_ext != nil; t_ext = t_ext->next)
	{
		if (t_ext->module == p_module)
			return OXTStringCopy(t_ext->resource_path != nil ? t_ext->resource_path : kOXTEmptyString, r_resource_path);
	}
	
	return false;
}

static bool
OXTEngineCheckModulesHaveNamePrefix(OXTNameRef p_prefix,
                                   OXTSpan<OXTScriptModuleRef> p_modules)
{
    OXTAutoStringRef t_prefix;
    if (!(OXTStringMutableCopy(OXTNameGetString(p_prefix), &t_prefix) &&
          OXTStringAppendChar(*t_prefix, '.')))
        return false;

    for (OXTScriptModuleRef t_iter : p_modules)
    {
        if (!OXTStringBeginsWith(OXTNameGetString(OXTScriptGetNameOfModule(t_iter)),
                                *t_prefix, kOXTStringOptionCompareCaseless))
            return false;
    }
    return true;
}

void OXTEngineAddExtensionsFromModulesArray(OXTAutoScriptModuleRefArray& p_modules, OXTStringRef p_resource_path, OXTStringRef& r_error)
{
    OXTScriptModuleRef t_main = p_modules[0];
    
    /* Check that the 2nd to Nth modules have names that have the
     * appropriate prefix */
    if (!OXTEngineCheckModulesHaveNamePrefix(OXTScriptGetNameOfModule(t_main),
                                            p_modules.Span().subspan(1)))
    {
        OXTAutoStringRef t_message;
        /* It's probably okay not to check this; failures will be
         * dealt with by the following OXTErrorCatch(). */
        (void)OXTStringFormat(&t_message,
                                     "failed to load modules: support modules' names did not begin with '%@'",
                                     OXTScriptGetNameOfModule(t_main));
        
        OXTAutoErrorRef t_error;
        if (OXTErrorCatch(&t_error))
        {
            r_error = OXTValueRetain(OXTErrorGetMessage(*t_error));
        }
        else
        {
            r_error = OXTValueRetain(*t_message);
        }
        return;
    }
    
    /* Only the head module is registered as an extension */
    OXTEngineAddExtensionFromModule(t_main);
    
    if (p_resource_path != nullptr)
        OXTEngineAddResourcePathForModule(t_main, p_resource_path);
}

void OXTEngineLoadExtensionFromData(OXTExecContext& ctxt, OXTDataRef p_extension_data, OXTStringRef p_resource_path)
{
    if (!OXTSecureModeCanAccessExtension())
    {
        ctxt . SetTheResultToStaticCString("no permission to load module");
        return;
    }
    
    OXTAutoScriptModuleRefArray t_modules;
    if (!OXTScriptCreateModulesFromData(p_extension_data, t_modules))
    {
        OXTAutoErrorRef t_error;
        if (OXTErrorCatch(Out(t_error)))
            ctxt . SetTheResultToValue(OXTErrorGetMessage(In(t_error)));
        else
            ctxt . SetTheResultToStaticCString("failed to load module");
        return;
    }

    OXTAutoStringRef t_error;
    OXTEngineAddExtensionsFromModulesArray(t_modules, p_resource_path, &t_error);
    if (*t_error != nullptr)
    {
        ctxt.SetTheResultToValue(*t_error);
    }
}

// Throws the reason a library didn't load, if there is one, for libscript to
// add to its "unable to load foreign library" error.
static bool OXTEngineThrowLoadLibraryFailed(OXTStringRef p_reason)
{
    if (p_reason == nullptr)
        return false;
    
    return OXTErrorThrowGeneric(p_reason);
}

// This is the callback given to libscript so that it can resolve the absolute
// path of native code libraries used by foreign handlers in the module.

static bool OXTEngineLoadLibrary(OXTScriptModuleRef p_module, OXTStringRef p_name, OXTSLibraryRef& r_library)
{
    // Extension libraries should be mapped by the IDE or deploy params
    // We first check <module_name>/<lib_name> so that two modules
    // can use distinct code resources with the same name
    OXTNameRef t_module_name = OXTScriptGetNameOfModule(p_module);
    OXTAutoStringRef t_module_lib_name;
    if (!OXTStringFormat(&t_module_lib_name, "%@/%@", t_module_name, p_name))
        return false;
    
    OXTAutoStringRef t_map_name;
    bool t_has_mapping = false;
    if (OXTdispatcher->haslibrarymapping(*t_module_lib_name))
    {
        t_has_mapping = true;
        if (!OXTStringFormat(&t_map_name, "./%@", *t_module_lib_name))
            return false;
    }
    else if (OXTdispatcher->haslibrarymapping(p_name))
    {
        t_has_mapping = true;
        if (!OXTStringFormat(&t_map_name, "./%@", p_name))
            return false;
    }
    else
    {
        t_map_name = p_name;
    }
    
    OXTAutoStringRef t_reason;
    OXTSLibraryRef t_library = OXTU_library_load(*t_map_name,
                                               &(&t_reason));
        
    // there was a mapping and it failed to load
    if (t_has_mapping && t_library == nullptr)
    {
        return OXTEngineThrowLoadLibraryFailed(*t_reason);
    }
    

    if (t_library == nullptr)
    {
        return OXTEngineThrowLoadLibraryFailed(*t_reason);
    }
    
    r_library = t_library;
    
    return true;
}

void OXTEngineExecLoadExtension(OXTExecContext& ctxt, OXTStringRef p_filename, OXTStringRef p_resource_path)
{
    ctxt . SetTheResultToEmpty();
    
    OXTAutoStringRef t_resolved_filename;
    if (!OXTS_resolvepath(p_filename, &t_resolved_filename))
        return;
    
    OXTAutoDataRef t_data;
    if (!OXTS_loadbinaryfile(*t_resolved_filename, &t_data))
        return;
    
    OXTEngineLoadExtensionFromData(ctxt, *t_data, p_resource_path);
 }

/* This function frees the given loaded extension. It must have already been
 * removed from the global OXTextensions lists. */
static void
__OXTEngineFreeExtension(OXTLoadedExtension *p_extension)
{
    if (p_extension -> instance != nil)
        OXTScriptReleaseInstance(p_extension -> instance);
    OXTScriptReleaseModule(p_extension -> module);
    OXTValueRelease(p_extension -> module_name);
    OXTValueRelease(p_extension -> resource_path);
    OXTMemoryDelete(p_extension);
}

void OXTEngineExecUnloadExtension(OXTExecContext& ctxt, OXTStringRef p_module_name)
{
    OXTNewAutoNameRef t_name;
    if (!OXTNameCreate(p_module_name, &t_name))
    {
        ctxt.Throw();
        return;
    }
    
    for(OXTLoadedExtension *t_previous = nil, *t_ext = OXTextensions; t_ext != nil; t_previous = t_ext, t_ext = t_ext -> next)
        if (OXTNameIsEqualToCaseless(t_ext -> module_name, *t_name))
        {
            bool t_in_use = false;
            
            if (OXTScriptIsModuleALibrary(t_ext -> module))
            {
                // If the module is a library module, then if it is not in
                // use by another module it will have a reference count of
                // 2 - one for the module ref in the loaded extensions list
                // and one for the singleton instance.
                if (2 != OXTScriptGetRetainCountOfModule(t_ext -> module))
                {
                    t_in_use = true;
                }
            }
            else
            {
                // If the module is a widget or non-public module then it
                // can only be unloaded if it is not in use in a widget
                // instance, or used by an instance.
                if (1 != OXTScriptGetRetainCountOfModule(t_ext -> module))
                {
                    t_in_use = true;
                }
            }
                
            if (t_in_use)
			{
                
				ctxt . SetTheResultToCString("module in use");
				return;
			}
            
            /* Unlink the extension from the global linked-list */
            if (t_previous != nil)
                t_previous -> next = t_ext -> next;
            else
                OXTextensions = t_ext -> next;
            
            /* Makes sure the global handler list is refreshed on next use */
            OXTextensionschanged = true;
            
            /* Free the extension struct and things it owns */
            __OXTEngineFreeExtension(t_ext);
            
			return;
        }
	
	// If we get here the module was not found.
	ctxt . SetTheResultToCString("module not loaded");
}

void OXTEngineGetLoadedExtensions(OXTExecContext& ctxt, OXTProperListRef& r_list)
{
    bool t_success;
    t_success = true;
    
    OXTProperListRef t_list;
    t_list = nil;
    if (t_success)
        t_success = OXTProperListCreateMutable(t_list);
    
    for(OXTLoadedExtension *t_ext = OXTextensions; t_success && t_ext != nil; t_ext = t_ext -> next)
        t_success = OXTProperListPushElementOntoBack(t_list, t_ext -> module_name);
    
    if (t_success)
        t_success = OXTProperListCopyAndRelease(t_list, r_list);
    
    if (!t_success)
    {
        OXTValueRelease(t_list);
        ctxt . Throw();
        return;
    }
}

Exec_stat OXTEngineHandleLibraryMessage(OXTNameRef p_message, OXTParameter *p_parameters)
{
    if (OXTextensionschanged)
	{
        __rebuild_library_handler_list();
		OXTextensionschanged = false;
	}
	
    if (OXTextensionshandlermap == nil)
        return ES_NOT_HANDLED;
    
    OXTForeignValueRef t_ptr;
    if (!OXTArrayFetchValue(OXTextensionshandlermap, false, p_message, (OXTValueRef&)t_ptr))
        return ES_NOT_HANDLED;
    
    OXTLoadedExtension *t_ext;
    t_ext = *(OXTLoadedExtension **)OXTForeignValueGetContentsPtr(t_ptr);
    
    // OXT-Beyond: what the handler calls may unload its extension. (The instance holds
    // the module, and that holds the signature)
    OXTAutoScriptInstanceRef t_instance(t_ext -> instance);
    OXTScriptModuleRef t_module = OXTScriptGetModuleOfInstance(*t_instance);
    
    OXTObject *t_target = nil;
    if (OXTMessagePathGetTarget())
        t_target = OXTMessagePathGetTarget();
    else if (OXTDefaultStackGet() != nil)
        t_target = OXTDefaultStackGet();
    OXTMessageCaller t_caller(t_target);
    
    // OXT-Beyond: what goes wrong here is for whoever has sent the message. The
    // caller may be a script that only waits, and an error that "try" had caught
    // ended that one
    OXTExecContext& ctxt = t_caller.GetContext();
    OXTExecStatOfOthers t_stat_of_others(ctxt);
    
    OXTTypeInfoRef t_signature;
    OXTScriptQueryHandlerSignatureOfModule(t_module, p_message, t_signature);
    
    uindex_t t_arg_count;
    t_arg_count = OXTHandlerTypeInfoGetParameterCount(t_signature);
    
    OXTAutoArray<OXTValueRef> t_arguments;
    
    bool t_success;
    t_success = true;
    
    OXTParameter *t_param;
    t_param = p_parameters;
    for(uindex_t i = 0; i < t_arg_count && t_success; i++)
    {
        // Too few parameters error.
        if (t_param == nil)
        {
			ctxt . LegacyThrow(EE_INVOKE_TOOFEWARGS);
            t_success = false;
            break;
        }
        
        if (OXTHandlerTypeInfoGetParameterMode(t_signature, i) != kOXTHandlerTypeFieldModeOut)
        {
            OXTValueRef t_value;
            if (!t_param -> eval_argument(ctxt, t_value))
            {
                t_success = false;
                break;
            }
            
            OXTTypeInfoRef t_arg_type;
            t_arg_type = OXTHandlerTypeInfoGetParameterType(t_signature, i);
            
            if (!OXTExtensionConvertFromScriptType(ctxt, t_arg_type, t_value))
            {
                ctxt . LegacyThrow(EE_INVOKE_TYPEERROR);
                OXTValueRelease(t_value);
                t_success = false;
                break;
            }
            
            if (!t_arguments . Push(t_value))
            {
                OXTValueRelease(t_value);
                t_success = false;
                break;
            }
        }
        else if (!t_arguments . Push(nil))
        {
            t_success = false;
            break;
        }
        
        t_param = t_param -> getnext();
    }
    
	// Too many parameters error.
	if (t_success &&
        t_param != nil)
	{
		ctxt . LegacyThrow(EE_INVOKE_TOOMANYARGS);
		t_success = false;
	}
	
    OXTValueRef t_result;
    t_result = nil;
    if (t_success &&
        OXTScriptCallHandlerInInstance(*t_instance, p_message, t_arguments . Ptr(), t_arguments . Size(), t_result))
    {
        t_param = p_parameters;
        for(uindex_t i = 0; i < t_arg_count && t_success; i++)
        {
            OXTHandlerTypeFieldMode t_mode;
            t_mode = OXTHandlerTypeInfoGetParameterMode(t_signature, i);
            
            if (t_mode != kOXTHandlerTypeFieldModeIn)
            {
                OXTContainer t_container;
                if (t_param -> evalcontainer(ctxt, t_container))
                {
                    if (!OXTExtensionConvertToScriptType(ctxt, t_arguments[i]) ||
                        !t_container.set(ctxt, t_arguments[i]))
                        t_success = false;
                }
                else
                    t_param -> set_argument(ctxt, t_arguments[i]);
            }
            
            t_param = t_param -> getnext();
        }
        
        if (t_success &&
            !OXTExtensionConvertToScriptType(ctxt, t_result))
        {
            t_success = false;
        }
        
        if (t_success)
            OXTScriptResultSetValue(t_result);
        
        if (t_result != nil)
            OXTValueRelease(t_result);
    }
    else
        t_success = false;
    
    for(uindex_t i = 0; i < t_arguments.Size(); i++)
        if (t_arguments[i] != nil)
            OXTValueRelease(t_arguments[i]);
    
    // If we failed, then catch the error and create a suitable OXTerror unwinding.
    if (t_success)
        return ES_NORMAL;
	
	// If the exec context is already in error, use that. An LCB error may
	// be pending as well (a parameter that couldn't be converted throws one
	// before the type error): drop it, or the next LCB call would find it
	// and fail with it.
	if (ctxt . HasError())
	{
		OXTAutoErrorRef t_pending_error;
		OXTErrorCatch(&t_pending_error);
		return ES_ERROR;
	}
	
    return OXTExtensionCatchError(ctxt);
}

////////////////////////////////////////////////////////////////////////////////

Exec_stat OXTExtensionCatchError(OXTExecContext& ctxt)
{
    OXTAutoErrorRef t_error;
    if (!OXTErrorCatch(&t_error))
    {
        OXTLog("Error state indicated with no error having been thrown");
        return ES_ERROR;
    }

	uindex_t t_num_frames = OXTErrorGetDepth(*t_error);
	for (uindex_t t_depth = 0; t_depth < t_num_frames; ++t_depth)
	{
		if (t_depth == 0)
		{
			ctxt . LegacyThrow(EE_EXTENSION_ERROR_DOMAIN, OXTErrorGetDomain(*t_error));
			ctxt . LegacyThrow(EE_EXTENSION_ERROR_DESCRIPTION, OXTErrorGetMessage(*t_error));
		}
		ctxt . LegacyThrow(EE_EXTENSION_ERROR_FILE, OXTErrorGetTargetAtLevel(*t_error, t_depth));
		ctxt . LegacyThrow(EE_EXTENSION_ERROR_LINE, OXTErrorGetRowAtLevel(*t_error, t_depth));
		ctxt . LegacyThrow(EE_EXTENSION_ERROR_COLUMN, OXTErrorGetColumnAtLevel(*t_error, t_depth));
	}
    
    return ES_ERROR;
}

// OXT-Beyond: p_lists is the handler-local sequencesAsLists, under which an
// array marked as a sequence becomes a List, at any depth below p_input,
// and p_input itself unless p_keep_array (OXTExecContext)
static bool __script_ensure_names_are_strings(OXTValueRef p_input, OXTValueRef& r_output, bool p_lists = false, bool p_keep_array = false);
static bool __script_try_to_convert_to_boolean(OXTExecContext& ctxt, bool p_optional, OXTValueRef& x_value, bool& r_converted);
static bool __script_try_to_convert_to_number(OXTExecContext& ctxt, bool p_optional, OXTValueRef& x_value, bool& r_converted);
static bool __script_try_to_convert_to_string(OXTExecContext& ctxt, OXTValueRef& x_value, bool& r_converted);
static bool __script_try_to_convert_to_data(OXTExecContext& ctxt, OXTValueRef& x_value, bool& r_converted);
static bool __script_try_to_convert_to_array(OXTExecContext& ctxt, OXTValueRef& x_value, bool& r_converted);
static bool __script_try_to_convert_to_list(OXTExecContext& ctxt, OXTValueRef& x_value, bool& r_converted);
static bool __script_try_to_convert_to_record(OXTExecContext& ctxt, OXTTypeInfoRef p_type, OXTValueRef& x_value, bool& r_converted);
static bool __script_try_to_convert_to_foreign(OXTExecContext& ctxt, OXTTypeInfoRef p_type, OXTValueRef& x_value, bool& r_converted);

static bool OXTExtensionThrowUnrepresentableValueError(OXTValueRef p_value)
{
    return OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("unrepresentable value"), nil);
}

static bool OXTExtensionThrowTypeConversionError(OXTTypeInfoRef p_type, OXTValueRef p_value)
{
    return OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("cannot convert value"), nil);
}

// This methods translates a value from the extension world to one which is
// usable in the scripting world.
//
// The mapping is as follows:
//   Null -> Null
//   Boolean -> Boolean
//   Number -> Number
//   String -> String
//   Name -> Name
//   Data -> Data
//   ProperList -> Array with numeric keys starting at 1, marked as a
//                 sequence (OXT-Beyond: OXTArrayKindMark, which "is strictly
//                 a sequence" sees, and which the handler-local
//                 sequencesAsLists turns back into a List on the way in)
//   Record -> Array with keys the same as the record's fields
//   ForeignValue -> error
//   Handler -> error
//   Error -> error
//   Custom -> error
//
// Any conversion errors are thrown using OXTErrorThrow.
//
bool OXTExtensionConvertToScriptType(OXTExecContext& ctxt, OXTValueRef& x_value)
{
    // OXT-Beyond: no room for as many arrays and lists as there are in each other
    char t_here;
    if (OXTCallStackIsNearlyFull(&t_here))
        return OXTErrorThrowOutOfMemory();
    
    switch(OXTValueGetTypeCode(x_value))
    {
        // These map across with no conversion.
        case kOXTValueTypeCodeNull:
        case kOXTValueTypeCodeBoolean:
        case kOXTValueTypeCodeNumber:
        case kOXTValueTypeCodeString:
        case kOXTValueTypeCodeName:
        case kOXTValueTypeCodeData:
            return true;
        
        case kOXTValueTypeCodeArray:
        {
            // We start off with no new value - we only create a new array if one
            // of the elements changes.
            OXTAutoArrayRef t_mutated_value;
            
            OXTNameRef t_key;
            OXTValueRef t_element;
            uintptr_t t_iterator;
            t_iterator = 0;
            while(OXTArrayIterate((OXTArrayRef)x_value, t_iterator, t_key, t_element))
            {
                // 'Copy' the value (as we don't own it).
                OXTAutoValueRef t_new_element;
                t_new_element = t_element;
                
                // Attempt to convert it to a script type.
                if (!OXTExtensionConvertToScriptType(ctxt, InOut(t_new_element)))
                    return false;
                
                // If the value has changed then we must do a store.
                if (*t_new_element != t_element)
                {
                    // If we haven't had to change anything yet, we must copy the original
                    // array.
                    if (*t_mutated_value == nil)
                    {
                        if (!OXTArrayMutableCopy((OXTArrayRef)x_value, Out(t_mutated_value)))
                            return false;
                    }
                    
                    // Store the element in the array.
                    if (!OXTArrayStoreValue(In(t_mutated_value), true, t_key, In(t_new_element)))
                        return false;
                    
                    continue;
                }
    
                // If we get here then we haven't had to mutate the input array yet
                // and this element has not changed through conversion so there is
                // nothing to do!
                
                continue;
            }
            
            // If we get here then all is well. If we had to mutate the input value
            // then return it in x_value (after releasing the original value since
            // it is an inout).
            if (*t_mutated_value != nil)
                OXTValueAssignAndRelease(x_value, (OXTValueRef)t_mutated_value . Take());
        }
        return true;
            
        // ProperLists map to sequences (arrays with numeric keys)
        case kOXTValueTypeCodeProperList:
        {
            OXTArrayRef t_array;
            if (!OXTArrayCreateMutable(t_array))
                return false;
            // OXT-Beyond: it was a List, so it is marked as a sequence
            // (an empty List too, which a key-count cannot tell from any
            // other empty array). The mark is invisible to the script
            // that was written before it: "is" ignores it, and nothing
            // that compiled before reads it
            if (!OXTArraySetKindMark(t_array, kOXTArrayKindMarkSequence))
            {
                OXTValueRelease(t_array);
                return false;
            }
            for(uindex_t i = 0; i < OXTProperListGetLength((OXTProperListRef)x_value); i++)
            {
                // 'Copy' the value (as we don't own it).
                OXTAutoValueRef t_new_element;
                t_new_element = OXTProperListFetchElementAtIndex((OXTProperListRef)x_value, i);
                
                // Attempt to convert it to a script type.
                if (!OXTExtensionConvertToScriptType(ctxt, InOut(t_new_element)))
                {
                    OXTValueRelease(t_array);
                    return false;
                }
                
                if (!OXTArrayStoreValueAtIndex(t_array, i + 1, *t_new_element))
                {
                    OXTValueRelease(t_array);
                    return false;
                }
            }
            if (!OXTArrayCopyAndRelease(t_array, t_array))
            {
                OXTValueRelease(t_array);
                return false;
            }
            OXTValueRelease(x_value);
            x_value = t_array;
        }
        return true;
            
        // Records map to arrays
        case kOXTValueTypeCodeRecord:
        {
            OXTArrayRef t_array;
            if (!OXTArrayCreateMutable(t_array))
                return false;
            
            OXTNameRef t_field_name;
            OXTValueRef t_field_value;
            uintptr_t t_iterator;
            t_iterator = 0;
            while(OXTRecordIterate((OXTRecordRef)x_value, t_iterator, t_field_name, t_field_value))
            {
                if (!OXTExtensionConvertToScriptType(ctxt, t_field_value))
                {
                    // TODO: Augment error
                    OXTValueRelease(t_array);
                    return false;
                }
                
                if (!OXTArrayStoreValue(t_array, false, t_field_name, t_field_value))
                {
                    OXTValueRelease(t_array);
                    return false;
                }
            }
            
            if (!OXTArrayCopyAndRelease(t_array, t_array))
            {
                OXTValueRelease(t_array);
                return false;
            }
            
            OXTValueRelease(x_value);
            x_value = t_array;
        }
        return true;
            
        case kOXTValueTypeCodeForeignValue:
        {
            // Get the type info for the foreign value so we can find its bridge
            // type
            OXTTypeInfoRef t_foreign_type = OXTValueGetTypeInfo(x_value);
            const OXTForeignTypeDescriptor* t_desc = OXTForeignTypeInfoGetDescriptor(t_foreign_type);
            if (t_desc->bridgetype == nil)
                break;

            // Import the type
            OXTValueRef t_imported;
            if (!t_desc->doimport(t_desc, OXTForeignValueGetContentsPtr(x_value), false, t_imported))
                return false;

            // Recursively convert to a script type
            if (!OXTExtensionConvertToScriptType(ctxt, t_imported))
            {
                OXTValueRelease(t_imported);
                return false;
            }
            
            OXTValueAssignAndRelease(x_value, t_imported);
        }
        return true;

        // The rest have no conversion
        default:
            break;
    }
    
    return OXTExtensionThrowUnrepresentableValueError(x_value);
}

// This method translates a value in the script world to one of a specified type
// in the extension world. The translation follows the normal script type-conversion
// rules.
//
// We use our own versions of conversion to ensure error handling is appropriate.
// (In particular, we must distinguish between not converting because of a type
// error and not converting because of some other error - i.e. oom).
bool OXTExtensionTryToConvertFromScriptType(OXTExecContext& ctxt, OXTTypeInfoRef p_as_type, OXTValueRef& x_value, bool& r_converted)
{
    OXTResolvedTypeInfo t_resolved_type;
    if (!OXTTypeInfoResolve(p_as_type, t_resolved_type))
		return false;
    
    if (t_resolved_type . named_type == kOXTAnyTypeInfo)
    {
        OXTValueRef t_revised_element;
        if (!__script_ensure_names_are_strings(x_value, t_revised_element, ctxt . GetSequencesAsLists()))
            return false;
        
        if (t_revised_element != nil)
            OXTValueAssignAndRelease(x_value, t_revised_element);
        
        r_converted = true;
    }
    else if (t_resolved_type . named_type == kOXTBooleanTypeInfo)
    {
        if (!__script_try_to_convert_to_boolean(ctxt, t_resolved_type . is_optional, x_value, r_converted))
            return false;
    }
    else if (t_resolved_type . named_type == kOXTNumberTypeInfo)
    {
        if (!__script_try_to_convert_to_number(ctxt, t_resolved_type . is_optional, x_value, r_converted))
            return false;
    }
    else if (t_resolved_type . named_type == kOXTStringTypeInfo)
    {
        if (!__script_try_to_convert_to_string(ctxt, x_value, r_converted))
            return false;
    }
    else if (t_resolved_type . named_type == kOXTDataTypeInfo)
    {
        if (!__script_try_to_convert_to_data(ctxt, x_value, r_converted))
            return false;
    }
    else if (t_resolved_type . named_type == kOXTArrayTypeInfo)
    {
        if (!__script_try_to_convert_to_array(ctxt, x_value, r_converted))
            return false;
    }
    else if (t_resolved_type . named_type == kOXTProperListTypeInfo)
    {
        if (!__script_try_to_convert_to_list(ctxt, x_value, r_converted))
            return false;
    }
    else if (OXTTypeInfoIsRecord(t_resolved_type . type))
    {
        if (!__script_try_to_convert_to_record(ctxt, t_resolved_type . named_type, x_value, r_converted))
            return false;
    }
    else if (OXTTypeInfoIsForeign(t_resolved_type . type))
    {
        if (!__script_try_to_convert_to_foreign(ctxt, t_resolved_type . named_type, x_value, r_converted))
            return false;
    }
    else
    {
        // If we don't recognise the type - we cannot convert it!
        r_converted = false;
    }
    
    return true;
}

bool OXTExtensionConvertFromScriptType(OXTExecContext& ctxt, OXTTypeInfoRef p_as_type, OXTValueRef& x_value)
{
    bool t_converted;
    if (!OXTExtensionTryToConvertFromScriptType(ctxt, p_as_type, x_value, t_converted))
        return false;
    
    if (t_converted)
        return true;
    
    return OXTExtensionThrowTypeConversionError(p_as_type, x_value);
}

// Ensure that if the input value is a name it comes out as a string.
// Ensure that if the input value is an array, all elements that are names (recursed)
// come out as strings.
// If r_output is nil, then no mutation occurred; otherwise it is the mutated value.
//
// OXT-Beyond: with p_lists (the handler-local sequencesAsLists), an array
// marked as a sequence whose keys are still 1 to N, or which is empty,
// becomes a List of its elements, each made ready the same way; unless it
// is p_input and p_keep_array, where an Array is what LCB asked for. An
// array with no mark, or marked as a dictionary, stays an array, as every
// array did before; so does one whose keys an edit took out of 1 to N.
static bool __script_ensure_names_are_strings(OXTValueRef p_input, OXTValueRef& r_output, bool p_lists, bool p_keep_array)
{
    // OXT-Beyond: no room for as many arrays as there are in each other
    char t_here;
    if (OXTCallStackIsNearlyFull(&t_here))
        return OXTErrorThrowOutOfMemory();
    
    if (OXTValueGetTypeCode(p_input) == kOXTValueTypeCodeName)
    {
        r_output = OXTValueRetain(OXTNameGetString((OXTNameRef)p_input));
        return true;
    }
    
    if (p_lists && !p_keep_array &&
        OXTValueGetTypeCode(p_input) == kOXTValueTypeCodeArray &&
        OXTArrayGetKindMark((OXTArrayRef)p_input) == kOXTArrayKindMarkSequence &&
        (OXTArrayIsEmpty((OXTArrayRef)p_input) || OXTArrayIsSequence((OXTArrayRef)p_input)))
    {
        OXTAutoProperListRef t_list;
        if (!OXTProperListCreateMutable(Out(t_list)))
            return false;

        for(uindex_t i = 1; i <= OXTArrayGetCount((OXTArrayRef)p_input); i++)
        {
            OXTValueRef t_element;
            if (!OXTArrayFetchValueAtIndex((OXTArrayRef)p_input, i, t_element))
                return OXTExtensionThrowTypeConversionError(kOXTProperListTypeInfo, p_input);

            OXTAutoValueRef t_revised_element;
            if (!__script_ensure_names_are_strings(t_element, &t_revised_element, true))
                return false;

            if (!OXTProperListPushElementOntoBack(In(t_list), *t_revised_element == nil ? t_element : In(t_revised_element)))
                return false;
        }

        if (!t_list . MakeImmutable())
            return false;

        r_output = (OXTValueRef)t_list . Take();
        return true;
    }

    if (OXTValueGetTypeCode(p_input) == kOXTValueTypeCodeArray)
    {
        OXTAutoArrayRef t_mutated_input;
        
        OXTNameRef t_key;
        OXTValueRef t_element;
        uintptr_t t_iterator;
        t_iterator = 0;
        while(OXTArrayIterate((OXTArrayRef)p_input, t_iterator, t_key, t_element))
        {
            // Ensure the element's names are all strings.
            OXTAutoValueRef t_mutated_element;
            if (!__script_ensure_names_are_strings(t_element, Out(t_mutated_element), p_lists))
                return false;
            
            // If something changed then we must replace the existing value.
            if (*t_mutated_element != nil)
            {
                // First make sure we have a copy of the original to mutate.
                if (*t_mutated_input == nil)
                {
                    if (!OXTArrayMutableCopy((OXTArrayRef)p_input, Out(t_mutated_input)))
                        return false;
                }
                
                // Now store the value.
                if (!OXTArrayStoreValue(In(t_mutated_input), true, t_key, In(t_mutated_element)))
                    return false;
                
                // We are done for this element.
                continue;
            }
            
            // If we get here then nothing has changed, so there's nothing to do.
        }
        
        // Either return the original or the mutated version depending on whether
        // any of its elements mutated.
        if (*t_mutated_input == nil)
            r_output = nil;
        else
            r_output = t_mutated_input . Take();
        
        return true;
    }
    
    // If no changes are made, return nil for the output.
    r_output = nil;
    
    return true;
}

// Convert a script value to a boolean following standard lax-scripting rules.
static bool __script_try_to_convert_to_boolean(OXTExecContext& ctxt, bool p_optional, OXTValueRef& x_value, bool& r_converted)
{
    // If it is already a boolean, we are done.
    if (OXTValueGetTypeCode(x_value) == kOXTValueTypeCodeBoolean)
    {
        r_converted = true;
        
        return true;
    }
    
    // Try to convert to a string.
    bool t_is_string;
    if (!__script_try_to_convert_to_string(ctxt, x_value, t_is_string))
        return false;
    
    // If we succeeded in getting a string, see if it is suitable.
    if (t_is_string)
    {
        // If the value is the empty string and we are optional, then assign null.
        if (OXTStringIsEmpty((OXTStringRef)x_value) && p_optional)
        {
            OXTValueAssign((OXTNullRef&)x_value, kOXTNull);
            
            r_converted = true;
            
            return true;
        }
     
        // If the string is 'true', then assign true.
        if (OXTStringIsEqualTo((OXTStringRef)x_value, kOXTTrueString, kOXTStringOptionCompareCaseless))
        {
            OXTValueAssign((OXTBooleanRef&)x_value, kOXTTrue);
            
            r_converted = true;
            
            return true;
        }
        
        // If the string is 'false', then assign false.
        if (OXTStringIsEqualTo((OXTStringRef)x_value, kOXTFalseString, kOXTStringOptionCompareCaseless))
        {
            OXTValueAssign((OXTBooleanRef&)x_value, kOXTFalse);
            
            r_converted = true;
            
            return true;
        }
    }
    
    // We failed to convert.
    r_converted = false;
    
    return true;
}

// Convert a script value to a number following standard lax-scripting rules.
static bool __script_try_to_convert_to_number(OXTExecContext& ctxt, bool p_optional, OXTValueRef& x_value, bool& r_converted)
{
    // If it is already a number, we are done.
    if (OXTValueGetTypeCode(x_value) == kOXTValueTypeCodeNumber)
    {
        r_converted = true;
        
        return true;
    }
    
    // Otherwise convert to a string and attempt to parse.
    bool t_is_string;
    if (!__script_try_to_convert_to_string(ctxt, x_value, t_is_string))
        return false;
    
    // If converted is true then we have a string.
    if (t_is_string)
    {
        // If the value is the empty string and we are optional, then assign null.
        if (OXTStringIsEmpty((OXTStringRef)x_value) && p_optional)
        {
            OXTValueAssign((OXTNullRef&)x_value, kOXTNull);
            
            r_converted = true;
            
            return true;
        }
        
        // Now try to convert the string to a number.
        double t_numeric_value;
        if (OXTTypeConvertStringToReal((OXTStringRef)x_value, t_numeric_value, ctxt . GetConvertOctals()))
        {
            OXTValueRef t_number;
            if (!OXTNumberCreateWithReal(t_numeric_value, (OXTNumberRef&)t_number))
                return false;
            
            OXTValueRelease(x_value);
            x_value = t_number;
            
            r_converted = true;
            
            return true;
        }
    }
    
    // We failed to convert.
    r_converted = false;
    
    return true;
}

static bool __script_try_to_convert_to_string(OXTExecContext& ctxt, OXTValueRef& x_value, bool& r_converted)
{
    // If it is already a string, we are done.
    if (OXTValueGetTypeCode(x_value) == kOXTValueTypeCodeString)
    {
        r_converted = true;
        
        return true;
    }
    
    // If it is a name, then assign the name's string.
    if (OXTValueGetTypeCode(x_value) == kOXTValueTypeCodeName)
    {
        OXTValueAssign((OXTStringRef&)x_value, OXTNameGetString((OXTNameRef)x_value));
        
        r_converted = true;
        
        return true;
    }
    
    // If it is a binary string, then decode as native.
    if (OXTValueGetTypeCode(x_value) == kOXTValueTypeCodeData)
    {
        if (!OXTStringDecodeAndRelease((OXTDataRef)x_value, kOXTStringEncodingNative, false, (OXTStringRef&)x_value))
            return false;
        
        r_converted = true;
        
        return true;
    }

    // If it is a boolean, then return the appropriate string.
    if (OXTValueGetTypeCode(x_value) == kOXTValueTypeCodeBoolean)
    {
        OXTValueAssign((OXTStringRef&)x_value, x_value == kOXTTrue ? kOXTTrueString : kOXTFalseString);
        
        r_converted = true;
        
        return true;
    }
    
    // If it is a number then, format it as a string.
    if (OXTValueGetTypeCode(x_value) == kOXTValueTypeCodeNumber)
    {
		OXTNumberRef t_number = static_cast<OXTNumberRef>(x_value);
		OXTAutoStringRef t_string;
		if (OXTNumberIsInteger(t_number))
		{
			if (!OXTStringFormat(&t_string, "%d", OXTNumberFetchAsInteger(t_number)))
				return false;
			if (!OXTStringSetNumericValue(*t_string, OXTNumberFetchAsReal(t_number)))
				return false;
		}
		else
		{
			if (!OXTU_r8tos(OXTNumberFetchAsReal(t_number),
			               ctxt.GetNumberFormatWidth(),
			               ctxt.GetNumberFormatTrailing(),
			               ctxt.GetNumberFormatForce(),
			               &t_string))
				return false;
		}
		OXTValueRelease(x_value);
		x_value = OXTValueRetain(*t_string);
		r_converted = true;
		return true;
    }
    
    // If it is an array, then decode as the empty string.
    if (OXTValueGetTypeCode(x_value) == kOXTValueTypeCodeArray)
    {
        OXTValueAssign((OXTStringRef&)x_value, kOXTEmptyString);
        
        r_converted = true;
        
        return true;
    }
    
    // If it is null, then decode as the empty string.
    if (OXTValueGetTypeCode(x_value) == kOXTValueTypeCodeNull)
    {
        OXTValueAssign((OXTStringRef&)x_value, kOXTEmptyString);
        
        r_converted = true;
        
        return true;
    }
    
    // We failed to convert.
    r_converted = false;
    return true;
}

static bool __script_try_to_convert_to_data(OXTExecContext& ctxt, OXTValueRef& x_value, bool& r_converted)
{
    // If it is already a data, we are done.
    if (OXTValueGetTypeCode(x_value) == kOXTValueTypeCodeData)
    {
        r_converted = true;
        
        return true;
    }
    
    // Otherwise try to convert to a string.
    bool t_is_string;
    if (!__script_try_to_convert_to_string(ctxt, x_value, t_is_string))
        return false;
    
    // If we now have a string, then we can make it data.
    if (t_is_string)
    {
        OXTDataRef t_data;
        if (!OXTDataConvertStringToData((OXTStringRef)x_value, t_data))
            return false;
        
        OXTValueRelease(x_value);
        x_value = t_data;
        
        r_converted = true;
        
        return true;
    }
    
    // We failed to convert.
    
    r_converted = false;
    
    return true;
}

static bool __script_try_to_convert_to_array(OXTExecContext& ctxt, OXTValueRef& x_value, bool& r_converted)
{
    // If it is already an array, we are done.
    if (OXTValueGetTypeCode(x_value) == kOXTValueTypeCodeArray)
    {
        OXTValueRef t_mutated_value;
        if (!__script_ensure_names_are_strings(x_value, t_mutated_value, ctxt . GetSequencesAsLists(), true))
            return false;
        
        if (t_mutated_value != nil)
            OXTValueAssignAndRelease(x_value, t_mutated_value);
        
        r_converted = true;
        
        return true;
    }
    
    // Otherwise try to convert to a string.
    bool t_is_string;
    if (!__script_try_to_convert_to_string(ctxt, x_value, t_is_string))
        return false;
    
    // If we managed to convert to a string, then it becomes the empty
    // array.
    if (t_is_string)
    {
        OXTValueAssign((OXTArrayRef&)x_value, kOXTEmptyArray);
        
        r_converted = true;
        
        return true;
    }
    
    // We failed to convert.
    r_converted = false;
    
    return true;
}

static bool __script_try_to_convert_to_list(OXTExecContext& ctxt, OXTValueRef& x_value, bool& r_converted)
{
    // If we are already a proper list then we are done.
    // (This case should never be hit at the moment as script world doesn't
    // do properlists!).
    if (OXTValueGetTypeCode(x_value) == kOXTValueTypeCodeProperList)
    {
        r_converted = true;
        
        return true;
    }
    
    // Otherwise we try to convert to an array.
    bool t_is_array;
    if (!__script_try_to_convert_to_array(ctxt, x_value, t_is_array))
        return false;
	
	// If we managed to convert to an array, and the array is empty then we
	// can convert.
	if (t_is_array &&
		OXTArrayIsEmpty((OXTArrayRef)x_value))
	{
		OXTValueAssign(x_value, (OXTValueRef)kOXTEmptyProperList);
		r_converted = true;
		return true;
	}
	
    // If we managed to convert to an array, and the array is a sequence
    // we can convert.
    if (t_is_array && OXTArrayIsSequence((OXTArrayRef)x_value))
    {
        OXTAutoProperListRef t_proper_list;
        if (!OXTProperListCreateMutable(Out(t_proper_list)))
            return false;
        
        for(uindex_t i = 0; i < OXTArrayGetCount((OXTArrayRef)x_value); i++)
        {
            // The keys are 1 to N, so this finds every element; if it
            // ever does not, the array is not a list.
            OXTValueRef t_element;
            if (!OXTArrayFetchValueAtIndex((OXTArrayRef)x_value, i + 1, t_element))
            {
                r_converted = false;
                return true;
            }
            
            // Deal with the name/string issue.
            OXTAutoValueRef t_revised_element;
            if (!__script_ensure_names_are_strings(t_element, &t_revised_element, ctxt . GetSequencesAsLists()))
                return false;
                
            if (!OXTProperListPushElementOntoBack(In(t_proper_list), *t_revised_element == nil ? t_element : In(t_revised_element)))
                return false;
        }
        
        if (!t_proper_list . MakeImmutable())
            return false;
        
        OXTValueAssignAndRelease(x_value, (OXTValueRef)t_proper_list . Take());
        
        r_converted = true;

        return true;
    }
    
    // We failed to convert.
    r_converted = false;
    
    return true;
}

static bool __script_try_to_convert_to_record(OXTExecContext& ctxt, OXTTypeInfoRef p_type, OXTValueRef& x_value, bool& r_converted)
{
    // If the value is already of the given type, then we are done.
    // (This case should never be hit at the moment as script world doesn't
    // do records!).
    if (OXTValueGetTypeInfo(x_value) == p_type)
    {
        r_converted = true;
        
        return true;
    }
    
    // Otherwise we try to convert to an array.
    bool t_is_array;
    if (!__script_try_to_convert_to_array(ctxt, x_value, t_is_array))
        return false;
    
    // If we managed to convert to an array, then we attempt to convert to
    // a record.
    if (t_is_array)
    {
        uindex_t t_field_count;
        t_field_count = OXTRecordTypeInfoGetFieldCount(p_type);
        
        // If the number of fields in the array is the same as that in the record
        // then we can continue.
        if (OXTArrayGetCount((OXTArrayRef)x_value) == t_field_count)
        {
            OXTRecordRef t_record;
            if (!OXTRecordCreateMutable(p_type, t_record))
                return false;
            
            for(uindex_t i = 0; i < t_field_count; i++)
            {
                OXTNameRef t_field_name;
                t_field_name = OXTRecordTypeInfoGetFieldName(p_type, i);
                
                // If the given field isn't in the array, we can't convert.
                OXTValueRef t_field_value;
                if (!OXTArrayFetchValue((OXTArrayRef)x_value, false, t_field_name, t_field_value))
                {
                    OXTValueRelease(t_record);
                    
                    r_converted = false;
                    
                    return true;
                }
                
                OXTTypeInfoRef t_field_type;
                t_field_type = OXTRecordTypeInfoGetFieldType(p_type, i);
                
                // If the given field's value can't be converted to the target type,
                // we can't convert. (Note that we retain the field value as TryToConvert
                // will convert in place if it can).
                OXTValueRetain(t_field_value);
                
                // If conversion throws an error, propagate.
                bool t_is_field_type;
                if (!OXTExtensionTryToConvertFromScriptType(ctxt, t_field_type, t_field_value, t_is_field_type))
                {
                    OXTValueRelease(t_field_value);
                    OXTValueRelease(t_record);
                    return false;
                }
                
                // If it is not the field type, conversion failed.
                if (!t_is_field_type)
                {
                    OXTValueRelease(t_field_value);
                    OXTValueRelease(t_record);
                    
                    r_converted = false;
                    
                    return true;
                }
                
                // Finally, try to store the value in the record.
                if (!OXTRecordStoreValue(t_record, t_field_name, t_field_value))
                {
                    OXTValueRelease(t_field_value);
                    OXTValueRelease(t_record);
                    return false;
                }
                
                OXTValueRelease(t_field_value);
            }
            
            if (!OXTRecordCopyAndRelease(t_record, t_record))
            {
                OXTValueRelease(t_record);
                return false;
            }
            
            OXTValueRelease(x_value);
            x_value = t_record;
            
            r_converted = true;
            
            return true;
        }
    }
    
    r_converted = false;
    
    return true;
}

static bool __script_try_to_convert_to_foreign(OXTExecContext& ctxt, OXTTypeInfoRef p_type, OXTValueRef& x_value, bool& r_converted)
{
    // If the value is already of the given type, then we are done.
    // (This case should never be hit at the moment as script world doesn't
    // do foreign values!).
    if (OXTValueGetTypeInfo(x_value) == p_type)
    {
        r_converted = true;
        
        return true;
    }
    
    // Fetch the type descriptor so we can check for a bridging type.
    const OXTForeignTypeDescriptor *t_descriptor;
    t_descriptor = OXTForeignTypeInfoGetDescriptor(p_type);
    
    // If the bridging type is null, then there is no bridge.
    if (t_descriptor -> bridgetype == kOXTNullTypeInfo)
    {
        r_converted = false;
        
        return true;
    }
    
    // Otherwise, attempt to conver to the bridging type.
    bool t_is_bridge;
    if (!OXTExtensionTryToConvertFromScriptType(ctxt, t_descriptor -> bridgetype, x_value, t_is_bridge))
        return false;
    
    // If we don't have the bridging type we can't convert.
    if (!t_is_bridge)
    {
        r_converted = false;
        
        return true;
    }
    
    // Otherwise we can now try to export.
    OXTValueRef t_foreign_value;
    if (!OXTForeignValueExport(p_type, x_value, (OXTForeignValueRef&)t_foreign_value))
        return false;
    
    // If we got this far, we succeeded!
    OXTValueRelease(x_value);
    x_value = t_foreign_value;
    
    r_converted = true;
    
    return true;
}

////////////////////////////////////////////////////////////////////////////////

bool
OXTExtensionInitialize(void)
{
	// Initialize static variables
	OXTextensions = nil;
	OXTextensionschanged = false;
	OXTextensionshandlermap = nil;

    OXTScriptSetLoadLibraryCallback(OXTEngineLoadLibrary);
    OXTScriptSetCallStackCallback(OXTCallStackIsNearlyFull);
    
    return OXTScriptForEachBuiltinModule([](void *p_context, OXTScriptModuleRef p_module) {
        if (OXTScriptIsModuleALibrary(p_module) ||
            OXTScriptIsModuleAWidget(p_module))
        {
            return OXTEngineAddExtensionFromModule(p_module);
        }

        return true;
    }, nullptr);
}

void
OXTExtensionFinalize(void)
{
    while(OXTextensions != nullptr)
    {
        /* Unlink the extension from the global list */
        OXTLoadedExtension *t_ext = OXTextensions;
        OXTextensions = OXTextensions->next;
        
        /* Free the extensions */
        __OXTEngineFreeExtension(t_ext);
    }
    
    if (OXTextensionshandlermap != nil)
		OXTValueRelease(OXTextensionshandlermap);
	OXTextensionshandlermap = nil;
}


////////////////////////////////////////////////////////////////////////////////
