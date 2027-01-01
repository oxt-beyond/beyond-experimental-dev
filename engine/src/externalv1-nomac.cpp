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

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "externalv1.h"

// (The Mac alone has kinds of values of its own: mac-externalv1.cpp)

OXTExternalError OXTExternalVariableStoreSystemValue(OXTExternalVariableRef var, OXTExternalValueOptions p_options, void *p_value)
{
	return kOXTExternalErrorInvalidValueType;
}

OXTExternalError OXTExternalVariableFetchSystemValue(OXTExternalVariableRef var, OXTExternalValueOptions p_options, void *p_value)
{
	return kOXTExternalErrorInvalidValueType;
}

OXTExternalError OXTExternalVariableAppendSystemValue(OXTExternalVariableRef var, OXTExternalValueOptions p_options, void *p_value)
{
	return kOXTExternalErrorInvalidValueType;
}
