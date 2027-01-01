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

// (Where there is no JavaScript: foundation-handler-js.cpp)

bool __OXTHandlerClosureCreate(__OXTHandler *self, ffi_abi p_abi, ffi_cif *p_cif, void*& r_closure, void*& r_function_ptr)
{
	void *t_closure, *t_function_ptr;
	t_closure = ffi_closure_alloc(sizeof(ffi_closure), &t_function_ptr);
	if (t_closure == nil)
		return OXTErrorThrowOutOfMemory();

	if (ffi_prep_closure_loc((ffi_closure *)t_closure, p_cif, __OXTHandlerClosureInvoke, self, t_function_ptr) != FFI_OK)
	{
		ffi_closure_free(t_closure);
		return OXTErrorThrowGeneric(OXTSTR("unexpected libffi failure"));
	}

	r_closure = t_closure;
	r_function_ptr = t_function_ptr;
	return true;
}

void __OXTHandlerClosureDestroy(void *p_closure, void *p_function_ptr)
{
	ffi_closure_free(p_closure);
}
