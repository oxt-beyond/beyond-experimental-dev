/*                                                                     -*-c++-*-
Copyright (C) 2015-2016 LiveCode Ltd.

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

#include <foundation.h>
#include <foundation-system.h>

/* ================================================================
 * System identification
 * ================================================================ */

extern "C" OXT_DLLEXPORT_DEF void
OXTSystemExecGetOperatingSystem (OXTStringRef & r_string)
{
	const char t_os[] =
#if defined(__MAC__)
		"mac"
#elif defined(__WINDOWS__)
		"windows"
#elif defined(__ANDROID__)
		"android"
#elif defined(__LINUX__)
		"linux"
#elif defined(__EMSCRIPTEN__)
		"emscripten"
#else
#  error "Unrecognized operating system"
#endif
		;

	(void)OXTStringCreateWithCString (t_os, r_string);
}

extern "C" OXT_DLLEXPORT_DEF void
OXTSystemExecGetArchitecture(OXTStringRef & r_string)
{
    (void)OXTSInfoGetArchitecture(r_string);
}

/* ================================================================
 * Command-line information
 * ================================================================ */

extern "C" OXT_DLLEXPORT_DEF void
OXTSystemExecGetCommandName (OXTStringRef & r_string)
{
	(void)OXTSCommandLineGetName (r_string);
}

extern "C" OXT_DLLEXPORT_DEF void
OXTSystemExecGetCommandArguments (OXTProperListRef & r_list)
{
	(void)OXTSCommandLineGetArguments (r_list);
}

/* ================================================================
 * System error information
 * ================================================================ */

extern "C" OXT_DLLEXPORT_DEF void
OXTSystemEvalErrorCode (uint32_t & r_code)
{
	r_code = OXTSErrorGetCode ();
}

extern "C" OXT_DLLEXPORT_DEF void
OXTSystemEvalErrorDescription (OXTStringRef & r_string)
{
	(void)OXTSErrorGetDescription (OXTSErrorGetCode (), r_string);
}

////////////////////////////////////////////////////////////////

extern "C" bool com_livecode_system_Initialize (void)
{
	return true;
}

extern "C" void com_livecode_system_Finalize (void)
{
}

////////////////////////////////////////////////////////////////
