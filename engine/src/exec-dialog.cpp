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

#include "globals.h"
#include "currentstacks.h"
#include "interface-settings.h"
#include "field.h"
#include "stack.h"
#include "card.h"
#include "variable.h"

#include "exec.h"
#include "scriptcontexts.h"
#include "debug.h"

#include "ans.h"
#include "securemode.h"

////////////////////////////////////////////////////////////////////////////////

void OXTDialogExecAnswerColor(OXTExecContext &ctxt, OXTColor *p_initial_color, OXTStringRef p_title, bool p_as_sheet)
{
    OXTAutoStringRef t_value;
	bool t_chosen = false;
	if (OXTInterfaceWindowSettings() . system_color_selector && OXTscreen->hasfeature(PLATFORM_FEATURE_OS_COLOR_DIALOGS))
	{
		OXTColor t_color;
		if (p_initial_color != nil)
			t_color = *p_initial_color;
		else
			t_color = OXTInterfacePaintToolSettings() . pen_color;
		
		OXTColor t_chosen_color;
		if (!OXTA_color(p_title, t_color, p_as_sheet, t_chosen, t_chosen_color))
		{
			ctxt.Throw();
			return;
		}

		if (t_chosen)
		{
			if (!OXTStringFormat(&t_value, "%d,%d,%d",
                t_chosen_color.red >> 8, t_chosen_color.green >> 8, t_chosen_color.blue >> 8))
			{
				ctxt.Throw();
				return;
			}
		}
	}
	else
	{
		OXTAutoStringRef t_initial_color_as_string;
		if (p_initial_color != nil)
		{
			if (!OXTStringFormat(&t_initial_color_as_string, "%d,%d,%d", p_initial_color -> red >> 8, p_initial_color -> green >> 8, p_initial_color -> blue >> 8))
			{
				ctxt . Throw();
				return;
			}
		}
		else
			t_initial_color_as_string = kOXTEmptyString;
		
		OXTStringRef t_args[2];
		t_args[0] = p_title;
		t_args[1] = *t_initial_color_as_string;
		OXTDialogExecCustomAnswerDialog(ctxt, OXTN_color_chooser, OXTN_color, p_as_sheet, t_args, 2, &t_value);
		if (ctxt.HasError())
			return;

		if (OXTStringGetLength(*t_value) == 0)
			t_chosen = false;
	}
    
    // SN-2014-08-11: [[ Bug 13144 ]] it should be set to empty if nothing has been made
	if (t_chosen)
    {
        ctxt.SetItToValue(*t_value);
		ctxt.SetTheResultToEmpty();
    }
	else
    {
        ctxt.SetItToEmpty();
		ctxt.SetTheResultToValue(OXTN_cancel);
    }
}

////////////////////////////////////////////////////////////////////////////////

void OXTDialogExecAnswerFile(OXTExecContext &ctxt, bool p_plural, OXTStringRef p_prompt, OXTStringRef p_initial, OXTStringRef p_title, bool p_sheet)
{
	OXTDialogExecAnswerFileWithFilter(ctxt, p_plural, p_prompt, p_initial, nil, p_title, p_sheet);
}

void OXTDialogExecAnswerFileWithFilter(OXTExecContext &ctxt, bool p_plural, OXTStringRef p_prompt, OXTStringRef p_initial, OXTStringRef p_filter, OXTStringRef p_title, bool p_sheet)
{
	OXTAutoStringRef t_value, t_result;

	if (!OXTSecureModeCanAccessDisk())
	{
		ctxt.LegacyThrow(EE_DISK_NOPERM);
		return;
	}

	if (OXTInterfaceWindowSettings() . system_file_selector && OXTscreen->hasfeature(PLATFORM_FEATURE_OS_FILE_DIALOGS))
	{
        uint32_t t_options = 0;
        if (p_plural)
            t_options |= OXTA_OPTION_PLURAL;
        if (p_sheet)
            t_options |= OXTA_OPTION_SHEET;

        OXTA_file(p_title, p_prompt, p_filter, p_initial, t_options, &t_value, &t_result);
	}
	else
	{
		OXTStringRef t_args[5];
		uindex_t t_arg_count = 5;
		t_args[0] = p_title;
		t_args[1] = p_prompt;
		t_args[2] = p_filter;
		t_args[3] = p_initial;
		t_args[4] = nil;
		OXTDialogExecCustomAnswerDialog(ctxt, OXTN_file_selector, p_plural ? OXTN_files : OXTN_file, p_sheet, t_args, t_arg_count, &t_value);
		if (ctxt.HasError())
			return;

		if (OXTStringGetLength(*t_value) == 0)
		{
			if (!OXTStringCopy(OXTNameGetString(OXTN_cancel), &t_result))
			{
				ctxt.Throw();
				return;
			}
		}
	}

	if (*t_value != nil)
    {
		ctxt.SetItToValue(*t_value);
        if (*t_result != nil)
            ctxt.SetTheResultToValue(*t_result);
        else
            ctxt.SetTheResultToEmpty();
    }
	else
    {
        // SN-2014-08-11: [[ Bug 13144 ]] it should be set to empty if nothing has been made
        ctxt.SetItToEmpty();
		ctxt.SetTheResultToValue(OXTN_cancel);
    }
}

bool OXTStringsSplit(OXTStringRef p_string, codepoint_t p_separator, OXTStringRef*&r_strings, uindex_t& r_count);
void OXTDialogExecAnswerFileWithTypes(OXTExecContext &ctxt, bool p_plural, OXTStringRef p_prompt, OXTStringRef p_initial, OXTStringRef *p_types, uindex_t p_type_count, OXTStringRef p_title, bool p_sheet)
{
	OXTAutoStringRef t_value, t_result;
	bool t_success = true;

	OXTAutoStringRefArray t_types;
	for (uindex_t i = 0; t_success && i < p_type_count; i++)
	{
		OXTAutoStringRefArray t_split;
		t_success = OXTStringsSplit(p_types[i], '\n', t_split.PtrRef(), t_split.CountRef());
		if (t_success)
			t_success = t_types.Append(t_split);
	}
	if (t_success)
	{
		if (OXTInterfaceWindowSettings() . system_file_selector && OXTscreen->hasfeature(PLATFORM_FEATURE_OS_FILE_DIALOGS))
		{
			uint32_t t_options = 0;
			if (p_plural)
				t_options |= OXTA_OPTION_PLURAL;
			if (p_sheet)
				t_options |= OXTA_OPTION_SHEET;

			OXTA_file_with_types(p_title, p_prompt, *t_types, t_types.Count(), p_initial, t_options, &t_value, &t_result);
		}
		else
		{
			OXTAutoListRef t_type_list;
			OXTAutoStringRef t_types_string;
			t_success = OXTListCreateMutable('\n', &t_type_list);
			
			for (uindex_t i = 0; t_success && i < t_types.Count(); i++)
				t_success = OXTListAppend(*t_type_list, t_types[i]);
			
			if (t_success)
				t_success = OXTListCopyAsString(*t_type_list, &t_types_string);

			if (t_success)
			{
				OXTStringRef t_args[5];
				uindex_t t_arg_count = 5;
				t_args[0] = p_title;
				t_args[1] = p_prompt;
				t_args[2] = nil;
				t_args[3] = p_initial;
				t_args[4] = *t_types_string;
				OXTDialogExecCustomAnswerDialog(ctxt, OXTN_file_selector, p_plural ? OXTN_files : OXTN_file, p_sheet, t_args, t_arg_count, &t_value);
				if (ctxt.HasError())
					return;
			}

			if (t_success && OXTStringGetLength(*t_value) == 0)
				t_success = OXTStringCopy(OXTNameGetString(OXTN_cancel), &t_result);
		}
	}
	
	if (!t_success)
	{
		ctxt.Throw();
		return;
	}
	
	if (*t_value != nil)
	{
		ctxt.SetItToValue(*t_value);

		if (*t_result != nil)
			ctxt.SetTheResultToValue(*t_result);
        else
            ctxt.SetTheResultToEmpty();
	}
	else
    {
        // SN-2014-08-11: [[ Bug 13144 ]] it should be set to empty if nothing has been made
        ctxt.SetItToEmpty();
		ctxt.SetTheResultToValue(OXTN_cancel);
    }
}

////////////////////////////////////////////////////////////////////////////////

void OXTDialogExecAnswerFolder(OXTExecContext &ctxt, bool p_plural, OXTStringRef p_prompt, OXTStringRef p_initial, OXTStringRef p_title, bool p_sheet)
{
	OXTAutoStringRef t_value, t_result;

	if (!OXTSecureModeCanAccessDisk())
	{
		ctxt.LegacyThrow(EE_DISK_NOPERM);
		return;
	}

	if (OXTInterfaceWindowSettings() . system_file_selector && OXTscreen->hasfeature(PLATFORM_FEATURE_OS_FILE_DIALOGS))
	{
        uint32_t t_options = 0;
        if (p_plural)
            t_options |= OXTA_OPTION_PLURAL;
        if (p_sheet)
            t_options |= OXTA_OPTION_SHEET;

        OXTA_folder(p_title, p_prompt, p_initial, t_options, &t_value, &t_result);
	}
	else
	{
		OXTStringRef t_args[4];
		uindex_t t_arg_count = 4;
		t_args[0] = p_title;
		t_args[1] = p_prompt;
		t_args[2] = nil;
		t_args[3] = p_initial;
		OXTDialogExecCustomAnswerDialog(ctxt, OXTN_file_selector, p_plural ? OXTN_folders : OXTN_folder, p_sheet, t_args, t_arg_count, &t_value);
		if (ctxt.HasError())
			return;

		if (OXTStringGetLength(*t_value) == 0)
		{
			if (!OXTStringCopy(OXTNameGetString(OXTN_cancel), &t_result))
			{
				ctxt.Throw();
				return;
			}
		}
	}

	if (*t_value != nil)
	{
		ctxt.SetItToValue(*t_value);

		if (*t_result != nil)
			ctxt.SetTheResultToValue(*t_result);
        else
            ctxt.SetTheResultToEmpty();
	}
	else
    {
        // SN-2014-08-11: [[ Bug 13144 ]] it should be set to empty if nothing has been made
        ctxt.SetItToEmpty();
		ctxt.SetTheResultToValue(OXTN_cancel);
    }
}

////////////////////////////////////////////////////////////////////////////////

void OXTDialogExecCustomAnswerDialog(OXTExecContext &ctxt, OXTNameRef p_stack, OXTNameRef p_type, bool p_sheet, OXTStringRef *p_arg_list, uindex_t p_arg_count, OXTStringRef &r_result)
{
	bool t_success = true;

	OXTAutoStringRef t_arg_string;
	t_success = OXTStringCreateMutable(0, &t_arg_string) &&
		OXTStringAppendFormat(*t_arg_string, "answer %@", p_type);

	for (uindex_t i = 0; t_success && i < p_arg_count; i++)
		t_success = OXTStringAppendNativeChar(*t_arg_string, '\0') &&
			(p_arg_list[i] == nil || OXTStringAppend(*t_arg_string, p_arg_list[i]));

	if (t_success)
	{
		OXTInterfaceSetDialogData(ctxt, *t_arg_string);
		t_success = !ctxt.HasError();
	}

	OXTStack *t_stack;
	if (t_success)
		t_stack = ctxt.GetObject()->getstack()->findstackname(p_stack);
	
	OXTDebuggerPause t_pause;

	if (t_success && t_stack != nil)
	{
		OXTStack *t_parent_stack = nil;

		if (OXTDefaultStackGet()->getopened() || OXTTopStackGet() == nil)
			t_parent_stack = OXTDefaultStackGet();
		else
			t_parent_stack = OXTTopStackGet();
        
        OXTScriptContextsEntry t_entry(ctxt);
        
		t_success = ES_NORMAL == t_stack->openrect(t_parent_stack->getrect(), p_sheet ? WM_SHEET : WM_MODAL, p_sheet ? t_parent_stack : nil, WP_DEFAULT, OP_NONE);
	}

	t_pause.End();

	if (t_success)
	{
		OXTAutoValueRef t_answer;
		OXTInterfaceGetDialogData(ctxt, &t_answer);
		t_success = ctxt.ConvertToString(*t_answer, r_result);
	}

	if (t_success)
		return;

	ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTDialogExecAskFile(OXTExecContext& ctxt, OXTStringRef prompt, OXTStringRef initial, OXTStringRef title, bool as_sheet)
{
	OXTDialogExecAskFileWithFilter(ctxt, prompt, initial, nil, title, as_sheet);
}

void OXTDialogExecAskFileWithFilter(OXTExecContext& ctxt, OXTStringRef p_prompt, OXTStringRef p_initial, OXTStringRef p_filter, OXTStringRef p_title, bool p_as_sheet)
{
	OXTAutoStringRef t_value, t_result;
	if (!OXTSecureModeCanAccessDisk())
	{
		ctxt.LegacyThrow(EE_DISK_NOPERM);
		return;
	}
	
	bool t_cancelled;
	if (OXTInterfaceWindowSettings() . system_file_selector && OXTscreen -> hasfeature(PLATFORM_FEATURE_OS_FILE_DIALOGS))
    {
        uint32_t t_options = 0;
        if (p_as_sheet)
            t_options |= OXTA_OPTION_SHEET;

        OXTA_ask_file(p_title, p_prompt, p_filter, p_initial, t_options, &t_value, &t_result);

        t_cancelled = *t_value == nil;
    }
	else
	{
		OXTStringRef t_args[5];
		uindex_t t_arg_count = 5;
		t_args[0] = p_title;
		t_args[1] = p_prompt;
		t_args[2] = p_filter;
		t_args[3] = p_initial;
		t_args[4] = nil;
		
		OXTDialogExecCustomAskDialog(ctxt, OXTN_file_selector, OXTN_file, p_as_sheet, t_args, t_arg_count, t_cancelled, &t_value);
		if (ctxt.HasError())
			return;
	}
	
	if (!t_cancelled)
	{
        ctxt . SetItToValue(*t_value);

        if (*t_result != nil)
            ctxt.SetTheResultToValue(*t_result);
        else
            ctxt.SetTheResultToEmpty();
	}
	else
	{
		ctxt . SetItToEmpty();
		ctxt . SetTheResultToValue(OXTN_cancel);
	}
}

void OXTDialogExecAskFileWithTypes(OXTExecContext& ctxt, OXTStringRef p_prompt, OXTStringRef p_initial, OXTStringRef *p_types, uindex_t p_type_count, OXTStringRef p_title, bool p_as_sheet)
{
	if (!OXTSecureModeCanAccessDisk())
	{
		ctxt.LegacyThrow(EE_DISK_NOPERM);
		return;
	}
	
	bool t_success = true;
	OXTAutoStringRefArray t_types;
	for (uindex_t i = 0; t_success && i < p_type_count; i++)
	{
		OXTAutoStringRefArray t_split;
		t_success = OXTStringsSplit(p_types[i], '\n', t_split.PtrRef(), t_split.CountRef());
		if (t_success)
			t_success = t_types.Append(t_split);
	}
	
	if (!t_success)
	{
		ctxt.Throw();
		return;
	}
	
	bool t_cancelled;
	OXTAutoStringRef t_value, t_result;
	if (OXTInterfaceWindowSettings() . system_file_selector && OXTscreen -> hasfeature(PLATFORM_FEATURE_OS_FILE_DIALOGS))
	{
        uint32_t t_options = 0;
        if (p_as_sheet)
            t_options |= OXTA_OPTION_SHEET;

		// t_value contains the filename, t_result the chosen type
        OXTA_ask_file_with_types(p_title, p_prompt, *t_types, t_types.Count(), p_initial, t_options, &t_value, &t_result);

		t_cancelled = *t_value == nil;
	}
	else
	{
		OXTAutoListRef t_type_list;
		OXTAutoStringRef t_types_string;
		
		t_success = OXTListCreateMutable('\n', &t_type_list);
		for (uindex_t i = 0; t_success && i < t_types.Count(); i++)
			t_success = OXTListAppend(*t_type_list, t_types[i]);
		if (t_success)
			t_success = OXTListCopyAsString(*t_type_list, &t_types_string);
		
		if (!t_success)
		{
			ctxt.Throw();
			return;
		}
		
		OXTStringRef t_args[5];
		uindex_t t_arg_count = 5;
		t_args[0] = p_title;
		t_args[1] = p_prompt;
		t_args[2] = nil;
		t_args[3] = p_initial;
		t_args[4] = *t_types_string;
		OXTDialogExecCustomAskDialog(ctxt, OXTN_file_selector, OXTN_file, p_as_sheet, t_args, t_arg_count, t_cancelled, &t_value);
		if (ctxt . HasError())
			return;
	}

	if (!t_cancelled)
	{
		ctxt . SetItToValue(*t_value);
        if (*t_result != nil)
            ctxt . SetTheResultToValue(*t_result);
        else
            ctxt.SetTheResultToEmpty();
	}
	else
	{
		ctxt . SetItToEmpty();
		ctxt . SetTheResultToValue(OXTN_cancel);
	}
}

void OXTDialogExecCustomAskDialog(OXTExecContext& ctxt, OXTNameRef p_stack, OXTNameRef p_type, bool p_as_sheet, OXTStringRef *p_args, uindex_t p_arg_count, bool& r_cancelled, OXTStringRef& r_filename)
{
	bool t_success = true;
	
	OXTAutoStringRef t_arg_string;
	t_success = OXTStringCreateMutable(0, &t_arg_string) &&
	OXTStringAppendFormat(*t_arg_string, "ask %@", p_type);
	
    /* Custom ask dialog parameters are '\0' separated. Prior to 7, any arguments
     * containing '\0' would be truncated at the NUL. However, since 7 such strings
     * have caused extra arguments to be passed. Therefore, we revert to the pre-7
     * behavior and truncate. */
	for (uindex_t i = 0; t_success && i < p_arg_count; i++)
    {
        t_success = OXTStringAppendNativeChar(*t_arg_string, '\0');
        if (t_success && p_args[i] != nullptr)
        {
            OXTRange t_range;
            t_range.offset = 0;
            if (!OXTStringFirstIndexOfChar(p_args[i], '\0', 0, kOXTStringOptionCompareExact, t_range.length))
            {
                t_range.length = UINDEX_MAX;
            }
            t_success = OXTStringAppendSubstring(*t_arg_string, p_args[i], t_range);
        }
    }
    
	if (t_success)
	{
		OXTInterfaceSetDialogData(ctxt, *t_arg_string);
		t_success = !ctxt.HasError();
	}
	
	OXTStack *t_stack;
	if (t_success)
		t_stack = ctxt.GetObject()->getstack()->findstackname(p_stack);
	
	OXTDebuggerPause t_pause;
	
	if (t_success && t_stack != nil)
	{
		OXTStack *t_parent_stack = nil;
		
		if (OXTDefaultStackGet()->getopened() || OXTTopStackGet() == nil)
			t_parent_stack = OXTDefaultStackGet();
		else
			t_parent_stack = OXTTopStackGet();
		
        OXTScriptContextsEntry t_entry(ctxt);
        
		t_success = ES_NORMAL == t_stack->openrect(t_parent_stack->getrect(), p_as_sheet ? WM_SHEET : WM_MODAL, p_as_sheet ? t_parent_stack : nil, WP_DEFAULT, OP_NONE);
	}
	
	t_pause.End();
	
	if (t_success)
	{
		OXTAutoValueRef t_answer;
		OXTInterfaceGetDialogData(ctxt, &t_answer);
		t_success = ctxt.ConvertToString(*t_answer, r_filename);
	}
	
	if (t_success)
	{
		if (OXTStringGetLength(r_filename) == 1 && OXTStringGetCharAtIndex(r_filename, 0) == 0)
			r_cancelled = true;
		else
			r_cancelled = false;
	}
    else
        ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTDialogGetColorDialogColors(OXTExecContext& ctxt, uindex_t& r_count, OXTStringRef*& r_color_list)
{
    // OXT-Beyond: (nil, as only Windows has these colors and sets it)
    OXTColor *t_list = nil;
    uindex_t t_count;
    OXTA_getcolordialogcolors(t_list, t_count);
    
    OXTAutoArray<OXTStringRef> t_colors;
    
    bool t_success;
    t_success = true;
    
    for (uindex_t i = 0; t_success && i < t_count; i++)
    {
		if (t_list[i].red != 0 || t_list[i].green != 0 || t_list[i].blue != 0)
		{
			OXTStringRef t_color;
			t_success = OXTStringFormat(t_color, "%d,%d,%d", t_list[i] . red, t_list[i] . green, t_list[i] . blue) && t_colors . Push(t_color);
		}
		else
			// OXT-Beyond: each string is released by the caller. Without this
			//   the empty string was, up to sixteen times, for good.
			t_success = t_colors.Push(OXTValueRetain(kOXTEmptyString));
    }
    
    OXTMemoryDeleteArray(t_list);
    
    t_colors . Take(r_color_list, r_count);
}

void OXTDialogSetColorDialogColors(OXTExecContext& ctxt, uindex_t p_count, OXTStringRef* p_color_list)
{
    OXTAutoArray<OXTColor> t_list;
    bool t_success;
    t_success = true;
    
    for (uindex_t i = 0; t_success && i < 16; i++)
    {
        // OXT-Beyond: what is no color leaves its place empty, as in LiveCode 6.
        //   The list ended there, and all sixteen are read from it on Windows.
        OXTColor t_color;
        if (i >= p_count || OXTStringIsEmpty(p_color_list[i]) ||
            !OXTscreen -> parsecolor(p_color_list[i], t_color))
			t_color = OXTscreen->zero_pixel;
        t_success = t_list . Push(t_color);
    }
    
    if (!t_success)
    {
        ctxt . Throw();
        return;
    }
    
    OXTA_setcolordialogcolors(t_list . Ptr(), p_count);
}
