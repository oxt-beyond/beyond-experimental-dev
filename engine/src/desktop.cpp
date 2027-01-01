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
#include "unicode.h"

#include "exec.h"
#include "scriptpt.h"
#include "oxterror.h"
#include "globals.h"
#include "currentstacks.h"
#include "lockmessages.h"
#include "mainloop.h"
#include "mode.h"
#include "startup.h"
#include "engine-settings.h"
#include "inputstate.h"
#include "dragdrop.h"
#include "util.h"
#include "stack.h"
#include "card.h"
#include "debug.h"
#include "dispatch.h"
#include "oxtcontrol.h"
#include "field.h"
#include "graphics_util.h"
#include "redraw.h"
#include "aclip.h"
#include "clipboard.h"

#include "desktop-dc.h"
#include "param.h"

////////////////////////////////////////////////////////////////////////////////

#if defined(FEATURE_PLATFORM_APPLICATION)

void X_main_loop(void)
{
	// A pending respring runs first: OpenXTalk Lite's macOS respring quits, to
	// unwind the handlers before it runs
	for (;;)
	{
		if (OXTMainLoopRunRespring())
			continue;
		if (OXTEngineIsQuitting() && !OXTMainLoopIsInRespring())
			break;
		X_main_loop_iteration();
	}
}

////////////////////////////////////////////////////////////////////////////////

void OXTPlatformHandleApplicationStartup(int p_argc, OXTStringRef *p_argv, OXTStringRef *p_envp, int& r_error_code, OXTStringRef & r_error_message)
{
    struct X_init_options t_options;
    t_options.argc = p_argc;
    t_options.argv = p_argv;
    t_options.envp = p_envp;
    t_options.app_code_path = nullptr;

	if (X_init(t_options))
	{
		r_error_code = 0;
		r_error_message = nil;
		return;
	}

    r_error_code = -1;

    // (There is nothing more to tell if X_init has done it)
    bool t_is_told;
    OXTAutoStringRef t_reason;
    X_get_startup_error(&t_reason, t_is_told);
    r_error_message = t_is_told ? nil : OXTValueRetain(*t_reason);
}

void OXTPlatformHandleApplicationShutdown(int& r_exit_code)
{
	r_exit_code = X_close();
}

void OXTPlatformHandleApplicationShutdownRequest(bool& r_terminate)
{
	switch(OXTDefaultStackGet()->getcard()->message(OXTM_shut_down_request))
	{
		case ES_PASS:
		case ES_NOT_HANDLED:
			OXTDefaultStackGet()->getcard()->message(OXTM_shut_down);
			OXTEngineQuitAndExitHandlers();
			r_terminate = true;
			break;
		default:
			r_terminate = false;
			break;
	}
}

void OXTPlatformHandleApplicationSuspend(void)
{
	// (The system can tell of these before there is a screen)
	if (OXTscreen != nil)
		OXTscreen -> hidebackdrop(true);

	// FG-2014-09-22: [[ Bugfix 13480 ]] May have no default stack on startup
    if (OXTDefaultStackGet() != nil)
        OXTDefaultStackGet() -> getcard() -> message(OXTM_suspend);
	OXTUIDC::setapplicationisactive(false);
	// (Controls have other colours when the application is not the one in front)
	OXTRedrawDirtyScreen();
}

void OXTPlatformHandleApplicationResume(void)
{
	if (OXTscreen != nil)
		OXTscreen -> hidebackdrop(false);

	// FG-2014-09-22: [[ Bugfix 13480 ]] May have no default stack on startup
    OXTUIDC::setapplicationisactive(true);
	OXTRedrawDirtyScreen();
    if (OXTDefaultStackGet() != nil)
        OXTDefaultStackGet() -> getcard() -> message(OXTM_resume);
}

// A stack that a person opens in the Finder, say. Those that come before the engine is ready wait
void OXTPlatformHandleApplicationOpenDocument(OXTStringRef p_path)
{
	if (OXTModeShouldQueueOpeningStacks())
	{
		OXTStartupAddStack(p_path);
	}
	else
	{
		OXTStack *stkptr;  //stack pointer
		if (OXTdispatcher->loadfile(p_path, stkptr) == IO_NORMAL)
			stkptr->open();
	}
}

void OXTPlatformHandleApplicationRun(bool& r_continue)
{
	if (!OXTMainLoopRunRespring())
	{
		X_main_loop_iteration();
		// OpenXTalk Lite's macOS respring quits to unwind the handlers: run it
		// now rather than end
		OXTMainLoopRunRespring();
	}
    r_continue = !OXTEngineIsQuitting();
}

#endif // FEATURE_PLATFORM_APPLICATION

////////////////////////////////////////////////////////////////////////////////

void OXTPlatformHandleSystemAppearanceChanged(void)
{
	if (OXTscreen == nil)
		return;
	
	//-- tperry 11th October 2025
	// Redraw all stacks to reflect new appearance colors
	// (Colors are now applied at render time in OXTObject::getforecolor)
	OXTRedrawDirtyScreen();
	
	// Also send the message so scripts can handle it if needed
	OXTscreen -> delaymessage(OXTDefaultStackGet() -> getcurcard(), OXTM_system_appearance_changed);
}

////////////////////////////////////////////////////////////////////////////////

#if defined (FEATURE_PLATFORM_WINDOW)
void OXTPlatformHandleWindowCloseRequest(OXTPlatformWindowRef p_window)
{
	OXTdispatcher -> wclose(p_window);
}

void OXTPlatformHandleWindowClose(OXTPlatformWindowRef p_window)
{
	OXTStack *t_stack;
	t_stack = OXTdispatcher -> findstackd(p_window);
	if (t_stack == nil)
		return;
    
    else
    {
        t_stack -> kunfocus();
        t_stack -> close();
        t_stack -> checkdestroy();
    }
}

void OXTPlatformHandleWindowCancel(OXTPlatformWindowRef p_window)
{
	OXTStack *t_stack;
	t_stack = OXTdispatcher -> findstackd(p_window);
	if (t_stack == nil)
		return;
    
    // Handle any cancelled popup menus.
    OXTdispatcher -> closemenus();

    // Now make sure the stack is indeed closed, it might be a transient.
    if (t_stack -> getopened() != 0)
    {
        t_stack -> kunfocus();
        t_stack -> close();
        t_stack -> checkdestroy();
    }
}

void OXTPlatformHandleWindowReshape(OXTPlatformWindowRef p_window)
{
	OXTdispatcher -> wreshape(p_window);
}

void OXTPlatformHandleWindowConstrain(OXTPlatformWindowRef p_window, OXTPoint p_proposed_size, OXTPoint& r_wanted_size)
{
	OXTStack *t_stack;
	t_stack = OXTdispatcher -> findstackd(p_window);
	if (t_stack == nil)
	{
		r_wanted_size = p_proposed_size;
		return;
	}
	
	t_stack -> constrain(p_proposed_size, r_wanted_size);
}

void OXTPlatformHandleWindowRedraw(OXTPlatformWindowRef p_window, OXTPlatformSurfaceRef p_surface, OXTGRegionRef p_region)
{
	if (((OXTScreenDC *)OXTscreen) -> isbackdrop(p_window))
	{
		((OXTScreenDC *)OXTscreen) -> redrawbackdrop(p_surface, p_region);
		return;
	}
		
	OXTdispatcher -> wredraw(p_window, p_surface, p_region);
}

void OXTPlatformHandleWindowIconify(OXTPlatformWindowRef p_window)
{
	OXTdispatcher -> wiconify(p_window);
}

void OXTPlatformHandleWindowUniconify(OXTPlatformWindowRef p_window)
{
	OXTdispatcher -> wuniconify(p_window);
}

void OXTPlatformHandleWindowFocus(OXTPlatformWindowRef p_window)
{
	OXTdispatcher -> wkfocus(p_window);
}

void OXTPlatformHandleWindowUnfocus(OXTPlatformWindowRef p_window)
{
	OXTdispatcher -> wkunfocus(p_window);
}

void OXTPlatformHandleViewFocusSwitched(OXTPlatformWindowRef p_window, uint32_t p_view_id)
{
	OXTStack *t_stack;
	t_stack = OXTdispatcher -> findstackd(p_window);
	if (t_stack == nil)
		return;
	
	if (p_view_id == 0)
		t_stack -> getcard() -> kfocus();
	else
	{
		OXTControl *t_control;
        OXTAutoStringRef t_id;
        OXTMust(OXTStringFormat(&t_id, "%d", p_view_id));
        
		t_control = t_stack -> getcard() -> getchild(CT_ID, *t_id, CT_LAYER, CT_UNDEFINED);
		if (t_control != nil)
			t_stack -> kfocusset(t_control);
		else
			t_stack -> getcard() -> kunfocus();
	}
}

////////////////////////////////////////////////////////////////////////////////

void OXTPlatformHandleMouseEnter(OXTPlatformWindowRef p_window)
{
	OXTStack *t_stack;
	t_stack = OXTdispatcher -> findstackd(p_window);
	if (t_stack == nil)
		return;
	
	if (OXTInputGetMouseStack() != t_stack)
	{
		OXTInputSetMouseStack(t_stack);
		t_stack -> enter();
	}
	
	// MW-2014-06-23: [[ Bug 12670 ]] This shouldn't be necessary as mouseEnter
	//   is followed immediately by a mouseMove after the mouseLoc has been
	//   updated.
	/*OXTObject *t_menu;
	t_menu = OXTdispatcher -> getmenu();
	if (t_menu == nil)
		OXTInputGetMouseStack() -> mfocus(OXTInputGetMouseX(), OXTInputGetMouseY());
	else
		t_menu -> mfocus(OXTInputGetMouseX(), OXTInputGetMouseY());*/
}

void OXTPlatformHandleMouseLeave(OXTPlatformWindowRef p_window)
{
	OXTStack *t_stack;
	t_stack = OXTdispatcher -> findstackd(p_window);
	if (t_stack == nil)
		return;
	
	// (it is in no stack from then on; when a handler has waited, it may be in one again)
	if (OXTInputGetMouseStack() == t_stack)
		OXTInputGetMouseStack() -> munfocus();
}

void OXTPlatformHandleMouseMove(OXTPlatformWindowRef p_window, OXTPoint p_location)
{
	OXTStack *t_stack;
	t_stack = OXTdispatcher -> findstackd(p_window);
	if (t_stack == nil)
		return;
	
	OXTObject *t_menu;
	t_menu = OXTdispatcher -> getmenu();
	
	if (OXTInputGetMouseStack() == t_stack || t_menu != nil)
	{
		OXTInputSetEventTime(OXTPlatformGetEventTime());
		
		OXTObject *t_target;
		t_target = t_menu != nil ? t_menu : OXTInputGetMouseStack();
		
		// IM-2014-02-12: [[ StackScale ]] mfocus will translate target stack to menu stack coords
		//   so in both cases we pass target stack coords.
		// IM-2014-02-14: [[ StackScale ]] Don't try to convert if target is null
		OXTPoint t_mouseloc;
		if (t_stack != nil)
			t_mouseloc = t_stack->windowtostackloc(p_location);
		
		OXTInputSetMouseLoc(t_mouseloc.x, t_mouseloc.y);
		
        //OXTLog("MouseMove(%p, %d, %d)", t_target, t_mouseloc . x, t_mouseloc . y);
		
		// (a handler can delete what gets the event)
		OXTObjectKeeper t_keeper(t_target);
		t_target -> mfocus(t_mouseloc . x, t_mouseloc . y);		
	}
}

void OXTPlatformHandleMouseDown(OXTPlatformWindowRef p_window, uint32_t p_button, uint32_t p_count)
{
	OXTInputPress t_press(kOXTInputPresserMouse);
	
    if (((OXTScreenDC *)OXTscreen) -> isbackdrop(p_window))
	{
		((OXTScreenDC *)OXTscreen) -> mousedowninbackdrop(p_button, p_count);
		return;
	}
	
	OXTStack *t_stack;
	t_stack = OXTdispatcher -> findstackd(p_window);
	if (t_stack == nil)
		return;
	
	OXTObject *t_menu;
	t_menu = OXTdispatcher -> getmenu();
	
	if (OXTInputGetMouseStack() == t_stack || t_menu != nil)
	{
		OXTInputAddButtons(1 << p_button);
		
		OXTInputSetEventTime(OXTPlatformGetEventTime());
		OXTInputSetClickLoc(OXTInputGetMouseX(), OXTInputGetMouseY());
		OXTInputSetClickStack(OXTInputGetMouseStack());
		
		OXTObject *t_target;
		t_target = t_menu != nil ? t_menu : OXTInputGetClickStack();
		OXTObjectKeeper t_keeper(t_target);
		
		OXTInputSetTripleClick(p_count == 2);
		
        //OXTLog("MouseDown(%p, %d, %d)", t_target, p_button, p_count);
		
		if (p_count != 1)
		{
			if (p_count == 0 && !OXTDragDropIsSource())
			{
				OXTDragDropPrepare();
                // ensure the dragboard is bound correctly
                OXTAutoRefcounted<OXTRawClipboard> t_dragboard(OXTRawClipboard::CreateSystemDragboard());
                OXTClipboard::GetSystemDragboard()->Rebind(t_dragboard);
            }
			
			t_target -> mdown(p_button + 1);
		}
		else
			t_target -> doubledown(p_button + 1);
	}
}

void OXTPlatformHandleMouseUp(OXTPlatformWindowRef p_window, uint32_t p_button, uint32_t p_count)
{
	OXTInputPress t_press(kOXTInputPresserMouse);
	
	if (((OXTScreenDC *)OXTscreen) -> isbackdrop(p_window))
	{
		((OXTScreenDC *)OXTscreen) -> mouseupinbackdrop(p_button, p_count);
		return;
	}
	
	OXTStack *t_stack;
	t_stack = OXTdispatcher -> findstackd(p_window);
	if (t_stack == nil)
		return;
	
	OXTObject *t_menu;
	t_menu = OXTdispatcher -> getmenu();
	
	if (OXTInputGetMouseStack() == t_stack || t_menu != nil)
	{
		OXTInputRemoveButtons(1 << p_button);
		
		OXTInputSetEventTime(OXTPlatformGetEventTime());
    
        // PM-2015-03-30: [[ Bug 15091 ]] When we "go to card X" on mouseDown, the click stack becomes nil because of OXTStack::close().  
        if (OXTInputGetClickStack() == nil)
            OXTInputSetClickStack(OXTInputGetMouseStack());
        
		OXTObject *t_target;
		t_target = t_menu != nil ? t_menu : OXTInputGetClickStack();
		OXTObjectKeeper t_keeper(t_target);
		
        //OXTLog("MouseUp(%p, %d, %d)", t_target, p_button, p_count);
		
		if (p_count != 1)
			t_target -> mup(p_button + 1, false);
		else
			t_target -> doubleup(p_button + 1);
	}
}

void OXTPlatformHandleMouseDrag(OXTPlatformWindowRef p_window, uint32_t p_button)
{
    OXTdispatcher -> wmdrag(p_window);
}

void OXTPlatformHandleMouseRelease(OXTPlatformWindowRef p_window, uint32_t p_button, bool p_was_menu)
{
	OXTInputPress t_press(kOXTInputPresserMouse);
	
	if (((OXTScreenDC *)OXTscreen) -> isbackdrop(p_window))
	{
		((OXTScreenDC *)OXTscreen) -> mousereleaseinbackdrop(p_button);
		return;
	}
	
	OXTStack *t_stack;
	t_stack = OXTdispatcher -> findstackd(p_window);
	if (t_stack == nil)
		return;
	
	OXTObject *t_menu;
	t_menu = OXTdispatcher -> getmenu();
	
	if (OXTInputGetMouseStack() == t_stack || t_menu != nil)
	{
		OXTInputSetTripleClick(false);
		
		OXTInputRemoveButtons(1 << p_button);
		
		// If the press was 'released' i.e. cancelled then we stop messages, mup then
		// dispatch a mouseRelease message ourselves.
		
		// FG-2013-10-09 [[ Bugfix 11208 ]]
		// CS_NO_MESSAGES only applies to the target and not the controls it contains
		// so the mouse up message (on mouseUp) gets sent when it isn't desired
		// Hopefully nobody depends on the old behaviour...
        
        // FG-2014-06-27 [[ Bugfix 12705 ]]
        // Turns out that sending a release message directly to the stack won't
        // work because it will never get delivered to the control with mouse
        // focus. Instead, the mup handler has been changed to accept a second
        // parameter that, when true, indicates that this is a release event.
		
		// (nil when the handler of the press has closed the stack that was clicked, and
		// shows another one in its window: as in OXTPlatformHandleMouseUp)
		if (OXTInputGetClickStack() == nil)
			OXTInputSetClickStack(OXTInputGetMouseStack());
		
		OXTObject *t_target;
		t_target = t_menu != nil ? t_menu : OXTInputGetClickStack();
		OXTObjectKeeper t_keeper(t_target);
		
        // MW-2014-06-11: [[ Bug 12339 ]] Only send a mouseRelease message if this wasn't the result of a popup menu.
        if (!p_was_menu)
            t_target -> mup(p_button + 1, true);
        else
        {
            OXTMessagesLocked t_locked;
            t_target -> mup(p_button + 1, true);
        }
        
        //OXTLog("MouseRelease(%p, %d)", t_target, p_button);
	}
}

void OXTPlatformHandleMouseScroll(OXTPlatformWindowRef p_window, int p_dx, int p_dy)
{
	OXTStack *t_stack;
	t_stack = OXTdispatcher -> findstackd(p_window);
	if (t_stack == nil)
		return;
	
	const KeySym t_keys[] =
	{
		KeySym(p_dy == 0 ? 0 : p_dy < 0 ? XK_WheelUp : XK_WheelDown),
		KeySym(p_dx == 0 ? 0 : p_dx < 0 ? XK_WheelLeft : XK_WheelRight),
	};
	
	for (KeySym t_key : t_keys)
	{
		if (t_key == 0)
			continue;
		
		// (each time: a handler of the first can have closed the stack)
		if (OXTInputGetMouseStack() != t_stack)
			return;
		
		OXTObject *mfocused;
		mfocused = OXTInputGetMouseStack()->getcard()->getmfocused();
		if (mfocused == NULL)
			mfocused = OXTInputGetMouseStack() -> getcard();
		if (mfocused == NULL)
			mfocused = OXTInputGetMouseStack();
		
		mfocused -> kdown(kOXTEmptyString, t_key);
	}
}

//////////

static OXTPlatformDragOperation dragaction_to_dragoperation(OXTDragAction p_action)
{
	switch(p_action)
	{
		case DRAG_ACTION_NONE:
			return kOXTPlatformDragOperationNone;
		case DRAG_ACTION_MOVE:
			return kOXTPlatformDragOperationMove;
		case DRAG_ACTION_COPY:
			return kOXTPlatformDragOperationCopy;
		case DRAG_ACTION_LINK:
			return kOXTPlatformDragOperationLink;
	}
	
	assert(false);
	
	return kOXTPlatformDragOperationNone;
}

void OXTPlatformHandleDragEnter(OXTPlatformWindowRef p_window, OXTRawClipboard* p_dragboard, OXTPlatformDragOperation& r_operation)
{
    // On some platforms (Mac and iOS), the drag board used for drag-and-drop
    // operations may not be the main drag board. If a non-NULL clipboard was
    // supplied for this operation, tell the engine drag board to re-bind to it.
    if (p_dragboard != NULL)
        OXTClipboard::GetSystemDragboard()->Rebind(p_dragboard);
	
    OXTdispatcher->wmdragenter(p_window);
    
	r_operation = dragaction_to_dragoperation(OXTDragDropGetAction());
}

void OXTPlatformHandleDragMove(OXTPlatformWindowRef p_window, OXTPoint p_location, OXTPlatformDragOperation& r_operation)
{
	OXTdispatcher -> wmdragmove(p_window, p_location . x, p_location . y);
	
	r_operation = dragaction_to_dragoperation(OXTDragDropGetAction());
}

void OXTPlatformHandleDragLeave(OXTPlatformWindowRef p_window)
{
    // On some platforms (Mac and iOS), the drag board used for drag-and-drop
    // operations may not be the main drag board. Reset the drag board back to
    // the main one after the drag has left.
    OXTAutoRefcounted<OXTRawClipboard> t_dragboard(OXTRawClipboard::CreateSystemDragboard());
    OXTClipboard::GetSystemDragboard()->Rebind(t_dragboard);
    
    OXTdispatcher -> wmdragleave(p_window);
}

void OXTPlatformHandleDragDrop(OXTPlatformWindowRef p_window, bool& r_accepted)
{
	OXTdispatcher -> wmdragdrop(p_window);
	
    // On some platforms (Mac and iOS), the drag board used for drag-and-drop
    // operations may not be the main drag board. Reset the drag board back to
    // the main one after the drag has left.
    OXTAutoRefcounted<OXTRawClipboard> t_dragboard(OXTRawClipboard::CreateSystemDragboard());
    OXTClipboard::GetSystemDragboard()->Rebind(t_dragboard);
    
	// PLATFORM-TODO: Should we do more than this? i.e. Should the dragDrop
	//   message be able to signal refusal?
	r_accepted = true;
}

#endif // FEATURE_PLATFORM_WINDOW

////////////////////////////////////////////////////////////////////////////////
