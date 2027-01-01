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

#include "dispatch.h"
#include "engine-settings.h"
#include "exec-context.h"
#include "globals.h"
#include "handler.h"
#include "hndlrlst.h"
#include "interface-settings.h"
#include "oxterror.h"
#include "object.h"
#include "objectscript.h"
#include "parentscript.h"
#include "stack.h"
#include "uidc.h"
#include "uncaughterror.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

struct OXTObjectScript::LeftHandlers
{
	OXTObjectScript *script;
	OXTHandlerlist *handlers;
	LeftHandlers *next;
};

OXTObjectScript::LeftHandlers *OXTObjectScript::s_left_handlers = nullptr;

////////////////////////////////////////////////////////////////////////////////

OXTObjectScript::OXTObjectScript(OXTObject *p_object)
	: m_object(p_object), m_text(OXTValueRetain(kOXTEmptyString)), m_handlers(nullptr), m_behavior(nullptr),
	  m_running(0), m_heard(0), m_has_mistake(false), m_is_behavior(false)
{
}

OXTObjectScript::~OXTObjectScript(void)
{
	SetBehavior(nullptr);
	DeleteAllHandlers();
	OXTValueRelease(m_text);
}

void OXTObjectScript::CopyFrom(const OXTObjectScript& p_script)
{
	SetText(p_script . m_text);
	SetBehavior(p_script . m_behavior != nullptr ? p_script . m_behavior -> Clone(m_object) : nullptr);
}

////////////////////////////////////////////////////////////////////////////////

void OXTObjectScript::SetText(OXTStringRef p_text)
{
	OXTValueAssign(m_text, p_text != nil ? p_text : kOXTEmptyString);
}

void OXTObjectScript::Clear(void)
{
	DeleteHandlers();
	SetText(kOXTEmptyString);
	m_heard = 0;
	m_has_mistake = false;
}

////////////////////////////////////////////////////////////////////////////////

OXTHandlerlist *OXTObjectScript::EnsureHandlers(void)
{
	if (m_handlers == nullptr)
		m_handlers = new (nothrow) OXTHandlerlist;
	return m_handlers;
}

// The script of a template object (the templateButton) is only text, for the objects that are
// made from it: that one is in no stack
bool OXTObjectScript::IsNothingToCompile(void) const
{
	return OXTStringIsEmpty(m_text) || m_object -> getparent() == nullptr;
}

bool OXTObjectScript::Compile(bool p_tell)
{
	if (m_has_mistake)
		return false;

	if (IsNothingToCompile())
	{
		m_heard = 0;
		return true;
	}

	if (m_handlers != nullptr || Parse())
		return true;

	if (p_tell && m_has_mistake)
		TellMistake();

	// Nobody asks what is wrong with it any more, and it is no part of the next error, which
	// another object can have
	OXTperror -> clear();
	DeleteHandlers();
	return false;
}

bool OXTObjectScript::Recompile(void)
{
	if (IsNothingToCompile())
	{
		m_heard = 0;
		m_has_mistake = false;
		return true;
	}

	if (Parse())
		return true;

	DeleteHandlers();
	return false;
}

// If this gives false, the handlers before the mistake are still there
bool OXTObjectScript::Parse(void)
{
	OXTscreen -> cancelmessageobject(m_object, OXTM_idle);
	m_heard = 0;

	uint32_t t_left_out;
	t_left_out = OXTNoMemoryGetCount();

	OXTDataRef t_text;
	if (!OXTOrTellScript(m_object -> getstack() -> startparsingscript(m_object, t_text)))
	{
		m_has_mistake = false;
		return false;
	}
	Parse_stat t_stat;
	t_stat = EnsureHandlers() -> parse(m_object, t_text);
	m_object -> getstack() -> stopparsingscript(m_object, t_text);

	// (Without memory for a part of it the script has no mistake. It is compiled the next time that
	// somebody asks for its handlers)
	if (OXTNoMemoryGetCount() != t_left_out)
	{
		OXTperror -> clear();
		m_has_mistake = false;
		return false;
	}

	m_has_mistake = t_stat != PS_NORMAL;
	if (m_has_mistake)
		return false;

	FindWhatItHears();
	return true;
}

// scriptParsingError goes the way of every message, and so to the handlers before the mistake
// first
void OXTObjectScript::TellMistake(void)
{
	OXTExecContext ctxt(m_object, nil, nil);
	OXTAutoStringRef t_id;
	m_object -> getstringprop(ctxt, 0, P_LONG_ID, False, &t_id);
	OXTperror -> add(PE_OBJECT_NAME, 0, 0, *t_id);

	OXTAutoStringRef t_mistake;
	OXTMust(OXTperror -> copyasstringref(&t_mistake));
	uint2 t_line, t_column;
	OXTperror -> geterrorloc(t_line, t_column);

	Exec_stat t_told;
	t_told = m_object -> message_with_valueref_args(OXTM_script_error, *t_mistake);
	if (t_told == ES_NOT_HANDLED || t_told == ES_PASS || t_told == ES_ERROR)
		OXTUncaughtErrorOfScript(m_object, t_line, t_column);
}

////////////////////////////////////////////////////////////////////////////////

// MW-2012-10-17: [[ Bug 10476 ]] Returns true if message should be fired.
static bool should_send_message(OXTHandlerlist *p_handlers, OXTNameRef p_message)
{
	OXTHandler *t_handler;
	return (p_handlers -> findhandler(HT_MESSAGE, p_message, t_handler) == ES_NORMAL && !t_handler -> isprivate()) ||
		p_handlers -> findhandler(HT_BEFORE, p_message, t_handler) == ES_NORMAL ||
		p_handlers -> findhandler(HT_AFTER, p_message, t_handler) == ES_NORMAL;
}

void OXTObjectScript::FindWhatItHears(void)
{
	const struct
	{
		OXTNameRef name;
		uint1 heard;
	}
	t_messages[] =
	{
		{ OXTM_idle, HH_IDLE },
		{ OXTM_mouse_within, HH_MOUSE_WITHIN },
		{ OXTM_mouse_still_down, HH_MOUSE_STILL_DOWN },
		{ OXTM_preopen_control, HH_PREOPEN_CONTROL },
		{ OXTM_open_control, HH_OPEN_CONTROL },
		{ OXTM_close_control, HH_CLOSE_CONTROL },
		{ OXTM_resize_control, HH_RESIZE_CONTROL },
	};

	for (const auto& t_message : t_messages)
		if (should_send_message(m_handlers, t_message . name))
			m_heard |= t_message . heard;

	if (IsKnownToHear(HH_IDLE) && m_object -> getopened() != 0)
		OXTscreen -> addtimer(m_object, OXTM_idle, OXTInterfaceRateSettings() . idle_rate);
}

bool OXTObjectScript::Hears(OXTNameRef p_message)
{
	if (m_handlers == nullptr)
		Compile(false);
	return m_handlers != nullptr && should_send_message(m_handlers, p_message);
}

OXTHandler *OXTObjectScript::Find(Handler_type p_type, OXTNameRef p_name)
{
	if (m_handlers == nullptr)
		Compile(false);

	OXTHandler *t_handler;
	if (m_handlers != nullptr && m_handlers -> findhandler(p_type, p_name, t_handler) == ES_NORMAL)
		return t_handler;
	return nullptr;
}

////////////////////////////////////////////////////////////////////////////////

void OXTObjectScript::DeleteHandlers(void)
{
	delete m_handlers;
	m_handlers = nullptr;
}

void OXTObjectScript::DeleteAllHandlers(void)
{
	DeleteHandlers();
	if (s_left_handlers != nullptr)
		DeleteLeftHandlers();
}

void OXTObjectScript::DeleteHandlersAfterClose(void)
{
	if (m_running == 0 && m_handlers != nullptr && !m_handlers -> hasvars())
		DeleteHandlers();
}

bool OXTObjectScript::LeaveHandlers(void)
{
	if (m_is_behavior)
		return false;
	if (m_handlers == nullptr)
		return true;
	if (OXTEngineScriptSettings() . preserve_variables && m_handlers -> getnvars() != 0)
		return false;

	LeftHandlers *t_left;
	t_left = new (nothrow) LeftHandlers;
	if (t_left == nullptr)
		return false;
	t_left -> script = this;
	t_left -> handlers = m_handlers;
	t_left -> next = s_left_handlers;
	s_left_handlers = t_left;
	m_handlers = nullptr;
	return true;
}

void OXTObjectScript::DeleteLeftHandlers(void)
{
	LeftHandlers **t_link = &s_left_handlers;
	while (*t_link != nullptr)
	{
		LeftHandlers *t_left = *t_link;
		if (t_left -> script == this)
		{
			*t_link = t_left -> next;
			delete t_left -> handlers;
			delete t_left;
		}
		else
			t_link = &t_left -> next;
	}
}

////////////////////////////////////////////////////////////////////////////////

void OXTObjectScript::SetBehavior(OXTParentScriptUse *p_behavior)
{
	if (m_behavior != nullptr)
		m_behavior -> Release();
	m_behavior = p_behavior;
}

OXTObject *OXTObjectScript::GetBehaviorObject(void) const
{
	return m_behavior != nullptr ? m_behavior -> GetParent() -> GetObject() : nullptr;
}

OXTParentScript *OXTObject::getparentscript(void) const
{
	return m_script . GetBehavior() != NULL ? m_script . GetBehavior() -> GetParent() : NULL;
}

////////////////////////////////////////////////////////////////////////////////
