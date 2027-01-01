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


#include "exec.h"
#include "scriptpt.h"
#include "variable.h"
#include "scriptresult.h"
#include "param.h"
#include "external.h"
#include "handler.h"
#include "date.h"

#include "system.h"
#include "srvoutput.h"
#include "srvdebug.h"
#include "srvscript.h"
#include "srvcgi.h"

#include "srvmultipart.h"
#include "srvsession.h"

#ifndef _WINDOWS_SERVER
#include <unistd.h>
#endif

#ifdef _WINDOWS_SERVER
#define strncasecmp _strnicmp
#define strcasecmp _stricmp
#endif

////////////////////////////////////////////////////////////////////////////////

// The folder of the web server's site.
static OXTStringRef s_cgi_document_root = nil;

OXTStringRef cgi_get_document_root(void)
{
	return s_cgi_document_root;
}

// The CGI related synthetic environment variables.
static OXTVariable *s_cgi_server;
static OXTVariable *s_cgi_post;       // StringRef
static OXTVariable *s_cgi_post_raw;   // DataRef
static OXTVariable *s_cgi_post_binary;// DataRef
static OXTVariable *s_cgi_files;      // ArrayRef
static OXTVariable *s_cgi_get;        // nativised StringRef
static OXTVariable *s_cgi_get_raw;    // StringRef
static OXTVariable *s_cgi_get_binary; // DataRef
static OXTVariable *s_cgi_cookie;     // ArrayRef

static bool s_cgi_processed_post = false;

// rather than making stdin / $_POST_RAW / $_POST, $_POST_BINARY, $_FILES
// exclusive, we store the stream contents in this cache object and create a
// cache reader handle around it when reading from stdin
class OXTStreamCache;
static OXTStreamCache *s_cgi_stdin_cache;

/* Maximum number of POST variables permitted. */
enum {
	kOXTCGIMaxFormFields = (1<<10),
};

////////////////////////////////////////////////////////////////////////////////

static bool cgi_send_cookies(void);
static bool cgi_send_headers(void);

#if !defined(_LINUX_SERVER) && !defined(_MAC_SERVER)
static char *strndup(const char *s, size_t n)
{
	char *r;
	r = (char *)malloc(n + 1);
	strncpy(r, s, n);
	r[n] = '\0';
	return r;
}
#endif

////////////////////////////////////////////////////////////////////////////////

static OXTStringRef s_cgi_upload_temp_dir;
static OXTStringRef s_cgi_temp_dir;

bool OXTS_get_temporary_folder(OXTStringRef &r_temp_folder);

static OXTStringRef cgi_get_upload_temp_dir()
{
	if (!OXTStringIsEmpty(s_cgi_upload_temp_dir))
		return s_cgi_upload_temp_dir;
	
	if (!OXTStringIsEmpty(s_cgi_temp_dir))
		return s_cgi_temp_dir;

	OXTAutoStringRef t_temp_folder;
	if (OXTS_get_temporary_folder(&t_temp_folder))
		OXTValueAssign(s_cgi_temp_dir, *t_temp_folder);
	return s_cgi_temp_dir;
}

////////////////////////////////////////////////////////////////////////////////

class OXTDelegateFileHandle: public OXTSystemFileHandle
{
public:
	OXTDelegateFileHandle(IO_handle p_delegate)
	{
		m_delegate = p_delegate;
	}
	
	void Close(void)
	{
		delete this;
	}
	
	bool Read(void *p_buffer, uint32_t p_length, uint32_t& r_read)
	{
		return m_delegate -> Read(p_buffer, p_length, r_read);
	}
	
	bool Write(const void *p_buffer, uint32_t p_length)
	{
		return m_delegate -> Write(p_buffer, p_length);
	}
	
	bool Seek(int64_t p_offset, int p_dir)
	{
		return m_delegate -> Seek(p_offset, p_dir);
	}
	
	bool Truncate(void)
	{
		return m_delegate -> Truncate();
	}
	
	bool Sync(void)
	{
		return m_delegate -> Sync();
	}
	
	bool Flush(void)
	{
		return m_delegate -> Flush();
	}
	
	bool PutBack(char p_char)
	{
		return m_delegate -> PutBack(p_char);
	}
	
	int64_t Tell(void)
	{
		return m_delegate -> Tell();
	}
	
	void *GetFilePointer(void)
	{
		return m_delegate -> GetFilePointer();
	}
	
	uint64_t GetFileSize(void)
	{
		return m_delegate -> GetFileSize();
	}

    bool TakeBuffer(void*& r_buffer, size_t& r_length)
    {
        return m_delegate -> TakeBuffer(r_buffer, r_length);
    }

    bool IsExhausted(void)
    {
        return m_delegate -> IsExhausted();
    }
	
protected:
	IO_handle m_delegate;
};

class cgi_stdout: public OXTDelegateFileHandle
{
public:
	cgi_stdout(void)
		: OXTDelegateFileHandle(IO_stdout)
	{
	}
	
	void Close(void)
	{
		IO_stdout = m_delegate;
		OXTDelegateFileHandle::Close();
	}
	
	bool Write(const void *p_buffer, uint32_t p_length)
	{
		Close();

		if (!(cgi_send_cookies() && cgi_send_headers()))
			return false;
		
		return IO_stdout -> Write(p_buffer, p_length);
	}
};

////////////////////////////////////////////////////////////////////////////////

// caching object, stores stream data in memory unless larger than 64k, in which
// case, the cached stream is stored in a temporary file
class OXTStreamCache
{
public:
    OXTStreamCache(IO_handle p_source_stream);
	~OXTStreamCache();
	
    bool Read(void *p_buffer, uint32_t p_offset, uint32_t p_length, uint32_t &r_read);
    bool Ensure(uint32_t p_offset);

    // Whether a read of the stream itself has come to its end
    bool IsSourceExhausted(void) const { return m_source_stream -> IsExhausted(); }
	
private:
	bool ReadFromCache(void *p_buffer, uint32_t p_offset, uint32_t p_length, uint32_t &r_read);
	bool ReadFromStream(void *p_buffer, uint32_t p_length, uint32_t &r_read);
	bool AppendToCache(void *p_buffer, uint32_t p_length, uint32_t &r_written);
	void MoveToFile(void);
	bool PlaceFile(uint32_t p_offset, bool p_to_write);
	
	static const uint32_t m_buffer_limit = 64 * 1024;
	static const uint32_t m_min_read = 1024;
	
    IO_handle m_source_stream;
	uint32_t m_cache_length;
	void *m_cache_buffer;
	uint32_t m_cache_capacity;
	IO_handle m_cache_file;
	OXTStringRef m_cache_filename;

	// Where the file is, and what was done to it last
	uint32_t m_file_offset;
	bool m_file_written;
	// Whether it was tried to have one
	bool m_file_tried;
};

OXTStreamCache::OXTStreamCache(IO_handle p_source_stream)
{
	m_source_stream = p_source_stream;
	m_cache_length = 0;
	m_cache_buffer = NULL;
	m_cache_capacity = 0;
	m_cache_file = NULL;
	m_cache_filename = NULL;
	m_file_offset = 0;
	m_file_written = false;
	m_file_tried = false;
}

OXTStreamCache::~OXTStreamCache()
{
	if (m_cache_file)
		OXTS_close(m_cache_file);
	if (m_cache_buffer)
		OXTMemoryDeallocate(m_cache_buffer);
	OXTValueRelease(m_cache_filename);
}

bool OXTStreamCache::Read(void *p_buffer, uint32_t p_offset, uint32_t p_length, uint32_t &r_read)
{
	bool t_success = true;
	
	uint32_t t_to_read;
	t_to_read = 0;
	
	uint32_t t_read;
	t_read = 0;
	
	if (p_offset < m_cache_length)
	{
		t_to_read = OXTMin(m_cache_length - p_offset, p_length);
		t_success = ReadFromCache(p_buffer, p_offset, t_to_read, t_read);
	}
	
	r_read = t_read;
	
	if (t_success && t_read != t_to_read)
		return true;
	
	if (t_success)
	{
		t_to_read = p_length - t_read;
		t_read = 0;
		if (t_to_read > 0)
			t_success = ReadFromStream((uint8_t*)p_buffer + r_read, t_to_read, t_read);
		
		r_read += t_read;
	}
	
	return t_success;
}

bool OXTStreamCache::ReadFromCache(void *p_buffer, uint32_t p_offset, uint32_t p_length, uint32_t &r_read)
{
	if (m_cache_buffer != NULL)
	{
		r_read = OXTMin(p_length, m_cache_length - p_offset);
		OXTMemoryCopy(p_buffer, (uint8_t*)m_cache_buffer + p_offset, r_read);
		return true;
	}
	else if (m_cache_file != NULL)
	{
		bool t_success = true;
		
		
		t_success = PlaceFile(p_offset, false);
		if (t_success)
			t_success = (IO_ERROR != OXTS_readall(p_buffer, p_length, m_cache_file, p_length));
		
		if (t_success)
		{
			r_read = p_length;
			m_file_offset = p_offset + p_length;
		}
		
		return t_success;
	}
	
	r_read = 0;
	return true;
}

bool OXTStreamCache::ReadFromStream(void *p_buffer, uint32_t p_length, uint32_t &r_read)
{
	bool t_success = true;
	
	t_success = m_source_stream->Read(p_buffer, p_length, r_read);
	
	uint32_t t_written = 0;
	
	if (t_success)
		t_success = AppendToCache(p_buffer, r_read, t_written);
	
	if (t_success)
		t_success = t_written == r_read;
	
	return t_success;
}

bool OXTStreamCache::AppendToCache(void *p_buffer, uint32_t p_length, uint32_t &r_written)
{
    bool t_success = true;
	
	if (p_length > UINT32_MAX - m_cache_length)
		return false;

	if (m_cache_length + p_length > m_buffer_limit && !m_file_tried)
	{
		m_file_tried = true;
		MoveToFile();
	}

	if (m_cache_file != NULL)
	{
		t_success = PlaceFile(m_cache_length, true) && IO_NORMAL == OXTS_write(p_buffer, 1, p_length, m_cache_file);
		if (t_success)
			m_file_offset += p_length;
	}
	else
	{
		if (m_cache_length + p_length > m_cache_capacity)
		{
			uint32_t t_capacity;
			t_capacity = OXTMax(m_cache_length + p_length, m_cache_capacity > UINT32_MAX / 2 ? UINT32_MAX : OXTMax(m_cache_capacity * 2, m_buffer_limit));
			t_success = OXTMemoryReallocate(m_cache_buffer, t_capacity, m_cache_buffer);
			if (t_success)
				m_cache_capacity = t_capacity;
		}
		if (t_success)
			OXTMemoryCopy((uint8_t*)m_cache_buffer + m_cache_length, p_buffer, p_length);
	}

	if (t_success)
	{
		m_cache_length += p_length;
		r_written = p_length;
	}

	return t_success;
}

// OXT-Beyond: what is in the buffer goes to a file. When that can not be, as in a folder
// that is not there or on a disk that is full, the buffer grows instead: the engine ended
// then.
void OXTStreamCache::MoveToFile(void)
{
	if (!OXTMultiPartCreateTempFile(cgi_get_upload_temp_dir(), m_cache_file, m_cache_filename))
	{
		m_cache_file = NULL;
		return;
	}

	if (m_cache_buffer != NULL && OXTS_write(m_cache_buffer, 1, m_cache_length, m_cache_file) != IO_NORMAL)
	{
		OXTS_close(m_cache_file);
		m_cache_file = NULL;
		return;
	}

	OXTMemoryDeallocate(m_cache_buffer);
	m_cache_buffer = NULL;
	m_cache_capacity = 0;
	m_file_offset = m_cache_length;
	m_file_written = true;
}

// OXT-Beyond: a file is placed anew only when it is elsewhere, or between a read and a
// write: a form is read byte by byte.
bool OXTStreamCache::PlaceFile(uint32_t p_offset, bool p_to_write)
{
	if (m_file_offset == p_offset && m_file_written == p_to_write)
		return true;
	if (OXTS_seek_set(m_cache_file, p_offset) != IO_NORMAL)
		return false;
	m_file_offset = p_offset;
	m_file_written = p_to_write;
	return true;
}

bool OXTStreamCache::Ensure(uint32_t p_offset)
{
	if (p_offset <= m_cache_length)
		return true;
	
	bool t_success = true;
	
	void *t_buffer;
	
	t_success = OXTMemoryAllocate(m_buffer_limit, t_buffer);
	
	while (t_success && p_offset > m_cache_length)
	{
		uint32_t t_to_read;
		uint32_t t_read;
		
		t_to_read = OXTMin(p_offset - m_cache_length, m_buffer_limit);
		t_success = Read(t_buffer, m_cache_length, t_to_read, t_read) && (t_read == t_to_read);
	}
	
	OXTMemoryDeallocate(t_buffer);
	
	return t_success;
}

////////

// file handle class which reads from a cache
class OXTCacheHandle: public OXTSystemFileHandle
{
public:
	OXTCacheHandle(OXTStreamCache *p_cache)
	{
		m_cache = p_cache;
		m_offset = 0;
		m_is_exhausted = false;
	}
	
	bool Read(void *p_buffer, uint32_t p_length, uint32_t &r_read)
	{
		bool t_success = true;
		
		t_success = m_cache->Read(p_buffer, m_offset, p_length, r_read);
		m_offset += r_read;
		m_is_exhausted = r_read < p_length && m_cache->IsSourceExhausted();
		
		return t_success;
	}
	
	bool Write(const void *p_buffer, uint32_t p_length)
	{
		return false;
	}
	
	bool Seek(int64_t p_offset, int p_direction)
	{
		bool t_success = true;
		
		// don't allow seek from end
		if (p_direction < 0)
			t_success = false;
		
		int64_t t_offset = 0;
		
		if (t_success)
			t_success = m_cache->Ensure(t_offset);
		
		if (t_success)
			m_offset = t_offset;
		
		return t_success;
	}
	
	void Close(void)
	{
		delete this;
	}
	
	
	bool Truncate()
	{
		return false;
	}
	
	bool Sync()
	{
		return true;
	}
	
	bool Flush()
	{
		return true;
	}
	
	bool PutBack(char)
	{
		if (m_offset > 1)
		{
			m_offset -= 1;
			return true;
		}
		else
			return false;
	}
	
	int64_t Tell()
	{
		return m_offset;
	}
	
	void* GetFilePointer()
	{
		return NULL;
	}
	
	uint64_t GetFileSize()
	{
		return 0;
    }

    // Returns true if an attempt has been made to read past the end of the
    // stream.
    // OXT-Beyond: this said "no" always. A read at the end fails on Linux and
    // Windows, which was enough there. On macOS it gives nothing and succeeds,
    // so a page that read stdin until eof, or $_POST of a form that broke off,
    // waited for ever.
    virtual bool IsExhausted(void)
    {
        return m_is_exhausted;
    }

    virtual bool TakeBuffer(void*& r_buffer, size_t& r_length)
    {
        return false;
    }

private:
	
	OXTStreamCache *m_cache;
	uint32_t m_offset;
	bool m_is_exhausted;
};

////////////////////////////////////////////////////////////////////////////////

static int convxdigit(char c)
{
	c = OXTS_tolower(c);
	if (isdigit(c))
		return c - '0';
	return 10 + (c - 'a');
}

static uindex_t strchr_limit(OXTDataRef p_data, char_t p_char, uindex_t p_index)
{
    uindex_t t_found_index = p_index;
    while (t_found_index < OXTDataGetLength(p_data) && OXTDataGetByteAtIndex(p_data, t_found_index) != p_char)
        ++t_found_index;

    return t_found_index;
}

// OXT-Beyond: whether the byte at p_index of p_data is p_byte, where an index
// at or past the data's end is no byte at all. cgi_unescape_url asks about the
// bytes at its own count less one and less two, and that count is not the
// data's length (see below): an index it gave could name a byte past the end,
// or, below zero, wrap round to about four billion. OXTDataGetByteAtIndex
// checks nothing, so the first read memory past the decoded bytes and the
// second ended the page ("?a=ab%zzz" made the engine exit on signal 11).
static bool cgi_data_byte_is(OXTDataRef p_data, uindex_t p_index, byte_t p_byte)
{
	return p_index < OXTDataGetLength(p_data) && OXTDataGetByteAtIndex(p_data, p_index) == p_byte;
}

static void cgi_unescape_url(OXTDataRef p_url, OXTRange p_url_range, OXTDataRef &r_unescaped_url)
{
    uindex_t t_index;
    uindex_t t_last_index;
    uindex_t t_unescaped_length;
    t_last_index = p_url_range . offset + p_url_range . length;
    t_index = p_url_range . offset;
    t_unescaped_length = 0;

    OXTAutoDataRef t_unescaped_url;
    const byte_t *t_url_string;

    t_url_string = OXTDataGetBytePtr(p_url);
    
    // SN-2014-09-04: [[ Bug 13340 ]] Creating a mutable data with an initial capacity increases the byte_count
    //  and any appending goes after those unitialised, original bytes.
    /* UNCHECKED */ OXTDataCreateMutable(0, &t_unescaped_url);

    while (t_index < t_last_index)
    {
        if (t_url_string[t_index] == '+')
        {
            OXTDataAppendByte(*t_unescaped_url, ' ');
            t_unescaped_length++;
            t_index++;
        }
        else if (t_url_string[t_index] == '%')
        {
            if (t_last_index - t_index < 3)
                break;

            if (OXTUnicodeIsHexDigit(t_url_string[t_index + 1]) && OXTUnicodeIsHexDigit(t_url_string[t_index + 2]))
            {
                OXTDataAppendByte(*t_unescaped_url, (convxdigit(t_url_string[t_index + 1]) << 4) | (convxdigit(t_url_string[t_index + 2])));
                t_unescaped_length++;
            }

            t_index += 3;

            // OXT-Beyond: t_unescaped_length counts the bytes a "+" or a "%xx"
            //   made, not the bytes copied as they were, and is not lowered
            //   when a CR is removed, so it is not the data's length and these
            //   two bytes are not always the last two. What a request decodes
            //   to has always followed from that (an encoded CR LF mostly keeps
            //   its CR), and server scripts rely on it, so the count is left as
            //   it was. Only an index past the data's end changes: it matches
            //   nothing, where it used to read past the bytes or crash.
            if (OXTDataGetLength(*t_unescaped_url) >= 2
                    && cgi_data_byte_is(*t_unescaped_url, t_unescaped_length - 1, 10)
                    && cgi_data_byte_is(*t_unescaped_url, t_unescaped_length - 2, 13))
                OXTDataRemove(*t_unescaped_url, OXTRangeMake(t_unescaped_length - 2, 1));

        }
        else
            OXTDataAppendByte(*t_unescaped_url, t_url_string[t_index++]);
    }

    /* UNCHECKED */ OXTDataCopy(*t_unescaped_url, r_unescaped_url);
}

static void cgi_fetch_valueref_for_key(OXTVariable *p_variable, OXTNameRef p_key, OXTValueRef &r_var_value)
{
    r_var_value = p_variable->getvalueref({&p_key, 1}, false);
}

/*
 * SN-2015-09-21: [[ Bug 15946 ]] Ensure that the variables are parsed correctly
 *
 * p_raw_key is a sequence of keys and values passed by stdin to the CGI script.
 * The value contained can be located in a variable or in an array, in the form
 *    array[subkey1][][subkey2]=value
 *
 * We need to parse that sequence of keys in an array of OXTNameRef, that
 * OXTArrayStoreValue will understand.
 * Some of the keys can be unnamed ('[]' is then used), and we translate them
 * into a numerical sequence.
 *
 * The input
 *      array[]=value1
 * will output the array
 *      array[1]=value1
 */
static bool cgi_store_control_value(OXTVariable *p_variable, OXTNameRef p_raw_key, OXTValueRef p_value)
{
    OXTStringRef t_raw_key_str;
    t_raw_key_str = OXTNameGetString(p_raw_key);

    uindex_t t_key_end;

    // Use the full key if there is no subkey
    if (!OXTStringFirstIndexOfChar(t_raw_key_str, '[', 0, kOXTStringOptionCompareExact, t_key_end))
    {
        return p_variable -> setvalueref({&p_raw_key, 1}, false, p_value);
    }

    // Store the key path.
    OXTAutoNameRefArray t_path;
    OXTValueRef t_fetched_value;

    // We get the value for the first key.
    OXTAutoStringRef t_key_str;
    OXTNewAutoNameRef t_key;

    // We fetch the initial key
    if (!OXTStringCopySubstring(t_raw_key_str, OXTRangeMake(0, t_key_end), &t_key_str)
            || !OXTNameCreate(*t_key_str, &t_key)
            || !t_path . Push(*t_key))
        return false;

    t_fetched_value = p_variable -> getvalueref(t_path.Span(), false);

    uindex_t t_subkey_start, t_subkey_end;

    // Initialise t_subkey_end to find the first subkey after the initial key
    t_subkey_end = t_key_end;

    while (OXTStringFirstIndexOfChar(t_raw_key_str, '[', t_subkey_end, kOXTStringOptionCompareExact, t_subkey_start))
    {
        // Fetch the value at the current path.
        t_fetched_value = p_variable -> getvalueref(t_path.Span(), false);

        // The subkey starts after the '['
        t_subkey_start++;

        if (!OXTStringFirstIndexOfChar(t_raw_key_str, ']', t_subkey_start, kOXTStringOptionCompareExact, t_subkey_end))
            return false;

        OXTAutoStringRef t_subkey_str;
        OXTNewAutoNameRef t_subkey;
        // We create the subkeys as needed (unnamed keys are translated to
        //  indices).
        if (t_subkey_end == t_subkey_start)
        {
            // Subkey with no name: we must use an index
            uindex_t t_index;

            // getvalueref returns kOXTEmptyString if the key path does not lead to
            //  an existing value.
            if (t_fetched_value == kOXTEmptyString
                    || !OXTValueIsArray(t_fetched_value))
            {
                // Not an array: we put the value at the index 1
                t_index = 1;
            }
            else if (OXTArrayIsSequence((OXTArrayRef)t_fetched_value))
            {
                // Sequence: we put after the last element
                t_index = OXTArrayGetCount((OXTArrayRef)t_fetched_value) + 1;
            }
            else
            {
                // We get the first index available in the fetched array
                OXTValueRef t_indexed_value;
                for (t_index = 1; OXTArrayFetchValueAtIndex((OXTArrayRef)t_fetched_value, t_index, t_indexed_value); ++t_index)
                    ;
            }

            if (!OXTStringFormat(&t_subkey_str, "%u", t_index))
                return false;
        }
        else
        {
            // We have a named key, we just add the name to the path.
            if (!OXTStringCopySubstring(t_raw_key_str, OXTRangeMakeMinMax(t_subkey_start, t_subkey_end), &t_subkey_str))
                return false;
        }

        // Create a name from the subkey string, and append it to the path
        if (!OXTNameCreate(*t_subkey_str, &t_subkey)
                || !t_path . Push(*t_subkey))
            return false;
    }

    // Store the value at the built key path - setvalueref will take care of
    //  creating subarrays if needed.
    return p_variable -> setvalueref(t_path.Span(), false, p_value);
}


static bool OXTConvertNativeFromUTF16(const uint16_t *p_chars, uint32_t p_char_count, uint8_t*& r_output, uint32_t& r_output_length);
static bool OXTConvertNativeFromWindows1252(const uint8_t *p_chars, uint32_t p_char_count, uint8_t*& r_output, uint32_t& r_output_length);
static bool OXTConvertNativeFromMacRoman(const uint8_t *p_chars, uint32_t p_char_count, uint8_t*& r_output, uint32_t& r_output_length);
static bool OXTConvertNativeFromISO8859_1(const uint8_t *p_chars, uint32_t p_char_count, uint8_t*& r_output, uint32_t& r_output_length);

static bool cgi_native_from_encoding(OXTSOutputTextEncoding p_encoding, OXTDataRef p_text, OXTStringRef &r_native_text)
{
    OXTStringEncoding t_encoding;

	if (kOXTSOutputTextEncodingNative == p_encoding)
		t_encoding = kOXTStringEncodingNative;
	else
	{
		switch(p_encoding)
		{
			case kOXTSOutputTextEncodingUTF8:
				t_encoding = kOXTStringEncodingUTF8;
				break;
			case kOXTSOutputTextEncodingWindows1252:
				t_encoding = kOXTStringEncodingWindows1252;
				break;
			case kOXTSOutputTextEncodingISO8859_1:
				t_encoding = kOXTStringEncodingISO8859_1;
				break;
			case kOXTSOutputTextEncodingMacRoman:
				t_encoding = kOXTStringEncodingMacRoman;
				break;
		}
	}
	
    if (OXTStringDecode(p_text, t_encoding, false, r_native_text))
    {
        OXTStringNativize(r_native_text);
        return true;
    }
    else
        return false;
}

static void cgi_store_data_urlencoded(OXTVariable *p_variable, OXTDataRef p_data, bool p_native_encoding, char p_delimiter, bool p_remove_whitespace, uint32_t p_max_values)
{
    uindex_t t_length;
    uindex_t t_encoded_index;
	uindex_t t_num_values;
    t_encoded_index = 0;
    t_length = OXTDataGetLength(p_data);
	t_num_values = 0;

    while(t_encoded_index < t_length)
    {
        uindex_t t_delimiter_index;

		if (p_max_values > 0 && t_num_values >= p_max_values) break;

        // OXT-Beyond: both whitespace loops stay inside the data. They
        // read the byte one past its end (OXTDataGetByteAtIndex does not
        // check the index): a cookie header ending in "; " read on past
        // its end, and the value of the last cookie, whose end is the
        // data's end, lost its last character whenever the byte past the
        // end happened to be a space. So the session id of a request whose
        // only cookie was LCSESSION came to the session code one character
        // short now and then, the session was not found, and a new one was
        // made with that id (the Windows server check, 8 Nov 2026: "second
        // request sees the first", a 31-character LCSESSION). Inside the
        // data nothing changes: the trailing loop starts at the delimiter,
        // never a space, so it trims nothing there, as before
        if (p_remove_whitespace)
            while (t_encoded_index < t_length &&
                   OXTDataGetByteAtIndex(p_data, t_encoded_index) == ' ')
                t_encoded_index++;

        t_delimiter_index = strchr_limit(p_data, p_delimiter, t_encoded_index);
		
        // OXT-Beyond: nothing between two delimiters is no field
        if (t_encoded_index == t_delimiter_index)
        {
            t_encoded_index = t_delimiter_index + 1;
            continue;
        }

        // OXT-Beyond: a name without "=" ends at the delimiter. It went on to the "="
        // of the next one, so "?print&page=2" had no "page", but a field
        // named "print&page".
        uindex_t t_encoded_key_end;
        t_encoded_key_end = OXTMin(strchr_limit(p_data, '=', t_encoded_index), t_delimiter_index);

        uindex_t t_encoded_value_index;
        if (t_encoded_key_end != t_delimiter_index)
            t_encoded_value_index = t_encoded_key_end + 1;
		else
            t_encoded_value_index = t_encoded_key_end;

        OXTAutoDataRef t_key;
        OXTNewAutoNameRef t_key_as_name;
        OXTAutoStringRef t_key_as_string;
        cgi_unescape_url(p_data, OXTRangeMakeMinMax(t_encoded_index, t_encoded_key_end), &t_key);

        // The key should be native
        /* UNCHECKED */ OXTStringCreateWithNativeChars((char_t*)OXTDataGetBytePtr(*t_key), OXTDataGetLength(*t_key), &t_key_as_string);
        /* UNCHECKED */ OXTNameCreate(*t_key_as_string, &t_key_as_name);

        uindex_t t_encoded_value_end;
        t_encoded_value_end = t_delimiter_index;
		
		if (p_remove_whitespace)
            while (t_encoded_value_end > t_encoded_value_index && t_encoded_value_end < t_length &&
                   OXTDataGetByteAtIndex(p_data, t_encoded_value_end) == ' ')
				t_encoded_value_end--;
		
        OXTAutoDataRef t_value;
        cgi_unescape_url(p_data, OXTRangeMakeMinMax(t_encoded_value_index, t_encoded_value_end), &t_value);

		// MM-2011-07-13: Added p_native_encoding flag that specifies if the text should 
		//   be converted from the outputTextEncoding to the native character set.
        // IM-2011-07-13 convert from the outputTextEncoding to native

        if (!p_native_encoding)
        {
            // We need to store the value as it comes: DataRef
            cgi_store_control_value(p_variable, *t_key_as_name, (OXTValueRef)*t_value);
        }
		else
        {
            OXTAutoStringRef t_native_text;
            if (cgi_native_from_encoding(OXTS_get_outputtextencoding(), *t_value, &t_native_text))
                cgi_store_control_value(p_variable, *t_key_as_name, (OXTValueRef)*t_native_text);
        }

        t_encoded_index = t_delimiter_index + 1;
		++t_num_values;
    }
}

static void cgi_store_cookie_urlencoded(OXTVariable *p_variable, OXTDataRef p_data, bool p_native)
{
    cgi_store_data_urlencoded(p_variable, p_data, p_native, ';', true, 0);
}

static void cgi_store_form_urlencoded(OXTVariable *p_variable, OXTDataRef p_data, bool p_native)
{
    cgi_store_data_urlencoded(p_variable, p_data, p_native, '&', false,
							  kOXTCGIMaxFormFields);
}


static void cgi_fix_path_variables()
{
    char *t_path;

	OXTStringRef env;
    env = nil;
    t_path = nil;
    
    // SN-2014-07-29: [[ Bug 12865 ]] When a LiveCode CGI script has a .cgi extension and has
    //  the appropriate shebang pointing to the LiveCode server, PATH_TRANSLATED is not set by Apache.
    //  The current file (stored in SCRIPT_FILENAME) is the one containing the script.
	if (OXTS_getenv(OXTSTR("PATH_TRANSLATED"), env))
		t_path = strdup(OXTStringGetCString(env));
    else if (OXTS_getenv(OXTSTR("SCRIPT_FILENAME"), env))
        t_path = strdup(OXTStringGetCString(env));

    // SN-2015-02-11: [[ Bug 14457 ]] We want to split PATH_TRANSLATED
    //  between what is the real filename (into PATH_TRANSLATED)
    //  and what was appended to the URI (into PATH_INFO)
    OXTStringRef t_path_string;
    OXTStringRef t_path_info;
             
    if (t_path != nil)
    {
#ifdef _WINDOWS_SERVER
		for(uint32_t i = 0; t_path[i] != '\0'; i++)
			if (t_path[i] == '\\')
				t_path[i] = '/';
#endif

        // SN-2015-02-12: [[ Bug 14457 ]] We use a mutable string for
        //  the path info, as we will need to prepend each segment we
        //  cut off of the TRANSLATED_PATH.
        // Initialise path_string and path_info
        OXTAutoStringRef t_mutable_path_info;
        /* UNCHECKED */ OXTStringCreateWithCString(t_path, t_path_string);
        OXTStringCreateMutable(0, &t_mutable_path_info);
        
        // SN-2015-02-12: [[ Bug 14457 ]] As long as the path does not lead
        //  to an existing file, we cut it at the last path separator.
        //
        while (!OXTS_exists(t_path_string, True))
        {
            uindex_t t_offset;
            OXTAutoStringRef t_new_path;
            OXTAutoStringRef t_new_path_info;

            // SN-2015-02-11: [[ Bug 14457 ]] If we cannot find any slash, we are done.
            if (!OXTStringLastIndexOfChar(t_path_string, '/', UINDEX_MAX, kOXTStringOptionCompareExact, t_offset))
                break;

            // We take split from the last separator (which must be
            // included in the tail).
            if (!OXTStringCopySubstring(t_path_string, OXTRangeMake(0, t_offset), &t_new_path)
                    || !OXTStringCopySubstring(t_path_string, OXTRangeMake(t_offset, UINDEX_MAX), &t_new_path_info))
                break;

            // SN-2015-02-11: [[ Bug 14457 ]] Update path and path_info
            OXTValueAssign(t_path_string, *t_new_path);
           /* UNCHECKED */ OXTStringPrepend(*t_mutable_path_info, *t_new_path_info);
        }

        // SN-2015-02-12: [[ Bug 14457 ]] We get the constructed path info
        /* UNCHECKED */ OXTStringCopy(*t_mutable_path_info, t_path_info);
    }
    else
    {
        // SN-2015-02-11: [[ Bug 14457 ]] Initialise the values to empty
        //  if we failed to get the path
        t_path_string = OXTValueRetain(kOXTEmptyString);
        t_path_info = OXTValueRetain(kOXTEmptyString);
    }

    OXTS_setenv(OXTSTR("PATH_TRANSLATED"), t_path_string);
    OXTS_setenv(OXTSTR("PATH_INFO"), t_path_info);

    OXTValueRelease(t_path_string);
    OXTValueRelease(t_path_info);
	free(t_path);
}

// OXT-Beyond: the bytes of a query or of cookies, which are then taken apart.
// A character that is not native and was not escaped (a Polish or Chinese one,
// from a program that does not do that) is its bytes in UTF-8, as the escaped
// one is. The whole text was in UTF-16 then, which garbled every name and
// value: a page lost its session to such a cookie.
static bool cgi_copy_bytes(OXTStringRef p_text, OXTDataRef& r_bytes)
{
    return OXTStringEncode(p_text, OXTStringIsNative(p_text) ? kOXTStringEncodingNative : kOXTStringEncodingUTF8, false, r_bytes);
}

static bool cgi_compute_get_var(void *p_context, OXTVariable *p_var)
{
	OXTAutoStringRef t_query_string;

	if (OXTS_getenv(OXTSTR("QUERY_STRING"), &t_query_string))
    {
        OXTAutoDataRef t_query_data;
        /* UNCHECKED */ cgi_copy_bytes(*t_query_string, &t_query_data);

        cgi_store_form_urlencoded(s_cgi_get, *t_query_data, true);
	}
	else
	{
		// Set the $_GET variable to the empty array
		s_cgi_get->setvalueref(kOXTEmptyArray);
	}

    return true;
}

// MM-2011-07-13: Added new deferred variable $_GET_RAW.
//   $_GET_RAW is just a copy of the QUERY_STRING.
static bool cgi_compute_get_raw_var(void *p_context, OXTVariable *p_var)
{
	OXTAutoStringRef t_query_string;
	
	if (OXTS_getenv(OXTSTR("QUERY_STRING"), &t_query_string))
	{
        s_cgi_get_raw -> setvalueref(*t_query_string);
    }
    return true;
}

// MM-2011-07-13: Added new deferred variable $_GET_BINARY.
//   $_GET_BINARY is just the binary get data not encoded in the native charset.
static bool cgi_compute_get_binary_var(void *p_context, OXTVariable *p_var)
{
	OXTAutoStringRef t_query_string;	
	
	if (OXTS_getenv(OXTSTR("QUERY_STRING"), &t_query_string))
    {
        OXTAutoDataRef t_query_data;
        /* UNCHECKED */ cgi_copy_bytes(*t_query_string, &t_query_data);

        cgi_store_form_urlencoded(s_cgi_get_binary, *t_query_data, true);
	}
	else
	{
		// Set the $_GET_BINARY variable to the empty array
		s_cgi_get_binary->setvalueref(kOXTEmptyArray);
	}
    return true;
}

// $_POST_RAW contains the entire post message and is read from stdin on access
static bool cgi_compute_post_raw_var(void *p_context, OXTVariable *p_var)
{
	OXTCacheHandle *t_stdin = new (nothrow) OXTCacheHandle(s_cgi_stdin_cache);
	
	bool t_success = true;

	OXTAutoStringRef t_content_length;
	
	if (OXTS_getenv(OXTSTR("CONTENT_LENGTH"), &t_content_length))
	{
		uint32_t t_length;
		t_length = atoi(OXTStringGetCString(*t_content_length));
		
		uint32_t t_read = 0;
		uint32_t t_offset = 0;
		
		char *t_data;
		t_data = new (nothrow) char[t_length];
		// OXT-Beyond: each read goes on from where the last one ended. A
		// read put its bytes at the start, over those before, so that a
		// body that came in more than one read was spoiled: on Windows a
		// read of a pipe gives what has come so far, and IIS gave a body
		// over 48 KB in two (the body was "not a call"). On Linux and
		// macOS one read waits for the whole body, as before. A read that
		// finds nothing yet waits a moment before the next; the end of
		// the input ends the loop.
		// A length there is no memory for (a negative one is four billion) is no
		// body either.
		while (t_data != nil && t_offset < t_length && t_stdin->Read(t_data + t_offset, t_length - t_offset, t_read))
		{
			/* read until length satisfied */
			t_offset += t_read;
			if (t_stdin->IsExhausted())
				break;
			if (t_read == 0)
				OXTS_sleep(0.001);
		}
		t_success = t_length == t_offset;

		// Store the raw POST data
		if (t_success)
        {
            OXTAutoDataRef t_valueref_data;
            OXTDataCreateWithBytes((byte_t*)t_data, t_length, &t_valueref_data);
            s_cgi_post_raw -> setvalueref(*t_valueref_data);
        }
		
		delete[] t_data;
	}
	
	delete t_stdin;

    return t_success;
}

static bool cgi_store_form_multipart(IO_handle p_stream);

// IM-2011-08-05: Reorganization of post variables, now generating all at the same time
static bool cgi_compute_post_variables()
{
    bool t_success = true;
	
	if (s_cgi_processed_post)
        return true;
	
	s_cgi_processed_post = true;
	
	OXTAutoStringRef t_content_type;

	bool gotenv = OXTS_getenv(OXTSTR("CONTENT_TYPE"), &t_content_type);
    if (gotenv
            && (OXTStringIsEqualToCString(*t_content_type, "application/x-www-form-urlencoded", kOXTCompareCaseless)
                || OXTStringBeginsWithCString(*t_content_type, (const char_t*)"application/x-www-form-urlencoded;", kOXTCompareCaseless)))
	{
		// TODO: currently we assume that urlencoded form data is small enough to fit into memory,
		// so we fetch the contents from $_POST_RAW (which automatically reads the data from stdin).
		// in the future we should read from stdin to avoid duplicating large amounts of data
        OXTExecContext ctxt;
        OXTExecValue t_value;
        OXTVarref *t_raw_ref;
        t_raw_ref = s_cgi_post_raw->newvarref();

        t_raw_ref->eval_ctxt(ctxt, t_value);

        if (!ctxt . HasError())
        {
            OXTAutoValueRef t_value_ref;
            OXTAutoDataRef t_data;

            OXTExecTypeConvertToValueRefAndReleaseAlways(ctxt, t_value . type, &t_value, &t_value_ref);

            t_success = ctxt . ConvertToData(*t_value_ref, &t_data);

            if (t_success)
            {
                cgi_store_form_urlencoded(s_cgi_post_binary, *t_data, false);
                cgi_store_form_urlencoded(s_cgi_post, *t_data, true);
            }
		}
        else
            t_success = false;

		delete t_raw_ref;
	}
	else if (gotenv && OXTStringBeginsWithCString(*t_content_type, (const char_t *)"multipart/form-data;", kOXTStringOptionCompareCaseless))
    {
		OXTCacheHandle *t_stdin = new (nothrow) OXTCacheHandle(s_cgi_stdin_cache);
        IO_handle t_stdin_handle = t_stdin;
		
        cgi_store_form_multipart(t_stdin_handle);
		OXTS_close(t_stdin_handle);
	}
	else
	{
		// Set the $_POST and $_POST_BINARY variables to empty arrays
		s_cgi_post->setvalueref(kOXTEmptyArray);
		s_cgi_post_binary->setvalueref(kOXTEmptyArray);
	}
    return t_success;
}

static bool cgi_compute_post_binary_var(void *p_context, OXTVariable *p_var)
{
	return cgi_compute_post_variables();
}

static bool cgi_compute_post_var(void *p_context, OXTVariable *p_var)
{
	return cgi_compute_post_variables();
}

static bool cgi_compute_files_var(void *p_context, OXTVariable *p_var)
{
	return cgi_compute_post_variables();
}

////////////////////////////////////////////////////////////////////////////////

// processing of multipart/form-data type post data

// from srvmultipart.cpp:
bool OXTMultiPartParseHeaderParams(const char *p_params, char **&r_names, char **&r_values, uint32_t &r_param_count);

static bool cgi_multipart_get_boundary(char *&r_boundary)
{
	bool t_success = true;

	OXTAutoStringRef t_content_type;
	
	OXTS_getenv(OXTSTR("CONTENT_TYPE"), &t_content_type);
	
	uint32_t t_index = 0;
	
	char **t_names = NULL;
	char **t_values = NULL;
	uint32_t t_param_count = 0;
	
	t_success = OXTStringFirstIndexOfChar(*t_content_type, ';', 0, kOXTStringOptionCompareExact, t_index);

	if (t_success)
		t_success = OXTMultiPartParseHeaderParams(OXTStringGetCString(*t_content_type) + t_index + 1, t_names, t_values, t_param_count);

	r_boundary = NULL;
	
	if (t_success)
	{
		for (uint32_t i = 0; i < t_param_count; i++)
		{
			if (OXTCStringEqualCaseless(t_names[i], "boundary") && OXTCStringLength(t_values[i]) > 0)
			{
				r_boundary = t_values[i];
				t_values[i] = NULL;
				break;
			}
		}
	}
	
	if (t_success)
		t_success = r_boundary != NULL;
	
	for (uint32_t i = 0; i < t_param_count; i++)
	{
		OXTCStringFree(t_names[i]);
		OXTCStringFree(t_values[i]);
	}
	OXTMemoryDeleteArray(t_names);
	OXTMemoryDeleteArray(t_values);

	return t_success;
}

typedef enum
{
	kOXTDispositionUnknown,
	kOXTDispositionFormData,
	kOXTDispositionFile,
} cgi_multipart_disposition_t;

typedef struct
{
	cgi_multipart_disposition_t disposition;
    OXTNameRef name;
    OXTStringRef type;

    OXTStringRef file_name;
    OXTStringRef temp_name;
	IO_handle file_handle;
	uint32_t file_size;
	OXTMultiPartFileStatus file_status;

    OXTStringRef boundary;
	
	// Storage for the data as it is being read
	OXTDataRef data;
	
	// Arrays used to implement the $_POST and $_POST_BINARY variables
    OXTArrayRef post_variable;
    OXTArrayRef post_binary_variable;

} cgi_multipart_context_t;

static void cgi_dispose_multipart_context(cgi_multipart_context_t *p_context)
{
    OXTValueRelease(p_context->name);
	p_context->name = nil;
    OXTValueRelease(p_context->file_name);
	p_context->file_name = nil;
    OXTValueRelease(p_context->type);
	p_context->type = nil;
    OXTValueRelease(p_context->boundary);
	p_context->boundary = nil;
    OXTValueRelease(p_context->temp_name);
	p_context->temp_name = nil;

	if (p_context->file_handle != NULL)
		OXTS_close(p_context->file_handle);
	p_context->file_handle = nil;

	OXTValueRelease(p_context->data);
	p_context->data = nil;
	
	p_context->disposition = kOXTDispositionUnknown;
	p_context->file_size = 0;
	p_context->file_status = kOXTFileStatusOK;
	
	// Note that the post_variable and post_binary_variable members are
	// maintained - these don't change between parts and shouldn't be reset.
}

static bool cgi_context_is_form_data(cgi_multipart_context_t *p_context)
{
	return p_context->disposition == kOXTDispositionFormData && p_context->file_name == NULL;
}

static bool cgi_context_is_file(cgi_multipart_context_t *p_context)
{
	return (p_context->disposition == kOXTDispositionFile || p_context->disposition == kOXTDispositionFormData) && p_context->file_name != NULL;
}

static bool cgi_multipart_header_callback(void *p_context, OXTMultiPartHeader *p_header)
{
	bool t_success = true;

	cgi_multipart_context_t *t_context = (cgi_multipart_context_t*)p_context;
	
	if (p_header != NULL)
	{
        if (OXTCStringEqualCaseless(p_header->name, "Content-Disposition"))
		{
			if (OXTCStringEqualCaseless(p_header->value, "form-data"))
				t_context->disposition = kOXTDispositionFormData;
			else if (OXTCStringEqualCaseless(p_header->value, "file"))
				t_context->disposition = kOXTDispositionFile;
			else
				t_context->disposition = kOXTDispositionUnknown;
			
			for (uint32_t i = 0; i < p_header->param_count; i++)
			{
				if (OXTCStringEqualCaseless(p_header->param_name[i], "name"))
                {
                    OXTAutoStringRef t_name;
                    // SN-2015-02-06: [[ Bug 14477 ]] We don't want to release this values
                    //  that are released again later in srvmultipart.cpp
                    OXTStringCreateWithCString(p_header->param_value[i], &t_name);
                    OXTNameCreate(*t_name, t_context->name);
                }
				else if (OXTCStringEqualCaseless(p_header->param_name[i], "filename"))
                    // SN-2015-02-06: [[ Bug 14477 ]] We don't want to release this values
                    //  that are released again later in srvmultipart.cpp
                    OXTStringCreateWithCString(p_header->param_value[i], t_context->file_name);
			}
		}
		else if (OXTCStringEqualCaseless(p_header->name, "Content-Type"))
		{
            // SN-2015-02-06: [[ Bug 14477 ]] We don't want to release this values
            //  that are released again later in srvmultipart.cpp
            OXTStringCreateWithCString(p_header->value, t_context->type);
			
			for (uint32_t i = 0; i < p_header->param_count; i++)
			{
				if (OXTCStringEqualCaseless(p_header->param_name[i], "boundary"))
                    // SN-2015-02-06: [[ Bug 14477 ]] We don't want to release this values
                    //  that are released again later in srvmultipart.cpp
                    OXTStringCreateWithCString(p_header->param_value[i], t_context->boundary);
			}
		}
	}
	else
	{
		// OXT-Beyond: a part without a name is passed over, as one that is not
		// form data is. A file without one ended the engine when its body had
		// been read, and a field without one took all other fields with it.
		if (t_context->name == NULL)
			t_context->disposition = kOXTDispositionUnknown;

		if (cgi_context_is_form_data(t_context))
		{
			// Allocate storage for the data
			OXTAutoDataRef t_data;
			t_success = OXTDataCreateMutable(0, &t_data);
			if (t_success)
				OXTValueAssign(t_context->data, *t_data);
		}
		else if (cgi_context_is_file(t_context))
		{
			OXTStringRef t_temp_dir;
            OXTAutoStringRef t_temp_name;

            t_temp_dir = cgi_get_upload_temp_dir();

            if (t_temp_dir == NULL || !OXTS_exists(t_temp_dir, False))
			{
				t_context->file_status = kOXTFileStatusNoUploadFolder;
			}
            else
			{
                if (OXTMultiPartCreateTempFile(t_temp_dir, t_context->file_handle, &t_temp_name))
                    OXTValueAssign(t_context -> temp_name, *t_temp_name);
                else
				   t_context->file_status = kOXTFileStatusIOError;
            }
		}
    }

	return t_success;
}

static bool cgi_multipart_body_callback(void *p_context, const char *p_data, uint32_t p_data_length, bool p_finished, bool p_truncated)
{
	cgi_multipart_context_t *t_context = (cgi_multipart_context_t*)p_context;
	bool t_success = true;

	if (cgi_context_is_form_data(t_context))
	{
		if (t_context->post_binary_variable != NULL)
		{
            t_success = OXTDataAppendBytes(t_context->data, (const byte_t*)p_data, p_data_length);

			if (t_success && p_finished)
            {
                // Store the binary data into its output variable
				t_success = OXTArrayStoreValue(t_context->post_binary_variable, false, t_context->name, t_context->data);
				
				// Convert the binary data to a string
				OXTAutoStringRef t_native_string;
				t_success = cgi_native_from_encoding(OXTS_get_outputtextencoding(), t_context->data, &t_native_string);
				
				// Store the string into its output variable
				if (t_success)
					t_success = OXTArrayStoreValue(t_context->post_variable, false, t_context->name, *t_native_string);				
			}
		}
	}
	else if (cgi_context_is_file(t_context))
	{
		if (t_context->file_status == kOXTFileStatusOK)
		{
			if (IO_NORMAL == OXTS_write(p_data, 1, p_data_length, t_context->file_handle))
				t_context->file_size += p_data_length;
			else
				t_context->file_status = kOXTFileStatusIOError;
		}
		
		if (t_success && (p_finished || p_truncated))
        {
            // SN-2015-02-06: [[ Bug 14477 ]] We want to copy the valueRef from
            //  s_cgi_files, since it will be released in the end.
            //  If the value was not an array (like kOXTExecValueTypeNone), we
            //  create a new *mutable* array.
            //  We then store the changed array in place of the value we fetched
            OXTValueRef t_file_variable;
            OXTAutoArrayRef t_file_array;

            cgi_fetch_valueref_for_key(s_cgi_files, t_context->name, t_file_variable);

            if (OXTValueIsArray(t_file_variable))
                t_file_array = (OXTArrayRef)OXTValueRetain(t_file_variable);
            else
                t_success = OXTArrayCreateMutable(&t_file_array);
			
			if (t_context->file_status == kOXTFileStatusOK && t_context->file_size == 0)
				t_context->file_status = kOXTFileStatusFailed;
			
			if (p_truncated)
                t_context->file_status = kOXTFileStatusStopped;

            OXTAutoNumberRef t_size;
            OXTAutoStringRef t_error;

            OXTNumberCreateWithUnsignedInteger(t_context->file_size, &t_size);

            OXTArrayStoreValue(*t_file_array, false, OXTNAME("name"), t_context->file_name);
            // OXT-Beyond: a file need not say what type it is (RFC 7578, 4.4), and has
            // no temporary file when that could not be made: both are empty then. No
            // value at all ended the engine, so that one upload without a
            // Content-Type line, as many programs send, gave no page.
            OXTArrayStoreValue(*t_file_array, false, OXTNAME("type"), t_context->type != nil ? t_context->type : kOXTEmptyString);
            OXTArrayStoreValue(*t_file_array, false, OXTNAME("filename"), t_context->temp_name != nil ? t_context->temp_name : kOXTEmptyString);
            OXTArrayStoreValue(*t_file_array, false, OXTNAME("size"), *t_size);

            if (t_context->file_status != kOXTFileStatusOK
                    && OXTMultiPartGetErrorMessage(t_context->file_status, &t_error))
                OXTArrayStoreValue(*t_file_array, false, OXTNAME("error"), *t_error);

            if (t_success)
                cgi_store_control_value(s_cgi_files, t_context->name, *t_file_array);
		}
	}
	
	if (t_success && p_finished)
	{
		// clear context for next part
		cgi_dispose_multipart_context(t_context);
    }
	return t_success;
}

static bool cgi_store_form_multipart(IO_handle p_stream)
{
    bool t_success = true;
	char *t_boundary = NULL;
	
	cgi_multipart_context_t t_context;
	OXTMemoryClear(&t_context, sizeof(t_context));
    // SN-2015-02-06: [[ Bug 14477 ]] Initialise the temp_name (which is
    //  only reassigned, never directly set).
    t_context . temp_name = OXTValueRetain(kOXTEmptyString);
	
	// Create the arrays for storing the $_POST and $_POST_BINARY variables
	OXTAutoArrayRef t_post_array, t_post_binary_array;
	if (t_success)
	{
		t_success = OXTArrayCreateMutable(&t_post_array) &&
			OXTArrayCreateMutable(&t_post_binary_array);
			
		if (t_success)
		{
			t_context.post_variable = *t_post_array;
			t_context.post_binary_variable = *t_post_binary_array;
		}
	}
	
	uint32_t t_bytes_read = 0;
	
	if (t_success)
		t_success = cgi_multipart_get_boundary(t_boundary);
	if (t_success)
    {
        OXTAutoStringRef t_boundary_str;
        /* UNCHECKED */ OXTStringCreateWithCString(t_boundary, &t_boundary_str);
		t_success = OXTMultiPartReadMessageFromStream(p_stream, *t_boundary_str, t_bytes_read,
													 cgi_multipart_header_callback, cgi_multipart_body_callback, &t_context);
    }

	// Assign the values for the $_POST and $_POST_BINARY variables
	if (t_success)
	{
		s_cgi_post->setvalueref(*t_post_array);
		s_cgi_post_binary->setvalueref(*t_post_binary_array);
	}

	// clean up in case of errors;
	if (!t_success)
		cgi_dispose_multipart_context(&t_context);

	OXTCStringFree(t_boundary);

	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

static bool cgi_compute_cookie_var(void *p_context, OXTVariable *p_var)
{
    bool t_success = true;
	OXTAutoStringRef t_cookie;
	
    if (OXTS_getenv(OXTSTR("HTTP_COOKIE"), &t_cookie) && !OXTStringIsEmpty(*t_cookie))
    {
        OXTAutoDataRef t_query_data;
        t_success = cgi_copy_bytes(*t_cookie, &t_query_data);

        if (t_success)
            cgi_store_cookie_urlencoded(s_cgi_cookie, *t_query_data, true);
    }
    else
	{
        // There is no cookie data so set the variable to the empty array (it
		// needs to be an array rather than the empty type because the rest of
		// the CGI code assumes $_COOKIE holds an array).
		s_cgi_cookie->setvalueref(kOXTEmptyArray);
	}

    return t_success;
}

////////////////////////////////////////////////////////////////////////////////

#if defined (_WINDOWS_SERVER)
_CRTIMP extern wchar_t **_wenviron;
#define environ_var _wenviron
#else
extern char **environ;
#define environ_var environ
#endif

bool cgi_initialize(OXTStringRef &r_script)
{
	bool t_success;
	t_success = true;
	
	s_cgi_upload_temp_dir = OXTValueRetain(kOXTEmptyString);
	s_cgi_temp_dir = OXTValueRetain(kOXTEmptyString);
	// need to ensure PATH_TRANSLATED points to the script and PATH_INFO contains everything that follows
	cgi_fix_path_variables();

	// Resolve the main script that has been requested by the CGI interface.
	OXTAutoStringRef t_env;

	if (t_success)
		t_success = OXTS_getenv(OXTSTR("PATH_TRANSLATED"), &t_env);
	if (t_success)
		t_success = OXTsystem -> ResolvePath(*t_env, r_script);

	
	// Set the current folder to be that containing the CGI file.
	OXTAutoStringRef t_server_script_folder_string;

	// Windows paths have been fixed - no backslashes in the environment variables
	uindex_t t_last_separator = 0;
	if (t_success)
		t_success = OXTStringLastIndexOfChar(r_script, '/', OXTStringGetLength(r_script), kOXTStringOptionCompareExact, t_last_separator);
	if (t_success)
		t_success = OXTStringCopySubstring(r_script, OXTRangeMake(0, t_last_separator), &t_server_script_folder_string);

	if (t_success)
		OXTsystem -> SetCurrentFolder(*t_server_script_folder_string);
	
    // Get the document root
	// OXT-Beyond: a web server that sets no DOCUMENT_ROOT (IIS sets none
	// for a CGI program) ended the request here, before the page ran, with
	// no answer at all (IIS's 502.2). The root is then the page's path less
	// its address (SCRIPT_NAME), when the one ends with the other, and
	// empty when it does not; $_SERVER["DOCUMENT_ROOT"] is set to it below.
	// A request that has DOCUMENT_ROOT sees what it saw before.
	bool t_root_made = false;
	if (t_success && !OXTS_getenv(OXTSTR("DOCUMENT_ROOT"), s_cgi_document_root))
	{
		OXTAutoStringRef t_script_name;
		uindex_t t_match = 0;
#if defined(_WINDOWS_SERVER)
		OXTStringOptions t_compare = kOXTStringOptionCompareCaseless;
#else
		OXTStringOptions t_compare = kOXTStringOptionCompareExact;
#endif
		s_cgi_document_root = nil;
		if (OXTS_getenv(OXTSTR("SCRIPT_NAME"), &t_script_name) &&
				OXTStringBeginsWithCString(*t_script_name, (const char_t *)"/", kOXTStringOptionCompareExact) &&
				OXTStringEndsWith(*t_env, *t_script_name, t_compare, &t_match) &&
				t_match <= OXTStringGetLength(*t_env))
		{
			if (!OXTStringCopySubstring(*t_env, OXTRangeMake(0, OXTStringGetLength(*t_env) - t_match), s_cgi_document_root))
				s_cgi_document_root = nil;
		}
		if (s_cgi_document_root == nil)
			s_cgi_document_root = OXTValueRetain(kOXTEmptyString);
		t_root_made = true;
	}

	// Initialize the input wrapper.  This creates a cache of the input stream
	// which is filled as the stream is read from.  this allows stdin to be used
	// to populate the post data arrays, and also to be read from by the script
	// without conflicting
	if (t_success)
	{
		s_cgi_stdin_cache = new (nothrow) OXTStreamCache(IO_stdin);
		t_success = s_cgi_stdin_cache != nil;
	}
	if (t_success)
	{
		IO_stdin = new (nothrow) OXTCacheHandle(s_cgi_stdin_cache);
		t_success = IO_stdin != nil;
	}
	
	// Initialize the output wrapper, this simply ensures we output headers
	// before any content.
	if (t_success)
	{
		IO_stdout = new (nothrow) cgi_stdout;
		t_success = IO_stdout != nil;
	}
	
	// Construct the _SERVER variable
	if (t_success)
		t_success = OXTVariable::createwithname(OXTNAME("$_SERVER"), s_cgi_server);
	if (t_success)
	{
		OXTGlobalVariablesAdd(s_cgi_server);
	}
	
	OXTAutoArrayRef t_vars;
	if (t_success)
		t_success = OXTArrayCreateMutable(&t_vars);
	for(uint32_t i = 0; t_success && environ_var[i] != NULL; i++)
	{
        OXTAutoStringRef t_environ;
#ifdef _LINUX_SERVER
        // OXT-Beyond: a visitor can write any bytes in the address of a page.
        // Where they were no text in the system's encoding, the engine ended
        // before the page began.
        t_success = OXTStringCreateWithSysStringLossy(environ_var[i], &t_environ);
#elif defined (_DARWIN_SERVER) || defined(_MAC_SERVER)
        t_success = OXTStringCreateWithBytes((byte_t*)environ_var[i], strlen(environ_var[i]), kOXTStringEncodingUTF8, false, &t_environ);
#elif defined (_WINDOWS_SERVER)
        t_success = OXTStringCreateWithWString(environ_var[i], &t_environ);
#endif
		static const char *s_cgi_vars[] =
		{
			"GATEWAY_INTERFACE=",
			"SERVER_ADDR=",
			"SERVER_NAME=",
			"SERVER_SOFTWARE=",
			"SERVER_PROTOCOL=",
			"REQUEST_METHOD=",
			"REQUEST_TIME=",
			"QUERY_STRING=",
			"DOCUMENT_ROOT=",
			"HTTPS=",
			
			// MW-2009-08-12: For some reason I missed this first time around :o)
			"REMOTE_USER=",
			"REMOTE_ADDR=",
			"REMOTE_HOST=",
			"REMOTE_PORT=",
			
			// MM-2011-09-08: Added as part of customer support request for REMOTE_USER.
			//   The standard Apache LiveCode server config redirects the script to the server engine.
			//   This appears to mean that REMOTE_USER is never set 
			//   (I guess it will only ever be set if the server engine itself is behind authentication)
			//   but REDIRECT_REMOTE_USER is.
			"REDIRECT_REMOTE_USER=",
			
			"SERVER_ADMIN=",
			"SERVER_PORT=",
			"SERVER_SIGNATURE=",
			
			"PATH_TRANSLATED=",
			
			"REQUEST_URI=",

			"PATH_INFO=",
			"SCRIPT_NAME=",
			"SCRIPT_FILENAME=",

			"CONTENT_TYPE=",
			"CONTENT_LENGTH=",

			NULL
		};
		
		if (t_success)
		{
			bool t_found;
			t_found = false;
			
			if (OXTStringBeginsWithCString(*t_environ, (const char_t*)"HTTP_", kOXTStringOptionCompareCaseless))
				t_found = true;
			else
				for(uint32_t j = 0; s_cgi_vars[j] != NULL && !t_found; j++)
					if (OXTStringBeginsWithCString(*t_environ, (const char_t*)s_cgi_vars[j], kOXTStringOptionCompareCaseless))
						t_found = true;

			if (t_found)
			{
				OXTAutoStringRef t_value;
				OXTAutoStringRef t_key;
				OXTNewAutoNameRef t_key_name;

				t_success = OXTStringDivideAtChar(*t_environ, '=', kOXTStringOptionCompareExact, &t_key, &t_value);
				if (t_success)
					t_success = OXTNameCreate(*t_key, &t_key_name);
				if (t_success)
				{
					// Because OXTVariable::setvalueref takes an OXTNameRef*...
					OXTNameRef t_key_name_temp = *t_key_name;
					t_success = s_cgi_server->setvalueref({&t_key_name_temp, 1}, false, *t_value);
				}
			}
		}
	}
	
	// OXT-Beyond: the root made above, where the web server gave none.
	if (t_success && t_root_made && !OXTStringIsEmpty(s_cgi_document_root))
	{
		OXTNameRef t_root_key = OXTNAME("DOCUMENT_ROOT");
		t_success = s_cgi_server->setvalueref({&t_root_key, 1}, false, s_cgi_document_root);
	}

	if (t_success)
		t_success = OXTScriptResultSetValue(*t_vars);

	// Construct the GET variables by parsing the QUERY_STRING
	
	if (t_success)
		t_success = OXTDeferredVariable::createwithname(OXTNAME("$_GET_RAW"), cgi_compute_get_raw_var, nil, s_cgi_get_raw);
	if (t_success)
	{
		OXTGlobalVariablesAdd(s_cgi_get_raw);
	}
	if (t_success)
		t_success = OXTDeferredVariable::createwithname(OXTNAME("$_GET"), cgi_compute_get_var, nil, s_cgi_get);
	if (t_success)
	{
		OXTGlobalVariablesAdd(s_cgi_get);
	}
	if (t_success)
		t_success = OXTDeferredVariable::createwithname(OXTNAME("$_GET_BINARY"), cgi_compute_get_binary_var, nil, s_cgi_get_binary);
	if (t_success)
	{
		OXTGlobalVariablesAdd(s_cgi_get_binary);
	}
	
	// Construct the _POST variables by reading stdin.
	
	if (t_success)
		t_success = OXTDeferredVariable::createwithname(OXTNAME("$_POST_RAW"), cgi_compute_post_raw_var, nil, s_cgi_post_raw);
	if (t_success)
	{
		OXTGlobalVariablesAdd(s_cgi_post_raw);
	}
	if (t_success)
		t_success = OXTDeferredVariable::createwithname(OXTNAME("$_POST"), cgi_compute_post_var, nil, s_cgi_post);
	if (t_success)
	{
		OXTGlobalVariablesAdd(s_cgi_post);
	}
	if (t_success)
		t_success = OXTDeferredVariable::createwithname(OXTNAME("$_POST_BINARY"), cgi_compute_post_binary_var, nil, s_cgi_post_binary);
	if (t_success)
	{
		OXTGlobalVariablesAdd(s_cgi_post_binary);
	}
	
	// Construct the FILES variable by reading stdin

	if (t_success)
		t_success = OXTDeferredVariable::createwithname(OXTNAME("$_FILES"), cgi_compute_files_var, nil, s_cgi_files);
	if (t_success)
	{
		OXTGlobalVariablesAdd(s_cgi_files);
	}
	
	// Construct the COOKIES variable by parsing HTTP_COOKIE
	if (t_success)
		t_success = OXTDeferredVariable::createwithname(OXTNAME("$_COOKIE"), cgi_compute_cookie_var, nil, s_cgi_cookie);
	if (t_success)
	{
		OXTGlobalVariablesAdd(s_cgi_cookie);
	}
	
	// Create the $_SESSION variable explicitly, to be populated upon calls to "start session"
	// required as implicit references to "$_SESSION" will result in its creation as an env var
	OXTVariable *t_session_var = NULL;
	if (t_success)
		t_success = OXTVariable::createwithname(OXTNAME("$_SESSION"), t_session_var);
	if (t_success)
	{
		OXTGlobalVariablesAdd(t_session_var);
	}

	return t_success;
}

void cgi_finalize_session();

void cgi_finalize()
{
	OXTValueRelease(s_cgi_upload_temp_dir);
    OXTValueRelease(s_cgi_temp_dir);
	// clean up any temporary uploaded files
    OXTMultiPartRemoveTempFiles();
	
	// clean up session data
	cgi_finalize_session();
}

////////////////////////////////////////////////////////////////////////////////

static bool cgi_send_cookies(void)
{
    bool t_success = true;

    char *t_cookie_header = NULL;
	
	for (uint32_t i = 0; t_success && i < OXTServerGetCookieCount(); i++)
	{
		const OXTServerCookie& t_cookie = OXTServerGetCookie(i);
		t_success = OXTCStringFormat(t_cookie_header, "Set-Cookie: %s=%s", t_cookie.name, t_cookie.value);
		
		if (t_success && t_cookie.expires != 0)
		{
			// OXT-Beyond: the time is that of Greenwich, in the form of RFC 6265 (4.1.1).
			// It was that of the computer with its time zone behind it, which a browser
			// does not look at (5.1.1): a cookie for an hour from a computer in New York
			// had ended before it came. And a time from 2038 on was one in 1901.
			static const char *s_days[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
			static const char *s_months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
			OXTDateTime t_date;
			t_success = OXTS_secondstodatetime(t_cookie.expires, t_date);
			if (t_success)
				// (1 January 1970 was a Thursday)
				t_success = OXTCStringAppendFormat(t_cookie_header, "; Expires=%s, %02d %s %04d %02d:%02d:%02d GMT",
												  s_days[(t_cookie.expires / 86400 + 4) % 7], t_date . day, s_months[t_date . month - 1], t_date . year,
												  t_date . hour, t_date . minute, t_date . second);
		}
		
		// OXT-Beyond: an empty path or domain is no attribute. A cookie put
		// with neither, the session's among them, went with "Path=;
		// Domain=": a browser ignores an empty one (RFC 6265, 5.2.3 and
		// 5.2.4), but Python's http.cookiejar, and so the requests module,
		// dropped the whole cookie for it.
		if (t_success && t_cookie.path != NULL && t_cookie.path[0] != '\0')
			t_success = OXTCStringAppendFormat(t_cookie_header, "; Path=%s", t_cookie.path);
		
		if (t_success && t_cookie.domain != NULL && t_cookie.domain[0] != '\0')
			t_success = OXTCStringAppendFormat(t_cookie_header, "; Domain=%s", t_cookie.domain);

		if (t_success && t_cookie.secure)
			t_success = OXTCStringAppend(t_cookie_header, "; Secure");
		
		if (t_success && t_cookie.http_only)
			t_success = OXTCStringAppend(t_cookie_header, "; HttpOnly");
		
		// OXT-Beyond: the session cookie's SameSite attribute, when a script
		// set the sessionCookieSameSite
		if (t_success)
			switch (t_cookie.same_site)
			{
				case kOXTServerCookieSameSiteLax:
					t_success = OXTCStringAppend(t_cookie_header, "; SameSite=Lax");
					break;
				case kOXTServerCookieSameSiteStrict:
					t_success = OXTCStringAppend(t_cookie_header, "; SameSite=Strict");
					break;
				case kOXTServerCookieSameSiteCrossSite:
					t_success = OXTCStringAppend(t_cookie_header, "; SameSite=None");
					break;
				default:
					break;
			}
		
		if (t_success)
			t_success = OXTCStringAppend(t_cookie_header, "\n");
		
		if (t_success)
			t_success = IO_NORMAL == OXTS_write(t_cookie_header, 1, OXTCStringLength(t_cookie_header), IO_stdout);
		OXTCStringFree(t_cookie_header);
		t_cookie_header = NULL;
    }

	return t_success;
}

static bool cgi_send_headers(void)
{
	bool t_sent_content;
	t_sent_content = false;
	
	for(uint32_t i = 0; i < OXTServerGetHeaderCount(); i++)
	{
		const char *t_header = OXTServerGetHeader(i);
		if (strncasecmp("Content-Type:", t_header, 13) == 0)
			t_sent_content = true;
		if (OXTS_write(t_header, 1, strlen(t_header), IO_stdout) != IO_NORMAL)
			return false;
		if (OXTS_write("\n", 1, 1, IO_stdout) != IO_NORMAL)
			return false;
	}
	
	if (!t_sent_content)
	{
		char t_content_header[128];
		switch(OXTS_get_outputtextencoding())
		{
			case kOXTSOutputTextEncodingWindows1252:
				sprintf(t_content_header, "Content-Type: text/html; charset=windows-1252\n");
				break;
			case kOXTSOutputTextEncodingMacRoman:
				sprintf(t_content_header, "Content-Type: text/html; charset=macintosh\n");
				break;
			case kOXTSOutputTextEncodingISO8859_1:
				sprintf(t_content_header, "Content-Type: text/html; charset=iso-8859-1\n");
				break;
			case kOXTSOutputTextEncodingUTF8:
				sprintf(t_content_header, "Content-Type: text/html; charset=utf-8\n");
				break;
		}
		
		if (OXTS_write(t_content_header, 1, strlen(t_content_header), IO_stdout) != IO_NORMAL)
			return false;
	}
	
	if (OXTS_write("\n", 1, 1, IO_stdout) != IO_NORMAL)
		return false;
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTServerGetSessionIdFromCookie(OXTExecContext &ctxt, OXTStringRef &r_id);

static OXTSession *s_current_session = NULL;

// The sessionId that a script set for the next session, nil if it has set none.
static OXTStringRef s_next_session_id = nil;

bool OXTServerStartSession(OXTExecContext &ctxt)
{
	// start session:
	// if s_next_session_id is empty - get id from cookie
	// if s_next_session_id not empty - use s_next_session_id - clear s_next_session_id once opened
	bool t_success = true;
	
	if (s_current_session != NULL)
		return true;

	OXTAutoStringRef t_session_id;
	OXTAutoStringRef t_cookie_id;
	// OXT-Beyond: an id the request's cookie names is the browser's, and in
	// the sessionStrictMode it is taken only for a session there is; an id
	// the script set (the sessionID) is the script's, and is taken as before
	bool t_known_only = false;

	if (s_next_session_id == nil)
	{
        t_success = OXTServerGetSessionIdFromCookie(ctxt, &t_cookie_id);
		t_session_id = *t_cookie_id;
		t_known_only = OXTServerGetSessionSettings() . strict_mode;
	}
	else
        /* UNCHECKED */ OXTStringCopy(s_next_session_id, &t_session_id);
	
	if (t_success)
	{
		t_success = OXTSessionStart(*t_session_id, t_known_only, s_current_session);
	}
	
	OXTVariable *t_session_var = NULL;
	
	if (t_success)
	{
		t_session_var = OXTVariable::lookupglobal_cstring("$_SESSION");
		if (t_session_var == NULL)
		{
			t_success = OXTVariable::createwithname(OXTNAME("$_SESSION"), t_session_var);
			if (t_success)
			{
				OXTGlobalVariablesAdd(t_session_var);
			}
		}
	}
	if (t_success)
		t_session_var->clear();
	
	if (t_success)
    {
        if (s_current_session->data_length > 0)
            t_success = t_session_var->decode(s_current_session->data, s_current_session->data_length);
	}
	
	if (t_success)
	{
		// clear s_next_session_id - now associated with open session
        OXTValueRelease(s_next_session_id);
		s_next_session_id = NULL;
	}
	else
	{
		OXTSessionDiscard(s_current_session);
		s_current_session = NULL;
	}
	
	return t_success;
}

bool OXTServerStopSession()
{
	bool t_success = true;
	
	if (s_current_session == NULL)
		return true;
	
	char *t_data = NULL;
	uint32_t t_data_length = 0;
	
	OXTVariable *t_session_var;
	t_session_var = OXTVariable::lookupglobal_cstring("$_SESSION");

    if (t_session_var != NULL)
        t_success = t_session_var->encode((void*&)t_data, t_data_length);

	if (t_success)
	{
		OXTMemoryDeallocate(s_current_session->data);
		s_current_session->data = t_data;
		s_current_session->data_length = t_data_length;
		
		t_success = OXTSessionCommit(s_current_session);
		s_current_session = NULL;
	}

	return t_success;
}

bool OXTServerDeleteSession()
{
	bool t_success = true;
	
	OXTAutoStringRef t_id;
	t_success = OXTS_get_session_id(&t_id);

	if (t_success)
		t_success = OXTSessionExpire(*t_id);
	
	if (s_current_session != NULL)
	{
        OXTSessionDiscard(s_current_session);
		s_current_session = NULL;
	}
	
	return t_success;
}

void cgi_finalize_session()
{
	// close current session if open
	if (s_current_session != NULL)
	{
		OXTSessionCommit(s_current_session);
		s_current_session = NULL;
	}

	// clean up session files
	OXTSessionCleanup();
}

////////////////////////////////////////////////////////////////////////////////

// Session properties

// The sessionSavePath: the folder of the sessions' files, or nil or empty for the system's
// folder for temporary ones.
static OXTStringRef s_session_save_path = nil;

// The sessionCookieName, or nil or empty for "LCSESSION".
static OXTStringRef s_session_name = nil;

// The sessionLifetime, in seconds: 24 minutes.
static uint32_t s_session_lifetime = 60 * 24;

static OXTStringRef s_session_temp_dir = NULL;
bool OXTS_get_temporary_folder(OXTStringRef &r_folder);

bool OXTS_set_session_save_path(OXTStringRef p_path)
{
    OXTValueAssign(s_session_save_path, p_path);
	return true;
}

bool OXTS_get_session_save_path(OXTStringRef& r_path)
{
    if (!OXTStringIsEmpty(s_session_save_path))
        return OXTStringCopy(s_session_save_path, r_path);
	
	if (s_session_temp_dir != NULL)
	{
		r_path = OXTValueRetain(s_session_temp_dir);
		return true;
    }
	
	if (OXTS_get_temporary_folder(r_path))
		return true;
	
	r_path = OXTValueRetain(kOXTEmptyString);
	return true;
}

bool OXTS_set_session_lifetime(uint32_t p_lifetime)
{
	s_session_lifetime = p_lifetime;
	return true;
}

uint32_t OXTS_get_session_lifetime(void)
{
	return s_session_lifetime;
}

bool OXTS_set_session_name(OXTStringRef p_name)
{
    OXTValueAssign(s_session_name, p_name);
	return true;
}

bool OXTS_get_session_name(OXTStringRef &r_name)
{
    if (!OXTStringIsEmpty(s_session_name))
        return OXTStringCopy(s_session_name, r_name);
	
	return OXTStringCreateWithCString("LCSESSION", r_name);
}

bool OXTS_set_session_id(OXTStringRef p_id)
{
	if (s_current_session != NULL)
        return false;

    OXTValueAssign(s_next_session_id, p_id);
	return true;
}

bool OXTS_get_session_id(OXTStringRef& r_id)
{
	if (s_current_session != NULL)
		return OXTStringCreateWithCString(s_current_session->id, r_id);
    // SN-2014-06-13 [[ RefactorServer ]]
    // Having a nil pointer causes a silent crash on the server prior to 7.0
    // but a more violent one with the StringRefs. Fixed
    else if (s_next_session_id != NULL)
        return OXTStringCopy(s_next_session_id, r_id);
    else
        return OXTStringCopy(kOXTEmptyString, r_id);
}

bool OXTServerGetSessionIdFromCookie(OXTExecContext &ctxt, OXTStringRef &r_id)
{
	OXTVariable *t_cookie_array;
    t_cookie_array = OXTVariable::lookupglobal(OXTNAME("$_COOKIE"));
	
	if (t_cookie_array == NULL)
	{
		r_id = OXTValueRetain(kOXTEmptyString);
		return true;
	}
	
	// ensure cookie array is evaluated
    if (t_cookie_array->isdeferred() && !((OXTDeferredVariable*)t_cookie_array)->compute())
		return false;

	OXTAutoStringRef t_name;
	if (!OXTS_get_session_name(&t_name))
		return false;
    OXTNewAutoNameRef t_key;
	/* UNCHECKED */ OXTNameCreate(*t_name, &t_key);
		
    if (!ctxt.CopyOptElementAsString((OXTArrayRef)t_cookie_array -> getvalueref(), *t_key, false, r_id))
		return false;
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

static bool OXTConvertNativeFromWindows1252(const uint8_t *p_input, uint32_t p_input_length, uint8_t*& r_output, uint32_t& r_output_length)
{
	uint8_t *t_output;
	if (!OXTMemoryAllocate(p_input_length, t_output))
		return false;

	for(uint32_t i = 0; i < p_input_length; i++)
	{
		unichar_t t_input_char;
		t_input_char = OXTUnicodeMapFromNative_Windows1252(p_input[i]);
		if (!OXTUnicodeMapToNative(&t_input_char, 1, t_output[i]))
			t_output[i] = '?';
	}

	r_output = t_output;
	r_output_length = p_input_length;

	return true;
}

static bool OXTConvertNativeFromMacRoman(const uint8_t *p_input, uint32_t p_input_length, uint8_t*& r_output, uint32_t& r_output_length)
{
	uint8_t *t_output;
	if (!OXTMemoryAllocate(p_input_length, t_output))
		return false;

	for(uint32_t i = 0; i < p_input_length; i++)
	{
		unichar_t t_input_char;
		t_input_char = OXTUnicodeMapFromNative_MacRoman(p_input[i]);
		if (!OXTUnicodeMapToNative(&t_input_char, 1, t_output[i]))
			t_output[i] = '?';
	}

	r_output = t_output;
	r_output_length = p_input_length;

	return true;
}

static bool OXTConvertNativeFromISO8859_1(const uint8_t *p_input, uint32_t p_input_length, uint8_t*& r_output, uint32_t& r_output_length)
{
	uint8_t *t_output;
	if (!OXTMemoryAllocate(p_input_length, t_output))
		return false;

	for(uint32_t i = 0; i < p_input_length; i++)
	{
		unichar_t t_input_char;
		t_input_char = OXTUnicodeMapFromNative_MacRoman(p_input[i]);
		if (!OXTUnicodeMapToNative(&t_input_char, 1, t_output[i]))
			t_output[i] = '?';
	}

	r_output = t_output;
	r_output_length = p_input_length;

	return true;
}

static bool OXTConvertNativeFromUTF16(const uint16_t *p_chars, uint32_t p_char_count, uint8_t*& r_output, uint32_t& r_output_length)
{
	uint8_t *t_output;
	uint32_t t_output_length;
	if (!OXTMemoryAllocate(p_char_count, t_output))
		return false;

	uint32_t t_index;
	t_index = 0;
	t_output_length = 0;
	while(t_index < p_char_count)
	{
		if (p_chars[t_index] < 128 && (t_index == p_char_count - 1 || p_chars[t_index + 1] < 128))
		{
			t_output[t_output_length++] = (char)p_chars[t_index];
			t_index += 1;
		}
		else
		{
			uint32_t t_start;
			t_start = t_index;
			
			uint32_t t_codepoint;
			t_codepoint = OXTUnicodeCodepointAdvance((const unichar_t *)p_chars, p_char_count, t_index);
			
			while(t_index < p_char_count)
			{
				uint4 t_old_index;
				t_old_index = t_index;
				
				t_codepoint = OXTUnicodeCodepointAdvance((const unichar_t *)p_chars, p_char_count, t_index);
				
				if (OXTUnicodeCodepointIsBase(t_codepoint))
				{
					t_index = t_old_index;
					break;
				}
			}

			uint8_t t_char;
			if (!OXTUnicodeMapToNative((const unichar_t*)p_chars + t_start, t_index - t_start, t_char))
				t_char = '?';
			
			t_output[t_output_length++] = t_char;
		}
	}

	OXTMemoryReallocate(t_output, t_output_length, t_output);

	r_output = t_output;
	r_output_length = t_output_length;

	return true;
}
