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

#ifndef __OXTUTILITY_H
#define __OXTUTILITY_H

#include <ctype.h>
#include <string.h>

#include "foundation-unicode.h"
#include "typedefs.h"


////////////////////////////////////////////////////////////////////////////////

void *memdup(const void *p_src, unsigned int p_src_length);

Boolean strequal(const char *one, const char *two);
Boolean strnequal(const char *one, const char *two, size_t n);
char *strclone(const char *one);
char *strclone(const char *one, uint4 length);

int4 OXTU_strcasecmp(const char *a, const char *b);
int4 OXTU_strncasecmp(const char *one, const char *two, size_t n);
Boolean OXTU_strchr(const char *&sptr, uint4 &l, char target, Boolean isunicode);

////////////////////////////////////////////////////////////////////////////////

inline char *OXTU_empty()
{
	return strclone("");
}

inline void OXTU_skip_spaces(OXTStringRef p_input, uindex_t& x_offset)
{
    while (OXTUnicodeIsWhitespace(OXTStringGetCharAtIndex(p_input, x_offset)))
        x_offset++;
}

inline void OXTU_skip_spaces(const char *&sptr, uint4 &l)
{
	while (l && isspace((uint1)*sptr))
	{
		sptr++;
		l--;
	}
}

inline Boolean OXTU_comparechar(const char *sptr, char target, Boolean isunicode)
{
	if (isunicode)
	{
		uint2 *uchar = (uint2 *)sptr;
		return *uchar == (uint2)target;
	}
	else
		return *sptr == target;
}

inline uint1 OXTU_charsize(Boolean isunicode)
{
	return isunicode ? 2 : 1;
}

////////////////////////////////////////////////////////////////////////////////

class OXTString
{
protected:
	const char *sptr;
	uint4 length;
	
public:
	OXTString(void)
	{
			sptr = NULL;
			length = 0;
	}
	
	OXTString(const char *s, uint4 l)
	{
		sptr = s;
		length = l;
	}
	
	OXTString(const char *s);
	
	~OXTString(void)
	{
	}
	
	void set(const char *s, uint4 l)
	{
		sptr = s;
		length = l;
	}
	
	void setstring(const char *s)
	{
		sptr = s;
	}
	
	void setlength(uint4 l)
	{
		length = l;
	}
	
	void get(const char *&s, uint4 &l)
	{
		sptr = s;
		length = l;
	}
	
	const char *getstring() const
	{
		return sptr;
	}
	
	uint4 getlength() const
	{
		return length;
	}
	
	char *clone() const;
	
	// Split this OXTString into two at the given character.
	// Returns true if a split is found, otherwise r_head is equal to
	// this and r_tail is empty.
	bool split(char p_char, OXTString& r_head, OXTString& r_tail);
	
	Boolean operator=(const char *s);

	Boolean operator=(const OXTString &s)
	{
		sptr = s.sptr;
		length = s.length;
		return True;
	}
	
	Boolean operator==(const OXTString &two) const;
	Boolean operator!=(const OXTString &two) const;
};

// The lines of a text, in an array that is made anew
void OXTU_break_string(const OXTString &s, OXTString *&ptrs, uint2 &nptrs, Boolean isunicode = False);

////////////////////////////////////////////////////////////////////////////////

#ifndef _DEBUG_MEMORY
// Makes an array (new[]) of nsize elements out of one of osize, or out of none. Without memory
// for it the program ends (OXTMust): what can get large is for OXTU_tryrealloc.
void OXTU_realloc(char **data, uint4 osize, uint4 nsize, uint4 csize);
#endif
// The same, but false if there is no memory for it: then the old array is still there
bool OXTU_tryrealloc(char **data, uint4 osize, uint4 nsize, uint4 csize);

// The system's isnan and isfinite, which are macros in the headers of some
bool OXTS_isnan(double p_number);
bool OXTS_isfinite(double p_number);

////////////////////////////////////////////////////////////////////////////////

// The number that four letters make, the first of them the highest byte
constexpr uint4 OXTFourCharCode(const char (&p_letters)[5])
{
	return uint4(uint8_t(p_letters[0])) << 24 | uint4(uint8_t(p_letters[1])) << 16 |
		uint4(uint8_t(p_letters[2])) << 8 | uint4(uint8_t(p_letters[3]));
}

struct OXTDictionary
{
public:
	OXTDictionary(void);
	~OXTDictionary(void);

	void Set(uint4 p_id, OXTString p_value);
	bool Get(uint4 p_id, OXTString& r_value);

	bool Unpickle(const void *p_buffer, uint4 p_length);
	void Pickle(void*& r_buffer, uint4& r_length);

private:
	struct Node
	{
		Node *next;
		uint4 key;
		void *buffer;
		uint4 length;
	};

	Node *Find(uint4 p_id);
	uint32_t Checksum(const void *p_data, uint32_t p_length);

	Node *m_nodes;
};

inline uint4 OXTU_abs(int4 source)
{
	return uint4(source > 0 ? source : -source);
}

inline int4 OXTU_min(int4 one, int4 two) {return one > two ? two : one;}
inline uint4 OXTU_min(uint4 one, uint4 two) {return one > two ? two : one;}

inline int4 OXTU_max(int4 one, int4 two) {return one > two ? one : two;}
inline uint4 OXTU_max(uint4 one, uint4 two) {return one > two ? one : two;}

inline float32_t OXTU_max(float32_t one, float32_t two) {return one > two ? one : two;}
inline float32_t OXTU_min(float32_t one, float32_t two) {return one > two ? two : one;}

inline float64_t OXTU_max(float64_t one, float64_t two) {return one > two ? one : two;}
inline float64_t OXTU_min(float64_t one, float64_t two) {return one > two ? two : one;}

inline real8 OXTU_fmin(real8 one, real8 two)
{
	return one > two ? two : one;
}

inline real8 OXTU_fmax(real8 one, real8 two)
{
	return one > two ? one : two;
}

// The numbers in stack files and most others have their highest byte first. These turn one
// that was read into one of the processor's, or the other way round.
inline uint4 swap_uint4(uint4 *dest)
{
	return *dest = OXTSwapIntBigToHost(*dest);
}

inline int4 swap_int4(int4 *dest)
{
	return *dest = OXTSwapIntBigToHost(*dest);
}

inline uint2 swap_uint2(uint2 *dest)
{
	return *dest = OXTSwapIntBigToHost(*dest);
}

inline int2 swap_int2(int2 *dest)
{
	return *dest = OXTSwapIntBigToHost(*dest);
}

inline int2 swap_int2(int2 x)
{
	return OXTSwapIntBigToHost(x);
}

inline int2 swap_int2(uint2 x)
{
	return int2(OXTSwapIntBigToHost(x));
}

#endif
