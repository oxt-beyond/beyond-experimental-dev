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
   Seth Morrow (2026) and Tom Perry (2026); its Git history and CHANGELOG.md
   say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "scriptresult.h"
#include "engine-settings.h"
#include "oxterror.h"
#include "variable.h"
#include "osspec.h"

#include "scriptpt.h"
#include "util.h"

#include "exec-strings.h"

#include "date.h"

#include "foundation-chunk.h"
#include "patternmatcher.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

// What toLower, toUpper and what is sorted or compared as "international" go by
static OXTLocaleRef s_locale = nil;

bool OXTStringsInitialize(void)
{
	s_locale = OXTS_getsystemlocale();
	return s_locale != nil;
}

void OXTStringsFinalize(void)
{
	if (s_locale != nil)
		OXTLocaleRelease(s_locale);
	s_locale = nil;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTStringsSplit(OXTStringRef p_string, codepoint_t p_separator, OXTStringRef*&r_strings, uindex_t& r_count)
{
	uindex_t t_current = 0;
	uindex_t t_found = 0;
    
	OXTAutoStringRefArray t_strings;
    
	uindex_t t_count = 0;
    
	while (OXTStringFirstIndexOfChar(p_string, p_separator, t_current, kOXTStringOptionCompareExact, t_found))
	{
		if (!t_strings.Extend(t_count + 1))
			return false;
		if (!OXTStringCopySubstring(p_string, OXTRangeMakeMinMax(t_current, t_found), t_strings[t_count++]))
			return false;
        
		t_current = t_found + 1;
	}
    
	if (!t_strings.Extend(t_count + 1))
		return false;
	if (!OXTStringCopySubstring(p_string, OXTRangeMakeMinMax(t_current, OXTStringGetLength(p_string)), t_strings[t_count++]))
		return false;
    
	t_strings.Take(r_strings, r_count);
	return true;
}

bool OXTStringsSplit(OXTStringRef p_string, OXTStringRef p_separator, OXTStringRef*&r_strings, uindex_t& r_count)
{
	uindex_t t_current = 0;
	uindex_t t_found = 0;

	OXTAutoStringRefArray t_strings;

	uindex_t t_count = 0;

	while (OXTStringFirstIndexOf(p_string, p_separator, t_current, kOXTStringOptionCompareExact, t_found))
	{
		if (!t_strings.Extend(t_count + 1))
			return false;
		if (!OXTStringCopySubstring(p_string, OXTRangeMakeMinMax(t_current, t_found), t_strings[t_count++]))
			return false;

		t_current = t_found + OXTStringGetLength(p_separator);
	}

	if (!t_strings.Extend(t_count + 1))
		return false;
	if (!OXTStringCopySubstring(p_string, OXTRangeMakeMinMax(t_current, OXTStringGetLength(p_string)), t_strings[t_count++]))
		return false;

	t_strings.Take(r_strings, r_count);
	return true;
}

////////////////////////////////////////////////////////////////////////////////

void OXTStringsEvalToLower(OXTExecContext& ctxt, OXTStringRef p_string, OXTStringRef& r_lower)
{
	OXTStringRef t_string = nil;
	if (!OXTStringMutableCopy(p_string, t_string) ||
		!OXTStringLowercase(t_string, s_locale) ||
		!OXTStringCopyAndRelease(t_string, r_lower))
	{
		OXTValueRelease(t_string);
		ctxt.Throw();
	}
}

void OXTStringsEvalToUpper(OXTExecContext& ctxt, OXTStringRef p_string, OXTStringRef& r_upper)
{
	OXTStringRef t_string = nil;
	if (!OXTStringMutableCopy(p_string, t_string) ||
		!OXTStringUppercase(t_string, s_locale) ||
		!OXTStringCopyAndRelease(t_string, r_upper))
	{
		OXTValueRelease(t_string);
		ctxt.Throw();
	}
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: HyperCard's characters. In a stack whose hyperTalkCompatible
//   is true (OXTExecContext::IsHyperTalkCompatible), numToChar and charToNum
//   number the characters as HyperCard did, by the Mac's character set
//   (MacRoman) on every platform, where otherwise they use the platform's,
//   which is MacRoman only on the Mac: numToChar(165) is a bullet there, as
//   in HyperCard, where on Windows and Linux it is a yen sign. And 13 is
//   the return that ends a line, as in HyperCard, which ended a line with
//   a carriage return (13) where this engine ends one with a linefeed
//   (10): the two change places, so numToChar(13) is the return and
//   numToChar(10) a carriage return, which this engine does not read as
//   the end of a line, as HyperCard did not read a linefeed so
static unichar_t OXTStringsHyperTalkCharOfNum(uinteger_t p_number)
{
    if (p_number == 13)
        return '\n';
    if (p_number == 10)
        return '\r';
    return (unichar_t)OXTUnicodeMapFromNative_MacRoman((char_t)p_number);
}

// The number of p_char in HyperCard's characters (above); one MacRoman
//   does not have is a question mark, as one the platform's characters
//   do not have is in other stacks
static uinteger_t OXTStringsHyperTalkNumOfChar(unichar_t p_char)
{
    if (p_char == '\n')
        return 13;
    if (p_char == '\r')
        return 10;
    char_t t_number;
    if (OXTUnicodeMapToNative_MacRoman(&p_char, 1, t_number))
        return t_number;
    return '?';
}

void OXTStringsEvalNumToChar(OXTExecContext &ctxt, uinteger_t p_codepoint, OXTValueRef& r_character)
{
    // Choose the correct type based on the Unicode setting of the context
    if (ctxt.GetUseUnicode())
    {
        // For compatibility, ignore the upper 16 bits
        uint16_t t_val;
        t_val = p_codepoint;
        
        // To maintain backwards compatibility, this needs to return a dataref
        OXTAutoDataRef t_data;
        if (!OXTDataCreateWithBytes((byte_t*)&t_val, 2, &t_data))
        {
            ctxt . Throw();
            return;
        }
        r_character = OXTValueRetain(*t_data);
    }
    // OXT-Beyond: HyperCard's characters in a HyperCard stack (above)
    else if (ctxt.IsHyperTalkCompatible())
    {
        unichar_t t_char;
        t_char = OXTStringsHyperTalkCharOfNum(p_codepoint % 256);
        if (!OXTStringCreateWithChars(&t_char, 1, (OXTStringRef&)r_character))
            ctxt . Throw();
    }
    else
        // AL-2014-03-26: [[ Bug 11996 ]] For backwards compatibility, we must
        //  use codepoint % 256 here.
        OXTStringsEvalNumToNativeChar(ctxt, p_codepoint % 256, (OXTStringRef&)r_character);
}

void OXTStringsEvalNumToNativeChar(OXTExecContext& ctxt, uinteger_t p_codepoint, OXTStringRef& r_character)
{
    // Is the supplied codepoint valid for a native char?
    if (p_codepoint < 256)
    {
        char_t t_char;
        t_char = p_codepoint;
        if (OXTStringCreateWithNativeChars(&t_char, 1, r_character))
            return;
    }
    else
    {
        // Invalid character number
        if (OXTStringCreateWithNativeChars((char_t*)"?", 1, r_character))
            return;
    }

	ctxt . Throw();
}

void OXTStringsEvalNumToUnicodeChar(OXTExecContext &ctxt, uinteger_t p_codepoint, OXTStringRef& r_character)
{
    // Check that the codepoint is within the encodable range for UTF-16 (values
    // outside this range may be representable in other encodings but are not
    // permissable as Unicode codepoints)
    //
    // Note that this only checks that the codepoint is in the first 16 planes
    // and not that the codepoint is valid in other ways.
    if (p_codepoint > 0x10FFFF)
    {
        // Invalid codepoint. Substitute the Unicode replacement character
        p_codepoint = 0xFFFD;
    }
    
    // Does this need encoding as a surrogate pair?
    if (p_codepoint > 0xFFFF)
    {
        // Encode into the leading and trailing surrogates
        unichar_t t_lead, t_trail;
        p_codepoint -= 0x10000;
        t_lead = (p_codepoint >> 10) + 0xD800;
        t_trail = (p_codepoint & 0x3FF) + 0xDC00;
        
        // Turn this into a string
        unichar_t t_string[2] = { t_lead, t_trail };
        if (OXTStringCreateWithChars(t_string, 2, r_character))
            return;
    }
    else
    {
        // No special encoding is required
        unichar_t t_char = p_codepoint;
        if (OXTStringCreateWithChars(&t_char, 1, r_character))
            return;
    }
    
    // Something went wrong
    ctxt . Throw();
}

void OXTStringsEvalCharToNum(OXTExecContext& ctxt, OXTValueRef p_character, OXTValueRef& r_codepoint)
{
    // OXT-Beyond: HyperCard's characters in a HyperCard stack (above): the
    //   number of the first character. Bytes (data) keep their numbers
    if (!ctxt.GetUseUnicode() && ctxt.IsHyperTalkCompatible()
        && OXTValueGetTypeCode(p_character) != kOXTValueTypeCodeData)
    {
        OXTAutoStringRef t_string;
        if (!ctxt.ConvertToString(p_character, &t_string))
        {
            ctxt . Throw();
            return;
        }
        if (OXTStringIsEmpty(*t_string))
            r_codepoint = OXTValueRetain(kOXTEmptyString);
        else if (!OXTNumberCreateWithUnsignedInteger(OXTStringsHyperTalkNumOfChar(OXTStringGetCharAtIndex(*t_string, 0)), (OXTNumberRef&)r_codepoint))
            ctxt . Throw();
        return;
    }

	// This function has to be backwards compatible and do the broken stuff...
    OXTAutoDataRef t_data;
    if (!ctxt.ConvertToData(p_character, &t_data))
    {
        ctxt . Throw();
        return;
    }
    // In case of empty string as input, the result must be empty
    if (OXTDataIsEmpty(*t_data))
    {
        r_codepoint = OXTValueRetain(kOXTEmptyString);
        return;
    }
    else if (ctxt.GetUseUnicode())
    {
        if (OXTDataGetLength(*t_data) >= 2)
        {
            const uint16_t *t_val;
            t_val = (const uint16_t*)OXTDataGetBytePtr(*t_data);
            if (!OXTNumberCreateWithUnsignedInteger(*t_val, (OXTNumberRef&)r_codepoint))
            {
                ctxt . Throw();
                return;
            }
            return;
        }
    }
    else
    {
        if (!OXTNumberCreateWithUnsignedInteger(OXTDataGetByteAtIndex(*t_data, 0), (OXTNumberRef&)r_codepoint))
        {
            ctxt . Throw();
            return;
        }
        return;
    }
    
    if (!OXTNumberCreateWithUnsignedInteger(~0, (OXTNumberRef&)r_codepoint))
    {
        ctxt . Throw();
        return;
    }
}

void OXTStringsEvalNativeCharToNum(OXTExecContext& ctxt, OXTStringRef p_character, uinteger_t& r_codepoint)
{
    // An empty string must return 0
    if (OXTStringIsEmpty(p_character))
    {
        r_codepoint = 0;
        return;
    }
    // Otherwise, only accept strings containing a single character
    if (OXTStringGetLength(p_character) == 1)
    {
        r_codepoint = OXTStringGetNativeCharAtIndex(p_character, 0);
        return;
    }
    
    ctxt.Throw();
}

void OXTStringsEvalUnicodeCharToNum(OXTExecContext& ctxt, OXTStringRef p_character, uinteger_t& r_codepoint)
{
    // If the string has two characters, it must consist of surrogates
    if (OXTStringGetLength(p_character) == 2)
    {
        // Check for a valid surrogate pair
        unichar_t t_lead, t_trail;
        t_lead = OXTStringGetCharAtIndex(p_character, 0);
        t_trail = OXTStringGetCharAtIndex(p_character, 1);
        if (0xD800 <= t_lead && t_lead <= 0xDBFF && 0xDC00 <= t_trail && t_trail <= 0xDFFF)
        {
            // Valid surrogate pair
            r_codepoint = 0x10000 + ((t_lead - 0xD800) << 10) + (t_trail - 0xDC00);
            return;
        }
    }
    else if (OXTStringGetLength(p_character) == 1)
    {
        // Just take the value in the string
        r_codepoint = OXTStringGetCodepointAtIndex(p_character, 0);
        return;
    }
    else if (OXTStringIsEmpty(p_character))
    {
        // Empty string must return 0
        r_codepoint = 0;
        return;
    }
    
    ctxt.Throw();
}

// AL-2014-10-21: [[ Bug 13740 ]] numToByte should return a DataRef
void OXTStringsEvalNumToByte(OXTExecContext& ctxt, integer_t p_byte, OXTDataRef& r_byte)
{
	byte_t t_byte_as_char;
	t_byte_as_char = (byte_t)p_byte;
	if (OXTDataCreateWithBytes(&t_byte_as_char, 1, r_byte))
		return;

	ctxt . Throw();
}

void OXTStringsEvalByteToNum(OXTExecContext& ctxt, OXTStringRef p_byte, integer_t& r_codepoint)
{
    if (OXTStringIsEmpty(p_byte))
    {
        r_codepoint = 0;
        return;
    }
    else if (OXTStringGetLength(p_byte) == 1)
	{
		r_codepoint = OXTStringGetNativeCharAtIndex(p_byte, 0);
		return;
	}

	ctxt . LegacyThrow(EE_BYTETONUM_BADSOURCE);
}

////////////////////////////////////////////////////////////////////////////////

struct OXTStringEncodingName
{
    const char *m_name;
    OXTStringEncoding m_encoding;
};

// These names must match the formatting of character encoding names as output
// by the algorithm described in section 1.4 of the Unicode Consortium TR22.
static OXTStringEncodingName OXTStringEncodingNames[] =
{
    {"ascii", kOXTStringEncodingASCII},
    {"iso88591", kOXTStringEncodingISO8859_1},
    {"macroman", kOXTStringEncodingMacRoman},
    {"native", kOXTStringEncodingNative},
    {"utf16", kOXTStringEncodingUTF16},
    {"utf16be", kOXTStringEncodingUTF16BE},
    {"utf16le", kOXTStringEncodingUTF16LE},
    {"utf32", kOXTStringEncodingUTF32},
    {"utf32be", kOXTStringEncodingUTF32BE},
    {"utf32le", kOXTStringEncodingUTF32LE},
    {"utf8", kOXTStringEncodingUTF8},
    {"cp1252", kOXTStringEncodingWindows1252},
    
    {NULL, 0},
};

bool OXTStringsEvalTextEncoding(OXTStringRef p_encoding, OXTStringEncoding &r_encoding)
{
    // First, map the incoming charset name according to the rules in Unicode TR22:
    //  Delete all characters except a-zA-Z0-9
    //  Map A-Z to a-z
    //  From left-to-right, delete each 0 not preceded by a digit
    OXTAutoArray<char_t> t_cleaned;
    if (!t_cleaned.New(OXTStringGetLength(p_encoding) + 1))   // Cannot exceed incoming length
        return false;
    
    uindex_t t_cleaned_len;
    t_cleaned_len = 0;
    
    bool t_in_number;
    t_in_number = false;
    for (uindex_t i = 0; i < OXTStringGetLength(p_encoding); i++)
    {
        unichar_t t_char;
        t_char = OXTStringGetCharAtIndex(p_encoding, i);
        
        // All important characters are in the ASCII range (filtering here
        // avoids problems with the subsequent tolower call and non-ASCII chars)
        if (t_char > 128)
        {
            t_in_number = false;
            continue;
        }

        t_char = tolower(t_char);
        
        if (t_char >= 'a' && t_char <= 'z')
        {
            t_in_number = false;
            t_cleaned[t_cleaned_len++] = t_char;
        }
        else if (t_char == '0' && t_in_number)
        {
            t_cleaned[t_cleaned_len++] = t_char;
        }
        else if (t_char >= '1' && t_char <= '9')
        {
            t_in_number = true;
            t_cleaned[t_cleaned_len++] = t_char;
        }
    }
    
    // Terminate the cleaned name
    t_cleaned[t_cleaned_len++] = '\0';
    
    // Search the encoding table
    uindex_t t_index;
    t_index = 0;
    while (OXTStringEncodingNames[t_index].m_name != NULL)
    {
        if (strncmp(OXTStringEncodingNames[t_index].m_name, (const char*)&t_cleaned[0], t_cleaned_len) == 0)
        {
            r_encoding = OXTStringEncodingNames[t_index].m_encoding;
            return true;
        }
        
        t_index++;
    }
    
    // Encoding could not be recognised
    return false;
}

void OXTStringsEvalTextDecode(OXTExecContext& ctxt, OXTStringRef p_encoding, OXTDataRef p_data, OXTStringRef &r_string)
{
    OXTStringEncoding t_encoding;
    if (!OXTStringsEvalTextEncoding(p_encoding, t_encoding))
    {
        ctxt.LegacyThrow(EE_TEXTDECODE_BADENCODING);
        return;
    }
    
    OXTAutoStringRef t_string;
    if (!OXTStringDecode(p_data, t_encoding, false, r_string))
    {
        ctxt.LegacyThrow(EE_TEXTDECODE_FAILED);
        return;
    }
}

void OXTStringsEvalTextEncode(OXTExecContext& ctxt, OXTStringRef p_encoding, OXTStringRef p_string, OXTDataRef &r_data)
{
    OXTStringEncoding t_encoding;
    if (!OXTStringsEvalTextEncoding(p_encoding, t_encoding))
    {
        ctxt.LegacyThrow(EE_TEXTENCODE_BADENCODING);
        return;
    }
    
    OXTAutoDataRef t_data;
    if (!OXTStringEncode(p_string, t_encoding, false, r_data))
    {
        ctxt.LegacyThrow(EE_TEXTENCODE_FAILED);
        return;
    }
}

void OXTStringsEvalNormalizeText(OXTExecContext& ctxt, OXTStringRef p_text, OXTStringRef p_form, OXTStringRef &r_string)
{
    bool t_success;
    if (OXTStringIsEqualToCString(p_form, "NFC", kOXTStringOptionCompareCaseless))
    {
        t_success = OXTStringNormalizedCopyNFC(p_text, r_string);
    }
    else if (OXTStringIsEqualToCString(p_form, "NFD", kOXTStringOptionCompareCaseless))
    {
        t_success = OXTStringNormalizedCopyNFD(p_text, r_string);
    }
    else if (OXTStringIsEqualToCString(p_form, "NFKC", kOXTStringOptionCompareCaseless))
    {
        t_success = OXTStringNormalizedCopyNFKC(p_text, r_string);
    }
    else if (OXTStringIsEqualToCString(p_form, "NFKD", kOXTStringOptionCompareCaseless))
    {
        t_success = OXTStringNormalizedCopyNFKD(p_text, r_string);
    }
    else
    {
        ctxt.LegacyThrow(EE_NORMALIZETEXT_BADFORM);
        return;
    }
    
    if (!t_success)
        ctxt.Throw();
}

struct OXTUnicodePropertyMapping
{
    OXTUnicodeProperty m_propid;
    const char *m_name;
};

const OXTUnicodePropertyMapping OXTUnicodePropertyMap[] =
{
    // Missing properties that are present in TR44:
    //  Name Alias
    //  Script Extensions
    //  Decomposition Mapping
    //  Composition Exclusion
    //  FC NFKC Closure (deprecated)
    //  Expands On NFC (deprecated)
    //  Expands On NFD (deprecated)
    //  Expands On NFKC (deprecated)
    //  Expands On NFKD (deprecated)
    //  NFKC Casefold
    //  Ideographic
    //  Unicode Radical Stroke
    //  Indic Matra Category
    //  Indic Syllabic Category
    
    // Properties we include but TR44 lacks: (capitalised in the table)
    //  Case Sensitive
    //  NFC Inert
    //  NFD Inert
    //  NFKC Inert
    //  NFKD Inert
    //  Segment Starter
    //  POSIX Alnum
    //  POSIX Blank
    //  POSIX Graph
    //  POSIX Print
    //  POSIX Hex Digit
    //  Lead Canonical Combining Class
    //  Trail Canonical Combining Class
    //  General Category Mask
    
    {kOXTUnicodePropertyAlphabetic, "Alphabetic"},
    {kOXTUnicodePropertyASCIIHex, "ASCII Hex Digit"},
    {kOXTUnicodePropertyBidiControl, "Bidi Control"},
    {kOXTUnicodePropertyBidiMirrored, "Bidi Mirrored"},
    {kOXTUnicodePropertyDash, "Dash"},
    {kOXTUnicodePropertyDefaultIgnorable, "Default Ignorable Codepoint"},
    {kOXTUnicodePropertyDeprecated, "Deprecated"},
    {kOXTUnicodePropertyDiacritic, "Diacritic"},
    {kOXTUnicodePropertyExtender, "Extender"},
    {kOXTUnicodePropertyFullCompositionExclusion, "Full Composition Exclusion"},
    {kOXTUnicodePropertyGraphemeBase, "Grapheme Base"},
    {kOXTUnicodePropertyGraphemeExtended, "Grapheme Extend"},
    {kOXTUnicodePropertyGraphemeLink, "Grapheme Link"},
    {kOXTUnicodePropertyHexDigit, "Hex Digit"},
    {kOXTUnicodePropertyHyphen, "Hyphen"},
    {kOXTUnicodePropertyIDContinue, "ID Continue"},
    {kOXTUnicodePropertyIDStart, "ID Start"},
    {kOXTUnicodePropertyIDSBinaryOperator, "IDS Binary Operator"},
    {kOXTUnicodePropertyIDSTrinaryOperator, "IDS Trinary Operator"},
    {kOXTUnicodePropertyJoinControl, "Join Control"},
    {kOXTUnicodePropertyLocalOrderException, "Logical Order Exception"},
    {kOXTUnicodePropertyLowercase, "Lowercase"},
    {kOXTUnicodePropertyMath, "Math"},
    {kOXTUnicodePropertyNoncharacterCodePoint, "Noncharacter Codepoint"},
    {kOXTUnicodePropertyQuotationMark, "Quotation Mark"},
    {kOXTUnicodePropertyRadical, "Radical"},
    {kOXTUnicodePropertySoftDotted, "Soft Dotted"},
    {kOXTUnicodePropertyTerminalPunctuation, "Terminal Punctuation"},
    {kOXTUnicodePropertyUnifiedIdeograph, "Unified Ideograph"},
    {kOXTUnicodePropertyUppercase, "Uppercase"},
    {kOXTUnicodePropertyWhiteSpace, "White Space"},
    {kOXTUnicodePropertyXIDContinue, "XID Continue"},
    {kOXTUnicodePropertyXIDStart, "XID Start"},
    {kOXTUnicodePropertyCaseSensitive, "CASE SENSITIVE"},
    {kOXTUnicodePropertySTerminal, "STerm"},
    {kOXTUnicodePropertyVariationSelector, "Variation Selector"},
    {kOXTUnicodePropertyNFDInert, "NFD INERT"},
    {kOXTUnicodePropertyNFKDInert, "NFKD INERT"},
    {kOXTUnicodePropertyNFCInert, "NFC INERT"},
    {kOXTUnicodePropertyNFKCInert, "NFKC INERT"},
    {kOXTUnicodePropertySegmentStarter, "SEGMENT STARTER"},
    {kOXTUnicodePropertyPatternSyntax, "Pattern Syntax"},
    {kOXTUnicodePropertyPatternWhiteSpace, "Pattern White Space"},
    {kOXTUnicodePropertyPosixAlnum, "POSIX ALNUM"},
    {kOXTUnicodePropertyPosixBlank, "POSIX BLANK"},
    {kOXTUnicodePropertyPosixGraph, "POSIX GRAPH"},
    {kOXTUnicodePropertyPosixPrint, "POSIX PRINT"},
    {kOXTUnicodePropertyPosixHexDigit, "POSIX HEX DIGIT"},
    {kOXTUnicodePropertyCased, "Cased"},
    {kOXTUnicodePropertyCaseIgnorable, "Case Ignorable"},
    {kOXTUnicodePropertyChangesWhenLowercased, "Changes When Lowercased"},
    {kOXTUnicodePropertyChangesWhenUppercased, "Changes When Uppercased"},
    {kOXTUnicodePropertyChangesWhenTitlecased, "Changes When Titlecased"},
    {kOXTUnicodePropertyChangesWhenCaseFolded, "Changes When Casefolded"},
    {kOXTUnicodePropertyChangesWhenCaseMapped, "Changes When Casemapped"},
    {kOXTUnicodePropertyChangesWhenNFKCCaseFolded, "Changes When NFKC Casefolded"},
    
    {kOXTUnicodePropertyBidiClass, "Bidi Class"},
    {kOXTUnicodePropertyBlock, "Block"},
    {kOXTUnicodePropertyCanonicalCombiningClass, "Canonical Combining Class"},
    {kOXTUnicodePropertyDecompositionType, "Decomposition Type"},
    {kOXTUnicodePropertyEastAsianWidth, "East Asian Width"},
    {kOXTUnicodePropertyGeneralCategory, "General Category"},
    {kOXTUnicodePropertyJoiningGroup, "Joining Group"},
    {kOXTUnicodePropertyJoiningType, "Joining Type"},
    {kOXTUnicodePropertyLineBreak, "Line Break"},
    {kOXTUnicodePropertyNumericType, "Numeric Type"},
    {kOXTUnicodePropertyScript, "Script"},
    {kOXTUnicodePropertyHangulSyllableType, "Hangul Syllable Type"},
    {kOXTUnicodePropertyNFDQuickCheck, "NFD Quick Check"},
    {kOXTUnicodePropertyNFKDQuickCheck, "NFKD Quick Check"},
    {kOXTUnicodePropertyNFCQuickCheck, "NFC Quick Check"},
    {kOXTUnicodePropertyNFKCQuickCheck, "NFKC Quick Check"},
    {kOXTUnicodePropertyLeadCanonicalCombiningClass, "LEAD CANONICAL COMBINING CLASS"},
    {kOXTUnicodePropertyTrailCanonicalCombiningClass, "TRAIL CANONICAL COMBINING CLASS"},
    {kOXTUnicodePropertyGraphemeClusterBreak, "Grapheme Cluster Break"},
    {kOXTUnicodePropertySentenceBreak, "Sentence Break"},
    {kOXTUnicodePropertyWordBreak, "Word Break"},
    {kOXTUnicodePropertyBidiPairedBracketType, "Bidi Paired Bracket Type"},
    
    {kOXTUnicodePropertyGeneralCategoryMask, "GENERAL CATEGORY MASK"},
    
    {kOXTUnicodePropertyNumericValue, "Numeric Value"},
    
    {kOXTUnicodePropertyBidiMirroringGlyph, "Bidi Mirroring Glyph"},
    {kOXTUnicodePropertySimpleCaseFolding, "Simple Case Folding"},
    {kOXTUnicodePropertySimpleLowercaseMapping, "Simple Lowercase Mapping"},
    {kOXTUnicodePropertySimpleTitlecaseMapping, "Simple Titlecase Mapping"},
    {kOXTUnicodePropertySimpleUppercaseMapping, "Simple Uppercase Mapping"},
    {kOXTUnicodePropertyBidiPairedBracket, "Bidi Paired Bracket"},
    
    {kOXTUnicodePropertyAge, "Age"},
    {kOXTUnicodePropertyCaseFolding, "Case Folding"},
    {kOXTUnicodePropertyISOComment, "ISO Comment"},
    {kOXTUnicodePropertyLowercaseMapping, "Lowercase Mapping"},
    {kOXTUnicodePropertyName, "Name"},
    {kOXTUnicodePropertyTitlecaseMapping, "Titlecase Mapping"},
    {kOXTUnicodePropertyUnicode1Name, "Unicode 1 Name"},
    {kOXTUnicodePropertyUppercaseMapping, "Uppercase Mapping"},
    
    {OXTUnicodeProperty(0), NULL},
};

static bool OXTStringsMapCodepointPropertyNameToID(OXTStringRef p_name, OXTUnicodeProperty& r_propid)
{
    // Treat spaces and underscores as identical (for compatibility with Unicode's official names)
    OXTAutoStringRef t_name;
    if (!OXTStringMutableCopy(p_name, &t_name))
        return false;
    if (!OXTStringFindAndReplaceChar(*t_name, '_', ' ', kOXTStringOptionCompareExact))
        return false;
    
    const OXTUnicodePropertyMapping *t_mapping;
    t_mapping = OXTUnicodePropertyMap;
    while (t_mapping->m_name != NULL)
    {
        if (OXTStringIsEqualToCString(*t_name, t_mapping->m_name, kOXTStringOptionCompareCaseless))
        {
            r_propid = t_mapping->m_propid;
            return true;
        }
        
        t_mapping++;
    }
    
    return false;
}

void OXTStringsEvalCodepointProperty(OXTExecContext& ctxt, OXTStringRef p_codepoint, OXTStringRef p_property, OXTValueRef &r_value)
{
    // Verify that we have a single codepoint
    if (OXTStringGetLength(p_codepoint) != 1
        && (OXTStringGetLength(p_codepoint) != 2 || !OXTStringIsValidSurrogatePair(p_codepoint, 0)))
    {
        ctxt.LegacyThrow(EE_CODEPOINTPROPERTY_BADCODEPOINT);
        return;
    }
    
    codepoint_t t_codepoint;
    t_codepoint = OXTStringGetCodepointAtIndex(p_codepoint, 0);
    
    // Look up the property ID
    OXTUnicodeProperty t_propid;
    if (!OXTStringsMapCodepointPropertyNameToID(p_property, t_propid))
    {
        ctxt.LegacyThrow(EE_CODEPOINTPROPERTY_BADPROPERTY);
        return;
    }
    
    if (t_propid <= kOXTUnicodePropertyLastBinary)
    {
        if (OXTUnicodeGetBinaryProperty(t_codepoint, t_propid))
            r_value = OXTValueRetain(kOXTTrue);
        else
            r_value = OXTValueRetain(kOXTFalse);
    }
    else if (t_propid <= kOXTUnicodePropertyLastBitmask) // Includes integers
    {
        int32_t t_value;
        t_value = OXTUnicodeGetIntegerProperty(t_codepoint, t_propid);
        
        // Attempt to map the property value to a string. If it isn't possible,
        // return the property's integer value instead.
        const char *t_prop_string;
        t_prop_string = OXTUnicodeGetPropertyValueName(t_propid, t_value);
        if (!(t_prop_string != nil ?
              OXTStringCreateWithCString(t_prop_string, (OXTStringRef&)r_value) :
              OXTNumberCreateWithInteger(t_value, (OXTNumberRef&)r_value)))
        {
            ctxt . Throw();
            return;
        }
    }
    else if (t_propid <= kOXTUnicodePropertyLastFloatingPoint)
    {
        double t_value;
        t_value = OXTUnicodeGetFloatProperty(t_codepoint, t_propid);
        if (!OXTNumberCreateWithReal(t_value, (OXTNumberRef&)r_value))
        {
            ctxt . Throw();
            return;
        }
    }
    else if (t_propid <= kOXTUnicodePropertyLastCharacter)
    {
        codepoint_t t_value;
        t_value = OXTUnicodeGetCharacterProperty(t_codepoint, t_propid);
        if (!OXTStringCreateWithBytes((const byte_t*)&t_value, 4, kOXTStringEncodingUTF32, false, (OXTStringRef&)r_value))
        {
            ctxt . Throw();
            return;
        }
    }
    else if (t_propid <= kOXTUnicodePropertyLastString)
    {
        const unichar_t *t_value;
        t_value = OXTUnicodeGetStringProperty(t_codepoint, t_propid);
        uindex_t t_length = 0;
        while (t_value && t_value[t_length] != 0)
            t_length++;
        if (!OXTStringCreateWithChars(t_value, t_length, (OXTStringRef&)r_value))
        {
            ctxt . Throw();
            return;
        }
    }
    else
    {
        // Shouldn't get here
        OXTAssert(false);
        ctxt.LegacyThrow(EE_CODEPOINTPROPERTY_BADPROPERTY);
        return;
    }
}

////////////////////////////////////////////////////////////////////////////////

void OXTStringsEvalLength(OXTExecContext& ctxt, OXTStringRef p_string, integer_t& r_length)
{
	// Ensure that the returned length is in chars
    OXTRange t_cp_range, t_cu_range;
    t_cu_range = OXTRangeMake(0, OXTStringGetLength(p_string));
    if (!OXTStringUnmapIndices(p_string, kOXTCharChunkTypeGrapheme, t_cu_range, t_cp_range))
    {
        ctxt . Throw();
        return;
    }
    
    r_length = t_cp_range . length;
}

////////////////////////////////////////////////////////////////////////////////

#include "regex.h"

index_t OXTregexfrontier = 0;

bool OXTStringsCompilePattern(OXTStringRef p_pattern, regexp*& r_compiled, bool casesensitive)
{
    r_compiled = OXTR_compile(p_pattern, casesensitive);
    return r_compiled != nil;    
}

//////////

void OXTStringsEvalMatchText(OXTExecContext& ctxt, OXTStringRef p_string, OXTStringRef p_pattern, OXTStringRef* r_results, uindex_t p_result_count, bool& r_match)
{
    regexp* t_compiled = nil;

    // The pattern always matches case, whatever the caseSensitive, as in
    // LiveCode and as the dictionary says: "(?i)" makes it ignore case.
    if (!OXTStringsCompilePattern(p_pattern, t_compiled, true /* casesensitive */))
    {
        ctxt.LegacyThrow(EE_MATCH_BADPATTERN);
        return;
    }
    
    bool t_success = true;
    r_match = 0 != OXTR_exec(t_compiled, p_string, OXTRangeMake(0, OXTStringGetLength(p_string)));
    uindex_t t_match_index = 1;
    
    for (uindex_t i = 0; t_success && i < p_result_count; i++)
    {
        if (r_match && t_compiled->matchinfo[t_match_index].rm_so != -1)
        {
            uindex_t t_start, t_length;
            t_start = t_compiled->matchinfo[t_match_index].rm_so;
            t_length = t_compiled->matchinfo[t_match_index].rm_eo - t_start;
            t_success = OXTStringCopySubstring(p_string, OXTRangeMake(t_start, t_length), r_results[i]);
        }
        else
            r_results[i] = OXTValueRetain(kOXTEmptyString);
        
        // SN-02-06-2014 [[ Bug 12574 ]] REGEX : matchText result not as expected
        // Once a pattern didn't match, the index was stuck on this non-matching index
        if (++t_match_index >= NSUBEXP)
            t_match_index = 0;
    }
    
	delete t_compiled;
	
    // (What is in r_results is the caller's, also when this fails)
    if (!t_success)
        ctxt.Throw();
}

void OXTStringsEvalMatchChunk(OXTExecContext& ctxt, OXTStringRef p_string, OXTStringRef p_pattern, OXTStringRef* r_results, uindex_t p_result_count, bool& r_match)
{
    regexp* t_compiled = nil;
    
    // The pattern always matches case, whatever the caseSensitive, as in
    // LiveCode and as the dictionary says: "(?i)" makes it ignore case.
    if (!OXTStringsCompilePattern(p_pattern, t_compiled, true /* casesensitive */))
    {
        ctxt.LegacyThrow(EE_MATCH_BADPATTERN);
        return;
    }

    bool t_success = true;
    r_match = 0 != OXTR_exec(t_compiled, p_string, OXTRangeMake(0, OXTStringGetLength(p_string)));
    uindex_t t_match_index = 1;
    
    for (uindex_t i = 0; t_success && i + 1 < p_result_count; i += 2)
    {
        if (r_match && t_compiled->matchinfo[t_match_index].rm_so != -1)
        {
			OXTRange t_cu_range, t_char_range;
			t_cu_range.offset = t_compiled->matchinfo[t_match_index].rm_so;
			t_cu_range.length = t_compiled->matchinfo[t_match_index].rm_eo - t_compiled->matchinfo[t_match_index].rm_so;
			t_success = OXTStringUnmapIndices(p_string,
											 kOXTCharChunkTypeGrapheme,
											 t_cu_range,
											 t_char_range);
            if (t_success)
                t_success = OXTStringFormat(r_results[i], "%d", t_char_range.offset + 1);
            if (t_success)
                t_success = OXTStringFormat(r_results[i + 1], "%d", t_char_range.offset + t_char_range.length);
        }
        else
        {
            r_results[i] = OXTValueRetain(kOXTEmptyString);
            r_results[i + 1] = OXTValueRetain(kOXTEmptyString);
        }
        // matchChunk did set empty values of positionVarsList with regex "(a)?(B)" applied on "B"
        // if an optional capture group didn't match (which is valid), index wasn't updated.
        if (++t_match_index >= NSUBEXP)
            t_match_index = 0;
    }
    
	delete t_compiled;
	
    if (t_success)
    {
        if ((p_result_count & 1) == 1)
            r_results[p_result_count - 1] = OXTValueRetain(kOXTEmptyString);
        return;
    }
    
    ctxt.Throw();
}

//////////

void OXTStringsEvalReplaceText(OXTExecContext& ctxt, OXTStringRef p_string, OXTStringRef p_pattern, OXTStringRef p_replacement, OXTStringRef& r_result)
{
    regexp* t_compiled = nil;

    // The pattern always matches case, whatever the caseSensitive, as in
    // LiveCode and as the dictionary says: "(?i)" makes it ignore case.
    if (!OXTStringsCompilePattern(p_pattern, t_compiled, true /* casesensitive */))
    {
        ctxt.LegacyThrow(EE_REPLACETEXT_BADPATTERN);
        return;
    }
    
    /* OXTR_exec needs to use a unicode string as we use PCRE compiled with 16-bit
     * unit support. We copy the string here so that we aren't re-copying each
     * call to OXTR_exec. */
    OXTAutoStringRef t_unicode_string;
    if (!OXTStringUnicodeCopy(p_string, &t_unicode_string))
    {
		delete t_compiled;
        ctxt.Throw();
        return;
    }

    bool t_success = true;
    
    OXTAutoStringRef t_result;
    t_success = OXTStringCreateMutable(0, &t_result);
    
    uindex_t t_source_length = OXTStringGetLength(p_string);
    uindex_t t_source_offset = 0;
    
    while (t_success && t_source_offset < t_source_length && OXTR_exec(t_compiled, *t_unicode_string, OXTRangeMakeMinMax(t_source_offset, OXTStringGetLength(p_string))))
    {
        uindex_t t_start = t_compiled->matchinfo[0].rm_so;
        uindex_t t_end = t_compiled->matchinfo[0].rm_eo;
        
        if (t_start == t_end)
            break;
        
        // Copy the bit before the found match into the target buffer
        OXTAutoStringRef t_pre_match;
        if (t_success)
            t_success = OXTStringCopySubstring(p_string, OXTRangeMake(t_source_offset, t_start), &t_pre_match) &&
                OXTStringAppend(*t_result, *t_pre_match);
        
        // Copy the replacement string into the target buffer where the found match was
        if (t_success)
            t_success = OXTStringAppend(*t_result, p_replacement);
        
        // Begin searching again after the end of the match
        t_source_offset += t_end;
        
        if (OXTStringGetCharAtIndex(p_pattern, 0) == '^')
            break;
    }
    
	delete t_compiled;
	
    OXTAutoStringRef t_post_match;
    if (t_success)
        t_success = OXTStringCopySubstring(p_string, OXTRangeMakeMinMax(t_source_offset, t_source_length), &t_post_match) &&
            OXTStringAppend(*t_result, *t_post_match);
    
    if (t_success)
        t_success = OXTStringCopy(*t_result, r_result);
    
    if (t_success)
        return;
    
    ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

#define INT_VALUE 0
#define PTR_VALUE 1
#define DOUBLE_VALUE 2

bool PopParam(OXTValueRef*& x_params, uindex_t& x_count, OXTValueRef& r_value)
{
	if (x_count == 0)
		return false;
	r_value = *x_params++;
	x_count--;

	return true;
}

// OXT-Beyond: the value of a hexadecimal digit, -1 for any other character.
//   (isxdigit is not for characters above 255.)
static int OXTStringsFormatHexDigit(unichar_t p_char)
{
	if (p_char >= '0' && p_char <= '9')
		return p_char - '0';
	if (p_char >= 'a' && p_char <= 'f')
		return p_char - 'a' + 10;
	if (p_char >= 'A' && p_char <= 'F')
		return p_char - 'A' + 10;
	return -1;
}

void OXTStringsEvalFormat(OXTExecContext& ctxt, OXTStringRef p_format, OXTValueRef* p_params, uindex_t p_param_count, OXTStringRef& r_result)
{
	OXTAutoStringRef t_result;
	bool t_success = true;

    OXTAutoStringRefAsWString t_wide_string;
    if (!t_wide_string . Lock(p_format))
    {
        ctxt . Throw();
        return;
    }

    const unichar_t *format = *t_wide_string;

	t_success = OXTStringCreateMutable(0, &t_result);

	while (t_success && *format != '\0')
	{
		OXTValueRef t_value = nil;

        // All the unicode chars must be ignored from the format, and just copied
        const unichar_t* t_start;
        t_start = format;
        while (*format && *format >= 256)
            format++;

        // Case in which a copy of unicode characters is needed
        if (format != t_start)
        {
            t_success = OXTStringAppendChars(*t_result, t_start, format - t_start);
            continue;
        }

		if (*format == '\\')
		{
            char_t t_result_char = 0;
			switch (*++format)
			{
			case 'a':
				t_result_char = '\a';
				break;
			case 'b':
				t_result_char = '\b';
				break;
			case 'f':
				t_result_char = '\f';
				break;
			case 'n':
				t_result_char = '\n';
				break;
			case 'r':
				t_result_char = '\r';
				break;
			case 't':
				t_result_char = '\t';
				break;
			case 'v':
				t_result_char = '\v';
				break;
			case '\\':
				t_result_char = '\\';
				break;
			case '?':
				t_result_char = '?';
				break;
			case '\'':
				t_result_char = '\'';
				break;
			case '"':
				t_result_char = '"';
				break;
			case 'x':
				{
					// OXT-Beyond: one hexadecimal digit or two, as in LiveCode
					//   6. There had to be two: with one the engine ended.
					int t_digit;
					t_digit = OXTStringsFormatHexDigit(*++format);
					if (t_digit >= 0)
					{
						t_result_char = t_digit;
						t_digit = OXTStringsFormatHexDigit(format[1]);
						if (t_digit >= 0)
						{
							t_result_char = (t_result_char << 4) + t_digit;
							format++;
						}
					}
				}
				break;
			default:
                if (*format >= '0' && *format <= '9')
				{
                    const unichar_t *sptr = format;
                    while (*format >= '0' && *format <= '9' && format - sptr < 3)
						t_result_char = (t_result_char << 3) + (*format++ - '0');
					format--;
				}
				break;
			}
            t_success = OXTStringAppendNativeChar(*t_result, t_result_char);
			// OXT-Beyond: a format can end in "\" or "\x". It was read on past
			//   its end, into whatever was in memory there.
			if (*format != '\0')
				format++;
			continue;
		}
		else if (*format != '%')
		{
            const unichar_t *startptr = format;
			while (*format && *format != '%' && *format != '\\')
				format++;
            t_success = OXTStringAppendChars(*t_result, startptr, format - startptr);
			continue;
		}
		else if (format[1] == '%')
		{
            t_success = OXTStringAppendChars(*t_result, format, 1);
			format += 2;
			continue;
		}
		else
        {
            // We need to create a substring containing all the following non-unicode chars
            // which much be parsed as a format.
            const unichar_t* t_unicode_start;
            t_unicode_start = format;

            while (*format && *format < 256)
                format++;

            OXTAutoStringRef t_substring;
            OXTAutoStringRefAsNativeChars t_auto_native;
            const char_t* t_native_format;
            uindex_t t_cformat_length;
            const char_t* t_cstart;

            if (!OXTStringCreateWithChars(t_unicode_start, format - t_start, &t_substring) ||
            			!t_auto_native . Lock(*t_substring, t_native_format, t_cformat_length))
						{
							ctxt.LegacyThrow(EE_NO_MEMORY);
							return;
						}
            t_cstart = t_native_format;

            char newFormat[80];
            char *dptr = newFormat;

			integer_t width = 0;
			uinteger_t precision = 0;

			bool useShort = false;
			uinteger_t whichValue = PTR_VALUE;
			const char *end;
            const char_t *prefix_zero;
            prefix_zero = nil;
            
            bool t_zero_pad;
            t_zero_pad = false;
            
            bool t_is_negative = false;
            *dptr++ = *t_native_format++;
            while (*t_native_format == '-' || *t_native_format == '#' || *t_native_format == '0'
                || *t_native_format == ' ' || *t_native_format == '+')
            {
                // AL-2014-11-19: [[ Bug 14059 ]] Record position of last zero.
                if (*t_native_format == '0')
                    prefix_zero = t_native_format;
                
                if (*t_native_format == '-')
                    t_is_negative = true;
                
                // OXT-Beyond: no more flags than there is room for in newFormat
                //   before a width and a precision. There are five, and one that
                //   is given again changes nothing.
                if (dptr - newFormat < 48)
                    *dptr++ = *t_native_format;
                t_native_format++;
            }
            if (isdigit((uint1)*t_native_format))
			{
                width = strtol((const char*)t_native_format, (char **)&end, 10);
                
                // AL-2014-11-19: [[ Bug 14059 ]] If last zero was immediately before the first non-zero digit then pad with zeroes.
                if (prefix_zero == t_native_format - 1)
                    t_zero_pad = true;
                
                t_native_format = (char_t*)end;
			}
            else if (*t_native_format == '*')
			{
				if (!PopParam(p_params, p_param_count, t_value) || !ctxt.ConvertToInteger(t_value, width))
				{
					ctxt.LegacyThrow(EE_FORMAT_BADSOURCE, t_value);
					return;
				}
				t_value = nil;
                t_native_format++;
			}
			if (width != 0)
			{
				snprintf(dptr, newFormat + sizeof(newFormat) - dptr, "%d", width);
				while (*++dptr)
					;
			}
            if (*t_native_format == '.')
                *dptr++ = *t_native_format++;
            if (isdigit((uint1)*t_native_format))
			{
                precision = strtoul((const char*)t_native_format, (char **)&end, 10);
                t_native_format = (char_t*)end;
			}
            else if (*t_native_format == '*')
			{
				if (!PopParam(p_params, p_param_count, t_value) || !ctxt.ConvertToUnsignedInteger(t_value, precision))
				{
					ctxt.LegacyThrow(EE_FORMAT_BADSOURCE, t_value);
					return;
				}
				t_value = nil;
                t_native_format++;
			}
			if (precision != 0)
			{
				snprintf(dptr, newFormat + sizeof(newFormat) - dptr, "%d", precision);
				while (*++dptr)
					;
			}
            if (*t_native_format == 'l')
                t_native_format++;
			else
                if (*t_native_format == 'h')
				{
					useShort = true;
                    *dptr++ = *t_native_format++;
				}
            *dptr++ = *t_native_format;
			*dptr = 0;
            switch (*t_native_format)
			{
			case 'i':
				dptr[-1] = 'd';
				[[fallthrough]];
			case 'd':
			case 'o':
			case 'u':
			case 'x':
			case 'X':
			case 'c':
				whichValue = INT_VALUE;
				break;
			case 's':
                // If there is a zero width, then remove it.
                if (prefix_zero != nil)
                {
                    dptr -= 1;
                    dptr[0] = '\0';
                }
                // AL-2014-10-30: [[ Bug 13876 ]] Use internal OXTStringRef format specifier (%@) when %s is used
                //  to preserve non-native chars in string.
                dptr[-1] = '@';
				break;
			case 'e':
			case 'E':
			case 'f':
			case 'g':
			case 'G':
				whichValue = DOUBLE_VALUE;
				break;
			default:
				ctxt.LegacyThrow(EE_FORMAT_BADSOURCE);
				return;
			}
            t_native_format++;
			switch (whichValue)
			{
			case DOUBLE_VALUE:
				real64_t t_real;
				if (!PopParam(p_params, p_param_count, t_value) || !ctxt.ConvertToReal(t_value, t_real))
				{
					ctxt.LegacyThrow(EE_FORMAT_BADSOURCE, t_value);
					return;
				}
				t_success = OXTStringAppendFormat(*t_result, newFormat, t_real);
				break;
			case INT_VALUE:
				integer_t t_integer;
				if (!PopParam(p_params, p_param_count, t_value) || !ctxt.ConvertToInteger(t_value, t_integer))
				{
					ctxt.LegacyThrow(EE_FORMAT_BADSOURCE, t_value);
					return;
				}
				// OXT-Beyond: a whole number too large for 32 bits came out as
				// whatever the conversion to a 32-bit integer left: -2147483648
				// for format("%d", 3000000000) on x86, 2147483647 on ARM
				// (LiveCode Community 9.6.3 too). Such a number is now formatted
				// at its own value, as far as 64 bits go. Numbers that fit in 32
				// bits, negative ones under %u, %x, %X and %o, %c and %h take
				// the path they always did.
				{
					real64_t t_wide_real;
					char t_conversion = dptr[-1];
					char t_wide_format[sizeof(newFormat) + 4];
					bool t_signed = t_conversion == 'd';
					if (!useShort && t_conversion != 'c' &&
						ctxt.ConvertToReal(t_value, t_wide_real))
					{
						// The same rounding as OXTNumberFetchAsInteger.
						if (t_signed)
							t_wide_real = t_wide_real < 0.0 ? t_wide_real - 0.5 : t_wide_real + 0.5;
						else
							t_wide_real = t_wide_real + 0.5;

						size_t t_format_length = strlen(newFormat);
						memcpy(t_wide_format, newFormat, t_format_length - 1);
						t_wide_format[t_format_length - 1] = 'l';
						t_wide_format[t_format_length] = 'l';
						t_wide_format[t_format_length + 1] = t_conversion;
						t_wide_format[t_format_length + 2] = '\0';

						if (t_signed &&
							(t_wide_real >= 2147483648.0 || t_wide_real <= -2147483649.0) &&
							t_wide_real < 9223372036854775808.0 && t_wide_real > -9223372036854775808.0)
						{
							t_success = OXTStringAppendFormat(*t_result, t_wide_format, (long long)t_wide_real);
							break;
						}
						if (!t_signed && t_wide_real >= 2147483648.0 && t_wide_real < 18446744073709551616.0)
						{
							t_success = OXTStringAppendFormat(*t_result, t_wide_format, (unsigned long long)t_wide_real);
							break;
						}
					}
				}
				if (useShort)
					t_success = OXTStringAppendFormat(*t_result, newFormat, (short)t_integer);
				else
					t_success = OXTStringAppendFormat(*t_result, newFormat, t_integer);
				break;
			default:
				OXTAutoStringRef t_string;
				if (!PopParam(p_params, p_param_count, t_value) || !ctxt.ConvertToString(t_value, &t_string))
				{
					ctxt.LegacyThrow(EE_FORMAT_BADSOURCE, t_value);
					return;
				}
                    
                if (t_success)
                {
                    // AL-2014-10-30: If there is a width parameter, we need to jump through some hoops to make
                    //  sure the correct result is returned for non-native strings - namely pad the string with enough
                    //  spaces so that the result has the specified number of graphemes.
                    if (width != 0)
                    {
                        uindex_t t_length = OXTStringGetLength(*t_string);
                        OXTRange t_range;
                        t_range = OXTRangeMake(0, t_length);
                        // Find the grapheme length of 
                        OXTOrTellIfNoMemory(OXTStringUnmapGraphemeIndices(*t_string, t_range, t_range));
                        
                        // If the width sub-specifier is greater than the grapheme length of the string, then pad appropriately
                        if (width > (integer_t) t_range . length)
                        {
                            // AL-2014-11-19: [[ Bug 14059 ]] Pad with zeroes if the appropriate specifier flag was used
                            if (t_zero_pad)
                            {
                                if (!t_is_negative)
                                    t_success = OXTStringAppendFormat(*t_result, "%0*s%@", width - t_range . length, "", *t_string);
                                else
                                    t_success = OXTStringAppendFormat(*t_result, "%@", *t_string);
                            }
                            else
                            {
                                if (!t_is_negative)
                                    t_success = OXTStringAppendFormat(*t_result, "%*s%@", width - t_range . length, "", *t_string);
                                else
                                    t_success = OXTStringAppendFormat(*t_result, "%@%*s", *t_string, width - t_range . length, "");
                            }
                        }
                        else
                            t_success = OXTStringAppendFormat(*t_result, "%@", *t_string);
                    }
                    else
                        // AL-2014-10-30: [[ Bug 13876 ]] Don't convert to cstring for format
                        t_success = OXTStringAppendFormat(*t_result, newFormat, *t_string);
                }
				break;
			}

            // Update the position in the unicode format depending
            // on what has been parsed
            format = t_unicode_start + (t_native_format - t_cstart);
		}
	}

	if (t_success && OXTStringCopy(*t_result, r_result))
		return;

	ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

bool OXTStringsMerge(OXTExecContext& ctxt, OXTStringRef p_format, OXTStringRef& r_string)
{
	if (OXTStringGetLength(p_format) == 0)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return true;
	}

	OXTAutoStringRef t_merged;
	uindex_t t_start = 0;
	uindex_t t_length;
	t_length = OXTStringGetLength(p_format);

	if (!OXTStringMutableCopy(p_format, &t_merged))
		return false;

	while (t_start + 1 < t_length)
	{
		uindex_t t_expression_end = 0;

		bool t_match = false;
		bool t_is_expression = false;

		switch(OXTStringGetCharAtIndex(*t_merged, t_start))
		{
		case '<':
			if (OXTStringGetCharAtIndex(*t_merged, t_start + 1) == '?')
			{
				t_expression_end = t_start + 2;
				while (t_expression_end + 1 < t_length)
				{
					if (OXTStringGetCharAtIndex(*t_merged, t_expression_end) == '?' &&
						OXTStringGetCharAtIndex(*t_merged, t_expression_end + 1) == '>')
					{
						t_expression_end += 2;
						t_match = true;
						t_is_expression = false;
						break;
					}
					else
						t_expression_end++;
				}
			}
			break;
		case '[':
			if (OXTStringGetCharAtIndex(*t_merged, t_start + 1) == '[')
			{
                // AL-2013-10-15 [[ Bug 11274 ]] Merge function should ignore square bracket if part of inner expression
                uint4 t_skip;
                t_skip = 0;
				t_expression_end = t_start + 2;
				while (t_expression_end + 1 < t_length)
				{
                    if (OXTStringGetCharAtIndex(*t_merged, t_expression_end) == '[')
                        t_skip++;
					else if (OXTStringGetCharAtIndex(*t_merged, t_expression_end) == ']')
                    {
                        if (t_skip > 0)
                            t_skip--;
						else if (OXTStringGetCharAtIndex(*t_merged, t_expression_end + 1) == ']')
                        {
                            t_expression_end += 2;
                            t_match = true;
                            t_is_expression = true;
                            break;
                        }
                    }
                    t_expression_end++;
				}
			}
			break;
		default:
			break;
		}
		if (t_match)
		{
			bool t_valid = true;

			OXTAutoStringRef t_replacement;
			uindex_t t_expression_length = t_expression_end - t_start;
			if (t_expression_length <= 4)
				t_replacement = kOXTEmptyString;
			else
			{
				OXTAutoValueRef t_value;
				OXTAutoStringRef t_expression;
				
				if (!OXTStringCopySubstring(*t_merged, OXTRangeMake(t_start + 2, t_expression_length - 4), &t_expression))
					return false;

				OXTExecContext t_ctxt(ctxt);

				{
					OXTErrorsLocked t_locked;
					if (t_is_expression)
					{
                        // SN-2015-06-03: [[ Bug 11277 ]] OXTHandler::eval refactored
                        // OXT-Beyond: as text, with no literal arrays, so that
                        //   one that did not compile before is left as it was
                        ctxt.eval(t_ctxt, *t_expression, &t_value, true);
					}
					else
                    {
                        // SN-2015-06-03: [[ Bug 11277 ]] OXTHandler::doscript refactored
                        // OXT-Beyond: as text, with no literal arrays (above)
                        ctxt.doscript(t_ctxt, *t_expression, 0, 0, true);

						t_value = OXTScriptResultGet();
                        // SN-2014-08-11: [[ Bug 13139 ]] The result must be emptied after a doscript()
                        ctxt . SetTheResultToEmpty();
					}
					t_valid = !t_ctxt.HasError();
				}

				if (t_valid && !ctxt.ForceToString(*t_value, &t_replacement))
					return false;
			}

			if (t_valid)
			{
				if (!OXTStringReplace(*t_merged, OXTRangeMake(t_start, t_expression_length), *t_replacement))
					return false;

				uindex_t t_replacement_length = OXTStringGetLength(*t_replacement);
				t_length = t_length + t_replacement_length - t_expression_length;
				t_start += t_replacement_length;
			}
			else
				t_start += t_expression_length;

		}
		else
			t_start++;
	}

	return OXTStringCopy(*t_merged, r_string);
}

void OXTStringsEvalMerge(OXTExecContext& ctxt, OXTStringRef p_format, OXTStringRef& r_string)
{
	if (OXTStringsMerge(ctxt, p_format, r_string))
		return;

	ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

bool OXTStringsConcatenate(OXTStringRef p_left, OXTStringRef p_right, OXTStringRef& r_result)
{
    return OXTStringCreateWithStrings(r_result, p_left, p_right);
}

bool OXTStringsConcatenateWithChar(OXTStringRef p_left, OXTStringRef p_right, unichar_t p_char, OXTStringRef& r_result)
{
    return OXTStringCreateWithStringsAndSeparator(r_result, p_char, p_left, p_right);
}

void OXTStringsEvalConcatenate(OXTExecContext& ctxt, OXTStringRef p_left, OXTStringRef p_right, OXTStringRef& r_result)
{
	if (OXTStringsConcatenate(p_left, p_right, r_result))
		return;

    ctxt . LegacyThrow(EE_NO_MEMORY);
}

bool OXTDataConcatenate(OXTDataRef p_left, OXTDataRef p_right, OXTDataRef& r_result)
{
    return OXTDataCreateWithData(r_result, p_left, p_right);
}

void OXTStringsEvalConcatenate(OXTExecContext& ctxt, OXTDataRef p_left, OXTDataRef p_right, OXTDataRef& r_result)
{
	if (OXTDataConcatenate(p_left, p_right, r_result))
		return;

    ctxt . LegacyThrow(EE_NO_MEMORY);
}

void OXTStringsEvalConcatenateWithSpace(OXTExecContext& ctxt, OXTStringRef p_left, OXTStringRef p_right, OXTStringRef& r_result)
{
	if (OXTStringsConcatenateWithChar(p_left, p_right, ' ', r_result))
		return;

    ctxt . LegacyThrow(EE_NO_MEMORY);
}

void OXTStringsEvalConcatenateWithComma(OXTExecContext& ctxt, OXTStringRef p_left, OXTStringRef p_right, OXTStringRef& r_result)
{
	if (OXTStringsConcatenateWithChar(p_left, p_right, ',', r_result))
        return;

    ctxt . LegacyThrow(EE_NO_MEMORY);
}

////////////////////////////////////////////////////////////////////////////////

static bool OXTStringsCheckGraphemeBoundaries(OXTStringRef p_string, OXTRange p_range)
{
    return OXTStringIsGraphemeClusterBoundary(p_string, p_range . offset)
        && OXTStringIsGraphemeClusterBoundary(p_string, p_range . offset + p_range . length);
}

void OXTStringsEvalContains(OXTExecContext& ctxt, OXTStringRef p_whole, OXTStringRef p_part, bool& r_result)
{
    // AL-2014-10-23: [[ Bug 13770 ]] Strings don't contain the empty string
    if (OXTStringIsEmpty(p_part))
    {
        r_result = false;
        return;
    }
    
	OXTStringOptions t_compare_option = ctxt.GetStringComparisonType();
    
    // OXT-Beyond: what is found can be a part of a character, such as the first
    //   person of an emoji of two. Only the first place was looked at, so a text
    //   with that emoji did not contain a person who comes on their own behind it.
    uindex_t t_from = 0;
    OXTRange t_range;
    while (OXTStringFind(p_whole, OXTRangeMake(t_from, UINDEX_MAX), p_part, t_compare_option, &t_range))
    {
        if (OXTStringsCheckGraphemeBoundaries(p_whole, t_range))
        {
            r_result = true;
            return;
        }
        
        t_from = t_range . offset + 1;
    }
    
    r_result = false;
}

void OXTStringsEvalDoesNotContain(OXTExecContext& ctxt, OXTStringRef p_whole, OXTStringRef p_part, bool& r_result)
{
    bool t_result;
    OXTStringsEvalContains(ctxt, p_whole, p_part, t_result);
    r_result = !t_result;
}

void OXTStringsEvalBeginsWith(OXTExecContext& ctxt, OXTStringRef p_whole, OXTStringRef p_part, bool& r_result)
{
	OXTStringOptions t_compare_option = ctxt.GetStringComparisonType();
    
    bool t_found;
    uindex_t t_self_length;
    t_found = OXTStringBeginsWith(p_whole, p_part, t_compare_option, &t_self_length);
    if (!t_found)
    {
        r_result = false;
        return;
    }
    
    OXTRange t_range;
    t_range = OXTRangeMake(0, t_self_length);
    
    r_result = OXTStringsCheckGraphemeBoundaries(p_whole, t_range);
}

void OXTStringsEvalEndsWith(OXTExecContext& ctxt, OXTStringRef p_whole, OXTStringRef p_part, bool& r_result)
{
	OXTStringOptions t_compare_option = ctxt.GetStringComparisonType();
    
    bool t_found;
    uindex_t t_self_length;
    t_found = OXTStringEndsWith(p_whole, p_part, t_compare_option, &t_self_length);
    if (!t_found)
    {
        r_result = false;
        return;
    }
    
    // MW-2014-10-24: [[ Bug 13787 ]] Make sure we calculate the correct range.
    OXTRange t_range;
    t_range = OXTRangeMake(OXTStringGetLength(p_whole) - t_self_length, t_self_length);
    
    r_result = OXTStringsCheckGraphemeBoundaries(p_whole, t_range);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTStringsEvalIsAmongTheChunksOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_text, Chunk_term p_chunk_type)
{
    
    OXTAutoPointer<OXTTextChunkIterator> tci = 
            OXTStringsTextChunkIteratorCreate(ctxt, p_text, p_chunk_type);
    if (!tci)
        return false;

    bool t_result;
    t_result = tci -> IsAmong(p_chunk);
    
    return t_result;

}

void OXTStringsEvalIsAmongTheLinesOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result)
{
    r_result = OXTStringsEvalIsAmongTheChunksOf(ctxt, p_chunk, p_string, CT_LINE);
}

void OXTStringsEvalIsNotAmongTheLinesOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result)
{
    OXTStringsEvalIsAmongTheLinesOf(ctxt, p_chunk, p_string, r_result);
	r_result = !r_result;
}

void OXTStringsEvalIsAmongTheParagraphsOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result)
{
    r_result = OXTStringsEvalIsAmongTheChunksOf(ctxt, p_chunk, p_string, CT_PARAGRAPH);
}

void OXTStringsEvalIsNotAmongTheParagraphsOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result)
{
    OXTStringsEvalIsAmongTheParagraphsOf(ctxt, p_chunk, p_string, r_result);
	r_result = !r_result;
}

void OXTStringsEvalIsAmongTheSentencesOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result)
{
    r_result = OXTStringsEvalIsAmongTheChunksOf(ctxt, p_chunk, p_string, CT_SENTENCE);
}

void OXTStringsEvalIsNotAmongTheSentencesOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result)
{
    OXTStringsEvalIsAmongTheSentencesOf(ctxt, p_chunk, p_string, r_result);
	r_result = !r_result;
}

void OXTStringsEvalIsAmongTheItemsOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result)
{
    r_result = OXTStringsEvalIsAmongTheChunksOf(ctxt, p_chunk, p_string, CT_ITEM);
}

void OXTStringsEvalIsNotAmongTheItemsOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result)
{
    OXTStringsEvalIsAmongTheItemsOf(ctxt, p_chunk, p_string, r_result);
	r_result = !r_result;
}

void OXTStringsEvalIsAmongTheWordsOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result)
{
    r_result = OXTStringsEvalIsAmongTheChunksOf(ctxt, p_chunk, p_string, CT_WORD);
}

void OXTStringsEvalIsNotAmongTheWordsOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result)
{
    OXTStringsEvalIsAmongTheWordsOf(ctxt, p_chunk, p_string, r_result);
	r_result = !r_result;
}

void OXTStringsEvalIsAmongTheTrueWordsOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result)
{
    r_result = OXTStringsEvalIsAmongTheChunksOf(ctxt, p_chunk, p_string, CT_TRUEWORD);
}

void OXTStringsEvalIsNotAmongTheTrueWordsOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result)
{
    OXTStringsEvalIsAmongTheTrueWordsOf(ctxt, p_chunk, p_string, r_result);
	r_result = !r_result;
}

void OXTStringsEvalIsAmongTheTokensOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result)
{
    r_result = OXTStringsEvalIsAmongTheChunksOf(ctxt, p_chunk, p_string, CT_TOKEN);
}

void OXTStringsEvalIsNotAmongTheTokensOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result)
{
    OXTStringsEvalIsAmongTheTokensOf(ctxt, p_chunk, p_string, r_result);
	r_result = !r_result;
}

void OXTStringsEvalIsAmongTheCodepointsOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result)
{
    r_result = OXTStringsEvalIsAmongTheChunksOf(ctxt, p_chunk, p_string, CT_CODEPOINT);
}

void OXTStringsEvalIsNotAmongTheCodepointsOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result)
{
    OXTStringsEvalIsAmongTheCodepointsOf(ctxt, p_chunk, p_string, r_result);
	r_result = !r_result;
}

void OXTStringsEvalIsAmongTheCodeunitsOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result)
{
    r_result = OXTStringsEvalIsAmongTheChunksOf(ctxt, p_chunk, p_string, CT_CODEUNIT);
}

void OXTStringsEvalIsNotAmongTheCodeunitsOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result)
{
    OXTStringsEvalIsAmongTheCodeunitsOf(ctxt, p_chunk, p_string, r_result);
	r_result = !r_result;
}

void OXTStringsEvalIsAmongTheBytesOf(OXTExecContext& ctxt, OXTDataRef p_chunk, OXTDataRef p_string, bool& r_result)
{
    if (OXTDataIsEmpty(p_chunk))
    {
        r_result = false;
        return;
    }
    r_result = OXTDataContains(p_string, p_chunk);
}

void OXTStringsEvalIsNotAmongTheBytesOf(OXTExecContext& ctxt, OXTDataRef p_chunk, OXTDataRef p_string, bool& r_result)
{
    OXTStringsEvalIsAmongTheBytesOf(ctxt, p_chunk, p_string, r_result);
	r_result = !r_result;
}

////////////////////////////////////////////////////////////////////////////////

static uindex_t
__OXTStringsEvalChunkOffset(OXTExecContext& ctxt,
                           OXTStringRef p_chunk,
                           OXTStringRef p_string,
                           uindex_t p_start_offset,
                           Chunk_term p_chunk_type)
{
    
    OXTAutoPointer<OXTTextChunkIterator> tci =
            OXTStringsTextChunkIteratorCreate(ctxt, p_string, p_chunk_type);
    if (!tci)
        return 0;
    
    uindex_t t_offset = tci -> ChunkOffset(p_chunk, p_start_offset, nil, ctxt . GetWholeMatches());
    
    return t_offset;
}

// This function implements the semantics of the (line|item)Offset functions.
//
// If needle is empty, then the result is 0.
//
// First, <start_offset> delimiters are skipped - resulting in the result of the
// operation occuring on haystack starting at the first character after the last
// skipped delimiter.
//
// If needle is not in the revised haystack, then the result is 0.
//
// If wholeMatches is false, then the result is the number of delimiters between
// the start of the revised haystack and the first occurrence of needle.
//
// If wholeMatches is true, then if either side of the found needle is bos, eos
// or delimiter, the result is the same as for wholeMatches false; otherwise, the
// result is 0.
//
static void
__OXTStringEvalDelimitedChunkOffset(OXTExecContext& ctxt,
                                   OXTStringRef p_needle,
                                   OXTStringRef p_haystack,
                                   OXTStringRef p_delimiter,
                                   uindex_t p_start_offset,
                                   uindex_t& r_result)
{
    uindex_t t_index;
    bool t_present;
    if (!ctxt . GetWholeMatches())
    {
        // If we aren't interested in whole matches, then we just search once.
        t_present = OXTStringDelimitedOffset(p_haystack,
                                            OXTRangeMake(0, OXTStringGetLength(p_haystack)),
                                            p_needle,
                                            p_delimiter,
                                            p_start_offset,
                                            ctxt . GetStringComparisonType(),
                                            t_index,
                                            nil,
                                            nil,
                                            nil);
    }
    else
    {
        // If we do want whole matches, we need to make sure that we search until
        // we exhaust the haystack of occurrances of needle, or a needle is found
        // with a delimiter either side.
        
        // Initialize to search the whole of the haystack.
        OXTRange t_range;
        t_range = OXTRangeMake(0, OXTStringGetLength(p_haystack));
        
        // As we iterate by searching through a decreasing suffix of the haystack
        // we must keep a running count of the index.
        t_index = 0;
        
        // The first time through we need to use the start offset.
        uindex_t t_start_offset;
        t_start_offset = p_start_offset;
        
        for(;;)
        {
            OXTRange t_found, t_before, t_after;
            uindex_t t_relative_index;
            t_present = OXTStringDelimitedOffset(p_haystack,
                                                t_range,
                                                p_needle,
                                                p_delimiter,
                                                t_start_offset,
                                                ctxt . GetStringComparisonType(),
                                                t_relative_index,
                                                &t_found,
                                                &t_before,
                                                &t_after);
        
            // If there are no more occurrances of needle, then we are done.
            if (!t_present)
                break;
            
            // Update the running index.
            t_index += t_relative_index;
            
            // If the found string has a delimiter either side, then we are
            // done.
            if (t_found . offset == t_before . offset + t_before . length &&
                t_found . offset + t_found . length == t_after . offset)
                break;
            
            // We must now update the search range to start after the after
            // delimiter.
            t_range = OXTRangeMakeMinMax(t_after . offset + t_after . length,
                                        OXTStringGetLength(p_haystack));
            
            // We have just skipped a delimiter (the 'after' one) so increment
            // the index.
            t_index += 1;
            
            // We don't want to skip any delimiters next time through.
            t_start_offset = 0;
        }
    }
    
    if (!t_present)
    {
        r_result = 0;
        return;
    }
    
    r_result = t_index - p_start_offset + 1;
}

void OXTStringsEvalLineOffset(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, uindex_t p_start_offset, uindex_t& r_result)
{
    __OXTStringEvalDelimitedChunkOffset(ctxt,
                                       p_chunk,
                                       p_string,
                                       ctxt . GetLineDelimiter(),
                                       p_start_offset,
                                       r_result);
}

void OXTStringsEvalParagraphOffset(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, uindex_t p_start_offset, uindex_t& r_result)
{
    r_result = __OXTStringsEvalChunkOffset(ctxt, p_chunk, p_string, p_start_offset, CT_PARAGRAPH);
}

void OXTStringsEvalSentenceOffset(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, uindex_t p_start_offset, uindex_t& r_result)
{
    r_result = __OXTStringsEvalChunkOffset(ctxt, p_chunk, p_string, p_start_offset, CT_SENTENCE);
}

void OXTStringsEvalItemOffset(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, uindex_t p_start_offset, uindex_t& r_result)
{
    __OXTStringEvalDelimitedChunkOffset(ctxt,
                                       p_chunk,
                                       p_string,
                                       ctxt . GetItemDelimiter(),
                                       p_start_offset,
                                       r_result);
}

void OXTStringsEvalWordOffset(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, uindex_t p_start_offset, uindex_t& r_result)
{
    r_result = __OXTStringsEvalChunkOffset(ctxt, p_chunk, p_string, p_start_offset, CT_WORD);
}

void OXTStringsEvalTrueWordOffset(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, uindex_t p_start_offset, uindex_t& r_result)
{
    r_result = __OXTStringsEvalChunkOffset(ctxt, p_chunk, p_string, p_start_offset, CT_TRUEWORD);
}

void OXTStringsEvalTokenOffset(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, uindex_t p_start_offset, uindex_t& r_result)
{
    r_result = __OXTStringsEvalChunkOffset(ctxt, p_chunk, p_string, p_start_offset, CT_TOKEN);
}

void OXTStringsEvalCodepointOffset(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, uindex_t p_start_offset, uindex_t& r_result)
{
    r_result = __OXTStringsEvalChunkOffset(ctxt, p_chunk, p_string, p_start_offset, CT_CODEPOINT);
}

void OXTStringsEvalCodeunitOffset(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, uindex_t p_start_offset, uindex_t& r_result)
{
    r_result = __OXTStringsEvalChunkOffset(ctxt, p_chunk, p_string, p_start_offset, CT_CODEUNIT);
}

void OXTStringsEvalByteOffset(OXTExecContext& ctxt, OXTDataRef p_chunk, OXTDataRef p_string, uindex_t p_start_offset, uindex_t& r_result)
{
    uindex_t t_result;
    t_result = 0;
    // SN-2014-09-05: [[ Bug 13346 ]] byteOffset is 0 if the byte is not found, and 'empty'
    // is by definition not found; getting in the loop ensures at least 1 is returned.
    
    if (OXTDataFirstIndexOf(p_string, p_chunk, OXTRangeMake(p_start_offset, UINDEX_MAX), t_result))
        t_result++;
    
    r_result = t_result;
}

void OXTStringsEvalOffset(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, uindex_t p_start_offset, uindex_t& r_result)
{
	OXTStringOptions t_options = ctxt.GetStringComparisonType();
    uindex_t t_offset;
    OXTRange t_char_range, t_cu_range;
    // AL-2015-05-07: [[ Bug 15327 ]] Start offset is grapheme offset not codeunit, so map to grapheme offset first.
    if (!OXTStringMapIndices(p_string, kOXTCharChunkTypeGrapheme, OXTRangeMake(0, p_start_offset), t_cu_range))
    {
        ctxt . Throw();
        return;
    }
	// AL-2014-05-27: [[ Bug 12517 ]] Offset should be 0 for an empty input string
	if (OXTStringIsEmpty(p_chunk) || !OXTStringFirstIndexOf(p_string, p_chunk, t_cu_range.length, t_options, t_offset))
		r_result = 0;
	else
    {
        // We want to get the grapheme length, not the codeunit one
        t_cu_range . offset = 0;
        t_cu_range . length = t_offset;
        if (!OXTStringUnmapIndices(p_string, kOXTCharChunkTypeGrapheme, t_cu_range, t_char_range))
        {
            ctxt . Throw();
            return;
        }
        
		r_result = t_char_range . length - p_start_offset + 1;
    }
}

////////////////////////////////////////////////////////////////////////////////

void OXTStringsExecReplace(OXTExecContext& ctxt, OXTStringRef p_pattern, OXTStringRef p_replacement, OXTStringRef p_target)
{
	OXTStringOptions t_options = ctxt.GetStringComparisonType();
	if (OXTStringFindAndReplace(p_target, p_pattern, p_replacement, t_options))
		return;
	
	ctxt . Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTStringsExecFilterDelimited(OXTExecContext& ctxt, OXTStringRef p_source, bool p_without, OXTStringRef p_delimiter, OXTPatternMatcher *p_matcher, OXTStringRef &r_result)
{
	uint32_t t_length = OXTStringGetLength(p_source);

	OXTAutoListRef t_output;
    OXTMust(OXTListCreateMutable(p_delimiter, &t_output));

	// OK-2010-01-11: Bug 7649 - Filter command was incorrectly removing empty lines.
	// Now ignores delimiter for matching but includes it in the append.

    uindex_t t_last_offset = 0;
	bool t_found = true;
    bool t_success = true;
    
    OXTRange t_chunk_range, t_found_range;
    OXTStringOptions t_options = ctxt . GetStringComparisonType();
	while (t_found && t_success)
	{
        t_found = OXTStringFind(p_source, OXTRangeMake(t_last_offset, UINDEX_MAX), p_delimiter, t_options, &t_found_range);
		if (!t_found) //last line or item
        {
            t_chunk_range . offset = t_last_offset;
            t_chunk_range . length = t_length - t_last_offset;
        }
		else
        {
            t_chunk_range . offset = t_last_offset;
            t_chunk_range . length = t_found_range . offset - t_last_offset;
        }
        
        if (t_success && (p_matcher -> match(ctxt, t_chunk_range) != p_without))
        {
            OXTAutoStringRef t_line;
            t_success = OXTStringCopySubstring(p_source, t_chunk_range, &t_line) && OXTListAppend(*t_output, *t_line);
        }

		t_last_offset = t_found_range . offset + t_found_range . length;
	}
	
    if (!t_success)
    {
        // IM-2013-07-26: [[ Bug 10774 ]] if filterlines fails throw a "no memory" error
        ctxt . LegacyThrow(EE_NO_MEMORY);
        r_result = OXTValueRetain(kOXTEmptyString);
    }
    else if (OXTListIsEmpty(*t_output))
        r_result = OXTValueRetain(kOXTEmptyString);
    else if (!OXTListCopyAsString(*t_output, r_result))
        ctxt . Throw();
}

void OXTStringsExecFilterWildcard(OXTExecContext& ctxt, OXTStringRef p_source, OXTStringRef p_pattern, bool p_without, bool p_lines, OXTStringRef &r_result)
{
    // Create the pattern matcher
	OXTWildcardMatcher t_matcher(p_pattern, p_source, ctxt . GetStringComparisonType());
    
    OXTStringsExecFilterDelimited(ctxt, p_source, p_without, p_lines ? ctxt . GetLineDelimiter() : ctxt . GetItemDelimiter(), &t_matcher, r_result);
}

void OXTStringsExecFilterRegex(OXTExecContext& ctxt, OXTStringRef p_source, OXTStringRef p_pattern, bool p_without, bool p_lines, OXTStringRef &r_result)
{
	// Create the pattern matcher
	OXTRegexMatcher t_matcher(p_pattern, p_source, ctxt . GetStringComparisonType());
    
    OXTAutoStringRef t_regex_error;
    if (!t_matcher.compile(&t_regex_error))
    {
        ctxt . LegacyThrow(EE_MATCH_BADPATTERN);
        return;
    }
    
    OXTStringsExecFilterDelimited(ctxt, p_source, p_without, p_lines ? ctxt . GetLineDelimiter() : ctxt . GetItemDelimiter(), &t_matcher, r_result);
}

void OXTStringsExecFilterExpression(OXTExecContext& ctxt, OXTStringRef p_source, OXTExpression* p_expression, bool p_without, bool p_lines, OXTStringRef &r_result)
{
    // Create the pattern matcher
    OXTExpressionMatcher t_matcher(p_expression, p_source, ctxt . GetStringComparisonType());
    
    OXTStringsExecFilterDelimited(ctxt, p_source, p_without, p_lines ? ctxt . GetLineDelimiter() : ctxt . GetItemDelimiter(), &t_matcher, r_result);
}

////////////////////////////////////////////////////////////////////////////////

void OXTStringsEvalIsAscii(OXTExecContext& ctxt, OXTValueRef p_value, bool& r_result)
{
    // SN-2015-11-26: [[ Bug 16500 ]] Arrays will successfully convert to an
    // empty string, which is a valid ASCII string. Cut short in this case
    if (OXTValueIsArray(p_value))
    {
        r_result = false;
        return;
    }

    OXTAutoStringRef t_string;
	if (!ctxt . ConvertToString(p_value, &t_string))
    {
        r_result = false;
        return;
    }

    // SN-2015-11-27: [[ Bug 16504 ]] Empty strings are not a valid ascii string
    if (OXTStringIsEmpty(*t_string))
    {
        r_result = false;
        return;
    }

    OXTAutoMallocPointer<char> temp;
    if (!OXTStringConvertToCString(*t_string, &temp))
    {
        ctxt . Throw();
        return;
    }
    const char *t_cstring;
    t_cstring = *temp;
    
    if (!OXTStringIsEqualToCString(*t_string, t_cstring, kOXTCompareExact))
    {
        r_result = false;
        return;
    }
    
    bool t_is_ascii;
    t_is_ascii = true;
    
    const uint1* t_chars = (const uint1 *) *temp;
    int t_length = OXTStringGetLength(*t_string);
    for (int i=0; i < t_length ;i++)
        if (t_chars[i] > 127)
        {
            t_is_ascii = false;
            break;
        }
    
    r_result = t_is_ascii;
}

void OXTStringsEvalIsNotAscii(OXTExecContext& ctxt, OXTValueRef p_value, bool& r_result)
{
    bool t_result = false;
    OXTStringsEvalIsAscii(ctxt, p_value, t_result);
    r_result = !t_result;
}

////////////////////////////////////////////////////////////////////////////////

void OXTStringsDoSort(OXTSortnode *b, uint4 n, OXTSortnode *t, Sort_type form, bool reverse, OXTStringOptions p_options)
{
    if (n <= 1)
		return;
    
	uint4 n1 = n / 2;
	uint4 n2 = n - n1;
	OXTSortnode *b1 = b;
	OXTSortnode *b2 = b + n1;
    
	OXTStringsDoSort(b1, n1, t, form, reverse, p_options);
	OXTStringsDoSort(b2, n2, t, form, reverse, p_options);
    
	OXTSortnode *tmp = t;
	while (n1 > 0 && n2 > 0)
	{
		// NOTE:
		//
		// This code assumes the types in the OXTSortnodes are correct for the
		// requested sort type. Bad things will happen if this isn't true...
		bool first;
		switch (form)
		{
            case ST_INTERNATIONAL:
			{
                const unichar_t *t1, *t2;
                t1 = OXTStringGetCharPtr(b1->svalue);
                t2 = OXTStringGetCharPtr(b2->svalue);
                
                compare_t result = OXTUnicodeCollate(s_locale, OXTUnicodeCollateOptionFromCompareOption((OXTUnicodeCompareOption)p_options), t1, OXTStringGetLength(b1->svalue), t2, OXTStringGetLength(b2->svalue));
				first = reverse ? result >= 0 : result <= 0;
				break;
			}
                
            case ST_TEXT:
			{
				// This mode performs the comparison in a locale-independent,
                // case-sensitive manner. The strings are sorted by order of
                // codepoint values rather than any lexical sorting order.
                compare_t result = OXTStringCompareTo(b1->svalue, b2->svalue, kOXTStringOptionCompareExact);
                
				first = reverse ? result >= 0 : result <= 0;
				break;
			}
            case ST_BINARY:
            {
                compare_t result = OXTDataCompareTo(b1->dvalue, b2->dvalue);
                
				first = reverse ? result >= 0 : result <= 0;
				break;
            }
            default:
			{
				first = reverse
                ? OXTNumberFetchAsReal(b1->nvalue) >= OXTNumberFetchAsReal(b2->nvalue)
                : OXTNumberFetchAsReal(b1->nvalue) <= OXTNumberFetchAsReal(b2->nvalue);
				break;
			}
        }
		if (first)
		{
			*tmp++ = *b1++;
			n1--;
		}
		else
		{
			*tmp++ = *b2++;
			n2--;
		}
	}
    
	for (uindex_t i = 0; i < n1; i++)
		tmp[i] = b1[i];
	for (uindex_t i = 0; i < (n - n2); i++)
		b[i] = t[i];
}

void OXTStringsSort(OXTSortnode *p_items, uint4 nitems, Sort_type p_dir, Sort_type p_form, OXTStringOptions p_options)
{
    if (nitems > 1)
    {
        // (Without memory for this, or for a key, they stay in the order that they have)
        bool t_has_keys = true;
        for (uint4 i = 0; t_has_keys && i < nitems; i++)
            t_has_keys = p_items[i].svalue != nil;
        OXTSortnode *tmp = t_has_keys ? new (nothrow) OXTSortnode[nitems] : nullptr;
        if (tmp == nullptr)
        {
            OXTNoMemoryTellScript();
            return;
        }
        OXTStringsDoSort(p_items, nitems, tmp, p_form, p_dir == ST_DESCENDING, p_options);
        delete[] tmp;
    }
}

// QC 24321: a field's sort (fields.cpp) wraps its calls in an
// OXTErrorKeyCapture, so each key here is one Begin/End of it; a sort of
// cards (stack3.cpp) has none and ignores a failing key as before.
// The key of an item is nil if there is no memory for it.
void OXTStringsSortAddItem(OXTExecContext &ctxt, OXTSortnode *items, uint4 &nitems, int form, OXTValueRef p_input, OXTExpression *by, OXTErrorKeyCapture *p_capture)
{
    if (!OXTMemoryHasRoom())
    {
        nitems++;
        return;
    }

    bool t_success;
    t_success = true;
    
	OXTAutoValueRef t_output;
	if (by != NULL)
	{
        if (p_capture != nil)
            p_capture -> Begin();
		{
			OXTErrorsLocked t_locked;
            if (p_input != nil)
                OXTGlobalVariablesGetEach()->set(ctxt, p_input);
            t_success = ctxt . EvalExprAsValueRef(by, EE_UNDEFINED, &t_output);
		}
        if (p_capture != nil)
            p_capture -> End(t_success);
	}
	else
        t_output = p_input;
	
	OXTAutoStringRef t_converted;
	switch (form)
	{
        case ST_DATETIME:
            if (t_success && OXTD_convert(ctxt, *t_output, CF_UNDEFINED, CF_UNDEFINED, CF_SECONDS, CF_UNDEFINED, &t_converted))
                if (ctxt.ConvertToNumber(*t_converted, items[nitems].nvalue))
                    break;
            
            if (!OXTNoMemoryIsWhy())
                (void)OXTNumberCreateWithReal(-MAXREAL8, items[nitems].nvalue);
            break;
			
        case ST_NUMERIC:
            // AL-2014-07-21: [[ Bug 12847 ]] If output is empty, don't construe as 0 for sorting purposes
            if (t_success && !OXTValueIsEmpty(*t_output))
            {
                if (ctxt.ConvertToNumber(*t_output, items[nitems].nvalue))
                    break;
                
                // AL-2014-10-14: [[ Bug 13664 ]] Try to parse numeric initial segment of string
                OXTAutoStringRef t_string;
                if (ctxt . ConvertToString(*t_output, &t_string))
                {
                    uindex_t t_start, t_end, t_length;
                    t_length = OXTStringGetLength(*t_string);
                    t_start = 0;
                    // if there are consecutive spaces at the beginning, skip them
                    while (t_start < t_length && OXTUnicodeIsWhitespace(OXTStringGetCharAtIndex(*t_string, t_start)))
                        t_start++;
                    
                    t_end = t_start;
                    while (t_end < t_length)
                    {
                        char_t t_char = OXTStringGetNativeCharAtIndex(*t_string, t_end);
                        if (!isdigit((uint1)t_char) && t_char != '.' && t_char != '-' && t_char != '+')
                            break;
                        
                        t_end++;
                    }
                    
                    OXTAutoStringRef t_numeric_part;
                    if (t_end != t_start &&
                        OXTStringCopySubstring(*t_string, OXTRangeMakeMinMax(t_start, t_end), &t_numeric_part) &&
                        ctxt . ConvertToNumber(*t_numeric_part, items[nitems].nvalue))
                        break;
                }
                
			}
            if (!OXTNoMemoryIsWhy())
                (void)OXTNumberCreateWithReal(-MAXREAL8, items[nitems].nvalue);
            break;
        case ST_BINARY:
            if (t_success && ctxt.ConvertToData(*t_output, items[nitems].dvalue))
                break;
            if (!OXTNoMemoryIsWhy())
                items[nitems] . dvalue = OXTValueRetain(kOXTEmptyData);
            break;
        default:
            if (ctxt . GetCaseSensitive())
			{
                if (t_success && ctxt.ConvertToString(*t_output, items[nitems].svalue))
                    break;
            }
            else
            {
                OXTAutoStringRef t_fixed, t_mutable;
                if (t_success &&
                    ctxt.ConvertToString(*t_output, &t_fixed) &&
                    OXTStringMutableCopy(*t_fixed, &t_mutable) &&
                    OXTStringLowercase(*t_mutable, s_locale) &&
                    t_mutable.MakeImmutable())
                {
                    items[nitems].svalue = t_mutable.Take();
                    break;
                }
            }
            if (!OXTNoMemoryIsWhy())
                items[nitems].svalue = OXTValueRetain(kOXTEmptyString);
			
            break;
	}
	nitems++;
}

////////////////////////////////////////////////////////////////////////////////

typedef bool (*comparator_t)(void *context, uindex_t left, uindex_t right);
typedef void (*freer_t)(void *keys, uindex_t count);

static void OXTStringsDoSortIndirect(uindex_t *b, uint4 n, uindex_t *t, comparator_t is_less_or_equal, void *context)
{
    if (n <= 1)
		return;
    
	uint4 n1 = n / 2;
	uint4 n2 = n - n1;
	uindex_t *b1 = b;
	uindex_t *b2 = b + n1;
    
	OXTStringsDoSortIndirect(b1, n1, t, is_less_or_equal, context);
	OXTStringsDoSortIndirect(b2, n2, t, is_less_or_equal, context);
    
	uindex_t *tmp = t;
	while (n1 > 0 && n2 > 0)
	{
		if (is_less_or_equal(context, *b1, *b2))
		{
			*tmp++ = *b1++;
			n1--;
		}
		else
		{
			*tmp++ = *b2++;
			n2--;
		}
	}
    
	for (uindex_t i = 0; i < n1; i++)
		tmp[i] = b1[i];
	for (uindex_t i = 0; i < (n - n2); i++)
		b[i] = t[i];
}

static bool OXTStringsSortIndirect(uindex_t *p_items, uint4 nitems, comparator_t is_less_or_equal, void *context)
{
    if (nitems == 0)
        return true;
    
    OXTAutoArray<uindex_t> tmp;
    if (!tmp . New(nitems))
        return false;
    OXTStringsDoSortIndirect(p_items, nitems, tmp . Ptr(), is_less_or_equal, context);
    return true;
}

static bool double_comparator_fwd(void *p_context, uindex_t p_left, uindex_t p_right)
{
    double *t_keys;
    t_keys = (double *)p_context;
    return t_keys[p_left] <= t_keys[p_right];
}

static bool double_comparator_rev(void *p_context, uindex_t p_left, uindex_t p_right)
{
    double *t_keys;
    t_keys = (double *)p_context;
    return t_keys[p_left] >= t_keys[p_right];
}

static void double_freer(void *keys, uindex_t count)
{
    double *t_doubles;
    t_doubles = (double *)keys;
    delete[] t_doubles;
}

static bool data_comparator_fwd(void *p_context, uindex_t p_left, uindex_t p_right)
{
    OXTDataRef *t_keys;
    t_keys = (OXTDataRef *)p_context;
    return OXTDataCompareTo(t_keys[p_left], t_keys[p_right]) <= 0;
}

static bool data_comparator_rev(void *p_context, uindex_t p_left, uindex_t p_right)
{
    OXTDataRef *t_keys;
    t_keys = (OXTDataRef *)p_context;
    return OXTDataCompareTo(t_keys[p_left], t_keys[p_right]) >= 0;
}

static bool string_comparator_fwd(void *p_context, uindex_t p_left, uindex_t p_right)
{
    OXTStringRef *t_keys;
    t_keys = (OXTStringRef *)p_context;
    return OXTStringCompareTo(t_keys[p_left], t_keys[p_right], kOXTStringOptionCompareExact) <= 0;
}

static bool string_comparator_rev(void *p_context, uindex_t p_left, uindex_t p_right)
{
    OXTStringRef *t_keys;
    t_keys = (OXTStringRef *)p_context;
    return OXTStringCompareTo(t_keys[p_left], t_keys[p_right], kOXTStringOptionCompareExact) >= 0;
}

static void valueref_freer(void *keys, uindex_t count)
{
    OXTValueRef *t_values;
    t_values = (OXTValueRef *)keys;
    for(uindex_t i = 0; i < count; i++)
        OXTValueRelease(t_values[i]);
    delete[] t_values;
}

static bool OXTStringCopyFoldedAndRelease(OXTStringRef p_string, OXTStringOptions p_options, OXTStringRef& r_folded_string)
{
    if (p_options == kOXTStringOptionCompareExact)
    {
        r_folded_string = p_string;
        return true;
    }
    
    if (!OXTStringMutableCopyAndRelease(p_string, p_string))
        return false;
    
    if (!OXTStringFold(p_string, p_options))
        return false;
    
    if (!OXTStringCopyAndRelease(p_string, p_string))
        return false;
    
    r_folded_string = p_string;
    
    return true;
}

// Whether a sort can go on. (An item whose key there was no memory for would come to the
// wrong place.)
static bool OXTStringsSortHasRoom(void)
{
    return !OXTNoMemoryIsWhy() && OXTMemoryHasRoom();
}

// OXT-Beyond: the sort, once OXTStringsExecSort has the key of each item
// (p_keys, the items themselves if there is no 'by'; p_all_strings, whether
// all are strings). It is not part of it because it takes much of the stack,
// and the expression that gives the keys can call a handler that sorts again
// (OXT_NOT_DURING_CALLS). False if there is no memory for it
static OXT_NOT_DURING_CALLS bool OXTStringsSortByKeys(OXTExecContext& ctxt, Sort_type p_dir, Sort_type p_form, OXTStringRef *p_items, OXTValueRef *p_keys, bool p_all_strings, uindex_t p_count, OXTStringRef*& r_sorted_array, uindex_t& r_sorted_count)
{
    // Build the vector of indicies to sort.
    OXTAutoArray<uindex_t> t_indicies;
    if (!t_indicies . New(p_count))
        return false;
    for(uindex_t i = 0; i < p_count; i++)
        t_indicies[i] = i;
    
    // Now generate the sort keys - what type these are will depend on the
    // type of sort.
    void *t_sort_keys;
    comparator_t t_sort_compare;
    freer_t t_sort_freer;
    
    switch(p_form)
    {
        case ST_DATETIME:
        {
            // DateTime is sorted by seconds.
            double *t_seconds;
            t_seconds = new (nothrow) double[p_count];
            if (t_seconds == nil)
                return OXTErrorThrowOutOfMemory();
            for(uindex_t i = 0; i < p_count && OXTStringsSortHasRoom(); i++)
            {
                OXTDateTime t_datetime;
                if (!OXTD_convert_to_datetime(ctxt, p_keys[i], CF_UNDEFINED, CF_UNDEFINED, t_datetime) ||
                    !OXTS_datetimetoseconds(t_datetime, t_seconds[i]))
                    t_seconds[i] = -MAXREAL8;
            }
            
            t_sort_keys = t_seconds;
            t_sort_compare = p_dir == ST_ASCENDING ? double_comparator_fwd : double_comparator_rev;
            t_sort_freer = double_freer;
        }
        break;
            
        case ST_NUMERIC:
        {
            double *t_numbers;
            t_numbers = new (nothrow) double[p_count];
            if (t_numbers == nil)
                return OXTErrorThrowOutOfMemory();
            for(uindex_t i = 0; i < p_count && OXTStringsSortHasRoom(); i++)
            {
                if (OXTValueIsEmpty(p_keys[i]))
                {
                    t_numbers[i] = -MAXREAL8;
                    continue;
                }
                
                if (!ctxt . ConvertToReal(p_keys[i], t_numbers[i]))
                {
                    OXTAutoStringRef t_string;
                    if (!ctxt . ConvertToString(p_keys[i], &t_string))
                    {
                        t_numbers[i] = -MAXREAL8;
                        continue;
                    }
                    
                    uindex_t t_start, t_end, t_length;
                    t_length = OXTStringGetLength(*t_string);
                    t_start = 0;
                    
                    // if there are consecutive spaces at the beginning, skip them
                    while (t_start < t_length && OXTUnicodeIsWhitespace(OXTStringGetCharAtIndex(*t_string, t_start)))
                        t_start++;
                    
                    t_end = t_start;
                    while (t_end < t_length)
                    {
                        char_t t_char = OXTStringGetNativeCharAtIndex(*t_string, t_end);
                        if (!isdigit((uint1)t_char) && t_char != '.' && t_char != '-' && t_char != '+')
                            break;
                        
                        t_end++;
                    }
                    
                    OXTAutoStringRef t_numeric_part;
                    if (t_end == t_start ||
                        !OXTStringCopySubstring(*t_string, OXTRangeMakeMinMax(t_start, t_end), &t_numeric_part) ||
                        !ctxt . ConvertToReal(*t_numeric_part, t_numbers[i]))
                    {
                        t_numbers[i] = -MAXREAL8;
                        continue;
                    }
                }
            }
            
            t_sort_keys = t_numbers;
            t_sort_compare = p_dir == ST_ASCENDING ? double_comparator_fwd : double_comparator_rev;;
            t_sort_freer = double_freer;
        }
        break;
            
        case ST_BINARY:
        {
            OXTDataRef *t_datas;
            t_datas = new (nothrow) OXTDataRef[p_count]();
            if (t_datas == nil)
                return OXTErrorThrowOutOfMemory();
            for(uindex_t i = 0; i < p_count && OXTStringsSortHasRoom(); i++)
            {
                if (!ctxt . ConvertToData(p_keys[i], t_datas[i]))
                    t_datas[i] = OXTValueRetain(kOXTEmptyData);
            }
            
            t_sort_keys = t_datas;
            t_sort_compare = p_dir == ST_ASCENDING ? data_comparator_fwd : data_comparator_rev;
            t_sort_freer = valueref_freer;
        }
        break;
        
        case ST_TEXT:
        {
            OXTStringOptions t_options;
            t_options = ctxt . GetStringComparisonType();
            if (t_options == kOXTStringOptionCompareExact &&
                p_all_strings)
            {
                t_sort_keys = p_keys;
                t_sort_compare = p_dir == ST_ASCENDING ? string_comparator_fwd : string_comparator_rev;
                t_sort_freer = nil;
            }
            else
            {
                OXTStringRef *t_strings;
                t_strings = new (nothrow) OXTStringRef[p_count]();
                if (t_strings == nil)
                    return OXTErrorThrowOutOfMemory();
                for(uindex_t i = 0; i < p_count && OXTStringsSortHasRoom(); i++)
                {
                    if (!ctxt . ConvertToString(p_keys[i], t_strings[i]) ||
                        !OXTStringCopyFoldedAndRelease(t_strings[i], t_options, t_strings[i]))
                        t_strings[i] = OXTValueRetain(kOXTEmptyString);
                }
                
                t_sort_keys = t_strings;
                t_sort_compare = p_dir == ST_ASCENDING ? string_comparator_fwd : string_comparator_rev;
                t_sort_freer = valueref_freer;
            }
        }
        break;
            
        case ST_INTERNATIONAL:
        {
            OXTUnicodeCollateOption t_options;
            t_options = OXTUnicodeCollateOptionFromCompareOption((OXTUnicodeCompareOption)ctxt . GetStringComparisonType());
            
            OXTUnicodeCollatorRef t_collator;
            if (!OXTUnicodeCreateCollator(s_locale, t_options, t_collator))
                return false;
            
            OXTDataRef *t_datas;
            t_datas = new (nothrow) OXTDataRef[p_count]();
            if (t_datas == nil)
            {
                OXTUnicodeDestroyCollator(t_collator);
                return OXTErrorThrowOutOfMemory();
            }
            for(uindex_t i = 0; i < p_count && OXTStringsSortHasRoom(); i++)
            {
                OXTAutoStringRef t_string;
                if (!ctxt . ConvertToString(p_keys[i], &t_string))
                {
                    t_datas[i] = OXTValueRetain(kOXTEmptyData);
                    continue;
                }
                
                byte_t *t_key;
                uindex_t t_key_length;
                if (!OXTUnicodeCreateSortKeyWithCollator(t_collator, OXTStringGetCharPtr(*t_string), OXTStringGetLength(*t_string), t_key, t_key_length))
                {
                    t_datas[i] = OXTValueRetain(kOXTEmptyData);
                    continue;
                }
                
                if (!OXTDataCreateWithBytesAndRelease(t_key, t_key_length, t_datas[i]))
                {
                    free(t_key);
                    t_datas[i] = OXTValueRetain(kOXTEmptyData);
                    continue;
                }
            }
            
            OXTUnicodeDestroyCollator(t_collator);
            
            t_sort_keys = t_datas;
            t_sort_compare = p_dir == ST_ASCENDING ? data_comparator_fwd : data_comparator_rev;
            t_sort_freer = valueref_freer;
        }
        break;
            
        default:
            OXTUnreachableReturn(false);
    }
    
    bool t_success;
    t_success = OXTStringsSortHasRoom() &&
                OXTStringsSortIndirect(t_indicies . Ptr(), p_count, t_sort_compare, t_sort_keys);
    
    if (t_sort_freer != nil)
        t_sort_freer(t_sort_keys, p_count);
    
    OXTAutoArray<OXTStringRef> t_sorted;
    if (!t_success || !t_sorted . New(p_count))
        return false;
    for (uindex_t i = 0; i < p_count; i++)
        t_sorted[i] = p_items[t_indicies[i]];
    t_sorted . Take(r_sorted_array, r_sorted_count);
    return true;
}

bool OXTStringsExecSort(OXTExecContext& ctxt, Sort_type p_dir, Sort_type p_form, OXTStringRef *p_items, uindex_t p_count, OXTExpression *p_by, OXTStringRef*& r_sorted_array, uindex_t& r_sorted_count)
{
    // If there are no items to sort, do nothing.
    if (p_count == 0)
        return true;
    
    // Indicates if all items are stringrefs.
    bool t_all_strings;
    t_all_strings = true;
    
    // Process the items if there is a 'by'.
    bool t_success;
    t_success = true;
    OXTValueRef *t_temp_items;
    OXTValueRef *t_items;
    t_temp_items = nil;
    if (p_by != nil)
    {
        t_temp_items = new (nothrow) OXTValueRef[p_count]();
        if (t_temp_items == nil)
            return OXTErrorThrowOutOfMemory();
        // QC 24321: the keys are evaluated with errors locked, as before;
        // when the sort ends in an error, the first failing key's lines
        // are added to it (oxterror.h, OXTErrorKeyCapture)
        OXTErrorKeyCapture t_capture;
        {
            OXTErrorsLocked t_locked;
            for(uindex_t i = 0; t_success && i < p_count; i++)
            {
                OXTGlobalVariablesGetEach() -> set(ctxt, p_items[i]);
                t_capture . Begin();
                bool t_key_ok;
                t_key_ok = ctxt . EvalExprAsValueRef(p_by, EE_UNDEFINED, t_temp_items[i]);
                t_capture . End(t_key_ok);
                if (!t_key_ok)
                    t_temp_items[i] = OXTValueRetain(p_items[i]);
                if (OXTValueGetTypeCode(t_temp_items[i]) != kOXTValueTypeCodeString)
                    t_all_strings = false;
                t_success = OXTStringsSortHasRoom();
            }
        }
        t_capture . Finish(ctxt);
        t_items = t_temp_items;
    }
    else
        t_items = (OXTValueRef *)p_items;
    
    if (t_success)
        t_success = OXTStringsSortByKeys(ctxt, p_dir, p_form, p_items, t_items, t_all_strings, p_count, r_sorted_array, r_sorted_count);
    
    if (t_temp_items != nil)
    {
        for(uindex_t i = 0; i < p_count; i++)
            OXTValueRelease(t_temp_items[i]);
        delete[] t_temp_items;
    }
    
    return t_success;
}

bool OXTStringsExecSortContainer(OXTExecContext &ctxt, OXTStringRef p_data, int p_type, Sort_type p_direction, int p_form, OXTExpression *p_by, OXTStringRef &r_output)
{
	if (OXTStringIsEmpty(p_data))
	{
		r_output = OXTValueRetain(kOXTEmptyString);
		return true;
	}

	// If sorting items of the container, then we use the current itemDelimiter to split each item,
	// all other forms of search default to the lineDelimiter for now. Note that this is a slight
	// change of behavior as previously sorting containers by line ignored the lineDelimiter and
	// always delimited by ascii 10.
	OXTStringRef t_delimiter;
	if (p_type == CT_ITEM)
		t_delimiter = ctxt . GetItemDelimiter();
	else
		t_delimiter = ctxt . GetLineDelimiter();

	if (OXTStringIsEqualToCString(t_delimiter, "\0",
	                             kOXTStringOptionCompareExact))
		return false;

    OXTAutoStringRefArray t_chunks;
    if (!OXTStringsSplit(p_data, t_delimiter, t_chunks . PtrRef(), t_chunks . CountRef()))
        return false;
    
    uindex_t t_item_count;
    t_item_count = t_chunks . Count();
    
	bool t_trailing_delim = false;
	if (p_type != CT_ITEM && OXTStringIsEmpty(t_chunks[t_item_count - 1]))
    {
        t_trailing_delim = true;
        t_item_count--;
	}
	
	// OXTStringsExecSort allocates memory for the sorted string array,
	// but does not retain the string pointers passed to it. Hence we
	// use an OXTAutoArray of OXTStringRefs so that only the array is
	// deallocated in the destructor of t_sorted. The strings themselves
	// need to be released in the destructor of t_chunks, hence its use
 	// of an OXTAutoStringRefArray.
	OXTAutoArray<OXTStringRef> t_sorted;
	if (!OXTStringsExecSort(ctxt, p_direction, (Sort_type)p_form,
	                       *t_chunks, t_item_count, p_by,
	                       t_sorted . PtrRef(), t_sorted . SizeRef()))
		return false;
	
	// Build the output string
	OXTAutoListRef t_list;
	if (!OXTListCreateMutable(t_delimiter, &t_list))
		return false;

    uindex_t i;
    for (i = 0; i < t_sorted . Size(); i++)
	{
        if (!OXTListAppend(*t_list, t_sorted[i]))
			return false;
	}

    OXTAutoStringRef t_list_string;
	if (!OXTListCopyAsString(*t_list, &t_list_string))
		return false;
	
    if (t_trailing_delim)
    {
        return OXTStringCreateWithStrings(r_output, *t_list_string, t_delimiter);
    }
    
    r_output = OXTValueRetain(*t_list_string);
    return true;
}

void OXTStringsExecSortContainer(OXTExecContext &ctxt, OXTStringRef& x_target, int p_chunk_type, bool p_ascending, int p_format, OXTExpression *p_by)
{
	OXTAutoStringRef t_sorted_string;

	if (OXTStringsExecSortContainer(ctxt, x_target, p_chunk_type, p_ascending ? ST_ASCENDING : ST_DESCENDING, p_format, p_by, &t_sorted_string))
	{
        OXTValueAssign(x_target, *t_sorted_string);
		return;
	}
	
	ctxt . LegacyThrow(EE_SORT_CANTSORT);
}

////////////////////////////////////////////////////////////////////////////////

// AL-2014-10-17: [[ BiDi ]] Returns the result of applying the bi-directional algorithm to text
void OXTStringsEvalBidiDirection(OXTExecContext& ctxt, OXTStringRef p_string, OXTStringRef& r_result)
{
    bool t_ltr;
    t_ltr = OXTStringResolvesLeftToRight(p_string);
    
    if (OXTStringCreateWithCString(t_ltr ? "ltr" : "rtl", r_result))
        return;
    
    ctxt . Throw();
}

////////////////////////////////////////////////////////////////////////////////
