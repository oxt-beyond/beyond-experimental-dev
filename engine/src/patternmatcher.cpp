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

#include "oxterror.h"
#include "variable.h"
#include "osspec.h"

#include "exec-context.h"

#include "foundation-chunk.h"
#include "patternmatcher.h"
#include "nomemory.h"

OXTPatternMatcher::OXTPatternMatcher(OXTStringRef p_pattern, OXTStringRef p_string, OXTStringOptions p_options)
{
    m_pattern = p_pattern;
    if (m_pattern != nil)
        OXTValueRetain(m_pattern);
    m_string_source = OXTValueRetain(p_string);
    m_options = p_options;
    m_array_source = nil;
}
OXTPatternMatcher::OXTPatternMatcher(OXTStringRef p_pattern, OXTArrayRef p_array, OXTStringOptions p_options)
{
    m_pattern = p_pattern;
    if (m_pattern != nil)
        OXTValueRetain(m_pattern);
    m_array_source = OXTValueRetain(p_array);
    m_options = p_options;
    m_string_source = nil;
}

OXTPatternMatcher::~OXTPatternMatcher()
{
    OXTValueRelease(m_pattern);
    OXTValueRelease(m_string_source);
    OXTValueRelease(m_array_source);
}


OXTRegexMatcher::OXTRegexMatcher(OXTStringRef p_pattern, OXTStringRef p_string, OXTStringOptions p_options) : OXTPatternMatcher(p_pattern, p_string, p_options)
{
    // if appropriate, normalize the pattern string.
    if (p_options & kOXTStringOptionNormalizeBit)
    {
        OXTAutoStringRef normalized_pattern;
        if (OXTStringNormalizedCopyNFC(m_pattern, &normalized_pattern))
            OXTValueAssign(m_pattern, *normalized_pattern);
        else
            OXTNoMemoryTellScript();
    }
    
    m_compiled = NULL;
}
OXTRegexMatcher::OXTRegexMatcher(OXTStringRef p_pattern, OXTArrayRef p_array, OXTStringOptions p_options) : OXTPatternMatcher(p_pattern, p_array, p_options)
{
    // if appropriate, normalize the pattern string.
    if (m_options & kOXTStringOptionNormalizeBit)
    {
        OXTAutoStringRef t_normalized_pattern;
        if (OXTStringNormalizedCopyNFC(m_pattern, &t_normalized_pattern))
            OXTValueAssign(m_pattern, *t_normalized_pattern);
        else
            OXTNoMemoryTellScript();
    }
    
    m_compiled = NULL;
}

OXTRegexMatcher::~OXTRegexMatcher()
{
    if (m_compiled != NULL)
        delete m_compiled;
}

// JS-2013-07-01: [[ EnhancedFilter ]] Implementation of pattern matching classes.
bool OXTRegexMatcher::compile(OXTStringRef& r_error)
{
    // MW-2013-07-01: [[ EnhancedFilter ]] Removed 'usecache' parameter as there's
    //   no reason not to use the cache.
    // AL-2014-07-11: [[ Bug 12797 ]] Compare options correctly
    m_compiled = OXTR_compile(m_pattern, (m_options == kOXTStringOptionCompareExact || m_options == kOXTStringOptionCompareNonliteral));
    if (m_compiled == nil)
    {
        OXTR_copyerror(r_error);
        return false;
    }
    return true;
}

bool OXTRegexMatcher::match(OXTExecContext& ctxt, OXTRange p_range)
{
    // if appropriate, normalize the source string.
    // AL-2014-07-11: [[ Bug 12797 ]] Compare options correctly and normalize the source, not the pattern
    if (m_options == kOXTStringOptionCompareNonliteral || m_options == kOXTStringOptionCompareCaseless)
    {
        OXTAutoStringRef t_string, normalized_source;
        if (!OXTStringCopySubstring(m_string_source, p_range, &t_string) ||
            !OXTStringNormalizedCopyNFC(*t_string, &normalized_source))
        {
            OXTNoMemoryTellScript();
            return false;
        }
        return OXTR_exec(m_compiled, *normalized_source, OXTRangeMake(0, OXTStringGetLength(*normalized_source)));
    }
    
    return OXTR_exec(m_compiled, m_string_source, p_range);
    
}

bool OXTRegexMatcher::match(OXTExecContext& ctxt, OXTNameRef p_key, bool p_match_key)
{
    OXTAutoStringRef t_string;
    OXTAutoStringRef t_normalized_source;
    if (p_match_key)
        t_string = OXTNameGetString(p_key);
    else
    {
        OXTValueRef t_element;
        if (!OXTArrayFetchValue(m_array_source, m_options == kOXTStringOptionCompareCaseless, p_key, t_element))
            return false;
        
        if (!ctxt . ConvertToString(t_element, &t_string))
            return false;
    }
        
    if (!OXTStringNormalizedCopyNFC(*t_string, &t_normalized_source))
    {
        OXTNoMemoryTellScript();
        return false;
    }
    return OXTR_exec(m_compiled, *t_normalized_source, OXTRangeMake(0, OXTStringGetLength(*t_normalized_source)));
}

OXTWildcardMatcher::OXTWildcardMatcher(OXTStringRef p_pattern, OXTStringRef p_string, OXTStringOptions p_options) : OXTPatternMatcher(p_pattern, p_string, p_options)
{
    // OXT-Beyond: the function for native strings minds the case of what is in
    // brackets also when the caseSensitive is false, and the other one doesn't.
    // So how the strings are held decides that, and it stays so.
    m_native = (OXTStringIsNative(p_pattern) && OXTStringIsNative(p_string));
}

OXTWildcardMatcher::OXTWildcardMatcher(OXTStringRef p_pattern, OXTArrayRef p_array, OXTStringOptions p_options) : OXTPatternMatcher(p_pattern, p_array, p_options)
{
    m_native = false;
}

OXTWildcardMatcher::~OXTWildcardMatcher()
{
}

bool OXTWildcardMatcher::compile(OXTStringRef& r_error)
{
    // wildcard patterns are not compiled
    return true;
}

#define OPEN_BRACKET '['
#define CLOSE_BRACKET ']'

// OXT-Beyond: when the string has ended before the pattern did, no "*" that comes
// earlier in the pattern has to try again: the more it takes, the less is left. Each
// "*" tried at every character until now, for each try of the one before it, so that
// a pattern with six of them took a second for a line of 60 characters.
enum OXTWildcardMatchResult
{
    kOXTWildcardMatchNo,
    kOXTWildcardMatchYes,
    kOXTWildcardMatchStringTooShort,
};

// OXT-Beyond: the characters are unsigned ones. A "*" looked for the next
// character of the pattern in signed ones, and so never found an accented letter
// (or any other from 128 on) with the caseSensitive, where a char is signed.
static OXTWildcardMatchResult OXTStringsWildcardMatchNative(const char_t *s, uindex_t s_length, const char_t *p, uindex_t p_length, bool casesensitive)
{
    uindex_t s_index = 0;
    uindex_t p_index = 0;
    uint1 scc, c;
    
    while (s_index < s_length)
    {
        scc = *s++;
        s_index++;
        c = *p++;
        p_index++;
        switch (c)
        {
            case OPEN_BRACKET:
            {
                bool ok = false;
                int lc = -1;
                int notflag = 0;
                
                if (*p == '!' )
                {
                    notflag = 1;
                    p++;
                    p_index++;
                }
                while (p_index < p_length)
                {
                    c = *p++;
                    p_index++;
                    if (c == CLOSE_BRACKET && lc >= 0)
                        return ok ? OXTStringsWildcardMatchNative(s, s_length - s_index, p, p_length - p_index, casesensitive) : kOXTWildcardMatchNo;
                    else
                        if (c == '-' && lc >= 0 && *p != CLOSE_BRACKET)
                        {
                            c = *p++;
                            p_index++;
                            if (notflag)
                            {
                                if (lc > scc || scc > c)
                                    ok = true;
                                else
                                    return kOXTWildcardMatchNo;
                            }
                            else
                            {
                                if (lc < scc && scc <= c)
                                    ok = true;
                            }
                        }
                        else
                        {
                            if (notflag)
                            {
                                if (scc != c)
                                    ok = true;
                                else
                                    return kOXTWildcardMatchNo;
                            }
                            else
                                if (scc == c)
                                    ok = true;
                            lc = c;
                        }
                }
            }
                return kOXTWildcardMatchNo;
            case '?':
                break;
            case '*':
                while (*p == '*')
                {
                    p++;
                    p_index++;
                }
                if (*p == 0)
                    return kOXTWildcardMatchYes;
                --s;
                --s_index;
                c = *p;
                // AL-2014-05-23: [[ Bug 12489 ]] Ensure source string does not overrun length
                while (s_index < s_length && *s)
                    if ((casesensitive ? c != *s : OXTS_tolower(c) != OXTS_tolower(*s))
                        && *p != '?' && *p != OPEN_BRACKET)
                    {
                        s++;
                        s_index++;
                    }
                    else
                    {
                        OXTWildcardMatchResult t_rest = OXTStringsWildcardMatchNative(s++, s_length - s_index++, p, p_length - p_index, casesensitive);
                        if (t_rest != kOXTWildcardMatchNo)
                            return t_rest;
                    }
                // (it takes no null character, so behind one there can be more)
                return s_index < s_length ? kOXTWildcardMatchNo : kOXTWildcardMatchStringTooShort;
            case 0:
                return scc == 0 ? kOXTWildcardMatchYes : kOXTWildcardMatchNo;
            default:
                if (casesensitive)
                {
                    if (c != scc)
                        return kOXTWildcardMatchNo;
                }
                else
                    if (OXTS_tolower(c) != OXTS_tolower(scc))
                        return kOXTWildcardMatchNo;
                break;
        }
    }
    while (p_index < p_length && *p == '*')
    {
        p++;
        p_index++;
    }
    return p_index == p_length ? kOXTWildcardMatchYes : kOXTWildcardMatchStringTooShort;
}

bool OXTWildcardMatcher::match(OXTExecContext& ctxt, OXTRange p_source_range)
{
    if (m_native)
    {
        const char_t *t_source = OXTStringGetNativeCharPtr(m_string_source);
        const char_t *t_pattern = OXTStringGetNativeCharPtr(m_pattern);
        
        // AL-2014-05-23: [[ Bug 12489 ]] Pass through case sensitivity properly
        if (t_source != nil && t_pattern != nil)
            return kOXTWildcardMatchYes == OXTStringsWildcardMatchNative(t_source + p_source_range . offset, p_source_range . length, t_pattern, OXTStringGetLength(m_pattern), (m_options == kOXTStringOptionCompareExact || m_options == kOXTStringOptionCompareNonliteral));
    }
    
    return OXTStringWildcardMatch(m_string_source, p_source_range, m_pattern, m_options);
}

bool OXTWildcardMatcher::match(OXTExecContext& ctxt, OXTNameRef p_key, bool p_match_key)
{
    OXTAutoStringRef t_string;
    if (p_match_key)
        t_string = OXTNameGetString(p_key);
    else
    {
        OXTValueRef t_element;
        if (!OXTArrayFetchValue(m_array_source, m_options == kOXTStringOptionCompareCaseless, p_key, t_element))
            return false;
        if (!ctxt . ConvertToString(t_element, &t_string))
            return false;
    }
    
    return OXTStringWildcardMatch(*t_string, OXTRangeMake(0, OXTStringGetLength(*t_string)), m_pattern, m_options);
}


OXTExpressionMatcher::OXTExpressionMatcher(OXTExpression* p_expression, OXTStringRef p_string, OXTStringOptions p_options)
    : OXTPatternMatcher(nil, p_string, p_options)
{
    m_expression = p_expression;
}

OXTExpressionMatcher::OXTExpressionMatcher(OXTExpression* p_expression, OXTArrayRef p_array, OXTStringOptions p_options)
    : OXTPatternMatcher(nil, p_array, p_options)
{
    m_expression = p_expression;
}

OXTExpressionMatcher::~OXTExpressionMatcher()
{
}

bool OXTExpressionMatcher::compile(OXTStringRef& r_error)
{
    // expression patterns are not compiled
    return true;
}

bool OXTExpressionMatcher::match(OXTExecContext& ctxt, OXTRange p_source_range)
{
    OXTAutoStringRef t_string;
    if (!OXTStringCopySubstring(m_string_source, p_source_range, &t_string))
        return false;
    
    OXTGlobalVariablesGetEach()->set(ctxt, *t_string);
    
    OXTErrorsLocked t_locked;
    bool t_match, t_success;
    t_success = ctxt . EvalExprAsBool(m_expression, EE_UNDEFINED, t_match);
    
    if (!t_success)
        return t_success;
    
    return t_match;
}

bool OXTExpressionMatcher::match(OXTExecContext& ctxt, OXTNameRef p_key, bool p_match_key)
{
    if (p_match_key)
    {
        OXTGlobalVariablesGetEach()->set(ctxt, p_key);
    }
    else
    {
        OXTValueRef t_element;
        if (!OXTArrayFetchValue(m_array_source, m_options == kOXTStringOptionCompareCaseless, p_key, t_element))
            return false;
        OXTGlobalVariablesGetEach()->set(ctxt, t_element);
    }
    
    OXTErrorsLocked t_locked;
    bool t_match, t_success;
    t_success = ctxt . EvalExprAsBool(m_expression, EE_UNDEFINED, t_match);
    
    if (!t_success)
        return t_success;
    
    return t_match;
}

