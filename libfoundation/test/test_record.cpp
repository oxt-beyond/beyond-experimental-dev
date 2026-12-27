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


// Records: values with names and types (MCRecordRef), which is what an array is
// made into for an extension that takes a record.

#include "gtest/gtest.h"

#include "foundation.h"
#include "foundation-auto.h"

// "one" is a text, "two" is a number, "three" can be anything
class RecordTest: public ::testing::Test
{
protected:
    MCAutoTypeInfoRef m_type;
    MCAutoStringRef m_text;
    MCAutoNumberRef m_number;

    void SetUp(void) override
    {
        MCRecordTypeFieldInfo t_fields[] =
        {
            {MCNAME("one"), kMCStringTypeInfo},
            {MCNAME("two"), kMCNumberTypeInfo},
            {MCNAME("three"), kMCAnyTypeInfo},
        };
        MCAutoTypeInfoRef t_type;
        ASSERT_TRUE(MCRecordTypeInfoCreate(t_fields, 3, &t_type));
        ASSERT_TRUE(MCNamedTypeInfoCreate(MCNAME("org.example.test.record"), &m_type));
        ASSERT_TRUE(MCNamedTypeInfoBind(*m_type, *t_type));
        ASSERT_TRUE(MCStringFormat(&m_text, "text %d", 1));
        ASSERT_TRUE(MCNumberCreateWithInteger(2, &m_number));
    }

    void TearDown(void) override
    {
        MCErrorReset();
        EXPECT_TRUE(MCNamedTypeInfoUnbind(*m_type));
    }

    bool Create(MCRecordRef& r_record)
    {
        MCValueRef t_values[] = {*m_text, *m_number, kMCTrue};
        return MCRecordCreate(*m_type, t_values, 3, r_record);
    }

    static MCValueRef Fetch(MCRecordRef p_record, MCNameRef p_field)
    {
        MCValueRef t_value;
        return MCRecordFetchValue(p_record, p_field, t_value) ? t_value : nullptr;
    }
};

TEST_F(RecordTest, has_the_values_it_is_made_with)
{
    MCAutoValueRefBase<MCRecordRef> t_record;
    ASSERT_TRUE(Create(&t_record));
    EXPECT_FALSE(MCRecordIsMutable(*t_record));
    EXPECT_EQ(*m_text, Fetch(*t_record, MCNAME("one")));
    EXPECT_EQ(*m_number, Fetch(*t_record, MCNAME("TWO")));
    EXPECT_EQ(kMCTrue, Fetch(*t_record, MCNAME("three")));
    EXPECT_EQ(nullptr, Fetch(*t_record, MCNAME("four")));

    uintptr_t t_iterator = 0;
    MCNameRef t_field;
    MCValueRef t_value;
    ASSERT_TRUE(MCRecordIterate(*t_record, t_iterator, t_field, t_value));
    EXPECT_TRUE(MCNameIsEqualToCaseless(t_field, MCNAME("one")));
    EXPECT_EQ(*m_text, t_value);
    ASSERT_TRUE(MCRecordIterate(*t_record, t_iterator, t_field, t_value));
    ASSERT_TRUE(MCRecordIterate(*t_record, t_iterator, t_field, t_value));
    EXPECT_EQ(kMCTrue, t_value);
    EXPECT_FALSE(MCRecordIterate(*t_record, t_iterator, t_field, t_value));
}

TEST_F(RecordTest, refuses_values_of_other_types)
{
    MCAutoValueRefBase<MCRecordRef> t_record;
    MCValueRef t_values[] = {*m_number, *m_number, kMCTrue};
    EXPECT_FALSE(MCRecordCreate(*m_type, t_values, 3, &t_record));
    EXPECT_TRUE(MCErrorIsPending());
    MCErrorReset();

    // and too few of them
    t_values[0] = *m_text;
    EXPECT_FALSE(MCRecordCreate(*m_type, t_values, 2, &t_record));
    EXPECT_TRUE(MCErrorIsPending());
    MCErrorReset();

    ASSERT_TRUE(MCRecordCreateMutable(*m_type, &t_record));
    EXPECT_FALSE(MCRecordStoreValue(*t_record, MCNAME("two"), *m_text));
    MCErrorReset();
    EXPECT_FALSE(MCRecordStoreValue(*t_record, MCNAME("four"), *m_text));
    EXPECT_EQ(kMCNull, Fetch(*t_record, MCNAME("two")));
}

TEST_F(RecordTest, copies)
{
    MCAutoValueRefBase<MCRecordRef> t_mutable;
    ASSERT_TRUE(MCRecordCreateMutable(*m_type, &t_mutable));
    ASSERT_TRUE(MCRecordStoreValue(*t_mutable, MCNAME("one"), *m_text));

    // The two others are still null, which their types don't allow
    MCAutoValueRefBase<MCRecordRef> t_copy, t_mutable_copy, t_same;
    ASSERT_TRUE(MCRecordCopy(*t_mutable, &t_copy));
    ASSERT_TRUE(MCRecordMutableCopy(*t_mutable, &t_mutable_copy));
    EXPECT_FALSE(MCRecordIsMutable(*t_copy));
    EXPECT_TRUE(MCRecordIsMutable(*t_mutable_copy));
    EXPECT_TRUE(MCValueIsEqualTo(*t_mutable, *t_copy));
    EXPECT_TRUE(MCValueIsEqualTo(*t_mutable, *t_mutable_copy));
    EXPECT_EQ(MCValueHash(*t_mutable), MCValueHash(*t_copy));

    ASSERT_TRUE(MCRecordStoreValue(*t_mutable, MCNAME("two"), *m_number));
    EXPECT_EQ(kMCNull, Fetch(*t_copy, MCNAME("two")));
    EXPECT_EQ(kMCNull, Fetch(*t_mutable_copy, MCNAME("two")));
    EXPECT_FALSE(MCValueIsEqualTo(*t_mutable, *t_copy));

    ASSERT_TRUE(MCRecordCopy(*t_copy, &t_same));
    EXPECT_EQ(*t_copy, *t_same);

    // One that something else holds stays as it is
    MCValueRetain(*t_mutable);
    MCAutoValueRefBase<MCRecordRef> t_released;
    ASSERT_TRUE(MCRecordCopyAndRelease(*t_mutable, &t_released));
    EXPECT_NE(*t_mutable, *t_released);
    EXPECT_TRUE(MCRecordIsMutable(*t_mutable));
    EXPECT_EQ(1u, MCValueGetRetainCount(*t_mutable));
    EXPECT_TRUE(MCValueIsEqualTo(*t_mutable, *t_released));
}

TEST_F(RecordTest, lets_go_of_the_value_that_was_there)
{
    uindex_t t_count = MCValueGetRetainCount(*m_text);
    {
        MCAutoValueRefBase<MCRecordRef> t_record;
        ASSERT_TRUE(MCRecordCreateMutable(*m_type, &t_record));
        ASSERT_TRUE(MCRecordStoreValue(*t_record, MCNAME("one"), *m_text));
        EXPECT_EQ(t_count + 1, MCValueGetRetainCount(*m_text));
        // (also when it is the same)
        ASSERT_TRUE(MCRecordStoreValue(*t_record, MCNAME("one"), *m_text));
        EXPECT_EQ(t_count + 1, MCValueGetRetainCount(*m_text));
        ASSERT_TRUE(MCRecordStoreValue(*t_record, MCNAME("one"), kMCEmptyString));
        EXPECT_EQ(t_count, MCValueGetRetainCount(*m_text));
        ASSERT_TRUE(MCRecordStoreValue(*t_record, MCNAME("three"), *m_text));
    }
    EXPECT_EQ(t_count, MCValueGetRetainCount(*m_text));
}

TEST_F(RecordTest, becomes_an_array_and_an_array_becomes_one)
{
    MCAutoValueRefBase<MCRecordRef> t_record, t_again;
    ASSERT_TRUE(Create(&t_record));
    MCAutoArrayRef t_array;
    ASSERT_TRUE(MCRecordEncodeAsArray(*t_record, &t_array));
    EXPECT_EQ(3u, MCArrayGetCount(*t_array));
    MCValueRef t_value;
    ASSERT_TRUE(MCArrayFetchValue(*t_array, false, MCNAME("two"), t_value));
    EXPECT_EQ(*m_number, t_value);

    ASSERT_TRUE(MCRecordDecodeFromArray(*t_array, *m_type, &t_again));
    EXPECT_FALSE(MCRecordIsMutable(*t_again));
    EXPECT_TRUE(MCValueIsEqualTo(*t_record, *t_again));

    // Not without a value for each field
    MCAutoArrayRef t_less;
    ASSERT_TRUE(MCArrayMutableCopy(*t_array, &t_less));
    ASSERT_TRUE(MCArrayRemoveValue(*t_less, false, MCNAME("one")));
    MCAutoValueRefBase<MCRecordRef> t_none;
    EXPECT_FALSE(MCRecordDecodeFromArray(*t_less, *m_type, &t_none));
}
