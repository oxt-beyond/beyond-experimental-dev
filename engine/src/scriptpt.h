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

#include "oxterror.h"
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

class OXTScriptPoint
{
    OXTDataRef utf16_script;
    uint32_t length;

	OXTObject *curobj;
	OXTHandlerlist *curhlist;
	OXTHandler *curhandler;
	const unichar_t *curptr;
	const unichar_t *tokenptr;
	const unichar_t *backupptr;
    const unichar_t *endptr;
	OXTString token;
	OXTNameRef token_nameref;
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
	// keys and values is read (OXTArrayLiteral): a colon is then a token by
	// itself, and ends the key's expression
	bool m_key_colon;

	// OXT-Beyond: false where a "[" or "{" begins no literal array
	// (OXTArrayLiteral): in text that is worked out only if it compiles,
	// and left as text otherwise (OXTExecContext::eval's p_text)
	bool m_literal_arrays;

	// OXT-Beyond: true while the expression of a constant is read
	// (OXTLocaltoken::parse): a script-level constant is then found by its
	// name outside a handler too (lookupconstant)
	bool m_constant_expression;

	// OXT-Beyond: multi-line text, a literal between lines of three
	// quotes (readtext). Its value is not the script's text from one quote
	// to the other, as another literal's is (token), so it is kept here,
	// nil for every other token. A token across lines moves line too, which
	// backup() puts back: how many lines the token crossed (0 for any other
	// token) and the line and position it starts at, for the token now read
	// and the one before it (tokenptr, backupptr)
	OXTStringRef m_text_value;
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
	void copytext(const OXTScriptPoint &sp);
	void takescript(OXTStringRef p_script);

public:
	OXTScriptPoint(OXTScriptPoint &sp);
    OXTScriptPoint(OXTObject *, OXTHandlerlist *, OXTDataRef utf8_script);
    OXTScriptPoint(OXTObject *, OXTHandlerlist *, OXTStringRef utf8_script);
    OXTScriptPoint(OXTExecContext &ctxt);
    OXTScriptPoint(OXTExecContext &ctxt, OXTStringRef p_string);
	OXTScriptPoint(OXTStringRef p_string);

	~OXTScriptPoint();
	OXTScriptPoint& operator=(const OXTScriptPoint& sp);

	// OXT-Beyond: puts this script point exactly where sp is, as the copy
	// constructor and operator= do not quite (they leave out length, and
	// the copy constructor the token's name; operator= leaves out escapes
	// and the tag state). OXTNewSyntaxRetry reads a script again from here
	void restore(const OXTScriptPoint &sp);

	// OXT-Beyond: writes down why the script does not compile: at the token that was
	// read last, or at another place
	void adderror(uint2 p_error)
	{
		OXTperror->add(p_error, *this);
	}
	void adderror(uint2 p_error, uint2 p_line, uint2 p_pos)
	{
		OXTperror->add(p_error, p_line, p_pos);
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

	// Whether the token it has just read is one of the names of "the
	// microseconds" (OXTMicrosecs): microseconds, microsecond, microsecs or
	// microsec, as "the milliseconds" has four. They are no keywords, so
	// that variables, handlers and custom properties keep them: parseexp
	// ("the microseconds") and OXTProperty::parse ("the long microseconds")
	// read them only after "the", where the expression failed to parse
	// before, and only where what holds them did not compile without them
	// (OXTNewSyntax)
	bool token_is_microseconds(void);

	OXTNameRef gettoken_nameref(void);
	OXTStringRef gettoken_stringref(void);

	OXTObject *getobj()
	{
		return curobj;
	}
	void sethandler(OXTHandler *h)
	{
		curhandler = h;
	}
	OXTHandler *gethandler()
	{
		return curhandler;
	}
	OXTHandlerlist *gethlist()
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
        OXTAssert(uindex_t(index) == index);
        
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
	Parse_stat lookupconstant(OXTExpression **);
	Parse_stat skip_token(Script_point, Token_type, uint2 n = 0);

	// OXT-Beyond: whether the line whose first token was read last gives the
	// handlers of the script other names:
	//
	//   alias "rev*" for "oxt*"
	//   alias "revCopyFile" for "oxtCopyFile"
	//
	// With the first one the script's oxtCopyFile is its revCopyFile too, and
	// so for each handler whose name begins with oxt. An engine that does not
	// know such a line leaves it out, as it does each line between the handlers
	// that declares nothing. So this is no more than a look at the line: any
	// other line that begins with "alias" is still left out, whatever it has.
	bool readalias(OXTStringRef& r_other, OXTStringRef& r_name);
	OXTExpression *insertfactor(OXTExpression *nfact, OXTExpression *&cfact,
	                           OXTExpression **top);
	OXTExpression *insertbinop(OXTExpression *nfact, OXTExpression *&cfact,
	                          OXTExpression **top);
	Parse_stat parseexp(Boolean single, Boolean items, OXTExpression **);
	
	// OXT-Beyond: Whether there is no room on the stack to read one more thing in a thing
	// (an expression in an expression, a "try" in a "try"). Then the error is added too.
	OXT_CALL_STACK_MARKED bool istoodeep(void)
	{
		OXT_CALL_STACK_MARK(t_here);
		return istoodeep(t_here);
	}
	bool istoodeep(void *p_here);
	
	// Search for an existing variable in scope, returning an error if it
	// doesn't exist.
	Parse_stat findvar(OXTNameRef name, OXTVarref** r_var);

	// Search for an existing variable in scope, creating one if it doesn't
	// exist.
	Parse_stat findnewvar(OXTNameRef name, OXTNameRef init, OXTVarref** r_var);

	// Search for an existing variable in scope, creating a uql-var if it
	// doesn't exist. A uql-var starts off with the same content as its
	// name, but as soon as its used as a container becomes empty.
	Parse_stat finduqlvar(OXTNameRef name, OXTVarref** r_var);
    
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

private:
	// OXT-Beyond: the parts of parseexp
	struct Expression;
	Parse_stat parseexp_next(Expression& x_exp);
	void parseexp_add(Expression& x_exp, OXTExpression *p_value);
	Parse_stat parseexp_matches(Expression& x_exp);
	Parse_stat parseexp_as(Expression& x_exp);
	Parse_stat parseexp_number(Expression& x_exp);
	Parse_stat parseexp_text(Expression& x_exp);
	Parse_stat parseexp_comma(Expression& x_exp);
	Parse_stat parseexp_array(Expression& x_exp, bool p_with_keys);
	Parse_stat parseexp_keyword(Expression& x_exp, const LT *te);
	Parse_stat parseexp_closing_bracket(Expression& x_exp);
	Parse_stat parseexp_unary(Expression& x_exp, uint2 p_which);
	Parse_stat parseexp_sign(Expression& x_exp, uint2 p_which);
	Parse_stat parseexp_binary(Expression& x_exp, uint2 p_which);
	Parse_stat parseexp_chunk(Expression& x_exp);
	Parse_stat parseexp_function(Expression& x_exp, uint2 p_which);
	Parse_stat parseexp_property(Expression& x_exp);
	OXTExpression *parseexp_try_property(Expression& x_exp, const OXTScriptPoint& p_start);
	Parse_stat parseexp_name_after_the(Expression& x_exp);
	Parse_stat parseexp_name(Expression& x_exp);
};

// The words that name a property after "the", though the parser's tables have them as something
// else: "the url" of a widget, where "url" begins a chunk. Which property such a word is, and
// the word of such a property. (False if it is none of them)
extern bool lookup_property_override(const LT& p_lt, Properties &r_property);
extern bool lookup_property_override_name(uint16_t p_property, OXTNameRef &r_name);

// OXT-Beyond: the syntax from HyperXTalk ("the microseconds", and the
// "matches wildcard" and "matches regex" operator) uses no reserved word,
// so it can be read only where it gives a meaning to something that had
// none. But a line could mean something else before: "get tText matches
// wildcard (tPattern)" was "get tText", then a call of a handler named
// matches, with the value of a function named wildcard. So that every
// script that compiled before compiles as it did, the parser reads each
// handler, "do" script, "value" expression and line at a server script's
// top level without that syntax first, and with it only if that failed
// after meeting it (OXTNewSyntaxRetry). Where the parser meets it, Read
// says whether it may read it there.
class OXTNewSyntax
{
public:
	// Whether the parser may read the syntax from HyperXTalk at the place
	// it has reached. When it may not, this is noted, so that a failed
	// reading is tried again with the syntax (OXTNewSyntaxRetry::Again)
	static bool Read(void);

	// Notes that the reading met three quotes that open multi-line text
	// where it might not read it. That was always an error, a quote the
	// line ends inside, but one the parse of an expression stops before
	// and so goes on from: "return """" compiled, with that error
	// reported, as "return empty". A reading that met it is tried again
	// with the syntax (OXTNewSyntaxRetry::Failed)
	static void MetText(void);

	// Notes that a reading with the syntax could not read multi-line text
	// (no closing line, or a line indented less than it): the parse of an
	// expression stops before that error too, so the reading fails, and is
	// read as before once more (OXTNewSyntaxRetry::Failed)
	static void TextFailed(void);

private:
	friend class OXTNewSyntaxRetry;

	// Whether the syntax may be read: only in a second reading
	static bool s_read;
	// Whether the reading met the syntax where it might not read it
	static bool s_passed;
	// Whether it met multi-line text there (MetText), or, in a reading
	// with the syntax, multi-line text it could not read (TextFailed)
	static bool s_text;
};

// One reading of a part of a script, a handler for example, which is read
// again with the syntax OXTNewSyntax gates when it fails after meeting that
// syntax. Each reading starts where the first did, as if none had been
// before it: at the same place in the script, with the parse and execution
// errors there were, and with only what was declared there (so that a
// "local" the first reading declared is no duplicate in the second). If
// the second reading fails too, the part is read a third time without the
// syntax, and fails just as the first did: the same errors, at the same
// place, with the same declarations. Make one where the first reading
// starts:
//
//   OXTNewSyntaxRetry t_retry(sp);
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
class OXTNewSyntaxRetry
{
public:
	OXTNewSyntaxRetry(OXTScriptPoint &sp);
	~OXTNewSyntaxRetry(void);

	// Whether a reading failed, p_stat being what it gave: it did not
	// compile, or (the first) it met multi-line text, which it read as an
	// error (OXTNewSyntax::MetText), or (the second) it met multi-line text
	// it could not read (OXTNewSyntax::TextFailed). The second reading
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

	OXTScriptPoint &m_sp;

	// Where the first reading starts
	OXTScriptPoint m_start;

	// The errors there: OXTperror and OXTeerror, each nil if it held nothing
	// (OXTNewSyntaxKeepError)
	OXTError *m_errors[2];

	// What was declared there: the newest global, and the
	// counts of the variables, constants and globals of the handler and the
	// handler list sp declares them in
	OXTVariable *m_globals;
	OXTHandler *m_handler;
	uindex_t m_handler_declarations[3];
	OXTHandlerlist *m_hlist;
	uindex_t m_hlist_declarations[3];

	// OXTNewSyntax's state outside this reading
	bool m_outer_read;
	bool m_outer_passed;
	bool m_outer_text;

	// Whether the first reading met multi-line text (OXTNewSyntax::MetText),
	// and, if so, the errors the second reading left and where it stopped
	// (Undo, Finish)
	bool m_first_text;
	bool m_have_second;
	OXTError *m_second_errors;
	OXTScriptPoint m_second;
};
#endif

