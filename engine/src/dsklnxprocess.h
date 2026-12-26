/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

#ifndef __DSKLNXPROCESS_H__
#define __DSKLNXPROCESS_H__

#include "dsklnxfiles.h"

////////////////////////////////////////////////////////////////////////////////

// The part of the Linux system that starts other programs, shell(), "open
// process" and "kill process", and the environment that they get
class MCLinuxProcesses: public MCLinuxFiles
{
public:
    virtual bool Shell(MCStringRef p_filename, MCDataRef& r_data, int& r_retcode);
    virtual void CheckProcesses(void);
    virtual bool StartProcess(MCNameRef p_name, MCStringRef p_doc, intenum_t p_mode, Boolean p_elevated);
    virtual void CloseProcess(uint2 p_index);
    virtual void Kill(int4 p_pid, int4 p_sig);
    virtual void KillAll(void);

    virtual void SetEnv(MCStringRef p_name, MCStringRef p_value);
    virtual bool GetEnv(MCStringRef p_name, MCStringRef& r_value);
};

// Reads from fd no longer wait
Boolean MCS_lnx_nodelay(int4 fd);

////////////////////////////////////////////////////////////////////////////////

#endif
