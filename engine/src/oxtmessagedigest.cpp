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

#include <algorithm>
#include <iterator>

#include "globals.h"
#include "exec-filters.h"
#include "md5.h"
#include "sha1.h"
#include "sha256.h"
#include "sha512.h"
#include "sha3.h"

/* ----------------------------------------------------------------
 * Helper functions
 * ---------------------------------------------------------------- */

/* Convert a span of bytes into a newly-allocated data ref */
static OXTAutoDataRef data_new_from_bytes(OXTSpan<byte_t> p_bytes)
{
    OXTAutoDataRef t_data;
    OXTMust(OXTDataCreateWithBytes(p_bytes.data(),
                                 p_bytes.sizeBytes(),
                                 &t_data));
    return t_data;
}

/* ----------------------------------------------------------------
 * Specific hash implementations
 * ---------------------------------------------------------------- */

/* Some hash functions copy data into their output buffer in
 * 64-bit chunks, even if the digest length isn't a multiple of 16
 * bytes.  Make sure the digest buffer is always extended to hold
 * a round number of 64-bit chunks. */
constexpr size_t
align_buffer_length(size_t p_digest_length)
{
    return ((p_digest_length + (sizeof(uint64_t) - 1)) &
            ~(sizeof(uint64_t) - 1));
}

/* All message digest hash implementations use the same API, varying
 * only in a few type definitions.  This template generates a function
 * that calls the necessary functions in the correct order. */
template <typename State, size_t DigestLength,
          typename Buffer, typename Length,
          void (*Init)(State*),
          void (*Update)(State*, const Buffer*, Length),
          void (*Finish)(State*, byte_t*)>
static OXTAutoDataRef do_digest(OXTDataRef p_data)
{
    State state;
    byte_t digest[align_buffer_length(DigestLength)];
    Init(&state);
    Update(&state, OXTDataGetBytePtr(p_data), OXTDataGetLength(p_data));
    Finish(&state, digest);

    return data_new_from_bytes({digest, DigestLength});
}

static OXTAutoDataRef md5_digest(OXTDataRef p_data)
{
    return do_digest<md5_state_t, 16, byte_t, size_t,
                     md5_init, md5_append, md5_finish>(p_data);
}

static OXTAutoDataRef sha1_digest(OXTDataRef p_data)
{
    return do_digest<sha1_state_t, 20, void, uint32_t,
                     sha1_init, sha1_append, sha1_finish>(p_data);
}

template <unsigned bits, void (*Init)(sha256_ctx*)>
static OXTAutoDataRef sha256_digest(OXTDataRef p_data)
{
    return do_digest<sha256_ctx, bits / 8, byte_t, size_t,
                     Init, rhash_sha256_update, rhash_sha256_final>(p_data);
}

template <unsigned bits, void (*Init)(sha512_ctx*)>
static OXTAutoDataRef sha512_digest(OXTDataRef p_data)
{
    return do_digest<sha512_ctx, bits / 8, byte_t, size_t,
                     Init, rhash_sha512_update, rhash_sha512_final>(p_data);
}

template <unsigned bits, void (*Init)(sha3_ctx*)>
static OXTAutoDataRef sha3_digest(OXTDataRef p_data)
{
    return do_digest<sha3_ctx, bits / 8, byte_t, size_t,
                     Init, rhash_sha3_update, rhash_sha3_final>(p_data);
}

/* ----------------------------------------------------------------
 * Generalised message digest function
 * ---------------------------------------------------------------- */

typedef OXTAutoDataRef (*digest_func_t)(OXTDataRef p_data);

struct digest_mapping_t
{
    const char* m_name;
    const digest_func_t m_digest_func;
};

static const digest_mapping_t k_digest_map[] =
{
    { "md5",      md5_digest  },
    { "sha-1",    sha1_digest },
    { "sha-224",  sha256_digest<224, rhash_sha224_init> },
    { "sha-256",  sha256_digest<256, rhash_sha256_init> },
    { "sha-384",  sha512_digest<384, rhash_sha384_init> },
    { "sha-512",  sha512_digest<512, rhash_sha512_init> },
    { "sha3-224", sha3_digest<224, rhash_sha3_224_init> },
    { "sha3-256", sha3_digest<256, rhash_sha3_256_init> },
    { "sha3-384", sha3_digest<384, rhash_sha3_384_init> },
    { "sha3-512", sha3_digest<512, rhash_sha3_512_init> },
};

/* Normalize a message digest name.  Currently, this is limited to
 * conversion to lowercase. */
static OXTAutoStringRef
normalize_digest_name(OXTNameRef p_digest_name)
{
    OXTAutoStringRef t_string;
    if (!OXTStringMutableCopy(OXTNameGetString(p_digest_name), &t_string))
        return {};
    /* Use the basic (en_US) locale, so that e.g. "SHA-1" names the same
     * digest for a user whose system locale lowercases "I" differently. */
    if (!OXTStringLowercase(*t_string, kOXTLocaleBasic))
        return {};
    return t_string;
}

/* Find the digest function with the given name, or nullptr if no
 * digest has that name. */
static const digest_mapping_t *
find_digest(OXTNameRef p_digest_name)
{
    OXTAutoStringRef t_digest_normalized = normalize_digest_name(p_digest_name);
    if (!t_digest_normalized.IsSet()) return nullptr;

    OXTAutoStringRefAsCString t_digest_chars;
    if (!t_digest_chars.Lock(*t_digest_normalized)) return nullptr;

    auto t_mapping =
        std::find_if(std::begin(k_digest_map), std::end(k_digest_map),
                     [&](const digest_mapping_t& p_mapping) {
                         return 0 == strcmp(p_mapping.m_name, *t_digest_chars);
                     });
    if (t_mapping == std::end(k_digest_map))
        return nullptr;

    return t_mapping;
}

/* ----------------------------------------------------------------
 * Exec function adaptors
 * ---------------------------------------------------------------- */

static void
filters_result(OXTExecContext& ctxt,
               OXTAutoDataRef&& p_digest,
               OXTDataRef& r_digest)
{
    if (p_digest.IsSet())
        r_digest = p_digest.Take();
    else
        ctxt.Throw();
}

void
OXTFiltersEvalMessageDigest(OXTExecContext& ctxt,
                           OXTDataRef p_src,
                           OXTNameRef p_digest_name,
                           OXTDataRef& r_digest)
{
    /* An unknown digest name is an error in the digest type parameter */
    const digest_mapping_t *t_mapping = find_digest(p_digest_name);
    if (t_mapping == nullptr)
    {
        ctxt.LegacyThrow(EE_MESSAGEDIGEST_BADTYPE, OXTNameGetString(p_digest_name));
        return;
    }

    filters_result(ctxt, t_mapping->m_digest_func(p_src), r_digest);
}

void
OXTFiltersEvalMD5Digest(OXTExecContext& ctxt,
                       OXTDataRef p_src,
                       OXTDataRef& r_digest)
{
    filters_result(ctxt, md5_digest(p_src), r_digest);
}

void
OXTFiltersEvalSHA1Digest(OXTExecContext& ctxt,
                        OXTDataRef p_src,
                        OXTDataRef& r_digest)
{
    filters_result(ctxt, sha1_digest(p_src), r_digest);
}
