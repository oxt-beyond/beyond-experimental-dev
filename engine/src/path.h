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

#ifndef __PATH_H
#define __PATH_H

class OXTPath
{
public:
	void retain(void);
	void release(void);

	// (a point has two ordinates)
	static OXTPath *create_path(uint1 *commands, uint32_t command_count, int4 *ordinates, uint32_t point_count);
	static OXTPath *create_line(int2 fx, int2 fy, int2 tx, int2 ty, bool adjust);
	static OXTPath *create_polyline(OXTPoint *points, uint2 count, bool adjust);
	static OXTPath *create_rectangle(const OXTRectangle& rect, bool adjust);
	static OXTPath *create_rounded_rectangle(const OXTRectangle& rect, uint2 p_corner, bool adjust);
	static OXTPath *create_polygon(OXTPoint *points, uint2 count, bool adjust);
	static OXTPath *create_polypolygon(OXTPoint *points, uint2 count, bool adjust);
	static OXTPath *create_arc(const OXTRectangle& rect, uint2 p_start, uint2 p_end, bool adjust);
	static OXTPath *create_segment(const OXTRectangle& rect, uint2 p_start, uint2 p_end, bool adjust);
	static OXTPath *create_empty(void);

	void get_lengths(uint4 &r_commands, uint4 &r_points);
	uint1 *get_commands(void) {return f_commands;}
	int4 *get_ordinates(void) {return f_data;}

	// OXT-Beyond: a path is made with malloc (allocate) and given back with
	//   free (release). The caches of create_line and the others are
	//   static_ptr_t's, which delete the path they hold when the engine
	//   quits, so delete frees it with free too
	static void operator delete(void *p_path) {free(p_path);}

private:
	uint4 f_references;
	uint1 *f_commands;
	int4 *f_data;

	static OXTPath *allocate(uint4 commands, uint4 points);
	static void cache(OXTPath*& pr_cache, uint4 commands, uint4 points);
};

#endif
