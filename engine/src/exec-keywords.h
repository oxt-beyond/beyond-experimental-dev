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

#ifndef __MC_EXEC_KEYWORDS__
#define __MC_EXEC_KEYWORDS__

// if, repeat, switch and try, and how a handler is called.

#include "exec-context.h"
#include "mcsemaphore.h"

struct MCSwitchCase;

////////////////////////////////////////////////////////////////////////////////

// All scripts end now, because of "exit to top" or as the engine quits: every loop,
// handler and message that sees this leaves, without an error. Whoever has started the
// first handler clears it
extern Boolean MCexitall;

// How many "try" are open, in all messages together. While one is, a message that the
// engine has sent leaves its error for it (MCObject::message)
extern MCSemaphore MCtrylock;

////////////////////////////////////////////////////////////////////////////////

void MCKeywordsExecSwitch(MCExecContext& ctxt, MCExpression *condition, const MCSwitchCase *cases, uindex_t case_count, index_t default_case, MCStatement *statements, uint2 line, uint2 pos);
void MCKeywordsExecIf(MCExecContext& ctxt, MCExpression *condition, MCStatement *thenstatements, MCStatement *elsestatements, uint2 line, uint2 pos);
void MCKeywordsExecRepeatCount(MCExecContext& ctxt, MCStatement *statements, MCExpression *endcond, uint2 line, uint2 pos);
void MCKeywordsExecRepeatFor(MCExecContext& ctxt, MCStatement *statements, MCExpression *endcond, MCVarref *loopvar, File_unit each, uint2 line, uint2 pos);
// OXT-Beyond: p_fast_counter, the compile step's choice (MCRepeat::parse;
// variable.h, MCfastpaths): loopvar is a whole local of the handler.
void MCKeywordsExecRepeatWith(MCExecContext& ctxt, MCStatement *statements, MCExpression *step, MCExpression *startcond, MCExpression *endcond, MCVarref *loopvar, real8 stepval, uint2 line, uint2 pos, bool p_fast_counter);
void MCKeywordsExecRepeatForever(MCExecContext& ctxt, MCStatement *statements, uint2 line, uint2 pos);
void MCKeywordsExecRepeatUntil(MCExecContext& ctxt, MCStatement *statements, MCExpression *endcond, uint2 line, uint2 pos);
void MCKeywordsExecRepeatWhile(MCExecContext& ctxt, MCStatement *statements, MCExpression *endcond, uint2 line, uint2 pos);
void MCKeywordsExecTry(MCExecContext& ctxt, MCStatement *trystatements, MCStatement *catchstatements, MCStatement *finallystatements, MCVarref *errorvar, uint2 line, uint2 pos);
void MCKeywordsExecExit(MCExecContext& ctxt, Exec_stat stat);
void MCKeywordsExecBreak(MCExecContext& ctxt);
void MCKeywordsExecNext(MCExecContext& ctxt);
void MCKeywordsExecPass(MCExecContext& ctxt);
void MCKeywordsExecPassAll(MCExecContext& ctxt);
void MCKeywordsExecThrow(MCExecContext& ctxt, MCStringRef string);
void MCKeywordsExecResolveCommandOrFunction(MCExecContext& ctxt, MCNameRef p_name, bool is_function, MCHandler*& r_handler);
bool MCKeywordsExecSetupCommandOrFunction(MCExecContext& ctxt, MCParameter *params, MCContainer *containers, uint2 line, uint2 pos, bool is_function);
void MCKeywordsExecTeardownCommandOrFunction(MCParameter *params);
void MCKeywordsExecCommandOrFunction(MCExecContext& ctxt, MCHandler *handler, MCParameter *params, MCNameRef name, uint2 line, uint2 pos, bool platform_message, bool is_function);

////////////////////////////////////////////////////////////////////////////////

#endif // __MC_EXEC_KEYWORDS__
