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

// The methods of Objective-C that a module of LiveCode Builder names in a foreign handler:
// how one is found, and how it is called. Only the Mac has them.

#include <foundation.h>
#include <foundation-auto.h>
#include <foundation-system.h>

#include "ffi.h"

#include "libscript/script.h"
#include "script-private.h"

#include <objc/runtime.h>
#include <objc/message.h>

extern bool OXTScriptCallObjCCatchingErrors(ffi_cif *p_cif, void (*p_function)(), void *p_result_ptr, void **p_arg_ptrs);

////////////////////////////////////////////////////////////////////////////////

/* objc:library>class.method[?thread] */
bool
OXTScriptResolveForeignFunctionBindingForObjC(OXTScriptInstanceRef p_instance,
                                             OXTScriptForeignHandlerDefinition *p_handler,
                                             OXTScriptForeignHandlerInfoRef p_info,
                                             bool *r_bound)
{
    OXTSLibraryRef t_module;
    if (!OXTScriptLoadModuleLibrary(OXTScriptGetModuleOfInstance(p_instance),
                                   p_info->objc.library,
                                   t_module))
    {
        if (r_bound == nil)
        {
            return OXTScriptThrowUnableToLoadForiegnLibraryError(p_info->objc.library);
        }
        
        /* An optional binding fails silently, so drop the loader's
         * reason. */
        OXTErrorReset();
        
        *r_bound = false;
        
        return true;
    }
    
    OXTAutoStringRefAsUTF8String t_selector_name_cstring;
    if (!t_selector_name_cstring.Lock(p_info->objc.method_name))
    {
        return false;
    }

    bool t_valid = true;
    bool t_is_dynamic = OXTStringIsEmpty(p_info->objc.class_name);
    
    bool t_is_class = p_info->objc.call_type == kOXTScriptForeignHandlerObjcCallTypeClassMethod;
    
    /* Lookup the class, to make sure it exists. */
    Class t_objc_class = nullptr;
    if (t_valid)
    {
        if (t_is_dynamic)
        {
            if (t_is_class)
            {
                /* ERROR: should be can't dynamically bind to class methods */
                t_valid = false;
            }
        }
        else
        {
            OXTAutoStringRefAsUTF8String t_class_cstring;
            if (!t_class_cstring.Lock(p_info->objc.class_name))
            {
                return false;
            }
            
            t_objc_class = objc_getClass(*t_class_cstring);
            if (t_objc_class == nullptr)
            {
                /* ERROR: should be class not found */
                t_valid = false;
            }
        }
    }
    
    /* Lookup the selector, if this doesn't work then we're not going to get
     * very far! (OOM, probably). */
    SEL t_objc_sel = sel_registerName(*t_selector_name_cstring);
    if (t_valid &&
        t_objc_sel == nullptr)
    {
        /* ERROR: objc runtime failure */
        t_valid = false;
    }
    
    uindex_t t_required_args = 0;
    
    /* Get the Method - either class or instance - from the class */
    if (t_valid && !t_is_dynamic)
    {
        if (!t_is_class)
        {
            Method t_method_info = class_getInstanceMethod(t_objc_class, t_objc_sel);
            if (t_method_info != nullptr)
            {
                t_required_args = method_getNumberOfArguments(t_method_info);
            }
            else
            {
                t_valid = false;
            }
            /* If a lookup fails, then check to see if it could be a property
             * binding. Classes such as NSUserNotification declare dynamic props
             * which means that the methods aren't present until runtime, but
             * the prop definitions are. */
            if (!t_valid &&
                OXTStringBeginsWithCString(p_info->objc.method_name, (const char_t *)"set", kOXTStringOptionCompareExact) &&
                OXTStringEndsWithCString(p_info->objc.method_name, (const char_t *)":", kOXTStringOptionCompareExact))
            {
                if (OXTStringGetLength(p_info->objc.method_name) < 255)
                {
                    char t_prop_name[256];
                    strncpy(t_prop_name, *t_selector_name_cstring + 3, strlen(*t_selector_name_cstring) - 4);
                    t_prop_name[0] = tolower(t_prop_name[0]);
                    t_prop_name[strlen(*t_selector_name_cstring) - 4] = '\0';
                    objc_property_t t_property = class_getProperty(t_objc_class, t_prop_name);
                    if (t_property != nullptr)
                    {
                        t_valid = strstr(property_getAttributes(t_property), ",R,") == nullptr;
                    }
                }
                t_required_args = 3;
            }
            else if (!t_valid &&
                     OXTStringCountChar(p_info->objc.method_name, OXTRangeMake(0, OXTStringGetLength(p_info->objc.method_name)), ':', kOXTStringOptionCompareExact) == 0)
            {
                objc_property_t t_property = class_getProperty(t_objc_class, *t_selector_name_cstring);
                if (t_property != nullptr)
                {
                    t_valid = true;
                }
                t_required_args = 2;
            }
        }
        else
        {
            Method t_method_info = class_getClassMethod(t_objc_class, t_objc_sel);
            if (t_method_info != nullptr)
            {
                t_required_args = method_getNumberOfArguments(t_method_info);
            }
            else
            {
                t_valid = false;
            }
        }
    }
    
    /* Next we must compute the cif. */
    OXTAutoCustomPointer<void, OXTMemoryDeallocate> t_layout_cif;
    ffi_cif *t_cif = nullptr;
    ffi_type *t_cif_return_type = nullptr;
    ffi_type **t_cif_arg_types = nullptr;
    unsigned int t_arg_count = 0;
    if (t_valid)
    {
        OXTTypeInfoRef t_signature = p_instance->module->types[p_handler->type]->typeinfo;
        
        /* The number of arguments used to call the bound handler */
        uindex_t t_user_arg_count =
                OXTHandlerTypeInfoGetParameterCount(t_signature);
        
        /* The number of arguments used to pass to objc_msgSend. This is 1 more
         * if an instance method (the selector); but is 2 more if a class method
         * (the class object and the selector). */
        t_arg_count = t_user_arg_count + (t_is_class ? 2 : 1);
        
        OXTTypeInfoRef t_return_type =
                OXTHandlerTypeInfoGetReturnType(t_signature);
        
        t_valid = t_arg_count == t_required_args || t_is_dynamic;
        
        OXTResolvedTypeInfo t_resolved_return_type;
        if (!OXTTypeInfoResolve(t_return_type,
                               t_resolved_return_type))
        {
            t_valid = false;
        }
        else if (t_valid)
        {
            if (t_resolved_return_type.named_type == kOXTNullTypeInfo)
            {
                t_cif_return_type = &ffi_type_void;
            }
            else if (OXTTypeInfoIsForeign(t_resolved_return_type.type))
            {
                t_cif_return_type = (ffi_type *)OXTForeignTypeInfoGetLayoutType(t_resolved_return_type.type);
            }
            else
            {
                t_cif_return_type = &ffi_type_pointer;
            }
        }
        
        unsigned int t_user_arg_index = 0;
        unsigned int t_arg_index = 0;
        
        /* Allocate memory for the handler layout (array of ffi_type*) and
         * ffi_cif. This is a single block which will contain the cif followed
         * by the type array. */
        if (t_valid)
        {
            if (!OXTMemoryAllocate(sizeof(ffi_type*) * t_arg_count + sizeof(ffi_cif),
                                  &t_layout_cif))
            {
                /* ERROR: OOM */
                t_valid = false;
            }
            else
            {
                t_cif = static_cast<ffi_cif *>(*t_layout_cif);
                t_cif_arg_types = reinterpret_cast<ffi_type **>(t_cif + 1);
                
                /* The first argument is always of pointer type - the object ptr. This
                 * is only present in the user signature if it is an instance method.*/
                t_cif_arg_types[t_arg_index] = &ffi_type_pointer;
                t_arg_index += 1;
                if (!t_is_class)
                {
                    t_user_arg_index += 1;
                }
                
                /* The second argument is always of pointer type - the SEL ptr. This is
                 * never present in the user signature. */
                t_cif_arg_types[t_arg_index] = &ffi_type_pointer;
                t_arg_index += 1;
            }
        }
        
        while(t_user_arg_index < t_user_arg_count && t_valid)
        {
            OXTHandlerTypeFieldMode t_mode =
                    OXTHandlerTypeInfoGetParameterMode(t_signature,
                                                      t_user_arg_index);

            if (t_mode != kOXTHandlerTypeFieldModeIn)
            {
                /* 'out' and 'inout' parameters are always pointers */
                t_cif_arg_types[t_arg_index] = &ffi_type_pointer;
            }
            else
            {
                OXTTypeInfoRef t_type =
                        OXTHandlerTypeInfoGetParameterType(t_signature,
                                                          t_user_arg_index);
            
                OXTResolvedTypeInfo t_resolved_type;
                if (!OXTTypeInfoResolve(t_type,
                                       t_resolved_type))
                {
                    t_valid = false;
                    break;
                }
                
                if (OXTTypeInfoIsForeign(t_resolved_type.type))
                {
                    t_cif_arg_types[t_arg_index] = (ffi_type *)OXTForeignTypeInfoGetLayoutType(t_resolved_type.type);
                }
                else
                {
                    t_cif_arg_types[t_arg_index] = &ffi_type_pointer;
                }
            }
            
            t_user_arg_index += 1;
            t_arg_index += 1;
        }
    }
    
    /* Now can prep the cif for the var-args method_invoke* calls we need to
     * make. */
    if (t_valid)
    {
        if (ffi_prep_cif(t_cif,
                             FFI_DEFAULT_ABI,
                             t_arg_count,
                             t_cif_return_type,
                             t_cif_arg_types) != FFI_OK)
        {
            /* ERROR: libffi failure */
            t_valid = false;
        }
    }
    
    if (!t_valid)
    {
        if (r_bound != nullptr)
        {
            *r_bound = false;
            return true;
        }
        
        return OXTScriptThrowUnableToResolveForeignHandlerError(p_instance, p_handler);
    }

    if (t_is_class)
    {
        p_handler->objc.call_type = kOXTScriptForeignHandlerObjcCallTypeClassMethod;
    }
    else
    {
        p_handler->objc.call_type = kOXTScriptForeignHandlerObjcCallTypeInstanceMethod;
    }
    p_handler->objc.objc_class = t_objc_class;
    p_handler->objc.objc_selector = t_objc_sel;
    p_handler->objc.function_cif = static_cast<ffi_cif*>(t_layout_cif.Release());
    
    if (r_bound != nullptr)
    {
        *r_bound = true;
    }
    
    return true;
}

////////////////////////////////////////////////////////////////////////////////

bool
OXTScriptCallObjC(OXTScriptForeignHandlerDefinition *p_handler,
                 void **p_argument_values,
                 uindex_t p_argument_count,
                 void *p_result_ptr)
{
    /* At this point we have a argument values array which will match
     * the LCB signature - depending on the call type we need to modify
     * it. */
    void *t_objc_values[kOXTScriptForeignMaxArguments];
    if (p_handler->objc.call_type == kOXTScriptForeignHandlerObjcCallTypeInstanceMethod)
    {
        /* In the case of an instance method call, we need to insert
         * the method pointer as the second argument. */
        if (p_argument_count + 1 >= kOXTScriptForeignMaxArguments)
        {
            return OXTErrorThrowOutOfMemory();
        }
        t_objc_values[0] = p_argument_values[0];
        t_objc_values[1] = &p_handler->objc.objc_selector;
        for(uindex_t i = 1; i < p_argument_count; i++)
            t_objc_values[i + 1] = p_argument_values[i];
    }
    else if (p_handler->objc.call_type == kOXTScriptForeignHandlerObjcCallTypeClassMethod)
    {
        /* In the case of a class method call, we need to insert both
         * the class, and method pointer as the first two arguments. */
        if (p_argument_count + 2 >= kOXTScriptForeignMaxArguments)
        {
            return OXTErrorThrowOutOfMemory();
        }
        
        t_objc_values[0] = &p_handler->objc.objc_class;
        t_objc_values[1] = &p_handler->objc.objc_selector;
        for(uindex_t i = 0; i < p_argument_count; i++)
            t_objc_values[i + 2] = p_argument_values[i];
    }
    
    /* There are different variants of objc_msgSend we need to use
     * depending on architecture and return type:
     *   struct return
     *     arm64: only has objc_msgSend
     *     arm: _stret if struct size > 4 bytes
     *     x86-64: _stret if struct size > 16 bytes
     *     i386: _stret if struct size >= 8 bytes or
     *           exactly 1, 2, or 4 bytes
     *   float return
     *     arm: no difference
     *     i386: _fpret
     *     x86-64: no difference
     *   double return
     *     arm: no difference
     *     i386: _fpret
     *     x86-64: no difference
     *   long double
     *     arm: no difference
     *     i386: _fpret
     *     x86-64: _fpret
     *   _Complex long double (TODO)
     *     arm: no difference
     *     i386: no difference
     *     x86-64: _fp2ret
     */
     
    ffi_cif *t_cif = (ffi_cif *)p_handler->objc.function_cif;
    void (*t_objc_msgSend)() = nullptr;
    size_t t_rsize __attribute__((unused)) = t_cif->rtype->size;
#if defined(__ARM64__)
    t_objc_msgSend = (void(*)())objc_msgSend;
#elif defined(__ARM__)
    if (t_cif->rtype->type == FFI_TYPE_STRUCT &&
        t_rsize > 4)
        t_objc_msgSend = (void(*)())objc_msgSend_stret;
    else
        t_objc_msgSend = (void(*)())objc_msgSend;
#elif defined(__X86_64__)
    /* TODO: Investigate structs containing long doubles
     * as they will not work at the moment */
    if (t_cif->rtype->type == FFI_TYPE_STRUCT &&
        t_rsize > 16)
        t_objc_msgSend = (void(*)())objc_msgSend_stret;
    else if (t_cif->rtype->type == FFI_TYPE_LONGDOUBLE)
        t_objc_msgSend = (void(*)())objc_msgSend_fpret;
    else
        t_objc_msgSend = (void(*)())objc_msgSend;
#elif defined(__i386__)
    if (t_cif->rtype->type == FFI_TYPE_STRUCT &&
        (t_rsize >= 8 ||
         (t_rsize & (t_rsize - 1)) == 0))
        t_objc_msgSend = (void(*)())objc_msgSend_stret;
    else if (t_cif->rtype->type == FFI_TYPE_FLOAT ||
             t_cif->rtype->type == FFI_TYPE_DOUBLE ||
             t_cif->rtype->type == FFI_TYPE_LONGDOUBLE)
        t_objc_msgSend = (void(*)())objc_msgSend_fpret;
    else
        t_objc_msgSend = (void(*)())objc_msgSend;
#else
#error unknown architecture for objc_msgSend
#endif
    /* We must use a wrapper function written in an obj-c++ source file so that
     * we can capture any obj-c exceptions (script-execute-objc.mm). */
    return OXTScriptCallObjCCatchingErrors(t_cif, t_objc_msgSend, p_result_ptr, t_objc_values);
}
