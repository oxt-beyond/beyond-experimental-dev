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

#include "foundation-auto.h"

#include "foundation-private.h"

////////////////////////////////////////////////////////////////////////////////

static bool __OXTSetClone(OXTSetRef self, bool as_mutable, OXTSetRef& r_new_self);

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTSetCreateSingleton(uindex_t p_element, OXTSetRef& r_set)
{
	return OXTSetCreateWithIndices(&p_element, 1, r_set);
}

OXT_DLLEXPORT_DEF
bool OXTSetCreateWithIndices(uindex_t *p_elements, uindex_t p_element_count, OXTSetRef& r_set)
{
	if (p_element_count == 0)
	{
		if (nil != kOXTEmptySet)
		{
			r_set = OXTValueRetain(kOXTEmptySet);
			return true;
		}
	}
	else
	{
		OXTAssert(nil != p_elements);
	}

	OXTAutoSetRef t_set;
	if (!OXTSetCreateMutable(&t_set))
		return false;

	for(uindex_t i = 0; i < p_element_count; i++)
		if (!OXTSetIncludeIndex(*t_set, p_elements[i]))
			return false;

	if (!t_set . MakeImmutable())
		return false;

	r_set = t_set . Take();
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTSetCreateWithLimbsAndRelease(uindex_t *p_limbs, uindex_t p_limb_count, OXTSetRef& r_set)
{
	OXTAssert(nil != p_limbs);

	__OXTSet *self;
	if (!__OXTValueCreate(kOXTValueTypeCodeSet, self))
		return false;

	self -> limbs = p_limbs;
	self -> limb_count = p_limb_count;

	r_set = self;

	return true;
}

OXT_DLLEXPORT_DEF
bool OXTSetCreateMutable(OXTSetRef& r_set)
{
	__OXTSet *self;
	if (!__OXTValueCreate(kOXTValueTypeCodeSet, self))
		return false;

	self -> flags |= kOXTSetFlagIsMutable;

	r_set = self;

	return true;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTSetCopy(OXTSetRef self, OXTSetRef& r_new_set)
{
	__OXTAssertIsSet(self);

	if (!OXTSetIsMutable(self))
	{
		r_new_set = OXTValueRetain(self);
		return true;
	}
	return __OXTSetClone(self, false, r_new_set);
}

OXT_DLLEXPORT_DEF
bool OXTSetCopyAndRelease(OXTSetRef self, OXTSetRef& r_new_set)
{
	__OXTAssertIsSet(self);

	if (!OXTSetIsMutable(self))
	{
		r_new_set = self;
		return true;
	}

	if (self -> references == 1)
	{
		self -> flags &= ~kOXTSetFlagIsMutable;
		r_new_set = self;
		return true;
	}

	if (!__OXTSetClone(self, false, r_new_set))
		return false;
	
	OXTValueRelease(self);
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTSetMutableCopy(OXTSetRef self, OXTSetRef& r_new_set)
{
	__OXTAssertIsSet(self);
	return __OXTSetClone(self, true, r_new_set);
}

OXT_DLLEXPORT_DEF
bool OXTSetMutableCopyAndRelease(OXTSetRef self, OXTSetRef& r_new_set)
{
	__OXTAssertIsSet(self);

	// (A unique value is one that others may get at any time, so it can't be the
	// one that changes.)
	if (self -> references == 1 && !OXTValueIsUnique(self))
	{
		self -> flags |= kOXTSetFlagIsMutable;
		r_new_set = self;
		return true;
	}

	if (!__OXTSetClone(self, true, r_new_set))
		return false;
	
	OXTValueRelease(self);
	return true;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTSetIsMutable(OXTSetRef self)
{
	__OXTAssertIsSet(self);

	return (self -> flags & kOXTSetFlagIsMutable) != 0;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTSetIsEmpty(OXTSetRef self)
{
	__OXTAssertIsSet(self);

	for(uindex_t i = 0; i < self -> limb_count; i++)
		if (self -> limbs[i] != 0)
			return false;
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTSetIsEqualTo(OXTSetRef self, OXTSetRef other_self)
{
	__OXTAssertIsSet(self);
	__OXTAssertIsSet(other_self);

	for(uindex_t i = 0; i < OXTMax(self -> limb_count, other_self -> limb_count); i++)
	{
		uindex_t t_left_limb, t_right_limb;
		t_left_limb = i < self -> limb_count ? self -> limbs[i] : 0;
		t_right_limb = i < other_self -> limb_count ? other_self -> limbs[i] : 0;

		if ((t_left_limb ^ t_right_limb) != 0)
			return false;
	}
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTSetContains(OXTSetRef self, OXTSetRef other_self)
{
	__OXTAssertIsSet(self);
	__OXTAssertIsSet(other_self);

	for(uindex_t i = 0; i < OXTMax(self -> limb_count, other_self -> limb_count); i++)
	{
		uindex_t t_left_limb, t_right_limb;
		t_left_limb = i < self -> limb_count ? self -> limbs[i] : 0;
		t_right_limb = i < other_self -> limb_count ? other_self -> limbs[i] : 0;
		if ((t_left_limb | t_right_limb) != t_left_limb)
			return false;
	}
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTSetIntersects(OXTSetRef self, OXTSetRef other_self)
{
	__OXTAssertIsSet(self);
	__OXTAssertIsSet(other_self);

	for(uindex_t i = 0; i < OXTMax(self -> limb_count, other_self -> limb_count); i++)
	{
		uindex_t t_left_limb, t_right_limb;
		t_left_limb = i < self -> limb_count ? self -> limbs[i] : 0;
		t_right_limb = i < other_self -> limb_count ? other_self -> limbs[i] : 0;
		if ((t_left_limb & t_right_limb) != 0)
			return true;
	}
	return false;
}

OXT_DLLEXPORT_DEF
bool OXTSetContainsIndex(OXTSetRef self, uindex_t p_element)
{
	__OXTAssertIsSet(self);

	if (p_element >= self -> limb_count * 32)
		return false;
	return (self -> limbs[p_element / 32] & (1u << (p_element % 32))) != 0;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTSetIncludeIndex(OXTSetRef self, uindex_t p_index)
{
	if (!OXTSetIsMutable(self))
		return false;

	if (p_index / 32 >= self -> limb_count)
		if (!OXTMemoryResizeArray(p_index / 32 + 1, self -> limbs, self -> limb_count))
			return false;

	self -> limbs[p_index / 32] |= 1u << (p_index % 32);

	return true;
}

OXT_DLLEXPORT_DEF
bool OXTSetExcludeIndex(OXTSetRef self, uindex_t p_index)
{
	if (!OXTSetIsMutable(self))
		return false;

	if (p_index / 32 >= self -> limb_count)
		return true;

	self -> limbs[p_index / 32] &= ~(1u << (p_index % 32));

	return true;
}

OXT_DLLEXPORT_DEF
bool OXTSetUnion(OXTSetRef self, OXTSetRef p_other_set)
{
	if (!OXTSetIsMutable(self))
		return false;

	if (!OXTMemoryResizeArray(OXTMax(self -> limb_count, p_other_set -> limb_count), self -> limbs, self -> limb_count))
		return false;

	for(uindex_t i = 0; i < p_other_set -> limb_count; i++)
		self -> limbs[i] |= p_other_set -> limbs[i];

	return true;
}

OXT_DLLEXPORT_DEF
bool OXTSetDifference(OXTSetRef self, OXTSetRef p_other_set)
{
	if (!OXTSetIsMutable(self))
		return false;

	for(uindex_t i = 0; i < self -> limb_count; i++)
	{
		if (i == p_other_set -> limb_count)
			break;
		self -> limbs[i] &= ~(p_other_set -> limbs[i]);
	}
	
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTSetIntersect(OXTSetRef self, OXTSetRef p_other_set)
{
	if (!OXTSetIsMutable(self))
		return false;

	if (!OXTMemoryResizeArray(OXTMin(self -> limb_count, p_other_set -> limb_count), self -> limbs, self -> limb_count))
		return false;

	for(uindex_t i = 0; i < self -> limb_count; i++)
		self -> limbs[i] &= p_other_set -> limbs[i];

	return true;
}

OXT_DLLEXPORT_DEF
bool OXTSetIterate(OXTSetRef self, uindex_t& x_iterator, uindex_t& r_element)
{
	__OXTAssertIsSet(self);

	while(x_iterator < self -> limb_count * 32)
	{
		x_iterator++;
		if (OXTSetContainsIndex(self, x_iterator - 1))
		{
			r_element = x_iterator - 1;
			return true;
		}
	}

	return false;
}

////////////////////////////////////////////////////////////////////////////////

static bool __OXTSetClone(OXTSetRef self, bool p_as_mutable, OXTSetRef& r_new_self)
{
	__OXTSet *t_new_set;
	if (!__OXTValueCreate(kOXTValueTypeCodeSet, t_new_set))
		return false;

	if (!OXTMemoryNewArray(self -> limb_count, t_new_set -> limbs, t_new_set -> limb_count))
	{
		OXTValueRelease(t_new_set);
		return false;
	}

	// (an empty set has no limbs, and nothing may not be copied)
	if (self -> limb_count != 0)
		OXTMemoryCopy(t_new_set -> limbs, self -> limbs, sizeof(uindex_t) * self -> limb_count);

	if (p_as_mutable)
		t_new_set -> flags |= kOXTSetFlagIsMutable;

	r_new_self = t_new_set;

	return true;
}

////////////////////////////////////////////////////////////////////////////////

OXTSetRef kOXTEmptySet;

bool __OXTSetInitialize(void)
{
	if (!OXTSetCreateWithIndices(nil, 0, kOXTEmptySet))
		return false;

	return true;
}

void __OXTSetFinalize(void)
{
	OXTValueRelease(kOXTEmptySet);
	// OXT-Beyond: forgotten, as kOXTEmptyArray is (__OXTArrayFinalize)
	kOXTEmptySet = nil;
}

void __OXTSetDestroy(__OXTSet *self)
{
	OXTMemoryDeleteArray(self -> limbs);
}

hash_t __OXTSetHash(__OXTSet *self)
{
	uindex_t t_used;
	t_used = self -> limb_count;
	while(t_used > 0 && self -> limbs[t_used - 1] == 0)
		t_used -= 1;
	return OXTHashBytes(self -> limbs, t_used * sizeof(uindex_t));
}

bool __OXTSetIsEqualTo(__OXTSet *self, __OXTSet *other_self)
{
	return OXTSetIsEqualTo(self, other_self);
}

bool __OXTSetCopyDescription(__OXTSet *self, OXTStringRef& r_string)
{
	bool t_success;
	t_success = true;

	OXTStringRef t_string;
	t_string = nil;
	if (t_success)
		t_success = OXTStringCreateMutable(0, t_string);
	if (t_success)
		t_success = OXTStringAppendFormat(t_string, "{");
	uindex_t t_iterator, t_element;
	bool t_first;
	t_first = true;
	t_iterator = 0;
	while(t_success && OXTSetIterate(self, t_iterator, t_element))
	{
		t_success = OXTStringAppendFormat(t_string, "%s%d", t_first ? "" : ",", t_element);
		t_first = false;
	}
	if (t_success)
		t_success = OXTStringAppendFormat(t_string, "}");
	if (t_success)
		t_success = OXTStringCopyAndRelease(t_string, r_string);
	
    if (!t_success)
        OXTValueRelease(t_string);

	return t_success;
}

bool __OXTSetImmutableCopy(__OXTSet *self, bool p_release, __OXTSet*& r_immutable_value)
{
	if (!p_release)
		return OXTSetCopy(self, r_immutable_value);
	return OXTSetCopyAndRelease(self, r_immutable_value);
}

////////////////////////////////////////////////////////////////////////////////
