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

#include "aclipexport.h"
#include "aclipimport.h"

#include <stdlib.h>
#include <string.h>
#include <vector>

// The sound in a WAV, AIFF or AU file (aclipimport.h): it is found where it is, and no
// length that a file says makes the engine look, or write, outside the file.

namespace
{

typedef std::vector<uint8_t> Bytes;

const MCAudioFileContainer kContainers[] = { kMCAudioFileWave, kMCAudioFileAiff, kMCAudioFileAu };

Bytes tone(size_t p_size)
{
	Bytes t_samples(p_size);
	for (size_t i = 0; i < p_size; i++)
		t_samples[i] = (uint8_t)(i * 37 + 11);
	return t_samples;
}

// The file that export makes of these samples
Bytes file_of(MCAudioFileContainer p_container, const Bytes& p_samples, int p_format, uint32_t p_channels, uint32_t p_width, uint32_t p_rate)
{
	uint8_t *t_file = nullptr;
	size_t t_size = 0;
	EXPECT_TRUE(MCAudioEncodeFile(p_container, p_samples . data(), (uint32_t)p_samples . size(), p_format, p_channels, p_width, p_rate, t_file, t_size));
	Bytes t_bytes(t_file, t_file + t_size);
	free(t_file);
	return t_bytes;
}

// What a new clip has before a file says anything
MCAudioFileSound new_sound(void)
{
	MCAudioFileSound t_sound;
	t_sound . start = t_sound . size = 0;
	t_sound . format = kMCAudioSampleSignedLinear;
	t_sound . channels = 1;
	t_sound . width = 1;
	t_sound . rate = 8000;
	return t_sound;
}

// Whether there is a sound, which then lies in the file. The file is in memory of its own
// that ends where it does, so that the checks for memory see a look behind it
bool decode(const Bytes& p_file, MCAudioFileSound& r_sound)
{
	uint8_t *t_file = (uint8_t *)malloc(p_file . size() > 0 ? p_file . size() : 1);
	if (!p_file . empty())
		memcpy(t_file, p_file . data(), p_file . size());
	r_sound = new_sound();
	bool t_found = MCAudioDecodeFile(t_file, p_file . size(), r_sound);
	free(t_file);
	if (t_found)
	{
		EXPECT_LE(r_sound . start, p_file . size());
		EXPECT_LE(r_sound . size, p_file . size() - r_sound . start);
	}
	return t_found;
}

Bytes samples_in(const Bytes& p_file, const MCAudioFileSound& p_sound)
{
	return Bytes(p_file . begin() + p_sound . start, p_file . begin() + p_sound . start + p_sound . size);
}

void put_be32(Bytes& x_file, size_t p_at, uint32_t p_value)
{
	for (int i = 0; i < 4; i++)
		x_file[p_at + i] = (uint8_t)(p_value >> (24 - 8 * i));
}

void put_le32(Bytes& x_file, size_t p_at, uint32_t p_value)
{
	for (int i = 0; i < 4; i++)
		x_file[p_at + i] = (uint8_t)(p_value >> (8 * i));
}

size_t place_of(const Bytes& p_file, const char *p_tag)
{
	for (size_t i = 0; i + 4 <= p_file . size(); i++)
		if (memcmp(&p_file[i], p_tag, 4) == 0)
			return i;
	ADD_FAILURE() << "no " << p_tag;
	return 0;
}

}

TEST(sound_files, wav_gives_its_samples)
{
	for (uint32_t t_width = 1; t_width <= 3; t_width++)
	{
		Bytes t_samples = tone(24 * t_width);
		Bytes t_file = file_of(kMCAudioFileWave, t_samples, kMCAudioSampleUnsignedLinear, 2, t_width, 44100);
		MCAudioFileSound t_sound;
		ASSERT_TRUE(decode(t_file, t_sound));
		EXPECT_EQ(kMCAudioSampleUnsignedLinear, t_sound . format);
		EXPECT_EQ(2, t_sound . channels);
		EXPECT_EQ(t_width, t_sound . width);
		EXPECT_EQ(44100, t_sound . rate);
		EXPECT_EQ(t_samples, samples_in(t_file, t_sound));
	}
}

TEST(sound_files, au_gives_its_samples)
{
	for (uint32_t t_width = 1; t_width <= 3; t_width++)
	{
		Bytes t_samples = tone(24 * t_width);
		Bytes t_file = file_of(kMCAudioFileAu, t_samples, kMCAudioSampleSignedLinear, 1, t_width, 22050);
		MCAudioFileSound t_sound;
		ASSERT_TRUE(decode(t_file, t_sound));
		EXPECT_EQ(kMCAudioSampleSignedLinear, t_sound . format);
		EXPECT_EQ(1, t_sound . channels);
		EXPECT_EQ(t_width, t_sound . width);
		EXPECT_EQ(22050, t_sound . rate);
		EXPECT_EQ(t_samples, samples_in(t_file, t_sound));
	}
	Bytes t_samples = tone(20);
	Bytes t_file = file_of(kMCAudioFileAu, t_samples, kMCAudioSampleMulaw, 1, 1, 8000);
	MCAudioFileSound t_sound;
	ASSERT_TRUE(decode(t_file, t_sound));
	EXPECT_EQ(kMCAudioSampleMulaw, t_sound . format);
	EXPECT_EQ(1, t_sound . width);
	EXPECT_EQ(t_samples, samples_in(t_file, t_sound));
}

TEST(sound_files, aiff_gives_its_samples)
{
	static const uint32_t kRates[] = { 1, 8000, 11025, 22050, 44100, 48000, 65535 };
	for (size_t i = 0; i < sizeof(kRates) / sizeof(kRates[0]); i++)
	{
		Bytes t_samples = tone(40);
		Bytes t_file = file_of(kMCAudioFileAiff, t_samples, kMCAudioSampleSignedLinear, 2, 2, kRates[i]);
		MCAudioFileSound t_sound;
		ASSERT_TRUE(decode(t_file, t_sound));
		EXPECT_EQ(kMCAudioSampleSignedLinear, t_sound . format);
		EXPECT_EQ(2, t_sound . channels);
		EXPECT_EQ(2, t_sound . width);
		EXPECT_EQ(kRates[i], t_sound . rate);
		EXPECT_EQ(t_samples, samples_in(t_file, t_sound));

		// (Its sound can begin later than right away)
		size_t t_place = place_of(t_file, "SSND");
		put_be32(t_file, t_place + 8, 12);
		ASSERT_TRUE(decode(t_file, t_sound));
		EXPECT_EQ(Bytes(t_samples . begin() + 12, t_samples . end()), samples_in(t_file, t_sound));
		put_be32(t_file, t_place + 8, 41);
		EXPECT_FALSE(decode(t_file, t_sound));
	}
}

TEST(sound_files, other_chunks_are_passed_over)
{
	static const uint8_t kList[] = { 'L', 'I', 'S', 'T', 6, 0, 0, 0, 'I', 'N', 'F', 'O', 1, 2 };
	Bytes t_samples = tone(32);
	Bytes t_plain = file_of(kMCAudioFileWave, t_samples, kMCAudioSampleUnsignedLinear, 1, 2, 8000);
	static const char *kBefore[] = { "fmt ", "data" };
	for (size_t i = 0; i < 2; i++)
	{
		Bytes t_file = t_plain;
		t_file . insert(t_file . begin() + place_of(t_file, kBefore[i]), kList, kList + sizeof(kList));
		MCAudioFileSound t_sound;
		ASSERT_TRUE(decode(t_file, t_sound)) << kBefore[i];
		EXPECT_EQ(8000, t_sound . rate);
		EXPECT_EQ(t_samples, samples_in(t_file, t_sound));
	}
}

// A chunk of an odd length has a NUL after it that its length doesn't count, or should have
TEST(sound_files, chunks_of_an_odd_length_are_passed_over)
{
	static const uint8_t kList[] = { 'L', 'I', 'S', 'T', 5, 0, 0, 0, 'I', 'N', 'F', 'O', 1, 0 };
	Bytes t_samples = tone(32);
	Bytes t_plain = file_of(kMCAudioFileWave, t_samples, kMCAudioSampleUnsignedLinear, 1, 2, 8000);
	for (size_t t_length = sizeof(kList) - 1; t_length <= sizeof(kList); t_length++)
	{
		Bytes t_file = t_plain;
		t_file . insert(t_file . begin() + place_of(t_file, "data"), kList, kList + t_length);
		MCAudioFileSound t_sound;
		ASSERT_TRUE(decode(t_file, t_sound)) << t_length;
		EXPECT_EQ(t_samples, samples_in(t_file, t_sound));
	}
}

TEST(sound_files, file_of_no_kind_is_all_samples)
{
	Bytes t_file = tone(50);
	MCAudioFileSound t_sound;
	ASSERT_TRUE(decode(t_file, t_sound));
	EXPECT_EQ(11000, t_sound . rate);
	EXPECT_EQ(1, t_sound . channels);
	EXPECT_EQ(1, t_sound . width);
	EXPECT_EQ(t_file, samples_in(t_file, t_sound));

	// (Not a WAV file: it ends before it says so)
	Bytes t_short(4);
	memcpy(t_short . data(), "RIFF", 4);
	ASSERT_TRUE(decode(t_short, t_sound));
	EXPECT_EQ(t_short, samples_in(t_short, t_sound));
}

// A program that writes a sound while it makes it doesn't know how long it gets, and says
// that it is as long as can be
TEST(sound_files, sound_ends_where_its_file_does)
{
	Bytes t_samples = tone(32);
	static const uint32_t kSaid[] = { 33, 1000, 2000000, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF };
	for (size_t i = 0; i < sizeof(kSaid) / sizeof(kSaid[0]); i++)
	{
		MCAudioFileSound t_sound;
		Bytes t_wav = file_of(kMCAudioFileWave, t_samples, kMCAudioSampleUnsignedLinear, 1, 2, 8000);
		put_le32(t_wav, place_of(t_wav, "data") + 4, kSaid[i]);
		ASSERT_TRUE(decode(t_wav, t_sound)) << kSaid[i];
		EXPECT_EQ(t_samples, samples_in(t_wav, t_sound)) << kSaid[i];

		Bytes t_aiff = file_of(kMCAudioFileAiff, t_samples, kMCAudioSampleSignedLinear, 1, 2, 8000);
		put_be32(t_aiff, place_of(t_aiff, "SSND") + 4, kSaid[i] < 100 ? 100 : kSaid[i]);
		ASSERT_TRUE(decode(t_aiff, t_sound)) << kSaid[i];
		EXPECT_EQ(t_aiff . size(), t_sound . start + t_sound . size) << kSaid[i];
	}
}

TEST(sound_files, au_that_begins_behind_its_end_has_no_sound)
{
	static const uint32_t kStart[] = { 57, 4000, 0x80000000, 0xFFFFFFFF };
	for (size_t i = 0; i < sizeof(kStart) / sizeof(kStart[0]); i++)
	{
		Bytes t_file = file_of(kMCAudioFileAu, tone(32), kMCAudioSampleSignedLinear, 1, 2, 8000);
		ASSERT_EQ(56u, t_file . size());
		put_be32(t_file, 4, kStart[i]);
		MCAudioFileSound t_sound;
		EXPECT_FALSE(decode(t_file, t_sound)) << kStart[i];
	}
}

TEST(sound_files, aiff_without_a_sound_has_none)
{
	Bytes t_file = file_of(kMCAudioFileAiff, tone(32), kMCAudioSampleSignedLinear, 1, 2, 8000);
	size_t t_place = place_of(t_file, "SSND");
	MCAudioFileSound t_sound;
	EXPECT_FALSE(decode(Bytes(t_file . begin(), t_file . begin() + t_place), t_sound));
	// (What comes before the samples is longer than all of it)
	put_be32(t_file, t_place + 4, 7);
	EXPECT_FALSE(decode(t_file, t_sound));
}

// Wherever a file ends, and whatever any four bytes of it say, there is a sound in it or none
TEST(sound_files, damaged_file_is_read_no_further_than_it_goes)
{
	static const uint32_t kValues[] = { 0, 1, 7, 8, 0x7FFFFFFF, 0x80000000, 0xFFFFFFF0, 0xFFFFFFF8, 0xFFFFFFFF };
	for (size_t c = 0; c < 3; c++)
	{
		Bytes t_file = file_of(kContainers[c], tone(16), kMCAudioSampleSignedLinear, 1, 2, 8000);
		MCAudioFileSound t_sound;
		for (size_t t_length = 0; t_length <= t_file . size(); t_length++)
			decode(Bytes(t_file . begin(), t_file . begin() + t_length), t_sound);
		for (size_t t_at = 0; t_at + 4 <= t_file . size(); t_at++)
			for (size_t v = 0; v < sizeof(kValues) / sizeof(kValues[0]); v++)
			{
				Bytes t_damaged = t_file;
				put_be32(t_damaged, t_at, kValues[v]);
				decode(t_damaged, t_sound);
				put_le32(t_damaged, t_at, kValues[v]);
				decode(t_damaged, t_sound);
			}
	}
}
