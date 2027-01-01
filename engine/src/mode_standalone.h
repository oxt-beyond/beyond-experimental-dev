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

#ifndef __OXT_MODE_STANDALONE__
#define __OXT_MODE_STANDALONE__

#include "deploy.h"
#include "capsule.h"

////////////////////////////////////////////////////////////////////////////////

// What the deploy command has put into this program. Its size is 0 in an engine that is no
// standalone yet.
const volatile OXTCapsuleInfo& OXTStandaloneGetCapsuleInfo(void);

////////////////////////////////////////////////////////////////////////////////

// This structure contains the information we collect from reading in the
// project.
struct OXTStandaloneCapsuleInfo
{
	uint32_t origin;
	
	OXTStack *stack;
	bool done;
};

// What is called with each section of the capsule (OXTCapsuleOpen), with the structure above
// as its state
bool OXTStandaloneCapsuleCallback(void *self, const uint8_t *digest, OXTCapsuleSectionType type, uint32_t length, IO_handle stream);

#endif
