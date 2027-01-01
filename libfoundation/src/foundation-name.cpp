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
   Seth Morrow (2026) and Stam Kapetanakis (2026); its Git history and
   CHANGELOG.md say what changed. */

#include <foundation.h>

#include "foundation-private.h"

#include "foundation-string-hash.h"

#include <atomic>

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF OXTNameRef kOXTEmptyName;
OXT_DLLEXPORT_DEF OXTNameRef kOXTTrueName;
OXT_DLLEXPORT_DEF OXTNameRef kOXTFalseName;

////////////////////////////////////////////////////////////////////////////////

static OXTNameRef *s_name_table;
static uindex_t s_name_table_occupancy;
static uindex_t s_name_table_capacity;

// The names of the small non-negative integers are in constant demand as
// array keys - every access to tArray[i] needs the name for i. Each one is
// therefore kept, with a reference of its own, from the first time it is
// asked for by index, so that asking again is just a matter of retaining it.
enum
{
    kOXTNameIndexCacheSize = 4096,
};
static std::atomic<__OXTName *> s_name_index_cache[kOXTNameIndexCacheSize];

////////////////////////////////////////////////////////////////////////////////

static void __OXTNameGrowTable(void);
static void __OXTNameShrinkTable(void);

////////////////////////////////////////////////////////////////////////////////

/* HASH VALUE STORAGE
 *
 * On 32-bit systems, the hash value is stored in a separate field in the
 * __OXTName structure.
 *
 * On 64-bit systems, in order to minimize the size of the name struct, it is
 * stored partially in the flags word (28-bits) and then the remaining 4-bits
 * split equally between the bottom two bits of the next and key ptr fields.
 *
 * The following 'accessor' functions hide the bit-twiddling details of this.
 */

static inline hash_t __OXTNameReduceHash(hash_t p_hash)
{
    return p_hash;
}

static inline hash_t __OXTNameGetHash(__OXTName* p_name)
{
#ifdef __32_BIT__
    return p_name->hash;
#else
    return (p_name->flags & kOXTValueFlagsNameHashMask) |
            ((p_name->next & 0x3) << kOXTValueFlagsNameHashBits) |
            ((p_name->key & 0x3) << (kOXTValueFlagsNameHashBits + 2));
#endif
}

static inline void __OXTNameSetHash(__OXTName* p_name, hash_t p_hash)
{
#ifdef __32_BIT__
    p_name->hash = p_hash;
#else
    p_name->flags = (p_name->flags & kOXTValueFlagsTypeCodeMask) | (p_hash & kOXTValueFlagsNameHashMask);
    p_name->next = (p_name->next & ~0x3) | ((p_hash >> kOXTValueFlagsNameHashBits) & 0x3);
    p_name->key = (p_name->key & ~0x3) | ((p_hash >> (kOXTValueFlagsNameHashBits + 2)));
#endif
}

static inline __OXTName *__OXTNameGetKey(__OXTName* p_name)
{
#ifdef __32_BIT__
    return p_name->key;
#else
    return (__OXTName *)(p_name->key & ~0x3);
#endif
}

static inline void __OXTNameSetKey(__OXTName* p_name, __OXTName* p_key)
{
#ifdef __32_BIT__
    p_name->key = p_key;
#else
    p_name->key = ((uintptr_t)p_key) | (p_name->key & 0x3);
#endif
}

static inline __OXTName *__OXTNameGetNext(__OXTName* p_name)
{
#ifdef __32_BIT__
    return p_name->next;
#else
    return (__OXTName *)(p_name->next & ~0x3);
#endif
}

static inline void __OXTNameSetNext(__OXTName* p_name, __OXTName* p_next)
{
#ifdef __32_BIT__
    p_name->next = p_next;
#else
    p_name->next = ((uintptr_t)p_next) | (p_name->next & 0x3);
#endif
}

////////////////////////////////////////////////////////////////////////////////

static void __OXTNameIndexToNativeChars(index_t p_value, char_t r_chars[16], uindex_t& r_char_count)
{
    static const char kDigits[201] =
        "0001020304050607080910111213141516171819"
        "2021222324252627282930313233343536373839"
        "4041424344454647484950515253545556575859"
        "6061626364656667686970717273747576777879"
        "8081828384858687888990919293949596979899";
    
    r_char_count = 0;
    
    // OXT-Beyond: negated as an unsigned value. -p_value overflows for
    // INT32_MIN (undefined behaviour, which UBSan reports); 0 - p_value in
    // the unsigned type gives the digits it always had. The digits are
    // counted, then written, from the same magnitude.
    uindex_t t_magnitude;
    if (p_value < 0)
    {
        r_chars[r_char_count++] = '-';
        t_magnitude = uindex_t(0) - uindex_t(p_value);
    }
    else
        t_magnitude = uindex_t(p_value);

    uindex_t t_value = t_magnitude;

    uint32_t t_length = 1;
    for (;;) {
        if (t_value < 10) break;
        if (t_value < 100) { t_length += 1; break; }
        if (t_value < 1000) { t_length += 2; break; }
        if (t_value < 10000) { t_length += 3; break; }
        t_value /= 10000U;
        t_length += 4;
    }
    
    t_value = t_magnitude;

    r_char_count += t_length;
    
    uindex_t t_next =
        r_char_count - 1;
    
    while(t_value >= 100)
    {
        index_t t_offset =
                    (t_value % 100) * 2;
        
        t_value /= 100;
        
        r_chars[t_next] = kDigits[t_offset + 1];
        r_chars[t_next - 1] = kDigits[t_offset];
        
        t_next -= 2;
    }
    
    if (t_value < 10)
    {
        r_chars[t_next] = '0' + t_value;
    }
    else
    {
        index_t t_offset =
                    t_value * 2;
        
        r_chars[t_next] = kDigits[t_offset + 1];
        r_chars[t_next - 1] = kDigits[t_offset];
    }
}

static hash_t __OXTNameIndexHash(const char_t *p_chars, uindex_t p_char_count)
{
    OXTHashCharsContext t_hash;
    switch(p_char_count)
    {
    case 11:
        t_hash.consume(*p_chars++);
        [[fallthrough]];
    case 10:
        t_hash.consume(*p_chars++);
        [[fallthrough]];
    case 9:
        t_hash.consume(*p_chars++);
        [[fallthrough]];
    case 8:
        t_hash.consume(*p_chars++);
        [[fallthrough]];
    case 7:
        t_hash.consume(*p_chars++);
        [[fallthrough]];
    case 6:
        t_hash.consume(*p_chars++);
        [[fallthrough]];
    case 5:
        t_hash.consume(*p_chars++);
        [[fallthrough]];
    case 4:
        t_hash.consume(*p_chars++);
        [[fallthrough]];
    case 3:
        t_hash.consume(*p_chars++);
        [[fallthrough]];
    case 2:
        t_hash.consume(*p_chars++);
        [[fallthrough]];
    case 1:
        t_hash.consume(*p_chars++);
        break;
    }
    return t_hash;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
OXTNameRef OXTNAME(const char *p_string)
{
	OXTStringRef t_string;
	t_string = OXTSTR(p_string);
	
	OXTNameRef t_name;
	/* UNCHECKED */ OXTNameCreate(t_string, t_name);

	return t_name;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTNameCreate(OXTStringRef p_string, OXTNameRef& r_name)
{
	__OXTAssertIsString(p_string);

	if (p_string -> char_count == 0 && kOXTEmptyName != nil)
	{
		OXTValueRetain(kOXTEmptyName);
		r_name = kOXTEmptyName;
		return true;
	}

	// Compute the has of the characters, up to case.
	hash_t t_hash;
	t_hash = OXTStringHash(p_string, kOXTStringOptionCompareCaseless);
    
    // Reduce the hash to the size we store
    t_hash = __OXTNameReduceHash(t_hash);

	// Calculate the index of the chain in the name table where this might be
	// found. The capacity is always a power-of-two, so its just a mask op.
	uindex_t t_index;
	t_index = t_hash & (s_name_table_capacity - 1);

	// Search for the first representation of the would-be name's equivalence
	// class.
	__OXTName *t_key_name;
	t_key_name = s_name_table[t_index];
	while(t_key_name != nil)
	{
		// If the string matches, then we are done - notice we compare the
		// full hash first.
		if (t_hash == __OXTNameGetHash(t_key_name) &&
			OXTStringIsEqualTo(p_string, t_key_name -> string, kOXTStringOptionCompareCaseless))
			break;

		// Otherwise skip all other members of the same equivalence class.
		while(__OXTNameGetNext(t_key_name) != nil &&
				__OXTNameGetKey(t_key_name) == __OXTNameGetKey(__OXTNameGetNext(t_key_name)))
            t_key_name = __OXTNameGetNext(t_key_name);

        // Next name must be the next one.
        t_key_name = __OXTNameGetNext(t_key_name);
	}

	// Now search within the equivalence class for one with the same string and
	// return immediately if we find a match.
	__OXTName *t_name = nil;
	for(t_name = t_key_name; t_name != nil && __OXTNameGetKey(t_name) == t_key_name; t_name = __OXTNameGetNext(t_name))
		if (OXTStringIsEqualTo(p_string, t_name -> string, kOXTStringOptionCompareExact))
		{
			t_name -> references += 1;
			r_name = t_name;
			return true;
		}

	// We haven't found an exact match, so we create a new name...
	bool t_success;
	t_success = true;

	// Allocate a name record.
	if (t_success)
		t_success = __OXTValueCreate(kOXTValueTypeCodeName, t_name);

	// Copy the string (as immutable).
	if (t_success)
		t_success = OXTStringCopy(p_string, t_name -> string);

	// Now add the name to the table and fill in the rest of the fields.
	if (t_success)
	{
		// If there is no existing equivalence class, we chain at the start,
		// otherwise we insert the name after the representative.
		if (t_key_name == nil)
		{
			// To keep hashin efficient, we (try to) double the size of the
			// table each time occupancy reaches capacity.
			if (s_name_table_occupancy == s_name_table_capacity)
			{
				__OXTNameGrowTable();
				t_index = t_hash & (s_name_table_capacity - 1);
			}

			// Increase occupancy.
			s_name_table_occupancy += 1;

            __OXTNameSetNext(t_name, s_name_table[t_index]);
            __OXTNameSetKey(t_name, t_name);
			s_name_table[t_index] = t_name;
		}
		else
		{
            __OXTNameSetNext(t_name, __OXTNameGetNext(t_key_name));
            __OXTNameSetKey(t_name, t_key_name);
            __OXTNameSetNext(t_key_name, t_name);

			// Increment the reference count of the representative as we need
			// it to 'hang around' for the entire lifetime of all others in the
			// equivalence class to give a search handle.
			t_key_name -> references += 1;
		}

		// Record the hash (speeds up searching and such).
        __OXTNameSetHash(t_name, t_hash);

		// Return the new name.
		r_name = t_name;
	}
	else if (t_name != nil)
	{
		OXTValueRelease(t_name -> string);
		OXTMemoryDelete(t_name);
	}

	return t_success;
}

static bool __OXTNameCreateWithIndexUncached(index_t p_index, OXTNameRef& r_name);

OXT_DLLEXPORT_DEF
bool OXTNameCreateWithIndex(index_t p_index, OXTNameRef& r_name)
{
    if (p_index < 0 || p_index >= kOXTNameIndexCacheSize)
        return __OXTNameCreateWithIndexUncached(p_index, r_name);
    
    __OXTName *t_name;
    t_name = s_name_index_cache[p_index] . load(std::memory_order_relaxed);
    if (t_name == nil)
    {
        if (!__OXTNameCreateWithIndexUncached(p_index, t_name))
            return false;
        
        // The reference just obtained becomes the cache's, unless another
        // thread has filled the slot in the meantime.
        __OXTName *t_existing = nil;
        if (!s_name_index_cache[p_index] . compare_exchange_strong(t_existing, t_name))
        {
            OXTValueRelease(t_name);
            t_name = t_existing;
        }
    }
    
    r_name = OXTValueRetain(t_name);
    return true;
}

static bool __OXTNameCreateWithIndexUncached(index_t p_index, OXTNameRef& r_name)
{
    char_t t_chars[11] = {};
    uindex_t t_char_count;
    __OXTNameIndexToNativeChars(p_index, t_chars, t_char_count);
    
    // Compute the hash of the characters, up to case.
    hash_t t_hash;
    t_hash = __OXTNameIndexHash(t_chars, t_char_count);
    
    // Reduce the hash to the size we store
    t_hash = __OXTNameReduceHash(t_hash);
    
    // Calculate the index of the chain in the name table where this might be
    // found. The capacity is always a power-of-two, so its just a mask op.
    uindex_t t_index;
    t_index = t_hash & (s_name_table_capacity - 1);
    
    // Search for the first representation of the would-be name's equivalence
    // class.
    __OXTName *t_key_name;
    t_key_name = s_name_table[t_index];
    while(t_key_name != nil)
    {
        // If the string matches, then we are done - notice we compare the
        // full hash first.
        if (t_hash == __OXTNameGetHash(t_key_name) &&
            __OXTNameGetKey(t_key_name) == t_key_name &&
            OXTStringIsEqualToNativeChars(t_key_name -> string, t_chars, t_char_count, kOXTStringOptionCompareExact))
        {
            t_key_name -> references += 1;
            r_name = t_key_name;
            return true;
        }
        
        // Next name must be the next one.
        t_key_name = __OXTNameGetNext(t_key_name);
    }
    
    // We haven't found an exact match, so we create a new name...
    bool t_success;
    t_success = true;
    
    // Allocate a name record.
    __OXTName *t_name = nil;
    if (t_success)
        t_success = __OXTValueCreate(kOXTValueTypeCodeName, t_name);
    
    // Copy the string (as immutable).
    if (t_success)
        t_success = OXTStringCreateWithNativeChars(t_chars, t_char_count, t_name -> string);
    
    // Now add the name to the table and fill in the rest of the fields.
    if (t_success)
    {
        // To keep hashin efficient, we (try to) double the size of the
        // table each time occupancy reaches capacity.
        if (s_name_table_occupancy == s_name_table_capacity)
        {
            __OXTNameGrowTable();
            t_index = t_hash & (s_name_table_capacity - 1);
        }
        
        // Increase occupancy.
        s_name_table_occupancy += 1;
        
        __OXTNameSetNext(t_name, s_name_table[t_index]);
        __OXTNameSetKey(t_name, t_name);
        s_name_table[t_index] = t_name;

        // Record the hash (speeds up searching and such).
        __OXTNameSetHash(t_name, t_hash);
        
        // Return the new name.
        r_name = t_name;
    }
    else if (t_name != nil)
    {
        OXTValueRelease(t_name -> string);
        OXTMemoryDelete(t_name);
    }
    
    return t_success;
}

OXT_DLLEXPORT_DEF
bool OXTNameCreateWithNativeChars(const char_t *p_chars, uindex_t p_count, OXTNameRef& r_name)
{
	OXTStringRef t_string;
	if (!OXTStringCreateWithNativeChars(p_chars, p_count, t_string))
		return false;
	if (!OXTNameCreateAndRelease(t_string, r_name))
	{
		OXTValueRelease(t_string);
		return false;
	}
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTNameCreateWithChars(const unichar_t *p_chars, uindex_t p_count, OXTNameRef& r_name)
{
	OXTStringRef t_string;
	if (!OXTStringCreateWithChars(p_chars, p_count, t_string))
		return false;
	return OXTNameCreateAndRelease(t_string, r_name);
}

OXT_DLLEXPORT_DEF
bool OXTNameCreateAndRelease(OXTStringRef p_string, OXTNameRef& r_name)
{
	if (OXTNameCreate(p_string, r_name))
	{
		OXTValueRelease(p_string);
		return true;
	}

	return false;
}

OXT_DLLEXPORT_DEF
OXTNameRef OXTNameLookupCaseless(OXTStringRef p_string)
{
	// Compute the hash of the characters, up to case.
	hash_t t_hash;
	t_hash = OXTStringHash(p_string, kOXTStringOptionCompareCaseless);
    
    // Reduce the hash to the size we store
    t_hash = __OXTNameReduceHash(t_hash);
    
	// Calculate the index of the chain in the name table where this name might
	// be found. The capacity is always a power-of-two, so its just a mask op.
	uindex_t t_index;
	t_index = t_hash & (s_name_table_capacity - 1);

	// Search for the first representative of the would-be name's equivalence class.
	__OXTName *t_key_name;
	t_key_name = s_name_table[t_index];
	while(t_key_name != nil)
	{
		// If the string matches, then we are done - notice we compare the full
		// hash first.
		if (t_hash == __OXTNameGetHash(t_key_name) &&
			OXTStringIsEqualTo(p_string, t_key_name -> string, kOXTStringOptionCompareCaseless))
			break;

        // Otherwise skip all other members of the same equivalence class.
        while(__OXTNameGetNext(t_key_name) != nil &&
              __OXTNameGetKey(t_key_name) == __OXTNameGetKey(__OXTNameGetNext(t_key_name)))
            t_key_name = __OXTNameGetNext(t_key_name);

        // Next name must be the next one
        t_key_name = __OXTNameGetNext(t_key_name);
	}

	return t_key_name;
}

OXTNameRef OXTNameLookupIndex(index_t p_index)
{
    char_t t_chars[11] = {};
    uindex_t t_char_count;
    __OXTNameIndexToNativeChars(p_index, t_chars, t_char_count);
    
    // Compute the hash of the characters, up to case.
    hash_t t_hash;
    t_hash = __OXTNameIndexHash(t_chars, t_char_count);
    
    // Reduce the hash to the size we store
    t_hash = __OXTNameReduceHash(t_hash);
    
    // Calculate the index of the chain in the name table where this name might
    // be found. The capacity is always a power-of-two, so its just a mask op.
    uindex_t t_index;
    t_index = t_hash & (s_name_table_capacity - 1);
    
    // Search for the first representative of the would-be name's equivalence class.
    __OXTName *t_key_name;
    t_key_name = s_name_table[t_index];
    while(t_key_name != nil)
    {
        // If the string matches, then we are done - notice we compare the full
        // hash first. As an index as a string consists of folded chars, we can
        // use exact comparison.
        if (t_hash == __OXTNameGetHash(t_key_name) &&
            __OXTNameGetKey(t_key_name) == t_key_name &&
            OXTStringIsEqualToNativeChars(t_key_name -> string, t_chars, t_char_count, kOXTStringOptionCompareExact))
            break;
        
        // Next name must be the next one
        t_key_name = __OXTNameGetNext(t_key_name);
    }
    
    return t_key_name;
}

OXT_DLLEXPORT_DEF
uintptr_t OXTNameGetCaselessSearchKey(OXTNameRef self)
{
	__OXTAssertIsName(self);
	return (uintptr_t)__OXTNameGetKey(self);
}

OXT_DLLEXPORT_DEF
OXTStringRef OXTNameGetString(OXTNameRef self)
{
	__OXTAssertIsName(self);
	return self -> string;
}

OXT_DLLEXPORT_DEF
bool OXTNameIsEmpty(OXTNameRef self)
{
	return self == kOXTEmptyName;
}

OXT_DLLEXPORT_DEF
bool OXTNameIsEqualToCaseless(OXTNameRef self, OXTNameRef p_other_name)
{
	__OXTAssertIsName(self);
	__OXTAssertIsName(p_other_name);

	return self == p_other_name ||
			__OXTNameGetKey(self) == __OXTNameGetKey(p_other_name);
}

OXT_DLLEXPORT_DEF
bool OXTNameIsEqualTo(OXTNameRef self, OXTNameRef p_other_name, OXTStringOptions p_options)
{
	__OXTAssertIsName(self);
	__OXTAssertIsName(p_other_name);

    if (self == p_other_name)
        return true;

    if (p_options == kOXTStringOptionCompareExact)
        return false;
    
    if (p_options == kOXTStringOptionCompareCaseless)
        return __OXTNameGetKey(self) == __OXTNameGetKey(p_other_name);
    
    return OXTStringIsEqualTo(self -> string, p_other_name -> string, p_options);
}

////////////////////////////////////////////////////////////////////////////////

void __OXTNameDestroy(__OXTName *self)
{
	// Compute the index in the table
	uindex_t t_index;
	t_index = __OXTNameGetHash(self) & (s_name_table_capacity - 1);

	// Find the previous link in the chain
	__OXTName *t_previous;
	t_previous = nil;
	for(__OXTName *t_name = s_name_table[t_index]; t_name != self; t_name = __OXTNameGetNext(t_name))
		t_previous = t_name;

	// Update the previous name's next field
	if (t_previous == nil)
		s_name_table[t_index] = __OXTNameGetNext(self);
	else
        __OXTNameSetNext(t_previous, __OXTNameGetNext(self));

	// If this name is not the key then remove our reference to it. Otherwise
	// adjust occupancy appropriately.
	if (__OXTNameGetKey(self) != self)
		OXTValueRelease(__OXTNameGetKey(self));
	else
	{
		// Reduce occupancy of the table
		s_name_table_occupancy -= 1;

		// If the table is too sparse, reduce its size (current heuristic has the
		// threshold at 33%).
		if (s_name_table_capacity > 1024 && s_name_table_occupancy * 16 / s_name_table_capacity < 5)
			__OXTNameShrinkTable();
	}

	// Delete the resources
	OXTValueRelease(self -> string);
}

bool __OXTNameCopyDescription(__OXTName *self, OXTStringRef& r_string)
{
	return OXTStringCopy(self -> string, r_string);
}

hash_t __OXTNameHash(__OXTName *self)
{
	return __OXTNameGetHash(self);
}

////////////////////////////////////////////////////////////////////////////////

static void __OXTNameRelocateTableEntries(uindex_t p_start, uindex_t p_finish, uindex_t p_new_capacity)
{
	// Loop through the entries, moving them as necessary. As the hash-table
	// grows by powers of two, an entry either stays put or moves to outside
	// the range of consideration.
	for(uindex_t t_old_index = p_start; t_old_index < p_finish; t_old_index++)
	{
		// The last name in the chain we previously processed which might
		// get its 'next' field updated.
		OXTNameRef t_previous;
		t_previous = nil;

		// The first name in the current chain being processed.
		OXTNameRef t_first;
		t_first = s_name_table[t_old_index];
		while(t_first != nil)
		{
			// Compute the new index.
			uindex_t t_new_index;
			t_new_index = __OXTNameGetHash(t_first) & (p_new_capacity - 1);

			// Search for the last name to relocate.
			OXTNameRef t_last;
			for(t_last = t_first; __OXTNameGetNext(t_last) != nil; t_last = __OXTNameGetNext(t_last))
				if ((__OXTNameGetHash(__OXTNameGetNext(t_last)) & (p_new_capacity - 1)) != t_new_index)
					break;

			// Record the next name to process after this chain.
			OXTNameRef t_next;
			t_next = __OXTNameGetNext(t_last);

			// If the new index is different from the old, then we need to move
			// the names from first->last.
			if (t_new_index != t_old_index)
			{
				// Remove the link from the previous name, or the table at the
				// old index.
				if (t_previous != nil)
                    __OXTNameSetNext(t_previous, __OXTNameGetNext(t_last));
				else
					s_name_table[t_old_index] = __OXTNameGetNext(t_last);

				// Push the chain of names onto the front of the table at the
				// new index.
				__OXTNameSetNext(t_last, s_name_table[t_new_index]);
				s_name_table[t_new_index] = t_first;
			}
			else
				t_previous = t_last;

			// Move to the next chain.
			t_first = t_next;
		}
	}
}

static void __OXTNameGrowTable(void)
{
	// First attempt to double the table size.
	if (!OXTMemoryResizeArray(s_name_table_capacity * 2, s_name_table, s_name_table_capacity))
		return;

	// Now relocate any entries from the used half that need to be moved to the
	// upper half (another bit has become available to determine spread).
	__OXTNameRelocateTableEntries(0, s_name_table_capacity / 2, s_name_table_capacity);
}

static void __OXTNameShrinkTable(void)
{
	// First relocate any entries from the upper half of the table to the lower
	// half (a bit has been removed from that which determines spread).
	__OXTNameRelocateTableEntries(s_name_table_capacity / 2, s_name_table_capacity, s_name_table_capacity / 2);

	// Now resize the array.
	OXTMemoryResizeArray(s_name_table_capacity / 2, s_name_table, s_name_table_capacity);
}

////////////////////////////////////////////////////////////////////////////////

bool __OXTNameInitialize(void)
{
	if (!OXTMemoryNewArray(1024, s_name_table, s_name_table_capacity))
		return false;

	if (!OXTNameCreate(kOXTEmptyString, kOXTEmptyName))
		return false;

	if (!OXTNameCreate(kOXTTrueString, kOXTTrueName))
		return false;
		
	if (!OXTNameCreate(kOXTFalseString, kOXTFalseName))
		return false;

	s_name_table_occupancy = 0;

	return true;
}

void __OXTNameFinalize(void)
{
    for(uindex_t i = 0; i < kOXTNameIndexCacheSize; i++)
    {
        __OXTName *t_name;
        t_name = s_name_index_cache[i] . exchange(nil);
        if (t_name != nil)
            OXTValueRelease(t_name);
    }

	OXTValueRelease(kOXTEmptyName);
	kOXTEmptyName = nil;

    OXTValueRelease(kOXTTrueName);
    kOXTTrueName = nil;

    OXTValueRelease(kOXTFalseName);
    kOXTFalseName = nil;

	OXTMemoryDeleteArray(s_name_table);
	s_name_table = nil;
	s_name_table_capacity = 0;
	s_name_table_occupancy = 0;
}

////////////////////////////////////////////////////////////////////////////////

#ifdef __DUMP
void OXTNameDumpTable(void)
{
	FILE *t_output;
	t_output = fopen("C:\\Users\\Mark\\Desktop\\mcnamedump.txt", "w");
	if (t_output == nil)
		return;

	uint32_t t_singleton_count, t_variants_count;
	t_singleton_count = 0;
	t_variants_count = 0;

	for(uint32_t i = 0; i < s_name_table_capacity; i++)
	{
		if (s_name_table[i] == nil)
			continue;

		OXTNameRef t_name;
		t_name = s_name_table[i];
		while(t_name != nil)
		{
			if (t_name -> references == 1)
				t_singleton_count++;

			OXTNameRef t_other_name;
			fprintf(t_output, "'%s' (%u)", t_name -> string -> chars, t_name -> references);
			for(t_other_name = t_name -> next; t_other_name != nil && t_other_name -> key == t_name; t_other_name = t_other_name -> next)
			{
				fprintf(t_output, " : '%s' (%u)", t_other_name -> string -> chars, t_other_name -> references);
				t_variants_count++;
			}
			fprintf(t_output, "\n");

			t_name = t_other_name;

		}
	}

	fprintf(t_output, "\nSingleton Count = %u\nVariants Count = %u\n", t_singleton_count, t_variants_count);

	fclose(t_output);
}
#endif

