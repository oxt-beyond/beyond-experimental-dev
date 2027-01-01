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
#include "oxtio.h"


#include "dispatch.h"
#include "stack.h"
#include "card.h"
#include "group.h"
#include "button.h"
#include "image.h"
#include "cdata.h"
#include "stacklst.h"
#include "sellst.h"
#include "undolst.h"
#include "hndlrlst.h"
#include "handler.h"
#include "scriptpt.h"
#include "oxterror.h"
#include "scriptcontexts.h"
#include "param.h"
#include "font.h"
#include "util.h"
#include "aclip.h"
#include "vclip.h"
#include "field.h"
#include "chunk.h"
#include "objectstream.h"
#include "parentscript.h"
#include "bitmapeffect.h"
#include "objectpropsets.h"
#include "exec.h"

#include "globals.h"
#include "scriptresult.h"
#include "currentstacks.h"
#include "lockmessages.h"
#include "inputstate.h"
#include "messagepath.h"
#include "oxttheme.h"
#include "redraw.h"

#include "license.h"
#include "context.h"
#include "mode.h"

#include "platform.h"

////////////////////////////////////////////////////////////////////////////////

Exec_stat OXTObject::sendgetprop(OXTExecContext& ctxt, OXTNameRef p_set_name, OXTNameRef p_prop_name, OXTValueRef& r_value)
{
	// If the set name is nil, then we send a 'getProp <propname>' otherwise we
	// send a 'getProp <setname> <propname>'.
	//
	OXTNameRef t_getprop_name;
	OXTNameRef t_param_name;
	if (OXTNameIsEmpty(p_set_name))
		t_getprop_name = p_prop_name, t_param_name = kOXTEmptyName;
	else
		t_getprop_name = p_set_name, t_param_name = p_prop_name;
    
	Exec_stat t_stat = ES_NOT_HANDLED;
	// OXT-Beyond: (a server page's own text has no handler: a custom property of any object
	// ended the engine there, when it was read and when it was set)
	if (!OXTMessagesAreLocked() && (ctxt . GetObject() != this || ctxt . GetHandler() == nil || !ctxt . GetHandler() -> hasname(t_getprop_name)))
	{
		OXTParameter p1;
		p1.setvalueref_argument(t_param_name);
        
        OXTDefaultStackBefore t_default_before;
        OXTDefaultStackSet(getstack());
        OXTObjectHandle t_self(this);
        OXTMessageTarget t_target(this);
		OXTScriptContextsEntry t_entry(ctxt);
		t_stat = OXTMessagePathHandleInFront(HT_GETPROP, t_getprop_name, &p1);
		if (t_stat == ES_NOT_HANDLED || t_stat == ES_PASS)
        {
            /* If the target object was deleted in the frontscript, prevent
             * normal message dispatch as if the frontscript did not pass the
             * message. */
            if (t_self.IsValid())
            {
                // MAY-DELETE: Handle the message - this might be unbound after this call
                // if it is deleted.
                t_stat = handle(HT_GETPROP, t_getprop_name, &p1, this);
            }
            else
            {
                t_stat = ES_NORMAL;
            }
        }
        
        t_default_before.giveback();
        t_target.giveback();

        // OXT-Beyond: a handler can delete the object and pass the message on:
        //   then there is no property of it to go on with
        if (!t_self.IsValid() && (t_stat == ES_PASS || t_stat == ES_NOT_HANDLED))
            t_stat = ES_NOT_FOUND;
	}
    
    if (t_stat == ES_NORMAL)
        t_stat = OXTScriptResultCopy(r_value) ? ES_NORMAL : ES_ERROR;
    
	return t_stat;
}

bool OXTObject::getcustomprop(OXTExecContext& ctxt, OXTNameRef p_set_name, OXTNameRef p_prop_name, OXTProperListRef p_path, OXTExecValue& r_value)
{
    if (p_path != nil)
        return false;
    
	assert(p_set_name != nil);
	assert(p_prop_name != nil);
    
	Exec_stat t_stat;
	t_stat = sendgetprop(ctxt, p_set_name, p_prop_name, r_value . valueref_value);
	if (t_stat == ES_NOT_FOUND)
	{
		r_value . stringref_value = OXTValueRetain(kOXTEmptyString);
		r_value . type = kOXTExecValueTypeStringRef;
		return true;
	}
	if (t_stat == ES_NOT_HANDLED || t_stat == ES_PASS)
	{
        OXTValueRef t_value;
		OXTObjectPropertySet *p;
		if (!findpropset(p_set_name, false, p) ||
			!p -> fetchelement(ctxt, p_prop_name, t_value))
        {
            r_value . stringref_value = OXTValueRetain(kOXTEmptyString);
            r_value . type = kOXTExecValueTypeStringRef;
            return true;
        }
        r_value . valueref_value = OXTValueRetain(t_value);
		t_stat = ES_NORMAL;
	}
    
	if (t_stat == ES_NORMAL)
    {
        r_value . type = kOXTExecValueTypeValueRef;
        return true;
    }
    
    return false;
}

////////////////////////////////////////////////////////////////////////////////

Exec_stat OXTObject::sendsetprop(OXTExecContext& ctxt, OXTNameRef p_set_name, OXTNameRef p_prop_name, OXTValueRef p_value)
{
	// If the set name is nil, then we send a 'setProp <propname> <value>'
	// otherwise we send a 'setProp <setname>[<propname>] <value>'.
	OXTNameRef t_setprop_name;
	OXTNameRef t_param_name;
	if (OXTNameIsEmpty(p_set_name))
		t_setprop_name = p_prop_name, t_param_name = kOXTEmptyName;
	else
		t_setprop_name = p_set_name, t_param_name = p_prop_name;
    
	// Note that in either case (non-array or array setProp), the param list is
	// the same:
	//   setProp pPropName, pValue
	// The parameter list is auto-adjusted if it is of array type in OXTHandler::exec.
    
	Exec_stat t_stat = ES_NOT_HANDLED;
	if (!OXTMessagesAreLocked() && (ctxt . GetObject() != this || ctxt . GetHandler() == nil || !ctxt . GetHandler()->hasname(t_setprop_name)))
	{
		OXTParameter p1, p2;
		p1.setnext(&p2);
        
		p1.setvalueref_argument(t_param_name);
		p2.setvalueref_argument(p_value);
		
		OXTDefaultStackBefore t_default_before;
		OXTDefaultStackSet(getstack());
        OXTObjectHandle t_self(this);
        OXTMessageTarget t_target(this);
		OXTScriptContextsEntry t_entry(ctxt);

		t_stat = OXTMessagePathHandleInFront(HT_SETPROP, t_setprop_name, &p1);
		if (t_stat == ES_NOT_HANDLED || t_stat == ES_PASS)
        {
            /* If the target object was deleted in the frontscript, prevent
             * normal message dispatch as if the frontscript did not pass the
             * message. */
            if (t_self.IsValid())
            {
                // MAY-DELETE: Handle the message - this might be unbound after this call
                // if it is deleted.
                t_stat = handle(HT_SETPROP, t_setprop_name, &p1, this);
            }
            else
            {
                t_stat = ES_NORMAL;
            }
        }
        
        t_default_before.giveback();
        t_target.giveback();

        // OXT-Beyond: a handler can delete the object and pass the message on:
        //   then there is no property of it to go on with
        if (!t_self.IsValid() && (t_stat == ES_PASS || t_stat == ES_NOT_HANDLED))
            t_stat = ES_NOT_FOUND;
	}
    
	return t_stat;
}

bool OXTObject::setcustomprop(OXTExecContext& ctxt, OXTNameRef p_set_name, OXTNameRef p_prop_name, OXTProperListRef p_path, OXTExecValue p_value)
{
    if (p_path != nil)
        return false;
    
    OXTAutoValueRef t_value;
    OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value , kOXTExecValueTypeValueRef, &(&t_value));
    
	Exec_stat t_stat;
	t_stat = sendsetprop(ctxt, p_set_name, p_prop_name, *t_value);
    
	if (t_stat == ES_PASS || t_stat == ES_NOT_HANDLED)
	{
		OXTObjectPropertySet *p;
		/* UNCHECKED */ ensurepropset(p_set_name, false, p);
		if (!p -> storeelement(ctxt, p_prop_name, *t_value))
			return false;
		return true;
	}
	return t_stat == ES_NORMAL || t_stat == ES_NOT_FOUND;
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: a property was found by walking its object's table from the
// start, then its parent's (a field's: the field's, the control's, the
// object's, over 500 entries in all), on every get and set, and "the width
// of field 1" spent most of its time there. Each table now has an index,
// made the first time it is asked: for each property, its first entry, and
// for each entry, the next one of the same property, in the table's order.
// Walking those entries with the same test finds the same entry the walk
// from the start would have found first, so every property resolves as it
// did. The tables never change while the engine runs, and the engine looks
// properties up on its one script thread.
struct OXTObjectPropertyIndex
{
	// One more than the largest property in the table
	uindex_t limit;
	// For each property below limit, one more than the index of its first
	// entry; 0 if the table has none
	uindex_t *first;
	// For each entry, one more than the index of the next entry of the same
	// property; 0 if it is the last
	uindex_t *next;
};

static OXTObjectPropertyIndex *OXTObjectPropertyIndexMake(const OXTPropertyInfo *p_entries, uindex_t p_size)
{
	uindex_t t_limit = 0;
	for (uindex_t i = 0; i < p_size; i++)
		if (uindex_t(p_entries[i] . property) + 1 > t_limit)
			t_limit = uindex_t(p_entries[i] . property) + 1;
	
	OXTObjectPropertyIndex *t_index = nil;
	if (!OXTMemoryNew(t_index))
		return nil;
	
	if (!OXTMemoryNewArray(t_limit, t_index -> first) ||
		!OXTMemoryNewArray(p_size, t_index -> next))
	{
		OXTMemoryDeleteArray(t_index -> first);
		OXTMemoryDeleteArray(t_index -> next);
		OXTMemoryDelete(t_index);
		return nil;
	}
	t_index -> limit = t_limit;
	
	// From the last entry back, so that each property's chain runs in the
	// table's order
	for (uindex_t i = p_size; i > 0; i--)
	{
		uindex_t t_property = uindex_t(p_entries[i - 1] . property);
		t_index -> next[i - 1] = t_index -> first[t_property];
		t_index -> first[t_property] = i;
	}
	
	return t_index;
}

static inline bool OXTObjectPropertyMatches(const OXTPropertyInfo& p_entry, Properties p_which, bool p_effective, bool p_array_prop, OXTPropertyInfoChunkType p_chunk_type)
{
	return p_entry . property == p_which && (!p_entry . has_effective || p_entry . effective == p_effective) &&
		(p_array_prop == p_entry . is_array_prop) &&
		(p_chunk_type == p_entry . chunk_type);
}

OXTPropertyInfo *OXTObjectLookupProperty(const OXTObjectPropertyTable *p_table, Properties p_which, bool p_effective, bool p_array_prop, OXTPropertyInfoChunkType p_chunk_type)
{
	for (; p_table != nil; p_table = p_table -> parent)
	{
		if (p_table -> index == nil)
			const_cast<OXTObjectPropertyTable *>(p_table) -> index = OXTObjectPropertyIndexMake(p_table -> table, p_table -> size);
		
		const OXTObjectPropertyIndex *t_index = p_table -> index;
		if (t_index == nil)
		{
			// No memory for the index: the walk from the start
			for (uindex_t i = 0; i < p_table -> size; i++)
				if (OXTObjectPropertyMatches(p_table -> table[i], p_which, p_effective, p_array_prop, p_chunk_type))
					return &p_table -> table[i];
			continue;
		}
		
		if (uindex_t(p_which) >= t_index -> limit)
			continue;
		
		for (uindex_t i = t_index -> first[p_which]; i != 0; i = t_index -> next[i - 1])
			if (OXTObjectPropertyMatches(p_table -> table[i - 1], p_which, p_effective, p_array_prop, p_chunk_type))
				return &p_table -> table[i - 1];
	}
	
	return nil;
}

// A stack can have properties in one product of the engine that it does not have in another (the
// mode_*.cpp files). No other object has any
OXTObjectPropertyTable OXTObject::kModePropertyTable =
{
	nil,
	0,
	nil,
	nil,
};

static OXTPropertyInfo *lookup_object_property(const OXTObjectPropertyTable *p_table, Properties p_which, bool p_effective, bool p_array_prop, OXTPropertyInfoChunkType p_chunk_type)
{
	return OXTObjectLookupProperty(p_table, p_which, p_effective, p_array_prop, p_chunk_type);
}

bool OXTObject::getprop(OXTExecContext& ctxt, uint32_t p_part_id, Properties p_which, OXTNameRef p_index, Boolean p_effective, OXTExecValue& r_value)
{
	bool t_is_array_prop;
	// MW-2011-11-23: [[ Array Chunk Props ]] If index is nil or empty, then its just a normal
	//   prop, else its an array prop.
	t_is_array_prop = (p_index != nil && !OXTNameIsEmpty(p_index));
	
	OXTPropertyInfo *t_info;
	t_info = lookup_object_property(getpropertytable(), p_which, p_effective == True, t_is_array_prop, kOXTPropertyInfoChunkTypeNone);
	if (t_info == nil)
		t_info = lookup_object_property(getmodepropertytable(), p_which, p_effective == True, t_is_array_prop, kOXTPropertyInfoChunkTypeNone);
	
	if (t_info == nil || t_info -> getter == nil)
	{
		OXTeerror -> add(EE_OBJECT_GETNOPROP, 0, 0);
		return false;
	}
	
	if (t_is_array_prop)
	{
		OXTObjectIndexPtr t_object;
		t_object . object = this;
		t_object . part_id = p_part_id;
		t_object . index = p_index;
		
		OXTExecFetchProperty(ctxt, t_info, &t_object, r_value);
	}
	else
	{
		OXTObjectPtr t_object;
		t_object . object = this;
		t_object . part_id = p_part_id;
		
		OXTExecFetchProperty(ctxt, t_info, &t_object, r_value);
	}
	
    return (!ctxt . HasError());
}

bool OXTObject::setprop(OXTExecContext& ctxt, uint32_t p_part_id, Properties p_which, OXTNameRef p_index, Boolean p_effective, OXTExecValue p_value)
{
	bool t_is_array_prop;
	// MW-2011-11-23: [[ Array Chunk Props ]] If index is nil or empty, then its just a normal
	//   prop, else its an array prop.
	t_is_array_prop = (p_index != nil && !OXTNameIsEmpty(p_index));
	
	OXTPropertyInfo *t_info;
	t_info = lookup_object_property(getpropertytable(), p_which, p_effective == True, t_is_array_prop, kOXTPropertyInfoChunkTypeNone);
	if (t_info == nil)
		t_info = lookup_object_property(getmodepropertytable(), p_which, p_effective == True, t_is_array_prop, kOXTPropertyInfoChunkTypeNone);
	
	if (t_info == nil || t_info -> setter == nil)
	{
		OXTeerror -> add(EE_OBJECT_SETNOPROP, 0, 0);
		return false;
	}
	
	if (t_is_array_prop)
	{
		
		OXTObjectIndexPtr t_object;
		t_object . object = this;
		t_object . part_id = p_part_id;
		t_object . index = p_index;
		
		OXTExecStoreProperty(ctxt, t_info, &t_object, p_value);
	}
	else
	{
		OXTObjectPtr t_object;
		t_object . object = this;
		t_object . part_id = p_part_id;
		
		OXTExecStoreProperty(ctxt, t_info, &t_object, p_value);
	}
	
    return (!ctxt . HasError());
}

////////////////////////////////////////////////////////////////////////////////

void OXTObject::getboolprop(OXTExecContext& ctxt, uint32_t p_part_id, Properties p_which, Boolean p_effective, bool& r_value)
{
    OXTExecValue t_value;
	if (getprop(ctxt, p_part_id, p_which, nil, p_effective, t_value))
        OXTExecTypeConvertAndReleaseAlways(ctxt, t_value . type, &t_value , kOXTExecValueTypeBool, &r_value);
}

void OXTObject::setboolprop(OXTExecContext& ctxt, uint32_t p_part_id, Properties p_which, Boolean p_effective, bool p_value)
{
    OXTExecValue t_value;
    t_value . bool_value = p_value;
    t_value . type = kOXTExecValueTypeBool;
	if (setprop(ctxt, p_part_id, p_which, nil, p_effective, t_value))
		return;
	
	ctxt . Throw();
}

//////////

void OXTObject::getintprop(OXTExecContext& ctxt, uint32_t p_part_id, Properties p_which, Boolean p_effective, integer_t& r_value)
{
    OXTExecValue t_value;
	if (getprop(ctxt, p_part_id, p_which, nil, p_effective, t_value))
        OXTExecTypeConvertAndReleaseAlways(ctxt, t_value . type, &t_value , kOXTExecValueTypeInt, &r_value);
}

//////////

void OXTObject::getuintprop(OXTExecContext& ctxt, uint32_t p_part_id, Properties p_which, Boolean p_effective, uinteger_t& r_value)
{
    OXTExecValue t_value;
	if (getprop(ctxt, p_part_id, p_which, nil, p_effective, t_value))
        OXTExecTypeConvertAndReleaseAlways(ctxt, t_value . type, &t_value , kOXTExecValueTypeUInt, &r_value);
}

//////////

/////////

void OXTObject::getstringprop(OXTExecContext& ctxt, uint32_t p_part_id, Properties p_which, Boolean p_effective, OXTStringRef& r_value)
{
    OXTExecValue t_value;
	if (getprop(ctxt, p_part_id, p_which, nil, p_effective, t_value))
        OXTExecTypeConvertAndReleaseAlways(ctxt, t_value . type, &t_value , kOXTExecValueTypeStringRef, &r_value);
	else
		// (it can be a property that the object does not have: getprop says so
		// in the error, but not to the context)
		ctxt . Throw();
}

void OXTObject::setstringprop(OXTExecContext& ctxt, uint32_t p_part_id, Properties p_which, Boolean p_effective, OXTStringRef p_value)
{
    OXTExecValue t_value;
    t_value . stringref_value = OXTValueRetain(p_value);
    t_value . type = kOXTExecValueTypeStringRef;
	if (setprop(ctxt, p_part_id, p_which, nil, p_effective, t_value))
		return;
	
	ctxt . Throw();
}

/////////

/////////

void OXTObject::getvariantprop(OXTExecContext& ctxt, uint32_t p_part_id, Properties p_which, Boolean p_effective, OXTValueRef& r_value)
{
    OXTExecValue t_value;
	if (getprop(ctxt, p_part_id, p_which, nil, p_effective, t_value))
        OXTExecTypeConvertAndReleaseAlways(ctxt, t_value . type, &t_value , kOXTExecValueTypeValueRef, &r_value);
}

void OXTObject::setvariantprop(OXTExecContext& ctxt, uint32_t p_part_id, Properties p_which, Boolean p_effective, OXTValueRef p_value)
{
    OXTExecValue t_value;
    t_value . valueref_value = OXTValueRetain(p_value);
    t_value . type = kOXTExecValueTypeValueRef;
    if (setprop(ctxt, p_part_id, p_which, nil, p_effective, t_value))
        return;
    
    ctxt . Throw();
}

/////////

void OXTObject::setdataprop(OXTExecContext& ctxt, uint32_t p_part_id, Properties p_which, Boolean p_effective, OXTDataRef p_value)
{
    OXTExecValue t_value;
    t_value . dataref_value = OXTValueRetain(p_value);
    t_value . type = kOXTExecValueTypeDataRef;
	if (setprop(ctxt, p_part_id, p_which, nil, p_effective, t_value))
		return;
	
    ctxt . Throw();
}

//////////

void OXTObject::setpointprop(OXTExecContext& ctxt, uint32_t p_part_id, Properties p_which, Boolean p_effective, const OXTPoint &p_point)
{
    OXTExecValue t_value;
    OXTPoint t_point;
    t_point . x = p_point . x;
    t_point . y = p_point . y;
    t_value . point_value = t_point;
    t_value . type = kOXTExecValueTypePoint;
	if (setprop(ctxt, p_part_id, p_which, nil, p_effective, t_value))
		return;
	
    ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////


#include "props.cpp"
