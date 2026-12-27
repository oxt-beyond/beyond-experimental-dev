/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond, a fork of LiveCode Community.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

#include "aclipimport.h"
#include "aclipexport.h"

#include <string.h>

// (These and what follows ask for no byte that is not there: each place is
// checked with "holds" first)

static bool holds(size_t p_size, size_t p_at, size_t p_count)
{
	return p_at <= p_size && p_count <= p_size - p_at;
}

static bool is_tag(const uint8_t *p_at, const char *p_tag)
{
	return memcmp(p_at, p_tag, 4) == 0;
}

static uint32_t get_be32(const uint8_t *p_at)
{
	return ((uint32_t)p_at[0] << 24) | ((uint32_t)p_at[1] << 16) | ((uint32_t)p_at[2] << 8) | p_at[3];
}

static uint16_t get_be16(const uint8_t *p_at)
{
	return (uint16_t)((p_at[0] << 8) | p_at[1]);
}

static uint32_t get_le32(const uint8_t *p_at)
{
	return ((uint32_t)p_at[3] << 24) | ((uint32_t)p_at[2] << 16) | ((uint32_t)p_at[1] << 8) | p_at[0];
}

static uint16_t get_le16(const uint8_t *p_at)
{
	return (uint16_t)((p_at[1] << 8) | p_at[0]);
}

// The whole samples a second in the 80-bit IEEE extended number of an AIFF
// file, which put_extended of aclipexport.cpp writes. A clip keeps the low
// 16 bits of a rate
static uint16_t get_extended_rate(const uint8_t *p_at)
{
	int32_t t_exponent = (get_be16(p_at) & 0x7FFF) - 16383;
	if (t_exponent < 0 || t_exponent > 31)
		return 0;
	uint32_t t_rate = get_be32(p_at + 2) >> (31 - t_exponent);
	return (uint16_t)((p_at[0] & 0x80) != 0 ? 0 - t_rate : t_rate);
}

// The samples from p_start on, of which the file says there are p_said bytes
static bool set_samples(size_t p_size, size_t p_start, size_t p_said, MCAudioFileSound &x_sound)
{
	if (p_start > p_size)
		return false;
	x_sound . start = p_start;
	x_sound . size = p_said < p_size - p_start ? p_said : p_size - p_start;
	return true;
}

static bool decode_au(const uint8_t *p_file, size_t p_size, MCAudioFileSound &x_sound)
{
	if (!holds(p_size, 0, 24))
		return false;
	switch (get_be32(p_file + 12))
	{
	case 0:
	case 1:
		x_sound . width = 1;
		x_sound . format = kMCAudioSampleMulaw;
		break;
	case 2:
		x_sound . width = 1;
		break;
	case 3:
		x_sound . width = 2;
		break;
	case 4:
	case 5:
		x_sound . width = 3;
		break;
	}
	x_sound . rate = (uint16_t)get_be32(p_file + 16);
	x_sound . channels = (uint16_t)get_be32(p_file + 20);
	// (All that follows the header is the sound, whatever length it says)
	return set_samples(p_size, get_be32(p_file + 4), p_size, x_sound);
}

static bool decode_aiff(const uint8_t *p_file, size_t p_size, MCAudioFileSound &x_sound)
{
	size_t t_at = 12;
	while (holds(p_size, t_at, 8))
	{
		size_t t_length = get_be32(p_file + t_at + 4);
		if (is_tag(p_file + t_at, "COMM"))
		{
			if (!holds(p_size, t_at, 26))
				return false;
			x_sound . channels = get_be16(p_file + t_at + 8);
			x_sound . width = get_be16(p_file + t_at + 14) >> 3;
			x_sound . rate = get_extended_rate(p_file + t_at + 16);
		}
		else if (is_tag(p_file + t_at, "SSND"))
		{
			// (Eight bytes come before the sound: how many more do, and the
			// size of blocks, which nothing uses)
			if (t_length < 8 || !holds(p_size, t_at, 16))
				return false;
			size_t t_offset = get_be32(p_file + t_at + 8);
			if (t_offset > t_length - 8)
				return false;
			return set_samples(p_size, t_at + 16 + t_offset, t_length - 8 - t_offset, x_sound);
		}
		t_length += t_length & 1;
		if (!holds(p_size, t_at + 8, t_length))
			return false;
		t_at += 8 + t_length;
	}
	return false;
}

static bool skip_wave_chunk(const uint8_t *p_file, size_t p_size, size_t &x_at)
{
	size_t t_length = get_le32(p_file + x_at + 4);
	if (!holds(p_size, x_at + 8, t_length))
		return false;
	x_at += 8 + t_length;
	// (A chunk of an odd length has a NUL after it, but not every program writes one)
	if ((t_length & 1) != 0 && x_at < p_size && p_file[x_at] == 0)
		x_at++;
	return true;
}

// The next chunk of that name at or after x_at
static bool find_wave_chunk(const uint8_t *p_file, size_t p_size, const char *p_tag, size_t &x_at)
{
	while (holds(p_size, x_at, 8))
	{
		if (is_tag(p_file + x_at, p_tag))
			return true;
		if (!skip_wave_chunk(p_file, p_size, x_at))
			return false;
	}
	return false;
}

static bool decode_wave(const uint8_t *p_file, size_t p_size, MCAudioFileSound &x_sound)
{
	size_t t_at = 12;
	if (!find_wave_chunk(p_file, p_size, "fmt ", t_at) || !holds(p_size, t_at, 24))
		return false;
	x_sound . channels = get_le16(p_file + t_at + 10);
	x_sound . rate = get_le16(p_file + t_at + 12);
	x_sound . width = get_le16(p_file + t_at + 22) >> 3;
	x_sound . format = kMCAudioSampleUnsignedLinear;

	return skip_wave_chunk(p_file, p_size, t_at) &&
	       find_wave_chunk(p_file, p_size, "data", t_at) &&
	       set_samples(p_size, t_at + 8, get_le32(p_file + t_at + 4), x_sound);
}

bool MCAudioDecodeFile(const uint8_t *p_file, size_t p_size, MCAudioFileSound &x_sound)
{
	if (holds(p_size, 0, 4) && is_tag(p_file, ".snd"))
		return decode_au(p_file, p_size, x_sound);
	if ((holds(p_size, 0, 4) && is_tag(p_file, "FORM")) ||
	    (holds(p_size, 8, 4) && is_tag(p_file + 8, "AIFF")))
		return decode_aiff(p_file, p_size, x_sound);
	if (holds(p_size, 0, 12) && is_tag(p_file, "RIFF") && is_tag(p_file + 8, "WAVE"))
		return decode_wave(p_file, p_size, x_sound);
	x_sound . rate = 11000;
	return set_samples(p_size, 0, p_size, x_sound);
}
