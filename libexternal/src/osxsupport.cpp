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

#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <pwd.h>
#include <CoreServices/CoreServices.h>

#include <revolution/owned.h>
#include <revolution/support.h>

char *string_to_utf8(const char *p_string)
{
	static TextToUnicodeInfo s_text_to_unicode_info = NULL;
	if (s_text_to_unicode_info == NULL)
	{
		UnicodeMapping t_mapping;
		t_mapping . unicodeEncoding = CreateTextEncoding(kTextEncodingUnicodeDefault, kTextEncodingDefaultVariant, kUnicodeUTF8Format);
		t_mapping . otherEncoding = kTextEncodingMacRoman;
		t_mapping . mappingVersion = -1;
		CreateTextToUnicodeInfo(&t_mapping, &s_text_to_unicode_info);
	}
	
	char *t_result;
	
	if (s_text_to_unicode_info != NULL)
	{
		unsigned int t_string_length;
		t_string_length = strlen(p_string);
		
		// (Three bytes are the most that a character becomes: a dash, or a quotation mark. What is
		// odd of the room is not used, as the system counts it in UniChars, for UTF-8 as well)
		size_t t_room = (size_t)t_string_length * 3 + 1;
		t_result = (char *)malloc(t_room + 1);
		if (t_result == NULL)
			return NULL;
		
		ByteCount t_utf8_length = 0, t_processed = 0;
		ConvertFromTextToUnicode(s_text_to_unicode_info, t_string_length, p_string, kUnicodeLooseMappingsMask, 0, NULL, NULL, NULL, t_room, &t_processed, &t_utf8_length, (UniChar *)t_result);
		t_result[t_utf8_length] = '\0';
	}
	else
		t_result = strdup(p_string);
		
	return t_result;
}

char *string_from_utf8(const char *p_utf8_string)
{
	static UnicodeToTextInfo s_unicode_to_text_info = NULL;
	if (s_unicode_to_text_info == NULL)
	{
		UnicodeMapping t_mapping;
		t_mapping . unicodeEncoding = CreateTextEncoding(kTextEncodingUnicodeDefault, kTextEncodingDefaultVariant, kUnicodeUTF8Format);
		t_mapping . otherEncoding = kTextEncodingMacRoman;
		t_mapping . mappingVersion = -1;
		CreateUnicodeToTextInfo(&t_mapping, &s_unicode_to_text_info);
	}
	
	char *t_result;
	if (s_unicode_to_text_info != NULL)
	{
		unsigned int t_utf8_length;
		t_utf8_length = strlen(p_utf8_string);
		
		t_result = (char *)malloc(t_utf8_length + 1);
		if (t_result == NULL)
			return NULL;
		
		ByteCount t_string_length = 0, t_processed = 0;
		ConvertFromUnicodeToText(s_unicode_to_text_info, t_utf8_length, (UniChar *)p_utf8_string, kUnicodeUseFallbacksMask | kUnicodeLooseMappingsMask, 0, NULL, 0, NULL, t_utf8_length, &t_processed, &t_string_length, t_result);
		t_result[t_string_length] = '\0';
	}
	else
		t_result = strdup(p_utf8_string);
		
	return t_result;
}

char *string_from_utf16(const unsigned short *p_utf16_string, int p_length, int *r_length)
{
	static UnicodeToTextInfo s_unicode_converter = NULL;
	if (s_unicode_converter == NULL)
	{
		CreateUnicodeToTextInfoByEncoding(kTextEncodingMacRoman,
		                                  &s_unicode_converter);
	}
	
	UniChar *s = (UniChar *)p_utf16_string;
	ByteCount len = (ByteCount)p_length * 2;
	// (Three characters are the most that one becomes: the half is a 1, a slash and a 2)
	size_t t_room = (size_t)p_length * 3;
	char *d = (char *)malloc(t_room);
	if (d == NULL)
		return NULL;
	size_t destlen = 0;
    
    // Use separate pointer to d string so that we can return the original d
    char *dptr = d;
	while(len > 1 && destlen < t_room)
	{
		ByteCount processedbytes = 0, outlength = 0;
		ConvertFromUnicodeToText(s_unicode_converter, len, (UniChar *)s,
								 kUnicodeLooseMappingsMask
								 | kUnicodeStringUnterminatedBit
								 | kUnicodeUseFallbacksBit, 0, NULL, 0, NULL,
								 t_room - destlen, &processedbytes,
								 &outlength, (LogicalAddress)dptr);
		if (processedbytes == 0)
		{
			*dptr = '?';
			processedbytes = 2;
			outlength = 1;
		}

		len -= processedbytes;
		destlen += outlength;
		s += processedbytes / sizeof(UniChar);
		dptr += outlength;
	}

	// (A caller that doesn't ask for the length has nothing after the last character, and not
	// what was there in memory)
	if (destlen < (size_t)p_length)
		memset(dptr, 0, p_length - destlen);
	if (r_length != NULL)
		*r_length = (int)destlen;
	return d;
}

char *os_path_to_native(const char *p_path)
{
	return string_to_utf8(p_path);
}

char *os_path_to_native_utf8(const char *p_path)
{
	return os_path_to_native(p_path);
}

char *os_path_utf8_to_native_utf8(const char *p_path)
{
	return strdup(p_path);
}

char *os_path_from_native(const char *p_native_path)
{
	return string_from_utf8(p_native_path);
}


// (Its name is in UTF-8, as all names of files are here)
static char *get_current_directory(bool p_utf8)
{
	char namebuf[PATH_MAX + 2];
	namebuf[0] = '\0';
	getcwd(namebuf, PATH_MAX);
	ExternalOwned<char> t_name(p_utf8 ? strdup(namebuf) : string_from_utf8(namebuf));
	// (os_path_resolve adds to it)
	char *dptr = (char *)malloc(PATH_MAX + 2);
	if (!t_name || dptr == NULL)
	{
		free(dptr);
		return NULL;
	}
	strcpy(dptr, t_name.get());
	return dptr;
}

// How many links os_path_resolve follows one after the other: as many as the
//   system does. Links that lead back to themselves have no end.
enum { kMaxLinks = 40 };

static char *resolve_path(const char *p_native_path, bool p_utf8, int p_links)
{
	if (p_native_path == NULL)
		return get_current_directory(p_utf8);

	ExternalOwned<char> t_path;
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
		t_path.reset(strdup(p_native_path));
	if (!t_path)
		return NULL;
		
	if (t_path.get()[0] != '/')
	{
		ExternalOwned<char> t_folder(get_current_directory(p_utf8));
		if (!t_folder)
			return NULL;
		if (strlen(t_folder.get()) + strlen(t_path.get()) + 2 < PATH_MAX)
		{
			strcat(t_folder.get(), "/");
			strcat(t_folder.get(), t_path.get());
		}
		t_path = std::move(t_folder);
	}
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
	return resolve_path(t_full_path.get(), p_utf8, p_links + 1);
}

char *os_path_resolve(const char *p_native_path)
{
	return resolve_path(p_native_path, false, 0);
}

char *os_path_resolve_utf8(const char *p_path)
{
	return resolve_path(p_path, true, 0);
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
