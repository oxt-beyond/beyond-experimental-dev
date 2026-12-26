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

#ifndef __MC_SCRIPT_RESULT__
#define __MC_SCRIPT_RESULT__

#include "exec-value.h"

class MCExecContext;
class MCVariable;

// The result: what the last command has to say to the script that gave it, or what the
// last handler has returned. There is one for all scripts.
//
// A function that gets an MCExecContext sets it through that
// (MCExecContext::SetTheResultToEmpty and those after it, which are in scriptresult.cpp
// too). These are for the engine's other functions, which do not know which script has
// asked them: why a file does not open, for example.

////////////////////////////////////////////////////////////////////////////////

// It is there, and clear, from one of these to the other
bool MCScriptResultInitialize(void);
void MCScriptResultFinalize(void);

void MCScriptResultClear(void);
// (in the characters of the system, as text in the engine's sources is)
void MCScriptResultSet(const MCString& p_text);
bool MCScriptResultSetValue(MCValueRef p_value);
void MCScriptResultSetNumber(double p_number);

// Whether nobody has set it since it was cleared. A script cannot tell that from an
// empty text, but it is not the same: MCScriptResultIsEmpty is true for that only
bool MCScriptResultIsClear(void);
bool MCScriptResultIsEmpty(void);

// The value itself, which is gone when the result changes
MCValueRef MCScriptResultGet(void);
// A value to keep. False if there is no result (yet), as before X_open
bool MCScriptResultCopy(MCValueRef& r_value);

// For externals, which hold on to the variable itself (externalv1.cpp). It stays the
// same one as long as there is a result
MCVariable *MCScriptResultGetVariable(void);

////////////////////////////////////////////////////////////////////////////////

// A script has called a handler, which has ended without an error. What a script gets
// from it depends on how it returned:
//
//                       called as a command          called as a function
//   return x            the result is x              its value is x, as is the result
//   return x for value  it is x, the result empty    its value is x, the result empty
//   return x for error  it is empty, the result x    its value is empty, the result x

void MCScriptResultFinishCommand(MCExecContext& ctxt);
void MCScriptResultFinishFunction(MCExecContext& ctxt, MCExecValue& r_value);

////////////////////////////////////////////////////////////////////////////////

// While there is one of these, others can use the result, which is clear when it is made:
// a script of the debugger, or a message that comes in while a Mac's window is updated.
// After it, the result is what it was before.
class MCScriptResultKeeper
{
public:
	MCScriptResultKeeper(void);
	~MCScriptResultKeeper(void);

private:
	MCScriptResultKeeper(const MCScriptResultKeeper&);
	MCScriptResultKeeper& operator = (const MCScriptResultKeeper&);

	MCExecValue m_value;
	int m_mode;
};

////////////////////////////////////////////////////////////////////////////////

#endif
