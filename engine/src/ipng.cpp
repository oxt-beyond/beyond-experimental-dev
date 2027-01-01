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
#include "png.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "uidc.h"
#include "util.h"
#include "image.h"

#include "globals.h"
#include "interface-settings.h"

#include "imageloader.h"

#define NATIVE_ALPHA_BEFORE ((kOXTGPixelFormatNative & kOXTGPixelAlphaPositionFirst) == kOXTGPixelAlphaPositionFirst)

#define NATIVE_ORDER_BGR ((kOXTGPixelFormatNative & kOXTGPixelOrderRGB) == 0)

#if NATIVE_ALPHA_BEFORE
#define OXTPNG_FILLER_POSITION PNG_FILLER_BEFORE
#else
#define OXTPNG_FILLER_POSITION PNG_FILLER_AFTER
#endif

extern "C" void fakeflush(png_structp png_ptr)
{}

// libpng's memory is the engine's, so that the script is told when it is that that is missing
extern "C" png_voidp png_mallocFunc(png_structp p_png, png_alloc_size_t p_size)
{
	void *t_block;
	return OXTMemoryAllocate(p_size, t_block) ? t_block : nullptr;
}

extern "C" void png_freeFunc(png_structp p_png, png_voidp p_block)
{
	OXTMemoryDeallocate(p_block);
}

////////////////////////////////////////////////////////////////////////////////

extern "C" void stream_read(png_structp png_ptr, png_bytep data, png_size_t length)
{
	IO_handle t_stream = (IO_handle)png_get_io_ptr(png_ptr);

	if (IO_read(data, (uint4)length, t_stream) != IO_NORMAL)
		png_error(png_ptr, (char *)"pnglib read error");
}

static void OXTPNGSetNativePixelFormat(png_structp p_png)
{
#if NATIVE_ORDER_BGR
	png_set_bgr(p_png);
#endif
	
#if NATIVE_ALPHA_BEFORE
	png_set_swap_alpha(p_png);
#endif
}

class OXTPNGImageLoader : public OXTImageLoader
{
public:
	OXTPNGImageLoader(IO_handle p_stream);
	virtual ~OXTPNGImageLoader();
	
	virtual OXTImageLoaderFormat GetFormat() { return kOXTImageFormatPNG; }
	
protected:
	virtual bool LoadHeader(uint32_t &r_width, uint32_t &r_height, uint32_t &r_xhot, uint32_t &r_yhot, OXTStringRef &r_name, uint32_t &r_frame_count, OXTImageMetadata &r_metadata);
	virtual bool LoadFrames(OXTBitmapFrame *&r_frames, uint32_t &r_count);
	
private:
	png_structp m_png;
	png_infop m_info;
	png_infop m_end_info;
	
	int m_bit_depth;
	int m_color_type;
	
	OXTColorTransformRef m_color_xform;
};

OXTPNGImageLoader::OXTPNGImageLoader(IO_handle p_stream) : OXTImageLoader(p_stream)
{
	m_png = nil;
	m_info = nil;
	m_end_info = nil;
	m_color_xform = nil;
}

OXTPNGImageLoader::~OXTPNGImageLoader()
{
	if (m_png != nil)
		png_destroy_read_struct(&m_png, &m_info, &m_end_info);
	if (m_color_xform != nil)
		OXTscreen -> destroycolortransform(m_color_xform);
}

bool OXTPNGImageLoader::LoadHeader(uint32_t &r_width, uint32_t &r_height, uint32_t &r_xhot, uint32_t &r_yhot, OXTStringRef &r_name, uint32_t &r_frame_count, OXTImageMetadata &r_metadata)
{
	// OXT-Beyond: a fault jumps back to the setjmp below, and only what is
	// volatile is sure to be as it was then.
	volatile bool t_success = true;
	
	t_success = nil != (m_png = png_create_read_struct_2(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL, nullptr, png_mallocFunc, png_freeFunc));

	if (t_success)
		t_success = nil != (m_info = png_create_info_struct(m_png));

	if (t_success)
		t_success = nil != (m_end_info = png_create_info_struct(m_png));

	if (t_success)
	{
		if (setjmp(png_jmpbuf(m_png)))
		{
			t_success = false;
		}
	}

	if (t_success)
	{
		png_set_read_fn(m_png, GetStream(), stream_read);
		png_read_info(m_png, m_info);
	}

	png_uint_32 t_width, t_height;
	int t_interlace_method, t_compression_method, t_filter_method;

	if (t_success)
	{
		png_get_IHDR(m_png, m_info, &t_width, &t_height,
			&m_bit_depth, &m_color_type,
			&t_interlace_method, &t_compression_method, &t_filter_method);
	}
    
    // MERG-2014-09-12: [[ ImageMetadata ]] load image metatadata
    if (t_success)
    {
        uint32_t t_X;
        uint32_t t_Y;
        int t_units;
        
        if (png_get_pHYs(m_png, m_info, &t_X, &t_Y, &t_units) && t_units != PNG_RESOLUTION_UNKNOWN)
        {
            OXTImageMetadata t_metadata;
            OXTMemoryClear(&t_metadata, sizeof(t_metadata));
            t_metadata.has_density = true;
            t_metadata.density = floor(t_X * 0.0254 + 0.5);
            
            r_metadata = t_metadata;
        }
        
    }

	if (t_success)
	{
		r_width = t_width;
		r_height = t_height;
		
		r_xhot = r_yhot = 0;
		r_name = OXTValueRetain(kOXTEmptyString);
		r_frame_count = 1;
	}

	return t_success;
}

bool OXTPNGImageLoader::LoadFrames(OXTBitmapFrame *&r_frames, uint32_t &r_count)
{
	bool t_success = true;
	
	// OXT-Beyond: a fault in the file jumps back to the setjmp below, and C++
	// does not promise what a local variable set after it holds by then. So
	// what must be freed is not kept in one: the frame is made where the
	// caller keeps it, and the colour transform belongs to the loader.
	r_frames = nil;
	
	if (setjmp(png_jmpbuf(m_png)))
	{
		t_success = false;
	}

	int t_interlace_passes;

	uint32_t t_width, t_height;

	if (t_success)
		t_success = GetGeometry(t_width, t_height);
	
	if (t_success)
		t_success = OXTMemoryNew(r_frames);

	if (t_success)
		t_success = OXTImageBitmapCreate(t_width, t_height, r_frames->image);

	if (t_success)
	{
		bool t_need_alpha = false;

		t_interlace_passes = png_set_interlace_handling(m_png);

		if (m_color_type == PNG_COLOR_TYPE_PALETTE)
			png_set_palette_to_rgb(m_png);
		if (m_color_type == PNG_COLOR_TYPE_GRAY || m_color_type == PNG_COLOR_TYPE_GRAY_ALPHA)
			png_set_gray_to_rgb(m_png);

		if (png_get_valid(m_png, m_info, PNG_INFO_tRNS))
		{
			png_set_tRNS_to_alpha(m_png);
			t_need_alpha = true;
			/* OVERHAUL - REVISIT - assume image has transparent pixels if tRNS is present */
			r_frames->image->has_transparency = true;
		}

		if (m_color_type & PNG_COLOR_MASK_ALPHA)
		{
			/* OVERHAUL - REVISIT - assume image has alpha if color type allows it */
			r_frames->image->has_alpha = r_frames->image->has_transparency = true;
		}
		else if (!t_need_alpha)
			png_set_add_alpha(m_png, 0xFF, OXTPNG_FILLER_POSITION);

		if (m_bit_depth == 16)
			png_set_strip_16(m_png);

		OXTPNGSetNativePixelFormat(m_png);
	}

	// MW-2009-12-10: Support for color profiles
	// Try to get an embedded ICC profile...
	if (t_success && m_color_xform == nil && png_get_valid(m_png, m_info, PNG_INFO_iCCP))
	{
		png_charp t_ccp_name;
		png_bytep t_ccp_profile;
		int t_ccp_compression_type;
		png_uint_32 t_ccp_profile_length;
		png_get_iCCP(m_png, m_info, &t_ccp_name, &t_ccp_compression_type, &t_ccp_profile, &t_ccp_profile_length);
		
		OXTColorSpaceInfo t_csinfo;
		t_csinfo . type = kOXTColorSpaceEmbedded;
		t_csinfo . embedded . data = t_ccp_profile;
		t_csinfo . embedded . data_size = t_ccp_profile_length;
		m_color_xform = OXTscreen -> createcolortransform(t_csinfo);
	}

	// Next try an sRGB style profile...
	if (t_success && m_color_xform == nil && png_get_valid(m_png, m_info, PNG_INFO_sRGB))
	{
		int t_intent;
		png_get_sRGB(m_png, m_info, &t_intent);

		OXTColorSpaceInfo t_csinfo;
		t_csinfo . type = kOXTColorSpaceStandardRGB;
		t_csinfo . standard . intent = (OXTColorSpaceIntent)t_intent;
		m_color_xform = OXTscreen -> createcolortransform(t_csinfo);
	}

	// Finally try for cHRM + gAMA...
	if (t_success && m_color_xform == nil && png_get_valid(m_png, m_info, PNG_INFO_cHRM) &&
		png_get_valid(m_png, m_info, PNG_INFO_gAMA))
	{
		OXTColorSpaceInfo t_csinfo;
		t_csinfo . type = kOXTColorSpaceCalibratedRGB;
		png_get_cHRM(m_png, m_info,
			&t_csinfo . calibrated . white_x, &t_csinfo . calibrated . white_y,
			&t_csinfo . calibrated . red_x, &t_csinfo . calibrated . red_y,
			&t_csinfo . calibrated . green_x, &t_csinfo . calibrated . green_y,
			&t_csinfo . calibrated . blue_x, &t_csinfo . calibrated . blue_y);
		png_get_gAMA(m_png, m_info, &t_csinfo . calibrated . gamma);
		m_color_xform = OXTscreen -> createcolortransform(t_csinfo);
	}

	// Could not create any kind, so fallback to gamma transform.
	if (t_success && m_color_xform == nil)
	{
		double image_gamma;
		if (png_get_gAMA(m_png, m_info, &image_gamma))
			png_set_gamma(m_png, OXTInterfaceFormatSettings() . screen_gamma, image_gamma);
		else
			png_set_gamma(m_png, OXTInterfaceFormatSettings() . screen_gamma, 0.45);
	}

	if (t_success)
	{
		for (int t_pass = 0; t_pass < t_interlace_passes; t_pass++)
		{
			png_bytep t_data_ptr = (png_bytep)r_frames->image->data;
			for (uindex_t i = 0; i < t_height; i++)
			{
				png_read_row(m_png, t_data_ptr, nil);
				t_data_ptr += r_frames->image->stride;
			}
		}
	}

	if (t_success)
		png_read_end(m_png, m_end_info);

	// transform colours using extracted colour profile
	if (t_success && m_color_xform != nil)
		OXTImageBitmapApplyColorTransform(r_frames->image,  m_color_xform);

	if (t_success)
		r_count = 1;
	else
	{
		OXTImageFreeFrames(r_frames, 1);
		r_frames = nil;
	}

	return t_success;
}

bool OXTImageLoaderCreateForPNGStream(IO_handle p_stream, OXTImageLoader *&r_loader)
{
	OXTPNGImageLoader *t_loader;
	t_loader = new (nothrow) OXTPNGImageLoader(p_stream);
	
	if (t_loader == nil)
		return false;
	
	r_loader = t_loader;
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

// embed stream within wrapper struct containing byte count
// so we can update byte_count as we go
struct OXTPNGWriteContext
{
	IO_handle stream;
	uindex_t byte_count;
};

extern "C" void fakewrite(png_structp png_ptr, png_bytep data, png_size_t length)
{
	OXTPNGWriteContext *t_context = (OXTPNGWriteContext*)png_get_io_ptr(png_ptr);
	if (IO_write(data, sizeof(uint1), (uint4)length, t_context->stream) != IO_NORMAL)
		png_error(png_ptr, (char *)"pnglib write error");
	t_context->byte_count += (uindex_t)length;
}

// MERG-2014-07-16: [[ ImageMetadata ]] Parse the metadata array
static void parsemetadata(png_structp png_ptr, png_infop info_ptr, OXTImageMetadata *p_metadata)
{
    if (p_metadata == nil)
        return;
    
    if (p_metadata -> has_density)
    {
        real64_t t_ppi = p_metadata -> density;
        if (t_ppi > 0)
        {
            // Convert to pixels per metre from pixels per inch
            png_set_pHYs(png_ptr, info_ptr, t_ppi / 0.0254, t_ppi / 0.0254, PNG_RESOLUTION_METER);
        }
    }
}

bool OXTImageEncodePNG(OXTImageIndexedBitmap *p_indexed, OXTImageMetadata *p_metadata, IO_handle p_stream, uindex_t &r_bytes_written)
{
	volatile bool t_success = true;

	OXTPNGWriteContext t_context;
	t_context.stream = p_stream;
	t_context.byte_count = 0;

	png_structp t_png_ptr = nil;
	png_infop t_info_ptr = nil;
	png_color *t_new_palette = nil;
	png_byte *t_new_transparency = nil;

	/*init png stuff*/
	if (t_success)
	{
		t_success = nil != (t_png_ptr = png_create_write_struct_2(PNG_LIBPNG_VER_STRING,
			(png_voidp)NULL, (png_error_ptr)NULL,
			(png_error_ptr)NULL, nullptr, png_mallocFunc, png_freeFunc));
	}

	if (t_success)
		t_success = nil != (t_info_ptr = png_create_info_struct(t_png_ptr));

	// OXT-Beyond: the palette and its transparency are made before the setjmp,
	// as a local variable set after it may have lost its value when a fault
	// jumps back, and with it the memory to free.
	if (t_success)
		t_success = OXTMemoryNewArray(p_indexed->palette_size, t_new_palette);

	/*create palette for 8 bit*/
	if (t_success)
	{
		for (uindex_t i = 0; i < p_indexed->palette_size ; i++)
		{
			t_new_palette[i].red   = p_indexed->palette[i].red >> 8;
			t_new_palette[i].green = p_indexed->palette[i].green >> 8;
			t_new_palette[i].blue  = p_indexed->palette[i].blue >> 8;
		}
	}

	if (t_success && OXTImageIndexedBitmapHasTransparency(p_indexed))
	{
		t_success = OXTMemoryAllocate(p_indexed->palette_size, t_new_transparency);
		if (t_success)
		{
			memset(t_new_transparency, 0xFF, p_indexed->palette_size);
			t_new_transparency[p_indexed->transparent_index] = 0x00;
		}
	}

	png_color *volatile t_png_palette = t_new_palette;
	png_byte *volatile t_png_transparency = t_new_transparency;

	/*in case of png error*/
	if (t_success)
	{
		if (setjmp(png_jmpbuf(t_png_ptr)))
			t_success = false;
	}

	if (t_success)
		png_set_write_fn(t_png_ptr,(png_voidp)&t_context,fakewrite,fakeflush);

	if (t_success)
	{
		png_set_IHDR(t_png_ptr, t_info_ptr, p_indexed->width, p_indexed->height, 8,
					 PNG_COLOR_TYPE_PALETTE, PNG_INTERLACE_NONE,
					 PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
		png_set_gAMA(t_png_ptr, t_info_ptr, 1/OXTInterfaceFormatSettings() . screen_gamma);
	}

    // MERG-2014-07-16: [[ ImageMetadata ]] Parse the metadata array
    if (t_success)
        parsemetadata(t_png_ptr, t_info_ptr, p_metadata);
    
	if (t_success)
		png_set_PLTE(t_png_ptr, t_info_ptr, t_png_palette, p_indexed->palette_size);

	if (t_success && t_png_transparency != nil)
		png_set_tRNS(t_png_ptr, t_info_ptr, t_png_transparency, p_indexed->palette_size, NULL);

	if (t_success)
		png_write_info(t_png_ptr, t_info_ptr);

	if (t_success)
	{
		png_bytep t_data_ptr = (png_bytep)p_indexed->data;
		uindex_t t_stride = p_indexed->stride;
		for (uindex_t i = 0; i < p_indexed->height; i++)
		{
			png_write_row(t_png_ptr, t_data_ptr);
			t_data_ptr += t_stride;
		}
	}

	if (t_success)
		png_write_end(t_png_ptr, t_info_ptr);

	if (t_png_ptr != nil)
		png_destroy_write_struct(&t_png_ptr, &t_info_ptr);
	if (t_png_palette != nil)
		OXTMemoryDeleteArray(t_png_palette);
	if (t_png_transparency != nil)
		OXTMemoryDeallocate(t_png_transparency);

	if (t_success)
		r_bytes_written = t_context.byte_count;

	return t_success;
}

bool OXTImageEncodePNG(OXTImageBitmap *p_bitmap, OXTImageMetadata *p_metadata, IO_handle p_stream, uindex_t &r_bytes_written)
{
	bool t_success = true;

	OXTPNGWriteContext t_context;
	t_context.stream = p_stream;
	t_context.byte_count = 0;

	png_structp t_png_ptr = nil;
	png_infop t_info_ptr = nil;

	OXTImageIndexedBitmap *t_indexed = nil;
	if (OXTImageConvertBitmapToIndexed(p_bitmap, false, t_indexed))
	{
		t_success = OXTImageEncodePNG(t_indexed, p_metadata, p_stream, r_bytes_written);
		OXTImageFreeIndexedBitmap(t_indexed);
		return t_success;
	}

	/*init png stuff*/
	if (t_success)
	{
		t_success = nil != (t_png_ptr = png_create_write_struct_2(PNG_LIBPNG_VER_STRING,
			(png_voidp)NULL, (png_error_ptr)NULL,
			(png_error_ptr)NULL, nullptr, png_mallocFunc, png_freeFunc));
	}

	if (t_success)
		t_success = nil != (t_info_ptr = png_create_info_struct(t_png_ptr));

	/*in case of png error*/
	if (t_success)
	{
		if (setjmp(png_jmpbuf(t_png_ptr)))
			t_success = false;
	}

	if (t_success)
		png_set_write_fn(t_png_ptr,(png_voidp)&t_context,fakewrite,fakeflush);

	bool t_fully_opaque = true;
	if (t_success)
	{
		t_fully_opaque = !OXTImageBitmapHasTransparency(p_bitmap);

		png_set_IHDR(t_png_ptr, t_info_ptr, p_bitmap->width, p_bitmap->height, 8,
			t_fully_opaque ? PNG_COLOR_TYPE_RGB : PNG_COLOR_TYPE_RGB_ALPHA, PNG_INTERLACE_NONE,
			PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
		png_set_gAMA(t_png_ptr, t_info_ptr, 1/OXTInterfaceFormatSettings() . screen_gamma);
	}
    
    // MERG-2014-07-16: [[ ImageMetadata ]] Parse the metadata array
    if (t_success)
        parsemetadata(t_png_ptr, t_info_ptr, p_metadata);

	if (t_success)
	{
		png_write_info(t_png_ptr, t_info_ptr);

		if (t_fully_opaque)
			png_set_filler(t_png_ptr, 0, OXTPNG_FILLER_POSITION);
		
		OXTPNGSetNativePixelFormat(t_png_ptr);
	}

	if (t_success)
	{
		png_bytep t_data_ptr = (png_bytep)p_bitmap->data;
		uindex_t t_stride = p_bitmap->stride;
		for (uindex_t i = 0; i < p_bitmap->height; i++)
		{
			png_write_row(t_png_ptr, t_data_ptr);
			t_data_ptr += t_stride;
		}
	}

	if (t_success)
		png_write_end(t_png_ptr, t_info_ptr);

	if (t_png_ptr != nil)
		png_destroy_write_struct(&t_png_ptr, &t_info_ptr);

	if (t_success)
		r_bytes_written = t_context.byte_count;

	return t_success;
}

////////////////////////////////////////////////////////////////////////////////
