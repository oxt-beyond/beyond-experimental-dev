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

#include "aclip.h"
#include "templateobjects.h"

#include "clipsound.h"

namespace
{

// A clip on the "wave mapper", which is the speaker that the user has chosen
class WindowsClipSound: public MCClipSound
{
public:
	WindowsClipSound(void)
		: m_out(nil), m_is_prepared(false)
	{
		memset(&m_header, 0, sizeof(m_header));
	}

	virtual ~WindowsClipSound(void)
	{
		if (m_out == nil)
			return;
		waveOutReset(m_out);
		if (m_is_prepared)
			waveOutUnprepareHeader(m_out, &m_header, sizeof(m_header));
		waveOutClose(m_out);
	}

	bool start(const MCClipSamples& p_samples, uint2 p_loudness, bool p_looping);

	virtual bool isplaying(void)
	{
		return (m_header . dwFlags & WHDR_DONE) == 0;
	}

	HWAVEOUT getout(void) const { return m_out; }

private:
	MCClipFile m_file;
	HWAVEOUT m_out;
	WAVEHDR m_header;
	bool m_is_prepared;
};

HWAVEOUT open(uint32_t p_channels, uint32_t p_width, uint32_t p_rate)
{
	WAVEFORMATEX t_format;
	t_format . wFormatTag = WAVE_FORMAT_PCM;
	t_format . nChannels = (WORD)p_channels;
	t_format . nSamplesPerSec = p_rate;
	t_format . nAvgBytesPerSec = p_rate * p_channels * p_width;
	t_format . nBlockAlign = (WORD)(p_width * p_channels);
	t_format . wBitsPerSample = (WORD)(p_width * 8);
	t_format . cbSize = 0;
	HWAVEOUT t_out;
	if (waveOutOpen(&t_out, WAVE_MAPPER, &t_format, 0, 0, CALLBACK_NULL | WAVE_ALLOWSYNC) != MMSYSERR_NOERROR)
		return nil;
	return t_out;
}

// The same for the left and the right
void set_volume(HWAVEOUT p_out, WORD p_volume)
{
	waveOutSetVolume(p_out, p_volume | (p_volume << 16));
}

// Of 100, or 0 if it can't be told
uint2 get_volume(HWAVEOUT p_out)
{
	DWORD t_volume;
	if (p_out == nil || waveOutGetVolume(p_out, &t_volume) != MMSYSERR_NOERROR)
		return 0;
	return (uint2)MCU_min((t_volume & 0xFFFF) * 100 / 0xFFFF + 1, 100U);
}

bool WindowsClipSound::start(const MCClipSamples& p_samples, uint2 p_loudness, bool p_looping)
{
	if (!m_file . make(kMCAudioFileWave, p_samples))
		return false;
	MCClipSamples t_samples = m_file . samples();
	m_out = open(t_samples . channels, t_samples . width, t_samples . rate);
	if (m_out == nil)
		return false;

	set_volume(m_out, MCTemplatesGetAudioClip() -> getloudness() * p_loudness * 0xFFFF / 10000);

	m_header . lpData = (LPSTR)t_samples . data;
	m_header . dwBufferLength = t_samples . size;
	m_header . dwLoops = p_looping ? MAXUINT2 : 1;
	if (waveOutPrepareHeader(m_out, &m_header, sizeof(m_header)) != MMSYSERR_NOERROR)
		return false;
	m_is_prepared = true;
	if (p_looping)
		m_header . dwFlags |= WHDR_BEGINLOOP | WHDR_ENDLOOP;
	return waveOutWrite(m_out, &m_header, sizeof(m_header)) == MMSYSERR_NOERROR;
}

// The volume belongs to a sound that plays. Without one, it is that of a plain one
class PlainOut
{
public:
	PlainOut(void) : m_out(open(1, 1, 22050)) {}
	~PlainOut(void) { if (m_out != nil) waveOutClose(m_out); }
	PlainOut(const PlainOut&) = delete;
	PlainOut& operator = (const PlainOut&) = delete;
	HWAVEOUT get(void) const { return m_out; }

private:
	HWAVEOUT m_out;
};

}

MCClipSound *MCClipSound::play(const MCClipSamples& p_samples, uint2 p_loudness, bool p_looping)
{
	WindowsClipSound *t_sound = new (nothrow) WindowsClipSound;
	if (t_sound != nil && !t_sound -> start(p_samples, p_loudness, p_looping))
	{
		delete t_sound;
		t_sound = nil;
	}
	return t_sound;
}

uint2 MCClipSound::getplayloudness(MCClipSound *p_playing)
{
	if (p_playing != nil)
		return get_volume(static_cast<WindowsClipSound *>(p_playing) -> getout());
	PlainOut t_out;
	return get_volume(t_out . get());
}

void MCClipSound::setplayloudness(MCClipSound *p_playing, uint2 p_loudness)
{
	WORD t_volume = (WORD)(p_loudness * MAXUINT2 / 100);
	if (p_playing != nil)
	{
		set_volume(static_cast<WindowsClipSound *>(p_playing) -> getout(), t_volume);
		return;
	}
	PlainOut t_out;
	if (t_out . get() != nil)
		set_volume(t_out . get(), t_volume);
}
