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

extern "C" OXT_DLLEXPORT_DEF void OXTBitwiseEvalBitwiseAnd(integer_t p_left, integer_t p_right, integer_t& r_output)
{
    r_output = p_left & p_right;
}

extern "C" OXT_DLLEXPORT_DEF void OXTBitwiseEvalBitwiseOr(integer_t p_left, integer_t p_right, integer_t& r_output)
{
    r_output = p_left | p_right;
}

extern "C" OXT_DLLEXPORT_DEF void OXTBitwiseEvalBitwiseXor(integer_t p_left, integer_t p_right, integer_t& r_output)
{
    r_output = p_left ^ p_right;
}

extern "C" OXT_DLLEXPORT_DEF void OXTBitwiseEvalBitwiseNot(integer_t p_operand, integer_t& r_output)
{
    r_output = ~p_operand;
}

/* Compute the maximum shift possible in C for a given operand. */
template <typename T>
static inline void
OXTBitwiseEvalBitwiseShiftCount (T p_operand, uinteger_t & p_shift)
{
	/* Maximum shift count for which the C operator is defined */
	uinteger_t t_max_shift = (sizeof(T) << 3) - 1;
	p_shift = OXTMin (p_shift, t_max_shift);
}

extern "C" OXT_DLLEXPORT_DEF void
OXTBitwiseEvalBitwiseShiftRight (integer_t p_operand,
                                uinteger_t p_shift,
                                integer_t & r_output)
{
	OXTBitwiseEvalBitwiseShiftCount (p_operand, p_shift);
	r_output = p_operand >> p_shift;
}

extern "C" OXT_DLLEXPORT_DEF void
OXTBitwiseEvalBitwiseShiftLeft (integer_t p_operand,
                               uinteger_t p_shift,
                               integer_t& r_output)
{
	OXTBitwiseEvalBitwiseShiftCount (p_operand, p_shift);
	/* (Without a sign, as C++ shifts no negative number to the left) */
	integer_t t_shifted = (integer_t)((uinteger_t)p_operand << p_shift);

	/* Overflow check */
	if (p_operand != t_shifted >> p_shift)
	{
		OXTErrorCreateAndThrow (kOXTGenericErrorTypeInfo, "reason",
		                       OXTSTR("overflow in bitwise operation"), nil);
		return;
	}

	r_output = t_shifted;
}

////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" bool com_livecode_bitwise_Initialize(void)
{
    return true;
}

extern "C" void com_livecode_bitwise_Finalize(void)
{
}

////////////////////////////////////////////////////////////////////////////////////////////////////
