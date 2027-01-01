/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "dispatch.h"
#include "exec.h"
#include "field.h"
#include "globals.h"
#include "currentstacks.h"
#include "image.h"
#include "oxterror.h"
#include "object-host.h"
#include "player.h"
#include "sellst.h"
#include "stack.h"
#include "stacklst.h"
#include "toolstate.h"
#include "undolst.h"
#include "util.h"

////////////////////////////////////////////////////////////////////////////////

// What "choose" does (toolstate.h): another tool is the current one, what was being drawn and
// what was selected ends, and everything that looks or acts differently with it is told.

static bool notify_tool_changed(OXTStack *p_stack, void *p_context)
{
    p_stack -> notifyattachments(kOXTStackAttachmentEventToolChanged);
    return true;
}

void OXTToolsChoose(OXTExecContext& ctxt, OXTStringRef p_name, Tool p_tool)
{
	Tool t_new_tool;
	OXTToolsRemember();
	OXTAutoStringRef t_tool_name;
	if (p_tool != T_UNDEFINED)
	{
		t_new_tool = p_tool;
		OXTMust(OXTStringCreateWithCString(OXTtoolnames[t_new_tool], &t_tool_name));
	}
	else
	{
		t_tool_name = p_name;
		if (OXTStringGetLength(*t_tool_name) < 3)
		{
			ctxt . LegacyThrow(EE_CHOOSE_BADTOOL);
			return;
		}
		uint2 i;
        OXTRange t_range = OXTRangeMake(0, 3);
		for (i = 0 ; i <= T_TEXT ; i++)
            if (OXTStringSubstringIsEqualToSubstring(*t_tool_name, t_range, OXTSTR(OXTtoolnames[i]), t_range, kOXTCompareExact))
            {
				t_new_tool = (Tool)i;
				break;
			}
		if (i > T_TEXT)
		{
			ctxt . LegacyThrow(EE_CHOOSE_BADTOOL);
			return;
		}
	}
	if (t_new_tool == OXTToolsGetCurrent())
		return;

	OXTImage *t_edited = OXTImage::getedited();
	if (t_edited != nil)
		t_edited -> canceldraw();

	OXTToolsSetCurrent(t_new_tool);

	OXTUndoForget();
	if (OXTToolsGetCurrent() != T_POINTER)
		OXTSelectedObjectsClear(true);
	OXTImage *t_active = OXTImage::getactive();
	if (t_active != nil && OXTToolsGetCurrent() != T_SELECT)
		t_active->endsel();
	OXTImage::forgetedited();
	OXTField *t_field = OXTField::getactive();
	if (t_field != nil
	        && t_field->getstack()->gettool(t_field) != T_BROWSE)
		t_field->getstack()->kunfocus();
	ctxt . GetObject()->getstack()->resetcursor(True);
	if (OXTToolsGetCurrent() == T_BROWSE)
		OXTOpenStacksRestartIdle();
	if (OXTTopStackGet() != nil)
		OXTObjectGetHost()->UpdateMenubar(OXTTopStackGet());
    
    // (A widget that hears of it can run a script)
    for (const OXTStackHandle& t_stack : OXTOpenStacksGetAll())
        if (t_stack.IsValid() && OXTOpenStacksHas(t_stack))
            t_stack->toolchanged(OXTToolsGetCurrent());
    
    // MW-2014-04-24: [[ Bug 12249 ]] Prod each player to make sure its buffered correctly for the new tool.
    OXTPlayer::SyncPlayers(nil, nil);
    
    OXTdispatcher -> foreachstack(notify_tool_changed, nil);
    
	ctxt . GetObject()->message_with_valueref_args(OXTM_new_tool, *t_tool_name);
}

////////////////////////////////////////////////////////////////////////////////
