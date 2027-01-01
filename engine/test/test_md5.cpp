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

#include "prefix.h"

#include "md5.h"

#include <string>

#if defined(__linux__)
#include <sys/mman.h>
#endif

// What md5Digest gives (md5.cpp), in hexadecimal digits
static std::string DigestOf(const void *p_data, size_t p_length)
{
	md5_state_t t_state;
	md5_byte_t t_digest[16];
	md5_init(&t_state);
	md5_append(&t_state, (const md5_byte_t *)p_data, p_length);
	md5_finish(&t_state, t_digest);

	std::string t_digits;
	for (md5_byte_t t_byte : t_digest)
	{
		t_digits += "0123456789abcdef"[t_byte >> 4];
		t_digits += "0123456789abcdef"[t_byte & 15];
	}
	return t_digits;
}

// The values that come with the algorithm (RFC 1321)
TEST(MD5, GivesTheKnownDigests)
{
	EXPECT_EQ("d41d8cd98f00b204e9800998ecf8427e", DigestOf("", 0));
	EXPECT_EQ("900150983cd24fb0d6963f7d28e17f72", DigestOf("abc", 3));
	EXPECT_EQ("57edf4a22be3c955ac49da2e2107b67a",
		DigestOf("12345678901234567890123456789012345678901234567890123456789012345678901234567890", 80));
}

#if defined(__linux__) && defined(__LP64__) && defined(MODE_STANDALONE)
// An int does not count this far, and the digest was that of nothing. (All of it is one
// and the same empty page for Linux, so it takes no memory. It takes four seconds: one
// kind of the engine is enough.)
TEST(MD5, GivesThatOfMoreThanAnIntCounts)
{
	size_t t_length = (size_t)INT32_MAX + 1;
	void *t_zeros = mmap(NULL, t_length, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
	ASSERT_NE(MAP_FAILED, t_zeros);
	EXPECT_EQ("a981130cf2b7e09f4686dc273cf7187e", DigestOf(t_zeros, t_length));
	munmap(t_zeros, t_length);
}
#endif
