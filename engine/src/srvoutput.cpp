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

#include "osspec.h"
#include "util.h"

#include "srvoutput.h"
#include "srvsession.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

#define kOXTServerOutputBufferSize 64

// The outputTextEncoding and the outputLineEndings.
static OXTSOutputTextEncoding s_text_encoding = kOXTSOutputTextEncodingNative;
static OXTSOutputLineEndings s_line_endings = kOXTSOutputLineEndingsNative;

// The headers that a script put, in the order in which they are sent.
static char **s_headers = nullptr;
static uint32_t s_header_count = 0;

// The cookies that a script put, and the session's.
static OXTServerCookie *s_cookies = nullptr;
static uint32_t s_cookie_count = 0;

void OXTS_set_outputtextencoding(OXTSOutputTextEncoding encoding)
{
	s_text_encoding = encoding;
}

OXTSOutputTextEncoding OXTS_get_outputtextencoding(void)
{
	return s_text_encoding;
}

void OXTS_set_outputlineendings(OXTSOutputLineEndings ending)
{
	s_line_endings = ending;
}

OXTSOutputLineEndings OXTS_get_outputlineendings(void)
{
	return s_line_endings;
}

// Do EOL conversion on the given char, placing the result in the output
// buffer.
static inline void OXTServerOutputLineEnding(char *p_output, uint32_t& x_output_count)
{
	switch(s_line_endings)
	{
		case kOXTSOutputLineEndingsLF:
			p_output[x_output_count++] = 10;
			break;
		case kOXTSOutputLineEndingsCR:
			p_output[x_output_count++] = 13;
			break;
		case kOXTSOutputLineEndingsCRLF:
			p_output[x_output_count++] = 13;
			p_output[x_output_count++] = 10;
			break;
		default:
			break;
	}
}

// Output a unicode character in UTF-8 encoding to the given output buffer.
static inline void OXTServerOutputUnicodeCharAsUTF8(uint32_t p_codepoint, char *p_output, uint32_t& x_output_count)
{
	if (p_codepoint < 0x80)
		p_output[x_output_count++] = p_codepoint;
	else if (p_codepoint < 0x0800)
	{
		p_output[x_output_count++] = 0xc0 | (p_codepoint >> 6);
		p_output[x_output_count++] = 0x80 | (p_codepoint & 0x3f);
	}
	else if (p_codepoint < 0x010000)
	{
		p_output[x_output_count++] = 0xe0 | (p_codepoint >> 12);
		p_output[x_output_count++] = 0x80 | ((p_codepoint >> 6) & 0x3f);
		p_output[x_output_count++] = 0x80 | (p_codepoint & 0x3f);
	}
	else
	{
		p_output[x_output_count++] = 0xf0 | (p_codepoint >> 18);
		p_output[x_output_count++] = 0x80 | ((p_codepoint >> 12) & 0x3f);
		p_output[x_output_count++] = 0x80 | ((p_codepoint >> 6) & 0x3f);
		p_output[x_output_count++] = 0x80 | (p_codepoint & 0x3f);
	}
}

// Output a native char in UTF-8 encoding to the given output buffer.
static inline void OXTServerOutputNativeCharAsUTF8(uint8_t p_native_char, char *p_output, uint32_t& x_output_count)
{
	// OXT-Beyond: (what is above U+07FF was left out: on Windows and Mac a euro
	// sign, a dash, or a quotation mark that is no straight one)
	OXTServerOutputUnicodeCharAsUTF8(OXTUnicodeMapFromNative(p_native_char), p_output, x_output_count);
}

// Attempt to map a full unicode cluster to a native char, returning
// false if this can't be done.
static inline bool OXTServerOutputMapUnicodeCluster(const unichar_t *p_chars, uint32_t p_char_count, uint8_t& r_char)
{
	switch(s_text_encoding)
	{
		case kOXTSOutputTextEncodingWindows1252:
			if (OXTUnicodeMapToNative_Windows1252(p_chars, p_char_count, r_char))
				return true;
			break;
			
		case kOXTSOutputTextEncodingMacRoman:
			if (OXTUnicodeMapToNative_MacRoman(p_chars, p_char_count, r_char))
				return true;
			break;
			
		case kOXTSOutputTextEncodingISO8859_1:
			// OXT-Beyond: (this was the other way round: each character that
			// ISO 8859-1 has was a "?" or an entity, and in place of one that
			// it has not came whatever byte was here)
			if (OXTUnicodeMapToNative_ISO8859_1(p_chars, p_char_count, r_char))
				return true;
			break;
		default:
			break;
	}
	
	return false;
}

// Output a (decimal) markup character entity.
static void OXTServerOutputCharEntity(uint32_t p_codepoint, char *p_output, uint32_t& x_output_count)
{
	char t_entity[16];
	snprintf(t_entity, sizeof(t_entity), "&#%u;", p_codepoint);
	memcpy(p_output + x_output_count, t_entity, strlen(t_entity));
	x_output_count += OXTCStringLength(t_entity);
}

// Output a markup character, producing entities for special characters
// if 'is_content' is true.
static void OXTServerOutputMarkupChar(char p_char, bool p_is_content, char *p_output, uint32_t& x_output_count)
{
	if (!p_is_content)
	{
		if (p_char != 10)
			p_output[x_output_count++] = p_char;
		else
			OXTServerOutputLineEnding(p_output, x_output_count);
		
		return;
	}
	
	switch(p_char)
	{
		case 10:
			OXTServerOutputLineEnding(p_output, x_output_count);
			break;
		case '&':
			p_output[x_output_count++] = '&';
			p_output[x_output_count++] = 'a';
			p_output[x_output_count++] = 'm';
			p_output[x_output_count++] = 'p';
			p_output[x_output_count++] = ';';
			break;
		case '<':
			p_output[x_output_count++] = '&';
			p_output[x_output_count++] = 'l';
			p_output[x_output_count++] = 't';
			p_output[x_output_count++] = ';';
			break;
		case '>':
			p_output[x_output_count++] = '&';
			p_output[x_output_count++] = 'g';
			p_output[x_output_count++] = 't';
			p_output[x_output_count++] = ';';
			break;
		case '"':
			p_output[x_output_count++] = '&';
			p_output[x_output_count++] = 'q';
			p_output[x_output_count++] = 'u';
			p_output[x_output_count++] = 'o';
			p_output[x_output_count++] = 't';
			p_output[x_output_count++] = ';';
			break;
		default:
			p_output[x_output_count++] = p_char;
			break;
	}
}

// Take the chars in native encoding and map through to the output encoding,
// performing any end of line conversion as it goes.
static void OXTServerOutputNativeChars(const char *p_chars, uint32_t p_char_count)
{
	// We ensure there are two chars of 'slop' in the output buffer. This
	// is because LF can map to CR LF, and UTF-8 needs up to 3 bytes for high
	// bit chars.
	char t_output[kOXTServerOutputBufferSize + 2];
	uint32_t t_output_count;
	t_output_count = 0;

	while(p_char_count > 0)
	{
		uint8_t t_char;
		t_char = (uint8_t)*p_chars;
		p_chars += 1;
		p_char_count -= 1;
		
		if (t_char < 128 || s_text_encoding == kOXTSOutputTextEncodingNative)
		{
			if (t_char != 10)
				t_output[t_output_count++] = t_char;
			else
				OXTServerOutputLineEnding(t_output, t_output_count);
		}
		else if (s_text_encoding == kOXTSOutputTextEncodingUTF8)
			OXTServerOutputNativeCharAsUTF8(t_char, t_output, t_output_count);
		else
		{
			unichar_t t_codepoint;
			t_codepoint = OXTUnicodeMapFromNative(t_char);
			if (!OXTServerOutputMapUnicodeCluster(&t_codepoint, 1, t_char))
				t_char = '?';
			
			t_output[t_output_count++] = t_char;
		}
		
		if (t_output_count >= kOXTServerOutputBufferSize)
		{
			OXTS_write(t_output, 1, t_output_count, IO_stdout);
			t_output_count = 0;
		}
	}
	
	OXTS_write(t_output, 1, t_output_count, IO_stdout);
}

// Take the chars in native encoding and map through to the output encoding,
// mapping undefined characters to entities, and treating some characters
// specially if 'p_is_content' is true.
static void OXTServerOutputNativeMarkup(const char *p_chars, uint32_t p_char_count, bool p_is_content)
{
	// Our buffer has a certain amout of 'slop' to account for one-to-many char
	// mappings. LF can map to CR LF, UTF-8 requires 2 chars for chars 128-255 and
	// char entities can be up to 10 chars (&#xxxxxxx;)
	char t_output[kOXTServerOutputBufferSize + 9];
	uint32_t t_output_count;
	t_output_count = 0;
	while(p_char_count > 0)
	{
		uint8_t t_char;
		t_char = (uint8_t)*p_chars;
		p_chars += 1;
		p_char_count -= 1;
		
		if (t_char < 128 || s_text_encoding == kOXTSOutputTextEncodingNative)
			OXTServerOutputMarkupChar(t_char, p_is_content, t_output, t_output_count);
		else if (s_text_encoding == kOXTSOutputTextEncodingUTF8)
			OXTServerOutputNativeCharAsUTF8(t_char, t_output, t_output_count);
		else
		{
			unichar_t t_codepoint;
			t_codepoint = OXTUnicodeMapFromNative(t_char);
			if (OXTServerOutputMapUnicodeCluster(&t_codepoint, 1, t_char))
				t_output[t_output_count++] = t_char;
			else
				OXTServerOutputCharEntity(t_codepoint, t_output, t_output_count);
		}
		
		if (t_output_count >= kOXTServerOutputBufferSize)
		{
			OXTS_write(t_output, 1, t_output_count, IO_stdout);
			t_output_count = 0;
		}
	}
	
	OXTS_write(t_output, 1, t_output_count, IO_stdout);
	
}

static void OXTServerOutputAdvanceUnicodeCluster(const unichar_t *p_chars, uint32_t p_char_count, uint32_t& x_index)
{
	uint32_t t_codepoint;
	OXTUnicodeCodepointAdvance(p_chars, p_char_count, x_index);
	
	while(x_index < p_char_count)
	{
		uint4 t_old_index;
		t_old_index = x_index;
		
		t_codepoint = OXTUnicodeCodepointAdvance(p_chars, p_char_count, x_index);
		
		if (OXTUnicodeCodepointIsBase(t_codepoint))
		{
			x_index = t_old_index;
			break;
		}
	}
}

static void OXTServerOutputUnicodeChars(const unichar_t *p_chars, uint32_t p_char_count)
{
	// We ensure there is one char of 'slop' in the output buffer. This
	// is because LF can map to CR LF, and UTF-8 needs up to 4 bytes for
	// any single input character.
	char t_output[kOXTServerOutputBufferSize + 3];
	uint32_t t_output_count;
	t_output_count = 0;
	
	uint32_t t_index;
	t_index = 0;
	while(t_index < p_char_count)
	{
		if (p_chars[t_index] == 10 ||
			(p_chars[t_index] < 128 && (t_index == p_char_count - 1 || p_chars[t_index + 1] < 128)))
		{
			if (p_chars[t_index] != 10)
				t_output[t_output_count++] = (char)p_chars[t_index];
			else
				OXTServerOutputLineEnding(t_output, t_output_count);
			
			t_index += 1;
		}
		else if (s_text_encoding == kOXTSOutputTextEncodingUTF8)
		{
			uint32_t t_codepoint;
			t_codepoint = OXTUnicodeCodepointAdvance(p_chars, p_char_count, t_index);
			OXTServerOutputUnicodeCharAsUTF8(t_codepoint, t_output, t_output_count);
		}
		else
		{
			uint32_t t_start;
			t_start = t_index;
			
			OXTServerOutputAdvanceUnicodeCluster(p_chars, p_char_count, t_index);

			uint8_t t_char;
			if (!OXTServerOutputMapUnicodeCluster(p_chars + t_start, t_index - t_start, t_char))
				t_char = '?';
			
			t_output[t_output_count++] = t_char;
		}
		
		if (t_output_count >= kOXTServerOutputBufferSize)
		{
			OXTS_write(t_output, 1, t_output_count, IO_stdout);
			t_output_count = 0;
		}
	}

	OXTS_write(t_output, 1, t_output_count, IO_stdout);
}

static void OXTServerOutputUnicodeMarkup(const unichar_t *p_chars, uint32_t p_char_count, bool p_is_content)
{
	// Our buffer has a certain amout of 'slop' to account for one-to-many char
	// mappings. LF can map to CR LF, UTF-8 requires up to 4 chars and char
	// entities can be up to 10 chars (&#xxxxxxx;)
	char t_output[kOXTServerOutputBufferSize + 9];
	uint32_t t_output_count;
	t_output_count = 0;
	
	uint32_t t_index;
	t_index = 0;
	while(t_index < p_char_count)
	{
		if (p_chars[t_index] == 10 ||
			(p_is_content && (p_chars[t_index] == '&' || p_chars[t_index] == '<' || p_chars[t_index] == '>' || p_chars[t_index] == '"')) ||
			(p_chars[t_index] < 128 && (t_index == p_char_count - 1 || p_chars[t_index + 1] < 128)))
		{
			OXTServerOutputMarkupChar((char)p_chars[t_index], p_is_content, t_output, t_output_count);
			t_index += 1;
		}
		else if (s_text_encoding == kOXTSOutputTextEncodingUTF8)
		{
			uint32_t t_codepoint;
			t_codepoint = OXTUnicodeCodepointAdvance(p_chars, p_char_count, t_index);
			OXTServerOutputUnicodeCharAsUTF8(t_codepoint, t_output, t_output_count);
		}
		else
		{
			uint32_t t_start;
			t_start = t_index;
			
			OXTServerOutputAdvanceUnicodeCluster(p_chars, p_char_count, t_index);
			
			uint8_t t_char;
			if (OXTServerOutputMapUnicodeCluster(p_chars + t_start, t_index - t_start, t_char))
				t_output[t_output_count++] = t_char;
			else
			{
				// OXT-Beyond: one for each character. An emoji had one for each half,
				// which a browser shows as two characters that it doesn't know
				while(t_start < t_index)
				{
					OXTServerOutputCharEntity(OXTUnicodeCodepointAdvance(p_chars, t_index, t_start), t_output, t_output_count);
					
					// OXT-Beyond: (a letter can have more accents than there is room for.
					// That was looked at behind the whole letter only)
					if (t_output_count >= kOXTServerOutputBufferSize)
					{
						OXTS_write(t_output, 1, t_output_count, IO_stdout);
						t_output_count = 0;
					}
				}
			}
		}
		
		if (t_output_count >= kOXTServerOutputBufferSize)
		{
			OXTS_write(t_output, 1, t_output_count, IO_stdout);
			t_output_count = 0;
		}
	}
	
	OXTS_write(t_output, 1, t_output_count, IO_stdout);
}

////////////////////////////////////////////////////////////////////////////////

void OXTServerPutBinaryOutput(OXTDataRef s)
{
	// Binary data so output verbatim.
	OXTS_write((const void*) OXTDataGetBytePtr(s), 1, OXTDataGetLength(s), IO_stdout);
}

void OXTServerPutOutput(OXTStringRef s)
{
    if (OXTStringIsNative(s))
    {
        const char *t_chars;
        uindex_t t_length;
        t_chars = (const char *)OXTStringGetNativeCharPtr(s);
        t_length = OXTStringGetLength(s);
        if (s_text_encoding == kOXTSOutputTextEncodingNative && s_line_endings == kOXTSOutputLineEndingsLF)
        {
            OXTS_write(t_chars, 1, t_length, IO_stdout);
            return;
        }
	
        OXTServerOutputNativeChars(t_chars, t_length);
    }
    else
    {
        const unichar_t *t_chars;
        uindex_t t_length;
        t_chars = OXTStringGetCharPtr(s);
        t_length = OXTStringGetLength(s);
        OXTServerOutputUnicodeChars(t_chars, t_length);
    }
}

void OXTServerPutHeader(OXTStringRef s, bool p_new)
{
	// Find where the ':' is
	const char *t_loc;
	t_loc = OXTStringGetCString(s);
	uint4 t_loc_len;
	t_loc_len = OXTStringGetLength(s);
	if (!OXTU_strchr(t_loc, t_loc_len, ':', False))
		return;
	
	char *t_header;
	t_header = strdup(OXTStringGetCString(s));
	if (t_header == nullptr)
	{
		OXTNoMemoryTellScript();
		return;
	}

	// Loop through to see if we are replacing one (we replace the last)
	uint32_t i;
	if (p_new)
		i = 0;
	else
		for(i = s_header_count; i > 0; i--)
		{
			// OXT-Beyond: the whole name has to be the same. "X-Frame: 1" took the place of
			// "X-Frame-Options: DENY".
			uint32_t t_name_length = t_loc - OXTStringGetCString(s);
			if (OXTU_strncasecmp(OXTStringGetCString(s), s_headers[i - 1], t_name_length) == 0)
			{
				const char *t_end = s_headers[i - 1] + t_name_length;
				while(*t_end == ' ')
					t_end += 1;
				if (*t_end == ':')
					break;
			}
		}
	
	if (i == 0)
	{
		char **t_headers;
		t_headers = (char **)realloc(s_headers, sizeof(char *) * (s_header_count + 1));
		if (t_headers == nullptr)
		{
			free(t_header);
			OXTNoMemoryTellScript();
			return;
		}
		s_headers = t_headers;
		s_header_count += 1;
		i = s_header_count;
	}
	else
		free(s_headers[i - 1]);
	
	s_headers[i - 1] = t_header;
}

uint32_t OXTServerGetHeaderCount(void)
{
	return s_header_count;
}

const char *OXTServerGetHeader(uint32_t p_index)
{
	return s_headers[p_index];
}

void OXTServerPutContent(OXTStringRef s)
{
    if (OXTStringIsNative(s))
        OXTServerOutputNativeMarkup((const char *)OXTStringGetNativeCharPtr(s), OXTStringGetLength(s), true);
    else
        OXTServerOutputUnicodeMarkup(OXTStringGetCharPtr(s), OXTStringGetLength(s), true);
}

void OXTServerPutMarkup(OXTStringRef s)
{
    if (OXTStringIsNative(s))
        OXTServerOutputNativeMarkup((const char *)OXTStringGetNativeCharPtr(s), OXTStringGetLength(s), false);
    else
        OXTServerOutputUnicodeMarkup(OXTStringGetCharPtr(s), OXTStringGetLength(s), false);
}

////////////////////////////////////////////////////////////////////////////////

static bool OXTServerCookieTextIs(OXTStringRef p_text, const char *p_cookie_text)
{
	return OXTStringIsEmpty(p_text) ? p_cookie_text[0] == '\0' : OXTStringIsEqualToCString(p_text, p_cookie_text, kOXTCompareExact);
}

bool OXTServerSetCookie(OXTStringRef p_name, OXTStringRef p_value, uint32_t p_expires, OXTStringRef p_path, OXTStringRef p_domain, bool p_secure, bool p_http_only)
{
	bool t_success = true;
	uint32_t t_index = 0;
	
	OXTAutoStringRef t_encoded;
	if (t_success && !OXTStringIsEmpty(p_value))
		t_success = OXTU_urlencode(p_value, false, &t_encoded);
	
	if (t_success)
	{
		// try to find matching cookie (name, path, domain)
		// OXT-Beyond: one with the same name and path took the place of another
		// domain's, which was not sent then. And one without a path or a domain was
		// sent once more each time it was put, not in its last state only.
		for (; t_index < s_cookie_count; t_index++)
		{
			if (OXTServerCookieTextIs(p_name, s_cookies[t_index].name) &&
				OXTServerCookieTextIs(p_path, s_cookies[t_index].path) &&
				OXTServerCookieTextIs(p_domain, s_cookies[t_index].domain))
				break;
		}
	}
	
	// OXT-Beyond: all of it is there before the cookie is, or is another
	OXTAutoMallocPointer<char> t_name, t_value, t_cookie_path, t_cookie_domain;
	if (t_success)
	{
		t_name = strdup(OXTStringIsEmpty(p_name) ? "" : OXTStringGetCString(p_name));
		t_value = strdup(OXTStringIsEmpty(p_value) ? "" : OXTStringGetCString(*t_encoded));
		t_cookie_path = strdup(OXTStringIsEmpty(p_path) ? "" : OXTStringGetCString(p_path));
		t_cookie_domain = strdup(OXTStringIsEmpty(p_domain) ? "" : OXTStringGetCString(p_domain));
		t_success = t_name && t_value && t_cookie_path && t_cookie_domain;
		if (!t_success)
			(void)OXTErrorThrowOutOfMemory();
	}
	
	if (t_success)
	{
		if (t_index == s_cookie_count)
			t_success = OXTMemoryResizeArray(s_cookie_count + 1, s_cookies, s_cookie_count);
		else
		{
			// This one takes its place
			free(s_cookies[t_index].name);
			free(s_cookies[t_index].value);
			free(s_cookies[t_index].path);
			free(s_cookies[t_index].domain);
		}
	}
	
	if (t_success)
	{
		s_cookies[t_index].name = t_name.Release();
		s_cookies[t_index].value = t_value.Release();
		s_cookies[t_index].path = t_cookie_path.Release();
		s_cookies[t_index].domain = t_cookie_domain.Release();

		s_cookies[t_index].expires = p_expires;
		s_cookies[t_index].secure = p_secure;
		s_cookies[t_index].http_only = p_http_only;
		s_cookies[t_index].same_site = kOXTServerCookieSameSiteNone;
	}
	
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: the session cookie, which alone takes the attributes of the
// sessionCookieSecure and the sessionCookieSameSite. The cookie it has just
// set (or replaced) is the last one whose name matches.
bool OXTServerSetSessionCookie(OXTStringRef p_name, OXTStringRef p_value, uint32_t p_expires)
{
	if (!OXTServerSetCookie(p_name, p_value, p_expires, nil, nil, OXTServerGetSessionSettings() . cookie_secure, true))
		return false;
	
	for (uint32_t i = s_cookie_count; i > 0; i--)
		if (OXTStringIsEqualToCString(p_name, s_cookies[i - 1].name, kOXTCompareExact))
		{
			s_cookies[i - 1].same_site = OXTServerGetSessionSettings() . cookie_same_site;
			break;
		}
	
	return true;
}

uint32_t OXTServerGetCookieCount(void)
{
	return s_cookie_count;
}

const OXTServerCookie &OXTServerGetCookie(uint32_t p_index)
{
	return s_cookies[p_index];
}
