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

#include "foundation-private.h"


////////////////////////////////////////////////////////////////////////////////

// An array of all possible (256) single byte DataRefs.
static OXTDataRef *__kOXTSingleBytes;

////////////////////////////////////////////////////////////////////////////////

// This method ensures there is 'count' bytes of empty space starting at 'at'
// in 'r_data'. It returns false if allocation fails.
static bool __OXTDataExpandAt(OXTDataRef r_data, uindex_t at, uindex_t count);

// This method removes 'count' bytes from byte sequence starting at 'at'.
static void __OXTDataShrinkAt(OXTDataRef r_data, uindex_t at, uindex_t count);

// This method clamps the given range to the valid limits for the byte sequence.
static void __OXTDataClampRange(OXTDataRef r_data, OXTRange& x_range);

static bool __OXTDataMakeImmutable(__OXTData *self);

// Makes the bytes of this data ref ready to be those of an immutable one, whose
// capacity is r_capacity: as __OXTDataMakeImmutable, but long data that are being
// added to keep the room their block has (__OXTMemoryKeepsRoom).
static bool __OXTDataPassOnBlock(__OXTData *self, uindex_t& r_capacity);

// Creates an indirect mutable data ref with contents.
static bool __OXTDataCreateIndirect(__OXTData *contents, __OXTData*& r_string);

// Returns true if the data ref is indirect.
static bool __OXTDataIsIndirect(__OXTData *self);

// Creates an immutable data ref from this one, changing 'self' to indirect.
static bool __OXTDataMakeIndirect(__OXTData *self);

// Ensures the given mutable but indirect data ref is direct.
static bool __OXTDataResolveIndirect(__OXTData *self);

// Makes direct mutable data ref indirect, referencing r_new_data.
static bool __OXTDataCopyMutable(__OXTData *self, __OXTData*& r_new_data);

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTDataCreateWithBytes(const byte_t *p_bytes, uindex_t p_byte_count, OXTDataRef& r_data)
{
	/* Special case for empty data */
	if ((p_byte_count == 0 || nil == p_bytes) && nil != kOXTEmptyData)
	{
		r_data = OXTValueRetain(kOXTEmptyData);
		return true;
	}

	/* Check that if the byte count is non-zero, the source pointer is valid */
	OXTAssert(p_byte_count == 0 || nil != p_bytes);

	bool t_success;
	t_success = true;
    
	__OXTData *self;
	self = nil;
	if (t_success)
		t_success = __OXTValueCreate(kOXTValueTypeCodeData, self);
    
	if (t_success)
		t_success = OXTMemoryNewArray(p_byte_count, self -> bytes);
    
	if (t_success)
	{
		if (nil != p_bytes)
		{
			OXTMemoryCopy(self -> bytes, p_bytes, p_byte_count);
		}
        self -> byte_count = p_byte_count;
		r_data = self;
	}
	else
	{
		if (self != nil)
			OXTMemoryDeleteArray(self -> bytes);
        
		OXTMemoryDelete(self);
	}
    
	return t_success;
}

OXT_DLLEXPORT_DEF
bool OXTDataCreateWithBytesAndRelease(byte_t *p_bytes, uindex_t p_byte_count, OXTDataRef& r_data)
{
	OXTAssert(nil != p_bytes);

    // AL-2014-11-17: Create with bytes and release should just take the bytes.
    
    bool t_success;
    t_success = true;
    
    __OXTData *self;
    self = nil;
    if (t_success)
        t_success = __OXTValueCreate(kOXTValueTypeCodeData, self);
    
    if (t_success)
    {
        self -> bytes = p_bytes;
        self -> byte_count = p_byte_count;
        r_data = self;
    }
    else
        OXTMemoryDelete(self);
    
    return t_success;
}

OXT_DLLEXPORT_DEF
bool
OXTDataCreateWithData(OXTDataRef& r_data, OXTDataRef p_one, OXTDataRef p_two)
{
	__OXTAssertIsData(p_one);
	__OXTAssertIsData(p_two);

    // Resolve any indirection
    if (__OXTDataIsIndirect(p_one))
        p_one = p_one->contents;
    if (__OXTDataIsIndirect(p_two))
        p_two = p_two->contents;
    
    // OXT-Beyond: more than an uindex_t can say is too much (as in
    // __OXTDataExpandAt). It came out as a small number, and the bytes were
    // copied behind the block of that size.
    if (p_two->byte_count > UINDEX_MAX - p_one->byte_count)
        return OXTErrorThrowOutOfMemory();
    
    // Calculate how much output space is required
    uindex_t t_length = p_one->byte_count + p_two->byte_count;
    
    // Create the new data object
    __OXTData *self = nil;
    if (!__OXTValueCreate(kOXTValueTypeCodeData, self))
        return false;
    
    // Allocate memory for the output
    if (!OXTMemoryNewArray(t_length, self->bytes))
    {
        OXTValueRelease(self);
        return false;
    }
    
    // Copy the bytes to the object
    OXTMemoryCopy(self->bytes, p_one->bytes, p_one->byte_count);
    OXTMemoryCopy(self->bytes + p_one->byte_count, p_two->bytes, p_two->byte_count);
    
    // Set the byte count
    self->byte_count = p_one->byte_count + p_two->byte_count;
    
    // Done
    r_data = self;
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTDataConvertStringToData(OXTStringRef string, OXTDataRef& r_data)
{
	__OXTAssertIsString(string);

    // AL-2014-12-12: [[ Bug 14208 ]] Implement OXTDataConvertStringToData reduce the overhead in
    //  converting from non-native string to data.
    
    OXTStringRef t_native_copy;
    t_native_copy = nil;
    if (!OXTStringNativeCopy(string, t_native_copy))
        return false;

    if (t_native_copy -> references != 1 || OXTStringIsMutable(t_native_copy))
    {
        uindex_t t_native_length;
        const byte_t *t_data = (const byte_t *)OXTStringGetNativeCharPtrAndLength(t_native_copy, t_native_length);
        bool t_created;
        t_created = OXTDataCreateWithBytes(t_data, t_native_length, r_data);
        OXTValueRelease(t_native_copy);
        return t_created;
    }
    
    bool t_success;
    t_success = true;
    
    __OXTData *self;
    self = nil;
    if (t_success)
        t_success = __OXTValueCreate(kOXTValueTypeCodeData, self);
    
    if (t_success)
    {
        self -> bytes = (byte_t *)t_native_copy -> native_chars;
        self -> byte_count = t_native_copy -> char_count;
        r_data = self;
        
        t_native_copy -> native_chars = nil;
        t_native_copy -> char_count = 0;
    }
    
    OXTValueRelease(t_native_copy);
    
    return t_success;
}

OXT_DLLEXPORT_DEF
bool OXTDataIsEmpty(OXTDataRef p_data)
{
	__OXTAssertIsData(p_data);

    if (__OXTDataIsIndirect(p_data))
        p_data = p_data -> contents;
    
	return p_data -> byte_count == 0;
}

OXT_DLLEXPORT_DEF
uindex_t OXTDataGetLength(OXTDataRef p_data)
{
	__OXTAssertIsData(p_data);

    if (__OXTDataIsIndirect(p_data))
        p_data = p_data -> contents;
    
    return p_data->byte_count;
}

OXT_DLLEXPORT_DEF
const byte_t *OXTDataGetBytePtr(OXTDataRef p_data)
{
	__OXTAssertIsData(p_data);

    if (__OXTDataIsIndirect(p_data))
        p_data = p_data -> contents;
    
    return p_data->bytes;
}

OXT_DLLEXPORT_DEF
byte_t OXTDataGetByteAtIndex(OXTDataRef p_data, uindex_t p_index)
{
	__OXTAssertIsData(p_data);

    if (__OXTDataIsIndirect(p_data))
        p_data = p_data -> contents;
    
    return p_data->bytes[p_index];
}

OXT_DLLEXPORT_DEF
bool OXTDataIsEqualTo(OXTDataRef p_left, OXTDataRef p_right)
{
	__OXTAssertIsData(p_left);
	__OXTAssertIsData(p_right);

    if (__OXTDataIsIndirect(p_left))
        p_left = p_left -> contents;

    if (__OXTDataIsIndirect(p_right))
        p_right = p_right -> contents;
    
    if (p_left -> byte_count != p_right -> byte_count)
        return false;
    
    return OXTMemoryCompare(p_left -> bytes, p_right -> bytes, p_left -> byte_count) == 0;
}

// Mutable data methods

OXT_DLLEXPORT_DEF
bool OXTDataCreateMutable(uindex_t p_initial_capacity, OXTDataRef& r_data)
{
	bool t_success;
	t_success = true;
    
	__OXTData *self;
	self = nil;
	if (t_success)
		t_success = __OXTValueCreate(kOXTValueTypeCodeData, self);
    
	if (t_success)
		t_success = __OXTDataExpandAt(self, 0, p_initial_capacity);
    
	if (t_success)
	{
        self->flags |= kOXTDataFlagIsMutable;
		// (OXT-Beyond: it is room for them, as in OXTStringCreateMutable. The
		// data had as many bytes at once, with whatever was in the memory.)
		self->byte_count = 0;
		r_data = self;
	}
	else
	{
		OXTValueRelease (self);
	}
    
	return t_success;
}

OXT_DLLEXPORT_DEF
bool OXTDataCopy(OXTDataRef p_data, OXTDataRef& r_new_data)
{
	__OXTAssertIsData(p_data);

    if (!OXTDataIsMutable(p_data))
    {
        OXTValueRetain(p_data);
        r_new_data = p_data;
        return true;
    }
    
    if (__OXTDataIsIndirect(p_data))
    {
        r_new_data = OXTValueRetain(p_data -> contents);
        return true;
    }
    
    // Make the mutable direct data immutable, assign the
    // new data as that, and make self indirect referencing it.
    
    return __OXTDataCopyMutable(p_data, r_new_data);
}

OXT_DLLEXPORT_DEF
bool OXTDataCopyAndRelease(OXTDataRef p_data, OXTDataRef& r_new_data)
{
	__OXTAssertIsData(p_data);

    // If the OXTData is immutable we just pass it through (as we are releasing it).
    if (!OXTDataIsMutable(p_data))
    {
        r_new_data = p_data;
        return true;
    }
    
    // If the data ref is indirect then retain its reference, and release
    if (__OXTDataIsIndirect(p_data))
    {
        r_new_data = OXTValueRetain(p_data -> contents);
        // OXT-Beyond: the one that is given up, as OXTStringCopyAndRelease
        // does it. The new one was released, so p_data was never freed.
        OXTValueRelease(p_data);
        return true;
    }
    
    // If the reference is 1, convert it to an immutable OXTData
    if (p_data->references == 1)
    {
        __OXTDataMakeImmutable(p_data);
        p_data -> flags &= ~kOXTDataFlagIsMutable;
        p_data -> capacity = 0;
        r_new_data = p_data;
        return true;
    }
    
    // Otherwise, make a new indirect data ref
    if (!__OXTDataMakeIndirect(p_data))
        return false;
    
    // Reduce the reference count (OXT-Beyond: as OXTStringCopyAndRelease)
    p_data -> references -= 1;
    
    // And retain the contents
    r_new_data = OXTValueRetain(p_data -> contents);
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTDataMutableCopy(OXTDataRef p_data, OXTDataRef& r_mutable_data)
{
	__OXTAssertIsData(p_data);

    // If p_data is immutable, then the new mutable data ref will be indirect
    // referencing it.
    if (!OXTDataIsMutable(p_data))
        return __OXTDataCreateIndirect(p_data, r_mutable_data);
    
    // If the data ref is already indirect, we just create a new reference to its contents
    if (__OXTDataIsIndirect(p_data))
        return __OXTDataCreateIndirect(p_data -> contents, r_mutable_data);
    
    // If the data is mutable, we make it indirect and share
    // the indirect copy.
    if (!__OXTDataMakeIndirect(p_data))
        return false;
    
    return __OXTDataCreateIndirect(p_data -> contents, r_mutable_data);
}

OXT_DLLEXPORT_DEF
bool OXTDataMutableCopyAndRelease(OXTDataRef p_data, OXTDataRef& r_mutable_data)
{
	__OXTAssertIsData(p_data);

    // (A unique value is one that others may get at any time, so it can't be the
    // one that changes.)
    if (p_data -> references == 1 && !OXTValueIsUnique(p_data))
    {
        if (!OXTDataIsMutable(p_data))
            p_data -> flags |= kOXTDataFlagIsMutable;
        
        r_mutable_data = p_data;
        return true;
    }
    
    if (!OXTDataMutableCopy(p_data, r_mutable_data))
        return false;
    
    p_data -> references -= 1;
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTDataCopyRange(OXTDataRef self, OXTRange p_range, OXTDataRef& r_new_data)
{
	__OXTAssertIsData(self);

    if (__OXTDataIsIndirect(self))
        self = self -> contents;
    
    __OXTDataClampRange(self, p_range);
    
    // We special-case when the length of the range to be copied is 1. Rather
    // than create a brand new DataRef, we use one of the pre-allocated ones.
    if (p_range . length == 1)
    {
        r_new_data = OXTValueRetain(__kOXTSingleBytes[self -> bytes[p_range . offset]]);
        return true;
    }
    
    return OXTDataCreateWithBytes(self -> bytes + p_range . offset, p_range . length, r_new_data);
}

OXT_DLLEXPORT_DEF
bool OXTDataCopyRangeAndRelease(OXTDataRef self, OXTRange p_range, OXTDataRef& r_new_data)
{
    if (OXTDataCopyRange(self, p_range, r_new_data))
    {
        OXTValueRelease(self);
        return true;
    }
    
    return false;
}

OXT_DLLEXPORT_DEF
bool OXTDataIsMutable(const OXTDataRef p_data)
{
	__OXTAssertIsData(p_data);

    return (p_data->flags & kOXTDataFlagIsMutable) != 0;
}

OXT_DLLEXPORT_DEF
bool OXTDataAppend(OXTDataRef r_data, OXTDataRef p_suffix)
{
    OXTAssert(OXTDataIsMutable(r_data));
    __OXTAssertIsData(p_suffix);
    
    // (OXT-Beyond: asked before its contents are taken: they are r_data's own
    // too, which gives them up before it adds to them)
    if (r_data == p_suffix)
    {
        // Must copy first the suffix
        OXTAutoDataRef t_suffix_copy;
        if(!OXTDataCopy(r_data, &t_suffix_copy))
            return false;
        
        // Copy succeeded: can process recursively the appending, and then release the newly created suffix.
        return OXTDataAppend(r_data, *t_suffix_copy);
    }
    
    if (__OXTDataIsIndirect(p_suffix))
        p_suffix = p_suffix -> contents;
    
    return OXTDataAppendBytes(r_data, p_suffix -> bytes, p_suffix -> byte_count);
}

OXT_DLLEXPORT_DEF
bool OXTDataAppendBytes(OXTDataRef self, const byte_t *p_bytes, uindex_t p_byte_count)
{
    OXTAssert(OXTDataIsMutable(self));
    OXTAssert(nil != p_bytes);
    
    // Ensure the data ref is not indirect.
    if (__OXTDataIsIndirect(self))
        if (!__OXTDataResolveIndirect(self))
            return false;
    
    // Expand the capacity if necessary
    if (!__OXTDataExpandAt(self, self->byte_count, p_byte_count))
        return false;
    
    OXTMemoryCopy(self->bytes + self->byte_count - p_byte_count, p_bytes, p_byte_count);

    return true;
}

OXT_DLLEXPORT_DEF
bool OXTDataAppendByte(OXTDataRef r_data, byte_t p_byte)
{
    return OXTDataAppendBytes(r_data, &p_byte, 1);
}

OXT_DLLEXPORT_DEF
bool OXTDataPrepend(OXTDataRef r_data, OXTDataRef p_prefix)
{
    OXTAssert(OXTDataIsMutable(r_data));
    __OXTAssertIsData(p_prefix);
    
    if (r_data == p_prefix)
    {
        // Must copy first the prefix
        OXTAutoDataRef t_prefix_copy;
        if(!OXTDataCopy(r_data, &t_prefix_copy))
            return false;
        
        // Copy succeeded: can process recursively the appending, and then release the newly created suffix.
        return OXTDataPrepend(r_data, *t_prefix_copy);
    }
    
    if (__OXTDataIsIndirect(p_prefix))
        p_prefix = p_prefix -> contents;
    
    return OXTDataPrependBytes(r_data, p_prefix -> bytes, p_prefix -> byte_count);
}

OXT_DLLEXPORT_DEF
bool OXTDataPrependBytes(OXTDataRef self, const byte_t *p_bytes, uindex_t p_byte_count)
{
    OXTAssert(OXTDataIsMutable(self));
    OXTAssert(nil != p_bytes);
    
    // Ensure the data ref is not indirect.
    if (__OXTDataIsIndirect(self))
        if (!__OXTDataResolveIndirect(self))
            return false;
    
    // Ensure there is room enough to copy the prefix
    if (!__OXTDataExpandAt(self, 0, p_byte_count))
        return false;
    
    OXTMemoryCopy(self->bytes, p_bytes, p_byte_count);
    
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTDataPrependByte(OXTDataRef r_data, byte_t p_byte)
{
    return OXTDataPrependBytes(r_data, &p_byte, 1);
}

OXT_DLLEXPORT_DEF
bool OXTDataInsert(OXTDataRef r_data, uindex_t p_at, OXTDataRef p_new_data)
{
    OXTAssert(OXTDataIsMutable(r_data));
    __OXTAssertIsData(p_new_data);
    
    if (r_data == p_new_data)
    {
        // Must copy first the prefix
        OXTAutoDataRef t_new_data_copy;
        if(!OXTDataCopy(r_data, &t_new_data_copy))
            return false;
        
        // Copy succeeded: can process recursively the insertion, and then release the newly created copy.
        // (OXT-Beyond: it was put in front, wherever p_at is)
        return OXTDataInsert(r_data, p_at, *t_new_data_copy);
    }
    
    if (__OXTDataIsIndirect(p_new_data))
        p_new_data = p_new_data -> contents;
    
    return OXTDataInsertBytes(r_data, p_at, p_new_data -> bytes, p_new_data -> byte_count);
}

OXT_DLLEXPORT_DEF
bool OXTDataInsertBytes(OXTDataRef self, uindex_t p_at, const byte_t *p_bytes, uindex_t p_byte_count)
{
    OXTAssert(OXTDataIsMutable(self));
    OXTAssert(nil != p_bytes);
    
    // Ensure the data ref is not indirect.
    if (__OXTDataIsIndirect(self))
        if (!__OXTDataResolveIndirect(self))
            return false;
    
    // Ensure there is room enough to copy the new bytes
    if (!__OXTDataExpandAt(self, p_at, p_byte_count))
        return false;
    
    // (OXT-Beyond: they were copied to the front, over what is there)
    OXTMemoryCopy(self -> bytes + p_at, p_bytes, p_byte_count);
    
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTDataRemove(OXTDataRef self, OXTRange p_range)
{
	OXTAssert(OXTDataIsMutable(self));
    
    // Ensure the data ref is not indirect.
    if (__OXTDataIsIndirect(self))
        if (!__OXTDataResolveIndirect(self))
            return false;
    
	__OXTDataClampRange(self, p_range);
    
	// Copy down the bytes above
	__OXTDataShrinkAt(self, p_range.offset, p_range.length);
    
	// We succeeded.
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTDataReplace(OXTDataRef r_data, OXTRange p_range, OXTDataRef p_new_data)
{
	OXTAssert(OXTDataIsMutable(r_data));
	__OXTAssertIsData(p_new_data);
    
	if (r_data == p_new_data)
	{
        OXTAutoDataRef t_new_data;
        
        if (!OXTDataCopy(p_new_data, &t_new_data))
            return false;
        
        return OXTDataReplace(r_data, p_range, *t_new_data);
    }
    
    if (__OXTDataIsIndirect(p_new_data))
        p_new_data = p_new_data -> contents;
    
    return OXTDataReplaceBytes(r_data, p_range, p_new_data -> bytes, p_new_data -> byte_count);
}

OXT_DLLEXPORT_DEF
bool OXTDataReplaceBytes(OXTDataRef self, OXTRange p_range, const byte_t *p_bytes, uindex_t p_byte_count)
{
    OXTAssert(OXTDataIsMutable(self));
    OXTAssert(nil != p_bytes);
    
    // Ensure the data ref is not indirect.
    if (__OXTDataIsIndirect(self))
        if (!__OXTDataResolveIndirect(self))
            return false;
    
    __OXTDataClampRange(self, p_range);
    
    // Work out the new size of the string.
    uindex_t t_new_char_count;
    t_new_char_count = self->byte_count - p_range.length + p_byte_count;
    
    if (t_new_char_count > self->byte_count)
    {
        // Expand the string at the end of the range by the amount extra we
        // need.
        if (!__OXTDataExpandAt(self, p_range.offset + p_range.length, t_new_char_count - self->byte_count))
            return false;
    }
    else if (t_new_char_count < self->byte_count)
    {
        // Shrink the last part of the range by the amount less we need.
        __OXTDataShrinkAt(self, p_range.offset + (p_range.length - (self->byte_count - t_new_char_count)), (self->byte_count - t_new_char_count));
    }
    
    // Copy across the replacement chars.
    OXTMemoryCopy(self->bytes + p_range.offset, p_bytes, p_byte_count);
    
    // We succeeded.
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTDataPad(OXTDataRef self, byte_t p_byte, uindex_t p_count)
{
    OXTAssert(OXTDataIsMutable(self));
    
    // Ensure the data ref is not indirect.
    if (__OXTDataIsIndirect(self))
        if (!__OXTDataResolveIndirect(self))
            return false;
    
	if (!__OXTDataExpandAt(self, self -> byte_count, p_count))
		return false;
	
	memset(self -> bytes + self -> byte_count - p_count, p_byte, p_count);
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTDataReverse(OXTDataRef self)
{
    OXTAssert(OXTDataIsMutable(self));

    // Ensure the data ref is not indirect
    if (__OXTDataIsIndirect(self))
        if (!__OXTDataResolveIndirect(self))
            return false;

    OXTInplaceReverse(self->bytes, self->byte_count);
    return true;
}

OXT_DLLEXPORT_DEF
compare_t OXTDataCompareTo(OXTDataRef p_left, OXTDataRef p_right)
{
	__OXTAssertIsData(p_left);
	__OXTAssertIsData(p_right);

    if (__OXTDataIsIndirect(p_left))
        p_left = p_left -> contents;
    
    if (__OXTDataIsIndirect(p_right))
        p_right = p_right -> contents;
    
    compare_t t_result;
    t_result = memcmp(p_left -> bytes, p_right -> bytes, OXTMin(p_left -> byte_count, p_right -> byte_count));
    
    if (t_result != 0)
        return t_result;
    
    // (Not by subtracting them: the difference can be more than a compare_t can
    // say.)
    if (p_left -> byte_count != p_right -> byte_count)
        return p_left -> byte_count < p_right -> byte_count ? -1 : 1;
    
    return 0;
}

// OXT-Beyond: OXTDataContains, OXTDataBeginsWith, OXTDataEndsWith and the two
// searches took the bytes of data that shares them with a copy from where data
// with bytes of its own has them, and found nothing. The search for the first
// place went on to the end of the data, whatever the end of the range was. It
// compared at each place, too; memchr() knows how to skip what can't be one.

// Where the needle is in the bytes, first or last. It isn't empty.
static bool __OXTDataFindBytes(const byte_t *p_bytes, uindex_t p_byte_count, const byte_t *p_needle, uindex_t p_needle_byte_count, bool p_last, uindex_t& r_offset)
{
    if (p_byte_count < p_needle_byte_count)
        return false;
    
    // The places it can begin at
    uindex_t t_place_count;
    t_place_count = p_byte_count - p_needle_byte_count + 1;
    
    if (p_last)
    {
        while (t_place_count-- > 0)
            if (p_bytes[t_place_count] == p_needle[0] &&
                memcmp(p_bytes + t_place_count, p_needle, p_needle_byte_count) == 0)
            {
                r_offset = t_place_count;
                return true;
            }
        return false;
    }
    
    const byte_t *t_place, *t_end;
    t_place = p_bytes;
    t_end = p_bytes + t_place_count;
    while (t_place < t_end &&
           (t_place = static_cast<const byte_t *>(memchr(t_place, p_needle[0], t_end - t_place))) != nil)
    {
        if (memcmp(t_place, p_needle, p_needle_byte_count) == 0)
        {
            r_offset = uindex_t(t_place - p_bytes);
            return true;
        }
        t_place++;
    }
    return false;
}

// Where it is in that part of the data, from where the part begins. Empty is
// nowhere.
static bool __OXTDataFind(OXTDataRef p_data, OXTDataRef p_needle, OXTRange p_range, bool p_last, uindex_t& r_offset)
{
    __OXTAssertIsData(p_data);
    __OXTAssertIsData(p_needle);
    
    if (__OXTDataIsIndirect(p_data))
        p_data = p_data -> contents;
    if (__OXTDataIsIndirect(p_needle))
        p_needle = p_needle -> contents;
    
    if (p_needle -> byte_count == 0)
        return false;
    
    __OXTDataClampRange(p_data, p_range);
    
    return __OXTDataFindBytes(p_data -> bytes + p_range . offset, p_range . length, p_needle -> bytes, p_needle -> byte_count, p_last, r_offset);
}

OXT_DLLEXPORT_DEF
bool OXTDataContains(OXTDataRef p_data, OXTDataRef p_needle)
{
    // Empty is in everything
    uindex_t t_offset;
    return OXTDataIsEmpty(p_needle) ||
        __OXTDataFind(p_data, p_needle, OXTRangeMake(0, UINDEX_MAX), false, t_offset);
}

OXT_DLLEXPORT_DEF
bool OXTDataBeginsWith(OXTDataRef p_data, OXTDataRef p_needle)
{
    uindex_t t_byte_count;
    t_byte_count = OXTDataGetLength(p_needle);
    
    return t_byte_count <= OXTDataGetLength(p_data) &&
        OXTMemoryCompare(OXTDataGetBytePtr(p_data), OXTDataGetBytePtr(p_needle), t_byte_count) == 0;
}

OXT_DLLEXPORT_DEF
bool OXTDataEndsWith(OXTDataRef p_data, OXTDataRef p_needle)
{
    uindex_t t_data_byte_count, t_byte_count;
    t_data_byte_count = OXTDataGetLength(p_data);
    t_byte_count = OXTDataGetLength(p_needle);
    
    return t_byte_count <= t_data_byte_count &&
        OXTMemoryCompare(OXTDataGetBytePtr(p_data) + t_data_byte_count - t_byte_count, OXTDataGetBytePtr(p_needle), t_byte_count) == 0;
}

OXT_DLLEXPORT_DEF
bool OXTDataFirstIndexOf(OXTDataRef p_data, OXTDataRef p_chunk, OXTRange p_range, uindex_t& r_index)
{
    return __OXTDataFind(p_data, p_chunk, p_range, false, r_index);
}

OXT_DLLEXPORT_DEF
bool OXTDataLastIndexOf(OXTDataRef p_data, OXTDataRef p_chunk, OXTRange p_range, uindex_t& r_index)
{
    return __OXTDataFind(p_data, p_chunk, p_range, true, r_index);
}

static void __OXTDataClampRange(OXTDataRef p_data, OXTRange& x_range)
{
	uindex_t t_left, t_right;
	t_left = OXTMin(x_range . offset, p_data -> byte_count);
	t_right = OXTMin(x_range . offset + OXTMin(x_range . length, UINDEX_MAX - x_range . offset), p_data->byte_count);
	x_range . offset = t_left;
	x_range . length = t_right - t_left;
}

static void __OXTDataShrinkAt(OXTDataRef r_data, uindex_t p_at, uindex_t p_count)
{
	// Shift the bytes above 'at' down to remove 'count'
	OXTMemoryMove(r_data->bytes + p_at, r_data->bytes + (p_at + p_count), r_data->byte_count - (p_at + p_count));
    
	// Now adjust the length of the string.
	r_data->byte_count -= p_count;
    
	// TODO: Shrink the buffer if its too big.
}

static bool __OXTDataExpandAt(OXTDataRef r_data, uindex_t p_at, uindex_t p_count)
{
	// Fetch the capacity.
	uindex_t t_capacity;
	t_capacity = r_data->capacity;
    
	// OXT-Beyond: the new number of bytes must fit into an uindex_t. It was
	// taken as it came out, so that 2 GB put after 2 GB made 0 bytes, which
	// fit, and the copy went to the front of the memory (a crash).
	if (p_count > UINDEX_MAX - r_data->byte_count)
		return OXTErrorThrowOutOfMemory();
    
	// (nothing to add needs no room)
	if (p_count == 0 && r_data->bytes != nil)
		return true;
    
	// The capacity field stores the total number of bytes that could fit, so
	// if we fit, we can fast-track.
	if (t_capacity != 0 && r_data->byte_count + p_count <= t_capacity)
	{
		// (a capacity is that of a block)
		OXTAssert(r_data->bytes != nil);

		// Shift up the bytes above
		OXTMemoryMove(r_data->bytes + p_at + p_count,r_data->bytes + p_at, r_data->byte_count - p_at);
        
		// Increase the byte_count.
		r_data->byte_count += p_count;
        
		// We succeeded.
		return true;
	}
    
	// If we get here then we need to reallocate first.
    
	// Reallocate - to at least current length + inserted length. (OXT-Beyond:
	// how much more is __OXTMemoryGrow's decision.)
	uindex_t t_new_capacity;
	bool t_is_growing;
	t_is_growing = t_capacity != 0 && (r_data->flags & kOXTDataFlagIsGrowing) != 0;
	if (!__OXTMemoryGrow(r_data->bytes, r_data->byte_count + p_count, p_count, t_is_growing, t_new_capacity))
		return false;
    
	// Shift up the bytes above
	OXTMemoryMove(r_data->bytes + p_at + p_count, r_data->bytes + p_at, r_data->byte_count - p_at);
    
	// Increase the byte_count.
	r_data->byte_count += p_count;
    
	// Update the capacity
	r_data -> capacity = t_new_capacity;
    
	// The second time that a block has become too small is remembered.
	if (t_capacity != 0)
		r_data -> flags |= kOXTDataFlagIsGrowing;
	else
		r_data -> flags &= ~kOXTDataFlagIsGrowing;
    
	// We succeeded.
	return true;
}

static bool __OXTDataMakeImmutable(__OXTData *self)
{
    if (!OXTMemoryResizeArray(self -> byte_count, self -> bytes, self -> byte_count))
        return false;
    
    // (OXT-Beyond: no room is left)
    self -> capacity = 0;
    return true;
}

static bool __OXTDataPassOnBlock(__OXTData *self, uindex_t& r_capacity)
{
    r_capacity = 0;
    if (!__OXTMemoryKeepsRoom(self -> byte_count, self -> capacity))
        return __OXTDataMakeImmutable(self);
    
    r_capacity = self -> capacity;
    return true;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF OXTDataRef kOXTEmptyData;

bool __OXTDataInitialize(void)
{
    if (!OXTDataCreateWithBytes(nil, 0, kOXTEmptyData))
        return false;
    
    // Allocate the array for the 256 single byte DataRefs.
    if (!OXTMemoryNewArray(256, __kOXTSingleBytes))
        return false;
    
    // Create each single byte DataRef.
    for(uindex_t i = 0; i < 256; i++)
    {
        byte_t t_byte;
        t_byte = (byte_t)i;
        if (!OXTDataCreateWithBytes(&t_byte, 1, __kOXTSingleBytes[i]))
            return false;
    }
    
    return true;
}

void __OXTDataFinalize(void)
{
    // Deallocate all the single byte DataRefs and their holding array.
    for(uindex_t i = 0; i < 256; i++)
        OXTValueRelease(__kOXTSingleBytes[i]);
    OXTMemoryDeleteArray(__kOXTSingleBytes);
    __kOXTSingleBytes = nil;
    
    OXTValueRelease(kOXTEmptyData);
    // OXT-Beyond: forgotten, as kOXTEmptyArray is (__OXTArrayFinalize):
    // OXTDataCreateWithBytes gives kOXTEmptyData while it is not nil
    kOXTEmptyData = nil;
}

void __OXTDataDestroy(__OXTData *self)
{
    if (__OXTDataIsIndirect(self))
    {
        OXTValueRelease(self -> contents);
    }
    else
    {
        if (self -> bytes != nil)
            OXTMemoryDeleteArray(self -> bytes);
    }
}

bool __OXTDataImmutableCopy(__OXTData *self, bool p_release, __OXTData *&r_immutable_value)
{
    if (!p_release)
        return OXTDataCopy(self, r_immutable_value);
    return OXTDataCopyAndRelease(self, r_immutable_value);
}

bool __OXTDataIsEqualTo(__OXTData *self, __OXTData *p_other_data)
{
    return OXTDataIsEqualTo(self, p_other_data);
}

hash_t __OXTDataHash(__OXTData *self)
{
    // (OXT-Beyond: also of data that shares its bytes with a copy)
    if (__OXTDataIsIndirect(self))
        self = self -> contents;
    
    return OXTHashBytes(self -> bytes, self -> byte_count);
}

bool __OXTDataCopyDescription(__OXTData *self, OXTStringRef &r_description)
{
	return OXTStringFormat (r_description, "<data: %u B>",
	                       OXTDataGetLength (self));
}

////////////////////////////////////////////////////////////////////////////////

static bool __OXTDataCreateIndirect(__OXTData *data, __OXTData*& r_data)
{
    OXTDataRef self;
    if (!__OXTValueCreate(kOXTValueTypeCodeData, self))
        return false;
    
    self -> contents = OXTValueRetain(data);
    self -> flags |= kOXTDataFlagIsIndirect | kOXTDataFlagIsMutable;
    
    r_data = self;
    return true;
}

static bool __OXTDataIsIndirect(__OXTData *self)
{
    return (self -> flags & kOXTDataFlagIsIndirect) != 0;
}

static bool __OXTDataMakeIndirect(__OXTData *self)
{
    // If we are already indirect, there's nothing to do.
    if (__OXTDataIsIndirect(self))
        return true;
    
    uindex_t t_capacity;
    if (!__OXTDataPassOnBlock(self, t_capacity))
        return false;
    
    // Create a new direct data ref for self to reference
    OXTDataRef t_data;
    if (!__OXTValueCreate(kOXTValueTypeCodeData, t_data))
        return false;
    
    // Share the buffer and assign flags & count
    t_data -> flags |= self -> flags;
    t_data -> flags &= ~kOXTDataFlagIsMutable;
    t_data -> byte_count = self -> byte_count;
    t_data -> bytes = self -> bytes;
    t_data -> capacity = t_capacity;
    
    // 'self' now becomes indirect with a reference to the new data ref.
    self -> flags |= kOXTDataFlagIsIndirect;
    self -> contents = t_data;
    return true;
}

static bool __OXTDataResolveIndirect(__OXTData *self)
{
    // Make sure we are indirect.
    OXTAssert(__OXTDataIsIndirect(self));
    
    // Fetch the reference.
    OXTDataRef t_data;
    t_data = self -> contents;
    
    // If the data ref only has a single reference, then re-absorb; otherwise
    // copy. (A unique value has to stay what it is while it is there.)
    if (self -> contents -> references == 1 && !OXTValueIsUnique(t_data))
    {
        self -> byte_count = t_data -> byte_count;
        self -> capacity = t_data -> capacity;
        self -> bytes = t_data -> bytes;

        t_data -> byte_count = 0;
        t_data -> bytes = nil;

        OXTValueRelease(t_data);
    }
    else
    {
        // OXT-Beyond: copied before it is let go of, as a string is: without
        // memory for the copy, 'self' still has the bytes it had. (And not
        // into an OXTMemoryNewArray, which clears what the copy fills.)
        byte_t *t_bytes;
        if (!OXTMemoryAllocateCopy(t_data -> bytes, t_data -> byte_count, t_bytes))
            return false;
        
        self -> bytes = t_bytes;
        self -> byte_count = t_data -> byte_count;
        // (a block of its own, made for these bytes)
        self -> capacity = 0;

        OXTValueRelease(t_data);
    }
    
    self -> flags &= ~kOXTDataFlagIsIndirect;
    
    return true;
}

static bool __OXTDataCopyMutable(__OXTData *self, __OXTData*& r_new_data)
{
    uindex_t t_capacity;
    if (!__OXTDataPassOnBlock(self, t_capacity))
        return false;
    
    __OXTData *t_data;
    t_data = nil;
    
    if (self -> byte_count == 0)
    {
        t_data = OXTValueRetain(kOXTEmptyData);
        OXTMemoryDeleteArray(self -> bytes);
    }
    else
    {
        if (!__OXTValueCreate(kOXTValueTypeCodeData, t_data))
            return false;
        
        t_data -> byte_count = self -> byte_count;
        t_data -> bytes = self -> bytes;
        t_data -> capacity = t_capacity;
        t_data -> flags |= self -> flags & kOXTDataFlagIsGrowing;
    }
    
    self -> byte_count = 0;
    self -> bytes = nil;
    self -> contents = OXTValueRetain(t_data);
    self -> flags |= kOXTDataFlagIsIndirect;
    
    r_new_data = t_data;
    return true;
}

