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
#include <foundation-system.h>

#include "ffi.h"

#include "libscript/script.h"
#include "libscript/script-auto.h"
#include "script-private.h"
#include "script-bytecode.hpp"

////////////////////////////////////////////////////////////////////////////////

// This is the module of themost recent LCB stack frame on the current thread's
// stack. It is set before and after a foreign handler call so that the native
// code can get some element of context.
static OXTScriptModuleRef s_current_module = nil;

static void __OXTScriptInternalHandlerDetach(OXTHandlerRef p_handler);

static OXTScriptWidgetEnterCallback s_widget_enter_callback = nullptr;
static OXTScriptWidgetLeaveCallback s_widget_leave_callback = nullptr;

void
OXTScriptSetWidgetBarrierCallbacks(OXTScriptWidgetEnterCallback p_entry,
                                  OXTScriptWidgetLeaveCallback p_leave)
{
    s_widget_enter_callback = p_entry;
    s_widget_leave_callback = p_leave;
}

////////////////////////////////////////////////////////////////////////////////

bool
OXTScriptCreateInstanceOfModule(OXTScriptModuleRef p_module,
							   OXTScriptInstanceRef& r_instance)
{
    bool t_success;
    t_success = true;
    
    OXTScriptInstanceRef t_instance;
    t_instance = nil;
    
    // If the module is not usable, then we cannot create an instance.
    if (t_success)
        if (!p_module -> is_usable)
            return false;
    
    // If this is a module which shares a single instance, then return that if we have
    // one.
    if (p_module -> module_kind != kOXTScriptModuleKindWidget &&
        p_module -> shared_instance != nil)
    {
        r_instance = OXTScriptRetainInstance(p_module -> shared_instance);
        return true;
    }
    
    // Attempt to create a script object.
    if (t_success)
        t_success = OXTScriptCreateObject(kOXTScriptObjectKindInstance, t_instance);

    // Now associate the script object with the module (so the 'slots' field make sense).
    if (t_success)
    {
        t_instance -> module = OXTScriptRetainModule(p_module);
    }
    
    // Now allocate the slots field.
    if (t_success)
        t_success = OXTMemoryNewArray(p_module -> slot_count, t_instance -> slots);
    
    if (t_success)
    {
        /* Loop over all of the variables of the module, initialising
         * the corresponding slot to a default value of the
         * appropriate type, if available. */
	    for (uindex_t i = 0; i < p_module->definition_count; ++i)
	    {
		    if (p_module->definitions[i]->kind != kOXTScriptDefinitionKindVariable)
			    continue; /* Not a variable */

		    OXTScriptVariableDefinition *t_variable =
			    static_cast<OXTScriptVariableDefinition *>(p_module->definitions[i]);

		    uindex_t t_slot_index = t_variable->slot_index;
		    /* COMPUTE CHECK */ __OXTScriptAssert__(t_slot_index < p_module->slot_count,
		                                           "computed variable slot out of range");

		    OXTTypeInfoRef t_type = p_module->types[t_variable->type]->typeinfo;
		    if (nil == t_type)
			    continue; /* Variable is untyped */

		    OXTValueRef t_default = OXTTypeInfoGetDefault(t_type);
		    if (nil == t_default)
			    continue; /* Type has no default value */

		    t_instance->slots[t_slot_index] = OXTValueRetain(t_default);
	    }

        // If this is a module which shares its instance, then add a link to it.
        // (Note this is weak reference - we don't retain, otherwise we would have
        //  a cycle!).
        if (p_module -> module_kind != kOXTScriptModuleKindWidget)
            p_module -> shared_instance = t_instance;
        
        r_instance = t_instance;
    }
    else
        OXTScriptDestroyObject(t_instance);
    
    return t_success;
}

void
OXTScriptDestroyInstance(OXTScriptInstanceRef self)
{
    __OXTScriptValidateObjectAndKind__(self, kOXTScriptObjectKindInstance);
    
    // If the object had slots initialized, then free them.
    if (self -> slots != nil)
    {
        for(uindex_t i = 0; i < self -> module -> slot_count; i++)
            OXTValueRelease(self -> slots[i]);
        OXTMemoryDeleteArray(self -> slots);
    }
    
    // If the instance has handler-refs, then free them. Another module may have kept
    // one of them: it can no longer be called then.
    for(uindex_t i = 0; i < self -> handler_count; i++)
    {
        __OXTScriptInternalHandlerDetach(self -> handlers[i] . value);
        OXTValueRelease(self -> handlers[i] . value);
    }
    OXTMemoryDeleteArray(self -> handlers);
    
    // If the instance has a module, and this is the shared instance then set
    // the shared instance field to nil.
    if (self -> module != nil &&
        self -> module -> shared_instance == self)
        self -> module -> shared_instance = nil;
    
    // If the instance was associated with its module, then release it.
    if (self -> module != nil)
        OXTScriptReleaseModule(self -> module);
    
    // The rest of the deallocation is handled by OXTScriptDestroyObject.
}

////////////////////////////////////////////////////////////////////////////////

OXTScriptInstanceRef
OXTScriptRetainInstance(OXTScriptInstanceRef self)
{
    __OXTScriptValidateObjectAndKind__(self, kOXTScriptObjectKindInstance);
    
    return (OXTScriptInstanceRef)OXTScriptRetainObject(self);
}

void
OXTScriptReleaseInstance(OXTScriptInstanceRef self)
{
	if (nil == self)
		return;

    __OXTScriptValidateObjectAndKind__(self, kOXTScriptObjectKindInstance);
    
    OXTScriptReleaseObject(self);
}

////////////////////////////////////////////////////////////////////////////////

void
OXTScriptSetInstanceHostPtr(OXTScriptInstanceRef self, void *p_host_ptr)
{
    self->host_ptr = p_host_ptr;
}

////////////////////////////////////////////////////////////////////////////////

OXTScriptModuleRef
OXTScriptGetModuleOfInstance(OXTScriptInstanceRef self)
{
    return self -> module;
}

////////////////////////////////////////////////////////////////////////////////

static bool
__OXTHandlerTypeInfoConformsToPropertyGetter(OXTTypeInfoRef p_typeinfo)
{
	return OXTHandlerTypeInfoGetParameterCount(p_typeinfo) == 0 &&
			OXTHandlerTypeInfoGetReturnType(p_typeinfo) != kOXTNullTypeInfo;
}

static bool
__OXTHandlerTypeInfoConformsToPropertySetter(OXTTypeInfoRef p_typeinfo)
{
	return OXTHandlerTypeInfoGetParameterCount(p_typeinfo) == 1 &&
			OXTHandlerTypeInfoGetParameterMode(p_typeinfo, 0) == kOXTHandlerTypeFieldModeIn;
}

// The error for a property whose getter or setter is none of its module's variables, nor
// a handler of it that can be one. (The module comes from another compiler, or is damaged)
static bool
__OXTScriptThrowPropertyNotUsableError(OXTScriptInstanceRef p_instance,
									  OXTNameRef p_property)
{
	return OXTErrorThrowGenericWithMessage(OXTSTR("property %{module}.%{property} is not usable"),
										  "module", p_instance->module->name,
										  "property", p_property,
										  nil);
}

static bool
__OXTScriptCallHandlerDefinitionInInstance(OXTScriptInstanceRef self,
										  OXTScriptHandlerDefinition *p_handler_def,
										  OXTValueRef *p_arguments,
										  uindex_t p_argument_count,
										  OXTValueRef* r_value)
{
    // The handler may unload its extension, or delete the widget that it is of.
    OXTAutoScriptInstanceRef t_held(self);
    
    if (!self->module->licensed)
        return OXTErrorThrowGeneric(OXTSTR("extension not licensed"));
    
    void *t_cookie = nullptr;
    
    if (self->module->module_kind == kOXTScriptModuleKindWidget)
    {
        if (s_widget_enter_callback != nullptr)
        {
            t_cookie = s_widget_enter_callback(self,
                                               self->host_ptr);
        }
    }

    OXTScriptModuleRef t_previous = OXTScriptSetCurrentModule(self->module);
	
    OXTScriptExecuteContext t_execute_ctxt;
	t_execute_ctxt.Enter(self,
						 p_handler_def,
	                     OXTMakeSpan(p_arguments, p_argument_count),
						 r_value);
	
	while(t_execute_ctxt.Step())
	{
		OXTScriptBytecodeExecute(t_execute_ctxt);
	}
	
    if (self->module->module_kind == kOXTScriptModuleKindWidget)
    {
        if (s_widget_leave_callback != nullptr)
        {
            s_widget_leave_callback(self,
                                    self->host_ptr,
                                    t_cookie);
        }
    }
    
    OXTScriptSetCurrentModule(t_previous);

	if (!t_execute_ctxt.Leave())
	{
		return false;
	}
	
	return true;
}

static bool
__OXTScriptGetVariablePropertyInInstance(OXTScriptInstanceRef self,
										OXTScriptVariableDefinition *p_variable_def,
										OXTValueRef& r_value)
{
	OXTValueRef t_value =
		self->slots[p_variable_def->slot_index];
	
	r_value = t_value != nil ? OXTValueRetain(t_value)
						     : t_value;
	
	return true;
}

static bool
__OXTScriptGetHandlerPropertyInInstance(OXTScriptInstanceRef self,
									   OXTScriptHandlerDefinition *p_handler_def,
									   OXTValueRef& r_value)
{
	return __OXTScriptCallHandlerDefinitionInInstance(self,
													 p_handler_def,
													 nil,
													 0,
													 &r_value);
}

static bool
__OXTScriptSetVariablePropertyInInstance(OXTScriptInstanceRef self,
										OXTScriptVariableDefinition *p_variable_def,
										OXTValueRef p_value)
{
	// BRIDGE: This should bridge (convert) the type if necessary.
	OXTValueAssign(self->slots[p_variable_def->slot_index],
				  p_value);
	
	return true;
}

static bool
__OXTScriptSetHandlerPropertyInInstance(OXTScriptInstanceRef self,
									   OXTScriptHandlerDefinition *p_handler_def,
									   OXTValueRef p_value)
{
	return __OXTScriptCallHandlerDefinitionInInstance(self,
													 p_handler_def,
													 &p_value,
													 1,
													 nil);
}

bool
OXTScriptGetPropertyInInstance(OXTScriptInstanceRef self,
							  OXTNameRef p_property,
							  OXTValueRef& r_value)
{
	__OXTScriptValidateObjectAndKind__(self,
									  kOXTScriptObjectKindInstance);
	
	// Lookup the definition (throws if not found).
	OXTScriptPropertyDefinition *t_property_def;
	if (!OXTScriptLookupPropertyDefinitionInModule(self->module,
												  p_property,
												  t_property_def))
		
	{
		return OXTScriptThrowPropertyNotFoundError(self,
												  p_property);
	}
	
	OXTScriptDefinition *t_getter;
	t_getter = t_property_def->getter != 0 ? self->module->definitions[t_property_def->getter - 1] : nil;
	
	if (t_getter == nil)
	{
		return __OXTScriptThrowPropertyNotUsableError(self,
													 p_property);
	}
	
	switch(t_getter->kind)
	{
		case kOXTScriptDefinitionKindVariable:
		{
			OXTValueRef t_value;
			if (!__OXTScriptGetVariablePropertyInInstance(self,
														 static_cast<OXTScriptVariableDefinition *>(t_getter),
														 t_value))
			{
				return false;
			}
			
			if (t_value == nil)
			{
				return OXTScriptThrowPropertyUsedBeforeAssignedError(self,
																	t_property_def);
			}
			
			r_value = t_value;
		}
		break;
				
		case kOXTScriptDefinitionKindHandler:
		{
			OXTTypeInfoRef t_getter_signature =
				self->module->types[static_cast<OXTScriptHandlerDefinition*>(t_getter)->type]->typeinfo;
			if (!__OXTHandlerTypeInfoConformsToPropertyGetter(t_getter_signature))
			{
				return __OXTScriptThrowPropertyNotUsableError(self,
															 p_property);
			}
			
			if (!__OXTScriptGetHandlerPropertyInInstance(self,
														static_cast<OXTScriptHandlerDefinition *>(t_getter),
														r_value))
			{
				return false;
			}
		}
		break;
				
		default:
			return __OXTScriptThrowPropertyNotUsableError(self,
														 p_property);
	}
				
	return true;
}

bool
OXTScriptSetPropertyInInstance(OXTScriptInstanceRef self,
							  OXTNameRef p_property,
							  OXTValueRef p_value)
{
	__OXTScriptValidateObjectAndKind__(self,
									  kOXTScriptObjectKindInstance);
	
	// Lookup the definition (throws if not found).
	OXTScriptPropertyDefinition *t_property_def;
	if (!OXTScriptLookupPropertyDefinitionInModule(self->module,
												  p_property,
												  t_property_def))
		
	{
		return OXTScriptThrowPropertyNotFoundError(self,
												  p_property);
	}
	
	OXTScriptDefinition *t_setter;
	t_setter = t_property_def->setter != 0 ? self->module->definitions[t_property_def->setter - 1] : nil;
	
    // If there is no setter for the property then this is an error.
    if (t_setter == nil)
        return OXTScriptThrowCannotSetReadOnlyPropertyError(self, p_property);
    
	OXTTypeInfoRef t_property_type;
	switch(t_setter->kind)
	{
		case kOXTScriptDefinitionKindVariable:
		{
			t_property_type = self->module->types[static_cast<OXTScriptVariableDefinition*>(t_setter)->type]->typeinfo;
		}
		break;
			
		case kOXTScriptDefinitionKindHandler:
		{
			OXTTypeInfoRef t_setter_signature =
				self->module->types[static_cast<OXTScriptHandlerDefinition*>(t_setter)->type]->typeinfo;
			
			if (!__OXTHandlerTypeInfoConformsToPropertySetter(t_setter_signature))
			{
				return __OXTScriptThrowPropertyNotUsableError(self,
															 p_property);
			}
			
			t_property_type = OXTHandlerTypeInfoGetParameterType(t_setter_signature,
																0);
		}
		break;
			
		default:
			return __OXTScriptThrowPropertyNotUsableError(self,
														 p_property);
	}
	
	// Check the type passed in conforms to the required type of the
	// property here so that it generates a more useful error message.
	if (!OXTTypeInfoConforms(OXTValueGetTypeInfo(p_value),
							t_property_type))
	{
		return OXTScriptThrowInvalidValueForPropertyError(self,
														 t_property_def,
		                                                 t_property_type,
														 p_value);
	}
	
	switch(t_setter->kind)
	{
		case kOXTScriptDefinitionKindVariable:
		{
			if (!__OXTScriptSetVariablePropertyInInstance(self,
														 static_cast<OXTScriptVariableDefinition *>(t_setter),
														 p_value))
			{
				return false;
			}
		}
		break;
			
		case kOXTScriptDefinitionKindHandler:
		{
			if (!__OXTScriptSetHandlerPropertyInInstance(self,
														static_cast<OXTScriptHandlerDefinition *>(t_setter),
														p_value))
			{
				return false;
			}
		}
		break;
			
		default:
		{
			__OXTScriptUnreachable__("inconsistency with definition kind in property setting");
			return false;
		}
		break;
	}
	
	return true;

}

bool
OXTScriptCallHandlerInInstanceInternal(OXTScriptInstanceRef self,
									  OXTScriptHandlerDefinition *p_handler_def,
									  OXTValueRef *p_arguments,
									  uindex_t p_argument_count,
									  OXTValueRef& r_value)
{
	return __OXTScriptCallHandlerDefinitionInInstance(self,
													 p_handler_def,
													 p_arguments,
													 p_argument_count,
													 &r_value);
}

bool
OXTScriptCallHandlerInInstance(OXTScriptInstanceRef self,
							  OXTNameRef p_handler,
							  OXTValueRef *p_arguments,
							  uindex_t p_argument_count,
							  OXTValueRef& r_value)
{
	__OXTScriptValidateObjectAndKind__(self,
									  kOXTScriptObjectKindInstance);
	
	OXTScriptHandlerDefinition *t_handler_def;
	if (!OXTScriptLookupHandlerDefinitionInModule(self->module,
												 p_handler,
												 t_handler_def))
	{
		return OXTScriptThrowHandlerNotFoundError(self,
												 p_handler);
	}
	
	return OXTScriptCallHandlerInInstanceInternal(self,
												 t_handler_def,
												 p_arguments,
												 p_argument_count,
												 r_value);
}

bool
OXTScriptCallHandlerInInstanceIfFound(OXTScriptInstanceRef self,
									 OXTNameRef p_handler,
									 OXTValueRef *p_arguments,
									 uindex_t p_argument_count,
									 OXTValueRef& r_value)
{
	__OXTScriptValidateObjectAndKind__(self,
									  kOXTScriptObjectKindInstance);
	
	OXTScriptHandlerDefinition *t_handler_def;
	if (!OXTScriptLookupHandlerDefinitionInModule(self->module,
												 p_handler,
												 t_handler_def))
	{
		r_value = OXTValueRetain(kOXTNull);
		return true;
	}

	return OXTScriptCallHandlerInInstanceInternal(self,
												 t_handler_def,
												 p_arguments,
												 p_argument_count,
												 r_value);
}

////////////////////////////////////////////////////////////////////////////////

// This method resolves the binding string in the foreign function. The format is:
//   [lang:][library>][class.]function[!calling]
//
// lang - one of c, cpp, objc or java. If not present, it is taken to be c.
// library - the library to load the symbol from. If not present, it is taken to be the
//   main executable.
// class - only valid for cpp, objc, or java. If not present, it is taken to be no class.
// function - the name of the function or method.
// calling - the calling convention, if not present it is taken to be the platform default.
//
// The calling conventions are:
//   default (sysv on 32-bit unix intel, unix64 on 64-bit unix intel, win64 on 64-bit windows, cdelc on 32-bit windows)
//   stdcall (windows 32-bit)
//   thiscall (windows 32-bit)
//   fastcall (windows 32-bit)
//   cdecl (windows 32-bit)
//   pascal (windows 32-bit)
//   register (windows 32-bit)
// If a windows calling convention is specified, it is taken to be 'default' on
// other platforms.
//

// Split x_string at p_char, returning the portion up to the char, or the end
// of the string in r_field. The source string x_string is replaced with the
// remainder of the string.
// i.e. Split("foo.bar", '.'):
//        x_string = "bar", r_field = "foo"
//
static bool
__OXTScriptSplitForeignBindingString(OXTStringRef& x_string,
									codepoint_t p_char,
									OXTStringRef& r_field)
{
	OXTStringRef t_head, t_tail;
	if (!OXTStringDivideAtChar(x_string,
							  p_char,
							  kOXTStringOptionCompareExact,
							  t_head,
							  t_tail))
	{
		return false;
	}
	
    OXTValueRelease(x_string);
    if (!OXTStringIsEmpty(t_tail))
	{
		r_field = t_head;
		x_string = t_tail;
	}
	else
	{
		r_field = t_tail;
		x_string = t_head;
	}
	
	return true;
}

static bool __split_function_signature(OXTStringRef p_string, OXTStringRef& r_function, OXTStringRef& r_arguments, OXTStringRef& r_return)
{
	OXTAutoStringRef t_head, t_args, t_return;
	uindex_t t_open_bracket_offset, t_close_bracket_offset;
	if (!OXTStringFirstIndexOfChar(p_string, '(', 0, kOXTStringOptionCompareExact, t_open_bracket_offset) ||
		!OXTStringFirstIndexOfChar(p_string, ')', 0, kOXTStringOptionCompareExact, t_close_bracket_offset))
	{
		r_function = OXTValueRetain(p_string);
		r_arguments = OXTValueRetain(kOXTEmptyString);
		r_return = OXTValueRetain(kOXTEmptyString);
		return true;
	}
	
	if (!OXTStringCopySubstring(p_string, OXTRangeMakeMinMax(t_open_bracket_offset, t_close_bracket_offset + 1), &t_args))
		return false;
	
	if (!OXTStringCopySubstring(p_string, OXTRangeMake(t_close_bracket_offset + 1, UINDEX_MAX), &t_return))
		return false;
	
	if (!OXTStringCopySubstring(p_string, OXTRangeMake(0, t_open_bracket_offset), &t_head))
		return false;
	
	r_arguments = OXTValueRetain(*t_args);
	r_return = OXTValueRetain(*t_return);
	r_function = OXTValueRetain(*t_head);
	return true;
}

// Resolve the call type
static OXTJavaCallType __OXTScriptGetJavaCallType(OXTStringRef p_class, OXTStringRef p_function, OXTStringRef p_calling)
{
    if (OXTStringIsEqualToCString(p_function, "new", kOXTStringOptionCompareExact))
        return OXTJavaCallTypeConstructor;
    
    if (OXTStringIsEqualToCString(p_function, "interface", kOXTStringOptionCompareExact))
        return OXTJavaCallTypeInterfaceProxy;
    
    bool t_is_static =
        OXTStringIsEqualToCString(p_calling, "static", kOXTStringOptionCompareCaseless);
    
    // If the 'class' is get or set, then the binding is for a field
    if (p_class != nullptr &&
        OXTStringIsEqualToCString(p_class, "get", kOXTStringOptionCompareExact))
    {
        if (t_is_static)
            return OXTJavaCallTypeStaticGetter;
        
        return OXTJavaCallTypeGetter;
    }

    if (p_class != nullptr &&
        OXTStringIsEqualToCString(p_class, "set", kOXTStringOptionCompareExact))
    {
        if (t_is_static)
            return OXTJavaCallTypeStaticSetter;
        
        return OXTJavaCallTypeSetter;
    }
    
    if (t_is_static)
        return OXTJavaCallTypeStatic;

    if (OXTStringIsEqualToCString(p_calling, "nonvirtual", kOXTStringOptionCompareCaseless))
        return OXTJavaCallTypeNonVirtual;
    
    if (OXTStringIsEmpty(p_calling) ||
        OXTStringIsEqualToCString(p_calling, "instance", kOXTStringOptionCompareCaseless))
        return OXTJavaCallTypeInstance;

    return OXTJavaCallTypeUnknown;
}

// Resolve the call type
static bool __OXTScriptGetThreadAffinity(OXTStringRef p_thread, OXTScriptThreadAffinity &r_thread)
{
    if (OXTStringIsEmpty(p_thread))
    {
        r_thread = kOXTScriptThreadAffinityDefault;
        return true;
    }
    
    if (OXTStringIsEqualToCString(p_thread, "ui", kOXTStringOptionCompareCaseless))
    {
        r_thread = kOXTScriptThreadAffinityUI;
        return true;
    }
    
    return OXTScriptThrowUnknownThreadAffinityError();
}

static bool
__OXTScriptResolveForeignFunctionBindingForC(OXTScriptInstanceRef p_instance,
                                            OXTScriptForeignHandlerDefinition *p_handler,
                                            OXTScriptForeignHandlerInfoRef p_info,
                                            bool* r_bound)
{
    OXTSLibraryRef t_module;
    if (!OXTScriptLoadModuleLibrary(OXTScriptGetModuleOfInstance(p_instance),
                                   p_info->c.library,
                                   t_module))
    {
        if (r_bound == nil)
        {
            return OXTScriptThrowUnableToLoadForiegnLibraryError(p_info->c.library);
        }
        
        /* An optional binding fails silently, so drop the loader's
         * reason. */
        OXTErrorReset();
        
        *r_bound = false;
        
        return true;
    }
    
    /* Resolve the symbol from the module which we've loaded */
    void *t_pointer =
            OXTSLibraryLookupSymbol(t_module,
                                   p_info->c.function);
    
    /* A nullptr pointer means that the symbol doesn't exist, so we either
     * throw an error (if in 'must' bind mode - r_bound == nullptr) or
     * indicate we succeeded, but the binding failed due to not finding the
     * symbol (r_bound != nullptr). */
    if (t_pointer == nullptr)
    {
        if (r_bound == nullptr)
        {
            return OXTScriptThrowUnableToResolveForeignHandlerError(p_instance,
                                                                   p_handler);
        }
        
        *r_bound = false;
        
        return true;
    }
    
    /* Now we must compute the libffi CIF for this C language handler. If
     * this fails, it is an error - not a failure to bind - as it indicates
     * OOM or something went wrong in libffi. */
    if (!OXTHandlerTypeInfoGetLayoutType(p_instance->module->types[p_handler->type]->typeinfo,
                                        p_info->c.call_type,
                                        p_handler->c.function_cif))
    {
        /* The above call already throws an appropriate error, so we can
         * just return false. */
        return false;
    }
    
    p_handler->c.function = t_pointer;
    
    if (r_bound != nullptr)
    {
        *r_bound = true;
    }
    
    return true;
}

static bool
__OXTScriptResolveForeignFunctionBindingForJava(OXTScriptInstanceRef p_instance,
                                               OXTScriptForeignHandlerDefinition *p_handler,
                                               OXTScriptForeignHandlerInfoRef p_info,
                                               bool* r_bound)
{
	
    OXTNewAutoNameRef t_class_name;
    if (!OXTNameCreate(p_info->java.class_name, &t_class_name))
        return false;
    
    p_handler->java.class_name = OXTValueRetain(*t_class_name);
    
    OXTTypeInfoRef t_signature = p_instance -> module -> types[p_handler -> type] -> typeinfo;
    
    p_handler->java.call_type = p_info->java.call_type;
    
    // Check that the java signature in the binding string is
    // compatible with the types of the foreign handler
    if (!OXTJavaCheckSignature(t_signature,
                              p_info->java.arguments,
                              p_info->java.return_type,
                              p_info->java.call_type) ||
        !OXTJavaVMInitialize())
    {
        if (r_bound == nullptr)
        {
            return false;
        }
        
        OXTErrorReset();
    
        *r_bound = false;
    
        return true;
    }
    
    void *t_method_id = OXTJavaGetMethodId(*t_class_name, p_info->java.method_name, p_info->java.arguments, p_info->java.return_type, p_handler -> java . call_type);
    
    if (t_method_id != nullptr)
    {
        p_handler -> java . method_id = t_method_id;
    }
    else
    {
        if (r_bound == nullptr)
        {
            return OXTScriptThrowUnableToResolveForeignHandlerError(p_instance,
                                                                   p_handler);
        }
        
        OXTErrorReset();
        
        *r_bound = false;
        
        return true;
    }
    
    if (r_bound != nullptr)
    {
        *r_bound = true;
    }
    
    return true;
}

bool OXTScriptForeignHandlerInfoParse(OXTStringRef p_binding, OXTScriptForeignHandlerInfoRef& r_self)
{
    OXTAutoCustomPointer<struct OXTScriptForeignHandlerInfo, OXTScriptForeignHandlerInfoRelease> t_info;
    t_info = new (nothrow) OXTScriptForeignHandlerInfo;
    
    t_info->language = kOXTScriptForeignHandlerLanguageUnknown;
    t_info->thread_affinity = kOXTScriptThreadAffinityDefault;
    
    if (OXTStringIsEqualToCString(p_binding,
                             "<builtin>",
                             kOXTStringOptionCompareExact))
    {
        t_info->language = kOXTScriptForeignHandlerLanguageBuiltinC;
        t_info.ReleaseTo(r_self);
        
        return true;
    }
    
    bool t_success = true;
    
    OXTAutoStringRef t_rest;
    t_success = OXTStringCopy(p_binding, &t_rest);
    
    OXTAutoStringRef t_language;
    
    if (t_success)
    {
        t_success = __OXTScriptSplitForeignBindingString(InOut(t_rest),
                                                 ':',
                                                  &t_language);
    }
    
    if (OXTStringIsEmpty(*t_language) ||
        OXTStringIsEqualToCString(*t_language,
                                 "c",
                                 kOXTStringOptionCompareExact))
    {
        OXTAutoStringRef t_library;
        OXTAutoStringRef t_function;
        OXTAutoStringRef t_calling;
        OXTAutoStringRef t_thread;
        t_success = __OXTScriptSplitForeignBindingString(InOut(t_rest),
                                                 '>',
                                                 &t_library) &&
                    __OXTScriptSplitForeignBindingString(InOut(t_rest),
                                                 '!',
                                                 &t_function) &&
                    OXTStringDivideAtChar(*t_rest,
                                  '?',
                                  kOXTStringOptionCompareExact,
                                  &t_calling,
                                  &t_thread);
        
        /* If the function is empty, but calling is not, then there must have
         * been no ! part. */
        if (t_success && OXTStringIsEmpty(*t_function) &&
            !OXTStringIsEmpty(*t_calling))
        {
            t_function.Reset(*t_calling);
            t_calling.Reset(kOXTEmptyString);
        }
        
        int t_cc = 0;
        if (t_success && !OXTStringIsEmpty(*t_calling))
        {
            OXTLog("%@", *t_calling);
            static const char *s_callconvs[] =
            {
                "default",
                "sysv",
                "stdcall",
                "thiscall",
                "fastcall",
                "cdecl",
                "pascal",
                "register",
                nil
            };
            for(t_cc = 0; s_callconvs[t_cc] != nil; t_cc++)
            {
                if (OXTStringIsEqualToCString(*t_calling,
                                             s_callconvs[t_cc],
                                             kOXTStringOptionCompareCaseless))
                    break;
            }
            
            if (s_callconvs[t_cc] == nil)
            {
                return OXTScriptThrowUnknownForeignCallingConventionError();
            }
        }
        
        if (t_success && OXTStringIsEmpty(*t_function))
        {
            return OXTScriptThrowMissingFunctionInForeignBindingError();
        }
        
        OXTScriptThreadAffinity t_thread_affinity = kOXTScriptThreadAffinityDefault;
        t_success = t_success && __OXTScriptGetThreadAffinity(*t_thread, t_thread_affinity);
        
        if (t_success)
        {
            t_info->thread_affinity = t_thread_affinity;
        
            /* The ABI for all platforms is always DEFAULT, except on 32-bit Win32
             * where it is specified as part of the signature. */
            t_info->c.call_type = (int)FFI_DEFAULT_ABI;
#if defined(_WIN32) && defined(__32_BIT__)
            t_info->c.call_type = t_cc == 0 ? (int)FFI_DEFAULT_ABI : t_cc;
#endif
            t_info->c.function = t_function.Take();
            t_info->c.library = t_library.Take();
            
            t_info->language = kOXTScriptForeignHandlerLanguageC;
        }
        
    }
    else if (OXTStringIsEqualToCString(*t_language,
                                      "objc",
                                      kOXTStringOptionCompareExact))
    {
        OXTAutoStringRef t_library;
        OXTAutoStringRef t_class;
        OXTAutoStringRef t_method;
        OXTAutoStringRef t_thread;
        
        if (t_success)
        {
            
            t_success = __OXTScriptSplitForeignBindingString(InOut(t_rest),
                                                     '>',
                                                     &t_library) &&
                        __OXTScriptSplitForeignBindingString(InOut(t_rest),
                                                     '.',
                                                     &t_class) &&
                        __OXTScriptSplitForeignBindingString(InOut(t_rest),
                                                     '?',
                                                     &t_method) &&
                        OXTStringCopy(*t_rest,
                                     &t_thread);
        }
        
        /* If method is empty, then there must have been no '?' part. */
        if (t_success && OXTStringIsEmpty(*t_method))
        {
            t_method.Reset(*t_thread);
            t_thread.Reset(kOXTEmptyString);
        }
        
        if (t_success && (*t_method == nullptr ||
            OXTStringIsEmpty(*t_method)))
        {
            return OXTScriptThrowMissingFunctionInForeignBindingError();
        }
        
        uindex_t t_selector_start = 0;
        bool t_is_class = false;
        if (t_success)
        {
            if (OXTStringGetCharAtIndex(*t_method,
                                       0) == '+')
            {
                t_is_class = true;
                t_selector_start = 1;
            }
            else if (OXTStringGetCharAtIndex(*t_method,
                                            0) == '-')
            {
                t_is_class = false;
                t_selector_start = 1;
            }
        }
        
        OXTAutoStringRef t_selector_name;
        t_success = t_success && OXTStringCopySubstring(*t_method,
                                   OXTRangeMake(t_selector_start, UINDEX_MAX),
                                                       &t_selector_name);
        
        OXTScriptThreadAffinity t_thread_affinity = kOXTScriptThreadAffinityDefault;
        t_success = t_success && __OXTScriptGetThreadAffinity(*t_thread, t_thread_affinity);
        
        if (t_success)
        {
            t_info->thread_affinity = t_thread_affinity;
            
            if (t_is_class)
            {
                t_info->objc.call_type = kOXTScriptForeignHandlerObjcCallTypeClassMethod;
            }
            else
            {
                t_info->objc.call_type = kOXTScriptForeignHandlerObjcCallTypeInstanceMethod;
            }
            
            t_info->objc.method_name = t_selector_name.Take();
            t_info->objc.class_name = t_class.Take();
            t_info->objc.library = t_library.Take();
            
            t_info->language = kOXTScriptForeignHandlerLanguageObjC;
        }
    }
    else if (OXTStringIsEqualToCString(*t_language, "java", kOXTStringOptionCompareExact))
    {
        OXTAutoStringRef t_library;
        OXTAutoStringRef t_class;
        OXTAutoStringRef t_function_string;
        OXTAutoStringRef t_calling;
        OXTAutoStringRef t_thread;
        
        t_success =
                __OXTScriptSplitForeignBindingString(InOut(t_rest),
                                                    '>',
                                                    &t_library) &&
                __OXTScriptSplitForeignBindingString(InOut(t_rest),
                                                    '.',
                                                    &t_class) &&
                __OXTScriptSplitForeignBindingString(InOut(t_rest),
                                                    '!',
                                                    &t_function_string);
        
        OXTAutoStringRef t_to_divide;
        if (t_success && !OXTStringIsEmpty(*t_function_string))
        {
            // Calling convention is not empty
            t_success = OXTStringDivideAtChar(*t_rest,
                                             '?',
                                             kOXTStringOptionCompareExact,
                                             &t_calling,
                                             &t_thread);
        }
        else if (t_success)
        {
            OXTAutoStringRef t_real_function;
            // Calling convention is empty
            t_success = OXTStringDivideAtChar(*t_rest,
                                             '?',
                                             kOXTStringOptionCompareExact,
                                             &t_real_function,
                                             &t_thread);
            t_function_string.Reset(*t_real_function);
            t_calling = kOXTEmptyString;
        }
        
        OXTAutoStringRef t_arguments, t_return, t_function;
        t_success = t_success &&
                    __split_function_signature(*t_function_string, &t_function, &t_arguments, &t_return);
        
        OXTScriptThreadAffinity t_thread_affinity = kOXTScriptThreadAffinityDefault;
        t_success = t_success && __OXTScriptGetThreadAffinity(*t_thread, t_thread_affinity);
        
        if (t_success)
        {
            t_info->java.call_type = __OXTScriptGetJavaCallType(*t_class,
                                                               *t_function,
                                                               *t_calling);
            
            if (t_info->java.call_type == OXTJavaCallTypeUnknown)
            {
                return OXTScriptThrowUnknownForeignCallingConventionError();
            }
            
            t_info->thread_affinity = t_thread_affinity;
            
            t_info->java.arguments = t_arguments.Take();
            t_info->java.return_type = t_return.Take();
            t_info->java.method_name = t_function.Take();
            t_info->java.class_name = t_library.Take();
            
            t_info->language = kOXTScriptForeignHandlerLanguageJava;
        }
    }
    
    if (t_success)
    {
        t_info.ReleaseTo(r_self);
    }
    
    return t_success;
}

void OXTScriptForeignHandlerInfoRelease(OXTScriptForeignHandlerInfoRef self)
{
    if (self == nullptr)
    {
        return;
    }
    
    switch (self->language)
    {
        case kOXTScriptForeignHandlerLanguageC:
            OXTValueRelease(self->c.function);
            OXTValueRelease(self->c.library);
            break;
        case kOXTScriptForeignHandlerLanguageObjC:
            OXTValueRelease(self->objc.class_name);
            OXTValueRelease(self->objc.method_name);
            OXTValueRelease(self->objc.library);
            break;
        case kOXTScriptForeignHandlerLanguageJava:
            OXTValueRelease(self->java.class_name);
            OXTValueRelease(self->java.method_name);
            OXTValueRelease(self->java.arguments);
            OXTValueRelease(self->java.return_type);
            break;
        case kOXTScriptForeignHandlerLanguageBuiltinC:
        case kOXTScriptForeignHandlerLanguageUnknown:
            break;
    }
    
    delete self;
}

static bool
__OXTScriptResolveForeignFunctionBinding(OXTScriptInstanceRef p_instance,
                                        OXTScriptForeignHandlerDefinition *p_handler,
										bool* r_bound)
{
    /* If the binding string is an integer, then it is a 'builtin-c' handler -
     * a shim which has been generated by lc-compile in '--outputc' mode and
     * compiled into the engine. */
    integer_t t_ordinal = 0;
    if (p_instance->module->builtins != nullptr &&
        OXTTypeConvertStringToLongInteger(p_handler->binding, t_ordinal))
    {
        p_handler->language = kOXTScriptForeignHandlerLanguageBuiltinC;
        p_handler->builtin_c.function = p_instance->module->builtins[t_ordinal];
        if (r_bound != nullptr)
        {
            *r_bound = true;
        }
        return true;
    }
    
    OXTAutoCustomPointer<struct OXTScriptForeignHandlerInfo, OXTScriptForeignHandlerInfoRelease> t_info;
    if (!OXTScriptForeignHandlerInfoParse(p_handler->binding, &t_info))
    {
        return false;
    }
    
    bool t_status = false;
    
    switch (t_info->language)
    {
        case kOXTScriptForeignHandlerLanguageC:
            t_status = __OXTScriptResolveForeignFunctionBindingForC(p_instance,
                                                               p_handler,
                                                               *t_info,
                                                               r_bound);
            break;
        case kOXTScriptForeignHandlerLanguageObjC:
#if !defined(_MACOSX)
            
            if (r_bound == nil)
            {
                t_status = OXTScriptThrowObjCBindingNotSupported();
            }
            else
            {
                *r_bound = false;
            
                t_status = true;
            }
#else
            t_status = OXTScriptResolveForeignFunctionBindingForObjC(p_instance,
                                                                       p_handler,
                                                                       *t_info,
                                                                       r_bound);
#endif
            break;
        case kOXTScriptForeignHandlerLanguageJava:
            t_status = __OXTScriptResolveForeignFunctionBindingForJava(p_instance,
                                                                  p_handler,
                                                                  *t_info,
                                                                  r_bound);
            break;
        case kOXTScriptForeignHandlerLanguageBuiltinC:
            // should have been ordinal binding
            t_status = false;
            break;
        case kOXTScriptForeignHandlerLanguageUnknown:
            t_status = OXTScriptThrowUnknownForeignLanguageError();
            break;
    }
    
    /* A handler that an optional binding could not bind stays unbound, so
     * that calling it later tries again and throws, rather than calling a
     * function it never found. */
    if (t_status &&
        (r_bound == nullptr || *r_bound))
    {
        p_handler->language = t_info->language;
        p_handler->thread_affinity = t_info->thread_affinity;
    }

    return t_status;
}

// This method attempts to bind a foreign function so it can be used. If
// binding is required (as the call is about to be executed), r_bound should be
// nil. Otherwise, it is assumed the binding is to be checked afterwards, in
// which case r_bound should be non-nil, and whether or not the binding is
// present / usable will be indicated via a true return value in that out
// parameter.
static bool
__OXTScriptPrepareForeignFunction(OXTScriptInstanceRef p_instance,
								 OXTScriptForeignHandlerDefinition *p_handler,
								 bool *r_bound)
{
    // If the handler is already bound, then do nothing.
    if (p_handler->language != kOXTScriptForeignHandlerLanguageUnknown)
    {
        if (r_bound != nullptr)
        {
            *r_bound = true;
        }
        
        return true;
    }
    
    // Attempt to resolve the foreign function binding. If r_bound == nullptr,
    // then this will fail if binding fails. If r_bound != nullptr, then *r_bound
    // will indicate whether the function was bound or not.
    if (!__OXTScriptResolveForeignFunctionBinding(p_instance,
                                                 p_handler,
                                                 r_bound))
    {
        return false;
    }
    
    // If we are 'try to bind' and the foreign binding failed, then
	// return the bound status to the caller and return.
	if (r_bound != nullptr &&
		!*r_bound)
	{
		return true;
	}
    
	return true;
}

bool
OXTScriptTryToBindForeignHandlerInInstanceInternal(OXTScriptInstanceRef p_instance,
												  OXTScriptForeignHandlerDefinition *p_handler,
												  bool& r_bound)
{
	r_bound = false;
	return __OXTScriptPrepareForeignFunction(p_instance,
											p_handler,
											&r_bound);
}

bool
OXTScriptBindForeignHandlerInInstanceInternal(OXTScriptInstanceRef p_instance,
											 OXTScriptForeignHandlerDefinition *p_handler)
{
	return __OXTScriptPrepareForeignFunction(p_instance,
											p_handler,
											nil);
}

////////////////////////////////////////////////////////////////////////////////

// This context struct, callbacks and associated functions provide an implementation
// of OXTHandler for handlers coming from libscript. It enables an OXTHandlerRef
// created from within LCB to be used 'out-of-frame' - i.e. not just from direct
// invocation within the LCB VM.

//
// The instance has the handler values of its handlers for as long as it exists
// (OXTScriptEvaluateHandlerInInstanceInternal), so they don't retain it. When it
// is destroyed, those that something else still has lose their instance.

struct __OXTScriptInternalHandlerContext
{
	// (nil once the instance is gone, and then the definition may be, too)
	OXTScriptInstanceRef instance;
	OXTScriptCommonHandlerDefinition *definition;
};

static void
__OXTScriptInternalHandlerDetach(OXTHandlerRef p_handler)
{
	__OXTScriptInternalHandlerContext *context =
		(__OXTScriptInternalHandlerContext *)OXTHandlerGetContext(p_handler);
	
	context->instance = nil;
	context->definition = nil;
}

static bool
__OXTScriptInternalHandlerInvoke(void *p_context,
								OXTValueRef *p_arguments,
								uindex_t p_argument_count,
								OXTValueRef& r_return_value)
{
	__OXTScriptInternalHandlerContext *context =
		(__OXTScriptInternalHandlerContext *)p_context;
	
	if (context->instance == nil)
		return OXTScriptThrowHandlerIsGoneError();
	
	if (context->definition->kind != kOXTScriptDefinitionKindHandler)
		return OXTErrorThrowGeneric(OXTSTR("out-of-frame indirect foreign handler calls not yet supported"));

	return OXTScriptCallHandlerInInstanceInternal(context->instance,
												 static_cast<OXTScriptHandlerDefinition *>(context->definition),
												 p_arguments,
												 p_argument_count,
												 r_return_value);
}

static bool
__OXTScriptInternalHandlerDescribe(void *p_context,
								  OXTStringRef& r_description)
{
	__OXTScriptInternalHandlerContext *context =
		(__OXTScriptInternalHandlerContext *)p_context;
	
	if (context->instance == nil)
		return OXTStringCopy(OXTSTR("<handler>"), r_description);
	
	OXTScriptModuleRef t_module;
	t_module = OXTScriptGetModuleOfInstance (context->instance);
	
	OXTNameRef t_module_name;
	t_module_name = OXTScriptGetNameOfModule (t_module);
	
	OXTNameRef t_handler_name;
	t_handler_name = OXTScriptGetNameOfDefinitionInModule(t_module,
														 context->definition);
	
	return OXTStringFormat(r_description, "%@.%@()", t_module_name, t_handler_name);
}

static bool
__OXTScriptInternalHandlerQuery(void *p_context,
                               OXTHandlerQueryType p_query,
                               void *r_info)
{
    if (p_query != kOXTHandlerQueryTypeObjcSelector)
    {
        return false;
    }
 
    __OXTScriptInternalHandlerContext *context =
        (__OXTScriptInternalHandlerContext *)p_context;
    
    if (context->instance == nil ||
        context->definition->kind != kOXTScriptDefinitionKindForeignHandler)
    {
        return false;
    }
    
    auto t_definition =
        static_cast<OXTScriptForeignHandlerDefinition *>(context->definition);
    
    if (t_definition->language != kOXTScriptForeignHandlerLanguageObjC)
    {
        return false;
    }
    
    *(void **)r_info = t_definition->objc.objc_selector;
    
    return true;
}

static OXTHandlerCallbacks __kOXTScriptInternalHandlerCallbacks =
{
	sizeof(__OXTScriptInternalHandlerContext),
	nil,
	__OXTScriptInternalHandlerInvoke,
	__OXTScriptInternalHandlerDescribe,
    __OXTScriptInternalHandlerQuery,
};

static bool
__OXTScriptInternalHandlerCreate(OXTScriptInstanceRef p_instance,
								OXTScriptCommonHandlerDefinition *p_handler_def,
								OXTHandlerRef& r_handler)
{
	OXTTypeInfoRef t_signature;
	t_signature = p_instance->module->types[p_handler_def->type]->typeinfo;
	
	// The context struct is 'moved' into the handlerref.
	__OXTScriptInternalHandlerContext t_context;
	t_context . instance = p_instance;
	t_context . definition = p_handler_def;
	
	return OXTHandlerCreate(t_signature,
						   &__kOXTScriptInternalHandlerCallbacks,
						   &t_context,
						   r_handler);
}

bool
OXTScriptHandlerIsInternal(OXTHandlerRef p_handler)
{
	return OXTHandlerGetCallbacks(p_handler) == &__kOXTScriptInternalHandlerCallbacks;
}

void
OXTScriptInternalHandlerQuery(OXTHandlerRef p_handler,
							 OXTScriptInstanceRef& r_instance,
							 OXTScriptCommonHandlerDefinition*& r_handler_def)
{
	__OXTScriptAssert__(OXTScriptHandlerIsInternal(p_handler),
					   "passed handlerref is not an script internal handler ref");
	
	__OXTScriptInternalHandlerContext *t_context =
		static_cast<__OXTScriptInternalHandlerContext *>(OXTHandlerGetContext(p_handler));
	
	r_instance = t_context->instance;
	r_handler_def = t_context->definition;
}

static uindex_t
__OXTScriptComputeHandlerIndexInInstance(OXTScriptInstanceRef p_instance,
										OXTScriptCommonHandlerDefinition *p_handler)
{
	uindex_t t_min, t_max;
	t_min = 0;
	t_max = p_instance->handler_count;
	while(t_min < t_max)
	{
		uindex_t t_mid;
		t_mid = (t_min + t_max) / 2;
		
		if (p_instance->handlers[t_mid].definition < p_handler)
			t_min = t_mid + 1;
		else
			t_max = t_mid;
	}
	
	return t_min;
}

bool
OXTScriptEvaluateHandlerInInstanceInternal(OXTScriptInstanceRef p_instance,
										  OXTScriptCommonHandlerDefinition *p_handler_def,
										  OXTHandlerRef& r_handler)
{
	// Compute the index in the handler table of p_handler; then, if it is the
	// definition we are looking for, return its previously computed value.
	uindex_t t_index;
	t_index = __OXTScriptComputeHandlerIndexInInstance(p_instance,
													  p_handler_def);
	if (t_index < p_instance->handler_count &&
		p_instance->handlers[t_index].definition == p_handler_def)
	{
		r_handler = p_instance->handlers[t_index] . value;
		return true;
	}
	
	OXTAutoValueRefBase<OXTHandlerRef> t_handler;
	if (!__OXTScriptInternalHandlerCreate(p_instance,
										 p_handler_def,
										 &t_handler))
	{
		return false;
	}
	
	// Now put the handler value into the instance's handler list. First we make
	// space in the array, then insert the value at the index we computed at the
	// start.
	if (!OXTMemoryResizeArray(p_instance->handler_count + 1,
							 p_instance->handlers,
							 p_instance->handler_count))
	{
		return false;
	}
	
	OXTMemoryMove(p_instance->handlers + t_index + 1,
				 p_instance->handlers + t_index,
				 (p_instance->handler_count - t_index - 1) * sizeof(OXTScriptHandlerValue));
	
	p_instance->handlers[t_index].definition = p_handler_def;
	p_instance->handlers[t_index].value = t_handler.Take();
	
	r_handler = p_instance->handlers[t_index].value;
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

OXTScriptModuleRef OXTScriptGetCurrentModule(void)
{
	return s_current_module;
}

OXTScriptModuleRef OXTScriptSetCurrentModule(OXTScriptModuleRef p_module)
{
    OXTScriptModuleRef t_previous = s_current_module;
    s_current_module = p_module;
    return t_previous;
}

////////////////////////////////////////////////////////////////////////////////

extern "C" bool OXT_DLLEXPORT_DEF OXTScriptBuiltinRepeatCounted(uinteger_t *x_count)
{
    if (*x_count == 0)
        return false;
    
    *x_count -= 1;
    return true;
}

extern "C" bool OXT_DLLEXPORT_DEF OXTScriptBuiltinRepeatUpToCondition(double p_counter, double p_limit)
{
    return p_counter <= p_limit;
}

extern "C" double OXT_DLLEXPORT_DEF OXTScriptBuiltinRepeatUpToIterate(double p_counter, double p_step)
{
    return p_counter + p_step;
}

extern "C" bool OXT_DLLEXPORT_DEF OXTScriptBuiltinRepeatDownToCondition(double p_counter, double p_limit)
{
    return p_counter >= p_limit;
}

extern "C" double OXT_DLLEXPORT_DEF OXTScriptBuiltinRepeatDownToIterate(double p_counter, double p_step)
{
    return p_counter + p_step;
}

extern "C" void OXT_DLLEXPORT_DEF OXTScriptBuiltinThrow(OXTStringRef p_reason)
{
    OXTErrorThrowGeneric(p_reason);
}

////////////////////////////////////////////////////////////////////////////////
