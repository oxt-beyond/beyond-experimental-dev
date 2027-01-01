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

#ifndef __OXT_FOUNDATION_HANDLER_PRIVATE__
#define __OXT_FOUNDATION_HANDLER_PRIVATE__

#include <ffi.h>

#include "foundation-private.h"

// A function pointer that runs the handler <self> when C calls it, and what it takes to let go of
// it again. (foundation-handler-ffi.cpp, and foundation-handler-js.cpp for the web)
bool __OXTHandlerClosureCreate(__OXTHandler *self, ffi_abi p_abi, ffi_cif *p_cif, void*& r_closure, void*& r_function_ptr);
void __OXTHandlerClosureDestroy(void *p_closure, void *p_function_ptr);
// What that function runs: the handler <p_handler> with the arguments at <p_args>
void __OXTHandlerClosureInvoke(ffi_cif *p_cif, void *r_result, void **p_args, void *p_handler);

#endif
