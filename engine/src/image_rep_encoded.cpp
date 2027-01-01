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
#include "context.h"
#include "securemode.h"
#include "globals.h"

#include "util.h"

#include "image.h"

#include "imageloader.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

// IM-2014-11-25: [[ ImageRep ]] Reworked encoded image rep to keep image loader until the image frames have been loaded.

OXTEncodedImageRep::OXTEncodedImageRep()
{
	m_compression = F_RLE;
	m_have_compression = false;
	m_loader = nil;
	m_stream = nil;
}

OXTEncodedImageRep::~OXTEncodedImageRep()
{
	ClearImageLoader();
}

extern bool OXTImageLoaderFormatToCompression(OXTImageLoaderFormat p_format, uint32_t &r_compression);
bool OXTEncodedImageRep::SetupImageLoader()
{
	if (m_loader != nil)
		return true;
	
	bool t_success;
	t_success = true;
	
	IO_handle t_stream;
	t_stream = nil;
	
	OXTImageLoader *t_loader;
	t_loader = nil;
	
	if (t_success)
		t_success = GetDataStream(t_stream);
	
	if (t_success)
		t_success = OXTImageLoader::LoaderForStream(t_stream, t_loader);
	
	if (t_success)
	{
		m_stream = t_stream;
		m_loader = t_loader;
		
		m_have_compression = OXTImageLoaderFormatToCompression(m_loader->GetFormat(), m_compression);
	}
	else
	{
		if (t_loader != nil)
			delete t_loader;
		
		// PM-2015-10-20: [[ Bug 15256 ]] Prevent crash when loading a remote image and there is no internet connection
		if (t_stream != nil)
			OXTS_close(t_stream);
	}
	
	return t_success;
}

void OXTEncodedImageRep::ClearImageLoader()
{
	if (m_loader != nil)
	{
		delete m_loader;
		m_loader = nil;
	}
	if (m_stream != nil)
	{
		OXTS_close(m_stream);
		m_stream = nil;
	}
}

bool OXTEncodedImageRep::LoadHeader(uindex_t &r_width, uindex_t &r_height, uint32_t &r_frame_count)
{
	bool t_success;
	t_success = true;
	
	uindex_t t_width, t_height;
	uint32_t t_frame_count;
	
	if (t_success)
		t_success = SetupImageLoader();
	
	if (t_success)
		t_success = m_loader->GetGeometry(t_width, t_height);
	
	if (t_success)
		t_success = m_loader->GetFrameCount(t_frame_count);
	
	if (t_success)
	{
		// keep image loader until the frames have been loaded
		r_width = t_width;
		r_height = t_height;
		r_frame_count = t_frame_count;
	}
    
    if (t_success)
    {
		t_success = m_loader->GetMetadata(m_metadata);
		ClearImageLoader();
    }
	// (A loader that failed once does so from then on. But there can be memory for the picture
	// another time)
	else if (OXTNoMemoryIsWhy())
		ClearImageLoader();
	
	return t_success;
}

// IM-2014-07-31: [[ ImageLoader ]] Use image loader class to read image frames
bool OXTEncodedImageRep::LoadImageFrames(OXTBitmapFrame *&r_frames, uindex_t &r_frame_count, bool &r_frames_premultiplied)
{
	bool t_success = true;

	if (t_success)
		t_success = SetupImageLoader();
	
	if (t_success)
		t_success = m_loader->TakeFrames(r_frames, r_frame_count);
	
	// Should be done with the image loader now
	ClearImageLoader();

	if (t_success)
	{
		if (r_frame_count == 1)
			r_frames[0].x_scale = r_frames[0].y_scale = 1.0;

		r_frames_premultiplied = false;
	}

	return t_success;
}
	
// IM-2014-07-31: [[ ImageLoader ]] Use image loader method to identify stream format
uint32_t OXTEncodedImageRep::GetDataCompression()
{
	if (m_have_compression)
		return m_compression;

	IO_handle t_stream;
	t_stream = nil;
	
	OXTImageLoaderFormat t_format;
	
	if (GetDataStream(t_stream) && OXTImageLoader::IdentifyFormat(t_stream, t_format))
		// (A format that has none of its own leaves it as it is)
		OXTImageLoaderFormatToCompression(t_format, m_compression);

	if (t_stream != nil)
		OXTS_close(t_stream);

	return m_compression;
}

////////////////////////////////////////////////////////////////////////////////

OXTReferencedImageRep::Fetcher OXTReferencedImageRep::s_fetcher = nil;

void OXTReferencedImageRep::SetFetcher(Fetcher p_fetcher)
{
	s_fetcher = p_fetcher;
}

OXTReferencedImageRep::OXTReferencedImageRep(OXTStringRef p_file_name, OXTStringRef p_search_key)
{
	m_file_name = OXTValueRetain(p_file_name);
	m_search_key = OXTValueRetain(p_search_key);
	m_url_data = nil;
	
	// MW-2013-09-25: [[ Bug 10983 ]] No load has yet been attempted.
	m_url_load_attempted = false;
}

OXTReferencedImageRep::~OXTReferencedImageRep()
{
	OXTValueRelease(m_file_name);
	OXTValueRelease(m_search_key);

	OXTMemoryDeallocate(m_url_data);
}

bool OXTReferencedImageRep::GetDataStream(IO_handle &r_stream)
{
	IO_handle t_stream = nil;
	if (OXTSecureModeCanAccessDisk())
		t_stream = OXTS_open(m_file_name, kOXTOpenFileModeRead, false, false, 0);
	
	if (t_stream == nil)
    {
        // MW-2013-09-25: [[ Bug 10983 ]] Only ever try to load the rep as a url once.
        if (!m_url_load_attempted)
        {
            // MW-2013-09-25: [[ Bug 10983 ]] Mark the rep has having attempted url load.
            m_url_load_attempted = true;

            OXTAutoDataRef t_dataref;
            if (s_fetcher == nil || !s_fetcher(m_file_name, &t_dataref))
                return false;

            // (There will be room for it another time)
            if (!OXTMemoryAllocateCopy(OXTDataGetBytePtr(*t_dataref), OXTDataGetLength(*t_dataref), m_url_data))
            {
                m_url_load_attempted = false;
                return false;
            }
            m_url_data_size = OXTDataGetLength(*t_dataref);
        }

        // IM-2014-09-30: [[ Bug 13501 ]] If we already have the url data then make sure we use it.
        if (m_url_data != nil)
            t_stream =  OXTS_fakeopen((const char *)m_url_data, m_url_data_size);
	}

	if (t_stream != nil)
		r_stream = t_stream;

	return t_stream != nil;
}

////////////////////////////////////////////////////////////////////////////////

OXTResidentImageRep::OXTResidentImageRep(void *p_data, uindex_t p_size)
{
	m_data = p_data;
	m_size = p_size;
}

OXTResidentImageRep::~OXTResidentImageRep()
{
	OXTMemoryDeallocate(m_data);
}

bool OXTResidentImageRep::GetDataStream(IO_handle &r_stream)
{
    r_stream = OXTS_fakeopen((const char *)m_data, m_size);
	return r_stream != nil;
}

////////////////////////////////////////////////////////////////////////////////

OXTVectorImageRep::OXTVectorImageRep(void *p_data, uindex_t p_size)
{
	m_data = p_data;
	m_size = p_size;
}

OXTVectorImageRep::~OXTVectorImageRep()
{
	OXTMemoryDeallocate(m_data);
}

bool OXTVectorImageRep::LoadImageFrames(OXTBitmapFrame *&r_frames, uindex_t &r_frame_count, bool &r_frames_premultiplied)
{
	/* OVERHAUL - REVISIT - should be able to render into an image context
	but we need to know the size of image required first */

	return false;
}

bool OXTVectorImageRep::LoadHeader(uindex_t &r_width, uindex_t &r_height, uint32_t &r_frame_count)
{
	bool t_success = true;
    OXTAutoDataRef t_data;

	IO_handle t_stream = nil;
    if (t_success)
        t_success = nil != (t_stream = OXTS_fakeopen((const char *)m_data, m_size));

	if (t_success)
		t_success = OXTImageGetMetafileGeometry(t_stream, r_width, r_height);

	if (t_success)
		r_frame_count = 1;
	
	if (t_stream != nil)
		OXTS_close(t_stream);

	return t_success;
}

uint32_t OXTVectorImageRep::GetDataCompression()
{
	return F_PICT;
}

////////////////////////////////////////////////////////////////////////////////

OXTCompressedImageRep::OXTCompressedImageRep(OXTImageCompressedBitmap *p_compressed)
{
	m_compressed = p_compressed;
}

OXTCompressedImageRep::~OXTCompressedImageRep()
{
	OXTImageFreeCompressedBitmap(m_compressed);
}

bool OXTCompressedImageRep::LoadImageFrames(OXTBitmapFrame *&r_frames, uindex_t &r_frame_count, bool &r_frames_premultiplied)
{
	bool t_success = true;

	OXTBitmapFrame *t_frame = nil;
	t_success = OXTMemoryNewArray(1, t_frame);
	if (t_success)
		t_success = OXTImageDecompressRLE(m_compressed, t_frame->image);

	if (t_success)
	{
		t_frame->x_scale = t_frame->y_scale = 1.0;
		
		r_frames = t_frame;
		r_frame_count = 1;
		r_frames_premultiplied = false;
	}
	else
		OXTImageFreeFrames(t_frame, 1);

	return t_success;
}

bool OXTCompressedImageRep::LoadHeader(uindex_t &r_width, uindex_t &r_height, uint32_t &r_frame_count)
{
	r_width = m_compressed->width;
	r_height = m_compressed->height;
	r_frame_count = 1;

	return true;
}

uint32_t OXTCompressedImageRep::GetDataCompression()
{
	return F_RLE;
}

////////////////////////////////////////////////////////////////////////////////
