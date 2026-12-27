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

//
// Keyword class declarations
//
#ifndef	KEYWORDS_H
#define	KEYWORDS_H

#include "statemnt.h"
#include "express.h"

class MCScriptPoint;
class MCExpression;

class MCGlobal : public MCStatement
{
public:
	virtual Parse_stat parse(MCScriptPoint &);
    virtual void exec_ctxt(MCExecContext &ctxt)
    {
	}
	virtual uint4 linecount()
	{
		return 0;
	}
};

class MCLocaltoken : public MCStatement
{
protected:
	Boolean constant;
public:
	virtual Parse_stat parse(MCScriptPoint &);
    virtual void exec_ctxt(MCExecContext &ctxt)
    {
	}
	virtual uint4 linecount()
	{
		return 0;
	}
};

class MCLocalVariable : public MCLocaltoken
{
public:
	MCLocalVariable()
	{
		constant = False;
	}
};

class MCLocalConstant : public MCLocaltoken
{
public:
	MCLocalConstant()
	{
		constant = True;
	}
};

class MCIf : public MCStatement
{
	MCExpression *cond;
	MCStatement *thenstatements;
	MCStatement *elsestatements;
	// OXT-Beyond: whether there is an "if" in it, which can have another in it
	bool m_has_if;
public:
	MCIf()
	{
		cond = NULL;
		thenstatements = NULL;
		elsestatements = NULL;
		m_has_if = false;
	}
	~MCIf();
	virtual Parse_stat parse(MCScriptPoint &);
	virtual void exec_ctxt(MCExecContext &ctxt);
	virtual uint4 linecount();
};

class MCRepeat : public MCStatement
{
	Repeat_form form;
	MCExpression *startcond;
	MCExpression *endcond;
	MCVarref *loopvar;
	real8 stepval;
	MCExpression *step;
	MCStatement *statements;
	File_unit each;
	// OXT-Beyond: the compile step's choice for the "with" form (parse).
	bool m_fast_counter;
public:
	MCRepeat();
	~MCRepeat();
	virtual Parse_stat parse(MCScriptPoint &);
	virtual void exec_ctxt(MCExecContext&);
	virtual uint4 linecount();
};

class MCExit : public MCStatement
{
	Exec_stat exit;
public:
	virtual Parse_stat parse(MCScriptPoint &sp);
	virtual void exec_ctxt(MCExecContext&);
	virtual uint4 linecount();
};

class MCNext : public MCStatement
{
public:
	virtual Parse_stat parse(MCScriptPoint &sp);
	virtual void exec_ctxt(MCExecContext&);
	virtual uint4 linecount();
};

class MCPass : public MCStatement
{
	Boolean all;
public:
	MCPass()
	{
		all = False;
	}
	virtual Parse_stat parse(MCScriptPoint &sp);
	virtual void exec_ctxt(MCExecContext&);
	virtual uint4 linecount();
};

class MCBreak : public MCStatement
{
public:
	virtual void exec_ctxt(MCExecContext&);
	virtual uint4 linecount();
};

// OXT-Beyond: A case of a switch: what is compared, and the number of the
//   statements before it.
struct MCSwitchCase
{
	MCExpression *value;
	uindex_t offset;
};

class MCSwitch : public MCStatement
{
	MCExpression *cond;
	MCSwitchCase *cases;
	MCStatement *statements;
	// (The number of the statements before it, or -1.)
	index_t defaultcase;
	uindex_t ncases;
	uindex_t m_case_room;
public:
	MCSwitch()
	{
		cond = NULL;
		cases = NULL;
		statements = NULL;
		defaultcase = -1;
		ncases = 0;
		m_case_room = 0;
	}
	~MCSwitch();
	virtual Parse_stat parse(MCScriptPoint &sp);
	virtual void exec_ctxt(MCExecContext &);
	virtual uint4 linecount();
};

class MCThrowKeyword : public MCStatement
{
	MCExpression *error;
public:
	MCThrowKeyword()
	{
		error = NULL;
	}
	~MCThrowKeyword();
	virtual Parse_stat parse(MCScriptPoint &sp);
	virtual void exec_ctxt(MCExecContext &);
	virtual uint4 linecount();
};

class MCTry : public MCStatement
{
	MCStatement *trystatements;
	MCStatement *catchstatements;
	MCStatement *finallystatements;
	MCVarref *errorvar;
public:
	MCTry()
	{
		trystatements = catchstatements = finallystatements = NULL;
		errorvar = NULL;
	}
	~MCTry();
	virtual Parse_stat parse(MCScriptPoint &);
	virtual void exec_ctxt(MCExecContext&);
	virtual uint4 linecount();
};

////////////////////////////////////////////////////////////////////////////////

class MCHandref
{
    MCNewAutoNameRef name;
    MCParameter *params;
    MCHandler *handler;
    struct
    {
        unsigned container_count : 16;
        bool resolved : 1;
        bool global_handler : 1;
    };

public:
    MCHandref(MCNameRef name);
    ~MCHandref(void);
    
    MCParameter** getparams(void) { return &params; }
    
    void parse(void);
    void exec(MCExecContext& ctxt, uint2 line, uint2 pos, bool is_function);
};

class MCComref : public MCStatement
{
    MCHandref command;
public:
    MCComref(MCNameRef n);
    virtual ~MCComref();
    virtual Parse_stat parse(MCScriptPoint &);
    virtual void exec_ctxt(MCExecContext&);
};

class MCFuncref : public MCExpression
{
    MCHandref function;
public:
    MCFuncref(MCNameRef);
    virtual ~MCFuncref();
    virtual Parse_stat parse(MCScriptPoint &, Boolean the);
    void eval_ctxt(MCExecContext& ctxt, MCExecValue& r_value);
};

////////////////////////////////////////////////////////////////////////////////

#endif
