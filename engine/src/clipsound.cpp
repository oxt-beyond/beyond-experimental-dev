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


#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "aclipimport.h"
#include "clipsound.h"

double MCClipSamples::seconds(void) const
{
	uint32_t t_each_second = rate * channels * width;
	return t_each_second != 0 ? (double)size / t_each_second : 0.0;
}

void MCClipSamplesMakeQuieter(uint8_t *x_samples, size_t p_size, uint32_t p_width, uint32_t p_thousandths)
{
	if (p_thousandths >= 1000)
		return;
	int64_t t_factor = p_thousandths;
	if (p_width == 1)
	{
		// (128 is silence)
		for (size_t i = 0; i < p_size; i++)
			x_samples[i] = (uint8_t)(128 + (x_samples[i] - 128) * t_factor / 1000);
		return;
	}
	for (size_t i = 0; i + p_width <= p_size; i += p_width)
	{
		// (The highest byte has the sign)
		int32_t t_value = (int8_t)x_samples[i + p_width - 1];
		for (uint32_t j = p_width - 1; j-- > 0;)
			t_value = t_value * 256 + x_samples[i + j];
		t_value = (int32_t)(t_value * t_factor / 1000);
		for (uint32_t j = 0; j < p_width; j++)
			x_samples[i + j] = (uint8_t)((uint32_t)t_value >> (8 * j));
	}
}

MCClipFile::MCClipFile(void)
	: m_file(nil), m_size(0), m_samples()
{
}

MCClipFile::~MCClipFile(void)
{
	free(m_file);
}

bool MCClipFile::make(MCAudioFileContainer p_container, const MCClipSamples& p_samples)
{
	free(m_file);
	m_file = nil;
	if (!MCAudioEncodeFile(p_container, p_samples . data, p_samples . size, p_samples . format,
	                       p_samples . channels, p_samples . width, p_samples . rate, m_file, m_size))
		return false;

	if (p_container == kMCAudioFileWave)
	{
		MCAudioFileSound t_sound;
		if (!MCAudioDecodeFile(m_file, m_size, t_sound))
			return false;
		m_samples . data = m_file + t_sound . start;
		m_samples . size = (uint32_t)t_sound . size;
		m_samples . format = t_sound . format;
		m_samples . channels = t_sound . channels;
		m_samples . width = t_sound . width;
		m_samples . rate = t_sound . rate;
	}
	return true;
}

#if !defined(_DESKTOP) && !defined(__EMSCRIPTEN__)

MCClipSound *MCClipSound::play(const MCClipSamples& p_samples, uint2 p_loudness, bool p_looping)
{
	return nil;
}

uint2 MCClipSound::getplayloudness(MCClipSound *p_playing)
{
	return 0;
}

void MCClipSound::setplayloudness(MCClipSound *p_playing, uint2 p_loudness)
{
}

#endif
