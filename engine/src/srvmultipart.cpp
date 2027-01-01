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

#include "sysdefs.h"
#include "filedefs.h"
#include "oxtio.h"
#include "osspec.h"
#include "parsedef.h"


#include "system.h"
#include "srvmultipart.h"


////////////////////////////////////////////////////////////////////////////////

// utility class to read from a stream up to (but not including) a specified
// boundary.  useful for parsing multipart mime messages, where we want to read
// individual parts without loading the whole thing into memory

class OXTBoundaryReader
{
public:
	IO_handle m_stream;
	OXTStringRef m_boundary;
	int32_t *m_table;
	
	uint32_t m_match_index;
	uint32_t m_match_frontier;
	
	char m_match_char;
	bool m_have_char;
	
	OXTBoundaryReader(IO_handle p_stream, OXTStringRef p_boundary)
	{
		m_stream = p_stream;
		m_table = NULL;
        // SN-2015-02-09: [[ Bug 14477 ]] Initialise to NULL,
        //  otherwise setBoundary calls OXTValueRelease on some
        //  random position in the memory.
        m_boundary = NULL;
		
		setBoundary(p_boundary);
		
		m_have_char = false;
	}
	
	~OXTBoundaryReader()
	{
		OXTMemoryDeleteArray(m_table);
        // SN-2015-02-09: [[ Bug 14477 ]] Release what we retained.
        OXTValueRelease(m_boundary);
	}
	
	void setBoundary(OXTStringRef p_boundary)
	{
		OXTValueAssign(m_boundary, p_boundary);
		
		m_match_index = 0;
		m_match_frontier = 0;
		
		if (m_table != NULL)
		{
			OXTMemoryDeleteArray(m_table);
			m_table = NULL;
		}
		create_table();
	}
	
	IO_stat read(char *r_buffer, uint32_t p_buffer_size, uint32_t &r_bytes_read, uint32_t &r_bytes_consumed, bool &r_boundary_reached)
	{
		IO_stat t_status = IO_NORMAL;
		
		r_boundary_reached = false;
		r_bytes_read = 0;
		r_bytes_consumed = 0;
		
		while ((!r_boundary_reached) && r_bytes_read < p_buffer_size)
		{
			if (!m_have_char)
			{
				t_status = OXTS_readfixed(&m_match_char, 1, m_stream);
				if (t_status != IO_NORMAL)
					break;
				
				r_bytes_consumed++;
				m_have_char = true;
			}
			if (OXTStringGetNativeCharAtIndex(m_boundary, m_match_index) == m_match_char)
			{
				m_match_index++;
				m_have_char = false;
				if (m_match_index == OXTStringGetLength(m_boundary))
				{
					m_match_index = 0;
					r_boundary_reached = true;
				}
			}
			else
			{
				if (m_match_index == 0)
				{
					r_buffer[r_bytes_read++] = m_match_char;
					m_have_char = false;
				}
				else
				{
					// MDW-2013-04-15: [[ x64 ]] m_match_frontier is unsigned
					// so making t_diff unsigned to avoid compiler warning.
					uint32_t t_diff = m_match_index - m_table[m_match_index];
					if (m_match_frontier != t_diff)
					{
						uint32_t t_out = OXTMin(t_diff - m_match_frontier, p_buffer_size - r_bytes_read);
                        
						OXTMemoryCopy(r_buffer + r_bytes_read, OXTStringGetCString(m_boundary) + m_match_frontier, t_out);
						m_match_frontier += t_out;
						r_bytes_read += t_out;
					}
					if (m_match_frontier == t_diff)
					{
						m_match_frontier = 0;
						m_match_index = m_table[m_match_index];
					}
				}
			}
		}
		
		return t_status;
	}
	
private:
	// constructs a fallback table, indicating the latest possible candidate match in the boundary,
	// should the current comparison fail
	// based on KMP algorithm (see http://en.wikipedia.org/wiki/Knuth–Morris–Pratt_algorithm)
	void create_table()
	{
		OXTMemoryNewArray(OXTStringGetLength(m_boundary), m_table);
		m_table[0] = -1;
		if (OXTStringGetLength(m_boundary) > 1)
			m_table[1] = 0;
		
		uint32_t t_candidate = 0;
		uint32_t pos = 2;
		while (pos < OXTStringGetLength(m_boundary))
		{
			if (OXTStringGetNativeCharAtIndex(m_boundary, pos - 1) == OXTStringGetNativeCharAtIndex(m_boundary, t_candidate))
				m_table[pos++] = ++t_candidate;
			else if (t_candidate > 0)
				t_candidate = m_table[t_candidate];
			else
				m_table[pos++] = 0;
		}
	}
};

////////////////////////////////////////////////////////////////////////////////

// rfc 822
static inline bool is_whitespace(char p_char)
{
	return p_char == ' ' || p_char == '\t';
}

static inline bool is_ctl(char p_char)
{
	return p_char >= 0 && p_char <= 31;
}

static inline bool is_crlf(const char *p_str)
{
	return p_str[0] == '\r' && p_str[1] == '\n';
}

static inline bool is_folded_lwsp(const char *p_str)
{
	return is_crlf(p_str) && is_whitespace(p_str[2]);
}

static inline bool is_field_name_char(char p_char)
{
	return (!is_ctl(p_char)) && (p_char != ' ') && (p_char != ':');
}

// rfc 2045
static char s_tspecials[] = {'(', ')', '<', '>', '@', ',', ';', ':', '\\', '"', '/', '[', ']', '?', '='};

bool is_tspecial(char p_char)
{
	for (uint32_t i = 0; i < sizeof(s_tspecials); i++)
		if (s_tspecials[i] == p_char)
			return true;
	return false;
}

bool is_token_char(char p_char)
{
	return (p_char != ' ') && (!is_ctl(p_char)) && (!is_tspecial(p_char));
}

////////////////////////////////////////////////////////////////////////////////

static bool skip_whitespace(const char *&x_header)
{
	if (is_whitespace(*x_header))
	{
		x_header++;
		return true;
	}
	else if (is_folded_lwsp(x_header))
	{
		x_header += 3;
		return true;
	}
	
	return false;
}

void consume_whitespace(const char *&x_header)
{
	while (skip_whitespace(x_header))
		;
}

bool read_name(const char *p_header, const char * &r_name_end, char *&r_name)
{
	bool t_success = true;
	
	char *t_name = NULL;
	uint32_t t_index = 0;
	
	while (t_success && is_field_name_char(p_header[t_index]))
	{
		t_index++;
	}
	if (t_success)
		t_success = OXTCStringCloneSubstring(p_header, t_index, t_name);
	if (t_success)
	{
		r_name = t_name;
		r_name_end = p_header + t_index;
	}
	else
		OXTCStringFree(t_name);
	
	return t_success;
}

bool read_token(const char *p_header, const char *&r_token_end, char *&r_token)
{
	bool t_success = true;
	
	char *t_token = NULL;
	uint32_t t_index = 0;
	
	while (t_success && is_token_char(p_header[t_index]))
		t_index++;
	t_success = t_index > 0;
	if (t_success)
		t_success = OXTCStringCloneSubstring(p_header, t_index, t_token);
	if (t_success)
	{
		r_token_end = p_header + t_index;
		r_token = t_token;
	}
	return t_success;
}

static inline bool is_qtext(char p_char)
{
	// OXT-Beyond: the end of the header is no text. A quoted string that was not
	// closed was read on past it, through whatever memory came next.
	return (p_char != '"') && (p_char != '\\') && (p_char != '\r') && (p_char != '\0');
}

bool read_quoted_string(const char *p_header, const char *&r_string_end, char *&r_string)
{
	bool t_success = true;
	char *t_string = NULL;
	uint32_t t_strlen = 0;
	
	if (p_header[0] != '"')
		return false;
	
	p_header++;
	while (t_success && p_header[0] != '"')
	{
		char t_char;
		if (is_folded_lwsp(p_header))
		{
			t_char = p_header[2];
			p_header += 3;
		}
		else if (p_header[0] == '\\' && p_header[1] != '\0')
		{
			t_char = p_header[1];
			p_header += 2;
		}
		else if (is_qtext(p_header[0]))
		{
			t_char = p_header[0];
			p_header += 1;
		}
		else
			t_success = false;
		if (t_success)
			t_success = OXTMemoryReallocate(t_string, t_strlen + 2, t_string);
		if (t_success)
		{
			t_string[t_strlen++] = t_char;
		}
	}
	
	if (t_success)
	{
		if (t_string != NULL)
			t_string[t_strlen] = '\0';
		r_string = t_string;
		r_string_end = p_header + 1;
	}
	else
		OXTCStringFree(t_string);
	
	return t_success;
}

bool OXTMultiPartParseHeaderParams(const char *p_params, char **&r_names, char **&r_values, uint32_t &r_param_count)
{
	bool t_success = true;
	
	const char *t_next_param = NULL;
	char *t_name = NULL;
	char *t_value = NULL;
	uint32_t t_index = 0;
	
	t_next_param = p_params;
	
	r_names = NULL;
	r_values = NULL;
	r_param_count = 0;
	
	while (t_success && t_next_param != NULL)
	{
		p_params = t_next_param;
		consume_whitespace(p_params);
		
		// OXT-Beyond: a ";" at the end of the header begins no parameter. It made
		// the whole header, and so all fields of the form, unreadable.
		if (p_params[0] == '\0')
			break;

		bool t_has_value = false;
		
		t_success = read_token(p_params, p_params, t_name);
		if (t_success)
		{
			consume_whitespace(p_params);
			// OXT-Beyond: only an "=" is stepped over. Without one this went past the
			// end of the header, or past the ";" in front of the next parameter.
			t_has_value = p_params[0] == '=';
			if (t_has_value)
				p_params++;
		}
		if (t_success && t_has_value)
		{
			t_success = read_token(p_params, p_params, t_value) || read_quoted_string(p_params, p_params, t_value);
		}
		if (t_success)
		{
			consume_whitespace(p_params);
			if (OXTCStringFirstIndexOf(p_params, ';', t_index))
			{
				t_next_param = p_params + t_index + 1;
			}
			else
			{
				t_next_param = NULL;
			}
			
			t_success = OXTMemoryResizeArray(r_param_count + 1, r_names, r_param_count) &&
			OXTMemoryResizeArray(r_param_count, r_values, r_param_count);
		}
		if (t_success)
		{
			r_names[r_param_count - 1] = t_name;
			r_values[r_param_count - 1] = t_value;
		}
		else
		{
			OXTCStringFree(t_name);
			OXTCStringFree(t_value);
		}
		t_name = t_value = NULL;
	}

	return t_success;
}

bool OXTMultiPartParseHeader(const char *p_header, OXTMultiPartHeaderCallback p_callback, void *p_context)
{
	OXTMultiPartHeader t_header = {NULL, NULL, 0, NULL, NULL};
	
	bool t_success = true;
	
	uint32_t t_index = 0;
	const char *t_next_param = NULL;
	
	t_success = read_name(p_header, p_header, t_header.name);
	if (t_success)
	{
		consume_whitespace(p_header);
		t_success = p_header[0] == ':';
		if (t_success)
			p_header++;
	}

	if (t_success)
	{
		consume_whitespace(p_header);

		if (OXTCStringFirstIndexOf(p_header, ';', t_index))
		{
			t_next_param = p_header + t_index + 1;
		}
		else
			t_index = OXTCStringLength(p_header);

		while (t_index > 0 && p_header[t_index - 1] == ' ')
			t_index--;
		
		t_success = OXTCStringCloneSubstring(p_header, t_index, t_header.value);
		
		if (t_success && t_next_param != NULL)
			t_success = OXTMultiPartParseHeaderParams(t_next_param, t_header.param_name, t_header.param_value, t_header.param_count);
	}
	
	if (t_success)
		t_success = p_callback(p_context, &t_header);
	
	for (uint32_t i = 0; i < t_header.param_count; i++)
	{
		OXTCStringFree(t_header.param_name[i]);
		OXTCStringFree(t_header.param_value[i]);
	}
	
	OXTMemoryDeleteArray(t_header.param_name);
	OXTMemoryDeleteArray(t_header.param_value);
	
	OXTCStringFree(t_header.name);
	OXTCStringFree(t_header.value);
	
	return t_success;
}

bool OXTMultiPartReadHeaders(IO_handle p_stream, uint32_t &r_bytes_read, OXTMultiPartHeaderCallback p_callback, void *p_context)
{
	bool t_success = true;
	
	OXTBoundaryReader *t_reader;
	t_reader = new (nothrow) OXTBoundaryReader(p_stream, OXTSTR("\r\n"));
	
	r_bytes_read = 0;
	
	char *t_line_buffer = NULL;
	uint32_t t_line_buffer_size = 1024;
	if (t_success)
		t_success = OXTMemoryAllocate(1024, t_line_buffer);
	
	if (t_success)
	{
		while (t_success)
		{
			bool t_have_line = false;
			uint32_t t_frontier = 0;
			while (t_success && !t_have_line)
			{
				uint32_t t_line_size;
				uint32_t t_line_bytes_read;
				uint32_t t_max_bytes = t_line_buffer_size - t_frontier - 1;
				t_success = t_max_bytes > 0;
				if (t_success)
				{
					IO_stat t_status = t_reader->read(t_line_buffer + t_frontier, t_max_bytes, t_line_size, t_line_bytes_read, t_have_line);
					r_bytes_read += t_line_bytes_read;
					t_frontier += t_line_size;
					t_success = (t_status == IO_NORMAL);
				}
				if (t_success && !t_have_line)
				{
					t_line_buffer_size += 1024;
					t_success = OXTMemoryReallocate(t_line_buffer, t_line_buffer_size, t_line_buffer);
				}
			}
			if (t_success)
			{
				t_line_buffer[t_frontier] = '\0';
				
				if (t_frontier == 0)
				{
					t_success = p_callback(p_context, NULL);
					break;
				}
				else
					t_success = OXTMultiPartParseHeader(t_line_buffer, p_callback, p_context);
			}
		}
	}
	
	if (t_line_buffer != NULL)
		OXTMemoryDeallocate(t_line_buffer);
	
	if (t_reader != NULL)
		delete t_reader;
	
	return t_success;
}

bool OXTMultiPartReadMessageFromStream(IO_handle p_stream, OXTStringRef p_boundary, uint32_t &r_total_bytes_read,
									  OXTMultiPartHeaderCallback p_header_callback, OXTMultiPartBodyCallback p_body_callback, void *p_context)
{
	bool t_success = true;
	OXTStringRef t_boundary;
	uint32_t t_boundary_length;
	uint32_t t_bytes_read = 0;
	uint32_t t_bytes_consumed = 0;

	r_total_bytes_read = 0;

	char *t_buffer = NULL;
	uint32_t t_buffer_size = 4096;
	
	char t_crlf[2] = {'\0', '\0'};
	
	OXTBoundaryReader *t_reader = NULL;

	t_boundary_length = OXTStringGetLength(p_boundary);
	// typical boundary == CRLF & "--" & p_boundary
	if (t_success)
		t_success = OXTStringFormat(t_boundary, "\r\n--%@", p_boundary);
	
	if (t_success)
		t_success = OXTMemoryAllocate(t_buffer_size, t_buffer);
	
	// the first boundary should either be the first thing we read, or should occur immediately
	// after a CRLF
	if (t_success)
	{
        // SN-2015-02-26: [[ CID 37861 ]] Make sure that we never try to create
        //  a OXTBoundaryReader with a NULL p_boundary.
        // OXT-Beyond: the first boundary is the whole of it after the CRLF. It lacked
        // its first "-" (OXTStringDivideAtIndex leaves out the character it divides at),
        // so that "-" was read as text, and a body with anything before the first
        // boundary was refused: no CRLF was seen in front of it.
        OXTAutoStringRef t_first_boundary;
        if (!OXTStringCopySubstring(t_boundary, OXTRangeMakeMinMax(2, OXTStringGetLength(t_boundary)), &t_first_boundary))
            t_success = false;
        else
        {
            t_reader = new (nothrow) OXTBoundaryReader(p_stream, *t_first_boundary);
            t_success = t_reader != NULL;
        }
	}
	
	bool t_boundary_reached = false;
	
	while (t_success && !t_boundary_reached)
	{
		t_success = IO_NORMAL == t_reader->read(t_buffer, t_buffer_size, t_bytes_read, t_bytes_consumed, t_boundary_reached);
		r_total_bytes_read += t_bytes_consumed;
		if (t_success)
		{
			if (t_bytes_read > 1)
			{
				// remember last two characters read
				t_crlf[0] = t_buffer[t_bytes_read - 2];
				t_crlf[1] = t_buffer[t_bytes_read - 1];
			}
			else if (t_bytes_read == 1)
			{
				t_crlf[0] = t_crlf[1];
				t_crlf[1] = t_buffer[0];
			}
		}
	}
	
	if (t_success && t_boundary_reached)
	{
		t_success = (r_total_bytes_read == (t_boundary_length + 2)) || OXTCStringEqualSubstring(t_crlf, "\r\n", 2);
	}
	
	if (t_success)
	{
		t_reader->setBoundary(t_boundary);
		bool t_message_ended = false;
		while (t_success && (!t_message_ended))
		{
			if (t_boundary_reached)
			{
				// consume preceding CRLF
				// if this if the last part, the boundary will be followed by '--'
				uint32_t t_count = 1;
				char t_char;
				t_crlf[0] = t_crlf[1] = ' ';
				
				// check for spaces at end of boundary line.
				while (t_success && t_crlf[0] == ' ')
				{
					t_success = IO_NORMAL == OXTS_readall(&t_char, t_count, p_stream, t_count); // ?? readall ??
					t_crlf[0] = t_crlf[1];
					t_crlf[1] = t_char;
					r_total_bytes_read += t_count;
				}
				if (t_success)
				{
					if (OXTCStringEqualSubstring(t_crlf, "--", 2))
					{
						t_message_ended = true;
					}
					else if (OXTCStringEqualSubstring(t_crlf, "\r\n", 2))
					{
						t_success = OXTMultiPartReadHeaders(p_stream, t_bytes_consumed, p_header_callback, p_context);
						r_total_bytes_read += t_bytes_consumed;
						t_boundary_reached = false;
					}
					else
					{
						t_success = false;
					}
				}
			}
			
			while (t_success && !t_boundary_reached)
			{
				IO_stat t_state;
				t_state = t_reader->read(t_buffer, t_buffer_size, t_bytes_read, t_bytes_consumed, t_boundary_reached);
				r_total_bytes_read += t_bytes_consumed;

				t_success = p_body_callback(p_context, t_buffer, t_bytes_read, t_boundary_reached, t_state == IO_EOF);

				t_success &= t_state == IO_NORMAL;
			}
		}
	}
	
	if (t_buffer != NULL)
		OXTMemoryDeallocate(t_buffer);
	if (t_reader != NULL)
		delete t_reader;
	if (t_boundary != nil)
		OXTValueRelease(t_boundary);

	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

// maintain list of opened temp files
// on exit, remove lock, and delete (if not moved)
// on startup, look for temp lock files (.lc_lock_$tempname)
// and delete any orphan files

#ifdef MULTIPART_USE_LOCKS

#define LOCK_PREFIX ".lock_"
#define TEMP_PREFIX "lc_post_"

static bool lock_file(IO_handle p_handle)
{
	bool t_success = true;
	
	if (p_handle->handle == NULL)
		return false;

	t_success = p_handle->handle->Lock(false, false);
	
	return t_success;
}

static bool temp_file_name(const char *p_temp_folder, const char *p_prefix, char *&r_temp_name)
{
	bool t_success = true;
	char *t_temp_name = NULL;
	
#if defined _WINDOWS_SERVER
	t_success = OXTMemoryAllocate(MAX_PATH, t_temp_name);
	if (t_success)
	{
		t_success = 0 != GetTempFileName(p_temp_folder, p_prefix, 0, t_temp_name);
	}
#elif defined _MAC_SERVER || defined _LINUX_SERVER
	t_success = NULL != (t_temp_name = tempnam(p_temp_folder, p_prefix));
#endif
	if (t_success)
		r_temp_name = t_temp_name;
	else
		OXTCStringFree(t_temp_name);
	
	return t_success;
}

static bool create_temp_file_with_lock(const char *p_temp_folder, IO_handle &r_temp_file, IO_handle &r_lock_file, char *&r_temp_name, char *&r_lock_name, bool &r_blocked)
{
	bool t_success = true;
		
	IO_handle t_lock_file = NULL;
	IO_handle t_temp_file = NULL;
	
	int t_lock_fd = -1;
	
	char *t_lock_name = NULL;
	char *t_temp_name = NULL;
		
	uint32_t t_index = 0;
	r_blocked = false;

	// get lock on lock file
	t_success = temp_file_name(p_temp_folder, LOCK_PREFIX, t_lock_name);

	if (t_success)
		t_success = OXTCStringLastIndexOf(t_lock_name, LOCK_PREFIX, t_index);

	if (t_success)
	{
		t_success = OXTCStringFormat(t_temp_name, "%s/"TEMP_PREFIX"%s", p_temp_folder, t_lock_name + t_index + strlen(LOCK_PREFIX));
	}

	if (t_success)
		t_success = NULL != (t_lock_file = OXTS_open(t_lock_name, IO_WRITE_MODE, false, false, 0));
	
	if (t_success)
	{
		t_success = lock_file(t_lock_file);
		r_blocked = !t_success;
	}
	
	if (t_success)
		t_success = NULL != (t_temp_file = OXTS_open(t_temp_name, IO_WRITE_MODE, false, false, 0));

	if (t_success)
	{
		r_temp_file = t_temp_file;
		r_lock_file = t_lock_file;
		r_temp_name = t_temp_name;
		r_lock_name = t_lock_name;
	}
	else
	{
		OXTCStringFree(t_temp_name);
		if (t_lock_file != NULL)
		{
			if (!r_blocked)
				OXTS_unlink(t_lock_name);
			OXTS_close(t_lock_file);
		}
	}
	
	OXTCStringFree(t_lock_name);
	
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

typedef struct _mcmultiparttempfilelist
{
	IO_handle file;
	IO_handle lock;
	char *file_name;
	char *lock_name;

	struct _mcmultiparttempfilelist *next;
} OXTMultiPartTempFileList;

static OXTMultiPartTempFileList *s_temp_files = NULL;

bool OXTMultiPartCreateTempFile(OXTStringRef p_temp_folder, IO_handle &r_file_handle, OXTStringRef &r_temp_name)
{
	bool t_success = true;
	bool t_blocked = true;
	
	IO_handle t_file_handle = NULL;
	
	OXTMultiPartTempFileList *t_list_item = NULL;
	
	if (t_success)
		t_success = OXTMemoryNew(t_list_item);

	if (t_success)
	{
		while (t_blocked)
			t_success = create_temp_file_with_lock(OXTStringGetCString(p_temp_folder), t_list_item->file, t_list_item->lock, t_list_item->file_name, t_list_item->lock_name, t_blocked);
	}
	if (t_success)
	{
		t_list_item->next = s_temp_files;
		s_temp_files = t_list_item;
		
		r_file_handle = t_list_item->file;
        /* UNCHECKED */ OXTStringCreateWithCString(t_list_item->file_name, r_temp_name);
	}
	else
	{
		OXTS_close(t_file_handle);
	}
	
	return t_success;
}

void OXTMultiPartRemoveTempFiles()
{
	OXTMultiPartTempFileList *t_item;
	while (s_temp_files != NULL)
	{
		OXTS_unlink(s_temp_files->file_name);
		OXTCStringFree(s_temp_files->file_name);

		OXTS_unlink(s_temp_files->lock_name);
		OXTCStringFree(s_temp_files->lock_name);
		OXTS_close(s_temp_files->lock);
		
		t_item = s_temp_files;
		s_temp_files = s_temp_files->next;
		OXTMemoryDelete(t_item);
	}
}

#endif

////////////////////////////////////////////////////////////////////////////////

#define TEMP_PREFIX "livecode_"
bool OXTS_create_temporary_file(OXTStringRef p_path, OXTStringRef p_prefix, IO_handle &r_file, OXTStringRef &r_name);

typedef struct _mcmultiparttempfilelist
{
	char *file_name;
	
	struct _mcmultiparttempfilelist *next;
} OXTMultiPartTempFileList;

static OXTMultiPartTempFileList *s_temp_files = NULL;

bool OXTMultiPartCreateTempFile(OXTStringRef p_temp_folder, IO_handle &r_file_handle, OXTStringRef &r_temp_name)
{
	bool t_success = true;
	OXTAutoStringRef t_temp_name_string;
	
	IO_handle t_file_handle = NULL;
	
	OXTMultiPartTempFileList *t_list_item = NULL;
	
	if (t_success)
		t_success = OXTMemoryNew(t_list_item);
	
	// OXT-Beyond: (without a folder, or in one that is not to be written to, there is no
	// file to close below)
	if (t_success)
	{
		t_success = p_temp_folder != nil && OXTS_create_temporary_file(p_temp_folder, OXTSTR(TEMP_PREFIX), t_file_handle, &t_temp_name_string);
	}

	if (t_success)
	{
		t_list_item->file_name = strdup(OXTStringGetCString(*t_temp_name_string));
		t_list_item->next = s_temp_files;
		s_temp_files = t_list_item;
		
		r_file_handle = t_file_handle;
		r_temp_name = OXTValueRetain(*t_temp_name_string);
	}
	else
	{
		OXTMemoryDelete (t_list_item);
		if (t_file_handle != NULL)
			OXTS_close(t_file_handle);
	}
	
	return t_success;
}

void OXTMultiPartRemoveTempFiles()
{
	while (s_temp_files != NULL)
	{
		OXTAutoStringRef file_name_string;
		/* UNCHECKED */ OXTStringCreateWithCString(s_temp_files->file_name, &file_name_string);

		OXTS_unlink(*file_name_string);
		OXTCStringFree(s_temp_files->file_name);

		OXTMultiPartTempFileList *t_item;
		t_item = s_temp_files;
		s_temp_files = s_temp_files->next;
		OXTMemoryDelete(t_item);
	}
}

////////////////////////////////////////////////////////////////////////////////

bool OXTMultiPartGetErrorMessage(OXTMultiPartFileStatus p_status, OXTStringRef &r_message)
{
	switch (p_status)
	{
    case kOXTFileStatusOK:
        r_message = OXTValueRetain(kOXTEmptyString);
        return true;
    case kOXTFileStatusStopped:
        return OXTStringCreateWithCString("upload stopped", r_message);
    case kOXTFileStatusFailed:
        return OXTStringCreateWithCString("upload failed", r_message);
    case kOXTFileStatusNoUploadFolder:
        return OXTStringCreateWithCString("no upload folder", r_message);
    case kOXTFileStatusIOError:
        return OXTStringCreateWithCString("i/o error", r_message);
	}
	
    return false;
}
