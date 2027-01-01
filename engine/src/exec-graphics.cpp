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

#include "globals.h"
#include "toolstate.h"
#include "uidc.h"
#include "util.h"
#include "image.h"
#include "image_rep.h"

#include "osspec.h"
#include "nomemory.h"

#include "exec.h"

////////////////////////////////////////////////////////////////////////////////

void OXTGraphicsExecFlipSelection(OXTExecContext& ctxt, bool p_horizontal)
{
    // MW-2013-07-01: [[ Bug 10999 ]] Throw an error if the image is not editable.
    OXTImage *t_image = OXTImage::getactive();
    if (t_image != nil && t_image->getflag(F_HAS_FILENAME))
    {
        ctxt . LegacyThrow(EE_FLIP_NOTIMAGE);
        return;
    }
    
	if (t_image != nil)
		t_image->flipsel(p_horizontal);
}

void OXTGraphicsExecFlipImage(OXTExecContext& ctxt, OXTImage *p_image, bool p_horizontal)
{
	OXTToolsRemember();

    // SN-2014-07-23: [[ Bug 12918 ]] Ported bugfix 11300 to 7.0
    // MW-2013-10-25: [[ Bug 11300 ]] If this is a reference image, then flip using
    //   transient flags in the image object.
    if (p_image -> getflag(F_HAS_FILENAME))
    {
        p_image -> flip(p_horizontal);
        return;
    }

	OXTImageHandle t_image = p_image->GetHandle();
	p_image->selimage();

	// (A handler of undoChanged can delete the image, choose another tool or select another image)
	if (t_image)
		t_image->flipsel(p_horizontal);

	if (OXTToolsGetCurrent() == T_SELECT)
		OXTToolsGoBack();
    
    // IM-2013-06-28: [[ Bug 10999 ]] ensure there is an active image when calling endsel() method
    OXTImage *t_active = OXTImage::getactive();
    if (t_active != nil)
        t_active -> endsel();
}

////////////////////////////////////////////////////////////////////////////////

void OXTGraphicsRotateImage(OXTImage *image, integer_t angle)
{
	angle %= 360;
	if (angle < 0)
		angle += 360;
	if (angle != 0 && image != NULL)
		image->rotatesel(angle);
}

void OXTGraphicsExecRotateSelection(OXTExecContext& ctxt, integer_t angle)
{
	OXTGraphicsRotateImage(OXTImage::getactive(), angle);
}

void OXTGraphicsExecRotateImage(OXTExecContext& ctxt, OXTImage *image, integer_t angle)
{
	if (!image->iseditable())
	{
		ctxt . LegacyThrow(EE_ROTATE_NOTIMAGE);
		return;
	}

	OXTGraphicsRotateImage(image, angle);
}

////////////////////////////////////////////////////////////////////////////////

void OXTGraphicsExecCropImage(OXTExecContext& ctxt, OXTImage *p_image, OXTRectangle p_bounds)
{
	if (p_image != nil)
	{
		if (!p_image -> iseditable())
		{
			ctxt . LegacyThrow(EE_CROP_NOTIMAGE);
			return;
		}
		p_image->crop(&p_bounds);
	}
}

////////////////////////////////////////////////////////////////////////////////

void OXTGraphicsExecResetPaint(OXTExecContext& ctxt) 
{
    OXTImage::forgetedited();
    
		// MDW-2016-05-06 [[ bugfix_17553 ]] set brush defaults using validators
    OXTInterfaceSetBrush(ctxt, 8);
    OXTInterfaceSetSpray(ctxt, 34);
    OXTInterfaceSetEraser(ctxt, 2);
    OXTInterfaceResetPaintToolSettings();
    OXTLegacySetMultiple(ctxt, false);
    OXTLegacySetMultiSpace(ctxt, 1);
}

////////////////////////////////////////////////////////////////////////////////

void OXTGraphicsExecPrepareImage(OXTExecContext& ctxt, OXTImage *image)
{
	image -> prepareimage();
}

void OXTGraphicsExecPrepareImageFile(OXTExecContext& ctxt, OXTStringRef p_filename)
{
	OXTAutoStringRef t_resolved;
//	OXTAutoStringRef t_fixed;
	//		OXTU_fix_path(t_filename);
	
	OXTImageRep *t_rep = nil;
	OXTOrTellIfNoMemory(OXTS_resolvepath(p_filename, &t_resolved) && OXTImageRepGetReferenced(*t_resolved, t_rep));
	
	if (t_rep != nil)
	{
		uindex_t t_width, t_height;
		t_rep -> GetGeometry(t_width, t_height);
		
		t_rep -> Release();
	}
}

////////////////////////////////////////////////////////////////////////////////

void OXTGraphicsGetImageCacheLimit(OXTExecContext &ctxt, uinteger_t &r_value)
{
	r_value = OXTCachedImageRep::GetCacheLimit();
}

void OXTGraphicsSetImageCacheLimit(OXTExecContext &ctxt, uinteger_t p_value)
{
	OXTCachedImageRep::SetCacheLimit(p_value);
}

void OXTGraphicsGetImageCacheUsage(OXTExecContext &ctxt, uinteger_t &r_value)
{
	r_value = OXTCachedImageRep::GetCacheUsage();
}

////////////////////////////////////////////////////////////////////////////////
