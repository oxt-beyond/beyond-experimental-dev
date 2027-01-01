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
   Seth Morrow (2026), Tom Perry (2026) and docmeth02 (2026); its Git
   history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "dispatch.h"
#include "stack.h"
#include "stack-window.h"
#include "uidc.h"

////////////////////////////////////////////////////////////////////////////////

// The lists of stacks that the dispatcher keeps: the main stacks that are in memory, the first of
// which is the home stack, the panels, and the windows that a control opens for a while (as the
// tooltip is one).

void OXTDispatch::appendstack(OXTStack *sptr)
{
	sptr->appendto(stacks);
	
	// MW-2013-03-20: [[ MainStacksChanged ]]
	m_mainstacks_changed = true;
}

void OXTDispatch::removestack(OXTStack *sptr)
{
	sptr->remove(stacks);
	
	// MW-2013-03-20: [[ MainStacksChanged ]]
	m_mainstacks_changed = true;
}

OXTStack *OXTDispatch::gethome()
{
	return stacks;
}

void OXTDispatch::changehome(OXTStack *stack)
{
	OXTStack *t_stack;
	t_stack = stacks;
	do
	{
		if (t_stack -> getparent() == stacks)
			t_stack -> setparent(stack);
		t_stack = t_stack -> next();
	}
	while(t_stack != stacks -> prev());

	stack -> setparent(this);
	stack -> totop(stacks);
}

Boolean OXTDispatch::ismainstack(OXTStack *sptr)
{
	if (stacks != NULL)
	{
		OXTStack *tstk = stacks;
		do
		{
			if (tstk == sptr)
				return True;
			tstk = (OXTStack *)tstk->next();
		}
		while (tstk != stacks);
	}
	return False;
}

////////////////////////////////////////////////////////////////////////////////

void OXTDispatch::appendpanel(OXTStack *sptr)
{
	sptr->appendto(panels);
}

void OXTDispatch::removepanel(OXTStack *sptr)
{
	sptr->remove(panels);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTDispatch::is_transient_stack(OXTStack *sptr)
{
	if (m_transient_stacks != NULL)
	{
		OXTStack *tstk = m_transient_stacks;
		do
		{
			if (tstk == sptr)
				return true;
			tstk = (OXTStack *)tstk->next();
		}
		while (tstk != m_transient_stacks);
	}
	return false;
}

void OXTDispatch::add_transient_stack(OXTStack *sptr)
{
	sptr->appendto(m_transient_stacks);
}

void OXTDispatch::remove_transient_stack(OXTStack *sptr)
{
    
	sptr->remove(m_transient_stacks);
}

////////////////////////////////////////////////////////////////////////////////

// Which of them a window belongs to

OXTStack *OXTStack::findstackwindowid(uintptr_t p_win_id)
{
	if (p_win_id == 0)
		return NULL;
	if (OXTscreen->dtouint((Drawable)m_window->GetHandle()) == p_win_id)
		return this;
	if (substacks != NULL)
	{
		OXTStack *tptr = substacks;
		do
		{
			if (OXTscreen->dtouint((Drawable)tptr->m_window->GetHandle()) == p_win_id)
				return tptr;
			tptr = (OXTStack *)tptr->next();
		}
		while (tptr != substacks);
	}
	return NULL;
}

OXTStack *OXTDispatch::findstackwindowid(uintptr_t p_win_id)
{
	if (p_win_id == 0)
		return NULL;
	
	if (stacks != NULL)
	{
		OXTStack *tstk = stacks;
		do
		{
			OXTStack *foundstk;
			if ((foundstk = tstk->findstackwindowid(p_win_id)) != NULL)
				return foundstk;
			tstk = (OXTStack *)tstk->next();
		}
		while (tstk != stacks);
	}
	if (panels != NULL)
	{
		OXTStack *tstk = panels;
		do
		{
			OXTStack *foundstk;
			if ((foundstk = tstk->findstackwindowid(p_win_id)) != NULL)
				return foundstk;
			tstk = (OXTStack *)tstk->next();
		}
		while (tstk != panels);
	}

	if (m_transient_stacks != nil)
    {
        OXTStack *tstk = m_transient_stacks;
        do
        {
            OXTStack *foundstk;
            if ((foundstk = tstk -> findstackwindowid(p_win_id)) != NULL)
                return foundstk;
			tstk = (OXTStack *)tstk->next();
        }
        while(tstk != m_transient_stacks);
    }
    
    return NULL;
}

OXTStack *OXTDispatch::findstackd(Window w)
{
	// IM-2014-07-09: [[ Bug 12225 ]] Use window ID to find stack
	return findstackwindowid(OXTscreen->dtouint((Drawable)w));
}

////////////////////////////////////////////////////////////////////////////////

// Each of the stacks in turn, until one says that it is enough

bool OXTStack::foreachstack(OXTStackForEachCallback p_callback, void *p_context)
{
    if (!p_callback(this, p_context))
        return false;
    
	bool t_continue;
	t_continue = true;
    
	if (substacks != NULL)
	{
		OXTStack *t_stack = substacks;
		do
		{
            		t_continue = p_callback(t_stack, p_context);
			t_stack = (OXTStack *)t_stack->next();
		}
		while (t_continue && t_stack != substacks);
	}
	
	return t_continue;
}

bool OXTStack::foreachchildstack(OXTStackForEachCallback p_callback, void *p_context)
{
	bool t_continue;
	t_continue = true;
	
	if (substacks != NULL)
	{
		OXTStack *t_stack = substacks;
		do
		{
			if (t_stack->getparentstack() == this)
				t_continue = p_callback(t_stack, p_context);

			t_stack = (OXTStack *)t_stack->next();
		}
		while (t_continue && t_stack != substacks);
	}
	
	return t_continue;
}

bool OXTDispatch::foreachstack(OXTStackForEachCallback p_callback, void *p_context)
{
	bool t_continue;
	t_continue = true;
	
	if (stacks)
	{
		OXTStack *t_stack;
		t_stack = stacks;
		
		do
		{
			t_continue = t_stack->foreachstack(p_callback, p_context);
			
			t_stack = (OXTStack*)t_stack->next();
		}
		while (t_continue && t_stack != stacks);
	}
	
	return t_continue;
}

bool OXTDispatch::foreachchildstack(OXTStack *p_stack, OXTStackForEachCallback p_callback, void *p_context)
{
	bool t_continue;
	t_continue = true;
	
	if (stacks)
	{
		OXTStack *t_stack;
		t_stack = stacks;
		
		do
		{
			t_continue = t_stack->foreachchildstack(p_callback, p_context);
			
			t_stack = (OXTStack*)t_stack->next();
		}
		while (t_continue && t_stack != stacks);
	}
	
	return t_continue;
}

bool OXTDispatch::getmainstacknames(OXTListRef& r_list)
{
	OXTAutoListRef t_list;
	if (!OXTListCreateMutable('\n', &t_list))
		return false;

	OXTStack *tstk = stacks;
	do
	{
		OXTAutoValueRef t_string;
		if (!tstk->names(P_SHORT_NAME, &t_string))
			return false;
		if (!OXTListAppend(*t_list, (OXTStringRef)*t_string))
			return false;
		tstk = (OXTStack *)tstk->next();
	}
	while (tstk != stacks);

	return OXTListCopy(*t_list, r_list);
}
