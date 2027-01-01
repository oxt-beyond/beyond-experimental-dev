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

// "answer" and "ask" on a desktop: each shows a stack, which the IDE has and a standalone brings along
// (exec-dialog.cpp opens it). Phones and the web page have dialogs of their own
// (exec-dialog-screen.cpp)

////////////////////////////////////////////////////////////////////////////////

static OXTNameRef *s_dialog_types[] = 
{
	&OXTN_plain,
	&OXTN_clear,
	&OXTN_color,
	&OXTN_effect,
	&OXTN_error,
	&OXTN_file,
	&OXTN_folder,
	&OXTN_information,
	&OXTN_password,
	&OXTN_printer,
	&OXTN_program,
	&OXTN_question,
	&OXTN_record,
	&OXTN_titled,
	&OXTN_warning,
};

////////////////////////////////////////////////////////////////////////////////

void OXTDialogExecAnswerNotify(OXTExecContext &ctxt, integer_t p_type, OXTStringRef p_prompt, OXTStringRef *p_buttons, uindex_t p_button_count, OXTStringRef p_title, bool p_sheet)
{
	OXTAutoStringRef t_value, t_result;
	OXTAutoListRef t_button_list;
	OXTAutoStringRef t_buttons_string;

	bool t_success;
	t_success = true;
	
	if (t_success)
		t_success = OXTListCreateMutable('\n', &t_button_list);
	for (uindex_t i = 0; t_success && i < p_button_count; i++)
		t_success = OXTListAppend(*t_button_list, p_buttons[i]);
	if (t_success)
		t_success = OXTListCopyAsString(*t_button_list, &t_buttons_string);

	if (!t_success)
	{
		ctxt.Throw();
		return;
	}
	
	OXTStringRef t_args[4];
	t_args[0] = p_title;
	t_args[1] = p_prompt;
	t_args[2] = *t_buttons_string;

    // AL-2014-05-21: [[ Bug 12074 ]] Pass through directionality of prompt to
    //  dialogData for appropriate dialog layout.
    if (!OXTStringResolvesLeftToRight(p_prompt))
        t_args[3] = kOXTTrueString;
    else
        t_args[3] = kOXTFalseString;
    
    
	OXTDialogExecCustomAnswerDialog(ctxt, OXTN_answer_dialog, *s_dialog_types[p_type], p_sheet, t_args, 4, &t_value);

	if (ctxt.HasError())
		return;

	if (*t_value != nil && OXTStringGetLength(*t_value) != 0)
	{
		ctxt.SetItToValue(*t_value);
		ctxt.SetTheResultToEmpty();
	}
	else
    {
        // SN-2014-08-11: [[ Bug 13144 ]] it should be set to empty if nothing has been made
        ctxt.SetItToEmpty();
		ctxt.SetTheResultToValue(OXTN_cancel);
    }
}

void OXTDialogExecAskQuestion(OXTExecContext& ctxt, int p_type, OXTStringRef p_prompt, OXTStringRef p_answer, bool p_hint_answer, OXTStringRef p_title, bool p_as_sheet)
{
	OXTStringRef t_args[4];
	t_args[0] = p_title;
	t_args[1] = p_prompt;
	t_args[2] = p_answer;
	
    // AL-2014-05-21: [[ Bug 12074 ]] Pass through directionality of prompt to
    //  dialogData for appropriate dialog layout.
    if (!OXTStringResolvesLeftToRight(p_prompt))
        t_args[3] = kOXTTrueString;
    else
        t_args[3] = kOXTFalseString;
    
	bool t_cancelled;
	OXTAutoStringRef t_result;
	OXTDialogExecCustomAskDialog(ctxt, OXTN_ask_dialog, *s_dialog_types[p_type], p_as_sheet, t_args, 4, t_cancelled, &t_result);
	if (ctxt . HasError())
		return;
	
	if (!t_cancelled)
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
	OXTStringRef t_args[3];
	t_args[0] = p_title;
	t_args[1] = p_prompt;
	t_args[2] = p_answer;
	
	bool t_cancelled;
	OXTAutoStringRef t_result;
	OXTDialogExecCustomAskDialog(ctxt, OXTN_ask_dialog, *s_dialog_types[p_clear ? AT_CLEAR : AT_PASSWORD], p_as_sheet, t_args, 3, t_cancelled, &t_result);
	if (ctxt . HasError())
		return;
	
	if (!t_cancelled)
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
