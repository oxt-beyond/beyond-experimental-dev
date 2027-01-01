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

#include <windows.h>
#include <cstring>
#include <revolution/owned.h>
#include <revolution/support.h>
#include <core.h>

char *string_from_utf16(const unsigned short *p_utf16_string, int p_utf16_length, int *r_length)
{
	char *t_string;
	t_string = (char *)malloc(p_utf16_length + 1);
	if (t_string == NULL)
		return NULL;

	int t_length;
	t_length = WideCharToMultiByte(1252, 0, (LPCWSTR)p_utf16_string, p_utf16_length, t_string, p_utf16_length, NULL, NULL);
	t_string[t_length] = '\0';
	if (r_length != NULL)
		*r_length = t_length;
	return t_string;
}

char *string_to_utf8(const char *p_native_path)
{
	int t_length;
	t_length = (int)strlen(p_native_path) + 1;

	ExternalOwned<WCHAR> t_utf16_path((WCHAR *)malloc(sizeof(WCHAR) * t_length));
	if (!t_utf16_path)
		return NULL;
	MultiByteToWideChar(1252, MB_PRECOMPOSED, p_native_path, t_length, t_utf16_path.get(), t_length);

	int t_utf8_length;
	t_utf8_length = WideCharToMultiByte(CP_UTF8, 0, t_utf16_path.get(), t_length, NULL, 0, NULL, NULL);

	char *t_utf8_path;
	t_utf8_path = (char *)malloc(t_utf8_length);
	if (t_utf8_path == NULL)
		return NULL;

	WideCharToMultiByte(CP_UTF8, 0, t_utf16_path.get(), t_length, t_utf8_path, t_utf8_length, NULL, NULL);

	return t_utf8_path;
}

char *os_path_to_native_utf8(const char *p_path)
{
	ExternalOwned<char> t_native_path(os_path_to_native(p_path));
	return t_native_path ? string_to_utf8(t_native_path.get()) : NULL;
}

char *os_path_to_native(const char *p_path)
{
	char *t_path;
	t_path = strdup(p_path);

	char *dptr;
	dptr = t_path;

	if (dptr == NULL || !*dptr)
		return dptr;

	do {
		if (*dptr == '/')
			*dptr = '\\';
	} while (*++dptr);

	return t_path;
}


char *os_path_from_native(const char *p_native_path)
{
	char *t_path;
	t_path = strdup(p_native_path);

	char *dptr;
	dptr = t_path;

	if (dptr == NULL || !*dptr)
		return dptr;

	do {
		if (*dptr == '\\')
			*dptr = '/';
	} while (*++dptr);

	return t_path;
}


static char *get_current_directory()
{
	char *dptr = (char *)malloc(PATH_MAX + 2);
	if (dptr != NULL && GetCurrentDirectoryA(PATH_MAX + 1, dptr) == 0)
		dptr[0] = '\0';
	return dptr;
}

char *os_path_resolve(const char *p_native_path)
{
	if (p_native_path != NULL)
		return os_path_to_native(p_native_path);

	ExternalOwned<char> t_path(get_current_directory());
	return t_path ? os_path_to_native(t_path.get()) : NULL;
}

// (A '/' is never a part of another letter, in UTF-8 as in the code page)
char *os_path_utf8_to_native_utf8(const char *p_path)
{
	return os_path_to_native(p_path);
}

char *os_path_resolve_utf8(const char *p_path)
{
	return os_path_utf8_to_native_utf8(p_path);
}

static WCHAR *wide_from_utf8(const char *p_string)
{
	int t_length;
	t_length = MultiByteToWideChar(CP_UTF8, 0, p_string, -1, NULL, 0);

	WCHAR *t_wide;
	t_wide = (WCHAR *)malloc(sizeof(WCHAR) * (t_length + 1));
	if (t_wide == NULL)
		return NULL;
	t_wide[MultiByteToWideChar(CP_UTF8, 0, p_string, -1, t_wide, t_length)] = '\0';
	return t_wide;
}

FILE *os_file_open_utf8(const char *p_path, const char *p_mode)
{
	ExternalOwned<WCHAR> t_path(wide_from_utf8(p_path)), t_mode(wide_from_utf8(p_mode));
	return t_path && t_mode ? _wfopen(t_path.get(), t_mode.get()) : NULL;
}

int os_file_delete_utf8(const char *p_path)
{
	ExternalOwned<WCHAR> t_path(wide_from_utf8(p_path));
	return t_path ? _wunlink(t_path.get()) : -1;
}

bool os_file_exists_utf8(const char *p_path)
{
	ExternalOwned<WCHAR> t_path(wide_from_utf8(p_path));
	return t_path && GetFileAttributesW(t_path.get()) != INVALID_FILE_ATTRIBUTES;
}
