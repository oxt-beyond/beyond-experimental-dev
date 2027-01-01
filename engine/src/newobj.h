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

#ifndef __OXT_NEW_OBJECT__
#define __OXT_NEW_OBJECT__

//
// create new script objects
//
class OXTStatement;
class OXTExpression;

extern OXTStatement *OXTN_new_statement(int2 which);
extern OXTExpression *OXTN_new_function(int2 which);
extern OXTExpression *OXTN_new_operator(int2 which);

// What reads a chunk ("word 2 of tText", "field 1"), and a property ("the width of me")
extern OXTExpression *OXTN_new_chunk(void);
extern OXTExpression *OXTN_new_property(void);

// The command and the function that only the Mac has (mac-seticon.cpp)
extern OXTStatement *OXTNewMacSetIconCommand(void);
extern OXTExpression *OXTNewMacSetIconFunction(void);

// The compiler knows the words of the language, but not what each command, function and
// property is: those are all over the engine. It gets them from here, but for the loops,
// operators and functions that are the language's own (syntaxfactory.cpp). The engine's own
// list is in newobj.cpp, and a test can have another.
class OXTSyntaxFactory
{
public:
	virtual OXTStatement *NewStatement(int2 which) = 0;
	virtual OXTExpression *NewFunction(int2 which) = 0;
	virtual OXTExpression *NewOperator(int2 which) = 0;
	virtual OXTExpression *NewChunk(void) = 0;
	virtual OXTExpression *NewProperty(void) = 0;

protected:
	// (nobody deletes one)
	~OXTSyntaxFactory(void) = default;
};

// As long as there is none, there are no others than the language's own
void OXTSyntaxSetFactory(OXTSyntaxFactory *p_factory);

#endif
