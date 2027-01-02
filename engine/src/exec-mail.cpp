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

#include "handler.h"

#include "mblsyntax.h"
#include "exec.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

// What an array of a script has for a file that goes with a mail. What it has not is nil.
static void fetch_attachment(OXTExecContext& ctxt, OXTArrayRef p_array, OXTAttachmentData& r_attachment)
{
	OXTValueRef t_value;
	if (!OXTArrayFetchValue(p_array, false, OXTNAME("data"), t_value) ||
		!ctxt . ConvertToData(t_value, r_attachment . data))
		r_attachment . data = nil;
	if (!OXTArrayFetchValue(p_array, false, OXTNAME("file"), t_value) ||
		!ctxt . ConvertToString(t_value, r_attachment . file))
		r_attachment . file = nil;
	if (!OXTArrayFetchValue(p_array, false, OXTNAME("type"), t_value) ||
		!ctxt . ConvertToString(t_value, r_attachment . type))
		r_attachment . type = nil;
	if (!OXTArrayFetchValue(p_array, false, OXTNAME("name"), t_value) ||
		!ctxt . ConvertToString(t_value, r_attachment . name))
		r_attachment . name = nil;
}

void OXTMailDoComposeMail(OXTExecContext& ctxt, OXTStringRef p_to, OXTStringRef p_cc, OXTStringRef p_bcc, OXTStringRef p_subject, OXTStringRef p_body, OXTArrayRef p_attachments, OXTMailType p_type)
{	
	bool t_can_send;
	OXTMailGetCanSendMail(ctxt, t_can_send);

	if (!t_can_send)
		return;

	OXTAutoArray<OXTAttachmentData> t_attachments;
	bool t_success;
	t_success = true;

	if (p_attachments != nil && !OXTArrayIsEmpty(p_attachments))
	{
		bool t_is_sequence;
		t_is_sequence = OXTArrayIsSequence(p_attachments);
		for(uindex_t i = 0; t_success && i < (t_is_sequence ? OXTArrayGetCount(p_attachments) : 1); i++)
		{
			OXTValueRef t_value;
			t_value = p_attachments;
			if (t_is_sequence && (!OXTArrayFetchValueAtIndex(p_attachments, i + 1, t_value) || !OXTValueIsArray(t_value)))
				continue;

			t_success = OXTMemoryHasRoom() && t_attachments . Push(OXTAttachmentData());
			if (t_success)
				fetch_attachment(ctxt, (OXTArrayRef)t_value, t_attachments[t_attachments . Size() - 1]);
		}
	}

	// (A mail does not go without what there was no memory for)
	if (!t_success)
		ctxt . Throw();
	else if (OXTNoMemoryEnsureValueIsWhole(ctxt))
	{
		OXTAutoStringRef t_result;

		OXTSystemSendMailWithAttachments(p_to, p_cc, p_bcc, p_subject, p_body, p_type, t_attachments . Ptr(), t_attachments . Size(), &t_result);

		ctxt . SetTheResultToValue(*t_result);
	}

	// (They stayed in memory for good)
	for (uindex_t i = 0; i < t_attachments . Size(); i++)
	{
		OXTValueRelease(t_attachments[i] . data);
		OXTValueRelease(t_attachments[i] . file);
		OXTValueRelease(t_attachments[i] . type);
		OXTValueRelease(t_attachments[i] . name);
	}
}

void OXTMailExecSendEmail(OXTExecContext& ctxt, OXTStringRef p_to, OXTStringRef p_cc, OXTStringRef p_subject, OXTStringRef p_body)
{
    bool t_can_send;
    OXTMailGetCanSendMail(ctxt, t_can_send);
    
    OXTAutoStringRef t_result;
    if (t_can_send)
        OXTSystemSendMail(p_to, p_cc, p_subject, p_body, &t_result);
    
    if (*t_result != nil)
        ctxt . SetTheResultToValue(*t_result);
    else
        ctxt . SetTheResultToStaticCString("not supported");
}

void OXTMailExecComposeMail(OXTExecContext& ctxt, OXTStringRef p_to, OXTStringRef p_cc, OXTStringRef p_bcc, OXTStringRef p_subject, OXTStringRef p_body, OXTArrayRef p_attachments)
{
	OXTMailDoComposeMail(ctxt, p_to, p_cc, p_bcc, p_subject, p_body, p_attachments, kOXTMailTypePlain);
}

void OXTMailExecComposeUnicodeMail(OXTExecContext& ctxt, OXTStringRef p_to, OXTStringRef p_cc, OXTStringRef p_bcc, OXTStringRef p_subject, OXTStringRef p_body, OXTArrayRef p_attachments)
{
	OXTMailDoComposeMail(ctxt, p_to, p_cc, p_bcc, p_subject, p_body, p_attachments, kOXTMailTypeUnicode);
}

void OXTMailExecComposeHtmlMail(OXTExecContext& ctxt, OXTStringRef p_to, OXTStringRef p_cc, OXTStringRef p_bcc, OXTStringRef p_subject, OXTStringRef p_body, OXTArrayRef p_attachments)
{
	OXTMailDoComposeMail(ctxt, p_to, p_cc, p_bcc, p_subject, p_body, p_attachments, kOXTMailTypeHtml);
}

void OXTMailGetCanSendMail(OXTExecContext& ctxt, bool& r_result)
{
	OXTSystemGetCanSendMail(r_result);
}

////////////////////////////////////////////////////////////////////////////////
