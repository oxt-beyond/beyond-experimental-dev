/*                                                                     -*-c++-*-
 Copyright (C) 2017 LiveCode Ltd.
 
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

#include "system-private.h"

#include <foundation-auto.h>

/* ================================================================
 * Linux Handle Class
 * ================================================================ */

/* The __OXTSLibraryHandleLinux class is a specialization of the POSIX handle
 * implementation. It overrides CreateWithAddress to handle the case where an
 * address in the executable is given, in this case, dladdr does not return
 * a dlopen'able dli_fname, but the link_map does. Additionally, it implements
 * CopyNativePath by using dlinfo and RTLD_DI_LINKMAP. This returns a usable
 * path in all cases *except* when the handle belongs to the executable image.
 * In this case, /proc/self/exe is fetched, resolved and returned as the
 * path of the library (CopyProgramPath).
 */

#include "system-library-posix.hpp"

#include <errno.h>
#include <link.h>
#include <stdlib.h>
#include <string.h>
#include <sys/auxv.h>
#include <sys/stat.h>
#include <unistd.h>

class __OXTSLibraryHandleLinux: public __OXTSLibraryHandlePosix
{
public:
    /* This function will not work 100% correctly (for all addresses) until
     * we compile with PIC. */
    bool CreateWithAddress(void *p_address)
    {
        void *t_dl_handle = nullptr;
        
        /* We use dladdr1 to get both the Dl_info and the link map entry. */
        Dl_info t_addr_info;
        struct link_map *t_link_map = nullptr;
        if (dladdr1(p_address,
                   &t_addr_info,
                   (void **)&t_link_map,
                   RTLD_DL_LINKMAP) != 0)
        {
            /* If the link_map has a non-empty l_name, then we can use that to
             * open another handle to the library.
             * Otherwise, if it has a non-empty Dl_info.fli_name then we take it
             * to be in the main executable. */
            if (*(t_link_map->l_name) != '\0')
            {
                t_dl_handle = dlopen(t_link_map->l_name,
                                     RTLD_LAZY);
        
            }
            else if (*(t_addr_info.dli_fname) != '\0')
            {
                t_dl_handle = dlopen(NULL,
                                     RTLD_LAZY);
            }
        }

        if (t_dl_handle == nullptr)
        {
            /* TODO: Use dlerror */
            return __OXTSLibraryThrowCreateWithAddressFailed(p_address);
        }
        
        m_handle = t_dl_handle;
        
        return true;
    }
    
    bool
    CopyNativePath(OXTStringRef& r_native_path) const
    {
        struct link_map *t_link_map = nullptr;
        if (dlinfo(m_handle,
                   RTLD_DI_LINKMAP,
                   &t_link_map) != 0)
        {
            return __OXTSLibraryThrowResolvePathFailed();
        }

        /* If the link_map is NULL, or the l_name field is NULL or the l_name
         * field is "", then we take it to be the main executable and use a
         * different approach. */
        if (t_link_map == nullptr ||
            t_link_map->l_name == NULL ||
            *(t_link_map->l_name) == '\0')
        {
            char *t_path = CopyProgramPath();
            if (t_path == nullptr)
            {
                return __OXTSLibraryThrowResolvePathFailed();
            }
            bool t_success = OXTStringCreateWithSysString(t_path,
                                                         r_native_path);
            free(t_path);
            return t_success;
        }
            
        return OXTStringCreateWithSysString(t_link_map->l_name, r_native_path);
    }

private:
    /* The path of the program that runs, which the caller frees.
     *
     * OXT-Beyond: where there is no /proc to read it in, it is what the program was
     * started as. A web server can run its programs in a folder that is all they see
     * of the disk, without a /proc: the server engine crashed there as it started.
     * (The name comes first if it is a path: for a script that names its program in a
     * #! line, the other one is the script.) */
    static char *
    CopyProgramPath(void)
    {
        char *t_path =
                realpath("/proc/self/exe",
                         nullptr);
        if (t_path == nullptr &&
            strchr(program_invocation_name, '/') != nullptr)
        {
            t_path = realpath(program_invocation_name,
                              nullptr);
        }
        if (t_path == nullptr)
        {
            t_path = realpath(reinterpret_cast<const char *>(getauxval(AT_EXECFN)),
                              nullptr);
        }
        return t_path;
    }
};

typedef class __OXTSLibraryHandleLinux __OXTSLibraryHandle;

