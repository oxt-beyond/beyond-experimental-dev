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

#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "uidc.h"
#include "image.h"

#include <vector>

#if defined(__linux__)
#include <sys/mman.h>
#include <sys/resource.h>
#include <unistd.h>
#include <cstdio>
#endif

// The run length encoding the engine keeps pictures in (irle.cpp). A
// picture of up to MAX_PLANES colours is split into a bit plane for each
// colour, and a transparent colour's plane becomes the mask. The size of
// the planes was 32-bit: those of a tall, narrow picture (a BMP one pixel
// wide and 600 million tall, a file of 68 bytes) wrapped round to a small
// buffer, which the planes after the first were written far past. When
// there was no memory for the planes, the compressor read the mask's plane
// through nil; with more colours, it went on as if the colours had been
// encoded. Each ended the engine (the fuzzing of file import found them).
// Planes of more than 4 GB are refused now, as bitmaps are, and a picture
// whose planes or colours cannot be made is not compressed.

bool rle_split_planes(OXTImageIndexedBitmap *p_src, uindex_t t_first_plane, uindex_t p_plane_count,
                      uint8_t *&r_planes, uindex_t &r_plane_stride);

bool rle_true_encode(const uint4 *sptr, uint4 ssize, uint1 *&dptr, uint4 &dsize);
bool rle_run_encode(const uint1 *sptr, uint4 ssize, uint1 *&dptr, uint4 &dsize);
bool rle_true_decode(const uint8_t *sptr, uindex_t ssize, uint32_t *dptr, uindex_t dsize);

static OXTColor s_palette[16] = {{0xffff, 0, 0}, {0, 0xffff, 0}, {0, 0, 0xffff}};

// libFoundation started and stopped around each test, as the number tests
// do: without it, memory that cannot be had ends the process (its error
// for that is made when it starts, OXTErrorThrowOutOfMemory)
class irle : public ::testing::Test
{
protected:
	void SetUp() override
	{
		ASSERT_TRUE(OXTInitialize());
	}

	void TearDown() override
	{
		OXTFinalize();
	}
};

// An indexed picture with these pixels (nil: none, for a picture whose
// pixels must never be read), and colours from s_palette
static OXTImageIndexedBitmap picture(uint32_t p_width, uint32_t p_height, uint32_t p_colours,
                                    uint32_t p_transparent, uint8_t *p_pixels)
{
	OXTImageIndexedBitmap t_picture;
	t_picture.width = p_width;
	t_picture.height = p_height;
	t_picture.stride = p_width;
	t_picture.data = p_pixels;
	t_picture.palette_size = p_colours;
	t_picture.transparent_index = p_transparent;
	t_picture.palette = s_palette;
	return t_picture;
}

TEST_F(irle, a_picture_with_a_transparent_colour_comes_back_the_same)
{
	// Colour 0 and colour 1, with colour 2 transparent
	uint8_t t_pixels[] = {0, 2, 1, 1, 0, 2};
	OXTImageIndexedBitmap t_picture = picture(3, 2, 3, 2, t_pixels);

	OXTImageCompressedBitmap *t_compressed = nil;
	ASSERT_TRUE(OXTImageCompressRLE(&t_picture, t_compressed));
	EXPECT_EQ(t_compressed->color_count, 2U);
	EXPECT_NE(t_compressed->mask, nullptr);

	OXTImageBitmap *t_bitmap = nil;
	ASSERT_TRUE(OXTImageDecompressRLE(t_compressed, t_bitmap));
	ASSERT_EQ(t_bitmap->width, 3U);
	ASSERT_EQ(t_bitmap->height, 2U);
	for (uint32_t y = 0; y < 2; y++)
		for (uint32_t x = 0; x < 3; x++)
		{
			uint32_t t_pixel = t_bitmap->data[y * t_bitmap->stride / 4 + x];
			uint8_t t_red, t_green, t_blue, t_alpha;
			OXTGPixelUnpackNative(t_pixel, t_red, t_green, t_blue, t_alpha);
			uint8_t t_index = t_pixels[y * 3 + x];
			if (t_index == 2)
				EXPECT_EQ(t_alpha, 0) << x << "," << y;
			else
			{
				EXPECT_EQ(t_alpha, 255) << x << "," << y;
				EXPECT_EQ(t_red, t_index == 0 ? 255 : 0) << x << "," << y;
				EXPECT_EQ(t_green, t_index == 1 ? 255 : 0) << x << "," << y;
			}
		}

	OXTImageFreeBitmap(t_bitmap);
	OXTImageFreeCompressedBitmap(t_compressed);
}

// A picture of p_width by p_height, of which one is 0, compressed and
// uncompressed again. It has no pixels, and so no colours. A colour count of
// 0 says that the picture is kept with a colour for each pixel, as data that
// was not there: the text of such an image crashed the engine, and a stack
// saved with one could not be opened again. It has a colour now, whose
// plane is empty.
static void check_picture_with_no_pixels(uint32_t p_width, uint32_t p_height)
{
	SCOPED_TRACE(::testing::Message() << p_width << "x" << p_height);

	OXTImageBitmap *t_picture = nil;
	ASSERT_TRUE(OXTImageBitmapCreate(p_width, p_height, t_picture));

	OXTImageCompressedBitmap *t_compressed = nil;
	ASSERT_TRUE(OXTImageCompressRLE(t_picture, t_compressed));
	EXPECT_EQ(t_compressed->compression, uint32_t(F_RLE));
	EXPECT_EQ(t_compressed->width, p_width);
	EXPECT_EQ(t_compressed->height, p_height);
	EXPECT_EQ(t_compressed->color_count, 1U);
	EXPECT_NE(t_compressed->colors, nullptr);
	EXPECT_NE(t_compressed->planes, nullptr);
	ASSERT_NE(t_compressed->plane_sizes, nullptr);
	EXPECT_EQ(t_compressed->plane_sizes[0], 0U);
	EXPECT_EQ(t_compressed->mask, nullptr);

	OXTImageBitmap *t_bitmap = nil;
	EXPECT_TRUE(OXTImageDecompressRLE(t_compressed, t_bitmap));
	if (t_bitmap != nil)
	{
		EXPECT_EQ(t_bitmap->width, p_width);
		EXPECT_EQ(t_bitmap->height, p_height);
	}

	OXTImageFreeBitmap(t_bitmap);
	OXTImageFreeCompressedBitmap(t_compressed);
	OXTImageFreeBitmap(t_picture);
}

TEST_F(irle, a_picture_with_no_pixels_has_a_colour_and_no_data)
{
	check_picture_with_no_pixels(0, 5);
	check_picture_with_no_pixels(5, 0);
	check_picture_with_no_pixels(0, 0);
}

// What the memory for p_size bytes was used for before
static void use_memory(size_t p_size)
{
	void *t_used = nil;
	ASSERT_TRUE(OXTMemoryAllocate(p_size, t_used));
	memset(t_used, 0xff, p_size);
	OXTMemoryDeallocate(t_used);
}

enum EndsEarly { kFirstPlane, kSecondPlane, kMask };

// A picture of 32 by 100, all red, bar one transparent pixel, which makes that there is a
// mask, or with green in its right half, which has a plane of its own. Nothing is left of the
// data of one of its planes, or of its mask
static void check_picture_that_ends_early(EndsEarly p_what)
{
	SCOPED_TRACE(p_what == kMask ? "the mask" : p_what == kFirstPlane ? "the first plane" : "the second plane");

	std::vector<uint8_t> t_pixels(32 * 100, 0);
	if (p_what == kMask)
		t_pixels[0] = 1;
	else
		for (uint32_t i = 0; i < 32 * 100; i++)
			t_pixels[i] = i % 32 >= 16;
	OXTImageIndexedBitmap t_picture = picture(32, 100, 2, p_what == kMask ? 1 : 256, t_pixels.data());
	OXTImageCompressedBitmap *t_compressed = nil;
	ASSERT_TRUE(OXTImageCompressRLE(&t_picture, t_compressed));
	if (p_what == kMask)
	{
		ASSERT_NE(t_compressed->mask, nullptr);
		t_compressed->mask_size = 0;
	}
	else
	{
		ASSERT_EQ(t_compressed->color_count, 2U);
		t_compressed->plane_sizes[p_what == kFirstPlane ? 0 : 1] = 0;
	}

	use_memory(4 * 100);
	use_memory(4 * 32 * 100);

	OXTImageBitmap *t_bitmap = nil;
	ASSERT_TRUE(OXTImageDecompressRLE(t_compressed, t_bitmap));
	uint32_t t_wrong = 0;
	for (uint32_t y = 0; y < 100; y++)
		for (uint32_t x = 0; x < 32; x++)
		{
			uint8_t t_red, t_green, t_blue, t_alpha;
			OXTGPixelUnpackNative(t_bitmap->data[y * t_bitmap->stride / 4 + x], t_red, t_green, t_blue, t_alpha);
			if (p_what == kMask)
				t_wrong += t_alpha != 0;
			else
				t_wrong += t_red != (p_what == kSecondPlane && x < 16 ? 255 : 0) ||
				           t_green != (p_what == kFirstPlane && x >= 16 ? 255 : 0);
		}
	EXPECT_EQ(t_wrong, 0U);

	OXTImageFreeBitmap(t_bitmap);
	OXTImageFreeCompressedBitmap(t_compressed);
}

TEST_F(irle, a_picture_that_ends_early_has_nothing_after_its_end)
{
	check_picture_that_ends_early(kFirstPlane);
	check_picture_that_ends_early(kSecondPlane);
	check_picture_that_ends_early(kMask);
}

// The same for one with a colour for each pixel: a run of two pixels, and then no more
TEST_F(irle, pixels_that_end_early_have_nothing_after_their_end)
{
	const uint8_t t_data[] = {0x82, 255, 10, 20, 30};
	std::vector<uint32_t> t_pixels(6, 0xffffffff);
	EXPECT_TRUE(rle_true_decode(t_data, sizeof(t_data), t_pixels.data(), 6 * sizeof(uint32_t)));
	const uint32_t t_pixel = OXTGPixelPackNative(10, 20, 30, 255);
	EXPECT_EQ(t_pixels, std::vector<uint32_t>({t_pixel, t_pixel, 0, 0, 0, 0}));
}

TEST_F(irle, planes_of_more_than_4_gb_are_refused)
{
	uint8_t *t_planes = nil;
	uindex_t t_stride = 0;

	// A plane's rows are 4 bytes for a picture up to 32 pixels wide: two
	// planes of 2^29 rows are 4 GB, which wrapped round to a buffer of 1
	// byte. Refused before a pixel is read (this picture has none).
	OXTImageIndexedBitmap t_tall = picture(1, 0x20000000, 2, 256, nil);
	EXPECT_FALSE(rle_split_planes(&t_tall, 0, 2, t_planes, t_stride));
	EXPECT_EQ(t_planes, nullptr);

	// One plane of 2^30 rows is 4 GB too
	OXTImageIndexedBitmap t_taller = picture(1, 0x40000000, 1, 256, nil);
	EXPECT_FALSE(rle_split_planes(&t_taller, 0, 1, t_planes, t_stride));
	EXPECT_EQ(t_planes, nullptr);

	// The 600 million rows of the BMP, with its two colours
	OXTImageIndexedBitmap t_bmp = picture(1, 600000000, 2, 1, nil);
	EXPECT_FALSE(rle_split_planes(&t_bmp, 0, 2, t_planes, t_stride));
	EXPECT_EQ(t_planes, nullptr);
}

TEST_F(irle, a_picture_whose_planes_are_refused_is_not_compressed)
{
	// A transparent colour, whose plane was read through nil
	OXTImageIndexedBitmap t_bmp = picture(1, 600000000, 2, 1, nil);
	OXTImageCompressedBitmap *t_compressed = nil;
	EXPECT_FALSE(OXTImageCompressRLE(&t_bmp, t_compressed));
	EXPECT_EQ(t_compressed, nullptr);

	// and none
	OXTImageIndexedBitmap t_opaque = picture(1, 600000000, 2, 256, nil);
	EXPECT_FALSE(OXTImageCompressRLE(&t_opaque, t_compressed));
	EXPECT_EQ(t_compressed, nullptr);
}

// Pixels with a colour each, encoded and decoded again
static void check_pixels(const std::vector<uint32_t>& p_pixels)
{
	uint4 t_size = uint4(p_pixels.size() * sizeof(uint32_t));
	uint1 *t_data = nil;
	uint4 t_data_size = 0;
	ASSERT_TRUE(rle_true_encode(p_pixels.data(), t_size, t_data, t_data_size));
	// A byte before each 127 pixels, and no more than two runs beyond that
	EXPECT_LE(t_data_size, t_size + t_size / (127 * sizeof(uint32_t)) + 2);

	std::vector<uint32_t> t_pixels(p_pixels.size(), 0x12345678);
	EXPECT_TRUE(rle_true_decode(t_data, t_data_size, t_pixels.data(), t_size));
	EXPECT_TRUE(t_pixels == p_pixels);
	OXTMemoryDeallocate(t_data);
}

TEST_F(irle, pixels_with_a_colour_each_come_back_the_same)
{
	// Few pixels which are all different take more than they did before
	for (uint32_t t_count = 1; t_count < 700; t_count++)
	{
		SCOPED_TRACE(::testing::Message() << t_count << " pixels");
		std::vector<uint32_t> t_all, t_one, t_pairs, t_mixed, t_few;
		uint32_t t_seed = t_count;
		for (uint32_t i = 0; i < t_count; i++)
		{
			t_all.push_back(i * 0x01030509);
			t_one.push_back(0xff00ff00);
			t_pairs.push_back(i / 2);
			t_mixed.push_back(i - (i % 3 == 2 ? 1 : 0));
			t_seed = t_seed * 1103515245 + 12345;
			t_few.push_back((t_seed >> 16) % 3);
		}
		check_pixels(t_all);
		check_pixels(t_one);
		check_pixels(t_pairs);
		check_pixels(t_mixed);
		check_pixels(t_few);
	}
}

// (Not under AddressSanitizer, whose allocator wants far more address space
// than these children may have)
#if defined(__SANITIZE_ADDRESS__)
#define IRLE_ASAN 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define IRLE_ASAN 1
#endif
#endif

#if defined(__linux__) && !defined(IRLE_ASAN) && UINTPTR_MAX > UINT32_MAX

// Memory with nothing in it, of which reading takes none
class NothingButZeros
{
public:
	NothingButZeros(size_t p_size)
		: m_size(p_size),
		  m_data(mmap(nil, p_size, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0))
	{
	}
	~NothingButZeros()
	{
		if (m_data != MAP_FAILED)
			munmap(m_data, m_size);
	}
	bool isthere() const { return m_data != MAP_FAILED; }
	const void *get() const { return m_data; }

private:
	size_t m_size;
	void *m_data;
};

// The largest picture there can be, all of one colour. (A snapshot of an object of 32,000 by
// 32,000 points is nearly as large.) What its runs can take at the most is more than fits in
// 32 bits
TEST_F(irle, the_largest_picture_is_compressed)
{
	uint4 t_size = UINT32_MAX - 3;
	NothingButZeros t_pixels(t_size);
	ASSERT_TRUE(t_pixels.isthere());

	uint1 *t_data = nil;
	uint4 t_data_size = 0;
	ASSERT_TRUE(rle_true_encode(static_cast<const uint4 *>(t_pixels.get()), t_size, t_data, t_data_size));
	uint4 t_count = t_size / sizeof(uint4);
	EXPECT_EQ(t_data_size, 5 * ((t_count + 126) / 127));
	EXPECT_EQ(t_data[0], 0xff);
	EXPECT_EQ(t_data[t_data_size - 5], 0x80 | (t_count % 127));
	OXTMemoryDeallocate(t_data);
}

// The plane of a picture with a great many rows, which take 4 bytes each. Half as much again
// is just more than fits in 32 bits here
TEST_F(irle, the_plane_of_a_picture_with_a_great_many_rows_is_compressed)
{
	uint4 t_size = 2863311532U;
	NothingButZeros t_plane(size_t(t_size) + 1);
	ASSERT_TRUE(t_plane.isthere());

	uint1 *t_data = nil;
	uint4 t_data_size = 0;
	ASSERT_TRUE(rle_run_encode(static_cast<const uint1 *>(t_plane.get()), t_size, t_data, t_data_size));
	EXPECT_EQ(t_data_size, 2 * ((t_size + 126) / 127));
	EXPECT_EQ(t_data[0], 0xff);
	EXPECT_EQ(t_data[t_data_size - 2], 0x80 | (t_size % 127));
	OXTMemoryDeallocate(t_data);
}

#endif

#if defined(__linux__) && GTEST_HAS_DEATH_TEST && !defined(IRLE_ASAN)

// Runs p_picture's compression in a child process (a death test, forked)
// that may have only 64 MB more address space than it has, so that the
// compressor cannot have the memory the picture needs: it must fail, not end
// the engine. Exit status 0 when it failed, 1 when it compressed the picture
// (with _exit: the child must not write out what the parent has buffered).
static void compress_without_memory(OXTImageIndexedBitmap p_picture)
{
	unsigned long t_pages = 0;
	FILE *t_statm = fopen("/proc/self/statm", "r");
	if (t_statm == nil || fscanf(t_statm, "%lu", &t_pages) != 1)
		_exit(2);
	fclose(t_statm);
	struct rlimit t_limit;
	t_limit.rlim_cur = t_limit.rlim_max = t_pages * (unsigned long)sysconf(_SC_PAGESIZE) + (64UL << 20);
	if (setrlimit(RLIMIT_AS, &t_limit) != 0)
		_exit(2);
	OXTImageCompressedBitmap *t_compressed = nil;
	_exit(OXTImageCompressRLE(&p_picture, t_compressed) ? 1 : 0);
}

class irle_death : public irle
{
};

TEST_F(irle_death, no_memory_for_the_planes_is_a_failure)
{
	// Two planes of 128 MB, one of them a transparent colour's: the
	// fuzzer's picture, a BMP 4 pixels wide and 67 million tall, ended the
	// engine so when it was given 2 GB
	EXPECT_EXIT(compress_without_memory(picture(32, 0x2000000, 2, 1, nil)), ::testing::ExitedWithCode(0), "");
}

TEST_F(irle_death, no_memory_for_the_colours_is_a_failure)
{
	// Nine colours, more than the planes take, with a transparent one: 128
	// MB of colours (two pixels a byte), which there is no memory for, and
	// a plane of 32 MB for the mask, which there is. The mask was made, as
	// if the colours had been, from pixels this picture does not have.
	EXPECT_EXIT(compress_without_memory(picture(64, 0x400000, 10, 9, nil)), ::testing::ExitedWithCode(0), "");
}

#endif
