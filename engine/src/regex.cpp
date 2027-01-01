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
#include "parsedef.h"
#include "regex.h"
#include "nomemory.h"

// The engine's text is in 16-bit units
#define PCRE2_CODE_UNIT_WIDTH 16
#include "pcre2.h"

// Matching without case, in regex_t::re_flags
#define REG_ICASE 0x01

// What can go wrong, besides REG_OKAY
enum
{
	REG_BADPAT = 1,  // the pattern is not a correct one
	REG_NOMATCH,     // it does not match
	REG_ESPACE,      // there is no memory
	REG_ASSERT,      // the match was given up, or could not be made
};

// OXT-Beyond: what every pattern is compiled with. PCRE2_EXTRA_PCRE1 is an
//   option of our own copy of PCRE2, with which a pattern means, matches and
//   captures what it did in PCRE 8.45, which was here before
//   (thirdparty/libpcre2/ORIGIN); without it scripts would get other results.
//   PCRE 1 also took \K in a lookahead and a lookbehind.
static const uint32_t kOXTRegexExtraOptions =
	PCRE2_EXTRA_PCRE1 | PCRE2_EXTRA_ALLOW_LOOKAROUND_BSK;

// A match leaves the memory it took to the next one, if it is no more than this
static const size_t kOXTRegexMemoryToKeep = 1024 * 1024;

static pcre2_compile_context *s_compile_context = nil;
static pcre2_match_data *s_match_data = nil;

static void regfree(regex_t *preg)
{
	pcre2_code_free((pcre2_code *)preg->re_code);
}

// Compiles the pattern. Returns REG_OKAY, or what went wrong: then there is
// nothing to free.
static int regcomp(regex_t *preg, OXTStringRef pattern, int cflags)
{
	if (s_compile_context == nil)
	{
		s_compile_context = pcre2_compile_context_create(nil);
		if (s_compile_context == nil)
			return REG_ESPACE;
		pcre2_set_compile_extra_options(s_compile_context, kOXTRegexExtraOptions);
	}

	// AL-2014-08-20: [[ Bug 13186 ]] Ensure pattern string doesn't get
	// permanently converted to UTF-16
	OXTAutoStringRef t_temp;
	if (!OXTStringMutableCopy(pattern, &t_temp))
		return REG_ESPACE;

	uint32_t t_options = 0;
	if ((cflags & REG_ICASE) != 0)
		t_options |= PCRE2_CASELESS;

	// OXT-Beyond: any mistake in a pattern is REG_BADPAT. The code of the
	//   error used to be looked up by where in the pattern the mistake was, so
	//   one further on than the table was long was read from outside it: that
	//   could give 0, for no error, and then crash.
	int t_error;
	PCRE2_SIZE t_error_offset;
	preg->re_code = pcre2_compile((PCRE2_SPTR)OXTStringGetCharPtr(*t_temp),
								  PCRE2_ZERO_TERMINATED,
								  t_options,
								  &t_error,
								  &t_error_offset,
								  s_compile_context);
	if (preg->re_code == nil)
		return t_error == PCRE2_ERROR_HEAP_FAILED ? REG_ESPACE : REG_BADPAT;

	preg->re_pattern = OXTValueRetain(pattern);
	preg->re_flags = cflags;

	return REG_OKAY;
}

// Matches the text and says where each group is in it (-1 for one that is not
// set). Returns REG_OKAY, REG_NOMATCH, or what went wrong.
static int regexec(regex_t *preg, const unichar_t *string, uindex_t len,
				   regmatch_t pmatch[NSUBEXP])
{
	if (s_match_data == nil)
	{
		s_match_data = pcre2_match_data_create(NSUBEXP, nil);
		if (s_match_data == nil)
			return REG_ESPACE;
	}

	int rc;
	rc = pcre2_match((const pcre2_code *)preg->re_code,
					 (PCRE2_SPTR)string,
					 len,
					 0,
					 0,
					 s_match_data,
					 nil);

	// More groups are set than there is room for
	if (rc == 0)
		rc = NSUBEXP;

	if (rc > 0)
	{
		const PCRE2_SIZE *t_offsets;
		t_offsets = pcre2_get_ovector_pointer(s_match_data);
		for (int i = 0; i < NSUBEXP; i++)
		{
			if (i < rc && t_offsets[i * 2] != PCRE2_UNSET)
			{
				pmatch[i].rm_so = (regoff_t)t_offsets[i * 2];
				pmatch[i].rm_eo = (regoff_t)t_offsets[i * 2 + 1];
			}
			else
				pmatch[i].rm_so = pmatch[i].rm_eo = -1;
		}
	}

	if (pcre2_get_match_data_heapframes_size(s_match_data) > kOXTRegexMemoryToKeep)
	{
		pcre2_match_data_free(s_match_data);
		s_match_data = nil;
	}

	if (rc > 0)
		return REG_OKAY;

	switch (rc)
	{
	case PCRE2_ERROR_NOMATCH:
		return REG_NOMATCH;
	case PCRE2_ERROR_NOMEMORY:
		return REG_ESPACE;
	default:
		return REG_ASSERT;
	}
}

static OXTStringRef regexperror;

static void regerror(int errcode)
{
	const char *t_message;
	switch (errcode)
	{
	case REG_BADPAT:
		t_message = "pattern error";
		break;
	case REG_ESPACE:
		t_message = "failed to get memory";
		// (For who says why the pattern can't be used. PCRE has its memory from malloc.)
		OXTErrorThrowOutOfMemory();
		break;
	default:
		t_message = "internal error";
		break;
	}

	OXTAutoStringRef t_error;
	if (OXTStringCreateWithCString(t_message, &t_error))
		OXTValueAssign(regexperror, *t_error);
}

void OXTR_copyerror(OXTStringRef &r_error)
{
    if (regexperror == nil)
        r_error = OXTValueRetain(kOXTEmptyString);
    else
        r_error = OXTValueRetain(regexperror);
}

regex_t *OXTregexcache[PATTERN_CACHE_SIZE];

// JS-2013-07-01: [[ EnhancedFilter ]] Updated to support case-sensitivity and caching.
// MW-2013-07-01: [[ EnhancedFilter ]] Tweak to take 'const char *' and copy pattern as required.
// MW-2013-07-01: [[ EnhancedFilter ]] Removed 'usecache' parameter as there's
//   no reason not to use the cache.
regexp *OXTR_compile(OXTStringRef exp, bool casesensitive)
{
	Boolean found = False;
	regex_t *re = nil;
	int flags = 0;
	if (!casesensitive)
		flags |= REG_ICASE;

	// Search the cache - keeping a note of any free slots in t_last_free.
	uint2 i;
	int t_last_free = -1;
	for (i = 0 ; i < PATTERN_CACHE_SIZE ; i++)
	{
		if (OXTregexcache[i] == NULL)
		{
			t_last_free = i;
		}
		
		// Notice we only do a pointer comparison here. So the cache will
		// work if the same pattern valueref is used more than once, but
		// not if a pattern has a different valueref but same content.
		if (OXTregexcache[i] &&
			exp == OXTregexcache[i]->re_pattern &&
			flags == OXTregexcache[i]->re_flags)
		{
			found = True;
			re = OXTregexcache[i];
			break;
		}
	}
	
	// If the pattern isn't found with the given flags, then create a new one.
	if (re == nil)
	{
		re = new(std::nothrow) regex_t;
		OXTMust(re != nullptr);
		int status;
		status = regcomp(re, exp, flags);
		if (status != REG_OKAY)
		{
			regerror(status);
			delete re;
			return(nil);
		}
	}
	
	// If the pattern is new, put it in the cache.
	if (!found)
	{
		// If we don't have a free slot, evict a randomish one.
		if (t_last_free == -1)
		{
			t_last_free = OXTHashPointer(exp) % PATTERN_CACHE_SIZE;
			OXTR_free(OXTregexcache[t_last_free]);
		}
		
		// Make sure the new re is at position 0 in the cache.
		// (We assume that if a pattern is used once then it is
		// likely to be used again immediately after).
		OXTregexcache[t_last_free] = OXTregexcache[0];
		OXTregexcache[0] = re;
	}
	
	regexp *treg = nil;
	treg = new(std::nothrow) regexp;
	OXTMust(treg != nullptr);
	treg->rexp = re;
	
	return treg;
}

int OXTR_exec(regexp *prog, OXTStringRef string, OXTRange p_range)
{
	int status;
	
	// Make sure we take a copy of the string to ensure it is Unicode.
	// Otherwise, subsequent uses of 'string' will follow much slower
	// codepaths causing unexpected degredation in performance.
	OXTAutoStringRef t_uni_string;
	if (!OXTStringUnicodeCopy(string, &t_uni_string))
	{
		regerror(REG_ESPACE);
		OXTNoMemoryTellScript();
		return 0;
	}
	
	// AL-2014-06-25: [[ Bug 12676 ]] Ensure string is not unnativized by OXTR_exec
	// AL-2015-02-05: [[ Bug 14504 ]] Now that 'CanBeNative' flag is preserved, we can just use OXTStringGetCharPtr here.
	status = regexec(prog->rexp,
					 OXTStringGetCharPtr(*t_uni_string) + p_range . offset,
					 p_range . length,
					 prog->matchinfo);

	if (status != REG_OKAY)
	{
		if (status == REG_NOMATCH)
		{
			return (0);
		}
		regerror(status);
		// (That there is no match isn't known then)
		if (status == REG_ESPACE)
			OXTNoMemoryTellScript();
		return(0);
	}
	return (1);
}

void OXTR_free(regex_t *preg)
{
	if (preg)
	{
		regfree(preg);
		// MW-2013-07-01: [[ EnhancedFilter ]] Release the pattern.
		OXTValueRelease(preg->re_pattern);
		delete preg;
	}
}

// JS-2013-07-01: [[ EnhancedFilter ]] Clear out the cache.
void OXTR_clearcache()
{
	uint2 i;
	for (i = 0 ; i < PATTERN_CACHE_SIZE ; i++)
	{
		OXTR_free(OXTregexcache[i]);
		// PM-2014-10-02: [[ Bug 11647 ]] Make sure we clear old data to prevent a crash when restarting the app
		OXTregexcache[i] = nil;
	}

	// OXT-Beyond: and what compiling and matching share
	pcre2_compile_context_free(s_compile_context);
	s_compile_context = nil;
	pcre2_match_data_free(s_match_data);
	s_match_data = nil;
}
