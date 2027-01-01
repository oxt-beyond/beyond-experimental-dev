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

#include "foundation-handler-private.h"

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTHandlerCreate(OXTTypeInfoRef p_typeinfo, const OXTHandlerCallbacks *p_callbacks, void *p_context, OXTHandlerRef& r_handler)
{
	OXTAssert(OXTTypeInfoIsHandler(p_typeinfo));
	OXTAssert(p_callbacks != nil);

    // The context data for an OXTHandler is stored after the common elements. The
    // start of this is a field 'context' in the struct so we must adjust for its
    // length.
    __OXTHandler *self;
    if (!__OXTValueCreateExtended(kOXTValueTypeCodeHandler,
         /* prevent overflow */  OXTMin(p_callbacks -> size - sizeof(self->context),
                                       p_callbacks -> size),
                                 self))
        return false;
    
    OXTMemoryCopy(OXTHandlerGetContext(self), p_context, p_callbacks -> size);
    
    self->typeinfo = OXTValueRetain(p_typeinfo);
	self->closure = nil;
    self->function_ptr = nil;
#ifdef __HAS_MULTIPLE_ABIS__
	self->other_closures = nil;
#endif
    self->callbacks = p_callbacks;
    
    r_handler = self;
    
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTHandlerInvoke(OXTHandlerRef self, OXTValueRef *p_arguments, uindex_t p_argument_count, OXTValueRef& r_value)
{
	__OXTAssertIsHandler(self);
	OXTAssert(p_arguments != nil || p_argument_count == 0);
    return self -> callbacks -> invoke(OXTHandlerGetContext(self), p_arguments, p_argument_count, r_value);
}

#if defined(TARGET_SUBPLATFORM_ANDROID) && !defined(CROSS_COMPILE_HOST)
struct OXTHandlerInvokeTrampolineContext
{
    OXTHandlerRef self;
    OXTValueRef *p_arguments;
    uindex_t p_argument_count;
    OXTValueRef& r_value;
    bool return_value;
};

static void OXTHandlerInvokeTrampoline(void *p_context)
{
    auto ctxt = static_cast<OXTHandlerInvokeTrampolineContext *>(p_context);
    ctxt->return_value = OXTHandlerInvoke(ctxt->self, ctxt->p_arguments, ctxt->p_argument_count, ctxt->r_value);
}
#endif

OXT_DLLEXPORT_DEF
bool OXTHandlerExternalInvoke(OXTHandlerRef self, OXTValueRef *p_arguments, uindex_t p_argument_count, OXTValueRef& r_value)
{
#if defined(TARGET_SUBPLATFORM_ANDROID) && !defined(CROSS_COMPILE_HOST)
    extern bool OXTAndroidIsOnEngineThread(void);
    if (!OXTAndroidIsOnEngineThread())
    {
        typedef void (*co_yield_callback_t)(void *);
        extern void co_yield_to_engine_and_call(co_yield_callback_t callback, void *context);
        OXTHandlerInvokeTrampolineContext t_context = {self, p_arguments, p_argument_count, r_value, true};
        co_yield_to_engine_and_call(OXTHandlerInvokeTrampoline, &t_context);
        return t_context.return_value;
    }
#endif
    return OXTHandlerInvoke(self, p_arguments, p_argument_count, r_value);
}

OXT_DLLEXPORT_DEF
OXTErrorRef OXTHandlerTryToInvokeWithList(OXTHandlerRef self, OXTProperListRef& x_arguments, OXTValueRef& r_value)
{
	__OXTAssertIsHandler(self);
	__OXTAssertIsProperList(x_arguments);
    OXTAutoValueRefArray t_args;
    OXTAutoProperListRef t_out_args;
    
    if (!t_args . New(OXTProperListGetLength(x_arguments)))
        goto error_exit;
    
    for(uindex_t i = 0; i < OXTProperListGetLength(x_arguments); i++)
        t_args[i] = OXTValueRetain(OXTProperListFetchElementAtIndex(x_arguments, i));
    
    if (!OXTHandlerInvoke(self, t_args . Ptr(), t_args . Size(), r_value))
        goto error_exit;
    
    if (!t_args . TakeAsProperList(Out(t_out_args)))
        goto error_exit;
    
    OXTValueAssign(x_arguments, t_out_args . Take());
    
    return nil;
    
error_exit:
    r_value = nil;
    
    OXTErrorRef t_error;
    if (!OXTErrorCatch(t_error))
        return nil;
    
    return t_error;
}

OXT_DLLEXPORT_DEF
OXTErrorRef OXTHandlerTryToExternalInvokeWithList(OXTHandlerRef self, OXTProperListRef& x_arguments, OXTValueRef& r_value)
{
    __OXTAssertIsHandler(self);
    __OXTAssertIsProperList(x_arguments);
    OXTAutoValueRefArray t_args;
    OXTAutoProperListRef t_out_args;
    
    if (!t_args . New(OXTProperListGetLength(x_arguments)))
        goto error_exit;
    
    for(uindex_t i = 0; i < OXTProperListGetLength(x_arguments); i++)
        t_args[i] = OXTValueRetain(OXTProperListFetchElementAtIndex(x_arguments, i));
    
    if (!OXTHandlerExternalInvoke(self, t_args . Ptr(), t_args . Size(), r_value))
        goto error_exit;
    
    if (!t_args . TakeAsProperList(Out(t_out_args)))
        goto error_exit;
    
    OXTValueAssign(x_arguments, t_out_args . Take());
    
    return nil;
    
error_exit:
    r_value = nil;
    
    OXTErrorRef t_error;
    if (!OXTErrorCatch(t_error))
        return nil;
    
    return t_error;
}

OXT_DLLEXPORT_DEF
void *OXTHandlerGetContext(OXTHandlerRef self)
{
	__OXTAssertIsHandler(self);
    return (void *)self -> context;
}

OXT_DLLEXPORT_DEF
const OXTHandlerCallbacks *OXTHandlerGetCallbacks(OXTHandlerRef self)
{
	__OXTAssertIsHandler(self);
    return self -> callbacks;
}

////////////////////////////////////////////////////////////////////////////////

/* OXT-Beyond: puts the value that a handler returned where its C caller gets a
 * result of the type <p_type>. The handler hands its value back as it is: it is
 * foreign itself when it comes from a C function, as a comparison's does (a
 * CBool), or has no other form (a Pointer). Such a value was exported as if it
 * was one of the bridging type: a comparison was false whatever it was, a
 * number was read from the wrong place in memory, and a Pointer, which has no
 * bridging type, ended the engine. */
static bool __exec_closure_return(const OXTResolvedTypeInfo& p_type, OXTValueRef& x_value, void *ret)
{
    const OXTForeignTypeDescriptor *t_to_desc = nil;
    if (OXTTypeInfoIsForeign(p_type . type))
        t_to_desc = OXTForeignTypeInfoGetDescriptor(p_type . type);

    OXTResolvedTypeInfo t_value_type;
    if (!OXTTypeInfoResolve(OXTValueGetTypeInfo(x_value), t_value_type))
        return OXTErrorThrowUnboundType(OXTValueGetTypeInfo(x_value));

    if (OXTTypeInfoIsForeign(t_value_type . type))
    {
        const OXTForeignTypeDescriptor *t_from_desc;
        t_from_desc = OXTForeignTypeInfoGetDescriptor(t_value_type . type);

        if (t_to_desc != nil && t_from_desc == t_to_desc)
            return t_to_desc -> copy(t_to_desc, OXTForeignValueGetContentsPtr(x_value), ret);

        if (t_from_desc -> doimport != nil)
        {
            OXTValueRef t_bridged_value;
            if (!t_from_desc -> doimport(t_from_desc, OXTForeignValueGetContentsPtr(x_value), false, t_bridged_value))
                return false;
            OXTValueRelease(x_value);
            x_value = t_bridged_value;
        }
    }

    if (t_to_desc == nil)
    {
        *(OXTValueRef *)ret = x_value;
        x_value = nil;
        return true;
    }

    // (Nothing, for an optional type: zero, which is what is there, if the type
    // has no nothing of its own)
    if (x_value == kOXTNull)
        return t_to_desc -> initialize == nil || t_to_desc -> initialize(ret);

    return t_to_desc -> doexport(t_to_desc, x_value, false, ret);
}

static void __exec_closure(ffi_cif *cif, void *ret, void **args, void *user_data)
{
    OXTHandlerRef t_handler;
    t_handler = (OXTHandlerRef)user_data;
    
    OXTTypeInfoRef t_signature;
    t_signature = t_handler -> typeinfo;
    
    // Check the arity of the handler - at the moment we can only handle 16
    // arguments.
    uindex_t t_arity;
    t_arity = OXTHandlerTypeInfoGetParameterCount(t_signature);
    if (t_arity > 16)
    {
        OXTErrorThrowUnimplemented(OXTSTR("closures only supported for handlers with at most 16 parameters"));
        return;
    }
    
    // Check that we can resolve the return type.
    OXTTypeInfoRef t_return_type;
    t_return_type = OXTHandlerTypeInfoGetReturnType(t_signature);
    
    OXTResolvedTypeInfo t_resolved_return_type;
    if (!OXTTypeInfoResolve(t_return_type, t_resolved_return_type))
    {
        OXTErrorThrowUnboundType(t_return_type);
        return;
    }
    
    // Build the argument list, doing foreign type bridging as necessary.
    OXTValueRef t_value_result;
    OXTValueRef t_value_args[16];
    uindex_t t_arg_index;
    t_value_result = nil;
    for(t_arg_index = 0; t_arg_index < t_arity; t_arg_index++)
    {
        OXTHandlerTypeFieldMode t_mode;
        t_mode = OXTHandlerTypeInfoGetParameterMode(t_signature, t_arg_index);
        
        OXTTypeInfoRef t_type;
        t_type = OXTHandlerTypeInfoGetParameterType(t_signature, t_arg_index);
        
        // We don't support anything other than 'in' mode parameters at the moment.
        if (t_mode != kOXTHandlerTypeFieldModeIn)
        {
            OXTErrorThrowUnimplemented(OXTSTR("closures only support in arguments"));
            goto cleanup;
        }
        
        // Make sure we can resolve the parameter type.
        OXTResolvedTypeInfo t_resolved_type;
        if (!OXTTypeInfoResolve(t_type, t_resolved_type))
        {
            OXTErrorThrowUnboundType(t_type);
            goto cleanup;
        }
        
        // If the parameter type is foreign then we must attempt to bridge it
        // from the passed in type; otherwise we just retain the valueref.
        if (OXTTypeInfoIsForeign(t_resolved_type . type))
        {
            const OXTForeignTypeDescriptor *t_descriptor;
            t_descriptor = OXTForeignTypeInfoGetDescriptor(t_resolved_type . type);
            if (t_descriptor -> defined != nil &&
                !t_descriptor -> defined(args[t_arg_index]))
                t_value_args[t_arg_index] = OXTValueRetain(kOXTNull);
            else
            {
                if (t_descriptor -> bridgetype != kOXTNullTypeInfo)
                {
                    if (!t_descriptor -> doimport(t_descriptor, args[t_arg_index], false, t_value_args[t_arg_index]))
                        goto cleanup;
                }
                else
                {
                    if (!OXTForeignValueCreate(t_resolved_type . GetTypeForValue(), args[t_arg_index], (OXTForeignValueRef&)t_value_args[t_arg_index]))
                        goto cleanup;
                }
            }
        }
        else
        {
            // (A C function gives nil where there is no value)
            OXTValueRef t_value_arg;
            t_value_arg = *(OXTValueRef*)args[t_arg_index];
            t_value_args[t_arg_index] = OXTValueRetain(t_value_arg != nil ? t_value_arg : kOXTNull);
        }
    }
    
    // Actually call the LCB handler.
    if (!OXTHandlerInvoke(t_handler, t_value_args, t_arity, t_value_result))
        goto cleanup;
    
    // If the return type is not 'void' then we must map the value back
    // appropriately.
    if (t_resolved_return_type . named_type != kOXTNullTypeInfo)
    {
        if (!__exec_closure_return(t_resolved_return_type, t_value_result, ret))
            goto cleanup;
    }
    
cleanup:
    if (t_value_result != nil)
        OXTValueRelease(t_value_result);
    for(uindex_t i = 0; i < t_arg_index; i++)
        OXTValueRelease(t_value_args[i]);
}

/* OXT-Beyond: what a handler's function pointer runs when it is called.
 * __exec_closure writes the bytes that the result's type has; an integer
 * smaller than a word has to be handed on in a whole word (ffi_arg), as the
 * caller may use all of the register that it comes in. On 32-bit ARM the rest
 * of the word was whatever the stack had: a handler's false could be true to
 * the function that called it. The result is zero if the handler fails. The
 * handler, which has what describes the call, may be let go of while it runs. */
void __OXTHandlerClosureInvoke(ffi_cif *cif, void *ret, void **args, void *user_data)
{
    OXTAutoValueRefBase<OXTHandlerRef> t_handler;
    t_handler = static_cast<OXTHandlerRef>(user_data);
    
    if (cif->rtype->type == FFI_TYPE_VOID ||
        cif->rtype->type == FFI_TYPE_STRUCT)
    {
        if (cif->rtype->type == FFI_TYPE_STRUCT)
            OXTMemoryClear(ret, cif->rtype->size);
        __exec_closure(cif, ret, args, user_data);
        return;
    }

    union
    {
        uint8_t u8;
        int8_t s8;
        uint16_t u16;
        int16_t s16;
        uint32_t u32;
        int32_t s32;
        uint64_t u64;
        double real;
        void *pointer;
    } t_value;
    t_value.u64 = 0;
    OXTAssert(cif->rtype->size <= sizeof(t_value));

    __exec_closure(cif, &t_value, args, user_data);

    switch (cif->rtype->type)
    {
        case FFI_TYPE_UINT8:
            *(ffi_arg *)ret = t_value.u8;
            break;
        case FFI_TYPE_SINT8:
            *(ffi_sarg *)ret = t_value.s8;
            break;
        case FFI_TYPE_UINT16:
            *(ffi_arg *)ret = t_value.u16;
            break;
        case FFI_TYPE_SINT16:
            *(ffi_sarg *)ret = t_value.s16;
            break;
        case FFI_TYPE_UINT32:
            *(ffi_arg *)ret = t_value.u32;
            break;
        case FFI_TYPE_SINT32:
            *(ffi_sarg *)ret = t_value.s32;
            break;
        default:
            OXTMemoryCopy(ret, &t_value, cif->rtype->size);
            break;
    }
}

OXT_DLLEXPORT_DEF
bool OXTHandlerGetFunctionPtrWithAbi(OXTHandlerRef self, OXTHandlerAbiKind p_abi_kind, void*& r_function_ptr)
{
	__OXTAssertIsHandler(self);

	ffi_abi t_abi;
#ifdef __HAS_MULTIPLE_ABIS__
	switch (p_abi_kind)
	{
	case kOXTHandlerAbiDefault:
		t_abi = FFI_DEFAULT_ABI;
		break;
	case kOXTHandlerAbiStdCall:
		t_abi = FFI_STDCALL;
		break;
	case kOXTHandlerAbiThisCall:
		t_abi = FFI_THISCALL;
		break;
	case kOXTHandlerAbiFastCall:
		t_abi = FFI_FASTCALL;
		break;
	case kOXTHandlerAbiCDecl:
		t_abi = FFI_MS_CDECL;
		break;
	case kOXTHandlerAbiPascal:
		t_abi = FFI_PASCAL;
		break;
	case kOXTHandlerAbiRegister:
		t_abi = FFI_REGISTER;
		break;
	default:
		return OXTErrorThrowGeneric(OXTSTR("invalid abi specified"));
	};
#else
	t_abi = FFI_DEFAULT_ABI;
#endif

	/* If the ABI is default, and there is a function ptr in the main slot, then
	 * return it. */
	if (t_abi == FFI_DEFAULT_ABI &&
			self->function_ptr != nil)
	{
		r_function_ptr = self->function_ptr;
		return true;
	}

#ifdef __HAS_MULTIPLE_ABIS__
	/* If there are auxiliary closures then search for one with a matching ABI
	 * and return it, if found. */
	if (self->other_closures != nil)
	{
		for (__OXTHandlerClosureWithAbi *t_closure_with_abi = self->other_closures;
				t_closure_with_abi != nil;
				t_closure_with_abi = t_closure_with_abi->next)
		{
			if (t_closure_with_abi->abi == t_abi)
			{
				r_function_ptr = t_closure_with_abi->function_ptr;
				return true;
			}
		}
	}
#endif

	ffi_cif *t_cif;
	if (!OXTHandlerTypeInfoGetLayoutType(self->typeinfo, t_abi, (void*&)t_cif))
		return false;

	void *t_closure, *t_function_ptr;
	if (!__OXTHandlerClosureCreate(self, t_abi, t_cif, t_closure, t_function_ptr))
		return false;

	/* We now have a closure and function ptr, if it is of default ABI we store
	 * it in the value struct. */
	if (t_abi == FFI_DEFAULT_ABI)
	{
		self->closure = t_closure;
		self->function_ptr = t_function_ptr;
	}

#ifdef __HAS_MULTIPLE_ABIS__
	/* If the ABI is non-default then we must link it into the closures list. */
	if (t_abi != FFI_DEFAULT_ABI)
	{
		__OXTHandlerClosureWithAbi *t_closure_with_abi;
		if (!OXTMemoryNew(t_closure_with_abi))
		{
			__OXTHandlerClosureDestroy(t_closure, t_function_ptr);
			return OXTErrorThrowOutOfMemory();
		}

		t_closure_with_abi->next = self->other_closures;
		t_closure_with_abi->abi = t_abi;
		t_closure_with_abi->closure = t_closure;
		t_closure_with_abi->function_ptr = t_function_ptr;
		self->other_closures = t_closure_with_abi;
	}
#endif

	/* We've now stored the generated closure and function ptr so return the
	 * requested one. */
	r_function_ptr = t_function_ptr;
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTHandlerGetFunctionPtr(OXTHandlerRef self, void*& r_function_ptr)
{
	return OXTHandlerGetFunctionPtrWithAbi(self, kOXTHandlerAbiDefault, r_function_ptr);
}

////////////////////////////////////////////////////////////////////////////////

void __OXTHandlerDestroy(__OXTHandler *self)
{
    if (self -> function_ptr != nil)
        __OXTHandlerClosureDestroy(self -> closure, self -> function_ptr);

#ifdef __HAS_MULTIPLE_ABIS__
	/* Free any closures created with the non-default ABI. */
	while (self->other_closures != nil)
	{
		__OXTHandlerClosureWithAbi *t_closure_with_abi = self->other_closures;
		self->other_closures = self->other_closures->next;
		__OXTHandlerClosureDestroy(t_closure_with_abi->closure, t_closure_with_abi->function_ptr);
		OXTMemoryDelete(t_closure_with_abi);
	}
#endif

	/* OXT-Beyond: the handler's type, which stayed in memory */
	OXTValueRelease(self->typeinfo);
}

hash_t __OXTHandlerHash(__OXTHandler *self)
{
    return OXTHashPointer(self);
}

bool __OXTHandlerIsEqualTo(__OXTHandler *self, __OXTHandler *other_self)
{
    return self == other_self;
}

bool __OXTHandlerCopyDescription(__OXTHandler *self, OXTStringRef& r_desc)
{
	if (NULL != self->callbacks->describe)
		return self->callbacks->describe(OXTHandlerGetContext (self), r_desc);

	/* Default implementation. */
	/* FIXME Should include information about arguments and return
	 * values, extracted from the handler's typeinfo. */
	return OXTStringCopy(OXTSTR("<handler>"), r_desc);
}

////////////////////////////////////////////////////////////////////////////////
