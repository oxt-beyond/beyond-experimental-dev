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

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"
#include "sysdefs.h"

#include "globals.h"
#include "object.h"
#include "stack.h"
#include "cdata.h"
#include "objptr.h"
#include "field.h"
#include "object.h"
#include "button.h"
#include "card.h"
#include "exec.h"
#include "util.h"
#include "group.h"
#include "image.h"
#include "graphic.h"

#include "exec-interface.h"
#include "graphics_util.h"
#include "module-canvas.h"
#include "interface-settings.h"
#include "nomemory.h"
#include "scrollmessages.h"

////////////////////////////////////////////////////////////////////////////////

OXTPropertyInfo OXTImage::kProperties[] =
{
	DEFINE_RW_OBJ_PROPERTY(P_XHOT, Int16, OXTImage, XHot)
	DEFINE_RW_OBJ_PROPERTY(P_YHOT, Int16, OXTImage, YHot)
	DEFINE_RW_OBJ_PROPERTY(P_HOT_SPOT, Point, OXTImage, HotSpot)
	DEFINE_RW_OBJ_PROPERTY(P_FILE_NAME, OptionalString, OXTImage, FileName)
	DEFINE_RW_OBJ_PROPERTY(P_ALWAYS_BUFFER, Bool, OXTImage, AlwaysBuffer)
	DEFINE_RW_OBJ_PROPERTY(P_IMAGE_PIXMAP_ID, OptionalUInt16, OXTImage, ImagePixmapId)
	DEFINE_RW_OBJ_PROPERTY(P_MASK_PIXMAP_ID, OptionalUInt16, OXTImage, MaskPixmapId)
	DEFINE_RW_OBJ_PROPERTY(P_DONT_DITHER, Bool, OXTImage, DontDither)
	DEFINE_RW_OBJ_PROPERTY(P_MAGNIFY, Bool, OXTImage, Magnify)
	DEFINE_RO_OBJ_PROPERTY(P_SIZE, UInt16, OXTImage, Size)
	DEFINE_RW_OBJ_PROPERTY(P_CURRENT_FRAME, UInt16, OXTImage, CurrentFrame)
	DEFINE_RO_OBJ_PROPERTY(P_FRAME_COUNT, Int16, OXTImage, FrameCount)
	DEFINE_RW_OBJ_PROPERTY(P_PALINDROME_FRAMES, Bool, OXTImage, PalindromeFrames)
	DEFINE_RW_OBJ_PROPERTY(P_CONSTANT_MASK, Bool, OXTImage, ConstantMask)
	DEFINE_RW_OBJ_PROPERTY(P_REPEAT_COUNT, Int16, OXTImage, RepeatCount)
	// OXT-Beyond: the pace of an animated image, set from script
	DEFINE_RW_OBJ_PROPERTY(P_FRAME_DURATIONS, String, OXTImage, FrameDurations)
	DEFINE_RW_OBJ_PROPERTY(P_PLAY_RATE, Double, OXTImage, PlayRate)
	DEFINE_RO_OBJ_PROPERTY(P_FORMATTED_HEIGHT, Int16, OXTImage, FormattedHeight)
	DEFINE_RO_OBJ_PROPERTY(P_FORMATTED_WIDTH, Int16, OXTImage, FormattedWidth)
	DEFINE_RW_OBJ_PROPERTY(P_TEXT, BinaryString, OXTImage, Text)
	DEFINE_RW_OBJ_PROPERTY(P_IMAGE_DATA, BinaryString, OXTImage, ImageData)
	DEFINE_RW_OBJ_PROPERTY(P_MASK_DATA, BinaryString, OXTImage, MaskData)
	DEFINE_RW_OBJ_PROPERTY(P_ALPHA_DATA, BinaryString, OXTImage, AlphaData)
	DEFINE_RW_OBJ_ENUM_PROPERTY(P_RESIZE_QUALITY, InterfaceImageResizeQuality, OXTImage, ResizeQuality)
	DEFINE_RO_OBJ_ENUM_PROPERTY(P_PAINT_COMPRESSION, InterfaceImagePaintCompression, OXTImage, PaintCompression)
	DEFINE_RW_OBJ_PROPERTY(P_ANGLE, Int16, OXTImage, Angle)
    DEFINE_RW_OBJ_PROPERTY(P_CENTER_RECTANGLE, OptionalRectangle, OXTImage, CenterRectangle)
    DEFINE_RO_OBJ_RECORD_PROPERTY(P_METADATA, OXTImage, Metadata)

};

OXTObjectPropertyTable OXTImage::kPropertyTable =
{
	&OXTControl::kPropertyTable,
	sizeof(kProperties) / sizeof(kProperties[0]),
	&kProperties[0],
	nil,
};

////////////////////////////////////////////////////////////////////////////////

static OXTExecEnumTypeElementInfo _kOXTInterfaceImageResizeQualityElementInfo[] =
{
	{ "normal", INTERPOLATION_BOX, false },
	{ "good", INTERPOLATION_BILINEAR, false },
	{ "best", INTERPOLATION_BICUBIC, false },
};

static OXTExecEnumTypeInfo _kOXTInterfaceImageResizeQualityTypeInfo =
{
	"Interface.ImageResizeQuality",
	sizeof(_kOXTInterfaceImageResizeQualityElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceImageResizeQualityElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTInterfaceImagePaintCompressionElementInfo[] =
{
	{ "png", F_PNG, false },
	{ "jpeg", F_JPEG, false },
	{ "gif", F_GIF, false },
	{ "pict", F_PICT, false },
	{ "rle", F_RLE, false },
};

static OXTExecEnumTypeInfo _kOXTInterfaceImagePaintCompressionTypeInfo =
{
	"Interface.ImagePaintCompression",
	sizeof(_kOXTInterfaceImagePaintCompressionElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceImagePaintCompressionElementInfo
};

//////////

OXTExecEnumTypeInfo *kOXTInterfaceImageResizeQualityTypeInfo = &_kOXTInterfaceImageResizeQualityTypeInfo;
OXTExecEnumTypeInfo *kOXTInterfaceImagePaintCompressionTypeInfo = &_kOXTInterfaceImagePaintCompressionTypeInfo;

////////////////////////////////////////////////////////////////////////////////

void OXTImage::GetXHot(OXTExecContext& ctxt, integer_t& r_x)
{
	r_x  = xhot;
}

void OXTImage::SetXHot(OXTExecContext& ctxt, integer_t p_x)
{
	uint32_t t_pixwidth, t_pixheight;
	getgeometry(t_pixwidth, t_pixheight);
	xhot = OXTMax(1, OXTMin(xhot, (int32_t)t_pixwidth));
}

void OXTImage::GetYHot(OXTExecContext& ctxt, integer_t& r_y)
{
	r_y  = yhot;
}

void OXTImage::SetYHot(OXTExecContext& ctxt, integer_t p_y)
{
	uint32_t t_pixwidth, t_pixheight;
	getgeometry(t_pixwidth, t_pixheight);
	yhot = OXTMax(1, OXTMin(yhot, (int32_t)t_pixheight));
}

void OXTImage::GetHotSpot(OXTExecContext& ctxt, OXTPoint& r_spot)
{
	r_spot . x = xhot;
	r_spot . y = yhot;
}

void OXTImage::SetHotSpot(OXTExecContext& ctxt, OXTPoint p_spot)
{
	uint32_t t_pixwidth, t_pixheight;
	getgeometry(t_pixwidth, t_pixheight);
    // SN-2014-10-27: [[ Bug 13821 ]] Set the values of the parameter, not xhot and yhot
	xhot = OXTMax(1, OXTMin(p_spot . x, (int32_t)t_pixwidth));
	yhot = OXTMax(1, OXTMin(p_spot . y, (int32_t)t_pixheight));
}

void OXTImage::GetFileName(OXTExecContext& ctxt, OXTStringRef& r_name)
{
    if (getflag(F_HAS_FILENAME))
        r_name = OXTValueRetain(filename);
    else
        r_name = OXTValueRetain(kOXTEmptyString);
}

void OXTImage::SetFileName(OXTExecContext& ctxt, OXTStringRef p_name)
{
	OXTScrollMessagesWait t_wait;

    if (m_rep && m_rep->IsLocked())
    {
        ctxt . LegacyThrow(EE_IMAGE_MUTABLELOCK);
        return;
    }
    // MW-2013-06-24: [[ Bug 10977 ]] If we are setting the filename to
    //   empty, and the filename is already empty, do nothing.
	if ((m_rep != nil && m_rep->GetType() == kOXTImageRepReferenced &&
		OXTStringIsEmpty(p_name)) || !OXTStringIsEqualTo(p_name, filename, kOXTCompareExact))
	{
		OXTOrTellIfNoMemory(setfilename(p_name));
		resetimage();

        // MW-2013-06-25: [[ Bug 10980 ]] Only set the result to an error if we were
        //   attempting to set a non-empty filename.
		if (m_rep != nil || OXTStringIsEmpty(p_name))
			ctxt . SetTheResultToEmpty();
		else
			ctxt . SetTheResultToStaticCString("could not open image");
	}
}

void OXTImage::GetAlwaysBuffer(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting  = getflag(F_I_ALWAYS_BUFFER);
}

void OXTImage::SetAlwaysBuffer(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_I_ALWAYS_BUFFER))
		Redraw();
}

void OXTImage::GetImagePixmapId(OXTExecContext& ctxt, uinteger_t*& r_id)
{
    r_id = nil;
}

void OXTImage::SetImagePixmapId(OXTExecContext& ctxt, uinteger_t* p_id)
{
}

void OXTImage::GetMaskPixmapId(OXTExecContext& ctxt, uinteger_t*& r_id)
{
    r_id = nil;
}

void OXTImage::SetMaskPixmapId(OXTExecContext& ctxt, uinteger_t* p_id)
{
}

void OXTImage::GetDontDither(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_DONT_DITHER);
}

void OXTImage::SetDontDither(OXTExecContext& ctxt, bool setting)
{
	changeflag(setting, F_DONT_DITHER);
}

void OXTImage::GetMagnify(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getstate(CS_MAGNIFY);
}

void OXTImage::SetMagnify(OXTExecContext& ctxt, bool setting)
{
	if (changestate(setting, CS_MAGNIFY))
	{
		if (setting)
			startmag(rect.width >> 1, rect.height >> 1);
		else
			endmag(True);
		
		Redraw();
	}
}

void OXTImage::GetSize(OXTExecContext& ctxt, uinteger_t& r_size)
{
	void *t_data = nil;
	uinteger_t t_size = 0;
	OXTImageCompressedBitmap *t_compressed = nil;
	
	// OXT-Beyond: the size of the data the image would save.
	OXTOrTellIfNoMemory(ensurecompressed());
	
	if (m_rep != nil)
	{
		if (m_rep->GetType() == kOXTImageRepResident)
			static_cast<OXTResidentImageRep*>(m_rep)->GetData(t_data, t_size);
		else if (m_rep->GetType() == kOXTImageRepVector)
			static_cast<OXTVectorImageRep*>(m_rep)->GetData(t_data, t_size);
		else if (m_rep->GetType() == kOXTImageRepCompressed)
		{
			t_compressed = static_cast<OXTCompressedImageRep*>(m_rep)->GetCompressed();
			if (t_compressed->size != 0)
				t_size = t_compressed->size;
			else
			{
				for (uinteger_t i = 0; i < t_compressed->color_count; i++)
					t_size += t_compressed->plane_sizes[i];
			}
		}
	}
	
	r_size = t_size;
}

void OXTImage::GetCurrentFrame(OXTExecContext& ctxt, uinteger_t& r_frame)
{
	r_frame = currentframe + 1;
}

void OXTImage::SetCurrentFrame(OXTExecContext& ctxt, uinteger_t p_frame)
{
	setframe(p_frame - 1);
}

void OXTImage::GetFrameCount(OXTExecContext& ctxt, integer_t& r_count)
{
	r_count = m_rep == nil ? 0 : m_rep->GetFrameCount();
	if (r_count <= 1)
		r_count = 0;
}

void OXTImage::GetPalindromeFrames(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_PALINDROME_FRAMES);
}

void OXTImage::SetPalindromeFrames(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_PALINDROME_FRAMES))
		Redraw();
}

void OXTImage::GetConstantMask(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_CONSTANT_MASK);
}

void OXTImage::SetConstantMask(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_CONSTANT_MASK))
		Redraw();
}

void OXTImage::GetRepeatCount(OXTExecContext& ctxt, integer_t& r_count)
{
	r_count = repeatcount;
}

void OXTImage::SetRepeatCount(OXTExecContext& ctxt, integer_t p_count)
{
	if (p_count < 0)
		flags &= ~F_REPEAT_COUNT;
	else
		flags |= F_REPEAT_COUNT;
	irepeatcount = repeatcount = p_count;
	if (opened && m_rep != nil && m_rep->GetFrameCount() > 1 && repeatcount != 0)
	{
		setframe((uindex_t) currentframe == m_rep->GetFrameCount() - 1 ? 0 : currentframe + 1);
		
		// IM-2014-11-25: [[ ImageRep ]] Use ImageRep method to get frame duration
		uint32_t t_frame_duration;
		// OXT-Beyond: through the frameDurations and playRate
		if (getplaybackframeduration(currentframe, t_frame_duration))
			OXTscreen->addtimer(this, OXTM_internal, t_frame_duration);
	}
}

// OXT-Beyond: the frameDurations of an image. One line for each frame of an
//   animated image: the milliseconds that frame stays on screen, the file's
//   own (a GIF's delay) unless a script set its own. Empty for an image that
//   is not animated. The playRate does not show here: it divides what these
//   lines say when the animation runs.
void OXTImage::GetFrameDurations(OXTExecContext& ctxt, OXTStringRef& r_durations)
{
	uindex_t t_frame_count;
	t_frame_count = m_rep == nil ? 0 : m_rep->GetFrameCount();
	if (t_frame_count <= 1)
	{
		r_durations = OXTValueRetain(kOXTEmptyString);
		return;
	}

	OXTAutoListRef t_list;
	bool t_success;
	t_success = OXTListCreateMutable('\n', &t_list);

	for (uindex_t i = 0; t_success && i < t_frame_count; i++)
	{
		uint32_t t_duration;
		if (!m_rep->GetFrameDuration(i, t_duration))
			t_duration = 0;
		if (m_frame_durations != nil && i < m_frame_durations_count &&
			m_frame_durations[i] != kOXTImageFrameDurationFromFile)
			t_duration = m_frame_durations[i];

		OXTAutoStringRef t_line;
		t_success = OXTStringFormat(&t_line, "%u", t_duration) &&
			OXTListAppend(*t_list, *t_line);
	}

	if (t_success && OXTListCopyAsString(*t_list, r_durations))
		return;

	ctxt . Throw();
}

// Set it to one line for each frame, from the first: a whole number of
//   milliseconds (a fraction is rounded), or an empty line for a frame that
//   keeps its file's own. Frames past the last line keep theirs too; lines
//   past the last frame wait for an image with more frames. Empty puts every
//   frame back to its file's own duration. The setting is not saved with the
//   stack.
void OXTImage::SetFrameDurations(OXTExecContext& ctxt, OXTStringRef p_durations)
{
	uint32_t *t_durations;
	t_durations = nil;
	uindex_t t_count;
	t_count = 0;
	bool t_any;
	t_any = false;

	OXTAutoStringRefAsCString t_cstring;
	if (!t_cstring . Lock(p_durations))
	{
		ctxt . Throw();
		return;
	}

	const char *t_ptr;
	t_ptr = *t_cstring;
	const char *t_end;
	t_end = t_ptr + strlen(t_ptr);

	// An empty value, or one that ends with a return, has no line after it.
	while (t_ptr < t_end)
	{
		const char *t_line_end;
		t_line_end = t_ptr;
		while (t_line_end < t_end && *t_line_end != '\n')
			t_line_end++;

		// Trim spaces, tabs and a return's CR on either side.
		const char *t_first, *t_last;
		t_first = t_ptr;
		t_last = t_line_end;
		while (t_first < t_last && (*t_first == ' ' || *t_first == '\t' || *t_first == '\r'))
			t_first++;
		while (t_last > t_first && (t_last[-1] == ' ' || t_last[-1] == '\t' || t_last[-1] == '\r'))
			t_last--;

		uint32_t t_duration;
		t_duration = kOXTImageFrameDurationFromFile;
		if (t_last > t_first)
		{
			real8 t_value;
			if (!OXTU_stor8(OXTString(t_first, (uint4)(t_last - t_first)), t_value) ||
				!(t_value >= 0.0) || t_value > (real8)INT32_MAX)
			{
				OXTMemoryDeleteArray(t_durations);
				ctxt . LegacyThrow(EE_IMAGE_BADFRAMEDURATIONS);
				return;
			}
			t_duration = (uint32_t)floor(t_value + 0.5);
			t_any = true;
		}

		if (!OXTMemoryResizeArray(t_count + 1, t_durations, t_count))
		{
			OXTMemoryDeleteArray(t_durations);
			ctxt . Throw();
			return;
		}
		t_durations[t_count - 1] = t_duration;

		t_ptr = t_line_end < t_end ? t_line_end + 1 : t_end;
	}

	// Nothing but empty lines: every frame keeps its own, as with empty.
	if (!t_any)
	{
		OXTMemoryDeleteArray(t_durations);
		t_durations = nil;
		t_count = 0;
	}

	OXTMemoryDeleteArray(m_frame_durations);
	m_frame_durations = t_durations;
	m_frame_durations_count = t_count;
}

// OXT-Beyond: the playRate of an image: how fast it animates, 1 being the
//   pace its frames' durations give it (the default), 2 twice as fast, 0.5
//   half as fast. It divides every frame's duration as the next frame comes
//   up. Not saved with the stack.
void OXTImage::GetPlayRate(OXTExecContext& ctxt, double& r_rate)
{
	r_rate = m_play_rate;
}

void OXTImage::SetPlayRate(OXTExecContext& ctxt, double p_rate)
{
	// Zero would be every frame at once and a negative rate has no meaning:
	//   the repeatCount stops an animation, and currentFrame steps it.
	if (!(p_rate > 0.0) || !isfinite(p_rate))
	{
		ctxt . LegacyThrow(EE_IMAGE_BADPLAYRATE);
		return;
	}
	m_play_rate = p_rate;
}

void OXTImage::GetFormattedHeight(OXTExecContext& ctxt, integer_t& r_height)
{
	uindex_t t_width = 0, t_height = 0;
    getsourcegeometry(t_width, t_height);
	
	r_height = t_height;
}

void OXTImage::GetFormattedWidth(OXTExecContext& ctxt, integer_t& r_width)
{
	uindex_t t_width = 0, t_height = 0;
    getsourcegeometry(t_width, t_height);
	
	r_width = t_width;
}

void OXTImage::GetText(OXTExecContext& ctxt, OXTDataRef& r_text)
{
    if (m_rep == nullptr || m_rep->GetType() == kOXTImageRepReferenced)
    {
        r_text = OXTValueRetain(kOXTEmptyData);
        return;
    }
    
    bool t_success = false;
    
    OXTImage* t_image_to_work_on = this;   
    if (m_rep && m_rep->IsLocked())
    {
        t_image_to_work_on = new (nothrow) OXTImage(*this);
        OXTMust(t_image_to_work_on != nil);
    }
    else
    {
        t_image_to_work_on->recompress();
    }
    // OXT-Beyond: pixels held uncompressed give the data they would save.
    // (Without memory to copy or to compress them there is no such data)
    if (t_image_to_work_on->m_rep == nil || t_image_to_work_on->isediting() || !t_image_to_work_on->ensurecompressed())
    {
        if (t_image_to_work_on != this)
            delete t_image_to_work_on;
        ctxt . Throw();
        return;
    }
    
    void *t_data = nil;
	uindex_t t_size = 0;
	if (t_image_to_work_on->m_rep->GetType() == kOXTImageRepResident)
		static_cast<OXTResidentImageRep*>(t_image_to_work_on->m_rep)->GetData(t_data, t_size);
	else if (t_image_to_work_on->m_rep->GetType() == kOXTImageRepVector)
		static_cast<OXTVectorImageRep*>(t_image_to_work_on->m_rep)->GetData(t_data, t_size);
	else if (t_image_to_work_on->m_rep->GetType() == kOXTImageRepCompressed)
	{
		OXTImageCompressedBitmap *t_compressed = nil;
		t_compressed = static_cast<OXTCompressedImageRep*>(t_image_to_work_on->m_rep)->GetCompressed();
		if (t_compressed->data != nil)
		{
			t_data = t_compressed->data;
			t_size = t_compressed->size;
		}
		else
		{
			t_data = t_compressed->planes[0];
			t_size = t_compressed->plane_sizes[0];
		}
	}
	
    if (OXTDataCreateWithBytes((const byte_t *)t_data, t_size, r_text))
    {
        t_success = true;
    }

    if (t_image_to_work_on != this)
    {
        delete t_image_to_work_on;
    }
    if (!t_success)
    {
        ctxt . Throw();
        
    }
}


void OXTImage::SetText(OXTExecContext& ctxt, OXTDataRef p_text)
{
	OXTScrollMessagesWait t_wait;

    if (m_rep && m_rep->IsLocked())
    {
        ctxt . LegacyThrow(EE_IMAGE_MUTABLELOCK);
        return;
    }
	
    bool t_success = true;
	
	OXTImageBitmap *t_bitmap = nil;
	OXTImageCompressedBitmap *t_compressed = nil;
	OXTPoint t_hotspot;
	OXTStringRef t_name = nil;
	IO_handle t_stream = nil;
    OXTAutoDataRef t_data;
	
	if (OXTDataGetLength(p_text) == 0)
	{
        // MERG-2013-06-24: [[ Bug 10977 ]] If we have a filename then setting the
        //   text to empty shouldn't have an effect; otherwise we are unsetting the
        //   current text.
        if (!getflag(F_HAS_FILENAME))
        {
            // empty text - unset flags & set rep to nil;
            flags &= ~(F_COMPRESSION | F_TRUE_COLOR | F_HAS_FILENAME);
            setrep(nil);
        }
	}
	else
	{
		if (t_success)
            t_success = nil != (t_stream = OXTS_fakeopen(OXTDataGetBytePtr(p_text), OXTDataGetLength(p_text)));
		if (t_success)
			t_success = OXTImageImport(t_stream, nil, t_hotspot, t_name, t_compressed, t_bitmap);
		if (t_success)
		{
			if (t_compressed != nil)
				t_success = setcompressedbitmap(t_compressed);
			else if (t_bitmap != nil)
				t_success = setbitmap(t_bitmap, 1.0);
		}
		
		OXTImageFreeBitmap(t_bitmap);
		OXTImageFreeCompressedBitmap(t_compressed);
		OXTValueRelease(t_name);
		if (t_stream != nil)
			OXTS_close(t_stream);
	}
	
	if (t_success)
		resetimage();
	else
		// (Data that is no picture leaves the image as it was, and nothing is said of it)
		OXTOrTellIfNoMemory(false);
}

void OXTImage::GetImageData(OXTExecContext& ctxt, OXTDataRef& r_data)
{
    if (m_rep && m_rep->GetType() != kOXTImageRepMutable && m_rep->IsLocked())
    {
        ctxt . LegacyThrow(EE_IMAGE_MUTABLELOCK);
        return;
    }
    
    // IM-2013-02-07: image data must return a block of data, even if the image is empty.
	// image data should always be for an image the size of the rect.
    uint32_t t_pixel_count = rect.width * rect.height;
    uint32_t t_data_size = t_pixel_count * sizeof(uint32_t);
    
    OXTAutoByteArray t_buffer;
    
    bool t_success = true;
    
    t_success = t_buffer.New(t_data_size);
    
    if (t_success)
    {
        uint32_t *t_data_ptr = (uint32_t*)t_buffer.Bytes();
        if (m_rep == nil)
            OXTMemoryClear(t_data_ptr, t_data_size);
        else
        {
            // SN-2014-01-31: [[ Bug 11462 ]] Opening an image to get its data should not
            // reset its size: F_LOCK_LOCATION ensures the size - and the location, which
            // doesn't matter here - are read as they are stored.
            bool t_tmp_locked;
            t_tmp_locked = false;
            
            OXTImageBitmap *t_bitmap = nil;
            
            // (An image that got another size since the paint tools began is
            // read at the size it has now, as any image is. It isn't opened
            // for it, as it would be taken from the tools when it is closed.)
            bool t_edited = isediting();
            bool t_direct = iseditingtosize();
            if (t_direct)
            {
                t_success = static_cast<OXTMutableImageRep *>(m_rep)->LockBitmap(0, 0, t_bitmap);
            }
            else
            {
                if (!getflag(F_LOCK_LOCATION))
                {
                    setflag(true, F_LOCK_LOCATION);
                    t_tmp_locked = true;
                }
                if (!t_edited)
                    openimage();
                t_success = lockbitmap(t_bitmap, false);
            }
            // IM-2014-09-02: [[ Bug 13295 ]] Call lockbitmap() insted of copybitmap() to avoid unnecessary copy
            
            if (t_success)
            {
                OXTMemoryCopy(t_data_ptr, t_bitmap->data, t_data_size);
                // IM-2013-09-16: [[ RefactorGraphics ]] [[ Bug 11185 ]] Use correct pixel format (xrgb) for imagedata
#if (kOXTGPixelFormatNative != kOXTGPixelFormatARGB)
                while (t_pixel_count--)
                {
                    uint8_t t_r, t_g, t_b, t_a;
                    OXTGPixelUnpackNative(*t_data_ptr, t_r, t_g, t_b, t_a);
                    *t_data_ptr++ = OXTGPixelPack(kOXTGPixelFormatARGB, t_r, t_g, t_b, t_a);
                }
#endif
            }
            
            if (t_direct)
            {
                static_cast<OXTMutableImageRep *>(m_rep)->UnlockBitmap(0, t_bitmap);
            }
            else
            {
                unlockbitmap(t_bitmap);
                if (t_tmp_locked)
                    setflag(false, F_LOCK_LOCATION);
                if (!t_edited)
                    closeimage();
            }
        }
    }
	if (t_success && t_buffer.CreateDataAndRelease(r_data))
        return;
    
    ctxt . Throw();
}

void OXTImage::SetImageData(OXTExecContext& ctxt, OXTDataRef p_data)
{
	OXTScrollMessagesWait t_wait;

    if (m_rep && m_rep->IsLocked())
    {
        ctxt . LegacyThrow(EE_IMAGE_MUTABLELOCK);
        return;
    }
	
    uindex_t t_length;
	t_length = OXTDataGetLength(p_data);
	if (t_length != 0)
	{
		bool t_success = true;
		
		OXTImageBitmap *t_copy = nil;
        if (m_rep != nil)
        {
            t_success = copybitmap(false, t_copy);
        }
		else
		{
			t_success = OXTImageBitmapCreate(rect.width, rect.height, t_copy);
			if (t_success)
                OXTImageBitmapSet(t_copy, OXTGPixelPackNative(0, 0, 0, 255)); // set to opaque black
		}
		
		// OXT-Beyond: an image without a size has no rows to share the data out to (see
		//   OXTImageSetMask)
		if (t_success && t_copy->height != 0)
		{
			uint32_t t_stride = OXTMin(t_length / t_copy->height, t_copy->width * 4);
			uint32_t t_width = t_stride / 4;
			
			uint8_t *t_src_ptr = (uint8_t*)OXTDataGetBytePtr(p_data);
			uint8_t *t_dst_ptr = (uint8_t*)t_copy->data;
			for (uindex_t y = 0; y < t_copy->height; y++)
			{
                uint32_t *t_dst_row = (uint32_t*)t_dst_ptr;
				for (uindex_t x = 0; x < t_width; x++)
				{
					// OXT-Beyond: (with data of another size than the image's, a row begins
					//   anywhere, and not only where an integer may)
					uint32_t t_pixel;
					OXTMemoryCopy(&t_pixel, t_src_ptr + x * 4, sizeof(t_pixel));

					uint8_t a, r, g, b;
                    OXTGPixelUnpack(kOXTGPixelFormatARGB, t_pixel, r, g, b, a);
                    
                    // IM-2013-10-25: [[ Bug 11314 ]] Preserve current alpha values when setting the imagedata
                    *t_dst_row = OXTGPixelPackNative(r, g, b, OXTGPixelGetNativeAlpha(*t_dst_row));
                    t_dst_row++;
				}
				t_src_ptr += t_stride;
				t_dst_ptr += t_copy->stride;
			}
			
			t_success = setbitmap(t_copy, 1.0);
		}
		
		OXTOrTellIfNoMemory(t_success);
		OXTImageFreeBitmap(t_copy);
		
		resetimage();
	}
}

void OXTImage::GetTransparencyData(OXTExecContext &ctxt, bool p_flatten, OXTDataRef &r_data)
{
    if (m_rep && m_rep->GetType() != kOXTImageRepMutable && m_rep->IsLocked())
    {
        ctxt . LegacyThrow(EE_IMAGE_MUTABLELOCK);
        return;
    }
    
    uint32_t t_pixel_count = rect.width * rect.height;
	uint32_t t_data_size = t_pixel_count;
    
	bool t_success = true;
    
	OXTAutoByteArray t_buffer;
	
	t_success = t_buffer.New(t_data_size);
	
	if (t_success)
	{
		uint8_t *t_data_ptr = (uint8_t*)t_buffer.Bytes();
		if (m_rep == nil)
			OXTMemoryClear(t_data_ptr, t_data_size);
		else
        {
            // SN-2014-07-09: [[ MERGE-6.7 ]] Apply Ian's fix in the exec file
            // IM-2014-06-18: [[ Bug 12646 ]] Apply Seb's fix here too.
            // SN-2014-01-31: [[ Bug 11462 ]] Opening an image to get its data should not
            // reset its size: F_LOCK_LOCATION ensures the size - and the location, which
            // doesn't matter here - are read as they are stored.
            bool t_tmp_locked;
            t_tmp_locked = false;
            
            OXTImageBitmap *t_bitmap = nil;
            
            // (An image that got another size since the paint tools began is
            // read at the size it has now, as any image is. It isn't opened
            // for it, as it would be taken from the tools when it is closed.)
            bool t_edited = isediting();
            bool t_direct = iseditingtosize();
            if (t_direct)
            {
                t_success = static_cast<OXTMutableImageRep *>(m_rep)->LockBitmap(0, 0, t_bitmap);
            }
            else
            {
                if (!getflag(F_LOCK_LOCATION))
                {
                    setflag(true, F_LOCK_LOCATION);
                    t_tmp_locked = true;
                }
                if (!t_edited)
                    openimage();
                t_success = lockbitmap(t_bitmap, true);
            }
            
            if (t_success)
			{
				uint8_t *t_src_ptr = (uint8_t*)t_bitmap->data;
				for (uindex_t y = 0; y < t_bitmap->height; y++)
				{
					uint32_t *t_src_row = (uint32_t*)t_src_ptr;
					for (uindex_t x = 0; x < t_bitmap->width; x++)
					{
                        uint8_t t_alpha;
                        t_alpha = OXTGPixelGetNativeAlpha(*t_src_row++);
						if (p_flatten && t_alpha > 0)
							*t_data_ptr++ = 0xFF;
						else
							*t_data_ptr++ = t_alpha;
					}
					t_src_ptr += t_bitmap->stride;
				}
			}
            
            if (t_direct)
            {
                static_cast<OXTMutableImageRep *>(m_rep)->UnlockBitmap(0, t_bitmap);
            }
            else
            {
                unlockbitmap(t_bitmap);
                if (t_tmp_locked)
                    setflag(false, F_LOCK_LOCATION);
                if (!t_edited)
                    closeimage();
            }
		}
	}
	
	if (t_success && t_buffer.CreateDataAndRelease(r_data))
        return;
    
    ctxt . Throw();
}

extern void OXTImageSetMask(OXTImageBitmap *p_bitmap, uint8_t *p_mask_data, uindex_t p_mask_size, bool p_is_alpha);
void OXTImage::SetTransparencyData(OXTExecContext &ctxt, bool p_flatten, OXTDataRef p_data)
{
	OXTScrollMessagesWait t_wait;

    if (m_rep && m_rep->IsLocked())
    {
        ctxt . LegacyThrow(EE_IMAGE_MUTABLELOCK);
        return;
    }
	uindex_t t_length = OXTDataGetLength(p_data);
	if (t_length != 0)
	{
		bool t_success = true;
		
		OXTImageBitmap *t_copy = nil;
		if (m_rep != nil)
		{
            // PM-2015-02-09: [[ Bug 14483 ]] Reverted patch for bugfix 13938
            t_success = copybitmap(false, t_copy);
		}
		else
		{
			t_success = OXTImageBitmapCreate(rect.width, rect.height, t_copy);
			if (t_success)
                OXTImageBitmapSet(t_copy, OXTGPixelPackNative(0, 0, 0, 255)); // set to opaque black
		}
		
		if (t_success)
		{
			OXTImageSetMask(t_copy, (uint8_t*)OXTDataGetBytePtr(p_data), t_length, !p_flatten);
            // PM-2015-02-09: [[ Bug 14483 ]] Reverted patch for bugfix 14347
            t_success = setbitmap(t_copy, 1.0);
		}
		
		OXTOrTellIfNoMemory(t_success);
		OXTImageFreeBitmap(t_copy);
		
		resetimage();
	}
}

void OXTImage::GetMaskData(OXTExecContext& ctxt, OXTDataRef& r_data)
{
	GetTransparencyData(ctxt, true, r_data);
}

void OXTImage::SetMaskData(OXTExecContext& ctxt, OXTDataRef p_data)
{
	SetTransparencyData(ctxt, true, p_data);
}

void OXTImage::GetAlphaData(OXTExecContext& ctxt, OXTDataRef& r_data)
{
	GetTransparencyData(ctxt, false, r_data);
}

void OXTImage::SetAlphaData(OXTExecContext& ctxt, OXTDataRef p_data)
{
	SetTransparencyData(ctxt, false, p_data);
    Redraw();
}

void OXTImage::GetResizeQuality(OXTExecContext& ctxt, intenum_t& r_quality)
{
	r_quality = (intenum_t)resizequality;
}

void OXTImage::SetResizeQuality(OXTExecContext& ctxt, intenum_t p_quality)
{
	if (resizequality == p_quality)
		return;

	resizequality = (uint1)p_quality;

	// OXT-Beyond: the image, and what shows it as its icon, was seen with the
	//   new quality only after something else had it drawn again.
	Redraw();
	notifyneeds(false);
}

void OXTImage::GetPaintCompression(OXTExecContext& ctxt, intenum_t& r_compression)
{
	// OXT-Beyond: pixels held uncompressed (the paintCompression "none") are
	//   compressed first, so this is the format the image's text and saved
	//   data are in, as it always was; the mime library reads it so.
	OXTOrTellIfNoMemory(ensurecompressed());
	
	uint4 pc;
	pc = getcompression();
	r_compression = (intenum_t)pc;
}

void OXTImage::GetAngle(OXTExecContext& ctxt, integer_t& r_angle)
{
	r_angle = angle;
}

void OXTImage::SetAngle(OXTExecContext& ctxt, integer_t p_angle)
{
	while (p_angle < 0)
		p_angle += 360;
	p_angle %= 360;

	if (p_angle != angle)
	{
		// MW-2010-11-25: [[ Bug 9195 ]] Make sure we have some image data to rotate, otherwise
		//   odd things happen with the rect.
		OXTRectangle oldrect = rect;
        rotate_transform(p_angle);
		
		angle = p_angle;
		
		if (angle)
			flags |= F_ANGLE;
		else
			flags &= ~F_ANGLE;
		
		// MW-2011-08-18: [[ Layers ]] Notify of rect changed and invalidate.
		layer_rectchanged(oldrect, true);
		
		notifyneeds(false);
	}
}

// SN-2014-06-25: [[ MERGE-6.7 ]] P_CENTER_RECT property's getter added
// MW-2014-06-20: [[ ImageCenterRect ]] Setter for centerRect property.
void OXTImage::SetCenterRectangle(OXTExecContext& ctxt, OXTRectangle *p_rectangle)
{
    if (p_rectangle == nil)
        m_center_rect = OXTRectangleMake(INT16_MIN, INT16_MIN, UINT16_MAX, UINT16_MAX);
    else
    {
        m_center_rect . x = OXTU_max(p_rectangle -> x, 0);
        m_center_rect . y = OXTU_max(p_rectangle -> y, 0);
        m_center_rect . width = OXTU_max(p_rectangle -> width, 0);
        m_center_rect . height = OXTU_max(p_rectangle -> height, 0);
    }
    
    notifyneeds(false);
    
    if (opened)
        layer_redrawall();
}

// SN-2014-06-25: [[ MERGE-6.7 ]] P_CENTER_RECT property's setter added
// MW-2014-06-20: [[ ImageCenterRect ]] Getter for centerRect property.
void OXTImage::GetCenterRectangle(OXTExecContext& ctxt, OXTRectangle *&r_rectangle)
{
    if (m_center_rect . x != INT16_MIN)
        // AL-2014-11-05: [[ Bug 13943 ]] Return center rect correctly
        *r_rectangle = m_center_rect;
    else
        r_rectangle = NULL;
}

void OXTImage::SetBlendLevel(OXTExecContext& ctxt, uinteger_t level)
{
    OXTObject::SetBlendLevel(ctxt, level);
    notifyneeds(false);
}

void OXTImage::SetInk(OXTExecContext& ctxt, intenum_t ink)
{
    OXTControl::SetInk(ctxt, ink);
    notifyneeds(false);
}

// OXT-Beyond: an image that is turned and let go of its size takes the size
//   that its picture has, but does so when it is drawn next (updaterect), and
//   only the place that it had was drawn then: it was seen cut off. The place
//   that it will have is drawn too. (Its rect still changes when it always did.)
void OXTImage::SetLockLocation(OXTExecContext& ctxt, bool setting)
{
	OXTControl::SetLockLocation(ctxt, setting);

	if (!opened || m_rep == nil)
		return;

	OXTRectangle t_rect;
	t_rect = rect;
	bool t_has_transform;
	t_has_transform = m_has_transform;
	OXTGAffineTransform t_transform;
	t_transform = m_transform;

	apply_transform();

	OXTRectangle t_next_rect;
	t_next_rect = rect;
	rect = t_rect;
	m_has_transform = t_has_transform;
	m_transform = t_transform;

	if (!OXTU_equal_rect(rect, t_next_rect))
		layer_rectchanged(t_next_rect, true);
}

void OXTImage::SetVisible(OXTExecContext& ctxt, uinteger_t part, bool setting)
{
	bool wasvisible = isvisible();
	OXTObject::SetVisible(ctxt, part, setting);
    if (!(OXTInterfaceControlSettings() . buffer_hidden_images || flags & F_I_ALWAYS_BUFFER)
        && !isvisible() && m_rep != nil)
        closeimage();
    if (state & CS_IMAGE_PM && opened > 0)
    {
        // MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
        layer_redrawall();
    }
    if (isvisible() && !wasvisible && m_rep != nil && m_rep->GetFrameCount() > 1)
    {
		// IM-2014-11-25: [[ ImageRep ]] Use ImageRep method to get frame duration
		uint32_t t_frame_duration;
		// OXT-Beyond: through the frameDurations and playRate
		if (getplaybackframeduration(currentframe, t_frame_duration))
        {
            OXTscreen->addtimer(this, OXTM_internal, t_frame_duration);
        }
    }
}

// MERG-2015-02-11: [[ ImageMetadata ]] Refactored image metadata property
void OXTImage::GetMetadataProperty(OXTExecContext& ctxt, OXTNameRef p_prop, OXTExecValue& r_value)
{
	// AL-2015-07-22: [[ Bug 15620 ]] If image rep is nil, don't try to fetch metadata
	bool t_stat;
	t_stat = m_rep != nil;

	OXTAutoArrayRef t_metadata;
	if (t_stat)
		t_stat = OXTImageRepGetMetadata(m_rep, &t_metadata);

	if (t_stat)
	{
		if (p_prop == nil || OXTNameIsEmpty(p_prop))
		{
			r_value . arrayref_value = OXTValueRetain(*t_metadata);
			r_value . type = kOXTExecValueTypeArrayRef;
		}
		else
		{
			t_stat = OXTArrayFetchValue(*t_metadata, true, p_prop, r_value.valueref_value);
			if (t_stat)
			{
				OXTValueRetain(r_value.valueref_value);
				r_value.type = kOXTExecValueTypeValueRef;
			}
		}
	}

	if (!t_stat)
	{
		r_value . arrayref_value = OXTValueRetain(kOXTEmptyArray);
		r_value . type = kOXTExecValueTypeArrayRef;
	}
}
