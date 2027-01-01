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


#include "util.h"
#include "undolst.h"
#include "sellst.h"
#include "image.h"
#include "image-host.h"
#include "button.h"
#include "stack.h"
#include "card.h"
#include "oxterror.h"
#include "osspec.h"

#include "context.h"
#include "exec.h"

#include "globals.h"
#include "inputstate.h"
#include "interface-settings.h"
#include "nomemory.h"

#include "resolution.h"
#include "scrollmessages.h"


////////////////////////////////////////////////////////////////////////////////

// The rest of the engine, as images know it (image-host.h)
static OXTImageHost *s_image_host = nil;

void OXTImageSetHost(OXTImageHost *p_host)
{
	s_image_host = p_host;
}

OXTImageHost *OXTImageGetHost(void)
{
	return s_image_host;
}

////////////////////////////////////////////////////////////////////////////////

OXTImageHandle OXTImage::activeimage;
OXTImageHandle OXTImage::editedimage;

int2 OXTImage::magmx;
int2 OXTImage::magmy;
OXTRectangle OXTImage::magrect;
OXTObject *OXTImage::magtoredraw;
Boolean OXTImage::filledborder;
OXTBrush OXTImage::brush;
OXTBrush OXTImage::spray;
OXTBrush OXTImage::eraser;
OXTCursorRef OXTImage::cursor;
OXTCursorRef OXTImage::defaultcursor;

////////////////////////////////////////////////////////////////////////////////

OXTImage *OXTImage::getactive(void)
{
	return activeimage . IsValid() ? activeimage . Get() : nil;
}

OXTImage *OXTImage::getedited(void)
{
	return editedimage . IsValid() ? editedimage . Get() : nil;
}

void OXTImage::initializeinuse(void)
{
	activeimage = nil;
	editedimage = nil;
}

void OXTImage::forgetedited(void)
{
	editedimage = nil;
}

////////////////////////////////////////////////////////////////////////////////

OXTImage::OXTImage()
{
	angle = 0;
	flags &= ~(F_SHOW_BORDER | F_TRAVERSAL_ON);
    
	m_rep = nil;
	m_resampled_rep = nil;
	m_image_opened = false;
	m_has_transform = false;

	// MW-2013-10-25: [[ Bug 11300 ]] Images start off unflipped.
	m_flip_x = false;
	m_flip_y = false;

	m_locked_bitmaps = nil;

	m_needs = nil;
	m_tells_needs = true;

	filename = OXTValueRetain(kOXTEmptyString);

	xhot = yhot = 1;
	currentframe = 0;
	repeatcount = 0;
	irepeatcount = 0;
	resizequality = INTERPOLATION_BOX;
    
    m_center_rect = OXTRectangleMake(INT16_MIN, INT16_MIN, UINT16_MAX, UINT16_MAX);
    
    // MM-2014-07-31: [[ ThreadedRendering ]] Used to ensure the image animate message is only posted from a single thread.
    m_animate_posted = false;
    
	// OXT-Beyond: every frame keeps its file's own duration, at its own pace.
	m_frame_durations = nil;
	m_frame_durations_count = 0;
	m_play_rate = 1.0;
}

OXTImage::OXTImage(const OXTImage &iref) : OXTControl(iref)
{
	m_rep = nil;
	m_resampled_rep = nil;
	m_image_opened = false;
	m_has_transform = false;

	// MW-2013-10-25: [[ Bug 11300 ]]  Images start off unflipped.
	m_flip_x = false;
	m_flip_y = false;
	
	m_locked_bitmaps = nil;
	m_needs = nil;
	m_tells_needs = true;
    
	// OXT-Beyond: (before setbitmap looks at it: it asked for whatever frame the
	//   memory had held before)
	currentframe = 0;
    
    filename = OXTValueRetain(iref.filename);
	
    if (iref.isediting())
	{
		OXTImageBitmap *t_bitmap = nil;
		// (Without memory for it the copy has no picture)
		bool t_is_copied = static_cast<OXTMutableImageRep*>(iref.m_rep)->copy_selection(t_bitmap) && setbitmap(t_bitmap, 1.0);
		OXTOrTellIfNoMemory(t_is_copied);
		if (t_bitmap != nil && static_cast<OXTMutableImageRep*>(iref.m_rep)->has_selection())
		{
			xhot = t_bitmap->width >> 1;
			yhot = t_bitmap->height >> 1;
		}
		OXTImageFreeBitmap(t_bitmap);
	}
	else
	{
		xhot = iref.xhot;
		yhot = iref.yhot;
		if (iref . m_rep != nil)
			m_rep = iref . m_rep->Retain();
	}

	angle = iref.angle;
	repeatcount = iref.repeatcount;
	irepeatcount = 0;
	resizequality = iref.resizequality;
    
    m_center_rect = iref.m_center_rect;
    
    // MM-2014-07-31: [[ ThreadedRendering ]] Used to ensure the image animate message is only posted from a single thread.
    m_animate_posted = false;

	// OXT-Beyond: an image made from this one (clone, "copy ... to") animates
	//   as its original does now, script settings included; it gets none
	//   on failure. A paste from the clipboard is made from the image as it
	//   would be saved, so it keeps neither.
	m_frame_durations = nil;
	m_frame_durations_count = 0;
	if (iref.m_frame_durations != nil &&
		OXTMemoryNewArray(iref.m_frame_durations_count, m_frame_durations))
	{
		OXTMemoryCopy(m_frame_durations, iref.m_frame_durations, iref.m_frame_durations_count * sizeof(uint32_t));
		m_frame_durations_count = iref.m_frame_durations_count;
	}
	m_play_rate = iref.m_play_rate;
}

OXTImage::~OXTImage()
{
	while (opened)
		close();

	if (m_needs != nil)
		notifyneeds(true);

	if (m_rep != nil)
	{
		m_rep->Release();
		m_rep = nil;
	}

	if (m_resampled_rep != nil)
	{
		m_resampled_rep->Release();
		m_resampled_rep = nil;
	}
	
	OXTValueRelease(filename);

	OXTMemoryDeleteArray(m_frame_durations);
}

// OXT-Beyond: see image.h. The default path (no frameDurations, a playRate
//   of 1) answers the image rep's own duration untouched, so the pace of
//   every animation no script has changed is exactly what it was.
bool OXTImage::getplaybackframeduration(uindex_t p_index, uint32_t &r_duration)
{
	if (m_rep == nil)
		return false;

	uint32_t t_duration;
	if (!m_rep->GetFrameDuration(p_index, t_duration))
		return false;

	if (m_frame_durations != nil && p_index < m_frame_durations_count &&
		m_frame_durations[p_index] != kOXTImageFrameDurationFromFile)
		t_duration = m_frame_durations[p_index];

	if (m_play_rate != 1.0)
	{
		// The rate is positive (SetPlayRate refuses anything else); round to
		// the nearest millisecond and keep within the timer's range.
		double t_scaled;
		t_scaled = floor(t_duration / m_play_rate + 0.5);
		if (t_scaled > (double)INT32_MAX)
			t_scaled = (double)INT32_MAX;
		t_duration = (uint32_t)t_scaled;
	}

	r_duration = t_duration;
	return true;
}

Chunk_term OXTImage::gettype() const
{
	return CT_IMAGE;
}

const char *OXTImage::gettypestring()
{
	return OXTimagestring;
}

bool OXTImage::visit_self(OXTObjectVisitor* p_visitor)
{
    return p_visitor -> OnImage(this);
}

void OXTImage::open()
{
	OXTControl::open();
	
	// MW-2012-08-27: [[ Bug ]] Force image opening when there is no drawdata
	//   and buffer image is set.
	if ((opened == 1) && (OXTInterfaceControlSettings() . buffer_hidden_images || flags & F_I_ALWAYS_BUFFER))
		openimage();
}

void OXTImage::close()
{
	if (state & CS_OWN_SELECTION)
		endsel();
	if (state & CS_MAGNIFY)
		endmag(True);
	
	// IM-2014-06-26: [[ Bug 12702 ]] Make sure editing is finished when closing.
	recompress();
	// OXT-Beyond: and pixels held uncompressed are compressed, as the paint
	//   tools' are, so an image off screen keeps only its compressed data.
	//   (Or those pixels, until there is memory to compress them)
	ensurecompressed();
	
	if (opened == 1 && m_image_opened)
		closeimage();
	OXTControl::close();

	releasepictures();
}

// Once nothing shows the image, its pictures need not stay in memory if the
// image cache has no room for them
void OXTImage::releasepictures()
{
	if (opened || m_image_opened)
		return;

	if (m_rep != nil)
		m_rep->WasClosed();
	if (m_resampled_rep != nil)
		m_resampled_rep->WasClosed();
}

void OXTImage::closeshown(bool p_opened_again)
{
	if (opened == 1 && !p_opened_again)
	{
		// (Nothing else shows it, so there is nobody to tell of what becomes of its picture:
		// the field that closes it would lay its text out in the middle of that)
		m_tells_needs = false;
		close();
		m_tells_needs = true;
		return;
	}

	// (When it is opened again it takes the size of its picture, which can be a new one)
	if (opened == 1 && m_image_opened)
	{
		OXTscreen->cancelmessageobject(this, OXTM_internal);
		m_image_opened--;
	}

	OXTControl::close();
}

void OXTImage::closeicon()
{
	if (isediting() && static_cast<OXTMutableImageRep *>(m_rep)->isbusy())
		closeshown(false);
	else
		close();
}

Boolean OXTImage::mfocus(int2 x, int2 y)
{
	if (!(flags & F_VISIBLE || showinvisible())
	    || (flags & F_DISABLED && getstack()->gettool(this) == T_BROWSE))
		return False;
	
	mx = x;
	my = y;
	
	if (state & CS_MAGNIFY && state & CS_MAG_DRAG)
	{
		OXTRectangle brect;
		brect = OXTU_reduce_rect(magrect, -MAG_WIDTH);
		magrect.x += mx - startx;
		magrect.y += my - starty;
		int2 oldx = magrect.x;
		int2 oldy = magrect.y;
		OXTRectangle trect = OXTU_intersect_rect(rect, getcard()->getrect());
		magrect = OXTU_bound_rect(magrect, trect.x - rect.x, trect.y - rect.y,
		                         trect.width, trect.height);
		brect = OXTU_union_rect(brect, OXTU_reduce_rect(magrect, -MAG_WIDTH));
		startx = mx + (magrect.x - oldx);
		starty = my + (magrect.y - oldy);
		brect.x += rect.x;
		brect.y += rect.y;

		layer_redrawrect(brect);
		magredrawdest(brect);

		return True;
	}

	if (isediting() &&
		static_cast<OXTMutableImageRep *>(m_rep) -> image_mfocus(x, y))
		return True;
	

	switch(getstack() -> gettool(this))
	{
	case T_BRUSH:
	case T_BUCKET:
	case T_CURVE:
	case T_ERASER:
	case T_LASSO:
	case T_LINE:
	case T_OVAL:
	case T_PENCIL:
	case T_POLYGON:
	case T_RECTANGLE:
	case T_REGULAR_POLYGON:
	case T_ROUND_RECT:
	case T_SELECT:
	case T_SPRAY:
	case T_TEXT:
		if (!iseditable() || !OXTU_point_in_rect(rect, x, y))
			return False;
		message_with_args(OXTM_mouse_move, x, y);
		break;
	case T_BROWSE:
	case T_POINTER:
	case T_IMAGE:
	case T_HELP:
		return OXTControl::mfocus(x, y);
	default:
		return False;
	}
	return True;

}

Boolean OXTImage::mdown(uint2 which)
{
	if (state & CS_MFOCUSED)
		return False;
		
	if (state & CS_MENU_ATTACHED)
		return OXTObject::mdown(which);
	
	state |= CS_MFOCUSED;
	
	switch (which)
	{
	case Button3:
	case Button1:
			switch (getstack()->gettool(this))
			{
			case T_BROWSE:
				message_with_args(OXTM_mouse_down, which);
				break;
			case T_POINTER:
			case T_IMAGE:
				if (which != Button1)
				{
					message_with_args(OXTM_mouse_down, which);
					break;
				}
				if (state & CS_MAGNIFY)
					endmag(True);
				finishediting();
				start(True);
				if (state & CS_SIZE)
				{
					if (OXTInputGetModifiers() & MS_CONTROL)
					{ //cropping
						state |= CS_EDITED;
						m_current_width = rect.width;
						m_current_height = rect.height;
					}
					if (state & CS_IMAGE_PM)
					{
						state &= ~CS_SIZE;
						state |= CS_MOVE;
						OXTSelectedObjectsStartMove(mx, my, false);
					}
				}
				break;
			case T_HELP:
				break;
			default:
				if (state & CS_MAGNIFY
						&& !OXTU_point_in_rect(magrect, mx - rect.x, my - rect.y)
						&& OXTU_point_in_rect(OXTU_reduce_rect(magrect, -MAG_WIDTH),
											 mx - rect.x, my - rect.y))
				{
					startx = mx;
					starty = my;
					OXTRectangle brect;
					state &= ~CS_MAGNIFY;
					brect = OXTU_reduce_rect(magrect, -MAG_WIDTH);
					brect.x += rect.x;
					brect.y += rect.y;
					brect.width = (brect.width + (brect.x & 0x07) + 0x07) & ~0x07;
					brect.x &= ~0x07;
					// MW-2011-08-18: [[ Layers ]] Invalidate the brush rect.
					layer_redrawrect(brect);
					state |= CS_MAGNIFY | CS_MAG_DRAG;

					if (state & CS_MAGNIFY)
						magredrawdest(brect);
				}
				else
				{
					switch (getstack()->gettool(this))
					{
					case T_BRUSH:
					case T_SPRAY:
					case T_ERASER:
					case T_PENCIL:
						if (OXTInputGetModifiers() & MS_CONTROL)
						{
							if (state & CS_MAGNIFY)
								endmag(True);
							else
								startmag(mx - rect.x, my - rect.y);

							return True;
						}
					default:
						break;
					}

					if (canedit() &&
						static_cast<OXTMutableImageRep *>(m_rep) -> image_mdown(which))
						return True;

					startediting(which);
				}

				break;
			}
		break;
	case Button2:
		message_with_valueref_args(OXTM_mouse_down, OXTSTR("2"));
		break;
	}
	return True;
}

Boolean OXTImage::mup(uint2 which, bool p_release)
{
	if (!(state & CS_MFOCUSED))
		return False;

	if (state & CS_MENU_ATTACHED)
		return OXTObject::mup(which, p_release);
		
	state &= ~CS_MFOCUSED;
	if (state & CS_GRAB)
	{
		ungrab(which);
		return True;
	}
	
	if (state & CS_MAGNIFY && state & CS_MAG_DRAG)
	{
		state &= ~CS_MAG_DRAG;
		return True;
	}

	if (isediting() &&
		static_cast<OXTMutableImageRep *>(m_rep) -> image_mup(which))
		return True;

	OXTRectangle srect;
	OXTU_set_rect(srect, mx, my, 1, 1);
	switch(getstack() -> gettool(this))
	{
	case T_BROWSE:
		if (!p_release && maskrect(srect))
			message_with_args(OXTM_mouse_up, which);
		else
			message_with_args(OXTM_mouse_release, which);
		break;
	case T_IMAGE:
	case T_POINTER:
		{
			if (which != Button1)
			{
                if (p_release)
                    message_with_args(OXTM_mouse_release, which);
                else
                    message_with_args(OXTM_mouse_up, which);
				break;
			}
			finishcropping();
			end(false, p_release);
			if (state & CS_MAGNIFY)
				magredrawdest(rect);
			if (!p_release && maskrect(srect))
				message_with_args(OXTM_mouse_up, which);
            else
                message_with_args(OXTM_mouse_release, which);
		}
		break;
	case T_HELP:
		help();
		break;
	default:
		break;
	}
	return True;
}

// The image has the size that a handle was dragged to with the Control key
void OXTImage::finishcropping(void)
{
	uint32_t t_pixwidth, t_pixheight;
	getgeometry(t_pixwidth, t_pixheight);

	if ((t_pixwidth != rect.width || t_pixheight != rect.height)
			&& state & CS_SIZE && state & CS_EDITED)
	{
		crop(NULL);
	}
	// MM-2014-04-09: [[ Bug 11689 ]] Let end take care of unsetting the CS_SIZE flag.
	//  Doing so here prevents resize control being sent.
	state &= ~CS_EDITED;
}

void OXTImage::letgo(bool p_send_mouse_up, bool p_release)
{
	finishcropping();
	OXTControl::letgo(p_send_mouse_up, p_release);
}

Boolean OXTImage::doubledown(uint2 which)
{
	if (isediting() && static_cast<OXTMutableImageRep*>(m_rep)->image_doubledown(which) == True)
		return True;
	return OXTControl::doubledown(which);
}

Boolean OXTImage::doubleup(uint2 which)
{
	if (isediting() && static_cast<OXTMutableImageRep*>(m_rep)->image_doubleup(which) == True)
		return True;
	return OXTControl::doubleup(which);
}

void OXTImage::timer(OXTNameRef mptr, OXTParameter *params)
{
	if (OXTNameIsEqualToCaseless(mptr, OXTM_internal))
	{
		if (state & CS_OWN_SELECTION)
		{
			dashoffset++;
			dashoffset &= 0x07;
			OXTRectangle trect = selrect;
			trect.x += rect.x;
			trect.y += rect.y;
			// MW-2011-08-18: [[ Layers ]] Redraw the affected rect.
			layer_redrawrect(trect);
			if (state & CS_MAGNIFY)
				magredrawdest(trect);
			OXTscreen->addtimer(this, OXTM_internal, OXTInterfaceRateSettings() . move_speed);
		}
		else
			if ((isvisible() || m_needs) && irepeatcount && m_rep != nil && m_rep->GetFrameCount() > 1)
			{
                // MM-2014-07-31: [[ ThreadedRendering ]] Flag that there is no longer an image animation message pending.
                m_animate_posted = false;
                
				advanceframe();
				if (irepeatcount)
				{
					// IM-2014-11-25: [[ ImageRep ]] Use ImageRep method to get frame duration
					uint32_t t_frame_duration;
					// OXT-Beyond: through the frameDurations and playRate
					if (getplaybackframeduration(currentframe, t_frame_duration))
						OXTscreen->addtimer(this, OXTM_internal, t_frame_duration);
				}
			}
	}
	else if (OXTNameIsEqualToCaseless(mptr, OXTM_internal2))
		{
			if (state & CS_MAGNIFY)
			{
				switch (getstack()->gettool(this))
				{
				case T_BROWSE:
				case T_POINTER:
				case T_IMAGE:
				case T_BRUSH:
				case T_BUCKET:
				case T_CURVE:
				case T_DROPPER:
				case T_ERASER:
				case T_LASSO:
				case T_LINE:
				case T_OVAL:
				case T_PENCIL:
				case T_POLYGON:
				case T_RECTANGLE:
				case T_REGULAR_POLYGON:
				case T_ROUND_RECT:
				case T_SELECT:
				case T_SPRAY:
				case T_TEXT:
					{
						if (!(state & CS_OWN_SELECTION))
						{
							dashoffset++;
							dashoffset &= 0x07;
						}
						OXTRectangle trect = OXTU_reduce_rect(magrect, -MAG_WIDTH);
						trect.x += rect.x;
						trect.y += rect.y;
						// MW-2011-08-18: [[ Layers ]] Redraw the affected rect.
						layer_redrawrect(trect);
						OXTscreen->addtimer(this, OXTM_internal2, OXTInterfaceRateSettings() . move_speed);
					}
					break;
				default:
					endmag(True);
					break;
				}
			}
		}
		else
			OXTControl::timer(mptr, params);
}

void OXTImage::applyrect(const OXTRectangle &nrect)
{
	OXTRectangle orect = rect;
	rect = nrect;

	// IM-2013-12-17: [[ Bug 11604 ]] Notify mutable image rep of change in image rect
	if (m_rep != nil && m_rep->GetType() == kOXTImageRepMutable)
		static_cast<OXTMutableImageRep*>(m_rep)->owner_rect_changed(rect);
	
	if (!(state & CS_SIZE) || !(state & CS_EDITED))
	{
		// IM-2013-04-15: [[ BZ 10827 ]] if the image has rotation then apply_transform()
		// will reset the rect otherwise it will stay as set, in which case we can avoid
		// the call to apply_transform() and any costly image loading that might cause
		if (angle != 0)
		apply_transform();
		if ((rect.width != orect.width || rect.height != orect.height) && m_rep != nil)
		{
			layer_rectchanged(orect, true);
			notifyneeds(false);
		}
	}
}

void OXTImageSetMask(OXTImageBitmap *p_bitmap, uint8_t *p_mask_data, uindex_t p_mask_size, bool p_is_alpha)
{
	// OXT-Beyond: there are no rows to share the data out to. (The image tool makes an image
	//   without a size when it is dragged to the left or up. The engine stood still here)
	if (p_bitmap->height == 0)
		return;

	uint32_t t_mask_stride = OXTMin(p_mask_size / p_bitmap->height, p_bitmap->width);
	uint32_t t_width = t_mask_stride;

	uint8_t *t_src_ptr = p_mask_data;
	uint8_t *t_dst_ptr = (uint8_t*)p_bitmap->data;
	for (uindex_t y = 0; y < p_bitmap->height; y++)
	{
		uint8_t *t_src_row = t_src_ptr;
		uint32_t *t_dst_row = (uint32_t*)t_dst_ptr;
		for (uindex_t x = 0; x < t_width; x++)
		{
			uint8_t t_r, t_g, t_b, t_alpha;
			OXTGPixelUnpackNative(*t_dst_row, t_r, t_g, t_b, t_alpha);
			
			t_alpha = *t_src_row++;
			
			// with maskdata, nonzero is fully opaque
			if (!p_is_alpha && t_alpha > 0)
				t_alpha = 0xFF;
			*t_dst_row++ = OXTGPixelPackNative(t_r, t_g, t_b, t_alpha);
		}
		t_src_ptr += t_mask_stride;
		t_dst_ptr += p_bitmap->stride;
	}

	OXTImageBitmapCheckTransparency(p_bitmap);
}

void OXTImage::select()
{
	OXTControl::select();
	if (state & CS_MAGNIFY)
		magredrawdest(rect);
}

void OXTImage::deselect()
{
	OXTControl::deselect();
	if (state & CS_MAGNIFY)
		magredrawdest(rect);
}

void OXTImage::undo(Ustruct *us)
{
	switch (us->type)
	{
	case UT_PAINT:
		{
			// The image has another picture than the one that was painted in when it was
			// saved or copied, say, or got new data. The painting can be taken back in it
			// if it has the same size.
			if (!isediting() && !reopenediting(us->ud.picture))
				break;

			static_cast<OXTMutableImageRep*>(m_rep)->image_undo(us);
		}
		break;
	default:
		OXTControl::undo(us);
	}
}

void OXTImage::freeundo(Ustruct *us)
{
	switch (us->type)
	{
	case UT_PAINT:
		OXTImageFreeBitmap(us->ud.picture);
		us->ud.picture = nil;
		break;
	default:
		OXTControl::freeundo(us);
		break;
	}
}

OXTControl *OXTImage::clone(Boolean attach, Object_pos p, bool invisible)
{
	recompress();
	OXTImage *newiptr = new (nothrow) OXTImage(*this);
	if (attach)
		newiptr->attach(p, invisible);
	return newiptr;
}

Boolean OXTImage::maskrect(const OXTRectangle &srect)
{
	if (!(flags & F_VISIBLE || showinvisible()))
		return False;
	OXTRectangle drect = OXTU_intersect_rect(srect, rect);
	if (drect.width == 0 || drect.height == 0)
		return False;
	if (srect.width != 1 || srect.height != 1)
		return True; // selection rect is not masked
	if (state & CS_IMAGE_PM && !(state & CS_MASK_PM))
		return True;

	// MW-2007-09-11: [[ Bug 5177 ]] If the object is currently selected, make its mask the whole rectangle
	OXTGImageFrame t_frame;
	if (!getstate(CS_SELECTED) && m_rep != nil && m_rep->LockImageFrame(currentframe, getdevicescale(), t_frame))
	{
		int32_t t_x = srect.x - rect.x;
		int32_t t_y = srect.y - rect.y;
		if (m_has_transform)
		{
			OXTGAffineTransform t_inverted = OXTGAffineTransformInvert(m_transform);
			OXTGPoint t_src_point = OXTGPointApplyAffineTransform(OXTGPointMake(t_x, t_y), t_inverted);
			t_x = OXTRealToInteger<int32_t>(t_src_point.x);
			t_y = OXTRealToInteger<int32_t>(t_src_point.y);
		}
		
		// IM-2013-10-30: [[ FullscreenMode ]] Account for image density when locating pixel position
		// IM-2014-08-07: [[ Bug 13021 ]] Split density into x / y scale components
		t_x = OXTRealToInteger<int32_t>(t_x * t_frame.x_scale);
		t_y = OXTRealToInteger<int32_t>(t_y * t_frame.y_scale);
		
		uint32_t t_width, t_height;
		t_width = OXTGImageGetWidth(t_frame.image);
		t_height = OXTGImageGetHeight(t_frame.image);

		uint32_t t_pixel = 0;
		if (t_x >= 0 && t_y >= 0 && (uint32_t)t_x < t_width && (uint32_t)t_y < t_height)
			(void)OXTGImageGetPixel(t_frame.image, t_x, t_y, t_pixel);

		m_rep->UnlockImageFrame(currentframe, t_frame);
		return OXTGPixelGetNativeAlpha(t_pixel) != 0;
	}
	else
		return True;
}

// MW-2011-09-20: [[ Collision ]] The image's shape depends on its properties.
bool OXTImage::lockshape(OXTObjectShape& r_shape)
{
	// Make sure we consider the case where only the image bits are rendered.
	if (getflag(F_SHOW_BORDER) ||
	    (getstate(CS_KFOCUSED) && (extraflags & EF_NO_FOCUS_BORDER) == 0) ||
		getcompression() == F_PICT || m_rep == nil)
	{
		r_shape . type = kOXTObjectShapeComplex;
		r_shape . bounds = getrect();
		return true;
	}
	
	OXTRectangle t_bounds;
	t_bounds = getrect();
	
	OXTPoint t_origin;
	t_origin = OXTPointMake(t_bounds.x, t_bounds.y);

	return lockbitmapshape(t_bounds, t_origin, r_shape);
}

// IM-2013-10:16: [[ ResIndependence ]] Split out image bitmap shape functionality for use
// when locking button icon shapes
bool OXTImage::lockbitmapshape(const OXTRectangle &p_bounds, const OXTPoint &p_origin, OXTObjectShape &r_shape)
{
	bool t_mask, t_alpha;
	OXTImageBitmap *t_bitmap = nil;
	
	if (!lockbitmap(t_bitmap, true))
		return false;
	
	t_mask = OXTImageBitmapHasTransparency(t_bitmap, t_alpha);
	
	// If the image has no mask, then it is a solid rectangle.
	if (!t_mask)
	{
		OXTRectangle t_rect;
		t_rect = getrect();
		
		r_shape . type = kOXTObjectShapeRectangle;
		r_shape . bounds = p_bounds;
		r_shape . rectangle = OXTRectangleMake(p_origin . x, p_origin . y, t_rect . width, t_rect . height);
		unlockbitmap(t_bitmap);
		return true;
	}
	
	// Otherwise we have a nice mask to pass back!
	// IM-2014-08-01: [[ Bug 13021 ]] lockbitmap() always returns an image with 1.0 scale
	r_shape . type = kOXTObjectShapeMask;
	r_shape . bounds = p_bounds;
	r_shape . mask . origin . x = p_origin . x;
	r_shape . mask . origin . y = p_origin . y;
	r_shape . mask . bits = t_bitmap;
	r_shape . mask . scale = 1.0;
	return true;
}

void OXTImage::unlockshape(OXTObjectShape& p_shape)
{
	if (p_shape . type == kOXTObjectShapeMask)
		unlockbitmap(p_shape . mask . bits);
}

//-----------------------------------------------------------------------------
//  Redraw Management

// MW-2011-09-06: [[ Redraw ]] Added 'sprite' option - if true, ink and opacity are not set.
void OXTImage::draw(OXTDC *dc, const OXTRectangle& p_dirty, bool p_isolated, bool p_sprite)
{
	OXTRectangle dirty;
	dirty = p_dirty;

	/* OVERHAUL - REVISIT - not sure setting F_OPAQUE has any effect here */
	//if (maskimagealpha != NULL)
	//	flags &= ~F_OPAQUE;
	//else
	//	flags |= F_OPAQUE;
	
	if (!p_isolated)
	{
		// MW-2011-09-06: [[ Redraw ]] If rendering as a sprite, don't change opacity or ink.
		if (!p_sprite)
		{
			dc -> setfunction(ink);
			dc -> setopacity(blendlevel * 255 / 100);
		}
	}

	bool t_need_group = false;
	if (!p_isolated)
	{
		// MW-2009-06-10: [[ Bitmap Effects ]]
		t_need_group = getflag(F_SHOW_BORDER) || getstate(CS_KFOCUSED) || getcompression() == F_PICT || m_bitmap_effects != NULL;
		if (t_need_group)
		{
			if (m_bitmap_effects == NULL)
				dc -> begin(false);
			else
			{
				if (!dc -> begin_with_effects(m_bitmap_effects, rect))
					return;
				dirty = dc -> getclip();
			}
		}
	}

	int2 xorigin;
	int2 yorigin;

	OXTRectangle trect;
	trect = OXTU_intersect_rect(dirty, getrect());
	uint32_t t_pixwidth, t_pixheight;
	getgeometry(t_pixwidth, t_pixheight);
	if (state & CS_SIZE && state & CS_EDITED && (t_pixwidth != rect.width || t_pixheight != rect.height))
		compute_gravity(trect, xorigin, yorigin);
	else
	{
		xorigin = trect.x - rect.x;
		yorigin = trect.y - rect.y;
	}
	drawme(dc, xorigin, yorigin, trect.width, trect.height, trect.x, trect.y, trect.width, trect.height);

	if (getflag(F_SHOW_BORDER))
	{
		if (getflag(F_3D))
			draw3d(dc, rect, ETCH_RAISED, borderwidth);
		else
			drawborder(dc, rect, borderwidth);
	}

	if (getstate(CS_KFOCUSED))
		drawfocus(dc, p_dirty);

	if (!p_isolated)
	{
		if (t_need_group)
			dc -> end();

		if (isediting())
			static_cast<OXTMutableImageRep*>(m_rep)->drawsel(dc);

		if (getstate(CS_MAGNIFY))
			drawmagrect(dc);
	}
}

//  Redraw Management
//-----------------------------------------------------------------------------

// MW-2012-03-28: [[ Bug 10130 ]] This is a no-op as the image object has no
//   font.
bool OXTImage::recomputefonts(OXTFontRef p_parent_font, bool p_force)
{
	return false;
}

///////////////////////////////////////////////////////////////////////////////

bool OXTImage::getclipboardtext(OXTDataRef& r_data)
{
	bool t_success = true;
	
	recompress();
	// OXT-Beyond: the clipboard has the data the image would save.
	if (!ensurecompressed())
		return false;
	if (getcompression() == F_RLE)
	{
		OXTImageBitmap *t_bitmap = nil;
		t_success = lockbitmap(t_bitmap, false);

		if (t_success)
			t_success = OXTImageCreateClipboardData(t_bitmap, r_data);
		unlockbitmap(t_bitmap);
	}
	else if (m_rep != nil)
	{
		OXTImageRepType t_type = m_rep->GetType();
		void *t_bytes = nil;
		uindex_t t_size = 0;
		if (t_type == kOXTImageRepResident)
			static_cast<OXTResidentImageRep*>(m_rep)->GetData(t_bytes, t_size);
		else if (t_type == kOXTImageRepVector)
			static_cast<OXTVectorImageRep*>(m_rep)->GetData(t_bytes, t_size);
		else
			t_success = false;
		
		if (t_success)
			t_success = OXTDataCreateWithBytes((const char_t *)t_bytes, t_size, r_data);
	}
	else
		t_success = false;
	
	return t_success;
}

///////////////////////////////////////////////////////////////////////////////

void OXTImage::flip(bool p_horz)
{
	// Invert the flip states.
	if (p_horz)
		m_flip_x = !m_flip_x;
	else
		m_flip_y = !m_flip_y;
	
	// Update the transform.
	apply_transform();

	// Ensure we redraw.
	layer_redrawall();
	notifyneeds(false);
}

void OXTImage::apply_transform()
{
	uindex_t t_width = rect.width;
	uindex_t t_height = rect.height;
	getsourcegeometry(t_width, t_height);

	// MW-2013-10-25: [[ Bug 11300 ]] Make sure we apply a flip transform if
	//   required and there are no other transforms to apply.
	if (angle != 0)
		rotate_transform(angle);
	else if (rect.width != t_width || rect.height != t_height)
		resize_transform();
	else if (m_flip_x || m_flip_y)
		flip_transform();
	else
		m_has_transform = false;
	
	if (m_resampled_rep != nil && !(m_has_transform && OXTGAffineTransformIsRectangular(m_transform) && m_resampled_rep->Matches(rect.width, rect.height, m_transform.a < 0.0, m_transform.d < 0.0, m_rep)))
	{
		m_resampled_rep->Release();
		m_resampled_rep = nil;
	}
}

// OXT-Beyond: (from drawme, so that OXTControl::redraw can ask for it before it
//   decides what is drawn)
bool OXTImage::updaterect(void)
{
	if (m_rep == nil || ((state & CS_SIZE) && (state & CS_EDITED)))
		return false;

	OXTRectangle t_old_rect;
	t_old_rect = rect;
	apply_transform();

	return !OXTU_equal_rect(rect, t_old_rect);
}

///////////////////////////////////////////////////////////////////////////////

void OXTImage::sourcerectchanged(OXTRectangle p_new_rect)
{
	OXTRectangle t_old_rect = rect;
	rect = p_new_rect;
	layer_rectchanged(t_old_rect, true);
}

void OXTImage::invalidate_rep(OXTRectangle &p_rect)
{
	layer_redrawrect(p_rect);

	if (state & CS_MAGNIFY)
		magredrawdest(p_rect);
}

bool OXTImage::isediting() const
{
	return m_rep != nil && m_rep->GetType() == kOXTImageRepMutable;
}

bool OXTImage::iseditingtosize() const
{
	uindex_t t_width, t_height;
	return isediting() && angle == 0 && m_rep->GetGeometry(t_width, t_height)
	        && t_width == rect.width && t_height == rect.height;
}

bool OXTImage::canedit() const
{
	return isediting()
	        && (static_cast<OXTMutableImageRep *>(m_rep)->isbusy() || iseditingtosize());
}

bool OXTImage::convert_to_mutable()
{
	// referenced images cannot be edited
	if (getflag(F_HAS_FILENAME))
		return false;

	if (canedit())
		return true;

	bool t_success = true;

	OXTMutableImageRep *t_rep = nil;
	OXTImageBitmap *t_bitmap = nil;
	if (m_rep != nil)
	{
		t_success = lockbitmap(t_bitmap, true);
		if (t_success)
			t_success = OXTMutableImageRep::Create(this, t_bitmap, t_rep);
		unlockbitmap(t_bitmap);
	}
	else
	{
		t_success = OXTImageBitmapCreate(rect.width, rect.height, t_bitmap);
		if (t_success)
		{
			OXTImageBitmapClear(t_bitmap);
			t_success = OXTMutableImageRep::Create(this, t_bitmap, t_rep);
		}
		OXTImageFreeBitmap(t_bitmap);
	}

	if (t_success)
	{
		{
			OXTScrollMessagesWait t_wait;
			setrep(t_rep);
			// MW-2010-12-14: [[ Bug 9240 ]] Make sure the angle is reset to 0 (as we've
			//   ditched the 'original' data now).
			angle = 0;
		}

		// (A field that shows the image can have scrolled, and a handler of that have
		// given the image something else, or deleted it)
		t_success = isediting();
	}
	else
		OXTOrTellIfNoMemory(false);

	return t_success;
}

// Makes the picture that the image has one to edit, as it is: the image goes on to show it at
// the size and the angle that it has. It must have the size of another picture.
bool OXTImage::reopenediting(const OXTImageBitmap *p_like)
{
	uindex_t t_width, t_height;
	if (p_like == nil || m_rep == nil || getflag(F_HAS_FILENAME)
	    || m_rep->GetType() == kOXTImageRepVector
	    || !m_rep->GetGeometry(t_width, t_height)
	    || t_width != p_like->width || t_height != p_like->height)
		return false;

	OXTMutableImageRep *t_rep = nil;
	OXTImageBitmap *t_bitmap = nil;
	OXTImageRep *t_old_rep = m_rep;
	bool t_success = false;
	if (t_old_rep->LockBitmap(0, 1.0, t_bitmap))
	{
		t_success = OXTMutableImageRep::Create(this, t_bitmap, t_rep);
		t_old_rep->UnlockBitmap(0, t_bitmap);
	}
	if (!t_success)
		return false;

	setrep(t_rep);

	return isediting();
}

void OXTImage::startediting(uint16_t p_which)
{
	bool t_success = convert_to_mutable();

	if (t_success)
	{
		static_cast<OXTMutableImageRep*>(m_rep)->image_mfocus(mx, my);
		static_cast<OXTMutableImageRep*>(m_rep)->image_mdown(p_which);
	}
}

void OXTImage::finishediting()
{
	if (!isediting())
		return;

	OXTScrollMessagesWait t_wait;

	if (getedited() == this)
		editedimage = nil;

	if (getactive() == this)
		activeimage = nil;

	// (What was moved with the select tool, or pasted, is where it is seen. The dashes
	// around it go)
	if (static_cast<OXTMutableImageRep *>(m_rep)->has_selection())
		layer_redrawall();
	static_cast<OXTMutableImageRep *>(m_rep)->putdownsel();

	OXTImageRep *t_rep = m_rep;
	OXTImageBitmap *t_bitmap = nil;

	// (An angle that was set since the editing began turns this picture, so it stays)
	uint2 t_angle = angle;

	// OXT-Beyond: a picture that a PNG or JPEG cannot hold (wider than they may
	//   be, or with no pixels) was left as it was here, and the image was saved
	//   without it.
	if (t_rep->LockBitmap(0, 1.0, t_bitmap) && !setbitmap(t_bitmap, 1.0))
		setrlebitmap(t_bitmap);
	t_rep->UnlockBitmap(0, t_bitmap);

	angle = t_angle;

	// (Without memory for that the picture stays as it was painted. It is there, and is compressed
	// another time: when the image is closed, or saved.)
}

///////////////////////////////////////////////////////////////////////////////

void OXTImage::setrep(OXTImageRep *p_rep)
{
	if (p_rep == m_rep)
		return;

	OXTImageRep *t_rep = nil;
	if (p_rep != nil)
		t_rep = p_rep->Retain();

	if (m_rep != nil)
		m_rep->Release();

	m_rep = t_rep;

	m_has_transform = false;
	if (m_resampled_rep != nil)
	{
		m_resampled_rep->Release();
		m_resampled_rep = nil;
	}
	
	// IM-2013-03-11: [[ BZ 10723 ]] If we have a new image, ensure that the current frame falls within the new framecount
	// IM-2013-04-15: [[ BZ 10827 ]] Skip this check if the currentframe is 0 (preventing unnecessary image loading)
	if (currentframe != 0)
		setframe(currentframe);

	notifyneeds(false);
}

bool OXTImage::setfilename(OXTStringRef p_filename)
{
	OXTScrollMessagesWait t_wait;

	bool t_success = true;

	if (OXTStringIsEmpty(p_filename))
	{
		setrep(nil);
		flags &= ~(F_COMPRESSION | F_TRUE_COLOR | F_NEED_FIXING);
		flags &= ~F_HAS_FILENAME;
		
		OXTValueAssign(filename, p_filename);
		
		return true;
	}
    
	OXTImageRep *t_rep = nil;

	if (t_success)
	{
		t_success = OXTImageGetRepForReferenceWithStackContext(p_filename, getstack(), t_rep);

		// MM-2013-11-27: [[ Bug 11522 ]] If we can't get the image rep, make sure we still store the filename.
		if (t_success)
		{
			setrep(t_rep);
			if (t_rep != nil)
				t_rep->Release();
			
			flags &= ~(F_COMPRESSION | F_TRUE_COLOR | F_NEED_FIXING);
			flags |= F_HAS_FILENAME;
			
            OXTValueAssign(filename, p_filename);
		}
		else
		{
			setrep(nil);
			flags &= ~(F_COMPRESSION | F_TRUE_COLOR | F_NEED_FIXING);
			flags |= F_HAS_FILENAME;
			
            OXTValueAssign(filename, p_filename);
		}		
	}

	return t_success;	
}

/* Special case used by set_gif() */
bool OXTImage::setdata(void *p_data, uindex_t p_size)
{
	bool t_success = true;

	OXTImageRep *t_rep = nil;

	t_success = OXTImageRepGetResident(p_data, p_size, t_rep);

	if (t_success)
	{
		// MW-2013-09-05: [[ UnicodifyImage ]] Clear the filename property.
		OXTValueAssign(filename, kOXTEmptyString);
		
		setrep(t_rep);
		t_rep->Release();
	}

	return t_success;
}

bool OXTImage::setbitmap(OXTImageBitmap *p_bitmap, OXTGFloat p_scale, bool p_update_geometry)
{
	OXTScrollMessagesWait t_wait;

	bool t_success = true;

	// OXT-Beyond: while the paintCompression is "none" the new pixels are
	//   held as they are, and compressed only when their data is needed
	//   (ensurecompressed), so a script that sets the imageData many times a
	//   second no longer compresses every frame, nor decompresses it to draw.
	if (OXTInterfaceFormatSettings() . paint_compression == EX_RAW)
		t_success = setuncompressedbitmap(p_bitmap);
	else
	{
		OXTImageCompressedBitmap *t_compressed = nil;

		t_success = OXTImageCompress(p_bitmap, (flags & F_DONT_DITHER) == 0, t_compressed);

		if (t_success)
			t_success = setcompressedbitmap(t_compressed);

		OXTImageFreeCompressedBitmap(t_compressed);
	}

	if (t_success)
	{
		angle = 0;
		// IM-2013-10-30: [[ FullscreenMode ]] REVISIT: currently, the scale will always be 1.0 but if it becomes
		// possible to set the bitmap at some other scale this section will need to be revised
		
		if (p_update_geometry)
		{
			if (!(flags & F_LOCK_LOCATION))
			{
				uint32_t t_width, t_height;
				if (getsourcegeometry(t_width, t_height))
				{
					rect . width = t_width;
					rect . height = t_height;
				}
			}
		}
	}

	return t_success;
}

bool OXTImage::setcompressedbitmap(OXTImageCompressedBitmap *p_compressed)
{
	OXTScrollMessagesWait t_wait;

	bool t_success = true;

	OXTImageRep *t_rep = nil;

	switch (p_compressed->compression)
	{
	case F_GIF:
	case F_PNG:
	case F_JPEG:
		t_success = OXTImageRepGetResident(p_compressed->data, p_compressed->size, t_rep);
		break;
	case F_PICT:
		t_success = OXTImageRepGetVector(p_compressed->data, p_compressed->size, t_rep);
		break;
	case F_RLE:
		t_success = OXTImageRepGetCompressed(p_compressed, t_rep);
		break;
	default:
		t_success = false;
	}

	if (t_success)
	{
		setrep(t_rep);
		t_rep->Release();
		flags &= ~(F_HAS_FILENAME | F_COMPRESSION | F_TRUE_COLOR | F_NEED_FIXING);
		flags |= p_compressed->compression;

		if (p_compressed->compression == F_RLE)
		{
			if (p_compressed->color_count == 0)
				flags |= F_TRUE_COLOR;
		}
		
		// MW-2013-09-05: [[ UnicodifyImage ]] Clear the filename property.
		OXTValueAssign(filename, kOXTEmptyString);
	}

	return t_success;
}

// OXT-Beyond: as setcompressedbitmap, with the pixels kept uncompressed. The
//   compression flags are cleared and stay so: the flags say how the data
//   is saved, and these pixels are compressed (ensurecompressed) before
//   anything saves them or reads their data.
bool OXTImage::setuncompressedbitmap(OXTImageBitmap *p_bitmap)
{
	OXTScrollMessagesWait t_wait;

	OXTImageRep *t_rep = nil;
	if (!OXTImageRepCreateUncompressed(p_bitmap, t_rep))
		return false;

	setrep(t_rep);
	t_rep->Release();
	flags &= ~(F_HAS_FILENAME | F_COMPRESSION | F_TRUE_COLOR | F_NEED_FIXING);

	OXTValueAssign(filename, kOXTEmptyString);

	return true;
}

bool OXTImage::ensurecompressed()
{
	if (m_rep == nil || m_rep->GetType() != kOXTImageRepUncompressed)
		return true;

	// The bitmap belongs to the rep, which setcompressedbitmap lets go of, so
	// it is not touched after that. Nothing about the image changes but how
	// it holds its pixels: no angle, size or filename, and nothing to redraw.
	OXTImageBitmap *t_bitmap = static_cast<OXTUncompressedImageRep*>(m_rep)->GetBitmap();

	OXTImageCompressedBitmap *t_compressed = nil;
	bool t_success = OXTImageCompress(t_bitmap, (flags & F_DONT_DITHER) == 0, t_compressed);

	if (t_success)
		t_success = setcompressedbitmap(t_compressed);
	else
		// A picture that a PNG or JPEG cannot hold (wider than they may be, or
		// with no pixels): without its data, the stack it is on could not be
		// saved.
		t_success = setrlebitmap(t_bitmap);

	OXTImageFreeCompressedBitmap(t_compressed);

	return t_success;
}

bool OXTImage::setrlebitmap(OXTImageBitmap *p_bitmap)
{
	OXTImageCompressedBitmap *t_compressed = nil;
	bool t_success = OXTImageCompressRLE(p_bitmap, t_compressed) &&
		setcompressedbitmap(t_compressed);

	OXTImageFreeCompressedBitmap(t_compressed);

	return t_success;
}

///////////////////////////////////////////////////////////////////////////////

// IM-2014-05-12: [[ ImageRepUpdate ]] Refactor code common to lockbitmap/copybitmap to this method
// IM-2013-07-26: [[ ResIndependence ]] render the image at the requested size,
// with any transformations (scale, angle) applied
// IM-2024-09-02: [[ Bug 13295 ]] Replace scale param with optional target size.
bool OXTImage::lockbitmap(bool p_premultiplied, bool p_update_transform, const OXTGIntegerSize *p_size, OXTImageBitmap *&r_bitmap)
{
	LockedBitmap *t_lock = nil;
	
	bool t_success;
	t_success = OXTMemoryNew(t_lock);
	
	if (p_update_transform)
		apply_transform();

	// IM-2013-11-06: [[ RefactorGraphics ]] Use common method to get image rep & transform
	// so imagedata & rendered image have the same appearance
	OXTImageRep *t_rep;
	bool t_has_transform;
	OXTGAffineTransform t_transform;
	
	OXTGImageFrame t_frame;
	
	uint32_t t_width, t_height;
	OXTGFloat t_transform_scale;
	
	if (t_success)
		t_success = get_rep_and_transform(t_rep, t_has_transform, t_transform);
	
	if (t_success)
		t_success = t_rep != nil;
	
	// IM-2014-08-01: [[ Bug 13021 ]] We can't reliably determine the image density before
	// locking, so instead we lock the image, then calculate the resulting horizontal &
	// vertical densities.
	if (t_success)
		t_success = t_rep->GetGeometry(t_width, t_height);
	
	OXTGIntegerSize t_size;
	if (p_size == nil)
		t_size = OXTGIntegerSizeMake(rect.width, rect.height);
	else
		t_size = *p_size;

    /* Special case vector image reps - as they don't have pixels! */
    if (t_success &&
        t_rep->GetType() == kOXTImageRepVector)
    {
        /* Start with the identity transform, if none */
		if (!t_has_transform)
			t_transform = OXTGAffineTransformMakeIdentity();
        
        /* Scale from the rect size to the requested size. */
		OXTGFloat t_x_scale, t_y_scale;
		t_x_scale = (OXTGFloat)t_size.width / (OXTGFloat)rect.width;
		t_y_scale = (OXTGFloat)t_size.height / (OXTGFloat)rect.height;
		t_transform = OXTGAffineTransformConcat(OXTGAffineTransformMakeScale(t_x_scale, t_y_scale), t_transform);
        
        OXTImageBitmap *t_bitmap = nullptr;
        t_success = OXTImageBitmapCreate(t_size.width, t_size.height, t_bitmap);
        
        OXTGContextRef t_context = nullptr;
        if (t_success)
        {
            OXTImageBitmapClear(t_bitmap);
            t_success = OXTGContextCreateWithPixels(t_bitmap->width, t_bitmap->height, t_bitmap->stride, t_bitmap->data, true, t_context);
        }
        
        if (t_success)
        {
            OXTGContextConcatCTM(t_context, t_transform);
            
            auto t_vector_rep = static_cast<OXTVectorImageRep *>(t_rep);
            
            void* t_data;
            uindex_t t_data_size;
            t_vector_rep->GetData(t_data, t_data_size);
            
            OXTGPaintRef t_current_color;
            getcurrentcolor(t_current_color);
            
            // (In its own size: the transform gives it the size that is asked for)
            OXTGContextPlaybackRectOfDrawing(t_context, OXTMakeSpan((const byte_t*)t_data, t_data_size), OXTGRectangleMake(0, 0, t_width, t_height), OXTGRectangleMake(0, 0, t_width, t_height), t_current_color);
            
            OXTGPaintRelease(t_current_color);
            
            // (A picture that has less than there is to see is none)
            t_success = !OXTNoMemoryIsWhy();
        }
        
        OXTGContextRelease(t_context);
        
        if (t_success)
        {
            OXTImageBitmapCheckTransparency(t_bitmap);
            if (!p_premultiplied)
            {
                OXTImageBitmapUnpremultiply(t_bitmap);
            }
            
            t_lock->bitmap = t_bitmap;
        }
        else
        {
            OXTImageFreeBitmap(t_bitmap);
        }
        
        return keeplock(t_success, t_lock, r_bitmap);
    }

	if (t_success)
	{
		if (!t_has_transform)
			t_transform = OXTGAffineTransformMakeIdentity();
		
		// IM-2014-09-02: [[ Bug 13295 ]] Adjust transform to fit transformed image within target size
		OXTGFloat t_x_scale, t_y_scale;
		t_x_scale = (OXTGFloat)t_size.width / (OXTGFloat)rect.width;
		t_y_scale = (OXTGFloat)t_size.height / (OXTGFloat)rect.height;
		t_transform = OXTGAffineTransformConcat(OXTGAffineTransformMakeScale(t_x_scale, t_y_scale), t_transform);
		
		t_transform_scale = OXTGAffineTransformGetEffectiveScale(t_transform);
		t_success = t_rep->LockImageFrame(currentframe, t_transform_scale, t_frame);
	}

	if (t_success)
	{
		// IM-2014-08-01: [[ Bug 13021 ]] Scale image frame size -> logical size
		t_transform = OXTGAffineTransformConcat(t_transform, OXTGAffineTransformMakeScale(t_width / (OXTGFloat)OXTGImageGetWidth(t_frame.image), t_height / (OXTGFloat)OXTGImageGetHeight(t_frame.image)));
		
		bool t_copy_pixels;
		t_copy_pixels = OXTGAffineTransformIsIdentity(t_transform);

		if (t_copy_pixels && !p_premultiplied)
		{
			// IM-2014-08-01: [[ Bug 13021 ]] The locked frame has premultiplied alpha,
			// so we have to release and lock the unpremultiplied bitmap frame.
			t_rep->UnlockImageFrame(currentframe, t_frame);
			
			OXTImageBitmap *t_bitmap;
			t_bitmap = nil;
			
			t_success = t_rep->LockBitmap(currentframe, t_transform_scale, t_bitmap);
			
			if (t_success)
			{
				t_lock->bitmap = t_bitmap;
				t_lock->rep = t_rep;
				t_lock->frame = currentframe;
			}
		}
		else if (t_copy_pixels && p_premultiplied)
		{
			OXTGRaster t_raster;
			t_success = OXTGImageGetRaster(t_frame.image, t_raster);

			if (t_success)
				t_success = OXTMemoryNew(t_lock->bitmap);

			if (t_success)
			{
				*t_lock->bitmap = OXTImageBitmapFromOXTGRaster(t_raster);
				t_lock->image = OXTGImageRetain(t_frame.image);
			}
		
			t_rep->UnlockImageFrame(currentframe, t_frame);
		}
		else
		{
			// IM-2013-11-06: [[ RefactorGraphics ]] Factor out transformed image creation code
			// MM-2014-01-27: [[ UpdateImageFilters ]] Updated to use new libgraphics image filter types.
			OXTGImageFilter t_filter;
			t_filter = getimagefilter();
			
			t_success = OXTImageBitmapCreateWithTransformedOXTGImage(t_frame.image, t_transform, t_filter, &t_size, t_lock->bitmap);
			
			if (t_success && !p_premultiplied)
				OXTImageBitmapUnpremultiply(t_lock->bitmap);
			
			t_rep->UnlockImageFrame(currentframe, t_frame);
		}
	}
	
	return keeplock(t_success, t_lock, r_bitmap);
}

// The end of lockbitmap(): unlockbitmap() needs what it gave, if it did
bool OXTImage::keeplock(bool p_is_locked, LockedBitmap *p_lock, OXTImageBitmap *&r_bitmap)
{
	if (!p_is_locked)
	{
		OXTMemoryDelete(p_lock);
		return false;
	}

	p_lock->next = m_locked_bitmaps;
	m_locked_bitmaps = p_lock;
	r_bitmap = p_lock->bitmap;

	return true;
}

// IM-2014-05-12: [[ ImageRepUpdate ]] Reimplement by locking the bitmap and taking
// ownership of the produced bitmap (if the result of transforming the source) or copying it otherwise.
// IM-2013-07-26: [[ ResIndependence ]] render the image with any transformations (scale, angle) applied
// IM-2014-09-02: [[ Bug 13295 ]] Remove unused scale param.
bool OXTImage::copybitmap(bool p_premultiplied, OXTImageBitmap *&r_bitmap)
{
	bool t_success;
	
	OXTImageBitmap *t_bitmap;
	t_bitmap = nil;

    // PM-2014-11-05: [[ Bug 13938 ]] Make sure new alphaData does not add to previous one
	t_success = lockbitmap(t_bitmap, p_premultiplied);

	if (t_success)
	{
		LockedBitmap *t_lock;
		t_lock = m_locked_bitmaps;
		if (t_lock->rep == nil && t_lock->image == nil)
		{
			r_bitmap = t_bitmap;
			m_locked_bitmaps = t_lock->next;
			OXTMemoryDelete(t_lock);
		}
		else
		{
			t_success = OXTImageCopyBitmap(t_bitmap, r_bitmap);
			unlockbitmap(t_bitmap);
		}
	}

	return t_success;
}

bool OXTImage::lockbitmap(OXTImageBitmap *&r_bitmap, bool p_premultiplied, bool p_update_transform)
{
	return lockbitmap(p_premultiplied, p_update_transform, nil, r_bitmap);
}

void OXTImage::unlockbitmap(OXTImageBitmap *p_bitmap)
{
	LockedBitmap **t_link;
	t_link = &m_locked_bitmaps;
	while (*t_link != nil && (*t_link)->bitmap != p_bitmap)
		t_link = &(*t_link)->next;

	LockedBitmap *t_lock;
	t_lock = *t_link;
	if (t_lock == nil)
		return;
	*t_link = t_lock->next;

	if (t_lock->rep != nil)
		t_lock->rep->UnlockBitmap(t_lock->frame, t_lock->bitmap);
	else if (t_lock->image != nil)
	{
		OXTGImageRelease(t_lock->image);
		OXTMemoryDelete(t_lock->bitmap);
	}
	else
		OXTImageFreeBitmap(t_lock->bitmap);

	OXTMemoryDelete(t_lock);
}

///////////////////////////////////////////////////////////////////////////////

uint32_t OXTImage::getcompression()
{
	uint32_t t_compression = F_RLE;

	// IM-2013-10-30: [[ FullscreenMode ]] getDataCompression() now part of base OXTImageRep class
	if (m_rep != nil)
		t_compression = m_rep->GetDataCompression();

	return t_compression;
}

// An image is unadorned if it is not a pict, has no border and no focus border.
bool OXTImage::layer_computeunadorned(void)
{
	return getcompression() != F_PICT && !getflag(F_SHOW_BORDER) && (extraflags & EF_NO_FOCUS_BORDER) != 0;
}

void OXTImage::getrawdata(OXTDataRef& r_data)
{
 	if (m_rep == nil || m_rep->GetType() != kOXTImageRepResident)
    {
        r_data = OXTValueRetain(kOXTEmptyData);
        return;
    }
	
	void *t_data;
	uindex_t t_size;
	static_cast<OXTResidentImageRep*>(m_rep)->GetData(t_data, t_size);
	
	if (!OXTDataCreateWithBytes((const byte_t*)t_data, t_size, r_data))
	{
		OXTNoMemoryTellScript();
		r_data = OXTValueRetain(kOXTEmptyData);
	}
}

bool OXTImage::getsourcegeometry(uint32_t &r_pixwidth, uint32_t &r_pixheight)
{
	// IM-2014-08-01: [[ Bug 13021 ]] GetGeometry() now returns the logical image size, so just pass that through without scaling
	return m_rep != nil && m_rep->GetGeometry(r_pixwidth, r_pixheight);
}

void OXTImage::getgeometry(uint32_t &r_pixwidth, uint32_t &r_pixheight)
{
	// while cropping
	if ((state & CS_EDITED) && (state & CS_SIZE))
	{
		r_pixwidth = m_current_width;
		r_pixheight = m_current_height;
		return;
	}

	if (getsourcegeometry(r_pixwidth, r_pixheight))
		return;

	OXTOrTellIfNoMemory(false);
	r_pixwidth = rect.width;
	r_pixheight = rect.height;
}

OXTGFloat OXTImage::getdevicescale(void)
{
	if (!getstack())
		return 1.0;
	else
		return getstack()->getdevicescale();
}

///////////////////////////////////////////////////////////////////////////////
