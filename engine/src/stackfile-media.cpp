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

// Images, players, and audio and video clips in a stack file.

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "util.h"
#include "image.h"
#include "player.h"
#include "aclip.h"
#include "vclip.h"
#include "objectstream.h"
#include "globals.h"
#include "stackfileformat.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

#define IMAGE_EXTRA_CONTROLCOLORS_DEAD (1 << 0) // Due to a bug, this cannot be used.
#define IMAGE_EXTRA_CONTROLPIXMAPS_DEAD (1 << 1) // Due to a bug, this cannot be used.

#define IMAGE_EXTRA_CONTROLCOLORS (1 << 2)
#define IMAGE_EXTRA_CENTERRECT (1 << 3)

uint2 OXTImage::cmasks[MAX_CMASK + 1] = {0x00, 0x01, 0x03, 0x07,
                                        0x0F, 0x1F, 0x3F, 0x7F};

bool OXTImage::s_have_control_colors;
uint16_t OXTImage::s_control_color_count;
OXTColor *OXTImage::s_control_colors;
OXTStringRef *OXTImage::s_control_color_names;
uint16_t OXTImage::s_control_pixmap_count;
OXTPatternInfo *OXTImage::s_control_pixmapids;
uint16_t OXTImage::s_control_color_flags;

void OXTImage::forgetcontrolcolors(void)
{
	delete[] s_control_colors; /* Allocated with new[] */
	s_control_colors = nil;
	if (s_control_color_names != nil)
		for (uint32_t i = 0; i < s_control_color_count; i++)
			OXTValueRelease(s_control_color_names[i]);
	delete[] s_control_color_names; /* Allocated with new[] */
	s_control_color_names = nil;
	s_control_color_count = 0;
	OXTMemoryDeleteArray(s_control_pixmapids);
	s_control_pixmapids = nil;
	s_control_pixmap_count = 0;
	s_control_color_flags = 0;
	s_have_control_colors = false;
}

IO_stat OXTImage::extendedsave(OXTObjectOutputStream& p_stream, uint4 p_part, uint32_t p_version)
{
	// Extended data area for an image consists of:
	//   uint1 resize_quality;
	// Extended data area for an image consists of:
	//   tag image_extensions
	//   if (tag & IMAGE_EXTRA_CONTROLCOLORS)
	//     uint2 ncolors
	//     uint2 dflags
	//     color[ncolors] colors
	//     char *[ncolors] colornames
	//
	//   OXTObject::extensions
	IO_stat t_stat;
	t_stat = p_stream . WriteU8(resizequality);

	uint4 t_flags;
	t_flags = 0;

	uint4 t_length;
	t_length = 0;

	// MW-2013-09-05: [[ Bug 11127 ]] If we have control colors then write them out
	//   in two sections (first the colors, if any, then the patterns, if any).
	if (s_have_control_colors)
	{
		t_flags |= IMAGE_EXTRA_CONTROLCOLORS;
        // increase t_length to accommodate s_control_color_count and s_control_color_flags
		t_length += sizeof(uint16_t) + sizeof(uint16_t);
        // increase t_length to accommodate the color
        t_length += s_control_color_count * 3 * sizeof(uint16_t);
        
		for (uint16_t i = 0; i < s_control_color_count; i++)
			if (s_control_color_names[i] != nil)
            {
                // FG-2014-10-17: [[ Bugfix 13706 ]]
                // Calculate the correct size for 7.0+ style strings
                // SN-2014-10-27: [[ Bug 13554 ]] String length calculation refactored
                t_length += p_stream . MeasureStringRefNew(s_control_color_names[i], p_version >= kOXTStackFileFormatVersion_7_0);
            }
			else
                // AL-2014-11-07: [[ Bug 13851 ]] Measure empty string if the color name is nil
                t_length += p_stream . MeasureStringRefNew(kOXTEmptyString, p_version >= kOXTStackFileFormatVersion_7_0);
	
		t_length += sizeof(uint16_t);
		t_length += s_control_pixmap_count * sizeof(uint4);
	}
    
    if (m_center_rect . x != INT16_MIN)
    {
        t_flags |= IMAGE_EXTRA_CENTERRECT;
        t_length += sizeof(OXTRectangle);
    }

	if (t_stat == IO_NORMAL)
		t_stat = p_stream . WriteTag(t_flags, t_length);
	
	if (t_stat == IO_NORMAL && (t_flags & IMAGE_EXTRA_CONTROLCOLORS) != 0)
	{
		t_stat = p_stream . WriteU16(s_control_color_count);
		if (t_stat == IO_NORMAL)
			t_stat = p_stream . WriteU16(s_control_color_flags);

		for (uint16_t i = 0; t_stat == IO_NORMAL && i < s_control_color_count; i++)
			t_stat = p_stream . WriteColor(s_control_colors[i]);
		// MW-2013-12-05: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
		for (uint16_t i = 0; t_stat == IO_NORMAL && i < s_control_color_count; i++)
			t_stat = p_stream . WriteStringRefNew(s_control_color_names[i] != nil ? s_control_color_names[i] : kOXTEmptyString, p_version >= kOXTStackFileFormatVersion_7_0);
		
		if (t_stat == IO_NORMAL)
			t_stat = p_stream . WriteU16(s_control_pixmap_count);
		
		if (t_stat == IO_NORMAL)
			for(int i = 0; t_stat == IO_NORMAL && i < s_control_pixmap_count; i++)
				t_stat = p_stream . WriteU32(s_control_pixmapids[i] . id);
	}

    if (t_stat == IO_NORMAL && (t_flags & IMAGE_EXTRA_CENTERRECT) != 0)
    {
        t_stat = p_stream . WriteS16(m_center_rect . x);
		if (t_stat == IO_NORMAL)
            t_stat = p_stream . WriteS16(m_center_rect . y);
		if (t_stat == IO_NORMAL)
            t_stat = p_stream . WriteU16(m_center_rect . width);
		if (t_stat == IO_NORMAL)
            t_stat = p_stream . WriteU16(m_center_rect . height);
    }
    
	if (t_stat == IO_NORMAL)
		t_stat = OXTObject::extendedsave(p_stream, p_part, p_version);

	return t_stat;
}

IO_stat OXTImage::extendedload(OXTObjectInputStream& p_stream, uint32_t p_version, uint4 p_remaining)
{
	IO_stat t_stat;
	t_stat = IO_NORMAL;
    
	if (p_remaining >= 1)
	{
		t_stat = checkloadstat(p_stream . ReadU8(resizequality));
		
		if (t_stat == IO_NORMAL)
			p_remaining -= 1;
	}

	if (p_remaining > 0)
	{
		uint4 t_flags, t_length, t_header_length;
		t_stat = checkloadstat(p_stream . ReadTag(t_flags, t_length, t_header_length));
        
		if (t_stat == IO_NORMAL)
			t_stat = checkloadstat(p_stream . Mark());
		
		// MW-2013-09-05: [[ Bug 11127 ]] If we have control colors then read them in
		//   (first do colors, then pixmapids - if any).
		if (t_stat == IO_NORMAL && (t_flags & IMAGE_EXTRA_CONTROLCOLORS) != 0)
		{
			s_have_control_colors = true;
			t_stat = checkloadstat(p_stream . ReadU16(s_control_color_count));
			if (t_stat == IO_NORMAL)
				t_stat = checkloadstat(p_stream . ReadU16(s_control_color_flags));

            if (t_stat == IO_NORMAL)
			{
				s_control_colors = new (nothrow) OXTColor[s_control_color_count];
				s_control_color_names = new (nothrow) OXTStringRef[s_control_color_count]();
				if (nil == s_control_colors || nil == s_control_color_names)
				{
					OXTErrorThrowOutOfMemory();
					t_stat = checkloadstat(IO_ERROR);
				}
			}

			for (uint32_t i = 0; t_stat == IO_NORMAL && i < s_control_color_count; i++)
				t_stat = checkloadstat(p_stream . ReadColor(s_control_colors[i]));
			for (uint32_t i = 0; t_stat == IO_NORMAL && i < s_control_color_count; i++)
			{
				// MW-2013-12-05: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
				t_stat = checkloadstat(p_stream . ReadStringRefNew(s_control_color_names[i], p_version >= kOXTStackFileFormatVersion_7_0));
				if (t_stat == IO_NORMAL && OXTStringIsEmpty(s_control_color_names[i]))
				{
					OXTValueRelease(s_control_color_names[i]);
					s_control_color_names[i] = nil;
				}
			}
            if (t_stat == IO_NORMAL)
				t_stat = checkloadstat(p_stream . ReadU16(s_control_pixmap_count));
			
			if (t_stat == IO_NORMAL && 
				!OXTMemoryNewArray(s_control_pixmap_count, s_control_pixmapids))
				t_stat = checkloadstat(IO_ERROR);
			for(uint32_t i = 0; t_stat == IO_NORMAL && i < s_control_pixmap_count; i++)
				t_stat = checkloadstat(p_stream . ReadU32(s_control_pixmapids[i] . id));
		}
        
        if (t_stat == IO_NORMAL && (t_flags & IMAGE_EXTRA_CENTERRECT) != 0)
        {
            t_stat = checkloadstat(p_stream . ReadS16(m_center_rect . x));
            if (t_stat == IO_NORMAL)
                t_stat = checkloadstat(p_stream . ReadS16(m_center_rect . y));
            if (t_stat == IO_NORMAL)
                t_stat = checkloadstat(p_stream . ReadU16(m_center_rect . width));
            if (t_stat == IO_NORMAL)
                t_stat = checkloadstat(p_stream . ReadU16(m_center_rect . height));
        }

		if (t_stat == IO_NORMAL)
			t_stat = checkloadstat(p_stream . Skip(t_length));

		if (t_stat == IO_NORMAL)
			p_remaining -= t_length + t_header_length;
	}

	if (t_stat == IO_NORMAL)
		t_stat = OXTObject::extendedload(p_stream, p_version, p_remaining);

	if (t_stat != IO_NORMAL)
	{
		// OXT-Beyond: (they stayed the colours of the next image, of any stack,
		//   whose load gave them back a second time: signal 11 or 6)
		forgetcontrolcolors();
	}

	return t_stat;
}

IO_stat OXTImage::save(IO_handle stream, uint4 p_part, bool p_force_ext, uint32_t p_version)
{
	IO_stat stat;

	recompress();
	// OXT-Beyond: pixels held uncompressed are saved compressed, as ever.
	// (Without memory to compress what was painted there is nothing to save it as)
	if (isediting() || !ensurecompressed())
		return IO_ERROR;
	if ((stat = IO_write_uint1(OT_IMAGE, stream)) != IO_NORMAL)
		return stat;
	
	// MW-2013-09-05: [[ Bug 11127 ]] The object colors/pixmaps pertain to an RLE
	//   compressed image (if this is one); whereas the control colors are stored
	//   in an extended record. When in memory the object stores the control colors
	//   in colors/pixmapids so we temporarily switch these here. So the object
	//   writes out the image colors; and the image does an extended record with the
	//   control colors.
	s_have_control_colors = false;
	if (ncolors != 0 || npatterns != 0 ||
		(m_rep != nil && m_rep -> GetType() == kOXTImageRepCompressed))
	{
		// (The names of the image's colors come first: without them nothing may be switched)
		OXTImageCompressedBitmap *t_compressed = nil;
		OXTStringRef *t_names = nil;
		if (m_rep != nil && m_rep -> GetType() == kOXTImageRepCompressed)
		{
			t_compressed = static_cast<OXTCompressedImageRep*>(m_rep)->GetCompressed();
			if (!OXTMemoryNewArray(t_compressed->color_count, t_names))
				return IO_ERROR;
		}

		s_have_control_colors = true;
		s_control_color_count = ncolors;
		s_control_colors = colors;
		s_control_color_names = colornames;
		s_control_color_flags = dflags;
		s_control_pixmap_count = npatterns;
		s_control_pixmapids = patterns;

		if (t_compressed != nil)
		{
			ncolors = t_compressed->color_count;
			colors = t_compressed->colors;
			colornames = t_names;
			dflags = OXTImage::cmasks[OXTMin(ncolors, MAX_CMASK)];
		}
		else
		{
			ncolors = 0;
			colors = nil;
			colornames = nil;
			dflags = 0;
		}
		
		npatterns = 0;
		patterns = 0;
	}
	
	uint32_t t_pixwidth, t_pixheight;
	t_pixwidth = t_pixheight = 0;
	
	// IM-2013-12-05: [[ Bug 11551 ]] We only need to get the geometry of an image rep if it's an rle-compressed image
	if (m_rep != nil && m_rep->GetType() == kOXTImageRepCompressed)
	{
		m_rep->GetGeometry(t_pixwidth, t_pixheight);
		if (rect.width != t_pixwidth || rect.height != t_pixheight)
			flags |= F_SAVE_SIZE;
	}

	uint1 t_old_ink = ink;

//--- pre-2.7 Conversion
	if (p_version < kOXTStackFileFormatVersion_2_7)
	{
		if (ink == GXblendSrcOver)
		{
			if (blendlevel != 50)
				ink = (100 - blendlevel) | 0x80;
			else
				ink = GXblend;
		}
	}
//----

	bool t_has_extension = false;
	if (resizequality != INTERPOLATION_BOX)
		t_has_extension = true;
	if (s_have_control_colors)
		t_has_extension = true;
    if (m_center_rect . x != INT16_MIN)
        t_has_extension = true;
    
	uint4 oldflags = flags;
	if (flags & F_HAS_FILENAME)
		flags &= ~(F_TRUE_COLOR | F_COMPRESSION | F_NEED_FIXING);
	stat = OXTControl::save(stream, p_part, t_has_extension || p_force_ext, p_version);

	flags = oldflags;

	ink = t_old_ink;
	
	// MW-2013-09-05: [[ Bug 11127 ]] Now we've written out the control colors and
	//   object colors, reset the in-memory references to the control colors.
	if (s_have_control_colors)
	{
		OXTMemoryDeleteArray(colornames);

		ncolors = s_control_color_count;
		colors = s_control_colors;
		colornames = s_control_color_names;
		npatterns = s_control_pixmap_count;
		patterns = s_control_pixmapids;
		dflags = s_control_color_flags;

		s_control_colors = nil;
		s_control_color_names = nil;
		s_control_color_count = 0;
		s_control_pixmap_count = 0;
		s_control_pixmapids = nil;

		s_have_control_colors = false;
	}

	if (stat != IO_NORMAL)
		return stat;

	
	if (flags & F_HAS_FILENAME)
    {
		// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
        if ((stat = IO_write_stringref_new(filename, stream, p_version >= kOXTStackFileFormatVersion_7_0)) != IO_NORMAL)
			return stat;
	}
	else
	{
		if (m_rep != nil)
		{
			OXTImageRepType t_type = m_rep->GetType();
			void *t_data = nil;
			uindex_t t_size = 0;
			void *t_mask_data = nil;
			uindex_t t_mask_size = 0;
			OXTImageCompressedBitmap *t_compressed = nil;

			if (t_type == kOXTImageRepResident)
				static_cast<OXTResidentImageRep*>(m_rep)->GetData(t_data, t_size);
			else if (t_type == kOXTImageRepVector)
				static_cast<OXTVectorImageRep*>(m_rep)->GetData(t_data, t_size);
			else if (t_type == kOXTImageRepCompressed)
			{
				t_compressed = static_cast<OXTCompressedImageRep*>(m_rep)->GetCompressed();
				if (t_compressed->size > 0)
				{
					t_data = t_compressed->data;
					t_size = t_compressed->size;
				}
			}

			if (t_size > 0)
			{
				if (flags & F_REPEAT_COUNT)
					if ((stat = IO_write_int2(repeatcount, stream)) != IO_NORMAL)
						return stat;
				if ((stat = IO_write_uint4(t_size, stream)) != IO_NORMAL)
					return stat;
				if ((stat = IO_write(t_data, sizeof(uint1), t_size, stream)) != IO_NORMAL)
					return stat;
			}
			else if (t_compressed != nil)
			{
				uint2 i;
				for (i = 0 ; i < t_compressed->color_count ; i++)
				{
					if ((stat = IO_write_uint4(t_compressed->plane_sizes[i], stream)) != IO_NORMAL)
						return stat;
					if ((stat = IO_write(t_compressed->planes[i], sizeof(uint1),
					                     t_compressed->plane_sizes[i], stream)) != IO_NORMAL)
						return stat;
				}
			}
			// IM-2013-07-29: [[ Bugfix 11073 ]] If compressed data has a mask make sure we write it out
			if (t_compressed != nil)
			{
				t_mask_data = t_compressed->mask;
				t_mask_size = t_compressed->mask_size;
			}
			if ((stat = IO_write_uint4(t_mask_size, stream)) != IO_NORMAL)
				return stat;

			if (t_mask_size != 0)
				if ((stat = IO_write(t_mask_data, sizeof(uint1), t_mask_size, stream)) != IO_NORMAL)
					return stat;
			if (flags & F_SAVE_SIZE)
			{
				if ((stat = IO_write_uint2(t_pixwidth, stream)) != IO_NORMAL)
					return stat;
				if ((stat = IO_write_uint2(t_pixheight, stream)) != IO_NORMAL)
					return stat;
			}
		}
	}
	if ((stat = IO_write_uint2(xhot, stream)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write_uint2(yhot, stream)) != IO_NORMAL)
		return stat;
	if (flags & F_ANGLE)
		if ((stat = IO_write_uint2(angle, stream)) != IO_NORMAL)
			return stat;
	return savepropsets(stream, p_version);
}

IO_stat OXTImage::load(IO_handle stream, uint32_t version)
{
	IO_stat stat = IO_NORMAL;

	resizequality = INTERPOLATION_BOX;
	
	// MW-2013-09-05: [[ Bug 11127 ]] Make sure the control color statics are reset.
	forgetcontrolcolors();
	
	if ((stat = OXTObject::load(stream, version)) != IO_NORMAL)
		return stat;

//---- Conversion from pre-2.7 behaviour to new behaviour
	if ((ink & 0x80) != 0 && version < kOXTStackFileFormatVersion_2_7)
	{
		blendlevel = 100 - (ink & 0x7F);
		ink = GXblendSrcOver;
	}
	
	if (flags & F_HAS_FILENAME)
	{
		// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
		OXTAutoStringRef t_filename;
		if ((stat = IO_read_stringref_new(&t_filename, stream, version >= kOXTStackFileFormatVersion_7_0)) != IO_NORMAL)
			return stat;

		// (An image whose file is not there has its name nevertheless)
		if (!setfilename(*t_filename) && OXTNoMemoryIsWhy())
			OXTNoMemoryTellScript();
	}
	else
		if (ncolors || flags & F_COMPRESSION || flags & F_TRUE_COLOR)
		{
			OXTImageCompressedBitmap *t_compressed = nil;
			if (!OXTImageCreateCompressedBitmap(flags & F_COMPRESSION, t_compressed))
				return IO_ERROR;
			
			if (ncolors > MAX_PLANES || flags & F_COMPRESSION
			        || flags & F_TRUE_COLOR)
			{
				if (IO_NORMAL == stat)
				{
					// IM-2013-04-12: [[ BZ 10843 ]] Initialize to -1 to indicate no repeat count has been set
					repeatcount = -1;
					if (flags & F_REPEAT_COUNT)
						stat = IO_read_int2(&repeatcount, stream);
				}
				
				if (IO_NORMAL == stat)
					stat = IO_read_uint4(&t_compressed->size, stream);
					 
				if (IO_NORMAL == stat)
				{
					 if (!OXTMemoryAllocate(t_compressed->size, t_compressed->data))
						stat = IO_ERROR;
				}
				
				if (IO_NORMAL == stat)
					stat = IO_read(t_compressed->data, t_compressed->size, stream);
				
				if (IO_NORMAL == stat)
				{
					if (version == kOXTStackFileFormatVersion_1_4)
					{
						if ((ncolors == 16 || ncolors == 256) && noblack())
							flags |= F_NEED_FIXING;
						// OXT-Beyond: (with new[], as OXTObject::load made the colours and as
						//   they are freed below; this was a realloc of them)
						OXTColor *t_colors = new (nothrow) OXTColor[ncolors + 1];
						if (t_colors == nil)
						{
							OXTErrorThrowOutOfMemory();
							stat = IO_ERROR;
						}
						else
						{
							if (ncolors != 0)
								OXTMemoryCopy(t_colors, colors, sizeof(OXTColor) * ncolors);
							OXTColorSetPixel(t_colors[ncolors], 0);
							delete[] colors;
							colors = t_colors;
						}
					}
				}
			}
			else
			{
				if (IO_NORMAL == stat)
				{
					t_compressed->color_count = ncolors;
					if (!OXTMemoryNewArray(ncolors, t_compressed->planes) ||
						!OXTMemoryNewArray(ncolors, t_compressed->plane_sizes))
						stat = IO_ERROR;
				}

				if (IO_NORMAL == stat)
				{
					uint2 i;
					for (i = 0 ; i < ncolors ; i++)
					{
						if (IO_NORMAL == stat)
							stat = IO_read_uint4(&t_compressed->plane_sizes[i], stream);
						
						
						if (IO_NORMAL == stat && t_compressed->plane_sizes[i] != 0)
						{
							if (!OXTMemoryAllocate(t_compressed->plane_sizes[i], t_compressed->planes[i]))
								stat = IO_ERROR;
							
							if (IO_NORMAL == stat)
								stat = IO_read(t_compressed->planes[i], t_compressed->plane_sizes[i], stream);
						}
						
						if (IO_NORMAL != stat)
							break;
					}
				}
			}
			if (IO_NORMAL == stat && t_compressed->compression == F_RLE && ncolors != 0 && (flags & F_TRUE_COLOR) == 0)
			{
				t_compressed->color_count = ncolors;
				if (!OXTMemoryAllocateCopy(colors, sizeof(OXTColor) * ncolors, t_compressed->colors))
					stat = IO_ERROR;
			}

			if (IO_NORMAL == stat)
				stat = IO_read_uint4(&t_compressed->mask_size, stream);
			
			if (IO_NORMAL == stat && t_compressed->mask_size != 0)
			{
				if (!OXTMemoryAllocate(t_compressed->mask_size, t_compressed->mask))
					stat = IO_ERROR;
					
				if (IO_NORMAL == stat)
					stat = IO_read(t_compressed->mask, t_compressed->mask_size, stream);
			}

			if (IO_NORMAL == stat)
			{
				uint16_t t_pixwidth, t_pixheight;
				t_pixwidth = rect.width;
				t_pixheight = rect.height;
			
				if (flags & F_SAVE_SIZE)
				{
					stat = IO_read_uint2(&t_pixwidth, stream);
					
					if (IO_NORMAL == stat)
						stat = IO_read_uint2(&t_pixheight, stream);
				}
				
				if (IO_NORMAL == stat)
				{
					t_compressed->width = t_pixwidth;
					t_compressed->height = t_pixheight;
				}
			}
			
			if (IO_NORMAL == stat && !setcompressedbitmap(t_compressed))
				stat = IO_ERROR;
			
			OXTImageFreeCompressedBitmap(t_compressed);
			
			if (IO_NORMAL != stat)
				return stat;
		}
	if ((stat = IO_read_int2(&xhot, stream)) != IO_NORMAL)
		return stat;
	if ((stat = IO_read_int2(&yhot, stream)) != IO_NORMAL)
		return stat;
	if (flags & F_ANGLE)
		if ((stat = IO_read_uint2(&angle, stream)) != IO_NORMAL)
			return stat;
	
	// MW-2013-09-05: [[ Bug 11127 ]] At this point the color/pixmap fields in the object
	//   will pertain to the image colors. This isn't what we want anymore, so free them
	//   (an RLE compressed rep will already have extracted the info it needs).
	delete[] colors; /* Allocated with new[] */
	for (uint32_t i = 0; i < ncolors; i++)
		OXTValueRelease(colornames[i]);
	delete[] colornames; /* Allocated with new[] */
	OXTMemoryDeleteArray(patterns);
	ncolors = 0;
	npatterns = 0;
	dflags = 0;
	colornames = nil;
	patterns = nil;
	colors = nil;
	
	// MW-2013-09-05: [[ Bug 11127 ]] If we had an extended control color record, then
	//   take those as the in-memory fields for colors and pixmaps as they are used
	//   by the control rendering (the rep has already taken its colors if it needed them).
	if (s_have_control_colors)
	{
		colors = s_control_colors;
		colornames = s_control_color_names;
		ncolors = s_control_color_count;
		// OXT-Beyond: these have the ids that were read. An array of as many
		//   patterns with none took their place here, so the image's own
		//   patterns were lost when its stack was opened.
		patterns = s_control_pixmapids;
		npatterns = s_control_pixmap_count;
		dflags = s_control_color_flags;
		dropmissingcolors();

		s_control_colors = nil;
		s_control_color_names = nil;
		s_control_color_count = 0;
		s_control_pixmapids = nil;
		s_control_pixmap_count = 0;
		s_have_control_colors = false;
	}

	return loadpropsets(stream, version);
}

////////////////////////////////////////////////////////////////////////////////

IO_stat OXTPlayer::extendedsave(OXTObjectOutputStream& p_stream, uint4 p_part, uint32_t p_version)
{
	return defaultextendedsave(p_stream, p_part, p_version);
}

IO_stat OXTPlayer::extendedload(OXTObjectInputStream& p_stream, uint32_t p_version, uint4 p_remaining)
{
	return defaultextendedload(p_stream, p_version, p_remaining);
}

IO_stat OXTPlayer::save(IO_handle stream, uint4 p_part, bool p_force_ext, uint32_t p_version)
{
	IO_stat stat;
	if (!disposable)
	{
		if ((stat = IO_write_uint1(OT_PLAYER, stream)) != IO_NORMAL)
			return stat;
		if ((stat = OXTControl::save(stream, p_part, p_force_ext, p_version)) != IO_NORMAL)
			return stat;
		
		// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
        if ((stat = IO_write_stringref_new(*filename, stream, p_version >= 7000)) != IO_NORMAL)
			return stat;
		if ((stat = IO_write_uint4(starttime, stream)) != IO_NORMAL)
			return stat;
		if ((stat = IO_write_uint4(endtime, stream)) != IO_NORMAL)
			return stat;
		if ((stat = IO_write_int4(OXTRealToInteger<int4>(rate / 10.0 * MAXINT4),
		                          stream)) != IO_NORMAL)
			return stat;
		
		// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
        if ((stat = IO_write_stringref_new(*userCallbackStr, stream, p_version >= 7000)) != IO_NORMAL)
			return stat;
	}
	return savepropsets(stream, p_version);
}

IO_stat OXTPlayer::load(IO_handle stream, uint32_t version)
{
	IO_stat stat;
    
	if ((stat = OXTObject::load(stream, version)) != IO_NORMAL)
		return stat;
	
	// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
	OXTAutoStringRef t_filename;
	if ((stat = IO_read_stringref_new(&t_filename, stream, version >= 7000)) != IO_NORMAL)
		return stat;
	filename.Reset(*t_filename);
	uint32_t t_starttime, t_endtime;
	if ((stat = IO_read_uint4(&t_starttime, stream)) != IO_NORMAL)
		return stat;
	starttime = t_starttime;
	if ((stat = IO_read_uint4(&t_endtime, stream)) != IO_NORMAL)
		return stat;
	endtime = t_endtime;
	int4 trate;
	if ((stat = IO_read_int4(&trate, stream)) != IO_NORMAL)
		return stat;
	rate = (real8)trate * 10.0 / MAXINT4;
	
	// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
	OXTAutoStringRef t_callbacks;
	if ((stat = IO_read_stringref_new(&t_callbacks, stream, version >= 7000)) != IO_NORMAL)
		return stat;
	userCallbackStr.Reset(*t_callbacks);
	return loadpropsets(stream, version);
}

////////////////////////////////////////////////////////////////////////////////

IO_stat OXTAudioClip::extendedsave(OXTObjectOutputStream& p_stream, uint4 p_part, uint32_t p_version)
{
	return defaultextendedsave(p_stream, p_part, p_version);
}

IO_stat OXTAudioClip::extendedload(OXTObjectInputStream& p_stream, uint32_t p_version, uint4 p_length)
{
	return defaultextendedload(p_stream, p_version, p_length);
}

IO_stat OXTAudioClip::save(IO_handle stream, uint4 p_part, bool p_force_ext, uint32_t p_version)
{
	IO_stat stat;

	if ((stat = IO_write_uint1(OT_AUDIO_CLIP, stream)) != IO_NORMAL)
		return stat;
	if ((stat = OXTObject::save(stream, p_part, false, p_version)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write_uint4(size, stream)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write(*samples, sizeof(int1), size, stream)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write_uint2(format, stream)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write_uint2(nchannels, stream)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write_uint2(swidth, stream)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write_uint2(rate, stream)) != IO_NORMAL)
		return stat;
	if (flags & F_LOUDNESS)
		if ((stat = IO_write_uint2(loudness, stream)) != IO_NORMAL)
			return stat;
	return savepropsets(stream, p_version);
}

IO_stat OXTAudioClip::load(IO_handle stream, uint32_t version)
{
	IO_stat stat;

	if ((stat = OXTObject::load(stream, version)) != IO_NORMAL)
		return checkloadstat(stat);
	if ((stat = IO_read_uint4(&size, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	if (size != 0)
	{
		// (A damaged stack can say more than the file has)
		if (IO_too_long_to_read(size, stream))
			return checkloadstat(IO_ERROR);
		samples = new (nothrow) int1[size];
		if (!samples)
		{
			OXTErrorThrowOutOfMemory();
			return checkloadstat(IO_ERROR);
		}
		if ((stat = IO_read(*samples, size, stream)) != IO_NORMAL)
			return checkloadstat(stat);
	}
	if ((stat = IO_read_uint2(&format, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	if ((stat = IO_read_uint2(&nchannels, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	if ((stat = IO_read_uint2(&swidth, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	if ((stat = IO_read_uint2(&rate, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	if (flags & F_LOUDNESS)
		if ((stat = IO_read_uint2(&loudness, stream)) != IO_NORMAL)
            return checkloadstat(stat);
	return loadpropsets(stream, version);
}

////////////////////////////////////////////////////////////////////////////////

IO_stat OXTVideoClip::extendedsave(OXTObjectOutputStream& p_stream, uint4 p_part, uint32_t p_version)
{
	return defaultextendedsave(p_stream, p_part, p_version);
}

IO_stat OXTVideoClip::extendedload(OXTObjectInputStream& p_stream, uint32_t p_version, uint4 p_length)
{
	return defaultextendedload(p_stream, p_version, p_length);
}

IO_stat OXTVideoClip::save(IO_handle stream, uint4 p_part, bool p_force_ext, uint32_t p_version)
{
	IO_stat stat;

	if ((stat = IO_write_uint1(OT_VIDEO_CLIP, stream)) != IO_NORMAL)
		return stat;
	if ((stat = OXTObject::save(stream, p_part, p_force_ext, p_version)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write_uint4(size, stream)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write(*frames, sizeof(uint1), size, stream)) != IO_NORMAL)
		return stat;
	if (flags & F_FRAME_RATE)
		if ((stat = IO_write_uint2(framerate, stream)) != IO_NORMAL)
			return stat;
	if (flags & F_SCALE_FACTOR)
		if ((stat = IO_write_int4(OXTU_r8toi4(scale), stream)) != IO_NORMAL)
			return stat;
	return savepropsets(stream, p_version);
}

IO_stat OXTVideoClip::load(IO_handle stream, uint32_t version)
{
	IO_stat stat;

	if ((stat = OXTObject::load(stream, version)) != IO_NORMAL)
		return checkloadstat(stat);
	if ((stat = IO_read_uint4(&size, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	if (size != 0)
	{
		// (As above)
		if (IO_too_long_to_read(size, stream))
			return checkloadstat(IO_ERROR);
		frames = new (nothrow) uint1[size];
		if (!frames)
		{
			OXTErrorThrowOutOfMemory();
			return checkloadstat(IO_ERROR);
		}
		if ((stat = IO_read(*frames, size, stream)) != IO_NORMAL)
			return checkloadstat(stat);
	}
	if (flags & F_FRAME_RATE)
		if ((stat = IO_read_uint2(&framerate, stream)) != IO_NORMAL)
			return checkloadstat(stat);
	if (flags & F_SCALE_FACTOR)
	{
		int4 i;
		if ((stat = IO_read_int4(&i, stream)) != IO_NORMAL)
			return checkloadstat(stat);
		scale = OXTU_i4tor8(i);
	}
	return loadpropsets(stream, version);
}
