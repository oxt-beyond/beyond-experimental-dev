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
   Seth Morrow (2026) and Emily-Elizabeth Howard (2026); its Git history and
   CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "param.h"
#include "oxterror.h"

#include "util.h"
#include "urlencoding.h"
#include "object.h"
#include "socket.h"
#include "osspec.h"

#include "startup.h"
#include "engine-stop.h"
#include "text.h"
#include "securemode.h"

#include "system.h"

#include "foundation.h"
#include "foundation-system.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

extern bool OXTSystemLaunchUrl(OXTStringRef p_document);
extern char *OXTSystemGetVersion(void);
extern char *OXTSystemGetAddress(void);
extern uint32_t OXTSystemPerformTextConversion(const char *string, uint32_t string_length, char *buffer, uint32_t buffer_length, uint1 from_charset, uint1 to_charset);

////////////////////////////////////////////////////////////////////////////////

OXTSystemInterface *OXTsystem;

IO_handle IO_stdin;
IO_handle IO_stdout;
IO_handle IO_stderr;

////////////////////////////////////////////////////////////////////////////////

static real8 s_last_time;

real8 OXTS_time(void)
{
	s_last_time = OXTsystem -> GetCurrentTime();
	return s_last_time;
}

real8 OXTS_lasttime(void)
{
	return s_last_time;
}

void OXTS_setenv(OXTStringRef p_name_string, OXTStringRef p_value_string)
{
	OXTsystem -> SetEnv(p_name_string, p_value_string);
}

void OXTS_unsetenv(OXTStringRef p_name_string)
{
	OXTsystem -> SetEnv(p_name_string, NULL);
}

bool OXTS_getenv(OXTStringRef p_name_string, OXTStringRef& r_result)
{
    return OXTsystem -> GetEnv(p_name_string, r_result);
}

real8 OXTS_getfreediskspace(void)
{
    return OXTsystem -> GetFreeDiskSpace();
}

void OXTS_launch_document(OXTStringRef p_document)
{
    OXTsystem -> LaunchDocument(p_document);
}

void OXTS_launch_url(OXTStringRef p_document_string)
{
    OXTsystem -> LaunchUrl(p_document_string);
}

/* WRAPPER */
Boolean OXTS_getspecialfolder(OXTNameRef p_type, OXTStringRef& r_path)
{
    OXTAutoStringRef t_path;
    if (!OXTsystem -> GetStandardFolder(p_type, &t_path))
        return False;
    
    return OXTS_pathfromnative(*t_path, r_path);
}

void OXTS_doalternatelanguage(OXTStringRef p_script, OXTStringRef p_language)
{
    OXTsystem -> DoAlternateLanguage(p_script, p_language);
}

bool OXTS_alternatelanguages(OXTListRef& r_list)
{
    return OXTsystem -> AlternateLanguages(r_list);
}

void OXTS_seterrno(int value)
{
    OXTsystem -> SetErrno(value);
}

void OXTS_sleep(real8 p_delay)
{
	OXTsystem -> Sleep(p_delay);
}

void OXTS_alarm(real8 p_delay)
{
	OXTsystem -> Alarm(p_delay);
}

uint32_t OXTS_getpid(void)
{
	return OXTsystem -> GetProcessId();
}

////////////////////////////////////////////////////////////////////////////////

// As there is no clear way (at present) to see how to indirect these through
// the system interface we just implement them as is in srvwindows.cpp, providing
// the default 'dummy' functions here.

// Fixed by using OXTServiceInterface
bool OXTS_query_registry(OXTStringRef p_key, OXTValueRef& r_value, OXTStringRef& r_type, OXTStringRef& r_error)
{
    OXTWindowsSystemServiceInterface *t_service;
    t_service = (OXTWindowsSystemServiceInterface *)OXTsystem -> QueryService(kOXTServiceTypeWindowsSystem);
    
    if (t_service != nil)
        return t_service -> QueryRegistry(p_key, r_value, r_type, r_error);
    
	return OXTStringCreateWithCString("not supported", r_error);
}

bool OXTS_set_registry(OXTStringRef p_key, OXTValueRef p_value, OXTSRegistryValueType p_type, OXTStringRef& r_error)
{
    OXTWindowsSystemServiceInterface *t_service;
    t_service = (OXTWindowsSystemServiceInterface *)OXTsystem -> QueryService(kOXTServiceTypeWindowsSystem);
    
if (t_service != nil)
        return t_service -> SetRegistry(p_key, p_value, p_type, r_error);
    
	return OXTStringCreateWithCString("not supported", r_error);
}

bool OXTS_delete_registry(OXTStringRef p_key, OXTStringRef& r_error)
{
    OXTWindowsSystemServiceInterface *t_service;
    t_service = (OXTWindowsSystemServiceInterface *)OXTsystem -> QueryService(kOXTServiceTypeWindowsSystem);
    
    if (t_service != nil)
        return t_service -> DeleteRegistry(p_key, r_error);
		
	return OXTStringCreateWithCString("not supported", r_error);
}

bool OXTS_list_registry(OXTStringRef p_path, OXTListRef& r_list, OXTStringRef& r_error)
{
    OXTWindowsSystemServiceInterface *t_service;
    t_service = (OXTWindowsSystemServiceInterface *)OXTsystem -> QueryService(kOXTServiceTypeWindowsSystem);
    
    if (t_service != nil)
    {
		// SN-2014-12-15: [[ Bug 14219 ]] The path to keys must have 
		//  backslashes, not slashes
        //OXTAutoStringRef t_native_path;
        //if (!OXTS_pathtonative(p_path, &t_native_path))
        //    return false;
        
        return t_service -> ListRegistry(p_path, r_list, r_error);        
    }
    
	return OXTStringCreateWithCString("not supported", r_error);
}

OXTSRegistryValueType OXTS_registry_type_from_string(OXTStringRef p_type)
{
    OXTWindowsSystemServiceInterface *t_service;
    t_service = (OXTWindowsSystemServiceInterface *)OXTsystem -> QueryService(kOXTServiceTypeWindowsSystem);
    
    if (t_service != nil)
        return t_service -> RegistryTypeFromString(p_type);
    
	return kOXTSRegistryValueTypeNone;
}

void OXTS_reset_time(void)
{
    OXTWindowsSystemServiceInterface *t_service;
    t_service = (OXTWindowsSystemServiceInterface *)OXTsystem -> QueryService(kOXTServiceTypeWindowsSystem);
    
    if (t_service != nil)
    {
		t_service -> ResetTime();
	}

//	OXTScriptResultSet("not supported");
}

////////////////////////////////////////////////////////////////////////////////

bool OXTS_getsystemversion(OXTStringRef& r_string)
{
	return OXTsystem->GetVersion(r_string);
}

bool OXTS_getprocessor(OXTStringRef& r_string)
{
    return OXTSInfoGetArchitecture(r_string);
}

bool OXTS_getmachine(OXTStringRef& r_string)
{
	return OXTsystem->GetMachine(r_string);
}

bool OXTS_getaddress(OXTStringRef& r_address)
{
	return OXTsystem -> GetAddress(r_address);
}

////////////////////////////////////////////////////////////////////////////////

Boolean OXTS_mkdir(OXTStringRef p_path)
{
    OXTAutoStringRef t_native_path;
	OXTAutoStringRef t_resolved_path;
    
    if (!OXTS_resolvepath(p_path, &t_resolved_path))
        return False;
    
    if (!OXTS_pathtonative(*t_resolved_path, &t_native_path))
        return False;
    
	if (OXTsystem -> CreateFolder(*t_native_path) == False)
        return False;

	return True;
}

Boolean OXTS_rmdir(OXTStringRef p_path)
{
	OXTAutoStringRef t_resolved_path;
    OXTAutoStringRef t_native_path;
    
	if (!OXTS_resolvepath(p_path, &t_resolved_path))
        return False;
    
    if (!OXTS_pathtonative(*t_resolved_path, &t_native_path))
        return False;
	
	return OXTsystem -> DeleteFolder(*t_native_path);
}

Boolean OXTS_rename(OXTStringRef p_old_name, OXTStringRef p_new_name)
{
	OXTAutoStringRef t_old_resolved_path, t_new_resolved_path;
    OXTAutoStringRef t_old_native_path, t_new_native_path;
    
	if (!OXTS_resolvepath(p_old_name, &t_old_resolved_path) || !OXTS_resolvepath(p_new_name, &t_new_resolved_path))
        return False;
    
    if (!OXTS_pathtonative(*t_old_resolved_path, &t_old_native_path) || !OXTS_pathtonative(*t_new_resolved_path, &t_new_native_path))
        return False;
	
	return OXTsystem -> RenameFileOrFolder(*t_old_native_path, *t_new_native_path);
}

/* LEGACY */
bool OXTS_unlink(const char *p_path)
{
	OXTAutoStringRef t_resolved_path;
	if (!OXTStringCreateWithCString(p_path, &t_resolved_path))
        return false;
	
	return OXTS_unlink(*t_resolved_path) == True;
}

Boolean OXTS_unlink(OXTStringRef p_path)
{
	OXTAutoStringRef t_resolved_path;
    OXTAutoStringRef t_native_path;
    
	if (!OXTS_resolvepath(p_path, &t_resolved_path))
        return False;
    
    if (!OXTS_pathtonative(*t_resolved_path, &t_native_path))
        return False;
	
	return OXTsystem -> DeleteFile(*t_native_path);
}

// The resolved path of a file or folder, or of a link when the last part of the
// path is one: OXTS_resolvepath puts the target of a link in its place there
// (realpath on Linux and macOS), so here only the folder that holds it is
// resolved and its name is put back. (HyperXTalk resolved the whole path, so
// trashing a link to a folder trashed the folder and left the link pointing at
// nothing.)
static bool OXTS_resolvepathoflink(OXTStringRef p_path, OXTStringRef& r_resolved_path)
{
	if (!OXTsystem -> ResolvePathFollowsLinks())
		return OXTS_resolvepath(p_path, r_resolved_path);

	uindex_t t_length = OXTStringGetLength(p_path);
	while (t_length > 1 && OXTStringGetCharAtIndex(p_path, t_length - 1) == '/')
		t_length--;

	uindex_t t_slash;
	bool t_has_slash = OXTStringLastIndexOfChar(p_path, '/', t_length, kOXTStringOptionCompareExact, t_slash);
	uindex_t t_leaf_start = t_has_slash ? t_slash + 1 : 0;

	OXTAutoStringRef t_leaf;
	if (!OXTStringCopySubstring(p_path, OXTRangeMakeMinMax(t_leaf_start, t_length), &t_leaf))
		return false;

	// "~" or "~name" alone is a home folder, and "." or ".." no name of
	// its own: those are resolved whole, as before
	bool t_split = !OXTStringIsEmpty(*t_leaf) &&
		!OXTStringIsEqualToCString(*t_leaf, ".", kOXTStringOptionCompareExact) &&
		!OXTStringIsEqualToCString(*t_leaf, "..", kOXTStringOptionCompareExact) &&
		(t_has_slash || OXTStringGetCharAtIndex(p_path, 0) != '~');

	if (!t_split)
		return OXTS_resolvepath(p_path, r_resolved_path);

	OXTAutoStringRef t_folder, t_resolved_folder;
	if (t_has_slash && t_slash == 0)
		t_folder = OXTSTR("/");
	else if (t_has_slash)
	{
		if (!OXTStringCopySubstring(p_path, OXTRangeMakeMinMax(0, t_slash), &t_folder))
			return false;
	}
	else
		t_folder = kOXTEmptyString;

	if (!OXTS_resolvepath(*t_folder, &t_resolved_folder))
		return false;

	uindex_t t_folder_length = OXTStringGetLength(*t_resolved_folder);
	bool t_ends_with_slash = t_folder_length > 0 &&
		OXTStringGetCharAtIndex(*t_resolved_folder, t_folder_length - 1) == '/';
	return OXTStringFormat(r_resolved_path, t_ends_with_slash ? "%@%@" : "%@/%@", *t_resolved_folder, *t_leaf);
}

// OXT-Beyond: "move file <path> to trash" and "show <path> in finder"
// (OXTFilesExecMoveToTrash and OXTFilesExecRevealFile)
bool OXTS_movetotrash(OXTStringRef p_path)
{
	OXTAutoStringRef t_resolved_path;
	OXTAutoStringRef t_native_path;

	// A symbolic link goes to the trash itself, never the file or folder it
	// points to
	if (!OXTS_resolvepathoflink(p_path, &t_resolved_path))
		return false;

	if (!OXTS_pathtonative(*t_resolved_path, &t_native_path))
		return false;

	return OXTsystem -> MoveToTrash(*t_native_path);
}

bool OXTS_revealfile(OXTStringRef p_path)
{
	OXTAutoStringRef t_resolved_path;
	OXTAutoStringRef t_native_path;

	if (!OXTS_resolvepath(p_path, &t_resolved_path))
		return false;

	if (!OXTS_pathtonative(*t_resolved_path, &t_native_path))
		return false;

	return OXTsystem -> RevealInFileManager(*t_native_path);
}

Boolean OXTS_backup(OXTStringRef p_old_name, OXTStringRef p_new_name)
{
    OXTAutoStringRef t_old_resolved, t_new_resolved;
    OXTAutoStringRef t_old_native, t_new_native;
    
    if (!OXTS_resolvepath(p_old_name, &t_old_resolved) || !OXTS_resolvepath(p_new_name, &t_new_resolved))
        return False;
    
    if (!OXTS_pathtonative(*t_old_resolved, &t_old_native) || !OXTS_pathtonative(*t_new_resolved, &t_new_native))
        return False;
        
	return OXTsystem -> BackupFile(*t_old_native, *t_new_native);
}

Boolean OXTS_unbackup(OXTStringRef p_old_name, OXTStringRef p_new_name)
{
    OXTAutoStringRef t_old_resolved, t_new_resolved;
    OXTAutoStringRef t_old_native, t_new_native;
    
    if (!OXTS_resolvepath(p_old_name, &t_old_resolved) || !OXTS_resolvepath(p_new_name, &t_new_resolved))
        return False;
    
    if (!OXTS_pathtonative(*t_old_resolved, &t_old_native) || !OXTS_pathtonative(*t_new_resolved, &t_new_native))
        return False;
    
	return OXTsystem -> UnbackupFile(*t_old_resolved, *t_new_resolved);
}

Boolean OXTS_createalias(OXTStringRef p_target, OXTStringRef p_alias)
{
    OXTAutoStringRef t_target_resolved, t_alias_resolved;
    OXTAutoStringRef t_target_native, t_alias_native;
    
    if (!OXTS_resolvepath(p_target, &t_target_resolved) || !OXTS_resolvepath(p_alias, &t_alias_resolved))
        return False;
    
    if (!OXTS_pathtonative(*t_target_resolved, &t_target_native) || !OXTS_pathtonative(*t_alias_resolved, &t_alias_native))
        return False;
    
	return OXTsystem -> CreateAlias(*t_target_native, *t_alias_native);
}

Boolean OXTS_resolvealias(OXTStringRef p_path, OXTStringRef& r_resolved)
{
    OXTAutoStringRef t_resolved_path;
    OXTAutoStringRef t_native_path;
    
    if (!OXTS_resolvepath(p_path, &t_resolved_path))
        return False;
    
    if (!OXTS_pathtonative(*t_resolved_path, &t_native_path))
        return False;
    
	return OXTsystem -> ResolveAlias(*t_native_path, r_resolved);
}

bool OXTS_setresource(OXTStringRef p_source, OXTStringRef p_type, OXTStringRef p_id, OXTStringRef p_name,
							OXTStringRef p_flags, OXTStringRef p_value, OXTStringRef& r_error)
{
    OXTMacSystemServiceInterface *t_service;
    t_service = (OXTMacSystemServiceInterface *)OXTsystem -> QueryService(kOXTServiceTypeMacSystem);
    if (t_service != nil)
    {
        OXTAutoStringRef t_native_path;
        
        if (!OXTS_pathtonative(p_source, &t_native_path))
            return false;
        
        return t_service -> SetResource(*t_native_path, p_type, p_id, p_name, p_flags, p_value, r_error);
    }
    
	return OXTStringCreateWithCString("not supported", r_error);
}

bool OXTS_getresource(OXTStringRef p_source, OXTStringRef p_type, OXTStringRef p_name, OXTStringRef& r_value, OXTStringRef& r_error)
{
    OXTMacSystemServiceInterface *t_service;
    t_service = (OXTMacSystemServiceInterface *)OXTsystem -> QueryService(kOXTServiceTypeMacSystem);
    if (t_service != nil)
    {
        OXTAutoStringRef t_native_path;
        
        if (!OXTS_pathtonative(p_source, &t_native_path))
            return false;
        
        return t_service -> GetResource(*t_native_path, p_type, p_name, r_value, r_error);
    }
    
	return OXTStringCreateWithCString("not supported", r_error);
}

bool OXTS_copyresource(OXTStringRef p_source, OXTStringRef p_dest, OXTStringRef p_type,
					  OXTStringRef p_name, OXTStringRef p_newid, OXTStringRef& r_error)
{
    OXTMacSystemServiceInterface *t_service;
    t_service = (OXTMacSystemServiceInterface *)OXTsystem -> QueryService(kOXTServiceTypeMacSystem);
    if (t_service != nil)
    {
        OXTAutoStringRef t_native_source, t_native_dest;
        
        if (!OXTS_pathtonative(p_source, &t_native_source) || !OXTS_pathtonative(p_dest, &t_native_dest))
            return false;
        
        return t_service -> CopyResource(*t_native_source, *t_native_dest, p_type, p_name, p_newid, r_error);
    }
    
	return OXTStringCreateWithCString("not supported", r_error);
}

void OXTS_copyresourcefork(OXTStringRef p_source, OXTStringRef p_dst)
{
    OXTMacSystemServiceInterface *t_service;
    t_service = (OXTMacSystemServiceInterface *)OXTsystem -> QueryService(kOXTServiceTypeMacSystem);
    if (t_service != nil)
    {
        OXTAutoStringRef t_native_source, t_native_dest;
        
        if (!OXTS_pathtonative(p_source, &t_native_source) || !OXTS_pathtonative(p_dst, &t_native_dest))
            return;
        
        t_service -> CopyResourceFork(*t_native_source, *t_native_dest);
		
		return;
    }
    
//    OXTScriptResultSet("not supported");
}

bool OXTS_deleteresource(OXTStringRef p_source, OXTStringRef p_type, OXTStringRef p_name, OXTStringRef& r_error)
{
    OXTMacSystemServiceInterface *t_service;
    t_service = (OXTMacSystemServiceInterface *)OXTsystem -> QueryService(kOXTServiceTypeMacSystem);
    if (t_service != nil)
    {
        OXTAutoStringRef t_native_source;
        
        if (!OXTS_pathtonative(p_source, &t_native_source))
            return false;
        
        return t_service -> DeleteResource(*t_native_source, p_type, p_name, r_error);
    }
    
	return OXTStringCreateWithCString("not supported", r_error);
}

bool OXTS_getresources(OXTStringRef p_source, OXTStringRef p_type, OXTListRef& r_list, OXTStringRef& r_error)
{
    OXTMacSystemServiceInterface *t_service;
    t_service = (OXTMacSystemServiceInterface *)OXTsystem -> QueryService(kOXTServiceTypeMacSystem);
    if (t_service != nil)
    {
        OXTAutoStringRef t_native_path;
        
        if (!OXTS_pathtonative(p_source, &t_native_path))
            return false;
        
        return t_service -> GetResources(*t_native_path, p_type, r_list, r_error);
    }
    
	return OXTStringCreateWithCString("not supported", r_error);
}

bool OXTS_longfilepath(OXTStringRef p_path, OXTStringRef& r_long_path)
{
    OXTAutoStringRef t_resolved_path;
    OXTAutoStringRef t_native_path, t_native_long_path;
    
    if (!(OXTS_resolvepath(p_path, &t_resolved_path) &&
          OXTS_pathtonative(*t_resolved_path, &t_native_path)))
        return false;
    
    if (!OXTsystem->LongFilePath(*t_native_path, &t_native_long_path))
        return false;
    
    return OXTS_pathfromnative(*t_native_long_path, r_long_path);
}

bool OXTS_shortfilepath(OXTStringRef p_path, OXTStringRef& r_short_path)
{
    OXTAutoStringRef t_resolved_path;
    OXTAutoStringRef t_native_path, t_native_long_path;
    
    if (!(OXTS_resolvepath(p_path, &t_resolved_path) &&
          OXTS_pathtonative(*t_resolved_path, &t_native_path)))
        return false;
    
    if (!OXTsystem->ShortFilePath(*t_native_path, &t_native_long_path))
        return false;
    
    return OXTS_pathfromnative(*t_native_long_path, r_short_path);
}

Boolean OXTS_setcurdir(OXTStringRef p_path)
{
	OXTAutoStringRef t_resolved_path;
    OXTAutoStringRef t_native_path;
    
	if (!OXTS_resolvepath(p_path, &t_resolved_path))
        return False;
    
    if (!OXTS_pathtonative(*t_resolved_path, &t_native_path))
        return False;
    
    return OXTsystem -> SetCurrentFolder(*t_native_path);
}

void OXTS_getcurdir(OXTStringRef& r_path)
{
	OXTAutoStringRef t_current_native;
    if (!OXTsystem->GetCurrentFolder(&t_current_native))
    {
        r_path = OXTValueRetain(kOXTEmptyString);
        return;
    }
    
    if (!OXTsystem->PathFromNative(*t_current_native, r_path))
        r_path = OXTValueRetain(kOXTEmptyString);
}

struct OXTS_getentries_state
{
	bool files;
	bool details;
    bool utf8;
	OXTListRef list;
};

// (The times are 64-bit (Year 2038): format them as unsigned long long,
// casting so the argument always matches (uint64_t is unsigned long on
// 64-bit Linux). %ld or %u read only 32 bits of each and, where the
// argument slots are not 64 bits wide, the wrong slots after it.)
bool OXTSystemInterface::DescribeFolderEntry(OXTStringRef p_name, const OXTSystemFolderEntry& p_entry, OXTStringRef& r_details)
{
	return OXTStringFormat(r_details,
						  "%@,%lld,,,%llu,%llu,,%d,%d,%03o,",
						  p_name,
						  p_entry . data_size,
						  (unsigned long long)p_entry . modification_time,
						  (unsigned long long)p_entry . access_time,
						  p_entry . user_id,
						  p_entry . group_id,
						  p_entry . permissions);
}

static bool OXTS_getentries_callback(void *p_context, const OXTSystemFolderEntry *p_entry)
{
	OXTS_getentries_state *t_state;
	t_state = static_cast<OXTS_getentries_state *>(p_context);

    // We never list '..', if the OS / filesystem lets us get it
    if (OXTStringIsEqualToCString(p_entry -> name, "..", kOXTStringOptionCompareExact))
        return true;
	
	// If we're looking for files and entry is a folder (or vice versa) then skip to next entry.
    if (t_state -> files == p_entry -> is_folder)
        return true;
	
	if (t_state -> details)
	{
        OXTAutoStringRef t_details;
		
		// The current expectation is that urlEncode maps to and from the native
		// encoding. This causes a problem on Mac where filenames are stored in
		// NFD form - i.e. u-umlaut is u then umlaut. As the decomposed form has
		// no representation when urlEncoded via the native encoding, it does no
		// harm to first normalize to NFC - i.e. decomposed strings won't work now
		// but at least these means some strings will work.
		OXTAutoStringRef t_normalized;
		if (!OXTStringNormalizedCopyNFC(p_entry -> name, &t_normalized))
			return false;
        
        // SN-2015-01-22: [[ Bug 14412 ]] the detailed files should return
        //   URL-encoded filenames
        OXTAutoStringRef t_url_encoded;
        if (!OXTFiltersUrlEncode(*t_normalized, t_state -> utf8, &t_url_encoded))
			return false;
        
		if (!OXTsystem -> DescribeFolderEntry(*t_url_encoded, *p_entry, &t_details))
			return false;

		if (!OXTListAppend(t_state->list, *t_details))
			return false;
	}
	else
	{
		if (!OXTListAppendFormat(t_state->list, "%@", p_entry -> name))
			return false;
	}
	
	return true;
}

bool OXTS_getentries(OXTStringRef p_folder,
                    bool p_files,
                    bool p_detailed,
                    bool p_utf8,
                    OXTListRef& r_list)
{
	OXTAutoStringRef t_resolved_folder;
	OXTAutoStringRef t_native_folder;
	if (p_folder != nil)
	{
		if (!(OXTS_resolvepath(p_folder, &t_resolved_folder) &&
			  OXTS_pathtonative(*t_resolved_folder, &t_native_folder)))
			return false;
	}
	
	OXTAutoListRef t_list;
	if (!OXTListCreateMutable('\n', &t_list))
		return false;

	OXTS_getentries_state t_state;	
	t_state.files = p_files;
	t_state.details = p_detailed;
    t_state.utf8 = p_utf8;
	t_state.list = *t_list;
	
    // SN-2015-11-09: [[ Bug 16223 ]] Make sure that the list starts with ..
    // if we ask for folders.
    if (!p_files)
	{
		if (!OXTListAppendCString(*t_list, ".."))
			return false;
	}
    
	if (!OXTsystem -> ListFolderEntries(*t_native_folder, OXTS_getentries_callback, (void*)&t_state))
		return false;
    
	if (!OXTListCopy(*t_list, r_list))
        return false;
    
    return true;
}

Boolean OXTS_chmod(OXTStringRef p_path, uint2 p_mask)
{
    OXTAutoStringRef t_resolved;
    OXTAutoStringRef t_native;
    
    if (!(OXTS_resolvepath(p_path, &t_resolved) &&
          OXTS_pathtonative(*t_resolved, &t_native)))
        return False;
    
	return OXTsystem -> ChangePermissions(*t_native, p_mask);
}

int4 OXTS_getumask(void)
{
	int4 t_old_mask;
	t_old_mask = OXTsystem -> UMask(0);
	OXTsystem -> UMask(t_old_mask);
	return t_old_mask;
}

void OXTS_setumask(uint2 p_mask)
{
    OXTsystem -> UMask(p_mask);
}

/* WRAPPER */
Boolean OXTS_exists(OXTStringRef p_path, bool p_is_file)
{
	// Shortcut: this is necessary because OXTS_resolvepath turns an empty path
    // into the path to the current directory, which is really not wanted here.
    if (OXTStringIsEmpty(p_path))
        return False;
    
    OXTAutoStringRef t_resolved;
    OXTAutoStringRef t_native;
	if (!(OXTS_resolvepath(p_path, &t_resolved) && OXTS_pathtonative(*t_resolved, &t_native)))
		return False;
    
    Boolean t_success;
	if (p_is_file)
		t_success = OXTsystem->FileExists(*t_native);
	else
		t_success = OXTsystem->FolderExists(*t_native);
    
    if (!t_success)
        return False;
    
    return True;
}

Boolean OXTS_noperm(OXTStringRef p_path)
{
    OXTAutoStringRef t_resolved;
    OXTAutoStringRef t_native;
    if (!(OXTS_resolvepath(p_path, &t_resolved) && OXTS_pathtonative(*t_resolved, &t_native)))
        return False;
    
	return OXTsystem -> FileNotAccessible(*t_native);
}

Boolean OXTS_getdrives(OXTStringRef& r_drives)
{
    return OXTsystem -> GetDrives(r_drives);
}

Boolean OXTS_getdevices(OXTStringRef& r_devices)
{
    return OXTsystem -> GetDevices(r_devices);
}

bool OXTS_resolvepath(OXTStringRef p_path, OXTStringRef& r_resolved)
{
    OXTAutoStringRef t_native;
    OXTAutoStringRef t_native_resolved;
    OXTAutoStringRef t_std_resolved;
    
    if (!OXTS_pathtonative(p_path, &t_native))
        return false;
    
	if (!OXTsystem -> ResolvePath(*t_native, &t_native_resolved))
        return false;
    
    if (!OXTS_pathfromnative(*t_native_resolved, &t_std_resolved))
        return false;
    
    return OXTU_fix_path(*t_std_resolved, r_resolved);
}

bool OXTS_pathtonative(OXTStringRef p_livecode_path, OXTStringRef& r_native_path)
{
    return OXTsystem -> PathToNative(p_livecode_path, r_native_path);
}

bool OXTS_pathfromnative(OXTStringRef p_native_path, OXTStringRef& r_livecode_path)
{
    return OXTsystem -> PathFromNative(p_native_path, r_livecode_path);
}

////////////////////////////////////////////////////////////////////////////////

IO_handle OXTS_fakeopen(const void *p_data, uindex_t p_size)
{
	OXTMemoryFileHandle *t_handle;
    t_handle = new (nothrow) OXTMemoryFileHandle(p_data, p_size);
	return t_handle;
}

IO_handle OXTS_fakeopenwrite(void)
{
	OXTMemoryFileHandle *t_handle;
	t_handle = new (nothrow) OXTMemoryFileHandle();
	return t_handle;
}

IO_stat OXTS_closetakingbuffer(IO_handle& p_stream, void*& r_buffer, size_t& r_length)
{
    bool t_success;

    t_success = p_stream -> TakeBuffer(r_buffer, r_length);
	
	OXTS_close(p_stream);
	
    if (!t_success)
        return IO_ERROR;
    
	return IO_NORMAL;
}

IO_stat OXTS_closetakingbuffer_uint32(IO_handle& p_stream, void*& r_buffer, uint32_t& r_length)
{
    size_t t_size;
    void *t_buffer;
    if (OXTS_closetakingbuffer(p_stream, t_buffer, t_size) != IO_NORMAL)
        return IO_ERROR;
    
    if (t_size > UINT32_MAX)
    {
        free(t_buffer);
        return IO_ERROR;
    }
    
    r_buffer = t_buffer;
    r_length = (uint32_t)t_size;
    
	return IO_NORMAL;
}

IO_stat OXTS_writeat(const void *p_buffer, uint32_t p_size, uint32_t p_pos, IO_handle p_stream)
{
    uint64_t t_old_pos;
    bool t_success;
    
    t_old_pos = p_stream -> Tell();
    
    t_success = p_stream -> Seek(p_pos, kOXTSystemFileSeekSet);
    
    if (t_success)
        t_success = p_stream -> Write(p_buffer, p_size);
    
    if (t_success)
        t_success = p_stream -> Seek(t_old_pos, kOXTSystemFileSeekSet);
    
    if (!t_success)
        return IO_ERROR;
    
    return IO_NORMAL;
}

bool OXTS_tmpnam(OXTStringRef& r_path)
{
	return OXTsystem->GetTemporaryFileName(r_path);
}

////////////////////////////////////////////////////////////////////////////////

IO_handle OXTS_fakeopencustom(OXTFakeOpenCallbacks *p_callbacks, void *p_state)
{
	OXTSystemFileHandle *t_handle;
	t_handle = new (nothrow) OXTCustomFileHandle(p_callbacks, p_state);
	return t_handle;
}

////////////////////////////////////////////////////////////////////////////////

IO_handle OXTS_deploy_open(OXTStringRef path, intenum_t p_mode)
{
    return OXTsystem -> DeployOpen(path, p_mode);
}

IO_handle OXTS_open(OXTStringRef path, intenum_t p_mode, Boolean p_map, Boolean p_driver, uint32_t p_offset)
{
	OXTAutoStringRef t_resolved;
    OXTAutoStringRef t_native;
    
	if (!(OXTS_resolvepath(path, &t_resolved) && OXTS_pathtonative(*t_resolved, &t_native)))
        return NULL;
	
	IO_handle t_handle;
	if (!p_driver)
    {
		t_handle = OXTsystem -> OpenFile(*t_native, p_mode, p_map && OXTStartupMapsFiles());
    }
	else
	{
        t_handle = OXTsystem -> OpenDevice(*t_native, p_mode);
	}
	
	// MW-2011-06-12: Fix memory leak - make sure we delete the resolved path.
    //	delete t_resolved_path;

	if (t_handle == NULL)
		return NULL;

    if (p_mode == kOXTOpenFileModeAppend)
        t_handle -> Seek(0, kOXTSystemFileSeekEnd);
    else if (p_offset > 0)
        t_handle -> Seek(p_offset, kOXTSystemFileSeekSet);
	
	return t_handle;
}

void OXTS_close(IO_handle &x_stream)
{
	x_stream -> Close();
}

OXTFileEncodingType OXTS_resolve_BOM_from_bytes(byte_t *p_bytes, uindex_t p_size, uint32_t &r_size)
{
    if (p_size > 3)
    {
        if (p_bytes[0] == 0xFF
            && p_bytes[1] == 0xFE
            && p_bytes[2] == 0x0
            && p_bytes[3] == 0x0)
        {
            r_size = 4;
            return kOXTFileEncodingUTF32LE;
        }
        else if (p_bytes[0] == 0x0
                 && p_bytes[1] == 0x0
                 && p_bytes[2] == 0xFE
                 && p_bytes[3] == 0xFF)
        {
            r_size = 4;
            return kOXTFileEncodingUTF32BE;
        }
    }
    
    if (p_size > 1)
    {
        if (p_bytes[0] == 0xFE && p_bytes[1] == 0xFF)
        {
            r_size = 2;
            return kOXTFileEncodingUTF16BE;
        }
        else if (p_bytes[0] == 0xFF && p_bytes[1] == 0xFE)
        {
            r_size = 2;
            return kOXTFileEncodingUTF16LE;
        }
    }
    
    if (p_size > 2)
    {
        if (p_bytes[0] == 0xEF
            && p_bytes[1] == 0xBB
            && p_bytes[2] == 0xBF)
        {
            r_size = 3;
            return kOXTFileEncodingUTF8;
        }
    }
    
    r_size = 0;
    return kOXTFileEncodingNative;
}

// Inspects the BOM of a text file to retrieve its encoding
OXTFileEncodingType OXTS_resolve_BOM(IO_handle &x_stream, uint32_t &r_size)
{
    byte_t t_BOM[4];
    int64_t t_size = x_stream -> GetFileSize();
    uint32_t t_size_read;
    uint32_t t_bom_size = 0;
    uint32_t t_position = static_cast<uint32_t>(x_stream -> Tell());


    x_stream -> Seek(0, 1);
    
    uint32_t t_to_read = OXTMin(4, t_size);
    x_stream -> Read(t_BOM, t_to_read, t_size_read);
    
    OXTFileEncodingType t_encoding =
        OXTS_resolve_BOM_from_bytes(t_BOM, t_size_read, t_bom_size);
    
    x_stream -> Seek(t_position, 1);
    
    r_size = t_bom_size;
    return t_encoding;
}

OXTStringEncoding OXTS_file_to_string_encoding(OXTFileEncodingType p_encoding)
{
    switch(p_encoding)
    {
    case kOXTFileEncodingUTF8:
        return kOXTStringEncodingUTF8;

    case kOXTFileEncodingUTF16:
        return kOXTStringEncodingUTF16;

    case kOXTFileEncodingUTF16LE:
        return kOXTStringEncodingUTF16LE;

    case kOXTFileEncodingUTF16BE:
        return kOXTStringEncodingUTF16BE;
            
    case kOXTFileEncodingUTF32:
        return kOXTStringEncodingUTF32;
            
    case kOXTFileEncodingUTF32BE:
        return kOXTStringEncodingUTF32BE;
            
    case kOXTFileEncodingUTF32LE:
        return kOXTStringEncodingUTF32LE;

    default:
        return kOXTStringEncodingNative;
    }
}

IO_stat OXTS_putback(char p_char, IO_handle p_stream)
{
	if (!p_stream -> PutBack(p_char))
		return IO_ERROR;
	return IO_NORMAL;
}

IO_stat OXTS_seek_cur(IO_handle p_stream, int64_t p_offset)
{
    if (!p_stream -> Seek(p_offset, kOXTSystemFileSeekCurrent))
        return IO_ERROR;
    return IO_NORMAL;
}

IO_stat OXTS_seek_set(IO_handle p_stream, int64_t p_offset)
{
    if (!p_stream -> Seek(p_offset, kOXTSystemFileSeekSet))
        return IO_ERROR;
    return IO_NORMAL;
}

IO_stat OXTS_seek_end(IO_handle p_stream, int64_t p_offset)
{
    if (!p_stream -> Seek(p_offset, kOXTSystemFileSeekEnd))
        return IO_ERROR;
    return IO_NORMAL;
}

// OXT-Beyond: how much of a file comes in one value, which has room for less
// than 4 GB. Of a larger file it is the start, as much of it as the low 32 bits
// of its size say, as it always was: r_is_part is for the result, which said
// nothing of it
static uint32_t OXTS_sizetoload(IO_handle p_file, bool& r_is_part)
{
	uint64_t t_size;
	t_size = p_file -> GetFileSize();
	r_is_part = t_size > UINT32_MAX;
	return (uint32_t)t_size;
}

// Opens a file that is read or written as a whole
static OXTSWholeFileOutcome OXTS_openwholefile(OXTStringRef p_filename, intenum_t p_mode, IO_handle& r_file)
{
	if (!OXTSecureModeCanAccessDisk())
		return kOXTSWholeFileNotOpened;
	
	OXTAutoStringRef t_resolved_path;
    OXTAutoStringRef t_native_path;
	
	if (!(OXTS_resolvepath(p_filename, &t_resolved_path) && OXTS_pathtonative(*t_resolved_path, &t_native_path)))
        return kOXTSWholeFileNoPath;
	
    // MW-2014-10-24: [[ Bug 13797 ]] Don't create executable file.
    r_file = OXTsystem -> OpenFile(*t_native_path, p_mode, false);
	
	return r_file != NULL ? kOXTSWholeFileDone : kOXTSWholeFileNotOpened;
}

OXTSWholeFileOutcome OXTS_readtextfile(OXTStringRef p_filename, OXTStringRef& r_text)
{
	IO_handle t_file;
	OXTSWholeFileOutcome t_outcome;
	t_outcome = OXTS_openwholefile(p_filename, kOXTOpenFileModeRead, t_file);
	if (t_outcome != kOXTSWholeFileDone)
		return t_outcome;
	
    bool t_success;
	uint32_t t_size;
	bool t_is_part;
	t_size = OXTS_sizetoload(t_file, t_is_part);
	
	OXTAutoNativeCharArray t_buffer;
	t_success = t_buffer . New(t_size);
	
	if (t_success)
        t_success = OXTS_readfixed(t_buffer.Chars(), t_size, t_file) == IO_NORMAL;

    if (t_success)
    {
        OXTFileEncodingType t_file_encoding;
        OXTAutoStringRef t_text;

        t_buffer . Shrink(t_size);

        uindex_t t_bom_size;
        t_file_encoding = OXTS_resolve_BOM(t_file, t_bom_size);
        
        if (t_success)
            t_success =  OXTStringCreateWithBytes((byte_t*)t_buffer.Chars() + t_bom_size, t_buffer.CharCount() - t_bom_size, OXTS_file_to_string_encoding(t_file_encoding), false, &t_text);
        
        if (t_success)
            t_success = OXTStringNormalizeLineEndings(*t_text, 
                                                     kOXTStringLineEndingStyleLF, 
                                                     kOXTStringLineEndingOptionNormalizePSToLineEnding |
                                                     kOXTStringLineEndingOptionNormalizeLSToVT, 
                                                     r_text, 
                                                     nullptr);
    }

	t_file -> Close();
    
	if (!t_success)
		return kOXTSWholeFileNotRead;
	
	return t_is_part ? kOXTSWholeFilePartRead : kOXTSWholeFileDone;
}

OXTSWholeFileOutcome OXTS_readbinaryfile(OXTStringRef p_filename, OXTDataRef& r_data)
{
	IO_handle t_file;
	OXTSWholeFileOutcome t_outcome;
	t_outcome = OXTS_openwholefile(p_filename, kOXTOpenFileModeRead, t_file);
	if (t_outcome != kOXTSWholeFileDone)
		return t_outcome;
	
    bool t_success;
	uint32_t t_size;
	bool t_is_part;
	t_size = OXTS_sizetoload(t_file, t_is_part);
	
	OXTAutoByteArray t_buffer;
	t_success = t_buffer . New(t_size);
	
	if (t_success)
        t_success = OXTS_readfixed(t_buffer.Bytes(), t_size, t_file) == IO_NORMAL;
    
    if (t_success)
    {
		t_buffer . Shrink(t_size);
        t_success = t_buffer.CreateDataAndRelease(r_data);
    }
    
	t_file -> Close();
    
	if (!t_success)
		return kOXTSWholeFileNotRead;
	
	return t_is_part ? kOXTSWholeFilePartRead : kOXTSWholeFileDone;
}

OXTSWholeFileOutcome OXTS_writetextfile(OXTStringRef p_filename, OXTStringRef p_string, OXTStringLineEndingStyle p_line_endings)
{
    // convert the line endings before writing, and the string to a binary string.
    // (Without memory for that the file keeps what it has: opening it empties it)
    OXTAutoStringRef t_converted;
    OXTAutoDataRef t_data;
    if (!OXTStringNormalizeLineEndings(p_string, 
                                      p_line_endings, 
                                      false, 
                                      &t_converted, 
                                      nullptr) ||
        !OXTStringEncode(*t_converted, kOXTStringEncodingNative, false, &t_data))
        return kOXTSWholeFileNotWritten;
    
	IO_handle t_file;
	OXTSWholeFileOutcome t_outcome;
	t_outcome = OXTS_openwholefile(p_filename, kOXTOpenFileModeWrite, t_file);
	if (t_outcome != kOXTSWholeFileDone)
		return t_outcome;
    
	if (!t_file -> Write(OXTDataGetBytePtr(*t_data), OXTDataGetLength(*t_data)) ||
			OXTS_endwriting(t_file) != IO_NORMAL)
		t_outcome = kOXTSWholeFileNotWritten;
	
	t_file -> Close();
    
    return t_outcome;
}

OXTSWholeFileOutcome OXTS_writebinaryfile(OXTStringRef p_filename, OXTDataRef p_data)
{
	IO_handle t_file;
	OXTSWholeFileOutcome t_outcome;
	t_outcome = OXTS_openwholefile(p_filename, kOXTOpenFileModeWrite, t_file);
	if (t_outcome != kOXTSWholeFileDone)
		return t_outcome;
    
	if (!t_file -> Write(OXTDataGetBytePtr(p_data), OXTDataGetLength(p_data)) ||
			OXTS_endwriting(t_file) != IO_NORMAL)
		t_outcome = kOXTSWholeFileNotWritten;
	
	t_file -> Close();
	
    return t_outcome;
}

int64_t OXTS_fsize(IO_handle p_stream)
{
	return p_stream -> GetFileSize();
}

IO_stat OXTS_readfixed(void *p_ptr, uint32_t p_byte_size, IO_handle p_stream)
{
	if (OXTEngineAreScriptsAborted() || p_ptr == NULL || p_stream == NULL)
		return IO_ERROR;
    
    uint32_t t_read;
	
    if (!p_stream -> Read(p_ptr, p_byte_size, t_read) ||
        t_read != p_byte_size)
        return IO_ERROR;
    
    return IO_NORMAL;
}

IO_stat OXTS_readall(void *p_ptr, uint32_t p_byte_count, IO_handle p_stream, uint32_t& r_bytes_read)
{
	if (OXTEngineAreScriptsAborted() || p_ptr == NULL || p_stream == NULL)
		return IO_ERROR;
    
    // SN-2015-07-07: [[ Bug 15569 ]] Reading referenced images on Linux was
    //  always failing, since it was reading a input buffer of 4096 bytes.
    //  We should return IO_EOF in case the stream is exhausted, not an error.
    if (!p_stream -> Read(p_ptr, p_byte_count, r_bytes_read))
    {
        if (p_stream -> IsExhausted())
            return IO_EOF;
        else
            return IO_ERROR;
    }
    
    if (p_stream -> IsExhausted())
        return IO_EOF;
    
    return IO_NORMAL;
}

IO_stat OXTS_write(const void *p_ptr, uint32_t p_size, uint32_t p_count, IO_handle p_stream)
{
	if (p_stream == IO_stdin)
		return IO_NORMAL;
	
	if (p_stream == NULL)
		return IO_ERROR;
	
	uint32_t t_to_write;
	t_to_write = p_size * p_count;
	
	if (!p_stream -> Write(p_ptr, t_to_write))
		return IO_ERROR;
	
	return IO_NORMAL;
}

IO_stat OXTS_flush(IO_handle p_stream)
{
	if (!p_stream -> Flush())
		return IO_ERROR;
	return IO_NORMAL;
}

// OXT-Beyond: writes what the file still holds back, for when it is closed
// next. Closing it does that too, but tells nobody when the disk is full: the
// end of a file was missing, or all of a small one, while the write said that it
// had worked.
IO_stat OXTS_endwriting(IO_handle p_stream)
{
	if (!p_stream -> EndWriting())
		return IO_ERROR;
	return IO_NORMAL;
}

IO_stat OXTS_trunc(IO_handle p_stream)
{
	if (!p_stream -> Truncate())
		return IO_ERROR;
	return IO_NORMAL;
}

int64_t OXTS_tell(IO_handle p_stream)
{
	return p_stream -> Tell();
}

IO_stat OXTS_sync(IO_handle p_stream)
{
	if (!p_stream -> Sync())
		return IO_ERROR;
	return IO_NORMAL;
}

Boolean OXTS_eof(IO_handle p_stream)
{
	return ((uint64_t)p_stream -> Tell() == p_stream ->  GetFileSize());
}

////////////////////////////////////////////////////////////////////////////////

bool OXTS_shelltext(const void *p_bytes, size_t p_length, OXTStringRef& r_text)
{
    OXTAutoStringRef t_text;
    if (!OXTStringCreateWithNativeChars((const char_t *)p_bytes, (uindex_t)p_length, &t_text))
        return false;
    
    // SN-2014-10-14: [[ Bug 13658 ]] Get the behaviour back to what it was in 6.x:
    //  line-ending conversion for servers and Windows only
    bool t_normalize;
#ifdef _SERVER
    t_normalize = true;
#else
    t_normalize = OXTsystem -> ShellEndsLinesWithReturn();
#endif
    if (!t_normalize)
    {
        r_text = OXTValueRetain(*t_text);
        return true;
    }
    
    return OXTStringNormalizeLineEndings(*t_text, 
                                        kOXTStringLineEndingStyleLF, 
                                        kOXTStringLineEndingOptionNormalizePSToLineEnding |
                                        kOXTStringLineEndingOptionNormalizeLSToVT, 
                                        r_text, 
                                        nullptr);
}

bool OXTS_shell(OXTStringRef p_command, OXTStringRef& r_output, int& r_exit_code)
{
    // TODO Change to OXTDataRef or change Shell to OXTStringRef
    OXTAutoDataRef t_data;
    
    r_exit_code = 0;
    if (!OXTsystem -> Shell(p_command, &t_data, r_exit_code))
        return false;
    
    // MW-2013-08-07: [[ Bug 11089 ]] The OXTSystem::Shell() call returns binary data,
	//   so since uses of OXTS_runcmd() expect text, we need to do EOL conversion.
    if (!OXTOrTellScript(OXTS_shelltext(OXTDataGetBytePtr(*t_data), OXTDataGetLength(*t_data), r_output)))
        r_output = OXTValueRetain(kOXTEmptyString);
    
    return true;
}

void OXTS_startprocess(OXTNameRef p_app, OXTStringRef p_doc, intenum_t p_mode, Boolean p_elevated)
{
    OXTsystem -> StartProcess(p_app, p_doc, p_mode, p_elevated);
}

void OXTS_closeprocess(uint2 p_index)
{
    OXTsystem -> CloseProcess(p_index);
}

void OXTS_checkprocesses(void)
{
    OXTsystem -> CheckProcesses();
}

void OXTS_kill(int4 p_pid, int4 p_signal)
{
    OXTsystem -> Kill(p_pid, p_signal);
}

void OXTS_killall(void)
{
    OXTsystem -> KillAll();
}

bool OXTSTextConvertToUnicode(OXTTextEncoding p_encoding, const void *p_input, uint4 p_input_length, void *p_output, uint4 p_output_length, uint4& r_used)
{
	return OXTsystem -> TextConvertToUnicode(p_encoding, p_input, p_input_length, p_output, p_output_length, r_used);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTS_getDNSservers(OXTListRef& r_list)
{
    return OXTsystem -> GetDNSservers(r_list);
}

////////////////////////////////////////////////////////////////////////////////

Boolean OXTS_poll(real8 p_delay, int p_fd)
{
    return OXTsystem -> Poll(p_delay, p_fd);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTS_isinteractiveconsole(int p_fd)
{
    return OXTsystem -> IsInteractiveConsole(p_fd);
}

////////////////////////////////////////////////////////////////////////////////

uint32_t OXTS_getsyserror(void)
{
    return OXTsystem -> GetSystemError();
}

bool OXTS_mcisendstring(OXTStringRef p_command, OXTStringRef& r_result, bool& r_error)
{
    OXTWindowsSystemServiceInterface *t_service;
    t_service = (OXTWindowsSystemServiceInterface *)OXTsystem -> QueryService(kOXTServiceTypeWindowsSystem);
    
    if (t_service != nil)
        return t_service -> OXTISendString(p_command, r_result, r_error);
	
    return OXTStringCreateWithCString("not supported", r_result);
}

////////////////////////////////////////////////////////////////////////////////
