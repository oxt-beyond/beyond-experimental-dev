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

// revXML on all systems but Windows (revxml_w32.cpp)

#include <revolution/external.h>

#include "cxml.h"

// A URL stays as it is when os_path_resolve has had it
void revxml_url_from_resolved(char *x_url)
{
}

// "/dir/doc.xml", from "file:///dir/doc.xml"
const char *revxml_path_from_file_url(const char *p_path)
{
	return p_path;
}

// A URL never has the form of a path here
bool revxml_begins_resolved_host(const char *p_url)
{
	return false;
}
