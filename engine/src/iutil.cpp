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
#include "util.h"
#include "dispatch.h"
#include "stack.h"
#include "stacklst.h"
#include "sellst.h"
#include "undolst.h"
#include "image.h"
#include "uidc.h"

#include "oxtio.h"

#include "globals.h"
#include "scriptresult.h"
#include "scrollmessages.h"
#include "clipboard.h"
#include "variable.h"
#include "templateobjects.h"
#include "cursors.h"
#include "interface-settings.h"

#include "context.h"
#include "packed.h"

#include "iquantization.h"
#include "nomemory.h"

void OXTImage::init()
{
	brush.image = spray.image = eraser.image = nil;

	OXTImage *im;
	if ((im = (OXTImage *)OXTdispatcher->getobjid(CT_IMAGE, 108)) != NULL)
		im->createbrush(P_BRUSH);
	else
		OXTTemplatesGetImage()->createbrush(P_BRUSH);
	if ((im = (OXTImage *)OXTdispatcher->getobjid(CT_IMAGE, 102)) != NULL)
		im->createbrush(P_ERASER);
	else
		OXTTemplatesGetImage()->createbrush(P_ERASER);
	if ((im = (OXTImage *)OXTdispatcher->getobjid(CT_IMAGE, 134)) != NULL)
		im->createbrush(P_SPRAY);
	else
		OXTTemplatesGetImage()->createbrush(P_SPRAY);
}

void OXTImage::shutdown()
{
	OXTGImageRelease(brush.image);
	OXTGImageRelease(spray.image);
	OXTGImageRelease(eraser.image);
}

////////////////////////////////////////////////////////////////////////////////

OXTImageNeed::OXTImageNeed(OXTObject *p_object) :
  m_object(p_object->GetHandle()),
  m_prev(nil),
  m_next(nil)
{
}

OXTImageNeed::~OXTImageNeed()
{
}

void OXTImageNeed::Add(OXTImageNeed *&x_head)
{
	if (x_head != nil)
		x_head->m_prev = this;
	m_next = x_head;
	m_prev = nil;
	x_head = this;
}

void OXTImageNeed::Remove(OXTImageNeed *&x_head)
{
	if (m_next != nil)
		m_next->m_prev = m_prev;
	if (m_prev != nil)
		m_prev->m_next = m_next;

	if (this == x_head)
		x_head = m_next;

	m_next = m_prev = nil;
}

OXTObject *OXTImageNeed::GetObject()
{
	if (m_object.IsValid())
        return m_object;
    else
        return nil;
}

OXTImageNeed *OXTImageNeed::GetNext()
{
	return m_next;
}

//////////

void OXTImage::addneed(OXTObject *p_object)
{
	OXTImageNeed *t_need = m_needs;

	while (t_need != nil)
	{
		OXTImageNeed *t_next = t_need->GetNext();
		OXTObject *t_obj = t_need->GetObject();
		if (t_obj == nil)
		{
			// remove from list
			t_need->Remove(m_needs);
			delete t_need;
		}
		else if (p_object == t_obj)
		{
			if (t_need != m_needs)
			{
				// move to head of list
				t_need->Remove(m_needs);
				t_need->Add(m_needs);
			}
			return;
		}

		t_need = t_next;
	}

	// not found - create new need & add to list
	t_need = new (nothrow) OXTImageNeed(p_object);
	OXTMust(t_need != nil);
	t_need->Add(m_needs);
}

void OXTImage::notifyneeds(bool p_deleting)
{
	if (m_needs == nil || !m_tells_needs)
		return;

	// (A field that lays its text out anew can scroll. A handler of that can delete the
	// image, or make another object show it)
	OXTScrollMessagesBecauseOf t_because(p_deleting ? nil : this);
	OXTScrollMessagesWait t_wait;

	OXTImageNeed *t_need = m_needs;
	while (t_need != nil)
	{
		OXTImageNeed *t_next = t_need->GetNext();
		OXTObject *t_obj = t_need->GetObject();
		if (t_obj == nil || !t_obj->imagechanged(this, p_deleting) || p_deleting)
		{
			// remove from list
			t_need->Remove(m_needs);
			delete t_need;
		}
		t_need = t_next;
	}
}

//////////

OXTGImageFilter OXTImage::resizequalitytoimagefilter(uint8_t p_quality)
{
    // MM-2014-05-29: [[ Bug 12382 ]] Temporarily reverted the box filter back to none to improve perfromace on non-Mac platforms.
	switch (p_quality)
	{
        case INTERPOLATION_NEAREST:
            return kOXTGImageFilterNone;

        case INTERPOLATION_BOX:
            return kOXTGImageFilterNone;

		case INTERPOLATION_BILINEAR:
            return kOXTGImageFilterMedium;

		case INTERPOLATION_BICUBIC:
            return kOXTGImageFilterHigh;

		default:
			return kOXTGImageFilterNone;
	}
}

//////////

Boolean OXTImage::noblack()
{
	uint4 i = ncolors;
	while (i--)
		if (colors[i].red == 0 && colors[i].green == 0 && colors[i].blue == 0)
			return False;
	return True;
}

void OXTImage::cutimage()
{
	// OXT-Beyond: what is cut has to be on the clipboard before it goes
	if (!copyimage())
	{
		OXTScriptResultSet("can't write to clipboard");
		return;
	}
	
	if (convert_to_mutable())
	{
		static_cast<OXTMutableImageRep*>(m_rep)->cutoutsel();
	}
	// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
	layer_redrawall();
}

bool OXTImage::copyimage()
{
	OXTAutoDataRef t_image_data;
	
	if (isediting())
	{
		OXTImageBitmap *t_bitmap = nil;
		if (static_cast<OXTMutableImageRep*>(m_rep)->copy_selection(t_bitmap))
			OXTImageCreateClipboardData(t_bitmap, &t_image_data);
		OXTImageFreeBitmap(t_bitmap);
	}
	else
		getclipboardtext(&t_image_data);
	
	if (*t_image_data == NULL)
	{
		// (What there was no memory for can't be cut: it is nowhere else)
		if (!OXTNoMemoryIsWhy())
			return true;

		OXTNoMemoryTellScript();
		return false;
	}
	
    // Clear the clipboard and add the image to it, as one change: other
    // programs can put something else on a clipboard that is empty.
    OXTClipboard::AutoLock t_lock(OXTClipboard::GetSystemClipboard(), true);
    OXTClipboard::GetSystemClipboard()->Clear();
    OXTClipboard::GetSystemClipboard()->AddImage(*t_image_data);
    return t_lock.Unlock();
}

void OXTImage::delimage()
{
	if (convert_to_mutable())
	{
		static_cast<OXTMutableImageRep*>(m_rep)->cutoutsel();
	}
	// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
	layer_redrawall();
}

void OXTImage::selimage()
{
	// (The whole picture is selected, at the size that the image has now: what is being
	// drawn or selected in one of another size ends)
	if (isediting() && !iseditingtosize())
	{
		canceldraw();
		endsel();
	}

	if (convert_to_mutable())
	{
		static_cast<OXTMutableImageRep*>(m_rep)->selimage();
	}
}

void OXTImage::flipsel(Boolean p_horizontal)
{
	if (convert_to_mutable())
	{
		static_cast<OXTMutableImageRep*>(m_rep)->flipsel(p_horizontal);
	}
}

void OXTImage::rotatesel(int16_t p_angle)
{
	// (Without a selection it is the whole picture too)
	if (isediting() && !iseditingtosize())
		canceldraw();

	if (convert_to_mutable())
	{
		static_cast<OXTMutableImageRep*>(m_rep)->rotatesel(p_angle);
	}
}

void OXTImage::pasteimage(OXTImage *clipimage)
{
	if (convert_to_mutable())
	{
		OXTImageBitmap *t_bitmap = nil;
		if (clipimage->lockbitmap(t_bitmap, false))
		{
			static_cast<OXTMutableImageRep*>(m_rep)->pasteimage(t_bitmap);
		}
		clipimage->unlockbitmap(t_bitmap);
	}
}

void OXTImage::compute_gravity(OXTRectangle &trect, int2 &xorigin, int2 &yorigin)
{
	uint16_t t_width, t_height;
	t_width = m_current_width;
	t_height = m_current_height;

	trect = rect;
	xorigin = yorigin = 0;
	if (rect.width != t_width)
	{
		if (state & CS_SIZEL)
		{
			if (rect.width > t_width)
				trect.x = rect.x + rect.width - t_width;
			else
				xorigin = t_width - rect.width;
		}
		trect.width = OXTU_min(t_width, rect.width);
	}
	if (rect.height != t_height)
	{
		if (state & CS_SIZET)
		{
			if (rect.height > t_height)
				trect.y = rect.y + rect.height - t_height;
			else
				yorigin = t_height - rect.height;
		}
		trect.height = OXTU_min(t_height, rect.height);
	}

    //OXTLog("compute gravity: rect(%d,%d,%d,%d) x(%d) y(%d)", trect.x, trect.y, trect.width, trect.height, xorigin, yorigin);
}

void OXTImage::crop(OXTRectangle *newrect)
{
	OXTScrollMessagesWait t_wait;

	OXTRectangle oldrect;
	if (newrect != NULL)
	{
		oldrect = rect;
		rect.width = OXTU_max(newrect->width, 1);
		rect.height = OXTU_max(newrect->height, 1);
	}

	if (m_rep == nil || m_rep->GetType() == kOXTImageRepVector)
		return;

	OXTRectangle trect;
	int2 xorigin, yorigin;
	if (!newrect)
	{
		compute_gravity(trect, xorigin, yorigin);
		trect.x -= rect.x;
		trect.y -= rect.y;
	}
	else
	{
		trect.x = trect.y = xorigin = yorigin = 0;
		if (newrect->x > rect.x)
			xorigin = newrect->x - rect.x;
		else
			trect.x = rect.x - newrect->x;
		if (newrect->y > rect.y)
			yorigin = newrect->y - rect.y;
		else
			trect.y = rect.y - newrect->y;
		trect.width = newrect->width;
		trect.height = newrect->height;
	}

	OXTImageBitmap *t_bitmap = nil;
	OXTImageBitmap *t_cropimage = nil;

	bool t_is_cropped = lockbitmap(t_bitmap, false, false) &&
		OXTImageBitmapCreate(rect.width, rect.height, t_cropimage);
	if (t_is_cropped)
	{
		if (rect.width > t_bitmap->width || rect.height > t_bitmap->height || newrect)
			OXTImageBitmapClear(t_cropimage);

		OXTImageBitmapCopyRegionToBitmap(t_bitmap, t_cropimage, xorigin, yorigin, trect.x, trect.y, trect.width, trect.height);
	}

	unlockbitmap(t_bitmap);

	// (A picture that can't be held as it is to be compressed stays at its old size, and is shown
	// at the new one)
	if (t_is_cropped && !setbitmap(t_cropimage, 1.0))
		t_is_cropped = !OXTNoMemoryIsWhy();

	if (!t_is_cropped)
	{
		OXTOrTellIfNoMemory(false);
		OXTImageFreeBitmap(t_cropimage);
		if (newrect)
			rect = oldrect;
		return;
	}
	
	// PM-2015-07-13: [[ Bug 15590 ]] Fix memory leak
	OXTImageFreeBitmap(t_cropimage);

	uint32_t t_pixwidth, t_pixheight;
	getgeometry(t_pixwidth, t_pixheight);
	if (xhot == (int32_t)t_pixwidth >> 1)
		xhot = rect.width >> 1;
	if (yhot == (int32_t)t_pixheight >> 1)
		yhot = rect.height >> 1;

	if (newrect)
	{
		rect.x = newrect->x;
		rect.y = newrect->y;
		// MW-2011-08-18: [[ Layers ]] Notify of changed rect and invalidate.
		layer_rectchanged(oldrect, true);
	}
}

// Rotate the image by the number of degrees stored in the 'angle' field
// of the object.
//
// Rotation should occur around the centre of the image. In particular, 
// 'the location' of the image should not change.
// If the image's lock location is set, then the rotated image should be
// cropped to the existing bounds.
//
// If the lock location of the image is not set, then the final bounds of
// the image should be small enough to completely cover the colored part
// of the image, but large enough to maintain the same pixel centre.
//

// OXT-Beyond: A turned image that has the size of its turned picture goes where
//   rotate_transform brings it back from. It went to the same middle, rounded in
//   another way, so when one of the two sizes was odd and the other even the image
//   ended a pixel beside: one with alwaysBuffer on moved each time its card was
//   opened, and every one each time that its filename or its text was set.
void OXTCalculateRotatedGeometry(uint32_t p_width, uint32_t p_height, int32_t p_angle, uint32_t &r_width, uint32_t &r_height)
{
	real8 t_angle = p_angle * M_PI / 180.0;
	real8 t_cos = cos(t_angle);
	real8 t_sin = sin(t_angle);

	r_width = (uint32_t)ceil(p_width * fabs(t_cos) + p_height * fabs(t_sin));
	r_height = (uint32_t)ceil(p_width * fabs(t_sin) + p_height * fabs(t_cos));
}

void OXTImage::takepicturesize(uint32_t p_width, uint32_t p_height)
{
	uint32_t t_turned_width, t_turned_height;
	OXTCalculateRotatedGeometry(p_width, p_height, angle, t_turned_width, t_turned_height);

	if (angle != 0 && t_turned_width == rect.width && t_turned_height == rect.height)
	{
		int2 t_diff;
		t_diff = p_width - rect.width;
		rect.x -= (t_diff >> 1) + (t_diff & 0x1 ? p_width & 1 : 0);
		t_diff = p_height - rect.height;
		rect.y -= (t_diff >> 1) + (t_diff & 0x1 ? p_height & 1 : 0);
	}
	else
	{
		rect.x += (rect.width - p_width) >> 1;
		rect.y += (rect.height - p_height) >> 1;
	}

	rect.width = p_width;
	rect.height = p_height;
}

void OXTImage::rotate_transform(int32_t p_angle)
{
	uint32_t t_src_width = rect.width, t_src_height = rect.height;
	// (With no picture they are what they are)
	getsourcegeometry(t_src_width, t_src_height);
	
	uint32_t t_trans_width = t_src_width;
	uint32_t t_trans_height = t_src_height;

	// IM-2013-04-22: [[ BZ 10858 ]] A transformed rep is needed if the angle is non-zero,
	// or the rect is locked and doesn't match the source dimensions.
	// MW-2013-10-25: [[ Bug 11300 ]] Additionally a transform is needed if flipped on
	//   either axis.
	if (p_angle == 0 && !(getflag(F_LOCK_LOCATION) && (t_src_width != rect.width || t_src_height != rect.height)) && !m_flip_x && !m_flip_y)
		m_has_transform = false;
	else
	{
		m_has_transform = true;

		OXTCalculateRotatedGeometry(t_src_width, t_src_height, p_angle, t_trans_width, t_trans_height);

		OXTGAffineTransform t_transform = OXTGAffineTransformMakeTranslation(-(int32_t)t_src_width / 2.0, -(int32_t)t_src_height / 2.0);
		t_transform = OXTGAffineTransformPreRotate(t_transform, -p_angle);
		
		// MW-2013-10-25: [[ Bug 11300 ]] If needed, flip the transform appropriately.
		if (m_flip_x || m_flip_y)
			t_transform = OXTGAffineTransformPreScale(t_transform, m_flip_x ? -1.0f : 1.0f, m_flip_y ? -1.0f : 1.0f);
		
		t_transform = OXTGAffineTransformPreTranslate(t_transform, t_trans_width / 2.0, t_trans_height / 2.0);
		
		if (getflag(F_LOCK_LOCATION))
		{
			t_transform = OXTGAffineTransformPreScale(t_transform, rect.width / (OXTGFloat)t_trans_width, rect.height / (OXTGFloat)t_trans_height);
			t_trans_width = rect.width;
			t_trans_height = rect.height;
		}
		
		// MM-2013-09-16: [[ Bug 11179 ]] Make sure we store the transform.
		m_transform = t_transform;
	}

	if (t_trans_width != rect.width || t_trans_height != rect.height)
	{
		int2 diff = rect.width - t_trans_width;
		rect.x += (diff >> 1) + (diff & 0x1 ? rect.width & 1 : 0);
		diff = rect.height - t_trans_height;
		rect.y += (diff >> 1) + (diff & 0x1 ? rect.height & 1 : 0);
		rect.width = t_trans_width;
		rect.height = t_trans_height;
	}
}

void OXTImage::resize_transform()
{
	uint32_t t_src_width = rect.width, t_src_height = rect.height;
	// (With no picture they are what they are)
	getsourcegeometry(t_src_width, t_src_height);
	
	// MW-2013-10-25: [[ Bug 11300 ]] Additionally a transform is needed if flipped on
	//   either axis.
	if (rect.width == t_src_width && rect.height == t_src_height && !m_flip_x && !m_flip_y)
		m_has_transform = false;
	else
	{
		m_has_transform = true;
		
		OXTGAffineTransform t_transform;

		// MW-2013-10-25: [[ Bug 11300 ]] If needed, flip the transform appropriately.
		if (m_flip_x || m_flip_y)
		{
			t_transform = OXTGAffineTransformMakeTranslation(-(signed)t_src_width / 2.0f, -(signed)t_src_height / 2.0f);
			t_transform = OXTGAffineTransformPreScale(t_transform, m_flip_x ? -1.0f : 1.0f, m_flip_y ? -1.0f : 1.0f);
			t_transform = OXTGAffineTransformPreTranslate(t_transform, t_src_width / 2.0, t_src_height / 2.0);
		}
		else
			t_transform = OXTGAffineTransformMakeIdentity();
		
		m_transform = OXTGAffineTransformPreScale(t_transform, rect.width / (OXTGFloat)t_src_width, rect.height / (OXTGFloat)t_src_height);
	}
}

// MW-2013-05-25: [[ Bug 11300 ]] This applies the flip transform if needed.
void OXTImage::flip_transform()
{
	uint32_t t_src_width = rect.width, t_src_height = rect.height;
	// (With no picture they are what they are)
	getsourcegeometry(t_src_width, t_src_height);
	
	if (!m_flip_x && !m_flip_y)
		m_has_transform = false;
	else
	{
		m_has_transform = true;
		
		m_transform = OXTGAffineTransformMakeTranslation(-(signed)t_src_width / 2.0, -(signed)t_src_height / 2.0);
		m_transform = OXTGAffineTransformPreScale(m_transform, m_flip_x ? -1.0f : 1.0f, m_flip_y ? -1.0f : 1.0f);
		m_transform = OXTGAffineTransformPreTranslate(m_transform, t_src_width / 2.0, t_src_height / 2.0);
	}	
}

void OXTImage::createbrush(Properties which)
{
	// (Nothing is painted with a brush that has no picture)
	OXTGImageRef t_image = nil;
	OXTOrTellIfNoMemory(decompressbrush(t_image));
	OXTBrush t_brush;
	t_brush.image = t_image;
	t_brush.xhot = xhot;
	t_brush.yhot = yhot;

	uint2 index;
	switch (which)
	{
	case P_BRUSH:
		OXTGImageRelease(brush.image);
		brush = t_brush;
		index = PI_BRUSH;
		break;
	case P_SPRAY:
		OXTGImageRelease(spray.image);
		spray = t_brush;
		index = PI_SPRAY;
		break;
	case P_ERASER:
		OXTGImageRelease(eraser.image);
		eraser = t_brush;
		index = PI_ERASER;
		break;
	default:
		index = 0;
		break;
	}

	if (t_image)
	{
		OXTCursorsSetStandard(index, nil);
		OXTCursorsSetStandard(index, createcursor());
	}
}

OXTBrush *OXTImage::getbrush(Tool p_which)
{
	switch (p_which)
	{
	case T_BRUSH:
		return &brush;
	case T_SPRAY:
		return &spray;
	case T_ERASER:
		return &eraser;
	default:
		return nil;
	}
}

// This method makes the best cursor it can out of the image's current bits.
//
// First of all, if the image is larger than the maximum cursor size of the
// desktop, the it scales the image down to fit - preserving aspect ratio.
//
// If the desktop supports color, alpha-blended cursors it then uses the
// resulting image.
//
// If the desktop only supports bi-level color cursors, it computes an optimal
// two color palette and dithers the image down. If the desktop only supports
// black and white curors, it dithers the image to monochrome.
//
// Finally, any alpha mask is dithered to a 1-bit mask and the resulting image
// use as the cursor.
//
extern bool OXTImageDitherAlphaInPlace(OXTImageBitmap *p_bitmap);
OXTCursorRef OXTImage::createcursor()
{
	OXTHiddenImagesAreOpened t_opened;
	OXTCursorRef t_cursor;
	int32_t t_xhot, t_yhot;
	
	openimage();

	int32_t t_width, t_height;
	t_width = rect . width;
	t_height = rect . height;

	// if the cursor cannot have color or it cannot have alpha then we need to transform
	// the original color image
	const OXTCursorSupport& t_support = OXTCursorsGetSupport();
	bool t_premultiply = t_support . alpha && t_support . color;

	OXTImageBitmap *t_bitmap = nil;
	OXTImageBitmap *t_cursor_bitmap = nil;
	OXTOrTellIfNoMemory(lockbitmap(t_bitmap, t_premultiply) && OXTImageCopyBitmap(t_bitmap, t_cursor_bitmap));
	unlockbitmap(t_bitmap);

	closeimage();

	// OXT-Beyond: an image with no picture makes no cursor. Scaling it down to
	// the largest size of a cursor, or taking its colors away where cursors
	// have none, crashed the engine.
	if (t_cursor_bitmap == nil)
		return nil;
	
	int32_t t_largest_side;
	t_largest_side = OXTMax(t_width, t_height);

	if (t_largest_side > t_support . largest)
	{
		t_width = t_support . largest * t_width / t_largest_side;
		t_height = t_support . largest * t_height / t_largest_side;
		t_xhot = t_support . largest * xhot / t_largest_side;
		t_yhot = t_support . largest * yhot / t_largest_side;

		OXTImageBitmap *t_scaled = nil;
		bool t_is_scaled = OXTImageScaleBitmap(t_cursor_bitmap, t_width, t_height, INTERPOLATION_NEAREST, t_scaled);
		OXTImageFreeBitmap(t_cursor_bitmap);
		if (!t_is_scaled)
		{
			OXTOrTellIfNoMemory(false);
			return nil;
		}
		t_cursor_bitmap = t_scaled;
	}
	else
	{
		t_xhot = xhot;
		t_yhot = yhot;
	}

	// IM-2013-11-11: [[ RefactorGraphics ]] Check if image has alpha before dithering
	bool t_has_alpha;
	OXTImageBitmapHasTransparency(t_cursor_bitmap, t_has_alpha);

	// If the alpha mask is present, and cursors cannot have alpha then dither
	// the mask down.
	if (t_has_alpha && !t_support . alpha)
		// IM-2013-11-11: [[ RefactorGraphics ]] Replace copy operation with in-place version
		// as the bitmap has already been copied from the source image.
		OXTOrTellIfNoMemory(OXTImageDitherAlphaInPlace(t_cursor_bitmap));

	// If the cursor cannot be color, then we must reduce the colors of the image.
	if (!t_support . color)
	{
		OXTColor t_palette[2];
		OXTColor *t_colors;
        // SN-2015-06-02: [[ CID 90611 ]] Initialise t_colors
        t_colors = NULL;
        
		if (!t_support . black_and_white)
			OXTImageGenerateOptimalPaletteWithWeightedPixels(t_cursor_bitmap, 2, t_colors);
		else
		{
			t_colors = t_palette;
			t_palette[0] . red = t_palette[0] . green = t_palette[0] . blue = 0;
			t_palette[1] . red = t_palette[1] . green = t_palette[1] . blue = 0xffff;
		}

		OXTImageIndexedBitmap *t_indexed = nil;
		OXTImageBitmap *t_reduced = nil;
		bool t_is_reduced = t_colors != NULL &&
			OXTImageQuantizeImageBitmap(t_cursor_bitmap, t_colors, 2, true, true, t_indexed) &&
			OXTImageConvertIndexedToBitmap(t_indexed, t_reduced);
		OXTImageFreeBitmap(t_cursor_bitmap);
		OXTImageFreeIndexedBitmap(t_indexed);

		if (t_colors != t_palette)
			OXTMemoryDeleteArray(t_colors);

		if (!t_is_reduced)
		{
			OXTOrTellIfNoMemory(false);
			return nil;
		}
		t_cursor_bitmap = t_reduced;
	}

	// Create the cursor
	t_cursor = OXTscreen -> createcursor(t_cursor_bitmap, t_xhot, t_yhot);

	// Destroy the transient bitmaps we needed
	OXTImageFreeBitmap(t_cursor_bitmap);

	return t_cursor;
}

OXTCursorRef OXTImage::getcursor(bool p_is_default)
{
	if (p_is_default)
	{
		OXTCursorsForget(defaultcursor);

		if (defaultcursor != nil)
			OXTscreen -> freecursor(defaultcursor);

		defaultcursor = createcursor();

		return defaultcursor;
	}

	OXTCursorsForget(cursor);

	if (cursor != nil)
		OXTscreen -> freecursor(cursor);

	cursor = createcursor();
	
	return cursor;
}

bool OXTImage::createpattern(OXTPatternRef &r_image)
{
	bool t_success = true;

	OXTImageBitmap *t_bitmap = nil;
	OXTImageBitmap *t_blank = nil;

	OXTPatternRef t_pattern;
	t_pattern = nil;

	openimage();

	if (m_rep == nil)
	{
		// create blank bitmap;
		t_success = OXTImageBitmapCreate(rect.width, rect.height, t_blank);
		if (t_success)
		{
			OXTImageBitmapClear(t_blank);
			t_bitmap = t_blank;

			OXTGRaster t_raster;
			t_raster = OXTImageBitmapGetOXTGRaster(t_bitmap, true);
			
			// IM-2013-08-14: [[ ResIndependence ]] Wrap image in OXTPattern with scale factor
			t_success = OXTPatternCreate(t_raster, 1.0, getimagefilter(), t_pattern);
		}
	}
	else
	{
		// IM-2014-05-13: [[ HiResPatterns ]] Rather than create a pattern with a static bitmap image,
		// we can now supply the source rep and the image transform to enable density-mapped patterns
		apply_transform();
		t_success = OXTPatternCreate(m_rep, m_has_transform ? m_transform : OXTGAffineTransformMakeIdentity(), getimagefilter(), t_pattern);
	}

	if (t_blank != nil)
		OXTImageFreeBitmap(t_blank);

	closeimage();
	
	if (t_success)
		r_image = t_pattern;

	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

void OXTImage::setframe(int32_t p_newframe)
{
	// MW-2013-03-12: [[ Bug ]] Make sure we check we have a parent (an OXTImage can have its frame set on
	//   startup via the templateImage which has no parent).
	OXTStack *t_stack;
	t_stack = getstack();
	if (t_stack != nil && t_stack->getstate(CS_EFFECT))
		return;

	uindex_t t_framecount = 0;
	if (m_rep != nil)
		t_framecount = m_rep->GetFrameCount();

	// IM-2013-03-11: [[ BZ 10723 ]] if there is no image data or there is only one frame then currentframe should be zero
	if (t_framecount <= 1)
	{
		currentframe = 0;
		return;
	}

	if (p_newframe < 0)
		p_newframe = 0;
	else if ((uindex_t)p_newframe >= t_framecount)
		p_newframe = t_framecount - 1;

	if (p_newframe == currentframe)
		return;

	currentframe = p_newframe;

	notifyneeds(false);

	// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
	// MW-2011-11-15: [[ Bug 9863 ]] Only invalidate the whole object if it has an
	//   owner!
	if (parent)
		layer_redrawall();
	}

void OXTImage::advanceframe()
{
	uindex_t t_framecount = 0;
	if (m_rep != nil)
		t_framecount = m_rep->GetFrameCount();

	if (t_framecount <= 1)
		return;

	int32_t t_newframe = currentframe + (((state & CS_REVERSE) == 0) ? 1 : -1);

	if (t_newframe < 0 || (uindex_t)t_newframe >= t_framecount)
	{
		if (irepeatcount > 0)
			irepeatcount--;

		if (irepeatcount == 0)
			return;

		if (flags & F_PALINDROME_FRAMES)
		{
			if (state & CS_REVERSE)
				t_newframe = 1;
			else
				t_newframe = t_framecount - 2;
			state ^= CS_REVERSE;
		}
		else
		{
			if (state & CS_REVERSE)
				t_newframe = t_framecount - 1;
			else
				t_newframe = 0;
		}
	}

	setframe(t_newframe);
}

////////////////////////////////////////////////////////////////////////////////

void OXTImage::resetimage()
{
	if (m_rep != nil)
	{
		uint32_t t_width, t_height;
		getgeometry(t_width, t_height);
		OXTRectangle t_old_rect;
		t_old_rect = rect;
		if (t_width != rect.width || t_height != rect.height)
		{
			if ((flags & F_LOCK_LOCATION) == 0)
				takepicturesize(t_width, t_height);
		}

		// MW-2011-09-12: [[ Redraw ]] If the rect has changed then notify the layer.
		//   (note we have to check 'parent' as at the moment OXTImage is used for
		//    the rb* icons which are unowned!).
		if (parent && !OXTU_equal_rect(t_old_rect, rect))
			layer_rectchanged(t_old_rect, false);

		if (m_rep->GetFrameCount() > 1)
		{
			if ((flags & F_REPEAT_COUNT) == 0)
				repeatcount = -1;
			irepeatcount = repeatcount;
			state |= CS_DO_START;
		}
	}

	if (parent)
		layer_redrawall();
}

////////////////////////////////////////////////////////////////////////////////

bool OXTImageCreateClipboardData(OXTImageBitmap *p_bitmap, OXTDataRef &r_data)
{
	bool t_success = true;
	
	IO_handle t_stream = nil;
	
	void *t_bytes = nil;
	uindex_t t_byte_count = 0;
	
	t_success = nil != (t_stream = OXTS_fakeopenwrite());
	
	if (t_success)
		t_success = OXTImageEncodePNG(p_bitmap, nil, t_stream, t_byte_count);
	
	if (t_stream != nil && IO_NORMAL != OXTS_closetakingbuffer_uint32(t_stream, t_bytes, t_byte_count))
		t_success = false;
	
	if (t_success)
		t_success = OXTDataCreateWithBytesAndRelease((char_t*)t_bytes, t_byte_count, r_data);
	
	if (!t_success)
		OXTMemoryDeallocate(t_bytes);
	
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////
