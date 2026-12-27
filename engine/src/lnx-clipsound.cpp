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

#include <vector>

// PulseAudio, which PipeWire answers too. It is loaded when it is first wanted, so the engine
// neither needs libpulse to be built nor to run. The declarations are libpulse's own
// (pulse/def.h, sample.h, context.h, stream.h and thread-mainloop.h), whose ABI has not
// changed since PulseAudio 0.9.

namespace
{

typedef struct pa_threaded_mainloop pa_threaded_mainloop;
typedef struct pa_mainloop_api pa_mainloop_api;
typedef struct pa_context pa_context;
typedef struct pa_stream pa_stream;
typedef uint64_t pa_usec_t;

enum
{
	kPulseSampleU8 = 0,						// PA_SAMPLE_U8
	kPulseSampleS16LE = 3,					// PA_SAMPLE_S16LE
	kPulseSampleS24LE = 9,					// PA_SAMPLE_S24LE
	kPulseChannelsMax = 32,					// PA_CHANNELS_MAX
	kPulseContextReady = 4,					// PA_CONTEXT_READY
	kPulseContextFailed = 5,				// PA_CONTEXT_FAILED
	kPulseStreamReady = 2,					// PA_STREAM_READY
	kPulseStreamFailed = 3,					// PA_STREAM_FAILED
	kPulseStreamInterpolateTiming = 0x2,	// PA_STREAM_INTERPOLATE_TIMING
	kPulseStreamAutoTimingUpdate = 0x8,		// PA_STREAM_AUTO_TIMING_UPDATE
	kPulseStreamAdjustLatency = 0x2000,		// PA_STREAM_ADJUST_LATENCY
	kPulseSeekRelative = 0,					// PA_SEEK_RELATIVE
	kPulseErrorNoData = 16,					// PA_ERR_NODATA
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
	pa_threaded_mainloop *(*loop_new)(void);
	int (*loop_start)(pa_threaded_mainloop *);
	void (*loop_stop)(pa_threaded_mainloop *);
	void (*loop_free)(pa_threaded_mainloop *);
	void (*loop_lock)(pa_threaded_mainloop *);
	void (*loop_unlock)(pa_threaded_mainloop *);
	void (*loop_wait)(pa_threaded_mainloop *);
	void (*loop_signal)(pa_threaded_mainloop *, int);
	pa_mainloop_api *(*loop_get_api)(pa_threaded_mainloop *);

	pa_context *(*context_new)(pa_mainloop_api *, const char *);
	void (*context_set_state_callback)(pa_context *, void (*)(pa_context *, void *), void *);
	int (*context_connect)(pa_context *, const char *, int, const void *);
	void (*context_disconnect)(pa_context *);
	void (*context_unref)(pa_context *);
	int (*context_get_state)(const pa_context *);
	int (*context_errno)(const pa_context *);

	pa_stream *(*stream_new)(pa_context *, const char *, const pa_sample_spec *, const void *);
	void (*stream_set_state_callback)(pa_stream *, void (*)(pa_stream *, void *), void *);
	void (*stream_set_latency_update_callback)(pa_stream *, void (*)(pa_stream *, void *), void *);
	int (*stream_connect_playback)(pa_stream *, const char *, const pa_buffer_attr *, int, const void *, pa_stream *);
	int (*stream_get_state)(const pa_stream *);
	int (*stream_get_latency)(pa_stream *, pa_usec_t *, int *);
	int (*stream_write)(pa_stream *, const void *, size_t, void (*)(void *), int64_t, int);
	int (*stream_disconnect)(pa_stream *);
	void (*stream_unref)(pa_stream *);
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
		void *t_library = dlopen("libpulse.so.0", RTLD_LAZY | RTLD_LOCAL);
		if (t_library == nil)
			return false;
		if (find(t_library, "pa_threaded_mainloop_new", s_pulse . loop_new) &&
		    find(t_library, "pa_threaded_mainloop_start", s_pulse . loop_start) &&
		    find(t_library, "pa_threaded_mainloop_stop", s_pulse . loop_stop) &&
		    find(t_library, "pa_threaded_mainloop_free", s_pulse . loop_free) &&
		    find(t_library, "pa_threaded_mainloop_lock", s_pulse . loop_lock) &&
		    find(t_library, "pa_threaded_mainloop_unlock", s_pulse . loop_unlock) &&
		    find(t_library, "pa_threaded_mainloop_wait", s_pulse . loop_wait) &&
		    find(t_library, "pa_threaded_mainloop_signal", s_pulse . loop_signal) &&
		    find(t_library, "pa_threaded_mainloop_get_api", s_pulse . loop_get_api) &&
		    find(t_library, "pa_context_new", s_pulse . context_new) &&
		    find(t_library, "pa_context_set_state_callback", s_pulse . context_set_state_callback) &&
		    find(t_library, "pa_context_connect", s_pulse . context_connect) &&
		    find(t_library, "pa_context_disconnect", s_pulse . context_disconnect) &&
		    find(t_library, "pa_context_unref", s_pulse . context_unref) &&
		    find(t_library, "pa_context_get_state", s_pulse . context_get_state) &&
		    find(t_library, "pa_context_errno", s_pulse . context_errno) &&
		    find(t_library, "pa_stream_new", s_pulse . stream_new) &&
		    find(t_library, "pa_stream_set_state_callback", s_pulse . stream_set_state_callback) &&
		    find(t_library, "pa_stream_set_latency_update_callback", s_pulse . stream_set_latency_update_callback) &&
		    find(t_library, "pa_stream_connect_playback", s_pulse . stream_connect_playback) &&
		    find(t_library, "pa_stream_get_state", s_pulse . stream_get_state) &&
		    find(t_library, "pa_stream_get_latency", s_pulse . stream_get_latency) &&
		    find(t_library, "pa_stream_write", s_pulse . stream_write) &&
		    find(t_library, "pa_stream_disconnect", s_pulse . stream_disconnect) &&
		    find(t_library, "pa_stream_unref", s_pulse . stream_unref))
			return true;
		dlclose(t_library);
		return false;
	}();
	return s_is_there ? &s_pulse : nil;
}

// A connection of its own to PulseAudio, and what plays there. PulseAudio has a thread for it,
// which only ever wakes the engine's when that waits here
class PulseStream
{
public:
	PulseStream(void) : m_loop(nil), m_context(nil), m_stream(nil) {}
	// What has not been heard yet is dropped
	~PulseStream(void);
	PulseStream(const PulseStream&) = delete;
	PulseStream& operator = (const PulseStream&) = delete;

	bool open(const pa_sample_spec& p_spec, const pa_buffer_attr& p_attr);

	// These bytes come after what is written, or in place of the last ones of it, so many
	// before its end. What of those has been heard by now stays as it was
	bool write(const void *p_bytes, size_t p_count, uint64_t p_before_end);

	// The seconds that are written and not yet heard
	bool ahead(real8& r_seconds);

private:
	pa_threaded_mainloop *m_loop;
	pa_context *m_context;
	pa_stream *m_stream;

	bool connect(const pa_sample_spec& p_spec, const pa_buffer_attr& p_attr);

	template <typename T> static void changed(T *, void *p_self)
	{
		pulse() -> loop_signal(static_cast<PulseStream *>(p_self) -> m_loop, 0);
	}
};

// While this is there, PulseAudio's thread does not touch what belongs to it
class PulseLock
{
public:
	explicit PulseLock(pa_threaded_mainloop *p_loop) : m_loop(p_loop) { pulse() -> loop_lock(m_loop); }
	~PulseLock(void) { pulse() -> loop_unlock(m_loop); }
	PulseLock(const PulseLock&) = delete;
	PulseLock& operator = (const PulseLock&) = delete;

private:
	pa_threaded_mainloop *m_loop;
};

PulseStream::~PulseStream(void)
{
	if (m_loop == nil)
		return;
	pulse() -> loop_stop(m_loop);
	if (m_stream != nil)
	{
		pulse() -> stream_disconnect(m_stream);
		pulse() -> stream_unref(m_stream);
	}
	if (m_context != nil)
	{
		pulse() -> context_disconnect(m_context);
		pulse() -> context_unref(m_context);
	}
	pulse() -> loop_free(m_loop);
}

bool PulseStream::open(const pa_sample_spec& p_spec, const pa_buffer_attr& p_attr)
{
	m_loop = pulse() -> loop_new();
	if (m_loop == nil)
		return false;
	PulseLock t_lock(m_loop);
	return connect(p_spec, p_attr);
}

bool PulseStream::connect(const pa_sample_spec& p_spec, const pa_buffer_attr& p_attr)
{
	m_context = pulse() -> context_new(pulse() -> loop_get_api(m_loop), program_invocation_short_name);
	if (m_context == nil)
		return false;
	pulse() -> context_set_state_callback(m_context, changed<pa_context>, this);
	if (pulse() -> context_connect(m_context, nil, 0, nil) < 0 || pulse() -> loop_start(m_loop) < 0)
		return false;
	int t_state;
	while ((t_state = pulse() -> context_get_state(m_context)) != kPulseContextReady)
	{
		if (t_state >= kPulseContextFailed)
			return false;
		pulse() -> loop_wait(m_loop);
	}

	m_stream = pulse() -> stream_new(m_context, "audioClip", &p_spec, nil);
	if (m_stream == nil)
		return false;
	pulse() -> stream_set_state_callback(m_stream, changed<pa_stream>, this);
	pulse() -> stream_set_latency_update_callback(m_stream, changed<pa_stream>, this);
	if (pulse() -> stream_connect_playback(m_stream, nil, &p_attr,
	                                       kPulseStreamInterpolateTiming | kPulseStreamAutoTimingUpdate | kPulseStreamAdjustLatency,
	                                       nil, nil) < 0)
		return false;
	while ((t_state = pulse() -> stream_get_state(m_stream)) != kPulseStreamReady)
	{
		if (t_state >= kPulseStreamFailed)
			return false;
		pulse() -> loop_wait(m_loop);
	}
	return true;
}

bool PulseStream::write(const void *p_bytes, size_t p_count, uint64_t p_before_end)
{
	PulseLock t_lock(m_loop);
	return pulse() -> stream_write(m_stream, p_bytes, p_count, nil, -(int64_t)p_before_end, kPulseSeekRelative) >= 0;
}

bool PulseStream::ahead(real8& r_seconds)
{
	PulseLock t_lock(m_loop);
	while (pulse() -> stream_get_state(m_stream) == kPulseStreamReady)
	{
		pa_usec_t t_latency;
		int t_is_negative;
		if (pulse() -> stream_get_latency(m_stream, &t_latency, &t_is_negative) >= 0)
		{
			r_seconds = t_is_negative ? 0.0 : t_latency / 1000000.0;
			return true;
		}
		if (pulse() -> context_errno(m_context) != kPulseErrorNoData)
			return false;
		// (It comes shortly after the stream has begun)
		pulse() -> loop_wait(m_loop);
	}
	return false;
}

// About a second of a clip is written ahead, in pieces of about 100 ms, so neither a write nor
// the program waits. The samples are written as loud as they are to be heard: PulseAudio
// would keep a volume of its own for the next time that the program runs
class LinuxClipSound: public MCClipSound
{
public:
	LinuxClipSound(void)
		: m_written(0), m_looping(false), m_loudness(100), m_play_loudness(100), m_ends_at(0.0)
	{
	}

	bool start(const MCClipSamples& p_samples, uint2 p_loudness, uint2 p_play_loudness, bool p_looping);
	void setplayloudness(uint2 p_play_loudness);
	virtual bool isplaying(void);

private:
	MCClipFile m_file;
	PulseStream m_stream;
	// The bytes of the clip that are written, counted each time that they are played
	uint64_t m_written;
	bool m_looping;
	// The clip's own, and `the playLoudness`, both of 100
	uint2 m_loudness, m_play_loudness;
	std::vector<uint8_t> m_piece;
	// When all of it has been heard, once all of it is written
	real8 m_ends_at;

	bool write(uint64_t p_from, uint32_t p_count);
};

bool LinuxClipSound::start(const MCClipSamples& p_samples, uint2 p_loudness, uint2 p_play_loudness, bool p_looping)
{
	if (pulse() == nil || !m_file . make(kMCAudioFileWave, p_samples))
		return false;

	MCClipSamples t_samples = m_file . samples();
	if (t_samples . channels > kPulseChannelsMax || t_samples . width > 3)
		return false;

	pa_sample_spec t_spec;
	t_spec . format = t_samples . width == 1 ? kPulseSampleU8 : t_samples . width == 2 ? kPulseSampleS16LE : kPulseSampleS24LE;
	t_spec . rate = t_samples . rate;
	t_spec . channels = (uint8_t)t_samples . channels;

	// Room for 2 seconds, of which about 1 is written ahead. With no prebuffering playing
	// starts at once, rather than waiting for a buffer to fill that a short clip never fills
	// (with PulseAudio 16 a stream prebuffering even one frame, fed in pieces, waited for
	// ever), and a clip fed too late skips, as playing keeps time, rather than pausing.
	pa_buffer_attr t_attr;
	t_attr . maxlength = (uint32_t)-1;
	t_attr . tlength = t_samples . rate * t_samples . width * t_samples . channels * 2;
	t_attr . prebuf = 0;
	t_attr . minreq = (uint32_t)-1;
	t_attr . fragsize = (uint32_t)-1;

	m_looping = p_looping && t_samples . size != 0;
	m_loudness = p_loudness;
	m_play_loudness = p_play_loudness;
	return m_stream . open(t_spec, t_attr);
}

// The bytes from p_from on, which is where the written ones end, or before that
bool LinuxClipSound::write(uint64_t p_from, uint32_t p_count)
{
	MCClipSamples t_samples = m_file . samples();
	m_piece . resize(p_count);
	for (uint32_t t_done = 0; t_done < p_count;)
	{
		uint32_t t_at = (uint32_t)((p_from + t_done) % t_samples . size);
		uint32_t t_count = MCU_min(p_count - t_done, t_samples . size - t_at);
		memcpy(m_piece . data() + t_done, t_samples . data + t_at, t_count);
		t_done += t_count;
	}
	MCClipSamplesMakeQuieter(m_piece . data(), p_count, t_samples . width, m_loudness * m_play_loudness / 10);
	if (!m_stream . write(m_piece . data(), p_count, m_written - p_from))
		return false;
	m_written = p_from + p_count;
	return true;
}

// What is written and has not been heard yet is written once more, as loud as this
void LinuxClipSound::setplayloudness(uint2 p_play_loudness)
{
	if (p_play_loudness == m_play_loudness)
		return;
	m_play_loudness = p_play_loudness;

	real8 t_ahead;
	if (!m_stream . ahead(t_ahead))
		return;
	MCClipSamples t_samples = m_file . samples();
	uint64_t t_unheard = (uint64_t)(t_ahead * t_samples . rate) * t_samples . channels * t_samples . width;
	if (t_unheard > m_written)
		t_unheard = m_written;
	if (t_unheard != 0)
		write(m_written - t_unheard, (uint32_t)t_unheard);
}

bool LinuxClipSound::isplaying(void)
{
	MCClipSamples t_samples = m_file . samples();
	uint32_t t_piece = MCU_max(t_samples . rate / 10, 1U) * t_samples . channels * t_samples . width;
	real8 t_ahead;
	while (m_looping || m_written < t_samples . size)
	{
		if (!m_stream . ahead(t_ahead))
			return false;
		if (t_ahead >= 1.0)
			return true;
		if (!write(m_written, m_looping ? t_piece : MCU_min(t_piece, t_samples . size - (uint32_t)m_written)))
			return false;
	}
	if (m_ends_at == 0.0)
	{
		if (!m_stream . ahead(t_ahead))
			t_ahead = 0.0;
		m_ends_at = MCS_time() + t_ahead;
	}
	return MCS_time() < m_ends_at;
}

// `the playLoudness`. A program has no say in how loud the computer is here, so this is how
// loud its own clips are
uint2 s_play_loudness = 100;

}

MCClipSound *MCClipSound::play(const MCClipSamples& p_samples, uint2 p_loudness, bool p_looping)
{
	LinuxClipSound *t_sound = new (nothrow) LinuxClipSound;
	if (t_sound != nil && !t_sound -> start(p_samples, p_loudness, s_play_loudness, p_looping))
	{
		delete t_sound;
		t_sound = nil;
	}
	return t_sound;
}

uint2 MCClipSound::getplayloudness(MCClipSound *p_playing)
{
	return s_play_loudness;
}

void MCClipSound::setplayloudness(MCClipSound *p_playing, uint2 p_loudness)
{
	s_play_loudness = p_loudness;
	if (p_playing != nil)
		static_cast<LinuxClipSound *>(p_playing) -> setplayloudness(p_loudness);
}
