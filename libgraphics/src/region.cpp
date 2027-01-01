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

#include "graphics.h"
#include "graphics-internal.h"

////////////////////////////////////////////////////////////////////////////////


////////////////////////////////////////////////////////////////////////////////

bool OXTGRegionCreate(OXTGRegionRef &r_region)
{
	bool t_success;
	t_success = true;
	
	OXTGRegionRef t_region;
	t_region = nil;
	
	if (t_success)
		t_success = OXTMemoryCreate(t_region);

	if (t_success)
		r_region = t_region;
	else
		OXTGRegionDestroy(t_region);
	
	return t_success;
}

void OXTGRegionDestroy(OXTGRegionRef p_region)
{
	if (p_region == nil)
		return;
	
	OXTMemoryDestroy(p_region);
}

//////////

bool OXTGRegionIsEmpty(OXTGRegionRef p_region)
{
	return p_region == nil || p_region->region.isEmpty();
}

//////////

OXTGIntegerRectangle OXTGRegionGetBounds(OXTGRegionRef p_region)
{
	if (p_region == nil)
		return OXTGIntegerRectangleMake(0, 0, 0, 0);
	
	SkIRect t_irect;
	t_irect = p_region->region.getBounds();
	
	return OXTGIntegerRectangleMake(t_irect.x(), t_irect.y(), t_irect.width(), t_irect.height());
}

//////////

bool OXTGRegionSetEmpty(OXTGRegionRef p_region)
{
	if (p_region == nil)
		return false;
	
	p_region->region.setEmpty();
	
	return true;
}

bool OXTGRegionSetRect(OXTGRegionRef p_region, const OXTGIntegerRectangle &p_rect)
{
	if (p_region == nil)
		return false;
	
	p_region->region.setRect(p_rect.origin.x, p_rect.origin.y, p_rect.origin.x + p_rect.size.width, p_rect.origin.y + p_rect.size.height);
	
	return true;
}

bool OXTGRegionSetRegion(OXTGRegionRef p_region, OXTGRegionRef p_other)
{
	if (p_region == nil || p_other == nil)
		return false;
	
	p_region->region.setRegion(p_other->region);
	
	return true;
}

//////////

bool OXTGRegionAddRect(OXTGRegionRef p_region, const OXTGIntegerRectangle &p_rect)
{
	if (p_region == nil)
		return false;
	
	p_region->region.op(p_rect.origin.x, p_rect.origin.y, p_rect.origin.x + p_rect.size.width, p_rect.origin.y + p_rect.size.height, SkRegion::kUnion_Op);
	
	return true;
}

bool OXTGRegionAddRegion(OXTGRegionRef p_region, OXTGRegionRef p_other)
{
	if (p_region == nil || p_other == nil)
		return false;
	
	p_region->region.op(p_other->region, SkRegion::kUnion_Op);
	
	return true;
}

bool OXTGRegionIntersectRect(OXTGRegionRef p_region, const OXTGIntegerRectangle &p_rect)
{
	if (p_region == nil)
		return false;
	
	p_region->region.op(p_rect.origin.x, p_rect.origin.y, p_rect.origin.x + p_rect.size.width, p_rect.origin. y + p_rect.size.height, SkRegion::kIntersect_Op);
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTGRegionTranslate(OXTGRegionRef p_region, int32_t p_dx, int32_t p_dy)
{
	if (p_region == nil)
		return false;
	
	p_region->region.translate(p_dx, p_dy);
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTGRegionIterate(OXTGRegionRef p_region, OXTGRegionIterateCallback p_callback, void *p_context)
{
	if (p_region == nil)
		return false;

	bool t_success;
	t_success = true;
	
	SkRegion::Iterator t_iterator(p_region->region);
	
	while (t_success && !t_iterator.done())
	{
		const SkIRect &t_rect = t_iterator.rect();
		t_success = p_callback(p_context, OXTGIntegerRectangleMake(t_rect.x(), t_rect.y(), t_rect.width(), t_rect.height()));
		t_iterator.next();
	}
	
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

struct OXTGRegionCopyWithTransformIterateContext
{
	OXTGRegionRef region;
	OXTGAffineTransform transform;
};

bool OXTGRegionCopyWithTransformIterateCallback(void *p_context, const OXTGIntegerRectangle &p_rect)
{
	OXTGRegionCopyWithTransformIterateContext *t_context;
	t_context = static_cast<OXTGRegionCopyWithTransformIterateContext*>(p_context);
	
	return OXTGRegionAddRect(t_context->region, OXTGIntegerRectangleGetTransformedBounds(p_rect, t_context->transform));
}

bool OXTGRegionCopyWithTransform(OXTGRegionRef p_region, const OXTGAffineTransform &p_transform, OXTGRegionRef &r_copy)
{
	if (p_region == nil)
		return false;
	
	OXTGRegionRef t_copy;
	t_copy = nil;
	
	if (!OXTGRegionCreate(t_copy))
		return false;
	
	if (OXTGAffineTransformIsRectangular(p_transform))
	{
		OXTGRegionCopyWithTransformIterateContext t_context;
		t_context.region = t_copy;
		t_context.transform = p_transform;
		
		if (OXTGRegionIterate(p_region, OXTGRegionCopyWithTransformIterateCallback, &t_context))
		{
			r_copy = t_copy;
			return true;
		}
		else
		{
			OXTGRegionDestroy(t_copy);
			return false;
		}
	}
	else
	{
		SkMatrix t_matrix;
		OXTGAffineTransformToSkMatrix(p_transform, t_matrix);
		
		SkPath t_path;
		p_region->region.getBoundaryPath(&t_path);
		t_path.transform(t_matrix);
		
		SkRect t_bounds;
		t_bounds = t_path.getBounds();
		
		SkRegion t_clip;
		t_clip.setRect(OXTRealToInteger<int32_t>(floorf(t_bounds.left())), OXTRealToInteger<int32_t>(floorf(t_bounds.top())), OXTRealToInteger<int32_t>(ceilf(t_bounds.right())), OXTRealToInteger<int32_t>(ceilf(t_bounds.bottom())));
		
		t_copy->region.setPath(t_path, t_clip);
        
        r_copy = t_copy;
		
		return true;
	}
}

////////////////////////////////////////////////////////////////////////////////
