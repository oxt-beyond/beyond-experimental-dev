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

#include <cstring>
#include <cctype>
#include <cstdlib>
#include <unistd.h>
#if !defined(TARGET_SUBPLATFORM_ANDROID)
#include <pwd.h>
#endif
#include <sys/stat.h>

#include <revolution/owned.h>
#include <revolution/support.h>

#define PATH_MAX 4096
#define stricmp strcasecmp

typedef int int4;

char *string_from_utf16(const unsigned short *p_string, int p_length, int *r_length)
{
	char *t_result;
	t_result = (char *)malloc(p_length);
	if (t_result == NULL)
		return NULL;
	for(int i = 0; i < p_length; ++i)
		t_result[i] = p_string[i];
	if (r_length != NULL)
		*r_length = p_length;
	return t_result;
}

// Turn an ISO8859-1 encoded string as UTF-8.
char *string_to_utf8(const char *p_string)
{
	char *t_utf8_string;
	t_utf8_string = (char *)malloc(strlen(p_string) * 2 + 1);
	if (t_utf8_string == NULL)
		return NULL;
	
	int i, j;
	for(i = 0, j = 0; p_string[i] != '\0'; ++i)
	{
		unsigned int v;
		v = ((unsigned char *)p_string)[i];

        if (v < 128)
			t_utf8_string[j++] = v;
		else
		{
            // SN-2015-03-11: [[ Bug 14413 ]] Do the expected shift
            t_utf8_string[j++] = (0xC0 | (v >> 6));
            t_utf8_string[j++] = (0x80 | (v & 63));
		}
    }

	t_utf8_string[j] = '\0';

	return t_utf8_string;
}

// LINUX implimentation of externals.
char *os_path_to_native(const char *p_path)
{
	return (strdup(p_path));
}

char *os_path_to_native_utf8(const char *p_path)
{
	return string_to_utf8(p_path);
}

char *os_path_utf8_to_native_utf8(const char *p_path)
{
	return (strdup(p_path));
}

char *os_path_from_native(const char *p_native_path)
{
	return (strdup(p_native_path));
}


// OXT-Beyond: the path os_path_resolve returns is the caller's to free with
//   free (support.h), as on Mac and Windows, and every external here frees it
//   so. It was made with new[] here (strclone), which free then freed with
//   the wrong function (AddressSanitizer reported it in revZip), and the
//   steps in between freed new[] memory with delete.
char *get_current_directory()
{
	char *dptr = (char *)malloc(PATH_MAX + 2);
	if (dptr == NULL)
		return NULL;
	if (getcwd(dptr, PATH_MAX) == NULL)
		dptr[0] = '\0';
	return dptr;
}

// How many links os_path_resolve follows one after the other: as many as the
//   system does. Links that lead back to themselves have no end.
enum { kMaxLinks = 40 };

static char *resolve_path(const char *p_native_path, int p_links)
{
	if (p_native_path == NULL)
		return get_current_directory();

	ExternalOwned<char> t_path;
#if !defined(TARGET_SUBPLATFORM_ANDROID)
	if (p_native_path[0] == '~')
	{
		ExternalOwned<char> t_user(strdup(p_native_path));
		if (!t_user)
			return NULL;
		char *tptr = strchr(t_user.get(), '/');
		if (tptr == NULL)
		{
			t_user.get()[0] = '\0';
			tptr = t_user.get();
		}
		else
			*tptr++ = '\0';

		struct passwd *pw;
		if (*(t_user.get() + 1) == '\0')
			pw = getpwuid(getuid());
		else
			pw = getpwnam(t_user.get() + 1);
		if (pw == NULL)
			return NULL;
		t_path.reset((char *)malloc(strlen(pw->pw_dir) + strlen(tptr) + 2));
		if (!t_path)
			return NULL;
		strcpy(t_path.get(), pw->pw_dir);
		if (*tptr)
		{
			strcat(t_path.get(), "/");
			strcat(t_path.get(), tptr);
		}
	}
	else
#endif
		t_path.reset(strdup(p_native_path));
	if (!t_path)
		return NULL;

	struct stat buf;
	if (p_links >= kMaxLinks || lstat(t_path.get(), &buf) != 0 || !S_ISLNK(buf.st_mode))
		return t_path.release();
	int4 size;
	ExternalOwned<char> t_target((char *)malloc(PATH_MAX + 2));
	if (!t_target || (size = readlink(t_path.get(), t_target.get(), PATH_MAX)) < 0)
		return NULL;
	t_target.get()[size] = '\0';
	if (t_target.get()[0] == '/')
		return t_target.release();

	ExternalOwned<char> t_full_path((char *)malloc(strlen(p_native_path) + strlen(t_target.get()) + 2));
	if (!t_full_path)
		return NULL;
	strcpy(t_full_path.get(), p_native_path);
	char *sptr = strrchr(t_full_path.get(), '/');
	if (sptr == NULL)
		sptr = t_full_path.get();
	else
		sptr++;
	strcpy(sptr, t_target.get());
	return resolve_path(t_full_path.get(), p_links + 1);
}

char *os_path_resolve(const char *p_native_path)
{
	return resolve_path(p_native_path, 0);
}

// (The bytes of a path are as they are here, whatever they mean)
char *os_path_resolve_utf8(const char *p_path)
{
	return os_path_resolve(p_path);
}

FILE *os_file_open_utf8(const char *p_path, const char *p_mode)
{
	return fopen(p_path, p_mode);
}

int os_file_delete_utf8(const char *p_path)
{
	return unlink(p_path);
}

bool os_file_exists_utf8(const char *p_path)
{
	return access(p_path, F_OK) == 0;
}
