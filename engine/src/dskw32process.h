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

#ifndef __DSKW32PROCESS_H__
#define __DSKW32PROCESS_H__

#include "dskw32files.h"

////////////////////////////////////////////////////////////////////////////////

// The part of the Windows system that starts other programs, shell(), "open
// process" and "kill process", and the environment that they get
struct OXTWindowsProcesses: public OXTWindowsFiles
{
	virtual bool Shell(OXTStringRef p_command, OXTDataRef& r_data, int& r_retcode);
	virtual bool ShellEndsLinesWithReturn(void) { return true; }
	virtual void CheckProcesses(void);
	virtual bool StartProcess(OXTNameRef p_name, OXTStringRef p_doc, intenum_t p_mode, Boolean p_elevated);
	virtual void CloseProcess(uint2 p_index);
	virtual void Kill(int4 p_pid, int4 p_sig);
	virtual void KillAll(void);

	virtual void SetEnv(OXTStringRef p_name, OXTStringRef p_value);
	virtual bool GetEnv(OXTStringRef p_name, OXTStringRef& r_value);

private:
	bool StartElevatedProcess(OXTStringRef p_cmd_line, struct OXTWindowsProgram& r_program, bool& r_access_denied);
};

////////////////////////////////////////////////////////////////////////////////

#endif
