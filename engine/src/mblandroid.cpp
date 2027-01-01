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

#include <android/log.h>
#include <dlfcn.h>

#include "prefix.h"

#include "system.h"
#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "globals.h"
#include "scriptresult.h"
#include "uidc.h"

#include "mblandroid.h"
#include "variable.h"

#include "socket.h"
#include "mblandroidutil.h"

////////////////////////////////////////////////////////////////////////////////

extern bool OXTSystemLaunchUrl(OXTStringRef p_url);

////////////////////////////////////////////////////////////////////////////////

bool OXTAndroidSystem::Initialize(void)
{
    IO_stdin = OXTsystem -> OpenFd(0, kOXTOpenFileModeRead);
    IO_stdout = OXTsystem -> OpenFd(1, kOXTOpenFileModeWrite);
    IO_stderr = OXTsystem -> OpenFd(2, kOXTOpenFileModeWrite);
    
	return true;
}

void OXTAndroidSystem::Finalize(void)
{
}

////////////////////////////////////////////////////////////////////////////////

OXTServiceInterface *OXTAndroidSystem::QueryService(OXTServiceType type)
{
    return nil;
}

////////////////////////////////////////////////////////////////////////////////

void OXTAndroidSystem::Debug(OXTStringRef p_string)
{
    OXTAutoStringRefAsUTF8String t_utf8_string;
    if (t_utf8_string . Lock(p_string))
		__android_log_print(ANDROID_LOG_INFO, "LiveCode", "%s", *t_utf8_string);
}

////////////////////////////////////////////////////////////////////////////////

OXTSystemInterface *OXTMobileCreateAndroidSystem(void)
{
	return new OXTAndroidSystem;
}

////////////////////////////////////////////////////////////////////////////////

Boolean OXTAndroidSystem::GetDevices(OXTStringRef& r_devices)
{
    return False;
}

Boolean OXTAndroidSystem::GetDrives(OXTStringRef& r_drives)
{
    return False;
}

void OXTAndroidSystem::CheckProcesses(void)
{
    return;
}

bool OXTAndroidSystem::StartProcess(OXTNameRef p_name, OXTStringRef p_doc, intenum_t p_mode, Boolean p_elevated)
{
    return false;
}

void OXTAndroidSystem::CloseProcess(uint2 p_index)
{
    return;
}

void OXTAndroidSystem::Kill(int4 p_pid, int4 p_sig)
{
    return;
}

void OXTAndroidSystem::KillAll(void)
{
    return;
}

Boolean OXTAndroidSystem::Poll(real8 p_delay, int p_fd)
{
    return False;
}

Boolean OXTAndroidSystem::IsInteractiveConsole(int p_fd)
{
    return False;
}

void OXTAndroidSystem::LaunchDocument(OXTStringRef p_document)
{
    return;
}

void OXTAndroidSystem::LaunchUrl(OXTStringRef p_url)
{
    // AL-2014-06-26: [[ Bug 12700 ]] Implement launch url
	if (!OXTSystemLaunchUrl(p_url))
        OXTScriptResultSet("no association");
}

// OXT-Beyond: Android has none, and says so as Linux does. Before, `do ... as`
// did nothing and left the result as it was, and `the alternateLanguages` threw
// an error.
void OXTAndroidSystem::DoAlternateLanguage(OXTStringRef p_script, OXTStringRef p_language)
{
    OXTScriptResultSet("alternate language not found");
}

bool OXTAndroidSystem::AlternateLanguages(OXTListRef& r_list)
{
    r_list = OXTValueRetain(kOXTEmptyList);
    return true;
}

// The DNS servers of the network Android routes through, one address a line,
// as the Java layer finds them (Engine.getDNSServers). LiveCode 9.6.3
// answered false here, so `the dnsServers` threw (error 198) on every
// Android device; now it answers the list, and empty when Android tells the
// app nothing (no network, or no ACCESS_NETWORK_STATE permission), as the
// desktop engines answer empty when they find none.
bool OXTAndroidSystem::GetDNSservers(OXTListRef& r_list)
{
    OXTAutoStringRef t_servers;
    OXTAndroidEngineRemoteCall("getDNSServers", "x", &(&t_servers));

    OXTAutoListRef t_list;
    if (!OXTListCreateMutable('\n', &t_list))
        return false;

    if (*t_servers != nil && !OXTStringIsEmpty(*t_servers))
    {
        OXTAutoArrayRef t_lines;
        if (!OXTStringSplit(*t_servers, OXTSTR("\n"), nil, kOXTCompareExact, &t_lines))
            return false;
        uindex_t t_count = OXTArrayGetCount(*t_lines);
        for (uindex_t i = 1; i <= t_count; i++)
        {
            OXTValueRef t_line;
            if (OXTArrayFetchValueAtIndex(*t_lines, i, t_line) &&
                !OXTStringIsEmpty((OXTStringRef)t_line) &&
                !OXTListAppend(*t_list, t_line))
                return false;
        }
    }

    return OXTListCopy(*t_list, r_list);
}

void OXTAndroidSystem::ShowMessageDialog(OXTStringRef p_title,
                                        OXTStringRef p_message)
{
    if (OXTscreen == nil)
        return;
    
    OXTscreen -> popupanswerdialog(nil, 0, 0, p_title, p_message, true);
}

////////////////////////////////////////////////////////////////////////////////
