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

#include "exec.h"
#include "handler.h"
#include "hndlrlst.h"
#include "oxterror.h"
#include "messagepath.h"
#include "object.h"
#include "scriptresult.h"

#include "oxtstring.h"

////////////////////////////////////////////////////////////////////////////////

// Script that an object runs and that is not its own: statements, as "do" and "send" have them,
// and an expression

Exec_stat OXTObject::domess(OXTStringRef sptr, OXTParameter* p_args, bool p_ignore_errors, OXTStringRef *r_parse_errors)
{
	// What runs may delete the object
	OXTObjectKeeper t_keeper(this, OXTObjectKeeper::kIsFreed);

	OXTAutoStringRef t_temp_script;
	if (!OXTStringFormat(&t_temp_script, "on message\n%@\nend message\n", sptr))
		return ES_ERROR;
	
	OXTHandlerlist *handlist = new (nothrow) OXTHandlerlist;
	OXTMust(handlist != nullptr);
	// SMR 1947, suppress parsing errors, unless the caller wants them; then
	// they are collected on their own and the parse error list is restored.
	Parse_stat t_parse_stat;
	if (r_parse_errors != nil)
	{
		OXTAutoStringRef t_old_parse_errors;
		OXTMust(OXTperror->copyasstringref(&t_old_parse_errors));
		OXTperror->clear();
		t_parse_stat = handlist->parse(this, *t_temp_script);
		if (t_parse_stat != PS_NORMAL)
			OXTMust(OXTperror->copyasstringref(*r_parse_errors));
		OXTperror->copystringref(*t_old_parse_errors, False);
	}
	else
	{
		OXTErrorsLocked t_locked;
		t_parse_stat = handlist->parse(this, *t_temp_script);
	}
	if (t_parse_stat != PS_NORMAL)
	{
		delete handlist;
		return ES_ERROR;
	}
	OXTMessageTarget t_target(this);
	OXTHandler *hptr;
    handlist->findhandler(HT_MESSAGE, OXTM_message, hptr);

    OXTExecContext ctxt(this, handlist, hptr);
	Exec_stat stat;
	{
		OXTErrorDialogsLocked t_locked;
		stat = hptr->exec(ctxt, p_args);
	}
	delete handlist;
	if (stat == ES_NORMAL)
		return ES_NORMAL;
    else
    {
        if (p_ignore_errors)
            OXTeerror->clear(); // clear out bogus error messages
        return ES_ERROR;
    }
}

void OXTObject::eval(OXTExecContext &ctxt, OXTStringRef p_script, OXTValueRef &r_value)
{
	OXTAutoStringRef t_temp_script;
	if (!OXTStringFormat(&t_temp_script, "on eval\nreturn %@\nend eval\n", p_script))
	{
		ctxt . Throw();
		return;
	}
	
	OXTHandlerlist *handlist = new (nothrow) OXTHandlerlist;
	OXTMust(handlist != nullptr);
	if (handlist->parse(this, *t_temp_script) != PS_NORMAL)
	{
		r_value = OXTSTR("Error parsing expression\n");
		delete handlist;
		ctxt.Throw();
		return;
	}
	OXTMessageTarget t_target(this);
	OXTHandler *hptr;
	OXTHandler *oldhandler = ctxt.GetHandler();
	OXTHandlerlist *oldhlist = ctxt.GetHandlerList();
	handlist->findhandler(HT_MESSAGE, OXTM_eval, hptr);
	ctxt.SetHandlerList(handlist);
	ctxt.SetHandler(hptr);
	
    OXTObjectExecutionLock t_self_lock(this);
	{
		OXTErrorDialogsLocked t_locked;
		if (hptr->exec(ctxt, NULL) != ES_NORMAL)
		{
			r_value = OXTSTR("Error parsing expression\n");
			ctxt.Throw();
		}
		else
		{
			OXTScriptResultCopy(r_value);
		}
	}
	ctxt.SetHandlerList(oldhlist);
	ctxt.SetHandler(oldhandler);
	delete handlist;
}
