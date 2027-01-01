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

#ifndef __DSKMACFILES_H__
#define __DSKMACFILES_H__

#include <stddef.h>
#include <stdint.h>
#include <sys/param.h>

#include <CoreFoundation/CoreFoundation.h>

////////////////////////////////////////////////////////////////////////////////

// The calls for files and folders that dskmac.cpp makes in place of those of
// Carbon, which Apple has said for years not to use.
//
// Each gives what Carbon's gave, or says that it can't, and then dskmac.cpp
// still asks Carbon. Nothing of the engine is used here, so that its C++ tests
// can compare the two on a Mac (test/test_mac_files.cpp). Paths are whole
// ones, in UTF-8.

////////////////////////////////////////////////////////////////////////////////

// Lists

struct OXTMacFolderEntry
{
	const char *name;
	bool is_folder;
	uint64_t data_size;
	uint64_t resource_size;
	// In seconds since 1970; backup_time is 0 when there was none
	double creation_time;
	double modification_time;
	double access_time;
	double backup_time;
	uint32_t user_id;
	uint32_t group_id;
	// (with the bits for the kind of file)
	uint32_t mode;
	// The four characters each, as they are in the file's Finder info
	char creator[4];
	char type[4];
};

typedef void (*OXTMacFolderEntryCallback)(void *context, const OXTMacFolderEntry& entry);

// Whether the folder is on a volume whose files have all that Carbon tells of
// themselves (APFS or HFS+). On another one some is in files beside them
// ("._name"), which Carbon puts together and leaves out of a list.
bool OXTMacFolderHasNativeEntries(const char *p_folder);

// Calls p_callback for each file and folder, in the order Carbon has them.
// False when the folder can't be read, before the first of them.
bool OXTMacListFolder(const char *p_folder, OXTMacFolderEntryCallback p_callback, void *p_context);

////////////////////////////////////////////////////////////////////////////////

// Volumes

// The bytes free to the user on the volume of the current folder, or 0
double OXTMacGetFreeSpace(void);

typedef void (*OXTMacVolumeCallback)(void *context, CFStringRef name);

// Calls p_callback with the name of each volume, those the Finder does not
// show too, in the order Carbon has them
bool OXTMacListVolumes(OXTMacVolumeCallback p_callback, void *p_context);

////////////////////////////////////////////////////////////////////////////////

// Folders that have a place of their own

// The path of the folder that Carbon's Folder Manager has for the type, in the
// user's domain or in none (kOnAppropriateDisk). False when it is not known
// here, or is not there, or the app has folders of its own (in a sandbox).
bool OXTMacFindFolder(uint32_t p_type, bool p_in_user_domain, char r_path[PATH_MAX]);

////////////////////////////////////////////////////////////////////////////////

// Finder info

// The 32 bytes with the type, the creator and the flags of a file. All are 0
// when it has none.
bool OXTMacGetFinderInfo(const char *p_path, uint8_t r_info[32]);
bool OXTMacSetFinderInfo(const char *p_path, const uint8_t p_info[32]);

////////////////////////////////////////////////////////////////////////////////

// Resource forks

// Opens the resource fork of a file, to read it, or to write it from its start,
// and then it is made when there is none. -1 when it can't be opened.
int OXTMacOpenResourceFork(const char *p_path, bool p_to_write);
bool OXTMacHasResourceFork(const char *p_path);

// read and write, but for all there is and all that is given
bool OXTMacReadFully(int p_file, void *p_buffer, size_t p_size, size_t& r_read);
bool OXTMacWriteFully(int p_file, const void *p_buffer, size_t p_size);

////////////////////////////////////////////////////////////////////////////////

// Aliases

// Makes an alias file such as the Finder makes, which keeps finding its file
// once that has another name or is in another folder of the volume. (What
// Carbon made found it on HFS+, but not on APFS.) It has no copy of the icon,
// which macOS takes from what it is for. The new file must not be there yet.
bool OXTMacCreateAlias(const char *p_target, const char *p_alias);

// The path of what an alias file is for, of either kind. False when the file is
// no alias, or when what it is for is not found. A disk or a server that is not
// there is connected on the way, and macOS may ask the user for a password.
// Neither happens when p_silently is true.
bool OXTMacResolveAlias(const char *p_alias, char r_path[PATH_MAX], bool p_silently = false);

////////////////////////////////////////////////////////////////////////////////

// The copy that a save keeps of the file it replaces

// Puts what is in the file in a new one at p_backup_path (in place of one that
// is there), of the type and creator given, and leaves the file itself, with
// all else that the Finder knows of it, for the save to write to. Only HFS+
// can: on another volume nothing is done, the answer is false, and the file is
// to be renamed.
bool OXTMacBackupFile(const char *p_path, const char *p_backup_path, const char p_type[4], const char p_creator[4]);

// Puts back what OXTMacBackupFile took, and deletes the copy. False when it
// can't, and the copy is to be renamed.
bool OXTMacUnbackupFile(const char *p_backup_path, const char *p_path);

////////////////////////////////////////////////////////////////////////////////

#endif
