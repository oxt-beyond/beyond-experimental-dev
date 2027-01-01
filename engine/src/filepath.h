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

#ifndef __FILEPATH_H__
#define __FILEPATH_H__

#include "foundation.h"

extern bool OXTPathIsRemoteURL(OXTStringRef p_path);
extern bool OXTPathIsAbsolute(OXTStringRef p_path);
extern bool OXTPathAppend(OXTStringRef p_base, OXTStringRef p_path, OXTStringRef &r_new);

// Takes "..", "." and what is between two slashes that have nothing between them out of a path
// False if there is no memory for it
extern bool OXTU_fix_path(OXTStringRef in, OXTStringRef& r_out);

#endif//__FILEPATH_H__
