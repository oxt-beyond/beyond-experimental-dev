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

// The events that wait for their turn: a script that runs, or waits without messages,
// keeps them waiting, and can look among them for a click or have some thrown away

#include "lnxprefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "stack.h"
#include "util.h"
#include "graphics_util.h"

#include "globals.h"
#include "inputstate.h"
#include "engine-settings.h"
#include "alarm.h"
#include "region.h"

#include "lnxdc.h"
#include "lnx-inputwait.h"

#include <gdk/gdkkeysyms.h>

extern "C"
{
void gtk_main_do_event(GdkEvent*);
}

void OXTScreenDC::EnqueueGdkEvents(bool p_block)
{
    OXTLinuxTermHold t_hold;

    // OXT-Beyond: an input method of X11 can start later than the engine, or again, which GTK
    // hears of in here. It waits for its answers then
    std::unique_ptr<OXTLinuxUserCharacters> t_characters;
    if (m_im_is_of_x11)
        t_characters.reset(new OXTLinuxUserCharacters);
    OXTLinuxInputMethodWait t_wait(m_im_is_of_x11, OXTLinuxInputMethodWait::kDialog);

    while (true)
    {
        // Run the GLib main loop. We only block for the first iteration.
        //gdk_threads_leave();
        while (g_main_context_iteration(NULL, p_block))
            p_block = false;
        //gdk_threads_enter();
        
        // Enqueue any further GDK events
        GdkEvent *t_event = gdk_event_get();
        if (t_event == NULL)
            break;
        
        // OXT-Beyond: this one came just after GLib had looked. GTK gets it too, as
        // it gets those that GLib hands out (gdk_event_fn). Without that a letter
        // that was typed into one of GTK's file dialogs was lost now and then.
        gtk_main_do_event(t_event);
        
        EnqueueEvent(t_event);
    }
}

bool OXTScreenDC::GetFilteredEvent(bool (*p_filterfn)(GdkEvent*, void*), GdkEvent* &r_event, void *p_context, bool p_may_block)
{
    // Gather all events into the pending events queue. Because we are looking
    // for a particular event, we can allow blocking until it arrives if the
    // caller desires it.
    //
    // OXT-Beyond: only when it is not there yet. It may have come together with
    // the one that the caller got last, and waiting for more then lasted until
    // something else happened.
    EnqueueGdkEvents(false);
    if (TakeFilteredEvent(p_filterfn, r_event, p_context))
        return true;
    if (!p_may_block)
        return false;
    
    EnqueueGdkEvents(true);
    return TakeFilteredEvent(p_filterfn, r_event, p_context);
}

bool OXTScreenDC::TakeFilteredEvent(bool (*p_filterfn)(GdkEvent*, void*), GdkEvent* &r_event, void *p_context)
{
    OXTEventnode *t_eventnode = pendingevents;
    while (t_eventnode != NULL)
    {
        if (p_filterfn(t_eventnode->event, p_context))
        {
            // (Not a copy of it: GTK 3 makes none before there is a display)
            r_event = t_eventnode->takeevent();
            t_eventnode = t_eventnode->remove(pendingevents);
            delete t_eventnode;
            return true;
        }
        
        // Remember that the list is circular
        if (t_eventnode->next() == pendingevents)
            t_eventnode = NULL;
        else
            t_eventnode = t_eventnode->next();
    }
    
    return false;
}

static bool is_exposed(GdkEvent *p_event, void *p_window)
{
    return p_event->any.window == p_window && (p_event->type == GDK_EXPOSE || p_event->type == GDK_DAMAGE);
}

void OXTScreenDC::TakeExposed(GdkWindow *p_window, OXTRegionRef& x_region)
{
    GdkEvent *t_event;
    while (GetFilteredEvent(is_exposed, t_event, p_window))
    {
        if (x_region == nil)
            OXTMust(OXTRegionCreate(x_region));
        
        // (a large window has places that an OXTRectangle has no room for)
        const GdkRectangle& t_area = t_event->expose.area;
        OXTGRegionAddRect((OXTGRegionRef)x_region, OXTGIntegerRectangleMake(t_area.x, t_area.y, t_area.width, t_area.height));
        
        // (It has a hold on the window, which never went when nobody let go of it)
        gdk_event_free(t_event);
    }
}

// Whether the event is the key press that stops a script: Control-period or
// Control-Break, as on Windows (w32dce.cpp) and as the dictionary's
// allowInterrupts says. (OXT-Beyond: Control applied to Break only, so a period
// alone stopped the running handler: one typed while it ran, or into a GTK file
// dialog it had opened (gdk_event_fn queues the dialog's keys here too), once
// the dialog had returned.)
static bool is_abort_key(const GdkEvent *p_event)
{
    return p_event->type == GDK_KEY_PRESS &&
           (p_event->key.state & GDK_CONTROL_MASK) != 0 &&
           (p_event->key.keyval == XK_Break || p_event->key.keyval == 0x2e /*XK_period*/);
}

void OXTScreenDC::EnqueueEvent(GdkEvent* p_event)
{
    bool t_given_back = IME_GivesBack(p_event);
    if (!t_given_back && is_abort_key(p_event))
        m_has_abort_key = true;

    // OXT-Beyond: one of X11 itself says what it makes of a key with keys, which only it can tell
    // from others, and only until the next one comes: it has those at once
    if (t_given_back && m_im_is_of_x11 && IME_FilterKey(p_event->key, true))
    {
        gdk_event_free(p_event);
        return;
    }

    OXTEventnode *t_node = new (nothrow) OXTEventnode(p_event);
    OXTMust(t_node != NULL);
    t_node->had_by_input_method = t_given_back && m_im_is_of_x11;
    if (t_given_back)
        EnqueueAnswer(t_node);
    else
        t_node->appendto(pendingevents);
}

// OXT-Beyond: The last one of the answers of the input method. They are before all else that waits
OXTEventnode *OXTScreenDC::GetLastAnswer(void)
{
    OXTEventnode *t_last = NULL;
    for (OXTEventnode *t_node = pendingevents; t_node != NULL && t_node->is_answer; t_node = t_node->next())
    {
        t_last = t_node;
        if (t_node->next() == pendingevents)
            break;
    }
    return t_last;
}

void OXTScreenDC::EnqueueAnswer(OXTEventnode *p_node)
{
    OXTEventnode *t_last = GetLastAnswer();
    p_node->is_answer = true;
    if (t_last != NULL)
        t_last->append(p_node);
    else
        p_node->insertto(pendingevents);
}

// OXT-Beyond: What an input method says, which is an answer to a key that has had its turn
void OXTScreenDC::EnqueueInputText(OXTStringRef p_text, bool p_composing, int32_t p_caret)
{
    // IBus gives a key that it does not want to GDK, where that can still be when a text comes
    // that was typed after it: a Return was one syllable late
    if (!m_im_is_of_x11)
    {
        GdkEvent *t_event;
        while ((t_event = gdk_event_peek()) != NULL)
        {
            gdk_event_free(t_event);
            t_event = gdk_event_get();
            if (t_event == NULL)
                break;
            gtk_main_do_event(t_event);
            EnqueueEvent(t_event);
        }
    }

    // (of what it composes, two that follow on each other, the second one is enough)
    OXTEventnode *t_node = GetLastAnswer();
    if (t_node == NULL || t_node->said == nullptr || !t_node->said->composing || !p_composing)
    {
        // (With the key that it is, if it is one: no field may have the keyboard any more when it
        // has its turn. A text of an input method of X11 itself is a press of no key)
        bool t_is_key = m_im_key != nullptr && m_im_key->hardware_keycode != 0 && !p_composing;
        t_node = new OXTEventnode(t_is_key ? gdk_event_copy((GdkEvent *)m_im_key) : gdk_event_new(GDK_NOTHING));
        t_node->had_by_input_method = true;
        EnqueueAnswer(t_node);
    }
    t_node->said.reset(new OXTLinuxInputText(p_text, p_composing, p_caret));
}

// Whether the running script is to be stopped, as one of the events that have come
// since this was last asked says. That event is gone then, with all the others of
// its kind: a key that is held down is pressed many times. A script that must not
// be stopped finds it in the interrupt, and the event stays where it is: it is a
// key like any other for the stack that has the keyboard, once the script has ended.
Boolean OXTScreenDC::takeabortkey(void)
{
    // (there can be thousands of events, and this is asked very often)
    if (!m_has_abort_key)
        return False;
    m_has_abort_key = false;

    bool t_found = false;
    bool t_stops = false;
    OXTEventnode *t_node = pendingevents;
    while (t_node != NULL)
    {
        OXTEventnode *t_next = t_node->next();
        bool t_is_last = t_next == pendingevents;
        if (is_abort_key(t_node->event))
        {
            // (once, however often it was pressed)
            if (!t_found)
                t_stops = OXTEngineInterruptScript();
            t_found = true;
            if (t_stops)
            {
                t_node->remove(pendingevents);
                delete t_node;
            }
        }
        t_node = t_is_last ? NULL : t_next;
    }

    // (none when a wait for messages has dealt with it)
    return t_stops;
}

////////////////////////////////////////////////////////////////////////////////

Boolean OXTScreenDC::abortkey()
{
	if (OXTEngineAreScriptsAborted())
		return True;
	if (!OXTAlarmHasGoneOff())
		return False;
	OXTU_play();
	flush(DNULL);
	EnqueueGdkEvents();
	return takeabortkey();
}

Boolean OXTScreenDC::getmouseclick(uint2 button, Boolean& r_abort)
{
	EnqueueGdkEvents();
	r_abort = False;
	
	OXTEventnode *tptr = pendingevents;
	OXTEventnode *pressptr = NULL;
	OXTEventnode *releaseptr = NULL;
	if (pendingevents != NULL)
		do
		{
			if (tptr->event->type == GDK_BUTTON_PRESS)
			{
				GdkEventButton *bpevent = (GdkEventButton *)tptr->event;
				if (button == 0
				    || bpevent->state >> 8 & 0x1F & ~(0x1L << (button - 1)))
				{
					setmods(bpevent->state, 0, bpevent->button, False);
					
					OXTPoint t_clickloc;
					t_clickloc = OXTPointMake(bpevent->x, bpevent->y);
					
					// IM-2014-01-29: [[ HiDPI ]] Convert screen to logical coords
					t_clickloc = screentologicalpoint(t_clickloc);
					
					// IM-2013-10-09: [[ FullscreenMode ]] Update clickloc with OXTscreen getters & setters
					OXTscreen->setclickloc(OXTInputGetMouseStack(), t_clickloc);
					
					pressptr = tptr;
					tptr = (OXTEventnode *)tptr->next();
					break;
				}
			}
			tptr = (OXTEventnode *)tptr->next();
		}
		while (tptr != pendingevents);
	Boolean value = False;
	if (tptr != pendingevents)
		do
		{
			if (tptr->event->type == GDK_BUTTON_RELEASE)
			{
				GdkEventButton *brevent = (GdkEventButton *)tptr->event;
				if (button == 0
				    || brevent->state >> 8 & 0x1F & ~(0x1L << (button - 1)))
				{
					setmods(brevent->state, 0, brevent->button, True);
					releaseptr = tptr;
					break;
				}
			}
			tptr = (OXTEventnode *)tptr->next();
		}
		while (tptr != pendingevents);
	if (pressptr != NULL && releaseptr != NULL)
		value = True;
	else
		pressptr = releaseptr = NULL;
	if (pressptr != NULL)
	{
		tptr = (OXTEventnode *)pressptr->remove
		       (pendingevents);
		delete tptr;
	}
	if (releaseptr != NULL)
	{
		tptr = (OXTEventnode *)releaseptr->remove
		       (pendingevents);
		delete tptr;
	}
	return value;
}

// Whether the event is one of those that flushEvents(p_which) throws away.
//
// OXT-Beyond: "all" are the ones that the user made. What a window or another program
// needs stays: that a window has another size or has to be drawn, and what another
// program asks for that something was copied here for. (All of that went as well.)
static bool is_flushed(const OXTEventnode *p_node, uint2 p_which)
{
	const GdkEvent *t_event = p_node->event;
	switch (t_event->type)
	{
		case GDK_NOTHING:
			// (what an input method made of keys, but not what it composes, which goes on)
			return p_node->said != nullptr && !p_node->said->composing && (p_which == FE_ALL || p_which == FE_KEYDOWN);
		case GDK_BUTTON_PRESS:
			return p_which == FE_ALL || p_which == FE_MOUSEDOWN;
		case GDK_BUTTON_RELEASE:
			return p_which == FE_ALL || p_which == FE_MOUSEUP;
		case GDK_KEY_PRESS:
			return p_which == FE_ALL || p_which == FE_KEYDOWN;
		case GDK_KEY_RELEASE:
			return p_which == FE_ALL || p_which == FE_KEYUP;
		case GDK_FOCUS_CHANGE:
			return p_which == FE_ALL || p_which == FE_ACTIVATE;
		case GDK_2BUTTON_PRESS:
		case GDK_3BUTTON_PRESS:
		case GDK_MOTION_NOTIFY:
		case GDK_SCROLL:
		case GDK_ENTER_NOTIFY:
		case GDK_LEAVE_NOTIFY:
		case GDK_DELETE:
			return p_which == FE_ALL;
		default:
			return false;
	}
}

void OXTScreenDC::flushevents(uint2 e)
{
	EnqueueGdkEvents();
	
	OXTEventnode *t_node = pendingevents;
	while (t_node != NULL)
	{
		OXTEventnode *t_next = t_node->next();
		bool t_is_last = t_next == pendingevents;
		if (is_flushed(t_node, e))
		{
			t_node->remove(pendingevents);
			delete t_node;
		}
		t_node = t_is_last ? NULL : t_next;
	}
}
