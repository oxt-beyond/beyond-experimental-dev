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
   Seth Morrow (2026), Tom Perry (2026), Mark Wieder (2026),
   Emily-Elizabeth Howard (2026) and Stam Kapetanakis (2026); its Git
   history and CHANGELOG.md say what changed. */

#ifndef __MC_EXEC_SCRIPTING__
#define __MC_EXEC_SCRIPTING__

// do as: other scripting languages.

#include "exec-context.h"

////////////////////////////////////////////////////////////////////////////////

void MCScriptingEvalAlternateLanguages(MCExecContext& ctxt, MCStringRef& r_list);
void MCScriptingExecDoAsAlternateLanguage(MCExecContext& ctxt, MCStringRef p_script, MCStringRef p_language);

void MCScriptingExecSendToProgram(MCExecContext& ctxt, MCStringRef message, MCStringRef program, MCStringRef event_type, bool wait_for_reply);
void MCScriptingExecReplyError(MCExecContext& ctxt, MCStringRef message);
void MCScriptingExecReply(MCExecContext& ctxt, MCStringRef message, MCStringRef keyword);
void MCScriptingExecRequestAppleEvent(MCExecContext& ctxt, int type, MCStringRef program);
void MCScriptingExecRequestFromProgram(MCExecContext& ctxt, MCStringRef message, MCStringRef program);

////////////////////////////////////////////////////////////////////////////////

#endif // __MC_EXEC_SCRIPTING__
