/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

#include "dskmacfiles.h"

#include <errno.h>
#include <fcntl.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/attr.h>
#include <sys/mount.h>
#include <sys/paths.h>
#include <sys/stat.h>
#include <sys/vnode.h>
#include <sys/xattr.h>
#include <unistd.h>

////////////////////////////////////////////////////////////////////////////////

bool OXTMacFolderHasNativeEntries(const char *p_folder)
{
	struct statfs t_info;
	if (statfs(p_folder, &t_info) != 0)
		return false;

	return strcmp(t_info.f_fstypename, "apfs") == 0 ||
		strcmp(t_info.f_fstypename, "hfs") == 0;
}

// Takes the next value out of what getattrlistbulk has filled in. (They are
// packed, with each at a multiple of four bytes.)
template<typename T> static T __Take(const char *&x_from)
{
	T t_value;
	memcpy(&t_value, x_from, sizeof(T));
	x_from += sizeof(T);
	return t_value;
}

// (Carbon counts in parts of 1/65536 of a second. With more, the last moment of
// a second would be the next one in a double.)
static double __TakeTime(const char *&x_from)
{
	struct timespec t_time = __Take<struct timespec>(x_from);
	return (double)t_time.tv_sec + (double)((int64_t)t_time.tv_nsec * 65536 / 1000000000) / 65536.0;
}

// Reads one entry; false when nothing but its name could be got
static bool __ReadEntry(const char *p_from, OXTMacFolderEntry& r_entry)
{
	const char *t_from = p_from + sizeof(uint32_t);
	attribute_set_t t_has = __Take<attribute_set_t>(t_from);

	memset(&r_entry, 0, sizeof(r_entry));
	r_entry.name = "";

	uint32_t t_error = 0;
	if (t_has.commonattr & ATTR_CMN_ERROR)
		t_error = __Take<uint32_t>(t_from);

	if (t_has.commonattr & ATTR_CMN_NAME)
	{
		// (where the name is, is told from the value's own place)
		const char *t_place = t_from;
		attrreference_t t_name = __Take<attrreference_t>(t_from);
		r_entry.name = t_place + t_name.attr_dataoffset;
	}

	if (t_error != 0)
		return false;

	fsobj_type_t t_kind = VNON;
	if (t_has.commonattr & ATTR_CMN_OBJTYPE)
		t_kind = __Take<fsobj_type_t>(t_from);
	r_entry.is_folder = t_kind == VDIR;

	if (t_has.commonattr & ATTR_CMN_CRTIME)
		r_entry.creation_time = __TakeTime(t_from);
	if (t_has.commonattr & ATTR_CMN_MODTIME)
		r_entry.modification_time = __TakeTime(t_from);
	if (t_has.commonattr & ATTR_CMN_ACCTIME)
		r_entry.access_time = __TakeTime(t_from);
	if (t_has.commonattr & ATTR_CMN_BKUPTIME)
		r_entry.backup_time = __TakeTime(t_from);

	if (t_has.commonattr & ATTR_CMN_FNDRINFO)
	{
		if (!r_entry.is_folder)
		{
			memcpy(r_entry.type, t_from, 4);
			memcpy(r_entry.creator, t_from + 4, 4);
		}
		t_from += 32;
	}

	if (t_has.commonattr & ATTR_CMN_OWNERID)
		r_entry.user_id = __Take<uint32_t>(t_from);
	if (t_has.commonattr & ATTR_CMN_GRPID)
		r_entry.group_id = __Take<uint32_t>(t_from);
	if (t_has.commonattr & ATTR_CMN_ACCESSMASK)
		r_entry.mode = __Take<uint32_t>(t_from);

	uint32_t t_mount_status;
	t_mount_status = 0;
	if (t_has.dirattr & ATTR_DIR_MOUNTSTATUS)
		t_mount_status = __Take<uint32_t>(t_from);

	if (t_has.fileattr & ATTR_FILE_DATALENGTH)
		r_entry.data_size = (uint64_t)__Take<off_t>(t_from);
	if (t_has.fileattr & ATTR_FILE_RSRCLENGTH)
		r_entry.resource_size = (uint64_t)__Take<off_t>(t_from);

	// Carbon gives a symbolic link the type that the Finder shows for it
	if (t_kind == VLNK)
	{
		memcpy(r_entry.type, "slnk", 4);
		memcpy(r_entry.creator, "rhap", 4);
	}

	// Carbon has the folder that a volume is mounted on (as those in /Volumes
	// are) as a file, of a type of its own, that nobody may use. Scripts have
	// always had it so: a volume is in the files of /Volumes.
	if ((t_mount_status & DIR_MNTSTATUS_MNTPOINT) != 0)
	{
		r_entry.is_folder = false;
		r_entry.user_id = 0;
		r_entry.group_id = 0;
		r_entry.mode = 0;
		memcpy(r_entry.type, "lcmt", 4);
		memcpy(r_entry.creator, "rhap", 4);
	}

	return true;
}

bool OXTMacListFolder(const char *p_folder, OXTMacFolderEntryCallback p_callback, void *p_context)
{
	int t_folder;
	t_folder = open(p_folder, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	if (t_folder == -1)
		return false;

	struct attrlist t_wanted;
	memset(&t_wanted, 0, sizeof(t_wanted));
	t_wanted.bitmapcount = ATTR_BIT_MAP_COUNT;
	t_wanted.commonattr = ATTR_CMN_RETURNED_ATTRS | ATTR_CMN_ERROR |
		ATTR_CMN_NAME | ATTR_CMN_OBJTYPE |
		ATTR_CMN_CRTIME | ATTR_CMN_MODTIME | ATTR_CMN_ACCTIME | ATTR_CMN_BKUPTIME |
		ATTR_CMN_FNDRINFO | ATTR_CMN_OWNERID | ATTR_CMN_GRPID | ATTR_CMN_ACCESSMASK;
	t_wanted.dirattr = ATTR_DIR_MOUNTSTATUS;
	t_wanted.fileattr = ATTR_FILE_DATALENGTH | ATTR_FILE_RSRCLENGTH;

	const size_t kBufferSize = 65536;
	char *t_buffer;
	t_buffer = (char *)malloc(kBufferSize);

	bool t_success;
	t_success = t_buffer != NULL;

	bool t_first;
	t_first = true;
	while(t_success)
	{
		int t_count;
		t_count = getattrlistbulk(t_folder, &t_wanted, t_buffer, kBufferSize, 0);
		if (t_count < 0 && errno == EINTR)
			continue;
		if (t_count < 0 && t_first)
			t_success = false;
		if (t_count <= 0)
			break;
		t_first = false;

		const char *t_from;
		t_from = t_buffer;
		for(int i = 0; i < t_count; i++)
		{
			OXTMacFolderEntry t_entry;
			if (__ReadEntry(t_from, t_entry))
				p_callback(p_context, t_entry);

			uint32_t t_length;
			memcpy(&t_length, t_from, sizeof(t_length));
			t_from += t_length;
		}
	}

	free(t_buffer);
	close(t_folder);

	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

double OXTMacGetFreeSpace(void)
{
	struct statfs t_info;
	if (statfs(".", &t_info) != 0)
		return 0.0;

	return (double)t_info.f_bavail * (double)t_info.f_bsize;
}

bool OXTMacListVolumes(OXTMacVolumeCallback p_callback, void *p_context)
{
	CFURLEnumeratorRef t_volumes;
	t_volumes = CFURLEnumeratorCreateForMountedVolumes(kCFAllocatorDefault, kCFURLEnumeratorDefaultBehavior, NULL);
	if (t_volumes == NULL)
		return false;

	for(;;)
	{
		CFURLRef t_volume;
		CFURLEnumeratorResult t_result;
		t_result = CFURLEnumeratorGetNextURL(t_volumes, &t_volume, NULL);
		if (t_result == kCFURLEnumeratorEnd)
			break;
		if (t_result != kCFURLEnumeratorSuccess)
			continue;

		CFStringRef t_name;
		t_name = NULL;
		if (CFURLCopyResourcePropertyForKey(t_volume, kCFURLVolumeNameKey, &t_name, NULL) && t_name != NULL)
		{
			p_callback(p_context, t_name);
			CFRelease(t_name);
		}
	}

	CFRelease(t_volumes);
	return true;
}

////////////////////////////////////////////////////////////////////////////////

// The folder types whose place is known. A path that starts with ~ is in the
// home folder of the user, whatever $HOME is. The two are those of the user's
// domain, and of none; NULL where Carbon has none, or is still asked.
static const struct
{
	uint32_t type;
	const char *in_user_domain;
	const char *elsewhere;
}
kMacFolders[] =
{
	{'desk', "~/Desktop", "~/Desktop"},
	{'docs', "~/Documents", "~/Documents"},
	{'down', "~/Downloads", "~/Downloads"},
	{'pdoc', "~/Pictures", "~/Pictures"},
	{'mdoc', "~/Movies", "~/Movies"},
	{(uint32_t)'\265doc', "~/Music", "~/Music"},
	{'pubb', "~/Public", "~/Public"},
	{'cusr', "~", "~"},
	{'pref', "~/Library/Preferences", "~/Library/Preferences"},
	{'logs', "~/Library/Logs", "~/Library/Logs"},
	{'asup', "~/Library/Application Support", "/Library/Application Support"},
	{'cach', "~/Library/Caches", "/Library/Caches"},
	{'dlib', "~/Library", "/Library"},
	{'font', "~/Library/Fonts", "/System/Library/Fonts"},
	{'macs', "/System", "/System"},
	{'root', NULL, "/System"},
	{'dtop', NULL, "/System"},
	{'usrs', "/Users", "/Users"},
	{'sdat', "/Users/Shared", "/Users/Shared"},
	{'apps', NULL, "/Applications"},
	{'sprf', NULL, "/System/Library/PreferencePanes"},
	{'csrv', NULL, "/System/Library/CoreServices"},
	{'fram', NULL, "/System/Library/Frameworks"},
	{'pfrm', NULL, "/System/Library/PrivateFrameworks"},
	{'klay', NULL, "/System/Library/Keyboard Layouts"},
	{'kext', NULL, "/System/Library/Extensions"},
	{'ssnd', NULL, "/System/Library/Sounds"},
	{'sync', NULL, "/System/Library/ColorSync"},
	{'prof', NULL, "/System/Library/ColorSync/Profiles"},
};

bool OXTMacFindFolder(uint32_t p_type, bool p_in_user_domain, char r_path[PATH_MAX])
{
	// An app in a sandbox has a home folder of its own, which this variable
	// has the path of
	if (getenv("CFFIXED_USER_HOME") != NULL)
		return false;

	char t_path[PATH_MAX];

	if (p_type == 'temp')
	{
		// The folder in the user's own temporary folder that Carbon has its
		// temporary files in
		char t_temp[PATH_MAX], t_real_temp[PATH_MAX];
		size_t t_length;
		t_length = confstr(_CS_DARWIN_USER_TEMP_DIR, t_temp, sizeof(t_temp));
		if (t_length == 0 || t_length > sizeof(t_temp) ||
				realpath(t_temp, t_real_temp) == NULL ||
				snprintf(t_path, sizeof(t_path), "%s/TemporaryItems", t_real_temp) >= (int)sizeof(t_path))
			return false;
	}
	else
	{
		const char *t_place;
		t_place = NULL;
		for(size_t i = 0; i < sizeof(kMacFolders) / sizeof(kMacFolders[0]); i++)
			if (kMacFolders[i].type == p_type)
			{
				t_place = p_in_user_domain ? kMacFolders[i].in_user_domain : kMacFolders[i].elsewhere;
				break;
			}
		if (t_place == NULL)
			return false;

		const char *t_home;
		t_home = "";
		if (t_place[0] == '~')
		{
			struct passwd *t_user;
			t_user = getpwuid(getuid());
			if (t_user == NULL || t_user->pw_dir == NULL || t_user->pw_dir[0] != '/')
				return false;
			t_home = t_user->pw_dir;
			t_place += 1;
		}
		if (snprintf(t_path, sizeof(t_path), "%s%s", t_home, t_place) >= (int)sizeof(t_path))
			return false;
	}

	// One that is not there is for Carbon to make, and where a link has put it
	// is for Carbon to tell
	struct stat t_info;
	char t_real_path[PATH_MAX];
	if (lstat(t_path, &t_info) != 0 || !S_ISDIR(t_info.st_mode) ||
			realpath(t_path, t_real_path) == NULL || strcmp(t_path, t_real_path) != 0)
		return false;

	strcpy(r_path, t_path);
	return true;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTMacGetFinderInfo(const char *p_path, uint8_t r_info[32])
{
	memset(r_info, 0, 32);

	ssize_t t_size;
	t_size = getxattr(p_path, XATTR_FINDERINFO_NAME, r_info, 32, 0, 0);
	if (t_size == 32)
		return true;

	memset(r_info, 0, 32);
	return t_size == -1 && errno == ENOATTR;
}

bool OXTMacSetFinderInfo(const char *p_path, const uint8_t p_info[32])
{
	return setxattr(p_path, XATTR_FINDERINFO_NAME, p_info, 32, 0, 0) == 0;
}

////////////////////////////////////////////////////////////////////////////////

int OXTMacOpenResourceFork(const char *p_path, bool p_to_write)
{
	char t_path[PATH_MAX];
	if (snprintf(t_path, sizeof(t_path), "%s" _PATH_RSRCFORKSPEC, p_path) >= (int)sizeof(t_path))
	{
		errno = ENAMETOOLONG;
		return -1;
	}

	return open(t_path, (p_to_write ? O_WRONLY | O_CREAT : O_RDONLY) | O_CLOEXEC, 0666);
}

bool OXTMacHasResourceFork(const char *p_path)
{
	return getxattr(p_path, XATTR_RESOURCEFORK_NAME, NULL, 0, 0, 0) >= 0;
}

bool OXTMacReadFully(int p_file, void *p_buffer, size_t p_size, size_t& r_read)
{
	r_read = 0;
	while(r_read < p_size)
	{
		ssize_t t_read;
		t_read = read(p_file, (char *)p_buffer + r_read, p_size - r_read);
		if (t_read == -1 && errno == EINTR)
			continue;
		if (t_read == -1)
			return false;
		if (t_read == 0)
			break;
		r_read += t_read;
	}
	return true;
}

bool OXTMacWriteFully(int p_file, const void *p_buffer, size_t p_size)
{
	size_t t_written;
	t_written = 0;
	while(t_written < p_size)
	{
		ssize_t t_size;
		t_size = write(p_file, (const char *)p_buffer + t_written, p_size - t_written);
		if (t_size == -1 && errno == EINTR)
			continue;
		if (t_size <= 0)
			return false;
		t_written += t_size;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////

static CFURLRef __CreateURL(const char *p_path, bool p_is_folder)
{
	return CFURLCreateFromFileSystemRepresentation(kCFAllocatorDefault, (const UInt8 *)p_path, strlen(p_path), p_is_folder);
}

bool OXTMacCreateAlias(const char *p_target, const char *p_alias)
{
	struct stat t_info;
	if (stat(p_target, &t_info) != 0)
		return false;

	// (no other file is written over)
	int t_file;
	t_file = open(p_alias, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0666);
	if (t_file == -1)
		return false;
	close(t_file);

	CFURLRef t_target, t_alias;
	t_target = __CreateURL(p_target, S_ISDIR(t_info.st_mode));
	t_alias = __CreateURL(p_alias, false);

	CFDataRef t_data;
	t_data = NULL;
	if (t_target != NULL && t_alias != NULL)
		t_data = CFURLCreateBookmarkData(kCFAllocatorDefault, t_target, kCFURLBookmarkCreationSuitableForBookmarkFile, NULL, NULL, NULL);

	bool t_success;
	t_success = t_data != NULL && CFURLWriteBookmarkDataToFile(t_data, t_alias, 0, NULL);

	// It has the type and the creator that go with the kind of target now. With
	// those, macOS shows an empty page for an alias of a folder. Carbon's had
	// none, and without them it looks like what it is for.
	uint8_t t_finder_info[32];
	if (t_success && OXTMacGetFinderInfo(p_alias, t_finder_info))
	{
		memset(t_finder_info, 0, 8);
		OXTMacSetFinderInfo(p_alias, t_finder_info);
	}

	if (t_data != NULL)
		CFRelease(t_data);
	if (t_alias != NULL)
		CFRelease(t_alias);
	if (t_target != NULL)
		CFRelease(t_target);

	if (!t_success)
		unlink(p_alias);

	return t_success;
}

bool OXTMacResolveAlias(const char *p_alias, char r_path[PATH_MAX], bool p_silently)
{
	// What an alias is for can be an alias. (Not without end: two can be for
	// each other.)
	char t_path[PATH_MAX];
	if (realpath(p_alias, t_path) == NULL)
		return false;

	int t_count;
	for(t_count = 0; t_count < 32; t_count++)
	{
		// The flag that makes a file an alias
		uint8_t t_info[32];
		struct stat t_stat;
		if (stat(t_path, &t_stat) != 0 || !OXTMacGetFinderInfo(t_path, t_info))
			return false;
		if (S_ISDIR(t_stat.st_mode) || (t_info[8] & 0x80) == 0)
			break;

		CFURLRef t_alias, t_target;
		t_target = NULL;
		t_alias = __CreateURL(t_path, false);
		if (t_alias != NULL)
		{
			CFDataRef t_data;
			t_data = CFURLCreateBookmarkDataFromFile(kCFAllocatorDefault, t_alias, NULL);
			if (t_data != NULL)
			{
				t_target = CFURLCreateByResolvingBookmarkData(kCFAllocatorDefault, t_data, p_silently ? kCFURLBookmarkResolutionWithoutUIMask | kCFURLBookmarkResolutionWithoutMountingMask : 0, NULL, NULL, NULL, NULL);
				CFRelease(t_data);
			}
			CFRelease(t_alias);
		}

		bool t_success;
		t_success = t_target != NULL && CFURLGetFileSystemRepresentation(t_target, true, (UInt8 *)t_path, sizeof(t_path));
		if (t_target != NULL)
			CFRelease(t_target);
		if (!t_success)
			return false;
	}

	return t_count != 0 && t_count != 32 && realpath(t_path, r_path) != NULL;
}

////////////////////////////////////////////////////////////////////////////////

static bool __IsOnHFS(const char *p_path)
{
	struct statfs t_info;
	return statfs(p_path, &t_info) == 0 && strcmp(t_info.f_fstypename, "hfs") == 0;
}

// Swaps what is in two files, each of which stays the file it is
static bool __ExchangeFiles(const char *p_path, const char *p_other_path)
{
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
	return exchangedata(p_path, p_other_path, 0) == 0;
#pragma clang diagnostic pop
}

bool OXTMacBackupFile(const char *p_path, const char *p_backup_path, const char p_type[4], const char p_creator[4])
{
	uint8_t t_info[32];
	if (!__IsOnHFS(p_path) || !OXTMacGetFinderInfo(p_path, t_info))
		return false;

	// (it may be an empty folder)
	remove(p_backup_path);

	int t_backup;
	t_backup = open(p_backup_path, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0666);
	if (t_backup == -1)
		return false;
	close(t_backup);

	// The new file has the flags of the old one, but not what the Finder keeps
	// after them
	memcpy(t_info, p_type, 4);
	memcpy(t_info + 4, p_creator, 4);
	memset(t_info + 16, 0, 16);

	if (!OXTMacSetFinderInfo(p_backup_path, t_info) || !__ExchangeFiles(p_path, p_backup_path))
	{
		unlink(p_backup_path);
		return false;
	}

	return true;
}

bool OXTMacUnbackupFile(const char *p_backup_path, const char *p_path)
{
	return __IsOnHFS(p_path) &&
		__ExchangeFiles(p_backup_path, p_path) &&
		unlink(p_backup_path) == 0;
}

////////////////////////////////////////////////////////////////////////////////
