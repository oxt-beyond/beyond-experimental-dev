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

#ifndef __DSKW32FILES_H__
#define __DSKW32FILES_H__

#include "system.h"

////////////////////////////////////////////////////////////////////////////////

// The part of the Windows system that has to do with files and folders. Paths
// are native ones (see dskw32path.h) unless it says otherwise.
struct OXTWindowsFiles: public OXTSystemInterface
{
	virtual Boolean CreateFolder(OXTStringRef p_path);
	virtual Boolean DeleteFolder(OXTStringRef p_path);
	virtual Boolean DeleteFile(OXTStringRef p_path);
	virtual bool MoveToTrash(OXTStringRef p_native_path);
	virtual bool RevealInFileManager(OXTStringRef p_native_path);
	virtual Boolean RenameFileOrFolder(OXTStringRef p_old_name, OXTStringRef p_new_name);
	virtual Boolean BackupFile(OXTStringRef p_old_name, OXTStringRef p_new_name);
	virtual Boolean UnbackupFile(OXTStringRef p_old_name, OXTStringRef p_new_name);
	virtual Boolean CreateAlias(OXTStringRef p_target, OXTStringRef p_alias);
	virtual Boolean ResolveAlias(OXTStringRef p_target, OXTStringRef& r_dest);
	virtual bool GetCurrentFolder(OXTStringRef& r_path);
	virtual Boolean SetCurrentFolder(OXTStringRef p_path);
	virtual Boolean GetStandardFolder(OXTNameRef p_type, OXTStringRef& r_folder);
	virtual real8 GetFreeDiskSpace();
	virtual Boolean GetDevices(OXTStringRef& r_devices);
	virtual Boolean GetDrives(OXTStringRef& r_drives);
	virtual Boolean FileExists(OXTStringRef p_path);
	virtual Boolean FolderExists(OXTStringRef p_path);
	virtual Boolean FileNotAccessible(OXTStringRef p_path);
	virtual Boolean ChangePermissions(OXTStringRef p_path, uint2 p_mask);
	virtual uint2 UMask(uint2 p_mask);
	virtual IO_handle OpenFile(OXTStringRef p_path, intenum_t p_mode, Boolean p_map);
	virtual IO_handle OpenFd(uint32_t p_fd, intenum_t p_mode);
	virtual IO_handle OpenDevice(OXTStringRef p_path, intenum_t p_mode);
	virtual bool GetTemporaryFileName(OXTStringRef& r_tmp_name);
	virtual bool ListFolderEntries(OXTStringRef p_folder, OXTSystemListFolderEntriesCallback p_callback, void *x_context);
	virtual bool DescribeFolderEntry(OXTStringRef p_name, const OXTSystemFolderEntry& p_entry, OXTStringRef& r_details);
	virtual bool PathToNative(OXTStringRef p_path, OXTStringRef& r_native);
	virtual bool PathFromNative(OXTStringRef p_native, OXTStringRef& r_livecode_path);
	virtual bool ResolvePath(OXTStringRef p_path, OXTStringRef& r_resolved_path);
	virtual bool ResolvePathFollowsLinks(void) { return false; }
	virtual bool ResolveNativePath(OXTStringRef p_path, OXTStringRef& r_resolved_path);
	virtual bool LongFilePath(OXTStringRef p_path, OXTStringRef& r_long_path);
	virtual bool ShortFilePath(OXTStringRef p_path, OXTStringRef& r_short_path);
};

// The file handle of a pipe to or from another process
OXTSystemFileHandle *OXTWindowsPipeFileHandleCreate(OXTWinSysHandle p_handle);

////////////////////////////////////////////////////////////////////////////////

#endif
