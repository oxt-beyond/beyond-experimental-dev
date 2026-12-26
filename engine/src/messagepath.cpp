/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "globals.h"
#include "messagepath.h"
#include "object.h"
#include "stack.h"

#include <vector>

////////////////////////////////////////////////////////////////////////////////

static MCObjectList *s_front_scripts;
static MCObjectList *s_back_scripts;

// The stacks in use are the first s_used of these. A stack that is no longer in use
// leaves its place to the next one, and what was in the last place stays there, behind
// the others (see MCMessagePathHandleInBack).
static std::vector<MCStackHandle> s_stacks;
static uindex_t s_used;

static MCCardHandle s_dynamic_card;
static bool s_is_dynamic;

bool MCMessageWatcher::s_is_told = false;

void MCMessagePathInitialize(void)
{
	s_front_scripts = nil;
	s_back_scripts = nil;
	s_stacks . clear();
	s_used = 0;
	s_dynamic_card = nil;
	s_is_dynamic = false;
	MCMessageWatcher::SetIsTold(false);
}

void MCMessagePathFinalize(void)
{
	MCMessagePathForgetScripts();
	s_stacks . clear();
	s_used = 0;
	s_dynamic_card = nil;
	s_is_dynamic = false;
}

////////////////////////////////////////////////////////////////////////////////

static MCObjectList *& scripts(bool p_in_front)
{
	return p_in_front ? s_front_scripts : s_back_scripts;
}

static void remove_script(MCObjectList *p_list, MCObject *p_object)
{
	if (p_list == nil)
		return;

	MCObjectList *t_script = p_list;
	do
	{
		if (t_script -> getobject() == p_object)
		{
			t_script -> setremoved(True);
			return;
		}
		t_script = t_script -> next();
	}
	while (t_script != p_list);
}

void MCMessagePathInsertScript(MCObject *p_object, bool p_in_front)
{
	MCObjectList *& t_list = scripts(p_in_front);
	remove_script(t_list, p_object);
	MCObjectList *t_script = new (nothrow) MCObjectList(p_object);
	t_script -> insertto(t_list);
}

void MCMessagePathRemoveScript(MCObject *p_object, bool p_in_front)
{
	remove_script(scripts(p_in_front), p_object);
}

void MCMessagePathRemoveAllScripts(bool p_in_front)
{
	// (there is a list only once a script has been inserted)
	MCObjectList *t_list = scripts(p_in_front);
	if (t_list == nil)
		return;

	MCObjectList *t_script = t_list;
	do
	{
		t_script -> setremoved(True);
		t_script = t_script -> next();
	}
	while (t_script != t_list);
}

MCObjectList *MCMessagePathGetScripts(bool p_in_front)
{
	return scripts(p_in_front);
}

static bool free_removed(MCObjectList *& x_list)
{
	if (x_list == nil)
		return false;

	MCObjectList *t_script = x_list;
	do
	{
		if (t_script -> getremoved())
		{
			t_script -> remove(x_list);
			delete t_script;
			return true;
		}
		t_script = t_script -> next();
	}
	while (t_script != x_list);

	return false;
}

void MCMessagePathClean(void)
{
	while (free_removed(s_back_scripts))
		;
	while (free_removed(s_front_scripts))
		;
}

void MCMessagePathForgetScripts(void)
{
	MCMessagePathRemoveAllScripts(true);
	MCMessagePathRemoveAllScripts(false);
	MCMessagePathClean();
}

////////////////////////////////////////////////////////////////////////////////

void MCMessagePathStopUsing(MCStack *p_stack)
{
	for (uindex_t i = 0; i < s_used; i++)
	{
		if (s_stacks[i] == p_stack)
		{
			s_used -= 1;
			for (; i < s_used; i++)
				s_stacks[i] = s_stacks[i + 1];
			return;
		}
	}
}

void MCMessagePathStartUsing(MCStack *p_stack)
{
	MCMessagePathStopUsing(p_stack);

	// (nothing stays behind the others then)
	s_stacks . resize(s_used);
	s_stacks . push_back(p_stack -> GetHandle());
	s_used += 1;
}

uindex_t MCMessagePathCountStacksInUse(void)
{
	return s_used;
}

MCStack *MCMessagePathGetStackInUse(uindex_t p_index)
{
	return s_stacks[p_index];
}

////////////////////////////////////////////////////////////////////////////////

void MCMessagePathForgetObject(MCObject *p_object)
{
	remove_script(s_front_scripts, p_object);
	remove_script(s_back_scripts, p_object);
}

////////////////////////////////////////////////////////////////////////////////

MCCard *MCMessagePathGetDynamicCard(void)
{
	return s_dynamic_card . IsValid() ? s_dynamic_card . Get() : nil;
}

void MCMessagePathSetDynamicCard(MCCard *p_card)
{
	s_dynamic_card = p_card;
}

bool MCMessagePathIsDynamic(void)
{
	return s_is_dynamic && s_dynamic_card . IsValid();
}

void MCMessagePathEndDynamic(void)
{
	s_is_dynamic = false;
}

MCMessagePathStart::MCMessagePathStart(bool p_to_dynamic_card)
	: m_before(s_is_dynamic)
{
	s_is_dynamic = p_to_dynamic_card && s_dynamic_card . IsValid();
}

MCMessagePathStart::~MCMessagePathStart(void)
{
	s_is_dynamic = m_before;
}

////////////////////////////////////////////////////////////////////////////////

Exec_stat MCMessagePathHandleInFront(Handler_type p_type, MCNameRef p_message, MCParameter *p_params)
{
	Exec_stat stat = ES_NOT_HANDLED;

	if (s_front_scripts != nil)
	{
		MCObjectList *t_script = s_front_scripts;
		do
		{
			if (!t_script -> getremoved())
			{
				MCMessagePathStart t_start(true);

				// PASS STATE FIX
				Exec_stat oldstat = stat;
				stat = t_script -> getobject() -> handle(p_type, p_message, p_params, nil);

				if (stat != ES_NOT_HANDLED && stat != ES_PASS)
					break;

				if (oldstat == ES_PASS && stat == ES_NOT_HANDLED)
					stat = ES_PASS;
			}
			t_script = t_script -> next();
		}
		while (t_script != s_front_scripts);
	}

	return stat;
}

Exec_stat MCMessagePathHandleInBack(Handler_type p_type, MCNameRef p_message, MCParameter *p_params)
{
	bool t_has_passed = false;

	for (uindex_t i = s_used; i > 0; i -= 1)
	{
		// A handler can end the use of stacks while the message is on its way. The
		// stacks that came into use later move up then, so one that has had the
		// message can get it again; and so can one behind the others, which was in the
		// last place. It has always been so. But one that was deleted gets nothing.
		// (OXT-Beyond: the engine crashed there, when a handler had waited since.)
		if (i > s_stacks . size() || !s_stacks[i - 1] . IsValid())
			continue;

		Exec_stat t_stat = s_stacks[i - 1] -> handle(p_type, p_message, p_params, nil);

		// MW-2011-08-22: [[ Bug 9686 ]] Make sure we exit as soon as the
		//   message is handled.
		if (t_stat != ES_NOT_HANDLED && t_stat != ES_PASS)
			return t_stat;

		if (t_stat == ES_PASS)
			t_has_passed = true;
	}

	if (s_back_scripts != nil)
	{
		MCObjectList *t_script = s_back_scripts;
		do
		{
			if (!t_script -> getremoved())
			{
				Exec_stat t_stat = t_script -> getobject() -> handle(p_type, p_message, p_params, nil);
				if (t_stat != ES_NOT_HANDLED && t_stat != ES_PASS)
					return t_stat;
				if (t_stat == ES_PASS)
					t_has_passed = true;
			}
			t_script = t_script -> next();
		}
		while (t_script != s_back_scripts);
	}

	return t_has_passed ? ES_PASS : ES_NOT_HANDLED;
}

////////////////////////////////////////////////////////////////////////////////
