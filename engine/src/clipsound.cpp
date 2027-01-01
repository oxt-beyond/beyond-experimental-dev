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
#include "nomemory.h"

double OXTClipSamples::seconds(void) const
{
	uint32_t t_each_second = rate * channels * width;
	return t_each_second != 0 ? (double)size / t_each_second : 0.0;
}

void OXTClipSamplesMakeQuieter(uint8_t *x_samples, size_t p_size, uint32_t p_width, uint32_t p_thousandths)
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

uint2 OXTClipSoundGetVolume(uint2 p_loudness)
{
	return (uint2)(p_loudness * 0xFFFF / 100);
}

// OXT-Beyond: a part of a hundredth is a whole one more, as it always was. But one more came
// where nothing is left over too: 0, 20, 40, 60 and 80 were read back as 1, 21, 41, 61 and 81,
// and a script that kept a playLoudness of 0 and set it again made a sound of it (inherited
// from LiveCode). A volume that the system gives back two parts beside what it was set to is
// still that hundredth.
uint2 OXTClipSoundGetLoudness(uint2 p_volume)
{
	const uint4 kBeside = 2 * 100;
	uint4 t_hundredths = p_volume * 100U;
	if (t_hundredths <= kBeside)
		return 0;
	return (uint2)((t_hundredths - kBeside + 0xFFFF - 1) / 0xFFFF);
}

OXTClipFile::OXTClipFile(void)
	: m_file(nil), m_size(0), m_samples()
{
}

OXTClipFile::~OXTClipFile(void)
{
	free(m_file);
}

bool OXTClipFile::make(OXTAudioFileContainer p_container, const OXTClipSamples& p_samples)
{
	free(m_file);
	m_file = nil;
	if (!OXTAudioEncodeFile(p_container, p_samples . data, p_samples . size, p_samples . format,
	                       p_samples . channels, p_samples . width, p_samples . rate, m_file, m_size))
	{
		// (The size of a file that there was no memory for: the clip can't be heard)
		if (m_size != 0)
			OXTNoMemoryTellScript();
		return false;
	}

	if (p_container == kOXTAudioFileWave)
	{
		OXTAudioFileSound t_sound;
		if (!OXTAudioDecodeFile(m_file, m_size, t_sound))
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

OXTClipSound *OXTClipSound::play(const OXTClipSamples& p_samples, uint2 p_loudness, bool p_looping)
{
	return nil;
}

uint2 OXTClipSound::getplayloudness(OXTClipSound *p_playing)
{
	return 0;
}

void OXTClipSound::setplayloudness(OXTClipSound *p_playing, uint2 p_loudness)
{
}

#endif
