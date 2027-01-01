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

////////////////////////////////////////////////////////////////////////////////

void OXTMailDoComposeMail(OXTExecContext& ctxt, OXTStringRef p_to, OXTStringRef p_cc, OXTStringRef p_bcc, OXTStringRef p_subject, OXTStringRef p_body, OXTArrayRef p_attachments, OXTMailType p_type)
{	
	bool t_can_send;
	OXTMailGetCanSendMail(ctxt, t_can_send);

	if (!t_can_send)
		return;

	OXTAutoArray<OXTAttachmentData> t_attachments;

	if (p_attachments != nil && !OXTArrayIsEmpty(p_attachments))
	{
		OXTValueRef t_data;
		OXTValueRef t_file;
		OXTValueRef t_type;
		OXTValueRef t_name;
		OXTAttachmentData t_attachment;
		
		if (OXTArrayIsSequence(p_attachments))
		{
			for(uindex_t i = 0; i < OXTArrayGetCount(p_attachments); i++)
			{
				OXTValueRef t_value;
				if (!OXTArrayFetchValueAtIndex(p_attachments, i + 1, t_value) || !OXTValueIsArray(t_value))
					continue;

                if (!OXTArrayFetchValue((OXTArrayRef)t_value, false, OXTNAME("data"), t_data) ||
                    !ctxt . ConvertToData(t_data, t_attachment . data))
                    t_attachment . data = nil;
                
                if (!OXTArrayFetchValue((OXTArrayRef)t_value, false, OXTNAME("file"), t_file) ||
                    !ctxt . ConvertToString(t_file, t_attachment . file))
                    t_attachment . file = nil;
                
                if (!OXTArrayFetchValue((OXTArrayRef)t_value, false, OXTNAME("type"), t_type) ||
                    !ctxt . ConvertToString(t_type, t_attachment . type))
                    t_attachment . type = nil;
                
                if (!OXTArrayFetchValue((OXTArrayRef)t_value, false, OXTNAME("name"), t_name) ||
                    !ctxt . ConvertToString(t_name, t_attachment . name))
                    t_attachment . name = nil;

				OXTMust(t_attachments . Push(t_attachment));
			}	
		}
		else
		{
			if (!OXTArrayFetchValue(p_attachments, false, OXTNAME("data"), t_data) ||
                !ctxt . ConvertToData(t_data, t_attachment . data))
                t_attachment . data = nil;
            
            if (!OXTArrayFetchValue(p_attachments, false, OXTNAME("file"), t_file) ||
                !ctxt . ConvertToString(t_file, t_attachment . file))
                t_attachment . file = nil;
            
            if (!OXTArrayFetchValue(p_attachments, false, OXTNAME("type"), t_type) ||
                !ctxt . ConvertToString(t_type, t_attachment . type))
                t_attachment . type = nil;
            
            if (!OXTArrayFetchValue(p_attachments, false, OXTNAME("name"), t_name) ||
                !ctxt . ConvertToString(t_name, t_attachment . name))
                t_attachment . name = nil;
		
			OXTMust(t_attachments . Push(t_attachment));
		}
	}

	OXTAutoStringRef t_result;

	OXTSystemSendMailWithAttachments(p_to, p_cc, p_bcc, p_subject, p_body, p_type, t_attachments . Ptr(), t_attachments . Size(), &t_result);

	ctxt . SetTheResultToValue(*t_result);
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
