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

#include "util.h"
#include "image.h"
#include "stack.h"
#include "sellst.h"


#include "globals.h"
#include "interface-settings.h"
#include "osspec.h"
#include "context.h"

#include "filepath.h"
#include "scrollmessages.h"

#include "module-resources.h"

//////////////////////////////////////////////////////////////////////

// MW-2014-07-17: [[ ImageMetadata ]] Convert array to the metadata struct.
bool OXTImageParseMetadata(OXTExecContext& ctxt, OXTArrayRef p_array, OXTImageMetadata& r_metadata)
{
    OXTValueRef t_value;
    real64_t t_density;
    
    if (OXTArrayFetchValue(p_array, false, OXTNAME("density"), t_value)
            && ctxt . ConvertToReal(t_value, t_density))
    {
        r_metadata . has_density = true;
        r_metadata . density = t_density;
    }
    else
        r_metadata . has_density = false;
    
    return true;
}

//////////////////////////////////////////////////////////////////////

bool OXTImageCompress(OXTImageBitmap *p_bitmap, bool p_dither, OXTImageCompressedBitmap *&r_compressed)
{
	bool t_success = true;

	bool t_alpha;

	// A PNG with a palette says that some of its colors are clear, and not
	// whether they are partly clear. Those pixels can't be held by the "rle"
	// form, whose mask has one bit for each, so the bitmap is asked for them.
	if (OXTImageBitmapHasTransparency(p_bitmap, t_alpha) && !t_alpha)
	{
		OXTImageBitmapCheckTransparency(p_bitmap);
		t_alpha = p_bitmap->has_alpha;
		p_bitmap->has_transparency = true;
	}

	// OXT-Beyond: the paintCompression "none" (EX_RAW) holds changed pixels
	//   uncompressed (OXTImage::setbitmap); when they are compressed after all,
	//   they are compressed as "rle", the default, does.
	Export_format t_format = OXTInterfaceFormatSettings() . paint_compression;
	if (t_format == EX_RAW)
		t_format = EX_PBM;

	if (!t_alpha && t_format == EX_PBM)
	{
		t_success = OXTImageCompressRLE(p_bitmap, r_compressed);
	}
	else
	{
		uint32_t t_compression;
		void *t_buffer = nil;
		uindex_t t_size = 0;

		IO_handle t_stream = nil;
		t_success = nil != (t_stream = OXTS_fakeopenwrite());
		if (t_success)
		{
			 if (t_format == EX_GIF)
			 {
				 t_compression = F_GIF;
				 t_success = OXTImageEncodeGIF(p_bitmap, t_stream, p_dither, t_size);
			 }
			 else if (t_format == EX_JPEG)
			 {
				 t_compression = F_JPEG;
				 t_success = OXTImageEncodeJPEG(p_bitmap, nil, t_stream, t_size);
			 }
			 else
			 {
				 t_compression = F_PNG;
				 t_success = OXTImageEncodePNG(p_bitmap, nil, t_stream, t_size);
			 }
		}

		// OXT-Beyond: this gave its own success for the encoder's. A picture
		// that the encoder refused (one with no pixels, or wider than a PNG
		// or JPEG may be) left the image with no data, and a stack saved with
		// it could not be opened again.
		if (t_stream != nil && OXTS_closetakingbuffer_uint32(t_stream, t_buffer, t_size) != IO_NORMAL)
			t_success = false;

		if (t_success)
			t_success = OXTImageCreateCompressedBitmap(t_compression, r_compressed);

		if (t_success)
		{
			r_compressed->data = (uint8_t*)t_buffer;
			r_compressed->size = t_size;

			t_buffer = nil;
		}

		OXTMemoryDelete(t_buffer);
	}

	return t_success;
}

void OXTImage::recompress()
{
	// (An image can be flipped or rotated while it isn't open, on another card: what it
	// saves is that picture too)
	if (!isediting())
		return;

	finishediting();

	state &= ~CS_EDITED;
	flags &= ~F_NEED_FIXING;
}

bool OXTImage::decompressbrush(OXTGImageRef &r_brush)
{
	/* TODO - may be able to improve this now by rasterizing the metafile */
	if (getcompression() == F_PICT || m_rep == nil)
	{
		return false;
		//r_mask = r_data = DNULL;
		//r_bitmap = OXTscreen->createimage(1, 32, 32, False, 0x0, False, False);
		//return;
	}

	bool t_success = true;

	OXTGImageFrame t_frame;

	// IM-2013-10-30: [[ FullscreenMode ]] REVISIT: We try here to acquire the brush
	// bitmap at 1.0 scale, but currently ignore the set density value of the returned frame.
	// We may have to add support for hi-res brushes OR scale the resulting bitmap appropriately.
	t_success = m_rep->LockImageFrame(0, 1.0, t_frame);

	if (t_success)
    {
		r_brush = OXTGImageRetain(t_frame.image);

        m_rep->UnlockImageFrame(0, t_frame);
    }
    
	return t_success;
}

void OXTImagePrepareRepForDisplayAtDensity(OXTImageRep *p_rep, OXTGFloat p_density)
{
	if (p_rep != nil)
	{
		/* OVERHAUL - REVISIT: for the moment, prepared images are premultiplied
		 * as we expect them to be rendered, but if not then this is actually
		 * causing more work to be done than needed */
		OXTGImageFrame t_frame;
		if (p_rep->LockImageFrame(0, p_density, t_frame))
            p_rep->UnlockImageFrame(0, t_frame);
	}
}

void OXTImage::prepareimage()
{
	OXTImagePrepareRepForDisplayAtDensity(m_rep, getdevicescale());
}

void OXTImage::openimage()
{
	uindex_t t_width, t_height;
	if (!m_image_opened && m_rep != nil && m_rep->GetGeometry(t_width, t_height))
	{
		// MW-2013-06-21: [[ Valgrind ]] Initialize width/height to defaults in
		//   case GetGeometry fails.
		t_width = rect . width;
		t_height = rect . height;
		
		getsourcegeometry(t_width, t_height);
		
		// On open, set the width & height to the formatted width & height
		OXTRectangle t_old_rect;
		t_old_rect = rect;
		if (t_width != rect.width || t_height != rect.height)
		{
			if ((flags & F_LOCK_LOCATION) == 0)
				takepicturesize(t_width, t_height);
		}

		// IM-2013-11-21: [[ Bug 11486 ]] Apply the transform now so the rect is adjusted for rotation.
		apply_transform();
		
		// IM-2013-02-05: preload image data for buffered images
		if (getflag(F_I_ALWAYS_BUFFER) || OXTInterfaceControlSettings() . buffer_hidden_images)
			prepareimage();

		// MW-2011-09-12: [[ Redraw ]] If the rect has changed then notify the layer.
		//   (note we have to check 'parent' as at the moment OXTImage is used for
		//    the rb* icons which are unowned!).
		if (parent && !OXTU_equal_rect(t_old_rect, rect))
			layer_rectchanged(t_old_rect, false);

		if (m_rep->GetFrameCount() > 1)
		{
			irepeatcount = repeatcount;
			state |= CS_DO_START;
		}
	}

	m_image_opened++;
}

void OXTImage::closeimage()
{
	if (!m_image_opened)
		return;

	// cancel any internal messages for this object (used for GIF animation)
	OXTscreen->cancelmessageobject(this, OXTM_internal);

	recompress();

	m_image_opened--;

	releasepictures();
}

bool OXTU_israwimageformat(Export_format p_format)
{
	return p_format == EX_RAW || p_format == EX_RAW_ARGB || p_format == EX_RAW_ABGR || \
		p_format == EX_RAW_RGBA || p_format == EX_RAW_BGRA || p_format == EX_RAW_INDEXED;
}

bool OXTImageEncode(OXTImageBitmap *p_bitmap, Export_format p_format, bool p_dither, OXTImageMetadata *p_metadata, IO_handle p_stream, uindex_t &r_bytes_written)
{
	bool t_success = true;
	switch (p_format)
	{
	case EX_JPEG:
		t_success = OXTImageEncodeJPEG(p_bitmap, p_metadata, p_stream, r_bytes_written);
		break;

	case EX_PNG:
		t_success = OXTImageEncodePNG(p_bitmap, p_metadata, p_stream, r_bytes_written);
		break;

	case EX_GIF:
		t_success = OXTImageEncodeGIF(p_bitmap, p_stream, p_dither, r_bytes_written);
		break;

	case EX_BMP:
		t_success = OXTImageEncodeBMP(p_bitmap, p_stream, r_bytes_written);
		break;

	case EX_RAW_ARGB:
	case EX_RAW_ABGR:
	case EX_RAW_RGBA:
	case EX_RAW_BGRA:
		t_success = OXTImageEncodeRawTrueColor(p_bitmap, p_stream, p_format, r_bytes_written);
		break;

	case EX_RAW_INDEXED:
		t_success = OXTImageEncodeRawIndexed(p_bitmap, p_stream, r_bytes_written);
		break;

	default:
		t_success = OXTImageEncodePPM(p_bitmap, p_stream, r_bytes_written);
	}

	return t_success;
}

bool OXTImageEncode(OXTImageIndexedBitmap *p_indexed, Export_format p_format, OXTImageMetadata *p_metadata, IO_handle p_stream, uindex_t &r_bytes_written)
{
	bool t_success = true;
	switch (p_format)
	{
	case EX_PNG:
		t_success = OXTImageEncodePNG(p_indexed, p_metadata, p_stream, r_bytes_written);
		break;

	case EX_GIF:
		t_success = OXTImageEncodeGIF(p_indexed, p_stream, r_bytes_written);
		break;

	case EX_RAW_INDEXED:
		t_success = OXTImageEncodeRawIndexed(p_indexed, p_stream, r_bytes_written);
		break;

	default:
		{
			OXTImageBitmap *t_bitmap = nil;
			t_success = OXTImageConvertIndexedToBitmap(p_indexed, t_bitmap);
			if (t_success)
				t_success = OXTImageEncode(t_bitmap, p_format, false, p_metadata, p_stream, r_bytes_written);
			OXTImageFreeBitmap(t_bitmap);
		}
	}

	return t_success;
}

bool OXTImageExport(OXTImageBitmap *p_bitmap, Export_format p_format, OXTImagePaletteSettings *p_palette_settings, bool p_dither, OXTImageMetadata *p_metadata, IO_handle p_stream, IO_handle p_mstream)
{
	bool t_success = true;

	OXTImageIndexedBitmap *t_indexed = nil;
	uint32_t t_size, t_mask_size;

	if (t_success)
	{
		if (p_palette_settings != nil && p_palette_settings->type != kOXTImagePaletteTypeEmpty)
		{
			t_success = OXTImageQuantizeColors(p_bitmap, p_palette_settings, p_dither, p_format == EX_GIF || p_format == EX_PNG, t_indexed);
			if (t_success)
				t_success = OXTImageEncode(t_indexed, p_format, p_metadata, p_stream, t_size);
		}
		else
			t_success = OXTImageEncode(p_bitmap, p_format, p_dither, p_metadata, p_stream, t_size);
	}

	if (t_success && p_mstream != nil)
		t_success = OXTImageEncodePBM(p_bitmap, p_mstream, t_mask_size);

	OXTImageFreeIndexedBitmap(t_indexed);

	return t_success;
}

void OXTImage::reopen(bool p_newfile, bool p_lock_size)
{
	if (!opened)
		return;
	uint4 oldstate = state & (CS_NO_MESSAGES | CS_SELECTED
	                          | CS_MFOCUSED | CS_KFOCUSED);
	OXTControlHandle oldfocused = focused;

	state &= ~CS_SELECTED;
	uint2 opencount = opened;
	
	// MW-2011-10-01: [[ Bug 9777 ]] Make sure we don't clobber layer attrs.
	if (m_layer_id != 0)
		state |= CS_KEEP_LAYER;
	
	while (opened)
		close();

	if (p_newfile)
		flags &= ~(F_COMPRESSION | F_TRUE_COLOR);
	Boolean was = (flags & F_I_ALWAYS_BUFFER) != 0;
	flags |= F_I_ALWAYS_BUFFER;
	OXTRectangle orect = rect;
	uint32_t oldflags = flags;
	if (p_lock_size)
		flags |= F_LOCK_LOCATION;
	while (opencount--)
		open();
	
	// MW-2011-10-01: [[ Bug 9777 ]] Turn off anti-layer clobbering state.
	if (m_layer_id != 0)
		state &= ~CS_KEEP_LAYER;
	
	flags = oldflags;
	if (!was)
		flags &= ~F_I_ALWAYS_BUFFER;

	state |= oldstate;

	if (oldfocused.IsBoundTo(this))
		focused = this;

	// MW-2011-08-17: [[ Layers ]] Notify of the change in rect and invalidate.
	// MW-2012-04-02: [[ Bug 10144 ]] Crash when pasting into an image - methods called on
	//   image with no parent, so check parent != nil.
	if (parent && !resizeparent())
		layer_rectchanged(orect, true);
}

////////////////////////////////////////////////////////////////////////////////

IO_stat OXTImage::import(OXTStringRef newname, IO_handle stream, IO_handle mstream)
{
	OXTScrollMessagesWait t_wait;

	bool t_success = true;

	OXTImageCompressedBitmap *t_compressed = nil;
	OXTImageBitmap *t_bitmap = nil;
	OXTStringRef t_name = nil;
	OXTPoint t_hotspot = {1, 1};
    
	t_success = OXTImageImport(stream, mstream, t_hotspot, t_name, t_compressed, t_bitmap);

	if (t_success)
	{
		if (t_compressed == nil)
			t_success = setbitmap(t_bitmap, 1.0);
		else
			t_success = setcompressedbitmap(t_compressed);
	}

	OXTImageFreeCompressedBitmap(t_compressed);
	OXTImageFreeBitmap(t_bitmap);

	uindex_t t_width, t_height;
	if (t_success)
		t_success = getsourcegeometry(t_width, t_height);

	if (t_success)
	{
		xhot = t_hotspot.x;
		yhot = t_hotspot.y;

		bool t_resize = true;
		t_resize = !(flags & F_LOCK_LOCATION);
		if (t_resize)
		{
			rect.width = t_width;
			rect.height = t_height;
		}

		if (m_rep->GetFrameCount() > 1)
		{
			if ((flags & F_REPEAT_COUNT) == 0)
				repeatcount = -1;
			irepeatcount = repeatcount;
			state |= CS_DO_START;
		}

		if (isunnamed() && t_name != nil)
        {
            OXTNewAutoNameRef t_name_nameref;
            t_success = OXTNameCreate(t_name, &t_name_nameref);
			if (t_success)
				setname(*t_name_nameref);
        }
		if (t_success && isunnamed() && newname != nil)
		{
            OXTNewAutoNameRef t_name_nameref;
            OXTAutoStringRef t_leaf;
            uindex_t t_offset;
            if (OXTStringLastIndexOfChar(newname, PATH_SEPARATOR, UINDEX_MAX, kOXTCompareExact, t_offset))
                t_success = OXTStringCopySubstring(newname, OXTRangeMakeMinMax(t_offset + 1, OXTStringGetLength(newname)), &t_leaf)
                    && OXTNameCreate(*t_leaf, &t_name_nameref);
            else
                t_success = OXTNameCreate(newname, &t_name_nameref);

			if (t_success)
				setname(*t_name_nameref);
		}
	}

	OXTValueRelease(t_name);

	return t_success ? IO_NORMAL : IO_ERROR;
}

void OXTImage::set_gif(uint1 *data, uint4 length)
{
	if (data == nil)
		setrep(nil);
	else
		setdata(data, length);

	flags |= F_GIF;
	obj_id = 1;
}
