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

#include "osspec.h"

#include "clipsound.h"

#include <dlfcn.h>
#include <errno.h>

// PulseAudio's simple API, which PipeWire answers too. It is loaded when it is first wanted,
// so the engine neither needs libpulse to be built nor to run. The declarations are
// libpulse's own (pulse/simple.h, sample.h and def.h), whose ABI has not changed since
// PulseAudio 0.9.

namespace
{

typedef struct pa_simple pa_simple;
typedef uint64_t pa_usec_t;

enum
{
	kPulseSampleU8 = 0,			// PA_SAMPLE_U8
	kPulseSampleS16LE = 3,		// PA_SAMPLE_S16LE
	kPulseStreamPlayback = 1,	// PA_STREAM_PLAYBACK
	kPulseChannelsMax = 32,		// PA_CHANNELS_MAX
};

struct pa_sample_spec
{
	int format;
	uint32_t rate;
	uint8_t channels;
};

struct pa_buffer_attr
{
	uint32_t maxlength;
	uint32_t tlength;
	uint32_t prebuf;
	uint32_t minreq;
	uint32_t fragsize;
};

struct Pulse
{
	pa_simple *(*make)(const char *, const char *, int, const char *, const char *, const pa_sample_spec *, const void *, const pa_buffer_attr *, int *);
	int (*write)(pa_simple *, const void *, size_t, int *);
	pa_usec_t (*get_latency)(pa_simple *, int *);
	int (*flush)(pa_simple *, int *);
	void (*free)(pa_simple *);
};

template <typename T> bool find(void *p_library, const char *p_name, T& r_function)
{
	r_function = (T)dlsym(p_library, p_name);
	return r_function != nil;
}

// nil if this computer doesn't have it
const Pulse *pulse(void)
{
	static Pulse s_pulse;
	static const bool s_is_there = [](void) -> bool
	{
		void *t_library = dlopen("libpulse-simple.so.0", RTLD_LAZY | RTLD_LOCAL);
		if (t_library == nil)
			return false;
		if (find(t_library, "pa_simple_new", s_pulse . make) &&
		    find(t_library, "pa_simple_write", s_pulse . write) &&
		    find(t_library, "pa_simple_get_latency", s_pulse . get_latency) &&
		    find(t_library, "pa_simple_flush", s_pulse . flush) &&
		    find(t_library, "pa_simple_free", s_pulse . free))
			return true;
		dlclose(t_library);
		return false;
	}();
	return s_is_there ? &s_pulse : nil;
}

// A clip as a stream of PulseAudio's. About a second of it is written ahead, in pieces of
// about 100 ms, so neither a write nor the program waits
class LinuxClipSound: public MCClipSound
{
public:
	LinuxClipSound(void)
		: m_stream(nil), m_next(0), m_looping(false), m_ends_at(0.0)
	{
	}

	// What has not been heard yet is dropped
	virtual ~LinuxClipSound(void)
	{
		if (m_stream == nil)
			return;
		int t_error;
		pulse() -> flush(m_stream, &t_error);
		pulse() -> free(m_stream);
	}

	bool start(const MCClipSamples& p_samples, bool p_looping);
	virtual bool isplaying(void);

private:
	MCClipFile m_file;
	pa_simple *m_stream;
	// What is written next
	uint32_t m_next;
	bool m_looping;
	// When all of it has been heard, once all of it is written
	real8 m_ends_at;

	// The seconds that are written and not yet heard
	bool ahead(real8& r_seconds);
};

bool LinuxClipSound::start(const MCClipSamples& p_samples, bool p_looping)
{
	if (pulse() == nil || !m_file . make(kMCAudioFileWave, p_samples))
		return false;

	MCClipSamples t_samples = m_file . samples();
	if (t_samples . channels > kPulseChannelsMax || t_samples . width > 2)
		return false;

	pa_sample_spec t_spec;
	t_spec . format = t_samples . width == 1 ? kPulseSampleU8 : kPulseSampleS16LE;
	t_spec . rate = t_samples . rate;
	t_spec . channels = (uint8_t)t_samples . channels;

	// Room for 2 seconds, of which about 1 is written ahead, so a write never waits. With no
	// prebuffering playing starts at once, rather than waiting for a buffer to fill that a
	// short clip never fills (with PulseAudio 16 a stream prebuffering even one frame, fed
	// in pieces, waited for ever), and a clip fed too late skips, as playing keeps time,
	// rather than pausing.
	pa_buffer_attr t_attr;
	t_attr . maxlength = (uint32_t)-1;
	t_attr . tlength = t_samples . rate * t_samples . width * t_samples . channels * 2;
	t_attr . prebuf = 0;
	t_attr . minreq = (uint32_t)-1;
	t_attr . fragsize = (uint32_t)-1;

	int t_error;
	m_stream = pulse() -> make(nil, program_invocation_short_name, kPulseStreamPlayback, nil,
	                           "audioClip", &t_spec, nil, &t_attr, &t_error);
	m_looping = p_looping;
	return m_stream != nil;
}

bool LinuxClipSound::ahead(real8& r_seconds)
{
	int t_error;
	pa_usec_t t_latency = pulse() -> get_latency(m_stream, &t_error);
	if (t_latency == (pa_usec_t)-1)
		return false;
	r_seconds = t_latency / 1000000.0;
	return true;
}

bool LinuxClipSound::isplaying(void)
{
	MCClipSamples t_samples = m_file . samples();
	uint32_t t_frame = t_samples . channels * t_samples . width;
	uint32_t t_piece = MCU_max(t_samples . rate / 10, 1U) * t_frame;
	real8 t_ahead;
	while (m_next < t_samples . size || (m_looping && t_samples . size != 0))
	{
		if (m_next >= t_samples . size)
			m_next = 0;
		if (!ahead(t_ahead))
			return false;
		if (t_ahead >= 1.0)
			return true;
		uint32_t t_count = MCU_min(t_piece, t_samples . size - m_next);
		int t_error;
		if (pulse() -> write(m_stream, t_samples . data + m_next, t_count, &t_error) < 0)
			return false;
		m_next += t_count;
	}
	if (m_ends_at == 0.0)
	{
		if (!ahead(t_ahead))
			t_ahead = 0.0;
		m_ends_at = MCS_time() + t_ahead;
	}
	return MCS_time() < m_ends_at;
}

}

MCClipSound *MCClipSound::play(const MCClipSamples& p_samples, uint2 p_loudness, bool p_looping)
{
	LinuxClipSound *t_sound = new (nothrow) LinuxClipSound;
	if (t_sound != nil && !t_sound -> start(p_samples, p_looping))
	{
		delete t_sound;
		t_sound = nil;
	}
	return t_sound;
}

uint2 MCClipSound::getplayloudness(MCClipSound *p_playing)
{
	return 0;
}

void MCClipSound::setplayloudness(MCClipSound *p_playing, uint2 p_loudness)
{
}
