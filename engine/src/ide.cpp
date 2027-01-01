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
   Tom Perry (2026); its Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"


#include "handler.h"
#include "scriptpt.h"
#include "newobj.h"
#include "cmds.h"
#include "chunk.h"
#include "param.h"
#include "oxterror.h"
#include "property.h"
#include "object.h"
#include "field.h"
#include "graphic.h"
#include "group.h"
#include "stack.h"
#include "dispatch.h"
#include "util.h"
#include "paragraf.h"
#include "variable.h"
#include "ide.h"
#include "hndlrlst.h"
#include "external.h"
#include "parentscript.h"
#include "osspec.h"
#include "card.h"
#include "keywords.h"

#include "exec-interface.h"
#include "exec-logic.h"

#include "globals.h"
#include "messagepath.h"
#include "nomemory.h"

// script flush <field chunk>
// script configure classes tExpr
// script configure operators tExpr
// script configure keywords tExpr
// script format (char|line) x to y of <field chunk>
// script colorize (char|line) x to y of <field chunk>
// script complete at char x of <field chunk>
// script tokenize <container>

class OXTIdeState
{
public:
	void SetCommentDelta(uint4 p_line, int1 p_delta);
	int1 GetCommentDelta(uint4 p_line) const;

	uint4 GetCommentNesting(uint4 p_line) const;

	static OXTIdeState *Find(OXTField *p_field);
	static void Flush(OXTField *p_field);

private:
	OXTIdeState(void);
	~OXTIdeState(void);

	OXTIdeState *f_next;
	OXTField *f_field;

	uint4 f_line_count;
	int1 *f_line_properties;

	// Cache for GetCommentNesting: stores the last queried line and its
	// computed nesting value. f_sum_cache_line == 0 means invalid.
	mutable uint4 f_sum_cache_line;
	mutable uint4 f_sum_cache_value;

	static OXTIdeState *s_states;
	static OXTIdeState *s_cache;
};

OXTIdeState *OXTIdeState::s_states = NULL;
OXTIdeState *OXTIdeState::s_cache = NULL;

OXTIdeState::OXTIdeState(void)
	: f_next(NULL), f_field(nullptr), f_line_count(0), f_line_properties(0),
	  f_sum_cache_line(0), f_sum_cache_value(0)
{
}

OXTIdeState::~OXTIdeState(void)
{
	// (made with realloc, in SetCommentDelta)
	free(f_line_properties);
}

OXTIdeState *OXTIdeState::Find(OXTField *p_field)
{
	if (s_cache != NULL && s_cache -> f_field == p_field)
		return s_cache;

	OXTIdeState *t_state;
	for(t_state = s_states; t_state != NULL; t_state = t_state -> f_next)
		if (t_state -> f_field == p_field)
		{
			s_cache = t_state;
			return t_state;
		}

	t_state = new (nothrow) OXTIdeState;
	t_state -> f_next = s_states;
	t_state -> f_field = p_field;
	s_states = t_state;

	s_cache = t_state;

	return t_state;
}

void OXTIdeState::Flush(OXTField *p_field)
{
	OXTIdeState *t_state;
	t_state = Find(p_field);
	if (t_state != NULL)
	{
		if (t_state == s_states)
			s_states = t_state -> f_next;
		else
		{
			OXTIdeState *t_previous;
			for(t_previous = s_states; t_previous -> f_next != t_state; t_previous = t_previous -> f_next)
				;
			t_previous -> f_next = t_state -> f_next;
		}

		if (t_state == s_cache)
			s_cache = NULL;

		delete t_state;
	}
}

void OXTIdeState::SetCommentDelta(uint4 p_line, int1 p_delta)
{
	if (p_line > f_line_count)
	{
		int1 *t_properties;
		t_properties = (int1 *)realloc(f_line_properties, sizeof(int1) * p_line);
		if (t_properties == nullptr)
		{
			OXTNoMemoryTellScript();
			return;
		}
		f_line_properties = t_properties;
		memset(f_line_properties + f_line_count, 0, p_line - f_line_count);
		f_line_count = p_line;
	}
	f_line_properties[p_line - 1] = p_delta;
	// Invalidate the nesting cache if the modified line falls within the
	// range whose sum was cached (lines 1..f_sum_cache_line-1).
	if (f_sum_cache_line > 0 && p_line < f_sum_cache_line)
	{
		f_sum_cache_line = 0;
		f_sum_cache_value = 0;
	}
}

int1 OXTIdeState::GetCommentDelta(uint4 p_line) const
{
	if (p_line > f_line_count)
		return 0;
	return f_line_properties[p_line - 1];
}

uint4 OXTIdeState::GetCommentNesting(uint4 p_line) const
{
	if (f_sum_cache_line == p_line)
		return f_sum_cache_value;
	uint4 t_nesting;
	t_nesting = 0;
	for(uint4 t_line = 1; t_line < p_line; t_line++)
		t_nesting += GetCommentDelta(t_line);
	f_sum_cache_line = p_line;
	f_sum_cache_value = t_nesting;
	return t_nesting;
}

///////////////////////////////////////////////////////////////////////////////

Parse_stat OXTIdeScriptAction::parse_target(OXTScriptPoint& p_script,OXTChunk*& r_target)
{
	Parse_stat t_status;
	t_status = PS_NORMAL;

	if (t_status == PS_NORMAL)
	{
		r_target = new (nothrow) OXTChunk(True);
		t_status = r_target -> parse(p_script, False);
	}
	
	return t_status;
}

Parse_stat OXTIdeScriptAction::parse_target_range(OXTScriptPoint& p_script, Chunk_term& r_type, OXTExpression*& r_start, OXTExpression*& r_end, OXTChunk*& r_target)
{
	Parse_stat t_status;
	t_status = PS_NORMAL;

	if (t_status == PS_NORMAL)
	{
		if (p_script . skip_token(SP_FACTOR, TT_CHUNK, CT_CHARACTER) == PS_NORMAL)
			r_type = CT_CHARACTER;
		else if (p_script . skip_token(SP_FACTOR, TT_CHUNK, CT_LINE) == PS_NORMAL)
			r_type = CT_LINE;
		else
			t_status = PS_ERROR;
	}

	if (t_status == PS_NORMAL)
		t_status = p_script . parseexp(False, False, &r_start);
	
	if (t_status == PS_NORMAL)
		t_status = p_script . skip_token(SP_FACTOR, TT_TO, PT_TO);

	if (t_status == PS_NORMAL)
		t_status = p_script . parseexp(False, False, &r_end);

	if (t_status == PS_NORMAL)
		t_status = p_script . skip_token(SP_FACTOR, TT_OF, PT_OF);

	if (t_status == PS_NORMAL)
		t_status = parse_target(p_script, r_target);

	return t_status;
}

bool OXTIdeScriptAction::eval_target(OXTExecContext &ctxt, OXTChunk *p_target, OXTField*& r_target)
{
    OXTObject *t_object;
    uint4 t_part;

    if (!p_target -> getobj(ctxt, t_object, t_part, True))
        return false;


    if (t_object ->	gettype() == CT_FIELD)
    {
        r_target = (OXTField *)t_object;
        return true;
    }
    else
    {
        ctxt . LegacyThrow(EE_CHUNK_BADOBJECTEXP);
        return false;
    }
}

bool OXTIdeScriptAction::eval_target_range(OXTExecContext& ctxt, OXTExpression *p_start, OXTExpression *p_end, OXTChunk *p_target, int4& r_start, int4& r_end, OXTField*& r_target)
{
    bool t_success;

    int4 t_start = 0;
    int4 t_end = 0;
    OXTField *t_target = nil;

    t_success = ctxt . EvalExprAsStrictInt(p_start, EE_OBJECT_NAN, t_start);

    if (t_success)
        t_success = ctxt . EvalExprAsStrictInt(p_end, EE_OBJECT_NAN, t_end);

    if (t_success)
        t_success = eval_target(ctxt, p_target, t_target);

    // OK-2008-04-25 : If the chunk specified evaluates to a char or line number less than zero,
    // throw an error. This fixes potential crash.
    if (t_start < 0 || t_end < 0)
    {
        ctxt . Throw();
        return false;
    }

    r_target = t_target;
    r_start = t_start;
    r_end = t_end;

    return t_success;
}

///////////////////////////////////////////////////////////////////////////////

OXTIdeScriptFlush::OXTIdeScriptFlush(void)
	: f_target(NULL)
{
}

OXTIdeScriptFlush::~OXTIdeScriptFlush(void)
{
	delete f_target;
}

Parse_stat OXTIdeScriptFlush::parse(OXTScriptPoint& p_script)
{
  Parse_stat t_status;
	t_status = PS_NORMAL;

	if (t_status == PS_NORMAL)
		t_status = parse_target(p_script, f_target);

    return t_status;
}

void OXTIdeScriptFlush::exec_ctxt(OXTExecContext &ctxt)
{
    OXTField *t_target;
    if (!eval_target(ctxt, f_target, t_target))
        return;

    OXTIdeState::Flush(t_target);
}

///////////////////////////////////////////////////////////////////////////////

enum OXTColourizeClass
{
	COLOURIZE_CLASS_NONE,
	COLOURIZE_CLASS_ERROR,
	COLOURIZE_CLASS_WHITESPACE,
	COLOURIZE_CLASS_CONTINUATION,
	COLOURIZE_CLASS_SEPARATOR,
	COLOURIZE_CLASS_SINGLE_COMMENT,
	COLOURIZE_CLASS_MULTI_COMMENT,
	COLOURIZE_CLASS_IDENTIFIER,
	COLOURIZE_CLASS_STRING,
	COLOURIZE_CLASS_NUMBER,
	COLOURIZE_CLASS_OPERATOR,
	COLOURIZE_CLASS_KEYWORD,

	__COLOURIZE_CLASS_COUNT__
};

struct OXTColourizeStyle
{
	uint4 references;
	uint2 attributes;
	OXTColor colour;
};

static OXTColourizeStyle *s_script_styles = NULL;
static uint4 s_script_style_count = 0;

static uint1 *s_script_class_styles = NULL;
static uint1 *s_script_keyword_styles = NULL;

// True if any style class carries non-plain text attributes (bold, italic,
// etc.), or did before it was configured again: the text may still have them
// then. When false every token style is plain, so the
// SetTextStyleOfCharChunk call in colourize_paragraph can be skipped entirely.
static bool s_any_script_style_has_attributes = false;

#define SCRIPT_STYLE_ATTRIBUTE_COUNT 7
static const char *s_script_style_attribute_names[] =
{
	"bold",
	"italic",
	"oblique",
	"box",
	"raised",
	"underline",
	"strikeout"
};

// OXT-Beyond: each has the normal weight and width, as a textStyle has. Without
// them the textStyle of an italic word began with "undefined".
static uint2 s_script_style_attribute_bits[] =
{
	FA_BOLD,
	FA_DEFAULT_STYLE | FA_ITALIC,
	FA_DEFAULT_STYLE | FA_OBLIQUE,
	FA_DEFAULT_STYLE | FA_BOX,
	FA_DEFAULT_STYLE | FA_3D_BOX,
	FA_DEFAULT_STYLE | FA_UNDERLINE,
	FA_DEFAULT_STYLE | FA_STRIKEOUT
};

static const char *s_script_class_names[] =
{
	"none",
	"error",
	"whitespace",
	"continuation",
	"separator",
	"singlecomment",
	"multicomment",
	"identifier",
	"literal",
	"number",
	"operator",
	"keyword"
};

typedef void (*OXTColourizeCallback)(void *p_context, OXTColourizeClass p_class, uint4 p_index, uint4 p_start, uint4 p_end);

#include "hashedstrings.cpp"

OXTIdeScriptConfigure::OXTIdeScriptConfigure(void)
	: f_type(TYPE_NONE),
		f_settings(NULL)
{
}

OXTIdeScriptConfigure::~OXTIdeScriptConfigure(void)
{
	delete f_settings;
}

Parse_stat OXTIdeScriptConfigure::parse(OXTScriptPoint& p_script)
{
	Parse_stat t_status;
	t_status = PS_NORMAL;

	Symbol_type t_type;
	if (t_status == PS_NORMAL && (p_script . next(t_type) != PS_NORMAL || t_type != ST_ID))
		t_status = PS_ERROR;

	if (t_status == PS_NORMAL && p_script . token_is_cstring("classes"))
		f_type = TYPE_CLASSES;
	else if (t_status == PS_NORMAL && p_script . token_is_cstring("operators"))
		f_type = TYPE_OPERATORS;
	else if (t_status == PS_NORMAL && p_script . token_is_cstring("keywords"))
		f_type = TYPE_KEYWORDS;
	else if (t_status == PS_NORMAL)
		t_status = PS_ERROR;

	if (t_status == PS_NORMAL)
		t_status = p_script . parseexp(False, False, &f_settings);
	
	return t_status;
}

static uint1 commit_style(OXTColourizeStyle& p_style)
{
	uint4 t_index;
	for(t_index = 0; t_index < s_script_style_count; ++t_index)
		if (p_style . attributes == s_script_styles[t_index] . attributes &&
				p_style . colour . red == s_script_styles[t_index] . colour . red &&
				p_style . colour . green == s_script_styles[t_index] . colour . green &&
				p_style . colour . blue == s_script_styles[t_index] . colour . blue)
			break;

	if (t_index == s_script_style_count)
		for(t_index = 0; t_index < s_script_style_count; ++t_index)
			if (s_script_styles[t_index] . references == 0)
				break;

	if (t_index == s_script_style_count && s_script_style_count < 256)
	{
		OXTMust(OXTMemoryReallocate(s_script_styles, sizeof(OXTColourizeStyle) * (s_script_style_count + 1), s_script_styles));
		s_script_style_count += 1; 
		memset(&s_script_styles[t_index], 0, sizeof(OXTColourizeStyle));
	}
	else if (t_index == s_script_style_count)
		t_index = 0;

	s_script_styles[t_index] . references += 1;
	s_script_styles[t_index] . attributes = p_style . attributes;
	s_script_styles[t_index] . colour = p_style . colour;

	return t_index;
}

void OXTIdeScriptConfigure::exec_ctxt(OXTExecContext &ctxt)
{
    OXTAutoArrayRef t_settings;
    if (!ctxt . EvalExprAsArrayRef(f_settings, EE_IDE_BADARRAY, &t_settings))
        return;

    switch(f_type)
    {
    case TYPE_CLASSES:
        {
            if (s_script_class_styles == NULL)
                s_script_class_styles = new (nothrow) uint1[__COLOURIZE_CLASS_COUNT__];
            else
            {
                for(uint4 t_class = 0; t_class < __COLOURIZE_CLASS_COUNT__; ++t_class)
                    s_script_styles[s_script_class_styles[t_class]] . references -= 1;
            }

            for(uint4 t_class = 0; t_class < __COLOURIZE_CLASS_COUNT__; ++t_class)
            {
                OXTColourizeStyle t_style;
                memset(&t_style, 0, sizeof(OXTColourizeStyle));

                OXTStringRef t_attr_key_string;
                OXTNewAutoNameRef t_attr_key;
                OXTAutoStringRef t_attr_value;

                OXTMust(OXTStringFormat(t_attr_key_string, "%s attributes", s_script_class_names[t_class]));
                OXTMust(OXTNameCreateAndRelease(t_attr_key_string, &t_attr_key));

                if (ctxt . CopyOptElementAsString(*t_settings, *t_attr_key, false, &t_attr_value))
                {
                    for(uint4 t_attribute = 0; t_attribute < SCRIPT_STYLE_ATTRIBUTE_COUNT; ++t_attribute)
                        if (OXTStringContains(*t_attr_value, OXTSTR(s_script_style_attribute_names[t_attribute]), kOXTStringOptionCompareCaseless))
                            t_style . attributes |= s_script_style_attribute_bits[t_attribute];
                }

                OXTStringRef t_colour_key_string;
                OXTNewAutoNameRef t_colour_key;
                OXTAutoStringRef t_colour_value;

                OXTMust(OXTStringFormat(t_colour_key_string, "%s color", s_script_class_names[t_class]));
                OXTMust(OXTNameCreateAndRelease(t_colour_key_string, &t_colour_key));

                if (ctxt . CopyOptElementAsString(*t_settings, *t_colour_key, false, &t_colour_value))
                {
                    OXTscreen -> parsecolor(*t_colour_value, t_style . colour, nil);
                }

                s_script_class_styles[t_class] = commit_style(t_style);
            }
        }
        break;

    case TYPE_KEYWORDS:
        {
            if (s_script_keyword_styles == NULL)
                s_script_keyword_styles = new (nothrow) uint1[SCRIPT_KEYWORD_COUNT];
            else
            {
                for(uint4 t_keyword = 0; t_keyword < SCRIPT_KEYWORD_COUNT; ++t_keyword)
                    s_script_styles[s_script_keyword_styles[t_keyword]] . references -= 1;
            }

            for(uint4 t_keyword = 0; t_keyword < SCRIPT_KEYWORD_COUNT; ++t_keyword)
            {
                bool t_changed;
                t_changed = false;

                if (s_script_class_styles == NULL)
                    t_changed = true;

                OXTColourizeStyle t_style;
                memset(&t_style, 0, sizeof(OXTColourizeStyle));


                OXTStringRef t_attr_key_string;
                OXTNewAutoNameRef t_attr_key;
                OXTAutoStringRef t_attr_value;

                OXTMust(OXTStringFormat(t_attr_key_string, "%s attributes", s_script_keywords[t_keyword]));
                OXTMust(OXTNameCreateAndRelease(t_attr_key_string, &t_attr_key));

                if (ctxt . CopyOptElementAsString(*t_settings, *t_attr_key, false, &t_attr_value))
                {
                    for(uint4 t_attribute = 0; t_attribute < SCRIPT_STYLE_ATTRIBUTE_COUNT; ++t_attribute)
                        if (OXTStringContains(*t_attr_value, OXTSTR(s_script_style_attribute_names[t_attribute]), kOXTStringOptionCompareCaseless))
                        {
                            t_style . attributes |= s_script_style_attribute_bits[t_attribute];
                            t_changed = true;
                        }
                }

                OXTStringRef t_colour_key_string;
                OXTNewAutoNameRef t_colour_key;
                OXTAutoStringRef t_colour_value;

                OXTMust(OXTStringFormat(t_colour_key_string, "%s color", s_script_keywords[t_keyword]));
                OXTMust(OXTNameCreateAndRelease(t_colour_key_string, &t_colour_key));

                if (ctxt . CopyOptElementAsString(*t_settings, *t_colour_key, false, &t_colour_value))
                {
                    if (OXTscreen -> parsecolor(*t_colour_value, t_style . colour, nil))
                        t_changed = true;
                }

                if (t_changed)
                    s_script_keyword_styles[t_keyword] = commit_style(t_style);
                else
                {
                    s_script_styles[s_script_class_styles[COLOURIZE_CLASS_KEYWORD]] . references += 1;
                    s_script_keyword_styles[t_keyword] = s_script_class_styles[COLOURIZE_CLASS_KEYWORD];
                }
            }
        }
        break;

    case TYPE_OPERATORS:
        break;
    }

    // See whether any active style uses non-plain text attributes.
    for (uint4 i = 0; i < s_script_style_count; i++)
        if (s_script_styles[i].references > 0 && s_script_styles[i].attributes != 0)
        {
            s_any_script_style_has_attributes = true;
            break;
        }
}

///////////////////////////////////////////////////////////////////////////////

extern const uint8_t type_table[256];


OXTIdeScriptColourize::OXTIdeScriptColourize(void)
    :   f_type(CT_UNDEFINED),
		f_start(0),
        f_end(0),
        f_target(NULL)
{
}

OXTIdeScriptColourize::~OXTIdeScriptColourize(void)
{
	delete f_target;
	delete f_start;
	delete f_end;
}

Parse_stat OXTIdeScriptColourize::parse(OXTScriptPoint& p_script)
{
	Parse_stat t_status;
	t_status = PS_NORMAL;

	if (t_status == PS_NORMAL)
		t_status = parse_target_range(p_script, f_type, f_start, f_end, f_target);

	return t_status;
}

static void colourize_paragraph(void *p_context, OXTColourizeClass p_class, uint4 p_index, uint4 t_start, uint4 t_end)
{
	OXTParagraph *t_paragraph;
	t_paragraph = (OXTParagraph *)p_context;

	OXTColourizeStyle *t_style;
	t_style = NULL;
	if (p_class == COLOURIZE_CLASS_KEYWORD && s_script_keyword_styles != NULL)
		t_style = &s_script_styles[s_script_keyword_styles[p_index]];
	else if (s_script_class_styles != NULL)
		t_style = &s_script_styles[s_script_class_styles[p_class]];

	if (t_style != NULL)
    {
        OXTExecContext ctxt(nil, nil, nil);

        OXTInterfaceNamedColor t_color;
        OXTInterfaceTextStyle t_textstyle;

        get_interface_color(t_style -> colour, nil, t_color);
        t_textstyle . style = t_style -> attributes;

        // Single-pass combined setter: sets colour and style in one block
        // traversal.  When all styles are plain (s_any_script_style_has_attributes
        // is false) and this token has no attributes, just set the colour alone so
        // the redundant style traversal is avoided entirely (Fix A).
        if (t_textstyle.style != 0 || s_any_script_style_has_attributes)
            t_paragraph -> SetForeColorAndTextStyleOfCharChunk(ctxt, t_start, t_end, t_color, t_textstyle);
        else
            t_paragraph -> SetForeColorOfCharChunk(ctxt, t_start, t_end, t_color);
    }
}

// Both of the following are control characters that see no use in modern systems
#define REPLACEMENT_CHAR_ASCII	0x16	/* SYN: synchronous idle */
#define REPLACEMENT_CHAR_UTF16	0x1A	/* SUB: substitute */

static unsigned char next_valid_char(const unsigned char *p_text, uindex_t &x_index)
{
	if (p_text[x_index] != REPLACEMENT_CHAR_UTF16 && p_text[x_index] != '\0')
		if (p_text[x_index + 1] == REPLACEMENT_CHAR_ASCII)
			return p_text[x_index += 2];
	
	return p_text[x_index += 1];
}

// Get the position of the next correct unicode char - jumping over surrogates and combining characters
// And return the (beginning of the) this new char.
static unichar_t next_valid_unichar(OXTStringRef p_string, uindex_t &x_index)
{
    x_index = OXTStringGraphemeBreakIteratorAdvance(p_string, x_index);
    if (x_index == kOXTLocaleBreakIteratorDone)
        x_index = OXTStringGetLength(p_string);
    
    return OXTStringGetCharAtIndex(p_string, x_index);
}

static uint8_t get_codepoint_type(unichar_t p_char)
{
    if (p_char < 256)
        return type_table[p_char];
    else
        return ST_ID;
}


// Parameters
//   p_text : pointer to the buffer containing the text we are tokenizing
//   p_length : the length of p_text
//   x_index : the index of the char we are currently at. This value will be mutated to contain the index of the next char after the comment if one was found.
//   r_class : this will contain the type of comment that was found, if applicable
//   r_nesting_delta : this will contain the nesting depth difference from the original x_index to the value of x_index that is returned.
//   r_update_min_nesting : whether or not to update the min nesting
//   r_multiple_lines : whether or not the comment actually contains multiple lines.
// Returns
//   true if the start of a comment is found at char x_index of p_text, false otherwise.
// Description
//   If the function returns false, then all the return parameters are not changed.
static bool match_comment(const unsigned char *p_text, uint4 p_length, uint4 &x_index, OXTColourizeClass &r_class, uint4 &r_nesting_delta, bool &r_update_min_nesting, bool &r_multiple_lines)
{
	r_nesting_delta = 0;
	r_update_min_nesting = false;
	r_multiple_lines = false;

	unsigned char t_char = p_text[x_index];
	while(x_index < p_length)
	{
		switch(type_table[t_char])
		{
			case ST_MIN:
			{
				uindex_t t_new_index = x_index;
				if (type_table[next_valid_char(p_text, t_new_index)] == ST_MIN)
				{
					r_class = COLOURIZE_CLASS_SINGLE_COMMENT;
					while(t_new_index < p_length && type_table[next_valid_char(p_text, t_new_index)] != ST_EOL)
						;
		
					x_index = t_new_index;
					return true;
				}
				else
					return false;
			}

			case ST_COM:
				r_class = COLOURIZE_CLASS_SINGLE_COMMENT;
				while(x_index < p_length && type_table[next_valid_char(p_text, x_index)] != ST_EOL)
					;
				
				return true;

			case ST_OP:
			{
				uindex_t t_new_index = x_index;
				if (t_char == '/' && next_valid_char(p_text, t_new_index) == '/')
				{
					r_class = COLOURIZE_CLASS_SINGLE_COMMENT;
					while(t_new_index < p_length && type_table[next_valid_char(p_text, t_new_index)] != ST_EOL)
						;

					x_index = t_new_index;
					return true;
				}
				
				t_new_index = x_index;
				if (t_char == '/' && next_valid_char(p_text, t_new_index) == '*')
				{
					// As we only need to return the nesting difference, we start the nesting off at 0
					uint4 t_nesting;
					t_nesting = 0;

					x_index = t_new_index;
					t_char = next_valid_char(p_text, x_index);
					t_nesting += 1;
					r_class = COLOURIZE_CLASS_MULTI_COMMENT;
					while(x_index < p_length && t_nesting > 0)
					{
						if (type_table[t_char] == ST_EOL)
							r_multiple_lines = true;

						t_new_index = x_index;
						if (t_char == '*' && next_valid_char(p_text, t_new_index)  == '/')
						{
							t_nesting -= 1;
							x_index = t_new_index;

							r_update_min_nesting = true;
						}
						
						t_char = next_valid_char(p_text, x_index);
					}
					if (t_nesting != 0 && x_index < p_length)
						next_valid_char(p_text, x_index);

					r_nesting_delta = t_nesting;

					return true;
				}
				else
					return false;
			}
			default:
				return false;
		}
	}
	return false;

}

static void tokenize(const unsigned char *p_text, uint4 p_length, uint4 p_in_nesting, uint4& r_out_nesting, uint4& r_min_nesting, OXTColourizeCallback p_callback, void *p_context)
{
	uint4 t_index;
	t_index = 0;

	uint4 t_nesting;
	t_nesting = p_in_nesting;

	uint4 t_min_nesting;
	t_min_nesting = t_nesting;

	OXTColourizeClass t_class;
	t_class = COLOURIZE_CLASS_NONE;

	if (p_length == 0)
	{
		r_min_nesting = p_in_nesting;
		r_out_nesting = p_in_nesting;
		return;
	}

	unsigned char t_char;
	t_char = p_text[t_index];
	if (t_nesting > 0)
	{
		while(t_nesting > 0 && t_index < p_length - 1)
        {
			uindex_t t_new_index = t_index;
            /*if (t_char == '/' && next_valid_char(p_text, t_new_index) == '*')
			{
				t_nesting += 1;
				t_index = t_new_index;
            }
            else */if (t_char == '*' && next_valid_char(p_text, t_new_index) == '/')
			{
				t_nesting -= 1;
				t_index = t_new_index;

				t_min_nesting = OXTU_min(t_min_nesting, t_nesting);
			}
			
			t_char = next_valid_char(p_text, t_index);
		}

		if (t_nesting != 0 && t_index < p_length)
			next_valid_char(p_text, t_index);

		p_callback(p_context, COLOURIZE_CLASS_MULTI_COMMENT, 0, 0, t_index);
	}

	while(t_index < p_length)
	{
		uint4 t_class_index;
		t_class_index = 0;

		uint4 t_start = t_index;
		uint4 t_end = t_index;

		// OXT-Beyond: (after a comment this was still the character that began it, so
		// the first letter behind a comment was taken for an operator)
		t_char = p_text[t_index];

		OXTColourizeClass t_comment_class;
		uint4 t_nesting_delta;
		bool t_update_min_nesting;
		bool t_multiple_lines;

		if (match_comment(p_text, p_length, t_index, t_comment_class, t_nesting_delta, t_update_min_nesting, t_multiple_lines))
		{
			t_end = t_index;
			t_nesting = t_nesting + t_nesting_delta;

			if (t_update_min_nesting)
				t_min_nesting = OXTU_min(t_min_nesting, t_nesting);

			t_class = t_comment_class;

		}
		else
		{
			switch(type_table[t_char])
			{
				case ST_SPC:
					t_class = COLOURIZE_CLASS_WHITESPACE;
					while(t_index < p_length && type_table[next_valid_char(p_text, t_index)] == ST_SPC)
						;
					t_end = t_index;
				break;

				// OXT-Beyond: (this took the character after the minus with it)
				case ST_MIN:
					t_class = COLOURIZE_CLASS_OPERATOR;
					while(t_index < p_length && type_table[next_valid_char(p_text, t_index)] == ST_OP)
						;
					t_end = t_index;
				break;

				case ST_OP:
					t_class = COLOURIZE_CLASS_OPERATOR;
					while(t_index < p_length && type_table[next_valid_char(p_text, t_index)] == ST_OP)
						;
					t_end = t_index;
				break;

				case ST_LP:
				case ST_RP:
				case ST_LB:
				case ST_RB:
				case ST_SEP:
					next_valid_char(p_text, t_index);
					t_class = COLOURIZE_CLASS_OPERATOR;
					t_end = t_index;
				break;

				case ST_ESC:
					t_char = next_valid_char(p_text, t_index);
					p_callback(p_context, COLOURIZE_CLASS_CONTINUATION, 0, t_start, t_index);
					t_start = t_index;
					while(t_index < p_length && type_table[t_char] == ST_SPC)
						t_char = next_valid_char(p_text, t_index);
					if (t_start != t_index)
						p_callback(p_context, COLOURIZE_CLASS_WHITESPACE, 0, t_start, t_index);

					t_start = t_index;
					t_class = COLOURIZE_CLASS_ERROR;

					// OK-2008-05-19 : Comments are permitted after continuation chars, providing that they don't contain multiple lines.
					if (match_comment(p_text, p_length, t_index, t_comment_class, t_nesting_delta, t_update_min_nesting, t_multiple_lines))
					{
						t_end = t_index;
						if (!t_multiple_lines)
							t_class = t_comment_class;

						p_callback(p_context, t_class, 0, t_start, t_end);
						t_start = t_end;

						// Once we've had a comment, there may be more stuff after it ends (if its a multi-line one), this stuff should be colourized
						// as errors, even though it will actually compile. 
						t_class = COLOURIZE_CLASS_ERROR;
						while(t_index < p_length && (type_table[p_text[t_index]] != ST_EOL))
							t_index++;

						t_end = t_index;
					}
					else
					{
						while(t_index < p_length && (type_table[t_char] != ST_EOL))
							t_char = next_valid_char(p_text, t_index);

						t_end = t_index;
					}

				break;
					
				case ST_SEMI:
				case ST_EOL:
					next_valid_char(p_text, t_index);
					t_class = COLOURIZE_CLASS_SEPARATOR;
					t_end = t_index;
				break;

                case ST_LC:
                case ST_RC:
                case ST_EOF:
				case ST_ERR:
					next_valid_char(p_text, t_index);
					t_class = COLOURIZE_CLASS_ERROR;
					t_end = t_index;
				break;

				// MW-2011-07-18: Make sure we handle ST_TAG like ST_ID - ST_TAG
				//  is only used in server-mode when tag processing is turned on
				case ST_TAG:
				case ST_ID:
				{
					char t_keyword[SCRIPT_KEYWORD_LARGEST + 1];
					uint4 t_hash;
					uint4 t_klength;
					t_hash = SCRIPT_KEYWORD_SALT;
					t_klength = 0;
					t_class = COLOURIZE_CLASS_KEYWORD;
					while(t_index < p_length && (type_table[t_char] == ST_ID || type_table[t_char] == ST_NUM || type_table[t_char] == ST_TAG))
					{
						if (t_class == COLOURIZE_CLASS_KEYWORD)
						{
							if (t_klength == SCRIPT_KEYWORD_LARGEST)
								t_class = COLOURIZE_CLASS_IDENTIFIER;
							else if (t_char == REPLACEMENT_CHAR_UTF16)
								t_class = COLOURIZE_CLASS_IDENTIFIER;
							else
							{
								t_keyword[t_klength] = OXTS_tolower(t_char);
								t_hash = (t_hash ^ t_keyword[t_klength]) + ((t_hash << 26) + (t_hash >> 6));
								t_klength++;
							}
						}
						
						t_char = next_valid_char(p_text, t_index);
					}
					// MW-2013-08-23: [[ Bug 11122 ]] Special-case '$#'.
					if (t_index < p_length && t_klength == 1 && t_keyword[0] == '$' && p_text[t_index] == '#')
					{
						t_keyword[t_klength] = '#';
						t_klength++;
						next_valid_char(p_text, t_index);
					}
					t_end = t_index;
					if (t_class == COLOURIZE_CLASS_KEYWORD)
					{
						t_keyword[t_klength] = '\0';
						t_hash = script_keyword_hash(t_hash);
						if (t_hash >= SCRIPT_KEYWORD_COUNT || strcmp(s_script_keywords[t_hash], t_keyword) != 0)
							t_class = COLOURIZE_CLASS_IDENTIFIER;
						else
						{
							t_class_index = t_hash;
							t_class = COLOURIZE_CLASS_KEYWORD;
						}
					}
				}
				break;

				case ST_LIT:
					t_char = next_valid_char(p_text, t_index);
					while(t_index < p_length && type_table[t_char] != ST_EOL && (type_table[t_char] != ST_LIT))
						t_char = next_valid_char(p_text, t_index);
					if (t_index < p_length && type_table[t_char] == ST_LIT)
					{
						next_valid_char(p_text, t_index);
						t_class = COLOURIZE_CLASS_STRING;
					}
					else
						t_class = COLOURIZE_CLASS_ERROR;
					t_end = t_index;
				break;

				case ST_NUM:
					t_class = COLOURIZE_CLASS_NUMBER;
					while(t_index < p_length && type_table[next_valid_char(p_text, t_index)] == ST_NUM)
						;
					t_end = t_index;
				break;
			}
		}

        p_callback(p_context, t_class, t_class_index, t_start, t_end);
	}

	r_out_nesting = t_nesting;
	r_min_nesting = t_min_nesting;
}
// Parameters
//   p_text : pointer to the buffer containing the text we are tokenizing
//   p_length : the length of p_text
//   x_index : the index of the char we are currently at. This value will be mutated to contain the index of the next char after the comment if one was found.
//   r_class : this will contain the type of comment that was found, if applicable
//   r_nesting_delta : this will contain the nesting depth difference from the original x_index to the value of x_index that is returned.
//   r_update_min_nesting : whether or not to update the min nesting
//   r_multiple_lines : whether or not the comment actually contains multiple lines.
// Returns
//   true if the start of a comment is found at char x_index of p_text, false otherwise.
// Description
//   If the function returns false, then all the return parameters are not changed.
static bool match_comment_stringref(OXTStringRef p_string, uint4 &x_index, OXTColourizeClass &r_class, uint4 &r_nesting_delta, bool &r_update_min_nesting, bool &r_multiple_lines)
{
	r_nesting_delta = 0;
	r_update_min_nesting = false;
	r_multiple_lines = false;
    
    uindex_t t_length = OXTStringGetLength(p_string);
    
    const unichar_t * t_string = OXTStringGetCharPtr(p_string);
	unichar_t t_char = t_string[x_index];
	while(x_index < t_length)
	{
		switch(get_codepoint_type(OXTStringGetCharAtIndex(p_string, x_index)))
		{
			case ST_MIN:
			{
				uindex_t t_new_index = x_index;
				if (get_codepoint_type(next_valid_unichar(p_string, t_new_index)) == ST_MIN)
				{
					r_class = COLOURIZE_CLASS_SINGLE_COMMENT;
					while(t_new_index < t_length && get_codepoint_type(next_valid_unichar(p_string, t_new_index)))
                        ;
                    
					x_index = t_new_index;
					return true;
				}
				else
					return false;
			}
                
			case ST_COM:
				r_class = COLOURIZE_CLASS_SINGLE_COMMENT;
				while(x_index < t_length && get_codepoint_type(next_valid_unichar(p_string, x_index)))
                    ;
				
				return true;
                
			case ST_OP:
			{
				uindex_t t_new_index = x_index;
				if (t_char == '/' && next_valid_unichar(p_string, t_new_index) == '/')
				{
					r_class = COLOURIZE_CLASS_SINGLE_COMMENT;
					while(t_new_index < t_length && get_codepoint_type(next_valid_unichar(p_string, t_new_index)))
                        ;
                    
					x_index = t_new_index;
					return true;
				}
				
				t_new_index = x_index;
				if (t_char == '/' && next_valid_unichar(p_string, t_new_index) == '*')
				{
					// As we only need to return the nesting difference, we start the nesting off at 0
					uint4 t_nesting;
					t_nesting = 0;
                    
					x_index = t_new_index;
					t_char = next_valid_unichar(p_string, x_index);
					t_nesting += 1;
					r_class = COLOURIZE_CLASS_MULTI_COMMENT;
					while(x_index < t_length && t_nesting > 0)
					{
						if (get_codepoint_type(t_char) == ST_EOL)
							r_multiple_lines = true;
                        
						t_new_index = x_index;
						if (t_char == '*' && next_valid_unichar(p_string, t_new_index)  == '/')
						{
							t_nesting -= 1;
							x_index = t_new_index;
                            
							r_update_min_nesting = true;
						}
						
						t_char = next_valid_unichar(p_string, x_index);
					}
					if (t_nesting != 0 && x_index < t_length)
						next_valid_unichar(p_string, x_index);
                    
					r_nesting_delta = t_nesting;
                    
					return true;
				}
				else
					return false;
			}
			default:
				return false;
		}
	}
	return false;
    
}


static void tokenize_stringref_line(OXTStringRef p_string, uint4 p_in_nesting, uint4& r_out_nesting, uint4& r_min_nesting, OXTColourizeCallback p_callback, void *p_context)
{
    uint4 t_index;
    t_index = 0;
    
    uint4 t_nesting;
    t_nesting = p_in_nesting;
    
    uint4 t_min_nesting;
    t_min_nesting = t_nesting;
    
    OXTColourizeClass t_class;
    t_class = COLOURIZE_CLASS_NONE;
    
    uindex_t t_length = OXTStringGetLength(p_string);
    
    if (t_length == 0)
    {
        r_min_nesting = p_in_nesting;
        r_out_nesting = p_in_nesting;
        return;
    }
        
    // OXT-Beyond: (only such a string has all of its characters as a C string)
    if (OXTStringCanBeNative(p_string))
    {
        OXTAutoStringRefAsCString t_cstring;
        if (!OXTOrTellScript(t_cstring . Lock(p_string)))
        {
            r_min_nesting = p_in_nesting;
            r_out_nesting = p_in_nesting;
            return;
        }
        
        tokenize((unsigned char*) *t_cstring, t_length, p_in_nesting, r_out_nesting, r_min_nesting, p_callback, p_context);
        return;
    }
        
	unichar_t t_char = OXTStringGetCharAtIndex(p_string, 0);
    
    if (t_nesting > 0)
    {
        while(t_nesting > 0 && t_index < t_length - 1)
        {
            uindex_t t_new_index = t_index;
			// OXT-Beyond: (a comment inside a comment does not count, as in the engine's
			// own reading of a script and in the tokenizer of a line that is native)
			if (t_char == '*' && next_valid_unichar(p_string, t_new_index) == '/')
			{
				t_nesting -= 1;
				t_index = t_new_index;
                
				t_min_nesting = OXTU_min(t_min_nesting, t_nesting);
			}
			
			t_char = next_valid_unichar(p_string, t_index);
		}
        
		if (t_nesting != 0 && t_index < t_length)
			next_valid_unichar(p_string, t_index);
        
		p_callback(p_context, COLOURIZE_CLASS_MULTI_COMMENT, 0, 0, t_index);
	}
    
	while(t_index < t_length)
	{
		uint4 t_class_index;
		t_class_index = 0;
        
		uint4 t_start = t_index;
		uint4 t_end = t_index;
        
		// OXT-Beyond: (as in the tokenizer of a line that is native)
		t_char = OXTStringGetCharAtIndex(p_string, t_index);

		OXTColourizeClass t_comment_class;
		uint4 t_nesting_delta;
		bool t_update_min_nesting;
		bool t_multiple_lines;
        
		if (match_comment_stringref(p_string, t_index, t_comment_class, t_nesting_delta, t_update_min_nesting, t_multiple_lines))
		{
			t_end = t_index;
			t_nesting = t_nesting + t_nesting_delta;
            
			if (t_update_min_nesting)
				t_min_nesting = OXTU_min(t_min_nesting, t_nesting);
            
			t_class = t_comment_class;
            
		}
		else
		{
			switch(get_codepoint_type(t_char))
			{
				case ST_SPC:
					t_class = COLOURIZE_CLASS_WHITESPACE;
					while(t_index < t_length && get_codepoint_type(next_valid_unichar(p_string, t_index)) == ST_SPC)
						;
					t_end = t_index;
                    break;
                    
				case ST_MIN:
					t_class = COLOURIZE_CLASS_OPERATOR;
					while(t_index < t_length && get_codepoint_type(next_valid_unichar(p_string, t_index)) == ST_OP)
						;
					t_end = t_index;
                    break;
                    
				case ST_OP:
					t_class = COLOURIZE_CLASS_OPERATOR;
					while(t_index < t_length && get_codepoint_type(next_valid_unichar(p_string, t_index)) == ST_OP)
						;
					t_end = t_index;
                    break;
                    
				case ST_LP:
				case ST_RP:
				case ST_LB:
				case ST_RB:
				case ST_SEP:
					next_valid_unichar(p_string, t_index);
					t_class = COLOURIZE_CLASS_OPERATOR;
					t_end = t_index;
                    break;
                    
				case ST_ESC:
					t_char = next_valid_unichar(p_string, t_index);
					p_callback(p_context, COLOURIZE_CLASS_CONTINUATION, 0, t_start, t_index);
					t_start = t_index;
					while(t_index < t_length && get_codepoint_type(t_char) == ST_SPC)
						t_char = next_valid_unichar(p_string, t_index);
					if (t_start != t_index)
						p_callback(p_context, COLOURIZE_CLASS_WHITESPACE, 0, t_start, t_index);
                    
					t_start = t_index;
					t_class = COLOURIZE_CLASS_ERROR;
                    
					// OK-2008-05-19 : Comments are permitted after continuation chars, providing that they don't contain multiple lines.
					if (match_comment_stringref(p_string, t_index, t_comment_class, t_nesting_delta, t_update_min_nesting, t_multiple_lines))
					{
						t_end = t_index;
						if (!t_multiple_lines)
							t_class = t_comment_class;
                        
						p_callback(p_context, t_class, 0, t_start, t_end);
						t_start = t_end;
                        
						// Once we've had a comment, there may be more stuff after it ends (if its a multi-line one), this stuff should be colourized
						// as errors, even though it will actually compile.
						t_class = COLOURIZE_CLASS_ERROR;
						while(t_index < t_length && (get_codepoint_type(OXTStringGetCharAtIndex(p_string, t_index)) != ST_EOL))
							t_index++;
                        
						t_end = t_index;
					}
					else
					{
						while(t_index < t_length && (get_codepoint_type(t_char) != ST_EOL))
							t_char = next_valid_unichar(p_string, t_index);
                        
						t_end = t_index;
					}
                    
                    break;
					
				case ST_SEMI:
				case ST_EOL:
					next_valid_unichar(p_string, t_index);
					t_class = COLOURIZE_CLASS_SEPARATOR;
					t_end = t_index;
                    break;
                    
                case ST_LC:
                case ST_RC:
                case ST_EOF:
				case ST_ERR:
					next_valid_unichar(p_string, t_index);
					t_class = COLOURIZE_CLASS_ERROR;
					t_end = t_index;
                    break;
                    
                    // MW-2011-07-18: Make sure we handle ST_TAG like ST_ID - ST_TAG
                    //  is only used in server-mode when tag processing is turned on
				case ST_TAG:
				case ST_ID:
				{
					char t_keyword[SCRIPT_KEYWORD_LARGEST + 1];
					uint4 t_hash;
					uint4 t_klength;
					t_hash = SCRIPT_KEYWORD_SALT;
					t_klength = 0;
					t_class = COLOURIZE_CLASS_KEYWORD;
					while(t_index < t_length && (get_codepoint_type(t_char) == ST_ID || get_codepoint_type(t_char) == ST_NUM || get_codepoint_type(t_char) == ST_TAG))
					{
						if (t_class == COLOURIZE_CLASS_KEYWORD)
						{
							if (t_klength == SCRIPT_KEYWORD_LARGEST)
								t_class = COLOURIZE_CLASS_IDENTIFIER;
							else if (t_char == REPLACEMENT_CHAR_UTF16)
								t_class = COLOURIZE_CLASS_IDENTIFIER;
							else
							{
                                // SN-2014-03-26 [[ CombiningChars ]] Need to discard any unicode char - a whitespace is not meant to be in any keyword
                                if (t_char < 256)
                                    t_keyword[t_klength] = OXTS_tolower(t_char);
                                else
                                    t_keyword[t_klength] = ' ';
                                
								t_hash = (t_hash ^ t_keyword[t_klength]) + ((t_hash << 26) + (t_hash >> 6));
								t_klength++;
							}
						}
						
						t_char = next_valid_unichar(p_string, t_index);
					}
					// MW-2013-08-23: [[ Bug 11122 ]] Special-case '$#'.
					if (t_index < t_length && t_klength == 1 && t_keyword[0] == '$' && OXTStringGetCharAtIndex(p_string, t_index) == '#')
					{
						t_keyword[t_klength] = '#';
						t_klength++;
						next_valid_unichar(p_string, t_index);
					}
                    // SN-2014-03-26 [[ ComposingChars ]] We are 1 byte too far since the last char we read was not a LIT, NUM or TAG (which excludes unicode chars)
//                    if (t_index != t_length)
//                        --t_index;
                    
                    t_end = t_index;
					if (t_class == COLOURIZE_CLASS_KEYWORD)
					{
						t_keyword[t_klength] = '\0';
						t_hash = script_keyword_hash(t_hash);
						if (t_hash >= SCRIPT_KEYWORD_COUNT || strcmp(s_script_keywords[t_hash], t_keyword) != 0)
							t_class = COLOURIZE_CLASS_IDENTIFIER;
						else
						{
							t_class_index = t_hash;
							t_class = COLOURIZE_CLASS_KEYWORD;
						}
					}
				}
                    break;
                    
				case ST_LIT:
					t_char = next_valid_unichar(p_string, t_index);
					while(t_index < t_length && get_codepoint_type(t_char) != ST_EOL && get_codepoint_type(t_char) != ST_LIT)
						t_char = next_valid_unichar(p_string, t_index);
					if (t_index < t_length && get_codepoint_type(t_char) == ST_LIT)
					{
						next_valid_unichar(p_string, t_index);
						t_class = COLOURIZE_CLASS_STRING;
					}
					else
						t_class = COLOURIZE_CLASS_ERROR;
					t_end = t_index;
                    break;
                    
				case ST_NUM:
					t_class = COLOURIZE_CLASS_NUMBER;
					while(t_index < t_length && get_codepoint_type(next_valid_unichar(p_string, t_index)) == ST_NUM)
						;
					t_end = t_index;
                    break;
			}
		}
        
        // SN-2014-03-27 [[ CombiningChars ]] We need to check whether the last char is more than one codeunit
        // Get the start index of the next character
//        uindex_t t_end_of_char = t_end;
//        next_valid_unichar(p_string, t_end_of_char);
//        // Update the actual end of this section to colourise
//        if (t_end_of_char == t_length)
//            t_end = t_end_of_char;
//        else
//            t_end = t_end_of_char - 1;
//        
////        t_index = t_end;
        p_callback(p_context, t_class, t_class_index, t_start, t_end);
	}
    
	r_out_nesting = t_nesting;
	r_min_nesting = t_min_nesting;
}

///////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: multi-line text (OXTScriptPoint::readtext). A line that ends
// with three quotes opens it, and a line whose first characters, after
// spaces and tabs, are three quotes closes it; the lines between are text,
// whatever they hold ("--", "/*", "end mouseUp"). The colourizer keeps,
// for each line, the nesting of block comments it starts in
// (OXTIdeState); a line inside text starts at kIdeTextNesting instead, so
// that when a line opens or closes text the lines after it are coloured
// again, as they are when one opens or closes a block comment. (Block
// comments do not nest in a line: their nesting is far below it.)
static const uint4 kIdeTextNesting = 100;

// What the tokenizer of a line (tokenize_stringref_line) reports, on its
// way to the colourizer: it reads three quotes that end the line as an
// empty literal and then a quote the line ends inside, an error, and these
// are coloured as the text they open. p_offset is where the part of the
// line it reads starts
struct OXTIdeTextTokens
{
	OXTStringRef string;
	uindex_t offset;
	OXTColourizeCallback callback;
	void *context;

	// An empty literal held back, to see what follows it
	bool pending;
	uint4 pending_start;
	uint4 pending_end;

	// Whether the line ended with three quotes, opening text
	bool opened;
};

static bool OXTIdeTextIsSpaces(OXTStringRef p_string, uindex_t p_from, uindex_t p_to)
{
	for (uindex_t i = p_from; i < p_to; i++)
	{
		unichar_t t_char = OXTStringGetCharAtIndex(p_string, i);
		if (t_char != ' ' && t_char != '\t')
			return false;
	}
	return true;
}

static void OXTIdeTextFlush(OXTIdeTextTokens &x_tokens)
{
	if (!x_tokens . pending)
		return;
	x_tokens . pending = false;
	x_tokens . callback(x_tokens . context, COLOURIZE_CLASS_STRING, 0,
	                    x_tokens . pending_start + x_tokens . offset, x_tokens . pending_end + x_tokens . offset);
}

static void OXTIdeTextToken(void *p_context, OXTColourizeClass p_class, uint4 p_index, uint4 p_start, uint4 p_end)
{
	OXTIdeTextTokens &t_tokens = *(OXTIdeTextTokens *)p_context;
	uindex_t t_length = OXTStringGetLength(t_tokens . string);

	if (t_tokens . pending)
	{
		if (p_class == COLOURIZE_CLASS_ERROR && p_start == t_tokens . pending_end && p_end == t_length &&
		    p_start < t_length && OXTStringGetCharAtIndex(t_tokens . string, p_start) == '"' &&
		    OXTIdeTextIsSpaces(t_tokens . string, p_start + 1, t_length))
		{
			t_tokens . pending = false;
			t_tokens . opened = true;
			t_tokens . callback(t_tokens . context, COLOURIZE_CLASS_STRING, 0,
			                    t_tokens . pending_start + t_tokens . offset, p_end + t_tokens . offset);
			return;
		}
		OXTIdeTextFlush(t_tokens);
	}

	if (p_class == COLOURIZE_CLASS_STRING && p_end == p_start + 2 &&
	    OXTStringGetCharAtIndex(t_tokens . string, p_start) == '"' &&
	    OXTStringGetCharAtIndex(t_tokens . string, p_start + 1) == '"')
	{
		t_tokens . pending = true;
		t_tokens . pending_start = p_start;
		t_tokens . pending_end = p_end;
		return;
	}

	t_tokens . callback(t_tokens . context, p_class, p_index, p_start + t_tokens . offset, p_end + t_tokens . offset);
}

static void tokenize_stringref(OXTStringRef p_string, uint4 p_in_nesting, uint4& r_out_nesting, uint4& r_min_nesting, OXTColourizeCallback p_callback, void *p_context)
{
	uindex_t t_length = OXTStringGetLength(p_string);
	uindex_t t_from = 0;

	// A line inside text: the closing line, or text all of it
	if (p_in_nesting == kIdeTextNesting)
	{
		uindex_t t_char = 0;
		while (t_char < t_length && OXTIdeTextIsSpaces(p_string, t_char, t_char + 1))
			t_char++;
		if (t_char + 3 > t_length ||
		    OXTStringGetCharAtIndex(p_string, t_char) != '"' ||
		    OXTStringGetCharAtIndex(p_string, t_char + 1) != '"' ||
		    OXTStringGetCharAtIndex(p_string, t_char + 2) != '"')
		{
			if (t_length > 0)
				p_callback(p_context, COLOURIZE_CLASS_STRING, 0, 0, t_length);
			r_out_nesting = r_min_nesting = kIdeTextNesting;
			return;
		}

		t_from = t_char + 3;
		p_callback(p_context, COLOURIZE_CLASS_STRING, 0, 0, t_from);
		p_in_nesting = 0;
	}

	// The rest of the line, after the closing quotes
	OXTAutoStringRef t_rest;
	if (t_from == 0)
		t_rest = p_string;
	else if (!OXTStringCopySubstring(p_string, OXTRangeMake(t_from, t_length - t_from), &t_rest))
	{
		r_out_nesting = r_min_nesting = 0;
		return;
	}

	OXTIdeTextTokens t_tokens;
	t_tokens . string = *t_rest;
	t_tokens . offset = t_from;
	t_tokens . callback = p_callback;
	t_tokens . context = p_context;
	t_tokens . pending = false;
	t_tokens . pending_start = t_tokens . pending_end = 0;
	t_tokens . opened = false;
	tokenize_stringref_line(*t_rest, p_in_nesting, r_out_nesting, r_min_nesting, OXTIdeTextToken, &t_tokens);
	OXTIdeTextFlush(t_tokens);

	if (t_tokens . opened)
		r_out_nesting = kIdeTextNesting;
}

static void TokenizeField(OXTField *p_field, OXTIdeState *p_state, Chunk_term p_type, uint4 p_start, uint4 p_end, OXTColourizeCallback p_callback, bool p_mutate = true)
{
	if (p_field -> getparagraphs() == NULL)
		return;
	
	uint4 t_start;
	t_start = p_start;
	
	uint4 t_end;
	t_end = p_end;
	
	OXTField *t_target;
	t_target = p_field;
	
	OXTIdeState *t_state;
	t_state = p_state;
	
	OXTParagraph *t_sentinal_paragraph;
	OXTParagraph *t_first_paragraph;
	OXTParagraph *t_last_paragraph;

	uint4 t_first_line;
	uint4 t_last_line;

	// OXT-Beyond: line 0 is taken for the first one (linestoparagraphs), so it
	//   has its number too. What is known of a line was looked for in front of
	//   the list of them, which ended the engine.
	if (p_type == CT_LINE && t_start == 0)
		t_start = 1;

	if (t_start > t_end)
		t_end = t_start;

	t_sentinal_paragraph = t_target -> getparagraphs();
	if (p_type == CT_CHARACTER)
	{
		// MW-2012-02-23: [[ CharChunk ]] Convert the 1-based char indices to 1-based field indices.
		findex_t si, ei;
		si = 0;
		ei = PARAGRAPH_MAX_LEN;
		t_target -> resolvechars(0, si, ei, t_start - 1, t_end - t_start + 1);
		t_start = si + 1;
		t_end = ei;
		
		// Takes si / ei as 1-based field indices.
		t_target -> charstoparagraphs(t_start, t_end, t_first_paragraph, t_last_paragraph, t_first_line, t_last_line);
	}
	else
	{
		t_target -> linestoparagraphs(t_start, t_end, t_first_paragraph, t_last_paragraph);
		t_first_line = t_start;
		t_last_line = t_end;
	}
	
	uint4 t_old_nesting, t_new_nesting;
	t_old_nesting = t_new_nesting = t_state -> GetCommentNesting(t_first_line);

	OXTParagraph *t_paragraph;

	uint4 t_line;
	
	// MW-2013-10-24: [[ FasterField ]] We calculate the initial height of all the affected
	//   paragraphs.
	int32_t t_initial_height;
	t_initial_height = 0;

	/* It may be necessary to go beyond the last requested line in order to
	 * deal with comment nesting. */
	for (t_line = t_first_line, t_paragraph = t_first_paragraph;
	     t_line <= t_last_line ||
		     (p_mutate && t_paragraph != t_sentinal_paragraph &&
		      t_new_nesting != t_old_nesting);
	     ++t_line, t_paragraph = t_paragraph -> next())
	{
		t_initial_height += t_paragraph -> getheight(t_target -> getfixedheight());

		uint32_t t_nesting, t_min_nesting;

		t_paragraph -> clearzeros();
		tokenize_stringref(t_paragraph -> GetInternalStringRef(),
		                   t_new_nesting, t_nesting, t_min_nesting,
		                   p_callback, t_paragraph);

		t_old_nesting += t_state -> GetCommentDelta(t_line);
		t_state -> SetCommentDelta(t_line, t_nesting - t_new_nesting);
		t_new_nesting = t_nesting;
	}

	// MW-2013-10-24: [[ FasterField ]] Rather than recomputing and redrawing all
	//   let's be a little more selective - only relaying out and redrawing the
	//   paragraphs that have changed.
	
	// MW-2013-10-24: [[ FasterField ]] Calculate the final height of the affected paragraphs.
	int32_t t_final_height;
	t_final_height = 0;
	do
	{
		t_paragraph = t_paragraph -> prev();
		t_paragraph -> layout(false);
		t_final_height += t_paragraph -> getheight(t_target -> getfixedheight());
	}
	while(t_paragraph != t_first_paragraph);
	
	// OXT-Beyond: A field whose window is closed has no current paragraph for
	//   paragraphtoy to start at (OXTField::close), and nothing to redraw: it
	//   lays itself out again when it is opened. "script replace", unlike
	//   "script colorize", gets here with such a field: the Script Editor's,
	//   when it is given a script just after its window was closed.
	if (!t_target -> getopened())
		return;
	
	// MW-2013-10-24: [[ FasterField ]] Get the y offset of the initial paragraph
	int32_t t_paragraph_y;
	t_paragraph_y = t_target -> getcontenty() + t_target -> paragraphtoy(t_first_paragraph);
	
	// MW-2013-10-24: [[ FasterField ]] If the final height has changed, then recompute and
	//   redraw everything from initial paragraph down. Otherwise, just redraw the affected
	//   paragraphs.
	int32_t t_redraw_height;
	if (t_initial_height != t_final_height)
	{
		t_target -> do_recompute(false);
		t_redraw_height = t_target -> getfrect() . y + t_target -> getfrect() . height - t_paragraph_y;
	}
	else
		t_redraw_height = t_initial_height;
		
	t_target -> removecursor();
	t_target -> layer_redrawlines(t_paragraph_y, t_redraw_height);
	t_target -> replacecursor(False, True);
}

void OXTIdeScriptColourize::exec_ctxt(OXTExecContext &ctxt)
{
	int4 t_start;
	int4 t_end;
	OXTField *t_target;
    OXTIdeState *t_state;

	if (!eval_target_range(ctxt, f_start, f_end, f_target,
	                       t_start, t_end, t_target))
		return;

	t_state = OXTIdeState::Find(t_target);


    if (t_target && t_target -> getparagraphs() != NULL && t_target -> getopened())
        TokenizeField(t_target, t_state, f_type, t_start, t_end, colourize_paragraph);
}

///////////////////////////////////////////////////////////////////////////////

OXTIdeScriptReplace::OXTIdeScriptReplace(void)
	: f_type(CT_UNDEFINED), f_start(NULL), f_end(NULL), f_target(NULL), f_text(NULL)
{
}

OXTIdeScriptReplace::~OXTIdeScriptReplace(void)
{
	delete f_text;
	delete f_target;
	delete f_start;
	delete f_end;
}

Parse_stat OXTIdeScriptReplace::parse(OXTScriptPoint& p_script)
{
	Parse_stat t_status;
	t_status = PS_NORMAL;

	if (t_status == PS_NORMAL)
		t_status = parse_target_range(p_script, f_type, f_start, f_end, f_target);
		
	if (t_status == PS_NORMAL)
		t_status = p_script . skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH);

	if (t_status == PS_NORMAL)
		t_status = p_script . parseexp(False, False, &f_text);

	return t_status;
}

void OXTIdeScriptReplace::exec_ctxt(OXTExecContext & ctxt)
{
    int4 t_start;
    int4 t_end;
    OXTField *t_target;

    if (!eval_target_range(ctxt, f_start, f_end, f_target, t_start, t_end, t_target))
        return;

    OXTIdeState *t_state;
    t_state = OXTIdeState::Find(t_target);

    OXTAutoStringRef t_text;
    if (!ctxt . EvalExprAsStringRef(f_text, EE_IDE_BADTEXT, &t_text))
        return;

    int4 t_start_index, t_end_index;
    t_start_index = t_start;
    t_end_index = t_end;

    // SN-2014-11-11: [[ Bug 13900 ]] We want to avoid any issue with a 0 start index.
    //  If we get so, that was given for the first line, and the end index is offset by 1 as well.
    if (t_start_index == 0)
    {
        t_start_index = 1;
        t_end_index++;
    }
    
    t_start_index -= 1;

    if (t_start_index > t_end_index)
        t_end_index = t_start_index;

    // MW-2012-02-23: [[ FieldChars ]] Resolve the field indices from the chunk
    //   and set the range of text.
    findex_t si, ei;
    si = 0;
    ei = INT32_MAX;
    t_target -> resolvechars(0, si, ei, t_start_index, t_end_index - t_start_index);
    if (t_target -> settextindex(0, OXTU_max(si, 0), ei, *t_text, False) != ES_NORMAL)
    {
        ctxt . Throw();
        return;
    }

    TokenizeField(t_target, t_state, CT_CHARACTER, t_start, t_start + OXTStringGetLength(*t_text) - 1, colourize_paragraph);

    t_target -> replacecursor(True, True);
}

///////////////////////////////////////////////////////////////////////////////

OXTIdeScriptDescribe::OXTIdeScriptDescribe(void)
	: f_type(TYPE_NONE)
{
}

OXTIdeScriptDescribe::~OXTIdeScriptDescribe(void)
{
}

Parse_stat OXTIdeScriptDescribe::parse(OXTScriptPoint& p_script)
{
	Parse_stat t_status;
	t_status = PS_NORMAL;

	Symbol_type t_type;
	if (t_status == PS_NORMAL && (p_script . next(t_type) != PS_NORMAL || t_type != ST_ID))
		t_status = PS_ERROR;

	if (t_status == PS_NORMAL && p_script . token_is_cstring("classes"))
		f_type = TYPE_CLASSES;
	else if (t_status == PS_NORMAL && p_script . token_is_cstring("operators"))
		f_type = TYPE_OPERATORS;
	else if (t_status == PS_NORMAL && p_script . token_is_cstring("keywords"))
		f_type = TYPE_KEYWORDS;
	else if (t_status == PS_NORMAL && p_script . token_is_cstring("styles"))
		f_type = TYPE_STYLES;
	else if (t_status == PS_NORMAL)
	{
		if (p_script . token_is_cstring("class"))
			f_type = TYPE_CLASS_STYLES;
		else if (p_script . token_is_cstring("keyword"))
			f_type = TYPE_KEYWORD_STYLES;
		else if (p_script . token_is_cstring("operator"))
			f_type = TYPE_OPERATOR_STYLES;
		else
			t_status = PS_ERROR;

		if (t_status == PS_NORMAL && (p_script . next(t_type) != PS_NORMAL || t_type != ST_ID))
			t_status = PS_ERROR;

		if (t_status == PS_NORMAL)
			t_status = (p_script . token_is_cstring("styles")) ? PS_NORMAL : PS_ERROR;
	}
	else if (t_status == PS_NORMAL)
		t_status = PS_ERROR;

	return t_status;
}

void OXTIdeScriptDescribe::exec_ctxt(OXTExecContext &ctxt)
{
    bool t_status;
    t_status = true;

    OXTAutoListRef t_return_list;
    OXTMust(OXTListCreateMutable('\n', &t_return_list));

	switch(f_type)
	{
	case TYPE_CLASSES:
		for(uint4 t_class = 1; t_class < __COLOURIZE_CLASS_COUNT__; ++t_class)
            t_status &= OXTListAppend(*t_return_list, OXTSTR(s_script_class_names[t_class]));
	break;

	case TYPE_KEYWORDS:
		for(uint4 t_keyword = 0; t_keyword < SCRIPT_KEYWORD_COUNT; ++t_keyword)
		{
			if (s_script_keywords[t_keyword][0] != '\0')
                t_status &= OXTListAppend(*t_return_list, OXTSTR(s_script_keywords[t_keyword]));
		}
	break;
	}

    if (t_status)
    {
        OXTAutoStringRef t_string;
        OXTMust(OXTListCopyAsString(*t_return_list, &t_string));
        ctxt . SetTheResultToValue(*t_string);
    }
    else
        ctxt . Throw();
}

///////////////////////////////////////////////////////////////////////////////

OXTIdeScriptStrip::OXTIdeScriptStrip(void)
	: f_type(CT_UNDEFINED),
	  f_start(NULL),
	  f_end(NULL),
	  f_target(NULL)
{
}

OXTIdeScriptStrip::~OXTIdeScriptStrip(void)
{
	delete f_start;
	delete f_end;
	delete f_target;
}

Parse_stat OXTIdeScriptStrip::parse(OXTScriptPoint& p_script)
{
	Parse_stat t_status;
	t_status = PS_NORMAL;

	if (t_status == PS_NORMAL)
		t_status = parse_target_range(p_script, f_type, f_start, f_end, f_target);

	return t_status;
}

static void strip_paragraph(void *p_context, OXTColourizeClass p_class, uint4 p_index, uint4 t_start, uint4 t_end)
{
	/*OXTParagraph *t_paragraph;
	t_paragraph = (OXTParagraph *)p_context;

	bool t_first;
	t_first = s_strip_paragraph_ep -> getsvalue() . getlength() == 0;

	switch(p_class)
	{
	case COLOURIZE_CLASS_NONE:
	case COLOURIZE_CLASS_ERROR:
	case COLOURIZE_CLASS_WHITESPACE:
	case COLOURIZE_CLASS_SINGLE_COMMENT:
	case COLOURIZE_CLASS_MULTI_COMMENT:
	break;
	
	default:
		s_strip_paragraph_ep -> concatchars(t_paragraph -> gettext_raw() + t_start, t_end - t_start, EC_SPACE, t_first);
	break;
	}*/
}

void OXTIdeScriptStrip::exec_ctxt(OXTExecContext& ctxt)
{
    bool t_success;

    int4 t_start;
    int4 t_end;

    OXTField *t_target;
    OXTIdeState *t_state;

    t_success = eval_target_range(ctxt, f_start, f_end, f_target, t_start, t_end, t_target);

    if (t_success)
        t_state = OXTIdeState::Find(t_target);

    if (t_success && t_target -> getparagraphs() != NULL)
        TokenizeField(t_target, t_state, f_type, t_start, t_end, strip_paragraph, false);
    else
        ctxt . Throw();
}

///////////////////////////////////////////////////////////////////////////////

OXTIdeScriptTokenize::OXTIdeScriptTokenize(void)
	: m_script(NULL), m_with_location(false)
{
}

OXTIdeScriptTokenize::~OXTIdeScriptTokenize(void)
{
	delete m_script;
}

Parse_stat OXTIdeScriptTokenize::parse(OXTScriptPoint& sp)
{
	initpoint(sp);

	Parse_stat t_stat;
	t_stat = PS_NORMAL;

	if (t_stat == PS_NORMAL)
	{
		m_script = new (nothrow) OXTChunk(True);
		t_stat = m_script -> parse(sp, False);
	}

	if (t_stat == PS_NORMAL && sp . skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL)
	{
		if (sp . skip_token(SP_FACTOR, TT_PROPERTY, P_LOCATION) == PS_NORMAL)
			m_with_location = true;
		else
			t_stat = PS_ERROR;
	}

	return t_stat;
}

void OXTIdeScriptTokenize::exec_ctxt(OXTExecContext& ctxt)
{
    bool t_success;
    t_success = true;

    OXTAutoStringRef t_script;
    // By default, the result is empty
    ctxt . SetTheResultToEmpty();
    m_script -> eval(ctxt, &t_script);

    if (!ctxt . HasError())
    {
        // SP is given the string and the handlers from the ctxt in this form.
        OXTScriptPoint sp(ctxt, *t_script);
        OXTAutoListRef t_output_list;

        OXTMust(OXTListCreateMutable('\t', &t_output_list));

        // This flag will be set if the last thing we output was a newline
        bool t_first_on_line;
        t_first_on_line = true;

        // If this flag is true then it means we are currently inside an 'escaping'
        // block - i.e. inside the parameter list of format/matchText/matchChunk.
        bool t_in_escapes;
        t_in_escapes = false;

        // We record the number of brackets required to turn off 'escapes' - this
        // is only meaningful is t_in_escapes is true.
        uint32_t t_escapes_depth;
        t_escapes_depth = 0;

        for(;;)
        {
            Parse_stat t_stat;
            Symbol_type t_type;

            OXTAutoStringRef t_token_value;
            OXTMust(OXTStringCreateMutable(0, &t_token_value));

            // Fetch the next token - and return an error in the result if
            // its lexically malformed.
            t_stat = sp . next(t_type);
            if (t_stat == PS_ERROR)
            {
                ctxt . SetTheResultToStaticCString("bad script");
                return;
            }

            // If we've got an EOF, then we are done
            if (t_stat == PS_EOF || t_type == ST_EOF)
                break;

            // If we've got an EOL then output a newline, and skip.
            if (t_stat == PS_EOL || t_type == ST_EOL)
            {
                // Skip-eol returns either PS_NORMAL, or PS_EOF - we are done
                // if it was an eof.
                if (sp . skip_eol() == PS_EOF)
                    break;

                // Output a line break but only if we aren't already first on
                // the line
                if (!t_first_on_line)
                    OXTOrTellScript(OXTStringAppendChar(*t_token_value, '\n'));

                // Set the first on line flag to stop a tab being output before
                // the next token
                t_first_on_line = true;

                continue;
            }

            // Otherwise we have a normal token - if it is a literal though, we need
            // to adjust so we get the quotes back.
            OXTAutoStringRef t_token;
            if (t_type == ST_LIT)
            {
                if (!OXTStringFormat(&t_token, "\"%@\"", sp . gettoken_stringref()))
                {
                    ctxt . Throw();
                    return;
                }
            }
            else
                t_token = sp . gettoken_stringref();

            // Now, if we have found an id, we need to check to see if we are looking
            // at a potential format(), matchText() or matchChunk() function call.
            // At present I believe it is enough to look for the sequence:
            //   ( "format" | "matchChunk" | "matchText" ) "("
            // This is because the only place these id's can exist is as a function.
            if (!t_in_escapes && t_type == ST_ID && (sp . token_is_cstring("format") || sp . token_is_cstring("matchChunk") || sp . token_is_cstring("matchText")))
            {
                Parse_stat t_next_stat;
                Symbol_type t_next_type;
                t_next_stat = sp . next(t_next_type);
                if (t_next_stat == PS_NORMAL && t_next_type == ST_LP)
                    t_in_escapes = true;
                sp . backup();
            }

            // If we are processing escapes and are looking at some kind of bracket
            // we adjust the depth appropriately.
            if (t_in_escapes)
            {
                if (t_type == ST_LP)
                {
                    if (t_escapes_depth == 0)
                        sp . allowescapes(True);
                    t_escapes_depth += 1;
                }
                else if (t_type == ST_RP)
                {
                    t_escapes_depth -= 1;
                    if (t_escapes_depth == 0)
                    {
                        sp . allowescapes(False);
                        t_in_escapes = false;
                    }
                }
            }

            // If we don't want location info, just concatenate the token. Otherwise
            // output line and row first.
            if (!m_with_location)
                OXTOrTellScript(OXTStringAppend(*t_token_value, *t_token));
            else
                OXTOrTellScript(OXTStringAppendFormat(*t_token_value, "%u,%u %@", sp . getline(), sp . getpos(), *t_token));

            // We are no longer the first on the line
            t_first_on_line = false;
            OXTOrTellScript(OXTListAppend(*t_output_list, *t_token_value));
        }

        // We have our output, so now set the chunk back to it
        OXTAutoStringRef t_list_as_string;
        t_success = OXTListCopyAsString(*t_output_list, &t_list_as_string) &&
                    m_script -> set(ctxt, PT_INTO, *t_list_as_string);
    }

    if (!t_success)
        ctxt . Throw();
}

///////////////////////////////////////////////////////////////////////////////

OXTIdeScriptClassify::OXTIdeScriptClassify(void)
	: m_script(NULL), m_target(NULL)
{
}

OXTIdeScriptClassify::~OXTIdeScriptClassify(void)
{
	delete m_script;
	delete m_target;
}

Parse_stat OXTIdeScriptClassify::parse(OXTScriptPoint& p_script)
{
	Parse_stat t_status;
	t_status = PS_NORMAL;

	if (t_status == PS_NORMAL)
		t_status = p_script . parseexp(False, False, &m_script);

	if (t_status == PS_NORMAL)
		t_status = p_script . skip_token(SP_FACTOR, TT_IN, PT_IN);
	
	if (t_status == PS_NORMAL)
	{
		m_target = new (nothrow) OXTChunk(False);
		t_status = m_target -> parse(p_script, False);
	}

	return t_status;
}

static bool searchforhandlerinlist(OXTHandlerlist *p_list, OXTNameRef p_name, Handler_type& r_type)
{
	if (p_list == nil)
		return false;
	
	if (p_list -> hashandler(HT_MESSAGE, p_name))
	{
		r_type = HT_MESSAGE;
		return true;
	}
	
	if (p_list -> hashandler(HT_FUNCTION, p_name))
	{
		r_type = HT_FUNCTION;
		return true;
	}
	
	return false;
}

static bool searchforhandlerinexternallist(OXTExternalHandlerList *p_list, OXTNameRef p_name, Handler_type& r_type)
{
	if (p_list == nil)
		return false;
	
	if (p_list -> HasHandler(p_name, HT_MESSAGE))
	{
		r_type = HT_MESSAGE;
		return true;
	}
	
	if (p_list -> HasHandler(p_name, HT_FUNCTION))
	{
		r_type = HT_FUNCTION;
		return true;
	}
	
	return false;
}

static bool searchforhandlerinobject(OXTObject *p_object, OXTNameRef p_handler, Handler_type& r_type)
{
	if (p_object == nil)
		return false;
	
	if (searchforhandlerinlist(p_object -> gethandlers(), p_handler, r_type))
		return true;
	
	if (p_object -> getparentscript() != nil)
	{
		OXTObject *t_behavior;
		t_behavior = p_object -> getparentscript() -> GetObject();
		if (t_behavior != nil)
		{
			t_behavior -> parsescript(True);
			if (searchforhandlerinobject(t_behavior, p_handler, r_type))
				return true;
		}
	}
	
	if (p_object -> gettype() == CT_STACK &&
		searchforhandlerinexternallist(((OXTStack *)p_object) -> getexternalhandlers(), p_handler, r_type))
		return true;
	
	return false;
}

static bool searchforhandlerinlibrarystacks(OXTNameRef p_handler, Handler_type& r_type)
{
	for (uindex_t i = 0; i < OXTMessagePathCountStacksInUse(); i++)
	{
		if (searchforhandlerinobject(OXTMessagePathGetStackInUse(i), p_handler, r_type))
			return true;
	}
	
	return false;	
}

static bool searchforhandlerinobjectlist(OXTObjectList *p_list, OXTNameRef p_name, Handler_type& r_type)
{
	if (p_list == nil)
		return false;
	
	OXTObjectList *t_object_ref;
	t_object_ref = p_list;
	do
	{
		if (!t_object_ref -> getremoved() &&
			searchforhandlerinobject(t_object_ref -> getobject(), p_name, r_type))
			return true;
		
		t_object_ref = t_object_ref -> next();
	}
	while (t_object_ref != p_list);

	return false;
}

// MM-2013-07-26: [[ Bug 11017 ]] Make sure we search the full message path for handler.
//    FrontScripts
//      Behavior chain of FrontScript objects
//      (if stack, then externals)
//    Object
//      Behavior chain of object
//      (if stack, then externals)
//    Object's Ancestor's
//      Behavior chain of object ancestors
//      (if stack, then externals)
//    Backscripts
//      Behavior chain of backscript objects
//      (if stack, then externals)
//    Library Stacks
//      Behavior chain of stack
//      Externals of stack
static bool searchforhandler(OXTObject *p_object, OXTNameRef p_handler, Handler_type& r_type)
{
	if (searchforhandlerinobjectlist(OXTMessagePathGetScripts(true), p_handler, r_type))
		return true;
	
	for (OXTObject *t_object = p_object; t_object != nil; t_object = t_object -> getparent())
	{
		t_object -> parsescript(False);
		if (searchforhandlerinobject(t_object, p_handler, r_type))
			return true;	
	}
	
	if (searchforhandlerinobjectlist(OXTMessagePathGetScripts(false), p_handler, r_type))
		return true;
	
	if (searchforhandlerinlibrarystacks(p_handler, r_type))
		return true;
	
	return false;
}

void OXTIdeScriptClassify::exec_ctxt(OXTExecContext &ctxt)
{
    bool t_success;
    t_success = true;

    // By default, the result is empty
    ctxt . SetTheResultToEmpty();

    // Evaluate the target object we are classifying in the context of.
    OXTObject *t_object;
    uint32_t t_part_id;
    t_object = nil;

	if (!m_target -> getobj(ctxt, t_object, t_part_id, True))
	{
		ctxt.SetTheResultToValue(OXTSTR("invalid object"));
		return;
	}

    // Evaluate the script.
    OXTAutoStringRef t_script;
    if (t_success)
        t_success = ctxt . EvalExprAsStringRef(m_script, EE_IDE_BADSCRIPT, &t_script);

    // First try a (command) call.
    OXTAutoStringRef t_call_error;
    uint2 t_call_pos = 0;
    if (t_success)
    {
        // SP takes a copy of the string in this form.
        OXTScriptPoint sp(ctxt, *t_script);

        // Clear the parse errors.
        OXTperror -> clear();

        // Now see if we can parse a call.
        OXTComref *t_call;
        Symbol_type t_type;
        t_call = nil;
        if (sp . next(t_type) == PS_NORMAL)
        {
            const LT *t_entry;
            if (sp . lookup(SP_COMMAND, t_entry) != PS_NORMAL)
            {
                if (t_type != ST_ID)
                    sp.adderror(PE_HANDLER_NOCOMMAND);
                else
                {
                    // Now we must search to see what kind of handler (if any)
                    // might get invoked and if it is a command, then we use
                    // a comref.
                    Handler_type t_htype;
                    if (searchforhandler(t_object, sp.gettoken_nameref(), t_htype) &&
                        t_htype == HT_MESSAGE)
                        t_call = new (nothrow) OXTComref(sp.gettoken_nameref());
                }
            }
        }

        if (t_call == nil ||
            t_call -> parse(sp) != PS_NORMAL ||
            sp . next(t_type) != PS_EOF)
        {
            OXTperror -> copyasstringref(&t_call_error);
            t_call_pos = sp . getline() * 1000 + sp . getpos();
        }

        delete t_call;
    }

    // First try an expression.
    OXTAutoStringRef t_expr_error;
    uint2 t_expr_pos;
    t_expr_pos = 0;
    if (t_success)
    {
        // SP takes a copy of the string in this form.
        OXTScriptPoint sp(ctxt, *t_script);

        // Clear the parse errors.
        OXTperror -> clear();

        // Now see if we can parse an expression
        OXTExpression *t_expr;
        Symbol_type t_type;
        t_expr = nil;
        if (sp . parseexp(False, True, &t_expr) != PS_NORMAL ||
            sp . next(t_type) != PS_EOF)
        {
            OXTperror -> copyasstringref(&t_expr_error);
            t_expr_pos = sp . getline() * 1000 + sp . getpos();
        }

        delete t_expr;
    }

    // Now try a command.
    OXTAutoStringRef t_cmd_error;
    uint2 t_cmd_pos;
    t_cmd_pos = 0;
    if (t_success)
    {
        // SP takes a copy of the string in ep in this form.
        OXTScriptPoint sp(ctxt, *t_script);

        // Clear the parse errors.
        OXTperror -> clear();

        // Now see if we can parse a command.
        OXTStatement *t_statement;
        Symbol_type t_type;
        t_statement = nil;
        if (sp . next(t_type) == PS_NORMAL)
        {
            const LT *t_entry;
            if (sp . lookup(SP_COMMAND, t_entry) == PS_NORMAL)
            {
                if (t_entry -> type == TT_STATEMENT)
                    t_statement = OXTN_new_statement(t_entry -> which);
            }
        }

        if (t_statement == nil ||
            t_statement -> parse(sp) != PS_NORMAL ||
            sp . next(t_type) != PS_EOF)
        {
            OXTperror -> copyasstringref(&t_cmd_error);
            t_cmd_pos = sp . getline() * 1000 + sp . getpos();
        }

        delete t_statement;
    }

    // If we have a call expression, then its a command.
    if (*t_call_error == nil ||
        *t_cmd_error == nil)
        ctxt . SetItToValue(OXTSTR("command"));
    else if (*t_expr_error == nil)
        ctxt . SetItToValue(OXTSTR("expression"));
    else
    {
        OXTStringRef t_error;
        if (t_expr_pos > OXTU_max(t_call_pos, t_cmd_pos))
            t_error = *t_expr_error;
        else if (t_call_pos > t_cmd_pos)
            t_error = *t_call_error;
        else
            t_error = *t_cmd_error;

        ctxt . SetTheResultToValue(t_error);
        ctxt . SetItToValue(OXTSTR("neither"));
    }
}

///////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////////////

//#include "tokenizer.h"

OXTIdeSyntaxTokenize::OXTIdeSyntaxTokenize(void)
	: m_script(NULL)
{
}

OXTIdeSyntaxTokenize::~OXTIdeSyntaxTokenize(void)
{
	delete m_script;
}

Parse_stat OXTIdeSyntaxTokenize::parse(OXTScriptPoint& sp)
{
	initpoint(sp);

	Parse_stat t_stat;
	t_stat = PS_NORMAL;

	if (t_stat == PS_NORMAL)
	{
		m_script = new (nothrow) OXTChunk(True);
		t_stat = m_script -> parse(sp, False);
	}

	return t_stat;
}

void OXTIdeSyntaxTokenize::exec_ctxt(OXTExecContext& ctxt)
{
    // do nothing
}

///////////////////////////////////////////////////////////////////////////////

//#include "recognizer.h"

OXTIdeSyntaxRecognize::OXTIdeSyntaxRecognize(void)
	: m_script(NULL), m_language(NULL)
{
}

OXTIdeSyntaxRecognize::~OXTIdeSyntaxRecognize(void)
{
	delete m_script;
	delete m_language;
}

Parse_stat OXTIdeSyntaxRecognize::parse(OXTScriptPoint& sp)
{
	initpoint(sp);

	Parse_stat t_stat;
	t_stat = PS_NORMAL;

	if (t_stat == PS_NORMAL)
		t_stat = sp . parseexp(False, True, &m_script);

	if (t_stat == PS_NORMAL)
		t_stat = sp . skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH);

	if (t_stat == PS_NORMAL)
		t_stat = sp . parseexp(False, True, &m_language);

	return t_stat;
}

void OXTIdeSyntaxRecognize::exec_ctxt(OXTExecContext &ctxt)
{
    // Do nothing
}

///////////////////////////////////////////////////////////////////////////////

// filter controls of stack <stack> where <prop> <op> <pattern>

struct OXTIdeFilterControlsVisitor: public OXTObjectVisitor
{
    OXTExecContext &m_ctxt;
	OXTIdeFilterControlsProperty m_property;
    OXTIdeFilterControlsOperator m_operator;
    OXTStringRef m_pattern;
    OXTListRef m_value;
	
    uint32_t m_card_id;

    OXTIdeFilterControlsVisitor(OXTExecContext&ctxt, OXTIdeFilterControlsProperty p_property, OXTIdeFilterControlsOperator p_operator, OXTStringRef p_pattern)
        : m_ctxt(ctxt), m_property(p_property), m_operator(p_operator)
    {
        m_pattern = OXTValueRetain(p_pattern);
        OXTMust(OXTListCreateMutable('\n', m_value));
    }

    ~OXTIdeFilterControlsVisitor()
    {
        OXTValueRelease(m_pattern);
        OXTValueRelease(m_value);
    }
	
	virtual bool OnCard(OXTCard *p_card)
	{
		m_card_id = p_card -> getid();
		return OXTObjectVisitor::OnCard(p_card);
	}
	
	virtual bool OnObject(OXTObject *p_object)
    {
        OXTAutoValueRef t_left_value;

        switch(m_property)
        {
            case kOXTIdeFilterPropertyScriptLines:
            {
                uindex_t t_count;
                t_count = 0;
                uindex_t t_pos;
                t_pos = 0;
                if (p_object -> _getscript() != nil)
                {
                    while(t_pos != OXTStringGetLength(p_object -> _getscript()))
                    {
                        if (OXTStringGetNativeCharAtIndex(p_object -> _getscript(), t_pos) == '\n')
                            t_count += 1;
                        t_pos++;
                    }
                }
                OXTMust(OXTNumberCreateWithUnsignedInteger(t_count, (OXTNumberRef&)&t_left_value));
            }
            break;
            case kOXTIdeFilterPropertyName:
                if (p_object -> getname() != nil)
                    t_left_value = p_object->getname();
                else
                    t_left_value = kOXTEmptyString;
                break;
            case kOXTIdeFilterPropertyVisible:
                if (p_object -> getflag(F_VISIBLE))
                    t_left_value = kOXTTrue;
                else
                    t_left_value = kOXTFalse;
                break;
            case kOXTIdeFilterPropertyType:
                OXTMust(OXTStringCreateWithNativeChars((char_t*)p_object -> gettypestring(), OXTCStringLength(p_object -> gettypestring()), (OXTStringRef&)&t_left_value));
                break;
			case kOXTIdeFilterPropertyNone:
				break;
        }

        bool t_accept;
        t_accept = false;
        switch(m_operator)
        {
            case kOXTIdeFilterOperatorLessThan:
                OXTLogicEvalIsLessThan(m_ctxt, *t_left_value, m_pattern, t_accept);
                break;
            case kOXTIdeFilterOperatorLessThanOrEqual:
                OXTLogicEvalIsLessThanOrEqualTo(m_ctxt, *t_left_value, m_pattern, t_accept);
                break;
            case kOXTIdeFilterOperatorEqual:
                OXTLogicEvalIsEqualTo(m_ctxt, *t_left_value, m_pattern, t_accept);
                break;
            case kOXTIdeFilterOperatorNotEqual:
                OXTLogicEvalIsNotEqualTo(m_ctxt, *t_left_value, m_pattern, t_accept);
                break;
            case kOXTIdeFilterOperatorGreaterThanOrEqual:
                OXTLogicEvalIsGreaterThanOrEqualTo(m_ctxt, *t_left_value, m_pattern, t_accept);
                break;
            case kOXTIdeFilterOperatorGreaterThan:
                OXTLogicEvalIsGreaterThan(m_ctxt, *t_left_value, m_pattern, t_accept);
                break;
            case kOXTIdeFilterOperatorBeginsWith:
            {
                OXTAutoStringRef t_whole;
                if (!m_ctxt . ConvertToString(*t_left_value, &t_whole)
                        || OXTStringGetLength(*t_whole) < OXTStringGetLength(m_pattern))
                    t_accept = false;
                else
                    t_accept = OXTStringBeginsWith(*t_whole, m_pattern, kOXTStringOptionCompareCaseless);
            }
            break;
            case kOXTIdeFilterOperatorEndsWith:
            {
                OXTAutoStringRef t_whole;
                if (!m_ctxt . ConvertToString(*t_left_value, &t_whole)
                        || OXTStringGetLength(*t_whole) < OXTStringGetLength(m_pattern))
                    t_accept = false;
                else
                    t_accept = OXTStringEndsWith(*t_whole, m_pattern, kOXTStringOptionCompareCaseless);
            }
            break;
            case kOXTIdeFilterOperatorContains:
            {
                uint4 i;
                i = 0;
                OXTAutoStringRef t_whole;
                if (!m_ctxt . ConvertToString(*t_left_value, &t_whole)
                        || !OXTStringFirstIndexOf(*t_whole, m_pattern, 0, kOXTStringOptionCompareExact, i))
                    t_accept = false;
                else
                    t_accept = true;

            }
            break;
				
			case kOXTIdeFilterOperatorNone:
				break;
				
        }

        if (t_accept)
            OXTOrTellScript(OXTListAppendFormat(m_value, "%d,%d", p_object -> getid(), m_card_id));

        return true;
	}

    bool GetValue(OXTStringRef &r_value)
    {
        return OXTListCopyAsString(m_value, r_value);
    }
};

OXTIdeFilterControls::OXTIdeFilterControls(void)
	: m_property(kOXTIdeFilterPropertyNone), m_operator(kOXTIdeFilterOperatorNone), m_pattern(nil), m_stack(nil)
{
}

OXTIdeFilterControls::~OXTIdeFilterControls(void)
{
	delete m_pattern;
	delete m_stack;
}

Parse_stat OXTIdeFilterControls::parse(OXTScriptPoint& sp)
{
	Parse_stat t_stat;
	t_stat = PS_NORMAL;
	
	if (t_stat == PS_NORMAL)
		t_stat = sp . skip_token(SP_FACTOR, TT_OF, PT_OF);

	if (t_stat == PS_NORMAL)
	{
		m_stack = new (nothrow) OXTChunk(false);
		t_stat = m_stack -> parse(sp, False);
	}
	
	if (t_stat == PS_NORMAL)
		t_stat = sp . skip_token(SP_MARK, TT_UNDEFINED, OXT_WHERE);
	
	Symbol_type t_type;
	if (t_stat == PS_NORMAL && (sp . next(t_type) != PS_NORMAL || t_type != ST_ID))
		t_stat = PS_ERROR;
	
	if (t_stat == PS_NORMAL)
	{
		if (sp . token_is_cstring("scriptlines"))
			m_property = kOXTIdeFilterPropertyScriptLines;
		else if (sp . token_is_cstring("name"))
			m_property = kOXTIdeFilterPropertyName;
		else if (sp . token_is_cstring("visible"))
			m_property = kOXTIdeFilterPropertyVisible;
		else if (sp . token_is_cstring("type"))
			m_property = kOXTIdeFilterPropertyType;
		else
			t_stat = PS_ERROR;
	}
	
	if (t_stat == PS_NORMAL)
	{
		if (sp . skip_token(SP_FACTOR, TT_BINOP, O_LT) == PS_NORMAL)
			m_operator = kOXTIdeFilterOperatorLessThan;
		else if (sp . skip_token(SP_FACTOR, TT_BINOP, O_LE) == PS_NORMAL)
			m_operator = kOXTIdeFilterOperatorLessThanOrEqual;
		else if (sp . skip_token(SP_FACTOR, TT_BINOP, O_EQ) == PS_NORMAL)
			m_operator = kOXTIdeFilterOperatorEqual;
		else if (sp . skip_token(SP_FACTOR, TT_BINOP, O_NE) == PS_NORMAL)
			m_operator = kOXTIdeFilterOperatorNotEqual;
		else if (sp . skip_token(SP_FACTOR, TT_BINOP, O_GE) == PS_NORMAL)
			m_operator = kOXTIdeFilterOperatorGreaterThanOrEqual;
		else if (sp . skip_token(SP_FACTOR, TT_BINOP, O_GT) == PS_NORMAL)
			m_operator = kOXTIdeFilterOperatorGreaterThan;
		else if (sp . skip_token(SP_FACTOR, TT_BINOP, O_BEGINS_WITH) == PS_NORMAL)
		{
			if (sp . skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL)
				m_operator = kOXTIdeFilterOperatorBeginsWith;
			else
				t_stat = PS_ERROR;
		}
		else if (sp . skip_token(SP_FACTOR, TT_BINOP, O_ENDS_WITH) == PS_NORMAL)
		{
			if (sp . skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL)
				m_operator = kOXTIdeFilterOperatorEndsWith;
			else
				t_stat = PS_ERROR;
		}
		else if (sp . skip_token(SP_FACTOR, TT_BINOP, O_CONTAINS) == PS_NORMAL)
			m_operator = kOXTIdeFilterOperatorContains;
	}
	
	if (t_stat == PS_NORMAL)
		t_stat = sp . parseexp(False, True, &m_pattern);
	
	return t_stat;
}

void OXTIdeFilterControls::exec_ctxt(OXTExecContext &ctxt)
{
    OXTObject *t_stack;
    uint32_t t_part_id;

    if (!m_stack -> getobj(ctxt, t_stack, t_part_id, True))
        return;

    if (t_stack -> gettype() != CT_STACK)
    {
        ctxt . Throw();
        return;
    }

    OXTAutoStringRef t_pattern;
    if (!ctxt . EvalExprAsStringRef(m_pattern, EE_IDE_BADPATTERN, &t_pattern))
        return;

    OXTIdeFilterControlsVisitor t_visitor(ctxt, m_property, m_operator, *t_pattern);

    OXTCard *t_card, *t_cards;
    t_cards = ((OXTStack *)t_stack) -> getcards();
    t_card = t_cards;
    do
    {
        t_card -> visit(VISIT_STYLE_DEPTH_LAST, 0, &t_visitor);
        t_card = t_card -> next();
    }
    while(t_card != t_cards);

    OXTAutoStringRef t_string;
    t_visitor . GetValue(&t_string);

    ctxt . SetItToValue(*t_string);
}

///////////////////////////////////////////////////////////////////////////////

