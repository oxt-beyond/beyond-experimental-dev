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


#include "globals.h"
#include "stack.h"
#include "system.h"
#include "player.h"
#include "eventqueue.h"
#include "osspec.h"

#include "mblandroid.h"
#include "mblandroidutil.h"

#include "mblandroidjava.h"
#include "mblsyntax.h"

#include <jni.h>
#include "mblandroidjava.h"

#include "mblad.h"

///////////////////////////////////////////////////////////////////////////////

typedef enum
{
    kOXTAndroidMediaWaiting,
    kOXTAndroidMediaDone,
    kOXTAndroidMediaCanceled,
} OXTAndroidMediaStatus;

static OXTAndroidMediaStatus s_media_status = kOXTAndroidMediaWaiting;
static OXTStringRef s_media_content = nil;

void OXTAndroidMediaCanceled();

void OXTAndroidMediaPickInitialize()
{
    s_media_content = OXTValueRetain(kOXTEmptyString);
}

bool OXTSystemPickMedia(OXTMediaType p_types, bool p_multiple, OXTStringRef& r_result)
{
    s_media_status = kOXTAndroidMediaWaiting;
    
    bool t_audio, t_video;
    t_audio = (kOXTMediaTypeAnyAudio & p_types) != 0;
    t_video = (kOXTMediaTypeAnyVideo & p_types) != 0;
    
    const char *t_types;
    if (t_audio && !t_video)
        t_types = "audio/*";
    else if (!t_audio && t_video)
        t_types = "video/*";
    else
        t_types = "audio/* video/*";
    
    // (If nobody could be asked, or the app goes first, it is as if the user had picked nothing)
    if (!OXTAndroidEngineCall("pickMedia", "vs", nil, t_types))
        OXTAndroidMediaCanceled();
    while (s_media_status == kOXTAndroidMediaWaiting)
        if (!OXTAndroidWaitForAnswer(false))
            OXTAndroidMediaCanceled();

    return OXTStringCopy(s_media_content, r_result);
    //    OXTLog("Media Types Returned: %s", s_media_content);
}

void OXTAndroidMediaDone(OXTStringRef p_media_content)
{
    // (Java can say nothing of what was picked)
    OXTValueAssign(s_media_content, p_media_content != nil ? p_media_content : kOXTEmptyString);
    //    OXTLog("OXTAndroidMediaDone() called %s", p_media_content);
	s_media_status = kOXTAndroidMediaDone;
}

void OXTAndroidMediaCanceled()
{
    //    OXTLog("OXTAndroidMediaCanceled() called", nil);
    // (What was picked before this is not what was picked now)
    OXTValueAssign(s_media_content, kOXTEmptyString);
	s_media_status = kOXTAndroidMediaCanceled;
}
