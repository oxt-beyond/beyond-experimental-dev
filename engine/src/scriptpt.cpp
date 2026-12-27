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

#include "prefix.h"

#include "globdefs.h"
#include "parsedef.h"
#include "filedefs.h"

#include "scriptpt.h"

#include "hndlrlst.h"
#include "handler.h"
#include "keywords.h"
#include "property.h"
#include "chunk.h"
#include "funcs.h"
#include "operator.h"
#include "operatorchain.h"
#include "literal.h"
#include "newobj.h"
#include "mcerror.h"
#include "util.h"
#include "variable.h"

#include "engine-settings.h"
#include "callstack.h"

#define LOWERED_PAD 64

extern const uint8_t type_table[];
extern const uint8_t unicode_type_table[];
extern const Cvalue *constant_table;
extern const uint4 constant_table_size;
extern const LT * const table_pointers[];
extern const uint2 table_sizes[];
extern const LT command_table[];
extern const uint4 command_table_size;
extern const LT factor_table[];
extern const uint4 factor_table_size;

static struct { codepoint_t codepoint; Symbol_type type; } remainder_table[] =
{
    { 0x0131,  ST_ID },    //    �
    { 0x0152,  ST_ID },    //    �
    { 0x0153,  ST_ID },    //    �
    { 0x0178,  ST_ID },    //    �
    { 0x0192,  ST_ID },    //    �
    { 0x02C6,  ST_ID },    //    �
    { 0x02C7,  ST_ID },    //    �
    { 0x02D8,  ST_ID },    //    �
    { 0x02D9,  ST_ID },    //    �
    { 0x02DA,  ST_ID },    //    �
    { 0x02DB,  ST_ID },    //    �
    { 0x02DC,  ST_ID },    //    �
    { 0x02DD,  ST_ID },    //    �
    { 0x03A9,  ST_ID },    //    �
    { 0x03C0,  ST_ID },    //    �
    { 0x2013,  ST_ID },    //    �
    { 0x2014,  ST_ID },    //    �
    { 0x2018,  ST_ID },    //    �
    { 0x2019,  ST_ID },    //    �
    { 0x201A,  ST_ID },    //    �
    { 0x201C,  ST_ID },    //    �
    { 0x201D,  ST_ID },    //    �
    { 0x201E,  ST_ID },    //    �
    { 0x2020,  ST_ID },    //    �
    { 0x2021,  ST_ID },    //    �
    { 0x2022,  ST_ID },    //    �
    { 0x2026,  ST_ID },    //    �
    { 0x2030,  ST_ID },    //    �
    { 0x2039,  ST_ID },    //    �
    { 0x203A,  ST_ID },    //    �
    { 0x2044,  ST_ID },    //    �
    { 0x20AC,  ST_ID },    //    �
    { 0x2122,  ST_ID },    //    �
    { 0x2202,  ST_ID },    //    �
    { 0x2206,  ST_ID },    //    �
    { 0x220F,  ST_ID },    //    �
    { 0x2211,  ST_ID },    //    �
    { 0x221A,  ST_ID },    //    �
    { 0x221E,  ST_ID },    //    �
    { 0x222B,  ST_ID },    //    �
    { 0x2248,  ST_ID },    //    �
    { 0x2260,  ST_OP },    //    �
    { 0x2264,  ST_OP },    //    �
    { 0x2265,  ST_OP },    //    �
    { 0x25CA,  ST_ID },    //    �
    { 0xF8FF,  ST_ID },    //    �
    { 0xFB01,  ST_ID },    //    �
    { 0xFB02,  ST_ID }     //    �
};

static const unichar_t open_comment[] = {'<', '!', '-', '-'};
static const unichar_t close_comment[] = {'-', '-', '>'};
static const unichar_t rev_tag[] = {'r','e','v'};
static const unichar_t livecode_tag[] = {'l','i','v', 'e', 'c', 'o', 'd', 'e'};

MCScriptPoint::MCScriptPoint(MCObject *o, MCHandlerlist *hl, MCDataRef s)
{
    utf16_script = MCValueRetain(s);
    length = MCDataGetLength(s) / 2 - 1;
    
	curobj = o;
	curhlist = hl;
	curhandler = NULL;
	curptr = tokenptr = backupptr = (const unichar_t *)MCDataGetBytePtr(utf16_script);
    endptr = curptr + length;
    
    uindex_t t_index = 0;
    codepoint = MCUnicodeCodepointAdvance(curptr, length, t_index);
    curlength = t_index;
    
	line = pos = 1;
	escapes = False;
	tagged = False;
	in_tag = False;
	was_in_tag = False;
	m_key_colon = false;
	m_literal_arrays = true;
	m_constant_expression = false;
	inittext();
	token_nameref = MCValueRetain(kMCEmptyName);
}

MCScriptPoint::MCScriptPoint(MCObject *o, MCHandlerlist *hl, MCStringRef s)
{
    unichar_t *t_unicode_string;
    /* UNCHECKED */ MCStringConvertToUnicode(s, t_unicode_string, length);
    /* UNCHECKED */ MCDataCreateWithBytesAndRelease((byte_t *)t_unicode_string, (length + 1) * 2, utf16_script);
    
    curobj = o;
    curhlist = hl;
    curhandler = NULL;
    curptr = tokenptr = backupptr = (const unichar_t *)MCDataGetBytePtr(utf16_script);
    endptr = curptr + length;
    
    uindex_t t_index = 0;
    codepoint = MCUnicodeCodepointAdvance(curptr, length, t_index);
    curlength = t_index;
    
    line = pos = 1;
    escapes = False;
    tagged = False;
    in_tag = False;
    was_in_tag = False;
    m_key_colon = false;
    m_literal_arrays = true;
    m_constant_expression = false;
    inittext();
    token_nameref = MCValueRetain(kMCEmptyName);
}

MCScriptPoint::MCScriptPoint(MCScriptPoint &sp)
{
    utf16_script = MCValueRetain(sp . utf16_script);
    endptr = sp.endptr;
    codepoint = sp.codepoint;
    curlength = sp.curlength;
	curobj = sp.curobj;
	curhlist = sp.curhlist;
	curhandler = sp.curhandler;
	curptr = sp.curptr;
	tokenptr = sp.tokenptr;
	backupptr = sp.backupptr;
	token = sp.token;
	line = sp.line;
	pos = sp.pos;
	escapes = sp.escapes;
	tagged = sp.tagged;
	in_tag = sp.in_tag;
	was_in_tag = sp.was_in_tag;
	m_key_colon = sp.m_key_colon;
	m_literal_arrays = sp.m_literal_arrays;
	m_constant_expression = sp.m_constant_expression;
	inittext();
	copytext(sp);
	token_nameref = MCValueRetain(kMCEmptyName);
    m_type = ST_UNDEFINED;
}

MCScriptPoint::MCScriptPoint(MCExecContext &ctxt)
    : utf16_script(MCValueRetain(kMCEmptyData)),
      length(MCDataGetLength(utf16_script)/sizeof(unichar_t)),
      curptr(reinterpret_cast<const unichar_t*>(MCDataGetBytePtr(utf16_script))),
      tokenptr(curptr),
      backupptr(curptr),
      endptr(curptr + length)
{
    codepoint = '\0';
    curlength = 1;
    curobj = ctxt . GetObject();
    curhlist = ctxt . GetHandlerList();
    curhandler = ctxt . GetHandler();
    line = pos = 0;
    escapes = False;
    tagged = False;
    in_tag = False;
    was_in_tag = False;
    m_key_colon = false;
    m_literal_arrays = true;
    m_constant_expression = false;
    inittext();
    token_nameref = MCValueRetain(kMCEmptyName);
    m_type = ST_UNDEFINED;
}

MCScriptPoint::MCScriptPoint(MCExecContext &ctxt, MCStringRef p_string)
{
    unichar_t *t_unicode_string;
	/* UNCHECKED */ MCStringConvertToUnicode(p_string, t_unicode_string, length);
	/* UNCHECKED */ MCDataCreateWithBytesAndRelease((byte_t *)t_unicode_string, (length + 1) * 2, utf16_script);
    
    curobj = ctxt . GetObject();
    curhlist = ctxt . GetHandlerList();
    curhandler = ctxt . GetHandler();
    curptr = tokenptr = backupptr = (const unichar_t *)MCDataGetBytePtr(utf16_script);
    endptr = curptr + length;
    
    uindex_t t_index = 0;
    codepoint = MCUnicodeCodepointAdvance(curptr, length, t_index);
    curlength = t_index;
    
    line = pos = 0;
    escapes = False;
    tagged = False;
    in_tag = False;
    was_in_tag = False;
    m_key_colon = false;
    m_literal_arrays = true;
    m_constant_expression = false;
    inittext();
    token_nameref = MCValueRetain(kMCEmptyName);
    
    m_type = ST_UNDEFINED;
}

MCScriptPoint::MCScriptPoint(MCStringRef p_string)
{
    unichar_t *t_unicode_string;
	/* UNCHECKED */ MCStringConvertToUnicode(p_string, t_unicode_string, length);
	/* UNCHECKED */ MCDataCreateWithBytesAndRelease((byte_t *)t_unicode_string, (length + 1) * 2, utf16_script);
    
	curobj = NULL;
	curhlist = NULL;
	curhandler = NULL;
	curptr = tokenptr = backupptr = (const unichar_t *)MCDataGetBytePtr(utf16_script);
    endptr = curptr + length;
    
    uindex_t t_index = 0;
    codepoint = MCUnicodeCodepointAdvance(curptr, length, t_index);
    curlength = t_index;
    
	line = pos = 0;
	escapes = False;
	tagged = False;
	in_tag = False;
	was_in_tag = False;
	m_key_colon = false;
	m_literal_arrays = true;
	m_constant_expression = false;
	inittext();
	token_nameref = MCValueRetain(kMCEmptyName);
    
    m_type = ST_UNDEFINED;
}

MCScriptPoint& MCScriptPoint::operator =(const MCScriptPoint& sp)
{
    MCValueAssign(utf16_script, sp . utf16_script);
    codepoint = sp.codepoint;
    curlength = sp.curlength;;
    
	curobj = sp.curobj;
	curhlist = sp.curhlist;
	curhandler = sp.curhandler;
	curptr = sp.curptr;
	tokenptr = sp.tokenptr;
	backupptr = sp.backupptr;
    endptr = sp.endptr;
	token = sp.token;
	line = sp.line;
	pos = sp.pos;
    m_type = sp.m_type;
    m_key_colon = sp.m_key_colon;
    m_literal_arrays = sp.m_literal_arrays;
    m_constant_expression = sp.m_constant_expression;
    copytext(sp);
    MCValueAssign(token_nameref, sp.token_nameref);
	return *this;
}

MCScriptPoint::~MCScriptPoint()
{
	MCValueRelease(token_nameref);
	MCValueRelease(utf16_script);
	MCValueRelease(m_text_value);
}

void MCScriptPoint::restore(const MCScriptPoint &sp)
{
	*this = sp;
	length = sp.length;
	escapes = sp.escapes;
	tagged = sp.tagged;
	in_tag = sp.in_tag;
	was_in_tag = sp.was_in_tag;
}

void MCScriptPoint::cleartoken(void)
{
	token . setlength(0);
	MCValueAssign(token_nameref, kMCEmptyName);
	MCValueRelease(m_text_value);
	m_text_value = nil;
}

bool MCScriptPoint::token_is_cstring(const char *p_cstring)
{
	return MCStringIsEqualToCString(gettoken_stringref(), p_cstring, kMCCompareCaseless);
}

MCNameRef MCScriptPoint::gettoken_nameref(void)
{
	if (MCNameIsEmpty(token_nameref))
    {
        MCAutoStringRef t_string_token;
        if (token_nameref != nil)
            MCValueRelease(token_nameref);
        // OXT-Beyond: multi-line text has its value apart (readtext)
        if (m_text_value != nil)
            t_string_token = m_text_value;
        else
        /* UNCHECKED */ MCStringCreateWithBytes((const byte_t *)token . getstring(), (token . getlength() * 2), kMCStringEncodingUTF16, false, &t_string_token);
		/* UNCHECKED */ MCNameCreate(*t_string_token, token_nameref);
    }
	return token_nameref;
}

MCStringRef MCScriptPoint::gettoken_stringref(void)
{
	MCNameRef t_name_token;
	t_name_token = gettoken_nameref();
	return MCNameGetString(t_name_token);
}

Symbol_type MCScriptPoint::gettype(codepoint_t p_codepoint)
{
    Symbol_type type;
    type = ST_UNDEFINED;
    
    // Check type table for first 256 Unicode codepoints
    if (p_codepoint <= 0x00FF)
        type = unicode_type_table[p_codepoint];
    
    if (type == ST_UNDEFINED)
    {
        // Otherwise check mac roman from 128 - 256
        uint2 high = ELEMENTS(remainder_table);
        uint2 low = 0;
        codepoint_t t_new_codepoint;
        
        while (low < high)
        {
            uint2 mid = low + ((high - low) >> 1);
            t_new_codepoint = remainder_table[mid] . codepoint;
            if (t_new_codepoint == p_codepoint)
                return remainder_table[mid] . type;
            
            if (t_new_codepoint > p_codepoint)
                high = mid;
            else
                low = mid + 1;
        }
    }
    
    return type;
}

bool MCScriptPoint::is_identifier(codepoint_t p_codepoint, bool p_initial)
{
    Symbol_type t_type;
    t_type = gettype(p_codepoint);
    if (t_type != ST_UNDEFINED)
    {
        if (t_type == ST_ID || (!p_initial && t_type == ST_NUM))
            return true;
        
        return false;
    }
    
    if (p_initial)
        return MCUnicodeIsIdentifierInitial(p_codepoint);
    
    return MCUnicodeIsIdentifierContinue(p_codepoint);
}

void MCScriptPoint::advance(uindex_t number)
{
    curptr += curlength;
    
    uindex_t t_index = 0;
    while (--number)
        MCUnicodeCodepointAdvance(curptr, endptr - curptr, t_index);

    curptr += t_index;
    
    t_index = 0;
    codepoint = MCUnicodeCodepointAdvance(curptr, endptr - curptr, t_index);
    curlength = t_index;
}

codepoint_t MCScriptPoint::getcurrent()
{
    return codepoint;
}

codepoint_t MCScriptPoint::getnext()
{
    uindex_t t_index = 0;
    return MCUnicodeCodepointAdvance((curptr + curlength), endptr - curptr - curlength, t_index);
}

codepoint_t MCScriptPoint::getcodepointatindex(uindex_t p_index)
{
    uindex_t t_index = 0;
    while (p_index--)
        MCUnicodeCodepointAdvance(curptr, endptr - curptr - t_index, t_index);
    
    return MCUnicodeCodepointAdvance(curptr, endptr - curptr - t_index, t_index);
}

void MCScriptPoint::setcurptr(const unichar_t *ptr)
{
    curptr = ptr;
    uindex_t t_index = 0;
    codepoint = MCUnicodeCodepointAdvance(curptr, endptr - curptr, t_index);
    curlength = t_index;
}

#ifdef OLD_SCRIPT_POINT
Parse_stat MCScriptPoint::skip_space()
{
	for(;;)
	{
        if (gettype(*curptr) == ST_SPC)
			curptr++;
		else
			break;
	}
    
	switch (gettype(*curptr))
	{
        case ST_COM:
            while (*curptr && gettype(*curptr) != ST_EOL)
                curptr++;
            if (!*curptr)
                return PS_EOF;
            return PS_EOL;
        case ST_MIN:
            if (gettype(*(curptr + 1), true) == ST_MIN)
            {
                while (*curptr && gettype(*curptr) != ST_EOL)
                    curptr++;
                if (*curptr)
                    return PS_EOL;
                else
                    return PS_EOF;
            }
            else
                return PS_NORMAL;
        case ST_OP:
            if (*curptr == '/' && *(curptr + 1) == '/')
            {
                while (*curptr && gettype(*curptr) != ST_EOL)
                    curptr++;
                if (*curptr)
                    return PS_EOL;
                else
                    return PS_EOF;
            }
            else
                if (*curptr == '/' && *(curptr + 1) == '*')
                {
                    const unichar_t *startptr = curptr;
                    const uint2 startline = line;
                    const uint2 startpos = pos;
                    do
                    {
                        curptr++;
                        if (*curptr == '*' && *(curptr + 1) == '/')
                            break;
                        if (gettype(*curptr) == ST_EOL)
                        {
                            // MW-2011-06-23: [[ SERVER ]] If the line ends with CR LF
                            //   then eat the LF.
                            if (curptr[0] == 13 && curptr[1] == 10)
                                curptr++;
                            
                            line++;
                            pos = 1;
                        }
                        else
                            pos++;
                    }
                    while (*curptr);
                    if (*curptr)
                    {
                        curptr += 2;
                        return skip_space();
                    }
                    else
                    {
                        curptr = startptr;
                        line = startline;
                        pos = startpos;
                        return PS_ERROR;
                    }
                }
                else
                    return PS_NORMAL;
        case ST_ESC:
            while (*curptr && gettype(*curptr) != ST_EOL)
                curptr++;
            if (!*curptr)
                return PS_EOF;
            // MW-2011-06-23: [[ SERVER ]] If the line ends with CR LF
            //   then eat the LF.
            if (curptr[0] == 13 && curptr[1] == 10)
                curptr++;
            curptr++;
            line++;
            pos = 1;
            return skip_space();
        case ST_EOF:
            return PS_EOF;
        case ST_SEMI:
        case ST_EOL:
            return PS_EOL;
        case ST_ERR:
            return PS_ERROR;
        case ST_TAG:
            // MW-2011-06-23: [[ SERVER ]] Make sure we return EOL when we
            //   encounter '?>' (?> is a command separator, essentially)
            if (in_tag && curptr[1] == '>')
                return PS_EOL;
            return PS_NORMAL;
        default:
            return PS_NORMAL;
	}
}

Parse_stat MCScriptPoint::skip_eol()
{
	Symbol_type type;
	Boolean lit = False;
	do
	{
		type = gettype(*curptr);
		if (type == ST_EOF)
			return PS_EOF;
		if (type == ST_LIT)
			lit = !lit;
		// MW-2011-06-23: [[ SERVER ]] When we are asked to skip past a ?>
		//   we must eat the following newling - PHP-semantics.
		if (in_tag && type == ST_TAG && curptr[1] == '>')
		{
			in_tag = False;
			
			// Make sure we eat a subsequence newline
			if (curptr[2] == 10)
			{
				// Take account of CR LF line ending
				if (curptr[3] == 13)
					curptr += 1;
				
				pos = 1;
				curptr += 3;
				line += 1;
			}
			else
			{
				pos += 2;
				curptr += 2;
			}
            
			tokenptr = curptr;
			break;
		}
		curptr++;
	}
	while (type != ST_EOL && (type != ST_SEMI || lit));
	if (type == ST_EOL)
	{
		// MW-2011-06-23: [[ SERVER ]] If the line ends with CR LF
		//   then eat the LF.
		if (curptr[-1] == 13 && curptr[0] == 10)
			curptr++;
		line++;
		pos = 1;
		tokenptr = curptr;
	}
	return PS_NORMAL;
}

Parse_stat MCScriptPoint::backup()
{
	if (curptr == tokenptr)
	{
		pos -= curptr - backupptr;
		curptr = backupptr;
	}
	else
	{
		pos -= curptr - tokenptr;
		curptr = tokenptr;
		
		// MW-2011-06-23: [[ SERVER ]] Restore the backup 'in tag' state.
		if (tagged)
			in_tag = was_in_tag;
	}
	cleartoken();
	return PS_NORMAL;
}

Parse_stat MCScriptPoint::next(Symbol_type &type)
{
	Parse_stat stat;
	
	cleartoken();
    
	const unichar_t *startptr = curptr;
	
	// MW-2011-06-23: [[ SERVER ]] If we are in tagged mode and not in a tag, we
    //   check to see if there is a ST_DATA to produce. This involves advancing
    //   through the input buffer until we encounter a '<?rev'
	if (tagged && !in_tag)
	{
		// We were previously not in a tag, so we need to potentially skip '?>' and subsequent
		// newline. (Indeed, this will be case if we are not at the start)
		if ((line != 1 || pos != 1) && curptr[0] == '?' && curptr[1] == '>')
		{
			if (curptr[2] == 10)
			{
				// Take account of CR LF line ending
				if (curptr[3] == 13)
					curptr += 1;
				pos = 1;
				curptr += 3;
				line += 1;
			}
			else
			{
				pos += 2;
				curptr += 2;
			}
			startptr = curptr;
		}
		
		// Store the previous tag state for backup purposes.
		was_in_tag = False;
		
		// We will be inside a tag after this (or at the end!)
		in_tag = True;
		
		// Stores the length of the <? tag (if found)
		uint32_t t_tag_length = 0;
        
		// Loop until a NUL char, or we find '<?rev'
		bool t_in_comment;
		t_in_comment = false;
		while(*curptr != '\0')
		{
			if (!t_in_comment && curptr[0] == '<' && curptr[1] == '!' && curptr[2] == '-' && curptr[3] == '-')
			{
				pos += 4;
				curptr += 4;
				t_in_comment = true;
				continue;
			}
			else if (t_in_comment && curptr[0] == '-' && curptr[1] == '-' && curptr[2] == '>')
			{
				pos += 3;
				curptr += 3;
				t_in_comment = false;
				continue;
			}
			else if (!t_in_comment && curptr[0] == '<' && curptr[1] == '?')
			{
				if (curptr[2] == 'r' && curptr[3] == 'e' && curptr[4] == 'v')
				{
					t_tag_length = 5;
					break;
				}
				else if (curptr[2] == 'l' && curptr[3] == 'c')
				{
					t_tag_length = 4;
					break;
				}
				else if (strncmp((const char *)(curptr + 2), "livecode", 8) == 0)
				{
					t_tag_length = 10;
					break;
				}
			}
            
			// Check for and advance past any newlines
			if (curptr[0] == 13)
			{
				if (curptr[1] == 10)
					curptr += 1;
                
				pos = 1, line += 1;
			}
			else if (curptr[0] == 10)
				pos = 1, line += 1;
			
			pos += 1;
			curptr += 1;
		}
		
		if (curptr != startptr)
		{
			// Type of symbol is ST_DATA
			type = ST_DATA;
			
			// Set the previous token-pointer
			backupptr = tokenptr;
			
			// Token starts at start (should be immediately after a ?> or beginning of file).
			tokenptr = startptr;
			
			// Set the token string appropriately.
			token.setstring((const char *)tokenptr);
			token.setlength(curptr - tokenptr);
			
			// If we aren't looking at the end of the data, then advance by 5 to skip '<?rev'.
			if (*curptr != '\0')
				curptr += t_tag_length;
			
			// Return our token.
			return PS_NORMAL;
		}
		else
		{
			// There is no literal data, so just advance curptr and carry on.
			if (*curptr != '\0')
				curptr += t_tag_length;
		}
	}
	else if (tagged)
		was_in_tag = True;
	
	if ((stat = skip_space()) != PS_NORMAL)
	{
		if (stat == PS_ERROR)
			adderror(PE_PARSE_BADCHAR);
		token.setstring((const char *)curptr);
		return stat;
	}
	
    if (is_identifier(*curptr, true))
        type = ST_ID;
    else
        type = gettype(*curptr);
    
	if (type == ST_TAG)
	{
		if (tagged && curptr[1] == '>')
			return PS_EOL;
		else
			type = ST_ID;
	}
	if (type == ST_EOF)
	{
		token.setstring((const char *)curptr);
		return PS_EOF;
	}
	if (type == ST_EOL || type == ST_SEMI)
		return PS_EOL;
	if (curptr != tokenptr)
	{
		backupptr = tokenptr;
		tokenptr = curptr;
	}
	if (type == ST_LIT)
		curptr++;
	token.setstring((const char *)curptr);
    
	switch (type)
	{
        case ST_ID:
            if (curptr[0] == '$' && curptr[1] == '#')
            {
                curptr += 2;
            }
            else
            {
                while (True)
                {
                    if (!is_identifier(*curptr, false))
                    {
                        // Anything other than TAG or TAG> causes the token to finish.
                        if (gettype(*curptr) != ST_TAG || (tagged && curptr[1] == '>'))
                            break;
                    }
                    curptr++;
                }
            }
            break;
        case ST_LIT:
            while (True)
            {
                Symbol_type newtype = gettype(*curptr);
                if (escapes && newtype == ST_ESC && *(curptr + 1))
                    curptr += 2;
                else
                {
                    if (newtype == ST_EOL || newtype == ST_EOF)
                    {
                        adderror(PE_PARSE_BADLIT);
                        return PS_ERROR;
                    }
                    else
                        if (newtype == ST_LIT)
                            break;
                    curptr++;
                }
            }
            break;
        case ST_OP:
            while (True)
            {
                Symbol_type newtype = gettype(*curptr);
                if (newtype != type)
                    break;
                curptr++;
            }
            break;
        case ST_NUM:
            while (True)
            {
                Symbol_type newtype = gettype(*curptr);
                if (newtype != type)
                {
                    char c = MCS_tolower(*curptr);
                    if (c == 'e')
                    {
                        if (*(curptr + 1) == '+' || *(curptr + 1) == '-')
                            curptr++;
                    }
                    else
                        if (c != 'x' && (c < 'a' || c > 'f'))
                            break;
                }
                curptr++;
            }
            break;
        default:
            curptr++;
            break;
	}
	if (type == ST_LIT && gettype(*curptr) == ST_LIT)
	{
		token.setlength(curptr - tokenptr - 1);
		curptr++;
	}
	else
		token.setlength(curptr - tokenptr);
	pos += curptr - startptr;
    
	m_type = type;
	return PS_NORMAL;
}

Parse_stat MCScriptPoint::nexttoken()
{
	Symbol_type type;
	Parse_stat ps = next(type);
	while (ps == PS_EOL)
	{
		skip_eol();
		ps = next(type);
	}
	return ps;
}
#endif

Parse_stat MCScriptPoint::skip_space()
{
	while (gettype(getcurrent()) == ST_SPC)
        advance();
    
	switch (gettype(getcurrent()))
	{
        case ST_COM:
            while (*curptr && gettype(getcurrent()) != ST_EOL)
                advance();
            if (!*curptr)
                return PS_EOF;
            return PS_EOL;
        case ST_MIN:
            if (gettype(getnext()) == ST_MIN)
            {
                while (*curptr && gettype(getcurrent()) != ST_EOL)
                    advance();
                if (*curptr)
                    return PS_EOL;
                else
                    return PS_EOF;
            }
            else
                return PS_NORMAL;
        case ST_OP:
            if (getcurrent() == '/' && getnext() == '/')
            {
                while (*curptr && gettype(getcurrent()) != ST_EOL)
                    advance();
                if (*curptr)
                    return PS_EOL;
                else
                    return PS_EOF;
            }
            else
                if (getcurrent() == '/' && getnext() == '*')
                {
                    const unichar_t *startptr = curptr;
                    const uint2 startline = line;
                    const uint2 startpos = pos;
                    do
                    {
                        advance();
                        if (getcurrent() == '*' && getnext() == '/')
                        {
                            advance(2);
                            return skip_space();
                        }
                        if (gettype(getcurrent()) == ST_EOL)
                        {
                            // MW-2011-06-23: [[ SERVER ]] If the line ends with CR LF
                            //   then eat the LF.
                            if (curptr[0] == 13 && curptr[1] == 10)
                                advance();
                            
                            line++;
                            pos = 1;
                        }
                        else
                            pos++;
                    }
                    while (*curptr);

                    setcurptr(startptr);
                    line = startline;
                    pos = startpos;
                    return PS_ERROR;
                }
                else
                    return PS_NORMAL;
        case ST_ESC:
            while (*curptr && gettype(getcurrent()) != ST_EOL)
                advance();
            if (!*curptr)
                return PS_EOF;
            // MW-2011-06-23: [[ SERVER ]] If the line ends with CR LF
            //   then eat the LF.
            if (getcurrent() == 13 && getnext() == 10)
                advance();
            advance();
            line++;
            pos = 1;
            return skip_space();
        case ST_EOF:
            return PS_EOF;
        case ST_SEMI:
        case ST_EOL:
            return PS_EOL;
        case ST_ERR:
            return PS_ERROR;
        case ST_TAG:
            // MW-2011-06-23: [[ SERVER ]] Make sure we return EOL when we
            //   encounter '?>' (?> is a command separator, essentially)
            if (in_tag && getnext() == '>')
                return PS_EOL;
            return PS_NORMAL;
        default:
            return PS_NORMAL;
	}
}

Parse_stat MCScriptPoint::skip_eol()
{
	Symbol_type type;
	Boolean lit = False;
	do
	{
		type = gettype(getcurrent());
		if (type == ST_EOF)
			return PS_EOF;
		if (type == ST_LIT)
			lit = !lit;
		// MW-2011-06-23: [[ SERVER ]] When we are asked to skip past a ?>
		//   we must eat the following newling - PHP-semantics.
		if (in_tag && type == ST_TAG && getnext() == '>')
		{
			in_tag = False;
			
			// Make sure we eat a subsequence newline
			if (getcodepointatindex(2) == 10)
			{
				// Take account of CR LF line ending
				if (getcodepointatindex(3) == 13)
					advance();
				
				pos = 1;
				advance(3);
				line += 1;
			}
			else
			{
				pos += 2;
				advance(2);
			}

			tokenptr = curptr;
			break;
		}
		advance();
	}
	while (type != ST_EOL && (type != ST_SEMI || lit));
	if (type == ST_EOL)
	{
		// MW-2011-06-23: [[ SERVER ]] If the line ends with CR LF
		//   then eat the LF.
		if (curptr[-1] == 13 && curptr[0] == 10)
			advance();
		line++;
		pos = 1;
		tokenptr = curptr;
	}
	return PS_NORMAL;
}

Parse_stat MCScriptPoint::backup()
{
	if (curptr == tokenptr)
	{
		// OXT-Beyond: back over multi-line text, to its line (readtext)
		if (m_prev_text_lines != 0)
		{
			line = m_prev_text_line;
			pos = m_prev_text_pos;
		}
		else
		pos -= curptr - backupptr;
		setcurptr(backupptr);
        
	}
	else
	{
		// OXT-Beyond: back over multi-line text, to its line (readtext)
		if (m_text_lines != 0)
		{
			line = m_text_line;
			pos = m_text_pos;
		}
		else
		pos -= curptr - tokenptr;
		setcurptr(tokenptr);
		
		// MW-2011-06-23: [[ SERVER ]] Restore the backup 'in tag' state.
		if (tagged)
			in_tag = was_in_tag;
	}
    
	cleartoken();
	return PS_NORMAL;
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: multi-line text. Three quotes that end their line open it,
// and a line whose first characters, after spaces and tabs, are three
// quotes closes it; the statement goes on after them:
//
//   put """
//      Line 1
//        Line 2
//      """ into tText
//
// The text is the lines between, joined by return (a line feed, whatever
// the script's line endings are), with no return after the last. The
// closing line's spaces and tabs are taken from the start of each line, so
// that the text can be indented with the handler: tText above is "Line 1"
// & return & "  Line 2". Each line starts with them, or holds nothing but
// spaces and tabs (an empty line); one that does neither is an error, as
// text with no closing line is. The lines are taken as they are: "--",
// "#", "\", quotes and "[[" in them are text.

void MCScriptPoint::inittext(void)
{
	m_text_value = nil;
	m_text_lines = 0;
	m_text_line = 0;
	m_text_pos = 0;
	m_prev_text_lines = 0;
	m_prev_text_line = 0;
	m_prev_text_pos = 0;
}

void MCScriptPoint::copytext(const MCScriptPoint &sp)
{
	if (sp . m_text_value != nil)
		MCValueRetain(sp . m_text_value);
	MCValueRelease(m_text_value);
	m_text_value = sp . m_text_value;
	m_text_lines = sp . m_text_lines;
	m_text_line = sp . m_text_line;
	m_text_pos = sp . m_text_pos;
	m_prev_text_lines = sp . m_prev_text_lines;
	m_prev_text_line = sp . m_prev_text_line;
	m_prev_text_pos = sp . m_prev_text_pos;
}

// Whether a line of the script ends at p_ptr: a line break, or the end
static bool MCScriptPointIsLineEnd(const unichar_t *p_ptr, const unichar_t *p_end)
{
	return p_ptr >= p_end || *p_ptr == 0 || *p_ptr == 10 || *p_ptr == 13;
}

// The start of the next line, after the line break at p_ptr (CR LF, CR or
// LF), or p_end where the script ends there
static const unichar_t *MCScriptPointNextLine(const unichar_t *p_ptr, const unichar_t *p_end)
{
	if (p_ptr >= p_end || *p_ptr == 0)
		return p_end;
	if (p_ptr[0] == 13 && p_ptr + 1 < p_end && p_ptr[1] == 10)
		return p_ptr + 2;
	return p_ptr + 1;
}

// Whether the quote just read (curptr is after it) opens multi-line text:
// two more quotes, then nothing but spaces and tabs before the line ends
bool MCScriptPoint::opensText(void)
{
	if (curptr + 1 >= endptr || curptr[0] != '"' || curptr[1] != '"')
		return false;
	const unichar_t *t_ptr = curptr + 2;
	while (t_ptr < endptr && gettype(*t_ptr) == ST_SPC)
		t_ptr++;
	return t_ptr < endptr && (*t_ptr == 10 || *t_ptr == 13);
}

// Reads multi-line text, its first quote just read (opensText): the token
// is one literal, its value m_text_value. p_startptr is where next() began
Parse_stat MCScriptPoint::readtext(const unichar_t *p_startptr)
{
	// Where the text starts: errors are reported there, and backup() puts
	// the script point back there
	uint2 t_line = line;
	uint2 t_pos = pos + (tokenptr - p_startptr);

	// The text's lines start on the line after the opening quotes
	const unichar_t *t_ptr = curptr + 2;
	while (!MCScriptPointIsLineEnd(t_ptr, endptr))
		t_ptr++;
	t_ptr = MCScriptPointNextLine(t_ptr, endptr);
	const unichar_t *t_first = t_ptr;

	// The closing line, and the number of lines before it
	const unichar_t *t_closer = nil;
	const unichar_t *t_quotes = nil;
	uindex_t t_count = 0;
	while (t_ptr < endptr && *t_ptr != 0)
	{
		const unichar_t *t_char = t_ptr;
		while (t_char < endptr && gettype(*t_char) == ST_SPC)
			t_char++;
		if (t_char + 2 < endptr && t_char[0] == '"' && t_char[1] == '"' && t_char[2] == '"')
		{
			t_closer = t_ptr;
			t_quotes = t_char;
			break;
		}
		while (!MCScriptPointIsLineEnd(t_ptr, endptr))
			t_ptr++;
		if (t_ptr >= endptr || *t_ptr == 0)
			break;
		t_ptr = MCScriptPointNextLine(t_ptr, endptr);
		t_count++;
	}
	if (t_closer == nil)
	{
		adderror(PE_PARSE_BADLIT, t_line, t_pos);
		MCNewSyntax::TextFailed();
		return PS_ERROR;
	}

	// Each line without the closing line's indentation
	uindex_t t_indent = uindex_t(t_quotes - t_closer);
	MCAutoStringRef t_text;
	if (!MCStringCreateMutable(0, &t_text))
		return PS_ERROR;
	t_ptr = t_first;
	for (uindex_t i = 0; i < t_count; i++)
	{
		const unichar_t *t_end = t_ptr;
		while (!MCScriptPointIsLineEnd(t_end, endptr))
			t_end++;
		uindex_t t_length = uindex_t(t_end - t_ptr);

		const unichar_t *t_from;
		if (t_length >= t_indent && MCMemoryCompare(t_ptr, t_closer, t_indent * sizeof(unichar_t)) == 0)
			t_from = t_ptr + t_indent;
		else
		{
			// A line of nothing but spaces and tabs is an empty line
			const unichar_t *t_char = t_ptr;
			while (t_char < t_end && gettype(*t_char) == ST_SPC)
				t_char++;
			if (t_char != t_end)
			{
				adderror(PE_PARSE_BADLIT, t_line, t_pos);
				MCNewSyntax::TextFailed();
				return PS_ERROR;
			}
			t_from = t_end;
		}

		if (i > 0 && !MCStringAppendNativeChar(*t_text, '\n'))
			return PS_ERROR;
		if (!MCStringAppendChars(*t_text, t_from, uindex_t(t_end - t_from)))
			return PS_ERROR;

		t_ptr = MCScriptPointNextLine(t_end, endptr);
	}

	MCStringRef t_value;
	if (!MCStringCopy(*t_text, t_value))
		return PS_ERROR;
	MCValueRelease(m_text_value);
	m_text_value = t_value;

	// The token: the script point is after the closing quotes, on the
	// closing line
	token . setstring((const char *)t_first);
	token . setlength(0);
	setcurptr(t_quotes + 3);
	m_text_lines = uint2(t_count + 1);
	m_text_line = t_line;
	m_text_pos = t_pos;
	line = uint2(t_line + t_count + 1);
	pos = uint2(curptr - t_closer + 1);
	m_type = ST_LIT;
	return PS_NORMAL;
}

Parse_stat MCScriptPoint::next(Symbol_type &type)
{
	Parse_stat stat;
	
	cleartoken();

	const unichar_t *startptr = curptr;
	
	// MW-2011-06-23: [[ SERVER ]] If we are in tagged mode and not in a tag, we
    //   check to see if there is a ST_DATA to produce. This involves advancing
    //   through the input buffer until we encounter a '<?rev'
	if (tagged && !in_tag)
	{
		// We were previously not in a tag, so we need to potentially skip '?>' and subsequent
		// newline. (Indeed, this will be case if we are not at the start)
		if ((line != 1 || pos != 1) && getcurrent() == '?' && getnext() == '>')
		{
			if (getcodepointatindex(2) == 10)
			{
				// Take account of CR LF line ending
				if (getcodepointatindex(3) == 13)
					advance();
				pos = 1;
				advance(3);
				line += 1;
			}
			else
			{
				pos += 2;
				advance(2);
			}
			startptr = curptr;
		}
		
		// Store the previous tag state for backup purposes.
		was_in_tag = False;
		
		// We will be inside a tag after this (or at the end!)
		in_tag = True;
		
		// Stores the length of the <? tag (if found)
		uint32_t t_tag_length = 0;

		// Loop until a NUL char, or we find '<?rev'
		bool t_in_comment;
		t_in_comment = false;
		while(*curptr != '\0')
		{
			if (!t_in_comment && (MCMemoryCompare(curptr, open_comment, sizeof(open_comment)) == 0))
			{
				pos += 4;
				advance(4);
				t_in_comment = true;
				continue;
			}
			else if (t_in_comment && (MCMemoryCompare(curptr, close_comment, sizeof(close_comment)) == 0))
			{
				pos += 3;
				advance(3);
				t_in_comment = false;
				continue;
			}
			else if (!t_in_comment && getcurrent() == '<' && getnext() == '?')
			{
				if (MCMemoryCompare(curptr + 2, rev_tag, sizeof(rev_tag)) == 0)
				{
					t_tag_length = 5;
					break;
				}
				else if (getcodepointatindex(2) == 'l' && getcodepointatindex(3) == 'c')
				{
					t_tag_length = 4;
					break;
				}
				else if (MCMemoryCompare(curptr + 2, livecode_tag, sizeof(livecode_tag)) == 0)
				{
					t_tag_length = 10;
					break;
				}
			}

			// Check for and advance past any newlines
			if (getcurrent() == 13)
			{
				if (getnext() == 10)
					advance();

				pos = 1, line += 1;
			}
			else if (getcurrent() == 10)
				pos = 1, line += 1;
			
			pos += 1;
			advance();
		}
		
		if (curptr != startptr)
		{
			// Type of symbol is ST_DATA
			type = ST_DATA;
			
			// Set the previous token-pointer
			backupptr = tokenptr;
			
			// Token starts at start (should be immediately after a ?> or beginning of file).
			tokenptr = startptr;
			
			// Set the token string appropriately.
			token.setstring((const char *)tokenptr);
			token.setlength(curptr - tokenptr);
			
			// If we aren't looking at the end of the data, then advance by 5 to skip '<?rev'.
			if (*curptr != '\0')
				advance(t_tag_length);
			
			// Return our token.
			return PS_NORMAL;
		}
		else
		{
			// There is no literal data, so just advance curptr and carry on.
			if (*curptr != '\0')
				advance(t_tag_length);
		}
	}
	else if (tagged)
		was_in_tag = True;
	
	if ((stat = skip_space()) != PS_NORMAL)
	{
		if (stat == PS_ERROR)
			adderror(PE_PARSE_BADCHAR);
		token.setstring((const char *)curptr);
		return stat;
	}
	
    if (is_identifier(getcurrent(), true))
        type = ST_ID;
    else
        type = gettype(getcurrent());
    
	if (type == ST_TAG)
	{
		if (tagged && getnext() == '>')
			return PS_EOL;
		else
			type = ST_ID;
	}
	if (type == ST_EOF)
	{
		token.setstring((const char *)curptr);
		return PS_EOF;
	}
	if (type == ST_EOL || type == ST_SEMI)
		return PS_EOL;
	if (curptr != tokenptr)
	{
		backupptr = tokenptr;
		tokenptr = curptr;
		m_prev_text_lines = m_text_lines;
		m_prev_text_line = m_text_line;
		m_prev_text_pos = m_text_pos;
	}
	m_text_lines = 0;
	if (type == ST_LIT)
		advance();
	token.setstring((const char *)curptr);

	switch (type)
	{
	case ST_ID:
		if (getcurrent() == '$' && getnext() == '#')
		{
			advance(2);
		}
		else
		{
			while (True)
			{
				if (!is_identifier(getcurrent(), false))
				{
					// Anything other than TAG or TAG> causes the token to finish.
					if (gettype(getcurrent()) != ST_TAG || (tagged && getnext() == '>'))
						break;
				}
				advance();
			}
		}
		break;
	case ST_LIT:
		// OXT-Beyond: three quotes that end their line open multi-line
		// text. Before, they were always an error: an empty literal, then
		// a quote that the line ends inside. They are read only where the
		// syntax new in OXT-Beyond may be (MCNewSyntax), so every script
		// that compiled before compiles as it did, and never in text that
		// is worked out only if it compiles (m_literal_arrays)
		if (opensText())		if (opensText() && m_literal_arrays)
		{
			if (MCNewSyntax::Read())
				return readtext(startptr);
			MCNewSyntax::MetText();
		}
		while (True)
		{
			Symbol_type newtype = gettype(getcurrent());
			if (escapes && newtype == ST_ESC && getnext())
                advance(2);
			else
			{
				if (newtype == ST_EOL || newtype == ST_EOF)
				{
					adderror(PE_PARSE_BADLIT);
					return PS_ERROR;
				}
				else
					if (newtype == ST_LIT)
						break;
				advance();
			}
		}
		break;
	case ST_OP:
		// OXT-Beyond: where a key of a literal array is read, a colon is a
		// token by itself, which ends the key (MCArrayLiteral)
		if (m_key_colon && getcurrent() == ':')
		{
			advance();
			break;
		}
		while (True)
		{
			Symbol_type newtype = gettype(getcurrent());
			if (newtype != type)
				break;
			advance();
		}
		break;
	case ST_NUM:
		while (True)
		{
			Symbol_type newtype = gettype(getcurrent());
			if (newtype != type)
			{
                if (getcurrent() > 127)
                    break;
                
				char c = MCS_tolower(*curptr);
				if (c == 'e')
				{
					if (getnext() == '+' || getnext() == '-')
						advance();
				}
				else
					if (c != 'x' && (c < 'a' || c > 'f'))
						break;
			}
			advance();
		}
		break;
	default:
		advance();
		break;
	}
	if (type == ST_LIT && gettype(getcurrent()) == ST_LIT)
	{
		token.setlength(curptr - tokenptr - 1);
		advance();
	}
	else
		token.setlength(curptr - tokenptr);
	pos += curptr - startptr;

	m_type = type;
	return PS_NORMAL;
}

Parse_stat MCScriptPoint::nexttoken()
{
	Symbol_type type;
	Parse_stat ps = next(type);
	while (ps == PS_EOL)
	{
		skip_eol();
		ps = next(type);
	}
	return ps;
}

Parse_stat MCScriptPoint::lookup(Script_point t, const LT *&dlt)
{
	if (m_type == ST_LIT)
		return PS_NO_MATCH;
	
	if (token.getlength())
	{
		const LT *table = table_pointers[t];
		uint2 high = table_sizes[t];
		uint2 low = 0;
		int4 cond;
        MCAutoStringRefAsCString t_token;
        t_token . Lock(gettoken_stringref());
        const char *token_cstring = *t_token;
        
		while (low < high)
		{
			// Both the table and the token are encoded in UTF-8
			uint2 mid = low + ((high - low) >> 1);
			cond = MCU_strncasecmp(token_cstring, table[mid].token, token.getlength());
			if (cond == 0)
				cond -= table[mid].token[token.getlength()];
			if (cond < 0)
				high = mid;
			else
				if (cond > 0)
					low = mid + 1;
				else
				{
					dlt = &table[mid];
					return PS_NORMAL;
				}
		}
	}
	return PS_NO_MATCH;
}

bool MCScriptPoint::lookupconstantintable(int& r_position)
{
    int high = constant_table_size;
    int low = 0;
    int cond;
    
    MCAutoStringRefAsCString t_token;
    t_token . Lock(gettoken_stringref());
    const char *token_cstring = *t_token;
    while (low < high)
    {
        int mid = low + ((high - low) >> 1);
        cond = MCU_strncasecmp(token_cstring, constant_table[mid].token, token.getlength());
        if (cond == 0)
        {
            cond -= constant_table[mid].token[token.getlength()];
        }
        
        if (cond < 0)
        {
            high = mid;
        }
        else
        {
            if (cond > 0)
            {
                low = mid + 1;
            }
            else
            {
                r_position = mid;
                return true;
            }
        }
    }
    return false;
}

bool MCScriptPoint::constantnameconvertstoconstantvalue()
{
    int t_position;
    if (!lookupconstantintable(t_position))
        return false;
    
    switch (constant_table[t_position].type)
    {
        case kCValueTypeString:
            return MCStringIsEqualToCString(gettoken_stringref(), constant_table[t_position].string, kMCCompareExact);
        case kCValueTypeInfinity:
        case kCValueTypeTrue:
        case kCValueTypeFalse:
            return MCStringIsEqualToCString(gettoken_stringref(), constant_table[t_position].token, kMCCompareExact);
        case kCValueTypeReal:
        case kCValueTypeInteger:
        case kCValueTypeEmpty:
        case kCValueTypeNull:
            return false;
        default:
            MCUnreachableReturn(false);
    }
}

Parse_stat MCScriptPoint::lookupconstant(MCExpression **dest)
{
	if (m_type == ST_LIT)
		return PS_NO_MATCH;
	
	if (gethandler() != NULL
	        && gethandler()->findconstant(gettoken_nameref(), dest) == PS_NORMAL)
		return PS_NORMAL;

	// OXT-Beyond: at the script's top level, a script-level constant, but
	// only in a constant's expression (m_constant_expression)
	if (gethandler() == NULL && m_constant_expression && gethlist() != NULL
	        && gethlist()->findconstant(gettoken_nameref(), dest) == PS_NORMAL)
		return PS_NORMAL;

    int t_position;
    if (!lookupconstantintable(t_position))
        return PS_NO_MATCH;
    
    MCValueRef t_constant_value = nullptr;
    switch (constant_table[t_position].type)
    {
        case kCValueTypeReal:
            /* UNCHECKED */ MCNumberCreateWithReal(constant_table[t_position].real,
                                                   reinterpret_cast<MCNumberRef&>(t_constant_value));
            break;
        case kCValueTypeInteger:
            /* UNCHECKED */ MCNumberCreateWithInteger(constant_table[t_position].integer,
                                                      reinterpret_cast<MCNumberRef&>(t_constant_value));
            break;
        case kCValueTypeString:
            /* UNCHECKED */ MCNameCreateWithNativeChars(reinterpret_cast<const char_t *>(constant_table[t_position].string),
                                                        strlen(constant_table[t_position].string),
                                                        reinterpret_cast<MCNameRef&>(t_constant_value));
            break;
        case kCValueTypeNull:
            // Create a nameref that contains an explicit nul character
            /* UNCHECKED */ MCNameCreateWithNativeChars(reinterpret_cast<const char_t *>("\0"),
                                                        1,
                                                        reinterpret_cast<MCNameRef&>(t_constant_value));
            break;
        case kCValueTypeEmpty:
            t_constant_value = MCValueRetain(kMCEmptyString);
            break;
        case kCValueTypeTrue:
            t_constant_value = MCValueRetain(kMCTrue);
            break;
        case kCValueTypeFalse:
            t_constant_value = MCValueRetain(kMCFalse);
            break;
        case kCValueTypeInfinity:
            /* UNCHECKED */ MCNumberCreateWithReal(HUGE_VAL,
                                                   reinterpret_cast<MCNumberRef&>(t_constant_value));
            break;
        default:
            MCUnreachableReturn(PS_NO_MATCH);
    }
    MCAutoValueRef t_unique_value;
    /* UNCHECKED */ MCValueInterAndRelease(t_constant_value, &t_unique_value);
    *dest = new (nothrow) MCLiteral(*t_unique_value);
    
    return PS_NORMAL;
}

Parse_stat MCScriptPoint::skip_token(Script_point table,
                                     Token_type ttype, uint2 which)
{
	Parse_stat stat;
	Symbol_type type;
	const LT *te;

	if ((stat = next(type)) != PS_NORMAL)
		return stat;
	switch (type)
	{
	case ST_OP:
	case ST_MIN:
	case ST_LP:
	case ST_RP:
	case ST_ID:
		if (lookup(table, te) != PS_NORMAL
		        || te->type != ttype || (which != 0 && te->which != which))
		{
			backup();
			return PS_NO_MATCH;
		}
		break;
	default:
		backup();
		return PS_NO_MATCH;
	}
	return PS_NORMAL;
}

MCExpression *MCScriptPoint::insertfactor(MCExpression *nfact,
        MCExpression *&cfact,
        MCExpression **top)
{
	if (cfact == NULL)
		cfact = *top = nfact;
	else
	{
		nfact->setroot(cfact);
		cfact->setright(nfact);
	}
	return nfact;
}

MCExpression *MCScriptPoint::insertbinop(MCExpression *nfact,
        MCExpression *&cfact,
        MCExpression **top)
{
	if (cfact == NULL)
	{
		delete nfact;
		adderror(PE_EXPRESSION_NOLFACT);
		return NULL;
	}
	if (nfact->getrank() > cfact->getrank())
	{
		nfact->setroot(cfact);
		nfact->setleft(cfact->getright());
		cfact->setright(nfact);
	}
	else
	{
		while (cfact->getroot() != NULL
		        && nfact->getrank() <= cfact->getroot()->getrank())
			cfact = cfact->getroot();
		if (cfact->getrank() == FR_POW && nfact->getrank() == FR_POW)
		{
			nfact->setleft(cfact->getright());
			cfact->setright(nfact);
			nfact->setroot(cfact);
		}
		else
		{
			nfact->setleft(cfact);
			nfact->setroot(cfact->getroot());
			if (cfact->getroot() == NULL)
				*top = nfact;
			else
				cfact->getroot()->setright(nfact);
		}
	}
	cfact = nfact;
	return nfact;
}

bool MCScriptPoint::istoodeep(void *p_here)
{
	if (!MCCallStackIsNearlyFull(p_here))
		return false;
	adderror(PE_OUTOFMEMORY);
	return true;
}

// OXT-Beyond: Where an expression ends that has so many tokens. A long row of operators can
//   take more of the stack than there is. (Each comes with an operand.)
static Parse_stat MCScriptEndExpression(MCExpression *&x_expression, uindex_t p_token_count)
{
	if (p_token_count > 2 * MCOperatorChain::kMostOnStack && x_expression != nil)
		MCOperatorChain::Shorten(x_expression);
	return PS_NORMAL;
}

Parse_stat MCScriptPoint::parseexp(Boolean single, Boolean items,
                                   MCExpression **top)
{
	if (istoodeep())
		return PS_ERROR;

	Symbol_type type;
	const LT *te;
	MCExpression *newfact = NULL;
	MCExpression *curfact = NULL;
	Boolean doingthe = False;
	Boolean needfact = True;
	uindex_t depth = 0;
	uindex_t t_token_count = 0;
	MCScriptPoint thesp(*this);
	Parse_stat pstat;
	Boolean litems = items;

	while (True)
	{
		t_token_count += 1;
		if (next(type) != PS_NORMAL)
		{
			if (needfact)
			{
				adderror(PE_EXPRESSION_NOFACT);
				return PS_ERROR;
			}
			else if (depth == 0)
					return MCScriptEndExpression(*top, t_token_count);
				else
				{
					adderror(PE_EXPRESSION_NORPAR);
					return PS_ERROR;
				}
		}
		// OXT-Beyond: a colon ends the key of an element of a literal
		// array, as a comma ends its value (MCArrayLiteral)
		if (!needfact && depth == 0 && m_key_colon && type == ST_OP &&
			token_is_cstring(":"))
		{
			backup();
			return MCScriptEndExpression(*top, t_token_count);
		}
		// OXT-Beyond: HyperXTalk's "matches wildcard" and "matches regex"
		// operators (MCMatches). "matches" is no keyword, so variables,
		// handlers and custom properties keep the name: it is the operator
		// only after an operand and before "wildcard" or "regex", where the
		// expression ended before. That was an error, or the rest of the
		// line was a statement of its own, a call of a handler named
		// matches: so it is read only where what holds it did not compile
		// without it (MCNewSyntax)
		if (!needfact && type == ST_ID && MCMatches::isahead(*this) &&
			MCNewSyntax::Read())
		{
			newfact = new (nothrow) MCMatches;
			if (newfact->parse(*this, doingthe) != PS_NORMAL)
			{
				delete newfact;
				return PS_ERROR;
			}
			if (insertbinop(newfact, curfact, top) == NULL)
				return PS_ERROR;
			needfact = True;
			continue;
		}
		// OXT-Beyond: LiveCode 11's "<value> as a <kind>" (MCAsType). "as"
		// is no keyword either, and it already follows an expression in
		// statements ("do x as appleScript", "save stack x as y", "go stack
		// x as palette"): it is the operator only where "a" or "an" and one
		// of its kinds come next (MCAsType::isahead), and only where what
		// holds it did not compile without it (MCNewSyntax). Its one
		// operand is the value before it, which it takes as the validation
		// operators do ("x is a number"): it sits on the right, and the
		// expression may end or go on after it
		if (!needfact && type == ST_ID && MCAsType::isahead(*this) &&
			MCNewSyntax::Read())
		{
			newfact = new (nothrow) MCAsType;
			if (newfact == nil)
			{
				adderror(PE_OUTOFMEMORY);
				return PS_ERROR;
			}
			if (newfact->parse(*this, doingthe) == PS_ERROR)
			{
				delete newfact;
				return PS_ERROR;
			}
			if (insertbinop(newfact, curfact, top) == NULL)
				return PS_ERROR;
			newfact->setright(newfact->getleft());
			newfact->setleft(NULL);
			needfact = False;
			continue;
		}
		if (!needfact && type != ST_OP && type != ST_MIN && type != ST_RP
		        && !(type == ST_SEP && litems)
		        && !(type == ST_ID && lookup(SP_FACTOR, te) == PS_NORMAL
		             && (te->type == TT_UNOP || te->type == TT_BINOP)))
		{
			if (depth == 0)
			{
				backup();
				return MCScriptEndExpression(*top, t_token_count);
			}
			else
			{
				adderror(PE_EXPRESSION_WANTRPAR);
				return PS_ERROR;
			}
		}
		switch (type)
		{
		case ST_NUM:
        {
            // It is absolutely *vital* that we use the same method here for
            // parsing numbers as MCExecContext::ConvertToNumber. If we don't,
            // very strange inconsistencies occur depending on whether the
            // number is used in an arithmetic context or not (for an example,
            // see bug #17338 in Bugzilla).
            real8 nvalue;
            if (!MCTypeConvertStringToReal(gettoken_stringref(), nvalue, false))
			{
				adderror(PE_EXPRESSION_NOTLITERAL);
				return PS_ERROR;
            }

            MCStringSetNumericValue(MCNameGetString(gettoken_nameref()), nvalue);

			newfact = insertfactor(new MCLiteral(gettoken_nameref()), curfact, top);
			newfact->parse(*this, doingthe);
			needfact = False;
        }
			break;
		case ST_LIT:
			newfact = insertfactor(new MCLiteral(gettoken_nameref()), curfact, top);
			newfact->parse(*this, doingthe);
			needfact = False;
			break;
		case ST_SEP:
			if (litems)
			{
				if (needfact)
				{
					adderror(PE_EXPRESSION_DOUBLEBINOP);
					return PS_ERROR;
				}
				if ((newfact = insertbinop(new MCItem, curfact, top)) == NULL)
					return PS_ERROR;
				newfact->parse(*this, doingthe);
				needfact = True;
			}
			else
			{
				if (needfact)
					newfact = insertfactor(new MCLiteral(kMCEmptyName), curfact, top);
				backup();
				return MCScriptEndExpression(*top, t_token_count);
			}
			break;
		// OXT-Beyond: a literal array, "[...]" or "{...}" (MCArrayLiteral).
		// Neither began an expression before, so it is read only where what
		// holds it did not compile without it (MCNewSyntax), and never in
		// text that is worked out only if it compiles (m_literal_arrays)
		case ST_LB:
		case ST_LC:
			if (needfact && !doingthe && m_literal_arrays && MCNewSyntax::Read())
			{
				newfact = new (nothrow) MCArrayLiteral(type == ST_LC);
				if (newfact == nil)
				{
					adderror(PE_OUTOFMEMORY);
					return PS_ERROR;
				}
				if (newfact->parse(*this, doingthe) != PS_NORMAL)
				{
					delete newfact;
					return PS_ERROR;
				}
				insertfactor(newfact, curfact, top);
				needfact = False;
				break;
			}
			/* FALLTHROUGH */
		default:
			if (lookup(SP_FACTOR, te) == PS_NORMAL)
			{
				extern bool lookup_property_override(const LT&p_lt, Properties &r_property);
				Properties t_property;
				
				Token_type t_type;
				t_type = te->type;
				if (doingthe && lookup_property_override(*te, t_property))
				{
					t_type = TT_PROPERTY;
				}
				switch (t_type)
				{
				case TT_THE:
					doingthe = True;
					break;
				case TT_RPAREN:
					if (depth == 0)
					{
						if (needfact)
						{
							adderror(PE_EXPRESSION_NOFACT);
							return PS_ERROR;
						}
						backup();
						return MCScriptEndExpression(*top, t_token_count);
					}
					if (curfact->getright() == NULL)
					{
						adderror(PE_EXPRESSION_NOFACT);
						return PS_ERROR;
					}
					while (curfact->getroot() != NULL
					        && curfact->getrank() != FR_GROUPING)
						curfact = curfact->getroot();
					curfact->setrank(FR_VALUE);
					if (--depth == 0)
						litems = items;
					if (curfact->getroot() != NULL)
						curfact = curfact->getroot();
					break;
				case TT_LPAREN:
					depth++;
					litems = True;
				case TT_UNOP:
					newfact = MCN_new_operator(te->which);
					if ((pstat = newfact->parse(*this, doingthe)) == PS_ERROR)
					{
						delete newfact;
						return PS_ERROR;
					}
					needfact = pstat != PS_BREAK;
					if (curfact == NULL)
						*top = newfact;
					else
						if (curfact->getright() == NULL)
						{
							curfact->setright(newfact);
							newfact->setroot(curfact);
						}
						else
						{
							delete newfact;
							adderror(PE_EXPRESSION_NOBINOP);
							return PS_ERROR;
						}
					curfact = newfact;
					break;
				case TT_BIN_OR_UNOP:
					if (curfact == NULL
					    || (curfact->getrank() == FR_GROUPING
					        && curfact->getright() == NULL)
					    || (curfact->getright() == NULL && curfact->getleft() != NULL))
					{
						newfact = MCN_new_operator(te->which);
						newfact->parse(*this, doingthe);
						newfact->setrank(FR_UNARY);
						if (curfact == NULL)
							*top = newfact;
						else
							if (curfact->getright() == NULL)
							{
								curfact->setright(newfact);
								newfact->setroot(curfact);
							}
						curfact = newfact;
						needfact = True;
						break;
					}
				case TT_BINOP:
					if (needfact)
					{
						adderror(PE_EXPRESSION_DOUBLEBINOP);
						return PS_ERROR;
					}
					newfact = MCN_new_operator(te->which);
					if ((pstat = newfact->parse(*this, doingthe)) == PS_ERROR)
					{
						delete newfact;
						return PS_ERROR;
					}
					needfact = pstat != PS_BREAK;
					if (insertbinop(newfact, curfact, top) == NULL)
						return PS_ERROR;
					if (!needfact)
					{ // switch sides for validation operators
						newfact->setright(newfact->getleft());
						newfact->setleft(NULL);
					}
					break;
				case TT_CHUNK:
					newfact = new (nothrow) MCChunk(False);
					backup();
					if (newfact->parse(*this, doingthe) != PS_NORMAL)
					{
						delete newfact;
						adderror(PE_EXPRESSION_BADCHUNK);
						return PS_ERROR;
					}
					insertfactor(newfact, curfact, top);
					doingthe = needfact = False;
					break;
				case TT_FUNCTION:
					newfact = MCN_new_function(te->which);
                    // SN-2014-11-25: [[ Bug 14088 ]] MCN_new_function returns NULL in case the function doesn't exist
                    if (newfact == NULL)
                    {
                        adderror(PE_EXPRESSION_BADFUNCTION);
                        return PS_ERROR;
                    }
					thesp = *this;
					thesp.backup();
					if (newfact->parse(*this, doingthe) != PS_NORMAL)
					{
						delete newfact;
						if (doingthe || !MCperror->isempty())
						{
							adderror(PE_EXPRESSION_BADFUNCTION);
							return PS_ERROR;
						}
						*this = thesp;
						MCVarref *newvar;
						// MW-2011-06-22: [[ SERVER ]] Update to use SP findvar method to take into account
						//   execution outwith a handler.
						if (gethandler() != NULL && findvar(gettoken_nameref(), &newvar) == PS_NORMAL)
						{
							newvar->parsearray(*this);
							newfact = newvar;
						}
						else
							if (MCEngineScriptSettings() . explicit_variables)
							{
								adderror(PE_EXPRESSION_NOTLITERAL);
								return PS_ERROR;
							}
							else
								newfact = new (nothrow) MCLiteral(gettoken_nameref());
						newfact->parse(*this, doingthe);
					}
					insertfactor(newfact, curfact, top);
					doingthe = needfact = False;
					break;
				case TT_PROPERTY:
					thesp = *this;
					backup();
					newfact = new (nothrow) MCProperty;
					MCerrorlock++;
					if (newfact->parse(*this, doingthe) != PS_NORMAL)
					{
						delete newfact;
						*this = thesp;
						if (doingthe || MCEngineScriptSettings() . explicit_variables)
						{
							MCerrorlock--;
							adderror(PE_PROPERTY_NOTOF);
							return PS_ERROR;
						}
						newfact = new (nothrow) MCLiteral(gettoken_nameref());
					}
					MCerrorlock--;
					insertfactor(newfact, curfact, top);
					doingthe = needfact = False;
					break;
				default:
					backup();
					adderror(PE_EXPRESSION_NOTFACT);
					return PS_ERROR;
				}
			}
			else
			{
				if (doingthe)
				{
					backup();
					thesp = *this;
					newfact = new (nothrow) MCProperty;
					MCerrorlock++;
					if (newfact->parse(*this, doingthe) != PS_NORMAL)
					{
						delete newfact;
						*this = thesp;
						MCerrorlock--;

						// OXT-Beyond: HyperXTalk's "the microseconds" (and
						// its other names: MCMicrosecs::isname). As they are
						// no keywords, the property parse above claims them
						// first ("the microseconds of me" is the custom
						// property it was), and what it leaves failed here,
						// where a statement could still end and another
						// begin ("beep the microseconds" was "beep", then a
						// call of a handler named the): so it is read only
						// where what holds it did not compile without it
						// (MCNewSyntax)
						MCScriptPoint t_name(*this);
						Symbol_type t_name_type;
						if (t_name.next(t_name_type) == PS_NORMAL && t_name_type == ST_ID &&
							MCMicrosecs::isname(t_name) && MCNewSyntax::Read())
						{
							next(type);
							newfact = new (nothrow) MCMicrosecs;
							newfact->parse(*this, doingthe);
						}
						else
						{
							if (MCStringIsEmpty(gettoken_stringref()))
							{
								adderror(PE_EXPRESSION_NOTFACT);
								return PS_ERROR;
							}

							newfact = new (nothrow) MCFuncref(gettoken_nameref());
							newfact->parse(*this, doingthe);
						}
					}
					else
						MCerrorlock--;
				}
				else
				{
					if (type != ST_ID) 
					{
						adderror(PE_EXPRESSION_NOTFACT);
						return PS_ERROR;
					}

					if (lookupconstant(&newfact) != PS_NORMAL)
					{
						MCVarref *newvar;
						newfact = NULL;

						MCNewAutoNameRef t_name = gettoken_nameref();

						if (next(type) == PS_NORMAL)
							backup();
						else
							type = ST_ERR;
						// MW-2011-06-22: [[ SERVER ]] Update to use SP findvar method to take into account
						//   execution outwith a handler.
						if (type != ST_LP && findvar(*t_name, &newvar) == PS_NORMAL)
						{
							newvar->parsearray(*this);
							newfact = newvar;
						}
						else if (type == ST_LB && !MCEngineScriptSettings() . explicit_variables)
							{
								// MW-2011-06-22: [[ SERVER ]] Update to use SP findvar method to take into account
								//   execution outwith a handler.
							if (findnewvar(*t_name, kMCEmptyName, &newvar) != PS_NORMAL)
								{
									adderror(PE_EXPRESSION_NOTFACT);
									return PS_ERROR;
								}
								newvar->parsearray(*this);
								newfact = newvar;
							}
						else if (type == ST_LP)
								newfact = new (nothrow) MCFuncref(*t_name);
						if (newfact == NULL)
						{
							if (MCEngineScriptSettings() . explicit_variables)
							{
								adderror(PE_EXPRESSION_NOTLITERAL);
								return PS_ERROR;
							}
							else
							{
								// MW-2011-06-22: [[ SERVER ]] Update to use SP findvar method to take into account
								//   execution outwith a handler.
								if (finduqlvar(*t_name, &newvar) != PS_NORMAL)
								{
									adderror(PE_EXPRESSION_NOTFACT);
									return PS_ERROR;
								}
								newvar->parsearray(*this);
								newfact = newvar;
							}
						}
					}
					// MW-2007-08-30: [[ Bug 2633 ]] Things such as sum2(1, 2+) don't flag a parse error this is
					//   because this parse method could fail - we now produce an error in this case.
					if (newfact->parse(*this, doingthe) != PS_NORMAL)
					{
						delete newfact;
						adderror(PE_EXPRESSION_NOTFACT);
						return PS_ERROR;
					}
				}
				insertfactor(newfact, curfact, top);
				doingthe = needfact = False;
			}
			break;
		}
		if (single && !needfact && depth == 0)
			break;
	}
	return MCScriptEndExpression(*top, t_token_count);
}

Parse_stat MCScriptPoint::findvar(MCNameRef p_name, MCVarref** r_var)
{
	if (curhandler != NULL)
		return curhandler -> findvar(p_name, r_var);
	
	// MW-2011-08-23: [[ UQL ]] We are only searching in hlist scope, so we
    //   do want to search UQLs.
	if (curhlist != NULL)
		return curhlist -> findvar(p_name, false, r_var);

	return PS_ERROR;
}

Parse_stat MCScriptPoint::findnewvar(MCNameRef p_name, MCNameRef p_init, MCVarref** r_var)
{
	if (findvar(p_name, r_var) == PS_NORMAL)
		return PS_NORMAL;

	if (curhandler != NULL)
		return curhandler -> newvar(p_name, p_init, r_var);

	if (curhlist != NULL)
		return curhlist -> newvar(p_name, p_init, r_var, True);

	return PS_ERROR;
}
	
Parse_stat MCScriptPoint::finduqlvar(MCNameRef p_name, MCVarref** r_var)
{
	if (findvar(p_name, r_var) == PS_NORMAL)
		return PS_NORMAL;

	if (curhandler != NULL)
		return curhandler -> newvar(p_name, nil, r_var);

	if (curhlist != NULL)
		return curhlist -> newvar(p_name, nil, r_var, True);

	return PS_ERROR;
}

////////////////////////////////////////////////////////////////////////////////

bool MCNewSyntax::s_read = false;
bool MCNewSyntax::s_passed = false;
bool MCNewSyntax::s_text = false;

bool MCNewSyntax::Read(void)
{
	if (!s_read)
		s_passed = true;
	return s_read;
}

void MCNewSyntax::MetText(void)
{
	if (!s_read)
		s_text = true;
}

void MCNewSyntax::TextFailed(void)
{
	if (s_read)
		s_text = true;
}

// The parse keeps MCerrorlock balanced, but a reading that stopped inside
// one of its trials could leave it locked: each reading starts with the
// count the first did, and a failure leaves the count the first left
static void MCNewSyntaxSetErrorLock(int p_count)
{
	MCerrorlock . Reset();
	while (p_count-- > 0)
		MCerrorlock . Lock();
}

// A copy of an error (MCperror or MCeerror), to put back later; nil if it
// holds nothing, as it most often does where a reading starts, so that a
// reading that does not fail costs no copy
static MCError *MCNewSyntaxKeepError(MCError &p_error)
{
	if (p_error . isclear())
		return nil;

	MCError *t_kept = new (nothrow) MCError;
	t_kept -> copyfrom(p_error);
	return t_kept;
}

static void MCNewSyntaxPutBackError(MCError &p_error, MCError *p_kept)
{
	if (p_kept != nil)
		p_error . copyfrom(*p_kept);
	else
	{
		// (Not clear(), which on MCeerror forgets MCerrorptr too)
		MCError t_clear;
		p_error . copyfrom(t_clear);
	}
}

MCNewSyntaxRetry::MCNewSyntaxRetry(MCScriptPoint &sp)
	: m_sp(sp),
	  m_start(sp),
	  m_first_text(false),
	  m_have_second(false),
	  m_second_errors(nil),
	  m_second(sp)
{
	m_start . restore(sp);

	m_errors[0] = MCNewSyntaxKeepError(*MCperror);
	m_errors[1] = MCNewSyntaxKeepError(*MCeerror);
	m_errorlock = MCerrorlock;

	m_globals = MCGlobalVariablesGetNewest();
	m_handler = sp . gethandler();
	if (m_handler != nil)
		m_handler -> getdeclarations(m_handler_declarations);
	m_hlist = sp . gethlist();
	if (m_hlist != nil)
		m_hlist -> getdeclarations(m_hlist_declarations);

	m_outer_read = MCNewSyntax::s_read;
	m_outer_passed = MCNewSyntax::s_passed;
	m_outer_text = MCNewSyntax::s_text;
	MCNewSyntax::s_read = false;
	MCNewSyntax::s_passed = false;
	MCNewSyntax::s_text = false;
}

bool MCNewSyntaxRetry::Failed(Parse_stat p_stat) const
{
	return p_stat != PS_NORMAL || MCNewSyntax::s_text;
}

MCNewSyntaxRetry::~MCNewSyntaxRetry(void)
{
	delete m_errors[0];
	delete m_errors[1];
	delete m_second_errors;

	// What this reading met, a reading around it met too
	MCNewSyntax::s_passed = m_outer_passed || MCNewSyntax::s_passed;
	MCNewSyntax::s_text = m_outer_text || MCNewSyntax::s_text;
	MCNewSyntax::s_read = m_outer_read;
}

void MCNewSyntaxRetry::Rollback(void)
{
	if (m_handler != nil)
		m_handler -> undeclare(m_handler_declarations);
	if (m_hlist != nil)
		m_hlist -> undeclare(m_hlist_declarations);

	m_sp . restore(m_start);
	MCNewSyntaxPutBackError(*MCperror, m_errors[0]);
	MCNewSyntaxPutBackError(*MCeerror, m_errors[1]);
	MCNewSyntaxSetErrorLock(m_errorlock);
}

bool MCNewSyntaxRetry::Again(void)
{
	// Only the first reading is tried again, and only where it met the
	// syntax: otherwise the second would fail as the first did
	if (MCNewSyntax::s_read || !MCNewSyntax::s_passed)
		return false;

	// The globals the first reading made stay, as what it made can still
	// point at them, and one declared again is no duplicate
	Rollback();

	MCNewSyntax::s_read = true;
	m_first_text = MCNewSyntax::s_text;
	MCNewSyntax::s_text = false;

	return true;
}

void MCNewSyntaxRetry::Undo(void)
{
	if (m_first_text)
	{
		delete m_second_errors;
		m_second_errors = MCNewSyntaxKeepError(*MCperror);
		m_second . restore(m_sp);
		m_have_second = true;
	}

	Rollback();

	// What the readings made is gone, and so can the globals they made be:
	// the third reading makes the first's again, in the same order
	// (MCVariable::ensureglobal puts each new global first)
	MCGlobalVariablesDeleteNewerThan(m_globals);

	MCNewSyntax::s_read = false;
	MCNewSyntax::s_text = false;
}

void MCNewSyntaxRetry::Finish(Parse_stat p_stat)
{
	// (A second reading that failed with no error, one that gave a handler
	// a name another has for example, is no better)
	if (p_stat == PS_NORMAL || !m_have_second || m_second_errors == nil)
		return;

	// (The handler the second reading made is gone: the script point keeps
	// the one it has now)
	MCHandler *t_handler = m_sp . gethandler();
	MCNewSyntaxPutBackError(*MCperror, m_second_errors);
	m_sp . restore(m_second);
	m_sp . sethandler(t_handler);
}
