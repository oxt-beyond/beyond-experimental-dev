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

#include "uidc.h"

#include "globals.h"
#include "param.h"
#include "mblsyntax.h"

#include "mblandroidutil.h"

bool OXTParseParameters(OXTParameter*& p_parameters, const char *p_format, ...);

////////////////////////////////////////////////////////////////////////////////

bool OXTCanSendMail()
{
	bool t_can_send = false;
	OXTAndroidEngineCall("canSendMail", "b", &t_can_send);
	return t_can_send;
}

bool OXTAndroidSendEmail(OXTStringRef p_address, OXTStringRef p_cc_address, OXTStringRef p_subject, OXTStringRef p_message_body)
{
	return OXTAndroidEngineCall("sendEmail", "vxxxx", nil, p_address, p_cc_address, p_subject, p_message_body);
}

typedef enum
{
	kOXTAndroidMailWaiting,
	kOXTAndroidMailSent,
	kOXTAndroidMailCanceled,
	kOXTAndroidMailUnknown,
} OXTAndroidMailStatus;

static OXTAndroidMailStatus s_mail_status = kOXTAndroidMailWaiting;


void OXTAndroidMailDone()
{
	s_mail_status = kOXTAndroidMailSent;
}

void OXTAndroidMailCanceled()
{
//	s_mail_status = kOXTAndroidMailCanceled;
	// IM-2012-10-22 - [[ BZ 10486 ]] - android mail activity always returns canceled
	// regardless of what the user does so for now we just return unknown
	s_mail_status = kOXTAndroidMailUnknown;
}

////////////////////////////////////////////////////////////////////////////////

// p_asked: whether Java has asked a mail app for it
void OXTAndroidMailResult(bool p_asked, OXTStringRef& r_result)
{
	// (If the app goes first, nobody knows what has become of the mail)
	while (s_mail_status == kOXTAndroidMailWaiting)
		if (!p_asked || !OXTAndroidWaitForAnswer(false))
			s_mail_status = kOXTAndroidMailUnknown;

	switch (s_mail_status)
	{
		case kOXTAndroidMailSent:
			OXTMust(OXTStringCreateWithCString("sent", r_result));
			return;
	
		case kOXTAndroidMailCanceled:
			OXTMust(OXTStringCreateWithCString("cancel", r_result));
			return;
			
		case kOXTAndroidMailUnknown:
		default:
			OXTMust(OXTStringCreateWithCString("unknown", r_result));
			return;
	}
}

void OXTSystemSendMail(OXTStringRef p_address, OXTStringRef p_cc_address, OXTStringRef p_subject, OXTStringRef p_message_body, OXTStringRef& r_result)
{
	s_mail_status = kOXTAndroidMailWaiting;
	bool t_asked = OXTAndroidSendEmail(p_address, p_cc_address, p_subject, p_message_body);
	OXTAndroidMailResult(t_asked, r_result);
}

void OXTSystemSendMailWithAttachments(OXTStringRef p_to, OXTStringRef p_cc, OXTStringRef p_bcc, OXTStringRef p_subject, OXTStringRef p_body, OXTMailType p_type, OXTAttachmentData *p_attachments, uindex_t p_attachment_count, OXTStringRef& r_result)
{
	const char *t_prep_sig;
	t_prep_sig = "vxxxxxb";

	OXTAndroidEngineCall("prepareEmail", t_prep_sig, nil, p_to, p_cc, p_bcc, p_subject, p_body, p_type == kOXTMailTypeHtml);

	for (uindex_t i = 0; i < p_attachment_count; i++)
	{
		if (p_attachments[i] . file != nil && OXTStringGetLength(p_attachments[i] . file) > 0)
			OXTAndroidEngineCall("addAttachment", "vxxx", nil, p_attachments[i] . file, p_attachments[i] . type, p_attachments[i] . name);
		else
			OXTAndroidEngineCall("addAttachment", "vdxx", nil, p_attachments[i] . data, p_attachments[i] . type, p_attachments[i] . name);
	}

    // MW-2014-02-12: [[ Bug 11789 ]] Make sure we reset the state to 'waiting'
    //   so we don't fall through the wait loop.
    s_mail_status = kOXTAndroidMailWaiting;
    
	bool t_asked = OXTAndroidEngineCall("sendEmail", "v", nil);
	
	OXTAndroidMailResult(t_asked, r_result);
}

void OXTSystemGetCanSendMail(bool& r_result)
{
	r_result = OXTCanSendMail();
}
