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
   Seth Morrow (2026) and Emily-Elizabeth Howard (2026); its Git history and
   CHANGELOG.md say what changed. */

#include "prefix.h"

#include "em-system.h"
#include "em-javascript.h"
#include "em-filehandle.h"
#include "em-util.h"
#include "em-dc.h"
#include "em-async.h"

#include "filedefs.h"
#include "objdefs.h"
#include "text.h"
#include "oxtutility.h"
#include "oxtstring.h"
#include "osspec.h"
#include "globals.h"
#include "scriptresult.h"
#include "startup.h"
#include "variable.h"

#include "globals.h"
#include "variable.h"
#include "nomemory.h"

#include <foundation-system.h>
#include <foundation-unicode.h>

#include <errno.h>
#include <fcntl.h>
#include <dirent.h>
#include <iconv.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <emscripten.h>

/* ----------------------------------------------------------------
 * Functions implemented in em-system.js
 * ---------------------------------------------------------------- */

extern "C" bool OXTEmscriptenSystemInitializeJS(void);
extern "C" void OXTEmscriptenSystemFinalizeJS(void);
extern "C" int32_t OXTEmscriptenSystemLaunchUrl(const unichar_t *p_url, size_t p_url_length);
extern "C" void OXTEmscriptenSystemGetHostName(unichar_t **r_chars, uint32_t *r_length);
extern "C" uint32_t OXTEmscriptenSystemDecodeJapanese(const void *p_bytes, uint32_t p_byte_count, unichar_t *r_units);

/* ================================================================
 * System abstraction layer
 * ================================================================ */

/* Directories understood by OXTEmscriptenSystem::GetStandardFolder() */
#define kOXTEmscriptenStandardFolderEngine "/boot"
#define kOXTEmscriptenStandardFolderResources "/boot/standalone"
#define kOXTEmscriptenStandardFolderFonts "/boot/fonts"
#define kOXTEmscriptenStandardFolderTemporary "/tmp"
/* OXT-Beyond: the home folder was /livecode until 0.2.7-rc.6.2, and
 * /livecode is still a link to it (em-system.js, LiveCodeStorage) */
#define kOXTEmscriptenStandardFolderHome "/openxtalk"
#define kOXTEmscriptenStandardFolderDocuments "/openxtalk/Documents"
#define kOXTEmscriptenStandardFolderDesktop "/openxtalk/Desktop"
#define kOXTEmscriptenStandardFolderPreferences "/openxtalk/Preferences"
#define kOXTEmscriptenStandardFolderSupport "/openxtalk/Support"

/* ----------------------------------------------------------------
 * Utility functions
 * ---------------------------------------------------------------- */

/* Return a new Emscripten system interface instance */
OXTSystemInterface *
OXTSystemCreate(void)
{
	return new OXTEmscriptenSystem;
}

/* Helper for resolving a path and converting to a system string in
 * one go, since this is needed very often. */
class OXTEmscriptenAutoStringRefAsSysPath
	: public OXTAutoStringRefAsSysString
{
public:
	bool LockPath(OXTStringRef p_path)
	{
		OXTAutoStringRef t_resolved;
		if (!OXTS_resolvepath(p_path, &t_resolved)) {
			return false;
		}

		return Lock(*t_resolved);
	}
};

/* Helper for stat()-ing a file */
static inline bool
OXTEmscriptenStatPath(OXTStringRef p_path, struct stat & x_stat_buf)
{
	OXTEmscriptenAutoStringRefAsSysPath t_path_sys;
	if (!t_path_sys.LockPath(p_path))
	{
		return false;
	}

	return (0 == stat(*t_path_sys, &x_stat_buf));
}

/* ----------------------------------------------------------------
 * Start up and tear down
 * ---------------------------------------------------------------- */

OXTEmscriptenSystem::OXTEmscriptenSystem()
{
}

OXTEmscriptenSystem::~OXTEmscriptenSystem()
{
}

bool
OXTEmscriptenSystem::Initialize()
{
	IO_stdout = OpenFd(1, kOXTOpenFileModeWrite);
	IO_stderr = OpenFd(2, kOXTOpenFileModeWrite);

	/* The folders that scripts keep files in: the user's (as on Linux,
	 * with the preferences and support folders of the Mac and Windows),
	 * the folder of the files the user gives the page, and the folder
	 * whose files the page gives the user (em-dc.h). They exist for as
	 * long as the page is open. */
	static const char * const kFolders[] =
	{
		kOXTEmscriptenStandardFolderHome,
		kOXTEmscriptenStandardFolderDocuments,
		kOXTEmscriptenStandardFolderDesktop,
		kOXTEmscriptenStandardFolderPreferences,
		kOXTEmscriptenStandardFolderSupport,
		kOXTEmscriptenUploadsFolder,
		kOXTEmscriptenDownloadsFolder,
	};
	for (size_t i = 0; i < sizeof(kFolders) / sizeof(kFolders[0]); ++i)
	{
		/* EEXIST when the standalone brought it */
		mkdir(kFolders[i], 0777);
	}

	OXTEmscriptenSystemInitializeJS();
	return true;
}

void
OXTEmscriptenSystem::Finalize()
{
	OXTEmscriptenSystemFinalizeJS();
}

/* ----------------------------------------------------------------
 * System error handling
 * ---------------------------------------------------------------- */

uint32_t
OXTEmscriptenSystem::GetSystemError()
{
	return GetErrno();
}

int
OXTEmscriptenSystem::GetErrno()
{
	return errno;
}

void
OXTEmscriptenSystem::SetErrno(int p_errno)
{
	errno = p_errno;
}

/* ----------------------------------------------------------------
 * Debugging
 * ---------------------------------------------------------------- */

void
OXTEmscriptenSystem::Debug(OXTStringRef p_string)
{
	OXTAutoStringRefAsUTF8String t_utf8_string;

	if (!t_utf8_string.Lock(p_string))
	{
		return;
	}

	emscripten_log(0, "%s", *t_utf8_string);
}

/* ----------------------------------------------------------------
 * Date & time
 * ---------------------------------------------------------------- */

real64_t
OXTEmscriptenSystem::GetCurrentTime()
{
	struct timeval t_time;

	gettimeofday(&t_time, NULL);

	return t_time.tv_sec + (t_time.tv_usec / 1000000.0);
}

/* ----------------------------------------------------------------
 * System information
 * ---------------------------------------------------------------- */

bool
OXTEmscriptenSystem::GetVersion(OXTStringRef & r_string)
{
	return OXTStringCopy(kOXTEmptyString, r_string);
}

bool
OXTEmscriptenSystem::GetMachine(OXTStringRef & r_string)
{
	return OXTStringCopy(kOXTEmptyString, r_string);
}

bool
OXTEmscriptenSystem::GetAddress(OXTStringRef & r_address)
{
	/* As on Linux: the machine's name (the page's host), a colon and
	 * the engine's path */
	unichar_t *t_chars = nil;
	uint32_t t_length = 0;
	OXTEmscriptenSystemGetHostName(&t_chars, &t_length);

	OXTAutoStringRef t_host;
	if (!OXTStringCreateWithCharsAndRelease(t_chars, t_length, &t_host))
	{
		return false;
	}

	return OXTStringFormat(r_address, "%@:%@", *t_host, OXTStartupGetEnginePath());
}

OXTServiceInterface *
OXTEmscriptenSystem::QueryService(OXTServiceType type)
{
	/* No Emscripten-specific services */
	return NULL;
}

/* ----------------------------------------------------------------
 * Engine process information
 * ---------------------------------------------------------------- */

uint32_t
OXTEmscriptenSystem::GetProcessId()
{
	/* Emscripten usually returns 42.  The PID is a fairly meaningless
	 * value. */
	return getpid();
}

/* ----------------------------------------------------------------
 * Scheduling
 * ---------------------------------------------------------------- */

void
OXTEmscriptenSystem::Alarm(real64_t p_when)
{
	/* According to Mark Waddingham, this is supposed to be a no-op.
	 * It's used for <Ctrl+.> processing, which isn't relevant on
	 * Emscripten. */
}

void
OXTEmscriptenSystem::Sleep(real64_t p_when)
{
	OXTEmscriptenNotImplemented();
}

/* ----------------------------------------------------------------
 * Environment variables
 * ---------------------------------------------------------------- */

/* Environment variables are meaningless when running on emscripten */

void
OXTEmscriptenSystem::SetEnv(OXTStringRef p_name,
                           OXTStringRef p_value)
{
	/* No environment variables */
}

bool
OXTEmscriptenSystem::GetEnv(OXTStringRef p_name,
                           OXTStringRef & r_value)
{
	/* No environment variables */
	r_value = OXTValueRetain(kOXTEmptyString);
	return true;
}

/* ----------------------------------------------------------------
 * Filesystem interface
 * ---------------------------------------------------------------- */

/* Tells the page when a file or folder changes, so that the home folder
 * is kept (em-system.js); a file written tells it when it is closed
 * (em-filehandle.cpp). Returns p_changed. */
static bool
OXTEmscriptenSystemChanged(bool p_changed)
{
	if (p_changed)
	{
		OXTEmscriptenStorageChanged();
	}
	return p_changed;
}

Boolean
OXTEmscriptenSystem::CreateFolder(OXTStringRef p_path)
{
	OXTEmscriptenAutoStringRefAsSysPath t_path_sys;
	if (!t_path_sys.LockPath(p_path))
	{
		return false;
	}

	errno = 0;
	return OXTEmscriptenSystemChanged(0 == mkdir(*t_path_sys, 0777));
}

Boolean
OXTEmscriptenSystem::DeleteFolder(OXTStringRef p_path)
{
	OXTEmscriptenAutoStringRefAsSysPath t_path_sys;
	if (!t_path_sys.LockPath(p_path))
	{
		return false;
	}

	errno = 0;
	return OXTEmscriptenSystemChanged(0 == rmdir(*t_path_sys));
}

Boolean
OXTEmscriptenSystem::DeleteFile(OXTStringRef p_path)
{
	OXTEmscriptenAutoStringRefAsSysPath t_path_sys;
	if (!t_path_sys.LockPath(p_path))
	{
		return false;
	}

	errno = 0;
	return OXTEmscriptenSystemChanged(0 == unlink(*t_path_sys));
}

Boolean
OXTEmscriptenSystem::RenameFileOrFolder(OXTStringRef p_old_name,
                                       OXTStringRef p_new_name)
{
	OXTEmscriptenAutoStringRefAsSysPath t_path_old, t_path_new;
	if (!t_path_old.LockPath(p_old_name))
	{
		return false;
	}
	if (!t_path_new.LockPath(p_new_name))
	{
		return false;
	}

	errno = 0;
	return OXTEmscriptenSystemChanged(0 == rename(*t_path_old, *t_path_new));
}

/* As on Linux: save stack moves the stack file it replaces aside
 * ("<name>~") while it writes the new one, and back if that fails */
Boolean
OXTEmscriptenSystem::BackupFile(OXTStringRef p_old_name,
                               OXTStringRef p_new_name)
{
	return RenameFileOrFolder(p_old_name, p_new_name);
}

Boolean
OXTEmscriptenSystem::UnbackupFile(OXTStringRef p_old_name,
                                 OXTStringRef p_new_name)
{
	return RenameFileOrFolder(p_old_name, p_new_name);
}

Boolean
OXTEmscriptenSystem::CreateAlias(OXTStringRef p_target,
                                OXTStringRef p_alias)
{
	/* FIXME Implement CreateAlias() using symlink(2) */
	/* The filesystem containing p_alias does not support the creation
	 * of aliases */
	SetErrno(ENOSYS);
	return false;
}

Boolean
OXTEmscriptenSystem::ResolveAlias(OXTStringRef p_target,
                                 OXTStringRef & r_dest)
{
	/* FIXME Implement ResolveAlias() using readlink(2) */
	/* N.b. returns a standard path (i.e. not a native path) */
	return OXTS_resolvepath(p_target, r_dest);
}

bool
OXTEmscriptenSystem::GetCurrentFolder(OXTStringRef & r_path)
{
	return OXTSFileGetCurrentDirectory(r_path);

	/* FIXME use get_current_dir_name() once it's available in Emscripten's
	 * libc. */

	/* We have to call getcwd() in a loop, expanding the output buffer
	 * if necessary.  Starting off with a PATH_MAX-sized buffer means
	 * that expanding is unlikely. */
	OXTAutoArray<char> t_cwd_sys;

	/* Allocate initial buffer */
	if (!t_cwd_sys.New(PATH_MAX))
	{
		return false;
	}

	bool t_got_cwd = false;
	while (!t_got_cwd)
	{
		errno = 0;
		if (t_cwd_sys.Ptr() == getcwd(t_cwd_sys.Ptr(), t_cwd_sys.Size()))
		{
			t_got_cwd = true;
		}
		else if (errno == ERANGE)
		{
			/* The buffer wasn't large enough! */

			uindex_t t_new_size;
			/* Check that the buffer can actually be expanded */
			if (t_cwd_sys.Size() == UINDEX_MAX)
			{
				/* Buffer is already maximum size */
				return false;
			}
			else if (UINDEX_MAX / 2 < t_cwd_sys.Size())
			{
				t_new_size = UINDEX_MAX;
			}
			else
			{
				t_new_size = t_cwd_sys.Size() * 2;
			}

			/* Resize the buffer */
			if (!t_cwd_sys.Resize(t_new_size))
			{
				return false;
			}

			errno = 0;
		}
		else
		{
			return false;
		}
	}

	/* Convert to engine string */
	return OXTStringCreateWithSysString(t_cwd_sys.Ptr(), r_path);
}

Boolean
OXTEmscriptenSystem::SetCurrentFolder(OXTStringRef p_path)
{
	OXTEmscriptenAutoStringRefAsSysPath t_path_sys;
	if (!t_path_sys.LockPath(p_path))
	{
		return false;
	}

	errno = 0;
	return (0 == chdir(*t_path_sys));
}

bool
OXTEmscriptenSystem::ListFolderEntries(OXTStringRef p_folder,
                                      OXTSystemListFolderEntriesCallback p_callback,
                                      void *x_context)
{
	/* Cope with legacy usage of ListFolderEntries() without a
	 * specific target directory path. */
	if (NULL == p_folder)
	{
		return ListFolderEntries(OXTSTR("."), p_callback, x_context);
	}

	OXTEmscriptenAutoStringRefAsSysPath t_path_sys;
	if (!t_path_sys.LockPath(p_folder))
	{
		return false;
	}

	bool t_success = true;

	/* Get a list of all the directory entries.  Using scandir() means
	 * we get reentrancy without having to fuss around figuring out
	 * how much memory to allocate. */
	/* FIXME use scandirat() once it's available in emscripten's libc */
	struct dirent **t_entries = NULL;
	int t_num_entries = -1;
	if (t_success)
	{
		errno = 0;
		t_num_entries = scandir(*t_path_sys, &t_entries, NULL, alphasort);
		t_success = (t_num_entries >= 0);
	}

	/* Create a buffer in which to build the full path to each entry in the
	 * directory.  It'll be expanded as we go. */
	size_t t_folder_len = strlen(*t_path_sys);

	/* May need an extra separator to ensure that the folder's path ends with
	 * a separator. */
	bool t_need_sep = ((*t_path_sys)[t_folder_len - 1] != '/');
	size_t t_base_len = t_folder_len + (t_need_sep ? 1 : 0);

	OXTAutoArray<char> t_entry_path_sys;
	if (t_success)
	{
		/* Overflow check (allowing space for trailing null) */
		t_success = (t_base_len < UINDEX_MAX - 1);
	}
	if (t_success)
	{
		/* Allocate buffer */
		t_success = t_entry_path_sys.New(t_base_len + 1);
	}
	if (t_success)
	{
		/* Copy in base path */
		OXTMemoryCopy(t_entry_path_sys.Ptr(), *t_path_sys, t_folder_len);
		/* Ensure trailing separator */
		t_entry_path_sys[t_folder_len] = '/';
		/* Ensure nul termination */
		t_entry_path_sys[t_base_len] = '\0';
	}


	/* Check the properties of each entry in the directory */
	for (int i = 0; i < t_num_entries && t_success; ++i)
	{
		const char *t_entry_name = t_entries[i]->d_name;

		/* Skip directory entries with null names */
		if (NULL == t_entry_name)
		{
			continue;
		}

		/* Skip the current directory itself */
		if (OXTCStringEqual(t_entry_name, "."))
		{
			continue;
		}

		/* Build the full path to each entry.  We may need to expand the buffer. */
		size_t t_entry_name_len = strlen(t_entry_name);
		if (t_entry_name_len > t_entry_path_sys.Size() - t_base_len - 1)
		{
			/* Overflow check */
			if (t_entry_name_len > UINDEX_MAX - t_base_len - 1)
			{
				t_success = false;
				continue;
			}

			/* Expand buffer */
			if (!t_entry_path_sys.Extend(t_base_len + t_entry_name_len + 1))
			{
				t_success = false;
				continue;
			}
		}
		/* Copy in entry name after base path */
		OXTMemoryCopy(t_entry_path_sys.Ptr() + t_base_len,
		             t_entry_name, t_entry_name_len);
		/* Ensure nul termination */
		t_entry_path_sys[t_base_len + t_entry_name_len] = '\0';

		struct stat t_stat_buf;

		/* This is sort of racy because the directory being scanned
		 * could move between scandir() and fstat(). */
		errno = 0;
		if (0 != stat(t_entry_path_sys.Ptr(), &t_stat_buf))
		{
			/* If the directory entry has gone away (e.g. because it's
			 * been deleted) just skip it. */
			t_success = (errno == ENOENT);
			continue;
		}

		OXTSystemFolderEntry t_engine_entry;
		if (!OXTStringCreateWithSysString(t_entry_name, t_engine_entry.name))
		{
			t_success = false;
			continue;
		}

		t_engine_entry.data_size = t_stat_buf.st_size;
		t_engine_entry.modification_time = uint64_t(t_stat_buf.st_mtime);
		t_engine_entry.access_time = uint64_t(t_stat_buf.st_atime);
		t_engine_entry.group_id = t_stat_buf.st_gid;
		t_engine_entry.user_id = t_stat_buf.st_uid;
		t_engine_entry.permissions = t_stat_buf.st_mode & 0777;
		t_engine_entry.is_folder = S_ISDIR(t_stat_buf.st_mode);

		/* Run callback */
		t_success = p_callback(x_context, &t_engine_entry);

		OXTValueRelease (t_engine_entry.name);
	}

	/* Clean up the buffer allocated by scandir() */
	if (NULL != t_entries)
	{
		free(t_entries);
	}

	return t_success;
}

/* Resolve the path of a standard system directory, by name.
 *
 * Normally, sets r_folder to the native filesystem path of the
 * standard system directory named by p_type, and returns true.
 *
 * If p_type is not recognised, or its corresponding filesystem path
 * does not exist on the current system, sets r_folder to the empty
 * string and returns true.
 *
 * If an unexpected error occurs, returns false.
 */
Boolean
OXTEmscriptenSystem::GetStandardFolder(OXTNameRef p_type,
                                      OXTStringRef & r_folder)
{
	const char *t_path_chars;
	OXTAutoStringRef t_path;

	/* Decode the requested standard folder name */
	if (OXTNameIsEqualToCaseless(p_type, OXTN_engine))
	{
		t_path_chars = kOXTEmscriptenStandardFolderEngine;
	}
	else if (OXTNameIsEqualToCaseless(p_type, OXTN_resources))
	{
		t_path_chars = kOXTEmscriptenStandardFolderResources;
	}
	else if (OXTNameIsEqualToCaseless(p_type, OXTN_temporary))
	{
		t_path_chars = kOXTEmscriptenStandardFolderTemporary;
	}
	else if (OXTNameIsEqualToCaseless(p_type, OXTN_fonts))
	{
		t_path_chars = kOXTEmscriptenStandardFolderFonts;
	}
	else if (OXTNameIsEqualToCaseless(p_type, OXTN_home))
	{
		t_path_chars = kOXTEmscriptenStandardFolderHome;
	}
	else if (OXTNameIsEqualToCaseless(p_type, OXTN_documents))
	{
		t_path_chars = kOXTEmscriptenStandardFolderDocuments;
	}
	else if (OXTNameIsEqualToCaseless(p_type, OXTN_desktop))
	{
		t_path_chars = kOXTEmscriptenStandardFolderDesktop;
	}
	else if (OXTNameIsEqualToCaseless(p_type, OXTN_preferences))
	{
		t_path_chars = kOXTEmscriptenStandardFolderPreferences;
	}
	else if (OXTNameIsEqualToCaseless(p_type, OXTN_support))
	{
		t_path_chars = kOXTEmscriptenStandardFolderSupport;
	}
	else if (OXTStringIsEqualToCString(OXTNameGetString(p_type), "downloads",
	                                  kOXTStringOptionCompareCaseless))
	{
		t_path_chars = kOXTEmscriptenDownloadsFolder;
	}
	else if (OXTStringIsEqualToCString(OXTNameGetString(p_type), "uploads",
	                                  kOXTStringOptionCompareCaseless))
	{
		t_path_chars = kOXTEmscriptenUploadsFolder;
	}
	else
	{
		/* We don't know anything about the requested folder */
		return OXTStringCopy(kOXTEmptyString, r_folder);
	}

	if (!OXTStringCreateWithCString(t_path_chars, &t_path))
	{
		return false;
	}

	/* Check that the directory actually exists */
	if (!FolderExists(*t_path))
	{
		return OXTStringCopy(kOXTEmptyString, r_folder);
	}

	return OXTStringCopy(*t_path, r_folder);
}

real64_t
OXTEmscriptenSystem::GetFreeDiskSpace()
{
	/* FIXME Implement GetFreeDiskSpace() */
	/* The filesystem does not support this call */
	SetErrno(ENOSYS);
	return 0.0;
}

Boolean
OXTEmscriptenSystem::GetDevices(OXTStringRef & r_devices)
{
	/* FIXME Implement GetDevices() */
	/* No devices */
	r_devices = OXTValueRetain(kOXTEmptyString);
	return true;
}

Boolean
OXTEmscriptenSystem::GetDrives(OXTStringRef & r_drives)
{
	/* FIXME Implement GetDrives() */
	/* No drives */
	SetErrno(0);
	r_drives = OXTValueRetain(kOXTEmptyString);
	return true;
}

Boolean
OXTEmscriptenSystem::FileExists(OXTStringRef p_path)
{
	struct stat t_stat_buf;
	errno = 0;
	if (!OXTEmscriptenStatPath(p_path, t_stat_buf))
	{
		/* If the error is ENOENT, then consume the error; we've
		 * successfully detected that the file does not exist. */
		if (errno == ENOENT)
		{
			errno = 0;
		}
		return false;
	}

	return S_ISREG(t_stat_buf.st_mode);
}

Boolean
OXTEmscriptenSystem::FolderExists(OXTStringRef p_path)
{
	struct stat t_stat_buf;
	errno = 0;
	if (!OXTEmscriptenStatPath(p_path, t_stat_buf))
	{
		/* If the error is ENOENT, then consume the error; we've
		 * successfully detected that the file does not exist. */
		if (errno == ENOENT)
		{
			errno = 0;
		}
		return false;
	}

	return S_ISDIR(t_stat_buf.st_mode);
}

Boolean
OXTEmscriptenSystem::FileNotAccessible(OXTStringRef p_path)
{
	/* This is only ever used to introduce TOCTTOU errors, so just
	 * pretend that files are always present/accessible. */
	return false;
}

Boolean
OXTEmscriptenSystem::ChangePermissions(OXTStringRef p_path, uint16_t p_mask)
{
	OXTEmscriptenAutoStringRefAsSysPath t_path_sys;
	if (!t_path_sys.LockPath(p_path))
	{
		return false;
	}

	errno = 0;
	return OXTEmscriptenSystemChanged(0 == chmod(*t_path_sys, p_mask));
}

uint16_t
OXTEmscriptenSystem::UMask(uint16_t p_mask)
{
	return umask(p_mask);
}

IO_handle
OXTEmscriptenSystem::OpenFile(OXTStringRef p_path,
                             intenum_t p_mode,
                             Boolean p_map)
{
	OXTAutoStringRefAsUTF8String t_path_sys;
	if (!t_path_sys.Lock(p_path))
	{
		return NULL;
	}

	int t_fd = -1;
	int t_open_flags = 0;

	switch (p_mode)
	{
	case kOXTOpenFileModeRead:
		t_open_flags = O_RDONLY;
		break;
	case kOXTOpenFileModeWrite:
		t_open_flags = O_WRONLY | O_TRUNC | O_CREAT;
		break;
	case kOXTOpenFileModeUpdate:
		t_open_flags = O_RDWR | O_CREAT;
		break;
	case kOXTOpenFileModeAppend:
		t_open_flags = O_RDWR | O_APPEND | O_CREAT;
		break;
	default:
		OXTUnreachable();
		return NULL;
	}

	errno = 0;
	t_fd = open(*t_path_sys, t_open_flags, 0666);
	if (0 > t_fd)
	{
		return NULL;
	}

	/* A file opened for writing under /downloads goes to the user when
	 * it is closed (em-filehandle.cpp). Its path is the one open() found,
	 * with no "..", ".", "//" or symbolic link left in it. */
	if (p_mode != kOXTOpenFileModeRead)
	{
		char *t_real_path = realpath(*t_path_sys, NULL);
		if (t_real_path != NULL &&
		    0 == strncmp(t_real_path, kOXTEmscriptenDownloadsFolder "/",
		                 strlen(kOXTEmscriptenDownloadsFolder "/")))
		{
			OXTAutoStringRef t_download;
			bool t_have_download =
				OXTStringCreateWithBytes(reinterpret_cast<const byte_t *>(t_real_path),
				                        strlen(t_real_path),
				                        kOXTStringEncodingUTF8, false,
				                        &t_download);
			free(t_real_path);

			if (t_have_download)
			{
				return new OXTEmscriptenFileHandle(t_fd, *t_download,
				                                  p_mode == kOXTOpenFileModeWrite);
			}
		}
		else
		{
			free(t_real_path);
		}

		/* Opening a file for writing empties it: it has changed */
		return new OXTEmscriptenFileHandle(t_fd, nil,
		                                  p_mode == kOXTOpenFileModeWrite);
	}

	return new OXTEmscriptenFileHandle(t_fd);
}

IO_handle
OXTEmscriptenSystem::OpenFd(uint32_t p_fd,
                           intenum_t p_mode)
{
	return new OXTEmscriptenFileHandle(p_fd);
}

IO_handle
OXTEmscriptenSystem::OpenDevice(OXTStringRef p_path,
                               intenum_t p_mode)
{
	/* FIXME Implement OpenDevice() */
	OXTEmscriptenNotImplemented();
	return NULL;
}

bool
OXTEmscriptenSystem::GetTemporaryFileName(OXTStringRef & r_tmp_name)
{
	/* OXT-Beyond: a name in /tmp that no file has, as the Linux engine
	 * makes it (dsklnx.cpp), which the tempname gives. Before, it was
	 * never implemented, and the tempname was empty: a script that saved
	 * a stack or exported to a file the tempname named failed. The
	 * engine is the page's only program, so nothing can take the name
	 * before the script uses it. */
	char t_filename[] = "/tmp/prefXXXXXX";
	int t_fd = mkstemp(t_filename);
	bool t_success = t_fd != -1;

	if (t_success)
	{
		close(t_fd);
		t_success = unlink(t_filename) == 0;
	}

	if (t_success)
		t_success = OXTStringCreateWithSysString(t_filename, r_tmp_name);

	if (!t_success)
		r_tmp_name = OXTValueRetain(kOXTEmptyString);

	return t_success;
}

bool
OXTEmscriptenSystem::PathToNative(OXTStringRef p_path,
                                 OXTStringRef & r_path)
{
	/* Emscripten paths are internal paths */
	return OXTStringCopy(p_path, r_path);
}

bool
OXTEmscriptenSystem::PathFromNative(OXTStringRef p_native_path,
                                   OXTStringRef & r_path)
{
	/* Emscripten paths are internal paths */
	return OXTStringCopy(p_native_path, r_path);
}

bool
OXTEmscriptenSystem::ResolvePath(OXTStringRef p_path,
                                OXTStringRef & r_resolved_path)
{
	/* FIXME Implement ResolvePath() */
	/* This should do the following:
	 * 1) Expand user prefix:
	 *    a) If the prefix is ~/, expand to current user home dir
	 *    b) If the prefix is ~foo/, and foo is a user, expand to its home dir
	 *    c) If the prefix is ~foo/, and foo isn't a user, leave unchanged
	 * 2) Make absolute, by prepending CWD if necessary
	 * 3) Follow all symlinks
	 *
	 * If a system error occurs (e.g. due to a dangling symlink),
	 * return the "best" expansion found so far.
	 */

	/* ---------- 1. Expand user prefix */
	OXTAutoStringRef t_user_expand;

	/* Check for a user prefix */
	if (OXTStringBeginsWithCString(p_path, (const char_t *) "~",
	                              kOXTStringOptionCompareExact))
	{
		/* Split into user part and rest of path */
		OXTAutoStringRef t_user_part;
		OXTAutoStringRef t_rel_part;
		uindex_t t_sep_offset;
		bool t_have_rel_part;

		if (OXTStringFirstIndexOfChar(p_path, '/', 0,
		                             kOXTStringOptionCompareExact,
		                             t_sep_offset))
		{
			t_have_rel_part = true;

			if (!OXTStringDivideAtIndex(p_path, t_sep_offset,
			                           &t_user_part, &t_rel_part))
			{
				return false;
			}
		}
		else
		{
			t_have_rel_part = false;
			t_user_part = p_path;
			t_rel_part = kOXTEmptyString;
		}

		/* At the moment, no user exists other than the current user,
		 * whose home directory is "/openxtalk" (OXT-Beyond: named
		 * ~openxtalk too, and still ~livecode) */
		if (OXTStringIsEqualToCString(*t_user_part, "~",
		                             kOXTStringOptionCompareExact) ||
		    OXTStringIsEqualToCString(*t_user_part, "~livecode",
		                             kOXTStringOptionCompareExact) ||
		    OXTStringIsEqualToCString(*t_user_part, "~openxtalk",
		                             kOXTStringOptionCompareExact))
		{
			if (t_have_rel_part)
			{
				if (!OXTStringFormat(&t_user_expand, "%s/%@",
				                    kOXTEmscriptenStandardFolderHome,
				                    *t_rel_part))
				{
					return false;
				}
			}
			else
			{
				t_user_expand = OXTSTR(kOXTEmscriptenStandardFolderHome);
			}
		}
		else
		{
			/* User prefix doesn't correspond to an actual username */
			t_user_expand = p_path;
		}
	}
	else
	{
		/* No user prefix */
		t_user_expand = p_path;
	}

	/* ---------- 2. Make absolute */
	OXTAutoStringRef t_absolute;

	if (OXTStringBeginsWithCString(*t_user_expand, (const char_t *) "/",
	                              kOXTStringOptionCompareExact))
	{
		/* Absolute paths always begin with "/" */
		if (!OXTStringCopy(*t_user_expand, &t_absolute))
		{
			return false;
		}
	}
	else
	{
		/* Make absolute by prepending the CWD, adding a separator if
		 * necessary */
		OXTAutoStringRef t_cwd;
		if (!GetCurrentFolder(&t_cwd))
		{
			/* System error -> return "best" expansion */
			return OXTStringCopy(*t_user_expand, r_resolved_path);
		}

		const char *t_fmt;
		if (OXTStringEndsWithCString(*t_cwd, (const char_t *) "/",
		                            kOXTStringOptionCompareExact))
		{
			t_fmt = "%@%@";
		}
		else
		{
			t_fmt = "%@/%@";
		}

		if (!OXTStringFormat(&t_absolute, t_fmt, *t_cwd, *t_user_expand))
		{
			return false;
		}
	}

	/* ---------- 3. Follow all symlinks */

	OXTAutoStringRefAsSysString t_absolute_sys;
	if (!t_absolute_sys.Lock(*t_absolute))
	{
		return false;
	}

	/* Use realpath(3) to recursively resolve symlinks */
	errno = 0;
	char *t_realpath_buf = realpath(*t_absolute_sys, NULL);
	if (NULL == t_realpath_buf)
	{
		/* System error -> return "best" expansion */
		return OXTStringCopy(*t_absolute, r_resolved_path);
	}

	OXTAutoStringRef t_realpath;
	bool t_realpath_ok = OXTStringCreateWithSysString(t_realpath_buf,
	                                                 &t_realpath);

	free(t_realpath_buf);

	if (!t_realpath_ok)
	{
		return false;
	}


	return OXTStringCopy(*t_realpath, r_resolved_path);
}

bool
OXTEmscriptenSystem::LongFilePath(OXTStringRef p_path,
                                 OXTStringRef & r_long_path)
{
	return OXTStringCopy(p_path, r_long_path);
}

bool
OXTEmscriptenSystem::ShortFilePath(OXTStringRef p_path,
                                  OXTStringRef & r_short_path)
{
	return OXTStringCopy(p_path, r_short_path);
}

/* ----------------------------------------------------------------
 * Text codecs
 * ---------------------------------------------------------------- */

/* OXT-Beyond: between UTF-16 and a single-byte charset, a byte to a
 * character and back, as the Linux engine converts (dsklnx.cpp), for
 * uniEncode and uniDecode with a language. Before, nothing was converted,
 * and they gave empty. */
uint32_t
OXTEmscriptenSystem::TextConvert(const void *p_string,
                                uint32_t p_string_length,
                                void *r_buffer,
                                uint32_t p_buffer_length,
                                uint32_t p_from_charset,
                                uint32_t p_to_charset)
{
	uint32_t t_used = 0;
	if (p_to_charset == LCH_UNICODE)
	{
		if (p_buffer_length == 0)
			t_used = p_string_length * 2;
		else
		{
			const unsigned char *t_input = (const unsigned char *)p_string;
			uint16_t *t_output = (uint16_t *)r_buffer;
			uint32_t t_count = OXTU_min(p_string_length, p_buffer_length / 2);
			for (uint32_t i = 0; i < t_count; ++i)
				t_output[i] = t_input[i];
			t_used = t_count * 2;
		}
	}
	else if (p_from_charset == LCH_UNICODE)
	{
		if (p_buffer_length == 0)
			t_used = p_string_length / 2;
		else
		{
			const uint16_t *t_input = (const uint16_t *)p_string;
			unsigned char *t_output = (unsigned char *)r_buffer;
			uint32_t t_count = OXTU_min(p_string_length / 2, p_buffer_length);
			for (uint32_t i = 0; i < t_count; ++i)
				t_output[i] = (unsigned char)t_input[i];
			t_used = t_count;
		}
	}
	return t_used;
}

/* OXT-Beyond: text in a Windows or Mac code page to UTF-16, for the RTF
 * reader, which reads the text of each font in its charset (\ansi,
 * \ansicpg, \mac, \fcharset). As the Linux engine converts (dsklnx.cpp),
 * with iconv: the page's C library (musl) has the Windows and DOS code
 * pages, and those of China, Korea and Taiwan, but not MacRoman, which
 * comes from libfoundation's table here, nor Thai (874), which
 * em_map_from_thai has, nor Johab (1361), whose text is left out. Its
 * Japanese (932) is without the letters that Windows added, such as the
 * numbers in circles: the browser reads that one. Before, nothing was
 * converted, and setting the rtfText of a field left it empty. */

/* A byte of Windows' code page 874 as Unicode, U+FFFD when it has no
 * letter: Thai's letters have the order in both that they have in the
 * Thai standard, TIS 620. (It was left out, the text with it) */
static unichar_t
em_map_from_thai(uint8_t p_byte)
{
	if (p_byte <= 0x7F || p_byte == 0xA0)
		return p_byte;
	if ((p_byte >= 0xA1 && p_byte <= 0xDA) || (p_byte >= 0xDF && p_byte <= 0xFB))
		return 0x0E00 + (p_byte - 0xA0);
	switch (p_byte)
	{
		case 0x80: return 0x20AC;
		case 0x85: return 0x2026;
		case 0x91: return 0x2018;
		case 0x92: return 0x2019;
		case 0x93: return 0x201C;
		case 0x94: return 0x201D;
		case 0x95: return 0x2022;
		case 0x96: return 0x2013;
		case 0x97: return 0x2014;
		default: return 0xFFFD;
	}
}

static iconv_t
em_fetch_converter(const char *p_encoding)
{
	struct ConverterRecord
	{
		const char *encoding;
		iconv_t converter;
	};
	static ConverterRecord s_records[32];
	static uint32_t s_record_count = 0;

	for (uint32_t i = 0; i < s_record_count; ++i)
		if (s_records[i].encoding == p_encoding)
			return s_records[i].converter;

	/* UTF-16LE, so that iconv puts no byte order mark first (as Linux's) */
	iconv_t t_converter = iconv_open("UTF-16LE", p_encoding);
	if (t_converter == (iconv_t)-1)
	{
		/* Not kept: if it was for want of memory, there can be some the next
		 * time. And the text lacks what is in this code page then */
		if (errno == ENOMEM)
			OXTNoMemoryTellScript();
	}
	else if (s_record_count < sizeof(s_records) / sizeof(s_records[0]))
	{
		s_records[s_record_count].encoding = p_encoding;
		s_records[s_record_count].converter = t_converter;
		s_record_count += 1;
	}
	else
	{
		/* Never kept: there are fewer code pages than records */
		iconv_close(t_converter);
		t_converter = (iconv_t)-1;
	}
	return t_converter;
}

bool
OXTEmscriptenSystem::TextConvertToUnicode(uint32_t p_input_encoding,
                                         const void *p_input,
                                         uint32_t p_input_length,
                                         void *p_output,
                                         uint32_t & p_output_length,
                                         uint32_t & r_used)
{
	if (p_input_length == 0)
	{
		r_used = 0;
		return true;
	}

	if (p_output_length == 0)
	{
		r_used = p_input_length * 4;
		return false;
	}

	/* Japanese: a character is of one byte or of two */
	if (p_input_encoding == kOXTTextEncodingWindowsNative + 932)
	{
		r_used = p_input_length * 2;
		if (p_output_length < p_input_length * 2)
			return false;
		r_used = OXTEmscriptenSystemDecodeJapanese(p_input, p_input_length, (unichar_t *)p_output) * 2;
		return true;
	}

	/* MacRoman and Thai: a character a byte */
	bool t_thai = p_input_encoding == kOXTTextEncodingWindowsNative + 874;
	if (t_thai ||
	    (p_input_encoding >= kOXTTextEncodingMacNative &&
	     p_input_encoding < kOXTTextEncodingWindowsNative))
	{
		if (p_output_length < p_input_length * 2)
		{
			r_used = p_input_length * 2;
			return false;
		}
		const char_t *t_input = (const char_t *)p_input;
		unichar_t *t_output = (unichar_t *)p_output;
		for (uint32_t i = 0; i < p_input_length; ++i)
			t_output[i] = t_thai ? em_map_from_thai(t_input[i]) :
			                       unichar_t(OXTUnicodeMapFromNative_MacRoman(t_input[i]));
		r_used = p_input_length * 2;
		return true;
	}

	const char *t_encoding = nullptr;
	if (p_input_encoding >= kOXTTextEncodingWindowsNative)
	{
		static const struct { uint32_t codepage; const char *encoding; } s_codepage_map[] =
		{
			{437, "CP437" },
			{850, "CP850" },
			{949, "CP949" },
			{1361, "CP1361" },
			{936, "CP936" },
			{950, "CP950" },
			{1253, "WINDOWS-1253" },
			{1254, "WINDOWS-1254" },
			{1258, "WINDOWS-1258" },
			{1255, "WINDOWS-1255" },
			{1256, "WINDOWS-1256" },
			{1257, "WINDOWS-1257" },
			{1251, "WINDOWS-1251" },
			{1250, "WINDOWS-1250" },
			{1252, "WINDOWS-1252" },
		};

		for (uint32_t i = 0; i < sizeof(s_codepage_map) / sizeof(s_codepage_map[0]); ++i)
			if (s_codepage_map[i].codepage == p_input_encoding - kOXTTextEncodingWindowsNative)
			{
				t_encoding = s_codepage_map[i].encoding;
				break;
			}
	}

	/* No converter: nothing comes out */
	iconv_t t_converter = (iconv_t)-1;
	if (t_encoding != nullptr)
		t_converter = em_fetch_converter(t_encoding);
	if (t_converter == (iconv_t)-1)
	{
		r_used = 0;
		return true;
	}

	char *t_in_bytes = (char *)p_input;
	size_t t_in_bytes_left = p_input_length;
	char *t_out_bytes = (char *)p_output;
	size_t t_out_bytes_left = p_output_length;

	iconv(t_converter, nullptr, nullptr, &t_out_bytes, &t_out_bytes_left);

	while (iconv(t_converter, &t_in_bytes, &t_in_bytes_left, &t_out_bytes, &t_out_bytes_left) == (size_t)-1)
	{
		/* Not room enough, or too little for U+FFFD below: the caller
		 * asks again with room enough for any of these code pages */
		if (errno == E2BIG || t_out_bytes_left < 2)
		{
			r_used = 4 * p_input_length;
			return false;
		}

		/* A byte the code page has no character for, or a character
		 * cut off at the end: U+FFFD for it, and on with the next, as
		 * in the Linux engine */
		t_out_bytes[0] = char(0xFD);
		t_out_bytes[1] = char(0xFF);
		t_out_bytes += 2;
		t_out_bytes_left -= 2;
		t_in_bytes += 1;
		t_in_bytes_left -= 1;
	}

	r_used = p_output_length - t_out_bytes_left;
	return true;
}

/* ----------------------------------------------------------------
 * Subprocesses
 * ---------------------------------------------------------------- */

/* Emscripten doesn't support subprocesses */

bool
OXTEmscriptenSystem::Shell(OXTStringRef p_filename,
                          OXTDataRef & r_data,
                          int & r_retcode)
{
	return false;
}

void
OXTEmscriptenSystem::CheckProcesses()
{
	/* Successfully do nothing */
}

bool
OXTEmscriptenSystem::StartProcess(OXTNameRef p_name,
                                 OXTStringRef p_doc,
                                 intenum_t p_mode,
                                 Boolean p_elevated)
{
	return false;
}

void
OXTEmscriptenSystem::CloseProcess(uint16_t p_index)
{
	/* Successfully do nothing */
}

void
OXTEmscriptenSystem::Kill(int32_t p_pid,
                         int32_t p_signal)
{
	/* Successfully do nothing */
}

void
OXTEmscriptenSystem::KillAll()
{
	/* Successfully do nothing */
}

/* OXT-Beyond: when Poll() last gave the browser a turn */
static real64_t s_poll_turn_time = 0.0;

Boolean
OXTEmscriptenSystem::Poll(real64_t p_delay,
                         int p_fd)
{
	/* OXT-Beyond: only the wait of an engine without a user interface
	 * (OXTUIDC::wait) polls, and on the web that is the engine of a web
	 * worker (em-dc-mainloop.cpp). It returned false at once, so such a
	 * wait went round and round, and gave the worker no turn to hear the
	 * page. It gives the browser its turn now, for the time that it is
	 * asked or until the page's message resumes the engine (true), as
	 * the screen's wait does (em-dc.cpp): a wait of no time only when a
	 * frame has gone by since the last turn, so that a run of messages
	 * is not slowed by a turn for each. It cannot while JavaScript has
	 * called into the engine, and then ends a wait at once, as the
	 * screen's wait does there. */
	if (!OXTEmscriptenAsyncCanYield())
	{
		return True;
	}

	if (!(p_delay > 0.0) &&
	    GetCurrentTime() - s_poll_turn_time < 1.0 / 60.0)
	{
		return False;
	}

	int t_event = OXTEmscriptenAsyncYield(OXTMax(p_delay, 0.0));
	OXTEmscriptenAsyncYielded();
	s_poll_turn_time = GetCurrentTime();
	return t_event != 0;
}

Boolean
OXTEmscriptenSystem::IsInteractiveConsole(int p_fd)
{
	return false;
}

/* ----------------------------------------------------------------
 * Miscellanous
 * ---------------------------------------------------------------- */

/* A file of the engine's file system opens in a new tab of the
 * browser, which shows what it can show (a picture, a PDF, a text, a
 * page) and downloads the rest */
void
OXTEmscriptenSystem::LaunchDocument(OXTStringRef p_document)
{
	OXTAutoStringRef t_path;
	if (!OXTS_resolvepath(p_document, &t_path) || !FileExists(*t_path))
	{
		/* As on the Mac */
		OXTScriptResultSet("can't open file");
		return;
	}

	if (!OXTEmscriptenShowDocument(*t_path))
	{
		OXTScriptResultSet("no association");
	}
}

/* A URL opens in a new tab of the browser, and a file: URL names a file
 * of the engine's file system (as on the Mac, it is not URL-encoded).
 * The browser opens a tab only while the page answers a click or a key:
 * without one (a handler that a timer sent), the page asks the user,
 * and its Open button opens it (em-system.js). */
void
OXTEmscriptenSystem::LaunchUrl(OXTStringRef p_url)
{
	if (OXTStringBeginsWithCString(p_url, (const char_t *) "file:",
	                              kOXTStringOptionCompareCaseless))
	{
		uindex_t t_start = 5;
		if (OXTStringBeginsWithCString(p_url, (const char_t *) "file:///",
		                              kOXTStringOptionCompareCaseless))
		{
			t_start = 7;
		}

		OXTAutoStringRef t_path;
		if (!OXTStringCopySubstring(p_url,
		                           OXTRangeMakeMinMax(t_start, OXTStringGetLength(p_url)),
		                           &t_path))
		{
			OXTScriptResultSet("no association");
			return;
		}

		LaunchDocument(*t_path);
		return;
	}

	OXTAutoStringRefAsUTF16String t_url_u16;
	if (!t_url_u16.Lock(p_url) ||
	    0 == OXTEmscriptenSystemLaunchUrl(t_url_u16.Ptr(), t_url_u16.Size()))
	{
		/* javascript: and data: URLs are refused, as is what is not a
		 * URL */
		OXTScriptResultSet("no association");
	}
}

bool
OXTEmscriptenSystem::GetDNSservers(OXTListRef & r_list)
{
	/* DNS servers aren't available */
	return false;
}

// These functions is implemented in javascript
extern "C" int32_t OXTEmscriptenDialogShowAlert(const unichar_t* p_message, size_t p_message_length);

void
OXTEmscriptenSystem::ShowMessageDialog(OXTStringRef p_title,
                                      OXTStringRef p_message)
{
	OXTAutoStringRefAsUTF16String t_message_u16;
	t_message_u16.Lock(p_message);
	OXTEmscriptenDialogShowAlert(t_message_u16.Ptr(), t_message_u16.Size());
}

/* ----------------------------------------------------------------
 * Interface with browser JavaScript
 * ---------------------------------------------------------------- */

void
OXTEmscriptenSystem::DoAlternateLanguage(OXTStringRef p_script,
                    OXTStringRef p_language)
{
	if (!OXTStringIsEqualToCString(p_language, "javascript", kOXTStringOptionCompareCaseless))
	{
		OXTScriptResultSet("alternate language not found");
		return;
	}

	bool t_success = true;

	OXTAutoValueRef t_result;
	t_success = OXTEmscriptenJSEvaluateScript(p_script, &t_result);

	if (!t_success)
	{
		OXTScriptResultSet("execution error");
		return;
	}

	/* OXT-Beyond: the result is the script's value when it is a string, a
	 * number, a boolean, binary data (a Uint8Array), or undefined or null
	 * (empty), as the dictionary says; a JavaScript array, object or
	 * function is not supported, and gives "execution error". Before, the
	 * result held the engine's own value for it, a list or an object that
	 * a script could not use: comparing the result with anything threw an
	 * error. */
	switch (OXTValueGetTypeCode(*t_result))
	{
		case kOXTValueTypeCodeNull:
		case kOXTValueTypeCodeBoolean:
		case kOXTValueTypeCodeNumber:
		case kOXTValueTypeCodeName:
		case kOXTValueTypeCodeString:
		case kOXTValueTypeCodeData:
			OXTScriptResultSetValue(*t_result);
			break;
		default:
			OXTScriptResultSet("execution error");
			break;
	}
}

bool
OXTEmscriptenSystem::AlternateLanguages(OXTListRef & r_list)
{
	OXTAutoListRef t_list;
	OXTAutoStringRef t_js_string;

	return OXTStringCreateWithCString("javascript", &t_js_string) && \
		OXTListCreateMutable('\n', &t_list) && \
		OXTListAppend(*t_list, *t_js_string) && \
		OXTListCopy(*t_list, r_list);
}

//////////

extern "C" OXT_DLLEXPORT_DEF
OXTValueRef OXTEmscriptenSystemCallHandler(OXTHandlerRef p_handler, OXTProperListRef p_params)
{
	OXTProperListRef t_in_out_params = OXTValueRetain(p_params);
	
	OXTErrorRef t_error = nil;
	OXTValueRef t_result = nil;
	t_error = OXTHandlerTryToInvokeWithList(p_handler, t_in_out_params, t_result);
	
	OXTValueRelease(t_in_out_params);
	
	if (t_error)
	{
		OXTValueRelease(t_error);
		return nil;
	}
	
	return t_result;
}

//////////

extern "C" OXT_DLLEXPORT_DEF
OXTNullRef OXTEmscriptenUtilCreateNull()
{
	return OXTValueRetain(kOXTNull);
}

extern "C" OXT_DLLEXPORT_DEF
OXTBooleanRef OXTEmscriptenUtilCreateBoolean(bool p_value)
{
	OXTBooleanRef t_boolean;
	if (!OXTBooleanCreateWithBool(p_value, t_boolean))
		return nil;
	
	return t_boolean;
}

extern "C" OXT_DLLEXPORT_DEF
bool OXTEmscriptenUtilGetBooleanValue(OXTBooleanRef p_boolean)
{
	return p_boolean == kOXTTrue;
}

extern "C" OXT_DLLEXPORT_DEF
OXTNumberRef OXTEmscriptenUtilCreateNumberWithReal(real64_t p_value)
{
	OXTNumberRef t_number = nil;
	if (!OXTNumberCreateWithReal(p_value, t_number))
		return nil;
		
	return t_number;
}

extern "C" OXT_DLLEXPORT_DEF
OXTStringRef OXTEmscriptenUtilCreateStringWithCharsAndRelease(unichar_t *p_utf16_string, uint32_t p_length)
{
	// (The page had no memory for it)
	if (p_utf16_string == nil)
	{
		OXTErrorThrowOutOfMemory();
		return nil;
	}

	OXTStringRef t_string = nil;
	if (!OXTStringCreateWithCharsAndRelease(p_utf16_string, p_length, t_string))
	{
		OXTMemoryDeleteArray(p_utf16_string);
		return nil;
	}
	
	return t_string;
}

extern "C" OXT_DLLEXPORT_DEF
OXTStringRef OXTEmscriptenUtilFormatAsString(OXTValueRef p_value)
{
	OXTStringRef t_string = nil;
	if (!OXTStringFormat(t_string, "%@", p_value))
		return nil;
	return t_string;
}

extern "C" OXT_DLLEXPORT_DEF
OXTProperListRef OXTEmscriptenUtilCreateMutableProperList()
{
	OXTProperListRef t_list = nil;
	if (!OXTProperListCreateMutable(t_list))
		return nil;
	
	return t_list;
}

extern "C" OXT_DLLEXPORT_DEF
OXTDataRef OXTEmscriptenUtilCreateDataWithBytesAndRelease(byte_t *p_bytes, uindex_t p_byte_count)
{
	// (The page had no memory for it)
	if (p_bytes == nil)
	{
		OXTErrorThrowOutOfMemory();
		return nil;
	}

	OXTDataRef t_data = nil;
	if (!OXTDataCreateWithBytesAndRelease(p_bytes, p_byte_count, t_data))
	{
		OXTMemoryDeleteArray(p_bytes);
		return nil;
	}
	
	return t_data;
}
