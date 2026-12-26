// What w32textlayout.cpp needs of the engine, for a program that has nothing else of it
#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <new>
#define nil nullptr
#define MAXINT4 INT32_MAX
typedef WCHAR unichar_t;
typedef uint32_t uindex_t;
typedef struct __MCSysFontHandle *MCSysFontHandle;
struct MCFontStruct { MCSysFontHandle fid; uint16_t size; };
inline void MCMemoryClear(void *p, size_t n) { memset(p, 0, n); }
inline void MCMemoryCopy(void *d, const void *s, size_t n) { memcpy(d, s, n); }
inline bool MCMemoryEqual(const void *a, const void *b, size_t n) { return memcmp(a, b, n) == 0; }
inline bool MCMemoryAllocate(size_t n, void *&r) { r = malloc(n ? n : 1); return r != nil; }
inline void MCMemoryDeallocate(void *p) { free(p); }
template<class T> bool MCMemoryReallocate(T *p, size_t n, T *&r) { void *q = realloc(p, n ? n : 1); if (!q) return false; r = (T *)q; return true; }
template<class T> bool MCMemoryNew(T *&r) { r = (T *)calloc(1, sizeof(T)); return r != nil; }
template<class T> void MCMemoryDelete(T *p) { free(p); }
template<class T> bool MCMemoryNewArray(uint32_t n, T *&r) { r = (T *)calloc(n ? n : 1, sizeof(T)); return r != nil; }
template<class T, class U> bool MCMemoryResizeArray(uint32_t n, T *&x, U &c) { void *q = realloc(x, (n ? n : 1) * sizeof(T)); if (!q) return false; if (n > c) memset((char *)q + c * sizeof(T), 0, (n - c) * sizeof(T)); x = (T *)q; c = n; return true; }
template<class T> void MCMemoryDeleteArray(T *p) { free(p); }
template<class T> void MCListPushFront(T *&l, T *e) { e -> next = l; l = e; }
template<class T> T *MCListPopFront(T *&l) { T *e = l; l = e -> next; return e; }
inline bool MCCStringClone(const char *s, char *&r) { r = _strdup(s); return r != nil; }
inline void MCCStringFree(char *s) { free(s); }
inline bool MCCStringEqual(const char *a, const char *b) { return strcmp(a, b) == 0; }
inline bool MCCStringEqualCaseless(const char *a, const char *b) { return _stricmp(a, b) == 0; }
inline bool MCCStringSplit(const char *s, char sep, char **&r, uint32_t &n)
{
	r = nil; n = 0;
	for (;;)
	{
		const char *e = strchr(s, sep);
		size_t len = e ? (size_t)(e - s) : strlen(s);
		r = (char **)realloc(r, (n + 1) * sizeof(char *));
		r[n] = (char *)malloc(len + 1); memcpy(r[n], s, len); r[n][len] = 0; n++;
		if (!e) return true;
		s = e + 1;
	}
}
inline void MCMemoryMove(void *d, const void *s, size_t n) { memmove(d, s, n); }
