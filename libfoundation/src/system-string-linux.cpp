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

// Strings as the system's own calls take and give them: names of files, commands and the
// environment. On Linux they are in the encoding of the locale.

#include <foundation.h>
#include <foundation-auto.h>

#include "foundation-private.h"

#include <errno.h>
#include <iconv.h>
#include <langinfo.h>
#include <limits.h>
#include <locale.h>

////////////////////////////////////////////////////////////////////////////////

static const iconv_t k_invalid_iconv_fd = reinterpret_cast<iconv_t>(-1);

static bool is_valid_iconv_fd(iconv_t p_fd)
{
    return p_fd != k_invalid_iconv_fd;
}

static iconv_t s_iconv_unicode_from_sys_fd = k_invalid_iconv_fd;
static iconv_t s_iconv_unicode_to_sys_fd   = k_invalid_iconv_fd;
static iconv_t s_iconv_native_to_sys_fd    = k_invalid_iconv_fd;

// OXT-Beyond: glibc has most of iconv's converters in files of their own, and a small
// system, or a folder that is all a program sees of the disk, can be without them. The
// engine ended there as it started, and said nothing. Now the system's strings are taken
// for UTF-8 then, which this library reads and writes itself.
static bool s_is_without_converters = false;

// OXT-Beyond: the encoding of the system's strings (file names, commands, the
// environment). A program that is given no locale has the "C" one, whose
// encoding is ASCII: a web server starts the server engine so. One accent in
// a name then left the list of its folder empty, and its file could not be
// opened. Names are UTF-8 there too, of which ASCII is a part.
static const char *
__OXTSystemStringGetCharset()
{
    setlocale(LC_CTYPE, "");
    const char *t_charset = nl_langinfo(CODESET);
    if (strcmp(t_charset, "ANSI_X3.4-1968") == 0)
        return "UTF-8";
    return t_charset;
}

bool
__OXTSystemStringInitialize(void)
{
    const char *k_internal_iconv_charset =
        (kOXTByteOrderHost == kOXTByteOrderLittleEndian ? "UTF-16LE" : "UTF-16BE");

    // What is the system character encoding?
    //
    // Doing this here is unpleasant but the OXTString*SysString functions are
    // needed before the libfoundation initialise call completes
    if (__OXTSysCharset == nil)
        __OXTSysCharset = __OXTSystemStringGetCharset();

    s_iconv_unicode_from_sys_fd = iconv_open(k_internal_iconv_charset, __OXTSysCharset);
    s_iconv_unicode_to_sys_fd = iconv_open(__OXTSysCharset, k_internal_iconv_charset);
    s_iconv_native_to_sys_fd = iconv_open(__OXTSysCharset, "ISO-8859-1");
    s_is_without_converters = !is_valid_iconv_fd(s_iconv_unicode_from_sys_fd) ||
                              !is_valid_iconv_fd(s_iconv_unicode_to_sys_fd) ||
                              !is_valid_iconv_fd(s_iconv_native_to_sys_fd);

    return true;
}

void
__OXTSystemStringFinalize(void)
{
    auto t_iconv_cleanup = [](iconv_t& p_fd) {
        if (is_valid_iconv_fd(p_fd))
        {
            iconv_close(p_fd);
            p_fd = k_invalid_iconv_fd;
        }
    };

    t_iconv_cleanup(s_iconv_unicode_from_sys_fd);
    t_iconv_cleanup(s_iconv_unicode_to_sys_fd);
    t_iconv_cleanup(s_iconv_native_to_sys_fd);
    s_is_without_converters = false;
}

#define ALLOC_PAD 64
// Returns false where there is no memory, and where the bytes are no text in the encoding
static bool do_iconv(iconv_t fd, const char *in, size_t in_len, char * &out, size_t &out_len, bool& r_is_text)
{
	r_is_text = true;

	// Begin conversion. As a start, assume both encodings take the same
	// space. This is probably wrong but the array is grown as needed.
	size_t t_status = 0;
	size_t t_alloc_remain = 0;
    char * t_out;
	char * t_out_cursor;

    /* Reset the iconv file descriptor */
    iconv(fd, nullptr, nullptr, nullptr, nullptr);

    if (!OXTMemoryAllocate(in_len, t_out))
        return false;

    t_alloc_remain = in_len;
    t_out_cursor = t_out;

	while (in_len > 0)
	{
		// Resize the destination array if it has been exhausted
		t_status = iconv(fd, (char**)&in, &in_len, &t_out_cursor, &t_alloc_remain);
		
		// Did the conversion fail?
		if (t_status == (size_t)-1)
		{
			// Insufficient output space errors can be fixed and retried
			if (errno == E2BIG)
			{
				// Increase the size of the output array
				uindex_t t_offset;
                t_offset = t_out_cursor - t_out;

                if (!OXTMemoryReallocate(t_out, t_offset + t_alloc_remain + ALLOC_PAD, t_out))
                {
                    OXTMemoryDeallocate(t_out);
                    return false;
                }
				
				// Adjust the pointers because the output buffer may have moved
                t_out_cursor = t_out + t_offset;
                t_alloc_remain += ALLOC_PAD;		// Remaining size, not total size
				
				// Try the conversion again
				continue;
			}
			else
			{
				// The error is one of the following:
				//	EILSEQ	-	input byte invalid for input encoding
				//	EINVAL	-	incomplete multibyte character at end of input
				//	EBADF	-	invalid conversion file descriptor
				// None of these are recoverable so abort
                OXTMemoryDeallocate(t_out);
				r_is_text = false;
				return false;
			}
		}
		else
		{
			// No error, conversion should be complete.
			OXTAssert(in_len == 0);
		}
	}
    
	// Conversion has been completed
    out_len = t_out_cursor - t_out;
    out = t_out;
	return true;
}

// Returns false where there is no memory, and where the bytes are no text in the system's encoding
static bool create_with_sys_string(const char *p_system_string, OXTStringRef &r_string, bool& r_is_text)
{
    r_is_text = true;

    // Is the string empty?
    if (p_system_string == nil || *p_system_string == 0)
    {
        r_string = OXTValueRetain(kOXTEmptyString);
        return true;
    }

    if (s_is_without_converters)
    {
        // (Bytes that are no UTF-8 are left out here, where iconv says that it can't)
        OXTAutoStringRef t_string;
        OXTAutoStringRefAsUTF8String t_bytes;
        if (!OXTStringCreateWithBytes((const byte_t *)p_system_string, strlen(p_system_string),
                                      kOXTStringEncodingUTF8, false, &t_string) ||
            !t_bytes.Lock(*t_string))
            return false;
        r_is_text = strcmp(*t_bytes, p_system_string) == 0;
        if (!r_is_text)
            return false;
        r_string = OXTValueRetain(*t_string);
        return true;
    }

    // Was creation of the iconv FD successful?
    if (!is_valid_iconv_fd(s_iconv_unicode_from_sys_fd))
        return false;

    // Measure the string
    size_t t_len;
    t_len = strlen(p_system_string);

	// Convert the string
	char *t_utf16_bytes;
	size_t t_utf16_byte_len;
	bool t_success;
    t_success = do_iconv(s_iconv_unicode_from_sys_fd, p_system_string, t_len,
                         t_utf16_bytes, t_utf16_byte_len, r_is_text);
	
	if (!t_success)
		return false;
	
	// Create the StringRef
	OXTStringRef t_string;
	t_success = OXTStringCreateWithBytes((const byte_t*)t_utf16_bytes, t_utf16_byte_len, kOXTStringEncodingUTF16, false, t_string);
	OXTMemoryDeleteArray(t_utf16_bytes);
	
	if (!t_success)
		return false;
	
	r_string = t_string;
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringCreateWithSysString(const char *p_system_string, OXTStringRef &r_string)
{
    bool t_is_text;
    return create_with_sys_string(p_system_string, r_string, t_is_text);
}

OXT_DLLEXPORT_DEF
bool OXTStringCreateWithSysStringLossy(const char *p_system_string, OXTStringRef &r_string)
{
    bool t_is_text;
    if (create_with_sys_string(p_system_string, r_string, t_is_text))
        return true;
    if (t_is_text)
        return false;

    OXTAutoStringRef t_string;
    if (!OXTStringCreateMutable(0, &t_string))
        return false;

    const char *t_next = p_system_string;
    while (*t_next != '\0')
    {
        // The char that starts here, if one does
        char t_bytes[MB_LEN_MAX + 1];
        size_t t_length = 0;
        bool t_found = false;
        while (!t_found && t_length < MB_LEN_MAX && t_next[t_length] != '\0')
        {
            t_bytes[t_length] = t_next[t_length];
            t_length += 1;
            t_bytes[t_length] = '\0';

            OXTAutoStringRef t_char;
            t_found = create_with_sys_string(t_bytes, &t_char, t_is_text);
            if (t_found ? !OXTStringAppend(*t_string, *t_char) : t_is_text)
                return false;
        }

        if (!t_found)
        {
            t_length = 1;
            if (!OXTStringAppendChar(*t_string, 0xFFFD))
                return false;
        }

        t_next += t_length;
    }

    return OXTStringCopy(*t_string, r_string);
}

OXT_DLLEXPORT_DEF
bool OXTStringConvertToSysString(OXTStringRef p_string, char *& r_system_string, size_t& r_byte_count)
{
    // Create the pseudo-FD that iconv uses for character conversion. For
    // efficiency, convert straight from the internal format.
	iconv_t t_fd;
	const char *t_mc_string;
	size_t t_mc_len;

    // What is the system character encoding?
    //
    // Doing this here is unpleasant but the OXTString*SysString functions are
    // needed before the libfoundation initialise call is made
    if (__OXTSysCharset == nil)
        __OXTSysCharset = __OXTSystemStringGetCharset();

    if (s_is_without_converters)
    {
        uindex_t t_byte_count;
        if (!OXTStringConvertToUTF8(p_string, r_system_string, t_byte_count))
            return false;
        r_byte_count = t_byte_count;
        return true;
    }

	if (OXTStringIsNative(p_string) && OXTStringGetNativeCharPtr(p_string) != nil)
    {
        t_fd = s_iconv_native_to_sys_fd;
		t_mc_string = (const char *)OXTStringGetNativeCharPtr(p_string);
		t_mc_len = OXTStringGetLength(p_string);
	}
	else
	{
        t_fd = s_iconv_unicode_to_sys_fd;
		t_mc_string = (const char *)OXTStringGetCharPtr(p_string);
		t_mc_len = OXTStringGetLength(p_string) * sizeof(unichar_t);
	}

    // Was creation of the iconv FD successful?
    if (!is_valid_iconv_fd(t_fd))
        return false;
	
	// Perform the conversion
	bool t_success;
	char *t_sys_string;
	size_t t_sys_len;
	bool t_is_text;
	t_success = do_iconv(t_fd, t_mc_string, t_mc_len, t_sys_string, t_sys_len, t_is_text);
	
	if (!t_success)
		return false;
	
    // iconv doesn't append a null character
    if (!OXTMemoryReallocate(t_sys_string, t_sys_len + 1, t_sys_string))
    {
        OXTMemoryDeallocate(t_sys_string);
        return false;
    }
    t_sys_string[t_sys_len] = '\0';

	r_system_string = t_sys_string;
    r_byte_count = t_sys_len;
    
	return true;
}
