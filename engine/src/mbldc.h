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

#ifndef __OXT_MOBILE_DC__
#define __OXT_MOBILE_DC__

#ifndef __OXT_UIDC__
#include "uidc.h"
#endif

#ifndef __OXT_MOBILE_FONTLIST__
#endif

#ifndef __OXT_EVENT_QUEUE__
#include "eventqueue.h"
#endif

struct OXTMobileBitmap
{
	uint32_t width;
	uint32_t height;
	uint32_t stride;
	// If true, then the data is for a 1-bit per pixel mask.
	bool is_mono : 1;
	// If true, then the data is in OpenGL (reversed) byte order.
	bool is_swapped : 1;
	// The data for the bitmap.
	void *data;
};

class OXTWindowStack;
struct OXTActiveTouch;

class OXTScreenDC: public OXTUIDC
{
public:
	OXTScreenDC(void);
	virtual ~OXTScreenDC(void);

	Boolean open(void);
	Boolean close(Boolean force);

	bool hasfeature(OXTPlatformFeature feature);
	bool canrotateimages(void) { return false; }
	OXTNameRef getdisplayname(void);
	OXTNameRef getvendorname(void);
	uint2 getwidth();
	uint2 getheight();
	uint2 getwidthmm();
	uint2 getheightmm();
	uint2 getmaxpoints();
	uint2 getvclass();
	uint2 getdepth();
	uint2 getpad();
	Window getroot();
	
	// IM-2014-01-23: [[ HiDPI ]] Change device methods to platform-specific logical-coordinate based methods
	
	virtual uint16_t platform_getwidth(void);
	virtual uint16_t platform_getheight(void);
	virtual bool platform_getdisplays(bool p_effective, OXTDisplayList& x_displays);
	virtual bool platform_displayinfocacheable(void);
	virtual void platform_boundrect(OXTRectangle &rect, Boolean title, Window_mode m, Boolean resizable);
	virtual void platform_querymouse(int16_t &r_x, int16_t &r_y);
	virtual void platform_setmouse(int16_t p_x, int16_t p_y);
	
	virtual void *GetNativeWindowHandle(Window p_window);
	
	// IM-2014-01-28: [[ HiDPI ]] Convenience methods to convert logical to screen coords and back
	
    static OXTGFloat logicaltoscreenscale(void);
    OXTPoint logicaltoscreenpoint(const OXTPoint &p_point);
    OXTPoint screentologicalpoint(const OXTPoint &p_point);
    OXTRectangle logicaltoscreenrect(const OXTRectangle &p_rect);
    OXTRectangle screentologicalrect(const OXTRectangle &p_rect);
	
	uint16_t device_getwidth();
	uint16_t device_getheight();
	void device_boundrect(OXTRectangle &rect, Boolean title, Window_mode m);
	void device_setmouse(int16_t p_x, int16_t p_y);

	bool fullscreenwindows(void);
	OXTRectangle fullscreenrect(const OXTDisplay& p_display);
	
	void resetcursors(void);

	void grabpointer(Window w);
	void ungrabpointer(void);
	void sync(Window w);

	OXTCursorRef createcursor(OXTImageBitmap *p_image, int2 p_hotspot_x, int2 p_hotspot_y);
	void freecursor(OXTCursorRef c);

	uintptr_t dtouint(Drawable d);
	Boolean uinttowindow(uintptr_t, Window &w);

	void beep();
	bool setbeepsound(OXTStringRef p_beep_sound);
	bool getbeepsound(OXTStringRef& r_beep_sound);
	void getbeep(uint4 property, int4& r_value);
	void setbeep(uint4 property, int4 beep);

	OXTImageBitmap *snapshot(OXTRectangle &r, uint4 window, OXTStringRef displayname, OXTPoint *size);

	void enablebackdrop(void);
	void disablebackdrop(void);
	void configurebackdrop(const OXTColor& p_colour, OXTPatternRef p_pattern);
	void assignbackdrop(Window_mode p_mode, Window p_window);

	void hidemenu();
	void hidetaskbar();
	void showmenu();
	void showtaskbar();

	OXTColor *getaccentcolors();

	void expose();
	Boolean abortkey();
	void waitfocus();
	uint2 querymods();
	Boolean getmouse(uint2 button, Boolean& r_abort);
	Boolean getmouseclick(uint2 button, Boolean& r_abort);
	Boolean wait(real8 duration, Boolean dispatch, Boolean anyevent);
	
	// MW-2011-08-16: [[ Wait ]] Notifies wait it should recheck for events and/or break.
	void pingwait(void);
	
	void flushevents(uint2 e);
	void updatemenubar(Boolean force);
	Boolean istripleclick();
	bool getkeysdown(OXTListRef& r_list);
	
	uint1 fontnametocharset(OXTStringRef p_fontname);
//	char *charsettofontname(uint1 charset, const char *oldfontname);
	
	void clearIME(Window w);
	void activateIME(Boolean activate);
	void closeIME();

	void enactraisewindows(void);
	
	//

	bool setselection(OXTPasteboard *p_pasteboard);

	//

	OXTScriptEnvironment *createscriptenvironment(OXTStringRef p_language);

	//
	
    int32_t popupanswerdialog(OXTStringRef *p_buttons, uint32_t p_button_count, uint32_t p_type, OXTStringRef p_title, OXTStringRef p_message, bool p_blocking);
	bool popupaskdialog(uint32_t p_type, OXTStringRef p_title, OXTStringRef p_prompt, OXTStringRef p_initial, bool p_hint, OXTStringRef& r_result);
	
	////////// COMMON IMPLEMENTATION METHODS
	
	// Common portion of the open method.
	void common_open(void);
	
	// Called when we need to minimize memory.
	void compact_memory(void);
	
	// Common event handling methods.
	void handle_mouse_press(uint32_t p_time, uint32_t p_modifiers, int32_t x, int32_t y, int32_t p_button, OXTMousePressState p_state);
	void handle_mouse_move(uint32_t p_time, uint32_t p_modifiers, int32_t x, int32_t y);
	void handle_key_press(uint32_t p_modifiers, uint32_t p_char_code, uint32_t p_key_code);
	void handle_key_focus(bool focused);
	void handle_redraw(const OXTRectangle& p_dirty);
	void handle_motion(OXTEventMotionType type, double timestamp);
	void handle_touch(OXTEventTouchPhase phase, void *touch, int32_t p_timestamp, int32_t p_device_x, int32_t p_device_y);
	
	// Common window handling methods. The window of a stack calls the first
	// three (mblstack.cpp). They are virtual for it to need no more of the
	// screen than this.
	virtual void open_window(Window p_window);
	virtual void close_window(Window p_window);
	virtual void focus_window(Window p_window);
	void refresh_window(Window p_window);
	
	// Do the leg work of processing a touch, including active touch tracking.
	void process_touch(OXTEventTouchPhase phase, void *touch, int32_t p_timestamp, int32_t p_x, int32_t p_y);
	// Clear all active touches (causes no events to be sent).
	void clear_touches(void);
	
	// Called by common implementation when the current window should take focus.
	void do_take_focus(void);
	
	// The window takes the place that the view has now. Its stack gets the new size with an event
	void do_fit_window(void);
	
	// MW-2012-03-05: [[ ViewStack ]] Platform specific method for changing the visible
	//   stack in the app's view.
	void do_show_stack_in_window(OXTStack *stack);
	
    void refresh_current_window(void);
	
	// The stack that fills the screen, or nil
	OXTStack *getshownstack(void)
	{
		return (OXTStack *)m_current_window;
	}
	
	void getsystemappearance(OXTSystemAppearance &r_appearance);
private:
	// The top-left of the mobile 'window' in screen co-ordinates.
	int32_t m_window_left;
	int32_t m_window_top;
	
	// The current position of the mouse touch in window co-ordinates.
	int32_t m_mouse_x;
	int32_t m_mouse_y;
	
	// The time of the last event.
	uint32_t m_message_time;
	
	// The list of main windows currently open.
	OXTWindowStack *m_main_windows;
	// The current window that is visible.
	Window m_current_window;
	
	// The main window has focus (or not)
	bool m_current_focus;
	
	// The touch that corresponds to the synthesized mouse (if any)
	void *m_mouse_touch;
	// The list of touches that are currently active
	OXTActiveTouch *m_active_touches;
	// The last id to be assigned to a touch
	uint32_t m_last_touch_id;
};

// The visual effects on the way to a card of another stack. A phone shows one stack at
// a time, so they begin with what fills the screen, whatever stack that is, and they can
// only be shown once the other stack fills it.
class OXTEffectsToAnotherStack
{
public:
	OXTEffectsToAnotherStack(void)
		: m_stack(nil), m_effects(nil)
	{
	}
	
	// Before p_stack goes to its card and opens: when effects are waiting and something
	// else is on the screen, keeps its picture and the effects, and locks the screen.
	// (The caller sees to it that p_stack stays in memory)
	void begin(OXTStack *p_stack);
	
	// After that: unlocks the screen and shows them. p_failed says that an error ended it.
	void finish(bool p_failed);
	
private:
	OXTStack *m_stack;
	OXTEffectList *m_effects;
};

#endif
