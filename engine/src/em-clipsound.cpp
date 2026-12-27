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

#include "clipsound.h"

// The browser plays the samples (em-sound.js), at a playLoudness that is kept here

extern "C" uint32_t MCEmscriptenSoundPlay(const void *p_samples, uint32_t p_size, uint32_t p_format, uint32_t p_width, uint32_t p_channels, uint32_t p_rate, uint32_t p_loudness, bool p_looping);
extern "C" bool MCEmscriptenSoundIsPlaying(uint32_t p_sound);
extern "C" void MCEmscriptenSoundStop(uint32_t p_sound);
extern "C" void MCEmscriptenSoundSetVolume(uint32_t p_loudness);

namespace
{

class WebClipSound: public MCClipSound
{
public:
	WebClipSound(uint32_t p_sound) : m_sound(p_sound) {}
	virtual ~WebClipSound(void) { MCEmscriptenSoundStop(m_sound); }

	// (One that loops plays until it is stopped)
	virtual bool isplaying(void) { return MCEmscriptenSoundIsPlaying(m_sound); }

private:
	uint32_t m_sound;
};

uint2 s_play_loudness = 100;

}

// Without the browser's Web Audio there is none
MCClipSound *MCClipSound::play(const MCClipSamples& p_samples, uint2 p_loudness, bool p_looping)
{
	uint32_t t_sound = MCEmscriptenSoundPlay(p_samples . data, p_samples . size, p_samples . format, p_samples . width,
	                                         p_samples . channels, p_samples . rate, p_loudness, p_looping);
	return t_sound != 0 ? new (nothrow) WebClipSound(t_sound) : nil;
}

uint2 MCClipSound::getplayloudness(MCClipSound *p_playing)
{
	return s_play_loudness;
}

void MCClipSound::setplayloudness(MCClipSound *p_playing, uint2 p_loudness)
{
	s_play_loudness = p_loudness;
	MCEmscriptenSoundSetVolume(p_loudness);
}
