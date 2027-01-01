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
   Seth Morrow (2026) and Emily-Elizabeth Howard (2026); its Git history and
   CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "card.h"
#include "group.h"
#include "objptr.h"
#include "stack.h"
#include "util.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

// The controls that are on a card: a list of places, each with one control. The place of one that
// has been deleted goes when the list is next walked through

OXTObjptr *OXTCard::getobjptrforcontrol(OXTControl *p_control)
{
	if (objptrs == nil)
		return nil;

	OXTObjptr *t_ptr;
	t_ptr = objptrs;
	do
	{
		if (t_ptr -> getref() == p_control)
			return t_ptr;
		t_ptr = t_ptr -> next();
	}
	while(t_ptr != objptrs);
	
	return nil;
}

Boolean OXTCard::checkid(uint4 controlid)
{
	if (objptrs != NULL)
	{
		OXTObjptr *optr = objptrs;
		do
		{
			if (optr->getid() == controlid)
				return True;
			optr = optr->next();
		}
		while (optr != objptrs);
	}
	return False;
}

OXTObjptr *OXTCard::getrefs()
{
	if (objptrs != NULL)
	{
		OXTObjptr *optr = objptrs;
		do
		{
			optr->setref(optr->getref());
			optr = optr->next();
		}
		while (optr != objptrs);
	}
	return objptrs;
}

void OXTCard::resetid(uint4 oldid, uint4 newid)
{
	if (objptrs != NULL)
	{
		OXTObjptr *tptr = objptrs;
		do
		{
			if (tptr->getid() == oldid)
			{
				tptr->setid(newid);
				return;
			}
			tptr = tptr->next();
		}
		while (tptr != objptrs);
	}
}

void OXTCard::clean()
{
	if (objptrs == NULL)
		return;
	clear();
	OXTObjptr *tptr = objptrs;
	Boolean check;
	do
	{
		check = False;
		OXTObjectHandle control = tptr->Get();
		OXTObjptr *ntptr = tptr->next();
        
        // If the control has been deleted, remove it from the object list
		if (!control.IsValid())
		{
			deleteplace(tptr);
			if (objptrs == NULL)
				break;
			check = True;
		}
		tptr = ntptr;
	}
	while (check || tptr != objptrs);
}

void OXTCard::ensureids()
{
	if (objptrs == NULL)
		return;
	OXTObjptr *t_objptr = objptrs;
	do
	{
		OXTControl *t_control = t_objptr->getref();
		if (t_control != NULL)
			t_control->ensureids();
		t_objptr = t_objptr->next();
	}
	while (t_objptr != objptrs);
}

void OXTCard::clear()
{
	if (objptrs == NULL)
		return;
	OXTObjptr *tptr = objptrs;
	do
	{
		tptr->clearref();
		tptr = tptr->next();
	}
	while (tptr != objptrs);
}

void OXTCard::deleteplace(OXTObjptr *p_place)
{
	clearfocus(p_place, nil);
	p_place -> remove(objptrs);
	delete p_place;
	m_places_deleted++;
}

void OXTCard::clearfocus(OXTObjptr *oldoptr, OXTObjptr *newoptr)
{
	if (kfocused == oldoptr)
		kfocused = newoptr;
	if (oldkfocused == oldoptr)
		oldkfocused = newoptr;
	if (mfocused == oldoptr)
	{
		mfocused = newoptr;
		if (mgrabbed && newoptr == NULL)
			mgrabbed = False;
	}
}

////////////////////////////////////////////////////////////////////////////////

// How many of a kind there are, and finding one: by its layer, its number, its id or its name

Boolean OXTCard::count(Chunk_term otype, Chunk_term ptype,
                      OXTObject *stop, uint2 &num, Boolean dohc)
{
	if (otype != CT_LAYER && otype != CT_MENU && ptype == CT_UNDEFINED
	        && dohc && getstack()->hcaddress())
		ptype = otype == CT_FIELD ? CT_BACKGROUND : CT_CARD;
	num = 0;
	if (!opened)
		clean();
	if (objptrs != NULL)
	{
		OXTObjptr *optr = objptrs;
		do
		{
			Chunk_term ttype = optr->getref()->gettype();

			// MW-2011-08-08: [[ Groups ]] Use 'isbackground()' rather than !F_GROUP_ONLY.
			if (ptype == CT_UNDEFINED
			    || (otype == CT_GROUP && ttype == CT_GROUP)
			    || (ptype != CT_BACKGROUND && ttype != CT_GROUP)
			    || ((ttype == CT_GROUP && ptype == CT_BACKGROUND) == static_cast<OXTGroup *>(optr->getref())->isbackground()))
				if (optr->getref()->count(otype, stop, num))
				{
					if (!opened)
						clear();
					return True;
				}
			optr = optr->next();
		}
		while (optr != objptrs);
		if (!opened)
			clear();
	}
	return False;
}

OXTObject *OXTCard::getobjbylayer(uint32_t p_layer)
{
	// Layers below 1 and above 65535 don't exist.
	if (p_layer < 1 || p_layer > 65535)
		return nil;

	// If the card has no controls, then there is nothing to do.
	if (objptrs == nil)
		return nil;

	// Loop through to find the layer.
	OXTObjptr *t_ptr;
	OXTControl *t_found_obj;
	uint2 t_layer;
	t_layer = p_layer - 1;
	t_ptr = objptrs;
	do
	{
		t_found_obj = t_ptr -> getref() -> findnum(CT_LAYER, t_layer);
		if (t_found_obj != nil)
			break;
		t_ptr = t_ptr -> next();
	}
	while(t_ptr != objptrs);

	// Return the found object, if any.
	return t_found_obj;
}

OXTControl *OXTCard::getnumberedchild(integer_t p_number, Chunk_term p_obj_type, Chunk_term p_parent_type)
{
	if (p_obj_type <= CT_CARD)
		return NULL;
	
	// (This may let the first place go, so it is before a look at it)
	if (!opened)
		clean();
	
	OXTObjptr *t_optr = objptrs;
	if (t_optr == NULL)
		return NULL;
	
	if (p_obj_type != CT_LAYER && p_obj_type != CT_MENU && p_parent_type == CT_UNDEFINED
	        && getstack()->hcaddress())
		p_parent_type = p_obj_type == CT_FIELD ? CT_BACKGROUND : CT_CARD;

	if (p_number < 1)
		return NULL;

	uint16_t t_num = p_number - 1;
	do
	{
		OXTControl *t_foundobj = NULL;
		Chunk_term t_type = t_optr->getref()->gettype();
		
		// MW-2011-08-08: [[ Groups ]] Use 'isbackground()' rather than !F_GROUP_ONLY.
		if (p_parent_type == CT_UNDEFINED
		    || (p_obj_type == CT_GROUP && t_type == CT_GROUP)
		    || (p_parent_type != CT_BACKGROUND && t_type != CT_GROUP)
		    || ((t_type == CT_GROUP && p_parent_type == CT_BACKGROUND) == static_cast<OXTGroup *>(t_optr->getref())->isbackground()))
		{
			if (!t_optr->getref()->getopened())
				t_optr->getref()->setparent(this);
			t_foundobj = t_optr->getref()->findnum(p_obj_type, t_num);
		}
		if (t_foundobj != NULL)
		{
			if (t_foundobj->getparent()->gettype() == CT_STACK)
				t_foundobj->setparent(this);
			return t_foundobj;
		}
		t_optr = t_optr->next();
	}
	while (t_optr != objptrs);
	return NULL;
}

OXTControl *OXTCard::getchild(Chunk_term etype, OXTStringRef p_expression,
                            Chunk_term otype, Chunk_term ptype)
{
	if (otype <= CT_CARD)
		return NULL;
	
	// MM-2012-12-02: [[ Bug ]] Make sure we clean the object list before checking if null.
	if (!opened)
		clean();
	
	OXTObjptr *optr = objptrs;
	if (optr == NULL)
		return NULL;
	
	if (otype != CT_LAYER && otype != CT_MENU && ptype == CT_UNDEFINED
	        && (getstack()->hcaddress()
	            || (getstack()->hcaddress() && etype == CT_ID)))
		ptype = otype == CT_FIELD ? CT_BACKGROUND : CT_CARD;

	uint2 num = 0;

	switch (etype)
	{
	case CT_FIRST:
	case CT_SECOND:
	case CT_THIRD:
	case CT_FOURTH:
	case CT_FIFTH:
	case CT_SIXTH:
	case CT_SEVENTH:
	case CT_EIGHTH:
	case CT_NINTH:
	case CT_TENTH:
		num = etype - CT_FIRST;
		break;
	case CT_LAST:
	case CT_MIDDLE:
	case CT_ANY:
		count(otype, ptype, NULL, num, True);
		switch (etype)
		{
		case CT_LAST:
			num--;
			break;
		case CT_MIDDLE:
			num >>= 1;
			break;
		case CT_ANY:
			num = OXTU_any(num);
			break;
		default:
			break;
		}
		break;
	case CT_ID:
		uint4 tofindid;
		if (OXTU_stoui4(p_expression, tofindid))
		{
			OXTStack *t_stack;
			t_stack = getstack();
			
			// MW-2012-10-10: [[ IdCache ]] First check the id-cache.
			OXTObject *t_object;
			t_object = t_stack -> findobjectbyid(tofindid);
			if (t_object != nil)
			{
				OXTObject *t_parent;
				t_parent = t_object -> getparent();
				while(t_parent -> gettype() != CT_CARD && t_parent -> gettype() != CT_STACK)
					t_parent = t_parent -> getparent();
				if (t_parent == this)
				{
					Chunk_term ttype = optr->getref()->gettype();
					if (ptype == CT_UNDEFINED
					    || (otype == CT_GROUP && ttype == CT_GROUP)
					    || (ptype != CT_BACKGROUND && ttype != CT_GROUP)
					    || ((ttype == CT_GROUP && ptype == CT_BACKGROUND) == static_cast<OXTGroup *>(optr->getref())->isbackground()))
					{
						if ((otype == CT_LAYER && t_object -> gettype() > CT_CARD) || t_object -> gettype() == otype)
							return (OXTControl *)t_object;
					}
				}
			}
		
			do
			{
				OXTControl *foundobj = NULL;
				Chunk_term ttype = optr->getref()->gettype();

				// MW-2011-08-08: [[ Groups ]] Use 'isbackground()' rather than !F_GROUP_ONLY.
				if (ptype == CT_UNDEFINED
				    || (otype == CT_GROUP && ttype == CT_GROUP)
				    || (ptype != CT_BACKGROUND && ttype != CT_GROUP)
				    || ((ttype == CT_GROUP && ptype == CT_BACKGROUND) == static_cast<OXTGroup *>(optr->getref())->isbackground()))
				{
					if (!optr->getref()->getopened())
						optr->getref()->setparent(this);
					foundobj = optr->getref()->findid(otype, tofindid, True);
				}
				if (foundobj != NULL)
				{
					if (foundobj->getparent()->gettype() == CT_STACK)
						foundobj->setparent(this);

					// MW-2012-10-10: [[ IdCache ]] Put the object in the id cache.
					t_stack -> cacheobjectbyid(foundobj);

					return foundobj;
				}
				optr = optr->next();
			}
			while (optr != objptrs);

			// If we are in group editing mode, also search the controls on the
			// phantom card if the ids match.
			OXTGroup *t_editing;
			t_editing = getstack() -> getediting();

			// OK-2008-10-27 : [[Bug 7355]] - Infinite loop caused by incorrect
			// assumption that getcurcard() will always be equal to this.
			OXTObjptr *t_objects;
			t_objects = getstack() -> getcurcard() -> objptrs;

			if (t_editing != NULL && t_editing -> getcard() -> obj_id == obj_id)
			{
				optr = t_objects;
				do
				{
					OXTControl *foundobj = NULL;
					Chunk_term ttype = optr->getref()->gettype();

					// MW-2011-08-08: [[ Groups ]] Use 'isbackground()' rather than !F_GROUP_ONLY.
					if (ptype == CT_UNDEFINED
					    || (otype == CT_GROUP && ttype == CT_GROUP)
					    || (ptype != CT_BACKGROUND && ttype != CT_GROUP)
					    || ((ttype == CT_GROUP && ptype == CT_BACKGROUND) == static_cast<OXTGroup *>(optr->getref())->isbackground()))
						foundobj = optr->getref()->findid(otype, tofindid, True);
					if (foundobj != NULL)
					{
						// MW-2012-10-10: [[ IdCache ]] Cache the object by id.
						t_stack -> cacheobjectbyid(foundobj);
						return foundobj;
					}
					optr = optr->next();
				}
				while (optr != t_objects);
			}
		}
		return NULL;
	case CT_EXPRESSION:
		if (OXTU_stoui2(p_expression, num))
		{
			if (num < 1)
				return NULL;
			num--;
		}
		else
		{
			OXTNewAutoNameRef t_name;
			if (!OXTOrTellScript(OXTNameCreate(p_expression, &t_name)))
				return NULL;
			do
			{
				OXTControl *foundobj = NULL;
				Chunk_term ttype = optr->getref()->gettype();					
				// MW-2011-08-08: [[ Groups ]] Use 'isbackground()' rather than !F_GROUP_ONLY.
				if (ptype == CT_UNDEFINED
				    || (otype == CT_GROUP && ttype == CT_GROUP)
				    || (ptype != CT_BACKGROUND && ttype != CT_GROUP)
				    || ((ttype == CT_GROUP && ptype == CT_BACKGROUND) == static_cast<OXTGroup *>(optr->getref())->isbackground()))
				{
					if (!optr->getref()->getopened())
						optr->getref()->setparent(this);
					foundobj = optr->getref()->findname(otype, *t_name);
				}
				if (foundobj != NULL)
				{
					if (foundobj->getparent()->gettype() == CT_STACK)
						foundobj->setparent(this);
					return foundobj;
				}
				optr = optr->next();
			}
			while (optr != objptrs);
			return NULL;
		}
		break;
	default:
		return NULL;
	}

	return getnumberedchild(num + 1, otype, ptype);
}

OXTControl *OXTCard::getchildbyordinal(Chunk_term p_ordinal_type, Chunk_term p_object_type, Chunk_term p_parent_type)
{
	// MM-2012-12-02: [[ Bug ]] Make sure we clean the object list before checking if null.
	if (!opened)
		clean();
	
	OXTObjptr *optr = objptrs;
	if (optr == nil)
		return nil;
	
	if (p_object_type != CT_LAYER && p_object_type != CT_MENU && p_object_type == CT_UNDEFINED && getstack()->hcaddress())
		p_parent_type = p_object_type == CT_FIELD ? CT_BACKGROUND : CT_CARD;
    
	uint2 num = 0;
    
	switch (p_ordinal_type)
	{
        case CT_FIRST:
        case CT_SECOND:
        case CT_THIRD:
        case CT_FOURTH:
        case CT_FIFTH:
        case CT_SIXTH:
        case CT_SEVENTH:
        case CT_EIGHTH:
        case CT_NINTH:
        case CT_TENTH:
            num = p_ordinal_type - CT_FIRST;
            break;
        case CT_LAST:
        case CT_MIDDLE:
        case CT_ANY:
            count(p_object_type, p_parent_type, NULL, num, True);
            switch (p_ordinal_type)
		{
            case CT_LAST:
                num--;
                break;
            case CT_MIDDLE:
                num >>= 1;
                break;
            case CT_ANY:
                num = OXTU_any(num);
                break;
            default:
                break;
		}
            break;
        default:
            return nil;
    }
    return getnumberedchild(num + 1, p_object_type, p_parent_type);
}

OXTControl *OXTCard::getchildbyid(uinteger_t p_id, Chunk_term p_object_type, Chunk_term p_parent_type)
{
	// MM-2012-12-02: [[ Bug ]] Make sure we clean the object list before checking if null.
	if (!opened)
		clean();
	
	OXTObjptr *optr = objptrs;
	if (optr == nil)
		return nil;
	
	if (p_object_type != CT_LAYER && p_object_type != CT_MENU && p_parent_type == CT_UNDEFINED
        && getstack()->hcaddress())
		p_parent_type = p_object_type == CT_FIELD ? CT_BACKGROUND : CT_CARD;
    
    OXTStack *t_stack;
    t_stack = getstack();
    
    // MW-2012-10-10: [[ IdCache ]] First check the id-cache.
    OXTObject *t_object;
    t_object = t_stack -> findobjectbyid(p_id);
    if (t_object != nil)
    {
        OXTObject *t_parent;
        t_parent = t_object -> getparent();
        while(t_parent -> gettype() != CT_CARD && t_parent -> gettype() != CT_STACK)
            t_parent = t_parent -> getparent();
        if (t_parent == this)
        {
            Chunk_term ttype = optr->getref()->gettype();
            if (p_parent_type == CT_UNDEFINED
                || (p_object_type == CT_GROUP && ttype == CT_GROUP)
                || (p_parent_type != CT_BACKGROUND && ttype != CT_GROUP)
                || (ttype == CT_GROUP && p_parent_type == CT_BACKGROUND) == static_cast<OXTGroup *>(optr->getref())->isbackground())
            {
                if ((p_object_type == CT_LAYER && t_object -> gettype() > CT_CARD) || t_object -> gettype() == p_object_type)
                    return (OXTControl *)t_object;
            }
        }
    }
		
    do
    {
        OXTControl *foundobj = NULL;
        Chunk_term ttype = optr->getref()->gettype();
        
        // MW-2011-08-08: [[ Groups ]] Use 'isbackground()' rather than !F_GROUP_ONLY.
        if (p_parent_type == CT_UNDEFINED
            || (p_object_type == CT_GROUP && ttype == CT_GROUP)
            || (p_parent_type != CT_BACKGROUND && ttype != CT_GROUP)
            || (ttype == CT_GROUP && p_parent_type == CT_BACKGROUND) == static_cast<OXTGroup *>(optr->getref())->isbackground())
        {
            if (!optr->getref()->getopened())
                optr->getref()->setparent(this);
            foundobj = optr->getref()->findid(p_object_type, p_id, True);
        }
        if (foundobj != NULL)
        {
            if (foundobj->getparent()->gettype() == CT_STACK)
                foundobj->setparent(this);
            
            // MW-2012-10-10: [[ IdCache ]] Put the object in the id cache.
            t_stack -> cacheobjectbyid(foundobj);
            
            return foundobj;
        }
        optr = optr->next();
    }
    while (optr != objptrs);
    
    // If we are in group editing mode, also search the controls on the
    // phantom card if the ids match.
    OXTGroup *t_editing;
    t_editing = getstack() -> getediting();
    
    // OK-2008-10-27 : [[Bug 7355]] - Infinite loop caused by incorrect
    // assumption that getcurcard() will always be equal to this.
    OXTObjptr *t_objects;
    t_objects = getstack() -> getcurcard() -> objptrs;
    
    // AL-2015-03-31: [[ Bug 15123 ]] Ensure we don't enter the loop if there are no objects
    if (t_objects != nil && t_editing != NULL && t_editing -> getcard() -> obj_id == obj_id)
    {
        optr = t_objects;
        do
        {
            OXTControl *foundobj = NULL;
            Chunk_term ttype = optr->getref()->gettype();
            
            // MW-2011-08-08: [[ Groups ]] Use 'isbackground()' rather than !F_GROUP_ONLY.
            if (p_parent_type == CT_UNDEFINED
                || (p_object_type == CT_GROUP && ttype == CT_GROUP)
                || (p_parent_type != CT_BACKGROUND && ttype != CT_GROUP)
                || (ttype == CT_GROUP && p_parent_type == CT_BACKGROUND) == static_cast<OXTGroup *>(optr->getref())->isbackground())
                foundobj = optr->getref()->findid(p_object_type, p_id, True);
            if (foundobj != NULL)
            {
                // MW-2012-10-10: [[ IdCache ]] Cache the object by id.
                t_stack -> cacheobjectbyid(foundobj);
                return foundobj;
            }
            optr = optr->next();
        }
        while (optr != t_objects);
    }

    return NULL;
}

OXTControl *OXTCard::getchildbyname(OXTNameRef p_name, Chunk_term p_object_type, Chunk_term p_parent_type)
{
    if (p_object_type <= CT_CARD)
        return nil;
    
	// MM-2012-12-02: [[ Bug ]] Make sure we clean the object list before checking if null.
	if (!opened)
		clean();
	
	OXTObjptr *optr = objptrs;
	if (optr == nil)
		return nil;
	
	if (p_object_type != CT_LAYER && p_object_type != CT_MENU && p_parent_type == CT_UNDEFINED
        && getstack()->hcaddress())
		p_parent_type = p_object_type == CT_FIELD ? CT_BACKGROUND : CT_CARD;
    
    uint2 t_num = 0;
    if (OXTU_stoui2(OXTNameGetString(p_name), t_num))
    {
        if (t_num < 1)
            return nil;
        t_num--;
        
        return getnumberedchild(t_num + 1, p_object_type, p_parent_type);
    }
    
    do
    {
        OXTControl *foundobj = nil;
        Chunk_term ttype = optr->getref()->gettype();
        
        // MW-2011-08-08: [[ Groups ]] Use 'isbackground()' rather than !F_GROUP_ONLY.
        if (p_parent_type == CT_UNDEFINED
            || (p_object_type == CT_GROUP && ttype == CT_GROUP)
            || (p_parent_type != CT_BACKGROUND && ttype != CT_GROUP)
            || (ttype == CT_GROUP && p_parent_type == CT_BACKGROUND) == static_cast<OXTGroup *>(optr->getref())->isbackground())
        {
            if (!optr->getref()->getopened())
                optr->getref()->setparent(this);
            foundobj = optr->getref()->findname(p_object_type, p_name);
        }
        if (foundobj != nil)
        {
            if (foundobj->getparent()->gettype() == CT_STACK)
                foundobj->setparent(this);
            return foundobj;
        }
        optr = optr->next();
    }
    while (optr != objptrs);
    return nil;
}

////////////////////////////////////////////////////////////////////////////////
