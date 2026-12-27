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

// Errors (MCErrorRef): what they say, and which one is the last that was thrown.

#include "gtest/gtest.h"

#include "foundation.h"
#include "foundation-auto.h"

#include <string>

static std::string Message(MCErrorRef p_error)
{
	MCAutoStringRefAsUTF8String t_utf8;
	EXPECT_TRUE(t_utf8.Lock(MCErrorGetMessage(p_error)));
	return std::string(*t_utf8, t_utf8.Size());
}

static std::string Said(const char *p_format)
{
	MCAutoStringRef t_format;
	MCAutoErrorRef t_error;
	EXPECT_TRUE(MCStringCreateWithCString(p_format, &t_format));
	EXPECT_TRUE(MCErrorCreateWithMessageS(&t_error, kMCGenericErrorTypeInfo, *t_format,
			"what", MCSTR("file"), "count", kMCMinusOne, "none", nullptr, nullptr));
	return Message(*t_error);
}

TEST(error, says_what_it_was_given)
{
	EXPECT_EQ(Said("the %{what} is %{count}%%"), "the file is -1%");
	EXPECT_EQ(Said("%{what}%{WHAT}"), "filefile");
	EXPECT_EQ(Said("[%{none}][%{other}][%{}]"), "[][][]");
	EXPECT_EQ(Said(""), "");
	EXPECT_EQ(Said("%"), "%");
	EXPECT_EQ(Said("%{"), "%{");
	EXPECT_EQ(Said("50% of {what}"), "50% of {what}");
	EXPECT_EQ(Said("no end: %{what"), "no end: what");

	MCAutoErrorRef t_error, t_plain, t_out_of_memory;
	ASSERT_TRUE(MCErrorCreateS(&t_error, kMCGenericErrorTypeInfo, "reason", MCSTR("that is why"), nullptr));
	EXPECT_EQ(Message(*t_error), "that is why");
	MCValueRef t_reason;
	ASSERT_TRUE(MCArrayFetchValue(MCErrorGetInfo(*t_error), false, MCNAME("reason"), t_reason));
	EXPECT_TRUE(MCValueIsEqualTo(t_reason, MCSTR("that is why")));
	EXPECT_TRUE(MCNameIsEqualToCaseless(MCErrorGetDomain(*t_error), MCNAME("runtime")));

	ASSERT_TRUE(MCErrorCreate(kMCGenericErrorTypeInfo, nullptr, &t_plain));
	EXPECT_EQ(Message(*t_plain), "");
	EXPECT_EQ(MCErrorGetInfo(*t_plain), nullptr);

	// as text it is its message, and it equals the others of its kind
	MCAutoStringRef t_description;
	ASSERT_TRUE(MCValueCopyDescription(*t_error, &t_description));
	EXPECT_TRUE(MCStringIsEqualToCString(*t_description, "that is why", kMCStringOptionCompareExact));
	EXPECT_TRUE(MCValueIsEqualTo(*t_error, *t_plain));
	EXPECT_EQ(MCValueHash(*t_error), MCValueHash(*t_plain));
	ASSERT_TRUE(MCErrorCreate(kMCOutOfMemoryErrorTypeInfo, nullptr, &t_out_of_memory));
	EXPECT_FALSE(MCValueIsEqualTo(*t_error, *t_out_of_memory));
}

TEST(error, the_last_one)
{
	MCErrorReset();
	EXPECT_FALSE(MCErrorIsPending());
	EXPECT_EQ(MCErrorPeek(), nullptr);
	MCAutoErrorRef t_none;
	EXPECT_FALSE(MCErrorCatch(&t_none));

	EXPECT_FALSE(MCErrorThrowGeneric(MCSTR("one")));
	EXPECT_FALSE(MCErrorThrowGenericWithMessage(MCSTR("%{number}!"), "number", MCSTR("two"), nullptr));
	ASSERT_TRUE(MCErrorIsPending());
	EXPECT_EQ(Message(MCErrorPeek()), "two!");

	// The same one once more. It was released before it was kept.
	EXPECT_FALSE(MCErrorThrow(MCErrorPeek()));
	EXPECT_EQ(Message(MCErrorPeek()), "two!");
	{
		MCAutoErrorRef t_error;
		ASSERT_TRUE(MCErrorCatch(&t_error));
		EXPECT_EQ(Message(*t_error), "two!");
		EXPECT_FALSE(MCErrorIsPending());
	}

	EXPECT_FALSE(MCErrorThrowUnimplemented(MCSTR("not here")));
	EXPECT_EQ(Message(MCErrorPeek()), "not here");
	EXPECT_FALSE(MCErrorThrowUnboundType(kMCGenericErrorTypeInfo));
	EXPECT_EQ(Message(MCErrorPeek()), "attempt to use unbound named type livecode.lang.GenericError");
	EXPECT_FALSE(MCErrorThrowOutOfMemory());
	EXPECT_EQ(Message(MCErrorPeek()), "out of memory");
	MCErrorReset();
	EXPECT_FALSE(MCErrorIsPending());
}

TEST(error, where_it_was)
{
	MCAutoErrorRef t_error;
	ASSERT_TRUE(MCErrorCreateS(&t_error, kMCGenericErrorTypeInfo, "reason", MCSTR("x"), nullptr));
	EXPECT_EQ(MCErrorGetDepth(*t_error), 0u);
	EXPECT_EQ(MCErrorGetTargetAtLevel(*t_error, 0), nullptr);
	EXPECT_EQ(MCErrorGetRowAtLevel(*t_error, 0), 0u);
	for (uindex_t i = 0; i < 4; i++)
	{
		MCAutoNumberRef t_target;
		ASSERT_TRUE(MCNumberCreateWithUnsignedInteger(i, &t_target));
		ASSERT_TRUE(MCErrorUnwind(*t_error, *t_target, 10 + i, 20 + i));
	}
	EXPECT_EQ(MCErrorGetDepth(*t_error), 4u);
	for (uindex_t i = 0; i < 4; i++)
	{
		EXPECT_EQ(MCNumberFetchAsUnsignedInteger(static_cast<MCNumberRef>(MCErrorGetTargetAtLevel(*t_error, i))), i);
		EXPECT_EQ(MCErrorGetRowAtLevel(*t_error, i), 10 + i);
		EXPECT_EQ(MCErrorGetColumnAtLevel(*t_error, i), 20 + i);
	}
	for (uindex_t t_level : { 4u, 5u, UINDEX_MAX })
	{
		EXPECT_EQ(MCErrorGetTargetAtLevel(*t_error, t_level), nullptr);
		EXPECT_EQ(MCErrorGetRowAtLevel(*t_error, t_level), 0u);
		EXPECT_EQ(MCErrorGetColumnAtLevel(*t_error, t_level), 0u);
	}
}
