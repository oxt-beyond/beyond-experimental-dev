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

#include "oxterror.h"
#include "scriptcontexts.h"
#include "scriptflow.h"
#include "globals.h"
#include "scriptresult.h"
#include "currentstacks.h"
#include "lockmessages.h"
#include "templateobjects.h"
#include "menustate.h"
#include "messagepath.h"
#include "engine-settings.h"
#include "callstack.h"
#include "scriptpt.h"
#include "mode.h"
#include "handler.h"
#include "osspec.h"
#include "uidc.h"
#include "license.h"
#include "nomemory.h"
#include "debug.h"
#include "param.h"
#include "property.h"
#include "hndlrlst.h"

#include "stack.h"
#include "card.h"

#include "exec.h"
#include "foundation-unicode.h"
#include "util.h"

#include "express.h"
#include "variable.h"
#include "chunk.h"
#include "securemode.h"
#include "dispatch.h"

#include "uuid.h"

#include "libscript/script.h"

#include "license.h"

#include <signal.h>

////////////////////////////////////////////////////////////////////////////////

void OXTEngineQuitAndExitHandlers(void)
{
	OXTEngineQuit();
	OXTExitToTop::SetAsked(true);
	OXTDebugger::LetGo();
}

////////////////////////////////////////////////////////////////////////////////

struct OXTEngineNumberFormat
{
	uint2 fw;
	uint2 trailing;
	uint2 force;
};

static void OXTEngineNumberFormatParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTEngineNumberFormat& r_output)
{
	OXTU_setnumberformat(p_input, r_output . fw, r_output . trailing, r_output . force);
}

static void OXTEngineNumberFormatFormat(OXTExecContext& ctxt, const OXTEngineNumberFormat& p_input, OXTStringRef& r_output)
{
	if (OXTU_getnumberformat(p_input . fw, p_input . trailing, p_input . force, r_output))
		return;

	ctxt . Throw();
}

static void OXTEngineNumberFormatFree(OXTExecContext& ctxt, OXTEngineNumberFormat& p_input)
{
}

static OXTExecCustomTypeInfo _kOXTEngineNumberFormatTypeInfo =
{
	"Engine.NumberFormat",
	sizeof(OXTEngineNumberFormat),
	(void *)OXTEngineNumberFormatParse,
	(void *)OXTEngineNumberFormatFormat,
	(void *)OXTEngineNumberFormatFree,
};

//////////

// AL-2014-10-29: [[ Bug 13704 ]] Security permissions set type should use bits rather than bit-shifted values
static OXTExecSetTypeElementInfo _kOXTEngineSecurityCategoriesElementInfo[] =
{
	{ "disk", kOXTSecureModeTypeDiskBit },
	{ "network", kOXTSecureModeTypeNetworkBit },
	{ "process", kOXTSecureModeTypeProcessBit },
	{ "registryRead", kOXTSecureModeTypeRegistryReadBit },
	{ "registryWrite", kOXTSecureModeTypeRegistryWriteBit },
	{ "printing", kOXTSecureModeTypePrintBit },	
	{ "privacy", kOXTSecureModeTypePrivacyBit },
	{ "applescript", kOXTSecureModeTypeApplescriptBit },
	{ "doalternate", kOXTSecureModeTypeDoalternateBit },
	{ "external", kOXTSecureModeTypeExternalBit },
    { "extension", kOXTSecureModeTypeExtensionBit },
};

static OXTExecSetTypeInfo _kOXTEngineSecurityCategoriesTypeInfo =
{
	"Engine.SecurityCategories",
	sizeof(_kOXTEngineSecurityCategoriesElementInfo) / sizeof(OXTExecSetTypeElementInfo),
	_kOXTEngineSecurityCategoriesElementInfo
};

////////////////////////////////////////////////////////////////////////////////

OXTExecCustomTypeInfo *kOXTEngineNumberFormatTypeInfo = &_kOXTEngineNumberFormatTypeInfo;
OXTExecSetTypeInfo *kOXTEngineSecurityCategoriesTypeInfo = &_kOXTEngineSecurityCategoriesTypeInfo;

////////////////////////////////////////////////////////////////////////////////

extern const LT command_table[];
extern const uint4 command_table_size;
extern const Cvalue *constant_table;
extern const uint4 constant_table_size;
extern const LT factor_table[];
extern const uint4 factor_table_size;

////////////////////////////////////////////////////////////////////////////////

void OXTEngineEvalVersion(OXTExecContext& ctxt, OXTNameRef& r_name)
{
	r_name = OXTValueRetain(OXTN_version_string);
}

void OXTEngineEvalBuildNumber(OXTExecContext& ctxt, integer_t& r_build_number)
{
	r_build_number = OXTbuildnumber;
}

////////////////////////////////////////////////////////////////////////////////

void OXTEngineEvalPlatform(OXTExecContext& ctxt, OXTNameRef& r_name)
{
    r_name = OXTValueRetain(OXTN_platform_string);
}

void OXTEngineEvalEnvironment(OXTExecContext& ctxt, OXTNameRef& r_name)
{
	r_name = OXTValueRetain(OXTModeGetEnvironment());
}

void OXTEngineEvalMachine(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	if (OXTS_getmachine(r_string))
		return;

	ctxt.Throw();
}

void OXTEngineEvalProcessor(OXTExecContext& ctxt, OXTStringRef& r_string)
{
    if (OXTS_getprocessor(r_string))
        return;
    
    ctxt.Throw();
}

void OXTEngineEvalSystemVersion(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	if (OXTS_getsystemversion(r_string))
		return;

	ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTEngineEvalCommandNames(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	bool t_success = true;

	OXTAutoListRef t_list;
	t_success = OXTListCreateMutable('\n', &t_list);

	for (uint32_t i = 0 ; t_success && i < command_table_size ; i++)
		if (command_table[i].type == TT_STATEMENT)
			t_success = OXTListAppendCString(*t_list, command_table[i].token);

	if (t_success)
		t_success = OXTListCopyAsString(*t_list, r_string);

	if (t_success)
		return;

	ctxt . Throw();
}

//////////

void OXTEngineEvalConstantNames(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	bool t_success = true;

	OXTAutoListRef t_list;
	t_success = OXTListCreateMutable('\n', &t_list);

	for (uint32_t i = 0 ; t_success && i < constant_table_size ; i++)
		t_success = OXTListAppendCString(*t_list, constant_table[i].token);

	if (t_success)
		t_success = OXTListCopyAsString(*t_list, r_string);

	if (t_success)
		return;

	ctxt . Throw();
}

//////////

void OXTEngineEvalFunctionNames(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	bool t_success = true;

	OXTAutoListRef t_list;
	t_success = OXTListCreateMutable('\n', &t_list);

	for (uint32_t i = 0 ; t_success && i < factor_table_size ; i++)
		if (factor_table[i].type == TT_FUNCTION)
			t_success = OXTListAppendCString(*t_list, factor_table[i].token);

	if (t_success)
		t_success = OXTListCopyAsString(*t_list, r_string);

	if (t_success)
		return;

	ctxt . Throw();
}

//////////

void OXTEngineEvalPropertyNames(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	bool t_success = true;

	OXTAutoListRef t_list;
	t_success = OXTListCreateMutable('\n', &t_list);

	for (uint32_t i = 0 ; t_success && i < factor_table_size ; i++)
		if (factor_table[i].type == TT_PROPERTY)
			t_success = OXTListAppendCString(*t_list, factor_table[i].token);

	if (t_success)
		t_success = OXTListCopyAsString(*t_list, r_string);

	if (t_success)
		return;

	ctxt . Throw();
}

//////////

void OXTEngineEvalGlobalNames(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTAutoListRef t_list;
	bool t_success = true;
	t_success = OXTListCreateMutable(',', &t_list);

	for (OXTVariable *v = OXTGlobalVariablesGetNewest(); t_success && v != nil; v = v->getnext())
        if (!v->isclear() || v->isarray())
			t_success = OXTListAppend(*t_list, v->getname());

	if (t_success && OXTListCopyAsString(*t_list, r_string))
		return;

	ctxt.Throw();
}

void OXTEngineEvalLocalNames(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	// MW-2013-11-15: [[ Bug 11277 ]] Server mode may call this outwith a handler.
	OXTAutoListRef t_list;
	if (ctxt.GetHandler() != nil)
	{
		if (ctxt.GetHandler()->getvarnames(false, &t_list) && OXTListCopyAsString(*t_list, r_string))
			return;
	}
	else
	{
		if (ctxt.GetHandlerList()->getlocalnames(&t_list) && OXTListCopyAsString(*t_list, r_string))
			return;
	}
	
	ctxt.Throw();
}

void OXTEngineEvalVariableNames(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	// MW-2013-11-15: [[ Bug 11277 ]] If no handler, then process the handler list
	//   (server script scope).
	OXTAutoListRef t_list;
	if (ctxt.GetHandler() != nil)
	{
		if (ctxt.GetHandler()->getvarnames(true, &t_list) && OXTListCopyAsString(*t_list, r_string))
			return;
	}
	else
	{
		OXTAutoListRef t_local_list, t_global_list;
		if (OXTListCreateMutable('\n', &t_list) &&
			ctxt.GetHandlerList()->getlocalnames(&t_local_list) &&
			OXTListAppend(*t_list, *t_local_list) &&
			ctxt.GetHandlerList()->getglobalnames(&t_global_list) &&
			OXTListAppend(*t_list, *t_global_list) &&
			OXTListCopyAsString(*t_list, r_string))
			return;
	}
	
	ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTEngineEvalParam(OXTExecContext& ctxt, integer_t p_index, OXTValueRef& r_value)
{
	// OXT-Beyond: without a handler there are none, as the paramCount says: param(1) is
	// empty then, as it is for any that was not given. In a server page it ended the engine.
	if (ctxt.GetHandler() == nil)
	{
		r_value = OXTValueRetain(kOXTEmptyString);
		return;
	}
	
    if (OXTValueCopy(ctxt.GetHandler()->getparam(p_index), r_value))
        return;
    
    ctxt.Throw();
}

void OXTEngineEvalParamCount(OXTExecContext& ctxt, integer_t& r_count)
{
	// MW-2013-11-15: [[ Bug 11277 ]] If we don't have a handler then 'the param'
    //   makes no sense so just return 0.
	if (ctxt.GetHandler() != nil)
		r_count = ctxt.GetHandler()->getnparams();
	else
        r_count = 0;
}

void OXTEngineEvalParams(OXTExecContext& ctxt, OXTStringRef& r_string)
{
    OXTAutoStringRef t_string;
    
    OXTHandler* t_handler = ctxt.GetHandler();
    
	// MW-2013-11-15: [[ Bug 11277 ]] If we don't have a handler then 'the params'
	//   makes no sense so just return empty.
	if (t_handler == nil)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return;
	}
	
    unichar_t t_space_char, t_quote_char, t_comma_char, t_open_bracket_char, t_close_bracket_char;
    t_space_char = ' ';
    t_quote_char = '\"';
    t_comma_char = ',';
    t_open_bracket_char = '(';
    t_close_bracket_char = ')';
    
    bool t_success = true;
    
    t_success = OXTStringCreateMutable(0, &t_string);

    if (t_success)
        t_success = OXTStringAppend(*t_string, OXTNameGetString(t_handler->getname())) &&
            OXTStringAppendChars(*t_string, (t_handler->gettype() == HT_FUNCTION) ? &t_open_bracket_char : &t_space_char, 1);
    
    uindex_t t_count = t_handler->getnparams();
    
    for (uinteger_t i = 1; t_success && i <= t_count; i++)
    {
        OXTAutoStringRef t_param_string;
        
        t_success = ctxt.ForceToString(t_handler->getparam(i), &t_param_string) &&
            OXTStringAppendChars(*t_string, &t_quote_char, 1) &&
            OXTStringAppend(*t_string, *t_param_string) &&
            OXTStringAppendChars(*t_string, &t_quote_char, 1);
        
        if (t_success && i < t_count)
            t_success = OXTStringAppendChars(*t_string, &t_comma_char, 1);
    }
    
    if (t_success && t_handler->gettype() == HT_FUNCTION)
        t_success = OXTStringAppendChars(*t_string, &t_close_bracket_char, 1);
    
    if (t_success)
        t_success = OXTStringCopy(*t_string, r_string);
    
    if (t_success)
        return;
    
    ctxt.Throw();
}

//////////

void OXTEngineEvalResult(OXTExecContext& ctxt, OXTValueRef& r_value)
{
    if (OXTValueCopy(OXTScriptResultGet(), r_value))
        return;
    
    ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

bool OXTEngineListObjectIds(OXTExecContext& ctxt, OXTObjectList *p_objects, OXTListRef& r_list)
{
	OXTAutoListRef t_list;
	if (!OXTListCreateMutable('\n', &t_list))
		return false;

	if (p_objects != nil)
	{
		OXTObjectList *t_obj_ptr = p_objects;
		do
		{
			if (!t_obj_ptr->getremoved())
			{
				OXTAutoValueRef t_id_string;
				if (!t_obj_ptr -> getobject() -> names(P_LONG_ID, &t_id_string))
					return false;
				if (!OXTListAppend(*t_list, *t_id_string))
					return false;
			}
			t_obj_ptr = t_obj_ptr->next();
		}
		while (t_obj_ptr != p_objects);
	}
	return OXTListCopy(*t_list, r_list);
}

////////////////////////////////////////////////////////////////////////////////

void OXTEngineEvalBackScripts(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTAutoListRef t_list;
	if (OXTEngineListObjectIds(ctxt, OXTMessagePathGetScripts(false), &t_list) &&
		OXTListCopyAsString(*t_list, r_string))
		return;

	ctxt.Throw();
}

void OXTEngineEvalFrontScripts(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTAutoListRef t_list;
	if (OXTEngineListObjectIds(ctxt, OXTMessagePathGetScripts(true), &t_list) &&
		OXTListCopyAsString(*t_list, r_string))
		return;

	ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTEngineEvalPendingMessages(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTAutoListRef t_list;
	if (OXTscreen->listmessages(ctxt, &t_list) && OXTListCopyAsString(*t_list, r_string))
		return;

	ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTEngineEvalInterrupt(OXTExecContext& ctxt, bool& r_bool)
{
	r_bool = OXTEngineIsInterrupted();
}

////////////////////////////////////////////////////////////////////////////////

void OXTEngineEvalMe(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTObject *t_target = ctxt.GetObject();
	if (t_target->gettype() == CT_FIELD || t_target->gettype() == CT_BUTTON)
		t_target->getstringprop(ctxt, 0, P_TEXT, False, r_string);
	else
		t_target->getstringprop(ctxt, 0, P_NAME, False, r_string);
}

//////////

void OXTEngineEvalTarget(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	if (!OXTMessagePathGetTarget())
		r_string = OXTValueRetain(kOXTEmptyString);
	else
		OXTMessagePathGetTarget() -> getstringprop(ctxt, OXTMessagePathGetTarget().getPart(), P_NAME, False, r_string);
}

void OXTEngineEvalTargetContents(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	if (!OXTMessagePathGetTarget())
		r_string = OXTValueRetain(kOXTEmptyString);
	else
		OXTMessagePathGetTarget() -> getstringprop(ctxt, OXTMessagePathGetTarget().getPart(), OXTMessagePathGetTarget() -> gettype() == CT_FIELD ? P_TEXT : P_NAME, False, r_string);
}

//////////

void OXTEngineEvalOwner(OXTExecContext& ctxt, OXTObjectPtr p_object, OXTStringRef& r_string)
{
	p_object . object ->getstringprop(ctxt, p_object . part_id, P_OWNER, False, r_string);
}

////////////////////////////////////////////////////////////////////////////////

void OXTEngineEvalScriptLimits(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	// OXT-Beyond: there are no limits on dynamic scripting (see license.h)
	r_string = OXTSTR("0,0,0,0");
}

////////////////////////////////////////////////////////////////////////////////

void OXTEngineEvalSysError(OXTExecContext& ctxt, uinteger_t& r_error)
{
	r_error = OXTS_getsyserror();
}

////////////////////////////////////////////////////////////////////////////////

void OXTEngineEvalValue(OXTExecContext& ctxt, OXTStringRef p_script, OXTValueRef& r_value)
{
	if (p_script == nil || OXTStringGetLength(p_script) == 0)
	{
		r_value = OXTValueRetain(kOXTEmptyString);
		return;
	}

    // SN-2015-06-03: [[ Bug 11277 ]] OXTHandler::eval refactored
    ctxt.eval(ctxt, p_script, r_value);

	if (ctxt.HasError())
		ctxt.LegacyThrow(EE_VALUE_ERROR, p_script);
}

void OXTEngineEvalValueWithObject(OXTExecContext& ctxt, OXTStringRef p_script, OXTObjectPtr p_object, OXTValueRef& r_value)
{
	if (OXTStringGetLength(p_script) == 0)
	{
		r_value = OXTValueRetain(kOXTEmptyString);
		return;
	}

	OXTExecContext t_ctxt(ctxt);

	t_ctxt.SetObject(p_object . object);
	t_ctxt.SetParentScript(nil, nil);

	p_object . object -> eval(t_ctxt, p_script, r_value);
	if (t_ctxt.HasError())
		ctxt.LegacyThrow(EE_VALUE_ERROR, p_script);
}

////////////////////////////////////////////////////////////////////////////////

void OXTEngineExecSet(OXTExecContext& ctxt, OXTProperty *p_target, OXTValueRef p_value)
{
    OXTExecValue t_value;
    t_value . valueref_value = OXTValueRetain(p_value);
    t_value . type = kOXTExecValueTypeValueRef;
	
    p_target -> set(ctxt, t_value);
    if (ctxt . HasError())
	{
		ctxt . LegacyThrow(EE_SET_BADSET);
		return;
	}
}

void OXTEngineExecPutOutput(OXTExecContext& ctxt, OXTStringRef p_value)
{
	if (!OXTS_put(ctxt, kOXTSPutOutput, p_value))
		ctxt . LegacyThrow(EE_PUT_CANTSETINTO);
}

void OXTEngineExecPutOutputUnicode(OXTExecContext& ctxt, OXTDataRef p_value)
{
	OXTAutoStringRef t_string;
	if (!OXTStringCreateWithChars((const unichar_t*)OXTDataGetBytePtr(p_value), OXTDataGetLength(p_value)/sizeof(unichar_t), &t_string)
		|| !OXTS_put(ctxt, kOXTSPutOutput, *t_string))
		ctxt . LegacyThrow(EE_PUT_CANTSETINTO);
}

// The element of an array that a chunk is a part of, where its keys have been worked out, or nil
// where the variable itself says where. (The variable is looked up again: a function since can have
// replaced the script whose variable it was)
static OXTContainer *OXTEngineGetElementOfVariable(OXTExecContext& ctxt, const OXTVariableChunkPtr& p_var)
{
	if (p_var . element != nil)
		p_var . variable -> refetch(ctxt, *p_var . element);
	return p_var . element;
}

// The whole text of a variable or an element, with the new part in it
static void OXTEngineSetTextOfVariable(OXTExecContext& ctxt, const OXTVariableChunkPtr& p_var, OXTValueRef p_text)
{
	OXTContainer *t_element = OXTEngineGetElementOfVariable(ctxt, p_var);
	if (t_element != nil)
		t_element -> set(ctxt, p_text, kOXTVariableSetInto);
	else
		p_var . variable -> set(ctxt, p_text, kOXTVariableSetInto);
}

// The new part alone
static void OXTEngineReplaceTextOfVariable(OXTExecContext& ctxt, const OXTVariableChunkPtr& p_var, OXTValueRef p_text)
{
	OXTRange t_range = OXTRangeMakeMinMax(p_var . mark . start, p_var . mark . finish);
	OXTContainer *t_element = OXTEngineGetElementOfVariable(ctxt, p_var);
	if (t_element != nil)
		t_element -> replace(ctxt, p_text, t_range);
	else
		p_var . variable -> replace(ctxt, p_text, t_range);
}

void OXTEngineExecPutIntoVariable(OXTExecContext& ctxt, OXTValueRef p_value, int p_where, OXTVariableChunkPtr p_var)
{	
	p_var . variable -> clearuql();
	
	if (p_var . chunk == CT_UNDEFINED)
	{
        // SN-2014-04-11 [[ FasterVariables ]] Now chosing from here the position where to add a string on a variable
		if (p_where == PT_INTO)
			p_var . variable -> set(ctxt, p_value, kOXTVariableSetInto);
		else if (p_where == PT_AFTER)
			p_var . variable -> set(ctxt, p_value, kOXTVariableSetAfter);
		else
			p_var . variable -> set(ctxt, p_value, kOXTVariableSetBefore);
	}
	else
    {
        if (p_where == PT_BEFORE)
            p_var . mark . finish = p_var . mark . start;
        else if (p_where == PT_AFTER)
            p_var . mark . start = p_var . mark . finish;
        
        // AL-2014-06-12: [[ Bug 12195 ]] If either the mark or the value is non-data, then convert to string.
        //  Otherwise we get data loss for 'put <unicode string> after byte <n> of tVar'
        if (OXTValueGetTypeCode(p_var . mark . text) == kOXTValueTypeCodeData &&
            OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeData)
        {
            // SN-2014-09-03: [[ Bug 13314 ]] OXTMarkedText::changed updated to store the number of chars appended
            if (p_var . mark . changed != 0)
            {
                OXTAutoDataRef t_data;
                if (!OXTDataMutableCopyAndRelease((OXTDataRef)p_var . mark . text, &t_data))
                    return;
                
                if (!OXTDataReplace(*t_data, OXTRangeMakeMinMax(p_var . mark . start, p_var . mark . finish), (OXTDataRef)p_value))
                {
                    ctxt . Throw();
                    return;
                }
                OXTEngineSetTextOfVariable(ctxt, p_var, *t_data);
            }
            else
            {
                // AL-2014-11-12: [[ Bug 13987 ]] Release the mark here, so that eg 'put x into byte y of z'
                //  can take advantage of the fact that z has only one reference. Otherwise it requires a copy
                OXTValueRelease(p_var . mark . text);
                
                OXTEngineReplaceTextOfVariable(ctxt, p_var, p_value);
            }
        }
        else
        {
            OXTAutoStringRef t_value_string;
            if (!ctxt . ConvertToString(p_value, &t_value_string))
            {
                ctxt . Throw();
                return;
            }
            
            // AL-2015-04-01: [[ Bug 15139 ]] Make sure the mark text is the correct value type.
            OXTValueRef t_mark_text;
            if (!ctxt . ConvertToString(p_var . mark . text, (OXTStringRef &)t_mark_text))
            {
                ctxt . Throw();
                return;
            }

            // SN-2015-07-27: [[ Bug 15646 ]] OXTExecContext::ConvertToString
            //  already makes a copy. We want to make sure that p_var.mark.text
            //  has 0 reference when exiting this function, so p_var.mark.text
            //  must become t_mark_text, not get a copy of it.
            OXTValueRelease(p_var . mark . text);
            p_var . mark . text = t_mark_text;
            
            // SN-2014-09-03: [[ Bug 13314 ]] OXTMarkedText::changed updated to store the number of chars appended
            if (p_var . mark . changed != 0)
            {
                OXTAutoStringRef t_string;
                if (!OXTStringMutableCopyAndRelease((OXTStringRef)p_var . mark . text, &t_string))
                    return;
            
                if (!OXTStringReplace(*t_string, OXTRangeMakeMinMax(p_var . mark . start, p_var . mark . finish), *t_value_string))
                {
                    ctxt . Throw();
                    return;
                }
                OXTEngineSetTextOfVariable(ctxt, p_var, *t_string);
            }
            else
            {
                // AL-2014-11-12: [[ Bug 13987 ]] Release the mark here, so that eg 'put x into char y of z'
                //  can take advantage of the fact that z has only one reference. Otherwise it requires a copy
                OXTValueRelease(p_var . mark . text);
                
                OXTEngineReplaceTextOfVariable(ctxt, p_var, *t_value_string);
            }
        }
	}
}

void OXTEngineExecPutIntoVariable(OXTExecContext& ctxt, OXTExecValue p_value, int p_where, OXTVariableChunkPtr p_var)
{
	p_var . variable -> clearuql();
	
	if (p_var . chunk == CT_UNDEFINED)
	{
        // SN-2014-04-11 [[ FasterVariables ]] Now chosing from here the position where to add a string on a variable
		if (p_where == PT_INTO)
			p_var . variable -> give_value(ctxt, p_value, kOXTVariableSetInto);
		else if (p_where == PT_AFTER)
			p_var . variable -> give_value(ctxt, p_value, kOXTVariableSetAfter);
        else
            p_var . variable -> give_value(ctxt, p_value, kOXTVariableSetBefore);
	}
	else
    {
        if (OXTValueGetTypeCode(p_var . mark . text) == kOXTValueTypeCodeData &&
            OXTExecTypeIsValueRef(p_value.type) &&
            OXTValueGetTypeCode(p_value.valueref_value) == kOXTValueTypeCodeData)
        {
            // AL-2014-11-20: Make sure the incoming exec value is released.
            OXTAutoDataRef t_value_data;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeDataRef, &(&t_value_data));
            if (ctxt . HasError())
                return;
            
            OXTEngineExecPutIntoVariable(ctxt, *t_value_data, p_where, p_var);
            return;
        }
        
        OXTAutoStringRef t_value_string;
        OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeStringRef, &(&t_value_string));
        if (ctxt . HasError())
            return;
        
        OXTEngineExecPutIntoVariable(ctxt, *t_value_string, p_where, p_var);
    }
}

////////////////////////////////////////////////////////////////////////////////

void OXTEngineExecDo(OXTExecContext& ctxt, OXTStringRef p_script, int p_line, int p_pos)
{
	OXTScriptContextsEntry t_entry(ctxt, p_line, p_pos);

    // SN-2015-06-03: [[ Bug 11277 ]] OXTHandler::doscript refactored
    ctxt.doscript(ctxt, p_script, p_line, p_pos);
}

void OXTEngineExecDoInCaller(OXTExecContext& ctxt, OXTStringRef p_script, int p_line, int p_pos)
{
    OXTScriptContextsEntry t_entry(ctxt, p_line, p_pos);
    
    if (OXTScriptContexts::GetCount() < 2)
    {
        ctxt . LegacyThrow(EE_DO_NOCALLER);
        return;
    }
    
    OXTExecContext *caller = OXTScriptContexts::Get(OXTScriptContexts::GetCount() - 2);
    
    // SN-2015-06-03: [[ Bug 11277 ]] OXTHandler::doscript refactored
    caller -> doscript(*caller, p_script, p_line, p_pos);
}

////////////////////////////////////////////////////////////////////////////////

void OXTEngineExecQuit(OXTExecContext& ctxt, integer_t p_retcode)
{
// MW-2011-06-22: [[ SERVER ]] Don't send messages in server-mode.
#ifndef _SERVER
    if (OXTDefaultStackGet() != nil && !OXTDefaultStackGet()->getstate(CS_DELETE_STACK))
    {
        switch(OXTDefaultStackGet()->getcard()->message(OXTM_shut_down_request))
        {
            case ES_PASS:
            case ES_NOT_HANDLED:
                break;
            default:
                return;
        }
        // IM-2013-05-01: [[ BZ 10586 ]] remove #ifdefs so this message is sent
        // here on Android in the same place as (almost) everything else
        OXTDefaultStackGet()->getcard()->message(OXTM_shut_down);
    }
#endif

	OXTEngineSetExitStatus(p_retcode);
	OXTEngineQuitAndExitHandlers();
}
////////////////////////////////////////////////////////////////////////////////

void OXTEngineExecCancelMessage(OXTExecContext& ctxt, integer_t p_id)
{
	if (p_id != 0)
		OXTscreen->cancelmessageid(p_id);
}
////////////////////////////////////////////////////////////////////////////////

void OXTEngineExecInsertScriptOfObjectInto(OXTExecContext& ctxt, OXTObject *p_script, bool p_in_front)
{
	// OXT-Beyond: (a clip that has deleted the stack that it is in can still say this of
	// itself. An object is taken out of these lists when it is deleted, and not later)
	if (p_script->isdeleted() || !p_script->parsescript(True))
	{
		ctxt . LegacyThrow(EE_INSERT_BADTARGET);
		return;
	}
	OXTMessagePathInsertScript(p_script, p_in_front);
}

////////////////////////////////////////////////////////////////////////////////

void OXTEngineExecRemoveAllScriptsFrom(OXTExecContext& ctxt, bool p_in_front)
{
	OXTMessagePathRemoveAllScripts(p_in_front);
}

void OXTEngineExecRemoveScriptOfObjectFrom(OXTExecContext& ctxt, OXTObject *p_script, bool p_in_front)
{
	OXTMessagePathRemoveScript(p_script, p_in_front);
}

////////////////////////////////////////////////////////////////////////////////

void OXTEngineExecWaitFor(OXTExecContext& ctxt, double p_delay, int p_units, bool p_messages)
{
	OXTU_play();
	if (p_units == F_UNDEFINED)
	{
		if (OXTscreen->waitforscript(p_delay, p_messages, p_messages) || OXTEngineAreScriptsAborted())
			ctxt . LegacyThrow(EE_WAIT_ABORT);
		return;
	}

	switch (p_units)
	{
	case F_MILLISECS:
		p_delay /= 1000.0;
		break;
	case F_TICKS:
		p_delay /= 60.0;
		break;
	default:
		break;
	}

	if (OXTscreen->wait(p_delay, p_messages, False))
	{
		ctxt . LegacyThrow(EE_WAIT_ABORT);
		return;
	}

}

void OXTEngineExecWaitUntil(OXTExecContext& ctxt, OXTExpression *p_condition, bool p_messages)
{
	while(True)
	{
        bool t_stop;
		
		OXTU_play();

        if (!ctxt . EvalExprAsBool(p_condition, EE_WAIT_BADEXP, t_stop))
            return;

        if (t_stop == true)
			return;

		if (OXTscreen->waitforscript(WAIT_INTERVAL, p_messages, True))
		{
			ctxt . LegacyThrow(EE_WAIT_ABORT);
			return;
		}
	}
}

void OXTEngineExecWaitWhile(OXTExecContext& ctxt, OXTExpression *p_condition, bool p_messages)
{
	while(True)
	{
        bool t_continue;
		
		OXTU_play();
		
        if (!ctxt . EvalExprAsBool(p_condition, EE_WAIT_BADEXP, t_continue))
            return;

        if (t_continue == false)
			return;

		if (OXTscreen->waitforscript(WAIT_INTERVAL, p_messages, True))
		{
			ctxt . LegacyThrow(EE_WAIT_ABORT);
			return;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////

void OXTEngineExecDeleteVariable(OXTExecContext& ctxt, OXTVarref *p_target)
{
	if (!p_target->dofree(ctxt))
		ctxt . Throw();
}

void OXTEngineExecDeleteVariableChunks(OXTExecContext& ctxt, OXTVariableChunkPtr *p_chunks, uindex_t p_chunk_count)
{
	for(uindex_t i = 0; i < p_chunk_count; i++)
    {
        /*
        OXTAutoStringRef t_string;
        if (!ctxt . EvalExprAsMutableStringRef(p_chunks[i] . variable, EE_ENGINE_DELETE_BADVARCHUNK, &t_string))
            return;

        if (OXTStringReplace(*t_string, OXTRangeMakeMinMax(p_chunks[i] . mark . start, p_chunks[i] . mark . finish), kOXTEmptyString))
        {
            p_chunks[i] . variable -> set(ctxt, *t_string, kOXTVariableSetInto);
        } */
        // SN-2014-04-11 [[ FasterVariables ]] Deletiong of the content of a variable is now done without copying
        OXTRange t_range = OXTRangeMakeMinMax(p_chunks[i] . mark . start, p_chunks[i] . mark . finish);
        OXTContainer *t_element = OXTEngineGetElementOfVariable(ctxt, p_chunks[i]);
        if (t_element != nil)
            t_element -> deleterange(ctxt, t_range);
        else
            p_chunks[i] . variable -> deleterange(ctxt, t_range);
	}
}

///////////////////////////////////////////////////////////////////////////////

void OXTEngineExecStartUsingStack(OXTExecContext& ctxt, OXTStack *p_stack)
{
	OXTMessagePathStartUsing(p_stack);
	if (p_stack->message(OXTM_library_stack) != ES_ERROR)
		return;

	ctxt . Throw();
}

void OXTEngineExecStartUsingStackByName(OXTExecContext& ctxt, OXTStringRef p_name)
{
	OXTStack *sptr;
	if ((sptr = OXTDefaultStackGet()->findstackname_string(p_name)) == NULL)
    {
        ctxt . LegacyThrow(EE_START_BADTARGET);
        return;
    }
    
    // MW-2014-10-23: Throw a different error if the script won't compile.
    if (!sptr->parsescript(True))
    {
        ctxt . LegacyThrow(EE_START_WONTCOMPILE);
        return;
    }
    
	OXTEngineExecStartUsingStack(ctxt, sptr);
}

///////////////////////////////////////////////////////////////////////////////

void OXTEngineExecStopUsingStack(OXTExecContext& ctxt, OXTStack *p_stack)
{
	OXTMessagePathStopUsing(p_stack);
	p_stack->message(OXTM_release_stack);
}

void OXTEngineExecStopUsingStackByName(OXTExecContext& ctxt, OXTStringRef p_name)
{
	OXTStack *sptr;
	if ((sptr = OXTDefaultStackGet()->findstackname_string(p_name)) == NULL)
		{
			ctxt . LegacyThrow(EE_START_BADTARGET);
			return;
		}
	OXTEngineExecStopUsingStack(ctxt, sptr);
}
			        
///////////////////////////////////////////////////////////////////////////////

Exec_stat _OXTEngineExecDoDispatch(OXTExecContext &ctxt, int p_handler_type, OXTNameRef p_message, OXTObjectPtr *p_target, OXTParameter *p_parameters)
{
	if (OXTscreen -> abortkey())
	{
		ctxt . LegacyThrow(EE_HANDLER_ABORT);
		return ES_ERROR;
	}
	
	// Work out the target object
	OXTObjectPartHandle t_object;
	if (p_target != nil)
		t_object = *p_target;
	else
		t_object = ctxt . GetObjectPtr();
	
	// OXT-Beyond: no message comes to an object that is deleted. (A clip that
	//   has deleted the stack that it is in goes on with its handler, which can
	//   name it, or no object at all)
	if (!t_object.IsValid())
		return ES_NOT_HANDLED;
		
	// Fetch current default stack and target settings
	OXTDefaultStackBefore t_default_before;
	
	// Cache the current 'this stack' (used to see if we should switch back
	// the default stack).
	OXTStack *t_this_stack;
	t_this_stack = t_object -> getstack();
	
	// Retarget this stack and the target to be relative to the target object
	OXTDefaultStackSet(t_this_stack);
	OXTMessageTarget t_target(t_object);

	// MW-2012-10-30: [[ Bug 10478 ]] Turn off lockMessages before dispatch. It is
	//   as before when this is done.
	OXTMessagesUnlocked t_unlocked;
	
	// (while the message is handled, this script is the one that waits, and has called)
	OXTScriptCaller t_caller(ctxt);
	Exec_stat t_stat;
	OXTScriptContextsEntry t_entry(ctxt);

	// Dispatch the message
	t_stat = OXTMessagePathHandleInFront((Handler_type)p_handler_type, p_message, p_parameters);
	OXTMessagePathStart t_start(true);
	if (t_stat == ES_PASS || t_stat == ES_NOT_HANDLED)
    {
        switch(t_stat = t_object -> handle((Handler_type)p_handler_type, p_message, p_parameters, t_object.Get()))
        {
        case ES_ERROR:
            ctxt . LegacyThrow(EE_DISPATCH_BADCOMMAND, p_message);
            break;
        default:
            break;
        }
    }
	
	// Reset the default stack pointer and target - note that we use 'send'esque
	// semantics here. i.e. If the default stack has been changed, the change sticks.
	t_default_before.givebackfrom(t_this_stack);

	return t_stat;
}

void OXTEngineExecDispatch(OXTExecContext& ctxt, int p_handler_type, OXTNameRef p_message, OXTObjectPtr *p_target, OXTParameter *p_parameters)
{
	Exec_stat t_stat;
	t_stat = _OXTEngineExecDoDispatch(ctxt, p_handler_type, p_message, p_target, p_parameters);
	
	// Set 'it' appropriately
	switch(t_stat)
	{
	case ES_NOT_HANDLED:
	case ES_NOT_FOUND:
		ctxt . SetItToValue(OXTN_unhandled);
		break;
		
	case ES_PASS:
		ctxt . SetItToValue(OXTN_passed);
		break;
	
	case ES_EXIT_HANDLER:
	case ES_NORMAL:
		ctxt . SetItToValue(OXTN_handled);
	break;
	
	default:
		ctxt . SetItToValue(kOXTEmptyString);
	break;
	}
}

///////////////////////////////////////////////////////////////////////////////

// False if there is no memory for it. (The parameters that are made by then are there)
static bool OXTEngineSplitScriptIntoMessageAndParameters(OXTExecContext& ctxt, OXTStringRef p_script, OXTNameRef& r_message, OXTParameter*& r_params)
{
	OXTParameter *params = NULL;
	OXTParameter *tparam = NULL;
	
    uindex_t t_offset;
    t_offset = 0;
    
    uindex_t t_length;
    t_length = OXTStringGetLength(p_script);
    
	while (t_offset < t_length && !isspace(OXTStringGetCharAtIndex(p_script, t_offset)))
		t_offset++;
		
    OXTRange t_msg_range;
    t_msg_range = OXTRangeMake(0, t_offset);
    t_offset++;
    
	{
		OXTErrorsLocked t_locked;
        unichar_t t_char = '\0';
        uindex_t t_start_offset;
        t_start_offset = t_offset;

        OXTRange t_exp_range;

		while (t_offset <= t_length)
		{
            if (t_offset < t_length)
                t_char = OXTStringGetCharAtIndex(p_script, t_offset);

            if (t_offset == t_length || t_char == ',')
            {
                t_exp_range = OXTRangeMakeMinMax(t_start_offset, t_offset);

                OXTAutoStringRef t_expression;
                if (!OXTStringCopySubstring(p_script, t_exp_range, &t_expression))
                {
                    OXTNoMemoryTellScript();
                    t_expression = kOXTEmptyString;
                }

                // (A text can have any number of them)
                OXTParameter *newparam = OXTMemoryHasRoom() ? new (nothrow) OXTParameter : nullptr;
                if (newparam == nullptr)
                {
                    r_params = params;
                    return false;
                }

                // MW-2011-08-11: [[ Bug 9668 ]] Make sure we copy 'pdata' if we use it, since
                //   mptr (into which it points) only lasts as long as this method call.
                // SN-2015-06-03: [[ Bug 11277 ]] OXTHandler::eval_ctxt refactored
                OXTExecValue t_value;
                // OXT-Beyond: as text, with no literal arrays, so that a
                //   parameter such as [x] is the text it was
                ctxt . eval_ctxt(ctxt, *t_expression, t_value, true);
                if (!ctxt.HasError())
                    newparam->give_exec_argument(t_value);
                else
                    newparam->setvalueref_argument(*t_expression);

                // Not being able to evaluate the parameter doesn't cause an error at this stage
                ctxt.IgnoreLastError();

                if (tparam == NULL)
                    params = tparam = newparam;
                else
                {
                    tparam->setnext(newparam);
                    tparam = newparam;
                }
                t_start_offset = ++t_offset;
            }
            else if (t_char == '"')
            {
                while (t_offset < t_length && OXTStringGetCharAtIndex(p_script, ++t_offset) != '"')
                    ;
                // AL-2014-05-28: [[ Bug 12544 ]] Increment offset past closing quotation mark
                t_offset++;
            }
            else
                t_offset++;
		}
	}
	
    OXTAutoStringRef t_msg;
	r_params = params;
    return OXTStringCopySubstring(p_script, t_msg_range, &t_msg) && OXTNameCreate(*t_msg, r_message);
}

// OXT-Beyond: the same, for the object that gets the message. A function in the
//   text ("send "tell nextWord()" to button 1") can delete it: then nothing is
//   sent, and there is an error as when the object is not found.
// (A function of its own: OXT_NOT_DURING_CALLS)
static OXT_NOT_DURING_CALLS bool OXTEngineSplitScriptIntoMessageAndParametersFor(OXTExecContext& ctxt, OXTObject *p_object, OXTStringRef p_script, OXTNameRef& r_message, OXTParameter*& r_params)
{
	OXTObjectHandle t_there(p_object);
	bool t_success = OXTEngineSplitScriptIntoMessageAndParameters(ctxt, p_script, r_message, r_params);
	if (!t_success)
		ctxt . Throw();
	else if (ctxt . EnsureObjectIsThere(t_there, EE_SEND_BADTARGET))
		return true;

	while (r_params != NULL)
	{
		OXTParameter *t_param = r_params;
		r_params = r_params -> getnext();
		delete t_param;
	}
	return false;
}

static void OXTEngineSendOrCall(OXTExecContext& ctxt, OXTStringRef p_script, OXTObjectPtr *p_target, bool p_is_send)
{
	OXTObject *optr;
	if (p_target == nil)
		optr = ctxt . GetObject();
	else
		optr = p_target -> object;
	
	OXTNewAutoNameRef t_message;
	OXTParameter *t_params;
	if (!OXTEngineSplitScriptIntoMessageAndParametersFor(ctxt, optr, p_script, &t_message, t_params))
		return;
	
	OXTMessagesUnlocked t_unlocked;
	Exec_stat stat;
	OXTScriptContextsEntry t_entry(ctxt);
	if ((stat = optr->message(*t_message, t_params, p_is_send, True)) == ES_NOT_HANDLED)
	{
        // The message was not handled by the target object, so this is
        // just a bunch of script to be executed as if it were in a handler
        // in the target object (using domess).
        
		OXTHandler *t_handler;
		t_handler = optr -> findhandler(HT_MESSAGE, *t_message);
		if (t_handler != NULL && t_handler -> isprivate())
        {
			ctxt . LegacyThrow(EE_SEND_BADEXP, *t_message);
            goto cleanup;
        }

        // The 'split into message and parameters' function above is used
        // to ensure that all the parameters are evaluated in the current
        // context (not the target). Since domess just takes a string, we
        // convert the entire script back into a string with the params
        // having been evaluated. This means in particular that variables
        // containing arrays will not work here - they will be converted to
        // the empty string.
        
        OXTAutoListRef t_param_list;
        OXTMust(OXTListCreateMutable(',', &t_param_list));
        OXTParameter *t_param_ptr;
        t_param_ptr = t_params;
        
        bool t_has_params;
        t_has_params = t_params != nil;
        while (t_param_ptr != NULL)
        {
            OXTAutoValueRef t_value;
            OXTAutoStringRef t_value_string;
            
            if (!t_param_ptr->eval_argument(ctxt, &t_value) ||
                !ctxt . ConvertToString(*t_value, &t_value_string) ||
                !OXTListAppend(*t_param_list, *t_value_string))
                goto cleanup;

            t_param_ptr = t_param_ptr -> getnext();
        }
        
        OXTAutoStringRef tptr;
        if (t_has_params)
        {
            OXTAutoStringRef t_params_string;
            if (!OXTListCopyAsString(*t_param_list, &t_params_string) ||
                !OXTStringCreateWithStringsAndSeparator(&tptr, ' ',
                                                       OXTNameGetString(*t_message),
                                                       *t_params_string))
                goto cleanup;
        }
        else
            tptr = OXTNameGetString(*t_message);
        
        if (optr->domess(*tptr, nil, false) == ES_ERROR)
            ctxt . Throw();
	}
	else if (stat == ES_ERROR)
		ctxt . LegacyThrow(EE_SEND_BADEXP, *t_message);

cleanup:
    while (t_params != NULL)
	{
		OXTParameter *tmp = t_params;
		t_params = t_params->getnext();
		delete tmp;
	}
}

void OXTEngineExecSend(OXTExecContext& ctxt, OXTStringRef p_script, OXTObjectPtr *p_target)
{
	OXTEngineSendOrCall(ctxt, p_script, p_target, true);
}

void OXTEngineExecCall(OXTExecContext& ctxt, OXTStringRef p_script, OXTObjectPtr *p_target)
{
	OXTEngineSendOrCall(ctxt, p_script, p_target, false);
}

void OXTEngineExecSendScript(OXTExecContext& ctxt, OXTStringRef p_script, OXTObjectPtr *p_target)
{
    OXTObject *optr;
    if (p_target == nil)
        optr = ctxt . GetObject();
    else
        optr = p_target -> object;
    
    OXTMessagesUnlocked t_unlocked;

    OXTScriptContextsEntry t_entry(ctxt);
    
    if (optr->domess(p_script, nil, false) == ES_ERROR)
        ctxt . Throw();
}

void OXTEngineExecSendInTime(OXTExecContext& ctxt, OXTStringRef p_script, OXTObjectPtr p_target, double p_delay, int p_units)
{
	OXTNewAutoNameRef t_message;
	OXTParameter *t_params;
	if (!OXTEngineSplitScriptIntoMessageAndParametersFor(ctxt, p_target . object, p_script, &t_message, t_params))
		return;

	switch (p_units)
	{
	case F_MILLISECS:
		p_delay /= 1000.0;
		break;
	case F_TICKS:
		p_delay /= 60.0;
		break;
	default:
		break;
	}
    
    // AL-2014-07-22: [[ Bug 12846 ]] Copy bugfix to refactored code
    // MW-2014-05-28: [[ Bug 12463 ]] If we cannot add the pending message, then throw an
    //   error.
	if (OXTscreen->addusermessage(p_target . object, *t_message, OXTscreen->clocktime() + p_delay, t_params))
        return;
    
    ctxt . LegacyThrow(EE_SEND_TOOMANYPENDING, *t_message);
}

///////////////////////////////////////////////////////////////////////////////

void OXTEngineExecLockErrors(OXTExecContext& ctxt)
{
	OXTErrorDialogsSetLocked(true);
	OXTErrorDialogsSetReceiver(OXTObjectHandle(ctxt . GetObject()));
}

void OXTEngineExecLockMessages(OXTExecContext& ctxt)
{
	OXTMessagesSetLocked(true);
}

void OXTEngineExecUnlockErrors(OXTExecContext& ctxt)
{
	OXTErrorDialogsSetLocked(false);
}

void OXTEngineExecUnlockMessages(OXTExecContext& ctxt)
{
	OXTMessagesSetLocked(false);
}

///////////////////////////////////////////////////////////////////////////////

void OXTEngineGetCaseSensitive(OXTExecContext& ctxt, bool& r_value)
{
	r_value = ctxt . GetCaseSensitive();
}

void OXTEngineSetCaseSensitive(OXTExecContext& ctxt, bool p_value)
{
	ctxt . SetCaseSensitive(p_value);
}

void OXTEngineGetFormSensitive(OXTExecContext& ctxt, bool& r_value)
{
    r_value = ctxt . GetFormSensitive();
}

void OXTEngineSetFormSensitive(OXTExecContext& ctxt, bool p_value)
{
    ctxt . SetFormSensitive(p_value);
}

///////////////////////////////////////////////////////////////////////////////

void OXTEngineSetCenturyCutOff(OXTExecContext& ctxt, integer_t p_value)
{
	ctxt . SetCutOff(p_value);
}

void OXTEngineGetCenturyCutOff(OXTExecContext& ctxt, integer_t& r_value)
{
	r_value = ctxt . GetCutOff();
}

void OXTEngineSetConvertOctals(OXTExecContext& ctxt, bool p_value)
{
	ctxt . SetConvertOctals(p_value);
}

void OXTEngineGetConvertOctals(OXTExecContext& ctxt, bool& r_value)
{
	r_value = ctxt . GetConvertOctals();
}

// OXT-Beyond: the legacyCharBreaks, false by default. The chars of text are
// Unicode's extended grapheme clusters: a ZWJ emoji sequence (a family, a
// rainbow flag) is one char, and regional indicators pair into flags two
// by two. LiveCode's rules made a ZWJ sequence several chars and any run of
// flags one char (neville, openxtalk.org p=27557); true brings them back,
// for every chunk, count, offset and field cursor of the whole engine
// (libfoundation's OXTUnicodeSetLegacyGraphemeBreaks).
void OXTEngineGetLegacyCharBreaks(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTUnicodeGetLegacyGraphemeBreaks();
}

void OXTEngineSetLegacyCharBreaks(OXTExecContext& ctxt, bool p_value)
{
	OXTUnicodeSetLegacyGraphemeBreaks(p_value);
}

void OXTEngineSetItemDelimiter(OXTExecContext& ctxt, OXTStringRef p_value)
{
	ctxt . SetItemDelimiter(p_value);
}

void OXTEngineGetItemDelimiter(OXTExecContext& ctxt, OXTStringRef& r_value)
{
	r_value = OXTValueRetain(ctxt . GetItemDelimiter());
}

void OXTEngineSetLineDelimiter(OXTExecContext& ctxt, OXTStringRef p_value)
{
	ctxt . SetLineDelimiter(p_value);
}

void OXTEngineGetLineDelimiter(OXTExecContext& ctxt, OXTStringRef& r_value)
{
	r_value = OXTValueRetain(ctxt . GetLineDelimiter());
}

void OXTEngineSetColumnDelimiter(OXTExecContext& ctxt, OXTStringRef p_value)
{
	ctxt . SetColumnDelimiter(p_value);
}

void OXTEngineGetColumnDelimiter(OXTExecContext& ctxt, OXTStringRef& r_value)
{
	r_value = OXTValueRetain(ctxt . GetColumnDelimiter());
}

void OXTEngineSetRowDelimiter(OXTExecContext& ctxt, OXTStringRef p_value)
{
	ctxt . SetRowDelimiter(p_value);
}

void OXTEngineGetRowDelimiter(OXTExecContext& ctxt, OXTStringRef& r_value)
{
	r_value = OXTValueRetain(ctxt . GetRowDelimiter());
}

void OXTEngineSetWholeMatches(OXTExecContext& ctxt, bool p_value)
{
	ctxt . SetWholeMatches(p_value);
}

void OXTEngineGetWholeMatches(OXTExecContext& ctxt, bool& r_value)
{
	r_value = ctxt . GetWholeMatches();
}

// OXT-Beyond: the handler-local sequencesAsLists (OXTExecContext)
void OXTEngineSetSequencesAsLists(OXTExecContext& ctxt, bool p_value)
{
	ctxt . SetSequencesAsLists(p_value);
}

void OXTEngineGetSequencesAsLists(OXTExecContext& ctxt, bool& r_value)
{
	r_value = ctxt . GetSequencesAsLists();
}

void OXTEngineSetUseSystemDate(OXTExecContext& ctxt, bool p_value)
{
	ctxt . SetUseSystemDate(p_value);
}

void OXTEngineGetUseSystemDate(OXTExecContext& ctxt, bool& r_value)
{
	r_value = ctxt . GetUseSystemDate();
}

void OXTEngineSetUseUnicode(OXTExecContext& ctxt, bool p_value)
{
	ctxt . SetUseUnicode(p_value);
}

void OXTEngineGetUseUnicode(OXTExecContext& ctxt, bool& r_value)
{
	r_value = ctxt . GetUseUnicode();
}

void OXTEngineSetNumberFormat(OXTExecContext& ctxt, const OXTEngineNumberFormat& p_format)
{
	ctxt . SetNumberFormat(p_format . fw, p_format . trailing, p_format . force);
}

void OXTEngineGetNumberFormat(OXTExecContext& ctxt, OXTEngineNumberFormat& r_format)
{
	r_format . fw = ctxt . GetNumberFormatWidth();
	r_format . trailing = ctxt . GetNumberFormatTrailing();
	r_format . force = ctxt . GetNumberFormatForce();
}

///////////////////////////////////////////////////////////////////////////////

void OXTEngineGetScriptExecutionErrors(OXTExecContext& ctxt, OXTStringRef &r_value)
{
	if (OXTStringCreateWithCString(OXTexecutionerrors, r_value))
		return;

	ctxt . Throw();
}

void OXTEngineGetScriptParsingErrors(OXTExecContext& ctxt, OXTStringRef &r_value)
{
	if (OXTStringCreateWithCString(OXTparsingerrors, r_value))
		return;

	ctxt . Throw();
}

///////////////////////////////////////////////////////////////////////////////

void OXTEngineGetAllowInterrupts(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTEngineScriptSettings() . allow_interrupts;
}

void OXTEngineSetAllowInterrupts(OXTExecContext& ctxt, bool p_value)
{
	OXTEngineChangeAllowInterrupts(p_value);
}

void OXTEngineGetExplicitVariables(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTEngineScriptSettings() . explicit_variables;
}

void OXTEngineSetExplicitVariables(OXTExecContext& ctxt, bool p_value)
{
	OXTEngineChangeExplicitVariables(p_value);
}

void OXTEngineGetPreserveVariables(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTEngineScriptSettings() . preserve_variables;
}

void OXTEngineSetPreserveVariables(OXTExecContext& ctxt, bool p_value)
{
	OXTEngineChangePreserveVariables(p_value);
}

///////////////////////////////////////////////////////////////////////////////

void OXTEngineGetStackLimit(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = OXTCallStackGetNextSize();
}

void OXTEngineGetEffectiveStackLimit(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = OXTCallStackGetSize();
}

void OXTEngineSetStackLimit(OXTExecContext& ctxt, uinteger_t p_value)
{
	OXTCallStackSetNextSize(p_value);
}

///////////////////////////////////////////////////////////////////////////////

void OXTEngineGetSecureMode(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTSecureModeGetRemoved() == OXT_SECUREMODE_ALL;
}

void OXTEngineSetSecureMode(OXTExecContext& ctxt, bool p_value)
{
	OXTSecureModeRemoveAll();
}

void OXTEngineGetSecurityCategories(OXTExecContext& ctxt, intset_t& r_value)
{
	r_value = OXT_SECUREMODE_ALL;
}

void OXTEngineGetSecurityPermissions(OXTExecContext& ctxt, intset_t& r_value)
{
	r_value = ~OXTSecureModeGetRemoved();
}

void OXTEngineSetSecurityPermissions(OXTExecContext& ctxt, intset_t p_value)
{
	// MW-2013-11-05: [[ Bug 11114 ]] Reinstate ability to set the securityPermissions.
	OXTSecureModeRemove(~p_value);
}

///////////////////////////////////////////////////////////////////////////////

void OXTEngineGetRecursionLimit(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = OXTCallStackGetRecursionLimit();
}

void OXTEngineSetRecursionLimit(OXTExecContext& ctxt, uinteger_t p_value)
{
	char t_here;
	OXTCallStackSetRecursionLimit(p_value, &t_here);
}

///////////////////////////////////////////////////////////////////////////////

void OXTEngineGetAddress(OXTExecContext& ctxt, OXTStringRef &r_value)
{
	if (OXTS_getaddress(r_value))
		return;

	ctxt . Throw();
}

void OXTEngineGetStacksInUse(OXTExecContext& ctxt, OXTStringRef &r_value)
{
	bool t_success;
	
	OXTAutoListRef t_list;
	t_success = OXTListCreateMutable('\n', &t_list);

	uindex_t i;
	i = OXTMessagePathCountStacksInUse();
	while (i--)
	{
		if (t_success)
		{
			OXTAutoValueRef t_stack_name;
			OXTMessagePathGetStackInUse(i) -> names(P_SHORT_NAME, &t_stack_name);
			t_success = OXTListAppend(*t_list, *t_stack_name);
		}
	}
	
	if (t_success && OXTListCopyAsString(*t_list, r_value))
		return;

	ctxt . Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTEngineEvalOwnerAsObject(OXTExecContext& ctxt, OXTObjectPtr p_object, OXTObjectPtr& r_owner)
{
    if (!(p_object . object -> gettype() == CT_STACK && OXTdispatcher -> ismainstack(static_cast<OXTStack *>(p_object . object))))
    {
        r_owner . object = p_object . object -> getparent();
        // SN-2015-01-13: [[ Bug 14376 ]] Let's get the parid of the owner, as in pre-7.0
        r_owner . part_id  = p_object . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
}

void OXTEngineEvalTemplateAsObject(OXTExecContext& ctxt, uinteger_t p_template_type, OXTObjectPtr& r_object)
{
    OXTObject *t_object;
    t_object = nil;
    
    switch ((Dest_type) p_template_type)
    {
        case DT_STACK:
            t_object = (OXTObject *)OXTTemplatesGetStack();
            break;
        case DT_AUDIO_CLIP:
            t_object = (OXTObject *)OXTTemplatesGetAudioClip();
            break;
        case DT_VIDEO_CLIP:
            t_object = (OXTObject *)OXTTemplatesGetVideoClip();
            break;
        case DT_GROUP:
            t_object = (OXTObject *)OXTTemplatesGetGroup();
            break;
        case DT_CARD:
            t_object = (OXTObject *)OXTTemplatesGetCard();
            break;
        case DT_BUTTON:
            t_object = (OXTObject *)OXTTemplatesGetButton();
            break;
        case DT_FIELD:
            t_object = (OXTObject *)OXTTemplatesGetField();
            break;
        case DT_IMAGE:
            t_object = (OXTObject *)OXTTemplatesGetImage();
            break;
        case DT_SCROLLBAR:
            t_object = (OXTObject *)OXTTemplatesGetScrollbar();
            break;
        case DT_PLAYER:
            t_object = (OXTObject *)OXTTemplatesGetPlayer();
            break;
        case DT_GRAPHIC:
            t_object = (OXTObject *)OXTTemplatesGetGraphic();
            break;
        case DT_EPS:
            t_object = (OXTObject *)OXTTemplatesGetEPS();
            break;
        default:
            break;
    }
    
    if (t_object != nil)
    {
        r_object . object = t_object;
        r_object . part_id  = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
}

void OXTEngineEvalMenuObjectAsObject(OXTExecContext& ctxt, OXTObjectPtr& r_object)
{
    OXTObject *t_object;
    t_object = OXTMenusGetMenuObject();
    if (t_object != nil)
    {
        r_object . object = t_object;
        r_object . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
}

void OXTEngineEvalTargetAsObject(OXTExecContext& ctxt, OXTObjectPtr& r_object)
{
    if (OXTMessagePathGetTarget())
    {
        r_object = OXTMessagePathGetTarget().getObjectPtr();
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
}

void OXTEngineEvalErrorObjectAsObject(OXTExecContext& ctxt, OXTObjectPtr& r_object)
{
    OXTObject *t_object = OXTErrorsGetObject();
    if (t_object != nil)
    {
        r_object . object = t_object;
        r_object . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
}

void OXTEngineMarkVariable(OXTExecContext& ctxt, OXTExpression *p_variable, bool p_data, OXTMarkedText& r_mark)
{
    if (p_variable == nil)
	{
		ctxt . LegacyThrow(EE_CHUNK_BADCONTAINER);
		return;
	}
    // AL-2014-09-10: [[ Bug 13400 ]] Keep marked strings the correct type where possible
    if (p_data)
    {
        if (!ctxt . EvalExprAsDataRef(p_variable, EE_CHUNK_SETCANTGETDEST, (OXTDataRef&)r_mark . text))
            return;
        r_mark . start = 0;
        r_mark . finish = OXTDataGetLength((OXTDataRef)r_mark . text);
    }
    else
    {
        if (!ctxt . EvalExprAsStringRef(p_variable, EE_CHUNK_SETCANTGETDEST, (OXTStringRef&)r_mark . text))
            return;
        r_mark . start = 0;
        r_mark . finish = OXTStringGetLength((OXTStringRef)r_mark . text);
    }
}

///////////////////////////////////////////////////////////////////////////////

static bool OXTEngineUuidToStringRef(OXTUuid p_uuid, OXTStringRef& r_string)
{
    // Convert the uuid to a string.
	char t_uuid_buffer[kOXTUuidCStringLength];
	OXTUuidToCString(p_uuid, t_uuid_buffer);
    
    return OXTStringCreateWithNativeChars((const char_t *)t_uuid_buffer, kOXTUuidCStringLength - 1, r_string);
}

void OXTEngineEvalRandomUuid(OXTExecContext& ctxt, OXTStringRef& r_uuid)
{
    OXTUuid t_uuid;
    if (!OXTUuidGenerateRandom(t_uuid))
    {
        ctxt . LegacyThrow(EE_UUID_NORANDOMNESS);
        return;
    }
    
    if (OXTEngineUuidToStringRef(t_uuid, r_uuid))
        return;
    
    ctxt . Throw();
}

void OXTEngineDoEvalUuid(OXTExecContext& ctxt, OXTStringRef p_namespace_id, OXTStringRef p_name, bool p_is_md5, OXTStringRef& r_uuid)
{
    OXTUuid t_namespace, t_uuid;
    // Attempt to convert it to a uuid.
    OXTAutoMallocPointer<char> t_namespace_id;
    if (!OXTStringConvertToCString(p_namespace_id, &t_namespace_id))
    {
        ctxt . Throw();
        return;
    }
    
    if (!OXTUuidFromCString(*t_namespace_id, t_namespace))
    {
        ctxt . LegacyThrow(EE_UUID_NAMESPACENOTAUUID);
        return;
    }
    
    if ((p_is_md5 ? OXTUuidGenerateMD5(t_namespace, p_name, t_uuid) :
                    OXTUuidGenerateSHA1(t_namespace, p_name, t_uuid)) &&
        OXTEngineUuidToStringRef(t_uuid, r_uuid))
        return;
    
    ctxt . Throw();
}

void OXTEngineEvalMD5Uuid(OXTExecContext& ctxt, OXTStringRef p_namespace_id, OXTStringRef p_name, OXTStringRef& r_uuid)
{
    OXTEngineDoEvalUuid(ctxt, p_namespace_id, p_name, true, r_uuid);
}

void OXTEngineEvalSHA1Uuid(OXTExecContext& ctxt, OXTStringRef p_namespace_id, OXTStringRef p_name, OXTStringRef& r_uuid)
{
    OXTEngineDoEvalUuid(ctxt, p_namespace_id, p_name, false, r_uuid);
}

void OXTEngineGetEditionType(OXTExecContext& ctxt, OXTStringRef& r_edition)
{
    if (!OXTStringFromLicenseClass(OXTlicenseparameters.license_class,
                                     true,
                                     r_edition))
    {
        ctxt . Throw();
    }
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: the command that started the engine, which scripts read and
// nothing changes from the engine's start to its end
static OXTStringRef s_command_name = nil;
static OXTArrayRef s_command_arguments = nil;

bool OXTEngineOpenCommandLine(int argc, OXTStringRef argv[])
{
	s_command_name = nil;
	s_command_arguments = nil;
	if (!OXTModeHasCommandLineArguments())
	{
		s_command_name = OXTValueRetain(kOXTEmptyString);
		s_command_arguments = OXTValueRetain(kOXTEmptyArray);
		return true;
	}

	s_command_name = OXTValueRetain(argv[0]);
	if (!OXTArrayCreateMutable(s_command_arguments))
		return false;

	// We build a 1-based numeric array.
	for (index_t i = 1; i < argc; i++)
		if (!OXTArrayStoreValueAtIndex(s_command_arguments, i, argv[i]))
			return false;

	return true;
}

void OXTEngineCloseCommandLine(void)
{
	OXTValueRelease(s_command_name);
	s_command_name = nil;
	OXTValueRelease(s_command_arguments);
	s_command_arguments = nil;
}

void OXTEngineEvalCommandName(OXTExecContext& ctxt, OXTStringRef& r_result)
{
    if (s_command_name != nullptr)
        r_result = OXTValueRetain(s_command_name);
    else
        r_result = OXTValueRetain(kOXTEmptyString);
}

void OXTEngineEvalCommandArguments(OXTExecContext& ctxt, OXTArrayRef& r_result)
{
    r_result = OXTValueRetain(s_command_arguments);
}

void OXTEngineEvalCommandArgumentAtIndex(OXTExecContext& ctxt, uinteger_t t_index, OXTStringRef& r_result)
{
    if (t_index == 0)
    {
        ctxt . LegacyThrow(EE_COMMANDARGUMENTS_BADPARAM);
        return;
    }
    
    OXTStringRef t_result = nullptr;
    // If the index > argument count then we return empty
    if (!OXTArrayFetchValueAtIndex(s_command_arguments, t_index, (OXTValueRef&)t_result))
        t_result = kOXTEmptyString;

    r_result = OXTValueRetain(t_result);
}

////////////////////////////////////////////////////////////////////////////////

void OXTEngineGetRevLibraryMappingByKey(OXTExecContext& ctxt, OXTNameRef p_library, OXTStringRef& r_mapping)
{
    OXTArrayRef t_mappings = OXTdispatcher->getlibrarymappings();
    
    OXTStringRef t_value = nullptr;
    // m_library_mapping only stores strings (function above)
    if (!OXTArrayFetchValue(t_mappings, false, p_library, (OXTValueRef&)t_value) ||
        OXTStringIsEmpty(t_value))
    {
        ctxt . LegacyThrow(EE_BAD_LIBRARY_MAPPING);
        return;
    }
    
    r_mapping = OXTValueRetain(t_value);
}

void OXTEngineSetRevLibraryMappingByKey(OXTExecContext& ctxt, OXTNameRef p_library, OXTStringRef p_mapping)
{
    OXTArrayRef t_mappings = OXTdispatcher->getlibrarymappings();
    if (!OXTArrayStoreValue(t_mappings, false, p_library, p_mapping))
    {
        ctxt . LegacyThrow(EE_BAD_LIBRARY_MAPPING);
        return;
    }
}

