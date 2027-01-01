/* Copyright (C) 2017 LiveCode Ltd.
 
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

#include "globals.h"
#include "currentstacks.h"

#include "eventqueue.h"

#include "mblandroidutil.h"
#include "mblandroidjava.h"
#include "mblnames.h"

////////////////////////////////////////////////////////////////////////////////

bool OXTSystemNFCIsAvailable(void)
{
	bool t_available;
	OXTAndroidEngineRemoteCall("isNFCAvailable", "b", &t_available);
	return t_available;
}

bool OXTSystemNFCIsEnabled(void)
{
	bool t_enabled;
	OXTAndroidEngineRemoteCall("isNFCEnabled", "b", &t_enabled);
	return t_enabled;
}

void OXTSystemEnableNFCDispatch(void)
{
	OXTAndroidEngineRemoteCall("enableNFCDispatch", "v", nil);
}

void OXTSystemDisableNFCDispatch(void)
{
	OXTAndroidEngineRemoteCall("disableNFCDispatch", "v", nil);
}

////////////////////////////////////////////////////////////////////////////////

class OXTNFCTagReceivedEvent: public OXTCustomEvent
{
private:
	OXTArrayRef m_tag;
	
public:
	OXTNFCTagReceivedEvent (OXTArrayRef p_tag)
	{
		m_tag = OXTValueRetain(p_tag);
	}
	
	~OXTNFCTagReceivedEvent()
	{
		OXTValueRelease(m_tag);
	}
	
	void Destroy(void)
	{
		delete this;
	}
	
	void Dispatch(void)
	{
		OXTDefaultStackGet() -> getcurcard() -> message_with_valueref_args(OXTM_nfc_tag_received, m_tag);
	}
};

bool OXTNFCPostTagReceived(OXTArrayRef p_tag)
{
	bool t_success;
	t_success = true;
	
	OXTNFCTagReceivedEvent *t_event;
	t_event = nil;
	
	if (t_success)
	{
		t_event = new (nothrow) OXTNFCTagReceivedEvent(p_tag);
		t_success = t_event != nil;
	}
	
	if (t_success)
	t_success = OXTEventQueuePostCustom(t_event);
	
	if (!t_success)
	{
		if (t_event != nil)
			delete t_event;
	}
	
	return t_success;
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_NFCModule_doTagReceived(JNIEnv *env, jobject object, jobject tagMap) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_NFCModule_doTagReceived(JNIEnv *env, jobject object, jobject tagMap)
{
	bool t_success;
	OXTAutoArrayRef t_tag;
	t_success = OXTJavaMapToArrayRef(env, tagMap, &t_tag);
	if (t_success)
		OXTNFCPostTagReceived(*t_tag);
}

////////////////////////////////////////////////////////////////////////////////
