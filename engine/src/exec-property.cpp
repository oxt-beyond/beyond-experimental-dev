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

void OXTExecFetchProperty(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, OXTExecValue& r_value)
{
    OXTAssert(prop -> getter != nil);
    
    switch(prop -> type)
    {
        case kOXTPropertyTypeAny:
        {
            ((void(*)(OXTExecContext&, void *, OXTValueRef&))prop -> getter)(ctxt, mark, r_value . valueref_value);
            if (!ctxt . HasError())
            {
                r_value . type = kOXTExecValueTypeValueRef;
            }
        }
            break;
            
        case kOXTPropertyTypeBool:
        {
            ((void(*)(OXTExecContext&, void *, bool&))prop -> getter)(ctxt, mark, r_value . bool_value);
            if (!ctxt . HasError())
            {
                r_value . type = kOXTExecValueTypeBool;
            }
        }
            break;
            
        case kOXTPropertyTypeInt16:
        case kOXTPropertyTypeInt32:
        {
            ((void(*)(OXTExecContext&, void *, integer_t&))prop -> getter)(ctxt, mark, r_value . int_value);
            if (!ctxt . HasError())
            {
                r_value . type = kOXTExecValueTypeInt;
            }
        }
            break;
            
        case kOXTPropertyTypeUInt8:
        case kOXTPropertyTypeUInt16:
        case kOXTPropertyTypeUInt32:
        {
            ((void(*)(OXTExecContext&, void *, uinteger_t&))prop -> getter)(ctxt, mark, r_value . uint_value);
            if (!ctxt . HasError())
            {
                r_value . type = kOXTExecValueTypeUInt;
            }
        }
            break;
            
        case kOXTPropertyTypeDouble:
        {
            ((void(*)(OXTExecContext&, void *, double&))prop -> getter)(ctxt, mark, r_value . double_value);
            if (!ctxt . HasError())
            {
                r_value . type = kOXTExecValueTypeDouble;
            }
        }
            break;
            
        case kOXTPropertyTypeChar:
        {
            ((void(*)(OXTExecContext&, void *, char_t&))prop -> getter)(ctxt, mark, r_value . char_value);
            if (!ctxt . HasError())
            {
                r_value . type = kOXTExecValueTypeChar;
            }
        }
            break;
            
        case kOXTPropertyTypeString:
        {
            ((void(*)(OXTExecContext&, void *, OXTStringRef&))prop -> getter)(ctxt, mark, r_value . stringref_value);
            if (!ctxt . HasError())
            {
                r_value . type = kOXTExecValueTypeStringRef;
                if (r_value . stringref_value == nil)
                    r_value . stringref_value = OXTValueRetain(kOXTEmptyString);
            }
        }
            break;
            
        case kOXTPropertyTypeBinaryString:
        {
            ((void(*)(OXTExecContext&, void *, OXTDataRef&))prop -> getter)(ctxt, mark, r_value . dataref_value);
            if (!ctxt . HasError())
            {
                r_value . type = kOXTExecValueTypeDataRef;
            }
        }
            break;
            
        case kOXTPropertyTypeName:
        {
            ((void(*)(OXTExecContext&, void *, OXTNameRef&))prop->getter)(ctxt, mark, r_value . nameref_value);
            if (!ctxt.HasError())
            {
                r_value . type = kOXTExecValueTypeNameRef;
            }
        }
        break;
            
        case kOXTPropertyTypeColor:
        {
            ((void(*)(OXTExecContext&, void *, OXTColor&))prop -> getter)(ctxt, mark, r_value . color_value);
            if (!ctxt . HasError())
            {
                r_value . type = kOXTExecValueTypeColor;
            }
        }
            break;
            
        case kOXTPropertyTypeRectangle:
        {
            ((void(*)(OXTExecContext&, void *, OXTRectangle&))prop -> getter)(ctxt, mark, r_value . rectangle_value);
            if (!ctxt . HasError())
            {
                r_value . type = kOXTExecValueTypeRectangle;
            }
        }
            break;
        
        case kOXTPropertyTypeRectangle32:
        {
            OXTRectangle32 t_value;
            ((void(*)(OXTExecContext&, void *, OXTRectangle32&))prop -> getter)(ctxt, mark, t_value);
            
            OXTAutoStringRef t_string;
            if (!ctxt . HasError())
            {
                if (OXTStringFormat(&t_string, "%d,%d,%d,%d", t_value.x, t_value.y, t_value.x + t_value.width, t_value.y + t_value.height))
                {
                    r_value . stringref_value = t_string.Take();
                    r_value . type = kOXTExecValueTypeStringRef;
                }
                else
                {
                    ctxt.Throw();
                }
            }
        }
        break;
            
        case kOXTPropertyTypePoint:
        {
            ((void(*)(OXTExecContext&, void *, OXTPoint&))prop -> getter)(ctxt, mark, r_value . point_value);
            if (!ctxt . HasError())
            {
                r_value . type = kOXTExecValueTypePoint;
            }
        }
            break;
            
        case kOXTPropertyTypeInt16X2:
        {
            integer_t t_value[2];
            ((void(*)(OXTExecContext&, void *, integer_t[2]))prop -> getter)(ctxt, mark, t_value);
            
            OXTAutoStringRef t_string;
            if (!ctxt . HasError())
            {
                OXTMust(OXTStringFormat(&t_string, "%d,%d", t_value[0], t_value[1]));
                r_value . stringref_value = OXTValueRetain(*t_string);
                r_value . type = kOXTExecValueTypeStringRef;
            }
        }
            break;
            
        case kOXTPropertyTypeInt16X4:
        case kOXTPropertyTypeInt32X4:
        {
            integer_t t_value[4];
            ((void(*)(OXTExecContext&, void *, integer_t[4]))prop -> getter)(ctxt, mark, t_value);
            
            OXTAutoStringRef t_string;
            if (!ctxt . HasError())
            {
                OXTMust(OXTStringFormat(&t_string, "%d,%d,%d,%d", t_value[0], t_value[1], t_value[2], t_value[3]));
                r_value . stringref_value = OXTValueRetain(*t_string);
                r_value . type = kOXTExecValueTypeStringRef;
            }
        }
            break;
            
        case kOXTPropertyTypeArray:
        {
            OXTAutoArrayRef t_value;
            ((void(*)(OXTExecContext&, void *, OXTArrayRef&))prop -> getter)(ctxt, mark, &t_value);
            if (!ctxt . HasError())
            {
                if (*t_value != nil)
                {
                    r_value . arrayref_value = OXTValueRetain(*t_value);
                    r_value . type = kOXTExecValueTypeArrayRef;
                }
                else
                {
                    r_value . stringref_value = OXTValueRetain(kOXTEmptyString);
                    r_value . type = kOXTExecValueTypeStringRef;
                }
            }
        }
            break;
            
        case kOXTPropertyTypeEnum:
        {
            int t_value;
            ((void(*)(OXTExecContext&, void *, int&))prop -> getter)(ctxt, mark, t_value);
            if (!ctxt . HasError())
            {
                OXTExecEnumTypeInfo *t_enum_info;
                t_enum_info = (OXTExecEnumTypeInfo *)(prop -> type_info);
                OXTExecFormatEnum(ctxt, t_enum_info, t_value, r_value);
            }
        }
            break;
            
        case kOXTPropertyTypeOptionalEnum:
        {
            int t_value;
            int *t_value_ptr;
            t_value_ptr = &t_value;
            ((void(*)(OXTExecContext&, void *, int*&))prop -> getter)(ctxt, mark, t_value_ptr);
            if (!ctxt . HasError())
            {
                if (t_value_ptr == nil)
                {
                    r_value . stringref_value = OXTValueRetain(kOXTEmptyString);
                    r_value . type = kOXTExecValueTypeStringRef;
                }
                else
                {
                    OXTExecEnumTypeInfo *t_enum_info;
                    t_enum_info = (OXTExecEnumTypeInfo *)(prop -> type_info);
                    OXTExecFormatEnum(ctxt, t_enum_info, t_value, r_value);
                }
            }
        }
            break;
            
        case kOXTPropertyTypeSet:
        {
            unsigned int t_value;
            ((void(*)(OXTExecContext&, void *, unsigned int&))prop -> getter)(ctxt, mark, t_value);
            if (!ctxt . HasError())
            {
                OXTExecSetTypeInfo *t_seprop;
                t_seprop = (OXTExecSetTypeInfo *)(prop -> type_info);
                OXTExecFormatSet(ctxt, t_seprop, t_value, r_value);
            }
        }
            break;
            
        case kOXTPropertyTypeCustom:
        {
            OXTExecCustomTypeInfo *t_custom_info;
            t_custom_info = (OXTExecCustomTypeInfo *)(prop -> type_info);
            
            OXTAssert(t_custom_info -> size <= 64);
            
            char t_value[64];
            ((void(*)(OXTExecContext&, void *, void *))prop -> getter)(ctxt, mark, t_value);
            if (!ctxt . HasError())
            {
                ((OXTExecCustomTypeFormatProc)t_custom_info -> format)(ctxt, t_value, r_value . stringref_value);
                ((OXTExecCustomTypeFreeProc)t_custom_info -> free)(ctxt, t_value);
                if (!ctxt . HasError())
                {
                    r_value . type = kOXTExecValueTypeStringRef;
                }
            }
            
        }
            break;
            
        case kOXTPropertyTypeOptionalBool:
        {
            bool t_value;
            bool *t_value_ptr;
            t_value_ptr = &t_value;
            ((void(*)(OXTExecContext&, void *, bool*&))prop -> getter)(ctxt, mark, t_value_ptr);
            if (!ctxt . HasError())
            {
                if (t_value_ptr != nil)
                {
                    r_value . bool_value = t_value;
                    r_value . type = kOXTExecValueTypeBool;
                }
                else
                {
                    r_value . stringref_value = OXTValueRetain(kOXTEmptyString);
                    r_value . type = kOXTExecValueTypeStringRef;
                }
            }
        }
            break;
            
        case kOXTPropertyTypeOptionalInt16:
        {
            integer_t t_value;
            integer_t *t_value_ptr;
            t_value_ptr = &t_value;
            ((void(*)(OXTExecContext&, void *, integer_t*&))prop -> getter)(ctxt, mark, t_value_ptr);
            if (!ctxt . HasError())
            {
                if (t_value_ptr != nil)
                {
                    r_value . int_value = t_value;
                    r_value . type = kOXTExecValueTypeInt;
                }
                else
                {
                    r_value . stringref_value = OXTValueRetain(kOXTEmptyString);
                    r_value . type = kOXTExecValueTypeStringRef;
                }
            }
        }
            break;
            
        case kOXTPropertyTypeOptionalUInt8:           
        case kOXTPropertyTypeOptionalUInt16:
        case kOXTPropertyTypeOptionalUInt32:
        {
            uinteger_t t_value;
            uinteger_t *t_value_ptr;
            t_value_ptr = &t_value;
            ((void(*)(OXTExecContext&, void *, uinteger_t*&))prop -> getter)(ctxt, mark, t_value_ptr);
            if (!ctxt . HasError())
            {
                if (t_value_ptr != nil)
                {
                    r_value . uint_value = t_value;
                    r_value . type = kOXTExecValueTypeUInt;
                }
                else
                {
                    r_value . stringref_value = OXTValueRetain(kOXTEmptyString);
                    r_value . type = kOXTExecValueTypeStringRef;
                }
            }
        }
            break;
            
		case kOXTPropertyTypeOptionalDouble:
		{
			double t_value;
			double *t_value_ptr;
			t_value_ptr = &t_value;
			((void(*)(OXTExecContext&, void *, double *&))prop -> getter)(ctxt, mark, t_value_ptr);
			if (!ctxt . HasError())
			{
				if (t_value_ptr != nil)
				{
					r_value . double_value = t_value;
					r_value . type = kOXTExecValueTypeDouble;
				}
				else
				{
					r_value . stringref_value = OXTValueRetain(kOXTEmptyString);
					r_value . type = kOXTExecValueTypeStringRef;
				}
			}

		}
			break;

        case kOXTPropertyTypeOptionalString:
        {
            OXTAutoStringRef t_value;
            ((void(*)(OXTExecContext&, void *, OXTStringRef&))prop -> getter)(ctxt, mark, &t_value);
            if (!ctxt . HasError())
            {
                if (*t_value != nil)
                    r_value . stringref_value = OXTValueRetain(*t_value);
                else
                    r_value . stringref_value = OXTValueRetain(kOXTEmptyString);
                
                r_value . type = kOXTExecValueTypeStringRef;
            }
        }
            break;
            
        case kOXTPropertyTypeOptionalPoint:
        {
            OXTPoint t_value;
            OXTPoint *t_value_ptr;
            t_value_ptr = &t_value;
            ((void(*)(OXTExecContext&, void *, OXTPoint*&))prop -> getter)(ctxt, mark, t_value_ptr);
            if (!ctxt . HasError())
            {
                if (t_value_ptr != nil)
                {
                    r_value . point_value = t_value;
                    r_value . type = kOXTExecValueTypePoint;
                }
                else
                {
                    r_value . stringref_value = OXTValueRetain(kOXTEmptyString);
                    r_value . type = kOXTExecValueTypeStringRef;
                }
            }
        }
            break;
            
        case kOXTPropertyTypeOptionalRectangle:
        {
            OXTRectangle t_value;
            OXTRectangle *t_value_ptr;
            t_value_ptr = &t_value;
            ((void(*)(OXTExecContext&, void *, OXTRectangle*&))prop -> getter)(ctxt, mark, t_value_ptr);
            if (!ctxt . HasError())
            {
                if (t_value_ptr != nil)
                {
                    r_value . rectangle_value = t_value;
                    r_value . type = kOXTExecValueTypeRectangle;
                }
                else
                {
                    r_value . stringref_value = OXTValueRetain(kOXTEmptyString);
                    r_value . type = kOXTExecValueTypeStringRef;
                }
            }
        }
            break;
            
        case kOXTPropertyTypeOptionalColor:
        {
            OXTColor t_value;
            OXTColor *t_value_ptr;
            t_value_ptr = &t_value;
            ((void(*)(OXTExecContext&, void *, OXTColor*&))prop -> getter)(ctxt, mark, t_value_ptr);
            if (!ctxt . HasError())
            {
                if (t_value_ptr != nil)
                {
                    r_value . color_value = t_value;
                    r_value . type = kOXTExecValueTypeColor;
                }
                else
                {
                    r_value . stringref_value = OXTValueRetain(kOXTEmptyString);
                    r_value . type = kOXTExecValueTypeStringRef;
                }
            }
        }
            break;
            
        case kOXTPropertyTypeLinesOfString:
        case kOXTPropertyTypeItemsOfString:
        {
            OXTStringRef* t_value = nil;
            uindex_t t_count = 0;
            ((void(*)(OXTExecContext&, void *, uindex_t&, OXTStringRef*&))prop -> getter)(ctxt, mark, t_count, t_value);
            if (!ctxt . HasError())
            {
                if (OXTPropertyFormatStringList(t_value, t_count, '\n', r_value . stringref_value))
                {
                    r_value . type = kOXTExecValueTypeStringRef;
                }
                for (uindex_t i = 0; i < t_count; ++i)
                    OXTValueRelease(t_value[i]);
                if (t_count > 0)
                    OXTMemoryDeleteArray(t_value);
            }
        }
            break;
            
        case kOXTPropertyTypeLinesOfLooseUInt:
        case kOXTPropertyTypeItemsOfLooseUInt:
        {
            uinteger_t* t_value;
            uindex_t t_count;
            // SN-2014-07-25: [[ Bug 12945 ]] Make sure not to deallocate un-allocated memory
            t_count = 0;
            ((void(*)(OXTExecContext&, void *, uindex_t&, uinteger_t*&))prop -> getter)(ctxt, mark, t_count, t_value);
            if (!ctxt . HasError())
            {
                char_t t_delimiter;
                t_delimiter = prop -> type == kOXTPropertyTypeLinesOfLooseUInt ? '\n' : ',';
                if (OXTPropertyFormatUIntList(t_value, t_count, t_delimiter, r_value . stringref_value))
                {
                    r_value . type = kOXTExecValueTypeStringRef;
                }
                if (t_count > 0)
                    OXTMemoryDeleteArray(t_value);
            }
        }
            break;
            
        case kOXTPropertyTypeLinesOfLooseDouble:
        {
            double* t_value;
            uindex_t t_count;
            // SN-2014-07-25: [[ Bug 12945 ]] Make sure not to deallocate un-allocated memory
            t_count = 0;
            ((void(*)(OXTExecContext&, void *, uindex_t&, double*&))prop -> getter)(ctxt, mark, t_count, t_value);
            if (!ctxt . HasError())
            {
                char_t t_delimiter;
                t_delimiter = prop -> type == kOXTPropertyTypeLinesOfLooseDouble ? '\n' : ',';
                if (OXTPropertyFormatDoubleList(t_value, t_count, t_delimiter, r_value . stringref_value))
                {
                    r_value . type = kOXTExecValueTypeStringRef;
                }
                if (t_count > 0)
                    OXTMemoryDeleteArray(t_value);
            }
        }
            break;
            
        case kOXTPropertyTypeLinesOfPoint:
        case kOXTPropertyTypeLegacyPoints:
        {
            OXTPoint* t_value;
            uindex_t t_count;
            // SN-2014-07-25: [[ Bug 12945 ]] Make sure not to deallocate un-allocated memory
            t_count = 0;
            ((void(*)(OXTExecContext&, void *, uindex_t&, OXTPoint*&))prop -> getter)(ctxt, mark, t_count, t_value);
            if (!ctxt . HasError())
            {
                if (OXTPropertyFormatPointList(t_value, t_count, '\n', r_value . stringref_value))
                {
                    r_value . type = kOXTExecValueTypeStringRef;
                }
                if (t_count > 0)
                    OXTMemoryDeleteArray(t_value);
            }
        }
            break;
            
        case kOXTPropertyTypeMixedBool:
        {
            bool t_mixed;
            bool t_value;
            ((void(*)(OXTExecContext&, void *, bool&, bool&))prop -> getter)(ctxt, mark, t_mixed, t_value);
            if (!ctxt . HasError())
            {
                if (t_mixed)
                {
                    r_value . stringref_value = OXTSTR(OXTmixedstring);
                    r_value . type = kOXTExecValueTypeStringRef;
                }
                else
                {
                    r_value . bool_value = t_value;
                    r_value . type = kOXTExecValueTypeBool;
                }
            }
        }
            break;
            
        case kOXTPropertyTypeMixedUInt8:            
        case kOXTPropertyTypeMixedUInt16:
        case kOXTPropertyTypeMixedUInt32:
        {
            bool t_mixed;
            uinteger_t t_value;
            ((void(*)(OXTExecContext&, void *, bool&, uinteger_t&))prop -> getter)(ctxt, mark, t_mixed, t_value);
            if (!ctxt . HasError())
            {
                if (t_mixed)
                {
                    r_value . stringref_value = OXTSTR(OXTmixedstring);
                    r_value . type = kOXTExecValueTypeStringRef;
                }
                else
                {
                    r_value . uint_value = t_value;
                    r_value . type = kOXTExecValueTypeUInt;
                }
            }
        }
            break;
		
		// PM-2016-05-18: [[ Bug 17666 ]] Handle case of kOXTPropertyTypeMixedInt16
		case kOXTPropertyTypeMixedInt16:
        {
            bool t_mixed;
            integer_t t_value;
            ((void(*)(OXTExecContext&, void *, bool&, integer_t&))prop -> getter)(ctxt, mark, t_mixed, t_value);
            if (!ctxt . HasError())
            {
                if (t_mixed)
                {
                    r_value . stringref_value = OXTSTR(OXTmixedstring);
                    r_value . type = kOXTExecValueTypeStringRef;
                }
                else
                {
                    r_value . int_value = t_value;
                    r_value . type = kOXTExecValueTypeInt;
                }
            }
        }
            break;
        
        case kOXTPropertyTypeMixedOptionalBool:
        {
            bool t_mixed;
            bool t_value;
            bool *t_value_ptr;
            t_value_ptr = &t_value;
            ((void(*)(OXTExecContext&, void *, bool&, bool*&))prop -> getter)(ctxt, mark, t_mixed, t_value_ptr);
            if (!ctxt . HasError())
            {
                if (t_mixed)
                {
                    r_value . stringref_value = OXTSTR(OXTmixedstring);
                    r_value . type = kOXTExecValueTypeStringRef;
                }
                else if (t_value_ptr != nil)
                {
                    r_value . bool_value = t_value;
                    r_value . type = kOXTExecValueTypeBool;
                }
                else
                {
                    r_value . stringref_value = OXTValueRetain(kOXTEmptyString);
                    r_value . type = kOXTExecValueTypeStringRef;
                }
            }
        }
            break;
            
        case kOXTPropertyTypeMixedOptionalInt16:
        case kOXTPropertyTypeMixedOptionalInt32:
        {
            bool t_mixed;
            integer_t t_value;
            integer_t *t_value_ptr;
            t_value_ptr = &t_value;
            ((void(*)(OXTExecContext&, void *, bool&, integer_t*&))prop -> getter)(ctxt, mark, t_mixed, t_value_ptr);
            if (!ctxt . HasError())
            {
                if (t_mixed)
                {
                    r_value . stringref_value = OXTSTR(OXTmixedstring);
                    r_value . type = kOXTExecValueTypeStringRef;
                }
                else if (t_value_ptr != nil)
                {
                    r_value . int_value = t_value;
                    r_value . type = kOXTExecValueTypeInt;
                }
                else
                {
                    r_value . stringref_value = OXTValueRetain(kOXTEmptyString);
                    r_value . type = kOXTExecValueTypeStringRef;
                }
            }
        }
            break;
            
        case kOXTPropertyTypeMixedOptionalUInt8:
        case kOXTPropertyTypeMixedOptionalUInt16:
        case kOXTPropertyTypeMixedOptionalUInt32:
        {
            bool t_mixed;
            uinteger_t t_value;
            uinteger_t *t_value_ptr;
            t_value_ptr = &t_value;
            ((void(*)(OXTExecContext&, void *, bool&, uinteger_t*&))prop -> getter)(ctxt, mark, t_mixed, t_value_ptr);
            if (!ctxt . HasError())
            {
                if (t_mixed)
                {
                    r_value . stringref_value = OXTSTR(OXTmixedstring);
                    r_value . type = kOXTExecValueTypeStringRef;
                }
                else if (t_value_ptr != nil)
                {
                    r_value . uint_value = t_value;
                    r_value . type = kOXTExecValueTypeUInt;
                }
                else
                {
                    r_value . stringref_value = OXTValueRetain(kOXTEmptyString);
                    r_value . type = kOXTExecValueTypeStringRef;
                }
            }
        }
            break;
            
        case kOXTPropertyTypeMixedOptionalString:
        {
            OXTAutoStringRef t_value;
            bool t_mixed;
            ((void(*)(OXTExecContext&, void *, bool&, OXTStringRef&))prop -> getter)(ctxt, mark, t_mixed, &t_value);
            if (!ctxt . HasError())
            {
                r_value . type = kOXTExecValueTypeStringRef;
                if (t_mixed)
                    r_value . stringref_value = OXTSTR(OXTmixedstring);
                else if (*t_value != nil)
                    r_value . stringref_value = OXTValueRetain(*t_value);
                else
                    r_value . stringref_value = OXTValueRetain(kOXTEmptyString);
            }
            
        }
            break;
            
        case kOXTPropertyTypeMixedCustom:
        {
            OXTExecCustomTypeInfo *t_custom_info;
            t_custom_info = (OXTExecCustomTypeInfo *)(prop -> type_info);
            
            OXTAssert(t_custom_info -> size <= 64);
            
            char t_value[64];
            bool t_mixed;
            ((void(*)(OXTExecContext&, void*, bool&, void*))prop -> getter)(ctxt, mark, t_mixed, t_value);
            
            if (!ctxt . HasError())
            {
                if (t_mixed)
                {
                    r_value . type = kOXTExecValueTypeStringRef;
                    r_value . stringref_value = OXTSTR(OXTmixedstring);
                }
                else
                {
                    OXTAutoStringRef t_value_ref;
                    ((OXTExecCustomTypeFormatProc)t_custom_info -> format)(ctxt, t_value, &t_value_ref);
                    ((OXTExecCustomTypeFreeProc)t_custom_info -> free)(ctxt, t_value);
                    if (!ctxt . HasError())
                    {
                        r_value . stringref_value = OXTValueRetain(*t_value_ref);
                        r_value . type = kOXTExecValueTypeStringRef;
                    }
                }
            }
        }
            break;
            
        case kOXTPropertyTypeMixedEnum:
        {
            int t_value;
            bool t_mixed;
            ((void(*)(OXTExecContext&, void *, bool&, int&))prop -> getter)(ctxt, mark, t_mixed, t_value);
            if (!ctxt . HasError())
            {
                if (t_mixed)
                {
                    r_value . type = kOXTExecValueTypeStringRef;
                    r_value . stringref_value = OXTSTR(OXTmixedstring);
                }
                else
                {
                    OXTExecEnumTypeInfo *t_enum_info;
                    t_enum_info = (OXTExecEnumTypeInfo *)(prop -> type_info);
                    OXTExecFormatEnum(ctxt, t_enum_info, t_value, r_value);
                }
            }
            
            break;
        }
            
        case kOXTPropertyTypeMixedOptionalEnum:
        {
            int t_value;
            int *t_value_ptr;
            bool t_mixed;
            t_value_ptr = &t_value;
            ((void(*)(OXTExecContext&, void *, bool&, int*&))prop -> getter)(ctxt, mark, t_mixed, t_value_ptr);
            if (!ctxt . HasError())
            {
                r_value . type = kOXTExecValueTypeStringRef;
                if (t_mixed)
                    r_value . stringref_value = OXTSTR(OXTmixedstring);
                else if (t_value_ptr == nil)
                    r_value . stringref_value = OXTValueRetain(kOXTEmptyString);
                else
                {
                    OXTExecEnumTypeInfo *t_enum_info;
                    t_enum_info = (OXTExecEnumTypeInfo *)(prop -> type_info);
                    OXTExecFormatEnum(ctxt, t_enum_info, t_value, r_value);
                }
            }
        }
            break;
        
        case kOXTPropertyTypeMixedItemsOfString:
        {
            bool t_mixed;
            OXTStringRef* t_value;
            uindex_t t_count;
            // SN-2014-07-25: [[ Bug 12945 ]] Make sure not to deallocate un-allocated memory
            t_count = 0;
            ((void(*)(OXTExecContext&, void *, bool&, uindex_t&, OXTStringRef*&))prop -> getter)(ctxt, mark, t_mixed, t_count, t_value);
            if (!ctxt . HasError())
            {
                if (t_mixed)
                {
                    r_value . type = kOXTExecValueTypeStringRef;
                    r_value . stringref_value = OXTSTR(OXTmixedstring);
                }
                else
                {
                    char_t t_delimiter;
                    t_delimiter = ',';
                    if (OXTPropertyFormatStringList(t_value, t_count, t_delimiter, r_value . stringref_value))
                    {
                        r_value . type = kOXTExecValueTypeStringRef;
                    }
                }
                for (uinteger_t i = 0; i < t_count; ++i)
                    OXTValueRelease(t_value[i]);
                if (t_count > 0)
                    OXTMemoryDeleteArray(t_value);
            }
        }
            break;
            
        case kOXTPropertyTypeMixedLinesOfLooseUInt:
        case kOXTPropertyTypeMixedItemsOfLooseUInt:
        {
            bool t_mixed;
            uinteger_t* t_value;
            uindex_t t_count;
            // SN-2014-07-25: [[ Bug 12945 ]] Make sure not to deallocate un-allocated memory
            t_count = 0;
            ((void(*)(OXTExecContext&, void *, bool&, uindex_t&, uinteger_t*&))prop -> getter)(ctxt, mark, t_mixed, t_count, t_value);
            if (!ctxt . HasError())
            {
                if (t_mixed)
                {
                    r_value . type = kOXTExecValueTypeStringRef;
                    r_value . stringref_value = OXTSTR(OXTmixedstring);
                }
                else
                {
                    char_t t_delimiter;
                    t_delimiter = prop -> type == kOXTPropertyTypeMixedLinesOfLooseUInt ? '\n' : ',';
                    if (OXTPropertyFormatUIntList(t_value, t_count, t_delimiter, r_value . stringref_value))
                    {
                        r_value . type = kOXTExecValueTypeStringRef;
                    }
                }
                // SN-2014-07-25: [[ Bug 12945 ]] Make sure not to deallocate un-allocated memory
                if (t_count > 0)
                    OXTMemoryDeleteArray(t_value);
            }
        }
            break;    
        
        case kOXTPropertyTypeRecord:
        {
            ((void(*)(OXTExecContext&, void *, OXTExecValue&))prop -> getter)(ctxt, mark, r_value);
        }
            break;
         
        case kOXTPropertyTypeProperItemsOfString:
        case kOXTPropertyTypeProperLinesOfString:
        {
            OXTAutoProperListRef t_proper_list;
            ((void(*)(OXTExecContext&, void *, OXTProperListRef&))prop -> getter)(ctxt, mark, &t_proper_list);
            if (!ctxt . HasError())
            {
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
        }
        break;
            
        default:
            ctxt . Unimplemented();
            break;
    }
}

// OXT-Beyond: a part of OXTExecStoreProperty, which is on the stack while a
//   handler runs that a property sends a message to, and had this rectangle and
//   a copy of it there for every property, whatever its type. (No property that
//   a script can set has this type now.)
static OXT_NOT_DURING_CALLS void OXTExecStoreRectangle32Property(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, OXTExecValue& x_value)
{
    int4 a, b, c, d;
    OXTAutoStringRef t_value;
    OXTExecTypeConvertAndReleaseAlways(ctxt, x_value . type, &x_value, kOXTExecValueTypeStringRef, &(&t_value));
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

void OXTExecStoreProperty(OXTExecContext& ctxt, const OXTPropertyInfo *prop, void *mark, OXTExecValue p_value)
{
    OXTAssert(prop -> setter != nil);
    
    switch(prop -> type)
    {
        case kOXTPropertyTypeAny:
        {
            OXTAutoValueRef t_value;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeValueRef, &(&t_value));
            ((void(*)(OXTExecContext&, void *, OXTValueRef))prop -> setter)(ctxt, mark, *t_value);
        }
            break;
            
        case kOXTPropertyTypeMixedBool:
        case kOXTPropertyTypeBool:
        {
            bool t_value;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeBool, &t_value);
            if (!ctxt . HasError())
                ((void(*)(OXTExecContext&, void *, bool))prop -> setter)(ctxt, mark, t_value);
        }
            break;
            
        case kOXTPropertyTypeMixedInt16:
        case kOXTPropertyTypeInt16:
        {
            integer_t t_value;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeInt, &t_value);
            // OXT-Beyond: this error comes first also for a value that is no
            //   number (here and for the four types like it below). t_value is
            //   not set then, and whether the script got it was decided by
            //   what was in memory there: by the compiler, on 64-bit Windows.
            if (ctxt . HasError() || t_value < -32768 || t_value > 32767)
                ctxt . LegacyThrow(EE_PROPERTY_NAN);
            if (!ctxt . HasError())
                ((void(*)(OXTExecContext&, void *, integer_t))prop -> setter)(ctxt, mark, t_value);
        }
            break;
            
        case kOXTPropertyTypeInt32:
        {
            integer_t t_value;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeInt, &t_value);
            if (!ctxt . HasError())
                ((void(*)(OXTExecContext&, void *, integer_t))prop -> setter)(ctxt, mark, t_value);
        }
            break;
         
        case kOXTPropertyTypeMixedUInt16:
        case kOXTPropertyTypeUInt16:
        {
            uinteger_t t_value;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeUInt, &t_value);
            if (ctxt . HasError() || t_value > 65535)
                ctxt . LegacyThrow(EE_PROPERTY_NAN);
            if (!ctxt . HasError())
                ((void(*)(OXTExecContext&, void *, uinteger_t))prop -> setter)(ctxt, mark, t_value);
        }
            break;
            
        case kOXTPropertyTypeUInt32:
        {
            uinteger_t t_value;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeUInt, &t_value);
            if (!ctxt . HasError())
                ((void(*)(OXTExecContext&, void *, uinteger_t))prop -> setter)(ctxt, mark, t_value);
        }
            break;
            
        case kOXTPropertyTypeDouble:
        {
            double t_value;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeDouble, &t_value);
            if (!ctxt . HasError())
                ((void(*)(OXTExecContext&, void *, double))prop -> setter)(ctxt, mark, t_value);
        }
            break;
            
        case kOXTPropertyTypeChar:
        {
            char_t t_value;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeChar, &t_value);
            if (!ctxt . HasError())
                ((void(*)(OXTExecContext&, void *, char_t))prop -> setter)(ctxt, mark, t_value);
        }
            break;
            
        case kOXTPropertyTypeString:
        {
            OXTAutoStringRef t_value;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeStringRef, &(&t_value));
            if (!ctxt . HasError())
                ((void(*)(OXTExecContext&, void *, OXTStringRef))prop -> setter)(ctxt, mark, *t_value);
        }
            break;
            
        case kOXTPropertyTypeBinaryString:
        {
            OXTAutoDataRef t_value;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeDataRef, &(&t_value));
            if (!ctxt . HasError())
                ((void(*)(OXTExecContext&, void *, OXTDataRef))prop -> setter)(ctxt, mark, *t_value);
        }
            break;
            
        case kOXTPropertyTypeName:
        {
            OXTNewAutoNameRef t_value;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeNameRef, &(&t_value));
            if (!ctxt.HasError())
                ((void(*)(OXTExecContext&, void *, OXTNameRef))prop->setter)(ctxt, mark, *t_value);
        }
            break;
            
        case kOXTPropertyTypeColor:
        {
            OXTColor t_value;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeColor, &t_value);
            if (!ctxt . HasError())
                ((void(*)(OXTExecContext&, void *, OXTColor))prop -> setter)(ctxt, mark, t_value);
        }
            break;
            
        case kOXTPropertyTypeRectangle:
        {
            OXTRectangle t_value;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeRectangle, &t_value);
            if (!ctxt . HasError())
                ((void(*)(OXTExecContext&, void *, OXTRectangle))prop -> setter)(ctxt, mark, t_value);
        }
            break;
            
        case kOXTPropertyTypeRectangle32:
            OXTExecStoreRectangle32Property(ctxt, prop, mark, p_value);
            break;
            
        case kOXTPropertyTypePoint:
        {
            OXTPoint t_value;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypePoint, &t_value);
            if (!ctxt . HasError())
                ((void(*)(OXTExecContext&, void *, OXTPoint))prop -> setter)(ctxt, mark, t_value);
        }
            break;
            
        case kOXTPropertyTypeInt16X2:
        {
            int2 a, b;
            OXTAutoStringRef t_value;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeStringRef, &(&t_value));
            if (!OXTU_stoi2x2(*t_value, a, b))
                ctxt . LegacyThrow(EE_PROPERTY_NOTAINTPAIR);
            if (!ctxt . HasError())
            {
                integer_t t_int_value[2];
                t_int_value[0] = a;
                t_int_value[1] = b;
                ((void(*)(OXTExecContext&, void *, integer_t[2]))prop -> setter)(ctxt, mark, t_int_value);
            }
        }
            break;
            
        case kOXTPropertyTypeInt16X4:
        {
            int2 a, b, c, d;
            OXTAutoStringRef t_value;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeStringRef, &(&t_value));
            if (!OXTU_stoi2x4(*t_value, a, b, c, d))
                ctxt . LegacyThrow(EE_PROPERTY_NOTAINTQUAD);
            if (!ctxt . HasError())
            {
                integer_t t_int_value[4];
                t_int_value[0] = a;
                t_int_value[1] = b;
                t_int_value[2] = c;
                t_int_value[3] = d;
                ((void(*)(OXTExecContext&, void *, integer_t[4]))prop -> setter)(ctxt, mark, t_int_value);
            }
        }
            break;
            
        case kOXTPropertyTypeInt32X4:
        {
            int4 a, b, c, d;
            OXTAutoStringRef t_value;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeStringRef, &(&t_value));
            if (!OXTU_stoi4x4(*t_value, a, b, c, d))
                ctxt . LegacyThrow(EE_PROPERTY_NOTAINTQUAD);
            if (!ctxt . HasError())
            {
                integer_t t_int_value[4];
                t_int_value[0] = a;
                t_int_value[1] = b;
                t_int_value[2] = c;
                t_int_value[3] = d;
                ((void(*)(OXTExecContext&, void *, integer_t[4]))prop -> setter)(ctxt, mark, t_int_value);
            }
        }
            break;
            
        case kOXTPropertyTypeArray:
        {
            OXTAutoArrayRef t_value;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeArrayRef, &(&t_value));
            if (!ctxt . HasError())
                ((void(*)(OXTExecContext&, void *, OXTArrayRef))prop -> setter)(ctxt, mark, *t_value);
        }
            break;
            
        case kOXTPropertyTypeMixedEnum:
        case kOXTPropertyTypeEnum:
        {
            OXTExecEnumTypeInfo *t_enum_info;
            t_enum_info = (OXTExecEnumTypeInfo *)prop -> type_info;
            
            intenum_t t_value;
            OXTExecParseEnum(ctxt, t_enum_info, p_value, t_value);
            
            if (!ctxt . HasError())
                ((void(*)(OXTExecContext&, void *, int))prop -> setter)(ctxt, mark, t_value);
        }
            break;
            
        case kOXTPropertyTypeMixedOptionalEnum:
        case kOXTPropertyTypeOptionalEnum:
        {
            OXTExecEnumTypeInfo *t_enum_info;
            t_enum_info = (OXTExecEnumTypeInfo *)prop -> type_info;

            intenum_t t_value;
            intenum_t* t_value_ptr;
            if (p_value . type == kOXTExecValueTypeValueRef && OXTValueIsEmpty(p_value . valueref_value))
                t_value_ptr = nil;
            else
            {
                t_value_ptr = &t_value;
                OXTExecParseEnum(ctxt, t_enum_info, p_value, t_value);
            }
            
            if (!ctxt . HasError())
                ((void(*)(OXTExecContext&, void *, int*))prop -> setter)(ctxt, mark, t_value_ptr);
        }
            break;
            
        case kOXTPropertyTypeSet:
        {
            OXTExecSetTypeInfo *t_seprop;
            t_seprop = (OXTExecSetTypeInfo *)(prop -> type_info);
            intset_t t_value;
            OXTExecParseSet(ctxt, t_seprop, p_value, t_value);
            ((void(*)(OXTExecContext&, void *, unsigned int))prop -> setter)(ctxt, mark, t_value);
        }
            break;
            
        case kOXTPropertyTypeMixedCustom:
        case kOXTPropertyTypeCustom:
        {
            OXTExecCustomTypeInfo *t_custom_info;
            t_custom_info = (OXTExecCustomTypeInfo *)(prop -> type_info);
            
            OXTAssert(t_custom_info -> size <= 64);
            
            OXTAutoStringRef t_input_value;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeStringRef, &(&t_input_value));
            
            char t_value[64];
            ((OXTExecCustomTypeParseProc)t_custom_info -> parse)(ctxt, *t_input_value, t_value);
            if (!ctxt . HasError())
            {
                ((void(*)(OXTExecContext&, void *, void *))prop -> setter)(ctxt, mark, t_value);
                ((OXTExecCustomTypeFreeProc)t_custom_info -> free)(ctxt, t_value);
            }
        }
            break;
            
        case kOXTPropertyTypeMixedOptionalBool:
        case kOXTPropertyTypeOptionalBool:
        {
            bool t_value;
            bool *t_value_ptr;
            if (p_value . type == kOXTExecValueTypeValueRef && OXTValueIsEmpty(p_value . valueref_value))
                t_value_ptr = nil;
            else
            {
                t_value_ptr = &t_value;
                OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeBool, &t_value);
            }
            
            if (!ctxt . HasError())
                ((void(*)(OXTExecContext&, void *, bool*))prop -> setter)(ctxt, mark, t_value_ptr);
        }
            break;
            
        case kOXTPropertyTypeMixedOptionalUInt8:
        case kOXTPropertyTypeOptionalUInt8:
        {
            uinteger_t t_value;
            uinteger_t *t_value_ptr;
            if (p_value . type == kOXTExecValueTypeValueRef && OXTValueIsEmpty(p_value . valueref_value))
                t_value_ptr = nil;
            else
            {
                t_value_ptr = &t_value;
                OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeUInt, &t_value);
                if (ctxt . HasError() || t_value > 255)
                    ctxt . LegacyThrow(EE_PROPERTY_NAN);
            }
            
            if (!ctxt . HasError())
                ((void(*)(OXTExecContext&, void *, uinteger_t*))prop -> setter)(ctxt, mark, t_value_ptr);
        }
            break;
            
        case kOXTPropertyTypeMixedOptionalInt16:
        case kOXTPropertyTypeOptionalInt16:
        {
            integer_t t_value;
            integer_t *t_value_ptr;
            if (p_value . type == kOXTExecValueTypeValueRef && OXTValueIsEmpty(p_value . valueref_value))
                t_value_ptr = nil;
            else
            {
                t_value_ptr = &t_value;
                OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeInt, &t_value);
                if (ctxt . HasError() || t_value < -32768 || t_value > 32767)
                    ctxt . LegacyThrow(EE_PROPERTY_NAN);
            }
            
            if (!ctxt . HasError())
                ((void(*)(OXTExecContext&, void *, integer_t*))prop -> setter)(ctxt, mark, t_value_ptr);
        }
            break;
            
        case kOXTPropertyTypeMixedOptionalUInt16:
        case kOXTPropertyTypeOptionalUInt16:
        {
            uinteger_t t_value;
            uinteger_t *t_value_ptr;
            if (p_value . type == kOXTExecValueTypeValueRef && OXTValueIsEmpty(p_value . valueref_value))
                t_value_ptr = nil;
            else
            {
                t_value_ptr = &t_value;
                OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeUInt, &t_value);
                if (ctxt . HasError() || t_value > 65535)
                    ctxt . LegacyThrow(EE_PROPERTY_NAN);
            }
            
            if (!ctxt . HasError())
                ((void(*)(OXTExecContext&, void *, uinteger_t*))prop -> setter)(ctxt, mark, t_value_ptr);
        }
            break;
            
        case kOXTPropertyTypeMixedOptionalUInt32:
        case kOXTPropertyTypeOptionalUInt32:
        {
            uinteger_t t_value;
            uinteger_t *t_value_ptr;
            if (p_value . type == kOXTExecValueTypeValueRef && OXTValueIsEmpty(p_value . valueref_value))
                t_value_ptr = nil;
            else
            {
                t_value_ptr = &t_value;
                OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeUInt, &t_value);
            }
            
            if (!ctxt . HasError())
                ((void(*)(OXTExecContext&, void *, uinteger_t*))prop -> setter)(ctxt, mark, t_value_ptr);
        }
            break;
            
		case kOXTPropertyTypeOptionalDouble:
		{
			double t_value;
			double *t_value_ptr;
			if (p_value . type == kOXTExecValueTypeValueRef && OXTValueIsEmpty(p_value . valueref_value))
				t_value_ptr = nil;
			else
			{
				t_value_ptr = &t_value;
				OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeDouble, &t_value);
			}

			if (!ctxt . HasError())
				((void(*)(OXTExecContext&, void *, double*))prop -> setter)(ctxt, mark, t_value_ptr);
		}
			break;

        case kOXTPropertyTypeMixedOptionalString:
        case kOXTPropertyTypeOptionalString:
        {
            OXTAutoStringRef t_value;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeStringRef, &(&t_value));
            
            if (!ctxt . HasError())
                ((void(*)(OXTExecContext&, void *, OXTStringRef))prop -> setter)(ctxt, mark, *t_value);
        }
            break;
            
        case kOXTPropertyTypeOptionalPoint:
        {
            OXTPoint t_value;
            OXTPoint *t_value_ptr;
            if (p_value . type == kOXTExecValueTypeValueRef && OXTValueIsEmpty(p_value . valueref_value))
                t_value_ptr = nil;
            else
            {
                t_value_ptr = &t_value;
                OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypePoint, &t_value);
            }
            if (!ctxt . HasError())
                ((void(*)(OXTExecContext&, void *, OXTPoint*))prop -> setter)(ctxt, mark, t_value_ptr);
        }
            break;
            
        case kOXTPropertyTypeOptionalRectangle:
        {
            OXTRectangle t_value;
            OXTRectangle *t_value_ptr;
            if (p_value . type == kOXTExecValueTypeValueRef && OXTValueIsEmpty(p_value . valueref_value))
                t_value_ptr = nil;
            else
            {
                t_value_ptr = &t_value;
                OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeRectangle, &t_value);
            }
            if (!ctxt . HasError())
                ((void(*)(OXTExecContext&, void *, OXTRectangle*))prop -> setter)(ctxt, mark, t_value_ptr);
        }
            break;
            
        case kOXTPropertyTypeOptionalColor:
        {
            OXTColor t_value;
            OXTColor *t_value_ptr;
            if (p_value . type == kOXTExecValueTypeValueRef && OXTValueIsEmpty(p_value . valueref_value))
                t_value_ptr = nil;
            else
            {
                t_value_ptr = &t_value;
                OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeColor, &t_value);
            }
            if (!ctxt . HasError())
                ((void(*)(OXTExecContext&, void *, OXTColor*))prop -> setter)(ctxt, mark, t_value_ptr);
        }
            break;
            
        case kOXTPropertyTypeMixedItemsOfString:
        case kOXTPropertyTypeLinesOfString:
        case kOXTPropertyTypeItemsOfString:
        {
            OXTAutoStringRef t_input;
            OXTStringRef *t_value = nil;
            uindex_t t_count;
            // SN-2014-07-25: [[ Bug 12945 ]] Make sure not to deallocate un-allocated memory
            t_count = 0;
            
            char_t t_delimiter;
            t_delimiter = prop -> type == kOXTPropertyTypeLinesOfString ? '\n' : ',';
            
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeStringRef, &(&t_input));
            
            if (!OXTPropertyParseStringList(*t_input, t_delimiter, t_count, t_value))
                ctxt . LegacyThrow(EE_PROPERTY_NAS);
            
            if (!ctxt . HasError())
                ((void(*)(OXTExecContext&, void *, uindex_t, OXTStringRef*))prop -> setter)(ctxt, mark, t_count, t_value);
            
            for(uindex_t i = 0; i < t_count; i++)
                OXTValueRelease(t_value[i]);
            // SN-2014-07-25: [[ Bug 12945 ]] Make sure not to deallocate un-allocated memory
            if (t_count > 0)
                OXTMemoryDeleteArray(t_value);
        }
            break;
                      
        case kOXTPropertyTypeLinesOfLooseUInt:
        case kOXTPropertyTypeItemsOfLooseUInt:
        // AL-2014-09-24: [[ Bug 13529 ]] Handle mixed items of uint case
        case kOXTPropertyTypeMixedItemsOfLooseUInt:
        {
            OXTAutoStringRef t_input;
            uinteger_t* t_value = nil;
            uindex_t t_count;
            // SN-2014-07-25: [[ Bug 12945 ]] Make sure not to deallocate un-allocated memory
            t_count = 0;
            
            char_t t_delimiter;
            t_delimiter = prop -> type == kOXTPropertyTypeLinesOfLooseUInt ? '\n' : ',';
            
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeStringRef, &(&t_input));
            if (!OXTPropertyParseLooseUIntList(*t_input, t_delimiter, t_count, t_value))
                ctxt . LegacyThrow(EE_PROPERTY_NAN);
            
            if (!ctxt . HasError())
                ((void(*)(OXTExecContext&, void *, uindex_t, uinteger_t*))prop -> setter)(ctxt, mark, t_count, t_value);
            
            // SN-2014-07-25: [[ Bug 12945 ]] Make sure not to deallocate un-allocated memory
            if (t_count > 0)
                OXTMemoryDeleteArray(t_value);
        }
            break;
            
        case kOXTPropertyTypeLinesOfLooseDouble:
        {
            OXTAutoStringRef t_input;
            double* t_value = nil;
            uindex_t t_count;
            // SN-2014-07-25: [[ Bug 12945 ]] Make sure not to deallocate un-allocated memory
            t_count = 0;
            
            char_t t_delimiter;
            t_delimiter = prop -> type == kOXTPropertyTypeLinesOfLooseDouble ? '\n' : ',';
            
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeStringRef, &(&t_input));
            if (!OXTPropertyParseLooseDoubleList(*t_input, t_delimiter, t_count, t_value))
                ctxt . LegacyThrow(EE_PROPERTY_NAN);
            
            if (!ctxt . HasError())
                ((void(*)(OXTExecContext&, void *, uindex_t, double*))prop -> setter)(ctxt, mark, t_count, t_value);
            
            // SN-2014-07-25: [[ Bug 12945 ]] Make sure not to deallocate un-allocated memory
            if (t_count > 0)
                OXTMemoryDeleteArray(t_value);
        }
            break;
            
        case kOXTPropertyTypeLinesOfPoint:
        {
            OXTAutoStringRef t_input;
            OXTPoint *t_value = nil;
            uindex_t t_count = 0;
        
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeStringRef, &(&t_input));
            
            if (!OXTPropertyParsePointList(*t_input, '\n', t_count, t_value))
                ctxt . LegacyThrow(EE_PROPERTY_NAS);
            
            if (!ctxt . HasError())
                ((void(*)(OXTExecContext&, void *, uindex_t, OXTPoint*))prop -> setter)(ctxt, mark, t_count, t_value);
            
            if (t_count > 0)
                OXTMemoryDeleteArray(t_value);
        }
            break;
            
        case kOXTPropertyTypeRecord:
        {
            ((void(*)(OXTExecContext&, void *, OXTExecValue))prop -> setter)(ctxt, mark, p_value);
        }
            break;
            
        case kOXTPropertyTypeLegacyPoints:
        {
            OXTAutoStringRef t_input;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeStringRef, &(&t_input));
            if (!ctxt . HasError())
            {
                OXTPoint *t_value;
                uindex_t t_count;
                t_value = nil;
                t_count = 0;
                OXTU_parsepoints(t_value, t_count, *t_input);
                
                ((void(*)(OXTExecContext&, void *, uindex_t, OXTPoint*))prop -> setter)(ctxt, mark, t_count, t_value);
                
                OXTMemoryDeleteArray(t_value);
            }
        }
        break;
            
        default:
            ctxt . Unimplemented();
            break;
    }
}

////////////////////////////////////////////////////////////////////////////////

