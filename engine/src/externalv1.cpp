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

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"


#include "param.h"
#include "scriptpt.h"
#include "chunk.h"
#include "handler.h"
#include "license.h"
#include "util.h"
#include "oxterror.h"
#include "scriptcontexts.h"
#include "osspec.h"
#include "scriptflow.h"
#include "globals.h"
#include "messagepath.h"
#include "scriptresult.h"
#include "currentstacks.h"
#include "object.h"
#include "oxtcontrol.h"
#include "nomemory.h"
#include "notify.h"
#include "stack.h"
#include "card.h"
#include "eventqueue.h"

#include "external.h"
#include "externalv1.h"

////////////////////////////////////////////////////////////////////////////////

// This static variable is set to the currently executing external during
// any calls to its exported functions (startup, shutdown etc.). It is used by
// the license fail API to mark the external's was_licensed member as false.
static OXTExternalV1 *s_current_external = nil;

// MW-2014-01-22: [[ CompatV1 ]] This global holds the current handlers it-shim.
static OXTExternalVariable *s_external_v1_current_it = nil;
// MW-2014-01-22: [[ CompatV1 ]] This global holds the result-shim.
static OXTExternalVariable *s_external_v1_result = nil;
static OXTContainer *s_external_v1_result_container = nil;

////////////////////////////////////////////////////////////////////////////////

// What the script that has called the external has set: its numberFormat, its
// caseSensitive and so on. If nobody has called it, as in a callback that it runs later on
// the engine's thread, that is what every handler begins with. (The engine crashed there)
class OXTExternalCallerSettings
{
public:
	const OXTExecContext *operator -> (void) const
	{
		return OXTScriptCaller::Get() != nil ? OXTScriptCaller::Get() : &m_none;
	}

private:
	OXTExecContext m_none;
};

static bool number_to_string(double p_number, OXTExternalValueOptions p_options, OXTStringRef &r_buffer)
{
    bool t_success;
    t_success = false;
	switch(p_options & kOXTExternalValueOptionNumberFormatMask)
	{
		case kOXTExternalValueOptionDefaultNumberFormat:
		{
			OXTExternalCallerSettings t_caller;
			t_success = OXTU_r8tos(p_number, t_caller -> GetNumberFormatWidth(), t_caller -> GetNumberFormatTrailing(), t_caller -> GetNumberFormatForce(), r_buffer);
			break;
		}
		case kOXTExternalValueOptionDecimalNumberFormat:
			t_success = OXTStringFormat(r_buffer, "%f", p_number);
			break;
		case kOXTExternalValueOptionScientificNumberFormat:
			t_success = OXTStringFormat(r_buffer, "%e", p_number);
			break;
		case kOXTExternalValueOptionCompactNumberFormat:
			t_success = OXTStringFormat(r_buffer, "%0.16g", p_number);
			break;
	}
    
    return t_success;
}

static bool options_get_convert_octals(OXTExternalValueOptions p_options)
{
	switch(p_options & kOXTExternalValueOptionConvertOctalsMask)
	{
		case kOXTExternalValueOptionDefaultConvertOctals:
			return OXTExternalCallerSettings() -> GetConvertOctals();
		case kOXTExternalValueOptionConvertOctals:
			return true;
		case kOXTExternalValueOptionDoNotConvertOctals:
			return false;
		default:
			break;
	}
	return false;
}

static OXTExternalError string_to_boolean(OXTStringRef p_string, OXTExternalValueOptions p_options, void *r_value)
{
	if (OXTStringIsEqualTo(p_string, kOXTTrueString, kOXTStringOptionCompareCaseless))
		*(bool *)r_value = true;
	else if (OXTStringIsEqualTo(p_string, kOXTFalseString, kOXTStringOptionCompareCaseless))
		*(bool *)r_value = false;
	else
		return kOXTExternalErrorNotABoolean;
	
	return kOXTExternalErrorNone;
}

// Put one more digit at the end of a number. Says false when the number would
// not fit any more.
static bool append_digit(uint32_t& x_value, uint32_t p_base, uint32_t p_digit)
{
	if (x_value > (UINT32_MAX - p_digit) / p_base)
		return false;
	
	x_value = x_value * p_base + p_digit;
	return true;
}

static OXTExternalError string_to_integer(OXTStringRef p_string, OXTExternalValueOptions p_options, void *r_value)
{
	const char *s;
	uint32_t l;
    OXTAutoMallocPointer<char> t_chars;
    
	if (!OXTStringConvertToNative(p_string, (char_t*&)&t_chars, l))
		return kOXTExternalErrorOutOfMemory;
    s = (const char*)*t_chars;
    
	// Skip any whitespace before the number.
	OXTU_skip_spaces(s, l);
	if (l == 0)
		return kOXTExternalErrorNotANumber;
	
	// Check to see if we have a sign.
	bool t_negative;
	t_negative = false;
	if (*s == '-' || *s == '+')
	{
		t_negative = (*s == '-');
		s++;
		l--;
	}
	if (l == 0)
		return kOXTExternalErrorNotANumber;
	
	// Check to see what base we are using.
	uint32_t t_base;
	t_base = 10;
	if (*s == '0')
	{
		if (l >= 2 && (s[1] == 'X' || s[1] == 'x'))
		{
			t_base = 16;
			s += 2;
			l -= 2;
		}
		else if (options_get_convert_octals(p_options))
		{
			t_base = 8;
			s += 1;
			l -= 1;
		}
	}
	
	uint32_t t_value;
	t_value = 0;
	
	bool t_is_integer;
	t_is_integer = true;
	
	if (t_base == 10)
	{
		uint32_t sl;
		sl = l;
		while(l != 0 && isdigit(*s))
		{
			if (!append_digit(t_value, t_base, *s - '0'))
				return kOXTExternalErrorNumericOverflow;
			
			s += 1;
			l -= 1;
		}
		
		if (l != 0 && *s == '.')
		{
			if (sl <= 1)
				return kOXTExternalErrorNotANumber;
			
			do
			{
				s += 1;
				l -= 1;
				if (l != 0 && *s != '0')
					t_is_integer = false;
			}
			while(l != 0 && isdigit(*s));
		}
	}
	else if (t_base == 16)
	{
		while(l != 0 && isxdigit(*s))
		{
			uint32_t t_digit;
			if (isdigit(*s))
				t_digit = *s - '0';
			else
				t_digit = (*s & ~32) - 'A' + 10;
			
			if (!append_digit(t_value, t_base, t_digit))
				return kOXTExternalErrorNumericOverflow;
			
			s += 1;
			l -= 1;
		}
	}
	else
	{
		while(l != 0 && isdigit(*s) && *s < '8')
		{
			if (!append_digit(t_value, t_base, *s - '0'))
				return kOXTExternalErrorNumericOverflow;
			
			s += 1;
			l -= 1;
		}
	}
	
	OXTU_skip_spaces(s, l);
	if (l != 0)
		return kOXTExternalErrorNotANumber;
	
	if (!t_is_integer)
		return kOXTExternalErrorNotAnInteger;
	
	if ((p_options & 0xf) == kOXTExternalValueOptionAsInteger)
	{
		int32_t t_as_value;
		if (t_negative)
		{
			if (t_value > 0x80000000U)
				return kOXTExternalErrorNumericOverflow;
			// (The smallest has no positive one)
			t_as_value = (int32_t)(0 - t_value);
		}
		else
		{
			if (t_value > MAXINT4)
				return kOXTExternalErrorNumericOverflow;
			t_as_value = t_value;
		}
		*(int32_t *)r_value = t_as_value;
	}
	else
	{
		if (t_negative)
			return kOXTExternalErrorNumericOverflow;
		*(uint32_t *)r_value = t_value;
	}
	
	return kOXTExternalErrorNone;
}

static OXTExternalError string_to_real(OXTStringRef p_string, OXTExternalValueOptions p_options, void *r_value)
{
	const char *s;
    OXTAutoMallocPointer<char> t_chars;
	uint32_t l;
    uint32_t t_length;
    
	if (!OXTStringConvertToNative(p_string, (char_t*&)&t_chars, l))
		return kOXTExternalErrorOutOfMemory;
    t_length = l;
    s = (const char*)*t_chars;
	
	// Skip space before the number.
	OXTU_skip_spaces(s, l);
	if (l == 0)
		return kOXTExternalErrorNotANumber;
	
	// See if the number is negative.
	bool t_negative;
	t_negative = false;
	if (*s == '-' || *s == '+')
	{
		t_negative = (*s == '-');
		s++;
		l--;
	}
	if (l == 0)
		return kOXTExternalErrorNotANumber;
	
	// Now see if it has to be interpreted as an integer (0x or 0 prefix).
	if (*s == '0' &&
		((l >= 2 && ((s[1] == 'X') || (s[1] == 'x'))) ||
		options_get_convert_octals(p_options)))
	{
		OXTExternalError t_error;
        OXTAutoStringRef t_substring;
        if (!OXTStringCopySubstring(p_string, OXTRangeMake(t_length - l, l), &t_substring))
            return kOXTExternalErrorOutOfMemory;
		uint32_t t_value;
		t_error = string_to_integer(*t_substring, (p_options & ~0xf) | kOXTExternalValueOptionAsCardinal, &t_value);
		if (t_error != kOXTExternalErrorNone)
			return t_error;
		
		*(double *)r_value = !t_negative ? (double)t_value : -(double)t_value;
		return kOXTExternalErrorNone;
	}
	
	// Otherwise we convert as a double - note that we need a NUL terminated
	// string here so temporarily copy into a buffer...
	char t_tmp_s[R8L];
	uint32_t t_tmp_l;
	t_tmp_l = OXTU_min(R8L - 1U, l);
	memcpy(t_tmp_s, s, t_tmp_l);
	t_tmp_s[t_tmp_l] = '\0';
	
	double t_value;
	char *t_tmp_end;
	t_value = strtod(t_tmp_s, &t_tmp_end);
	
	s += t_tmp_end - t_tmp_s;
	l -= t_tmp_end - t_tmp_s;
	OXTU_skip_spaces(s, l);
	
	if (l != 0)
		return kOXTExternalErrorNotANumber;
	
	*(double *)r_value = !t_negative ? t_value : -t_value;
	
	return kOXTExternalErrorNone;
}

static OXTExternalError number_to_integer(double p_number, OXTExternalValueOptions p_options, void *r_value)
{
	bool t_negative;
	if (p_number >= 0.0)
		t_negative = false;
	else
	{
		t_negative = true;
		p_number = -p_number;
	}
	
	double t_integer, t_fraction;
	t_fraction = modf(p_number, &t_integer);
	
	uint32_t t_value;
	if (t_fraction < OXT_EPSILON)
		t_value = OXTRealToInteger<uint32_t>(t_integer);
	else if ((1.0 - t_fraction) < OXT_EPSILON)
		t_value = OXTRealToInteger<uint32_t>(t_integer) + 1;
	else
		return kOXTExternalErrorNotAnInteger;
	
	if ((p_options & 0xf) == kOXTExternalValueOptionAsInteger)
	{
		int32_t t_as_value;
		if (t_negative)
		{
			if (t_value > 0x80000000U)
				return kOXTExternalErrorNumericOverflow;
			// (The smallest has no positive one)
			t_as_value = (int32_t)(0 - t_value);
		}
		else
		{
			if (t_value > MAXINT4)
				return kOXTExternalErrorNumericOverflow;
			t_as_value = t_value;
		}
		*(int32_t *)r_value = t_as_value;
	}
	else
	{
		if (t_negative)
			return kOXTExternalErrorNumericOverflow;
		*(uint32_t *)r_value = t_value;
	}
	
	return kOXTExternalErrorNone;
}

static OXTExternalError number_to_real(double p_number, OXTExternalValueOptions p_options, void *r_value)
{
	*(double *)r_value = p_number;
	return kOXTExternalErrorNone;
}

////////////////////////////////////////////////////////////////////////////////

OXTExternalVariable::OXTExternalVariable(void)
{
	m_references = 1;
	m_elements = nil;
}

OXTExternalVariable::~OXTExternalVariable(void)
{
	LetElementsGo();
}

uint32_t OXTExternalVariable::GetReferenceCount(void)
{
	return m_references;
}

void OXTExternalVariable::Retain(void)
{
	m_references += 1;
}

void OXTExternalVariable::Release(void)
{
	// (An element can have one that it was looked up in, and so on. As that can go as deep as an
	// array does, they are released one after the other)
	OXTExternalVariable *t_variable;
	t_variable = this;
	while (t_variable != nil)
	{
		t_variable -> m_references -= 1;
		if (t_variable -> m_references > 0)
			return;
		
		OXTElementExternalVariable *t_element;
		t_element = t_variable -> AsElement();
		
		OXTExternalVariable *t_next;
		t_next = t_element != nil ? t_element -> Leave() : nil;
		
		delete t_variable;
		t_variable = t_next;
	}
}

OXTElementExternalVariable *OXTExternalVariable::AsElement(void)
{
	return nil;
}

void OXTExternalVariable::LetElementsGo(void)
{
	while (m_elements != nil)
		m_elements -> LetGo();
}

Value_format OXTExternalVariable::GetFormat(void)
{
	switch(OXTValueGetTypeCode(GetValueRef()))
	{
		case kOXTValueTypeCodeNull:
			return VF_STRING;
		case kOXTValueTypeCodeBoolean:
			return VF_STRING;
		case kOXTValueTypeCodeNumber:
			return VF_NUMBER;
		case kOXTValueTypeCodeName:
			return VF_STRING;
		case kOXTValueTypeCodeString:
			return VF_STRING;
		case kOXTValueTypeCodeData:
			return VF_STRING;
		case kOXTValueTypeCodeArray:
			return VF_ARRAY;
		default:
			assert(false);
	}
	
	return VF_UNDEFINED;
}

OXTExternalError OXTExternalVariable::Set(OXTExternalVariable *p_other)
{
	return SetValue(p_other -> GetValueRef());
}

OXTExternalError OXTExternalVariable::SetValue(OXTValueRef p_value)
{
	return SetValueRef(p_value) ? kOXTExternalErrorNone : kOXTExternalErrorOutOfMemory;
}

OXTExternalError OXTExternalVariable::SetBoolean(bool p_value)
{
	return SetValue(p_value ? kOXTTrue : kOXTFalse);
}

OXTExternalError OXTExternalVariable::SetInteger(int32_t p_value)
{
	OXTAutoNumberRef t_number;
	if (!OXTNumberCreateWithInteger(p_value, &t_number))
		return kOXTExternalErrorOutOfMemory;
	return SetValue(*t_number);
}

OXTExternalError OXTExternalVariable::SetCardinal(uint32_t p_value)
{
	OXTAutoNumberRef t_number;
	if (!OXTNumberCreateWithUnsignedInteger(p_value, &t_number))
		return kOXTExternalErrorOutOfMemory;
	return SetValue(*t_number);
}

OXTExternalError OXTExternalVariable::SetReal(double p_value)
{
	OXTAutoNumberRef t_number;
	if (!OXTNumberCreateWithReal(p_value, &t_number))
		return kOXTExternalErrorOutOfMemory;
	return SetValue(*t_number);
}

// SN-2014-07-01 [[ ExternalsApiV6 ]] Update to use a stringRef
OXTExternalError OXTExternalVariable::SetString(OXTStringRef p_value)
{
	return SetValue(p_value);
}

OXTExternalError OXTExternalVariable::SetCString(const char *p_value)
{
	OXTAutoStringRef t_string;
	if (!OXTStringCreateWithCString(p_value, &t_string))
		return kOXTExternalErrorOutOfMemory;
	return SetValue(*t_string);
}

OXTExternalError OXTExternalVariable::Append(OXTExternalValueOptions p_options, OXTExternalVariable *p_value)
{
	OXTExternalError t_error;
	OXTAutoStringRef t_string;
	t_error = p_value -> GetString(p_options, &t_string);
	if (t_error != kOXTExternalErrorNone)
		return t_error;
	return AppendString(p_options, *t_string);
}

OXTExternalError OXTExternalVariable::AppendBoolean(OXTExternalValueOptions p_options, bool p_value)
{
	return AppendString(p_options, p_value ? kOXTTrueString : kOXTFalseString);
}

OXTExternalError OXTExternalVariable::AppendInteger(OXTExternalValueOptions p_options, int32_t p_value)
{
    OXTAutoStringRef t_string;
    
    if (!OXTStringFormat(&t_string, "%d", p_value))
        return kOXTExternalErrorOutOfMemory;
    
	return AppendString(p_options, *t_string);
}

OXTExternalError OXTExternalVariable::AppendCardinal(OXTExternalValueOptions p_options, uint32_t p_value)
{
    OXTAutoStringRef t_string;
	if (!OXTStringFormat(&t_string, "%u", p_value))
        return kOXTExternalErrorOutOfMemory;
    
	return AppendString(p_options, *t_string);
}

OXTExternalError OXTExternalVariable::AppendReal(OXTExternalValueOptions p_options, real64_t p_value)
{
    OXTAutoStringRef t_string;
	if (!number_to_string(p_value, p_options, &t_string))
        return kOXTExternalErrorOutOfMemory;
    
	return AppendString(p_options, *t_string);
}

OXTExternalError OXTExternalVariable::AppendString(OXTExternalValueOptions p_options, OXTStringRef p_value)
{
	OXTExternalError t_error;
	OXTAutoStringRef t_current_value;
	t_error = GetString(p_options, &t_current_value);
	if (t_error != kOXTExternalErrorNone)
		return t_error;
	
	OXTAutoStringRef t_new_value;
    if (!OXTStringCreateWithStrings(&t_new_value, *t_current_value, p_value))
		return kOXTExternalErrorOutOfMemory;
	
	return SetValue(*t_new_value);
}

OXTExternalError OXTExternalVariable::AppendCString(OXTExternalValueOptions p_options, const char *p_value)
{
    OXTAutoStringRef t_string;
    if (!OXTStringCreateWithCString(p_value, &t_string))
        return kOXTExternalErrorOutOfMemory;
    
	return AppendString(p_options, *t_string);
}

OXTExternalError OXTExternalVariable::GetBoolean(OXTExternalValueOptions p_options, bool& r_value)
{
	OXTValueRef t_value;
	t_value = GetValueRef();
	if (OXTValueGetTypeCode(t_value) == kOXTValueTypeCodeBoolean)
		r_value = t_value == kOXTTrue;
	else
	{
		OXTExternalError t_error;
		OXTAutoStringRef t_string_value;
		t_error = GetString(p_options, &t_string_value);
		if (t_error != kOXTExternalErrorNone)
			return t_error;
		
		return string_to_boolean(*t_string_value, p_options, &r_value);
	}
	
	return kOXTExternalErrorNone;
}

OXTExternalError OXTExternalVariable::GetInteger(OXTExternalValueOptions p_options, int32_t& r_value)
{
	OXTValueRef t_value;
	t_value = GetValueRef();
	if (OXTValueGetTypeCode(t_value) == kOXTValueTypeCodeNumber)
		return number_to_integer(OXTNumberFetchAsReal((OXTNumberRef)t_value), p_options, &r_value);
	
	OXTExternalError t_error;
	OXTAutoStringRef t_string_value;
	t_error = GetString(p_options, &t_string_value);
	if (t_error != kOXTExternalErrorNone)
        return t_error;
	
	return string_to_integer(*t_string_value, p_options, &r_value);
}

OXTExternalError OXTExternalVariable::GetCardinal(OXTExternalValueOptions p_options, uint32_t& r_value)
{
	return GetInteger(p_options, (int32_t&)r_value);
}

OXTExternalError OXTExternalVariable::GetReal(OXTExternalValueOptions p_options, real64_t& r_value)
{
	OXTValueRef t_value;
	t_value = GetValueRef();
	if (OXTValueGetTypeCode(t_value) == kOXTValueTypeCodeNumber)
		return number_to_real(OXTNumberFetchAsReal((OXTNumberRef)t_value), p_options, &r_value);
	
	OXTExternalError t_error;
	OXTAutoStringRef t_string_value;
	t_error = GetString(p_options, &t_string_value);
	if (t_error != kOXTExternalErrorNone)
		return t_error;
	
	return string_to_real(*t_string_value, p_options, &r_value);
}

OXTExternalError OXTExternalVariable::GetString(OXTExternalValueOptions p_options, OXTStringRef& r_value)
{
    return ConvertToString(GetValueRef(), p_options, r_value);
}

OXTExternalError OXTExternalVariable::ConvertToString(OXTValueRef p_value, OXTExternalValueOptions p_options, OXTStringRef &r_string)
{
    OXTAutoStringRef t_string_value;
    
    // Avoid null pointer dereferences in externals
    if (OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeNull)
        p_value = kOXTEmptyString;
    
    switch(OXTValueGetTypeCode(p_value))
    {
        case kOXTValueTypeCodeBoolean:
            t_string_value = (p_value == kOXTTrue ? kOXTTrueString : kOXTFalseString);
            break;
        case kOXTValueTypeCodeNumber:
        {
            // Use the externalv1 method to convert.
            double t_number;
            t_number = OXTNumberFetchAsReal((OXTNumberRef)p_value);
            
            if (!number_to_string(t_number, p_options, &t_string_value))
                return kOXTExternalErrorOutOfMemory;
        }
            break;
        case kOXTValueTypeCodeName:
        {
            t_string_value = OXTNameGetString((OXTNameRef)p_value);
        }
            break;
        case kOXTValueTypeCodeString:
        {
            t_string_value = (OXTStringRef)p_value;
        }
            break;
        case kOXTValueTypeCodeData:
        {
            OXTDataRef t_dataref;
            t_dataref = (OXTDataRef)p_value;
            if (!OXTStringCreateWithBytes(OXTDataGetBytePtr(t_dataref), OXTDataGetLength(t_dataref), kOXTStringEncodingNative, false, &t_string_value))
                return kOXTExternalErrorOutOfMemory;
        }
            break;
        case kOXTValueTypeCodeArray:
            // An array is never a string (from the point of view of the externals API).
            return kOXTExternalErrorNotAString;
        default:
            assert(false);
    }
    
    r_string = OXTValueRetain(*t_string_value);
    
    return kOXTExternalErrorNone;
}
// SN-2014-07-16: [[ ExternalsApiV6 ]] Function to get the CData type - allowing nil bytes in the string
OXTExternalError OXTExternalVariable::GetCData(OXTExternalValueOptions p_options, void *r_value)
{
	OXTAutoStringRef t_string_value;
	OXTExternalError t_error;
    OXTString t_string;
    uindex_t t_length;
    
	t_error = GetString(p_options, &t_string_value);
	if (t_error != kOXTExternalErrorNone)
		return t_error;
    
    m_string_conversion . Reset();
    if (!OXTStringNormalizeAndConvertToNative(*t_string_value, (char_t*&)(&m_string_conversion), t_length))
        return kOXTExternalErrorOutOfMemory;
	
	t_string . set(*m_string_conversion, t_length);
    *(OXTString*)r_value = t_string;
	return kOXTExternalErrorNone;
}

OXTExternalError OXTExternalVariable::GetCString(OXTExternalValueOptions p_options, const char*& r_value)
{
	OXTAutoStringRef t_string_value;
	OXTExternalError t_error;
    uindex_t t_length;
    
	t_error = GetString(p_options, &t_string_value);
	if (t_error != kOXTExternalErrorNone)
		return t_error;
    
    m_string_conversion . Reset();
    if (!OXTStringNormalizeAndConvertToNative(*t_string_value, (char_t*&)(&m_string_conversion), t_length))
        return kOXTExternalErrorOutOfMemory;
	
	if (memchr(*m_string_conversion, '\0', t_length) != nil)
    {
        m_string_conversion . Reset();
		return kOXTExternalErrorNotACString;
    }
	
	r_value = *m_string_conversion;
	return kOXTExternalErrorNone;
}

//////////

OXTTransientExternalVariable::OXTTransientExternalVariable(OXTValueRef p_value)
    : m_value(p_value)
{
}

OXTTransientExternalVariable::~OXTTransientExternalVariable(void)
{
}

bool OXTTransientExternalVariable::IsTemporary(void)
{
	return false;
}

bool OXTTransientExternalVariable::IsTransient(void)
{
	return true;
}

OXTValueRef OXTTransientExternalVariable::GetValueRef(void)
{
	return *m_value;
}

bool OXTTransientExternalVariable::SetValueRef(OXTValueRef p_value)
{
	OXTAutoValueRef t_value;
	if (!OXTValueCopy(p_value, &t_value))
		return false;
	
	LetElementsGo();
	m_value . Reset(*t_value);
	return true;
}

bool OXTTransientExternalVariable::GetArrayToChange(OXTArrayRef& r_array)
{
	OXTArrayRef t_array;
	t_array = (OXTArrayRef)*m_value;
	if (!OXTArrayIsMutable(t_array))
	{
		OXTAutoArrayRef t_own_array;
		if (!OXTArrayMutableCopy(t_array, &t_own_array))
			return false;
		m_value . Reset(*t_own_array);
	}
	
	r_array = (OXTArrayRef)*m_value;
	return true;
}

//////////

OXTTemporaryExternalVariable::OXTTemporaryExternalVariable(OXTValueRef p_value)
	: OXTTransientExternalVariable(p_value)
{
}

bool OXTTemporaryExternalVariable::IsTemporary(void)
{
	return true;
}

//////////

// The array that a key of p_array has, to change it where it is, or nil if the key has none. An
// array that others can have too has one of its own put in its place. False is for want of memory
static bool OXTExternalArrayOfKeyToChange(OXTArrayRef p_array, bool p_case_sensitive, OXTNameRef p_key, OXTArrayRef& r_array)
{
	OXTValueRef t_value;
	if (!OXTArrayFetchValue(p_array, p_case_sensitive, p_key, t_value) || !OXTValueIsArray(t_value))
	{
		r_array = nil;
		return true;
	}
	
	if (!OXTArrayIsMutable((OXTArrayRef)t_value))
	{
		OXTAutoArrayRef t_own_array;
		if (!OXTArrayMutableCopy((OXTArrayRef)t_value, &t_own_array) ||
			!OXTArrayStoreValue(p_array, p_case_sensitive, p_key, *t_own_array))
			return false;
		t_value = *t_own_array;
	}
	
	// (The array that it is in keeps it)
	r_array = (OXTArrayRef)t_value;
	return true;
}

OXTElementExternalVariable::OXTElementExternalVariable(OXTExternalVariable *p_variable, bool p_case_sensitive, OXTNameRef p_key, OXTValueRef p_value)
	: OXTTemporaryExternalVariable(p_value), m_variable(p_variable), m_case_sensitive(p_case_sensitive)
{
	m_key . Reset(p_key);
	
	m_next = p_variable -> m_elements;
	if (m_next != nil)
		m_next -> m_link = &m_next;
	m_link = &p_variable -> m_elements;
	p_variable -> m_elements = this;
	
	if (p_variable -> AsElement() != nil)
		p_variable -> Retain();
}

OXTElementExternalVariable::~OXTElementExternalVariable(void)
{
	// (Who releases the last reference has taken it from there)
	OXTAssert(m_variable == nil);
}

OXTElementExternalVariable *OXTElementExternalVariable::AsElement(void)
{
	return this;
}

OXTExternalVariable *OXTElementExternalVariable::Leave(void)
{
	if (m_variable == nil)
		return nil;
	
	*m_link = m_next;
	if (m_next != nil)
		m_next -> m_link = m_link;
	
	OXTExternalVariable *t_held_variable;
	t_held_variable = m_variable -> AsElement();
	m_variable = nil;
	return t_held_variable;
}

void OXTElementExternalVariable::LetGo(void)
{
	// (An array can be one that the variable goes on changing)
	OXTAutoValueRef t_value;
	if (!OXTValueCopy(*m_value, &t_value))
	{
		OXTNoMemoryTellScript();
		t_value = kOXTEmptyString;
	}
	m_value . Reset(*t_value);
	
	OXTExternalVariable *t_variable;
	t_variable = Leave();
	if (t_variable != nil)
		t_variable -> Release();
}

bool OXTElementExternalVariable::SetValueRef(OXTValueRef p_value)
{
	OXTAutoValueRef t_value;
	if (!OXTValueCopy(p_value, &t_value))
		return false;
	
	if (m_variable != nil)
	{
		OXTArrayRef t_array;
		t_array = nil;
		if (OXTValueIsArray(m_variable -> GetValueRef()) && !m_variable -> GetArrayToChange(t_array))
			return false;
		
		OXTValueRef t_old_value;
		if (t_array == nil || !OXTArrayFetchValue(t_array, m_case_sensitive, *m_key, t_old_value))
			LetGo();
		else if (!OXTArrayStoreValue(t_array, m_case_sensitive, *m_key, *t_value))
			return false;
	}
	
	LetElementsGo();
	m_value . Reset(*t_value);
	return true;
}

bool OXTElementExternalVariable::GetArrayToChange(OXTArrayRef& r_array)
{
	// The way up to the variable that is no element of another...
	OXTAutoArray<OXTElementExternalVariable *> t_way;
	OXTExternalVariable *t_variable;
	t_variable = this;
	for (;;)
	{
		OXTElementExternalVariable *t_element;
		t_element = t_variable -> AsElement();
		if (t_element == nil || t_element -> m_variable == nil)
			break;
		if (!t_way . Push(t_element))
			return false;
		t_variable = t_element -> m_variable;
	}
	
	if (t_way . Size() == 0)
		return OXTTemporaryExternalVariable::GetArrayToChange(r_array);
	
	OXTArrayRef t_array;
	t_array = nil;
	if (OXTValueIsArray(t_variable -> GetValueRef()) && !t_variable -> GetArrayToChange(t_array))
		return false;
	
	// ... and from its array down again. The arrays on the way can be other ones than those that
	// were looked up: a script can have changed them, or have them in another variable too
	for (uindex_t i = t_way . Size(); i > 0; i--)
	{
		OXTElementExternalVariable *t_element;
		t_element = t_way[i - 1];
		
		OXTArrayRef t_next_array;
		t_next_array = nil;
		if (t_array != nil &&
			!OXTExternalArrayOfKeyToChange(t_array, t_element -> m_case_sensitive, *t_element -> m_key, t_next_array))
			return false;
		
		if (t_next_array != nil)
			t_element -> m_value . Reset(t_next_array);
		else
		{
			t_element -> LetGo();
			if (!OXTValueIsArray(*t_element -> m_value) ||
				!t_element -> OXTTemporaryExternalVariable::GetArrayToChange(t_next_array))
				return false;
		}
		
		t_array = t_next_array;
	}
	
	r_array = t_array;
	return true;
}

//////////

OXTReferenceExternalVariable::OXTReferenceExternalVariable(OXTContainer& p_container)
    : m_container(p_container)
{
}

OXTReferenceExternalVariable::~OXTReferenceExternalVariable(void)
{
}

bool OXTReferenceExternalVariable::IsTemporary(void)
{
	return false;
}

bool OXTReferenceExternalVariable::IsTransient(void)
{
	return false;
}

OXTValueRef OXTReferenceExternalVariable::GetValueRef(void)
{
	return m_container.get_valueref();
}

bool OXTReferenceExternalVariable::SetValueRef(OXTValueRef p_value)
{
	// (It can be the value of an element, which lets go of it)
	OXTAutoValueRef t_value;
	if (!OXTValueCopy(p_value, &t_value))
		return false;
	
	LetElementsGo();
	return m_container.set_valueref(*t_value);
}

bool OXTReferenceExternalVariable::GetArrayToChange(OXTArrayRef& r_array)
{
	OXTVariable *t_variable;
	t_variable = m_container.getvar();
	if (!t_variable -> converttomutablearray())
		return false;
	
	OXTArrayRef t_array;
	t_array = (OXTArrayRef)t_variable -> getvalueref();
	for (OXTNameRef t_key : m_container.getpath())
		if (!OXTExternalArrayOfKeyToChange(t_array, false, t_key, t_array))
			return false;
	
	r_array = t_array;
	return true;
}

////////////////////////////////////////////////////////////////////////////////

OXTExternalV1::OXTExternalV1(void)
	: m_info(nil),
	  m_licensed(false),
	  m_was_licensed(false)
{
}

OXTExternalV1::~OXTExternalV1(void)
{
}

bool OXTExternalV1::Prepare(void)
{
	// Fetch the description callback - this symbol has to exist since a V1
	// external is only created if it does!
	OXTExternalDescribeProc t_describe;
	t_describe = (OXTExternalDescribeProc)OXTU_library_lookup(*m_module,
                                                            OXTSTR("MCExternalDescribe"));
	
	// Update the current external var.
	s_current_external = this;
	
	// Query the info record - if this returns nil something odd is going on!
	m_info = t_describe();
	
	// Unset the current external var.
	s_current_external = nil;
    
	if (m_info == nil)
		return false;

    return true;
}

bool OXTExternalV1::Initialize(void)
{
	// Fetch the initialize entry point.
	OXTExternalInitializeProc t_initialize;
	t_initialize = (OXTExternalInitializeProc)OXTU_library_lookup(*m_module,
                                                                OXTSTR("MCExternalInitialize"));
	if (t_initialize == nil)
		return true;
	
	// Make sure the 'was_licensed' instance var is true. A call to LicenseFail
	// during startup will set it to false.
	m_was_licensed = true;
	
	// Update the current external var.
	s_current_external = this;
	
	// See if initialization succeeds.
	bool t_success;
	t_success = t_initialize(&g_external_interface);
	
	// Unset the current external var.
	s_current_external = nil;
	
	if (!t_success)
		return false;

    // If license fail was invoked during startup, we mark the whole external
    // as unlicensed which means all calls to it will throw an error.
    m_licensed = m_was_licensed;
    
	return true;
}

void OXTExternalV1::Finalize(void)
{
	// Fetch the finalize entry point.
	OXTExternalFinalizeProc t_finalize;
	t_finalize = (OXTExternalFinalizeProc)OXTU_library_lookup(*m_module,
                                                            OXTSTR("MCExternalFinalize"));
	if (t_finalize == nil)
		return;
	
	// Update the current external var.
	s_current_external = this;
	
	t_finalize();
	
	// Unset the current external var.
	s_current_external = nil;
}

const char *OXTExternalV1::GetName(void) const
{
	return m_info -> name;
}

Handler_type OXTExternalV1::GetHandlerType(uint32_t p_index) const
{
	if (m_info -> handlers[p_index] . type == kOXTExternalHandlerTypeCommand)
		return HT_MESSAGE;
	return HT_FUNCTION;
		}

bool OXTExternalV1::ListHandlers(OXTExternalListHandlersCallback p_callback, void *p_state)
{
	for(uint32_t i = 0; m_info -> handlers[i] . type != kOXTExternalHandlerTypeNone; i++)
		if (!p_callback(p_state, m_info -> handlers[i] . type == kOXTExternalHandlerTypeCommand ? HT_MESSAGE : HT_FUNCTION, m_info -> handlers[i] . name, i))
			return false;

	return true;
}

static void OXTExternalVariableDelete(OXTExternalVariable *p_variable)
{
	delete p_variable;
}

// What a script gets for a call to an external that it has no licence for
static Exec_stat OXTExternalThrowUnlicensed(const char *p_name)
{
	OXTAutoStringRef t_name;
	if (OXTStringCreateWithCString(p_name, &t_name))
		OXTeerror -> add(EE_EXTERNAL_UNLICENSED, 0, 0, *t_name);
	return ES_ERROR;
}

Exec_stat OXTExternalV1::Handle(OXTObject *p_context, Handler_type p_type, uint32_t p_index, OXTParameter *p_parameters)
{
	// OXT-Beyond: also for a message that no script has sent, for which the
	// engine crashed
	OXTMessageCaller t_caller(OXTMessagePathGetTarget() ? static_cast<OXTObject *>(OXTMessagePathGetTarget()) : p_context);
	
	OXTExternalHandlerType t_type;
	if (p_type == HT_FUNCTION)
		t_type = kOXTExternalHandlerTypeFunction;
		else
		t_type = kOXTExternalHandlerTypeCommand;

	OXTExternalHandler *t_handler;
	t_handler = &m_info -> handlers[p_index];
	if (t_handler -> type != t_type)
		return ES_NOT_HANDLED;
	
	// If the external is not licensed (as a whole) then we throw the unlicensed error.
	if (!m_licensed)
		return OXTExternalThrowUnlicensed(m_info -> name);
	
	Exec_stat t_stat;
	t_stat = ES_NORMAL;

	// Count the number of parameters.
	uint32_t t_parameter_count;
	t_parameter_count = 0;
	for(OXTParameter *t_param = p_parameters; t_param != nil; t_param = t_param -> getnext())
		t_parameter_count += 1;
		
	// Allocate an array of values.
	OXTAutoCustomPointerArray<OXTExternalVariable *, OXTExternalVariableDelete> t_parameter_vars;
	if (t_parameter_count != 0 && !t_parameter_vars . New(t_parameter_count))
		return ES_ERROR;
	
	// Now iterate through the parameters, fetching the parameter values as we go.
	for(uint32_t i = 0; p_parameters != nil && t_stat == ES_NORMAL; i++, p_parameters = p_parameters -> getnext())
    {
        OXTContainer *t_container
                = p_parameters -> eval_argument_container();
        if (t_container != nil)
        {
            t_parameter_vars[i] = new (nothrow) OXTReferenceExternalVariable(*t_container);
        }
        else
        {
            // (It can be an array that another external goes on changing)
            OXTAutoValueRef t_value;
            if (!OXTValueCopy(p_parameters->getvalueref_argument(), &t_value))
                return ES_ERROR;
            t_parameter_vars[i] = new (nothrow) OXTTransientExternalVariable(*t_value);
        }
        if (t_parameter_vars[i] == nil)
            return ES_ERROR;
	}

	// We have our list of parameters (hopefully), so now call - passing a temporary
	// result.
	if (t_stat == ES_NORMAL)
	{
		// MW-2014-01-22: [[ CompatV1 ]] Initialize a temporary var to empty.
		OXTTransientExternalVariable t_result(kOXTEmptyString);
		
		// MW-2014-01-22: [[ CompatV1 ]] Make a reference var to hold it (should it be needed).
		//   We then store the previous global value of the it extvar, and set this one.
		//   As external calls are recursive, this should be fine :)
		//   (Where no script is, there is no "it" either, and the external has one of its own)
        OXTTransientExternalVariable t_own_it(kOXTEmptyString);
        OXTContainer t_it_container;
		OXTReferenceExternalVariable t_it(t_it_container);
        OXTVarref *t_it_ref = t_caller . GetContext() . GetIt();
        if (t_it_ref != nil)
            t_it_ref -> evalcontainer(t_caller . GetContext(), t_it_container);
        
		OXTExternalVariable *t_old_it;
		t_old_it = s_external_v1_current_it;
		s_external_v1_current_it = t_it_ref != nil ? static_cast<OXTExternalVariable *>(&t_it) : &t_own_it;
		
		// CW-2016-06-21: [[ Bug 17891 ]] Make sure the 'was_licensed' instance var is true,
		//   to avoid detecting a previous license check failure.
		m_was_licensed = true;
		
		// Update the current external var.
		s_current_external = this;
		
		// Invoke the external handler. If 'false' is returned, treat the result as a
		// string value containing an error hint.
		bool t_success;
		t_success = (t_handler -> handler)(t_parameter_vars . Ptr(), t_parameter_count, &t_result);
		
		// Unset the current external var.
		s_current_external = nil;
		
		// If a license check failed during the call, then we always throw an error.
		if (!m_was_licensed)
			t_stat = OXTExternalThrowUnlicensed(m_info -> name);
		else if (t_success)
		{
			OXTScriptResultSetValue(t_result . GetValueRef());
		}
		else
		{
			OXTeerror -> add(EE_EXTERNAL_EXCEPTION, 0, 0, t_result . GetValueRef());
			t_stat = ES_ERROR;
		}
		
		// Restore the old it.
		s_external_v1_current_it = t_old_it;
	}

	return t_stat;
}

void OXTExternalV1::SetWasLicensed(bool p_value)
{
	m_was_licensed = p_value;
}

////////////////////////////////////////////////////////////////////////////////

OXTExternal *OXTExternalCreateV1(void)
{
	return new OXTExternalV1;
}

////////////////////////////////////////////////////////////////////////////////

// SN-2015-01-26: [[ Bug 14057 ]] Function added to have a consistent conversion from a string.
static OXTExternalError OXTExternalConvertStringToValueType(OXTStringRef p_string, OXTExternalValueOptions p_option, void *r_result)
{
    OXTString t_string;
    
    // Any of the OXTStringConvertTo* generate NULL-terminated strings.
    switch(p_option & 0xff)
    {
        case kOXTExternalValueOptionAsCChar:
            *(char*)r_result = OXTStringGetNativeCharAtIndex(p_string, 0);
            break;
            
        case kOXTExternalValueOptionAsCString:
        case kOXTExternalValueOptionAsString:
        {
            char *t_cstring;
            if (!OXTStringConvertToCString(p_string, t_cstring))
                return kOXTExternalErrorOutOfMemory;
            
            if ((p_option & 0xff) == kOXTExternalValueOptionAsCString)
                *(char**)r_result = t_cstring;
            else
                ((OXTString*) r_result) -> setstring(t_cstring);
            break;
        }
            
        case kOXTExternalValueOptionAsUTF16CString:
        case kOXTExternalValueOptionAsUTF16String:
        {
            unichar_t *t_chars;
            uint32_t t_count;
            if (!OXTStringConvertToUnicode(p_string, t_chars, t_count))
                return kOXTExternalErrorOutOfMemory;
            
            if ((p_option & 0xff) == kOXTExternalValueOptionAsUTF16CString)
                *(unichar_t**)r_result = t_chars;
            else
                ((OXTString*)r_result) -> set ((char*)t_chars, t_count);
            
            break;
        }
            
        case kOXTExternalValueOptionAsUTF8CString:
        case kOXTExternalValueOptionAsUTF8String:
        {
            char *t_chars;
            uint32_t t_count;
            if (!OXTStringConvertToUTF8(p_string, t_chars, t_count))
                return kOXTExternalErrorOutOfMemory;
            
            if ((p_option & 0xff) == kOXTExternalValueOptionAsUTF8CString)
                *(char**)r_result = t_chars;
            else
                ((OXTString*)r_result) -> set(t_chars, t_count);
            
            break;
        }
            
        default:
            return kOXTExternalErrorInvalidValueType;
    }
    
    return kOXTExternalErrorNone;
}

// SN-2015-01-26: [[ Bug 14057 ]] New context query function, to allow the users to choose their type for the delimiters
static OXTExternalError OXTExternalContextQuery(OXTExternalContextQueryTag op, OXTExternalValueOptions p_option, void *result)
{
    switch(op)
    {
        case kOXTExternalContextQueryMe:
        {
            OXTExecContext *t_caller = OXTScriptCaller::Get();
            if (t_caller == nil || t_caller -> GetObject() == nil)
                return kOXTExternalErrorNoObject;
            
            OXTObjectHandle t_handle;
            t_handle = t_caller -> GetObject() -> GetHandle();
            if (!t_handle)
                return kOXTExternalErrorOutOfMemory;
            
            *(static_cast<OXTExternalObjectRef*>(result)) = t_handle.ExternalRetain();
        }
            break;
        case kOXTExternalContextQueryTarget:
        {
            if (!OXTMessagePathGetTarget())
                return kOXTExternalErrorNoObject;
            
            OXTObjectHandle t_handle = OXTMessagePathGetTarget();
            *(static_cast<OXTExternalObjectRef*>(result)) = t_handle.ExternalRetain();
        }
            break;
        case kOXTExternalContextQueryResult:
            // MW-2014-01-22: [[ CompatV1 ]] If the result shim hasn't been made, make it.
            if (s_external_v1_result == nil)
            {
                if (s_external_v1_result_container == nil)
                    s_external_v1_result_container = new (nothrow) OXTContainer(OXTScriptResultGetVariable());
                if (s_external_v1_result_container != nil)
                    s_external_v1_result = new (nothrow) OXTReferenceExternalVariable(*s_external_v1_result_container);
                if (s_external_v1_result == nil)
                    return kOXTExternalErrorOutOfMemory;
            }
            // OXT-Beyond: who asks for it releases it, as LCContextResult and
            // LCContextIt do. Without this one that was its end, and the engine's
            s_external_v1_result -> Retain();
            *(OXTExternalVariableRef *)result = s_external_v1_result;
            break;
        case kOXTExternalContextQueryIt:
        {
            // MW-2014-01-22: [[ CompatV1 ]] Use the current it shim (initialized before
            //   a new handler is invoked).
            if (s_external_v1_current_it == nil)
                return kOXTExternalErrorNoVariable;
            s_external_v1_current_it -> Retain();
            *(OXTExternalVariableRef *)result = s_external_v1_current_it;
        }
            break;
        case kOXTExternalContextQueryCaseSensitive:
            *(bool *)result = OXTExternalCallerSettings() -> GetCaseSensitive();
            break;
        case kOXTExternalContextQueryConvertOctals:
            *(bool *)result = OXTExternalCallerSettings() -> GetConvertOctals();
            break;
            // MW-2013-06-13: [[ ExternalsApiV5 ]] Implementation of 'the wholeMatches' query.
        case kOXTExternalContextQueryWholeMatches:
            *(bool *)result = OXTExternalCallerSettings() -> GetWholeMatches();
            break;
        case kOXTExternalContextQueryDefaultStack:
        {
            if (OXTDefaultStackGet() == nil)
                return kOXTExternalErrorNoDefaultStack;
            
            OXTObjectHandle t_handle;
            t_handle = OXTDefaultStackGet() -> GetHandleAs<OXTObject>();
            if (!t_handle)
                return kOXTExternalErrorOutOfMemory;
            
            *(static_cast<OXTExternalObjectRef*>(result)) = t_handle.ExternalRetain();
        }
            break;
        case kOXTExternalContextQueryDefaultCard:
        {
            if (OXTDefaultStackGet() == nil)
                return kOXTExternalErrorNoDefaultStack;
            
            OXTObjectHandle t_handle;
            t_handle = OXTDefaultStackGet() -> getcurcard() -> GetHandleAs<OXTObject>();
            if (!t_handle)
                return kOXTExternalErrorOutOfMemory;
            
            *(static_cast<OXTExternalObjectRef*>(result)) = t_handle.ExternalRetain();
        }
            break;
            
            // SN-2015-01-26: [[ Bug 14057 ]] Delimiters query can now return more types than a C-char
        case kOXTExternalContextQueryItemDelimiter:
            return OXTExternalConvertStringToValueType(OXTExternalCallerSettings() -> GetItemDelimiter(), p_option, result);
        case kOXTExternalContextQueryLineDelimiter:
            return OXTExternalConvertStringToValueType(OXTExternalCallerSettings() -> GetLineDelimiter(), p_option, result);
        case kOXTExternalContextQueryColumnDelimiter:
            return OXTExternalConvertStringToValueType(OXTExternalCallerSettings() -> GetColumnDelimiter(), p_option, result);
        case kOXTExternalContextQueryRowDelimiter:
            return OXTExternalConvertStringToValueType(OXTExternalCallerSettings() -> GetRowDelimiter(), p_option, result);
			
		case kOXTExternalContextQueryHasLicenseCheck:
			*(bool *)result = true;
			break;
			
        default:
            return kOXTExternalErrorInvalidContextQuery;
    }
    return kOXTExternalErrorNone;
}

// SN-2015-01-26: [[ Bug 14057 ]] ContextQueryLegacy does only apply specific, fixed treatment for the delimiters
static OXTExternalError OXTExternalContextQueryLegacy(OXTExternalContextQueryTag op, void *result)
{
    switch(op)
    {
        case kOXTExternalContextQueryItemDelimiter:
            *(char *)result = OXTStringGetNativeCharAtIndex(OXTExternalCallerSettings() -> GetItemDelimiter(), 0);
            break;
        case kOXTExternalContextQueryLineDelimiter:
            *(char *)result = OXTStringGetNativeCharAtIndex(OXTExternalCallerSettings() -> GetLineDelimiter(), 0);
            break;
        case kOXTExternalContextQueryColumnDelimiter:
            *(char *)result = OXTStringGetNativeCharAtIndex(OXTExternalCallerSettings() -> GetColumnDelimiter(), 0);
            break;
        case kOXTExternalContextQueryRowDelimiter:
            *(char *)result = OXTStringGetNativeCharAtIndex(OXTExternalCallerSettings() -> GetRowDelimiter(), 0);
            break;
            // Back up to the legacy context query if we are something which can be a string.
        default:
            return OXTExternalContextQuery(op, 0, result);
    }
    return kOXTExternalErrorNone;
}

// MW-2013-06-13: [[ ExternalsApiV5 ]] Implementation of context_evaluate method.
OXTExternalError OXTExternalContextEvaluate(const char *p_expression, unsigned int p_options, OXTExternalVariableRef *p_binds, unsigned int p_bind_count, OXTExternalVariableRef p_result)
{
    OXTAutoStringRef t_expr;
    // SN-2014-07-01: [[ ExternalsApiV6 ]] p_expression now evaluated as UTF-8
	if (!OXTStringCreateWithBytes((byte_t*)p_expression, OXTCStringLength(p_expression), kOXTStringEncodingUTF8, false, &t_expr))
		return kOXTExternalErrorOutOfMemory;
	
	OXTExecContext *t_caller = OXTScriptCaller::Get();
	if (t_caller == nil)
		return kOXTExternalErrorFailed;
	
	OXTAutoValueRef t_value;
    // SN-2015-06-03: [[ Bug 11277 ]] OXTHandler::eval refactored
    t_caller -> eval(*t_caller, *t_expr, &t_value);
	if (t_caller -> HasError())
	{	
		if (t_caller -> GetExecStat() == ES_ERROR)
			return kOXTExternalErrorFailed;
	
		if (t_caller -> GetExecStat() == ES_EXIT_ALL)
			return kOXTExternalErrorExited;
	}
	
	return p_result -> SetValue(*t_value);
}

// MW-2013-06-13: [[ ExternalsApiV5 ]] Implementation of context_execute method.
OXTExternalError OXTExternalContextExecute(const char *p_commands, unsigned int p_options, OXTExternalVariableRef *p_binds, unsigned int p_bind_count)
{
	OXTAutoStringRef t_expr;
    // SN-2014-07-01: [[ ExternalsApiV6 ]] p_commands now evaluated as UTF-8
	if (!OXTStringCreateWithBytes((byte_t*)p_commands, OXTCStringLength(p_commands), kOXTStringEncodingUTF8, false, &t_expr))
		return kOXTExternalErrorOutOfMemory;
	
	OXTExecContext *t_caller = OXTScriptCaller::Get();
	if (t_caller == nil)
		return kOXTExternalErrorFailed;
	
    t_caller -> doscript(*t_caller, *t_expr, 0, 0);
	if (t_caller -> HasError())
	{	
		if (t_caller -> GetExecStat() == ES_ERROR)
			return kOXTExternalErrorFailed;
		
		if (t_caller -> GetExecStat() == ES_EXIT_ALL)
			return kOXTExternalErrorExited;
	}
	
	return kOXTExternalErrorNone;
}

////////////////////////////////////////////////////////////////////////////////

static OXTExternalError OXTExternalVariableCreate(OXTExternalVariableRef* r_var)
{
    // SN-2015-03-25: [[ CID 16536 ]] Check that we have a variable.
    if (r_var == NULL)
        return kOXTExternalErrorNoVariable;

	*r_var = new (nothrow) OXTTemporaryExternalVariable(kOXTEmptyString);
    // SN-2015-06-02: [[ CID 90609 ]] Check that the pointed value has been allocated
	if (*r_var == nil)
		return kOXTExternalErrorOutOfMemory;

	return kOXTExternalErrorNone;
}

static OXTExternalError OXTExternalVariableRetain(OXTExternalVariableRef var)
{
	if (var == nil)
		return kOXTExternalErrorNoVariable;

	var -> Retain();

	return kOXTExternalErrorNone;
}

static OXTExternalError OXTExternalVariableRelease(OXTExternalVariableRef var)
{
	if (var == nil)
		return kOXTExternalErrorNoVariable;

	var -> Release();
	
	return kOXTExternalErrorNone;
}

static OXTExternalError OXTExternalVariableQuery(OXTExternalVariableRef var, OXTExternalVariableQueryTag p_query, void *r_result)
{
	if (var == nil)
		return kOXTExternalErrorNoVariable;
	
	switch(p_query)
	{
	case kOXTExternalVariableQueryIsTemporary:
		*(bool *)r_result = var -> IsTemporary();
		break;
	case kOXTExternalVariableQueryIsTransient:
		*(bool *)r_result = var -> IsTransient();
		break;
	case kOXTExternalVariableQueryFormat:
		*(Value_format *)r_result = var -> GetFormat();
		break;
	case kOXTExternalVariableQueryRetention:
		if (!var -> IsTemporary())
			*(uint32_t *)r_result = 0;
		else
			*(uint32_t *)r_result = var -> GetReferenceCount();
		break;
	case kOXTExternalVariableQueryIsAnArray:
		*(bool *)r_result = OXTValueIsArray(var -> GetValueRef()) || OXTValueIsEmpty(var -> GetValueRef());
		break;
			
	// MW-2013-06-13: [[ ExternalsApiV5 ]] Implementation of IsEmpty variable query.
	case kOXTExternalVariableQueryIsEmpty:
		*(bool *)r_result = OXTValueIsEmpty(var -> GetValueRef());
		break;
			
	// MW-2013-06-13: [[ ExternalsApiV5 ]] Implementation of IsASequence variable query.
	case kOXTExternalVariableQueryIsASequence:
			*(bool *)r_result = OXTValueIsEmpty(var -> GetValueRef()) || (OXTValueIsArray(var -> GetValueRef()) && OXTArrayIsSequence((OXTArrayRef)var -> GetValueRef()));
		break;

	default:
		return kOXTExternalErrorInvalidVariableQuery;
	}

	return kOXTExternalErrorNone;
}

static OXTExternalError OXTExternalVariableClear(OXTExternalVariableRef var)
{
	if (var == nil)
		return kOXTExternalErrorNoVariable;

	return var -> SetValue(kOXTEmptyString);
}

static OXTExternalError OXTExternalVariableExchange(OXTExternalVariableRef var_a, OXTExternalVariableRef var_b)
{
	if (var_a == nil || var_b == nil)
		return kOXTExternalErrorNoVariable;

	// (A value of each of its own, as one of the two can be in the other)
	OXTAutoValueRef t_a_value, t_b_value;
	if (!OXTValueCopy(var_a -> GetValueRef(), &t_a_value) || !OXTValueCopy(var_b -> GetValueRef(), &t_b_value))
		return kOXTExternalErrorOutOfMemory;
	
    // SN-2014-11-24: [[ Bug 14057 ]] Actually process the exchange
	if (!var_a -> SetValueRef(*t_b_value))
		return kOXTExternalErrorOutOfMemory;
	if (!var_b -> SetValueRef(*t_a_value))
	{
		OXTOrTellScript(var_a -> SetValueRef(*t_a_value));
		return kOXTExternalErrorOutOfMemory;
	}

	return kOXTExternalErrorNone;
}

static OXTExternalError OXTExternalVariableStore(OXTExternalVariableRef var, OXTExternalValueOptions p_options, void *p_value)
{
	if (var == nil)
		return kOXTExternalErrorNoVariable;

	if (p_value == nil)
		return kOXTExternalErrorNoValue;

	switch(p_options & 0xff)
	{
	case kOXTExternalValueOptionAsVariable:
		return var -> Set((OXTExternalVariableRef)p_value);
	case kOXTExternalValueOptionAsBoolean:
		return var -> SetBoolean(*(bool *)p_value);
	case kOXTExternalValueOptionAsInteger:
		return var -> SetInteger(*(int32_t *)p_value);
	case kOXTExternalValueOptionAsCardinal:
		return var -> SetCardinal(*(uint32_t *)p_value);
	case kOXTExternalValueOptionAsReal:
		return var -> SetReal(*(real64_t *)p_value);
	case kOXTExternalValueOptionAsString:
    {
        OXTAutoStringRef t_stringref;
        OXTString* t_string;
        t_string = (OXTString*)p_value;
        if (!OXTStringCreateWithBytes((const byte_t*)t_string->getstring(), t_string->getlength(), kOXTStringEncodingNative, false, &t_stringref))
            return kOXTExternalErrorOutOfMemory;
        
        return var -> SetString(*t_stringref);
    }
    case kOXTExternalValueOptionAsCString:
        return var -> SetCString(*(const char **)p_value);
        
    // SN-2014-07-01: [[ ExternalsApiV6 ]] Storing the new types
    case kOXTExternalValueOptionAsUTF8String:
    {
        OXTAutoStringRef t_stringref;
        OXTString* t_string;
        t_string = (OXTString*)p_value;

        if (!OXTStringCreateWithBytes((byte_t*)t_string->getstring(), t_string->getlength(), kOXTStringEncodingUTF8, false, &t_stringref))
            return kOXTExternalErrorOutOfMemory;
        
        return var -> SetString(*t_stringref);
    }
    case kOXTExternalValueOptionAsUTF8CString:
    {
        OXTAutoStringRef t_stringref;
        
        if (!OXTStringCreateWithBytes(*(byte_t**)p_value, OXTCStringLength(*(char**)p_value), kOXTStringEncodingUTF8, false, &t_stringref))
            return kOXTExternalErrorOutOfMemory;
        
        return var -> SetString(*t_stringref);
    }
    case kOXTExternalValueOptionAsUTF16String:
    {
        OXTAutoStringRef t_stringref;
        OXTString* t_string;
        t_string = (OXTString*)p_value;
        if (!OXTStringCreateWithBytes((byte_t*)t_string->getstring(), 2 * t_string->getlength(), kOXTStringEncodingUTF16, false, &t_stringref))
            return kOXTExternalErrorOutOfMemory;
        
        return var -> SetString(*t_stringref);
    }
    case kOXTExternalValueOptionAsUTF16CString:
    {
        OXTAutoStringRef t_stringref;
        uint16_t *t_chars;
        uindex_t t_char_count;
        
        t_chars = *(uint16_t**)p_value;

        for (t_char_count = 0 ; *t_chars != 0; ++t_char_count)
            ++t_chars;
        
        if (!OXTStringCreateWithChars(*(const unichar_t**)p_value, t_char_count, &t_stringref))
            return kOXTExternalErrorOutOfMemory;
        
        return var -> SetString(*t_stringref);
    }
    // SN-2015-01-19: [[ Bug 14057 ]] Added forgotten C-char value type, used to
    //   get the pre-7.0, non-Unicode, lone-character delimiters
    case kOXTExternalValueOptionAsCChar:
    {
        char_t t_chars;
        OXTAutoStringRef t_stringref;
            
        t_chars = *(char_t*)p_value;
            
        if (!OXTStringCreateWithNativeChars(&t_chars, 1, &t_stringref))
            return kOXTExternalErrorOutOfMemory;
            
        return var -> SetString(*t_stringref);
    }
            
	default:
		return OXTExternalVariableStoreSystemValue(var, p_options, p_value);
	}

	return kOXTExternalErrorNone;
}

static OXTExternalError OXTExternalVariableFetch(OXTExternalVariableRef var, OXTExternalValueOptions p_options, void *p_value)
{
	if (var == nil)
		return kOXTExternalErrorNoVariable;

	if (p_value == nil)
		return kOXTExternalErrorNoValue;
    
    OXTExternalError t_error;
    
	switch(p_options & 0xff)
	{
	case kOXTExternalValueOptionAsVariable:
		return ((OXTExternalVariableRef)p_value) -> Set(var);
	case kOXTExternalValueOptionAsBoolean:
		return var -> GetBoolean(p_options, *(bool *)p_value);
	case kOXTExternalValueOptionAsInteger:
		return var -> GetInteger(p_options, *(int32_t *)p_value);
	case kOXTExternalValueOptionAsCardinal:
		return var -> GetCardinal(p_options, *(uint32_t *)p_value);
	case kOXTExternalValueOptionAsReal:
        return var -> GetReal(p_options, *(real64_t *)p_value);
    case kOXTExternalValueOptionAsString:
        return var -> GetCData(p_options, p_value);
    case kOXTExternalValueOptionAsCString:
        return var -> GetCString(p_options, *(const char **)p_value);
        
    // SN-2014-07-01: [[ ExternalsApiV6 ]] Fetching the new types
    case kOXTExternalValueOptionAsUTF8String:
    {
        OXTAutoStringRef t_stringref;
        char *t_chars;
        uindex_t t_length;
        
        t_error = var -> GetString(p_options, &t_stringref);
        
        if (t_error != kOXTExternalErrorNone)
            return t_error;
        
        if (!OXTStringConvertToUTF8(*t_stringref, t_chars, t_length))
            return kOXTExternalErrorOutOfMemory;
        
        ((OXTString*)p_value) -> set(t_chars, t_length);
        break;
    }
    case kOXTExternalValueOptionAsUTF8CString:
    {
        OXTAutoStringRef t_stringref;
        char *t_chars;
        
        t_error = var -> GetString(p_options, &t_stringref);
        
        if (t_error != kOXTExternalErrorNone)
            return t_error;
        
        if (!OXTStringConvertToUTF8String(*t_stringref, t_chars))
            return kOXTExternalErrorOutOfMemory;
        
        (*(char**)p_value) = t_chars;
        break;
    }
    case kOXTExternalValueOptionAsUTF16String:
    {
        OXTAutoStringRef t_stringref;
        unichar_t *t_chars;
        uindex_t t_char_count;
        
        t_error = var -> GetString(p_options, &t_stringref);
        
        if (t_error != kOXTExternalErrorNone)
            return t_error;
        
        if (!OXTStringConvertToUnicode(*t_stringref, t_chars, t_char_count))
            return kOXTExternalErrorOutOfMemory;
        
        ((OXTString*)p_value) -> set((char*)t_chars, t_char_count);
        break;
    }
    case kOXTExternalValueOptionAsUTF16CString:
    {
        OXTAutoStringRef t_stringref;
        unichar_t *t_chars;
        uindex_t t_char_count;
        
        t_error = var -> GetString(p_options, &t_stringref);
        
        if (t_error != kOXTExternalErrorNone)
            return t_error;
        
        if (!OXTStringConvertToUnicode(*t_stringref, t_chars, t_char_count))
            return kOXTExternalErrorOutOfMemory;
        
        (*(unichar_t**)p_value) = t_chars;
        break;
    }
    // SN-2015-01-19: [[ Bug 14057 ]] Added forgotten C-char value type
    case kOXTExternalValueOptionAsCChar:
    {
        OXTAutoStringRef t_stringref;
            
        t_error = var -> GetString(p_options, &t_stringref);
            
        if (t_error != kOXTExternalErrorNone)
            return t_error;
            
        (*(char_t*)p_value) = OXTStringGetNativeCharAtIndex(*t_stringref, 0);
        break;
    }
	default:
		return OXTExternalVariableFetchSystemValue(var, p_options, p_value);
	}

	return kOXTExternalErrorNone;
}

static OXTExternalError OXTExternalVariableAppend(OXTExternalVariableRef var, OXTExternalValueOptions p_options, void *p_value)
{
	if (var == nil)
		return kOXTExternalErrorNoVariable;

	if (p_value == nil)
		return kOXTExternalErrorNoValue;

	switch(p_options & 0xff)
	{
	case kOXTExternalValueOptionAsVariable:
		return var -> Append(p_options, (OXTExternalVariableRef)p_value);
	case kOXTExternalValueOptionAsBoolean:
		return var -> AppendBoolean(p_options, *(bool *)p_value);
	case kOXTExternalValueOptionAsInteger:
		return var -> AppendInteger(p_options, *(int32_t *)p_value);
	case kOXTExternalValueOptionAsCardinal:
		return var -> AppendCardinal(p_options, *(uint32_t *)p_value);
	case kOXTExternalValueOptionAsReal:
		return var -> AppendReal(p_options, *(real64_t *)p_value);
	case kOXTExternalValueOptionAsString:
        {
            OXTAutoStringRef t_stringref;
            OXTString* t_string;
            t_string = (OXTString*)p_value;
            if (!OXTStringCreateWithBytes((byte_t*)t_string->getstring(), t_string->getlength(), kOXTStringEncodingNative, false, &t_stringref))
                return kOXTExternalErrorOutOfMemory;
            
            return var -> AppendString(p_options, *t_stringref);
        }
	case kOXTExternalValueOptionAsCString:
        return var -> AppendCString(p_options, *(const char **)p_value);

    // SN-2014-07-01: [[ ExternalsApiV6 ]] Appending new types (same conversion as in OXTExternalVariableStore)
    case kOXTExternalValueOptionAsUTF8String:
    {
        OXTAutoStringRef t_stringref;
        OXTString* t_string;
        t_string = (OXTString*)p_value;
        if (!OXTStringCreateWithBytes((byte_t*)t_string->getstring(), t_string->getlength(), kOXTStringEncodingUTF8, false, &t_stringref))
            return kOXTExternalErrorOutOfMemory;
        
        return var -> AppendString(p_options, *t_stringref);
    }
    case kOXTExternalValueOptionAsUTF8CString:
    {
        OXTAutoStringRef t_stringref;
        
        if (!OXTStringCreateWithBytes(*(byte_t**)p_value, OXTCStringLength(*(char**)p_value), kOXTStringEncodingUTF8, false, &t_stringref))
            return kOXTExternalErrorOutOfMemory;
        
        return var -> AppendString(p_options, *t_stringref);
    }
    case kOXTExternalValueOptionAsUTF16String:
    {
        OXTAutoStringRef t_stringref;
        OXTString* t_string;

        // SN-2015-03-25: [[ External Fix ]] Actually set t_string to the param
        t_string = (OXTString*)p_value;
        if (!OXTStringCreateWithBytes((byte_t*)t_string->getstring(), 2 * t_string->getlength(), kOXTStringEncodingUTF16, false, &t_stringref))
            return kOXTExternalErrorOutOfMemory;
        
        return var -> AppendString(p_options, *t_stringref);
    }
    case kOXTExternalValueOptionAsUTF16CString:
    {
        OXTAutoStringRef t_stringref;
        unichar_t *t_chars;
        uindex_t t_char_count;
        
        t_chars = *(unichar_t**)p_value;
        for (t_char_count = 0 ; *t_chars; ++t_char_count)
            ++t_chars;
        
        if (!OXTStringCreateWithChars(*(const unichar_t**)p_value, t_char_count, &t_stringref))
            return kOXTExternalErrorOutOfMemory;
        
        return var -> AppendString(p_options, *t_stringref);
    }
    // SN-2015-01-19: [[ Bug 14057 ]] Added forgotten C-char value type
    case kOXTExternalValueOptionAsCChar:
    {
        OXTAutoStringRef t_stringref;
        char_t t_char;
            
        t_char = *(char_t*) p_value;
            
        if (!OXTStringCreateWithNativeChars(&t_char, 1, &t_stringref))
            return kOXTExternalErrorOutOfMemory;
            
        return var -> AppendString(p_options, *t_stringref);
    }
	default:
		return OXTExternalVariableAppendSystemValue(var, p_options, p_value);
	}

	return kOXTExternalErrorNone;
}

static OXTExternalError OXTExternalVariablePrepend(OXTExternalVariableRef var, OXTExternalValueOptions p_options, void *value)
{
	return kOXTExternalErrorNotImplemented;
}
    
////////////////////////////////////////////////////////////////////////////////


// This method was never exposed.
static OXTExternalError OXTExternalVariableEdit(OXTExternalVariableRef var, OXTExternalValueOptions p_options, uint32_t p_required_length, void **r_buffer, uint32_t *r_length)
{
	return kOXTExternalErrorNotImplemented;
}

////////////////////////////////////////////////////////////////////////////////

static OXTExternalError OXTExternalVariableCountKeys(OXTExternalVariableRef var, uint32_t* r_count)
{
    // SN-2014-11-24: [[ Bug 14057 ]] Implement the function
    if (var == nil)
        return kOXTExternalErrorNoVariable;
    
    OXTValueRef t_value;
    t_value = var -> GetValueRef();
    
    if (t_value == nil)
        return kOXTExternalErrorNoValue;
    
    if (OXTValueIsArray(t_value))
        *r_count = OXTArrayGetCount((OXTArrayRef)t_value);
    else if (OXTValueIsEmpty(t_value))
        *r_count = 0;
    else
        return kOXTExternalErrorNotAnArray;
    
    return kOXTExternalErrorNone;
}

static OXTExternalError OXTExternalVariableIterateKeys(OXTExternalVariableRef var, OXTExternalVariableIteratorRef *p_iterator, OXTExternalValueOptions p_options, void *p_key, OXTExternalVariableRef *r_value)
{
    
    // SN-2014-11-24: [[ Bug 14057 ]] Implement the function
    if (var == nil)
        return kOXTExternalErrorNoVariable;
    
    if (p_iterator == nil)
        return kOXTExternalErrorNoIterator;
    
    OXTValueRef t_value;
    OXTArrayRef t_array;
    t_value = var -> GetValueRef();
    
    // If the var is not an array, we set the iterator to nil to indicate
    // there are no elements.
    if (!OXTValueIsArray(t_value))
    {
        *p_iterator = nil;
        return OXTValueIsEmpty(t_value) ? kOXTExternalErrorNone : kOXTExternalErrorNotAnArray;
    }
    else
        t_array = (OXTArrayRef)t_value;
    
    // If both key and value are nil, then the iteration is being cleaned up.
    if (p_key == nil && r_value == nil)
    {
        // We don't have anything to clean up at the moment...
        return kOXTExternalErrorNone;
    }
    
    // SN-2015-02-26: [[ CID 37860 ]] Giving a NULL key should return an error
    if (p_key == nil)
        return kOXTExternalErrorNoVariable;
    
    OXTNameRef t_key;
    OXTValueRef t_array_value;
    uintptr_t t_iterator = *(uintptr_t*)p_iterator;
    
    // If we have an entry, then extract the key in the form that was requested
    // and return its value.
    if (OXTArrayIterate(t_array, t_iterator, t_key, t_array_value))
    {
        // (The key is the one that it is, so its case is that of no other)
        OXTExternalVariableRef t_variable;
        t_variable = new (nothrow) OXTElementExternalVariable(var, true, t_key, t_array_value);
        if (t_variable == nil)
            return kOXTExternalErrorOutOfMemory;
        
        *r_value = t_variable;
        *(uintptr_t*)p_iterator = t_iterator;
        
        OXTStringRef t_key_as_string;
        t_key_as_string = OXTNameGetString(t_key);
        char *t_key_as_cstring;
        
        switch(p_options & 0xff)
        {
            case kOXTExternalValueOptionAsVariable:
                return ((OXTExternalVariableRef)p_key) -> SetValue(t_key);
                
            case kOXTExternalValueOptionAsBoolean:
                return string_to_boolean(t_key_as_string, p_options, p_key);
                
            case kOXTExternalValueOptionAsInteger:
            case kOXTExternalValueOptionAsCardinal:
                return string_to_integer(t_key_as_string, p_options, p_key);
                
            case kOXTExternalValueOptionAsReal:
                return string_to_real(t_key_as_string, p_options, p_key);
                
            case kOXTExternalValueOptionAsString:
                if (!OXTStringConvertToCString(t_key_as_string, t_key_as_cstring))
                    return kOXTExternalErrorOutOfMemory;
                *(OXTString *)p_key = OXTString(t_key_as_cstring, OXTCStringLength(t_key_as_cstring));
                return kOXTExternalErrorNone;
                
            case kOXTExternalValueOptionAsCString:
                if (!OXTStringConvertToCString(t_key_as_string, t_key_as_cstring))
                    return kOXTExternalErrorOutOfMemory;
                *(char **)p_key = t_key_as_cstring;
                return kOXTExternalErrorNone;
                
            case kOXTExternalValueOptionAsUTF8CString:
                if (!OXTStringConvertToUTF8String(t_key_as_string, t_key_as_cstring))
                    return kOXTExternalErrorOutOfMemory;
                *(char**)p_key = t_key_as_cstring;
                return kOXTExternalErrorNone;
                
            default:
                return kOXTExternalErrorInvalidValueType;
        }
    }
    
    return kOXTExternalErrorNone;
}

static bool OXTExternalIsCaseSensitive(OXTExternalValueOptions p_options)
{
	switch(intenum_t(p_options) & kOXTExternalValueOptionCaseSensitiveMask)
    {
        case kOXTExternalValueOptionDefaultCaseSensitive:
            return OXTExternalCallerSettings() -> GetCaseSensitive();
        case kOXTExternalValueOptionCaseSensitive:
            return true;
        case kOXTExternalValueOptionNotCaseSensitive:
            return false;
        default:
            return false;
    }
}

// The name of a key that is given as a C string, or one in UTF-8. Externals give no other ones
static OXTExternalError OXTExternalKeyToName(OXTExternalValueOptions p_options, void *p_key, OXTNewAutoNameRef& r_name)
{
    OXTStringEncoding t_encoding;
    if ((p_options & 0xff) == kOXTExternalValueOptionAsCString)
        t_encoding = kOXTStringEncodingNative;
    else if ((p_options & 0xff) == kOXTExternalValueOptionAsUTF8CString)
        t_encoding = kOXTStringEncodingUTF8;
    else
        return kOXTExternalErrorInvalidValueType;
    
    OXTAutoStringRef t_key_as_string;
    if (!OXTStringCreateWithBytes(*(byte_t**)p_key, OXTCStringLength(*(char**)p_key), t_encoding, false, &t_key_as_string)
            || !OXTNameCreate(*t_key_as_string, &r_name))
        return kOXTExternalErrorOutOfMemory;
    
    return kOXTExternalErrorNone;
}

static OXTExternalError OXTExternalVariableRemoveKey(OXTExternalVariableRef var, OXTExternalValueOptions p_options, void *p_key)
{
    
    // SN-2014-11-24: [[ Bug 14057 ]] Implement the function
    if (var == nil)
        return kOXTExternalErrorNoVariable;
    
    OXTValueRef t_value;
    t_value = var -> GetValueRef();
    
    if (t_value == nil)
        return kOXTExternalErrorNoValue;
    
    if (!OXTValueIsArray(t_value))
        return kOXTExternalErrorNotAnArray;
    
    OXTNewAutoNameRef t_name;
    OXTExternalError t_error;
    t_error = OXTExternalKeyToName(p_options, p_key, t_name);
    if (t_error != kOXTExternalErrorNone)
        return t_error;
    
    bool t_case_sensitive;
    t_case_sensitive = OXTExternalIsCaseSensitive(p_options);
    
    // Where there is no such key there is nothing to take out
    OXTValueRef t_old_value;
    if (!OXTArrayFetchValue((OXTArrayRef)t_value, t_case_sensitive, *t_name, t_old_value))
        return kOXTExternalErrorNone;
    
    OXTArrayRef t_array;
    if (!var -> GetArrayToChange(t_array) || !OXTArrayRemoveValue(t_array, t_case_sensitive, *t_name))
        return kOXTExternalErrorOutOfMemory;
    
    return kOXTExternalErrorNone;
}

static OXTExternalError OXTExternalVariableLookupKey(OXTExternalVariableRef var, OXTExternalValueOptions p_options, void *p_key, bool p_ensure, OXTExternalVariableRef *r_var)
{
    
    // SN-2014-11-24: [[ Bug 14057 ]] Implement the function
    if (var == nil)
        return kOXTExternalErrorNoVariable;
    
    // lcidlc's LCArrayStoreKeyOnPath gives the variable itself as the place for its element, and
    // releases what is there in the end, with an error too. Only an element is to be released
    if (*r_var == var && var -> AsElement() == nil)
        *r_var = nil;
    
    OXTValueRef t_value;
    t_value = var -> GetValueRef();
    
    if (t_value == nil)
        return kOXTExternalErrorNoValue;
    
    if (!OXTValueIsArray(t_value))
    {
        if (!OXTValueIsEmpty(t_value))
            return kOXTExternalErrorNotAnArray;
        
        if (!p_ensure)
        {
            *r_var = nil;
            return kOXTExternalErrorNone;
        }
    }
    
    OXTNewAutoNameRef t_name;
    OXTExternalError t_error;
    t_error = OXTExternalKeyToName(p_options, p_key, t_name);
    if (t_error != kOXTExternalErrorNone)
        return t_error;
    
    bool t_case_sensitive;
    t_case_sensitive = OXTExternalIsCaseSensitive(p_options);
    
    OXTValueRef t_fetched_value;
    if (!OXTValueIsArray(t_value) || !OXTArrayFetchValue((OXTArrayRef)t_value, t_case_sensitive, *t_name, t_fetched_value))
    {
        if (!p_ensure)
        {
            *r_var = nil;
            return kOXTExternalErrorNone;
        }
        
        // p_ensure forces the creation of an empty value for the key, in case the key didn't exist
        // beforehand, and of an array for it
        OXTArrayRef t_array;
        if ((!OXTValueIsArray(t_value) && !var -> SetValueRef(kOXTEmptyArray))
                || !var -> GetArrayToChange(t_array)
                || !OXTArrayStoreValue(t_array, t_case_sensitive, *t_name, kOXTEmptyString))
            return kOXTExternalErrorOutOfMemory;
        t_fetched_value = kOXTEmptyString;
    }
    
    OXTExternalVariableRef t_element;
    t_element = new (nothrow) OXTElementExternalVariable(var, t_case_sensitive, *t_name, t_fetched_value);
    if (t_element == nil)
        return kOXTExternalErrorOutOfMemory;
    
    *r_var = t_element;
    
    return kOXTExternalErrorNone;
}

////////////////////////////////////////////////////////////////////////////////

static OXTExternalError OXTExternalObjectResolve(const char *p_long_id, OXTExternalObjectRef *r_handle)
{
	// If we haven't been given a long id, its an error.
	if (p_long_id == nil)
		return kOXTExternalErrorNoObjectId;

	// If we haven't been given a result parameter, do nothing.
	if (r_handle == nil)
		return kOXTExternalErrorNone;

	OXTExternalError t_error;
	t_error = kOXTExternalErrorNone;

	// MW-2014-01-22: [[ CompatV1 ]] Convert the long id to a stringref.
    // SN-2014-07-01: [[ ExternalsApiV6 ]] p_long_id now UTF8-encoded
	OXTAutoStringRef t_long_id_ref;
	if (!OXTStringCreateWithBytes((byte_t*)p_long_id, OXTCStringLength(p_long_id), kOXTStringEncodingUTF8, false, &t_long_id_ref))
		return kOXTExternalErrorOutOfMemory;
	
	// Create a script point with the value are setting the property to
	// as source text.
	OXTScriptPoint sp(*t_long_id_ref);

	// Create a new chunk object to parse the reference into
	OXTAutoPointer<OXTChunk> t_chunk;
	t_chunk = new (nothrow) OXTChunk(False);
	if (!t_chunk)
		return kOXTExternalErrorOutOfMemory;

	// Attempt to parse a chunk. We also check that there is no 'junk' at
	// the end of the string - if there is, its an error. Note the errorlock
	// here - it stops parse errors being pushed onto OXTperror.
	OXTObject *t_object;
	{
		OXTErrorsLocked t_locked;
		Symbol_type t_next_type;
		if (t_error == kOXTExternalErrorNone)
			if (t_chunk -> parse(sp, False) != PS_NORMAL || sp.next(t_next_type) != PS_EOF)
				t_error = kOXTExternalErrorMalformedObjectChunk;

		// Now attempt to evaluate the object reference - this will only succeed
		// if the object exists.
		OXTExecContext ep2 = OXTScriptCaller::Get() != nil ? OXTExecContext(*OXTScriptCaller::Get()) : OXTExecContext();
		uint32_t t_part_id;
		if (t_error == kOXTExternalErrorNone)
			if (t_chunk -> getobj(ep2, t_object, t_part_id, False) != ES_NORMAL)
				t_error = kOXTExternalErrorCouldNotResolveObject;
	}

	// If we found the object, attempt to create a handle.
	if (t_error == kOXTExternalErrorNone)
	{
		OXTObjectHandle t_handle;
		t_handle = t_object -> GetHandle();
		if (t_handle)
			*(OXTExternalObjectRef *)r_handle = t_handle.ExternalRetain();
		else
			t_error = kOXTExternalErrorOutOfMemory;
	}

	return t_error;
}

static OXTExternalError OXTExternalObjectExists(OXTExternalObjectRef p_handle, bool *r_exists)
{
	OXTObjectHandle t_handle = p_handle;
    
    if (!t_handle.IsBound())
		return kOXTExternalErrorNoObject;

	*r_exists = t_handle.IsValid();

	return kOXTExternalErrorNone;
}

static OXTExternalError OXTExternalObjectRetain(OXTExternalObjectRef p_handle)
{
	OXTObjectHandle t_handle = p_handle;
    
    if (!t_handle.IsBound())
		return kOXTExternalErrorNoObject;

	t_handle.ExternalRetain();

	return kOXTExternalErrorNone;
}

static OXTExternalError OXTExternalObjectRelease(OXTExternalObjectRef p_handle)
{
	OXTObjectHandle t_handle = p_handle;
    
    if (!t_handle.IsBound())
		return kOXTExternalErrorNoObject;

	t_handle.ExternalRelease();

	return kOXTExternalErrorNone;
}

static void OXTExternalParametersDelete(OXTParameter *p_first)
{
	while (p_first != nil)
	{
		OXTParameter *t_param;
		t_param = p_first;
		p_first = p_first -> getnext();
		delete t_param;
	}
}

static OXTExternalError OXTExternalObjectDispatch(OXTExternalObjectRef p_object, OXTExternalDispatchType p_type, const char *p_message, OXTExternalVariableRef *p_argv, uint32_t p_argc, OXTExternalDispatchStatus *r_status)
{
	OXTObjectHandle t_object = p_object;
    
    if (!t_object.IsBound())
		return kOXTExternalErrorNoObject;

	if (p_message == nil)
		return kOXTExternalErrorNoObjectMessage;

	if (p_argv == nil && p_argc > 0)
		return kOXTExternalErrorNoObjectArguments;

	if (!t_object.IsValid())
		return kOXTExternalErrorObjectDoesNotExist;

	OXTAutoCustomPointer<OXTParameter, OXTExternalParametersDelete> t_params;
	OXTParameter *t_last_param;
	t_last_param = nil;
	for(uint32_t i = 0; i < p_argc; i++)
	{
		OXTParameter *t_param;
		t_param = new (nothrow) OXTParameter;
		if (t_param == nil)
			return kOXTExternalErrorOutOfMemory;
		t_param -> setvalueref_argument(p_argv[i] -> GetValueRef());

		if (t_last_param == nil)
			&t_params = t_param;
		else
			t_last_param -> setnext(t_param);

		t_last_param = t_param;
	}

	OXTNewAutoNameRef t_message_as_name;
    OXTAutoStringRef t_message_as_string;
	// SN-2014-07-01: [[ ExternalsApiV6 ]] p_message is now UTF8-encoded
	if (!OXTStringCreateWithBytes((byte_t*)p_message, OXTCStringLength(p_message), kOXTStringEncodingUTF8, false, &t_message_as_string)
			|| !OXTNameCreate(*t_message_as_string, &t_message_as_name))
		return kOXTExternalErrorOutOfMemory;

	Exec_stat t_stat;
	t_stat = t_object -> dispatch(p_type == kOXTExternalDispatchCommand ? HT_MESSAGE : HT_FUNCTION, *t_message_as_name, *t_params);
	if (r_status != nil)
		switch(t_stat)
		{
		case ES_NORMAL:
			*r_status = OXTExitToTop::IsAsked() ? kOXTExternalDispatchStatusExit : kOXTExternalDispatchStatusHandled;
			break;
		case ES_NOT_HANDLED:
			*r_status = kOXTExternalDispatchStatusNotHandled;
			break;
		case ES_PASS:
			*r_status = kOXTExternalDispatchStatusPassed;
			break;
		case ES_ERROR:
			*r_status = kOXTExternalDispatchStatusError;
			break;
		case ES_NEXT_REPEAT:
		case ES_EXIT_REPEAT:
		case ES_EXIT_HANDLER:
		case ES_EXIT_SWITCH:
		case ES_EXIT_ALL:
		case ES_RETURN_HANDLER:
		case ES_PASS_ALL:
		case ES_NOT_FOUND:
			OXTUnreachable();
			break;
		}

	return kOXTExternalErrorNone;
}

static Properties parse_property_name(OXTStringRef p_name)
{
	OXTScriptPoint t_sp(p_name);
	Symbol_type t_type;
	const LT *t_literal;
	if (t_sp . next(t_type) &&
		t_sp . lookup(SP_FACTOR, t_literal) == PS_NORMAL &&
		t_literal -> type == TT_PROPERTY &&
		t_sp . next(t_type) == PS_EOF)
		return (Properties)t_literal -> which;
	
	return P_CUSTOM;
}

// The names of a custom property: p_name is its key in the object's own set where there is no
// p_key, and the name of the set where there is one. False is only for want of memory.
static bool name_custom_property(OXTObject *p_object, OXTStringRef p_name, OXTStringRef p_key, OXTNewAutoNameRef& r_set, OXTNewAutoNameRef& r_key)
{
	if (p_key != nil)
		return OXTNameCreate(p_name, &r_set) && OXTNameCreate(p_key, &r_key);

	r_set . Reset(p_object -> getdefaultpropsetname());
	return OXTNameCreate(p_name, &r_key);
}

// SN-2014-07-01: [[ ExternalsApiV6 ]] p_name and p_key can now be UTF8-encoded
static OXTExternalError OXTExternalObjectSet(OXTExternalObjectRef p_object, unsigned int p_options, const char *p_name, const char *p_key, OXTExternalVariableRef p_value)
{
	OXTObjectHandle t_handle = p_object;
    
    if (!t_handle.IsBound())
		return kOXTExternalErrorNoObject;
	
	if (p_name == nil)
		return kOXTExternalErrorNoObjectProperty;

	if (p_value == nil)
		return kOXTExternalErrorNoObjectPropertyValue;
	
	if (!t_handle.IsValid())
		return kOXTExternalErrorObjectDoesNotExist;
    
    OXTAutoStringRef t_name;
    OXTAutoStringRef t_key;
    if (!OXTStringCreateWithBytes((byte_t*)p_name, OXTCStringLength(p_name), kOXTStringEncodingUTF8, false, &t_name))
        return kOXTExternalErrorOutOfMemory;
    if (p_key != nil && !OXTStringCreateWithBytes((byte_t*)p_key, OXTCStringLength(p_key), kOXTStringEncodingUTF8, false, &t_key))
        return kOXTExternalErrorOutOfMemory;
	
	Properties t_prop;
	t_prop = parse_property_name(*t_name);
	
	OXTObject *t_object = t_handle;
	
	OXTExecContext t_ctxt;
	
	OXTNewAutoNameRef t_propset_name, t_propset_key, t_index;
	if (t_prop == P_CUSTOM)
	{
		if (!name_custom_property(t_object, *t_name, *t_key, t_propset_name, t_propset_key))
			return kOXTExternalErrorOutOfMemory;
	}
	else if (*t_key != nil && !OXTNameCreate(*t_key, &t_index))
		return kOXTExternalErrorOutOfMemory;
	
	// Setting the property releases the value that it is given, and the external's variable goes on
	// using its own, and goes on changing it if it is an array.
	OXTExecValue t_value;
	t_value . type = kOXTExecValueTypeValueRef;
	if (!OXTValueCopy(p_value -> GetValueRef(), t_value . valueref_value))
		return kOXTExternalErrorOutOfMemory;
	
	Exec_stat t_stat;
    t_stat = ES_NORMAL;
	if (t_prop == P_CUSTOM)
	{
		// OXT-Beyond: the names first, here and below, as in
		// OXTChunk::getsetcustomprop: a setProp handler may run from here
		OXTNameRef t_set_name, t_set_key;
		t_set_name = *t_propset_name;
		t_set_key = *t_propset_key;
		if (!t_object -> setcustomprop(t_ctxt, t_set_name, t_set_key, nil, t_value))
			t_stat = t_ctxt . GetExecStat();
	}
	else
	{
		OXTNameRef t_index_name;
		t_index_name = *t_index;
		if (!t_object -> setprop(t_ctxt, 0, t_prop, t_index_name, False, t_value))
			t_stat = t_ctxt . GetExecStat();
	}
	
	if (t_stat == ES_ERROR)
		return kOXTExternalErrorFailed;
	else if (t_stat == ES_EXIT_ALL)
		return kOXTExternalErrorExited;
	
	return kOXTExternalErrorNone;
}

// SN-2014-07-01: [[ ExternalsApiV6 ]] p_name and p_key can now be UTF8-encoded
static OXTExternalError OXTExternalObjectGet(OXTExternalObjectRef p_object, unsigned int p_options, const char *p_name, const char *p_key, OXTExternalVariableRef p_value)
{
	OXTObjectHandle t_handle = p_object;
    
    if (!t_handle.IsBound())
		return kOXTExternalErrorNoObject;
	
	if (p_name == nil)
		return kOXTExternalErrorNoObjectProperty;
	
	if (p_value == nil)
		return kOXTExternalErrorNoObjectPropertyValue;
	
	if (!t_handle.IsValid())
		return kOXTExternalErrorObjectDoesNotExist;
    
    OXTAutoStringRef t_name;
    OXTAutoStringRef t_key;
    if (!OXTStringCreateWithBytes((byte_t*)p_name, OXTCStringLength(p_name), kOXTStringEncodingUTF8, false, &t_name))
        return kOXTExternalErrorOutOfMemory;
    if (p_key != nil && !OXTStringCreateWithBytes((byte_t*)p_key, OXTCStringLength(p_key), kOXTStringEncodingUTF8, false, &t_key))
        return kOXTExternalErrorOutOfMemory;
	
	Properties t_prop;
	t_prop = parse_property_name(*t_name);
	
	OXTObject *t_object = t_handle;
	
	OXTExecContext t_ctxt;
	OXTExecValue t_value;
	
	Exec_stat t_stat;
    t_stat = ES_NORMAL;
	if (t_prop == P_CUSTOM)
	{
		OXTNewAutoNameRef t_propset_name, t_propset_key;
		if (!name_custom_property(t_object, *t_name, *t_key, t_propset_name, t_propset_key))
			return kOXTExternalErrorOutOfMemory;
		if (!t_object -> getcustomprop(t_ctxt, *t_propset_name, *t_propset_key, nil, t_value))
			t_stat = t_ctxt . GetExecStat();
	}
	else
	{
		OXTNewAutoNameRef t_index;
		if (*t_key != nil)
		{
			if (!OXTNameCreate(*t_key, &t_index))
				return kOXTExternalErrorOutOfMemory;
		}
		
		if (!t_object -> getprop(t_ctxt, 0, t_prop, *t_index, False, t_value))
			t_stat = t_ctxt . GetExecStat();
	}
	
	if (t_stat == ES_ERROR)
		return kOXTExternalErrorFailed;
	else if (t_stat == ES_EXIT_ALL)
		return kOXTExternalErrorExited;
	
	OXTAutoValueRef t_value_ref;
    // SN-2014-11-14: [[ Bug 14026 ]] We need to get the address of the pointer, not the pointer itself
	OXTExecTypeConvertAndReleaseAlways(t_ctxt, t_value . type, &t_value, kOXTExecValueTypeValueRef, &(&t_value_ref));
	if (t_ctxt . HasError())
		return kOXTExternalErrorOutOfMemory;
	
	return p_value -> SetValue(*t_value_ref);
}

static OXTExternalError OXTExternalObjectUpdate(OXTExternalObjectRef p_object, unsigned int p_options, void *p_region)
{
	OXTObjectHandle t_handle = p_object;
    
    if (!t_handle.IsBound())
		return kOXTExternalErrorNoObject;
	
	if (!t_handle.IsValid())
		return kOXTExternalErrorObjectDoesNotExist;
	
	OXTObject *t_object = t_handle;

	// MW-2011-08-19: [[ Layers ]] Nothing to do if object not a control.
	if (t_object -> gettype() < CT_GROUP)
		return kOXTExternalErrorNone;

	if ((p_options & kOXTExternalObjectUpdateOptionRect) == 0)
	{
		// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
		static_cast<OXTControl *>(t_object) -> layer_redrawall();
	}
	else
	{
		OXTRectangle t_obj_rect;
		t_obj_rect = t_object -> getrect();
		
		OXTRectangle t_dirty_rect;
		t_dirty_rect . x = t_obj_rect . x + ((int *)p_region)[0];
		t_dirty_rect . y = t_obj_rect . y + ((int *)p_region)[1];
		t_dirty_rect . width = ((int *)p_region)[2] - ((int *)p_region)[0];
		t_dirty_rect . height = ((int *)p_region)[3] - ((int *)p_region)[1];

		// MW-2011-08-18: [[ Layers ]] Invalidate part of the object.
		static_cast<OXTControl *>(t_object) -> layer_redrawrect(t_dirty_rect);
	}
	
	return kOXTExternalErrorNone;
}

////////////////////////////////////////////////////////////////////////////////

static OXTExternalError OXTExternalWaitRun(void *unused, unsigned int p_options)
{
	OXTscreen -> wait(60.0, (p_options & kOXTExternalWaitOptionDispatching) != 0 ? True : False, True);
	return kOXTExternalErrorNone;
}

static OXTExternalError OXTExternalWaitBreak(void *unused, unsigned int p_options)
{
	// MW-2013-06-25: [[ DesktopPingWait ]] Do a 'pingwait()' on all platforms so
	//   that wait's and such work on all platforms.
	OXTscreen -> pingwait();
	return kOXTExternalErrorNone;
}

////////////////////////////////////////////////////////////////////////////////

extern OXTGFloat OXTResGetUIScale(void);

static OXTExternalError OXTExternalInterfaceQuery(OXTExternalInterfaceQueryTag op, void *r_value)
{
    
	switch(op)
	{
		case kOXTExternalInterfaceQueryViewScale:
			// IM-2014-03-14: [[ HiDPI ]] Return the inverse of the logical -> ui coords scale
			*(double *)r_value = 1.0 / OXTResGetUIScale();
			break;

		default:
			return OXTExternalInterfaceQuerySystem(op, r_value);
	}
	
	return kOXTExternalErrorNone;
}


////////////////////////////////////////////////////////////////////////////////

OXTExternalError OXTExternalLicenseCheckEdition(unsigned int p_options, unsigned int p_min_edition)
{
    OXTAutoStringRef t_key;
    
    uint32_t t_index;
    if (OXTCStringFirstIndexOf(s_current_external->GetName(), '.', t_index))
    {
        if (!OXTStringCreateWithCString(s_current_external->GetName(), &t_key))
        {
            return kOXTExternalErrorFailed;
        }
    }
    else
    {
        if (!OXTStringFormat(&t_key, "com.livecode.external.%s", s_current_external->GetName()))
        {
            return kOXTExternalErrorFailed;
        }
    }
    
    OXTNewAutoNameRef t_key_as_nameref;
    if (!OXTNameCreate(*t_key, &t_key_as_nameref))
    {
        return kOXTExternalErrorFailed;
    }
    
    OXTValueRef t_value;
    if (OXTlicenseparameters . addons != nil &&
        OXTArrayFetchValue(OXTlicenseparameters . addons, false, *t_key_as_nameref, t_value))
    {
        return kOXTExternalErrorNone;
    }
    
	unsigned int t_current_edition;
	switch(OXTlicenseparameters . license_class)
	{
		case kOXTLicenseClassNone:
			t_current_edition = kOXTExternalLicenseTypeNone;
			break;
			
		case kOXTLicenseClassCommunity:
			t_current_edition = kOXTExternalLicenseTypeCommunity;
			break;
		
        case kOXTLicenseClassCommunityPlus:
            t_current_edition = kOXTExternalLicenseTypeCommunityPlus;
            break;
            
        case kOXTLicenseClassEvaluation:
		case kOXTLicenseClassCommercial:
			t_current_edition = kOXTExternalLicenseTypeIndy;
			break;
			
		case kOXTLicenseClassProfessionalEvaluation:
		case kOXTLicenseClassProfessional:
			t_current_edition = kOXTExternalLicenseTypeBusiness;
			break;
			
		default:
			OXTUnreachableReturn(kOXTExternalErrorUnlicensed);
	}
	
	if (kOXTExternalLicenseTypeNone == p_min_edition ||
        t_current_edition < p_min_edition)
	{
		s_current_external -> SetWasLicensed(false);
		return kOXTExternalErrorUnlicensed;
	}
	
	return kOXTExternalErrorNone;
}

////////////////////////////////////////////////////////////////////////////////

OXTExternalInterface g_external_interface =
{
	kOXTExternalInterfaceVersion,

	OXTExternalEngineRunOnMainThread,

    // SN-2015-01-26: [[ Bug 14057 ]] Former ContextQuery now set as legacy.
	OXTExternalContextQueryLegacy,

	OXTExternalVariableCreate,
	OXTExternalVariableRetain,
	OXTExternalVariableRelease,
	OXTExternalVariableQuery,
	OXTExternalVariableClear,
	OXTExternalVariableExchange,
	OXTExternalVariableStore,
	OXTExternalVariableFetch,
	OXTExternalVariableAppend,
	OXTExternalVariablePrepend,
	OXTExternalVariableEdit,
	OXTExternalVariableCountKeys,
	OXTExternalVariableIterateKeys,
	OXTExternalVariableRemoveKey,
	OXTExternalVariableLookupKey,

	OXTExternalObjectResolve,
	OXTExternalObjectExists,
	OXTExternalObjectRetain,
	OXTExternalObjectRelease,
	OXTExternalObjectDispatch,
	
	OXTExternalWaitRun,
	OXTExternalWaitBreak,
	
	OXTExternalObjectGet,
	OXTExternalObjectSet,
	
	OXTExternalInterfaceQuery,
	
	OXTExternalObjectUpdate,
	
	// MW-2013-06-13: [[ ExternalsApiV5 ]] Declare the evaluate and execute methods
	//   for the outside world.
	OXTExternalContextEvaluate,
	OXTExternalContextExecute,
	
    OXTExternalContextQuery,

	// MW-2016-02-17: [[ LicenseCheck ]] Declare the check call.
	OXTExternalLicenseCheckEdition,
};

////////////////////////////////////////////////////////////////////////////////

