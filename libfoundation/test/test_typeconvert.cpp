/*                                                                     -*-C++-*-
 * Copyright (C) 2016 LiveCode Ltd.
 *
 * This file is part of LiveCode.
 *
 * LiveCode is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License v3 as published
 * by the Free Software Foundation.
 *
 * LiveCode is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with LiveCode.  If not see
 * <http://www.gnu.org/licenses/>.
 */

/* Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
   (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
   Seth Morrow (2026); its Git history and CHANGELOG.md say what changed. */

#include "gtest/gtest.h"

#include "foundation.h"
#include "foundation-auto.h"

#include <cmath>
#include <string>
#include <vector>

TEST(typeconvert, narrowcast)
{
    /* OXTNarrowCast never does any checking */
    EXPECT_EQ(OXTNarrowCast<int>(4.0), 4);
    EXPECT_EQ(OXTNarrowCast<int>(4.5), 4);
}

TEST(typeconvert, narrow)
{
    uint8_t dummy_uint8_t = 0;
    EXPECT_TRUE(OXTNarrow(INT8_MAX, dummy_uint8_t));
    EXPECT_EQ(dummy_uint8_t, INT8_MAX);
    EXPECT_FALSE(OXTNarrow(UINT8_MAX + 1, dummy_uint8_t));
    EXPECT_EQ(dummy_uint8_t, INT8_MAX); /* Unmodified */
    EXPECT_FALSE(OXTNarrow(INT8_MIN, dummy_uint8_t));
    EXPECT_EQ(dummy_uint8_t, INT8_MAX); /* Unmodified */

    int dummy_int_t = 0;
    EXPECT_TRUE(OXTNarrow(3.0, dummy_int_t));
    EXPECT_EQ(dummy_int_t, 3);
    EXPECT_FALSE(OXTNarrow(-1.5, dummy_int_t));
    EXPECT_EQ(dummy_int_t, 3); /* Unmodified */
}

TEST(typeconvert, string_integer)
//
// Checks string-to-integer conversion
//
{
	integer_t t_value;

	t_value = 0;
	EXPECT_FALSE(OXTTypeConvertStringToLongInteger(kOXTEmptyString, t_value));
	EXPECT_EQ(t_value, 0);

	t_value = 0;
	EXPECT_TRUE(OXTTypeConvertStringToLongInteger(OXTSTR("42"), t_value));
	EXPECT_EQ(t_value, 42);

	t_value = 0;
	EXPECT_TRUE(OXTTypeConvertStringToLongInteger(OXTSTR("0x42"), t_value));
	EXPECT_EQ(t_value, 0x42);

	t_value = 0;
	EXPECT_FALSE(OXTTypeConvertStringToLongInteger(OXTSTR("42 43"), t_value));
	EXPECT_EQ(t_value, 0);

	t_value = 0;
	EXPECT_TRUE(OXTTypeConvertStringToLongInteger(OXTSTR(" 42 "), t_value));
	EXPECT_EQ(t_value, 42);

	t_value = 0;
	EXPECT_TRUE(OXTTypeConvertStringToLongInteger(OXTSTR("+42"), t_value));
	EXPECT_EQ(t_value, 42);

	t_value = 0;
	EXPECT_TRUE(OXTTypeConvertStringToLongInteger(OXTSTR("-42"), t_value));
	EXPECT_EQ(t_value, -42);

	t_value = 0;
	EXPECT_FALSE(OXTTypeConvertStringToLongInteger(OXTSTR("0x"), t_value));
	EXPECT_EQ(t_value, 0);

	// OXT-Beyond: of more than eight digits, a number with 0x keeps the last 32 bits. (It
	// grew past the end of its type on the way, which C++ does not allow.)
	static const struct { const char *text; integer_t value; } s_long[] =
	{
		{ "0x7fffffff", INTEGER_MAX },
		{ "0x80000000", INTEGER_MIN },
		{ "-0x80000000", INTEGER_MIN },
		{ "0xffffffff", -1 },
		{ "-0xffffffff", 1 },
		{ "0x100000000", 0 },
		{ "0x123456789", 0x23456789 },
		{ "0xfedcba9876543210", 0x76543210 },
	};
	for (const auto& t_long : s_long)
	{
		OXTAutoStringRef t_text;
		ASSERT_TRUE(OXTStringCreateWithCString(t_long.text, &t_text));
		t_value = 7;
		EXPECT_TRUE(OXTTypeConvertStringToLongInteger(*t_text, t_value)) << t_long.text;
		EXPECT_EQ(t_value, t_long.value) << t_long.text;
	}
}

TEST(typeconvert, string_real)
//
// Checks string-to-integer conversion
//
{
	real64_t t_value;

	t_value = 0;
	EXPECT_FALSE(OXTTypeConvertStringToReal(kOXTEmptyString, t_value, false));
	EXPECT_EQ(t_value, 0);

	t_value = 0;
	EXPECT_TRUE(OXTTypeConvertStringToReal(OXTSTR("42"), t_value, false));
	EXPECT_EQ(t_value, 42);

	t_value = 0;
	EXPECT_TRUE(OXTTypeConvertStringToReal(OXTSTR("0x42"), t_value, false));
	EXPECT_EQ(t_value, 0x42);

	t_value = 0;
	EXPECT_FALSE(OXTTypeConvertStringToReal(OXTSTR("42 43"), t_value, false));
	EXPECT_EQ(t_value, 0);

	t_value = 0;
	EXPECT_TRUE(OXTTypeConvertStringToReal(OXTSTR(" 42 "), t_value, false));
	EXPECT_EQ(t_value, 42);

	t_value = 0;
	EXPECT_TRUE(OXTTypeConvertStringToReal(OXTSTR("+42"), t_value, false));
	EXPECT_EQ(t_value, 42);

	t_value = 0;
	EXPECT_TRUE(OXTTypeConvertStringToReal(OXTSTR("-42"), t_value, false));
	EXPECT_EQ(t_value, -42);

	t_value = 0;
	EXPECT_FALSE(OXTTypeConvertStringToReal(OXTSTR("0x"), t_value, false));
	EXPECT_EQ(t_value, 0);
}

static OXTStringRef in_16_bits(OXTStringRef p_native)
{
	OXTStringRef t_string;
	const unichar_t t_snowman = 0x2603;
	EXPECT_TRUE(OXTStringMutableCopy(p_native, t_string));
	EXPECT_TRUE(OXTStringAppendChars(t_string, &t_snowman, 1));
	EXPECT_TRUE(OXTStringRemove(t_string, OXTRangeMake(OXTStringGetLength(p_native), 1)));
	EXPECT_FALSE(OXTStringIsNative(t_string));
	return t_string;
}

TEST(typeconvert, number_in_16_bits)
//
// A text is the same number, or none, if it is held in 16 bits a character, as
// it is when a character that is not native was in it before. (It was none.)
//
{
	std::vector<std::string> t_texts = {
		"42", " 42 ", "+42", "-42", "4 2", "42 43", "- 42", "-", "- ", "+", "0x42", "0x", "0X1f", "0x1g", "1e3",
		"1e", "e1", "1E-3 ", "1.5", ".5", "5.", ".", "1.0 ", "1.0 1", "1..5", "inf", " INF ", "infinity", "in",
		"nan", "NaN", "nan(abc)", "nan (abc)", "none", "ten", "x", "0x1p3", "1,5", "1;", "\t7\r\n",
		// (what is a number of these depends on the system)
		"nan(a c)", " -nan( 0x1 2 ) ", "nan(a c) 7", "nan(a c)7", "nan(a c", "nan(x y)", "nan( )", "nan()", "nan((1 2))",
		"inf(1 2)", "1(1 2)", "(1 2)", "nan(1 2)(3 4)", "nan)1 2(",
		"7\n8", " ", "\n", "", "99999999999", "-99999999999 ", "1e999", "--1", "+-1", "00000000000000000012",
		std::string(400, '0') + "7", std::string(400, '7'), std::string(400, ' ') + "7", "7" + std::string(400, ' '),
		std::string("7\0", 2), std::string("7 \0", 3), std::string("7 \0 ", 4), std::string("7 \0" "8", 4),
		std::string("7.0\0", 4), std::string("7.0\0" "8", 5), std::string("\0" "7", 2), std::string("\0", 1),
	};
	// Each character before, in and after a number and alone
	for (int i = 0; i < 256; i++)
	{
		std::string t_char(1, char(i));
		t_texts.insert(t_texts.end(), {t_char, t_char + "7", "7" + t_char, "7" + t_char + "7", "7 " + t_char});
	}

	for (const std::string& t_text : t_texts)
	{
		SCOPED_TRACE(::testing::PrintToString(t_text));
		OXTAutoStringRef t_native, t_other;
		ASSERT_TRUE(OXTStringCreateWithNativeChars((const char_t *)t_text.data(), uindex_t(t_text.size()), &t_native));
		t_other.Give(in_16_bits(*t_native));

		for (bool t_octals : {false, true})
		{
			real64_t t_expected = -1, t_real = -1;
			bool t_is_number = OXTTypeConvertStringToReal(*t_native, t_expected, t_octals);
			EXPECT_EQ(OXTTypeConvertStringToReal(*t_other, t_real, t_octals), t_is_number);
			if (std::isnan(t_expected))
			{
				EXPECT_TRUE(std::isnan(t_real));
			}
			else
			{
				EXPECT_EQ(t_real, t_expected);
			}
		}

		integer_t t_expected = -1, t_integer = -1;
		bool t_is_integer = OXTTypeConvertStringToLongInteger(*t_native, t_expected);
		EXPECT_EQ(OXTTypeConvertStringToLongInteger(*t_other, t_integer), t_is_integer);
		EXPECT_EQ(t_integer, t_expected);

		// With a character that is not native it is no number
		const unichar_t t_snowman = 0x2603;
		OXTStringRef t_none = *t_other;
		real64_t t_none_real;
		EXPECT_TRUE(OXTStringAppendChars(t_none, &t_snowman, 1));
		EXPECT_FALSE(OXTTypeConvertStringToReal(t_none, t_none_real, false));
		EXPECT_FALSE(OXTTypeConvertStringToLongInteger(t_none, t_integer));
	}
}
