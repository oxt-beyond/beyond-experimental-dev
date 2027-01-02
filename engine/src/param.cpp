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
#include "parsedef.h"
#include "filedefs.h"

#include "scriptpt.h"

#include "param.h"

Parse_stat OXTParameter::parse(OXTScriptPoint &sp)
{
	line = sp.getline();
	pos = sp.getpos();
	if (sp.parseexp(False, False, &exp) != PS_NORMAL)
	{
		sp.adderror(PE_PARAM_BADEXP, line, pos);
		return PS_ERROR;
	}
	return PS_NORMAL;
}
/////////

void OXTParameter::setvalueref_argument(OXTValueRef p_value)
{
	OXTValueRef t_value;
	t_value = OXTValueRetain(p_value);

	OXTExecTypeRelease(value);
    OXTExecTypeSetValueRef(value, t_value);
}

void OXTParameter::give_exec_argument(OXTExecValue p_value)
{
    if (OXTExecTypeIsValueRef(p_value . type))
    {
        setvalueref_argument(p_value . valueref_value);
        // SN-2014-07-09: [[ MemoryLeak ]] give_exec_argument should give the ExecValue, not copy it
        OXTExecTypeRelease(p_value);
    }
    else
    {
        OXTExecTypeRelease(value);
        value = p_value;
    }
}

// Converts the exec value to a valueref
OXTValueRef OXTParameter::getvalueref_argument(void)
{
    OXTExecContext ctxt(nil, nil, nil);
    OXTExecTypeConvertAndReleaseAlways(ctxt, value . type, &value, kOXTExecValueTypeValueRef, &value);
    
	return value . valueref_value;
}

void OXTParameter::setn_argument(real8 p_number)
{
    OXTExecTypeRelease(value);
    value . type  = kOXTExecValueTypeDouble;
    value . double_value = p_number;
}

void OXTParameter::clear_argument(void)
{
    container = nil;
	OXTExecTypeRelease(value);
}

////////

bool OXTParameter::eval(OXTExecContext &ctxt, OXTValueRef &r_value)
{
    if (exp != nullptr)
    {
        if (!ctxt . EvalOptionalExprAsValueRef(exp, (OXTValueRef)kOXTEmptyString, EE_PARAM_BADEXP, r_value))
        {
            return false;
        }
    }
    else
    {
        r_value = OXTValueRetain(kOXTEmptyString);
    }
    return true;
}

bool OXTParameter::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    if (exp != nil)
    {
        if (!ctxt . EvaluateExpression(exp, EE_PARAM_BADEXP, r_value))
        {
            return false;
        }
    }
    else
    {
        OXTExecTypeSetValueRef(r_value, OXTValueRetain(kOXTEmptyString));
    }
    return true;
}

bool OXTParameter::evalcontainer(OXTExecContext &ctxt, OXTContainer& r_container)
{
    if (exp == NULL)
        return false;

    return exp -> evalcontainer(ctxt, r_container);
}

bool OXTParameter::eval_argument(OXTExecContext &ctxt, OXTValueRef &r_value)
{
    // AL-2014-08-28: [[ ArrayElementRefParams ]] OXTParameter argument can now be a container
    if (container != nil)
        return container -> eval(ctxt, r_value);
    
    if (value . type == kOXTExecValueTypeNone)
        return r_value = OXTValueRetain(kOXTEmptyString), true;

    OXTValueRef t_value;
    if (OXTExecTypeIsValueRef(value . type))
    {
        if (!OXTValueCopy(value . valueref_value, t_value))
            return false;
    }
    else
    {
        OXTExecTypeConvertToValueRefAndReleaseAlways(ctxt, value . type, &value, t_value);
    }
    

    r_value = t_value;
    return true;
}

bool OXTParameter::eval_argument_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    if (container != nil)
        return container -> eval_ctxt(ctxt, r_value);
    
    return OXTExecTypeCopy(value, r_value);
}

OXTContainer *OXTParameter::eval_argument_container(void)
{
	return container;
}

unsigned OXTParameter::count_containers(void)
{
    /* Loop through the parameter list (starting at this node) and count the
     * number of parameters with expressions which have a root variable - these
     * require containers when being passed to handlers. */
    unsigned t_count = 0;
    for(OXTParameter *t_param = this; t_param != nullptr; t_param = t_param->next)
    {
        if (t_param->exp == nullptr)
        {
            continue;
        }
        
        if (t_param->exp->getrootvarref() != nullptr)
        {
            t_count += 1;
        }
    }
    return t_count;
}

/////////

void OXTParameter::set_argument(OXTExecContext& ctxt, OXTValueRef p_value)
{
    OXTValueRef t_new_value;
    t_new_value = OXTValueRetain(p_value);
    OXTExecTypeRelease(value);
    OXTExecTypeSetValueRef(value, t_new_value);
}

void OXTParameter::set_argument_container(OXTContainer* p_container)
{
	container = p_container;
}

/////////

void OXTEngineFreeScriptParameters(OXTParameter *p_params)
{
	while (p_params != nil)
	{
		OXTParameter *t_param;
		t_param = p_params;
		p_params = p_params -> getnext();
		delete t_param;
	}
}

////////////////////////////////////////////////////////////////////////////////
