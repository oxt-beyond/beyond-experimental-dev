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
   Seth Morrow (2026), Tom Perry (2026) and docmeth02 (2026); its Git
   history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"


#include "dispatch.h"
#include "stack.h"
#include "tooltip.h"
#include "card.h"
#include "group.h"
#include "field.h"
#include "button.h"
#include "image.h"
#include "aclip.h"
#include "vclip.h"
#include "oxterror.h"
#include "scriptcontexts.h"
#include "hc.h"
#include "util.h"
#include "param.h"
#include "statemnt.h"
#include "funcs.h"
#include "magnify.h"
#include "sellst.h"
#include "undolst.h"
#include "styledtext.h"
#include "external.h"
#include "osspec.h"
#include "flst.h"
#include "systemfonts.h"
#include "globals.h"
#include "scriptresult.h"
#include "currentstacks.h"
#include "lockmessages.h"
#include "engine-settings.h"
#include "startup.h"
#include "inputstate.h"
#include "menukeys.h"
#include "menustate.h"
#include "clipboard.h"
#include "templateobjects.h"
#include "dragdrop.h"
#include "cursors.h"
#include "messagepath.h"
#include "callstack.h"
#include "license.h"
#include "mode.h"
#include "redraw.h"
#include "printer.h"
#include "font.h"
#include "stacksecurity.h"
#include "scriptpt.h"
#include "widget-events.h"
#include "parentscript.h"

#include "exec.h"
#include "files-settings.h"
#include "interface-settings.h"
#include "exec-interface.h"
#include "graphics_util.h"


#define UNLICENSED_TIME 6.0
#ifdef _DEBUG_MALLOC_INC
#define LICENSED_TIME 1.0
#else
#define LICENSED_TIME 3.0
#endif


////////////////////////////////////////////////////////////////////////////////

void OXTDispatcherOpen(void)
{
	OXTDispatcherReplace(new (nothrow) OXTDispatch);
}

void OXTDispatcherClose(void)
{
	// MW-2012-02-14: [[ FontRefs ]] Close the dispatcher before deleting it.
	OXTdispatcher -> close();
	OXTdispatcher -> deletecontents();
}

////////////////////////////////////////////////////////////////////////////////

OXTDispatch::OXTDispatch()
{
	license = NULL;
	stacks = NULL;
	fonts = NULL;
	setname_cstring("dispatch");
	handling = False;
	panels = NULL;
	startdir = NULL;
	enginedir = NULL;
	flags = 0;

	m_drag_end_sent = false;
    
    m_showing_mnemonic_underline = false;

	m_mainstacks_changed = false;

	m_externals = nil;

    m_transient_stacks = nil;
    
    // AL-2015-02-10: [[ Standalone Inclusions ]] Add resource mapping array to OXTDispatch. This stores
    //  any universal name / relative path pairs included in a standalone executable for locating included
    //  resources.
    /* UNCHECKED */ OXTArrayCreateMutable(m_library_mapping);
}

OXTDispatch::~OXTDispatch()
{	
	deletecontents();
}

void OXTDispatch::deletecontents(void)
{
	delete license;
	license = NULL;
	while (stacks != NULL)
	{
		OXTStack *sptr = stacks->prev()->remove(stacks);
		delete sptr;
	}
	while (imagecache != NULL)
	{
		OXTImage *iptr = imagecache->remove(imagecache);
		delete iptr;
	}
	delete fonts;
	fonts = nil;
	
	OXTMemoryDeleteArray(startdir); /* Allocated by OXTStringConvertToCString() */
	startdir = nil;
	OXTMemoryDeleteArray(enginedir); /* Allocated by OXTStringConvertToCString() */
	enginedir = nil;
	
	delete m_externals;
	m_externals = nil;
    // AL-2015-02-10: [[ Standalone Inclusions ]] Delete library mapping
    OXTValueRelease(m_library_mapping);
    m_library_mapping = nil;
}

bool OXTDispatch::visit_self(OXTObjectVisitor* p_visitor)
{
    return p_visitor -> OnObject(this);
}

// bogus "cut" call actually checks license
Boolean OXTDispatch::cut(Boolean home)
{
	if (home)
		return True;
	return !OXTStartupHasUI() || (flags & F_WAS_LICENSED) != 0;
}

Exec_stat OXTDispatch::handle(Handler_type htype, OXTNameRef mess, OXTParameter *params, OXTObject *pass_from)
{
	Exec_stat stat = ES_NOT_HANDLED;

	if (OXTHandlersAreTooDeep((char *)&stat))
	{
		OXTeerror->add(EE_RECURSION_LIMIT, 0, 0);
		OXTErrorsSetObject(OXTObjectHandle(stacks));
		return ES_ERROR;
	}

	// MW-2011-06-30: Move handling of library stacks from OXTStack::handle.
	stat = OXTMessagePathHandleInBack(htype, mess, params);
	if (stat != ES_NOT_HANDLED && stat != ES_PASS)
		return stat;

	bool t_has_passed;
	t_has_passed = stat == ES_PASS;

	if ((stat == ES_NOT_HANDLED || stat == ES_PASS) && m_externals != nil)
	{
        // TODO[19681]: This can be removed when all engine messages are sent with
        // target.
        bool t_target_was_valid = OXTMessagePathGetTarget().IsValid();
    
		Exec_stat oldstat = stat;
		stat = m_externals -> Handle(this, htype, mess, params);

		// MW-2011-08-22: [[ Bug 9686 ]] Make sure we exit as soon as the
		//   message is handled.
		if (stat != ES_NOT_HANDLED && stat != ES_PASS)
			return stat;

		if (oldstat == ES_PASS && stat == ES_NOT_HANDLED)
			stat = ES_PASS;
        
        if (stat == ES_PASS || stat == ES_NOT_HANDLED)
        {
            if (t_target_was_valid && !OXTMessagePathGetTarget().IsValid())
            {
                stat = ES_NORMAL;
                t_has_passed = false;
            }
        }
	}

//#ifdef _MOBILE
//	if (stat == ES_NOT_HANDLED || stat == ES_PASS)
//	{
//		stat = OXTHandlePlatformMessage(htype, OXTNameGetOldString(mess), params);
//
//		// MW-2011-08-22: [[ Bug 9686 ]] Make sure we exit as soon as the
//		//   message is handled.
//		if (stat != ES_NOT_HANDLED && stat != ES_PASS)
//			return stat;
//	}
//#endif

    if ((stat == ES_NOT_HANDLED || stat == ES_PASS))
    {
        // TODO[19681]: This can be removed when all engine messages are sent with
        // target.
        bool t_target_was_valid = OXTMessagePathGetTarget().IsValid();
        
        extern Exec_stat OXTEngineHandleLibraryMessage(OXTNameRef name, OXTParameter *params);
        stat = OXTEngineHandleLibraryMessage(mess, params);
        
        if (stat == ES_PASS || stat == ES_NOT_HANDLED)
        {
            if (t_target_was_valid && !OXTMessagePathGetTarget().IsValid())
            {
                stat = ES_NORMAL;
                t_has_passed = false;
            }
        }
    }
    
	if (OXTMessageWatcher::IsTold() && stat != ES_PASS && OXTMessagePathGetTarget())
		OXTMessagePathGetTarget() -> sendmessage(htype, mess, False);
		
	if (t_has_passed)
		return ES_PASS;

	return stat;
}

void OXTDispatch::destroystack(OXTStack *sptr, Boolean needremove)
{
    /* Make sure no messages are sent when destroying the given stack as this
     * destruction method is only ever used for stacks which are not-yet-alive
     * (e.g. failed to deserialize) or in restricted contexts (e.g. licensing
     * dialog on startup). */
    OXTMessagesLocked t_locked;
    
	if (needremove)
    {
        OXTStack *t_substacks = sptr -> getsubstacks();
        while(t_substacks != nullptr)
        {
            /* The OXTStack::dodel() method removes the stack from its mainstack 
             * so we must explicitly delete it explicitly. Note that there is
             * no need to scheduledelete() in this case as destroystack() is
             * only called when it is known that no script is running from the
             * stack. */
            t_substacks -> dodel();
            OXTAssert(sptr -> getsubstacks() != t_substacks);
            delete t_substacks;
            
            /* Refetch the substacks list - the substack we just processed will
             * have been removed from it. */
            t_substacks = sptr -> getsubstacks();
        }
        
        /* Release any references to the mainstack */
        sptr -> dodel();
    }
	if (OXTAudioClip::getplaying() != nil && OXTAudioClip::getmessagestack() == sptr)
		OXTAudioClip::setmessagestack(nil);
    
    /* Delete the stack explicitly. Note that there is no need to use
     * scheduledelete here as destroystack() is only called when it is known
     * that no script is running from the stack. */
	delete sptr;
}

void OXTDispatch::clearstacks(void)
{
	// Delete all stacks from the dispatcher's internal linked list.
	// This mirrors the logic in ~OXTDispatch but leaves the dispatcher alive.
	OXTMessagesLocked t_locked;

	while (stacks != NULL)
	{
		OXTStack *sptr = stacks->prev()->remove(stacks);
		delete sptr;
	}

	// Also clear the image cache list
	while (imagecache != NULL)
	{
		OXTImage *iptr = imagecache->remove(imagecache);
		delete iptr;
	}

	// Reset startdir/enginedir as startup() will re-set them
	OXTMemoryDeleteArray(startdir);
	startdir = nil;
	OXTMemoryDeleteArray(enginedir);
	enginedir = nil;
}

#ifdef FEATURE_RELAUNCH_SUPPORT
extern bool relaunch_startup(OXTStringRef p_id);
#endif

void send_relaunch(void)
{
#ifdef FEATURE_RELAUNCH_SUPPORT
	bool t_do_relaunch;
	t_do_relaunch = false;
	OXTAutoStringRef t_id;

	t_do_relaunch = OXTModeHandleRelaunch(&t_id);

	if (t_do_relaunch)
		if (relaunch_startup(*t_id))
			exit(0);
#endif
}

void send_startup_message(bool p_do_relaunch = true)
{
	if (p_do_relaunch)
		send_relaunch();

	OXTDefaultStackGet() -> setextendedstate(true, ECS_DURING_STARTUP);

	Exec_stat t_stat;
	t_stat = OXTDefaultStackGet() -> getcard() -> message(OXTM_start_up);

	OXTDefaultStackGet() -> setextendedstate(false, ECS_DURING_STARTUP);

	// With no UI (-ui) a script error in startup has already been written to
	// stderr by OXTObject::message and there is nobody to show a dialog to.
	// Carrying on to open the stack runs the rest of the scripts on a
	// half-initialised state, which HyperXTalk saw crash in sptr->open() on
	// Linux, so quit instead. The exit status is 1 so that a shell script or a
	// CI harness cannot see success after its startup handler failed; a script
	// that already quit keeps the status it chose.
	if (t_stat == ES_ERROR && !OXTStartupHasUI() && !OXTEngineIsQuitting())
	{
		OXTEngineSetExitStatus(1);
		OXTEngineQuit();
	}
}

void OXTDispatch::wclose(Window w)
{
	OXTStack *target = findstackd(w);
	if (target != NULL && !target -> getextendedstate(ECS_DISABLED_FOR_MODAL))
	{
		Exec_stat stat = target->getcurcard()->message(OXTM_close_stack_request);
		// (A handler may have deleted the stack)
		if ((stat == ES_NOT_HANDLED || stat == ES_PASS) && !target->isdeleted())
		{
			OXTObjectKeeper t_keeper(target);
			target->kunfocus();
			target->close();
			target->checkdestroy();
		}
	}
}

void OXTDispatch::wkfocus(Window w)
{
	OXTStack *target = findstackd(w);
	if (target != NULL)
		target->kfocus();
}

void OXTDispatch::wkunfocus(Window w)
{
	OXTStack *target = findstackd(w);
	if (target != NULL)
		target->kunfocus();
}

Boolean OXTDispatch::wkdown(Window w, OXTStringRef p_string, KeySym key)
{
    // Trigger a redraw as mnemonic underlines will need to be drawn
    if ((OXTInputGetModifiers() & MS_ALT) && !m_showing_mnemonic_underline)
    {
        m_showing_mnemonic_underline = true;
        OXTRedrawDirtyScreen();
    }
    
    // (A handler of what is sent to the object of an open menu may close that and delete the
    // object, here and below)
    OXTObject *t_menu = getmenu();
    OXTObjectKeeper t_keeper(t_menu);
    if (t_menu != nil)
		return t_menu->kdown(p_string, key);
    
	OXTStack *target = findstackd(w);
	if (target == NULL || !target->kdown(p_string, key))
	{
		if (OXTInputGetModifiers() & MS_MOD1)
		{
            OXTButton *bptr = OXTMenuLettersFind(key);
			if (bptr != NULL)
			{
				t_keeper.keep(bptr);
				bptr->activate(True, key);
				return True;
			}
		}
	}
	else
		if (target != NULL)
			return True;
	return False;
}

void OXTDispatch::wkup(Window w, OXTStringRef p_string, KeySym key)
{
    // Trigger a redraw as mnemonic underlines will need to be cleared
    if (!(OXTInputGetModifiers() & MS_ALT) && m_showing_mnemonic_underline)
    {
        m_showing_mnemonic_underline = false;
        OXTRedrawDirtyScreen();
    }
    
    OXTObject *t_menu = getmenu();
    OXTObjectKeeper t_keeper(t_menu);
    if (t_menu != nil)
		t_menu->kup(p_string, key);
	else
	{
        OXTStack *target = findstackd(w);
		if (target != NULL)
			target->kup(p_string, key);
	}
}

void OXTDispatch::wmfocus_stack(OXTStack *target, int2 x, int2 y)
{
	// IM-2013-09-23: [[ FullscreenMode ]] transform view -> stack coordinates
	OXTPoint t_stackloc;
	t_stackloc = OXTPointMake(x, y);

	// IM-2014-02-12: [[ StackScale ]] mfocus will translate target stack to menu stack coords
	//   so in both cases we pass target stack coords.
	// IM-2014-02-14: [[ StackScale ]] Don't try to convert if target is null
	if (target != nil)
		t_stackloc = target->windowtostackloc(t_stackloc);

	OXTObject *t_menu = getmenu();
	OXTObjectKeeper t_keeper(t_menu);
	if (t_menu != nil)
		t_menu->mfocus(t_stackloc.x, t_stackloc.y);
	else if (target != NULL)
		target->mfocus(t_stackloc.x, t_stackloc.y);
}

void OXTDispatch::wmfocus(Window w, int2 x, int2 y)
{
	OXTStack *target = findstackd(w);
	wmfocus_stack(target, x, y);
}

void OXTDispatch::wmunfocus(Window w)
{
	OXTStack *target = findstackd(w);
	if (target != NULL)
		target->munfocus();
}

void OXTDispatch::wmdrag(Window w)
{
    // Don't re-enter the drag-and-drop modal loop
	if (OXTDragDropIsSource())
		return;

	OXTStack *target = findstackd(w);

	if (target != NULL)
		target->mdrag();

	// Did an object indicate that it is draggable (by setting itself as the
    // drag object) and by putting some data on the drag board?
	const OXTObjectHandle& t_candidate = OXTDragDropGetCandidate();
	if (!OXTClipboard::GetSystemDragboard()->IsEmpty() && t_candidate)
	{
		OXTDragDropSetIsSource(true);
		m_drag_end_sent = false;

		// Search for the appropriate image object using the standard method - note
		// here we search relative to the target of the dragStart message.
		OXTObjectHandle t_image_object;
		const OXTDragDropOptions& t_options = OXTDragDropGetOptions();
		if (t_options . image_id != 0)
			t_image_object = t_candidate -> resolveimageid(t_options . image_id);
		
		OXTDragDropSetSource(t_candidate);

		// PLATFORM-TODO: This is needed at the moment to make sure that we don't
		//   get the selection 'going away' when we start dragging. At the moment
		//   MouseRelease is mapped to mup without messages, which isn't quite
		//   correct from the point of view of the field.
		if (t_candidate->gettype() > CT_CARD)
		{
			/* FIXME This is horrible */
			if (t_candidate->gettype() != CT_WIDGET)
			{
				OXTKeptControl(t_candidate.GetAs<OXTControl>())->munfocus();
			}
			else
			{
				OXTWidgetGetEventManager()->event_munfocus(t_candidate.GetAs<OXTWidget>());
			}

			// (A handler of mouseRelease may delete it. What it had to drag still is)
			if (t_candidate)
				t_candidate->getcard()->ungrab();
		}
		if (t_candidate)
		{
			t_candidate->getstack()->resetcursor(True);
			t_candidate -> getstack() -> munfocus();
		}
		
        // Ensure all of the data placed onto the drag board has been passed to
        // the OS' drag board.
        OXTClipboard::GetSystemDragboard()->PushUpdates();
        
        // OXT-Beyond: this drag is over nothing yet. What another program
        // dropped something on last was still here, and dodrop() took it for
        // where this one ended when that was in another program too: the
        // source got no dragEnd.
        OXTDragDropSetDestination(nil);

        // Begin the drag-drop modal loop. (Not without the window that it comes from: a
        // handler of mouseRelease may close it)
		OXTImage *t_image = t_image_object . IsValid() ? t_image_object . GetAs<OXTImage>() : NULL;
		if (findstackd(w) != NULL)
			OXTDragDropSetAction(OXTscreen -> dodragdrop(w, t_options . allowed_actions, t_image, t_image != NULL ? &t_options . image_offset : NULL));
		else
			OXTDragDropSetAction(DRAG_ACTION_NONE);

        // Perform the drop operation.
		dodrop(true);
        
        // Clear the drag board as its contents are no longer required. A manual
        // push is required as the drag board doesn't update automatically.
        OXTClipboard::GetSystemDragboard()->Clear();
        OXTClipboard::GetSystemDragboard()->PushUpdates();

		OXTDragDropEnd();
		OXTDragDropSetIsSource(false);
	}
	else
	{
        // Ensure that anything that got added to the drag board has been
        // removed (this might happen, for example, if a script encountered
        // an error after placing some of the drag data).
        OXTClipboard::GetSystemDragboard()->Clear();
		OXTDragDropEnd();
		OXTDragDropSetIsSource(false);
	}
}

void OXTDispatch::wmdown_stack(OXTStack *target, uint2 which)
{
	OXTObject *t_menu = getmenu();
	OXTObjectKeeper t_keeper(t_menu);
	if (t_menu != nil)
		t_menu -> mdown(which);
	else
	{
		if (!OXTDragDropIsSource())
		{
            // We are not currently a source for a drag-and-drop operation so
            // reset all drag settings in case this is the start of one.
			OXTDragDropPrepare();
            OXTClipboard::GetSystemDragboard()->Clear();
		}
		
		if (target != NULL)
			target->mdown(which);
	}
}

void OXTDispatch::wmdown(Window w, uint2 which)
{
	OXTStack *target = findstackd(w);
	wmdown_stack(target, which);
}

void OXTDispatch::wmup_stack(OXTStack *target, uint2 which)
{
	OXTObject *t_menu = getmenu();
	OXTObjectKeeper t_keeper(t_menu);
	if (t_menu != nil)
		t_menu->mup(which, false);
	else
	{
		if (target != NULL)
			target->mup(which, false);
	}
}

void OXTDispatch::wmup(Window w, uint2 which)
{
	OXTStack *target = findstackd(w);
	wmup_stack(target, which);
}

void OXTDispatch::wdoubledown(Window w, uint2 which)
{
	OXTObject *t_menu = getmenu();
	OXTObjectKeeper t_keeper(t_menu);
	if (t_menu != nil)
		t_menu->doubledown(which);
	else
	{
		OXTStack *target = findstackd(w);
		if (target != NULL)
			target->doubledown(which);
	}
}

void OXTDispatch::wdoubleup(Window w, uint2 which)
{
	OXTObject *t_menu = getmenu();
	OXTObjectKeeper t_keeper(t_menu);
	if (t_menu != nil)
		t_menu->doubleup(which);
	else
	{
		OXTStack *target = findstackd(w);
		if (target != NULL)
			target->doubleup(which);
	}
}

void OXTDispatch::kfocusset(Window w)
{
	OXTStack *target = findstackd(w);
	if (target != NULL)
		target->kfocusset(NULL);
}

void OXTDispatch::wmdragenter(Window w)
{
    // Find the stack that is being dragged over
    OXTStack *target = findstackd(w);
	
    // LiveCode is now the drop target for this drag-and-drop operation
	OXTDragDropSetIsTarget(true);

    // Update the contents of the drag board
    OXTClipboard::GetSystemDragboard()->PullUpdates();

    // Change the mouse focus to the stack that has had the drag enter it
	if (OXTInputGetMouseStack() != nil && OXTInputGetMouseStack() != target)
		OXTInputGetMouseStack() -> munfocus();

	OXTInputSetMouseStack(target);
}

OXTDragAction OXTDispatch::wmdragmove(Window w, int2 x, int2 y)
{
	// We must also issue a new focus event if the modifierstate
	// changes.
	static uint4 s_old_modifiers = 0;

	OXTStack *target = findstackd(w);
    if (target == nil)
        return DRAG_ACTION_NONE;
	
	// IM-2013-10-08: [[ FullscreenMode ]] Translate mouse location to stack coords
	OXTPoint t_mouseloc;
	t_mouseloc = target->windowtostackloc(OXTPointMake(x, y));
	
	if (OXTInputGetMouseX() != t_mouseloc.x || OXTInputGetMouseY() != t_mouseloc.y || OXTInputGetModifiers() != s_old_modifiers)
	{
		OXTInputSetMouseLoc(t_mouseloc.x, t_mouseloc.y);
		s_old_modifiers = OXTInputGetModifiers();
		target -> mfocus(t_mouseloc.x, t_mouseloc.y);
	}
	return OXTDragDropGetAction();
}

void OXTDispatch::wmdragleave(Window w)
{
    // No stacks have mouse focus now
    OXTStack *target = findstackd(w);
	if (target != nullptr && OXTInputGetMouseStack() == target)
	{
		target -> munfocus();
		OXTInputSetMouseStack(nil);
	}
    
    // We are no longer the drop target and no longer care about the drag data.
    //
    // OXT-Beyond: what is dragged stays with the program that drags it. When it
    // was another one, it lost its data here, and dropped nothing after that.
    if (OXTDragDropIsSource())
        OXTClipboard::GetSystemDragboard()->PushUpdates();
    OXTClipboard::GetSystemDragboard()->ReleaseData();
	OXTDragDropSetIsTarget(false);
}

OXTDragAction OXTDispatch::wmdragdrop(Window w)
{
	// MW-2011-02-08: Make sure we store the drag action that is in effect now
	//   otherwise it can change as a result of message sends which is bad :o)
	uint32_t t_drag_action;
	t_drag_action = OXTDragDropGetAction();
	
    // If a drag action was selected, do it.
	if (t_drag_action != DRAG_ACTION_NONE)
		dodrop(false);

    // The drag operation has ended. Remove the drag board contents.
    OXTInputSetMouseStack(findstackd(w));
    OXTClipboard::GetSystemDragboard()->Clear();
	OXTDragDropSetIsTarget(false);

	return t_drag_action;
}

void OXTDispatch::wreshape(Window p_window, const OXTRectangle *p_rect)
{
	OXTStack *t_stack;
	t_stack = findstackd(p_window);
	if (t_stack == nil)
		return;
	
	if (p_rect != nil)
		t_stack -> view_configure_with_rect(true, *p_rect);
	else
		t_stack -> view_configure(true);
	
	// The wreshape() invocation occurs as a direct result of a system resize window
	// request. These can occur whilst nested inside a system modal loop thus the normal
	// force unlock which occurs at the root loop does not happen. Therefore we
	// do that here to ensure that a 'lock screen' inside a resizeStack does not cause
	// subsequent resize requests (in the same user resizing action) to not have an
	// effect.
	OXTRedrawForceUnlockScreen();

	// Now make sure we force an update screen.
	OXTRedrawUpdateScreen();
}

void OXTDispatch::enter(Window w)
{
	OXTStack *target = findstackd(w);
	if (target != NULL)
		target->enter();
}

void OXTDispatch::redraw(Window w, OXTRegionRef p_dirty_region)
{
	OXTStack *target = findstackd(w);
	if (target == NULL)
		return;

	target -> updatewindow(p_dirty_region);
}

void OXTDispatch::timer(OXTNameRef p_message, OXTParameter *p_parameters)
{
	if (OXTNameIsEqualToCaseless(p_message, OXTM_internal))
	{
		OXTStackSecurityExecutionTimeout();
	}
	else
		OXTObject::timer(p_message, p_parameters);
}

///////////////////////////////////////////////////////////////////////////////

bool OXTDispatch::loadexternal(OXTStringRef p_external)
{
	OXTStringRef t_filename;
#if defined(TARGET_SUBPLATFORM_ANDROID)
	extern bool revandroid_loadExternalLibrary(OXTStringRef p_external, OXTStringRef &r_filename);
	// MW-2013-08-07: [[ ExternalsApiV5 ]] Make sure we only use the leaf name
	//   of the external when loading.
    uindex_t t_slash_index;
    uindex_t t_ext_length = OXTStringGetLength(p_external);
    OXTStringRef t_external_leaf;
    
	if (OXTStringLastIndexOfChar(p_external, '/', t_ext_length, kOXTStringOptionCompareExact, t_slash_index))
    {
		if (!OXTStringCopySubstring(p_external, OXTRangeMakeMinMax(t_slash_index + 1, t_ext_length), t_external_leaf))
            return false;
    }
    else
        t_external_leaf = OXTValueRetain(p_external);

	if (!revandroid_loadExternalLibrary(t_external_leaf, t_filename))
    {
        OXTValueRelease(t_external_leaf);
		return false;
    }

	// Don't try and load any drivers as externals.
	if (OXTStringBeginsWithCString(t_external_leaf, (const char_t *)"db", kOXTStringOptionCompareExact))
	{
        OXTValueRelease(t_external_leaf);
		OXTValueRelease(t_filename);
		return true;
	}
    
    OXTValueRelease(t_external_leaf);
#else
    // AL-2015-02-10: [[ SB Inclusions ]] New module loading utility deals with path resolution
    t_filename = OXTValueRetain(p_external);
#endif
	
	if (m_externals == nil)
		m_externals = new (nothrow) OXTExternalHandlerList;
	
	bool t_loaded;
	t_loaded = m_externals -> Load(t_filename);
	OXTValueRelease(t_filename);
	
	if (m_externals -> IsEmpty())
	{
		delete m_externals;
		m_externals = nil;
}

	return t_loaded;
}

///////////////////////////////////////////////////////////////////////////////

// Something was dropped on a field, and that is done with: the field shows the pointer it
// always does. (A handler may have deleted the field meanwhile)
static void finish_drop_on_field(void)
{
	const OXTFieldHandle& t_field = OXTDragDropGetDropField();
	if (!t_field)
		return;

	t_field -> setstate(False, CS_DRAG_TEXT);
	t_field -> computedrag();
	t_field -> getstack() -> resetcursor(True);
}

void OXTDispatch::dodrop(bool p_source)
{
	const OXTObjectHandle& t_source = OXTDragDropGetSource();
	const OXTObjectHandle& t_destination = OXTDragDropGetDestination();

	if (!m_drag_end_sent && t_source && (!t_destination || OXTDragDropGetAction() == DRAG_ACTION_NONE))
	{
		// We are only the source
		m_drag_end_sent = true;
        
        t_source -> message(OXTM_drag_end);

		// OK-2008-10-21 : [[Bug 7316]] - Cursor in script editor follows mouse after dragging to non-LiveCode target.
		// I have no idea why this apparently only happens in the script editor, but this seems to fix it and doesn't seem too risky :)
		// MW-2008-10-28: [[ Bug 7316 ]] - This happens because the script editor is doing stuff with drag messages
		//   causing the default engine behaviour to be overriden. In this case, some things have to happen to the field
		//   when the drag is over. Note that we have to check that the source was a field in this case since we don't
		//   need to do anything if it is not!
		// IM-2014-02-28: [[ Bug 11715 ]] dragsource may have changed or unset after sending message so check for valid ptr
		if (t_source && t_source -> gettype() == CT_FIELD)
		{
			OXTField *t_field = t_source.GetAs<OXTField>();
			t_field -> setstate(False, CS_DRAG_TEXT);
			t_field -> computedrag();
			t_field -> getstack() -> resetcursor(True);
		}

		return;
	}
	
	if (p_source)
		return;

	// The field it is dropped on, if it is one, and where in its text
	const OXTFieldHandle& t_drop_field = OXTDragDropGetDropField();
	OXTDragDropSetDropField(nil, 0);

	findex_t t_start_index, t_end_index;
	t_start_index = t_end_index = 0;
	if (t_destination && t_destination -> gettype() == CT_FIELD)
	{
		OXTField *t_field = t_destination.GetAs<OXTField>();
		if (t_field -> getstate(CS_DRAG_TEXT))
			t_field -> locmark(False, False, False, False, True, t_start_index, t_end_index);
		OXTDragDropSetDropField(t_field, t_start_index);
	}

	// If source is a field and the engine handled the start of the drag operation
	bool t_auto_source;
	t_auto_source = t_source && t_source -> gettype() == CT_FIELD && t_source -> getstate(CS_SOURCE_TEXT);

	// If dest is a field and the engine handled the accepting of the operation
	bool t_auto_dest;
	t_auto_dest = t_destination && t_destination -> gettype() == CT_FIELD && t_destination -> getstate(CS_DRAG_TEXT);

    // Is the engine handling this drag internally AND the same field is both
    // the source and destination for the drag?
	if (t_auto_source && t_auto_dest && t_source == t_destination)
	{
		// Source and target are the same field
		OXTField *t_field = t_source.GetAs<OXTField>();

		findex_t t_from_start_index, t_from_end_index;
		t_field -> selectedmark(False, t_from_start_index, t_from_end_index, False);

		// We are dropping in the target selection - so just send the messages and do nothing
		if (t_start_index >= t_from_start_index && t_start_index < t_from_end_index)
		{
			t_field -> message(OXTM_drag_drop);
			if (t_source)
				t_source -> message(OXTM_drag_end);
			finish_drop_on_field();
			return;
		}

        // Give the script the opportunity to intercept the drop (and to delete
        // the field)
		if (t_field -> message(OXTM_drag_drop) != ES_NORMAL && t_drop_field)
		{
			// MW-2012-02-16: [[ Bug ]] Bracket any actions that result in
			//   textChanged message by a lock screen pair.
			OXTRedrawLockScreen();

			if (OXTDragDropGetAction() == DRAG_ACTION_MOVE)
			{
				// (a script can have emptied the dragData. Then the text stays
				// where it is)
				OXTParagraph *t_paragraphs;
				t_paragraphs = OXTClipboard::GetSystemDragboard()->CopyAsParagraphs(t_drop_field);
				if (t_paragraphs != nil)
				{
					t_drop_field -> movetext(t_paragraphs, t_start_index);
					Ustruct *us = t_drop_field ? OXTUndoGetState(t_drop_field) : nil;
					if (us != nil && us->type == UT_MOVE_TEXT)
						t_drop_field->seltext(us -> ud.text.index, us -> ud.text.index + us->ud.text.newchars, False, True);
				}
			}
			else
			{
				t_drop_field -> seltext(t_start_index, t_start_index, True);

				if (t_drop_field)
					t_drop_field -> pastetext(OXTClipboard::GetSystemDragboard()->CopyAsParagraphs(t_drop_field), true);

				Ustruct *us = t_drop_field ? OXTUndoGetState(t_drop_field) : nil;
				if (us != nil && us->type == UT_TYPE_TEXT)
					t_drop_field->seltext(t_start_index, t_start_index + us->ud.text.newchars, False, True);
			}

			// MW-2012-02-16: [[ Bug ]] Bracket any actions that result in
			//   textChanged message by a lock screen pair.
			OXTRedrawUnlockScreen();
			
			// MW-2012-02-08: [[ TextChanged ]] Invoke textChanged as this method
			//   was called as a result of a user action (result of drop in field).
			if (OXTField *t_active_field = OXTField::getactive())
				t_active_field -> textchanged();
		}

		finish_drop_on_field();

		return;
	}

	findex_t t_src_start, t_src_end;
	t_src_start = t_src_end = 0;
	if (t_auto_source)
		t_source.GetAs<OXTField>()->selectedmark(False, t_src_start, t_src_end, False);

	bool t_auto_drop = t_destination.IsValid();
    if (t_auto_drop)
    {
        t_auto_drop = t_destination -> message(OXTM_drag_drop) != ES_NORMAL;
    }

    // Is the engine handling this drag-and-drop operation internally AND both
    // the source and target are fields?
    //
    // There is a case above for if they are the same field so getting here
    // implies that the source and destination are different fields.
	if (t_auto_dest && t_auto_drop && OXTClipboard::GetSystemDragboard() != NULL && t_drop_field)
	{
		// MW-2012-02-16: [[ Bug ]] Bracket any actions that result in
		//   textChanged message by a lock screen pair.
		OXTRedrawLockScreen();

		// Process an automatic drop action. (The field comes into focus, and
		// a handler of that can delete it)
		t_drop_field -> seltext(t_start_index, t_start_index, True);

        // Convert the clipboard contents to paragraphs
		if (t_drop_field)
			t_drop_field -> pastetext(OXTClipboard::GetSystemDragboard()->CopyAsParagraphs(t_drop_field), true);

		Ustruct *us = t_drop_field ? OXTUndoGetState(t_drop_field) : nil;
		if (us != nil && us->type == UT_TYPE_TEXT)
			t_drop_field->seltext(t_start_index, t_start_index + us->ud.text.newchars, False, True);
		finish_drop_on_field();
		
		// MW-2012-02-16: [[ Bug ]] Bracket any actions that result in
		//   textChanged message by a lock screen pair.
		OXTRedrawUnlockScreen();

		// MW-2012-02-08: [[ TextChanged ]] Invoke textChanged as this method
		//   was called as a result of a user action (drop from different field).
		if (OXTField *t_active = OXTField::getactive())
			t_active -> textchanged();
	}
	else
		finish_drop_on_field();

	bool t_auto_end;
	if (t_source)
	{
		m_drag_end_sent = true;
        t_auto_end = t_source -> message(OXTM_drag_end) != ES_NORMAL;
	}
	else
		t_auto_end = false;

	if (t_auto_source && t_auto_end && t_source && OXTDragDropGetAction() == DRAG_ACTION_MOVE)
	{
		// MW-2012-02-16: [[ Bug ]] Bracket any actions that result in
		//   textChanged message by a lock screen pair.
		OXTRedrawLockScreen();
		OXTField *t_field = t_source.GetAs<OXTField>();
		// (a handler of the drop may have put less into the field than it had)
		findex_t t_length = t_field->getpgsize(nil) - 1;
		t_src_end = OXTMin(t_src_end, t_length);
		if (t_src_start < t_src_end)
			t_field->deletetext(t_src_start, t_src_end);
		OXTRedrawUnlockScreen();

		// MW-2012-02-08: [[ TextChanged ]] Invoke textChanged as this method
		//   was called as a result of a user action (move from one field to another).
		if (OXTField *t_active = OXTField::getactive())
			t_active -> textchanged();
	}
}

////////////////////////////////////////////////////////////////////////////////

void OXTDispatch::clearcursors(void)
{
	OXTCursorsForgetStandard();

	OXTStack *t_stack;
	t_stack = stacks;
	do
	{
		t_stack -> clearcursor();
		t_stack = t_stack -> next();
	}
	while(t_stack != stacks -> prev());
}

////////////////////////////////////////////////////////////////////////////////

bool OXTDispatch::recomputefonts(OXTFontRef, bool p_force)
{
    // Call the general recompute function first
    OXTObject::recomputefonts(NULL, p_force);
    
    // OXT-Beyond: there is no stack yet while the engine starts, nor while it
    // says why it can't. A setting of the system can change even then.
    if (stacks == NULL)
        return true;

    // Recompute the fonts for all stacks
    OXTStack* t_stack = stacks;
    do
    {
        t_stack->recomputefonts(m_font, p_force);
        t_stack = t_stack->next();
    }
    while (t_stack != stacks);
    
    return true;
}
