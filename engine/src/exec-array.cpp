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

#include "variable.h"
#include "oxtio.h"

#include "exec-array.h"

#include "patternmatcher.h"

////////////////////////////////////////////////////////////////////////////////

void OXTArraysEvalKeys(OXTExecContext& ctxt, OXTArrayRef p_array, OXTStringRef& r_string)
{
	if (OXTArrayListKeys(p_array, '\n', r_string))
		return;

	ctxt . Throw();
}

////////////////////////////////////////////////////////////////////////////////

struct array_element_t
{
	OXTNameRef key;
	OXTValueRef value;
};

struct combine_array_t
{
    uindex_t index;
	array_element_t *elements;
};

static bool list_array_elements(void *p_context, OXTArrayRef p_array, OXTNameRef p_key, OXTValueRef p_value)
{
	combine_array_t *ctxt;
	ctxt = (combine_array_t *)p_context;
	ctxt -> elements[ctxt -> index] . key = p_key;
	ctxt -> elements[ctxt -> index] . value = p_value;
	ctxt -> index++;
	return true;
}

static int compare_array_element(const void *a, const void *b)
{
	const array_element_t *t_left, *t_right;
	t_left = (const array_element_t *)a;
	t_right = (const array_element_t *)b;
	return OXTStringCompareTo(OXTNameGetString(t_left -> key), OXTNameGetString(t_right -> key), kOXTStringOptionCompareExact);
}

////////////////////////////////////////////////////////////////////////////////

// combine by row or column expects an integer-indexed array
struct array_int_indexed_element_t
{
    index_t key;
    OXTValueRef value;
};

struct combine_int_indexed_array_t
{
    uindex_t index;
    array_int_indexed_element_t *elements;
    OXTExecContext* converter;
};

static bool list_int_indexed_array_elements(void *p_context, OXTArrayRef p_array, OXTNameRef p_key, OXTValueRef p_value)
{
    combine_int_indexed_array_t *ctxt;
    ctxt = (combine_int_indexed_array_t *)p_context;

    OXTAutoNumberRef t_key;
    if (ctxt -> converter -> ConvertToNumber(OXTNameGetString(p_key), &t_key))
    {
        index_t t_key_num = OXTNumberFetchAsInteger(*t_key);

        if (t_key_num < 1) // Invalid index
            return false;

        ctxt -> elements[ctxt -> index] . key = t_key_num;
        ctxt -> elements[ctxt -> index] . value = p_value;
        ++(ctxt -> index);

        return true;
    }
    else
        return false;
}

static int compare_int_indexed_elements(const void *a, const void* b)
{
    const array_int_indexed_element_t *t_left, *t_right;
    t_left = (const array_int_indexed_element_t *)a;
    t_right = (const array_int_indexed_element_t *)b;

    return (t_left -> key - t_right -> key < 0) ? -1 : (t_left -> key != t_right -> key ? 1 : 0);
}

////////////////////////////////////////////////////////////////////////////////

void OXTArraysExecCombine(OXTExecContext& ctxt, OXTArrayRef p_array, OXTStringRef p_element_delimiter, OXTStringRef p_key_delimiter, OXTStringRef& r_string)
{
	bool t_success;
	t_success = true;

	uindex_t t_count;
	t_count = OXTArrayGetCount(p_array);

	OXTAutoStringRef t_string;
	if (t_success)
		t_success = OXTStringCreateMutable(0, &t_string);

	combine_array_t t_lisctxt;
    t_lisctxt . elements = nil;
	if (t_success)
		t_success = OXTMemoryNewArray(t_count, t_lisctxt . elements);

	if (t_success)
	{
        t_lisctxt . index = 0;
        (void)OXTArrayApply(p_array, list_array_elements, &t_lisctxt);
		qsort(t_lisctxt . elements, t_count, sizeof(array_element_t), compare_array_element);
		for(uindex_t i = 0; i < t_count; i++)
		{
			OXTAutoStringRef t_value_as_string;
            
            t_success = ctxt . ConvertToString(t_lisctxt . elements[i] . value, &t_value_as_string);
            if (!t_success)
                break;

			t_success =
				(p_key_delimiter == nil ||
                    (OXTStringAppend(*t_string, OXTNameGetString(t_lisctxt . elements[i] . key)) &&
					OXTStringAppend(*t_string, p_key_delimiter)))&&
				OXTStringAppend(*t_string, *t_value_as_string) &&
				(i == t_count - 1 ||
					OXTStringAppend(*t_string, p_element_delimiter));

			if (!t_success)
				break;
		}
	}
	
	if (t_success)
		t_success = OXTStringCopy(*t_string, r_string);

	OXTMemoryDeleteArray(t_lisctxt . elements);

	if (t_success)
		return;

	// Throw the current error code (since last library call returned false).
	ctxt . Throw();
}

// Should be removed when 'combine by row' and 'combine by column' only differs by the delimiter used,
// not by the way the array is handled - any index is fine for combine by row
void OXTArraysExecCombineByRow(OXTExecContext& ctxt, OXTArrayRef p_array, OXTStringRef &r_string)
{
    OXTAutoListRef t_list;
    bool t_success = OXTListCreateMutable(ctxt . GetRowDelimiter(), &t_list);

    uindex_t t_count = OXTArrayGetCount(p_array);
    combine_array_t t_lisctxt;
	
	OXTAutoArray<array_element_t> t_elements;
	if (t_success)
		t_success = t_elements . New(t_count);
	
	if (t_success)
	{
		t_lisctxt . elements = t_elements.Ptr();
		t_lisctxt . index = 0;
	}
	
    if (t_success)
        t_success = OXTArrayApply(p_array, list_array_elements, &t_lisctxt);
	
	if (t_success)
	{
        qsort(t_lisctxt . elements, t_count, sizeof(array_element_t), compare_array_element);

        for (uindex_t i = 0; i < t_count && t_success; ++i)
        {
            OXTAutoStringRef t_string;
            if (ctxt . ConvertToString(t_lisctxt . elements[i] . value, &t_string))
                t_success = OXTListAppend(*t_list, *t_string);
            else
                t_success = false;
        }
    }

    if (t_success && OXTListCopyAsString(*t_list, r_string))
        return;

    ctxt . Throw();
}

// SN-2014-09-01: [[ Bug 13297 ]] Combining by column deserves its own function as it is too
// different from combining by row
void OXTArraysExecCombineByColumn(OXTExecContext& ctxt, OXTArrayRef p_array, OXTStringRef &r_string)
{    
    OXTStringRef t_row_delimiter, t_col_delimiter;
    t_row_delimiter = ctxt . GetRowDelimiter();
    t_col_delimiter = ctxt . GetColumnDelimiter();
    
    OXTAutoListRef t_list;
	bool t_success = OXTListCreateMutable(t_row_delimiter, &t_list);
    
    uindex_t t_count = OXTArrayGetCount(p_array);
    combine_int_indexed_array_t t_lisctxt;
	
	OXTAutoArray<array_int_indexed_element_t> t_elements;
	if (t_success)
		t_success = t_elements . New(t_count);
	
	if (t_success)
	{
		t_lisctxt . elements = t_elements.Ptr();
		t_lisctxt . index = 0;
		t_lisctxt . converter = &ctxt;
	}
	
	if (t_success)
		t_success = OXTArrayApply(p_array, list_int_indexed_array_elements, &t_lisctxt);
	
    if (t_success)
    {
		qsort(t_lisctxt . elements, t_count, sizeof(array_element_t), compare_int_indexed_elements);
		
		// Combine by row/column is only valid if all the indices are consecutive numbers
		// Otherwise, an empty string is returned - no error
		index_t t_last_index;
		t_last_index = 0;
		for (uindex_t i = 0; i < t_count; ++i)
		{
			if (!t_last_index)
			{
				t_last_index = t_lisctxt . elements[i] . key;
				continue;
			}
			
			if (++t_last_index != t_lisctxt . elements[i] . key)
			{
				r_string = OXTValueRetain(kOXTEmptyString);
				return;
			}
		}

		// SN-2014-09-01: [[ Bug 13297 ]]
		// We need to store the converted strings in a array, to be able to iterate through the elements by one row-delimitated
		//  at a time
		OXTAutoStringRefArray t_strings;
		t_success = t_strings . New(t_count);
		
		OXTAutoArray<uindex_t> t_next_row_indices;
		if (t_success)
			t_success = t_next_row_indices . New(t_count);
		
		for (uindex_t i = 0; i < t_count && t_success; ++i)
		{
			if (t_lisctxt . elements[i] . key == 0) // The index 0 is ignored
				continue;
			
			t_success = ctxt . ConvertToString(t_lisctxt . elements[i] . value, t_strings[i]);
		}
		
		// SN-2014-09-01: [[ Bug 13297 ]] Added a missed part in column-combining:
		// only combining row-by-row the array elements.
		if (t_success)
		{
			uindex_t t_elements_over;
			t_elements_over = 0;
			
			// We iterate as long as one element still has uncombined rows
			while (t_success && t_elements_over != t_count)
			{
				OXTAutoListRef t_row;
				
				t_success = OXTListCreateMutable(t_col_delimiter, &t_row);
				t_elements_over = 0;
				
				// Iterate through all the elements of the array
				for (uindex_t i = 0; i < t_count && t_success; ++i)
				{
					// Only consider this element if it has any uncombined rows remaining
					if (t_next_row_indices[i] < OXTStringGetLength(t_strings[i]))
					{
						OXTRange t_cell_range;
						if (OXTStringFind(t_strings[i], OXTRangeMake(t_next_row_indices[i], UINDEX_MAX), t_row_delimiter, ctxt.GetStringComparisonType(), &t_cell_range))
						{
							// We found a row delimiter, so we stop the copy range before it and update the next index from which to look
							t_success = OXTListAppendSubstring(*t_row, t_strings[i], OXTRangeMakeMinMax(t_next_row_indices[i], t_cell_range . offset));
							t_next_row_indices[i] = t_cell_range . offset + t_cell_range . length;
						}
						else
						{
							// No row delimiter: we copy the remaining part of the string and mark the element
							// as wholly combined by setting the next index to the length of the element
							t_success = OXTListAppendSubstring(*t_row, t_strings[i], OXTRangeMake(t_next_row_indices[i], UINDEX_MAX));
							t_next_row_indices[i] = OXTStringGetLength(t_strings[i]);
						}
					}
					else
					{
						// Everything has been combined in this element
						t_elements_over++;
						t_success = OXTListAppend(*t_row, kOXTEmptyString);
					}
				}
				
				// One more row has been combined - doing it anyway mimics the previous behaviour of having an empty row
				// added in the end when combining by columns
				if (t_success && t_elements_over != t_count)
					t_success = OXTListAppend(*t_list, *t_row);
			}
		}
	}
	
    if (t_success && OXTListCopyAsString(*t_list, r_string))
        return;
    
    ctxt . Throw();
}

void OXTArraysExecCombineAsSet(OXTExecContext& ctxt, OXTArrayRef p_array, OXTStringRef p_element_delimiter, OXTStringRef& r_string)
{
	// String into which the combined keys are accumulated
    OXTAutoStringRef t_string;
    
    // The array keys are not added in any particular order
    OXTNameRef t_key;
    OXTValueRef t_value_ignored;
    uintptr_t t_iterator = 0;
    while (OXTArrayIterate(p_array, t_iterator, t_key, t_value_ignored))
    {
        bool t_success;
        if (*t_string == nil)
            t_success = OXTStringMutableCopy(OXTNameGetString(t_key), &t_string);
        else
            t_success = OXTStringAppendFormat(*t_string, "%@%@", p_element_delimiter, t_key);
        
        if (!t_success)
        {
            ctxt . Throw();
            return;
        }
    }

    if (*t_string == nil)
        r_string = OXTValueRetain(kOXTEmptyString);
    else
    {
        if (!OXTStringCopy(*t_string, r_string))
            ctxt . Throw();
    }
}

//////////

void OXTArraysExecSplit(OXTExecContext& ctxt, OXTStringRef p_string, OXTStringRef p_element_delimiter, OXTStringRef p_key_delimiter, OXTArrayRef& r_array)
{
	if (OXTStringSplit(p_string, p_element_delimiter, p_key_delimiter, ctxt . GetStringComparisonType(), r_array))
		return;

	ctxt . Throw();
}

void OXTArraysExecSplitByColumn(OXTExecContext& ctxt, OXTStringRef p_string, OXTArrayRef& r_array)
{
    OXTStringRef t_row_delim, t_column_delim;
    t_row_delim = ctxt . GetRowDelimiter();
    t_column_delim = ctxt . GetColumnDelimiter();
    
    // Output array
    OXTAutoArrayRef t_array;
    if (!OXTArrayCreateMutable(&t_array))
    {
        ctxt . Throw();
        return;
    }
    
    // Temporary array for storing columns
    OXTAutoArray<OXTStringRef> t_temp_array;
    
    // Iterate over the rows of the input string
    uindex_t t_offset, t_length;
    t_offset = 0;
    t_length = OXTStringGetLength(p_string);
    
    bool t_success;
    t_success = true;
    
    uindex_t t_row_index;
    t_row_index = 0;
    
    // OXT-Beyond: where the next column delimiter is, if there is one. It is looked for
    // again when it has been passed. That was done for each cell, so where few rows have
    // one, each row read all of the text up to the next.
    bool t_column_known, t_column_exists;
    t_column_known = false;
    t_column_exists = false;
    OXTRange t_column_found;
    t_column_found = OXTRangeMake(0, 0);
    
    while (t_success && t_offset < t_length)
    {
        // Find the end of this row
        OXTRange t_row_found;
        if (!OXTStringFind(p_string, OXTRangeMake(t_offset, UINDEX_MAX), t_row_delim, ctxt . GetStringComparisonType(), &t_row_found))
        {
            t_row_found . offset = t_length;
            t_row_found . length = 0;
        }
        
        // Iterate over the cells of this row
        uindex_t t_cell_offset, t_column_index;
        t_cell_offset = t_offset;
        t_column_index = 0;
        while (t_success && t_cell_offset <= t_row_found . offset)
        {
            // Find the end of this cell
            if (!t_column_known || (t_column_exists && t_column_found . offset < t_cell_offset))
            {
                t_column_exists = OXTStringFind(p_string, OXTRangeMake(t_cell_offset, UINDEX_MAX), t_column_delim, ctxt . GetStringComparisonType(), &t_column_found);
                t_column_known = true;
            }
            
            OXTRange t_cell_found;
            t_cell_found = t_column_found;
            if (!t_column_exists || t_cell_found . offset > t_row_found . offset)
            {
                t_cell_found . offset = t_row_found . offset;
                // AL-2014-08-04: [[ Bug 13090 ]] Make sure cell offset is incremented eventually when the delimiter is not found
                t_cell_found . length = 1;
            }
            
            // Check that the output array has a slot for this column
            if (t_temp_array.Size() <= t_column_index && !t_temp_array.Extend(t_column_index + 1))
            {
                t_success = false;
                break;
            }
            
            // Check that a string has been created to store this column
            OXTRange t_range;
            t_range = OXTRangeMakeMinMax(t_cell_offset, t_cell_found . offset);
            if (t_temp_array[t_column_index] == nil)
            {
                t_success = OXTStringCreateMutable(0, t_temp_array[t_column_index]);
                
                // AL-2014-08-04: [[ Bug 13090 ]] If we are creating a new column, make sure we pad with empty cells 'above' this one
                uindex_t t_rows = t_row_index;
                while (t_success && t_rows--)
                    t_success = OXTStringAppend(t_temp_array[t_column_index], t_row_delim);
                
                if (t_success)
                    t_success = OXTStringAppendFormat(t_temp_array[t_column_index], "%*@", &t_range, p_string);
            }
            else
            {
                // AL-2014-06-12: [[ Bug 12610 ]] Range parameter to OXTStringFormat must be a pointer to an OXTRange
                t_success = OXTStringAppendFormat(t_temp_array[t_column_index], "%@%*@", t_row_delim, &t_range, p_string);
            }
            
            // Next cell
            t_column_index++;
            t_cell_offset = t_cell_found . offset + t_cell_found . length;
        }
        
        // AL-2014-08-04: [[ Bug 13090 ]] Pad the rest of this row with empty cells
        index_t t_pad_number;
        t_pad_number = t_temp_array . Size() - t_column_index;
        if (t_success && t_pad_number > 0)
        {
            while (t_success && t_pad_number--)
                t_success = OXTStringAppend(t_temp_array[t_column_index++], t_row_delim);
        }
        
        // Next row
        t_row_index++;
        t_offset = t_row_found . offset + t_row_found . length;
    }
    
    // Convert the temporary array into a "proper" array
    for (uindex_t i = 0; i < t_temp_array.Size() && t_success; i++)
    {
        t_success = OXTArrayStoreValueAtIndex(*t_array, i + 1, t_temp_array[i]);
        OXTValueRelease(t_temp_array[i]);
    }

    if (t_success)
        t_success = OXTArrayCopy(*t_array, r_array);
    
    if (!t_success)
        ctxt . Throw();
}

void OXTArraysExecSplitAsSet(OXTExecContext& ctxt, OXTStringRef p_string, OXTStringRef p_element_delimiter, OXTArrayRef& r_array)
{
	// Split the incoming string into its components
    OXTAutoArrayRef t_keys;
    if (!OXTStringSplit(p_string, p_element_delimiter, nil, ctxt . GetStringComparisonType(), &t_keys))
    {
        ctxt . Throw();
        return;
    }
    
    // The new array, with keys equal to the components of the string
    OXTAutoArrayRef t_array;
    if (!OXTArrayCreateMutable(&t_array))
    {
        ctxt . Throw();
        return;
    }
    
    OXTNameRef t_key_ignored;
    OXTValueRef t_value;
    uintptr_t t_iterator = 0;
    while (OXTArrayIterate(*t_keys, t_iterator, t_key_ignored, t_value))
    {
        // The value stored at each key is a boolean "true"
        OXTNewAutoNameRef t_keyname;
        if (!ctxt . ConvertToName(t_value, &t_keyname)
            || !OXTArrayStoreValue(*t_array, ctxt . GetCaseSensitive(), *t_keyname, kOXTTrue))
        {
            ctxt . Throw();
            return;
        }
        
    }
    
    if (!OXTArrayCopy(*t_array, r_array))
        ctxt . Throw();
}

////////////////////////////////////////////////////////////////////////////////

//
// Semantics of 'union tLeft with tRight [recursively]'
// 
// repeat for each key tKey in tRight
//    if tKey is not among the keys of tLeft then
//        put tRight[tKey] into tLeft[tKey]
//    else if tRecursive then
//        union tLeft[tKey] with tRight[tKey] recursively
//    end if
// end repeat
//
// if right is not an array then no-op
// else if left is not an array then left = right
//
// Semantics of 'symmetric difference tLeft with tRight'
// 
// repeat for each key tKey in tRight
//    if tKey is among the keys of tLeft then
//        delete tLeft[tKey]
//    else if tKey is not among the keys of tLeft then
//        put tRight[tKey] into tLeft[tKey]
//    end if
// end repeat
//
// if right is not an array then no-op
// else if left is not an array then left = right
//

enum OXTArrayDoUnionOp
{
    kOXTArrayDoUnionOpUnion,
    kOXTArrayDoUnionOpUnionRecursively,
    kOXTArrayDoUnionOpSymmetricDifference,
};

static void OXTArraysDoUnion(OXTExecContext& ctxt, OXTValueRef p_dst, OXTValueRef p_src, OXTArrayDoUnionOp p_op, OXTValueRef& r_result)
{
    if (!OXTValueIsArray(p_src))
    {
        r_result = OXTValueRetain(p_dst);
        return;
    }
    
    if (!OXTValueIsArray(p_dst))
    {
        r_result = OXTValueRetain(p_src);
        return;
        
    }
    
    if (OXTExecIsTooDeep(ctxt))
        return;
    
    OXTArrayRef t_src_array;
    t_src_array = (OXTArrayRef)p_src;
    
    OXTArrayRef t_dst_array;
    t_dst_array = (OXTArrayRef)p_dst;
    
    OXTAutoArrayRef t_result;
    if (!OXTArrayMutableCopy(t_dst_array, &t_result))
        return;
    
    OXTNameRef t_key;
    OXTValueRef t_src_value;
    OXTValueRef t_dst_value;
    uintptr_t t_iterator;
    t_iterator = 0;
    
	while(OXTArrayIterate(t_src_array, t_iterator, t_key, t_src_value))
	{
        bool t_key_exists;
        t_key_exists = OXTArrayFetchValue(t_dst_array, ctxt . GetCaseSensitive(), t_key, t_dst_value);

        if (!t_key_exists)
        {
            if (!OXTArrayStoreValue(*t_result, ctxt . GetCaseSensitive(), t_key, t_src_value))
            {
                ctxt . Throw();
                return;
            }
        }
        else if (p_op == kOXTArrayDoUnionOpUnionRecursively)
        {
            OXTAutoValueRef t_recursive_result;
            OXTArraysDoUnion(ctxt, t_dst_value, t_src_value, p_op, &t_recursive_result);
            if (ctxt . HasError())
                return;
            
            if (!OXTArrayStoreValue(*t_result, ctxt . GetCaseSensitive(), t_key, *t_recursive_result))
            {
                ctxt . Throw();
                return;
            }
        }
        else if (p_op == kOXTArrayDoUnionOpSymmetricDifference)
        {
            if (!OXTArrayRemoveValue(*t_result, ctxt.GetCaseSensitive(), t_key))
            {
                ctxt.Throw();
                return;
            }
        }
	}
    
    r_result = OXTValueRetain(*t_result);
}

//
// Semantics of 'intersect tLeft with tRight [recursively]'
// 
// repeat for each key tKey in tLeft
//    if tKey is not among the keys of tRight then
//        delete variable tLeft[tKey]
//    else if tRecursive then
//        intersect tLeft[tKey] with tRight[tKey] recursively
//    end if
// end repeat
//
// if left is not an array then no-op
// else if right is not an array then left = empty
//
// Semantics of 'difference tLeft with tRight'
// 
// repeat for each key tKey in tLeft
//    if tKey is among the keys of tRight then
//        delete variable tLeft[tKey]
//    end if
// end repeat
//
// if left is not an array then no-op
// else if right is not an array then no-op

enum OXTArrayDoIntersectOp
{
    kOXTArrayDoIntersectOpIntersect,
    kOXTArrayDoIntersectOpIntersectRecursively,
    kOXTArrayDoIntersectOpDifference,
};

static void OXTArraysDoIntersect(OXTExecContext& ctxt, OXTValueRef p_dst, OXTValueRef p_src, OXTArrayDoIntersectOp p_op, OXTValueRef& r_result)
{
    if (!OXTValueIsArray(p_dst))
    {
        r_result = OXTValueRetain(p_dst);
        return;
        
    }

    if (!OXTValueIsArray(p_src))
    {
        if (p_op != kOXTArrayDoIntersectOpDifference)
        {
            r_result = OXTValueRetain(kOXTEmptyString);
        }
        else
        {
            r_result = OXTValueRetain(p_dst);
        }
        return;
    }
    
    if (OXTExecIsTooDeep(ctxt))
        return;
    
    OXTArrayRef t_dst_array;
    t_dst_array = (OXTArrayRef)p_dst;
    
    OXTArrayRef t_src_array;
    t_src_array = (OXTArrayRef)p_src;
    
    OXTAutoArrayRef t_result;
    if (!OXTArrayMutableCopy(t_dst_array, &t_result))
        return;
    
    OXTNameRef t_key;
    OXTValueRef t_src_value;
    OXTValueRef t_dst_value;
    uintptr_t t_iterator;
    t_iterator = 0;
    
    while(OXTArrayIterate(t_dst_array, t_iterator, t_key, t_dst_value))
    {
        bool t_key_exists;
        t_key_exists = OXTArrayFetchValue(t_src_array, ctxt . GetCaseSensitive(), t_key, t_src_value);

        if (t_key_exists == (p_op == kOXTArrayDoIntersectOpDifference))
        {
            if (!OXTArrayRemoveValue(*t_result, ctxt . GetCaseSensitive(), t_key))
            {
                ctxt . Throw();
                return;
            }
        }
        else if (p_op == kOXTArrayDoIntersectOpIntersectRecursively)
        {
            OXTAutoValueRef t_recursive_result;
            OXTArraysDoIntersect(ctxt, t_dst_value, t_src_value, p_op, &t_recursive_result);
            
            if (ctxt . HasError())
                return;
            
            if (!OXTArrayStoreValue(*t_result, ctxt . GetCaseSensitive(), t_key, *t_recursive_result))
                return;
        }
    }
    
    r_result = OXTValueRetain(*t_result);
}

void OXTArraysExecUnion(OXTExecContext& ctxt, OXTValueRef p_dst, OXTValueRef p_src, OXTValueRef& r_result)
{
    OXTArraysDoUnion(ctxt, p_dst, p_src, kOXTArrayDoUnionOpUnion, r_result);
}

void OXTArraysExecUnionRecursively(OXTExecContext& ctxt, OXTValueRef p_dst, OXTValueRef p_src, OXTValueRef& r_result)
{
    OXTArraysDoUnion(ctxt, p_dst, p_src, kOXTArrayDoUnionOpUnionRecursively, r_result);
}

void OXTArraysExecSymmetricDifference(OXTExecContext& ctxt, OXTValueRef p_dst, OXTValueRef p_src, OXTValueRef& r_result)
{
    OXTArraysDoUnion(ctxt, p_dst, p_src, kOXTArrayDoUnionOpSymmetricDifference, r_result);
}

void OXTArraysExecIntersect(OXTExecContext& ctxt, OXTValueRef p_dst, OXTValueRef p_src, OXTValueRef& r_result)
{
    OXTArraysDoIntersect(ctxt, p_dst, p_src, kOXTArrayDoIntersectOpIntersect, r_result);
}

void OXTArraysExecIntersectRecursively(OXTExecContext& ctxt, OXTValueRef p_dst, OXTValueRef p_src, OXTValueRef& r_result)
{
    OXTArraysDoIntersect(ctxt, p_dst, p_src, kOXTArrayDoIntersectOpIntersectRecursively, r_result);
}

void OXTArraysExecDifference(OXTExecContext& ctxt, OXTValueRef p_dst, OXTValueRef p_src, OXTValueRef& r_result)
{
    OXTArraysDoIntersect(ctxt, p_dst, p_src, kOXTArrayDoIntersectOpDifference, r_result);
}


////////////////////////////////////////////////////////////////////////////////

bool OXTArraysSplitIndexes(OXTNameRef p_key, integer_t*& r_indexes, uindex_t& r_count, bool& r_all_integers)
{
	OXTStringRef t_string = OXTNameGetString(p_key);
	uindex_t t_string_len = OXTStringGetLength(t_string);
	if (t_string_len == 0)
	{
		r_indexes = nil;
		r_count = 0;
		return true;
	}
	
	OXTAutoArray<integer_t> t_indexes;
	r_all_integers = true;
    
    uindex_t t_start, t_finish;    
    t_start = 0;
    t_finish = 0;
    
	for(;;)
	{
        if (!OXTStringFirstIndexOfChar(t_string, ',', t_start, kOXTCompareExact, t_finish))
            t_finish = t_string_len;
		
        OXTAutoStringRef t_substring;
        if (!OXTStringCopySubstring(t_string, OXTRangeMakeMinMax(t_start, t_finish), &t_substring))
			return false;
		
        OXTAutoNumberRef t_number;
#ifdef FIX_ANOMALY_21476_STRICT_EXTENTS
        if (!OXTNumberParseInteger(*t_substring, &t_number))
#endif
        if (!OXTNumberParse(*t_substring, &t_number))
        {
            if (!t_indexes . Push(0))
				return false;
			
            r_all_integers = false;
            break;
        }
        
        if (!t_indexes . Push(OXTNumberFetchAsInteger(*t_number)))
			return false;
			
		if (t_finish >= t_string_len)
			break;

		t_start = t_finish + 1;
	}
	
	t_indexes . Take(r_indexes, r_count);
	return true;
}

struct array_extent_t
{
	integer_t min;
	integer_t max;
};

bool OXTArraysCopyExtents(OXTArrayRef self, array_extent_t*& r_extents, uindex_t& r_count)
{
	uintptr_t t_index = 0;
	OXTNameRef t_key;
	OXTValueRef t_value;

	bool t_has_extents = false;
	uindex_t t_dimensions = 0;
	OXTAutoArray<array_extent_t> t_extents;

	while (OXTArrayIterate(self, t_index, t_key, t_value))
	{
		OXTAutoCustomPointer<index_t,OXTMemoryDeleteArray> t_indexes;
		uindex_t t_index_count;
		bool t_all_integers = false;
		if (!OXTArraysSplitIndexes(t_key, &t_indexes, t_index_count, t_all_integers))
			return false;

		if (!t_all_integers || t_index_count == 0)
		{
			t_has_extents = false;
			break;
		}

		if (!t_has_extents)
		{
			t_dimensions = t_index_count;

			t_has_extents = true;
			
			if (!t_extents.New(t_dimensions))
				return false;
			for (uindex_t i = 0; i < t_dimensions; i++)
				t_extents[i].min = t_extents[i].max = (*t_indexes)[i];
		}
		else
		{
			if (t_dimensions != t_index_count)
			{
				t_has_extents = false;
				break;
			}
			for (uindex_t i = 0; i < t_dimensions; i++)
			{
				integer_t t_number = (*t_indexes)[i];
				if (t_number > t_extents[i].max)
					t_extents[i].max = t_number;
				if (t_number < t_extents[i].min)
					t_extents[i].min = t_number;
			}
		}
	}

	if (!t_has_extents)
	{
		r_extents = nil;
		r_count = 0;
		return true;
	}

	t_extents.Take(r_extents, r_count);
	return true;
}

bool OXTArraysCopyExtents(OXTArrayRef self, OXTListRef& r_list)
{
	OXTAutoArray<array_extent_t> t_extents;
	if (!OXTArraysCopyExtents(self, t_extents.PtrRef(), t_extents.SizeRef()))
		return false;

	uindex_t t_dimensions = t_extents.Size();

	if (t_dimensions == 0)
	{
		r_list = OXTValueRetain(kOXTEmptyList);
		return true;
	}

	OXTAutoListRef t_list;
	if (!OXTListCreateMutable('\n', &t_list))
		return false;

	for (uindex_t i = 0; i < t_dimensions; i++)
	{
		OXTAutoStringRef t_string;
		if (!OXTStringFormat(&t_string, "%d,%d", t_extents[i].min, t_extents[i].max))
			return false;
		if (!OXTListAppend(*t_list, *t_string))
			return false;
	}

	return OXTListCopy(*t_list, r_list);
}

void OXTArraysEvalExtents(OXTExecContext& ctxt, OXTArrayRef p_array, OXTStringRef& r_string)
{
	OXTAutoListRef t_list;
	if (OXTArraysCopyExtents(p_array, &t_list) &&
		OXTListCopyAsString(*t_list, r_string))
		return;

	ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

struct matrix_t
{
	integer_t rows, row_offset;
	integer_t columns, column_offset;

	// The values stand after it (OXTMatrixNew)
	real64_t *GetValues(void) { return reinterpret_cast<real64_t *>(this + 1); }
};

static_assert(sizeof(matrix_t) % sizeof(real64_t) == 0, "the values of a matrix are not aligned");

inline bool OXTMatrixNew(integer_t p_rows, integer_t p_cols, integer_t p_row_offset, integer_t p_col_offset, matrix_t*& r_matrix)
{
	if (!OXTMemoryNew(sizeof(matrix_t) + sizeof(real64_t) * p_rows * p_cols, (void*&)r_matrix))
		return false;

	r_matrix->columns = p_cols;
	r_matrix->column_offset = p_col_offset;

	r_matrix->rows = p_rows;
	r_matrix->row_offset = p_row_offset;

	return true;
}

inline real64_t& OXTMatrixEntry(matrix_t *m, integer_t r, integer_t c)
{
	return m->GetValues()[r * m->columns + c];
}


#define extent_size(x) (x.max - x.min + 1)
bool OXTArraysCopyMatrix(OXTExecContext& ctxt, OXTArrayRef self, matrix_t*& r_matrix)
{
	OXTAutoArray<array_extent_t> t_extents;
	if (!OXTArraysCopyExtents(self, t_extents.PtrRef(), t_extents.SizeRef()) ||
		t_extents.Size() != 2)
		return false;

	integer_t t_rows = extent_size(t_extents[0]);
	integer_t t_cols = extent_size(t_extents[1]);

	integer_t t_row_offset = t_extents[0].min;
	integer_t t_col_offset = t_extents[1].min;

	if (OXTArrayGetCount(self) != (uindex_t) t_rows * t_cols)
		return false;

	OXTAutoMallocPointer<matrix_t> t_matrix;
	if (!OXTMatrixNew(t_rows, t_cols, t_row_offset, t_col_offset, &t_matrix))
		return false;

	for (integer_t row = 0; row < t_rows; row++)
	{
		for (integer_t col = 0; col < t_cols; col++)
		{
			OXTAutoStringRef t_string;
			OXTNewAutoNameRef t_name;
			OXTValueRef t_value;
			if (!OXTStringFormat(&t_string, "%d,%d", row + t_row_offset, col + t_col_offset) ||
				!OXTNameCreate(*t_string, &t_name) ||
				!OXTArrayFetchValue(self, true, *t_name, t_value) ||
				!ctxt.ConvertToReal(t_value, OXTMatrixEntry(*t_matrix, row, col)))
				return false;
		}
	}

	t_matrix.Take(r_matrix);
	return true;
}

bool OXTArraysCreateWithMatrix(matrix_t *p_matrix, OXTArrayRef& r_array)
{
	OXTAutoArrayRef t_array;
	if (!OXTArrayCreateMutable(&t_array))
		return false;

	for (integer_t r = 0; r < p_matrix->rows; r++)
	{
		for (integer_t c = 0; c < p_matrix->columns; c++)
		{
			OXTAutoStringRef t_string;
			OXTNewAutoNameRef t_key;
			OXTAutoNumberRef t_value;
			if (!OXTStringFormat(&t_string, "%d,%d", r + p_matrix->row_offset, c + p_matrix->column_offset) ||
				!OXTNameCreate(*t_string, &t_key) ||
				!OXTNumberCreateWithReal(OXTMatrixEntry(p_matrix, r, c), &t_value) ||
				!OXTArrayStoreValue(*t_array, true, *t_key, *t_value))
				return false;
		}
	}

	return OXTArrayCopy(*t_array, r_array);
}

bool OXTMatrixMultiply(matrix_t *p_a, matrix_t *p_b, matrix_t*& r_c)
{
	if (p_a->columns != p_b->rows ||
		p_a->column_offset != p_b->column_offset ||
		p_a->row_offset != p_b->row_offset)
		return false;

	OXTAutoMallocPointer<matrix_t> t_c;
	if (!OXTMatrixNew(p_a->rows, p_b->columns, p_a->row_offset, p_a->column_offset, &t_c))
		return false;

	for (index_t i = 0; i < p_a->rows; i++)
	{
		for (index_t j = 0; j < p_b->columns; j++)
		{
			real64_t t_total = 0;
			for (index_t k = 0; k < p_a->columns; k++)
				t_total += OXTMatrixEntry(p_a, i, k) * OXTMatrixEntry(p_b, k, j);
			OXTMatrixEntry(*t_c, i, j) = t_total;
		}
	}

	t_c.Take(r_c);
	return true;
}

void OXTArraysEvalMatrixMultiply(OXTExecContext& ctxt, OXTArrayRef p_left, OXTArrayRef p_right, OXTArrayRef& r_result)
{
	// MW-2014-03-14: [[ Bug 11924 ]] If both are empty arrays, then the result
	//   is empty.
    if (OXTArrayIsEmpty(p_left) && OXTArrayIsEmpty(p_right))
    {
        r_result = OXTValueRetain(kOXTEmptyArray);
        return;
    }
    
    // MW-2014-03-14: [[ Bug 11924 ]] If either array is empty, then its a mismatch.
	OXTAutoMallocPointer<matrix_t> t_left, t_right, t_product;
	if (OXTArrayIsEmpty(p_left) || OXTArrayIsEmpty(p_right) ||
        !OXTArraysCopyMatrix(ctxt, p_left, &t_left) || !OXTArraysCopyMatrix(ctxt, p_right, &t_right) ||
		!OXTMatrixMultiply(*t_left, *t_right, &t_product))
	{
		ctxt.LegacyThrow(EE_MATRIXMULT_MISMATCH);
		return;
	}

	if (OXTArraysCreateWithMatrix(*t_product, r_result))
		return;

	ctxt.Throw();
}

void OXTArraysEvalVectorDotProduct(OXTExecContext& ctxt, OXTArrayRef p_left, OXTArrayRef p_right, double& r_result)
{
    double t_sum = 0.0;
    
    OXTNameRef t_key;
    OXTValueRef t_value;
    uintptr_t t_index = 0;
    while (OXTArrayIterate(p_left, t_index, t_key, t_value))
    {
        OXTValueRef t_other_value;
        double t_number, t_other_number;
        if (!ctxt . ConvertToReal(t_value, t_number) ||
            !OXTArrayFetchValue(p_right, ctxt.GetCaseSensitive(), t_key, t_other_value) ||
            !ctxt . ConvertToReal(t_other_value, t_other_number))
        {
            ctxt . LegacyThrow(EE_VECTORDOT_MISMATCH);
            return;
        }

        t_sum += t_number * t_other_number;
    }
    
    r_result = t_sum;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTArraysCopyTransposed(OXTArrayRef self, OXTArrayRef& r_transposed)
{
	OXTAutoArray<array_extent_t> t_extents;
	if (!OXTArraysCopyExtents(self, t_extents.PtrRef(), t_extents.SizeRef()) ||
		t_extents.Size() != 2)
		return false;

	integer_t t_rows = extent_size(t_extents[0]);
	integer_t t_cols = extent_size(t_extents[1]);

	integer_t t_row_end = t_extents[0].min + t_rows;
	integer_t t_col_end = t_extents[1].min + t_cols;

	if (OXTArrayGetCount(self) != (uindex_t) t_rows * t_cols)
		return false;

	OXTAutoArrayRef t_transposed;
	if (!OXTArrayCreateMutable(&t_transposed))
		return false;

	for (integer_t r = t_extents[0].min; r < t_row_end; r++)
	{
		for (integer_t c = t_extents[1].min; c < t_col_end; c++)
		{
			OXTAutoStringRef t_src_string, t_dst_string;
			OXTNewAutoNameRef t_src_name, t_dst_name;
			OXTValueRef t_value;
			if (!OXTStringFormat(&t_src_string, "%d,%d", r, c) ||
				!OXTStringFormat(&t_dst_string, "%d,%d", c, r))
				return false;
			if (!OXTNameCreate(*t_src_string, &t_src_name) ||
				!OXTNameCreate(*t_dst_string, &t_dst_name))
				return false;
			if (!OXTArrayFetchValue(self, true, *t_src_name, t_value) ||
				!OXTArrayStoreValue(*t_transposed, true, *t_dst_name, t_value))
				return false;
		}
	}

	return OXTArrayCopy(*t_transposed, r_transposed);
}

void OXTArraysEvalTransposeMatrix(OXTExecContext& ctxt, OXTArrayRef p_matrix, OXTArrayRef& r_result)
{
	if (!OXTArraysCopyTransposed(p_matrix, r_result))
		ctxt.LegacyThrow(EE_TRANSPOSE_MISMATCH);
}

////////////////////////////////////////////////////////////////////////////////

void OXTArraysEvalIsAnArray(OXTExecContext& ctxt, OXTValueRef p_value, bool& r_result)
{
    // FG-2014-10-21: [[ Bugfix 13737 ]] An array is only an array if it has at
    // least one key (i.e the empty array is not an array...)
    r_result = OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeArray
        && OXTArrayGetCount((OXTArrayRef)p_value) > 0;
}

void OXTArraysEvalIsNotAnArray(OXTExecContext& ctxt, OXTValueRef p_value, bool& r_result)
{
    OXTArraysEvalIsAnArray(ctxt, p_value, r_result);
    r_result = !r_result;
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: LiveCode 11's sequences and dictionaries. An array's kind is
// read from its keys, and from its mark (OXTArrayKindMark) where the keys
// cannot say: an empty array is a sequence or a dictionary only when it was
// made one ("[]", "{}", "as a sequence"), as an empty array is no array to
// "is an array", and an array with keys 1 to N is strictly a dictionary
// only when it was made one. An array with no mark is what its keys make
// it, so that every array made before has the kind its keys give it.

// Whether the value is an array with a kind: one with elements, or an empty
// one that was made a sequence or a dictionary
static bool OXTArraysHasKind(OXTValueRef p_value)
{
    if (OXTValueGetTypeCode(p_value) != kOXTValueTypeCodeArray)
        return false;
    OXTArrayRef t_array = static_cast<OXTArrayRef>(p_value);
    return OXTArrayGetCount(t_array) > 0 ||
        OXTArrayGetKindMark(t_array) != kOXTArrayKindMarkNone;
}

// "is a sequence": keys 1 to N with no gaps, or "[]"
void OXTArraysEvalIsASequence(OXTExecContext& ctxt, OXTValueRef p_value, bool& r_result)
{
    r_result = false;
    if (!OXTArraysHasKind(p_value))
        return;
    OXTArrayRef t_array = static_cast<OXTArrayRef>(p_value);
    if (OXTArrayGetCount(t_array) == 0)
        r_result = OXTArrayGetKindMark(t_array) == kOXTArrayKindMarkSequence;
    else
        r_result = OXTArrayIsSequence(t_array);
}

// "is a dictionary": any array with a kind (a sequence is a dictionary too,
// whose keys are 1 to N)
void OXTArraysEvalIsADictionary(OXTExecContext& ctxt, OXTValueRef p_value, bool& r_result)
{
    r_result = OXTArraysHasKind(p_value);
}

// "is a numeric sequence": integer keys with no gaps, from any first one
void OXTArraysEvalIsANumericSequence(OXTExecContext& ctxt, OXTValueRef p_value, bool& r_result)
{
    r_result = false;
    if (!OXTArraysHasKind(p_value))
        return;
    OXTArrayRef t_array = static_cast<OXTArrayRef>(p_value);
    if (OXTArrayGetCount(t_array) == 0)
        r_result = OXTArrayGetKindMark(t_array) == kOXTArrayKindMarkSequence;
    else
    {
        index_t t_start;
        r_result = OXTArrayIsNumericSequence(t_array, t_start);
    }
}

// "is strictly a sequence": a sequence not made a dictionary
void OXTArraysEvalIsStrictlyASequence(OXTExecContext& ctxt, OXTValueRef p_value, bool& r_result)
{
    OXTArraysEvalIsASequence(ctxt, p_value, r_result);
    if (r_result)
        r_result = OXTArrayGetKindMark(static_cast<OXTArrayRef>(p_value)) != kOXTArrayKindMarkDictionary;
}

// "is strictly a dictionary": an array with a kind that is no sequence, or
// was made a dictionary
void OXTArraysEvalIsStrictlyADictionary(OXTExecContext& ctxt, OXTValueRef p_value, bool& r_result)
{
    r_result = false;
    if (!OXTArraysHasKind(p_value))
        return;
    if (OXTArrayGetKindMark(static_cast<OXTArrayRef>(p_value)) == kOXTArrayKindMarkDictionary)
    {
        r_result = true;
        return;
    }
    bool t_sequence;
    OXTArraysEvalIsASequence(ctxt, p_value, t_sequence);
    r_result = !t_sequence;
}

////////////////////////////////////////////////////////////////////////////////

void OXTArraysEvalIsAmongTheKeysOf(OXTExecContext& ctxt, OXTNameRef p_key, OXTArrayRef p_array, bool& r_result)
{
	OXTValueRef t_value;
	r_result = OXTArrayFetchValue(p_array, ctxt.GetCaseSensitive(), p_key, t_value);
}

void OXTArraysEvalIsNotAmongTheKeysOf(OXTExecContext& ctxt, OXTNameRef p_key, OXTArrayRef p_array, bool& r_result)
{
	OXTArraysEvalIsAmongTheKeysOf(ctxt, p_key, p_array, r_result);
	r_result = !r_result;
}

////////////////////////////////////////////////////////////////////////////////

void OXTArraysExecFilter(OXTExecContext& ctxt, OXTArrayRef p_source, bool p_without, OXTPatternMatcher *p_matcher, bool p_match_key, OXTArrayRef &r_result)
{
    OXTAutoArrayRef t_result;
    if (!OXTArrayMutableCopy(p_source, &t_result))
        return;
    
    OXTNameRef t_key;
    OXTValueRef t_value;
    uintptr_t t_iterator;
    t_iterator = 0;
    
    while(OXTArrayIterate(p_source, t_iterator, t_key, t_value))
    {
        bool t_match = p_matcher -> match(ctxt, t_key, p_match_key);
        
        if ((t_match && p_without) || (!t_match && !p_without))
        {
            if (!OXTArrayRemoveValue(*t_result, ctxt . GetCaseSensitive(), t_key))
            {
                ctxt . Throw();
                return;
            }

        }
    }
    
    r_result = OXTValueRetain(*t_result);
}

void OXTArraysExecFilterWildcard(OXTExecContext& ctxt, OXTArrayRef p_source, OXTStringRef p_pattern, bool p_without, bool p_match_keys, OXTArrayRef &r_result)
{
    // Create the pattern matcher
    OXTWildcardMatcher t_matcher(p_pattern, p_source, ctxt . GetStringComparisonType());
    
    OXTArraysExecFilter(ctxt, p_source, p_without, &t_matcher, p_match_keys, r_result);
}

void OXTArraysExecFilterRegex(OXTExecContext& ctxt, OXTArrayRef p_source, OXTStringRef p_pattern, bool p_without, bool p_match_keys, OXTArrayRef &r_result)
{
    // Create the pattern matcher
    OXTRegexMatcher t_matcher(p_pattern, p_source, ctxt . GetStringComparisonType());
    
    OXTAutoStringRef t_regex_error;
    if (!t_matcher.compile(&t_regex_error))
    {
        ctxt . LegacyThrow(EE_MATCH_BADPATTERN);
        return;
    }
    
    OXTArraysExecFilter(ctxt, p_source, p_without, &t_matcher, p_match_keys, r_result);
}

void OXTArraysExecFilterExpression(OXTExecContext& ctxt, OXTArrayRef p_source, OXTExpression* p_expression, bool p_without, bool p_match_keys, OXTArrayRef &r_result)
{
    // Create the pattern matcher
    OXTExpressionMatcher t_matcher(p_expression, p_source, ctxt . GetStringComparisonType());
    
    OXTArraysExecFilter(ctxt, p_source, p_without, &t_matcher, p_match_keys, r_result);
}

////////////////////////////////////////////////////////////////////////////////
