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

#include "foundation-legacy.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "osspec.h"
#include "util.h"
#include "startup.h"
#include "mode_installer.h"

#include <stdio.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>
#include <elf.h>

////////////////////////////////////////////////////////////////////////////////

typedef bool (*OXTSystemListProcessesCallback)(void *context, uint32_t id, OXTStringRef path, OXTStringRef description);
typedef bool (*OXTSystemListProcessModulesCallback)(void *context, OXTStringRef path);

////////////////////////////////////////////////////////////////////////////////

// This call is primarily designed to be used by the plugin installer. As this
// is generally installed 'per-user', we simply scan '/proc' for processes owned
// by the calling user.
bool OXTSystemListProcesses(OXTSystemListProcessesCallback p_callback, void* p_context)
{
	bool t_success;
	t_success = true;

	DIR *t_dir;
	t_dir = nil;
	if (t_success)
	{
		t_dir = opendir("/proc");
		if (t_dir == nil)
			t_success = false;
	}

	if (t_success)
	{
		dirent *t_entry;
		while(t_success)
		{
			// Fetch the next entry
			t_entry = readdir(t_dir);
			if (t_entry == nil)
				break;

			// Work out if the entry is a process id
			int32_t t_pid;
            OXTAutoStringRef t_dname;
            /* UNCHECKED */ OXTStringCreateWithCString(t_entry -> d_name, &t_dname);
			if (!OXTU_strtol(*t_dname, t_pid))
				continue;

			// Work out the full path ("/proc/<int>") and stat so we can
			// check ownership.
			char t_path[6 + I4L + 1];
			struct stat64 t_stat;
			snprintf(t_path, sizeof(t_path), "/proc/%u", t_pid);
			stat64(t_path, &t_stat);
			if (t_stat . st_uid != getuid())
				continue;

			// We have a viable process to report. First fetch its path
            OXTAutoStringRef t_exe_link, t_exe_path;
            /* UNCHECKED */ OXTStringFormat(&t_exe_link, "/proc/%u/exe", t_pid);
			if (!OXTS_resolvepath(*t_exe_link, &t_exe_path))
			{
				t_success = false;
				break;
			}

			// Next fetch its 'description' from the first line of the status
			// file.
			char t_status_file[6 + I4L + 7 + 1];
			char t_status[256];
			FILE *t_stream;
			snprintf(t_status_file, sizeof(t_status_file), "/proc/%u/status", t_pid);
			t_stream = fopen(t_status_file, "r");
			if (t_stream != nil)
			{
				if (fgets(t_status, 256, t_stream) != nil)
				{
					char *t_tab;
					t_tab = strchr(t_status, '\t');
					if (t_tab != nil)
						OXTMemoryMove(t_status, t_tab + 1, OXTCStringLength(t_tab + 1));
				}
				else
					t_status[0] = '\0';
				fclose(t_stream);
			}
			else
				t_status[0] = '\0';

            OXTAutoStringRef t_status_str;
            /* UNCHECKED */ OXTStringCreateWithSysString(t_status, &t_status_str);
			t_success = p_callback(p_context, t_pid, *t_exe_path, *t_status_str);
		}
	}

	if (t_dir != nil)
		closedir(t_dir);

	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

// We extract the list of open modules for a process by parsing out the
//   /proc/<pid>/maps
// File. This lists all the files mapped into the processes memory space.
bool OXTSystemListProcessModules(uint32_t p_process_id, OXTSystemListProcessModulesCallback p_callback, void *p_context)
{
	char t_maps_file[6 + I4L + 5 + 1];
	snprintf(t_maps_file, sizeof(t_maps_file), "/proc/%u/maps", p_process_id);

	FILE *t_stream;
	t_stream = fopen(t_maps_file, "r");
	if (t_stream == nil)
		return false;

	bool t_success;
	t_success = true;

	// Each line is of a fixed format, with any module path appearing at '/'.
	// Modules are repeated in the map for each segment that is mapped in. Thus
	// we only report the first appearance, and assume that they are always
	// consecutive.
	char t_last_module[4096];
	t_last_module[0] = '\0';
	while(t_success)
	{
		char t_line[4096];
		if (fgets(t_line, 4096, t_stream) == nil)
			break;

		// See if there is a module path
		char *t_path;
		t_path = strchr(t_line, '/');
		if (t_path == nil)
			continue;

		// See if it is a shared library (terminated by .so, or containing .so.)
		if (!OXTCStringEndsWith(t_path, ".so") ||
			!OXTCStringContains(t_path, ".so.") ||
			OXTCStringEqual(t_path, t_last_module))
			continue;

		OXTAutoStringRef t_path_str;
        /* UNCHECKED */ OXTStringCreateWithSysString(t_path, &t_path_str);

		t_success = p_callback(p_context, *t_path_str);
	}

	fclose(t_stream);

	return t_success;
}
	
////////////////////////////////////////////////////////////////////////////////

// There is no registry on linux, so this is irrelevant.
bool OXTSystemCanDeleteKey(OXTStringRef p_key)
{
	return false;
}


// This call simply checks to see if this user has 'write' privilege on the
// folder containing the file as this is what determines whether a file can
// be deleted.
bool OXTSystemCanDeleteFile(OXTStringRef p_file)
{
    OXTAutoStringRef t_resolved_file_str;

    if (!OXTS_resolvepath(p_file, &t_resolved_file_str))
        return false;

    uindex_t t_last_delimiter;

    if (!OXTStringLastIndexOfChar(*t_resolved_file_str, '/', UINDEX_MAX, kOXTStringOptionCompareExact, t_last_delimiter))
        return false;

    // Now get the folder.
    OXTAutoStringRef t_folder_path;
    OXTAutoStringRefAsSysString t_folder_sys_str;

    if (!OXTStringCopySubstring(*t_resolved_file_str, OXTRangeMake(0, t_last_delimiter), &t_folder_path)
            || !t_folder_sys_str . Lock(*t_folder_path))
        return false;
	
	struct stat64 t_stat;
    if (stat64(*t_folder_sys_str, &t_stat) != 0)
		return false;
	
	// Check for user 'write' bit.
	if (t_stat . st_uid == getuid() && (t_stat . st_mode & S_IWUSR) != 0)
		return true;
	
	// Check for same group and group 'write' bit
	if (t_stat . st_gid == getgid() && (t_stat . st_mode & S_IWGRP) != 0)
		return true;
	
	// Check for other
	if ((t_stat . st_mode & S_IWOTH) != 0)
		return true;

	return false;
}

////////////////////////////////////////////////////////////////////////////////

// MM-2011-03-16: Added prototype but not yet implemented.
void OXTSystemRequestUserAttention(void)
{
}

void OXTSystemCancelRequestUserAttention(void)
{
}

// MM-2011-03-25: Added prototype.
void OXTSystemBalloonNotification(OXTStringRef p_title, OXTStringRef p_message)
{
}

////////////////////////////////////////////////////////////////////////////////

// MW-2013-05-03: [[ Linux64 ]] Make sure we use the correct structs for section
//   searching.

#ifdef __LP64__
typedef Elf64_Ehdr Elf_Ehdr;
typedef Elf64_Shdr Elf_Shdr;
typedef Elf64_Phdr Elf_Phdr;
#else
typedef Elf32_Ehdr Elf_Ehdr;
typedef Elf32_Shdr Elf_Shdr;
typedef Elf32_Phdr Elf_Phdr;
#endif

static void *OXTExecutableFindSection(const char *p_name)
{
	bool t_success;
	t_success = true;

	// It is not clear whether the section table on Linux is mapped into memory,
	// however this isn't really a problem, we just load it direct from the file.
	FILE *t_exe;
	t_exe = NULL;
	if (t_success)
	{
        OXTAutoStringRefAsUTF8String t_mccmd_utf8;
        t_mccmd_utf8 . Lock(OXTStartupGetEnginePath());
		t_exe = fopen(*t_mccmd_utf8, "rb");
		if (t_exe == NULL)
			t_success = false;
	}

	// Load the header
	Elf_Ehdr t_header;
	if (t_success)
		if (fread(&t_header, sizeof(Elf_Ehdr), 1, t_exe) != 1)
			t_success = false;

	// Allocate memory for the section table
	Elf_Shdr *t_sections;
	t_sections = nil;
	if (t_success)
		t_success = OXTMemoryAllocate(sizeof(Elf_Shdr) * t_header . e_shnum, t_sections);

	// Now read in the sections
	for(uint32_t i = 0; t_success && i < t_header . e_shnum; i++)
	{
		if (fseek(t_exe, t_header . e_shoff + i * t_header . e_shentsize, SEEK_SET) != 0 ||
			fread(&t_sections[i], sizeof(Elf_Shdr), 1, t_exe) != 1)
			t_success = false;
	}

	// Next allocate memory for the string table, and read it in
	char *t_strings;
	t_strings = nil;
	if (t_success)
		t_success =
			OXTMemoryAllocate(t_sections[t_header . e_shstrndx] . sh_size, t_strings) &&
			fseek(t_exe, t_sections[t_header . e_shstrndx] . sh_offset, SEEK_SET) == 0 &&
			fread(t_strings, t_sections[t_header . e_shstrndx] . sh_size, 1, t_exe) == 1;

	// Now we can search for our section
	void *t_address;
	t_address = NULL;
	for(uint32_t i = 0; t_success && i < t_header . e_shnum; i++)
		if (strcmp(p_name, t_strings + t_sections[i] . sh_name) == 0)
		{
			t_address = (void *)t_sections[i] . sh_addr;
			break;
		}

	// Free up all the resources we allocated
	OXTMemoryDeallocate(t_strings);
	OXTMemoryDeallocate(t_sections);
	if (t_exe != NULL)
		fclose(t_exe);

	return t_address;
}

// (Each section is referred to, so that an extra-clever optimising linker does not
// discard it)

__attribute__((section(".payload"))) volatile OXTCapsuleInfo OXTpayload = {};
__attribute__((section(".project"))) volatile OXTCapsuleInfo OXTcapsule = {};

OXTCapsuleInfo *OXTInstallerFindProject(void)
{
	(void)OXTcapsule.size;
	return (OXTCapsuleInfo *)OXTExecutableFindSection(".project");
}

OXTCapsuleInfo *OXTInstallerFindPayloadSection(void)
{
	(void)OXTpayload.size;
	return (OXTCapsuleInfo *)OXTExecutableFindSection(".payload");
}

////////////////////////////////////////////////////////////////////////////////

bool OXTInstallerMapPayload(const char *p_file_name, const void *&r_payload_data, uint32_t &r_payload_size)
{
	return false;
}

void OXTInstallerUnmapPayload(void)
{
}
