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
   Seth Morrow (2026), Tom Perry (2026) and Emily-Elizabeth Howard (2026);
   its Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"
#include "mode.h"

#include "globals.h"
#include "startup.h"
#include "processtable.h"
#include "osspec.h"
#if defined(_MACOSX)
#endif

#include "securemode.h"
#include "engine-host.h"
#include "exec.h"
#include "files-settings.h"
#include "util.h"
#include "uidc.h"
#include "oxterror.h"
#include "nomemory.h"
#include "textwriter.h"

////////////////////////////////////////////////////////////////////////////////

// The files that scripts have open, in the order of the openFiles. A new one is
// the last, those after one that closes move up, and a name is here only once.
// The thread that runs scripts is the only one that uses them.
static Streamnode *s_open_files;
static uindex_t s_open_file_count;

void OXTFilesInitialize(void)
{
	OXTFilesInitializeSettings();
	OXTprocesses.SetHost(OXTEngineGetHost());
	s_open_files = nil;
	s_open_file_count = 0;
}

void OXTFilesFinalize(void)
{
	OXTFilesFinalizeSettings();
}

////////////////////////////////////////////////////////////////////////////////

static bool find_open_file(OXTNameRef p_name, uindex_t& r_index)
{
	for (uindex_t i = s_open_file_count; i > 0; i--)
		if (OXTNameIsEqualTo(p_name, s_open_files[i - 1] . name, kOXTStringOptionCompareExact))
		{
			r_index = i - 1;
			return true;
		}
	return false;
}

// The streams are the caller's still when there is no memory left
static bool add_open_file(OXTNameRef p_name, Open_mode p_mode, Encoding_type p_encoding, IO_handle p_ihandle, IO_handle p_ohandle)
{
	Streamnode *t_files = new (nothrow) Streamnode[s_open_file_count + 1];
	if (t_files == nil)
		return false;

	for (uindex_t i = 0; i < s_open_file_count; i++)
		t_files[i] = s_open_files[i];
	delete[] s_open_files;
	s_open_files = t_files;

	Streamnode& t_file = s_open_files[s_open_file_count++];
	t_file = Streamnode();
	t_file . name = OXTValueRetain(p_name);
	t_file . mode = p_mode;
	t_file . encoding = p_encoding;
	t_file . ihandle = p_ihandle;
	t_file . ohandle = p_ohandle;
	return true;
}

// False when no file of that name is open. r_all_written is false when the last
// of what was written to it could not be (OXTS_endwriting)
static bool close_open_file(OXTNameRef p_name, bool *r_all_written = nil)
{
	uindex_t t_index;
	if (!find_open_file(p_name, t_index))
		return false;

	Streamnode t_file = s_open_files[t_index];
	if (r_all_written != nil)
		*r_all_written = t_file . ohandle == NULL ||
			OXTS_endwriting(t_file . ohandle) == IO_NORMAL;
	// (a file that is open for both has one stream for them)
	OXTS_close(t_file . ihandle != NULL ? t_file . ihandle : t_file . ohandle);
	OXTValueRelease(t_file . name);

	s_open_file_count--;
	for (uindex_t i = t_index; i < s_open_file_count; i++)
		s_open_files[i] = s_open_files[i + 1];
	return true;
}

void OXTFilesCloseAll(void)
{
	while (s_open_file_count > 0)
		close_open_file(s_open_files[0] . name);
	delete[] s_open_files;
	s_open_files = nil;
}

////////////////////////////////////////////////////////////////////////////////

static OXTExecEnumTypeElementInfo _kOXTFilesEofEnumElementInfo[] =
{
	{ "\004", 0, false },
	{ "eof", 1, false },
};

static OXTExecEnumTypeInfo _kOXTFilesEofEnumTypeInfo =
{
	"Files.EofEnum",
	sizeof(_kOXTFilesEofEnumElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTFilesEofEnumElementInfo
};

//////////

OXTExecEnumTypeInfo *kOXTFilesEofEnumTypeInfo = &_kOXTFilesEofEnumTypeInfo;

//////////

void
OXTFilesEvalFileItemsOfDirectory(OXTExecContext& ctxt,
                                OXTStringRef p_directory,
                                bool p_files,
                                bool p_detailed,
                                bool p_utf8,
                                OXTStringRef& r_string)
{
	if (!OXTSecureModeCanAccessDisk())
	{
		ctxt . LegacyThrow(EE_DISK_NOPERM);
		return;
	}
	OXTAutoListRef t_list;
	if (!OXTS_getentries(p_directory, p_files, p_detailed, p_utf8, &t_list))
	{
		// (A folder that is not there has nothing in it. One that has more in it
		// than there is memory for is not empty.)
		if (OXTNoMemoryIsWhy())
			ctxt . Throw();
		else
			r_string = OXTValueRetain(kOXTEmptyString);
		return;
	}

	if (!OXTListCopyAsString(*t_list, r_string))
		ctxt . Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTFilesEvalDiskSpace(OXTExecContext& ctxt, real64_t& r_result)
{
	r_result = OXTS_getfreediskspace();
}

////////////////////////////////////////////////////////////////////////////////

void OXTFilesEvalDriverNames(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	if (!OXTSecureModeCanAccessDisk())
	{
		ctxt . LegacyThrow(EE_DISK_NOPERM);
		return;
	}

	if (OXTS_getdevices(r_string) == True)
		return;

	ctxt . Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTFilesEvalDrives(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	if (!OXTSecureModeCanAccessDisk())
	{
		ctxt . LegacyThrow(EE_DISK_NOPERM);
		return;
	}
    
	if (OXTS_getdrives(r_string) == True)
		return;

	ctxt . Throw();
}

////////////////////////////////////////////////////////////////////////////////

bool OXTFilesOpenFilesList(OXTListRef& r_list)
{
	OXTAutoListRef t_list;
	if (!OXTListCreateMutable('\n', &t_list))
		return false;

	for (uindex_t i = 0; i < s_open_file_count; i++)
		if (!OXTListAppend(*t_list, s_open_files[i] . name))
			return false;
	return OXTListCopy(*t_list, r_list);
}

void OXTFilesEvalOpenFiles(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTAutoListRef t_list;
	if (OXTFilesOpenFilesList(&t_list) && OXTListCopyAsString(*t_list, r_string))
		return;

	ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTFilesEvalTempName(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	// (It is empty when there can be none)
	(void)OXTS_tmpnam(r_string);
}

void OXTFilesEvalSpecialFolderPath(OXTExecContext& ctxt, OXTStringRef p_folder, OXTStringRef& r_path)
{
	if (!OXTSecureModeCanAccessDisk())
	{
		ctxt.LegacyThrow(EE_DISK_NOPERM);
		return;
	}

    bool t_error;
    OXTNewAutoNameRef t_path;
    t_error = false;
    if (!OXTNameCreate(p_folder, &t_path))
        t_error = true;
    // We have a special, mode-specific resource folder
    else if (OXTNameIsEqualToCaseless(*t_path, OXTN_resources))
        OXTModeGetResourcesFolder(r_path);
    else if (!OXTS_getspecialfolder(*t_path, r_path))
        t_error = true;

    // OXTModeGetResourcesFolder won't fail, but can return an empty path
    if (!t_error)
	{
		if (OXTStringIsEmpty(r_path))
			ctxt.SetTheResultToCString("folder not found");
		else
			ctxt.SetTheResultToEmpty();

		return;
	}

	ctxt.Throw();
}

void OXTFilesEvalLongFilePath(OXTExecContext& ctxt, OXTStringRef p_path, OXTStringRef& r_long_path)
{
	if (!OXTSecureModeCanAccessDisk())
	{
		ctxt.LegacyThrow(EE_DISK_NOPERM);
		return;
	}

	// No failure for this function, only a specific "can't get" result - and
	// an empty string as a return value
	if (!OXTS_longfilepath(p_path, r_long_path))
	{
		r_long_path = OXTValueRetain(kOXTEmptyString);
		ctxt.SetTheResultToCString("can't get");
	}
	else
		ctxt.SetTheResultToEmpty();
}

void OXTFilesEvalShortFilePath(OXTExecContext& ctxt, OXTStringRef p_path, OXTStringRef& r_short_path)
{
	if (!OXTSecureModeCanAccessDisk())
	{
		ctxt.LegacyThrow(EE_DISK_NOPERM);
		return;
	}

    // Failure of this function isn't really an error
    r_short_path = nil;
	if (!OXTS_shortfilepath(p_path, r_short_path))
	{
		r_short_path = OXTValueRetain(kOXTEmptyString);
		ctxt.SetTheResultToCString("can't get");
	}
	else
		ctxt.SetTheResultToEmpty();
}


////////////////////////////////////////////////////////////////////////////////

bool OXTFilesOpenProcessesNamesList(OXTListRef& r_list)
{
	OXTAutoListRef t_list;
	if (!OXTListCreateMutable('\n', &t_list))
		return false;

    IO_cleanprocesses();
	for (uindex_t i = 0; i < OXTprocesses.GetCount(); i++)
		if (!OXTListAppend(*t_list, OXTprocesses[i].name))
			return false;

	return OXTListCopy(*t_list, r_list);
}

void OXTFilesEvalOpenProcesses(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTAutoListRef t_list;
	if (OXTFilesOpenProcessesNamesList(&t_list) && OXTListCopyAsString(*t_list, r_string))
		return;

	ctxt.Throw();
}

bool OXTFilesOpenProcessesIdsList(OXTListRef& r_list)
{
	OXTAutoListRef t_list;
	if (!OXTListCreateMutable('\n', &t_list))
		return false;

    IO_cleanprocesses();
	for (uindex_t i = 0; i < OXTprocesses.GetCount(); i++)
		if (!OXTListAppendInteger(*t_list, OXTprocesses[i].pid))
			return false;

	return OXTListCopy(*t_list, r_list);
}

void OXTFilesEvalOpenProcessesIds(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTAutoListRef t_list;
	if (OXTFilesOpenProcessesIdsList(&t_list) && OXTListCopyAsString(*t_list, r_string))
		return;

	ctxt.Throw();
}

void OXTFilesEvalProcessId(OXTExecContext& ctxt, integer_t& r_pid)
{
    r_pid = OXTS_getpid();
}

////////////////////////////////////////////////////////////////////////////////

void OXTFilesEvalDeleteRegistry(OXTExecContext& ctxt, OXTStringRef p_key, bool& r_deleted)
{
	if (!OXTSecureModeCanWriteRegistry())
	{
		ctxt.LegacyThrow(EE_REGISTRY_NOPERM);
		return;
	}

	OXTAutoStringRef t_error;
	if (OXTS_delete_registry(p_key, &t_error))
	{
		r_deleted = *t_error == nil;
		if (!r_deleted)
			ctxt.SetTheResultToValue(*t_error);
		else
			ctxt.SetTheResultToEmpty();

		return;
	}

	ctxt.Throw();
}

void OXTFilesEvalListRegistry(OXTExecContext& ctxt, OXTStringRef p_key, OXTStringRef& r_list)
{
	if (!OXTSecureModeCanReadRegistry())
	{
		ctxt.LegacyThrow(EE_REGISTRY_NOPERM);
		return;
	}

	OXTAutoListRef t_list;
	OXTAutoStringRef t_error;
	if (OXTS_list_registry(p_key, &t_list, &t_error))
	{
		if (*t_error != nil)
		{
			ctxt.SetTheResultToValue(*t_error);
			r_list = OXTValueRetain(kOXTEmptyString);
			return;
		}
		else
		{
			ctxt.SetTheResultToEmpty();
			if (OXTListCopyAsString(*t_list, r_list))
				return;
		}
	}

	ctxt.Throw();
}

void OXTFilesEvalQueryRegistry(OXTExecContext& ctxt, OXTStringRef p_key, OXTValueRef& r_string)
{
	if (!OXTSecureModeCanReadRegistry())
	{
		ctxt.LegacyThrow(EE_REGISTRY_NOPERM);
		return;
	}

	OXTAutoStringRef t_type, t_error;
	if (OXTS_query_registry(p_key, r_string, &t_type, &t_error))
	{
		if (*t_error != nil)
		{
			ctxt.SetTheResultToValue(*t_error);
			r_string = OXTValueRetain(kOXTEmptyString);
		}
		else
			ctxt.SetTheResultToEmpty();

		return;
	}

	ctxt.Throw();
}

void OXTFilesEvalQueryRegistryWithType(OXTExecContext& ctxt, OXTStringRef p_key, OXTStringRef& r_type, OXTValueRef& r_string)
{
	if (!OXTSecureModeCanReadRegistry())
	{
		ctxt.LegacyThrow(EE_REGISTRY_NOPERM);
		return;
	}

	OXTAutoStringRef t_error;
	if (OXTS_query_registry(p_key, r_string, r_type, &t_error))
	{
		if (*t_error != nil)
		{
			ctxt.SetTheResultToValue(*t_error);
			r_string = OXTValueRetain(kOXTEmptyString);
            // SN-2014-11-18: [[ Bug 14052 ]] Assign the empty string to the type as well.
            r_type = OXTValueRetain(kOXTEmptyString);
		}
		else
			ctxt.SetTheResultToEmpty();
        return;
	}

	ctxt.Throw();
}

void OXTFilesEvalSetRegistry(OXTExecContext& ctxt, OXTStringRef p_key, OXTValueRef p_value, bool& r_set)
{
	OXTFilesEvalSetRegistryWithType(ctxt, p_key, p_value, kOXTEmptyString, r_set);
}

void OXTFilesEvalSetRegistryWithType(OXTExecContext& ctxt, OXTStringRef p_key, OXTValueRef p_value, OXTStringRef p_type, bool& r_set)
{
	if (!OXTSecureModeCanWriteRegistry())
	{
		ctxt.LegacyThrow(EE_REGISTRY_NOPERM);
		return;
	}

	// Convert the type string to a registry type
	OXTSRegistryValueType t_type;
	t_type = OXTS_registry_type_from_string(p_type);

	// Ensure that the supplied value is of the correct type
	OXTAutoValueRef t_converted;
	if (t_type == kOXTSRegistryValueTypeSz || t_type == kOXTSRegistryValueTypeMultiSz
		|| t_type == kOXTSRegistryValueTypeExpandSz || t_type == kOXTSRegistryValueTypeLink)
	{
		if (!ctxt.ConvertToString(p_value, (OXTStringRef&)&t_converted))
		{
			ctxt.Throw();
			return;
		}
	}
    else if (t_type == kOXTSRegistryValueTypeNone)
    {
        // Nothing needs to be converted
        // OXT-Beyond: (but whether there is one matters: an empty value deletes)
        t_converted = p_value;
    }
	else    // Includes REG_BINARY, REG_DWORD (and variants), REG_QWORD
	{
		if (!ctxt.ConvertToData(p_value, (OXTDataRef&)&t_converted))
		{
			ctxt.Throw();
			return;
		}
	}

	OXTAutoStringRef t_error;
	if (OXTS_set_registry(p_key, *t_converted, t_type, &t_error))
	{
		r_set = *t_error == nil;
		if (!r_set)
			ctxt.SetTheResultToValue(*t_error);
		else
			ctxt.SetTheResultToEmpty();

		return;
	}

	ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTFilesEvalCopyResourceWithNewId(OXTExecContext& ctxt, OXTStringRef p_source, OXTStringRef p_dest, OXTStringRef p_type, OXTStringRef p_name, OXTStringRef p_newid, OXTStringRef& r_value)
{
	if (!OXTSecureModeCanAccessDisk())
	{
		ctxt.LegacyThrow(EE_DISK_NOPERM);
		return;
	}
	
	OXTAutoStringRef t_error;
	if (OXTS_copyresource(p_source, p_dest, p_type, p_name, p_newid, &t_error))
	{
		if (*t_error != nil)
			ctxt.SetTheResultToValue(*t_error);
		else
			ctxt.SetTheResultToEmpty();
		r_value = (OXTStringRef)OXTValueRetain(kOXTEmptyString);
		return;
	}
	
	ctxt.Throw();
}

void OXTFilesEvalCopyResource(OXTExecContext& ctxt, OXTStringRef p_source, OXTStringRef p_dest, OXTStringRef p_type, OXTStringRef p_name, OXTStringRef& r_value)
{
	OXTFilesEvalCopyResourceWithNewId(ctxt, p_source, p_dest, p_type, p_name, nil, r_value);
}

void OXTFilesEvalDeleteResource(OXTExecContext& ctxt, OXTStringRef p_source, OXTStringRef p_type, OXTStringRef p_name, OXTStringRef& r_value)
{
	if (!OXTSecureModeCanAccessDisk())
	{
		ctxt.LegacyThrow(EE_DISK_NOPERM);
		return;
	}

	OXTAutoStringRef t_error;
	if (OXTS_deleteresource(p_source, p_type, p_name, &t_error))
	{
		if (*t_error != nil)
			ctxt.SetTheResultToValue(*t_error);
		else
			ctxt.SetTheResultToEmpty();
		r_value = (OXTStringRef)OXTValueRetain(kOXTEmptyString);
		return;
	}
	
	ctxt.Throw();
}

void OXTFilesEvalGetResource(OXTExecContext& ctxt, OXTStringRef p_source, OXTStringRef p_type, OXTStringRef p_name, OXTStringRef& r_value)
{
	if (!OXTSecureModeCanAccessDisk())
	{
		ctxt.LegacyThrow(EE_DISK_NOPERM);
		return;
	}

	OXTAutoStringRef t_error;
	if (OXTS_getresource(p_source, p_type, p_name, r_value, &t_error))
	{
		if (*t_error != nil)
		{
			r_value = OXTValueRetain(kOXTEmptyString);
			ctxt.SetTheResultToValue(*t_error);
		}
		else
			ctxt.SetTheResultToEmpty();
		return;
	}
	
	ctxt.Throw();
}

void OXTFilesEvalGetResourcesWithType(OXTExecContext& ctxt, OXTStringRef p_source, OXTStringRef p_type, OXTStringRef& r_resources)
{
	if (!OXTSecureModeCanAccessDisk())
	{
		ctxt.LegacyThrow(EE_DISK_NOPERM);
		return;
	}

	OXTAutoListRef t_resources;
	OXTAutoStringRef t_error;
	if (OXTS_getresources(p_source, p_type, &t_resources, &t_error))
	{
		if (*t_error != nil)
		{
			r_resources = OXTValueRetain(kOXTEmptyString);
			ctxt.SetTheResultToValue(*t_error);
			return;
		}
		else
		{
			ctxt.SetTheResultToEmpty();
			if  (OXTListCopyAsString(*t_resources, r_resources))
				return;
		}
	}
	
	ctxt.Throw();
}

void OXTFilesEvalGetResources(OXTExecContext& ctxt, OXTStringRef p_source, OXTStringRef& r_resources)
{
	OXTFilesEvalGetResourcesWithType(ctxt, p_source, nil, r_resources);
}

void OXTFilesEvalSetResource(OXTExecContext& ctxt, OXTStringRef p_source, OXTStringRef p_type, OXTStringRef p_id, OXTStringRef p_name, OXTStringRef p_flags, OXTStringRef p_value, OXTStringRef& r_value)
{
	if (!OXTSecureModeCanAccessDisk())
	{
		ctxt.LegacyThrow(EE_DISK_NOPERM);
		return;
	}
	
	OXTAutoStringRef t_error;
	if (OXTS_setresource(p_source, p_type, p_id, p_name, p_flags, p_value, &t_error))
	{
		if (*t_error != nil)
			ctxt.SetTheResultToValue(*t_error);
		else
			ctxt.SetTheResultToEmpty();
		r_value = (OXTStringRef)OXTValueRetain(kOXTEmptyString);
		return;
	}

	ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTFilesEvalAliasReference(OXTExecContext& ctxt, OXTStringRef p_path, OXTStringRef& r_reference)
{
	if (!OXTSecureModeCanAccessDisk())
	{
		ctxt.LegacyThrow(EE_DISK_NOPERM);
		return;
	}
	
	if (OXTS_resolvealias(p_path, r_reference))
	{
        ctxt.SetTheResultToEmpty();
		return;
	}
    
    r_reference = OXTValueRetain(kOXTEmptyString);
}

////////////////////////////////////////////////////////////////////////////////

void OXTFilesEvalThereIsAFile(OXTExecContext& ctxt, OXTStringRef p_path, bool& r_result)
{
	if (!OXTSecureModeCanAccessDisk())
	{
		ctxt.LegacyThrow(EE_DISK_NOPERM);
		return;
	}

	r_result = OXTS_exists(p_path, true);
}

void OXTFilesEvalThereIsNotAFile(OXTExecContext& ctxt, OXTStringRef p_path, bool& r_result)
{
	OXTFilesEvalThereIsAFile(ctxt, p_path, r_result);
	r_result = !r_result;
}

void OXTFilesEvalThereIsAFolder(OXTExecContext& ctxt, OXTStringRef p_path, bool& r_result)
{
	if (!OXTSecureModeCanAccessDisk())
	{
		ctxt.LegacyThrow(EE_DISK_NOPERM);
		return;
	}

	r_result = OXTS_exists(p_path, false);
}

void OXTFilesEvalThereIsNotAFolder(OXTExecContext& ctxt, OXTStringRef p_path, bool& r_result)
{
	OXTFilesEvalThereIsAFolder(ctxt, p_path, r_result);
	r_result = !r_result;
}

void OXTFilesEvalThereIsAProcess(OXTExecContext& ctxt, OXTStringRef p_process, bool& r_result)
{
	if (!OXTSecureModeCanStartProcesses())
	{
		ctxt.LegacyThrow(EE_PROCESS_NOPERM);
		return;
	}

	OXTNewAutoNameRef t_name;
	uindex_t t_index;
	if (OXTNameCreate(p_process, &t_name))
	{
		r_result = IO_findprocess(*t_name, t_index);
		return;
	}

	ctxt.Throw();
}

void OXTFilesEvalThereIsNotAProcess(OXTExecContext& ctxt, OXTStringRef p_path, bool& r_result)
{
	OXTFilesEvalThereIsAProcess(ctxt, p_path, r_result);
	r_result = !r_result;
}

////////////////////////////////////////////////////////////////////////////////

void OXTFilesEvalShell(OXTExecContext& ctxt, OXTStringRef p_command, OXTStringRef& r_output)
{
	if (!OXTSecureModeCanStartProcesses())
	{
		OXTeerror->add(EE_SHELL_NOPERM, 0, 0, p_command);
		ctxt . Throw();
		return;
	}

	if (OXTStringIsEmpty(OXTFilesProcessSettings() . shell_command))
	{
		OXTeerror->add(EE_SHELL_BADCOMMAND, 0, 0, "no shell");
		ctxt . Throw();
		return;
	}

	if (OXTS_runcmd(p_command, r_output) != IO_NORMAL)
	{
		OXTeerror->add(EE_SHELL_BADCOMMAND, 0, 0, p_command);
		ctxt . Throw();
		return;
	}
}

////////////////////////////////////////////////////////////////////////////////

void OXTFilesExecRename(OXTExecContext& ctxt, OXTStringRef p_from, OXTStringRef p_to)
{
	// OXT-Beyond: as the other commands that change what is on the disk do. It
	// was left out here, so that a stack that had given up its right to files
	// could still move and overwrite them.
	if (!ctxt . EnsureDiskAccessIsAllowed())
		return;

	if (!OXTS_rename(p_from, p_to))
		ctxt . SetTheResultToStaticCString("can't rename file");
	else
		ctxt . SetTheResultToEmpty();
}

////////////////////////////////////////////////////////////////////////////////

void OXTFilesExecLaunchUrl(OXTExecContext& ctxt, OXTStringRef p_url)
{
    OXTAutoStringRef t_new_url;

    // OXT-Beyond: on Linux `launch url` also opens a bare path, because
    // xdg-open does, and scripts use it so (launch url "/home/pi/Images").
    // The escaping below wrote a space or an accented letter in it as %XX,
    // and so made it a path that is not there: nothing opened. A bare path
    // that is there now goes as it is; any other text is escaped as before.
    bool t_existing_path = false;
#if defined(TARGET_PLATFORM_LINUX) && !defined(_SERVER)
    t_existing_path = OXTStringBeginsWithCString(p_url, (const char_t*)"/", kOXTStringOptionCompareExact) &&
                      (OXTS_exists(p_url, false) || OXTS_exists(p_url, true));
#endif

    // Ensure we aren't asked for a file
    if (!t_existing_path &&
        !OXTStringBeginsWithCString(p_url, (const char_t*)"file:", kOXTStringOptionCompareCaseless))
    {
        // MW-2008-04-02: [[ Bug 6306 ]] Make sure we escape invalid URL characters to save
        //   the user having to do so.
        OXTTextWriter t_escaped;
        uindex_t t_index = 0;
        while (t_index != OXTStringGetLength((p_url)))
        {
            // MW-2008-08-14: [[ Bug 6898 ]] Interpreting this as a signed char causes sprintf
            //   to produce bad results.

            unsigned char t_char;
            t_char = OXTStringGetNativeCharAtIndex(p_url, t_index);

            // MW-2008-06-12: [[ Bug 6446 ]] We must not escape '#' because this breaks URL
            //   anchors.
            if (t_char < 128 && (isalnum(t_char) || strchr("$-_.+!*'%(),;/?:@&=#", t_char) != NULL))
                t_escaped . AppendNativeChars(&t_char, 1);
            else
                t_escaped . AppendFormat("%%%02X", t_char);

            t_index += 1;
        }

        if (!t_escaped . Finish(&t_new_url))
        {
            ctxt . Throw();
            return;
        }
    }
    else
        t_new_url = p_url;

    if (ctxt . EnsureProcessIsAllowed())
	{
		// OXTS_launch_url will set the result on failure, so we clear here to
		// make sure it is empty if it succeeds.
		ctxt.SetTheResultToEmpty();
		
        OXTS_launch_url(*t_new_url);
	}
    else
        ctxt . LegacyThrow(EE_PROCESS_NOPERM);
}

void OXTFilesExecLaunchDocument(OXTExecContext& ctxt, OXTStringRef p_document)
{
	if (ctxt . EnsureProcessIsAllowed())
	{
		OXTS_launch_document(p_document);		
		return;
	}

	ctxt . LegacyThrow(EE_PROCESS_NOPERM);
}

void OXTFilesExecLaunchApp(OXTExecContext& ctxt, OXTNameRef p_app, OXTStringRef p_document)
{
	if (!ctxt . EnsureProcessIsAllowed())
	{
		ctxt . LegacyThrow(EE_PROCESS_NOPERM);
		return;
	}

	uindex_t index;

	if (!IO_findprocess(p_app, index))
		OXTS_startprocess(p_app, 
							p_document == NULL ? kOXTEmptyString : p_document, 
							OM_NEITHER, False);
	else
		ctxt . SetTheResultToStaticCString("process is already open");
}

////////////////////////////////////////////////////////////////////////////////

void OXTFilesExecDeleteFile(OXTExecContext& ctxt, OXTStringRef p_target)
{
	if (!ctxt . EnsureDiskAccessIsAllowed())
		return;
	Boolean done = False;
	if (OXTS_exists(p_target, true))
	{
		// REVIEW AND CHANGE : delete file should probably not close the file
		//   first - this should be down to user script.
		{
			OXTNewAutoNameRef t_target_name;
			if (!OXTNameCreate(p_target, &t_target_name))
			{
				ctxt . Throw();
				return;
			}
			close_open_file(*t_target_name);
		}

		done = OXTS_unlink(p_target);
	}
	else if (OXTS_exists(p_target, false))
		done = OXTS_rmdir(p_target);

	if (!done)
		ctxt . SetTheResultToStaticCString("can't delete that file");
	else
		ctxt . SetTheResultToEmpty();
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: "move file <path> to trash" (or folder): the file or folder
// goes to the user's trash, from which it can be put back, as the file
// manager's own command does. The result is empty when it went, "can't
// find that file" when there is nothing at the path, and "can't move to
// trash" otherwise (no trash where it is, as on a phone or the server, or
// the system refused): HyperXTalk's words, so a script that checks them
// reads the same on both. From HyperXTalk (Emily-Elizabeth Howard, commit
// 72be0fee, #538)
void OXTFilesExecMoveToTrash(OXTExecContext& ctxt, OXTStringRef p_target)
{
	if (!ctxt . EnsureDiskAccessIsAllowed())
		return;

	bool t_is_file = OXTS_exists(p_target, true);
	if (!t_is_file && !OXTS_exists(p_target, false))
	{
		ctxt . SetTheResultToStaticCString("can't find that file");
		return;
	}

	// As delete file does: an open file is closed first
	if (t_is_file)
	{
		OXTNewAutoNameRef t_target_name;
		if (!OXTNameCreate(p_target, &t_target_name))
		{
			ctxt . Throw();
			return;
		}
		close_open_file(*t_target_name);
	}

	if (OXTS_movetotrash(p_target))
		ctxt . SetTheResultToEmpty();
	else
		ctxt . SetTheResultToStaticCString("can't move to trash");
}

// OXT-Beyond: "show <path> in finder" (or explorer, the same command on
// every system): the desktop's file manager opens the folder that holds the
// file or folder, with it selected. The result is empty when it did, "file
// not found" when there is nothing at the path (HyperXTalk's words), and
// "can't show that file" otherwise. It starts the file manager, so it needs both the disk
// and the processes the secureMode can take away. From HyperXTalk (Emily-
// Elizabeth Howard, commit fa24a0db, #539)
void OXTFilesExecRevealFile(OXTExecContext& ctxt, OXTStringRef p_target)
{
	if (!ctxt . EnsureDiskAccessIsAllowed())
		return;
	if (!ctxt . EnsureProcessIsAllowed())
		return;

	if (!OXTS_exists(p_target, true) && !OXTS_exists(p_target, false))
	{
		ctxt . SetTheResultToStaticCString("file not found");
		return;
	}

	if (OXTS_revealfile(p_target))
		ctxt . SetTheResultToEmpty();
	else
		ctxt . SetTheResultToStaticCString("can't show that file");
}

////////////////////////////////////////////////////////////////////////////////

void OXTFilesExecPerformOpen(OXTExecContext& ctxt, OXTNameRef p_name, int p_mode, intenum_t p_encoding, bool p_is_driver)
{
	if (!ctxt . EnsureDiskAccessIsAllowed())
		return;

	// REVIEW AND CHANGE : open file should probably not close the file
	//   first - this should be down to user script.
	close_open_file(p_name);

	IO_handle istream = NULL;
	IO_handle ostream = NULL;

	// Attempt to open the file to find out its current encoding
    // FG-2014-05-21: [[ Bugfix 12246 ]] Don't open devices for BOM read
	Encoding_type t_encoding = (Encoding_type)p_encoding;
    if (p_encoding == kOXTFileEncodingText && !p_is_driver)
    {
        IO_handle t_BOM_stream = OXTS_open(OXTNameGetString(p_name), kOXTOpenFileModeRead, True, p_is_driver, 0);
		if (t_BOM_stream != NULL)
		{
            uint32_t t_bom_size;
            t_encoding = (Encoding_type)OXTS_resolve_BOM(t_BOM_stream, t_bom_size);
			OXTS_close(t_BOM_stream);
		}
		else
		{
			t_encoding = (Encoding_type)kOXTFileEncodingNative;
		}
    }
    // FG-2014-09-23: [[ Bugfix 12545 ]] "text" is not valid when performing I/O
    else if (p_encoding == kOXTFileEncodingText && p_is_driver)
        t_encoding = (Encoding_type)kOXTFileEncodingNative;
    else
        t_encoding = (Encoding_type)p_encoding;

	switch (p_mode)
	{
	case OM_APPEND:
        ostream = OXTS_open(OXTNameGetString(p_name), kOXTOpenFileModeAppend, False, p_is_driver, 0);
		break;
	case OM_NEITHER:
		break;
	case OM_READ:
        istream = OXTS_open(OXTNameGetString(p_name), kOXTOpenFileModeRead, True, p_is_driver, 0);
		break;
	case OM_WRITE:
        ostream = OXTS_open(OXTNameGetString(p_name), kOXTOpenFileModeWrite, False, p_is_driver, 0);
		break;
	case OM_UPDATE:
        istream = ostream = OXTS_open(OXTNameGetString(p_name), kOXTOpenFileModeUpdate, False, p_is_driver, 0);
		break;
	default:
		break;
	}
	if (istream == NULL && ostream == NULL)
	{
		ctxt . SetTheResultToStaticCString("can't open that file");
		return;
    }

	if (!add_open_file(p_name, (Open_mode)p_mode, t_encoding, istream, ostream))
	{
		OXTS_close(istream != NULL ? istream : ostream);
		ctxt . Throw();
	}
}

void OXTFilesExecOpenFile(OXTExecContext& ctxt, OXTNameRef p_filename, int p_mode, intenum_t p_encoding)
{
    OXTFilesExecPerformOpen(ctxt, p_filename, p_mode, p_encoding, false);
}

void OXTFilesExecOpenDriver(OXTExecContext& ctxt, OXTNameRef p_device, int p_mode, intenum_t p_encoding)
{
    OXTFilesExecPerformOpen(ctxt, p_device, p_mode, p_encoding, true);
}

void OXTFilesExecPerformOpenProcess(OXTExecContext& ctxt, OXTNameRef p_process, int p_mode, intenum_t p_encoding, bool p_elevated)
{
	if (!ctxt . EnsureProcessIsAllowed())
		return;

	uindex_t index;
	if (IO_findprocess(p_process, index))
	{
		ctxt . SetTheResultToStaticCString("process is already open");
		return;
	}
    OXTS_startprocess(p_process, NULL, (Open_mode)p_mode, p_elevated);
	if (IO_findprocess(p_process, index))
    {
        // ENCODING what default encoding for the process?
        if (p_encoding == kOXTFileEncodingText)
            OXTprocesses[index].encoding = (Encoding_type)kOXTFileEncodingNative;
        else
            OXTprocesses[index].encoding = (Encoding_type)p_encoding;
    }
}

void OXTFilesExecOpenProcess(OXTExecContext& ctxt, OXTNameRef p_process, int p_mode, intenum_t p_encoding)
{
    OXTFilesExecPerformOpenProcess(ctxt, p_process, p_mode, p_encoding, false);
}

void OXTFilesExecOpenElevatedProcess(OXTExecContext& ctxt, OXTNameRef p_process, int p_mode, intenum_t p_encoding)
{
    OXTFilesExecPerformOpenProcess(ctxt, p_process, p_mode, p_encoding, true);
}

////////////////////////////////////////////////////////////////////////////////

void OXTFilesExecPerformClose(OXTExecContext& ctxt, OXTNameRef p_name)
{
	if (close_open_file(p_name))
		ctxt . SetTheResultToEmpty();
	else		
		ctxt . SetTheResultToStaticCString("file is not open");
}

void OXTFilesExecCloseFile(OXTExecContext& ctxt, OXTNameRef p_filename)
{
	// OXT-Beyond: the last of what was written may go to the disk only now,
	// after the write said that it had worked
	bool t_all_written;
	if (!close_open_file(p_filename, &t_all_written))
		ctxt . SetTheResultToStaticCString("file is not open");
	else if (!t_all_written)
		ctxt . SetTheResultToStaticCString("error writing file");
	else
		ctxt . SetTheResultToEmpty();
}

void OXTFilesExecCloseDriver(OXTExecContext& ctxt, OXTNameRef p_device)
{
	OXTFilesExecPerformClose(ctxt, p_device);
}

void OXTFilesExecCloseProcess(OXTExecContext& ctxt, OXTNameRef p_process)
{
	uindex_t t_index;
	if (IO_findprocess(p_process, t_index))	
		OXTS_closeprocess(t_index);	
	else	
		ctxt . SetTheResultToStaticCString("process is not open");
}

////////////////////////////////////////////////////////////////////////////////

void OXTFilesExecPerformReadFixedFor(OXTExecContext& ctxt, IO_handle p_stream, int4 p_index, int p_unit_type, uint4 p_count, double p_max_wait, int p_time_units, intenum_t p_encoding, OXTValueRef &r_output, IO_stat &r_stat)
{
	real8 t_duration = p_max_wait;
	switch (p_time_units)
	{
	case F_MILLISECS:
		t_duration /= 1000.0;
		break;
	case F_TICKS:
		t_duration /= 60.0;
		break;
	default:
		break;
	}

	// (A count that a script gives times 8 can be more than an uint4 has)
	uint64_t t_size;

    if (p_encoding != kOXTFileEncodingNative && p_encoding != kOXTFileEncodingBinary)
    {
        r_stat = IO_ERROR;
        return;
    }

	switch (p_unit_type)
	{
	case FU_INT1:
	case FU_UINT1:
		t_size = p_count;
		break;
	case FU_INT2:
	case FU_UINT2:
		t_size = (uint64_t)p_count * 2;
		break;
	case FU_INT4:
	case FU_UINT4:
	case FU_REAL4:
		t_size = (uint64_t)p_count * 4;
		break;
	case FU_INT8:
	case FU_UINT8:
		t_size = (uint64_t)p_count * 4;
		break;
	case FU_REAL8:
		t_size = (uint64_t)p_count * 8;
        break;
    case FU_CHARACTER:
    case FU_CODEPOINT:
    case FU_CODEUNIT:
    // AL-2014-25-06: [[ Bug 12650 ]] Unit type can be FU_BYTE
    case FU_BYTE:
        t_size = p_count;
        break;
    default:
        r_stat = IO_ERROR;
        return;
    }

    OXTAutoNativeCharArray t_current;
    if (t_size > UINT32_MAX || !t_current.New((uindex_t)t_size))
    {
        r_stat = IO_ERROR;
        return;
    }

    uint4 size = (uint4)t_size;

    uint4 tsize = 0;

	do 
	{
		uint4 rsize = size - tsize;
		uint4 fullsize = rsize;
        r_stat = OXTS_readall(t_current.Chars() + tsize, rsize, p_stream, rsize);
		tsize += rsize;

		if (rsize < fullsize)
		{
			// MW-2010-10-25: [[ Bug 4022 ]] If we are reading from a process and we didn't
			//   get as much data as we wanted then do a sweep.
			if (p_index != -1)
				OXTS_checkprocesses();

			if (((r_stat == IO_ERROR || r_stat == IO_EOF)
			        && (p_index == -1 || OXTprocesses[p_index].pid == 0)))
			{
				r_stat = IO_EOF;
				break;
			}
			t_duration -= READ_INTERVAL;
			if (t_duration < 0.0)
			{
				r_stat = IO_TIMEOUT;
				break;
			}
			else
			{
				OXTU_play();
				// MH-2007-05-18 [[Bug 4021]]: read from process times out too soon.
				// Originally the arguments to wait were READ_INTERVAL, False, True
				if (OXTscreen->wait(READ_INTERVAL, False, False))
				{
					ctxt . LegacyThrow(EE_READ_ABORT);
					r_stat = IO_ERROR;
					return;
				}
			}
		}
	}
	while (tsize < size);

    bool t_success;
    t_success = true;
    
	OXTStringRef t_buffer;
    t_buffer = nil;
    if (t_success)
        t_success = OXTStringCreateMutable(0, t_buffer);
    
    bool t_used_buffer;
    t_used_buffer = true;
    
	uindex_t t_num_chars;
	switch (p_unit_type) 
	{
	case FU_INT1:
		{
			char buffer[I1L];
			int1 *i1ptr = (int1 *)t_current.Chars();
			for (uint4 i = 0 ; t_success && i < p_count ; i++)
			{
				t_num_chars = snprintf(buffer, sizeof(buffer), "%d", i1ptr[i]);
				if (i != 0)
					t_success = OXTStringAppendNativeChar(t_buffer, ',');
                if (t_success)
                    t_success = OXTStringAppendNativeChars(t_buffer, (char_t *)buffer, t_num_chars);
			}
		}
		break;
	case FU_INT2:
		{
			char buffer[I2L];
			int2 *i2ptr = (int2 *)t_current.Chars();
			for (uint4 i = 0 ; t_success && i < p_count ; i++)
			{
				t_num_chars = snprintf(buffer, sizeof(buffer), "%d", i2ptr[i]);
				if (i != 0)
					t_success = OXTStringAppendNativeChar(t_buffer, ',');
                if (t_success)
                    t_success = OXTStringAppendNativeChars(t_buffer, (char_t *)buffer, t_num_chars);
			}
		}
		break;
	case FU_INT4:
		{
			char buffer[I4L];
			int4 *i4ptr = (int4 *)t_current.Chars();
			for (uint4 i = 0 ; t_success && i < p_count ; i++)
			{
				t_num_chars = snprintf(buffer, sizeof(buffer), "%d", i4ptr[i]);
				if (i != 0)
					t_success = OXTStringAppendNativeChar(t_buffer, ',');
                if (t_success)
                    t_success = OXTStringAppendNativeChars(t_buffer, (char_t *)buffer, t_num_chars);
			}
		}
		break;
	case FU_INT8:
		{
			char buffer[I4L];
			int4 *i8ptr = (int4 *)t_current.Chars();
			for (uint4 i = 0 ; t_success && i < p_count ; i++)
			{
				t_num_chars = snprintf(buffer, sizeof(buffer), "%d", i8ptr[i]);
				if (i != 0)
					t_success = OXTStringAppendNativeChar(t_buffer, ',');
                if (t_success)
                    t_success = OXTStringAppendNativeChars(t_buffer, (char_t *)buffer, t_num_chars);
			}
		}
		break;
	case FU_REAL4:
		{
			char buffer[R4L];
			real4 *r4ptr = (real4 *)t_current.Chars();
			for (uint4 i = 0 ; t_success && i < p_count ; i++)
			{
				t_num_chars = snprintf(buffer, sizeof(buffer), "%f", r4ptr[i]);
				if (i != 0)
					t_success = OXTStringAppendNativeChar(t_buffer, ',');
                if (t_success)
                    t_success = OXTStringAppendNativeChars(t_buffer, (char_t *)buffer, t_num_chars);
			}
		}
		break;
	case FU_REAL8:
		{
			char buffer[R8L];
			real8 *r8ptr = (real8 *)t_current.Chars();
			for (uint4 i = 0 ; t_success && i < p_count ; i++)
			{
				t_num_chars = snprintf(buffer, sizeof(buffer), "%lf", r8ptr[i]);
				if (i != 0)
					t_success = OXTStringAppendNativeChar(t_buffer, ',');
                if (t_success)
                    t_success = OXTStringAppendNativeChars(t_buffer, (char_t *)buffer, t_num_chars);
			}
		}
		break;
	case FU_UINT1:
		{
			char buffer[U1L];
			uint1 *u1ptr = (uint1 *)t_current.Chars();
			for (uint4 i = 0 ; t_success && i < p_count ; i++)
			{
				t_num_chars = snprintf(buffer, sizeof(buffer), "%d", u1ptr[i]);
				if (i != 0)
					t_success = OXTStringAppendNativeChar(t_buffer, ',');
                if (t_success)
                    t_success = OXTStringAppendNativeChars(t_buffer, (char_t *)buffer, t_num_chars);
			}
		}
		break;
	case FU_UINT2:
		{
			char buffer[U2L];
			uint2 *u2ptr = (uint2 *)t_current.Chars();
			for (uint4 i = 0 ; t_success && i < p_count ; i++)
			{
				t_num_chars = snprintf(buffer, sizeof(buffer), "%d", u2ptr[i]);
				if (i != 0)
					t_success = OXTStringAppendNativeChar(t_buffer, ',');
                if (t_success)
                    t_success = OXTStringAppendNativeChars(t_buffer, (char_t *)buffer, t_num_chars);
			}
		}
		break;
	case FU_UINT4:
		{
			char buffer[U4L];
			uint4 *u4ptr = (uint4 *)t_current.Chars();
			for (uint4 i = 0 ; t_success && i < p_count ; i++)
			{
				// OXT-Beyond: (as it is. Above 2147483647 it came out below zero)
				t_num_chars = snprintf(buffer, sizeof(buffer), "%u", u4ptr[i]);
				if (i != 0)
					t_success = OXTStringAppendNativeChar(t_buffer, ',');
                if (t_success)
                    t_success = OXTStringAppendNativeChars(t_buffer, (char_t *)buffer, t_num_chars);
			}
		}
		break;
	case FU_UINT8:
		{
			char buffer[U8L];
			uint4 *u8ptr = (uint4 *)t_current.Chars();
			for (uint4 i = 0 ; t_success && i < p_count ; i++)
			{
				t_num_chars = snprintf(buffer, sizeof(buffer), "%d", u8ptr[i]);
				if (i != 0)
					t_success = OXTStringAppendNativeChar(t_buffer, ',');
                if (t_success)
                    t_success = OXTStringAppendNativeChars(t_buffer, (char_t *)buffer, t_num_chars);
			}
		}
        break;
    default:
        // AL-2014-06-12: [[ Bug 12195 ]] If the encoding is binary, return the bytes read as data
        if (p_encoding == kOXTFileEncodingBinary)
            t_success = OXTDataCreateWithBytes((byte_t*)t_current . Chars(), tsize, (OXTDataRef&)r_output);
        else
            t_success = OXTStringCreateWithBytes((byte_t*)t_current . Chars(), tsize, kOXTStringEncodingNative, false, (OXTStringRef&)r_output);
        
        // AL_2015-03-27: [[ Bug 15056 ]] Don't overwrite the output value with the buffer in this case.
        t_used_buffer = false;
        break;
	}
    if (t_success && t_used_buffer)
        t_success = OXTStringCopyAndRelease(t_buffer, (OXTStringRef&)r_output);
    else
        OXTValueRelease(t_buffer);
	
	// If creating the buffer from the read data failed, then treat it as an IO error.
	// Otherwise leave 'stat' as it is - as it could be EOF (which isn't stricly a
	// failure).
    if (!t_success)
        r_stat = IO_ERROR;
}

// Refactoring of the waiting block used in OXTFilesExecPerformRead*
// Returns false if an error occurred, true if the waiting was done properly
void OXTFilesExecPerformWait(OXTExecContext &ctxt, int4 p_index, real8 &x_duration, IO_stat &r_stat)
{
    // MW-2010-10-25: [[ Bug 4022 ]] If we are reading from a process and we didn't
    //   get as much data as we wanted then do a sweep.
    if (p_index != -1)
        OXTS_checkprocesses();

    if (((r_stat == IO_ERROR || r_stat == IO_EOF)
            && (p_index == -1 || OXTprocesses[p_index].pid == 0)))
    {
        r_stat = IO_EOF;
        return;
    }
    x_duration -= READ_INTERVAL;
    if (x_duration < 0.0)
    {
        r_stat = IO_TIMEOUT;
        return;
    }
    else
    {
        OXTU_play();
        // MH-2007-05-18 [[Bug 4021]]: read from process times out too soon.
        // Originally the arguments to wait were READ_INTERVAL, False, True
        if (OXTscreen->wait(READ_INTERVAL, False, False))
        {
            ctxt . LegacyThrow(EE_READ_ABORT);
            r_stat = IO_ERROR;
            return;
        }
    }
}

static void OXTFilesPutBack(IO_handle p_stream, const byte_t *p_bytes, uint4 p_count);

// OXT-Beyond: the bytes that one codepoint was in the stream, for when it goes back there.
//   (Encoded again it can have more or fewer: a damaged letter is read as a sign that has
//   three. One of UTF-8 has up to six, and it can be in two halves.)
struct OXTFilesBytesRead
{
    byte_t bytes[12];
    uint4 count = 0;

    void Add(const byte_t *p_bytes, uint4 p_count)
    {
        OXTAssert(count + p_count <= sizeof(bytes));
        memcpy(bytes + count, p_bytes, p_count);
        count += p_count;
    }
};

// Reads from the stream a codeunit and put it back in the end of the mutable buffer x_buffer
// For a UTF-8 character, it might read more than one codepoint, the number of codeunit read is returned
// SN-2014-06-18 [[ Bug 12538 ]] Read from process until empty
// Added p_empty_allowed, to allow a read to fail in case we read 'until empty'
// (If there is no memory for it, its bytes go back to the stream, and r_stat is IO_ERROR: the script
// gets what was read before it, and can read on from there.)
uint4 OXTFilesExecPerformReadCodeUnit(OXTExecContext& ctxt, int4 p_index, intenum_t p_encoding, bool p_empty_allowed, real8 &x_duration, IO_handle p_stream, OXTStringRef x_buffer, OXTFilesBytesRead &r_bytes, IO_stat &r_stat)
{
    uint4 t_codeunit_added = 0;
    r_bytes . count = 0;

	do
	{
		// (A letter of UTF-8 has up to six)
		byte_t t_bytes[6] = {};
		uint4 t_bytes_read = 0;
		bool t_is_added = true;
		switch(p_encoding)
		{
			case kOXTFileEncodingNative:
			r_stat = OXTS_readall(t_bytes, 1, p_stream, t_bytes_read);

			if (t_bytes_read == 1)
			{
				t_is_added = OXTStringAppendNativeChar(x_buffer, (char)t_bytes[0]);
				t_codeunit_added = 1;
			}
            // SN-2014-12-02: [[ Bug 14135 ]] Do not wait if reading empty may occur
			else if (!p_empty_allowed)
				OXTFilesExecPerformWait(ctxt, p_index, x_duration, r_stat);
			break;

		case kOXTFileEncodingUTF16:
		case kOXTFileEncodingUTF16LE:
		case kOXTFileEncodingUTF16BE:
			r_stat = OXTS_readall(t_bytes, 2, p_stream, t_bytes_read);

			if (t_bytes_read == 2 ||
					(t_bytes_read == 1 && r_stat == IO_EOF))
			{
				unichar_t t_codeunit;
				memcpy(&t_codeunit, t_bytes, sizeof(t_codeunit));

				// Reverse the bytes in case it's needed
				if (p_encoding == kOXTFileEncodingUTF16BE)
					t_codeunit = OXTSwapInt16HostToBig(t_codeunit);

				t_is_added = OXTStringAppendChar(x_buffer, t_codeunit);
				t_codeunit_added = 1;
            }
            // SN-2014-12-02: [[ Bug 14135 ]] Do not wait if reading empty may occur
			else if (!p_empty_allowed)
				OXTFilesExecPerformWait(ctxt, p_index, x_duration, r_stat);
            break;
                
        case kOXTFileEncodingUTF32:
        case kOXTFileEncodingUTF32LE:
        case kOXTFileEncodingUTF32BE:
            r_stat = OXTS_readall(t_bytes, 4, p_stream, t_bytes_read);
            
            if (t_bytes_read == 4 || r_stat == IO_EOF)
            {
                OXTAutoStringRef t_string;
                
                t_is_added = OXTStringCreateWithBytes(t_bytes, t_bytes_read, OXTS_file_to_string_encoding((OXTFileEncodingType)p_encoding), false, &t_string) &&
                             OXTStringAppend(x_buffer, *t_string);

                if (t_is_added)
                    t_codeunit_added = OXTStringGetLength(*t_string);
            }
            // SN-2014-12-02: [[ Bug 14135 ]] Do not wait if reading empty may occur
            else if (!p_empty_allowed)
                OXTFilesExecPerformWait(ctxt, p_index, x_duration, r_stat);
            break;
                
		case kOXTFileEncodingUTF8:
			r_stat = OXTS_readall(t_bytes, 1, p_stream, t_bytes_read);

			if (t_bytes_read == 1)
			{
				byte_t t_byte = t_bytes[0];
				uint4 t_to_read;
				bool t_sequence_correct;

				t_sequence_correct = true;

				if (t_byte < 0x80)
					t_to_read = 0;
				else if (t_byte < 0xC0) // invalid 10xxxxxx pattern
					break;
				else if (t_byte < 0xE0) // 2-byte long
					t_to_read = 1;
				else if (t_byte < 0xF0) // 3-byte long
					t_to_read = 2;
				else if (t_byte < 0xF8) // 4-byte long
					t_to_read = 3;
				else if (t_byte < 0xFC) // 5-byte long
					t_to_read = 4;
				else if (t_byte < 0xFE) // 6-byte long
					t_to_read = 5;
                else
                    break; // invalid 1111111x pattern

				// We need to read more bytes
				if (t_to_read)
				{
					uint4 t_rsize;

					// Read all the expected bytes from the lead one
					for (uint4 i = 1; i < t_to_read + 1 && t_sequence_correct; )
					{
						r_stat = OXTS_readall(t_bytes + i, 1, p_stream, t_rsize);
						if (t_rsize != 1)
						{
							// If we couldn't read the byte, let's wait first
							OXTFilesExecPerformWait(ctxt, p_index, x_duration, r_stat);

							// If there is a stream error, the sequence is incorrect
							t_sequence_correct = r_stat == IO_NORMAL;
						}
						else
						{
							// The sequence is correct if the byte starts with 110xxxxx
							t_sequence_correct = t_bytes[i] < 0xC0;
							++i;

							t_bytes_read += t_rsize;
						}
					}
				}

				if (t_sequence_correct)
				{
					OXTAutoStringRef t_codepoints;
					t_is_added = OXTStringCreateWithBytes(t_bytes, t_bytes_read, kOXTStringEncodingUTF8, false, &t_codepoints) &&
					             OXTStringAppend(x_buffer, *t_codepoints);
					if (t_is_added)
						t_codeunit_added = OXTStringGetLength(*t_codepoints);
				}
				else
				{
					// Append the <?> character ('?' in a diamond) instead of the sequence
					t_is_added = OXTStringAppendChar(x_buffer, 0xFFFD);
					t_codeunit_added = 1;

					// Put back the last char if there is no stream error
					// OXT-Beyond: in a browser it was lost, as a file there
					//   takes nothing back (OXTFilesPutBack)
					if (r_stat == IO_NORMAL)
					{
						t_bytes_read--;
						OXTFilesPutBack(p_stream, t_bytes + t_bytes_read, 1);
					}
				}
            }
            // SN-2014-12-02: [[ Bug 14135 ]] Do not wait if reading empty may occur
			else if (!p_empty_allowed)
				OXTFilesExecPerformWait(ctxt, p_index, x_duration, r_stat);

			break;
		default:
			r_stat = IO_ERROR;
		}

		if (!t_is_added)
		{
			OXTFilesPutBack(p_stream, t_bytes, t_bytes_read);
			r_stat = IO_ERROR;
			return 0;
		}

		if (t_codeunit_added != 0)
			r_bytes . Add(t_bytes, t_bytes_read);
	}
    // SN-2014-06-18 [[ Bug 12538 ]] Read from process until empty
    // We only read once in case the reading is allowed to return empty
    // This avoid to get stuck in an infinite loop if the stream read always generates text
	while (!t_codeunit_added && !p_empty_allowed && r_stat == IO_NORMAL);

    return t_codeunit_added;
}

/*
 * Read the appropriate chunk from the stream.
 * p_last_char_boundary is the starting index of the next char - it's the length of the string if the last char full
 * Returns
 *      - on CODEUNIT, 0
 *      - on success, the end boundary of the last char loaded
 *      - on error, the one passed as parameter
 */
// SN-2014-06-18 [[ Bug 12538 ]] Read from process until empty
// Added p_empty_allowed, to allow a read to fail in case we read 'until empty'
// OXT-Beyond: x_behind are the bytes of what x_buffer has behind the boundary
bool OXTFilesExecPerformReadChunk(OXTExecContext &ctxt, int4 p_index, intenum_t p_encoding, bool p_empty_allowed, intenum_t p_file_unit, uint4 p_last_boundary, real8 &x_duration, IO_handle x_stream, OXTStringRef x_buffer, OXTFilesBytesRead &x_behind, uint4 &r_new_boundary, IO_stat &r_stat)
{
    switch (p_file_unit)
    {
    case FU_CODEUNIT:
        if (!OXTFilesExecPerformReadCodeUnit(ctxt, p_index, p_encoding, p_empty_allowed, x_duration, x_stream, x_buffer, x_behind, r_stat))
            return false;

        r_new_boundary = OXTStringGetLength(x_buffer);
        x_behind . count = 0;
        break;

    case FU_CODEPOINT:
        if (OXTStringGetLength(x_buffer) == p_last_boundary
                || OXTStringIsEmpty(x_buffer))
        {
            // We are at the beginning of a char
            if (!OXTFilesExecPerformReadCodeUnit(ctxt, p_index, p_encoding, p_empty_allowed, x_duration, x_stream, x_buffer, x_behind, r_stat))
                return false;
        }
        if (OXTUnicodeCodepointIsHighSurrogate(OXTStringGetCharAtIndex(x_buffer, p_last_boundary)))
        {
            // Having a lead surrogate in the end, we need to read the next codeunit of the codepoint
            // (UTF-8 and UTF-32 give both at once.)
            if (OXTStringGetLength(x_buffer) - p_last_boundary == 1)
                OXTFilesExecPerformReadCodeUnit(ctxt, p_index, p_encoding, p_empty_allowed, x_duration, x_stream, x_buffer, x_behind, r_stat);

            // OXT-Beyond: the two cases were the wrong way round, and there was
            //   none for a codepoint whose two codeunits came at once. Its end
            //   was then the start of the text, so reading a line that begins
            //   with an emoji crashed, and reading a word with one never ended.
            if (OXTStringGetLength(x_buffer) - p_last_boundary > 1
                    && OXTUnicodeCodepointIsLowSurrogate(OXTStringGetCharAtIndex(x_buffer, p_last_boundary + 1)))
                // We have successfully got the trail surrogate
                r_new_boundary = p_last_boundary + 2;
            else
                // We failed at reading, so we just add a single codeunit codepoint.
                r_new_boundary = p_last_boundary + 1;
        }
        else
            // No lead/trail surrogate pair loaded - but up to 2 codeunit from UTF-8
            r_new_boundary = OXTStringGetLength(x_buffer);

        if (r_new_boundary == OXTStringGetLength(x_buffer))
            x_behind . count = 0;

        break;
    case FU_CHARACTER:
    {
        // In order to make the reading of 1 char faster, we use a temporary,
        // small buffer.
        // We copy the codeunit(s) we read over the last character boundary at
        //  the previous reading, and put it into our reading buffer.
        OXTAutoStringRef t_read_buffer;
        uindex_t t_initial_length;
        
        if (!OXTStringMutableCopySubstring(x_buffer, OXTRangeMake(p_last_boundary, UINDEX_MAX), &t_read_buffer))
        {
            r_stat = IO_ERROR;
            return false;
        }
        
        // We keep track of the number of codeunit that we have copied for the
        //  main buffer.
        t_initial_length = OXTStringGetLength(*t_read_buffer);
        
        while(true)
        {
            uint4 t_codeunit_read = OXTFilesExecPerformReadCodeUnit(ctxt, p_index, p_encoding, p_empty_allowed, x_duration, x_stream, *t_read_buffer, x_behind, r_stat);

            if (!t_codeunit_read)
            {
                // OXT-Beyond: the text ended with this char, which only the small
                //   buffer has. When it was the first that was asked for, it was lost.
                OXTAutoStringRef t_last_codeunits;
                if (!OXTStringCopySubstring(*t_read_buffer, OXTRangeMake(t_initial_length, UINDEX_MAX), &t_last_codeunits)
                        || !OXTStringAppend(x_buffer, *t_last_codeunits))
                {
                    r_stat = IO_ERROR;
                    return false;
                }

                r_new_boundary = OXTStringGetLength(x_buffer);

                // In case we came across EOF before the char is finished, we want to had the codepoints that have been read
                if (r_new_boundary != p_last_boundary)
                {
                    // EOF is actually not encountered.
                    if (r_stat == IO_EOF)
                        r_stat = IO_NORMAL;
                    break;
                }
                else
                    return false;
            }

            // OXT-Beyond: both halves of a codepoint of UTF-16, as the other encodings
            //   give it. A half was taken for the start of a new char, so an emoji
            //   and its skin colour came apart.
            if (t_codeunit_read == 1
                    && OXTUnicodeCodepointIsHighSurrogate(OXTStringGetCharAtIndex(*t_read_buffer, OXTStringGetLength(*t_read_buffer) - 1)))
            {
                OXTFilesBytesRead t_bytes;
                uindex_t t_length = OXTStringGetLength(*t_read_buffer);
                uint4 t_next_read = OXTFilesExecPerformReadCodeUnit(ctxt, p_index, p_encoding, p_empty_allowed, x_duration, x_stream, *t_read_buffer, t_bytes, r_stat);
                if (t_next_read == 1
                        && OXTUnicodeCodepointIsLowSurrogate(OXTStringGetCharAtIndex(*t_read_buffer, t_length)))
                {
                    t_codeunit_read = 2;
                    x_behind . Add(t_bytes . bytes, t_bytes . count);
                }
                else if (t_next_read != 0)
                {
                    // (a first half alone: what follows it is a codepoint of its own)
                    if (!OXTStringRemove(*t_read_buffer, OXTRangeMake(t_length, t_next_read)))
                    {
                        r_stat = IO_ERROR;
                        return false;
                    }
                    OXTFilesPutBack(x_stream, t_bytes . bytes, t_bytes . count);
                }
            }

            OXTRange t_cu_range, t_char_range;
            t_cu_range = OXTRangeMake(0, OXTStringGetLength(*t_read_buffer));
            if (!OXTStringUnmapIndices(*t_read_buffer, kOXTCharChunkTypeGrapheme, t_cu_range, t_char_range))
            {
                r_stat = IO_ERROR;
                return false;
            }

            // OXT-Beyond: something has to come before it. (The codeunits of a number that
            //   is too high for a codepoint are not one char, but nothing is before them.)
            if (t_char_range . length > 1
                    && OXTStringGetLength(*t_read_buffer) > t_codeunit_read)
            {
                // We append the reading buffer MINUS the initial codeunits
                OXTAutoStringRef t_new_codeunits;
                if (!OXTStringCopySubstring(*t_read_buffer, OXTRangeMake(t_initial_length, UINDEX_MAX), &t_new_codeunits)
                        || !OXTStringAppend(x_buffer, *t_new_codeunits))
                {
                    r_stat = IO_ERROR;
                    return false;
                }
                
                // The last codeunit is now on part of a new character:
                //  we can end here the loop, and appendmust end now the loop and mark the position
                r_new_boundary = OXTStringGetLength(x_buffer) - t_codeunit_read;

                // OXT-Beyond: this one can be read yet, also when the text ended in the
                //   middle of it
                if (r_stat == IO_EOF)
                    r_stat = IO_NORMAL;
                break;
            }
        }
    }
        break;

    default:
        r_stat = IO_ERROR;
        return false;
    }

    return true;
}

// Gives the bytes that were read last back to the stream, so that they are read
// again. (One at a time, the last one first: a pipe cannot go back by itself.) A
// file that takes nothing back goes to where they are.
static void OXTFilesPutBack(IO_handle p_stream, const byte_t *p_bytes, uint4 p_count)
{
    uint4 t_left;
    t_left = p_count;
    while (t_left > 0 && OXTS_putback((char)p_bytes[t_left - 1], p_stream) == IO_NORMAL)
        t_left--;

    if (t_left == p_count && p_count > 0)
        OXTS_seek_cur(p_stream, -(int64_t)p_count);
}

/*
 *  This function comes to read an unpredictable amount of bytes for the number of units asked,
 *  depending of the encoding in use and of the way the characters are encoded
 */
void OXTFilesExecPerformReadUnicodeFor(OXTExecContext& ctxt, IO_handle p_stream, int4 p_index, int p_unit_type, uint4 p_count, double p_max_wait, int p_time_units, intenum_t p_encoding, OXTStringRef &r_output, IO_stat &r_stat)
{
    real8 t_duration = p_max_wait;
    switch (p_time_units)
    {
    case F_MILLISECS:
        t_duration /= 1000.0;
        break;
    case F_TICKS:
        t_duration /= 60.0;
        break;
    default:
        break;
    }

    if (p_unit_type < FU_CHARACTER
            || p_unit_type > FU_CODEUNIT)
    {
        r_stat = IO_ERROR;
        return;
    }

    OXTAutoStringRef t_output;
    OXTMust(OXTStringCreateMutable(0, &t_output));
    OXTFilesBytesRead t_behind;

    uint4 t_last_char_boundary = 0;
    uint4 t_progress = 0;
    // OXT-Beyond: nothing goes wrong when nothing is asked for (for 0 chars,
    //   this was never set, and the result was what was in memory there)
    IO_stat t_stat = IO_NORMAL;

    while (t_progress < p_count)
    {
        uint4 t_new_boundary = 0;
        // SN-2014-06-18 [[ Bug 12538 ]] Read from process until empty
        // We need to allow a reading to return nothing, without being stuck in a waiting loop for data
        if (!OXTFilesExecPerformReadChunk(ctxt, p_index, p_encoding, false, p_unit_type, t_last_char_boundary, t_duration, p_stream, *t_output, t_behind, t_new_boundary, t_stat))
            // An error occurred during the reading
            break;

        // Update the position of the last char boundary
        t_last_char_boundary = t_new_boundary;

        // OXT-Beyond: (one of UTF-8 or UTF-32 that is two codeunits comes at once)
        if (p_unit_type == FU_CODEUNIT)
            t_progress = t_new_boundary;
        else
            ++t_progress;
    }

    // OXT-Beyond: where a char ends is seen when the next one has begun. That one
    //   was dropped, so each read left out a letter of the text.
    OXTFilesPutBack(p_stream, t_behind . bytes, t_behind . count);

    if (!OXTStringCopySubstring(*t_output, OXTRangeMake(0, t_last_char_boundary), r_output))
        r_stat = IO_ERROR;
    else
        r_stat = t_stat;
}

// Reads the LF of a CR LF, if there is one: anything else stays in the stream.
// OXT-Beyond: with all of its bytes. One was read in every encoding, so after a
//   CR LF in UTF-16 or UTF-32 all of the text that followed was read a byte off,
//   and came out as other letters (a line at a time, a text file of Windows).
static bool OXTFilesReadLineFeed(IO_handle p_stream, intenum_t p_encoding)
{
    uint4 t_size;
    switch (p_encoding)
    {
    case kOXTFileEncodingUTF16:
    case kOXTFileEncodingUTF16LE:
    case kOXTFileEncodingUTF16BE:
        t_size = 2;
        break;
    case kOXTFileEncodingUTF32:
    case kOXTFileEncodingUTF32LE:
    case kOXTFileEncodingUTF32BE:
        t_size = 4;
        break;
    default:
        t_size = 1;
        break;
    }

    byte_t t_bytes[4];
    uint4 t_read = 0;
    OXTS_readall(t_bytes, t_size, p_stream, t_read);

    OXTAutoStringRef t_char;
    if (t_read == t_size
            && OXTStringCreateWithBytes(t_bytes, t_size, OXTS_file_to_string_encoding((OXTFileEncodingType)p_encoding), false, &t_char)
            && OXTStringIsEqualToCString(*t_char, "\n", kOXTStringOptionCompareExact))
        return true;

    OXTFilesPutBack(p_stream, t_bytes, t_read);
    return false;
}

void OXTFilesExecPerformReadTextUntil(OXTExecContext& ctxt, IO_handle p_stream, int4 p_index, uint4 p_count, const OXTStringRef p_sentinel, Boolean words, double p_max_wait, int p_time_units, intenum_t p_encoding, OXTStringRef &r_output, IO_stat &r_stat)
{
	real8 t_duration = p_max_wait;
	switch (p_time_units)
	{
	case F_MILLISECS:
		t_duration /= 1000.0;
		break;
	case F_TICKS:
		t_duration /= 60.0;
		break;
	default:
		break;
	}

    OXTAutoStringRef t_output;
    OXTMust(OXTStringCreateMutable(0, &t_output));

    // We don't accept binary or badly processed files
    if (p_encoding == kOXTFileEncodingText
            || p_encoding == kOXTFileEncodingBinary)
    {
        r_stat = IO_ERROR;
        return;
    }

    uint4 t_last_char_boundary = 0;
    Boolean doingspace = True;
    IO_stat t_stat = IO_NORMAL;

    OXTAutoStringRef t_norm_sent;
    if (!OXTStringNormalizedCopyNFC(p_sentinel, &t_norm_sent))
    {
        r_stat = IO_ERROR;
        return;
    }

    OXTAutoArray<unichar_t> t_norm_buf;
    OXTFilesBytesRead t_behind;
    
    // SN-2014-06-18 [[ Bug 12538 ]] Read from process until empty
    // We want to shortcut the waiting loop in case we accept that the reading returns empty
    bool t_empty_allowed;
    t_empty_allowed = OXTStringIsEmpty(p_sentinel);

    while (p_count)
    {
        uint4 t_new_char_boundary = 0;
        if (!OXTFilesExecPerformReadChunk(ctxt, p_index, p_encoding, t_empty_allowed, FU_CODEPOINT, t_last_char_boundary, t_duration, p_stream, *t_output, t_behind, t_new_char_boundary, t_stat))
            // error occurred while reading a codepoint
            break;

        if (words)
        {
            if (doingspace)
            {
                if (!OXTUnicodeIsWhitespace(OXTStringGetCharAtIndex(*t_output, t_last_char_boundary)))
                    doingspace = False;
            }
            else
                if (OXTUnicodeIsWhitespace(OXTStringGetCharAtIndex(*t_output, t_last_char_boundary)))
                {
                    --p_count;
                    doingspace = True;
                }
        }
        else if (!OXTStringIsEmpty(*t_norm_sent))
        {
            // Normalise the character read and append it to the normalised buffer
            // (Each codeunit was at least a byte: a damaged letter can be several)
            unichar_t t_chunk[sizeof(t_behind . bytes)];
            OXTRange t_chunk_range = OXTRangeMakeMinMax(t_last_char_boundary, t_new_char_boundary);
            OXTAssert(t_chunk_range . length <= ELEMENTS(t_chunk));
            OXTStringGetChars(*t_output, t_chunk_range, t_chunk);
            OXTAutoArray<unichar_t> t_norm_chunk;

            // Append the normalised chunk read to the normalised buffer
            uint4 t_previous_size = t_norm_buf . Size();
            if (!OXTUnicodeNormaliseNFC(t_chunk, t_chunk_range . length, t_norm_chunk . PtrRef(), t_norm_chunk . SizeRef()) ||
                !t_norm_buf . Extend(t_previous_size + t_norm_chunk . Size()))
            {
                t_last_char_boundary = t_new_char_boundary;
                t_stat = IO_ERROR;
                break;
            }
            memcpy(t_norm_buf . Ptr() + t_previous_size, t_norm_chunk . Ptr(), t_norm_chunk . Size() * sizeof(unichar_t));

            uint4 i = OXTStringGetLength(*t_norm_sent) - 1;
            uint4 j = t_norm_buf . Size() - 1;

            while (i && j && t_norm_buf[j] == OXTStringGetCharAtIndex(*t_norm_sent, i))
            {
                i--;
                j--;
            }
            if (i == 0 && t_norm_buf[j] == OXTStringGetCharAtIndex(*t_norm_sent, 0))
                --p_count;
            else if (OXTStringGetCharAtIndex(*t_norm_sent, 0) == '\n' && t_norm_buf[j] == '\r')
            {
                // MW-2008-08-15: [[ Bug 6580 ]] This clause looks ahead for CR LF sequences
                //   if we have just enp_countered CR. However, it was previousy using OXTS_seek_cur
                //   to retreat, which *doesn't* work for process p_streams.
                if (OXTStringGetLength(*t_norm_sent) == 1)
                {
                    if (t_new_char_boundary != OXTStringGetLength(*t_output))
                    {
                        // We already have the next char loaded
                        // If it's a '\n', we remove it
                        if (OXTStringGetCharAtIndex(*t_output, t_new_char_boundary) == '\n')
                            OXTMust(OXTStringRemove(*t_output, OXTRangeMake(t_new_char_boundary, 1)));
                    }
                    else if (OXTFilesReadLineFeed(p_stream, p_encoding))
                    {
                        // Reaching that point, we want to change the last char of the buffer (being a lone <CR>) to an LF
                        // (Neither this nor the one above needs memory: the text gets no longer)
                        OXTMust(OXTStringReplace(*t_output, OXTRangeMake(t_last_char_boundary, 1), OXTSTR("\n")));
                    }
                }
                --p_count;
            }
        }
        // Update the position of the last char boundary
        t_last_char_boundary = t_new_char_boundary;
    }

    // We need to discard any char read over the actual amount needed
    // OXT-Beyond: it goes back to the stream, where it was lost. (Only behind the first
    //   half of a pair is anything read too far here.)
    OXTFilesPutBack(p_stream, t_behind . bytes, t_behind . count);
    if (!OXTStringCopySubstring(*t_output, OXTRangeMake(0, t_last_char_boundary), r_output))
        r_stat = IO_ERROR;
    else
        r_stat = t_stat;
}

void OXTFilesExecPerformReadBinaryUntil(OXTExecContext& ctxt, IO_handle stream, int4 p_index, uint4 p_count, const OXTStringRef p_sentinel, Boolean words, double p_max_wait, int p_time_units, OXTDataRef &r_output, IO_stat &r_stat)
{
	real8 t_duration = p_max_wait;
	switch (p_time_units)
	{
	case F_MILLISECS:
		t_duration /= 1000.0;
		break;
	case F_TICKS:
		t_duration /= 60.0;
		break;
	default:
		break;
	}

	uint4 tsize;
	tsize = BUFSIZ;
	OXTAutoByteArray t_buffer;
	OXTMust(t_buffer.New(BUFSIZ));

	uint4 fullsize;
	if (OXTStringGetLength(p_sentinel) == 0)
		fullsize = BUFSIZ;
	else
		fullsize = 1;

	uint4 endcount = OXTStringGetLength(p_sentinel) - 1;
	
	uint4 size = 0;
    Boolean doingspace = True;
	while (True)
	{
		uint4 rsize = fullsize;
		if (size + rsize > tsize)
		{
			if (tsize > UINT32_MAX - BUFSIZ || !t_buffer.Extend(tsize + BUFSIZ))
			{
				// (What was read so far is the script's)
				r_stat = IO_ERROR;
				break;
			}
			tsize += BUFSIZ;
		}
		r_stat = OXTS_readall(t_buffer.Bytes() + size, rsize, stream, rsize);
		size += rsize;
		if (rsize < fullsize)
		{
			// MW-2010-10-25: [[ Bug 4022 ]] If we are reading from a process and we didn't
			//   get as much data as we wanted then do a sweep.
			if (p_index != -1)
				OXTS_checkprocesses();

			if (OXTStringGetLength(p_sentinel) == 0
			        || ((r_stat == IO_ERROR || r_stat == IO_EOF)
			            && (p_index == -1 || OXTprocesses[p_index].pid == 0)))
			{
				r_stat = IO_EOF;
				break;
			}
			t_duration -= READ_INTERVAL;
			if (t_duration <= 0)
			{
				r_stat = IO_TIMEOUT;
				break;
			}
			else
				if (OXTscreen->wait(READ_INTERVAL, False, True))
				{
					ctxt . LegacyThrow(EE_READ_ABORT);
					r_stat = IO_ERROR;
					return;
				}
		}
		else
		{
			if (words)
			{
				if (doingspace)
				{
					if (!isspace(t_buffer.Bytes()[size - 1]))
						doingspace = False;
				}
				else
					if (isspace(t_buffer.Bytes()[size - 1]))
                    {
						if (--p_count == 0)
							break;
						else
							doingspace = True;
                    }
			}
			else
			{
				if (OXTStringGetLength(p_sentinel) != 0)
				{
					uint4 i = endcount;
					uint4 j = size - 1;
                    while (i && j && t_buffer.Bytes()[j] == OXTStringGetNativeCharAtIndex(p_sentinel, i))
					{
						i--;
						j--;
					}
					if (i == 0 && (t_buffer.Bytes()[j] == OXTStringGetNativeCharAtIndex(p_sentinel, 0)))
					{
						if (--p_count == 0)
							break;
					}
				}
			}
		}
	}
    // AL-2014-06-12: [[ Bug 12195 ]] If the encoding is binary, return the bytes read as data
	if (size == 0)
		r_output = OXTValueRetain(kOXTEmptyData);
	else
	{
		// (The data takes the buffer as it is: there is no second one)
		t_buffer.Shrink(size);
		if (!t_buffer.CreateDataAndRelease(r_output))
			r_stat = IO_ERROR;
	}
}

static void OXTFilesReadComplete(OXTExecContext& ctxt, OXTValueRef p_output, IO_stat p_stat, Boolean t_textmode)
{
	switch (p_stat)
	{
	case IO_ERROR:
		ctxt . SetTheResultToStaticCString("error reading file");
		break;
	case IO_EOF:
		ctxt . SetTheResultToStaticCString("eof");
		break;
	case IO_TIMEOUT:
		ctxt . SetTheResultToStaticCString("timed out");
		break;
	default:
		ctxt . SetTheResultToEmpty();
		break;
    }

    if (p_output != nil)
    {
        if (t_textmode)
        {
            OXTAutoStringRef t_output;
            if (!OXTStringNormalizeLineEndings((OXTStringRef)p_output, 
                                              kOXTStringLineEndingStyleLF, 
                                              kOXTStringLineEndingOptionNormalizePSToLineEnding |
                                              kOXTStringLineEndingOptionNormalizeLSToVT, 
                                              &t_output, 
                                              nullptr))
            {
                ctxt . SetItToEmpty();
                ctxt . SetTheResultToStaticCString("error normalizing line endings");
            }
            else
            {
                ctxt . SetItToValue(*t_output);
            }
        }
        else
        {
            ctxt . SetItToValue((OXTDataRef)p_output);
        }
    }
    else
        ctxt . SetItToEmpty();
}

void OXTFilesExecReadUntil(OXTExecContext& ctxt, IO_handle p_stream, index_t p_index, OXTStringRef p_sentinel, double p_max_wait, int p_time_units, intenum_t p_encoding, OXTValueRef &r_output, IO_stat &r_stat)
{
	OXTStringRef t_sentinel = p_sentinel != nil ? p_sentinel : OXTSTR("end");

	// MW-2009-11-03: [[ Bug 8402 ]] Use a different stream array, depending on what
	//   type of stream we are reading from.
    if (p_encoding == kOXTFileEncodingBinary)
        OXTFilesExecPerformReadBinaryUntil(ctxt, p_stream, p_index, 1, t_sentinel, False, p_max_wait, p_time_units, (OXTDataRef&)r_output, r_stat);
	else
        OXTFilesExecPerformReadTextUntil(ctxt, p_stream, p_index, 1, t_sentinel, False, p_max_wait, p_time_units, p_encoding, (OXTStringRef &)r_output, r_stat);
}

void OXTFilesExecReadFor(OXTExecContext& ctxt, IO_handle p_stream, index_t p_index, uint4 p_count, int p_unit_type, double p_max_wait, int p_time_units, intenum_t p_encoding, OXTValueRef &r_output, IO_stat &r_stat)
{
	OXTStringRef t_sentinel;
    Boolean t_words;

	switch (p_unit_type)
	{
	case FU_LINE:
		t_sentinel = OXTSTR("\n");
        t_words = False;
		break;
	case FU_ITEM:
		t_sentinel = OXTSTR(",");
        t_words = False;
		break;
	case FU_WORD:
		t_sentinel = OXTSTR(" ");
        t_words = True;
        break;
    default:
        if (p_encoding == kOXTFileEncodingNative || p_encoding == kOXTFileEncodingBinary)
            OXTFilesExecPerformReadFixedFor(ctxt, p_stream, p_index, p_unit_type, p_count, p_max_wait, p_time_units, p_encoding, r_output, r_stat);
        else
            OXTFilesExecPerformReadUnicodeFor(ctxt, p_stream, p_index, p_unit_type, p_count, p_max_wait, p_time_units, p_encoding, (OXTStringRef&)r_output, r_stat);

        return;
	}

    if (p_encoding == kOXTFileEncodingBinary)
        OXTFilesExecPerformReadBinaryUntil(ctxt, p_stream, p_index, p_count, t_sentinel, t_words, p_max_wait, p_time_units, (OXTDataRef&)r_output, r_stat);
    else
        OXTFilesExecPerformReadTextUntil(ctxt, p_stream, p_index, p_count, t_sentinel, t_words, p_max_wait, p_time_units, p_encoding, (OXTStringRef&)r_output, r_stat);
}

void OXTFilesExecReadFromStdin(OXTExecContext& ctxt, OXTStringRef p_sentinel, uint4 p_count, int p_unit_type, double p_max_wait, int p_time_units, uint2 p_repeat_form)
{
	IO_stat t_stat = IO_NORMAL;
	OXTAutoValueRef t_output;

#ifndef _SERVER
	if (OXTStartupHasUI() && OXTS_isinteractiveconsole(0))
	{
		ctxt . SetTheResultToStaticCString("eof");
		ctxt . SetItToValue(kOXTEmptyString);
		return;
	}
	else
#endif

	switch (p_repeat_form)
	{
	case RF_FOR:
        OXTFilesExecReadFor(ctxt, IO_stdin, -1, p_count, p_unit_type, p_max_wait, p_time_units, kOXTFileEncodingNative, &t_output, t_stat);
		break;
	case RF_UNTIL:
        OXTFilesExecReadUntil(ctxt, IO_stdin, -1, p_sentinel, p_max_wait, p_time_units, kOXTFileEncodingNative, &t_output, t_stat);
		break;
	default:
		break;
	}
    OXTFilesReadComplete(ctxt, *t_output, t_stat, True);
}

void OXTFilesExecReadFromStdinFor(OXTExecContext& ctxt, uint4 p_count, int p_unit_type, double p_max_wait, int p_time_units)
{
	OXTFilesExecReadFromStdin(ctxt, nil, p_count, p_unit_type, p_max_wait, p_time_units, RF_FOR);
}

void OXTFilesExecReadFromStdinUntil(OXTExecContext& ctxt, OXTStringRef p_sentinel, double p_max_wait, int p_time_units)
{
	OXTFilesExecReadFromStdin(ctxt, p_sentinel, 0, 0, p_max_wait, p_time_units, RF_UNTIL);
}

void OXTFilesExecReadGetStream(OXTExecContext& ctxt, OXTNameRef p_name, bool p_is_end, int64_t p_at, bool p_has_at, IO_handle &r_stream, intenum_t &r_encoding, IO_stat &r_stat)
{
	uindex_t t_index;
	if (!find_open_file(p_name, t_index) || s_open_files[t_index] . mode == OM_APPEND
	        || s_open_files[t_index] . mode == OM_WRITE)
	{
		ctxt . SetTheResultToStaticCString("file is not open for read");
		return;
	}
	r_stream = s_open_files[t_index] . ihandle;
    r_encoding = s_open_files[t_index] . encoding;

	if (p_has_at)
    {
		if (p_is_end)
			r_stat = OXTS_seek_end(r_stream, p_at);
		else
			r_stat = OXTS_seek_set(r_stream, p_at);
	}
    else
        OXTS_sync(r_stream);
}

void OXTFilesExecReadFromFileOrDriverFor(OXTExecContext& ctxt, bool p_driver, bool p_is_end, OXTNameRef p_file, int64_t p_at, bool p_has_at, uint4 p_count, int p_unit_type, double p_max_wait, int p_time_units)
{
	IO_handle t_stream = NULL;
    OXTFileEncodingType t_encoding;
	IO_stat t_stat = IO_NORMAL;
	
    OXTFilesExecReadGetStream(ctxt, p_file, p_is_end, p_at, p_has_at, t_stream, (intenum_t&)t_encoding, t_stat);
	
	if (t_stream == NULL)
		return;

	if (t_stat != IO_NORMAL)
	{	
		ctxt . SetTheResultToStaticCString("error seeking in file");
		return;
	}

	OXTAutoValueRef t_output;

    OXTFilesExecReadFor(ctxt, t_stream, -1, p_count, p_unit_type, p_max_wait, p_time_units, t_encoding, &t_output, t_stat);
    OXTFilesReadComplete(ctxt, *t_output, t_stat, t_encoding != kOXTFileEncodingBinary);

#if !defined _WIN32 && !defined _MACOSX
	OXTS_sync(t_stream);
#endif
}

void OXTFilesExecReadFromFileOrDriverUntil(OXTExecContext& ctxt, bool p_driver, bool p_is_end, OXTNameRef p_file, OXTStringRef p_sentinel, int64_t p_at, bool p_has_at, double p_max_wait, int p_time_units)
{
	IO_handle t_stream = NULL;
    OXTFileEncodingType t_encoding;
	IO_stat t_stat = IO_NORMAL;
	
    OXTFilesExecReadGetStream(ctxt, p_file, p_is_end, p_at, p_has_at, t_stream, (intenum_t&)t_encoding, t_stat);
	
	if (t_stream == NULL)
		return;

	if (t_stat != IO_NORMAL)
	{	
		ctxt . SetTheResultToStaticCString("error seeking in file");
		return;
	}
	
    OXTValueRef t_output;
    t_output = nil;
	// ("until not empty" has no text: OXTFilesExecReadUntil knows that form)
	if (p_sentinel != nil && OXTStringGetLength(p_sentinel) == 1 && OXTStringGetNativeCharAtIndex(p_sentinel, 0) == '\004')
	{
		OXTAutoDataRef t_data;
        t_stat = IO_read_to_eof(t_stream, &t_data);

        if (t_stat == IO_NORMAL)
        {
            t_stat = IO_EOF;
            
            if (t_encoding != kOXTFileEncodingBinary)
            {
                if (!OXTStringCreateWithBytes(OXTDataGetBytePtr(*t_data), OXTDataGetLength(*t_data), OXTS_file_to_string_encoding(t_encoding), false, (OXTStringRef&)t_output))
                    t_stat = IO_ERROR;
            }
            else
                t_output = OXTValueRetain(*t_data);
        }
	}
    else
    {
        OXTFilesExecReadUntil(ctxt, t_stream, -1, p_sentinel, p_max_wait, p_time_units, t_encoding, t_output, t_stat);
    }
    
    OXTFilesReadComplete(ctxt, t_output, t_stat, t_encoding != kOXTFileEncodingBinary);
    OXTValueRelease(t_output);

#if !defined _WIN32 && !defined _MACOSX
	OXTS_sync(t_stream);
#endif
}

void OXTFilesExecReadFromFileOrDriverFor(OXTExecContext& ctxt, bool p_driver, OXTNameRef p_file, uint4 p_count, int p_unit_type, double p_max_wait, int p_time_units)
{
	OXTFilesExecReadFromFileOrDriverFor(ctxt, p_driver, false, p_file, 0, false, p_count, p_unit_type, p_max_wait, p_time_units);
}

void OXTFilesExecReadFromFileOrDriverUntil(OXTExecContext& ctxt, bool p_driver, OXTNameRef p_file, OXTStringRef p_sentinel, double p_max_wait, int p_time_units)
{
	OXTFilesExecReadFromFileOrDriverUntil(ctxt, p_driver, false, p_file, p_sentinel, 0, false, p_max_wait, p_time_units);
}

void OXTFilesExecReadFromFileOrDriverAtFor(OXTExecContext& ctxt, bool p_driver, OXTNameRef p_file, int64_t p_at, uint4 p_count, int p_unit_type, double p_max_wait, int p_time_units)
{
	OXTFilesExecReadFromFileOrDriverFor(ctxt, p_driver, false, p_file, p_at, true, p_count, p_unit_type, p_max_wait, p_time_units);
}

void OXTFilesExecReadFromFileOrDriverAtUntil(OXTExecContext& ctxt, bool p_driver, OXTNameRef p_file, int64_t p_at, OXTStringRef p_sentinel, double p_max_wait, int p_time_units)
{
	OXTFilesExecReadFromFileOrDriverUntil(ctxt, p_driver, false, p_file, p_sentinel, p_at, true, p_max_wait, p_time_units);
}

void OXTFilesExecReadFromFileOrDriverAtEndFor(OXTExecContext& ctxt, bool p_driver, OXTNameRef p_file, int64_t p_at, uint4 p_count, int p_unit_type, double p_max_wait, int p_time_units)
{
	OXTFilesExecReadFromFileOrDriverFor(ctxt, p_driver, true, p_file, p_at, true, p_count, p_unit_type, p_max_wait, p_time_units);
}

void OXTFilesExecReadFromFileOrDriverAtEndUntil(OXTExecContext& ctxt, bool p_driver, OXTNameRef p_file, int64_t p_at, OXTStringRef p_sentinel, double p_max_wait, int p_time_units)
{
	OXTFilesExecReadFromFileOrDriverUntil(ctxt, p_driver, true, p_file, p_sentinel, p_at, true, p_max_wait, p_time_units);
}

void OXTFilesExecReadFromProcess(OXTExecContext& ctxt, OXTNameRef p_process, OXTStringRef p_sentinel, uint4 p_count, int p_unit_type, double p_max_wait, int p_time_units, uint2 p_repeat_form)
{
	uindex_t t_index;
	if (!IO_findprocess(p_process, t_index) || OXTprocesses[t_index].mode == OM_APPEND ||
		OXTprocesses[t_index].mode == OM_WRITE || OXTprocesses[t_index].mode == OM_NEITHER)
	{
		ctxt . SetTheResultToStaticCString("process is not open for read");
		// MH-2007-05-18 [[Bug 4020]]: A read from an unopened process would throw an error, which is inconsistent with general behaviour through "the result".
		return;
	}

	IO_handle t_stream = NULL;
    intenum_t t_encoding;
	IO_stat t_stat = IO_NORMAL;
	t_stream = OXTprocesses[t_index].ihandle;
    t_encoding = OXTprocesses[t_index].encoding;
	OXTAutoValueRef t_output;

	switch (p_repeat_form)
	{
	case RF_FOR:
        OXTFilesExecReadFor(ctxt, t_stream, t_index, p_count, p_unit_type, p_max_wait, p_time_units, t_encoding, &t_output, t_stat);
		break;
	case RF_UNTIL:
    {
        // MW-2014-10-23: [[ Bug ]] Only prod the 'sentinal' if its the until case (otherwise
        //   it is nil).
        // SN-2014-10-14: [[ Bug 13658 ]] In case we want to read everything (EOF, end, empty) from a binary process,
        //  the sentinel must be empty, not Ctrl-D (0x04, which might appear in a binary data output.
        OXTAutoStringRef t_sentinel;
        if (OXTprocesses[t_index] . encoding == (Encoding_type) kOXTFileEncodingBinary &&
            OXTStringGetLength(p_sentinel) == 1 && OXTStringGetCharAtIndex(p_sentinel, 0) == 0x4)
            t_sentinel = kOXTEmptyString;
        else
            t_sentinel = p_sentinel;

        OXTFilesExecReadUntil(ctxt, t_stream, t_index, *t_sentinel, p_max_wait, p_time_units, t_encoding, &t_output, t_stat);
		break;
	}
	default:  
		break;
	}

	// OXT-Beyond: a read that ended at the end of an ended process's output
	// is noted, for the closeEndedProcesses (IO_cleanprocesses). The process
	// is found again by its stream: a script's messages may have run while
	// the read waited, and moved it in the list or closed it.
	if (t_stat == IO_EOF && t_stream != NULL)
	{
		for (uindex_t i = 0; i < OXTprocesses.GetCount(); i++)
			if (OXTprocesses[i].ihandle == t_stream)
			{
				if (OXTprocesses[i].pid == 0)
					OXTprocesses[i].read_to_end = true;
				break;
			}
	}

    OXTFilesReadComplete(ctxt, *t_output, t_stat, t_encoding != kOXTFileEncodingBinary);
}

void OXTFilesExecReadFromProcessFor(OXTExecContext& ctxt, OXTNameRef p_process, uint4 p_count, int p_unit_type, double p_max_wait, int p_time_units)
{
	OXTFilesExecReadFromProcess(ctxt, p_process, nil, p_count, p_unit_type, p_max_wait, p_time_units, RF_FOR);
}

void OXTFilesExecReadFromProcessUntil(OXTExecContext& ctxt, OXTNameRef p_process, OXTStringRef p_sentinel, double p_max_wait, int p_time_units)
{
	OXTFilesExecReadFromProcess(ctxt, p_process, p_sentinel, 0, 0, p_max_wait, p_time_units, RF_UNTIL);
}

////////////////////////////////////////////////////////////////////////////////

void OXTFilesExecWriteToStream(OXTExecContext& ctxt, IO_handle p_stream, OXTStringRef p_data, int p_unit_type, intenum_t p_encoding, IO_stat &r_stat)
{
	uint4 len = OXTStringGetLength(p_data);
	uindex_t t_data_pos;
	t_data_pos = 0;

	switch (p_unit_type)
	{
	case FU_CHARACTER:
	case FU_ITEM:
	case FU_LINE:
	case FU_WORD:
        {
            switch(p_encoding)
            {
            // OXTWrite always has FU_CHARACTER as file unit when the file is opened for 'binary write'
            case kOXTFileEncodingBinary:
            case kOXTFileEncodingNative:
                {
                    OXTAutoStringRefAsCString t_output;
                    if (!t_output . Lock(p_data))
                    {
                        r_stat = IO_ERROR;
                        break;
                    }
                    // OXT-Beyond: (its own length. That of the text is more where
                    // a character of it is several units, as an emoji is, and what
                    // is behind these chars in the memory was written too)
                    r_stat = OXTS_write(*t_output, sizeof(char), t_output . Size(), p_stream);
                    break;
                }
            case kOXTFileEncodingUTF8:
                {
                    OXTAutoStringRefAsUTF8String t_output;
                    if (!t_output . Lock(p_data))
                    {
                        r_stat = IO_ERROR;
                        break;
                    }
                    r_stat = OXTS_write(*t_output, sizeof(char), t_output . Size(), p_stream);
                    break;
                }
            case kOXTFileEncodingUTF16:
                {
                    const unichar_t *t_chars = OXTStringGetCharPtr(p_data);
                    if (t_chars == nil && len != 0)
                        r_stat = IO_ERROR;
                    else
                        r_stat = OXTS_write(t_chars, sizeof(unichar_t), len, p_stream);
                    break;
                }
            case kOXTFileEncodingUTF16LE:
            case kOXTFileEncodingUTF16BE:
            case kOXTFileEncodingUTF32:
            case kOXTFileEncodingUTF32BE:
            case kOXTFileEncodingUTF32LE:
                {
                    OXTAutoDataRef t_output;
                    if (OXTStringEncode(p_data, OXTS_file_to_string_encoding((OXTFileEncodingType)p_encoding), false, &t_output))
                        r_stat = OXTS_write(OXTDataGetBytePtr(*t_output), 1, OXTDataGetLength(*t_output), p_stream);
                    else
                        r_stat = IO_ERROR;
                    break;
                }
            default:
                r_stat = IO_ERROR;
                break;
            }
        }
		break;
	default:
		{
            r_stat = IO_NORMAL;
			// OXT-Beyond: the numbers of a list, one after the other. (The list was
			//   taken for one number, so writing it was an error.)
			while (r_stat == IO_NORMAL && t_data_pos < len)
			{
				uindex_t t_end_pos;
				if (!OXTStringFirstIndexOfChar(p_data, ',', t_data_pos, kOXTCompareExact, t_end_pos))
					t_end_pos = len;
				OXTAutoStringRef s;
				if (!OXTStringCopySubstring(p_data, OXTRangeMakeMinMax(t_data_pos, t_end_pos), &s))
				{
					r_stat = IO_ERROR;
					break;
				}
				real8 n;
				if (!OXTTypeConvertStringToReal(*s, n))
				{
					ctxt . LegacyThrow(EE_FUNCTION_NAN);
					r_stat = IO_ERROR;
					break;
				}
				t_data_pos = t_end_pos + 1;
				switch (p_unit_type)
				{
				case FU_INT1:
					r_stat = IO_write_int1(OXTRealToInteger<int1>(n), p_stream);
					break;
				case FU_INT2:
					r_stat = IO_write_int2(OXTRealToInteger<int2>(n), p_stream);
					break;
				case FU_INT4:
					r_stat = IO_write_int4(OXTRealToInteger<int4>(n), p_stream);
					break;
				case FU_INT8:
					if (n < 0)
						r_stat = IO_write_int4(-1, p_stream);
					else
						r_stat = IO_write_int4(0, p_stream);
					if (r_stat == IO_NORMAL)
						r_stat = IO_write_int4(OXTRealToInteger<int4>(n), p_stream);
					break;
				case FU_REAL4:
					r_stat = IO_write_real4((real4)n, p_stream);
					break;
				case FU_REAL8:
					r_stat = IO_write_real8(n, p_stream);
					break;
				case FU_UINT1:
					r_stat = IO_write_uint1(OXTRealToInteger<uint1>(n), p_stream);
					break;
				case FU_UINT2:
					r_stat = IO_write_uint2(OXTRealToInteger<uint2>(n), p_stream);
					break;
				case FU_UINT4:
					r_stat = IO_write_uint4(OXTRealToInteger<uint4>(n), p_stream);
					break;
				case FU_UINT8:
					r_stat = IO_write_uint4(0, p_stream);
					if (r_stat == IO_NORMAL)
						r_stat = IO_write_uint4(OXTRealToInteger<uint4>(n), p_stream);
					break;
				default:
                    r_stat = IO_ERROR;
					break;
				}
			}
			if (r_stat != IO_NORMAL)
				break;
		}
		break;
	}
}

void OXTFilesExecWriteGetStream(OXTExecContext& ctxt, OXTNameRef p_name, bool p_is_end, int64_t p_at, bool p_has_at, IO_handle &r_stream, intenum_t &r_encoding, IO_stat &r_stat)
{
	uindex_t t_index;
	if (!find_open_file(p_name, t_index) || s_open_files[t_index] . mode == OM_NEITHER ||
		s_open_files[t_index] . mode == OM_READ)
	{
		ctxt . SetTheResultToStaticCString("file is not open for write");
		return;
	}
    r_stream = s_open_files[t_index] . ohandle;
    r_encoding = s_open_files[t_index] . encoding;

	if (p_has_at)
		if (p_at < 0)
			OXTS_seek_end(r_stream, p_at);
		else
			OXTS_seek_set(r_stream, p_at);
	else if (p_is_end)
		r_stat = OXTS_seek_end(r_stream, 0);
}

void OXTFilesExecWriteToStdout(OXTExecContext& ctxt, OXTStringRef p_data, int p_unit_type)
{
	IO_stat t_stat;
    // ENCODING what encoding for STD?
    OXTFilesExecWriteToStream(ctxt, IO_stdout, p_data, p_unit_type, kOXTFileEncodingNative, t_stat);

	if (t_stat != IO_NORMAL)
		ctxt . SetTheResultToStaticCString("error writing file");
	else
		ctxt . SetTheResultToEmpty();
}
void OXTFilesExecWriteToStderr(OXTExecContext& ctxt, OXTStringRef p_data, int p_unit_type)
{
	IO_stat t_stat;
    OXTFilesExecWriteToStream(ctxt, IO_stderr, p_data, p_unit_type, kOXTFileEncodingNative, t_stat);

	if (t_stat != IO_NORMAL)
		ctxt . SetTheResultToStaticCString("error writing file");
	else
		ctxt . SetTheResultToEmpty();
}


void OXTFilesExecWriteToFileOrDriver(OXTExecContext& ctxt, OXTNameRef p_file, OXTStringRef p_data, bool p_is_end, int p_unit_type, int64_t p_at, bool p_has_at)
{
	if (!OXTNoMemoryEnsureValueIsWhole(ctxt))
		return;
	
	IO_handle t_stream = NULL;
    OXTFileEncodingType t_encoding;
	IO_stat t_stat = IO_NORMAL;
	
    OXTFilesExecWriteGetStream(ctxt, p_file, p_is_end, p_at, p_has_at, t_stream, (intenum_t&)t_encoding, t_stat);
	
	if (t_stream == NULL)
		return;

	if (t_stat != IO_NORMAL)
	{
		ctxt . SetTheResultToStaticCString("error seeking in file");
		return;
	}

    if (t_encoding != kOXTFileEncodingBinary)
    {
        OXTAutoStringRef t_text_data;
        if (!OXTStringNormalizeLineEndings(p_data, 
                                          OXTFilesTextLineEndingStyle(), 
                                          false, 
                                          &t_text_data, 
                                          nullptr))
        {
            ctxt . SetTheResultToStaticCString("error writing file");
            return;
        }
        OXTFilesExecWriteToStream(ctxt, t_stream, *t_text_data, p_unit_type, t_encoding, t_stat);
    }
    else
        OXTFilesExecWriteToStream(ctxt, t_stream, p_data, p_unit_type, t_encoding, t_stat);

	if (t_stat != IO_NORMAL)
	{
		ctxt . SetTheResultToStaticCString("error writing file");
		return;
	}

	// OXT-Beyond: a full disk is told of here, when the write goes to it. (On
	// macOS the end of it goes when the file is closed, and that tells.)
#if !defined _WIN32 && !defined _MACOSX
	if (OXTS_flush(t_stream) != IO_NORMAL)
	{
		ctxt . SetTheResultToStaticCString("error writing file");
		return;
	}
#endif

	ctxt . SetTheResultToEmpty();
}

void OXTFilesExecWriteToFileOrDriver(OXTExecContext& ctxt, OXTNameRef p_file, OXTStringRef p_data, int p_unit_type)
{
	OXTFilesExecWriteToFileOrDriver(ctxt, p_file, p_data, false, p_unit_type, 0, false);
}

void OXTFilesExecWriteToFileOrDriverAt(OXTExecContext& ctxt, OXTNameRef p_file, OXTStringRef p_data, int p_unit_type, int64_t p_at)
{
	OXTFilesExecWriteToFileOrDriver(ctxt, p_file, p_data, false, p_unit_type, p_at, true);
}

void OXTFilesExecWriteToFileOrDriverAtEnd(OXTExecContext& ctxt, OXTNameRef p_file, OXTStringRef p_data, int p_unit_type)
{
	OXTFilesExecWriteToFileOrDriver(ctxt, p_file, p_data, true, p_unit_type, 0, false);
}

// The encoding "write to process" puts the text into.
//
// A process keeps the file encoding it was opened with (kOXTFileEncoding...,
// "text" already turned into kOXTFileEncodingNative), and
// OXTFilesExecWriteToStream takes a file encoding. Until rc.6.15 the write
// passed it through OXTS_file_to_string_encoding first, so the stream was
// handed a STRING encoding (kOXTStringEncoding...) read as a file encoding:
// different numbering, so the bytes depended on the platform's native
// charset. On Linux (ISO-8859-1, 3 = kOXTFileEncodingUTF16) text and binary
// writes went out as UTF-16; on macOS (MacRoman, 2 = kOXTFileEncodingUTF8)
// as UTF-8, binary data included; on Windows (1252, 1 =
// kOXTFileEncodingNative) text and binary were right. On every platform
// "UTF-8" went out as UTF-16LE (4) and "UTF-16" as native text (9). The
// read side, and write to file, always used the file encoding as it is.
//
// The one mapping kept: on macOS, native text (and plain "text") has gone to
// a process as UTF-8 since LiveCode 7, which is what macOS programs read, so
// it still does, though the dictionary says MacRoman (no breaking changes).
static intenum_t OXTFilesProcessWriteEncoding(Encoding_type p_encoding)
{
    OXTFileEncodingType t_encoding = (OXTFileEncodingType)p_encoding;
#if defined(__MACROMAN__)
    if (t_encoding == kOXTFileEncodingNative)
        return kOXTFileEncodingUTF8;
#endif
    return t_encoding;
}

void OXTFilesExecWriteToProcess(OXTExecContext& ctxt, OXTNameRef p_process, OXTStringRef p_data, int p_unit_type)
{
	if (!OXTNoMemoryEnsureValueIsWhole(ctxt))
		return;

	uindex_t t_index;
	if (!IO_findprocess(p_process, t_index)  || OXTprocesses[t_index].mode == OM_NEITHER || 
		OXTprocesses[t_index].mode == OM_READ)
	{
		ctxt . SetTheResultToStaticCString("process is not open for write");
		return;
	}

    IO_handle t_stream = OXTprocesses[t_index].ohandle;
	uint4 t_offset;
	Boolean haseof = False;
	IO_stat t_stat;
    t_stat = IO_NORMAL;

    if (OXTprocesses[t_index].encoding != EN_BINARY)
	{
		OXTAutoStringRef t_text_data;
        if (!OXTStringNormalizeLineEndings(p_data, 
                                          OXTFilesTextLineEndingStyle(),
                                          false, 
                                          &t_text_data, 
                                          nullptr))
        {
            ctxt . SetTheResultToStaticCString("error writing to process");
            return;
        }
		// MW-2004-11-17: EOD should only happen when writing to processes in text-mode
		if (OXTStringFirstIndexOfChar(*t_text_data, '\004', 0, kOXTCompareExact, t_offset))
		{
			OXTAutoStringRef t_substring;
			if (!OXTStringCopySubstring(*t_text_data, OXTRangeMake(0, t_offset), &t_substring))
			{
				ctxt . SetTheResultToStaticCString("error writing to process");
				return;
			}
			t_text_data . Reset(*t_substring);
			haseof = True;
		}
        OXTFilesExecWriteToStream(ctxt, t_stream, *t_text_data, p_unit_type, OXTFilesProcessWriteEncoding(OXTprocesses[t_index].encoding), t_stat);
	}
	else
        OXTFilesExecWriteToStream(ctxt, t_stream, p_data, p_unit_type, OXTFilesProcessWriteEncoding(OXTprocesses[t_index].encoding), t_stat);

    if (haseof)
	{
		OXTS_close(OXTprocesses[t_index].ohandle);
		OXTprocesses[t_index].ohandle = NULL;
		if (OXTprocesses[t_index].mode == OM_UPDATE)
			OXTprocesses[t_index].mode = OM_READ;
		else
			OXTprocesses[t_index].mode = OM_NEITHER;
	}
	
	if (t_stat != IO_NORMAL)
	{
		ctxt .SetTheResultToStaticCString("error writing to process");
		return;
	}

#if !defined _WIN32 && !defined _MACOSX
	if (!haseof)
		OXTS_flush(t_stream);
#endif

	ctxt . SetTheResultToEmpty();
}

////////////////////////////////////////////////////////////////////////////////

void OXTFilesExecSeekInFile(OXTExecContext& ctxt, OXTNameRef p_file, bool is_end, bool is_by, int64_t p_at)
{
	uindex_t t_index;
	if (!find_open_file(p_file, t_index)
        || (s_open_files[t_index] . ihandle == NULL && s_open_files[t_index] . ohandle == NULL))
	{
		ctxt . LegacyThrow(EE_SEEK_NOFILE);
		return;
	}

	IO_handle t_stream = s_open_files[t_index] . ihandle;
	if (t_stream == NULL)
		t_stream = s_open_files[t_index] . ohandle;
	IO_stat t_stat = IO_ERROR;
	
	if (is_end)
		t_stat = OXTS_seek_end(t_stream, p_at);
	else if (is_by)
		t_stat = OXTS_seek_cur(t_stream, p_at);
	else
		t_stat = OXTS_seek_set(t_stream, p_at);

	if (t_stat != IO_NORMAL)
		ctxt . LegacyThrow(EE_SEEK_BADWHERE);
}

void OXTFilesExecSeekToEofInFile(OXTExecContext& ctxt, OXTNameRef p_file)
{
	OXTFilesExecSeekInFile(ctxt, p_file, true, false, 0);
}

void OXTFilesExecSeekAbsoluteInFile(OXTExecContext& ctxt, int64_t p_to, OXTNameRef p_file)
{
	if (p_to < 0)
		OXTFilesExecSeekInFile(ctxt, p_file, true, false, p_to);
	else
		OXTFilesExecSeekInFile(ctxt, p_file, false, false, p_to);
}

void OXTFilesExecSeekRelativeInFile(OXTExecContext& ctxt, int64_t p_by, OXTNameRef p_file)
{
	OXTFilesExecSeekInFile(ctxt, p_file, false, true, p_by);
}

////////////////////////////////////////////////////////////////////////////////

void OXTFilesExecCreateFolder(OXTExecContext& ctxt, OXTStringRef p_filename)
{
	if (!ctxt . EnsureDiskAccessIsAllowed())
		return;
	
	if (!OXTS_mkdir(p_filename))
		ctxt . SetTheResultToStaticCString("can't create that directory");
	else
		ctxt . SetTheResultToEmpty();
}

void OXTFilesExecCreateAlias(OXTExecContext& ctxt, OXTStringRef p_target_filename, OXTStringRef p_alias_filename)
{
	if (!ctxt . EnsureDiskAccessIsAllowed())
		return;

	if (!OXTS_createalias(p_target_filename, p_alias_filename))
		ctxt . SetTheResultToStaticCString("can't create that alias");
	else
		ctxt . SetTheResultToEmpty();
}

////////////////////////////////////////////////////////////////////////////////
typedef struct
{
	const char *token;
	int4 which;
}
ST;

// (Of the server engine too: there "kill HUP process" sent a TERM)
static ST signal_table[] = {
#if defined(_LINUX)
                               {"abrt", SIGABRT}, {"alrm", SIGALRM}, {"bus", SIGBUS}, {"chld", SIGCHLD},
                               {"cld", SIGCLD}, {"cont", SIGCONT}, {"emt", SIGBOGUS}, {"fpe", SIGFPE},
                               {"hup", SIGHUP}, {"ill", SIGILL}, {"info", SIGBOGUS}, {"int", SIGINT},
                               {"io", SIGIO}, {"iot", SIGIOT}, {"kill", SIGKILL}, {"lwp", SIGBOGUS},
                               {"phone", SIGBOGUS}, {"pipe", SIGPIPE}, {"poll", SIGPOLL}, {"prof", SIGPROF},
                               {"pwr", SIGPWR}, {"quit", SIGQUIT}, {"segv", SIGSEGV}, {"stop", SIGSTOP},
                               {"sys", SIGSYS}, {"term", SIGTERM}, {"trap", SIGTRAP}, {"tstp", SIGTSTP},
                               {"ttin", SIGTTIN}, {"ttou", SIGTTOU}, {"urg", SIGURG}, {"usr1", SIGUSR1},
                               {"usr2", SIGUSR2}, {"vtalrm", SIGVTALRM}, {"waiting", SIGBOGUS},
                               {"winch", SIGWINCH}, {"xcpu", SIGXCPU}, {"xfsz", SIGXFSZ}
#else
                               {"xfsz", 1}
#endif
                           };

int4 OXTFilesExecKillLookup(OXTStringRef p_string)
{
	uint2 size = ELEMENTS(signal_table);
	while(size--)
		if (OXTStringIsEqualToCString(p_string, signal_table[size].token, kOXTCompareCaseless))
			return signal_table[size].which;
	return SIGTERM;
}

void OXTFilesExecKillProcess(OXTExecContext& ctxt, OXTStringRef p_process, OXTStringRef p_signal)
{
	if (!ctxt . EnsureProcessIsAllowed())
		return;

	int4 t_sig = SIGTERM;
	if (p_signal != nil)
	{
		if (ctxt . ConvertToInteger(p_signal, t_sig))
			t_sig = OXTU_abs(t_sig);
		else
			t_sig = OXTFilesExecKillLookup(p_signal);
	}

	uindex_t t_index;
	OXTNewAutoNameRef t_process_name;
	if (!OXTNameCreate(p_process, &t_process_name))
	{
		ctxt . Throw();
		return;
	}
	if (IO_findprocess(*t_process_name, t_index))
	{
		if (t_sig == SIGTERM || t_sig == SIGKILL)
			OXTS_closeprocess(t_index);
		uint2 t_count = SHELL_COUNT;
		OXTS_kill(OXTprocesses[t_index].pid, t_sig);
		if (t_sig == SIGTERM || t_sig == SIGKILL)
		{
			while (--t_count)
			{
				// (The server engine hears of no process that ends: each "kill process"
				// took a second there, and the result was "process didn't die")
				OXTS_checkprocesses();
				if (OXTprocesses[t_index].pid == 0)
					break;
				if (OXTscreen->wait(SHELL_INTERVAL, False, False))
				{
					ctxt . LegacyThrow(EE_SHELL_ABORT);
					return;
				}
			}
			if (!t_count)
			{
				ctxt . SetTheResultToStaticCString("process didn't die");
				OXTprocesses[t_index].pid = 0;
			}
			IO_cleanprocesses();
		}
	}
	else
	{
		uint4 t_pid;
		if (OXTU_stoui4(p_process, t_pid) && t_pid != 0 && t_pid != OXTS_getpid())
			OXTS_kill(t_pid, t_sig);
	}
}

////////////////////////////////////////////////////////////////////////////////

void OXTFilesGetUMask(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = (uinteger_t)OXTS_getumask();
}
void OXTFilesSetUMask(OXTExecContext& ctxt, uinteger_t p_value)
{
	OXTS_setumask(p_value);
}
void OXTFilesGetFileType(OXTExecContext& ctxt, OXTStringRef& r_value)
{
	r_value = OXTValueRetain(OXTFilesFileSettings() . file_type);
}
void OXTFilesSetFileType(OXTExecContext& ctxt, OXTStringRef p_value)
{
	OXTFilesChangeFileType(p_value);
}

////////////////////////////////////////////////////////////////////////////////

void OXTFilesGetSerialControlString(OXTExecContext& ctxt, OXTStringRef& r_value)
{
	r_value = OXTValueRetain(OXTFilesFileSettings() . serial_control);
}

void OXTFilesSetSerialControlString(OXTExecContext& ctxt, OXTStringRef p_value)
{
	OXTFilesChangeSerialControl(p_value);
}

void OXTFilesGetHideConsoleWindows(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTFilesProcessSettings() . hide_console_windows;
}

void OXTFilesSetHideConsoleWindows(OXTExecContext& ctxt, bool p_value)
{
	OXTFilesChangeHideConsoleWindows(p_value);
}

// OXT-Beyond: the closeEndedProcesses, false by default. When it is true, a
// process opened for read or update that has ended, and whose output a read
// has taken to its end ("eof" in the result), leaves the openProcesses and
// the openProcessIDs, as one opened for write or neither does when it ends
// (IO_cleanprocesses).
void OXTFilesGetCloseEndedProcesses(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTFilesProcessSettings() . close_ended_processes;
}

void OXTFilesSetCloseEndedProcesses(OXTExecContext& ctxt, bool p_value)
{
	OXTFilesChangeCloseEndedProcesses(p_value);
}

// OXT-Beyond: the textLineEndings, "default" unless a script sets it. It
// chooses the line ending that text written to a file (write to a file or
// driver opened for text, put into a "file:" URL) or to a process opened for
// text ends each line with. "default" is the platform's legacy one, as it
// always was: CR on macOS, CR LF on Windows, LF on Linux and elsewhere. "lf",
// "cr" and "crlf" are that line ending on every platform. Reading text is
// unchanged: it takes any of the three.

static OXTExecEnumTypeElementInfo _kOXTFilesTextLineEndingsElementInfo[] =
{
	{ "default", 0, false },
	{ "lf", 1, false },
	{ "cr", 2, false },
	{ "crlf", 3, false },
};

static OXTExecEnumTypeInfo _kOXTFilesTextLineEndingsTypeInfo =
{
	"Files.TextLineEndings",
	sizeof(_kOXTFilesTextLineEndingsElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTFilesTextLineEndingsElementInfo
};

OXTExecEnumTypeInfo *kOXTFilesTextLineEndingsTypeInfo = &_kOXTFilesTextLineEndingsTypeInfo;

void OXTFilesGetTextLineEndings(OXTExecContext& ctxt, intenum_t& r_value)
{
	r_value = OXTFilesFileSettings() . text_line_endings;
}

void OXTFilesSetTextLineEndings(OXTExecContext& ctxt, intenum_t p_value)
{
	OXTFilesChangeTextLineEndings(p_value);
}

////////////////////////////////////////////////////////////////////////////////

void OXTFilesGetShellCommand(OXTExecContext& ctxt, OXTStringRef& r_value)
{
	r_value = OXTValueRetain(OXTFilesProcessSettings() . shell_command);
}

void OXTFilesSetShellCommand(OXTExecContext& ctxt, OXTStringRef p_value)
{
	OXTFilesChangeShellCommand(p_value);
}

void OXTFilesGetCurrentFolder(OXTExecContext& ctxt, OXTStringRef& r_value)
{
	if (!ctxt . EnsureDiskAccessIsAllowed())
		return;

	OXTS_getcurdir(r_value);
    
    if (OXTStringGetLength(r_value) != 0)
		return;

	ctxt . Throw();
}

void OXTFilesSetCurrentFolder(OXTExecContext& ctxt, OXTStringRef p_value)
{
	if (!ctxt . EnsureDiskAccessIsAllowed())
		return;
	
	if (!OXTS_setcurdir(p_value))
		ctxt . SetTheResultToStaticCString("can't open directory");
}

// MW-2011-11-24: [[ Nice Folders ]] Handle fetching of the special folder types.
// (A folder that the system doesn't have is empty)
static void OXTFilesGetSpecialFolder(OXTExecContext& ctxt, OXTNameRef p_type, OXTStringRef& r_value)
{
	if (!OXTS_getspecialfolder(p_type, r_value))
		r_value = OXTValueRetain(kOXTEmptyString);
	ctxt . SetTheResultToEmpty();
}

void OXTFilesGetEngineFolder(OXTExecContext& ctxt, OXTStringRef& r_value)
{
	OXTFilesGetSpecialFolder(ctxt, OXTN_engine, r_value);
}

void OXTFilesGetHomeFolder(OXTExecContext& ctxt, OXTStringRef& r_value)
{
	OXTFilesGetSpecialFolder(ctxt, OXTN_home, r_value);
}

void OXTFilesGetDocumentsFolder(OXTExecContext& ctxt, OXTStringRef& r_value)
{
	OXTFilesGetSpecialFolder(ctxt, OXTN_documents, r_value);
}

void OXTFilesGetDesktopFolder(OXTExecContext& ctxt, OXTStringRef& r_value)
{
	OXTFilesGetSpecialFolder(ctxt, OXTN_desktop, r_value);
}

void OXTFilesGetTemporaryFolder(OXTExecContext& ctxt, OXTStringRef& r_value)
{
	OXTFilesGetSpecialFolder(ctxt, OXTN_temporary, r_value);
}

////////////////////////////////////////////////////////////////////////////////

void OXTFilesGetFiles(OXTExecContext& ctxt, OXTStringRef& r_value)
{
	if (ctxt . EnsureDiskAccessIsAllowed())
	{
		OXTAutoListRef t_list;
		if (OXTS_getentries(nil, true, false, false, &t_list) && OXTListCopyAsString(*t_list, r_value))
			return;

		ctxt . Throw();
	}
}

void OXTFilesGetDetailedFiles(OXTExecContext& ctxt, OXTStringRef& r_value)
{
	if (ctxt . EnsureDiskAccessIsAllowed())
	{
		OXTAutoListRef t_list;
		if (OXTS_getentries(nil, true, true, false, &t_list) && OXTListCopyAsString(*t_list, r_value))
			return;

		ctxt . Throw();
	}
}

void OXTFilesGetFolders(OXTExecContext& ctxt, OXTStringRef& r_value)
{
	if (ctxt . EnsureDiskAccessIsAllowed())
	{
		OXTAutoListRef t_list;
		if (OXTS_getentries(nil, false, false, false, &t_list) && OXTListCopyAsString(*t_list, r_value))
			return;

		ctxt . Throw();
	}
}

void OXTFilesGetDetailedFolders(OXTExecContext& ctxt, OXTStringRef& r_value)
{
	if (ctxt . EnsureDiskAccessIsAllowed())
	{
		OXTAutoListRef t_list;
		if (OXTS_getentries(nil, false, true, false, &t_list) && OXTListCopyAsString(*t_list, r_value))
			return;

		ctxt . Throw();
	}
}
