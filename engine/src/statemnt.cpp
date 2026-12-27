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

#include "scriptpt.h"
#include "statemnt.h"
#include "chunk.h"
#include "param.h"

////////////////////////////////////////////////////////////////////////////////

MCStatement::MCStatement()
{
	line = pos = 0;
	next = NULL;
}

MCStatement::~MCStatement()
{}

Parse_stat MCStatement::parse(MCScriptPoint &sp)
{
	initpoint(sp);
	return PS_NORMAL;
}

void MCStatement::exec_ctxt(MCExecContext&)
{
	fprintf(stderr, "ERROR: exec method for statement not implemented properly\n");
}

uint4 MCStatement::linecount()
{
	return 1;
}

uint4 MCStatement::countlines(MCStatement *stmp)
{
	uint4 count = 0;
	while (stmp != NULL)
	{
		count += stmp->linecount();
		stmp = stmp->getnext();
	}
	return count;
}

// OXT-Beyond: Statements that are in one which is being deleted (in an "if", a "try") wait
//   here until it is gone, and are not deleted by it: a script can have more of them in
//   each other than there is room for on the stack.
static MCStatement *s_waiting_statements = nil;
static bool s_deleting_statements = false;

void MCStatement::deletestatements(MCStatement *start)
{
	if (start == nil)
		return;

	if (s_deleting_statements)
	{
		MCStatement *t_last = start;
		while (t_last -> next != nil)
			t_last = t_last -> next;
		t_last -> next = s_waiting_statements;
		s_waiting_statements = start;
		return;
	}

	s_deleting_statements = true;
	s_waiting_statements = start;
	while (s_waiting_statements != nil)
	{
		MCStatement *t_statement = s_waiting_statements;
		s_waiting_statements = t_statement -> next;
		delete t_statement;
	}
	s_deleting_statements = false;
}

void MCStatement::deletetargets(MCChunk **targets)
{
	MCChunk *t1ptr = *targets;
	*targets = NULL;
	while (t1ptr != NULL)
	{
		MCChunk *t2ptr = t1ptr;
		t1ptr = t1ptr->next;
		delete t2ptr;
	}
}

Parse_stat MCStatement::gettargets(MCScriptPoint &sp, MCChunk **targets,
                                   Boolean forset)
{
	Boolean needchunk = False;
	MCChunk *pptr = NULL;
	while (True)
	{
		if (sp.skip_token(SP_COMMAND, TT_ELSE, S_UNDEFINED) == PS_NORMAL)
		{
			sp.backup();
			return PS_NORMAL;
		}
		Symbol_type type;
		switch (sp.next(type))
		{
		case PS_NORMAL:
			sp.backup();
			break;
		case PS_ERROR:
			return PS_ERROR;
		case PS_EOL:
		case PS_EOF:
			if (needchunk)
			{
				sp.adderror(PE_STATEMENT_BADCHUNK);
				return PS_ERROR;
			}
			return PS_NORMAL;
		default:
			sp.backup();
			return PS_NORMAL;
		}
		MCChunk *newptr = new (nothrow) MCChunk(forset);
		if (newptr->parse(sp, False) != PS_NORMAL)
		{
			delete newptr;
			sp.adderror(PE_STATEMENT_BADCHUNK);
			return PS_ERROR;
		}
		if (pptr == NULL)
			*targets = pptr = newptr;
		else
		{
			pptr->next = newptr;
			pptr = pptr->next;
		}
		if (sp.skip_token(SP_COMMAND, TT_ELSE, S_UNDEFINED) == PS_NORMAL
		        || sp.skip_token(SP_FACTOR, TT_TO, PT_TO) == PS_NORMAL)
		{
			sp.backup();
			return PS_NORMAL;
		}
		switch (sp.skip_token(SP_FACTOR, TT_BINOP, O_AND))
		{
		case PS_NORMAL:
			break;
		case PS_EOL:
		case PS_EOF:
			return PS_NORMAL;
		default:
			sp.adderror(PE_STATEMENT_NOTAND);
			return PS_ERROR;
		}
		needchunk = True;
	}
	return PS_NORMAL;
}

Parse_stat MCStatement::getparams(MCScriptPoint &sp, MCParameter **params)
{
	Boolean needparam = False;
	MCParameter *pptr = NULL;
	while (True)
	{
		if (sp.skip_token(SP_COMMAND, TT_ELSE, S_UNDEFINED) == PS_NORMAL)
		{
			sp.backup();
			return PS_NORMAL;
		}
		Symbol_type type;
		switch (sp.next(type))
		{
		case PS_NORMAL:
			sp.backup();
			break;
		case PS_ERROR:
			return PS_ERROR;
		case PS_EOL:
		case PS_EOF:
			if (needparam)
			{
				sp.adderror(PE_STATEMENT_BADPARAM);
				return PS_ERROR;
			}
			return PS_NORMAL;
		default:
			sp.backup();
			return PS_NORMAL;
		}
		MCParameter *newptr = new (nothrow) MCParameter;
		if (newptr->parse(sp) != PS_NORMAL)
		{
			delete newptr;
			sp.adderror(PE_STATEMENT_BADPARAM);
			return PS_ERROR;
		}
		if (pptr == NULL)
			*params = pptr = newptr;
		else
		{
			pptr->setnext(newptr);
			pptr = newptr;
		}
		if (sp.skip_token(SP_COMMAND, TT_ELSE, S_UNDEFINED) == PS_NORMAL)
		{
			sp.backup();
			return PS_NORMAL;
		}
		switch (sp.next(type))
		{
		case PS_NORMAL:
			break;
		case PS_EOL:
		case PS_EOF:
			return PS_NORMAL;
		default:
			sp.adderror(PE_STATEMENT_NOTSEP);
			return PS_ERROR;
		}
		if (type != ST_SEP)
		{
			sp.adderror(PE_STATEMENT_BADSEP);
			return PS_ERROR;
		}
		needparam = True;
	}
	return PS_NORMAL;
}

Parse_stat MCStatement::getmods(MCScriptPoint &sp, uint2 &mstate)
{
	Symbol_type type;
	const LT *te;

	while (True)
	{
		if (sp.next(type) != PS_NORMAL)
		{
			sp.adderror(PE_STATEMENT_NOKEY);
			return PS_ERROR;
		}
		if (sp.lookup(SP_FACTOR, te) != PS_NORMAL || te->type != TT_FUNCTION)
		{
			sp.adderror(PE_STATEMENT_BADKEY);
			return PS_ERROR;
		}
		switch (te->which)
		{
		case F_COMMAND_KEY:
			mstate |= MS_CONTROL;
			break;
		case F_CONTROL_KEY:
			mstate |= MS_MAC_CONTROL;
			break;
		case F_OPTION_KEY:
			mstate |= MS_MOD1;
			break;
		case F_SHIFT_KEY:
			mstate |= MS_SHIFT;
			break;
		default:
			sp.adderror(PE_STATEMENT_BADKEY);
			return PS_ERROR;
		}
		if (sp.skip_token(SP_COMMAND, TT_ELSE, S_UNDEFINED) == PS_NORMAL)
		{
			sp.backup();
			return PS_NORMAL;
		}
		switch (sp.next(type))
		{
		case PS_NORMAL:
			break;
		case PS_EOL:
		case PS_EOF:
			return PS_NORMAL;
		default:
			sp.adderror(PE_STATEMENT_BADSEP);
			return PS_ERROR;
		}
		if (type != ST_SEP)
		{
			sp.adderror(PE_STATEMENT_BADSEP);
			return PS_ERROR;
		}
	}
	return PS_NORMAL;
}

Parse_stat MCStatement::gettime(MCScriptPoint &sp, MCExpression **in,
                                Functions &units)
{
	if (sp.skip_token(SP_FACTOR, TT_IN) == PS_NORMAL)
	{
		if (sp.parseexp(False, True, in) != PS_NORMAL)
		{
			sp.adderror(PE_STATEMENT_BADINEXP);
			return PS_ERROR;
		}
		if (sp.skip_token(SP_FACTOR, TT_FUNCTION, F_MILLISECS) == PS_NORMAL)
			units = F_MILLISECS;
		else
			if (sp.skip_token(SP_FACTOR, TT_FUNCTION, F_SECONDS) == PS_NORMAL
			        || sp.skip_token(SP_FACTOR, TT_CHUNK, CT_SECOND) == PS_NORMAL)
				units = F_SECONDS;
			else
				if (sp.skip_token(SP_FACTOR, TT_FUNCTION, F_TICKS) == PS_NORMAL)
					units = F_TICKS;
				else
					units = F_TICKS;
	}
	return PS_NORMAL;
}

void MCStatement::initpoint(MCScriptPoint &sp)
{
	line = sp.getline();
	pos = sp.getpos();
}

////////////////////////////////////////////////////////////////////////////////
