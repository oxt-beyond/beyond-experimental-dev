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
#include "button.h"
#include "stack.h"

#include "context.h"

#include "imageloader.h"
#include "graphics_util.h"

#include "gif_lib.h"

////////////////////////////////////////////////////////////////////////////////

static uint32_t gif_color_to_pixel(GifColorType& p_color)
{
	return OXTGPixelPackNative(p_color.Red, p_color.Green, p_color.Blue, 255);
}

// OXT-Beyond: the part of a frame's rectangle that is on the canvas (the
//   GIF's logical screen); empty when none of it is. A frame that reaches
//   past the canvas used to be dropped whole (drawn not at all, and its
//   disposal skipped); browsers draw what is on the canvas, and so do we now.
static OXTRectangle gif_clip_to_canvas(const OXTRectangle &p_region, int32_t p_width, int32_t p_height)
{
	int32_t t_left, t_top, t_right, t_bottom;
	t_left = OXTMax((int32_t)p_region.x, 0);
	t_top = OXTMax((int32_t)p_region.y, 0);
	t_right = OXTMin((int32_t)p_region.x + (int32_t)p_region.width, p_width);
	t_bottom = OXTMin((int32_t)p_region.y + (int32_t)p_region.height, p_height);
	if (t_right <= t_left || t_bottom <= t_top)
		return kOXTEmptyRectangle;
	return OXTRectangleMake(t_left, t_top, t_right - t_left, t_bottom - t_top);
}

// Draw a frame's pixels onto the canvas. p_left, p_top, p_width and p_height
//   are the frame's own rectangle (its raster's size); only the part that is
//   on the canvas is drawn.
//
// OXT-Beyond: a pixel of the frame's transparent colour leaves the canvas
//   as it is, whatever the previous frame's disposal was, as the GIF
//   specification says and every browser does. It used to do so only after
//   a "do not dispose" frame: after any other (no disposal given, which most
//   GIF makers write, restore to background, restore to previous) the
//   transparent pixels punched clear holes into what the earlier frames had
//   left, so optimised GIFs (each frame only the pixels that change) flashed
//   or showed holes.
static void gif_draw_image_into_canvas(OXTImageBitmap *p_canvas, GifByteType *p_raster, int32_t p_left, int32_t p_top, int32_t p_width, int32_t p_height, ColorMapObject *p_colors, int32_t p_transparency)
{
	if (p_raster == nil || p_colors == nil)
		return;

	OXTRectangle t_clip;
	t_clip = gif_clip_to_canvas(OXTRectangleMake(p_left, p_top, p_width, p_height), p_canvas -> width, p_canvas -> height);
	if (t_clip.width == 0 || t_clip.height == 0)
		return;

	// Compute the dst and src ptrs.
	uint32_t *t_dst_ptr;
	uint8_t *t_src_ptr;
	t_dst_ptr = (uint32_t *)p_canvas -> data + t_clip.y * (p_canvas -> stride / 4) + t_clip.x;
	t_src_ptr = (uint8_t *)p_raster + (t_clip.y - p_top) * p_width + (t_clip.x - p_left);
	for(int32_t y = 0; y < t_clip.height; y++)
	{
		for(int32_t x = 0; x < t_clip.width; x++)
		{
			uint8_t t_color;
			t_color = t_src_ptr[x];

			if (t_color == p_transparency)
				continue;
				
			uint32_t t_pixel;
			if (t_color < p_colors -> ColorCount)
				t_pixel = gif_color_to_pixel(p_colors -> Colors[t_color]);
			else
				t_pixel = 0;

			t_dst_ptr[x] = t_pixel;
		}

		t_dst_ptr += p_canvas -> stride / 4;
		t_src_ptr += p_width;
	}
}

void gif_fill_image_region(OXTImageBitmap *p_bitmap, OXTRectangle &p_region, uindex_t p_pixel)
{
	int32_t t_left, t_top, t_right, t_bottom;
	t_left = p_region.x;
	t_top = p_region.y;
	t_right = t_left + p_region.width;
	t_bottom = t_top + p_region.height;

	if (t_left < 0 || t_top < 0 || (uint32_t)t_right > p_bitmap -> width || (uint32_t)t_bottom > p_bitmap -> height)
		return;

	uint8_t *t_dst_ptr = (uint8_t*)p_bitmap->data + t_top * p_bitmap->stride + t_left * sizeof(uint32_t);
	for (int32_t y = t_top; y < t_bottom; y++)
{
		uint32_t *t_dst_row = (uint32_t*)t_dst_ptr;
		for (int32_t x = t_left; x < t_right; x++)
			*t_dst_row++ = p_pixel;
		t_dst_ptr += p_bitmap->stride;
	}
	}

static void gif_paste_image(OXTImageBitmap *p_dst, OXTImageBitmap *p_src, int32_t p_x_offset, int32_t p_y_offset)
{
	if (p_x_offset < 0 || p_y_offset < 0 ||
		p_x_offset + p_src->width > p_dst->width ||
		p_y_offset + p_src->height > p_dst->height)
		// OXT-Beyond: the height against the height. It compared the width
		//   with the canvas's width, so a "restore to previous" frame low on
		//   a wide canvas was not restored, and one on a tall, narrow canvas
		//   could be pasted past the canvas's last row.
		return;

	uint8_t *t_src_ptr = (uint8_t*)p_src->data;
	uint8_t *t_dst_ptr = (uint8_t*)p_dst->data + p_y_offset * p_dst->stride + p_x_offset * sizeof(uint32_t);
	uindex_t t_row_bytes = p_src->width * sizeof(uint32_t);
	for(uint32_t y = 0; y < p_src->height; y++)
	{
		OXTMemoryCopy(t_dst_ptr, t_src_ptr, t_row_bytes);
		t_src_ptr += p_src->stride;
		t_dst_ptr += p_dst->stride;
	}
		}

////////////////////////////////////////////////////////////////////////////////

int gif_readFunc(GifFileType *p_gif, GifByteType *p_buffer, int p_byte_count)
{
	IO_handle t_stream = (IO_handle)p_gif->UserData;
	// OXT-Beyond: say how many bytes were read. This said all of them, read
	//   or not, so at the end of a GIF cut short giflib went on with what
	//   its buffers held before: a length read again made it read the same
	//   blocks of nothing for ever (the engine hung), and stray bytes taken
	//   for a picture's description or an extension crashed it. giflib now
	//   sees the end and stops with an error, and the picture is not read,
	//   as a GIF cut short was not before when the stray bytes made no sense
	//   to it.
	if (p_byte_count <= 0)
		return 0;
	uint32_t t_bytes_read = 0;
	if (OXTS_readall(p_buffer, p_byte_count, t_stream, t_bytes_read) == IO_ERROR)
		return 0;
	return t_bytes_read;
}

////////////////////////////////////////////////////////////////////////////////

// giflib gives this for why it could not read a picture. Where that is memory, and the script gets no picture
// for it, it is told so. (Always false)
static bool gif_failed(int p_error)
{
	if (p_error == D_GIF_ERR_NOT_ENOUGH_MEM)
		OXTErrorThrowOutOfMemory();
	return false;
}

class OXTGIFImageLoader : public OXTImageLoader
{
public:
	OXTGIFImageLoader(IO_handle p_stream);
	virtual ~OXTGIFImageLoader();
	
	virtual OXTImageLoaderFormat GetFormat() { return kOXTImageFormatGIF; }
	
	virtual bool GetFrameCount(uint32_t &r_count);
	
protected:
	virtual bool LoadHeader(uint32_t &r_width, uint32_t &r_height, uint32_t &r_xhot, uint32_t &r_yhot, OXTStringRef &r_name, uint32_t &r_frame_count, OXTImageMetadata &r_metadata);
	virtual bool LoadFrames(OXTBitmapFrame *&r_frames, uint32_t &r_count);
	
private:
	GifFileType *m_gif;
	int m_error;
};

OXTGIFImageLoader::OXTGIFImageLoader(IO_handle p_stream) : OXTImageLoader(p_stream)
{
	m_gif = nil;
	m_error = 0;
}

OXTGIFImageLoader::~OXTGIFImageLoader()
{
	if (m_gif != nil)
	{
		int t_error_code;
		DGifCloseFile(m_gif, &t_error_code);
		m_gif = nil;
	}
}

// IM-2014-08-25: [[ Bug 13273 ]] We don't have the frame count until the image is fully
// loaded, so override this method to call EnsureFrames() to force frame loading.
bool OXTGIFImageLoader::GetFrameCount(uint32_t &r_count)
{
	if (!EnsureFrames())
		return false;
	
	return OXTImageLoader::GetFrameCount(r_count);
}

bool OXTGIFImageLoader::LoadHeader(uint32_t &r_width, uint32_t &r_height, uint32_t &r_xhot, uint32_t &r_yhot, OXTStringRef &r_name, uint32_t &r_frame_count, OXTImageMetadata &r_metadata)
{
	bool t_success;
	t_success = true;
	
	if (t_success)
		t_success = nil != (m_gif = DGifOpen(GetStream(), gif_readFunc, &m_error)) || gif_failed(m_error);
	
	if (t_success)
	{
		r_width = m_gif->SWidth;
		r_height = m_gif->SHeight;
		
		r_xhot = r_yhot = 0;
		r_name = OXTValueRetain(kOXTEmptyString);
		r_frame_count = m_gif->ImageCount;
	}
	
	return t_success;
}

bool OXTGIFImageLoader::LoadFrames(OXTBitmapFrame *&r_frames, uint32_t &r_count)
{
	bool t_success;
	
	OXTImageBitmap *t_canvas;
	t_canvas = nil;
	
	// restoration info
	OXTImageBitmap *t_restore_image = nil;
	int t_disposal_mode = DISPOSAL_UNSPECIFIED;
	OXTRectangle t_disposal_region = kOXTEmptyRectangle;

	// The list of frames.
	OXTBitmapFrame *t_frames = nil;

	t_success = GIF_OK == DGifSlurp(m_gif);
	
	// (Without memory for the pixels of an image giflib does not say what it was)
	if (!t_success)
	{
		bool t_is_image = m_gif->Image.Width > 0 && m_gif->Image.Height > 0;
		gif_failed(m_gif->Error == 0 && t_is_image ? D_GIF_ERR_NOT_ENOUGH_MEM : m_gif->Error);
	}

	// Fetch the width and height of the virtual canvas.
	int32_t t_width, t_height;

	if (t_success)
	{
		t_width = m_gif -> SWidth;
		t_height = m_gif -> SHeight;

		// create the canvas image
		t_success = OXTImageBitmapCreate(t_width, t_height, t_canvas);
		
		// OXT-Beyond: start from a clear canvas. OXTImageBitmapCreate leaves
		//   the pixels as the allocator gave them; a transparent pixel of
		//   the first frame (which now leaves the canvas as it is), and any
		//   part of the canvas the first frame does not cover, would show
		//   them.
		if (t_success)
			OXTImageBitmapClear(t_canvas);
	}

	// The current frame count. The number of frames is the same as the
	// number of images in the GIF.
	uint32_t t_frame_count;
	t_frame_count = 0;
	
	// Loop through all the images, making frames as we go.
	for(int i = 0; t_success && i < m_gif -> ImageCount; i++)
	{
		// Process the disposal.
		switch (t_disposal_mode)
		{
		case DISPOSE_BACKGROUND:
			gif_fill_image_region(t_canvas, t_disposal_region, 0);
			break;

		case DISPOSE_PREVIOUS:
			if (t_restore_image != nil)
				gif_paste_image(t_canvas, t_restore_image, t_disposal_region.x, t_disposal_region.y);
			break;

		// "Do not dispose" and no disposal given leave the canvas as it is
		//   for the next frame to draw over.
		default:
			break;
		}

		// Fetch the image information.
		GraphicsControlBlock t_image_gcb;
		OXTRectangle t_image_region;
		ColorMapObject *t_image_colors = nil;
		int32_t t_image_transparency;
		int32_t t_image_delay;
		int32_t t_image_disposal;
		GifByteType *t_image_raster;

		// First the information from the image description.
		t_image_region.x = m_gif -> SavedImages[i] . ImageDesc . Left;
		t_image_region.y = m_gif -> SavedImages[i] . ImageDesc . Top;
		t_image_region.width = m_gif -> SavedImages[i] . ImageDesc . Width;
		t_image_region.height = m_gif -> SavedImages[i] . ImageDesc . Height;
		t_image_colors = m_gif -> SavedImages[i] . ImageDesc . ColorMap;
		t_image_raster = m_gif -> SavedImages[i] . RasterBits;
		if (t_image_colors == nil)
			t_image_colors = m_gif -> SColorMap;
		
		// OXT-Beyond: what of the frame is on the canvas: what its disposal
		//   clears or restores, and what restore-to-previous keeps a copy of
		//   (OXTImageCopyBitmapRegion reads past the canvas for a rectangle
		//   that is not inside it).
		OXTRectangle t_canvas_region;
		t_canvas_region = gif_clip_to_canvas(t_image_region, t_width, t_height);
		
		// Then the information from the GCB.
		if (GIF_OK == DGifSavedExtensionToGCB(m_gif, i, &t_image_gcb))
		{
			t_image_transparency = t_image_gcb . TransparentColor;
			t_image_delay = t_image_gcb . DelayTime;
			t_image_disposal = t_image_gcb . DisposalMode;
		}
		else
		{
			t_image_transparency = -1;
			t_image_delay = 0;
			t_image_disposal = DISPOSAL_UNSPECIFIED;
			}
			
		// If disposal is 'previous' then cache the portion of the canvas we are
		// about to affect.
		if (t_image_disposal == DISPOSE_PREVIOUS)
		{
			if (t_restore_image != nil)
			{
				if (t_disposal_mode != DISPOSE_PREVIOUS ||
					!OXTU_equal_rect(t_disposal_region, t_canvas_region))
				{
					OXTImageFreeBitmap(t_restore_image);
					t_restore_image = nil;
				}
			}
			if (t_restore_image == nil && t_canvas_region.width != 0 && t_canvas_region.height != 0)
				t_success = OXTImageCopyBitmapRegion(t_canvas, t_canvas_region, t_restore_image);
		}
		
		if (t_success)
		{
			// Render the image into the canvas.
			gif_draw_image_into_canvas(t_canvas, t_image_raster,
				t_image_region.x, t_image_region.y, t_image_region.width, t_image_region.height,
				t_image_colors, t_image_transparency);
			
			// Generate our frame.
			t_success = OXTMemoryResizeArray(t_frame_count + 1, t_frames, t_frame_count);
		}

		OXTImageBitmap *t_frame_bitmap = nil;
		if (t_success)
			t_success = OXTImageCopyBitmap(t_canvas, t_frame_bitmap);
			
		if (t_success)
		{
			OXTImageBitmapCheckTransparency(t_frame_bitmap);
			t_frames[t_frame_count - 1].image = t_frame_bitmap;
			t_frames[t_frame_count - 1].duration = t_image_delay * 10; // convert 1/100 seconds to milliseconds
			t_frames[t_frame_count - 1].x_scale = t_frames[t_frame_count - 1].y_scale = 1.0;
		}

		t_disposal_region = t_canvas_region;
		t_disposal_mode = t_image_disposal;
	}
	
	OXTImageFreeBitmap(t_canvas);
	OXTImageFreeBitmap(t_restore_image);
	
	if (t_success)
	{
		r_frames = t_frames;
		r_count = t_frame_count;
	}
	else
		OXTImageFreeFrames(t_frames, t_frame_count);

	return t_success;
}

bool OXTImageLoaderCreateForGIFStream(IO_handle p_stream, OXTImageLoader *&r_loader)
{
	OXTGIFImageLoader *t_loader;
	t_loader = new (nothrow) OXTGIFImageLoader(p_stream);
	
	if (t_loader == nil)
		return false;
	
	r_loader = t_loader;
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

struct OXTGIFWriteContext
{
	IO_handle stream;
	uindex_t byte_count;
	bool failed;
};

int gif_writeFunc(GifFileType *p_gif, const GifByteType *p_buffer, int p_byte_count)
{
	OXTGIFWriteContext *t_context = (OXTGIFWriteContext*)p_gif->UserData;
	uindex_t t_byte_count = p_byte_count;
	// (giflib fails when fewer bytes than it gave are written)
	if (OXTS_write(p_buffer, sizeof(GifByteType), t_byte_count, t_context->stream) != IO_NORMAL)
	{
		t_context->failed = true;
		return 0;
	}
	t_context->byte_count += t_byte_count;
	return t_byte_count;
}

// When giflib can't begin a picture, either the file could not be written or there was no memory,
// which the script is told. (Always false. giflib's own numbers for why it can't write are others
// with each of its versions)
static bool gif_not_begun(const OXTGIFWriteContext& p_context)
{
	if (!p_context.failed)
		OXTErrorThrowOutOfMemory();
	return false;
}

bool OXTImageEncodeGIF(OXTImageIndexedBitmap *p_indexed, IO_handle p_stream, uindex_t &r_bytes_written)
{
	bool t_success = true;

	int32_t t_transparent = -1;
	uindex_t t_palette_size;
	uindex_t t_depth;


	t_depth = GifBitSize(p_indexed->palette_size);
	// GIF requires palette size to be 2^depth
	t_palette_size = 1 << t_depth;

	int t_err = 0;
	GifFileType *t_gif = nil;
	ColorMapObject *t_colormap = nil;
	
	OXTGIFWriteContext t_context;
	t_context.stream = p_stream;
	t_context.byte_count = 0;
	t_context.failed = false;

	t_success = nil != (t_gif = EGifOpen(&t_context, gif_writeFunc, &t_err)) || gif_not_begun(t_context);

	if (t_success)
		t_success = nil != (t_colormap = GifMakeMapObject(t_palette_size, nil)) || gif_not_begun(t_context);

	if (t_success)
	{
		for (uindex_t i = 0; i < p_indexed->palette_size; i++)
		{
			t_colormap->Colors[i].Red = p_indexed->palette[i].red;
			t_colormap->Colors[i].Green = p_indexed->palette[i].green;
			t_colormap->Colors[i].Blue = p_indexed->palette[i].blue;
		}
		for (uindex_t i = p_indexed->palette_size; i < t_palette_size; i++)
		{
			t_colormap->Colors[i].Red =
				t_colormap->Colors[i].Green =
				t_colormap->Colors[i].Blue = 0;
		}

		if (OXTImageIndexedBitmapHasTransparency(p_indexed))
		{
			t_transparent = p_indexed->transparent_index;
			t_colormap->Colors[t_transparent].Red =
				t_colormap->Colors[t_transparent].Green = 
				t_colormap->Colors[t_transparent].Blue = 0xFF;
		}

		t_success = GIF_OK == EGifPutScreenDesc(t_gif, p_indexed->width, p_indexed->height, t_depth, 0, t_colormap) || gif_not_begun(t_context);
	}

	if (t_success)
	{
		if (t_transparent != -1)
		{
			GraphicsControlBlock t_gcb;
			OXTMemoryClear(&t_gcb, sizeof(t_gcb));
			t_gcb.TransparentColor = t_transparent;

			GifByteType t_extension[4];

			uindex_t t_extension_size;
			t_extension_size = (uindex_t)EGifGCBToExtension(&t_gcb, t_extension);

			// Should always be 4 bytes
			OXTAssert(t_extension_size == sizeof(t_extension));

			t_success = GIF_OK == EGifPutExtension(t_gif, GRAPHICS_EXT_FUNC_CODE, sizeof(t_extension), t_extension);
		}
	}

	if (t_success)
		t_success = GIF_OK == EGifPutImageDesc(t_gif, 0, 0, p_indexed->width, p_indexed->height, false, nil);

	for (uindex_t y = 0; t_success && y < p_indexed->height; y++)
		t_success = GIF_OK == EGifPutLine(t_gif, (uint8_t*)p_indexed->data + y * p_indexed->stride, p_indexed->width);

	int t_error_code;
	if (GIF_ERROR == EGifCloseFile(t_gif, &t_error_code))
		t_success = false;

	GifFreeMapObject(t_colormap);

	if (t_success)
		r_bytes_written = t_context.byte_count;

	return t_success;
}

bool OXTImageEncodeGIF(OXTImageBitmap *p_image, IO_handle p_stream, bool p_dither, uindex_t &r_bytes_written)
{
	bool t_success = true;

	OXTImageIndexedBitmap *t_indexed = nil;

	if (!OXTImageForceBitmapToIndexed(p_image, p_dither, t_indexed))
		return false;

	t_success = OXTImageEncodeGIF(t_indexed, p_stream, r_bytes_written);

	OXTImageFreeIndexedBitmap(t_indexed);

	return t_success;
}

////////////////////////////////////////////////////////////////////////////////
