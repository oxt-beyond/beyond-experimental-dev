/* Copyright (C) 2003-2015 LiveCode Ltd.

This file is part of LiveCode.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

/* Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
   (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
   Seth Morrow (2026); its Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "mcio.h"


#include "util.h"
#include "date.h"
#include "sellst.h"
#include "stack.h"
#include "aclip.h"
#include "aclipexport.h"
#include "aclipimport.h"
#include "clipsound.h"
#include "player.h"
#include "card.h"
#include "param.h"
#include "mcerror.h"
#include "osspec.h"

#include "globals.h"
#include "startup.h"
#include "templateobjects.h"
#include "exec.h"

MCAudioClipHandle MCAudioClip::playingclip;
MCStackHandle MCAudioClip::messagestack;
MCClipSound *MCAudioClip::playingsound = nil;
Boolean MCAudioClip::supported = False;
Boolean MCAudioClip::looping;

////////////////////////////////////////////////////////////////////////////////

MCPropertyInfo MCAudioClip::kProperties[] =
{
	DEFINE_RO_OBJ_PROPERTY(P_SIZE, UInt16, MCAudioClip, Size)
	DEFINE_RW_OBJ_ENUM_PROPERTY(P_PLAY_DESTINATION, InterfacePlayDestination, MCAudioClip, PlayDestination)
	DEFINE_RW_OBJ_PROPERTY(P_PLAY_LOUDNESS, Int16, MCAudioClip, PlayLoudness)
};

MCObjectPropertyTable MCAudioClip::kPropertyTable =
{
	&MCObject::kPropertyTable,
	sizeof(kProperties) / sizeof(kProperties[0]),
	&kProperties[0],
	nil,
};

////////////////////////////////////////////////////////////////////////////////

MCAudioClip::MCAudioClip()
{
	size = 0;
	samples = NULL;
	format = AF_SLINEAR;
	nchannels = 1;
	swidth = 1;
	rate = 8000;
	disposable = False;
	loudness = 100;
}

MCAudioClip::MCAudioClip(const MCAudioClip &aref) : MCObject(aref)
{
	size = aref.size;
	samples = NULL;
	if (size != 0)
	{
		samples = new (nothrow) int1[size];
		memcpy(samples, aref.samples, size);
	}
	format = aref.format;
	nchannels = aref.nchannels;
	swidth = aref.swidth;
	rate = aref.rate;
	disposable = False;
	loudness = aref.loudness;
}

MCAudioClip::~MCAudioClip()
{
	if (getplaying() == this)
	{
		stop(True);
		setplaying(nil);
	}
	delete[] samples;
}

MCAudioClip *MCAudioClip::getplaying(void)
{
	return playingclip . IsValid() ? playingclip . Get() : nil;
}

void MCAudioClip::setplaying(MCAudioClip *clip)
{
	playingclip = clip;
}

MCStack *MCAudioClip::getmessagestack(void)
{
	return messagestack . IsValid() ? messagestack . Get() : nil;
}

void MCAudioClip::setmessagestack(MCStack *newstack)
{
	messagestack = newstack;
}

void MCAudioClip::initializeplaying(void)
{
	playingclip = nil;
	messagestack = nil;
}

Chunk_term MCAudioClip::gettype() const
{
	return CT_AUDIO_CLIP;
}

const char *MCAudioClip::gettypestring()
{
	return MCaudiostring;
}

bool MCAudioClip::visit_self(MCObjectVisitor* p_visitor)
{
    return p_visitor -> OnAudioClip(this);
}

void MCAudioClip::timer(MCNameRef mptr, MCParameter *params)
{
	if (play())
		MCscreen->addtimer(this, MCM_internal, PLAY_RATE);
	else
	{
		setplaying(nil);
		// (The script that hears of it may delete the clip)
		MCAudioClipHandle t_clip;
		t_clip = GetHandle();
		MCStack *t_stack;
		t_stack = getmessagestack();
		if (t_stack != nil)
		{
			if (t_stack->getopened())
			{
				MCCard *card = t_stack->getcurcard();
				if (card)
					card->message_with_valueref_args(MCM_play_stopped, getname());
			}
			setmessagestack(nil);
		}
		if (t_clip . IsValid() && isdisposable())
			delete this;
	}
}

Boolean MCAudioClip::del(bool p_check_flag)
{
    if (!isdeletable(p_check_flag))
        return False;
    
    getstack()->removeaclip(this);
    
    // MCObject now does things on del(), so we must make sure we finish by
    // calling its implementation.
	return MCObject::del(p_check_flag);
}

void MCAudioClip::paste(void)
{
	MCdefaultstackptr -> appendaclip(this);
}

void MCAudioClip::init()
{
#ifndef _MOBILE
	supported = True;
#endif
	if (supported)
	{
        // AL-2014-08-12: [[ Bug 13161 ]] Set the initial loudness of templateAudioClip to the system loudness
        loudness = MCS_getplayloudness();
	}
}

bool MCAudioClip::getmono16(int16_t *&r_samples, uint32_t &r_count, uint32_t &r_rate)
{
	if (samples == NULL || nchannels == 0 || rate == 0)
		return false;
	// The engine keeps 16-bit samples signed big-endian when the format is
	// AF_SLINEAR, little-endian (as a WAV file's) when AF_ULINEAR
	uint32_t t_width = format == AF_MULAW ? 1 : swidth;
	if (t_width != 1 && t_width != 2)
		return false;
	uint32_t t_frame = t_width * nchannels;
	uint32_t t_count = size / t_frame;
	int16_t *t_samples = new (nothrow) int16_t[t_count > 0 ? t_count : 1];
	if (t_samples == NULL)
		return false;
	const uint1 *t_bytes = (const uint1 *)samples;
	for (uint32_t i = 0; i < t_count; i++)
	{
		const uint1 *t_at = &t_bytes[i * t_frame];
		int16_t t_value;
		if (format == AF_MULAW)
			t_value = MCAudioMulawToLinear(t_at[0]);
		else if (t_width == 1)
			t_value = (int16_t)((format == AF_ULINEAR ? (int)t_at[0] - 128 : (int)(int1)t_at[0]) << 8);
		else if (format == AF_ULINEAR)
			t_value = (int16_t)(t_at[0] | (t_at[1] << 8));
		else
			t_value = (int16_t)((t_at[0] << 8) | t_at[1]);
		t_samples[i] = t_value;
	}
	r_samples = t_samples;
	r_count = t_count;
	r_rate = rate;
	return true;
}

void MCAudioClip::setmono16(const int16_t *p_samples, uint32_t p_count, uint32_t p_rate)
{
	uint1 *t_bytes = new (nothrow) uint1[p_count * 2 > 0 ? p_count * 2 : 1];
	if (t_bytes == NULL)
		return;
	for (uint32_t i = 0; i < p_count; i++)
	{
		t_bytes[i * 2] = (uint1)(((uint16_t)p_samples[i]) >> 8);
		t_bytes[i * 2 + 1] = (uint1)(p_samples[i] & 0xFF);
	}
	delete[] samples;
	samples = (int1 *)t_bytes;
	size = p_count * 2;
	format = AF_SLINEAR;
	nchannels = 1;
	swidth = 2;
	rate = (uint2)p_rate;
}

bool MCAudioClip::exportfile(int p_container, uint8_t *&r_file, size_t &r_file_size)
{
	return MCAudioEncodeFile((MCAudioFileContainer)p_container,
	                         (const uint8_t *)samples, size,
	                         format, nchannels, swidth, rate,
	                         r_file, r_file_size);
}

Boolean MCAudioClip::isdisposable()
{
	return disposable;
}

Boolean MCAudioClip::issupported()
{
	return supported;
}

void MCAudioClip::setdisposable()
{
	disposable = True;
}

void MCAudioClip::setlooping(Boolean loop)
{
	looping = loop;
}

Boolean MCAudioClip::import(MCStringRef fname, IO_handle stream)
{
	size = (uint4)MCS_fsize(stream);
	if (size == 0)
		return False;
	samples = new (nothrow) int1[size];
	if (samples == NULL || IO_read(samples, size, stream) != IO_NORMAL)
		return False;

	MCAudioFileSound t_sound;
	t_sound . format = format;
	t_sound . channels = nchannels;
	t_sound . width = swidth;
	t_sound . rate = rate;
	if (!MCAudioDecodeFile((const uint8_t *)samples, size, t_sound))
		return False;
	memmove(samples, samples + t_sound . start, t_sound . size);
	size = (uint4)t_sound . size;
	format = t_sound . format;
	nchannels = t_sound . channels;
	swidth = t_sound . width;
	rate = t_sound . rate;

    uindex_t t_sep;
    MCStringRef t_fname;
    if (MCStringLastIndexOfChar(fname, PATH_SEPARATOR, UINDEX_MAX, kMCCompareExact, t_sep))
        /* UNCHECKED */ MCStringCopySubstring(fname, MCRangeMakeMinMax(t_sep + 1, MCStringGetLength(fname)), t_fname);
    else
        t_fname = MCValueRetain(fname);
    
    MCNewAutoNameRef t_name;
    if (!MCNameCreateAndRelease(t_fname, &t_name))
        return False;
    setname(*t_name);
    return True;
}

Boolean MCAudioClip::play()
{
	if (playingsound == nil)
	{
		MCClipSamples t_samples;
		t_samples . data = (const uint8_t *)samples;
		t_samples . size = size;
		t_samples . format = format;
		t_samples . channels = nchannels;
		t_samples . width = swidth;
		t_samples . rate = rate;
		playingsound = MCClipSound::play(t_samples, loudness, looping == True);
		if (playingsound == nil)
		{
			// (It cannot be heard, but the script hears of it when it would have ended)
			MCParameter *newparam = new (nothrow) MCParameter;
			newparam->setvalueref_argument(getname());
			MCscreen->addmessage(MCdefaultstackptr->getcurcard(), MCM_play_stopped, MCS_time() + t_samples . seconds(), newparam);
			return False;
		}
	}
	if (getmessagestack() == nil)
		messagestack = MCdefaultstackptr;

	if (!playingsound->isplaying())
	{
		stop(False);
		return False;
	}
	return True;
}

void MCAudioClip::stop(Boolean abort)
{
	MCscreen->cancelmessageobject(this, NULL);

	delete playingsound;
	playingsound = nil;
}

void MCAudioClip::lookagain(void)
{
	if (getplaying() != nil)
		MCscreen->addtimer(getplaying(), MCM_internal, 0);
}

///////////////////////////////////////////////////////////////////////////////
//
//  SAVING AND LOADING
//

IO_stat MCAudioClip::extendedsave(MCObjectOutputStream& p_stream, uint4 p_part, uint32_t p_version)
{
	return defaultextendedsave(p_stream, p_part, p_version);
}

IO_stat MCAudioClip::extendedload(MCObjectInputStream& p_stream, uint32_t p_version, uint4 p_length)
{
	return defaultextendedload(p_stream, p_version, p_length);
}

IO_stat MCAudioClip::save(IO_handle stream, uint4 p_part, bool p_force_ext, uint32_t p_version)
{
	IO_stat stat;

	if ((stat = IO_write_uint1(OT_AUDIO_CLIP, stream)) != IO_NORMAL)
		return stat;
	if ((stat = MCObject::save(stream, p_part, false, p_version)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write_uint4(size, stream)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write(samples, sizeof(int1), size, stream)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write_uint2(format, stream)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write_uint2(nchannels, stream)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write_uint2(swidth, stream)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write_uint2(rate, stream)) != IO_NORMAL)
		return stat;
	if (flags & F_LOUDNESS)
		if ((stat = IO_write_uint2(loudness, stream)) != IO_NORMAL)
			return stat;
	return savepropsets(stream, p_version);
}

IO_stat MCAudioClip::load(IO_handle stream, uint32_t version)
{
	IO_stat stat;

	if ((stat = MCObject::load(stream, version)) != IO_NORMAL)
		return checkloadstat(stat);
	if ((stat = IO_read_uint4(&size, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	if (size != 0)
	{
		// (A damaged stack can say more than there is memory for)
		samples = new (nothrow) int1[size];
		if (samples == NULL)
			return checkloadstat(IO_ERROR);
		if ((stat = IO_read(samples, size, stream)) != IO_NORMAL)
			return checkloadstat(stat);
	}
	if ((stat = IO_read_uint2(&format, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	if ((stat = IO_read_uint2(&nchannels, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	if ((stat = IO_read_uint2(&swidth, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	if ((stat = IO_read_uint2(&rate, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	if (flags & F_LOUDNESS)
		if ((stat = IO_read_uint2(&loudness, stream)) != IO_NORMAL)
            return checkloadstat(stat);
	return loadpropsets(stream, version);
}

///////////////////////////////////////////////////////////////////////////////

uint2 MCS_getplayloudness()
{
	return MCClipSound::getplayloudness(MCAudioClip::getplayingsound());
}

void MCS_setplayloudness(uint2 p_loudness)
{
	MCClipSound::setplayloudness(MCAudioClip::getplayingsound(), p_loudness);
}
