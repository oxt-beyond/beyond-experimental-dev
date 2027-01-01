/*                                                                     -*-c++-*-
Copyright (C) 2003-2015 LiveCode Ltd.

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
#include "foundation-private.h"

/* ================================================================
 * Default implementations of custom value operations
 * ================================================================ */

void
__OXTCustomDefaultDestroy (OXTValueRef value)
{
}

bool
__OXTCustomDefaultCopy (OXTValueRef self,
                       bool p_release,
                       OXTValueRef & r_value)
{
	/* This implementation doesn't handle mutable custom values. */
	if (OXTValueIsMutable (self)) return false;

	r_value = OXTValueRetain (self);
	if (p_release)
		OXTValueRelease (self);
	return true;
}

bool
__OXTCustomDefaultEqual (OXTValueRef self,
                        OXTValueRef p_other)
{
	return (self == p_other);
}

hash_t
__OXTCustomDefaultHash (OXTValueRef self)
{
	return OXTHashPointer (self);
}

bool
__OXTCustomDefaultDescribe (OXTValueRef self,
                           OXTStringRef & r_desc)
{
	return OXTStringFormat(r_desc, "<custom: %p>", self);
}

bool
__OXTCustomDefaultIsMutable (OXTValueRef self)
{
	return false;
}

bool
__OXTCustomDefaultMutableCopy (OXTValueRef self,
                              bool release,
                              OXTValueRef & r_value)
{
	return false;
}

bool
__OXTCustomCopyDescription (OXTValueRef self,
                           OXTStringRef & r_desc)
{
	OXTTypeInfoRef t_typeinfo;
	t_typeinfo = __OXTCustomValueResolveTypeInfo((__OXTValue *) self);

	bool (*t_describe_func)(OXTValueRef, OXTStringRef &);
	t_describe_func = t_typeinfo -> custom . callbacks . describe;

	if (NULL == t_describe_func)
		t_describe_func = __OXTCustomDefaultDescribe;

	if (t_describe_func (self, r_desc))
		return true;

	/* A type which cannot describe its values says so without an error. They
	 * get the description that every custom value has. */
	if (OXTErrorIsPending ())
		return false;

	return __OXTCustomDefaultDescribe (self, r_desc);
}
