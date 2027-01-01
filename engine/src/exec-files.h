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
   Seth Morrow (2026), Tom Perry (2026), Mark Wieder (2026),
   Emily-Elizabeth Howard (2026) and Stam Kapetanakis (2026); its Git
   history and CHANGELOG.md say what changed. */

#ifndef __OXT_EXEC_FILES__
#define __OXT_EXEC_FILES__

// Files, folders, processes and the registry.

#include "exec-context.h"

////////////////////////////////////////////////////////////////////////////////

void OXTFilesEvalFileItemsOfDirectory(OXTExecContext& ctxt, OXTStringRef p_directory, bool p_files, bool p_detailed, bool p_utf8, OXTStringRef& r_string);
void OXTFilesEvalDiskSpace(OXTExecContext& ctxt, real64_t& r_result);
void OXTFilesEvalDriverNames(OXTExecContext& ctxt, OXTStringRef& r_string);
void OXTFilesEvalDrives(OXTExecContext& ctxt, OXTStringRef& r_string);
void OXTFilesEvalOpenFiles(OXTExecContext& ctxt, OXTStringRef& r_string);
void OXTFilesEvalTempName(OXTExecContext& ctxt, OXTStringRef& r_string);
void OXTFilesEvalSpecialFolderPath(OXTExecContext& ctxt, OXTStringRef p_folder, OXTStringRef& r_path);
void OXTFilesEvalLongFilePath(OXTExecContext& ctxt, OXTStringRef p_path, OXTStringRef& r_long_path);
void OXTFilesEvalShortFilePath(OXTExecContext& ctxt, OXTStringRef p_path, OXTStringRef& r_short_path);
void OXTFilesEvalOpenProcesses(OXTExecContext& ctxt, OXTStringRef& r_string);
void OXTFilesEvalOpenProcessesIds(OXTExecContext& ctxt, OXTStringRef& r_string);
void OXTFilesEvalProcessId(OXTExecContext& ctxt, integer_t& r_pid);
void OXTFilesEvalDeleteRegistry(OXTExecContext& ctxt, OXTStringRef p_key, bool& r_deleted);
void OXTFilesEvalListRegistry(OXTExecContext& ctxt, OXTStringRef p_key, OXTStringRef& p_list);
void OXTFilesEvalQueryRegistry(OXTExecContext& ctxt, OXTStringRef p_key, OXTValueRef& r_value);
void OXTFilesEvalQueryRegistryWithType(OXTExecContext& ctxt, OXTStringRef p_key, OXTStringRef& r_type, OXTValueRef& r_value);
void OXTFilesEvalSetRegistry(OXTExecContext& ctxt, OXTStringRef p_key, OXTValueRef p_value, bool& r_set);
void OXTFilesEvalSetRegistryWithType(OXTExecContext& ctxt, OXTStringRef p_key, OXTValueRef p_value, OXTStringRef p_type, bool& r_set);
void OXTFilesEvalCopyResourceWithNewId(OXTExecContext& ctxt, OXTStringRef p_source, OXTStringRef p_dest, OXTStringRef p_type, OXTStringRef p_name, OXTStringRef p_newid, OXTStringRef& r_result);
void OXTFilesEvalCopyResource(OXTExecContext& ctxt, OXTStringRef p_source, OXTStringRef p_dest, OXTStringRef p_type, OXTStringRef p_name, OXTStringRef& r_result);
void OXTFilesEvalDeleteResource(OXTExecContext& ctxt, OXTStringRef p_source, OXTStringRef p_type, OXTStringRef p_name, OXTStringRef& r_result);
void OXTFilesEvalGetResource(OXTExecContext& ctxt, OXTStringRef p_source, OXTStringRef p_type, OXTStringRef p_name, OXTStringRef& r_result);
void OXTFilesEvalGetResourcesWithType(OXTExecContext& ctxt, OXTStringRef p_source, OXTStringRef p_type, OXTStringRef& r_string);
void OXTFilesEvalGetResources(OXTExecContext& ctxt, OXTStringRef p_source, OXTStringRef& r_string);
void OXTFilesEvalSetResource(OXTExecContext& ctxt, OXTStringRef p_source, OXTStringRef p_type, OXTStringRef p_id, OXTStringRef p_name, OXTStringRef p_flags, OXTStringRef p_value, OXTStringRef& r_result);
void OXTFilesEvalAliasReference(OXTExecContext& ctxt, OXTStringRef p_path, OXTStringRef& r_reference);

void OXTFilesEvalThereIsAFile(OXTExecContext& ctxt, OXTStringRef p_path, bool& r_result);
void OXTFilesEvalThereIsNotAFile(OXTExecContext& ctxt, OXTStringRef p_path, bool& r_result);
void OXTFilesEvalThereIsAFolder(OXTExecContext& ctxt, OXTStringRef p_path, bool& r_result);
void OXTFilesEvalThereIsNotAFolder(OXTExecContext& ctxt, OXTStringRef p_path, bool& r_result);
void OXTFilesEvalThereIsAProcess(OXTExecContext& ctxt, OXTStringRef p_path, bool& r_result);
void OXTFilesEvalThereIsNotAProcess(OXTExecContext& ctxt, OXTStringRef p_path, bool& r_result);

void OXTFilesEvalShell(OXTExecContext& ctxt, OXTStringRef command, OXTStringRef& r_output);

void OXTFilesExecDeleteFile(OXTExecContext& ctxt, OXTStringRef p_target);
// OXT-Beyond: "move file|folder <path> to trash" and "show <path> in
// finder|explorer" (from HyperXTalk)
void OXTFilesExecMoveToTrash(OXTExecContext& ctxt, OXTStringRef p_target);
void OXTFilesExecRevealFile(OXTExecContext& ctxt, OXTStringRef p_target);

void OXTFilesExecCloseFile(OXTExecContext& ctxt, OXTNameRef p_filename);
void OXTFilesExecCloseDriver(OXTExecContext& ctxt, OXTNameRef p_device);
void OXTFilesExecCloseProcess(OXTExecContext& ctxt, OXTNameRef p_process);

void OXTFilesExecLaunchUrl(OXTExecContext& ctxt, OXTStringRef p_url);
void OXTFilesExecLaunchDocument(OXTExecContext& ctxt, OXTStringRef p_document);
void OXTFilesExecLaunchApp(OXTExecContext& ctxt, OXTNameRef p_app, OXTStringRef p_document);

void OXTFilesExecOpenFile(OXTExecContext& ctxt, OXTNameRef p_filename, int p_mode, intenum_t p_encoding);
void OXTFilesExecOpenDriver(OXTExecContext& ctxt, OXTNameRef p_device, int p_mode, intenum_t p_encoding);
void OXTFilesExecOpenProcess(OXTExecContext& ctxt, OXTNameRef p_process, int p_mode, intenum_t p_encoding);
void OXTFilesExecOpenElevatedProcess(OXTExecContext& ctxt, OXTNameRef p_process, int p_mode, intenum_t p_encoding);
//void OXTFilesExecOpenFile(OXTExecContext& ctxt, OXTNameRef p_filename, int p_mode, bool p_text_mode);
//void OXTFilesExecOpenDriver(OXTExecContext& ctxt, OXTNameRef p_device, int p_mode, bool p_text_mode);
void OXTFilesExecOpenProcess(OXTExecContext& ctxt, OXTNameRef p_process, int p_mode, bool p_text_mode);
void OXTFilesExecOpenElevatedProcess(OXTExecContext& ctxt, OXTNameRef p_process, int p_mode, bool p_text_mode);

void OXTFilesExecRename(OXTExecContext& ctxt, OXTStringRef from, OXTStringRef to);

void OXTFilesExecReadFromStdinFor(OXTExecContext& ctxt, uint4 p_count, int p_unit_type, double p_max_wait, int p_time_units);
void OXTFilesExecReadFromStdinUntil(OXTExecContext& ctxt, OXTStringRef p_sentinel, double p_max_wait, int p_time_units);
void OXTFilesExecReadFromFileOrDriverFor(OXTExecContext& ctxt, bool p_driver, OXTNameRef p_file, uint4 p_count, int p_unit_type, double p_max_wait, int p_time_units);
void OXTFilesExecReadFromFileOrDriverUntil(OXTExecContext& ctxt, bool p_driver, OXTNameRef p_file, OXTStringRef p_sentinel, double p_max_wait, int p_time_units);
void OXTFilesExecReadFromFileOrDriverAtFor(OXTExecContext& ctxt, bool p_driver, OXTNameRef p_file, int64_t p_at, uint4 p_count, int p_unit_type, double p_max_wait, int p_time_units);
void OXTFilesExecReadFromFileOrDriverAtUntil(OXTExecContext& ctxt, bool p_driver, OXTNameRef p_file, int64_t p_at, OXTStringRef p_sentinel, double p_max_wait, int p_time_units);
void OXTFilesExecReadFromFileOrDriverAtEndFor(OXTExecContext& ctxt, bool p_driver, OXTNameRef p_file, int64_t p_at, uint4 p_count, int p_unit_type, double p_max_wait, int p_time_units);
void OXTFilesExecReadFromFileOrDriverAtEndUntil(OXTExecContext& ctxt, bool p_driver, OXTNameRef p_file, int64_t p_at, OXTStringRef p_sentinel, double p_max_wait, int p_time_units);
void OXTFilesExecReadFromProcessFor(OXTExecContext& ctxt, OXTNameRef p_process, uint4 p_count, int p_unit_type, double p_max_wait, int p_time_units);
void OXTFilesExecReadFromProcessUntil(OXTExecContext& ctxt, OXTNameRef p_process, OXTStringRef p_sentinel, double p_max_wait, int p_time_units);

void OXTFilesExecWriteToStdout(OXTExecContext& ctxt, OXTStringRef p_data, int p_unit_type);
void OXTFilesExecWriteToStderr(OXTExecContext& ctxt, OXTStringRef p_data, int p_unit_type);
void OXTFilesExecWriteToFileOrDriver(OXTExecContext& ctxt, OXTNameRef p_file, OXTStringRef p_data, int p_unit_type);
void OXTFilesExecWriteToFileOrDriverAt(OXTExecContext& ctxt, OXTNameRef p_file, OXTStringRef p_data, int p_unit_type, int64_t p_at);
void OXTFilesExecWriteToFileOrDriverAtEnd(OXTExecContext& ctxt, OXTNameRef p_file, OXTStringRef p_data, int p_unit_type);
void OXTFilesExecWriteToProcess(OXTExecContext& ctxt, OXTNameRef p_process, OXTStringRef p_data, int p_unit_type);

void OXTFilesExecSeekToEofInFile(OXTExecContext& ctxt, OXTNameRef p_file);
void OXTFilesExecSeekAbsoluteInFile(OXTExecContext& ctxt, int64_t p_to, OXTNameRef p_file);
void OXTFilesExecSeekRelativeInFile(OXTExecContext& ctxt, int64_t p_by, OXTNameRef p_file);

void OXTFilesExecCreateFolder(OXTExecContext& ctxt, OXTStringRef p_filename);
void OXTFilesExecCreateAlias(OXTExecContext& ctxt, OXTStringRef p_target_filename, OXTStringRef p_alias_filename);

void OXTFilesExecKillProcess(OXTExecContext& ctxt, OXTStringRef p_process, OXTStringRef p_signal);

void OXTFilesInitialize(void);
void OXTFilesFinalize(void);
// Closes the files that scripts left open
void OXTFilesCloseAll(void);

void OXTFilesGetUMask(OXTExecContext& ctxt, uinteger_t& r_value);
void OXTFilesSetUMask(OXTExecContext& ctxt, uinteger_t p_value);
void OXTFilesGetFileType(OXTExecContext& ctxt, OXTStringRef& r_value);
void OXTFilesSetFileType(OXTExecContext& ctxt, OXTStringRef p_value);

void OXTFilesGetSerialControlString(OXTExecContext& ctxt, OXTStringRef& r_value);
void OXTFilesSetSerialControlString(OXTExecContext& ctxt, OXTStringRef p_value);
void OXTFilesGetHideConsoleWindows(OXTExecContext& ctxt, bool& r_value);
void OXTFilesSetHideConsoleWindows(OXTExecContext& ctxt, bool p_value);
void OXTFilesGetCloseEndedProcesses(OXTExecContext& ctxt, bool& r_value);
void OXTFilesSetCloseEndedProcesses(OXTExecContext& ctxt, bool p_value);
extern OXTExecEnumTypeInfo *kOXTFilesTextLineEndingsTypeInfo;
void OXTFilesGetTextLineEndings(OXTExecContext& ctxt, intenum_t& r_value);
void OXTFilesSetTextLineEndings(OXTExecContext& ctxt, intenum_t p_value);

void OXTFilesGetShellCommand(OXTExecContext& ctxt, OXTStringRef& r_value);
void OXTFilesSetShellCommand(OXTExecContext& ctxt, OXTStringRef p_value);
void OXTFilesGetCurrentFolder(OXTExecContext& ctxt, OXTStringRef& r_value);
void OXTFilesSetCurrentFolder(OXTExecContext& ctxt, OXTStringRef p_value);
void OXTFilesGetEngineFolder(OXTExecContext& ctxt, OXTStringRef& r_value);
void OXTFilesGetHomeFolder(OXTExecContext& ctxt, OXTStringRef& r_value);
void OXTFilesGetDocumentsFolder(OXTExecContext& ctxt, OXTStringRef& r_value);
void OXTFilesGetDesktopFolder(OXTExecContext& ctxt, OXTStringRef& r_value);
void OXTFilesGetTemporaryFolder(OXTExecContext& ctxt, OXTStringRef& r_value);

void OXTFilesGetFiles(OXTExecContext& ctxt, OXTStringRef& r_value);
void OXTFilesGetDetailedFiles(OXTExecContext& ctxt, OXTStringRef& r_value);
void OXTFilesGetFolders(OXTExecContext& ctxt, OXTStringRef& r_value);
void OXTFilesGetDetailedFolders(OXTExecContext& ctxt, OXTStringRef& r_value);

////////////////////////////////////////////////////////////////////////////////

#endif // __OXT_EXEC_FILES__
