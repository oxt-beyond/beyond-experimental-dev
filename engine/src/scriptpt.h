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
   Seth Morrow (2026), Mark Wieder (2026) and Emily-Elizabeth Howard (2026);
   its Git history and CHANGELOG.md say what changed. */

//
// Script class declarations
//
#ifndef	SCRIPTPOINT_H
#define	SCRIPTPOINT_H

#include "mcerror.h"
#include "callstack.h"

typedef struct
{
	const char *token;
	Token_type type;
	uint2 which;
}
LT;

typedef enum {
    kCValueTypeReal,
    kCValueTypeInteger,
    kCValueTypeString,
    kCValueTypeNull,
    kCValueTypeEmpty,
    kCValueTypeTrue,
    kCValueTypeFalse,
    kCValueTypeInfinity
} CvalueType;

struct Cvalue
{
    /* Each constructor is labelled constexpr so that it should be
     * evaluated at compile time. Overloading is used to infer the
     * type to use, based on the second argument. */
    
    constexpr Cvalue(const char *p_token, integer_t p_integer)
        : token(p_token),
          type(kCValueTypeInteger),
          integer(p_integer)
    {
    }
    
    constexpr Cvalue(const char *p_token, double p_real)
        : token(p_token),
          type(kCValueTypeReal),
          real(p_real)
    {
    }
    
    constexpr Cvalue(const char *p_token, const char *p_string)
        : token(p_token),
          type(kCValueTypeString),
          string(p_string)
    {
    }
    
    /* As CvalueType is an explicit enum type distinct from the other
     * value types, we can use that to construct a Cvalue with explicit
     * type. Note: As this is a constexpr constructor *all* fields must be
     * initialized, we choose integer = 0 for the union in this case. */
    
    constexpr Cvalue(const char *p_token, CvalueType p_type)
        : token(p_token),
          type(p_type),
          integer(0)
    {
    }
    
    const char *token;
    CvalueType type;
    union
    {
        double real;
        integer_t integer;
        const char *string;
    };
};

class MCScriptPoint
{
    MCDataRef utf16_script;
    uint32_t length;

	MCObject *curobj;
	MCHandlerlist *curhlist;
	MCHandler *curhandler;
	const unichar_t *curptr;
	const unichar_t *tokenptr;
	const unichar_t *backupptr;
    const unichar_t *endptr;
	MCString token;
	MCNameRef token_nameref;
	uint2 line;
	uint2 pos;
	Boolean escapes;
	Symbol_type m_type;
	
    codepoint_t codepoint;
    uint1 curlength;
    
	// MW-2011-06-23: If this is true, then we parse the script in 'tag' mode.
	Boolean tagged;
	// MW-2011-06-23: This is true if we are currently consuming tokens inside
	//   a <?rev tag.
	Boolean in_tag;
	// MW-2011-06-23: This is true if we backed up over a tag change point.
	Boolean was_in_tag;

	// OXT-Beyond: true while the key of an element of a literal array of
	// keys and values is read (MCArrayLiteral): a colon is then a token by
	// itself, and ends the key's expression
	bool m_key_colon;

	// OXT-Beyond: false where a "[" or "{" begins no literal array
	// (MCArrayLiteral): in text that is worked out only if it compiles,
	// and left as text otherwise (MCExecContext::eval's p_text)
	bool m_literal_arrays;

	// OXT-Beyond: true while the expression of a constant is read
	// (MCLocaltoken::parse): a script-level constant is then found by its
	// name outside a handler too (lookupconstant)
	bool m_constant_expression;

	// OXT-Beyond: multi-line text, a literal between lines of three
	// quotes (readtext). Its value is not the script's text from one quote
	// to the other, as another literal's is (token), so it is kept here,
	// nil for every other token. A token across lines moves line too, which
	// backup() puts back: how many lines the token crossed (0 for any other
	// token) and the line and position it starts at, for the token now read
	// and the one before it (tokenptr, backupptr)
	MCStringRef m_text_value;
	uint2 m_text_lines;
	uint2 m_text_line;
	uint2 m_text_pos;
	uint2 m_prev_text_lines;
	uint2 m_prev_text_line;
	uint2 m_prev_text_pos;

	// OXT-Beyond: reads multi-line text, the quote it opens with just read
	// (curptr is at the second of the three); see scriptpt.cpp
	bool opensText(void);
	Parse_stat readtext(const unichar_t *p_startptr);
	void inittext(void);
	void copytext(const MCScriptPoint &sp);

public:
	MCScriptPoint(MCScriptPoint &sp);
    MCScriptPoint(MCObject *, MCHandlerlist *, MCDataRef utf8_script);
    MCScriptPoint(MCObject *, MCHandlerlist *, MCStringRef utf8_script);
    MCScriptPoint(MCExecContext &ctxt);
    MCScriptPoint(MCExecContext &ctxt, MCStringRef p_string);
	MCScriptPoint(MCStringRef p_string);

	~MCScriptPoint();
	MCScriptPoint& operator=(const MCScriptPoint& sp);

	// OXT-Beyond: puts this script point exactly where sp is, as the copy
	// constructor and operator= do not quite (they leave out length, and
	// the copy constructor the token's name; operator= leaves out escapes
	// and the tag state). MCNewSyntaxRetry reads a script again from here
	void restore(const MCScriptPoint &sp);

	// OXT-Beyond: writes down why the script does not compile: at the token that was
	// read last, or at another place
	void adderror(uint2 p_error)
	{
		MCperror->add(p_error, *this);
	}
	void adderror(uint2 p_error, uint2 p_line, uint2 p_pos)
	{
		MCperror->add(p_error, p_line, p_pos);
	}

	void allowescapes(Boolean which)
	{
		escapes = which;
	}

	// OXT-Beyond: whether a key of a literal array is being read (m_key_colon)
	bool getkeycolon(void) const
	{
		return m_key_colon;
	}
	void setkeycolon(bool p_key_colon)
	{
		m_key_colon = p_key_colon;
	}

	// OXT-Beyond: whether literal arrays are read (m_literal_arrays)
	bool getliteralarrays(void) const
	{
		return m_literal_arrays;
	}
	void setliteralarrays(bool p_literal_arrays)
	{
		m_literal_arrays = p_literal_arrays;
	}

	// OXT-Beyond: whether a constant's expression is read
	// (m_constant_expression)
	bool getconstantexpression(void) const
	{
		return m_constant_expression;
	}
	void setconstantexpression(bool p_constant_expression)
	{
		m_constant_expression = p_constant_expression;
	}
	
	// MW-2009-03-03: If allowtags is true then we use PHP style tagged parsing,
	//   producing a ST_DATA token in between valid tags.
	void allowtags(Boolean which)
	{
		tagged = which;
	}

	uint2 getline()
	{
		return line;
	}
	void setline(uint2 l)
	{
		line = l;
	}
	ptrdiff_t getpos()
	{
		return pos > (curptr - backupptr)
		       ?  pos - (curptr - backupptr) : 1;
	}
	bool token_is_cstring(const char *p_cstring);

	MCNameRef gettoken_nameref(void);
	MCStringRef gettoken_stringref(void);

	MCObject *getobj()
	{
		return curobj;
	}
	void sethandler(MCHandler *h)
	{
		curhandler = h;
	}
	MCHandler *gethandler()
	{
		return curhandler;
	}
	MCHandlerlist *gethlist()
	{
		return curhlist;
	}

	const unichar_t *getcurptr(void)
	{
		return curptr;
	}
    
    uindex_t getindex(void)
    {
        // Warning: explicitly truncated to a uindex_t
        // This imposes a limit of 4GB on scripts
        size_t index = (const unichar_t *)token . getstring() + length - endptr;
        MCAssert(uindex_t(index) == index);
        
        return uindex_t(index);
    }
    
    bool is_eol()
    {
        Symbol_type t_dummy;
        Parse_stat t_stat = next(t_dummy);
        backup();
        return t_stat == PS_EOL;
    }

	Parse_stat skip_space();
	Parse_stat skip_eol();
	Parse_stat backup();
	Parse_stat next(Symbol_type &type);
	Parse_stat nexttoken();
	void cleartoken(void);
	Parse_stat lookup(Script_point, const LT *&);
    bool constantnameconvertstoconstantvalue();
	Parse_stat lookupconstant(MCExpression **);
	Parse_stat skip_token(Script_point, Token_type, uint2 n = 0);
	MCExpression *insertfactor(MCExpression *nfact, MCExpression *&cfact,
	                           MCExpression **top);
	MCExpression *insertbinop(MCExpression *nfact, MCExpression *&cfact,
	                          MCExpression **top);
	Parse_stat parseexp(Boolean single, Boolean items, MCExpression **);
	
	// OXT-Beyond: Whether there is no room on the stack to read one more thing in a thing
	// (an expression in an expression, a "try" in a "try"). Then the error is added too.
	MC_CALL_STACK_MARKED bool istoodeep(void)
	{
		MCCallStackMark t_here;
		return istoodeep(&t_here);
	}
	bool istoodeep(void *p_here);
	
	// Search for an existing variable in scope, returning an error if it
	// doesn't exist.
	Parse_stat findvar(MCNameRef name, MCVarref** r_var);

	// Search for an existing variable in scope, creating one if it doesn't
	// exist.
	Parse_stat findnewvar(MCNameRef name, MCNameRef init, MCVarref** r_var);

	// Search for an existing variable in scope, creating a uql-var if it
	// doesn't exist. A uql-var starts off with the same content as its
	// name, but as soon as its used as a container becomes empty.
	Parse_stat finduqlvar(MCNameRef name, MCVarref** r_var);
    
    Symbol_type gettype(codepoint_t p_codepoint);
    
    // A codepoint can be an initial character of an identifier if it
    // - has type ST_ID
    // - is a Unicode letter
    // It can be part of an identifier if it can be an initial character, or it
    // - has type ST_NUM
    // - is a Unicode digit
    // - is a Unicode combining mark
    // - is a Unicode connector punctuation mark
    bool is_identifier(codepoint_t p_codepoint, bool p_initial);
    
    // Increment the index
    void advance(uindex_t number = 1);
    
    codepoint_t getcurrent();
    codepoint_t getnext();
    codepoint_t getcodepointatindex(uindex_t index);
    
    void setcurptr(const unichar_t *ptr);
    
private:
    bool lookupconstantintable(int& r_position);
};

// OXT-Beyond: the syntax from HyperXTalk ("the microseconds", and the
// "matches wildcard" and "matches regex" operator) uses no reserved word,
// so it can be read only where it gives a meaning to something that had
// none. But a line could mean something else before: "get tText matches
// wildcard (tPattern)" was "get tText", then a call of a handler named
// matches, with the value of a function named wildcard. So that every
// script that compiled before compiles as it did, the parser reads each
// handler, "do" script, "value" expression and line at a server script's
// top level without that syntax first, and with it only if that failed
// after meeting it (MCNewSyntaxRetry). Where the parser meets it, Read
// says whether it may read it there.
class MCNewSyntax
{
public:
	// Whether the parser may read the syntax from HyperXTalk at the place
	// it has reached. When it may not, this is noted, so that a failed
	// reading is tried again with the syntax (MCNewSyntaxRetry::Again)
	static bool Read(void);

	// Notes that the reading met three quotes that open multi-line text
	// where it might not read it. That was always an error, a quote the
	// line ends inside, but one the parse of an expression stops before
	// and so goes on from: "return """" compiled, with that error
	// reported, as "return empty". A reading that met it is tried again
	// with the syntax (MCNewSyntaxRetry::Failed)
	static void MetText(void);

	// Notes that a reading with the syntax could not read multi-line text
	// (no closing line, or a line indented less than it): the parse of an
	// expression stops before that error too, so the reading fails, and is
	// read as before once more (MCNewSyntaxRetry::Failed)
	static void TextFailed(void);

private:
	friend class MCNewSyntaxRetry;

	// Whether the syntax may be read: only in a second reading
	static bool s_read;
	// Whether the reading met the syntax where it might not read it
	static bool s_passed;
	// Whether it met multi-line text there (MetText), or, in a reading
	// with the syntax, multi-line text it could not read (TextFailed)
	static bool s_text;
};

// One reading of a part of a script, a handler for example, which is read
// again with the syntax MCNewSyntax gates when it fails after meeting that
// syntax. Each reading starts where the first did, as if none had been
// before it: at the same place in the script, with the parse and execution
// errors there were, and with only what was declared there (so that a
// "local" the first reading declared is no duplicate in the second). If
// the second reading fails too, the part is read a third time without the
// syntax, and fails just as the first did: the same errors, at the same
// place, with the same declarations. Make one where the first reading
// starts:
//
//   MCNewSyntaxRetry t_retry(sp);
//   <first reading>
//   if (<it failed> && t_retry . Again())
//   {
//       <delete what it made>, <second reading>
//       if (<that failed>)
//           <delete what it made>, t_retry . Undo(), <third reading>
//   }
//
// The parse does not run script, so one reading is never inside another;
// if one were, it would read the inner part without the syntax first too.
class MCNewSyntaxRetry
{
public:
	MCNewSyntaxRetry(MCScriptPoint &sp);
	~MCNewSyntaxRetry(void);

	// Whether a reading failed, p_stat being what it gave: it did not
	// compile, or (the first) it met multi-line text, which it read as an
	// error (MCNewSyntax::MetText), or (the second) it met multi-line text
	// it could not read (MCNewSyntax::TextFailed). The second reading
	// starts with "if Failed(...) and Again()", the third with "if
	// Failed(...)" and Undo()
	bool Failed(Parse_stat p_stat) const;

	// After the first reading failed: whether it met the syntax, and so is
	// to be read again with it. If so, all is as it was where it started
	bool Again(void);

	// After the second reading failed and what it made has been deleted:
	// all is as it was where the first reading started, and the syntax is
	// not read, for the third reading
	void Undo(void);

	// After the third reading, of a handler or a declaration in a script
	// (not of "do" or "value"), p_stat being what it gave. Where it failed
	// as the first did and the first met multi-line text, which every
	// engine before read as a quote the line ends inside, the errors are
	// the second reading's: the script never compiled, and a mistake in a
	// handler that holds such text is reported where it is, not at the
	// text's first line
	void Finish(Parse_stat p_stat);

private:
	// Puts sp, the errors and the declarations back as they were where the
	// first reading started
	void Rollback(void);

	MCScriptPoint &m_sp;

	// Where the first reading starts
	MCScriptPoint m_start;

	// The errors there: MCperror and MCeerror, each nil if it held nothing
	// (MCNewSyntaxKeepError), and MCerrorlock
	MCError *m_errors[2];
	int m_errorlock;

	// What was declared there: the newest global, and the
	// counts of the variables, constants and globals of the handler and the
	// handler list sp declares them in
	MCVariable *m_globals;
	MCHandler *m_handler;
	uindex_t m_handler_declarations[3];
	MCHandlerlist *m_hlist;
	uindex_t m_hlist_declarations[3];

	// MCNewSyntax's state outside this reading
	bool m_outer_read;
	bool m_outer_passed;
	bool m_outer_text;

	// Whether the first reading met multi-line text (MCNewSyntax::MetText),
	// and, if so, the errors the second reading left and where it stopped
	// (Undo, Finish)
	bool m_first_text;
	bool m_have_second;
	MCError *m_second_errors;
	MCScriptPoint m_second;
};
#endif

