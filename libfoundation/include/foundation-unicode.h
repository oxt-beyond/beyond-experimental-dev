/* Copyright (C) 2015 LiveCode Ltd.
 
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

#ifndef __OXT_FOUNDATION_UNICODE__
#define __OXT_FOUNDATION_UNICODE__

#include "foundation.h"
#include "foundation-locale.h"

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

constexpr inline codepoint_t
OXTUnicodeSurrogatesToCodepoint(uint16_t first, uint16_t second)
{
    return 0x10000 + ((first & 0x3FF) << 10) + (second & 0x3FF);
}

/* Split p_codepoint into a surrogate pair, storing the leading
 * component in r_leading and the trailing component in
 * r_trailing.  If p_codepoint is in the BMP, set r_leading
 * to p_codepoint, clear r_trailing, and return false. */
inline bool OXTUnicodeCodepointToSurrogates(codepoint_t p_codepoint,
                                           unichar_t& r_leading,
                                           unichar_t& r_trailing)
{
    if (p_codepoint < 0x10000)
    {
        r_leading = OXTNarrowCast<unichar_t>(p_codepoint);
        r_trailing = 0;
        return false;
    }
    else
    {
        p_codepoint -= 0x10000;
        r_leading = 0xD800 + (p_codepoint >> 10);
        r_trailing = 0xDC00 + (p_codepoint & 0x3FF);
        return true;
    }
}

////////////////////////////////////////////////////////////////////////////////

// Unicode character properties
enum OXTUnicodeProperty
{
    // Binary properties
    kOXTUnicodePropertyAlphabetic = 0,
    kOXTUnicodePropertyASCIIHex,
    kOXTUnicodePropertyBidiControl,
    kOXTUnicodePropertyBidiMirrored,
    kOXTUnicodePropertyDash,
    kOXTUnicodePropertyDefaultIgnorable,
    kOXTUnicodePropertyDeprecated,
    kOXTUnicodePropertyDiacritic,
    kOXTUnicodePropertyExtender,
    kOXTUnicodePropertyFullCompositionExclusion,
    kOXTUnicodePropertyGraphemeBase,
    kOXTUnicodePropertyGraphemeExtended,
    kOXTUnicodePropertyGraphemeLink,
    kOXTUnicodePropertyHexDigit,
    kOXTUnicodePropertyHyphen,
    kOXTUnicodePropertyIDContinue,
    kOXTUnicodePropertyIDStart,
    kOXTUnicodePropertyIdeographic,
    kOXTUnicodePropertyIDSBinaryOperator,
    kOXTUnicodePropertyIDSTrinaryOperator,
    kOXTUnicodePropertyJoinControl,
    kOXTUnicodePropertyLocalOrderException,
    kOXTUnicodePropertyLowercase,
    kOXTUnicodePropertyMath,
    kOXTUnicodePropertyNoncharacterCodePoint,
    kOXTUnicodePropertyQuotationMark,
    kOXTUnicodePropertyRadical,
    kOXTUnicodePropertySoftDotted,
    kOXTUnicodePropertyTerminalPunctuation,
    kOXTUnicodePropertyUnifiedIdeograph,
    kOXTUnicodePropertyUppercase,
    kOXTUnicodePropertyWhiteSpace,
    kOXTUnicodePropertyXIDContinue,
    kOXTUnicodePropertyXIDStart,
    kOXTUnicodePropertyCaseSensitive,
    kOXTUnicodePropertySTerminal,
    kOXTUnicodePropertyVariationSelector,
    kOXTUnicodePropertyNFDInert,
    kOXTUnicodePropertyNFKDInert,
    kOXTUnicodePropertyNFCInert,
    kOXTUnicodePropertyNFKCInert,
    kOXTUnicodePropertySegmentStarter,
    kOXTUnicodePropertyPatternSyntax,
    kOXTUnicodePropertyPatternWhiteSpace,
    kOXTUnicodePropertyPosixAlnum,
    kOXTUnicodePropertyPosixBlank,
    kOXTUnicodePropertyPosixGraph,
    kOXTUnicodePropertyPosixPrint,
    kOXTUnicodePropertyPosixHexDigit,
    kOXTUnicodePropertyCased,
    kOXTUnicodePropertyCaseIgnorable,
    kOXTUnicodePropertyChangesWhenLowercased,
    kOXTUnicodePropertyChangesWhenUppercased,
    kOXTUnicodePropertyChangesWhenTitlecased,
    kOXTUnicodePropertyChangesWhenCaseFolded,
    kOXTUnicodePropertyChangesWhenCaseMapped,
    kOXTUnicodePropertyChangesWhenNFKCCaseFolded,
    kOXTUnicodePropertyLastBinary = kOXTUnicodePropertyChangesWhenNFKCCaseFolded,
    
    // Integer properties
    kOXTUnicodePropertyBidiClass,
    kOXTUnicodePropertyBlock,
    kOXTUnicodePropertyCanonicalCombiningClass,
    kOXTUnicodePropertyDecompositionType,
    kOXTUnicodePropertyEastAsianWidth,
    kOXTUnicodePropertyGeneralCategory,
    kOXTUnicodePropertyJoiningGroup,
    kOXTUnicodePropertyJoiningType,
    kOXTUnicodePropertyLineBreak,
    kOXTUnicodePropertyNumericType,
    kOXTUnicodePropertyScript,
    kOXTUnicodePropertyHangulSyllableType,
    kOXTUnicodePropertyNFDQuickCheck,
    kOXTUnicodePropertyNFKDQuickCheck,
    kOXTUnicodePropertyNFCQuickCheck,
    kOXTUnicodePropertyNFKCQuickCheck,
    kOXTUnicodePropertyLeadCanonicalCombiningClass,
    kOXTUnicodePropertyTrailCanonicalCombiningClass,
    kOXTUnicodePropertyGraphemeClusterBreak,
    kOXTUnicodePropertySentenceBreak,
    kOXTUnicodePropertyWordBreak,
    kOXTUnicodePropertyBidiPairedBracketType,
    kOXTUnicodePropertyLastInteger = kOXTUnicodePropertyBidiPairedBracketType,
    
    // Bitmask properties
    kOXTUnicodePropertyGeneralCategoryMask,
    kOXTUnicodePropertyLastBitmask = kOXTUnicodePropertyGeneralCategoryMask,
    
    // Floating-point properties
    kOXTUnicodePropertyNumericValue,
    kOXTUnicodePropertyLastFloatingPoint = kOXTUnicodePropertyNumericValue,
    
    // Character properties
    kOXTUnicodePropertyBidiMirroringGlyph,
    kOXTUnicodePropertySimpleCaseFolding,
    kOXTUnicodePropertySimpleLowercaseMapping,
    kOXTUnicodePropertySimpleTitlecaseMapping,
    kOXTUnicodePropertySimpleUppercaseMapping,
    kOXTUnicodePropertyBidiPairedBracket,
    kOXTUnicodePropertyLastCharacter = kOXTUnicodePropertyBidiPairedBracket,
    
    // String properties
    kOXTUnicodePropertyAge,
    kOXTUnicodePropertyCaseFolding,
    kOXTUnicodePropertyISOComment,
    kOXTUnicodePropertyLowercaseMapping,
    kOXTUnicodePropertyName,
    kOXTUnicodePropertyTitlecaseMapping,
    kOXTUnicodePropertyUnicode1Name,
    kOXTUnicodePropertyUppercaseMapping,
    kOXTUnicodePropertyLastString = kOXTUnicodePropertyUppercaseMapping,
   
};

// Character categories. OXT-Beyond: with the numbers that
// OXTUnicodeGetIntegerProperty gives for kOXTUnicodePropertyGeneralCategory,
// which are ICU's (foundation-unicode.cpp checks that). They were one too
// high from the letters on, and three for most of the symbols.
enum OXTUnicodeCategory
{
    kOXTUnicodeCategoryUnassigned,
    
    // Letters
    kOXTUnicodeCategoryGeneralOther = kOXTUnicodeCategoryUnassigned,
    kOXTUnicodeCategoryUppercaseLetter,
    kOXTUnicodeCategoryLowercaseLetter,
    kOXTUnicodeCategoryTitlecaseLetter,
    kOXTUnicodeCategoryModifierLetter,
    kOXTUnicodeCategoryOtherLetter,
    
    // Marks
    kOXTUnicodeCategoryNonSpacingMark,
    kOXTUnicodeCategoryEnclosingMark,
    kOXTUnicodeCategoryCombiningSpaceMark,
    
    // Numerics
    kOXTUnicodeCategoryDecimalDigitNumber,
    kOXTUnicodeCategoryLetterNumber,
    kOXTUnicodeCategoryOtherNumber,
    
    // Separators
    kOXTUnicodeCategorySpaceSeparator,
    kOXTUnicodeCategoryLineSeparator,
    kOXTUnicodeCategoryParagraphSeparator,
    
    // Controls and misc
    kOXTUnicodeCategoryControlChar,
    kOXTUnicodeCategoryFormatChar,
    kOXTUnicodeCategoryPrivateUseChar,
    kOXTUnicodeCategorySurrogate,
    
    // Punctuation
    kOXTUnicodeCategoryDashPunctuation,
    kOXTUnicodeCategoryStartPunctuation,
    kOXTUnicodeCategoryEndPunctuation,
    kOXTUnicodeCategoryConnectorPunctuation,
    kOXTUnicodeCategoryOtherPunctuation,
    
    // Symbols
    kOXTUnicodeCategoryMathSymbol,
    kOXTUnicodeCategoryCurrencySymbol,
    kOXTUnicodeCategoryModifierSymbol,
    kOXTUnicodeCategoryOtherSymbol,
    
    // Quotation marks
    kOXTUnicodeCategoryInitialPunctuation,
    kOXTUnicodeCategoryFinalPunctuation
};

// Character direction classes
enum OXTUnicodeDirection
{
    kOXTUnicodeDirectionLeftToRight,
    kOXTUnicodeDirectionRightToLeft,
    kOXTUnicodeDirectionEuropeanNumber,
    kOXTUnicodeDirectionEuropeanNumberSeparator,
    kOXTUnicodeDirectionEuropeanNumberTerminator,
    kOXTUnicodeDirectionArabicNumber,
    kOXTUnicodeDirectionCommonNumberSeparator,
    kOXTUnicodeDirectionBlockSeparator,
    kOXTUnicodeDirectionSegmentSeparator,
    kOXTUnicodeDirectionWhiteSpaceNeutral,
    kOXTUnicodeDirectionOtherNeutral,
    kOXTUnicodeDirectionLeftToRightEmbedding,
    kOXTUnicodeDirectionLeftToRightOverride,
    kOXTUnicodeDirectionRightToLeftArabic,
    kOXTUnicodeDirectionRightToLeftEmbedding,
    kOXTUnicodeDirectionRightToLeftOverride,
    kOXTUnicodeDirectionPopDirectionalFormat,
    kOXTUnicodeDirectionNonSpacingMark,
    kOXTUnicodeDirectionBoundaryNeutral,
    kOXTUnicodeDirectionFirstStrongIsolate,
    kOXTUnicodeDirectionLeftToRightIsolate,
    kOXTUnicodeDirectionRightToLeftIsolate,
    kOXTUnicodeDirectionPopDirectionalIsolate
};

// How a letter is joined to those beside it, as in Arabic (kOXTUnicodePropertyJoiningType)
enum OXTUnicodeJoining
{
    kOXTUnicodeJoiningNone,
    kOXTUnicodeJoiningCausing,           // joins both ways, and has no other form itself
    kOXTUnicodeJoiningDual,              // to the letter before and the one after
    kOXTUnicodeJoiningLeft,              // to the letter after only
    kOXTUnicodeJoiningRight,             // to the letter before only
    kOXTUnicodeJoiningTransparent        // a mark: the letters beside it are joined past it
};

// What a char is to where sentences end (kOXTUnicodePropertySentenceBreak, of whose values these are the two
// that can end one)
enum OXTUnicodeSentenceBreak
{
    kOXTUnicodeSentenceBreakFullStop = 1,       // a full stop, which can stand in a number or a name as well
    kOXTUnicodeSentenceBreakTerminal = 9        // a question mark, an exclamation mark and others like them
};

// Types used when retrieving properties
enum OXTUnicodePropertyType
{
    kOXTUnicodePropertyTypeBool,         // bool
    kOXTUnicodePropertyTypeUint8,        // uint8_t
    kOXTUnicodePropertyTypeUint16,       // uint16_t
    kOXTUnicodePropertyTypeUint32,       // uint32_t
    kOXTUnicodePropertyTypeFloat,        // float
    kOXTUnicodePropertyTypeDouble,       // double
    kOXTUnicodePropertyTypeCharacter,    // unichar_t
    kOXTUnicodePropertyTypeString        // unichar_t[] (null-terminated)
};

////////////////////////////////////////////////////////////////////////////////

// Retrieves a character's property of the specified type. If the type does not
// match the property's actual type, the result is undefined. For string
// properties, the pointer is internal and should not be modified nor freed.
bool                OXTUnicodeGetBinaryProperty(codepoint_t p_codepoint, OXTUnicodeProperty);
int32_t             OXTUnicodeGetIntegerProperty(codepoint_t p_codepoint, OXTUnicodeProperty);
double              OXTUnicodeGetFloatProperty(codepoint_t p_codepoint, OXTUnicodeProperty);
codepoint_t         OXTUnicodeGetCharacterProperty(codepoint_t p_codepoint, OXTUnicodeProperty);
const unichar_t*    OXTUnicodeGetStringProperty(codepoint_t p_codepoint, OXTUnicodeProperty);

// Batch retrieval of character properties. For characters that are surrogates,
// both positions in the output array receive the same properties. If the type
// cannot be converted (e.g. incompatible or not representable) this call fails.
bool    OXTUnicodeGetProperty(const unichar_t *p_chars, uindex_t p_char_count,
                             OXTUnicodeProperty, OXTUnicodePropertyType,
                             void *x_result_array);

// Returns the name of a Unicode property. The returned pointer is internal and
// should not be modified. (Unicode property value names are always ASCII).
const char*    OXTUnicodeGetPropertyValueName(OXTUnicodeProperty, int32_t p_prop_value);

////////////////////////////////////////////////////////////////////////////////

// Shortcuts to (approximate) equivalents of the standard is_* ctype functions
bool    OXTUnicodeIsAlphabetic(codepoint_t);
bool    OXTUnicodeIsWhitespace(codepoint_t);
bool    OXTUnicodeIsPunctuation(codepoint_t);
bool    OXTUnicodeIsDigit(codepoint_t);
bool    OXTUnicodeIsHexDigit(codepoint_t);
bool    OXTUnicodeIsControl(codepoint_t);

// Shortcuts for identifier name properties
bool    OXTUnicodeIsIdentifierInitial(codepoint_t);      // Can begin an identifier
bool    OXTUnicodeIsIdentifierContinue(codepoint_t);     // Can continue an identifier

// Finds the first letter of a text that is joined to those beside it, and so has another form
// there than alone, as in Arabic
bool    OXTUnicodeFindJoiningLetter(const unichar_t *p_chars, uindex_t p_char_count, codepoint_t &r_letter);


////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

bool    OXTUnicodeNormaliseNFC(const unichar_t* p_in, uindex_t p_in_length,
                              unichar_t* &r_out, uindex_t &r_out_length);
bool    OXTUnicodeNormaliseNFKC(const unichar_t* p_in, uindex_t p_in_length,
                               unichar_t* &r_out, uindex_t &r_out_length);
bool    OXTUnicodeNormaliseNFD(const unichar_t* p_in, uindex_t p_in_length,
                              unichar_t* &r_out, uindex_t &r_out_length);
bool    OXTUnicodeNormaliseNFKD(const unichar_t* p_in, uindex_t p_in_length,
                               unichar_t* &r_out, uindex_t &r_out_length);

////////////////////////////////////////////////////////////////////////////////

bool    OXTUnicodeIsNormalisedNFKD(const unichar_t *p_string, uindex_t p_length);

// Whether NFC leaves this codepoint as it is, whatever is before it.
bool    OXTUnicodeCodepointIsNormalisedNFC(codepoint_t p_codepoint);


////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////


// Casing options are locale-dependent
bool    OXTUnicodeLowercase(OXTLocaleRef,
                           const unichar_t *p_in, uindex_t p_in_length,
                           unichar_t* &r_out, uindex_t &r_out_length);
bool    OXTUnicodeUppercase(OXTLocaleRef,
                           const unichar_t *p_in, uindex_t p_in_length,
                           unichar_t* &r_out, uindex_t &r_out_length);

// Case folding does not depend on locale
bool    OXTUnicodeCaseFold(const unichar_t *p_in, uindex_t p_in_length,
                                unichar_t* &r_out, uindex_t &r_out_length);


////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////


// Comparison options
enum OXTUnicodeCompareOption
{
    kOXTUnicodeCompareOptionExact = kOXTStringOptionCompareExact,       // Codepoint (not code unit!) equality
	kOXTUnicodeCompareOptionNormalised = kOXTStringOptionCompareNonliteral,  // Normalise inputs before comparison
	kOXTUnicodeCompareOptionFolded = kOXTStringOptionCompareFolded,      // Case fold inputs before comparison
    kOXTUnicodeCompareOptionCaseless = kOXTStringOptionCompareCaseless,    // Both normalise and case fold
};

////////////////////////////////////////////////////////////////////////////////

// Compares two strings using the locale-independent collator
int32_t OXTUnicodeCompare(const void *p_first, uindex_t p_first_length, bool p_first_native,
                         const void *p_second, uindex_t p_second_length, bool p_second_native,
                         OXTUnicodeCompareOption);

// Returns whether the first string begins with the second
bool OXTUnicodeBeginsWith(const void *p_first, uindex_t p_first_length, bool p_first_native,
                         const void *p_second, uindex_t p_second_length, bool p_second_native,
                         OXTUnicodeCompareOption, uindex_t *r_first_match_length);

// Returns whether the first string ends with the second
bool OXTUnicodeEndsWith(const void *p_first, uindex_t p_first_length, bool p_first_native,
                       const void *p_second, uindex_t p_second_length, bool p_second_native,
                       OXTUnicodeCompareOption, uindex_t *r_first_match_length);

// Returns whether the string contains the given substring
bool OXTUnicodeContains(const void *p_string, uindex_t p_string_length, bool p_string_native,
                       const void *p_needle, uindex_t p_needle_length, bool p_needle_native,
                       OXTUnicodeCompareOption);

// Returns the index of the first occurence of the substring in the given string
bool OXTUnicodeFirstIndexOf(const void *p_string, uindex_t p_string_length, bool p_string_native,
                           const void *p_needle, uindex_t p_needle_length, bool p_needle_native,
                           OXTUnicodeCompareOption, uindex_t &r_index);

// Returns the index of the last occurence of the substring in the given string
bool OXTUnicodeLastIndexOf(const void *p_string, uindex_t p_string_length, bool p_string_native,
                          const void *p_needle, uindex_t p_needle_length, bool p_needle_native,
                          OXTUnicodeCompareOption, uindex_t &r_index);

// Returns the index of the first occurence of the codepoint in the given string
bool OXTUnicodeFirstIndexOfChar(const unichar_t *p_string, uindex_t p_string_length,
                               codepoint_t p_needle, OXTUnicodeCompareOption, uindex_t &r_index);

// Returns the index of the last occurence of the codepoint in the given string
bool OXTUnicodeLastIndexOfChar(const unichar_t *p_string, uindex_t p_string_length,
                              codepoint_t p_needle, OXTUnicodeCompareOption, uindex_t &r_index);

// Searches a string for a given substring and returns the range that was equal
// to the substring (note that this may be a different length to the substring!)
bool OXTUnicodeFind(const void *p_string, uindex_t p_string_length, bool p_string_native,
                   const void *p_needle, uindex_t p_needle_length, bool p_needle_native,
                   OXTUnicodeCompareOption p_option, OXTRange &r_matched_range);

// Hashes the given string, ignoring case or normalisation differences if
// requested (i.e the string is folded or normalised before hashing)
hash_t OXTUnicodeHash(const unichar_t *p_string, uindex_t p_string_length,
                     OXTUnicodeCompareOption);

// Returns true if source_chars are a match for pattern_chars under the rules
// of LiveCode wildcard matches.
bool OXTUnicodeWildcardMatch(const void *source_chars, uindex_t source_length, bool p_source_native, const void *pattern_chars, uindex_t pattern_length, bool p_pattern_native, OXTUnicodeCompareOption p_option);

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////


// Collation options to use when comparing strings
// The interpretation of strength values is locale specific but is roughly this:
//
//  Primary:    Base characters
//  Secondary:  Accents
//  Tertiary:   Case differences and variants
//  Quaternary: Punctuation (when punctuation is ignored at higher levels)
//  Identical:  Tie breaker if all others are identical
//
//  kOXTUnicodeCollateOptionAutoNormalise:
//      Normalise the text to NFD before performing the comparison
//
//  kOXTUnicodeCollateOptionNumeric:
//      Compare strings of digits by numeric value rather than lexical order
//
//  kOXTUnicodeCollateOptionIgnorePunctuation:
//      Ignore punctuation differences (e.g. spaces, hyphens) when comparing
enum OXTUnicodeCollateOption
{
    // Use the locale's default collation options
    kOXTUnicodeCollateOptionDefault              = 0,
    
    kOXTUnicodeCollateOptionStrengthPrimary      = 1,
    kOXTUnicodeCollateOptionStrengthSecondary    = 2,
    kOXTUnicodeCollateOptionStrengthTertiary     = 3,
    kOXTUnicodeCollateOptionStrengthQuaternary   = 4,
    kOXTUnicodeCollateOptionStrengthIdentical    = 15,
    
    kOXTUnicodeCollateOptionStrengthMask         = 0x0F,
    
    kOXTUnicodeCollateOptionAutoNormalise        = 0x10,
    kOXTUnicodeCollateOptionNumeric              = 0x20,
    kOXTUnicodeCollateOptionIgnorePunctuation    = 0x40
};

////////////////////////////////////////////////////////////////////////////////

// Returns -ve, 0, +ve if first string is <, ==, > second string respectively.
// If many comparisons are expected, it may be faster to create and compare sort
// keys rather than doing direct string comparisons.
int32_t OXTUnicodeCollate(OXTLocaleRef, OXTUnicodeCollateOption,
                            const unichar_t* p_first, uindex_t p_first_len,
                            const unichar_t* p_second, uindex_t p_second_len);

// Returns the appropriate collation options from the string comparison type.
OXTUnicodeCollateOption OXTUnicodeCollateOptionFromCompareOption(OXTUnicodeCompareOption p_option);

/////

// The collator reference - this is not a valueref!
typedef void *OXTUnicodeCollatorRef;

// Creates a collation object which can be reused.
bool OXTUnicodeCreateCollator(OXTLocaleRef locale, OXTUnicodeCollateOption options, OXTUnicodeCollatorRef& r_collator);

// Destroys a previously create collator.
void OXTUnicodeDestroyCollator(OXTUnicodeCollatorRef collator);

int32_t OXTUnicodeCollateWithCollator(OXTUnicodeCollatorRef collator,
                                     const unichar_t* p_first, uindex_t p_first_len,
                                     const unichar_t* p_second, uindex_t p_second_len);

// Create a sort key using the given collator.
bool OXTUnicodeCreateSortKeyWithCollator(OXTUnicodeCollatorRef collator,
                                        const unichar_t* p_in, uindex_t p_in_length,
                                        byte_t* &r_out, uindex_t &r_out_length);

////////////////////////////////////////////////////////////////////////////////

// SN-2014-04-16
// Relocating of the engine/src/unicode.h here as they are now needed by foundation-bidi

// Returns true if the given codepoint has a non-zero combining class, this
// is not inlined as it requires table lookup and looping.
extern bool OXTUnicodeCodepointIsCombiner(uinteger_t x);

extern uinteger_t OXTUnicodeMapFromNativeSingleton_Windows1252(unsigned char x);
extern uinteger_t OXTUnicodeMapFromNativeSingleton_MacRoman(unsigned char x);

extern bool OXTUnicodeMapToNativeSingleton_Windows1252(uinteger_t x, char_t& r_char);
extern bool OXTUnicodeMapToNativeSingleton_MacRoman(uinteger_t x, char_t& r_char);

extern bool OXTUnicodeMapToNativePair_Windows1252(uinteger_t x, uinteger_t y, char_t& r_char);
extern bool OXTUnicodeMapToNativePair_MacRoman(uinteger_t x, uinteger_t y, char_t& r_char);
extern bool OXTUnicodeMapToNativePair_ISO8859_1(uinteger_t x, uinteger_t y, char_t& r_char);

extern bool OXTUnicodeCodepointIsIdeographicLookup(uinteger_t x);

////////////////////////////////////////////////////////////////////////////////

// Returns true if the given codepoint should be treated as ideographic when
// breaking
inline bool OXTUnicodeCodepointIsIdeographic(uinteger_t x)
{
	if (x < 0x0E01)
		return false;
	return OXTUnicodeCodepointIsIdeographicLookup(x);
}

// Returns the break class of the codepoint. If Bit 0 is set, breaking is
// prohibited before, it Bit 1 is set, breaking is prohibited after
extern uinteger_t OXTUnicodeCodepointGetBreakClass(uinteger_t x);

// Returns true if the given codepoint is in the high surrogate area
inline bool OXTUnicodeCodepointIsLeadingSurrogate(codepoint_t x)
{
	if (x < 0xD800)
		return false;
    
	if (x > 0xDBFF)
		return false;
    
	return true;
}

inline bool OXTUnicodeCodepointIsHighSurrogate(uinteger_t x)
{
	return OXTUnicodeCodepointIsLeadingSurrogate(x);
}


// Returns true if the given codepoint is in the low surrogate area
inline bool OXTUnicodeCodepointIsTrailingSurrogate(codepoint_t x)
{
	if (x < 0xDC00)
		return false;
	if (x > 0xDFFF)
		return false;
	return true;
}

inline bool OXTUnicodeCodepointIsLowSurrogate(uinteger_t x)
{
	return OXTUnicodeCodepointIsTrailingSurrogate(x);
}

inline uindex_t OXTUnicodeCodepointGetCodeunitLength(codepoint_t cp)
{
	if (cp > UNICHAR_MAX)
		return 2;
	return 1;
}

// Returns true if the given codepoint is a base character
inline bool OXTUnicodeCodepointIsBase(uinteger_t x)
{
	if (x < 0x0300)
		return true;
    
	return !OXTUnicodeCodepointIsCombiner(x);
}

// Returns the codepoint formed by combining a low and high surrogate
inline codepoint_t OXTUnicodeCombineSurrogates(unichar_t p_leading, unichar_t p_trailing)
{
	return 0x10000U + (((p_leading - 0xD800U) << 10) | (p_trailing - 0xDC00U));
}

// Compute and advance the current surrogate pair (used by OXTUnicodeCodepointAdvance to
// help the compiler make good choices about inlining - effectively a 'trap' to a very
// rare case).
inline uinteger_t OXTUnicodeCodepointAdvanceSurrogate(const unichar_t* p_input, uinteger_t p_length, uinteger_t& x_index)
{
	// OXT-Beyond: (it looked at the second unit of the whole text, so an emoji that is not at
	//   its beginning was two halves, and in a UTF-8 page of the server no character at all)
	if (x_index + 1 < p_length && OXTUnicodeCodepointIsLowSurrogate(p_input[x_index + 1]))
	{
        // FG-2014-10-23: [[ Bugfix 13761 ]] Codepoint was calculated incorrectly
        uinteger_t t_codepoint;
		t_codepoint = OXTUnicodeCombineSurrogates(p_input[x_index], p_input[x_index + 1]);
		x_index += 2;
		return t_codepoint;
	}
    
	uinteger_t t_codepoint;
	t_codepoint = p_input[x_index];
    
	x_index += 1;
    
	return t_codepoint;
}

// Consume and return the next codepoint - this automatically combines surrogates. If the
// surrogate is invalid it is still returned (i.e. the expectation is it will be processed
// as an illegal character).
inline uinteger_t OXTUnicodeCodepointAdvance(const unichar_t* p_input, uinteger_t p_length, uinteger_t& x_index)
{
	uinteger_t t_codepoint;
	t_codepoint = p_input[x_index];
    
	if (OXTUnicodeCodepointIsHighSurrogate(t_codepoint))
		return OXTUnicodeCodepointAdvanceSurrogate(p_input, p_length, x_index);
    
	x_index += 1;
    
	return t_codepoint;
}

////////////////////////////////////////////////////////////////////////////////

inline bool OXTUnicodeMapToNative_Windows1252(const unichar_t *p_codepoints, uinteger_t p_length, char_t& r_char)
{
	if (p_length == 1)
	{
		if (p_codepoints[0] <= 0x7F || (p_codepoints[0] >= 0xA0 && p_codepoints[0] <= 0xFF))
		{
			r_char = (char_t)p_codepoints[0];
			return true;
		}
		return OXTUnicodeMapToNativeSingleton_Windows1252(p_codepoints[0], r_char);
	}
    
	if (p_length == 2)
	{
		if (p_codepoints[0] < 'A' || p_codepoints[0] > 'z')
			return false;
        
		if (p_codepoints[1] < 0x0300 || p_codepoints[1] > 0x0327)
			return false;
        
		return OXTUnicodeMapToNativePair_Windows1252(p_codepoints[0], p_codepoints[1], r_char);
	}
    
	return false;
}

inline bool OXTUnicodeMapToNative_MacRoman(const unichar_t *p_codepoints, uinteger_t p_length, char_t& r_char)
{
	if (p_length == 1)
	{
		if (p_codepoints[0] <= 0x7f)
		{
			r_char = (char_t)p_codepoints[0];
			return true;
		}
		
		return OXTUnicodeMapToNativeSingleton_MacRoman(p_codepoints[0], r_char);
	}
	
	if (p_length == 2)
	{
		if (p_codepoints[0] < 'A' || p_codepoints[0] > 'z')
			return false;
        
		if (p_codepoints[1] < 0x0300 || p_codepoints[1] > 0x0327)
			return false;
        
		return OXTUnicodeMapToNativePair_MacRoman(p_codepoints[0], p_codepoints[1], r_char);
	}
    
	return false;
}

inline bool OXTUnicodeMapToNative_ISO8859_1(const unichar_t *p_codepoints, uinteger_t p_length, char_t& r_char)
{
	if (p_length == 1)
	{
		if (p_codepoints[0] <= 0xff)
		{
			r_char = (char_t)p_codepoints[0];
			return true;
		}
		
		return false;
	}
    
	if (p_length == 2)
	{
		if (p_codepoints[0] < 'A' || p_codepoints[0] > 'y')
			return false;
        
		if (p_codepoints[1] < 0x0300 || p_codepoints[1] > 0x0327)
			return false;
        
		return OXTUnicodeMapToNativePair_ISO8859_1(p_codepoints[0], p_codepoints[1], r_char);
	}
    
	return false;
}

////////////////////////////////////////////////////////////////////////////////

inline uinteger_t OXTUnicodeMapFromNative_Windows1252(char_t p_native)
{
	if (p_native <= 0x7F)
		return p_native;
	if (p_native >= 0xA0)
		return p_native;
	return OXTUnicodeMapFromNativeSingleton_Windows1252(p_native);
}

inline uinteger_t OXTUnicodeMapFromNative_MacRoman(char_t p_native)
{
	if (p_native <= 0x7F)
		return p_native;
	return OXTUnicodeMapFromNativeSingleton_MacRoman(p_native);
}

inline uinteger_t OXTUnicodeMapFromNative_ISO8859_1(char_t p_native)
{
	return p_native;
}

////////////////////////////////////////////////////////////////////////////////

#if defined(__WINDOWS_1252__)
#define OXTUnicodeMapFromNative(x) OXTUnicodeMapFromNative_Windows1252(x)
#define OXTUnicodeMapToNative(x, y, z) OXTUnicodeMapToNative_Windows1252(x, y, z)
#elif defined(__MACROMAN__)
#define OXTUnicodeMapFromNative(x) OXTUnicodeMapFromNative_MacRoman(x)
#define OXTUnicodeMapToNative(x, y, z) OXTUnicodeMapToNative_MacRoman(x, y, z)
#elif defined(__ISO_8859_1__)
#define OXTUnicodeMapFromNative(x) OXTUnicodeMapFromNative_ISO8859_1(x)
#define OXTUnicodeMapToNative(x, y, z) OXTUnicodeMapToNative_ISO8859_1(x, y, z)
#else
#error Unknown native text encoding.
#endif

////////////////////////////////////////////////////////////////////////////////

bool OXTUnicodeIsGraphemeClusterBoundary(codepoint_t p_left, codepoint_t p_right);
// OXT-Beyond: the legacyCharBreaks (foundation-unicode.cpp says what it
// changes), and what the string iterators need to apply the current rules.
bool OXTUnicodeIsGraphemeClusterBoundaryUnderAllRules(codepoint_t p_left, codepoint_t p_right);
void OXTUnicodeSetLegacyGraphemeBreaks(bool p_legacy);
bool OXTUnicodeGetLegacyGraphemeBreaks(void);
bool OXTUnicodeIsRegionalIndicator(codepoint_t p_codepoint);
bool OXTUnicodeIsExtendedPictographic(codepoint_t p_codepoint);
bool OXTUnicodeIsGraphemeExtend(codepoint_t p_codepoint);
bool OXTUnicodeIsZeroWidthJoiner(codepoint_t p_codepoint);

////////////////////////////////////////////////////////////////////////////////

#endif  /* ifndef __OXT_FOUNDATION_UNICODE__ */
