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

#include "exec.h"
#include "stacklst.h"
#include "undolst.h"
#include "image.h"
#include "image-host.h"
#include "stack.h"
#include "card.h"
#include "magnify.h"
#include "object-host.h"
#include "util.h"

#include "globals.h"
#include "inputstate.h"
#include "interface-settings.h"

#include "context.h"
#include "graphicscontext.h"
#include "graphics_util.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

void OXTImage::getcurrentcolor(OXTGPaintRef& r_paint)
{
    OXTColor t_color;
    OXTPatternRef t_pattern = nil;
    int2 x, y;
    r_paint = nullptr;
    if (getforecolor(DI_BACK, false, false, t_color, t_pattern, x, y, CONTEXT_TYPE_SCREEN, this, false))
    {
        (void)OXTGPaintCreateWithSolidColor(t_color.red / 65535.0f, t_color.green / 65535.0f, t_color.blue / 65535.0f, 1.0f, r_paint);
    }
}

bool OXTImage::get_rep_and_transform(OXTImageRep *&r_rep, bool &r_has_transform, OXTGAffineTransform &r_transform)
{
	// IM-2013-11-05: [[ RefactorGraphics ]] Use resampled image rep for best-quality scaling
	// IM-2014-08-07: [[ Bug 13127 ]] Don't use resampled rep for images with a centerRect
	// (An image with no picture can be flipped too: there is nothing to resample then)
	if (m_rep != nil && m_has_transform && OXTGAffineTransformIsRectangular(m_transform) && resizequality == INTERPOLATION_BICUBIC && m_center_rect.x == INT16_MIN)
	{
		bool t_h_flip, t_v_flip;
		// OXT-Beyond: (-1 is only in a picture that keeps its size: one that
		//   has another was not flipped)
		t_h_flip = m_transform.a < 0.0;
		t_v_flip = m_transform.d < 0.0;

		if (m_resampled_rep != nil && m_resampled_rep->Matches(rect.width, rect.height, t_h_flip, t_v_flip, m_rep))
			r_rep = m_resampled_rep;
		else
		{
			// MM-2014-08-05: [[ Bug 13112 ]] Make sure only a single thread resamples the image.
			if (m_resampled_rep != nil && m_resampled_rep->Matches(rect.width, rect.height, t_h_flip, t_v_flip, m_rep))
				r_rep = m_resampled_rep;
			else
			{
				if (!OXTImageRepGetResampled(rect.width, rect.height, t_h_flip, t_v_flip, m_rep, r_rep))
					return false;

				if (m_resampled_rep != nil)
					m_resampled_rep->Release();
				m_resampled_rep = static_cast<OXTResampledImageRep*>(r_rep);
			}
		}
		
		r_has_transform = false;
	}
	else
	{
		r_rep = m_rep;
		r_has_transform = m_has_transform;
		r_transform = m_transform;
	}
	
	return true;
}

void OXTImage::drawme(OXTDC *dc, int2 sx, int2 sy, uint2 sw, uint2 sh, int2 dx, int2 dy, uint2 dw, uint2 dh)
{
	if (m_rep != nil)
	{
        /* Printer output generally requires special-casing */
        bool t_printer = dc->gettype() == CONTEXT_TYPE_PRINTER;
        
        /* Update the transform - as necessary */
        updaterect();
    
		if (m_rep->GetType() == kOXTImageRepVector)
		{
            OXTGAffineTransform t_transform;
            if (m_has_transform)
            {
                t_transform = m_transform;
            }
            else
            {
                t_transform = OXTGAffineTransformMakeIdentity();
            }
            
            uindex_t t_rep_width, t_rep_height;
            m_rep->GetGeometry(t_rep_width, t_rep_height);
            
            // MW-2014-06-19: [[ IconGravity ]] Scale the image appropriately.
            if (dw != sw || dh != sh)
            {
                t_transform = OXTGAffineTransformPreScale(t_transform, dw / (float)sw, dh / (float)sh);
            }

            // MW-2014-06-19: [[ IconGravity ]] Only clip if we are drawing a partial image (we need to double-check, but I don't think sx/sy are ever non-zero).
            OXTRectangle t_old_clip;
            t_old_clip = dc->getclip();
            if (sx != 0 && sy != 0)
            {
                dc->setclip(OXTRectangleMake(dx, dy, sw, sh));
            }
            
            t_transform = OXTGAffineTransformConcat(t_transform,
                                                   OXTGAffineTransformMakeTranslation(-(dx - sx), -(dy - sy)));
            t_transform = OXTGAffineTransformPreTranslate(t_transform, (dx - sx), (dy - sy));
            
            OXTGContextRef t_gcontext;
            if (dc->lockgcontext(t_gcontext))
            {
                OXTGContextSave(t_gcontext);
                
                OXTGContextConcatCTM(t_gcontext, t_transform);
                
                auto t_vector_rep = static_cast<OXTVectorImageRep *>(m_rep);
                
                void* t_data;
                uindex_t t_data_size;
                t_vector_rep->GetData(t_data, t_data_size);
                
                OXTGPaintRef t_current_color;
                getcurrentcolor(t_current_color);
                
                OXTGContextPlaybackRectOfDrawing(t_gcontext, OXTMakeSpan((const byte_t*)t_data, t_data_size), OXTGRectangleMake(0, 0, t_rep_width, t_rep_height), OXTGRectangleMake(dx - sx, dy - sy, t_rep_width, t_rep_height), t_current_color);
                
                OXTGPaintRelease(t_current_color);
                
                OXTGContextRestore(t_gcontext);
                
                dc->unlockgcontext(t_gcontext);
            }
            
            dc->setclip(t_old_clip);
		}
		else
		{
			// IM-2013-03-19: The original image bitmap & compressed format is only
			// needed when outputting to a printer context, so we only need to use
			// the current transformed version otherwise. This should prevent large
			// source images from flushing everything else out of the cache.
			bool t_success = true;

			OXTGImageFrame t_frame;
			
			// IM-2013-11-06: [[ RefactorGraphics ]] Use common method to get image rep & transform
			// so imagedata & rendered image have the same appearance
			OXTImageRep *t_rep;
			bool t_has_transform;
			OXTGAffineTransform t_transform;
			
			// MW-2014-03-11: [[ Bug 11608 ]] Make sure we always use the source rep if printing
			//   (rather than resampled).
			//   (Nor is it when there is no memory for the resampled one)
			if (t_printer || !get_rep_and_transform(t_rep, t_has_transform, t_transform))
			{
				t_rep = m_rep;
				t_has_transform = m_has_transform;
				t_transform = m_transform;
			}
			
            // MW-2014-06-19: [[ IconGravity ]] Scale the image appropriately.
            if (dw != sw || dh != sh)
            {
                if (!t_has_transform)
                {
                    t_has_transform = true;
                    t_transform = OXTGAffineTransformMakeIdentity();
                }
                t_transform = OXTGAffineTransformPreScale(t_transform, dw / (float)sw, dh / (float)sh);
            }
            
			OXTGFloat t_device_scale;
			
			OXTGAffineTransform t_device_transform;
			t_device_transform = dc->getdevicetransform();
			
			// If the image has a transform, combine it with the context device transform
			if (t_has_transform)
				t_device_transform = OXTGAffineTransformConcat(t_device_transform, t_transform);
			
			// get the effective scale from the combined transform
			t_device_scale = OXTGAffineTransformGetEffectiveScale(t_device_transform);
			
			// IM-2014-01-31: [[ HiDPI ]] Get the appropriate image for the combined
			//   context device & image transforms
			t_success = t_rep->LockImageFrame(currentframe, t_device_scale, t_frame);
			if (t_success)
			{
				OXTImageDescriptor t_image;
				OXTMemoryClear(&t_image, sizeof(OXTImageDescriptor));

				t_image.has_transform = t_has_transform;
				if (t_has_transform)
					t_image.transform = t_transform;
				
				// IM-2013-07-19: [[ ResIndependence ]] set scale factor so hi-res image draws at the right size
				// IM-2014-08-07: [[ Bug 13021 ]] Split density into x / y scale components
				t_image.x_scale = t_frame.x_scale;
				t_image.y_scale = t_frame.y_scale;

                // MM-2014-01-27: [[ UpdateImageFilters ]] Updated to use new libgraphics image filter types.
				t_image.filter = getimagefilter();

				t_image . image = t_frame.image;

				if (t_printer && m_rep->GetType() == kOXTImageRepResident)
				{
					OXTResidentImageRep *t_resident = static_cast<OXTResidentImageRep*>(m_rep);
					t_resident->GetData(t_image . data_bits, t_image . data_size);
					switch(t_resident->GetDataCompression())
					{
					case F_GIF: t_image . data_type = kOXTImageDataGIF; break;
					case F_PNG: t_image . data_type = kOXTImageDataPNG; break;
					case F_JPEG: t_image . data_type = kOXTImageDataJPEG; break;
					default:
						t_image . data_bits = nil;
						t_image . data_size = 0;
						t_image . data_type = kOXTImageDataNone;
					}
				}
				else
					t_image . data_type = kOXTImageDataNone;

                if (m_center_rect . x != INT16_MIN)
                {
                    t_image . has_center = true;
                    // IM-2014-07-10: [[ Bug 12794 ]] Provide unscaled center rect to context
					t_image . center = OXTRectangleToOXTGRectangle(m_center_rect);
                }
                else
                    t_image . has_center = false;
                
				dc -> drawimage(t_image, sx, sy, sw, sh, dx, dy);
			}
			else
			{
				// can't get image data from rep
                drawnodata(dc, sw, sh, dx, dy, dw, dh);
			}

            if (t_success)
				t_rep->UnlockImageFrame(currentframe, t_frame);
		}

		if (state & CS_DO_START)
		{
			// MM-2014-07-31: [[ ThreadedRendering ]] Make sure only a single thread posts the timer message (i.e. the first that gets here)
			if (!m_animate_posted)
			{
				if (!m_animate_posted)
				{
					// IM-2014-11-25: [[ ImageRep ]] Use ImageRep method to get frame duration
					uint32_t t_frame_duration;
					t_frame_duration = 0;
					
					// OXT-Beyond: through the frameDurations and playRate.
					//   Script runs on the main thread, as the redraw that
					//   gets here does (its tile threads are joined before it
					//   returns), so no set of either can race this read.
					//   (A frame that has none is shown for no time)
					getplaybackframeduration(currentframe, t_frame_duration);
					
					m_animate_posted = true;
					OXTscreen->addtimer(this, OXTM_internal, t_frame_duration);
				}
			}

			state &= ~CS_DO_START;
		}
	}
    // AL-2014-08-04: [[ Bug 13097 ]] Image filename is never nil; check for emptiness instead
    else if (!OXTStringIsEmpty(filename))
    {
        // AL-2014-01-15: [[ Bug 11570 ]] Draw stippled background when referenced image file not found
        drawnodata(dc, sw, sh, dx, dy, dw, dh);
    }
}

void OXTImage::drawnodata(OXTDC *dc, uint2 sw, uint2 sh, int2 dx, int2 dy, uint2 dw, uint2 dh)
{
    OXTRectangle drect;
    OXTU_set_rect(drect, dx, dy, dw, dh);
    setforeground(dc, DI_BACK, False);
    dc->setbackground(OXTscreen->getwhite());
    dc->setfillstyle(FillOpaqueStippled, nil, 0, 0);
    dc->fillrect(drect);
    dc->setbackground(OXTscreen->zero_pixel);
    dc->setfillstyle(FillSolid, nil, 0, 0);
}

void OXTImage::drawcentered(OXTDC *dc, int2 x, int2 y, Boolean reversed)
{
	uint4 oldflags = flags;
	uint4 oldstate = state;
	flags &= ~F_SHOW_BORDER;
	state &= ~(CS_MAGNIFY | CS_OWN_SELECTION | CS_SELECTED);
	if (reversed)
		state |= CS_REVERSED;
	uint1 t_old_function;
	uint1 t_old_opacity;

	t_old_function = dc -> getfunction();
	dc -> setfunction(ink);
	t_old_opacity = dc -> getopacity();
	dc -> setopacity(blendlevel * 255 / 100);
	drawme(dc, 0, 0, rect.width, rect.height, x - (rect.width >> 1), y - (rect.height >> 1), rect.width, rect.height);
	dc -> setopacity(t_old_opacity);
	dc -> setfunction(t_old_function);
	flags = oldflags;
	state = oldstate;
}

void OXTImage::drawwithgravity(OXTDC *dc, OXTRectangle r, OXTGravity p_gravity)
{
    assert(p_gravity != kOXTGravityNone);
    
	uint4 oldflags = flags;
	uint4 oldstate = state;
	flags &= ~F_SHOW_BORDER;
	state &= ~(CS_MAGNIFY | CS_OWN_SELECTION | CS_SELECTED);
	uint1 t_old_function;
	uint1 t_old_opacity;
	t_old_function = dc -> getfunction();
	dc -> setfunction(ink);
	t_old_opacity = dc -> getopacity();
	dc -> setopacity(blendlevel * 255 / 100);

	int2 dx = 0;
	int2 dy = 0;
	uint2 dw = 0;
	uint2 dh = 0;
    
    switch(p_gravity)
    {
        case kOXTGravityLeft:
        case kOXTGravityBottomLeft:
        case kOXTGravityTopLeft:
            dx = r . x;
            dw = rect . width;
            break;
            
        case kOXTGravityRight:
        case kOXTGravityBottomRight:
        case kOXTGravityTopRight:
            dx = r . x + r . width - rect . width;
            dw = rect . width;
            break;
            
        case kOXTGravityTop:
        case kOXTGravityCenter:
        case kOXTGravityBottom:
            dx = r . x + r . width / 2 - rect . width / 2;
            dw = rect . width;
            break;
            
        case kOXTGravityResize:
        case kOXTGravityResizeAspect:
        case kOXTGravityResizeAspectFill:
            dx = r . x;
            dw = r . width;
            break;
		case kOXTGravityNone:
			OXTUnreachable();
			break;
    }
    
    switch(p_gravity)
    {
        case kOXTGravityTop:
        case kOXTGravityTopLeft:
        case kOXTGravityTopRight:
            dy = r . y;
            dh = rect . height;
            break;
            
        case kOXTGravityBottom:
        case kOXTGravityBottomRight:
        case kOXTGravityBottomLeft:
            dy = r . y + r . height - rect . height;
            dh = rect . height;
            break;
            
        case kOXTGravityRight:
        case kOXTGravityLeft:
        case kOXTGravityCenter:
            dy = r . y + r . height / 2 - rect . height / 2;
            dh = rect . height;
            break;
            
        case kOXTGravityResize:
        case kOXTGravityResizeAspect:
        case kOXTGravityResizeAspectFill:
            dy = r . y;
            dh = r . height;
            break;
		case kOXTGravityNone:
			OXTUnreachable();
			break;
    }
    
    drawme(dc, 0, 0, rect . width, rect . height, dx, dy, dw, dh);
    
	dc -> setopacity(t_old_opacity);
	dc -> setfunction(t_old_function);
	flags = oldflags;
	state = oldstate;
}

void OXTImage::endsel()
{
	if (isediting())
		static_cast<OXTMutableImageRep*>(m_rep)->endsel();
}


void OXTImage::canceldraw(void)
{
	if (isediting())
		static_cast<OXTMutableImageRep*>(m_rep)->canceldraw();
}

// How many times as large the Magnify stack shows a picture
static const uint2 kMagnification = 8;

static OXTImageHandle s_magnified;

OXTImage *OXTImage::getmagnified(void)
{
	return s_magnified;
}

void OXTImage::startmag(int2 x, int2 y)
{
	OXTStack *sptr = OXTObjectGetHost()->FindStack(getstack(), OXTNAME("Magnify"));
	if (sptr == NULL)
		return;
	if (s_magnified)
		s_magnified->endmag(False);
	s_magnified = this;
	state |= CS_MAGNIFY;

    OXTExecContext ctxt(this, nil, nil);
    
	OXTImageGetHost()->SetLargestSize(ctxt, sptr, rect.width * kMagnification, rect.height * kMagnification);

	uint2 ssize = OXTU_min(32, rect.width);
	
    sptr->SetWidth(ctxt, ssize * kMagnification);

	ssize = OXTU_min(32, rect.height);

    sptr->SetHeight(ctxt, ssize * kMagnification);


	OXTRectangle drect = sptr->getrect();
	magrect.width = drect.width / kMagnification;
	magrect.height = drect.height / kMagnification;
	magrect.x = x - (magrect.width >> 1);
	magrect.y = y - (magrect.height >> 1);
	OXTRectangle trect = OXTU_intersect_rect(rect, getcard()->getrect());
	magrect = OXTU_bound_rect(magrect, trect.x - rect.x, trect.y - rect.y,
	                         trect.width, trect.height);
	OXTImageGetHost()->OpenPalette(sptr, getstack());
	OXTscreen->addtimer(this, OXTM_internal2, OXTInterfaceRateSettings() . move_speed);
}

void OXTImage::endmag(Boolean close)
{
	state &= ~CS_MAGNIFY;
	if (opened)
	{
		// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
		layer_redrawall();
	}
	s_magnified = nil;
	if (close)
	{
		OXTStack *sptr = OXTObjectGetHost()->FindStack(getstack(), OXTNAME("Magnify"));
		if (sptr != NULL)
			sptr->close();
	}
}

void OXTImage::drawmagrect(OXTDC *dc)
{
	OXTRectangle trect = magrect;
	trect.x += rect.x;
	trect.y += rect.y;
	trect = OXTU_reduce_rect(trect, -1);
	uint2 i = MAG_WIDTH;
	while (i--)
	{
		if ((i + dashoffset) & 0x02)
			dc->setforeground(dc->getblack());
		else
			dc->setforeground(dc->getwhite());
		dc->setfillstyle(FillSolid, nil, 0, 0);
		dc->drawrect(trect);
		trect = OXTU_reduce_rect(trect, -1);
	}
}

void OXTImage::magredrawdest(const OXTRectangle &brect)
{
	OXTRectangle mrect = brect;
	mrect.x -= rect.x + magrect.x;
	mrect.y -= rect.y + magrect.y;
	mrect = OXTU_clip_rect(mrect, 0, 0, magrect.width, magrect.height);
	mrect = OXTU_scale_rect(mrect, kMagnification);
	
	// MW-2011-01-05: [[ Bug 9895 ]] Trigger a redraw of the magnifier object.
	// There is none when no stack called Magnify could be opened.
	OXTMagnify *t_magnifier = OXTMagnify::getopen();
	if (t_magnifier != nil)
		t_magnifier -> layer_redrawrect(mrect);
}

void OXTImage::magredrawrect(OXTContext *dest_context, const OXTRectangle &drect)
{
	if (OXTMagnify::getopen() == nil)
		endmag(False);

	OXTRectangle t_mr;
	t_mr = OXTU_offset_rect(magrect, rect.x, rect.y);

	uint2 linewidth = magrect.width * kMagnification;
	OXTImageBitmap *t_magimage = nil;
	OXTImageBitmap *t_line = nil;
	if (!OXTImageBitmapCreate(magrect.width, magrect.height, t_magimage) ||
	    !OXTImageBitmapCreate(linewidth, kMagnification, t_line))
	{
		// (Nothing is seen in the magnifier until it is drawn again)
		OXTNoMemoryTellScript();
		OXTImageFreeBitmap(t_magimage);
		return;
	}

	OXTGContextRef t_context = nil;
	OXTMust(OXTGContextCreateWithPixels(t_magimage->width, t_magimage->height, t_magimage->stride, t_magimage->data, true, t_context));
	// IM-2014-04-22: [[ Bug 12239 ]] Previous offset calculation was wrong.
	// We can use the calculated redraw rect to get the correct offset.
	OXTGContextTranslateCTM(t_context, -t_mr.x, -t_mr.y);
	OXTGContextClipToRect(t_context, OXTRectangleToOXTGRectangle(t_mr));

	OXTContext *t_gfxcontext = nil;
	t_gfxcontext = new (nothrow) OXTGraphicsContext(t_context);
	OXTMust(t_gfxcontext != nil);

	OXTImageGetHost()->DrawCard(getstack()->getcurcard(), t_gfxcontext, t_mr);
	
	delete t_gfxcontext;
	OXTGContextRelease(t_context);

	// Only the rows that the part of the image has: a script can make Magnify higher than
	// eight times that, and an image without a size has none
	int4 dy = OXTU_max(drect.y, 0) / kMagnification * kMagnification;
	int4 t_bottom = OXTU_min(drect.y + drect.height, magrect.height * kMagnification);
	uint4 yoffset = dy / kMagnification * t_magimage->stride;
	while (dy < t_bottom)
	{
		// IM-2014-04-22: [[ Bug 12239 ]] Add brackets to ensure pointer arithmetic is
		// performed on the uint8_t pointer rather than the uint32_t pointer
		uint32_t *t_src_row = (uint32_t*)((uint8_t*)t_magimage->data + yoffset);
		uint32_t *t_dst_row = (uint32_t*)t_line->data;
		for (uindex_t x = 0 ; x < magrect.width ; x++)
		{
			uint4 color = *t_src_row++;
			for (uint32_t i = 0; i < kMagnification; i++)
				*t_dst_row++ = color;
		}
		for (uint32_t i = 1; i < kMagnification; i++)
			memcpy((uint8_t*)t_line->data + i * t_line->stride, t_line->data, t_line->stride);
		
		// OVERHAUL - REVISIT: may be able to use scaling transform with nearest filter
		// instead of manually scaling image

		OXTGImageRef t_line_img;
		t_line_img = nil;
		
		OXTMust(OXTGImageCreateWithRasterNoCopy(OXTImageBitmapGetOXTGRaster(t_line, true), t_line_img));
		
		// Render the scanline into the destination context.
		OXTImageDescriptor t_image;
		memset(static_cast<void *>(&t_image), 0, sizeof(OXTImageDescriptor));
		t_image . image = t_line_img;

		dest_context -> drawimage(t_image, 0, 0, linewidth, kMagnification, 0, dy);
		
		dy += kMagnification;
		yoffset += t_magimage->stride;
		
		OXTGImageRelease(t_line_img);
	}

	OXTImageFreeBitmap(t_line);
	OXTImageFreeBitmap(t_magimage);
}

Boolean OXTImage::magmfocus(int2 x, int2 y)
{
	mx = x / kMagnification + magrect.x + rect.x;
	my = y / kMagnification + magrect.y + rect.y;

	// IM-2014-09-15: [[ Bug 13429 ]] Make sure we're editing before calling mfocus on the
	// mutable image
	if (isediting())
		static_cast<OXTMutableImageRep *>(m_rep)->image_mfocus(mx, my);
		
	return True;
}

static Boolean isEditingTool(Tool p_tool)
{
    switch (p_tool)
    {
        case T_SELECT:
        case T_BUCKET:
        case T_SPRAY:
        case T_ERASER:
        case T_POLYGON:
        case T_CURVE:
        case T_PENCIL:
        case T_BRUSH:
        case T_LINE:
        case T_RECTANGLE:
        case T_OVAL:
        case T_ROUND_RECT:
        case T_REGULAR_POLYGON:
            return True;
        default:
            return False;
    }
}

Boolean OXTImage::magmdown(uint2 which)
{
	if (state & CS_MFOCUSED)
		return False;
    
	if (getstack()->gettool(this) == T_DROPPER)
	{
		OXTscreen->dropper(OXTMagnify::getopen()->getw(),
		                  (mx - magrect.x - rect.x) * kMagnification,
		                  (my - magrect.y - rect.y) * kMagnification, NULL);
		getcard()->message(OXTM_color_changed);
		return True;
	}
	if (OXTInputGetModifiers() & MS_CONTROL)
	{
		endmag(True);
		return False;
	}

    // PM-2014-04-01: [[Bug 11072]] Convert image to mutable if an editing tool is selected, to prevent LC crashing
    if (isEditingTool(getstack()->gettool(this)))
    {
        // (An image with a filename can't be painted in. A picture that was made just now
        // doesn't know where the mouse is)
        bool t_editing = canedit();
        if (convert_to_mutable())
        {
            if (!t_editing)
                static_cast<OXTMutableImageRep *>(m_rep)->image_mfocus(mx, my);
            if (static_cast<OXTMutableImageRep *>(m_rep)->image_mdown(which) == True)
            {
                // A polygon holds the pointer until its last click, and it began by holding it
                // for the window of the picture. But the clicks are in Magnify's window, and
                // the places of the corners are told from there. (A handler of undoChanged
                // can have deleted the image, or closed Magnify)
                if (getmagnified() == this && OXTMagnify::getopen() != nil && isediting()
                        && getstack()->gettool(this) == T_POLYGON
                        && static_cast<OXTMutableImageRep *>(m_rep)->isdrawing())
                    OXTscreen->grabpointer(OXTMagnify::getopen()->getw());
                return True;
            }
        }
    }

	state |= CS_MFOCUSED;

	return which != Button2;
}

Boolean OXTImage::magmup(uint2 which)
{
	state &= ~CS_MFOCUSED;

	if (isediting())
	{
		if (static_cast<OXTMutableImageRep*>(m_rep)->image_mup(which))
			return True;
	}
	return False;
}

Boolean OXTImage::magdoubledown(uint2 which)
{
	if (isediting() && static_cast<OXTMutableImageRep*>(m_rep)->image_doubledown(which) == True)
		return True;

	return False;
}

Boolean OXTImage::magdoubleup(uint2 which)
{
	if (isediting() && static_cast<OXTMutableImageRep*>(m_rep)->image_doubleup(which) == True)
		return True;
	return False;
}


////////////////////////////////////////////////////////////////////////////////
