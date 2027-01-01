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

#ifndef __OXT_MODE_INSTALLER__
#define __OXT_MODE_INSTALLER__

// What the installer's engine asks of the system (mode_installer_lnx.cpp, mode_installer_osx.mm
// and mode_installer_w32.cpp)

#include "deploy.h"
#include "capsule.h"

// Something that is not entirely obvious, but follows directly from the static nature of
// executables is that (at least on Windows) the compiler assumes it can fix the address of
// sections at the point of compilation. This means that we cannot use the variable addresses
// directly, and must search for the section's address dynamically at runtime.

// The section with the installer's stacks, or nil when the program has none
OXTCapsuleInfo *OXTInstallerFindProject(void);

// The section with what it installs, or nil when the program has none (on Linux and Windows:
// a Mac's installer has a file beside the program, mode_installer-nomac.cpp the two others)
OXTCapsuleInfo *OXTInstallerFindPayloadSection(void);

// What the installer that runs installs, until OXTInstallerUnmapPayload. When it has nothing,
// this is false and the result says so.
bool OXTInstallerFindPayload(const void *&r_payload_data, uint32_t &r_payload_size);

// The bytes of a file with a payload, which are there until OXTInstallerUnmapPayload. False
// when they cannot be had, as on Linux, where the payload is always in the program.
bool OXTInstallerMapPayload(const char *p_file_name, const void *&r_payload_data, uint32_t &r_payload_size);

void OXTInstallerUnmapPayload(void);

#endif
