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
#include "mcutility.h"

#include "exec-context.h"
#include "scriptresult.h"
#include "variable.h"

////////////////////////////////////////////////////////////////////////////////

// How the last handler has returned the result. Whatever else sets it leaves this as it
// is, unless it comes from an MCExecContext
enum MCExecResultMode
{
    kMCExecResultModeReturn,
    kMCExecResultModeReturnValue,
    kMCExecResultModeReturnError,
};

static MCVariable *s_result = nil;
static MCExecResultMode s_mode = kMCExecResultModeReturn;

////////////////////////////////////////////////////////////////////////////////

bool MCScriptResultInitialize(void)
{
	MCScriptResultFinalize();
	return MCVariable::createwithname(MCNAME("MCresult"), s_result);
}

void MCScriptResultFinalize(void)
{
	delete s_result;
	s_result = nil;
	s_mode = kMCExecResultModeReturn;
}

void MCScriptResultClear(void)
{
	s_result->clear();
}

void MCScriptResultSet(const MCString& p_text)
{
	s_result->copysvalue(p_text);
}

bool MCScriptResultSetValue(MCValueRef p_value)
{
	return s_result->setvalueref(p_value);
}

void MCScriptResultSetNumber(double p_number)
{
	s_result->setnvalue(p_number);
}

bool MCScriptResultIsClear(void)
{
	return s_result->isclear();
}

bool MCScriptResultIsEmpty(void)
{
	return s_result->isempty();
}

MCValueRef MCScriptResultGet(void)
{
	return s_result->getvalueref();
}

bool MCScriptResultCopy(MCValueRef& r_value)
{
	return s_result != nil && s_result->copyasvalueref(r_value);
}

MCVariable *MCScriptResultGetVariable(void)
{
	return s_result;
}

////////////////////////////////////////////////////////////////////////////////

void MCExecContext::SetTheResultToEmpty(void)
{
	s_result->clear();
	s_mode = kMCExecResultModeReturn;
}

void MCExecContext::SetTheResultToValue(MCValueRef p_value)
{
	s_result->setvalueref(p_value);
	s_mode = kMCExecResultModeReturn;
}

void MCExecContext::SetTheResultToStaticCString(const char *p_cstring)
{
	s_result->copysvalue(p_cstring);
	s_mode = kMCExecResultModeReturn;
}

void MCExecContext::SetTheResultToNumber(real64_t p_value)
{
	s_result->setnvalue(p_value);
	s_mode = kMCExecResultModeReturn;
}

void MCExecContext::GiveCStringToResult(char *p_cstring)
{
	s_result->grab(p_cstring, MCCStringLength(p_cstring));
	s_mode = kMCExecResultModeReturn;
}

void MCExecContext::SetTheResultToCString(const char *p_string)
{
	s_result->copysvalue(p_string);
	s_mode = kMCExecResultModeReturn;
}

void MCExecContext::SetTheResultToBool(bool p_bool)
{
	s_result->copysvalue(MCU_btos(p_bool));
	s_mode = kMCExecResultModeReturn;
}

void MCExecContext::SetTheReturnError(MCValueRef p_value)
{
	s_result->setvalueref(p_value);
	s_mode = kMCExecResultModeReturnError;
}

void MCExecContext::SetTheReturnValue(MCValueRef p_value)
{
	s_result->setvalueref(p_value);
	s_mode = kMCExecResultModeReturnValue;
}

////////////////////////////////////////////////////////////////////////////////

void MCScriptResultFinishCommand(MCExecContext& ctxt)
{
	if (s_mode == kMCExecResultModeReturnValue)
	{
		MCAutoValueRef t_value;
		if (!s_result->copyasvalueref(&t_value))
		{
			ctxt.Throw();
			return;
		}

		ctxt.SetItToValue(*t_value);
		ctxt.SetTheResultToEmpty();
	}
	else if (s_mode == kMCExecResultModeReturnError)
	{
		ctxt.SetItToEmpty();
		s_mode = kMCExecResultModeReturn;
	}
}

void MCScriptResultFinishFunction(MCExecContext& ctxt, MCExecValue& r_value)
{
	if (s_mode == kMCExecResultModeReturnError)
	{
		MCExecTypeSetValueRef(r_value, MCValueRetain(kMCEmptyString));
		s_mode = kMCExecResultModeReturn;
		return;
	}

	// OXT-Beyond: the compile step's call protocol (OXT_FAST_PATHS). A
	//   result that holds a number (see MCReturn::exec_ctxt) is the
	//   function's value as it is, where eval made a number value of it
	//   (MCNumberCreateWithReal), which is what the caller makes of it
	//   when it needs a value. Every other result goes through eval.
	double t_number;
	if (s_mode == kMCExecResultModeReturn && MCfastpaths && s_result->fetchdouble(t_number))
	{
		r_value . double_value = t_number;
		r_value . type = kMCExecValueTypeDouble;
		return;
	}

	if (!s_result->copyasvalueref(r_value . valueref_value))
	{
		ctxt.Throw();
		return;
	}
	r_value . type = kMCExecValueTypeValueRef;

	if (s_mode == kMCExecResultModeReturnValue)
		ctxt.SetTheResultToEmpty();
}

////////////////////////////////////////////////////////////////////////////////

MCScriptResultKeeper::MCScriptResultKeeper(void)
	: m_mode(s_mode)
{
	m_value . type = kMCExecValueTypeNone;
	if (s_result == nil)
		return;

	// (The value is set aside, not the variable: externals are given the result as the
	// variable it was when the first of them asked, MCExternalContextQuery)
	s_result->exchangevalue(m_value);
	s_mode = kMCExecResultModeReturn;
}

MCScriptResultKeeper::~MCScriptResultKeeper(void)
{
	if (s_result != nil)
	{
		s_result->exchangevalue(m_value);
		s_mode = static_cast<MCExecResultMode>(m_mode);
	}
	MCExecTypeRelease(m_value);
}

////////////////////////////////////////////////////////////////////////////////
