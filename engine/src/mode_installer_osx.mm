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

#include "foundation.h"
#include "osxprefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "osspec.h"
#include "scriptresult.h"
#include "startup.h"
#include "mode_installer.h"

#include <fcntl.h>
#include <mach-o/dyld.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#import <AppKit/AppKit.h>

////////////////////////////////////////////////////////////////////////////////

typedef bool (*OXTSystemListProcessesCallback)(void *context, uint32_t id, OXTStringRef path, OXTStringRef description);
typedef bool (*OXTSystemListProcessModulesCallback)(void *context, OXTStringRef path);

////////////////////////////////////////////////////////////////////////////////

bool OXTSystemListProcesses(OXTSystemListProcessesCallback p_callback, void* p_context)
{
	return false;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTSystemListProcessModules(uint32_t p_process_id, OXTSystemListProcessModulesCallback p_callback, void *p_context)
{
	return false;
}

////////////////////////////////////////////////////////////////////////////////

// There is no registry on OSX, so this is irrelevant.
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
    
    uindex_t t_last_slash;
    if (!OXTStringLastIndexOfChar(*t_resolved_file_str, '/',
                                    UINDEX_MAX,
                                    kOXTStringOptionCompareExact,
                                    t_last_slash))
        return false;
    
    OXTAutoStringRef t_folder;
    if (!OXTStringCopySubstring(*t_resolved_file_str,
                               OXTRangeMake(0, t_last_slash), &t_folder))
        return false;
    
    OXTAutoStringRefAsUTF8String t_folder_cstring;
    if (!t_folder_cstring.Lock(*t_folder))
        return false;
    
	struct stat t_stat;
	if (stat(*t_folder_cstring, &t_stat) != 0)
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

// MM-2011-03-16: Make the installer doc icon bounce.
static NSInteger s_attention_request_id;

void OXTSystemCancelRequestUserAttention(void)
{
    if (s_attention_request_id != 0)
        [NSApp cancelUserAttentionRequest: s_attention_request_id];
    s_attention_request_id = 0;
}

void OXTSystemRequestUserAttention(void)
{
    if (s_attention_request_id != 0)
		OXTSystemCancelRequestUserAttention();
	
    // We request attention as "critical" rather than "informational" so that
    // the dock icon will bounce until the application is activated.
    s_attention_request_id = [NSApp requestUserAttention: NSCriticalRequest];
}

// MM-2011-04-04: Added prototype.
void OXTSystemBalloonNotification(OXTStringRef p_title, OXTStringRef p_message)
{
}

////////////////////////////////////////////////////////////////////////////////

/* We only use the 64 bit engine for the installer so this function will only work on that engine */
static void *OXTExecutableFindSection(const char *p_name)
{
	const mach_header_64 *t_header;
	t_header = reinterpret_cast<const struct mach_header_64 *>(_dyld_get_image_header(0));
	
	const load_command *t_command;
	t_command = reinterpret_cast<const load_command *>(t_header + 1);
	
	for(uint32_t i = 0; i < t_header -> ncmds; i++)
	{
		if (t_command -> cmd == LC_SEGMENT_64)
		{
			const segment_command_64 *t_segment;
			t_segment = reinterpret_cast<const segment_command_64 *>(t_command);
			
			if (OXTMemoryEqual(t_segment -> segname, p_name, OXTMin(size_t(16), strlen(p_name) + 1)))
			{
				const section_64 *t_section;
                t_section =  reinterpret_cast<const section_64 *>(t_segment + 1);
				return reinterpret_cast<char *>(t_section -> addr) + _dyld_get_image_vmaddr_slide(0);
			}
		}
		
		t_command = (const load_command *)((uint8_t *)t_command + t_command -> cmdsize);
	}
	
	return NULL;
}

__attribute__((section("__PROJECT,__project"),__used__)) volatile OXTCapsuleInfo OXTcapsule = {};

OXTCapsuleInfo *OXTInstallerFindProject(void)
{
	// Force a reference to the project section to prevent extra-clever
	// optimising linkers from discarding the section.
	(void)OXTcapsule.size;
	return (OXTCapsuleInfo *)OXTExecutableFindSection("__PROJECT");
}

////////////////////////////////////////////////////////////////////////////////

static void *s_payload_data = nil;
static size_t s_payload_size = 0;

bool OXTInstallerMapPayload(const char *p_file_name, const void *&r_payload_data, uint32_t &r_payload_size)
{
	OXTInstallerUnmapPayload();

	int t_file;
	t_file = open(p_file_name, O_RDONLY, 0);
	if (t_file < 0)
		return false;

	struct stat t_info;
	if (fstat(t_file, &t_info) == 0)
	{
		void *t_data;
		t_data = mmap(nil, t_info . st_size, PROT_READ, MAP_FILE | MAP_PRIVATE, t_file, 0);
		if (t_data != MAP_FAILED)
		{
			s_payload_data = t_data;
			s_payload_size = t_info . st_size;
		}
	}
	close(t_file);

	if (s_payload_data == nil)
		return false;

	r_payload_data = s_payload_data;
	r_payload_size = uint32_t(s_payload_size);
	return true;
}

void OXTInstallerUnmapPayload(void)
{
	if (s_payload_data != nil)
		munmap(s_payload_data, s_payload_size);
	s_payload_data = nil;
}

// On Mac OS X, the payload is in a separate file, beside the program
bool OXTInstallerFindPayload(const void *&r_payload_data, uint32_t &r_payload_size)
{
	uindex_t t_last_slash;
	if (!OXTStringLastIndexOfChar(OXTStartupGetEnginePath(), '/', UINDEX_MAX, kOXTCompareExact, t_last_slash))
		t_last_slash = UINDEX_MAX;
	OXTRange t_range = OXTRangeMake(0, t_last_slash);

	OXTAutoStringRef t_payload_file;
	OXTAutoStringRefAsUTF8String t_utf8_payload_file;
	if (!OXTStringFormat(&t_payload_file, "%*@/payload", &t_range, OXTStartupGetEnginePath()) ||
		!t_utf8_payload_file . Lock(*t_payload_file) ||
		!OXTInstallerMapPayload(*t_utf8_payload_file, r_payload_data, r_payload_size))
	{
		OXTScriptResultSet("could not find payload");
		return false;
	}

	return true;
}
