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

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "currentstacks.h"
#include "cursors.h"
#include "engine-settings.h"
#include "globals.h"
#include "inputstate.h"
#include "interface-settings.h"
#include "stack.h"
#include "stack-window.h"
#include "uidc.h"
#include "util.h"

////////////////////////////////////////////////////////////////////////////////

// What kind of stack this is, and what state its window is in: all that its flags say.

Window_mode OXTStack::getmode()
{
	if (!opened)
		return WM_CLOSED;
	if (state & CS_ICONIC)
		return WM_ICONIC;
	return mode;
}

uint2 OXTStack::userlevel()
{
	return getstyleint(flags);
}

Boolean OXTStack::hcaddress()
{
	return (flags & F_HC_ADDRESSING) != 0;
}

Boolean OXTStack::hcstack()
{
	return (flags & F_HC_STACK) != 0;
}

/* OXT-Beyond: whether HyperCard's message rules apply to the objects of
 * this stack: a background part's messages reach the card before the
 * background (OXTObject::handle), a handler can be called doMenu
 * (OXTHandler::parse) and doMenu is sent as a message before it runs
 * (OXTLegacyExecDoMenu). The importer's substacks (the HyperCard library,
 * palettes) follow their mainstack. Off unless a script sets the
 * stack's hyperTalkCompatible, as File > Import Stack does for a stack it
 * imports. */
bool OXTStack::ishypertalkcompatible(void)
{
	if (m_hypertalk_compatible)
		return true;
	if (parent && parent -> gettype() == CT_STACK)
		return parent.GetAs<OXTStack>() -> m_hypertalk_compatible;
	return false;
}

Boolean OXTStack::islocked()
{
	return (flags & F_CANT_MODIFY) != 0;
}

Boolean OXTStack::isiconic()
{
	return (state & CS_ICONIC) != 0;
}

Boolean OXTStack::isediting()
{
	return editing != NULL;
}

bool OXTStack::haswindow(void) const
{
	return m_window->Exists();
}

Window OXTStack::getwindowalways(void)
{
	return m_window->GetHandle();
}

OXTWindowShape *OXTStack::getwindowshape(void) const
{
	return m_window->GetShape();
}

void OXTStack::enablewindow(bool p_enable)
{
	m_window->SetEnabled(p_enable);
}

Window OXTStack::getwindow()
{
#if defined(_MACOSX) || defined(_LINUX)
	if (!opened)
#else
	if (!opened || state & CS_ICONIC)
#endif

		return NULL;
	else
		return m_window->GetHandle();
}

#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
// The window as Windows knows it. (There is one while the stack is minimized, too.)
// A stack that has never been opened has no window, and without a user
// interface (-ui) no stack has one; callers (players, native layers, launch)
// get nil instead of a crash.
OXTSysWindowHandle OXTStack::getrealwindow(void)
{
	if (!haswindow())
		return nil;
	return m_window->GetHandle()->handle.window;
}
#endif

bool OXTStack::view_getfullscreen(void) const
{
	// IM-2013-09-30: [[ FullscreenMode ]] return true if windows are always fullscreen on this display
	return m_view_fullscreen || (OXTscreen != nil && OXTscreen->fullscreenwindows());
}

// The window that an object is in, which is that of its stack
Window OXTObject::getw()
{
	return getstack()->getwindow();
}

////////////////////////////////////////////////////////////////////////////////

// The stack whose window this one belongs to

OXTStack *OXTStack::getparentstack()
{
	if (!m_parent_stack.IsBound())
		return nil;
	
	if (!m_parent_stack.IsValid())
	{
		m_parent_stack = nil;
		return nil;
	}
	
	return m_parent_stack;
}

// IM-2014-07-23: [[ Bug 12930 ]] Reimplement to return the window of the parent stack
Window OXTStack::getparentwindow()
{
	OXTStack *t_parent;
	t_parent = getparentstack();
	
	if (t_parent == nil)
		return nil;
	
	return t_parent->getwindow();
}

const Linkatts *OXTStack::getlinkatts()
{
	return *linkatts != nil ? *linkatts : &OXTInterfaceLinkSettings();
}

////////////////////////////////////////////////////////////////////////////////

// (engine-settings.h) What a person presses stops a script, unless the current stack says that it
// cannot be stopped (cantAbort)
bool OXTEngineInterruptScript(void)
{
	if (OXTEngineScriptSettings() . allow_interrupts && OXTDefaultStackGet() != nil && !OXTDefaultStackGet() -> cantabort())
		return true;
	OXTEngineSetIsInterrupted(true);
	return false;
}

////////////////////////////////////////////////////////////////////////////////

// The pointer over a stack is the watch while the engine is busy (util.h)

void OXTU_watchcursor(OXTStack *sptr, Boolean force)
{
	if (!OXTCursorsAreLocked())
	{
		OXTCursorsSetWatch(true);
		if (sptr == NULL)
			sptr = OXTInputGetMouseStack() != nil ? OXTInputGetMouseStack() : OXTDefaultStackGet();
		sptr->resetcursor(force);
	}
}

void OXTU_unwatchcursor(OXTStack *sptr, Boolean force)
{
	if (!OXTCursorsAreLocked())
	{
		OXTCursorsSetWatch(false);
		if (sptr == NULL)
			sptr = OXTInputGetMouseStack() != nil ? OXTInputGetMouseStack() : OXTDefaultStackGet();
		sptr -> resetcursor(force);
	}
}

void OXTStack::raise()
{
	m_window->Raise();
}

////////////////////////////////////////////////////////////////////////////////

// Who is told when the stack gets its window and loses it, and when the tool is another one

bool OXTStack::attach(void *p_context, OXTStackAttachmentCallback p_callback)
{
    OXTStackAttachment *t_attachment;
    for(t_attachment = m_attachments; t_attachment != nil; t_attachment = t_attachment -> next)
        if (t_attachment -> context == p_context && t_attachment -> callback == p_callback)
            return true;
    
    if (!OXTMemoryNew(t_attachment))
        return false;
    
    t_attachment -> next = m_attachments;
    t_attachment -> context = p_context;
    t_attachment -> callback = p_callback;
    m_attachments = t_attachment;
    
    // If we are already realized, then notify.
    if (haswindow())
        p_callback(p_context, this, kOXTStackAttachmentEventRealizing);
    
    return true;
}

void OXTStack::detach(void *p_context, OXTStackAttachmentCallback p_callback)
{
    OXTStackAttachment *t_attachment, *t_previous;
    for(t_previous = nil, t_attachment = m_attachments; t_attachment != nil; t_attachment = t_attachment -> next)
    {
        if (t_attachment -> context == p_context && t_attachment -> callback == p_callback)
            break;
        t_previous = t_attachment;
    }
    
    if (t_attachment == nil)
        return;
    
    if (t_previous != nil)
        t_previous -> next = t_attachment -> next;
    else
        m_attachments = t_attachment -> next;
    
    OXTMemoryDelete(t_attachment);
}

void OXTStack::notifyattachments(OXTStackAttachmentEvent p_event)
{
    for(OXTStackAttachment *t_attachment = m_attachments; t_attachment != nil; t_attachment = t_attachment -> next)
        t_attachment -> callback(t_attachment -> context, this, p_event);
}
