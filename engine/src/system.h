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
   Seth Morrow (2026) and Emily-Elizabeth Howard (2026); its Git history and
   CHANGELOG.md say what changed. */

#ifndef __OXT_SYSTEM__
#define __OXT_SYSTEM__

#include "oxtio.h"
#include "osspec.h"

#if !defined(_WINDOWS_SERVER) && !defined(_WINDOWS_DESKTOP)
#include <errno.h>
#include <sys/mman.h>
#include <unistd.h>

#if defined(_MAC_SERVER) || defined(_MAC_DESKTOP)
#define ftello64(a) ftello(a)
#define fseeko64(a, b, c) fseeko(a, b, c)
#define pread64(a, b, c, d) pread(a, b, c, d)

#define opendir64(a) opendir(a)
#define readdir64(a) readdir(a)
#define closedir64(a) closedir(a)
#define DIR64 DIR
#endif

#endif // Mac and Linux-specific includes for file mapping

enum
{
    kOXTSystemFileSeekSet = 1,
    kOXTSystemFileSeekCurrent = 0,
    kOXTSystemFileSeekEnd = -1,
};

struct OXTDateTime;
struct OXTDateTimeLocale;

struct OXTSystemFolderEntry
{
	OXTStringRef name;
	int64_t data_size;
	int64_t resource_size;
	uint64_t creation_time;
	uint64_t modification_time;
	uint64_t access_time;
	uint64_t backup_time;
	uint32_t user_id;
	uint32_t group_id;
	uint32_t permissions;
	uint32_t file_creator;
	char* file_type;
	bool is_folder;
};

typedef bool (*OXTSystemListFolderEntriesCallback)(void *p_context, const OXTSystemFolderEntry *p_entry);
typedef bool (*OXTSystemHostResolveCallback)(void *p_context, OXTStringRef p_host);

struct OXTSystemFileHandle
{
    virtual void Close(void) = 0;

    // Returns true if an attempt has been made to read past the end of the
    // stream.
    virtual bool IsExhausted(void) = 0;

	/* Attempt to read p_length bytes from the file handle.  Returns
	 * true iff p_length bytes are successfully read.  Partial reads
	 * may modify p_buffer, r_read and the file handle state, but
	 * should still return false. */
    virtual bool Read(void *p_buffer, uint32_t p_length, uint32_t& r_read) = 0;
    
	virtual bool Write(const void *p_buffer, uint32_t p_length) = 0;
    
	virtual bool Seek(int64_t offset, int p_dir) = 0;
	
	virtual bool Truncate(void) = 0;
	virtual bool Sync(void) = 0;
	virtual bool Flush(void) = 0;

	// Writes what the file still holds back, before it is closed. (The files
	// of Windows hold nothing back, and a flush there waits for the disk
	// itself: they do nothing here.)
	virtual bool EndWriting(void)
	{
		return Flush();
	}
	
	virtual bool PutBack(char p_char) = 0;
	
	virtual int64_t Tell(void) = 0;
	
	virtual void *GetFilePointer(void) = 0;
	virtual uint64_t GetFileSize(void) = 0;
    
    virtual bool TakeBuffer(void*& r_buffer, size_t& r_length) = 0;

    // Polymorphic - needs virtual destructor
    virtual ~OXTSystemFileHandle()
    {
        ;
    }
};

////////////////////////////////////////////////////////////////////////////////

class OXTMemoryFileHandle: public OXTSystemFileHandle
{
public:
	OXTMemoryFileHandle(void)
	{
		m_buffer = NULL;
		m_pointer = 0;
		m_length = 0;
		m_capacity = 0;
        // SN-2015-02-11: [[ Bug 14531 ]] Initially not EOF
        m_is_eof = false;
	}
	
	OXTMemoryFileHandle(const void *p_data, size_t p_length)
	{
		m_buffer = (char *)p_data;
		m_pointer = 0;
		m_length = p_length;
		m_capacity = 0;
        // SN-2015-02-11: [[ Bug 14531 ]] Initially not EOF
        m_is_eof = false;
	}
	
	bool TakeBuffer(void*& r_buffer, size_t& r_length)
	{
		r_buffer = (char *)realloc(m_buffer, m_length);
		r_length = (size_t)m_length;
		
		// (The block as it was does as well when it can't be made smaller)
		if (r_buffer == NULL && m_length != 0)
			r_buffer = m_buffer;
        
		m_buffer = NULL;
		m_length = 0;
		m_capacity = 0;
		m_pointer = 0;
        // SN-2015-02-11: [[ Bug 14531 ]] Not EOF anymore
        m_is_eof = false;
        
        return (r_buffer != nil);
	}
	
	void Close(void)
	{
		if (m_capacity != 0)
			free(m_buffer);
		delete this;
	}
    
    virtual bool IsExhausted(void)
    {
        // SN-2015-02-11: [[ Bug 14531 ]] Updated to a bool
        return m_is_eof;
    }
    
    bool Read(void *p_buffer, uint32_t p_length, uint32_t& r_read)
    {
        // SN-2015-02-11: [[ Bug 14531 ]] We are only EOF if we
        //  are asked more than what we have.
        if (p_length > m_length - m_pointer)
        {
            r_read = (uint32_t)(m_length - m_pointer);
            m_is_eof = true;
        }
        else
        {
            m_is_eof = false;
            r_read = p_length;
        }
        
        memcpy(p_buffer, m_buffer + m_pointer, r_read);
        m_pointer += r_read;

        return true;
    }
	
	bool Write(const void *p_buffer, uint32_t p_length)
	{
		// If we aren't writable then its an error (writable buffers start off with
		// nil buffer pointer, and 0 capacity).
		if (m_buffer != NULL && m_capacity == 0)
			return false;
		
		// If there isn't enough room, extend. (By half of what there is, or more:
		// Windows copies all of it each time)
		if (m_pointer + p_length > m_capacity)
		{
			size_t t_needed_capacity, t_new_capacity;
			t_needed_capacity = (m_pointer + p_length + 4096) & ~4095;
			t_new_capacity = OXTMax(t_needed_capacity, (m_capacity + m_capacity / 2) & ~4095);
			
			void *t_new_buffer;
			t_new_buffer = realloc(m_buffer, t_new_capacity);
			if (t_new_buffer == NULL && t_new_capacity > t_needed_capacity)
			{
				t_new_capacity = t_needed_capacity;
				t_new_buffer = realloc(m_buffer, t_new_capacity);
			}
			if (t_new_buffer == NULL)
			{
				OXTErrorThrowOutOfMemory();
				return false;
			}
			
			m_buffer = static_cast<char *>(t_new_buffer);
			m_capacity = t_new_capacity;
		}

		memcpy(m_buffer + m_pointer, p_buffer, p_length);
		m_pointer += p_length;
		m_length = OXTMax(m_pointer, m_length);
        // SN-2015-02-11: [[ Bug 14531 ]] We are no longer at
        //  the EOF position once we have written.
        m_is_eof = false;
        
		return true;
	}
	
	bool Seek(int64_t p_offset, int p_dir)
	{
		int64_t t_base;
		if (p_dir == 0)
			t_base = m_pointer;
		else if (p_dir < 0)
			t_base = m_length;
		else
			t_base = 0;
		
		int64_t t_new_offset;
		t_new_offset = p_offset + t_base;
		if (t_new_offset < 0 || size_t(t_new_offset) > m_length)
			return false;
		
        // SN-2015-02-11: [[ Bug 14531 ]] We are no longer at
        //  the EOF position, since we have moved.
        m_is_eof = false;

		m_pointer = (size_t)t_new_offset;
		return true;
	}
	
	bool PutBack(char c)
	{
		if (m_pointer == 0)
			return false;
		
		m_pointer -= 1;
        // SN-2015-02-11: [[ Bug 14531 ]] We are no longer at
        //  the EOF position,
		return true;
	}
	
	int64_t Tell(void)
	{
		return m_pointer;
	}
	
	uint64_t GetFileSize(void)
	{
		return m_length;
	}
	
	void *GetFilePointer(void)
	{
		return m_buffer;
	}
	
	bool Truncate(void)
	{
		if (m_capacity != 0)
		{
			m_length = m_pointer;
			return true;
		}
        
		return false;
	}
	
	bool Sync(void)
	{
		return true;
	}
	
	bool Flush(void)
	{
		return true;
	}
	
protected:
	char *m_buffer;
	size_t m_pointer;
	size_t m_length;
	size_t m_capacity;
    // SN-2015-02-11: [[ Bug 14531 ]] Added a bool.
    //  We don't want m_pointer to go over m_length,
    //  but we need to know when we tried to read
    //  *more* than we had - which is the EOF 'state'.
    bool m_is_eof;
};

////////////////////////////////////////////////////////////////////////////////

#if defined(_LINUX_DESKTOP) || defined(_LINUX_SERVER) || defined(_MAC_DESKTOP) || defined(_MAC_SERVER)
// OXT-Beyond: a file that is only read. It is as long as it was when it was
//   opened, and each read command of a script sees what is in it at that moment.
//   Both were so when such a file was mapped into memory, but there the engine
//   ended with a bus error when it read from a file that had become shorter: a
//   script had put less into it, or another program had begun to write it anew.
//   Now such a read has the bytes that are there, and then comes the end.
class OXTReadOnlyFileHandle: public OXTMemoryFileHandle
{
public:
    OXTReadOnlyFileHandle(int p_fd, size_t p_length)
    : OXTMemoryFileHandle(nullptr, p_length)
    {
        m_fd = p_fd;
        m_ahead_start = 0;
        m_ahead_length = 0;
    }
    
    void Close(void)
    {
        close(m_fd);
        OXTMemoryFileHandle::Close();
    }
    
    bool Read(void *p_buffer, uint32_t p_length, uint32_t& r_read)
    {
        size_t t_wanted;
        t_wanted = OXTMin((size_t)p_length, m_length - m_pointer);
        
        size_t t_read;
        bool t_success;
        t_read = 0;
        t_success = true;
        while (t_read < t_wanted)
        {
            // What was read ahead is for the many reads of a few bytes that
            // follow each other in one command, or while a stack is loaded
            if (m_pointer < m_ahead_start || m_pointer >= m_ahead_start + m_ahead_length)
            {
                size_t t_count;
                if (t_wanted - t_read >= sizeof(m_ahead))
                {
                    t_success = ReadAt((char *)p_buffer + t_read, t_wanted - t_read, t_count);
                    if (!t_success || t_count == 0)
                        break;
                    
                    m_pointer += t_count;
                    t_read += t_count;
                    continue;
                }
                
                m_ahead_length = 0;
                t_success = ReadAt(m_ahead, OXTMin(sizeof(m_ahead), m_length - m_pointer), t_count);
                if (!t_success || t_count == 0)
                    break;
                
                m_ahead_start = m_pointer;
                m_ahead_length = t_count;
            }
            
            size_t t_offset, t_part;
            t_offset = m_pointer - m_ahead_start;
            t_part = OXTMin(t_wanted - t_read, m_ahead_length - t_offset);
            memcpy((char *)p_buffer + t_read, m_ahead + t_offset, t_part);
            m_pointer += t_part;
            t_read += t_part;
        }
        
        r_read = (uint32_t)t_read;
        m_is_eof = t_success && t_read < p_length;
        return t_success;
    }
    
    bool Write(const void *p_buffer, uint32_t p_length)
    {
        return false;
    }
    
    bool Seek(int64_t p_offset, int p_dir)
    {
        m_ahead_length = 0;
        return OXTMemoryFileHandle::Seek(p_offset, p_dir);
    }
    
    bool Sync(void)
    {
        m_ahead_length = 0;
        return true;
    }
    
    bool TakeBuffer(void*& r_buffer, size_t& r_length)
    {
        return false;
    }
    
private:
    // Reads from where the file is now, up to p_length bytes: none at its end
    bool ReadAt(char *p_buffer, size_t p_length, size_t& r_count)
    {
        // (macOS reads no more than 2 GB at a time)
        ssize_t t_count;
        do
            t_count = pread64(m_fd, p_buffer, OXTMin(p_length, (size_t)1 << 30), m_pointer);
        while (t_count < 0 && errno == EINTR);
        
        r_count = t_count < 0 ? 0 : (size_t)t_count;
        return t_count >= 0;
    }
    
    int m_fd;
    char m_ahead[4096];
    size_t m_ahead_start;
    size_t m_ahead_length;
};
#endif

////////////////////////////////////////////////////////////////////////////////

class OXTCustomFileHandle: public OXTSystemFileHandle
{
public:
	OXTCustomFileHandle(OXTFakeOpenCallbacks *p_callbacks, void *p_state)
	{
		m_state = p_state;
		m_callbacks = p_callbacks;
	}
	
	void Close(void)
	{
		// MW-2011-06-12: Fix memory leak - Close() should delete the handle.
		delete this;
	}
    
    virtual bool IsExhausted(void)
    {
        return m_is_eof;
    }
	
	bool Read(void *p_buffer, uint32_t p_blocksize, uint32_t& r_read)
	{
		if (m_callbacks -> read == nil)
			return false;
        
        IO_stat t_stat;
        
        t_stat = m_callbacks -> read(m_state, p_buffer, p_blocksize, r_read);
        
        if (t_stat == IO_EOF)
        {
            m_is_eof = true;
            return false;
        }
        
        m_is_eof = false;
        
		if (t_stat != IO_NORMAL)
            return false;
        
        return true;
	}
	
	bool Write(const void *p_buffer, uint32_t p_length)
	{
		return false;
	}
	
	bool Seek(int64_t p_offset, int p_dir)
	{
		if (p_dir == 0)
			return m_callbacks -> seek_cur(m_state, p_offset) == IO_NORMAL;
		else if (p_dir > 0)
			return m_callbacks -> seek_set(m_state, p_offset) == IO_NORMAL;
		return false;
	}
    
    bool TakeBuffer(void*& r_buffer, size_t& r_length)
    {
        return false;
    }
	
	bool PutBack(char c)
	{
		return false;
	}
	
	int64_t Tell(void)
	{
		return m_callbacks -> tell(m_state);
	}
	
	uint64_t GetFileSize(void)
	{
		return 0;
	}
	
	void *GetFilePointer(void)
	{
		return nil;
	}
	
	bool Truncate(void)
	{
		return false;
	}
	
	bool Sync(void)
	{
		return true;
	}
	
	bool Flush(void)
	{
		return true;
	}
	
private:
	void *m_state;
	OXTFakeOpenCallbacks *m_callbacks;
    bool m_is_eof;
};

enum OXTServiceType
{
    kOXTServiceTypeMacSystem,
    kOXTServiceTypeWindowsSystem,
    kOXTServiceTypeLinuxSystem,
};

struct OXTServiceInterface
{
};

struct OXTMacSystemServiceInterface: public OXTServiceInterface
{
    virtual bool SetResource(OXTStringRef p_source, OXTStringRef p_type, OXTStringRef p_id, OXTStringRef p_name, OXTStringRef p_flags, OXTStringRef p_value, OXTStringRef& r_error) = 0;    
    virtual bool GetResource(OXTStringRef p_source, OXTStringRef p_type, OXTStringRef p_name, OXTStringRef& r_value, OXTStringRef& r_error) = 0;    
    virtual bool GetResources(OXTStringRef p_source, OXTStringRef p_type, OXTListRef& r_list, OXTStringRef& r_error) = 0;    
    virtual bool CopyResource(OXTStringRef p_source, OXTStringRef p_dest, OXTStringRef p_type, OXTStringRef p_name, OXTStringRef p_newid, OXTStringRef& r_error) = 0;
    virtual bool DeleteResource(OXTStringRef p_source, OXTStringRef p_type, OXTStringRef p_name, OXTStringRef& r_error) = 0;
    virtual void CopyResourceFork(OXTStringRef p_source, OXTStringRef p_destination) = 0;
    virtual void LoadResFile(OXTStringRef p_filename, OXTStringRef& r_data) = 0;
    virtual void SaveResFile(OXTStringRef p_path, OXTDataRef p_data) = 0;
    
    virtual bool ProcessTypeIsForeground(void) = 0;
    virtual bool ChangeProcessType(bool p_to_foreground) = 0;
    
    virtual void Send(OXTStringRef p_message, OXTStringRef p_program, OXTStringRef p_eventtype, Boolean p_reply) = 0;
    virtual void Reply(OXTStringRef p_message, OXTStringRef p_keyword, Boolean p_error) = 0;
    virtual void RequestAE(OXTStringRef p_message, uint2 p_ae, OXTStringRef& r_value) = 0;
    virtual bool RequestProgram(OXTStringRef p_message, OXTStringRef p_program, OXTStringRef& r_result) = 0;
};

struct OXTWindowsSystemServiceInterface: public OXTServiceInterface
{
    virtual bool OXTISendString(OXTStringRef p_command, OXTStringRef& r_result, bool& r_error) = 0;
    
    virtual bool QueryRegistry(OXTStringRef p_key, OXTValueRef& r_value, OXTStringRef& r_type, OXTStringRef& r_error) = 0;
    virtual bool SetRegistry(OXTStringRef p_key, OXTValueRef p_value, OXTSRegistryValueType p_type, OXTStringRef& r_error) = 0;
    virtual bool DeleteRegistry(OXTStringRef p_key, OXTStringRef& r_error) = 0;
    virtual bool ListRegistry(OXTStringRef p_path, OXTListRef& r_list, OXTStringRef& r_error) = 0;
    virtual OXTSRegistryValueType RegistryTypeFromString(OXTStringRef p_type) = 0;
    
    virtual void ResetTime() = 0;
};

struct OXTSystemInterface
{
    virtual OXTServiceInterface *QueryService(OXTServiceType type) = 0;
    
	virtual bool Initialize(void) = 0;
	virtual void Finalize(void) = 0;
	
	virtual void Debug(OXTStringRef p_string) = 0;

	virtual real64_t GetCurrentTime(void) = 0;

	virtual bool GetVersion(OXTStringRef& r_string) = 0;
	virtual bool GetMachine(OXTStringRef& r_string) = 0;
	virtual bool GetAddress(OXTStringRef& r_address) = 0;

	virtual uint32_t GetProcessId(void) = 0;
	
	virtual void Alarm(real64_t p_when) = 0;
	virtual void Sleep(real64_t p_when) = 0;
	
	virtual void SetEnv(OXTStringRef p_name, OXTStringRef p_value) = 0;
	virtual bool GetEnv(OXTStringRef p_name, OXTStringRef& r_value) = 0;
	
	virtual Boolean CreateFolder(OXTStringRef p_path) = 0;
	virtual Boolean DeleteFolder(OXTStringRef p_path) = 0;
	
	virtual Boolean DeleteFile(OXTStringRef p_path) = 0;

	// OXT-Beyond: moves the file or folder at a native path to the user's
	// trash (the Recycle Bin on Windows), as the desktop's file manager
	// does, and reveals one in the desktop's file manager (the Finder,
	// Explorer, ...), selected. Both answer whether they did it; where the
	// system has neither, as on the server and on phones, they do nothing
	// and answer false. From HyperXTalk (Emily-Elizabeth Howard, #538 and
	// #539), with OXT-Beyond's own implementations on Linux
	virtual bool MoveToTrash(OXTStringRef p_native_path)
	{
		return false;
	}
	virtual bool RevealInFileManager(OXTStringRef p_native_path)
	{
		return false;
	}
	
	virtual Boolean RenameFileOrFolder(OXTStringRef p_old_name, OXTStringRef p_new_name) = 0;
	
	virtual Boolean BackupFile(OXTStringRef p_old_name, OXTStringRef p_new_name) = 0;
	virtual Boolean UnbackupFile(OXTStringRef p_old_name, OXTStringRef p_new_name) = 0;
	
	virtual Boolean CreateAlias(OXTStringRef p_target, OXTStringRef p_alias) = 0;
	// NOTE: 'ResolveAlias' returns a standard (not native) path.
	virtual Boolean ResolveAlias(OXTStringRef p_target, OXTStringRef& r_dest) = 0;
	
	virtual bool GetCurrentFolder(OXTStringRef& r_path) = 0;
	///* LEGACY */ char *GetCurrentFolder(void);
	virtual Boolean SetCurrentFolder(OXTStringRef p_path) = 0;
	
	// NOTE: 'GetStandardFolder' returns a standard (not native) path.
	virtual Boolean GetStandardFolder(OXTNameRef p_type, OXTStringRef& r_folder) = 0;
	
    virtual real8 GetFreeDiskSpace() = 0;    
    virtual Boolean GetDevices(OXTStringRef& r_devices) = 0;
    virtual Boolean GetDrives(OXTStringRef& r_drives) = 0;

	virtual Boolean FileExists(OXTStringRef p_path) = 0;
	virtual Boolean FolderExists(OXTStringRef p_path) = 0;
	virtual Boolean FileNotAccessible(OXTStringRef p_path) = 0;
	
	virtual Boolean ChangePermissions(OXTStringRef p_path, uint2 p_mask) = 0;
	virtual uint2 UMask(uint2 p_mask) = 0;
	
    virtual IO_handle DeployOpen(OXTStringRef p_path, intenum_t p_mode)
    {
        return OpenFile(p_path, p_mode, False);
    }
    
	virtual IO_handle OpenFile(OXTStringRef p_path, intenum_t p_mode, Boolean p_map) = 0;
	virtual IO_handle OpenFd(uint32_t fd, intenum_t p_mode) = 0;
    virtual IO_handle OpenDevice(OXTStringRef p_path, intenum_t p_mode) = 0;
	
	// NOTE: 'GetTemporaryFileName' returns a standard (not native) path.
	virtual bool GetTemporaryFileName(OXTStringRef& r_tmp_name) = 0;
	
	virtual bool ListFolderEntries(OXTStringRef p_folder, OXTSystemListFolderEntriesCallback p_callback, void *x_context) = 0;
	// The line of "the detailed files" for an entry, with its name as given. What a
	// system does not know of it is empty there. (This one is for a system that
	// has owners and groups, and no time of creation.)
	virtual bool DescribeFolderEntry(OXTStringRef p_name, const OXTSystemFolderEntry& p_entry, OXTStringRef& r_details);
    
    // ST-2014-12-18: [[ Bug 14259 ]] Returns the executable from the system tools, not from argv[0]
	virtual bool PathToNative(OXTStringRef p_path, OXTStringRef& r_native) = 0;
	virtual bool PathFromNative(OXTStringRef p_native, OXTStringRef& r_path) = 0;
	virtual bool ResolvePath(OXTStringRef p_path, OXTStringRef& r_resolved_path) = 0;
	// Whether ResolvePath puts what a link points to in the link's place
	// (Windows resolves a path by its letters alone)
	virtual bool ResolvePathFollowsLinks(void)
	{
		return true;
	}
	
	virtual bool LongFilePath(OXTStringRef p_path, OXTStringRef& r_long_path) = 0;
	virtual bool ShortFilePath(OXTStringRef p_path, OXTStringRef& r_short_path) = 0;

	virtual bool Shell(OXTStringRef filename, OXTDataRef& r_data, int& r_retcode) = 0;
	// Whether programs end the lines that they write with a return and a line feed
	virtual bool ShellEndsLinesWithReturn(void)
	{
		return false;
	}

	virtual uint32_t TextConvert(const void *p_string, uint32_t p_string_length, void *r_buffer, uint32_t p_buffer_length, uint32_t p_from_charset, uint32_t p_to_charset) = 0;
	virtual bool TextConvertToUnicode(uint32_t p_input_encoding, const void *p_input, uint4 p_input_length, void *p_output, uint4& p_output_length, uint4& r_used) = 0;
    
    virtual void CheckProcesses(void) = 0;
    
    virtual uint32_t GetSystemError(void) = 0;
    
    virtual bool StartProcess(OXTNameRef p_name, OXTStringRef p_doc, intenum_t p_mode, Boolean p_elevated) = 0;
    virtual void CloseProcess(uint2 p_index) = 0;
    virtual void Kill(int4 p_pid, int4 p_sig) = 0;
    virtual void KillAll(void) = 0;
    virtual Boolean Poll(real8 p_delay, int p_fd) = 0;
    
    virtual Boolean IsInteractiveConsole(int p_fd) = 0;
    
    virtual int GetErrno(void) = 0;
    virtual void SetErrno(int p_errno) = 0;
    
    virtual void LaunchDocument(OXTStringRef p_document) = 0;
    virtual void LaunchUrl(OXTStringRef p_document) = 0;
    
    virtual void DoAlternateLanguage(OXTStringRef p_script, OXTStringRef p_language) = 0;
    virtual bool AlternateLanguages(OXTListRef& r_list) = 0;
    
    virtual bool GetDNSservers(OXTListRef& r_list) = 0;
    
    virtual void ShowMessageDialog(OXTStringRef p_title, OXTStringRef p_message) = 0;
};

extern OXTSystemInterface *OXTsystem;

// Each system makes its own (dskw32.cpp, dskmac.cpp, dsklnx.cpp, mblandroid.cpp, em-system.cpp)
OXTSystemInterface *OXTSystemCreate(void);

//////////

enum OXTSystemUrlStatus
{
	kOXTSystemUrlStatusNone,
	kOXTSystemUrlStatusError,
	kOXTSystemUrlStatusStarted,
	kOXTSystemUrlStatusNegotiated,
	kOXTSystemUrlStatusUploading,
	kOXTSystemUrlStatusUploaded,
	kOXTSystemUrlStatusLoading,
	kOXTSystemUrlStatusFinished,
	kOXTSystemUrlStatusLoadingProgress,
};

typedef bool (*OXTSystemUrlCallback)(void *context, OXTSystemUrlStatus status, const void *param);

enum OXTSystemUrlOperation
{
	kOXTSystemUrlOperationStrip = (1 << 0), // remove whitespace from the beginning / end of url string
};

bool OXTSystemProcessUrl(OXTStringRef p_url, OXTSystemUrlOperation p_operations, OXTStringRef &r_processed_url);
bool OXTSystemLoadUrl(OXTStringRef p_url, OXTSystemUrlCallback p_callback, void *p_context);
bool OXTSystemPostUrl(OXTStringRef p_url, OXTDataRef p_data, uint32_t p_length, OXTSystemUrlCallback p_callback, void *p_context);
bool OXTSystemPutUrl(OXTStringRef p_url, OXTDataRef p_data, uint32_t p_length, OXTSystemUrlCallback p_callback, void *p_context);

// The callback with this context is not called again, whatever still comes of the URL that it was
// given for: for whoever stops waiting before the URL is there, or can't be
void OXTSystemForgetUrl(void *p_context);

// Waits a while for what comes of a URL. Scripts can run in that time. False when nothing comes while
// somebody waits here: on the web in a handler that the page itself calls, as nothing can come there
// before the handler is over, and while the engine quits; on Android when the activity is gone, where
// all handlers end then. Each wait is over at once there, so that whoever went on waiting would stand
// still for good, and the page or the app with it
bool OXTSystemWaitForUrl(void);

void OXTSystemSetUrlSSLVerification(bool enabled);

//////////

#endif
