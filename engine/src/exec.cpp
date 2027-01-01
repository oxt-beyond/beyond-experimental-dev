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
   Seth Morrow (2026), Mark Wieder (2026), Emily-Elizabeth Howard (2026) and
   Stam Kapetanakis (2026); its Git history and CHANGELOG.md say what
   changed. */

#include "prefix.h"
#include "foundation-chunk.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "oxterror.h"
#include "scriptcontexts.h"
#include "scriptflow.h"
#include "scriptobject.h"
#include "colornames.h"
#include "engine-settings.h"
#include "util.h"
#include "securemode.h"
#include "exec-context.h"
#include "exec-traits.h"
#include "exec-types.h"
#include "variable.h"
#include "handler.h"
#include "hndlrlst.h"
#include "keywords.h"

#include "osspec.h"

#include "scriptdebugger.h"
#include "param.h"

#include "statemnt.h"
#include "scriptpt.h"
#include "newobj.h"
#include "nomemory.h"
#include "callstack.h"

////////////////////////////////////////////////////////////////////////////////

bool OXTExecContext::ForceToString(OXTValueRef p_value, OXTStringRef& r_string)
{
    return ConvertToString(p_value, r_string);
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: whether the object whose script runs is in a stack whose
//   hyperTalkCompatible is true (OXTStack::ishypertalkcompatible), where
//   numbers follow HyperCard's arithmetic (OXTMathHyperTalkResult) and are
//   shown as HyperCard showed them (OXTExecFormatHyperTalkNumber)
bool OXTExecContext::IsHyperTalkCompatible(void) const
{
	return OXTScriptObjectIsHyperTalkCompatible(GetObject());
}

// OXT-Beyond: an infinite number or a NAN as HyperCard showed it, where
//   this engine shows "inf" and "nan": INF, -INF, and NAN with the code
//   HyperCard's numbers (SANE's) gave it for what made it, in three
//   digits (0/0 is NAN(004), sqrt(-1) -NAN(001)), which exec-math.cpp
//   keeps in the NAN's payload. A NAN with no such code (one read from
//   text, or made from an infinity) is NAN. The string keeps the number
//   itself as its numeric value, so that the NAN read back is the same: a
//   new string, as OXTU_r8tos makes, never OXTSTR's shared one.
static bool OXTExecFormatHyperTalkNumber(real64_t p_real, OXTStringRef& r_string)
{
	OXTAutoStringRef t_string;
	bool t_success;
	if (!OXTS_isnan(p_real))
		t_success = OXTStringCreateWithCString(p_real < 0.0 ? "-INF" : "INF", &t_string);
	else
	{
		uint64_t t_bits;
		memcpy(&t_bits, &p_real, sizeof(t_bits));
		// the payload, below the quiet bit
		uint64_t t_code = t_bits & 0x0007FFFFFFFFFFFFULL;
		if (t_code == 0 || t_code > 255)
			t_success = OXTStringCreateWithCString("NAN", &t_string);
		else
			t_success = OXTStringFormat(&t_string, "%sNAN(%03u)", (t_bits >> 63) != 0 ? "-" : "", (unsigned int)t_code);
	}
	return t_success &&
		OXTStringSetNumericValue(*t_string, p_real) &&
		OXTStringCopy(*t_string, r_string);
}

// OXT-Beyond: a NAN read from text as HyperCard read it, in a stack whose
//   hyperTalkCompatible is true: [-]NAN(036) has the code 36, in decimal,
//   where strtod reads the code in octal (30) or in hex (54), or not at
//   all, as the platform has it. x_number is the NAN strtod read, and is
//   left so unless the text is a NAN with a code from 1 to 255.
static void OXTExecReadHyperTalkNAN(OXTStringRef p_string, real64_t& x_number)
{
	OXTAutoStringRefAsCString t_cstring;
	if (!t_cstring . Lock(p_string))
		return;
	const char *t_chars = *t_cstring;
	uindex_t t_length = t_cstring . Size();
	uindex_t t_index = 0;
	// with spaces around it, as OXTTypeConvertStringToReal allows
	while (t_index < t_length && isspace((uint8_t)t_chars[t_index]))
		t_index++;
	bool t_negative = t_index < t_length && t_chars[t_index] == '-';
	if (t_index < t_length && (t_chars[t_index] == '-' || t_chars[t_index] == '+'))
		t_index++;
	if (t_length - t_index < 5 ||
		tolower((uint8_t)t_chars[t_index]) != 'n' ||
		tolower((uint8_t)t_chars[t_index + 1]) != 'a' ||
		tolower((uint8_t)t_chars[t_index + 2]) != 'n' ||
		t_chars[t_index + 3] != '(')
		return;
	t_index += 4;
	uint32_t t_code = 0;
	while (t_index < t_length && isdigit((uint8_t)t_chars[t_index]) && t_code <= 255)
		t_code = t_code * 10 + (t_chars[t_index++] - '0');
	if (t_index >= t_length || t_chars[t_index++] != ')' || t_code == 0 || t_code > 255)
		return;
	while (t_index < t_length && isspace((uint8_t)t_chars[t_index]))
		t_index++;
	if (t_index != t_length)
		return;
	uint64_t t_bits = 0x7FF8000000000000ULL | t_code;
	if (t_negative)
		t_bits |= 0x8000000000000000ULL;
	memcpy(&x_number, &t_bits, sizeof(x_number));
}

bool OXTExecContext::ConvertToString(OXTValueRef p_value, OXTStringRef& r_string)
{
    switch(OXTValueGetTypeCode(p_value))
    {
    case kOXTValueTypeCodeNull:
    case kOXTValueTypeCodeArray:
        r_string = OXTValueRetain(kOXTEmptyString);
        return true;
    case kOXTValueTypeCodeBoolean:
        r_string = OXTValueRetain(p_value == kOXTTrue ? kOXTTrueString : kOXTFalseString);
        return true;
    case kOXTValueTypeCodeName:
        r_string = OXTValueRetain(OXTNameGetString((OXTNameRef)p_value));
        return true;
    case kOXTValueTypeCodeString:
        return OXTStringCopy((OXTStringRef)p_value, r_string);
    case kOXTValueTypeCodeData:
        return OXTStringCreateWithNativeChars((const char_t *)OXTDataGetBytePtr((OXTDataRef)p_value), OXTDataGetLength((OXTDataRef)p_value), r_string);
    case kOXTValueTypeCodeList:
        return OXTListCopyAsString((OXTListRef)p_value, r_string);
    case kOXTValueTypeCodeNumber:
    {
	    OXTNumberRef t_number = reinterpret_cast<OXTNumberRef>(p_value);
	    if (OXTNumberIsInteger(t_number))
            // SN-2014-04-28 [[ StonCache ]]
            // Stores the numeric value in the string
		    return
			    OXTStringFormat(r_string, "%d", OXTNumberFetchAsInteger(t_number)) &&
			    OXTStringSetNumericValue(r_string, OXTNumberFetchAsReal(t_number));
	    else
	    {
		    // OXT-Beyond: HyperCard's INF and NAN (OXTExecFormatHyperTalkNumber)
		    real64_t t_real = OXTNumberFetchAsReal(t_number);
		    if (!OXTS_isfinite(t_real) && IsHyperTalkCompatible())
			    return OXTExecFormatHyperTalkNumber(t_real, r_string);
		    return OXTU_r8tos(t_real,
		                     m_nffw, m_nftrailing, m_nfforce, r_string);
	    }
    }
    break;
    default:
        break;
    }
    return false;
}

// OXT-Beyond: the number in text (or in a name's text), as ConvertToNumber
// has always read it: empty is 0; a number already worked out for the text
// is used; text that failed before is not parsed again; and the number is
// kept with the text when convertOctals is false. ConvertToNumber and
// ConvertToReal share it, so that they cannot read text differently.
// r_number is set only on success, as the number made from it was.
static bool OXTExecConvertTextToReal(OXTExecContext& ctxt, OXTStringRef p_text, real64_t& r_number)
{
    double t_number;
    t_number = 0.0;
    // SN-2014-04-28 [[ StonCache ]]
    // Fetches the numeric value in case it exists, or stores the one therefore computed otherwise
    if (OXTStringGetLength(p_text) != 0 && !OXTStringGetNumericValue(p_text, t_number))
    {
        bool t_convert_octals;
        t_convert_octals = ctxt . GetConvertOctals();
        
        // A string which has already failed to convert is not parsed
        // again. As with the numeric value, this is only relied on
        // when octals are not being converted.
        if (!t_convert_octals && OXTStringIsNotNumeric(p_text))
            return false;
        
        if (!OXTTypeConvertStringToReal(p_text, t_number, t_convert_octals))
        {
            // (Text that could not be read for want of memory may be a number)
            if (!t_convert_octals && !OXTNoMemoryIsWhy())
                (void)OXTStringSetIsNotNumeric(p_text);
            return false;
        }

        // OXT-Beyond: HyperCard's NAN(036) (OXTExecReadHyperTalkNAN)
        if (OXTS_isnan(t_number) && ctxt . IsHyperTalkCompatible())
            OXTExecReadHyperTalkNAN(p_text, t_number);

        // Converting to octals doesn't generate the 10-based number stored in the string
        if (!t_convert_octals)
            (void)OXTStringSetNumericValue(p_text, t_number);
    }
    
    r_number = t_number;
    return true;
}

bool OXTExecContext::ConvertToNumber(OXTValueRef p_value, OXTNumberRef& r_number)
{
    switch(OXTValueGetTypeCode(p_value))
    {
    case kOXTValueTypeCodeNull:
        return OXTNumberCreateWithInteger(0, r_number);
    case kOXTValueTypeCodeBoolean:
    case kOXTValueTypeCodeArray:
    case kOXTValueTypeCodeList:
        break;
    case kOXTValueTypeCodeNumber:
        return OXTValueCopy(p_value, (OXTValueRef&)r_number);
    case kOXTValueTypeCodeName:
        {
            double t_number;
            if (!OXTExecConvertTextToReal(*this, OXTNameGetString((OXTNameRef)p_value), t_number))
                break;

            return OXTNumberCreateWithReal(t_number, r_number);
        }
    case kOXTValueTypeCodeString:
        {
            double t_number;
            if (!OXTExecConvertTextToReal(*this, (OXTStringRef)p_value, t_number))
                break;

            return OXTNumberCreateWithReal(t_number, r_number);
        }
    case kOXTValueTypeCodeData:
        {
            double t_number;
            t_number = 0.0;
            if (!OXTTypeConvertDataToReal((OXTDataRef)p_value, t_number, m_convertoctals))
                break;
            
            return OXTNumberCreateWithReal(t_number, r_number);
        }
    default:
        break;
    }

    return false;
}

// OXT-Beyond: the real ConvertToNumber's number would hold, worked out case
// by case as ConvertToNumber does, without making that number only to read
// it and release it: that cost an allocation and a release every time text
// was used as a number, a number literal in arithmetic included. Null is
// the whole number 0, a number is read as OXTNumberFetchAsReal reads it, and
// r_double is set only on success, as before.
bool OXTExecContext::ConvertToReal(OXTValueRef p_value, real64_t& r_double)
{
    switch(OXTValueGetTypeCode(p_value))
    {
    case kOXTValueTypeCodeNull:
        r_double = 0.0;
        return true;
    case kOXTValueTypeCodeNumber:
        r_double = OXTNumberFetchAsReal((OXTNumberRef)p_value);
        return true;
    case kOXTValueTypeCodeName:
        return OXTExecConvertTextToReal(*this, OXTNameGetString((OXTNameRef)p_value), r_double);
    case kOXTValueTypeCodeString:
        return OXTExecConvertTextToReal(*this, (OXTStringRef)p_value, r_double);
    case kOXTValueTypeCodeData:
        {
            double t_number;
            t_number = 0.0;
            if (!OXTTypeConvertDataToReal((OXTDataRef)p_value, t_number, m_convertoctals))
                return false;
            
            r_double = t_number;
            return true;
        }
    default:
        return false;
    }
}

// SN-2014-12-03: [[ Bug 14147 ]] Array conversion is not always permissive, neither always strict
bool OXTExecContext::ConvertToArray(OXTValueRef p_value, OXTArrayRef &r_array, bool p_strict)
{
    if (OXTValueIsEmpty(p_value))
    {
        r_array = OXTValueRetain(kOXTEmptyArray);
        return true;
    }
    
	if (OXTValueGetTypeCode(p_value) != kOXTValueTypeCodeArray)
    {
        // FG-2014-10-21: [[ Bugfix 13724 ]] The legacy behavior requires that
        // anything that can be converted to a string will convert to an empty
        // array (for example, 'the extents of "foo"' should return empty
        // rather than throwing an error).
        OXTAutoStringRef t_ignored;
        // SN-2014-12-03: [[ Bug 14147 ]] Do not try the string conversion if the
        if (!p_strict && ConvertToString(p_value, &t_ignored))
        {
            r_array = OXTValueRetain(kOXTEmptyArray);
            return true;
        }
        
        return false;
    }
    
    r_array = OXTValueRetain((OXTArrayRef)p_value);
	return true;
}

bool OXTExecContext::ConvertToInteger(OXTValueRef p_value, integer_t& r_integer)
{
	OXTAutoNumberRef t_number;
    if (!ConvertToNumber(p_value, &t_number))
		return false;
	r_integer = OXTNumberFetchAsInteger(*t_number);
	return true;
}

bool OXTExecContext::ConvertToUnsignedInteger(OXTValueRef p_value, uinteger_t& r_integer)
{
	OXTAutoNumberRef t_number;
    if (!ConvertToNumber(p_value, &t_number))
		return false;
	r_integer = OXTNumberFetchAsUnsignedInteger(*t_number);
	return true;
}

bool OXTExecContext::ConvertToBoolean(OXTValueRef p_value, OXTBooleanRef &r_boolean)
{
    switch(OXTValueGetTypeCode(p_value))
    {
    case kOXTValueTypeCodeBoolean:
        r_boolean = OXTValueRetain((OXTBooleanRef)p_value);
        return true;
    case kOXTValueTypeCodeNull:
    case kOXTValueTypeCodeArray:
    case kOXTValueTypeCodeNumber:
    case kOXTValueTypeCodeList:
        break;
    case kOXTValueTypeCodeName:
        if (OXTStringIsEqualTo(OXTNameGetString((OXTNameRef)p_value), kOXTTrueString, kOXTStringOptionCompareCaseless))
        {
            r_boolean = OXTValueRetain(kOXTTrue);
            return true;
        }

        if (OXTStringIsEqualTo(OXTNameGetString((OXTNameRef)p_value), kOXTFalseString, kOXTStringOptionCompareCaseless))
        {
            r_boolean = OXTValueRetain(kOXTFalse);
            return true;
        }
        break;
    case kOXTValueTypeCodeString:
        if (OXTStringIsEqualTo((OXTStringRef)p_value, kOXTTrueString, kOXTStringOptionCompareCaseless))
        {
            r_boolean = OXTValueRetain(kOXTTrue);
            return true;
        }

        if (OXTStringIsEqualTo((OXTStringRef)p_value, kOXTFalseString, kOXTStringOptionCompareCaseless))
        {
            r_boolean = OXTValueRetain(kOXTFalse);
            return true;
        }
        break;
    case kOXTValueTypeCodeData:
        {
            OXTAutoStringRef t_string;
            if (OXTStringDecode((OXTDataRef)p_value, kOXTStringEncodingNative, false, &t_string))
                return ConvertToBoolean(*t_string, r_boolean);
            else
                break;
        }
    }

    return false;
}

bool OXTExecContext::ConvertToMutableString(OXTValueRef p_value, OXTStringRef& r_string)
{
    OXTAutoStringRef t_string;
    if (!ConvertToString(p_value, &t_string))
        return false;
    
    return OXTStringMutableCopy(*t_string, r_string);
}

bool OXTExecContext::ConvertToNumberOrArray(OXTExecValue& x_value)
{
    switch(x_value . type)
    {
    case kOXTExecValueTypeNone:
        // Returns 0 - since we are trying to get a number from something non-assigned
        OXTExecTypeRelease(x_value);
        x_value . double_value = 0.0;
        x_value . type = kOXTExecValueTypeDouble;
        return true;

    case kOXTExecValueTypeValueRef:
    case kOXTExecValueTypeBooleanRef:
    case kOXTExecValueTypeStringRef:
    case kOXTExecValueTypeNameRef:
    case kOXTExecValueTypeDataRef:
    case kOXTExecValueTypeNumberRef:
    {
        double t_real;
        if (!ConvertToReal(x_value . valueref_value, t_real))
        {
            OXTAutoArrayRef t_array;
            // SN-2014-12-03: [[ Bug 14147 ]] An array should not be returned if the
            //  value is neither empty or an array.
            if (!ConvertToArray(x_value . valueref_value, &t_array, true))
                return false;
            
            OXTValueRelease(x_value . valueref_value);
            OXTExecValueTraits<OXTArrayRef>::set(x_value, OXTValueRetain(*t_array));
            return true;
        }

        OXTValueRelease(x_value . valueref_value);
        OXTExecValueTraits<double>::set(x_value, t_real);
        return true;
    }

    case kOXTExecValueTypeUInt:
        OXTExecValueTraits<double>::set(x_value, (double)x_value . uint_value);
        return true;

    case kOXTExecValueTypeInt:
        OXTExecValueTraits<double>::set(x_value, (double)x_value . int_value);
        return true;

    case kOXTExecValueTypeFloat:
        OXTExecValueTraits<double>::set(x_value, (double)x_value . float_value);
        return true;

    case kOXTExecValueTypeArrayRef:
    case kOXTExecValueTypeDouble:
        return true;

    case kOXTExecValueTypeBool:
    case kOXTExecValueTypeChar:
    case kOXTExecValueTypePoint:
    case kOXTExecValueTypeColor:
    case kOXTExecValueTypeRectangle:
	default:
        return false;
    }
}

bool OXTExecContext::ConvertToData(OXTValueRef p_value, OXTDataRef& r_data)
{
    if (OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeData)
    {
        r_data = OXTValueRetain((OXTDataRef)p_value);
        return true;
    }
    
    OXTAutoStringRef t_string;
    if (!ConvertToString(p_value, &t_string))
        return false;
    
    // AL-2014-12-12: [[ Bug 14208 ]] Implement a specific function to aid conversion to data
    return OXTDataConvertStringToData(*t_string, r_data);
}

bool OXTExecContext::ConvertToName(OXTValueRef p_value, OXTNameRef& r_name)
{
    
    switch(OXTValueGetTypeCode(p_value))
    {
        case kOXTValueTypeCodeName:
        {
            r_name = OXTValueRetain((OXTNameRef)p_value);
            return true;
        }
            
        case kOXTValueTypeCodeString:
        {
            return OXTNameCreate((OXTStringRef)p_value,
                                r_name);
        }
            
        case kOXTValueTypeCodeNumber:
        {
            index_t t_index;
            if (OXTNumberStrictFetchAsIndex((OXTNumberRef)p_value,
                                           t_index))
            {
                return OXTNameCreateWithIndex(t_index,
                                             r_name);
            }
            else
                break;
        }
            
        default:
            break;
    }
    
    OXTAutoStringRef t_string;
    if (!ConvertToString(p_value, &t_string))
        return false;
    
    return OXTNameCreate(*t_string, r_name);
}

bool OXTExecContext::ConvertToChar(OXTValueRef p_value, char_t& r_char)
{
    OXTAutoStringRef t_string;
    if (!ConvertToString(p_value, &t_string) || OXTStringGetLength(*t_string) > 1)
        return false;
    
    r_char = OXTStringGetNativeCharAtIndex(*t_string, 0);
    return true;
}

bool OXTExecContext::ConvertToLegacyColor(OXTValueRef p_value, OXTColor& r_color)
{
    OXTAutoStringRef t_string;
	return ConvertToString(p_value, &t_string) && OXTColorParse(*t_string, r_color, nil);
}

bool OXTExecContext::ConvertToBool(OXTValueRef p_value, bool& r_bool)
{
    if ((OXTBooleanRef)p_value == kOXTTrue)
    {
        r_bool = true;
        return true;
    }

    OXTAutoBooleanRef t_boolean;
    if (ConvertToBoolean(p_value, &t_boolean))
    {
        r_bool = *t_boolean == kOXTTrue;
        return true;
    }

    return false;
}

bool OXTExecContext::ConvertToLegacyPoint(OXTValueRef p_value, OXTPoint& r_point)
{
    OXTAutoStringRef t_string;
	return ConvertToString(p_value, &t_string) && OXTU_stoi2x2(*t_string, r_point . x, r_point . y);
}

bool OXTExecContext::ConvertToLegacyRectangle(OXTValueRef p_value, OXTRectangle& r_rect)
{
    OXTAutoStringRef t_string;
	int16_t t_left, t_top, t_right, t_bottom;
	if (ConvertToString(p_value, &t_string) &&
		OXTU_stoi2x4(*t_string, t_left, t_top, t_right, t_bottom))
	{
		r_rect . x = t_left;
		r_rect . y = t_top;
        // AL-2014-05-13: [[ Bug 12288 ]] Ensure width and height don't underflow.
		r_rect . width = OXTU_max(1, t_right - t_left);
		r_rect . height = OXTU_max(1, t_bottom - t_top);
    
		return true;
	}
    
	return false;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTExecContext::FormatReal(real64_t p_real, OXTStringRef& r_value)
{
	// OXT-Beyond: HyperCard's INF and NAN (OXTExecFormatHyperTalkNumber)
	if (!OXTS_isfinite(p_real) && IsHyperTalkCompatible())
		return OXTExecFormatHyperTalkNumber(p_real, r_value);
	return OXTU_r8tos(p_real, GetNumberFormatWidth(), GetNumberFormatTrailing(), GetNumberFormatForce(), r_value);
}

bool OXTExecContext::FormatInteger(integer_t p_integer, OXTStringRef& r_value)
{
	return OXTStringFormat(r_value, "%d", p_integer);
}

bool OXTExecContext::FormatUnsignedInteger(uinteger_t p_integer, OXTStringRef& r_value)
{
	return OXTStringFormat(r_value, "%u", p_integer);
}

bool OXTExecContext::FormatLegacyColor(OXTColor p_color, OXTStringRef& r_value)
{
    return OXTU_format_color(p_color, r_value);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTExecContext::TryToConvertToUnsignedInteger(OXTValueRef p_value, bool& r_converted, uinteger_t &r_integer)
{
    r_converted = ConvertToUnsignedInteger(p_value, r_integer);
	return true;
}

bool OXTExecContext::TryToConvertToReal(OXTValueRef p_value, bool& r_converted, real64_t& r_real)
{
    r_converted = ConvertToReal(p_value, r_real);
	return true;
}

bool OXTExecContext::TryToConvertToLegacyColor(OXTValueRef p_value, bool& r_converted, OXTColor& r_color)
{
	OXTAutoStringRef t_string;
    if (ConvertToString(p_value, &t_string) &&
		OXTColorParse(*t_string, r_color, nil))
	{
		r_converted = true;
		return true;
	}
	else
		r_converted = false;
		
	return true;
}

bool OXTExecContext::TryToConvertToLegacyPoint(OXTValueRef p_value, bool& r_converted, OXTPoint& r_point)
{
	OXTAutoStringRef t_string;
    if (ConvertToString(p_value, &t_string) &&
		OXTU_stoi2x2(*t_string, r_point . x, r_point . y))
	{
		r_converted = true;
		return true;
	}
	else
		r_converted = false;
		
	return true;
}

bool OXTExecContext::TryToConvertToLegacyRectangle(OXTValueRef p_value, bool& r_converted, OXTRectangle& r_rect)
{
	OXTAutoStringRef t_string;
	int16_t t_left, t_top, t_right, t_bottom;
    if (ConvertToString(p_value, &t_string) &&
		OXTU_stoi2x4(*t_string, t_left, t_top, t_right, t_bottom))
	{
		r_rect . x = t_left;
		r_rect . y = t_top;
		r_rect . width = t_right - t_left;
		r_rect . height = t_bottom - t_top;
		
		r_converted = true;
		
		return true;
	}
	else
		r_converted = false;
		
	return true;
}

///////////////////////////////////////////////////////////////////////////////

bool OXTExecContext::CopyElementAsBoolean(OXTArrayRef p_array, OXTNameRef p_key, bool p_case_sensitive, OXTBooleanRef &r_boolean)
{
	OXTValueRef t_val = nil;
	if (!OXTArrayFetchValue(p_array, p_case_sensitive, p_key, t_val))
		return false;
	return (ConvertToBoolean(t_val, r_boolean));
}

bool OXTExecContext::CopyElementAsString(OXTArrayRef p_array, OXTNameRef p_key, bool p_case_sensitive, OXTStringRef &r_string)
{
	OXTValueRef t_val = nil;
	if (!OXTArrayFetchValue(p_array, p_case_sensitive, p_key, t_val))
		return false;
	return (ConvertToString(t_val, r_string));
}

bool OXTExecContext::CopyElementAsInteger(OXTArrayRef p_array, OXTNameRef p_key, bool p_case_sensitive, integer_t &r_integer)
{
	OXTValueRef t_val = nil;
	if (!OXTArrayFetchValue(p_array, p_case_sensitive, p_key, t_val))
		return false;
	return (ConvertToInteger(t_val, r_integer));
}

bool OXTExecContext::CopyElementAsUnsignedInteger(OXTArrayRef p_array, OXTNameRef p_key, bool p_case_sensitive, uinteger_t &r_integer)
{
	OXTValueRef t_val = nil;
	if (!OXTArrayFetchValue(p_array, p_case_sensitive, p_key, t_val))
		return false;
	return (ConvertToUnsignedInteger(t_val, r_integer));
}

bool OXTExecContext::CopyElementAsStringArray(OXTArrayRef p_array, OXTNameRef p_key, bool p_case_sensitive, OXTArrayRef &r_string_array)
{
	OXTAutoStringRef t_string;
	if (!CopyElementAsString(p_array, p_key, p_case_sensitive, &t_string))
		return false;
	
	OXTAutoArrayRef t_string_array;
	if (!OXTStringSplit(*t_string, OXTSTR("\n"), nil, kOXTStringOptionCompareExact, &t_string_array))
		return false;
		
	r_string_array = OXTValueRetain(*t_string_array);
	return true;
}

bool OXTExecContext::CopyElementAsFilepath(OXTArrayRef p_array, OXTNameRef p_key, bool p_case_sensitive, OXTStringRef &r_path)
{
	OXTAutoStringRef t_string, t_path;
	if (!CopyElementAsString(p_array, p_key, p_case_sensitive, &t_string))
		return false;
	
	if (!OXTS_resolvepath(*t_string, &t_path))
		return false;
	
	r_path = OXTValueRetain(*t_path);
	return true;
}

bool OXTExecContext::CopyElementAsFilepathArray(OXTArrayRef p_array, OXTNameRef p_key, bool p_case_sensitive, OXTArrayRef &r_path_array)
{
	OXTAutoArrayRef t_array;
	if (!CopyElementAsStringArray(p_array, p_key, p_case_sensitive, &t_array))
		return false;
	
	OXTAutoArrayRef t_path_array;
	if (!OXTArrayCreateMutable(&t_path_array))
		return false;
	
	for (uindex_t i = 0; i < OXTArrayGetCount(*t_array); i++)
	{
		OXTValueRef t_val;
        if (!OXTArrayFetchValueAtIndex(*t_array, i + 1, t_val))
			return false;
		
		OXTAutoStringRef t_path;
		if (!OXTS_resolvepath((OXTStringRef)t_val, &t_path))
			return false;
		
        if (!OXTArrayStoreValueAtIndex(*t_path_array, i + 1, *t_path))
			return false;
	}
	
	r_path_array = OXTValueRetain(*t_path_array);
	return true;
}


bool OXTExecContext::CopyElementAsEnum(OXTArrayRef p_array, OXTNameRef p_key, bool p_case_sensitive, OXTExecEnumTypeInfo *p_enum_type_info, intenum_t &r_intenum)
{
	OXTValueRef t_val = nil;
	if (!OXTArrayFetchValue(p_array, p_case_sensitive, p_key, t_val))
		return false;
		
	OXTExecValue t_value;
	t_value . valueref_value = OXTValueRetain(t_val);
	t_value . type = kOXTExecValueTypeValueRef;
	
	OXTExecParseEnum(*this, p_enum_type_info, t_value, r_intenum);
	return true;
}


////////////////////////////////////////////////////////////////////////////////

bool OXTExecContext::CopyOptElementAsBoolean(OXTArrayRef p_array, OXTNameRef p_name, bool p_case_sensitive, OXTBooleanRef &r_boolean)
{
	OXTValueRef t_val;
	if (!OXTArrayFetchValue(p_array, p_case_sensitive, p_name, t_val))
	{
		r_boolean = OXTValueRetain(kOXTFalse);
		return true;
	}
	
	return CopyElementAsBoolean(p_array, p_name, p_case_sensitive, r_boolean);
}

bool OXTExecContext::CopyOptElementAsString(OXTArrayRef p_array, OXTNameRef p_name, bool p_case_sensitive, OXTStringRef &r_string)
{
	OXTValueRef t_val;
	if (!OXTArrayFetchValue(p_array, p_case_sensitive, p_name, t_val))
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return true;
	}
	
	return CopyElementAsString(p_array, p_name, p_case_sensitive, r_string);
}

bool OXTExecContext::CopyOptElementAsFilepath(OXTArrayRef p_array, OXTNameRef p_name, bool p_case_sensitive, OXTStringRef &r_path)
{
	OXTValueRef t_val;
	if (!OXTArrayFetchValue(p_array, p_case_sensitive, p_name, t_val))
	{
		r_path = OXTValueRetain(kOXTEmptyString);
		return true;
	}
	
	return CopyElementAsFilepath(p_array, p_name, p_case_sensitive, r_path);
}

bool OXTExecContext::CopyOptElementAsFilepathArray(OXTArrayRef p_array, OXTNameRef p_name, bool p_case_sensitive, OXTArrayRef &r_path_array)
{
	OXTValueRef t_val;
	if (!OXTArrayFetchValue(p_array, p_case_sensitive, p_name, t_val))
	{
		r_path_array = OXTValueRetain(kOXTEmptyArray);
		return true;
	}
	
	return CopyElementAsFilepathArray(p_array, p_name, p_case_sensitive, r_path_array); 
}

bool OXTExecContext::CopyOptElementAsArray(OXTArrayRef p_array, OXTNameRef p_key, bool p_case_sensitive, OXTArrayRef &r_array)
{
	OXTValueRef t_val = nil;
	if (!OXTArrayFetchValue(p_array, p_case_sensitive, p_key, t_val))
    {
        r_array = OXTValueRetain(kOXTEmptyArray);
        return true;
    }
	return (ConvertToArray(t_val, r_array));
}

////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: What these functions evaluate is a part of something: the parameter of a function,
//   the index of an element, what is in parentheses. It can have such a part too, and so on: each
//   takes more of the stack, abs(abs(abs(... So each asks whether there is room for its own.

bool OXTExecContext::EvaluateExpression(OXTExpression *p_expr, Exec_errors p_error, OXTExecValue& r_result)
{
	OXTAssert(p_expr != nil);
	
	if (OXTExecIsTooDeep(*this))
		return false;
	
	p_expr -> eval_ctxt(*this, r_result);
	
	if (!HasError())
		return true;
	
	LegacyThrow(p_error);
	
	return false;
}

// Does what p_try does, and once more for as long as it fails and a debugger
// goes on from there step by step (OXTB_retry): it may have put right what was
// wrong. What fails in the end is thrown, with p_error.
template <typename T>
static bool TryUntilItWorks(OXTExecContext& ctxt, uint2 line, uint2 pos, Exec_errors p_error, T p_try)
{
    while (!p_try())
        if (!OXTB_retry(ctxt, line, pos, p_error))
        {
            ctxt . LegacyThrow(p_error);
            return false;
        }

    return true;
}

bool OXTExecContext::TryToEvaluateExpression(OXTExpression *p_expr, uint2 line, uint2 pos, Exec_errors p_error, OXTValueRef& r_result)
{
    OXTAssert(p_expr != nil);

    return TryUntilItWorks(*this, line, pos, p_error, [&]()
    {
        p_expr -> eval(*this, r_result);
        return !HasError();
    });
}

bool OXTExecContext::TryToEvaluateExpressionAsDouble(OXTExpression *p_expr, uint2 line, uint2 pos, Exec_errors p_error, double& r_result)
{
    OXTAssert(p_expr != nil);

    return TryUntilItWorks(*this, line, pos, p_error, [&]()
    {
        OXTExecValue t_value;
        p_expr -> eval_ctxt(*this, t_value);
        // SN-2014-12-22: [[ Bug 14277 ]] Check whether the evaluation went well before doing any conversion
        if (HasError())
            return false;

        if (t_value . type == kOXTExecValueTypeInt)
            r_result = t_value . int_value;
        else if (t_value . type == kOXTExecValueTypeUInt)
            r_result = t_value . uint_value;
        else if (t_value . type == kOXTExecValueTypeFloat)
            r_result = t_value . float_value;
        else if (t_value . type == kOXTExecValueTypeDouble)
            r_result = t_value . double_value;
        else
            OXTExecTypeConvertAndReleaseAlways(*this, t_value . type, &t_value, kOXTExecValueTypeDouble, &r_result);
        return !HasError();
    });
}

bool OXTExecContext::TryToEvaluateParameter(OXTParameter *p_param, uint2 line, uint2 pos, Exec_errors p_error, OXTExecValue& r_result)
{
    OXTAssert(p_param != nil);

    return TryUntilItWorks(*this, line, pos, p_error, [&]()
    {
        return p_param -> eval_ctxt(*this, r_result) && !HasError();
    });
}

bool OXTExecContext::TryToEvaluateExpressionAsNonStrictBool(OXTExpression * p_expr, uint2 line, uint2 pos, Exec_errors p_error, bool& r_value)
{
    OXTAssert(p_expr != nil);

    // As TryUntilItWorks does it, but written out. The condition of an if is on
    // the stack while the handlers run that it calls, and in 32-bit engines
    // Visual C++ makes such a lambda a function of its own.
    for (;;)
    {
        bool t_worked;
        OXT_PART_OF_CALLS
        t_worked = EvalExprAsNonStrictBool(p_expr, p_error, r_value);
        if (t_worked)
            return true;

        if (!OXTB_retry(*this, line, pos, p_error))
        {
            LegacyThrow(p_error);
            return false;
        }
    }
}

bool OXTExecContext::TryToSetVariable(OXTVarref *p_var, uint2 line, uint2 pos, Exec_errors p_error, OXTExecValue p_value)
{
    return TryUntilItWorks(*this, line, pos, p_error, [&]()
    {
        return p_var -> give_value(*this, p_value) && !HasError();
    });
}

//////////

template <typename T>
static bool EvalExprAs(OXTExecContext* self, OXTExpression *p_expr, Exec_errors p_error, T& r_value)
{
	OXTAssert(p_expr != nil);
	
	if (OXTExecIsTooDeep(*self))
		return false;
	
	p_expr -> eval(*self, r_value);
	
	if (!self->HasError())
		return true;
	
	self->LegacyThrow(p_error);
	
	return false;
}

template <typename T>
static bool EvalExprAsStrictNumber(OXTExecContext* self, OXTExpression *p_expr, Exec_errors p_error, OXTExecValueType p_type, T& r_value)
{
	OXTAssert(p_expr != nil);
	
	if (OXTExecIsTooDeep(*self))
		return false;
	
    OXTExecValue t_value;
	
	p_expr -> eval_ctxt(*self, t_value);
    
    if (t_value . type == kOXTExecValueTypeNone
        || (OXTExecTypeIsValueRef(t_value . type) && OXTValueIsEmpty(t_value . valueref_value)))
    {
        self -> LegacyThrow(p_error);
        return false;
    }
    
    if (!self -> HasError())
        OXTExecTypeConvertAndReleaseAlways(*self, t_value . type, &t_value, p_type, &r_value);
	
	if (!self -> HasError())
		return true;
	
	self -> LegacyThrow(p_error);
	
	return false;
}

bool OXTExecContext::EvalExprAsStrictUInt(OXTExpression *p_expr, Exec_errors p_error, uinteger_t& r_value) { return EvalExprAsStrictNumber(this, p_expr, p_error, kOXTExecValueTypeUInt, r_value); }

bool OXTExecContext::EvalExprAsStrictInt(OXTExpression *p_expr, Exec_errors p_error, integer_t& r_value) { return EvalExprAsStrictNumber(this, p_expr, p_error, kOXTExecValueTypeInt, r_value); }

template <typename T>
static bool EvalExprAsNumber(OXTExecContext* self, OXTExpression *p_expr, Exec_errors p_error, OXTExecValueType p_type, T& r_value)
{
	OXTAssert(p_expr != nil);
	
	if (OXTExecIsTooDeep(*self))
		return false;
	
    OXTExecValue t_value;
    
	p_expr -> eval_ctxt(*self, t_value);
    
    if (!self -> HasError())
        OXTExecTypeConvertAndReleaseAlways(*self, t_value . type, &t_value, p_type, &r_value);
	
	if (!self -> HasError())
		return true;
	
	self -> LegacyThrow(p_error);
	
	return false;
}

bool OXTExecContext::EvalExprAsValueRef(OXTExpression *p_expr, Exec_errors p_error, OXTValueRef& r_value)     { return EvalExprAs(this, p_expr, p_error, r_value); }
bool OXTExecContext::EvalExprAsBooleanRef(OXTExpression *p_expr, Exec_errors p_error, OXTBooleanRef& r_value) { return EvalExprAs(this, p_expr, p_error, r_value); }
bool OXTExecContext::EvalExprAsStringRef(OXTExpression *p_expr, Exec_errors p_error, OXTStringRef& r_value)   { return EvalExprAs(this, p_expr, p_error, r_value); }
bool OXTExecContext::EvalExprAsNameRef(OXTExpression *p_expr, Exec_errors p_error, OXTNameRef& r_value)       { return EvalExprAs(this, p_expr, p_error, r_value); }
bool OXTExecContext::EvalExprAsDataRef(OXTExpression *p_expr, Exec_errors p_error, OXTDataRef& r_value)       { return EvalExprAs(this, p_expr, p_error, r_value); }
bool OXTExecContext::EvalExprAsArrayRef(OXTExpression *p_expr, Exec_errors p_error, OXTArrayRef& r_value)     { return EvalExprAs(this, p_expr, p_error, r_value); }
bool OXTExecContext::EvalExprAsNumberRef(OXTExpression *p_expr, Exec_errors p_error, OXTNumberRef& r_value)   { return EvalExprAs(this, p_expr, p_error, r_value); }
bool OXTExecContext::EvalExprAsBool(OXTExpression *p_expr, Exec_errors p_error, bool& r_value)               { return EvalExprAs(this, p_expr, p_error, r_value); }
bool OXTExecContext::EvalExprAsChar(OXTExpression *p_expr, Exec_errors p_error, char_t& r_value)             { return EvalExprAs(this, p_expr, p_error, r_value); }
bool OXTExecContext::EvalExprAsPoint(OXTExpression *p_expr, Exec_errors p_error, OXTPoint& r_value)           { return EvalExprAs(this, p_expr, p_error, r_value); }
bool OXTExecContext::EvalExprAsColor(OXTExpression *p_expr, Exec_errors p_error, OXTColor& r_value)           { return EvalExprAs(this, p_expr, p_error, r_value); }
bool OXTExecContext::EvalExprAsRectangle(OXTExpression *p_expr, Exec_errors p_error, OXTRectangle& r_value)   { return EvalExprAs(this, p_expr, p_error, r_value); }


template <typename T>
static bool EvalOptionalExprAs(OXTExecContext* self, OXTExpression *p_expr, T p_default, Exec_errors p_error, T& r_value)
{
	if (p_expr == nil)
	{
		r_value = OXTExecValueTraits<T>::retain(p_default);
		return true;
	}

    return EvalExprAs(self, p_expr, p_error, r_value);
}

bool OXTExecContext::EvalOptionalExprAsValueRef(OXTExpression *p_expr, OXTValueRef p_default, Exec_errors p_error, OXTValueRef& r_value)       { return EvalOptionalExprAs(this, p_expr, p_default, p_error, r_value); }
bool OXTExecContext::EvalOptionalExprAsStringRef(OXTExpression *p_expr, OXTStringRef p_default, Exec_errors p_error, OXTStringRef& r_value)    { return EvalOptionalExprAs(this, p_expr, p_default, p_error, r_value); }
bool OXTExecContext::EvalOptionalExprAsNameRef(OXTExpression *p_expr, OXTNameRef p_default, Exec_errors p_error, OXTNameRef& r_value)          { return EvalOptionalExprAs(this, p_expr, p_default, p_error, r_value); }
bool OXTExecContext::EvalOptionalExprAsArrayRef(OXTExpression *p_expr, OXTArrayRef p_default, Exec_errors p_error, OXTArrayRef& r_value)       { return EvalOptionalExprAs(this, p_expr, p_default, p_error, r_value); }
bool OXTExecContext::EvalOptionalExprAsUInt(OXTExpression *p_expr, uinteger_t p_default, Exec_errors p_error, uinteger_t& r_value)           { return EvalOptionalExprAs(this, p_expr, p_default, p_error, r_value); }
bool OXTExecContext::EvalOptionalExprAsInt(OXTExpression *p_expr, integer_t p_default, Exec_errors p_error, integer_t& r_value)              { return EvalOptionalExprAs(this, p_expr, p_default, p_error, r_value); }
bool OXTExecContext::EvalOptionalExprAsDouble(OXTExpression *p_expr, double p_default, Exec_errors p_error, double& r_value)                 { return EvalOptionalExprAs(this, p_expr, p_default, p_error, r_value); }

template <typename T>
static bool EvalOptionalExprAsPtr(OXTExecContext* self, OXTExpression *p_expr, T* p_default, Exec_errors p_error, T*& r_value)
{
	if (p_expr == nil)
	{
		r_value = p_default;
		return true;
	}

	// Makes sure the return parameter isn't a nil pointer
    OXTAssert(r_value != nil);

    return EvalExprAs(self, p_expr, p_error, *r_value);
}

bool OXTExecContext::EvalOptionalExprAsPoint(OXTExpression *p_expr, OXTPoint *p_default, Exec_errors p_error, OXTPoint*& r_value)              { return EvalOptionalExprAsPtr(this, p_expr, p_default, p_error, r_value); }
bool OXTExecContext::EvalOptionalExprAsRectangle(OXTExpression *p_expr, OXTRectangle* p_default, Exec_errors p_error, OXTRectangle*& r_value)  { return EvalOptionalExprAsPtr(this, p_expr, p_default, p_error, r_value); }


template <typename T>
static bool EvalOptionalExprAsNullable(OXTExecContext* self, OXTExpression *p_expr, Exec_errors p_error, T& r_value)
{
    if (p_expr == nil)
    {
        r_value = nil;
        return true;
    }

    return EvalExprAs(self, p_expr, p_error, r_value);
}

bool OXTExecContext::EvalOptionalExprAsNullableStringRef(OXTExpression *p_expr, Exec_errors p_error, OXTStringRef &r_value) { return EvalOptionalExprAsNullable(this, p_expr, p_error, r_value); }
bool OXTExecContext::EvalOptionalExprAsNullableNameRef(OXTExpression *p_expr, Exec_errors p_error, OXTNameRef &r_value)     { return EvalOptionalExprAsNullable(this, p_expr, p_error, r_value); }
bool OXTExecContext::EvalOptionalExprAsNullableArrayRef(OXTExpression *p_expr, Exec_errors p_error, OXTArrayRef &r_value)   { return EvalOptionalExprAsNullable(this, p_expr, p_error, r_value); }


void OXTExecContext::TryToEvalExprAsArrayRef(OXTExpression *p_expr, Exec_errors p_error, OXTArrayRef& r_value)
{
	OXTAssert(p_expr != nil);
	
	p_expr -> eval(*this, r_value);
	
	if (!HasError())
		return;
	
	IgnoreLastError();
	r_value = OXTValueRetain(kOXTEmptyArray);
}

bool OXTExecContext::EvalExprAsUInt(OXTExpression *p_expr, Exec_errors p_error, uinteger_t& r_value) { return EvalExprAsNumber(this, p_expr, p_error, kOXTExecValueTypeUInt, r_value); }
bool OXTExecContext::EvalExprAsInt(OXTExpression *p_expr, Exec_errors p_error, integer_t& r_value) { return EvalExprAsNumber(this, p_expr, p_error, kOXTExecValueTypeInt, r_value); }
bool OXTExecContext::EvalExprAsDouble(OXTExpression *p_expr, Exec_errors p_error, double& r_value) { return EvalExprAsNumber(this, p_expr, p_error, kOXTExecValueTypeDouble, r_value); }

bool OXTExecContext::EvalExprAsNonStrictBool(OXTExpression *p_expr, Exec_errors p_error, bool& r_value)
{
    OXTAssert(p_expr != nil);

    if (OXTExecIsTooDeep(*this))
        return false;

    // OXT-Beyond: the compile step's fast paths (variable.h, OXTfastpaths).
    //   The code below asks for the expression as text, which is
    //   eval_ctxt and then OXTExecTypeConvertAndReleaseAlways (eval_typed),
    //   and compares the text with "true". This does the same two steps,
    //   but for a value that is true or false already: a comparison's, or
    //   a variable's that holds true or false. As text such a value is
    //   "true" or "false" exactly (OXTExecTypeConvertToValueRefAndReleaseAlways
    //   makes kOXTTrue or kOXTFalse of a bool, and ConvertToString makes
    //   kOXTTrueString or kOXTFalseString of those), so it is its own answer,
    //   and it is not made into text only to be compared.
    if (OXTfastpaths)
    {
        OXTExecValue t_exec_value;
        p_expr -> eval_ctxt(*this, t_exec_value);
        if (!HasError())
        {
            if (t_exec_value . type == kOXTExecValueTypeBool)
            {
                r_value = t_exec_value . bool_value;
                return true;
            }

            if (OXTExecTypeIsValueRef(t_exec_value . type) &&
                (t_exec_value . valueref_value == kOXTTrue ||
                 t_exec_value . valueref_value == kOXTFalse))
            {
                r_value = t_exec_value . valueref_value == kOXTTrue;
                OXTValueRelease(t_exec_value . valueref_value);
                return true;
            }

            OXTAutoStringRef t_string;
            OXTExecTypeConvertAndReleaseAlways(*this, t_exec_value . type, &t_exec_value, kOXTExecValueTypeStringRef, &(&t_string));
            if (!HasError())
            {
                r_value = OXTStringIsEqualTo(*t_string, kOXTTrueString, kOXTStringOptionCompareCaseless);
                return true;
            }
        }

        LegacyThrow(p_error);
        return false;
    }

	OXTAutoStringRef t_value;
    p_expr -> eval(*this, &t_value);

    if (!HasError())
	{
		r_value = OXTStringIsEqualTo(*t_value, kOXTTrueString, kOXTStringOptionCompareCaseless);
		return true;
	}
	
	LegacyThrow(p_error);

	return false;
}

// AL-2014-04-01: [[ Bug 12071 ]] Need to be able to fail to eval color without throwing an error.
void OXTExecContext::TryToEvalOptionalExprAsColor(OXTExpression *p_expr, OXTColor *p_default, Exec_errors p_error, OXTColor *&r_value)
{
	if (p_expr == nil)
	{
		r_value = p_default;
		return;
    }
    
    // Makes sure the return parameter isn't a nil pointer
    OXTAssert(r_value != nil);
    
    if (EvalExprAs(this, p_expr, p_error, *r_value))
        return;
    
    IgnoreLastError();
    r_value = nil;
}


bool OXTExecContext::EvalExprAsMutableStringRef(OXTExpression *p_expr, Exec_errors p_error, OXTStringRef& r_mutable_string)
{
    OXTAutoStringRef t_string;
    if (!EvalExprAs(this, p_expr, p_error, &t_string))
        return false;
    
    return OXTStringMutableCopy(*t_string, r_mutable_string);
}

////////////////////////////////////////////////////////////////////////////////

template<bool (&check)(uint2, uint2)>
static bool EnsureIsAllowed(OXTExecContext* self)
{
	if (check(0, 0))
		return true;
		
	self -> Throw();
	
	return false;
}

bool OXTExecContext::EnsurePrintingIsAllowed(void)      { return EnsureIsAllowed<OXTSecureModeCheckPrinter>(this); }
bool OXTExecContext::EnsureDiskAccessIsAllowed(void)    { return EnsureIsAllowed<OXTSecureModeCheckDisk>(this); }
bool OXTExecContext::EnsureProcessIsAllowed(void)       { return EnsureIsAllowed<OXTSecureModeCheckProcess>(this); }
bool OXTExecContext::EnsureNetworkAccessIsAllowed(void) { return EnsureIsAllowed<OXTSecureModeCheckNetwork>(this); }
bool OXTExecContext::EnsurePrivacyIsAllowed(void)       { return EnsureIsAllowed<OXTSecureModeCheckPrivacy>(this); }

////////////////////////////////////////////////////////////////////////////////

// MW-2013-11-08: [[ RefactorIt ]] Returns the it var for the current context.
// OXT-Beyond: nil if it is of no script (OXTMessageCaller)
OXTVarref* OXTExecContext::GetIt() const
{
    // If we have a handler, then get it from there.
    if (m_curhandler != nil)
        return m_curhandler -> getit();

    // If we are here it means we must be in global scope, executing in a
    // OXTServerScript object.
    if (m_hlist != nil)
        return OXTScriptObjectGetIt(m_object . object);
    return nil;
}

void OXTExecContext::SetItToValue(OXTValueRef p_value)
{
    OXTVarref *t_it = GetIt();
    if (t_it != nil)
        t_it -> set(*this, p_value);
}

void OXTExecContext::GiveValueToIt(/* take */ OXTExecValue& p_value)
{
    OXTVarref *t_it = GetIt();
    if (t_it != nil)
        t_it -> give_value(*this, p_value);
    else
        OXTExecTypeRelease(p_value);
}

void OXTExecContext::SetItToEmpty(void)
{
	SetItToValue(kOXTEmptyString);
}

////////////////////////////////////////////////////////////////////////////////

// MW-2011-06-22: [[ SERVER ]] Provides augmented functionality for finding
//   variables if there is no handler (i.e. global server scope).
Parse_stat OXTExecContext::FindVar(OXTNameRef p_name, OXTVarref **r_var)
{
    Parse_stat t_stat;
    t_stat = PS_ERROR;

    if (m_curhandler != NULL)
        t_stat = m_curhandler -> findvar(p_name, r_var);
    else if (m_hlist != NULL)
    {
        // MW-2011-08-23: [[ UQL ]] We are searching in global context, so do include UQLs.
        t_stat = m_hlist -> findvar(p_name, false, r_var);
    }

    return t_stat;
}

////////////////////////////////////////////////////////////////////////////////

void OXTExecContext::LegacyThrow(Exec_errors p_error, OXTValueRef p_hint)
{
	OXTeerror -> add(p_error, m_line, m_pos, p_hint);
	m_stat = ES_ERROR;
}

void OXTExecContext::LegacyThrow(Exec_errors p_error, uint32_t p_hint)
{
	OXTeerror -> add(p_error, m_line, m_pos, p_hint);
	m_stat = ES_ERROR;
}

Exec_stat OXTNoMemoryDoTell(OXTExecContext& ctxt, Exec_stat p_stat)
{
	OXTNoMemoryReason t_said = OXTNoMemoryReason::kNone;
	if (!OXTeerror -> isempty())
		t_said = OXTeerror -> saysnomemory() ? OXTNoMemoryReason::kNoMemory : OXTNoMemoryReason::kOther;
	if (!OXTNoMemoryIsToBeTold(p_stat, t_said))
		return p_stat;

	ctxt . LegacyThrow(EE_NO_MEMORY);
	return ES_ERROR;
}

bool OXTNoMemoryEnsureValueIsWhole(OXTExecContext& ctxt)
{
	if (!OXTNoMemoryIsWhy())
		return true;

	ctxt . Throw();
	return false;
}

bool OXTExecContext::EnsureObjectsAreThere(const std::vector<OXTObjectHandle>& p_objects, Exec_errors p_error)
{
	for (const OXTObjectHandle& t_object : p_objects)
		if (!EnsureObjectIsThere(t_object, p_error))
			return false;

	return true;
}

void OXTExecContext::UserThrow(OXTStringRef p_error)
{
	OXTeerror -> copystringref(p_error, True);
	// (Which no script sees: it is for who tells the user, uncaughterror.h)
	OXTeerror -> seterrorloc(m_line, m_pos);
	m_stat = ES_ERROR;
}

OXTObjectHandle OXTExecContext::GetHandleOfCaller(void) const
{
	const OXTExecContext *t_caller = OXTScriptCaller::Get();
	if (t_caller == nil)
		t_caller = this;
	return OXTScriptObjectGetHandle(t_caller->GetObject());
}

Exec_stat OXTExecContext::Catch(uint2 p_line, uint2 p_pos)
{
	return ES_ERROR;
}

// SN-2015-06-03: [[ Bug 11277 ]] Refactor OXTExecPoint update
void OXTExecContext::deletestatements(OXTStatement* p_statements)
{
    while (p_statements != NULL)
    {
        OXTStatement *tsptr = p_statements;
        p_statements = p_statements->getnext();
        delete tsptr;
    }
}

// OXT-Beyond: the expression of a "value", whole; false if it does not
// parse (and r_exp what was parsed of it, for the caller to delete)
static bool OXTExecContextParseWholeExpression(OXTScriptPoint &sp, OXTExpression *&r_exp)
{
    Symbol_type type;
    r_exp = NULL;
    return sp.parseexp(False, True, &r_exp) == PS_NORMAL && sp.next(type) == PS_EOF;
}

// An expression that parses without the syntax from HyperXTalk parses as
// it did; only one that does not is read again with it, and one that parses
// neither way is read as before once more, to fail as it did
// (OXTNewSyntaxRetry)
static bool OXTExecContextParseExpression(OXTScriptPoint &sp, OXTExpression *&r_exp)
{
    OXTNewSyntaxRetry t_retry(sp);
    bool t_parsed = OXTExecContextParseWholeExpression(sp, r_exp);
    if (!t_retry . Failed(t_parsed ? PS_NORMAL : PS_ERROR))
        return true;
    if (!t_retry . Again())
        return t_parsed;

    delete r_exp;
    if (!t_retry . Failed(OXTExecContextParseWholeExpression(sp, r_exp) ? PS_NORMAL : PS_ERROR))
        return true;

    delete r_exp;
    t_retry . Undo();
    return OXTExecContextParseWholeExpression(sp, r_exp);
}

// The same, for the functions that go on to evaluate the expression. It holds
// two script points while it parses (OXTNewSyntaxRetry), and what is evaluated
// may call a handler that evaluates another
static OXT_NOT_DURING_CALLS bool OXTExecContextReadExpression(OXTScriptPoint &sp, OXTExpression *&r_exp)
{
    return OXTExecContextParseExpression(sp, r_exp);
}

void OXTExecContext::eval(OXTExecContext &ctxt, OXTStringRef p_expression, OXTValueRef &r_value, bool p_text)
{
    uint32_t t_left_out = OXTNoMemoryGetCount();
    OXTScriptPoint sp(ctxt, p_expression);
    sp.setliteralarrays(!p_text);
    // SN-2015-06-03: [[ Bug 11277 ]] When we are out of handler, then it simply
    //  sets the ScriptPoint handler to NULL (same as post-constructor state).
    sp.sethandler(ctxt . GetHandler());
    OXTExpression *exp = NULL;

    if (OXTExecContextReadExpression(sp, exp) && OXTNoMemoryGetCount() == t_left_out)
        (void)ctxt . EvalExprAsValueRef(exp, EE_HANDLER_BADEXP, r_value);
    else
        ctxt . Throw();

    delete exp;
}

void OXTExecContext::eval_ctxt(OXTExecContext &ctxt, OXTStringRef p_expression, OXTExecValue& r_value, bool p_text)
{
    uint32_t t_left_out = OXTNoMemoryGetCount();
    OXTScriptPoint sp(ctxt, p_expression);
    sp.setliteralarrays(!p_text);
    // SN-2015-06-03: [[ Bug 11277 ]] When we are out of handler, then it simply
    //  sets the ScriptPoint handler to NULL (same as post-constructor state).
    sp.sethandler(ctxt . GetHandler());
    OXTExpression *exp = NULL;

    if (OXTExecContextReadExpression(sp, exp) && OXTNoMemoryGetCount() == t_left_out)
        (void)ctxt . EvaluateExpression(exp, EE_HANDLER_BADEXP, r_value);
    else
        ctxt . Throw();

    delete exp;
}

// OXT-Beyond: the statements of a "do" script, parsed as doscript runs
// them: ES_PASS when they all parse, ES_ERROR when one does not
static Exec_stat OXTExecContextParseDo(OXTScriptPoint &sp, OXTStringRef p_script, uinteger_t p_line, uinteger_t p_pos, OXTStatement *&statements, uint4 &count)
{
    OXTStatement *curstatement = NULL;
    OXTStatement *newstatement = NULL;
    Symbol_type type;
    const LT *te;
    Exec_stat stat = ES_NORMAL;
    statements = NULL;
    count = 0;
    while (stat == ES_NORMAL)
    {
        switch (sp.next(type))
        {
        case PS_NORMAL:
            if (type == ST_ID)
                if (sp.lookup(SP_COMMAND, te) != PS_NORMAL)
                    newstatement = new (nothrow) OXTComref(sp.gettoken_nameref());
                else
                {
                    if (te->type != TT_STATEMENT)
                    {
                        OXTeerror->add(EE_DO_NOTCOMMAND, p_line, p_pos, sp.gettoken_stringref());
                        stat = ES_ERROR;
                    }
                    else
                        newstatement = OXTN_new_statement(te->which);
                }
            else
            {
                OXTeerror->add(EE_DO_NOCOMMAND, p_line, p_pos, sp.gettoken_stringref());
                stat = ES_ERROR;
            }
            if (stat == ES_NORMAL)
            {
                if (curstatement == NULL)
                    statements = curstatement = newstatement;
                else
                {
                    curstatement->setnext(newstatement);
                    curstatement = newstatement;
                }
                if (curstatement->parse(sp) != PS_NORMAL)
                {
                    OXTeerror->add(EE_DO_BADCOMMAND, p_line, p_pos, p_script);
                    stat = ES_ERROR;
                }
                count += curstatement->linecount();
            }
            break;
        case PS_EOL:
            if (sp.skip_eol() != PS_NORMAL)
            {
                OXTeerror->add(EE_DO_BADLINE, p_line, p_pos, p_script);
                stat = ES_ERROR;
            }
            break;
        case PS_EOF:
            stat = ES_PASS;
            break;
        default:
            stat = ES_ERROR;
        }
    }
    return stat;
}

// The statements of a "do" script: one that parses without the syntax from
// HyperXTalk parses as it did; only one that does not is read again with it,
// and one that parses neither way is read as before once more, to fail as it
// did (OXTNewSyntaxRetry). For doscript, which goes on to run them
static OXT_NOT_DURING_CALLS Exec_stat OXTExecContextReadDo(OXTExecContext &ctxt, OXTScriptPoint &sp, OXTStringRef p_script, uinteger_t p_line, uinteger_t p_pos, OXTStatement *&r_statements, uint4 &r_count)
{
    OXTNewSyntaxRetry t_retry(sp);
    Exec_stat stat = OXTExecContextParseDo(sp, p_script, p_line, p_pos, r_statements, r_count);
    if (t_retry . Failed(stat == ES_ERROR ? PS_ERROR : PS_NORMAL) && t_retry . Again())
    {
        ctxt . deletestatements(r_statements);
        stat = OXTExecContextParseDo(sp, p_script, p_line, p_pos, r_statements, r_count);
        if (t_retry . Failed(stat == ES_ERROR ? PS_ERROR : PS_NORMAL))
        {
            ctxt . deletestatements(r_statements);
            t_retry . Undo();
            stat = OXTExecContextParseDo(sp, p_script, p_line, p_pos, r_statements, r_count);
        }
    }
    return stat;
}

void OXTExecContext::doscript(OXTExecContext &ctxt, OXTStringRef p_script, uinteger_t p_line, uinteger_t p_pos, bool p_text)
{
    uint32_t t_left_out = OXTNoMemoryGetCount();
    OXTScriptPoint sp(ctxt, p_script);
    sp.setliteralarrays(!p_text);
    OXTStatement *statements = NULL;
    Exec_stat stat;
    bool oldexplicit = OXTEngineScriptSettings() . explicit_variables;
    OXTEngineChangeExplicitVariables(false);
    uint4 count = 0;
    sp.setline(p_line - 1);

    stat = OXTExecContextReadDo(ctxt, sp, p_script, p_line, p_pos, statements, count);
    OXTEngineChangeExplicitVariables(oldexplicit);

    // (Nothing of it runs if there was no memory for a part of it)
    if (stat == ES_ERROR || OXTNoMemoryGetCount() != t_left_out)
    {
        deletestatements(statements);
        ctxt.Throw();
        return;
    }

    OXTExecContext ctxt2(ctxt);
    while (statements != NULL)
    {
        statements->exec_ctxt(ctxt2);
        stat = OXTNoMemoryAfterStatement(ctxt2, ctxt2 . GetExecStat());
        if (stat == ES_ERROR)
        {
            deletestatements(statements);
            OXTeerror->add(EE_DO_BADEXEC, p_line, p_pos, p_script);
            ctxt.Throw();
            return;
        }
        if (OXTExitToTop::IsAsked() || stat != ES_NORMAL)
        {
            deletestatements(statements);
            if (stat == ES_ERROR)
                ctxt.Throw();
            return;
        }
        else
        {
            OXTStatement *tsptr = statements;
            statements = statements->getnext();
            delete tsptr;
        }
    }
    if (OXTScriptsAreStoppedByUser())
    {
        OXTeerror->add(EE_DO_ABORT, p_line, p_pos);
        ctxt.Throw();
        return;
    }
    return;
}

////////////////////////////////////////////////////////////////////////////////

void OXTExecTypeConvertToValueRefAndReleaseAlways(OXTExecContext& ctxt, OXTExecValueType p_from_type, void *p_from_value, OXTValueRef& r_value)
{
	switch(p_from_type)
	{
		case kOXTExecValueTypeValueRef:
        case kOXTExecValueTypeArrayRef:
        case kOXTExecValueTypeDataRef:
        case kOXTExecValueTypeStringRef:
        case kOXTExecValueTypeNameRef:
        case kOXTExecValueTypeBooleanRef:
        case kOXTExecValueTypeNumberRef:
			r_value = *(OXTValueRef *)p_from_value;
			break;
			
        case kOXTExecValueTypeUInt:
			if (!OXTNumberCreateWithUnsignedInteger(*(uinteger_t *)p_from_value, (OXTNumberRef&)r_value))
				ctxt . Throw();
			break;
			
		case kOXTExecValueTypeInt:
			if (!OXTNumberCreateWithInteger(*(integer_t *)p_from_value, (OXTNumberRef&)r_value))
					ctxt . Throw();
			break;
            
        case kOXTExecValueTypeDouble:
			if (!OXTNumberCreateWithReal(*(double *)p_from_value, (OXTNumberRef&)r_value))
				ctxt . Throw();
			break;
            
        case kOXTExecValueTypeFloat:
			if (!OXTNumberCreateWithReal(*(float *)p_from_value, (OXTNumberRef&)r_value))
				ctxt . Throw();
			break;
            
        case kOXTExecValueTypeColor:
            if (!OXTU_format_color(*(OXTColor *)p_from_value, (OXTStringRef &)r_value))
                ctxt . Throw();
			break;
			
        case kOXTExecValueTypePoint:
            if(!OXTStringFormat((OXTStringRef&)r_value, "%d,%d", ((OXTPoint *)p_from_value) -> x, ((OXTPoint *)p_from_value) -> y))
                ctxt . Throw();
            break;
            
        case kOXTExecValueTypeRectangle:
            if(!OXTStringFormat((OXTStringRef&)r_value, "%d,%d,%d,%d", ((OXTRectangle*)p_from_value) -> x, ((OXTRectangle *)p_from_value) -> y, ((OXTRectangle*)p_from_value) -> x + ((OXTRectangle*)p_from_value) -> width, ((OXTRectangle *)p_from_value) -> y + ((OXTRectangle *)p_from_value) -> height))
                ctxt . Throw();
            break;
        
        case kOXTExecValueTypeBool:
            r_value = OXTValueRetain(*(bool *)p_from_value ? kOXTTrue : kOXTFalse);
            break;
            
        case kOXTExecValueTypeChar:
            if (!OXTStringCreateWithNativeChars((const char_t *)p_from_value, 1, (OXTStringRef&)r_value))
                ctxt . Throw();
            break;
        case kOXTExecValueTypeNone:
            r_value = OXTValueRetain(kOXTNull);
            break;
		default:
			ctxt . Unimplemented();
			break;
	}
}

void OXTExecTypeConvertFromValueRefAndReleaseAlways(OXTExecContext& ctxt, OXTValueRef p_from_value, OXTExecValueType p_to_type, void *p_to_value)
{
    bool t_success = true;

	switch(p_to_type)
	{
		case kOXTExecValueTypeValueRef:
			*(OXTValueRef *)p_to_value = p_from_value;
			return;
		case kOXTExecValueTypeArrayRef:
            t_success = ctxt . ConvertToArray(p_from_value, *(OXTArrayRef *)p_to_value);
			break;
		case kOXTExecValueTypeDataRef:
            t_success = ctxt . ConvertToData(p_from_value, *(OXTDataRef *)p_to_value);
			break;
		case kOXTExecValueTypeStringRef:
            t_success = ctxt . ConvertToString(p_from_value, *(OXTStringRef *)p_to_value);
			break;
		case kOXTExecValueTypeNameRef:
            t_success = ctxt . ConvertToName(p_from_value, *(OXTNameRef *)p_to_value);
			break;
		case kOXTExecValueTypeNumberRef:
            t_success = ctxt . ConvertToNumber(p_from_value, *(OXTNumberRef *)p_to_value);
			break;
		case kOXTExecValueTypeBooleanRef:
            t_success = ctxt . ConvertToBoolean(p_from_value, *(OXTBooleanRef *)p_to_value);
			break;
		case kOXTExecValueTypeUInt:
            t_success = ctxt . ConvertToUnsignedInteger(p_from_value, *(uinteger_t *)p_to_value);
			break;
		case kOXTExecValueTypeInt:
            t_success = ctxt . ConvertToInteger(p_from_value, *(integer_t *)p_to_value);
			break;
		case kOXTExecValueTypeBool:
            t_success = ctxt . ConvertToBool(p_from_value, *(bool *)p_to_value);
			break;
		case kOXTExecValueTypeDouble:
            t_success = ctxt . ConvertToReal(p_from_value, *(double *)p_to_value);
			break;
		case kOXTExecValueTypePoint:
            t_success = ctxt . ConvertToLegacyPoint(p_from_value, *(OXTPoint *)p_to_value);
			break;
		case kOXTExecValueTypeRectangle:
            t_success = ctxt . ConvertToLegacyRectangle(p_from_value, *(OXTRectangle *)p_to_value);
			break;
		case kOXTExecValueTypeChar:
            t_success = ctxt . ConvertToChar(p_from_value, *(char_t *)p_to_value);
			break;
        case kOXTExecValueTypeColor:
            t_success = ctxt . ConvertToLegacyColor(p_from_value, *(OXTColor *)p_to_value);
			break;
		default:
			ctxt . Unimplemented();
			break;
	}
	
	OXTValueRelease(p_from_value);
    if (!t_success)
        ctxt . Throw();
}

static void OXTExecTypeAssign(OXTExecContext& ctxt, OXTExecValueType p_from_type, void *p_from_value, void *p_to_value)
{
    switch (p_from_type)
    {
        case kOXTExecValueTypeNone:
            *(OXTNullRef *)p_to_value = kOXTNull;
            break;
        case kOXTExecValueTypeValueRef:
            *(OXTValueRef *)p_to_value = *(OXTValueRef *)p_from_value;
            break;
        case kOXTExecValueTypeBooleanRef:
            *(OXTBooleanRef *)p_to_value = *(OXTBooleanRef *)p_from_value;
            break;
        case kOXTExecValueTypeStringRef:
            *(OXTStringRef *)p_to_value = *(OXTStringRef *)p_from_value;
            break;
        case kOXTExecValueTypeNameRef:
            *(OXTNameRef *)p_to_value = *(OXTNameRef *)p_from_value;
            break;
        case kOXTExecValueTypeDataRef:
            *(OXTDataRef *)p_to_value = *(OXTDataRef *)p_from_value;
            break;
        case kOXTExecValueTypeArrayRef:
            *(OXTArrayRef *)p_to_value = *(OXTArrayRef *)p_from_value;
            break;
        case kOXTExecValueTypeNumberRef:
            *(OXTNumberRef *)p_to_value = *(OXTNumberRef *)p_from_value;
            break;
        case kOXTExecValueTypeUInt:
            *(uinteger_t *)p_to_value =  *(uinteger_t *)p_from_value;
            break;
        case kOXTExecValueTypeInt:
            *(integer_t *)p_to_value =  *(integer_t *)p_from_value;
            break;
        case kOXTExecValueTypeBool:
            *(bool *)p_to_value =  *(bool *)p_from_value;
            break;
        case kOXTExecValueTypeDouble:
            *(double *)p_to_value =  *(double *)p_from_value;
            break;
        case kOXTExecValueTypeFloat:
            *(float *)p_to_value =  *(float *)p_from_value;
            break;
        case kOXTExecValueTypeChar:
            *(char *)p_to_value =  *(char *)p_from_value;
            break;
        case kOXTExecValueTypePoint:
            *(OXTPoint *)p_to_value =  *(OXTPoint *)p_from_value;
            break;
        case kOXTExecValueTypeColor:
            *(OXTColor *)p_to_value =  *(OXTColor *)p_from_value;
            break;
        case kOXTExecValueTypeRectangle:
            *(OXTRectangle *)p_to_value =  *(OXTRectangle *)p_from_value;
            break;
    }
}

void OXTExecTypeConvertNumbers(OXTExecContext& ctxt, OXTExecValueType p_from_type, void *p_from_value, OXTExecValueType p_to_type, void *p_to_value)
{
    if (p_from_type == kOXTExecValueTypeDouble)
    {
        double t_from = *(double*)p_from_value;
        
        if (p_to_type == kOXTExecValueTypeInt)
            *(integer_t*)p_to_value = OXTRealToInteger<integer_t>(t_from < 0.0 ? t_from - 0.5 : t_from + 0.5);
        else if (p_to_type == kOXTExecValueTypeUInt)
            *(uinteger_t*)p_to_value = OXTRealToInteger<uinteger_t>(t_from < 0.0 ? 0 : t_from + 0.5);
        else if (p_to_type == kOXTExecValueTypeFloat)
            *(float*)p_to_value = (float)t_from;
        else
            ctxt . Throw();
    }
    else if (p_from_type == kOXTExecValueTypeUInt)
    {
        uinteger_t t_from = *(uinteger_t*)p_from_value;
        
        if (p_to_type == kOXTExecValueTypeDouble)
            *(double*)p_to_value = (double)t_from;
        else if (p_to_type == kOXTExecValueTypeInt)
            *(integer_t*)p_to_value = (integer_t)t_from;
        else if (p_to_type == kOXTExecValueTypeFloat)
            *(float*)p_to_value = (float)t_from;
        else
            ctxt . Throw();
    }
    else if (p_from_type == kOXTExecValueTypeInt)
    {
        integer_t t_from = *(integer_t*)p_from_value;
        
        if (p_to_type == kOXTExecValueTypeDouble)
            *(double*)p_to_value = (double)t_from;
        else if (p_to_type == kOXTExecValueTypeUInt)
            *(uinteger_t*)p_to_value = (uinteger_t)t_from;
        else if (p_to_type == kOXTExecValueTypeFloat)
            *(float*)p_to_value = (float)t_from;
        else
            ctxt . Throw();
    }
    else if (p_from_type == kOXTExecValueTypeFloat)
    {
        float t_from = *(float*)p_from_value;
        
        if (p_to_type == kOXTExecValueTypeDouble)
            *(double*)p_to_value = (double)t_from;
        else if (p_to_type == kOXTExecValueTypeInt)
            *(integer_t*)p_to_value = OXTRealToInteger<integer_t>(t_from < 0.0 ? t_from - 0.5 : t_from + 0.5);
        else if (p_to_type == kOXTExecValueTypeUInt)
            *(uinteger_t*)p_to_value = OXTRealToInteger<uinteger_t>(t_from < 0.0 ? 0 : t_from + 0.5);
        else
            ctxt . Throw();
    }
    else
        ctxt . Throw();
}

// The integer that a real number is nearest to, as OXTNumberFetchAsInteger and
// OXTNumberFetchAsUnsignedInteger have it
static inline integer_t OXTExecRoundReal(double p_number, integer_t)
{
    return OXTRealToInteger<integer_t>(p_number < 0.0 ? p_number - 0.5 : p_number + 0.5);
}

static inline uinteger_t OXTExecRoundReal(double p_number, uinteger_t)
{
    return p_number >= 0.0 ? OXTRealToInteger<uinteger_t>(p_number + 0.5) : 0;
}

// The same for a place in a text, which may be further away than an integer_t counts
static inline double OXTExecLimitPlace(double p_number)
{
    const double t_farthest = (double)kOXTChunkFarthestPlace;
    if (p_number != p_number)
        return 0.0;
    return p_number > t_farthest ? t_farthest : (p_number < -t_farthest ? -t_farthest : p_number);
}

static inline int64_t OXTExecRoundReal(double p_number, int64_t)
{
    p_number = OXTExecLimitPlace(p_number);
    return OXTRealToInteger<int64_t>(p_number < 0.0 ? p_number - 0.5 : p_number + 0.5);
}

template <typename Integer> static inline Integer OXTExecCutOffReal(double p_number)
{
    return OXTRealToInteger<Integer>(p_number);
}

template <> inline int64_t OXTExecCutOffReal<int64_t>(double p_number)
{
    return OXTRealToInteger<int64_t>(OXTExecLimitPlace(p_number));
}

// The number of a text, which it keeps, and whether it had it already. (One that was read with the
// convertOctals is kept here as well, as it always was: ConvertToReal does not. But "010" is another
// number without them, and every other handler got the 8 of this one)
static bool OXTExecFetchNumberOfText(OXTExecContext& ctxt, OXTStringRef p_text, double& r_number, bool& r_was_known)
{
    r_was_known = OXTStringGetNumericValue(p_text, r_number);
    if (r_was_known)
        return true;
    
    if (!ctxt . ConvertToReal((OXTValueRef)p_text, r_number))
        return false;
    
    double t_decimal;
    if (ctxt . GetConvertOctals() && OXTTypeConvertStringToReal(p_text, t_decimal) && t_decimal == r_number)
        (void)OXTStringSetNumericValue(p_text, r_number);
    return true;
}

// Makes an integer of a text. It is rounded if nobody had asked for the text's number before, and
// its fraction is cut off if somebody had. Scripts may go by either, so that stays as it is, and a
// text for which this makes a difference is marked (OXTStringSetIsRounded).
//
// OXT-Beyond: the integer was kept as the text's number. So "2.7" was 3 in all calculations after
// "char 2.7 of tText", and "-5" was 0 after "-5" bitAnd 255, also where another variable had got
// the same text from the script.
template <typename Integer>
static bool OXTExecConvertTextToInteger(OXTExecContext& ctxt, OXTStringRef p_text, Integer& r_integer)
{
    double t_number;
    bool t_was_known;
    if (!OXTExecFetchNumberOfText(ctxt, p_text, t_number, t_was_known))
        return false;
    
    if (t_was_known && !OXTStringIsRounded(p_text))
    {
        r_integer = OXTExecCutOffReal<Integer>(t_number);
        return true;
    }
    
    r_integer = OXTExecRoundReal(t_number, Integer());
    if (!t_was_known && (double)r_integer != t_number)
        (void)OXTStringSetIsRounded(p_text);
    return true;
}

void OXTExecTypeConvertStringToNumber(OXTExecContext &ctxt, OXTStringRef p_from, OXTExecValueType p_to_type, void* r_to_value)
{
    bool t_success;
    switch (p_to_type)
    {
        case kOXTExecValueTypeInt:
            t_success = OXTExecConvertTextToInteger(ctxt, p_from, *(integer_t*)r_to_value);
            break;
        case kOXTExecValueTypeUInt:
            t_success = OXTExecConvertTextToInteger(ctxt, p_from, *(uinteger_t*)r_to_value);
            break;
        case kOXTExecValueTypeDouble:
        case kOXTExecValueTypeFloat:
        {
            double t_number;
            bool t_was_known;
            t_success = OXTExecFetchNumberOfText(ctxt, p_from, t_number, t_was_known);
            if (!t_success)
                break;
            
            if (p_to_type == kOXTExecValueTypeDouble)
                *(double*)r_to_value = t_number;
            else
                *(float*)r_to_value = (float)t_number;
            break;
        }
        default:
            t_success = false;
            break;
    }

    if (!t_success)
        ctxt . Throw();
}

// Makes a place in a text of a value ("char tFrom to tTo of x"): the integer that EvalExprAsInt
// gives, and the right one also where that has no room for it
OXT_NOT_DURING_CALLS static int64_t OXTExecTypeConvertToPlaceAndReleaseAlways(OXTExecContext& ctxt, OXTExecValue& x_value)
{
    switch (x_value . type)
    {
        case kOXTExecValueTypeInt:
            return x_value . int_value;
        case kOXTExecValueTypeUInt:
            return x_value . uint_value;
        case kOXTExecValueTypeDouble:
            return OXTExecRoundReal(x_value . double_value, int64_t());
        case kOXTExecValueTypeFloat:
            return OXTExecRoundReal(x_value . float_value, int64_t());
        default:
            break;
    }
    
    OXTValueRef t_value;
    OXTExecTypeConvertToValueRefAndReleaseAlways(ctxt, x_value . type, &x_value, t_value);
    if (ctxt . HasError())
        return 0;
    
    int64_t t_place = 0;
    bool t_success;
    if (x_value . type == kOXTExecValueTypeStringRef)
        t_success = OXTExecConvertTextToInteger(ctxt, (OXTStringRef)t_value, t_place);
    else if (x_value . type == kOXTExecValueTypeNameRef)
        t_success = OXTExecConvertTextToInteger(ctxt, OXTNameGetString((OXTNameRef)t_value), t_place);
    else
    {
        double t_number;
        t_success = ctxt . ConvertToReal(t_value, t_number);
        if (t_success)
            t_place = OXTExecRoundReal(t_number, int64_t());
    }
    
    OXTValueRelease(t_value);
    if (!t_success)
        ctxt . Throw();
    return t_place;
}

int64_t OXTExecContext::EvalExprAsPlace(OXTExpression *p_expr, Exec_errors p_error)
{
    OXTAssert(p_expr != nil);
    
    OXTExecValue t_value;
    p_expr -> eval_ctxt(*this, t_value);
    if (!HasError())
    {
        int64_t t_place = OXTExecTypeConvertToPlaceAndReleaseAlways(*this, t_value);
        if (!HasError())
            return t_place;
    }
    
    LegacyThrow(p_error);
    return 0;
}

void OXTExecTypeConvertAndReleaseAlways(OXTExecContext& ctxt, OXTExecValueType p_from_type, void *p_from_value, OXTExecValueType p_to_type, void *p_to_value)
{
    if (p_from_type == p_to_type)
    {
        OXTExecTypeAssign(ctxt, p_from_type, p_from_value, p_to_value);
        return;
    }
    else if(OXTExecTypeIsNumber(p_to_type))
    {
        if (OXTExecTypeIsNumber(p_from_type))
        {
            OXTExecTypeConvertNumbers(ctxt, p_from_type, p_from_value, p_to_type, p_to_value);
            return;
        }
        else if (p_from_type == kOXTExecValueTypeStringRef)
        {
            OXTExecTypeConvertStringToNumber(ctxt, *(OXTStringRef*)p_from_value, p_to_type, p_to_value);
            OXTValueRelease(*(OXTStringRef*)p_from_value);
            return;
        }
        else if (p_from_type == kOXTExecValueTypeNameRef)
        {
            OXTExecTypeConvertStringToNumber(ctxt, OXTNameGetString(*(OXTNameRef*)p_from_value), p_to_type, p_to_value);
            OXTValueRelease(*(OXTNameRef*)p_from_value);
            return;
        }
    }

	OXTValueRef t_pivot;
	OXTExecTypeConvertToValueRefAndReleaseAlways(ctxt, p_from_type, p_from_value, t_pivot);
	if (ctxt . HasError())
		return;
	OXTExecTypeConvertFromValueRefAndReleaseAlways(ctxt, t_pivot, p_to_type, p_to_value);
}

void OXTExecTypeRelease(OXTExecValue &self)
{
    switch (self . type)
    {
    case kOXTExecValueTypeNone:
    case kOXTExecValueTypeValueRef:
    case kOXTExecValueTypeBooleanRef:
    case kOXTExecValueTypeStringRef:
    case kOXTExecValueTypeNameRef:
    case kOXTExecValueTypeDataRef:
    case kOXTExecValueTypeArrayRef:
    case kOXTExecValueTypeNumberRef:
        OXTValueRelease(self . valueref_value);
        break;
    case kOXTExecValueTypeUInt:
    case kOXTExecValueTypeInt:
    case kOXTExecValueTypeBool:
    case kOXTExecValueTypeDouble:
    case kOXTExecValueTypeFloat:
    case kOXTExecValueTypeChar:
    case kOXTExecValueTypePoint:
    case kOXTExecValueTypeColor:
    case kOXTExecValueTypeRectangle:
        break;
    }
    self . type = kOXTExecValueTypeNone;
    self . valueref_value = nil;
}

bool OXTExecTypeCopy(const OXTExecValue &self, OXTExecValue &r_dest)
{
    // Retain the value if one is stored
    if (OXTExecTypeIsValueRef(self . type)
            || (self . type == kOXTExecValueTypeNone && self . valueref_value != nil))
    {
        if (!OXTValueCopy(self . valueref_value, r_dest . valueref_value))
        {
            r_dest . type = kOXTExecValueTypeNone;
            r_dest . valueref_value = nil;
            return false;
        }
    }
    else
        r_dest = self;
    
    r_dest . type = self . type;
    return true;
}

// Set a valueref in the exec value, taking in account its type
void OXTExecTypeSetValueRef(OXTExecValue &self, OXTValueRef p_value)
{
    OXTExecValueType t_type;
    switch(OXTValueGetTypeCode(p_value))
    {
        case kOXTValueTypeCodeArray:
            t_type = kOXTExecValueTypeArrayRef;
            break;
        case kOXTValueTypeCodeData:
            t_type = kOXTExecValueTypeDataRef;
            break;
        case kOXTValueTypeCodeString:
            t_type = kOXTExecValueTypeStringRef;
            break;
        case kOXTValueTypeCodeBoolean:
            t_type = kOXTExecValueTypeBooleanRef;
            break;
        case kOXTValueTypeCodeNumber:
            t_type = kOXTExecValueTypeNumberRef;
            break;
        case kOXTValueTypeCodeName:
            t_type = kOXTExecValueTypeNameRef;
            break;
        case kOXTValueTypeCodeList:
        case kOXTValueTypeCodeSet:
            t_type = kOXTExecValueTypeValueRef;
            break;
        case kOXTValueTypeCodeNull:
            t_type = kOXTExecValueTypeNone;
            break;
        default:
            t_type = kOXTExecValueTypeValueRef;
            break;
            
    }
    self . type = t_type;
    self . valueref_value = p_value;
}

bool OXTExecTypeIsNumber(OXTExecValueType p_type)
{
    return p_type > kOXTExecValueTypeNumberRef && p_type < kOXTExecValueTypeChar && p_type != kOXTExecValueTypeBool;
}

bool OXTExecTypeFetchKnownNumber(const OXTExecValue& p_value, real64_t& r_number)
{
    switch(p_value . type)
    {
        case kOXTExecValueTypeDouble:
            r_number = p_value . double_value;
            return true;
            
        case kOXTExecValueTypeInt:
            r_number = p_value . int_value;
            return true;
            
        case kOXTExecValueTypeUInt:
            r_number = p_value . uint_value;
            return true;
            
        case kOXTExecValueTypeFloat:
            r_number = p_value . float_value;
            return true;
            
        default:
            break;
    }
    
    if (!OXTExecTypeIsValueRef(p_value . type) ||
        p_value . valueref_value == nil)
        return false;
    
    // The cases here are those for which OXTExecContext::ConvertToNumber
    // produces a number without having to parse anything.
    OXTStringRef t_string;
    switch(OXTValueGetTypeCode(p_value . valueref_value))
    {
        case kOXTValueTypeCodeNumber:
            r_number = OXTNumberFetchAsReal((OXTNumberRef)p_value . valueref_value);
            return true;
            
        case kOXTValueTypeCodeString:
            t_string = (OXTStringRef)p_value . valueref_value;
            break;
            
        case kOXTValueTypeCodeName:
            t_string = OXTNameGetString((OXTNameRef)p_value . valueref_value);
            break;
            
        default:
            return false;
    }
    
    return OXTStringGetLength(t_string) != 0 &&
            OXTStringGetNumericValue(t_string, r_number);
}


// OXT-Beyond: the value by reference, so that OXTExecStoreProperty, which calls
//   this, keeps no copy of it on the stack
void OXTExecParseSet(OXTExecContext& ctxt, OXTExecSetTypeInfo *p_info, OXTExecValue& x_value, intset_t& r_value)
{
    // AL-2014-04-02: [[ Bug 12097 ]] No need to use c-string array (and indeed delete an unallocated one)
    OXTAutoStringRef t_string;
    OXTExecTypeConvertAndReleaseAlways(ctxt, x_value . type, &x_value, kOXTExecValueTypeStringRef, &(&t_string));
    
    intset_t t_value = 0;
    OXTAutoArrayRef t_split_strings;
    
    if (ctxt . HasError())
        return;
    if (!OXTStringSplit(*t_string, OXTSTR(","), nil, kOXTStringOptionCompareExact, &t_split_strings))
    {
        ctxt . Throw();
        return;
    }
    
    for (uindex_t i = 0; i < OXTArrayGetCount(*t_split_strings); i++)
    {
        for (uindex_t j = 0; j < p_info -> count; j++)
        {
            OXTValueRef t_current_string;
            (void)OXTArrayFetchValueAtIndex(*t_split_strings, i + 1, t_current_string);
            if (OXTStringIsEqualToCString((OXTStringRef)t_current_string, p_info -> elements[j] . tag, kOXTCompareExact))
            {
                t_value |= 1 << p_info -> elements[j] . bit;
                break;
            }
        }
    }
    
    r_value = t_value;
}

void OXTExecParseEnum(OXTExecContext& ctxt, OXTExecEnumTypeInfo *p_info, OXTExecValue p_value, intenum_t& r_value)
{
    OXTAutoStringRef t_string;
    OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeStringRef, &(&t_string));
    if (!ctxt . HasError())
    {    
        for(uindex_t i = 0; i < p_info -> count; i++)
            if (!p_info -> elements[i] . read_only &&
                OXTStringIsEqualTo(*t_string, OXTSTR(p_info -> elements[i] . tag), kOXTStringOptionCompareCaseless))
            {
                r_value = p_info -> elements[i] . value;
                return;
            }
        
        ctxt . LegacyThrow(EE_PROPERTY_BADENUMVALUE);
    }
}

void OXTExecFormatSet(OXTExecContext& ctxt, OXTExecSetTypeInfo *p_info, intset_t t_value, OXTExecValue& r_value)
{
    OXTAutoListRef t_list;
    OXTMust(OXTListCreateMutable(',', &t_list));
    for(uindex_t i = 0; i < p_info -> count; i++)
        if (((1 << p_info -> elements[i] . bit) & t_value) != 0)
            OXTMust(OXTListAppendCString(*t_list, p_info -> elements[i] . tag));
    if (OXTListCopyAsString(*t_list, r_value . stringref_value))
        r_value . type = kOXTExecValueTypeStringRef;
    else
        ctxt . Throw();
}

void OXTExecFormatEnum(OXTExecContext& ctxt, OXTExecEnumTypeInfo *p_info, intenum_t p_value, OXTExecValue& r_value)
{
    for(uindex_t i = 0; i < p_info -> count; i++)
        if (p_info -> elements[i] . value == p_value)
        {
            OXTMust(OXTStringCreateWithCString(p_info -> elements[i] . tag, r_value . stringref_value));
            r_value . type = kOXTExecValueTypeStringRef;
            return;
        }

    // GETTING HERE MEANS A METHOD HAS RETURNED AN ILLEGAL VALUE
    OXTAssert(false);
    return;
}

////////////////////////////////////////////////////////////////////////////////

