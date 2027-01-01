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

#include "image.h"
#include "image_rep.h"

#include "graphics_util.h"

////////////////////////////////////////////////////////////////////////////////

OXTImageRep::OXTImageRep()
{
	m_reference_count = 0;
    
    OXTMemoryClear(&m_metadata, sizeof(m_metadata));
}

OXTImageRep::~OXTImageRep()
{
}

OXTImageRep *OXTImageRep::Retain()
{
    m_reference_count += 1;
	return this;
}

void OXTImageRep::Release()
{
    m_reference_count -= 1;
    if (m_reference_count == 0)
        delete this;
}

bool OXTImageRep::IsLocked() const
{
    return false;
}

////////////////////////////////////////////////////////////////////////////////

#ifdef _MOBILE
#define DEFAULT_IMAGE_REP_CACHE_SIZE (1024 * 1024 * 64)
#else
#define DEFAULT_IMAGE_REP_CACHE_SIZE (1024 * 1024 * 256)
#endif

// IM-2014-11-25: [[ ImageRep ]] Rework loadable image rep to allow frame duration info to
//     be retained separately from frames.

OXTLoadableImageRep::OXTLoadableImageRep()
{
	m_lock_count = 0;
	m_have_header = false;
	m_have_frame_durations = false;

	m_frame_durations = nil;
	
	m_frames = nil;
	m_bitmap_frames = nil;
	m_frame_count = 0;

	m_frames_premultiplied = false;
}

OXTLoadableImageRep::~OXTLoadableImageRep()
{
	ReleaseFrames();

	// (ReleaseFrames leaves these where there are no others: when only the
	// durations of the frames were asked for)
	OXTImageFreeFrames(m_bitmap_frames, m_frame_count);

	OXTMemoryDeleteArray(m_frame_durations);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTLoadableImageRep::EnsureHeader()
{
	if (!m_have_header)
	{
		if (!m_have_header)
			m_have_header = LoadHeader(m_width, m_height, m_frame_count);
	}
	
	return m_have_header;
}

bool OXTLoadableImageRep::EnsureFrameDurations()
{
	if (!EnsureHeader())
		return false;
	
	if (m_have_frame_durations)
		return true;
	
	if (m_frame_count == 1)
	{
		m_have_frame_durations = true;
		return true;
	}
	
	uint32_t *t_frame_durations;
	t_frame_durations = nil;
	
	bool t_success;
	t_success = true;
	
	if (t_success)
		t_success = EnsureFrames();
	
	if (t_success && m_have_frame_durations)
		return true;
	
	if (t_success)
		t_success = m_bitmap_frames != nil;
	
	if (t_success)
		t_success = OXTMemoryNewArray(m_frame_count, t_frame_durations);
	
	if (t_success)
	{
		for (uint32_t i = 0; i < m_frame_count; i++)
			t_frame_durations[i] = m_bitmap_frames[i].duration;
		
		m_frame_durations = t_frame_durations;
		m_have_frame_durations = true;
	}
	
	return m_have_frame_durations;
}

bool OXTLoadableImageRep::ConvertToOXTGFrames(OXTBitmapFrame *&x_frames, uint32_t p_frame_count, bool p_premultiplied)
{
	bool t_success;
	t_success = true;
	
	OXTGImageFrame *t_frames;
	t_frames = nil;
	
	uint32_t *t_frame_durations;
	t_frame_durations = nil;
	
	if (t_success)
		t_success = OXTMemoryNewArray(p_frame_count, t_frames);
	
	if (t_success && !m_have_frame_durations && p_frame_count > 1)
		t_success = OXTMemoryNewArray(p_frame_count, t_frame_durations);
	
	for (uint32_t i = 0; t_success && i < p_frame_count; i++)
	{
		// IM-2014-05-14: [[ ImageRepUpdate ]] Fix density & duration not being copied from the bitmap frames
		t_frames[i].x_scale = x_frames[i].x_scale;
		t_frames[i].y_scale = x_frames[i].y_scale;
		if (t_frame_durations != nil)
			t_frame_durations[i] = x_frames[i].duration;
		
		t_success = OXTImageBitmapCopyAsOXTGImageAndRelease(x_frames[i].image, p_premultiplied, t_frames[i].image);
	}
	
	if (t_success)
	{
		OXTImageFreeFrames(x_frames, p_frame_count);
		x_frames = nil;

		m_frames = t_frames;
		
		if (!m_have_frame_durations)
		{
			m_frame_durations = t_frame_durations;
			m_have_frame_durations = true;
		}
		
		s_cache_size += GetFrameByteCount();
		
		if (s_cache_size > s_cache_limit)
		{
			// keep new frames in the cache while flushing
			m_lock_count++;
			FlushCacheToLimit();
			m_lock_count--;
		}
	}
	else
	{
		OXTGImageFramesFree(t_frames, p_frame_count);
		OXTMemoryDeleteArray(t_frame_durations);
	}
	
	return t_success;
}

bool OXTLoadableImageRep::EnsureFrames()
{
	if (m_frames != nil || m_bitmap_frames != nil)
		return true;
	
	if (!EnsureHeader())
		return false;
	
	bool t_success;
	
	OXTBitmapFrame *t_frames;
	t_frames = nil;
	
	uint32_t t_frame_count;
	t_frame_count = 0;
	
	bool t_premultiplied;
	
	t_success = LoadImageFrames(t_frames, t_frame_count, t_premultiplied);
	
	// (A file can have got another picture since its header was read. Then the
	// durations are those of other frames)
	if (t_success && t_frame_count != m_frame_count)
	{
		OXTMemoryDeleteArray(m_frame_durations);
		m_frame_durations = nil;
		m_have_frame_durations = false;
	}

	if (t_success)
	{
		if (t_premultiplied)
		{
			t_success = ConvertToOXTGFrames(t_frames, t_frame_count, t_premultiplied);
			if (!t_success)
				OXTImageFreeFrames(t_frames, t_frame_count);
		}
		else
		{
			m_bitmap_frames = t_frames;
			t_frames = nil;
		}
	}
	
	if (t_success)
	{
		m_frame_count = t_frame_count;
		m_frames_premultiplied = t_premultiplied;
	}
	
	return t_success;
}

bool OXTLoadableImageRep::EnsureImageFrames()
{
	// IM-2013-11-05: [[ RefactorGraphics ]] Rework to allow LoadImageFrames to return either
	// premultiplied or non-premultiplied bitmaps
	if (m_frames != nil)
		return true;
	
	if (!EnsureFrames())
		return false;
	
	if (m_frames != nil)
		return true;
	
	if (ConvertToOXTGFrames(m_bitmap_frames, m_frame_count, m_frames_premultiplied))
		return true;
	
	// (The frames before the one that failed have given their pixels away. All
	// of them are read again when they are asked for the next time)
	OXTImageFreeFrames(m_bitmap_frames, m_frame_count);
	m_bitmap_frames = nil;
	
	return false;
}

bool OXTImageBitmapCreateWithPixels(void *p_pixels, uint32_t p_stride, uint32_t p_width, uint32_t p_height, OXTImageBitmap *&r_bitmap)
{
	if (!OXTImageBitmapCreate(p_width, p_height, r_bitmap))
		return false;
	
	if (p_stride == r_bitmap->stride)
		OXTMemoryCopy(r_bitmap->data, p_pixels, p_stride * p_height);
	else
	{
		uint8_t *t_dst;
		uint8_t *t_src;
		t_dst = (uint8_t*)r_bitmap->data;
		t_src = (uint8_t*)p_pixels;
		
		for (uint32_t i = 0; i < p_height; i++)
		{
			OXTMemoryCopy(t_dst, t_src, p_width * sizeof(uint32_t));
			t_dst += r_bitmap->stride;
			t_src +=  p_stride;
		}
	}
	return true;
}

bool convert_to_mcbitmapframes(OXTGImageFrame *p_frames, uint32_t *p_frame_durations, uint32_t p_frame_count, OXTBitmapFrame *&r_frames)
{
	if (p_frames == nil)
		return false;
	
	bool t_success;
	
	OXTBitmapFrame *t_frames;
	t_frames = nil;
	
	t_success = OXTMemoryNewArray(p_frame_count, t_frames);
	
	for (uint32_t i = 0; t_success && i < p_frame_count; i++)
	{
		OXTGRaster t_raster;
		t_success = OXTGImageGetRaster(p_frames[i].image, t_raster);
		
		if (t_success)
			t_success = OXTImageBitmapCreateWithPixels(t_raster.pixels, t_raster.stride, t_raster.width, t_raster.height, t_frames[i].image);
		
		if (t_success)
		{
			t_frames[i].image->has_alpha = t_frames[i].image->has_transparency = t_raster.format == kOXTGRasterFormat_ARGB;

			if (t_frames[i].image->has_transparency)
				OXTImageBitmapUnpremultiply(t_frames[i].image);
			
			if (p_frame_durations != nil)
				t_frames[i].duration = p_frame_durations[i];
			else
				t_frames[i].duration = 0;
		}
	}
	
	if (t_success)
		r_frames = t_frames;
	else
		OXTImageFreeFrames(t_frames, p_frame_count);
	
	return t_success;
}

bool OXTLoadableImageRep::EnsureBitmapFrames()
{
	if (m_bitmap_frames != nil)
		return true;
	
	if (!EnsureFrames())
		return false;
	
	if (m_bitmap_frames != nil)
		return true;
	
	if (!m_frames_premultiplied)
	{
		OXTBitmapFrame *t_frames = nil;
		uindex_t t_frame_count = 0;
		bool t_premultiplied;

		// (Frames that are made from those of another picture bring these into
		// the cache, which may let go of the image frames here to make room)
		m_lock_count++;
		bool t_loaded = LoadImageFrames(t_frames, t_frame_count, t_premultiplied);
		m_lock_count--;

		if (!t_loaded)
			return false;

		if (IsLikeImageFrames(t_frames, t_frame_count))
		{
			m_bitmap_frames = t_frames;
			return true;
		}

		// The file has got another picture since the image frames were made
		// from it. Those are what is shown, and what the size and the number
		// of frames belong to: the bitmaps are made from them.
		OXTImageFreeFrames(t_frames, t_frame_count);
	}

	return convert_to_mcbitmapframes(m_frames, m_frame_durations, m_frame_count, m_bitmap_frames);
}

// Whether the bitmaps are as many as the image frames, and of their sizes
bool OXTLoadableImageRep::IsLikeImageFrames(const OXTBitmapFrame *p_frames, uindex_t p_frame_count) const
{
	if (p_frame_count != m_frame_count)
		return false;

	for (uindex_t i = 0; i < p_frame_count; i++)
	{
		if (p_frames[i].image->width != uindex_t(OXTGImageGetWidth(m_frames[i].image))
		    || p_frames[i].image->height != uindex_t(OXTGImageGetHeight(m_frames[i].image)))
			return false;
	}

	return true;
}

bool OXTLoadableImageRep::LockImageFrame(uindex_t p_frame, OXTGFloat p_density, OXTGImageFrame& r_frame)
{
	if (!EnsureImageFrames())
		return false;
	
	// frame index check (after the frames are there: a file can have got
	// another picture, of fewer frames, since its header was read)
	if (p_frame >= m_frame_count)
		return false;
    
	r_frame = m_frames[p_frame];
    OXTGImageRetain(r_frame . image);
    
	MoveRepToHead(this);
	
	return true;
}

void OXTLoadableImageRep::UnlockImageFrame(uindex_t p_index, OXTGImageFrame& p_frame)
{
    OXTGImageRelease(p_frame . image);
}

bool OXTLoadableImageRep::LockBitmap(uindex_t p_frame, OXTGFloat p_density, OXTImageBitmap *&r_bitmap)
{
	if (!EnsureBitmapFrames())
		return false;
	
	// frame index check (as in LockImageFrame)
	if (p_frame >= m_frame_count)
		return false;
	
	Retain();
	
	r_bitmap = m_bitmap_frames[p_frame].image;
	
	return true;
}

void OXTLoadableImageRep::UnlockBitmap(uindex_t p_index, OXTImageBitmap *p_bitmap)
{
	if (p_bitmap == nil)
		return;

	if (p_index >= m_frame_count)
		return;

	if (m_bitmap_frames == nil || m_bitmap_frames[p_index].image != p_bitmap)
		return;

	if (m_frames == nil)
		ConvertToOXTGFrames(m_bitmap_frames, m_frame_count, false);
    
    // PM-2015-07-13: [[ Bug 15590 ]] Free the correct number of frames
	OXTImageFreeFrames(m_bitmap_frames, m_frame_count);
	m_bitmap_frames = nil;
	
	MoveRepToHead(this);

	// (This share may be the last)
	Release();
}

// MERG-2014-09-16: [[ ImageMetadata ]] Support for image metadata property
bool OXTLoadableImageRep::GetMetadata(OXTImageMetadata& r_metadata)
{
    if (!EnsureHeader())
        return false;
    
    r_metadata = m_metadata;
    
    return true;
}

////////////////////////////////////////////////////////////////////////////////

void OXTGImageFramesFree(OXTGImageFrame *p_frames, uint32_t p_frame_count)
{
	if (p_frames == nil)
		return;
	
	for (uint32_t i = 0; i < p_frame_count; i++)
		OXTGImageRelease(p_frames[i].image);
	
	OXTMemoryDeleteArray(p_frames);
}

uint32_t OXTGImageFrameGetByteCount(const OXTGImageFrame &p_frame)
{
	OXTGRaster t_raster;
	if (!OXTGImageGetRaster(p_frame.image, t_raster))
		return 0;
	
	return t_raster.height * t_raster.stride + sizeof(OXTGRaster) + sizeof(OXTGImageFrame);
}

uint32_t OXTLoadableImageRep::GetFrameByteCount()
{
	if (m_frames == nil || m_frame_count == 0)
		return 0;

	return OXTGImageFrameGetByteCount(m_frames[0]) * m_frame_count;
}

void OXTLoadableImageRep::ReleaseFrames()
{
	if (m_lock_count > 0 || m_frames == nil)
		return;

	s_cache_size -= GetFrameByteCount();

	OXTGImageFramesFree(m_frames, m_frame_count);
	m_frames = nil;
	
	OXTImageFreeFrames(m_bitmap_frames, m_frame_count);
	m_bitmap_frames = nil;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTLoadableImageRep::GetGeometry(uindex_t &r_width, uindex_t &r_height)
{
	if (!EnsureHeader())
		return false;
	
	r_width = m_width;
	r_height = m_height;

	return true;
}

uindex_t OXTLoadableImageRep::GetFrameCount()
{
	if (!EnsureHeader())
		return 0;
	
	return m_frame_count;
}

bool OXTLoadableImageRep::GetFrameDuration(uindex_t p_index, uint32_t &r_duration)
{
	if (!EnsureFrameDurations())
		return false;
	
	if (p_index >= m_frame_count)
		return false;
	
	r_duration = m_frame_durations == nil ? 0 : m_frame_durations[p_index];
	return true;
}

////////////////////////////////////////////////////////////////////////////////

OXTCachedImageRep *OXTCachedImageRep::s_head = nil;
OXTCachedImageRep *OXTCachedImageRep::s_tail = nil;
uint32_t OXTCachedImageRep::s_cache_size = 0;
uint32_t OXTCachedImageRep::s_cache_limit = DEFAULT_IMAGE_REP_CACHE_SIZE;

OXTCachedImageRep::OXTCachedImageRep()
{
	m_next = m_prev = nil;
	m_is_beyond_tail = false;
}

OXTCachedImageRep::~OXTCachedImageRep()
{
	RemoveRep(this);
}

void OXTCachedImageRep::FlushCacheToLimit()
{
	// allow tail to move forward - anything beyond the tail will have no frames
	// loaded or is locked & will move to head on unlock. (Or it is the head,
	// and stays beyond the tail until the image that shows it is closed: there
	// is no room in the cache for a picture that is larger than all of it, and
	// it would be read again each time that it is drawn)

    //OXTLog("OXTImageRep::FlushCacheToLimit() - %d bytes", s_cache_size);
	while (s_cache_size > s_cache_limit && s_tail != nil)
	{
		s_tail->ReleaseFrames();
		s_tail->m_is_beyond_tail = true;

		s_tail = s_tail->m_prev;
	}
    //OXTLog("%d bytes remaining", s_cache_size);
}

// One that is beyond the tail becomes the tail, which is the next whose frames go
void OXTCachedImageRep::WasClosed()
{
	if (!m_is_beyond_tail)
		return;

	RemoveRep(this);

	if (s_tail == nil)
	{
		AddRep(this);
		return;
	}

	m_prev = s_tail;
	m_next = s_tail->m_next;
	if (m_next != nil)
		m_next->m_prev = this;
	s_tail->m_next = this;
	s_tail = this;
	m_is_beyond_tail = false;
}

void OXTCachedImageRep::init()
{
	s_head = s_tail = nil;

	s_cache_size = 0;
	s_cache_limit = DEFAULT_IMAGE_REP_CACHE_SIZE;
}

bool OXTCachedImageRep::FindWithKey(OXTStringRef p_key, OXTCachedImageRep *&r_rep)
{
	for (OXTCachedImageRep *t_rep = s_head; t_rep != nil; t_rep = t_rep->m_next)
	{
		OXTStringRef t_key;
		t_key = t_rep->GetSearchKey();
		if (t_key != nil && OXTStringIsEqualTo(t_key, p_key, kOXTStringOptionCompareExact))
		{
			r_rep = t_rep;
			return true;
		}
	}

	return false;
}

void OXTCachedImageRep::AddRep(OXTCachedImageRep *p_rep)
{
	if (s_head != nil)
		s_head->m_prev = p_rep;

	p_rep->m_next = s_head;
	p_rep->m_prev = nil;
	p_rep->m_is_beyond_tail = false;
	s_head = p_rep;

	if (s_tail == nil)
		s_tail = s_head;
}

void OXTCachedImageRep::RemoveRep(OXTCachedImageRep *p_rep)
{
	if (p_rep->m_next != nil)
		p_rep->m_next->m_prev = p_rep->m_prev;
	if (p_rep->m_prev != nil)
		p_rep->m_prev->m_next = p_rep->m_next;

	if (s_head == p_rep)
		s_head = p_rep->m_next;
	if (s_tail == p_rep)
		s_tail = p_rep->m_prev;
}

void OXTCachedImageRep::MoveRepToHead(OXTCachedImageRep *p_rep)
{
	if (p_rep != s_head)
	{
		RemoveRep(p_rep);
		AddRep(p_rep);
	}
}

////////////////////////////////////////////////////////////////////////////////

OXTPixelDataImageRep::OXTPixelDataImageRep(OXTDataRef p_data, uint32_t p_width, uint32_t p_height, OXTGPixelFormat p_format, bool p_premultiplied)
{
	m_pixel_data = OXTValueRetain(p_data);
	m_pixel_width = p_width;
	m_pixel_height = p_height;
	m_pixel_format = p_format;
	m_pixels_premultiplied = p_premultiplied;
}

OXTPixelDataImageRep::~OXTPixelDataImageRep()
{
	OXTValueRelease(m_pixel_data);
	m_pixel_data = nil;
}

uint32_t OXTPixelDataImageRep::GetDataCompression()
{
	return F_RLE;
}

uindex_t OXTPixelDataImageRep::GetFrameCount()
{
	return 1;
}

bool OXTPixelDataImageRep::LoadImageFrames(OXTBitmapFrame *&r_frames, uindex_t &r_frame_count, bool &r_premultiplied)
{
	bool t_success;
	t_success = true;
	
	OXTBitmapFrame *t_frames;
	t_frames = nil;
	
	if (t_success)
		t_success = OXTMemoryNew(t_frames);
	
	if (t_success)
		t_success = OXTImageBitmapCreate(m_pixel_width, m_pixel_height, t_frames->image);
	
	if (t_success)
	{
		uint32_t t_pixel_count;
		t_pixel_count = OXTMin(OXTDataGetLength(m_pixel_data) / (uint32_t)sizeof(uint32_t), m_pixel_width * m_pixel_height);
		
//		uint32_t t_pixel_width;
//		t_pixel_width = (t_pixel_count + m_pixel_height - 1) / m_pixel_height; // rounding up to nearest pixel
		
		uint32_t i = 0;
		
		uint32_t *t_src_ptr;
		t_src_ptr = (uint32_t*)OXTDataGetBytePtr(m_pixel_data);
		
		uint8_t *t_dst_ptr;
		t_dst_ptr = (uint8_t*)t_frames->image->data;
		for (uint32_t y = 0; y < m_pixel_height; y++)
		{
			uint32_t *t_dst_pixel;
			t_dst_pixel = (uint32_t*)t_dst_ptr;
			
			for (uint32_t x = 0; x < m_pixel_width; x++)
			{
//				if (x < t_pixel_width && i < t_pixel_count)
				if (i < t_pixel_count)
					*t_dst_pixel++ = OXTGPixelToNative(m_pixel_format, t_src_ptr[i++]);
				else
					*t_dst_pixel++ = OXTGPixelPackNative(0, 0, 0, 1);
			}
			
			t_dst_ptr += t_frames->image->stride;
		}
	}
	
	if (t_success)
	{
		t_frames->duration = 0;
		t_frames->x_scale = 1.0;
		t_frames->y_scale = 1.0;
		
		r_frames = t_frames;
		r_frame_count = 1;
		r_premultiplied = m_pixels_premultiplied;
	}
	else
		OXTImageFreeFrames(t_frames, 1);
	
	return t_success;
}

bool OXTPixelDataImageRep::LoadHeader(uint32_t &r_width, uint32_t &r_height, uint32_t &r_frame_count)
{
	r_width = m_pixel_width;
	r_height = m_pixel_height;
	r_frame_count = 1;
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: pixels an image holds uncompressed (the paintCompression "none").

OXTUncompressedImageRep::OXTUncompressedImageRep(OXTImageBitmap *p_bitmap)
{
	m_bitmap = p_bitmap;
}

OXTUncompressedImageRep::~OXTUncompressedImageRep()
{
	// The loadable rep's destructor frees its frames; the pixels are ours.
	OXTImageFreeBitmap(m_bitmap);
	m_bitmap = nil;
}

uint32_t OXTUncompressedImageRep::GetDataCompression()
{
	return F_RLE;
}

uindex_t OXTUncompressedImageRep::GetFrameCount()
{
	return 1;
}

// The bitmap is already unpremultiplied and exact, so it is lent as it is,
// as OXTGImageImageRep lends its own; the loadable rep would make a copy of
// a copy. A caller reads a locked bitmap and never changes it.
bool OXTUncompressedImageRep::LockBitmap(uindex_t p_index, OXTGFloat p_density, OXTImageBitmap *&r_bitmap)
{
	if (p_index > 0 || m_bitmap == nil)
		return false;

	Retain();

	r_bitmap = m_bitmap;

	return true;
}

void OXTUncompressedImageRep::UnlockBitmap(uindex_t p_index, OXTImageBitmap *p_bitmap)
{
	if (p_index > 0 || p_bitmap == nil || p_bitmap != m_bitmap)
		return;

	Release();
}

// The frame drawing uses: a copy, which the loadable rep premultiplies into
// an OXTGImage and keeps in the image cache, and can let go of and make again.
bool OXTUncompressedImageRep::LoadImageFrames(OXTBitmapFrame *&r_frames, uindex_t &r_frame_count, bool &r_premultiplied)
{
	bool t_success = m_bitmap != nil;

	OXTBitmapFrame *t_frame = nil;
	if (t_success)
		t_success = OXTMemoryNewArray(1, t_frame);
	if (t_success)
		t_success = OXTImageCopyBitmap(m_bitmap, t_frame->image);

	if (t_success)
	{
		t_frame->x_scale = t_frame->y_scale = 1.0;

		r_frames = t_frame;
		r_frame_count = 1;
		r_premultiplied = false;
	}
	else
		OXTImageFreeFrames(t_frame, 1);

	return t_success;
}

bool OXTUncompressedImageRep::LoadHeader(uindex_t &r_width, uindex_t &r_height, uint32_t &r_frame_count)
{
	if (m_bitmap == nil)
		return false;

	r_width = m_bitmap->width;
	r_height = m_bitmap->height;
	r_frame_count = 1;

	return true;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTImageRepCreateReferencedWithSearchKey(OXTStringRef p_filename, OXTStringRef p_searchkey, OXTImageRep *&r_rep)
{
	bool t_success;
	t_success = true;
	
	OXTReferencedImageRep *t_rep;
	t_rep = nil;
	
	if (t_success)
		t_success = nil != (t_rep = new (nothrow) OXTReferencedImageRep(p_filename, p_searchkey));
	
	if (t_success)
	{
		OXTCachedImageRep::AddRep(t_rep);
		r_rep = t_rep->Retain();
	}
	
	return t_success;
}

bool OXTImageRepGetReferenced(OXTStringRef p_filename, OXTImageRep *&r_rep)
{
	OXTCachedImageRep *t_rep = nil;
	
	if (OXTCachedImageRep::FindWithKey(p_filename, t_rep))
	{
		r_rep = t_rep->Retain();
		return true;
	}
	
	return OXTImageRepCreateReferencedWithSearchKey(p_filename, p_filename, r_rep);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTImageRepGetResident(const void *p_data, uindex_t p_size, OXTImageRep *&r_rep)
{
	void *t_data = nil;
	if (!OXTMemoryAllocateCopy(p_data, p_size, t_data))
		return false;

	OXTCachedImageRep *t_rep = new (nothrow) OXTResidentImageRep(t_data, p_size);
	if (t_rep == nil)
	{
		OXTMemoryDeallocate(t_data);
		return false;
	}

	OXTCachedImageRep::AddRep(t_rep);
	r_rep = t_rep->Retain();

	return true;
}

bool OXTImageRepGetVector(const void *p_data, uindex_t p_size, OXTImageRep *&r_rep)
{
	void *t_data = nil;
	if (!OXTMemoryAllocateCopy(p_data, p_size, t_data))
		return false;

	OXTCachedImageRep *t_rep = new (nothrow) OXTVectorImageRep(t_data, p_size);
	if (t_rep == nil)
	{
		OXTMemoryDeallocate(t_data);
		return false;
	}

	OXTCachedImageRep::AddRep(t_rep);
	r_rep = t_rep->Retain();

	return true;
}

bool OXTImageRepGetCompressed(OXTImageCompressedBitmap *p_compressed, OXTImageRep *&r_rep)
{
	OXTImageCompressedBitmap *t_compressed = nil;
	if (!OXTImageCopyCompressedBitmap(p_compressed, t_compressed))
		return false;

	OXTCachedImageRep *t_rep = new (nothrow) OXTCompressedImageRep(t_compressed);
	if (t_rep == nil)
	{
		OXTImageFreeCompressedBitmap(t_compressed);
		return false;
	}

	OXTCachedImageRep::AddRep(t_rep);
	r_rep = t_rep->Retain();

	return true;
}

// IM-2013-11-05: [[ RefactorGraphics ]] Create new resampled image rep and add to the cache list
// IM-2014-07-23: [[ Bug 12842 ]] Modify resampled image rep to take a target width & height
// and explicit flip params instead of scale values.
bool OXTImageRepGetResampled(uint32_t p_width, uint32_t p_height, bool p_flip_horizontal, bool p_flip_vertical, OXTImageRep *p_source, OXTImageRep *&r_rep)
{
	bool t_success = true;
	
	OXTCachedImageRep *t_rep = new (nothrow) OXTResampledImageRep(p_width, p_height, p_flip_horizontal, p_flip_vertical, p_source);
	
	t_success = t_rep != nil;
	if (t_success)
	{
		OXTCachedImageRep::AddRep(t_rep);
		r_rep = t_rep->Retain();
	}
	
	return t_success;
	
}

bool OXTImageRepGetPixelRep(OXTDataRef p_pixel_data, uint32_t p_width, uint32_t p_height, OXTGPixelFormat p_format, bool p_premultiplied, OXTImageRep *&r_rep)
{
	bool t_success;
	
	OXTPixelDataImageRep *t_rep;
	t_rep = new (nothrow) OXTPixelDataImageRep(p_pixel_data, p_width, p_height, p_format, p_premultiplied);
	
	t_success = t_rep != nil;
	if (t_success)
	{
		OXTCachedImageRep::AddRep(t_rep);
		r_rep = t_rep->Retain();
	}
	
	return t_success;
}

// OXT-Beyond: the image keeps its own copy; the caller still owns p_bitmap.
bool OXTImageRepCreateUncompressed(OXTImageBitmap *p_bitmap, OXTImageRep *&r_rep)
{
	OXTImageBitmap *t_copy = nil;
	if (!OXTImageCopyBitmap(p_bitmap, t_copy))
		return false;

	OXTUncompressedImageRep *t_rep = new (nothrow) OXTUncompressedImageRep(t_copy);
	if (t_rep == nil)
	{
		OXTImageFreeBitmap(t_copy);
		return false;
	}

	OXTCachedImageRep::AddRep(t_rep);
	r_rep = t_rep->Retain();

	return true;
}

////////////////////////////////////////////////////////////////////////////////

// ImageRep Function API

OXTImageRep *OXTImageRepRetain(OXTImageRep *p_image_rep)
{
	if (p_image_rep == nil)
		return nil;
	
	return p_image_rep->Retain();
}

void OXTImageRepRelease(OXTImageRep *p_image_rep)
{
	if (p_image_rep == nil)
		return;
	
	p_image_rep->Release();
}

bool OXTImageRepCreateWithData(OXTDataRef p_data, OXTImageRep *&r_image_rep)
{
    if (OXTDataGetLength(p_data) >= 3 &&
        memcmp(OXTDataGetBytePtr(p_data), "LCD", 3) == 0)
    {
        return OXTImageRepGetVector(OXTDataGetBytePtr(p_data), OXTDataGetLength(p_data), r_image_rep);
    }
    
	return OXTImageRepGetResident(OXTDataGetBytePtr(p_data), OXTDataGetLength(p_data), r_image_rep);
}

bool OXTImageRepCreateWithPixels(OXTDataRef p_pixels, uint32_t p_width, uint32_t p_height, OXTGPixelFormat p_format, bool p_premultiplied, OXTImageRep *&r_image_rep)
{
	return OXTImageRepGetPixelRep(p_pixels, p_width, p_height, p_format, p_premultiplied, r_image_rep);
}

bool OXTImageRepGetGeometry(OXTImageRep *p_image_rep, uint32_t &r_width, uint32_t &r_height)
{
	return p_image_rep->GetGeometry(r_width, r_height);
}

bool OXTImageRepGetMetadata(OXTImageRep *p_image_rep, OXTArrayRef &r_metadata)
{
	OXTImageMetadata t_metadata;
	if (!p_image_rep->GetMetadata(t_metadata))
		return false;
	
	OXTAutoArrayRef t_metadata_array;
	if (!OXTArrayCreateMutable(&t_metadata_array))
		return false;
	
	if (t_metadata.has_density)
	{
		OXTAutoNumberRef t_density;
		if (!OXTNumberCreateWithReal(t_metadata.density, &t_density))
			return false;
		if (!OXTArrayStoreValue(*t_metadata_array, false, OXTNAME("density"), *t_density))
			return false;
	}
	/* TODO - support other metadata fields */
	
	return OXTArrayCopy(*t_metadata_array, r_metadata);
}

bool OXTImageRepGetDensity(OXTImageRep *p_image_rep, double &r_density)
{
	OXTImageMetadata t_metadata;
	if (!p_image_rep->GetMetadata(t_metadata) || !t_metadata.has_density)
	{
		r_density = 72.0;
		return true;
	}
	
	r_density = t_metadata.density;
	return true;
}

bool OXTImageRepLock(OXTImageRep *p_image_rep, uint32_t p_index, OXTGFloat p_density, OXTGImageFrame &r_frame)
{
	return p_image_rep->LockImageFrame(p_index, p_density, r_frame);
}

void OXTImageRepUnlock(OXTImageRep *p_image_rep, uint32_t p_index, OXTGImageFrame &p_frame)
{
	p_image_rep->UnlockImageFrame(p_index, p_frame);
}

bool OXTImageRepLockRaster(OXTImageRep *p_image_rep, uint32_t p_index, OXTGFloat p_density, OXTImageBitmap *&r_raster)
{
	return p_image_rep->LockBitmap(p_index, p_density, r_raster);
}

void OXTImageRepUnlockRaster(OXTImageRep *p_image_rep, uint32_t p_index, OXTImageBitmap *p_raster)
{
	p_image_rep->UnlockBitmap(p_index, p_raster);
}

void OXTImageRepRender(OXTImageRep *p_image_rep, OXTGContextRef p_gcontext, uint32_t p_index, OXTGRectangle p_src_rect, OXTGRectangle p_dst_rect, OXTGImageFilter p_filter, OXTGPaintRef p_current_color)
{
    if (p_image_rep->GetType() == kOXTImageRepVector)
    {
        auto t_vector_rep = static_cast<OXTVectorImageRep *>(p_image_rep);
        
        void* t_data;
        uindex_t t_data_size;
        t_vector_rep->GetData(t_data, t_data_size);
        
        OXTGContextPlaybackRectOfDrawing(p_gcontext, OXTMakeSpan((const byte_t*)t_data, t_data_size), p_src_rect, p_dst_rect, p_current_color);
    }
    else
    {
        OXTGFloat t_scale;
        t_scale = OXTGAffineTransformGetEffectiveScale(OXTGContextGetDeviceTransform(p_gcontext));
        
        OXTGImageFrame t_frame;
        if (OXTImageRepLock(p_image_rep, p_index, t_scale, t_frame))
        {
            OXTGAffineTransform t_transform;
            t_transform = OXTGAffineTransformMakeScale(1.0 / t_frame.x_scale, 1.0 / t_frame.y_scale);
            
            OXTGRectangle t_src_rect;
            t_src_rect = OXTGRectangleScale(p_src_rect, t_frame.x_scale, t_frame.y_scale);
            
            OXTGContextDrawRectOfImage(p_gcontext, t_frame.image, t_src_rect, p_dst_rect, p_filter);
            
            OXTImageRepUnlock(p_image_rep, 0, t_frame);
        }
    }
}

////////////////////////////////////////////////////////////////////////////////
