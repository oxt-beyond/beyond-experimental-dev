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

#include "globals.h"
#include "startup.h"
#include "diagnostics.h"
#include "exec-context.h"
#include "oxterror.h"
#include "object.h"
#include "uncaughterror.h"
#include "uidc.h"

////////////////////////////////////////////////////////////////////////////////

// "<engine>: Script execution error at line 2, column 1 in button "a"", and what
// was thrown, if a script has thrown something. p_object got the message
static void write_to_terminal(OXTObject *p_object)
{
	uint2 t_line, t_column;
	OXTeerror->geterrorloc(t_line, t_column);

	// The object that has the line in its script, which can be another
	OXTObject *t_owner = OXTeerror->geterrorowner();
	if (t_owner == nullptr)
		t_owner = p_object;
	OXTAutoValueRef t_name;
	if (!t_owner->names(P_NAME, &t_name))
		return;

	OXTAutoStringRef t_thrown;
	if (OXTeerror->isthrown() && !OXTeerror->isempty() && OXTeerror->copyasstringref(&t_thrown))
		OXTDiagnosticsWriteEngineLine("Script execution error at line %d, column %d in %@: %@",
		                             t_line, t_column, *t_name, *t_thrown);
	else
		OXTDiagnosticsWriteEngineLine("Script execution error at line %d, column %d in %@",
		                             t_line, t_column, *t_name);
}

void OXTUncaughtErrorOfScript(OXTObject *p_object, uint2 p_line, uint2 p_column)
{
	// (With windows it is the scriptParsingError that the IDE shows)
	if (OXTStartupHasUI() || OXTErrorsLocked::Any())
		return;

	OXTAutoValueRef t_name;
	if (p_object->names(P_NAME, &t_name))
		OXTDiagnosticsWriteEngineLine("Script parsing error at line %d, column %d in %@",
		                             p_line, p_column, *t_name);
}

void OXTUncaughtErrorOfMessage(OXTObject *p_object, bool p_sender_tells)
{
	// (The error stays, for a sender that tells of it too, or that fails because
	// of it and has more to say)
	if (!OXTStartupHasUI())
		write_to_terminal(p_object);
	else if (!p_sender_tells)
		OXTUncaughtErrorSendDialog(p_object);
}

void OXTUncaughtErrorOfPendingMessage(OXTObject *p_object, OXTNameRef p_message)
{
	// An error in an errorDialog handler is told to nobody, or that would never
	// end
	if (OXTNameIsEqualToCaseless(p_message, OXTM_error_dialog))
		OXTUncaughtErrorForget();
	else
		OXTUncaughtErrorSendDialog(p_object);
}

void OXTUncaughtErrorOfRepeatedMessage(OXTObject *p_object)
{
	if (!OXTeerror->isclear())
		OXTUncaughtErrorSendDialog(p_object);
}

void OXTUncaughtErrorSendDialog(OXTObject *p_object)
{
	OXTUncaughtErrorLeaves(p_object);

	OXTAutoStringRef t_perror;
	if (!OXTperror->isempty())
	{
		OXTExecContext ctxt(p_object, nil, nil);
		OXTAutoStringRef t_id;
		OXTErrorsGetObject()->getstringprop(ctxt, 0, P_LONG_ID, False, &t_id);
		OXTperror->add(PE_OBJECT_NAME, 0, 0, *t_id);
		OXTMust(OXTperror->copyasstringref(&t_perror));
		OXTperror->clear();
	}

	OXTAutoStringRef t_eerror;
	OXTMust(OXTeerror->copyasstringref(&t_eerror));
	OXTObject *t_receiver = OXTErrorDialogsGetReceiver();
	if (t_receiver == nil)
		t_receiver = OXTErrorsGetObject();
	OXTscreen->delaymessage(t_receiver, OXTM_error_dialog, *t_eerror, *t_perror);
	OXTeerror->clear();
	OXTErrorsSetObject(nil);
}

void OXTUncaughtErrorForget(void)
{
	OXTeerror->clear();
	OXTperror->clear();
}

void OXTUncaughtErrorLeaves(OXTObject *p_object)
{
	if (OXTErrorsGetObject() == nil)
		OXTErrorsSetObject(OXTObjectHandle(p_object));
}

////////////////////////////////////////////////////////////////////////////////
