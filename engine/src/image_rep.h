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

#ifndef __OXT_IMAGE_REP_H__
#define __OXT_IMAGE_REP_H__

typedef enum
{
	kOXTImageRepUnknown,

	kOXTImageRepMutable,
	kOXTImageRepReferenced,
	kOXTImageRepResident,
	kOXTImageRepVector,
	kOXTImageRepCompressed,
	kOXTImageRepPixelData,
	
	kOXTImageRepResampled,

	// OXT-Beyond: the pixels an image holds uncompressed while the
	//   paintCompression is "none" (OXTUncompressedImageRep).
	kOXTImageRepUncompressed,
} OXTImageRepType;

struct OXTGImageFrame
{
	OXTGImageRef image;
	
	// IM-2013-10-30: [[ FullscreenMode ]] add density value to image frames
	// IM-2014-08-07: [[ Bug 13021 ]] Split density into x / y scale components
	OXTGFloat x_scale;
	OXTGFloat y_scale;
};

void OXTGImageFramesFree(OXTGImageFrame *p_frames, uindex_t p_count);

////////////////////////////////////////////////////////////////////////////////
// Image representation interface

class OXTImageRep
{
public:
	OXTImageRep();
	virtual ~OXTImageRep();

	virtual OXTImageRepType GetType() = 0;
	virtual uint32_t GetDataCompression() = 0;
	
	virtual uindex_t GetFrameCount() = 0;
	// IM-2014-11-25: [[ ImageRep ]] Return the duration of the given frame.
	virtual bool GetFrameDuration(uindex_t p_index, uint32_t &r_duration) = 0;
	
	// IM-2014-11-25: [[ ImageRep ]] Simplify raster locking by returning just the bitmap rather than all frame info.
	virtual bool LockBitmap(uindex_t p_index, OXTGFloat p_density, OXTImageBitmap *&r_bitmap) = 0;
	virtual void UnlockBitmap(uindex_t p_index, OXTImageBitmap *p_bitmap) = 0;

	virtual bool LockImageFrame(uindex_t p_index, OXTGFloat p_density, OXTGImageFrame& r_frame) = 0;
	virtual void UnlockImageFrame(uindex_t p_index, OXTGImageFrame& p_frame) = 0;

	virtual bool GetGeometry(uindex_t &r_width, uindex_t &r_height) = 0;
    
	//////////

	OXTImageRep *Retain();
	void Release();
    
    // MERG-2014-09-16: [[ ImageMetadata ]] Support for image metadata property
    virtual bool GetMetadata(OXTImageMetadata& r_metadata) = 0;
    
    virtual bool IsLocked(void) const;
    
    // An image that showed it is closed
    virtual void WasClosed() {}
    
protected:
    OXTImageMetadata m_metadata;

private:
	uindex_t m_reference_count;
};

////////////////////////////////////////////////////////////////////////////////
// Base ImageRep class for cached images

class OXTCachedImageRep : public OXTImageRep
{
public:
	OXTCachedImageRep();
	virtual ~OXTCachedImageRep();

	static void init();
	static void AddRep(OXTCachedImageRep *p_rep);
	static void RemoveRep(OXTCachedImageRep *p_rep);
	static void MoveRepToHead(OXTCachedImageRep *p_rep);

	virtual OXTStringRef GetSearchKey() { return nil; };
	
	//////////
	
	virtual uint32_t GetFrameByteCount() = 0;
	virtual void ReleaseFrames() = 0;
	
	//////////
	
	static bool FindWithKey(OXTStringRef p_key, OXTCachedImageRep *&r_rep);
	
	static uint32_t GetCacheUsage() { return s_cache_size; }
	static void SetCacheLimit(uint32_t p_limit)	{ s_cache_limit = p_limit; }
	static uint32_t GetCacheLimit() { return s_cache_limit; }

	static void FlushCacheToLimit();
    
	virtual void WasClosed();

protected:
	OXTCachedImageRep *m_next;
	OXTCachedImageRep *m_prev;
	
	// Whether it is beyond the tail, where no flush takes its frames
	bool m_is_beyond_tail;
	
	static OXTCachedImageRep *s_head;
	static OXTCachedImageRep *s_tail;

	//////////
	
	static uint32_t s_cache_size;
	static uint32_t s_cache_limit;
};

// Base CachedImageRep class for loadable image sources
class OXTLoadableImageRep : public OXTCachedImageRep
{
public:
	OXTLoadableImageRep();
	virtual ~OXTLoadableImageRep();

	virtual bool LockBitmap(uindex_t p_index, OXTGFloat p_density, OXTImageBitmap *&r_bitmap);
	virtual void UnlockBitmap(uindex_t p_index, OXTImageBitmap *p_bitmap);
	
	virtual bool LockImageFrame(uindex_t p_index, OXTGFloat p_density, OXTGImageFrame& r_frame);
	virtual void UnlockImageFrame(uindex_t p_index, OXTGImageFrame& p_frame);

	virtual bool GetGeometry(uindex_t &r_width, uindex_t &r_height);
	virtual uindex_t GetFrameCount(void);
	virtual bool GetFrameDuration(uindex_t p_index, uint32_t &r_duration);

	//////////

	virtual uint32_t GetFrameByteCount();
	virtual void ReleaseFrames();
    
    // MERG-2014-09-16: [[ ImageMetadata ]] Support for image metadata property
    bool GetMetadata(OXTImageMetadata& r_metadata);
    
protected:
	// IM-2014-11-25: [[ ImageRep ]] Return some basic info readable from the image header.
	virtual bool LoadHeader(uint32_t &r_width, uint32_t &r_height, uint32_t &r_frame_count) = 0;
	// IM-2013-11-05: [[ RefactorGraphics ]] Add return parameter to indicate whether or not
	// returned frames are premultiplied
	virtual bool LoadImageFrames(OXTBitmapFrame *&r_frames, uindex_t &r_frame_count, bool &r_frames_premultiplied) = 0;

private:
	bool ConvertToOXTGFrames(OXTBitmapFrame *&x_frames, uint32_t p_frame_count, bool p_premultiplied);

	// IM-2014-11-25: [[ ImageRep ]] Try to obtain image header info if not already available.
	bool EnsureHeader();
	// IM-2014-11-25: [[ ImageRep ]] Try to obtain the duration of each frame if not already available.
	bool EnsureFrameDurations();
	// IM-2014-11-25: [[ ImageRep ]] Try to make sure we have frames, whether premultiplied or not.
	bool EnsureFrames();
	// IM-2014-11-25: [[ ImageRep ]] Try to obtain unpremultiplied bitmap frames if not available.
	bool EnsureBitmapFrames();
	// IM-2014-11-25: [[ ImageRep ]] Try to obtain premultiplied image frames if not available.
	bool EnsureImageFrames();

	bool IsLikeImageFrames(const OXTBitmapFrame *p_frames, uindex_t p_frame_count) const;
	
	bool m_have_header;
	bool m_have_frame_durations;
	
	uindex_t m_width, m_height;
	uint32_t *m_frame_durations;
	
	uindex_t m_lock_count;

	OXTBitmapFrame *m_bitmap_frames;
	OXTGImageFrame *m_frames;
	uindex_t m_frame_count;
	bool m_frames_premultiplied;
};

////////////////////////////////////////////////////////////////////////////////
// Encoded image representation

class OXTImageLoader;

class OXTEncodedImageRep : public OXTLoadableImageRep
{
public:
	OXTEncodedImageRep();

	virtual ~OXTEncodedImageRep();

	uint32_t GetDataCompression();
    
protected:
	// returns the image frames as decoded from the input stream
	bool LoadImageFrames(OXTBitmapFrame *&r_frames, uindex_t &r_frame_count, bool &r_frames_premultiplied);
	bool LoadHeader(uindex_t &r_width, uindex_t &r_height, uint32_t &r_frame_count);

    //////////

	// return the input stream from which the image data will be read
	virtual bool GetDataStream(IO_handle &r_stream) = 0;

	//////////

private:
	// IM-2014-11-25: [[ ImageRep ]] Reworked to keep image loader class until the frames have been loaded.
	bool SetupImageLoader();
	void ClearImageLoader();
	
	bool m_have_compression;
	uint32_t m_compression;
	
	OXTImageLoader *m_loader;
	IO_handle m_stream;
};

//////////

class OXTReferencedImageRep : public OXTEncodedImageRep
{
public:
	OXTReferencedImageRep(OXTStringRef p_filename, OXTStringRef p_searchkey);
	~OXTReferencedImageRep();

	// What gets the data of an image whose filename is an address: a message to the scripts,
	// so the rest of the engine does it (OXTU_fetchurl, given here as the engine starts). False
	// when there is none
	typedef bool (*Fetcher)(OXTStringRef p_url, OXTDataRef& r_data);
	static void SetFetcher(Fetcher p_fetcher);

	OXTImageRepType GetType() { return kOXTImageRepReferenced; }

	//////////

	OXTStringRef GetSearchKey()
	{
		return m_search_key;
	}
    
	//////////

protected:
	// open a datastream to the referenced image file
	bool GetDataStream(IO_handle &r_stream);

	OXTStringRef m_file_name;
	OXTStringRef m_search_key;

	// hold data from remote image
	void *m_url_data;
	uindex_t m_url_data_size;
	
	// MW-2013-09-25: [[ Bug 10983 ]] Indicates whether an attempt has been made
	//   to load the url data before.
	bool m_url_load_attempted : 1;

private:
	static Fetcher s_fetcher;
};

//////////

class OXTResidentImageRep : public OXTEncodedImageRep
{
public:
	// (The data becomes its own)
	OXTResidentImageRep(void *p_data, uindex_t p_size);
	~OXTResidentImageRep();

	OXTImageRepType GetType() { return kOXTImageRepResident; }

	//////////

	void GetData(void *&r_data, uindex_t &r_size)
	{
		r_data = m_data;
		r_size = m_size;
	}

protected:
	// open a 'fake' stream to the contained image data
	bool GetDataStream(IO_handle &r_stream);

	void *m_data;
	uindex_t m_size;
};

////////////////////////////////////////////////////////////////////////////////

class OXTVectorImageRep : public OXTLoadableImageRep
{
public:
	// (The data becomes its own)
	OXTVectorImageRep(void *p_data, uindex_t p_size);
	~OXTVectorImageRep();

	OXTImageRepType GetType() { return kOXTImageRepVector; }
	uint32_t GetDataCompression();

	uindex_t GetFrameCount() { return 1; }
    
	//////////

	void GetData(void *&r_data, uindex_t &r_size)
	{
		r_data = m_data, r_size = m_size;
	}

protected:
	bool LoadImageFrames(OXTBitmapFrame *&r_frames, uindex_t &r_frame_count, bool &r_frames_premultiplied);
	bool LoadHeader(uindex_t &r_width, uindex_t &r_height, uint32_t &r_frame_count);

	//////////

	void *m_data;
	uindex_t m_size;
};

////////////////////////////////////////////////////////////////////////////////

class OXTCompressedImageRep : public OXTLoadableImageRep
{
public:
	// (The bitmap becomes its own)
	OXTCompressedImageRep(OXTImageCompressedBitmap *p_bitmap);
	~OXTCompressedImageRep();

	OXTImageRepType GetType() { return kOXTImageRepCompressed; }
	uint32_t GetDataCompression();

	uindex_t GetFrameCount() { return 1; }

	//////////

	OXTImageCompressedBitmap *GetCompressed()
	{
		return m_compressed;
	}
    
protected:
	bool LoadImageFrames(OXTBitmapFrame *&r_frames, uindex_t &r_frame_count, bool &r_frames_premultiplied);
	bool LoadHeader(uindex_t &r_width, uindex_t &r_height, uint32_t &r_frame_count);

	//////////

	OXTImageCompressedBitmap *m_compressed;
};

////////////////////////////////////////////////////////////////////////////////
// Image representation that will return the given source at the specified size using
// bicubic filter

// IM-2014-07-23: [[ Bug 12842 ]] Modify resampled image rep to take a target width & height
// and explicit flip params instead of scale values.
class OXTResampledImageRep : public OXTLoadableImageRep
{
public:
	OXTResampledImageRep(uint32_t p_width, uint32_t p_height, bool p_flip_horizontal, bool p_flip_vertical, OXTImageRep *p_source);
	~OXTResampledImageRep();
	
	OXTImageRepType GetType() { return kOXTImageRepResampled; }
	uindex_t GetFrameCount() { return m_source->GetFrameCount(); }
	uint32_t GetDataCompression() { return m_source->GetDataCompression(); }
	
	//////////
	
	bool Matches(uint32_t p_width, uint32_t p_height, bool p_flip_horizontal, bool p_flip_vertical, const OXTImageRep *p_source);
	
protected:
	bool LoadImageFrames(OXTBitmapFrame *&r_frames, uindex_t &r_frame_count, bool &r_frames_premultiplied);
	bool LoadHeader(uindex_t &r_width, uindex_t &r_height, uint32_t &r_frame_count);
	
	//////////
	
	uint32_t m_target_width, m_target_height;
	bool m_h_flip, m_v_flip;
	OXTImageRep *m_source;
};

////////////////////////////////////////////////////////////////////////////////
// Image representation that can return different images for specific density values

class OXTDensityMappedImageRep : public OXTCachedImageRep
{
public:
	OXTDensityMappedImageRep(OXTStringRef p_filename);
	~OXTDensityMappedImageRep();
	
	OXTImageRepType GetType() { return kOXTImageRepReferenced; }
	uint32_t GetDataCompression();
	
	uindex_t GetFrameCount();
	bool LockBitmap(uindex_t p_index, OXTGFloat p_density, OXTImageBitmap *&r_bitmap);
	void UnlockBitmap(uindex_t p_index, OXTImageBitmap *p_bitmap);
	
	bool LockImageFrame(uindex_t p_index, OXTGFloat p_density, OXTGImageFrame& r_frame);
	void UnlockImageFrame(uindex_t p_index, OXTGImageFrame& p_frame);
	
	bool GetGeometry(uindex_t &r_width, uindex_t &r_height);
	bool GetFrameDuration(uindex_t p_index, uint32_t &r_duration);
	
    // MERG-2014-09-16: [[ ImageMetadata ]] Support for image metadata property
    bool GetMetadata(OXTImageMetadata& r_metadata);
    
	//////////

	OXTStringRef GetSearchKey() { return m_filename; }
	
	uint32_t GetFrameByteCount() { return 0; }
	void ReleaseFrames() {};
	void WasClosed();
	
	//////////
	
	bool AddImageSourceWithDensity(OXTReferencedImageRep *p_source, OXTGFloat p_density);
	
	//////////
	
protected:
	
	bool GetBestMatch(OXTGFloat p_density, uindex_t &r_match);
	
	//////////
	
	OXTReferencedImageRep **m_sources;
	OXTGFloat *m_source_densities;
	uindex_t m_source_count;
	
	bool m_locked;
	uint32_t m_locked_source;
	
	OXTStringRef m_filename;
};

class OXTPixelDataImageRep : public OXTLoadableImageRep
{
public:
	OXTPixelDataImageRep(OXTDataRef p_data, uint32_t p_width, uint32_t p_height, OXTGPixelFormat p_format, bool p_premultiplied);
	~OXTPixelDataImageRep();
	
	OXTImageRepType GetType() { return kOXTImageRepPixelData; }
	uint32_t GetDataCompression();
	uindex_t GetFrameCount();
	
protected:
	bool LoadImageFrames(OXTBitmapFrame* &r_frames, uindex_t &r_frame_count, bool &r_premultiplied);
	bool LoadHeader(uindex_t &r_width, uindex_t &r_height, uint32_t &r_frame_count);
	
	//////////
	
	OXTDataRef m_pixel_data;
	uint32_t m_pixel_width;
	uint32_t m_pixel_height;
	OXTGPixelFormat m_pixel_format;
	bool m_pixels_premultiplied;
};

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: the pixels an image is given while the paintCompression is
//   "none" (OXTImage::setbitmap), kept as they are rather than compressed:
//   setting the imageData of an image with transparency took 30 ms and more
//   at 640 x 480, almost all of it in compressing it as PNG, and drawing it
//   decompressed it again. The image compresses them when their data is
//   needed (OXTImage::ensurecompressed); until then they are what a script
//   set, to the byte, and the image's own copy: locking the bitmap gives it
//   without a copy, and drawing makes its premultiplied frame as the
//   loadable reps do, in the image cache.
class OXTUncompressedImageRep : public OXTLoadableImageRep
{
public:
	// Takes the bitmap: the rep frees it.
	OXTUncompressedImageRep(OXTImageBitmap *p_bitmap);
	~OXTUncompressedImageRep();

	OXTImageRepType GetType() { return kOXTImageRepUncompressed; }
	// As the other reps of plain pixels (mutable, pixel data) say.
	uint32_t GetDataCompression();
	uindex_t GetFrameCount();

	bool LockBitmap(uindex_t p_index, OXTGFloat p_density, OXTImageBitmap *&r_bitmap);
	void UnlockBitmap(uindex_t p_index, OXTImageBitmap *p_bitmap);

	// The pixels themselves, unpremultiplied; the rep owns them.
	OXTImageBitmap *GetBitmap() { return m_bitmap; }

protected:
	bool LoadImageFrames(OXTBitmapFrame *&r_frames, uindex_t &r_frame_count, bool &r_premultiplied);
	bool LoadHeader(uindex_t &r_width, uindex_t &r_height, uint32_t &r_frame_count);

	OXTImageBitmap *m_bitmap;
};

////////////////////////////////////////////////////////////////////////////////

bool OXTImageRepCreateReferencedWithSearchKey(OXTStringRef p_filename, OXTStringRef p_searchkey, OXTImageRep *&r_rep);

bool OXTImageRepGetReferenced(OXTStringRef p_filename, OXTImageRep *&r_rep);
bool OXTImageRepGetResident(const void *p_data, uindex_t p_size, OXTImageRep *&r_rep);
bool OXTImageRepGetVector(const void *p_data, uindex_t p_size, OXTImageRep *&r_rep);
bool OXTImageRepGetCompressed(OXTImageCompressedBitmap *p_compressed, OXTImageRep *&r_rep);
bool OXTImageRepGetDensityMapped(OXTStringRef p_filename, OXTImageRep *&r_rep);

// IM-2014-07-23: [[ Bug 12842 ]] Modify resampled image rep to take a target width & height
// and explicit flip params instead of scale values.
bool OXTImageRepGetResampled(uint32_t p_width, uint32_t p_height, bool p_flip_horizontal, bool p_flip_vertical, OXTImageRep *p_source, OXTImageRep *&r_rep);

// OXT-Beyond: a rep holding a copy of the bitmap, uncompressed.
bool OXTImageRepCreateUncompressed(OXTImageBitmap *p_bitmap, OXTImageRep *&r_rep);

////////////////////////////////////////////////////////////////////////////////

#endif // __OXT_IMAGE_REP_H__
