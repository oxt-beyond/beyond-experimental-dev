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

#include "system.h"

#include "mblandroid.h"
#include "mblandroidutil.h"
#include "startup.h"

#include "oxtstring.h"

#include <sys/stat.h>
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>


Boolean OXTU_stoi4(const OXTString&, int4& d);
Boolean OXTU_stob(const OXTString &s, Boolean &condition);

////////////////////////////////////////////////////////////////////////////////

static OXTStringRef s_current_apk_folder = nil;

bool is_apk_path(OXTStringRef p_path)
{
	int32_t t_cmdlen;
	t_cmdlen = OXTStringGetLength(OXTStartupGetEnginePath());
	return OXTStringBeginsWith(p_path, OXTStartupGetEnginePath(), kOXTCompareExact) && (OXTStringGetNativeCharAtIndex(p_path, t_cmdlen) == '/' || OXTStringGetNativeCharAtIndex(p_path, t_cmdlen) == '\0');
}

bool path_to_apk_path(OXTStringRef p_path, OXTStringRef &r_apk_path)
{    
	if (!is_apk_path(p_path))
		return false;
    
    uint32_t t_start;
    t_start = OXTStringGetLength(OXTStartupGetEnginePath());
    
    if (OXTStringGetNativeCharAtIndex(p_path, OXTStringGetLength(OXTStartupGetEnginePath())) == '/')
        t_start++;
        
    return OXTStringCopySubstring(p_path, OXTRangeMakeMinMax(t_start, OXTStringGetLength(p_path)), r_apk_path);
}

bool path_from_apk_path(OXTStringRef p_apk_path, OXTStringRef& r_path)
{
	return OXTStringFormat(r_path, "%@/%@", OXTStartupGetEnginePath(), p_apk_path);
}

bool apk_folder_exists(OXTStringRef p_apk_path)
{
	bool t_exists = false;
	OXTAndroidEngineCall("isAssetFolder", "bx", &t_exists, p_apk_path);
	return t_exists;
}

bool apk_file_exists(OXTStringRef p_apk_path)
{
	bool t_exists;
	OXTAndroidEngineCall("isAssetFile", "bx", &t_exists, p_apk_path);
	return t_exists;
}

bool apk_get_file_length(OXTStringRef p_apk_path, int32_t &r_length)
{
	if (!apk_file_exists(p_apk_path))
		return false;
	OXTAndroidEngineCall("getAssetFileLength", "ix", &r_length, p_apk_path);
	return true;
}

bool apk_get_file_offset(OXTStringRef p_apk_path, int32_t &r_offset)
{
	if (!apk_file_exists(p_apk_path))
		return false;
	OXTAndroidEngineCall("getAssetFileStartOffset", "ix", &r_offset, p_apk_path);
	return true;
}

bool apk_get_current_folder(OXTStringRef& r_folder)
{
	if (s_current_apk_folder != nil)
		return OXTStringCopy(s_current_apk_folder, r_folder);
	return false;
}

bool apk_set_current_folder(OXTStringRef p_apk_path)
{
	if (p_apk_path == nil)
	{
		OXTValueRelease(s_current_apk_folder);
		s_current_apk_folder = nil;
		return true;
	}

	if (!apk_folder_exists(p_apk_path))
		return false;

	if (s_current_apk_folder != nil)
		OXTValueRelease(s_current_apk_folder);
	s_current_apk_folder = OXTValueRetain(p_apk_path);
	return true;
}

bool apk_list_folder_entries(OXTStringRef p_apk_folder, OXTSystemListFolderEntriesCallback p_callback, void *p_context)
{
	OXTAutoStringRef t_list;

	OXTAndroidEngineCall("getAssetFolderEntryList", "xx", &(&t_list), p_apk_folder);
	if (*t_list == nil)
		return false;

	// getAssetFolderEntryList returns entries in the following format:
	// each entry comprises two lines - the filename on the first line,
	// followed by a second line containing the filesize & is_folder boolean separated by a comma

	char *t_fname;
	char *t_fsize;
	char *t_ffolder;

	OXTSystemFolderEntry t_entry;
	OXTMemoryClear(&t_entry, sizeof(t_entry));
	t_entry.permissions = 0444;

	// get stat info from bundle file
	struct stat t_stat;
    OXTAutoStringRefAsUTF8String t_utf8_mccmd;
	if (!t_utf8_mccmd . Lock(OXTStartupGetEnginePath()))
		return false;
	if (0 != stat(*t_utf8_mccmd, &t_stat))
		return false;

	t_entry . modification_time = t_stat . st_mtime;
	t_entry . access_time = t_stat . st_atime;
	t_entry . user_id = t_stat . st_uid;
	t_entry . group_id = t_stat . st_gid;
	t_entry . permissions = t_stat . st_mode & 0444;

    char* t_next_entry;
    OXTAutoCustomPointer<char, OXTMemoryDeleteArray> t_utf8_files;
    if (!OXTStringConvertToUTF8String(*t_list, &t_utf8_files))
	    return false;

    t_next_entry = *t_utf8_files;
    
    bool t_more_entries;
    t_more_entries = true;
    
	while (t_more_entries)
	{
		uint32_t t_next_index = 0;
		uint32_t t_size_index = 0;
		uint32_t t_folder_index = 0;
		int32_t t_size;
		Boolean t_is_folder;

		t_fname = t_next_entry;
		if (!OXTCStringFirstIndexOf(t_fname, '\n', t_size_index))
			return false;

		t_fsize = t_fname + t_size_index;
		*t_fsize++ = '\0';

		if (!OXTCStringFirstIndexOf(t_fsize, ',', t_folder_index))
			return false;

		t_ffolder = t_fsize + t_folder_index;
		*t_ffolder++ = '\0';

		if (OXTCStringFirstIndexOf(t_ffolder, '\n', t_next_index))
		{
			t_next_entry = t_ffolder + t_next_index;
			*t_next_entry++ = '\0';
		}
		else
		{
			t_next_entry = t_ffolder + OXTCStringLength(t_ffolder);
			// AL-2014-06-25: [[ Bug 12659 ]] If there are no more lines, this is the last entry.
			t_more_entries = false;
		}

		// 2017-01-07: [[ Bug 18459 ]] Make sure OXTU_stob() is execute and t_is_folder is set.
		if (!OXTU_stob(t_ffolder, t_is_folder) || !OXTU_stoi4(t_fsize, t_size))
			return false;

		// SN-2014-01-13: [[ RefactorUnicode ]] Asset filenames are in ASCII
		OXTAutoStringRef t_assetFile;
		if (!OXTStringCreateWithCString(t_fname, &t_assetFile))
			return false;
            
		t_entry.name = *t_assetFile;
		t_entry.data_size = t_size;
		t_entry.is_folder = t_is_folder;

		if (!p_callback(p_context, &t_entry))
			return false;
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////

Boolean OXTAndroidSystem::CreateFolder(OXTStringRef p_path)
{
	if (is_apk_path(p_path))
		return false;

    OXTAutoStringRefAsUTF8String t_utf8_path;
    if (!t_utf8_path . Lock(p_path))
        return false;
	return mkdir(*t_utf8_path, 0777) == 0;
}

Boolean OXTAndroidSystem::DeleteFolder(OXTStringRef p_path)
{
	if (is_apk_path(p_path))
		return false;

    OXTAutoStringRefAsUTF8String t_utf8_path;
    if (!t_utf8_path . Lock(p_path))
        return false;
	return rmdir(*t_utf8_path) == 0;
}

Boolean OXTAndroidSystem::DeleteFile(OXTStringRef p_path)
{
	if (is_apk_path(p_path))
		return false;

    OXTAutoStringRefAsUTF8String t_utf8_path;
    if (!t_utf8_path . Lock(p_path))
        return false;
	return unlink(*t_utf8_path) == 0;
}

Boolean OXTAndroidSystem::RenameFileOrFolder(OXTStringRef p_old_name, OXTStringRef p_new_name)
{
	if (is_apk_path(p_old_name) || is_apk_path(p_new_name))
		return false;

    OXTAutoStringRefAsUTF8String t_old_name;
    if (!t_old_name . Lock(p_old_name))
        return false;
    OXTAutoStringRefAsUTF8String t_new_name;
    if (!t_new_name . Lock(p_new_name))
        return false;
	return rename(*t_old_name, *t_new_name) == 0;
}

////////////////////////////////////////////////////////////////////////////////

Boolean OXTAndroidSystem::BackupFile(OXTStringRef p_old_name, OXTStringRef p_new_name)
{
	return RenameFileOrFolder(p_old_name, p_new_name);
}

Boolean OXTAndroidSystem::UnbackupFile(OXTStringRef p_old_name, OXTStringRef p_new_name)
{
	return RenameFileOrFolder(p_old_name, p_new_name);
}

////////////////////////////////////////////////////////////////////////////////

Boolean OXTAndroidSystem::CreateAlias(OXTStringRef p_target, OXTStringRef p_alias)
{
	if (is_apk_path(p_target) || is_apk_path(p_alias))
		return false;

    OXTAutoStringRefAsUTF8String t_target;
    if (!t_target . Lock(p_target))
        return false;
    OXTAutoStringRefAsUTF8String t_alias;
    if (!t_alias . Lock(p_alias))
        return false;
	return symlink(*t_target, *t_alias) == 0;
}

Boolean OXTAndroidSystem::ResolveAlias(OXTStringRef p_target, OXTStringRef& r_dest)
{
	if (is_apk_path(p_target))
		return false;

	return OXTStringCopy(p_target, r_dest);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTAndroidSystem::GetCurrentFolder(OXTStringRef& r_path)
{
    OXTAutoStringRef t_folder;
	if (apk_get_current_folder(&t_folder))
	{
		return path_from_apk_path(*t_folder, r_path);
	}
	else
	{
        OXTAutoNativeCharArray t_folder_char;
        if (!t_folder_char . New (PATH_MAX + 1))
            return false;

		if (NULL == getcwd((char*)t_folder_char . Chars(), PATH_MAX + 1))
			return false;
        
        // OXT-Beyond: Android's paths are UTF-8, as every other call here
        // takes them to be. This one read native chars, so in a folder whose
        // name has an accent the defaultFolder was garbled, and no relative
        // path worked.
        return OXTStringCreateWithBytes((const byte_t *)t_folder_char . Chars(),
                                       strlen((char*)t_folder_char . Chars()),
                                       kOXTStringEncodingUTF8, false, r_path);
    }
}

Boolean OXTAndroidSystem::SetCurrentFolder(OXTStringRef p_path)
{
    OXTAutoStringRefAsUTF8String t_path;
    t_path . Lock(p_path);
	OXTLog("SetCurrentFolder(%s)", *t_path);
	OXTAutoStringRef t_apk_path;
	if (path_to_apk_path(p_path, &t_apk_path))
		return apk_set_current_folder(*t_apk_path);
	else
	{
		bool t_success = chdir(*t_path) == 0;
		if (t_success)
			apk_set_current_folder(nil);
		return t_success;
	}
}

////////////////////////////////////////////////////////////////////////////////

Boolean OXTAndroidSystem::FileExists(OXTStringRef p_path)
{
	OXTAutoStringRef t_apk_path;
	if (path_to_apk_path(p_path, &t_apk_path))
		return apk_file_exists(*t_apk_path);

	struct stat t_info;
	
	bool t_found;
    OXTAutoStringRefAsUTF8String t_path;
    t_path . Lock(p_path);
	t_found = stat(*t_path, &t_info) == 0;
	if (t_found && !S_ISDIR(t_info.st_mode))
		return true;
	
	return false;
}

Boolean OXTAndroidSystem::FolderExists(OXTStringRef p_path)
{
	OXTAutoStringRef t_apk_path;
	if (path_to_apk_path(p_path, &t_apk_path))
		return apk_folder_exists(*t_apk_path);

	struct stat t_info;
	
	bool t_found;
    OXTAutoStringRefAsUTF8String t_path;
    t_path . Lock(p_path);
	t_found = stat(*t_path, &t_info) == 0;
	if (t_found && S_ISDIR(t_info.st_mode))
		return true;
	
	return false;
}

Boolean OXTAndroidSystem::FileNotAccessible(OXTStringRef p_path)
{
	OXTAutoStringRef t_apk_path;
	if (path_to_apk_path(p_path, &t_apk_path))
		return !apk_file_exists(*t_apk_path) && !apk_folder_exists(*t_apk_path);

	struct stat t_info;
    OXTAutoStringRefAsUTF8String t_path;
    t_path . Lock(p_path);
	if (stat(*t_path, &t_info) != 0)
		return false;
	
	if (S_ISDIR(t_info . st_mode))
		return true;
	
	if ((t_info . st_mode & S_IWUSR) == 0)
		return true;
	
	return false;
}

Boolean OXTAndroidSystem::ChangePermissions(OXTStringRef p_path, uint2 p_mask)
{
	if (is_apk_path(p_path))
		return false;

    OXTAutoStringRefAsUTF8String t_path;
    if (!t_path . Lock(p_path))
        return false;
	return chmod(*t_path, p_mask) == 0;
}

uint2 OXTAndroidSystem::UMask(uint2 p_mask)
{
	return umask(p_mask);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTAndroidSystem::GetTemporaryFileName(OXTStringRef &r_tmp_name)
{
	// The folder for such files is the one that Android gives the app in
	// TMPDIR, which the C library's tmpnam() uses too, or the app's cache.
	OXTAutoStringRef t_folder;
	const char *t_tmpdir;
	t_tmpdir = getenv("TMPDIR");
	if (t_tmpdir != nil && *t_tmpdir != '\0')
		OXTMust(OXTStringCreateWithSysString(t_tmpdir, &t_folder));
	else
		OXTAndroidEngineCall("getSpecialFolderPath", "xx", &(&t_folder), OXTSTR("temporary"));

	// A file is made and deleted again, so the name is one that nothing has
	OXTAutoStringRef t_template;
	OXTAutoStringRefAsSysString t_sys_template;
	if (*t_folder != nil &&
		OXTStringFormat(&t_template, "%@/tmpnam.XXXXXXXXXX", *t_folder) &&
		t_sys_template.Lock(*t_template))
	{
		OXTAutoCustomPointer<char, OXTCStringFree> t_name;
		int t_file;
		if (OXTCStringClone(*t_sys_template, &t_name) &&
			(t_file = mkstemp(*t_name)) != -1)
		{
			close(t_file);
			unlink(*t_name);
			return OXTStringCreateWithSysString(*t_name, r_tmp_name);
		}
	}

	r_tmp_name = OXTValueRetain(kOXTEmptyString);
	return false;
}

extern bool OXTAndroidCheckRuntimePermission(OXTStringRef p_permission);
Boolean OXTAndroidSystem::GetStandardFolder(OXTNameRef p_folder, OXTStringRef &r_folder)
{
    // accessing "external documents", "external cache" etc requires Write External Storage permission
    if (OXTStringBeginsWith(OXTNameGetString(p_folder), OXTSTR("external"), kOXTStringOptionCompareCaseless) && \
        !OXTAndroidCheckRuntimePermission(OXTSTR("android.permission.WRITE_EXTERNAL_STORAGE")))
    {
        r_folder = OXTValueRetain(kOXTEmptyString);
        return False;
    }
    
    // SN-2015-04-16: [[ Bug 14295 ]] The resources folder on Mobile is the same
    //   as the engine folder.
    if (OXTNameIsEqualToCaseless(p_folder, OXTN_engine)
        || OXTNameIsEqualToCaseless(p_folder, OXTN_resources))
    {
        OXTLog("GetStandardFolder(\"%@\") -> \"%@\"", OXTNameGetString(p_folder), OXTStartupGetEnginePath());
        return OXTStringCopy(OXTStartupGetEnginePath(), r_folder);
    }
    
    OXTAutoStringRef t_stdfolder;
    OXTAndroidEngineCall("getSpecialFolderPath", "xx", &(&t_stdfolder), OXTNameGetString(p_folder));
    
    OXTLog("GetStandardFolder(\"%@\") -> \"%@\"", p_folder, *t_stdfolder == nil ? kOXTEmptyString : *t_stdfolder);
    
    r_folder = OXTValueRetain(*t_stdfolder == nil ? kOXTEmptyString : *t_stdfolder);
    return True;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTAndroidSystem::LongFilePath(OXTStringRef p_path, OXTStringRef& r_long_path)
{
	return OXTStringCopy(p_path, r_long_path);
}

bool OXTAndroidSystem::ShortFilePath(OXTStringRef p_path, OXTStringRef& r_short_path)
{
	return OXTStringCopy(p_path, r_short_path);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTAndroidSystem::PathToNative(OXTStringRef p_path, OXTStringRef& r_native)
{
	return OXTStringCopy(p_path, r_native);
}

bool OXTAndroidSystem::PathFromNative(OXTStringRef p_native, OXTStringRef& r_path)
{
	return OXTStringCopy(p_native, r_path);
}

bool OXTAndroidSystem::ResolvePath(OXTStringRef p_path, OXTStringRef& r_resolved)
{
    OXTAutoStringRef t_path_no_extra_slashes;
	OXTAutoStringRef t_absolute_path;
	if (OXTStringGetCharAtIndex(p_path, 0) != '/')
	{
		OXTAutoStringRef t_folder;
		if (!GetCurrentFolder(&t_folder))
			return false;
        
		if (!OXTStringMutableCopy(*t_folder, &t_absolute_path) ||
			!OXTStringAppendChar(*t_absolute_path, '/') ||
			!OXTStringAppend(*t_absolute_path, p_path))
			return false;
        
		t_path_no_extra_slashes = *t_absolute_path;
	}
	else if (!OXTStringMutableCopy(p_path, &t_path_no_extra_slashes))
		return false;

    // IM-2012-10-09 - [[ BZ 10432 ]] strip out extra slashes from paths
    uindex_t t_length;
    t_length = OXTStringGetLength(*t_path_no_extra_slashes);
    uindex_t t_offset;
    t_offset = 1;
    while (t_offset < t_length && OXTStringFirstIndexOfChar(*t_path_no_extra_slashes, '/', t_offset, kOXTStringOptionCompareExact, t_offset))
	{
        if (OXTStringGetNativeCharAtIndex(*t_path_no_extra_slashes, ++t_offset) == '/')
        {
			if (!OXTStringRemove(*t_path_no_extra_slashes, OXTRangeMake(t_offset, 1)))
				return false;
            t_length--;
        }
	}
    
    r_resolved = OXTValueRetain(*t_path_no_extra_slashes);
    return true;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTAndroidSystem::ListFolderEntries(OXTStringRef p_folder, OXTSystemListFolderEntriesCallback p_callback, void *p_context)
{
	OXTAutoStringRef t_apk_folder;
	if ((p_folder == nil && apk_get_current_folder (&t_apk_folder)) ||
		(p_folder != nil && path_to_apk_path (p_folder, &t_apk_folder)))
		return apk_list_folder_entries (*t_apk_folder, p_callback, p_context);

	OXTAutoStringRefAsUTF8String t_path;
	if (!t_path . Lock(p_folder == nil ? OXTSTR(".") : p_folder))
		return false;

	DIR *t_dir;
	t_dir = opendir(*t_path);
	if (t_dir == NULL)
		return false;
	
	OXTSystemFolderEntry t_entry;
	memset(&t_entry, 0, sizeof(OXTSystemFolderEntry));
	
	bool t_success;
	t_success = true;
	while(t_success)
	{
		struct dirent *t_dir_entry;
		t_dir_entry = readdir(t_dir);
		if (t_dir_entry == NULL)
			break;
		
		if (strcmp(t_dir_entry -> d_name, ".") == 0)
			continue;
		
		// OXT-Beyond: as on Linux (dsklnxfiles.cpp), a link that points
		// nowhere has its own details, not those of the entry before it, and
		// a name may be longer than 255 bytes
		struct stat t_stat;
		if (fstatat(dirfd(t_dir), t_dir_entry -> d_name, &t_stat, 0) != 0 &&
			fstatat(dirfd(t_dir), t_dir_entry -> d_name, &t_stat, AT_SYMLINK_NOFOLLOW) != 0)
			memset(&t_stat, 0, sizeof(t_stat));
        
        OXTStringRef t_unicode_str;
        OXTMust(OXTStringCreateWithBytes((byte_t*)t_dir_entry -> d_name, strlen(t_dir_entry -> d_name), kOXTStringEncodingUTF8, false, t_unicode_str));
		
		t_entry . name = t_unicode_str;
		t_entry . data_size = t_stat . st_size;
		t_entry . resource_size = 0;
		t_entry . modification_time = t_stat . st_mtime;
		t_entry . access_time = t_stat . st_atime;
		t_entry . user_id = t_stat . st_uid;
		t_entry . group_id = t_stat . st_gid;
		t_entry . permissions = t_stat . st_mode & 0777;
		t_entry . is_folder = S_ISDIR(t_stat . st_mode);
		
		t_success = p_callback(p_context, &t_entry);
        OXTValueRelease(t_unicode_str);
	}
	
	closedir(t_dir);
	
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

real8 OXTAndroidSystem::GetFreeDiskSpace()
{
    return 0.0;
}

////////////////////////////////////////////////////////////////////////////////

// IM-2016-03-04: [[ Bug 16917 ]] Return location of installed libraries.
bool OXTAndroidGetLibraryPath(OXTStringRef &r_path)
{
	OXTStringRef t_path;
	t_path = nil;
	
	OXTAndroidEngineCall("getLibraryPath", "x", &t_path);
	
	if (t_path == nil)
		return false;
	
	r_path = t_path;
	return true;
}

////////////////////////////////////////////////////////////////////////////////
