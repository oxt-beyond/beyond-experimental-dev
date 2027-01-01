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
   Seth Morrow (2026), Tom Perry (2026) and Emily-Elizabeth Howard (2026);
   its Git history and CHANGELOG.md say what changed. */

#include "platform.h"

#include "globdefs.h"
#include "filedefs.h"
#include "osspec.h"
#include "typedefs.h"
#include "parsedef.h"
#include "objdefs.h"


#include "exec.h"
#include "scriptpt.h"
#include "oxterror.h"
#include "globals.h"
#include "currentstacks.h"
#include "inputstate.h"
#include "templateobjects.h"
#include "cursors.h"
#include "engine-settings.h"
#include "interface-settings.h"
#include "util.h"
#include "stack.h"
#include "card.h"
#include "scrolbar.h"
#include "button.h"
#include "graphics_util.h"
#include "redraw.h"
#include "notify.h"
#include "dispatch.h"
#include "dragdrop.h"
#include "image.h"
#include "field.h"
#include "styledtext.h"
#include "graphicscontext.h"
#include "region.h"
#include "scriptenvironment.h"
#include "stacklst.h"
#include "eventqueue.h"
#include "mode.h"

#include "desktop-dc.h"

#include "platform.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

OXTScreenDC::OXTScreenDC(void)
{
}

OXTScreenDC::~OXTScreenDC(void)
{
}

bool OXTScreenDC::hasfeature(OXTPlatformFeature p_feature)
{
	switch(p_feature)
	{
		case PLATFORM_FEATURE_WINDOW_TRANSPARENCY:
		case PLATFORM_FEATURE_OS_COLOR_DIALOGS:
		case PLATFORM_FEATURE_OS_FILE_DIALOGS:
		case PLATFORM_FEATURE_OS_PRINT_DIALOGS:
			return true;
			break;
			
		case PLATFORM_FEATURE_TRANSIENT_SELECTION:
			return false;
			break;
			
		default:
			assert(false);
			break;
	}
	
	return false;
}

Boolean OXTScreenDC::open()
{
	black_pixel.red = black_pixel.green = black_pixel.blue = 0; //black pixel
	white_pixel.red = white_pixel.green = white_pixel.blue = 0xFFFF; //white pixel
	
	zero_pixel = white_pixel;
	gray_pixel.red = gray_pixel.green = gray_pixel.blue = 0x8888;
	background_pixel.red = background_pixel.green = background_pixel.blue = 0xffff;

	OXTSystemColorSettings t_colors;
	t_colors = OXTInterfaceSystemColorSettings();
	t_colors . selection_handle_color = black_pixel;
	OXTPlatformGetSystemProperty(kOXTPlatformSystemPropertyHiliteColor, kOXTPlatformPropertyTypeColor, &t_colors . hilite_color);
	OXTPlatformGetSystemProperty(kOXTPlatformSystemPropertyAccentColor, kOXTPlatformPropertyTypeColor, &t_colors . accent_color);
	OXTInterfaceChangeSystemColors(t_colors);
	
	OXTExecContext ctxt(nil, nil, nil);
	uint16_t t_double_time;
	t_double_time = OXTInterfacePointerSettings() . double_time;
	OXTPlatformGetSystemProperty(kOXTPlatformSystemPropertyDoubleClickInterval, kOXTPlatformPropertyTypeUInt16, &t_double_time);
	OXTInterfaceSetDoubleTime(ctxt, t_double_time);
	
	OXTTemplatesGetScrollbar()->alloccolors();
	OXTTemplatesGetButton()->allocicons();
	
	uint16_t t_blink_rate;
	t_blink_rate = OXTInterfaceRateSettings() . blink_rate;
	OXTPlatformGetSystemProperty(kOXTPlatformSystemPropertyCaretBlinkInterval, kOXTPlatformPropertyTypeUInt16, &t_blink_rate);
	OXTInterfaceSetBlinkRate(ctxt, t_blink_rate);
			
	OXTInterfaceChangeWindowBoundingRect(getdisplays() . get_main() . workarea);
	
	backdrop_enabled = false;
	backdrop_pattern = nil;
	OXTPlatformCreateWindow(backdrop_window);
	
	OXTPlatformCreateMenu(icon_menu);
	OXTPlatformSetIconMenu(icon_menu);
	
	return True;
}

Boolean OXTScreenDC::close(Boolean force)
{
	OXTPlatformReleaseMenu(icon_menu);
    
    OXTPlatformReleaseWindow(backdrop_window);
	
	return True;
}

OXTNameRef OXTScreenDC::getdisplayname()
{
	return OXTNAME("local Mac");
}

uint2 OXTScreenDC::getmaxpoints(void)
{
	return 32767;
}

uint2 OXTScreenDC::getvclass(void)
{
	return DirectColor;
}

uint2 OXTScreenDC::getdepth(void)
{
	return 32;
}

OXTNameRef OXTScreenDC::getvendorname(void)
{
	return OXTNAME("Mac OS");
}

uint2 OXTScreenDC::getpad()
{
	return 32;
}

// This method is no longer relevant - it only ever worked on Mac and
// even then only on mac classic.
OXTColor *OXTScreenDC::getaccentcolors()
{
	return nil;
}

void OXTScreenDC::bringprogramtofront(void)
{
	OXTPlatformBringProgramToFront();
}

void OXTScreenDC::platform_boundrect(OXTRectangle &rect, Boolean title, Window_mode mode, Boolean resizable)
{
	OXTRectangle srect;
	
	// (There is no display while the one of a Mac without a screen of its own is unplugged)
	OXTDisplay t_display;
	if (mode >= WM_MODAL && getnearestdisplay(rect, t_display))
		srect = t_display . workarea;
	else
		srect = OXTInterfaceWindowSettings() . bounding_rect;
	
	uint2 sr, sw, sb, sh;
	
	// COCOA-TODO: This is Mac specific
	
	if (title && mode <= WM_SHEET && mode != WM_DRAWER)
	{
		// COCOA-TODO: These values should be queryable (once we figure out what
		//   'title' is meant to do...)
        // MW-2014-07-17: [[ Bug 12824 ]] Adjust the height of srect when we adjust the origin.
		if (mode == WM_PALETTE)
        {
			srect.y += 13;
            srect . height -= 13;
        }
		else
		{
			srect.y += 22;
            srect . height -= 22;
        }
		sr = sb = 10;
		sw = 20;
		sh = 12;
	}
	else
		sr = sw = sb = sh = 0;
	
	if (rect.x < srect . x)
		rect.x = srect . x;
	if (rect.x + rect.width > srect.x + srect . width - sr)
	{
		// PM-2015-10-12: [[ Bug 16177 ]] Modify stack's rect only if stack is resizable
		if (rect.width > srect . width - sw && resizable)
			rect.width = srect . width - sw;
		rect.x = srect . x + srect . width - rect.width - sr;
	}
	
	if (rect.y < srect.y)
		rect.y = srect.y;
	if (rect.y + rect.height > srect . y + srect . height - sb)
	{
		// PM-2015-10-12: [[ Bug 16177 ]] Modify stack's rect only if stack is resizable
		if (rect.height > srect . height - sh && resizable)
			rect.height = srect . height - sh;
		rect.y = srect . y + srect . height - rect.height - sb;
	}
}

////////////////////////////////////////////////////////////////////////////////

// SN-2015-06-16: [[ Bug 14056 ]] PI_NONE should be a valid cursor type
static OXTPlatformStandardCursor theme_cursorlist[PI_NCURSORS] =
{
	kOXTPlatformStandardCursorNone, kOXTPlatformStandardCursorArrow,
	kOXTPlatformStandardCursorArrow, kOXTPlatformStandardCursorArrow, kOXTPlatformStandardCursorArrow, kOXTPlatformStandardCursorWatch, kOXTPlatformStandardCursorWatch,
	kOXTPlatformStandardCursorCross, kOXTPlatformStandardCursorArrow, kOXTPlatformStandardCursorIBeam, kOXTPlatformStandardCursorArrow, kOXTPlatformStandardCursorArrow,
	kOXTPlatformStandardCursorArrow, kOXTPlatformStandardCursorCross, kOXTPlatformStandardCursorWatch, kOXTPlatformStandardCursorArrow   
};

void OXTScreenDC::resetcursors()
{
	// MW-2010-09-10: Make sure no stacks reference one of the standard cursors.
	OXTdispatcher -> clearcursors();

	int32_t t_cursor_size;
	OXTPlatformGetSystemProperty(kOXTPlatformSystemPropertyMaximumCursorSize, kOXTPlatformPropertyTypeInt32, &t_cursor_size);
	OXTCursorSupport t_support;
	t_support . largest = t_cursor_size;
	
	OXTPlatformCursorImageSupport t_image_support;
	OXTPlatformGetSystemProperty(kOXTPlatformSystemPropertyCursorImageSupport, kOXTPlatformPropertyTypeCursorImageSupport, &t_image_support);
	t_support . black_and_white = false;
	switch(t_image_support)
	{
	case kOXTPlatformCursorImageSupportAlpha:
		t_support . alpha = true;
	case kOXTPlatformCursorImageSupportColor:
		t_support . color = true;
		break;
	case kOXTPlatformCursorImageSupportBilevel:
		t_support . black_and_white = false;
		break;
	case kOXTPlatformCursorImageSupportMonochrome:
		t_support . black_and_white = true;
		break;
	};
	OXTCursorsSetSupport(t_support);
	
	for(uindex_t i = 0; i < PI_NCURSORS; i++)
	{
		OXTCursorsSetStandard(i, nil);
		
        // SN-2015-06-16: [[ Bug 14056 ]] PI_NONE should be a valid cursor type
		OXTImage *im;
		OXTCursorRef t_cursor = nil;
		if ((im = (OXTImage *)OXTdispatcher->getobjid(CT_IMAGE, i)) != NULL)
			t_cursor = im -> createcursor();
		else if (i < PI_BUSY1)
			OXTPlatformCreateStandardCursor(theme_cursorlist[i], t_cursor);
		else
			OXTPlatformCreateStandardCursor(kOXTPlatformStandardCursorWatch, t_cursor);
		OXTCursorsSetStandard(i, t_cursor);
	}
}

void OXTScreenDC::setcursor(Window w, OXTCursorRef c)
{
	// Disable cursor setting when we are a drag-target
	if (OXTDragDropIsTarget())
		return;
	
	OXTPlatformSetWindowProperty(w, kOXTPlatformWindowPropertyCursor, kOXTPlatformPropertyTypeCursorRef, &c);
}

OXTCursorRef OXTScreenDC::createcursor(OXTImageBitmap *image, int2 xhot, int2 yhot)
{
    if (image == nil)
        return nil;
    
	OXTCursorRef t_cursor;
	OXTPlatformCreateCustomCursor(image, OXTPointMake(xhot, yhot), t_cursor);
	return t_cursor;
}

void OXTScreenDC::freecursor(OXTCursorRef c)
{
	if (c == nil)
		return;
	
	OXTPlatformReleaseCursor(c);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTScreenDC::platform_getwindowgeometry(Window w, OXTRectangle &drect)
{
	if (w == nil)
		return false;
	OXTPlatformGetWindowContentRect(w, drect);
	return true;
}

void OXTScreenDC::openwindow(Window w, Boolean override)
{
	OXTStack *t_stack;
	t_stack = OXTdispatcher -> findstackd(w);
	if (t_stack == nil)
		return;
	
	OXTPlatformWindowRef t_parent;
	if (t_stack != nil)
		t_parent = t_stack -> getparentwindow();
		
	if (t_stack -> getmode() != WM_SHEET)
		OXTPlatformShowWindow(w);
	else
		OXTPlatformShowWindowAsSheet(w, t_parent);
}

void OXTScreenDC::closewindow(Window window)
{
	OXTPlatformHideWindow(window);
}

void OXTScreenDC::destroywindow(Window &window)
{
	OXTPlatformReleaseWindow(window);
	window = nil;
}

void OXTScreenDC::raisewindow(Window window)
{
	OXTPlatformRaiseWindow(window);
}

void OXTScreenDC::iconifywindow(Window window)
{
	OXTPlatformIconifyWindow(window);
}

void OXTScreenDC::uniconifywindow(Window window)
{
	OXTPlatformUniconifyWindow(window);
}

void OXTScreenDC::setname(Window window, OXTStringRef newname)
{
	OXTPlatformSetWindowProperty(window, kOXTPlatformWindowPropertyTitle, kOXTPlatformPropertyTypeOXTString, &newname);
}

void OXTScreenDC::setinputfocus(Window window)
{
	OXTPlatformFocusWindow(window);
}

uintptr_t OXTScreenDC::dtouint(Drawable d)
{
	if (d == nil)
		return 0;
	
	OXTPlatformWindowRef t_window;
	t_window = (OXTPlatformWindowRef)d;
	
	uint32_t t_id;
	OXTPlatformGetWindowProperty(t_window, kOXTPlatformWindowPropertySystemId, kOXTPlatformPropertyTypeUInt32, &t_id);
	
	return t_id;
}

Boolean OXTScreenDC::uinttowindow(uintptr_t p_id, Window &w)
{
    // MW-2014-07-15: [[ Bug 12800 ]] Map the windowId to a platform window if one exists.
    OXTPlatformWindowRef t_window;
    
    if (!OXTPlatformGetWindowWithId(p_id, t_window))
        return False;
    
    w = (Window)t_window;
    
	return True;
}

void *OXTScreenDC::GetNativeWindowHandle(Window p_window)
{
	void *t_window;
	t_window = nil;
	
	OXTPlatformGetWindowProperty(p_window, kOXTPlatformWindowPropertySystemHandle, kOXTPlatformPropertyTypePointer, &t_window);
	
	return t_window;
}

////////////////////////////////////////////////////////////////////////////////

void OXTScreenDC::seticon(uint4 p_icon)
{
}

void OXTScreenDC::configurestatusicon(uint32_t icon_id, OXTStringRef menu, OXTStringRef tooltip)
{
}

////////////////////////////////////////////////////////////////////////////////


////////////////////////////////////////////////////////////////////////////////

void OXTScreenDC::grabpointer(Window w)
{
	OXTPlatformGrabPointer(w);
}

void OXTScreenDC::ungrabpointer()
{
	OXTPlatformUngrabPointer();
}

void OXTScreenDC::platform_querymouse(int2 &x, int2 &y)
{
	OXTPoint t_location;
	OXTPlatformGetMousePosition(t_location);
	x = t_location . x;
	y = t_location . y;
}

void OXTScreenDC::platform_setmouse(int2 x, int2 y)
{
	OXTPoint t_location;
	t_location . x = x;
	t_location . y = y;
	OXTPlatformSetMousePosition(t_location);
}

OXTStack *OXTScreenDC::platform_getstackatpoint(int32_t x, int32_t y)
{
	OXTPlatformWindowRef t_window;
	OXTPlatformGetWindowAtPoint(OXTPointMake(x, y), t_window);
	if (t_window == nil)
		return nil;
	
	return OXTdispatcher -> findstackd(t_window);
}

////////////////////////////////////////////////////////////////////////////////

OXTColorTransformRef OXTScreenDC::createcolortransform(const OXTColorSpaceInfo& info)
{
	OXTPlatformColorTransformRef t_transform;
	OXTPlatformCreateColorTransform(info, t_transform);
	return t_transform;
}

void OXTScreenDC::destroycolortransform(OXTColorTransformRef transform)
{
	OXTPlatformReleaseColorTransform((OXTPlatformColorTransformRef)transform);
}

bool OXTScreenDC::transformimagecolors(OXTColorTransformRef transform, OXTImageBitmap *image)
{
	return OXTPlatformApplyColorTransform((OXTPlatformColorTransformRef)transform, image);
}

////////////////////////////////////////////////////////////////////////////////

void OXTScreenDC::beep()
{
    OXTPlatformBeep();
}

void OXTScreenDC::getbeep(uint4 which, int4& r_value)
{
	switch (which)
	{
		case P_BEEP_LOUDNESS:
			r_value = 100;
			break;
		case P_BEEP_PITCH:
			r_value = 1440;
			break;
		case P_BEEP_DURATION:
			r_value = 500;
			break;
	}
}

void OXTScreenDC::setbeep(uint4 which, int4 beep)
{
}	

////////////////////////////////////////////////////////////////////////////////

Boolean OXTScreenDC::abortkey()
{
	if (OXTEngineAreScriptsAborted())
		return True;
	
	if (OXTPlatformGetAbortKeyPressed())
	{
		// OK-2010-04-29: [[Bug]] - cantAbort / allowInterrupts not working on OS X
		return OXTEngineInterruptScript();
	}
	
	return False;
}

uint2 OXTScreenDC::querymods()
{
	if (lockmods)
		return OXTInputGetModifiers();

	OXTPlatformModifiers t_state;
	t_state = OXTPlatformGetModifiersState();
	
	uint2 state;
	state = 0;
	if ((t_state & kOXTPlatformModifierShift) != 0)
		state |= MS_SHIFT;
	if ((t_state & kOXTPlatformModifierControl) != 0)
		state |= MS_CONTROL;
	if ((t_state & kOXTPlatformModifierAlt) != 0)
		state |= MS_MOD1;
	if ((t_state & kOXTPlatformModifierCommand) != 0)
		state |= MS_MOD2;
	if ((t_state & kOXTPlatformModifierCapsLock) != 0)
		state |= MS_CAPS_LOCK;
	
	return state;
}

bool OXTScreenDC::getkeysdown(OXTListRef &r_list)
{	
	OXTAutoMallocPointer<OXTPlatformKeyCode> t_codes;
	uindex_t t_code_count;
	if (!OXTPlatformGetKeyState(&t_codes, t_code_count))
		return false;
	
    bool t_success;
    OXTAutoListRef t_list;
    t_success = OXTListCreateMutable(',', &t_list);
    
	for(uindex_t i = 0; t_success && i < t_code_count; i++)
		t_success = OXTListAppendUnsignedInteger(*t_list, (*t_codes)[i]);
	
    if (t_success)
        t_success = OXTListCopy(*t_list, r_list);
    
    return t_success;
}

Boolean OXTScreenDC::getmouse(uint2 button, Boolean& r_abort)
{
	r_abort = False;
	return OXTPlatformGetMouseButtonState(button);
}

Boolean OXTScreenDC::getmouseclick(uint2 p_button, Boolean& r_abort)
{
	r_abort = False;
	
	OXTPoint t_location;
	bool t_clicked;
	t_clicked = OXTPlatformGetMouseClick(p_button, t_location);
	
	OXTPoint t_clickloc;
	t_clickloc.x = t_location . x;
	t_clickloc.y = t_location . y;
	OXTscreen->setclickloc(OXTInputGetMouseStack(), t_clickloc);
	
	return t_clicked;
}

Boolean OXTScreenDC::wait(real8 duration, Boolean dispatch, Boolean anyevent)
{
    OXTDeletedObjectsEnterWait(dispatch);
    
	// PERFORMANCE FIX: Flush any pending asynchronous screen updates before waiting
	// This ensures visual consistency when scripts use 'wait'
	for (uindex_t i = OXTOpenStacksGetCount(); i > 0; i--)
	{
		OXTStack *sptr = OXTOpenStacksGet(i - 1);
		if (sptr != nil && sptr->getwindow() != nil)
			OXTPlatformFlushWindowPendingDraws(sptr->getwindow());
	}
    
	real8 curtime = clocktime();
	
	if (duration < 0.0)
		duration = 0.0;
	
	real8 exittime = curtime + duration;
	
	Boolean abort = False;
	Boolean done = False;
	
	m_wait_depth++;
	
	do
	{
		// IM-2014-03-13: [[ revBrowserCEF ]] call additional runloop callbacks
		DoRunloopActions();
		
		// Check for abort.
		if (abortkey())
		{
			abort = True;
			break;
		}
		
		// Dispatch any notify events.
		if (OXTNotifyDispatch(dispatch == True))
        {
            if (anyevent)
                break;
        }
		
        // MW-2015-01-08: [[ EventQueue ]] Reinstate event queue poking.
		OXTModeQueueEvents();
        
		// Handle pending events
		real8 eventtime = exittime;
		if (handlepending(curtime, eventtime, dispatch) ||
            (dispatch && OXTEventQueueDispatch()))
		{
			if (anyevent)
				done = True;
			
			if (OXTEngineIsQuitting())
			{
				abort = True;
				break;
			}
		}
		
		// MW-2012-09-19: [[ Bug 10218 ]] Make sure we update the screen in case
		//   any engine event handling methods need us to.
		// OXT-Beyond: at once, whether or not it was due after a statement
		OXTRedrawUpdateScreenForWait();
		
		// Get the time now
		curtime = clocktime();
		
		// And work out how long to sleep for. (OXT-Beyond: not at all when a
		// script has quit. One that did so when the engine had just started, and
		// with no event left, made it wait for a minute.)
		real8 t_sleep;
		t_sleep = 0.0;
		if (curtime >= exittime)
			done = True;
		else if (!done && !OXTEngineIsQuitting() && eventtime > curtime)
			t_sleep = OXTMin(eventtime - curtime, exittime - curtime);
		
		// IM-2014-06-25: [[ Bug 12671 ]] If there are runloop actions then set a timeout instead of waiting for the next event
		if (HasRunloopActions())
			t_sleep = OXTMin(0.01, t_sleep);
        
		// Wait for t_sleep seconds and collect at most one event. If an event
		// is collected and anyevent is True, then we are done.
		if (OXTPlatformWaitForEvent(t_sleep, dispatch == False))
        {
            if (anyevent)
                done = True;
        }
		
		// If 'quit' has been set then we must have got a finalization request
		if (OXTEngineIsQuitting())
		{
			abort = True;
			break;
		}
	}
	while(!done);
	
	m_wait_depth--;
	
	// MW-2012-09-19: [[ Bug 10218 ]] Make sure we update the screen in case
	//   any engine event handling methods need us to.
	OXTRedrawUpdateScreenForWait();
    
    OXTDeletedObjectsLeaveWait(dispatch);
	
	return abort;
}

void OXTScreenDC::flushevents(uint2 e)
{
	// Only really the mouseDown / mouseUp / keyDown / keyUp events make sense to
	// flush these days, the remaining event types are quite tied to Mac Classic!
	OXTPlatformEventMask t_mask;
	t_mask = 0;
	if (e == FE_MOUSEDOWN)
		t_mask = kOXTPlatformEventMouseDown;
	else if (e == FE_MOUSEUP)
		t_mask = kOXTPlatformEventMouseUp;
	else if (e == FE_KEYDOWN)
		t_mask = kOXTPlatformEventKeyDown;
	else if (e == FE_KEYUP)
		t_mask = kOXTPlatformEventKeyUp;
    else if (e == FE_ALL)
        t_mask = kOXTPlatformEventMouseDown | kOXTPlatformEventMouseUp | kOXTPlatformEventKeyDown | kOXTPlatformEventKeyUp;
    
    OXTPlatformFlushEvents(t_mask);
}

////////////////////////////////////////////////////////////////////////////////

void OXTScreenDC::clearIME(Window w)
{
	OXTField *t_field = OXTField::getactive();
	if (t_field == nil)
		return;
	
	OXTPlatformResetTextInputInWindow(t_field -> getstack() -> getwindow());
}

void OXTScreenDC::activateIME(Boolean activate)
{
	OXTField *t_field = OXTField::getactive();
	if (t_field == nil)
		return;
	
	OXTPlatformConfigureTextInputInWindow(t_field -> getstack() -> getwindow(), activate);
}

void OXTScreenDC::closeIME()
{
}

////////////////////////////////////////////////////////////////////////////////

void OXTScreenDC::getsystemappearance(OXTSystemAppearance &r_appearance)
{
	OXTPlatformGetSystemProperty(kOXTPlatformSystemPropertySystemAppearance, kOXTPlatformPropertyTypeInt32, &r_appearance);
}

// OXT-Beyond: the light appearance for a page that is printed (mac-core.mm)
bool OXTScreenDC::forcelightappearance(bool p_force)
{
	return OXTPlatformForceLightAppearance(p_force);
}

////////////////////////////////////////////////////////////////////////////////

extern bool OXTListSystemPrinters(OXTStringRef &);
extern OXTPrinter *OXTCreateSystemPrinter(void);

bool OXTScreenDC::listprinters(OXTStringRef& r_printers)
{
	return OXTListSystemPrinters(r_printers);
}

OXTPrinter *OXTScreenDC::createprinter(void)
{
	return OXTCreateSystemPrinter();
}

////////////////////////////////////////////////////////////////////////////////

// TD-2013-07-01: [[ DynamicFonts ]]
bool OXTScreenDC::loadfont(OXTStringRef p_path, bool p_globally, void*& r_loaded_font_handle)
{
	return OXTPlatformLoadFont(p_path, p_globally, (OXTPlatformLoadedFontRef&)r_loaded_font_handle);
}

bool OXTScreenDC::unloadfont(OXTStringRef p_path, bool p_globally, void *p_loaded_font_handle)
{
	return OXTPlatformUnloadFont(p_path, p_globally, (OXTPlatformLoadedFontRef)p_loaded_font_handle);
}

////////////////////////////////////////////////////////////////////////////////

class OXTSystemScriptEnvironment: public OXTScriptEnvironment
{
public:
    // SN-2014-07-23: [[ Bug 12907 ]]
    //  Update as well OXTSreenDC::createscriptenvironment (and callees)
	OXTSystemScriptEnvironment(OXTStringRef p_language)
	{
		m_references = 1;
		OXTPlatformScriptEnvironmentCreate(p_language, m_env);
	}
	
	~OXTSystemScriptEnvironment(void)
	{
		OXTPlatformScriptEnvironmentRelease(m_env);
	}
	
	void Retain(void)
	{
		m_references += 1;
	}
	
	void Release(void)
	{
		m_references -= 1;
		if (m_references == 0)
			delete this;
	}
	
	bool Define(const char *p_name, OXTScriptEnvironmentCallback p_callback)
	{
		return OXTPlatformScriptEnvironmentDefine(m_env, p_name, (OXTPlatformScriptEnvironmentCallback)p_callback);
	}
	
	void Run(OXTStringRef p_script, OXTStringRef &r_result)
	{
		OXTPlatformScriptEnvironmentRun(m_env, p_script, r_result);
	}
	
	char *Call(const char *p_method, const char **p_arguments, uindex_t p_argument_count)
	{
		char *t_result;
		t_result = nil;
		OXTPlatformScriptEnvironmentCall(m_env, p_method, p_arguments, p_argument_count, t_result);
		return t_result;
	}

private:
	uint32_t m_references;
	OXTPlatformScriptEnvironmentRef m_env;
};

// SN-2014-07-23: [[ Bug 12907 ]]
//  Update as well OXTSreenDC::createscriptenvironment (and callees)
OXTScriptEnvironment *OXTScreenDC::createscriptenvironment(OXTStringRef p_language)
{
	return new OXTSystemScriptEnvironment(p_language);
}

////////////////////////////////////////////////////////////////////////////////

OXTDragAction OXTScreenDC::dodragdrop(Window w, OXTDragActionSet p_allowed_actions, OXTImage *p_image, const OXTPoint* p_image_offset)
{
	OXTPlatformAllowedDragOperations t_operations;
	t_operations = kOXTPlatformDragOperationNone;
	if ((p_allowed_actions & DRAG_ACTION_COPY) != 0)
		t_operations |= kOXTPlatformDragOperationCopy;
	if ((p_allowed_actions & DRAG_ACTION_MOVE) != 0)
		t_operations |= kOXTPlatformDragOperationMove;
	if ((p_allowed_actions & DRAG_ACTION_LINK) != 0)
		t_operations |= kOXTPlatformDragOperationLink;
	
	OXTImageBitmap *t_image_bitmap;
	t_image_bitmap = nil;
	if (p_image != nil)
	{
		// (An image that can't be drawn is not shown beside the pointer. What is dragged is)
		OXTImageBitmap *t_bitmap = nil;
		if (p_image -> lockbitmap(t_bitmap, true))
		{
			if (!OXTImageCopyBitmap(t_bitmap, t_image_bitmap))
			{
				OXTNoMemoryTellScript();
				t_image_bitmap = nil;
			}
			p_image -> unlockbitmap(t_bitmap);
		}
	}
	
	OXTPlatformDragOperation t_op;
	OXTPlatformDoDragDrop(w, t_operations, t_image_bitmap, p_image_offset, t_op);
	
	OXTImageFreeBitmap(t_image_bitmap);
	
	OXTDragAction t_action;
	switch(t_op)
	{
		case kOXTPlatformDragOperationNone:
			t_action = DRAG_ACTION_NONE;
			break;
		case kOXTPlatformDragOperationCopy:
			t_action = DRAG_ACTION_COPY;
			break;
		case kOXTPlatformDragOperationLink:
			t_action = DRAG_ACTION_LINK;
			break;
		case kOXTPlatformDragOperationMove:
			t_action = DRAG_ACTION_MOVE;
			break;
	}
	
	return t_action;
}

////////////////////////////////////////////////////////////////////////////////

// SN-2014-07-23: [[ Bug 12907 ]] File > Import as control > Snapshot from screen
//  Mismatching types - thus the 'unimplemented' OXTUICDC::snapshot was called instead of the OXTScreenDC one
OXTImageBitmap *OXTScreenDC::snapshot(OXTRectangle &p_rect, uint4 p_window, OXTStringRef p_display_name, OXTPoint *p_size)
{
	OXTSnapshotOutcome t_outcome;
	return snapshotforscript(p_rect, p_window, p_display_name, p_size, t_outcome);
}

OXTImageBitmap *OXTScreenDC::snapshotforscript(OXTRectangle &p_rect, uint4 p_window, OXTStringRef p_display_name, OXTPoint *p_size, OXTSnapshotOutcome& r_outcome)
{
	r_outcome = kOXTSnapshotOutcomeComplete;

	// The screen as the script has left it: the update for its last
	// statements may not have been due yet (OXTRedrawIsScreenUpdateDue)
	OXTRedrawCatchUpScreen();

	OXTImageBitmap *t_bitmap;
	t_bitmap = nil;
	if (p_window == 0)
	{
		if (p_rect . width == 0 || p_rect . height == 0)
			OXTPlatformScreenSnapshotOfUserArea(p_size, r_outcome, t_bitmap);
		else
			OXTPlatformScreenSnapshot(p_rect, p_size, r_outcome, t_bitmap);
	}
	else
	{
		if (p_rect.width == 0 || p_rect.height == 0)
			OXTPlatformScreenSnapshotOfWindow(p_window, p_size, t_bitmap);
		else
			// IM-2014-04-03: [[ Bug 12115 ]] If window and non-empty rect given then call appropriate snapshot function
			OXTPlatformScreenSnapshotOfWindowArea(p_window, p_rect, p_size, t_bitmap);
	}
	return t_bitmap;
}

////////////////////////////////////////////////////////////////////////////////

void OXTScreenDC::controlgainedfocus(OXTStack *p_stack, uint32_t p_id)
{
	OXTPlatformWindowRef t_window = p_stack -> getwindow();
	if (t_window != nullptr)
	{
		OXTPlatformSwitchFocusToView(p_stack -> getwindow(), p_id);
	}
}

void OXTScreenDC::controllostfocus(OXTStack *p_stack, uint32_t p_id)
{
}

////////////////////////////////////////////////////////////////////////////////

void OXTScreenDC::hidecursoruntilmousemoves(void)
{
    OXTPlatformHideCursorUntilMouseMoves();
}

int32_t OXTScreenDC::getcursorextentbelowhotspot(void)
{
    return OXTPlatformGetCursorExtentBelowHotSpot();
}

////////////////////////////////////////////////////////////////////////////////

OXTUIDC *OXTCreateScreenDC(void)
{
	return new OXTScreenDC;
}

////////////////////////////////////////////////////////////////////////////////
