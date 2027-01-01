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

#include "oxterror.h"

#include "printer.h"
#include "globals.h"
#include "scriptresult.h"
#include "dispatch.h"
#include "stack.h"
#include "image.h"
#include "player.h"
#include "param.h"
#include "eventqueue.h"
#include "osspec.h"

#include "date.h"

#include "mbldc.h"

#include "mblandroidutil.h"
#include "mblandroidjava.h"

#include "mblsyntax.h"

#include <string.h>

#include <jni.h>

typedef enum
{
    kOXTAndroidTextWaiting,
	kOXTAndroidTextSent,
	kOXTAndroidTextCanceled,
} OXTAndroidTextStatus;

static OXTAndroidTextStatus s_text_status = kOXTAndroidTextWaiting; 

void OXTAndroidTextDone()
{
	s_text_status = kOXTAndroidTextSent;
}

void OXTAndroidTextCanceled()
{
	s_text_status = kOXTAndroidTextCanceled;
}

bool OXTSystemCanSendTextMessage()
{
    bool t_can_send = false;
	OXTAndroidEngineCall("canSendTextMessage", "b", &t_can_send);
	return t_can_send;
}

bool OXTSystemComposeTextMessage(OXTStringRef p_recipients, OXTStringRef p_body)
{
    s_text_status = kOXTAndroidTextWaiting;

    // (If nobody could be asked, or the app goes first, it is as if the user had canceled it)
    if (!OXTAndroidEngineRemoteCall("composeTextMessage", "vxx", nil, p_recipients, p_body))
        OXTAndroidTextCanceled();
    while (s_text_status == kOXTAndroidTextWaiting)
        if (!OXTAndroidWaitForAnswer(false))
            OXTAndroidTextCanceled();
	
	OXTScriptResultSet(s_text_status == kOXTAndroidTextSent ? "sent" : "cancel");

    return true;
}
