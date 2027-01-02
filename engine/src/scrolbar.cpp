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
   Seth Morrow (2026) and Tom Perry (2026); its Git history and CHANGELOG.md
   say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"


#include "util.h"
#include "font.h"
#include "sellst.h"
#include "stack.h"
#include "card.h"
#include "control-host.h"
#include "field.h"
#include "scrolbar.h"
#include "oxterror.h"
#include "param.h"
#include "globals.h"
#include "nomemory.h"
#include "inputstate.h"
#include "interface-settings.h"
#include "dragdrop.h"
#include "oxttheme.h"
#include "theme-geometry.h"

#include "exec.h"


#include <float.h>

real8 OXTScrollbar::markpos;

////////////////////////////////////////////////////////////////////////////////

OXTScrollbar::OXTScrollbar()
{
	flags |= F_HORIZONTAL | F_TRAVERSAL_ON;
	rect.width = rect.height = DEFAULT_SB_WIDTH;
	thumbpos = 0.0;
	thumbsize = 8192.0;
	pageinc = thumbsize;
	lineinc = 512.0;
	// MW-2013-08-27: [[ UnicodifyScrollbar ]] Initialize the members to kOXTEmptyString.
	startstring = OXTValueRetain(kOXTEmptyString);
	endstring = OXTValueRetain(kOXTEmptyString);
	startvalue = 0.0;
	endvalue = 65535.0;
	nffw = 0;
	nftrailing = 0;
	nfforce = 0;
	
	hover_part = WTHEME_PART_UNDEFINED;
	mode = SM_CLEARED;

	linked_control = NULL;
	
	m_embedded = false;
}

OXTScrollbar::OXTScrollbar(const OXTScrollbar &sref) : OXTControl(sref)
{
	thumbpos = sref.thumbpos;
	thumbsize = sref.thumbsize;
	pageinc = sref.pageinc;
	lineinc = sref.lineinc;
	// MW-2013-08-27: [[ UnicodifyScrollbar ]] Initialize the members to the other scrollbars values
	startstring = OXTValueRetain(sref . startstring);
	endstring = OXTValueRetain(sref . endstring);
	startvalue = sref.startvalue;
	endvalue = sref.endvalue;
	nffw = sref.nffw;
	nftrailing = sref.nftrailing;
	nfforce = sref.nfforce;

	hover_part = WTHEME_PART_UNDEFINED;
	mode = SM_CLEARED;

	linked_control = NULL;

	m_embedded = false;
}

OXTScrollbar::~OXTScrollbar()
{
	if (linked_control != NULL)
		linked_control -> unlink(this);
	// MW-2013-08-27: [[ UnicodifyScrollbar ]] Release the string members.
	OXTValueRelease(startstring);
	OXTValueRelease(endstring);
}

Chunk_term OXTScrollbar::gettype() const
{
	return CT_SCROLLBAR;
}

const char *OXTScrollbar::gettypestring()
{
	return OXTscrollbarstring;
}

bool OXTScrollbar::visit_self(OXTObjectVisitor* p_visitor)
{
    return p_visitor -> OnScrollbar(this);
}

void OXTScrollbar::open()
{
	OXTControl::open();

	// MW-2011-02-03: [[ Bug 7861 ]] Should make working with large Mac progress bars better.
	if (opened == 1 && !getflag(F_SB_STYLE))
	{
		uint2 oldwidth = MAC_SB_WIDTH;
		uint2 newwidth = DEFAULT_SB_WIDTH;
		if (IsMacLFAM())
		{
			oldwidth = DEFAULT_SB_WIDTH;
			newwidth = MAC_SB_WIDTH;
		}
		borderwidth = DEFAULT_BORDER;
		if (rect.height == oldwidth)
			rect.height = newwidth;
		if (rect.width == oldwidth)
			rect.width = newwidth;
	}

	updateorientation();
	compute_barsize();
}

Boolean OXTScrollbar::kdown(OXTStringRef p_string, KeySym key)
{
	// OXT-Beyond: the messages of what follows can delete it (isgone)
	OXTObjectKeeper t_keeper(this);

	if (!(state & CS_NO_MESSAGES))
		if (OXTObject::kdown(p_string, key))
			return True;
	Boolean done = False;
	switch (key)
	{
	case XK_Home:
		// OXT-Beyond: to where the scrollbar begins. That was taken to be at 0, so
		//   one from -100 to 100 went to its middle, and one from 100 to 0 to its end
		update(startvalue, OXTM_scrollbar_line_inc);
		done = True;
		break;
	case XK_End:
		update(endvalue, OXTM_scrollbar_end);
		done = True;
		break;
	case XK_Right:
	case XK_Down:
		update(thumbpos + getstep(lineinc), OXTM_scrollbar_line_inc);
		done = True;
		break;
	case XK_Left:
	case XK_Up:
		update(thumbpos - getstep(lineinc), OXTM_scrollbar_line_dec);
		done = True;
		break;
	case XK_Prior:
		update(thumbpos - getstep(pageinc), OXTM_scrollbar_page_dec);
		done = True;
		break;
	case XK_Next:
		update(thumbpos + getstep(pageinc), OXTM_scrollbar_page_inc);
		done = True;
		break;
	default:
		break;
	}
	if (done)
		message_with_valueref_args(OXTM_mouse_up, OXTSTR("1"));
	return done;
}

Boolean OXTScrollbar::mfocus(int2 x, int2 y)
{
	// MW-2007-09-18: [[ Bug 1650 ]] Disabled state linked to thumb size
	if (!(flags & F_VISIBLE || showinvisible())
	    || (issbdisabled() && getstack()->gettool(this) == T_BROWSE))
		return False;
	if (state & CS_SCROLL)
	{
		OXTObjectKeeper t_keeper(this);

		// I.M. [[bz 9559]] disable scrolling where start value & end value are the same
		if (startvalue == endvalue)
			return True;

		real8 newpos;

		double t_thumbsize = thumbsize;
		if (t_thumbsize > fabs(endvalue - startvalue))
			t_thumbsize = fabs(endvalue - startvalue);
		if (flags & F_SCALE)
			t_thumbsize = 0;

		bool t_forward;
		t_forward = (endvalue > startvalue);
		OXTRectangle t_bar_rect, t_thumb_rect, t_thumb_start_rect, t_thumb_end_rect;
		t_bar_rect = compute_bar();
		t_thumb_rect = compute_thumb(markpos);
		t_thumb_start_rect = compute_thumb(startvalue);
		if (t_forward)
			t_thumb_end_rect = compute_thumb(endvalue - t_thumbsize);
		else
			t_thumb_end_rect = compute_thumb(endvalue + t_thumbsize);

		int32_t t_bar_start, t_bar_length, t_thumb_start, t_thumb_length;
		int32_t t_movement;
		if (getstyleint(flags) == F_VERTICAL)
		{
			t_bar_start = t_thumb_start_rect.y;
			t_bar_length = t_thumb_end_rect.y + t_thumb_end_rect.height - t_bar_start;
			t_thumb_start = t_thumb_rect.y;
			t_thumb_length = t_thumb_rect.height;
			t_movement = y - my;
		}
		else
		{
			t_bar_start = t_thumb_start_rect.x;
			t_bar_length = t_thumb_end_rect.x + t_thumb_end_rect.width - t_bar_start;
			t_thumb_start = t_thumb_rect.x;
			t_thumb_length = t_thumb_rect.width;
			t_movement = x - mx;
		}

		t_bar_start += t_thumb_length / 2;
		t_bar_length -= t_thumb_length;

        // AL-2013-07-26: [[ Bug 11044 ]] Prevent divide by zero when computing scrollbar thumbposition
        if (t_bar_length == 0)
            t_bar_length = 1;
        
		int32_t t_new_position;
		t_new_position = t_thumb_start + t_thumb_length / 2 + t_movement;
		t_new_position = OXTU_min(t_bar_start + t_bar_length, OXTU_max(t_bar_start, t_new_position));
		
		if (t_forward)
			newpos = startvalue + ((t_new_position - t_bar_start) / (double)t_bar_length) * (fabs(endvalue - startvalue) - t_thumbsize);
		else
			newpos = startvalue - ((t_new_position - t_bar_start) / (double)t_bar_length) * (fabs(endvalue - startvalue) - t_thumbsize);

		update(newpos, OXTM_scrollbar_drag);
		return True;
	}
	else if (!OXTDragDropIsTarget() && OXTThemeGetCurrent() && OXTThemeGetCurrent()->getthemepropbool(WTHEME_PROP_SUPPORTHOVERING)
	         && OXTU_point_in_rect(rect, x, y) )
	{
		if (!(state & CS_MFOCUSED) && !getstate(CS_SELECTED))
		{
			OXTWidgetInfo winfo;
			winfo.type = (Widget_Type)getwidgetthemetype();
			if (OXTThemeGetCurrent()->iswidgetsupported(winfo.type))
			{
				getwidgetthemeinfo(winfo);
				// OXT-Beyond: where the mouse is now (mx, my is where it was before)
				Widget_Part wpart = OXTThemeGetCurrent()->hittest(winfo,x,y,rect);
				if (wpart != hover_part)
				{
					hover_part = wpart;
					// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
					redrawall();
				}
			}
		}
	}
	return OXTControl::mfocus(x, y);
}

void OXTScrollbar::munfocus()
{
	if (OXTThemeGetCurrent() && hover_part != WTHEME_PART_UNDEFINED && OXTThemeGetCurrent()->getthemepropbool(WTHEME_PROP_SUPPORTHOVERING))
	{
		hover_part = WTHEME_PART_UNDEFINED;
		// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
		redrawall();
	}
	OXTObjectKeeper t_keeper(this);
	OXTControl::munfocus();

	// (It can lose the mouse with the button down, as when its card closes. The press ends then)
	if (!(state & CS_MFOCUSED))
	{
		mode = SM_CLEARED;
		state &= ~CS_SCROLL;
	}
}

// Whether the button went down on it with the browse tool, and what that does goes on
bool OXTScrollbar::ispressed(void) const
{
	return mode != SM_CLEARED || (state & CS_SCROLL) != 0;
}

Boolean OXTScrollbar::mdown(uint2 which)
{
	if (state & CS_MFOCUSED)
		return False;
	if (state & CS_MENU_ATTACHED)
		return OXTObject::mdown(which);
	OXTObjectKeeper t_keeper(this);
	state |= CS_MFOCUSED;
	if (!IsMacEmulatedLF() && flags & F_TRAVERSAL_ON && !(state & CS_KFOCUSED))
		OXTControlGetHost()->SetKeyFocus(getstack(), this);
	Tool tool = state & CS_NO_MESSAGES ? T_BROWSE : getstack()->gettool(this);
	switch (which)
	{
	case Button1:
		switch (tool)
		{
		case T_BROWSE:
		{
			// OXT-Beyond: a handler of this that waits can see the button go up again, and the mouse move on.
			//   What the press does is done once then. It went on for ever (inherited from LiveCode).
			int2 t_x = mx, t_y = my;
			message_with_valueref_args(OXTM_mouse_down, OXTSTR("1"));
			// (A handler of this, or of focusIn, may delete it or leave its card)
			if (isgone() || !opened)
			{
				state &= ~CS_MFOCUSED;
				return True;
			}
			if (flags & F_PROGRESS) //progress bar does not respond to mouse down event
				return False;
			mode = state & CS_MFOCUSED ? getpressmode(mx, my) : getpressmode(t_x, t_y);
			switch (mode)
			{
			case SM_BEGINNING:
				update(startvalue, OXTM_scrollbar_beginning);
				break;
			case SM_END:
				update(endvalue, OXTM_scrollbar_end);
				break;
			case SM_LINEDEC:
			case SM_LINEINC:
				timer(OXTM_internal, NULL);
				if (isgone())
					return True;
				redrawarrow(mode);
				break;
			case SM_PAGEDEC:
			case SM_PAGEINC:
				timer(OXTM_internal, NULL);
				break;
			default:
				if (!(state & CS_MFOCUSED))
					break;
				state |= CS_SCROLL;
				markpos = thumbpos;
				if (IsMacEmulatedLF())
					movethumb(thumbpos--);
				else if (OXTThemeGetCurrent())
				{
					// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
					redrawall();
				}
			}
			if (!(state & CS_MFOCUSED))
				mode = SM_CLEARED;
			break;
		}
		case T_POINTER:
		case T_SCROLLBAR:
			start(True);
			break;
		case T_HELP:
			break;
		default:
			return False;
		}
		break;
	case Button2:
		if (message_with_valueref_args(OXTM_mouse_down, OXTSTR("2")) == ES_NORMAL)
			return True;
		// (As for the first button)
		if (isgone() || !opened)
		{
			state &= ~CS_MFOCUSED;
			return True;
		}
		if (state & CS_MFOCUSED)
			state |= CS_SCROLL;
		{
			OXTRectangle brect = compute_bar();
			uint2 margin;
			margin = flags & F_SCALE ? 0 : barthickness(brect) - 1;
			real8 newpos;
			real8 range = endvalue - startvalue;
			real8 offset = startvalue;
			if (iswinverticalscale())
			{
				// OXT-Beyond: the middle of the thumb goes to the pointer,
				//   as it did with the older look's thumb; this one is
				//   shorter (compute_thumb()). On a bar no longer than its
				//   thumb the pointer's place along the whole bar decides
				margin = compute_thumb(thumbpos).height >> 1;
				if (brect.height <= (margin << 1))
					margin = 0;
			}
			else if (flags & F_SCALE)
				margin = MOTIF_SCALE_THUMB_SIZE >> 1;
			else
				if (OXTInterfaceControlSettings() . proportional_thumbs)
					if (startvalue > endvalue)
						offset += thumbsize / 2.0;
					else
						offset -= thumbsize / 2.0;
				else
					margin = kOXTThemeFixedThumbLength >> 1;
			if (getstyleint(flags) == F_VERTICAL)
				newpos = (my - brect.y - margin) * range
				         / (brect.height - (margin << 1)) + offset;
			else
				newpos = (mx - brect.x - margin) * range
				         / (brect.width - (margin << 1)) + offset;
			update(newpos, OXTM_scrollbar_drag);
			markpos = thumbpos;
		}
		break;
	case Button3:
		message_with_valueref_args(OXTM_mouse_down, OXTSTR("3"));
		break;
	}
	return True;
}

// What a press at a place does (SM_CLEARED: it takes the thumb)
uint2 OXTScrollbar::getpressmode(int2 p_x, int2 p_y)
{
	Widget_Part t_part;
	t_part = WTHEME_PART_THUMB;

	OXTWidgetInfo winfo;
	winfo.type = (Widget_Type)getwidgetthemetype();
	if (OXTThemeGetCurrent() && OXTThemeGetCurrent()->iswidgetsupported(winfo.type))
	{
		getwidgetthemeinfo(winfo);
		t_part = OXTThemeGetCurrent()->hittest(winfo, p_x, p_y, rect);
	}
	else
	{
		// The looks that the engine draws: square arrows at both ends, which a
		// scale does not have
		bool t_vertical;
		t_vertical = getstyleint(flags) == F_VERTICAL;

		OXTRectangle t_bar, t_thumb;
		t_bar = compute_bar();
		t_thumb = compute_thumb(thumbpos);

		int32_t t_arrow;
		t_arrow = flags & F_SCALE ? 0 : barthickness(t_bar) - 1;

		int32_t t_at, t_start, t_end, t_thumb_start, t_thumb_end;
		t_at = t_vertical ? p_y : p_x;
		t_start = t_vertical ? t_bar.y : t_bar.x;
		t_end = t_start + (t_vertical ? t_bar.height : t_bar.width);
		t_thumb_start = t_vertical ? t_thumb.y : t_thumb.x;
		t_thumb_end = t_thumb_start + (t_vertical ? t_thumb.height : t_thumb.width);

		if (t_at < t_start + t_arrow)
			t_part = WTHEME_PART_ARROW_DEC;
		else if (t_at > t_end - t_arrow)
			t_part = WTHEME_PART_ARROW_INC;
		else if (t_at < t_thumb_start)
			t_part = WTHEME_PART_TRACK_DEC;
		else if (t_at > t_thumb_end)
			t_part = WTHEME_PART_TRACK_INC;
	}

	bool t_shift;
	t_shift = (OXTInputGetModifiers() & MS_SHIFT) != 0;
	switch (t_part)
	{
	case WTHEME_PART_ARROW_DEC:
		return t_shift ? SM_BEGINNING : SM_LINEDEC;
	case WTHEME_PART_ARROW_INC:
		return t_shift ? SM_END : SM_LINEINC;
	case WTHEME_PART_TRACK_DEC:
		return SM_PAGEDEC;
	case WTHEME_PART_TRACK_INC:
		return SM_PAGEINC;
	default:
		return SM_CLEARED;
	}
}

// How thick a bar is: its size across
uint2 OXTScrollbar::barthickness(const OXTRectangle& p_bar) const
{
	return getstyleint(flags) == F_VERTICAL ? p_bar.width : p_bar.height;
}

// Whether it has been deleted, or what it is in has. A handler of any message that it
// sends, or that its control sends when it scrolls, can do that. What goes on after such a
// message keeps it in memory (OXTObjectKeeper), but it has no parent any more
bool OXTScrollbar::isgone(void) const
{
	return isdeleted() || !parent.IsValid();
}

Boolean OXTScrollbar::mup(uint2 which, bool p_release)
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
	// OXT-Beyond: a press ends as it began. When a handler chose another tool since, it did not end
	//   (inherited from LiveCode).
	Tool tool = state & CS_NO_MESSAGES || ispressed() ? T_BROWSE : getstack()->gettool(this);
	switch (which)
	{
	case Button1:
		switch (tool)
		{
		case T_BROWSE:
			if (state & CS_SCROLL)
			{
				state &= ~CS_SCROLL;
				if (IsMacEmulatedLF())
					movethumb(thumbpos--);
				else if (OXTThemeGetCurrent())
				{
					// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
					redrawall();
				}
			}
			else
			{
				uint2 oldmode = mode;
				mode = SM_CLEARED;
				if (OXTThemeGetCurrent())
				{
					// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
					redrawall();
				}
				else if (oldmode == SM_LINEDEC || oldmode == SM_LINEINC)
					redrawarrow(oldmode);
			}
			if (!p_release && OXTU_point_in_rect(rect, mx, my))
				message_with_valueref_args(OXTM_mouse_up, OXTSTR("1"));
			else
				message_with_valueref_args(OXTM_mouse_release, OXTSTR("1"));
			break;
		case T_SCROLLBAR:
		case T_POINTER:
			end(true, p_release);
			break;
		case T_HELP:
			help();
			break;
		default:
			return False;
		}
		break;
	case Button2:
	case Button3:
		// OXT-Beyond: this ends the press of the first button as well, if that is still down: nothing tells when
		//   it goes up. Only the thumb that the second button had was let go (inherited from LiveCode).
		if (ispressed())
		{
			mode = SM_CLEARED;
			state &= ~CS_SCROLL;
			// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
			redrawall();
		}
		if (!p_release && OXTU_point_in_rect(rect, mx, my))
			message_with_args(OXTM_mouse_up, which);
		else
			message_with_args(OXTM_mouse_release, which);
		break;
	}
	return True;
}

Boolean OXTScrollbar::doubledown(uint2 which)
{
	if (which == Button1 && getstack()->gettool(this) == T_BROWSE)
		return mdown(which);
	return OXTControl::doubledown(which);
}

Boolean OXTScrollbar::doubleup(uint2 which)
{
	if (which == Button1 && (ispressed() || getstack()->gettool(this) == T_BROWSE))
		return mup(which, false);
	return OXTControl::doubleup(which);
}

void OXTScrollbar::applyrect(const OXTRectangle &nrect)
{
	rect = nrect;
	updateorientation();
	compute_barsize();
}


void OXTScrollbar::timer(OXTNameRef mptr, OXTParameter *params)
{
	if (OXTNameIsEqualToCaseless(mptr, OXTM_internal) ||
		OXTNameIsEqualToCaseless(mptr, OXTM_internal2))
	{
		// MW-2009-06-16: [[ Bug ]] Previously this was only waiting for one
		//   one event (anyevent == True) this meant that it was possible for
		//   the critical 'mouseUp' event to be missed and an effectively
		//   infinite timer loop to be entered if the amount of processing
		//   inbetween timer invocations was too high. So, instead, we process
		//   all events at this point to ensure the mouseUp is handled.
		//   (In the future we should flush mouseUp events to the dispatch queue)
        // MW-2014-04-16: [[ Bug 12183 ]] This wait does not seem to make much
        //   sense. It seems to be so that a mouseUp in a short space of time
        //   stops the scrollbar from moving. This isn't how things should be I
        //   don't think - so commenting it out for now.
        // OXTscreen->wait(OXTInterfaceRateSettings() . sync_rate / 1000.0, True, False); // dispatch mup
		if (state & CS_MFOCUSED && !OXTInputGetButtons())
		{
			mup(Button1, false);
			return;
		}

		if (mode != SM_CLEARED)
		{
			OXTObjectKeeper t_keeper(this);

			const OXTRateSettings& t_rates = OXTInterfaceRateSettings();
			bool t_first = OXTNameIsEqualToCaseless(mptr, OXTM_internal);
			uint2 delay = t_first ? t_rates . repeat_delay : t_rates . repeat_rate;
			// (Without the mouse the press is over: it was a short one, see mdown)
			if (state & CS_MFOCUSED)
				OXTscreen->addtimer(this, OXTM_internal2, delay);
			else if (!t_first)
			{
				mode = SM_CLEARED;
				return;
			}
			switch (mode)
			{
			case SM_LINEDEC:
				update(thumbpos - getstep(lineinc), OXTM_scrollbar_line_dec);
				break;
			case SM_LINEINC:
				update(thumbpos + getstep(lineinc), OXTM_scrollbar_line_inc);
				break;
			case SM_PAGEDEC:
				update(thumbpos - getpresspage(), OXTM_scrollbar_page_dec);
				break;
			case SM_PAGEINC:
				update(thumbpos + getpresspage(), OXTM_scrollbar_page_inc);
				break;
			}
			// OXT-Beyond: a handler of these messages can have deleted it. That ended
			//   the engine here
			if (isgone())
				return;
			if (mode == SM_PAGEDEC || mode == SM_PAGEINC)
			{
				// It goes on for as long as the button is down, until the thumb is
				// where the mouse is. OXT-Beyond: most often it went a page too far
				OXTRectangle t_thumb;
				t_thumb = compute_thumb(thumbpos);
				bool t_vertical, t_goes_on;
				t_vertical = getstyleint(flags) == F_VERTICAL;
				if (mode == SM_PAGEDEC)
					t_goes_on = t_vertical ? my < t_thumb.y : mx < t_thumb.x;
				else
					t_goes_on = t_vertical ? my > t_thumb.y + t_thumb.height : mx > t_thumb.x + t_thumb.width;
				if (!t_goes_on)
					mode = SM_CLEARED;
			}
			if (!(state & CS_MFOCUSED))
				mode = SM_CLEARED;
			// The field or group that it is in scrolls. (When a handler of what it has
			// sent leaves its card, its owner is the stack)
			if (parent->gettype() != CT_CARD && parent->gettype() != CT_STACK)
			{
				OXTControl *cptr = parent.GetAs<OXTControl>();
				cptr->readscrollbars();
			}
		}
	}
#ifdef _MAC_DESKTOP
	else if (OXTNameIsEqualToCaseless(mptr, OXTM_internal3))
		tick(mptr, kProgressTickRate, getflag(F_PROGRESS));
#endif
	else
		OXTControl::timer(mptr, params);
}

// OXT-Beyond: a line or a page (lineinc, pageinc) as a step towards the end of the
// scrollbar, which is less than 0 in one that goes down. Only setting the lineIncrement or
// the pageIncrement gives those two that sign. In a new slider from 100 to 0, or in one
// whose thumbSize was set, a press on one side of the thumb took it to the other side, or
// did nothing at the end, and so did the keys (inherited from LiveCode)
real8 OXTScrollbar::getstep(real8 p_increment) const
{
	if (startvalue < endvalue)
		return fabs(p_increment);
	if (startvalue > endvalue)
		return -fabs(p_increment);
	return p_increment;
}

// How far a press beside the thumb takes it
real8 OXTScrollbar::getpresspage(void) const
{
	if (flags & F_SCALE)
		return getstep(pageinc);

	// What is shown last stays in sight: a line less than a page. (Where a page is less than
	// a line, that goes the other way, as the dictionary says of the pageIncrement)
	return getstep(pageinc) - getstep(lineinc);
}

OXTControl *OXTScrollbar::clone(Boolean attach, Object_pos p, bool invisible)
{
	OXTScrollbar *newscrollbar = new (nothrow) OXTScrollbar(*this);
	if (attach)
		newscrollbar->attach(p, invisible);
	return newscrollbar;
}

// OXT-Beyond: it lies when it is wider than high, and stands otherwise. That was found out
//   only when it was drawn. Until then the `orientation` of one that a script had just made
//   or turned was the old one, and a press on it did what that place does in such a one
//   (inherited from LiveCode)
void OXTScrollbar::updateorientation(void)
{
	flags &= ~F_STYLE;
	if (rect.width > rect.height)
		flags |= F_HORIZONTAL;
	else
		flags |= F_VERTICAL;
}

void OXTScrollbar::compute_barsize()
{
	if (flags & F_SHOW_VALUE && (OXTThemeGetLook() == LF_MOTIF
	                             || getstyleint(flags) == F_VERTICAL))
	{
		if (getstyleint(flags) == F_VERTICAL)
		{
			uint2 twidth = rect.width != 0 ? rect.width : 1;
			barsize = OXTU_max(nffw, 1);
			// MW-2013-08-27: [[ UnicodifyScrollbar ]] Use OXTString primitives.
			if (OXTStringGetLength(startstring) > barsize)
				barsize = OXTStringGetLength(startstring);
			if (OXTStringIsEmpty(endstring))
				barsize = OXTU_max(barsize, 5);
			else
                barsize = OXTU_max((uindex_t)barsize, OXTStringGetLength(endstring));
            // MM-2014-04-16: [[ Bug 11964 ]] Pass through the transform of the stack to make sure the measurment is correct for scaled text.
            barsize *= OXTFontMeasureText(m_font, OXTSTR("0"), getstack() -> getdevicetransform());
			barsize = twidth - (barsize + barsize * (twidth - barsize) / twidth);
		}
		else
		{
			uint2 theight = rect.height;
			barsize = theight - gettextheight();
		}
	}
	else
		if (getstyleint(flags) == F_VERTICAL)
			barsize = rect.width;
		else
			barsize = rect.height;
}

OXTRectangle OXTScrollbar::compute_bar()
{
	OXTRectangle brect = rect;
	if (flags & F_SHOW_VALUE && (OXTThemeGetLook() == LF_MOTIF
	                             || getstyleint(flags) == F_VERTICAL))
	{
		if (getstyleint(flags) == F_VERTICAL)
			brect.width = barsize;
		else
		{
			brect.y += brect.height - barsize;
			brect.height = barsize;
		}
	}
	return brect;
}

OXTRectangle OXTScrollbar::compute_thumb(real8 pos)
{
	OXTWidgetInfo winfo;
	winfo.type = (Widget_Type)getwidgetthemetype();
	getwidgetthemeinfo(winfo);

	OXTWidgetScrollBarInfo *t_values;
	t_values = (OXTWidgetScrollBarInfo *)winfo.data;
	t_values->thumbpos = pos;

	if (OXTThemeGetCurrent() && OXTThemeGetCurrent()->iswidgetsupported(winfo.type))
	{
		OXTRectangle thumb;
		thumb = kOXTEmptyRectangle;
		winfo.part = WTHEME_PART_THUMB;
		OXTThemeGetCurrent()->getwidgetrect(winfo,WTHEME_METRIC_PARTSIZE,rect,thumb);
		return thumb;
	}

	bool t_vertical;
	t_vertical = getstyleint(flags) == F_VERTICAL;

	OXTRectangle trect = compute_bar();
	// OXT-Beyond: a vertical scale in the Windows look has no border,
	//   as a horizontal one has none
	if (flags & F_SHOW_BORDER && (OXTThemeGetLook() == LF_MOTIF || !(flags & F_SCALE)
	                              || t_vertical)
	    && !iswinverticalscale())
	{
		if (IsMacEmulatedLF())
			trect = OXTU_reduce_rect(trect, 1);
		else
			trect = OXTU_reduce_rect(trect, borderwidth);
	}

	uint2 t_thickness;
	t_thickness = t_vertical ? trect.width : trect.height;

	if (!(flags & F_SCALE))
	{
		// (A short one has none)
		if (thumbsize == 0 || (t_vertical ? rect.height <= rect.width * 3 : rect.width <= rect.height * 3))
			return kOXTEmptyRectangle;
		return OXTThemeLookScrollbarGetThumb(trect, t_vertical, *t_values, IsMacEmulatedLF() ? t_thickness : MIN_THUMB_SIZE, OXTInterfaceControlSettings() . proportional_thumbs);
	}

	if (iswinverticalscale() || (!t_vertical && OXTThemeGetLook() == LF_WIN95))
	{
		// Win95's thumb gets shorter with the bar: beside it there is place for the ticks
		uint2 t_length;
		if (t_thickness < WIN_SCALE_HEIGHT)
			t_length = t_thickness * WIN_SCALE_THUMB_WIDTH / WIN_SCALE_HEIGHT;
		else
			t_length = WIN_SCALE_THUMB_WIDTH;
		t_thickness = OXTU_min(WIN_SCALE_HEIGHT, t_thickness);
		// OXT-Beyond: a bar too narrow for it has a thumb a pixel across, not one
		//   that wraps round
		if (t_vertical)
			t_thickness = t_thickness > 6 ? t_thickness - 6 : 1;
		else
			t_thickness -= 6;
		return OXTThemeLookScaleGetThumb(trect, t_vertical, *t_values, t_length, t_thickness);
	}

	if (!t_vertical && OXTThemeGetLook() == LF_MAC)
	{
		trect.x += 7;
		trect.width -= 11;
		return OXTThemeLookScaleGetThumb(trect, t_vertical, *t_values, MAC_SCALE_THUMB_SIZE, 16);
	}

	return OXTThemeLookScaleGetThumb(trect, t_vertical, *t_values, MOTIF_SCALE_THUMB_SIZE, t_thickness);
}

void OXTScrollbar::update(real8 newpos, OXTNameRef mess)
{
	real8 oldpos = thumbpos;
	real8 ts = thumbsize;
	if (thumbsize > fabs(endvalue - startvalue))
		ts = thumbsize = fabs(endvalue - startvalue);
	if (flags & F_SB_STYLE)
		ts = 0;
	if (startvalue < endvalue)
		if (newpos < startvalue)
			thumbpos = startvalue;
		else
			if (newpos + ts > endvalue)
				thumbpos = endvalue - ts;
			else
				thumbpos = newpos;
	else
		if (newpos > startvalue)
			thumbpos = startvalue;
		else
			if (newpos - ts < endvalue)
				thumbpos = endvalue + ts;
			else
				thumbpos = newpos;
	
	if (thumbpos != oldpos)
		signallisteners(P_THUMB_POS);
	
	if ((thumbpos != oldpos || mode == SM_LINEDEC || mode == SM_LINEINC)
	        && opened && (flags & F_VISIBLE || showinvisible()))
	{
		if (thumbpos != oldpos)
		{
			// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
			redrawall();
		}
		OXTAutoStringRef t_data;
		if (OXTOrTellScript(OXTU_r8tos(thumbpos, nffw, nftrailing, nfforce, &t_data)))
		{
			switch (message_with_valueref_args(mess, *t_data))
			{
			case ES_NOT_HANDLED:
			case ES_PASS:
				if (!OXTNameIsEqualToCaseless(mess, OXTM_scrollbar_drag))
					message_with_valueref_args(OXTM_scrollbar_drag, *t_data);
			default:
				break;
			}
		}

		if (linked_control != NULL)
			linked_control -> readscrollbars();
	}
}

void OXTScrollbar::getthumb(real8 &pos)
{
	pos = thumbpos;
}

void OXTScrollbar::setthumb(real8 pos, real8 size, real8 linc, real8 ev)
{
	// OXT-Beyond: a thumb that is at another place, or has another size, is drawn
	//   anew here, as in movethumb. It was left to the control, and a field
	//   whose text became wider or narrower draws its lines anew only.
	bool t_redraw;
	t_redraw = thumbpos != pos || thumbsize != size || endvalue != ev || startvalue != 0.0;

	thumbpos = pos;
	thumbsize = size;
	pageinc = size;
	lineinc = linc;
	endvalue = ev;
	
	// MW-2008-11-02: [[ Bug ]] This method is only used by scrollbars directly
	//   attached to controls. In this case, they are created from the templateScrollbar
	//   and this means 'startValue' could be anything - however we need it to be zero
	//   if we want to avoid strangeness.
	startvalue = 0.0;

	if (t_redraw)
		redrawall();
}

void OXTScrollbar::movethumb(real8 pos)
{
	if (thumbpos != pos)
	{
		thumbpos = pos;
		// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
		redrawall();
	}
}

void OXTScrollbar::setborderwidth(uint1 nw)
{
	int2 d = nw - borderwidth;
	if (rect.width <= rect.height)
	{
		rect.width += d * 2;
		rect.x -= d;
	}
	else
	{
		rect.height += d * 2;
		rect.y -= d;
	}
	borderwidth = nw;
}

void OXTScrollbar::reset()
{
	flags &= ~F_HAS_VALUES;
	startvalue = 0.0;
	endvalue = 65535.0;
	// MW-2013-08-27: [[ UnicodifyScrollbar ]] Reset the string values to the empty string.
	OXTValueAssign(startstring, kOXTEmptyString);
	OXTValueAssign(endstring, kOXTEmptyString);
}

void OXTScrollbar::redrawarrow(uint2 oldmode)
{
	// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
	redrawall();
}

bool OXTScrollbar::issbdisabled(void) const
{
	if (getflag(F_DISABLED))
		return true;

	// (A scale or a progress bar has nothing that could fit)
	if (flags & F_SB_STYLE)
		return false;

	// There is nothing to scroll when all of it is in sight
	real8 t_range = fabs(endvalue - startvalue);
#if defined(_MACOSX)
	return t_range <= thumbsize + 0.5;
#else
	return OXTThemeGetLook() != LF_MOTIF && t_range == thumbsize;
#endif
}

// OXT-Beyond: the engine draws a horizontal scale in the Windows look with
// a groove and a pointed thumb over tick marks (DrawWinScale), but it drew
// a vertical one in its older look, a trough with a block for a thumb, so
// that on the web, where no theme draws sliders and the look is Windows,
// a vertical slider looked like a scrollbar without arrows (bwmilby, forum
// p=25316). A vertical scale is drawn as the horizontal one is, on its
// side, only in the web engine: on the desktop a theme draws sliders, and
// a look that the engine draws (the lookAndFeel set to "Windows 95") draws
// them as before.
bool OXTScrollbar::iswinverticalscale(void) const
{
#if defined(__EMSCRIPTEN__)
	return OXTThemeGetCurrent() == nil && OXTThemeGetLook() == LF_WIN95
	       && (flags & F_SB_STYLE) == F_SCALE
	       && getstyleint(flags) == F_VERTICAL;
#else
	return false;
#endif
}

void OXTScrollbar::link(OXTControl *p_control)
{
	linked_control = p_control;
}

// MW-2012-09-20: [[ Bug 10395 ]] This method is invoked rather than layer_redrawall()
//   to ensure that in the embedded case, the parent's layer is updated.
void OXTScrollbar::redrawall(void)
{
	if (!m_embedded)
	{
		layer_redrawall();
		return;
	}

	// OXT-Beyond: a handler of its messages can have deleted what it is in
	if (isgone())
		return;

	parent.GetAs<OXTControl>()->layer_redrawrect(getrect());
}

// MW-2012-09-20: [[ Bug 10395 ]] This method marks the control as embedded
//   thus causing it to redraw through its parent.
void OXTScrollbar::setembedded(void)
{
	m_embedded = true;
}
