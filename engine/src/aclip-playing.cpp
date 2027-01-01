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

#include "aclip.h"
#include "card.h"
#include "clipsound.h"
#include "currentstacks.h"
#include "globals.h"
#include "osspec.h"
#include "param.h"
#include "stack.h"
#include "uidc.h"
#include "util.h"

////////////////////////////////////////////////////////////////////////////////

// The audio clip that plays, if one does: it starts and ends here, and the script hears of its
// end. (What is in a clip, and its files, are in aclip.cpp. What makes it sound is clipsound.cpp.)

OXTAudioClipHandle OXTAudioClip::playingclip;
OXTStackHandle OXTAudioClip::messagestack;
OXTClipSound *OXTAudioClip::playingsound = nil;
Boolean OXTAudioClip::looping;

OXTAudioClip *OXTAudioClip::getplaying(void)
{
	return playingclip . IsValid() ? playingclip . Get() : nil;
}

void OXTAudioClip::setplaying(OXTAudioClip *clip)
{
	playingclip = clip;
}

OXTStack *OXTAudioClip::getmessagestack(void)
{
	return messagestack . IsValid() ? messagestack . Get() : nil;
}

void OXTAudioClip::setmessagestack(OXTStack *newstack)
{
	messagestack = newstack;
}

void OXTAudioClip::initializeplaying(void)
{
	playingclip = nil;
	messagestack = nil;
}

Boolean OXTAudioClip::isdisposable()
{
	return disposable;
}

void OXTAudioClip::setlooping(Boolean loop)
{
	looping = loop;
}

Boolean OXTAudioClip::play()
{
	if (playingsound == nil)
	{
		OXTClipSamples t_samples;
		t_samples . data = (const uint8_t *)*samples;
		t_samples . size = size;
		t_samples . format = format;
		t_samples . channels = nchannels;
		t_samples . width = swidth;
		t_samples . rate = rate;
		playingsound = OXTClipSound::play(t_samples, loudness, looping == True);
		if (playingsound == nil)
		{
			// (It cannot be heard, but the script hears of it when it would have ended)
			OXTParameter *newparam = new (nothrow) OXTParameter;
			OXTMust(newparam != nil);
			newparam->setvalueref_argument(getname());
			OXTscreen->addmessage(OXTDefaultStackGet()->getcurcard(), OXTM_play_stopped, OXTS_time() + t_samples . seconds(), newparam);
			return False;
		}
	}
	if (getmessagestack() == nil)
		messagestack = OXTDefaultStackGet();

	if (!playingsound->isplaying())
	{
		stop(False);
		return False;
	}
	return True;
}

void OXTAudioClip::stop(Boolean abort)
{
	OXTscreen->cancelmessageobject(this, NULL);

	delete playingsound;
	playingsound = nil;
}

void OXTAudioClip::lookagain(void)
{
	if (getplaying() != nil)
		OXTscreen->addtimer(getplaying(), OXTM_internal, 0);
}

///////////////////////////////////////////////////////////////////////////////

uint2 OXTS_getplayloudness()
{
	return OXTClipSound::getplayloudness(OXTAudioClip::getplayingsound());
}

void OXTS_setplayloudness(uint2 p_loudness)
{
	OXTClipSound::setplayloudness(OXTAudioClip::getplayingsound(), p_loudness);
}

///////////////////////////////////////////////////////////////////////////////

// (util.h)
static void OXTU_play_message()
{
	// (The script that hears of it may delete the clip)
	OXTAudioClipHandle t_clip;
	t_clip = OXTAudioClip::getplaying();
	OXTAudioClip::setplaying(nil);
    // PM-2014-12-22: [[ Bug 14269 ]] Nil checks to prevent a crash
	if (!t_clip . IsValid())
		return;
	OXTStack *sptr = OXTAudioClip::getmessagestack();
	if (sptr != NULL)
	{
		OXTAudioClip::setmessagestack(nil);
		sptr->getcurcard()->message_with_valueref_args(OXTM_play_stopped, t_clip->getname());
	}
	if (t_clip . IsValid() && t_clip->isdisposable())
		delete t_clip . Get();
}

void OXTU_play()
{
	OXTAudioClip *t_clip = OXTAudioClip::getplaying();
	if (t_clip != nil && !t_clip->play())
		OXTU_play_message();
}

void OXTU_play_stop()
{
	OXTAudioClip *t_clip = OXTAudioClip::getplaying();
	if (t_clip != nil)
	{
		t_clip->stop(True);
		OXTU_play_message();
	}
}
