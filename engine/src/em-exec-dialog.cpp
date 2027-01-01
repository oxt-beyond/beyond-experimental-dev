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

// "answer" in a web page

////////////////////////////////////////////////////////////////////////////////

void OXTDialogExecAnswerNotify(OXTExecContext &ctxt, integer_t p_type, OXTStringRef p_prompt, OXTStringRef *p_buttons, uindex_t p_button_count, OXTStringRef p_title, bool p_sheet)
{
	/* The web engine's dialog (a dialog of the page, em-dc.cpp) gives it
	 * and the result what the desktop's answer dialog gives them: with no
	 * buttons it has an OK button, and it has no icon unless one is
	 * asked for. */
	uint32_t t_type;
	switch(p_type)
	{
	case AT_ERROR: t_type = kOXTAnswerDialogTypeError; break;
	case AT_QUESTION: t_type = kOXTAnswerDialogTypeQuestion; break;
	case AT_WARNING: t_type = kOXTAnswerDialogTypeWarning; break;
	case AT_INFORMATION: t_type = kOXTAnswerDialogTypeInformation; break;
	default: t_type = kOXTAnswerDialogTypePlain; break;
	}

	OXTStringRef t_ok = OXTSTR("OK");
	if (p_button_count == 0)
	{
		p_buttons = &t_ok;
		p_button_count = 1;
	}

	int32_t t_result;
	t_result = OXTscreen->popupanswerdialog(p_buttons, p_button_count, t_type, p_title, p_prompt, false);
	if (t_result >= 0 && uindex_t(t_result) < p_button_count)
	{
		ctxt.SetItToValue(p_buttons[t_result]);
		ctxt.SetTheResultToEmpty();
	}
	else
	{
		ctxt.SetItToEmpty();
		ctxt.SetTheResultToValue(OXTN_cancel);
	}
}

////////////////////////////////////////////////////////////////////////////////
