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
#include "oxtio.h"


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
#include "oxterror.h"
#include "osspec.h"

#include "globals.h"
#include "currentstacks.h"
#include "startup.h"
#include "templateobjects.h"
#include "exec.h"
#include "nomemory.h"

Boolean OXTAudioClip::supported = False;

////////////////////////////////////////////////////////////////////////////////

OXTAudioClip::OXTAudioClip()
{
	size = 0;
	format = AF_SLINEAR;
	nchannels = 1;
	swidth = 1;
	rate = 8000;
	disposable = False;
	loudness = 100;
}

OXTAudioClip::OXTAudioClip(const OXTAudioClip &aref) : OXTObject(aref)
{
	size = aref.size;
	if (size != 0)
	{
		samples = new (nothrow) int1[size];
		if (samples)
			memcpy(*samples, aref.samples . Get(), size);
		else
		{
			// (The copy has no sound then)
			size = 0;
			OXTNoMemoryTellScript();
		}
	}
	format = aref.format;
	nchannels = aref.nchannels;
	swidth = aref.swidth;
	rate = aref.rate;
	disposable = False;
	loudness = aref.loudness;
}

size_t OXTAudioClip::getsizeofcopy(size_t& x_largest)
{
	x_largest = OXTMax(x_largest, (size_t)size);
	return OXTObject::getsizeofcopy(x_largest) + size;
}

OXTAudioClip::~OXTAudioClip()
{
	if (getplaying() == this)
	{
		stop(True);
		setplaying(nil);
	}
}

Chunk_term OXTAudioClip::gettype() const
{
	return CT_AUDIO_CLIP;
}

const char *OXTAudioClip::gettypestring()
{
	return OXTaudiostring;
}

bool OXTAudioClip::visit_self(OXTObjectVisitor* p_visitor)
{
    return p_visitor -> OnAudioClip(this);
}

void OXTAudioClip::timer(OXTNameRef mptr, OXTParameter *params)
{
	if (play())
		OXTscreen->addtimer(this, OXTM_internal, PLAY_RATE);
	else
	{
		setplaying(nil);
		// (The script that hears of it may delete the clip)
		OXTAudioClipHandle t_clip;
		t_clip = GetHandle();
		OXTStack *t_stack;
		t_stack = getmessagestack();
		if (t_stack != nil)
		{
			if (t_stack->getopened())
			{
				OXTCard *card = t_stack->getcurcard();
				if (card)
					card->message_with_valueref_args(OXTM_play_stopped, getname());
			}
			setmessagestack(nil);
		}
		if (t_clip . IsValid() && isdisposable())
			delete this;
	}
}

Boolean OXTAudioClip::del(bool p_check_flag)
{
    if (!isdeletable(p_check_flag))
        return False;
    
    // OXT-Beyond: a handler of the message about it may delete it, or its stack
    OXTObjectKeeper t_keeper(this);
    OXTObjectDeletion t_deletion(this);
    
    getstack()->removeaclip(this);
    if (isdeleted())
        return False;
    
    // OXT-Beyond: nothing may lead to it any more, such as the scripts in front,
    // which crashed at the next message. (Its sound ends with it, as before: when
    // it is let go of, it is the playing one no longer.)
    if (getplaying() == this)
    {
        stop(True);
        setplaying(nil);
    }
    removereferences();
    
    // OXTObject now does things on del(), so we must make sure we finish by
    // calling its implementation.
	return OXTObject::del(p_check_flag);
}

void OXTAudioClip::paste(void)
{
	OXTDefaultStackGet() -> appendaclip(this);
}

// A clip belongs to a stack, not to a card

void OXTStack::appendaclip(OXTAudioClip *aptr)
{
	aptr->appendto(aclips);
	aptr->setid(newid());
	aptr->setparent(this);
    
    // AL-2014-11-27: [[ NewIdeMEssages ]] Send newAudioclip message
    aptr->message(OXTM_new_audioclip);
}

void OXTStack::removeaclip(OXTAudioClip *aptr)
{
    // AL-2014-11-27: [[ NewIdeMEssages ]] Send deleteAudioclip message
    if (OXTObjectDeletion::sends(aptr, OXTM_delete_audioclip))
        aptr->message(OXTM_delete_audioclip);
    // OXT-Beyond: (a handler of it may have deleted the clip)
    if (!aptr->isdeleted())
        aptr->remove(aclips);
}

void OXTAudioClip::init()
{
#ifndef _MOBILE
	supported = True;
#endif
	if (supported)
	{
        // AL-2014-08-12: [[ Bug 13161 ]] Set the initial loudness of templateAudioClip to the system loudness
        loudness = OXTS_getplayloudness();
	}
}

bool OXTAudioClip::getmono16(OXTAutoArray<int16_t> &r_samples, uint32_t &r_rate)
{
	if (!samples || nchannels == 0 || rate == 0)
		return false;
	// The engine keeps 16-bit samples signed big-endian when the format is
	// AF_SLINEAR, little-endian (as a WAV file's) when AF_ULINEAR
	uint32_t t_width = format == AF_MULAW ? 1 : swidth;
	if (t_width != 1 && t_width != 2)
		return false;
	uint32_t t_frame = t_width * nchannels;
	uint32_t t_count = size / t_frame;
	if (!r_samples . New(t_count))
		return false;
	const uint1 *t_bytes = (const uint1 *)*samples;
	for (uint32_t i = 0; i < t_count; i++)
	{
		const uint1 *t_at = &t_bytes[i * t_frame];
		int16_t t_value;
		if (format == AF_MULAW)
			t_value = OXTAudioMulawToLinear(t_at[0]);
		else if (t_width == 1)
			t_value = (int16_t)((format == AF_ULINEAR ? (int)t_at[0] - 128 : (int)(int1)t_at[0]) << 8);
		else if (format == AF_ULINEAR)
			t_value = (int16_t)(t_at[0] | (t_at[1] << 8));
		else
			t_value = (int16_t)((t_at[0] << 8) | t_at[1]);
		r_samples[i] = t_value;
	}
	r_rate = rate;
	return true;
}

bool OXTAudioClip::setmono16(const int16_t *p_samples, uint32_t p_count, uint32_t p_rate)
{
	OXTAutoPointer<int1[]> t_bytes;
	t_bytes = new (nothrow) int1[p_count * 2 > 0 ? p_count * 2 : 1];
	if (!t_bytes)
		return OXTErrorThrowOutOfMemory();
	for (uint32_t i = 0; i < p_count; i++)
	{
		t_bytes[i * 2] = (int1)(((uint16_t)p_samples[i]) >> 8);
		t_bytes[i * 2 + 1] = (int1)(p_samples[i] & 0xFF);
	}
	samples = t_bytes . Release();
	size = p_count * 2;
	format = AF_SLINEAR;
	nchannels = 1;
	swidth = 2;
	rate = (uint2)p_rate;
	return true;
}

bool OXTAudioClip::exportfile(int p_container, uint8_t *&r_file, size_t &r_file_size)
{
	if (OXTAudioEncodeFile((OXTAudioFileContainer)p_container,
	                       (const uint8_t *)*samples, size,
	                       format, nchannels, swidth, rate,
	                       r_file, r_file_size))
		return true;
	// (The size of a file that there was no memory for)
	if (r_file_size != 0)
		return OXTErrorThrowOutOfMemory();
	return false;
}

Boolean OXTAudioClip::issupported()
{
	return supported;
}

void OXTAudioClip::setdisposable()
{
	disposable = True;
}

Boolean OXTAudioClip::import(OXTStringRef fname, IO_handle stream)
{
	size = (uint4)OXTS_fsize(stream);
	if (size == 0)
		return False;
	samples = new (nothrow) int1[size];
	if (!samples)
		return OXTErrorThrowOutOfMemory();
	if (IO_read(*samples, size, stream) != IO_NORMAL)
		return False;

	OXTAudioFileSound t_sound;
	t_sound . format = format;
	t_sound . channels = nchannels;
	t_sound . width = swidth;
	t_sound . rate = rate;
	if (!OXTAudioDecodeFile((const uint8_t *)*samples, size, t_sound))
		return False;
	memmove(*samples, *samples + t_sound . start, t_sound . size);
	size = (uint4)t_sound . size;
	format = t_sound . format;
	nchannels = t_sound . channels;
	swidth = t_sound . width;
	rate = t_sound . rate;

    uindex_t t_sep;
    OXTAutoStringRef t_fname;
    if (!OXTStringLastIndexOfChar(fname, PATH_SEPARATOR, UINDEX_MAX, kOXTCompareExact, t_sep))
        t_fname = fname;
    else if (!OXTStringCopySubstring(fname, OXTRangeMakeMinMax(t_sep + 1, OXTStringGetLength(fname)), &t_fname))
        return False;
    
    OXTNewAutoNameRef t_name;
    if (!OXTNameCreate(*t_fname, &t_name))
        return False;
    setname(*t_name);
    return True;
}
