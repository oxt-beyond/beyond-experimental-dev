/* Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
   (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
   Seth Morrow (2026); its Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "image.h"
#include "imagelist.h"

#include "graphics_util.h"

////////////////////////////////////////////////////////////////////////////////

// A pattern: an image that something is filled with. Which patterns the objects of the stacks use,
// and from which image each is made, is in imagelist.cpp.

// IM-2013-08-14: [[ ResIndependence ]] OXTPattern struct which associates an image with a scale
struct OXTPattern
{
	OXTImageRep *source;
	OXTGAffineTransform transform;
	OXTGImageFilter filter;
	
	OXTGImageRef image;
	
	struct
	{
		OXTGImageRef image;
		OXTGAffineTransform transform;
		OXTGFloat x_scale;
		OXTGFloat y_scale;
	} cache;
	
	uint32_t references;
};

// IM-2013-08-14: [[ ResIndependence ]] pattern create / retain / release functions

bool OXTPatternCreate(const OXTGRaster &p_raster, OXTGFloat p_scale, OXTGImageFilter p_filter, OXTPatternRef &r_pattern)
{
	bool t_success;
	
	OXTPatternRef t_pattern;
	t_pattern = nil;
	
	t_success = OXTMemoryNew(t_pattern);
	
	OXTGImageRef t_image;
	t_image = nil;
	
	if (t_success)
		t_success = OXTGImageCreateWithRaster(p_raster, t_image);
	
	if (t_success)
	{
		t_pattern -> image = OXTGImageRetain(t_image);
		t_pattern -> transform = OXTGAffineTransformMakeScale(p_scale, p_scale);
		t_pattern -> filter = p_filter;
		t_pattern -> references = 1;
		
		r_pattern = t_pattern;
	}
	else
	{
		OXTMemoryDelete(t_pattern);
	}
	
	OXTGImageRelease(t_image);
	
	return t_success;
}

bool OXTPatternCreate(OXTImageRep *p_source, OXTGAffineTransform p_transform, OXTGImageFilter p_filter, OXTPatternRef &r_pattern)
{
	bool t_success;
	
	OXTPatternRef t_pattern;
	t_pattern = nil;
	
	t_success = OXTMemoryNew(t_pattern);
	
	if (t_success)
	{
		t_pattern->source = p_source->Retain();
		t_pattern->transform = p_transform;
		t_pattern->filter = p_filter;
		t_pattern->references = 1;
		
		r_pattern = t_pattern;
	}
	
	return t_success;
}

OXTPatternRef OXTPatternRetain(OXTPatternRef p_pattern)
{
	if (p_pattern == nil)
		return nil;
	
    p_pattern -> references += 1;
    
	return p_pattern;
}

void OXTPatternRelease(OXTPatternRef p_pattern)
{
	if (p_pattern == nil)
		return;
	
    p_pattern -> references -= 1;
    if (p_pattern -> references == 0)
    {
		OXTGImageRelease(p_pattern->image);
		OXTGImageRelease(p_pattern->cache.image);
		if (p_pattern->source != nil)
			p_pattern->source->Release();
		OXTMemoryDelete(p_pattern);
	}
}

bool OXTPatternIsOpaque(OXTPatternRef p_pattern)
{
	if (p_pattern == nil)
		return false;
	
	if (p_pattern->image != nil)
		return OXTGImageIsOpaque(p_pattern->image);
	
	/* TODO - determine if source rep is opaque */
	return false;
}

OXTGAffineTransform OXTPatternGetTransform(OXTPatternRef p_pattern)
{
    if (p_pattern == nil)
        return OXTGAffineTransformMakeIdentity();
    
    return p_pattern->transform;
}

OXTImageRep *OXTPatternGetSource(OXTPatternRef p_pattern)
{
    if (p_pattern == nil)
        return nil;
    
    return p_pattern->source;
}

bool OXTPatternGetGeometry(OXTPatternRef p_pattern, uint32_t &r_width, uint32_t &r_height)
{
	if (p_pattern == nil)
		return false;
	
	OXTGAffineTransform t_transform;
	t_transform = p_pattern->transform;
	
	uindex_t t_src_width, t_src_height;
	
	if (p_pattern->image != nil)
	{
		t_src_width = (uindex_t)OXTGImageGetWidth(p_pattern->image);
		t_src_height = (uindex_t)OXTGImageGetHeight(p_pattern->image);
	}
	else
	{
		if (!p_pattern->source->GetGeometry(t_src_width, t_src_height))
			return false;
	}
	
	
	OXTGRectangle t_rect;
	t_rect = OXTGRectangleApplyAffineTransform(OXTGRectangleMake(0, 0, t_src_width, t_src_height), t_transform);

	r_width = OXTRealToInteger<uint32_t>(ceilf(t_rect.size.width));
	r_height = OXTRealToInteger<uint32_t>(ceilf(t_rect.size.height));
	
	return true;
}

bool OXTPatternGetFilter(OXTPatternRef p_pattern, OXTGImageFilter &r_filter)
{
	if (p_pattern == nil)
		return false;

	r_filter = p_pattern->filter;

	return true;
}

bool OXTPatternLockForContextTransform(OXTPatternRef p_pattern, const OXTGAffineTransform &p_transform, OXTGImageRef &r_image, OXTGAffineTransform &r_pattern_transform)
{
	if (p_pattern == nil)
		return false;
	
	OXTGImageRef t_image;
	t_image = nil;
	
	OXTGImageFrame t_frame;
	
	OXTGAffineTransform t_transform;
	
	bool t_success = true;
	
	if (p_pattern->image != nil)
	{
		t_image = OXTGImageRetain(p_pattern->image);
		t_transform = p_pattern->transform;
	}
	else
	{
		OXTGAffineTransform t_combined;
		t_combined = OXTGAffineTransformConcat(p_pattern->transform, p_transform);
		
		OXTGFloat t_scale;
		t_scale = OXTGAffineTransformGetEffectiveScale(t_combined);
		
        bool t_locked;
		t_locked = p_pattern->source->LockImageFrame(0, t_scale, t_frame);
		
		t_success = t_locked;
		
		if (t_success)
		{
			t_transform = OXTGAffineTransformMakeScale(1.0f / t_frame.x_scale, 1.0f / t_frame.y_scale);
			
			if (!OXTGAffineTransformIsRectangular(p_pattern->transform))
			{
				if (p_pattern->cache.x_scale != t_frame.x_scale || p_pattern->cache.y_scale != t_frame.y_scale)
				{
					OXTGImageRelease(p_pattern->cache.image);
					p_pattern->cache.image = nil;
				}
				if (p_pattern->cache.image == nil)
				{
					OXTImageBitmap *t_bitmap;
					t_bitmap = nil;
					
					OXTGAffineTransform t_copy_transform;
					t_copy_transform = OXTGAffineTransformConcat(p_pattern->transform, t_transform);
					t_copy_transform = OXTGAffineTransformConcat(OXTGAffineTransformInvert(t_transform), t_copy_transform);
					
					t_success = OXTImageBitmapCreateWithTransformedOXTGImage(t_frame.image, t_copy_transform, p_pattern->filter, nil, t_bitmap);
					
					if (t_success)
						t_success = OXTImageBitmapCopyAsOXTGImageAndRelease(t_bitmap, true, t_image);
					
					if (t_success)
					{
						p_pattern->cache.image = t_image;
						p_pattern->cache.transform = t_transform;
						p_pattern->cache.x_scale = t_frame.x_scale;
						p_pattern->cache.y_scale = t_frame.y_scale;
					}
					
					OXTImageFreeBitmap(t_bitmap);
				}
				
				if (t_success)
				{
					t_image = OXTGImageRetain(p_pattern->cache.image);
					t_transform = p_pattern->cache.transform;
				}
			}
			else
			{
				// return image & transform scaled for image density
				t_transform = OXTGAffineTransformConcat(p_pattern->transform, t_transform);
				
				t_image = OXTGImageRetain(t_frame.image);
			}
            if (t_locked)
                p_pattern->source->UnlockImageFrame(0, t_frame);
		}
	}
	
	if (t_success)
	{
		r_image = t_image;
		r_pattern_transform = t_transform;
	}
	
	return t_success;
}

void OXTPatternUnlock(OXTPatternRef p_pattern, OXTGImageRef p_locked_image)
{
	if (p_pattern == nil)
		return;
	
    OXTGImageRelease(p_locked_image);
}

////////////////////////////////////////////////////////////////////////////////
