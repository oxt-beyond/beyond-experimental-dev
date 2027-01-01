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

// revXML on Windows (revxml_posix.cpp has the other systems')

#include <windows.h>

#include <revolution/external.h>

#include "cxml.h"

extern void REVXML_INIT();
extern void REVXML_QUIT();

extern "C" BOOL XMLCALL xmlDllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved);

BOOL WINAPI DllMain(HINSTANCE tInstance, DWORD dwReason, LPVOID lpReserved)
{
	if (dwReason == DLL_PROCESS_ATTACH)
		REVXML_INIT();
	else if (dwReason == DLL_PROCESS_DETACH)
		REVXML_QUIT();

	return xmlDllMain(tInstance, dwReason, lpReserved);
}

// The URL comes in the path form that os_path_resolve made of it
//   ("http:\\host\doc.xml"), which would be escaped as "http:%5C%5C...":
//   its '\' are made '/' again first, as libxml2 does with a URL that is
//   still in that form (xmlNewInputFromUrl).
void revxml_url_from_resolved(char *x_url)
{
	for (char *t_char = x_url; *t_char != '\0'; t_char++)
		if (*t_char == '\\')
			*t_char = '/';
}

// "/C:/dir/doc.xml", from "file:///C:/dir/doc.xml"
const char *revxml_path_from_file_url(const char *p_path)
{
	return p_path + 1;
}

// "\\host\doc.xml", of a URL in that path form
bool revxml_begins_resolved_host(const char *p_url)
{
	return p_url[0] == '\\' && p_url[1] == '\\';
}
