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
#include "system.h"
#include "parsedef.h"
#include "filedefs.h"
#include "osspec.h"

#include "util.h"
#include "oxtssl.h"

#include "variable.h"


#include "srvoutput.h"
#include "srvsession.h"

#include <string.h>

typedef struct
{
    OXTStringRef				save_path;
	OXTSystemFileHandle *	file;
	
	uint32_t				session_count;
	OXTSession **			session;
} OXTSessionIndex, *OXTSessionIndexRef;

////////////////////////////////////////////////////////////////////////////////

extern bool OXTSystemLockFile(IO_handle p_file, bool p_shared, bool p_wait);
// OXT-Beyond: lets the file's owner alone read and write it, where the
// system has file modes
extern void OXTSystemMakeFilePrivate(IO_handle p_file);
// OXT-Beyond: false for an open file that has since been deleted
extern bool OXTSystemFileIsLinked(IO_handle p_file);

////////////////////////////////////////////////////////////////////////////////

bool OXTSessionGenerateID(OXTStringRef &r_id);
void OXTSessionRefreshExpireTime(OXTSession *p_session);

bool OXTSessionOpenIndex(OXTSessionIndexRef &r_index);
bool OXTSessionCloseIndex(OXTSessionIndexRef p_index, bool p_update);
void OXTSessionDisposeIndex(OXTSessionIndexRef p_index);
bool OXTSessionIndexAddSession(OXTSessionIndexRef p_index, OXTSession *p_session);

bool OXTSessionWriteIndex(OXTSessionIndexRef p_index);
bool OXTSessionReadIndex(OXTSessionIndexRef p_index);

bool OXTSessionOpenSession(OXTStringRef p_save_path, OXTSession *p_session);
bool OXTSessionCreateSession(OXTSessionIndexRef p_index, OXTStringRef p_session_id, OXTSession *&r_session);
bool OXTSessionCloseSession(OXTSession *p_session, bool p_update);
void OXTSessionDisposeSession(OXTSession *p_session);
bool OXTSessionCopySession(OXTSession *p_src, OXTSession *&r_dst);
bool OXTSessionWriteSession(OXTSession *p_session);
bool OXTSessionReadSession(OXTSession *p_session);

////////////////////////////////////////////////////////////////////////////////

bool OXTSessionOpenIndex(OXTSessionIndexRef &r_index)
{
	bool t_success = true;
	
	OXTSessionIndexRef t_index = nil;

	t_success = OXTMemoryNew(t_index);
	
	OXTAutoStringRef t_save_path;
	if (t_success)
		t_success = OXTS_get_session_save_path(&t_save_path);
	
	if (t_success)
        t_success = OXTStringCopy(*t_save_path, t_index->save_path);
	
	OXTAutoStringRef t_path_string;
	if (t_success)
        t_success = OXTStringFormat(&t_path_string, "%@/lcsessions.idx", t_index->save_path);
	
	// open file
	if (t_success)
		t_success = NULL != (t_index->file = OXTsystem->OpenFile(*t_path_string, kOXTOpenFileModeUpdate, false));

	// OXT-Beyond: the index names every session and the address it came
	// from, and it was made readable by every user of the machine. It is
	// written after this, so nothing is in it while it can still be read.
	if (t_success)
		OXTSystemMakeFilePrivate(t_index->file);

	// lock file
	if (t_success)
		t_success = OXTSystemLockFile(t_index->file, false, true);
	
	// read index
	if (t_success && t_index->file->GetFileSize() > 0)
		t_success = OXTSessionReadIndex(t_index);
	
	if (t_success)
		r_index = t_index;
	else
		OXTSessionCloseIndex(t_index, false);
	
	return t_success;
}

void OXTSessionDisposeIndex(OXTSessionIndexRef p_index)
{
	if (p_index == NULL)
		return;
	
    OXTValueRelease(p_index->save_path);
	
	if (p_index->session != NULL)
	{
		for (uint32_t i = 0; i < p_index->session_count; i++)
		{
			OXTSessionDisposeSession(p_index->session[i]);
		}
		OXTMemoryDeleteArray(p_index->session);
	}
	OXTMemoryDelete(p_index);
}

bool OXTSessionCloseIndex(OXTSessionIndexRef p_index, bool p_update)
{
	bool t_success = true;
	
	if (p_index == NULL)
		return true;
	
	if (p_index->file != NULL)
	{
		if (p_update)
		{
			// write data to file
			t_success = p_index->file->Seek(0, 1);
			if (t_success)
				t_success = OXTSessionWriteIndex(p_index);
			if (t_success)
				t_success = p_index->file->Flush();
			if (t_success)
				t_success = p_index->file->Truncate();
		}
		p_index->file->Close();
	}
	
	OXTSessionDisposeIndex(p_index);
	
	return t_success;
}

bool OXTSessionIndexAddSession(OXTSessionIndexRef p_index, OXTSession *p_session)
{
	// (The copy comes first: an entry of the index is always a session)
	OXTAutoCustomPointer<OXTSession, OXTSessionDisposeSession> t_copy;
	if (!OXTSessionCopySession(p_session, &t_copy) ||
		!OXTMemoryResizeArray(p_index->session_count + 1, p_index->session, p_index->session_count))
		return false;

	p_index->session[p_index->session_count - 1] = t_copy.Release();
	return true;
}

bool OXTSessionIndexRemoveSession(OXTSessionIndexRef p_index, OXTSession *p_session)
{
	for (uint32_t i = 0; i < p_index->session_count; i++)
	{
		if (OXTCStringEqual(p_session->id, p_index->session[i]->id) && OXTCStringEqual(p_session->ip, p_index->session[i]->ip))
		{
			OXTSessionDisposeSession(p_index->session[i]);
			OXTMemoryMove(p_index->session + i, p_index->session + i + 1, (p_index->session_count - i - 1) * sizeof(OXTSession*));
			p_index->session_count -= 1;
			
			return true;
		}
	}
	
	return false;
}

////////

bool write_uint32(OXTSystemFileHandle *p_file, uint32_t p_val)
{
	return p_file->Write(&p_val, sizeof(p_val));
}

bool write_real64(OXTSystemFileHandle *p_file, real64_t p_val)
{
	return p_file->Write(&p_val, sizeof(p_val));
}

bool write_cstring(OXTSystemFileHandle *p_file, const char *p_string)
{
	uint32_t t_strlen = OXTCStringLength(p_string);
	if (!write_uint32(p_file, t_strlen))
		return false;

	return p_file->Write(p_string, t_strlen);
}

bool write_binary(OXTSystemFileHandle *p_file, void *p_data, uint32_t p_length)
{	
	if (!write_uint32(p_file, p_length))
		return false;
	
	return p_file->Write(p_data, p_length);
}

// OXT-Beyond: The index and the files of the sessions are read with this. One of
// them can end before all that it says it has: the disk was full when it was
// written, or the request was ended meanwhile. So each length is compared with
// what is left of the file before there is memory for it. (It was believed: an
// index that says it has billions of sessions took all memory, and one with a
// string of 4 GB ended the engine.)
class OXTSessionFileReader
{
public:
	OXTSessionFileReader(OXTSystemFileHandle *p_file)
		: m_file(p_file), m_left(p_file->GetFileSize()), m_is_cut_off(false)
	{
	}

	// How much of the file is not read yet.
	uint64_t GetLeft() const
	{
		return m_left;
	}

	// Whether something was not there any more that the file says it has. What
	// reads the file goes on without it then. Every other failure is one of
	// the disk or the memory.
	bool IsCutOff() const
	{
		return m_is_cut_off;
	}

	template<typename T> bool ReadNumber(T &r_value)
	{
		return Has(sizeof(T)) && ReadBytes(&r_value, sizeof(T));
	}

	// The data and a zero after it
	bool ReadData(char *&r_data, uint32_t &r_length)
	{
		uint32_t t_length;
		if (!ReadNumber(t_length) || !Has(t_length))
			return false;

		char *t_data = nil;
		if (t_length == UINT32_MAX || !OXTMemoryAllocate(t_length + 1, t_data))
			return false;
		if (!ReadBytes(t_data, t_length))
		{
			OXTMemoryDeallocate(t_data);
			return false;
		}

		t_data[t_length] = '\0';
		r_data = t_data;
		r_length = t_length;
		return true;
	}

	bool ReadCString(char *&r_string)
	{
		uint32_t t_length;
		return ReadData(r_string, t_length);
	}

private:
	bool Has(uint32_t p_length)
	{
		if (p_length > m_left)
			m_is_cut_off = true;
		return p_length <= m_left;
	}

	bool ReadBytes(void *p_buffer, uint32_t p_length)
	{
		uint32_t t_read;
		if (!m_file->Read(p_buffer, p_length, t_read) || t_read != p_length)
			return false;
		m_left -= p_length;
		return true;
	}

	OXTSystemFileHandle *m_file;
	uint64_t m_left;
	bool m_is_cut_off;
};

// session index file format:
// entry count (uint32_t)
// followed by entries of format:
// session id (string) + originating ip (string) + session filename (string) + expires (uint32_t seconds)

bool OXTSessionWriteIndex(OXTSessionIndexRef p_index)
{
	bool t_success = true;
	
	t_success = write_uint32(p_index->file, p_index->session_count);

	for (uint32_t i = 0; t_success && i < p_index->session_count; i++)
	{
		t_success = write_cstring(p_index->file, p_index->session[i]->id) &&
					write_cstring(p_index->file, p_index->session[i]->ip) &&
					write_cstring(p_index->file, p_index->session[i]->filename) &&
					write_real64(p_index->file, p_index->session[i]->expires);
	}
	
	return t_success;
}

// The file of a session is named "<address>_<ID>" (OXTSessionCreateSession)
static bool OXTSessionHasItsFileName(const OXTSession *p_session)
{
	size_t t_length = strlen(p_session->ip);
	return strncmp(p_session->filename, p_session->ip, t_length) == 0 &&
			p_session->filename[t_length] == '_' &&
			strcmp(p_session->filename + t_length + 1, p_session->id) == 0;
}

bool OXTSessionReadIndex(OXTSessionIndexRef p_index)
{
	OXTSessionFileReader t_reader(p_index->file);

	// OXT-Beyond: of an index that is cut off, the sessions before that place
	// stay, and it is written without the others. (No session could start any
	// more, on any page, until somebody deleted the file.)
	uint32_t t_count;
	if (!t_reader.ReadNumber(t_count))
		return t_reader.IsCutOff();

	// (Each has the lengths of its three strings, and when it expires)
	uint64_t t_most = t_reader.GetLeft() / (3 * sizeof(uint32_t) + sizeof(real64_t));
	if (t_count > t_most)
		t_count = uint32_t(t_most);
	if (!OXTMemoryNewArray(t_count, p_index->session))
		return false;

	while (t_count-- > 0)
	{
		OXTAutoCustomPointer<OXTSession, OXTSessionDisposeSession> t_session;
		if (!OXTMemoryNew(&t_session))
			return false;
		if (!t_reader.ReadCString(t_session->id) ||
			!t_reader.ReadCString(t_session->ip) ||
			!t_reader.ReadCString(t_session->filename) ||
			!t_reader.ReadNumber(t_session->expires))
			return t_reader.IsCutOff();

		// (One with a file of another name, which could be anywhere, is damaged
		// too, or was not written by an engine)
		if (OXTSessionHasItsFileName(*t_session))
			p_index->session[p_index->session_count++] = t_session.Release();
	}

	return true;
}

// session file format:
// entry count (uint32_t)
// followed by entries of format:
// entry key (binary data) + entry value (binary data)

bool OXTSessionWriteSession(OXTSession *p_session)
{
	bool t_success = true;
	
	t_success = write_binary(p_session->filehandle, p_session->data, p_session->data_length);

	return t_success;
}

bool OXTSessionReadSession(OXTSession *p_session)
{
	// OXT-Beyond: what was in a file that is cut off is lost, and the session
	// begins with nothing in it. (Each page of this visitor failed until the
	// session expired.)
	OXTSessionFileReader t_reader(p_session->filehandle);
	return t_reader.ReadData(p_session->data, p_session->data_length) ||
			t_reader.IsCutOff();
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: a session's file is named "<address>_<ID>" in the session
// folder, and the ID is whatever the browser's cookie says. An ID with a
// folder separator in it named a file somewhere else: on Windows, where
// "..\" needs no folder to exist, "start session" made or rewrote that file
// and the clean-up after the session expired deleted it. (On other systems
// the path did not open, and "start session" failed.) A backslash is a
// separator on Windows only and a legal character of a name elsewhere, where
// it stays allowed.
static bool OXTSessionNameIsFileName(const char *p_name)
{
	for (; *p_name != '\0'; p_name++)
	{
		if (*p_name == '/')
			return false;
#ifdef _WINDOWS_SERVER
		if (*p_name == '\\')
			return false;
#endif
	}
	return true;
}

static bool OXTSessionIdIsFileName(OXTStringRef p_session_id)
{
	OXTAutoStringRefAsCString t_chars;
	return t_chars.Lock(p_session_id) && OXTSessionNameIsFileName(*t_chars);
}

static OXTAutoStringRef
OXTSessionGetRemoteAddress()
{
    OXTAutoStringRef t_remote_addr;
    if (!OXTS_getenv(OXTSTR("REMOTE_ADDR"), &t_remote_addr))
        t_remote_addr = kOXTEmptyString;
    return t_remote_addr;
}

bool OXTSessionFindMatchingSession(OXTSessionIndexRef p_index, OXTStringRef p_session_id, OXTSession *&r_session)
{
    OXTAutoStringRef t_remote_addr = OXTSessionGetRemoteAddress();

	for (uint32_t i = 0; i < p_index->session_count; i++)
	{
        if (OXTStringIsEqualToCString(p_session_id,
                                     p_index->session[i]->id,
                                     kOXTCompareExact) &&
            OXTStringIsEqualToCString(*t_remote_addr,
                                     p_index->session[i]->ip,
                                     kOXTCompareExact))
		{
			r_session = p_index->session[i];
			return true;
		}
	}
	
	return false;
}

// OXT-Beyond: the expiry of a session is read from the index again once its
// file is this request's. OXTSessionStart copies the session's entry, lets the
// index go, and only then waits for the file (see there); a request that had
// the file meanwhile wrote the index as it ended (OXTSessionCloseSession), so
// the copy could be out of date. A session that request had just made had no
// expiry yet in the copy: its $_SESSION was not read, and this request wrote
// what it began from nothing over it. The locks are taken in the order
// OXTSessionCloseSession takes them, the session's file and then the index.
// An entry that is not there (the clean-up took it) leaves the copy as it was,
// and so does an index that does not open.
static void OXTSessionReadExpiry(OXTSession *p_session)
{
	OXTSessionIndexRef t_index = NULL;
	if (!OXTSessionOpenIndex(t_index))
		return;
	
	OXTAutoStringRef t_session_id;
	OXTSession *t_index_session = NULL;
	if (OXTStringCreateWithCString(p_session->id, &t_session_id) &&
		OXTSessionFindMatchingSession(t_index, *t_session_id, t_index_session))
		p_session->expires = t_index_session->expires;
	
	OXTSessionCloseIndex(t_index, false);
}

bool OXTSessionOpenSession(OXTStringRef p_save_path, OXTSession *p_session)
{
	bool t_success = true;
	
	OXTAutoStringRef t_path_string;
    t_success = OXTStringFormat(&t_path_string, "%@/%s", p_save_path, p_session->filename);
	
	// OXT-Beyond: the session file is opened again if it was deleted before
	// this request had its lock. OXTSessionStart lets the index go before it
	// opens the file, and the clean-up at the end of another request
	// (OXTSessionCleanup), which takes the index, deletes the file of a session
	// that has expired, or that a request has just made and not yet ended,
	// whenever nobody has the file locked: so between the open and the lock
	// here it could delete the file this request then locked, read and wrote,
	// and the session's next request found no file. (Before, the index was
	// held until the lock was taken, which kept the clean-up out.) A file
	// still in its folder once locked is the session's, and no clean-up
	// deletes it while it is locked. Where an open file cannot be deleted
	// (Windows) the first file is always kept. A few attempts, so that no
	// request goes on for ever; after them the file is kept as it was.
	for (uint32_t t_attempt = 1; t_success; t_attempt++)
	{
		t_success = NULL != (p_session->filehandle = OXTsystem->OpenFile(*t_path_string, kOXTOpenFileModeUpdate, false));
		
		// OXT-Beyond: $_SESSION is this site's alone (see OXTSessionOpenIndex)
		if (t_success)
			OXTSystemMakeFilePrivate(p_session->filehandle);
		
		if (t_success)
			t_success = OXTSystemLockFile(p_session->filehandle, false, true);
		
		if (!t_success || t_attempt >= 8 || OXTSystemFileIsLinked(p_session->filehandle))
			break;
		
		p_session->filehandle->Close();
		p_session->filehandle = NULL;
	}
	
	if (t_success)
		OXTSessionReadExpiry(p_session);
	
	if (t_success && p_session->filehandle->GetFileSize() > 0 && p_session->expires > OXTS_time())
		t_success = OXTSessionReadSession(p_session);
	
	return t_success;
}

bool OXTSessionCreateSession(OXTSessionIndexRef p_index, OXTStringRef p_session_id, OXTSession *&r_session)
{
    OXTAutoStringRef t_remote_addr = OXTSessionGetRemoteAddress();

    OXTAutoStringRef t_session_id;
    if (p_session_id != nullptr && !OXTStringIsEmpty(p_session_id))
    {
        t_session_id = p_session_id;
    }
    else
    {
        if (!OXTSessionGenerateID(&t_session_id))
            return false;
    }

    OXTAutoStringRefAsCString t_remote_addr_chars;
    OXTAutoStringRefAsCString t_session_id_chars;
    if (!(t_remote_addr_chars.Lock(*t_remote_addr) &&
          t_session_id_chars.Lock(*t_session_id)))
        return false;

    OXTAutoCustomPointer<OXTSession,OXTSessionDisposeSession> t_session;

    if (OXTMemoryNew(&t_session) &&
        OXTCStringClone(*t_remote_addr_chars, t_session->ip) &&
        OXTCStringClone(*t_session_id_chars, t_session->id) &&
        OXTCStringFormat(t_session->filename, "%s_%s",
                        *t_remote_addr_chars, t_session->id) &&
        OXTSessionIndexAddSession(p_index, *t_session))
    {
        r_session = t_session.Release();
        return true;
    }

    return false;
}

bool OXTSessionCopySession(OXTSession *p_src, OXTSession *&r_dst)
{
	bool t_success = true;
	
	OXTSession *t_session = nil;
	t_success = OXTMemoryNew(t_session);
	
	if (t_success)
		t_success = OXTCStringClone(p_src->id, t_session->id);
	if (t_success)
		t_success = OXTCStringClone(p_src->ip, t_session->ip);
	if (t_success)
		t_success = OXTCStringClone(p_src->filename, t_session->filename);
	if (t_success)
		t_session->expires = p_src->expires;
	
	if (t_success)
		r_dst = t_session;
	else
		OXTSessionDisposeSession(t_session);
	
	return t_success;
}

void OXTSessionDisposeSession(OXTSession *p_session)
{
	if (p_session == NULL)
		return;
	
	OXTCStringFree(p_session->id);
	OXTCStringFree(p_session->ip);
	OXTCStringFree(p_session->filename);

	OXTMemoryDeallocate(p_session->data);
	
	OXTMemoryDelete(p_session);
}

bool OXTSessionCloseSession(OXTSession *p_session, bool p_update)
{
	bool t_success = true;
	
	if (p_session == NULL)
		return true;
	
	if (p_update)
	{
		OXTSessionIndexRef t_index = NULL;
		OXTSession *t_index_session = NULL;
		
		t_success = OXTSessionOpenIndex(t_index);
		if (t_success)
		{
			OXTAutoStringRef t_session_id;
			OXTMust(OXTStringCreateWithCString(p_session->id, &t_session_id));
			if (!OXTSessionFindMatchingSession(t_index, *t_session_id, t_index_session))
			{
				t_success = OXTSessionIndexAddSession(t_index, p_session);
				if (t_success)
					t_success = OXTSessionFindMatchingSession(t_index, *t_session_id, t_index_session);
			}
		}
		if (t_success)
			OXTSessionRefreshExpireTime(t_index_session);

		OXTSessionCloseIndex(t_index, true);
	}
	if (p_session->filehandle != NULL)
	{
		if (p_update)
		{
			if (t_success)
				t_success = p_session->filehandle->Seek(0, 1);
			if (t_success)
				t_success = OXTSessionWriteSession(p_session);
			if (t_success)
				t_success = p_session->filehandle->Flush();
			if (t_success)
				t_success = p_session->filehandle->Truncate();
		}
		p_session->filehandle->Close();
	}
	
	OXTSessionDisposeSession(p_session);
	
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTSessionStart(OXTStringRef p_session_id, bool p_known_only, OXTSessionRef &r_session)
{
	bool t_success = true;
	
	OXTSessionIndexRef t_index = NULL;
	OXTSession *t_session = NULL;
	OXTSession *t_index_session = NULL;
	bool t_created = false;
	OXTAutoStringRef t_save_path;
	
	// OXT-Beyond: an ID that could not be a file's name is not looked up and
	// not taken: the session gets a new ID, as if none had been sent (see
	// OXTSessionNameIsFileName)
	if (p_session_id != NULL && !OXTSessionIdIsFileName(p_session_id))
		p_session_id = NULL;
	
	t_success = OXTSessionOpenIndex(t_index);
	
	if (t_success)
	{
		// OXT-Beyond: an id that names no session for this address has always
		// been given a session of its own, under that id. So a page that
		// sends a visitor to the site with a cookie whose id it chose knows
		// the id of the session the visitor then starts, and once the visitor
		// has signed in, that session is the page's too (session fixation).
		// When p_known_only, such an id, or one whose session has expired, is
		// not taken: the session gets a new id, as if none had been sent, and
		// the cookie names it.
		if (p_session_id != NULL  && OXTSessionFindMatchingSession(t_index, p_session_id, t_index_session) &&
			!(p_known_only && t_index_session->expires <= OXTS_time()))
		{
			t_success = OXTSessionCopySession(t_index_session, t_session);
		}
		else
		{
			t_success = OXTSessionCreateSession(t_index, p_known_only ? NULL : p_session_id, t_session);
			t_created = t_success;
		}
		
		OXTAutoStringRef t_session_name;
		if (t_success)
			t_success = OXTS_get_session_name(&t_session_name);
			
		if (t_success)
		{
			OXTAutoStringRef t_session_id_str;
			OXTMust(OXTStringCreateWithCString(t_session->id, &t_session_id_str));
			t_success = OXTServerSetSessionCookie(*t_session_name, *t_session_id_str, 0);
		}
		
		// OXT-Beyond: in the sessionStrictMode the index's copy of a session
		// this request made gets an expiry now. OXTSessionCreateSession adds
		// it with none, and only OXTSessionCloseSession, at the end of the
		// request, gave it one; so a second request with the new id that came
		// in meanwhile (the cookie goes out with the page's first output)
		// found an expired session and got yet another id, with an empty
		// $_SESSION. By default an expired session is taken all the same, so
		// there the index is written as before.
		if (t_success && p_known_only && t_created)
		{
			OXTAutoStringRef t_new_id;
			OXTSession *t_new_entry = NULL;
			if (OXTStringCreateWithCString(t_session->id, &t_new_id) &&
				OXTSessionFindMatchingSession(t_index, *t_new_id, t_new_entry))
				OXTSessionRefreshExpireTime(t_new_entry);
		}

		if (t_success)
			t_success = OXTStringCopy(t_index->save_path, &t_save_path);
	}

	// OXT-Beyond: the index is let go before the session file is waited
	// for. Both were held together: a request whose session file another
	// request had locked held the index while it waited, and the other
	// request needed the index to end (OXTSessionCloseSession), so two
	// requests of one session at a time (two calls a page makes at once)
	// each waited for the other until the web server ended one, and that
	// one's $_SESSION changes were lost. The session file's own lock still
	// keeps two requests from using one session at a time: the second now
	// waits until the first has written it, and goes on from there
	// (OXTSessionReadExpiry).
	if (t_index != NULL)
		t_success &= OXTSessionCloseIndex(t_index, t_success);

	if (t_success)
		t_success = OXTSessionOpenSession(*t_save_path, t_session);

	if (t_success)
		OXTSessionRefreshExpireTime(t_session);
	
	if (t_success)
		r_session = t_session;
	else
	{
		if (t_session != NULL)
			OXTSessionCloseSession(t_session, false);
	}
	
	return t_success;
}

bool OXTSessionCommit(OXTSessionRef p_session)
{
	return OXTSessionCloseSession(p_session, true);
}

void OXTSessionDiscard(OXTSessionRef p_session)
{
	OXTSessionCloseSession(p_session, false);
}
bool OXTSessionExpireSession(OXTStringRef p_id)
{
	bool t_success = true;
	
	OXTSession *t_session = NULL;
	OXTSessionIndexRef t_index = NULL;
	
	t_success = OXTSessionOpenIndex(t_index);
	if (t_success)
	{
		if (OXTSessionFindMatchingSession(t_index, p_id, t_session))
			t_session->expires = OXTS_time() - 60 * 60 * 24;
	}
	if (t_index)
		t_success &= OXTSessionCloseIndex(t_index, t_success);
	
	return t_success;
}

bool OXTSessionExpireCookie()
{
	OXTAutoStringRef t_session_name;
	OXTMust(OXTS_get_session_name(&t_session_name));
	
	return OXTServerSetSessionCookie(*t_session_name, OXTSTR("EXPIRE"), OXTS_time() - 60 * 60 * 24);
}

bool OXTSessionExpire(OXTStringRef p_id)
{
	return OXTSessionExpireSession(p_id) && OXTSessionExpireCookie();
}

bool OXTSessionCleanup(void)
{
	bool t_success = true;
	
	OXTSessionIndexRef t_index = NULL;
	t_success = OXTSessionOpenIndex(t_index);
	
	real8 t_time;
	t_time = OXTS_time();
	
	for (uint32_t i = 0; t_success && i < t_index->session_count; i++)
	{
		if (t_index->session[i]->expires <= t_time)
		{
			bool t_deleted = false;
			// check file not locked
			OXTSystemFileHandle *t_file;
			OXTAutoStringRef t_full_path_string;
            // OXT-Beyond: an entry an older engine wrote for an ID that names
            // a file outside the session folder is dropped, and that file
            // left alone
            if (!OXTSessionNameIsFileName(t_index->session[i]->filename))
                t_deleted = true;
            else if (!OXTStringFormat(&t_full_path_string, "%@/%s", t_index->save_path, t_index->session[i]->filename))
                break;
            else if (OXTS_exists(*t_full_path_string, True))
			{
				t_file = OXTsystem->OpenFile(*t_full_path_string, kOXTOpenFileModeRead, false);
				if (t_file != NULL)
				{
					bool t_locked = false;
					t_locked = OXTSystemLockFile(t_file, false, false);
					t_file->Close();
					
					if (t_locked)
						t_deleted = OXTsystem->DeleteFile(*t_full_path_string);
				}
			}
			else
				t_deleted = true;

			if (t_deleted)
				OXTSessionIndexRemoveSession(t_index, t_index->session[i]);
		}
	}
	
	if (t_index != NULL)
		t_success &= OXTSessionCloseIndex(t_index, t_success);
	
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

#include "md5.h"

static const char *s_hex_char = "0123456789ABCDEF";
bool byte_to_hex(uint8_t *p_src, uint32_t p_len, OXTStringRef &r_hex)
{
    char_t *t_dst, *t_ptr;
    if (!OXTMemoryAllocate(p_len * 2, t_dst))
        return false;

    t_ptr = t_dst;
    
	for (uint32_t i = 0; i < p_len; i++)
	{
        *t_ptr++ = s_hex_char[(p_src[i] >> 4)];
        *t_ptr++ = s_hex_char[(p_src[i] & 0xF)];
    }
    
    return OXTStringCreateWithNativeCharsAndRelease(t_dst, p_len * 2, r_hex);
}
				 
bool OXTSessionGenerateID(OXTStringRef &r_id)
{
	// php calculates session ids by hashing a string composed of REMOTE_ADDR, time in seconds & milliseconds, and a random value

	OXTAutoStringRef t_remote_addr_string;
	const char *t_remote_addr;
	t_remote_addr = NULL;

	if (OXTS_getenv(OXTSTR("REMOTE_ADDR"), &t_remote_addr_string))
		t_remote_addr = OXTStringGetCString(*t_remote_addr_string);
		
	time_t t_time;
	time(&t_time);
	
	OXTAutoDataRef t_randombytes;

	// (without them the id could be guessed: there is no session then)
	if (!OXTSRandomData (64, &t_randombytes))
		return false;
	
	md5_state_t t_state;
	md5_byte_t t_digest[16];
	md5_init(&t_state);
	if (t_remote_addr != NULL)
		md5_append(&t_state, (md5_byte_t *)t_remote_addr, OXTCStringLength(t_remote_addr));
	md5_append(&t_state, (md5_byte_t *)&t_time, sizeof(t_time));
	md5_append(&t_state, (md5_byte_t *)OXTDataGetBytePtr(*t_randombytes), 64);
	md5_finish(&t_state, t_digest);
	
	return byte_to_hex((uint8_t*)t_digest, 16, r_id);
}

void OXTSessionRefreshExpireTime(OXTSession *p_session)
{
	p_session->expires = OXTS_time() + OXTS_get_session_lifetime();
}
