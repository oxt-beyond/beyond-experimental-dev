/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */



// Pickles: how records in memory are written to a stream and read from one,
// which is how a compiled extension (.lcm) is kept. What is read may be a file
// that is damaged, or none of ours.

#include "gtest/gtest.h"

#include "foundation.h"
#include "foundation-auto.h"

#include "random_numbers.h"

#include <climits>
#include <vector>

////////////////////////////////////////////////////////////////////////////////

struct PickledPart
{
	MCNameRef name;
	uindex_t *numbers;
	uindex_t number_count;
};

enum PickledShapeKind
{
	kPickledShapeKindText,
	kPickledShapeKindParts,

	kPickledShapeKind__Last,
};

struct PickledShape
{
	PickledShapeKind kind;
};

struct PickledText: public PickledShape
{
	MCStringRef text;
};

struct PickledParts: public PickledShape
{
	PickledPart *parts;
	uindex_t part_count;
};

struct PickledRecord
{
	uindex_t index;
	PickledShapeKind kind;
	MCValueRef value;
	MCStringRef string;
	MCNameRef name;
	MCTypeInfoRef type;
	uint8_t *bytes;
	uindex_t byte_count;
	uindex_t *numbers;
	uindex_t number_count;
	MCValueRef *values;
	uindex_t value_count;
	MCNameRef *names;
	uindex_t name_count;
	MCTypeInfoRef *types;
	uindex_t type_count;
	PickledPart *parts;
	uindex_t part_count;
	PickledShape **shapes;
	uindex_t shape_count;
};

MC_PICKLE_BEGIN_RECORD(PickledPart)
	MC_PICKLE_NAMEREF(name)
	MC_PICKLE_ARRAY_OF_UINDEX(numbers, number_count)
MC_PICKLE_END_RECORD()

MC_PICKLE_BEGIN_RECORD(PickledText)
	MC_PICKLE_STRINGREF(text)
MC_PICKLE_END_RECORD()

MC_PICKLE_BEGIN_RECORD(PickledParts)
	MC_PICKLE_ARRAY_OF_RECORD(PickledPart, parts, part_count)
MC_PICKLE_END_RECORD()

MC_PICKLE_BEGIN_VARIANT(PickledShape, kind)
	MC_PICKLE_VARIANT_CASE(kPickledShapeKindText, PickledText)
	MC_PICKLE_VARIANT_CASE(kPickledShapeKindParts, PickledParts)
MC_PICKLE_END_VARIANT()

MC_PICKLE_BEGIN_RECORD(PickledRecord)
	MC_PICKLE_UINDEX(index)
	MC_PICKLE_INTENUM(PickledShapeKind, kind)
	MC_PICKLE_VALUEREF(value)
	MC_PICKLE_STRINGREF(string)
	MC_PICKLE_NAMEREF(name)
	MC_PICKLE_TYPEINFOREF(type)
	MC_PICKLE_ARRAY_OF_BYTE(bytes, byte_count)
	MC_PICKLE_ARRAY_OF_UINDEX(numbers, number_count)
	MC_PICKLE_ARRAY_OF_VALUEREF(values, value_count)
	MC_PICKLE_ARRAY_OF_NAMEREF(names, name_count)
	MC_PICKLE_ARRAY_OF_TYPEINFOREF(types, type_count)
	MC_PICKLE_ARRAY_OF_RECORD(PickledPart, parts, part_count)
	MC_PICKLE_ARRAY_OF_VARIANT(PickledShape, shapes, shape_count)
MC_PICKLE_END_RECORD()

struct PickledValue
{
	MCValueRef value;
};

MC_PICKLE_BEGIN_RECORD(PickledValue)
	MC_PICKLE_VALUEREF(value)
MC_PICKLE_END_RECORD()

struct PickledType
{
	MCTypeInfoRef type;
};

MC_PICKLE_BEGIN_RECORD(PickledType)
	MC_PICKLE_TYPEINFOREF(type)
MC_PICKLE_END_RECORD()

////////////////////////////////////////////////////////////////////////////////

typedef std::vector<uint8_t> Bytes;

static bool Write(MCPickleRecordInfo *p_info, void *p_record, Bytes& r_bytes)
{
	MCAutoValueRefBase<MCStreamRef> t_stream;
	void *t_buffer = nullptr;
	size_t t_size = 0;
	EXPECT_TRUE(MCMemoryOutputStreamCreate(&t_stream));
	bool t_written = MCPickleWrite(*t_stream, p_info, p_record);
	EXPECT_TRUE(MCMemoryOutputStreamFinish(*t_stream, t_buffer, t_size));
	r_bytes.assign(static_cast<uint8_t *>(t_buffer), static_cast<uint8_t *>(t_buffer) + t_size);
	MCMemoryDeallocate(t_buffer);
	return t_written;
}

// Whether the whole of the bytes makes such a record
static bool Read(MCPickleRecordInfo *p_info, const Bytes& p_bytes, void *r_record)
{
	MCAutoValueRefBase<MCStreamRef> t_stream;
	EXPECT_TRUE(MCMemoryInputStreamCreate(p_bytes.data(), p_bytes.size(), &t_stream));
	return MCPickleRead(*t_stream, p_info, r_record);
}

static Bytes WrittenValue(MCValueRef p_value)
{
	PickledValue t_record = { p_value };
	Bytes t_bytes;
	EXPECT_TRUE(Write(kPickledValuePickleInfo, &t_record, t_bytes));
	return t_bytes;
}

// What the bytes are read as, or nil
static MCValueRef ReadValue(const Bytes& p_bytes)
{
	PickledValue t_record = { nullptr };
	if (!Read(kPickledValuePickleInfo, p_bytes, &t_record))
	{
		EXPECT_EQ(t_record.value, nullptr);
		MCErrorReset();
		return nullptr;
	}
	EXPECT_NE(t_record.value, nullptr);
	return t_record.value;
}

static bool ComesBack(MCValueRef p_value)
{
	MCAutoValueRef t_read;
	&t_read = ReadValue(WrittenValue(p_value));
	return *t_read != nullptr &&
			MCValueGetTypeCode(*t_read) == MCValueGetTypeCode(p_value) &&
			MCValueIsEqualTo(*t_read, p_value);
}

////////////////////////////////////////////////////////////////////////////////

// The files that there are have to stay readable, by the engines that there are
// too: these are the bytes, not what comes back
TEST(pickle, the_bytes_of_a_value)
{
	EXPECT_EQ(WrittenValue(kMCNull), Bytes({ 0 }));
	EXPECT_EQ(WrittenValue(kMCTrue), Bytes({ 1 }));
	EXPECT_EQ(WrittenValue(kMCFalse), Bytes({ 2 }));

	static const struct { integer_t number; Bytes bytes; } kNumbers[] =
	{
		{ 0, { 3 } },
		{ 1, { 4 } },
		{ -1, { 5 } },
		{ 2, { 6, 2 } },
		{ 127, { 6, 0x7f } },
		{ 128, { 6, 0x80, 1 } },
		{ -300, { 7, 0xac, 2 } },
		{ INT32_MAX, { 6, 0xff, 0xff, 0xff, 0xff, 7 } },
		{ -INT32_MAX, { 7, 0xff, 0xff, 0xff, 0xff, 7 } },
		{ INT32_MIN, { 7, 0x80, 0x80, 0x80, 0x80, 8 } },
	};
	for (const auto& t_case : kNumbers)
	{
		MCAutoNumberRef t_number;
		ASSERT_TRUE(MCNumberCreateWithInteger(t_case.number, &t_number));
		EXPECT_EQ(WrittenValue(*t_number), t_case.bytes) << t_case.number;
		EXPECT_TRUE(ComesBack(*t_number)) << t_case.number;
	}

	static const struct { real64_t number; Bytes bytes; } kReals[] =
	{
		{ 0.0, { 8 } },
		{ 1.0, { 9 } },
		{ -1.0, { 10 } },
		{ 1.5, { 11, 0x3f, 0xf8, 0, 0, 0, 0, 0, 0 } },
	};
	for (const auto& t_case : kReals)
	{
		MCAutoNumberRef t_number;
		ASSERT_TRUE(MCNumberCreateWithReal(t_case.number, &t_number));
		EXPECT_EQ(WrittenValue(*t_number), t_case.bytes) << t_case.number;
		EXPECT_TRUE(ComesBack(*t_number)) << t_case.number;
	}

	EXPECT_EQ(WrittenValue(MCNAME("ab")), Bytes({ 12, 2, 'a', 'b' }));
	EXPECT_EQ(WrittenValue(MCSTR("ab")), Bytes({ 13, 2, 'a', 'b' }));
	EXPECT_EQ(WrittenValue(kMCEmptyString), Bytes({ 13, 0 }));

	// (texts are UTF-8: this one is an e with an accent)
	unichar_t t_accent = 0xe9;
	MCAutoStringRef t_text;
	ASSERT_TRUE(MCStringCreateWithChars(&t_accent, 1, &t_text));
	EXPECT_EQ(WrittenValue(*t_text), Bytes({ 13, 2, 0xc3, 0xa9 }));
	EXPECT_TRUE(ComesBack(*t_text));

	MCAutoDataRef t_data;
	ASSERT_TRUE(MCDataCreateWithBytes(reinterpret_cast<const byte_t *>("\x00\xff"), 2, &t_data));
	EXPECT_EQ(WrittenValue(*t_data), Bytes({ 14, 2, 0, 0xff }));
	EXPECT_TRUE(ComesBack(*t_data));
	EXPECT_TRUE(ComesBack(kMCEmptyData));

	MCAutoArrayRef t_array;
	ASSERT_TRUE(MCArrayCreateMutable(&t_array));
	ASSERT_TRUE(MCArrayStoreValue(*t_array, false, MCNAME("k"), kMCTrue));
	EXPECT_EQ(WrittenValue(*t_array), Bytes({ 15, 1, 1, 'k', 1 }));
	EXPECT_TRUE(ComesBack(*t_array));
	EXPECT_TRUE(ComesBack(kMCEmptyArray));

	MCAutoProperListRef t_list;
	ASSERT_TRUE(MCProperListCreateMutable(&t_list));
	ASSERT_TRUE(MCProperListPushElementOntoBack(*t_list, kMCNull));
	ASSERT_TRUE(MCProperListPushElementOntoBack(*t_list, kMCFalse));
	EXPECT_EQ(WrittenValue(*t_list), Bytes({ 16, 2, 0, 2 }));
	EXPECT_TRUE(ComesBack(*t_list));
	EXPECT_TRUE(ComesBack(kMCEmptyProperList));
}

////////////////////////////////////////////////////////////////////////////////

static bool TypeComesBack(MCTypeInfoRef p_type)
{
	PickledType t_written = { p_type };
	PickledType t_read = { nullptr };
	Bytes t_bytes;
	if (!Write(kPickledTypePickleInfo, &t_written, t_bytes) ||
		!Read(kPickledTypePickleInfo, t_bytes, &t_read) ||
		t_read.type == nullptr)
		return false;
	bool t_same = t_read.type == p_type;
	MCPickleRelease(kPickledTypePickleInfo, &t_read);
	EXPECT_EQ(t_read.type, nullptr);
	// and the same as a value
	return t_same && ComesBack(p_type);
}

TEST(pickle, types_come_back)
{
	MCTypeInfoRef t_simple[] =
	{
		kMCAnyTypeInfo, kMCNullTypeInfo, kMCBooleanTypeInfo, kMCNumberTypeInfo, kMCNameTypeInfo,
		kMCStringTypeInfo, kMCDataTypeInfo, kMCArrayTypeInfo, kMCProperListTypeInfo
	};
	for (size_t i = 0; i < sizeof(t_simple) / sizeof(t_simple[0]); i++)
		EXPECT_TRUE(TypeComesBack(t_simple[i])) << i;

	MCAutoTypeInfoRef t_named, t_optional, t_alias, t_handler;
	ASSERT_TRUE(MCNamedTypeInfoCreate(MCNAME("org.example.test.pickled"), &t_named));
	ASSERT_TRUE(MCOptionalTypeInfoCreate(*t_named, &t_optional));
	ASSERT_TRUE(MCAliasTypeInfoCreate(MCNAME("other"), kMCDataTypeInfo, &t_alias));
	MCHandlerTypeFieldInfo t_parameters[] =
	{
		{ kMCStringTypeInfo, kMCHandlerTypeFieldModeIn },
		{ *t_optional, kMCHandlerTypeFieldModeInOut },
	};
	ASSERT_TRUE(MCHandlerTypeInfoCreate(t_parameters, 2, kMCNullTypeInfo, &t_handler));
	EXPECT_TRUE(TypeComesBack(*t_named));
	EXPECT_TRUE(TypeComesBack(*t_optional));
	EXPECT_TRUE(TypeComesBack(*t_alias));
	EXPECT_TRUE(TypeComesBack(*t_handler));
}

// There are no bytes for the fields of these. They were written as their kind
// alone, and what was read then had no type at all.
TEST(pickle, types_that_have_no_bytes_are_refused)
{
	MCRecordTypeFieldInfo t_field = { MCNAME("one"), kMCStringTypeInfo };
	MCAutoTypeInfoRef t_record, t_optional, t_error, t_custom;
	ASSERT_TRUE(MCRecordTypeInfoCreate(&t_field, 1, &t_record));
	ASSERT_TRUE(MCOptionalTypeInfoCreate(*t_record, &t_optional));
	ASSERT_TRUE(MCErrorTypeInfoCreate(MCNAME("test"), MCSTR("text"), &t_error));
	MCValueCustomCallbacks t_callbacks = {};
	ASSERT_TRUE(MCCustomTypeInfoCreate(kMCNullTypeInfo, &t_callbacks, &t_custom));
	for (MCTypeInfoRef t_type : { *t_record, *t_optional, *t_error, *t_custom })
	{
		PickledType t_written = { t_type };
		PickledValue t_value = { t_type };
		Bytes t_bytes;
		EXPECT_FALSE(Write(kPickledTypePickleInfo, &t_written, t_bytes));
		EXPECT_FALSE(Write(kPickledValuePickleInfo, &t_value, t_bytes));
	}
	MCErrorReset();

	// a record's, an error's, what may be nothing or a record's; and no kind
	for (const Bytes& t_bytes : { Bytes({ 29 }), Bytes({ 31 }), Bytes({ 19, 29 }), Bytes({ 32 }), Bytes({ 255 }) })
	{
		PickledType t_read = { nullptr };
		EXPECT_FALSE(Read(kPickledTypePickleInfo, t_bytes, &t_read)) << unsigned(t_bytes[0]);
		EXPECT_EQ(t_read.type, nullptr);
		EXPECT_EQ(ReadValue(t_bytes), nullptr) << unsigned(t_bytes[0]);
	}
	MCErrorReset();
}

////////////////////////////////////////////////////////////////////////////////

// Makes values and records up
class Maker: public Numbers
{
public:
	explicit Maker(uint64_t p_seed) : Numbers(p_seed) {}

	void text(MCStringRef& r_text)
	{
		unichar_t t_chars[6];
		uindex_t t_count = below(7);
		for (uindex_t i = 0; i < t_count; i++)
			t_chars[i] = below(4) == 0 ? 0x3b1 + below(20) : 'a' + below(26);
		ASSERT_TRUE(MCStringCreateWithChars(t_chars, t_count, r_text));
	}

	void name(MCNameRef& r_name)
	{
		MCAutoStringRef t_text;
		text(&t_text);
		ASSERT_TRUE(MCNameCreate(*t_text, r_name));
	}

	void type(MCTypeInfoRef& r_type)
	{
		MCAutoTypeInfoRef t_base;
		MCNewAutoNameRef t_name;
		switch (below(4))
		{
		case 0:
			r_type = MCValueRetain(kMCStringTypeInfo);
			break;
		case 1:
			r_type = MCValueRetain(kMCAnyTypeInfo);
			break;
		case 2:
			type(&t_base);
			ASSERT_TRUE(MCOptionalTypeInfoCreate(*t_base, r_type));
			break;
		default:
			// (one without a name is the same as no other)
			type(&t_base);
			do
				name(&t_name);
			while (MCNameIsEmpty(*t_name));
			ASSERT_TRUE(MCAliasTypeInfoCreate(*t_name, *t_base, r_type));
			break;
		}
	}

	void value(MCValueRef& r_value, int p_depth = 3)
	{
		switch (below(p_depth == 0 ? 7 : 9))
		{
		case 0:
			r_value = MCValueRetain(below(2) == 0 ? static_cast<MCValueRef>(kMCNull) : kMCTrue);
			break;
		case 1:
			ASSERT_TRUE(MCNumberCreateWithInteger(integer_t(below(UINT32_MAX) >> below(32)), reinterpret_cast<MCNumberRef&>(r_value)));
			break;
		case 2:
			ASSERT_TRUE(MCNumberCreateWithReal(integer_t(below(UINT32_MAX)) / 1024.0, reinterpret_cast<MCNumberRef&>(r_value)));
			break;
		case 3:
			text(reinterpret_cast<MCStringRef&>(r_value));
			break;
		case 4:
			name(reinterpret_cast<MCNameRef&>(r_value));
			break;
		case 5:
			{
				byte_t t_bytes[5];
				uindex_t t_count = below(6);
				for (uindex_t i = 0; i < t_count; i++)
					t_bytes[i] = below(256);
				ASSERT_TRUE(MCDataCreateWithBytes(t_bytes, t_count, reinterpret_cast<MCDataRef&>(r_value)));
			}
			break;
		case 6:
			type(reinterpret_cast<MCTypeInfoRef&>(r_value));
			break;
		case 7:
			{
				MCAutoArrayRef t_array;
				ASSERT_TRUE(MCArrayCreateMutable(&t_array));
				for (uindex_t i = below(5); i > 0; i--)
				{
					MCNewAutoNameRef t_key;
					MCAutoValueRef t_element;
					name(&t_key);
					value(&t_element, p_depth - 1);
					ASSERT_TRUE(MCArrayStoreValue(*t_array, true, *t_key, *t_element));
				}
				r_value = t_array.Take();
			}
			break;
		default:
			{
				MCAutoProperListRef t_list;
				ASSERT_TRUE(MCProperListCreateMutable(&t_list));
				for (uindex_t i = below(5); i > 0; i--)
				{
					MCAutoValueRef t_element;
					value(&t_element, p_depth - 1);
					ASSERT_TRUE(MCProperListPushElementOntoBack(*t_list, *t_element));
				}
				r_value = t_list.Take();
			}
			break;
		}
	}

	template<typename T>
	void many(T*& r_things, uindex_t& r_count, void (Maker::*p_make)(T&))
	{
		uindex_t t_count = below(4);
		ASSERT_TRUE(MCMemoryNewArray(t_count, r_things, r_count));
		for (uindex_t i = 0; i < t_count; i++)
			(this->*p_make)(r_things[i]);
	}

	void number(uindex_t& r_number)
	{
		r_number = below(UINT32_MAX) >> below(32);
	}

	void byte(uint8_t& r_byte)
	{
		r_byte = below(256);
	}

	void any(MCValueRef& r_value)
	{
		value(r_value, 2);
	}

	void part(PickledPart& r_part)
	{
		name(r_part.name);
		many(r_part.numbers, r_part.number_count, &Maker::number);
	}

	void shape(PickledShape*& r_shape)
	{
		if (below(2) == 0)
		{
			PickledText *t_text;
			ASSERT_TRUE(MCMemoryNew(t_text));
			t_text->kind = kPickledShapeKindText;
			text(t_text->text);
			r_shape = t_text;
		}
		else
		{
			PickledParts *t_parts;
			ASSERT_TRUE(MCMemoryNew(t_parts));
			t_parts->kind = kPickledShapeKindParts;
			many(t_parts->parts, t_parts->part_count, &Maker::part);
			r_shape = t_parts;
		}
	}

	void record(PickledRecord& r_record)
	{
		MCMemoryClear(r_record);
		number(r_record.index);
		r_record.kind = below(2) == 0 ? kPickledShapeKindText : kPickledShapeKindParts;
		value(r_record.value);
		text(r_record.string);
		name(r_record.name);
		type(r_record.type);
		many(r_record.bytes, r_record.byte_count, &Maker::byte);
		many(r_record.numbers, r_record.number_count, &Maker::number);
		many(r_record.values, r_record.value_count, &Maker::any);
		many(r_record.names, r_record.name_count, &Maker::name);
		many(r_record.types, r_record.type_count, &Maker::type);
		many(r_record.parts, r_record.part_count, &Maker::part);
		many(r_record.shapes, r_record.shape_count, &Maker::shape);
	}
};

static bool SameParts(PickledPart *p_left, uindex_t p_left_count, PickledPart *p_right, uindex_t p_right_count)
{
	if (p_left_count != p_right_count)
		return false;
	for (uindex_t i = 0; i < p_left_count; i++)
		if (!MCValueIsEqualTo(p_left[i].name, p_right[i].name) ||
			p_left[i].number_count != p_right[i].number_count ||
			memcmp(p_left[i].numbers, p_right[i].numbers, p_left[i].number_count * sizeof(uindex_t)) != 0)
			return false;
	return true;
}

template<typename T>
static bool SameValues(T *p_left, uindex_t p_left_count, T *p_right, uindex_t p_right_count)
{
	if (p_left_count != p_right_count)
		return false;
	for (uindex_t i = 0; i < p_left_count; i++)
		if (!MCValueIsEqualTo(p_left[i], p_right[i]))
			return false;
	return true;
}

static bool SameShape(PickledShape *p_left, PickledShape *p_right)
{
	if (p_left->kind != p_right->kind)
		return false;
	if (p_left->kind == kPickledShapeKindText)
		return MCValueIsEqualTo(static_cast<PickledText *>(p_left)->text, static_cast<PickledText *>(p_right)->text);
	PickledParts *t_left = static_cast<PickledParts *>(p_left), *t_right = static_cast<PickledParts *>(p_right);
	return SameParts(t_left->parts, t_left->part_count, t_right->parts, t_right->part_count);
}

static void ExpectSame(const PickledRecord& p_left, const PickledRecord& p_right)
{
	EXPECT_EQ(p_left.index, p_right.index);
	EXPECT_EQ(p_left.kind, p_right.kind);
	EXPECT_TRUE(MCValueIsEqualTo(p_left.value, p_right.value));
	EXPECT_TRUE(MCValueIsEqualTo(p_left.string, p_right.string));
	EXPECT_TRUE(MCValueIsEqualTo(p_left.name, p_right.name));
	EXPECT_TRUE(MCValueIsEqualTo(p_left.type, p_right.type));
	ASSERT_EQ(p_left.byte_count, p_right.byte_count);
	EXPECT_EQ(memcmp(p_left.bytes, p_right.bytes, p_left.byte_count), 0);
	ASSERT_EQ(p_left.number_count, p_right.number_count);
	EXPECT_EQ(memcmp(p_left.numbers, p_right.numbers, p_left.number_count * sizeof(uindex_t)), 0);
	EXPECT_TRUE(SameValues(p_left.values, p_left.value_count, p_right.values, p_right.value_count));
	EXPECT_TRUE(SameValues(p_left.names, p_left.name_count, p_right.names, p_right.name_count));
	EXPECT_TRUE(SameValues(p_left.types, p_left.type_count, p_right.types, p_right.type_count));
	EXPECT_TRUE(SameParts(p_left.parts, p_left.part_count, p_right.parts, p_right.part_count));
	ASSERT_EQ(p_left.shape_count, p_right.shape_count);
	for (uindex_t i = 0; i < p_left.shape_count; i++)
		EXPECT_TRUE(SameShape(p_left.shapes[i], p_right.shapes[i]));
}

static void ExpectReleased(const PickledRecord& p_record)
{
	EXPECT_EQ(p_record.value, nullptr);
	EXPECT_EQ(p_record.string, nullptr);
	EXPECT_EQ(p_record.name, nullptr);
	EXPECT_EQ(p_record.type, nullptr);
	EXPECT_EQ(p_record.bytes, nullptr);
	EXPECT_EQ(p_record.numbers, nullptr);
	EXPECT_EQ(p_record.values, nullptr);
	EXPECT_EQ(p_record.names, nullptr);
	EXPECT_EQ(p_record.types, nullptr);
	EXPECT_EQ(p_record.parts, nullptr);
	EXPECT_EQ(p_record.shapes, nullptr);
}

// A record with made-up fields of every kind comes back the same. When it is cut
// off anywhere, or has a wrong byte, it is refused or is another good record.
// (The cases to try can be given in OXT_PICKLES, as "FIRST,COUNT")
TEST(pickle, made_up_records)
{
	uint64_t t_first, t_end;
	WhichCases("OXT_PICKLES", 100, t_first, t_end);
	for (uint64_t t_case = t_first; t_case < t_end && !HasFailure(); t_case++)
	{
		SCOPED_TRACE(testing::Message() << "OXT_PICKLES=" << t_case << ",1");
		Maker t_maker(t_case);
		PickledRecord t_made, t_read;
		t_maker.record(t_made);
		if (HasFatalFailure())
			return;
		Bytes t_bytes, t_again;
		ASSERT_TRUE(Write(kPickledRecordPickleInfo, &t_made, t_bytes));
		MCMemoryClear(t_read);
		ASSERT_TRUE(Read(kPickledRecordPickleInfo, t_bytes, &t_read));
		ExpectSame(t_made, t_read);
		MCPickleRelease(kPickledRecordPickleInfo, &t_read);
		ExpectReleased(t_read);

		for (size_t t_length = 0; t_length < t_bytes.size(); t_length++)
		{
			MCMemoryClear(t_read);
			EXPECT_FALSE(Read(kPickledRecordPickleInfo, Bytes(t_bytes.begin(), t_bytes.begin() + t_length), &t_read)) << t_length;
			ExpectReleased(t_read);
		}

		for (int i = 0; i < 300; i++)
		{
			Bytes t_damaged(t_bytes);
			for (int j = t_maker.below(3); j >= 0; j--)
				t_damaged[t_maker.below(uindex_t(t_damaged.size()))] = t_maker.below(3) == 0 ? 0xff : t_maker.below(256);
			MCMemoryClear(t_read);
			if (Read(kPickledRecordPickleInfo, t_damaged, &t_read))
			{
				// (all of it is there, so it can be written)
				EXPECT_TRUE(Write(kPickledRecordPickleInfo, &t_read, t_again)) << i;
				MCPickleRelease(kPickledRecordPickleInfo, &t_read);
			}
			ExpectReleased(t_read);
		}
		MCErrorReset();
		MCPickleRelease(kPickledRecordPickleInfo, &t_made);
	}
}

////////////////////////////////////////////////////////////////////////////////

// How many there are is not believed when the stream has fewer bytes than that
TEST(pickle, more_than_there_is)
{
	// 4 billion: characters, bytes, elements of an array and of a list
	for (uint8_t t_kind : { 12, 13, 14, 15, 16 })
		EXPECT_EQ(ReadValue({ t_kind, 0xff, 0xff, 0xff, 0xff, 0x0f, 0 }), nullptr) << unsigned(t_kind);

	// and of each array of a record
	PickledPart t_part = { nullptr, nullptr, 0 };
	EXPECT_FALSE(Read(kPickledPartPickleInfo, { 0, 0xff, 0xff, 0xff, 0xff, 0x0f, 0 }, &t_part));
	EXPECT_EQ(t_part.numbers, nullptr);
	PickledParts t_parts;
	MCMemoryClear(t_parts);
	EXPECT_FALSE(Read(kPickledPartsPickleInfo, { 0xff, 0xff, 0xff, 0xff, 0x0f, 0, 0, 0 }, &t_parts));
	EXPECT_EQ(t_parts.parts, nullptr);
	// (that is no question of memory)
	EXPECT_FALSE(MCErrorIsPending());
	MCErrorReset();
}

// A number has five bytes at most
TEST(pickle, a_number_without_end)
{
	EXPECT_EQ(ReadValue({ 6, 0x80, 0x80, 0x80, 0x80, 0x80, 1 }), nullptr);
	Bytes t_bytes(1000, 0xff);
	t_bytes[0] = 6;
	t_bytes.back() = 1;
	EXPECT_EQ(ReadValue(t_bytes), nullptr);
}

// Lists in lists in lists: the engine ended when a file had nothing else
TEST(pickle, lists_within_lists)
{
	const auto Nested = [](uint8_t p_kind, size_t p_levels)
	{
		Bytes t_bytes;
		for (size_t i = 0; i < p_levels; i++)
		{
			t_bytes.push_back(p_kind);
			t_bytes.push_back(1);
			if (p_kind == 15)
				t_bytes.push_back(0);
		}
		t_bytes.push_back(p_kind);
		t_bytes.push_back(0);
		return t_bytes;
	};
	for (uint8_t t_kind : { 15, 16 })
	{
		MCAutoValueRef t_value;
		&t_value = ReadValue(Nested(t_kind, 500));
		ASSERT_NE(*t_value, nullptr);
		EXPECT_EQ(WrittenValue(*t_value), Nested(t_kind, 500));
		EXPECT_EQ(ReadValue(Nested(t_kind, 1000000)), nullptr);
	}

	// and what may be nothing, or nothing, or nothing ...
	EXPECT_EQ(ReadValue(Bytes(1000000, 19)), nullptr);
}
