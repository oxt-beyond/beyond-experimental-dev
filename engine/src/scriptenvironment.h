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

#ifndef __OXT_SCRIPT_ENVIRONMENT__
#define __OXT_SCRIPT_ENVIRONMENT__

// What a script of another language calls. It returns a text from malloc, which the one
// who called it has to give back, or nil if it has none.
typedef char *(*OXTScriptEnvironmentCallback)(const char* const* p_arguments, unsigned int p_argument_count);

class OXTScriptEnvironment
{
public:
	virtual ~OXTScriptEnvironment() {}

	virtual void Retain(void) = 0;
	virtual void Release(void) = 0;

	virtual bool Define(const char *p_function, OXTScriptEnvironmentCallback p_callback) = 0;

	virtual void Run(OXTStringRef p_script, OXTStringRef& r_output) = 0;

	virtual char *Call(const char *p_method, const char** p_arguments, unsigned int p_argument_count) = 0;
};

#endif
