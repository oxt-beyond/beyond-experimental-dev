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

#ifndef __OXT_FOUNDATION_SPAN_H__
#define __OXT_FOUNDATION_SPAN_H__

/* An OXTSpan<T> represents a "view" onto an array of values of type T.
 * It is intended to be used anywhere where a pointer & length would
 * otherwise be stored on the stack, either in function parameters or
 * in local variables.  Note that an OXTSpan<T> does _not_ own the
 * buffer to which it points; you should use an `OXTAutoArray` or
 * similar when you require an owned array.
 *
 * OXTSpan<T> behaves like a pointer + length in many respects, but the
 * key differences are that:
 *
 * - All accesses are checked
 *
 * - Its view onto the underlying array can only be narrowed, not
 *   widened
 *
 * OXTSpan is heavily inspired by gsl::span from
 * https://github.com/Microsoft/GSL
 */

/* In the C++ standard, operator[] for pointers is defined to take an
 * argument of std::ptrdiff_t.  This is used throughout this class in
 * order to make sure that there is as much commonality as possible
 * between the behaviour of an OXTSpan and an array pointer. */

/* TODO[C++14] Some of the constexpr methods in OXTSpan use assertions,
 * and have to do ugly chaining using the comma operator in a return
 * statement in order to comply with the C++11 restrictions on
 * constexpr functions.  When LiveCode is built with C++14, these
 * methods should be refactored. */

#include "foundation.h"
#include <cstddef>
#include <iterator>
#include <type_traits>

static const std::ptrdiff_t kOXTSpanDynamicExtent = -1;

namespace MC
{
namespace Details
{
template <typename Span, bool IsConst>
class OXTSpanIterator
{
    typedef typename Span::element_type element_type_;

public:
    /* These type members are required in order to allow
     * std::iterator_traits to work with this class.  In C++17, this
     * is a requirement for conformance with the Iterator concept. */
    typedef typename std::random_access_iterator_tag iterator_category;
    typedef typename Span::index_type difference_type;
    typedef typename std::remove_const<element_type_>::type value_type;
    typedef typename std::conditional<IsConst,
                                      const element_type_,
                                      element_type_>::type & reference;
    typedef typename std::add_pointer<reference>::type pointer;

    /* The const version of this OXTSpanIterator type should be a
     * friend so that its fields are accessible.  N.b. the converse is
     * _not_ true. */
    friend class OXTSpanIterator<Span, true>;

    /* ---------- Constructors */
    constexpr OXTSpanIterator() : m_span(nullptr), m_index(0) {}

    constexpr OXTSpanIterator(const Span* p_span,
                             typename Span::index_type p_index)
        : m_span(p_span),
          m_index(p_index)
    {
        /* TODO[C++14] Some compilers don't allow statements in
         * constexpr constructors yet */
#if NEEDS_CPP_14
        OXTAssert(p_span == nullptr ||
                 (p_index >= 0 && p_index < p_span->length())),
#endif
    }

    /* Allow the creation of an iterator over a const span from an
     * iterator over a non-const span.  (As a template it isn't the copy
     * constructor of the non-const one, so copying is the compiler's.) */
    template <bool OtherIsConst,
              typename = typename std::enable_if<IsConst && !OtherIsConst>::type>
    constexpr OXTSpanIterator(const OXTSpanIterator<Span, OtherIsConst>& other)
        : m_span(other.m_span), m_index(other.m_index) {}

    /* ---------- Element access */
    constexpr reference operator*() const
    {
        return OXTAssert(m_span != nullptr), (*m_span)[m_index];
    }

    constexpr pointer operator->() const
    {
        return OXTAssert(m_span != nullptr), &((*m_span)[m_index]);
    }

    /* ---------- Traversal ops */
    /* TODO[C++14] Make these operators constexpr */
    OXTSpanIterator& operator++()
    {
        return
            OXTAssert(m_span != nullptr &&
                     m_index >= 0 && m_index < m_span->length()),
            ++m_index,
            *this;
    }

    OXTSpanIterator operator++(int)
    {
        auto t_iter = *this;
        ++(*this);
        return t_iter;
    }

    OXTSpanIterator& operator--()
    {
        return
            OXTAssert(m_span != nullptr &&
                     m_index > 0 && m_index <= m_span->length()),
            --m_index,
            *this;
    }

    OXTSpanIterator operator--(int)
    {
        auto t_iter = *this;
        --(*this);
        return t_iter;
    }

    OXTSpanIterator operator+(difference_type p_offset) const
    {
        auto t_iter = *this;
        return t_iter += p_offset;
    }

    OXTSpanIterator& operator+=(difference_type p_offset)
    {
        return
            OXTAssert(m_span != nullptr &&
                     (m_index + p_offset) >= 0 &&
                     // OXT-Beyond: the end is a place to be too, as for ++
                     (m_index + p_offset) <= m_span->length()),
            m_index += p_offset,
            *this;
    }

    OXTSpanIterator operator-(difference_type p_offset) const
    {
        auto t_iter = *this;
        return t_iter -= p_offset;
    }

    OXTSpanIterator& operator-=(difference_type p_offset)
    {
        return *this += -p_offset;
    }

    /* ---------- Iterator comparisons */

    /* Measure the distance between two iterators over the same
     * span */
    constexpr difference_type operator-(const OXTSpanIterator& p_rhs) const
    {
        return OXTAssert(m_span == p_rhs.m_span), m_index - p_rhs.m_index;
    }

    constexpr friend bool operator==(const OXTSpanIterator& p_lhs,
                                     const OXTSpanIterator& p_rhs)
    {
        return p_lhs.m_span == p_rhs.m_span && p_lhs.m_index == p_rhs.m_index;
    }

    constexpr friend bool operator!=(const OXTSpanIterator& p_lhs,
                                     const OXTSpanIterator& p_rhs)
    {
        return !(p_lhs == p_rhs);
    }

    constexpr friend bool operator<(const OXTSpanIterator& p_lhs,
                                    const OXTSpanIterator& p_rhs)
    {
        return OXTAssert(p_lhs.m_span == p_rhs.m_span),
            p_lhs.m_index < p_rhs.m_index;
    }

    constexpr friend bool operator <=(const OXTSpanIterator& p_lhs,
                                      const OXTSpanIterator& p_rhs)
    {
        return !(p_rhs < p_lhs);
    }

    constexpr friend bool operator >(const OXTSpanIterator& p_lhs,
                                     const OXTSpanIterator& p_rhs)
    {
        return p_rhs < p_lhs;
    }

    constexpr friend bool operator >=(const OXTSpanIterator& p_lhs,
                                      const OXTSpanIterator& p_rhs)
    {
        return !(p_rhs > p_lhs);
    }

    void swap(OXTSpanIterator& p_other)
    {
        std::swap(m_index, p_other.m_index);
        std::swap(m_span, p_other.m_span);
    }

protected:
    const Span* m_span;
    difference_type m_index;
};

template <typename Span, bool IsConst>
constexpr OXTSpanIterator<Span, IsConst>
operator+(typename OXTSpanIterator<Span, IsConst>::difference_type n,
          const OXTSpanIterator<Span, IsConst>& p_rhs)
{
    return p_rhs + n;
}

template <typename Span, bool IsConst>
constexpr OXTSpanIterator<Span, IsConst>
operator-(typename OXTSpanIterator<Span, IsConst>::difference_type n,
          const OXTSpanIterator<Span, IsConst>& p_rhs)
{
    return p_rhs - n;
}

} /* namespace Details */
} /* namespace MC */

template <typename ElementType>
class OXTSpan
{
public:
    typedef ElementType element_type;
	typedef std::ptrdiff_t index_type;
	typedef element_type* pointer;
	typedef element_type& reference;

    typedef MC::Details::OXTSpanIterator<OXTSpan<element_type>, false> iterator;
    typedef MC::Details::OXTSpanIterator<OXTSpan<element_type>, true> const_iterator;
    typedef std::reverse_iterator<iterator> reverse_iterator;
    typedef std::reverse_iterator<const_iterator> const_reverse_iterator;

	/* ---------- Constructors */
	constexpr OXTSpan() = default;
	constexpr OXTSpan(decltype(nullptr)) {}
	constexpr OXTSpan(pointer p_ptr, index_type p_count)
		: m_data(p_ptr), m_length(p_count) {}

	template <size_t N>
	constexpr OXTSpan(ElementType (&arr)[N])
		: m_data(&arr[0]), m_length(N) {}

	constexpr OXTSpan(const OXTSpan& other) = default;

	constexpr OXTSpan(OXTSpan&& other) = default;

	~OXTSpan() = default;

	/* ---------- Assignment ops */
	OXTSpan& operator=(const OXTSpan& other) = default;

	OXTSpan& operator=(OXTSpan&& other) = default;

	/* ---------- Subspans */
	constexpr OXTSpan first(index_type p_count) const
	{
        return OXTAssert(p_count >= 0 && p_count <= size()),
            OXTSpan(data(), p_count);
	}

	constexpr OXTSpan last(index_type p_count) const
	{
        return OXTAssert(p_count >= 0 && p_count <= size()),
            OXTSpan(data() + (size() - p_count), p_count);
	}

	constexpr OXTSpan subspan(index_type p_offset,
	                               index_type p_count = kOXTSpanDynamicExtent) const
	{
        return
            OXTAssert(p_offset == 0 || (p_offset > 0 && p_offset <= size())),
            OXTAssert(p_count == kOXTSpanDynamicExtent ||
                     (p_count >= 0 && p_offset + p_count <= size())),
            OXTSpan(data() + p_offset,
                   p_count == kOXTSpanDynamicExtent ? size() - p_offset : p_count);
	}

	/* ---------- Observers */
	constexpr index_type length() const { return size(); }
	constexpr index_type size() const { return m_length; }
	constexpr index_type lengthBytes() const { return sizeBytes(); }
	constexpr index_type sizeBytes() const
	{
		return m_length * sizeof(ElementType);
	}
	constexpr bool empty() const { return size() == 0; }

	/* ---------- Element access */
	constexpr reference operator[](index_type p_index) const
	{
        return OXTAssert(p_index >= 0 && p_index < size()),
            data()[p_index];
	}
	constexpr reference operator*() const
	{
		return (*this)[0];
	}
	constexpr pointer operator->() const
	{
		return &((*this)[0]);
	}

	constexpr pointer data() const { return m_data; }

    /* ---------- Iterator support */
    iterator begin() const { return iterator(this, 0); }
    iterator end() const { return iterator(this, length()); }

    const_iterator cbegin() const { return const_iterator(this, 0); }
    const_iterator cend() const { return const_iterator(this, length()); }

    reverse_iterator rbegin() const { return reverse_iterator(end()); }
    reverse_iterator rend() const { return reverse_iterator(begin()); }

    const_reverse_iterator crbegin() const { return const_reverse_iterator(cend()); }
    const_reverse_iterator crend() const { return const_reverse_iterator(cbegin()); }

protected:

	OXTSpan& advance(index_type p_offset)
	{
		OXTAssert(p_offset == 0 || (p_offset > 0 && p_offset <= size()));
		m_data += p_offset;
		m_length -= p_offset;
		return *this;
	}

	pointer m_data = nullptr;
	index_type m_length = 0;
};

/* TODO[C++17] Remove when we have class and struct template type inference */
template<typename ElementType, size_t N>
constexpr OXTSpan<ElementType>
OXTMakeSpan(ElementType (&arr)[N])
{
    return OXTSpan<ElementType>(arr, N);
}

template <typename ElementType>
constexpr OXTSpan<ElementType>
OXTMakeSpan(ElementType *p_ptr,
           typename OXTSpan<ElementType>::index_type p_count)
{
	return OXTSpan<ElementType>(p_ptr, p_count);
}

template <typename ElementType = byte_t>
inline OXTSpan<ElementType> OXTDataGetSpan(OXTDataRef p_data)
{
	OXTAssert(OXTDataGetLength(p_data) % sizeof(ElementType) == 0);
	auto t_ptr = reinterpret_cast<ElementType*>(OXTDataGetBytePtr(p_data));
	size_t t_length = OXTDataGetLength(p_data) / sizeof(ElementType);
	return OXTMakeSpan(t_ptr, t_length);
}

/* ----------------------------------------------------------------
 * Span-based overloads for pointer+range libfoundation functions
 * ---------------------------------------------------------------- */

template <typename ElementType>
inline void OXTMemoryClearSecure(OXTSpan<ElementType> x_span)
{
    OXTMemoryClearSecure(reinterpret_cast<byte_t*>(x_span.data()),
                        x_span.sizeBytes());
}

OXT_DLLEXPORT
bool OXTArrayStoreValueOnPath(OXTArrayRef array,
                             bool case_sensitive,
                             OXTSpan<OXTNameRef> path,
                             OXTValueRef value);

OXT_DLLEXPORT
bool OXTArrayFetchValueOnPath(OXTArrayRef array,
                             bool case_sensitive,
                             OXTSpan<OXTNameRef> path,
                             OXTValueRef& r_value);

OXT_DLLEXPORT
bool OXTArrayRemoveValueOnPath(OXTArrayRef array,
                              bool case_sensitive,
                              OXTSpan<OXTNameRef> path);

OXT_DLLEXPORT
hash_t OXTHashBytes(OXTSpan<const byte_t> bytes);

OXT_DLLEXPORT
hash_t OXTHashBytesStream(hash_t previous,
                         OXTSpan<const byte_t> bytes);

OXT_DLLEXPORT
hash_t OXTHashNativeChars(OXTSpan<const char_t> chars);

OXT_DLLEXPORT
hash_t OXTHashChars(OXTSpan<const unichar_t> chars);

template <typename ElementType>
inline hash_t OXTHashSpanStream(hash_t p_previous,
                               OXTSpan<ElementType> p_span)
{
    /* TODO[C++11] Enable this assertion once all our C++ compilers support it. */
    /* static_assert(std::is_trivially_copyable<ElementType>::value,
           "OXTHashObjectSpanStream can only be used with trivially copyable types"); */
    return OXTHashBytesStream(p_previous,
                             p_span.data(), p_span.sizeBytes());
}

template <typename ElementType>
inline bool OXTProperListCreateWithForeignValues(OXTTypeInfoRef p_typeinfo, const OXTSpan<ElementType> p_values, OXTProperListRef& r_list)
{
    return OXTProperListCreateWithForeignValues(p_typeinfo,
                                               p_values.data(),
                                               p_values.length(),
                                               r_list);
}

#endif /* !__OXT_FOUNDATION_SPAN_H__ */
