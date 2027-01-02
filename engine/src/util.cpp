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
   Seth Morrow (2026) and Stam Kapetanakis (2026); its Git history and
   CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "oxterror.h"
#include "oxtssl.h"
#include "oxtstring.h"
#include "osspec.h"
#include "randomnumbers.h"
#include "scriptpt.h"
#include "system.h"
#include "urlencoding.h"
#include "util.h"

#if defined(_MACOSX)
#include <mach-o/dyld.h>
#endif

#include <algorithm>
#include <cfloat>
#include <cmath>

#include "nomemory.h"

// MDW-2014-07-06: [[ oval_points ]]
#define QA_NPOINTS 90

static OXTPoint qa_points[QA_NPOINTS + 1];

void OXTU_init()
{
	int2 i;
	real8 increment = (M_PI / 2.0) / (real8)QA_NPOINTS;
	real8 angle = 0.0;

	// MDW 2014-07-26: [[ oval_points ]] bumped by one to fix
	for (i = 0 ; i < QA_NPOINTS+1 ; i++)
	{
		qa_points[i].x = (short)(sin(angle) * (real8)MAXINT2);
		qa_points[i].y = MAXINT2 - (short)(cos(angle) * (real8)MAXINT2);
		angle += increment;
	}

    /* Attempt to seed the random number generator using the system entropy
     * source. If that fails, fall back to constructing using some of the
     * entropy available from the properties of the current process. */
    OXTAutoDataRef t_seed_data;
    int4 t_seed;
    if (OXTSRandomData(sizeof(t_seed), &t_seed_data))
    {
        OXTMemoryCopy(&t_seed, OXTDataGetBytePtr(*t_seed_data),
                     sizeof(t_seed));
    }
    else
    {
        OXTLog("Warning: Failed to seed random number generator");
        t_seed = (int4)(intptr_t)&qa_points + OXTS_getpid() + (int4)time(NULL);
    }
    OXTrandomnumbers.SetSeed(t_seed);
}

int4 OXTU_any(int4 max)
{
	return OXTrandomnumbers.NextBelow(max);
}

bool OXTU_getnumberformat(uint2 fw, uint2 trail, uint2 force, OXTStringRef& r_string)
{
	bool t_success;
	t_success = true;

	OXTAutoStringRef t_buffer;
	if (t_success)
		t_success = OXTStringCreateMutable(0, &t_buffer);

	{
		uint2 i = OXTU_max(fw - trail - 1, 0);
		while (t_success && i--)
			t_success = OXTStringAppendNativeChar(*t_buffer, '0');	
		if (t_success && trail != 0)
		{
			t_success = OXTStringAppendNativeChar(*t_buffer, '.');
			i = force;
			while (t_success && i--)
				t_success = OXTStringAppendNativeChar(*t_buffer, '0');
			i = trail - force;
			while (t_success && i--)
				t_success = OXTStringAppendNativeChar(*t_buffer, '#');
		}
	}

	if (t_success)
		return OXTStringCopy(*t_buffer, r_string);

	return false;
}

void OXTU_setnumberformat(OXTStringRef d, uint2 &fw,
                         uint2 &trailing, uint2 &force)
{
    OXTAutoMallocPointer<char> temp_d;
    if (!OXTStringConvertToCString(d, &temp_d))
    {
        OXTNoMemoryTellScript();
        return;
    }
	fw = OXTStringGetLength(d);
	const char *sptr = *temp_d;
	const char *eptr = sptr;
	while (eptr - sptr < fw && *eptr != '.')
		eptr++;
	if (eptr - sptr == fw)
	{
		trailing = force = 0;
		return;
	}
	eptr++;
	if (eptr - sptr == fw)
		fw--;
	force = 0;
	while (eptr - sptr < fw && *eptr != '#')
	{
		eptr++;
		force++;
	}
	trailing = force;
	while (eptr - sptr < fw && *eptr == '#')
	{
		eptr++;
		trailing++;
	}
}

real8 OXTU_i4tor8(int4 in)
{
	return (real8)in / 65535.0;
}

// OXT-Beyond: What a real8 is rounded by is put back before the rest is cut off.
// A number that came from a file (OXTU_i4tor8) is a whole one again here, but a
// processor that calculates with more digits than a real8 has, as the 32-bit
// Linux engine's does, can make it a little less. An EPS object's scale was then
// one part lower in the file each time that its stack was opened and saved.
int4 OXTU_r8toi4(real8 in)
{
	real8 t_parts = in * 65535.0;
	return (int4)(t_parts + t_parts * (4 * DBL_EPSILON));
}

/* WRAPPER */ bool OXTU_strtol(OXTStringRef p_string, int4& r_l)
{
	Boolean t_converted;
	uint4 l = OXTStringGetLength(p_string);
	OXTAutoStringRefAsCString t_string;
	if (!t_string.Lock(p_string))
		return false;
    const char *sptr = *t_string;
	r_l = OXTU_strtol(sptr, l, '\0', t_converted);
	return True == t_converted;
}

int4 OXTU_strtol(const char *&sptr, uint4 &l, int1 p_delim, Boolean &done,
                Boolean reals, Boolean octals)
{
	done = False;
	OXTU_skip_spaces(sptr, l);
	if (!l)
		return 0;
	Boolean negative = False;
	int4 value = 0;
	if (*sptr == '-' || *sptr == '+')
	{
		negative = *sptr == '-';
		sptr++;
		l--;
	}
	if (!l)
		return 0;
	uint4 startlength = l;
	uint2 base = 10;
	if (l && *sptr == '0')
    {
		if (l > 2 && OXTS_tolower(*(sptr + 1)) == 'x')
		{
			base = 16;
			sptr += 2;
			l -= 2;
		}
		else if (octals)
        {
            base = 8;
            sptr++;
            l--;
        }
    }
	while (l)
	{
		if (isdigit((uint1)*sptr))
		{
			int4 v = *sptr - '0';
			if (base < 16 && value > MAXINT4 / base - v)  // prevent overflow
				return 0;
			value *= base;
			value += v;
		}
		else
			if (isspace((uint1)*sptr))
			{
				OXTU_skip_spaces(sptr, l);
				if (l && *sptr == p_delim)
				{
					sptr++;
					l--;
				}
				break;
			}
			else
				if (l && p_delim && *sptr == p_delim)
				{
					sptr++;
					l--;
					break;
				}
				else
					if (*sptr == '.')
					{
						if (startlength > 1)
						{
							if (reals)
							{
								// MDW-2013-06-09: [[ Bug 10964 ]] Round integral values to nearest
								//   (consistent with getuint4() and round()).
								if (*(sptr+1) > '4')
								{
									value++;
								}
								do
								{
									sptr++;
									l--;
								}
								while (l && isdigit((uint1)*sptr));
							}
							else
								do
								{
									sptr++;
									l--;
								}
								while (l && *sptr == '0');
							if (l == 0)
								break;
							if (*sptr == p_delim || isspace((uint1)*sptr))
							{
								sptr++;
								l--;
								break;
							}
						}
						return 0;
					}
					else
					{
						char t_char = OXTS_tolower(*sptr);
						if (base == 16 && t_char >= 'a' && t_char <= 'f')
						{
							value *= base;
							value += t_char - 'a' + 10;
						}
						else
							return 0;
					}
		sptr++;
		l--;
	}
	if (negative)
		value = -value;
	OXTU_skip_spaces(sptr, l);
	done = True;
	return value;
}

/*
This function is defined as follows:
Let x >= 0 and y > 0.
	x wrap y  := ((x - 1) mod y) + 1
	x wrap -y := x wrap y
	-x wrap y := -(x wrap y)
*/
real8 OXTU_fwrap(real8 p_x, real8 p_y)
{
	real8 t_y;
	t_y = p_y > 0 ? p_y : -p_y;
	if (p_x >= 0)
		return (fmod(p_x - 1, t_y) + 1);
	else
		return -(fmod(-p_x - 1, t_y) + 1);
		
}

/* WRAPPER */
bool OXTU_stor8(OXTStringRef p_string, real8 &r_d, bool p_convert_octals)
{
    OXTAutoStringRefAsCString t_cstring;
    if (!OXTOrTellScript(t_cstring . Lock(p_string)))
        return false;
	return True == OXTU_stor8(OXTString(*t_cstring, OXTCStringLength(*t_cstring)), r_d, p_convert_octals);
}

Boolean OXTU_stor8(const OXTString &s, real8 &d, Boolean convertoctals)
{
	const char *sptr = s.getstring();
	uint4 l = s.getlength();
	Boolean done;
	int4 i = OXTU_strtol(sptr, l, '\0', done, False, convertoctals);
	if (done)
	{
		d = i;
		return l == 0;
	}
	sptr = s.getstring();
	l = OXTU_min(R8L - 1U, s.getlength());
	OXTU_skip_spaces(sptr, l);
	// bugs in MSL means we need to check these things
	// MW-2006-04-21: [[ Purify ]] This was incorrect - we need to ensure l > 1 before running most
	//   of these tests.
	if (l == 0 || (l > 1 && (((OXTS_tolower((uint1)sptr[1]) == 'x' && (l == 2 || !isxdigit((uint1)sptr[2])))
	        || (sptr[1] == '+' || sptr[1] == '-')))))
		return False;
	char buff[R8L];
	memcpy(buff, sptr, l);
	buff[l] = '\0';
	const char *newptr;
	d = strtod((char *)buff, (char **)&newptr);
	if (newptr == buff)
		return False;
	l = buff + l - newptr;
	OXTU_skip_spaces(newptr, l);
	if (l != 0)
		return False;
	return True;
}

real8 OXTU_strtor8(const char *&r_str, uint4 &r_len, int1 p_delim, Boolean &r_done, Boolean convertoctals)
{
	const char *sptr = r_str;
	uint4 l = r_len;
	Boolean done;
	real8 d;
	int4 i = OXTU_strtol(sptr, l, p_delim, done, False, convertoctals);
	if (done)
	{
		r_done = True;
		r_str = sptr;
		r_len = l;
		return i;
	}
	OXTU_skip_spaces(r_str, r_len);
	// bugs in MSL means we need to check these things
	// MW-2006-04-21: [[ Purify ]] This was incorrect - we need to ensure l > 1 before running most
	//   of these tests.
	if (r_len == 0 || (r_len > 1 && (((OXTS_tolower((uint1)r_str[1]) == 'x' && (r_len == 2 || !isxdigit((uint1)r_str[2])))
	        || (r_str[1] == '+' || r_str[1] == '-')))))
	{
		r_done = False;
		return i;
	}
	char buff[R8L];
	uint4 buff_len = OXTU_min(R8L - 1U, r_len);
	memcpy(buff, r_str, buff_len);
	buff[buff_len] = '\0';
	const char *newptr;
	d = strtod((char *)buff, (char **)&newptr);
	if (newptr == buff)
	{
		r_done = False;
		return d;
	}
	uint4 t_diff = newptr - buff;
	r_len = r_len - t_diff;
	r_str += t_diff;
	OXTU_skip_spaces(r_str, r_len);
	if (r_len && *r_str == p_delim)
	{
			r_str++;
			r_len--;
	}
	r_done = True;

	return d;
}

/* WRAPPER */ bool OXTU_stoi2(OXTStringRef p_string, int2 &r_d)
{
    OXTAutoStringRefAsCString t_cstring;
    if (!OXTOrTellScript(t_cstring . Lock(p_string)))
        return false;
	return True == OXTU_stoi2(OXTString(*t_cstring, OXTCStringLength(*t_cstring)), r_d);
}

Boolean OXTU_stoi2(const OXTString &s, int2 &d)
{
	const char *sptr = s.getstring();
	uint4 l = s.getlength();
	Boolean done;
	d = OXTU_strtol(sptr, l, '\0', done, True, False);
	if (!done || l != 0)
		return False;
	return True;
}

/* WRAPPER */ bool OXTU_stoui2(OXTStringRef p_string, uint2 &r_d)
{
    OXTAutoStringRefAsCString t_cstring;
    if (!OXTOrTellScript(t_cstring . Lock(p_string)))
        return false;
	return True == OXTU_stoui2(OXTString(*t_cstring, OXTCStringLength(*t_cstring)), r_d);
}

Boolean OXTU_stoui2(const OXTString &s, uint2 &d)
{
	const char *sptr = s.getstring();
	uint4 l = s.getlength();
	Boolean done;
	d = OXTU_strtol(sptr, l, '\0', done, True, False);
	if (!done || l != 0)
		return False;
	return True;
}

Boolean OXTU_stoi2x2(const OXTString &s, int2 &d1, int2 &d2)
{
	const char *sptr = s.getstring();
	uint4 l = s.getlength();
	Boolean done;
	d1 = OXTU_strtol(sptr, l, ',', done, True, False);
	if (!done || l == 0)
		return False;
	d2 = OXTU_strtol(sptr, l, '\0', done, True, False);
	if (!done || l != 0)
		return False;
	return True;
}

/* WRAPPER */ bool OXTU_stoi2x2(OXTStringRef p_string, int16_t& r_d1, int16_t& r_d2)
{
    OXTAutoStringRefAsCString t_cstring;
    if (!OXTOrTellScript(t_cstring . Lock(p_string)))
        return false;
	return True == OXTU_stoi2x2(OXTString(*t_cstring, OXTCStringLength(*t_cstring)), r_d1, r_d2);
}

Boolean OXTU_stoi2x4(const OXTString &s, int2 &d1, int2 &d2, int2 &d3, int2 &d4)
{
	int32_t t_d1, t_d2, t_d3, t_d4;
	if (!OXTU_stoi4x4(s, t_d1, t_d2, t_d3, t_d4))
		return False;
	
	d1 = t_d1;
	d2 = t_d2;
	d3 = t_d3;
	d4 = t_d4;
	
	return True;
}

/* WRAPPER */ bool OXTU_stoi2x4(OXTStringRef p_string, int16_t& r_d1, int16_t& r_d2, int16_t& r_d3, int16_t& r_d4)
{
    OXTAutoStringRefAsCString t_cstring;
    if (!OXTOrTellScript(t_cstring . Lock(p_string)))
        return false;
	return True == OXTU_stoi2x4(OXTString(*t_cstring, OXTCStringLength(*t_cstring)), r_d1, r_d2, r_d3, r_d4);
}

/* WRAPPER */ bool OXTU_stoi4x4(OXTStringRef p_string, int32_t& r_d1, int32_t& r_d2, int32_t& r_d3, int32_t& r_d4)
{
    OXTAutoStringRefAsCString t_cstring;
    if (!OXTOrTellScript(t_cstring . Lock(p_string)))
        return false;
	return True == OXTU_stoi4x4(OXTString(*t_cstring, OXTCStringLength(*t_cstring)), r_d1, r_d2, r_d3, r_d4);
}

Boolean OXTU_stoi4x4(const OXTString &s, int32_t &d1, int32_t &d2, int32_t &d3, int32_t &d4)
{
	const char *sptr = s.getstring();
	uint4 l = s.getlength();
	Boolean done;
	d1 = OXTU_strtol(sptr, l, ',', done, True, False);
	if (!done || l == 0)
		return False;
	d2 = OXTU_strtol(sptr, l, ',', done, True, False);
	if (!done || l == 0)
		return False;
	d3 = OXTU_strtol(sptr, l, ',', done, True, False);
	if (!done || l == 0)
		return False;
	d4 = OXTU_strtol(sptr, l, '\0', done, True, False);
	if (!done || l != 0)
		return False;
	return True;
}

/* WRAPPER */ bool OXTU_stoi4(OXTStringRef p_string, int4& r_d)
{
    OXTAutoStringRefAsCString t_cstring;
    if (!OXTOrTellScript(t_cstring . Lock(p_string)))
        return false;
	return True == OXTU_stoi4(OXTString(*t_cstring, OXTCStringLength(*t_cstring)), r_d);
}

Boolean OXTU_stoi4(const OXTString &s, int4 &d)
{
	const char *sptr = s.getstring();
	uint4 l = s.getlength();
	Boolean done;
	d = OXTU_strtol(sptr, l, '\0', done);
	if (!done || l != 0)
		return False;
	return True;
}
/* WRAPPER */ bool OXTU_stoui4(OXTStringRef p_string, uint4 &r_d)
{
    OXTAutoStringRefAsCString t_cstring;
    if (!OXTOrTellScript(t_cstring . Lock(p_string)))
        return false;
	return True == OXTU_stoui4(OXTString(*t_cstring, OXTCStringLength(*t_cstring)), r_d);
}

Boolean OXTU_stoui4(const OXTString &s, uint4 &d)
{
	const char *sptr = s.getstring();
	uint4 l = s.getlength();
	Boolean done;
	d = OXTU_strtol(sptr, l, '\0', done);
	if (!done || l != 0)
		return False;
	return True;
}

bool OXTU_stoui4x2(OXTStringRef p_string, uint4 &r_d1, uint4 &r_d2)
{
    OXTAutoStringRefAsCString t_string;
    if (!t_string.Lock(p_string))
        return false;
    const char *sptr = *t_string;
    uint4 l = t_string.Size();
	Boolean done;
	r_d1 = OXTU_strtol(sptr, l, ',', done, True, False);
	if (!done || l == 0)
		return false;
	r_d2 = OXTU_strtol(sptr, l, '\0', done, True, False);
	if (!done || l != 0)
		return false;
	return true;
}

/* WRAPPER */ bool OXTU_stob(OXTStringRef p_string, bool& r_condition)
{
	Boolean t_condition;
	bool t_success;
    
    OXTAutoStringRefAsCString t_cstring;
    if (!OXTOrTellScript(t_cstring . Lock(p_string)))
        return false;
	t_success = True == OXTU_stob(OXTString(*t_cstring, OXTCStringLength(*t_cstring)), t_condition);
    
	if (t_success)
	{
		r_condition = t_condition == True;
		return true;
	}

	return false;
}

Boolean OXTU_stob(const OXTString &s, Boolean &condition)
{
	if (s.getlength() == 4 && (s.getstring() == OXTtruestring
	                           || !OXTU_strncasecmp(s.getstring(),
	                                               OXTtruestring, 4)))
	{
		condition = True;
		return True;
	}
	if (s.getlength() == 5 && (s.getstring() == OXTfalsestring
	                           || !OXTU_strncasecmp(s.getstring(),
	                                               OXTfalsestring, 5)))
	{
		condition = False;
		return True;
	}
	return False;
}

void OXTU_lower(char *dptr, const OXTString &s)
{
	uint4 length = s.getlength();
	const uint1 *sptr = (uint1 *)s.getstring();
	uint4 i;
	for (i = 0 ; i < length ; i++)
		*dptr++ = OXTS_tolower(*sptr++);
}

Boolean OXTU_offset(const OXTString &part, const OXTString &whole,
                   uint4 &offset, Boolean casesensitive)
{
	uint4 tl = part.getlength();
	uint4 sl = whole.getlength();
	offset = 0;

	if (tl > sl || tl == 0 || sl == 0)
		return False;
	uint4 length = sl - tl;
	uint4 i;
	const uint1 *pptr = (uint1 *)part.getstring();
	const uint1 *wptr = (uint1 *)whole.getstring();
	if (casesensitive)
		for (i = 0 ; i <= length ; i++)
		{
			const uint1 *sptr = pptr;
			const uint1 *dptr = wptr + i;
			if (*sptr != *dptr)
				continue;
			int4 diff = 0;
			uint4 n = tl;
			while (n--)
				if (*dptr++ != *sptr++)
				{
					diff = 1;
					break;
				}
			if (diff == 0)
			{
				offset = i;
				return True;
			}
		}
	else
		for (i = 0 ; i <= length ; i++)
		{
			int4 diff = 0;

			char t_p, t_w;
			t_p = *pptr;
			t_w = *(wptr + i);

			t_p = OXTS_tolower(t_p);
			t_w = OXTS_tolower(t_w);

			if (t_p != t_w)
				continue;
			else
				diff = OXTU_strncasecmp((char *)pptr, (char *)wptr + i, tl);

			if (diff == 0)
			{
				offset = i;
				return True;
			}
		}
	return False;
}

// MM-2014-08-01: [[ Bug ]] Pulled name table initialisation out of OXTU_matchname to prevent crah on Linux.
// IM-2014-08-20: [[ Bug ]] Cannot guarantee that the globals have been initialized before nametable,
// so use pointers to the globals rather than their value and dereference later.

// This *must* be updated if any chunk terms are added between CT_STACK
// and CT_LAST_CONTROL in the Chunk_term enum
static const char * const * const nametable[] =
{
	&OXTstackstring,			/* CT_STACK */
	&OXTnullstring,			/* CT_TOOLTIP */
	&OXTaudiostring,			/* CT_AUDIO_CLIP */
	&OXTvideostring,			/* CT_VIDEO_CLIP */
	&OXTbackgroundstring,	/* CT_BACKGROUND */
	&OXTcardstring,			/* CT_CARD */
	&OXTnullstring,			/* CT_MARKED */
	&OXTgroupstring,			/* CT_GROUP */
	&OXTnullstring,			/* CT_LAYER */
	&OXTbuttonstring,		/* CT_BUTTON */
	&OXTnullstring,			/* CT_MENU */
	&OXTnullstring,			/* CT_SCROLLBAR: any word does */
	&OXTplayerstring,		/* CT_PLAYER */
	&OXTimagestring,			/* CT_IMAGE */
	&OXTgraphicstring,		/* CT_GRAPHIC */
	&OXTepsstring,			/* CT_EPS */
	&OXTmagnifierstring,		/* CT_MAGNIFY */
	&OXTcolorstring,			/* CT_COLOR_PALETTE */
	&OXTwidgetstring,		/* CT_WIDGET */
	&OXTfieldstring			/* CT_FIELD */
};
static_assert(sizeof(nametable) / sizeof(nametable[0]) == CT_LAST_CONTROL - CT_STACK + 1,
              "a word for each kind of object");

// Whether p_text begins with p_word and has its first quote, at p_quote, after it
static bool begins_with_word(OXTStringRef p_text, uindex_t p_quote, const char *p_word)
{
	uindex_t t_length;
	t_length = OXTCStringLength(p_word);
	return p_quote >= t_length
	        && OXTStringSubstringIsEqualTo(p_text, OXTRangeMake(0, t_length), OXTSTR(p_word), kOXTCompareCaseless);
}

bool OXTU_matchname(OXTNameRef test, Chunk_term type, OXTNameRef name)
{
	if (name == nil || OXTNameIsEmpty(name) || OXTNameIsEmpty(test))
		return false;
    
	if (OXTNameIsEqualToCaseless(name, test))
		return true;

	OXTAssert((size_t)(type - CT_STACK) < (sizeof(nametable) / sizeof(nametable[0])));
	
    bool match = false;

    OXTStringRef t_name, t_test;
    t_name = OXTNameGetString(name);
    t_test = OXTNameGetString(test);
    uindex_t t_offset, t_name_length;
    t_name_length = OXTStringGetLength(t_name);
    
	if (OXTStringFirstIndexOfChar(t_test, '"', 0, kOXTCompareExact, t_offset) &&
        OXTStringGetLength(t_test) - t_offset > t_name_length + 1 &&
        OXTStringGetNativeCharAtIndex(t_test, t_offset + t_name_length + 1) == '"' &&
        OXTStringSubstringIsEqualTo(t_test, OXTRangeMake(t_offset + 1, t_name_length), t_name, kOXTCompareCaseless) &&
        (begins_with_word(t_test, t_offset, *nametable[type - CT_STACK]) ||
         // What the table had for players until now, by mistake
         (type == CT_PLAYER && begins_with_word(t_test, t_offset, OXTscrollbarstring))))
            match = True;

	return match;
}

// MDW-2014-07-09: [[ oval_points ]] need to factor in startAngle and arcAngle
// this is now used for both roundrects and ovals
bool OXTU_roundrect(OXTPoint *&r_points, uindex_t &r_point_count,
                   const OXTRectangle &rect, uint2 radius, uint2 startAngle, uint2 arcAngle, uint2 flags)
{
	uint2 i, j, k, count;
	uint2 t_x, t_y;
	bool ignore = false;

	OXTAutoArray<OXTPoint> t_points;
	if (!t_points.New(4 * QA_NPOINTS + 1))
		return false;
	
	OXTRectangle tr = rect;
	tr . width--;
	tr . height--;

	uint2 rr_width, rr_height;
	if (radius < tr.width >> 1)
		rr_width = radius;
	else
		rr_width = tr.width >> 1;
	if (radius < tr.height >> 1)
		rr_height = radius;
	else
		rr_height = tr.height >> 1;
	
	uint2 origin_horiz, origin_vert;
	int2 arc, arclength;
    arclength = 0;
	origin_horiz = tr.x + rr_width;
	origin_vert = tr.y + rr_height;

	// pre-compute for speed if we're dealing with an oval
	if (arcAngle > 0)
	{
		arc = 360 - arcAngle;	// length of arc in degrees
		arclength = startAngle - arc;
	}

	j = QA_NPOINTS; // iterator for quadrants 1 and 3
	k = 1;			// iterator for quadrants 2 and 4
	i = 0;
	// each time through the loop: the quadrant table is prebuilt.
	// check for startAngle/arcAngle interaction
	for (count = 0; count < (QA_NPOINTS*4); count++)
	{
		ignore = false;
		// open wedge segment
		if ((count < startAngle && arclength > 0 && count > arclength) || 
			(arclength < 0 && count < startAngle) ||
			(arclength < 0 && count > arcAngle+startAngle) )
		{
			if (flags & F_OPAQUE)
			{
				t_x = origin_horiz;
				t_y = origin_vert;
			}
			else
			{
				ignore = true;
			}
		}
		else if (count < 90) // quadrant 1
		{
			t_x = tr . x + tr . width - rr_width + (qa_points[j] . x * rr_width / MAXINT2);
			t_y = tr . y                         + (qa_points[j] . y * rr_height / MAXINT2);
		}
		else if (count < 180) // quadrant 2
		{
			t_x = origin_horiz - (qa_points[k] . x * rr_width / MAXINT2);
			t_y = tr . y       + (qa_points[k] . y * rr_height / MAXINT2);
		}
		else if (count < 270) // quadrant 3
		{
			t_x = origin_horiz         - (qa_points[j] . x * rr_width / MAXINT2);
			t_y = tr . y + tr . height - (qa_points[j] . y * rr_height / MAXINT2);
		}
		else // quadrant 4
		{
			t_x = tr . x + tr . width - rr_width + (qa_points[k] . x * rr_width / MAXINT2);
			t_y = tr . y + tr . height           - (qa_points[k] . y * rr_height / MAXINT2);
		}

		if (ignore == false)
		{
			if (i == 0 || t_x != t_points[i-1] . x || t_y != t_points[i-1] . y)
			{
				t_points[i] . x = t_x;
				t_points[i] . y = t_y;
				i++;
			}
		}

		j--;
		if (j == 0)
			j = QA_NPOINTS;
		k++;
		if (k > QA_NPOINTS)
			k = 1;
	}
	
	t_points.Shrink(i);
	t_points.Take(r_points, r_point_count);
	return true;
}

Boolean OXTU_parsepoints(OXTPoint *&points, uindex_t &noldpoints, OXTStringRef data)
{
    // This method will parse as much as it can from the string, so we need to
    // nativize first.
    
	Boolean allvalid = True;
	uindex_t npoints = 0;
	uint4 l = OXTStringGetLength(data);
    OXTAutoMallocPointer<char> t_data;
    if (!OXTStringConvertToCString(data, &t_data))
    {
        OXTNoMemoryTellScript();
        noldpoints = 0;
        return False;
    }
	const char *sptr = *t_data;
	while (l)
	{
		Boolean done1, done2;
		// MDW-2013-06-09: [[ Bug 11041 ]] Round non-integer values to nearest.
		int2 i1= (int2)OXTU_strtol(sptr, l, ',', done1, True);
		int2 i2 = (int2)OXTU_strtol(sptr, l, ',', done2, True);
		while (l && !isdigit((uint1)*sptr) && *sptr != '-' && *sptr != '+')
		{
			l--;
			sptr++;
		}
		if (!done1 || !done2)
		{
			i1 = i2 = MININT2;
			allvalid = False;
		}
		// OXT-Beyond: the points are freed by OXTMemoryDeleteArray (by the
		//   caller, or by its OXTAutoArray), so they are made by
		//   OXTMemoryExtendArray, not by OXTU_realloc (new[]). (A point that
		//   cannot be added ends the list there.)
		if (!OXTMemoryExtendArray(npoints + 1, points, npoints, noldpoints))
		{
			OXTNoMemoryTellScript();
			break;
		}
		points[npoints - 1].x = i1;
		points[npoints - 1].y = i2;
        // At this point we have skipped any CRs, so if the previous two chars
        // are CR (and there is room for two previous CRs) then we append a
        // 'non-point' to indicate a break in path. This ensures we preserve
        // a trailing 'non-point'.
		if (sptr - *t_data >= 2 && *(sptr - 1) == '\n' && *(sptr - 2) == '\n')
		{
			if (!OXTMemoryExtendArray(npoints + 1, points, npoints, noldpoints))
			{
				OXTNoMemoryTellScript();
				break;
			}
			points[npoints - 1].x = MININT2;
			points[npoints - 1].y = MININT2;
			allvalid = False;
		}
	}
	noldpoints = npoints;
	return allvalid;
}

void OXTU_set_rect(OXTRectangle &rect, int2 p_x, int2 p_y, uint2 p_w, uint2 p_h)
{
	rect.x = p_x;
	rect.y = p_y;
	rect.width = p_w;
	rect.height = p_h;
}

void OXTU_set_rect(OXTRectangle32 &rect, int32_t p_x, int32_t p_y, int32_t p_w, int32_t p_h)
{
	rect.x = p_x;
	rect.y = p_y;
	rect.width = p_w;
	rect.height = p_h;
}

Boolean OXTU_point_in_rect(const OXTRectangle &srect, int2 p_x, int2 p_y)
{
	if (p_x >= srect.x && p_x < srect.x + srect.width
	        && p_y >= srect.y && p_y < srect.y + srect.height)
		return True;
	return False;
}

Boolean OXTU_rect_in_rect(const OXTRectangle &p, const OXTRectangle &w)
{
	if (p.x >= w.x && p.x + p.width <= w.x + w.width
	        && p.y >= w.y && p.y + p.height <= w.y + w.height)
		return True;
	return False;
}

// AL-2015-10-07:: [[ External Handles ]] Check if possible zero-width line
// 'intersects' with rect.
bool OXTU_line_intersect_rect(const OXTRectangle& srect, const OXTRectangle& line)
{
    OXTRectangle t_test_rect;
    t_test_rect = line;
    
    
    // If the line is zero-width or zero-height, adjust the test rect
    //  so that we can just use OXTU_intersect_rect.
    if (t_test_rect . width == 0)
    {
        t_test_rect . width++;
        if (srect . x > t_test_rect . x)
            t_test_rect . x--;
    }
    
    if (t_test_rect . height == 0)
    {
        t_test_rect . height++;
        if (srect . y > t_test_rect . y)
            t_test_rect . y--;
    }

    OXTRectangle t_intersect;
    t_intersect = OXTU_intersect_rect(srect, t_test_rect);

    return t_intersect . width != 0 && t_intersect . height != 0;
}


static inline double distance_to_point(int4 p_x, int4 p_y, int4 p_px, int4 p_py)
{
	double dx, dy;

	dx = p_px - p_x;
	dy = p_py - p_y;

	return dx * dx + dy * dy;
}

double OXTU_squared_distance_from_line(int4 p_sx, int4 p_sy, int4 p_ex, int4 p_ey, int4 p_x, int4 p_y)
{
	double dx, dy;
	double d;

	dx = p_ex - p_sx;
	dy = p_ey - p_sy;

	if (dx == 0 && dy == 0)
		d = distance_to_point(p_x, p_y, p_sx, p_sy);
	else
	{
		double pdx, pdy;
		double u;

		pdx = p_x - p_sx;
		pdy = p_y - p_sy;

		u = (pdx * dx + pdy * dy) / (dx * dx + dy * dy);

		if (u <= 0)
			d = distance_to_point(p_x, p_y, p_sx, p_sy);
		else if (u >= 1)
			d = distance_to_point(p_x, p_y, p_ex, p_ey);
		else
			d = distance_to_point((int4)(p_sx + u * dx), (int4)(p_sy + u * dy), p_x, p_y);
	}

	return d;
}


Boolean OXTU_point_on_line(OXTPoint *p_points, uint2 p_npoints,
                          int2 p_x, int2 p_y, uint2 p_linesize)
{
	// OK-2008-12-04: [[Bug 7292]] - Old code replaced with stuff copied from pathprocess.cpp
	uint2 i;
	for (i = 0 ; i < p_npoints -  1 ; i++)
	{
		// SMR 1913 expand radius for hit testing lines
		p_linesize >>= 1;
		p_linesize *= p_linesize;

		double t_distance;
		t_distance = OXTU_squared_distance_from_line(p_points[i]. x, p_points[i] . y, p_points[i + 1] . x, p_points[i + 1] . y, p_x, p_y);
		if (t_distance < p_linesize + (4 * 4))
			return True;
	}
	return False;
}

Boolean OXTU_point_in_polygon(OXTPoint *p_points, uint2 p_npoints, int2 p_x, int2 p_y)
{
	// SMR 1958 don't do check if no points
	if (p_npoints <= 1)
		return False;
	OXTU_offset_points(p_points, p_npoints, -p_x, -p_y);

	OXTPoint *endLp = &p_points[p_npoints];
	OXTPoint *lp = p_points;

	uint2 ncross = 0;
	int2 sign = lp->y < 0 ? -1 : 1;
	int2 nextSign;
	lp++;
	for(; lp < endLp ; lp++, sign = nextSign)
	{
		nextSign = lp->y < 0 ? -1 : 1;
		if (sign != nextSign)
		{
			if (lp[-1].x > 0)
			{
				if (lp->x > 0)
				{
					ncross++;
					continue;
				}
			}
			else
			{
				if (lp->x < 0)
					continue;
			}
			if (lp[-1].x - lp[-1].y * (lp->x - lp[-1].x) / (lp->y - lp[-1].y) > 0)
				ncross++;
		}
	}
	OXTU_offset_points(p_points, p_npoints, p_x, p_y);
	if (ncross & 1)
		return True;
	return False;
}

void OXTU_offset_points(OXTPoint *points, uint2 npoints, int2 xoff, int2 yoff)
{
	uint2 i;
	for (i = 0 ; i < npoints ; i++)
	{
		if (points[i].x != MININT2)
		{
			points[i].x += xoff;
			points[i].y += yoff;
		}
	}
}

OXTRectangle OXTU_compute_rect(int2 x1, int2 y1, int2 x2, int2 y2)
{
	OXTRectangle drect;

	if (x1 < x2)
	{
		drect.x = x1;
		drect.width = x2 - x1 + 1;
	}
	else
	{
		drect.x = x2;
		drect.width = x1 - x2 + 1;
	}
	if (y1 < y2)
	{
		drect.y = y1;
		drect.height = y2 - y1 + 1;
	}
	else
	{
		drect.y = y2;
		drect.height = y1 - y2 + 1;
	}
	return drect;
}

OXTRectangle OXTU_center_rect(const OXTRectangle &one, const OXTRectangle &two)
{
	OXTRectangle drect;
	drect.x = one.x + ((one.width - two.width) >> 1);
	drect.y = one.y + ((one.height - two.height) >> 1);
	drect.width = two.width;
	drect.height = two.height;
	return drect;
}

OXTRectangle OXTU_bound_rect(const OXTRectangle &p_srect,
                           int2 p_x, int2 p_y, uint2 p_width, uint2 p_height)
{
	OXTRectangle drect = p_srect;
	if (drect.x + drect.width > p_x + p_width)
		drect.x = p_x + p_width - drect.width;
	if (drect.x < p_x)
		drect.x = p_x;
	if (drect.y + drect.height > p_y + p_height)
		drect.y = p_y + p_height - drect.height;
	if (drect.y < p_y)
		drect.y = p_y;
	return drect;
}

OXTRectangle OXTU_clip_rect(const OXTRectangle &p_srect,
                          int2 p_x, int2 p_y, uint2 p_width, uint2 p_height)
{
	OXTRectangle drect = p_srect;
	if (p_srect.x < p_x)
	{
		drect.x = p_x;
		if (p_x - p_srect.x > p_srect.width)
			drect.width = 0;
		else
			drect.width -= p_x - p_srect.x;
	}
	if (p_srect.x + p_srect.width > p_x + p_width)
	{
		if (p_srect.x > p_x + p_width)
			drect.width = 0;
		else
			drect.width = p_x + p_width - drect.x;
	}
	if (p_srect.y < p_y)
	{
		drect.y = p_y;
		if (p_y - p_srect.y > p_srect.height)
			drect.height = 0;
		else
			drect.height -= p_y - p_srect.y;
	}
	if (p_srect.y + p_srect.height > p_y + p_height)
	{
		if (p_srect.y > p_y + p_height)
			drect.height = 0;
		else
			drect.height = p_y + p_height - drect.y;
	}
	return drect;
}

OXTRectangle OXTU_intersect_rect(const OXTRectangle &one, const OXTRectangle &two)
{
	OXTRectangle drect;

	if (one . width == 0 || one . height == 0)
		return one;

	if (two . width == 0 || two . height == 0)
		return two;

	if (one.x > two.x)
		drect.x = one.x;
	else
		drect.x = two.x;
	if (one.y > two.y)
		drect.y = one.y;
	else
		drect.y = two.y;
	if (one.x + one.width > two.x + two.width)
		if (two.x + two.width < drect.x)
			drect.width = 0;
		else
			drect.width = two.x + two.width - drect.x;
	else
		if (one.x + one.width < drect.x)
			drect.width = 0;
		else
			drect.width = one.x + one.width - drect.x;
	if (one.y + one.height > two.y + two.height)
		if (two.y + two.height < drect.y)
			drect.height = 0;
		else
			drect.height = two.y + two.height - drect.y;
	else
		if (one.y + one.height < drect.y)
			drect.height = 0;
		else
			drect.height = one.y + one.height - drect.y;
	return drect;
}

OXTRectangle OXTU_union_rect(const OXTRectangle &one, const OXTRectangle &two)
{
	OXTRectangle drect;
	int2 lrx, lry;

	if (one . width == 0 || one . height == 0)
		return two;
	else if (two . width == 0 || two . height == 0)
		return one;

	if (one.x + one.width > two.x + two.width)
		lrx = one.x + one.width;
	else
		lrx = two.x + two.width;
	if (one.y + one.height > two.y + two.height)
		lry = one.y + one.height;
	else
		lry = two.y + two.height;
	if (one.x < two.x)
		drect.x = one.x;
	else
		drect.x = two.x;
	if (one.y < two.y)
		drect.y = one.y;
	else
		drect.y = two.y;
	drect.width = lrx - drect.x;
	drect.height = lry - drect.y;
	return drect;
}

OXTRectangle OXTU_subtract_rect(const OXTRectangle &one, const OXTRectangle &two)
{
	OXTRectangle drect = one;
	if (one.x == two.x && one.width == two.width)
		if (one.y > two.y)
		{
			uint2 overlap = two.y + two.height - one.y;
			drect.height -= overlap;
			drect.y += overlap;
		}
		else
			drect.height -= one.y + one.height - two.y;
	else
		if (one.y == two.y && one.height == two.height)
        {
			if (one.x > two.x)
			{
				uint2 overlap = two.x + two.width - one.x;
				drect.width -= overlap;
				drect.x += overlap;
			}
			else
				drect.width -= one.x + one.width - two.x;
        }
	return drect;
}

OXTRectangle OXTU_reduce_rect(const OXTRectangle &srect, int2 amount)
{
	OXTRectangle drect;
	drect.x = srect.x + amount;
	drect.y = srect.y + amount;
	if (amount * 2 > srect.width)
		drect.width = 0;
	else
		drect.width = srect.width - amount * 2;
	if (amount * 2 > srect.height)
		drect.height = 0;
	else
		drect.height = srect.height - amount * 2;
	return drect;
}

OXTRectangle OXTU_scale_rect(const OXTRectangle &srect, int2 factor)
{
	OXTRectangle drect;
	if (factor < 0)
	{
		factor = -factor;
		drect.x = srect.x / factor;
		drect.y = srect.y / factor;
		drect.width = srect.width / factor;
		drect.height = srect.height / factor;
	}
	else
	{
		drect.x = srect.x * factor;
		drect.y = srect.y * factor;
		drect.width = srect.width * factor;
		drect.height = srect.height * factor;
	}
	return drect;
}

OXTRectangle OXTU_offset_rect(const OXTRectangle& r, int2 ox, int2 oy)
{
	OXTRectangle nr;
	nr . x = r . x + ox;
	nr . y = r . y + oy;
	nr . width = r . width;
	nr . height = r . height;
	return nr;
}

void OXTU_getshift(uint4 mask, uint2 &shift, uint2 &outmask)
{
	shift = 0;
	while (shift < 32 && !(mask & 1))
	{
		mask >>= 1;
		shift++;
	}
	uint2 i = shift;
	uint2 j = 0;
	while (i < 32 && mask & 1)
	{
		mask >>= 1;
		i++;
		j++;
	}
	outmask = j;
}

//
//bool OXTU_path2std(OXTStringRef p_path, OXTStringRef& r_stdpath)
//{
//	uindex_t t_length = OXTStringGetLength(p_path);
//	if (t_length == 0)
//		return OXTStringCopy(p_path, r_stdpath);
//
//	OXTAutoNativeCharArray t_path;
//	if (!t_path.New(t_length))
//		return false;
//
//	const char_t *t_src = OXTStringGetNativeCharPtr(p_path);
//	char_t *t_dst = t_path.Chars();
//
//	for (uindex_t i = 0; i < t_length; i++)
//	{
//#ifdef _MACOSX
//		if (t_src[i] == '/')
//			t_dst[i] = ':';
//		else if (t_src[i] == ':')
//			t_dst[i] = '/';
//		else
//			t_dst[i] = t_src[i];
//#else
//		if (t_src[i] == '/')
//			t_dst[i] = '\\';
//		else if (t_src[i] == '\\')
//			t_dst[i] = '/';
//		else
//			t_dst[i] = t_src[i];
//#endif
//	}
//
//	return t_path.CreateStringAndRelease(r_stdpath);
//}
//
//void OXTU_path2std(char *dptr)
//{
//	if (dptr == NULL || !*dptr)
//		return;
//	do
//	{
//#ifdef _MACOSX
//		if (*dptr == '/')
//			*dptr = ':';
//		else if (*dptr == ':')
//			*dptr = '/';
//#else
//		if (*dptr == '/')
//			*dptr = '\\';
//		else if (*dptr == '\\')
//			*dptr = '/';
//#endif
//	}
//	while (*++dptr);
//}

bool OXTFiltersBase64Encode(OXTDataRef p_src, OXTStringRef& r_dst);

void OXTU_base64encode(OXTDataRef in, OXTStringRef &out)
{
	if (!OXTFiltersBase64Encode(in, out))
		OXTNoMemoryTellScript();
}

bool OXTFiltersBase64Decode(OXTStringRef p_src, OXTDataRef& r_dst);

void OXTU_base64decode(OXTStringRef in, OXTDataRef &out)
{
	if (!OXTFiltersBase64Decode(in, out))
		OXTOrTellIfNoMemory(false);
}

// SN-2014-12-02": [[ Bug 14015 ]] The fix should only affect the URLs explicitely encoded as UTF-8
bool OXTU_urlencode(OXTStringRef p_url, bool p_use_utf8, OXTStringRef &r_encoded)
{
	return OXTFiltersUrlEncode(p_url, p_use_utf8, r_encoded);
}

// MW-2013-06-25: [[ Bug 10983 ]] This function returns true if the given string
//   could be a url. It checks for strings of the form:
//     <letter> (<letter> | <digit> | '+' | '.' | '-')+ ':' <char>+
// MW-2013-07-01: [[ Bug 10975 ]] Update to a OXTU_* utility function.
bool OXTU_couldbeurl(OXTStringRef p_potential_url)
{
    OXTAutoStringRefAsCString t_potential_url;
    if (!t_potential_url.Lock(p_potential_url))
        return false;
    const auto&& t_url = t_potential_url.Span();

	// If the first char isn't a letter, then we are done.
	if (t_url.empty() || !isalpha(t_url[0]))
		return false;

    auto t_is_scheme_char = [](const char p_char) {
        return (isalpha(p_char) || isdigit(p_char) ||
                p_char == '+' || p_char == '.' || p_char == '-');
    };
    auto t_colon =
        std::find_if_not(t_url.begin(), t_url.end(), t_is_scheme_char);

    /* If no scheme name or non-scheme characters were found, this
     * could still be a URL. */
    if (t_colon == t_url.end())
        return true;
    /* If there was a non-scheme character, this can't be a URL */
    if (*t_colon != ':')
        return false;
    /* If the scheme name is < 2 characters, or there is nothing after
       the scheme, this can't be a URL. */
    if (t_url.end() - t_colon <= 1 || t_colon - t_url.begin() <= 1)
        return false;

    return true;
}

////////////////////////////////////////////////////////////////////////////////

struct Language2Charset
{
	OXTNameRef* langname;
	Lang_charset charset;
};

static Language2Charset langtocharsets[] = {
	{ &OXTN_ansi, LCH_ENGLISH},
	{ &OXTN_arabic, LCH_ARABIC },
	{ &OXTN_bulgarian, LCH_BULGARIAN },
	{ &OXTN_chinese, LCH_CHINESE},
	{ &OXTN_english, LCH_ENGLISH},
	{ &OXTN_greek, LCH_GREEK },
	{ &OXTN_hebrew, LCH_HEBREW},
	{ &OXTN_japanese, LCH_JAPANESE },
	{ &OXTN_korean, LCH_KOREAN},
	{ &OXTN_lithuanian, LCH_LITHUANIAN },
	{ &OXTN_polish, LCH_POLISH},
	{ &OXTN_roman, LCH_ROMAN },
	{ &OXTN_russian, LCH_RUSSIAN },
	{ &OXTN_simple_chinese, LCH_SIMPLE_CHINESE},
	{ &OXTN_thai, LCH_THAI},
	{ &OXTN_turkish, LCH_TURKISH },
	{ &OXTN_ukrainian, LCH_UKRAINIAN},
	{ &OXTN_unicode, LCH_UNICODE},
	{ &OXTN_utf8, LCH_UTF8},
	{ &OXTN_vietnamese, LCH_VIETNAMESE },
	{ &OXTN_w_char, LCH_UNICODE},
	{ &OXTN_asterisk_char, LCH_ENGLISH }
};

OXTNameRef OXTU_charsettolanguage(uint1 charset)
{
	uint2 i;
	for (i = 0; i < ELEMENTS(langtocharsets); i++)
		if (langtocharsets[i].charset == charset)
			return *langtocharsets[i].langname;
	return kOXTEmptyName;
}

uint1 OXTU_languagetocharset(OXTNameRef p_language)
{
	for (uinteger_t i = 0; i < ELEMENTS(langtocharsets); i++)
		if (OXTNameIsEqualToCaseless(p_language, *langtocharsets[i].langname))
			return langtocharsets[i].charset;

	return 0;
}

/* LEGACY */ uint1 OXTU_languagetocharset(OXTStringRef langname)
{
	// (Theirs are all there: what is none yet is none of them)
	OXTNameRef t_langname = OXTNameLookupCaseless(langname);
	return t_langname != nil ? OXTU_languagetocharset(t_langname) : 0;
}

//////////

struct  CharSet2WinCharset
{
	int1 charset;
	uint1 wincharset;
};

static CharSet2WinCharset charset2wincharsets[] = {
            { LCH_ENGLISH, 0},
            { LCH_ENGLISH, 1},
            { LCH_JAPANESE, 128 },
            { LCH_CHINESE, 136},
            { LCH_ARABIC, 178},
            { LCH_ARABIC, 179},
            { LCH_ARABIC, 180},
            { LCH_HEBREW, 177},
            { LCH_HEBREW, 181},
            { LCH_GREEK, 161},
            { LCH_KOREAN, 129},
            { LCH_THAI,	222},
            {LCH_RUSSIAN, 204},
            { LCH_SIMPLE_CHINESE, 134}
        };


uint1 OXTU_wincharsettocharset(uint2 wincharset)
{
	uint2 i;
	for (i = 0; i < ELEMENTS(charset2wincharsets); i++)
		if (charset2wincharsets[i].wincharset == wincharset)
			return charset2wincharsets[i].charset;
	return 0;
}

// MW-2005-02-08: New implementation of multibytetounicode
// MW-2006-04-13: Bad me - sign extending p_mbstring in an inappropriate manner caused a little problem!
void OXTU_multibytetounicode(const char *p_mbstring, uint4 p_mblength,
                            char *p_buffer, uint4 p_capacity, uint4& r_used, uint1 p_mbcharset)
{
	if (p_mbcharset == LCH_UTF8)
		r_used = UTF8ToUnicode(p_mbstring, p_mblength, (uint2 *)p_buffer, p_capacity);
	else
        r_used = OXTsystem ->TextConvert((const void*)p_mbstring, p_mblength, (void*)p_buffer, p_capacity, p_mbcharset, LCH_UNICODE);
}

// MW-2005-02-08: New implementation of unicodetomultibyte
void OXTU_unicodetomultibyte(const char *p_ucstring, uint4 p_uclength,
                            char *p_buffer, uint4 p_capacity, uint4& r_used, uint1 p_mbcharset)
{
	if (p_mbcharset == LCH_UTF8)
		r_used = UnicodeToUTF8((uint2 *)p_ucstring, p_uclength, p_buffer, p_capacity);
	else
        r_used = OXTsystem ->TextConvert((const void*)p_ucstring, p_uclength, (void*)p_buffer, p_capacity, LCH_UNICODE, p_mbcharset);
}

//////////

bool OXTU_multibytetounicode(OXTDataRef p_input, uinteger_t p_charset, OXTDataRef &r_output)
{
	OXTAutoArray<byte_t> t_buffer;
	uint4 t_mb_length, t_uc_length;
	const char *t_mb = (const char*)OXTDataGetBytePtr(p_input);
	t_mb_length = OXTDataGetLength(p_input);
	
	// How much storage is required for this conversion?
	OXTU_multibytetounicode(t_mb, t_mb_length, NULL, 0, t_uc_length, p_charset);
	if (!t_buffer.Resize(t_uc_length))
		return false;
	
	// Convert the data
	OXTU_multibytetounicode(t_mb, t_mb_length, (char*)t_buffer.Ptr(), t_uc_length, t_uc_length, p_charset);
	
	return OXTDataCreateWithBytes(t_buffer.Ptr(), t_uc_length, r_output);
}

bool OXTU_unicodetomultibyte(OXTDataRef p_input, uinteger_t p_charset, OXTDataRef &r_output)
{
	OXTAutoArray<byte_t> t_buffer;
	uint4 t_mb_length, t_uc_length;
	const char *t_uc = (const char*)OXTDataGetBytePtr(p_input);
	t_uc_length = OXTDataGetLength(p_input);
	
	// How much storage is required for this conversion?
	OXTU_unicodetomultibyte(t_uc, t_uc_length, NULL, 0, t_mb_length, p_charset);
	if (!t_buffer.Resize(t_mb_length))
		return false;
	
	// Convert the data
	OXTU_unicodetomultibyte(t_uc, t_uc_length, (char*)t_buffer.Ptr(), t_mb_length, t_mb_length, p_charset);
	
	return OXTDataCreateWithBytes(t_buffer.Ptr(), t_mb_length, r_output);
}

///////////////////////////////////////////////////////////////////////////////

bool OXTU_disjointrangeinclude(OXTInterval*& x_ranges, int& x_count, int p_from, int p_to)
{
	OXTInterval *t_new_ranges;
	if (!OXTMemoryNewArray(x_count + 1, t_new_ranges))
		return false;
	
	int t_new_count;
	t_new_count = 0;

	int t_range;
	t_range = 0;

	// Copy all source ranges completely before the new range
	while(t_range < x_count && (int64_t)x_ranges[t_range] . to + 1 < p_from)
		t_new_ranges[t_new_count++] = x_ranges[t_range++];

	int t_new_from;
	t_new_from = t_range < x_count ? OXTU_min(x_ranges[t_range] . from, p_from) : p_from;

	// MW-2010-10-18: [[ Bug 9102 ]] Make sure the range after the new one is included if they touch.
	// Iterate though the input while it overlaps the new range
	while(t_range < x_count && (int64_t)x_ranges[t_range] . from - 1 <= p_to)
		t_range++;

	int t_new_to;
	t_new_to = t_range > 0 ? OXTU_max(x_ranges[t_range - 1] . to, p_to) : p_to;

	t_new_ranges[t_new_count] . from = t_new_from;
	t_new_ranges[t_new_count] . to = t_new_to;
	t_new_count++;

	while(t_range < x_count)
		t_new_ranges[t_new_count++] = x_ranges[t_range++];

	if (x_ranges != NULL)
		free(x_ranges);

	x_ranges = t_new_ranges;
	x_count = t_new_count;

	return true;
}

bool OXTU_disjointrangecontains(OXTInterval* p_ranges, int p_count, int p_element)
{
	if (p_count == 0)
		return false;

	unsigned int t_low;
	t_low = 0;

	unsigned int t_high;
	t_high = p_count;

	while(t_low < t_high)
	{
		unsigned int t_mid;
		t_mid = t_low + (t_high - t_low) / 2;

		if (p_element < p_ranges[t_mid] . from)
			t_high = t_mid;
		else if (p_element > p_ranges[t_mid] . to)
			t_low = t_mid + 1;
		else
			return true;
	}

	return false;
}

///////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////////////

bool OXTString::split(char p_char, OXTString& r_head, OXTString& r_tail)
{
	const char *t_string;
	uint4 t_length;

	t_string = sptr;
	t_length = length;

	if (!OXTU_strchr(t_string, t_length, p_char, False))
	{		
		r_head = *this;
		r_tail . set(NULL, 0);
	}

	r_head . set(sptr, t_string - sptr);
	r_tail . set(t_string + 1, t_length);
	
	return true;
}

///////////////////////////////////////////////////////////////////////////////

OXTDictionary::OXTDictionary(void)
{
	m_nodes = NULL;
}

OXTDictionary::~OXTDictionary(void)
{
	while(m_nodes != NULL)
	{
		Node *t_next;
		t_next = m_nodes -> next;
		free(m_nodes -> buffer);
		delete m_nodes;
		m_nodes = t_next;
	}
}

void OXTDictionary::Set(uint4 p_id, OXTString p_value)
{
	Node *t_node;
	t_node = Find(p_id);
	if (t_node == NULL)
	{
		t_node = new (nothrow) Node;
		t_node -> next = m_nodes;
		t_node -> key = p_id;
		m_nodes = t_node;
	}
	else
		free(t_node -> buffer);

	t_node -> buffer = memdup(p_value . getstring(), p_value . getlength());
	t_node -> length = p_value . getlength();
	OXTMust(t_node -> buffer != nullptr || t_node -> length == 0);
}

bool OXTDictionary::Get(uint4 p_id, OXTString& r_value)
{
	Node *t_node;
	t_node = Find(p_id);
	if (t_node == NULL)
		return false;

	r_value . set((const char *)t_node -> buffer, t_node -> length);
	return true;
}

void OXTDictionary::Pickle(void*& r_buffer, uint4& r_length)
{
	uint4 t_size;
	t_size = 4 + 4 + 4;
	for(Node *t_node = m_nodes; t_node != NULL; t_node = t_node -> next)
		t_size += ((t_node -> length + 3) & ~3) + 8;

	// OXT-Beyond: made with calloc, since free is what takes it away
	//   (OXTDataCreateWithBytesAndRelease), and so that the bytes that fill an entry
	//   up are the same each time.
	char *t_buffer;
	t_buffer = (char *)calloc(1, t_size);
	OXTMust(t_buffer != nullptr);
	
	char *t_buffer_ptr;
	t_buffer_ptr = t_buffer;
	((uint4 *)t_buffer_ptr)[0] = OXTSwapInt32HostToNetwork(OXTFourCharCode("QDCT"));
	((uint4 *)t_buffer_ptr)[1] = OXTSwapInt32HostToNetwork(t_size);
	((uint4 *)t_buffer_ptr)[2] = 0;
	t_buffer_ptr += 12;

	for(Node *t_node = m_nodes; t_node != NULL; t_node = t_node -> next)
	{
		((uint4 *)t_buffer_ptr)[0] = OXTSwapInt32HostToNetwork(t_node -> key);
		((uint4 *)t_buffer_ptr)[1] = OXTSwapInt32HostToNetwork(t_node -> length);
		memcpy(t_buffer_ptr + 8, t_node -> buffer, t_node -> length);
		t_buffer_ptr += 8 + ((t_node -> length + 3) & ~3);
	}

	((uint4 *)t_buffer)[2] = OXTSwapInt32HostToNetwork(Checksum(t_buffer + 12, t_size - 12));

	r_buffer = t_buffer;
	r_length = t_size;
}

bool OXTDictionary::Unpickle(const void* p_buffer, uint4 p_length)
{
	if (p_length < 12)
		return false;

	const char *t_buffer;
	t_buffer = (const char *)p_buffer;

	uint4 t_header;
	t_header = OXTSwapInt32NetworkToHost(((uint4 *)t_buffer)[0]);

	uint4 t_size;
	t_size = OXTSwapInt32NetworkToHost(((uint4 *)t_buffer)[1]);

	uint4 t_checksum;
	t_checksum = OXTSwapInt32NetworkToHost(((uint4 *)t_buffer)[2]);

	if (t_header != OXTFourCharCode("QDCT"))
		return false;

	if (t_size != p_length)
		return false;

	t_buffer += 12;
	t_size -= 12;

	if (t_checksum != Checksum(t_buffer, t_size))
		return false;

	while(t_size != 0)
	{
		// OXT-Beyond: (data that ends in the middle of an entry)
		if (t_size < 8)
			return false;

		uint4 t_node_key;
		t_node_key = OXTSwapInt32NetworkToHost(((uint4 *)t_buffer)[0]);

		uint4 t_node_size;
		t_node_size = OXTSwapInt32NetworkToHost(((uint4 *)t_buffer)[1]);

		t_buffer += 8;
		t_size -= 8;

		if (t_size < t_node_size || t_size < ((t_node_size + 3) & ~3))
			return false;
		
		Set(t_node_key, OXTString(t_buffer, t_node_size));

		t_buffer += (t_node_size + 3) & ~3;
		t_size -= (t_node_size + 3) & ~3;
	}

	return true;
}

OXTDictionary::Node *OXTDictionary::Find(uint4 p_id)
{
	for(Node *t_node = m_nodes; t_node != NULL; t_node = t_node -> next)
		if (t_node -> key == p_id)
			return t_node;
	return NULL;
}

uint32_t OXTDictionary::Checksum(const void *p_data, uint32_t p_length)
{
	uint32_t t_a, t_b;
	t_a = 1;
	t_b = 0;
	
	uint8_t *t_data;
	t_data = (uint8_t *)p_data;
	
	for(uint32_t t_i = 0; t_i < p_length; t_i++, t_data++)
	{
		t_a += *t_data;
		t_b += t_a;
		
		if (t_a > 0xFFFFFF00)
			t_a %= 65521;
		
		if (t_b > 0xFFFFFF00)
			t_b %= 65521;
	}

	return (((t_b % 65521) << 16) | (t_a % 65521));
}

///////////////////////////////////////////////////////////////////////////////

static void
OXTU_path_compute_split_unix(OXTStringRef p_path,
                            uindex_t p_split_at,
                            uindex_t& x_dir_end,
                            uindex_t& x_base_start)

{
    if (OXTStringGetLength(p_path) > 0 &&
        OXTStringGetCharAtIndex(p_path, 0) == '/')
    {
        if (p_split_at == 0)
        {
            /* Make sure dir is / and base is everything after */
            x_dir_end = 1;
        }
    }
    else
    {
        if (p_split_at == 0)
        {
            x_dir_end = 0;
            x_base_start = 0;
        }
    }

    /* Trim any trailing slashes, down to one in the first position */
    while(x_dir_end > 1 &&
          OXTStringGetCharAtIndex(p_path, x_dir_end - 1) == '/')
    {
        x_dir_end -= 1;
    }
}

static void
OXTU_path_compute_split_win32(OXTStringRef p_path,
                             uindex_t p_split_at,
                             uindex_t& x_dir_end,
                             uindex_t& x_base_start)
{
   if (OXTStringBeginsWithCString(p_path,
                                 (const char_t *)"//",
                                 kOXTStringOptionCompareExact))
    {
        /* UNC */
        
        uindex_t t_end_of_share = 0;
        uindex_t t_end_of_folder = 0;
        if (OXTStringFirstIndexOfChar(p_path,
                                     '/',
                                     2,
                                     kOXTStringOptionCompareExact,
                                     t_end_of_share))
        {
            if (!OXTStringFirstIndexOfChar(p_path,
                                          '/',
                                          t_end_of_share + 1,
                                          kOXTStringOptionCompareExact,
                                          t_end_of_folder))
            {
                t_end_of_folder = UINDEX_MAX;
            }
        }
        else
        {
            t_end_of_folder = UINDEX_MAX;
        }
        
        if (t_end_of_folder >= p_split_at)
        {
            x_dir_end = t_end_of_folder;
            if (t_end_of_folder != UINDEX_MAX)
            {
                x_base_start = t_end_of_folder + 1;
            }
            else
            {
                x_base_start = UINDEX_MAX;
            }
        }
        
        /* Trim any slashes down to the end of the UNC folder component */
        while(x_dir_end > t_end_of_folder &&
              OXTStringGetCharAtIndex(p_path, x_dir_end - 1) == '/')
        {
            x_dir_end -= 1;
        }
    }
    else if (OXTStringGetLength(p_path) > 1 &&
             OXTStringGetCharAtIndex(p_path, 1) == ':')
    {
        /* DRIVE */
    
        if (OXTStringGetLength(p_path) > 2 &&
            OXTStringGetCharAtIndex(p_path, 2) == '/')
        {
            /* DRIVE:/ (absolute) */
        
            if (p_split_at == 2)
            {
                /* Make sure we include the / after the drive in the dir */
                x_dir_end = p_split_at + 1;
            }
        }
        else
        {
            /* DRIVE: (DRIVE relative) */
        
            if (p_split_at == 0)
            {
                /* Make sure dir is DRIVE: and base is everything after */
                x_dir_end = 2;
                x_base_start = 2;
            }
        }
        
        /* Trim any trailing slashes, down to one in the third position */
        while(x_dir_end > 3 &&
              OXTStringGetCharAtIndex(p_path, x_dir_end - 1) == '/')
        {
            x_dir_end -= 1;
        }
    }
    else
    {
        OXTU_path_compute_split_unix(p_path,
                                    p_split_at,
                                    x_dir_end,
                                    x_base_start);
    }
}

static bool
OXTU_path_split(OXTStringRef p_path,
               OXTStringRef* r_dir,
               OXTStringRef* r_base,
               bool p_win32)
{
    uindex_t t_split_at = 0;
    if (!OXTStringLastIndexOfChar(p_path,
                                 '/',
                                 UINDEX_MAX,
                                 kOXTStringOptionCompareExact,
                                 t_split_at))
    {
        t_split_at = 0;
    }
    
    uindex_t t_dir_end = t_split_at;
    uindex_t t_base_start = t_split_at + 1;

    if (p_win32)
    {
        OXTU_path_compute_split_win32(p_path,
                                     t_split_at,
                                     t_dir_end,
                                     t_base_start);
    }
    else
    {
        OXTU_path_compute_split_unix(p_path,
                                    t_split_at,
                                    t_dir_end,
                                    t_base_start);
    }

    if (r_dir != nullptr)
    {
        if (!OXTStringCopySubstring(p_path,
                                   OXTRangeMakeMinMax(0, t_dir_end),
                                   *r_dir))
        {
            return false;
        }
    }
    
    if (r_base != nullptr)
    {
        if (!OXTStringCopySubstring(p_path,
                                   OXTRangeMakeMinMax(t_base_start, UINDEX_MAX),
                                   *r_base))
        {
            return false;
        }
    }
    
    return true;
}

bool OXTU_path_split(OXTStringRef p_path,
                    OXTStringRef* r_dir,
                    OXTStringRef* r_base)
{
#ifdef __WINDOWS__
    return OXTU_path_split(p_path, r_dir, r_base, true);
#else
    return OXTU_path_split(p_path, r_dir, r_base, false);
#endif
}

bool OXTU_path_split_unix(OXTStringRef p_path,
                         OXTStringRef* r_dir,
                         OXTStringRef* r_base)
{
    return OXTU_path_split(p_path, r_dir, r_base, false);
}

bool OXTU_path_split_win32(OXTStringRef p_path,
                          OXTStringRef* r_dir,
                          OXTStringRef* r_base)
{
    return OXTU_path_split(p_path, r_dir, r_base, true);
}

///////////////////////////////////////////////////////////////////////////////

bool
OXTU_is_token(OXTStringRef p_string)
{
	OXTScriptPoint sp(p_string);

	OXTErrorsLocked t_locked;
	Parse_stat ps = sp.nexttoken();

	if (ps == PS_ERROR || ps == PS_EOF)
	{
		return false;
	}

	/* Check that token is located at start of query string */
	if (sp.getindex() != 0)
	{
		return false;
	}

	/* Check that token spans full length of query string */
	if (OXTStringGetLength(p_string) != OXTStringGetLength(sp.gettoken_stringref()))
	{
		return false;
	}

	return true;
}

///////////////////////////////////////////////////////////////////////////////

// Color conversion utilities

bool OXTU_format_color(const OXTColor p_color, OXTStringRef& r_string)
{
    return OXTStringFormat(r_string, "%d,%d,%d", p_color.red >> 8, p_color.green >> 8, p_color.blue >> 8);
}
