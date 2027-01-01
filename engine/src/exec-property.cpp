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

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "oxtstring.h"
#include "util.h"

#include "field.h"

#include "exec-context.h"
#include "exec-property.h"
#include "exec-traits.h"
#include "exec-types.h"

// Getting and setting a property by its line in a table (exec-property.h): the value that a
// script has is made into the kind that the property's function takes, and back.

////////////////////////////////////////////////////////////////////////////////

template<typename Formatter, typename Element>
static bool OXTPropertyFormatList(Formatter p_format,
                                 Element *p_list,
                                 uindex_t p_count,
                                 char_t p_delimiter,
                                 OXTStringRef &r_string)
{
    if (p_count == 0)
        return OXTStringCopy(kOXTEmptyString, r_string);

    OXTAutoListRef t_list;
    if (!OXTListCreateMutable(p_delimiter, &t_list))
        return false;

	for (uindex_t i = 0; i < p_count; ++i)
	{
		OXTAutoStringRef t_formatted;
		if (!p_format(p_list[i], &t_formatted))
			return false;
		if (!OXTListAppend(*t_list, *t_formatted))
			return false;
	}

    return OXTListCopyAsString(*t_list, r_string);
}

static bool OXTPropertyFormatUIntList(uinteger_t *p_list, uindex_t p_count, char_t p_delimiter, OXTStringRef& r_string)
{
    auto t_format =
        [](uinteger_t& x, OXTStringRef& s) { return OXTStringFormat(s, "%d", x); };
    return OXTPropertyFormatList(t_format, p_list, p_count, p_delimiter, r_string);
}

static bool OXTPropertyFormatDoubleList(double *p_list, uindex_t p_count, char_t p_delimiter, OXTStringRef& r_string)
{
    auto t_format =
        [](double& x, OXTStringRef& s) { return OXTStringFormat(s, "%f", x); };
    return OXTPropertyFormatList(t_format, p_list, p_count, p_delimiter, r_string);
}

static bool OXTPropertyFormatStringList(OXTStringRef *p_list, uindex_t p_count, char_t p_delimiter, OXTStringRef& r_string)
{
    return OXTPropertyFormatList(OXTStringCopy, p_list, p_count, p_delimiter, r_string);
}

static bool OXTPropertyFormatPointList(OXTPoint *p_list, uindex_t p_count, char_t p_delimiter, OXTStringRef& r_string)
{
	auto t_format = [](OXTPoint& p, OXTStringRef& s)
	{
		if  (p.x == MININT2 && p.y == MININT2)
		{
			s = OXTValueRetain(kOXTEmptyString);
			return s != nullptr;
		}
		else
			return OXTStringFormat(s, "%d,%d", p.x, p.y);
	};
    return OXTPropertyFormatList(t_format, p_list, p_count, p_delimiter, r_string);
}

static bool OXTPropertyParseLooseUIntList(OXTStringRef p_input, char_t p_delimiter, uindex_t& r_count, uinteger_t*& r_list)
{
    uindex_t t_length;
	t_length = OXTStringGetLength(p_input);
    
    if (t_length == 0)
    {
        r_count = 0;
        r_list = nil;
        return true;
    }
    
	OXTAutoArray<uinteger_t> t_list;
	
    bool t_success;
    t_success = true;
    
	uindex_t t_old_offset;
	t_old_offset = 0;
	uindex_t t_new_offset;
	t_new_offset = 0;
	
	while (t_success && t_old_offset <= t_length)
	{
		// PM-2015-10-13: [[ Bug 16203 ]] Replace any "empty" elements with 0 in the list, ignoring trailing delimiters
		if (!OXTStringFirstIndexOfChar(p_input, p_delimiter, t_old_offset, kOXTCompareExact, t_new_offset))
		{
			if (t_old_offset == t_length)
				break;
			t_new_offset = t_length;
		}
		
		if (t_new_offset == t_old_offset)
			t_success = t_list . Push(0);
		else
		{
			OXTAutoStringRef t_uint_string;
			uinteger_t t_d;
        
			if (t_success)
				t_success = OXTStringCopySubstring(p_input, OXTRangeMakeMinMax(t_old_offset, t_new_offset), &t_uint_string);
			
			if (t_success)
				t_success = OXTU_stoui4(*t_uint_string, t_d);
			
			if (t_success)
				t_success = t_list . Push(t_d);
		}
		
		t_old_offset = t_new_offset + 1;
	}
	
	if (t_success)
		t_list . Take(r_list, r_count);
	
	return t_success;
}

static bool OXTPropertyParseLooseDoubleList(OXTStringRef p_input, char_t p_delimiter, uindex_t& r_count, double*& r_list)
{
    uindex_t t_length;
	t_length = OXTStringGetLength(p_input);
    
    if (t_length == 0)
    {
        r_count = 0;
        r_list = nil;
        return true;
    }
    
	OXTAutoArray<double> t_list;
	
    bool t_success;
    t_success = true;
    
	uindex_t t_old_offset;
	t_old_offset = 0;
	uindex_t t_new_offset;
	t_new_offset = 0;
		
	while (t_success && t_old_offset <= t_length)
	{
		// PM-2015-10-13: [[ Bug 16203 ]] Replace any "empty" elements with 0.0 in the list, ignoring trailing delimiters
		if (!OXTStringFirstIndexOfChar(p_input, p_delimiter, t_old_offset, kOXTCompareExact, t_new_offset))
		{
			if (t_old_offset == t_length)
			break;
			t_new_offset = t_length;
		}

		if (t_new_offset == t_old_offset)
			t_success = t_list . Push(0.0);
		else
		{
			OXTAutoStringRef t_double_string;
			double t_d;
			
            if (t_success)
                t_success = OXTStringCopySubstring(p_input, OXTRangeMakeMinMax(t_old_offset, t_new_offset), &t_double_string);
            
            if (t_success)
                t_success = OXTTypeConvertStringToReal(*t_double_string, t_d);
            
            if (t_success)
                t_success = t_list . Push(t_d);
		}
		
		t_old_offset = t_new_offset + 1;
	}
	
	if (t_success)
		t_list . Take(r_list, r_count);
	
	return t_success;
}

static bool OXTPropertyParseStringList(OXTStringRef p_input, char_t p_delimiter, uindex_t& r_count, OXTStringRef*& r_list)
{
    uindex_t t_length;
	t_length = OXTStringGetLength(p_input);
    
    if (t_length == 0)
    {
        r_count = 0;
        r_list = nil;
        return true;
    }
    
	OXTAutoArray<OXTStringRef> t_list;
    
    bool t_success;
    t_success = true;
    
	uindex_t t_old_offset;
	t_old_offset = 0;
	uindex_t t_new_offset;
	t_new_offset = 0;
	
	while (t_success && t_old_offset <= t_length)
	{
		OXTStringRef t_string;
		
		if (!OXTStringFirstIndexOfChar(p_input, p_delimiter, t_old_offset, kOXTCompareExact, t_new_offset))
			t_new_offset = t_length;
        
		if (t_success)
            t_success = OXTStringCopySubstring(p_input, OXTRangeMakeMinMax(t_old_offset, t_new_offset), t_string);
		
		if (t_success)
			t_success = t_list . Push(t_string);
		
		t_old_offset = t_new_offset + 1;
	}
	
	if (t_success)
		t_list . Take(r_list, r_count);
	
	return t_success;
}

static bool OXTPropertyParsePointList(OXTStringRef p_input, char_t p_delimiter, uindex_t& r_count, OXTPoint*& r_list)
{
    uindex_t t_length;
	t_length = OXTStringGetLength(p_input);
    
    if (t_length == 0)
    {
        r_count = 0;
        r_list = nil;
        return true;
    }
    
	OXTAutoArray<OXTPoint> t_list;
    
    bool t_success;
    t_success = true;
    
	uindex_t t_old_offset;
	t_old_offset = 0;
	uindex_t t_new_offset;
	t_new_offset = 0;
	
    // AL-2014-05-19: [[ Bug 12428 ]] Don't do the loop if the next offset is after the end of the string.
	while (t_success && t_old_offset < t_length)
	{
		OXTAutoStringRef t_point_string;
        OXTPoint t_point;
		
		if (!OXTStringFirstIndexOfChar(p_input, p_delimiter, t_old_offset, kOXTCompareExact, t_new_offset))
			t_new_offset = t_length;
		
        if (t_new_offset < t_old_offset)
            break;
        
        if (t_new_offset == t_old_offset)
        {
            // Special case: we have 2 times in a row the delimiter,
            // the next point is not link to the previous one - we add a
            // {MIN,MIN} point to ensure this information is passed to the property setter
            t_point.x = MININT2;
            t_point.y = MININT2;
        }
        else
        {
            if (t_success)
                t_success = OXTStringCopySubstring(p_input, OXTRangeMakeMinMax(t_old_offset, t_new_offset), &t_point_string);
            
            if (t_success)
                OXTU_stoi2x2(*t_point_string, t_point . x, t_point . y);
        }
        
		if (t_success)
			t_success = t_list . Push(t_point);
		
		t_old_offset = t_new_offset + 1;
	}
	
	if (t_success)
		t_list . Take(r_list, r_count);
	
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: getting a property, a function for each way that a getter gives its value. It can
//   give the value itself; or it is given a pointer to where it goes, which it makes nil if there
//   is none (an optional one); or it says first whether the parts of what it was asked of have
//   different ones (a mixed one), and only if they have not, gives theirs.

// What a script gets for a value that is not there
static void OXTExecFetchNothing(OXTExecValue& r_value)
{
    r_value . stringref_value = OXTValueRetain(kOXTEmptyString);
    r_value . type = kOXTExecValueTypeStringRef;
}

static void OXTExecFetchMixed(OXTExecValue& r_value)
{
    r_value . stringref_value = OXTSTR(OXTmixedstring);
    r_value . type = kOXTExecValueTypeStringRef;
}

// r_part is the part of r_value that a value of this kind is kept in
template<typename T>
static void OXTExecFetchValue(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, T& r_part, OXTExecValue& r_value)
{
    ((void(*)(OXTExecContext&, void *, T&))prop -> getter)(ctxt, mark, r_part);
    if (!ctxt . HasError())
        r_value . type = OXTExecValueTraits<T>::type_enum;
}

template<typename T>
static void OXTExecFetchOptionalValue(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, OXTExecValue& r_value)
{
    T t_value;
    T *t_value_ptr;
    t_value_ptr = &t_value;
    ((void(*)(OXTExecContext&, void *, T*&))prop -> getter)(ctxt, mark, t_value_ptr);
    if (ctxt . HasError())
        return;

    if (t_value_ptr != nil)
        OXTExecValueTraits<T>::set(r_value, t_value);
    else
        OXTExecFetchNothing(r_value);
}

template<typename T>
static void OXTExecFetchMixedValue(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, OXTExecValue& r_value)
{
    bool t_mixed;
    T t_value;
    ((void(*)(OXTExecContext&, void *, bool&, T&))prop -> getter)(ctxt, mark, t_mixed, t_value);
    if (ctxt . HasError())
        return;

    if (t_mixed)
        OXTExecFetchMixed(r_value);
    else
        OXTExecValueTraits<T>::set(r_value, t_value);
}

template<typename T>
static void OXTExecFetchMixedOptionalValue(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, OXTExecValue& r_value)
{
    bool t_mixed;
    T t_value;
    T *t_value_ptr;
    t_value_ptr = &t_value;
    ((void(*)(OXTExecContext&, void *, bool&, T*&))prop -> getter)(ctxt, mark, t_mixed, t_value_ptr);
    if (ctxt . HasError())
        return;

    if (t_mixed)
        OXTExecFetchMixed(r_value);
    else if (t_value_ptr != nil)
        OXTExecValueTraits<T>::set(r_value, t_value);
    else
        OXTExecFetchNothing(r_value);
}

// (a text that is not there is nil, and needs no pointer to say so)
static void OXTExecFetchOptionalString(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, OXTExecValue& r_value)
{
    OXTAutoStringRef t_value;
    bool t_mixed = false;
    if (prop -> type == kOXTPropertyTypeMixedOptionalString)
        ((void(*)(OXTExecContext&, void *, bool&, OXTStringRef&))prop -> getter)(ctxt, mark, t_mixed, &t_value);
    else
        ((void(*)(OXTExecContext&, void *, OXTStringRef&))prop -> getter)(ctxt, mark, &t_value);
    if (ctxt . HasError())
        return;

    if (t_mixed)
        OXTExecFetchMixed(r_value);
    else if (*t_value != nil)
        OXTExecValueTraits<OXTStringRef>::set(r_value, OXTValueRetain(*t_value));
    else
        OXTExecFetchNothing(r_value);
}

static void OXTExecFetchArray(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, OXTExecValue& r_value)
{
    OXTAutoArrayRef t_value;
    ((void(*)(OXTExecContext&, void *, OXTArrayRef&))prop -> getter)(ctxt, mark, &t_value);
    if (ctxt . HasError())
        return;

    if (*t_value != nil)
        OXTExecValueTraits<OXTArrayRef>::set(r_value, OXTValueRetain(*t_value));
    else
        OXTExecFetchNothing(r_value);
}

static void OXTExecFetchRectangle32(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, OXTExecValue& r_value)
{
    OXTRectangle32 t_value;
    ((void(*)(OXTExecContext&, void *, OXTRectangle32&))prop -> getter)(ctxt, mark, t_value);
    if (ctxt . HasError())
        return;

    OXTAutoStringRef t_string;
    if (OXTStringFormat(&t_string, "%d,%d,%d,%d", t_value.x, t_value.y, t_value.x + t_value.width, t_value.y + t_value.height))
        OXTExecValueTraits<OXTStringRef>::set(r_value, t_string.Take());
    else
        ctxt.Throw();
}

static void OXTExecFetchTwoNumbers(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, OXTExecValue& r_value)
{
    integer_t t_value[2];
    ((void(*)(OXTExecContext&, void *, integer_t[2]))prop -> getter)(ctxt, mark, t_value);
    if (ctxt . HasError())
        return;

    OXTAutoStringRef t_string;
    OXTMust(OXTStringFormat(&t_string, "%d,%d", t_value[0], t_value[1]));
    OXTExecValueTraits<OXTStringRef>::set(r_value, OXTValueRetain(*t_string));
}

static void OXTExecFetchFourNumbers(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, OXTExecValue& r_value)
{
    integer_t t_value[4];
    ((void(*)(OXTExecContext&, void *, integer_t[4]))prop -> getter)(ctxt, mark, t_value);
    if (ctxt . HasError())
        return;

    OXTAutoStringRef t_string;
    OXTMust(OXTStringFormat(&t_string, "%d,%d,%d,%d", t_value[0], t_value[1], t_value[2], t_value[3]));
    OXTExecValueTraits<OXTStringRef>::set(r_value, OXTValueRetain(*t_string));
}

// One word of a list of them, in each of the four ways
static void OXTExecFetchEnum(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, OXTExecValue& r_value)
{
    int t_value;
    int *t_value_ptr;
    t_value_ptr = &t_value;
    bool t_mixed = false;
    switch (prop -> type)
    {
        case kOXTPropertyTypeOptionalEnum:
            ((void(*)(OXTExecContext&, void *, int*&))prop -> getter)(ctxt, mark, t_value_ptr);
            break;
        case kOXTPropertyTypeMixedEnum:
            ((void(*)(OXTExecContext&, void *, bool&, int&))prop -> getter)(ctxt, mark, t_mixed, t_value);
            break;
        case kOXTPropertyTypeMixedOptionalEnum:
            ((void(*)(OXTExecContext&, void *, bool&, int*&))prop -> getter)(ctxt, mark, t_mixed, t_value_ptr);
            break;
        default:
            ((void(*)(OXTExecContext&, void *, int&))prop -> getter)(ctxt, mark, t_value);
            break;
    }
    if (ctxt . HasError())
        return;

    if (t_mixed)
        OXTExecFetchMixed(r_value);
    else if (t_value_ptr == nil)
        OXTExecFetchNothing(r_value);
    else
        OXTExecFormatEnum(ctxt, (OXTExecEnumTypeInfo *)prop -> type_info, t_value, r_value);
}

static void OXTExecFetchSet(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, OXTExecValue& r_value)
{
    unsigned int t_value;
    ((void(*)(OXTExecContext&, void *, unsigned int&))prop -> getter)(ctxt, mark, t_value);
    if (!ctxt . HasError())
        OXTExecFormatSet(ctxt, (OXTExecSetTypeInfo *)prop -> type_info, t_value, r_value);
}

// A kind of value that says itself how it is written
static void OXTExecFetchCustom(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, OXTExecValue& r_value)
{
    OXTExecCustomTypeInfo *t_custom_info;
    t_custom_info = (OXTExecCustomTypeInfo *)(prop -> type_info);

    OXTAssert(t_custom_info -> size <= 64);

    char t_value[64];
    bool t_mixed = false;
    if (prop -> type == kOXTPropertyTypeMixedCustom)
        ((void(*)(OXTExecContext&, void *, bool&, void *))prop -> getter)(ctxt, mark, t_mixed, t_value);
    else
        ((void(*)(OXTExecContext&, void *, void *))prop -> getter)(ctxt, mark, t_value);
    if (ctxt . HasError())
        return;

    if (t_mixed)
    {
        OXTExecFetchMixed(r_value);
        return;
    }

    OXTAutoStringRef t_string;
    ((OXTExecCustomTypeFormatProc)t_custom_info -> format)(ctxt, t_value, &t_string);
    ((OXTExecCustomTypeFreeProc)t_custom_info -> free)(ctxt, t_value);
    if (!ctxt . HasError())
        OXTExecValueTraits<OXTStringRef>::set(r_value, t_string . Take());
}

// (an empty list may not have been allocated)
template<typename T>
static void OXTPropertyFreeList(T *p_list, uindex_t p_count)
{
    if (p_count > 0)
        OXTMemoryDeleteArray(p_list);
}

static void OXTPropertyFreeList(OXTStringRef *p_list, uindex_t p_count)
{
    for (uindex_t i = 0; i < p_count; ++i)
        OXTValueRelease(p_list[i]);
    if (p_count > 0)
        OXTMemoryDeleteArray(p_list);
}

template<typename T>
static void OXTExecFetchList(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, bool (*p_format)(T *, uindex_t, char_t, OXTStringRef&), char_t p_delimiter, OXTExecValue& r_value)
{
    T *t_value = nil;
    uindex_t t_count = 0;
    ((void(*)(OXTExecContext&, void *, uindex_t&, T*&))prop -> getter)(ctxt, mark, t_count, t_value);
    if (ctxt . HasError())
        return;

    if (p_format(t_value, t_count, p_delimiter, r_value . stringref_value))
        r_value . type = kOXTExecValueTypeStringRef;
    else
        ctxt . Throw();
    OXTPropertyFreeList(t_value, t_count);
}

template<typename T>
static void OXTExecFetchMixedList(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, bool (*p_format)(T *, uindex_t, char_t, OXTStringRef&), char_t p_delimiter, OXTExecValue& r_value)
{
    bool t_mixed;
    T *t_value = nil;
    uindex_t t_count = 0;
    ((void(*)(OXTExecContext&, void *, bool&, uindex_t&, T*&))prop -> getter)(ctxt, mark, t_mixed, t_count, t_value);
    if (ctxt . HasError())
        return;

    if (t_mixed)
        OXTExecFetchMixed(r_value);
    else if (p_format(t_value, t_count, p_delimiter, r_value . stringref_value))
        r_value . type = kOXTExecValueTypeStringRef;
    else
        ctxt . Throw();
    OXTPropertyFreeList(t_value, t_count);
}

static void OXTExecFetchProperList(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, OXTExecValue& r_value)
{
    OXTAutoProperListRef t_proper_list;
    ((void(*)(OXTExecContext&, void *, OXTProperListRef&))prop -> getter)(ctxt, mark, &t_proper_list);
    if (ctxt . HasError())
        return;

    OXTListRef t_list;
    OXTMust(OXTListCreateMutable(prop -> type == kOXTPropertyTypeProperLinesOfString ? '\n' : ',', t_list));
    bool t_success = true;
    uintptr_t t_iterator;
    t_iterator = 0;
    OXTValueRef t_element;
    while(t_success && OXTProperListIterate(*t_proper_list, t_iterator, t_element))
        t_success = OXTListAppend(t_list, t_element);

    if (t_success && OXTListCopyAsStringAndRelease(t_list, r_value . stringref_value))
        r_value . type = kOXTExecValueTypeStringRef;
    else
    {
        OXTValueRelease(t_list);
        ctxt . Throw();
    }
}

void OXTExecFetchProperty(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, OXTExecValue& r_value)
{
    OXTAssert(prop -> getter != nil);

    switch(prop -> type)
    {
        case kOXTPropertyTypeAny:
            OXTExecFetchValue(ctxt, prop, mark, r_value . valueref_value, r_value);
            break;
        case kOXTPropertyTypeBool:
            OXTExecFetchValue(ctxt, prop, mark, r_value . bool_value, r_value);
            break;
        case kOXTPropertyTypeInt16:
        case kOXTPropertyTypeInt32:
            OXTExecFetchValue(ctxt, prop, mark, r_value . int_value, r_value);
            break;
        case kOXTPropertyTypeUInt8:
        case kOXTPropertyTypeUInt16:
        case kOXTPropertyTypeUInt32:
            OXTExecFetchValue(ctxt, prop, mark, r_value . uint_value, r_value);
            break;
        case kOXTPropertyTypeDouble:
            OXTExecFetchValue(ctxt, prop, mark, r_value . double_value, r_value);
            break;
        case kOXTPropertyTypeChar:
            OXTExecFetchValue(ctxt, prop, mark, r_value . char_value, r_value);
            break;
        case kOXTPropertyTypeString:
            OXTExecFetchValue(ctxt, prop, mark, r_value . stringref_value, r_value);
            if (!ctxt . HasError() && r_value . stringref_value == nil)
                OXTExecFetchNothing(r_value);
            break;
        case kOXTPropertyTypeBinaryString:
            OXTExecFetchValue(ctxt, prop, mark, r_value . dataref_value, r_value);
            break;
        case kOXTPropertyTypeName:
            OXTExecFetchValue(ctxt, prop, mark, r_value . nameref_value, r_value);
            break;
        case kOXTPropertyTypeColor:
            OXTExecFetchValue(ctxt, prop, mark, r_value . color_value, r_value);
            break;
        case kOXTPropertyTypeRectangle:
            OXTExecFetchValue(ctxt, prop, mark, r_value . rectangle_value, r_value);
            break;
        case kOXTPropertyTypeRectangle32:
            OXTExecFetchRectangle32(ctxt, prop, mark, r_value);
            break;
        case kOXTPropertyTypePoint:
            OXTExecFetchValue(ctxt, prop, mark, r_value . point_value, r_value);
            break;
        case kOXTPropertyTypeInt16X2:
        case kOXTPropertyTypeInt32X2:
            OXTExecFetchTwoNumbers(ctxt, prop, mark, r_value);
            break;
        case kOXTPropertyTypeInt16X4:
        case kOXTPropertyTypeInt32X4:
            OXTExecFetchFourNumbers(ctxt, prop, mark, r_value);
            break;
        case kOXTPropertyTypeArray:
            OXTExecFetchArray(ctxt, prop, mark, r_value);
            break;
        case kOXTPropertyTypeEnum:
        case kOXTPropertyTypeOptionalEnum:
        case kOXTPropertyTypeMixedEnum:
        case kOXTPropertyTypeMixedOptionalEnum:
            OXTExecFetchEnum(ctxt, prop, mark, r_value);
            break;
        case kOXTPropertyTypeSet:
            OXTExecFetchSet(ctxt, prop, mark, r_value);
            break;
        case kOXTPropertyTypeCustom:
        case kOXTPropertyTypeMixedCustom:
            OXTExecFetchCustom(ctxt, prop, mark, r_value);
            break;
        case kOXTPropertyTypeRecord:
            ((void(*)(OXTExecContext&, void *, OXTExecValue&))prop -> getter)(ctxt, mark, r_value);
            break;

        case kOXTPropertyTypeOptionalBool:
            OXTExecFetchOptionalValue<bool>(ctxt, prop, mark, r_value);
            break;
        case kOXTPropertyTypeOptionalInt16:
            OXTExecFetchOptionalValue<integer_t>(ctxt, prop, mark, r_value);
            break;
        case kOXTPropertyTypeOptionalUInt8:
        case kOXTPropertyTypeOptionalUInt16:
        case kOXTPropertyTypeOptionalUInt32:
            OXTExecFetchOptionalValue<uinteger_t>(ctxt, prop, mark, r_value);
            break;
        case kOXTPropertyTypeOptionalDouble:
            OXTExecFetchOptionalValue<double>(ctxt, prop, mark, r_value);
            break;
        case kOXTPropertyTypeOptionalPoint:
            OXTExecFetchOptionalValue<OXTPoint>(ctxt, prop, mark, r_value);
            break;
        case kOXTPropertyTypeOptionalRectangle:
            OXTExecFetchOptionalValue<OXTRectangle>(ctxt, prop, mark, r_value);
            break;
        case kOXTPropertyTypeOptionalColor:
            OXTExecFetchOptionalValue<OXTColor>(ctxt, prop, mark, r_value);
            break;
        case kOXTPropertyTypeOptionalString:
        case kOXTPropertyTypeMixedOptionalString:
            OXTExecFetchOptionalString(ctxt, prop, mark, r_value);
            break;

        case kOXTPropertyTypeMixedBool:
            OXTExecFetchMixedValue<bool>(ctxt, prop, mark, r_value);
            break;
        case kOXTPropertyTypeMixedUInt8:
        case kOXTPropertyTypeMixedUInt16:
        case kOXTPropertyTypeMixedUInt32:
            OXTExecFetchMixedValue<uinteger_t>(ctxt, prop, mark, r_value);
            break;
        // PM-2016-05-18: [[ Bug 17666 ]] Handle case of kOXTPropertyTypeMixedInt16
        case kOXTPropertyTypeMixedInt16:
            OXTExecFetchMixedValue<integer_t>(ctxt, prop, mark, r_value);
            break;
        case kOXTPropertyTypeMixedOptionalBool:
            OXTExecFetchMixedOptionalValue<bool>(ctxt, prop, mark, r_value);
            break;
        case kOXTPropertyTypeMixedOptionalInt16:
        case kOXTPropertyTypeMixedOptionalInt32:
            OXTExecFetchMixedOptionalValue<integer_t>(ctxt, prop, mark, r_value);
            break;
        case kOXTPropertyTypeMixedOptionalUInt8:
        case kOXTPropertyTypeMixedOptionalUInt16:
        case kOXTPropertyTypeMixedOptionalUInt32:
            OXTExecFetchMixedOptionalValue<uinteger_t>(ctxt, prop, mark, r_value);
            break;

        case kOXTPropertyTypeLinesOfString:
        case kOXTPropertyTypeItemsOfString:
            OXTExecFetchList(ctxt, prop, mark, OXTPropertyFormatStringList, '\n', r_value);
            break;
        case kOXTPropertyTypeLinesOfLooseUInt:
            OXTExecFetchList(ctxt, prop, mark, OXTPropertyFormatUIntList, '\n', r_value);
            break;
        case kOXTPropertyTypeItemsOfLooseUInt:
            OXTExecFetchList(ctxt, prop, mark, OXTPropertyFormatUIntList, ',', r_value);
            break;
        case kOXTPropertyTypeLinesOfLooseDouble:
            OXTExecFetchList(ctxt, prop, mark, OXTPropertyFormatDoubleList, '\n', r_value);
            break;
        case kOXTPropertyTypeLinesOfPoint:
        case kOXTPropertyTypeLegacyPoints:
            OXTExecFetchList(ctxt, prop, mark, OXTPropertyFormatPointList, '\n', r_value);
            break;
        case kOXTPropertyTypeMixedItemsOfString:
            OXTExecFetchMixedList(ctxt, prop, mark, OXTPropertyFormatStringList, ',', r_value);
            break;
        case kOXTPropertyTypeMixedLinesOfLooseUInt:
            OXTExecFetchMixedList(ctxt, prop, mark, OXTPropertyFormatUIntList, '\n', r_value);
            break;
        case kOXTPropertyTypeMixedItemsOfLooseUInt:
            OXTExecFetchMixedList(ctxt, prop, mark, OXTPropertyFormatUIntList, ',', r_value);
            break;
        case kOXTPropertyTypeProperItemsOfString:
        case kOXTPropertyTypeProperLinesOfString:
            OXTExecFetchProperList(ctxt, prop, mark, r_value);
            break;

        default:
            ctxt . Unimplemented();
            break;
    }
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: setting a property, a function for each way that a setter takes its value. A
//   setter can send a message, and is on the stack then with what called it: that has to take
//   as little of it as it can (OXT_NOT_DURING_CALLS, exec-context.h), so the value of the
//   script is handed on and not copied.

template<typename T>
static void OXTExecConvertTo(OXTExecContext& ctxt, OXTExecValue& x_value, T& r_value)
{
    OXTExecTypeConvertAndReleaseAlways(ctxt, x_value . type, &x_value, OXTExecValueTraits<T>::type_enum, &r_value);
}

// OXT-Beyond: this error comes first also for a value that is no number. r_value is not set
//   then, and whether the script got the error was decided by what was in memory there: by the
//   compiler, on 64-bit Windows.
template<typename T>
static void OXTExecConvertToNumberFrom(OXTExecContext& ctxt, OXTExecValue& x_value, T p_least, T p_most, T& r_value)
{
    OXTExecConvertTo(ctxt, x_value, r_value);
    if (ctxt . HasError() || r_value < p_least || r_value > p_most)
        ctxt . LegacyThrow(EE_PROPERTY_NAN);
}

template<typename T>
static void OXTExecStoreValue(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, OXTExecValue& x_value)
{
    T t_value;
    OXTExecConvertTo(ctxt, x_value, t_value);
    if (!ctxt . HasError())
        ((void(*)(OXTExecContext&, void *, T))prop -> setter)(ctxt, mark, t_value);
}

template<typename T>
static void OXTExecStoreNumberFrom(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, T p_least, T p_most, OXTExecValue& x_value)
{
    T t_value;
    OXTExecConvertToNumberFrom(ctxt, x_value, p_least, p_most, t_value);
    if (!ctxt . HasError())
        ((void(*)(OXTExecContext&, void *, T))prop -> setter)(ctxt, mark, t_value);
}

// A text, a name, bytes or an array
template<typename T>
static void OXTExecStoreReference(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, OXTExecValue& x_value)
{
    OXTAutoValueRefBase<T> t_value;
    OXTExecConvertTo(ctxt, x_value, &t_value);
    if (!ctxt . HasError())
        ((void(*)(OXTExecContext&, void *, T))prop -> setter)(ctxt, mark, *t_value);
}

static bool OXTExecValueIsNothing(const OXTExecValue& p_value)
{
    return p_value . type == kOXTExecValueTypeValueRef && OXTValueIsEmpty(p_value . valueref_value);
}

// The setter gets a pointer to the value, and nil for empty
template<typename T>
static void OXTExecStoreOptionalValue(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, OXTExecValue& x_value)
{
    T t_value;
    T *t_value_ptr = nil;
    if (!OXTExecValueIsNothing(x_value))
    {
        t_value_ptr = &t_value;
        OXTExecConvertTo(ctxt, x_value, t_value);
    }

    if (!ctxt . HasError())
        ((void(*)(OXTExecContext&, void *, T*))prop -> setter)(ctxt, mark, t_value_ptr);
}

template<typename T>
static void OXTExecStoreOptionalNumberFrom(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, T p_least, T p_most, OXTExecValue& x_value)
{
    T t_value;
    T *t_value_ptr = nil;
    if (!OXTExecValueIsNothing(x_value))
    {
        t_value_ptr = &t_value;
        OXTExecConvertToNumberFrom(ctxt, x_value, p_least, p_most, t_value);
    }

    if (!ctxt . HasError())
        ((void(*)(OXTExecContext&, void *, T*))prop -> setter)(ctxt, mark, t_value_ptr);
}

// (No property that a script can set has this type now.)
static OXT_NOT_DURING_CALLS void OXTExecStoreRectangle32(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, OXTExecValue& x_value)
{
    int4 a, b, c, d;
    OXTAutoStringRef t_value;
    OXTExecConvertTo(ctxt, x_value, &t_value);
    if (!OXTU_stoi4x4(*t_value, a, b, c, d))
        ctxt . LegacyThrow(EE_PROPERTY_NOTAINTQUAD);
    if (!ctxt . HasError())
    {
        OXTRectangle32 t_rect;
        t_rect.x = a;
        t_rect.y = b;
        t_rect.width = c - a;
        t_rect.height = d - b;
        ((void(*)(OXTExecContext&, void *, OXTRectangle32))prop -> setter)(ctxt, mark, t_rect);
    }
}

static void OXTExecStoreTwoNumbers(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, OXTExecValue& x_value)
{
    int2 a, b;
    OXTAutoStringRef t_value;
    OXTExecConvertTo(ctxt, x_value, &t_value);
    if (!OXTU_stoi2x2(*t_value, a, b))
        ctxt . LegacyThrow(EE_PROPERTY_NOTAINTPAIR);
    if (!ctxt . HasError())
    {
        integer_t t_numbers[2] = { a, b };
        ((void(*)(OXTExecContext&, void *, integer_t[2]))prop -> setter)(ctxt, mark, t_numbers);
    }
}

// (int2 or int4: what each of the numbers has to fit in)
template<typename T>
static void OXTExecStoreFourNumbers(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, bool (*p_parse)(OXTStringRef, T&, T&, T&, T&), OXTExecValue& x_value)
{
    T a, b, c, d;
    OXTAutoStringRef t_value;
    OXTExecConvertTo(ctxt, x_value, &t_value);
    if (!p_parse(*t_value, a, b, c, d))
        ctxt . LegacyThrow(EE_PROPERTY_NOTAINTQUAD);
    if (!ctxt . HasError())
    {
        integer_t t_numbers[4] = { a, b, c, d };
        ((void(*)(OXTExecContext&, void *, integer_t[4]))prop -> setter)(ctxt, mark, t_numbers);
    }
}

static void OXTExecStoreEnum(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, OXTExecValue& x_value)
{
    intenum_t t_value;
    OXTExecParseEnum(ctxt, (OXTExecEnumTypeInfo *)prop -> type_info, x_value, t_value);
    if (!ctxt . HasError())
        ((void(*)(OXTExecContext&, void *, int))prop -> setter)(ctxt, mark, t_value);
}

static void OXTExecStoreOptionalEnum(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, OXTExecValue& x_value)
{
    intenum_t t_value;
    intenum_t *t_value_ptr = nil;
    if (!OXTExecValueIsNothing(x_value))
    {
        t_value_ptr = &t_value;
        OXTExecParseEnum(ctxt, (OXTExecEnumTypeInfo *)prop -> type_info, x_value, t_value);
    }

    if (!ctxt . HasError())
        ((void(*)(OXTExecContext&, void *, int*))prop -> setter)(ctxt, mark, t_value_ptr);
}

static void OXTExecStoreSet(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, OXTExecValue& x_value)
{
    intset_t t_value;
    OXTExecParseSet(ctxt, (OXTExecSetTypeInfo *)prop -> type_info, x_value, t_value);
    ((void(*)(OXTExecContext&, void *, unsigned int))prop -> setter)(ctxt, mark, t_value);
}

static void OXTExecStoreCustom(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, OXTExecValue& x_value)
{
    OXTExecCustomTypeInfo *t_custom_info;
    t_custom_info = (OXTExecCustomTypeInfo *)(prop -> type_info);

    OXTAssert(t_custom_info -> size <= 64);

    OXTAutoStringRef t_input_value;
    OXTExecConvertTo(ctxt, x_value, &t_input_value);

    char t_value[64];
    ((OXTExecCustomTypeParseProc)t_custom_info -> parse)(ctxt, *t_input_value, t_value);
    if (!ctxt . HasError())
    {
        ((void(*)(OXTExecContext&, void *, void *))prop -> setter)(ctxt, mark, t_value);
        ((OXTExecCustomTypeFreeProc)t_custom_info -> free)(ctxt, t_value);
    }
}

template<typename T>
static void OXTExecStoreList(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, bool (*p_parse)(OXTStringRef, char_t, uindex_t&, T*&), char_t p_delimiter, Exec_errors p_error, OXTExecValue& x_value)
{
    OXTAutoStringRef t_input;
    T *t_value = nil;
    uindex_t t_count = 0;
    OXTExecConvertTo(ctxt, x_value, &t_input);
    if (!p_parse(*t_input, p_delimiter, t_count, t_value))
        ctxt . LegacyThrow(p_error);

    if (!ctxt . HasError())
        ((void(*)(OXTExecContext&, void *, uindex_t, T*))prop -> setter)(ctxt, mark, t_count, t_value);

    OXTPropertyFreeList(t_value, t_count);
}

static void OXTExecStoreLegacyPoints(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, OXTExecValue& x_value)
{
    OXTAutoStringRef t_input;
    OXTExecConvertTo(ctxt, x_value, &t_input);
    if (ctxt . HasError())
        return;

    OXTPoint *t_value = nil;
    uindex_t t_count = 0;
    OXTU_parsepoints(t_value, t_count, *t_input);
    ((void(*)(OXTExecContext&, void *, uindex_t, OXTPoint*))prop -> setter)(ctxt, mark, t_count, t_value);
    OXTMemoryDeleteArray(t_value);
}

void OXTExecStoreProperty(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, OXTExecValue p_value)
{
    OXTAssert(prop -> setter != nil);

    switch(prop -> type)
    {
        case kOXTPropertyTypeAny:
        {
            // (the setter is called after an error too)
            OXTAutoValueRef t_value;
            OXTExecConvertTo(ctxt, p_value, &t_value);
            ((void(*)(OXTExecContext&, void *, OXTValueRef))prop -> setter)(ctxt, mark, *t_value);
        }
            break;
        case kOXTPropertyTypeBool:
        case kOXTPropertyTypeMixedBool:
            OXTExecStoreValue<bool>(ctxt, prop, mark, p_value);
            break;
        case kOXTPropertyTypeInt16:
        case kOXTPropertyTypeMixedInt16:
            OXTExecStoreNumberFrom<integer_t>(ctxt, prop, mark, -32768, 32767, p_value);
            break;
        case kOXTPropertyTypeInt32:
            OXTExecStoreValue<integer_t>(ctxt, prop, mark, p_value);
            break;
        case kOXTPropertyTypeUInt16:
        case kOXTPropertyTypeMixedUInt16:
            OXTExecStoreNumberFrom<uinteger_t>(ctxt, prop, mark, 0, 65535, p_value);
            break;
        case kOXTPropertyTypeUInt32:
            OXTExecStoreValue<uinteger_t>(ctxt, prop, mark, p_value);
            break;
        case kOXTPropertyTypeDouble:
            OXTExecStoreValue<double>(ctxt, prop, mark, p_value);
            break;
        case kOXTPropertyTypeChar:
            OXTExecStoreValue<char_t>(ctxt, prop, mark, p_value);
            break;
        case kOXTPropertyTypeString:
        case kOXTPropertyTypeOptionalString:
        case kOXTPropertyTypeMixedOptionalString:
            OXTExecStoreReference<OXTStringRef>(ctxt, prop, mark, p_value);
            break;
        case kOXTPropertyTypeBinaryString:
            OXTExecStoreReference<OXTDataRef>(ctxt, prop, mark, p_value);
            break;
        case kOXTPropertyTypeName:
            OXTExecStoreReference<OXTNameRef>(ctxt, prop, mark, p_value);
            break;
        case kOXTPropertyTypeArray:
            OXTExecStoreReference<OXTArrayRef>(ctxt, prop, mark, p_value);
            break;
        case kOXTPropertyTypeColor:
            OXTExecStoreValue<OXTColor>(ctxt, prop, mark, p_value);
            break;
        case kOXTPropertyTypeRectangle:
            OXTExecStoreValue<OXTRectangle>(ctxt, prop, mark, p_value);
            break;
        case kOXTPropertyTypeRectangle32:
            OXTExecStoreRectangle32(ctxt, prop, mark, p_value);
            break;
        case kOXTPropertyTypePoint:
            OXTExecStoreValue<OXTPoint>(ctxt, prop, mark, p_value);
            break;
        case kOXTPropertyTypeInt16X2:
            OXTExecStoreTwoNumbers(ctxt, prop, mark, p_value);
            break;
        case kOXTPropertyTypeInt16X4:
            OXTExecStoreFourNumbers<int2>(ctxt, prop, mark, OXTU_stoi2x4, p_value);
            break;
        case kOXTPropertyTypeInt32X4:
            OXTExecStoreFourNumbers<int4>(ctxt, prop, mark, OXTU_stoi4x4, p_value);
            break;
        case kOXTPropertyTypeEnum:
        case kOXTPropertyTypeMixedEnum:
            OXTExecStoreEnum(ctxt, prop, mark, p_value);
            break;
        case kOXTPropertyTypeOptionalEnum:
        case kOXTPropertyTypeMixedOptionalEnum:
            OXTExecStoreOptionalEnum(ctxt, prop, mark, p_value);
            break;
        case kOXTPropertyTypeSet:
            OXTExecStoreSet(ctxt, prop, mark, p_value);
            break;
        case kOXTPropertyTypeCustom:
        case kOXTPropertyTypeMixedCustom:
            OXTExecStoreCustom(ctxt, prop, mark, p_value);
            break;
        case kOXTPropertyTypeRecord:
            ((void(*)(OXTExecContext&, void *, OXTExecValue))prop -> setter)(ctxt, mark, p_value);
            break;

        case kOXTPropertyTypeOptionalBool:
        case kOXTPropertyTypeMixedOptionalBool:
            OXTExecStoreOptionalValue<bool>(ctxt, prop, mark, p_value);
            break;
        case kOXTPropertyTypeOptionalUInt8:
        case kOXTPropertyTypeMixedOptionalUInt8:
            OXTExecStoreOptionalNumberFrom<uinteger_t>(ctxt, prop, mark, 0, 255, p_value);
            break;
        case kOXTPropertyTypeOptionalInt16:
        case kOXTPropertyTypeMixedOptionalInt16:
            OXTExecStoreOptionalNumberFrom<integer_t>(ctxt, prop, mark, -32768, 32767, p_value);
            break;
        case kOXTPropertyTypeOptionalUInt16:
        case kOXTPropertyTypeMixedOptionalUInt16:
            OXTExecStoreOptionalNumberFrom<uinteger_t>(ctxt, prop, mark, 0, 65535, p_value);
            break;
        case kOXTPropertyTypeOptionalUInt32:
        case kOXTPropertyTypeMixedOptionalUInt32:
            OXTExecStoreOptionalValue<uinteger_t>(ctxt, prop, mark, p_value);
            break;
        case kOXTPropertyTypeOptionalDouble:
            OXTExecStoreOptionalValue<double>(ctxt, prop, mark, p_value);
            break;
        case kOXTPropertyTypeOptionalPoint:
            OXTExecStoreOptionalValue<OXTPoint>(ctxt, prop, mark, p_value);
            break;
        case kOXTPropertyTypeOptionalRectangle:
            OXTExecStoreOptionalValue<OXTRectangle>(ctxt, prop, mark, p_value);
            break;
        case kOXTPropertyTypeOptionalColor:
            OXTExecStoreOptionalValue<OXTColor>(ctxt, prop, mark, p_value);
            break;

        case kOXTPropertyTypeLinesOfString:
            OXTExecStoreList(ctxt, prop, mark, OXTPropertyParseStringList, '\n', EE_PROPERTY_NAS, p_value);
            break;
        case kOXTPropertyTypeItemsOfString:
        case kOXTPropertyTypeMixedItemsOfString:
            OXTExecStoreList(ctxt, prop, mark, OXTPropertyParseStringList, ',', EE_PROPERTY_NAS, p_value);
            break;
        case kOXTPropertyTypeLinesOfLooseUInt:
            OXTExecStoreList(ctxt, prop, mark, OXTPropertyParseLooseUIntList, '\n', EE_PROPERTY_NAN, p_value);
            break;
        case kOXTPropertyTypeItemsOfLooseUInt:
        // AL-2014-09-24: [[ Bug 13529 ]] Handle mixed items of uint case
        case kOXTPropertyTypeMixedItemsOfLooseUInt:
            OXTExecStoreList(ctxt, prop, mark, OXTPropertyParseLooseUIntList, ',', EE_PROPERTY_NAN, p_value);
            break;
        case kOXTPropertyTypeLinesOfLooseDouble:
            OXTExecStoreList(ctxt, prop, mark, OXTPropertyParseLooseDoubleList, '\n', EE_PROPERTY_NAN, p_value);
            break;
        case kOXTPropertyTypeLinesOfPoint:
            OXTExecStoreList(ctxt, prop, mark, OXTPropertyParsePointList, '\n', EE_PROPERTY_NAS, p_value);
            break;
        case kOXTPropertyTypeLegacyPoints:
            OXTExecStoreLegacyPoints(ctxt, prop, mark, p_value);
            break;

        default:
            ctxt . Unimplemented();
            break;
    }
}

////////////////////////////////////////////////////////////////////////////////

