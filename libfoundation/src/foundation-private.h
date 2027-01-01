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

#ifndef __OXT_FOUNDATION_PRIVATE__
#define __OXT_FOUNDATION_PRIVATE__


#include <stdio.h>
#include <utility>

////////////////////////////////////////////////////////////////////////////////

#ifdef __LINUX__
extern const char *__OXTSysCharset;
#endif

////////////////////////////////////////////////////////////////////////////////

// Flags word:
//   31...28 : typecode
//
//   0 : is_real (number)
//     : is_unicode (string)
//   1 : is_mutable (string)
//

enum
{
	// If set, then this value is in the unique table.
	kOXTValueFlagIsInterred = 1 << 27,
    
    // The mask for the typecode bits.
    kOXTValueFlagsTypeCodeMask = 0xf0000000,
    
    // Names store the hash value in the flags word.
    kOXTValueFlagsNameHashBits = 28,
    kOXTValueFlagsNameHashMask = (1 << kOXTValueFlagsNameHashBits) - 1,
};

struct __OXTValue
{
	uint32_t references;
	uint32_t flags;
};

//////////

enum
{
    kOXTTypeInfoTypeCodeMask = 0xff,
    kOXTTypeInfoFlagHandlerIsForeign = 1 << 8,
    kOXTTypeInfoFlagHandlerIsVariadic = 1 << 9,
    
    // We use typecodes well above the fixed ones we have to
    // indicate 'special' typeinfo (i.e. those with no real
    // valueref type underneath).
    kOXTTypeInfoTypeIsAny = 255,
    kOXTTypeInfoTypeIsNamed = 254,
    kOXTTypeInfoTypeIsAlias = 253,
    kOXTTypeInfoTypeIsOptional = 252,
    kOXTTypeInfoTypeIsForeign = 251,
};

struct OXTHandlerTypeLayout
{
    OXTHandlerTypeLayout *next;
    int abi;
    // OXT-Beyond: libffi's ffi_cif begins here. It has pointers in it, so it
    // begins where a pointer may (on 64-bit processors it did not).
    alignas(void *) char cif[1];
};

struct __OXTTypeInfo: public __OXTValue
{
    union
    {
        struct
        {
            OXTNameRef name;
            OXTTypeInfoRef typeinfo;
        } named, alias;
        struct
        {
            OXTTypeInfoRef basetype;
        } optional;
        struct
        {
            OXTRecordTypeFieldInfo *fields;
            uindex_t field_count;
        } record;
        struct
        {
            /* forward declaration, to avoid including FFI header here */
            typedef struct _ffi_type ffi_type;

            OXTHandlerTypeFieldInfo *fields;
            uindex_t field_count;
            OXTTypeInfoRef return_type;
            ffi_type** layout_args;
            OXTHandlerTypeLayout *layouts;
        } handler;
        struct
        {
            OXTNameRef domain;
            OXTStringRef message;
        } error;
        struct
        {
            OXTValueCustomCallbacks callbacks;
            OXTTypeInfoRef base;
        } custom;
        struct
        {
            OXTForeignTypeDescriptor descriptor;
            void *ffi_layout_type;
        } foreign;
    };
};

//////////

struct __OXTNull: public __OXTValue
{
};

//////////

struct __OXTBoolean: public __OXTValue
{
};

//////////

enum
{
	kOXTNumberFlagIsReal = 1 << 0,
};

struct __OXTNumber: public __OXTValue
{
	union
	{
		integer_t integer;
		real64_t real;
	};
};

//////////

enum
{
	// If set then the string is indirect (i.e. contents is within another
	// immutable string).
	kOXTStringFlagIsIndirect = 1 << 0,
	// If set then the string is mutable.
	kOXTStringFlagIsMutable = 1 << 1,
	// If set then the string is not native
	kOXTStringFlagIsNotNative = 1 << 2,
    // If set, the string contains no non-BMP characters
    kOXTStringFlagIsBasic = 1 << 3,
    // OXT-Beyond: If set, a char of more than one unit follows those that
    // known_at_start counts
    kOXTStringFlagHasLongChar = 1 << 4,
    // If set, the string is basic and contains NO combining chars
    kOXTStringFlagIsTrivial = 1 << 5,
    // If set, the string has been converted to a number
    kOXTStringFlagHasNumber = 1 << 6,
    // If set, indicates that the string can be losslessly nativized
    kOXTStringFlagCanBeNative = 1 << 7,
    // If set, converting the string to a number has been tried and failed
    kOXTStringFlagIsNotNumber = 1 << 8,
    // OXT-Beyond: The block has become too small twice (or more often), so
    // the string is one that is added to again and again. This says nothing
    // while the capacity is 0. (See __OXTMemoryGrow.)
    kOXTStringFlagIsGrowing = 1 << 9,
    // OXT-Beyond: If set, one of the characters has no native one. (If neither
    // this nor kOXTStringFlagCanBeNative is set, nobody has looked. The same is
    // true of the other flags here: one that is set says that something is known.)
    kOXTStringFlagCantBeNative = 1 << 10,
    // OXT-Beyond: If set, the string's number is rounded where an integer is made
    // of it (OXTStringSetIsRounded)
    kOXTStringFlagIsRounded = 1 << 11,
    
    // All flags that are about the characters: a string that takes over those of
    // another one takes these with them.
    kOXTStringFlagsOfChars = kOXTStringFlagIsNotNative |
                            kOXTStringFlagIsBasic |
                            kOXTStringFlagHasLongChar |
                            kOXTStringFlagIsTrivial |
                            kOXTStringFlagHasNumber |
                            kOXTStringFlagCanBeNative |
                            kOXTStringFlagCantBeNative |
                            kOXTStringFlagIsNotNumber |
                            kOXTStringFlagIsRounded
};

enum
{
    kOXTStringFlagSetFalse,
    kOXTStringFlagSetTrue,
    kOXTStringFlagNoChange
};


typedef unichar_t strchar_t;
// Does not yet use foundation unicode
#define OXTStrCharMapToNative(x) OXTUnicodeCharMapToNativeLossy(x)
#define OXTStrCharMapFromNative(x) OXTUnicodeCharMapFromNative(x)
#define OXTStrCharMapToUnicode(x) (x)
#define OXTStrCharsMapFromUnicode(x, y, z, w) (OXTMemoryCopy(z, x, y * sizeof(strchar_t)), w = y)
#define OXTStrCharsMapFromNative(x, y, z) OXTUnicodeCharsMapFromNative(y, z, x)

// Modified to use foundation-unicode
#define OXTStrCharFoldSimple(x) OXTUnicodeGetCharacterProperty(x, kOXTUnicodePropertySimpleCaseFolding)
#define OXTStrCharsEqualExact(x, y, z, w) (OXTUnicodeCompare(x, y, z, w, kOXTUnicodeCompareOptionExact) == 0)
#define OXTStrCharsEqualCaseless(x, y, z, w) (OXTUnicodeCompare(x, y, z, w, kOXTUnicodeCompareOptionCaseless) == 0)
#define OXTStrCharsEqualNonliteral(x, y, z, w) (OXTUnicodeCompare(x, y, z, w, kOXTUnicodeCompareOptionNormalised) == 0)
#define OXTStrCharsEqualFolded(x, y, z, w) (OXTUnicodeCompare(x, y, z, w, kOXTUnicodeCompareOptionFolded) == 0)
#define OXTStrCharsCompareExact(x, y, z, w) OXTUnicodeCompare(x, y, z, w, kOXTUnicodeCompareOptionExact)
#define OXTStrCharsCompareCaseless(x, y, z, w) OXTUnicodeCompare(x, y, z, w, kOXTUnicodeCompareOptionCaseless)
#define OXTStrCharsCompareNonliteral(x, y, z, w) OXTUnicodeCompare(x, y, z, w, kOXTUnicodeCompareOptionNormalised)
#define OXTStrCharsCompareFolded(x, y, z, w) OXTUnicodeCompare(x, y, z, w, kOXTUnicodeCompareOptionFolded)
#define OXTStrCharsBeginsWithExact(x, y, z, w) OXTUnicodeBeginsWith(x, y, z, w, kOXTUnicodeCompareOptionExact)
#define OXTStrCharsBeginsWithCaseless(x, y, z, w) OXTUnicodeBeginsWith(x, y, z, w, kOXTUnicodeCompareOptionCaseless)
#define OXTStrCharsBeginsWithNonliteral(x, y, z, w) OXTUnicodeBeginsWith(x, y, z, w, kOXTUnicodeCompareOptionNormalised)
#define OXTStrCharsBeginsWithFolded(x, y, z, w) OXTUnicodeBeginsWith(x, y, z, w, kOXTUnicodeCompareOptionFolded)
#define OXTStrCharsEndsWithExact(x, y, z, w) OXTUnicodeEndsWith(x, y, z, w, kOXTUnicodeCompareOptionExact)
#define OXTStrCharsEndsWithCaseless(x, y, z, w) OXTUnicodeEndsWith(x, y, z, w, kOXTUnicodeCompareOptionCaseless)
#define OXTStrCharsEndsWithNonliteral(x, y, z, w) OXTUnicodeEndsWith(x, y, z, w, kOXTUnicodeCompareOptionNormalised)
#define OXTStrCharsEndsWithFolded(x, y, z, w) OXTUnicodeEndsWith(x, y, z, w, kOXTUnicodeCompareOptionFolded)
#define OXTStrCharsContainsExact(x, y, z, w) OXTUnicodeContains(x, y, z, w, kOXTUnicodeCompareOptionExact)
#define OXTStrCharsContainsCaseless(x, y, z, w) OXTUnicodeContains(x, y, z, w, kOXTUnicodeCompareOptionCaseless)
#define OXTStrCharsContainsNonliteral(x, y, z, w) OXTUnicodeContains(x, y, z, w, kOXTUnicodeCompareOptionNormalised)
#define OXTStrCharsContainsFolded(x, y, z, w) OXTUnicodeContains(x, y, z, w, kOXTUnicodeCompareOptionFolded)
#define OXTStrCharsFirstIndexOfExact(x, y, z, w, r) OXTUnicodeFirstIndexOf(x, y, z, w, kOXTUnicodeCompareOptionExact, r)
#define OXTStrCharsFirstIndexOfCaseless(x, y, z, w, r) OXTUnicodeFirstIndexOf(x, y, z, w, kOXTUnicodeCompareOptionCaseless, r)
#define OXTStrCharsFirstIndexOfNonliteral(x, y, z, w, r) OXTUnicodeFirstIndexOf(x, y, z, w, kOXTUnicodeCompareOptionNormalised, r)
#define OXTStrCharsFirstIndexOfFolded(x, y, z, w, r) OXTUnicodeFirstIndexOf(x, y, z, w, kOXTUnicodeCompareOptionFolded, r)
#define OXTStrCharsLastIndexOfExact(x, y, z, w, r) OXTUnicodeLastIndexOf(x, y, z, w, kOXTUnicodeCompareOptionExact, r)
#define OXTStrCharsLastIndexOfCaseless(x, y, z, w, r) OXTUnicodeLastIndexOf(x, y, z, w, kOXTUnicodeCompareOptionCaseless, r)
#define OXTStrCharsLastIndexOfNonliteral(x, y, z, w, r) OXTUnicodeLastIndexOf(x, y, z, w, kOXTUnicodeCompareOptionNormalised, r)
#define OXTStrCharsLastIndexOfFolded(x, y, z, w, r) OXTUnicodeLastIndexOf(x, y, z, w, kOXTUnicodeCompareOptionFolded, r)
#define OXTStrCharsFirstIndexOfCharExact(x, y, z, r) OXTUnicodeFirstIndexOfChar(x, y, z, kOXTUnicodeCompareOptionExact, r)
#define OXTStrCharsFirstIndexOfCharCaseless(x, y, z, r) OXTUnicodeFirstIndexOfChar(x, y, z, kOXTUnicodeCompareOptionCaseless, r)
#define OXTStrCharsFirstIndexOfCharNonliteral(x, y, z, r) OXTUnicodeFirstIndexOfChar(x, y, z, kOXTUnicodeCompareOptionNormalised, r)
#define OXTStrCharsFirstIndexOfCharFolded(x, y, z, r) OXTUnicodeFirstIndexOfChar(x, y, z, kOXTUnicodeCompareOptionFolded, r)
#define OXTStrCharsLastIndexOfCharExact(x, y, z, r) OXTUnicodeLastIndexOfChar(x, y, z, kOXTUnicodeCompareOptionExact, r)
#define OXTStrCharsLastIndexOfCharCaseless(x, y, z, r) OXTUnicodeLastIndexOfChar(x, y, z, kOXTUnicodeCompareOptionCaseless, r)
#define OXTStrCharsLastIndexOfCharNonliteral(x, y, z, r) OXTUnicodeLastIndexOfChar(x, y, z, kOXTUnicodeCompareOptionNormalised, r)
#define OXTStrCharsLastIndexOfCharFolded(x, y, z, r) OXTUnicodeLastIndexOfChar(x, y, z, kOXTUnicodeCompareOptionFolded, r)
#define OXTStrCharsFindExact(x, y, z, w, r) OXTUnicodeFind(x, y, z, w, kOXTUnicodeCompareOptionExact, r)
#define OXTStrCharsFindCaseless(x, y, z, w, r) OXTUnicodeFind(x, y, z, w, kOXTUnicodeCompareOptionCaseless, r)
#define OXTStrCharsFindNonliteral(x, y, z, w, r) OXTUnicodeFind(x, y, z, w, kOXTUnicodeCompareOptionNormalised, r)
#define OXTStrCharsFindFolded(x, y, z, w, r) OXTUnicodeFind(x, y, z, w, kOXTUnicodeCompareOptionFolded, r)
#define OXTStrCharsHashExact(x, y) OXTUnicodeHash(x, y, kOXTUnicodeCompareOptionExact)
#define OXTStrCharsHashCaseless(x, y) OXTUnicodeHash(x, y, kOXTUnicodeCompareOptionCaseless)
#define OXTStrCharsHashNonliteral(x, y) OXTUnicodeHash(x, y, kOXTUnicodeCompareOptionNormalised)
#define OXTStrCharsHashFolded(x, y) OXTUnicodeHash(x, y, kOXTUnicodeCompareOptionFolded)

// OXT-Beyond: What a string knows besides its characters. It has room for one of
//   the two.
union __OXTStringKnowledge
{
    // Its number, if it has kOXTStringFlagHasNumber.
    double number;
    
    // Of one that has not, and has two bytes for a character: how many of the
    // places between two units, from the first on and from the last one back, are
    // known to be the end of a char. (See foundation-string.cpp, "The chars of a
    // string". Nothing is known at first, and that is what 0 says.)
    struct
    {
        uindex_t known_at_start;
        uindex_t known_at_end;
    };
};

struct __OXTString: public __OXTValue
{
    union
    {
        OXTStringRef string;
        struct
        {
#ifdef __32_BIT__
            uindex_t char_count;
            union
            {
                unichar_t *chars;
                char_t *native_chars;
            };
            __OXTStringKnowledge knowledge;
            uindex_t capacity;
            /* The padding is here to ensure the size of the struct is 32-bytes
             * on all platforms. This ensures consistency between Win and UNIX
             * ABIs which have slightly different rules concerning double
             * alignment. */
            uint32_t __padding;
#else
            uindex_t char_count;
            uindex_t capacity;
            union
            {
                unichar_t *chars;
                char_t *native_chars;
            };
            __OXTStringKnowledge knowledge;
#endif
        };
    };
};

//////////

enum
{
    // The data are mutable
    kOXTDataFlagIsMutable = 1 << 0,
    // The data are indirect (i.e. contents is within another immutable data ref).
    kOXTDataFlagIsIndirect = 1 << 1,
    // OXT-Beyond: The block has become too small twice, as
    // kOXTStringFlagIsGrowing.
    kOXTDataFlagIsGrowing = 1 << 2,
};

// AL-2014-11-12: [[ Bug 13987 ]] Implement copy on write for OXTDataRef
struct __OXTData: public __OXTValue
{
    union
    {
        OXTDataRef contents;
        struct
        {
            uindex_t byte_count;
            uindex_t capacity;
            byte_t *bytes;
        };
    };
};

//////////

struct __OXTName: public __OXTValue
{
#ifdef __32_BIT__
    __OXTName *next;
    __OXTName *key;
    OXTStringRef string;
    hash_t hash;
#else
	uintptr_t next;
	uintptr_t key;
	OXTStringRef string;
#endif
};

//////////

enum
{
	// The first 6 bits of the flags hold the capacity index.
	kOXTArrayFlagCapacityIndexMask = (1 << 6) - 1,
	// If set then the array is mutable.
	kOXTArrayFlagIsMutable = 1 << 6,
	// If set then the array is indirect (i.e. contents is within another
	// immutable array).
	kOXTArrayFlagIsIndirect = 1 << 7,
	// OXT-Beyond: the array's kind mark (OXTArrayKindMark), at most one of
	// the two: made a sequence or a dictionary by script ("[...]", "{...}",
	// "as a sequence"), or by the engine from an LCB List. Nothing that
	// compares, hashes or saves an array reads them, so that an array with
	// a mark is, to all of that, the array it was without one. An indirect
	// array and its contents always carry the same mark.
	kOXTArrayFlagIsMarkedSequence = 1 << 8,
	kOXTArrayFlagIsMarkedDictionary = 1 << 9,
	kOXTArrayFlagKindMarkMask = kOXTArrayFlagIsMarkedSequence | kOXTArrayFlagIsMarkedDictionary,
};

struct __OXTArrayKeyValue
{
	OXTNameRef key;
	uintptr_t value;
};

struct __OXTArray: public __OXTValue
{
	union
	{
		OXTArrayRef contents;
		struct
		{
			__OXTArrayKeyValue *key_values;
			uindex_t key_value_count;
			// OXT-Beyond: no key is further than this many slots from the one
			// that its hash gives, counted from one (__OXTArrayNoteKeyAt)
			uindex_t furthest_key;
		};
	};
};

//////////

enum
{
	kOXTListFlagIsMutable = 1 << 0,
};

struct __OXTList: public __OXTValue
{
	OXTStringRef delimiter;
	OXTStringRef buffer;
};

////////

enum
{
	kOXTSetFlagIsMutable = 1 << 0,
};

struct __OXTSet: public __OXTValue
{
	uindex_t *limbs;
	uindex_t limb_count;
};

//////////

enum
{
	// If set then the list is mutable.
	kOXTProperListFlagIsMutable = 1 << 0,
    // If set then the list is indirect (i.e. contents is within another
	// immutable list).
	kOXTProperListFlagIsIndirect = 1 << 1,
};

struct __OXTProperList: public __OXTValue
{
	union
	{
		OXTProperListRef contents;
        struct
        {
            OXTValueRef *list;
            uindex_t length;
        };
	};
};

////////

enum
{
    // The data are mutable
    kOXTRecordFlagIsMutable = 1,
};

struct __OXTRecord: public __OXTValue
{
    OXTTypeInfoRef typeinfo;
    OXTValueRef *fields;
};

////////

struct OXTErrorFrame
{
    OXTErrorFrame *caller;
    OXTValueRef target;
    uindex_t row;
    uindex_t column;
};

struct __OXTError: public __OXTValue
{
    OXTTypeInfoRef typeinfo;
    OXTStringRef message;
    OXTArrayRef info;
    OXTErrorFrame *backtrace;
};

////////

struct __OXTCustomValue: public __OXTValue
{
    OXTTypeInfoRef typeinfo;
};

////////

struct __OXTForeignValue: public __OXTValue
{
    union
    {
        OXTTypeInfoRef typeinfo;
        uint64_t _dummy;
    };
};

////////

#ifdef __HAS_MULTIPLE_ABIS__
struct __OXTHandlerClosureWithAbi
{
	__OXTHandlerClosureWithAbi *next;
	int abi;
	void *closure;
	void *function_ptr;
};
#endif

struct __OXTHandler: public __OXTValue
{
    OXTTypeInfoRef typeinfo;
    const OXTHandlerCallbacks *callbacks;
	/* We store the closure with default ABI in the value. */
    void *closure;
    void *function_ptr;
#ifdef __HAS_MULTIPLE_ABIS__
	/* All closures with non-default ABIs are stored in a linked list. */
	__OXTHandlerClosureWithAbi *other_closures;
#endif
    char context[1];
};

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: The blocks of texts and of binary data that something is added
// to (foundation-core.cpp).
//
// The 'capacity' of a string or of data is the number of elements that fit in
// its block, for a string without the NUL after them. It is 0 for a block
// that was made for just what it holds, and that nothing was added to since.

// Gives a block that has become too small a size at which p_needed elements of
// p_size bytes fit, p_added of them new, and returns the number that fit in
// r_count.
//
// The block gets what is needed, rounded up to a multiple of 64. When it is
// one that is added to again and again (p_is_growing: it has become too small
// twice before), it gets an eighth more, for what comes next: Windows and
// macOS copy a large block whole to make it larger. A text that grew by 64
// characters at a time was so copied with nearly every piece that was put
// after it, and 1,024 pieces of 32 KB took 3 seconds. With the eighth, all
// the copying together is at most nine times the size of the text, however
// small the pieces are.
//
// A piece that is larger than the eighth gets what it needs only: it is worth
// a copy of its own. And where there is no memory for the eighth, the block
// gets the size without it, so that what could be put together before still
// can be.
bool __OXTMemoryGrow(void*& x_block, size_t p_size, uindex_t p_needed, uindex_t p_added, bool p_is_growing, uindex_t& r_count);

template<typename T>
inline bool __OXTMemoryGrow(T*& x_block, uindex_t p_needed, uindex_t p_added, bool p_is_growing, uindex_t& r_count)
{
	void *t_block = x_block;
	if (!__OXTMemoryGrow(t_block, sizeof(T), p_needed, p_added, p_is_growing, r_count))
		return false;
	x_block = static_cast<T *>(t_block);
	return true;
}

// Makes the block for p_char_count characters and the NUL behind them, filled with zeros. A text
// has one character less than an uindex_t can say, so that there is a number for both together.
template<typename CharType>
inline bool __OXTStringNewChars(uindex_t p_char_count, CharType*& r_chars)
{
	if (p_char_count == UINDEX_MAX)
		return OXTErrorThrowOutOfMemory();
	return OXTMemoryNewArray(p_char_count + 1, r_chars);
}

// Returns true when an immutable copy that takes a block over leaves it the
// room it has: that of a long text (16,384 characters or more) which is being
// added to. A script that looks at the text between two additions (if tList is
// not empty then put return after tList) makes such a copy each time, and so
// does one that adds to an array's element; with the block cut to size there,
// the next addition had to copy it to have room again. All other copies are
// cut to size.
bool __OXTMemoryKeepsRoom(uindex_t p_count, uindex_t p_capacity);

// The first and the last of libfoundation's parts: what it keeps for when there is no
// memory left
bool __OXTMemoryInitialize(void);
void __OXTMemoryFinalize(void);

////////////////////////////////////////////////////////////////////////////////

extern const uindex_t __kOXTValueHashTableSizes[];
extern const uindex_t __kOXTValueHashTableCapacities[];

bool __OXTValueCreate(OXTValueTypeCode type_code, size_t size, __OXTValue*& r_value);

void __OXTValueDestroy(__OXTValue *value);

// OXT-Beyond: Values that something is still to be done with, and that it holds none of.
class __OXTWaitingValues
{
public:
	~__OXTWaitingValues(void)
	{
		free(m_values);
	}

	// False with no memory for one more
	bool Add(__OXTValue *value);

	__OXTValue *RemoveLast(void)
	{
		return m_values[--m_count];
	}

	uindex_t GetCount(void) const
	{
		return m_count;
	}
	__OXTValue *operator[](uindex_t p_index) const
	{
		return m_values[p_index];
	}

private:
	__OXTValue **m_values = nullptr;
	uindex_t m_count = 0;
	uindex_t m_room = 0;
};

// OXT-Beyond: What an array or a list lets go of when it is destroyed. One that is in it,
// and goes with it, is destroyed at once, unless as many are being destroyed in each other
// already as kMostNested: then it waits until those are gone. (Each took a part of the
// stack, and arrays that a script puts into each other can be more than fit on it.)
class __OXTNestedValues
{
public:
	void Release(OXTValueRef value);

	// Destroy those that wait, and what goes with them
	void Finish(void);

private:
	static const uindex_t kMostNested = 64;

	uindex_t m_nested = 0;
	__OXTWaitingValues m_waiting;
};

// The same for one that is in an array or a list. (The other makes its own.)
void __OXTValueDestroy(__OXTValue *value, __OXTNestedValues *x_nested);

bool __OXTValueImmutableCopy(__OXTValue *value, bool release, __OXTValue*& r_new_value);

// OXT-Beyond: What is in an array or a list that becomes immutable, and has to be immutable
// before. The arrays and lists in it wait, and so do those in them, until all that is in any
// of them is: then they are made immutable one after the other. (Each did that with those in
// it, in a call in the call before, and with very many in each other there was no more room
// on the stack.)
class __OXTMutableValues
{
public:
	// Make the value that an array or a list has at x_value immutable, or let it wait
	inline bool Add(__OXTValue*& x_value);

	// Make those that wait immutable
	bool Finish(void);

private:
	__OXTWaitingValues m_waiting;
};

inline OXTValueTypeCode __OXTValueGetTypeCode(__OXTValue *self)
{
	return (self -> flags >> 28);
}

inline bool __OXTMutableValues::Add(__OXTValue*& x_value)
{
	__OXTValue *t_value = x_value;

	bool t_waits = false;
	switch (__OXTValueGetTypeCode(t_value))
	{
		case kOXTValueTypeCodeArray:
			t_waits = (t_value -> flags & (kOXTArrayFlagIsMutable | kOXTArrayFlagIsIndirect)) == kOXTArrayFlagIsMutable;
			break;
		case kOXTValueTypeCodeProperList:
			t_waits = (t_value -> flags & (kOXTProperListFlagIsMutable | kOXTProperListFlagIsIndirect)) == kOXTProperListFlagIsMutable;
			break;
		default:
			break;
	}

	// (When something else holds it too, there is a copy for that. Nothing in a script makes
	// such an array or list.)
	if (t_waits && t_value -> references == 1)
		return m_waiting . Add(t_value) || OXTErrorThrowOutOfMemory();

	return __OXTValueImmutableCopy(t_value, true, x_value);
}

template<class T> inline bool __OXTValueCreate(OXTValueTypeCode p_type_code, T*& r_value)
{
	__OXTValue *t_value;
	if (__OXTValueCreate(p_type_code, sizeof(T), t_value))
		return r_value = (T *)t_value, true;
	return false;
}

/* Allocate a value ref structure that has enough space to hold an
 * instance of ValueType, possibly with some extra space tacked on the
 * end. */
template <typename ValueType>
inline bool __OXTValueCreateExtended(OXTValueTypeCode p_type_code,
                                    size_t p_extra_space,
                                    ValueType*& r_value)
{
    __OXTValue* t_new = nullptr;
    if (__OXTValueCreate(p_type_code, sizeof(ValueType) + p_extra_space, t_new))
        return r_value = static_cast<ValueType*>(t_new), r_value != nullptr;
    return false;
}

//////////

bool __OXTUnicodeInitialize();
void __OXTUnicodeFinalize();

bool __OXTLocaleInitialize();
void __OXTLocaleFinalize();

bool __OXTValueInitialize(void);
void __OXTValueFinalize(void);

// Writes a line of a debug build's log (foundation-debug-posix.cpp and the other systems')
void __OXTLogString(const char *p_file, uint32_t p_line, OXTStringRef p_message);

// What the strings of the system need (system-string-linux.cpp, system-string-w32.cpp, system-string-utf8.cpp)
bool __OXTSystemStringInitialize(void);
void __OXTSystemStringFinalize(void);

bool __OXTStringInitialize(void);
void __OXTStringFinalize(void);
void __OXTStringDestroy(__OXTString *string);
hash_t __OXTStringHash(__OXTString *string);
bool __OXTStringIsEqualTo(__OXTString *string, __OXTString *other_string);
bool __OXTStringCopyDescription(__OXTString *string, OXTStringRef& r_string);
bool __OXTStringImmutableCopy(__OXTString *string, bool release, __OXTString*& r_immutable_value);

bool __OXTNameInitialize(void);
void __OXTNameFinalize(void);
void __OXTNameDestroy(__OXTName *name);
hash_t __OXTNameHash(__OXTName *name);
bool __OXTNameCopyDescription(__OXTName *name, OXTStringRef& r_string);

bool __OXTNumberInitialize(void);
void __OXTNumberFinalize(void);
hash_t __OXTNumberHash(__OXTNumber *number);
bool __OXTNumberIsEqualTo(__OXTNumber *number, __OXTNumber *other_number);
bool __OXTNumberCopyDescription(__OXTNumber *number, OXTStringRef& r_string);

bool __OXTArrayInitialize(void);
void __OXTArrayFinalize(void);
void __OXTArrayDestroy(__OXTArray *array, __OXTNestedValues& x_nested);
bool __OXTArrayMakeContentsImmutable(__OXTArray *array, __OXTMutableValues& x_mutable);
hash_t __OXTArrayHash(__OXTArray *array);
bool __OXTArrayIsEqualTo(__OXTArray *array, __OXTArray *other_array);
bool __OXTArrayCopyDescription(__OXTArray *array, OXTStringRef& r_string);
bool __OXTArrayImmutableCopy(__OXTArray *array, bool release, __OXTArray*& r_immutable_value);

bool __OXTListInitialize(void);
void __OXTListFinalize(void);
void __OXTListDestroy(__OXTList *list);
hash_t __OXTListHash(__OXTList *list);
bool __OXTListIsEqualTo(__OXTList *list, __OXTList *other_list);
bool __OXTListCopyDescription(__OXTList *list, OXTStringRef& r_string);
bool __OXTListImmutableCopy(__OXTList *list, bool release, __OXTList*& r_immutable_value);

bool __OXTSetInitialize(void);
void __OXTSetFinalize(void);
void __OXTSetDestroy(__OXTSet *set);
hash_t __OXTSetHash(__OXTSet *set);
bool __OXTSetIsEqualTo(__OXTSet *set, __OXTSet *other_set);
bool __OXTSetCopyDescription(__OXTSet *set, OXTStringRef& r_string);
bool __OXTSetImmutableCopy(__OXTSet *set, bool release, __OXTSet*& r_immutable_value);

bool __OXTDataInitialize(void);
void __OXTDataFinalize(void);
void __OXTDataDestroy(__OXTData *data);
hash_t __OXTDataHash(__OXTData *self);
bool __OXTDataIsEqualTo(__OXTData *self, __OXTData *p_other_data);
bool __OXTDataCopyDescription(__OXTData *self, OXTStringRef &r_description);
bool __OXTDataImmutableCopy(__OXTData *self, bool p_release, __OXTData *&r_immutable_value);

bool __OXTProperListInitialize(void);
void __OXTProperListFinalize(void);
void __OXTProperListDestroy(__OXTProperList *list, __OXTNestedValues& x_nested);
bool __OXTProperListMakeContentsImmutable(__OXTProperList *list, __OXTMutableValues& x_mutable);
hash_t __OXTProperListHash(__OXTProperList *list);
bool __OXTProperListIsEqualTo(__OXTProperList *list, __OXTProperList *other_list);
bool __OXTProperListCopyDescription(__OXTProperList *list, OXTStringRef& r_string);
bool __OXTProperListImmutableCopy(__OXTProperList *list, bool release, __OXTProperList*& r_immutable_value);

bool __OXTRecordInitialize(void);
void __OXTRecordFinalize(void);
void __OXTRecordDestroy(__OXTRecord *data);
hash_t __OXTRecordHash(__OXTRecord *self);
bool __OXTRecordIsEqualTo(__OXTRecord *self, __OXTRecord *p_other_data);
bool __OXTRecordCopyDescription(__OXTRecord *self, OXTStringRef &r_description);
bool __OXTRecordImmutableCopy(__OXTRecord *self, bool p_release, __OXTRecord *&r_immutable_value);

bool __OXTErrorInitialize();
void __OXTErrorFinalize();
void __OXTErrorDestroy(__OXTError *error);
hash_t __OXTErrorHash(__OXTError *error);
bool __OXTErrorIsEqualTo(__OXTError *error, __OXTError *other_error);
bool __OXTErrorCopyDescription(__OXTError *error, OXTStringRef& r_string);

bool __OXTTypeInfoInitialize(void);
void __OXTTypeInfoFinalize(void);
void __OXTTypeInfoDestroy(__OXTTypeInfo *self);
hash_t __OXTTypeInfoHash(__OXTTypeInfo *self);
bool __OXTTypeInfoIsEqualTo(__OXTTypeInfo *self, __OXTTypeInfo *other_self);
bool __OXTTypeInfoCopyDescription(__OXTTypeInfo *self, OXTStringRef& r_description);
OXTTypeInfoRef __OXTTypeInfoResolve(__OXTTypeInfo *self);

uindex_t __OXTRecordTypeInfoGetFieldCount (__OXTTypeInfo *self);

bool __OXTForeignValueInitialize(void);
void __OXTForeignValueFinalize(void);
void __OXTForeignValueDestroy(__OXTForeignValue *self);
hash_t __OXTForeignValueHash(__OXTForeignValue *self);
bool __OXTForeignValueIsEqualTo(__OXTForeignValue *self, __OXTForeignValue *other_self);
bool __OXTForeignValueCopyDescription(__OXTForeignValue *self, OXTStringRef& r_description);

void __OXTHandlerDestroy(__OXTHandler *self);
hash_t __OXTHandlerHash(__OXTHandler *self);
bool __OXTHandlerIsEqualTo(__OXTHandler *self, __OXTHandler *other_self);
bool __OXTHandlerCopyDescription(__OXTHandler *self, OXTStringRef& r_description);

bool __OXTStreamInitialize(void);
void __OXTStreamFinalize(void);

bool __OXTJavaInitialize(void);
void __OXTJavaFinalize(void);

bool __OXTObjcInitialize(void);
void __OXTObjcFinalize(void);

/* Default implementations of each of the function members of struct &
 * OXTValueCustomCallbacks */
OXTTypeInfoRef __OXTCustomValueResolveTypeInfo(__OXTValue *p_value);
bool __OXTCustomCopyDescription (OXTValueRef self, OXTStringRef & r_desc);

void __OXTCustomDefaultDestroy(OXTValueRef);
bool __OXTCustomDefaultCopy(OXTValueRef, bool, OXTValueRef &);
bool __OXTCustomDefaultEqual(OXTValueRef, OXTValueRef);
hash_t __OXTCustomDefaultHash(OXTValueRef);
bool __OXTCustomDefaultDescribe(OXTValueRef, OXTStringRef &);
bool __OXTCustomDefaultIsMutable(OXTValueRef);
bool __OXTCustomDefaultMutableCopy(OXTValueRef, bool, OXTValueRef &);

////////////////////////////////////////////////////////////////////////////////

// Fold the given native char for caseless comparison.
char_t OXTNativeCharFold(char_t c);

// Lowercase the given char
char_t OXTNativeCharLowercase(char_t c);

// Uppercase the given char
char_t OXTNativeCharUppercase(char_t c);

// Format the given string - the return string is NUL formatted.
bool OXTNativeCharsFormatV(char_t*& r_string, uindex_t& r_size, const char *format, va_list args);

//////////

bool OXTUnicodeCharsMapToNative(const unichar_t *uchars, uindex_t uchar_count, char_t *nchars, uindex_t& r_nchar_count, char_t invalid);
void OXTUnicodeCharsMapFromNative(const char_t *chars, uindex_t char_count, unichar_t *uchars);

size_t OXTUnicodeCharsMapToUTF8(const unichar_t *wchars, size_t wchar_count, byte_t *utf8bytes, size_t utf8byte_count);
size_t OXTUnicodeCharsMapFromUTF8(const byte_t *utf8bytes, size_t utf8byte_count, unichar_t *wchars, size_t wchar_count);

bool OXTUnicodeCharMapToNative(unichar_t uchar, char_t& r_nchar);
char_t OXTUnicodeCharMapToNativeLossy(unichar_t nchar);
unichar_t OXTUnicodeCharMapFromNative(char_t nchar);

////////////////////////////////////////////////////////////////////////////////
// INTERNAL OXTVALUE TYPE ASSERTIONS
//

inline void
__OXTAssertResolvedTypeInfo(OXTTypeInfoRef x, bool (*p)(OXTTypeInfoRef))
{
	OXTResolvedTypeInfo r;
	OXTAssert(OXTTypeInfoResolve(x, r) && p(r.type));
}

#define __OXTAssertValueType(x,T) OXTAssert(OXTValueGetTypeCode(x) == kOXTValueTypeCode##T)

// A valid ValueRef must have references > 0 and flags != -1
#define __OXTAssertIsValue(x)    OXTAssert(((__OXTValue *)x) -> flags != UINT32_MAX && ((__OXTValue *)x) -> references > 0);

#define __OXTAssertIsNumber(x)   __OXTAssertValueType(x,Number)
#define __OXTAssertIsName(x)     __OXTAssertValueType(x,Name)
#define __OXTAssertIsString(x)   __OXTAssertValueType(x,String)
#define __OXTAssertIsData(x)     __OXTAssertValueType(x,Data)
#define __OXTAssertIsArray(x)    __OXTAssertValueType(x,Array)
#define __OXTAssertIsList(x)     __OXTAssertValueType(x,List)
#define __OXTAssertIsSet(x)      __OXTAssertValueType(x,Set)
#define __OXTAssertIsTypeInfo(x) __OXTAssertValueType(x,TypeInfo)
#define __OXTAssertIsError(x)    __OXTAssertValueType(x,Error)
#define __OXTAssertIsRecord(x)   __OXTAssertValueType(x,Record)
#define __OXTAssertIsHandler(x)  __OXTAssertValueType(x,Handler)
#define __OXTAssertIsProperList(x) __OXTAssertValueType(x,ProperList)

#define __OXTAssertIsLocale(x)   OXTAssert(nil != (x)) /* FIXME */

#define __OXTAssertIsMutableString(x) OXTAssert(OXTStringIsMutable(x))
#define __OXTAssertIsMutableData(x)   OXTAssert(OXTDataIsMutable(x))

#define __OXTAssertIsErrorTypeInfo(x) __OXTAssertResolvedTypeInfo(x, OXTTypeInfoIsError)
#define __OXTAssertIsForeignTypeInfo(x) __OXTAssertResolvedTypeInfo(x, OXTTypeInfoIsForeign)

////////////////////////////////////////////////////////////////////////////////
// ALGORITHM TEMPLATES
//

/* Efficiently reverse the order of elements in an array, in-place.
 * The algorithm works from the middle of the array outwards, swapping
 * the elements at each end.  The ElementType must be swappable,
 * either by being trivially copyable or by implementing a
 * std::swap()-compatible swap operation that can be found by ADL. */
/* TODO[C++11] Obsolete this macro by using std::reverse from
 * <algorithm>.  Would require OXTSpan to support STL iteration. */
template <typename ElementType, typename IndexType>
inline void OXTInplaceReverse(ElementType* x_elements, IndexType p_num_elements)
{
    using std::swap;
    OXTAssert(x_elements != nullptr || p_num_elements == 0);
    for (auto t_count = p_num_elements/2; t_count > 0; --t_count)
        swap(x_elements[t_count - 1],
             x_elements[p_num_elements - t_count]);
}

////////////////////////////////////////////////////////////////////////////////

#endif
