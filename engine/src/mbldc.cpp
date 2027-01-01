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
#include "parsedef.h"
#include "objdefs.h"

#include "globals.h"
#include "interface-settings.h"
#include "stack.h"
#include "card.h"
#include "tilecache.h"
#include "eventqueue.h"
#include "notify.h"

#include "mbldc.h"

#include "resolution.h"

////////////////////////////////////////////////////////////////////////////////

// A utility class used to manage a stack of windows.
class OXTWindowStack
{
public:
	bool Empty(void)
	{
		return m_windows . Size() == 0;
	}
	
	Window Top(void)
	{
		if (m_windows . Size() != 0)
			return m_windows[m_windows . Size() - 1];
		return nil;
	}
	
	void Add(Window p_window)
	{
		OXTMust(m_windows . Push(p_window));
	}
	
	void Remove(Window p_window)
	{
		for(uindex_t i = 0; i < m_windows . Size(); i++)
			if (m_windows[i] == p_window)
			{
				for(uindex_t j = i + 1; j < m_windows . Size(); j++)
					m_windows[j - 1] = m_windows[j];
				m_windows . Shrink(m_windows . Size() - 1);
				return;
			}
	}
	
private:
	OXTAutoArray<Window> m_windows;
};

// The record that maps a touch to an id for all currently active touches.
struct OXTActiveTouch
{
	OXTActiveTouch *next;
	uint32_t ident;
	void *touch;
	int32_t x, y;
	uint32_t timestamp;
};

////////////////////////////////////////////////////////////////////////////////

OXTScreenDC::OXTScreenDC(void)
{
	// Initialize the window stacks.
	m_main_windows = new (nothrow) OXTWindowStack;
	
	// Initialize the list of active touches.
	m_active_touches = nil;
}

OXTScreenDC::~OXTScreenDC(void)
{
	// Delete any lingering active touches (clear_touches does just the job)
	clear_touches();
	
	// Delete the main windows stack.
	delete m_main_windows;
}

////////////////////////////////////////////////////////////////////////////////

void OXTScreenDC::common_open(void)
{
	// Initialize all the color related fields.
	redbits = greenbits = bluebits = 8;
	redshift = 16;
	greenshift = 8;
	blueshift = 0;
	
	black_pixel.red = black_pixel.green = black_pixel.blue = 0;
	white_pixel.red = white_pixel.green = white_pixel.blue = 0xFFFF;
	
	gray_pixel.red = gray_pixel.green = gray_pixel.blue = 0x8080;
	
	OXTSystemColorSettings t_colors;
	t_colors . accent_color = t_colors . hilite_color;
	t_colors . selection_handle_color = black_pixel;
	OXTInterfaceChangeSystemColors(t_colors);
	
	background_pixel.red = background_pixel.green = background_pixel.blue = 0xC0C0;
	
	// Initialize the common vars.
	m_window_left = 0;
	m_window_top = 0;
	m_mouse_x = -100000;
	m_mouse_y = -100000;
	m_current_window = nil;
	m_current_focus = false;
	m_message_time = 0;
	m_last_touch_id = 0;
	m_mouse_touch = nil;
}

void OXTScreenDC::compact_memory(void)
{
	if (m_current_window == nil)
		return;
	
	OXTStack *t_stack;
	t_stack = (OXTStack *)m_current_window;
	t_stack -> view_compacttilecache();
}

void OXTScreenDC::handle_mouse_press(uint32_t p_time, uint32_t p_modifiers, int32_t x, int32_t y, int32_t p_button, OXTMousePressState p_state)
{
	if (m_current_window == nil)
		return;
	
	if (m_mouse_x != x || m_mouse_y != y)
	{
		m_mouse_x = x;
		m_mouse_y = y;

		// IM-2014-01-30: [[ HiDPI ]] Mouse position should now be given in logical coords
		OXTEventQueuePostMousePosition((OXTStack *)m_current_window, p_time, p_modifiers, x, y);
	}
	
	OXTEventQueuePostMousePress((OXTStack *)m_current_window, p_time, p_modifiers, p_state, p_button);
}

void OXTScreenDC::handle_mouse_move(uint32_t p_time, uint32_t p_modifiers, int32_t x, int32_t y)
{
	if (m_current_window == nil)
		return;
	
	if (m_mouse_x == x && m_mouse_y == y)
		return;
	
	m_mouse_x = x;
	m_mouse_y = y;

	// IM-2014-01-30: [[ HiDPI ]] Mouse position should now be given in logical coords
	OXTEventQueuePostMousePosition((OXTStack *)m_current_window, p_time, p_modifiers, x, y);
}

void OXTScreenDC::handle_key_press(uint32_t p_modifiers, uint32_t p_char_code, uint32_t p_key_code)
{
	if (m_current_window == nil)
		return;
	
	OXTStack *t_stack;
	t_stack = (OXTStack *)m_current_window;
	
	// MW-2013-10-01: [[ Bug 11199 ]] If the char code is ASCII, then make the keycode
	//   match.
	if (p_char_code >= 32 && p_char_code < 128)
		p_key_code = p_char_code;
	
	OXTEventQueuePostKeyPress(t_stack, p_modifiers, p_char_code, p_key_code, kOXTEventKeyStatePressed);
}

void OXTScreenDC::handle_key_focus(bool p_gain_focus)
{
	if (m_current_window == nil)
		return;
	
	if (m_current_focus == p_gain_focus)
		return;
	
	OXTStack *t_stack;
	t_stack = (OXTStack *)m_current_window;
	
	m_current_focus = p_gain_focus;
	OXTEventQueuePostKeyFocus(t_stack, p_gain_focus);
}

void OXTScreenDC::handle_motion(OXTEventMotionType p_type, double p_timestamp)
{
	OXTEventQueuePostMotion((OXTStack *)m_current_window, p_type, (uint32_t)p_timestamp);
}

////////////////////////////////////////////////////////////////////////////////

void OXTScreenDC::process_touch(OXTEventTouchPhase p_phase, void *p_touch_handle, int32_t p_timestamp, int32_t p_x, int32_t p_y)
{
	/* It is possible for the engine to receive touch messages between initial startup and
	 * there being a stack shown, so ignore the touch if there is no current window. */
	if (m_current_window == nil)
	{
		return;
	}

	OXTActiveTouch *t_touch, *t_previous_touch;
	t_previous_touch = nil;
	for(t_touch = m_active_touches; t_touch != nil; t_previous_touch = t_touch, t_touch = t_touch -> next)
		if (t_touch -> touch == p_touch_handle)
			break;
	
	if (p_phase == kOXTEventTouchPhaseBegan)
	{
		if (t_touch == nil)
		{
			uint32_t t_touch_id;
			t_touch_id = ++m_last_touch_id;
			
			t_touch = new (nothrow) OXTActiveTouch;
			t_touch -> ident = t_touch_id;
			t_touch -> touch = p_touch_handle;
			t_touch -> next = m_active_touches;
			m_active_touches = t_touch;
		}
		else
			return;
	}
	
	if (t_touch == nil)
		return;
	
	t_touch -> x = p_x;
	t_touch -> y = p_y;
	t_touch -> timestamp = p_timestamp;
	
	// IM-2014-01-30: [[ HiDPI ]] Touch position should now be given in logical coords
	OXTEventQueuePostTouch((OXTStack *)m_current_window, p_phase, t_touch -> ident, 1, p_x, p_y);
	
	if (p_phase == kOXTEventTouchPhaseEnded || p_phase == kOXTEventTouchPhaseCancelled)
	{
		if (t_previous_touch != nil)
			t_previous_touch -> next = t_touch -> next;
		else
			m_active_touches = t_touch -> next;
		
		delete t_touch;
	}
	
}

void OXTScreenDC::clear_touches(void)
{
	while(m_active_touches != nil)
	{
		OXTActiveTouch *t_touch;
		t_touch = m_active_touches;
		m_active_touches = m_active_touches -> next;
		
		delete t_touch;
	}
	
	if (m_mouse_touch != nil)
		m_mouse_touch = nil;
}

void OXTScreenDC::handle_touch(OXTEventTouchPhase p_phase, void *p_touch, int32_t p_timestamp, int32_t p_x, int32_t p_y)
{
	switch(p_phase)
	{
		case kOXTEventTouchPhaseBegan:
			if (m_mouse_touch == nil)
			{
				m_mouse_touch = p_touch;
				handle_mouse_press(p_timestamp, 0, p_x, p_y, 0, kOXTMousePressStateDown);
			}
				
			process_touch(kOXTEventTouchPhaseBegan, p_touch, p_timestamp, p_x, p_y);
			
			p_phase = kOXTEventTouchPhaseMoved;
			break;
			
		case kOXTEventTouchPhaseEnded:
			if (m_mouse_touch == p_touch)
			{
				handle_mouse_press(p_timestamp, 0, p_x, p_y, 0, kOXTMousePressStateUp);
				m_mouse_touch = nil;
			}
			break;
	
		case kOXTEventTouchPhaseMoved:
			if (m_mouse_touch == p_touch)
				handle_mouse_move(p_timestamp, 0, p_x, p_y);
			
			process_touch(kOXTEventTouchPhaseMoved, p_touch, p_timestamp, p_x, p_y);
			break;
			
		case kOXTEventTouchPhaseCancelled:
			if (m_mouse_touch == p_touch)
			{
				handle_mouse_press(p_timestamp, 0, p_x, p_y, 0, kOXTMousePressStateRelease);
				m_mouse_touch = nil;
			}
			break;
			
		default:
			break;
	}
	
	process_touch(p_phase, p_touch, p_timestamp, p_x, p_y);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTScreenDC::fullscreenwindows(void)
{
	return true;
}

OXTRectangle OXTScreenDC::fullscreenrect(const OXTDisplay& p_display)
{
	return p_display . workarea;
}

void OXTScreenDC::openwindow(Window p_window, Boolean override)
{
	if (p_window == nil)
		return;
	
	open_window(p_window);
}

void OXTScreenDC::closewindow(Window p_window)
{
	if (p_window == nil)
		return;
	
	close_window(p_window);
}

void OXTScreenDC::destroywindow(Window &p_window)
{
	p_window = nil;
}

void OXTScreenDC::raisewindow(Window p_window)
{
	if (p_window == nil)
		return;
	
	open_window(p_window);
}

void OXTScreenDC::setname(Window p_window, OXTStringRef p_new_name)
{
}

void OXTScreenDC::iconifywindow(Window window)
{
}

void OXTScreenDC::uniconifywindow(Window window)
{
}

void OXTScreenDC::sync(Window w)
{
}

void OXTScreenDC::setinputfocus(Window p_window)
{
	if (p_window != nil)
		focus_window(p_window);
}

void OXTScreenDC::device_boundrect(OXTRectangle &rect, Boolean title, Window_mode m)
{
}

////////////////////////////////////////////////////////////////////////////////

void OXTScreenDC::open_window(Window p_window)
{
	// If the window is already top, we are done
	if (m_main_windows -> Top() == p_window)
		return;
	
	// Add the entry to the top
	m_main_windows -> Remove(p_window);
	m_main_windows -> Add(p_window);
	
	refresh_window(p_window);
}

void OXTScreenDC::close_window(Window p_window)
{
	bool t_is_top;
	t_is_top = m_main_windows -> Top() == p_window;
	
	m_main_windows -> Remove(p_window);
	
	if (t_is_top)
		refresh_window(m_main_windows -> Top());
}

void OXTScreenDC::focus_window(Window p_window)
{
	if (m_current_window != p_window)
		return;
	
	do_take_focus();
	
	if (!m_current_focus)
		handle_key_focus(true);
}

void OXTScreenDC::refresh_window(Window p_window)
{
	if (p_window != m_main_windows -> Top())
		return;
	
	if (p_window != m_current_window &&
		m_current_window != nil)
	{
		OXTStack *t_old_stack;
		t_old_stack = (OXTStack *)m_current_window;
		
		if (m_current_focus)
			OXTEventQueuePostKeyFocus(t_old_stack, false);
		
		if (t_old_stack -> getstate(CS_MFOCUSED))
			OXTEventQueuePostMouseFocus(t_old_stack, m_message_time, false);
		
		t_old_stack -> setextendedstate(true, ECS_DONTDRAW);
		
		// MW-2011-09-13: [[ TileCache ]] Deactivate old stack's tilecache.
		// MW-2013-06-26: [[ Bug 10990 ]] Method now implemented differently on iOS, due to
		//   the need to only do OpenGL calls on the main thread.
        t_old_stack -> deactivatetilecache();
		
		// IM-2016-08-17: [[ Bug 18100 ]] Detach old stack from window
		t_old_stack->OnDetach();
		
		m_current_window = nil;
		m_current_focus = false;
		m_mouse_x = -100000;
		m_mouse_y = -100000;
	}
	
	if (p_window != nil)
	{
		bool t_need_redraw;
		t_need_redraw = m_current_window != p_window;
		
		m_current_window = p_window;
		
		OXTStack *t_new_stack;
		t_new_stack = (OXTStack *)p_window;
		
		// MW-2011-09-13: [[ TileCache ]] Activate old stack's tilecache.
		t_new_stack -> view_activatetilecache();
		
		t_new_stack -> setextendedstate(false, ECS_DONTDRAW);
		
		if (!t_new_stack -> getstate(CS_MFOCUSED))
			OXTEventQueuePostMouseFocus(t_new_stack, m_message_time, true);
		
		if (!m_current_focus)
			focus_window(p_window);
		
		// IM-2016-08-17: [[ Bug 18100 ]] Attach new stack to window
		t_new_stack->OnAttach();
		
		
		do_fit_window();
		
		if (t_need_redraw)
			t_new_stack -> dirtyall();
	}
}

////////////////////////////////////////////////////////////////////////////////

Boolean OXTScreenDC::getmouse(uint2 button, Boolean& r_abort)
{
	// Wait for 0 seconds to give a chance to collect system events (notice we
	// don't dispatch and break on any event).
	r_abort = wait(0.0, False, True);
	
	// Now whether there the 'mouse' is down or not depends on whether we have
	// a mouse touch.
	return m_mouse_touch != nil;
}

////////////////////////////////////////////////////////////////////////////////

void OXTScreenDC::resetcursors(void)
{
}

void OXTScreenDC::setcursor(Window p_window, OXTCursorRef p_cursor)
{
}

////////////////////////////////////////////////////////////////////////////////

void OXTScreenDC::grabpointer(Window w)
{
}

void OXTScreenDC::ungrabpointer(void)
{
}

////////////////////////////////////////////////////////////////////////////////

OXTCursorRef OXTScreenDC::createcursor(OXTImageBitmap *p_image, int2 p_hotspot_x, int2 p_hotspot_y)
{
	return NULL;
}

void OXTScreenDC::freecursor(OXTCursorRef c)
{
}

////////////////////////////////////////////////////////////////////////////////

uintptr_t OXTScreenDC::dtouint(Drawable d)
{
	if (d == DNULL)
		return 0;
	
	return (uintptr_t)d -> handle . pixmap;
}

Boolean OXTScreenDC::uinttowindow(uintptr_t, Window &w)
{
	return False;
}

////////////////////////////////////////////////////////////////////////////////

void OXTScreenDC::enablebackdrop(void)
{
}

void OXTScreenDC::disablebackdrop(void)
{
}

void OXTScreenDC::configurebackdrop(const OXTColor& p_colour, OXTPatternRef p_pattern)
{
}

void OXTScreenDC::assignbackdrop(Window_mode p_mode, Window p_window)
{
}

////////////////////////////////////////////////////////////////////////////////

void OXTScreenDC::hidemenu()
{
}

void OXTScreenDC::hidetaskbar()
{
}

void OXTScreenDC::showmenu()
{
}

void OXTScreenDC::showtaskbar()
{
}

////////////////////////////////////////////////////////////////////////////////

OXTColor *OXTScreenDC::getaccentcolors()
{
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////

void OXTScreenDC::expose()
{
}

Boolean OXTScreenDC::abortkey()
{
	return False;
}

void OXTScreenDC::waitfocus()
{
}

uint2 OXTScreenDC::querymods()
{
	return 0;
}

void OXTScreenDC::device_setmouse(int2 x, int2 y)
{
}

Boolean OXTScreenDC::getmouseclick(uint2 button, Boolean& r_abort)
{
	return False;
}

void OXTScreenDC::flushevents(uint2 e)
{
}

Boolean OXTScreenDC::istripleclick()
{
	return False;
}

bool OXTScreenDC::getkeysdown(OXTListRef& r_list)
{
	r_list = OXTValueRetain(kOXTEmptyList);
	return true;
}

////////////////////////////////////////////////////////////////////////////////

uint1 OXTScreenDC::fontnametocharset(OXTStringRef p_fontname)
{
	return 0;
}

/*
char *OXTScreenDC::charsettofontname(uint1 charset, const char *oldfontname)
{
	const char *t_charset;
	t_charset = strchr(oldfontname, ',');
	if (t_charset != NULL)
	{
		char *t_result;
		t_result = strclone(oldfontname);
		t_result[t_charset - oldfontname] = '\0';
		return t_result;
	}
	return strclone(oldfontname);
}
*/

void OXTScreenDC::clearIME(Window w)
{
}

////////////////////////////////////////////////////////////////////////////////

void OXTScreenDC::enactraisewindows(void)
{
}

void OXTScreenDC::updatemenubar(Boolean force)
{
}

////////////////////////////////////////////////////////////////////////////////

bool OXTScreenDC::setselection(OXTPasteboard *p_pasteboard)
{
	return false;
}

////////////////////////////////////////////////////////////////////////////////

OXTScriptEnvironment *OXTScreenDC::createscriptenvironment(OXTStringRef p_language)
{
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////

uint16_t OXTScreenDC::platform_getwidth()
{
	// IM-2014-01-30: [[ HiDPI ]] Convert screen to logical size
	return device_getwidth() / logicaltoscreenscale();
}

uint16_t OXTScreenDC::platform_getheight()
{
	// IM-2014-01-30: [[ HiDPI ]] Convert screen to logical size
	return device_getheight() / logicaltoscreenscale();
}

void OXTScreenDC::platform_querymouse(int16_t &r_x, int16_t &r_y)
{
	// IM-2014-03-03: [[ Bug 11836 ]] Mouse loc and window position now stored in logical coords
	r_x = m_mouse_x + m_window_left;
	r_y = m_mouse_y + m_window_top;
}

void OXTScreenDC::platform_setmouse(int16_t p_x, int16_t p_y)
{
	OXTPoint t_loc;
	t_loc = OXTPointMake(p_x, p_y);
	
	// IM-2014-01-30: [[ HiDPI ]] Convert logical to screen coords
	t_loc = logicaltoscreenpoint(t_loc);
	
	device_setmouse(t_loc.x, t_loc.y);
}

void OXTScreenDC::platform_boundrect(OXTRectangle &rect, Boolean title, Window_mode m, Boolean resizable)
{
	OXTRectangle t_rect;
	t_rect = rect;

	// IM-2014-01-30: [[ HiDPI ]] Convert logical to screen coords
	t_rect = logicaltoscreenrect(t_rect);
	
	device_boundrect(t_rect, title, m);
	
	// IM-2014-01-30: [[ HiDPI ]] Convert screen to logical coords
	t_rect = screentologicalrect(t_rect);
	
	rect = t_rect;
}

////////////////////////////////////////////////////////////////////////////////
