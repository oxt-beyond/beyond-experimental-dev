/*                                                                     -*-c++-*-
Copyright (C) 2017 LiveCode Ltd.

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

#ifndef OXT_FOUNDATION_HASH_H
#define OXT_FOUNDATION_HASH_H

#include <cmath>
#include <limits>
#include <type_traits>

/* ----------------------------------------------------------------
 * Integer hashes
 * ---------------------------------------------------------------- */

// These hash functions are taken from CoreFoundation - if they are good enough
// for Apple, they should be good enough for us :)

static const hash_t kOXTHashFactor = 2654435761U;

template<typename ValueType, typename Enable = void>
struct OXTHashIntImpl {
    static_assert(sizeof(ValueType) == 0,
                  "Missing OXTHashImpl specialization"); };

// Hash an arbitrary sized Int - the hash code generated is
// independent on the number of bytes representing the integer or the
// sign of the integer.
template<typename Integer>
inline hash_t OXTHashInt(Integer i)
{
    return OXTHashIntImpl<Integer>::hash(i);
}

/* Specialization of integer hashing for any size of unsigned integer. */
template<typename Unsigned>
struct OXTHashIntImpl<
    Unsigned, typename std::enable_if<std::is_unsigned<Unsigned>::value>::type>
{
    static hash_t hash(Unsigned i)
    {
        hash_t h = 0;
        for (decltype(sizeof(Unsigned)) o = 0;
             o < sizeof(Unsigned);
             o += sizeof(hash_t))
            h += kOXTHashFactor * hash_t(i >> (o << 3));
        return h;
    }
};

/* Specialization of integer hashing for any size of signed integer. */
template<typename Signed>
struct OXTHashIntImpl<
    Signed, typename std::enable_if<std::is_signed<Signed>::value>::type>
{
    static hash_t hash(Signed i)
    {
        using Unsigned = typename std::make_unsigned<Signed>::type;
        // OXT-Beyond: negated as an unsigned value. -i overflows for the
        // most negative value (undefined behaviour, which UBSan reports);
        // 0 - i in the unsigned type gives the bits the hash always had.
        return OXTHashInt<Unsigned>(i >= 0 ? Unsigned(i) : Unsigned(0) - Unsigned(i));
    }
};

/* ----------------------------------------------------------------
 * Floating-point hashes
 * ---------------------------------------------------------------- */

// Hash a floating point value - the hash code generated is
// independent of the number of bytes representing the value and if
// the value is an integer it will be the same as using OXTHashInt.
template <typename FloatingPoint>
inline hash_t OXTHashFloatingPoint(FloatingPoint f)
{
    // OXT-Beyond: an infinity or a NaN gave the casts below a NaN, which
    // is undefined; both hashed as 0, and do.
    if (!std::isfinite(f))
        return OXTHashInt(hash_t(0));

    if (f < 0)
        f = -f;

    double truncated = std::floor(f + 0.5);
    hash_t t_int_hash = OXTHashInt(hash_t(std::fmod(truncated, UINT32_MAX)));
    // OXT-Beyond: through a 64-bit integer. Where the fraction is under a
    // half, (truncated - f) is negative, and a negative double made a
    // hash_t is undefined: x86-64 wrapped it (by way of a 64-bit
    // integer), and arm64 made it 0, so that there every such value
    // hashed as its nearest integer did. It wraps everywhere now, and
    // x86-64's hashes are unchanged.
    return t_int_hash + hash_t(int64_t((truncated - f) * UINT32_MAX));
}

/* ----------------------------------------------------------------
 * Byte sequence hashing
 * ---------------------------------------------------------------- */

/* The ELF hash algorithm used in the ELF object file format. */
class OXTHashBytesContext
{
    hash_t m_hash = 0;

    void step(byte_t p_byte)
    {
        uint32_t T1 = (m_hash << 4) + p_byte;
        uint32_t T2 = T1 & 0xF0000000;
        if (T2)
        {
            T1 ^= (T2 >> 24);
        }
        T1 &= ~T2;
        m_hash = T1;
    }

public:
    constexpr OXTHashBytesContext() = default;

    constexpr OXTHashBytesContext(hash_t p_initial_hash)
    : m_hash(p_initial_hash)
    {}

    operator hash_t() const { return m_hash; }

    void consume(const byte_t *p_bytes,
                 size_t p_length)
    {
        while (p_length--) step(*p_bytes++);
    }
};

/* ----------------------------------------------------------------
 * Object representation hashing
 * ---------------------------------------------------------------- */

/* These functions are compatible with `OXTHashBytes()` and
 * `OXTHashBytesStream()`, and are used when it's desirable to hash a
 * single value's C++ object representation.  They are only enabled
 * for TriviallyCopyable types, i.e. types where the value
 * representation is a subset of the object representation. */

template <typename T>
inline hash_t OXTHashObjectStream(hash_t p_start,
                                 T p_object)
{
    /* TODO[C++11] Enable this assertion once all our C++ compilers support it. */
    /* static_assert(std::is_trivially_copyable<T>::value,
           "OXTHashObjectStream can only be used with trivially copyable types"); */
    return OXTHashBytesStream(p_start,
                             reinterpret_cast<const void*>(&p_object),
                             sizeof(p_object));
}

/* Hash multiple objects of possibly-differing types into a hash
 * stream. */
template <typename Head, typename... Tail>
inline hash_t OXTHashObjectStream(hash_t p_start,
                                 Head p_object,
                                 Tail ... p_others)
{
    return OXTHashObjectStream(OXTHashObjectStream(p_start, p_object),
                              p_others ...);
}

#endif /*!OXT_FOUNDATION_HASH_H*/
