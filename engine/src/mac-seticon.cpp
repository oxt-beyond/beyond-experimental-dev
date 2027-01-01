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
   Seth Morrow (2026) and Tom Perry (2026); its Git history and CHANGELOG.md
   say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "exec.h"
#include "scriptpt.h"
#include "express.h"
#include "statemnt.h"
#include "funcs.h"
#include "securemode.h"
#include "macicon.h"
#include "newobj.h"

// macSetIcon, the command and the function: gives a file or a folder another icon. Only the Mac has
// it (macicon.mm)

////////////////////////////////////////////////////////////////////////////////

class OXTMacSetIconCmd : public OXTStatement
{
	OXTExpression *m_icon_path;
	OXTExpression *m_file_path;
public:
	OXTMacSetIconCmd()
	{
		m_icon_path = m_file_path = NULL;
	}
	virtual ~OXTMacSetIconCmd();
	virtual Parse_stat parse(OXTScriptPoint &);
	virtual void exec_ctxt(OXTExecContext&);
};

class OXTMacSetIcon : public OXTFunction
{
	OXTExpression *m_icon_path;
	OXTExpression *m_file_path;
public:
	OXTMacSetIcon()
	{
		m_icon_path = m_file_path = NULL;
	}
	virtual ~OXTMacSetIcon();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

////////////////////////////////////////////////////////////////////////////////

static void OXTFilesEvalMacSetIcon(OXTExecContext& ctxt, OXTStringRef p_icon_path, OXTStringRef p_file_path, OXTStringRef& r_value)
{
	if (!OXTSecureModeCanAccessDisk())
	{
		ctxt.LegacyThrow(EE_DISK_NOPERM);
		return;
	}
	
	OXTAutoStringRef t_error;
	if (OXTS_macseticon(p_icon_path, p_file_path, &t_error))
	{
		if (*t_error != nil)
			ctxt.SetTheResultToValue(*t_error);
		else
			ctxt.SetTheResultToEmpty();
		r_value = (OXTStringRef)OXTValueRetain(kOXTEmptyString);
		return;
	}
	
	// OXTS_macseticon failed - report the error
	if (*t_error != nil)
		ctxt.SetTheResultToValue(*t_error);
	else
		ctxt.SetTheResultToCString("macSetIcon failed");
	
	r_value = (OXTStringRef)OXTValueRetain(kOXTEmptyString);
	ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

OXTMacSetIconCmd::~OXTMacSetIconCmd()
{
	delete m_icon_path;
	delete m_file_path;
}

Parse_stat OXTMacSetIconCmd::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	
	// Check for optional opening parenthesis (function-style syntax)
	bool t_has_paren = (sp.skip_token(SP_FACTOR, TT_LPAREN) == PS_NORMAL);
	
	// Parse first expression
	if (sp.parseexp(False, False, &m_icon_path) != PS_NORMAL)
	{
		sp.adderror(PE_MACSETICON_BADPARAM);
		return PS_ERROR;
	}
	
	// Expect comma separator
	Symbol_type type;
	if (sp.next(type) != PS_NORMAL || type != ST_SEP)
	{
		sp.adderror(PE_MACSETICON_BADPARAM);
		return PS_ERROR;
	}
	
	// Parse second expression
	if (sp.parseexp(False, False, &m_file_path) != PS_NORMAL)
	{
		sp.adderror(PE_MACSETICON_BADPARAM);
		return PS_ERROR;
	}
	
	// Check for optional closing parenthesis
	if (t_has_paren && sp.skip_token(SP_FACTOR, TT_RPAREN) != PS_NORMAL)
	{
		sp.adderror(PE_MACSETICON_BADPARAM);
		return PS_ERROR;
	}
	
	return PS_NORMAL;
}

void OXTMacSetIconCmd::exec_ctxt(OXTExecContext &ctxt)
{
	OXTAutoStringRef t_icon_path;
	if (!ctxt . EvalExprAsStringRef(m_icon_path, EE_MACSETICON_BADPARAM, &t_icon_path))
		return;
	
	OXTAutoStringRef t_file_path;
	if (!ctxt . EvalExprAsStringRef(m_file_path, EE_MACSETICON_BADPARAM, &t_file_path))
		return;
	
	OXTAutoStringRef t_result;
	OXTFilesEvalMacSetIcon(ctxt, *t_icon_path, *t_file_path, &t_result);
}

////////////////////////////////////////////////////////////////////////////////

OXTMacSetIcon::~OXTMacSetIcon()
{
	delete m_icon_path;
	delete m_file_path;
}

Parse_stat OXTMacSetIcon::parse(OXTScriptPoint &sp, Boolean the)
{
	if (get2params(sp, &m_icon_path, &m_file_path) != PS_NORMAL)
	{
		sp.adderror(PE_MACSETICON_BADPARAM);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTMacSetIcon::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
	OXTAutoStringRef t_icon_path;
	if (!ctxt . EvalExprAsStringRef(m_icon_path, EE_RESOURCES_BADPARAM, &t_icon_path))
		return;
	
	OXTAutoStringRef t_file_path;
	if (!ctxt . EvalExprAsStringRef(m_file_path, EE_RESOURCES_BADPARAM, &t_file_path))
		return;
	
	OXTFilesEvalMacSetIcon(ctxt, *t_icon_path, *t_file_path, r_value . stringref_value);
	r_value . type = kOXTExecValueTypeStringRef;
}

////////////////////////////////////////////////////////////////////////////////

OXTStatement *OXTNewMacSetIconCommand(void)
{
	return new OXTMacSetIconCmd;
}

OXTExpression *OXTNewMacSetIconFunction(void)
{
	return new OXTMacSetIcon;
}

////////////////////////////////////////////////////////////////////////////////
