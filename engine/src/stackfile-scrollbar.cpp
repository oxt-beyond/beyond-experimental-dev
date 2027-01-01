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

// Scrollbars in a stack file. The other controls are in stackfile-button.cpp,
// stackfile-controls.cpp, stackfile-field.cpp, stackfile-media.cpp and stackfile-widget.cpp.

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "scrolbar.h"
#include "util.h"
#include "objectstream.h"
#include "stackfileformat.h"

////////////////////////////////////////////////////////////////////////////////

IO_stat OXTScrollbar::extendedsave(OXTObjectOutputStream& p_stream, uint4 p_part, uint32_t p_version)
{
	return defaultextendedsave(p_stream, p_part, p_version);
}

IO_stat OXTScrollbar::extendedload(OXTObjectInputStream& p_stream, uint32_t p_version, uint4 p_length)
{
	return defaultextendedload(p_stream, p_version, p_length);
}

// A stack's file has the thumb's place and size and the two increments as whole
// parts of the range, which is 65,535 parts wide. P_PARTS of them are 1. What is
// left over is cut off, but a number that was read from a file is a whole part
// again, and only what a real8 is rounded by can make it a little less. That is
// put back here: with that cut off as well, the number was one part lower each
// time that the stack was opened and saved.
static uint2 OXTScrollbarGetFilePart(real8 p_number, real8 p_parts, real8 p_rounding)
{
	real8 t_part = p_number * p_parts;
	return OXTRealToInteger<uint2>(t_part < 0.0 ? t_part - p_rounding : t_part + p_rounding);
}

IO_stat OXTScrollbar::save(IO_handle stream, uint4 p_part, bool p_force_ext, uint32_t p_version)
{
	IO_stat stat;

	if ((stat = IO_write_uint1(OT_SCROLLBAR, stream)) != IO_NORMAL)
		return stat;
	if ((stat = OXTControl::save(stream, p_part, p_force_ext, p_version)) != IO_NORMAL)
		return stat;
	if (flags & F_SAVE_ATTS)
	{
		real8 range = endvalue - startvalue;
		if (range != 0.0)
			range = 65535.0 / range;
		// (the start and the end are part of it: next to a large number a real8
		// has less room for what comes after the point)
		real8 t_rounding = 4 * DBL_EPSILON * (65535.0 + (fabs(startvalue) + fabs(endvalue)) * fabs(range));
		uint2 i2 = OXTScrollbarGetFilePart(thumbpos - startvalue, range, t_rounding);
		if ((stat = IO_write_uint2(i2, stream)) != IO_NORMAL)
			return stat;
		i2 = OXTScrollbarGetFilePart(thumbsize, range, t_rounding);
		if ((stat = IO_write_uint2(i2, stream)) != IO_NORMAL)
			return stat;
		i2 = OXTScrollbarGetFilePart(lineinc, range, t_rounding);
		if ((stat = IO_write_uint2(i2, stream)) != IO_NORMAL)
			return stat;
		i2 = OXTScrollbarGetFilePart(pageinc, range, t_rounding);
		if ((stat = IO_write_uint2(i2, stream)) != IO_NORMAL)
			return stat;
		if (flags & F_HAS_VALUES)
		{
            // MW-2013-08-27: [[ UnicodifyScrollbar ]] Update to use stringref primitives.
			// MW-2013-11-20: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
			if ((stat = IO_write_stringref_new(startstring, stream, p_version >= kOXTStackFileFormatVersion_7_0)) != IO_NORMAL)
				return stat;
			// MW-2013-11-20: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
            if ((stat = IO_write_stringref_new(endstring, stream, p_version >= kOXTStackFileFormatVersion_7_0)) != IO_NORMAL)
				return stat;
			if ((stat = IO_write_uint2(nffw, stream)) != IO_NORMAL)
				return stat;
			if ((stat = IO_write_uint2(nftrailing, stream)) != IO_NORMAL)
				return stat;
			if ((stat = IO_write_uint2(nfforce, stream)) != IO_NORMAL)
				return stat;
		}
	}
	return savepropsets(stream, p_version);
}

IO_stat OXTScrollbar::load(IO_handle stream, uint32_t version)
{
	IO_stat stat;

	if ((stat = OXTObject::load(stream, version)) != IO_NORMAL)
		return checkloadstat(stat);
	if (flags & F_SAVE_ATTS)
	{
		uint2 i2;
		if ((stat = IO_read_uint2(&i2, stream)) != IO_NORMAL)
			return checkloadstat(stat);
		thumbpos = (real8)i2;
		if ((stat = IO_read_uint2(&i2, stream)) != IO_NORMAL)
			return checkloadstat(stat);
		thumbsize = (real8)i2;
		if ((stat = IO_read_uint2(&i2, stream)) != IO_NORMAL)
			return checkloadstat(stat);
		lineinc = (real8)i2;
		if ((stat = IO_read_uint2(&i2, stream)) != IO_NORMAL)
			return checkloadstat(stat);
		pageinc = (real8)i2;
		if (flags & F_HAS_VALUES)
		{
			// MW-2013-08-27: [[ UnicodifyScrollbar ]] Update to use stringref primitives.
			// MW-2013-11-20: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
			if ((stat = IO_read_stringref_new(startstring, stream, version >= kOXTStackFileFormatVersion_7_0)) != IO_NORMAL)
				return checkloadstat(stat);
			if (!OXTStringToDouble(startstring, startvalue))
				startvalue = 0.0;
			
			// MW-2013-08-27: [[ UnicodifyScrollbar ]] Update to use stringref primitives.
			// MW-2013-11-20: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
			if ((stat = IO_read_stringref_new(endstring, stream, version >= kOXTStackFileFormatVersion_7_0)) != IO_NORMAL)
				return checkloadstat(stat);
			// (where only the start was set there is no text for the end, which is
			// what it is for a scrollbar without values, and not 0)
			if (!OXTStringIsEmpty(endstring) && !OXTStringToDouble(endstring, endvalue))
				endvalue = 0.0;
			
			real8 range = (endvalue - startvalue) / 65535.0;
			thumbpos = thumbpos * range + startvalue;
			thumbsize *= range;
			lineinc *= range;
			pageinc *= range;
			if ((stat = IO_read_uint2(&nffw, stream)) != IO_NORMAL)
				return checkloadstat(stat);
			if ((stat = IO_read_uint2(&nftrailing, stream)) != IO_NORMAL)
				return checkloadstat(stat);
			if ((stat = IO_read_uint2(&nfforce, stream)) != IO_NORMAL)
				return checkloadstat(stat);
		}
	}
	if (version <= kOXTStackFileFormatVersion_2_0)
	{
		if (flags & F_TRAVERSAL_ON)
			rect = OXTU_reduce_rect(rect, OXTfocuswidth);
		if (flags & F_SHOW_VALUE && getstyleint(flags) == F_HORIZONTAL)
			rect = OXTU_reduce_rect(rect, 4);
    }
	return loadpropsets(stream, version);
}

////////////////////////////////////////////////////////////////////////////////
