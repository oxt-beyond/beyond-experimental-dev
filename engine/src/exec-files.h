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

#ifndef __MC_EXEC_FILES__
#define __MC_EXEC_FILES__

// Files, folders, processes and the registry.

#include "exec-context.h"

////////////////////////////////////////////////////////////////////////////////

void MCFilesEvalFileItemsOfDirectory(MCExecContext& ctxt, MCStringRef p_directory, bool p_files, bool p_detailed, bool p_utf8, MCStringRef& r_string);
void MCFilesEvalDiskSpace(MCExecContext& ctxt, real64_t& r_result);
void MCFilesEvalDriverNames(MCExecContext& ctxt, MCStringRef& r_string);
void MCFilesEvalDrives(MCExecContext& ctxt, MCStringRef& r_string);
void MCFilesEvalOpenFiles(MCExecContext& ctxt, MCStringRef& r_string);
void MCFilesEvalTempName(MCExecContext& ctxt, MCStringRef& r_string);
void MCFilesEvalSpecialFolderPath(MCExecContext& ctxt, MCStringRef p_folder, MCStringRef& r_path);
void MCFilesEvalLongFilePath(MCExecContext& ctxt, MCStringRef p_path, MCStringRef& r_long_path);
void MCFilesEvalShortFilePath(MCExecContext& ctxt, MCStringRef p_path, MCStringRef& r_short_path);
void MCFilesEvalOpenProcesses(MCExecContext& ctxt, MCStringRef& r_string);
void MCFilesEvalOpenProcessesIds(MCExecContext& ctxt, MCStringRef& r_string);
void MCFilesEvalProcessId(MCExecContext& ctxt, integer_t& r_pid);
void MCFilesEvalDeleteRegistry(MCExecContext& ctxt, MCStringRef p_key, bool& r_deleted);
void MCFilesEvalListRegistry(MCExecContext& ctxt, MCStringRef p_key, MCStringRef& p_list);
void MCFilesEvalQueryRegistry(MCExecContext& ctxt, MCStringRef p_key, MCValueRef& r_value);
void MCFilesEvalQueryRegistryWithType(MCExecContext& ctxt, MCStringRef p_key, MCStringRef& r_type, MCValueRef& r_value);
void MCFilesEvalSetRegistry(MCExecContext& ctxt, MCStringRef p_key, MCValueRef p_value, bool& r_set);
void MCFilesEvalSetRegistryWithType(MCExecContext& ctxt, MCStringRef p_key, MCValueRef p_value, MCStringRef p_type, bool& r_set);
void MCFilesEvalCopyResourceWithNewId(MCExecContext& ctxt, MCStringRef p_source, MCStringRef p_dest, MCStringRef p_type, MCStringRef p_name, MCStringRef p_newid, MCStringRef& r_result);
void MCFilesEvalCopyResource(MCExecContext& ctxt, MCStringRef p_source, MCStringRef p_dest, MCStringRef p_type, MCStringRef p_name, MCStringRef& r_result);
void MCFilesEvalDeleteResource(MCExecContext& ctxt, MCStringRef p_source, MCStringRef p_type, MCStringRef p_name, MCStringRef& r_result);
void MCFilesEvalGetResource(MCExecContext& ctxt, MCStringRef p_source, MCStringRef p_type, MCStringRef p_name, MCStringRef& r_result);
void MCFilesEvalGetResourcesWithType(MCExecContext& ctxt, MCStringRef p_source, MCStringRef p_type, MCStringRef& r_string);
void MCFilesEvalGetResources(MCExecContext& ctxt, MCStringRef p_source, MCStringRef& r_string);
void MCFilesEvalSetResource(MCExecContext& ctxt, MCStringRef p_source, MCStringRef p_type, MCStringRef p_id, MCStringRef p_name, MCStringRef p_flags, MCStringRef p_value, MCStringRef& r_result);
void MCFilesEvalMacSetIcon(MCExecContext& ctxt, MCStringRef p_icon_path, MCStringRef p_file_path, MCStringRef& r_result);
void MCFilesEvalAliasReference(MCExecContext& ctxt, MCStringRef p_path, MCStringRef& r_reference);

void MCFilesEvalThereIsAFile(MCExecContext& ctxt, MCStringRef p_path, bool& r_result);
void MCFilesEvalThereIsNotAFile(MCExecContext& ctxt, MCStringRef p_path, bool& r_result);
void MCFilesEvalThereIsAFolder(MCExecContext& ctxt, MCStringRef p_path, bool& r_result);
void MCFilesEvalThereIsNotAFolder(MCExecContext& ctxt, MCStringRef p_path, bool& r_result);
void MCFilesEvalThereIsAProcess(MCExecContext& ctxt, MCStringRef p_path, bool& r_result);
void MCFilesEvalThereIsNotAProcess(MCExecContext& ctxt, MCStringRef p_path, bool& r_result);

void MCFilesEvalShell(MCExecContext& ctxt, MCStringRef command, MCStringRef& r_output);

void MCFilesExecDeleteFile(MCExecContext& ctxt, MCStringRef p_target);
// OXT-Beyond: "move file|folder <path> to trash" and "show <path> in
// finder|explorer" (from HyperXTalk)
void MCFilesExecMoveToTrash(MCExecContext& ctxt, MCStringRef p_target);
void MCFilesExecRevealFile(MCExecContext& ctxt, MCStringRef p_target);

void MCFilesExecCloseFile(MCExecContext& ctxt, MCNameRef p_filename);
void MCFilesExecCloseDriver(MCExecContext& ctxt, MCNameRef p_device);
void MCFilesExecCloseProcess(MCExecContext& ctxt, MCNameRef p_process);

void MCFilesExecLaunchUrl(MCExecContext& ctxt, MCStringRef p_url);
void MCFilesExecLaunchDocument(MCExecContext& ctxt, MCStringRef p_document);
void MCFilesExecLaunchApp(MCExecContext& ctxt, MCNameRef p_app, MCStringRef p_document);

void MCFilesExecOpenFile(MCExecContext& ctxt, MCNameRef p_filename, int p_mode, intenum_t p_encoding);
void MCFilesExecOpenDriver(MCExecContext& ctxt, MCNameRef p_device, int p_mode, intenum_t p_encoding);
void MCFilesExecOpenProcess(MCExecContext& ctxt, MCNameRef p_process, int p_mode, intenum_t p_encoding);
void MCFilesExecOpenElevatedProcess(MCExecContext& ctxt, MCNameRef p_process, int p_mode, intenum_t p_encoding);
//void MCFilesExecOpenFile(MCExecContext& ctxt, MCNameRef p_filename, int p_mode, bool p_text_mode);
//void MCFilesExecOpenDriver(MCExecContext& ctxt, MCNameRef p_device, int p_mode, bool p_text_mode);
void MCFilesExecOpenProcess(MCExecContext& ctxt, MCNameRef p_process, int p_mode, bool p_text_mode);
void MCFilesExecOpenElevatedProcess(MCExecContext& ctxt, MCNameRef p_process, int p_mode, bool p_text_mode);

void MCFilesExecRename(MCExecContext& ctxt, MCStringRef from, MCStringRef to);

void MCFilesExecReadFromStdinFor(MCExecContext& ctxt, uint4 p_count, int p_unit_type, double p_max_wait, int p_time_units);
void MCFilesExecReadFromStdinUntil(MCExecContext& ctxt, MCStringRef p_sentinel, double p_max_wait, int p_time_units);
void MCFilesExecReadFromFileOrDriverFor(MCExecContext& ctxt, bool p_driver, MCNameRef p_file, uint4 p_count, int p_unit_type, double p_max_wait, int p_time_units);
void MCFilesExecReadFromFileOrDriverUntil(MCExecContext& ctxt, bool p_driver, MCNameRef p_file, MCStringRef p_sentinel, double p_max_wait, int p_time_units);
void MCFilesExecReadFromFileOrDriverAtFor(MCExecContext& ctxt, bool p_driver, MCNameRef p_file, int64_t p_at, uint4 p_count, int p_unit_type, double p_max_wait, int p_time_units);
void MCFilesExecReadFromFileOrDriverAtUntil(MCExecContext& ctxt, bool p_driver, MCNameRef p_file, int64_t p_at, MCStringRef p_sentinel, double p_max_wait, int p_time_units);
void MCFilesExecReadFromFileOrDriverAtEndFor(MCExecContext& ctxt, bool p_driver, MCNameRef p_file, int64_t p_at, uint4 p_count, int p_unit_type, double p_max_wait, int p_time_units);
void MCFilesExecReadFromFileOrDriverAtEndUntil(MCExecContext& ctxt, bool p_driver, MCNameRef p_file, int64_t p_at, MCStringRef p_sentinel, double p_max_wait, int p_time_units);
void MCFilesExecReadFromProcessFor(MCExecContext& ctxt, MCNameRef p_process, uint4 p_count, int p_unit_type, double p_max_wait, int p_time_units);
void MCFilesExecReadFromProcessUntil(MCExecContext& ctxt, MCNameRef p_process, MCStringRef p_sentinel, double p_max_wait, int p_time_units);

void MCFilesExecWriteToStdout(MCExecContext& ctxt, MCStringRef p_data, int p_unit_type);
void MCFilesExecWriteToStderr(MCExecContext& ctxt, MCStringRef p_data, int p_unit_type);
void MCFilesExecWriteToFileOrDriver(MCExecContext& ctxt, MCNameRef p_file, MCStringRef p_data, int p_unit_type);
void MCFilesExecWriteToFileOrDriverAt(MCExecContext& ctxt, MCNameRef p_file, MCStringRef p_data, int p_unit_type, int64_t p_at);
void MCFilesExecWriteToFileOrDriverAtEnd(MCExecContext& ctxt, MCNameRef p_file, MCStringRef p_data, int p_unit_type);
void MCFilesExecWriteToProcess(MCExecContext& ctxt, MCNameRef p_process, MCStringRef p_data, int p_unit_type);

void MCFilesExecSeekToEofInFile(MCExecContext& ctxt, MCNameRef p_file);
void MCFilesExecSeekAbsoluteInFile(MCExecContext& ctxt, int64_t p_to, MCNameRef p_file);
void MCFilesExecSeekRelativeInFile(MCExecContext& ctxt, int64_t p_by, MCNameRef p_file);

void MCFilesExecReadFromFileOrDriverAtEndForLegacy(MCExecContext& ctxt, bool p_driver, MCNameRef p_file, intenum_t p_eof, uint4 p_count, int p_unit_type, double p_max_wait, int p_time_units);
void MCFilesExecReadFromFileOrDriverAtEndUntilLegacy(MCExecContext& ctxt, bool p_driver, MCNameRef p_file, intenum_t p_eof, MCStringRef p_sentinel, double p_max_wait, int p_time_units);
void MCFilesExecSeekToEofInFileLegacy(MCExecContext& ctxt, intenum_t p_eof);
void MCFilesExecWriteToFileOrDriverAtEndLegacy(MCExecContext& ctxt, MCNameRef p_file, MCStringRef p_data, int p_unit_type, intenum_t p_eof);

void MCFilesExecCreateFolder(MCExecContext& ctxt, MCStringRef p_filename);
void MCFilesExecCreateAlias(MCExecContext& ctxt, MCStringRef p_target_filename, MCStringRef p_alias_filename);

void MCFilesExecKillProcess(MCExecContext& ctxt, MCStringRef p_process, MCStringRef p_signal);

void MCFilesInitialize(void);
void MCFilesFinalize(void);
// Closes the files that scripts left open
void MCFilesCloseAll(void);

void MCFilesGetUMask(MCExecContext& ctxt, uinteger_t& r_value);
void MCFilesSetUMask(MCExecContext& ctxt, uinteger_t p_value);
void MCFilesGetFileType(MCExecContext& ctxt, MCStringRef& r_value);
void MCFilesSetFileType(MCExecContext& ctxt, MCStringRef p_value);

void MCFilesGetSerialControlString(MCExecContext& ctxt, MCStringRef& r_value);
void MCFilesSetSerialControlString(MCExecContext& ctxt, MCStringRef p_value);
void MCFilesGetHideConsoleWindows(MCExecContext& ctxt, bool& r_value);
void MCFilesSetHideConsoleWindows(MCExecContext& ctxt, bool p_value);
void MCFilesGetCloseEndedProcesses(MCExecContext& ctxt, bool& r_value);
void MCFilesSetCloseEndedProcesses(MCExecContext& ctxt, bool p_value);
extern MCExecEnumTypeInfo *kMCFilesTextLineEndingsTypeInfo;
void MCFilesGetTextLineEndings(MCExecContext& ctxt, intenum_t& r_value);
void MCFilesSetTextLineEndings(MCExecContext& ctxt, intenum_t p_value);
MCStringLineEndingStyle MCFilesTextLineEndingStyle(void);

void MCFilesGetShellCommand(MCExecContext& ctxt, MCStringRef& r_value);
void MCFilesSetShellCommand(MCExecContext& ctxt, MCStringRef p_value);
void MCFilesGetCurrentFolder(MCExecContext& ctxt, MCStringRef& r_value);
void MCFilesSetCurrentFolder(MCExecContext& ctxt, MCStringRef p_value);
void MCFilesGetEngineFolder(MCExecContext& ctxt, MCStringRef& r_value);
void MCFilesGetHomeFolder(MCExecContext& ctxt, MCStringRef& r_value);
void MCFilesGetDocumentsFolder(MCExecContext& ctxt, MCStringRef& r_value);
void MCFilesGetDesktopFolder(MCExecContext& ctxt, MCStringRef& r_value);
void MCFilesGetTemporaryFolder(MCExecContext& ctxt, MCStringRef& r_value);

void MCFilesGetFiles(MCExecContext& ctxt, MCStringRef& r_value);
void MCFilesGetDetailedFiles(MCExecContext& ctxt, MCStringRef& r_value);
void MCFilesGetFolders(MCExecContext& ctxt, MCStringRef& r_value);
void MCFilesGetDetailedFolders(MCExecContext& ctxt, MCStringRef& r_value);

////////////////////////////////////////////////////////////////////////////////

#endif // __MC_EXEC_FILES__
