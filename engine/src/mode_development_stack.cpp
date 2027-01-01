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

#include "card.h"
#include "exec.h"
#include "globals.h"
#include "lockmessages.h"
#include "stack.h"
#include "stack-window.h"
#include "uidc.h"

////////////////////////////////////////////////////////////////////////////////

// What is different about the stacks of the development engine

OXTPropertyInfo OXTStack::kModeProperties[] =
{
    DEFINE_RW_OBJ_PROPERTY(P_IDE_OVERRIDE, Bool, OXTStack, IdeOverride)
    DEFINE_RO_OBJ_PROPERTY(P_REFERRING_STACK, String, OXTStack, ReferringStack)
    DEFINE_RO_OBJ_LIST_PROPERTY(P_UNPLACED_GROUP_IDS, LinesOfLooseUInt, OXTStack, UnplacedGroupIds)
};

OXTObjectPropertyTable OXTStack::kModePropertyTable =
{
    &OXTObject::kModePropertyTable,
	sizeof(kModeProperties) / sizeof(kModeProperties[0]),
	&kModeProperties[0],
    nil,
};

////////////////////////////////////////////////////////////////////////////////

void OXTStack::mode_load(void)
{
	// We introduce the notion of an 'IDE' stack - such a stack is set by giving it
	// a custom property 'ideOverride' with value true.
	if (props != NULL)
	{
        OXTMessagesLocked t_locked;
        OXTExecValue t_value;
        OXTExecContext ctxt(nil, nil, nil);
        getcustomprop(ctxt, kOXTEmptyName, OXTNAME("ideOverride"), nil, t_value);

		bool t_treat_as_ide;
        OXTExecTypeConvertAndReleaseAlways(ctxt, t_value . type, &t_value, kOXTExecValueTypeBool, &t_treat_as_ide);
        if (!ctxt . HasError() && t_treat_as_ide)
			m_is_ide_stack = true;
	}
}

////////////////////////////////////////////////////////////////////////////////

void OXTStack::GetReferringStack(OXTExecContext& ctxt, OXTStringRef& r_id)
{
    r_id = OXTValueRetain(kOXTEmptyString);
}

void OXTStack::GetUnplacedGroupIds(OXTExecContext& ctxt, uindex_t& r_count, uinteger_t*& r_ids)
{
    if (controls == nil)
    {
        r_count = 0;
        return;
    }

    OXTControl *t_control;
    t_control = controls;
    
    OXTAutoArray<uinteger_t> t_ids;
    
    do
    {
        if (t_control -> gettype() == CT_GROUP && t_control -> getparent() != curcard)
            t_ids . Push(t_control -> getid());
        
        t_control = t_control -> next();
    }
    while(t_control != controls);
    
    t_ids . Take(r_ids, r_count);
}

void OXTStack::GetIdeOverride(OXTExecContext& ctxt, bool& r_value)
{
    r_value = m_is_ide_stack;
}

void OXTStack::SetIdeOverride(OXTExecContext& ctxt, bool p_value)
{
    m_is_ide_stack = p_value;
}

////////////////////////////////////////////////////////////////////////////////
