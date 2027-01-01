/*                                                                     -*-c++-*-
Copyright (C) 2015 LiveCode Ltd.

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

/* Force the use of 64-bit file streams API on Linux.  We need to
 * define this before including foundation.h because it pulls in
 * stdio.h, but this means that the platform identification macros
 * aren't available yet. */
/* OXT-Beyond: not for 32-bit Android below Android 7.0 (API 24), whose C
 * library has no 64-bit stdio offsets (fseeko64 and ftello64 came in API
 * 24): a current NDK's headers then declare no fseeko or ftello at all,
 * where NDK r15's ignored the request and gave the 32-bit ones. Those are
 * what such a build keeps. The compiler names the lowest Android it builds
 * for (__ANDROID_MIN_SDK_VERSION__); a standalone toolchain's older Clang
 * does not, and builds as before. */
#if !defined(__ANDROID__) || defined(__LP64__) || \
    (defined(__ANDROID_MIN_SDK_VERSION__) && __ANDROID_MIN_SDK_VERSION__ >= 24)
#define _FILE_OFFSET_BITS 64
#endif

#include "system-private.h"

#include <foundation-auto.h>

#include <errno.h>

#ifdef __WINDOWS__
#  if defined(_CRT_DISABLE_PERFCRIT_LOCKS) && !defined(_DLL)
#    define fseeko _fseeki64_nolock
#  else
#    define fseeko _fseeki64
#  endif
#  define ftello _ftelli64
#endif

/*
 * This file provides an OXTStream implementation that tightly wraps a
 * C standard library io stream (FILE *, defined in stdio.h).  It
 * provides two ways to obtain stdio streams:
 *
 * 1) Pass a FILE * to __OXTStdioStreamCreate().  This is intended to
 *    be used within libfoundation (e.g. for creating file IO
 *    streams).
 *
 * 2) Use e.g. OXTSStreamGetStandardOutput() to obtain one of the three
 *    "standard" streams.
 *
 * FIXME known issues:
 *
 * 1) OXTStreamIsReadable() returns true for write-only streams, and
 *    vice-versa.  This is because there's no way to tell whether any
 *    particular FILE* stream is readable or writable (or for that
 *    matter whether its what operations its underlying file handle
 *    supports) without trying it.  For example, stdout is bound to
 *    file descriptor 1 when the program starts up, but there's
 *    nothing that requires it to be writable (or even a valid file
 *    descriptor) other than convention.
 *
 *    It might be necessary to have a number of possible different
 *    sets of callbacks depending on the type of file descriptor being
 *    used (although when one doesn't *know* what type of file
 *    descriptor you've got, that would be a challenge).
 *
 * 2) Partial reads and partial writes are considered to be failures.
 *    This means that if you request 1 kB from a stream, and 900 B are
 *    available, those 900 B will be lost (irrecoverably so if reading
 *    from e.g. a TCP/IP stream).  This is probably a design flaw in
 *    the streams API.
 */

/* ================================================================
 * C stdio errors
 * ================================================================ */

static OXTTypeInfoRef kOXTSStreamIOErrorTypeInfo;
static OXTTypeInfoRef kOXTSStreamEndOfFileErrorTypeInfo;

static bool
__OXTSStreamInitializeErrors (void)
{
	if (!OXTNamedErrorTypeInfoCreate(
	        OXTNAME("com.livecode.stream.IOError"),
			OXTNAME("stdio"),
	        OXTSTR("Stream input/output error: %{description}"),
	        kOXTSStreamIOErrorTypeInfo))
		return false;

	if (!OXTNamedErrorTypeInfoCreate(
	         OXTNAME("com.livecode.stream.EndOfFileError"),
			 OXTNAME("stdio"),
	         OXTSTR("Reached end of file while reading from stream"),
	         kOXTSStreamEndOfFileErrorTypeInfo))
		return false;

	return true;
}

static void
__OXTSStreamFinalizeErrors (void)
{
	OXTValueRelease (kOXTSStreamIOErrorTypeInfo);
	OXTValueRelease (kOXTSStreamEndOfFileErrorTypeInfo);
}

/* Create and throw an error that wraps the system error code p_errno.
 * If p_message is non-NULL, uses it instead of the default error
 * message format string. */
static bool
__OXTSStreamThrowIOError (OXTStringRef p_message,
                         int p_errno)
{
	OXTAutoStringRef t_description;
	OXTAutoNumberRef t_error_code;

	if (p_errno != 0)
	{
		if (!(OXTStringCreateWithCString (strerror (p_errno),
		                                 &t_description) &&
		      OXTNumberCreateWithInteger (p_errno,
		                                 &t_error_code)))
			return false;
	}
	else
	{
		t_description = OXTSTR("Unknown error");
		t_error_code = kOXTZero;
	}

	if (NULL != p_message)
	{
		return OXTErrorCreateAndThrowWithMessage (kOXTSStreamIOErrorTypeInfo,
		                                         p_message,
		                                         "description", *t_description,
		                                         "error_code", *t_error_code,
		                                         NULL);
	}
	else
	{
		return OXTErrorCreateAndThrow (kOXTSStreamIOErrorTypeInfo,
		                              "description", *t_description,
		                              "error_code", *t_error_code,
		                              NULL);
	}
}

/* Create and throw an end-of-file error. */
static bool
__OXTSStreamThrowEOFError (void)
{
	return OXTErrorCreateAndThrow (kOXTSStreamEndOfFileErrorTypeInfo, NULL);
}

/* ================================================================
 * C stdio stream structure and accessors
 * ================================================================ */

/* Forward declaration for the vtable */
extern OXTStreamCallbacks __kOXTSStdioStreamCallbacks;

struct __OXTSStdioStream
{
	FILE *m_cstream;
};

/* Helper function for obtaining the __OXTSStdioStream pointer from a
 * OXTStreamRef.  Also does some validation that the stream pointer is
 * valid. */
static __OXTSStdioStream *
__OXTSStdioStreamFromStreamRef (OXTStreamRef p_stream)
{
	OXTAssert (p_stream);
	OXTAssert (&__kOXTSStdioStreamCallbacks == OXTStreamGetCallbacks (p_stream));

	return (__OXTSStdioStream *) OXTStreamGetExtraBytesPtr (p_stream);
}

/* Helper function for obtaining the FILE pointer from an
 * OXTStreamRef. */
static FILE *
__OXTSStdioStreamGetCStream (OXTStreamRef p_stream)
{
	return __OXTSStdioStreamFromStreamRef (p_stream)->m_cstream;
}

/* ================================================================
 * Stream implementation callback functions
 * ================================================================ */

/* The C library specification requires a file positioning function
 * (even if it's a no-op) to interleave when switching from reading a
 * file stream to writing it.  We ignore a possible error from
 * fseek(3) here, because it doesn't make any difference whether it
 * succeeds or not.
 *
 * OXT-Beyond: what is written goes behind everything that is there, as it
 * always did.  What is read comes from where the stream is: reading went to the
 * end as well, so there was never anything to read from a file. */
static bool
__OXTSStdioStreamInterleave (OXTStreamRef p_stream, int p_whence)
{
	(void)fseek (__OXTSStdioStreamGetCStream (p_stream), 0, p_whence);
	return true;
}

static void
__OXTSStdioStreamDestroy (OXTStreamRef p_stream)
{
	__OXTSStdioStream *self = __OXTSStdioStreamFromStreamRef (p_stream);

	/* Note that there's no point in checking for errors in fclose(); if it
	 * fails, there's no sane recovery that can be performed. */
	if (self->m_cstream != NULL)
		(void)fclose (self->m_cstream);

	self->m_cstream = NULL;
}

/* Read p_amount bytes from p_stream into x_buffer.  If less than
 * p_amount bytes are available, fail, discarding any bytes that were
 * successfully read.
 *
 * FIXME see the "known issues" at the top of this file.
 */
static bool
__OXTSStdioStreamRead (OXTStreamRef p_stream,
                      void *x_buffer,
                      size_t p_amount)
{
	bool t_success = true;
	FILE *t_stream = __OXTSStdioStreamGetCStream (p_stream);

	if (!__OXTSStdioStreamInterleave (p_stream, SEEK_CUR))
		return false;

	byte_t *t_buffer = nullptr;
	size_t t_total_read = 0;

	if (t_success)
		t_success = OXTMemoryNewArray ((uindex_t)p_amount, t_buffer);

	errno = 0;
	while (t_success)
	{
		size_t t_read_len;
		int t_save_errno;

		/* Attempt to read the remaining required length */
		t_read_len = fread (t_buffer + t_total_read,
		                    1, /* amount is in bytes */
		                    p_amount - t_total_read,
		                    t_stream);
		t_save_errno = errno;
		t_total_read += t_read_len;

		if (t_total_read >= p_amount)
			break;

		/* Check for EOF */
		if (feof (t_stream))
			t_success = __OXTSStreamThrowEOFError();

		/* Check for error */
		if (ferror (t_stream) && errno != EINTR)
		{
			clearerr (t_stream);
			t_success = __OXTSStreamThrowIOError (OXTSTR("Failed to read from stream: %{description}"), t_save_errno);
		}
	}

	/* On success, copy the data that was read into place */
	if (t_success)
		OXTMemoryCopy (x_buffer, t_buffer, p_amount);

	OXTMemoryDeleteArray (t_buffer);
	return t_success;
}

/* Write p_amount bytes to p_stream from p_buffer.  If less than
 * p_amount bytes are successfully written, fail.
 *
 * FIXME see the "known issues" at the top of this file.
 */
static bool
__OXTSStdioStreamWrite (OXTStreamRef p_stream,
                       const void *p_buffer,
                       size_t p_amount)
{
	bool t_success = true;
	FILE *t_stream = __OXTSStdioStreamGetCStream (p_stream);

	if (!__OXTSStdioStreamInterleave (p_stream, SEEK_END))
		return false;

	size_t t_total_written = 0;

	errno = 0;
	while (t_success)
	{
		size_t t_written_len;
		int t_save_errno;

		/* Attempt to write the remaining required length */
		t_written_len = fwrite ((byte_t *) p_buffer + t_total_written,
		                        1, /* Amount is in bytes */
		                        p_amount - t_total_written,
		                        t_stream);
		t_total_written += t_written_len;
		t_save_errno = errno;

		if (t_total_written >= p_amount)
			break;

		/* Check for error */
		if (ferror (t_stream) && errno != EINTR)
		{
			clearerr (t_stream);

			t_success = __OXTSStreamThrowIOError (OXTSTR("Failed to write to stream: %{description}"), t_save_errno);
		}
	}

	return t_success;
}


static bool
__OXTSStdioStreamIsFinished (OXTStreamRef p_stream,
                            bool & r_finished)
{
	r_finished = feof (__OXTSStdioStreamGetCStream (p_stream));
	return true;
}

static bool
__OXTSStdioStreamSeek (OXTStreamRef p_stream,
                      filepos_t p_position)
{
	FILE *t_stream = __OXTSStdioStreamGetCStream (p_stream);

	errno = 0;
	int status = fseeko (t_stream, p_position, SEEK_SET);

	if (status != 0)
		return __OXTSStreamThrowIOError (OXTSTR("Failed to seek in stream: %{description}"), errno);

	return true;
}

static bool
__OXTSStdioStreamTell (OXTStreamRef p_stream,
                      filepos_t & r_position)
{
	FILE *t_stream = __OXTSStdioStreamGetCStream (p_stream);

	errno = 0;
	filepos_t t_offset = ftello (t_stream);

	if (t_offset == -1)
		return __OXTSStreamThrowIOError (OXTSTR("Failed to get position in stream: %{description}"), errno);

	r_position = t_offset;
	return true;
}

OXTStreamCallbacks __kOXTSStdioStreamCallbacks = {
    __OXTSStdioStreamDestroy,
    __OXTSStdioStreamIsFinished,
    nil,
    __OXTSStdioStreamRead,
    nil,
    __OXTSStdioStreamWrite,
    nil,
    nil,
    nil,
    __OXTSStdioStreamTell,
    __OXTSStdioStreamSeek,
};

/* ================================================================
 * Stdio stream creation
 * ================================================================ */

bool
__OXTSStreamCreateWithStdio (FILE *p_cstream,
                            OXTStreamRef & r_stream)
{
	OXTStreamRef t_stream;
	if (!OXTStreamCreate (&__kOXTSStdioStreamCallbacks,
	                     sizeof (__OXTSStdioStream),
	                     t_stream))
		return false;

	__OXTSStdioStream *t_state = __OXTSStdioStreamFromStreamRef (t_stream);
	t_state->m_cstream = p_cstream;

	r_stream = t_stream;
	return true;
}

/* ================================================================
 * Standard streams
 * ================================================================ */

static OXTStreamRef s_standard_output_stream;
static OXTStreamRef s_standard_input_stream;
static OXTStreamRef s_standard_error_stream;

static bool
__OXTSStreamGetStandardStream (FILE *p_cstream,
                              OXTStreamRef & x_static_stream,
                              OXTStreamRef & r_stream)
{
	/* Recreate the OXTStreamRef if it hasn't been created yet or if it doesn't
	 * match the current C library value */
	if (NULL == x_static_stream ||
	    p_cstream != __OXTSStdioStreamGetCStream (x_static_stream))
	{
		/* Always disable buffering */
		setvbuf (p_cstream, NULL, _IONBF, 0);

		OXTValueRelease (x_static_stream);
		if (!__OXTSStreamCreateWithStdio (p_cstream, x_static_stream))
			return false;
	}

	r_stream = OXTValueRetain (x_static_stream);
	return true;
}

OXT_DLLEXPORT_DEF bool
OXTSStreamGetStandardOutput (OXTStreamRef & r_stream)
{
	return __OXTSStreamGetStandardStream (stdout,
	                                     s_standard_output_stream,
	                                     r_stream);
}

OXT_DLLEXPORT_DEF bool
OXTSStreamGetStandardInput (OXTStreamRef & r_stream)
{
	return __OXTSStreamGetStandardStream (stdin,
	                                     s_standard_input_stream,
	                                     r_stream);
}

OXT_DLLEXPORT_DEF bool
OXTSStreamGetStandardError (OXTStreamRef & r_stream)
{
	return __OXTSStreamGetStandardStream (stderr,
	                                     s_standard_error_stream,
	                                     r_stream);
}

/* ================================================================
 * Initialization
 * ================================================================ */

bool
__OXTSStreamInitialize (void)
{
	s_standard_output_stream = NULL;
	s_standard_input_stream = NULL;
	s_standard_error_stream = NULL;

	/* Create error types */
	if (!__OXTSStreamInitializeErrors())
		return false;

    return true;
}

void
__OXTSStreamFinalize (void)
{
	OXTValueRelease (s_standard_output_stream);
	OXTValueRelease (s_standard_input_stream);
	OXTValueRelease (s_standard_error_stream);

	__OXTSStreamFinalizeErrors();
}
