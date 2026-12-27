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

// The values of this library are held to the plain ones of the C++ library
// here: data to a std::string, a set to a std::set, a list to a std::vector
// and an array to a std::map. Both go through the same steps, made up but
// always the same, and have to say the same after each of them.
//
// Copies are taken on the way, given up again and changed, as a copy shares its
// contents with the value that it is of until one of the two is changed. What
// one of them goes through must never be seen in the other. Lists and arrays
// are in one another too, and a list that changes can be in several others.
//
// More steps are tried with
//
//     OXT_VALUES=FIRST,COUNT test-libFoundation --gtest_filter='values_compared.*'
//
// What they have found is in the tests of each kind of value, one by one.

#include "gtest/gtest.h"

#include "foundation.h"
#include "foundation-auto.h"

#include "random_numbers.h"

#include <algorithm>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace {

////////////////////////////////////////////////////////////////////////////////
// The steps that all kinds of values go through

// What a kind has to have:
//
//   Ref, Plain                       the value and the plain one
//   make(numbers, plain, value)      a new one of each
//   change(numbers, value, plain, other value, other plain, say)
//                                    a change of the value, which is mutable
//   look(numbers, value, plain, other value, other plain, say)
//                                    questions about it
//   check(value, plain)              is all of it right?
//   same(plain, other plain)
//   copy_of(plain)
//   settle(plain)                    what is in it can't change any more, unless
//                                    it changes itself
//   kIsNested                        there can be others in it
//
// and the functions of foundation.h that all of them have.

// Holds several values of a kind and takes them through the steps
template<typename Kind>
class Steps
{
public:
	explicit Steps(uint64_t p_case)
		: m_numbers(p_case)
	{
		for (Holder& t_holder : m_holders)
			Make(t_holder);
	}
	
	~Steps(void)
	{
		for (Holder& t_holder : m_holders)
			MCValueRelease(t_holder.value);
	}
	
	void Go(uindex_t p_count)
	{
		for (uindex_t i = 0; i < p_count && !::testing::Test::HasFailure(); i++)
		{
			m_said += "\n" + std::to_string(i) + ": ";
			Step();
			Check();
		}
		if (::testing::Test::HasFailure())
			ADD_FAILURE() << "after these steps:" << m_said;
	}
	
private:
	typedef typename Kind::Ref Ref;
	typedef typename Kind::Plain Plain;
	
	// (two that hold the same mutable value hold the same plain one too)
	struct Holder
	{
		Ref value = nullptr;
		std::shared_ptr<Plain> plain;
	};
	
	static const uindex_t kHolderCount = 5;
	
	void Say(const std::string& p_what)
	{
		m_said += p_what;
	}
	
	void Take(Holder& x_holder, Ref p_value, std::shared_ptr<Plain> p_plain)
	{
		MCValueRelease(x_holder.value);
		x_holder.value = p_value;
		x_holder.plain = p_plain;
	}
	
	std::shared_ptr<Plain> CopyOf(const Holder& p_holder)
	{
		return std::make_shared<Plain>(Kind::copy_of(*p_holder.plain));
	}
	
	void Make(Holder& x_holder)
	{
		Ref t_value = nullptr;
		std::shared_ptr<Plain> t_plain = std::make_shared<Plain>();
		Kind::make(m_numbers, *t_plain, t_value);
		ASSERT_NE(nullptr, t_value);
		Take(x_holder, t_value, t_plain);
	}
	
	void Step(void)
	{
		uindex_t t_one_index = m_numbers.below(kHolderCount);
		uindex_t t_other_index = m_numbers.below(kHolderCount);
		Holder& t_one = m_holders[t_one_index];
		Holder& t_other = m_holders[t_other_index];
		bool t_was_mutable = Kind::is_mutable(t_one.value);
		Say(std::to_string(t_one_index) + (t_was_mutable ? " (mutable), " : ", ") + std::to_string(t_other_index) + ": ");
		
		Ref t_value = nullptr;
		switch (m_numbers.below(24))
		{
		case 0:
			Say("a new one");
			Make(t_one);
			break;
		
		case 1:
		case 2:
			Say("copy to the other");
			ASSERT_TRUE(Kind::copy(t_one.value, t_value));
			EXPECT_FALSE(Kind::is_mutable(t_value));
			Kind::settle(*t_one.plain);
			Take(t_other, t_value, CopyOf(t_one));
			break;
		
		case 3:
		case 4:
			Say("mutable copy to the other");
			ASSERT_TRUE(Kind::mutable_copy(t_one.value, t_value));
			EXPECT_TRUE(Kind::is_mutable(t_value));
			EXPECT_NE(t_one.value, t_value);
			Kind::settle(*t_one.plain);
			Take(t_other, t_value, CopyOf(t_one));
			break;
		
		case 5:
		case 6:
			Say("immutable from here on");
			ASSERT_TRUE(Kind::copy_and_release(t_one.value, t_value));
			EXPECT_FALSE(Kind::is_mutable(t_value));
			Kind::settle(*t_one.plain);
			if (t_value != t_one.value)
			{
				// Others that hold it keep the one that changes
				t_one.value = t_value;
				t_one.plain = CopyOf(t_one);
			}
			break;
		
		case 7:
		case 8:
			Say("mutable from here on");
			ASSERT_TRUE(Kind::mutable_copy_and_release(t_one.value, t_value));
			EXPECT_TRUE(Kind::is_mutable(t_value));
			if (t_value != t_one.value)
			{
				Kind::settle(*t_one.plain);
				t_one.value = t_value;
				t_one.plain = CopyOf(t_one);
			}
			break;
		
		case 9:
			Say("the other holds the same");
			Take(t_other, MCValueRetain(t_one.value), t_one.plain);
			break;
		
		case 10:
			// One that is equal to it may be there already; then nothing happens
			// to what is in this one.
			if (Kind::kIsNested && t_was_mutable)
				break;
			Say("the unique one");
			ASSERT_TRUE(MCValueInter(t_one.value, t_value));
			EXPECT_TRUE(MCValueIsUnique(t_value));
			EXPECT_FALSE(Kind::is_mutable(t_value));
			Take(t_one, t_value, CopyOf(t_one));
			break;
		
		default:
			if (t_was_mutable)
				Kind::change(m_numbers, t_one.value, t_one.plain, t_other.value, t_other.plain, m_said);
			EXPECT_EQ(t_was_mutable, Kind::is_mutable(t_one.value));
			break;
		}
		
		Say("; asked ");
		Kind::look(m_numbers, t_one.value, *t_one.plain, t_other.value, *t_other.plain, m_said);
	}
	
	void Check(void)
	{
		for (uindex_t i = 0; i < kHolderCount; i++)
		{
			SCOPED_TRACE("what holder " + std::to_string(i) + " has");
			Kind::check(m_holders[i].value, *m_holders[i].plain);
		}
		
		const Holder& t_one = m_holders[m_numbers.below(kHolderCount)];
		for (const Holder& t_other : m_holders)
		{
			bool t_same = Kind::same(*t_one.plain, *t_other.plain);
			EXPECT_EQ(t_same, MCValueIsEqualTo(t_one.value, t_other.value));
			if (t_same)
				EXPECT_EQ(MCValueHash(t_one.value), MCValueHash(t_other.value));
		}
	}
	
	Numbers m_numbers;
	Holder m_holders[kHolderCount];
	std::string m_said;
};

template<typename Kind>
void Compare(uint64_t p_count)
{
	uint64_t t_first, t_end;
	WhichCases("OXT_VALUES", p_count, t_first, t_end);
	for (uint64_t i = t_first; i < t_end && !::testing::Test::HasFailure(); i++)
	{
		SCOPED_TRACE("OXT_VALUES=" + std::to_string(i) + ",1");
		Steps<Kind> t_steps(i);
		t_steps.Go(150);
	}
}

// A range in something of that length, which can be too long or begin behind
// its end
MCRange SomeRange(Numbers& x_numbers, uindex_t p_length)
{
	uindex_t t_offset = x_numbers.below(p_length + 1);
	uindex_t t_length = x_numbers.below(p_length - t_offset + 1);
	switch (x_numbers.below(8))
	{
	case 0:
		return MCRangeMake(t_offset, UINDEX_MAX);
	case 1:
		return MCRangeMake(t_offset, t_length + p_length);
	case 2:
		return MCRangeMake(p_length + x_numbers.below(3), t_length);
	case 3:
		return MCRangeMake(UINDEX_MAX - x_numbers.below(3), UINDEX_MAX);
	default:
		return MCRangeMake(t_offset, t_length);
	}
}

// What is inside of it
void Clamp(MCRange& x_range, uindex_t p_length)
{
	x_range.offset = MCMin(x_range.offset, p_length);
	x_range.length = MCMin(x_range.length, p_length - x_range.offset);
}

std::string Text(MCRange p_range)
{
	return "(" + std::to_string(p_range.offset) + ", " + std::to_string(p_range.length) + ")";
}

////////////////////////////////////////////////////////////////////////////////
// Data

struct DataKind
{
	typedef MCDataRef Ref;
	typedef std::string Plain;
	
	static const bool kIsNested = false;
	
	static bool is_mutable(Ref p_value) { return MCDataIsMutable(p_value); }
	static bool copy(Ref p_value, Ref& r_copy) { return MCDataCopy(p_value, r_copy); }
	static bool copy_and_release(Ref p_value, Ref& r_copy) { return MCDataCopyAndRelease(p_value, r_copy); }
	static bool mutable_copy(Ref p_value, Ref& r_copy) { return MCDataMutableCopy(p_value, r_copy); }
	static bool mutable_copy_and_release(Ref p_value, Ref& r_copy) { return MCDataMutableCopyAndRelease(p_value, r_copy); }
	
	static bool same(const Plain& p_one, const Plain& p_other) { return p_one == p_other; }
	static Plain copy_of(const Plain& p_plain) { return p_plain; }
	static void settle(Plain&) {}
	
	static const byte_t *Bytes(const std::string& p_bytes)
	{
		return reinterpret_cast<const byte_t *>(p_bytes.data());
	}
	
	// Most are short, of few bytes, so that some of them are found in others
	static std::string SomeBytes(Numbers& x_numbers)
	{
		std::string t_bytes;
		uindex_t t_length = x_numbers.below(x_numbers.below(10) == 0 ? 600 : 6);
		for (uindex_t i = 0; i < t_length; i++)
			t_bytes += char("abb\0\xFF"[x_numbers.below(5)]);
		return t_bytes;
	}
	
	static void make(Numbers& x_numbers, Plain& r_plain, Ref& r_value)
	{
		std::string t_bytes = SomeBytes(x_numbers);
		switch (x_numbers.below(4))
		{
		case 0:
			ASSERT_TRUE(MCDataCreateMutable(x_numbers.below(3) * 20, r_value));
			break;
		case 1:
		{
			// The bytes are the data's own then
			byte_t *t_copy;
			ASSERT_TRUE(MCMemoryNewArray(uindex_t(MCMax<size_t>(t_bytes.size(), 1)), t_copy));
			MCMemoryCopy(t_copy, t_bytes.data(), t_bytes.size());
			ASSERT_TRUE(MCDataCreateWithBytesAndRelease(t_copy, uindex_t(t_bytes.size()), r_value));
			r_plain = t_bytes;
			break;
		}
		case 2:
		{
			MCAutoStringRef t_string;
			ASSERT_TRUE(MCStringCreateWithNativeChars(Bytes(t_bytes), uindex_t(t_bytes.size()), &t_string));
			ASSERT_TRUE(MCDataConvertStringToData(*t_string, r_value));
			r_plain = t_bytes;
			break;
		}
		default:
			ASSERT_TRUE(MCDataCreateWithBytes(Bytes(t_bytes), uindex_t(t_bytes.size()), r_value));
			r_plain = t_bytes;
			break;
		}
	}
	
	static void change(Numbers& x_numbers, Ref p_value, std::shared_ptr<Plain> x_plain, Ref p_other, std::shared_ptr<Plain> p_other_plain, std::string& x_said)
	{
		std::string& t_plain = *x_plain;
		// (the other can be the same one)
		const std::string t_other = *p_other_plain;
		const std::string t_bytes = SomeBytes(x_numbers);
		const byte_t t_byte = "abc"[x_numbers.below(3)];
		const uindex_t t_at = x_numbers.below(uindex_t(t_plain.size()) + 1);
		const MCRange t_range = SomeRange(x_numbers, uindex_t(t_plain.size()));
		MCRange t_inside = t_range;
		Clamp(t_inside, uindex_t(t_plain.size()));
		
		uindex_t t_change = x_numbers.below(14);
		if (t_plain.size() + t_other.size() > 5000)
			t_change = 13;
		switch (t_change)
		{
		case 0:
			x_said += "append the other";
			ASSERT_TRUE(MCDataAppend(p_value, p_other));
			t_plain += t_other;
			break;
		case 1:
			x_said += "append bytes";
			ASSERT_TRUE(MCDataAppendBytes(p_value, Bytes(t_bytes), uindex_t(t_bytes.size())));
			t_plain += t_bytes;
			break;
		case 2:
			x_said += "append a byte";
			ASSERT_TRUE(MCDataAppendByte(p_value, t_byte));
			t_plain += char(t_byte);
			break;
		case 3:
			x_said += "prepend the other";
			ASSERT_TRUE(MCDataPrepend(p_value, p_other));
			t_plain.insert(0, t_other);
			break;
		case 4:
			x_said += "prepend bytes";
			ASSERT_TRUE(MCDataPrependBytes(p_value, Bytes(t_bytes), uindex_t(t_bytes.size())));
			t_plain.insert(0, t_bytes);
			break;
		case 5:
			x_said += "prepend a byte";
			ASSERT_TRUE(MCDataPrependByte(p_value, t_byte));
			t_plain.insert(0, 1, char(t_byte));
			break;
		case 6:
			x_said += "insert the other at " + std::to_string(t_at);
			ASSERT_TRUE(MCDataInsert(p_value, t_at, p_other));
			t_plain.insert(t_at, t_other);
			break;
		case 7:
			x_said += "insert bytes at " + std::to_string(t_at);
			ASSERT_TRUE(MCDataInsertBytes(p_value, t_at, Bytes(t_bytes), uindex_t(t_bytes.size())));
			t_plain.insert(t_at, t_bytes);
			break;
		case 8:
			x_said += "put the other for " + Text(t_range);
			ASSERT_TRUE(MCDataReplace(p_value, t_range, p_other));
			t_plain.replace(t_inside.offset, t_inside.length, t_other);
			break;
		case 9:
			x_said += "put bytes for " + Text(t_range);
			ASSERT_TRUE(MCDataReplaceBytes(p_value, t_range, Bytes(t_bytes), uindex_t(t_bytes.size())));
			t_plain.replace(t_inside.offset, t_inside.length, t_bytes);
			break;
		case 10:
			x_said += "pad";
			ASSERT_TRUE(MCDataPad(p_value, t_byte, t_at));
			t_plain.append(t_at, char(t_byte));
			break;
		case 11:
			x_said += "reverse";
			ASSERT_TRUE(MCDataReverse(p_value));
			std::reverse(t_plain.begin(), t_plain.end());
			break;
		case 12:
			x_said += "remove " + Text(t_range);
			ASSERT_TRUE(MCDataRemove(p_value, t_range));
			t_plain.erase(t_inside.offset, t_inside.length);
			break;
		default:
			x_said += "remove all but the start";
			ASSERT_TRUE(MCDataRemove(p_value, MCRangeMake(MCMin(t_at, 5u), UINDEX_MAX)));
			t_plain.resize(MCMin(t_at, 5u));
			break;
		}
	}
	
	static void look(Numbers& x_numbers, Ref p_value, const Plain& p_plain, Ref p_other, const Plain& p_other_plain, std::string& x_said)
	{
		// A piece of it is looked for more often than the other
		const MCRange t_piece = SomeRange(x_numbers, uindex_t(p_plain.size()));
		MCRange t_inside = t_piece;
		Clamp(t_inside, uindex_t(p_plain.size()));
		MCAutoDataRef t_copied;
		ASSERT_TRUE(MCDataCopyRange(p_value, t_piece, &t_copied));
		std::string t_plain_piece = p_plain.substr(t_inside.offset, t_inside.length);
		check(*t_copied, t_plain_piece);
		if (x_numbers.below(4) == 0)
		{
			t_copied.Reset(p_other);
			t_plain_piece = p_other_plain;
		}
		else if (x_numbers.below(2) == 0)
		{
			// (one that can change, which has no bytes of its own yet)
			MCAutoDataRef t_mutable;
			ASSERT_TRUE(MCDataMutableCopy(*t_copied, &t_mutable));
			t_copied.Reset(*t_mutable);
		}
		
		x_said += "for " + Text(t_piece);
		EXPECT_EQ(p_plain.find(t_plain_piece) != std::string::npos, MCDataContains(p_value, *t_copied));
		EXPECT_EQ(p_plain.compare(0, t_plain_piece.size(), t_plain_piece) == 0, MCDataBeginsWith(p_value, *t_copied));
		EXPECT_EQ(p_plain.size() >= t_plain_piece.size() && p_plain.compare(p_plain.size() - t_plain_piece.size(), std::string::npos, t_plain_piece) == 0,
				MCDataEndsWith(p_value, *t_copied));
		
		int t_plain_order = p_plain.compare(t_plain_piece);
		compare_t t_order = MCDataCompareTo(p_value, *t_copied);
		EXPECT_EQ(t_plain_order < 0, t_order < 0);
		EXPECT_EQ(t_plain_order > 0, t_order > 0);
		
		// Where a piece is comes from the start of the range, and nothing is
		// nowhere
		const MCRange t_range = SomeRange(x_numbers, uindex_t(p_plain.size()));
		t_inside = t_range;
		Clamp(t_inside, uindex_t(p_plain.size()));
		x_said += " in " + Text(t_range);
		const std::string t_searched = p_plain.substr(t_inside.offset, t_inside.length);
		size_t t_plain_first = t_plain_piece.empty() ? std::string::npos : t_searched.find(t_plain_piece);
		size_t t_plain_last = t_plain_piece.empty() ? std::string::npos : t_searched.rfind(t_plain_piece);
		uindex_t t_first = 0, t_last = 0;
		EXPECT_EQ(t_plain_first != std::string::npos, MCDataFirstIndexOf(p_value, *t_copied, t_range, t_first));
		if (t_plain_first != std::string::npos)
			EXPECT_EQ(t_plain_first, t_first);
		EXPECT_EQ(t_plain_last != std::string::npos, MCDataLastIndexOf(p_value, *t_copied, t_range, t_last));
		if (t_plain_last != std::string::npos)
			EXPECT_EQ(t_plain_last, t_last);
		
		MCAutoDataRef t_both;
		ASSERT_TRUE(MCDataCreateWithData(&t_both, p_value, p_other));
		check(*t_both, p_plain + p_other_plain);
	}
	
	static void check(Ref p_value, const Plain& p_plain)
	{
		ASSERT_EQ(p_plain.size(), MCDataGetLength(p_value));
		EXPECT_EQ(p_plain.empty(), MCDataIsEmpty(p_value));
		if (p_plain.empty())
			return;
		EXPECT_EQ(p_plain, std::string(reinterpret_cast<const char *>(MCDataGetBytePtr(p_value)), p_plain.size()));
		EXPECT_EQ(byte_t(p_plain.back()), MCDataGetByteAtIndex(p_value, uindex_t(p_plain.size()) - 1));
	}
};

////////////////////////////////////////////////////////////////////////////////
// Sets

struct SetKind
{
	typedef MCSetRef Ref;
	typedef std::set<uindex_t> Plain;
	
	static const bool kIsNested = false;
	
	static bool is_mutable(Ref p_value) { return MCSetIsMutable(p_value); }
	static bool copy(Ref p_value, Ref& r_copy) { return MCSetCopy(p_value, r_copy); }
	static bool copy_and_release(Ref p_value, Ref& r_copy) { return MCSetCopyAndRelease(p_value, r_copy); }
	static bool mutable_copy(Ref p_value, Ref& r_copy) { return MCSetMutableCopy(p_value, r_copy); }
	static bool mutable_copy_and_release(Ref p_value, Ref& r_copy) { return MCSetMutableCopyAndRelease(p_value, r_copy); }
	
	static bool same(const Plain& p_one, const Plain& p_other) { return p_one == p_other; }
	static Plain copy_of(const Plain& p_plain) { return p_plain; }
	static void settle(Plain&) {}
	
	static uindex_t SomeIndex(Numbers& x_numbers)
	{
		return x_numbers.below(x_numbers.below(3) == 0 ? 300 : 40);
	}
	
	static void make(Numbers& x_numbers, Plain& r_plain, Ref& r_value)
	{
		uindex_t t_kind = x_numbers.below(4);
		if (t_kind == 0)
		{
			ASSERT_TRUE(MCSetCreateMutable(r_value));
			return;
		}
		if (t_kind == 1)
		{
			uindex_t t_index = SomeIndex(x_numbers);
			ASSERT_TRUE(MCSetCreateSingleton(t_index, r_value));
			r_plain.insert(t_index);
			return;
		}
		if (t_kind == 2)
		{
			uindex_t *t_limbs;
			ASSERT_TRUE(MCMemoryNewArray(3, t_limbs));
			t_limbs[1] = 0x80000005u;
			ASSERT_TRUE(MCSetCreateWithLimbsAndRelease(t_limbs, 3, r_value));
			r_plain = {32, 34, 63};
			return;
		}
		uindex_t t_indices[20];
		uindex_t t_count = x_numbers.below(20);
		for (uindex_t i = 0; i < t_count; i++)
			r_plain.insert(t_indices[i] = SomeIndex(x_numbers));
		ASSERT_TRUE(MCSetCreateWithIndices(t_indices, t_count, r_value));
	}
	
	static void change(Numbers& x_numbers, Ref p_value, std::shared_ptr<Plain> x_plain, Ref p_other, std::shared_ptr<Plain> p_other_plain, std::string& x_said)
	{
		Plain& t_plain = *x_plain;
		const Plain t_other = *p_other_plain;
		uindex_t t_index = SomeIndex(x_numbers);
		Plain t_result;
		switch (x_numbers.below(7))
		{
		case 0:
			x_said += "union";
			ASSERT_TRUE(MCSetUnion(p_value, p_other));
			t_plain.insert(t_other.begin(), t_other.end());
			break;
		case 1:
			x_said += "difference";
			ASSERT_TRUE(MCSetDifference(p_value, p_other));
			for (uindex_t i : t_other)
				t_plain.erase(i);
			break;
		case 2:
			x_said += "intersect";
			ASSERT_TRUE(MCSetIntersect(p_value, p_other));
			for (uindex_t i : t_other)
				if (t_plain.count(i) != 0)
					t_result.insert(i);
			t_plain = t_result;
			break;
		case 3:
		case 4:
			x_said += "exclude " + std::to_string(t_index);
			ASSERT_TRUE(MCSetExcludeIndex(p_value, t_index));
			t_plain.erase(t_index);
			break;
		default:
			x_said += "include " + std::to_string(t_index);
			ASSERT_TRUE(MCSetIncludeIndex(p_value, t_index));
			t_plain.insert(t_index);
			break;
		}
	}
	
	static void look(Numbers& x_numbers, Ref p_value, const Plain& p_plain, Ref p_other, const Plain& p_other_plain, std::string& x_said)
	{
		uindex_t t_common = 0;
		for (uindex_t i : p_other_plain)
			t_common += uindex_t(p_plain.count(i));
		EXPECT_EQ(t_common == p_other_plain.size(), MCSetContains(p_value, p_other));
		EXPECT_EQ(t_common != 0, MCSetIntersects(p_value, p_other));
		
		uindex_t t_index = SomeIndex(x_numbers);
		x_said += "for " + std::to_string(t_index);
		EXPECT_EQ(p_plain.count(t_index) != 0, MCSetContainsIndex(p_value, t_index));
		EXPECT_FALSE(MCSetContainsIndex(p_value, UINDEX_MAX));
		
		// One that is not mutable stays as it is
		if (!MCSetIsMutable(p_value))
		{
			EXPECT_FALSE(MCSetIncludeIndex(p_value, t_index));
			EXPECT_FALSE(MCSetExcludeIndex(p_value, t_index));
			EXPECT_FALSE(MCSetUnion(p_value, p_other));
			EXPECT_FALSE(MCSetDifference(p_value, p_other));
			EXPECT_FALSE(MCSetIntersect(p_value, p_other));
		}
	}
	
	static void check(Ref p_value, const Plain& p_plain)
	{
		std::vector<uindex_t> t_found;
		uindex_t t_iterator = 0, t_element = 0;
		while (MCSetIterate(p_value, t_iterator, t_element) && t_found.size() < 1000)
			t_found.push_back(t_element);
		EXPECT_EQ(std::vector<uindex_t>(p_plain.begin(), p_plain.end()), t_found);
		EXPECT_EQ(p_plain.empty(), MCSetIsEmpty(p_value));
	}
};

////////////////////////////////////////////////////////////////////////////////
// Lists and arrays, which can be in one another

const uindex_t kNowhere = UINDEX_MAX;

struct Tree;

// One of the values of Leaves, or a list or an array
struct Node
{
	uindex_t leaf = 0;
	std::shared_ptr<Tree> tree;
};

struct Tree
{
	bool is_array = false;
	std::vector<Node> items;
	std::map<std::string, Node> pairs;
};

bool Same(const Tree& p_one, const Tree& p_other);

bool Same(const Node& p_one, const Node& p_other)
{
	if (p_one.tree == nullptr || p_other.tree == nullptr)
		return p_one.tree == p_other.tree && p_one.leaf == p_other.leaf;
	return Same(*p_one.tree, *p_other.tree);
}

bool Same(const Tree& p_one, const Tree& p_other)
{
	return p_one.is_array == p_other.is_array &&
		p_one.items.size() == p_other.items.size() &&
		p_one.pairs.size() == p_other.pairs.size() &&
		std::equal(p_one.items.begin(), p_one.items.end(), p_other.items.begin(),
				[](const Node& a, const Node& b) { return Same(a, b); }) &&
		std::equal(p_one.pairs.begin(), p_one.pairs.end(), p_other.pairs.begin(),
				[](const std::pair<const std::string, Node>& a, const std::pair<const std::string, Node>& b) { return a.first == b.first && Same(a.second, b.second); });
}

template<typename Visit>
void ForEachNode(Tree& x_tree, Visit p_visit)
{
	for (Node& t_node : x_tree.items)
		p_visit(t_node);
	for (std::pair<const std::string, Node>& t_pair : x_tree.pairs)
		p_visit(t_pair.second);
}

// One that has nothing in common with it
Tree CopyOf(const Tree& p_tree)
{
	Tree t_copy = p_tree;
	ForEachNode(t_copy, [](Node& x_node) {
		if (x_node.tree != nullptr)
			x_node.tree = std::make_shared<Tree>(CopyOf(*x_node.tree));
	});
	return t_copy;
}

// The mutable lists and arrays in a list or an array are made immutable when a
// copy is taken. A holder that has one of them keeps one that it can change,
// but that is not in the list any more, and what is in it is immutable too.
void Settle(Tree& x_tree)
{
	ForEachNode(x_tree, [](Node& x_node) {
		if (x_node.tree != nullptr)
		{
			Settle(*x_node.tree);
			x_node.tree = std::make_shared<Tree>(CopyOf(*x_node.tree));
		}
	});
}

// The same for what is in the lists and arrays of one: that is what a copy of
// some of its elements does
void SettleElements(Tree& x_tree)
{
	ForEachNode(x_tree, [](Node& x_node) {
		if (x_node.tree != nullptr)
			Settle(*x_node.tree);
	});
}

bool IsIn(const Tree *p_one, Tree& x_other)
{
	bool t_is_in = p_one == &x_other;
	ForEachNode(x_other, [&](Node& x_node) {
		t_is_in = t_is_in || (x_node.tree != nullptr && IsIn(p_one, *x_node.tree));
	});
	return t_is_in;
}

uindex_t SizeOf(Tree& x_tree)
{
	uindex_t t_size = 1;
	ForEachNode(x_tree, [&](Node& x_node) {
		t_size += x_node.tree != nullptr ? SizeOf(*x_node.tree) : 1;
	});
	return t_size;
}

// Values that are not equal to one another; each of them in one or two objects
class Leaves
{
public:
	Leaves(void)
	{
		Add(kMCNull);
		Add(kMCTrue);
		Add(kMCFalse);
		
		MCAutoNumberRef t_one, t_other_one, t_half;
		EXPECT_TRUE(MCNumberCreateWithInteger(1, &t_one));
		EXPECT_TRUE(MCNumberCreateWithInteger(1, &t_other_one));
		EXPECT_TRUE(MCNumberCreateWithReal(0.5, &t_half));
		Add(*t_one, *t_other_one);
		Add(*t_half);
		
		// (as text, as the name of the same letters, and as data)
		MCAutoStringRef t_text, t_mutable_text, t_other_text;
		EXPECT_TRUE(MCStringCreateWithCString("a", &t_text));
		EXPECT_TRUE(MCStringMutableCopy(*t_text, &t_mutable_text));
		EXPECT_TRUE(MCStringCreateWithCString("A", &t_other_text));
		Add(*t_text, *t_mutable_text);
		Add(*t_other_text);
		Add(kMCEmptyString);
		MCNewAutoNameRef t_name;
		EXPECT_TRUE(MCNameCreate(*t_text, &t_name));
		Add(*t_name);
		MCAutoDataRef t_data, t_mutable_data;
		EXPECT_TRUE(MCDataCreateWithBytes((const byte_t *)"a", 1, &t_data));
		EXPECT_TRUE(MCDataMutableCopy(*t_data, &t_mutable_data));
		Add(*t_data, *t_mutable_data);
	}
	
	uindex_t Count(void) const { return uindex_t(m_values.size()); }
	
	MCValueRef Some(Numbers& x_numbers, uindex_t p_leaf) const
	{
		const std::vector<MCAutoValueRef>& t_values = m_values[p_leaf];
		return *t_values[x_numbers.below(uindex_t(t_values.size()))];
	}
	
	MCValueRef Get(uindex_t p_leaf) const { return *m_values[p_leaf][0]; }
	
	uindex_t Find(MCValueRef p_value) const
	{
		uindex_t t_leaf = 0;
		while (t_leaf < Count() && !MCValueIsEqualTo(p_value, Get(t_leaf)))
			t_leaf++;
		return t_leaf;
	}
	
	// How often they are referred to
	std::vector<uindex_t> References(void) const
	{
		std::vector<uindex_t> t_references;
		for (const std::vector<MCAutoValueRef>& t_values : m_values)
			for (const MCAutoValueRef& t_value : t_values)
				t_references.push_back(MCValueGetRetainCount(*t_value));
		return t_references;
	}
	
private:
	void Add(MCValueRef p_value, MCValueRef p_other = nullptr)
	{
		std::vector<MCAutoValueRef> t_values(p_other != nullptr ? 2 : 1);
		t_values[0].Reset(p_value);
		if (p_other != nullptr)
			t_values[1].Reset(p_other);
		m_values.push_back(std::move(t_values));
	}
	
	std::vector<std::vector<MCAutoValueRef> > m_values;
};

const Leaves *s_leaves;

struct TreeKind
{
	typedef MCValueRef Ref;
	typedef Tree Plain;
	
	static const bool kIsNested = true;
	
	static bool IsArray(Ref p_value) { return MCValueGetTypeCode(p_value) == kMCValueTypeCodeArray; }
	
	static bool is_mutable(Ref p_value)
	{
		return IsArray(p_value) ? MCArrayIsMutable((MCArrayRef)p_value) : MCProperListIsMutable((MCProperListRef)p_value);
	}
	
	static bool copy(Ref p_value, Ref& r_copy)
	{
		return IsArray(p_value) ? MCArrayCopy((MCArrayRef)p_value, (MCArrayRef&)r_copy) : MCProperListCopy((MCProperListRef)p_value, (MCProperListRef&)r_copy);
	}
	
	static bool copy_and_release(Ref p_value, Ref& r_copy)
	{
		return IsArray(p_value) ? MCArrayCopyAndRelease((MCArrayRef)p_value, (MCArrayRef&)r_copy) : MCProperListCopyAndRelease((MCProperListRef)p_value, (MCProperListRef&)r_copy);
	}
	
	static bool mutable_copy(Ref p_value, Ref& r_copy)
	{
		return IsArray(p_value) ? MCArrayMutableCopy((MCArrayRef)p_value, (MCArrayRef&)r_copy) : MCProperListMutableCopy((MCProperListRef)p_value, (MCProperListRef&)r_copy);
	}
	
	static bool mutable_copy_and_release(Ref p_value, Ref& r_copy)
	{
		return IsArray(p_value) ? MCArrayMutableCopyAndRelease((MCArrayRef)p_value, (MCArrayRef&)r_copy) : MCProperListMutableCopyAndRelease((MCProperListRef)p_value, (MCProperListRef&)r_copy);
	}
	
	static bool same(const Plain& p_one, const Plain& p_other) { return Same(p_one, p_other); }
	static Plain copy_of(const Plain& p_plain) { return CopyOf(p_plain); }
	static void settle(Plain& x_plain) { Settle(x_plain); }
	
	////////////////////////////////////////////////////////////////////////////
	
	// Some of them differ only in their letters' case, some are numbers
	static std::string SomeKey(Numbers& x_numbers)
	{
		static const char *const kKeys[] = { "a", "A", "b", "key", "Key", "KEY", "1", "2", "3", "4", "01", "-1", " 1", "a b" };
		if (x_numbers.below(3) == 0)
			return std::to_string(x_numbers.below(70));
		return kKeys[x_numbers.below(sizeof(kKeys) / sizeof(kKeys[0]))];
	}
	
	static std::string Lower(std::string p_key)
	{
		for (char& t_char : p_key)
			if (t_char >= 'A' && t_char <= 'Z')
				t_char += 'a' - 'A';
		return p_key;
	}
	
	// The key in the array that a key is, if only its letters count. If there are
	// several, it can be any of them.
	static bool FindKey(const Tree& p_tree, const std::string& p_key, bool p_case_sensitive, std::string& r_key, bool& x_ambiguous)
	{
		uindex_t t_found = 0;
		for (const std::pair<const std::string, Node>& t_pair : p_tree.pairs)
			if (t_pair.first == p_key || (!p_case_sensitive && Lower(t_pair.first) == Lower(p_key)))
			{
				r_key = t_pair.first;
				t_found++;
			}
		x_ambiguous = x_ambiguous || t_found > 1;
		return t_found != 0;
	}
	
	// Something to put into a list or an array: one of the simple values, a
	// new list or array, or what the other holder has
	static void SomeNode(Numbers& x_numbers, const Tree *p_into, Ref p_other, const std::shared_ptr<Tree>& p_other_plain, Node& r_node, MCAutoValueRef& r_value)
	{
		uindex_t t_kind = x_numbers.below(8);
		if (t_kind == 0 && !IsIn(p_into, *p_other_plain) && SizeOf(*p_other_plain) < 60)
		{
			r_value.Reset(p_other);
			r_node.tree = is_mutable(p_other) ? p_other_plain : std::make_shared<Tree>(CopyOf(*p_other_plain));
			return;
		}
		if (t_kind == 1)
		{
			r_node.tree = std::make_shared<Tree>();
			MCValueRef t_value = nullptr;
			make(x_numbers, *r_node.tree, t_value);
			r_value.Give(t_value);
			return;
		}
		r_node.leaf = x_numbers.below(s_leaves->Count());
		r_value.Reset(s_leaves->Some(x_numbers, r_node.leaf));
	}
	
	static void make(Numbers& x_numbers, Plain& r_plain, Ref& r_value)
	{
		uindex_t t_count = x_numbers.below(4) == 0 ? 0 : x_numbers.below(6);
		r_plain.is_array = x_numbers.below(2) == 0;
		std::vector<MCValueRef> t_values;
		std::vector<Node> t_nodes(t_count);
		for (Node& t_node : t_nodes)
		{
			t_node.leaf = x_numbers.below(s_leaves->Count());
			t_values.push_back(s_leaves->Some(x_numbers, t_node.leaf));
		}
		
		if (!r_plain.is_array)
		{
			MCProperListRef t_list = nullptr;
			if (t_count == 0 && x_numbers.below(2) == 0)
				ASSERT_TRUE(MCProperListCreateMutable(t_list));
			else
				ASSERT_TRUE(MCProperListCreate(t_values.data(), t_count, t_list));
			r_plain.items = t_nodes;
			r_value = t_list;
			return;
		}
		
		MCArrayRef t_array = nullptr;
		if (t_count == 0 && x_numbers.below(2) == 0)
			ASSERT_TRUE(MCArrayCreateMutable(t_array));
		else
		{
			std::vector<MCNewAutoNameRef> t_keys(t_count);
			std::vector<MCNameRef> t_names;
			for (uindex_t i = 0; i < t_count; i++)
			{
				std::string t_key = SomeKey(x_numbers);
				ASSERT_TRUE(MCNameCreateWithNativeChars((const char_t *)t_key.data(), uindex_t(t_key.size()), &t_keys[i]));
				t_names.push_back(*t_keys[i]);
				r_plain.pairs[t_key] = t_nodes[i];
			}
			ASSERT_TRUE(MCArrayCreate(true, t_names.data(), t_values.data(), t_count, t_array));
		}
		r_value = t_array;
	}
	
	////////////////////////////////////////////////////////////////////////////
	
	static uindex_t Order(const Node& p_node)
	{
		return p_node.tree == nullptr ? p_node.leaf : p_node.tree->is_array ? 1000 : 2000;
	}
	
	static uindex_t OrderOf(MCValueRef p_value)
	{
		uindex_t t_leaf = s_leaves->Find(p_value);
		return t_leaf < s_leaves->Count() ? t_leaf : IsArray(p_value) ? 1000 : 2000;
	}
	
	static compare_t CompareInOrder(void *context, const MCValueRef p_left, const MCValueRef p_right)
	{
		return compare_t(OrderOf(p_left)) - compare_t(OrderOf(p_right));
	}
	
	static int CompareInOrderQuickly(const MCValueRef *p_left, const MCValueRef *p_right)
	{
		return int(OrderOf(*p_left)) - int(OrderOf(*p_right));
	}
	
	static void ChangeList(Numbers& x_numbers, MCProperListRef p_list, Tree& x_plain, Ref p_other, const std::shared_ptr<Tree>& p_other_plain, std::string& x_said)
	{
		std::vector<Node>& t_items = x_plain.items;
		const uindex_t t_length = uindex_t(t_items.size());
		const uindex_t t_at = x_numbers.below(t_length + 1);
		const uindex_t t_count = x_numbers.below(t_length - t_at + 1);
		bool t_by_other = !p_other_plain->is_array && t_length + p_other_plain->items.size() < 60;
		
		Node t_nodes[2];
		MCAutoValueRef t_holders[2];
		SomeNode(x_numbers, &x_plain, p_other, p_other_plain, t_nodes[0], t_holders[0]);
		SomeNode(x_numbers, &x_plain, p_other, p_other_plain, t_nodes[1], t_holders[1]);
		MCValueRef t_values[2] = { *t_holders[0], *t_holders[1] };
		
		// Its elements must not have this one in them. (One that is mutable is in
		// both then. If it is this one, its elements come from a copy.)
		std::vector<Node> t_other_items;
		if (t_by_other)
		{
			t_other_items = CopyOf(*p_other_plain).items;
			for (uindex_t i = 0; i < t_other_items.size(); i++)
			{
				const std::shared_ptr<Tree>& t_tree = p_other_plain->items[i].tree;
				t_by_other = t_by_other && (t_tree == nullptr || !IsIn(&x_plain, *t_tree));
				if (t_tree != nullptr && p_other != p_list && is_mutable(MCProperListFetchElementAtIndex((MCProperListRef)p_other, i)))
					t_other_items[i].tree = t_tree;
			}
		}
		
		MCValueRef t_gone = nullptr;
		switch (x_numbers.below(t_length > 40 ? 6 : 16))
		{
		case 0:
			x_said += "remove " + std::to_string(t_count) + " from " + std::to_string(t_at);
			ASSERT_TRUE(MCProperListRemoveElements(p_list, t_at, t_count));
			t_items.erase(t_items.begin() + t_at, t_items.begin() + t_at + t_count);
			break;
		case 1:
			if (t_at == t_length)
				break;
			x_said += "remove " + std::to_string(t_at);
			ASSERT_TRUE(MCProperListRemoveElement(p_list, t_at));
			t_items.erase(t_items.begin() + t_at);
			break;
		case 2:
			if (t_length == 0)
				break;
			x_said += "pop the last";
			ASSERT_TRUE(MCProperListPopBack(p_list, t_gone));
			check_node(t_gone, t_items.back());
			MCValueRelease(t_gone);
			t_items.pop_back();
			break;
		case 3:
			if (t_length == 0)
				break;
			x_said += "pop the first";
			ASSERT_TRUE(MCProperListPopFront(p_list, t_gone));
			check_node(t_gone, t_items.front());
			MCValueRelease(t_gone);
			t_items.erase(t_items.begin());
			break;
		case 4:
			x_said += "reverse";
			ASSERT_TRUE(MCProperListReverse(p_list));
			std::reverse(t_items.begin(), t_items.end());
			break;
		case 5:
		{
			bool t_down = x_numbers.below(2) == 0;
			bool t_is_simple = true;
			for (const Node& t_node : t_items)
				t_is_simple = t_is_simple && t_node.tree == nullptr;
			// (with values that differ and are equal in order, only the stable
			// one can say which comes first)
			if (t_is_simple && x_numbers.below(2) == 0)
			{
				x_said += t_down ? "sort quickly, down" : "sort quickly";
				ASSERT_TRUE(MCProperListSort(p_list, t_down, CompareInOrderQuickly));
			}
			else
			{
				x_said += t_down ? "sort, down" : "sort";
				ASSERT_TRUE(MCProperListStableSort(p_list, t_down, CompareInOrder, nullptr));
			}
			std::stable_sort(t_items.begin(), t_items.end(), [&](const Node& a, const Node& b) {
				return t_down ? Order(a) > Order(b) : Order(a) < Order(b);
			});
			break;
		}
		case 6:
		case 7:
			if (!t_by_other)
				break;
			x_said += "append the other's";
			ASSERT_TRUE(MCProperListAppendList(p_list, (MCProperListRef)p_other));
			if (p_other == p_list)
				Settle(x_plain);
			t_items.insert(t_items.end(), t_other_items.begin(), t_other_items.end());
			break;
		case 8:
		case 9:
			if (!t_by_other)
				break;
			x_said += "insert the other's at " + std::to_string(t_at);
			ASSERT_TRUE(MCProperListInsertList(p_list, (MCProperListRef)p_other, index_t(t_at)));
			if (p_other == p_list)
				Settle(x_plain);
			t_items.insert(t_items.begin() + t_at, t_other_items.begin(), t_other_items.end());
			break;
		case 10:
			x_said += "two at the start";
			ASSERT_TRUE(MCProperListPushElementsOntoFront(p_list, t_values, 2));
			t_items.insert(t_items.begin(), t_nodes, t_nodes + 2);
			break;
		case 11:
			x_said += "one at the start";
			ASSERT_TRUE(MCProperListPushElementOntoFront(p_list, t_values[0]));
			t_items.insert(t_items.begin(), t_nodes[0]);
			break;
		case 12:
			x_said += "insert one at " + std::to_string(t_at);
			ASSERT_TRUE(MCProperListInsertElement(p_list, t_values[0], index_t(t_at)));
			t_items.insert(t_items.begin() + t_at, t_nodes[0]);
			break;
		case 13:
			x_said += "insert two at " + std::to_string(t_at);
			ASSERT_TRUE(MCProperListInsertElements(p_list, t_values, 2, index_t(t_at)));
			t_items.insert(t_items.begin() + t_at, t_nodes, t_nodes + 2);
			break;
		case 14:
			x_said += "two at the end";
			ASSERT_TRUE(MCProperListPushElementsOntoBack(p_list, t_values, 2));
			t_items.insert(t_items.end(), t_nodes, t_nodes + 2);
			break;
		default:
			x_said += "one at the end";
			ASSERT_TRUE(MCProperListPushElementOntoBack(p_list, t_values[0]));
			t_items.push_back(t_nodes[0]);
			break;
		}
	}
	
	// The names of up to three steps
	struct Path
	{
		explicit Path(Numbers& x_numbers)
			: names(1 + (x_numbers.below(3) == 0 ? 1 + x_numbers.below(2) : 0)), m_holders(names.size())
		{
			for (size_t i = 0; i < names.size(); i++)
			{
				given_keys.push_back(SomeKey(x_numbers));
				EXPECT_TRUE(MCNameCreateWithNativeChars((const char_t *)given_keys[i].data(), uindex_t(given_keys[i].size()), &m_holders[i]));
				names[i] = *m_holders[i];
			}
			keys = given_keys;
		}
		
		uindex_t Length(void) const { return uindex_t(names.size()); }
		
		std::string Text(void) const
		{
			std::string t_text;
			for (const std::string& t_key : given_keys)
				t_text += "[" + t_key + "]";
			return t_text;
		}
		
		std::vector<MCNameRef> names;
		std::vector<std::string> given_keys;
		// (as they are in the arrays)
		std::vector<std::string> keys;
		
	private:
		std::vector<MCNewAutoNameRef> m_holders;
	};
	
	// The arrays that a path leads through, as far as they are there. The last
	// step's key becomes the one that is in the array.
	static std::vector<Tree *> Follow(Tree& x_plain, Path& x_path, bool p_case_sensitive, bool& r_ambiguous)
	{
		std::vector<Tree *> t_arrays;
		Tree *t_array = &x_plain;
		r_ambiguous = false;
		x_path.keys = x_path.given_keys;
		for (uindex_t i = 0; t_array != nullptr && i < x_path.Length(); i++)
		{
			t_arrays.push_back(t_array);
			std::string t_key;
			bool t_found = FindKey(*t_array, x_path.keys[i], p_case_sensitive, t_key, r_ambiguous);
			if (t_found)
				x_path.keys[i] = t_key;
			Tree *t_next = t_found ? t_array->pairs[t_key].tree.get() : nullptr;
			t_array = t_next != nullptr && t_next->is_array ? t_next : nullptr;
		}
		return t_arrays;
	}
	
	static void ChangeArray(Numbers& x_numbers, MCArrayRef p_array, Tree& x_plain, Ref p_other, const std::shared_ptr<Tree>& p_other_plain, std::string& x_said)
	{
		Path t_path(x_numbers);
		bool t_case_sensitive = x_numbers.below(2) == 0;
		bool t_ambiguous;
		std::vector<Tree *> t_arrays = Follow(x_plain, t_path, t_case_sensitive, t_ambiguous);
		if (t_ambiguous)
		{
			t_case_sensitive = true;
			t_arrays = Follow(x_plain, t_path, true, t_ambiguous);
		}
		const bool t_is_there = t_arrays.size() == t_path.Length() && t_arrays.back()->pairs.count(t_path.keys.back()) != 0;
		const std::string t_where = t_path.Text() + (t_case_sensitive ? "" : " (in any case)");
		const uindex_t t_index = x_numbers.below(12);
		
		uindex_t t_change = x_numbers.below(12);
		if (x_plain.pairs.size() > 60)
			t_change = 0;
		if (t_change == 0)
		{
			x_said += "remove most";
			std::vector<std::string> t_keys;
			for (const std::pair<const std::string, Node>& t_pair : x_plain.pairs)
				if (x_numbers.below(5) != 0)
					t_keys.push_back(t_pair.first);
			for (const std::string& t_key : t_keys)
			{
				MCNewAutoNameRef t_name;
				ASSERT_TRUE(MCNameCreateWithNativeChars((const char_t *)t_key.data(), uindex_t(t_key.size()), &t_name));
				ASSERT_TRUE(MCArrayRemoveValue(p_array, true, *t_name));
				x_plain.pairs.erase(t_key);
			}
			return;
		}
		if (t_change <= 3)
		{
			x_said += "remove " + t_where;
			if (t_path.Length() == 1)
				ASSERT_TRUE(MCArrayRemoveValue(p_array, t_case_sensitive, t_path.names[0]));
			else
				ASSERT_TRUE(MCArrayRemoveValueOnPath(p_array, t_case_sensitive, t_path.names.data(), t_path.Length()));
			if (t_is_there)
				t_arrays.back()->pairs.erase(t_path.keys.back());
			return;
		}
		if (t_change == 4)
		{
			x_said += "remove number " + std::to_string(t_index);
			ASSERT_TRUE(MCArrayRemoveValueAtIndex(p_array, index_t(t_index)));
			x_plain.pairs.erase(std::to_string(t_index));
			return;
		}
		
		Node t_node;
		MCAutoValueRef t_value;
		SomeNode(x_numbers, &x_plain, p_other, p_other_plain, t_node, t_value);
		// (nor may an array on the way be in itself then)
		if (t_node.tree != nullptr)
			for (Tree *t_array : t_arrays)
				if (IsIn(t_array, *t_node.tree))
					return;
		
		if (t_change == 5)
		{
			x_said += "store at number " + std::to_string(t_index);
			ASSERT_TRUE(MCArrayStoreValueAtIndex(p_array, index_t(t_index), *t_value));
			x_plain.pairs[std::to_string(t_index)] = t_node;
			return;
		}
		if (t_change == 6)
		{
			x_said += "store many";
			for (uindex_t i = 0; i < 40; i++)
			{
				std::string t_key = "many " + std::to_string(x_numbers.below(60));
				MCNewAutoNameRef t_name;
				uindex_t t_leaf = x_numbers.below(s_leaves->Count());
				ASSERT_TRUE(MCNameCreateWithNativeChars((const char_t *)t_key.data(), uindex_t(t_key.size()), &t_name));
				ASSERT_TRUE(MCArrayStoreValue(p_array, true, *t_name, s_leaves->Some(x_numbers, t_leaf)));
				x_plain.pairs[t_key] = Node();
				x_plain.pairs[t_key].leaf = t_leaf;
			}
			return;
		}
		
		x_said += "store at " + t_where;
		if (t_path.Length() == 1)
			ASSERT_TRUE(MCArrayStoreValue(p_array, t_case_sensitive, t_path.names[0], *t_value));
		else
			ASSERT_TRUE(MCArrayStoreValueOnPath(p_array, t_case_sensitive, t_path.names.data(), t_path.Length(), *t_value));
		Tree *t_array = t_arrays.back();
		for (size_t i = t_arrays.size() - 1; i + 1 < t_path.Length(); i++)
		{
			Node t_step;
			t_step.tree = std::make_shared<Tree>();
			t_step.tree->is_array = true;
			t_array->pairs[t_path.keys[i]] = t_step;
			t_array = t_step.tree.get();
		}
		t_array->pairs[t_path.keys.back()] = t_node;
	}
	
	static void change(Numbers& x_numbers, Ref p_value, std::shared_ptr<Plain> x_plain, Ref p_other, std::shared_ptr<Plain> p_other_plain, std::string& x_said)
	{
		if (x_plain->is_array)
			ChangeArray(x_numbers, (MCArrayRef)p_value, *x_plain, p_other, p_other_plain, x_said);
		else
			ChangeList(x_numbers, (MCProperListRef)p_value, *x_plain, p_other, p_other_plain, x_said);
	}
	
	////////////////////////////////////////////////////////////////////////////
	
	// The first or last place in the range that the elements are at, from its
	// start
	static uindex_t PlaceOf(const std::vector<Node>& p_items, MCRange p_range, const std::vector<Node>& p_wanted, bool p_last)
	{
		uindex_t t_found = kNowhere;
		for (uindex_t i = 0; !p_wanted.empty() && i + p_wanted.size() <= p_range.length; i++)
			if (std::equal(p_wanted.begin(), p_wanted.end(), p_items.begin() + p_range.offset + i, [](const Node& a, const Node& b) { return Same(a, b); }))
			{
				t_found = i;
				if (!p_last)
					break;
			}
		return t_found;
	}
	
	static bool AddToList(void *context, MCValueRef p_value)
	{
		static_cast<std::vector<MCValueRef> *>(context)->push_back(p_value);
		return true;
	}
	
	static bool MapToItself(void *context, MCValueRef p_value, MCValueRef& r_value)
	{
		r_value = MCValueRetain(p_value);
		return true;
	}
	
	static void LookAtList(Numbers& x_numbers, MCProperListRef p_list, Tree& x_plain, Ref p_other, const Tree& p_other_plain, std::string& x_said)
	{
		const std::vector<Node>& t_items = x_plain.items;
		const uindex_t t_length = uindex_t(t_items.size());
		
		// A piece of it, or the other list
		MCRange t_piece = SomeRange(x_numbers, t_length);
		MCRange t_inside = t_piece;
		Clamp(t_inside, t_length);
		MCAutoProperListRef t_copied;
		Tree t_plain_piece;
		t_plain_piece.items.assign(t_items.begin() + t_inside.offset, t_items.begin() + t_inside.offset + t_inside.length);
		ASSERT_TRUE(MCProperListCopySublist(p_list, t_piece, &t_copied));
		EXPECT_FALSE(MCProperListIsMutable(*t_copied));
		check(*t_copied, t_plain_piece);
		if (!p_other_plain.is_array && x_numbers.below(4) == 0)
		{
			t_copied.Reset((MCProperListRef)p_other);
			t_plain_piece = p_other_plain;
		}
		const std::vector<Node>& t_wanted = t_plain_piece.items;
		
		const MCRange t_range = SomeRange(x_numbers, t_length);
		t_inside = t_range;
		Clamp(t_inside, t_length);
		x_said += "for " + Text(t_piece) + " in " + Text(t_range);
		uindex_t t_offset = 0;
		uindex_t t_first = PlaceOf(t_items, t_inside, t_wanted, false);
		uindex_t t_last = PlaceOf(t_items, t_inside, t_wanted, true);
		EXPECT_EQ(t_first, MCProperListFirstOffsetOfListInRange(p_list, *t_copied, t_range, t_offset) ? t_offset : kNowhere);
		EXPECT_EQ(t_last, MCProperListLastOffsetOfListInRange(p_list, *t_copied, t_range, t_offset) ? t_offset : kNowhere);
		EXPECT_EQ(t_wanted.size() <= t_length && std::equal(t_wanted.begin(), t_wanted.end(), t_items.begin(), [](const Node& a, const Node& b) { return Same(a, b); }),
				MCProperListBeginsWithList(p_list, *t_copied));
		EXPECT_EQ(t_wanted.size() <= t_length && std::equal(t_wanted.begin(), t_wanted.end(), t_items.end() - t_wanted.size(), [](const Node& a, const Node& b) { return Same(a, b); }),
				MCProperListEndsWithList(p_list, *t_copied));
		
		std::vector<Node> t_one(1);
		if (t_length != 0 && x_numbers.below(2) == 0)
			t_one[0] = t_items[x_numbers.below(t_length)];
		else
			t_one[0].leaf = x_numbers.below(s_leaves->Count());
		MCValueRef t_value = nullptr;
		if (t_one[0].tree == nullptr)
			t_value = s_leaves->Get(t_one[0].leaf);
		for (uindex_t i = 0; t_value == nullptr; i++)
			if (Same(t_items[i], t_one[0]))
				t_value = MCProperListFetchElementAtIndex(p_list, i);
		EXPECT_EQ(PlaceOf(t_items, t_inside, t_one, false), MCProperListFirstIndexOfElementInRange(p_list, t_value, t_range, t_offset) ? t_offset : kNowhere);
		EXPECT_EQ(PlaceOf(t_items, t_inside, t_one, true), MCProperListLastIndexOfElementInRange(p_list, t_value, t_range, t_offset) ? t_offset : kNowhere);
		t_inside = MCRangeMake(t_range.offset, UINDEX_MAX);
		Clamp(t_inside, t_length);
		EXPECT_EQ(PlaceOf(t_items, t_inside, t_one, false), MCProperListFirstIndexOfElement(p_list, t_value, t_range.offset, t_offset) ? t_offset : kNowhere);
		EXPECT_EQ(PlaceOf(t_items, t_inside, t_wanted, false), MCProperListFirstOffsetOfList(p_list, *t_copied, t_range.offset, t_offset) ? t_offset : kNowhere);
		
		// All of them at once
		std::vector<MCValueRef> t_all;
		EXPECT_TRUE(MCProperListApply(p_list, AddToList, &t_all));
		ASSERT_EQ(t_length, t_all.size());
		std::set<MCValueTypeCode> t_types;
		for (uindex_t i = 0; i < t_length; i++)
		{
			EXPECT_EQ(MCProperListFetchElementAtIndex(p_list, i), t_all[i]);
			t_types.insert(MCValueGetTypeCode(t_all[i]));
		}
		MCAutoProperListRef t_mapped;
		ASSERT_TRUE(MCProperListMap(p_list, MapToItself, &t_mapped, nullptr));
		EXPECT_TRUE(MCProperListIsEqualTo(p_list, *t_mapped));
		MCValueTypeCode t_type = kMCValueTypeCodeNull;
		EXPECT_EQ(t_types.size() <= 1, MCProperListIsHomogeneous(p_list, t_type));
		if (t_types.size() == 1)
			EXPECT_EQ(*t_types.begin(), t_type);
		EXPECT_EQ(t_types.empty() || (t_types.size() == 1 && t_types.count(kMCValueTypeCodeString) != 0), MCProperListIsListOfType(p_list, kMCValueTypeCodeString));
		
		// As an array and back
		Tree t_plain_array;
		t_plain_array.is_array = true;
		for (uindex_t i = 0; i < t_length; i++)
			t_plain_array.pairs[std::to_string(i + 1)] = t_items[i];
		MCAutoArrayRef t_array;
		ASSERT_TRUE(MCProperListConvertToArray(p_list, &t_array));
		check(*t_array, t_plain_array);
		MCAutoProperListRef t_back;
		ASSERT_TRUE(MCArrayConvertToProperList(*t_array, &t_back));
		ASSERT_TRUE(t_back.IsSet());
		check(*t_back, x_plain);
		SettleElements(x_plain);
	}
	
	static bool AddToArray(void *context, MCArrayRef p_array, MCNameRef p_key, MCValueRef p_value)
	{
		static_cast<std::vector<std::pair<MCNameRef, MCValueRef> > *>(context)->push_back(std::make_pair(p_key, p_value));
		return true;
	}
	
	static void LookAtArray(Numbers& x_numbers, MCArrayRef p_array, Tree& x_plain, std::string& x_said)
	{
		Path t_path(x_numbers);
		bool t_case_sensitive = x_numbers.below(2) == 0;
		bool t_ambiguous;
		std::vector<Tree *> t_arrays = Follow(x_plain, t_path, t_case_sensitive, t_ambiguous);
		if (t_ambiguous)
		{
			t_case_sensitive = true;
			t_arrays = Follow(x_plain, t_path, true, t_ambiguous);
		}
		x_said += "for " + t_path.Text() + (t_case_sensitive ? "" : " (in any case)");
		
		MCValueRef t_value = nullptr;
		bool t_found = MCArrayFetchValueOnPath(p_array, t_case_sensitive, t_path.names.data(), t_path.Length(), t_value);
		ASSERT_EQ(t_arrays.size() == t_path.Length() && t_arrays.back()->pairs.count(t_path.keys.back()) != 0, t_found);
		if (t_found)
			check_node(t_value, t_arrays.back()->pairs[t_path.keys.back()]);
		MCValueRef t_same_value = nullptr;
		if (t_path.Length() == 1)
		{
			EXPECT_EQ(t_found, MCArrayFetchValue(p_array, t_case_sensitive, t_path.names[0], t_same_value));
			EXPECT_EQ(t_value, t_same_value);
		}
		
		const uindex_t t_index = x_numbers.below(12);
		ASSERT_EQ(x_plain.pairs.count(std::to_string(t_index)) != 0, MCArrayFetchValueAtIndex(p_array, index_t(t_index), t_value));
		if (x_plain.pairs.count(std::to_string(t_index)) != 0)
			check_node(t_value, x_plain.pairs[std::to_string(t_index)]);
		
		// All of them at once, in the same order as one by one
		std::vector<std::pair<MCNameRef, MCValueRef> > t_all;
		EXPECT_TRUE(MCArrayApply(p_array, AddToArray, &t_all));
		uintptr_t t_iterator = 0;
		MCNameRef t_key;
		for (const std::pair<MCNameRef, MCValueRef>& t_pair : t_all)
		{
			ASSERT_TRUE(MCArrayIterate(p_array, t_iterator, t_key, t_value));
			EXPECT_EQ(t_pair.first, t_key);
			EXPECT_EQ(t_pair.second, t_value);
		}
		EXPECT_FALSE(MCArrayIterate(p_array, t_iterator, t_key, t_value));
		
		// It is a list only if its keys are 1, 2, 3 and so on
		Tree t_plain_list;
		while (x_plain.pairs.count(std::to_string(t_plain_list.items.size() + 1)) != 0)
			t_plain_list.items.push_back(x_plain.pairs[std::to_string(t_plain_list.items.size() + 1)]);
		MCAutoProperListRef t_list;
		ASSERT_TRUE(MCArrayConvertToProperList(p_array, &t_list));
		ASSERT_EQ(t_plain_list.items.size() == x_plain.pairs.size(), t_list.IsSet());
		if (t_list.IsSet())
		{
			check(*t_list, t_plain_list);
			SettleElements(x_plain);
		}
	}
	
	static void look(Numbers& x_numbers, Ref p_value, Plain& x_plain, Ref p_other, const Plain& p_other_plain, std::string& x_said)
	{
		if (x_plain.is_array)
			LookAtArray(x_numbers, (MCArrayRef)p_value, x_plain, x_said);
		else
			LookAtList(x_numbers, (MCProperListRef)p_value, x_plain, p_other, p_other_plain, x_said);
	}
	
	////////////////////////////////////////////////////////////////////////////
	
	static void check_node(MCValueRef p_value, const Node& p_node)
	{
		if (p_node.tree == nullptr)
			EXPECT_EQ(p_node.leaf, s_leaves->Find(p_value));
		else
			check(p_value, *p_node.tree);
	}
	
	static void check(Ref p_value, const Plain& p_plain)
	{
		if (p_plain.is_array)
		{
			ASSERT_EQ(kMCValueTypeCodeArray, MCValueGetTypeCode(p_value));
			MCArrayRef t_array = (MCArrayRef)p_value;
			ASSERT_EQ(p_plain.pairs.size(), MCArrayGetCount(t_array));
			EXPECT_EQ(p_plain.pairs.empty(), MCArrayIsEmpty(t_array));
			
			std::set<std::string> t_seen;
			uintptr_t t_iterator = 0;
			MCNameRef t_key;
			MCValueRef t_value;
			while (MCArrayIterate(t_array, t_iterator, t_key, t_value))
			{
				MCStringRef t_string = MCNameGetString(t_key);
				std::string t_plain_key(MCStringGetCString(t_string));
				ASSERT_TRUE(t_seen.insert(t_plain_key).second) << t_plain_key << " is there twice";
				ASSERT_EQ(1u, p_plain.pairs.count(t_plain_key)) << t_plain_key;
				SCOPED_TRACE("at key " + t_plain_key);
				check_node(t_value, p_plain.pairs.find(t_plain_key)->second);
			}
			EXPECT_EQ(p_plain.pairs.size(), t_seen.size());
			return;
		}
		
		ASSERT_EQ(kMCValueTypeCodeProperList, MCValueGetTypeCode(p_value));
		MCProperListRef t_list = (MCProperListRef)p_value;
		ASSERT_EQ(p_plain.items.size(), MCProperListGetLength(t_list));
		EXPECT_EQ(p_plain.items.empty(), MCProperListIsEmpty(t_list));
		uintptr_t t_iterator = 0;
		MCValueRef t_value;
		for (uindex_t i = 0; i < p_plain.items.size(); i++)
		{
			SCOPED_TRACE("at place " + std::to_string(i));
			ASSERT_TRUE(MCProperListIterate(t_list, t_iterator, t_value));
			EXPECT_EQ(t_value, MCProperListFetchElementAtIndex(t_list, i));
			check_node(t_value, p_plain.items[i]);
		}
		EXPECT_FALSE(MCProperListIterate(t_list, t_iterator, t_value));
		EXPECT_EQ(kMCNull, MCProperListFetchElementAtIndex(t_list, uindex_t(p_plain.items.size())));
		if (!p_plain.items.empty())
		{
			EXPECT_EQ(MCProperListFetchElementAtIndex(t_list, 0), MCProperListFetchHead(t_list));
			EXPECT_EQ(t_value, MCProperListFetchTail(t_list));
		}
	}
};

} // namespace

////////////////////////////////////////////////////////////////////////////////

TEST(values_compared, data)
{
	Compare<DataKind>(300);
}

TEST(values_compared, sets)
{
	Compare<SetKind>(300);
}

TEST(values_compared, lists_and_arrays)
{
	Leaves t_leaves;
	for (uindex_t i = 0; i < t_leaves.Count(); i++)
		ASSERT_EQ(i, t_leaves.Find(t_leaves.Get(i)));
	
	s_leaves = &t_leaves;
	std::vector<uindex_t> t_references = t_leaves.References();
	Compare<TreeKind>(300);
	s_leaves = nullptr;
	
	// Whatever was in a list or an array has been let go again
	EXPECT_EQ(t_references, t_leaves.References());
}
