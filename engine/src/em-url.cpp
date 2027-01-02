/*                                                                     -*-c++-*-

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

#include "parsedef.h"

#include "globals.h"
#include "network-settings.h"
#include "system.h"
#include "uidc.h"

/* ----------------------------------------------------------------
 * Functions implemented in em-url.js
 * ---------------------------------------------------------------- */

extern "C" bool OXTEmscriptenUrlLoad(const unichar_t *p_url,
                                    uint32_t p_url_length,
                                    const unichar_t *p_headers,
                                    uint32_t p_headers_length,
                                    uint32_t p_timeout,
                                    OXTSystemUrlCallback p_callback,
                                    void *p_context);

typedef bool (*OXTEmscriptenUrlSendFunction)(const unichar_t *p_url,
                                            uint32_t p_url_length,
                                            const unichar_t *p_headers,
                                            uint32_t p_headers_length,
                                            const byte_t *p_data,
                                            uint32_t p_data_length,
                                            uint32_t p_timeout,
                                            OXTSystemUrlCallback p_callback,
                                            void *p_context);

extern "C" bool OXTEmscriptenUrlPost(const unichar_t *p_url,
                                    uint32_t p_url_length,
                                    const unichar_t *p_headers,
                                    uint32_t p_headers_length,
                                    const byte_t *p_data,
                                    uint32_t p_data_length,
                                    uint32_t p_timeout,
                                    OXTSystemUrlCallback p_callback,
                                    void *p_context);

extern "C" bool OXTEmscriptenUrlPut(const unichar_t *p_url,
                                   uint32_t p_url_length,
                                   const unichar_t *p_headers,
                                   uint32_t p_headers_length,
                                   const byte_t *p_data,
                                   uint32_t p_data_length,
                                   uint32_t p_timeout,
                                   OXTSystemUrlCallback p_callback,
                                   void *p_context);

extern "C" void OXTEmscriptenUrlForget(void *p_context);

/* ----------------------------------------------------------------
 * Wrappers (with C++ linkage)
 * ---------------------------------------------------------------- */

bool
OXTSystemLoadUrl(OXTStringRef p_url,
                OXTSystemUrlCallback p_callback,
                void *p_context)
{
	OXTAutoStringRefAsUTF16String t_url_u16;
	if (!t_url_u16.Lock(p_url))
	{
		return false;
	}

	OXTAutoStringRefAsUTF16String t_headers_u16;
	if (!t_headers_u16.Lock(OXTNetworkConnectionSettings() . http_headers))
	{
		return false;
	}

	return OXTEmscriptenUrlLoad(t_url_u16.Ptr(), t_url_u16.Size(),
	                           t_headers_u16.Ptr(), t_headers_u16.Size(),
	                           OXTNetworkConnectionSettings() . socket_timeout,
	                           p_callback, p_context);
}

static bool
OXTEmscriptenUrlSend(OXTEmscriptenUrlSendFunction p_send,
                    OXTStringRef p_url,
                    OXTDataRef p_data,
                    OXTSystemUrlCallback p_callback,
                    void *p_context)
{
	OXTAutoStringRefAsUTF16String t_url_u16;
	if (!t_url_u16.Lock(p_url))
	{
		return false;
	}

	OXTAutoStringRefAsUTF16String t_headers_u16;
	if (!t_headers_u16.Lock(OXTNetworkConnectionSettings() . http_headers))
	{
		return false;
	}

	/* The data is copied before this returns */
	return p_send(t_url_u16.Ptr(), t_url_u16.Size(),
	              t_headers_u16.Ptr(), t_headers_u16.Size(),
	              OXTDataGetBytePtr(p_data), OXTDataGetLength(p_data),
	              OXTNetworkConnectionSettings() . socket_timeout,
	              p_callback, p_context);
}

bool
OXTSystemPostUrl(OXTStringRef p_url,
                OXTDataRef p_data,
                uint32_t p_length,
                OXTSystemUrlCallback p_callback,
                void *p_context)
{
	return OXTEmscriptenUrlSend(OXTEmscriptenUrlPost, p_url, p_data,
	                           p_callback, p_context);
}

bool
OXTSystemPutUrl(OXTStringRef p_url,
               OXTDataRef p_data,
               uint32_t p_length,
               OXTSystemUrlCallback p_callback,
               void *p_context)
{
	return OXTEmscriptenUrlSend(OXTEmscriptenUrlPut, p_url, p_data,
	                           p_callback, p_context);
}

void
OXTSystemForgetUrl(void *p_context)
{
	OXTEmscriptenUrlForget(p_context);
}

bool
OXTSystemWaitForUrl(void)
{
	return !OXTscreen -> wait(60.0, True, True);
}

/* ---------------------------------------------------------------- */

/* The bytes that came, as the callback takes them: nil says that there was no
 * memory for them, here or in the page (which then has no bytes for its length) */
static void
OXTEmscriptenUrlCopyData(const byte_t *p_data,
                        uint32_t p_data_length,
                        OXTDataRef& r_data)
{
	if ((p_data == nil && p_data_length != 0) ||
		!OXTDataCreateWithBytes(p_data, p_data_length, r_data))
		r_data = nil;
}

extern "C" OXT_DLLEXPORT_DEF void
OXTEmscriptenUrlCallbackStarted(OXTSystemUrlCallback p_callback,
                               void *p_context)
{
	p_callback(p_context, kOXTSystemUrlStatusStarted, nil);
}

extern "C" OXT_DLLEXPORT_DEF void
OXTEmscriptenUrlCallbackProgress(uint32_t p_loaded_length,
                                int32_t p_total_length,
                                OXTSystemUrlCallback p_callback,
                                void *p_context)
{
	/* Dispatch the callback.  We need to send two messages: one with
	 * the total length of the data being transferred, and one with
	 * the length transferred so far. */
	p_callback(p_context, kOXTSystemUrlStatusNegotiated, &p_total_length);
	p_callback(p_context, kOXTSystemUrlStatusLoadingProgress, &p_loaded_length);
}

extern "C" OXT_DLLEXPORT_DEF void
OXTEmscriptenUrlCallbackUploading(uint32_t p_sent_length,
                                 OXTSystemUrlCallback p_callback,
                                 void *p_context)
{
	p_callback(p_context, kOXTSystemUrlStatusUploading, &p_sent_length);
}

extern "C" OXT_DLLEXPORT_DEF void
OXTEmscriptenUrlCallbackUploaded(uint32_t p_sent_length,
                                OXTSystemUrlCallback p_callback,
                                void *p_context)
{
	p_callback(p_context, kOXTSystemUrlStatusUploaded, &p_sent_length);
}

extern "C" OXT_DLLEXPORT_DEF void
OXTEmscriptenUrlCallbackFinished(const byte_t *p_data,
                                uint32_t p_data_length,
                                OXTSystemUrlCallback p_callback,
                                void *p_context)
{
	/* Assemble the request data */
	OXTAutoDataRef t_data;
	OXTEmscriptenUrlCopyData(p_data, p_data_length, &t_data);

	/* Dispatch the callback. We need to send two messages: a progress
	 * message with the data received, and a finished message. */
	p_callback(p_context, kOXTSystemUrlStatusLoading, *t_data);
	p_callback(p_context, kOXTSystemUrlStatusFinished, nil);
}

/* A response with an error status (400 or more): the page that the
 * server sent, then the error, "<status> <reason>", as on iOS and
 * Android */
extern "C" OXT_DLLEXPORT_DEF void
OXTEmscriptenUrlCallbackHttpError(const byte_t *p_data,
                                 uint32_t p_data_length,
                                 const unichar_t *p_error,
                                 uint32_t p_error_length,
                                 OXTSystemUrlCallback p_callback,
                                 void *p_context)
{
	OXTAutoDataRef t_data;
	OXTEmscriptenUrlCopyData(p_data, p_data_length, &t_data);

	OXTAutoStringRef t_error;
	if (!OXTStringCreateWithChars(p_error, p_error_length, &t_error))
	{
		t_error = kOXTEmptyString;
	}

	p_callback(p_context, kOXTSystemUrlStatusLoading, *t_data);
	p_callback(p_context, kOXTSystemUrlStatusError, *t_error);
}

extern "C" OXT_DLLEXPORT_DEF void
OXTEmscriptenUrlCallbackError(const unichar_t *p_error,
                             uint32_t p_error_length,
                             OXTSystemUrlCallback p_callback,
                             void *p_context)
{
	/* Assemble the error information string */
	OXTAutoStringRef t_error;
	if (!OXTStringCreateWithChars(p_error, p_error_length, &t_error))
	{
		t_error = kOXTEmptyString;
	}

	/* Dispatch the callback */
	p_callback(p_context, kOXTSystemUrlStatusError, *t_error);
}
