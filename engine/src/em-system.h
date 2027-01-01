/*                                                                     -*-c++-*-

Copyright (C) 2003-2015 LiveCode Ltd.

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

#ifndef __OXT_EMSCRIPTEN_SYSTEM_H__
#define __OXT_EMSCRIPTEN_SYSTEM_H__

#include <foundation.h>

#include "globdefs.h"
#include "sysdefs.h"
#include "system.h"

/* ================================================================
 * System abstraction layer
 * ================================================================ */

class OXTEmscriptenSystem: public OXTSystemInterface
{
public:
	OXTEmscriptenSystem(void);
	virtual ~OXTEmscriptenSystem(void);

	virtual OXTServiceInterface *QueryService(OXTServiceType type);

	/* ---------- Start up and tear down */
	virtual bool Initialize(void);
	virtual void Finalize(void);

	/* ---------- System error handling */
	virtual uint32_t GetSystemError(void);
	virtual int GetErrno(void);
	virtual void SetErrno(int p_errno);

	/* ---------- Debugging */
	virtual void Debug(OXTStringRef p_string);

	/* ---------- Date & time */
	virtual real64_t GetCurrentTime(void);

	/* ---------- System information */
	virtual bool GetVersion(OXTStringRef & r_string);
	virtual bool GetMachine(OXTStringRef & r_string);
	virtual bool GetAddress(OXTStringRef & r_address);

	/* ---------- Engine process information */
	virtual uint32_t GetProcessId(void);

	/* ---------- Scheduling */
	virtual void Alarm(real64_t p_when);
	virtual void Sleep(real64_t p_when);

	/* ---------- Environment variables */
	virtual void SetEnv(OXTStringRef p_name, OXTStringRef p_value);
	virtual bool GetEnv(OXTStringRef p_name, OXTStringRef & r_value);

	/* ---------- Filesystem interface */
	virtual Boolean CreateFolder(OXTStringRef p_path);
	virtual Boolean DeleteFolder(OXTStringRef p_path);

	virtual Boolean DeleteFile(OXTStringRef p_path);

	virtual Boolean RenameFileOrFolder(OXTStringRef p_old_name,
	                                OXTStringRef p_new_name);

	virtual Boolean BackupFile(OXTStringRef p_old_name, OXTStringRef p_new_name);
	virtual Boolean UnbackupFile(OXTStringRef p_old_name, OXTStringRef p_new_name);

	virtual Boolean CreateAlias(OXTStringRef p_target, OXTStringRef p_alias);
	virtual Boolean ResolveAlias(OXTStringRef p_target, OXTStringRef & r_dest);

	virtual bool GetCurrentFolder(OXTStringRef & r_path);
	virtual Boolean SetCurrentFolder(OXTStringRef p_path);
	virtual bool ListFolderEntries(OXTStringRef p_folder,
	                               OXTSystemListFolderEntriesCallback p_callback,
	                               void *x_context);
	virtual Boolean GetStandardFolder(OXTNameRef p_type, OXTStringRef & r_folder);

	virtual real64_t GetFreeDiskSpace();

	virtual Boolean GetDevices(OXTStringRef & r_devices);
	virtual Boolean GetDrives(OXTStringRef & r_drives);

	virtual Boolean FileExists(OXTStringRef p_path);
	virtual Boolean FolderExists(OXTStringRef p_path);
	virtual Boolean FileNotAccessible(OXTStringRef p_path);

	virtual Boolean ChangePermissions(OXTStringRef p_path, uint16_t p_mask);
	virtual uint16_t UMask(uint16_t p_mask);

	virtual IO_handle OpenFile(OXTStringRef p_path,
	                           intenum_t p_mode,
	                           Boolean p_map);
	virtual IO_handle OpenFd(uint32_t p_fd, intenum_t p_mode);
	virtual IO_handle OpenDevice(OXTStringRef p_path, intenum_t p_mode);

	virtual bool GetTemporaryFileName(OXTStringRef & r_tmp_name);

	virtual bool PathToNative(OXTStringRef p_path, OXTStringRef & r_path);
	virtual bool PathFromNative(OXTStringRef p_native, OXTStringRef & r_path);
	virtual bool ResolvePath(OXTStringRef p_path, OXTStringRef & r_resolved_path);

	virtual bool LongFilePath(OXTStringRef p_path, OXTStringRef & r_long_path);
	virtual bool ShortFilePath(OXTStringRef p_path, OXTStringRef & r_short_path);

	/* ---------- Text codecs */
	virtual uint32_t TextConvert(const void *p_string,
	                             uint32_t p_string_length,
	                             void *r_buffer,
	                             uint32_t p_buffer_length,
	                             uint32_t p_from_charset,
	                             uint32_t p_to_charset);
	virtual bool TextConvertToUnicode(uint32_t p_input_encoding,
	                                  const void *p_input,
	                                  uint32_t p_input_length,
	                                  void *p_output,
	                                  uint32_t & p_output_length,
	                                  uint32_t & r_used);

	/* ---------- Subprocesses */
	virtual bool Shell(OXTStringRef p_filename,
	                   OXTDataRef & r_data,
	                   int & r_retcode);

	virtual void CheckProcesses(void);
	virtual bool StartProcess(OXTNameRef p_name,
	                          OXTStringRef p_doc,
	                          intenum_t p_mode,
	                          Boolean p_elevated);
	virtual void CloseProcess(uint16_t p_index);
	virtual void Kill(int32_t p_pid, int32_t p_signal);
	virtual void KillAll(void);
	virtual Boolean Poll(real64_t p_delay, int p_fd);

	virtual Boolean IsInteractiveConsole(int p_fd);

	/* ---------- Miscellanous */
	virtual void LaunchDocument(OXTStringRef p_document);
	virtual void LaunchUrl(OXTStringRef p_document);

	virtual void DoAlternateLanguage(OXTStringRef p_script,
	                                 OXTStringRef p_language);
	virtual bool AlternateLanguages(OXTListRef & r_list);

	virtual bool GetDNSservers(OXTListRef & r_list);
    
    virtual void ShowMessageDialog(OXTStringRef title,
                                   OXTStringRef message);
};

#endif /* ! __OXT_EMSCRIPTEN_SYSTEM_H__ */
