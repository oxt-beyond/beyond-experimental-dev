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

#include "gtest/gtest.h"

#include "foundation.h"
#include "foundation-auto.h"

#include <limits>
#include <vector>

/* The function pointer of a handler: C code that is given one calls the
 * handler (a "callback"), as xTalk Builder code asks for with a foreign handler
 * type (foundation-handler.cpp). */

typedef MCAutoValueRefBase<MCHandlerRef> MCAutoHandlerRef;
typedef MCAutoValueRefBase<MCForeignValueRef> MCAutoForeignValueRef;

/* A handler for the tests: it answers with a value of its own, if it has one,
 * else with its last argument, and if it has none, with a number; or it fails. */
struct TestHandler
{
    int32_t number;
    bool fails;
    MCValueRef value;
};

static void test_handler_release(void *p_context)
{
}

static bool test_handler_invoke(void *p_context, MCValueRef *p_arguments, uindex_t p_argument_count, MCValueRef& r_value)
{
    TestHandler *t_handler = static_cast<TestHandler *>(p_context);
    if (t_handler->fails)
        return MCErrorThrowGeneric(MCSTR("the handler fails"));
    if (t_handler->value != nil || p_argument_count != 0)
    {
        r_value = MCValueRetain(t_handler->value != nil ? t_handler->value : p_arguments[p_argument_count - 1]);
        return true;
    }
    return MCNumberCreateWithInteger(t_handler->number, reinterpret_cast<MCNumberRef&>(r_value));
}

static const MCHandlerCallbacks kTestHandlerCallbacks =
{
    sizeof(TestHandler),
    test_handler_release,
    test_handler_invoke,
    nil,
    nil,
};

/* The function pointer of a handler with <p_parameters>, which stays good as
 * long as <r_handler> */
static void *create_function(const std::vector<MCTypeInfoRef>& p_parameters, MCTypeInfoRef p_return,
                             TestHandler p_context, MCAutoHandlerRef& r_handler)
{
    std::vector<MCHandlerTypeFieldInfo> t_fields;
    for (MCTypeInfoRef t_type : p_parameters)
        t_fields.push_back({t_type, kMCHandlerTypeFieldModeIn});
    MCAutoTypeInfoRef t_type;
    void *t_function = nil;
    if (!MCHandlerTypeInfoCreate(t_fields.data(), t_fields.size(), p_return, &t_type) ||
        !MCHandlerCreate(*t_type, &kTestHandlerCallbacks, &p_context, &r_handler) ||
        !MCHandlerGetFunctionPtr(*r_handler, t_function))
        return nil;
    return t_function;
}

/* The function is made while the program runs. (Clang's check of what a
 * function pointer points to looks for a mark that such a one cannot have.) */
#if defined(__clang__)
#define TEST_CALLS_MADE_CODE __attribute__((no_sanitize("undefined")))
#else
#define TEST_CALLS_MADE_CODE
#endif

template <typename Function, typename... Arguments>
TEST_CALLS_MADE_CODE
static auto call(void *p_function, Arguments... p_arguments) -> decltype(reinterpret_cast<Function *>(p_function)(p_arguments...))
{
    return reinterpret_cast<Function *>(p_function)(p_arguments...);
}

/* A handler with one argument of a type that returns it. Whoever calls it may
 * use the whole register that an integer smaller than an int comes back in, so
 * the function is called as one that returns an int, too. */
template <typename T>
static void check_whole_number(MCTypeInfoRef p_type)
{
    MCAutoHandlerRef t_handler;
    void *t_function = create_function({p_type}, p_type, {0, false, nil}, t_handler);
    ASSERT_NE(t_function, nullptr);
    for (T t_value : {T(0), T(1), T(100), std::numeric_limits<T>::max(), std::numeric_limits<T>::min(), T(-1)})
    {
        EXPECT_EQ(call<T(T)>(t_function, t_value), t_value);
        if (sizeof(T) < sizeof(int))
        {
            EXPECT_EQ(call<int(T)>(t_function, t_value), int(t_value));
        }
    }
}

TEST(handler, function_ptr_whole_numbers)
{
    check_whole_number<int8_t>(kMCSInt8TypeInfo);
    check_whole_number<uint8_t>(kMCUInt8TypeInfo);
    check_whole_number<int16_t>(kMCSInt16TypeInfo);
    check_whole_number<uint16_t>(kMCUInt16TypeInfo);
    check_whole_number<int32_t>(kMCSInt32TypeInfo);
    check_whole_number<uint32_t>(kMCUInt32TypeInfo);
}

TEST(handler, function_ptr_booleans)
{
    MCAutoHandlerRef t_handler;
    void *t_function = create_function({kMCCBoolTypeInfo}, kMCCBoolTypeInfo, {0, false, nil}, t_handler);
    ASSERT_NE(t_function, nullptr);
    EXPECT_TRUE(call<bool(bool)>(t_function, true));
    EXPECT_FALSE(call<bool(bool)>(t_function, false));
    EXPECT_EQ(call<int(bool)>(t_function, true), 1);
    EXPECT_EQ(call<int(bool)>(t_function, false), 0);
}

TEST(handler, function_ptr_real_numbers)
{
    MCAutoHandlerRef t_double;
    void *t_function = create_function({kMCDoubleTypeInfo}, kMCDoubleTypeInfo, {0, false, nil}, t_double);
    ASSERT_NE(t_function, nullptr);
    EXPECT_EQ(call<double(double)>(t_function, -1234.5), -1234.5);

    MCAutoHandlerRef t_float;
    t_function = create_function({kMCFloatTypeInfo}, kMCFloatTypeInfo, {0, false, nil}, t_float);
    ASSERT_NE(t_function, nullptr);
    EXPECT_EQ(call<float(float)>(t_function, 0.25f), 0.25f);
}

TEST(handler, function_ptr_pointers)
{
    MCAutoHandlerRef t_handler;
    void *t_function = create_function({kMCPointerTypeInfo}, kMCPointerTypeInfo, {0, false, nil}, t_handler);
    ASSERT_NE(t_function, nullptr);
    int t_int;
    EXPECT_EQ(call<void *(void *)>(t_function, &t_int), &t_int);
    // (a pointer that is null is nothing to the handler)
    EXPECT_EQ(call<void *(void *)>(t_function, nullptr), nullptr);
}

/* What a handler returns can be a foreign value, as what a comparison gives
 * is: of the type that the function returns, or of one that is bridged to the
 * same type */
template <typename From, typename To>
static void check_foreign_result(MCTypeInfoRef p_from, From p_value, MCTypeInfoRef p_to, To p_expected)
{
    MCAutoForeignValueRef t_value;
    ASSERT_TRUE(MCForeignValueCreate(p_from, &p_value, &t_value));
    MCAutoHandlerRef t_handler;
    void *t_function = create_function({}, p_to, {0, false, *t_value}, t_handler);
    ASSERT_NE(t_function, nullptr);
    EXPECT_EQ(call<To()>(t_function), p_expected);
}

TEST(handler, function_ptr_foreign_results)
{
    check_foreign_result(kMCCBoolTypeInfo, true, kMCCBoolTypeInfo, true);
    check_foreign_result(kMCCBoolTypeInfo, false, kMCCBoolTypeInfo, false);
    check_foreign_result(kMCCBoolTypeInfo, true, kMCBoolTypeInfo, true);
    check_foreign_result(kMCCBoolTypeInfo, false, kMCBoolTypeInfo, false);
    check_foreign_result(kMCSIntTypeInfo, -5, kMCSIntTypeInfo, -5);
    check_foreign_result(kMCUInt8TypeInfo, uint8_t(200), kMCSInt16TypeInfo, int16_t(200));
    check_foreign_result(kMCDoubleTypeInfo, 0.5, kMCFloatTypeInfo, 0.5f);
    check_foreign_result(kMCSInt64TypeInfo, int64_t(1) << 40, kMCDoubleTypeInfo, double(int64_t(1) << 40));

    // and of a function that returns a value of the engine's
    int t_minus_seven = -7;
    MCAutoForeignValueRef t_value;
    ASSERT_TRUE(MCForeignValueCreate(kMCSIntTypeInfo, &t_minus_seven, &t_value));
    MCAutoHandlerRef t_handler;
    void *t_function = create_function({}, kMCNumberTypeInfo, {0, false, *t_value}, t_handler);
    ASSERT_NE(t_function, nullptr);
    MCAutoNumberRef t_number;
    t_number.Give(call<MCNumberRef()>(t_function));
    ASSERT_TRUE(*t_number != nil && MCValueGetTypeCode(*t_number) == kMCValueTypeCodeNumber);
    EXPECT_EQ(MCNumberFetchAsInteger(*t_number), -7);
}

/* As many arguments as a handler with a function pointer can have, more than
 * any processor passes in registers */
TEST(handler, function_ptr_many_arguments)
{
    std::vector<MCTypeInfoRef> t_types;
    for (int i = 0; i < 5; i++)
        t_types.insert(t_types.end(), {kMCSInt32TypeInfo, kMCDoubleTypeInfo, kMCUInt8TypeInfo});
    t_types.push_back(kMCSInt16TypeInfo);
    ASSERT_EQ(t_types.size(), 16u);

    MCAutoHandlerRef t_handler;
    void *t_function = create_function(t_types, kMCSInt16TypeInfo, {0, false, nil}, t_handler);
    ASSERT_NE(t_function, nullptr);
    typedef int16_t function_t(int32_t, double, uint8_t, int32_t, double, uint8_t, int32_t, double, uint8_t,
                               int32_t, double, uint8_t, int32_t, double, uint8_t, int16_t);
    EXPECT_EQ(call<function_t>(t_function, 1, 2.5, uint8_t(3), 4, 5.5, uint8_t(6), 7, 8.5, uint8_t(9),
                               10, 11.5, uint8_t(12), 13, 14.5, uint8_t(15), int16_t(-16000)), -16000);
}

/* A handler that fails answers zero to the C code that called it, and its
 * error waits for the engine */
TEST(handler, function_ptr_failure)
{
    MCAutoHandlerRef t_number;
    void *t_function = create_function({}, kMCSInt8TypeInfo, {0, true, nil}, t_number);
    ASSERT_NE(t_function, nullptr);
    EXPECT_EQ(call<int8_t()>(t_function), 0);
    EXPECT_EQ(call<int()>(t_function), 0);
    EXPECT_TRUE(MCErrorIsPending());
    MCErrorReset();

    MCAutoHandlerRef t_pointer;
    t_function = create_function({}, kMCPointerTypeInfo, {0, true, nil}, t_pointer);
    ASSERT_NE(t_function, nullptr);
    EXPECT_EQ(call<void *()>(t_function), nullptr);
    EXPECT_TRUE(MCErrorIsPending());
    MCErrorReset();
}

/* More functions than there is room for in a page of memory, and new ones in
 * the places of those that are gone */
TEST(handler, function_ptr_many)
{
    const int kCount = 3000;
    std::vector<MCHandlerRef> t_handlers(kCount);
    std::vector<void *> t_functions(kCount);

    auto t_create = [&](int i, int32_t p_number) {
        MCAutoHandlerRef t_handler;
        t_functions[i] = create_function({}, kMCSInt32TypeInfo, {p_number, false, nil}, t_handler);
        ASSERT_NE(t_functions[i], nullptr);
        t_handlers[i] = t_handler.Take();
    };

    for (int i = 0; i < kCount; i++)
        t_create(i, i);
    for (int i = 0; i < kCount; i += 2)
        MCValueRelease(t_handlers[i]);
    for (int i = 1; i < kCount; i += 2)
        ASSERT_EQ(call<int32_t()>(t_functions[i]), i);
    for (int i = 0; i < kCount; i += 2)
        t_create(i, -i);
    for (int i = 0; i < kCount; i++)
    {
        ASSERT_EQ(call<int32_t()>(t_functions[i]), i % 2 == 0 ? -i : i);
        MCValueRelease(t_handlers[i]);
    }
}

TEST(handler, lets_go_of_its_type)
{
    MCHandlerTypeFieldInfo t_field = {kMCNumberTypeInfo, kMCHandlerTypeFieldModeIn};
    MCAutoTypeInfoRef t_type;
    ASSERT_TRUE(MCHandlerTypeInfoCreate(&t_field, 1, kMCNumberTypeInfo, &t_type));
    uindex_t t_count = MCValueGetRetainCount(*t_type);
    {
        TestHandler t_context = {1, false, nil};
        MCAutoHandlerRef t_handler;
        ASSERT_TRUE(MCHandlerCreate(*t_type, &kTestHandlerCallbacks, &t_context, &t_handler));
        void *t_function;
        ASSERT_TRUE(MCHandlerGetFunctionPtr(*t_handler, t_function));
        EXPECT_EQ(t_count + 1, MCValueGetRetainCount(*t_type));
    }
    EXPECT_EQ(t_count, MCValueGetRetainCount(*t_type));
}

/* A C function has nil where there is no value: the handler gets nothing. */
TEST(handler, gets_nothing_for_nil)
{
    MCAutoHandlerRef t_handler;
    void *t_function = create_function({kMCStringTypeInfo}, kMCAnyTypeInfo, {0, false, nil}, t_handler);
    ASSERT_NE(t_function, nullptr);
    
    MCAutoValueRef t_nothing, t_string;
    t_nothing.Give(call<MCValueRef(MCStringRef)>(t_function, nil));
    EXPECT_EQ(*t_nothing, kMCNull);
    t_string.Give(call<MCValueRef(MCStringRef)>(t_function, MCSTR("text")));
    EXPECT_EQ(*t_string, MCSTR("text"));
}

/* A type of C without a name, as a structure that a module has for itself: the
 * handler gets a value of it. */
TEST(handler, gets_a_value_of_a_type_without_a_name)
{
    MCForeignTypeDescriptor t_descriptor = *MCForeignTypeInfoGetDescriptor(kMCPointerTypeInfo);
    MCForeignPrimitiveType t_layout = kMCForeignPrimitiveTypePointer;
    t_descriptor.layout = &t_layout;
    t_descriptor.layout_size = 1;
    MCAutoTypeInfoRef t_type;
    ASSERT_TRUE(MCForeignTypeInfoCreate(&t_descriptor, &t_type));
    
    MCAutoHandlerRef t_handler;
    void *t_function = create_function({*t_type}, *t_type, {0, false, nil}, t_handler);
    ASSERT_NE(t_function, nullptr);
    
    int t_target;
    EXPECT_EQ(call<void *(void *)>(t_function, &t_target), &t_target);
    EXPECT_EQ(call<void *(void *)>(t_function, nil), nullptr);
    EXPECT_FALSE(MCErrorIsPending());
}

/* The handler's last owner may let go of it while the function pointer runs it. */
static MCHandlerRef s_released_handler;

static bool test_handler_released_invoke(void *p_context, MCValueRef *p_arguments, uindex_t p_argument_count, MCValueRef& r_value)
{
    MCValueRelease(s_released_handler);
    s_released_handler = nil;
    return MCNumberCreateWithInteger(42, reinterpret_cast<MCNumberRef&>(r_value));
}

TEST(handler, can_be_let_go_of_while_it_runs)
{
    static const MCHandlerCallbacks kCallbacks =
    {
        sizeof(TestHandler),
        test_handler_release,
        test_handler_released_invoke,
        nil,
        nil,
    };
    
    for (int i = 0; i < 100; i++)
    {
        TestHandler t_context = {0, false, nil};
        void *t_function;
        {
            MCAutoTypeInfoRef t_type;
            ASSERT_TRUE(MCHandlerTypeInfoCreate(nil, 0, kMCCSIntTypeInfo, &t_type));
            ASSERT_TRUE(MCHandlerCreate(*t_type, &kCallbacks, &t_context, s_released_handler));
        }
        ASSERT_TRUE(MCHandlerGetFunctionPtr(s_released_handler, t_function));
        EXPECT_EQ(call<int()>(t_function), 42);
        EXPECT_EQ(s_released_handler, nullptr);
    }
}
