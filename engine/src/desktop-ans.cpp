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

#include "platform.h"

#include "globdefs.h"
#include "filedefs.h"
#include "osspec.h"
#include "typedefs.h"
#include "parsedef.h"
#include "objdefs.h"


#include "globals.h"
#include "scriptresult.h"
#include "currentstacks.h"
#include "exec.h"
#include "stack.h"
#include "ans.h"

#include "variable.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

// MW-2014-06-25: [[ Bug 12686 ]] Make sure we first try the defaultStack, then
//   the topStack.
static OXTPlatformWindowRef compute_sheet_owner(unsigned int p_options)
{
    if ((p_options & OXTA_OPTION_SHEET) == 0)
        return nil;
    
    OXTPlatformWindowRef t_window;
    t_window = OXTDefaultStackGet() -> getwindow();
    if (t_window != nil && OXTPlatformIsWindowVisible(t_window))
        return t_window;
    
    if (OXTTopStackGet() == nil)
        return nil;
    
    t_window = OXTTopStackGet() -> getwindow();
    if (t_window != nil && OXTPlatformIsWindowVisible(t_window))
        return t_window;
    
    return nil;
}

////////////////////////////////////////////////////////////////////////////////

// MM-2012-02-13: Updated to use Cocoa APIs.  Code mostly cribbed from plugin dialog stuff
int OXTA_folder(OXTStringRef p_title, OXTStringRef p_prompt, OXTStringRef p_initial, unsigned int p_options, OXTStringRef &r_value, OXTStringRef &r_result)
{
	OXTPlatformWindowRef t_owner;
    t_owner = compute_sheet_owner(p_options);
	
	OXTPlatformBeginFolderOrFileDialog(kOXTPlatformFileDialogKindFolder, t_owner, p_title, p_prompt, p_initial);
	
	OXTPlatformDialogResult t_result;
	OXTAutoStringRef t_folder;
	for(;;)
	{
		t_result = OXTPlatformEndFolderDialog(&t_folder);
		if (t_result != kOXTPlatformDialogResultContinue)
			break;
		
		OXTscreen -> wait(REFRESH_INTERVAL, True, True);
	}
	
	if (t_result == kOXTPlatformDialogResultSuccess)
		r_value = t_folder . Take();
	
	return 0;
}

////////////////////////////////////////////////////////////////////////////////

// The old form of the kinds of file: types of four letters each, one after the other. They
// are one kind, without a name ("||TEXT,ttro"). Without any there is no list
static bool filter_to_type_list(OXTStringRef p_filter, OXTAutoStringRefArray& r_types)
{
	if (p_filter == nil || OXTStringGetLength(p_filter) < 4)
		return true;
	
	OXTAutoStringRef t_types;
	if (!OXTStringCreateMutable(0, &t_types) ||
		!OXTStringAppendFormat(*t_types, "||"))
		return false;
	
	uindex_t t_count;
	t_count = OXTStringGetLength(p_filter) / 4;
	for (uindex_t i = 0; i < t_count; i++)
		if ((i > 0 && !OXTStringAppendNativeChar(*t_types, ',')) ||
			!OXTStringAppendSubstring(*t_types, p_filter, OXTRangeMake(i * 4, 4)))
			return false;
	
	return r_types . Push(*t_types);
}


int OXTA_file(OXTStringRef p_title, OXTStringRef p_prompt, OXTStringRef p_filter, OXTStringRef p_initial, unsigned int p_options, OXTStringRef &r_value, OXTStringRef &r_result)
{
    OXTAutoStringRefArray t_types;
    
    // (With no memory for the list all files are shown)
    OXTOrTellScript(filter_to_type_list(p_filter, t_types));
	
	OXTPlatformWindowRef t_owner;
    t_owner = compute_sheet_owner(p_options);
	
	OXTPlatformFileDialogKind t_kind;
	if ((p_options & OXTA_OPTION_PLURAL) != 0)
		t_kind = kOXTPlatformFileDialogKindOpenMultiple;
	else
		t_kind = kOXTPlatformFileDialogKindOpen;
	
	OXTPlatformBeginFolderOrFileDialog(t_kind, t_owner, p_title, p_prompt, p_initial, *t_types, t_types . Count());
	
	OXTPlatformDialogResult t_result;
	OXTAutoStringRef t_file, t_type;
    
	for(;;)
	{
		t_result = OXTPlatformEndFileDialog(t_kind, &t_file, &t_type);
		if (t_result != kOXTPlatformDialogResultContinue)
			break;
		
		OXTscreen -> wait(REFRESH_INTERVAL, True, True);
	}
	
	if (t_result == kOXTPlatformDialogResultSuccess)
		r_value = t_file . Take();
	
	return 0;
}

int OXTA_file_with_types(OXTStringRef p_title, OXTStringRef p_prompt, OXTStringRef *p_types, uint4 p_type_count, OXTStringRef p_initial, unsigned int p_options, OXTStringRef &r_value, OXTStringRef &r_result)
{
	OXTPlatformWindowRef t_owner;
    t_owner = compute_sheet_owner(p_options);
	
	OXTPlatformFileDialogKind t_kind;
	if ((p_options & OXTA_OPTION_PLURAL) != 0)
		t_kind = kOXTPlatformFileDialogKindOpenMultiple;
	else
		t_kind = kOXTPlatformFileDialogKindOpen;
	
	OXTPlatformBeginFolderOrFileDialog(t_kind, t_owner, p_title, p_prompt, p_initial, p_types, p_type_count);
	
	OXTPlatformDialogResult t_result;
	OXTAutoStringRef t_file, t_type;
    
	for(;;)
	{
		t_result = OXTPlatformEndFileDialog(t_kind, &t_file, &t_type);
		if (t_result != kOXTPlatformDialogResultContinue)
			break;
		
		OXTscreen -> wait(REFRESH_INTERVAL, True, True);
	}
	
	if (t_result == kOXTPlatformDialogResultSuccess)
    {        
        r_value = t_file . Take();
        r_result = t_type . Take();
    }
	
	return 0;
	
}

int OXTA_ask_file(OXTStringRef p_title, OXTStringRef p_prompt, OXTStringRef p_filter, OXTStringRef p_initial, unsigned int p_options, OXTStringRef &r_value, OXTStringRef &r_result)
{
    OXTAutoStringRefArray t_types;
    
    // (With no memory for the list all files are shown)
    OXTOrTellScript(filter_to_type_list(p_filter, t_types));
	
	OXTPlatformWindowRef t_owner;
    t_owner = compute_sheet_owner(p_options);
	
	OXTPlatformBeginFolderOrFileDialog(kOXTPlatformFileDialogKindSave, t_owner, p_title, p_prompt, p_initial, *t_types, t_types . Count());
	
	OXTPlatformDialogResult t_result;
	OXTAutoStringRef t_file, t_type;
    
	for(;;)
	{
		t_result = OXTPlatformEndFileDialog(kOXTPlatformFileDialogKindSave, &t_file, &t_type);
		if (t_result != kOXTPlatformDialogResultContinue)
			break;
		
		OXTscreen -> wait(REFRESH_INTERVAL, True, True);
	}
	
	if (t_result == kOXTPlatformDialogResultSuccess)
		r_value = t_file . Take();
	
	return 0;
}

int OXTA_ask_file_with_types(OXTStringRef p_title, OXTStringRef p_prompt, OXTStringRef *p_types, uint4 p_type_count, OXTStringRef p_initial, unsigned int p_options, OXTStringRef &r_value, OXTStringRef &r_result)
{
	OXTPlatformWindowRef t_owner;
    t_owner = compute_sheet_owner(p_options);
	
	OXTPlatformBeginFolderOrFileDialog(kOXTPlatformFileDialogKindSave, t_owner, p_title, p_prompt, p_initial, p_types, p_type_count);
	
	OXTPlatformDialogResult t_result;
	OXTAutoStringRef t_file, t_type;
    
	for(;;)
	{
		t_result = OXTPlatformEndFileDialog(kOXTPlatformFileDialogKindSave, &t_file, &t_type);
		if (t_result != kOXTPlatformDialogResultContinue)
			break;
		
		OXTscreen -> wait(REFRESH_INTERVAL, True, True);
	}
	
	if (t_result == kOXTPlatformDialogResultSuccess)
	{
        // SN-2014-10-31: [[ Bug 13893 ]] OXTPlatformEndFileDialog might return a nil value
        r_value = t_file . Take();
        r_result = t_type . Take();
	}
	
	return 0;
	
}

////////////////////////////////////////////////////////////////////////////////

bool OXTA_color(OXTStringRef p_title, OXTColor p_initial, bool as_sheet, bool& r_chosen, OXTColor& r_chosen_color)
{	
	OXTPlatformBeginColorDialog(p_title, p_initial);
	
	OXTPlatformDialogResult t_result;
	OXTColor t_new_color;
	for(;;)
	{
		t_result = OXTPlatformEndColorDialog(t_new_color);
		if (t_result != kOXTPlatformDialogResultContinue)
			break;
		
		OXTscreen -> wait(REFRESH_INTERVAL, True, True);
	}
	
	if (t_result == kOXTPlatformDialogResultSuccess)
	{
        r_chosen_color = t_new_color;
        r_chosen = true;
		OXTScriptResultClear();
	}
	else
	{
		OXTScriptResultSet(OXTcancelstring);
        r_chosen = false;
	}

    // SN-2014-07-23: [[ Bug 12901 ]] Object colors not selectable in inspector
    //  A bool is expected from OXTS_color, not an int defaulting to 0.
	return true;
}

// MERG-2013-08-18: Stubs for colorDialogColors. Possibly implement when color dialog moves to Cocoa
void OXTA_getcolordialogcolors(OXTColor*& r_list, uindex_t& r_count)
{
    r_count = 0;
}

void OXTA_setcolordialogcolors(OXTColor* p_list, uindex_t p_count)
{
    
}

////////////////////////////////////////////////////////////////////////////////
