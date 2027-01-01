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

// What Windows does of its own in the IDE's engine

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "exec.h"
#include "globals.h"
#include "oxterror.h"
#include "mode.h"
#include "osspec.h"
#include "variable.h"
#include "scriptresult.h"

#include <process.h>
#include <dbghelp.h>

// (mode_development.cpp: the crashReportSettings)
extern Boolean OXTcrashreportverbose;
extern OXTStringRef OXTcrashreportfilename;

////////////////////////////////////////////////////////////////////////////////

typedef BOOL (WINAPI *MiniDumpWriteDumpPtr)(HANDLE, DWORD, HANDLE, MINIDUMP_TYPE, PMINIDUMP_EXCEPTION_INFORMATION, PMINIDUMP_USER_STREAM_INFORMATION, PMINIDUMP_CALLBACK_INFORMATION);

LONG WINAPI unhandled_exception_filter(struct _EXCEPTION_POINTERS *p_exception_info)
{
	if (OXTStringIsEmpty(OXTcrashreportfilename))
		return EXCEPTION_EXECUTE_HANDLER;

	HMODULE t_dbg_help_module = NULL;
	t_dbg_help_module = LoadLibraryA("dbghelp.dll");

	MiniDumpWriteDumpPtr t_write_minidump = NULL;
	if (t_dbg_help_module != NULL)
		t_write_minidump = (MiniDumpWriteDumpPtr)GetProcAddress(t_dbg_help_module, "MiniDumpWriteDump");

    HANDLE t_file = nullptr;
    if (t_write_minidump != nullptr)
    {
        OXTAutoStringRef t_path;
        OXTAutoStringRefAsWString t_path_w32;
        if (OXTS_resolvepath(OXTcrashreportfilename, &t_path) &&
            t_path_w32.Lock(*t_path))
        {
            t_file = CreateFileW(*t_path_w32, GENERIC_WRITE, 0, nullptr,
                                 CREATE_ALWAYS, 0, nullptr);
        }
    }

	BOOL t_minidump_written = FALSE;
	if (t_file != NULL)
	{
		MINIDUMP_EXCEPTION_INFORMATION t_info;
		t_info . ThreadId = GetCurrentThreadId();
		t_info . ExceptionPointers = p_exception_info;
		t_info . ClientPointers = FALSE;
		t_minidump_written = t_write_minidump(GetCurrentProcess(), GetCurrentProcessId(), t_file, OXTcrashreportverbose ? MiniDumpWithDataSegs : MiniDumpNormal, &t_info, NULL, NULL);
	}

	if (t_file != NULL)
		CloseHandle(t_file);

	if (t_dbg_help_module != NULL)
		FreeLibrary(t_dbg_help_module);

	return EXCEPTION_EXECUTE_HANDLER;
}

void OXTModeSetupCrashReporting(void)
{
	SetUnhandledExceptionFilter(unhandled_exception_filter);
}

////////////////////////////////////////////////////////////////////////////////

// Pixel scaling can be enabled in Development mode
bool OXTModeCanEnablePixelScaling()
{
	return true;
}

// IM-2014-08-08: [[ Bug 12372 ]] Allow IDE pixel scaling to be enabled / disabled
// on startup depending on the usePixelScaling registry value
bool OXTModeGetPixelScalingEnabled()
{
    OXTAutoStringRef t_type, t_error;
    OXTAutoValueRef t_value;
	OXTS_query_registry(OXTSTR("HKEY_CURRENT_USER\\Software\\LiveCode\\IDE\\usePixelScaling"), &t_value, &t_type, &t_error);

	if (!OXTScriptResultIsEmpty())
	{
		OXTScriptResultClear();
		return true;
	}

	// IM-2014-08-14: [[ Bug 12372 ]] PixelScaling is enabled by default.
	if (OXTValueIsEmpty(*t_value))
        return true;
    
    bool t_result;
    OXTExecContext ctxt(nil, nil, nil);
    if (!ctxt . ConvertToBool(*t_value, t_result))
        return false;
    
    return t_result;
}

////////////////////////////////////////////////////////////////////////////////

// The engine once more, as another program (revRelicense)
void OXTModeStartEngineAgain(OXTStringRef p_path)
{
    OXTAutoStringRefAsUTF8String t_path;
    t_path . Lock(p_path);
	_spawnl(_P_NOWAIT, *t_path, *t_path, NULL);
}

////////////////////////////////////////////////////////////////////////////////

// The IDE is one, whatever its first stack is
bool OXTModeHandleRelaunch(OXTStringRef &r_id)
{
	r_id = OXTValueRetain(OXTSTR("LiveCodeTools"));
	return true;
}
