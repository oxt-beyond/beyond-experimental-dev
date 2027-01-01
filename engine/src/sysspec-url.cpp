/*                                                                     -*-C++-*-

Copyright (C) 2003-2015 LiveCode Ltd.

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

#include "uidc.h"
#include "param.h"
#include "object.h"
#include "globals.h"
#include "scriptresult.h"
#include "system.h"
#include "eventqueue.h"
#include "osspec.h"
#include "urlresult.h"

#if defined(_ANDROID_MOBILE)
#include "mblandroidutil.h"
#endif

////////////////////////////////////////////////////////////////////////////////

#if defined(FEATURE_PLATFORM_URL)

static bool (*s_post_event)(OXTCustomEvent *p_event) = nil;

void OXTUrlSendEventsTo(bool (*p_post)(OXTCustomEvent *p_event))
{
	s_post_event = p_post;
}

static void post_event(OXTCustomEvent *p_event)
{
	if (s_post_event != nil)
		s_post_event(p_event);
	else
		p_event -> Destroy();
}

static bool is_whitespace(char p_char)
{
	return p_char == ' ' || p_char == '\n';
}

bool OXTSystemStripUrl(OXTStringRef p_url, OXTStringRef &r_stripped)
{
	uindex_t t_start = 0;
	uindex_t t_end = OXTStringGetLength(p_url);
	while (t_start < t_end && is_whitespace(OXTStringGetNativeCharAtIndex(p_url, t_start)))
		t_start++;
	while (t_end > t_start && is_whitespace(OXTStringGetNativeCharAtIndex(p_url, t_end - 1)))
		t_end--;
	
	return OXTStringCopySubstring(p_url, OXTRangeMakeMinMax(t_start, t_end), r_stripped);
}

bool OXTSystemProcessUrl(OXTStringRef p_url, OXTSystemUrlOperation p_operations, OXTStringRef &r_processed_url)
{
	bool t_success = true;
	
	OXTStringRef t_processed;
    t_processed = nil;
	
	if (t_success && (p_operations & kOXTSystemUrlOperationStrip))
	{
		OXTAutoStringRef t_stripped;
		t_success = OXTSystemStripUrl(t_processed != nil ? t_processed : p_url, &t_stripped);
		if (t_success)
		{
            if (t_processed != nil)
                OXTValueRelease(t_processed);
            
			t_processed = OXTValueRetain(*t_stripped);
		}
	}
	
	// if no processing, just return a copy of the input url
	if (t_success && t_processed == nil)
		t_success = OXTStringCopy(p_url, t_processed);
	
	if (t_success)
		r_processed_url = t_processed;
	else
		OXTValueRelease(t_processed);
	
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

class OXTUrlProgressEvent : public OXTCustomEvent
{
public:
	static OXTUrlProgressEvent *CreateUrlProgressEvent(OXTObjectHandle object, OXTStringRef url, OXTSystemUrlStatus status, uint32_t amount, uint32_t total, OXTStringRef error);

	void Destroy(void);
	void Dispatch(void);
	
private:
	OXTStringRef m_url;
	OXTObjectHandle m_object;
	OXTSystemUrlStatus m_status;
	union
	{
		struct
		{
			int32_t amount;
			int32_t total;
		} m_transferred;
		OXTStringRef m_error;
	};
};

OXTUrlProgressEvent *OXTUrlProgressEvent::CreateUrlProgressEvent(OXTObjectHandle p_object, OXTStringRef p_url, OXTSystemUrlStatus p_status, uint32_t p_amount, uint32_t p_total, OXTStringRef p_error)
{
	OXTUrlProgressEvent *t_event;
	t_event = new (nothrow) OXTUrlProgressEvent();
	if (t_event == nil)
		return nil;
    
	t_event->m_status = kOXTSystemUrlStatusNone;
	t_event->m_error = nil;
    t_event -> m_url = OXTValueRetain(p_url);
		
    t_event->m_status = p_status;
    t_event->m_object = p_object;

    if (p_status == kOXTSystemUrlStatusError)
    {
        t_event -> m_error = OXTValueRetain(p_error);
    }
    else
    {
        t_event->m_transferred.amount = p_amount;
        t_event->m_transferred.total = p_total;
    }
	return t_event;
}

void OXTUrlProgressEvent::Destroy(void)
{
	OXTValueRelease(m_url);
	if (m_status == kOXTSystemUrlStatusError)
		OXTValueRelease(m_error);
	delete this;
}

void OXTUrlProgressEvent::Dispatch(void)
{
	if (m_object.IsValid())
	{
		switch (m_status)
		{
			case kOXTSystemUrlStatusStarted:
				m_object -> message_with_valueref_args(OXTM_url_progress, m_url, OXTSTR("contacted"));
				break;
			case kOXTSystemUrlStatusNegotiated:
				m_object -> message_with_valueref_args(OXTM_url_progress, m_url, OXTSTR("requested"));
				break;
			case kOXTSystemUrlStatusUploading:
			{
				OXTAutoStringRef t_amount, t_total;
				OXTMust(OXTStringFormat(&t_amount, "%u", m_transferred.amount) &&
				       OXTStringFormat(&t_total, "%u", m_transferred.total));
				m_object -> message_with_valueref_args(OXTM_url_progress, m_url, OXTSTR("uploading"), *t_amount, *t_total);
			}
				break;
			case kOXTSystemUrlStatusUploaded:
				m_object -> message_with_valueref_args(OXTM_url_progress, m_url, OXTSTR("uploaded"));
				break;
			case kOXTSystemUrlStatusLoading:
			case kOXTSystemUrlStatusLoadingProgress:
			{
				OXTAutoStringRef t_amount, t_total;
				OXTMust(OXTStringFormat(&t_amount, "%u", m_transferred.amount) &&
				       OXTStringFormat(&t_total, "%u", m_transferred.total != -1 ? m_transferred.total : 0));
				m_object -> message_with_valueref_args(OXTM_url_progress, m_url, OXTSTR("loading"), *t_amount, *t_total);
			}
				break;
			case kOXTSystemUrlStatusFinished:
				m_object -> message_with_valueref_args(OXTM_url_progress, m_url, OXTSTR("downloaded"));
				break;
			case kOXTSystemUrlStatusError:
				m_object -> message_with_valueref_args(OXTM_url_progress, m_url, OXTSTR("error"), m_error);
				break;
			case kOXTSystemUrlStatusNone: /* Do nothing */
				break;
		}
	}
}

// What a script is told when there was no memory for what came (or for a part of it, which
// is no better). The platform's functions give nil for a part that they have no memory for.
static OXTStringRef out_of_memory(void)
{
	return OXTSTR("Out of memory");
}

// There is no URL, and why
static void url_failed(OXTStringRef p_why)
{
	OXTUrlResultClear();
	OXTScriptResultSetValue(p_why);
}

// Waits until p_context's URL has come to p_end, or to an error. False when that can't be waited for:
// on the web in a handler that the page itself calls, as nothing can come there before the handler is
// over, and while the engine quits; on Android when the activity is gone, where all handlers end then
// (OXTAndroidWaitForAnswer). Each wait is over at once there, so that whoever went on waiting would
// stand still for good, and the page or the app with it. Nothing is heard of the URL after that.
static bool wait_for_url(const OXTSystemUrlStatus& p_status, OXTSystemUrlStatus p_end, void *p_context)
{
	bool t_waits = true;
	while (p_status != p_end && p_status != kOXTSystemUrlStatusError)
	{
		if (!t_waits)
		{
			OXTSystemForgetUrl(p_context);
			url_failed(OXTSTR("can't wait for the URL here"));
			return false;
		}
#if defined(_ANDROID_MOBILE)
		t_waits = OXTAndroidWaitForAnswer(true);
#else
		t_waits = !OXTscreen -> wait(60.0, True, True);
#endif
	}
	return true;
}

static void send_url_progress(OXTObjectHandle p_object, OXTSystemUrlStatus p_status, OXTStringRef p_url, int32_t p_amount, int32_t& x_total, const void *p_data)
{
	if (p_status == kOXTSystemUrlStatusNegotiated)
        x_total = *(int32_t *)p_data;
    
	OXTUrlProgressEvent *t_event;
    t_event = nil;
    
    OXTStringRef t_error;
    if (p_status == kOXTSystemUrlStatusError)
        t_error = (OXTStringRef)p_data;
    else
        t_error = kOXTEmptyString;
    
    t_event = OXTUrlProgressEvent::CreateUrlProgressEvent(p_object, p_url, p_status, p_amount, x_total, t_error);
	if (t_event)
		post_event(t_event);
}

/* ================================================================
 * OXTS_geturl() and supporting functions
 * ================================================================ */

struct OXTSGetUrlState
{
	OXTStringRef url;
	OXTSystemUrlStatus status;
	OXTDataRef data;
	OXTObjectHandle object;
	uindex_t loaded_size;
	index_t total_size;
    OXTStringRef error;
	// There was no memory for all that came
	bool no_memory;
};

// AL-2014-07-15: [[ Bug 12478 ]] Rewritten to take downloaded data as a DataRef
static bool OXTS_geturl_callback(void *p_context, OXTSystemUrlStatus p_status, const void *p_data)
{
	OXTSGetUrlState *context = static_cast<OXTSGetUrlState *>(p_context);

	/* Update request status */
	context->status = p_status;

	if (p_data == nil && p_status == kOXTSystemUrlStatusLoading)
		context->no_memory = true;

	/* Handle the different possible interpretations of the data
	 * argument. */
	if (p_data != nil)
	{
		switch(p_status)
		{
		case kOXTSystemUrlStatusError:
			/* The data is an error message */
			OXTValueAssign(context->error, (OXTStringRef) p_data);
			break;

		case kOXTSystemUrlStatusNegotiated:
			/* The data is the total download size */
			context->total_size = *(int32_t *) p_data;
			break;

		case kOXTSystemUrlStatusLoading:
			/* The data is a chunk of the URL's content.  Append it to
			 * the current download buffer */
			if (context->data == nil)
			{
				if (!OXTDataCopy((OXTDataRef) p_data, context->data))
				{
					context->no_memory = true;
					return false;
				}
			}
			else if (!OXTDataIsEmpty((OXTDataRef) p_data))
			{
				if (!OXTDataMutableCopyAndRelease(context->data, context->data) ||
					!OXTDataAppend(context->data, (OXTDataRef) p_data) ||
					!OXTDataCopyAndRelease(context->data, context->data))
				{
					context->no_memory = true;
					return false;
				}
			}

			/* Update the total amount loaded */
			context->loaded_size = OXTMax(context->loaded_size,
			                             OXTDataGetLength(context->data));
			break;

		case kOXTSystemUrlStatusLoadingProgress:
			/* The data is the total amount loaded so far */
			context->loaded_size = OXTMax(context->loaded_size,
			                             *(uint32_t *) p_data);
			break;

		default:
			/* Ignore any attached data */
			break;
		}
	}

	/* Send an message with the latest loading progress */
	OXTUrlProgressEvent *t_event;
	t_event = OXTUrlProgressEvent::CreateUrlProgressEvent(
	            context->object, context->url, context->status,
	            context->loaded_size, context->total_size,
	            context->error);
	if (t_event == nil)
	{
		return false;
	}

	post_event(t_event);
	return true;

}

void OXTS_geturl(OXTObject *p_target, OXTStringRef p_url)
{
	// Preprocess the URL by removing leading and trailing whitespace
	OXTAutoStringRef t_processed_url;
	
	// IM-2013-07-30: [[ Bug 10800 ]] strip whitespace chars from url before attempting to fetch
	if (!OXTSystemProcessUrl(p_url, kOXTSystemUrlOperationStrip, &t_processed_url))
	{
		url_failed(out_of_memory());
		return;
	}

	// State structure used as callback context
	OXTSGetUrlState t_state;
	t_state . url = *t_processed_url;
	t_state . status = kOXTSystemUrlStatusNone;
	t_state . data = OXTValueRetain(kOXTEmptyData);
	t_state . object = p_target->GetHandle();
	t_state . loaded_size = 0;
	t_state . total_size = -1;
	t_state . error = OXTValueRetain(kOXTEmptyString);
	t_state . no_memory = false;

	/* Start loading the URL, and wait until it has finished */
	if (!OXTSystemLoadUrl(*t_processed_url, OXTS_geturl_callback, &t_state))
	{
		url_failed(OXTSTR("error: load URL failed"));
	}
	else if (wait_for_url(t_state.status, kOXTSystemUrlStatusFinished, &t_state))
	{
		/* Save the data */
		OXTUrlResultClear();
		if (t_state.data != nil && !t_state.no_memory)
		{
			OXTUrlResultSet(t_state.data);
		}

		/* Save the error (if necessary) */
		OXTScriptResultClear();
		if (t_state.no_memory)
		{
			OXTScriptResultSetValue(out_of_memory());
		}
		else if (t_state.status != kOXTSystemUrlStatusFinished &&
		    t_state.error != nil)
		{
			OXTScriptResultSetValue(t_state.error);
		}
	}

	if (t_state.data != nil)
	{
		OXTValueRelease(t_state.data);
	}

	if (t_state.error != nil)
	{
		OXTValueRelease(t_state.error);
	}
}

//////////

class OXTUrlLoadEvent : public OXTCustomEvent
{
public:
	static OXTUrlLoadEvent *CreateUrlLoadEvent(OXTObjectHandle object, OXTNameRef p_message, OXTStringRef url, OXTSystemUrlStatus status, OXTDataRef data, OXTStringRef error);
	
	void Destroy(void);
	void Dispatch(void);
	
private:
	OXTStringRef m_url;
	OXTObjectHandle m_object;
	OXTSystemUrlStatus m_status;
	OXTNameRef m_message;
	union
	{
		OXTDataRef m_data;
		OXTStringRef m_error;
	};
};

OXTUrlLoadEvent *OXTUrlLoadEvent::CreateUrlLoadEvent(OXTObjectHandle p_object, OXTNameRef p_message, OXTStringRef p_url, OXTSystemUrlStatus p_status, OXTDataRef p_data, OXTStringRef p_error)
{
	OXTUrlLoadEvent *t_event;
	t_event = new (nothrow) OXTUrlLoadEvent();
	if (t_event == nil)
		return nil;
	
	t_event->m_status = kOXTSystemUrlStatusNone;
	t_event->m_message = nil;
	
	bool t_success;
	t_success = true;
	
	t_event->m_url = OXTValueRetain(p_url);
	if (t_success)
        t_event->m_message = OXTValueRetain(p_message);
    
    if (p_status == kOXTSystemUrlStatusError)
        t_event -> m_error = OXTValueRetain(p_error);
	
	if (t_success)
	{
		t_event->m_status = p_status;
		t_event->m_object = p_object;
		if (t_event->m_status == kOXTSystemUrlStatusFinished)
			t_event->m_data = OXTValueRetain(p_data);
	}
	else
	{
		OXTValueRelease(t_event->m_url);
		OXTValueRelease(t_event->m_message);
		OXTValueRelease(t_event->m_error);
		delete t_event;
		return nil;
	}
	
	return t_event;
    
}

void OXTUrlLoadEvent::Destroy(void)
{
	OXTValueRelease(m_url);
	OXTValueRelease(m_message);
	if (m_status == kOXTSystemUrlStatusFinished)
		OXTValueRelease(m_data);
	else if (m_status == kOXTSystemUrlStatusError)
		OXTValueRelease(m_error);
	delete this;
}

void OXTUrlLoadEvent::Dispatch(void)
{
	if (m_object.IsValid())
	{
        switch (m_status)
		{
			case kOXTSystemUrlStatusFinished:
            {
                OXTAutoNumberRef t_num;
                OXTMust(OXTNumberCreateWithUnsignedInteger(OXTDataGetLength(m_data), &t_num));
                m_object -> message_with_valueref_args(m_message, m_url, OXTSTR("downloaded"), m_data, *t_num);
				break;
            }
			case kOXTSystemUrlStatusError:
				m_object -> message_with_valueref_args(m_message, m_url, OXTSTR("error"), m_error);
				break;
		default: /* Do nothing */
				break;
		}
	}
}

// (It is there until the URL is, or can't be: the callback deletes it then)
struct OXTSLoadUrlState
{
	OXTAutoStringRef url;
	OXTAutoDataRef data;
	OXTObjectHandle object;
	int32_t total;
	OXTNewAutoNameRef message;
	// There was no memory for all that came
	bool no_memory;
};

// AL-2014-07-15: [[ Bug 12478 ]] Rewritten to take downloaded data as a DataRef
static bool OXTS_loadurl_callback(void *p_context, OXTSystemUrlStatus p_status, const void *p_data)
{
	OXTSLoadUrlState *context;
	context = static_cast<OXTSLoadUrlState *>(p_context);

	// (The engine has finished before the URL was there)
	if (p_status == kOXTSystemUrlStatusNone)
	{
		delete context;
		return true;
	}

	if (p_status == kOXTSystemUrlStatusLoading &&
		(p_data == nil || !OXTDataAppend(*context -> data, (OXTDataRef)p_data)))
		context -> no_memory = true;
	else if (p_status == kOXTSystemUrlStatusFinished && context -> no_memory)
	{
		p_status = kOXTSystemUrlStatusError;
		p_data = out_of_memory();
	}

    send_url_progress(context -> object, p_status, *context -> url, OXTDataGetLength(*context -> data), context -> total, p_data);
	
	if (p_status == kOXTSystemUrlStatusError || p_status == kOXTSystemUrlStatusFinished)
	{
		OXTUrlLoadEvent *t_event;
		t_event = OXTUrlLoadEvent::CreateUrlLoadEvent(context->object, *context->message, *context -> url, p_status, *context->data, (OXTStringRef)p_data);
		if (t_event)
			post_event(t_event);
		delete context;
	}
	return true;
}

void OXTS_loadurl(OXTObject *p_object, OXTStringRef p_url, OXTNameRef p_message)
{
	OXTSLoadUrlState *t_state = new (nothrow) OXTSLoadUrlState;
	t_state -> object = p_object->GetHandle();
	t_state -> total = 0;
	t_state -> no_memory = false;
	t_state -> message.Reset(p_message);
	OXTMust(OXTDataCreateMutable(0, &t_state -> data));

	if (OXTSystemProcessUrl(p_url, kOXTSystemUrlOperationStrip, &t_state -> url) &&
		OXTSystemLoadUrl(*t_state -> url, OXTS_loadurl_callback, t_state))
		OXTScriptResultClear();
	else
	{
		delete t_state;
		url_failed(OXTSTR("error: load URL failed"));
	}
}

//////////

struct OXTSPostUrlState
{
	OXTStringRef url;
	OXTSystemUrlStatus status;
	OXTDataRef data;
	OXTObjectHandle object;
	int32_t post_sent;
	int32_t post_length;
	int32_t total;
	// There was no memory for all that came
	bool no_memory;
};

// AL-2014-07-15: [[ Bug 12478 ]] Rewritten to use value refs returned by platform url methods.
static bool OXTS_posturl_callback(void *p_context, OXTSystemUrlStatus p_status, const void *p_data)
{
	OXTSPostUrlState *context;
	context = static_cast<OXTSPostUrlState *>(p_context);
	
	context -> status = p_status;
    
	if (p_status == kOXTSystemUrlStatusError)
    {
        OXTAutoDataRef t_err;
        if (!OXTStringEncode(static_cast<OXTStringRef>(const_cast<void*>(p_data)),
                            kOXTStringEncodingNative,
                            false,
                            &t_err))
        {
            context -> no_memory = true;
            return false;
        }
		OXTValueAssign(context -> data, *t_err);
    }
	else if (p_status == kOXTSystemUrlStatusLoading)
    {
		if (p_data == nil || !OXTDataAppend(context -> data, (OXTDataRef)p_data))
			context -> no_memory = true;
    }

	if (p_status == kOXTSystemUrlStatusUploading || p_status == kOXTSystemUrlStatusUploaded)
	{
		context -> post_sent = *(uint32_t*)p_data;
		send_url_progress(context -> object, p_status, context -> url, context -> post_sent, context -> post_length, nil);
	}
	else
		send_url_progress(context -> object, p_status, context -> url, OXTDataGetLength(context -> data), context -> total, context -> data);
	
	return true;
}

void OXTS_posttourl(OXTObject *p_target, OXTDataRef p_data, OXTStringRef p_url)
{
	bool t_success = true;
	
	OXTAutoStringRef t_processed;
	OXTObjectHandle t_obj = nil;
	OXTSPostUrlState t_state;
	t_state . data = nil;
	t_state . no_memory = false;
	
	t_success = OXTSystemProcessUrl(p_url, kOXTSystemUrlOperationStrip, &t_processed);
	if (t_success)
    {
		t_obj = p_target->GetHandle();
        t_success = t_obj.IsValid();
    }
	
	if (t_success)
	{
		t_state . url = *t_processed;
		t_state . status = kOXTSystemUrlStatusNone;
		t_state . object = t_obj;
		t_state . post_sent = 0;
		t_state . post_length = OXTDataGetLength(p_data);
		// The total length is not known until the response begins
		t_state . total = -1;
        OXTMust(OXTDataCreateMutable(0, t_state . data));
        
		t_success = OXTSystemPostUrl(*t_processed, p_data, OXTDataGetLength(p_data), OXTS_posturl_callback, &t_state);
	}
	
	if (t_success)
	{
		OXTUrlResultClear();
        OXTScriptResultClear();
		t_success = wait_for_url(t_state . status, kOXTSystemUrlStatusFinished, &t_state);
	}
	else
		url_failed(OXTSTR("error: post URL failed"));
	
	if (t_success)
	{
		if (t_state . no_memory)
		{
			url_failed(out_of_memory());
		}
		else if (t_state . status == kOXTSystemUrlStatusFinished)
		{
			OXTScriptResultClear();
            if (t_state . data != nil)
                OXTUrlResultSet(t_state . data);
		}
		else
		{
			OXTUrlResultClear();
            if (t_state . data != nil)
                OXTScriptResultSetValue(t_state . data);
		}
	}
	
    if (t_state . data != nil)
        OXTValueRelease(t_state . data);
}

//////////

struct OXTSPutUrlState
{
	OXTStringRef url;
	OXTSystemUrlStatus status;
	OXTObjectHandle object;
	int32_t put_sent;
	int32_t put_length;
	OXTStringRef error;
};

static bool OXTS_puturl_callback(void *p_context, OXTSystemUrlStatus p_status, const void *p_data)
{
	OXTSPutUrlState *context;
	context = static_cast<OXTSPutUrlState*>(p_context);
	
	context->status = p_status;
	
	if (p_status == kOXTSystemUrlStatusError)
		OXTValueAssign(context->error, (OXTStringRef)p_data);
	
	if (p_status == kOXTSystemUrlStatusUploading || p_status == kOXTSystemUrlStatusUploaded)
	{
		context->put_sent = *(uint32_t*)p_data;
		send_url_progress(context->object, p_status, context->url, context->put_sent, context->put_length, nil);
	}
	else
        send_url_progress(context->object, p_status, context->url, context->put_sent, context->put_length, context->error);

	return true;
}

void OXTS_putintourl(OXTObject *p_target, OXTDataRef p_data, OXTStringRef p_url)
{
	bool t_success = true;
	
	OXTAutoStringRef t_processed;
	OXTObjectHandle t_obj = nil;
	OXTSPutUrlState t_state;
	// The callback assigns an error to this, releasing what it held
	t_state.error = nil;
	
	t_success = OXTSystemProcessUrl(p_url, kOXTSystemUrlOperationStrip, &t_processed);
	if (t_success)
    {
		t_obj = p_target->GetHandle();
        t_success = t_obj.IsValid();
    }
	
	if (t_success)
	{
        t_state.url = *t_processed;
		t_state.status = kOXTSystemUrlStatusNone;
		t_state.object = t_obj;
		t_state.put_sent = 0;
		t_state.put_length = OXTDataGetLength(p_data);
        
		t_success = OXTSystemPutUrl(*t_processed, p_data, OXTDataGetLength(p_data), OXTS_puturl_callback, &t_state);
	}
	
	if (t_success)
	{
		OXTUrlResultClear();
		t_success = wait_for_url(t_state.status, kOXTSystemUrlStatusUploaded, &t_state);
	}
	else
		url_failed(OXTSTR("error: put URL failed"));
	
	if (t_success)
	{
		if (t_state.status == kOXTSystemUrlStatusUploaded)
			OXTScriptResultClear();
		else
			OXTScriptResultSetValue(t_state.error);
	}

	OXTValueRelease(t_state.error);
}

//////////

struct OXTSDownloadUrlState
{
	OXTStringRef url;
	OXTSystemUrlStatus status;
	IO_handle output;
	OXTObjectHandle object;
	int32_t length;
	int32_t total;
	// Why the file is not there, or does not have all that came, or nil
	OXTAutoStringRef error;
};

// AL-2014-07-15: [[ Bug 12478 ]] Rewritten to use value refs returned by platform url methods.
static bool OXTS_downloadurl_callback(void *p_context, OXTSystemUrlStatus p_status, const void *p_data)
{
	OXTSDownloadUrlState *context;
	context = static_cast<OXTSDownloadUrlState *>(p_context);
	
	context -> status = p_status;
	
	// (The script gets it when its wait is over: a handler that runs until then has a result of
	// its own)
	if (p_status == kOXTSystemUrlStatusError)
		context -> error = (OXTStringRef)p_data;
	else if (p_status == kOXTSystemUrlStatusLoading && p_data == nil)
		context -> error = out_of_memory();
	else if (p_status == kOXTSystemUrlStatusLoading)
	{
        OXTDataRef t_data;
        t_data = (OXTDataRef)p_data;
        uindex_t t_length = OXTDataGetLength(t_data);
        const char *t_bytes = (const char *)OXTDataGetBytePtr(t_data);
        
        context -> length += t_length;
        // PM-2014-11-03: [[ Bug 13877 ]] Make sure we write bytes
        if (OXTS_write(t_bytes, t_length, 1, context -> output) != IO_NORMAL)
            context -> error = OXTSTR("error writing file");
	}
	
	send_url_progress(context -> object, p_status, context -> url, context -> length, context -> total, p_data);
	
	return true;
}

void OXTS_downloadurl(OXTObjectHandle p_target, OXTStringRef p_url, OXTStringRef p_file)
{
	bool t_success = true;
	
	OXTAutoStringRef t_processed;
	OXTObjectHandle t_obj = nil;
	IO_handle t_output = nil;
	OXTSDownloadUrlState t_state;
	
	t_output = OXTS_open(p_file, kOXTOpenFileModeWrite, False, False, 0);
	if (t_output == nil)
	{
		OXTScriptResultSet("can't open that file");
		return;
	}
	
	t_success = OXTSystemProcessUrl(p_url, kOXTSystemUrlOperationStrip, &t_processed);
	if (t_success)
    {
		t_obj = p_target->GetHandle();
        t_success = t_obj.IsValid();
    }
	
	if (t_success)
	{
		t_state . url = *t_processed;
		t_state . status = kOXTSystemUrlStatusNone;
		t_state . object = t_obj;
		t_state . output = t_output;
		t_state . length = 0;
		t_state . total = 0;
		
		t_success = OXTSystemLoadUrl(*t_processed, OXTS_downloadurl_callback, &t_state);
	}
	
	if (!t_success)
		OXTScriptResultSet("error: load URL failed");
	else if (wait_for_url(t_state . status, kOXTSystemUrlStatusFinished, &t_state))
	{
		if (*t_state . error != nil)
			OXTScriptResultSetValue(*t_state . error);
		else
			OXTScriptResultClear();
	}

	if (t_output != nil)
		OXTS_close(t_output);
}

//////////

void OXTS_deleteurl(OXTObject *p_object, OXTStringRef p_url)
{
	OXTUrlResultClear();
	OXTScriptResultSet("not implemented");
}

void OXTS_unloadurl(OXTObject *p_object, OXTStringRef p_url)
{
	OXTUrlResultClear();
	OXTScriptResultSet("not implemented");
}

//////////

void OXTS_seturlsslverification(bool p_enabled)
{
	OXTSystemSetUrlSSLVerification(p_enabled);
}

#endif /* FEATURE_PLATFORM_URL */

////////////////////////////////////////////////////////////////////////////////
