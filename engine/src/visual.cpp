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
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"


#include "scriptpt.h"
#include "visual.h"
#include "oxterror.h"
#include "util.h"
#include "exec.h"
#include "exec-interface.h"
#include "variable.h"

OXTEffectList::~OXTEffectList()
{
	while(arguments != NULL)
	{
		OXTEffectArgument *t_kv = arguments;
		arguments = t_kv -> next;
		OXTValueRelease(t_kv -> key);
		OXTValueRelease(t_kv -> value);
		delete t_kv;
	}
	
	OXTValueRelease(name);
	OXTValueRelease(sound);
}

////////////////////////////////////////////////////////////////////////////////

static OXTEffectList *s_effects;
static OXTRectangle s_effects_rect;

void OXTEffectsInitialize(void)
{
	s_effects = nil;
	OXTU_set_rect(s_effects_rect, 0, 0, 0, 0);
}

void OXTEffectsFinalize(void)
{
	OXTEffectsForget();
}

void OXTEffectsAdd(OXTEffectList *p_effect)
{
	OXTEffectList **t_end = &s_effects;
	while (*t_end != nil)
		t_end = &(*t_end) -> next;
	*t_end = p_effect;
}

bool OXTEffectsAreWaiting(void)
{
	return s_effects != nil;
}

OXTEffectList *OXTEffectsTake(void)
{
	OXTEffectList *t_effects = s_effects;
	s_effects = nil;
	return t_effects;
}

void OXTEffectsDelete(OXTEffectList *p_effect)
{
	while (p_effect != nil)
	{
		OXTEffectList *t_next = p_effect -> next;
		delete p_effect;
		p_effect = t_next;
	}
}

void OXTEffectsForget(void)
{
	OXTEffectsDelete(OXTEffectsTake());
}

void OXTEffectsSetRect(const OXTRectangle& p_rect)
{
	s_effects_rect = p_rect;
}

OXTRectangle OXTEffectsGetRect(void)
{
	return s_effects_rect;
}

////////////////////////////////////////////////////////////////////////////////

OXTVisualEffect::~OXTVisualEffect()
{
	while(parameters != NULL)
	{
		KeyValue *t_kv = parameters;
		parameters = t_kv -> next;
		// OXT-Beyond: the key is OXTStringConvertToCString's (malloc)
		OXTMemoryDeleteArray(const_cast<char *>(t_kv -> key));
		delete t_kv -> value;
		delete t_kv;
	}
	delete nameexp;
	delete soundexp;
}

Parse_stat OXTVisualEffect::parse(OXTScriptPoint &sp)
{
	Symbol_type type;
	const LT *te;

	initpoint(sp);
	sp.skip_token(SP_VISUAL, TT_VISUAL, VE_EFFECT);
	if (sp.next(type) != PS_NORMAL)
	{
		sp.adderror(PE_VISUAL_NOTVISUAL);
		return PS_ERROR;
	}
	if (sp.lookup(SP_VISUAL, te) == PS_NORMAL && te->which != VE_EFFECT)
		effect = (Visual_effects)te->which;
	sp.backup();
	if (sp.parseexp(False, True, &nameexp) != PS_NORMAL)
	{
		sp.adderror(PE_VISUAL_NOTVISUAL);
		return PS_ERROR;
	}
	
	while (True)
	{
		// MW-2005-05-08: [[CoreImage]] We've reached the end of the command so return and
		//   skip parsing of extended parameters.
		if (sp.next(type) != PS_NORMAL)
			return PS_NORMAL;
			
		if (type != ST_ID && type != ST_LIT)
		{
			sp.backup();
			// MW-2005-05-08: [[CoreImage]] We've reached the end of the command so return and
			//   skip parsing of extended parameters.
			return PS_NORMAL;
		}
		
		// MW-2005-05-08: [[CoreImage]] If the keyword is WITH break-out and continue processing
		//   else it's an error.
		if (sp.lookup(SP_VISUAL, te) != PS_NORMAL)
		{
			sp.adderror(PE_VISUAL_NOTVISUAL);
			return PS_ERROR;
		}
			
		if (te -> which == VE_WITH)
			break;
			
		switch (te->which)
		{
		case VE_EXTRA:
		case VE_TO:
		case VE_FROM:
			break;
		case VE_CLOSE:
		case VE_OPEN:
		case VE_IN:
		case VE_OUT:
		case VE_DOWN:
		case VE_LEFT:
		case VE_RIGHT:
		case VE_UP:
		case VE_BOTTOM:
		case VE_CENTER:
		case VE_TOP:
			if (direction != VE_UNDEFINED)
			{
				sp.adderror(PE_VISUAL_DUPDIRECTION);
				return PS_ERROR;
			}
			direction = (Visual_effects)te->which;
			break;
		case VE_VERY:
		case VE_FAST:
		case VE_SLOW:
		case VE_NORMAL:
			if (speed == VE_VERY)
				if (te->which == VE_FAST)
					speed = VE_VFAST;
				else
					speed = VE_VSLOW;
			else
				speed = (Visual_effects)te->which;
			break;
		case VE_BLACK:
		case VE_CARD:
		case VE_GRAY:
		case VE_INVERSE:
		case VE_WHITE:
			image = (Visual_effects)te->which;
			break;
		}
	}
	
	// MW-2005-05-08: [[CoreImage]] We find ourselves here so we expect a sound parameter
	//   potentially followed by a list of parameters
	if (sp . skip_token(SP_VISUAL, TT_VISUAL, VE_SOUND) == PS_NORMAL)
	{
		if (sp . parseexp(True, False, &soundexp) != PS_NORMAL)
		{
			sp.adderror(PE_VISUAL_NOTVISUAL);
			return PS_ERROR;
		}
		
		if (sp . skip_token(SP_FACTOR, TT_BINOP, O_AND) != PS_NORMAL)
			return PS_NORMAL;
	}
		
	do
    {
        OXTAutoCustomPointer<char,OXTMemoryDeleteArray> t_key;
		OXTExpression *t_value = NULL;
		bool t_has_id = false;
	
        if (sp . next(type) == PS_NORMAL && type == ST_ID)
            OXTStringConvertToCString(sp . gettoken_stringref(), &t_key);
		
		if (sp . skip_token(SP_FACTOR, TT_PROPERTY, P_ID) == PS_NORMAL)
			t_has_id = true;
		
        if (t_key && sp . parseexp(True, False, &t_value) == PS_NORMAL)
		{
			KeyValue *t_kv;
			t_kv = new (nothrow) KeyValue;
            t_kv -> next = parameters;
            t_kv -> key = t_key.Release();
			t_kv -> value = t_value;
			t_kv -> has_id = t_has_id;
			parameters = t_kv;
		}
		else
		{
			sp.adderror(PE_VISUAL_BADPARAM);
		}
	}
	while(sp . skip_token(SP_FACTOR, TT_BINOP, O_AND) == PS_NORMAL);
	
	return PS_NORMAL;
}

void OXTVisualEffect::exec_ctxt(OXTExecContext &ctxt)
{
	OXTAutoStringRef t_name;
    if (!ctxt . EvalExprAsStringRef(nameexp, EE_VISUAL_BADEXP, &t_name))
        return;

    OXTAutoStringRef t_sound;
    if (!ctxt . EvalOptionalExprAsNullableStringRef(soundexp, EE_VISUAL_BADEXP, &t_sound))
        return;

    // Was previously setting the ScriptPoint to the content of EP after having evaluated nameexp
    OXTScriptPoint spt(ctxt . GetObject(), ctxt . GetHandlerList(), *t_name);
	{
		OXTErrorsLocked t_locked;
		// reset values so expression parsing can proceed
		OXTExpression *oldnameexp = nameexp;
		nameexp = NULL;
		Visual_effects olddirection = direction;
		direction = VE_UNDEFINED;
		Visual_effects oldspeed = speed;
		speed = VE_NORMAL;

		parse(spt); // get values from variable, don't worry about errors

		// restore values if not set in expression
		delete nameexp;
		nameexp = oldnameexp;
		if (direction == VE_UNDEFINED)
			direction = olddirection;
		if (speed == VE_NORMAL)
			speed = oldspeed;
	}

	OXTAutoArray<OXTInterfaceVisualEffectArgument> t_args_array;

	for(KeyValue *t_parameter = parameters; t_parameter != nil; t_parameter = t_parameter -> next)
	{
		OXTInterfaceVisualEffectArgument t_argument;
		OXTAutoStringRef t_value;
        if (!ctxt . EvalExprAsStringRef(t_parameter -> value, EE_VISUAL_BADEXP, &t_value))
            return;

		OXTAutoStringRef t_key;
		/* UNCHECKED */ OXTStringCreateWithCString(t_parameter -> key, &t_key);

		OXTInterfaceMakeVisualEffectArgument(ctxt, *t_value, *t_key, t_parameter -> has_id, t_argument);

		/* UNCHECKED */ t_args_array . Push(t_argument);
	}

    // AL-2014-08-14: [[ Bug 13176 ]] Pass in array Ptr rather than PtrRef
	OXTInterfaceVisualEffect t_effect;
	OXTInterfaceMakeVisualEffect(ctxt, *t_name, *t_sound, t_args_array . Ptr(), t_args_array . Size(), effect, direction, speed, image, t_effect);

	for (uindex_t i = 0; i < t_args_array . Size(); i++)
		OXTInterfaceVisualEffectArgumentFree(ctxt, t_args_array[i]);

	OXTInterfaceExecVisualEffect(ctxt, t_effect);

    OXTInterfaceVisualEffectFree(ctxt, t_effect);
}
