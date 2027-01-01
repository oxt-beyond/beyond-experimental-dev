/* Copyright (C) 2003-2017 LiveCode Ltd.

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
   Seth Morrow (2026), Stam Kapetanakis (2026) and
   Emily-Elizabeth Howard (2026); its Git history and CHANGELOG.md say what
   changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "object.h"

#include "variable.h"

#include "objectpropsets.h"


////////////////////////////////////////////////////////////////////////////////

extern bool OXTStringsSplit(OXTStringRef p_string, codepoint_t p_delimiter, OXTStringRef*& r_array, uindex_t& r_count);

////////////////////////////////////////////////////////////////////////////////

bool OXTObjectPropertySet::clone(OXTObjectPropertySet*& r_set) const
{
    OXTAutoPointer<OXTObjectPropertySet> t_new_set;
    if (!createwithname(*m_name, &t_new_set))
        return false;
    if (!t_new_set->store(fetch_nocopy()))
        return false;
    r_set = t_new_set.Release();
    return true;
}

bool OXTObjectPropertySet::createwithname_nocopy(OXTNameRef p_name, OXTObjectPropertySet*& r_set)
{
	OXTObjectPropertySet *t_new_set;
	t_new_set = new (nothrow) OXTObjectPropertySet;
	if (t_new_set == nil)
		return false;

	t_new_set->m_name.Give(p_name);

	r_set = t_new_set;

	return true;
}

bool OXTObjectPropertySet::createwithname(OXTNameRef p_name, OXTObjectPropertySet*& r_set)
{
	OXTNameRef t_new_name = OXTValueRetain(p_name);

	OXTObjectPropertySet *t_new_set;
	if (!createwithname_nocopy(t_new_name, t_new_set))
	{
		OXTValueRelease(t_new_name);
		return false;
	}

	r_set = t_new_set;

	return true;
}

//////////

OXTArrayRef OXTObjectPropertySet::fetch_nocopy() const
{
    return m_props.IsSet() ? *m_props : kOXTEmptyArray;
}

OXTAutoArrayRef OXTObjectPropertySet::fetch_ensure()
{
    if (!m_props.IsSet())
        OXTMust(OXTArrayCreateMutable(&m_props));
    return m_props;
}

bool OXTObjectPropertySet::list(OXTStringRef& r_keys) const
{
    return OXTArrayListKeys(fetch_nocopy(), '\n', r_keys);
}

bool OXTObjectPropertySet::clear(void)
{
    m_props.Reset();
    return true;
}

bool OXTObjectPropertySet::fetch(OXTArrayRef& r_array) const
{
    return OXTArrayCopy(fetch_nocopy(), r_array);
}

bool OXTObjectPropertySet::store(OXTArrayRef p_array)
{
    OXTAutoArrayRef t_mutable;
    if (!OXTArrayMutableCopy(p_array, &t_mutable))
        return false;
    m_props.Give(t_mutable.Take());
    return true;
}

bool OXTObjectPropertySet::fetchelement(OXTExecContext& ctxt, OXTNameRef p_name, OXTValueRef& r_value) const
{
    return OXTArrayFetchValue(fetch_nocopy(), ctxt . GetCaseSensitive(),
                             p_name, r_value);
}

bool OXTObjectPropertySet::storeelement(OXTExecContext& ctxt, OXTNameRef p_name, OXTValueRef p_value)
{
    OXTAutoArrayRef t_props = fetch_ensure();
    if (!t_props.IsSet())
        return false;
    return OXTArrayStoreValue(*t_props, ctxt . GetCaseSensitive(), p_name, p_value);
}

bool OXTObjectPropertySet::restrict(OXTStringRef p_string)
{
    bool t_success;
    t_success = true;
    OXTAutoStringRefArray t_split;
    if (!OXTStringsSplit(p_string, '\n', t_split . PtrRef(), t_split . CountRef()))
        return false;

    OXTAutoArrayRef t_old_props(fetch_nocopy());
    OXTAutoArrayRef t_new_props;
    OXTMust(OXTArrayCreateMutable(&t_new_props));
    uinteger_t t_size;
    t_size = t_split . Count();
    for (uindex_t i = 0; i < t_size && t_success; i++)
    {
        OXTNewAutoNameRef t_key_name;
        t_success = OXTMemoryHasRoom() && OXTNameCreate(t_split[i], &t_key_name);
        OXTValueRef t_value;
        if (!t_success || !OXTArrayFetchValue(*t_old_props, false, *t_key_name, t_value))
            t_value = kOXTEmptyString;
        if (t_success)
            t_success = OXTArrayStoreValue(*t_new_props, false, *t_key_name, t_value);
    }
    if (t_success)
        m_props.Give(t_new_props.Take());
    return t_success;
}

//////////

OXTNameRef OXTObject::getdefaultpropsetname(void)
{
	return props != nil ? props -> getname() : kOXTEmptyName;
}

bool OXTObject::findpropset(OXTNameRef p_name, bool p_empty_is_default, OXTObjectPropertySet*& r_set)
{
	OXTObjectPropertySet *t_set;
	t_set = props;
	if (!p_empty_is_default || !OXTNameIsEmpty(p_name))
		while(t_set != nil && !t_set -> hasname(p_name))
			t_set = t_set -> getnext();

	if (t_set != nil)
	{
		r_set = t_set;
		return true;
	}

	return false;
}

// OXT-Beyond: whether the object's current custom property set holds a
// property of this name (the name compared as custom property names are,
// ignoring case). A widget asks, to keep reading the effect properties it
// stored as custom properties before it drew them (OXTWidget), and so does
// "the markdownText of <field>", to keep a custom property of that name
// (OXTChunk::getsetmarkdowntext)
bool OXTObject::hascustomprop(OXTNameRef p_name)
{
	OXTObjectPropertySet *t_set;
	if (!findpropset(kOXTEmptyName, true, t_set))
		return false;

	OXTAutoArrayRef t_props;
	if (!t_set -> fetch(&t_props))
		return false;

	OXTValueRef t_value;
	return OXTArrayFetchValue(*t_props, false, p_name, t_value);
}

bool OXTObject::ensurepropset(OXTNameRef p_name, bool p_empty_is_default, OXTObjectPropertySet*& r_set)
{
	if (props == nil)
		if (!OXTObjectPropertySet::createwithname(kOXTEmptyName, props))
			return false;

	OXTObjectPropertySet *t_set;
	t_set = props;
	if (!p_empty_is_default || !OXTNameIsEmpty(p_name))
		while(t_set != nil && !t_set -> hasname(p_name))
			t_set = t_set -> getnext();

	if (t_set == nil)
	{
		if (!OXTObjectPropertySet::createwithname(p_name, t_set))
			return false;

		t_set -> setnext(props -> getnext());
		props -> setnext(t_set);
	}

	r_set = t_set;

	return true;
}

bool OXTObject::clonepropsets(OXTObjectPropertySet*& r_new_props) const
{
	OXTObjectPropertySet *t_new_props, *t_set, *t_new_props_tail;
	t_set = props;
	t_new_props = nil;
	t_new_props_tail = nil;
	while(t_set != nil)
	{
		OXTObjectPropertySet *t_new_set = nullptr;

		if (!OXTMemoryHasRoom() || !t_set -> clone(t_new_set))
		{
			// (Those before it are in the object)
			r_new_props = t_new_props;
			return false;
		}
		if (t_new_props_tail != nil)
			t_new_props_tail -> setnext(t_new_set);
		else
			t_new_props = t_new_set;

		t_new_props_tail = t_new_set;

		t_set = t_set -> getnext();
	}

	r_new_props = t_new_props;

	return true;
}

size_t OXTObject::getsizeofcopy(size_t& x_largest)
{
	// (An object is a block of 300 to 700 bytes. With it go a few small ones: its colors, its place
	// on a card and among the ids of its stack, its scrollbars)
	size_t t_size = 2048;
	for (OXTObjectPropertySet *t_set = props; t_set != nil; t_set = t_set -> getnext())
		t_size += 128;
	return t_size;
}

void OXTObject::deletepropsets(OXTObjectPropertySet*& x_props)
{
	while(x_props != NULL)
	{
		OXTObjectPropertySet *t_next;
		t_next = x_props -> getnext();
		delete x_props;
		x_props = t_next;
	}
}
