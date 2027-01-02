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

//
// utility functions
//

#ifndef UTIL_H
#define UTIL_H

#include "parsedef.h"
#include "sysdefs.h"
#include "typedefs.h"
#include "objecthandle.h"
#include "filepath.h"
#include "numbertext.h"

struct OXTSortnode
{
	union
	{
		OXTStringRef svalue;
		OXTNumberRef nvalue;
        OXTDataRef dvalue;
	};
	
	const void *data;
	
	OXTSortnode()
	: svalue(nil), data(nullptr) {}
	
	~OXTSortnode()
	{
		if (svalue != nil)
			OXTValueRelease(svalue);
	}
	
	OXTSortnode& operator= (const OXTSortnode& s)
	{
		OXTValueAssign(svalue, s.svalue);
		data = s.data;
		return *this;
	}
};

extern void OXTU_play();
extern void OXTU_play_stop();
extern void OXTU_init();
extern void OXTU_watchcursor(OXTStack *sptr, Boolean force);
extern void OXTU_unwatchcursor(OXTStack *sptr, Boolean force);
extern int4 OXTU_any(int4 max);
extern bool OXTU_getnumberformat(uint2 fw, uint2 trail, uint2 force, OXTStringRef& r_string);
extern void OXTU_setnumberformat(OXTStringRef p_input, uint2 &fw, uint2 &trailing, uint2 &force);
extern real8 OXTU_i4tor8(int4 in);

// The sum and the difference of two numbers. One that has no room in 32 bits goes round, as it
// does in the processor, and is not left to the compiler. Scripts can give places that are
// billions of pixels apart: the way between them that comes of it still leads from one to the
// other.
inline int4 OXTU_wrapped_sum(int4 p_left, int4 p_right)
{
	return int4(uint4(p_left) + uint4(p_right));
}

inline int4 OXTU_wrapped_difference(int4 p_left, int4 p_right)
{
	return int4(uint4(p_left) - uint4(p_right));
}

extern real8 OXTU_fwrap(real8 p_x, real8 p_y);
extern int4 OXTU_r8toi4(real8 in);
extern Boolean OXTU_comparechar(const char *sptr, char target,
	                               Boolean isunicode = False);
extern Boolean OXTU_strchr(const char *&, uint4 &, char,
	                          Boolean isunicode = False);
inline uint1 OXTU_charsize(Boolean isunicode = False);
/* WRAPPER */ extern bool OXTU_strtol(OXTStringRef p_string, int4& r_l);
extern int4 OXTU_strtol(const char *&, uint4 &, int1, Boolean &done,
	                       Boolean reals = False, Boolean octals = False);
extern real8 OXTU_strtor8(const char *&, uint4 &, int1, Boolean &r_done,
						Boolean convertoctals = False);
extern bool OXTU_stor8(OXTStringRef, real8& r_d, bool co = false);
extern Boolean OXTU_stor8(const OXTString&, real8& d, Boolean co = False);
extern bool OXTU_stoi2(OXTStringRef, int2 &r_d);
extern Boolean OXTU_stoi2(const OXTString&, int2 &d);
extern bool OXTU_stoui2(OXTStringRef p_string, uint2 &r_d);
extern Boolean OXTU_stoui2(const OXTString&, uint2 &d);
extern bool OXTU_stoi2x2(OXTStringRef p_string, int16_t& r_d1, int16_t& r_d2);
extern Boolean OXTU_stoi2x2(const OXTString&, int2 &d1, int2 &d2);
extern bool OXTU_stoi2x4(OXTStringRef p_string, int16_t& r_d1, int16_t& r_d2, int16_t& r_d3, int16_t& r_d4);
extern Boolean OXTU_stoi2x4(const OXTString&, int2 &d1, int2 &d2, int2 &d3, int2 &d4);
extern bool OXTU_stoi4x4(OXTStringRef p_string, int32_t& r_d1, int32_t& r_d2, int32_t& r_d3, int32_t& r_d4);
extern Boolean OXTU_stoi4x4(const OXTString&, int32_t &d1, int32_t &d2, int32_t &d3, int32_t &d4);
extern Boolean OXTU_stobxb(const OXTString& p_string, Boolean &r_left, Boolean& r_right);
extern bool OXTU_stoi4(OXTStringRef p_string, int4& r_d);
extern Boolean OXTU_stoi4(const OXTString&, int4& d);
extern bool OXTU_stoui4(OXTStringRef p_string, uint4 &r_d);
extern Boolean OXTU_stoui4(const OXTString&, uint4& d);
extern bool OXTU_stoui4x2(OXTStringRef p_string, uint4 &r_d1, uint4 &r_d2);
extern bool OXTU_stob(OXTStringRef p_string, bool& r_condition);
extern Boolean OXTU_stob(const OXTString&, Boolean& condition);
extern void OXTU_lower(char *sptr, const OXTString& s);
extern int4 OXTU_strncasecmp(const char *one, const char *two, size_t n);
extern Boolean OXTU_offset(const OXTString &p, const OXTString &w,
	                          uint4 &offset, Boolean casesensitive = False);
extern bool OXTU_matchname(OXTNameRef p_name, Chunk_term type, OXTNameRef name);
extern void OXTU_snap(int2 &p);

// MDW-2014-07-06: [[ oval_points ]]
extern bool OXTU_roundrect(OXTPoint *&r_points, uindex_t &r_point_count,
                   const OXTRectangle &rect, uint2 radius, uint2 startAngle, uint2 arcAngle, uint2 flags);
extern Boolean OXTU_parsepoints(OXTPoint *&oldpoints, uindex_t &n, OXTStringRef p_data);
extern void OXTU_querymouse(int2 &x, int2 &y);
extern void OXTU_resetcursors();
extern void OXTU_set_rect(OXTRectangle &rect, int2 x, int2 y, uint2 w, uint2 h);
extern void OXTU_set_rect(OXTRectangle32 &rect, int32_t x, int32_t y, int32_t w, int32_t h);
extern Boolean OXTU_point_in_rect(const OXTRectangle &srect, int2 x, int2 y);
extern Boolean OXTU_rect_in_rect(const OXTRectangle &p, const OXTRectangle &w);
extern bool OXTU_line_intersect_rect(const OXTRectangle& srect, const OXTRectangle& line);
extern Boolean OXTU_point_on_line(OXTPoint *points, uint2 npoints,
	                                 int2 x, int2 y, uint2 linesize);
extern Boolean OXTU_point_in_polygon(OXTPoint *points, uint2 npoints,
	                                    int2 x, int2 y);
extern void OXTU_offset_points(OXTPoint *points, uint2 npoints,
	                              int2 xoff, int2 yoff);

extern OXTRectangle OXTU_compute_rect(int2 x1, int2 y1, int2 x2, int2 y2);
extern OXTRectangle OXTU_center_rect(const OXTRectangle &, const OXTRectangle &);
extern OXTRectangle OXTU_bound_rect(const OXTRectangle &, int2, int2, uint2, uint2);
extern OXTRectangle OXTU_clip_rect(const OXTRectangle &, int2, int2, uint2, uint2);
extern OXTRectangle OXTU_intersect_rect(const OXTRectangle &one, const OXTRectangle &two);
extern OXTRectangle OXTU_union_rect(const OXTRectangle &one, const OXTRectangle &two);
extern OXTRectangle OXTU_subtract_rect(const OXTRectangle &one, const OXTRectangle &two);
extern OXTRectangle OXTU_reduce_rect(const OXTRectangle &rect, int2 amount);
extern OXTRectangle OXTU_scale_rect(const OXTRectangle &rect, int2 factor);
extern OXTRectangle OXTU_offset_rect(const OXTRectangle& r, int2 ox, int2 oy);

extern OXTRectangle OXTU_recttoroot(OXTStack *sptr, const OXTRectangle &o);
extern void OXTU_getshift(uint4 mask, uint2 &shift, uint2 &outmask);
//extern bool OXTU_path2std(OXTStringRef p_path, OXTStringRef& r_std_path);
//extern void OXTU_path2std(char *dptr);
//extern bool OXTU_path2native(OXTStringRef p_path, OXTStringRef& r_native_path);
//extern void OXTU_path2native(char *dptr);
extern void OXTU_base64encode(OXTDataRef in, OXTStringRef &out);
extern void OXTU_base64decode(OXTStringRef in, OXTDataRef &out);
extern bool OXTU_urlencode(OXTStringRef p_url, bool p_use_utf8, OXTStringRef &r_encoded);
//extern void OXTU_get_color(OXTExecPoint &ep, const char *name, OXTColor &c);
extern void OXTU_geturl(OXTExecContext& ctxt, OXTStringRef p_target, OXTValueRef &r_output);
// The same for what is no script: the default stack's scripts are asked. False when there is nothing
extern bool OXTU_fetchurl(OXTStringRef p_url, OXTDataRef& r_data);

// MW-2013-07-01: [[ Bug 10975 ]] This method returns true if the given string could be a url
//   (as used by OXTU_geturl, to determine whether to try and fetch via libUrl).
extern bool OXTU_couldbeurl(OXTStringRef potential_url);
extern void OXTU_puturl(OXTExecContext& ctxt, OXTStringRef p_target, OXTValueRef p_data);
extern uint1 OXTU_languagetocharset(OXTNameRef langname);
extern OXTNameRef OXTU_charsettolanguage(uint1 charset);
/* LEGACY */ extern uint1 OXTU_languagetocharset(OXTStringRef langname);
extern uint1 OXTU_wincharsettocharset(uint2 wincharset);

extern bool OXTU_multibytetounicode(OXTDataRef p_input, uinteger_t p_charset, OXTDataRef &r_output);
extern bool OXTU_unicodetomultibyte(OXTDataRef p_input, uinteger_t p_charset, OXTDataRef &r_output);
extern void OXTU_multibytetounicode(const char *s, uint4 len, char *d,
	                                   uint4 destbufferlength, uint4 &destlen,
	                                   uint1 charset);
extern void OXTU_unicodetomultibyte(const char *s, uint4 len, char *d,
	                                   uint4 destbufferlength, uint4 &destlen,
	                                   uint1 charset);

extern double OXTU_squared_distance_from_line(int4 sx, int4 sy, int4 ex, int4 ey, int4 x, int4 y);

// 

struct OXTInterval
{
	int from;
	int to;
};

extern bool OXTU_disjointrangeinclude(OXTInterval*& p_ranges, int& p_count, int p_from, int p_to);
extern bool OXTU_disjointrangecontains(OXTInterval* p_ranges, int p_count, int p_element);

//

//

inline bool OXTU_empty_rect(const OXTRectangle& a)
{
	return a . width == 0 || a . height == 0;
}

inline bool OXTU_equal_rect(const OXTRectangle& a, const OXTRectangle& b)
{
	return a . x == b . x && a . y == b . y &&  a . width == b . width && a . height == b . height;
}

inline bool OXTU_equal_rect(const OXTRectangle32& a, const OXTRectangle32& b)
{
	return a . x == b . x && a . y == b . y &&  a . width == b . width && a . height == b . height;
}

inline OXTRectangle OXTU_make_rect(int2 x, int2 y, uint2 w, uint2 h)
{
	OXTRectangle r;
	r . x = x;
	r . y = y;
	r . width = w;
	r . height = h;
	return r;
}

// Test whether p_string is a valid LiveCode script token
extern bool OXTU_is_token(OXTStringRef p_string);

// Load a library. If loading succeeds, then a non-nullptr value is returned;
// otherwise nullptr is returned.
//
// If the library parameter does not have an extension, then:
//    - mac/ios: tries framework, bundle or dylib
//    - linux/android: uses so
//    - windows: uses dll
//
// If the library parameter is absolute, then that exact location is used.
//
// If the library parameter has the prefix './', then the mapped location
// relative to the engine is used.
//
// Otherwise, the path is passed through to the system to use its search
// order.
//
// If the library doesn't load and r_reason is given, it receives the
// system's reason (or nullptr if there is none).
//
OXTSLibraryRef
OXTU_library_load(OXTStringRef p_library,
                 OXTStringRef *r_reason = nullptr);

void
OXTU_library_unload(OXTSLibraryRef handle);

void*
OXTU_library_lookup(OXTSLibraryRef handle,
                   OXTStringRef p_symbol);

extern "C" void *OXTSupportLibraryLoad(const char *name);
extern "C" void OXTSupportLibraryUnload(void *handle);
extern "C" char *OXTSupportLibraryCopyNativePath(void *handle);
extern "C" void *OXTSupportLibraryLookupSymbol(void *handle,
                                              const char *symbol);

/* Split a LiveCode path into dirname and basename, using the current platform's
 * rules. Any unnecessary trailing slashes will be trimmed from dir. */
bool
OXTU_path_split(OXTStringRef p_path,
               OXTStringRef* r_dir,
               OXTStringRef* r_base);

/* Split a LiveCode path into dirname and basename, using unix rules.
 * In this case, the string is split at the last '/' into prefix and suffix.
 * If the prefix is '/', then dir is '/' and base is the rest of the path;
 * Otherwise, dir is prefix and base is suffix - in this case dir will not end
 * with '/'. */
bool
OXTU_path_split_unix(OXTStringRef p_path,
                    OXTStringRef* r_dir,
                    OXTStringRef* r_base);

/* Split a LiveCode path into dirname and basename, using win32 rules.
 * Win32 paths can have the following forms in addition to unix forms.
 *   //[Share]/[Folder][/Base]
 *   Drive:[Folder]/[Base]
 * In the first case, dir is //Share/Folder and base is Base
 * In the second case, if Folder is not present then
 *   dir is Drive:/
 *   base is Base
 * If Folder is present then
 *   dir is Drive:Folder
 *   base is Base
 * The addition of a trailing '/' in the case of Folder not being present is
 * necessary to distinguish between drive relative and drive absolute paths.
 */
bool
OXTU_path_split_win32(OXTStringRef p_path,
                     OXTStringRef* r_dir,
                     OXTStringRef* r_base);

// Format color as string
extern bool OXTU_format_color(const OXTColor p_color, OXTStringRef& r_string);

#endif
