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

#include "filedefs.h"
#include "oxtio.h"

#include "imagebitmap.h"
#include "imageloader.h"

////////////////////////////////////////////////////////////////////////////////

bool OXTImageGetMetafileGeometry(IO_handle p_stream, uindex_t &r_width, uindex_t &r_height);

////////////////////////////////////////////////////////////////////////////////

OXTImageLoader::OXTImageLoader(IO_handle p_stream)
{
	m_stream = p_stream;
	m_valid = true;
	
	m_header_loaded = m_frames_loaded = false;
	
	m_frames = nil;
    
    OXTMemoryClear(&m_metadata, sizeof(m_metadata));

    // AL-2014-09-29: [[ Bug 13353 ]] Initialize m_name to the empty string
    m_name = OXTValueRetain(kOXTEmptyString);
}

OXTImageLoader::~OXTImageLoader()
{
	OXTImageFreeFrames(m_frames, m_frame_count);
    OXTValueRelease(m_name);
}

bool OXTImageLoader::GetGeometry(uint32_t &r_width, uint32_t &r_height)
{
	if (!EnsureHeader())
		return false;
	
	r_width = m_width;
	r_height = m_height;
	
	return true;
}

bool OXTImageLoader::GetHotSpot(uint32_t &r_x, uint32_t &r_y)
{
	if (!EnsureHeader())
		return false;
	
	r_x = m_xhot;
	r_y = m_yhot;
	
	return true;
}

bool OXTImageLoader::GetName(OXTStringRef &r_name)
{
	if (!EnsureHeader())
		return false;
	
    // AL-2014-09-18: [[ Bug 13473 ]] Retain name, as it is released by the caller
	r_name = OXTValueRetain(m_name);
	
	return true;
}

bool OXTImageLoader::GetFrameCount(uint32_t &r_frame_count)
{
	if (!EnsureHeader())
		return false;
	
	r_frame_count = m_frame_count;
	
	return true;
}


// MERG 2014-09-12 [[ ImageMetadata ]] get metadata from loader
bool OXTImageLoader::GetMetadata(OXTImageMetadata &r_metadata)
{
	if (!EnsureHeader())
		return false;
	
	r_metadata = m_metadata;
	
	return true;
    
}

bool OXTImageLoader::TakeFrames(OXTBitmapFrame *&r_frames, uint32_t &r_count)
{
	if (!EnsureFrames())
		return false;
	
	r_frames = m_frames;
	r_count = m_frame_count;
	
	m_frames = nil;
	m_frame_count = 0;
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

IO_handle OXTImageLoader::GetStream()
{
	return m_stream;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTImageLoader::EnsureHeader()
{
	if (m_header_loaded)
		return true;
	
	if (!m_valid)
		return false;
	
    // AL-2014-09-29: [[ Bug 13353 ]] We initialize m_name to the empty string, so use OXTValueAssign here.
    OXTAutoStringRef t_name;
	m_valid = m_header_loaded = LoadHeader(m_width, m_height, m_xhot, m_yhot, &t_name, m_frame_count, m_metadata)
		// (The sizes of an image are signed. A picture with no pixels can say that it is larger)
		&& m_width <= INT32_MAX && m_height <= INT32_MAX;
    
    if (m_valid)
        OXTValueAssign(m_name, *t_name);
	
	return m_valid;
}

bool OXTImageLoader::EnsureFrames()
{
	if (m_frames_loaded)
		return true;
	
	if (!EnsureHeader())
		return false;
	
	m_valid = m_frames_loaded = LoadFrames(m_frames, m_frame_count);
	
	return m_valid;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTImageLoader::IdentifyFormat(IO_handle p_stream, OXTImageLoaderFormat &r_format)
{
	bool t_success = true;
	
	uindex_t t_width = 0, t_height = 0;
	
	uint8_t t_head[8];
	uindex_t t_size = 8;
	
	OXTImageLoaderFormat t_format;
	
	if (t_success)
		t_success = OXTS_readfixed(t_head, t_size, p_stream) == IO_NORMAL &&
		t_size == 8 && OXTS_seek_cur(p_stream, -8) == IO_NORMAL;
	
	if (t_success)
	{
		if (memcmp(t_head, "GIF87a", 6) == 0)
			t_format = kOXTImageFormatGIF;
		else if (memcmp(t_head, "GIF89a", 6) == 0)
			t_format = kOXTImageFormatGIF;
		else if (memcmp(t_head, "\211PNG", 4) == 0)
			t_format = kOXTImageFormatPNG;
		else if (memcmp(t_head, "\xff\xd8", 2) == 0)
			t_format = kOXTImageFormatJPEG;
		else if (OXTImageGetMetafileGeometry(p_stream, t_width, t_height))
			t_format = kOXTImageFormatMetafile;
		else if (memcmp(t_head, "BM", 2) == 0)
			t_format = kOXTImageFormatBMP;
		else if (memcmp(t_head, "#define", 7) == 0)
			t_format = kOXTImageFormatXBM;
		else if (memcmp(t_head, "/* XPM", 6) == 0)
			t_format = kOXTImageFormatXPM;
		else if (t_head[0] == 'P' && (t_head[1] >= '1' && t_head[1] <= '6'))
			t_format = kOXTImageFormatNetPBM;
		else
			t_format = kOXTImageFormatUnknown;
	}
	
	if (t_success)
		r_format = t_format;
	
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

extern bool OXTImageLoaderCreateForBMPStream(IO_handle p_stream, OXTImageLoader *&r_loader);
extern bool OXTImageLoaderCreateForGIFStream(IO_handle p_stream, OXTImageLoader *&r_loader);
extern bool OXTImageLoaderCreateForJPEGStream(IO_handle p_stream, OXTImageLoader *&r_loader);
extern bool OXTImageLoaderCreateForNetPBMStream(IO_handle p_stream, OXTImageLoader *&r_loader);
extern bool OXTImageLoaderCreateForPNGStream(IO_handle p_stream, OXTImageLoader *&r_loader);
extern bool OXTImageLoaderCreateForXBMStream(IO_handle p_stream, OXTImageLoader *&r_loader);
extern bool OXTImageLoaderCreateForXPMStream(IO_handle p_stream, OXTImageLoader *&r_loader);
extern bool OXTImageLoaderCreateForXWDStream(IO_handle p_stream, OXTImageLoader *&r_loader);

bool OXTImageLoader::LoaderForStreamWithFormat(IO_handle p_stream, OXTImageLoaderFormat p_format, OXTImageLoader *&r_loader)
{
	switch (p_format)
	{
		case kOXTImageFormatBMP:
			return OXTImageLoaderCreateForBMPStream(p_stream, r_loader);
			
		case kOXTImageFormatGIF:
			return OXTImageLoaderCreateForGIFStream(p_stream, r_loader);
			
		case kOXTImageFormatJPEG:
			return OXTImageLoaderCreateForJPEGStream(p_stream, r_loader);
			
		case kOXTImageFormatNetPBM:
			return OXTImageLoaderCreateForNetPBMStream(p_stream, r_loader);
			
		case kOXTImageFormatPNG:
			return OXTImageLoaderCreateForPNGStream(p_stream, r_loader);
			
		case kOXTImageFormatXBM:
			return OXTImageLoaderCreateForXBMStream(p_stream, r_loader);
			
		case kOXTImageFormatXPM:
			return OXTImageLoaderCreateForXPMStream(p_stream, r_loader);
			
			// If we don't recognise the format then we assume it's an XWD
		case kOXTImageFormatUnknown:
		case kOXTImageFormatXWD:
			return OXTImageLoaderCreateForXWDStream(p_stream, r_loader);
			
		default:
			return false;
	}
}

bool OXTImageLoader::LoaderForStream(IO_handle p_stream, OXTImageLoader *&r_loader)
{
	OXTImageLoaderFormat t_format;
	return OXTImageLoader::IdentifyFormat(p_stream, t_format) &&
		OXTImageLoader::LoaderForStreamWithFormat(p_stream, t_format, r_loader);
}

////////////////////////////////////////////////////////////////////////////////

