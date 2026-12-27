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

#include <ffi.h>

#include "foundation-private.h"

////////////////////////////////////////////////////////////////////////////////

MC_DLLEXPORT_DEF
bool MCHandlerCreate(MCTypeInfoRef p_typeinfo, const MCHandlerCallbacks *p_callbacks, void *p_context, MCHandlerRef& r_handler)
{
	MCAssert(MCTypeInfoIsHandler(p_typeinfo));
	MCAssert(p_callbacks != nil);

    // The context data for an MCHandler is stored after the common elements. The
    // start of this is a field 'context' in the struct so we must adjust for its
    // length.
    __MCHandler *self;
    if (!__MCValueCreateExtended(kMCValueTypeCodeHandler,
         /* prevent overflow */  MCMin(p_callbacks -> size - sizeof(self->context),
                                       p_callbacks -> size),
                                 self))
        return false;
    
    MCMemoryCopy(MCHandlerGetContext(self), p_context, p_callbacks -> size);
    
    self->typeinfo = MCValueRetain(p_typeinfo);
	self->closure = nil;
    self->function_ptr = nil;
#ifdef __HAS_MULTIPLE_ABIS__
	self->other_closures = nil;
#endif
    self->callbacks = p_callbacks;
    
    r_handler = self;
    
    return true;
}

MC_DLLEXPORT_DEF
bool MCHandlerInvoke(MCHandlerRef self, MCValueRef *p_arguments, uindex_t p_argument_count, MCValueRef& r_value)
{
	__MCAssertIsHandler(self);
	MCAssert(p_arguments != nil || p_argument_count == 0);
    return self -> callbacks -> invoke(MCHandlerGetContext(self), p_arguments, p_argument_count, r_value);
}

#if defined(TARGET_SUBPLATFORM_ANDROID) && !defined(CROSS_COMPILE_HOST)
struct MCHandlerInvokeTrampolineContext
{
    MCHandlerRef self;
    MCValueRef *p_arguments;
    uindex_t p_argument_count;
    MCValueRef& r_value;
    bool return_value;
};

static void MCHandlerInvokeTrampoline(void *p_context)
{
    auto ctxt = static_cast<MCHandlerInvokeTrampolineContext *>(p_context);
    ctxt->return_value = MCHandlerInvoke(ctxt->self, ctxt->p_arguments, ctxt->p_argument_count, ctxt->r_value);
}
#endif

MC_DLLEXPORT_DEF
bool MCHandlerExternalInvoke(MCHandlerRef self, MCValueRef *p_arguments, uindex_t p_argument_count, MCValueRef& r_value)
{
#if defined(TARGET_SUBPLATFORM_ANDROID) && !defined(CROSS_COMPILE_HOST)
    extern bool MCAndroidIsOnEngineThread(void);
    if (!MCAndroidIsOnEngineThread())
    {
        typedef void (*co_yield_callback_t)(void *);
        extern void co_yield_to_engine_and_call(co_yield_callback_t callback, void *context);
        MCHandlerInvokeTrampolineContext t_context = {self, p_arguments, p_argument_count, r_value, true};
        co_yield_to_engine_and_call(MCHandlerInvokeTrampoline, &t_context);
        return t_context.return_value;
    }
#endif
    return MCHandlerInvoke(self, p_arguments, p_argument_count, r_value);
}

MC_DLLEXPORT_DEF
MCErrorRef MCHandlerTryToInvokeWithList(MCHandlerRef self, MCProperListRef& x_arguments, MCValueRef& r_value)
{
	__MCAssertIsHandler(self);
	__MCAssertIsProperList(x_arguments);
    MCAutoValueRefArray t_args;
    MCAutoProperListRef t_out_args;
    
    if (!t_args . New(MCProperListGetLength(x_arguments)))
        goto error_exit;
    
    for(uindex_t i = 0; i < MCProperListGetLength(x_arguments); i++)
        t_args[i] = MCValueRetain(MCProperListFetchElementAtIndex(x_arguments, i));
    
    if (!MCHandlerInvoke(self, t_args . Ptr(), t_args . Size(), r_value))
        goto error_exit;
    
    if (!t_args . TakeAsProperList(Out(t_out_args)))
        goto error_exit;
    
    MCValueAssign(x_arguments, t_out_args . Take());
    
    return nil;
    
error_exit:
    r_value = nil;
    
    MCErrorRef t_error;
    if (!MCErrorCatch(t_error))
        return nil;
    
    return t_error;
}

MC_DLLEXPORT_DEF
MCErrorRef MCHandlerTryToExternalInvokeWithList(MCHandlerRef self, MCProperListRef& x_arguments, MCValueRef& r_value)
{
    __MCAssertIsHandler(self);
    __MCAssertIsProperList(x_arguments);
    MCAutoValueRefArray t_args;
    MCAutoProperListRef t_out_args;
    
    if (!t_args . New(MCProperListGetLength(x_arguments)))
        goto error_exit;
    
    for(uindex_t i = 0; i < MCProperListGetLength(x_arguments); i++)
        t_args[i] = MCValueRetain(MCProperListFetchElementAtIndex(x_arguments, i));
    
    if (!MCHandlerExternalInvoke(self, t_args . Ptr(), t_args . Size(), r_value))
        goto error_exit;
    
    if (!t_args . TakeAsProperList(Out(t_out_args)))
        goto error_exit;
    
    MCValueAssign(x_arguments, t_out_args . Take());
    
    return nil;
    
error_exit:
    r_value = nil;
    
    MCErrorRef t_error;
    if (!MCErrorCatch(t_error))
        return nil;
    
    return t_error;
}

MC_DLLEXPORT_DEF
void *MCHandlerGetContext(MCHandlerRef self)
{
	__MCAssertIsHandler(self);
    return (void *)self -> context;
}

MC_DLLEXPORT_DEF
const MCHandlerCallbacks *MCHandlerGetCallbacks(MCHandlerRef self)
{
	__MCAssertIsHandler(self);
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
static bool __exec_closure_return(const MCResolvedTypeInfo& p_type, MCValueRef& x_value, void *ret)
{
    const MCForeignTypeDescriptor *t_to_desc = nil;
    if (MCTypeInfoIsForeign(p_type . type))
        t_to_desc = MCForeignTypeInfoGetDescriptor(p_type . type);

    MCResolvedTypeInfo t_value_type;
    if (!MCTypeInfoResolve(MCValueGetTypeInfo(x_value), t_value_type))
        return MCErrorThrowUnboundType(MCValueGetTypeInfo(x_value));

    if (MCTypeInfoIsForeign(t_value_type . type))
    {
        const MCForeignTypeDescriptor *t_from_desc;
        t_from_desc = MCForeignTypeInfoGetDescriptor(t_value_type . type);

        if (t_from_desc == t_to_desc)
            return t_to_desc -> copy(t_to_desc, MCForeignValueGetContentsPtr(x_value), ret);

        if (t_from_desc -> doimport != nil)
        {
            MCValueRef t_bridged_value;
            if (!t_from_desc -> doimport(t_from_desc, MCForeignValueGetContentsPtr(x_value), false, t_bridged_value))
                return false;
            MCValueRelease(x_value);
            x_value = t_bridged_value;
        }
    }

    if (t_to_desc == nil)
    {
        *(MCValueRef *)ret = x_value;
        x_value = nil;
        return true;
    }

    // (Nothing, for an optional type: zero, which is what is there, if the type
    // has no nothing of its own)
    if (x_value == kMCNull)
        return t_to_desc -> initialize == nil || t_to_desc -> initialize(ret);

    return t_to_desc -> doexport(t_to_desc, x_value, false, ret);
}

static void __exec_closure(ffi_cif *cif, void *ret, void **args, void *user_data)
{
    MCHandlerRef t_handler;
    t_handler = (MCHandlerRef)user_data;
    
    MCTypeInfoRef t_signature;
    t_signature = t_handler -> typeinfo;
    
    // Check the arity of the handler - at the moment we can only handle 16
    // arguments.
    uindex_t t_arity;
    t_arity = MCHandlerTypeInfoGetParameterCount(t_signature);
    if (t_arity > 16)
    {
        MCErrorThrowUnimplemented(MCSTR("closures only supported for handlers with at most 16 parameters"));
        return;
    }
    
    // Check that we can resolve the return type.
    MCTypeInfoRef t_return_type;
    t_return_type = MCHandlerTypeInfoGetReturnType(t_signature);
    
    MCResolvedTypeInfo t_resolved_return_type;
    if (!MCTypeInfoResolve(t_return_type, t_resolved_return_type))
    {
        MCErrorThrowUnboundType(t_return_type);
        return;
    }
    
    // Build the argument list, doing foreign type bridging as necessary.
    MCValueRef t_value_result;
    MCValueRef t_value_args[16];
    uindex_t t_arg_index;
    t_arg_index = 0;
    t_value_result = nil;
    for(t_arg_index = 0; t_arg_index < t_arity; t_arg_index++)
    {
        MCHandlerTypeFieldMode t_mode;
        t_mode = MCHandlerTypeInfoGetParameterMode(t_signature, t_arg_index);
        
        MCTypeInfoRef t_type;
        t_type = MCHandlerTypeInfoGetParameterType(t_signature, t_arg_index);
        
        // We don't support anything other than 'in' mode parameters at the moment.
        if (t_mode != kMCHandlerTypeFieldModeIn)
        {
            MCErrorThrowUnimplemented(MCSTR("closures only support in arguments"));
            goto cleanup;
        }
        
        // Make sure we can resolve the parameter type.
        MCResolvedTypeInfo t_resolved_type;
        if (!MCTypeInfoResolve(t_type, t_resolved_type))
        {
            MCErrorThrowUnboundType(t_type);
            goto cleanup;
        }
        
        // If the parameter type is foreign then we must attempt to bridge it
        // from the passed in type; otherwise we just retain the valueref.
        if (MCTypeInfoIsForeign(t_resolved_type . type))
        {
            const MCForeignTypeDescriptor *t_descriptor;
            t_descriptor = MCForeignTypeInfoGetDescriptor(t_resolved_type . type);
            if (t_descriptor -> defined != nil &&
                !t_descriptor -> defined(args[t_arg_index]))
                t_value_args[t_arg_index] = MCValueRetain(kMCNull);
            else
            {
                if (t_descriptor -> bridgetype != kMCNullTypeInfo)
                {
                    if (!t_descriptor -> doimport(t_descriptor, args[t_arg_index], false, t_value_args[t_arg_index]))
                        goto cleanup;
                }
                else
                {
                    if (!MCForeignValueCreate(t_resolved_type . GetTypeForValue(), args[t_arg_index], (MCForeignValueRef&)t_value_args[t_arg_index]))
                        goto cleanup;
                }
            }
        }
        else
        {
            // (A C function gives nil where there is no value)
            MCValueRef t_value_arg;
            t_value_arg = *(MCValueRef*)args[t_arg_index];
            t_value_args[t_arg_index] = MCValueRetain(t_value_arg != nil ? t_value_arg : kMCNull);
        }
    }
    
    // Actually call the LCB handler.
    if (!MCHandlerInvoke(t_handler, t_value_args, t_arity, t_value_result))
        goto cleanup;
    
    // If the return type is not 'void' then we must map the value back
    // appropriately.
    if (t_resolved_return_type . named_type != kMCNullTypeInfo)
    {
        if (!__exec_closure_return(t_resolved_return_type, t_value_result, ret))
            goto cleanup;
    }
    
cleanup:
    if (t_value_result != nil)
        MCValueRelease(t_value_result);
    for(uindex_t i = 0; i < t_arg_index; i++)
        MCValueRelease(t_value_args[i]);
}

/* OXT-Beyond: what a handler's function pointer runs when it is called.
 * __exec_closure writes the bytes that the result's type has; an integer
 * smaller than a word has to be handed on in a whole word (ffi_arg), as the
 * caller may use all of the register that it comes in. On 32-bit ARM the rest
 * of the word was whatever the stack had: a handler's false could be true to
 * the function that called it. The result is zero if the handler fails. The
 * handler, which has what describes the call, may be let go of while it runs. */
static void __exec_closure_in_word(ffi_cif *cif, void *ret, void **args, void *user_data)
{
    MCAutoValueRefBase<MCHandlerRef> t_handler;
    t_handler = static_cast<MCHandlerRef>(user_data);
    
    if (cif->rtype->type == FFI_TYPE_VOID ||
        cif->rtype->type == FFI_TYPE_STRUCT)
    {
        if (cif->rtype->type == FFI_TYPE_STRUCT)
            MCMemoryClear(ret, cif->rtype->size);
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
    MCAssert(cif->rtype->size <= sizeof(t_value));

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
            MCMemoryCopy(ret, &t_value, cif->rtype->size);
            break;
    }
}

#if defined(__EMSCRIPTEN__)

/* OXT-Beyond: libffi makes a handler's function pointer by writing code at
 * run time, which WebAssembly cannot do (foundation-ffi-js.cpp). On the web
 * the function pointer is a JavaScript function that the engine adds to its
 * function table instead: called from C, it stores its arguments as a
 * libffi closure is given them, and runs the handler through
 * MCHandlerEmscriptenInvoke. */

#include <emscripten.h>

EM_JS_DEPS(foundation_handler_js,
           "$addFunction,$removeFunction,$stackSave,$stackAlloc,$stackRestore,$getValue,$setValue,$UTF8ToString");

/* The function of the handler <p_handler> with the WebAssembly signature
 * <p_signature> (the return type, then each parameter's: v, i, j, f or d)
 * and the libffi layout <p_cif> */
EM_JS(void *, __MCHandlerEmscriptenCreateFunction, (const char *p_signature, void *p_cif, void *p_handler), {
	var signature = UTF8ToString(p_signature);
	var types = { 'i': 'i32', 'j': 'i64', 'f': 'float', 'd': 'double' };
	var func = function() {
		// An 8-byte slot for each argument, the array of their addresses,
		// and 8 bytes for the result, on the C stack
		var count = signature.length - 1;
		var stack = stackSave();
		try {
			var slots = stackAlloc(count * 12 + 16);
			var argv = slots + count * 8;
			var result = (argv + count * 4 + 7) & ~7;
			for (var i = 0; i < count; i++) {
				setValue(slots + i * 8, arguments[i], types[signature[i + 1]]);
				setValue(argv + i * 4, slots + i * 8, '*');
			}
			setValue(result, 0, 'i64');
			_MCHandlerEmscriptenInvoke(p_cif, result, argv, p_handler);
			if (signature[0] != 'v') {
				return getValue(result, types[signature[0]]);
			}
		} finally {
			stackRestore(stack);
		}
	};
	return addFunction(func, signature);
});

EM_JS(void, __MCHandlerEmscriptenDestroyFunction, (void *p_function), {
	removeFunction(p_function);
});

/* The code of a WebAssembly type for libffi's <p_type> */
static bool __MCHandlerEmscriptenTypeCode(ffi_type *p_type, bool p_is_return, char& r_code)
{
    switch (p_type->type)
    {
        case FFI_TYPE_VOID:
            r_code = 'v';
            return p_is_return;
        case FFI_TYPE_INT:
        case FFI_TYPE_UINT8:
        case FFI_TYPE_SINT8:
        case FFI_TYPE_UINT16:
        case FFI_TYPE_SINT16:
        case FFI_TYPE_UINT32:
        case FFI_TYPE_SINT32:
        case FFI_TYPE_POINTER:
            r_code = 'i';
            return true;
        case FFI_TYPE_UINT64:
        case FFI_TYPE_SINT64:
            r_code = 'j';
            return true;
        case FFI_TYPE_FLOAT:
            r_code = 'f';
            return true;
        case FFI_TYPE_DOUBLE:
            r_code = 'd';
            return true;
        default:
            // Structures and long doubles
            return false;
    }
}

/* Runs the handler <p_handler> with the arguments <p_args>, as a libffi
 * closure does, putting its result in <x_ret> */
extern "C" EMSCRIPTEN_KEEPALIVE
void MCHandlerEmscriptenInvoke(ffi_cif *p_cif, void *x_ret, void **p_args, void *p_handler)
{
    __exec_closure_in_word(p_cif, x_ret, p_args, p_handler);
}

/* The function pointer of the handler <self>, whose layout is <p_cif> */
static bool __MCHandlerEmscriptenFunctionPtr(MCHandlerRef self, ffi_cif *p_cif, void*& r_function_ptr)
{
    // As __exec_closure, at most 16 parameters
    char t_signature[18];
    if (p_cif->nargs > 16 ||
        !__MCHandlerEmscriptenTypeCode(p_cif->rtype, true, t_signature[0]))
        return MCErrorThrowGeneric(MCSTR("this handler type cannot be a function pointer on the web"));
    for (unsigned i = 0; i < p_cif->nargs; i++)
    {
        if (!__MCHandlerEmscriptenTypeCode(p_cif->arg_types[i], false, t_signature[i + 1]))
            return MCErrorThrowGeneric(MCSTR("this handler type cannot be a function pointer on the web"));
    }
    t_signature[p_cif->nargs + 1] = '\0';

    r_function_ptr = __MCHandlerEmscriptenCreateFunction(t_signature, p_cif, self);
    if (r_function_ptr == nil)
        return MCErrorThrowOutOfMemory();
    return true;
}

#endif

MC_DLLEXPORT_DEF
bool MCHandlerGetFunctionPtrWithAbi(MCHandlerRef self, MCHandlerAbiKind p_abi_kind, void*& r_function_ptr)
{
	__MCAssertIsHandler(self);

	ffi_abi t_abi;
#ifdef __HAS_MULTIPLE_ABIS__
	switch (p_abi_kind)
	{
	case kMCHandlerAbiDefault:
		t_abi = FFI_DEFAULT_ABI;
		break;
	case kMCHandlerAbiStdCall:
		t_abi = FFI_STDCALL;
		break;
	case kMCHandlerAbiThisCall:
		t_abi = FFI_THISCALL;
		break;
	case kMCHandlerAbiFastCall:
		t_abi = FFI_FASTCALL;
		break;
	case kMCHandlerAbiCDecl:
		t_abi = FFI_MS_CDECL;
		break;
	case kMCHandlerAbiPascal:
		t_abi = FFI_PASCAL;
		break;
	case kMCHandlerAbiRegister:
		t_abi = FFI_REGISTER;
		break;
	default:
		return MCErrorThrowGeneric(MCSTR("invalid abi specified"));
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
		for (__MCHandlerClosureWithAbi *t_closure_with_abi = self->other_closures;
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
	if (!MCHandlerTypeInfoGetLayoutType(self->typeinfo, t_abi, (void*&)t_cif))
		return false;

#if defined(__EMSCRIPTEN__)
	/* OXT-Beyond: the web has one ABI, and no libffi closures */
	if (!__MCHandlerEmscriptenFunctionPtr(self, t_cif, self->function_ptr))
		return false;
	r_function_ptr = self->function_ptr;
	return true;
#else
	void *t_closure, *t_function_ptr;
	t_closure = ffi_closure_alloc(sizeof(ffi_closure), &t_function_ptr);
	if (t_closure == nil)
		return MCErrorThrowOutOfMemory();

	if (ffi_prep_closure_loc((ffi_closure *)t_closure, t_cif, __exec_closure_in_word, self, t_function_ptr) != FFI_OK)
	{
		ffi_closure_free(t_closure);
		return MCErrorThrowGeneric(MCSTR("unexpected libffi failure"));
	}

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
		__MCHandlerClosureWithAbi *t_closure_with_abi;
		if (!MCMemoryNew(t_closure_with_abi))
		{
			ffi_closure_free(t_closure);
			return MCErrorThrowOutOfMemory();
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
#endif
}

MC_DLLEXPORT_DEF
bool MCHandlerGetFunctionPtr(MCHandlerRef self, void*& r_function_ptr)
{
	return MCHandlerGetFunctionPtrWithAbi(self, kMCHandlerAbiDefault, r_function_ptr);
}

////////////////////////////////////////////////////////////////////////////////

void __MCHandlerDestroy(__MCHandler *self)
{
#if defined(__EMSCRIPTEN__)
    /* OXT-Beyond: the function that stood for the handler on the web */
    if (self -> function_ptr != nil)
        __MCHandlerEmscriptenDestroyFunction(self -> function_ptr);
#else
    if (self -> function_ptr != nil)
        ffi_closure_free(self -> closure);
#endif

#ifdef __HAS_MULTIPLE_ABIS__
	/* Free any closures created with the non-default ABI. */
	while (self->other_closures != nil)
	{
		__MCHandlerClosureWithAbi *t_closure_with_abi = self->other_closures;
		self->other_closures = self->other_closures->next;
		ffi_closure_free(t_closure_with_abi->closure);
		MCMemoryDelete(t_closure_with_abi);
	}
#endif

	/* OXT-Beyond: the handler's type, which stayed in memory */
	MCValueRelease(self->typeinfo);
}

hash_t __MCHandlerHash(__MCHandler *self)
{
    return MCHashPointer(self);
}

bool __MCHandlerIsEqualTo(__MCHandler *self, __MCHandler *other_self)
{
    return self == other_self;
}

bool __MCHandlerCopyDescription(__MCHandler *self, MCStringRef& r_desc)
{
	if (NULL != self->callbacks->describe)
		return self->callbacks->describe(MCHandlerGetContext (self), r_desc);

	/* Default implementation. */
	/* FIXME Should include information about arguments and return
	 * values, extracted from the handler's typeinfo. */
	return MCStringCopy(MCSTR("<handler>"), r_desc);
}

////////////////////////////////////////////////////////////////////////////////
