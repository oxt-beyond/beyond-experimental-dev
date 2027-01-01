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

#include "object.h"
#include "card.h"
#include "oxtcontrol.h"
#include "stack.h"
#include "objptr.h"

#include "util.h"

OXTObjptr::OXTObjptr() :
  m_id(0),
  m_objptr(nullptr),
  m_parent(nullptr)
{
}

OXTObjptr::~OXTObjptr()
{
}

bool OXTObjptr::visit(OXTObjectVisitorOptions p_options, uint32_t p_part, OXTObjectVisitor *p_visitor)
{
    // Skip this node if the reference has been broken
    if (!Get().IsValid())
        return true;
    
    return Get()->visit(p_options, p_part, p_visitor);
}

void OXTObjptr::setparent(OXTObject *newparent)
{
    // Assumption: the new parent is a valid object pointer
    OXTAssert(newparent != nullptr);
    
    // Assumption: this pointer is still valid given the new parent
    // (i.e the re-parenting isn't to a completely unrelated object)
    //
    // This is a relatively expensive assertion to check so should only be
    // enabled in debug builds.
    OXTAssert(!m_objptr.IsBound() || newparent->getstack()->getcontrolofcard(newparent, m_id) == m_objptr);
    
    m_parent = newparent;
}

void OXTObjptr::find()
{
    // Note that this may return null if the control doesn't exist
    if (m_parent . IsValid())
        m_objptr = m_parent->getstack()->getcontrolofcard(m_parent, m_id);
}

void OXTObjptr::setref(OXTControl *optr)
{
    // Assumption: the new control is a valid control pointer
    OXTAssert(optr != nullptr);
    
    // Store a handle to the control so we don't have a dangling pointer should
    // the referent be deleted (shared background groups can cause this to
    // happen as the group isn't "really" a child of each card it is on)
    m_objptr = optr;
    
    // Store the ID too as it is what is stored when serialising this pointer
    m_id = m_objptr->getid();
}

void OXTObjptr::clearref()
{
    // Note that this doesn't reset the ID
    m_objptr = nullptr;
}

uint4 OXTObjptr::getid()
{
	return m_id;
}

void OXTObjptr::setid(uint4 newid)
{
    // Update the stored ID. The object pointer will only be bound when needed.
    m_objptr = nullptr;
    m_id = newid;
}

// Whether one of a card's is to the control with this id
Boolean OXTCard::getchildid(uint4 inid)
{
	if (objptrs != NULL)
	{
		OXTObjptr *optr = objptrs;
		do
		{
			if (optr->getid() == inid)
				return True;
			optr = (OXTObjptr *)optr->next();
		}
		while (optr != objptrs);
	}
	return False;
}
