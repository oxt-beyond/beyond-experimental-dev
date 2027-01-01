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
   Seth Morrow (2026), Tom Perry (2026) and Emily-Elizabeth Howard (2026);
   its Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "util.h"

#include "colornames.h"

////////////////////////////////////////////////////////////////////////////////

typedef struct
{
	uint1 red;
	uint1 green;
	uint1 blue;
}
SCCLUT;

static const SCCLUT sccolors[] =
    {
        {255,255,255}, {255,255,204}, {255,255,153}, {255,255,102},
        {255,255,51}, {255,255,0}, {255,204,255}, {255,204,204},
        {255,204,153}, {255,204,102}, {255,204,51}, {255,204,0},
        {255,153,255}, {255,153,204}, {255,153,153}, {255,153,102},
        {255,153,51}, {255,153,0}, {255,102,255}, {255,102,204},
        {255,102,153}, {255,102,102}, {255,102,51}, {255,102,0},
        {255,51,255}, {255,51,204}, {255,51,153}, {255,51,102}, {255,51,51},
        {255,51,0}, {255,0,255}, {255,0,204}, {255,0,153}, {255,0,102},
        {255,0,51}, {255,0,0}, {204,255,255}, {204,255,204}, {204,255,153},
        {204,255,102}, {204,255,51}, {204,255,0}, {204,204,255},
        {204,204,204}, {204,204,153}, {204,204,102}, {204,204,51},
        {204,204,0}, {204,153,255}, {204,153,204}, {204,153,153},
        {204,153,102}, {204,153,51}, {204,153,0}, {204,102,255},
        {204,102,204}, {204,102,153}, {204,102,102}, {204,102,51},
        {204,102,0}, {204,51,255}, {204,51,204}, {204,51,153}, {204,51,102},
        {204,51,51}, {204,51,0}, {204,0,255}, {204,0,204}, {204,0,153},
        {204,0,102}, {204,0,51}, {204,0,0}, {153,255,255}, {153,255,204},
        {153,255,153}, {153,255,102}, {153,255,51}, {153,255,0},
        {153,204,255}, {153,204,204}, {153,204,153}, {153,204,102},
        {153,204,51}, {153,204,0}, {153,153,255}, {153,153,204},
        {153,153,153}, {153,153,102}, {153,153,51}, {153,153,0},
        {153,102,255}, {153,102,204}, {153,102,153}, {153,102,102},
        {153,102,51}, {153,102,0}, {153,51,255}, {153,51,204}, {153,51,153},
        {153,51,102}, {153,51,51}, {153,51,0}, {153,0,255}, {153,0,204},
        {153,0,153}, {153,0,102}, {153,0,51}, {153,0,0}, {102,255,255},
        {102,255,204}, {102,255,153}, {102,255,102}, {102,255,51},
        {102,255,0}, {102,204,255}, {102,204,204}, {102,204,153},
        {102,204,102}, {102,204,51}, {102,204,0}, {102,153,255},
        {102,153,204}, {102,153,153}, {102,153,102}, {102,153,51},
        {102,153,0}, {102,102,255}, {102,102,204}, {102,102,153},
        {102,102,102}, {102,102,51}, {102,102,0}, {102,51,255},
        {102,51,204}, {102,51,153}, {102,51,102}, {102,51,51}, {102,51,0},
        {102,0,255}, {102,0,204}, {102,0,153}, {102,0,102}, {102,0,51},
        {102,0,0}, {51,255,255}, {51,255,204}, {51,255,153}, {51,255,102},
        {51,255,51}, {51,255,0}, {51,204,255}, {51,204,204}, {51,204,153},
        {51,204,102}, {51,204,51}, {51,204,0}, {51,153,255}, {51,153,204},
        {51,153,153}, {51,153,102}, {51,153,51}, {51,153,0}, {51,102,255},
        {51,102,204}, {51,102,153}, {51,102,102}, {51,102,51}, {51,102,0},
        {51,51,255}, {51,51,204}, {51,51,153}, {51,51,102}, {51,51,51},
        {51,51,0}, {51,0,255}, {51,0,204}, {51,0,153}, {51,0,102},
        {51,0,51}, {51,0,0}, {0,255,255}, {0,255,204}, {0,255,153},
        {0,255,102}, {0,255,51}, {0,255,0}, {0,204,255}, {0,204,204},
        {0,204,153}, {0,204,102}, {0,204,51}, {0,204,0}, {0,153,255},
        {0,153,204}, {0,153,153}, {0,153,102}, {0,153,51}, {0,153,0},
        {0,102,255}, {0,102,204}, {0,102,153}, {0,102,102}, {0,102,51},
        {0,102,0}, {0,51,255}, {0,51,204}, {0,51,153}, {0,51,102},
        {0,51,51}, {0,51,0}, {0,0,255}, {0,0,204}, {0,0,153}, {0,0,102},
        {0,0,51}, {238,0,0}, {221,0,0}, {187,0,0}, {170,0,0}, {136,0,0},
        {119,0,0}, {85,0,0}, {68,0,0}, {34,0,0}, {17,0,0}, {0,238,0},
        {0,221,0}, {0,187,0}, {0,170,0}, {0,136,0}, {0,119,0}, {0,85,0},
        {0,68,0}, {0,34,0}, {0,17,0}, {0,0,238}, {0,0,221}, {0,0,187},
        {0,0,170}, {0,0,136}, {0,0,119}, {0,0,85}, {0,0,68}, {0,0,34},
        {0,0,17}, {238,238,238}, {221,221,221}, {187,187,187},
        {170,170,170}, {136,136,136}, {119,119,119}, {85,85,85}, {68,68,68},
        {34,34,34}, {17,17,17}, {0,0,0}
    };

#include "rgb.cpp"

Boolean OXTColorLookup(OXTStringRef s, OXTColor *color)
{
	OXTAutoStringRefAsCString t_cstring;
	if (!t_cstring.Lock(s))
		return false;

    uint4 slength = OXTCStringLength(*t_cstring);
    OXTAutoPointer<char[]> startptr = new (nothrow) char[slength + 1];
    if (*startptr == nullptr)
        return false;

    OXTU_lower(*startptr, *t_cstring);

    (*startptr)[slength] = '\0';

    char* sptr = *startptr;

	if (*sptr == '#')
	{
		uint2 r, g, b;
		sptr++;
		slength--;
		if (slength != 3 && slength != 6 && slength != 9 && slength != 12)
			return False;
		slength /= 3;
		g = b = 0;
		do
		{
			r = g;
			g = b;
			b = 0;
			int4 i;
			for (i = slength ; --i >= 0 ; )
			{
				char c = *sptr++;
				b <<= 4;
				if (c >= '0' && c <= '9')
					b |= c - '0';
				else
					if (c >= 'a' && c <= 'f')
						b |= c - ('a' - 10);
					else
						return False;
			}
		}
		while (*sptr != '\0');
		int4 goodbits = slength << 2;
		int4 shiftbits = 16 - goodbits;
		color->red = color->blue = color->green = 0;
		while (shiftbits > -goodbits)
		{
			if (shiftbits < 0)
			{
				color->red |= r >> -shiftbits;
				color->green |= g >> -shiftbits;
				color->blue |= b >> -shiftbits;
			}
			else
			{
				color->red |= r << shiftbits;
				color->green |= g << shiftbits;
				color->blue |= b << shiftbits;
			}
			shiftbits -= goodbits;
		}
		return True;
	}
	// OXT-Beyond: the spaces are taken out in one pass. (Each of them moved all that
	// was behind it, so a long text took minutes to be no color.)
	char *tptr = sptr;
	for (const char *t_from = sptr; *t_from != '\0'; t_from++)
		if (!isspace((uint1)*t_from))
			*tptr++ = *t_from;
	*tptr = '\0';
	uint2 high = ELEMENTS(color_table);
	uint2 low = 0;
	int2 cond;
	while (low < high)
	{
		uint2 mid = low + ((high - low) >> 1);
		uint4 length = OXTU_min(slength, OXTCStringLength(color_table[mid].token)) + 1;
		if ((cond = OXTU_strncasecmp(sptr, color_table[mid].token, length)) < 0)
			high = mid;
		else
			if (cond > 0)
				low = mid + 1;
			else
			{
				color->red = (color_table[mid].red << 8) + color_table[mid].red;
				color->green = (color_table[mid].green << 8) + color_table[mid].green;
				color->blue = (color_table[mid].blue << 8) + color_table[mid].blue;
				return True;
			}
	}
	return False;
}

Boolean OXTColorParse(OXTStringRef s, OXTColor& color, OXTStringRef *cname)
{
	if (cname != nil)
	{
		OXTValueRelease(*cname);
		*cname = nil;
	}
	
	int2 i1, i2, i3;
    Boolean done;
	OXTAutoStringRefAsCString t_cstring;
	if (!t_cstring.Lock(s))
		return false;
	const char *sptr = *t_cstring;
    uint4 l = OXTCStringLength(sptr);
	
	// check for numeric first argument
	i1 = OXTU_strtol(sptr, l, ',', done);
	if (!done)
	{
        // not numeric, check against the colornames	
		if (OXTColorLookup(s, &color))
        {
			if (cname)
				*cname = OXTValueRetain(s);
			return True;
		}
		return False;
	}
	// check for a numeric second argument (Green value)
	i2 = OXTU_strtol(sptr, l, ',', done);
	if (!done)
	{
		// MDW-2013-06-12: [[ Bug 10950 ]] non-numeric second argument present
		if (l != 0)
			return False;
		// only a single integer as the color specification,
		// restrict it to 0-255 and get values from sccolors array
		i1 = OXTU_max(1, OXTU_min(i1, 256)) - 1;
		i3 = sccolors[i1].blue;
		i2 = sccolors[i1].green;
		i1 = sccolors[i1].red;
	}
	else
	{
		// check for a numeric third argument (Blue value)
		i3 = OXTU_strtol(sptr, l, ',', done);
		// MDW-2013-06-12: [[ Bug 10950 ]] third argument not present or not numeric
		// or fourth argument present
		if (!done || (l != 0))
			return False;
	}
	// (The same byte twice. Any number can be given, of which the last bits are taken)
	color.red = (uint2)((uint4)i1 * 257);
	color.green = (uint2)((uint4)i2 * 257);
	color.blue = (uint2)((uint4)i3 * 257);
	
	return True;
}


bool OXTColorListNames(OXTStringRef& r_string)
{
	OXTAutoListRef t_list;
	if (!OXTListCreateMutable('\n', &t_list))
		return false;

	uint2 end = ELEMENTS(color_table);
	uint2 i;
	for (i = 0 ; i < end ; i++)
	{
		if (!OXTListAppendCString(*t_list, color_table[i].token))
			return false;
	}

	return OXTListCopyAsString(*t_list, r_string);
}
