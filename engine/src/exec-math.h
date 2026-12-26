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
   Seth Morrow (2026), Tom Perry (2026), Mark Wieder (2026),
   Emily-Elizabeth Howard (2026) and Stam Kapetanakis (2026); its Git
   history and CHANGELOG.md say what changed. */

#ifndef __MC_EXEC_MATH__
#define __MC_EXEC_MATH__

// Numbers.

#include "exec-context.h"

////////////////////////////////////////////////////////////////////////////////

void MCMathEvalBaseConvert(MCExecContext& ctxt, MCStringRef p_source, integer_t p_source_base, integer_t p_dest_base, MCStringRef& r_result);

void MCMathEvalAbs(MCExecContext& ctxt, real64_t p_in, real64_t& r_result);
void MCMathEvalRoundToPrecision(MCExecContext& ctxt, real64_t p_number, real64_t p_precision, real64_t& r_result);
void MCMathEvalRound(MCExecContext& ctxt, real64_t p_number, real64_t& r_result);
void MCMathEvalStatRoundToPrecision(MCExecContext& ctxt, real64_t p_number, real64_t p_precision, real64_t& r_result);
void MCMathEvalStatRound(MCExecContext& ctxt, real64_t p_number, real64_t& r_result);
void MCMathEvalTrunc(MCExecContext& ctxt, real64_t p_number, real64_t& r_result);
void MCMathEvalFloor(MCExecContext& ctxt, real64_t p_number, real64_t& r_result);
void MCMathEvalCeil(MCExecContext& ctxt, real64_t p_number, real64_t& r_result);

void MCMathEvalAcos(MCExecContext& ctxt, real64_t p_in, real64_t& r_result);
void MCMathEvalAsin(MCExecContext& ctxt, real64_t p_in, real64_t& r_result);
void MCMathEvalAtan(MCExecContext& ctxt, real64_t p_in, real64_t& r_result);
void MCMathEvalAtan2(MCExecContext& ctxt, real64_t p_y, real64_t p_x, real64_t& r_result);
void MCMathEvalCos(MCExecContext& ctxt, real64_t p_in, real64_t& r_result);
void MCMathEvalSin(MCExecContext& ctxt, real64_t p_in, real64_t& r_result);
void MCMathEvalTan(MCExecContext& ctxt, real64_t p_in, real64_t& r_result);

void MCMathEvalExp(MCExecContext& ctxt, real64_t p_in, real64_t& r_result);
void MCMathEvalExp1(MCExecContext& ctxt, real64_t p_in, real64_t& r_result);
void MCMathEvalExp2(MCExecContext& ctxt, real64_t p_in, real64_t& r_result);
void MCMathEvalExp10(MCExecContext& ctxt, real64_t p_in, real64_t& r_result);
void MCMathEvalLn(MCExecContext& ctxt, real64_t p_in, real64_t& r_result);
void MCMathEvalLn1(MCExecContext& ctxt, real64_t p_in, real64_t& r_result);
void MCMathEvalLog2(MCExecContext& ctxt, real64_t p_in, real64_t& r_result);
void MCMathEvalLog10(MCExecContext& ctxt, real64_t p_in, real64_t& r_result);
void MCMathEvalSqrt(MCExecContext& ctxt, real64_t p_in, real64_t& r_result);

void MCMathEvalAnnuity(MCExecContext& ctxt, real64_t p_rate, real64_t p_periods, real64_t& r_result);
void MCMathEvalCompound(MCExecContext& ctxt, real64_t p_rate, real64_t p_periods, real64_t& r_result);

void MCMathEvalArithmeticMean(MCExecContext& ctxt, real64_t *p_values, uindex_t p_count, real64_t& r_result);
void MCMathEvalMedian(MCExecContext& ctxt, real64_t *p_values, uindex_t p_count, real64_t& r_result);
void MCMathEvalMin(MCExecContext& ctxt, real64_t *p_values, uindex_t p_count, real64_t& r_result);
void MCMathEvalMax(MCExecContext& ctxt, real64_t *p_values, uindex_t p_count, real64_t& r_result);
void MCMathEvalSampleStdDev(MCExecContext& ctxt, real64_t *p_values, uindex_t p_count, real64_t& r_result);
void MCMathEvalSum(MCExecContext& ctxt, real64_t *p_values, uindex_t p_count, real64_t& r_result);

void MCMathEvalAverageDeviation(MCExecContext& ctxt, real64_t *p_values, uindex_t p_count, real64_t& r_result);
void MCMathEvalGeometricMean(MCExecContext& ctxt, real64_t *p_values, uindex_t p_count, real64_t& r_result);
void MCMathEvalHarmonicMean(MCExecContext& ctxt, real64_t *p_values, uindex_t p_count, real64_t& r_result);
void MCMathEvalPopulationStdDev(MCExecContext& ctxt, real64_t *p_values, uindex_t p_count, real64_t& r_result);
void MCMathEvalPopulationVariance(MCExecContext& ctxt, real64_t *p_values, uindex_t p_count, real64_t& r_result);
void MCMathEvalSampleVariance(MCExecContext& ctxt, real64_t *p_values, uindex_t p_count, real64_t& r_result);

void MCMathEvalRandom(MCExecContext& ctxt, real64_t p_in, real64_t& r_result);

void MCMathEvalBitwiseAnd(MCExecContext& ctxt, uinteger_t p_left, uinteger_t p_right, uinteger_t& r_result);
void MCMathEvalBitwiseNot(MCExecContext& ctxt, uinteger_t p_right, uinteger_t& r_result);
void MCMathEvalBitwiseOr(MCExecContext& ctxt, uinteger_t p_left, uinteger_t p_right, uinteger_t& r_result);
void MCMathEvalBitwiseXor(MCExecContext& ctxt, uinteger_t p_left, uinteger_t p_right, uinteger_t& r_result);

void MCMathEvalDiv(MCExecContext& ctxt, real64_t p_left, real64_t p_right, real64_t& r_result);
void MCMathEvalDivArrayByNumber(MCExecContext& ctxt, MCArrayRef p_array, real64_t p_number, MCArrayRef& r_result);
void MCMathEvalDivArrayByArray(MCExecContext& ctxt, MCArrayRef p_left, MCArrayRef p_right, MCArrayRef& r_result);
void MCMathEvalSubtract(MCExecContext& ctxt, real64_t p_left, real64_t p_right, real64_t& r_result);
void MCMathEvalSubtractNumberFromArray(MCExecContext& ctxt, MCArrayRef p_array, real64_t p_number, MCArrayRef& r_result);
void MCMathEvalSubtractArrayFromArray(MCExecContext& ctxt, MCArrayRef p_left, MCArrayRef p_right, MCArrayRef& r_result);
void MCMathEvalMod(MCExecContext& ctxt, real64_t p_left, real64_t p_right, real64_t& r_result);
void MCMathEvalModArrayByNumber(MCExecContext& ctxt, MCArrayRef p_array, real64_t p_number, MCArrayRef& r_result);
void MCMathEvalModArrayByArray(MCExecContext& ctxt, MCArrayRef p_left, MCArrayRef p_right, MCArrayRef& r_result);
void MCMathEvalWrap(MCExecContext& ctxt, real64_t p_left, real64_t p_right, real64_t& r_result);
void MCMathEvalWrapArrayByNumber(MCExecContext& ctxt, MCArrayRef p_array, real64_t p_number, MCArrayRef& r_result);
void MCMathEvalWrapArrayByArray(MCExecContext& ctxt, MCArrayRef p_left, MCArrayRef p_right, MCArrayRef& r_result);
void MCMathEvalOver(MCExecContext& ctxt, real64_t p_left, real64_t p_right, real64_t& r_result);
void MCMathEvalOverArrayByNumber(MCExecContext& ctxt, MCArrayRef p_array, real64_t p_number, MCArrayRef& r_result);
void MCMathEvalOverArrayByArray(MCExecContext& ctxt, MCArrayRef p_left, MCArrayRef p_right, MCArrayRef& r_result);
void MCMathEvalAdd(MCExecContext& ctxt, real64_t p_left, real64_t p_right, real64_t& r_result);
void MCMathEvalAddNumberToArray(MCExecContext& ctxt, MCArrayRef p_array, real64_t p_number, MCArrayRef& r_result);
void MCMathEvalAddArrayToArray(MCExecContext& ctxt, MCArrayRef p_left, MCArrayRef p_right, MCArrayRef& r_result);
void MCMathEvalMultiply(MCExecContext& ctxt, real64_t p_left, real64_t p_right, real64_t& r_result);
void MCMathEvalMultiplyArrayByNumber(MCExecContext& ctxt, MCArrayRef p_array, real64_t p_number, MCArrayRef& r_result);
void MCMathEvalMultiplyArrayByArray(MCExecContext& ctxt, MCArrayRef p_left, MCArrayRef p_right, MCArrayRef& r_result);

void MCMathEvalPower(MCExecContext& ctxt, real64_t p_left, real64_t p_right, real64_t& r_result);

// OXT-Beyond: the compiled tier's arithmetic (exec-math.cpp, operator.cpp,
//   OXT_COMPILE). The function that gives the number p_eval gives, one of
//   MCMathEvalAdd, Subtract, Multiply, Over, Div, Mod and Wrap, when p_eval
//   gives it with no error and not as HyperCard's answer, and that returns
//   false, throwing nothing, where p_eval would do either; nil for any
//   other p_eval
typedef bool (*MCMathComputeFunction)(MCExecContext& ctxt, real64_t p_left, real64_t p_right, real64_t& r_result);
MCMathComputeFunction MCMathComputeFunctionFor(void (*p_eval)(MCExecContext&, real64_t, real64_t, real64_t&));

void MCMathEvalIsAnInteger(MCExecContext& ctxt, MCValueRef p_value, bool& r_result);
void MCMathEvalIsNotAnInteger(MCExecContext& ctxt, MCValueRef p_value, bool& r_result);
void MCMathEvalIsANumber(MCExecContext& ctxt, MCValueRef p_value, bool& r_result);
void MCMathEvalIsNotANumber(MCExecContext& ctxt, MCValueRef p_value, bool& r_result);

void MCMathGetRandomSeed(MCExecContext& ctxt, integer_t& r_value);
void MCMathSetRandomSeed(MCExecContext& ctxt, integer_t p_value);
                            
#define MCMathExecAddNumberToNumber(ctxt, a, b, r) MCMathEvalAdd(ctxt, a, b, r)
#define MCMathExecAddNumberToArray(ctxt, a, b, r) MCMathEvalAddNumberToArray(ctxt, b, a, r)
#define MCMathExecAddArrayToArray(ctxt, a, b, r) MCMathEvalAddArrayToArray(ctxt, a, b, r)
#define MCMathExecSubtractNumberFromNumber(ctxt, a, b, r) MCMathEvalSubtract(ctxt, b, a, r)
#define MCMathExecSubtractNumberFromArray(ctxt, a, b, r) MCMathEvalSubtractNumberFromArray(ctxt, b, a, r)
#define MCMathExecSubtractArrayFromArray(ctxt, a, b, r) MCMathEvalSubtractArrayFromArray(ctxt, b, a, r)
#define MCMathExecDivideNumberByNumber(ctxt, a, b, r) MCMathEvalOver(ctxt, a, b, r)
#define MCMathExecDivideArrayByNumber(ctxt, a, b, r) MCMathEvalOverArrayByNumber(ctxt, a, b, r)
#define MCMathExecDivideArrayByArray(ctxt, a, b, r) MCMathEvalOverArrayByArray(ctxt, a, b, r)
#define MCMathExecMultiplyNumberByNumber(ctxt, a, b, r) MCMathEvalMultiply(ctxt, a, b, r)
#define MCMathExecMultiplyArrayByNumber(ctxt, a, b, r) MCMathEvalMultiplyArrayByNumber(ctxt, a, b, r)
#define MCMathExecMultiplyArrayByArray(ctxt, a, b, r) MCMathEvalMultiplyArrayByArray(ctxt, a, b, r)

////////////////////////////////////////////////////////////////////////////////

#endif // __MC_EXEC_MATH__
