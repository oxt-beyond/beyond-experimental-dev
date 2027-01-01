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

#include <float.h>

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticExecAddIntegerToInteger(integer_t p_number, integer_t& x_target)
{
    if (p_number > 0 && INTEGER_MAX - p_number < x_target)
        // overflow
        return;
    else if (p_number < 0 && INTEGER_MIN - p_number > x_target)
        // underflow
        return;
    else
        x_target += p_number;
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticExecAddRealToReal(double p_number, double& x_target)
{
    x_target += p_number;
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticExecAddNumberToNumber(OXTNumberRef p_number, OXTNumberRef& x_target)
{    
    double t_target, t_number;
    t_target = OXTNumberFetchAsReal(x_target);
    t_number = OXTNumberFetchAsReal(p_number);
    
    OXTArithmeticExecAddRealToReal(t_number, t_target);
    
    OXTAutoNumberRef t_new_number;
    OXTNumberCreateWithReal(t_target, &t_new_number);
    
    OXTValueAssign(x_target, *t_new_number);
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticExecSubtractIntegerFromInteger(integer_t p_number, integer_t& x_target)
{
    if (p_number > 0 && INTEGER_MIN + p_number > x_target)
        // overflow
        return;
    else if (p_number < 0 && INTEGER_MAX + p_number < x_target)
        // underflow
        return;
    else
        x_target -= p_number;
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticExecSubtractRealFromReal(double p_number, double& x_target)
{
    x_target -= p_number;
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticExecSubtractNumberFromNumber(OXTNumberRef p_number, OXTNumberRef& x_target)
{
    double t_target, t_number;
    t_target = OXTNumberFetchAsReal(x_target);
    t_number = OXTNumberFetchAsReal(p_number);
    
    OXTArithmeticExecSubtractRealFromReal(t_number, t_target);
    
    OXTAutoNumberRef t_new_number;
    OXTNumberCreateWithReal(t_target, &t_new_number);
    
    OXTValueAssign(x_target, *t_new_number);
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticExecMultiplyIntegerByInteger(integer_t& x_target, integer_t p_number)
{
    // (Those that don't fit leave it as it is, as in the functions above)
    int64_t t_product = int64_t(x_target) * p_number;
    if (t_product >= INTEGER_MIN && t_product <= INTEGER_MAX)
        x_target = integer_t(t_product);
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticExecMultiplyRealByReal(double& x_target, double p_number)
{
    x_target *= p_number;
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticExecMultiplyNumberByNumber(OXTNumberRef& x_target, OXTNumberRef p_number)
{
    double t_target, t_number;
    t_target = OXTNumberFetchAsReal(x_target);
    t_number = OXTNumberFetchAsReal(p_number);
    
    OXTArithmeticExecMultiplyRealByReal(t_target, t_number);
    
    OXTAutoNumberRef t_new_number;
    OXTNumberCreateWithReal(t_target, &t_new_number);
    
    OXTValueAssign(x_target, *t_new_number);
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticExecDivideIntegerByInteger(integer_t& x_target, integer_t p_number)
{
    if (p_number == 0)
    {
        OXTErrorThrowGeneric(OXTSTR("division by zero"));
        return;
    }
    
    // (Only the least number divided by -1 doesn't fit. It is left as it is)
    int64_t t_quotient = int64_t(x_target) / p_number;
    if (t_quotient <= INTEGER_MAX)
        x_target = integer_t(t_quotient);
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticExecDivideRealByReal(double& x_target, double p_number)
{
    x_target /= p_number;
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticExecDivideNumberByNumber(OXTNumberRef& x_target, OXTNumberRef p_number)
{
    double t_target, t_number;
    t_target = OXTNumberFetchAsReal(x_target);
    t_number = OXTNumberFetchAsReal(p_number);
    
    OXTArithmeticExecDivideRealByReal(t_target, t_number);
    
    OXTAutoNumberRef t_new_number;
    OXTNumberCreateWithReal(t_target, &t_new_number);
    
    OXTValueAssign(x_target, *t_new_number);
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalIntegerPlusInteger(integer_t p_left, integer_t p_right, integer_t& r_output)
{
    OXTArithmeticExecAddIntegerToInteger(p_left, p_right);
    
    //if no error
    r_output = p_right;
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalRealPlusReal(double p_left, double p_right, double& r_output)
{
    OXTArithmeticExecAddRealToReal(p_left, p_right);
    
    //if no error
    r_output = p_right;
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalNumberPlusNumber(OXTNumberRef p_left, OXTNumberRef p_right, OXTNumberRef& r_output)
{
    OXTNumberRef t_number;
    OXTNumberCreateWithReal(OXTNumberFetchAsReal(p_right), t_number);
    OXTArithmeticExecAddNumberToNumber(p_left, t_number);
    
    r_output = t_number;
    return;
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalIntegerMinusInteger(integer_t p_left, integer_t p_right, integer_t& r_output)
{
    OXTArithmeticExecSubtractIntegerFromInteger(p_right, p_left);
    
    //if no error
    r_output = p_left;
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalRealMinusReal(double p_left, double p_right, double& r_output)
{
    OXTArithmeticExecSubtractRealFromReal(p_right, p_left);
    
    //if no error
    r_output = p_left;
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalNumberMinusNumber(OXTNumberRef p_left, OXTNumberRef p_right, OXTNumberRef& r_output)
{
    OXTNumberRef t_number;
    OXTNumberCreateWithReal(OXTNumberFetchAsReal(p_left), t_number);
    OXTArithmeticExecSubtractNumberFromNumber(p_right, t_number);
    
    r_output = t_number;
    return;
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalIntegerTimesInteger(integer_t p_left, integer_t p_right, integer_t& r_output)
{
    OXTArithmeticExecMultiplyIntegerByInteger(p_left, p_right);
    
    //if no error
    r_output = p_left;
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalRealTimesReal(double p_left, double p_right, double& r_output)
{
    OXTArithmeticExecMultiplyRealByReal(p_left, p_right);
    
    //if no error
    r_output = p_left;
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalNumberTimesNumber(OXTNumberRef p_left, OXTNumberRef p_right, OXTNumberRef& r_output)
{
    OXTNumberRef t_number;
    OXTNumberCreateWithReal(OXTNumberFetchAsReal(p_right), t_number);
    OXTArithmeticExecMultiplyNumberByNumber(t_number, p_left);
    
    r_output = t_number;
    return;
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalIntegerOverInteger(integer_t p_left, integer_t p_right, integer_t& r_output)
{
    OXTArithmeticExecDivideIntegerByInteger(p_left, p_right);
    
    //if no error
    r_output = p_left;
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalRealOverReal(double p_left, double p_right, double& r_output)
{
    OXTArithmeticExecDivideRealByReal(p_left, p_right);
    
    //if no error
    r_output = p_left;
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalNumberOverNumber(OXTNumberRef p_left, OXTNumberRef p_right, OXTNumberRef& r_output)
{
    OXTNumberRef t_number;
    OXTNumberCreateWithReal(OXTNumberFetchAsReal(p_left), t_number);
    OXTArithmeticExecDivideNumberByNumber(t_number, p_right);
    
    r_output = t_number;
    return;
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalIntegerModInteger(integer_t p_left, integer_t p_right, integer_t& r_output)
{
    if (p_right == 0)
        return;
    
    r_output = fmod(double(p_left), double(p_right));
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalRealModReal(double p_left, double p_right, double& r_output)
{
    r_output = fmod(p_left, p_right);
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalNumberModNumber(OXTNumberRef p_left, OXTNumberRef p_right, OXTNumberRef& r_output)
{
    double t_left, t_right;
    t_left = OXTNumberFetchAsReal(p_left);
    t_right = OXTNumberFetchAsReal(p_right);
    
    double t_result;
    OXTArithmeticEvalRealModReal(t_left, t_right, t_result);
    
    OXTNumberCreateWithReal(t_result, r_output);
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalIntegerWrapInteger(integer_t p_left, integer_t p_right, integer_t& r_output)
{
    if (p_right == 0)
        return;
    
	// (As real numbers, as the least integer has no positive one)
	double t_y;
	t_y = p_left > 0 ? double(p_right) : -double(p_right);
	if (p_left >= 0)
		r_output = (fmod(double(p_left) - 1, t_y) + 1);
	else
		r_output = -(fmod(-double(p_left) - 1, t_y) + 1);
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalRealWrapReal(double p_left, double p_right, double& r_output)
{
    double t_y;
	t_y = p_left > 0 ? p_right : -p_right;
	if (p_left >= 0)
		r_output = (fmod(p_left - 1, t_y) + 1);
	else
		r_output = -(fmod(-p_left - 1, t_y) + 1);
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalNumberWrapNumber(OXTNumberRef p_left, OXTNumberRef p_right, OXTNumberRef& r_output)
{
    double t_left, t_right;
    t_left = OXTNumberFetchAsReal(p_left);
    t_right = OXTNumberFetchAsReal(p_right);
    
    double t_result;
    OXTArithmeticEvalRealWrapReal(t_left, t_right, t_result);
    
    OXTNumberCreateWithReal(t_result, r_output);
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalIntegerIsGreaterThanInteger(integer_t p_left, integer_t p_right, bool& r_output)
{
    r_output = (p_left > p_right);
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalRealIsGreaterThanReal(double p_left, double p_right, bool& r_output)
{
    r_output = (p_left > p_right);
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalNumberIsGreaterThanNumber(OXTNumberRef p_left, OXTNumberRef p_right, bool& r_output)
{
    r_output = (OXTNumberFetchAsReal(p_left) > OXTNumberFetchAsReal(p_right));
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalIntegerIsGreaterThanOrEqualToInteger(integer_t p_left, integer_t p_right, bool& r_output)
{
    r_output = (p_left >= p_right);
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalRealIsGreaterThanOrEqualToReal(double p_left, double p_right, bool& r_output)
{
    r_output = (p_left >= p_right);
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalNumberIsGreaterThanOrEqualToNumber(OXTNumberRef p_left, OXTNumberRef p_right, bool& r_output)
{
    r_output = (OXTNumberFetchAsReal(p_left) >= OXTNumberFetchAsReal(p_right));
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalIntegerIsLessThanInteger(integer_t p_left, integer_t p_right, bool& r_output)
{
    r_output = (p_left < p_right);
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalRealIsLessThanReal(double p_left, double p_right, bool& r_output)
{
    r_output = (p_left < p_right);
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalNumberIsLessThanNumber(OXTNumberRef p_left, OXTNumberRef p_right, bool& r_output)
{
    r_output = (OXTNumberFetchAsReal(p_left) < OXTNumberFetchAsReal(p_right));
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalIntegerIsLessThanOrEqualToInteger(integer_t p_left, integer_t p_right, bool& r_output)
{
    r_output = (p_left <= p_right);
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalRealIsLessThanOrEqualToReal(double p_left, double p_right, bool& r_output)
{
    r_output = (p_left <= p_right);
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalNumberIsLessThanOrEqualToNumber(OXTNumberRef p_left, OXTNumberRef p_right, bool& r_output)
{
    r_output = (OXTNumberFetchAsReal(p_left) <= OXTNumberFetchAsReal(p_right));
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalPlusInteger(integer_t p_operand, integer_t& r_output)
{
    r_output = p_operand;
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalPlusReal(double p_operand, double& r_output)
{
    r_output = p_operand;
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalPlusNumber(OXTNumberRef p_operand, OXTNumberRef& r_output)
{
    r_output = OXTValueRetain(p_operand);
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalMinusInteger(integer_t p_operand, integer_t& r_output)
{
    r_output = -p_operand;
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalMinusReal(double p_operand, double& r_output)
{
    r_output = -p_operand;
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalMinusNumber(OXTNumberRef p_operand, OXTNumberRef& r_output)
{
    if (OXTNumberIsInteger(p_operand))
        OXTNumberCreateWithInteger(-OXTNumberFetchAsInteger(p_operand), r_output);
    else
        OXTNumberCreateWithReal(-OXTNumberFetchAsReal(p_operand), r_output);
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalEqualToInteger(integer_t p_left, integer_t p_right, bool& r_output)
{
    r_output = p_left == p_right;
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalEqualToReal(double p_left, double p_right, bool& r_output)
{
    r_output = p_left == p_right;
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalEqualToNumber(OXTNumberRef p_left, OXTNumberRef p_right, bool& r_output)
{
    r_output = OXTNumberFetchAsReal(p_left) == OXTNumberFetchAsReal(p_right);
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalNotEqualToInteger(integer_t p_left, integer_t p_right, bool& r_output)
{
    r_output = p_left != p_right;
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalNotEqualToReal(double p_left, double p_right, bool& r_output)
{
    r_output = p_left != p_right;
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalNotEqualToNumber(OXTNumberRef p_left, OXTNumberRef p_right, bool& r_output)
{
    r_output = OXTNumberFetchAsReal(p_left) != OXTNumberFetchAsReal(p_right);
}

////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" OXT_DLLEXPORT_DEF OXTStringRef OXTArithmeticExecFormatNumberAsString(OXTNumberRef p_operand)
{
    OXTAutoStringRef t_output;
	if (OXTNumberIsInteger(p_operand))
	{
		if (!OXTStringFormat(&t_output, "%i", OXTNumberFetchAsInteger(p_operand)))
		{
			return nil;
		}
	}
	else
	{
		double t_real = OXTNumberFetchAsReal(p_operand);
		if (!OXTStringFormat(&t_output, "%g", t_real))
		{
			return nil;
		}
		OXTStringSetNumericValue(*t_output, t_real);
	}

    return OXTValueRetain(*t_output);
}

extern "C" OXT_DLLEXPORT_DEF OXTValueRef OXTArithmeticExecParseStringAsNumber(OXTStringRef p_operand)
{
    double t_converted;

    if (!(OXTStringGetNumericValue(p_operand, t_converted) ||
          OXTTypeConvertStringToReal(p_operand, t_converted)))
        return OXTValueRetain(kOXTNull);

    OXTAutoNumberRef t_number;
    if (!OXTNumberCreateWithReal(t_converted, &t_number))
        return OXTValueRetain(kOXTNull);
    
    return OXTValueRetain(*t_number);
}

extern "C" OXT_DLLEXPORT_DEF OXTValueRef OXTArithmeticExecParseListOfStringAsListOfNumber(OXTProperListRef p_list_of_string)
{
    OXTAutoProperListRef t_output;
    if (!OXTProperListCreateMutable(&t_output))
        return OXTValueRetain(kOXTNull);
    
    for(uindex_t i = 0; i < OXTProperListGetLength(p_list_of_string); i++)
    {
        OXTValueRef t_element;
        t_element = OXTProperListFetchElementAtIndex(p_list_of_string, i);
        if (OXTValueGetTypeCode(t_element) != kOXTValueTypeCodeString)
        {
            OXTErrorThrowGeneric(OXTSTR("not a list of string"));
            return OXTValueRetain(kOXTNull);
        }
        
        OXTAutoValueRef t_number;
        t_number.Give(OXTArithmeticExecParseStringAsNumber((OXTStringRef)t_element));
        if (!OXTProperListPushElementOntoBack(*t_output, *t_number))
            return OXTValueRetain(kOXTNull);
    }
    
    OXTAutoProperListRef t_list;
    if (!OXTProperListCopy(*t_output, &t_list))
        return OXTValueRetain(kOXTNull);
    
    return OXTValueRetain(*t_list);
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalNumberFormattedAsString(OXTNumberRef p_operand, OXTStringRef& r_output)
{
    r_output = OXTArithmeticExecFormatNumberAsString(p_operand);
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalStringParsedAsNumber(OXTStringRef p_operand, OXTValueRef& r_output)
{
    r_output = OXTArithmeticExecParseStringAsNumber(p_operand);
}

extern "C" OXT_DLLEXPORT_DEF void OXTArithmeticEvalListOfStringParsedAsListOfNumber(OXTProperListRef p_list_of_string, OXTValueRef& r_output)
{
    r_output = OXTArithmeticExecParseListOfStringAsListOfNumber(p_list_of_string);
}

////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" bool com_livecode_arithmetic_Initialize(void)
{
    return true;
}

extern "C" void com_livecode_arithmetic_Finalize(void)
{
}

////////////////////////////////////////////////////////////////////////////////////////////////////
