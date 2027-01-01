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
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

void *memdup(const void *p_src, unsigned int p_src_length)
{
	void *t_data;
	t_data = malloc(p_src_length);
	if (t_data != NULL)
		memcpy(t_data, p_src, p_src_length);
	return t_data;
}

Boolean strequal(const char *one, const char *two)
{
	if (one == two)
		return True;
	if (one == NULL || two == NULL)
		return False;
	return (Boolean)(strcmp(one, two) == 0);
}

Boolean strnequal(const char *one, const char *two, size_t n)
{
	if ((one == NULL) != (two == NULL))
		return False;
	if (one == NULL && two == NULL)
		return True;
	return (Boolean)(strncmp(one, two, n) == 0);
}

char *strclone(const char *one)
{
	char *two = NULL;
	if (one != NULL)
	{
		two = new (nothrow) char[strlen(one) + 1];
		OXTMust(two != NULL);
		strcpy(two, one);
	}
	return two;
}

char *strclone(const char *one, uint4 length)
{
	char *two = new (nothrow) char[length + 1];
	OXTMust(two != NULL);
	memcpy(two, one, length);
	two[length] = '\0';
	return two;
}

int4 OXTU_strcasecmp(const char *a, const char *b)
{
	int4 d;	
	for(;;)
	{
		d = OXTS_tolower(*a) - OXTS_tolower(*b);
		
		if (d != 0)
			break;
		
		if (*a == '\0' || *b == '\0')
			break;

		a++;
		b++;
	}
	return d;
}

int4 OXTU_strncasecmp(const char *one, const char *two, size_t n)
{
	const uint1 *optr = (const uint1 *)one;
	const uint1 *tptr = (const uint1 *)two;
	while (n--)
	{
		if (*optr != *tptr)
		{
			uint1 o = OXTS_tolower(*optr);
			uint1 t = OXTS_tolower(*tptr);
			if (o != t)
				return o - t;
		}
		optr++;
		tptr++;
	}
	return 0;
}

Boolean OXTU_strchr(const char *&sptr, uint4 &l, char target, Boolean isunicode)
{
	const char *startptr = sptr;
	const char *eptr = sptr + l;
	if (!isunicode)
	{
		while (sptr < eptr)
		{
			if (*sptr == target)
			{
				l = eptr - sptr;
				return True;
			}
			sptr++;
		}
	}
	else
	{
		while (sptr < eptr)
		{
			if (OXTU_comparechar(sptr, target, isunicode))
			{
				l = eptr - sptr;
				return True;
			}
			sptr += OXTU_charsize(isunicode);
		}
	}
	sptr = startptr;
	return False;
}

////////////////////////////////////////////////////////////////////////////////

OXTString::OXTString(const char *s)
{
	sptr = s;
	if (sptr == NULL || !*sptr)
		length = 0;
	else
		length = (uint4)strlen(s);
}

char *OXTString::clone() const
{
	char *dptr = new (nothrow) char[length + 1];
	OXTMust(dptr != nullptr);
	memcpy(dptr, sptr, length);
	dptr[length] = '\0';
	return dptr;
}

Boolean OXTString::operator = (const char *s)
{
	sptr = s;
	if (s == NULL)
		length = 0;
	else
		length = (uint4)strlen(s);
	return True;
}

Boolean OXTString::operator ==(const OXTString &two) const
{
	if (length != two.length)
		return False;
	if (sptr == two.sptr)
		return True;
	return (Boolean)(OXTU_strncasecmp(sptr, two.sptr, length) == 0);
}

Boolean OXTString::operator !=(const OXTString &two) const
{
	if (length != two.length)
		return True;
	if (sptr == two.sptr)
		return False;
	return (Boolean)(OXTU_strncasecmp(sptr, two.sptr, length) != 0);
}

void OXTU_break_string(const OXTString &s, OXTString *&ptrs, uint2 &nptrs,
                      Boolean isunicode)
{
	delete[] ptrs;
	ptrs = NULL;
	nptrs = 0;
	uint4 len = s.getlength();
	if (isunicode && (long)len & 1)
		len--;
	const char *string = s.getstring();
	if (string == NULL)
		return;
	const char *sptr = string;
	// (They are counted in 16 bits: the lines behind the last that can be counted are left out)
	uint2 t_count = 1;
	uint4 tlen = len;
	while (tlen && t_count < UINT16_MAX)
	{
		tlen -= OXTU_charsize(isunicode);
		if (OXTU_comparechar(sptr, '\n', isunicode) && tlen)
			t_count++;
		sptr += OXTU_charsize(isunicode);
	}
	ptrs = new (nothrow) OXTString[t_count];
	if (ptrs == NULL)
	{
		OXTNoMemoryTellScript();
		return;
	}
	nptrs = t_count;
	uint2 curptr = 0;
	sptr = string;
	const char *eptr =  sptr;
	Boolean wasfound = False;
	uint4 l = len;
	ptrs[0].set(sptr, len);
	while (l && curptr < nptrs)
	{
		if (((wasfound = OXTU_strchr(eptr, l, '\n', isunicode)) == True && l)
		        || sptr != NULL)
		{
			uint4 length = wasfound ? eptr - sptr : (string + len) - sptr ;
			ptrs[curptr++].set(sptr, length);
			if (!wasfound)
				break;
			eptr += OXTU_charsize(isunicode);
			l -= OXTU_charsize(isunicode);
			sptr = eptr;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////

bool OXTU_tryrealloc(char **data, uint4 osize, uint4 nsize, uint4 csize)
{
	char *ndata = new (nothrow) char[(size_t)nsize * csize];
	if (ndata == NULL)
		return false;

	// (Nothing was there before the first time)
	if (*data != NULL)
	{
		memcpy(ndata, *data, (size_t)OXTU_min(osize, nsize) * csize);
		delete[] *data;
	}
	*data = ndata;
	return true;
}

#if !defined(_DEBUG_MEMORY)
void OXTU_realloc(char **data, uint4 osize, uint4 nsize, uint4 csize)
{
	OXTMust(OXTU_tryrealloc(data, osize, nsize, csize));
}
#else
void _dbg_OXTU_realloc(char **data, uint4 osize, uint4 nsize, uint4 csize, const char *f, int l)
{
	OXTMust(OXTU_tryrealloc(data, osize, nsize, csize));
}
#endif

////////////////////////////////////////////////////////////////////////////////

bool OXTS_isnan(double p_number)
{
    return isnan(p_number);
}

bool OXTS_isfinite(double p_number)
{
    return isfinite(p_number);
}
