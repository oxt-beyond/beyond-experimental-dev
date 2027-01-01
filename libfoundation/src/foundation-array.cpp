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
#include <foundation-stdlib.h>

#include "foundation-private.h"

////////////////////////////////////////////////////////////////////////////////

// Creates an indirect mutable array with contents.
static bool __OXTArrayCreateIndirect(__OXTArray *contents, __OXTArray*& r_array);

// Returns the index of the table size of the array.
static uindex_t __OXTArrayGetTableSizeIndex(__OXTArray *self);

// Returns true if the array is indirect.
static bool __OXTArrayIsIndirect(__OXTArray *self);

// Replaces all the values in the array with immutable copies.
static bool __OXTArrayMakeContentsImmutable(__OXTArray *self);

// Creates an immutable array from this one, changing 'self' to indirect.
static bool __OXTArrayMakeIndirect(__OXTArray *self);

// Ensures the given mutable but indirect array is direct.
static bool __OXTArrayResolveIndirect(__OXTArray *self);

// Rehash the table adjusting capacity by delta.
static bool __OXTArrayRehash(__OXTArray *self, index_t by);

// Returns the number of entries in the key-value table for the array.
static uindex_t __OXTArrayGetTableSize(__OXTArray *self);

// Sets the index of the table's size in the array's flags.
static void __OXTArraySetTableSizeIndex(__OXTArray *self, uindex_t p_new_index);

// Returns the maximum number of entries for a given array size that minimises rehashing.
static uindex_t __OXTArrayGetTableCapacity(__OXTArray *self);

// Looks for a key-value slot in the array with the given key. If the key was
// found 'true' is returned; otherwise 'false'. On return 'slot' will be the
// slot in which the key is found, could be placed, or UINDEX_MAX if there is
// no more room (and the key isn't there).
static bool __OXTArrayFindKeyValueSlot(__OXTArray *self, bool case_sensitive, OXTNameRef key, uindex_t& r_slot);

// Remembers how far from its first slot a key had to go that is put into that
// slot.
static void __OXTArrayNoteKeyAt(__OXTArray *self, OXTNameRef key, uindex_t slot);

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTArrayCreate(bool p_case_sensitive, const OXTNameRef *p_keys, const OXTValueRef *p_values, uindex_t p_length, OXTArrayRef& r_array)
{
	if (p_length == 0)
	{
		if (nil != kOXTEmptyArray)
		{
			r_array = OXTValueRetain(kOXTEmptyArray);
			return true;
		}
	}
	else
	{
		OXTAssert(nil != p_keys);
		OXTAssert(nil != p_values);
	}

	bool t_success;
	t_success = true;

	OXTArrayRef t_array;
	t_array = nil;
	if (t_success)
		t_success = OXTArrayCreateMutable(t_array);

	if (t_success)
		for(uindex_t i = 0; i < p_length && t_success; i++)
			t_success = OXTArrayStoreValue(t_array, p_case_sensitive, p_keys[i], p_values[i]);

	if (t_success)
		return OXTArrayCopyAndRelease(t_array, r_array);

	OXTValueRelease(t_array);
	return false;
}

OXT_DLLEXPORT_DEF
bool OXTArrayCreateMutable(OXTArrayRef& r_array)
{
	if (!__OXTValueCreate(kOXTValueTypeCodeArray, r_array))
		return false;

	r_array -> flags |= kOXTArrayFlagIsMutable;

	return true;
}	

OXT_DLLEXPORT_DEF
bool OXTArrayCopy(OXTArrayRef self, OXTArrayRef& r_new_array)
{
	__OXTAssertIsArray(self);

	// If we aren't mutable, then we can just copy directly.
	if (!OXTArrayIsMutable(self))
	{
		r_new_array = OXTValueRetain(self);
		return true;
	}

	// If we mutable, but still indirect just take the contents array.
	if (__OXTArrayIsIndirect(self))
	{
		r_new_array = OXTValueRetain(self -> contents);
		return true;
	}

	// Make the contents immutable.
	if (!__OXTArrayMakeContentsImmutable(self))
		return false;

	// Make the array indirect.
	if (!__OXTArrayMakeIndirect(self))
		return false;

	// Return a copy of the contents.
	r_new_array = OXTValueRetain(self -> contents);
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTArrayCopyAndRelease(OXTArrayRef self, OXTArrayRef& r_new_array)
{
	__OXTAssertIsArray(self);

	// If we aren't mutable, then new array is just us.
	if (!OXTArrayIsMutable(self))
	{
		r_new_array = self;
		return true;
	}

	// If we are indirect, then new array is the contents, we are released.
	if (__OXTArrayIsIndirect(self))
	{
		r_new_array = OXTValueRetain(self -> contents);
		OXTValueRelease(self);
		return true;
	}

	// We need to make an immutable copy, so first change all our contents
	// to immutable.
	if (!__OXTArrayMakeContentsImmutable(self))
		return false;

	// If we have a reference count of one 'self' becomes the immutable copy.
	if (self -> references == 1)
	{
		// We are no longer immutable.
		self -> flags &= ~kOXTArrayFlagIsMutable;

		// Return this as the new array.
		r_new_array = self;
		return true;
	}

	// Otherwise we must build a new indirect value.
	if (!__OXTArrayMakeIndirect(self))
		return false;

	// Reduce our reference count.
	self -> references -= 1;

	// Return a copy of the contents.
	r_new_array = OXTValueRetain(self -> contents);
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTArrayMutableCopy(OXTArrayRef self, OXTArrayRef& r_new_array)
{
	__OXTAssertIsArray(self);

	// If the array is immutable, then the new mutable array will be indirect
	// referencing it. [ non-mutable arrays cannot be indirect so self does not
	// need resolving ].
	if (!OXTArrayIsMutable(self))
		return __OXTArrayCreateIndirect(self, r_new_array);

	// If the array is already indirect, we just create a new reference to the
	// same contents.
	if (__OXTArrayIsIndirect(self))
		return __OXTArrayCreateIndirect(self -> contents, r_new_array);

	// If the array is mutable, we make it immutable and indirect and share
	// the indirect copy.
	if (!__OXTArrayMakeContentsImmutable(self))
		return false;

	// Make self indirect, and fetch its contents.
	if (!__OXTArrayMakeIndirect(self))
		return false;

	// Finally, create a new indirect array with contents of self.
	return __OXTArrayCreateIndirect(self -> contents, r_new_array);
}

OXT_DLLEXPORT_DEF
bool OXTArrayMutableCopyAndRelease(OXTArrayRef self, OXTArrayRef& r_new_array)
{
	__OXTAssertIsArray(self);

	// (A unique value is one that others may get at any time, so it can't be the
	// one that changes.)
	if (self -> references == 1 && !OXTValueIsUnique(self))
	{
		if (!OXTArrayIsMutable(self))
			self -> flags |= kOXTArrayFlagIsMutable;

		r_new_array = self;
		return true;
	}

	if (!OXTArrayMutableCopy(self, r_new_array))
		return false;

	self -> references -= 1;
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTArrayApply(OXTArrayRef self, OXTArrayApplyCallback p_callback, void *p_context)
{
	__OXTAssertIsArray(self);
	OXTAssert(nil != p_callback);

	// Make sure we are iterating over the correct contents.
	OXTArrayRef t_contents;
	if (!__OXTArrayIsIndirect(self))
		t_contents = self;
	else
		t_contents = self -> contents;

	uindex_t t_used;
	t_used = t_contents -> key_value_count;

	uindex_t t_count;
	t_count = __OXTArrayGetTableSize(t_contents);
	for(uindex_t i = 0; t_used > 0 && i < t_count; i++)
	{
		if (t_contents -> key_values[i] . value == UINTPTR_MIN || t_contents -> key_values[i] . value == UINTPTR_MAX)
			continue;

		if (!p_callback(p_context, self, t_contents -> key_values[i] . key, (OXTValueRef)t_contents -> key_values[i] . value))
			return false;

		t_used -= 1;
	}

	return true;
}

OXT_DLLEXPORT_DEF
bool OXTArrayIterate(OXTArrayRef self, uintptr_t& x_iterator, OXTNameRef& r_key, OXTValueRef& r_value)
{
	__OXTAssertIsArray(self);

	// Make sure we are iterating over the correct contents.
	OXTArrayRef t_contents;
	if (!__OXTArrayIsIndirect(self))
		t_contents = self;
	else
		t_contents = self -> contents;

	uindex_t t_count;
	t_count = __OXTArrayGetTableSize(t_contents);
	if (x_iterator == t_count)
		return false;

	for(uindex_t i = x_iterator; i < t_count; i += 1)
	{
		x_iterator += 1;
		if (t_contents -> key_values[i] . value != UINTPTR_MIN && t_contents -> key_values[i] . value != UINTPTR_MAX)
		{
			r_key = t_contents -> key_values[i] . key;
			r_value = (OXTValueRef)t_contents -> key_values[i] . value;
			return true;
		}
	}

	return false;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTArrayIsMutable(OXTArrayRef self)
{
	__OXTAssertIsArray(self);

	return (self -> flags & kOXTArrayFlagIsMutable) != 0;
}

OXT_DLLEXPORT_DEF
uindex_t OXTArrayGetCount(OXTArrayRef self)
{
	__OXTAssertIsArray(self);

	if (!__OXTArrayIsIndirect(self))
		return self -> key_value_count;
	return self -> contents -> key_value_count;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTArrayFetchValue(OXTArrayRef self, bool p_case_sensitive, OXTNameRef p_key, OXTValueRef& r_value)
{
	return OXTArrayFetchValueOnPath(self, p_case_sensitive, &p_key, 1, r_value);
}

// OXT-Beyond: OXTArrayFetchValueOnPath(), OXTArrayStoreValueOnPath() and
// OXTArrayRemoveValueOnPath() go down a path in a loop. They called themselves
// for each step, so an array as deep as the handlers that share it filled the
// stack of a web page.

OXT_DLLEXPORT_DEF
bool OXTArrayFetchValueOnPath(OXTArrayRef self, bool p_case_sensitive, const OXTNameRef *p_path, uindex_t p_path_length, OXTValueRef& r_value)
{
	OXTAssert(nil != p_path);
	OXTAssert(0 < p_path_length);

	for(;;)
	{
		__OXTAssertIsArray(self);
		__OXTAssertIsName(p_path[0]);

		// If the array is indirect, get the contents.
		OXTArrayRef t_contents;
		if (!__OXTArrayIsIndirect(self))
			t_contents = self;
		else
			t_contents = self -> contents;

		// Lookup the slot for the first part of the path.
		uindex_t t_slot;
		if (!__OXTArrayFindKeyValueSlot(t_contents, p_case_sensitive, p_path[0], t_slot))
			return false;

		// We found a slot successfully matching the key so get the value.
		OXTValueRef t_value;
		t_value = (OXTValueRef)t_contents -> key_values[t_slot] . value;

		// If the path length is one, then we are done.
		if (p_path_length == 1)
		{
			r_value = t_value;
			return true;
		}

		// If the value isn't an array then we can't continue with the lookup.
		if (OXTValueGetTypeCode(t_value) != kOXTValueTypeCodeArray)
			return false;

		// Otherwise, look up the next step in the path.
		self = (OXTArrayRef)t_value;
		p_path += 1;
		p_path_length -= 1;
	}
}

bool OXTArrayFetchValueOnPath(OXTArrayRef array,
                             bool case_sensitive,
                             const OXTSpan<OXTNameRef> path,
                             OXTValueRef& value)
{
    return OXTArrayFetchValueOnPath(array, case_sensitive,
                                   path.data(), path.size(),
                                   value);
}

//////////////////////

OXT_DLLEXPORT_DEF
bool OXTArrayStoreValue(OXTArrayRef self, bool p_case_sensitive, OXTNameRef p_key, OXTValueRef p_value)
{
	return OXTArrayStoreValueOnPath(self, p_case_sensitive, &p_key, 1, p_value);
}

// Make an array that has the value at the end of the path, and only that. The
// arrays are made from the end of the path to its start.
static bool __OXTArrayCreateWithValueOnPath(bool p_case_sensitive, const OXTNameRef *p_path, uindex_t p_path_length, OXTValueRef p_value, OXTArrayRef& r_array)
{
	OXTArrayRef t_array;
	t_array = nil;
	for(uindex_t i = p_path_length; i > 0; i--)
	{
		OXTArrayRef t_outer_array;
		if (!OXTArrayCreateMutable(t_outer_array))
		{
			OXTValueRelease(t_array);
			return false;
		}

		bool t_success;
		t_success = OXTArrayStoreValue(t_outer_array, p_case_sensitive, p_path[i - 1], t_array == nil ? p_value : t_array);

		// (the array that it is in keeps it)
		OXTValueRelease(t_array);
		t_array = t_outer_array;

		if (!t_success)
		{
			OXTValueRelease(t_array);
			return false;
		}
	}

	r_array = t_array;
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTArrayStoreValueOnPath(OXTArrayRef self, bool p_case_sensitive, const OXTNameRef *p_path, uindex_t p_path_length, OXTValueRef p_new_value)
{
	OXTAssert(nil != p_path);
	OXTAssert(0 < p_path_length);

	for(;;)
	{
		// The array must be mutable.
		OXTAssert(OXTArrayIsMutable(self));
		__OXTAssertIsName(p_path[0]);

		// Ensure it is not indirect.
		if (__OXTArrayIsIndirect(self))
			if (!__OXTArrayResolveIndirect(self))
				return false;

		// Lookup the slot for the first element in the path.
		bool t_found;
		uindex_t t_slot;
		t_found = __OXTArrayFindKeyValueSlot(self, p_case_sensitive, p_path[0], t_slot);
		if (t_found)
		{
			// Get the value.
			OXTValueRef t_value;
			t_value = (OXTValueRef)self -> key_values[t_slot] . value;

			// If the path length is 1, then just set the value and return.
			if (p_path_length == 1)
			{
				// (OXT-Beyond: in this order, as the new value can be the old one,
				// or be in it)
				self -> key_values[t_slot] . value = (uintptr_t)OXTValueRetain(p_new_value);
				OXTValueRelease(t_value);
				return true;
			}

			// If the value is an array then go on in it.
			if (OXTValueGetTypeCode(t_value) == kOXTValueTypeCodeArray)
			{
				// If the array isn't mutable, then make a mutable copy replacing the existing
				// value.
				OXTArrayRef t_mutable_array;
				if (!OXTArrayIsMutable((OXTArrayRef)t_value))
				{
					if (!OXTArrayMutableCopyAndRelease((OXTArrayRef)t_value, t_mutable_array))
						return false;
					self -> key_values[t_slot] . value = (uintptr_t)t_mutable_array;
				}
				else
					t_mutable_array = (OXTArrayRef)t_value;

				self = t_mutable_array;
				p_path += 1;
				p_path_length -= 1;
				continue;
			}
		}
		else
		{
			// AL-2014-07-15: [[ Bug 12532 ]] Rehash according to hash table capacities rather than sizes
			if (t_slot == UINDEX_MAX || self -> key_value_count >= __OXTArrayGetTableCapacity(self))
			{
				if (!__OXTArrayRehash(self, 1))
					return false;

				__OXTArrayFindKeyValueSlot(self, p_case_sensitive, p_path[0], t_slot);
			}

			__OXTArrayNoteKeyAt(self, p_path[0], t_slot);

			if (p_path_length == 1)
			{
				self -> key_values[t_slot] . key = OXTValueRetain(p_path[0]);
				self -> key_values[t_slot] . value = (uintptr_t)OXTValueRetain(p_new_value);
				self -> key_value_count += 1;
				return true;
			}
		}

		// If the value isn't an array, then create one, with the rest of the path.
		OXTArrayRef t_array;
		if (!__OXTArrayCreateWithValueOnPath(p_case_sensitive, p_path + 1, p_path_length - 1, p_new_value, t_array))
			return false;

		// We've successfully built the rest of the path, so replace or add the new key-value.
		if (t_found)
			OXTValueRelease((OXTValueRef)self -> key_values[t_slot] . value);
		else
		{
			self -> key_values[t_slot] . key = OXTValueRetain(p_path[0]);
			self -> key_value_count += 1;
		}

		self -> key_values[t_slot] . value = (uintptr_t)t_array;

		return true;
	}
}

bool OXTArrayStoreValueOnPath(OXTArrayRef array,
                             bool case_sensitive,
                             const OXTSpan<OXTNameRef> path,
                             OXTValueRef value)
{
    return OXTArrayStoreValueOnPath(array, case_sensitive,
                                   path.data(), path.size(),
                                   value);
}

//////////////////////

OXT_DLLEXPORT_DEF
bool OXTArrayRemoveValue(OXTArrayRef self, bool p_case_sensitive, OXTNameRef p_key)
{
	return OXTArrayRemoveValueOnPath(self, p_case_sensitive, &p_key, 1);
}

OXT_DLLEXPORT_DEF
bool OXTArrayRemoveValueOnPath(OXTArrayRef self, bool p_case_sensitive, const OXTNameRef *p_path, uindex_t p_path_length)
{
	OXTAssert(nil != p_path);
	OXTAssert(0 < p_path_length);

	for(;;)
	{
		// The array must be mutable.
		OXTAssert(OXTArrayIsMutable(self));

		// Ensure it is not indirect.
		if (__OXTArrayIsIndirect(self))
			if (!__OXTArrayResolveIndirect(self))
				return false;

		// Look up the first slot in the path. If it isn't there, there is
		// nothing to do.
		uindex_t t_slot;
		if (!__OXTArrayFindKeyValueSlot(self, p_case_sensitive, p_path[0], t_slot))
			return true;

		OXTValueRef t_value;
		t_value = (OXTValueRef)self -> key_values[t_slot] . value;

		// If the path length is one, then just remove the key.
		if (p_path_length == 1)
		{
			OXTValueRelease(self -> key_values[t_slot] . key);
			OXTValueRelease(t_value);

			self -> key_values[t_slot] . key = nil;
			self -> key_values[t_slot] . value = UINTPTR_MAX;
			self -> key_value_count -= 1;

			// (OXT-Beyond: there is no key to look for any more)
			if (self -> key_value_count == 0)
				self -> furthest_key = 0;

			if (__OXTArrayGetTableSizeIndex(self) > 2 &&
				self -> key_value_count < __kOXTValueHashTableCapacities[__OXTArrayGetTableSizeIndex(self) - 2])
				__OXTArrayRehash(self, -1);

			return true;
		}

		// If the value isn't an array then there is nothing to do either.
		if (OXTValueGetTypeCode(t_value) != kOXTValueTypeCodeArray)
			return true;

		// Otherwise go on in it. If the array isn't mutable, then make a
		// mutable copy replacing the existing value.
		OXTArrayRef t_mutable_array;
		if (!OXTArrayIsMutable((OXTArrayRef)t_value))
		{
			if (!OXTArrayMutableCopyAndRelease((OXTArrayRef)t_value, t_mutable_array))
				return false;
			self -> key_values[t_slot] . value = (uintptr_t)t_mutable_array;
		}
		else
			t_mutable_array = (OXTArrayRef)t_value;

		self = t_mutable_array;
		p_path += 1;
		p_path_length -= 1;
	}
}

bool OXTArrayRemoveValueOnPath(OXTArrayRef array,
                              bool case_sensitive,
                              OXTSpan<OXTNameRef> path)
{
    return OXTArrayRemoveValueOnPath(array, case_sensitive,
                                    path.data(), path.size());
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTArrayFetchValueAtIndex(OXTArrayRef self, index_t p_index, OXTValueRef& r_value)
{
    __OXTAssertIsArray(self);
    
    OXTNameRef t_key =
            OXTNameLookupIndex(p_index);
    
    if (t_key == nil)
    {
        return false;
    }
    
    return OXTArrayFetchValue(self, true, t_key, r_value);
}

OXT_DLLEXPORT_DEF
bool OXTArrayStoreValueAtIndex(OXTArrayRef self, index_t p_index, OXTValueRef p_value)
{
    __OXTAssertIsArray(self);
    
    OXTNewAutoNameRef t_key;
    if (!OXTNameCreateWithIndex(p_index,
                               &t_key))
    {
        return false;
    }
    
    return OXTArrayStoreValue(self, true, *t_key, p_value);
}

bool
OXTArrayRemoveValueAtIndex(OXTArrayRef self, index_t p_index)
{
    __OXTAssertIsArray(self);
    
    OXTNameRef t_key =
            OXTNameLookupIndex(p_index);
    
    if (t_key == nil)
    {
        return true;
    }
    
    return OXTArrayRemoveValue(self, true, t_key);
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTArrayIsEmpty(OXTArrayRef self)
{
	return OXTArrayGetCount(self) == 0;
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: the kind mark (kOXTArrayFlagIsMarkedSequence and
// kOXTArrayFlagIsMarkedDictionary). An indirect array and its contents carry
// the same mark: __OXTArrayCreateIndirect gives the new array its contents'
// mark, __OXTArrayMakeIndirect gives the new contents the array's, and
// OXTArraySetKindMark makes an indirect array direct before it changes the
// mark. So OXTArrayCopy, which returns the contents of an indirect array,
// returns an array with the mark of the one it copies.

static OXTArrayKindMark __OXTArrayKindMarkFromFlags(uint32_t p_flags)
{
	if ((p_flags & kOXTArrayFlagIsMarkedSequence) != 0)
		return kOXTArrayKindMarkSequence;
	if ((p_flags & kOXTArrayFlagIsMarkedDictionary) != 0)
		return kOXTArrayKindMarkDictionary;
	return kOXTArrayKindMarkNone;
}

static uint32_t __OXTArrayFlagsFromKindMark(OXTArrayKindMark p_mark)
{
	switch (p_mark)
	{
		case kOXTArrayKindMarkSequence:
			return kOXTArrayFlagIsMarkedSequence;
		case kOXTArrayKindMarkDictionary:
			return kOXTArrayFlagIsMarkedDictionary;
		case kOXTArrayKindMarkNone:
			break;
	}
	return 0;
}

OXT_DLLEXPORT_DEF
OXTArrayKindMark OXTArrayGetKindMark(OXTArrayRef self)
{
	__OXTAssertIsArray(self);
	return __OXTArrayKindMarkFromFlags(self -> flags);
}

OXT_DLLEXPORT_DEF
bool OXTArraySetKindMark(OXTArrayRef self, OXTArrayKindMark p_mark)
{
	__OXTAssertIsArray(self);
	OXTAssert(OXTArrayIsMutable(self));

	if (__OXTArrayKindMarkFromFlags(self -> flags) == p_mark)
		return true;

	// The contents of an indirect array are shared, and carry the mark the
	// array has: it takes its own copy of them first. Empty contents have no
	// table to copy (and may be kOXTEmptyArray, which is never changed).
	if (__OXTArrayIsIndirect(self))
	{
		if (self -> contents -> key_value_count == 0)
		{
			OXTValueRelease(self -> contents);
			self -> key_values = nil;
			self -> key_value_count = 0;
			self -> furthest_key = 0;
			__OXTArraySetTableSizeIndex(self, 0);
			self -> flags &= ~kOXTArrayFlagIsIndirect;
		}
		else if (!__OXTArrayResolveIndirect(self))
			return false;
	}

	self -> flags = (self -> flags & ~kOXTArrayFlagKindMarkMask) |
					__OXTArrayFlagsFromKindMark(p_mark);
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTArrayCopyWithKindMark(OXTArrayRef self, OXTArrayKindMark p_mark, OXTArrayRef& r_new_array)
{
	__OXTAssertIsArray(self);

	if (!OXTArrayIsMutable(self) &&
		__OXTArrayKindMarkFromFlags(self -> flags) == p_mark)
	{
		r_new_array = OXTValueRetain(self);
		return true;
	}

	OXTArrayRef t_array;
	if (!OXTArrayMutableCopy(self, t_array))
		return false;

	if (!OXTArraySetKindMark(t_array, p_mark) ||
		!OXTArrayCopyAndRelease(t_array, r_new_array))
	{
		OXTValueRelease(t_array);
		return false;
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTArrayConvertToProperList(OXTArrayRef p_array, OXTProperListRef& r_list)
{
    OXTAutoProperListRef t_list;
    if (!OXTProperListCreateMutable(&t_list))
    {
        return false;
    }
    
    for(uindex_t t_index = 1; t_index <= OXTArrayGetCount(p_array); t_index++)
    {
        OXTValueRef t_value;
        if (!OXTArrayFetchValueAtIndex(p_array, t_index, t_value))
        {
            r_list = nullptr;
            return true;
        }
        
        if (!OXTProperListPushElementOntoBack(*t_list, t_value))
        {
            return false;
        }
    }
    
    if (!t_list.MakeImmutable())
    {
        return false;
    }
    
    r_list = t_list.Take();
    
    return true;
}

////////////////////////////////////////////////////////////////////////////////

void __OXTArrayDestroy(__OXTArray *self, __OXTNestedValues& x_nested)
{
	if (__OXTArrayIsIndirect(self))
		x_nested . Release(self -> contents);
	else
	{
		uindex_t t_used;
		t_used = self -> key_value_count;

		uindex_t t_count;
		t_count = __OXTArrayGetTableSize(self);
		for(uindex_t i = 0; t_used > 0 && i < t_count; i++)
		{
			if (self -> key_values[i] . value == UINTPTR_MIN || self -> key_values[i] . value == UINTPTR_MAX)
				continue;

			OXTValueRelease(self -> key_values[i] . key);
			x_nested . Release((OXTValueRef)self -> key_values[i] . value);

			t_used -= 1;
		}

		OXTMemoryDeleteArray(self -> key_values);
	}
}

hash_t __OXTArrayHash(__OXTArray *self)
{
	// (OXT-Beyond: also of one that shares its contents with a copy)
	return (hash_t)OXTArrayGetCount(self);
}

bool __OXTArrayIsEqualTo(__OXTArray *self, __OXTArray *other_self)
{
	// If the array is indirect, get the contents.
	OXTArrayRef t_contents;
	if (!__OXTArrayIsIndirect(self))
		t_contents = self;
	else
		t_contents = self -> contents;

	// If the other array is indirect, get its contents.
	OXTArrayRef t_other_contents;
	if (!__OXTArrayIsIndirect(other_self))
		t_other_contents = other_self;
	else
		t_other_contents = other_self -> contents;

	if (t_contents -> key_value_count != t_other_contents -> key_value_count)
		return false;

	uindex_t t_used;
	t_used = t_contents -> key_value_count;

	uindex_t t_count;
	t_count = __OXTArrayGetTableSize(t_contents);

	for(uindex_t i = 0; t_used > 0 && i < t_count; i++)
	{
		// If the given slot is not used, then skip it.
		if (t_contents -> key_values[i] . value == UINTPTR_MIN || t_contents -> key_values[i] . value == UINTPTR_MAX)
			continue;

		// If we don't find a key in the other array matching one in this then
		// the arrays aren't equal.
		uindex_t t_slot;
		if (!__OXTArrayFindKeyValueSlot(t_other_contents, true, t_contents -> key_values[i] . key, t_slot))
			return false;

		// Otherwise, they are only equal if the values are the same.
		if (!OXTValueIsEqualTo((OXTValueRef)t_contents -> key_values[i] . value,
                              (OXTValueRef)t_other_contents -> key_values[t_slot] . value))
			return false;

		// We've compared one more key, so used count goes down.
		t_used -= 1;
	}

	// If we get here it means all key/values match.
	return true;
}

bool __OXTArrayCopyDescription(__OXTArray *self, OXTStringRef& r_string)
{
	/* Shortcut for empty arrays */
	if (OXTArrayIsEmpty (self))
		return OXTStringCopy (OXTSTR("{}"), r_string);

	OXTAutoListRef t_contents_list;
	if (!OXTListCreateMutable (OXTSTR(", "), &t_contents_list))
		return false;

	uintptr_t t_iter = 0;
	OXTNameRef t_key;
	OXTValueRef t_value;
	while (OXTArrayIterate (self, t_iter, t_key, t_value))
	{
        // AL-2015-06-19:[[ Bug 15529 ]] Call OXTValueCopyDescription to convert arbitrary array values to string
        OXTAutoStringRef t_value_string;
        if (!OXTValueCopyDescription(t_value, &t_value_string))
            return false;
		if (!OXTListAppendFormat (*t_contents_list, "%@: %@", t_key, *t_value_string))
			return false;
	}

	OXTAutoStringRef t_contents_string;
	if (!OXTListCopyAsString (*t_contents_list, &t_contents_string))
		return false;

	return OXTStringFormat(r_string, "{%@}", *t_contents_string);
}

bool __OXTArrayImmutableCopy(__OXTArray *self, bool p_release, __OXTArray*& r_immutable_self)
{
	if (!p_release)
		return OXTArrayCopy(self, r_immutable_self);

	return OXTArrayCopyAndRelease(self, r_immutable_self);
}

////////////////////////////////////////////////////////////////////////////////

static bool __OXTArrayCreateIndirect(__OXTArray *p_contents, __OXTArray*& r_array)
{
	OXTArrayRef self;
	if (!__OXTValueCreate(kOXTValueTypeCodeArray, self))
		return false;

	self -> flags |= kOXTArrayFlagIsMutable | kOXTArrayFlagIsIndirect;
	// OXT-Beyond: with the mark of its contents (OXTArraySetKindMark)
	self -> flags |= p_contents -> flags & kOXTArrayFlagKindMarkMask;
	self -> contents = OXTValueRetain(p_contents);

	r_array = self;
	return true;
}

static uindex_t __OXTArrayGetTableSizeIndex(__OXTArray *self)
{
	return self -> flags & kOXTArrayFlagCapacityIndexMask;
}

static void __OXTArraySetTableSizeIndex(__OXTArray *self, uindex_t p_new_index)
{
	self -> flags = (self -> flags & ~kOXTArrayFlagCapacityIndexMask) | p_new_index;
}

static uindex_t __OXTArrayGetTableSize(__OXTArray *self)
{
	return __kOXTValueHashTableSizes[self -> flags & kOXTArrayFlagCapacityIndexMask];
}

static uindex_t __OXTArrayGetTableCapacity(__OXTArray *self)
{
	return __kOXTValueHashTableCapacities[self -> flags & kOXTArrayFlagCapacityIndexMask];
}

static bool __OXTArrayIsIndirect(__OXTArray *self)
{
	return (self -> flags & kOXTArrayFlagIsIndirect) != 0;
}

static bool __OXTArrayMakeContentsImmutable(__OXTArray *self)
{
	__OXTMutableValues t_mutable;
	return __OXTArrayMakeContentsImmutable(self, t_mutable) && t_mutable . Finish();
}

bool __OXTArrayMakeContentsImmutable(__OXTArray *self, __OXTMutableValues& x_mutable)
{
	uindex_t t_used, t_count;
	t_used = self -> key_value_count;
	t_count = __OXTArrayGetTableSize(self);
	for(uindex_t i = 0; t_used > 0 && i < t_count; i++)
	{
		if (self -> key_values[i] . value != UINTPTR_MIN && self -> key_values[i] . value != UINTPTR_MAX)
		{
			__OXTValue *t_value = (__OXTValue *)self -> key_values[i] . value;
			if (!x_mutable . Add(t_value))
				return false;

			self -> key_values[i] . value = (uintptr_t)t_value;
		}
	}

	return true;
}

static bool __OXTArrayMakeIndirect(__OXTArray *self)
{
	// If we are already indirect, there's nothing to do.
	if (__OXTArrayIsIndirect(self))
		return true;

	// Our key-values are now all immutable, so create a new immutable array
	// with them.
	OXTArrayRef t_array;
	if (!__OXTValueCreate(kOXTValueTypeCodeArray, t_array))
		return false;

	// Fill in our new array.
	t_array -> flags |= self -> flags & kOXTArrayFlagCapacityIndexMask;
	// OXT-Beyond: and with our mark (OXTArraySetKindMark)
	t_array -> flags |= self -> flags & kOXTArrayFlagKindMarkMask;
	t_array -> key_value_count = self -> key_value_count;
	t_array -> furthest_key = self -> furthest_key;
	t_array -> key_values = self -> key_values;

	// 'self' now becomes indirect with a reference to the new array.
	self -> flags |= kOXTArrayFlagIsIndirect;
	self -> contents = t_array;
	return true;
}

static bool __OXTArrayResolveIndirect(__OXTArray *self)
{
	// Make sure we are indirect.
	OXTAssert(__OXTArrayIsIndirect(self));

	// Fetch the contents.
	OXTArrayRef t_contents;
	t_contents = self -> contents;

	// If the contents only has a single reference, then re-absorb; otherwise
	// copy. (A unique value has to stay what it is while it is there.)
	if (self -> contents -> references == 1 && !OXTValueIsUnique(t_contents))
	{
		self -> key_values = t_contents -> key_values;
		self -> key_value_count = t_contents -> key_value_count;
		self -> furthest_key = t_contents -> furthest_key;

		t_contents -> key_values = nil;
		t_contents -> key_value_count = 0;
	}
	else
	{
		uindex_t t_size;
		t_size = __OXTArrayGetTableSize(t_contents);

		if (!OXTMemoryNewArray(t_size, self -> key_values))
			return false;

		self -> key_value_count = t_contents -> key_value_count;
		self -> furthest_key = t_contents -> furthest_key;

		for(uindex_t i = 0; i < t_size; i++)
		{
			if (t_contents -> key_values[i] . value != UINTPTR_MIN && t_contents -> key_values[i] . value != UINTPTR_MAX)
			{
				self -> key_values[i] . value = (uintptr_t)OXTValueRetain((OXTValueRef)t_contents -> key_values[i] . value);
				self -> key_values[i] . key = OXTValueRetain(t_contents -> key_values[i] . key);
			}
            else
            {
                // Ensure we don't break any hash chains
                self -> key_values[i] = t_contents -> key_values[i];
            }
		}
	}

	// Make sure we take the index from the flags.
	__OXTArraySetTableSizeIndex(self, __OXTArrayGetTableSizeIndex(t_contents));

	// Make sure the array is no longer marked as indirect.
	self -> flags &= ~kOXTArrayFlagIsIndirect;

	// Destroy the contents.
	OXTValueRelease(t_contents);

	return true;
}

static bool __OXTArrayFindKeyValueSlot(__OXTArray *self, bool p_case_sensitive, OXTNameRef p_key, uindex_t& r_slot)
{
	// Get the table size.
	uindex_t t_size;
	t_size = __OXTArrayGetTableSize(self);
	if (t_size == 0 || self -> key_values == nil)
	{
		r_slot = UINDEX_MAX;
		return false;
	}

	// Get the hash.
	uindex_t t_hash;
	t_hash = OXTValueHash(p_key);

	// Fold the hash code appropriately.
	uindex_t t_h1;
#if defined(__ARM__) && 0 // TODO	
	t_h1 = __OXTHashFold(t_hash, __OXTArrayGetTableSizeIndex(self));
#else
	t_h1 = t_hash % t_size;
#endif

	// The initial index to probe.
	uindex_t t_probe;
	t_probe = t_h1;

	// The target for a new entry - if it ends up being UINDEX_MAX it means the
	// table is full.
	uindex_t t_target_slot;
	t_target_slot = UINDEX_MAX;

	// OXT-Beyond: a slot that a key was removed from can't end the search, as
	// other keys can have gone past it, and a new key went into the first slot
	// that never had one. In an array that keys go into and out of all the time
	// (a queue) these ran out. Then each search for a key that is not there went
	// through the whole table, and keys were put thousands of slots away.
	//
	// So the search ends where no key is further away, and a new key goes into
	// the first slot without a key if there is none that never had one in the
	// first kNearSlots. As long as there is one, which is always so in an array
	// that few keys were removed from, the keys have the same order as before.
	const uindex_t kNearSlots = 256;

	// Loop over all key value pairs - starting at probe.
	for(uindex_t i = 0; i < t_size; i++)
	{
		bool t_can_be_here;
		t_can_be_here = i < self -> furthest_key;
		if (!t_can_be_here && i >= kNearSlots && t_target_slot != UINDEX_MAX)
			break;

		__OXTArrayKeyValue *t_entry;
		t_entry = &self -> key_values[t_probe];

		if (t_entry -> value == UINTPTR_MIN)
		{
			// The end of the chain - we are done.
			if (t_target_slot == UINDEX_MAX || i < kNearSlots)
				t_target_slot = t_probe;
			break;
		}

		if (t_entry -> value == UINTPTR_MAX)
		{
			if (t_target_slot == UINDEX_MAX)
				t_target_slot = t_probe;
		}
		else if (t_can_be_here)
		{
            if (OXTNameIsEqualTo(t_entry -> key, p_key, !p_case_sensitive ? kOXTStringOptionCompareCaseless : kOXTStringOptionCompareExact))
			{
				r_slot = t_probe;
				return true;
			}
		}

		t_probe += 1;
		if (t_size <= t_probe)
			t_probe -= t_size;
	}

	// If we get here the name wasn't found.
	r_slot = t_target_slot;
	return false;
}

static void __OXTArrayNoteKeyAt(__OXTArray *self, OXTNameRef p_key, uindex_t p_slot)
{
	uindex_t t_size;
	t_size = __OXTArrayGetTableSize(self);

	uindex_t t_first;
	t_first = OXTValueHash(p_key) % t_size;

	uindex_t t_way;
	t_way = p_slot >= t_first ? p_slot - t_first : p_slot + (t_size - t_first);
	if (t_way >= self -> furthest_key)
		self -> furthest_key = t_way + 1;
}

static bool __OXTArrayRehash(__OXTArray *self, index_t p_by)
{
	uindex_t t_new_capacity_idx;
	t_new_capacity_idx = __OXTArrayGetTableSizeIndex(self);
	if (p_by != 0)
	{
		if (p_by < 0)
			p_by = 0;

		uindex_t t_new_capacity_req;
		t_new_capacity_req = self -> key_value_count + p_by;
		for(t_new_capacity_idx = 0;
		    t_new_capacity_req > __kOXTValueHashTableCapacities[t_new_capacity_idx];
		    ++t_new_capacity_idx);
	}

	uindex_t t_old_capacity;
	__OXTArrayKeyValue *t_old_key_values;
	t_old_capacity = __OXTArrayGetTableSize(self);
	t_old_key_values = self -> key_values;

	uindex_t t_new_capacity;
	__OXTArrayKeyValue *t_new_key_values;
	t_new_capacity = __kOXTValueHashTableSizes[t_new_capacity_idx];
	if (!OXTMemoryNewArray(t_new_capacity, t_new_key_values))
		return false;

	__OXTArraySetTableSizeIndex(self, t_new_capacity_idx);
	self -> key_values = t_new_key_values;
	self -> furthest_key = 0;

	for(uindex_t i = 0; i < t_old_capacity; i++)
	{
		if (t_old_key_values[i] . value != UINTPTR_MIN && t_old_key_values[i] . value != UINTPTR_MAX)
		{
			uindex_t t_target_slot;
			__OXTArrayFindKeyValueSlot(self, true, t_old_key_values[i] . key, t_target_slot);

			OXTAssert(t_target_slot != UINDEX_MAX);

			__OXTArrayNoteKeyAt(self, t_old_key_values[i] . key, t_target_slot);
			t_new_key_values[t_target_slot] = t_old_key_values[i];
		}
	}

	OXTMemoryDeleteArray(t_old_key_values);

	return true;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF OXTArrayRef kOXTEmptyArray;

bool __OXTArrayInitialize(void)
{
	if (!OXTArrayCreate(false, nil, nil, 0, kOXTEmptyArray))
		return false;

	return true;
}

void __OXTArrayFinalize(void)
{
	OXTValueRelease(kOXTEmptyArray);
	// OXT-Beyond: forgotten, so that OXTInitialize after OXTFinalize (the
	// engine's C++ tests do it once per test) makes a new one instead of
	// retaining the freed one (OXTArrayCreate gives kOXTEmptyArray while it
	// is not nil)
	kOXTEmptyArray = nil;
}

////////////////////////////////////////////////////////////////////////////////

void __OXTArrayDump(OXTArrayRef array)
{
	// If the array is indirect, get the contents.
	OXTArrayRef t_contents;
	if (!__OXTArrayIsIndirect(array))
		t_contents = array;
	else
		t_contents = array -> contents;

	uindex_t t_size;
	t_size = __OXTArrayGetTableSize(t_contents);

	for(uindex_t i = 0; i < t_size; i++)
	{
		__OXTArrayKeyValue *t_entry;
		t_entry = &t_contents -> key_values[i];

		if (t_entry -> value != UINTPTR_MIN && t_entry -> value != UINTPTR_MAX)
		{
			OXTValueRef t_value;
			t_value = (OXTValueRef)t_entry -> value;
			
			if (OXTValueGetTypeCode(t_value) == kOXTValueTypeCodeArray)
			{
                OXTLog("[%@]:", t_entry -> key);
				__OXTArrayDump((OXTArrayRef)t_value);
			}
			else
			{
				OXTAutoStringRef t_desc;
				OXTValueCopyDescription(t_value, &t_desc);
                OXTLog("[%@] = %@", t_entry -> key, *t_desc);
			}
		}
	}
}

/*
bool OXTArrayFetchValue(OXTArrayRef self, bool p_case_sensitive, const OXTNameRef *p_path, uindex_t p_path_length, OXTValueRef& r_value)
{
	OXTArrayRef t_container;
	if (p_path_length == 1)
		t_container = self;
	else
		t_container = __OXTArrayResolvePath(self, p_case_sensitive, p_path, p_path_length - 1);

	uindex_t t_slot;
	if (__OXTArrayFindKeyValueSlotForFetch(t_container, p_case_sensitive, p_path[p_path_length - 1], t_slot))
	{
		r_value = (OXTValueRef)t_container -> key_values[t_slot] . value;
		return true;
	}

	return false;
}

bool OXTArrayStoreValue(OXTArrayRef self, bool p_case_sensitive, const OXTNameRef *p_path, uindex_t p_path_length, OXTValueRef p_value)
{
	OXTArrayRef t_container;
	if (p_path_length == 1)
		t_container = self;
	else if (!__OXTArrayResolveMutablePath(self, p_case_sensitive, p_path, p_path_length - 1, t_container))
		return false;

	uindex_t t_slot;
	if (__OXTArrayFindKeyValueSlotForStore(t_container, p_case_sensitive, p_path[p_path_length - 1], t_slot))
	{
		uintptr_t t_value_ptr;
		t_value_ptr = t_container -> key_values[t_slot] . value;
		
		OXTValueRetain(p_value);
		if (t_value_ptr != UINTPTR_MIN && t_value_ptr != UINTPTR_MAX)
		{
			OXTValueRelease((OXTValueRef)t_value_ptr);
			t_container -> key_values[t_slot] . value = p_value;
		}
		else
		{
			t_container -> key_values[t_slot] . name = OXTValueRetain(p_path[p_path_length - 1]);
			t_container -> key_values[t_slot] . value = (uintptr_t)p_value;
			t_container -> key_value_count += 1;
		}
	}
	else
		return false;

	return true;
}

bool OXTArrayRemoveValue(OXTArrayRef self, bool p_case_sensitive, const OXTNameRef *p_path, uindex_t p_path_length)
{
	OXTArrayRef t_container;
	if (p_path_length == 1)
		t_container = self;
	else if (!__OXTArrayResolveMutablePath(self, p_case_sensitive, p_path, p_path_length - 1, t_container))
		return false;

	uindex_t t_slot;
	if (__OXTArrayFindKeyValueSlotForRemove(t_container, p_case_sensitive, p_path[p_path_length - 1], t_slot))
	{
		OXTValueRelease(t_container -> key_values[t_slot] . key);
		OXTValueRelease((OXTValueRef)t_container -> key_values[t_slot] . value);
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////

static OXTArrayRef __OXTArrayResolvePath(OXTArrayRef self, bool p_case_sensitive, const OXTNameRef *p_path, uindex_t p_path_length)
{
	OXTArrayRef t_container;
	t_container = self;
	for(uindex_t i = 0; i < p_path_length)
	{
		uindex_t t_slot;
		if (__OXTArrayFindKeyValueSlotForFetch(t_container, p_case_sensitive, p_path[i], t_slot))
		{
			OXTValueRef t_value;
			t_value = (OXTValueRef)t_container -> key_values[t_slot] . value;
			if (OXTValueGetTypeCode(t_value) == kOXTValueTypeCodeArray)
			{
				t_container = (OXTArrayRef)t_value;
				continue;
			}
		}

		// If we get here then either the key wasn't found, or the value found
		// was not an array - either way the path resolves to empty.
		break;
	}

	return t_container;
}

static bool __OXTArrayResolveMutablePath(OXTArrayRef self, bool p_case_sensitive, const OXTNameRef *p_path, uindex_t p_path_length, OXTArrayRef& r_array)
{
	OXTArrayRef t_container;
	t_container = self;
	for(t_path_index = 0; t_path_index < p_path_length; t_path_index++)
	{
		OXTArrayRef t_next_array;

		// Lookup the slot for the given key.
		uindex_t t_slot;
		if (__OXTArrayFindKeyValueSlotForStore(t_container, p_case_sensitive, p_path[t_path_index], t_slot))
		{
			uintptr_t t_value_ptr;
			t_value_ptr = t_container -> key_values[t_slot] . value;

			if (t_value_ptr != UINTPTR_MIN && t_value_ptr != UINTPTR_MAX)
			{
				// At this point we have a slot and it has a value within it. So fetch it.
				OXTValueRef t_value;
				t_value = (OXTValueRef)t_container -> key_values[t_slot] . value;

				// If the value is already an array then must ensure it is mutable; otherwise
				// we must change it to an array.
				if (OXTValueGetTypeCode(t_value) == kOXTValueTypeCodeArray)
				{
					if (OXTArrayIsMutable((OXTArrayRef)t_value))
						t_next_array = (OXTArrayRef)t_value;
					else
					{
						if (OXTArrayMutableCopyAndRelease((OXTArrayRef)t_value, t_next_array))
							t_container -> key_values[t_slot] . value = (uintptr_t)t_next_array;
						else
							return false;
					}
				}
				else if (OXTArrayCreateMutable(t_next_array))
				{
					OXTValueRelease(t_value);
					t_container -> key_values[t_slot] . value = (uintptr_t)t_next_array;
				}
				else
					return false;
			}
			else
			{
				// At this point a new slot has been created but has yet to be
				// filled. So create a new array and fill it.
				if (OXTArrayCreateMutable(t_next_array))
				{
					t_container -> key_values[t_slot] . key = OXTValueRetain(p_path[t_path_index]);
					t_container -> key_values[t_slot] . value = (uintptr_t)t_next_array;
					t_container -> key_value_count += 1;
				}
				else
					return false;
			}
		}
		else
			return false;

		t_container = t_next_array;
	}

	// At this point 't_container' contains a mutable array for the last key
	// in the path.
	r_array = t_container;
	return true;
}*/
