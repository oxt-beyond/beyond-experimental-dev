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

#include "lnxprefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "globals.h"
#include "image.h"

#include "imagebitmap.h"
#include "lnxdc.h"

#include "graphics.h"

////////////////////////////////////////////////////////////////////////////////

// The shape of a window that is that of an image (windowShape)

void surface_extract_alpha(void *p_pixels, uint4 p_pixel_stride, void *p_alpha, uint4 p_alpha_stride, uint4 p_width, uint4 p_height);
OXTWindowShape *OXTImage::makewindowshape(const OXTGIntegerSize &p_size)
{
	bool t_success;

	OXTWindowShape *t_mask;
	if (!OXTMemoryNew(t_mask))
		return nil;
	
	OXTImageBitmap *t_bitmap = nil;
	bool t_has_mask = false, t_has_alpha = false;

	t_success = lockbitmap(true, true, &p_size, t_bitmap);

	if (t_success)
	{
		// Get the width / height.
		t_mask -> width = t_bitmap->width;
		t_mask -> height = t_bitmap->height;
		
		t_has_mask = OXTImageBitmapHasTransparency(t_bitmap, t_has_alpha);
		if (t_has_mask)
		{
			// The mask is not sharp.
			t_mask -> is_sharp = false;

			// Set the stride;
			t_mask -> stride = (t_mask -> width + 3) & ~3;

			// Allocate.
			t_success = nil != (t_mask -> data = (char *)malloc(t_mask -> stride * t_mask -> height));

			if (t_success)
				surface_extract_alpha(t_bitmap->data, t_bitmap->stride, t_mask->data, t_mask->stride, t_mask->width, t_mask->height);
		}
		else
			t_success = false;
	}
	unlockbitmap(t_bitmap);

	if (t_success)
		return t_mask;

	OXTMemoryDelete(t_mask);

	return nil;
}
