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

#ifndef __MC_EXEC_VALUE__
#define __MC_EXEC_VALUE__

// A value while a script works something out: a number as it is, or a text, an
// array or data that is shared and counted.

#include "objdefs.h"

class MCExecContext;

////////////////////////////////////////////////////////////////////////////////

enum MCExecValueType
{
	kMCExecValueTypeNone,
	
	kMCExecValueTypeValueRef,
	kMCExecValueTypeBooleanRef,
	kMCExecValueTypeStringRef,
	kMCExecValueTypeNameRef,
	kMCExecValueTypeDataRef,
	kMCExecValueTypeArrayRef,
    kMCExecValueTypeNumberRef,
    
	kMCExecValueTypeUInt,
	kMCExecValueTypeInt,
    kMCExecValueTypeBool,
    kMCExecValueTypeDouble,
    kMCExecValueTypeFloat,
    kMCExecValueTypeChar,
    kMCExecValueTypePoint,
    kMCExecValueTypeColor,
    kMCExecValueTypeRectangle,
};

struct MCExecValue
{
public:
	MCExecValue()
	{
		MCMemoryClear(*this);
		type = kMCExecValueTypeNone;
	}
	union
	{
		MCValueRef valueref_value;
		MCBooleanRef booleanref_value;
		MCStringRef stringref_value;
		MCNameRef nameref_value;
		MCDataRef dataref_value;
		MCArrayRef arrayref_value;
		MCNumberRef numberref_value;
		
		uinteger_t uint_value;
		integer_t int_value;
		bool bool_value;
		double double_value;
		float float_value;
		char_t char_value;
		MCPoint point_value;
		MCColor color_value;
		MCRectangle rectangle_value;
        intenum_t enum_value;
	};
	MCExecValueType type;
};

// Convert the slot from_value of type from_type, to the slot to_type at
// to_type. This method releases the from_type even if a type conversion
// error occurs.
void MCExecTypeConvertAndReleaseAlways(MCExecContext& ctxt, MCExecValueType from_type, void *from_value, MCExecValueType to_type, void *to_value);
void MCExecTypeConvertToValueRefAndReleaseAlways(MCExecContext& ctxt, MCExecValueType p_from_type, void *p_from_value, MCValueRef& r_value);
void MCExecTypeConvertFromValueRefAndReleaseAlways(MCExecContext& ctxt, MCValueRef p_from_value, MCExecValueType p_to_type, void *p_to_value);
void MCExecTypeRelease(MCExecValue &self);
void MCExecTypeSetValueRef(MCExecValue &self, MCValueRef p_value);
// OXT-Beyond: inline, as the comparisons and the compiled tier ask it of
// every value they read (it was defined in exec.cpp)
inline bool MCExecTypeIsValueRef(MCExecValueType p_type)
{
    return p_type > kMCExecValueTypeNone && p_type < kMCExecValueTypeUInt;
}
bool MCExecTypeIsNumber(MCExecValueType p_type);

// If the value is a number, or is text whose numeric value has already been
// worked out, return that number. Nothing is converted and nothing is cached:
// false means only that the number is not immediately to hand, not that the
// value could not be converted to one.
bool MCExecTypeFetchKnownNumber(const MCExecValue& p_value, real64_t& r_number);
void MCExecTypeCopy(const MCExecValue &self, MCExecValue &r_dest);

// Defined for convenience in exec-interface-field-chunk.cpp
// where the template system needs only one parameter
template<typename T>
struct vector_t
{
    T* elements;
    uindex_t count;
};

////////////////////////////////////////////////////////////////////////////////

#endif // __MC_EXEC_VALUE__
