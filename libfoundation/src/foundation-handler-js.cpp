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

#include <emscripten.h>

#include "foundation-handler-private.h"

/* OXT-Beyond: libffi makes a handler's function pointer by writing code at
 * run time, which WebAssembly cannot do (foundation-ffi-js.cpp). On the web
 * the function pointer is a JavaScript function that the engine adds to its
 * function table instead: called from C, it stores its arguments as a
 * libffi closure is given them, and runs the handler through
 * OXTHandlerEmscriptenInvoke. */

EM_JS_DEPS(foundation_handler_js,
           "$addFunction,$removeFunction,$stackSave,$stackAlloc,$stackRestore,$getValue,$setValue,$UTF8ToString");

/* The function of the handler <p_handler> with the WebAssembly signature
 * <p_signature> (the return type, then each parameter's: v, i, j, f or d)
 * and the libffi layout <p_cif> */
EM_JS(void *, __OXTHandlerEmscriptenCreateFunction, (const char *p_signature, void *p_cif, void *p_handler), {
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
			_OXTHandlerEmscriptenInvoke(p_cif, result, argv, p_handler);
			if (signature[0] != 'v') {
				return getValue(result, types[signature[0]]);
			}
		} finally {
			stackRestore(stack);
		}
	};
	return addFunction(func, signature);
});

EM_JS(void, __OXTHandlerEmscriptenDestroyFunction, (void *p_function), {
	removeFunction(p_function);
});

/* The code of a WebAssembly type for libffi's <p_type> */
static bool __OXTHandlerEmscriptenTypeCode(ffi_type *p_type, bool p_is_return, char& r_code)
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
void OXTHandlerEmscriptenInvoke(ffi_cif *p_cif, void *x_ret, void **p_args, void *p_handler)
{
    __OXTHandlerClosureInvoke(p_cif, x_ret, p_args, p_handler);
}

/* (The web has one ABI, and a closure is its function alone) */
bool __OXTHandlerClosureCreate(__OXTHandler *self, ffi_abi p_abi, ffi_cif *p_cif, void*& r_closure, void*& r_function_ptr)
{
    // As __OXTHandlerClosureInvoke, at most 16 parameters
    char t_signature[18];
    if (p_cif->nargs > 16 ||
        !__OXTHandlerEmscriptenTypeCode(p_cif->rtype, true, t_signature[0]))
        return OXTErrorThrowGeneric(OXTSTR("this handler type cannot be a function pointer on the web"));
    for (unsigned i = 0; i < p_cif->nargs; i++)
    {
        if (!__OXTHandlerEmscriptenTypeCode(p_cif->arg_types[i], false, t_signature[i + 1]))
            return OXTErrorThrowGeneric(OXTSTR("this handler type cannot be a function pointer on the web"));
    }
    t_signature[p_cif->nargs + 1] = '\0';

    r_function_ptr = __OXTHandlerEmscriptenCreateFunction(t_signature, p_cif, self);
    if (r_function_ptr == nil)
        return OXTErrorThrowOutOfMemory();
    r_closure = nil;
    return true;
}

void __OXTHandlerClosureDestroy(void *p_closure, void *p_function_ptr)
{
    __OXTHandlerEmscriptenDestroyFunction(p_function_ptr);
}
