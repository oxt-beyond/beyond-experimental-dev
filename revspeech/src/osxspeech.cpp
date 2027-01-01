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
   Seth Morrow (2027); its Git history and CHANGELOG.md say what changed. */

#include <Carbon/Carbon.h>

#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <math.h>

#include "revspeech.h"

#include "osxspeech.h"

// The speech manager's rates and pitches are numbers with 16 bits before the point and 16
// after it. This is the one for a whole number, or the last there is for one that is past it,
// and the whole number that is nearest to one of them (the upper one from halfway)
static Fixed fixed_from_int(int p_number)
{
	if (p_number > INT16_MAX)
		return INT32_MAX;
	if (p_number < INT16_MIN)
		return INT32_MIN;
	return p_number * 65536;
}

static int int_from_fixed(Fixed p_number)
{
	return (int)floor(p_number / 65536.0 + 0.5);
}

INarrator *InstantiateNarrator(NarratorProvider p_provider)
{
	return new OSXSpeechNarrator();
}

INarrator::~INarrator(void)
{
	// Nothing required.
}

OSXSpeechNarrator::OSXSpeechNarrator(void)
{
	spchannel = NULL;
	strcpy(speechvoice, "empty");
	speechtext = NULL;
	speechspeed = 0;
	speechpitch = 0;
}

OSXSpeechNarrator::~OSXSpeechNarrator(void)
{
	// Nothing required.
}

bool OSXSpeechNarrator::Initialize(void)
{
	// Nothing required.
	return true;
}

bool OSXSpeechNarrator::Finalize(void)
{
	if (SpeechStop(true))
	{
		return true;
	}
	return false;
}

bool OSXSpeechNarrator::Start(const char* p_string, bool p_is_utf8)
{
	if (SpeechStart(true) == false)
	{
		return false;
	}
    
    if (speechtext != nil)
        CFRelease(speechtext);
    speechtext = CFStringCreateWithCString(kCFAllocatorDefault, p_string, p_is_utf8 ? kCFStringEncodingUTF8 : kCFStringEncodingMacRoman);
	SpeakCFString(spchannel, speechtext, nil);
	return true;
}

bool OSXSpeechNarrator::Stop(void)
{
    if (spchannel != nil)
		StopSpeech(spchannel);
		
	return true;
}


bool OSXSpeechNarrator::Busy(void)
{
	if (spchannel != nil)
	 {
        if (SpeechBusy())
		{
			return true;
		}
		else
		{
			return false;
		}
    }
	return false;
}

bool OSXSpeechNarrator::ListVoices(NarratorGender p_gender, NarratorListVoicesCallback p_callback, void* p_context)
{
    short NumVoices;
	if (CountVoices(&NumVoices) != noErr)
		return false;
	
    VoiceSpec tVoice;
   
	short t_gender = -1;
	if (p_gender == kNarratorGenderNeuter)
	{
		t_gender = 0;
	}
	if (p_gender == kNarratorGenderMale)
	{
		t_gender = 1;
	}
	
	if (p_gender == kNarratorGenderFemale)
	{
		t_gender = 2;
	}
	
	VoiceDescription myInfo;
    for (short count = 1; count<=NumVoices; count++)
	{
        if ((GetIndVoice(count, &tVoice) == noErr)
            &&(GetVoiceDescription(&tVoice, &myInfo, sizeof(myInfo)) == noErr))
        {
            if ((t_gender != -1) && (myInfo.gender != t_gender)) continue;
            char cvoice[256];
            strncpy(cvoice, (const char*)&myInfo.name[1], myInfo.name[0]);
			// PM-2016-02-15: [[ Bug 16929 ]] Make sure the copied strings are null-terminated
			cvoice[myInfo.name[0]]='\0';
			p_callback(p_context, p_gender, cvoice);
		}
	}
    return true;
}

bool OSXSpeechNarrator::SetVoice(const char* p_string)
{
   	
	snprintf(speechvoice, sizeof(speechvoice), "%s", p_string);
	if (spchannel != nil)
	{
		SpeechStop(false);
		SpeechStart(false);
	}
	return true;
}

bool OSXSpeechNarrator::SetSpeed(int p_speed)
{
	speechspeed = fixed_from_int(p_speed);
    if (spchannel != nil)
        SetSpeechRate (spchannel, speechspeed);
		
	return true;
}

bool OSXSpeechNarrator::GetSpeed(int& p_speed)
{
	p_speed = int_from_fixed(speechspeed);
	return true;
}

bool OSXSpeechNarrator::SetPitch(int p_pitch)
{
    speechpitch = fixed_from_int(p_pitch);
    if (spchannel != nil)
        SetSpeechPitch(spchannel, speechpitch);

	return true;
}

bool OSXSpeechNarrator::GetPitch(int& p_pitch)
{
	p_pitch = int_from_fixed(speechpitch);
	return true;
}

// Parameters
//   p_volume : the value to set the volume to. Note, this is assumed to be between 0 and 100
//              and is not checked. A value outside this range may cause unexpected volume or failure to set volume.
// Returns
//   true if setting the volume suceeded, false otherwise.
// Description
//   Sets the speech volume. If a speech channel is not already open, one is created and the volume of it set. Setting the volume
//   will not take affect until after the current text being spoken is finished.
bool OSXSpeechNarrator::SetVolume(int p_volume)
{
	
	// The speech manager has 65536 steps from silent (0) to loud (1).
	double t_volume;
	t_volume = (p_volume * 65536) / 100 / 65536.0;
	
	// As the volume can only be set with an open channel, we check if a channel is open
	// and if not, create a speech channel here using FindAndSelect().
	if (spchannel == NULL)
		FindAndSelect();

	if (spchannel == NULL)
		return false;
		
	CFNumberRef t_number;
	t_number = CFNumberCreate(kCFAllocatorDefault, kCFNumberDoubleType, &t_volume);
	if (t_number == NULL)
		return false;

	OSErr t_error;
	t_error = SetSpeechProperty(spchannel, kSpeechVolumeProperty, t_number);
	CFRelease(t_number);
	return t_error == noErr;
}

bool OSXSpeechNarrator::GetVolume(int& p_volume)
{
	// If no speech channel has been created then we create one via FindAndSelect() first.
	if (spchannel == NULL)
		FindAndSelect();

	if (spchannel == NULL)
		return false;
	
	// Get the volume of the current channel and check that the operation suceeded.
	CFTypeRef t_number;
	t_number = NULL;
	if (CopySpeechProperty(spchannel, kSpeechVolumeProperty, &t_number) != noErr || t_number == NULL)
		return false;

	double t_volume;
	t_volume = 0;
	bool t_success;
	t_success = CFGetTypeID(t_number) == CFNumberGetTypeID() && CFNumberGetValue((CFNumberRef)t_number, kCFNumberDoubleType, &t_volume);
	CFRelease(t_number);
	if (!t_success)
		return false;
	
	// Convert the volume to a standardised value and return.
	p_volume = ((int)lround(t_volume * 65536.0) + 654) * 100 / 65536;
	return true;
}

bool OSXSpeechNarrator::SpeechStart(bool StartInit)
{
    if (spchannel == nil)
	{
        FindAndSelect();
        if (spchannel == nil) return false;
        if (speechspeed != 0)
            SetSpeechRate (spchannel, speechspeed);
        if (speechpitch != 0)
            SetSpeechPitch(spchannel, speechpitch);
    }
    return true;
}
bool OSXSpeechNarrator::SpeechStop(bool ReleaseInit)
{

	if (spchannel == nil)
		return true;

	// OK-2007-04-16: Fix for bug 3611 and 3591.
	StopSpeech(spchannel);
	do
	{
        // Run an inner main loop until the speech has finished processing
        EventRef t_event;
        OSStatus t_status = ReceiveNextEvent(0, NULL, 1, true, &t_event);
        if (t_status == noErr)
        {
            SendEventToEventTarget(t_event, GetEventDispatcherTarget());
            ReleaseEvent(t_event);
        }
	}
	while(SpeechBusy() > 0);
	
    DisposeSpeechChannel(spchannel);
    spchannel = nil;
    if (speechtext != nil)
    {
        CFRelease(speechtext);
        speechtext = nil;
    }
    
   	return true;
}

void OSXSpeechNarrator::FindAndSelect()
{
    VoiceSpec *FoundVoice = nil;
    VoiceSpec tVoice;
    char cvoice[256];
    short NumVoices;
    if (CountVoices(&NumVoices) == noErr) {
        for (short count = 1;count<=NumVoices;count++)
        {
            if (GetIndVoice(count, &tVoice) == noErr)
            {
                VoiceDescription myInfo;
                if (GetVoiceDescription(&tVoice, &myInfo, sizeof(myInfo)) == noErr) {
                    strncpy(cvoice, (const char*)&myInfo.name[1], myInfo.name[0]);
					// PM-2016-02-15: [[ Bug 16929 ]] Make sure the copied strings are null-terminated
					cvoice[myInfo.name[0]]='\0';
                    if (strcmp(cvoice,speechvoice) == 0)
                    {
                        FoundVoice = &tVoice;
                        break;
                    }
                }
            }
        }
    }
    if (FoundVoice != nil)
        NewSpeechChannel(FoundVoice, &spchannel);
    else
        NewSpeechChannel(nil, &spchannel);
}
