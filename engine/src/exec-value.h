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

#ifndef __OXT_EXEC_VALUE__
#define __OXT_EXEC_VALUE__

// A value while a script works something out: a number as it is, or a text, an
// array or data that is shared and counted.

#include "objdefs.h"

class OXTExecContext;

////////////////////////////////////////////////////////////////////////////////

enum OXTExecValueType
{
	kOXTExecValueTypeNone,
	
	kOXTExecValueTypeValueRef,
	kOXTExecValueTypeBooleanRef,
	kOXTExecValueTypeStringRef,
	kOXTExecValueTypeNameRef,
	kOXTExecValueTypeDataRef,
	kOXTExecValueTypeArrayRef,
    kOXTExecValueTypeNumberRef,
    
	kOXTExecValueTypeUInt,
	kOXTExecValueTypeInt,
    kOXTExecValueTypeBool,
    kOXTExecValueTypeDouble,
    kOXTExecValueTypeFloat,
    kOXTExecValueTypeChar,
    kOXTExecValueTypePoint,
    kOXTExecValueTypeColor,
    kOXTExecValueTypeRectangle,
};

struct OXTExecValue
{
public:
	OXTExecValue()
	{
		OXTMemoryClear(*this);
		type = kOXTExecValueTypeNone;
	}
	union
	{
		OXTValueRef valueref_value;
		OXTBooleanRef booleanref_value;
		OXTStringRef stringref_value;
		OXTNameRef nameref_value;
		OXTDataRef dataref_value;
		OXTArrayRef arrayref_value;
		OXTNumberRef numberref_value;
		
		uinteger_t uint_value;
		integer_t int_value;
		bool bool_value;
		double double_value;
		float float_value;
		char_t char_value;
		OXTPoint point_value;
		OXTColor color_value;
		OXTRectangle rectangle_value;
        intenum_t enum_value;
	};
	OXTExecValueType type;
};

// Convert the slot from_value of type from_type, to the slot to_type at
// to_type. This method releases the from_type even if a type conversion
// error occurs.
void OXTExecTypeConvertAndReleaseAlways(OXTExecContext& ctxt, OXTExecValueType from_type, void *from_value, OXTExecValueType to_type, void *to_value);
void OXTExecTypeConvertToValueRefAndReleaseAlways(OXTExecContext& ctxt, OXTExecValueType p_from_type, void *p_from_value, OXTValueRef& r_value);
void OXTExecTypeConvertFromValueRefAndReleaseAlways(OXTExecContext& ctxt, OXTValueRef p_from_value, OXTExecValueType p_to_type, void *p_to_value);
void OXTExecTypeRelease(OXTExecValue &self);
void OXTExecTypeSetValueRef(OXTExecValue &self, OXTValueRef p_value);
// OXT-Beyond: inline, as the comparisons and the compiled tier ask it of
// every value they read (it was defined in exec.cpp)
inline bool OXTExecTypeIsValueRef(OXTExecValueType p_type)
{
    return p_type > kOXTExecValueTypeNone && p_type < kOXTExecValueTypeUInt;
}
bool OXTExecTypeIsNumber(OXTExecValueType p_type);

// If the value is a number, or is text whose numeric value has already been
// worked out, return that number. Nothing is converted and nothing is cached:
// false means only that the number is not immediately to hand, not that the
// value could not be converted to one.
bool OXTExecTypeFetchKnownNumber(const OXTExecValue& p_value, real64_t& r_number);
// False if there is no memory for the copy: then r_dest is nothing
[[nodiscard]] bool OXTExecTypeCopy(const OXTExecValue &self, OXTExecValue &r_dest);

// Defined for convenience in exec-interface-field-chunk.cpp
// where the template system needs only one parameter
template<typename T>
struct vector_t
{
    T* elements;
    uindex_t count;
};

////////////////////////////////////////////////////////////////////////////////

#endif // __OXT_EXEC_VALUE__
