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
#include "ans.h"
#include "exec.h"
#include "uidc.h"

// "ask" on a phone and in a web page, which have a dialog for it. "answer" has one too, and what it
// gives a script is not the same on both: exec-dialog-android.cpp and em-exec-dialog.cpp

////////////////////////////////////////////////////////////////////////////////

void OXTDialogExecAskQuestion(OXTExecContext& ctxt, int p_type, OXTStringRef p_prompt, OXTStringRef p_answer, bool p_hint_answer, OXTStringRef p_title, bool p_as_sheet)
{
	OXTAutoStringRef t_result;
	if (OXTscreen -> popupaskdialog(AT_QUESTION, p_title, p_prompt, p_answer, p_hint_answer, &t_result))
	{
		ctxt . SetItToValue(*t_result);
		ctxt . SetTheResultToEmpty();
	}
	else
	{
		ctxt . SetItToEmpty();
		ctxt . SetTheResultToValue(OXTN_cancel);
	}
}

void OXTDialogExecAskPassword(OXTExecContext& ctxt, bool p_clear, OXTStringRef p_prompt, OXTStringRef p_answer, bool p_hint_answer, OXTStringRef p_title, bool p_as_sheet)
{
	OXTAutoStringRef t_result;
	if (OXTscreen -> popupaskdialog(AT_PASSWORD, p_title, p_prompt, p_answer, p_hint_answer, &t_result))
	{
		ctxt . SetItToValue(*t_result);
		ctxt . SetTheResultToEmpty();
	}
	else
	{
		ctxt . SetItToEmpty();
		ctxt . SetTheResultToValue(OXTN_cancel);
	}
}

////////////////////////////////////////////////////////////////////////////////
