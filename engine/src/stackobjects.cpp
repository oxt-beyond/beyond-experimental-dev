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
   Seth Morrow (2026), Emily-Elizabeth Howard (2026) and Tom Perry (2026);
   its Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "aclip.h"
#include "card.h"
#include "dispatch.h"
#include "oxtcontrol.h"
#include "stack.h"
#include "util.h"
#include "vclip.h"

////////////////////////////////////////////////////////////////////////////////

// The objects of a stack, and finding one of them by its id or its name: in the stack, then in its
// main stack and the substacks of that, then in all other stacks that are open.

uint4 OXTStack::newid()
{
	return ++obj_id;
}

template<class T>
static uint4 highestidof(T *p_list)
{
	uint4 t_highest = 0;
	if (p_list == NULL)
		return t_highest;
	T *t_object = p_list;
	do
	{
		t_highest = OXTMax(t_highest, t_object->getid());
		t_object = t_object->next();
	}
	while (t_object != p_list);
	return t_highest;
}

void OXTStack::skipusedids()
{
	skipids(highestidof(cards));
	skipids(highestidof(aclips));
	skipids(highestidof(vclips));
	if (controls == NULL)
		return;
	skipids(highestidof(controls));
	OXTControl *t_control = controls;
	do
	{
		skipids(t_control->highestid());
		t_control = t_control->next();
	}
	while (t_control != controls);
}

OXTControl *OXTStack::getcontrolname(Chunk_term type, OXTNameRef p_name)
{
	if (controls == NULL)
		return NULL;
	OXTControl *tobj = controls;
	do
	{
		OXTControl *foundobj = tobj->findname(type, p_name);
		if (foundobj != NULL)
			return foundobj;
		tobj = (OXTControl *)tobj->next();
	}
	while (tobj != controls);
	return NULL;
}

OXTObject *OXTStack::getAVid(Chunk_term type, uint4 inid)
{
	OXTObject *objs;
	if (type == CT_AUDIO_CLIP)
		objs = aclips;
	else
		objs = vclips;
	if (objs == NULL)
		return NULL;
	OXTObject *tobj = objs;
	do
	{
		if (tobj->getid() == inid)
			return tobj;
		tobj = tobj->next();
	}
	while (tobj != objs);
	return NULL;
}

bool OXTStack::getAVname(Chunk_term type, OXTNameRef p_name, OXTObject*& r_object)
{
	OXTObject *objs;
	if (type == CT_AUDIO_CLIP)
		objs = aclips;
	else
		objs = vclips;
	if (objs == NULL)
		return false;
	OXTObject *tobj = objs;

    // AL-2014-05-27: [[ Bug 12530 ]] Expression for audio or video clip can be numerical
    uint2 t_num;
    if (OXTU_stoui2(OXTNameGetString(p_name), t_num))
    {
        --t_num;
        while (t_num--)
        {
            tobj = tobj->next();
            if (tobj == objs)
                return false;
        }
        r_object = tobj;
        return true;
    }
    
	do
	{
		if (OXTU_matchname(p_name, type, tobj->getname()))
        {
			r_object = tobj;
            return true;
        }
		tobj = tobj->next();
	}
	while (tobj != objs);
	return false;
}

OXTObject *OXTStack::getsubstackobjid(Chunk_term type, uint4 inid)
{
	OXTStack *sptr = this;
	OXTObject *optr = NULL;
	if (parent && !OXTdispatcher->ismainstack(this))
		sptr = parent->getstack();
	if (type == CT_AUDIO_CLIP || type == CT_VIDEO_CLIP)
		optr = sptr->getAVid(type, inid);
	else
		optr = sptr->getcontrolid(type, inid);
	if (optr != NULL)
		return optr;
	if (sptr->substacks != NULL)
	{
		OXTStack *tptr = sptr->substacks;
		do
		{
			if (type == CT_AUDIO_CLIP || type == CT_VIDEO_CLIP)
				optr = tptr->getAVid(type, inid);
			else
				optr = tptr->getcontrolid(type, inid);
			if (optr != NULL)
				return optr;
			tptr = (OXTStack *)tptr->next();
		}
		while (tptr != sptr->substacks);
	}
	return NULL;
}

OXTObject *OXTStack::getobjid(Chunk_term type, uint4 inid)
{
	if (inid == 0)
		return NULL;
	OXTObject *optr = NULL;
	if (type == CT_AUDIO_CLIP || type == CT_VIDEO_CLIP)
		optr = getAVid(type, inid);
	else
		optr = getcontrolid(type, inid);
	if (optr != NULL)
		return optr;
	if ((optr = getsubstackobjid(type, inid)) != NULL)
		return optr;
	else
		return OXTdispatcher->getobjid(type, inid);
}

OXTObject *OXTStack::getsubstackobjname(Chunk_term type, OXTNameRef p_name)
{
	OXTStack *sptr = this;
	OXTObject *optr = NULL;
	if (parent && !OXTdispatcher->ismainstack(this))
		sptr = parent->getstack();
	if (type == CT_AUDIO_CLIP || type == CT_VIDEO_CLIP)
	{
		if (sptr->getAVname(type, p_name, optr))
			return optr;
	}
	else
		optr = sptr->getcontrolname(type, p_name);
	if (optr != NULL)
		return optr;
	if (sptr->substacks != NULL)
	{
		OXTStack *tptr = sptr->substacks;
		do
		{
			if (type == CT_AUDIO_CLIP || type == CT_VIDEO_CLIP)
			{
				if (tptr->getAVname(type, p_name, optr))
					return optr;
			}
			else
				optr = tptr->getcontrolname(type, p_name);
			if (optr != NULL)
				return optr;
			tptr = (OXTStack *)tptr->next();
		}
		while (tptr != sptr->substacks);
	}
	return NULL;
}

OXTObject *OXTDispatch::getobjid(Chunk_term type, uint4 inid)
{
	if (stacks != NULL)
	{
		OXTStack *tstk = stacks;
		do
		{
			OXTObject *optr;
			if ((optr = tstk->getsubstackobjid(type, inid)) != NULL)
				return optr;
			tstk = (OXTStack *)tstk->next();
		}
		while (tstk != stacks);
	}
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////
