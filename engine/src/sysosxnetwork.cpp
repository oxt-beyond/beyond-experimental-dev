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

// (This was in opensslsocket.cpp)

#include "osxprefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "osspec.h"

#include <SystemConfiguration/SCDynamicStore.h>
#include <SystemConfiguration/SCDynamicStoreKey.h>
#include <SystemConfiguration/SCSchemaDefinitions.h>

// SN-2014-12-22: [[ Bug 14278 ]] Parameter added to choose a UTF-8 string.
extern char *osx_cfstring_to_cstring(CFStringRef p_string, bool p_release, bool p_utf8_string);

////////////////////////////////////////////////////////////////////////////////

// The address of the interface that is used to connect to the internet
bool MCS_hostaddress(MCStringRef &r_host_address)
{
#if defined(_MAC_DESKTOP)
    bool t_success;
    t_success = true;
    
    SCDynamicStoreRef t_store;
    t_store = NULL;
    if (t_success)
    {
        t_store = SCDynamicStoreCreate(kCFAllocatorDefault, CFSTR("JSEvaluator"), NULL, NULL);
        if (t_store == NULL)
            t_success = false;
    }
    
    CFStringRef t_network_key;
    t_network_key = NULL;
    if (t_success)
    {
        t_network_key = SCDynamicStoreKeyCreateNetworkGlobalEntity(kCFAllocatorDefault, kSCDynamicStoreDomainState, kSCEntNetIPv4);
        if (t_network_key == NULL)
            t_success = false;
    }
    
    CFDictionaryRef t_network_value;
    t_network_value = NULL;
    if (t_success)
    {
        t_network_value = (CFDictionaryRef)SCDynamicStoreCopyValue(t_store, t_network_key);
        if (t_network_value == NULL)
            t_success = false;
    }
    
    CFStringRef t_interface;
    t_interface = NULL;
    if (t_success)
    {
        t_interface = (CFStringRef)CFDictionaryGetValue(t_network_value, kSCDynamicStorePropNetPrimaryInterface);
        if (t_interface == NULL)
            t_success = false;
    }
    
    CFStringRef t_interface_key;
    t_interface_key = NULL;
    if (t_success)
    {
        t_interface_key = (CFStringRef)SCDynamicStoreKeyCreateNetworkInterfaceEntity(kCFAllocatorDefault, kSCDynamicStoreDomainState, t_interface, kSCEntNetIPv4);
        if (t_interface_key == NULL)
            t_success = false;
    }
    
    CFDictionaryRef t_interface_value;
    t_interface_value = NULL;
    if (t_success)
    {
        t_interface_value = (CFDictionaryRef)SCDynamicStoreCopyValue(t_store, t_interface_key);
        if (t_interface_value == NULL)
            t_success = false;
    }
    
    char *t_result;
    t_result = NULL;
    if (t_success)
    {
        CFArrayRef t_addresses;
        t_addresses = (CFArrayRef)CFDictionaryGetValue(t_interface_value, CFSTR("Addresses"));
        if (t_addresses != NULL)
        {
            CFStringRef t_string;
            t_string = (CFStringRef)CFArrayGetValueAtIndex(t_addresses, 0);
            if (t_string != NULL)
                t_result = osx_cfstring_to_cstring(t_string, false, false);
        }
    }
    
    if (t_interface_value != NULL)
        CFRelease(t_interface_value);
    
    if (t_interface_key != NULL)
        CFRelease(t_interface_key);
    
    if (t_network_value != NULL)
        CFRelease(t_network_value);
    
    if (t_network_key != NULL)
        CFRelease(t_network_key);
    
    if (t_store != NULL)
        CFRelease(t_store);
    
    bool t_created = MCStringCreateWithCString(t_result, r_host_address);
    free(t_result);
    return t_created;
#else
    // (the server engine has never said)
    r_host_address = MCValueRetain(kMCEmptyString);
    return true;
#endif
}

////////////////////////////////////////////////////////////////////////////////
