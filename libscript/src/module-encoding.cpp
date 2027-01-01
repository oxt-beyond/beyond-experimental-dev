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
#include "foundation-auto.h"
#include "foundation-filters.h"

void OXTEncodingExecCompress(OXTDataRef& x_target)
{
    OXTAutoDataRef t_compressed;
    if (OXTFiltersCompress(x_target, &t_compressed))
    {
        OXTValueAssign(x_target, *t_compressed);
        return;
    }
    
    //    ctxt . Throw();
}

void OXTEncodingExecEncodeUsingBase64(OXTDataRef p_target, OXTStringRef& r_output)
{
    if (OXTFiltersBase64Encode(p_target, r_output))
        return;
    
    //    ctxt . Throw();
}

void OXTEncodingExecDecodeUsingBase64(OXTStringRef p_target, OXTDataRef& r_output)
{
    if (OXTFiltersBase64Decode(p_target, r_output))
        return;
    
    //    ctxt . Throw();
}

void OXTEncodingExecEncodeUsingBinary(OXTStringRef p_target, OXTStringRef p_format, OXTDataRef& r_output)
{
    //  TODO: Move binary encode/decode to foundation
    //  Does this take a list?
    //    ctxt . Throw();
}

void OXTEncodingExecDecodeUsingBinary(OXTDataRef p_target, OXTStringRef p_format, OXTStringRef& r_output)
{
    //  TODO: Move binary encode/decode to foundation
    //  Does this take a list?
    //    ctxt . Throw();
}

////////////////////////////////////////////////////////////////////////////////////////////////////

void OXTEncodingEvalURLEncoded(OXTStringRef p_target, OXTStringRef& r_output)
{
    if (OXTFiltersUrlEncode(p_target, r_output))
        return;
    
    //    ctxt . Throw();
}

void OXTEncodingEvalURLDecoded(OXTStringRef p_target, OXTStringRef& r_output)
{
    if (OXTFiltersUrlDecode(p_target, r_output))
        return;
    
    //    ctxt . Throw();
}

////////////////////////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" bool com_livecode_encoding_Initialize(void)
{
    return true;
}

extern "C" void com_livecode_encoding_Finalize(void)
{
}

////////////////////////////////////////////////////////////////////////////////////////////////////
