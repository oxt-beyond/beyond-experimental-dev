/* Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
   (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
   Seth Morrow (2027); its Git history and CHANGELOG.md say what changed. */

#ifndef __REVOLUTION_EXTERNAL_SUPPORT__
#define __REVOLUTION_EXTERNAL_SUPPORT__

#include <stdio.h>

#ifdef _WINDOWS
#define strcasecmp _stricmp
#define PATH_MAX MAX_PATH
#endif

#ifdef _MACOSX
#define stricmp strcasecmp

typedef unsigned int uint4;
typedef int int4;
#endif

// Each of these gives a string that malloc made and the caller frees (revolution/owned.h does that
// by itself), or NULL if there is no memory for it.

// Parameters:
//   p_in_string : pointer to a string in UTF-16
//   p_length : the length of the string in characters
//   r_length : the length of what is returned. On the Mac a letter and its accent, which
//     can be two characters, become one, and a fraction becomes three
// Returns
//   a pointer to a string in the native encoding. Must be free by the caller
char *string_from_utf16(const unsigned short *p_in_string, int p_length, int *r_length = 0);

// Returns
//   p_string, which is in the native encoding, in UTF-8
char *string_to_utf8(const char *p_string);

// Parameters:
//   p_path : pointer to path in Revolution format. May be relative or absolute
// Returns:
//   a pointer to the converted path. Must be freed by the caller.
// Semantics:
//   Converts a Revolution path into a native path.
//
//   The UTF8 variant returns the path encoded as UTF-8 rather than in the native
//   (filename) platform encoding. The last one is given it in UTF-8 as well.
//
char *os_path_to_native(const char *p_path);
char *os_path_to_native_utf8(const char *p_path);
char *os_path_utf8_to_native_utf8(const char *p_path);

// Parameters:
//   p_native_path : pointer to path in native format, may be relative or absolute
// Returns:
//   a pointer to the converted path. Must be freed by the caller
// Semantics:
//   Converts a native path into a Revolution path
char *os_path_from_native(const char *p_native_path);

// Parameters:
//   p_native_path : pointer to a native path. May be relative or absolute
// Returns:
//   a pointer to the resolved path. Must be freed by the caller. NULL also if there is no user
//   with the name after a "~", or a link can't be read
// Semantics:
//   Resolves a native path into an absolute path, e.g. by expanding "~" etc.
char *os_path_resolve(const char *p_native_path);

// The same for a path in UTF-8, which the engine gives an external whose handler is declared for
// it (EXTERNAL_DECLARE_FUNCTION_UTF8): the path that comes back is in UTF-8 too. A native string
// has no letters but those of one alphabet, so a file named in another one is found only so.
char *os_path_resolve_utf8(const char *p_path);

// The files of such paths: what fopen and unlink do, and whether there is a file or folder at all,
// without opening it. (The C library's own take a name in UTF-8 on all systems but Windows, where
// they take it in the system's code page.)
FILE *os_file_open_utf8(const char *p_path, const char *p_mode);
int os_file_delete_utf8(const char *p_path);
bool os_file_exists_utf8(const char *p_path);

#endif
