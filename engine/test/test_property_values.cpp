/* Copyright (C) 2027 OXT-Beyond contributors.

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

// OXT-Beyond: what OXTExecFetchProperty and OXTExecStoreProperty (exec-property.cpp) make of a
// value on its way between a script and the function of a property. A line of a table says of
// each property which kind of value it has, and this holds for each of those kinds what the
// script gets, what the function is given, which error there is for what is no such value, and
// who gives the memory back. (That each property has the kind it should have is for tests/lcs.)

#include "script_language.h"

#include "exec-property.h"
#include "exec-types.h"
#include "graphics_util.h"

#include <string>
#include <vector>

namespace
{

// What the function of a property was called with
struct Call
{
	int count;
	void *mark;
	std::string value;
};

Call s_call;

// What the function of a property that is asked for its value does
bool s_fails;
bool s_is_mixed;
bool s_has_value;

// (The address is all that there is of an object here)
int s_object;

// The value in words

std::string said(bool p_value)
{
	return p_value ? "true" : "false";
}

std::string said(integer_t p_value)
{
	return std::to_string(p_value);
}

std::string said(uinteger_t p_value)
{
	return std::to_string(p_value);
}

std::string said(double p_value)
{
	char t_text[32];
	snprintf(t_text, sizeof(t_text), "%g", p_value);
	return t_text;
}

std::string said(char_t p_value)
{
	return std::string(1, static_cast<char>(p_value));
}

std::string said(OXTStringRef p_value)
{
	return p_value != nil ? "'" + text_of(p_value) + "'" : "nothing";
}

std::string said(OXTNameRef p_value)
{
	return "name " + said(OXTNameGetString(p_value));
}

std::string said(OXTDataRef p_value)
{
	return "data '" + std::string(reinterpret_cast<const char *>(OXTDataGetBytePtr(p_value)), OXTDataGetLength(p_value)) + "'";
}

std::string said(OXTArrayRef p_value)
{
	return "array of " + std::to_string(OXTArrayGetCount(p_value));
}

std::string said(const OXTPoint& p_value)
{
	return said(integer_t(p_value.x)) + "," + said(integer_t(p_value.y));
}

std::string said(const OXTColor& p_value)
{
	return said(uinteger_t(p_value.red)) + "," + said(uinteger_t(p_value.green)) + "," + said(uinteger_t(p_value.blue));
}

std::string said(const OXTRectangle& p_value)
{
	return said(integer_t(p_value.x)) + "," + said(integer_t(p_value.y)) + " " +
		said(uinteger_t(p_value.width)) + "x" + said(uinteger_t(p_value.height));
}

std::string said(const OXTRectangle32& p_value)
{
	return said(integer_t(p_value.x)) + "," + said(integer_t(p_value.y)) + " " +
		said(integer_t(p_value.width)) + "x" + said(integer_t(p_value.height));
}

// The functions of a property that has a value of type T. Each getter gives s_value, and each
// setter writes down what it is given

bool was_called(OXTExecContext& ctxt, void *p_mark)
{
	s_call.count += 1;
	s_call.mark = p_mark;
	if (s_fails)
		ctxt.Throw();
	return !s_fails;
}

template<typename T>
struct Property
{
	static T s_value;
	static std::vector<T> s_list;

	static void get(OXTExecContext& ctxt, void *p_mark, T& r_value)
	{
		if (was_called(ctxt, p_mark))
			r_value = s_value;
	}

	static void get_optional(OXTExecContext& ctxt, void *p_mark, T*& r_value)
	{
		if (!was_called(ctxt, p_mark))
			return;
		if (s_has_value)
			*r_value = s_value;
		else
			r_value = nil;
	}

	static void get_mixed(OXTExecContext& ctxt, void *p_mark, bool& r_mixed, T& r_value)
	{
		if (!was_called(ctxt, p_mark))
			return;
		r_mixed = s_is_mixed;
		if (!s_is_mixed)
			r_value = s_value;
	}

	static void get_mixed_optional(OXTExecContext& ctxt, void *p_mark, bool& r_mixed, T*& r_value)
	{
		if (!was_called(ctxt, p_mark))
			return;
		r_mixed = s_is_mixed;
		if (!s_is_mixed && s_has_value)
			*r_value = s_value;
		else
			r_value = nil;
	}

	static void get_list(OXTExecContext& ctxt, void *p_mark, uindex_t& r_count, T*& r_list)
	{
		if (!was_called(ctxt, p_mark) || s_list.empty())
			return;
		EXPECT_TRUE(OXTMemoryNewArray(s_list.size(), r_list, r_count));
		for (uindex_t i = 0; i < r_count; i++)
			r_list[i] = s_list[i];
	}

	static void get_mixed_list(OXTExecContext& ctxt, void *p_mark, bool& r_mixed, uindex_t& r_count, T*& r_list)
	{
		get_list(ctxt, p_mark, r_count, r_list);
		r_mixed = s_is_mixed;
	}

	static void set(OXTExecContext& ctxt, void *p_mark, T p_value)
	{
		if (was_called(ctxt, p_mark))
			s_call.value = said(p_value);
	}

	static void set_optional(OXTExecContext& ctxt, void *p_mark, T *p_value)
	{
		if (was_called(ctxt, p_mark))
			s_call.value = p_value != nil ? said(*p_value) : "none";
	}

	static void set_list(OXTExecContext& ctxt, void *p_mark, uindex_t p_count, T *p_list)
	{
		if (!was_called(ctxt, p_mark))
			return;
		for (uindex_t i = 0; i < p_count; i++)
			s_call.value += (i != 0 ? "|" : "") + said(p_list[i]);
		if (p_count == 0)
			s_call.value = "none";
	}
};

template<typename T> T Property<T>::s_value;
template<typename T> std::vector<T> Property<T>::s_list;

// Two or four numbers that belong together
template<int kCount>
struct Numbers
{
	static void get(OXTExecContext& ctxt, void *p_mark, integer_t r_value[])
	{
		if (was_called(ctxt, p_mark))
			for (int i = 0; i < kCount; i++)
				r_value[i] = (i + 1) * (i % 2 == 0 ? 10 : -10);
	}

	static void set(OXTExecContext& ctxt, void *p_mark, integer_t p_value[])
	{
		if (was_called(ctxt, p_mark))
			for (int i = 0; i < kCount; i++)
				s_call.value += (i != 0 ? "|" : "") + said(p_value[i]);
	}
};

// A property that gives what the script gets as it is
void get_any_value(OXTExecContext& ctxt, void *p_mark, OXTExecValue& r_value)
{
	if (!was_called(ctxt, p_mark))
		return;
	r_value.type = kOXTExecValueTypeDouble;
	r_value.double_value = 1.5;
}

void set_any_value(OXTExecContext& ctxt, void *p_mark, OXTExecValue p_value)
{
	if (!was_called(ctxt, p_mark))
		return;
	ASSERT_EQ(p_value.type, kOXTExecValueTypeValueRef);
	s_call.value = said(static_cast<OXTStringRef>(p_value.valueref_value));
	OXTValueRelease(p_value.valueref_value);
}

void get_proper_list(OXTExecContext& ctxt, void *p_mark, OXTProperListRef& r_value)
{
	if (!was_called(ctxt, p_mark))
		return;
	OXTValueRef t_values[] = { OXTSTR("a"), OXTNAME("b"), kOXTTrue };
	EXPECT_TRUE(OXTProperListCreate(t_values, s_has_value ? 3 : 0, r_value));
}

// A word for each number, one of which a script cannot set
OXTExecEnumTypeElementInfo s_fruits[] = { { "apple", 1, false }, { "pear", 2, false }, { "fig", 3, true } };
OXTExecEnumTypeInfo s_fruit = { "Test.Fruit", 3, s_fruits };
OXTExecSetTypeElementInfo s_toppings[] = { { "salt", 0 }, { "pepper", 2 }, { "oil", 3 } };
OXTExecSetTypeInfo s_topping = { "Test.Topping", 3, s_toppings };

// A value with a text of its own, and how many there are of it
struct Parcel
{
	OXTStringRef what;
};

int s_parcels;
bool s_parcel_is_fine;

void parse_parcel(OXTExecContext& ctxt, OXTStringRef p_input, void *r_output)
{
	if (!s_parcel_is_fine)
	{
		ctxt.LegacyThrow(EE_PROPERTY_NAS);
		return;
	}
	s_parcels += 1;
	static_cast<Parcel *>(r_output)->what = OXTValueRetain(p_input);
}

void format_parcel(OXTExecContext& ctxt, const void *p_input, OXTStringRef& r_output)
{
	if (!s_parcel_is_fine)
	{
		ctxt.Throw();
		return;
	}
	EXPECT_TRUE(OXTStringFormat(r_output, "<%@>", static_cast<const Parcel *>(p_input)->what));
}

void free_parcel(OXTExecContext&, void *p_input)
{
	s_parcels -= 1;
	OXTValueRelease(static_cast<Parcel *>(p_input)->what);
}

OXTExecCustomTypeInfo s_parcel =
{
	"Test.Parcel", sizeof(Parcel), (void *)parse_parcel, (void *)format_parcel, (void *)free_parcel,
};

void get_parcel(OXTExecContext& ctxt, void *p_mark, void *r_value)
{
	if (!was_called(ctxt, p_mark))
		return;
	s_parcels += 1;
	static_cast<Parcel *>(r_value)->what = OXTValueRetain(OXTSTR("tea"));
}

void get_mixed_parcel(OXTExecContext& ctxt, void *p_mark, bool& r_mixed, void *r_value)
{
	r_mixed = s_is_mixed;
	if (!s_is_mixed)
		get_parcel(ctxt, p_mark, r_value);
}

void set_parcel(OXTExecContext& ctxt, void *p_mark, void *p_value)
{
	if (was_called(ctxt, p_mark))
		s_call.value = said(static_cast<Parcel *>(p_value)->what);
}

const char *kind_of(const OXTExecValue& p_value)
{
	switch (p_value.type)
	{
	case kOXTExecValueTypeNone: return "nothing";
	case kOXTExecValueTypeValueRef: return "value";
	case kOXTExecValueTypeStringRef: return "string";
	case kOXTExecValueTypeNameRef: return "name";
	case kOXTExecValueTypeDataRef: return "data";
	case kOXTExecValueTypeArrayRef: return "array";
	case kOXTExecValueTypeUInt: return "uint";
	case kOXTExecValueTypeInt: return "int";
	case kOXTExecValueTypeBool: return "bool";
	case kOXTExecValueTypeDouble: return "double";
	case kOXTExecValueTypeChar: return "char";
	case kOXTExecValueTypePoint: return "point";
	case kOXTExecValueTypeColor: return "color";
	case kOXTExecValueTypeRectangle: return "rectangle";
	default: return "?";
	}
}

std::string error(Exec_errors p_error)
{
	return "error " + std::to_string(p_error);
}

// The function of a property takes what its kind needs, and the table has it without that
template<typename... Args>
void *function(void (*p_function)(OXTExecContext&, void *, Args...))
{
	return reinterpret_cast<void *>(p_function);
}

class property_values : public ScriptLanguage
{
protected:
	void SetUp() override
	{
		ScriptLanguage::SetUp();
		s_fails = s_is_mixed = false;
		s_has_value = s_parcel_is_fine = true;
		s_parcels = 0;
	}

	// What a script gets for a property of this kind: what sort of value it is, and its text
	std::string got(OXTPropertyType p_type, void *p_getter, void *p_type_info = nil)
	{
		// (a function that fails leaves the script with an error, and with nothing)
		s_fails = true;
		EXPECT_EQ(fetch(p_type, p_getter, p_type_info), "error");
		s_fails = false;
		return fetch(p_type, p_getter, p_type_info);
	}

	std::string fetch(OXTPropertyType p_type, void *p_getter, void *p_type_info)
	{
		OXTPropertyInfo t_info = property(p_type, p_type_info);
		t_info.getter = p_getter;
		s_call = Call();
		OXTExecContext ctxt(m_object, m_object->gethandlers(), nullptr);
		OXTExecValue t_value;
		OXTExecFetchProperty(ctxt, &t_info, &s_object, t_value);
		if (s_call.count != 0)
		{
			EXPECT_EQ(s_call.mark, &s_object);
		}
		EXPECT_LE(s_call.count, 1);
		if (ctxt.HasError())
		{
			EXPECT_STREQ(kind_of(t_value), "nothing");
			return error_of();
		}

		std::string t_kind = kind_of(t_value);
		if (t_value.type == kOXTExecValueTypeArrayRef)
		{
			std::string t_count = std::to_string(OXTArrayGetCount(t_value.arrayref_value));
			OXTValueRelease(t_value.arrayref_value);
			return t_kind + " " + t_count;
		}
		OXTAutoStringRef t_text;
		OXTExecTypeConvertAndReleaseAlways(ctxt, t_value.type, &t_value, kOXTExecValueTypeStringRef, &(&t_text));
		EXPECT_FALSE(ctxt.HasError());
		return t_kind + " " + text_of(*t_text);
	}

	// What the function of a property of this kind is given when a script sets it to p_value,
	// or the script's error
	std::string set(OXTPropertyType p_type, void *p_setter, OXTValueRef p_value, void *p_type_info = nil)
	{
		OXTExecValue t_value;
		t_value.type = kOXTExecValueTypeValueRef;
		t_value.valueref_value = OXTValueRetain(p_value);
		return store(p_type, p_setter, t_value, p_type_info);
	}

	std::string set(OXTPropertyType p_type, void *p_setter, const char *p_value, void *p_type_info = nil)
	{
		return set(p_type, p_setter, *p_value != '\0' ? OXTSTR(p_value) : kOXTEmptyString, p_type_info);
	}

	std::string store(OXTPropertyType p_type, void *p_setter, OXTExecValue p_value, void *p_type_info = nil)
	{
		OXTPropertyInfo t_info = property(p_type, p_type_info);
		t_info.setter = p_setter;
		s_call = Call();
		OXTExecContext ctxt(m_object, m_object->gethandlers(), nullptr);
		OXTExecStoreProperty(ctxt, &t_info, &s_object, p_value);
		if (ctxt.HasError())
		{
			EXPECT_EQ(s_call.count, 0);
			return error_of();
		}
		EXPECT_EQ(s_call.count, 1);
		EXPECT_EQ(s_call.mark, &s_object);
		return s_call.value;
	}

	// The last error that a script got, as its number. Some have none
	static std::string error_of()
	{
		std::string t_error = text_of(*OXTeerror);
		OXTeerror->clear();
		return t_error.empty() ? "error" : "error " + t_error.substr(0, t_error.find(','));
	}

private:
	static OXTPropertyInfo property(OXTPropertyType p_type, void *p_type_info)
	{
		OXTPropertyInfo t_info = {};
		t_info.property = P_NAME;
		t_info.type = p_type;
		t_info.type_info = p_type_info;
		return t_info;
	}
};

OXTPoint point(int2 x, int2 y)
{
	OXTPoint t_point = { x, y };
	return t_point;
}

OXTRectangle rectangle(int2 x, int2 y, uint2 width, uint2 height)
{
	OXTRectangle t_rectangle = { x, y, width, height };
	return t_rectangle;
}

OXTColor color(uint2 red, uint2 green, uint2 blue)
{
	OXTColor t_color = {};
	t_color.red = red;
	t_color.green = green;
	t_color.blue = blue;
	return t_color;
}

const OXTPropertyType s_ints[] = { kOXTPropertyTypeInt16, kOXTPropertyTypeInt32 };
const OXTPropertyType s_uints[] = { kOXTPropertyTypeUInt8, kOXTPropertyTypeUInt16, kOXTPropertyTypeUInt32 };
const OXTPropertyType s_optional_uints[] =
{
	kOXTPropertyTypeOptionalUInt8, kOXTPropertyTypeOptionalUInt16, kOXTPropertyTypeOptionalUInt32,
};
const OXTPropertyType s_mixed_uints[] =
{
	kOXTPropertyTypeMixedUInt8, kOXTPropertyTypeMixedUInt16, kOXTPropertyTypeMixedUInt32,
};
const OXTPropertyType s_mixed_optional_ints[] =
{
	kOXTPropertyTypeMixedOptionalInt16, kOXTPropertyTypeMixedOptionalInt32,
};
const OXTPropertyType s_mixed_optional_uints[] =
{
	kOXTPropertyTypeMixedOptionalUInt8, kOXTPropertyTypeMixedOptionalUInt16, kOXTPropertyTypeMixedOptionalUInt32,
};

} // namespace

TEST_F(property_values, a_script_gets_a_value)
{
	Property<bool>::s_value = true;
	EXPECT_EQ(got(kOXTPropertyTypeBool, function(Property<bool>::get)), "bool true");
	Property<integer_t>::s_value = -7;
	for (OXTPropertyType t_type : s_ints)
		EXPECT_EQ(got(t_type, function(Property<integer_t>::get)), "int -7") << t_type;
	Property<uinteger_t>::s_value = 4000000000U;
	for (OXTPropertyType t_type : s_uints)
		EXPECT_EQ(got(t_type, function(Property<uinteger_t>::get)), "uint 4000000000") << t_type;
	Property<double>::s_value = 2.25;
	EXPECT_EQ(got(kOXTPropertyTypeDouble, function(Property<double>::get)), "double 2.25");
	Property<char_t>::s_value = 'x';
	EXPECT_EQ(got(kOXTPropertyTypeChar, function(Property<char_t>::get)), "char x");
	Property<OXTColor>::s_value = color(0xFFFF, 0, 0x8080);
	EXPECT_EQ(got(kOXTPropertyTypeColor, function(Property<OXTColor>::get)), "color 255,0,128");
	Property<OXTPoint>::s_value = point(3, -4);
	EXPECT_EQ(got(kOXTPropertyTypePoint, function(Property<OXTPoint>::get)), "point 3,-4");
	Property<OXTRectangle>::s_value = rectangle(1, 2, 30, 40);
	EXPECT_EQ(got(kOXTPropertyTypeRectangle, function(Property<OXTRectangle>::get)), "rectangle 1,2,31,42");
	Property<OXTRectangle32>::s_value = OXTRectangle32Make(-1, 2, 100000, 70000);
	EXPECT_EQ(got(kOXTPropertyTypeRectangle32, function(Property<OXTRectangle32>::get)), "string -1,2,99999,70002");
	EXPECT_EQ(got(kOXTPropertyTypeInt16X2, function(Numbers<2>::get)), "string 10,-20");
	EXPECT_EQ(got(kOXTPropertyTypeInt16X4, function(Numbers<4>::get)), "string 10,-20,30,-40");
	EXPECT_EQ(got(kOXTPropertyTypeInt32X4, function(Numbers<4>::get)), "string 10,-20,30,-40");
	EXPECT_EQ(got(kOXTPropertyTypeRecord, function(get_any_value)), "double 1.5");
}

TEST_F(property_values, a_script_gets_a_value_that_is_shared)
{
	// (the function gives a reference away, and it is the script's then)
	OXTAutoStringRef t_text;
	ASSERT_TRUE(OXTStringFormat(&t_text, "one of its own"));
	auto t_give = [&] { OXTValueRetain(*t_text); return *t_text; };

	Property<OXTValueRef>::s_value = t_give();
	EXPECT_EQ(got(kOXTPropertyTypeAny, function(Property<OXTValueRef>::get)), "value one of its own");
	Property<OXTStringRef>::s_value = t_give();
	EXPECT_EQ(got(kOXTPropertyTypeString, function(Property<OXTStringRef>::get)), "string one of its own");
	Property<OXTStringRef>::s_value = t_give();
	EXPECT_EQ(got(kOXTPropertyTypeOptionalString, function(Property<OXTStringRef>::get)), "string one of its own");
	Property<OXTStringRef>::s_value = t_give();
	EXPECT_EQ(got(kOXTPropertyTypeMixedOptionalString, function(Property<OXTStringRef>::get_mixed)), "string one of its own");
	EXPECT_EQ(OXTValueGetRetainCount(*t_text), 1u);

	// A property with no text has an empty one
	Property<OXTStringRef>::s_value = nil;
	EXPECT_EQ(got(kOXTPropertyTypeString, function(Property<OXTStringRef>::get)), "string ");
	EXPECT_EQ(got(kOXTPropertyTypeOptionalString, function(Property<OXTStringRef>::get)), "string ");
	EXPECT_EQ(got(kOXTPropertyTypeMixedOptionalString, function(Property<OXTStringRef>::get_mixed)), "string ");

	OXTAutoDataRef t_data;
	ASSERT_TRUE(OXTDataCreateWithBytes(reinterpret_cast<const byte_t *>("xyz"), 3, &t_data));
	Property<OXTDataRef>::s_value = OXTValueRetain(*t_data);
	EXPECT_EQ(got(kOXTPropertyTypeBinaryString, function(Property<OXTDataRef>::get)), "data xyz");
	EXPECT_EQ(OXTValueGetRetainCount(*t_data), 1u);

	Property<OXTNameRef>::s_value = OXTValueRetain(OXTNAME("aName"));
	EXPECT_EQ(got(kOXTPropertyTypeName, function(Property<OXTNameRef>::get)), "name aName");

	OXTAutoArrayRef t_array;
	ASSERT_TRUE(OXTArrayCreateMutable(&t_array));
	ASSERT_TRUE(OXTArrayStoreValueAtIndex(*t_array, 1, *t_text));
	Property<OXTArrayRef>::s_value = OXTValueRetain(*t_array);
	EXPECT_EQ(got(kOXTPropertyTypeArray, function(Property<OXTArrayRef>::get)), "array 1");
	EXPECT_EQ(OXTValueGetRetainCount(*t_array), 1u);
	Property<OXTArrayRef>::s_value = nil;
	EXPECT_EQ(got(kOXTPropertyTypeArray, function(Property<OXTArrayRef>::get)), "string ");
}

TEST_F(property_values, a_script_gets_the_word_for_a_number)
{
	Property<intenum_t>::s_value = 3;
	EXPECT_EQ(got(kOXTPropertyTypeEnum, function(Property<intenum_t>::get), &s_fruit), "string fig");
	EXPECT_EQ(got(kOXTPropertyTypeOptionalEnum, function(Property<intenum_t>::get_optional), &s_fruit), "string fig");
	EXPECT_EQ(got(kOXTPropertyTypeMixedEnum, function(Property<intenum_t>::get_mixed), &s_fruit), "string fig");
	EXPECT_EQ(got(kOXTPropertyTypeMixedOptionalEnum, function(Property<intenum_t>::get_mixed_optional), &s_fruit), "string fig");

	s_has_value = false;
	EXPECT_EQ(got(kOXTPropertyTypeOptionalEnum, function(Property<intenum_t>::get_optional), &s_fruit), "string ");
	EXPECT_EQ(got(kOXTPropertyTypeMixedOptionalEnum, function(Property<intenum_t>::get_mixed_optional), &s_fruit), "string ");

	s_is_mixed = true;
	EXPECT_EQ(got(kOXTPropertyTypeMixedEnum, function(Property<intenum_t>::get_mixed), &s_fruit), "string mixed");
	EXPECT_EQ(got(kOXTPropertyTypeMixedOptionalEnum, function(Property<intenum_t>::get_mixed_optional), &s_fruit), "string mixed");

	Property<intset_t>::s_value = 1 << 0 | 1 << 3;
	EXPECT_EQ(got(kOXTPropertyTypeSet, function(Property<intset_t>::get), &s_topping), "string salt,oil");
	Property<intset_t>::s_value = 0;
	EXPECT_EQ(got(kOXTPropertyTypeSet, function(Property<intset_t>::get), &s_topping), "string ");
}

TEST_F(property_values, a_script_gets_a_value_that_need_not_be_there)
{
	Property<bool>::s_value = true;
	Property<integer_t>::s_value = -7;
	Property<uinteger_t>::s_value = 7;
	Property<double>::s_value = 0.5;
	Property<OXTPoint>::s_value = point(3, 4);
	Property<OXTRectangle>::s_value = rectangle(1, 2, 30, 40);
	Property<OXTColor>::s_value = color(0xFFFF, 0xFFFF, 0);
	for (bool t_is_there : { true, false })
	{
		s_has_value = t_is_there;
		auto t_or_empty = [&](const char *p_value) { return std::string(t_is_there ? p_value : "string "); };
		EXPECT_EQ(got(kOXTPropertyTypeOptionalBool, function(Property<bool>::get_optional)), t_or_empty("bool true"));
		EXPECT_EQ(got(kOXTPropertyTypeOptionalInt16, function(Property<integer_t>::get_optional)), t_or_empty("int -7"));
		for (OXTPropertyType t_type : s_optional_uints)
			EXPECT_EQ(got(t_type, function(Property<uinteger_t>::get_optional)), t_or_empty("uint 7")) << t_type;
		EXPECT_EQ(got(kOXTPropertyTypeOptionalDouble, function(Property<double>::get_optional)), t_or_empty("double 0.5"));
		EXPECT_EQ(got(kOXTPropertyTypeOptionalPoint, function(Property<OXTPoint>::get_optional)), t_or_empty("point 3,4"));
		EXPECT_EQ(got(kOXTPropertyTypeOptionalRectangle, function(Property<OXTRectangle>::get_optional)), t_or_empty("rectangle 1,2,31,42"));
		EXPECT_EQ(got(kOXTPropertyTypeOptionalColor, function(Property<OXTColor>::get_optional)), t_or_empty("color 255,255,0"));
		EXPECT_EQ(got(kOXTPropertyTypeMixedOptionalBool, function(Property<bool>::get_mixed_optional)), t_or_empty("bool true"));
		for (OXTPropertyType t_type : s_mixed_optional_ints)
			EXPECT_EQ(got(t_type, function(Property<integer_t>::get_mixed_optional)), t_or_empty("int -7")) << t_type;
		for (OXTPropertyType t_type : s_mixed_optional_uints)
			EXPECT_EQ(got(t_type, function(Property<uinteger_t>::get_mixed_optional)), t_or_empty("uint 7")) << t_type;
	}
}

// A chunk of text has each of these only if all of it has the same
TEST_F(property_values, a_script_gets_a_value_that_can_be_mixed)
{
	Property<bool>::s_value = false;
	Property<integer_t>::s_value = -7;
	Property<uinteger_t>::s_value = 7;
	for (bool t_mixed : { true, false })
	{
		s_is_mixed = t_mixed;
		auto t_or_mixed = [&](const char *p_value) { return std::string(t_mixed ? "string mixed" : p_value); };
		EXPECT_EQ(got(kOXTPropertyTypeMixedBool, function(Property<bool>::get_mixed)), t_or_mixed("bool false"));
		EXPECT_EQ(got(kOXTPropertyTypeMixedInt16, function(Property<integer_t>::get_mixed)), t_or_mixed("int -7"));
		for (OXTPropertyType t_type : s_mixed_uints)
			EXPECT_EQ(got(t_type, function(Property<uinteger_t>::get_mixed)), t_or_mixed("uint 7")) << t_type;
		EXPECT_EQ(got(kOXTPropertyTypeMixedOptionalBool, function(Property<bool>::get_mixed_optional)), t_or_mixed("bool false"));
		for (OXTPropertyType t_type : s_mixed_optional_ints)
			EXPECT_EQ(got(t_type, function(Property<integer_t>::get_mixed_optional)), t_or_mixed("int -7")) << t_type;
		for (OXTPropertyType t_type : s_mixed_optional_uints)
			EXPECT_EQ(got(t_type, function(Property<uinteger_t>::get_mixed_optional)), t_or_mixed("uint 7")) << t_type;
	}
	s_is_mixed = true;
	EXPECT_EQ(got(kOXTPropertyTypeMixedOptionalString, function(Property<OXTStringRef>::get_mixed)), "string mixed");
}

TEST_F(property_values, a_script_gets_a_list)
{
	static const struct { OXTPropertyType type; const char *text; } s_texts[] =
	{
		// (items of a string come as lines, and for a chunk of text as items)
		{ kOXTPropertyTypeLinesOfString, "string a\nb c\n" },
		{ kOXTPropertyTypeItemsOfString, "string a\nb c\n" },
		{ kOXTPropertyTypeMixedItemsOfString, "string a,b c," },
	};
	for (const auto& t_case : s_texts)
	{
		bool t_can_be_mixed = t_case.type == kOXTPropertyTypeMixedItemsOfString;
		void *t_getter = t_can_be_mixed ? function(Property<OXTStringRef>::get_mixed_list) : function(Property<OXTStringRef>::get_list);
		OXTAutoStringRef t_text;
		ASSERT_TRUE(OXTStringFormat(&t_text, "b c"));
		for (bool t_mixed : { false, true })
		{
			if (t_mixed && !t_can_be_mixed)
				continue;
			s_is_mixed = t_mixed;
			Property<OXTStringRef>::s_list = { OXTValueRetain(OXTSTR("a")), OXTValueRetain(*t_text), OXTValueRetain(kOXTEmptyString) };
			EXPECT_EQ(got(t_case.type, t_getter), t_mixed ? "string mixed" : t_case.text) << t_case.type;
			// (it gives back all that the function gave it)
			EXPECT_EQ(OXTValueGetRetainCount(*t_text), 1u) << t_case.type;
		}
		s_is_mixed = false;
		Property<OXTStringRef>::s_list.clear();
		EXPECT_EQ(got(t_case.type, t_getter), "string ") << t_case.type;
	}

	static const struct { OXTPropertyType type; const char *text; } s_numbers[] =
	{
		{ kOXTPropertyTypeLinesOfLooseUInt, "string 1\n0\n70000" },
		{ kOXTPropertyTypeItemsOfLooseUInt, "string 1,0,70000" },
		{ kOXTPropertyTypeMixedLinesOfLooseUInt, "string 1\n0\n70000" },
		{ kOXTPropertyTypeMixedItemsOfLooseUInt, "string 1,0,70000" },
	};
	for (const auto& t_case : s_numbers)
	{
		bool t_can_be_mixed = t_case.type == kOXTPropertyTypeMixedLinesOfLooseUInt || t_case.type == kOXTPropertyTypeMixedItemsOfLooseUInt;
		void *t_getter = t_can_be_mixed ? function(Property<uinteger_t>::get_mixed_list) : function(Property<uinteger_t>::get_list);
		Property<uinteger_t>::s_list = { 1, 0, 70000 };
		EXPECT_EQ(got(t_case.type, t_getter), t_case.text) << t_case.type;
		if (t_can_be_mixed)
		{
			s_is_mixed = true;
			EXPECT_EQ(got(t_case.type, t_getter), "string mixed") << t_case.type;
			s_is_mixed = false;
		}
		Property<uinteger_t>::s_list.clear();
		EXPECT_EQ(got(t_case.type, t_getter), "string ") << t_case.type;
	}

	Property<double>::s_list = { 0.5, 2 };
	EXPECT_EQ(got(kOXTPropertyTypeLinesOfLooseDouble, function(Property<double>::get_list)), "string 0.500000\n2.000000");

	// An empty line parts one row of points from the next
	for (OXTPropertyType t_type : { kOXTPropertyTypeLinesOfPoint, kOXTPropertyTypeLegacyPoints })
	{
		Property<OXTPoint>::s_list = { point(1, 2), point(MININT2, MININT2), point(-3, 4) };
		EXPECT_EQ(got(t_type, function(Property<OXTPoint>::get_list)), "string 1,2\n\n-3,4") << t_type;
		Property<OXTPoint>::s_list.clear();
		EXPECT_EQ(got(t_type, function(Property<OXTPoint>::get_list)), "string ") << t_type;
	}

	EXPECT_EQ(got(kOXTPropertyTypeProperLinesOfString, function(get_proper_list)), "string a\nb\ntrue");
	EXPECT_EQ(got(kOXTPropertyTypeProperItemsOfString, function(get_proper_list)), "string a,b,true");
	s_has_value = false;
	EXPECT_EQ(got(kOXTPropertyTypeProperLinesOfString, function(get_proper_list)), "string ");
}

TEST_F(property_values, a_script_gets_what_writes_itself)
{
	EXPECT_EQ(got(kOXTPropertyTypeCustom, function(get_parcel), &s_parcel), "string <tea>");
	s_is_mixed = false;
	EXPECT_EQ(fetch(kOXTPropertyTypeMixedCustom, function(get_mixed_parcel), &s_parcel), "string <tea>");
	s_is_mixed = true;
	EXPECT_EQ(fetch(kOXTPropertyTypeMixedCustom, function(get_mixed_parcel), &s_parcel), "string mixed");
	EXPECT_EQ(s_parcels, 0);

	// What cannot be written is given back all the same
	s_parcel_is_fine = s_is_mixed = false;
	EXPECT_EQ(fetch(kOXTPropertyTypeCustom, function(get_parcel), &s_parcel), "error");
	EXPECT_EQ(fetch(kOXTPropertyTypeMixedCustom, function(get_mixed_parcel), &s_parcel), "error");
	EXPECT_EQ(s_parcels, 0);
}

TEST_F(property_values, a_script_sets_a_value)
{
	OXTAutoArrayRef t_array;
	ASSERT_TRUE(OXTArrayCreateMutable(&t_array));
	ASSERT_TRUE(OXTArrayStoreValueAtIndex(*t_array, 1, kOXTTrue));

	for (OXTPropertyType t_type : { kOXTPropertyTypeBool, kOXTPropertyTypeMixedBool })
	{
		EXPECT_EQ(set(t_type, function(Property<bool>::set), "TRUE"), "true") << t_type;
		EXPECT_EQ(set(t_type, function(Property<bool>::set), "maybe"), "error") << t_type;
		EXPECT_EQ(set(t_type, function(Property<bool>::set), ""), "error") << t_type;
	}
	for (OXTPropertyType t_type : { kOXTPropertyTypeInt16, kOXTPropertyTypeMixedInt16 })
	{
		EXPECT_EQ(set(t_type, function(Property<integer_t>::set), "-32768"), "-32768") << t_type;
		EXPECT_EQ(set(t_type, function(Property<integer_t>::set), "32767"), "32767") << t_type;
		EXPECT_EQ(set(t_type, function(Property<integer_t>::set), "-32769"), error(EE_PROPERTY_NAN)) << t_type;
		EXPECT_EQ(set(t_type, function(Property<integer_t>::set), "32768"), error(EE_PROPERTY_NAN)) << t_type;
		EXPECT_EQ(set(t_type, function(Property<integer_t>::set), "x"), error(EE_PROPERTY_NAN)) << t_type;
	}
	EXPECT_EQ(set(kOXTPropertyTypeInt32, function(Property<integer_t>::set), "-70000"), "-70000");
	EXPECT_EQ(set(kOXTPropertyTypeInt32, function(Property<integer_t>::set), "x"), "error");
	for (OXTPropertyType t_type : { kOXTPropertyTypeUInt16, kOXTPropertyTypeMixedUInt16 })
	{
		EXPECT_EQ(set(t_type, function(Property<uinteger_t>::set), "65535"), "65535") << t_type;
		EXPECT_EQ(set(t_type, function(Property<uinteger_t>::set), "65536"), error(EE_PROPERTY_NAN)) << t_type;
		EXPECT_EQ(set(t_type, function(Property<uinteger_t>::set), "x"), error(EE_PROPERTY_NAN)) << t_type;
	}
	EXPECT_EQ(set(kOXTPropertyTypeUInt32, function(Property<uinteger_t>::set), "70000"), "70000");
	EXPECT_EQ(set(kOXTPropertyTypeUInt32, function(Property<uinteger_t>::set), "x"), "error");
	EXPECT_EQ(set(kOXTPropertyTypeDouble, function(Property<double>::set), "-1.5"), "-1.5");
	EXPECT_EQ(set(kOXTPropertyTypeDouble, function(Property<double>::set), "x"), "error");
	EXPECT_EQ(set(kOXTPropertyTypeChar, function(Property<char_t>::set), "x"), "x");
	EXPECT_EQ(set(kOXTPropertyTypeColor, function(Property<OXTColor>::set), "255,0,0"), "65535,0,0");
	EXPECT_EQ(set(kOXTPropertyTypeColor, function(Property<OXTColor>::set), "no colour"), "error");
	EXPECT_EQ(set(kOXTPropertyTypePoint, function(Property<OXTPoint>::set), "3,-4"), "3,-4");
	EXPECT_EQ(set(kOXTPropertyTypePoint, function(Property<OXTPoint>::set), "3"), "error");
	EXPECT_EQ(set(kOXTPropertyTypeRectangle, function(Property<OXTRectangle>::set), "1,2,31,42"), "1,2 30x40");
	EXPECT_EQ(set(kOXTPropertyTypeRectangle, function(Property<OXTRectangle>::set), "1,2,3"), "error");
	EXPECT_EQ(set(kOXTPropertyTypeRectangle32, function(Property<OXTRectangle32>::set), "-1,2,99999,70002"), "-1,2 100000x70000");
	EXPECT_EQ(set(kOXTPropertyTypeRectangle32, function(Property<OXTRectangle32>::set), "1,2,3"), error(EE_PROPERTY_NOTAINTQUAD));
	EXPECT_EQ(set(kOXTPropertyTypeInt16X2, function(Numbers<2>::set), "5,-6"), "5|-6");
	EXPECT_EQ(set(kOXTPropertyTypeInt16X2, function(Numbers<2>::set), "5"), error(EE_PROPERTY_NOTAINTPAIR));
	EXPECT_EQ(set(kOXTPropertyTypeInt16X4, function(Numbers<4>::set), "5,-6,7,8"), "5|-6|7|8");
	EXPECT_EQ(set(kOXTPropertyTypeInt16X4, function(Numbers<4>::set), "5,6,7"), error(EE_PROPERTY_NOTAINTQUAD));
	EXPECT_EQ(set(kOXTPropertyTypeInt32X4, function(Numbers<4>::set), "5,-6,7,80000"), "5|-6|7|80000");
	EXPECT_EQ(set(kOXTPropertyTypeInt32X4, function(Numbers<4>::set), "5,6,7"), error(EE_PROPERTY_NOTAINTQUAD));
	EXPECT_EQ(set(kOXTPropertyTypeArray, function(Property<OXTArrayRef>::set), *t_array), "array of 1");
	EXPECT_EQ(OXTValueGetRetainCount(*t_array), 1u);
	EXPECT_EQ(set(kOXTPropertyTypeRecord, function(set_any_value), "as it is"), "'as it is'");

	// A number that the script has worked out
	OXTExecValue t_number;
	t_number.type = kOXTExecValueTypeDouble;
	t_number.double_value = 12;
	EXPECT_EQ(store(kOXTPropertyTypeInt16, function(Property<integer_t>::set), t_number), "12");
	EXPECT_EQ(store(kOXTPropertyTypeOptionalUInt16, function(Property<uinteger_t>::set_optional), t_number), "12");
	EXPECT_EQ(store(kOXTPropertyTypeString, function(Property<OXTStringRef>::set), t_number), "'12'");
}

TEST_F(property_values, a_script_sets_a_text)
{
	OXTAutoStringRef t_text;
	ASSERT_TRUE(OXTStringFormat(&t_text, "one of its own"));
	EXPECT_EQ(set(kOXTPropertyTypeString, function(Property<OXTStringRef>::set), *t_text), "'one of its own'");
	EXPECT_EQ(set(kOXTPropertyTypeOptionalString, function(Property<OXTStringRef>::set), *t_text), "'one of its own'");
	EXPECT_EQ(set(kOXTPropertyTypeMixedOptionalString, function(Property<OXTStringRef>::set), *t_text), "'one of its own'");
	EXPECT_EQ(OXTValueGetRetainCount(*t_text), 1u);
	// (and an empty one is not the same as none)
	EXPECT_EQ(set(kOXTPropertyTypeString, function(Property<OXTStringRef>::set), ""), "''");
	EXPECT_EQ(set(kOXTPropertyTypeOptionalString, function(Property<OXTStringRef>::set), ""), "''");
	EXPECT_EQ(set(kOXTPropertyTypeMixedOptionalString, function(Property<OXTStringRef>::set), ""), "''");

	EXPECT_EQ(set(kOXTPropertyTypeBinaryString, function(Property<OXTDataRef>::set), "xyz"), "data 'xyz'");
	EXPECT_EQ(set(kOXTPropertyTypeName, function(Property<OXTNameRef>::set), "aName"), "name 'aName'");
}

TEST_F(property_values, a_script_sets_a_value_that_need_not_be_there)
{
	EXPECT_EQ(set(kOXTPropertyTypeOptionalBool, function(Property<bool>::set_optional), "true"), "true");
	EXPECT_EQ(set(kOXTPropertyTypeMixedOptionalBool, function(Property<bool>::set_optional), "no"), "error");
	EXPECT_EQ(set(kOXTPropertyTypeOptionalDouble, function(Property<double>::set_optional), "1.5"), "1.5");
	EXPECT_EQ(set(kOXTPropertyTypeOptionalDouble, function(Property<double>::set_optional), "x"), "error");
	EXPECT_EQ(set(kOXTPropertyTypeOptionalPoint, function(Property<OXTPoint>::set_optional), "3,4"), "3,4");
	EXPECT_EQ(set(kOXTPropertyTypeOptionalPoint, function(Property<OXTPoint>::set_optional), "3"), "error");
	EXPECT_EQ(set(kOXTPropertyTypeOptionalRectangle, function(Property<OXTRectangle>::set_optional), "1,2,31,42"), "1,2 30x40");
	EXPECT_EQ(set(kOXTPropertyTypeOptionalRectangle, function(Property<OXTRectangle>::set_optional), "1,2,3"), "error");
	EXPECT_EQ(set(kOXTPropertyTypeOptionalColor, function(Property<OXTColor>::set_optional), "0,255,0"), "0,65535,0");
	EXPECT_EQ(set(kOXTPropertyTypeOptionalColor, function(Property<OXTColor>::set_optional), "no colour"), "error");

	static const struct { OXTPropertyType type; const char *most, *too_much; } s_kinds[] =
	{
		{ kOXTPropertyTypeOptionalUInt8, "255", "256" },
		{ kOXTPropertyTypeMixedOptionalUInt8, "255", "256" },
		{ kOXTPropertyTypeOptionalUInt16, "65535", "65536" },
		{ kOXTPropertyTypeMixedOptionalUInt16, "65535", "65536" },
	};
	for (const auto& t_kind : s_kinds)
	{
		EXPECT_EQ(set(t_kind.type, function(Property<uinteger_t>::set_optional), t_kind.most), t_kind.most) << t_kind.type;
		EXPECT_EQ(set(t_kind.type, function(Property<uinteger_t>::set_optional), t_kind.too_much), error(EE_PROPERTY_NAN)) << t_kind.type;
		EXPECT_EQ(set(t_kind.type, function(Property<uinteger_t>::set_optional), "x"), error(EE_PROPERTY_NAN)) << t_kind.type;
		EXPECT_EQ(set(t_kind.type, function(Property<uinteger_t>::set_optional), ""), "none") << t_kind.type;
	}
	for (OXTPropertyType t_type : { kOXTPropertyTypeOptionalUInt32, kOXTPropertyTypeMixedOptionalUInt32 })
	{
		EXPECT_EQ(set(t_type, function(Property<uinteger_t>::set_optional), "70000"), "70000") << t_type;
		EXPECT_EQ(set(t_type, function(Property<uinteger_t>::set_optional), "x"), "error") << t_type;
		EXPECT_EQ(set(t_type, function(Property<uinteger_t>::set_optional), ""), "none") << t_type;
	}
	for (OXTPropertyType t_type : { kOXTPropertyTypeOptionalInt16, kOXTPropertyTypeMixedOptionalInt16 })
	{
		EXPECT_EQ(set(t_type, function(Property<integer_t>::set_optional), "-32768"), "-32768") << t_type;
		EXPECT_EQ(set(t_type, function(Property<integer_t>::set_optional), "32768"), error(EE_PROPERTY_NAN)) << t_type;
		EXPECT_EQ(set(t_type, function(Property<integer_t>::set_optional), "x"), error(EE_PROPERTY_NAN)) << t_type;
		EXPECT_EQ(set(t_type, function(Property<integer_t>::set_optional), ""), "none") << t_type;
	}
	EXPECT_EQ(set(kOXTPropertyTypeOptionalBool, function(Property<bool>::set_optional), ""), "none");
	EXPECT_EQ(set(kOXTPropertyTypeMixedOptionalBool, function(Property<bool>::set_optional), ""), "none");
	EXPECT_EQ(set(kOXTPropertyTypeOptionalDouble, function(Property<double>::set_optional), ""), "none");
	EXPECT_EQ(set(kOXTPropertyTypeOptionalPoint, function(Property<OXTPoint>::set_optional), ""), "none");
	EXPECT_EQ(set(kOXTPropertyTypeOptionalRectangle, function(Property<OXTRectangle>::set_optional), ""), "none");
	EXPECT_EQ(set(kOXTPropertyTypeOptionalColor, function(Property<OXTColor>::set_optional), ""), "none");

	// (an empty text is none only when nothing is known of the value yet)
	OXTExecValue t_empty;
	t_empty.type = kOXTExecValueTypeStringRef;
	t_empty.stringref_value = OXTValueRetain(kOXTEmptyString);
	EXPECT_EQ(store(kOXTPropertyTypeOptionalBool, function(Property<bool>::set_optional), t_empty), "error");
}

TEST_F(property_values, a_script_sets_a_word)
{
	for (OXTPropertyType t_type : { kOXTPropertyTypeEnum, kOXTPropertyTypeMixedEnum })
	{
		EXPECT_EQ(set(t_type, function(Property<intenum_t>::set), "PEAR", &s_fruit), "2") << t_type;
		// (one that only the engine gives)
		EXPECT_EQ(set(t_type, function(Property<intenum_t>::set), "fig", &s_fruit), error(EE_PROPERTY_BADENUMVALUE)) << t_type;
		EXPECT_EQ(set(t_type, function(Property<intenum_t>::set), "", &s_fruit), error(EE_PROPERTY_BADENUMVALUE)) << t_type;
	}
	for (OXTPropertyType t_type : { kOXTPropertyTypeOptionalEnum, kOXTPropertyTypeMixedOptionalEnum })
	{
		EXPECT_EQ(set(t_type, function(Property<intenum_t>::set_optional), "apple", &s_fruit), "1") << t_type;
		EXPECT_EQ(set(t_type, function(Property<intenum_t>::set_optional), "plum", &s_fruit), error(EE_PROPERTY_BADENUMVALUE)) << t_type;
		EXPECT_EQ(set(t_type, function(Property<intenum_t>::set_optional), "", &s_fruit), "none") << t_type;
	}
	// Words that it does not know are left out
	EXPECT_EQ(set(kOXTPropertyTypeSet, function(Property<intset_t>::set), "oil,sugar,salt", &s_topping), "9");
	EXPECT_EQ(set(kOXTPropertyTypeSet, function(Property<intset_t>::set), "", &s_topping), "0");
}

TEST_F(property_values, a_script_sets_a_list)
{
	EXPECT_EQ(set(kOXTPropertyTypeLinesOfString, function(Property<OXTStringRef>::set_list), "a\nb,c\n"), "'a'|'b,c'|''");
	for (OXTPropertyType t_type : { kOXTPropertyTypeItemsOfString, kOXTPropertyTypeMixedItemsOfString })
		EXPECT_EQ(set(t_type, function(Property<OXTStringRef>::set_list), "a,b\nc"), "'a'|'b\nc'") << t_type;
	EXPECT_EQ(set(kOXTPropertyTypeItemsOfString, function(Property<OXTStringRef>::set_list), ""), "none");

	// (nothing between two is 0, and nothing after the last is left out)
	EXPECT_EQ(set(kOXTPropertyTypeLinesOfLooseUInt, function(Property<uinteger_t>::set_list), "1\n\n70000\n"), "1|0|70000");
	for (OXTPropertyType t_type : { kOXTPropertyTypeItemsOfLooseUInt, kOXTPropertyTypeMixedItemsOfLooseUInt })
	{
		EXPECT_EQ(set(t_type, function(Property<uinteger_t>::set_list), "1,,70000,"), "1|0|70000") << t_type;
		EXPECT_EQ(set(t_type, function(Property<uinteger_t>::set_list), "1,x"), error(EE_PROPERTY_NAN)) << t_type;
		EXPECT_EQ(set(t_type, function(Property<uinteger_t>::set_list), ""), "none") << t_type;
	}
	EXPECT_EQ(set(kOXTPropertyTypeLinesOfLooseDouble, function(Property<double>::set_list), "0.5\n\n2\n"), "0.5|0|2");
	EXPECT_EQ(set(kOXTPropertyTypeLinesOfLooseDouble, function(Property<double>::set_list), "0.5\nx"), error(EE_PROPERTY_NAN));

	EXPECT_EQ(set(kOXTPropertyTypeLinesOfPoint, function(Property<OXTPoint>::set_list), "1,2\n\n-3,4\n"), "1,2|-32768,-32768|-3,4");
	EXPECT_EQ(set(kOXTPropertyTypeLinesOfPoint, function(Property<OXTPoint>::set_list), ""), "none");
	// The points of a graphic can also have a space or nothing at all between them
	EXPECT_EQ(set(kOXTPropertyTypeLegacyPoints, function(Property<OXTPoint>::set_list), "1,2 -3,4\n5,6"), "1,2|-3,4|5,6");
	EXPECT_EQ(set(kOXTPropertyTypeLegacyPoints, function(Property<OXTPoint>::set_list), ""), "none");

	// An array is no points
	OXTAutoArrayRef t_array;
	ASSERT_TRUE(OXTArrayCreateMutable(&t_array));
	ASSERT_TRUE(OXTArrayStoreValueAtIndex(*t_array, 1, OXTSTR("1,2")));
	for (OXTPropertyType t_type : { kOXTPropertyTypeLinesOfPoint, kOXTPropertyTypeLegacyPoints })
		EXPECT_EQ(set(t_type, function(Property<OXTPoint>::set_list), *t_array), "none") << t_type;
}

TEST_F(property_values, a_script_sets_what_reads_itself)
{
	for (OXTPropertyType t_type : { kOXTPropertyTypeCustom, kOXTPropertyTypeMixedCustom })
	{
		s_parcel_is_fine = true;
		EXPECT_EQ(set(t_type, function(set_parcel), "tea", &s_parcel), "'tea'") << t_type;
		EXPECT_EQ(s_parcels, 0) << t_type;
		s_parcel_is_fine = false;
		EXPECT_EQ(set(t_type, function(set_parcel), "tea", &s_parcel), error(EE_PROPERTY_NAS)) << t_type;
		EXPECT_EQ(s_parcels, 0) << t_type;
	}
}
