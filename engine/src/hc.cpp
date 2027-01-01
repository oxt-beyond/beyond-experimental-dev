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
#include "oxtio.h"

#include "aclip.h"
#include "font.h"
#include "util.h"
#include "cdata.h"
#include "button.h"
#include "field.h"
#include "OXTBlock.h"
#include "paragraf.h"
#include "image.h"
#include "scrolbar.h"
#include "group.h"
#include "objptr.h"
#include "card.h"
#include "stack.h"
#include "hndlrlst.h"
#include "cardlst.h"
#include "hc.h"
#include "osspec.h"
#include "hcpict.h"
#include "hcnotes.h"
#include "dispatch.h"

#include "exec-interface.h"

#include "oxterror.h"
#include "globals.h"
#include "nomemory.h"
#include "currentstacks.h"
#include "templateobjects.h"

// What a text, script or name takes beside its characters, about, in bytes
#define HC_SIZE_OF_VALUE 64

static uint4 maxid;
// The HyperCard instruments (hcnotes.h) the stack's scripts name, a bit
// each, gathered by convert_script
static uint32_t s_hc_instruments;
static uint4 version;

static uint2 iconx, icony;
static uint2 cursorx, cursory;

static const uint2 hc_icons[HC_NICONS] =
    {
        24694, 2002, 1000, 1001, 1002, 1003,
        1004, 1005, 1006, 1007, 1008, 1019, 26884, 18814, 27056, 15420,
        16560, 6720, 16692, 3584, 24317, 29903, 1014, 1013, 1012, 29019,
        2730, 30557, 26865, 9301, 27009, 2162, 32488, 2335, 5472, 766, 902,
        26425, 29114, 4895, 6724, 21449, 24830, 17779, 8419, 7417, 26020,
        15279, 19381, 22308, 14953, 6464, 6179, 3835, 29484, 9120, 19162,
        1016, 32650, 1011, 11045, 20098, 21700, 20689, 21847, 1017, 10610,
        20696, 17481, 3430, 11645, 4432, 20965, 17357, 21209, 8961, 22855,
        4263, 15972, 20186, 32670, 26635, 25002, 32462, 21060, 2507, 31685,
        1020, 23078, 19678, 2478, 14767, 1018, 1015, 1009, 8538, 9761, 7012,
        13149, 16344, 17343, 12195, 28023, 28024, 28022, 18222, 18223, 290,
        25309, 24753, 21437, 31885, 29589, 16735, 21711, 17214, 6544, 11260,
        7142, 18607, 21573, 21574, 21575, 21576, 24694, 6560, 6491, 12722,
        24081, 27328, 22978, 15993, 2181, 13744, 13745, 8323, 10935, 17838,
        17896, 17890, 17937, 23613, 8348, 8347, 8979, 8964, 8980, 6044,
        6043, 28811, 28810, 8350, 8349, 23717, 23718, 29654, 27774, 3071,
        3358, 27969, 9104, 10181, 12411, 19638, 17264, 11714, 17169, 3333,
        11216, 16321, 2101, 2102, 2103, 2104, 2105, 2106, 26665, 49012,
        59013, 49014, 49044, 49045, 49046, 49047, 49048, 49049, 49056,
        49124, 65535, 1, 2, 59457 };

static const uint2 mc_icons[HC_NICONS] =
    {
        330, 361, 344, 344, 379, 379, 342, 343,
        359, 335, 336, 359, 379, 339, 356, 320, 321, 396, 325, 324, 319,
        322, 320, 321, 396, 325, 324, 319, 322, 320, 321, 396, 325, 324,
        319, 322, 320, 321, 396, 325, 324, 319, 322, 367, 368, 396, 365,
        366, 367, 368, 396, 601, 602, 601, 602, 601, 602, 601, 602, 351,
        352, 350, 353, 352, 353, 387, 388, 387, 345, 345, 346, 337, 369,
        369, 338, 338, 338, 338, 337, 348, 344, 330, 330, 330, 361, 361,
        361, 361, 330, 362, 363, 364, 370, 328, 354, 378, 370, 358, 330,
        395, 380, 342, 360, 360, 360, 358, 358, 395, 383, 339, 371, 343,
        330, 357, 344, 356, 605, 606, 395, 389, 805, 806, 807, 808, 361,
        384, 389, 338, 341, 350, 350, 350, 353, 352, 352, 352, 352, 387,
        388, 387, 387, 388, 321, 320, 368, 367, 361, 321, 320, 368, 367,
        368, 367, 368, 367, 378, 370, 304, 385, 368, 368, 348, 361, 361,
        330, 330, 330, 330, 330, 330, 372, 373, 374, 375, 376, 377, 394,
        386, 394, 386, 394, 394, 393, 392, 391, 390, 339, 348, 605, 604,
        331, 349 };

// What the import of the last HyperCard stack met, a line for each thing: the
// hcImportStat. It is nil until there is something to tell.
static OXTStringRef s_import_status;

void OXTHyperCardInitialize(void)
{
	s_import_status = nil;
}

void OXTHyperCardFinalize(void)
{
	OXTValueRelease(s_import_status);
	s_import_status = nil;
}

OXTStringRef OXTHyperCardGetImportStatus(void)
{
	return s_import_status != nil ? s_import_status : kOXTEmptyString;
}

void OXTHyperCardSetImportStatus(OXTStringRef p_status)
{
	OXTValueAssign(s_import_status, p_status);
}

void hcstat_append(const char *msg, ...)
{
	// Build the new message string (msg is printf format string)
	va_list t_args;
	va_start(t_args, msg);
	OXTAutoStringRef t_new_line;
	OXTMust(OXTStringFormatV(&t_new_line, msg, t_args));
	va_end(t_args);
	
	// Turn the current status stringref into a mutable stringref
	OXTAutoStringRef t_mutable_hcstat;
	OXTAutoStringRef t_status;
	if (!OXTStringMutableCopy(s_import_status, &t_mutable_hcstat) ||
		// If the string isn't empty, it needs a return char
		(!OXTStringIsEmpty(*t_mutable_hcstat) &&
			!OXTStringAppendChar(*t_mutable_hcstat, '\n')) ||
		// Append the new line
		!OXTStringAppend(*t_mutable_hcstat, *t_new_line) ||
		!OXTStringCopy(*t_mutable_hcstat, &t_status))
	{
		// (the lines before this one stay as they are)
		OXTNoMemoryTellScript();
		return;
	}
	OXTValueAssign(s_import_status, *t_status);
}

static uint32_t OXTHCBitmapStride(uint32_t p_width)
{
	// rows are padded to a multiple of 4 bytes
	return ((p_width + 31) & ~0x1F ) / 8;
}

// Big-endian reads that leave the block in place: the parsers below used to
// swap fields in the block itself, which made reading a field twice (or
// reading the size of a record another parser had swapped) depend on the
// order the parsers ran in.
static uint2 hc_get_uint2(const char *p_ptr)
{
	const uint1 *t_ptr = (const uint1 *)p_ptr;
	return uint2((t_ptr[0] << 8) | t_ptr[1]);
}

static int2 hc_get_int2(const char *p_ptr)
{
	return int2(hc_get_uint2(p_ptr));
}

static uint4 hc_get_uint4(const char *p_ptr)
{
	const uint1 *t_ptr = (const uint1 *)p_ptr;
	return (uint4(t_ptr[0]) << 24) | (uint4(t_ptr[1]) << 16) | (uint4(t_ptr[2]) << 8) | uint4(t_ptr[3]);
}

// Every block is read into a buffer with this many zero bytes after it, so
// that the name and script strings at the end of a block are always
// terminated and a short fixed-size header near its end reads zeros rather
// than whatever follows in memory.
#define HC_BLOCK_PADDING 64

// XOR each bit of a row with the bit p_distance bits to its left, from left
// to right, so that each result feeds the next (the "dh" step of the bitmap
// format: p_distance is 1, 2, 8 or 16).
static void hcbitmap_apply_dh(uint1 *p_row, uint32_t p_stride, uint32_t p_distance)
{
	uint32_t t_bits = p_stride * 8;
	for (uint32_t k = p_distance ; k < t_bits ; k++)
	{
		uint32_t s = k - p_distance;
		if (p_row[s >> 3] & (0x80 >> (s & 7)))
			p_row[k >> 3] ^= (0x80 >> (k & 7));
	}
}

// Decode one plane (image or mask) of a BMAP block: Bill Atkinson's
// "WOBA" compression, as documented by the HyperCard format notes of
// Rebecca Bettencourt and implemented by HyperCardPreview and stackimport.
// p_top is the plane's top edge on the card: the pattern rows of opcodes
// 0x83 and 0x84 are indexed by the card row, not the plane's.
// IM-2014-04-08: [[ Bug 12101 ]] Modify to return decoded bitmap data directly
static bool convert_hcbitmap_data(const uint1 *sptr, uint4 p_length, uint2 width, uint2 height, int2 p_top, uint8_t *&r_bitmapdata)
{
	uint8_t *t_data;
	uint32_t t_stride;

	t_stride = OXTHCBitmapStride(width);

	if (!OXTMemoryNewArray(t_stride * height + 1, t_data))
		return false;

	r_bitmapdata = t_data;

	if (t_stride == 0)
		return true;

	const uint1 *startptr = sptr;
	const uint1 *eptr = sptr + p_length;

	// The pattern bytes start as a 50% grey, for each decode.
	uint1 t_patterns[8] = {0xaa, 0x55, 0xaa, 0x55, 0xaa, 0x55, 0xaa, 0x55};
	uint32_t dh = 0;
	uint32_t dv = 0;
	uint32_t y = 0;
	while (y < height)
	{
		uint1 *t_row = t_data + y * t_stride;
		uint32_t x = 0;
		uint32_t t_repeat = 1;
		bool t_whole_rows = false;
		while (x < t_stride && !t_whole_rows)
		{
			if (sptr >= eptr)
			{
				hcstat_append("Error: ran out of bitmap data at offset %d, line %d",
				              (int)(sptr - startptr), (int)y);
				return true;
			}
			uint1 opcode = *sptr++;
			if (opcode < 0x80)
			{
				// z zero bytes followed by d data bytes
				uint32_t t_zeros = opcode & 0x0F;
				uint32_t t_bytes = opcode >> 4;
				if ((uint32_t)(eptr - sptr) < t_bytes)
					t_bytes = (uint32_t)(eptr - sptr);
				while (t_repeat--)
				{
					x += t_zeros;
					for (uint32_t i = 0 ; i < t_bytes ; i++, x++)
						if (x < t_stride)
							t_row[x] = sptr[i];
				}
				sptr += t_bytes;
				t_repeat = 1;
			}
			else if (opcode >= 0xA0 && opcode < 0xC0)
				t_repeat = opcode & 0x1F;
			else if (opcode >= 0xC0 && opcode < 0xE0)
			{
				// (opcode & 0x1F) * 8 data bytes
				uint32_t t_bytes = (opcode & 0x1F) << 3;
				if ((uint32_t)(eptr - sptr) < t_bytes)
					t_bytes = (uint32_t)(eptr - sptr);
				while (t_repeat--)
					for (uint32_t i = 0 ; i < t_bytes ; i++, x++)
						if (x < t_stride)
							t_row[x] = sptr[i];
				sptr += t_bytes;
				t_repeat = 1;
			}
			else if (opcode >= 0xE0)
			{
				// (opcode & 0x1F) * 16 zero bytes
				x += ((opcode & 0x1F) << 4) * t_repeat;
				t_repeat = 1;
			}
			else if (opcode >= 0x88 && opcode <= 0x8F)
			{
				static const uint1 s_dh[8] = {16, 0, 0, 0, 1, 1, 2, 8};
				static const uint1 s_dv[8] = {0, 0, 1, 2, 0, 1, 2, 0};
				dh = s_dh[opcode - 0x88];
				dv = s_dv[opcode - 0x88];
			}
			else if (opcode <= 0x86)
			{
				// Whole rows, repeated t_repeat times: these are stored as
				// they are, with no dh or dv step.
				uint1 t_value = 0;
				if (opcode == 0x83)
				{
					if (sptr >= eptr)
						return true;
					t_value = *sptr++;
					t_patterns[(p_top + y) & 7] = t_value;
				}
				if (opcode == 0x80 && (uint32_t)(eptr - sptr) < t_stride)
				{
					hcstat_append("Error: ran out of bitmap data at offset %d, line %d",
					              (int)(sptr - startptr), (int)y);
					return true;
				}
				while (t_repeat-- && y < height)
				{
					t_row = t_data + y * t_stride;
					switch (opcode)
					{
					case 0x80:
						memcpy(t_row, sptr, t_stride);
						break;
					case 0x81:
						break;
					case 0x82:
						memset(t_row, 0xFF, t_stride);
						break;
					case 0x83:
						memset(t_row, t_value, t_stride);
						break;
					case 0x84:
						memset(t_row, t_patterns[(p_top + y) & 7], t_stride);
						break;
					case 0x85:
						if (y >= 1)
							memcpy(t_row, t_row - t_stride, t_stride);
						break;
					case 0x86:
						if (y >= 2)
							memcpy(t_row, t_row - 2 * t_stride, t_stride);
						break;
					}
					y++;
				}
				if (opcode == 0x80)
					sptr += t_stride;
				t_whole_rows = true;
			}
			else
			{
				// 0x87 and 0x90-0x9F are not opcodes: the data is over.
				hcstat_append("Unknown BMAP opcode %x at offset %d, line %d",
				              opcode, (int)(sptr - startptr), (int)y);
				return true;
			}
		}
		if (t_whole_rows)
			continue;

		if (dh != 0)
			hcbitmap_apply_dh(t_row, t_stride, dh);
		if (dv != 0 && y >= dv)
		{
			const uint1 *t_above = t_row - dv * t_stride;
			for (uint32_t i = 0 ; i < t_stride ; i++)
				t_row[i] ^= t_above[i];
		}
		y++;
	}
	return true;
}

static const char *convert_font(char *sptr)
{
	return sptr;  // pass font names directly through: will be ugly on Windows systems!
}

static uint2 convert_style(uint2 istyle)
{
	uint2 ostyle = FA_DEFAULT_STYLE;
	if (istyle != 0xFFFF)
	{
		if (istyle & HC_TSTYLE_BOLD)
			ostyle = (FE_NORMAL << 4) + OXTFW_BOLD;
		if (istyle & HC_TSTYLE_ITALIC)
			ostyle |= FA_ITALIC;
		if (istyle & HC_TSTYLE_UNDERLINE)
			ostyle |= FA_UNDERLINE;
		if (istyle & HC_TSTYLE_GROUP)
			ostyle |= FA_LINK;
	}
	return ostyle;
}

// HyperCard's text, names and scripts are MacRoman. convert_string and
// convert_script keep them MacRoman (with line ends and HyperTalk's
// operators changed), and hc_string and hc_name decode them, so each comes
// in as the character HyperCard showed on every platform. (Off the Mac the
// importer used to translate the bytes with OXTisotranslations, which goes
// from native to MacRoman, the wrong way, so a curly quote came in as "n"
// with a tilde; Windows-1252 and ISO 8859-1, the native encodings there,
// have no place for some MacRoman characters at all.) One MacRoman byte
// is one character, so the offsets of style runs stay right.
// (libfoundation decodes kOXTStringEncodingMacRoman only on the Mac, so the
// importer has its own table: the upper half of MacRoman, as Apple's
// ROMAN.TXT maps it and libfoundation's MacRoman table does.)
#ifndef _MACOSX
static const unichar_t kHcMacRomanUpper[128] =
{
	0x00c4, 0x00c5, 0x00c7, 0x00c9, 0x00d1, 0x00d6, 0x00dc, 0x00e1, 0x00e0, 0x00e2, 0x00e4, 0x00e3,
	0x00e5, 0x00e7, 0x00e9, 0x00e8, 0x00ea, 0x00eb, 0x00ed, 0x00ec, 0x00ee, 0x00ef, 0x00f1, 0x00f3,
	0x00f2, 0x00f4, 0x00f6, 0x00f5, 0x00fa, 0x00f9, 0x00fb, 0x00fc, 0x2020, 0x00b0, 0x00a2, 0x00a3,
	0x00a7, 0x2022, 0x00b6, 0x00df, 0x00ae, 0x00a9, 0x2122, 0x00b4, 0x00a8, 0x2260, 0x00c6, 0x00d8,
	0x221e, 0x00b1, 0x2264, 0x2265, 0x00a5, 0x00b5, 0x2202, 0x2211, 0x220f, 0x03c0, 0x222b, 0x00aa,
	0x00ba, 0x03a9, 0x00e6, 0x00f8, 0x00bf, 0x00a1, 0x00ac, 0x221a, 0x0192, 0x2248, 0x2206, 0x00ab,
	0x00bb, 0x2026, 0x00a0, 0x00c0, 0x00c3, 0x00d5, 0x0152, 0x0153, 0x2013, 0x2014, 0x201c, 0x201d,
	0x2018, 0x2019, 0x00f7, 0x25ca, 0x00ff, 0x0178, 0x2044, 0x20ac, 0x2039, 0x203a, 0xfb01, 0xfb02,
	0x2021, 0x00b7, 0x201a, 0x201e, 0x2030, 0x00c2, 0x00ca, 0x00c1, 0x00cb, 0x00c8, 0x00cd, 0x00ce,
	0x00cf, 0x00cc, 0x00d3, 0x00d4, 0xf8ff, 0x00d2, 0x00da, 0x00db, 0x00d9, 0x0131, 0x02c6, 0x02dc,
	0x00af, 0x02d8, 0x02d9, 0x02da, 0x00b8, 0x02dd, 0x02db, 0x02c7
};
#endif

static bool hc_string(const char *p_macroman, uindex_t p_length, OXTStringRef &r_string)
{
#ifdef _MACOSX
	// MacRoman is native: as before
	return OXTStringCreateWithNativeChars((const char_t *)p_macroman, p_length, r_string);
#else
	OXTAutoArray<unichar_t> t_chars;
	if (!t_chars.New(p_length))
		return false;
	for (uindex_t i = 0; i < p_length; i++)
	{
		uint1 t_byte = (uint1)p_macroman[i];
		t_chars[i] = t_byte < 0x80 ? (unichar_t)t_byte : kHcMacRomanUpper[t_byte - 0x80];
	}
	return OXTStringCreateWithChars(t_chars.Ptr(), p_length, r_string);
#endif
}

static bool hc_string(const char *p_macroman, OXTStringRef &r_string)
{
	return hc_string(p_macroman, OXTCStringLength(p_macroman), r_string);
}

static void hc_setname(OXTObject *p_object, const char *p_macroman)
{
	OXTAutoStringRef t_string;
	OXTNewAutoNameRef t_name;
	if (hc_string(p_macroman, &t_string) && OXTNameCreate(*t_string, &t_name))
		p_object->setname(*t_name);
}

// n of them, or nullptr if there is no memory for so many. The script is told of that, and what they
// are for is not in the stack
template<typename T> static T *hc_make(size_t n)
{
	T *t_made = new (nothrow) T[n];
	OXTOrTellScript(t_made != nullptr);
	return t_made;
}

// (nullptr if there is no memory for it)
static char *convert_string(const char *string)
{
	const uint1 *sptr = (const uint1 *)string;
	char *newstring = hc_make<char>(strlen(string) + 1);
	if (newstring == nullptr)
		return nullptr;
	uint1 *dptr = (uint1 *)newstring;
	while (*sptr)
	{
		if (*sptr == 0x0D)
			*dptr = '\n';
		else
			*dptr = *sptr;

		dptr++;
		sptr++;
	}
	*dptr = *sptr;
	return newstring;
}

// (nullptr for an empty one, and if there is no memory for it)
static char *convert_script(const char *string)
{
	if (!*string)
		return NULL;
	s_hc_instruments |= OXTHcInstrumentsNamedIn(string);

	const uint1 *sptr = (const uint1 *)string;
	size_t conversions = 0;
	size_t length = 0;

	while (*sptr)
	{
		switch (*sptr)
		{
		case 0xB2:
		case 0xB3:
		case 0xAD:
			conversions++;
			break;
		default:
			break;
		}
		length++;
		sptr++;
	}
	sptr = (const uint1 *)string;
	char *newstring = hc_make<char>(length + conversions + 1);
	if (newstring == nullptr)
		return nullptr;
	uint1 *dptr = (uint1 *)newstring;
	while (*sptr)
	{
		switch (*sptr)
		{
		case 0x0D:
			*dptr = '\n';
			break;
		case 0xC2:
			*dptr = '\\';
			break;
		case 0xB2:
			*dptr++ = '<';
			*dptr = '=';
			break;
		case 0xB3:
			*dptr++ = '>';
			*dptr = '=';
			break;
		case 0xAD:
			*dptr++ = '<';
			*dptr = '>';
			break;
		default:
			*dptr = *sptr;

			break;
		}
		dptr++;
		sptr++;
	}
	*dptr = *sptr;
	return newstring;
}

// Read the name and the script that end a part, card or background record:
// the name, its terminating zero, (for a part) one more byte, then the
// script. Both are bounded by p_avail, the bytes left in the record, and
// the name is converted from MacRoman as the text and scripts are.
static void hc_read_name_and_script(const char *sptr, uint4 p_avail, uint4 p_gap, char *&r_name, char *&r_script)
{
	r_name = NULL;
	r_script = NULL;
	uint4 t_name_length = 0;
	while (t_name_length < p_avail && sptr[t_name_length] != '\0')
		t_name_length++;
	if (t_name_length != 0)
	{
		char *t_name = hc_make<char>(t_name_length + 1);
		if (t_name != nullptr)
		{
			memcpy(t_name, sptr, t_name_length);
			t_name[t_name_length] = '\0';
			r_name = convert_string(t_name);
			delete[] t_name;
		}
	}
	uint4 t_script_offset = t_name_length + p_gap;
	if (t_script_offset >= p_avail)
		return;
	uint4 t_script_length = 0;
	while (t_script_offset + t_script_length < p_avail && sptr[t_script_offset + t_script_length] != '\0')
		t_script_length++;
	char *t_script = hc_make<char>(t_script_length + 1);
	if (t_script == nullptr)
		return;
	memcpy(t_script, &sptr[t_script_offset], t_script_length);
	t_script[t_script_length] = '\0';
	r_script = convert_script(t_script);
	delete[] t_script;
}

// Read a part's rectangle (top, left, bottom, right at offset 6).
static OXTRectangle hc_read_part_rect(const char *sptr)
{
	OXTRectangle t_rect;
	int4 t_top = hc_get_int2(&sptr[6]);
	int4 t_left = hc_get_int2(&sptr[8]);
	int4 t_bottom = hc_get_int2(&sptr[10]);
	int4 t_right = hc_get_int2(&sptr[12]);
	t_rect.x = t_left;
	t_rect.y = t_top;
	t_rect.width = OXTU_max(t_right - t_left + 1, 0);
	t_rect.height = OXTU_max(t_bottom - t_top + 1, 0);
	return t_rect;
}

static OXTHcfield *findfield(OXTHcfield *flist, uint2 fid)
{
	if (flist != NULL)
	{
		OXTHcfield *fptr = flist;
		do
		{
			if (fptr->id == fid)
				return fptr;
			fptr = (OXTHcfield *)fptr->next();
		}
		while (fptr != flist);
	}
	return NULL;
}

static OXTHcbutton *findbutton(OXTHcbutton *blist, uint2 bid)
{
	if (blist != NULL)
	{
		OXTHcbutton *bptr = blist;
		do
		{
			if (bptr->id == bid)
				return bptr;
			bptr = (OXTHcbutton *)bptr->next();
		}
		while (bptr != blist);
	}
	return NULL;
}

OXTHcsnd::OXTHcsnd()
{
    m_name = OXTValueRetain(kOXTEmptyName);
	data = NULL;
	size = 0;
	rate = 0;
	channels = 1;
	width = 1;
	refusal = NULL;
}

OXTHcsnd::~OXTHcsnd()
{
    OXTValueRelease(m_name);
	if (data != NULL)
		delete[] data;
}

// IMA 4:1 ADPCM, as QuickTime and the Sound Manager store it ('ima4'): a
// packet of 34 bytes per channel holds 64 samples, the first two bytes the
// predictor (top 9 bits) and the step index (low 7 bits), then the
// samples' 4-bit codes, low nibble first. The tables are the IMA's
// (Recommended Practices for Enhancing Digital Audio Compatibility in
// Multimedia Systems, 1992).
static const int16_t kHcImaSteps[89] =
{
	7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
	50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230,
	253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963,
	1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327,
	3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442,
	11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794,
	32767
};
static const int8_t kHcImaIndexes[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };

// Decode p_packets packets per channel from p_src into big-endian 16-bit
// samples, interleaved, at r_dst (64 * p_packets * p_channels samples).
static void hc_decode_ima4(const uint1 *p_src, uint4 p_packets, uint2 p_channels, uint1 *r_dst)
{
	for (uint4 p = 0 ; p < p_packets ; p++)
		for (uint2 c = 0 ; c < p_channels ; c++)
		{
			const uint1 *t_packet = p_src + (p * p_channels + c) * 34;
			int32_t t_predictor = (int16_t)(((t_packet[0] << 8) | t_packet[1]) & 0xFF80);
			int32_t t_index = t_packet[1] & 0x7F;
			if (t_index > 88)
				t_index = 88;
			for (uint4 n = 0 ; n < 64 ; n++)
			{
				uint1 t_code = t_packet[2 + n / 2];
				t_code = (n & 1) ? (t_code >> 4) : (t_code & 0x0F);
				int32_t t_step = kHcImaSteps[t_index];
				int32_t t_diff = t_step >> 3;
				if (t_code & 4)
					t_diff += t_step;
				if (t_code & 2)
					t_diff += t_step >> 1;
				if (t_code & 1)
					t_diff += t_step >> 2;
				t_predictor += (t_code & 8) ? -t_diff : t_diff;
				t_predictor = OXTU_max((int32_t)-32768, OXTU_min(t_predictor, (int32_t)32767));
				t_index = OXTU_max((int32_t)0, OXTU_min(t_index + kHcImaIndexes[t_code & 7], (int32_t)88));
				uint1 *t_out = r_dst + ((p * 64 + n) * p_channels + c) * 2;
				t_out[0] = (uint1)((t_predictor >> 8) & 0xFF);
				t_out[1] = (uint1)(t_predictor & 0xFF);
			}
		}
}

// A 'snd ' resource is format 1 (a list of synthesizers, then commands) or
// format 2 (commands only). Its first command is a bufferCmd whose second
// parameter is the offset of the sound header. Three headers (Inside
// Macintosh: Sound, 2-104 to 2-111): the standard header (encode 0, 8-bit
// mono, the only one imported before), the extended header (encode 0xFF:
// 8 or 16 bits, one or two channels) and the compressed header (encode
// 0xFE: IMA 4:1 is imported; MACE 3:1 and 6:1 are not yet, and are logged).
Boolean OXTHcsnd::import(uint4 inid, OXTNameRef inname, char *sptr, uint4 p_length)
{
	id = inid;
	maxid = OXTU_max((uint4)id, maxid);
    OXTValueAssign(m_name, inname);
	if (p_length < 4)
		return False;
	uint2 type = hc_get_uint2(sptr);
	uint4 t_commands;
	if (type == 1)
		t_commands = 4 + hc_get_uint2(&sptr[2]) * 6;
	else if (type == 2)
		t_commands = 4;
	else
		return False;
	// the number of commands, then the first command: cmd, param1, param2
	if (t_commands + 10 > p_length || hc_get_uint2(&sptr[t_commands]) == 0)
		return False;
	uint4 hsize = hc_get_uint4(&sptr[t_commands + 6]);
	// OXT-Beyond: some sounds start with a nullCmd before the bufferCmd
	// (SoundEdit's, its param1 'ST'); the header is then the param2 of the
	// first soundCmd or bufferCmd (0x50, 0x51; the high bit says param2 is
	// an offset). With none of those, the first command's, as before.
	uint2 t_count = hc_get_uint2(&sptr[t_commands]);
	for (uint4 i = 0; i < t_count && t_commands + 10 + i * 8 <= p_length; i++)
	{
		uint2 t_cmd = hc_get_uint2(&sptr[t_commands + 2 + i * 8]) & 0x7FFF;
		if (t_cmd == 0x50 || t_cmd == 0x51)
		{
			hsize = hc_get_uint4(&sptr[t_commands + 6 + i * 8]);
			break;
		}
	}
	if (hsize > p_length || p_length - hsize < 22)
		return False;
	uint1 t_encode = (uint1)sptr[hsize + 20];
	if (t_encode == 0xFF || t_encode == 0xFE)
		return importextended(sptr, p_length, hsize, t_encode);
	if (t_encode != 0)
	{
		refusal = "an unknown sound header";
		return False;
	}
	size = hc_get_uint4(&sptr[hsize + 4]);
	rate = hc_get_uint2(&sptr[hsize + 8]);
	uint1 t_base = (uint1)sptr[hsize + 21];
	if (t_base == 0)
		t_base = 0x3C;
	real8 baserate = (real8)((int)t_base - 0x3C);
	if (size > p_length - hsize - 22)
		size = p_length - hsize - 22;
	rate = (uint2)((real8)rate / pow(1.05946309434, baserate));
	data = new (nothrow) int1[size];
	if (data == NULL)
		return False;
	memcpy(data, sptr + hsize + 22, size);
	uint1 *dptr = (uint1 *)data;
	uint4 i = size;
	while (i--)
		*dptr++ -= 128;
	return True;
}

// The extended and compressed headers: 64 bytes, then the samples.
Boolean OXTHcsnd::importextended(const char *sptr, uint4 p_length, uint4 hsize, uint1 p_encode)
{
	if (p_length - hsize < 64)
	{
		refusal = "a short sound header";
		return False;
	}
	uint4 t_channels = hc_get_uint4(&sptr[hsize + 4]);
	uint4 t_frames = hc_get_uint4(&sptr[hsize + 22]);
	rate = hc_get_uint2(&sptr[hsize + 8]);
	uint1 t_base = (uint1)sptr[hsize + 21];
	if (t_base == 0)
		t_base = 0x3C;
	rate = (uint2)((real8)rate / pow(1.05946309434, (real8)((int)t_base - 0x3C)));
	if (t_channels != 1 && t_channels != 2)
	{
		refusal = "more than two channels";
		return False;
	}
	channels = (uint2)t_channels;
	const uint1 *t_samples = (const uint1 *)sptr + hsize + 64;
	uint4 t_avail = p_length - hsize - 64;
	if (p_encode == 0xFF)
	{
		uint2 t_bits = hc_get_uint2(&sptr[hsize + 48]);
		if (t_bits != 8 && t_bits != 16)
		{
			refusal = "a sample size other than 8 or 16 bits";
			return False;
		}
		width = t_bits / 8;
		uint4 t_frame_size = width * channels;
		if (t_frames > t_avail / t_frame_size)
			t_frames = t_avail / t_frame_size;
		size = t_frames * t_frame_size;
		data = new (nothrow) int1[size];
		if (data == NULL)
			return False;
		memcpy(data, t_samples, size);
		// 8-bit samples are unsigned, as the standard header's
		if (width == 1)
			for (uint4 i = 0 ; i < size ; i++)
				((uint1 *)data)[i] -= 128;
		return True;
	}
	// compressed: the format, or the compression id of older resources
	uint4 t_format = hc_get_uint4(&sptr[hsize + 40]);
	int2 t_compression = hc_get_int2(&sptr[hsize + 56]);
	if (t_format == 0x696D6134 /* ima4 */)
	{
		uint4 t_packets = t_avail / (34 * channels);
		if (t_frames != 0 && t_frames < t_packets)
			t_packets = t_frames;
		if (t_packets == 0)
		{
			refusal = "no samples";
			return False;
		}
		width = 2;
		size = t_packets * 64 * channels * 2;
		data = new (nothrow) int1[size];
		if (data == NULL)
			return False;
		hc_decode_ima4(t_samples, t_packets, channels, (uint1 *)data);
		return True;
	}
	if (t_format == 0x4D414333 /* MAC3 */ || t_compression == 3)
		refusal = "MACE 3:1 compression";
	else if (t_format == 0x4D414336 /* MAC6 */ || t_compression == 4)
		refusal = "MACE 6:1 compression";
	else
		refusal = "an unknown compression";
	return False;
}

OXTAudioClip *OXTHcsnd::build()
{
	OXTAudioClip *aptr = new (nothrow) OXTAudioClip;
	aptr->size = size;
    aptr->setname(m_name);
	aptr->samples = (int1 *)data;
	data = NULL;
	aptr->nchannels = channels;
	aptr->format = AF_SLINEAR;
	aptr->rate = rate;
	aptr->swidth = width;
	return aptr;
}

OXTHctext::OXTHctext()
{
	card = False;
	atts = NULL;
	nruns = 0;
	string = NULL;
}

OXTHctext::~OXTHctext()
{
	delete[] atts;
	delete[] string;
}

// Parse one content record of a card or background block, given the bytes
// left in the block, and return the record's length in r_length.
IO_stat OXTHctext::parse(char *sptr, uint4 p_avail, uint4 &r_length)
{
	if (p_avail < 2)
		return IO_ERROR;
	int2 fid = hc_get_int2(sptr);
	if (fid < 0)
	{
		card = True;
		id = -fid;
	}
	else
		id = fid;
	if (version == 1)
	{
		string = convert_string(&sptr[2]);
		r_length = OXTU_min((uint4)strlen(&sptr[2]) + 3, p_avail);
	}
	else
	{
		if (p_avail < 4)
			return IO_ERROR;
		uint4 tsize = hc_get_uint2(&sptr[2]);
		r_length = OXTU_min(((tsize + 1) & ~0x01) + 4, p_avail);
		if (tsize > p_avail - 4)
			tsize = p_avail - 4;
		uint4 offset;
		uint1 *uint1ptr = (uint1 *)sptr;
		if (tsize != 0 && uint1ptr[4] & 0x80)
		{
			uint4 natts = 0;
			if (tsize >= 2)
				natts = hc_get_uint2(&sptr[4]) & 0x7FFF;
			if (natts < 2 || natts > tsize)
			{
				hcstat_append("Error: bad text style length %d in part %d", (int)natts, (int)id);
				natts = tsize;
			}
			tsize -= natts;
			offset = natts + 4;
			// The style length counts its own 2 bytes and 4 for each run.
			// A bad one is replaced by tsize above, which can be 1: that
			// holds no run, where (1 >> 1) - 1 wrapped to 0xFFFFFFFF, an
			// empty array was made and the loop wrote past it (a damaged
			// stack crashed the import).
			natts = natts >= 2 ? (natts >> 1) - 1 : 0;
			if (natts != 0)
			{
				atts = hc_make<uint2>(natts + 1);
				if (atts != nullptr)
				{
					for (uint4 i = 0 ; i < natts ; i++)
						atts[i] = hc_get_uint2(&sptr[6 + i * 2]);
					atts[natts] = tsize;
					nruns = natts / 2;
				}
			}
		}
		else
		{
			if (tsize != 0)
				tsize--;
			offset = 5;
		}
		char *newstring = hc_make<char>(tsize + 1);
		if (newstring != nullptr)
		{
			strncpy(newstring, &sptr[offset], tsize);
			newstring[tsize] = '\0';
			string = convert_string(newstring);
			delete[] newstring;
		}
	}
	return IO_NORMAL;
}

size_t OXTHctext::getsizeofparagraphs() const
{
	size_t t_lines = 1;
	size_t t_length = 0;
	if (string != NULL)
	{
		t_length = strlen(string);
		for (size_t i = 0 ; i < t_length ; i++)
			if (string[i] == '\n')
				t_lines++;
	}
	// A run of a style that goes over the end of a line is one in each
	return sizeof(OXTCdata) + t_lines * (sizeof(OXTParagraph) + HC_SIZE_OF_VALUE) +
	       (t_lines + nruns) * (sizeof(OXTBlock) + sizeof(Blockatts)) + 2 * t_length;
}

OXTCdata *OXTHctext::buildf(OXTHcstak *hcsptr, OXTField *parent)
{
	OXTCdata *fptr = new (nothrow) OXTCdata(cid);
	if (string == NULL)
		string = OXTU_empty();
	// The style runs: pairs of (offset in the text, style id), the last
	// followed by the length of the text. A run covers its offset up to the
	// next run's, across line ends, so each line takes the part of each run
	// that falls inside it. (The old walk never left the first run of the
	// last line, so a one-line field kept only its first style.)
	char *eptr = string;
	OXTParagraph *paragraphs = NULL;
	uint4 t_line_start = 0;

    OXTExecContext ctxt(nil, nil, nil);
	do
	{
		char *sptr = eptr;
		eptr = strchr(sptr, '\n');
		if (eptr != NULL)
			*eptr++ = '\0';
		uint4 length = OXTCStringLength(sptr);
		OXTParagraph *pgptr = new (nothrow) OXTParagraph;
		pgptr->setparent(parent);
		OXTAutoStringRef t_string;
		OXTOrTellScript(hc_string(sptr, length, &t_string) && pgptr->settext(*t_string));
		pgptr->appendto(paragraphs);
		for (uint2 r = 0 ; r < nruns ; r++)
		{
			uint4 t_from = OXTU_max((uint4)atts[r * 2], t_line_start);
			uint4 t_to = OXTU_min((uint4)atts[r * 2 + 2], t_line_start + length);
			if (t_from >= t_to)
				continue;
			integer_t t_first = (integer_t)(t_from - t_line_start);
			integer_t t_last = (integer_t)(t_to - t_line_start);
			const char *tname = nullptr;
			uint2 tsize = 0;
			uint2 tstyle = 0;
			hcsptr->getatts(atts[r * 2 + 1], tname, tsize, tstyle);
			if (tname != NULL)
			{
				OXTAutoStringRef t_fontname;
				OXTMust(OXTStringCreateWithCString(tname, &t_fontname));
				pgptr -> SetTextFontOfCharChunk(ctxt, t_first, t_last, *t_fontname);
			}
			if (tsize != 0xFFFF)
			{
				uinteger_t t_size;
				t_size = tsize;
				pgptr -> SetTextSizeOfCharChunk(ctxt, t_first, t_last, &t_size);
			}
			if (tstyle != FA_DEFAULT_STYLE)
			{
				OXTInterfaceTextStyle t_style;
				t_style . style = tstyle;
				pgptr -> SetTextStyleOfCharChunk(ctxt, t_first, t_last, t_style);
			}
		}
		// the line and its line end
		t_line_start += length + 1;
	}
	while (eptr != NULL);
	fptr->setparagraphs(paragraphs);
	return fptr;
}

OXTCdata *OXTHctext::buildb()
{
	OXTCdata *bptr = new (nothrow) OXTCdata(cid);
	// A record too short to hold any text (a damaged block's) has none,
	// as buildf and buildm already allow for: it is not highlighted.
	bptr->setset(string != NULL && string[0] == '1');
	return bptr;
}

char *OXTHctext::buildm()
{
	char *tstring = string;
	string = NULL;
	return tstring;
}

OXTHcfield::OXTHcfield()
{
	name = NULL;
	script = NULL;
	text = NULL;
}

OXTHcfield::~OXTHcfield()
{
	delete[] name;
	delete[] script;
	while (text != NULL)
	{
		OXTHctext *tptr = text->remove
		                 (text);
		delete tptr;
	}
}

IO_stat OXTHcfield::parse(char *sptr, uint4 p_size)
{
	if (p_size < 30)
		return IO_ERROR;
	id = hc_get_uint2(&sptr[2]);
	rect = hc_read_part_rect(sptr);
	atts = (uint2(uint1(sptr[5])) << 8) | uint1(sptr[14]);
	style = uint1(sptr[15]);
	tfont = hc_get_uint2(&sptr[22]);
	tsize = hc_get_uint2(&sptr[24]);
	hctstyle = hc_get_uint2(&sptr[26]);
	tstyle = convert_style(hctstyle);
	talign = uint1(sptr[21]);
	theight = hc_get_uint2(&sptr[28]);
	hc_read_name_and_script(&sptr[30], p_size - 30, 2, name, script);
	return IO_NORMAL;
}

OXTControl *OXTHcfield::build(OXTHcstak *hcsptr, OXTStack *sptr)
{
	OXTField *fptr = (OXTField *)OXTTemplatesGetField()->clone(False, OP_NONE, false);
	fptr->parent = sptr;
	if (name != NULL)
		hc_setname(fptr, name);
	delete[] name;
	fptr->altid = id;
	fptr->obj_id = ++maxid;
	if (script != NULL)
	{
		OXTAutoStringRef t_script;
		if (hc_string(script, &t_script))
			fptr->setscript(*t_script);
		delete[] script;
	}
	name = script = NULL;
	fptr->rect = rect;
	fptr->fontheight = theight;
	const char *fontname = hcsptr->getfont(tfont);
	if (fontname != NULL || tsize != HC_DEFAULT_TEXT_SIZE
	        || tstyle != FA_DEFAULT_STYLE)
	{
		if (fontname == NULL)
			fontname = HC_DEFAULT_TEXT_FONT;

		// MW-2012-02-17: [[ LogFonts ]] Set the font attributes of the object.
        OXTAutoStringRef t_fontname;
        OXTMust(OXTStringCreateWithCString(fontname, &t_fontname));
		fptr -> setfontattrs(*t_fontname, tsize, tstyle);
	}
	fptr->flags &= ~(F_STYLE | F_DISPLAY_STYLE | F_SHOW_LINES | F_LOCK_TEXT
	                 | F_AUTO_TAB | F_SHARED_TEXT
	                 | F_F_DONT_SEARCH | F_DONT_WRAP);
	if (atts & HC_F_MARGINS)
	{
		fptr->leftmargin = fptr->rightmargin =
		                       fptr->topmargin = fptr->bottommargin = 14;
	}
	else
	{
		fptr->leftmargin = fptr->rightmargin =
		                       fptr->topmargin = fptr->bottommargin = 8;
	}

	if (!(fptr->flags & F_LOCK_TEXT))
		rect = OXTU_reduce_rect(rect, -OXTfocuswidth);
	else
		fptr->flags &= ~F_TRAVERSAL_ON;

	if (atts & HC_F_MULTIPLE)
		fptr->flags |= F_MULTIPLE_HILITES;
	if (atts & HC_F_AUTO_SELECT)
		fptr->flags |= F_LIST_BEHAVIOR | F_TRAVERSAL_ON;
	if (atts & HC_F_SHOW_LINES)
		fptr->flags |= F_SHOW_LINES;
	if (atts & HC_F_LOCK_TEXT)
	{
		fptr->flags |= F_LOCK_TEXT;
		if (!(atts & HC_F_AUTO_SELECT))
			fptr->flags &= ~F_TRAVERSAL_ON;
	}
	if (atts & HC_F_AUTO_TAB)
		fptr->flags |= F_AUTO_TAB;
	if (atts & HC_F_UNFIXED_HEIGHT)
		fptr->flags &= ~F_FIXED_HEIGHT;
	if (atts & HC_F_SHARED_TEXT)
		fptr->flags |= F_SHARED_TEXT | F_LOCK_TEXT;
	if (atts & HC_F_DONT_SEARCH)
		fptr->flags |= F_F_DONT_SEARCH;
	if (atts & HC_F_DONT_WRAP)
		fptr->flags |= F_DONT_WRAP;
	if (atts & HC_F_INVISIBLE)
		fptr->flags &= ~F_VISIBLE;

	switch (talign)
	{
	case HC_TALIGN_LEFT:
		fptr->flags |= F_ALIGN_LEFT;
		break;
	case HC_TALIGN_CENTER:
		fptr->flags |= F_ALIGN_CENTER;
		break;
	case HC_TALIGN_RIGHT:
		fptr->flags |= F_ALIGN_RIGHT;
		break;
	}
	switch (style)
	{
	case HC_FSTYLE_TRANS:
		fptr->flags |= F_3D;
		break;
	case HC_FSTYLE_OPAQUE:
		fptr->flags |= F_OPAQUE | F_3D;
		break;
	case HC_FSTYLE_RECT:
		fptr->flags |= F_SHOW_BORDER | F_OPAQUE | F_3D;
		break;
	case HC_FSTYLE_SHADOW:
		fptr->flags |= F_SHOW_BORDER | F_OPAQUE | F_SHADOW;
		break;
	case HC_FSTYLE_SCROLL:
		fptr->flags |= F_SHOW_BORDER | F_OPAQUE | F_3D;
		fptr->flags &= ~F_SHOW_LINES;
		if (!(fptr->flags & F_VSCROLLBAR))
		{
			fptr->flags |= F_VSCROLLBAR;
			fptr->vscrollbar = new (nothrow) OXTScrollbar(*OXTTemplatesGetScrollbar());
			fptr->vscrollbar->setparent(fptr);
			fptr->vscrollbar->allowmessages(False);
			fptr->vscrollbar->setflag(False, F_TRAVERSAL_ON);
			fptr->setsbrects();
		}
		break;
	}
	if (hctstyle & HC_TSTYLE_OUTLINE)
	{
		fptr->ncolors = 1;
		// OXT-Beyond: an array of one, which OXTObject frees with delete[]
		fptr->colors = new (nothrow) OXTColor[1];
		fptr->colors[0].red = fptr->colors[0].green
		                      = fptr->colors[0].blue = MAXUINT2;
		fptr->colornames = new (nothrow) OXTStringRef[1];
		fptr->colornames[0] = nil;
		fptr->dflags |= DF_FORE_COLOR;
	}
	while (text != NULL)
	{
		OXTHctext *tptr = text->remove
		                 (text);
		OXTCdata *newfdata = tptr->buildf(hcsptr, fptr);
		newfdata->appendto(fptr->fdata);
		delete tptr;
	}
	return fptr;
}

OXTHcbutton::OXTHcbutton()
{
	name = NULL;
	script = NULL;
	text = NULL;
}

OXTHcbutton::~OXTHcbutton()
{
	delete[] name;
	delete[] script;
	while (text != NULL)
	{
		OXTHctext *tptr = text->remove
		                 (text);
		delete tptr;
	}
}

IO_stat OXTHcbutton::parse(char *sptr, uint4 p_size)
{
	if (p_size < 30)
		return IO_ERROR;
	id = hc_get_uint2(&sptr[2]);
	rect = hc_read_part_rect(sptr);
	atts = (uint2(uint1(sptr[5])) << 8) | uint1(sptr[14]);
	style = uint1(sptr[15]);
	titlewidth = hc_get_uint2(&sptr[16]);
	icon = hc_get_uint2(&sptr[18]);
	tfont = hc_get_uint2(&sptr[22]);
	tsize = hc_get_uint2(&sptr[24]);
	hctstyle = hc_get_uint2(&sptr[26]);
	tstyle = convert_style(hctstyle);
	talign = uint1(sptr[21]);
	hc_read_name_and_script(&sptr[30], p_size - 30, 2, name, script);
	return IO_NORMAL;
}

OXTControl *OXTHcbutton::build(OXTHcstak *hcsptr, OXTStack *sptr)
{
	OXTButton *bptr = (OXTButton *)OXTTemplatesGetButton()->clone(False, OP_NONE, false);
	bptr->parent = sptr;
	if (name != NULL)
		hc_setname(bptr, name);
	delete[] name;
	bptr->altid = id;
	bptr->obj_id = ++maxid;
	bptr->rect = rect;
	if (script != NULL)
	{
		OXTAutoStringRef t_script;
		if (hc_string(script, &t_script))
			bptr->setscript(*t_script);
		delete[] script;
	}
	name = script = NULL;
	bptr->flags &= ~(F_STYLE | F_DISPLAY_STYLE | F_ALIGNMENT | F_SHOW_ICON
	                 | F_TRAVERSAL_ON | F_SHOW_NAME | F_AUTO_HILITE
	                 | F_SHARED_HILITE | F_HILITE_MODE | F_ARM_MODE);
	bptr->family = atts & 0x0F;
	if (!(atts & HC_B_NOT_SHARED))
		bptr->flags |= F_SHARED_HILITE;
	if (atts & HC_B_SHOW_NAME)
		bptr->flags |= F_SHOW_NAME;
	if (atts & HC_B_AUTO_HILITE || bptr->family)
		bptr->flags |= F_AUTO_HILITE;
	if (atts & HC_B_INVISIBLE)
		bptr->flags &= ~F_VISIBLE;
	if (atts & HC_B_DISABLED)
		bptr->flags |= F_DISABLED;
	while (text != NULL)
	{
		OXTHctext *tptr = text->remove
		                 (text);
		if (!(bptr->flags & F_SHARED_HILITE) && tptr->cid != 0)
		{
			OXTCdata *newbdata = tptr->buildb();
			newbdata->appendto(bptr->bdata);
		}
		else
		{
			OXTStringRef t_menustring = nil;
			char *t_menu = tptr->buildm();
			if (!hc_string(t_menu != NULL ? t_menu : "", t_menustring))
			{
				OXTNoMemoryTellScript();
				t_menustring = OXTValueRetain(kOXTEmptyString);
			}
			delete[] t_menu;
			bptr->menustring . Reset(t_menustring);
			// OXT-Beyond: with the flag, as OXTButton::SetText has it: save
			// writes the text, and the choice of a pop-up menu, only then
			if (!OXTStringIsEmpty(t_menustring))
				bptr->flags |= F_MENU_STRING;
			else
				bptr->flags &= ~F_MENU_STRING;
			OXTValueRelease(t_menustring);
		}
		delete tptr;
	}
	switch (style)
	{
	case HC_BSTYLE_TRANS:
		bptr->flags |= F_RECTANGLE | F_3D;
		break;
	case HC_BSTYLE_OPAQUE:
		bptr->flags |= F_RECTANGLE | F_OPAQUE | F_3D | F_HILITE_FILL;
		break;
	case HC_BSTYLE_DEFAULT:
		bptr->flags |= F_DEFAULT;
		[[fallthrough]];
	case HC_BSTYLE_STANDARD:
		bptr->flags |= F_STANDARD | F_SHOW_BORDER | F_OPAQUE
		               | F_3D | F_HILITE_BOTH | F_ARM_BORDER;
		break;
	case HC_BSTYLE_RECT:
		bptr->flags |= F_RECTANGLE | F_SHOW_BORDER | F_OPAQUE
		               | F_3D | F_HILITE_BOTH | F_ARM_BORDER;
		break;
	case HC_BSTYLE_SHADOW:
		bptr->flags |= F_RECTANGLE | F_SHOW_BORDER | F_OPAQUE
		               | F_SHADOW | F_HILITE_BOTH;
		break;
	case HC_BSTYLE_ROUND:
		bptr->flags |=  F_ROUNDRECT | F_SHOW_BORDER | F_OPAQUE | F_HILITE_FILL;
		break;
	case HC_BSTYLE_CHECK:
		bptr->flags |= F_CHECK | F_3D;
		talign = HC_TALIGN_LEFT;
		icon = 0;
		break;
	case HC_BSTYLE_RADIO:
		bptr->flags |= F_RADIO | F_3D;
		talign = HC_TALIGN_LEFT;
		icon = 0;
		break;
	case HC_BSTYLE_OVAL:
		bptr->flags |= F_OVAL_BUTTON | F_HILITE_FILL;
		break;
	case HC_BSTYLE_POPUP:
		bptr->flags |= F_MENU | F_3D | F_SHOW_BORDER | F_OPAQUE
		               | F_ALIGN_CENTER | F_ARM_BORDER;
		bptr->menumode = WM_OPTION;
		talign = HC_TALIGN_LEFT;
		bptr->menuhistory = icon;
		bptr->labelwidth = titlewidth;
		// OXT-Beyond: with the flag, without which save leaves it out
		if (titlewidth != 0)
			bptr->flags |= F_LABEL_WIDTH;
		icon = 0;
		bptr->resetlabel();
		break;
	}
	switch (talign)
	{
	case HC_TALIGN_LEFT:
		bptr->flags |= F_ALIGN_LEFT;
		break;
	case HC_TALIGN_CENTER:
		bptr->flags |= F_ALIGN_CENTER;
		break;
	case HC_TALIGN_RIGHT:
		bptr->flags |= F_ALIGN_RIGHT;
		break;
	}
	uint4 iid = hcsptr->geticon(icon);
	if (iid != 0)
	{
		bptr->icons = new (nothrow) iconlist;
		memset(bptr->icons, 0, sizeof(iconlist));
		bptr->icons->iconids[CI_DEFAULT] = iid;	
		bptr->flags |= F_SHOW_ICON;

		// MW-2012-02-17: [[ LogFonts ]] Set the font attributes of the object.
		bptr -> setfontattrs(OXTSTR("textfont"), 9, FA_DEFAULT_STYLE);
		bptr -> fontheight = 12;
	}
	else
	{
		bptr->fontheight = heightfromsize(tsize);
		const char *fontname = hcsptr->getfont(tfont);
		if (fontname != NULL || tsize != HC_DEFAULT_TEXT_SIZE
		        || tstyle != FA_DEFAULT_STYLE)
		{
			if (fontname == NULL)
				fontname = HC_DEFAULT_TEXT_FONT;

			// MW-2012-02-17: [[ LogFonts ]] Set the font attributes of the object.
            OXTAutoStringRef t_fontname;
            OXTMust(OXTStringCreateWithCString(fontname, &t_fontname));
			bptr -> setfontattrs(*t_fontname, tsize, tstyle);
		}
	}
	if (hctstyle & HC_TSTYLE_OUTLINE)
	{
		bptr->ncolors = 1;
		// OXT-Beyond: an array of one, which OXTObject frees with delete[]
		bptr->colors = new (nothrow) OXTColor[1];
		bptr->colors[0].red = bptr->colors[0].green = bptr->colors[0].blue = MAXUINT2;
		bptr->colornames = new (nothrow) OXTStringRef[1];
		bptr->colornames[0] = nil;
		bptr->dflags |= DF_FORE_COLOR;
	}
	if (bptr->flags & F_SHARED_HILITE)
	{
		OXTCdata *newbdata = new (nothrow) OXTCdata(0);
		newbdata->setset(atts & HC_B_HILITED);
		newbdata->appendto(bptr->bdata);
	}
	return bptr;
}

OXTHcbmap::OXTHcbmap()
{
    m_name = OXTValueRetain(kOXTEmptyName);
	mask = nil;
	data = nil;
	visible = True;
	xhot = yhot = 1;
}

OXTHcbmap::~OXTHcbmap()
{
    OXTValueRelease(m_name);
	if (data != nil)
		OXTMemoryDeleteArray(data);
	if (mask != nil)
		OXTMemoryDeleteArray(mask);
}

void OXTHcbmap::setvisible(Boolean newvis)
{
	visible = newvis;
}

void OXTHcbmap::icon(uint4 inid, OXTNameRef inname, char *sptr, uint4 p_length)
{
	id = inid;
    OXTValueAssign(m_name, inname);
	rect.x = iconx;
	rect.y = icony;
	iconx += 32;
	if (iconx >= 512)
	{
		iconx = 0;
		icony += 32;
	}
	rect.width = rect.height = 32;
	// IM-2014-04-08: [[ Bug 12101 ]] Copy raw bitmap to data
	OXTMust(OXTMemoryNewArray(128, data));
		OXTMemoryCopy(data, sptr, OXTU_min(p_length, (uint4)128));
}

void OXTHcbmap::cursor(uint4 inid, OXTNameRef inname, char *sptr, uint4 p_length)
{
	id = inid;
    OXTValueAssign(m_name, inname);
	rect.x = cursorx;
	rect.y = cursory;
	cursorx += 16;
	if (cursorx >= 512)
	{
		cursorx = 0;
		cursory += 16;
	}
	rect.width = rect.height = 16;
	mrect = rect;
	// A CURS resource is 68 bytes: the image, the mask, then the hot spot.
	char t_curs[68];
	memset(t_curs, 0, sizeof(t_curs));
	memcpy(t_curs, sptr, OXTU_min(p_length, (uint4)sizeof(t_curs)));
	// IM-2014-04-08: [[ Bug 12101 ]] Copy raw bitmaps to data and mask
	// The cursor's rows are 2 bytes; the bitmaps here pad rows to 4.
	uint32_t t_stride = OXTHCBitmapStride(16);
	OXTMust(OXTMemoryNewArray(t_stride * 16, data) && OXTMemoryNewArray(t_stride * 16, mask));
	for (uint32_t y = 0 ; y < 16 ; y++)
	{
		memcpy(&data[y * t_stride], &t_curs[y * 2], 2);
		memcpy(&mask[y * t_stride], &t_curs[32 + y * 2], 2);
	}
	xhot = hc_get_uint2(&t_curs[64]);
	yhot = hc_get_uint2(&t_curs[66]);
}

// Read a BMAP rectangle (top, left, bottom, right) as the 32-pixel aligned
// rectangle its bitmap is stored in.
static OXTRectangle hc_read_bmap_rect(const char *sptr, OXTRectangle &r_exact)
{
	int4 t_top = hc_get_int2(&sptr[0]);
	int4 t_left = hc_get_int2(&sptr[2]);
	int4 t_bottom = hc_get_int2(&sptr[4]);
	int4 t_right = hc_get_int2(&sptr[6]);
	r_exact.x = t_left;
	r_exact.y = t_top;
	r_exact.width = OXTU_max(t_right - t_left, 0);
	r_exact.height = OXTU_max(t_bottom - t_top, 0);
	OXTRectangle t_rect;
	t_rect.x = t_left & 0xFFE0;
	t_rect.y = t_top;
	t_rect.width = OXTU_max((t_right - t_rect.x + 31) & 0xFFE0, 0);
	t_rect.height = r_exact.height;
	return t_rect;
}

// Whether a BMAP's aligned rectangle (hc_read_bmap_rect) holds its exact
// one, as it always does unless the edges wrapped around the 16-bit
// coordinates. An empty exact rectangle holds nothing to check.
static bool hc_bmap_rect_holds(const OXTRectangle &p_rect, const OXTRectangle &p_exact)
{
	if (p_exact.width == 0 || p_exact.height == 0)
		return true;
	return int32_t(p_exact.x) >= int32_t(p_rect.x) &&
	       int32_t(p_exact.x) + int32_t(p_exact.width) <= int32_t(p_rect.x) + int32_t(p_rect.width);
}

// A picture that can't be made is left out of the stack, and the hcImportStat says so. If a damaged
// block says that it is larger than any card, that is all. Otherwise there is not enough memory now,
// and the script is told
void OXTHcbmap::toobig(void)
{
	hcstat_append("Error: BMAP id %d is too big to convert", (int)id);

	// (HyperCard's largest card is 1280 by 1280, and a row of a picture ends at a multiple of 32)
	const uint2 kLargest = 1280 + 64;
	if (rect.width <= kLargest && rect.height <= kLargest &&
		mrect.width <= kLargest && mrect.height <= kLargest)
		OXTNoMemoryTellScript();
}

IO_stat OXTHcbmap::parse(char *sptr, uint4 p_size)
{
	// version 1 blocks have no filler after the id, so every field is 4
	// bytes earlier
	uint4 t_shift = version == 1 ? 4 : 0;
	if (p_size < 64 - t_shift)
		return IO_ERROR;
	id = hc_get_uint4(&sptr[8]);
	maxid = OXTU_max(id, maxid);
	OXTRectangle t_exact_mask, t_exact_rect;
	mrect = hc_read_bmap_rect(&sptr[32 - t_shift], t_exact_mask);
	rect = hc_read_bmap_rect(&sptr[40 - t_shift], t_exact_rect);
	// A rectangle on a card is far inside the 16-bit coordinates. One whose
	// aligned rectangle does not hold it wrapped around them, which only a
	// damaged block does: its planes would be filled and merged past the
	// memory made for them (a damaged stack crashed the import).
	if (!hc_bmap_rect_holds(mrect, t_exact_mask) || !hc_bmap_rect_holds(rect, t_exact_rect))
	{
		hcstat_append("Error: BMAP id %d has a damaged rectangle", (int)id);
		return IO_ERROR;
	}
	uint4 masksize = hc_get_uint4(&sptr[56 - t_shift]);
	uint4 datasize = hc_get_uint4(&sptr[60 - t_shift]);
	uint4 offset = 64 - t_shift;
	if (masksize > p_size - offset)
		masksize = p_size - offset;
	// IM-2014-04-08: [[ Bug 12101 ]] Decode bitmap to mask
	if (masksize != 0 && mrect.width != 0 && mrect.height != 0)
	{
		if (!convert_hcbitmap_data((uint1 *)&sptr[offset], masksize, mrect.width, mrect.height, mrect.y, mask))
		{
			toobig();
			return IO_NORMAL;
		}
	}
	else if (t_exact_mask.width != 0 && t_exact_mask.height != 0)
	{
		// A mask rectangle with no mask data is an opaque rectangle: the
		// white of the picture inside it hides what is behind it.
		uint32_t t_stride = OXTHCBitmapStride(mrect.width);
		if (!OXTMemoryNewArray(t_stride * mrect.height, mask))
		{
			toobig();
			return IO_NORMAL;
		}
		else
		{
			uint32_t t_from = t_exact_mask.x - mrect.x;
			uint32_t t_to = t_from + t_exact_mask.width;
			for (uint32_t y = 0 ; y < mrect.height ; y++)
				for (uint32_t x = t_from ; x < t_to ; x++)
					mask[y * t_stride + (x >> 3)] |= 0x80 >> (x & 7);
		}
	}
	offset += masksize;
	if (datasize > p_size - offset)
		datasize = p_size - offset;
	// IM-2014-04-08: [[ Bug 12101 ]] Decode bitmap to data
	if (rect.width != 0 && rect.height != 0)
	{
		if (!convert_hcbitmap_data((uint1 *)&sptr[offset], datasize, rect.width, rect.height, rect.y, data))
			toobig();
	}
	else if (mask != nil)
	{
		// a picture that is only white: no black pixels, in the mask's area
		rect = mrect;
		if (!OXTMemoryNewArray(OXTHCBitmapStride(rect.width) * rect.height, data))
			toobig();
	}
	return IO_NORMAL;
}

void OXTImageBitmapApplyPlane(OXTImageBitmap *p_dst, uint8_t *p_src, uindex_t p_src_stride, uint32_t p_value);
void surface_merge_with_mask(void *p_pixels, uint4 p_pixel_stride, void *p_mask, uint4 p_mask_stride, uint4 p_offset, uint4 p_width, uint4 p_height);
OXTControl *OXTHcbmap::build()
{
	if (data == nil)
		return nil;

	uint8_t *data2;
	data2 = nil;

	if (mask == nil)
	{
		// IM-2014-04-08: [[ Bug 12101 ]] Use data bitmap as mask if not given
		if (!OXTMemoryAllocateCopy(data, rect.height * OXTHCBitmapStride(rect.width), mask))
		{
			toobig();
			return nil;
		}
        mrect = rect;
	}
	else
	{
		// The union of the two planes' rectangles, worked out in 32 bits:
		// OXTU_union_rect's 16-bit sums wrapped for a damaged block's
		// rectangles far apart, and the planes were copied into a union
		// too small for them. Rectangles on a card give the same union
		// either way.
		OXTRectangle trect;
		if (mrect.width == 0 || mrect.height == 0)
			trect = rect;
		else if (rect.width == 0 || rect.height == 0)
			trect = mrect;
		else
		{
			int32_t t_left = OXTU_min(int32_t(mrect.x), int32_t(rect.x));
			int32_t t_top = OXTU_min(int32_t(mrect.y), int32_t(rect.y));
			int32_t t_right = OXTU_max(int32_t(mrect.x) + int32_t(mrect.width), int32_t(rect.x) + int32_t(rect.width));
			int32_t t_bottom = OXTU_max(int32_t(mrect.y) + int32_t(mrect.height), int32_t(rect.y) + int32_t(rect.height));
			if (t_right - t_left > UINT16_MAX || t_bottom - t_top > UINT16_MAX)
			{
				hcstat_append("Error: BMAP id %d has a damaged rectangle", (int)id);
				return nil;
			}
			trect = OXTU_make_rect(t_left, t_top, t_right - t_left, t_bottom - t_top);
		}
		// A picture bigger than an image can be (4 GiB of pixels; no card
		// comes near it) is left out before its planes are copied into one.
		if (uint64_t(trect.width) * 4 * trect.height > UINT32_MAX)
		{
			toobig();
			return nil;
		}

		uint32_t t_stride;
		t_stride = OXTHCBitmapStride(trect.width);

		uint32_t t_bytes;
		t_bytes = t_stride * trect.height;

		if (!OXTU_equal_rect(trect, mrect))
		{
			// IM-2014-04-08: [[ Bug 12101 ]] Resize mask bitmap to new size
			uint8_t *t_newmask;
			t_newmask = nil;

			// (the copies below were made into a failed allocation)
			if (!OXTMemoryNewArray(t_bytes, t_newmask))
			{
				toobig();
				return nil;
			}

			uint32_t t_mask_stride;
			t_mask_stride = OXTHCBitmapStride(mrect.width);

			uint4 sbpl = t_mask_stride;
			uint4 offset = (mrect.y - trect.y) * t_stride + (mrect.x - trect.x) / 8;
			for (uint32_t i = 0 ; i < mrect.height ; i++)
				OXTMemoryCopy(&t_newmask[i * t_stride + offset], &mask[i * sbpl], sbpl);
			OXTMemoryDeleteArray(mask);
			mask = t_newmask;
			mrect = trect;
		}

		if (!OXTU_equal_rect(trect, rect))
		{
			// IM-2014-04-08: [[ Bug 12101 ]] Resize data bitmap to new size
			uint8_t* t_newdata;
			t_newdata = nil;

			if (!OXTMemoryNewArray(t_bytes, t_newdata))
			{
				toobig();
				return nil;
			}

			uint4 sbpl = OXTHCBitmapStride(rect.width);
			uint4 offset = (rect.y - trect.y) * t_stride + (rect.x - trect.x) / 8;
			for (uint32_t i = 0 ; i < rect.height ; i++)
				OXTMemoryCopy(&t_newdata[i * t_stride + offset], &data[i * sbpl], sbpl);
			OXTMemoryDeleteArray(data);
			data = t_newdata;
			rect = trect;
		}

		// IM-2014-04-08: [[ Bug 12101 ]] Make bits set in data opaque in mask
		uint4 bytes = t_bytes;
		uint1 *sptr = data;
		uint1 *dptr = mask;
		while (bytes--)
			*dptr++ |= *sptr++;

		// IM-2014-04-08: [[ Bug 12101 ]] Extract bits set in mask but not in data - these will be opaque white in final image
		if (!OXTMemoryAllocateCopy(mask, t_bytes, data2))
		{
			toobig();
			return nil;
		}
		bytes = t_bytes;
		sptr = data;
		dptr = data2;
		while (bytes--)
			*dptr++ ^= *sptr++;
	}

	// A picture too big to make (a damaged block's: no card is that big)
	// is left out. The planes used to be drawn into the bitmap that could
	// not be made, which crashed the import.
	OXTImageBitmap *t_bitmap = nil;
	if (!OXTImageBitmapCreate(rect.width, rect.height, t_bitmap))
	{
		toobig();
		if (data2 != nil)
			OXTMemoryDeleteArray(data2);
		return nil;
	}

	uint32_t t_stride;
	t_stride = OXTHCBitmapStride(rect.width);

	OXTImageCompressedBitmap *t_compressed = nil;
	// set first plane to opaque black
	OXTImageBitmapApplyPlane(t_bitmap, data, t_stride, 0xFF000000);
	// set second plane to opaque white
	if (data2 != nil)
		OXTImageBitmapApplyPlane(t_bitmap, data2, t_stride, 0xFFFFFFFF);
	if (mask != nil)
	{
		surface_merge_with_mask(t_bitmap->data, t_bitmap->stride, mask, t_stride, 0, rect.width, rect.height);
		OXTImageBitmapCheckTransparency(t_bitmap);
	}

	// OXT-Beyond: compressing the bitmap can fail too, when memory runs out
	// (a damaged block's picture of a billion or so pixels, whose bitmap was
	// only just made), and the image was then set to the compressed picture
	// that was never made, which crashed the import. Such a picture is left
	// out, as one too big to make is above. (The image is made only now, so
	// that nothing is left of it.)
	bool t_compressed_ok = OXTImageCompress(t_bitmap, false, t_compressed);
	OXTImageFreeBitmap(t_bitmap);
	if (!t_compressed_ok)
	{
		toobig();
		OXTImageFreeCompressedBitmap(t_compressed);
		if (data2 != nil)
			OXTMemoryDeleteArray(data2);
		return nil;
	}

	OXTImage *iptr = (OXTImage *)OXTTemplatesGetImage()->clone(False, OP_NONE, false);

	iptr->obj_id = id;
	iptr->rect = rect;
	if (!visible)
		iptr->flags &= ~F_VISIBLE;
	iptr->flags |= OXTscreen->getpad() >> 3;
	iptr->flags |= F_RLE;

	OXTOrTellIfNoMemory(iptr->setcompressedbitmap(t_compressed));
	OXTImageFreeCompressedBitmap(t_compressed);

	if (mask != nil)
		OXTMemoryDeleteArray(mask);
	if (data != nil)
		OXTMemoryDeleteArray(data);
	if (data2 != nil)
		OXTMemoryDeleteArray(data2);

	mask = data = data2 = nil;

	iptr->setname(m_name);
	iptr->xhot = xhot;
	iptr->yhot = yhot;
	return iptr;
}

OXTHcpict::OXTHcpict()
{
	m_name = OXTValueRetain(kOXTEmptyName);
	id = 0;
	pixels = NULL;
	width = height = 0;
}

OXTHcpict::~OXTHcpict()
{
	OXTValueRelease(m_name);
	delete[] pixels;
}

// An image of the picture, named after the resource ("PICT <id>" if it has
// no name), hidden like the icons: HyperCard showed a PICT only when a
// script or an external asked for it.
OXTControl *OXTHcpict::build(uint4 p_id, bool p_keep, int p_ink)
{
	if (pixels == NULL)
		return NULL;
	OXTImageBitmap *t_bitmap = nil;
	if (!OXTImageBitmapCreate(width, height, t_bitmap))
		return NULL;
	for (uint32_t y = 0 ; y < height ; y++)
	{
		uint32_t *t_row = (uint32_t *)((uint8_t *)t_bitmap->data + y * t_bitmap->stride);
		for (uint32_t x = 0 ; x < width ; x++)
		{
			uint32_t v = pixels[y * width + x];
			t_row[x] = OXTGPixelPackNative((v >> 16) & 0xFF, (v >> 8) & 0xFF, v & 0xFF, (v >> 24) & 0xFF);
		}
	}
	// (decoded pictures are opaque; AddColor's layers are not)
	OXTImageBitmapCheckTransparency(t_bitmap);
	OXTImageCompressedBitmap *t_compressed = nil;
	bool t_compressed_ok = OXTImageCompress(t_bitmap, false, t_compressed);
	OXTImageFreeBitmap(t_bitmap);
	if (!t_compressed_ok)
		return NULL;
	OXTImage *iptr = (OXTImage *)OXTTemplatesGetImage()->clone(False, OP_NONE, false);
	iptr->obj_id = p_id;
	OXTRectangle t_rect;
	t_rect.x = 0;
	t_rect.y = 0;
	t_rect.width = (uint2)width;
	t_rect.height = (uint2)height;
	iptr->rect = t_rect;
	OXTOrTellIfNoMemory(iptr->setcompressedbitmap(t_compressed));
	OXTImageFreeCompressedBitmap(t_compressed);
	if (p_ink >= 0)
		iptr->ink = (uint1)p_ink;
	if (OXTNameIsEmpty(m_name))
	{
		OXTAutoStringRef t_name;
		OXTNewAutoNameRef t_named;
		if (OXTStringFormat(&t_name, "PICT %u", id) && OXTNameCreate(*t_name, &t_named))
			iptr->setname(*t_named);
	}
	else
		iptr->setname(m_name);
	if (!p_keep)
	{
		delete[] pixels;
		pixels = NULL;
	}
	return iptr;
}

OXTHcplte::OXTHcplte()
{
	m_name = OXTValueRetain(kOXTEmptyName);
	id = 0;
	data = NULL;
	size = 0;
}

OXTHcplte::~OXTHcplte()
{
	OXTValueRelease(m_name);
	delete[] data;
}

// The script of a palette substack. A click on one of its buttons does what
// HyperCard did: it records the button as the palette's hilited button
// (HyperCard's "the hilitedButton of window", which is the custom property
// uHCHilitedButton here: hilitedButton is a group property in this engine)
// and sends the button's message to the current card of the stack the
// palette belongs to. "the enabledButton_<n>" of the palette enables or
// disables its nth button.
static const char *kHcPaletteScript =
	"-- HyperCard palette (PLTE resource), made by the HyperCard importer\n"
	"on mouseUp\n"
	"   if word 1 of the name of the target is not \"button\" then pass mouseUp\n"
	"   local tMessage, tDefault\n"
	"   set the uHCHilitedButton of me to the number of the target\n"
	"   put the uHCMessage of the target into tMessage\n"
	"   if tMessage is empty then exit mouseUp\n"
	"   -- a command (put, go, set...) runs as if typed in the message box;\n"
	"   -- anything else is a message to the card\n"
	"   -- \"this card\" and \"this stack\" are the stack beneath the palette,\n"
	"   -- as in HyperCard, not the palette itself\n"
	"   if word 1 of tMessage is among the lines of the commandNames then\n"
	"      put the defaultStack into tDefault\n"
	"      set the defaultStack to the mainStack of me\n"
	"      do tMessage\n"
	"      -- (a one-line if here would take the else below as its own)\n"
	"      if there is a stack tDefault then\n"
	"         set the defaultStack to tDefault\n"
	"      end if\n"
	"   else\n"
	"      send tMessage to this card of stack (the mainStack of me)\n"
	"   end if\n"
	"end mouseUp\n";

// A PLTE resource: the PICT's id, the top left of its frame (the buttons'
// rectangles are in the picture's coordinates), and its buttons, each a
// rectangle, two bytes of flags and the message as a Pascal string padded
// to an even length. (Read from HyperCard 2.x's palettes: there is no
// published description of the resource.)
OXTStack *OXTHcplte::build(OXTHcstak *hcsptr, OXTStack *p_main)
{
	const char *t_data = (const char *)data;
	uint2 t_pict_id = hc_get_uint2(&t_data[8]);
	int2 t_origin_v = hc_get_int2(&t_data[10]);
	int2 t_origin_h = hc_get_int2(&t_data[12]);
	uint2 t_count = hc_get_uint2(&t_data[22]);
	OXTHcpict *t_pict = NULL;
	if (hcsptr->pictures != NULL)
	{
		OXTHcpict *t_each = hcsptr->pictures;
		do
		{
			if (t_each->id == t_pict_id)
				t_pict = t_each;
			t_each = t_each->next();
		}
		while (t_each != hcsptr->pictures && t_pict == NULL);
	}
	if (t_pict == NULL || t_pict->pixels == NULL)
	{
		OXTAutoStringRefAsCString t_name_str;
		OXTMust(t_name_str.Lock(OXTNameGetString(m_name)));
		hcstat_append("Not converting PLTE id %5d \"%s\": no PICT %d", id, *t_name_str, t_pict_id);
		return NULL;
	}

	// a substack of the imported stack, as "set the mainStack" makes one
	OXTStack *t_pal = OXTTemplatesGetStack()->clone();
	OXTdispatcher->removestack(t_pal);
	if (p_main->substacks == NULL)
		p_main->extraopen(true);
	t_pal->appendto(p_main->substacks);
	t_pal->setparent(p_main);
	t_pal->setname(m_name);
	OXTCard *t_made_cards = t_pal->cards;
	t_pal->cards = NULL;
	t_pal->curcard = NULL;
	// (a card a newStack handler made, as in OXTHcstak::build)
	while (t_made_cards != NULL)
	{
		OXTCard *t_card = t_made_cards->remove(t_made_cards);
		OXTRecentCardsForgetCard(t_card);
		t_pal->uncacheobjectbyid(t_card);
		t_card->removereferences();
		t_card->scheduledelete(false);
	}
	t_pal->rect.width = (uint2)t_pict->width;
	t_pal->rect.height = (uint2)t_pict->height;

	uint4 t_next_id = 1000;
	OXTCard *t_card = OXTTemplatesGetCard()->clone(False, False);
	t_card->obj_id = t_next_id++;
	t_card->setparent(t_pal);
	t_card->appendto(t_pal->cards);
	t_pal->curcard = t_card;

	OXTControl *t_image = t_pict->build(t_next_id++, true);
	if (t_image != NULL)
	{
		t_image->setparent(t_pal);
		t_image->appendto(t_pal->controls);
		OXTObjptr *t_optr = new (nothrow) OXTObjptr;
		t_optr->setparent(t_card);
		t_optr->setid(t_image->getid());
		t_optr->appendto(t_card->objptrs);
	}

	// OXT-Beyond: the buttons the resource has room for, which is t_count
	// of a resource that is whole
	uint2 t_made = 0;
	uint4 t_at = 24;
	for (uint2 i = 0 ; i < t_count ; i++)
	{
		if (t_at + 11 > size)
			break;
		OXTRectangle t_rect;
		int2 t_top = hc_get_int2(&t_data[t_at]);
		int2 t_left = hc_get_int2(&t_data[t_at + 2]);
		int2 t_bottom = hc_get_int2(&t_data[t_at + 4]);
		int2 t_right = hc_get_int2(&t_data[t_at + 6]);
		uint1 t_length = (uint1)t_data[t_at + 10];
		if (t_at + 11 + t_length > size)
			break;
		t_made++;
		char *t_raw = new (nothrow) char[t_length + 1];
		memcpy(t_raw, &t_data[t_at + 11], t_length);
		t_raw[t_length] = '\0';
		t_at += 11 + t_length;
		if (t_at & 1)
			t_at++;
		t_rect.x = t_left - t_origin_h;
		t_rect.y = t_top - t_origin_v;
		t_rect.width = t_right > t_left ? (uint2)(t_right - t_left) : 0;
		t_rect.height = t_bottom > t_top ? (uint2)(t_bottom - t_top) : 0;

		OXTButton *t_button = (OXTButton *)OXTTemplatesGetButton()->clone(False, OP_NONE, false);
		t_button->obj_id = t_next_id++;
		t_button->rect = t_rect;
		t_button->flags &= ~(F_STYLE | F_SHOW_NAME | F_SHOW_BORDER | F_OPAQUE | F_3D | F_AUTO_HILITE | F_SHOW_ICON);
		t_button->flags |= F_RECTANGLE;
		// the message, without the spaces HyperCard's palette editor put
		// before it
		char *t_start = t_raw;
		while (*t_start == ' ' || *t_start == '\t')
			t_start++;
		char *t_end = t_start + strlen(t_start);
		while (t_end > t_start && (t_end[-1] == ' ' || t_end[-1] == '\t' || t_end[-1] == '\r'))
			*--t_end = '\0';
		OXTAutoStringRef t_message;
		char *t_converted = convert_string(t_start);
		delete[] t_raw;
		OXTAutoArrayRef t_props;
		if (hc_string(t_converted, &t_message) && OXTArrayCreateMutable(&t_props)
		    && OXTArrayStoreValue(*t_props, false, OXTNAME("uHCMessage"), *t_message))
		{
			OXTExecContext ctxt(t_button, nil, nil);
			t_button->SetCustomProperties(ctxt, *t_props);
		}
		delete[] t_converted;
		t_button->setparent(t_pal);
		((OXTControl *)t_button)->appendto(t_pal->controls);
		OXTObjptr *t_optr = new (nothrow) OXTObjptr;
		t_optr->setparent(t_card);
		t_optr->setid(t_button->getid());
		t_optr->appendto(t_card->objptrs);
	}

	// the script, with enabledButton_1 to _<n>
	OXTAutoStringRef t_script;
	bool t_whole;
	t_whole = OXTStringMutableCopy(OXTSTR(kHcPaletteScript), &t_script);
	// OXT-Beyond: for the buttons there are. A damaged resource that says
	// it has 65535 never ended here (i <= t_count held for every uint2),
	// and one that says thousands it has no room for made a script of as
	// many handlers; a whole resource's script is as before
	for (uint4 i = 1 ; t_whole && i <= t_made ; i++)
		t_whole = OXTStringAppendFormat(*t_script,
		    "getProp enabledButton_%d\n   return the enabled of button %d of me\nend enabledButton_%d\n"
		    "setProp enabledButton_%d pValue\n   set the enabled of button %d of me to pValue\nend enabledButton_%d\n",
		    i, i, i, i, i, i);
	if (OXTOrTellScript(t_whole))
		t_pal->setscript(*t_script);
	t_pal->obj_id = t_next_id;
	return t_pal;
}

OXTHcaddcolor::OXTHcaddcolor()
{
	id = 0;
	card = false;
	data = NULL;
	size = 0;
	layer = NULL;
	cptr = NULL;
	cafter = NULL;
	gptr = NULL;
	gafter = NULL;
}

OXTHcaddcolor::~OXTHcaddcolor()
{
	delete[] data;
	delete layer;
}

// Fill p_rect of an AddColor layer with a colour, with AddColor's bevel: a
// lighter top and left edge and a darker bottom and right one, p_bevel
// pixels wide
static void hc_addcolor_fill(uint32_t *p_pixels, uint32_t p_width, uint32_t p_height,
                             int32_t p_top, int32_t p_left, int32_t p_bottom, int32_t p_right,
                             int32_t p_bevel, const uint1 *p_rgb)
{
	uint32_t r = p_rgb[0], g = p_rgb[2], b = p_rgb[4];
	uint32_t t_colour = 0xFF000000 | (r << 16) | (g << 8) | b;
	uint32_t t_light = 0xFF000000 | ((r + (255 - r) / 2) << 16) | ((g + (255 - g) / 2) << 8) | (b + (255 - b) / 2);
	uint32_t t_dark = 0xFF000000 | ((r / 2) << 16) | ((g / 2) << 8) | (b / 2);
	if (p_bevel < 0 || p_bevel > 64)
		p_bevel = 0;
	for (int32_t y = OXTU_max(p_top, 0) ; y < OXTU_min(p_bottom, (int32_t)p_height) ; y++)
		for (int32_t x = OXTU_max(p_left, 0) ; x < OXTU_min(p_right, (int32_t)p_width) ; x++)
		{
			uint32_t t_pixel = t_colour;
			int32_t t_from_top = y - p_top, t_from_left = x - p_left;
			int32_t t_from_bottom = p_bottom - 1 - y, t_from_right = p_right - 1 - x;
			if (OXTU_min(t_from_bottom, t_from_right) < p_bevel)
				t_pixel = t_dark;
			if (OXTU_min(t_from_top, t_from_left) < p_bevel && OXTU_min(t_from_top, t_from_left) <= OXTU_min(t_from_bottom, t_from_right))
				t_pixel = t_light;
			p_pixels[y * p_width + x] = t_pixel;
		}
}

// Draw an HCcd or HCbg resource into a layer the size of the card. Each
// entry is a type byte (high bit set: hidden), then for a button (1) or a
// field (2) its id, the bevel and the colour as three 16-bit components;
// for a rectangle (3) the rectangle, the bevel and the colour; for a
// picture from a PICT resource (4) or a file (5) the rectangle, a
// transparent flag (white is not drawn) and the name as a Pascal string.
bool OXTHcaddcolor::draw(OXTHcstak *hcsptr, OXTHcbutton *p_buttons, OXTHcfield *p_fields)
{
	uint32_t t_width = hcsptr->rect.width, t_height = hcsptr->rect.height;
	if (data == NULL || t_width == 0 || t_height == 0 || layer != NULL)
		return false;
	uint32_t *t_pixels = new (nothrow) uint32_t[t_width * t_height];
	if (t_pixels == NULL)
		return false;
	memset(t_pixels, 0, t_width * t_height * sizeof(uint32_t));
	const char *t_where = card ? "card" : "bkgnd";
	bool t_drawn = false;
	uint4 t_pos = 0;
	while (t_pos < size)
	{
		uint1 t_type = data[t_pos] & 0x7F;
		bool t_hidden = (data[t_pos] & 0x80) != 0;
		t_pos++;
		if (t_type == 1 || t_type == 2)
		{
			if (t_pos + 10 > size)
				break;
			uint2 t_part = hc_get_uint2((const char *)&data[t_pos]);
			int2 t_bevel = hc_get_int2((const char *)&data[t_pos + 2]);
			const uint1 *t_rgb = &data[t_pos + 4];
			t_pos += 10;
			if (t_hidden)
				continue;
			OXTRectangle t_rect;
			bool t_found = false;
			if (t_type == 1 && p_buttons != NULL)
			{
				OXTHcbutton *t_each = p_buttons;
				do
				{
					if (t_each->id == t_part)
					{
						t_rect = t_each->rect;
						t_found = true;
					}
					t_each = t_each->next();
				}
				while (t_each != p_buttons && !t_found);
			}
			if (t_type == 2 && p_fields != NULL)
			{
				OXTHcfield *t_each = p_fields;
				do
				{
					if (t_each->id == t_part)
					{
						t_rect = t_each->rect;
						t_found = true;
					}
					t_each = t_each->next();
				}
				while (t_each != p_fields && !t_found);
			}
			if (!t_found)
				continue;
			hc_addcolor_fill(t_pixels, t_width, t_height, t_rect.y, t_rect.x,
			                 t_rect.y + t_rect.height, t_rect.x + t_rect.width, t_bevel, t_rgb);
			t_drawn = true;
		}
		else if (t_type == 3)
		{
			if (t_pos + 16 > size)
				break;
			const char *t_entry = (const char *)&data[t_pos];
			int2 t_bevel = hc_get_int2(&t_entry[8]);
			t_pos += 16;
			if (t_hidden)
				continue;
			hc_addcolor_fill(t_pixels, t_width, t_height, hc_get_int2(&t_entry[0]), hc_get_int2(&t_entry[2]),
			                 hc_get_int2(&t_entry[4]), hc_get_int2(&t_entry[6]), t_bevel, &data[t_pos - 6]);
			t_drawn = true;
		}
		else if (t_type == 4 || t_type == 5)
		{
			if (t_pos + 10 > size || t_pos + 10 + data[t_pos + 9] > size)
				break;
			const char *t_entry = (const char *)&data[t_pos];
			int32_t t_top = hc_get_int2(&t_entry[0]), t_left = hc_get_int2(&t_entry[2]);
			int32_t t_bottom = hc_get_int2(&t_entry[4]), t_right = hc_get_int2(&t_entry[6]);
			bool t_transparent = t_entry[8] != 0;
			uint1 t_name_length = data[t_pos + 9];
			char t_name[256];
			memcpy(t_name, &t_entry[10], t_name_length);
			t_name[t_name_length] = '\0';
			t_pos += 10 + t_name_length;
			if (t_hidden)
				continue;
			OXTHcpict *t_pict = NULL;
			if (t_type == 4 && hcsptr->pictures != NULL)
			{
				OXTAutoStringRef t_mac_name;
				OXTNewAutoNameRef t_wanted;
				if (OXTStringCreateWithNativeChars((const char_t *)t_name, t_name_length, &t_mac_name)
				    && OXTNameCreate(*t_mac_name, &t_wanted))
				{
					OXTHcpict *t_each = hcsptr->pictures;
					do
					{
						if (t_each->pixels != NULL && OXTNameIsEqualToCaseless(t_each->m_name, *t_wanted))
							t_pict = t_each;
						t_each = t_each->next();
					}
					while (t_each != hcsptr->pictures && t_pict == NULL);
				}
			}
			if (t_pict == NULL)
			{
				hcstat_append("AddColor picture %s \"%s\" on %s id %d not drawn: %s", t_type == 4 ? "resource" : "file",
				              t_name, t_where, (int)id, t_type == 4 ? "no such PICT" : "a file outside the stack");
				continue;
			}
			for (int32_t y = OXTU_max(t_top, 0) ; y < OXTU_min(OXTU_min(t_bottom, t_top + (int32_t)t_pict->height), (int32_t)t_height) ; y++)
				for (int32_t x = OXTU_max(t_left, 0) ; x < OXTU_min(OXTU_min(t_right, t_left + (int32_t)t_pict->width), (int32_t)t_width) ; x++)
				{
					uint32_t t_pixel = t_pict->pixels[(y - t_top) * t_pict->width + (x - t_left)];
					if (t_transparent && (t_pixel & 0xFFFFFF) == 0xFFFFFF)
						continue;
					t_pixels[y * t_width + x] = t_pixel | 0xFF000000;
				}
			t_drawn = true;
		}
		else
		{
			hcstat_append("AddColor data on %s id %d not read past an entry of type %d", t_where, (int)id, (int)t_type);
			break;
		}
	}
	if (!t_drawn)
	{
		delete[] t_pixels;
		return false;
	}
	layer = new (nothrow) OXTHcpict;
	if (layer == NULL)
	{
		delete[] t_pixels;
		return false;
	}
	layer->pixels = t_pixels;
	layer->width = t_width;
	layer->height = t_height;
	OXTValueAssign(layer->m_name, OXTNAME("HC AddColor"));
	return true;
}

OXTHccard::OXTHccard()
{
	name = NULL;
	script = NULL;
	objects = NULL;
	hcbuttons = NULL;
	hcfields = NULL;
	hctexts = NULL;
}

OXTHccard::~OXTHccard()
{
	delete[] name;
	delete[] script;
	delete[] objects;
	while (hcbuttons != NULL)
	{
		OXTHcbutton *bptr = hcbuttons->remove
		                   (hcbuttons);
		delete bptr;
	}
	while (hcfields != NULL)
	{
		OXTHcfield *fptr = hcfields->remove
		                  (hcfields);
		delete fptr;
	}
	while (hctexts != NULL)
	{
		OXTHctext *fptr = hctexts->remove
		                 (hctexts);
		delete fptr;
	}
}

// Parse the parts, contents, name and script of a card or background
// block. p_offset is the offset of the first part. Every record is checked
// against the block size: a record that would run past the end stops the
// parse there, keeping what was read before it.
static void hc_parse_layer(char *sptr, uint4 p_size, uint4 p_offset, uint2 &x_nobjects, uint2 p_ntext,
                           uint4 p_cid, uint2 *&r_objects, OXTHcbutton *&x_buttons, OXTHcfield *&x_fields,
                           OXTHctext *&x_texts, char *&r_name, char *&r_script)
{
	uint4 offset = p_offset;
	uint2 t_wanted = x_nobjects;
	x_nobjects = 0;
	if (t_wanted)
	{
		r_objects = hc_make<uint2>(t_wanted);
		if (r_objects == nullptr)
			return;
	}
	uint2 i;
	// (Without room for more, readblocks has the stack refused)
	for (i = 0 ; i < t_wanted && OXTMemoryHasRoom() ; i++)
	{
		if (offset > p_size || p_size - offset < 30)
		{
			hcstat_append("Error: part %d of block %d runs past its end", (int)i + 1, (int)p_cid);
			break;
		}
		uint4 t_part_size = hc_get_uint2(&sptr[offset]);
		if (t_part_size < 30 || t_part_size > p_size - offset)
		{
			hcstat_append("Error: part %d of block %d has a bad size (%d)", (int)i + 1, (int)p_cid, (int)t_part_size);
			break;
		}
		uint2 t_type = uint1(sptr[offset + 4]);
		r_objects[x_nobjects++] = t_type;
		switch (t_type)
		{
		case HC_OTYPE_BUTTON:
			{
				OXTHcbutton *newbutton = new (nothrow) OXTHcbutton;
				newbutton->appendto(x_buttons);
				newbutton->parse(&sptr[offset], t_part_size);
			}
			break;
		case HC_OTYPE_FIELD:
			{
				OXTHcfield *newfield = new (nothrow) OXTHcfield;
				newfield->appendto(x_fields);
				newfield->parse(&sptr[offset], t_part_size);
			}
			break;
		default:
			hcstat_append("Error: unknown object type %x", t_type);
			break;
		}
		offset += t_part_size;
	}
	while (p_ntext-- && OXTMemoryHasRoom())
	{
		if (offset >= p_size)
		{
			hcstat_append("Error: the text of block %d runs past its end", (int)p_cid);
			break;
		}
		OXTHctext *newtext = new (nothrow) OXTHctext;
		newtext->cid = p_cid;
		newtext->appendto(x_texts);
		uint4 t_length = 0;
		if (newtext->parse(&sptr[offset], p_size - offset, t_length) != IO_NORMAL || t_length == 0)
			break;
		offset += t_length;
	}
	if (offset < p_size)
		hc_read_name_and_script(&sptr[offset], p_size - offset, 1, r_name, r_script);
}

IO_stat OXTHccard::parse(char *sptr, uint4 p_size)
{
	// version 1 blocks have no filler after the id
	uint4 t_shift = version == 1 ? 4 : 0;
	if (p_size < 54 - t_shift)
		return IO_ERROR;
	id = hc_get_uint4(&sptr[8]);
	maxid = OXTU_max(id, maxid);
	bmapid = hc_get_uint4(&sptr[16 - t_shift]);
	atts = uint1(sptr[20 - t_shift]);
	bkgdid = hc_get_uint4(&sptr[36 - t_shift]);
	nobjects = hc_get_uint2(&sptr[40 - t_shift]);
	uint2 ntext = hc_get_uint2(&sptr[48 - t_shift]);
	hc_parse_layer(sptr, p_size, 54 - t_shift, nobjects, ntext, id, objects, hcbuttons, hcfields, hctexts, name, script);
	return IO_NORMAL;
}

OXTCard *OXTHccard::build(OXTHcstak *hcsptr, OXTStack *sptr)
{
	OXTObjptr *newoptr;
	OXTCard *cptr = OXTTemplatesGetCard()->clone(False, False);
	cptr->obj_id = id;
	if (name != NULL)
		hc_setname(cptr, name);
	delete[] name;
	if (script != NULL)
	{
		OXTAutoStringRef t_script;
		if (hc_string(script, &t_script))
			cptr->setscript(*t_script);
		delete[] script;
	}
	name = script = NULL;
	if (atts & HC_BC_DONT_SEARCH)
		cptr->flags |= F_C_DONT_SEARCH;
	if (atts & HC_BC_CANT_DELETE)
		cptr->flags |= F_C_CANT_DELETE;
	newoptr = new (nothrow) OXTObjptr;
	newoptr->setparent(cptr);
	newoptr->setid(bkgdid);
	newoptr->appendto(cptr->objptrs);
	if (bmapid != 0)
	{
		newoptr = new (nothrow) OXTObjptr;
		newoptr->setparent(cptr);
		newoptr->setid(bmapid);
		newoptr->appendto(cptr->objptrs);
		OXTHcbmap *bmptr = hcsptr->getbmap(bmapid);
		if (bmptr != NULL)
			bmptr->setvisible((atts & HC_BC_HIDE_BMAP) == 0);
	}
	// AddColor's colours for the card, drawn while its buttons and fields
	// are at hand (the image is made last, in OXTHcstak::build, so that no
	// imported object's id changes)
	OXTHcaddcolor *t_color = hcsptr->getaddcolor(true, id);
	if (t_color != NULL && !t_color->draw(hcsptr, hcbuttons, hcfields))
		t_color = NULL;
	OXTHcbkgd *bgptr = hcsptr->getbkgd(bkgdid);
	if (bgptr == NULL)
		hcstat_append("Error: card %d has no background %d", (int)id, (int)bkgdid);
	while (hctexts != NULL)
	{
		OXTHctext *tptr = hctexts->remove
		                 (hctexts);
		if (tptr->card)
		{
			OXTHcfield *fptr = findfield(hcfields, tptr->id);
			if (fptr != NULL)
				tptr->appendto(fptr->text);
			else
			{
				OXTHcbutton *bptr = findbutton(hcbuttons, tptr->id);
				if (bptr != NULL)
					tptr->appendto(bptr->text);
				else
					delete tptr;
			}
		}
		else if (bgptr == NULL)
			delete tptr;
		else
		{
			OXTHcfield *fptr = findfield(bgptr->hcfields, tptr->id);
			if (fptr != NULL)
				tptr->appendto(fptr->text);
			else
			{
				OXTHcbutton *bptr = findbutton(bgptr->hcbuttons, tptr->id);
				if (bptr != NULL)
					tptr->appendto(bptr->text);
				else
					delete tptr;
			}
		}
	}
	uint2 i;
	for (i = 0 ; i < nobjects ; i++)
		switch (objects[i])
		{
		case HC_OTYPE_BUTTON:
			{
				OXTHcbutton *bptr = hcbuttons->remove
				                   (hcbuttons);
				OXTControl *newbutton = bptr->build(hcsptr, sptr);
				newbutton->setparent(sptr);
				newbutton->appendto(sptr->controls);
				newoptr = new (nothrow) OXTObjptr;
				newoptr->setparent(cptr);
				newoptr->setid(newbutton->getid());
				newoptr->appendto(cptr->objptrs);
				delete bptr;
			}
			break;
		case HC_OTYPE_FIELD:
			{
				OXTHcfield *fptr = hcfields->remove
				                  (hcfields);
				OXTControl *newfield = fptr->build(hcsptr, sptr);
				newfield->setparent(sptr);
				newfield->appendto(sptr->controls);
				newoptr = new (nothrow) OXTObjptr;
				newoptr->setparent(cptr);
				newoptr->setid(newfield->getid());
				newoptr->appendto(cptr->objptrs);
				delete fptr;
			}
			break;
		}
	// the colours go on top of the card's objects, where they take nothing's
	// place in the order of its parts
	if (t_color != NULL)
	{
		t_color->cptr = cptr;
		t_color->cafter = cptr->objptrs->prev();
	}
	return cptr;
}

OXTHcbkgd::OXTHcbkgd()
{
	name = NULL;
	script = NULL;
	objects = NULL;
	hcbuttons = NULL;
	hcfields = NULL;
	hctexts = NULL;
	nextid = 0;
}

OXTHcbkgd::~OXTHcbkgd()
{
	delete[] name;
	delete[] script;
	delete[] objects;
	while (hcbuttons != NULL)
	{
		OXTHcbutton *bptr = hcbuttons->remove
		                   (hcbuttons);
		delete bptr;
	}
	while (hcfields != NULL)
	{
		OXTHcfield *fptr = hcfields->remove
		                  (hcfields);
		delete fptr;
	}
	while (hctexts != NULL)
	{
		OXTHctext *fptr = hctexts->remove
		                 (hctexts);
		delete fptr;
	}
}

IO_stat OXTHcbkgd::parse(char *sptr, uint4 p_size)
{
	// version 1 blocks have no filler after the id
	uint4 t_shift = version == 1 ? 4 : 0;
	if (p_size < 50 - t_shift)
		return IO_ERROR;
	id = hc_get_uint4(&sptr[8]);
	maxid = OXTU_max(id, maxid);
	bmapid = hc_get_uint4(&sptr[16 - t_shift]);
	atts = uint1(sptr[20 - t_shift]);
	nextid = hc_get_uint4(&sptr[28 - t_shift]);
	nobjects = hc_get_uint2(&sptr[36 - t_shift]);
	uint2 ntext = hc_get_uint2(&sptr[44 - t_shift]);
	// background contents belong to no card: cid 0
	hc_parse_layer(sptr, p_size, 50 - t_shift, nobjects, ntext, 0, objects, hcbuttons, hcfields, hctexts, name, script);
	return IO_NORMAL;
}

OXTGroup *OXTHcbkgd::build(OXTHcstak *hcsptr, OXTStack *sptr)
{
	OXTGroup *gptr = (OXTGroup *)OXTTemplatesGetGroup()->clone(False, OP_NONE, false);
	// MW-2011-08-09: [[ Groups ]] HC backgrounds are shared.
	gptr->flags = (gptr -> flags & ~F_GROUP_ONLY) | F_GROUP_SHARED;
	gptr->obj_id = id;
	if (name != NULL)
		hc_setname(gptr, name);
	delete[] name;
	gptr->rect = sptr->getrect();
	gptr->rect.x = gptr->rect.y = 0;
	if (script != NULL)
	{
		OXTAutoStringRef t_script;
		if (hc_string(script, &t_script))
			gptr->setscript(*t_script);
		delete[] script;
	}
	name = script = NULL;
	if (atts & HC_BC_DONT_SEARCH)
		gptr->flags |= F_G_DONT_SEARCH;
	if (atts & HC_BC_CANT_DELETE)
		gptr->flags |= F_G_CANT_DELETE;
	if (bmapid != 0)
	{
		OXTHcbmap *bmptr = hcsptr->removebmap(bmapid);
		OXTControl *iptr = NULL;
		if (bmptr != NULL)
		{
			bmptr->setvisible((atts & HC_BC_HIDE_BMAP) == 0);
			iptr = bmptr->build();
			delete bmptr;
		}
		if (iptr != NULL)
		{
			iptr->setparent(gptr);
			iptr->appendto(gptr->controls);
		}
	}
	// AddColor's colours for the background, drawn while its buttons and
	// fields are at hand
	OXTHcaddcolor *t_color = hcsptr->getaddcolor(false, id);
	if (t_color != NULL && !t_color->draw(hcsptr, hcbuttons, hcfields))
		t_color = NULL;
	while (hctexts != NULL)
	{
		OXTHctext *tptr = hctexts->remove
		                 (hctexts);
		OXTHcfield *fptr = findfield(hcfields, tptr->id);
		if (fptr != NULL)
			tptr->appendto(fptr->text);
		else
		{
			OXTHcbutton *bptr = findbutton(hcbuttons, tptr->id);
			if (bptr != NULL)
				tptr->appendto(bptr->text);
			else
				delete tptr;
		}
	}
	uint2 i;
	for (i = 0 ; i < nobjects ; i++)
		switch (objects[i])
		{
		case HC_OTYPE_BUTTON:
			{
				OXTHcbutton *bptr = hcbuttons->remove
				                   (hcbuttons);
				OXTControl *newbutton = bptr->build(hcsptr, sptr);
				newbutton->setparent(gptr);
				newbutton->appendto(gptr->controls);
				delete bptr;
			}
			break;
		case HC_OTYPE_FIELD:
			{
				OXTHcfield *fptr = hcfields->remove
				                  (hcfields);
				OXTControl *newfield = fptr->build(hcsptr, sptr);
				newfield->setparent(gptr);
				newfield->appendto(gptr->controls);
				delete fptr;
			}
			break;
		}
	// the colours go on top of the background's objects
	if (t_color != NULL)
	{
		t_color->gptr = gptr;
		t_color->gafter = gptr->controls != NULL ? gptr->controls->prev() : NULL;
	}
	return gptr;
}

OXTHcstak::OXTHcstak(char *inname)
	: rect(kOXTEmptyRectangle),
	  name(inname),
	  script(nullptr),
	  fullbuffer(nullptr),
	  buffer(nullptr),
	  pages(nullptr),
	  marks(nullptr),
	  npages(0),
	  fonts(nullptr),
	  atts(nullptr),
	  nfonts(0),
	  natts(0),
	  pagesize(0),
	  npbuffers(0),
	  pbuffersizes(nullptr),
	  pbufferids(nullptr),
	  pbuffers(nullptr),
	  nlistpages(0),
	  firstbkgd(0),
	  listpageids(nullptr),
	  listpagecounts(nullptr),
	  nfontbuffers(0),
	  fontbuffers(nullptr),
	  hcbkgds(nullptr),
	  hccards(nullptr),
	  hcbmaps(nullptr),
	  icons(nullptr),
	  cursors(nullptr),
	  snds(nullptr),
	  pictures(nullptr),
	  palettes(nullptr),
	  addcolors(nullptr),
	  path(nullptr),
	  resourcelist(nullptr),
	  externallist(nullptr),
	  forksource(nullptr)
{
}

OXTHcstak::~OXTHcstak()
{
	OXTValueRelease(path);
	OXTValueRelease(resourcelist);
	OXTValueRelease(externallist);
	OXTValueRelease(forksource);
	delete[] name;
	delete[] script;
	delete[] fullbuffer;
	delete[] pages;
	delete[] marks;
	delete[] fonts;
	delete[] atts;
	uint4 i;
	for (i = 0 ; i < npbuffers ; i++)
		delete[] pbuffers[i];
	if (pbuffers != NULL)
	{
		delete[] pbuffers;
		delete[] pbuffersizes;
		delete[] pbufferids;
	}
	delete[] listpageids;
	delete[] listpagecounts;
	for (i = 0 ; i < nfontbuffers ; i++)
		delete[] fontbuffers[i];
	delete[] fontbuffers;
	while (hcbkgds != NULL)
	{
		OXTHcbkgd *bgptr = hcbkgds->remove
		                  (hcbkgds);
		delete bgptr;
	}
	while (hcbmaps != NULL)
	{
		OXTHcbmap *bmptr = hcbmaps->remove
		                  (hcbmaps);
		delete bmptr;
	}
	while (hccards != NULL)
	{
		OXTHccard *cptr = hccards->remove
		                 (hccards);
		delete cptr;
	}
	while (icons != NULL)
	{
		OXTHcbmap *bmptr = icons->remove
		                  (icons);
		delete bmptr;
	}
	while (cursors != NULL)
	{
		OXTHcbmap *bmptr = cursors->remove
		                  (cursors);
		delete bmptr;
	}
	while (snds != NULL)
	{
		OXTHcsnd *sptr = snds->remove
		                (snds);
		delete sptr;
	}
	while (pictures != NULL)
	{
		OXTHcpict *pptr = pictures->remove(pictures);
		delete pptr;
	}
	while (palettes != NULL)
	{
		OXTHcplte *pptr = palettes->remove(palettes);
		delete pptr;
	}
	while (addcolors != NULL)
	{
		OXTHcaddcolor *aptr = addcolors->remove(addcolors);
		delete aptr;
	}
}

uint4 OXTHcstak::geticon(uint2 iid)
{
	if (iid == 0)
		return 0;
	if (icons != NULL)
	{
		OXTHcbmap *bptr = icons;
		do
		{
			if (bptr->id == iid)
				return iid;
			bptr = bptr->next();
		}
		while (bptr != icons);
	}
	uint2 i;
	for (i = 0 ; i < HC_NICONS ; i++)
		if (iid == hc_icons[i])
			return mc_icons[i];
	return HC_DEFAULT_ICON;
}

OXTHcbmap *OXTHcstak::getbmap(uint4 bid)
{
	OXTHcbmap *bptr = hcbmaps;
	if (bptr == NULL)
		return NULL;
	do
	{
		if (bptr->id == bid)
			return bptr;
		bptr = bptr->next();
	}
	while (bptr != hcbmaps);
	return NULL;
}

OXTHcbmap *OXTHcstak::removebmap(uint4 bid)
{
	OXTHcbmap *bptr = getbmap(bid);
	if (bptr == NULL)
		return NULL;
	return bptr->remove
	       (hcbmaps);
}

OXTHcbkgd *OXTHcstak::getbkgd(uint4 bid)
{
	OXTHcbkgd *bptr = hcbkgds;
	if (bptr == NULL)
		return NULL;
	do
	{
		if (bptr->id == bid)
			return bptr;
		bptr = bptr->next();
	}
	while (bptr != hcbkgds);
	return NULL;
}

OXTHcaddcolor *OXTHcstak::getaddcolor(bool p_card, uint4 p_id)
{
	OXTHcaddcolor *aptr = addcolors;
	if (aptr == NULL)
		return NULL;
	do
	{
		if (aptr->card == p_card && aptr->id == p_id)
			return aptr;
		aptr = aptr->next();
	}
	while (aptr != addcolors);
	return NULL;
}

const char *OXTHcstak::getfont(uint2 fid)
{
	uint2 i;
	for (i = 0 ; i < nfonts ; i++)
		if (fonts[i].id == fid)
			return fonts[i].name;
	return NULL;
}

void OXTHcstak::getatts(uint2 aid, const char *&font,
                       uint2 &size, uint2 &style)
{
	uint2 i;
	for (i = 0 ; i < natts ; i++)
		if (atts[i].id == aid)
		{
			if (atts[i].fid != 0xFFFF)
				font = getfont(atts[i].fid);
			else
				font = NULL;
			size = atts[i].size;
			style = atts[i].style;
			return;
		}
	font = NULL;
	size = 0xFFFF;
	style = FA_DEFAULT_STYLE;
}

// Decode a BinHex 4.0 file into its data and resource forks. p_text is the
// file from the ':' that starts the encoded data. Returns false if the data
// is not well formed.
static bool hc_decode_binhex(const uint1 *p_text, uint4 p_length, char *&r_name,
                             uint1 *&r_data, uint4 &r_data_size, uint1 *&r_rsrc, uint4 &r_rsrc_size)
{
	static const char s_alphabet[] =
		"!\"#$%&'()*+,-012345689@ABCDEFGHIJKLMNPQRSTUVXYZ[`abcdefhijklmpqr";
	int1 t_value[256];
	memset(t_value, -1, sizeof(t_value));
	for (int i = 0 ; i < 64 ; i++)
		t_value[(uint1)s_alphabet[i]] = (int1)i;

	// 6-bit characters to 8-bit bytes
	uint1 *t_packed = hc_make<uint1>(p_length * 3 / 4 + 3);
	if (t_packed == NULL)
		return false;
	uint4 t_packed_size = 0;
	uint4 t_bits = 0;
	uint4 t_nbits = 0;
	bool t_closed = false;
	for (uint4 i = 0 ; i < p_length ; i++)
	{
		uint1 c = p_text[i];
		if (c == ':')
		{
			t_closed = true;
			break;
		}
		if (c == '\r' || c == '\n' || c == ' ' || c == '\t')
			continue;
		if (t_value[c] < 0)
			break;
		t_bits = (t_bits << 6) | (uint4)t_value[c];
		t_nbits += 6;
		if (t_nbits >= 8)
		{
			t_nbits -= 8;
			t_packed[t_packed_size++] = uint1(t_bits >> t_nbits);
		}
	}
	if (!t_closed)
	{
		delete[] t_packed;
		return false;
	}

	// Run-length decoding: 0x90 n repeats the byte before it n times in all,
	// 0x90 0 is a 0x90.
	uint4 t_full_capacity = t_packed_size * 2 + 256;
	uint1 *t_full = (uint1 *)malloc(t_full_capacity);
	uint4 t_full_size = 0;
	bool t_ok = t_full != NULL;
	for (uint4 i = 0 ; t_ok && i < t_packed_size ; i++)
	{
		uint4 t_count = 1;
		uint1 t_byte = t_packed[i];
		if (t_byte == 0x90 && i + 1 < t_packed_size)
		{
			uint1 n = t_packed[++i];
			if (n != 0)
			{
				if (t_full_size == 0)
					continue;
				t_byte = t_full[t_full_size - 1];
				t_count = n - 1;
			}
		}
		if (t_full_size + t_count > t_full_capacity)
		{
			t_full_capacity = (t_full_size + t_count) * 2;
			uint1 *t_new = (uint1 *)realloc(t_full, t_full_capacity);
			if (t_new == NULL)
				t_ok = false;
			else
				t_full = t_new;
		}
		while (t_ok && t_count--)
			t_full[t_full_size++] = t_byte;
	}
	delete[] t_packed;

	// The header: name, version, type, creator, flags, the fork lengths and
	// a CRC, then each fork followed by its CRC.
	uint4 t_offset = 0;
	if (t_ok && t_full_size > 0)
		t_offset = 1 + t_full[0];
	if (!t_ok || t_full_size < t_offset + 21)
	{
		OXTOrTellScript(t_ok);
		free(t_full);
		return false;
	}
	r_name = new (nothrow) char[t_full[0] + 1];
	memcpy(r_name, &t_full[1], t_full[0]);
	r_name[t_full[0]] = '\0';
	t_offset += 1;
	bool t_is_stack = memcmp(&t_full[t_offset], "STAK", 4) == 0;
	t_offset += 10;
	r_data_size = hc_get_uint4((const char *)&t_full[t_offset]);
	r_rsrc_size = hc_get_uint4((const char *)&t_full[t_offset + 4]);
	t_offset += 10;
	if (!t_is_stack || r_data_size > t_full_size - t_offset)
	{
		free(t_full);
		return false;
	}
	r_data = new (nothrow) uint1[r_data_size + 1];
	if (r_data == NULL)
	{
		free(t_full);
		return OXTErrorThrowOutOfMemory();
	}
	memcpy(r_data, &t_full[t_offset], r_data_size);
	t_offset += r_data_size + 2;
	r_rsrc = NULL;
	if (t_offset > t_full_size || r_rsrc_size > t_full_size - t_offset)
		r_rsrc_size = 0;
	if (r_rsrc_size != 0)
	{
		r_rsrc = new (nothrow) uint1[r_rsrc_size];
		if (r_rsrc == NULL)
		{
			free(t_full);
			return OXTErrorThrowOutOfMemory();
		}
		memcpy(r_rsrc, &t_full[t_offset], r_rsrc_size);
	}
	free(t_full);
	return true;
}

// Read the resources HyperCard stacks keep in their resource fork: icons,
// cursors and sounds. Every offset is checked against the fork.
// The inventory of the resource fork, which build() stores in the stack's
// custom property set "uHyperCard": one line per resource, "type<tab>id
// <tab>size<tab>name", and the XCMDs and XFCNs alone, "type<tab>name", so
// that a user can see what the stack expected that the import could not
// bring in.
void OXTHcstak::noteresource(const char *p_type, uint2 p_id, OXTNameRef p_name, uint4 p_size)
{
	OXTAutoStringRef t_type;
	if (!hc_string(p_type, 4, &t_type))
		return;
	if (resourcelist == nil && !OXTListCreateMutable('\n', resourcelist))
		return;
	OXTAutoStringRef t_line;
	OXTOrTellScript(OXTStringFormat(&t_line, "%@\t%d\t%u\t%@", *t_type, (int)(int2)p_id, p_size, OXTNameGetString(p_name)) &&
	                OXTListAppend(resourcelist, *t_line));
	if (memcmp(p_type, "XCMD", 4) == 0 || memcmp(p_type, "XFCN", 4) == 0)
	{
		if (externallist == nil && !OXTListCreateMutable('\n', externallist))
			return;
		OXTAutoStringRef t_external;
		OXTOrTellScript(OXTStringFormat(&t_external, "%@\t%@", *t_type, OXTNameGetString(p_name)) &&
		                OXTListAppend(externallist, *t_external));
	}
}

void OXTHcstak::setforksource(const char *p_source)
{
	OXTAutoStringRef t_source;
	if (OXTStringCreateWithCString(p_source, &t_source))
		OXTValueAssign(forksource, *t_source);
}

void OXTHcstak::readresources(const uint1 *p_fork, uint4 p_size)
{
	const char *t_fork = (const char *)p_fork;
	if (p_size < 16)
		return;
	uint4 t_data_offset = hc_get_uint4(&t_fork[0]);
	uint4 t_map_offset = hc_get_uint4(&t_fork[4]);
	uint4 t_map_size = hc_get_uint4(&t_fork[12]);
	if (t_data_offset > p_size || t_map_offset > p_size || t_map_size > p_size - t_map_offset || t_map_size < 30)
	{
		hcstat_append("Error: bad resource fork");
		return;
	}
	const char *t_map = &t_fork[t_map_offset];
	uint4 t_types_offset = hc_get_uint2(&t_map[24]);
	uint4 t_names_offset = hc_get_uint2(&t_map[26]);
	if (t_types_offset + 2 > t_map_size)
		return;
	const char *t_types = &t_map[t_types_offset];
	uint2 typecount = uint2(hc_get_uint2(t_types) + 1);
	iconx = icony = cursorx = cursory = 0;
	for (uint2 i = 0 ; i < typecount ; i++)
	{
		uint4 t_entry = t_types_offset + 2 + i * 8;
		if (t_entry + 8 > t_map_size)
			break;
		uint4 t_type = hc_get_uint4(&t_map[t_entry]);
		uint4 count = uint4(uint2(hc_get_uint2(&t_map[t_entry + 4]) + 1));
		uint4 t_refs = t_types_offset + hc_get_uint2(&t_map[t_entry + 6]);
		for (uint4 j = 0 ; j < count ; j++)
		{
			uint4 t_ref = t_refs + j * 12;
			if (t_ref + 12 > t_map_size)
				break;
			uint2 id = hc_get_uint2(&t_map[t_ref]);
			uint2 soffset = hc_get_uint2(&t_map[t_ref + 2]);
			uint4 offset = hc_get_uint4(&t_map[t_ref + 4]) & 0xFFFFFF;

            OXTNewAutoNameRef t_name;
            uint4 t_name_at = t_names_offset + soffset;
            if (soffset == UINT16_MAX || t_name_at >= t_map_size
                || t_name_at + 1 + (uint1)t_map[t_name_at] > t_map_size)
                t_name = kOXTEmptyName;
            else
            {
                // a Pascal string, converted from MacRoman as the names of
                // the stack's objects are
                uint1 t_length = (uint1)t_map[t_name_at];
                char *t_raw = new (nothrow) char[t_length + 1];
                memcpy(t_raw, &t_map[t_name_at + 1], t_length);
                t_raw[t_length] = '\0';
                char *t_converted = convert_string(t_raw);
                delete[] t_raw;
                OXTAutoStringRef t_string;
                if (!hc_string(t_converted, &t_string) || !OXTNameCreate(*t_string, &t_name))
                    t_name = kOXTEmptyName;
                delete[] t_converted;
            }

			if (offset > p_size - t_data_offset || p_size - t_data_offset - offset < 4)
				continue;
			char *t_resource = (char *)&t_fork[t_data_offset + offset + 4];
			uint4 t_length = hc_get_uint4(&t_fork[t_data_offset + offset]);
			if (t_length > p_size - t_data_offset - offset - 4)
				t_length = p_size - t_data_offset - offset - 4;
			noteresource(&t_map[t_entry], id, *t_name, t_length);
			switch (t_type)
			{
			case HC_ICON:
				{
					OXTHcbmap *newicon = new (nothrow) OXTHcbmap;
					newicon->appendto(icons);
					newicon->icon(id, *t_name, t_resource, t_length);
				}
				break;
			case HC_CURS:
				{
					OXTHcbmap *newcurs = new (nothrow) OXTHcbmap;
					newcurs->appendto(cursors);
					newcurs->cursor(id, *t_name, t_resource, t_length);
				}
				break;
			case HC_SND:
				{
					OXTHcsnd *newsnd = new (nothrow) OXTHcsnd;
					if (newsnd->import(id, *t_name, t_resource, t_length))
						newsnd->appendto(snds);
					else
					{
						// only the sounds this importer could not read
						// before are named: a damaged one stays quiet
						if (newsnd->refusal != NULL)
						{
							OXTAutoStringRefAsCString t_name_str;
							OXTMust(t_name_str.Lock(OXTNameGetString(*t_name)));
							hcstat_append("Not converting snd  id %5d \"%s\": %s",
							              id, *t_name_str, newsnd->refusal);
						}
						delete newsnd;
					}
				}
				break;
			case HC_PICT:
				{
					OXTHcpict *t_pict = new (nothrow) OXTHcpict;
					uint32_t t_skipped = 0;
					if (t_pict != NULL
					    && OXTHcPictDecode((const uint8_t *)t_resource, t_length, t_pict->pixels,
					                      t_pict->width, t_pict->height, t_skipped))
					{
						t_pict->id = id;
						OXTValueAssign(t_pict->m_name, *t_name);
						t_pict->appendto(pictures);
						if (t_skipped != 0)
						{
							OXTAutoStringRefAsCString t_name_str;
							OXTMust(t_name_str.Lock(OXTNameGetString(*t_name)));
							hcstat_append("PICT id %5d \"%s\": not drawn:%s%s%s", id, *t_name_str,
							              (t_skipped & kHCPictSkippedText) ? " text" : "",
							              (t_skipped & kHCPictSkippedQuickTime) ? " QuickTime image" : "",
							              (t_skipped & (kHCPictSkippedUnknown | kHCPictSkippedPattern)) ? " other operations" : "");
						}
						break;
					}
					delete t_pict;
				}
				// a picture this decoder cannot read is logged as before
				goto not_converted;
			case HC_PLTE:
				if (t_length >= 24)
				{
					OXTHcplte *t_plte = new (nothrow) OXTHcplte;
					if (t_plte != NULL)
					{
						t_plte->data = hc_make<uint1>(t_length);
						if (t_plte->data != NULL)
						{
							memcpy(t_plte->data, t_resource, t_length);
							t_plte->size = t_length;
							t_plte->id = id;
							OXTValueAssign(t_plte->m_name, *t_name);
							t_plte->appendto(palettes);
							break;
						}
						delete t_plte;
					}
				}
				goto not_converted;
			case HC_HCCD:
			case HC_HCBG:
				if (t_length > 0)
				{
					OXTHcaddcolor *t_color = new (nothrow) OXTHcaddcolor;
					if (t_color != NULL)
					{
						t_color->data = hc_make<uint1>(t_length);
						if (t_color->data != NULL)
						{
							memcpy(t_color->data, t_resource, t_length);
							t_color->size = t_length;
							t_color->id = id;
							t_color->card = t_type == HC_HCCD;
							t_color->appendto(addcolors);
							break;
						}
						delete t_color;
					}
				}
				goto not_converted;
			not_converted:
			default:
                {
                    OXTAutoStringRefAsCString t_name_str;
                    OXTMust(t_name_str.Lock(OXTNameGetString(*t_name)));
                    hcstat_append("Not converting %4.4s id %5d \"%s\"",
                                  (char *)&t_map[t_entry], id, *t_name_str);
                }
				break;
			}
		}
	}
}

// The resources a resource fork holds, or -1 if p_fork is not one. Stricter
// than readresources: a file found beside a stack (section "Sidecars" below)
// is taken only if every offset in it is consistent, so a file that merely
// has a fitting name is never read as a fork, and nothing is logged for it.
static int32_t hc_count_resources(const uint1 *p_fork, uint4 p_size)
{
	const char *t_fork = (const char *)p_fork;
	if (p_size < 16)
		return -1;
	uint4 t_data_offset = hc_get_uint4(&t_fork[0]);
	uint4 t_map_offset = hc_get_uint4(&t_fork[4]);
	uint4 t_data_size = hc_get_uint4(&t_fork[8]);
	uint4 t_map_size = hc_get_uint4(&t_fork[12]);
	if (t_data_offset < 16 || t_data_offset > p_size || t_data_size > p_size - t_data_offset
	    || t_map_offset < 16 || t_map_offset > p_size || t_map_size > p_size - t_map_offset
	    || t_map_size < 30)
		return -1;
	const char *t_map = &t_fork[t_map_offset];
	uint4 t_types_offset = hc_get_uint2(&t_map[24]);
	uint4 t_names_offset = hc_get_uint2(&t_map[26]);
	if (t_types_offset < 28 || t_types_offset + 2 > t_map_size || t_names_offset > t_map_size)
		return -1;
	uint2 t_typecount = uint2(hc_get_uint2(&t_map[t_types_offset]) + 1);
	int32_t t_count = 0;
	for (uint2 i = 0 ; i < t_typecount ; i++)
	{
		uint4 t_entry = t_types_offset + 2 + i * 8;
		if (t_entry + 8 > t_map_size)
			return -1;
		uint4 t_refs = t_types_offset + hc_get_uint2(&t_map[t_entry + 6]);
		uint4 t_n = uint4(uint2(hc_get_uint2(&t_map[t_entry + 4]) + 1));
		if (t_refs + t_n * 12 > t_map_size)
			return -1;
		for (uint4 j = 0 ; j < t_n ; j++)
		{
			uint4 t_offset = hc_get_uint4(&t_map[t_refs + j * 12 + 4]) & 0xFFFFFF;
			if (t_offset > t_data_size || t_data_size - t_offset < 4)
				return -1;
		}
		t_count += t_n;
	}
	return t_count;
}

// AppleSingle (magic 0x00051600) and AppleDouble (0x00051607), RFC 1740: a
// 26-byte header (magic, version, 16 bytes of filler, the number of
// entries), then 12 bytes per entry (id, offset, length). Entry 1 is the
// data fork, 2 the resource fork and 3 the file's name.
#define HC_APPLESINGLE 0x00051600
#define HC_APPLEDOUBLE 0x00051607
enum
{
	kHCAppleFileDataFork = 1,
	kHCAppleFileResourceFork = 2,
	kHCAppleFileRealName = 3,
};

static bool hc_applefile_entry(const uint1 *p_file, uint4 p_size, uint4 p_magic, uint4 p_id,
                               const uint1 *&r_data, uint4 &r_length)
{
	const char *t_file = (const char *)p_file;
	if (p_size < 26 || hc_get_uint4(&t_file[0]) != p_magic)
		return false;
	uint4 t_version = hc_get_uint4(&t_file[4]);
	if (t_version != 0x00010000 && t_version != 0x00020000)
		return false;
	uint2 t_entries = hc_get_uint2(&t_file[24]);
	for (uint2 i = 0 ; i < t_entries ; i++)
	{
		uint4 t_at = 26 + i * 12;
		if (t_at + 12 > p_size)
			return false;
		if (hc_get_uint4(&t_file[t_at]) != p_id)
			continue;
		uint4 t_offset = hc_get_uint4(&t_file[t_at + 4]);
		uint4 t_length = hc_get_uint4(&t_file[t_at + 8]);
		if (t_offset > p_size || t_length > p_size - t_offset)
			return false;
		r_data = p_file + t_offset;
		r_length = t_length;
		return true;
	}
	return false;
}

// Read a whole file, if there is one at p_path and it is no larger than a
// resource fork can be (its offsets are 32 bits, its data 16 MB).
static bool hc_read_file(OXTStringRef p_path, uint1 *&r_data, uint4 &r_size)
{
	// (A stream such as "Name:AFP_Resource" is not a file to OXTS_exists.)
	if (!OXTStringEndsWithCString(p_path, (const char_t *)":AFP_Resource", kOXTStringOptionCompareExact)
	    && !OXTS_exists(p_path, true))
		return false;
	IO_handle t_stream = OXTS_open(p_path, kOXTOpenFileModeRead, False, False, 0);
	if (t_stream == NULL)
		return false;
	int64_t t_size = OXTS_fsize(t_stream);
	bool t_success = t_size > 0 && t_size <= 0x2000000;
	uint1 *t_data = NULL;
	if (t_success)
	{
		t_data = hc_make<uint1>((size_t)t_size);
		t_success = t_data != NULL && IO_read(t_data, (uint4)t_size, t_stream) == IO_NORMAL;
	}
	OXTS_close(t_stream);
	if (!t_success)
	{
		delete[] t_data;
		return false;
	}
	r_data = t_data;
	r_size = (uint4)t_size;
	return true;
}

// Sidecars. A bare data fork has lost its resource fork on the way to a
// disk that has none, but the fork often travels beside it: macOS writes
// it to "._Name" (AppleDouble) on FAT, exFAT and SMB volumes, and its zip
// files keep it as "__MACOSX/<folder>/._Name" at the root of the archive;
// netatalk keeps it in ".AppleDouble/Name"; tools that save a fork alone
// name it "Name.rsrc"; Basilisk II and SheepShaver keep it in
// ".rsrc/Name"; and on Windows, Services for Macintosh and macOS's SMB
// client write it to the stream "Name:AFP_Resource". The first of these
// that holds a resource fork with at least one resource is read, and the
// import log says which. Each may be AppleDouble or a raw fork.
bool OXTHcstak::readresourcefile(OXTStringRef p_path, bool p_log)
{
	uint1 *t_file = NULL;
	uint4 t_size = 0;
	if (!hc_read_file(p_path, t_file, t_size))
		return false;
	const uint1 *t_fork = NULL;
	uint4 t_fork_size = 0;
	const char *t_kind;
	if (hc_applefile_entry(t_file, t_size, HC_APPLEDOUBLE, kHCAppleFileResourceFork, t_fork, t_fork_size))
		t_kind = "AppleDouble";
	else if (hc_applefile_entry(t_file, t_size, HC_APPLESINGLE, kHCAppleFileResourceFork, t_fork, t_fork_size))
		t_kind = "AppleSingle";
	else
	{
		t_fork = t_file;
		t_fork_size = t_size;
		t_kind = "resource fork";
	}
	bool t_read = hc_count_resources(t_fork, t_fork_size) > 0;
	if (t_read)
	{
		OXTAutoStringRef t_source;
		if (p_log)
		{
			OXTAutoStringRefAsCString t_path_str;
			OXTMust(t_path_str.Lock(p_path));
			hcstat_append("Reading the resource fork from %s (%s)", *t_path_str, t_kind);
			if (OXTStringFormat(&t_source, "%@ (%s)", p_path, t_kind))
				OXTValueAssign(forksource, *t_source);
		}
		else
			setforksource("the file's resource fork");
		readresources(t_fork, t_fork_size);
	}
	delete[] t_file;
	return t_read;
}

bool OXTHcstak::readsidecarresources()
{
	if (path == nil)
		return false;
	OXTAutoStringRef t_path;
	if (!OXTS_resolvepath(path, &t_path))
		return false;
	uindex_t t_slash;
	OXTAutoStringRef t_dir, t_leaf;
	if (OXTStringLastIndexOfChar(*t_path, '/', UINDEX_MAX, kOXTStringOptionCompareExact, t_slash))
	{
		if (!OXTStringCopySubstring(*t_path, OXTRangeMake(0, t_slash + 1), &t_dir)
		    || !OXTStringCopySubstring(*t_path, OXTRangeMakeMinMax(t_slash + 1, OXTStringGetLength(*t_path)), &t_leaf))
			return false;
	}
	else
	{
		t_dir = kOXTEmptyString;
		t_leaf = *t_path;
	}
	if (OXTStringIsEmpty(*t_leaf))
		return false;

	OXTAutoStringRef t_candidate;
	if (OXTStringFormat(&t_candidate, "%@._%@", *t_dir, *t_leaf) && readresourcefile(*t_candidate, true))
		return true;

	// __MACOSX/<the path from the archive's root>/._Name, in each folder
	// above the stack (an unzipped archive may sit anywhere), at most 8 up
	OXTStringRef t_above = OXTValueRetain(*t_dir);
	OXTStringRef t_below = OXTValueRetain(kOXTEmptyString);
	bool t_found = false;
	for (uint4 t_level = 0 ; !t_found && t_level < 8 ; t_level++)
	{
		OXTAutoStringRef t_macosx;
		if (OXTStringFormat(&t_macosx, "%@__MACOSX/%@._%@", t_above, t_below, *t_leaf)
		    && readresourcefile(*t_macosx, true))
		{
			t_found = true;
			break;
		}
		// Move up one folder: t_above ("/a/b/") loses its last component
		// ("b/"), which goes on the front of t_below.
		uindex_t t_length = OXTStringGetLength(t_above);
		uindex_t t_up;
		if (t_length < 2
		    || !OXTStringLastIndexOfChar(t_above, '/', t_length - 1, kOXTStringOptionCompareExact, t_up))
			break;
		OXTAutoStringRef t_component, t_new_above, t_new_below;
		if (!OXTStringCopySubstring(t_above, OXTRangeMakeMinMax(t_up + 1, t_length), &t_component)
		    || !OXTStringCopySubstring(t_above, OXTRangeMake(0, t_up + 1), &t_new_above)
		    || !OXTStringFormat(&t_new_below, "%@%@", *t_component, t_below))
			break;
		// a stack inside a __MACOSX folder is itself a sidecar's neighbour
		if (OXTStringIsEqualToCString(*t_component, "__MACOSX/", kOXTStringOptionCompareExact))
			break;
		OXTValueAssign(t_above, *t_new_above);
		OXTValueAssign(t_below, *t_new_below);
	}
	OXTValueRelease(t_above);
	OXTValueRelease(t_below);
	if (t_found)
		return true;

	OXTAutoStringRef t_netatalk;
	if (OXTStringFormat(&t_netatalk, "%@.AppleDouble/%@", *t_dir, *t_leaf) && readresourcefile(*t_netatalk, true))
		return true;
	OXTAutoStringRef t_rsrc;
	if (OXTStringFormat(&t_rsrc, "%@.rsrc", *t_path) && readresourcefile(*t_rsrc, true))
		return true;
	OXTAutoStringRef t_basilisk;
	if (OXTStringFormat(&t_basilisk, "%@.rsrc/%@", *t_dir, *t_leaf) && readresourcefile(*t_basilisk, true))
		return true;
#ifdef _WIN32
	OXTAutoStringRef t_stream;
	if (OXTStringFormat(&t_stream, "%@:AFP_Resource", *t_path) && readresourcefile(*t_stream, true))
		return true;
#endif
	return false;
}

// Read a HyperCard stack: a bare data fork, a MacBinary file or a BinHex
// 4.0 file. The whole file is read, and every block is checked against
// the data fork before it is parsed.
IO_stat OXTHcstak::read(IO_handle stream)
{
	char header[HC_HEADER_SIZE];
	if (IO_read(header, HC_HEADER_SIZE, stream) != IO_NORMAL)
		return IO_ERROR;

	HC_File_type filetype;
	if (hc_get_uint4(&header[4]) == HC_STAK)
		filetype = HC_RAW;
	else if (hc_get_uint4(&header[0]) == HC_APPLESINGLE)
		filetype = HC_APPLESINGLE_FILE;
	else if (header[0] == '\0' && header[74] == '\0' && header[82] == '\0')
	{
		// a stack's own file type, or (OXT-Beyond) any other whose data
		// fork is a stack, as an AppleSingle file's is checked: a
		// HyperCard 2.2 standalone (APPL) keeps its stack in its data
		// fork, and a MacBinary copy of one was refused
		if (!strnequal(&header[65], "STAK", 4)
		    && (hc_get_uint4(&header[83]) < 8 || hc_get_uint4(&header[128 + 4]) != HC_STAK))
			return IO_ERROR;
		filetype = HC_MACBIN;
	}
	else
	{
		header[255] = '\0';
		uint4 foffset;
		if (!OXTU_offset("BinHex", header, foffset))
			return IO_ERROR;
		filetype = HC_BINHEX;
	}

	uint4 t_file_size = (uint4)OXTS_fsize(stream);
	uint1 *t_file = hc_make<uint1>(t_file_size + 1);
	if (t_file == NULL)
		return IO_ERROR;
	OXTS_seek_set(stream, 0);
	if (IO_read(t_file, t_file_size, stream) != IO_NORMAL)
	{
		delete[] t_file;
		return IO_ERROR;
	}
	t_file[t_file_size] = '\0';

	const uint1 *t_data = NULL;
	uint4 t_data_size = 0;
	const uint1 *t_rsrc = NULL;
	uint4 t_rsrc_size = 0;
	uint1 *t_decoded_data = NULL;
	uint1 *t_decoded_rsrc = NULL;
	switch (filetype)
	{
	case HC_RAW:
		t_data = t_file;
		t_data_size = t_file_size;
		break;
	case HC_MACBIN:
		{
			delete[] name;
			uint1 t_name_length = (uint1)header[1] > 63 ? 63 : (uint1)header[1];
			name = new (nothrow) char[t_name_length + 1];
			memcpy(name, &header[2], t_name_length);
			name[t_name_length] = '\0';
			t_data_size = hc_get_uint4(&header[83]);
			t_rsrc_size = hc_get_uint4(&header[87]);
			uint4 roffset = (128 + t_data_size + 127) & ~127U;
			if (t_data_size > t_file_size - 128)
				t_data_size = t_file_size - 128;
			t_data = t_file + 128;
			if (roffset >= t_file_size || t_rsrc_size > t_file_size - roffset)
				t_rsrc_size = 0;
			else
				t_rsrc = t_file + roffset;
		}
		break;
	case HC_APPLESINGLE_FILE:
		{
			// both forks in one file, as HFSExplorer and some archivers
			// write them; the data fork must be a stack
			if (!hc_applefile_entry(t_file, t_file_size, HC_APPLESINGLE, kHCAppleFileDataFork, t_data, t_data_size)
			    || t_data_size < 8 || hc_get_uint4((const char *)&t_data[4]) != HC_STAK)
			{
				delete[] t_file;
				return IO_ERROR;
			}
			if (!hc_applefile_entry(t_file, t_file_size, HC_APPLESINGLE, kHCAppleFileResourceFork, t_rsrc, t_rsrc_size))
				t_rsrc_size = 0;
			const uint1 *t_real_name;
			uint4 t_real_name_size;
			if (hc_applefile_entry(t_file, t_file_size, HC_APPLESINGLE, kHCAppleFileRealName, t_real_name, t_real_name_size)
			    && t_real_name_size != 0)
			{
				// named after the Mac file inside it, as a MacBinary file is
				if (t_real_name_size > 63)
					t_real_name_size = 63;
				delete[] name;
				name = new (nothrow) char[t_real_name_size + 1];
				memcpy(name, t_real_name, t_real_name_size);
				name[t_real_name_size] = '\0';
			}
		}
		break;
	case HC_BINHEX:
		{
			uint4 foffset;
			OXTU_offset("BinHex", header, foffset);
			while (foffset < t_file_size && t_file[foffset] != ':')
				foffset++;
			char *t_name = NULL;
			if (foffset >= t_file_size
			    || !hc_decode_binhex(t_file + foffset + 1, t_file_size - foffset - 1, t_name,
			                         t_decoded_data, t_data_size, t_decoded_rsrc, t_rsrc_size))
			{
				delete[] t_name;
				delete[] t_decoded_data;
				delete[] t_decoded_rsrc;
				delete[] t_file;
				return IO_ERROR;
			}
			delete[] name;
			name = t_name;
			t_data = t_decoded_data;
			t_rsrc = t_decoded_rsrc;
		}
		break;
	}

	IO_stat t_stat = readblocks(t_data, t_data_size);

	if (t_stat == IO_NORMAL)
	{
		if (t_rsrc != NULL && t_rsrc_size != 0)
		{
			setforksource(filetype == HC_MACBIN ? "MacBinary"
			              : filetype == HC_BINHEX ? "BinHex" : "AppleSingle");
			readresources(t_rsrc, t_rsrc_size);
		}
		else if (filetype == HC_RAW)
		{
			// A bare data fork: its own resource fork where the file system
			// keeps one (macOS), else a sidecar beside it.
			bool t_have_fork = false;
#ifdef _MAC_DESKTOP
			OXTAutoStringRef t_native;
			if (path != nil && OXTStringFormat(&t_native, "%@/..namedfork/rsrc", path))
				t_have_fork = readresourcefile(*t_native, false);
			if (!t_have_fork)
			{
				t_stat = macreadresources();
				t_have_fork = icons != NULL || cursors != NULL || snds != NULL;
			}
#endif
			if (t_stat == IO_NORMAL && !t_have_fork)
				readsidecarresources();
		}
	}

	delete[] t_decoded_data;
	delete[] t_decoded_rsrc;
	delete[] t_file;
	return t_stat;
}

// Parse the blocks of a data fork, up to the TAIL block.
IO_stat OXTHcstak::readblocks(const uint1 *p_data, uint4 p_size)
{
	uint4 boffset = 0;
	uint4 type = 0;
	bool t_have_stack = false;
	while (type != HC_TAIL)
	{
		if (boffset >= p_size || p_size - boffset < 8)
		{
			// Some stacks end without a TAIL block.
			if (!t_have_stack)
				return IO_ERROR;
			hcstat_append("Warning: the stack ends without a TAIL block");
			break;
		}
		// The top byte of a block's size can hold flags.
		uint4 size = hc_get_uint4((const char *)&p_data[boffset]) & 0x00FFFFFF;
		type = hc_get_uint4((const char *)&p_data[boffset + 4]);
		if (type == HC_BUGS)
			size = 512;
		if (size < 8)
		{
			if (!t_have_stack)
				return IO_ERROR;
			hcstat_append("Error: bad block size %d at offset %d", (int)size, (int)boffset);
			break;
		}
		if (size > p_size - boffset)
		{
			if (!t_have_stack)
				return IO_ERROR;
			hcstat_append("Warning: the last block runs past the end of the stack");
			size = p_size - boffset;
		}

		char *t_buffer = hc_make<char>(size + HC_BLOCK_PADDING);
		if (t_buffer == NULL)
			return IO_ERROR;
		memcpy(t_buffer, &p_data[boffset], size);
		memset(&t_buffer[size], 0, HC_BLOCK_PADDING);
		boffset += size;

		if (!t_have_stack && type != HC_STAK)
		{
			delete[] t_buffer;
			return IO_ERROR;
		}

		IO_stat t_stat = IO_NORMAL;
		switch (type)
		{
		case HC_STAK:
			{
				t_have_stack = true;
				// The file format: 1 to 8 is HyperCard 1, 9 and 10 HyperCard 2.
				uint4 t_format = hc_get_uint4(&t_buffer[16]);
				if (t_format >= 1 && t_format <= 8)
					version = 1;
				else if (t_format == 9 || t_format == 10)
					version = 2;
				else
				{
					// An unknown format: go by the version of HyperCard that
					// last changed the stack, as this importer always has.
					version = uint1(t_buffer[108]);
					if (version > 2)
						t_stat = IO_ERROR;
					if (version == 0)
						version = 1;
				}
				firstbkgd = hc_get_uint4(&t_buffer[0x28]);
				if (size > 0x1BC)
				{
					rect.width = hc_get_uint2(&t_buffer[0x1BA]);
					rect.height = hc_get_uint2(&t_buffer[0x1B8]);
				}
				if (version == 1 || rect.width == 0 || rect.height == 0)
				{
					rect.width = 512;
					rect.height = 342;
				}
				if (size > 1536)
					script = convert_script(&t_buffer[1536]);
			}
			break;
		case HC_LIST:
			{
				uint4 t_shift = version == 1 ? 4 : 0;
				pagesize = hc_get_uint2(&t_buffer[0x1C - t_shift]);
				uint4 t_count = hc_get_uint4(&t_buffer[0x10 - t_shift]);
				if (size >= 0x30 && t_count <= (size - 0x30) / 6)
				{
					delete[] listpageids;
					delete[] listpagecounts;
					listpageids = hc_make<uint4>(t_count + 1);
					listpagecounts = hc_make<uint4>(t_count + 1);
					// (without the list, the pages come in the order that they have in the file)
					nlistpages = listpageids != nullptr && listpagecounts != nullptr ? t_count : 0;
					for (uint4 i = 0 ; i < nlistpages ; i++)
					{
						listpageids[i] = hc_get_uint4(&t_buffer[0x30 + i * 6]);
						listpagecounts[i] = hc_get_uint2(&t_buffer[0x30 + i * 6 + 4]);
					}
				}
			}
			break;
		case HC_PAGE:
			if (!OXTOrTellScript(OXTU_tryrealloc((char **)&pbuffers, npbuffers,
			                                     npbuffers + 1, sizeof(char *)) &&
			                     OXTU_tryrealloc((char **)&pbuffersizes, npbuffers,
			                                     npbuffers + 1, sizeof(uint4)) &&
			                     OXTU_tryrealloc((char **)&pbufferids, npbuffers,
			                                     npbuffers + 1, sizeof(uint4))))
			{
				t_stat = IO_ERROR;
				break;
			}
			pbuffersizes[npbuffers] = size;
			pbufferids[npbuffers] = hc_get_uint4(&t_buffer[8]);
			pbuffers[npbuffers++] = t_buffer;
			t_buffer = NULL;
			break;
		case HC_BKGD:
			{
				OXTHcbkgd *newbkgd = new (nothrow) OXTHcbkgd;
				newbkgd->appendto(hcbkgds);
				if (newbkgd->parse(t_buffer, size) != IO_NORMAL)
				{
					hcstat_append("Error: skipping a short BKGD block");
					newbkgd->remove(hcbkgds);
					delete newbkgd;
				}
			}
			break;
		case HC_CARD:
			{
				OXTHccard *newcard = new (nothrow) OXTHccard;
				newcard->appendto(hccards);
				if (newcard->parse(t_buffer, size) != IO_NORMAL)
				{
					hcstat_append("Error: skipping a short CARD block");
					newcard->remove(hccards);
					delete newcard;
				}
			}
			break;
		case HC_BMAP:
			{
				OXTHcbmap *newbmap = new (nothrow) OXTHcbmap;
				newbmap->appendto(hcbmaps);
				if (newbmap->parse(t_buffer, size) != IO_NORMAL)
				{
					hcstat_append("Error: skipping a short BMAP block");
					newbmap->remove(hcbmaps);
					delete newbmap;
				}
			}
			break;
		case HC_STBL:
			{
				uint4 t_count = hc_get_uint2(&t_buffer[18]);
				if (size < 24 || t_count > (size - 24) / 24)
					t_count = size < 24 ? 0 : (size - 24) / 24;
				if (t_count != 0)
				{
					delete[] atts;
					atts = hc_make<Hcatts>(t_count);
					natts = atts != nullptr ? t_count : 0;
					for (uint4 i = 0 ; i < natts ; i++)
					{
						const char *t_entry = &t_buffer[24 + i * 24];
						atts[i].id = hc_get_uint2(&t_entry[2]);
						atts[i].fid = hc_get_uint2(&t_entry[12]);
						atts[i].style = convert_style(hc_get_uint2(&t_entry[14]));
						atts[i].size = hc_get_uint2(&t_entry[16]);
					}
				}
			}
			break;
		case HC_FTBL:
			{
				uint4 t_count = hc_get_uint2(&t_buffer[18]);
				if (t_count != 0)
				{
					// The font names are kept in the table's block, which
					// lives as long as the importer does.
					if (!OXTOrTellScript(OXTU_tryrealloc((char **)&fontbuffers, nfontbuffers,
					                                     nfontbuffers + 1, sizeof(char *))))
					{
						t_stat = IO_ERROR;
						break;
					}
					fontbuffers[nfontbuffers++] = t_buffer;
					delete[] fonts;
					fonts = hc_make<Hcfont>(t_count);
					nfonts = 0;
					uint4 offset = 24;
					while (fonts != nullptr && nfonts < t_count && offset + 2 < size)
					{
						fonts[nfonts].id = hc_get_uint2(&t_buffer[offset]);
						fonts[nfonts].name = convert_font(&t_buffer[offset + 2]);
						nfonts++;
						offset += (strlen(&t_buffer[offset + 2]) + 4) & ~1U;
					}
					t_buffer = NULL;
				}
			}
			break;
		case HC_FREE:
		case HC_MAST:
		case HC_PRNT:
		case HC_PRFT:
		case HC_PRST:
		case HC_TAIL:
			break;
		default:
			hcstat_append("Error: unknown section type -> %x", type);
			break;
		}
		delete[] t_buffer;
		// (The blocks can have a great many small things in them)
		if (t_stat != IO_NORMAL || !OXTOrTellScript(OXTMemoryHasRoom()))
			return IO_ERROR;
	}
	return IO_NORMAL;
}

// Ids. Images take the ids of their ICON and CURS resources (scripts say
// "set icon to 7001"), but those ids were never kept apart from each other
// or from the stack's other objects: an ICON and a CURS with one id become
// two images with that id, and an icon can have a card's id. Nothing is
// renumbered (that would break the scripts); the import log says which.
struct HCIdUse
{
	uint4 id;
	OXTObject *object;
};

static bool hc_collect_ids(OXTControl *p_controls, OXTAutoArray<HCIdUse> &x_ids)
{
	OXTControl *t_control = p_controls;
	if (t_control == NULL)
		return true;
	do
	{
		HCIdUse t_use = { t_control->getid(), t_control };
		if (!x_ids.Push(t_use))
			return false;
		if (t_control->gettype() == CT_GROUP &&
		    !hc_collect_ids(((OXTGroup *)t_control)->getcontrols(), x_ids))
			return false;
		t_control = t_control->next();
	}
	while (t_control != p_controls);
	return true;
}

static void hc_describe(OXTObject *p_object, OXTGroup *p_icons, OXTGroup *p_cursors, char *r_buffer, size_t p_size)
{
	OXTAutoStringRefAsCString t_name;
	OXTMust(t_name.Lock(OXTNameGetString(p_object->getname())));
	const char *t_kind;
	if (p_object->getparent() == p_icons && p_icons != NULL)
		t_kind = "ICON";
	else if (p_object->getparent() == p_cursors && p_cursors != NULL)
		t_kind = "CURS";
	else
	{
		switch (p_object->gettype())
		{
		case CT_CARD: t_kind = "card"; break;
		case CT_GROUP: t_kind = "group"; break;
		case CT_BUTTON: t_kind = "button"; break;
		case CT_FIELD: t_kind = "field"; break;
		case CT_IMAGE: t_kind = "image"; break;
		default: t_kind = "object"; break;
		}
	}
	snprintf(r_buffer, p_size, "%s \"%s\"", t_kind, *t_name);
}

static void hc_report_id_clashes(OXTStack *p_stack, OXTGroup *p_icons, OXTGroup *p_cursors)
{
	OXTAutoArray<HCIdUse> t_ids;
	bool t_has_all = true;
	OXTCard *t_card = p_stack->getcards();
	if (t_card != NULL)
	{
		do
		{
			HCIdUse t_use = { t_card->getid(), t_card };
			t_has_all = t_ids.Push(t_use);
			t_card = t_card->next();
		}
		while (t_has_all && t_card != p_stack->getcards());
	}
	if (!t_has_all || !hc_collect_ids(p_stack->getcontrols(), t_ids))
	{
		hcstat_append("Warning: there is no memory to look for objects with the same id");
		return;
	}
	for (uindex_t i = 0 ; i < t_ids.Size() ; i++)
	{
		OXTObject *t_parent = t_ids[i].object->getparent();
		if (t_parent == NULL || (t_parent != p_icons && t_parent != p_cursors))
			continue;
		// each pair once: against everything before it that is not an
		// icon or cursor reported already, and against every object
		for (uindex_t j = 0 ; j < t_ids.Size() ; j++)
		{
			if (j == i || t_ids[j].id != t_ids[i].id)
				continue;
			OXTObject *t_other_parent = t_ids[j].object->getparent();
			bool t_other_is_bitmap = t_other_parent != NULL && (t_other_parent == p_icons || t_other_parent == p_cursors);
			if (t_other_is_bitmap && j < i)
				continue;
			char t_this[300], t_that[300];
			hc_describe(t_ids[i].object, p_icons, p_cursors, t_this, sizeof(t_this));
			hc_describe(t_ids[j].object, p_icons, p_cursors, t_that, sizeof(t_that));
			hcstat_append("Warning: %s and %s have the same id, %u", t_this, t_that, t_ids[i].id);
		}
	}
}

void OXTHcstak::storeinventory(OXTStack *p_stack)
{
	OXTAutoArrayRef t_set;
	if (!OXTArrayCreateMutable(&t_set))
		return;
	OXTAutoStringRef t_resources, t_externals;
	OXTOrTellScript(OXTListCopyAsString(resourcelist, &t_resources) &&
	                OXTArrayStoreValue(*t_set, false, OXTNAME("resources"), *t_resources) &&
	                (externallist == nil ||
	                    (OXTListCopyAsString(externallist, &t_externals) &&
	                     OXTArrayStoreValue(*t_set, false, OXTNAME("externals"), *t_externals))) &&
	                (forksource == nil ||
	                    OXTArrayStoreValue(*t_set, false, OXTNAME("source"), forksource)));
	OXTExecContext ctxt(p_stack, nil, nil);
	p_stack->SetCustomPropertiesElement(ctxt, OXTNAME("uHyperCard"), *t_set);
}

// OXT-Beyond: build() is below, after its parts.

// The card order: the PAGE blocks in the order the LIST block gives them,
// each with as many card ids as the LIST says it holds. Without a usable
// LIST, the PAGE blocks in the order of the file, each up to a zero id.
void OXTHcstak::readpages()
{
	uint4 i;
	bool t_listed = nlistpages != 0 && pagesize >= 8;
	for (i = 0 ; t_listed && i < nlistpages ; i++)
	{
		uint4 b;
		for (b = 0 ; b < npbuffers ; b++)
			if (pbufferids[b] == listpageids[i])
				break;
		if (b == npbuffers)
			t_listed = false;
	}
	uint4 t_capacity = 0;
	if (pagesize >= 8)
		for (i = 0 ; i < npbuffers ; i++)
			t_capacity += pbuffersizes[i] / pagesize + 1;
	if (t_capacity != 0)
	{
		pages = hc_make<uint4>(t_capacity);
		marks = hc_make<uint1>(t_capacity);
	}
	uint4 t_page_count = t_listed ? nlistpages : npbuffers;
	for (uint4 p = 0 ; pages != NULL && marks != NULL && p < t_page_count ; p++)
	{
		uint4 b = p;
		uint4 t_count = UINT32_MAX;
		if (t_listed)
		{
			for (b = 0 ; pbufferids[b] != listpageids[p] ; b++)
				;
			t_count = listpagecounts[p];
		}
		const char *t_page = pbuffers[b];
		for (uint4 k = 0 ; k < t_count && npages < t_capacity ; k++)
		{
			// MW-2008-02-12: [[ Bug 5232 ]] Crash when importing certain HC stack - just added
			//   bounds checks.
			uint4 t_entry = 24 + k * pagesize;
			if (t_entry + 5 > pbuffersizes[b])
				break;
			uint4 t_id = hc_get_uint4(&t_page[t_entry]);
			if (t_id == 0)
			{
				if (t_listed)
					continue;
				break;
			}
			pages[npages] = t_id;
			marks[npages] = t_page[t_entry + 4] & 0x10;
			npages++;
		}
	}
	for (i = 0 ; i < npbuffers ; i++)
		delete[] pbuffers[i];
	if (pbuffers != NULL)
	{
		npbuffers = 0;
		delete[] pbuffers;
		pbuffers = NULL;
		delete[] pbuffersizes;
		pbuffersizes = NULL;
		delete[] pbufferids;
		pbufferids = NULL;
	}
}

void OXTHcstak::buildcards(OXTStack *sptr)
{
	if (npages == 0)
		while (hccards != NULL)
		{
			OXTHccard *cptr = hccards->remove
			                 (hccards);
			OXTCard *newcard = cptr->build(this, sptr);
			newcard->setparent(sptr);
			newcard->appendto(sptr->cards);
			delete cptr;
		}
	else
	{
		for (uint4 i = 0 ; i < npages && hccards != NULL ; i++)
		{
			OXTHccard *cptr = hccards;
			do
			{
				OXTAssert(pages != NULL);
				if (cptr->id == pages[i])
				{
					cptr->remove
					(hccards);
					OXTCard *newcard = cptr->build(this, sptr);
					newcard->setmark(marks[i]);
					newcard->setparent(sptr);
					newcard->appendto(sptr->cards);
					delete cptr;
					break;
				}
				cptr = cptr->next();
			}
			while (cptr != hccards);
		}
		if (hccards != NULL)
			hcstat_append("Warning: cards that are in no page were left out");
	}
}

// The cards newStack made: deleted when HyperCard's cards replace them,
// kept (as before) on a stack that brought none, and kept in front of
// HyperCard's (as before) when newStack put a control on one, since
// deleting the card would leave its controls behind in the stack
void OXTHcstak::putbackcards(OXTStack *sptr, OXTCard *t_made_cards)
{
	bool t_made_has_controls = false;
	if (t_made_cards != NULL)
	{
		OXTCard *t_card = t_made_cards;
		do
		{
			if (t_card->getobjptrs() != NULL)
				t_made_has_controls = true;
			t_card = t_card->next();
		}
		while (t_card != t_made_cards);
	}
	if (sptr->cards == NULL)
		sptr->cards = t_made_cards;
	else if (t_made_has_controls)
	{
		while (sptr->cards != NULL)
		{
			OXTCard *t_card = sptr->cards->remove(sptr->cards);
			t_card->appendto(t_made_cards);
		}
		sptr->cards = t_made_cards;
	}
	else
		while (t_made_cards != NULL)
		{
			OXTCard *t_card = t_made_cards->remove(t_made_cards);
			OXTRecentCardsForgetCard(t_card);
			sptr->uncacheobjectbyid(t_card);
			t_card->removereferences();
			t_card->scheduledelete(false);
		}
}

// The background order: HyperCard's own, the chain from the STAK
// block's first background through each one's next, so "bg 1" names the
// background it named in HyperCard. Backgrounds the chain misses (a
// broken stack) follow in the order of the file.
void OXTHcstak::buildbkgds(OXTStack *sptr)
{
	uint4 t_next = firstbkgd;
	while (hcbkgds != NULL)
	{
		OXTHcbkgd *bgptr = hcbkgds;
		if (t_next != 0)
		{
			do
			{
				if (bgptr->id == t_next)
					break;
				bgptr = bgptr->next();
			}
			while (bgptr != hcbkgds);
			if (bgptr->id != t_next)
				bgptr = hcbkgds;
		}
		bgptr->remove(hcbkgds);
		t_next = bgptr->id == t_next ? bgptr->nextid : 0;
		OXTControl *newobj = bgptr->build(this, sptr);
		newobj->setparent(sptr);
		newobj->appendto(sptr->controls);
		delete bgptr;
	}
}

// Images for the bitmaps of a list, which are in p_owner
void OXTHcstak::buildbitmaps(OXTHcbmap *&x_bitmaps, OXTObject *p_owner, OXTControl *&x_controls)
{
	while (x_bitmaps != NULL)
	{
		OXTHcbmap *bmptr = x_bitmaps->remove
		                  (x_bitmaps);
		OXTControl *newobj = bmptr->build();
		if (newobj != NULL)
		{
			newobj->setparent(p_owner);
			newobj->appendto(x_controls);
		}
		delete bmptr;
	}
}

uint4 OXTHcstak::getmaxid(OXTHcbmap *p_bitmaps)
{
	uint4 t_max_id = 0;
	OXTHcbmap *t_bitmap = p_bitmaps;
	if (t_bitmap != NULL)
		do
		{
			t_max_id = OXTU_max(t_bitmap->id, t_max_id);
			t_bitmap = t_bitmap->next();
		}
		while (t_bitmap != p_bitmaps);
	return t_max_id;
}

// A group of its own for the icons, the cursors or the pictures
OXTGroup *OXTHcstak::buildgroup(const char *p_name, OXTStack *sptr)
{
	OXTGroup *gptr = (OXTGroup *)OXTTemplatesGetGroup()->clone(False, OP_NONE, false);
	gptr->obj_id = ++maxid;
	// MW-2011-08-09: [[ Groups ]] HC backgrounds are shared.
	gptr->flags = (gptr -> flags & ~F_GROUP_ONLY) | F_GROUP_SHARED;
	gptr->setname_cstring(p_name);
	gptr->setparent(sptr);
	OXTControl *cptr = (OXTControl *)gptr;
	cptr->appendto(sptr->controls);
	return gptr;
}

// New: AddColor's colours (HCcd and HCbg resources), drawn when the
// cards and backgrounds were built. Each card or background with any
// gets one image, "HC AddColor", on top of its objects, with the
// blendMultiply ink: black stays black and white takes the colour, as
// in HyperCard 2.2's colour stacks. The images are disabled, so that
// clicks go through them to the objects below; they come last in the
// order of the card's or background's parts and take ids above every
// other object's, so that no number or id scripts know changes.
void OXTHcstak::buildcolorlayers(OXTStack *sptr)
{
	OXTHcaddcolor *t_color = addcolors;
	do
	{
		if (t_color->layer != NULL && (t_color->cptr != NULL || t_color->gptr != NULL))
		{
			OXTControl *t_image = t_color->layer->build(++maxid, false, GXblendMultiply);
			if (t_image != NULL)
			{
				t_image->setflag(True, F_DISABLED);
				if (t_color->cptr != NULL)
				{
					t_image->setparent(sptr);
					t_image->appendto(sptr->controls);
					OXTObjptr *t_optr = new (nothrow) OXTObjptr;
					t_optr->setparent(t_color->cptr);
					t_optr->setid(t_image->getid());
					t_color->cafter->append(t_optr);
				}
				else
				{
					t_image->setparent(t_color->gptr);
					if (t_color->gafter != NULL)
						t_color->gafter->append(t_image);
					else
						t_image->insertto(t_color->gptr->controls);
				}
			}
		}
		t_color = t_color->next();
	}
	while (t_color != addcolors);
}

// HyperCard played boing, harpsichord and flute from its own resource
// fork, so stacks name them without carrying them. A stack whose
// scripts name one, and that has no sound of that name, gets a
// synthesised one after its own sounds.
void OXTHcstak::buildinstruments(OXTStack *sptr)
{
	for (int t_instrument = 0; t_instrument < kHCInstrumentCount; t_instrument++)
	{
		if ((s_hc_instruments & (1u << t_instrument)) == 0)
			continue;
		OXTNewAutoNameRef t_clip_name;
		if (!OXTNameCreateWithNativeChars((const char_t *)OXTHcInstrumentName(t_instrument), OXTCStringLength(OXTHcInstrumentName(t_instrument)), &t_clip_name) ||
		    sptr->getobjname(CT_AUDIO_CLIP, *t_clip_name) != NULL)
			continue;
		int16_t *t_clip_samples;
		uint32_t t_clip_count, t_clip_rate;
		if (!OXTHcSynthInstrument(t_instrument, t_clip_samples, t_clip_count, t_clip_rate))
		{
			OXTNoMemoryTellScript();
			continue;
		}
		OXTAudioClip *t_clip = new (nothrow) OXTAudioClip;
		if (t_clip != NULL)
		{
			// (The clip has no sound without memory for it)
			OXTOrTellScript(t_clip->setmono16(t_clip_samples, t_clip_count, t_clip_rate));
			t_clip->setname(*t_clip_name);
			t_clip->setparent(sptr);
			t_clip->appendto(sptr->aclips);
			// marked, so that `play` gives it HyperCard's notes
			OXTAutoArrayRef t_marker;
			if (OXTArrayCreateMutable(&t_marker) &&
			    OXTArrayStoreValue(*t_marker, false, OXTNAME("source"), OXTSTR("synthesised")))
			{
				OXTExecContext t_ctxt(t_clip, nil, nil);
				t_clip->SetCustomPropertiesElement(t_ctxt, OXTNAME("uHyperCard"), *t_marker);
			}
			hcstat_append("Added HyperCard's \"%s\" sound (synthesised) for the scripts that play it", OXTHcInstrumentName(t_instrument));
		}
		delete[] t_clip_samples;
	}
}

// What build makes of the script, the name, the parts and the texts of a card or a background. The texts
// of a background's fields are with the cards that have them
template<typename T> static size_t hc_size_of_list(T *p_list, size_t (*p_size_of)(T *))
{
	size_t t_size = 0;
	T *t_item = p_list;
	if (t_item != NULL)
		do
		{
			t_size += p_size_of(t_item);
			t_item = t_item->next();
		}
		while (t_item != p_list);
	return t_size;
}

static size_t hc_size_of_string(const char *p_string)
{
	return p_string == NULL ? 0 : HC_SIZE_OF_VALUE + 2 * strlen(p_string);
}

template<typename T> static size_t hc_size_of_layer(T *p_layer)
{
	return hc_size_of_string(p_layer->name) + hc_size_of_string(p_layer->script) +
	       (p_layer->nobjects + 2) * sizeof(OXTObjptr) +
	       hc_size_of_list<OXTHcbutton>(p_layer->hcbuttons, [](OXTHcbutton *p_button) {
	           return sizeof(OXTButton) + hc_size_of_string(p_button->name) + hc_size_of_string(p_button->script);
	       }) +
	       // (one that scrolls has a scrollbar)
	       hc_size_of_list<OXTHcfield>(p_layer->hcfields, [](OXTHcfield *p_field) {
	           return sizeof(OXTField) + sizeof(OXTScrollbar) + hc_size_of_string(p_field->name) + hc_size_of_string(p_field->script);
	       }) +
	       hc_size_of_list<OXTHctext>(p_layer->hctexts, [](OXTHctext *p_text) { return p_text->getsizeofparagraphs(); });
}

size_t OXTHcstak::getsizeofobjects()
{
	return hc_size_of_string(script) +
	       hc_size_of_list<OXTHccard>(hccards, [](OXTHccard *p_card) { return sizeof(OXTCard) + hc_size_of_layer(p_card); }) +
	       hc_size_of_list<OXTHcbkgd>(hcbkgds, [](OXTHcbkgd *p_background) { return sizeof(OXTGroup) + hc_size_of_layer(p_background); });
}

OXTStack *OXTHcstak::build()
{
	OXTStack *sptr = OXTTemplatesGetStack()->clone();
	// clone() sends newStack, and a handler that refers to a card of the new
	// stack (the IDE's do) makes the template card on a stack that has none
	// (OXTStack::getchildbyid and the others). Take any such card off
	// now, so that HyperCard's first card is the stack's first card; it is
	// deleted once the stack has its own cards.
	OXTCard *t_made_cards = sptr->cards;
	sptr->cards = NULL;
	sptr->curcard = NULL;
	sptr->flags |= F_HC_STACK | F_HC_ADDRESSING | F_DYNAMIC_PATHS;
	const char *tname = strrchr(name, PATH_SEPARATOR);
	if (tname != NULL)
		tname += 1;
	else
		tname = name;
	sptr->setname_cstring(tname);
	delete[] name;
	if (script != NULL)
	{
		OXTAutoStringRef t_script;
		if (hc_string(script, &t_script))
			sptr->setscript(*t_script);
		delete[] script;
		sptr->m_script.DeleteHandlers();
	}
	name = script = NULL;
	sptr->rect = rect;
	// MW-2012-02-17: [[ LogFonts ]] Set the font attributes of the object.
	sptr -> setfontattrs(OXTSTR(HC_DEFAULT_TEXT_FONT), HC_DEFAULT_TEXT_SIZE, FA_DEFAULT_STYLE);
	sptr->fontheight = heightfromsize(HC_DEFAULT_TEXT_SIZE);
	readpages();
	buildcards(sptr);
	putbackcards(sptr, t_made_cards);
	sptr->curcard = sptr->cards;
	buildbkgds(sptr);
	buildbitmaps(hcbmaps, sptr, sptr->controls);
	// the highest icon or cursor id, which the stack's id must not be below
	uint4 t_max_bitmap_id = OXTU_max(getmaxid(icons), getmaxid(cursors));
	OXTGroup *t_icon_group = NULL;
	OXTGroup *t_cursor_group = NULL;
	if (icons != NULL)
	{
		t_icon_group = buildgroup("HC Icons", sptr);
		buildbitmaps(icons, t_icon_group, t_icon_group->controls);
	}
	if (cursors != NULL)
	{
		t_cursor_group = buildgroup("HC cursors", sptr);
		buildbitmaps(cursors, t_cursor_group, t_cursor_group->controls);
	}
	while (palettes != NULL)
	{
		OXTHcplte *pptr = palettes->remove(palettes);
		pptr->build(this, sptr);
		delete pptr;
	}
	if (pictures != NULL)
	{
		// New: the stack's PICT resources. The group and its images take
		// ids above every other object's and icon's, and come after the
		// groups imports have always made, so nothing before them moves.
		maxid = OXTU_max(maxid, t_max_bitmap_id);
		OXTGroup *gptr = buildgroup("HC Pictures", sptr);
		while (pictures != NULL)
		{
			OXTHcpict *pptr = pictures->remove(pictures);
			OXTControl *newobj = pptr->build(++maxid);
			if (newobj != NULL)
			{
				newobj->setparent(gptr);
				newobj->appendto(gptr->controls);
			}
			delete pptr;
		}
	}
	if (addcolors != NULL)
	{
		maxid = OXTU_max(maxid, t_max_bitmap_id);
		buildcolorlayers(sptr);
	}
	while (snds != NULL)
	{
		OXTHcsnd *sndptr = snds->remove
		                  (snds);
		OXTAudioClip *aptr = sndptr->build();
		aptr->setparent(sptr);
		aptr->appendto(sptr->aclips);
		delete sndptr;
	}
	buildinstruments(sptr);
	if (t_icon_group != NULL || t_cursor_group != NULL)
		hc_report_id_clashes(sptr, t_icon_group, t_cursor_group);
	// Icon and cursor ids never raised maxid, so a stack whose icons have
	// higher ids than its other objects (HyperBattleship!'s 5001-8012 over
	// 3743) gave the next object made in it an icon's id. New imports start
	// the stack's ids above them; the imported objects keep their ids.
	sptr->obj_id = OXTU_max(maxid, t_max_bitmap_id);
	if (resourcelist != nil)
		storeinventory(sptr);
	return sptr;
}


IO_stat hc_import(OXTStringRef name, IO_handle stream, OXTStack *&sptr)
{
	maxid = 0;
	s_hc_instruments = 0;
	OXTHyperCardSetImportStatus(kOXTEmptyString);

    char* t_cname;
    if(!OXTStringConvertToCString(name, t_cname))
		return IO_ERROR;
	// The importer frees its names with delete[], so hand it one from new[].
	char *t_name = hc_make<char>(strlen(t_cname) + 1);
	if (t_name == NULL)
	{
		OXTMemoryDeleteArray(t_cname);
		return IO_ERROR;
	}
	strcpy(t_name, t_cname);
	OXTMemoryDeleteArray(t_cname);
	
    OXTHcstak *hcstak = new (nothrow) OXTHcstak(t_name);
	// the file's path as given, to look for its resource fork beside it
	hcstak->path = OXTValueRetain(name);
	hcstat_append("Loading stack %s...", t_name);
	uindex_t startlen = OXTStringGetLength(s_import_status);
	IO_stat stat;
	stat = hcstak->read(stream);
	// The stack is made of many small things, and with half of them it is none. So it is measured first
	if (stat == IO_NORMAL && !OXTOrTellScript(OXTMemoryHasRoomFor(hcstak->getsizeofobjects())))
		stat = IO_ERROR;
	if (stat == IO_NORMAL)
		sptr = hcstak->build();
	
	delete hcstak;
	// Show the import log, if it says anything, only for a stack that was
	// read: on an error sptr was never set.
	if (stat == IO_NORMAL && !OXTErrorDialogsAreLocked() && OXTStringGetLength(s_import_status) != startlen)
	{
		OXTStack *tptr = OXTDefaultStackGet()->findstackname(OXTN_hcstat);
		if (tptr != NULL)
		{
			sptr->open();
			tptr->openrect(OXTDefaultStackGet()->getrect(), WM_MODELESS,
			               NULL, WP_DEFAULT, OP_NONE);
		}
	}
	return stat;
}


