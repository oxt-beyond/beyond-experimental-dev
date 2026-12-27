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
#include "mcerror.h"
#include "globals.h"
#include "engine-settings.h"
#include "inputstate.h"
#include "dragdrop.h"
#include "util.h"
#include "stack.h"
#include "card.h"
#include "debug.h"
#include "dispatch.h"
#include "mccontrol.h"
#include "field.h"
#include "graphics_util.h"
#include "redraw.h"
#include "player.h"
#include "aclip.h"
#include "stacklst.h"
#include "clipboard.h"

#include "desktop-dc.h"
#include "param.h"

////////////////////////////////////////////////////////////////////////////////

// Draws all of the open stacks again: controls have other colours in the dark appearance,
// with another accent colour, and on a Mac when the application is not the one in front
static void MCPlatformRedrawStacks(void)
{
	// (The system can tell of these before the engine has its list of stacks)
	if (MCstacks == nil)
		return;

	MCStacknode *t_first;
	t_first = MCstacks -> topnode();
	if (t_first == nil)
		return;

	MCStacknode *t_node;
	t_node = t_first;
	do
	{
		t_node -> getstack() -> dirtyall();
		t_node = t_node -> next();
	}
	while (t_node != t_first);
}

////////////////////////////////////////////////////////////////////////////////

#if defined(FEATURE_PLATFORM_APPLICATION)

// Respring support: defined in dskmain.cpp and set by respring.cpp in
// development builds. The Windows and Linux main loops check it the same way.
extern Boolean (*MCRespringIsPendingPtr)(void);
extern Boolean (*MCRespringDoRespringPtr)(void);
extern Boolean MCRespringInProgress;

// Runs a pending respring; returns true if one ran
static bool MCPlatformRunPendingRespring(void)
{
	if (MCRespringIsPendingPtr == nil || !MCRespringIsPendingPtr())
		return false;

	MCRespringInProgress = True;
	MCRespringDoRespringPtr();
	MCRespringInProgress = False;
	MCEngineCancelQuit();
	MCexitall = False;
	return true;
}

void X_main_loop(void)
{
	// A pending respring runs first: OpenXTalk Lite's macOS respring quits, to
	// unwind the handlers before it runs
	for (;;)
	{
		if (MCPlatformRunPendingRespring())
			continue;
		if (MCEngineIsQuitting() && !MCRespringInProgress)
			break;
		X_main_loop_iteration();
	}
}

////////////////////////////////////////////////////////////////////////////////

void MCPlatformHandleApplicationStartup(int p_argc, MCStringRef *p_argv, MCStringRef *p_envp, int& r_error_code, MCStringRef & r_error_message)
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
    MCAutoStringRef t_reason;
    X_get_startup_error(&t_reason, t_is_told);
    r_error_message = t_is_told ? nil : MCValueRetain(*t_reason);
}

void MCPlatformHandleApplicationShutdown(int& r_exit_code)
{
	r_exit_code = X_close();
}

void MCPlatformHandleApplicationShutdownRequest(bool& r_terminate)
{
	switch(MCdefaultstackptr->getcard()->message(MCM_shut_down_request))
	{
		case ES_PASS:
		case ES_NOT_HANDLED:
			MCdefaultstackptr->getcard()->message(MCM_shut_down);
			MCEngineQuitAndExitHandlers();
			r_terminate = true;
			break;
		default:
			r_terminate = false;
			break;
	}
}

void MCPlatformHandleApplicationSuspend(void)
{
	// (The system can tell of these before there is a screen)
	if (MCscreen != nil)
		MCscreen -> hidebackdrop(true);

	// FG-2014-09-22: [[ Bugfix 13480 ]] May have no default stack on startup
    if (MCdefaultstackptr)
        MCdefaultstackptr -> getcard() -> message(MCM_suspend);
	MCUIDC::setapplicationisactive(false);
	MCPlatformRedrawStacks();
}

void MCPlatformHandleApplicationResume(void)
{
	if (MCscreen != nil)
		MCscreen -> hidebackdrop(false);

	// FG-2014-09-22: [[ Bugfix 13480 ]] May have no default stack on startup
    MCUIDC::setapplicationisactive(true);
	MCPlatformRedrawStacks();
    if (MCdefaultstackptr)
        MCdefaultstackptr -> getcard() -> message(MCM_resume);
}

void MCPlatformHandleApplicationRun(bool& r_continue)
{
	if (!MCPlatformRunPendingRespring())
	{
		X_main_loop_iteration();
		// OpenXTalk Lite's macOS respring quits to unwind the handlers: run it
		// now rather than end
		MCPlatformRunPendingRespring();
	}
    r_continue = !MCEngineIsQuitting();
}

#endif // FEATURE_PLATFORM_APPLICATION

////////////////////////////////////////////////////////////////////////////////

void MCPlatformHandleSystemAppearanceChanged(void)
{
	if (MCscreen == nil)
		return;
	
	//-- tperry 11th October 2025
	// Redraw all stacks to reflect new appearance colors
	// (Colors are now applied at render time in MCObject::getforecolor)
	MCPlatformRedrawStacks();
	
	// Also send the message so scripts can handle it if needed
	MCscreen -> delaymessage(MCdefaultstackptr -> getcurcard(), MCM_system_appearance_changed);
}

////////////////////////////////////////////////////////////////////////////////

#if defined (FEATURE_PLATFORM_WINDOW)
void MCPlatformHandleWindowCloseRequest(MCPlatformWindowRef p_window)
{
	MCdispatcher -> wclose(p_window);
}

void MCPlatformHandleWindowClose(MCPlatformWindowRef p_window)
{
	MCStack *t_stack;
	t_stack = MCdispatcher -> findstackd(p_window);
	if (t_stack == nil)
		return;
    
    else
    {
        t_stack -> kunfocus();
        t_stack -> close();
        t_stack -> checkdestroy();
    }
}

void MCPlatformHandleWindowCancel(MCPlatformWindowRef p_window)
{
	MCStack *t_stack;
	t_stack = MCdispatcher -> findstackd(p_window);
	if (t_stack == nil)
		return;
    
    // Handle any cancelled popup menus.
    MCdispatcher -> closemenus();

    // Now make sure the stack is indeed closed, it might be a transient.
    if (t_stack -> getopened() != 0)
    {
        t_stack -> kunfocus();
        t_stack -> close();
        t_stack -> checkdestroy();
    }
}

void MCPlatformHandleWindowReshape(MCPlatformWindowRef p_window)
{
	MCdispatcher -> wreshape(p_window);
}

void MCPlatformHandleWindowConstrain(MCPlatformWindowRef p_window, MCPoint p_proposed_size, MCPoint& r_wanted_size)
{
	MCStack *t_stack;
	t_stack = MCdispatcher -> findstackd(p_window);
	if (t_stack == nil)
	{
		r_wanted_size = p_proposed_size;
		return;
	}
	
	t_stack -> constrain(p_proposed_size, r_wanted_size);
}

void MCPlatformHandleWindowRedraw(MCPlatformWindowRef p_window, MCPlatformSurfaceRef p_surface, MCGRegionRef p_region)
{
	if (((MCScreenDC *)MCscreen) -> isbackdrop(p_window))
	{
		((MCScreenDC *)MCscreen) -> redrawbackdrop(p_surface, p_region);
		return;
	}
		
	MCdispatcher -> wredraw(p_window, p_surface, p_region);
}

void MCPlatformHandleWindowIconify(MCPlatformWindowRef p_window)
{
	MCdispatcher -> wiconify(p_window);
}

void MCPlatformHandleWindowUniconify(MCPlatformWindowRef p_window)
{
	MCdispatcher -> wuniconify(p_window);
}

void MCPlatformHandleWindowFocus(MCPlatformWindowRef p_window)
{
	MCdispatcher -> wkfocus(p_window);
}

void MCPlatformHandleWindowUnfocus(MCPlatformWindowRef p_window)
{
	MCdispatcher -> wkunfocus(p_window);
}

void MCPlatformHandleViewFocusSwitched(MCPlatformWindowRef p_window, uint32_t p_view_id)
{
	MCStack *t_stack;
	t_stack = MCdispatcher -> findstackd(p_window);
	if (t_stack == nil)
		return;
	
	if (p_view_id == 0)
		t_stack -> getcard() -> kfocus();
	else
	{
		MCControl *t_control;
        MCAutoStringRef t_id;
        /* UNCHECKED */ MCStringFormat(&t_id, "%d", p_view_id);
        
		t_control = t_stack -> getcard() -> getchild(CT_ID, *t_id, CT_LAYER, CT_UNDEFINED);
		if (t_control != nil)
			t_stack -> kfocusset(t_control);
		else
			t_stack -> getcard() -> kunfocus();
	}
}

////////////////////////////////////////////////////////////////////////////////

extern Boolean tripleclick;

void MCPlatformHandleMouseEnter(MCPlatformWindowRef p_window)
{
	MCStack *t_stack;
	t_stack = MCdispatcher -> findstackd(p_window);
	if (t_stack == nil)
		return;
	
	if (MCInputGetMouseStack() != t_stack)
	{
		MCInputSetMouseStack(t_stack);
		t_stack -> enter();
	}
	
	// MW-2014-06-23: [[ Bug 12670 ]] This shouldn't be necessary as mouseEnter
	//   is followed immediately by a mouseMove after the mouseLoc has been
	//   updated.
	/*MCObject *t_menu;
	t_menu = MCdispatcher -> getmenu();
	if (t_menu == nil)
		MCInputGetMouseStack() -> mfocus(MCInputGetMouseX(), MCInputGetMouseY());
	else
		t_menu -> mfocus(MCInputGetMouseX(), MCInputGetMouseY());*/
}

void MCPlatformHandleMouseLeave(MCPlatformWindowRef p_window)
{
	MCStack *t_stack;
	t_stack = MCdispatcher -> findstackd(p_window);
	if (t_stack == nil)
		return;
	
	// (it is in no stack from then on; when a handler has waited, it may be in one again)
	if (MCInputGetMouseStack() == t_stack)
		MCInputGetMouseStack() -> munfocus();
}

void MCPlatformHandleMouseMove(MCPlatformWindowRef p_window, MCPoint p_location)
{
	MCStack *t_stack;
	t_stack = MCdispatcher -> findstackd(p_window);
	if (t_stack == nil)
		return;
	
	MCObject *t_menu;
	t_menu = MCdispatcher -> getmenu();
	
	if (MCInputGetMouseStack() == t_stack || t_menu != nil)
	{
		MCInputSetEventTime(MCPlatformGetEventTime());
		
		MCObject *t_target;
		t_target = t_menu != nil ? t_menu : MCInputGetMouseStack();
		
		// IM-2014-02-12: [[ StackScale ]] mfocus will translate target stack to menu stack coords
		//   so in both cases we pass target stack coords.
		// IM-2014-02-14: [[ StackScale ]] Don't try to convert if target is null
		MCPoint t_mouseloc;
		if (t_stack != nil)
			t_mouseloc = t_stack->windowtostackloc(p_location);
		
		MCInputSetMouseLoc(t_mouseloc.x, t_mouseloc.y);
		
        //MCLog("MouseMove(%p, %d, %d)", t_target, t_mouseloc . x, t_mouseloc . y);
		
		t_target -> mfocus(t_mouseloc . x, t_mouseloc . y);		
	}
}

void MCPlatformHandleMouseDown(MCPlatformWindowRef p_window, uint32_t p_button, uint32_t p_count)
{
    if (((MCScreenDC *)MCscreen) -> isbackdrop(p_window))
	{
		((MCScreenDC *)MCscreen) -> mousedowninbackdrop(p_button, p_count);
		return;
	}
	
	MCStack *t_stack;
	t_stack = MCdispatcher -> findstackd(p_window);
	if (t_stack == nil)
		return;
	
	MCObject *t_menu;
	t_menu = MCdispatcher -> getmenu();
	
	if (MCInputGetMouseStack() == t_stack || t_menu != nil)
	{
		MCInputAddButtons(1 << p_button);
		
		MCInputSetEventTime(MCPlatformGetEventTime());
		MCInputSetClickLoc(MCInputGetMouseX(), MCInputGetMouseY());
		MCInputSetClickStack(MCInputGetMouseStack());
		
		MCObject *t_target;
		t_target = t_menu != nil ? t_menu : MCInputGetClickStack();
		
		tripleclick = p_count == 2;
		
        //MCLog("MouseDown(%p, %d, %d)", t_target, p_button, p_count);
		
		if (p_count != 1)
		{
			if (p_count == 0 && !MCdispatcher -> isdragsource())
			{
				MCDragDropPrepare();
                // ensure the dragboard is bound correctly
                MCAutoRefcounted<MCRawClipboard> t_dragboard(MCRawClipboard::CreateSystemDragboard());
                MCClipboard::GetSystemDragboard()->Rebind(t_dragboard);
            }
			
			t_target -> mdown(p_button + 1);
		}
		else
			t_target -> doubledown(p_button + 1);
	}
}

void MCPlatformHandleMouseUp(MCPlatformWindowRef p_window, uint32_t p_button, uint32_t p_count)
{
	if (((MCScreenDC *)MCscreen) -> isbackdrop(p_window))
	{
		((MCScreenDC *)MCscreen) -> mouseupinbackdrop(p_button, p_count);
		return;
	}
	
	MCStack *t_stack;
	t_stack = MCdispatcher -> findstackd(p_window);
	if (t_stack == nil)
		return;
	
	MCObject *t_menu;
	t_menu = MCdispatcher -> getmenu();
	
	if (MCInputGetMouseStack() == t_stack || t_menu != nil)
	{
		MCInputRemoveButtons(1 << p_button);
		
		MCInputSetEventTime(MCPlatformGetEventTime());
    
        // PM-2015-03-30: [[ Bug 15091 ]] When we "go to card X" on mouseDown, the click stack becomes nil because of MCStack::close().  
        if (MCInputGetClickStack() == nil)
            MCInputSetClickStack(MCInputGetMouseStack());
        
		MCObject *t_target;
		t_target = t_menu != nil ? t_menu : MCInputGetClickStack();
		
        //MCLog("MouseUp(%p, %d, %d)", t_target, p_button, p_count);
		
		if (p_count != 1)
			t_target -> mup(p_button + 1, false);
		else
			t_target -> doubleup(p_button + 1);
	}
}

void MCPlatformHandleMouseDrag(MCPlatformWindowRef p_window, uint32_t p_button)
{
    MCdispatcher -> wmdrag(p_window);
}

void MCPlatformHandleMouseRelease(MCPlatformWindowRef p_window, uint32_t p_button, bool p_was_menu)
{
	if (((MCScreenDC *)MCscreen) -> isbackdrop(p_window))
	{
		((MCScreenDC *)MCscreen) -> mousereleaseinbackdrop(p_button);
		return;
	}
	
	MCStack *t_stack;
	t_stack = MCdispatcher -> findstackd(p_window);
	if (t_stack == nil)
		return;
	
	MCObject *t_menu;
	t_menu = MCdispatcher -> getmenu();
	
	if (MCInputGetMouseStack() == t_stack || t_menu != nil)
	{
		tripleclick = False;
		
		MCInputRemoveButtons(1 << p_button);
		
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
		// shows another one in its window: as in MCPlatformHandleMouseUp)
		if (MCInputGetClickStack() == nil)
			MCInputSetClickStack(MCInputGetMouseStack());
		
		MCObject *t_target;
		t_target = t_menu != nil ? t_menu : MCInputGetClickStack();
		
        // MW-2014-06-11: [[ Bug 12339 ]] Only send a mouseRelease message if this wasn't the result of a popup menu.
        if (!p_was_menu)
            t_target -> mup(p_button + 1, true);
        else
        {
            bool old_lock = MClockmessages;
            MClockmessages = true;
            t_target -> mup(p_button + 1, true);
            MClockmessages = old_lock;
        }
        
        //MCLog("MouseRelease(%p, %d)", t_target, p_button);
	}
}

void MCPlatformHandleMouseScroll(MCPlatformWindowRef p_window, int p_dx, int p_dy)
{
	MCStack *t_stack;
	t_stack = MCdispatcher -> findstackd(p_window);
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
		if (MCInputGetMouseStack() != t_stack)
			return;
		
		MCObject *mfocused;
		mfocused = MCInputGetMouseStack()->getcard()->getmfocused();
		if (mfocused == NULL)
			mfocused = MCInputGetMouseStack() -> getcard();
		if (mfocused == NULL)
			mfocused = MCInputGetMouseStack();
		
		mfocused -> kdown(kMCEmptyString, t_key);
	}
}

//////////

static MCPlatformDragOperation dragaction_to_dragoperation(MCDragAction p_action)
{
	switch(p_action)
	{
		case DRAG_ACTION_NONE:
			return kMCPlatformDragOperationNone;
		case DRAG_ACTION_MOVE:
			return kMCPlatformDragOperationMove;
		case DRAG_ACTION_COPY:
			return kMCPlatformDragOperationCopy;
		case DRAG_ACTION_LINK:
			return kMCPlatformDragOperationLink;
	}
	
	assert(false);
	
	return kMCPlatformDragOperationNone;
}

void MCPlatformHandleDragEnter(MCPlatformWindowRef p_window, MCRawClipboard* p_dragboard, MCPlatformDragOperation& r_operation)
{
    // On some platforms (Mac and iOS), the drag board used for drag-and-drop
    // operations may not be the main drag board. If a non-NULL clipboard was
    // supplied for this operation, tell the engine drag board to re-bind to it.
    if (p_dragboard != NULL)
        MCClipboard::GetSystemDragboard()->Rebind(p_dragboard);
	
    MCdispatcher->wmdragenter(p_window);
    
	r_operation = dragaction_to_dragoperation(MCDragDropGetAction());
}

void MCPlatformHandleDragMove(MCPlatformWindowRef p_window, MCPoint p_location, MCPlatformDragOperation& r_operation)
{
	MCdispatcher -> wmdragmove(p_window, p_location . x, p_location . y);
	
	r_operation = dragaction_to_dragoperation(MCDragDropGetAction());
}

void MCPlatformHandleDragLeave(MCPlatformWindowRef p_window)
{
    // On some platforms (Mac and iOS), the drag board used for drag-and-drop
    // operations may not be the main drag board. Reset the drag board back to
    // the main one after the drag has left.
    MCAutoRefcounted<MCRawClipboard> t_dragboard(MCRawClipboard::CreateSystemDragboard());
    MCClipboard::GetSystemDragboard()->Rebind(t_dragboard);
    
    MCdispatcher -> wmdragleave(p_window);
}

void MCPlatformHandleDragDrop(MCPlatformWindowRef p_window, bool& r_accepted)
{
	MCdispatcher -> wmdragdrop(p_window);
	
    // On some platforms (Mac and iOS), the drag board used for drag-and-drop
    // operations may not be the main drag board. Reset the drag board back to
    // the main one after the drag has left.
    MCAutoRefcounted<MCRawClipboard> t_dragboard(MCRawClipboard::CreateSystemDragboard());
    MCClipboard::GetSystemDragboard()->Rebind(t_dragboard);
    
	// PLATFORM-TODO: Should we do more than this? i.e. Should the dragDrop
	//   message be able to signal refusal?
	r_accepted = true;
}

#endif // FEATURE_PLATFORM_WINDOW

////////////////////////////////////////////////////////////////////////////////

#if defined(FEATURE_PLATFORM_PLAYER)

static MCPlayer *find_player(MCPlatformPlayerRef p_player)
{
	for(MCPlayerHandle t_player(MCPlayer::getplayers()); t_player.IsValid(); t_player = t_player -> getnextplayer())
	{
		if (t_player -> getplatformplayer() == p_player)
            return t_player;
    }
    
    return nil;
}

void MCPlatformHandlePlayerFrameChanged(MCPlatformPlayerRef p_player)
{
    MCPlayer *t_player;
    t_player = find_player(p_player);
    if (t_player == nil)
        return;
    
    t_player -> layer_redrawall();
    MCPlatformBreakWait();
}

void MCPlatformHandlePlayerMarkerChanged(MCPlatformPlayerRef p_player, MCPlatformPlayerDuration p_time)
{
    MCPlayer *t_player;
    t_player = find_player(p_player);
    if (t_player == nil)
        return;
    
    t_player -> markerchanged(p_time);
}

void MCPlatformHandlePlayerCurrentTimeChanged(MCPlatformPlayerRef p_player)
{
    MCPlayer *t_player;
    t_player = find_player(p_player);
    if (t_player == nil)
        return;

    t_player -> currenttimechanged();
}

void MCPlatformHandlePlayerFinished(MCPlatformPlayerRef p_player)
{
    MCPlayer *t_player;
    t_player = find_player(p_player);
    if (t_player == nil)
        return;
		
	// PM-2016-01-18: [[ Bug 16737 ]] Make sure controller is updated and playstopped msg is sent immediately
    MCPlatformBreakWait();
	
    t_player -> layer_redrawall();
    t_player -> moviefinished();
}

void MCPlatformHandlePlayerBufferUpdated(MCPlatformPlayerRef p_player)
{
    MCPlayer *t_player;
    t_player = find_player(p_player);
    if (t_player == nil)
        return;
    
    // Make sure download progress is updated 
    MCPlatformBreakWait();
    t_player -> redrawcontroller();
    // PM-2014-11-20: [[ Bug 14035 ]] Make sure movie frames are shown
    t_player -> layer_redrawall();
}

#endif // FEATURE_PLATFORM_PLAYER

////////////////////////////////////////////////////////////////////////////////

#if defined(FEATURE_PLATFORM_AUDIO)

void MCPlatformHandleSoundFinished(MCPlatformSoundRef p_sound)
{
    MCAudioClip *t_clip = MCAudioClip::getplaying();
    if (t_clip != nil)
    {
        MCscreen -> addtimer(t_clip, MCM_internal, 0);
        // PM-2014-12-09: [[ Bug 14176 ]] Release and nullify the sound once it is done
        t_clip->stop(True);
        // PM-2014-12-22: [[ Bug 14269 ]] It plays no more, to prevent looping when play audioclip is followed by wait until the sound is done
        MCAudioClip::setplaying(nil);
    }
}

#endif

////////////////////////////////////////////////////////////////////////////////
