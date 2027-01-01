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

#include "libscript/script.h"
#include "script-private.h"

#include "foundation-auto.h"

////////////////////////////////////////////////////////////////////////////////

OXTTypeInfoRef kOXTScriptVariableUsedBeforeAssignedErrorTypeInfo;
OXTTypeInfoRef kOXTScriptInvalidReturnValueErrorTypeInfo;
OXTTypeInfoRef kOXTScriptInvalidVariableValueErrorTypeInfo;
OXTTypeInfoRef kOXTScriptInvalidArgumentValueErrorTypeInfo;
OXTTypeInfoRef kOXTScriptNotABooleanValueErrorTypeInfo;
OXTTypeInfoRef kOXTScriptNotAStringValueErrorTypeInfo;
OXTTypeInfoRef kOXTScriptWrongNumberOfArgumentsErrorTypeInfo;
OXTTypeInfoRef kOXTScriptForeignHandlerBindingErrorTypeInfo;
OXTTypeInfoRef kOXTScriptMultiInvokeBindingErrorTypeInfo;
OXTTypeInfoRef kOXTScriptTypeBindingErrorTypeInfo;
OXTTypeInfoRef kOXTScriptNoMatchingHandlerErrorTypeInfo;
OXTTypeInfoRef kOXTScriptCannotSetReadOnlyPropertyErrorTypeInfo;
OXTTypeInfoRef kOXTScriptPropertyUsedBeforeAssignedErrorTypeInfo;
OXTTypeInfoRef kOXTScriptInvalidPropertyValueErrorTypeInfo;
OXTTypeInfoRef kOXTScriptNotAHandlerValueErrorTypeInfo;
OXTTypeInfoRef kOXTScriptHandlerNotFoundErrorTypeInfo;
OXTTypeInfoRef kOXTScriptPropertyNotFoundErrorTypeInfo;

////////////////////////////////////////////////////////////////////////////////

struct OXTBuiltinModule
{
    OXTBuiltinModule *next;
    OXTScriptModuleRef handle;
    const unsigned char *data;
    long size;
    bool (*initializer)(void);
    void (*finalizer)(void);
    void **builtins;
};

static OXTBuiltinModule *s_builtin_modules = nil;
static OXTScriptModuleRef s_builtin_module = nil;
static OXTScriptLoadLibraryCallback s_load_library_callback = nil;
static OXTScriptCallStackCallback s_call_stack_callback = nil;

extern "C" OXT_DLLEXPORT_DEF void OXTScriptRegisterBuiltinModule(OXTBuiltinModule *p_module)
{
    if (p_module -> next != nullptr)
    {
        return;
    }
    
    p_module->next = s_builtin_modules;
    s_builtin_modules = p_module;
}

static OXTSLibraryRef s_libscript_library = nullptr;

bool OXTScriptInitialize(void)
{
    if (!OXTSLibraryCreateWithAddress(reinterpret_cast<void *>(OXTScriptInitialize),
                                     s_libscript_library))
    {
        return false;
    }

    for(OXTBuiltinModule *t_module = s_builtin_modules; t_module != nullptr; t_module = t_module->next)
    {
        OXTStreamRef t_stream;
        if (!OXTMemoryInputStreamCreate(t_module->data, t_module->size, t_stream))
            return false;
        
        if (!OXTScriptCreateModuleFromStream(t_stream, t_module->handle))
            return false;
        
        OXTScriptConfigureBuiltinModule(t_module->handle,
                                       t_module->initializer,
                                       t_module->finalizer,
                                       t_module->builtins);
        
        OXTValueRelease(t_stream);
    }
    
    // This block creates all the default errors
    {
		if (!OXTNamedErrorTypeInfoCreate(OXTNAME("livecode.lang.VariableUsedBeforeAssignedError"), OXTNAME("runtime"), OXTSTR("Variables must be assigned before being used - variable %{variable} in %{module}.%{handler}"), kOXTScriptVariableUsedBeforeAssignedErrorTypeInfo))
			return false;
		if (!OXTNamedErrorTypeInfoCreate(OXTNAME("livecode.lang.ReturnValueTypeError"), OXTNAME("runtime"), OXTSTR("Value is not of correct type for return - expected type %{type} when returning from %{module}.%{handler}"), kOXTScriptInvalidReturnValueErrorTypeInfo))
			return false;
		if (!OXTNamedErrorTypeInfoCreate(OXTNAME("livecode.lang.VariableValueTypeError"), OXTNAME("runtime"), OXTSTR("Value is not of correct type for assignment to variable - expected type %{type} for assigning to variable %{variable} in %{module}.%{handler}"), kOXTScriptInvalidVariableValueErrorTypeInfo))
			return false;
		if (!OXTNamedErrorTypeInfoCreate(OXTNAME("livecode.lang.ArgumentValueTypeError"), OXTNAME("runtime"), OXTSTR("Value is not of correct type for passing as argument - expected type %{type} for passing to parameter %{parameter} of %{module}.%{handler}"), kOXTScriptInvalidArgumentValueErrorTypeInfo))
			return false;
		if (!OXTNamedErrorTypeInfoCreate(OXTNAME("livecode.lang.NotABooleanValueError"), OXTNAME("runtime"), OXTSTR("Value is not a boolean"), kOXTScriptNotABooleanValueErrorTypeInfo))
			return false;
		if (!OXTNamedErrorTypeInfoCreate(OXTNAME("livecode.lang.NotAStringValueError"), OXTNAME("runtime"), OXTSTR("Value is not a string"), kOXTScriptNotAStringValueErrorTypeInfo))
			return false;
		if (!OXTNamedErrorTypeInfoCreate(OXTNAME("livecode.lang.WrongNumberOfArgumentsError"), OXTNAME("runtime"), OXTSTR("Wrong number of arguments passed to handler %{module}.%{handler}"), kOXTScriptWrongNumberOfArgumentsErrorTypeInfo))
			return false;
		if (!OXTNamedErrorTypeInfoCreate(OXTNAME("livecode.lang.ForeignHandlerBindingError"), OXTNAME("runtime"), OXTSTR("Unable to bind foreign handler %{module}.%{handler}"), kOXTScriptForeignHandlerBindingErrorTypeInfo))
			return false;
		if (!OXTNamedErrorTypeInfoCreate(OXTNAME("livecode.lang.PolymorphicHandlerBindingError"), OXTNAME("runtime"), OXTSTR("Unable to bind appropriate handler"), kOXTScriptMultiInvokeBindingErrorTypeInfo))
			return false;
		if (!OXTNamedErrorTypeInfoCreate(OXTNAME("livecode.lang.NoMatchingHandlerError"), OXTNAME("runtime"), OXTSTR("No matching handler for arguments with types (%{types}) - possible handlers (%{handlers})"), kOXTScriptNoMatchingHandlerErrorTypeInfo))
			return false;
		if (!OXTNamedErrorTypeInfoCreate(OXTNAME("livecode.lang.CannotSetReadOnlyPropertyError"), OXTNAME("runtime"), OXTSTR("Cannot set read-only property %{module}.%{property}"), kOXTScriptCannotSetReadOnlyPropertyErrorTypeInfo))
			return false;
		if (!OXTNamedErrorTypeInfoCreate(OXTNAME("livecode.lang.PropertyUsedBeforeAssignedError"), OXTNAME("runtime"), OXTSTR("Properties must be set before begin used - property %{module}.%{property}"), kOXTScriptPropertyUsedBeforeAssignedErrorTypeInfo))
			return false;
		if (!OXTNamedErrorTypeInfoCreate(OXTNAME("livecode.lang.PropertyValueTypeError"), OXTNAME("runtime"), OXTSTR("Value is not of correct type for setting property - expected type %{type} for setting property %{module}.%{property}"), kOXTScriptInvalidPropertyValueErrorTypeInfo))
			return false;
		if (!OXTNamedErrorTypeInfoCreate(OXTNAME("livecode.lang.NotAHandlerValueError"), OXTNAME("runtime"), OXTSTR("Value is not a handler"), kOXTScriptNotAHandlerValueErrorTypeInfo))
			return false;
		if (!OXTNamedErrorTypeInfoCreate(OXTNAME("livecode.lang.HandlerNotFoundError"), OXTNAME("runtime"), OXTSTR("No handler %{handler} in module %{module}"), kOXTScriptHandlerNotFoundErrorTypeInfo))
			return false;
		if (!OXTNamedErrorTypeInfoCreate(OXTNAME("livecode.lang.PropertyNotFoundError"), OXTNAME("runtime"), OXTSTR("No property %{property} in module %{module}"), kOXTScriptPropertyNotFoundErrorTypeInfo))
			return false;
    }

    for(OXTBuiltinModule *t_module = s_builtin_modules; t_module != nullptr; t_module = t_module->next)
    {
        // (One that can't be used says why to what needs it)
        (void)OXTScriptEnsureModuleIsUsable(t_module->handle);
    }
    
    s_load_library_callback = nullptr;
    s_call_stack_callback = nullptr;
    
    return true;
}

extern "C" bool __builtin___Initialize(void)
{
    return true;
}

extern "C" void __builtin___Finalize(void)
{
}

void OXTScriptFinalize(void)
{
    for(OXTBuiltinModule *t_module = s_builtin_modules; t_module != nullptr; t_module = t_module->next)
    {
        OXTScriptReleaseModule(t_module->handle);
    }
    OXTScriptReleaseModule(s_builtin_module);
    
    OXTValueRelease(s_libscript_library);
}

void OXTScriptSetLoadLibraryCallback(OXTScriptLoadLibraryCallback p_callback)
{
    s_load_library_callback = p_callback;
}

void OXTScriptSetCallStackCallback(OXTScriptCallStackCallback p_callback)
{
    s_call_stack_callback = p_callback;
}

bool OXTScriptIsCallStackNearlyFull(void)
{
    char t_here;
    return s_call_stack_callback != nullptr &&
        s_call_stack_callback(&t_here);
}

bool OXTScriptLoadLibrary(OXTScriptModuleRef p_module, OXTStringRef p_name, OXTSLibraryRef& r_library)
{
    // If the library name is empty, then we want libscript's library.
    if (OXTStringIsEmpty(p_name))
    {
        r_library = OXTValueRetain(s_libscript_library);
        return true;
    }
    
    // If there is a callback, then use that.
    if (s_load_library_callback != nullptr)
    {
        return s_load_library_callback(p_module,
                                       p_name,
                                       r_library);
    }
    
    // Otherwise, just use the name as is.
    return OXTSLibraryCreateWithPath(p_name,
                                    r_library);
}

bool
OXTScriptForEachBuiltinModule(OXTScriptForEachBuiltinModuleCallback p_callback,
                             void *p_context)
{
    for(OXTBuiltinModule *t_module = s_builtin_modules; t_module != nullptr; t_module = t_module -> next)
    {
        if (!p_callback(p_context, t_module->handle))
        {
            return false;
        }
    }
    
    return true;
}

OXTSLibraryRef OXTScriptGetLibrary(void)
{
    return s_libscript_library;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTScriptCreateObject(OXTScriptObjectKind p_kind, size_t p_size, OXTScriptObject*& r_object)
{
    OXTScriptObject *self;
    if (!OXTMemoryAllocate(p_size, self))
        return false;
    
#ifdef _DEBUG
    self -> __object_marker__ = __OXTSCRIPTOBJECT_MARKER__;
#endif
    
    self -> references = 1;
    self -> kind = p_kind;
    
    OXTMemoryClear(self + 1, p_size - sizeof(OXTScriptObject));
    
    r_object = self;
    
    return true;
}

void OXTScriptDestroyObject(OXTScriptObject *self)
{
    __OXTScriptValidateObject__(self);
    
    switch(self -> kind)
    {
        case kOXTScriptObjectKindNone:
            break;
        case kOXTScriptObjectKindPackage:
            OXTScriptDestroyPackage((OXTScriptPackage *)self);
            break;
        case kOXTScriptObjectKindModule:
            OXTScriptDestroyModule((OXTScriptModule *)self);
            break;
        case kOXTScriptObjectKindInstance:
            OXTScriptDestroyInstance((OXTScriptInstance *)self);
            break;
            
        default:
            __OXTScriptAssert__(false, "invalid kind");
            break;
    }
    
    OXTMemoryDeallocate(self);
}

OXTScriptObject *OXTScriptRetainObject(OXTScriptObject *self)
{
    __OXTScriptValidateObject__(self);
    
    self -> references += 1;

    return self;
}

void OXTScriptReleaseObject(OXTScriptObject *self)
{
    __OXTScriptValidateObject__(self);
    
    __OXTScriptAssert__(self -> references > 0, "invalid reference count");
    
    self -> references -= 1;
    
    if (self -> references == 0)
        OXTScriptDestroyObject(self);
}

uint32_t OXTScriptGetRetainCountOfObject(OXTScriptObject *self)
{
	__OXTScriptValidateObject__(self);
	
	return self -> references;
}

////////////////////////////////////////////////////////////////////////////////

void OXTScriptReleaseObjectArray(OXTScriptObject **p_elements, uindex_t p_count)
{
    for(uindex_t i = 0; i < p_count; i++)
        OXTScriptReleaseObject(p_elements[i]);
}

////////////////////////////////////////////////////////////////////////////////

void __OXTScriptValidateObjectFailed__(OXTScriptObject *object, const char *function, const char *file, int line)
{
    OXTLog("NOT A SCRIPT OBJECT - %p, %s, %s, %d", object, function, file, line);
    abort();
}

void __OXTScriptValidateObjectAndKindFailed__(OXTScriptObject *object, OXTScriptObjectKind kind, const char *function, const char *file, int line)
{
    OXTLog("NOT A CORRECT OBJECT - %p, %d, %s, %s, %d", object, kind, function, file, line);
    abort();
}

void __OXTScriptAssertFailed__(const char *label, const char *expr, const char *function, const char *file, int line)
{
    OXTLog("FAILURE - %s, %s, %s, %s, %d", label, expr, function, file, line);
    abort();
}

////////////////////////////////////////////////////////////////////////////////
